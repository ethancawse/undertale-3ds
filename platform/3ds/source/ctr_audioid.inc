// audioid (UNDERTALE): the backend's silent physical refusals are counted where they happen and shown in the
// [audit] window lines (a fallback that fires is visible). Under audhandle the game keeps its
// handle, so it may treat the sound as playing while the player hears nothing; only the log shows it. Three counts,
// all registered in tools/analysis/fallback_table.json:
// - AUDIO_VOICE_REFUSED: a voice claim found every voice the game may use busy with sounds of higher priority
//   (claimVoice's -1, seen at playSoundImpl's free of the source path; flowendClaimVoice's -1, seen in
//   flowendPlaySound: its play's id stays -1 only then);
// - AUDIOID_STREAM_STOLEN: a claim stopped a playing stream to free its voice or its stream context for another sound
//   (the victim stop in claimVoice, claimStreamContext and flowendClaimVoice). It counts only when stopStreamVoice's
//   locked decision stopped the stream: a stream whose decode thread reached its end first is not stopped there, and
//   is not counted.
// - AUDIO_SFX_STOLEN: a claim cut a sound playing from memory (an SFX voice), or one still
//   waiting for its source, to free its voice for another sound (the same victim stops). PC's default 128 channels
//   (against NDSP's 24) would still let the player hear every one. The claims retire finished voices just before they
//   pick, so the victim was live. Asriel's lightning bursts reach 24 voices; the victim is then the oldest voice at
//   the new sound's priority, there an older copy of the same bolt sound.
// The sites call these through ctr_audio_utaudio.h's AUDIOID_* names. The game's own stops, a stream's end and
// shutdown call stopVoice directly and are never counted.
//
// Counting is a few stores in late statics, on the game thread, which makes every claim. The counts are published
// on the game thread where window lines already print: at each [perf] window after silentaudit's own lines (CMake:
// --wrap=Sa_reportWindow), before each bench scene's "Bench: scene" line (--wrap=CtrBench_lateSceneStart, and
// CtrBench_tourScene for the tour's rooms), so a scene's events stay with it, and at the session's end
// (--wrap=Sa_reportExit). Each line carries the count since boot, the count since the last line the log took and the
// first and last frames of those events (the [slow] records' numbering):
//   [audit] <window|exit> AUDIO_VOICE_REFUSED UNEXPECTED n=<since boot> +<not shown yet> first_frame=<f> last_frame=<f>
// A count is shown once, by the one line the log took (__wrap_CtrExit_postRecord says which): a line the log has no
// room for is not dropped but left out, and its events go in the next line. The game thread never waits for room: a
// window's line leaves the warnings' reserve as every ordinary line does, and a scene's line and the session end's
// may use the reserve. The session end's report closes with a line that says whether it is complete
// (CtrAudit_reportEnd).
#ifdef ENABLE_WAD16

#include "ctr_exit.h" // CtrExit_started
#include "silentaudit.h"
#include "ctr_exit_log_state.h" // the log ring and its lock (ctr_log.c's late pointer table)

#define AUDIOID_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_audioid")))
#define AUDIOID_CONST __attribute__((section(".rodata_audioid_in_text")))

enum { AUDIOID_VOICE, AUDIOID_STREAM, AUDIOID_SFX, AUDIOID_KINDS };

// A bench scene's id as tourNext and startNextScene print it (ctr_benchmark.c's SceneResult.id), the scanner's key.
#define AUDIOID_SCENE_ID 32

// The events of one kind not shown yet, from one bench scene: its id, "" before the first scene began. A line that
// was left out keeps its scene, so a room's count never moves to the room after it, whichever of the two lines the
// log took. lost names the last scene of a slot that had to merge scenes (audioidNote).
typedef struct {
    uint32_t count;
    int32_t firstFrame, lastFrame;
    char scene[AUDIOID_SCENE_ID], lost[AUDIOID_SCENE_ID];
} AudioidSlot;

typedef struct {
    uint32_t count, reported; // since boot (saturating), and how many of those a line has shown
    AudioidSlot slot[2]; // [1] the newest scene's events not shown yet; [0] an earlier scene's, printed first
} AudioidCount;

// NOBITS like every other late static: GCC types a section named .bss_<x> as PROGBITS unless told, and one PROGBITS
// input makes late_reserve.ld's .late.bss file-backed, so .bss and late .bss (431 KiB of zeros) land in the file.
#define AUDIOID_BSS __attribute__((section(".bss_audioid,\"aw\",%nobits @")))

