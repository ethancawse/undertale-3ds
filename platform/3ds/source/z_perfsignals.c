// Cold startup and pacing-window reports for UNDERTALE.
#ifdef ENABLE_WAD16
#include <3ds.h>
#include <string.h>

#include "ctr_exit_log_state.h"
#include "ctr_perfsignals.h"
#include "ctr_frame_pacer.h"
#include "ctr_gpu_queue.h"
#include "ctr_log.h"
#include "ctr_menu.h"
#include "ctr_startup_clock.h"
#include "ctr_textures.h"
#include "runner.h"

#define PERF_COLD __attribute__((section(".text_perfsignals_cold")))
#define PERF_RO __attribute__((section(".rodata_perfsignals_in_text")))
#define PERF_BSS __attribute__((section(".bss_perfsignals,\"aw\",%nobits @")))
#define PERF_NOTE __attribute__((section(".text_perfsignals")))

enum { CoreAbsent, CoreRefused, CoreQueryFailed, CoreReasonCount };
static CtrPerfWindowCount writerCore[CoreReasonCount] PERF_BSS;
static CtrPerfWindowCount decoderCore[CoreReasonCount] PERF_BSS;
static u32 perfWriterThreadId PERF_BSS;

static inline void noteCorePlacement(CtrPerfWindowCount* count) {
    count->firstFrame = -1;
    ++count->count;
}

PERF_COLD Thread CtrPerf_startWriter(ThreadFunc entry, void* arg, size_t stack, int priority, int core, bool detached) {
    Thread thread = threadCreate(entry, arg, stack, priority, core, detached);
    if (thread != NULL) {
        // Publish the wait recorder's identity without changing the frozen writer main.
        u32 id = 0;
        if (R_FAILED(svcGetThreadId(&id, threadGetHandle(thread)))) id = 0;
        __atomic_store_n(&perfWriterThreadId, id, __ATOMIC_RELAXED);
        if (core == -2) {
            bool isNew3ds = false;
            Result rc = APT_CheckNew3DS(&isNew3ds);
            noteCorePlacement(&writerCore[R_FAILED(rc) ? CoreQueryFailed : isNew3ds ? CoreRefused : CoreAbsent]);
        }
    }
    return thread;
}

PERF_COLD Result CtrPerf_checkDecoderCore(bool* isNew3ds) {
    Result rc = APT_CheckNew3DS(isNew3ds);
    if (!*isNew3ds) noteCorePlacement(&decoderCore[R_FAILED(rc) ? CoreQueryFailed : CoreAbsent]);
    return rc;
}

PERF_COLD Thread CtrPerf_startTileDecoder(ThreadFunc entry, void* arg, size_t stack, int priority, int core, bool detached) {
    Thread thread = threadCreate(entry, arg, stack, priority, core, detached);
    if (thread == NULL) noteCorePlacement(&decoderCore[CoreRefused]);
    return thread;
}

static const char writerReasons[][13] PERF_RO = {
    [CtrWriterContext] = "context", [CtrWriterVariable] = "variable", [CtrWriterString] = "string",
    [CtrWriterVtext] = "vtext", [CtrWriterLanguage] = "language", [CtrWriterCamera] = "camera",
    [CtrWriterNonAscii] = "non-ascii", [CtrWriterLength] = "length", [CtrWriterText] = "text-control",
    [CtrWriterForced] = "forced"
};
static const char writerWindow[] PERF_RO = "[audit] window HAND_FRONT_DECLINE %s n=%lu +%lu first_frame=%ld reason=%s code=%ld\n";
static const char writerExpected[] PERF_RO = "EXPECTED";
static const char writerUnexpected[] PERF_RO = "UNEXPECTED";
static const char writerCoreWindow[] PERF_RO = "[audit] window LOG_WRITER_GAMECORE %s n=%lu +%lu first_frame=%ld core2=%s\n";
static const char decoderCoreWindow[] PERF_RO = "[audit] window TILE_DECODER_NONE %s n=%lu +%lu first_frame=%ld core2=%s\n";
static const char coreReasons[][13] PERF_RO = {"absent", "refused", "query-failed"};
static const char ringWaitWindow[] PERF_RO = "[pace] GPU_RING_BEGIN_WAIT UNEXPECTED n=%lu +%lu first_frame=%ld "
                                           "reason=%s previous_words=%lu-%lu/%lu\n";

