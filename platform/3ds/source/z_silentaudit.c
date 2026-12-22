#include "silentaudit.h"

#ifdef SA_ENABLED
#include "load_trace.h"
#include "z_cdtopup.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#ifdef CTRPORT_SILENTAUDIT_HOST
#include "silentaudit_host.h"
#else
#include <3ds.h>
#include "runner.h"
#include "gettime.h"
#include "log.h"
#include "ctr_watchdog.h"
#include "ctr_frame_pacer.h"
#include "ctr_menu.h"
#include "ctr_perfsignals.h"
#endif

Runner* CtrHeldslow_liveRunner(void);
int CtrAudioSystem_preloadSfx(int32_t sound, uint32_t bytes, uint32_t floor);

#define CODE(group) __attribute__((noinline, optimize("Os"), section(".text_silentaudit_" #group)))
#define DATA(group) __attribute__((section(".rodata_silentaudit_" #group)))
#define NAMES(X) X(SOUND_MAIN_READ) X(CODE_MAIN_READ) X(INPUT_HISTORY_REPLACED) X(SAVE_MUTATION_FAILED) \
                 X(COLLISION_MASK_LOST) X(SELFVARS_POOL_EMPTY) X(SELFVARS_PREALLOC_FAILED)
#define NAME_ID(name) Name_##name,
enum { NAMES(NAME_ID) };
#undef NAME_ID
// Explicit arrays keep these strings out of the linker-wide merge pool.
// A merge in late text can shorten another input section and shift its successors.
#define NAME_TEXT(name) static const char name##Text[] DATA(labels) = #name;
NAMES(NAME_TEXT)
#undef NAME_TEXT
#define NAME_PTR(name) name##Text,
static const char* const names[] DATA(labels) = { NAMES(NAME_PTR) };
#undef NAME_PTR
#undef NAMES
enum { EXPECTED, UNEXPECTED };
static const char expected[] DATA(labels) = "EXPECTED";
static const char unexpected[] DATA(labels) = "UNEXPECTED";
static const char* const classes[] DATA(labels) = { expected, unexpected };
static const uint8_t tags[] DATA(labels) = {
#define SA(key, name, severity, why, site, build) 2 * Name_##name + severity,
#include "silentaudit.def"
#undef SA
};
#define SA(key, name, severity, why, site, build) static const char reason##key[] DATA(key) = why;
#include "silentaudit.def"
#undef SA
static const char* const reasons[] DATA(labels) = {
#define SA(key, name, severity, why, site, build) reason##key,
#include "silentaudit.def"
#undef SA
};
#define LABEL(event) names[tags[event] / 2], classes[tags[event] % 2], reasons[event]

// Sole writer and reader is the game thread. Mask parsing can precede runner
// construction. The exit snapshot resets this bank before the next session.
// A count is marked shown only when the log took its line (CtrAudit_lineEnd,
// ctr_audioid.inc): a window's line the ring has no room for is left out, and
// its events go in the next line. Such a line can carry events from more than
// one room: rooms= says from how many, first_room/first_frame where the first
// was, and last_room/last_frame where the last was (one room: rooms=1).
#ifdef __3DS__
static SaCounters bank __attribute__((section(".bss_silentaudit,\"aw\",%nobits @")));
#else
static SaCounters bank;
#endif

static CODE(shared) SaRecord* note(SaEvent event, size_t bytes, int detail) {
    SaRecord* rec = &bank.records[event];
    Runner* r = CtrHeldslow_liveRunner();
    int32_t room = r ? r->currentRoomIndex : -1, frame = r ? r->frameCount : -1;
    if (rec->count == rec->reported) {
        rec->firstRoom = (int16_t) room;
        rec->firstFrame = frame;
        rec->rooms = 1;
    } else if (room != rec->room && rec->rooms != UINT16_MAX) {
        ++rec->rooms;
    }
    rec->room = room;
    rec->frame = frame;
    rec->detail = detail;
    rec->bytes += bytes;
    ++rec->count;
    return rec;
}

