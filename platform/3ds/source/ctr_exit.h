#ifndef CTRPORT_CTR_EXIT_H
#define CTRPORT_CTR_EXIT_H

#include <stdbool.h>
#include <stdint.h>

// Exit-only replacements. Existing teardown order and function slots stay put.
// The deadline trigger is created before gameplay, without a heap trampoline.
// Word-sized so this late-BSS object's final flag cannot leave the 3DSX data
// segment with a non-word-sized p_memsz (3dsxtool rejects that segment).
extern uint32_t CtrExit_started;
enum { CTR_EXIT_ERROR_SCREEN = 2, CTR_EXIT_ERROR_LEAVING = 3 };
void CtrExit_stalledRead(void) __attribute__((noreturn));
void CtrAudio_stalledShutdown(void) __attribute__((noreturn));
enum CtrWorkerFatal {
    CTR_WORKER_ABORT = 1, CTR_WORKER_BREAK, CTR_WORKER_DATA, CTR_WORKER_PREFETCH,
    CTR_WORKER_UNDEFINED, CTR_WORKER_VFP, CTR_WORKER_CONSUMED
};
void CtrExit_postWorkerFatal(enum CtrWorkerFatal kind);
void CtrExit_postWorkerCrash(enum CtrWorkerFatal kind, uintptr_t pc, uintptr_t lr, uintptr_t far);
void CtrExit_pollWorkerFatal(void);
void CtrExit_markMainThread(void);
void CtrExit_workerScreenReady(void);
void CtrExit_openLog(const char* path);
void CtrExit_begin(int seconds);
void CtrExit_logBegin(const char* format, ...);
void CtrExit_screenPass(void);
void CtrExit_enterRecovery(void);
#ifdef CTRPORT_FIGHTGAL
uint64_t CtrExit_originalRemainingNs(void);
void FightgalExit_seal(void);
void FightgalExit_revoke(void);
void FightgalExit_finish(bool saveSettled);
#endif
void CtrExit_flush(void);
void CtrExit_closeLog(void);
// HOME, sleep and close (ctr_exit_log.c): between Enter and Leave (nested, any thread) this thread's log lines and
// flushes never wait on the SD card; a breadcrumb waits by its scope's one deadline. CtrExit_callbackFlush is
// CtrLog_flush's first step.
void CtrExit_callbackEnter(void);
void CtrExit_callbackLeave(void);
void CtrExit_callbackBreadcrumb(void);
bool CtrExit_callbackFlush(void);
// Exit-only file delivery: a connected peer gets one bounded batch.
bool CtrExitFiles_cancelled(void);
bool CtrExitFiles_stopsConnecting(void);
void CtrExitFiles_noteConnected(void);
int CtrExitFiles_shutdown(int sock, int how);
int CtrExitFiles_shutdownDrained(int sock, int how);
void CtrExit_closeFilesLog(void);
void CtrExitFiles_openLog(const char* path);
void CtrExitFiles_exitDeadline(void) __attribute__((noreturn));
void CtrExitFiles_errorDeadline(void) __attribute__((noreturn));
void CtrExit_keepDeadlineExit(void);
void CtrExitFiles_closeFailed(void) __attribute__((noreturn));
void CtrExitFiles_labExit(void) __attribute__((noreturn));
void CtrExitFiles_errorExit(void) __attribute__((noreturn));
void CtrExitFiles_startFailed(void) __attribute__((noreturn));

#endif
