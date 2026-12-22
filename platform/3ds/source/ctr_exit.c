#include "ctr_exit.h"

#include <3ds.h>
#include <stdarg.h>

#include "log.h"
#include "ctr_lab.h"
#include "ctr_log.h"
#include "ctr_watchdog.h"

// Same entry used by logInfo; vLogInfo is otherwise dead-stripped, so calling
// it here would introduce a new function outside the late reserve.
extern void platformLog(logType type, const char* format, va_list args);
// z_argcrash.c: the lab host started this run (main.c's lab guard), never the crash guard players get.
bool CtrArgcrash_realLab(void);

#define EXIT_TEXT __attribute__((noinline, section(".text.late.exithang")))
#define EXIT_RODATA __attribute__((section(".rodata.late.exithang")))
#define EXIT_BSS __attribute__((section(".bss.late.exithang")))

EXIT_BSS uint32_t CtrExit_started;
EXIT_BSS static Handle exitEvent;
EXIT_BSS static Handle exitThread;
EXIT_BSS static u32 exitStartedMs;
EXIT_BSS static u32 exitLimitMs;
// Last accepted screen completion (or the original arm time), with a bit that
// lets expiry and recovery close renewal on the same word the screen updates.
#define EXIT_SCREEN_STOP UINT32_C(0x80000000)
#define EXIT_SCREEN_MS (EXIT_SCREEN_STOP - 1u)
EXIT_BSS static u32 exitScreenClock;
_Static_assert(__atomic_always_lock_free(sizeof(u32), 0), "exit clock must be lock-free");
EXIT_BSS static u32 exitStack[256] __attribute__((aligned(8)));
EXIT_RODATA static const char noticePhase[] = "game ended notice";

static EXIT_TEXT u32 exitNowMs(void) {
    return (u32) (svcGetSystemTick() / CPU_TICKS_PER_MSEC);
}

#ifdef CTRPORT_FIGHTGAL
uint64_t CtrExit_originalRemainingNs(void) {
    // Read the original bound only. Never inherit the guard's responsive-notice
    // extension or re-arm the clock to wait for an optional worker.
    if (__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE) != 1) return 0;
    u32 elapsed = exitNowMs() - exitStartedMs;
    return elapsed < exitLimitMs ? (exitLimitMs - elapsed) * UINT64_C(1000000) : 0;
}
#endif

static inline void stopScreenClock(void) {
    __atomic_fetch_or(&exitScreenClock, EXIT_SCREEN_STOP, __ATOMIC_ACQ_REL);
}

EXIT_TEXT void CtrExit_enterRecovery(void) {
    stopScreenClock();
    __atomic_store_n(&CtrExit_started, CTR_EXIT_ERROR_LEAVING, __ATOMIC_RELEASE);
}

