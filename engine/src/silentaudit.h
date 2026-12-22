#ifndef SILENTAUDIT_H
#define SILENTAUDIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>

// End of a complete session-exit record, before the logger's optional timestamp (audioscan.py).
#define SA_EXIT_TAIL " |end|"

#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(CTRPORT_SILENTAUDIT_HOST))
#define SA_ENABLED 1
#define SA_PICK(yes, no) yes
typedef enum {
#define SA(key, name, severity, why, site, build) Sa##key,
#include "silentaudit.def"
#undef SA
    SaEventCount
} SaEvent;

// room/frame: the last event's. firstFrame/firstRoom: the first event no taken line has shown yet; rooms: how many
// rooms those events came from, counted at each change of room between two of them (saturating).
typedef struct {
    uint32_t count, reported;
    uint64_t bytes, loadNanos;
    uint32_t packed;
    int32_t room, frame, detail;
    int32_t firstFrame;
    int16_t firstRoom;
    uint16_t rooms;
} SaRecord;

typedef struct {
    SaRecord records[SaPoolEmpty];  // Pool events read the allocator's own counters.
    unsigned soundContext;
    bool roomPrefetch;
    bool startupReady;
    uint64_t codeStart;
    SaEvent lastRead;
    uint32_t poolTotals[3], poolStart[3], poolReported;
    uint32_t failedAtStart, failedReported;
    const char* codePhases[SaCodeOther - SaCodeEntry + 1];
    const char* maskSprite;
} SaCounters;

struct DataWin;
struct Renderer;
uint64_t Sa_codeStart(void);
uint64_t Sa_codeFinish(void);
const char* Sa_codePhase(void);
size_t Sa_demandFread(void* data, size_t stride, size_t count, FILE* stream);
size_t Sa_planFread(void* data, size_t stride, size_t count, FILE* stream);
void Sa_planDuration(uint64_t elapsed);
void Sa_finishRoomPrefetch(struct Renderer* renderer);
void Sa_finishStartup(void);
uint8_t* Sa_maskAllocBits(size_t bitBytes, const char* sprite, uint8_t** masks);
void Sa_inputReplacement(bool reset, bool cursorReady, unsigned samples);
int Sa_remove(const char* path);
int Sa_rename(const char* from, const char* to);
ssize_t Sa_audioRead(int fd, void* dst, size_t size);
size_t Sa_audioFread(void* dst, size_t size, size_t count, FILE* stream);
void Sa_packRead(uint32_t size);
unsigned Sa_soundScope(unsigned directFlag);
void Sa_soundRestore(unsigned previous);
int Sa_preloadSound(int32_t sound, uint32_t bytes, uint32_t floor);
void Sa_reportWindow(void);
void Sa_reportExit(struct Renderer* renderer);
// The log's answer for one [audit] line (ctr_audioid.inc): CtrAudit_lineBegin, logInfo, then CtrAudit_lineEnd says
// whether the log took it. A line is left out when the ring is short of room: in play beside the warnings' reserve,
// at the session's end (final) at all; nothing waits. CtrAudit_reportEnd closes a session end's report with its
// "[audit] exit end" line.
void CtrAudit_lineBegin(bool final);
bool CtrAudit_lineEnd(void);
void CtrAudit_reportEnd(void);
#else
#define SA_PICK(yes, no) no
#endif
#endif