static AudioidCount audioidCounts[AUDIOID_KINDS] AUDIOID_BSS;
static char audioidScene[AUDIOID_SCENE_ID] AUDIOID_BSS; // the bench scene in play; "" until the first begins

// The [audit] line being logged: the thread logging it (its TLS pointer; NULL between lines), how the log may take
// it, and whether it did (__wrap_CtrExit_postRecord). A later unit's lines (CtrAudit_publishNext) use it the same way:
// audioidLineBegin, logInfo, then audioidLineEnd says whether the log took the line. depth is 1 while the wrapper
// handles that line: a record posted from inside it (any nested log line) goes to postRecord as it is, and never
// sets taken.
enum { AUDIOID_PLAY, AUDIOID_SCENE, AUDIOID_END };
typedef struct {
    void* thread;
    uint32_t mode; // for the whole publish: a window in play, a bench scene's start, or the session's end
    bool taken;
    uint8_t depth;
    uint8_t endSleeps; // this session end's 1 ms waits for the writer's lock so far (AUDIOID_END_SLEEPS at most)
    uint32_t endLines, endLeft; // this session end's "[audit] exit " lines the ring took, and lines it left out
} AudioidLine;
static AudioidLine audioidLine AUDIOID_BSS;

// ctr_log.c's WRITER_WARNING_RESERVE: in play, an ordinary line leaves this much of the log ring to warnings.
#define AUDIOID_WARNING_RESERVE (8 * 1024)
// The most 1 ms waits a whole session end makes for the writer's lock (audioidPost).
#define AUDIOID_END_SLEEPS 10

// The scene tag: " scene=<id>" (@outside: before the first scene), or " scene_lost=<first>,<last>" for a slot that
// merged scenes. None while no bench scene has begun (play without the bench, or the bench's boot): no room line is
// in the log before such a line, so the scanner, going by the line's place, gives it to no scene.
static const char audioidFormat[] AUDIOID_CONST =
    "[audit] %s %s UNEXPECTED n=%lu +%lu first_frame=%ld last_frame=%ld%s%s%s%s%s\n";
static const char audioidNames[AUDIOID_KINDS][20] AUDIOID_CONST = {"AUDIO_VOICE_REFUSED", "AUDIO_STREAM_STOLEN",
                                                                   "AUDIO_SFX_STOLEN"};
static const char audioidWindow[] AUDIOID_CONST = "window";
static const char audioidExit[] AUDIOID_CONST = "exit";
static const char audioidTagScene[] AUDIOID_CONST = " scene=";
static const char audioidTagLost[] AUDIOID_CONST = " scene_lost=";
static const char audioidOutside[] AUDIOID_CONST = "@outside";
static const char audioidComma[] AUDIOID_CONST = ",";
static const char audioidNone[] AUDIOID_CONST = "";
static const char audioidEndFormat[] AUDIOID_CONST = "[audit] exit end lines=%lu left=%lu" SA_EXIT_TAIL "\n";
static const char audioidExitTail[] AUDIOID_CONST = SA_EXIT_TAIL;