__attribute__((noipa, section(".text_exitsafe_exit"))) void CtrExit_keepDeadlineExit(void) {
    // Legacy timeout and fallback paths can take _exit ahead of the raw deadline.
    unsigned state = __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE);
    if (state != 1) return;
    stopScreenClock();
    __atomic_compare_exchange_n(&CtrExit_started, &state, CTR_EXIT_ERROR_LEAVING, false,
                                __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

static inline bool atGameEndNotice(void) {
    const char* phase = CtrWatchdog_phase();
    for (unsigned i = 0; i < sizeof(noticePhase); ++i)
        if (phase[i] != noticePhase[i]) return false;
    return true;
}

// This raw SVC thread deliberately never enters newlib or the allocator/thread
// trampolines. It needs no initialized newlib TLS, exception handler, service
// session, log lock or report callback. It signals the TLS recovery worker.
static EXIT_TEXT void exitGuard(void* arg) {
    (void) arg;
    if (svcWaitSynchronization(exitEvent, U64_MAX) != 0) CtrExitFiles_exitDeadline();
    (void) __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE);
    u32 lastScreenMs = exitStartedMs & EXIT_SCREEN_MS;
    u32 since = lastScreenMs;
    u32 lastProgress = CtrWatchdog_progress();
    for (;;) {
        u32 clock = __atomic_load_n(&exitScreenClock, __ATOMIC_ACQUIRE);
        u32 now = exitNowMs();
        u32 screenMs = clock & EXIT_SCREEN_MS;
        if (screenMs != lastScreenMs) since = lastScreenMs = screenMs;
        u32 progress = CtrWatchdog_progress();
        u32 state = __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE);
        // Keep the existing error screen and responsive game_end notice rules.
        if (state == CTR_EXIT_ERROR_SCREEN || (progress != lastProgress && atGameEndNotice())) since = now;
        lastProgress = progress;
        if (((now - since) & EXIT_SCREEN_MS) >= exitLimitMs) {
            // If a timely completion was published since our sample, retry
            // with its actual time. Once sealed, nothing can renew the clock.
            if (!(clock & EXIT_SCREEN_STOP) &&
                !__atomic_compare_exchange_n(&exitScreenClock, &clock, clock | EXIT_SCREEN_STOP, false,
                                             __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) continue;
            CtrExitFiles_exitDeadline();
        }
        svcSleepThread(100000000LL);
    }
}

EXIT_TEXT void CtrExit_openLog(const char* path) {
    // No gameplay until a deadline trigger exists. Unlike threadCreate, creation
    // cannot silently strand the guard in threadTrampoline's initial free().
    Result result = svcCreateEvent(&exitEvent, RESET_STICKY);
    if (result == 0) result = svcCreateThread(&exitThread, exitGuard, 0,
                                            exitStack + sizeof(exitStack) / sizeof(exitStack[0]), 0x18, 0);
    if (result != 0) {
        CtrExitFiles_startFailed();
    }
    CtrLog_openFile(path);
}

EXIT_TEXT void CtrExit_begin(int seconds) {
    if (!__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE)) {
        exitStartedMs = exitNowMs();
        // Give the lab host's guard its 40 s report/chainload attempt and
        // 25 s fallback budget. Players' crash guard (also CtrLab_active)
        // leaves no lab exit to wait for, so their clock is the plain one.
        // The TLS recovery worker handles this trigger;
        // a file batch instead has its own idle and absolute limits.
        exitLimitMs = (u32) (seconds > 0 ? seconds : 40) * 1000u + (CtrArgcrash_realLab() ? 25000u : 0u);
        // Publish the initial timestamp without reopening a recovery that won
        // during startup. Only main arms, and only once per process.
        __atomic_fetch_or(&exitScreenClock, exitStartedMs & EXIT_SCREEN_MS, __ATOMIC_RELEASE);
        u32 idle = 0;
        if (__atomic_compare_exchange_n(&CtrExit_started, &idle, 1, false,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) svcSignalEvent(exitEvent);
    }
    CtrLab_exiting(seconds);
}

// Main's attended fatal screen calls this only after a completed display pass.
EXIT_TEXT void CtrExit_screenPass(void) {
    if (__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE) != 1) return;
    u32 clock = __atomic_load_n(&exitScreenClock, __ATOMIC_ACQUIRE);
    if (clock & EXIT_SCREEN_STOP) return;
    u32 now = exitNowMs() & EXIT_SCREEN_MS;
    if (((now - clock) & EXIT_SCREEN_MS) >= exitLimitMs) return;
    // Main is the only publisher of a completion. A failed exchange means
    // expiry or recovery sealed it while main was finishing this pass.
    __atomic_compare_exchange_n(&exitScreenClock, &clock, now, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

// Keep main's call order and slot: moving its exit call before logInfo shrinks
// UNDERTALE's main by 8 B. Arm here, before even formatting the first exit line.
EXIT_TEXT void CtrExit_logBegin(const char* format, ...) {
    CtrExit_begin(40);
    va_list args;
    va_start(args, format);
    platformLog(LOG_TYPE_NORMAL, format, args);
    va_end(args);
}
