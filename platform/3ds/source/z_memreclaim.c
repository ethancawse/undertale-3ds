// On UNDERTALE, return memory that would otherwise stay reserved without being used: part 1 on Old and New, parts
// 2 to 4 on Old only. The original functions keep their machine code and addresses.
// Only call targets change (CMakeLists.txt's
// memreclaim block), and all of this is late code appended after every other late input (on New, wide3doff's area).
//
// 1. Linear memory: the top screen's two buffers at half size (562.5 KiB). libctru 2.7's gfxInitDefault makes each
//    800x240 RGB8 (576,000 B): room for the wide mode's 800 columns or the 3D mode's right eye at 288,000 B in. This
//    version offers neither (CTRPORT_WIDE3D off: z_wide3doff.c's CtrWide3doff_caps, which CMake puts in
//    the place of CtrDisplay_queryCaps below, and its CtrWide3doff_setDisplay, which refuses either before the
//    renderer), so on every model the buffers are made 400x240 (288,000 B). A CTRPORT_WIDE3D build asks the console
//    (CtrDisplay_queryCaps): only the original 2DS, which has neither, gets the half buffers there. The link wraps
//    main.c's gfxInitDefault call: the caps are read first, and while gfxInitDefault runs, the two 576,000 B linear
//    allocations it asks for are made half size (Memreclaim_linearAllocOnce, pcmwait's call of the real allocation).
//    Nothing else asks for 576,000 B then.
// 2. Heap: a giant one-shot script's bytecode leaves memory once it has run. The two text-table scripts (724,036 B
//    each, the only code entries over 256 KiB) fill the text tables at boot; game_restart keeps
//    them (runner.c's restartexact: globals stay, so they don't run again). Their bytecode is freed at the next room
//    load (z_utstall.c's call of the real room load), with no script running; a later run (a bench's fresh start)
//    reads it from the bytecode file again, as any code not in memory is read.
// 3. Heap (Old only): the FUNC chunk's code locals (about 368 KiB with their map). Only VM_disassemble reads them
//    (desktop --disassemble); they are freed right after VM_create (z_loadscreen.c's call of the real VM_create). On
//    New that link only writes the boot line (New keeps them: it has the memory, and nothing was measured there).
// 4. Heap: the data file's 128 KiB stdio buffer (DataWin_parse's setvbuf). After the parse that FILE only serves the
//    lazy loads: a room's payload through its window, a texture's or a sound's bytes, each one seek and one read of
//    the whole thing, which a buffer only copies once more. It goes unbuffered once the parse returns
//    (z_loadscreen.c's call of the real DataWin_parse); newlib's setvbuf flushes first, so the position stays.
#if !defined(ENABLE_WAD17)
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>

#include "ctr_display.h"
#include "ctr_textures.h"
#include "data_win.h"
#include "log.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#include "z_memreclaim.h"

#ifdef CTRPORT_TARGET_O3DS
#define MR_TEXT __attribute__((noinline, section(".text_memreclaim")))
#define MR_CONST __attribute__((aligned(4), section(".rodata_memreclaim_in_text")))
// NOBITS, as z_argcrash.c's and z_battlesplit.c's late statics: a plain section(".bss_x") is PROGBITS, which makes
// .late.bss file-backed (check_layout refuses it).
#define MR_BSS __attribute__((section(".bss_memreclaim,\"aw\",%nobits @")))
#else
// New: wide3doff's appended area (late_reserve.ld), so no existing late code or state moves.
#define MR_TEXT __attribute__((noinline, section(".text_wide3doff")))
#define MR_CONST __attribute__((aligned(4), section(".rodata_wide3doff")))
#define MR_BSS __attribute__((section(".bss_wide3doff,\"aw\",%nobits @")))
#endif

// One giant script's bytecode: the text-table scripts' are 724,036 B; the next largest entry is far below this.
#define MR_ONESHOT_BYTES (256u * 1024u)

static MR_BSS uint8_t mrTopTrims;   // full top buffers still to make half size: nonzero only inside gfxInitDefault
static MR_BSS uint8_t mrTopTrimmed; // top buffers made half size

static const char mrBootLog[] MR_CONST =
    "[mem] memreclaim: top screen buffers %s (%u of 2 at 400x240); code locals freed: %u entries, %u KB\n";
