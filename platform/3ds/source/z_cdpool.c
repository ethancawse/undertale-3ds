// cdpool (FS_POOL; UNDERTALE Old only, CMakeLists.txt): the selfVars table pools keep 80
// tables a size instead of 24, so the top-up between volleys keeps a whole burst's tables ready. The heaviest battle
// attacks make 30-70 instances in a few frames (measured on Old 2DS); 80 x 56 x 24 B = 105 KiB at most,
// held between rooms as before. New keeps 24 tables a size (colline_gm14.c alone).
//
// Where (everything already placed keeps its place): engine/src/colline_gm14.c's
// cdInstanceCreate, cdFreeSelfVars and cdTopupStep and its statics keep their places, sizes and bytes. This file holds
// copies of the three functions (CdPool_instanceCreate, CdPool_freeSelfVars, CdPool_topupStep) with the pool 80 deep,
// in its own appended late areas (late_reserve.ld's .late.text.cdpool; .bss_cdpool in late .bss). CMakeLists.txt points
// the three calls at the copies: runner.c's create, instance.c's free and swkbd's real Runner_step. The copies use
// colline_gm14.c's per-object sizes and pool counts in place (CdPool_capLog2, CdPool_counts: global names for its
// statics, given at that file's end under CTRPORT_CDPOOL), and keep the tables themselves here, 80 a size; the frozen
// 24-deep table (288 B) stays in its place unused. The old functions stay linked in their slots, unreached
// (--undefined), so nothing after them moves.
//
// Exact: each copy is colline_gm14.c's function with these names and CD_POOL_DEPTH 80 (tools/analysis/
// test_cdpool_copy.py compares the texts, then runs the copies on the host). The pools give a freed instance's table to
// the next instance of an object whose last map had its size, filled with the empty key as a fresh one is; only which
// block an instance gets changes (colline_gm14.c says why that is exact). Its malloc goes through Cdtopup_malloc, as
// colline_gm14.c's does (z_cdtopup_redirect.h, forced into this file too), so selfvars_pool_empty counts the same.
// Visible: [pool] in the [perf] block (z_cdtopup.c), as before.
#if defined(ENABLE_WAD16)
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "runner.h"
#include "z_cdtopup.h"

#define CD_CAP_OBJECTS 2048
#define CD_POOL_MIN 3
#define CD_POOL_MAX 5
#define CD_POOL_FROZEN_DEPTH 24 // colline_gm14.c's CD_POOL_DEPTH: its table, unused here
#define CD_POOL_DEPTH 80
#define CD_POOL_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_cdpool")))
#define CD_POOL_BSS __attribute__((section(".bss_cdpool,\"aw\",%nobits @")))
_Static_assert(CD_POOL_DEPTH <= UINT8_MAX, "the pool counts are colline_gm14.c's uint8_t");

// colline_gm14.c's statics, in place (CTRPORT_CDPOOL; that file asserts these sizes).
extern uint8_t CdPool_capLog2[CD_CAP_OBJECTS / 2];
extern uint8_t CdPool_counts[CD_POOL_MAX - CD_POOL_MIN + 1];
static IntRValueEntry* cdpPool[CD_POOL_MAX - CD_POOL_MIN + 1][CD_POOL_DEPTH] CD_POOL_BSS;

Instance* CdPool_instanceCreate(uint32_t instanceId, int32_t objectIndex, GMLReal x, GMLReal y);
void CdPool_freeSelfVars(IntRValueHashMap* map);

CD_POOL_CODE Instance* CdPool_instanceCreate(uint32_t instanceId, int32_t objectIndex,
                                             GMLReal x, GMLReal y) {
    Instance* inst = Instance_create(instanceId, objectIndex, x, y);
    uint32_t object = (uint32_t) objectIndex;
    if (CD_CAP_OBJECTS > object) {
        uint32_t k = (uint32_t) (CdPool_capLog2[object / 2] >> (object % 2 * 4)) & 15u;
        if (k != 0) {
            uint32_t capacity = 1u << k;
            IntRValueEntry* entries = nullptr;
            if (k >= CD_POOL_MIN && CD_POOL_MAX >= k && CdPool_counts[k - CD_POOL_MIN] != 0)
                entries = cdpPool[k - CD_POOL_MIN][--CdPool_counts[k - CD_POOL_MIN]];
            else
                entries = (IntRValueEntry*) malloc(capacity * sizeof(IntRValueEntry));
            if (entries != nullptr) {
                memset(entries, 0xFF, capacity * sizeof(IntRValueEntry)); // every key the empty sentinel, as allocEmpty
                inst->selfVars.entries = entries;
                inst->selfVars.capacity = capacity;
                inst->selfVars.mask = capacity - 1;
                inst->selfVars.count = 0;
            }
        }
    }
    return inst;
}

