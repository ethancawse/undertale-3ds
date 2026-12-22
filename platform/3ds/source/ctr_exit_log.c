#include "ctr_exit.h"
#include "ctr_exit_log_state.h"
#include "ctr_log.h"

#include <string.h>

#define EXIT_TEXT __attribute__((noipa, section(".text.late.exithang")))
#define state CtrExit_logState

static EXIT_TEXT u64 exitLogNow(void) {
    return svcGetSystemTick() / CPU_TICKS_PER_MSEC;
}

static EXIT_TEXT void exitRingPut(const void* src, u32 length) {
    ByteRing* ring = state.ring;
    const char* from = src;
    while (length > 0) {
        u32 at = ring->head % ring->size;
        u32 run = ring->size - at;
        if (run > length) run = length;
        memcpy(ring->data + at, from, run);
        from += run;
        length -= run;
        ring->head += run;
    }
}

// HOME, sleep and keyboard applets. libctru dispatches suspend/restore on the game thread through aptMainLoop
// or aptLaunchLibraryApplet, and the DSP hooks on its APT event thread (dsp.o's aptDspSleep and
// aptDspWakeup, from aptEventHandler), and sends the sleep reply, hands the screens over or closes only once they
// return. A hook that logs could wait there on a stalled SD card for good: 3 s for room in the writer's ring and then a
// synchronous write under the stream lock the writer holds inside fwrite/fflush, or 3 s per flush and then a
// synchronous fflush, some of it under the GPU gate or the save queue's lock. So a thread in those callbacks is a
// member, between CtrExit_callbackEnter and CtrExit_callbackLeave (z_argcrash.c around both APT paths, crash screens
// included; ctr_apt_trace.c's steps for the DSP hooks), and a member's log never waits for the card and never writes
// synchronously, writer or not:
// - a line goes in the ring at once (one try of the writer's lock; an ordinary line leaves the warnings' reserve) or is
//   dropped and counted in CtrExit_callbackDropped, which only the writer's ring publishes (ctr_log.c
//   putDroppedRecord: the next line with room, the writer going idle, or its drained stop; a writer started later
//   still reports them);
// - a flush (CtrLog_flush, an error line's own included) puts a flush in the ring if the lock and the room are free at
//   once, numbered as it goes in (ctr_log.c postRecordBefore), and goes on. None is owed if the ring takes none;
// - only CtrExit_callbackBreadcrumb waits for the writer to reach its flush (ctr_apt_trace.c, whose callers are
//   libctru's and citro3d's and hold none of our locks). All of a scope's breadcrumbs, nested scopes' included, wait
//   by one deadline, CALLBACK_WAIT_MS after its first breadcrumb, and are never given another: a scope (one
//   aptMainLoop call, applet launch or DSP step) waits at most CALLBACK_WAIT_MS plus one 1 ms poll, and after the deadline
//   its breadcrumbs only queue.
// Entering and leaving take no clock and no lock: aptMainLoop runs every frame. With a healthy card each breadcrumb
// reaches the card before libctru goes on, as before.
// CALLBACK_WAIT_MS: about twice the slowest save-file write measured on the lab consoles' cards (118 ms, z_sleepflush.c).
#define CALLBACK_WAIT_MS 250u
// The callbacks' threads: the game thread and libctru's APT event thread, two at most at once. Each slot is taken and
// given back by its own thread with a compare-and-swap, so two threads never share one. A thread finding no free slot
// makes every thread a member until it leaves, so it never decides wrongly: one without a slot never waits then, one
// with a slot keeps its own scope's deadline.
#define CALLBACK_SLOTS 4
typedef struct {
    void* thread;  // the member's TLS page, or NULL
    u32 depth;     // this and deadline: its own thread's only
    u64 deadline;  // ms; 0 until the scope's first breadcrumb
} CallbackSlot;
static CallbackSlot callbackSlots[CALLBACK_SLOTS];
static u32 callbackOverflow;
u32 CtrExit_callbackDropped[4];

static EXIT_TEXT CallbackSlot* callbackSlot(void* thread) {
    for (u32 i = 0; i < CALLBACK_SLOTS; i++) {
        if (__atomic_load_n(&callbackSlots[i].thread, __ATOMIC_RELAXED) == thread) return &callbackSlots[i];
    }
    return NULL;
}

// The calling thread's slot if it has one; *member also for a thread past the slots, or while one is.
static EXIT_TEXT CallbackSlot* callbackMember(bool* member) {
    CallbackSlot* slot = callbackSlot(getThreadLocalStorage());
    *member = slot != NULL || __atomic_load_n(&callbackOverflow, __ATOMIC_ACQUIRE) != 0;
    return slot;
}

EXIT_TEXT void CtrExit_callbackEnter(void) {
    void* thread = getThreadLocalStorage();
    CallbackSlot* slot = callbackSlot(thread);
    if (slot != NULL) {
        slot->depth++;
        return;
    }
    for (u32 i = 0; i < CALLBACK_SLOTS; i++) {
        void* none = NULL;
        if (__atomic_compare_exchange_n(&callbackSlots[i].thread, &none, thread, false, __ATOMIC_ACQUIRE,
                                        __ATOMIC_RELAXED)) {
            callbackSlots[i].depth = 1;
            callbackSlots[i].deadline = 0;
            return;
        }
    }
    __atomic_add_fetch(&callbackOverflow, 1, __ATOMIC_ACQ_REL);
}

EXIT_TEXT void CtrExit_callbackLeave(void) {
    CallbackSlot* slot = callbackSlot(getThreadLocalStorage());
    if (slot == NULL) __atomic_sub_fetch(&callbackOverflow, 1, __ATOMIC_ACQ_REL);
    else if (--slot->depth == 0) __atomic_store_n(&slot->thread, NULL, __ATOMIC_RELEASE);
}