Runner* CtrHeldslow_liveRunner(void);
void __real_Sa_reportWindow(void);
void __wrap_Sa_reportWindow(void);
void __real_Sa_reportExit(Renderer* renderer);
void __wrap_Sa_reportExit(Renderer* renderer);
// startNextScene's one call passes the format and two strings (ctr_benchmark.c); the variadic call and this fixed
// one put them in the same registers.
void __real_CtrBench_lateSceneStart(const char* format, ...);
void __wrap_CtrBench_lateSceneStart(const char* format, const char* id, const char* title);
// tourNext's two "Bench: scene" lines (ctr_benchmark_rows.h's BENCH_TOUR_SCENE, in place of logInfo).
void CtrBench_tourScene(const char* format, const char* id, const char* title);
#if defined(CTRPORT_HAVE_TREMOR) // musguess (ctr_musguess.inc): the line follows a fresh song spare's ask
void CtrAudioSystem_sceneMusguess(const char* format, const char* id, const char* title);
void CtrAudioSystem_tourMusguess(const char* format, const char* id, const char* title);
#define AUDIOID_SCENE_NEXT CtrAudioSystem_sceneMusguess
#define AUDIOID_TOUR_NEXT CtrAudioSystem_tourMusguess
#else
#define AUDIOID_SCENE_NEXT __real_CtrBench_lateSceneStart
#define AUDIOID_TOUR_NEXT logInfo
#endif
LogPostResult __real_CtrExit_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
LogPostResult __wrap_CtrExit_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable);
// silentaudit's [audit] lines (z_silentaudit.c) take the same answer (silentaudit.h declares these too).
void CtrAudit_lineBegin(bool final);
bool CtrAudit_lineEnd(void);
void CtrAudit_reportEnd(void);
// A later unit's counts, published with these: ctr_audiolock.inc defines it in this file in the boost build, where
// the declaration is plain so that a second definition fails the link; weak (and absent) otherwise.
#if defined(CTRPORT_AUDIOBOOST)
void CtrAudit_publishNext(const char* summary);
#else
void CtrAudit_publishNext(const char* summary) __attribute__((weak));
#endif
// libctru's own lock calls. This file compiles with -D LightLock_Lock=CtrAudioBoost_lock (and _Unlock) in the boost
// build (sfxlate_boost.cmake), whose lock may log a pending report first; the log's lock is never an audio lock, so
// the wrapper takes it by the raw names and nothing logs while it holds the line.
void audioidRawLock(LightLock* lock) __asm__("LightLock_Lock");
void audioidRawUnlock(LightLock* lock) __asm__("LightLock_Unlock");

AUDIOID_CODE static void audioidCopyId(char* to, const char* from) {
    int i = 0;
    for (; i < AUDIOID_SCENE_ID - 1 && from[i] != '\0'; i++) to[i] = from[i];
    to[i] = '\0';
}

AUDIOID_CODE static bool audioidSameId(const char* a, const char* b) {
    for (int i = 0; i < AUDIOID_SCENE_ID; i++) {
        if (a[i] != b[i]) return false;
        if (a[i] == '\0') break;
    }
    return true;
}

// Events wait in the newest slot while their scene lasts. When a later scene's first event comes and they still
// wait, they move to the older slot. If that one is taken too (no line of the last two scenes got into the log),
// the two merge, and their line says which scenes they came from instead of giving them to one: attribution lost.
AUDIOID_CODE static void audioidNote(int kind) {
    AudioidCount* c = &audioidCounts[kind];
    Runner* runner = CtrHeldslow_liveRunner();
    int32_t frame = runner != NULL ? runner->frameCount : -1;
    if (c->count == UINT32_MAX) return;
    AudioidSlot* now = &c->slot[1];
    if (now->count != 0 && !audioidSameId(now->scene, audioidScene)) {
        AudioidSlot* old = &c->slot[0];
        if (old->count == 0) {
            *old = *now; // the newest slot never merges, so its lost is empty: the moved slot has none either
        } else {
            old->count += now->count;
            old->lastFrame = now->lastFrame;
            audioidCopyId(old->lost, now->scene);
        }
        now->count = 0;
    }
    if (now->count == 0) {
        now->firstFrame = frame;
        audioidCopyId(now->scene, audioidScene);
    }
    now->lastFrame = frame;
    now->count++;
    c->count++;
}

// stopStreamVoice sets the context's stopRequested only when, under the context's lock, the stream had not ended
// (CTX_DONE) and was not stopping already; only startStream, on this thread, clears it. So the flag turning true
// across the stop is that locked decision: the stream was playing and this stop ended it. A stream whose decode
// thread reached its end before the lock is freed without a stop, and is not counted. An SFX or pending victim is
// always cut by the stop (AUDIO_SFX_STOLEN).
AUDIOID_CODE static void audioidSteal(CtrAudioSystem* ca, int vi) {
    Voice* v = &ca->voices[vi];
    StreamContext* s = v->kind == VOICE_STREAM ? &ca->streams[v->ctx] : NULL;
    bool stopping = s != NULL && s->stopRequested, effect = v->kind == VOICE_SFX || v->kind == VOICE_PENDING;
    stopVoice(ca, vi);
    if (s != NULL && !stopping && s->stopRequested) audioidNote(AUDIOID_STREAM);
    if (effect) audioidNote(AUDIOID_SFX);
}

AUDIOID_CODE static void audioidRefusedFree(void* path) {
    audioidNote(AUDIOID_VOICE);
    free(path);
}

AUDIOID_CODE static void audioidRefused(void) {
    audioidNote(AUDIOID_VOICE);
}