CD_POOL_CODE void CdPool_freeSelfVars(IntRValueHashMap* map) {
    const Instance* inst = (const Instance*) (const void*) ((const char*) map - offsetof(Instance, selfVars));
    uint32_t object = (uint32_t) inst->objectIndex, capacity = map->capacity, k = 0;
    if (CD_CAP_OBJECTS > object) {
        while (capacity > 1u) {
            capacity >>= 1;
            k++;
        }
        if (k > 15) k = 0; // past 32,768 entries: start empty
        uint8_t* cell = &CdPool_capLog2[object / 2];
        uint32_t shift = object % 2 * 4;
        *cell = (uint8_t) ((*cell & ~(15u << shift)) | (k << shift));
        if (map->entries != nullptr && k >= CD_POOL_MIN && CD_POOL_MAX >= k && CD_POOL_DEPTH > CdPool_counts[k - CD_POOL_MIN]) {
            for (uint32_t i = 0; map->capacity > i; i++) {
                if (map->entries[i].key != INT_RVALUE_HASHMAP_EMPTY_KEY) RValue_free(&map->entries[i].value);
            }
            cdpPool[k - CD_POOL_MIN][CdPool_counts[k - CD_POOL_MIN]++] = map->entries;
            map->entries = nullptr;
            map->capacity = 0;
            map->mask = 0;
            map->count = 0;
            return;
        }
    }
    IntRValueHashMap_freeAllValues(map);
}

// The top-up (colline_gm14.c's cdTopupStep says why, when and how it is exact), filling the pools above to 80.
#include <3ds/types.h>
#include <3ds/svc.h>
#define CD_TOPUP_BLOCKS 24u
#define CD_TOPUP_TABLES 24u
#define CD_TOPUP_TICKS_PER_MS 268112u
#define CD_TOPUP_MARGIN_TICKS (4u * CD_TOPUP_TICKS_PER_MS)
#define CD_TOPUP_TIGHT_TICKS (2u * CD_TOPUP_TICKS_PER_MS)
#define CD_TOPUP_REST_MAX_TICKS (200u * CD_TOPUP_TICKS_PER_MS) // past this, the last frame's end is not this one's
#define CD_TOPUP_CODE __attribute__((noinline, section(".text_cdpool")))
#define CD_TOPUP_BSS CD_POOL_BSS
#define CD_TOPUP_RO __attribute__((section(".rodata_cdpool_in_text"), aligned(4)))
#define CD_POOLS (CD_POOL_MAX - CD_POOL_MIN + 1)

static struct {
    uint8_t wanted[CD_POOLS]; // a creation drew on this pool since it was last full
    uint8_t next;             // the pool the next table goes to first
    uint8_t valid;            // lastFrame and lastExit are the last Step's
    uint8_t topped;           // the last Step made something: measure its frame's end
    uint8_t failedLogged;
    int32_t lastFrame;        // runner->frameCount before the last Step
    uint32_t lastExit;        // when the last Step (and its top-up) returned
    uint32_t lastLate;        // the pacer's late count then
    uint32_t toppedDue;       // the topped frame's due vblank
    int32_t toppedFrame;
    const char* toppedRoom;
} cdpt CD_TOPUP_BSS;
static const char cdpFailedMessage[] CD_TOPUP_RO =
    "cdtopup: malloc could not make a selfVars table ahead; that pool waits for the next creation (unexpected)\n";