static const char stepName[] DATA(code) = "step";
static const char drawName[] DATA(code) = "draw";
static const char waitName[] DATA(code) = "wait for frame";
static const char audioName[] DATA(code) = "audio update";
static const char presentName[] DATA(code) = "present";
static const char unknownPhase[] DATA(code) = "unmarked";
CODE(code) uint64_t Sa_codeStart(void) {
    return bank.codeStart = nowNanos();
}
CODE(code) uint64_t Sa_codeFinish(void) {
    uint64_t now = nowNanos();
    bank.records[bank.lastRead].loadNanos += now - bank.codeStart;
    return now;
}
// Keep the pinned reader independent of the late phase helper in GCC's call graph.
const char* Sa_bootCodePhaseForRead(void) __asm__("Sa_bootCodePhase");

CODE(code) size_t Sa_demandFread(void* data, size_t stride, size_t count, FILE* stream) {
    Runner* r = CtrHeldslow_liveRunner();
    // The explicit prefetch scope takes precedence over the frame-loop phase.
    const char* phase = Sa_bootCodePhaseForRead();
    SaEvent event = SaCodeEntry;
    if (phase && r && r->currentRoom) {
        if (!strcmp(phase, stepName)) event = SaCodeStep;
        else if (!strcmp(phase, drawName)) event = SaCodeDraw;
        else if (!strcmp(phase, waitName) || !strcmp(phase, audioName) ||
                 !strcmp(phase, presentName)) event = SaCodeOther;
    }
    bank.lastRead = event;
    bank.codePhases[event - SaCodeEntry] = phase;
    note(event, stride * count, 0);
    return LoadTrace_read(data, stride, count, stream);
}
CODE(code) size_t Sa_planFread(void* data, size_t stride, size_t count, FILE* stream) {
    note(SaCodePlan, stride * count, 0);
    return fread(data, stride, count, stream);
}
CODE(code) void Sa_planDuration(uint64_t elapsed) {
    bank.records[SaCodePlan].loadNanos += elapsed;
}
CODE(mask) uint8_t* Sa_maskAllocBits(size_t bitBytes, const char* sprite, uint8_t** masks) {
    uint8_t* bits = calloc(bitBytes, 1);
    if (!bits || !masks) {
        note(SaMaskLost, sizeof(*masks) + bitBytes, 0);
        bank.maskSprite = sprite;
    }
    return bits;
}

CODE(input) void Sa_inputReplacement(bool reset, bool cursorReady, unsigned samples) {
    SaEvent event = reset || (!cursorReady && !samples) ? SaInputInit :
                    cursorReady ? SaInputLive : SaInputMissing;
    note(event, 0, 0);
}

static CODE(save) int saveFailure(SaEvent event) {
    int err = errno;
    note(event, 0, err);
    errno = err;
    return -1;
}
CODE(save) int Sa_remove(const char* path) {
    int result = remove(path);
    return result == 0 ? result : saveFailure(SaSaveDelete);
}
CODE(save) int Sa_rename(const char* from, const char* to) {
    int result = rename(from, to);
    return result == 0 ? result : saveFailure(SaSaveRename);
}

static CODE(sound) void soundRead(size_t requested, bool packed) {
    if (threadGetCurrent() != NULL) return;
    unsigned context = bank.soundContext;
    SaEvent event = context == 0 ? SaSoundDemand : (SaEvent)(context - 1);
    SaRecord* rec = note(event, requested, packed);
    rec->packed += packed;
}
CODE(sound) ssize_t Sa_audioRead(int fd, void* dst, size_t size) {
    soundRead(size, false);
    return read(fd, dst, size);
}
CODE(sound) size_t Sa_audioFread(void* dst, size_t size, size_t count, FILE* stream) {
    soundRead(size * count, false);
    return LoadTrace_read(dst, size, count, stream);
}
CODE(sound) void Sa_packRead(uint32_t size) { soundRead(size, true); }
CODE(sound) unsigned Sa_soundScope(unsigned flag) {
    unsigned previous = bank.soundContext;
    if (!previous)
        bank.soundContext = 1 + (flag == 2 ? SaSoundVoice : flag == 1 ? SaSoundWorker :
                                              flag == 3 ? SaSoundQueue : SaSoundDemand);
    return previous;
}
CODE(sound) void Sa_soundRestore(unsigned previous) {
    bank.soundContext = previous;
}
CODE(sound) int Sa_preloadSound(int32_t sound, uint32_t bytes, uint32_t floor) {
    unsigned previous = bank.soundContext;
    bank.soundContext = SaSoundPlan + 1;
    int result = CtrAudioSystem_preloadSfx(sound, bytes, floor);
    bank.soundContext = previous;
    return result;
}

