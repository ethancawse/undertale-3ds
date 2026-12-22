#ifndef CTRPORT_CTR_FALLBACK_H
#define CTRPORT_CTR_FALLBACK_H

#include <stdbool.h>
#include <stdint.h>

// Keep these names in sync with tools/analysis/fallback_table.json.
// OPERA_PETAL_FALLBACK is log-only: the scanner grades its UNEXPECTED notices
// from aot_late_copy.h without a CtrFallback_note counter.
#define CTR_FALLBACK_NAMES(X) \
    X(AUDIO_DECODE_GAMECORE) \
    X(INPUT_TAKEOVER) \
    X(LEAD_ARRIVAL) \
    X(M0B_HOLD_HANDOVER) \
    X(M0B_ROUTE_HANDOVER) \
    X(LOG_LINES_DROPPED) \
    X(LINK_BYTES_DROPPED) \
    X(LINK_RECONNECT) \
    X(ROOMLOAD_BUDGET) \
    X(TEX_INPLAY_READ) \
    X(TEX_LEFT_FIRST_DRAW) \
    X(TEX_LINEAR_FLOOR_SHED) \
    X(ROOMLOAD_SFXSHED) \
    X(SEAM_REFUSED) \
    X(SOUNDPLAN_DROPPED) \
    X(AUDIO_STREAM_NO_RING) \
    X(AUDIO_STREAM_UNDERRUN) \
    X(AUDIO_HPL_APPCORE) \
    X(AUDIO_HPL_FAIL) \
    X(REND_GX_MIDFRAME) \
    X(REND_VRAM_TO_LINEAR) \
    X(SPLIT_GOES_ORIGINAL) \
    X(TEX_NO_PACKED_RAM) \
    X(ROOMPLAN_NO_RECORD) \
    X(TEX_THREAD_DEFAULT_CORE) \
    X(INPUT_NO_WORKER) \
    X(AUDIO_NO_OPENER) \
    X(AUDIO_NO_LOADER) \
    X(AUDIO_NO_READAHEAD) \
    X(AUDIO_SILENT) \
    X(AUDIO_ARENA_HEAP) \
    X(MEM_HEAP_TO_LINEAR) \
    X(TEX_OUT_OF_LINEAR) \
    X(TEX_PACK_DAMAGED) \
    X(REND_SLOW_LAYOUT) \
    X(REND_FLUSH_GSP) \
    X(REND_HALF_RES) \
    X(REND_RECORDED) \
    X(REND_DRAWS_DROPPED) \
    X(GPU_DROPPED_TRANSFERS) \
    X(SPLIT_NO_MEMORY) \
    X(SPLIT_LIFT_GUARD) \
    X(BYTECODE_IN_MEMORY) \
    X(DWKEEP_OFF) \
    X(FILES_RETRY) \
    X(AOT_MODULE_OFF) \
    X(BTL_K6_HEAP_SKIP) \
    X(ROSA_WATCHER_GAMECORE) \
    X(LOG_WRITER_GAMECORE) \
    X(TILE_DECODER_NONE) \
    X(BENCHFILE_IGNORED) \
    X(AOT_INTERPRETER_HANDOVER) \
    X(HAND_FRONT_DECLINE) \
    X(DP_HELD_GUARD_STALE) \
    X(DP_HELD_NO_PUBLISHER) \
    X(STOCK_FADE_BOTTOM_STATS_LOG) \
    X(STOCK_FADE_TOP_STATS_LOG) \
    X(STOCK_FADE_BENCH_CONSOLE) \
    X(STOCK_FADE_MENU_CONSOLE) \
    X(STOCK_FADE_SAVE_CONSOLE) \
    X(STOCK_FADE_UNKNOWN_YIELD) \
    X(STOCK_FADE_SPRITE_SAMPLE_LIMIT) \
    X(STOCK_FADE_SPRITE_TILE_UNAVAILABLE) \
    X(OLD_SOUND_PACK) \
    X(CRISP_TEXT_REFERENCE)

typedef enum {
#define CTR_FALLBACK_ID(name) CTR_FALLBACK_##name,
    CTR_FALLBACK_NAMES(CTR_FALLBACK_ID)
#undef CTR_FALLBACK_ID
    CTR_FALLBACK_COUNT
} CtrFallbackId;

#ifdef CTRPORT_FALLSCAN
#include <stdio.h>

// The only API called from a fallback path. No allocation, lock or logging.
void CtrFallback_note(CtrFallbackId id);

// Called from main and before creating any worker. The state lives until exit.
void CtrFallback_prepare(void);
// Returns -1 when the runtime cannot report the executing core.
int CtrFallback_currentCore(void);
uint32_t CtrFallback_threadAttempt(void);
void CtrFallback_threadCreated(uint32_t attempt, uintptr_t entry, int core, bool created);
void CtrFallback_threadRunning(uint32_t attempt, uintptr_t entry, int core);

// Main thread only. Scene windows follow the benchmark's measurement boundaries.
void CtrFallback_sessionStart(void);
void CtrFallback_beginFrame(uint32_t frame);
void CtrFallback_endFrame(void);
void CtrFallback_reportOutside(void);
void CtrFallback_beginWindow(void);
void CtrFallback_report(const char* scene);
void CtrFallback_writeResults(FILE* file);
#else
#define CtrFallback_note(id) ((void) 0)
#endif

#endif
