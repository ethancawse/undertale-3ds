#include "ctr_exit.h"
#include "ctr_exit_files.h"
#include "ctr_exit_log_state.h"
#include "ctr_link_files.h"
#include "ctr_lab.h"

#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#define FILES_TEXT __attribute__((noipa, section(".text.late.exithang.files")))
#define FILES_BSS __attribute__((section(".bss.late.exithang.files")))
// Appended late text and statics (late_reserve.ld, after every fixed H1
// hole): the prepare mark grows no fixed-phase section on UNDERTALE Old.
#define FILES_TAIL __attribute__((noipa, section(".text_exitfiles_late")))
// A section name outside .bss.* is PROGBITS unless typed (ld then warns
// ".late.bss type changed to PROGBITS"): hence the %nobits type below.
#define FILES_TAIL_BSS __attribute__((section(".bss_exitfiles_late,\"aw\",%nobits @")))
// Old 2DS: 288,054 B / 2,113 ms; a default 16 MiB batch needs about
// 123 s before SD/CRC/log costs. Progress renews idle time, never this cap.
// Idle time counts only after CtrLinkFiles_prepare: its stats send nothing
// (one New 3DS: about 0.62 s a file, 54-57 files past 25 s). The cap
// from the batch's start still ends a prepare that never returns.
#define FILES_IDLE_MS 25000u
#define FILES_LIMIT_MS 300000u
#define FILES_CANCEL_MS 5000u

#define EXITSTUCK_TEXT __attribute__((noipa, section(".text_exitstuck")))

enum { FILES_LINK_STARTING = 1, FILES_LINK_SEALED = 2 };
FILES_BSS static u32 filesPeer;
FILES_BSS static u32 filesLinkAdmission;
FILES_BSS static u32 filesStartedMs;
FILES_BSS static u32 filesActive, filesFinished, filesCancel, filesExitExpired, filesReady, filesSocClosing;
FILES_BSS static Thread filesGuardThread;
FILES_BSS static Handle filesMainThread;
FILES_BSS static LightEvent filesEvent;
FILES_TAIL_BSS static u32 filesPrepared, filesHeld;

static FILES_TEXT u32 filesNowMs(void) {
    return (u32) (svcGetSystemTick() / CPU_TICKS_PER_MSEC);
}

// The guard's progress. Until prepare returns, every read is new, so the idle
// clock stands still (see FILES_IDLE_MS); only the guard thread calls it.
static FILES_TAIL u32 filesProgress(void) {
    if (!__atomic_load_n(&filesPrepared, __ATOMIC_ACQUIRE)) return ++filesHeld;
    return CtrLinkFiles_progress();
}

static FILES_TAIL void filesPrepare(void (*report)(void*, bool, const char*), void* ctx) {
    CtrLinkFiles_prepare(report, ctx);
    __atomic_store_n(&filesPrepared, true, __ATOMIC_RELEASE);
}