CtrWriterDeclines CtrPerf_writerDeclines PERF_BSS;

static struct {
    uint32_t reported;
    int32_t firstFrame;
    const char* reason;
    unsigned long start, end, words;
} ringWait PERF_BSS;

Runner* CtrHeldslow_liveRunner(void);

PERF_NOTE void CtrPerf_noteRingBeginWait(const char* legacyFormat, const char* reason, unsigned long start, unsigned long end, unsigned long words) {
    (void) legacyFormat; // Retain the original log call's register setup and format slot in strict layouts.
    if (ringWait.reason != NULL) return;
    Runner* runner = CtrHeldslow_liveRunner();
    ringWait.firstFrame = runner ? runner->frameCount : -1;
    ringWait.reason = reason;
    ringWait.start = start;
    ringWait.end = end;
    ringWait.words = words;
}

PERF_COLD bool CtrPerf_reportRingBeginWaits(uint32_t count) {
    uint32_t delta = count - ringWait.reported;
    if (delta == 0) return true;
    if (!CtrPerf_tryLog(ringWaitWindow, (unsigned long) count, (unsigned long) delta, (long) ringWait.firstFrame,
                        ringWait.reason, ringWait.start, ringWait.end, ringWait.words)) return false;
    ringWait.reported = count;
    ringWait.reason = NULL;
    return true;
}

typedef struct {
    CtrPerfWindowCount count;
    double maxMs;
} TileLoadFrames;

static struct {
    CtrTextureCache* cache;
    uint32_t sampledFrame;
    uint32_t statsDeferred;
    TileLoadFrames entry, play;
#ifdef CTRPORT_STORYFILL
    TileLoadFrames story; // the boot story's fill-in (z_bootfast.c): its tile loads are expected
#endif
} tileFrames PERF_BSS;

// Reuse the texture cache's existing main-thread registration and teardown calls.
PERF_NOTE void CtrPerf_setTextureCache(CtrHeapReliever reliever, void* context) {
    CtrMemory_setHeapReliever(reliever, context);
    tileFrames.cache = context;
    tileFrames.sampledFrame = UINT32_MAX;
}

static PERF_NOTE void noteTileFrame(CtrTextureCache* cache) {
    if (cache != tileFrames.cache) return;
    uint32_t frame = cache->frame;
    if (frame == tileFrames.sampledFrame) return;
    tileFrames.sampledFrame = frame;
    // Prefetch stamps the frame of a room transition. Its first draw can be in that frame or the next.
    TileLoadFrames* frames = frame - cache->roomStartFrame <= 1 ? &tileFrames.entry : &tileFrames.play;
#ifdef CTRPORT_STORYFILL
    bool CtrBootfast_fillInFrame(uint32_t frame);
    if (frames == &tileFrames.play && CtrBootfast_fillInFrame(frame)) frames = &tileFrames.story;
#endif
    if (frames->count.count == frames->count.reported) {
        Runner* runner = CtrHeldslow_liveRunner();
        frames->count.firstFrame = runner ? runner->frameCount : -1;
    }
    ++frames->count.count;
    double ms = (double) cache->frameLoadNanos / 1e6;
    if (ms > frames->maxMs) frames->maxMs = ms;
}

void __real_CtrTextures_beginFrame(CtrTextureCache* cache, uint32_t frame);

PERF_NOTE void CtrPerf_beginTextureFrame(CtrTextureCache* cache, uint32_t frame) {
    if (cache->frameLoadNanos >= CTR_PERF_TILE_FRAME_NS) noteTileFrame(cache);
    __real_CtrTextures_beginFrame(cache, frame);
}

#if !defined(CTRPORT_TARGET_O3DS) && !defined(CTRPORT_ROOMPLAN_RECORDER)
void __wrap_CtrTextures_beginFrame(CtrTextureCache* cache, uint32_t frame)
    __attribute__((alias("CtrPerf_beginTextureFrame")));
#endif