#if CTRPORT_WIDE3D
static const char mrHalf[] MR_CONST = "halved: no wide or 3D on this console";
#else
static const char mrHalf[] MR_CONST = "halved: no wide or 3D in this version";
#endif
static const char mrFull[] MR_CONST = "kept for wide and 3D";
#ifdef CTRPORT_TARGET_O3DS
static const char mrFreedLog[] MR_CONST = "[mem] memreclaim: %s's bytecode freed after its run (%u KB)\n";
static const char mrNoName[] MR_CONST = "?";
#endif

// ===[ 1. The top screen's buffers ]===
void __real_gfxInitDefault(void);
void __wrap_gfxInitDefault(void);
MR_TEXT void __wrap_gfxInitDefault(void) {
    // CTRPORT_WIDE3D off: CtrWide3doff_caps (CMake's rename), neither on any model.
    CtrDisplayCaps caps = CtrDisplay_queryCaps();
    mrTopTrims = Memreclaim_topTrims(caps.wide, caps.stereo);
    __real_gfxInitDefault();
    mrTopTrims = 0;
}

#ifdef CTRPORT_TARGET_O3DS
// ===[ 4. The data file's stdio buffer ]===
DataWin* __real_DataWin_parse(const char* filePath, DataWinParserOptions options);
DataWin* Memreclaim_dataWinParse(const char* filePath, DataWinParserOptions options);
MR_TEXT DataWin* Memreclaim_dataWinParse(const char* filePath, DataWinParserOptions options) {
    DataWin* dw = __real_DataWin_parse(filePath, options);
    if (dw != nullptr && dw->lazyLoadFile != nullptr) setvbuf(dw->lazyLoadFile, nullptr, _IONBF, 0);
    return dw;
}
#endif

// Every linear allocation passes here (ctr_memory_lock.c's entry, then pcmwait's wrap); one load and branch outside
// gfxInitDefault.
void* __real_CtrMemory_linearAllocOnce(size_t size);
void* Memreclaim_linearAllocOnce(size_t size);
MR_TEXT void* Memreclaim_linearAllocOnce(size_t size) {
    if (__builtin_expect(mrTopTrims != 0, 0)) size = Memreclaim_topSize(&mrTopTrims, &mrTopTrimmed, size);
    return __real_CtrMemory_linearAllocOnce(size);
}

// ===[ 3. The code locals ]===
VMContext* __real_VM_create(DataWin* dataWin);
VMContext* Memreclaim_vmCreate(DataWin* dataWin);
MR_TEXT VMContext* Memreclaim_vmCreate(DataWin* dataWin) {
    VMContext* vm = __real_VM_create(dataWin);
#ifdef CTRPORT_TARGET_O3DS
    Func* f = &dataWin->func;
    uint32_t entries = f->codeLocalsCount, bytes = entries * (uint32_t) sizeof(CodeLocals);
    if (f->codeLocals != nullptr) {
        for (uint32_t i = 0; entries > i; i++) {
            bytes += f->codeLocals[i].localVarCount * (uint32_t) sizeof(LocalVar);
            free(f->codeLocals[i].locals);
        }
        free(f->codeLocals);
    }
    f->codeLocals = nullptr;
    f->codeLocalsCount = 0;
    // UNDERTALE's data.win is WAD 16: no keys of the VM's own in this map (ownedMapKeys holds WAD 17's).
    if (vm != nullptr) {
        shfree(vm->codeLocalsMap);
        vm->codeLocalsMap = nullptr;
    }
#else
    uint32_t entries = 0, bytes = 0;
#endif
    logInfo(mrBootLog, mrTopTrimmed == 2 ? mrHalf : mrFull, (unsigned) mrTopTrimmed, (unsigned) entries,
            (unsigned) ((bytes + 1023u) / 1024u));
    return vm;
}