#define COUNT_FIELDS "[audit] %s %s %s %s n=%lu +%lu bytes=%llu"
#define WHERE_FIELDS " rooms=%lu first_room=%ld first_frame=%ld last_room=%ld last_frame=%ld"
static const char countsFmt[] DATA(summary) = COUNT_FIELDS " packed=%lu" WHERE_FIELDS " detail=%ld%s%s%s\n";
static const char codeFmt[] DATA(summary) = COUNT_FIELDS " load_us=%llu" WHERE_FIELDS " detail=%s%s\n";
static const char poolFmt[] DATA(pool) = "[audit] %s %s %s %s n=%lu +%lu entries8/16/32=%lu/%lu/%lu%s\n";
static const char failFmt[] DATA(poolfail) = "[audit] %s %s %s %s n=%lu +%lu%s\n";
static const char exitTail[] DATA(summary) = SA_EXIT_TAIL;
static const char spriteField[] DATA(summary) = " sprite=";
static const char emptyField[] DATA(summary) = "";
static const char windowName[] DATA(summary) = "window";
static const char exitName[] DATA(summary) = "exit";
// Cdtopup resets its three window counts after the pacing report, whether or not
// a line was taken, so they are added to the totals here every window. An exit can
// occur in the middle of that window. Exclude its prefix from the next session.
static CODE(pool) void reportEmptyPools(bool final) {
    uint32_t n = 0;
    for (unsigned k = 0; k < 3; ++k) {
        bank.poolTotals[k] += cdtopupStats.selfvarsEmpty[k] - bank.poolStart[k];
        bank.poolStart[k] = 0;
        n += bank.poolTotals[k];
    }
    uint32_t delta = n - bank.poolReported;
    if (!delta && !(final && n)) return;
    CtrAudit_lineBegin(final);
    logInfo(poolFmt, final ? exitName : windowName, LABEL(SaPoolEmpty), (unsigned long)n, (unsigned long)delta,
            (unsigned long)bank.poolTotals[0], (unsigned long)bank.poolTotals[1], (unsigned long)bank.poolTotals[2],
            final ? exitTail : emptyField);
    if (CtrAudit_lineEnd()) bank.poolReported = n;
}
static CODE(poolfail) void reportFailedAllocations(bool final) {
    uint32_t n = cdtopupPreallocFailed - bank.failedAtStart, delta = n - bank.failedReported;
    if (!delta && !(final && n)) return;
    CtrAudit_lineBegin(final);
    logInfo(failFmt, final ? exitName : windowName, LABEL(SaPoolFail), (unsigned long)n, (unsigned long)delta,
            final ? exitTail : emptyField);
    if (CtrAudit_lineEnd()) bank.failedReported = n;
}
static CODE(summary) void report(bool final) {
    const char* summary = final ? exitName : windowName;
    const char* tail = final ? exitTail : emptyField;
    for (unsigned i = 0; i < SaPoolEmpty; ++i) {
        SaRecord* rec = &bank.records[i];
        unsigned n = rec->count, delta = n - rec->reported;
        if (!n || (!final && !delta)) continue;
        // A +0 line (the exit's) shows no events: rooms=0 and no first event.
        unsigned long rooms = delta ? rec->rooms : 0;
        long firstRoom = delta ? rec->firstRoom : -1, firstFrame = delta ? rec->firstFrame : -1;
        CtrAudit_lineBegin(final);
        if (i >= SaCodePlan && i <= SaCodeOther) {
            const char* phase = i == SaCodePlan ? NULL : bank.codePhases[i - SaCodeEntry];
            logInfo(codeFmt, summary, LABEL(i), (unsigned long)n, (unsigned long)delta,
                    (unsigned long long)rec->bytes, (unsigned long long)(rec->loadNanos / 1000),
                    rooms, firstRoom, firstFrame, (long)rec->room, (long)rec->frame, phase ? phase : unknownPhase, tail);
        } else {
            const char* sprite = i == SaMaskLost ? bank.maskSprite : NULL;
            logInfo(countsFmt, summary, LABEL(i), (unsigned long)n, (unsigned long)delta,
                    (unsigned long long)rec->bytes, (unsigned long)rec->packed,
                    rooms, firstRoom, firstFrame, (long)rec->room, (long)rec->frame, (long)rec->detail,
                    sprite ? spriteField : emptyField, sprite ? sprite : emptyField, tail);
        }
        if (CtrAudit_lineEnd()) rec->reported = n;
    }
    reportEmptyPools(final);
    reportFailedAllocations(final);
}
CODE(summary) void Sa_reportWindow(void) {
    report(false);
#ifdef CTRPORT_SILENTAUDIT_HOST
    CtrPacer_logLevelStats();
#else
    CtrPerf_reportWindow();
#endif
}
// The session end's lines never wait (it runs before the exit's deadline is
// armed and the saves are flushed): one the ring has no room for is left out,
// and the report's end line (CtrAudit_reportEnd) says so. The next session
// starts from nothing, so its counts are not shown again.
CODE(summary) void Sa_reportExit(struct Renderer* renderer) {
    (void) renderer;
    report(true);
    CtrAudit_reportEnd();
    memset(&bank, 0, sizeof(bank));
    memcpy(bank.poolStart, cdtopupStats.selfvarsEmpty, sizeof(bank.poolStart));
    bank.failedAtStart = cdtopupPreallocFailed;
#ifndef CTRPORT_SILENTAUDIT_HOST
    CtrPerf_reportExit();
#endif
}