static const char tileWindowSuffix[] PERF_RO =
    "; stats_deferred=%lu; TILE_LOAD_FRAME EXPECTED n=%lu +%lu first_frame=%ld max_ms=%.2f phase=entry"
    "; TILE_LOAD_FRAME UNEXPECTED n=%lu +%lu first_frame=%ld max_ms=%.2f phase=play\n";
static const char tileExitLine[] PERF_RO = "Textures: shutdown";
static const char tileExitFormat[] PERF_RO = "%s";
#ifdef CTRPORT_STORYFILL
static const char tileStorySegment[] PERF_RO = "; TILE_LOAD_FRAME EXPECTED n=%lu +%lu first_frame=%ld max_ms=%.2f phase=storyfill";
#endif

static PERF_COLD void tileWindow(char* dest, size_t capacity, const char* format) {
    CtrTextureCache* cache = tileFrames.cache;
    if (cache != NULL && cache->frameLoadNanos >= CTR_PERF_TILE_FRAME_NS) noteTileFrame(cache);
    size_t len = strlen(format);
    if (len != 0 && format[len - 1] == '\n') --len;
    memcpy(dest, format, len);
#ifdef CTRPORT_STORYFILL
    TileLoadFrames* story = &tileFrames.story;
    uint32_t filled = story->count.count - story->count.reported;
    int storyLen = snprintf(dest + len, capacity - len, tileStorySegment, (unsigned long) story->count.count,
                            (unsigned long) filled, filled ? (long) story->count.firstFrame : -1L, story->maxMs);
    if (storyLen > 0) len += (size_t) storyLen < capacity - len ? (size_t) storyLen : capacity - len - 1;
#endif
    TileLoadFrames* entry = &tileFrames.entry;
    TileLoadFrames* play = &tileFrames.play;
    uint32_t entries = entry->count.count - entry->count.reported;
    uint32_t played = play->count.count - play->count.reported;
    snprintf(dest + len, capacity - len, tileWindowSuffix,
             (unsigned long) tileFrames.statsDeferred,
             (unsigned long) entry->count.count, (unsigned long) entries, entries ? (long) entry->count.firstFrame : -1L, entry->maxMs,
             (unsigned long) play->count.count, (unsigned long) played, played ? (long) play->count.firstFrame : -1L, play->maxMs);
}

static PERF_COLD void tileWindowPublished(void) {
    tileFrames.statsDeferred = 0;
    tileFrames.entry.count.reported = tileFrames.entry.count.count;
    tileFrames.play.count.reported = tileFrames.play.count.count;
    tileFrames.entry.maxMs = tileFrames.play.maxMs = 0;
#ifdef CTRPORT_STORYFILL
    tileFrames.story.count.reported = tileFrames.story.count.count;
    tileFrames.story.maxMs = 0;
#endif
}

PERF_COLD void CtrPerf_logTextureStats(const char* format, ...) {
    char line[640];
    tileWindow(line, sizeof(line), format);
    va_list va;
    va_start(va, format);
    bool queued = CtrPerf_tryVLog(line, va);
    va_end(va);
    if (queued) tileWindowPublished();
    else ++tileFrames.statsDeferred;
}

typedef struct {
    CtrPerfWindowCount count;
    uint64_t ticks, maxTicks;
} LogWait;

enum { LogLockWriter, LogLockLink, LogLockCount };
enum { LogWaitShort, LogWaitLong, LogWaitClassCount };
static LogWait logLockWaits[LogLockCount][LogWaitClassCount] PERF_BSS;

static inline u32 logThreadId(void) {
    u32 thread = 0;
    svcGetThreadId(&thread, CUR_THREAD_HANDLE);
    return thread;
}

static inline bool isLogMainThread(void) {
    u32 thread = logThreadId();
    return thread && thread == *CtrPerf_logSources.mainThreadId;
}

static inline void noteGameCount(CtrPerfWindowCount* count) {
    if (count->count == count->reported) {
        Runner* runner = CtrHeldslow_liveRunner();
        count->firstFrame = runner ? runner->frameCount : -1;
    }
    ++count->count;
}

static PERF_NOTE void noteLogWait(LogWait* wait, uint64_t ticks) {
    noteGameCount(&wait->count);
    wait->ticks += ticks;
    if (ticks > wait->maxTicks) wait->maxTicks = ticks;
}