#ifdef CTRPORT_TARGET_O3DS
// ===[ 2. Giant one-shot bytecode ]===
// A blob is freed only when its bytes are a block of their own (allocCodeArena and the room loads' arenas give any
// size over a quarter block one, kept in codeArenaBlocks), the blob is its group alone (a group is read into one
// block), no other blob or code entry points into that block (a battle's ranged read can take several groups in one),
// no script is running and the VM's last code isn't it. Its code entries go back to "not in memory" (bytecode null),
// so the next run reads the blob again (DataWin_codeBytes).
// The block's size, from the allocator that owns it: a demand read the heap couldn't hold, even
// after the reliever, comes from linear memory (ctr_memory.c's overflowAlloc), which has its own allocator and size;
// newlib's malloc_usable_size would read heap metadata that isn't there. Every other block is the heap's: its size
// as ctr_memory.c's realloc reads it (the audio arena's own header for the arena's blocks, newlib's for the rest).
extern u32 __ctru_linear_heap;
extern u32 __ctru_linear_heap_size;
#ifdef CTRPORT_PACER_ARENA
size_t CtrArena_usableSize(void* ptr);
#define MR_HEAP_SIZE CtrArena_usableSize
#else
#define MR_HEAP_SIZE malloc_usable_size
#endif
static MR_TEXT size_t mrBlockBytes(const uint8_t* bytes) {
    uintptr_t at = (uintptr_t) bytes;
    if (at >= __ctru_linear_heap && __ctru_linear_heap_size > at - __ctru_linear_heap) return linearGetSize((void*) bytes);
    return MR_HEAP_SIZE((void*) bytes);
}

// A size of 0 (no allocator knows the block) is treated as shared: the block stays.
static MR_TEXT bool mrBlockShared(const DataWin* dw, uint32_t b, const uint8_t* bytes) {
    size_t size = mrBlockBytes(bytes);
    if (size == 0) return true;
    uintptr_t lo = (uintptr_t) bytes, hi = lo + size;
    for (uint32_t c = 0; dw->codeBlobCount > c; c++) {
        uintptr_t at = (uintptr_t) dw->codeBlobs[c].bytes;
        if (c != b && at >= lo && hi > at) return true;
    }
    for (uint32_t i = 0; dw->code.count > i; i++) {
        uintptr_t at = (uintptr_t) dw->code.entries[i].bytecode;
        if (at != lo && at >= lo && hi > at) return true;
    }
    return false;
}

static MR_TEXT void mrFreeOneShotCode(Runner* runner) {
    DataWin* dw = runner->dataWin;
    VMContext* vm = runner->vmContext;
    if (dw == nullptr || vm == nullptr || dw->bytecodeFile == nullptr || dw->codeBlobs == nullptr || vm->callStack != nullptr)
        return;
    for (uint32_t b = 0; dw->codeBlobCount > b; b++) {
        DataWinCodeBlob* blob = &dw->codeBlobs[b];
        if (blob->bytes == nullptr || MR_ONESHOT_BYTES > blob->length || blob->group != b) continue;
        if (dw->codeBlobCount > b + 1 && dw->codeBlobs[b + 1].group == b) continue;
        const uint8_t* bytes = blob->bytes;
        if (bytes == vm->bytecodeBase) continue;
        ptrdiff_t block = -1;
        for (ptrdiff_t i = arrlen(dw->codeArenaBlocks) - 1; i >= 0; i--) {
            if (dw->codeArenaBlocks[i] == bytes) {
                block = i;
                break;
            }
        }
        if (0 > block || mrBlockShared(dw, b, bytes)) continue;
        arrdelswap(dw->codeArenaBlocks, block);
        blob->bytes = nullptr;
        const char* name = mrNoName;
        for (uint32_t i = 0; dw->code.count > i; i++) {
            if (dw->code.entries[i].bytecode != bytes) continue;
            if (name == mrNoName) name = dw->code.entries[i].name;
            dw->code.entries[i].bytecode = nullptr;
        }
        uint32_t size = (blob->length + 3u) & ~3u;
        dw->codeStats.residentBytes = dw->codeStats.residentBytes > size ? dw->codeStats.residentBytes - size : 0;
        free((void*) bytes);
        logInfo(mrFreedLog, name, (unsigned) (size / 1024u));
    }
}

void __real_CtrRoomload_prefetchRoom(CtrTextureCache* cache, Runner* runner);
void Memreclaim_prefetchRoom(CtrTextureCache* cache, Runner* runner);
MR_TEXT void Memreclaim_prefetchRoom(CtrTextureCache* cache, Runner* runner) {
    if (runner != nullptr) mrFreeOneShotCode(runner);
#ifdef CTRPORT_STACKPEAK
    void CtrStackpeak_report(const char* when);
    CtrStackpeak_report("room load");
#endif
    __real_CtrRoomload_prefetchRoom(cache, runner);
}
#endif

