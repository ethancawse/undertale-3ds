#ifndef CTR_PERFSIGNALS_H
#define CTR_PERFSIGNALS_H

#include <stdarg.h>
#include <stdint.h>
#include "ctr_memory.h"

#define CTR_PERF_TILE_FRAME_NS (5u * 1000000u)

typedef enum {
    CtrWriterContext, CtrWriterVariable, CtrWriterString, CtrWriterVtext, CtrWriterLanguage,
    CtrWriterCamera, CtrWriterNonAscii, CtrWriterLength, CtrWriterText, CtrWriterForced,
    CtrWriterDeclineCount
} CtrWriterDecline;

// The session total and first event in the current report window. Frame -1 means no runner.
typedef struct {
    uint32_t count, reported;
    int32_t firstFrame;
} CtrPerfWindowCount;

typedef struct {
    CtrPerfWindowCount reason[CtrWriterDeclineCount];
    int32_t code;
} CtrWriterDeclines;

extern CtrWriterDeclines CtrPerf_writerDeclines;

void CtrPerf_noteRingBeginWait(const char* legacyFormat, const char* reason, unsigned long start, unsigned long end, unsigned long words);
bool CtrPerf_reportRingBeginWaits(uint32_t count);
void CtrGpu_reportRingBeginWaits(void);

bool CtrPerf_tryLog(const char* format, ...) __attribute__((format(printf, 1, 2)));
bool CtrPerf_tryVLog(const char* format, va_list va);

void CtrPerf_setTextureCache(CtrHeapReliever reliever, void* context);
void CtrPerf_logTextureStats(const char* format, ...);

bool CtrPerf_busyHeldFence(void);
bool CtrPerf_busyRetryFence(void);
void CtrPerf_sleepHeldFence(int64_t nanos);
void CtrPerf_sleepRetryFence(int64_t nanos);
void CtrPerf_reportGpuFences(void);

typedef enum { CtrSaveOpen, CtrSaveRename, CtrSaveDirectory, CtrSaveBarrierCount } CtrSaveBarrier;
void CtrPerf_noteSaveQueueWait(CtrSaveBarrier operation, uint64_t ticks);
void CtrPerf_paintRoomBlack(bool fill);

void CtrPerf_reportWindow(void);
void CtrPerf_reportExit(void);

#endif