enum { LogRoomBoot, LogRoomShort, LogRoomLong, LogRoomClassCount };
enum { LogPollLimit = WRITER_WAIT_NS / WRITER_POLL_NS, LogSyncPending = LogPollLimit + 1 };
static LogWait logRoomWaits[LogRoomClassCount] PERF_BSS;
static struct {
    uint64_t from;
    // Main-thread poll count, or LogSyncPending after a timed-out line.
    uint32_t polls;
    bool timed;
} logPost PERF_BSS;
static CtrPerfWindowCount logSyncWrites PERF_BSS;

typedef struct {
    uint32_t sequence, count, totalLo, totalHi, lastLo, lastHi;
    uint32_t reported;
    uint64_t reportedUs;
} WorkerLinkWait;
static WorkerLinkWait workerLinkWaits[LogWaitClassCount] PERF_BSS;

// The writer is the sole producer. The reporting thread takes one versioned
// snapshot of cumulative counters, so neither thread blocks for the probe.
static PERF_NOTE void noteWorkerLinkWait(unsigned kind, uint64_t ticks) {
    WorkerLinkWait* wait = &workerLinkWaits[kind];
    uint64_t total = (uint64_t) (ticks * 1000.0 / CPU_TICKS_PER_MSEC) + __atomic_load_n(&wait->totalLo, __ATOMIC_RELAXED) +
                     ((uint64_t) __atomic_load_n(&wait->totalHi, __ATOMIC_RELAXED) << 32);
    uint64_t last = CtrStartup_elapsedUs();
    __atomic_add_fetch(&wait->sequence, 1, __ATOMIC_ACQ_REL);
    __atomic_store_n(&wait->totalLo, (uint32_t) total, __ATOMIC_RELAXED);
    __atomic_store_n(&wait->totalHi, (uint32_t) (total >> 32), __ATOMIC_RELAXED);
    __atomic_store_n(&wait->lastLo, (uint32_t) last, __ATOMIC_RELAXED);
    __atomic_store_n(&wait->lastHi, (uint32_t) (last >> 32), __ATOMIC_RELAXED);
    __atomic_add_fetch(&wait->count, 1, __ATOMIC_RELAXED);
    __atomic_add_fetch(&wait->sequence, 1, __ATOMIC_RELEASE);
}

// Only called when the normal post loop is short of ring space. Start timing
// with the first sleep, and keep the original sleep and retry budget.
PERF_NOTE void CtrPerf_logRingSleep(s64 timeout) {
    if (isLogMainThread()) {
        uint32_t polls = __atomic_load_n(&logPost.polls, __ATOMIC_RELAXED);
        if (polls == 0 || polls == LogSyncPending) {
            polls = 0;
            logPost.from = svcGetSystemTick();
            logPost.timed = *CtrPerf_logSources.frameTimed;
        }
        __atomic_store_n(&logPost.polls, polls + 1, __ATOMIC_RELAXED);
    }
    svcSleepThread(timeout);
}

PERF_NOTE LogPostResult CtrPerf_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable) {
    LogPostResult result = CtrPerf_logSources.post(kind, payload, size, forConsole, droppable);
    uint32_t polls = __atomic_load_n(&logPost.polls, __ATOMIC_RELAXED);
    if (polls == 0 || !isLogMainThread()) return result;
    uint32_t next = 0;
    if (polls != LogSyncPending) {
        uint64_t ticks = svcGetSystemTick() - logPost.from;
        noteLogWait(&logRoomWaits[!logPost.timed ? LogRoomBoot : ticks < 2 * CPU_TICKS_PER_MSEC ? LogRoomShort : LogRoomLong], ticks);
        if (kind == RECORD_LINE && result == LOG_POST_SYNC && polls == LogPollLimit) next = LogSyncPending;
    }
    __atomic_store_n(&logPost.polls, next, __ATOMIC_RELAXED);
    return result;
}