#ifdef CTRPORT_STACKPEAK
// TEST ONLY (build.sh stackpeak; never a release): each thread's stack high-water mark, for sizing the worker stacks
// (a stackpeak build keeps the full stack sizes: z_memreclaim.h's MEMRECLAIM_SMALL_STACKS is off). Every thread starts
// through ctr_memory.c's trampoline and CtrLab_runThread's chain; this link paints the thread's unused stack, below
// its frame, with a pattern, and the report finds the lowest word changed. libctru 2.7's threadCreate puts the stack
// right after its 0x21c B Thread (aligned to 8: 0x220 in) and keeps the stack's top at 0x218. A thread's last report
// is at its end: its stack is freed after that, so an ended thread's slot is only printed again, never read.
#define SP_TEXT __attribute__((noinline, section(".text_memreclaimtest")))
#define SP_CONST __attribute__((aligned(4), section(".rodata_memreclaimtest_in_text")))
#define SP_BSS __attribute__((section(".bss_memreclaimtest,\"aw\",%nobits @")))
#define SP_THREADS 16
#define SP_PATTERN 0x5AC3A53Cu
#define SP_STACK_AT 0x220u
#define SP_TOP_AT 0x218u

typedef struct {
    uintptr_t entry, base, top; // [base, top): the stack; entry 0: a free slot
    uint32_t peak;
    bool ended;
} SpThread;
static SP_BSS SpThread spThreads[SP_THREADS];
static SP_BSS int spBusy;

static const char spLine[] SP_CONST = "[stackpeak] %s: entry %08lx stack %lu B, peak %lu B (%lu%%)%s\n";
static const char spEnded[] SP_CONST = ", ended";
static const char spNone[] SP_CONST = "";
static const char spEnd[] SP_CONST = "thread end";

static SP_TEXT uint32_t spPeak(const SpThread* t) {
    const uint32_t* w = (const uint32_t*) t->base;
    const uint32_t* end = (const uint32_t*) t->top;
    while (end > w && *w == SP_PATTERN) w++;
    return (uint32_t) (t->top - (uintptr_t) w);
}

static SP_TEXT void spTake(void) {
    while (__atomic_exchange_n(&spBusy, 1, __ATOMIC_ACQUIRE) != 0) svcSleepThread(100 * 1000);
}

static SP_TEXT void spGive(void) {
    __atomic_store_n(&spBusy, 0, __ATOMIC_RELEASE);
}

static SP_TEXT void spLog(const char* when, SpThread* t) {
    if (!t->ended) {
        uint32_t peak = spPeak(t);
        if (peak > t->peak) t->peak = peak;
    }
    unsigned long size = (unsigned long) (t->top - t->base);
    logInfo(spLine, when, (unsigned long) t->entry, size, (unsigned long) t->peak,
            size > 0 ? (unsigned long) t->peak * 100ul / size : 0ul, t->ended ? spEnded : spNone);
}

void CtrStackpeak_report(const char* when);
SP_TEXT void CtrStackpeak_report(const char* when) {
    spTake();
    for (int i = 0; SP_THREADS > i; i++)
        if (spThreads[i].entry != 0) spLog(when, &spThreads[i]);
    spGive();
}

void __real_CtrLab_runThread(void (*entry)(void*), void* arg);
void CtrStackpeak_runThread(void (*entry)(void*), void* arg);
SP_TEXT void CtrStackpeak_runThread(void (*entry)(void*), void* arg) {
    Thread t = threadGetCurrent();
    SpThread* slot = nullptr;
    if (t != nullptr) {
        uintptr_t base = (uintptr_t) t + SP_STACK_AT;
        uintptr_t top = *(const uintptr_t*) ((const uint8_t*) t + SP_TOP_AT);
        uintptr_t sp = (uintptr_t) __builtin_frame_address(0);
        if (top > sp && sp > base + 1024u) {
            for (uint32_t* w = (uint32_t*) base; (uint32_t*) ((sp - 512u) & ~3u) > w; w++) *w = SP_PATTERN;
            spTake();
            for (int i = 0; SP_THREADS > i && slot == nullptr; i++)
                if (spThreads[i].entry == 0 || spThreads[i].ended) slot = &spThreads[i];
            if (slot != nullptr) *slot = (SpThread) { (uintptr_t) entry, base, top, 0, false };
            spGive();
        }
    }
    __real_CtrLab_runThread(entry, arg);
    if (slot != nullptr) {
        spTake();
        uint32_t peak = spPeak(slot);
        if (peak > slot->peak) slot->peak = peak;
        slot->ended = true;
        spLog(spEnd, slot);
        spGive();
    }
}
#endif
#endif