AUDIOID_CODE static void audioidLineBegin(void) {
    audioidLine.taken = false;
    __atomic_store_n(&audioidLine.thread, getThreadLocalStorage(), __ATOMIC_RELAXED);
}

AUDIOID_CODE static bool audioidLineEnd(void) {
    __atomic_store_n(&audioidLine.thread, NULL, __ATOMIC_RELAXED);
    return audioidLine.taken;
}

// silentaudit's window lines print before audioidPublish sets the mode (__wrap_Sa_reportWindow calls the real one
// first), so each of its lines sets its own: a window's in play, or the session's end (final), which may use the
// reserve.
AUDIOID_CODE void CtrAudit_lineBegin(bool final) {
    audioidLine.mode = final ? AUDIOID_END : AUDIOID_PLAY;
    audioidLineBegin();
}

AUDIOID_CODE bool CtrAudit_lineEnd(void) {
    return audioidLineEnd();
}

AUDIOID_CODE static void audioidRingPut(ByteRing* ring, const void* src, u32 length) { // ctr_log.c's ringPut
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

// postLine's one call to the log's producer (CMake: --wrap=CtrExit_postRecord); every other record goes on as before.
// An [audit] line of audioidLineBegin's thread is put in the ring here, under the writer's lock as postRecord puts a
// line, or not at all, and audioidLine.taken says which. In play it leaves the
// warnings' reserve as postRecord does, but keeps its own pending counts, so
// platformLog must not write a dropped line itself.
// The session's end (AUDIOID_END) runs after the last frame but before CtrExit_begin arms the exit's deadline and
// before the saves are flushed (main.c). There a line never waits for room and is never written synchronously: a
// writer stalled in fputs/fflush holds the stream's lock (ctr_log.c's logLock), and postRecord's synchronous fallback
// would wait behind it for good. So the line goes in the ring at once, where it may use the
// warnings' reserve, or is left out. The writer's lock is only tried: its holders copy bytes and never do I/O under
// it, so a busy lock is tried again after a 1 ms sleep, AUDIOID_END_SLEEPS sleeps in all for the whole session end.
// Its lines thus keep their order in the ring, and the writer delivers them, as late as the exit's own deadline
// allows (CtrExit_closeLog).
static inline __attribute__((always_inline)) LogPostResult audioidPost(AudioidLine* line, u16 kind, const void* payload,
                                                                       u32 size, bool forConsole) {
    const CtrExitLogState* log = &CtrExit_logState;
    bool exiting = __atomic_load_n(&CtrExit_started, __ATOMIC_ACQUIRE);
    if (!*log->running) {
        // Never fall back to foreground I/O for the final report, even if thread creation failed with a file open.
        if (line->mode == AUDIOID_END || exiting) return LOG_POST_DROPPED;
        line->taken = true; // preserve the ordinary synchronous route in play
        return __real_CtrExit_postRecord(kind, payload, size, forConsole, true);
    }
    // Once the exit began the writer may be stuck holding its lock: only try it, as the exit producer does. The
    // session's end tries it too, within its sleeps (above).
    bool locked = true;
    if (exiting || line->mode == AUDIOID_END) {
        while (!(locked = LightLock_TryLock(log->lock) == 0) && !exiting && line->endSleeps < AUDIOID_END_SLEEPS) {
            line->endSleeps++;
            svcSleepThread(WRITER_POLL_NS);
        }
    } else audioidRawLock(log->lock);
    struct { u16 kind, size; } header = {kind, (u16) size};
    u32 need = (u32) sizeof(header) + size + (line->mode == AUDIOID_PLAY ? AUDIOID_WARNING_RESERVE : 0);
    bool put = locked && *log->running && log->ring->size - (log->ring->head - log->ring->tail) >= need;
    if (put) {
        audioidRingPut(log->ring, &header, sizeof(header));
        audioidRingPut(log->ring, payload, size);
        if (forConsole) __atomic_add_fetch(log->consoleQueued, 1, __ATOMIC_SEQ_CST);
    }
    if (locked) audioidRawUnlock(log->lock);
    if (put) {
        LightEvent_Signal(log->event);
        line->taken = true;
        return LOG_POST_QUEUED;
    }
    return LOG_POST_DROPPED; // the next line shows these events; a session end's report says it left a line out
}

AUDIOID_CODE LogPostResult __wrap_CtrExit_postRecord(u16 kind, const void* payload, u32 size, bool forConsole, bool droppable) {
    AudioidLine* line = &audioidLine;
    void* owner = __atomic_load_n(&line->thread, __ATOMIC_RELAXED);
    if (owner == NULL || owner != getThreadLocalStorage() || !droppable || line->depth != 0)
        return __real_CtrExit_postRecord(kind, payload, size, forConsole, droppable);
    line->depth = 1;
    line->taken = false;
    LogPostResult result = audioidPost(line, kind, payload, size, forConsole);
    line->depth = 0;
    if (line->mode == AUDIOID_END) {
        if (!line->taken) line->endLeft++;
        else line->endLines++;
    }
    return result;
}

// Close the session report after its counts and long-wait details. All of those records carry SA_EXIT_TAIL, so a
// torn line's prefix is not evidence that the whole line survived. lines= counts admissions, left= counts declined
// submissions. A declined count can also defer its dependent lines. A missing footer or fewer intact records than
// advertised is a cut report. The footer alone is not a write/flush acknowledgement.
AUDIOID_CODE void CtrAudit_reportEnd(void) {
    unsigned long lines = audioidLine.endLines, left = audioidLine.endLeft;
    audioidLine.mode = AUDIOID_END;
    audioidLineBegin();
    logInfo(audioidEndFormat, lines, left);
    audioidLineEnd();
}

// One line per slot with events, the earlier scene's first, each with its scene. A count is marked shown only when
// the log took its line; otherwise its events stay for the next line, and the kind's later slot waits behind it.
AUDIOID_CODE static void audioidPublish(const char* summary, uint32_t mode) {
    audioidLine.mode = mode;
    bool tagged = audioidScene[0] != '\0';
    const char* tail = mode == AUDIOID_END ? audioidExitTail : audioidNone;
    for (int k = 0; k < AUDIOID_KINDS; k++) {
        AudioidCount* c = &audioidCounts[k];
        for (int s = 0; s < 2; s++) {
            AudioidSlot* slot = &c->slot[s];
            if (slot->count == 0) continue;
            bool lost = slot->lost[0] != '\0'; // only after a scene began
            const char* tag = !tagged ? audioidNone : lost ? audioidTagLost : audioidTagScene;
            const char* scene = !tagged ? audioidNone : slot->scene[0] != '\0' ? slot->scene : audioidOutside;
            audioidLineBegin();
            logInfo(audioidFormat, summary, audioidNames[k], (unsigned long) (c->reported + slot->count),
                    (unsigned long) slot->count, (long) slot->firstFrame, (long) slot->lastFrame, tag, scene,
                    lost ? audioidComma : audioidNone, slot->lost, tail);
            if (!audioidLineEnd()) break;
            c->reported += slot->count;
            slot->count = 0;
        }
    }
#if defined(CTRPORT_AUDIOBOOST)
    CtrAudit_publishNext(summary);
#else
    if (CtrAudit_publishNext != NULL) CtrAudit_publishNext(summary);
#endif
}

AUDIOID_CODE void __wrap_Sa_reportWindow(void) {
    __real_Sa_reportWindow();
    audioidPublish(audioidWindow, AUDIOID_PLAY);
}

AUDIOID_CODE void __wrap_Sa_reportExit(Renderer* renderer) {
    audioidLine.endSleeps = 0; // a new session's end, and its report
    audioidLine.endLines = audioidLine.endLeft = 0;
    audioidPublish(audioidExit, AUDIOID_END);
    __real_Sa_reportExit(renderer);
}

// A scene's start: the room before's counts first (with their scene), then the new scene's events carry its id.
AUDIOID_CODE void __wrap_CtrBench_lateSceneStart(const char* format, const char* id, const char* title) {
    audioidPublish(audioidWindow, AUDIOID_SCENE);
    audioidCopyId(audioidScene, id);
    AUDIOID_SCENE_NEXT(format, id, title);
}

AUDIOID_CODE void CtrBench_tourScene(const char* format, const char* id, const char* title) {
    audioidPublish(audioidWindow, AUDIOID_SCENE);
    audioidCopyId(audioidScene, id);
    AUDIOID_TOUR_NEXT(format, id, title);
}

#undef AUDIOID_WARNING_RESERVE
#undef AUDIOID_CONST
#undef AUDIOID_CODE
#undef AUDIOID_SCENE_NEXT
#undef AUDIOID_TOUR_NEXT

#endif