// The normal platformLog synchronous line route, after its record failed to
// queue. A missing/stopped writer and the worker's own direct writes have no
// room timeout unless they actually went through the polling loop.
PERF_NOTE void CtrPerf_logSyncLine(logType type, u8 flags, PrintConsole* target, const char* text) {
    if (__atomic_load_n(&logPost.polls, __ATOMIC_RELAXED) == LogSyncPending && isLogMainThread()) {
        __atomic_store_n(&logPost.polls, 0, __ATOMIC_RELAXED);
        if (*CtrExit_logState.file != NULL) {
            noteGameCount(&logSyncWrites);
        }
    }
    CtrPerf_logSources.writeLine(type, flags, target, text);
}

Result CtrExitWait_svcArbitrateAddressNoTimeout(Handle arbiter, u32 address, ArbitrationType type, s32 value);

// The libctru LightLock fast path never calls this service. Time its wait
// action only, and only on the existing logger's writer and link addresses.
#ifdef CTRPORT_EXITSAFE_EXTERNAL_WAITS
#define PERF_ARBITER CtrPerf_noteArbiter
Result PERF_ARBITER(Handle arbiter, u32 address, ArbitrationType type, s32 value);
#else
#define PERF_ARBITER __wrap_svcArbitrateAddressNoTimeout
#endif
PERF_NOTE Result PERF_ARBITER(Handle arbiter, u32 address, ArbitrationType type, s32 value) {
    if (type != ARBITRATION_WAIT_IF_LESS_THAN) return CtrExitWait_svcArbitrateAddressNoTimeout(arbiter, address, type, value);
    unsigned lock;
    if (address == (uintptr_t) CtrExit_logState.lock) lock = LogLockWriter;
    else if (address == (uintptr_t) CtrPerf_logSources.link) lock = LogLockLink;
    else return CtrExitWait_svcArbitrateAddressNoTimeout(arbiter, address, type, value);

    uint64_t start = svcGetSystemTick();
    Result result = CtrExitWait_svcArbitrateAddressNoTimeout(arbiter, address, type, value);
    uint64_t ticks = svcGetSystemTick() - start;
    u32 thread = logThreadId();
    unsigned kind = ticks >= 2 * CPU_TICKS_PER_MSEC ? LogWaitLong : LogWaitShort;
    if (thread && thread == *CtrPerf_logSources.mainThreadId) {
        noteLogWait(&logLockWaits[lock][kind], ticks);
    } else if (thread && lock == LogLockLink && thread == __atomic_load_n(&perfWriterThreadId, __ATOMIC_RELAXED)) {
        noteWorkerLinkWait(kind, ticks);
    }
    return result;
}

static const char logLockNames[][7] PERF_RO = {"writer", "link"};
static const char logLockWindow[] PERF_RO = "[audit] window MAIN_LOCK_WAIT %s n=%lu +%lu first_frame=%ld lock=%s "
                                           "total_us=%llu max_us=%llu\n";
static const char logRoomPhases[][11] PERF_RO = {"boot", "play-short", "play"};
static const char logRoomWindow[] PERF_RO = "[audit] window LOG_RING_WAIT %s n=%lu +%lu first_frame=%ld phase=%s "
                                           "total_us=%llu max_us=%llu\n";
static const char logSyncWindow[] PERF_RO = "[audit] window LOG_SYNC_WRITE UNEXPECTED n=%lu +%lu first_frame=%ld\n";
static const char workerLinkWindow[] PERF_RO = "[audit] window LOG_WRITER_LINK_WAIT %s n=%lu +%lu first_frame=-1 "
                                               "total_us=%llu last_app_us=%llu\n";

