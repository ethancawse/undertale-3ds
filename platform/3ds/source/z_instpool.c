// instpool (UNDERTALE only until DELTARUNE identity can run, CMakeLists.txt):
// freed Instance blocks are kept on a short list and given to the next instance, instead of going through newlib's
// free and calloc; between creation bursts the list is topped up ahead (colline_gm14.c's cdTopupStep).
//
// Why: an instance_create on the Old 3DS spends about 480 instructions and 45 model I-misses in calloc alone, for the
// 312 B Instance (the wrappers, the audio arena's thread test, newlib's _calloc_r, its recursive lock), and its
// destroy about 236 instructions in free. Asriel's Chaos Buster makes 24 bullets every other frame.
// A list of this kind measured 17.6 -> 14.8 us per create on Azahar Old. This one leaves out the selfVars, which
// creddodge's cdPool handles, and the saved VM stack, which does not allocate.
//
//
//
// What: Instance_free (a link wrap: every caller is in another file) frees the instance's contents as before and puts
// the block at the head of the list, up to INSTPOOL_CAP blocks; past that, and off the game thread, the original
// Instance_free runs (which also keeps it in the link, at its address). instance.c's calls to calloc go to
// Instpool_calloc (z_instpool_redirect.h, forced into instance.c alone: an asm label, so GCC still knows the call is
// calloc and Instance_create's code is unchanged but for the call target). Instpool_calloc(1, sizeof(Instance)) on the
// game thread takes the head block and zeroes all of it, as calloc does; any other call, or an empty list, is
// calloc's. Instpool_topupOne makes one block ahead, for the top-up.
//
// On a line: a block the list makes starts on a 32-byte cache line and ends on one
// (memalign, zeroed as calloc's), so struct Instance's groups (instance.h) are whole lines. newlib's calloc put 93 %
// of bf_asgore's instance-frames off a line, most of them 8 bytes in; on the line a busy Step had 627 fewer D read
// misses and took 0.105 ms less on the Old 3DS (4 rows against 3). free() takes either kind of
// block. Where memalign has nothing, calloc makes the block, counted and logged once (unexpected).
//
// Exact: the instance gets the same bytes (all zero, then Instance_create's stores) in a block of the same size;
// only which block it gets changes. Instance ids, creation order and events are untouched, and no code reads an
// instance's address for order (checked over the Instance* ordering and hashing). The game thread is
// libctru's main thread (threadGetCurrent() is NULL there, as paHeapDrain tests); runner code runs only on it. A
// call from another thread takes calloc's or free's path, and the first one is logged (unexpected).
// Visible: instpool_empty (a creation that found the list empty, EXPECTED in a burst) is counted with the blocks
// served, and the [perf] block reports both every 5 s (z_cdtopup.c).
// Memory: at most INSTPOOL_CAP x INSTPOOL_BLOCK kept (Old 96 blocks, 30 to 33 KiB; New 64, 20 to 22 KiB; the cap is
// fixed, so a long session cannot grow it); 28 B of statics.
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "instance.h"
#include "log.h"
#include "z_cdtopup.h"

// The list fills from destroys and, between bursts, from the top-up. Asriel's Chaos Buster is a burst: live instances
// climb from 111 (f4780) to 253 (f4802, the fight's peak) with 24 creates every other frame and only 2-6 destroys a
// frame. The first volleys use up what the last decline left, whatever the cap, so the peak volleys (f4796-4802)
// found only the 5-10 blocks freed since the volley before (the replay with a cap of 256 served 10, 8, 5 and 7 of 24).
// What serves a volley is the top-up on the Step before it: INSTPOOL_TOPUP blocks, one volley's 24. The cap only bounds
// what a decline keeps; 64 keeps the top-up level and the next burst's first volleys.
// UNDERTALE Old (FS_POOL): Sans's border walls and Asgore's fire make 30-70 instances in a
// few frames, so the top-up keeps 80 ready and the cap is 96 (on the Old 2DS the spawn frame's Step is 1.4-1.5
// ms shorter). New, with its headroom, keeps 64 and 24.
#if defined(CTRPORT_TARGET_O3DS)
#define INSTPOOL_CAP 96u
#define INSTPOOL_TOPUP 80u
#else
#define INSTPOOL_CAP 64u
#define INSTPOOL_TOPUP 24u
#endif
#if defined(INSTPOOL_HOST_TEST) // tools/analysis/test_instpool.py: its thread test, no sections
extern int instpoolTestOffThread;
#define INSTPOOL_OFF_THREAD() (instpoolTestOffThread != 0)
#define INSTPOOL_CODE __attribute__((noinline))
#define INSTPOOL_BSS
#define INSTPOOL_RO
void* testMemalign(size_t align, size_t size);
#define INSTPOOL_MEMALIGN testMemalign
#else
#include <malloc.h>
#define INSTPOOL_MEMALIGN memalign
#include <3ds/types.h>
#include <3ds/thread.h>
#define INSTPOOL_OFF_THREAD() (threadGetCurrent() != NULL)
#define INSTPOOL_CODE __attribute__((noinline, section(".text_instpool")))
#define INSTPOOL_BSS __attribute__((section(".bss_instpool,\"aw\",%nobits @")))
// In late text (late_reserve.ld), not a mergeable pooled string: that would go to .rodata, outside the late reserve.
#define INSTPOOL_RO __attribute__((section(".rodata_instpool_in_text"), aligned(4)))
#endif