FILES_TAIL bool CtrExitFiles_beginLink(void) {
    u32 expected = 0;
    return __atomic_compare_exchange_n(&filesLinkAdmission, &expected, FILES_LINK_STARTING, false,
                                       __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

FILES_TAIL void CtrExitFiles_endLinkStart(void) {
    __atomic_fetch_and(&filesLinkAdmission, ~(u32) FILES_LINK_STARTING, __ATOMIC_RELEASE);
}

static FILES_TAIL u32 filesSealLink(void) {
    return __atomic_fetch_or(&filesLinkAdmission, FILES_LINK_SEALED, __ATOMIC_ACQ_REL);
}

FILES_TAIL bool CtrExitFiles_linkDown(void) {
    // SOC may be registering, or threadCreate may have started the sender
    // but not returned its join handle yet. Neither state permits exit.
    return !(filesSealLink() & FILES_LINK_STARTING) &&
           !__atomic_load_n(CtrExit_filesLinkState.socUp, __ATOMIC_ACQUIRE);
}

static FILES_TEXT void filesCancelSocket(void) {
    filesSealLink();
    // The sender owns shutdown/close. Cancellation never enters SOC IPC.
    *CtrExit_logState.linkStop = true;
    __atomic_store_n(&filesCancel, true, __ATOMIC_RELEASE);
}

EXITSTUCK_TEXT bool CtrExitFiles_cancelled(void) {
    return __atomic_load_n(&filesCancel, __ATOMIC_ACQUIRE);
}

EXITSTUCK_TEXT bool CtrExitFiles_stopsConnecting(void) {
    return __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE) || CtrExitFiles_cancelled();
}

EXITSTUCK_TEXT void CtrExitFiles_noteConnected(void) {
    __atomic_store_n(&filesPeer, true, __ATOMIC_RELEASE);
}

FILES_TEXT bool CtrExitFiles_closeSoc(void) {
    if (filesSealLink() & FILES_LINK_STARTING) return false;
    if (__atomic_load_n(CtrExit_filesLinkState.socUp, __ATOMIC_ACQUIRE)) {
        u32 expected = 0;
        if (!__atomic_compare_exchange_n(&filesSocClosing, &expected, 1, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) return false;
        if (socExit() != 0) return false;
        __atomic_store_n(CtrExit_filesLinkState.socUp, false, __ATOMIC_RELEASE);
    }
    return true;
}

static FILES_TAIL void filesWaitSender(void) {
    while (__atomic_load_n(&filesLinkAdmission, __ATOMIC_ACQUIRE) & FILES_LINK_STARTING)
        svcSleepThread(100000000LL);
    Thread sender = *CtrExit_filesLinkState.thread;
    // The recovery worker owns the remaining wait. A timeout is not a
    // join, and a late sender can still finish; never shut down SOC under it.
    while (sender != NULL && threadJoin(sender, 2000000000ULL) != 0)
        svcSleepThread(100000000LL);
}

// A hard failure must still take libctru's FS/HID/APT loader path. _exit
// bypasses stdio/atexit locks that a wedged writer could own. In lab mode
// CtrLab_start already selected the lab host (--after died) before gameplay.
// SOC must acknowledge closure first. Never kill a process with live SOC.
static FILES_TEXT __attribute__((noreturn)) void filesRecover(void) {
    // Recovery may win the race with a worker still in SD IPC, even during log delivery.
    CtrExit_enterRecovery();
    filesCancelSocket();
    *CtrExit_logState.stop = true;
    LightEvent_Signal(CtrExit_logState.event);
    if (*CtrExit_logState.thread != NULL) threadJoin(*CtrExit_logState.thread, 250000000ULL);
    filesWaitSender();
    if (CtrExitFiles_closeSoc()) {
        if (filesMainThread != 0) svcSetThreadPriority(filesMainThread, 0x3F);
        CtrLeavekeep_exit(1); // z_leavekeep.c: _exit without the heap unmap
    }
    // SOC rejected closure: forced death would repeat the HOME error.
    for (;;) svcSleepThread(1000000000LL);
}

// Created before gameplay with normal TLS, so shutdown/_exit may use errno
// and the runtime. The raw guard never calls newlib or a service itself.
static FILES_TEXT void filesGuard(void* arg) {
    (void) arg;
    __atomic_store_n(&filesReady, true, __ATOMIC_RELEASE);
    if (!__atomic_load_n(&filesExitExpired, __ATOMIC_ACQUIRE) && !__atomic_load_n(&filesCancel, __ATOMIC_ACQUIRE))
        LightEvent_Wait(&filesEvent);
    u32 moved = CtrLinkFiles_progress(), movedAt = filesNowMs(), cancelledAt = 0;
    bool cancelled = false;
    while (!__atomic_load_n(&filesFinished, __ATOMIC_ACQUIRE)) {
        u32 now = filesNowMs(), progress = filesProgress();
        bool batch = __atomic_load_n(&filesActive, __ATOMIC_ACQUIRE);
        if (progress != moved) { moved = progress; movedAt = now; }
        // The batch has its own limit. Lab's 40 s and the raw guard's 65 s
        // must not truncate a progressing Old transfer.
        if (batch && !cancelled) CtrLab_exitProgress();
        bool expired = batch ? (u32) (now - movedAt) >= FILES_IDLE_MS ||
                               (u32) (now - filesStartedMs) >= FILES_LIMIT_MS :
                               __atomic_load_n(&filesExitExpired, __ATOMIC_ACQUIRE);
        if (!cancelled && (expired || __atomic_load_n(&filesCancel, __ATOMIC_ACQUIRE))) {
            cancelled = true;
            cancelledAt = now;
            filesCancelSocket();
        }
        if (cancelled && (u32) (now - cancelledAt) >= FILES_CANCEL_MS) filesRecover();
        svcSleepThread(10000000LL);
    }
    // Keep recovery alive through main's return and newlib/loader cleanup.
    // A normal process exit destroys this idle watcher, like the old raw
    // guard. It must not return into threadTrampoline's heap cleanup here.
    svcSleepThread(FILES_CANCEL_MS * 1000000LL);
    filesRecover();
}

FILES_TEXT void CtrExitFiles_openLog(const char* path) {
    CtrExit_openLog(path);
    LightEvent_Init(&filesEvent, RESET_STICKY);
    svcDuplicateHandle(&filesMainThread, CUR_THREAD_HANDLE);
    filesGuardThread = threadCreate(filesGuard, NULL, 8192, 0x18, 0, false);
    if (filesGuardThread == NULL) CtrExitFiles_startFailed();
    u32 started = filesNowMs();
    while (!__atomic_load_n(&filesReady, __ATOMIC_ACQUIRE)) {
        if ((u32) (filesNowMs() - started) >= 500u) CtrExitFiles_startFailed();
        svcSleepThread(1000000LL);
    }
}

FILES_TEXT __attribute__((noreturn)) void CtrExitFiles_startFailed(void) {
    _exit(1); // before CtrLog_startLink/SOC initialization
}

#ifdef CTRPORT_LAB_EXIT_LINK
#include "ctr_log.h"
// The exit's writer join in lab builds (CTR_EXIT_WRITER_JOINED, ctr_exit_log_state.h). The writer may still be
// flushing log.txt to a slow SD card (Old 3DS: 100 ms flush timeouts at every exit step), so it gets as long as
// it keeps taking records or acknowledging flushes. A writer idle for FILES_WRITER_IDLE_MS, or a cancel (the exit
// deadline, the files guard), ends the wait: the PC then gets one line saying the log was cut here, not a crash.
// The line goes through the fatal screen's report (straight onto the TCP ring, bounded, link kept), so ctr_log.o
// itself stays as it was: the code after it must keep its place.
#define FILES_WRITER_IDLE_MS 3000u
#define FILES_WRITER_CUT_LINE "[link] exit: log writer slow, cut\n"
#define FILES_WRITER_CUT_WAIT_MS 1000
static EXITSTUCK_TEXT u32 filesWriterMoves(void) {
    return __atomic_load_n(&CtrExit_logState.ring->tail, __ATOMIC_ACQUIRE) + *CtrExit_logState.done;
}

EXITSTUCK_TEXT bool CtrExitFiles_joinWriter(Thread writer) {
    u32 seen = filesWriterMoves(), movedAt = filesNowMs();
    while (threadJoin(writer, 100000000ULL) != 0) {
        u32 now = filesNowMs(), moves = filesWriterMoves();
        if (moves != seen) {
            seen = moves;
            movedAt = now;
        }
        if (CtrExitFiles_cancelled() || (u32) (now - movedAt) >= FILES_WRITER_IDLE_MS) {
            CtrLog_emergencyKeepLink(FILES_WRITER_CUT_LINE, FILES_WRITER_CUT_WAIT_MS);
            return false;
        }
    }
    return true;
}
#endif

FILES_TEXT __attribute__((noreturn)) void CtrExitFiles_exitDeadline(void) {
    CtrExitFiles_errorDeadline();
}

#ifdef ENABLE_WAD16
void __real_svcExitProcess(void) __attribute__((noreturn));
#define FILES_KERNEL_EXIT __real_svcExitProcess
#else
#define FILES_KERNEL_EXIT svcExitProcess
#endif
Result __real_svcOutputDebugString(const char* text, s32 length);
#ifdef ENABLE_WAD16
void CtrSaveguard_settle(void);
#endif

__attribute__((noipa, noreturn, section(".text_exitsafe_exit"))) void CtrExitFiles_errorDeadline(void) {
    // The main thread may be in SD IPC. Keep mappings and veto the loader before waking recovery.
    CtrExit_enterRecovery();
    static const char message[] = "Exit deadline: SD jobs may still be live. Keeping the heap mapped.\n";
    __real_svcOutputDebugString(message, sizeof(message) - 1);
    __atomic_store_n(&filesExitExpired, true, __ATOMIC_RELEASE);
    LightEvent_Signal(&filesEvent);
    // A live SOC session belongs to filesGuard, including a healthy Old upload past this deadline.
    if (CtrExitFiles_linkDown()) {
        // Give recovery time to finish. Only a process with no link ownership can end here.
        svcSleepThread(10000000000LL);
        if (CtrExitFiles_linkDown()) FILES_KERNEL_EXIT();
    }
    svcExitThread();
}

FILES_TEXT __attribute__((noreturn)) void CtrExitFiles_closeFailed(void) {
    filesCancelSocket();
    LightEvent_Signal(&filesEvent);
    // Park the caller while the recovery worker owns cleanup.
    for (;;) svcSleepThread(1000000000LL);
}

// A lab leave/fallback hands a live or starting link to the recovery worker.
// It must not close SOC while the sender still owns a socket.
FILES_TEXT __attribute__((noreturn)) void CtrExitFiles_labExit(void) {
    if (CtrExitFiles_linkDown()) CtrLeavekeep_exit(1);
    CtrExitFiles_closeFailed();
}

__attribute__((noipa, noreturn, section(".text_exitsafe_exit"))) void CtrExitFiles_errorExit(void) {
#ifdef ENABLE_WAD16
    CtrSaveguard_settle();
#endif
    if (CtrExitFiles_linkDown()) CtrLeavekeep_exit(1);
    // Keep main out of synchronous SOC IPC. Recovery owns a live SOC session.
    CtrExitFiles_closeFailed();
}

FILES_TEXT int CtrExitFiles_shutdown(int sock, int how) {
    __atomic_store_n(&filesPeer, 0, __ATOMIC_RELEASE);
    return shutdown(sock, how);
}

FILES_TEXT void CtrExit_closeFilesLog(void) {
    if (!__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE) ||
        !CtrLinkFiles_enabled() || !__atomic_load_n(&filesPeer, __ATOMIC_ACQUIRE) ||
        *CtrExit_filesLinkState.thread == NULL) {
        // No eligible file batch: close the log without waiting for a connect.
        CtrExit_closeLog();
        // The wrapper joined any sender during exit. Outside exit, the
        // legacy log close owns link teardown instead.
        if (__atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE) && !CtrExitFiles_closeSoc())
            CtrExitFiles_closeFailed();
        __atomic_store_n(&filesFinished, true, __ATOMIC_RELEASE);
        LightEvent_Signal(&filesEvent);
        return;
    }
    filesStartedMs = filesNowMs();
    __atomic_store_n(&filesActive, true, __ATOMIC_RELEASE);
    LightEvent_Signal(&filesEvent);
    filesPrepare(CtrExit_filesLinkState.report, NULL);
    CtrExit_flush();
    // Finish the writer before allowing the sender to see an empty log ring.
    // Its last log line must precede the files header on the same connection.
    *CtrExit_logState.stop = true;
    if (*CtrExit_logState.thread != NULL) {
        LightEvent_Signal(CtrExit_logState.event);
        if (!CTR_EXIT_WRITER_JOINED(*CtrExit_logState.thread)) CtrExitFiles_closeFailed();
    }
    *CtrExit_logState.linkStop = true;
    u32 waitAt = filesNowMs();
    while (threadJoin(*CtrExit_filesLinkState.thread, 100000000ULL) != 0) {
        if ((u32) (filesNowMs() - waitAt) >= FILES_LIMIT_MS + FILES_CANCEL_MS) CtrExitFiles_closeFailed();
    }
    // Joined sender: all prepared files and the end marker have been sent,
    // or the connection failed/cancelled. Close SOC before normal return.
    if (!CtrExitFiles_closeSoc()) CtrExitFiles_closeFailed();
    if (!CtrLog_finishFile()) CtrExitFiles_closeFailed();
    __atomic_store_n(&filesFinished, true, __ATOMIC_RELEASE);
}
