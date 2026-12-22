// cdtopup's counts (UNDERTALE only, CMakeLists.txt): selfvars_pool_empty, counted at
// colline_gm14.c's one malloc (z_cdtopup_redirect.h, forced into that file alone), and the [pool] line, printed in the
// [perf] block every 5 s (main.c's call of CtrPacer_logLevelStats, wrapped). colline_gm14.c's cdTopupStep counts the
// rest; z_cdtopup.h names every field.
//
// No silent paths: a creation that finds its pool empty takes malloc or calloc as it did before
// the pools. That is EXPECTED in a burst, and counted here so a peak's misses show (instpool_empty, selfvars_pool_empty;
// the latter counts exhausted self-variable blocks). A top-up the slack guard refuses, a frame that tops up and then ends
// within 2 ms of its due vblank or starts its next slot late, and an allocation that fails are counted too; the last
// three are unexpected. A 5 s window with nothing to count prints nothing.
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "int_rvalue_hashmap.h"
#include "log.h"
#include "z_cdtopup.h"

#define CDTOPUP_CODE __attribute__((noinline, section(".text_cdtopup")))
#define CDTOPUP_BSS __attribute__((section(".bss_cdtopup,\"aw\",%nobits @")))
#define CDTOPUP_RO __attribute__((section(".rodata_cdtopup_in_text"), aligned(4)))
#define CDTOPUP_TICKS_PER_MS 268111.856

CdtopupStats cdtopupStats CDTOPUP_BSS;
static uint32_t cdtopupLastServed CDTOPUP_BSS, cdtopupLastEmpty CDTOPUP_BSS;

static const char cdtopupLine[] CDTOPUP_RO =
    "[pool] frame %ld: instpool %lu served, instpool_empty %lu (EXPECTED; most %lu in a Step, frame %ld %s); "
    "selfvars_pool_empty 8/16/32 %lu/%lu/%lu (EXPECTED; most %lu, frame %ld %s); top-up %lu blocks + %lu tables in %lu "
    "Steps (most %lu, frame %ld %s), refused for slack %lu, no clock %lu; topped frames' least margin %.2f ms (frame %ld "
    "%s), under 2 ms %lu, next slot late %lu, failed %lu+%lu (these three unexpected)\n";
static const char cdtopupNone[] CDTOPUP_RO = "-";

static void* allocateLearnedTable(size_t size);
void* Cdtopup_malloc(size_t size) CDTOPUP_CODE;
void* Cdtopup_malloc(size_t size) {
    // cdInstanceCreate's malloc: a learned 8, 16 or 32-entry table here means its pool was empty.
    for (uint32_t k = 0; 3 > k; k++) {
        if (size == ((size_t) 8 << k) * sizeof(IntRValueEntry)) cdtopupStats.selfvarsEmpty[k]++;
    }
    return allocateLearnedTable(size);
}

// Keep the existing allocator entry and refill counters in their release slots.
uint32_t cdtopupPreallocFailed __attribute__((section(".bss_silentaudit,\"aw\",%nobits @")));
static __attribute__((noinline, section(".text_silentaudit_poolfail"))) void* allocateLearnedTable(size_t size) {
    void* entries = malloc(size);
    if (entries == NULL) ++cdtopupPreallocFailed;
    return entries;
}

void __real_CtrPacer_logLevelStats(void);
void __wrap_CtrPacer_logLevelStats(void) CDTOPUP_CODE;
void __wrap_CtrPacer_logLevelStats(void) {
    __real_CtrPacer_logLevelStats();
    CdtopupStats* s = &cdtopupStats;
    uint32_t served = instpoolServed - cdtopupLastServed, empty = instpoolEmpty - cdtopupLastEmpty;
    uint32_t self = s->selfvarsEmpty[0] + s->selfvarsEmpty[1] + s->selfvarsEmpty[2];
    if (served == 0 && empty == 0 && self == 0 && s->blocks == 0 && s->tables == 0 && s->refused == 0 && s->unknown == 0 &&
        s->tight == 0 && s->lateAfter == 0 && s->failed == 0 && instpoolFailed == 0)
        return;
    bool margin = s->steps != 0 && s->marginRoom != NULL;
    logInfo(cdtopupLine, (long) s->frame, (unsigned long) served, (unsigned long) empty, (unsigned long) s->instMost,
            (long) s->instMostFrame, s->instMostRoom != NULL ? s->instMostRoom : cdtopupNone,
            (unsigned long) s->selfvarsEmpty[0], (unsigned long) s->selfvarsEmpty[1], (unsigned long) s->selfvarsEmpty[2],
            (unsigned long) s->selfMost, (long) s->selfMostFrame, s->selfMostRoom != NULL ? s->selfMostRoom : cdtopupNone,
            (unsigned long) s->blocks, (unsigned long) s->tables, (unsigned long) s->steps, (unsigned long) s->stepMost,
            (long) s->stepMostFrame, s->stepMostRoom != NULL ? s->stepMostRoom : cdtopupNone, (unsigned long) s->refused,
            (unsigned long) s->unknown, margin ? (double) s->marginLeast / CDTOPUP_TICKS_PER_MS : 0.0,
            (long) s->marginFrame, margin ? s->marginRoom : cdtopupNone, (unsigned long) s->tight,
            (unsigned long) s->lateAfter, (unsigned long) s->failed, (unsigned long) instpoolFailed);
    cdtopupLastServed = instpoolServed;
    cdtopupLastEmpty = instpoolEmpty;
    int32_t frame = s->frame;
    *s = (CdtopupStats) {0};
    s->frame = frame;
}