static void* instpoolHead INSTPOOL_BSS;     // the newest kept block; its first word links the next
uint32_t instpoolCount INSTPOOL_BSS;        // blocks on the list
uint32_t instpoolServed INSTPOOL_BSS;       // creations given a kept block
uint32_t instpoolEmpty INSTPOOL_BSS;        // instpool_empty: creations that found the list empty (EXPECTED)
static uint32_t instpoolOffThread INSTPOOL_BSS; // calls from another thread (unexpected); logged once
uint8_t instpoolWanted INSTPOOL_BSS;        // a creation drew the list below INSTPOOL_TOPUP: top it up
uint32_t instpoolFailed INSTPOOL_BSS;       // neither memalign nor calloc made a block ahead (unexpected); logged once

static const char instpoolOffThreadMessage[] INSTPOOL_RO =
    "instpool: an Instance block was made or freed off the game thread; it took calloc/free (unexpected)\n";
static const char instpoolFailedMessage[] INSTPOOL_RO =
    "instpool: neither memalign nor calloc could make an Instance block ahead; the top-up waits for the next creation "
    "(unexpected)\n";

void* Instpool_calloc(size_t count, size_t size) INSTPOOL_CODE;
void __wrap_Instance_free(Instance* instance) INSTPOOL_CODE;
bool Instpool_topupOne(void) INSTPOOL_CODE;
void __real_Instance_free(Instance* instance);

static void instpoolNoteOffThread(void) INSTPOOL_CODE;
static void instpoolNoteOffThread(void) {
    if (instpoolOffThread++ == 0) logWarn(instpoolOffThreadMessage);
}

// sizeof(Instance) up to whole lines: the block ends on a line too, so no other allocation shares its last one.
#define INSTPOOL_LINE 32u
#define INSTPOOL_BLOCK ((sizeof(Instance) + (INSTPOOL_LINE - 1u)) & ~(size_t) (INSTPOOL_LINE - 1u))

uint32_t instpoolOffLine INSTPOOL_BSS; // blocks calloc made because memalign had none (unexpected); logged once
static const char instpoolOffLineMessage[] INSTPOOL_RO =
    "instpool: memalign had no Instance block on a cache line; calloc made it (unexpected)\n";

// A new Instance block, all zero as calloc's: on a line, or calloc's own where memalign has nothing (counted and
// logged once calloc has made it). NULL where both fail; the top-up counts and logs that (instpoolFailedMessage).
static void* instpoolMake(void) INSTPOOL_CODE;
static void* instpoolMake(void) {
    void* block = INSTPOOL_MEMALIGN(INSTPOOL_LINE, INSTPOOL_BLOCK);
    if (block != NULL) return memset(block, 0, sizeof(Instance));
    block = calloc(1, sizeof(Instance));
    if (block != NULL && instpoolOffLine++ == 0) logWarn(instpoolOffLineMessage);
    return block;
}

void* Instpool_calloc(size_t count, size_t size) {
    if (count == 1 && size == sizeof(Instance)) {
        if (INSTPOOL_OFF_THREAD()) {
            instpoolNoteOffThread();
            return calloc(count, size);
        }
        if (instpoolCount == 0) {
            instpoolEmpty++;
            instpoolWanted = 1;
            return instpoolMake();
        }
        void* block = instpoolHead;
        instpoolHead = *(void**) block;
        instpoolCount--;
        instpoolServed++;
        if (INSTPOOL_TOPUP > instpoolCount) instpoolWanted = 1;
        return memset(block, 0, sizeof(Instance));
    }
    return calloc(count, size);
}

void __wrap_Instance_free(Instance* instance) {
    if (instance != NULL && instpoolCount < INSTPOOL_CAP) {
        if (!INSTPOOL_OFF_THREAD()) {
            Instance_freeContents(instance);
            *(void**) instance = instpoolHead;
            instpoolHead = instance;
            instpoolCount++;
            return;
        }
        instpoolNoteOffThread();
    }
    __real_Instance_free(instance); // NULL, a full list or another thread: Instance_free itself
}

// One block made ahead (the game thread's Step hook only), by instpoolMake, all zero as a creation's would be; a taker
// zeroes it again.
bool Instpool_topupOne(void) {
    if (instpoolWanted == 0 || instpoolCount >= INSTPOOL_TOPUP) {
        instpoolWanted = 0;
        return false;
    }
    void* block = instpoolMake();
    if (block == NULL) {
        if (instpoolFailed++ == 0) logWarn(instpoolFailedMessage);
        instpoolWanted = 0;
        return false;
    }
    *(void**) block = instpoolHead;
    instpoolHead = block;
    instpoolCount++;
    if (instpoolCount >= INSTPOOL_TOPUP) instpoolWanted = 0;
    return true;
}