void* cdRawMalloc(size_t size) __asm__("malloc"); // malloc itself: this file's other malloc counts (z_cdtopup_redirect.h)
void __real_Runner_step(Runner* runner);
void CdPool_topupStep(Runner* runner) CD_TOPUP_CODE;
void CdPool_topupStep(Runner* runner) {
    CdtopupStats* s = &cdtopupStats;
    CdtopupClock clock;
    CtrPacer_cdtopupClock(&clock);
    int32_t frame = runner->frameCount;
    // The last frame: its time from its Step's end to its work's end, and, if it topped up, its margin.
    int32_t rest = -1;
    if (cdpt.valid && frame == cdpt.lastFrame + 1) {
        uint32_t r = clock.end - cdpt.lastExit;
        if (CD_TOPUP_REST_MAX_TICKS > r) rest = (int32_t) r;
    }
    if (cdpt.topped) {
        cdpt.topped = 0;
        if (rest >= 0) {
            int32_t margin = (int32_t) (cdpt.toppedDue - clock.end);
            if (s->marginRoom == NULL || s->marginLeast > margin) {
                s->marginLeast = margin;
                s->marginFrame = cdpt.toppedFrame;
                s->marginRoom = cdpt.toppedRoom;
            }
            if ((int32_t) CD_TOPUP_TIGHT_TICKS > margin) s->tight++;
        }
        if (clock.late != cdpt.lastLate) s->lateAfter++;
    }

    uint8_t before[CD_POOLS];
    uint32_t selfBefore[CD_POOLS];
    memcpy(before, CdPool_counts, sizeof(before));
    memcpy(selfBefore, s->selfvarsEmpty, sizeof(selfBefore));
    uint32_t instBefore = instpoolEmpty, id = runner->nextInstanceId;
    const Room* room = runner->currentRoom;
    __real_Runner_step(runner);
    const char* roomName = runner->currentRoom != nullptr ? runner->currentRoom->name : nullptr;
    s->frame = runner->frameCount;

    uint32_t instMiss = instpoolEmpty - instBefore, selfMiss = 0;
    bool want = instpoolWanted != 0;
    for (uint32_t i = 0; CD_POOLS > i; i++) {
        uint32_t miss = s->selfvarsEmpty[i] - selfBefore[i];
        selfMiss += miss;
        if (before[i] > CdPool_counts[i] || miss != 0) cdpt.wanted[i] = 1;
        if (CdPool_counts[i] >= CD_POOL_DEPTH) cdpt.wanted[i] = 0;
        if (cdpt.wanted[i] != 0) want = true;
    }
    if (instMiss > s->instMost) {
        s->instMost = instMiss;
        s->instMostFrame = s->frame;
        s->instMostRoom = roomName;
    }
    if (selfMiss > s->selfMost) {
        s->selfMost = selfMiss;
        s->selfMostFrame = s->frame;
        s->selfMostRoom = roomName;
    }

    if (want && runner->nextInstanceId == id && runner->currentRoom == room) {
        if (rest < 0 || (!clock.exact && clock.late != cdpt.lastLate)) {
            s->unknown++;
        } else {
            uint32_t blocks = 0, tables = 0;
            for (;;) {
                uint32_t now = (uint32_t) svcGetSystemTick();
                if ((int32_t) CD_TOPUP_MARGIN_TICKS > (int32_t) (clock.due - now - (uint32_t) rest)) break;
                bool any = false;
                if (CD_TOPUP_BLOCKS > blocks && Instpool_topupOne()) {
                    blocks++;
                    any = true;
                }
                for (uint32_t j = 0; CD_TOPUP_TABLES > tables && CD_POOLS > j; j++) {
                    uint32_t i = (cdpt.next + j) % CD_POOLS;
                    if (cdpt.wanted[i] == 0) continue;
                    if (CdPool_counts[i] >= CD_POOL_DEPTH) {
                        cdpt.wanted[i] = 0;
                        continue;
                    }
                    IntRValueEntry* entries = (IntRValueEntry*) cdRawMalloc((1u << (i + CD_POOL_MIN)) * sizeof(IntRValueEntry));
                    if (entries == nullptr) {
                        s->failed++;
                        if (cdpt.failedLogged == 0) logWarn(cdpFailedMessage);
                        cdpt.failedLogged = 1;
                        cdpt.wanted[i] = 0;
                        continue;
                    }
                    cdpPool[i][CdPool_counts[i]++] = entries;
                    if (CdPool_counts[i] >= CD_POOL_DEPTH) cdpt.wanted[i] = 0;
                    tables++;
                    cdpt.next = (uint8_t) ((i + 1) % CD_POOLS);
                    any = true;
                    break;
                }
                if (!any) break;
            }
            uint32_t made = blocks + tables;
            if (made == 0 && (instpoolWanted != 0 || cdpt.wanted[0] || cdpt.wanted[1] || cdpt.wanted[2])) {
                s->refused++;
            } else if (made != 0) {
                s->blocks += blocks;
                s->tables += tables;
                s->steps++;
                if (made > s->stepMost) {
                    s->stepMost = made;
                    s->stepMostFrame = s->frame;
                    s->stepMostRoom = roomName;
                }
                cdpt.topped = 1;
                cdpt.toppedDue = clock.due;
                cdpt.toppedFrame = s->frame;
                cdpt.toppedRoom = roomName;
            }
        }
    }
    cdpt.lastFrame = frame;
    cdpt.lastLate = clock.late;
    cdpt.valid = 1;
    cdpt.lastExit = (uint32_t) svcGetSystemTick();
}
#endif /* ENABLE_WAD16 */