void CtrGameover_finishRoomPrefetch(struct Renderer* renderer);
static const char roomPrefetchPhase[] __attribute__((section(".rodata_roomprefetchaudit"))) = "room entry prefetch";

// Keep both helpers out of line and small so the existing audit readers stay pinned.
__attribute__((noinline, optimize("Os"), section(".text_roomprefetchaudit")))
void Sa_finishRoomPrefetch(struct Renderer* renderer) {
    // Both room changes and same-room restarts prepare code after frame submission.
    // Leave the watchdog's marks intact for frame timing diagnostics.
    bool previous = bank.roomPrefetch;
    bank.roomPrefetch = true;
    CtrGameover_finishRoomPrefetch(renderer);
    bank.roomPrefetch = previous;
}

__attribute__((noinline, optimize("Os"), section(".text_roomprefetchaudit")))
const char* Sa_codePhase(void) {
    return bank.roomPrefetch ? roomPrefetchPhase : CtrWatchdog_phase();
}

// Keep the original classifier's call edge and layout independent of startup.
const char* Sa_codePhaseForRead(void) __asm__("Sa_codePhase");
static const char startupStepPhase[] __attribute__((section(".rodata_bootreads"))) = "startup step";

__attribute__((noinline, optimize("Os"), section(".text_bootreads")))
const char* Sa_bootCodePhase(void) {
    const char* phase = Sa_codePhaseForRead();
    if (!bank.startupReady && phase && !strcmp(phase, stepName)) {
        const Runner* runner = CtrHeldslow_liveRunner();
        // Normal boot steps at frame 0. The bench boot steps at frame 1.
        if (runner && runner->currentRoomIndex == 0 &&
            (runner->frameCount == 0 || runner->frameCount == 1)) return startupStepPhase;
    }
    return phase;
}

__attribute__((noinline, optimize("Os"), section(".text_bootreads")))
void Sa_finishStartup(void) {
    // Sa_reportExit clears this flag for the next frontend load.
    bank.startupReady = true;
}
#endif