static PERF_COLD void reportWorkerLinkWaits(void) {
    for (unsigned kind = 0; kind < LogWaitClassCount; ++kind) {
        WorkerLinkWait* wait = &workerLinkWaits[kind];
        uint32_t sequence = __atomic_load_n(&wait->sequence, __ATOMIC_ACQUIRE);
        uint32_t count = __atomic_load_n(&wait->count, __ATOMIC_RELAXED);
        if ((sequence & 1u) || count == wait->reported) continue;
        uint64_t total = (uint64_t) __atomic_load_n(&wait->totalHi, __ATOMIC_RELAXED) << 32;
        total |= __atomic_load_n(&wait->totalLo, __ATOMIC_RELAXED);
        uint64_t last = (uint64_t) __atomic_load_n(&wait->lastHi, __ATOMIC_RELAXED) << 32;
        last |= __atomic_load_n(&wait->lastLo, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (sequence != __atomic_load_n(&wait->sequence, __ATOMIC_RELAXED)) continue;
        if (CtrPerf_tryLog(workerLinkWindow, kind == LogWaitLong ? writerUnexpected : writerExpected, (unsigned long) count,
                           (unsigned long) (count - wait->reported), (unsigned long long) (total - wait->reportedUs),
                           (unsigned long long) last)) {
            wait->reported = count;
            wait->reportedUs = total;
        }
    }
}

static PERF_COLD void reportLogWait(LogWait* wait, const char* format, bool unexpected, const char* reason) {
    uint32_t delta = wait->count.count - wait->count.reported;
    if (delta == 0) return;
    if (CtrPerf_tryLog(format, unexpected ? writerUnexpected : writerExpected,
                       (unsigned long) wait->count.count, (unsigned long) delta, (long) wait->count.firstFrame,
                       reason, (unsigned long long) (wait->ticks * 1000.0 / CPU_TICKS_PER_MSEC),
                       (unsigned long long) (wait->maxTicks * 1000.0 / CPU_TICKS_PER_MSEC))) {
        wait->count.reported = wait->count.count;
        wait->ticks = wait->maxTicks = 0;
    }
}

static PERF_COLD void reportLogWaits(void) {
    reportWorkerLinkWaits();
    for (unsigned lock = 0; lock < LogLockCount; ++lock) {
        for (unsigned kind = 0; kind < LogWaitClassCount; ++kind) {
            reportLogWait(&logLockWaits[lock][kind], logLockWindow, kind == LogWaitLong, logLockNames[lock]);
        }
    }
    for (unsigned kind = 0; kind < LogRoomClassCount; ++kind) {
        reportLogWait(&logRoomWaits[kind], logRoomWindow, kind == LogRoomLong, logRoomPhases[kind]);
    }
    uint32_t delta = logSyncWrites.count - logSyncWrites.reported;
    if (delta != 0 && CtrPerf_tryLog(logSyncWindow, (unsigned long) logSyncWrites.count, (unsigned long) delta,
                                    (long) logSyncWrites.firstFrame)) logSyncWrites.reported = logSyncWrites.count;
}

enum { GpuFenceDraws, GpuFenceHeld, GpuFenceRetry, GpuFenceCount };
typedef struct {
    CtrPerfWindowCount count;
    uint64_t ticks;
} GpuFenceWait;

static struct {
    uint32_t active;
    uint64_t from[GpuFenceCount];
    GpuFenceWait kind[GpuFenceCount];
} gpuFences PERF_BSS;

extern const struct {
    const volatile bool* frameBusy;
    const bool* drawsDone;
    gxCmdQueue_s* const volatile* pendingQueue;
} CtrPerf_drawFenceState;

static PERF_NOTE void sleepGpuFence(unsigned kind, int64_t nanos) {
    if (isLogMainThread()) {
        uint32_t mask = 1u << kind;
        uint32_t active = __atomic_load_n(&gpuFences.active, __ATOMIC_RELAXED);
        if (!(active & mask)) {
            gpuFences.from[kind] = svcGetSystemTick();
            __atomic_store_n(&gpuFences.active, active | mask, __ATOMIC_RELAXED);
        }
    }
    svcSleepThread(nanos);
}

static inline bool gpuFenceActive(unsigned kind) {
    return (__atomic_load_n(&gpuFences.active, __ATOMIC_RELAXED) & (1u << kind)) && isLogMainThread();
}

static PERF_NOTE void finishGpuFence(unsigned kind) {
    uint64_t elapsed = svcGetSystemTick() - gpuFences.from[kind];
    uint32_t active = __atomic_load_n(&gpuFences.active, __ATOMIC_RELAXED);
    __atomic_store_n(&gpuFences.active, active & ~(1u << kind), __ATOMIC_RELAXED);
    noteGameCount(&gpuFences.kind[kind].count);
    gpuFences.kind[kind].ticks += elapsed;
}

PERF_NOTE void CtrPerf_sleepDrawFence(int64_t nanos) {
    sleepGpuFence(GpuFenceDraws, nanos);
}

PERF_NOTE void CtrPerf_unlockDrawFence(LightLock* gate) {
    bool done = gpuFenceActive(GpuFenceDraws) && (!*CtrPerf_drawFenceState.frameBusy ||
        (*CtrPerf_drawFenceState.drawsDone && *CtrPerf_drawFenceState.pendingQueue == NULL));
    LightLock_Unlock(gate);
    if (done) finishGpuFence(GpuFenceDraws);
}

PERF_NOTE bool CtrPerf_busyHeldFence(void) {
    bool busy = CtrGpu_busy();
    if (!busy && gpuFenceActive(GpuFenceHeld)) finishGpuFence(GpuFenceHeld);
    return busy;
}

PERF_NOTE bool CtrPerf_busyRetryFence(void) {
    bool busy = CtrGpu_busy();
    if (!busy && gpuFenceActive(GpuFenceRetry)) finishGpuFence(GpuFenceRetry);
    return busy;
}

PERF_NOTE void CtrPerf_sleepHeldFence(int64_t nanos) {
    sleepGpuFence(GpuFenceHeld, nanos);
}

PERF_NOTE void CtrPerf_sleepRetryFence(int64_t nanos) {
    sleepGpuFence(GpuFenceRetry, nanos);
}

static const char gpuFenceWindow[] PERF_RO =
    "[pace] fence %lu waits, %.2f ms (draws %lu/%.2f ms, held-free %lu/%.2f ms, alloc-retry %lu/%.2f ms); "
    "GPU_FENCE_WAIT EXPECTED n=%lu +%lu first_frame=%ld reason=draws; "
    "GPU_FENCE_WAIT EXPECTED n=%lu +%lu first_frame=%ld reason=held-free; "
    "GPU_FENCE_WAIT UNEXPECTED n=%lu +%lu first_frame=%ld reason=alloc-retry\n";

PERF_COLD void CtrPerf_reportGpuFences(void) {
    GpuFenceWait* draws = &gpuFences.kind[GpuFenceDraws];
    GpuFenceWait* held = &gpuFences.kind[GpuFenceHeld];
    GpuFenceWait* retry = &gpuFences.kind[GpuFenceRetry];
    unsigned long d = draws->count.count - draws->count.reported;
    unsigned long h = held->count.count - held->count.reported;
    unsigned long r = retry->count.count - retry->count.reported;
    if (d + h + r == 0) return;
    double dm = draws->ticks / CPU_TICKS_PER_MSEC;
    double hm = held->ticks / CPU_TICKS_PER_MSEC;
    double rm = retry->ticks / CPU_TICKS_PER_MSEC;
    if (CtrPerf_tryLog(gpuFenceWindow, d + h + r, dm + hm + rm, d, dm, h, hm, r, rm,
                       (unsigned long) draws->count.count, d, d ? (long) draws->count.firstFrame : -1L,
                       (unsigned long) held->count.count, h, h ? (long) held->count.firstFrame : -1L,
                       (unsigned long) retry->count.count, r, r ? (long) retry->count.firstFrame : -1L)) {
        for (unsigned i = 0; i < GpuFenceCount; ++i) {
            gpuFences.kind[i].count.reported = gpuFences.kind[i].count.count;
            gpuFences.kind[i].ticks = 0;
        }
    }
}

enum { SaveQueueExpected, SaveQueueUnexpected, SaveQueueClassCount };
static LogWait saveQueueWaits[CtrSaveBarrierCount][SaveQueueClassCount] PERF_BSS;
static bool roomBlack PERF_BSS;

void CtrPacer_utfadeBlack(bool fill);

// z_utfade.c's door: true asks for the black, before the room change; false ends this classification after it. The
// black itself lasts until the room's entry is done (z_utfade.c's CtrUtfade_roomEntered drops it).
PERF_NOTE void CtrPerf_paintRoomBlack(bool fill) {
    if (fill) CtrPacer_utfadeBlack(true);
    roomBlack = fill;
}

PERF_NOTE void CtrPerf_noteSaveQueueWait(CtrSaveBarrier operation, uint64_t ticks) {
    if (!isLogMainThread()) return;
    const uint64_t unexpectedTicks = (33ull * SYSCLOCK_ARM11 + 999) / 1000;
    bool unexpected = *CtrPerf_logSources.frameTimed && !roomBlack && ticks >= unexpectedTicks;
    noteLogWait(&saveQueueWaits[operation][unexpected ? SaveQueueUnexpected : SaveQueueExpected], ticks);
}

static const char saveQueueOps[][7] PERF_RO = {"open", "rename", "dir"};
static const char saveQueueWindow[] PERF_RO = "[audit] window SAVE_QUEUE_WAIT %s n=%lu +%lu first_frame=%ld op=%s "
                                              "ms=%.2f max_ms=%.2f\n";

static PERF_COLD void reportSaveQueueWaits(void) {
    for (unsigned op = 0; op < CtrSaveBarrierCount; ++op) {
        for (unsigned kind = 0; kind < SaveQueueClassCount; ++kind) {
            LogWait* wait = &saveQueueWaits[op][kind];
            uint32_t delta = wait->count.count - wait->count.reported;
            if (delta == 0) continue;
            if (CtrPerf_tryLog(saveQueueWindow, kind == SaveQueueExpected ? writerExpected : writerUnexpected,
                               (unsigned long) wait->count.count, (unsigned long) delta, (long) wait->count.firstFrame,
                               saveQueueOps[op], wait->ticks / CPU_TICKS_PER_MSEC, wait->maxTicks / CPU_TICKS_PER_MSEC)) {
                wait->count.reported = wait->count.count;
                wait->ticks = wait->maxTicks = 0;
            }
        }
    }
}

// Worker placement happens during initialization, before a measured frame.
static PERF_COLD void reportCorePlacement(CtrPerfWindowCount* counts, const char* line) {
    for (unsigned i = 0; i < CoreReasonCount; ++i) {
        uint32_t delta = counts[i].count - counts[i].reported;
        if (delta == 0) continue;
        if (CtrPerf_tryLog(line, i == CoreAbsent ? writerExpected : writerUnexpected, (unsigned long) counts[i].count,
                           (unsigned long) delta, (long) counts[i].firstFrame, coreReasons[i])) {
            counts[i].reported = counts[i].count;
        }
    }
}

static PERF_COLD void reportWriterDeclines(CtrWriterDeclines* declines) {
    for (unsigned i = 0; i < CtrWriterDeclineCount; ++i) {
        CtrPerfWindowCount* reason = &declines->reason[i];
        uint32_t delta = reason->count - reason->reported;
        if (delta == 0) continue;
        bool expected = i == CtrWriterForced || i == CtrWriterText;
        if (CtrPerf_tryLog(writerWindow, expected ? writerExpected : writerUnexpected,
                           (unsigned long) reason->count, (unsigned long) delta, (long) reason->firstFrame,
                           writerReasons[i], (long) declines->code)) {
            reason->reported = reason->count;
        }
    }
}

PERF_COLD void CtrPerf_reportWindow(void) {
    reportCorePlacement(writerCore, writerCoreWindow);
    reportCorePlacement(decoderCore, decoderCoreWindow);
    reportWriterDeclines(&CtrPerf_writerDeclines);
    reportLogWaits();
    reportSaveQueueWaits();
    CtrPacer_logLevelStats();
}

PERF_COLD void CtrPerf_reportExit(void) {
    // Before the guard and save flush: use the same try-only submission as a window, never the ordinary logger.
#ifdef CTRPORT_STORYFILL
    char tileLine[416]; // room for the story fill-in's segment
#else
    char tileLine[320];
#endif
    tileWindow(tileLine, sizeof(tileLine), tileExitLine);
    if (CtrPerf_tryLog(tileExitFormat, tileLine)) tileWindowPublished();
    CtrGpu_reportRingBeginWaits();
    CtrPerf_reportGpuFences();
    reportCorePlacement(writerCore, writerCoreWindow);
    reportCorePlacement(decoderCore, decoderCoreWindow);
    reportWriterDeclines(&CtrPerf_writerDeclines);
    reportLogWaits();
    reportSaveQueueWaits();
}
#endif
