#ifndef CTRPORT_CTR_EXIT_LOG_STATE_H
#define CTRPORT_CTR_EXIT_LOG_STATE_H

#include <3ds.h>
#include <stdio.h>
#include "log.h"

#define LOG_BUFFER_SIZE 1024
#define WRITER_WARNING_RESERVE (8 * 1024)
#define WRITER_WAIT_NS 3000000000LL
#define WRITER_POLL_NS 1000000LL

enum { RECORD_LINE, RECORD_LINK, RECORD_FLUSH, RECORD_TEXT };
typedef struct {
    u16 kind;
    u16 size;
} RecordHeader;

// RECORD_LINE's payload header, followed by its NUL-ended format and packed arguments.
typedef struct {
    u8 type;
    u8 flags;
    u16 formatSize;
    PrintConsole* target;
    uint64_t elapsedUs;
} LineHeader;

// A rejected record needs its existing synchronous fallback. An intentional
// drop must not be retried or drawn.
typedef enum {
    LOG_POST_SYNC,
    LOG_POST_QUEUED,
    LOG_POST_DROPPED,
} LogPostResult;

// ctr_log.c exports only this late pointer table; its existing private objects
// keep their linkage, layout and compiler anchor grouping. Order matches asm.
typedef struct {
    char* data;
    u32 size;
    u32 head, tail;
} ByteRing;

typedef struct {
    ByteRing* ring;
    LightLock* lock;
    LightEvent* event;
    Thread* thread;
    volatile bool* stop;
    volatile bool* running;
    u32* asked;
    volatile u32* done;
    volatile u32* consoleQueued;
    volatile bool* linkStop;
    _Atomic(FILE*)* file; // Open predicate only. Stream I/O also requires ctr_log.c's logLock.
    LogPostResult (*post)(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
    bool (*postBefore)(u16 kind, const void* payload, u32 size, u64 deadline);
} CtrExitLogState;

extern const CtrExitLogState CtrExit_logState;
// False if a synchronous caller still owns the stream. Only a guarded exit can hand off recovery.
bool CtrLog_finishFile(void);
LogPostResult CtrExit_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
// Lines APT callbacks dropped (ctr_exit_log.c), by logType; ctr_log.c's drop notice takes and reports them.
extern u32 CtrExit_callbackDropped[4];

// The exit's join on the log writer. Release: a fixed 250 ms. Lab builds (labsend): an Old console's slow SD
// card kept the writer flushing log.txt past 250 ms, and the cancel that followed cut the PC's log and files mid-
// exit, so the lab waits while the writer moves (ctr_exit_files.c).
#ifdef CTRPORT_LAB_EXIT_LINK
bool CtrExitFiles_joinWriter(Thread writer);
#define CTR_EXIT_WRITER_JOINED(writer) CtrExitFiles_joinWriter(writer)
#else
#define CTR_EXIT_WRITER_JOINED(writer) (threadJoin((writer), 250000000ULL) == 0)
#endif

#ifdef ENABLE_WAD16
typedef struct {
    const LightLock* link;
    const u32* mainThreadId;
    const bool* frameTimed;
    LogPostResult (*post)(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
    void (*writeLine)(logType type, u8 flags, PrintConsole* target, const char* text);
} CtrPerfLogSources;
extern const CtrPerfLogSources CtrPerf_logSources;

LogPostResult CtrPerf_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
void CtrPerf_logRingSleep(s64 timeout);
void CtrPerf_logSyncLine(logType type, u8 flags, PrintConsole* target, const char* text);
#endif

#endif