// Once exit begins, neither a stopped writer nor a busy/full ring permits synchronous fallback; nor in an APT
// callback (above, a crash screen's included), which also leaves the warnings' reserve with a line that may be dropped,
// and counts its drops.
EXIT_TEXT LogPostResult CtrExit_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable) {
    bool exiting = __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE), member;
    callbackMember(&member);
    if (!exiting && !member) return state.post(kind, payload, size, forConsole, droppable);
    bool queued = false;
    if (*state.running && LightLock_TryLock(state.lock) == 0) {
        RecordHeader header = {kind, (u16) size};
        u32 reserve = member && droppable ? WRITER_WARNING_RESERVE : 0;
        queued = *state.running &&
            state.ring->size - (state.ring->head - state.ring->tail) >= sizeof(header) + size + reserve;
        if (queued) {
            exitRingPut(&header, sizeof(header));
            exitRingPut(payload, size);
            if (forConsole) __atomic_add_fetch(state.consoleQueued, 1, __ATOMIC_SEQ_CST);
        }
        LightLock_Unlock(state.lock);
    }
    if (queued) LightEvent_Signal(state.event);
    else if (member && kind == RECORD_LINE) {
        LineHeader line;
        memcpy(&line, payload, sizeof(line));
        __atomic_add_fetch(&CtrExit_callbackDropped[line.type & 3], 1, __ATOMIC_RELAXED);
    }
    return queued ? LOG_POST_QUEUED : LOG_POST_DROPPED;
}

// A flush into the ring by deadline (one try only once it has passed), numbered as it goes in, then the wait for the
// writer to reach it by the same deadline. No synchronous fallback, including without a writer.
static EXIT_TEXT void flushBy(u64 deadline) {
    u32 number = 0; // its number, set as it goes in the ring
    if (!state.postBefore(RECORD_FLUSH, &number, sizeof(number), deadline)) return;
    while (*state.running && (s32) (*state.done - number) < 0 && exitLogNow() < deadline) svcSleepThread(1000000LL);
}

EXIT_TEXT void CtrExit_flush(void) {
    if (!__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE)) {
        CtrLog_flush();
        return;
    }
    flushBy(exitLogNow() + 100u);
}

// CtrLog_flush's first step: false outside an APT callback (CtrLog_flush goes on as before). In one, a flush only if
// the ring takes it at once: the caller may hold any lock (the GPU gate, the save queue's).
EXIT_TEXT bool CtrExit_callbackFlush(void) {
    bool member;
    callbackMember(&member);
    if (member) flushBy(0);
    return member;
}

// A flush that waits for the writer by the scope's deadline (above). Outside a callback, CtrLog_flush.
EXIT_TEXT void CtrExit_callbackBreadcrumb(void) {
    bool member;
    CallbackSlot* slot = callbackMember(&member);
    if (!member) {
        CtrLog_flush();
        return;
    }
    if (slot != NULL && slot->deadline == 0) slot->deadline = exitLogNow() + CALLBACK_WAIT_MS;
    flushBy(slot != NULL ? slot->deadline : 0);
}

#ifdef ENABLE_WAD16
#include "ctr_startup_clock.h"
#include "log.h"

// Diagnostic windows and the pre-guard final report try once. Neither uses the warning reserve or does I/O.
__attribute__((section(".text_perfsignals_cold")))
static bool tryPostPerfLine(const void* payload, u32 size) {
    if (!*state.running || LightLock_TryLock(state.lock) != 0) return false;
    RecordHeader header = {RECORD_LINE, (u16) size};
    bool queued = *state.running &&
        state.ring->size - (state.ring->head - state.ring->tail) >= sizeof(header) + size + WRITER_WARNING_RESERVE;
    if (queued) {
        exitRingPut(&header, sizeof(header));
        exitRingPut(payload, size);
    }
    LightLock_Unlock(state.lock);
    if (queued) LightEvent_Signal(state.event);
    return queued;
}

__attribute__((section(".text_perfsignals_cold")))
bool CtrPerf_tryVLog(const char* format, va_list va) {
    struct {
        LineHeader header;
        char conversion[3];
        char text[LOG_BUFFER_SIZE];
    } payload;
    int length = vsnprintf(payload.text, sizeof(payload.text), format, va);
    if (length < 0 || (size_t) length >= sizeof(payload.text)) return false;
    payload.header = (LineHeader) { LOG_TYPE_NORMAL, 0, sizeof(payload.conversion), NULL, CtrStartup_elapsedUs() };
    payload.conversion[0] = '%';
    payload.conversion[1] = 's';
    payload.conversion[2] = '\0';
    return tryPostPerfLine(&payload, sizeof(payload.header) + sizeof(payload.conversion) + (u32) length + 1);
}

__attribute__((section(".text_perfsignals_cold")))
bool CtrPerf_tryLog(const char* format, ...) {
    va_list va;
    va_start(va, format);
    bool queued = CtrPerf_tryVLog(format, va);
    va_end(va);
    return queued;
}
#endif

EXIT_TEXT __attribute__((optimize("Os"))) void CtrExit_closeLog(void) {
    if (!__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE)) {
        CtrLog_closeFile();
        return;
    }
    CtrExit_flush();
    // Drain the writer before the sender may observe an empty final ring.
    *state.stop = true;
    if (*state.thread != NULL) {
        LightEvent_Signal(state.event);
        if (!CTR_EXIT_WRITER_JOINED(*state.thread)) CtrExitFiles_closeFailed();
    }
    *state.linkStop = true;
    // The independent deadline also bounds stuck FS and C library/APT exit.
    if (!CtrLog_finishFile()) CtrExitFiles_closeFailed();
}
