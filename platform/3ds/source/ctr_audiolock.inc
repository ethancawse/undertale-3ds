// audiolock (UNDERTALE, Old 3DS): the game thread's waits on the audio locks, in every build.
// When a lower-priority audio worker holds loadLock or msgLock and gets preempted, the game thread can wait for it:
// 14.9 ms and 17.5 ms waits were measured, each next to a held frame. Those measurements came before
// sfxlate's boost (z_audioboost.c), which raises the loader and the opener while they hold either lock, and a boosted
// build then saw no such wait. What the boost leaves (core 1's time limit, the system's own threads there)
// showed only as an unexplained [slow] audio part.
//
// Counted at the event: every audio lock in ctr_audio_system.c is CtrAudioBoost_lock under the boost, and the link
// sends it here (--wrap, platform/3ds/sfxlate_boost.cmake). The game thread tries the lock first and times only a take
// that had to wait, so an uncontended take costs a try; the counts are a few stores in late statics, written only on
// the game thread. Other threads go on to the boost unchanged.
//
// Published on the game thread where audioid's [audit] lines print (its CtrAudit_publishNext hook, ctr_audioid.inc):
// at each [perf] window, before each bench scene's line and at the session's end. One line per lock and bench scene
// whose waits are not shown yet, with the count shown up to it since boot, its own count and the longest wait's frame
// (the [slow] records' numbering, -1 before the runner exists), and audioid's scene tag:
//   [audit] <window|exit> MAIN_LOCK_WAIT <class> lock=<loadLock|msgLock|other> n= +<count> max_us= total_us= max_frame=
//   <frame>[ scene=<id>| scene_lost=<first>,<last>]
// The class is UNEXPECTED when one wait reached 2 ms, EXPECTED below that (a worker's microsecond section). The first
// few waits of 2 ms or more each get a line with their frame (and the same tag), so a slow frame's audio part can be
// matched to its wait:
//   [audit] MAIN_LOCK_WAIT long lock=<lock> frame=<frame> wait_us=<us>[ scene=...]
// Registered in tools/analysis/fallback_table.json (MAIN_LOCK_WAIT). logInfo only, through audioid's accepted-line
// check: a count is marked shown only when the log took its line, so a line left out in timed play (never waited for)
// is shown later, and the session's end shows every count left. A count left out keeps the scene it was counted in,
// with audioid's slots and merge rule (audioidNote): a room's waits never move to the room after it, whichever line
// the log took.
//
// CTRPORT_AUDIOLOCK_NOBOOST (A/B measurement only; CMake refuses it in a release recipe): the workers take the audio
// locks without the boost, so one build pair measures what the boost does to these waits.
#if defined(ENABLE_WAD16) && defined(CTRPORT_AUDIOBOOST)

#define AUDIOLOCK_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_audiolock")))
#define AUDIOLOCK_CONST __attribute__((section(".rodata_audiolock_in_text")))
// NOBITS, as audioid's: a section named .bss_<x> is PROGBITS unless told, and one PROGBITS input makes .late.bss
// file-backed.
#define AUDIOLOCK_BSS __attribute__((section(".bss_audiolock,\"aw\",%nobits @")))
#define AUDIOLOCK_LONG_US 2000u
#define AUDIOLOCK_LONG_KEPT 4

enum { AUDIOLOCK_LOAD, AUDIOLOCK_MSG, AUDIOLOCK_OTHER, AUDIOLOCK_KINDS };

// One bench scene's waits not shown yet (audioid's AudioidSlot, with a wait's own figures).
typedef struct {
    uint32_t count; // blocked takes
    uint32_t maxUs, totalUs; // the longest wait and the sum (saturating)
    int32_t maxFrame; // the longest wait's frame
    uint32_t longCount; // waits of AUDIOLOCK_LONG_US or more (saturating); the first AUDIOLOCK_LONG_KEPT are kept
    struct { int32_t frame; uint32_t us; } longs[AUDIOLOCK_LONG_KEPT];
    char scene[AUDIOID_SCENE_ID], lost[AUDIOID_SCENE_ID];
} AudiolockSlot;

typedef struct {
    uint32_t count, reported; // blocked takes since boot (saturating), and how many of those a line has shown
    AudiolockSlot slot[2]; // [1] the newest scene's waits not shown yet; [0] an earlier scene's, printed first
} AudiolockKind;

static AudiolockKind audiolockKinds[AUDIOLOCK_KINDS] AUDIOLOCK_BSS;

static const char audiolockFormat[] AUDIOLOCK_CONST =
    "[audit] %s MAIN_LOCK_WAIT %s lock=%s n=%lu +%lu max_us=%lu total_us=%lu max_frame=%ld%s%s%s%s%s\n";
static const char audiolockLongFormat[] AUDIOLOCK_CONST =
    "[audit] %sMAIN_LOCK_WAIT long lock=%s frame=%ld wait_us=%lu%s%s%s%s%s\n";
static const char audiolockMoreFormat[] AUDIOLOCK_CONST = "[audit] %sMAIN_LOCK_WAIT long lock=%s %lu more not kept%s%s%s%s%s\n";
static const char audiolockExitPrefix[] AUDIOLOCK_CONST = "exit ";
static const char audiolockExpected[] AUDIOLOCK_CONST = "EXPECTED";
static const char audiolockUnexpected[] AUDIOLOCK_CONST = "UNEXPECTED";
static const char audiolockNames[AUDIOLOCK_KINDS][9] AUDIOLOCK_CONST = {"loadLock", "msgLock", "other"};

// libctru's own lock, under this file's -D LightLock_Lock=CtrAudioBoost_lock.
void audiolockRawLock(LightLock* lock) __asm__("LightLock_Lock");
void __real_CtrAudioBoost_lock(LightLock* lock);
void __wrap_CtrAudioBoost_lock(LightLock* lock);
void CtrAudit_publishNext(const char* summary);

static inline __attribute__((always_inline)) uint32_t audiolockAdd(uint32_t a, uint32_t b) {
    return UINT32_MAX - a < b ? UINT32_MAX : a + b;
}

// A later scene's first wait moves the newest slot, if it still waits, to the older place; if that one waits too
// (no line of the last two scenes got into the log), the two merge and their line names both scenes: audioidNote's
// rule. A merge keeps the longer wait (the older one of equal ones), the sum and the kept long waits in order.
AUDIOLOCK_CODE static void audiolockNote(LightLock* lock, uint64_t ticks) {
    const CtrAudioSystem* ca = gShutdownTarget;
    AudiolockKind* k = &audiolockKinds[ca != NULL && lock == &ca->loadLock ? AUDIOLOCK_LOAD
                                       : ca != NULL && lock == &ca->msgLock ? AUDIOLOCK_MSG : AUDIOLOCK_OTHER];
    if (k->count == UINT32_MAX) return;
    uint64_t us64 = ticks * 1000u / (SYSCLOCK_ARM11 / 1000u);
    uint32_t us = us64 > UINT32_MAX ? UINT32_MAX : (uint32_t) us64;
    Runner* runner = CtrHeldslow_liveRunner();
    int32_t frame = runner != NULL ? runner->frameCount : -1;
    AudiolockSlot* now = &k->slot[1];
    if (now->count != 0 && !audioidSameId(now->scene, audioidScene)) {
        AudiolockSlot* old = &k->slot[0];
        if (old->count == 0) {
            *old = *now; // the newest slot never merges, so its lost is empty: the moved slot has none either
        } else {
            old->count += now->count;
            if (now->maxUs > old->maxUs) {
                old->maxUs = now->maxUs;
                old->maxFrame = now->maxFrame;
            }
            old->totalUs = audiolockAdd(old->totalUs, now->totalUs);
            uint32_t j = 0;
            for (; j < now->longCount && old->longCount < AUDIOLOCK_LONG_KEPT; j++) { // so j < KEPT too
                old->longs[old->longCount++] = now->longs[j];
            }
            old->longCount = audiolockAdd(old->longCount, now->longCount - j);
            audioidCopyId(old->lost, now->scene);
        }
        now->count = 0;
    }
    if (now->count == 0) { // the first wait of this slot
        now->maxUs = us;
        now->maxFrame = frame;
        now->totalUs = 0;
        now->longCount = 0;
        audioidCopyId(now->scene, audioidScene);
    } else if (us > now->maxUs) {
        now->maxUs = us;
        now->maxFrame = frame;
    }
    now->count++;
    k->count++;
    now->totalUs = audiolockAdd(now->totalUs, us);
    if (us >= AUDIOLOCK_LONG_US) {
        if (now->longCount < AUDIOLOCK_LONG_KEPT) {
            now->longs[now->longCount].frame = frame;
            now->longs[now->longCount].us = us;
        }
        now->longCount = audiolockAdd(now->longCount, 1);
    }
}

AUDIOLOCK_CODE void __wrap_CtrAudioBoost_lock(LightLock* lock) {
    if (threadGetCurrent() != NULL) { // a worker: the boost, or (lab A/B) the plain lock
#ifdef CTRPORT_AUDIOLOCK_NOBOOST
        audiolockRawLock(lock);
#else
        __real_CtrAudioBoost_lock(lock);
#endif
        return;
    }
#ifdef CTRPORT_AUDIOLOCK_BOOSTREPORT
    // The boost reports a worker's failed raise ("audio boost inactive", lab builds) from the game thread's next take,
    // which a successful try would skip: while one is pending, that take is the boost's own, untimed (at most once a
    // session, and only after a raise failed).
    const CtrAudioSystem* ca = gShutdownTarget;
    if (ca != NULL && ((uintptr_t) __atomic_load_n(&ca->audioBoostState, __ATOMIC_RELAXED) & 3) == 1) {
        __real_CtrAudioBoost_lock(lock);
        return;
    }
#endif
    if (LightLock_TryLock(lock) == 0) return;
    uint64_t start = svcGetSystemTick();
    __real_CtrAudioBoost_lock(lock);
    audiolockNote(lock, svcGetSystemTick() - start);
}

// audioid's hook (ctr_audioid.inc audioidPublish): after its own lines, at each [perf] window, before each bench
// scene's line (with the scene before still current) and at the session's end; summary is "window" or "exit", and
// audioidLine.mode is set for the publish. One line per slot with waits, the earlier scene's first, tagged as
// audioid's lines are (none before the first bench scene began, @outside for waits from before it). A slot is marked
// shown only when the log took its count line (audioidLineBegin/End; in play a line the ring has no room for is left
// out, never waited for): otherwise it stays, and the kind's later slot waits behind it. At the session's end nothing
// waits either: a count line left out stays pending, and the report's end line counts it (CtrAudit_reportEnd). The
// long-wait lines follow a taken count line: in play as ordinary lines (one the ring drops is counted in the log's
// dropped-lines notice), at the session's end as the report's details (below).
AUDIOLOCK_CODE void CtrAudit_publishNext(const char* summary) {
    bool tagged = audioidScene[0] != '\0';
    bool final = audioidLine.mode == AUDIOID_END;
    const char* tail = final ? audioidExitTail : audioidNone;
    const char* prefix = final ? audiolockExitPrefix : audioidNone;
    for (int i = 0; i < AUDIOLOCK_KINDS; i++) {
        AudiolockKind* k = &audiolockKinds[i];
        for (int s = 0; s < 2; s++) {
            AudiolockSlot* slot = &k->slot[s];
            if (slot->count == 0) continue;
            bool lost = slot->lost[0] != '\0'; // only after a scene began
            const char* tag = !tagged ? audioidNone : lost ? audioidTagLost : audioidTagScene;
            const char* scene = !tagged ? audioidNone : slot->scene[0] != '\0' ? slot->scene : audioidOutside;
            const char* comma = lost ? audioidComma : audioidNone;
            audioidLineBegin();
            logInfo(audiolockFormat, summary,
                    slot->maxUs >= AUDIOLOCK_LONG_US ? audiolockUnexpected : audiolockExpected, audiolockNames[i],
                    (unsigned long) (k->reported + slot->count), (unsigned long) slot->count,
                    (unsigned long) slot->maxUs, (unsigned long) slot->totalUs, (long) slot->maxFrame, tag, scene,
                    comma, slot->lost, tail);
            if (!audioidLineEnd()) break;
            // Every exit detail is counted by the footer; in play the details still use the ordinary logger.
            if (final) audioidLineBegin();
            uint32_t kept = slot->longCount < AUDIOLOCK_LONG_KEPT ? slot->longCount : AUDIOLOCK_LONG_KEPT;
            for (uint32_t j = 0; j < kept; j++) {
                logInfo(audiolockLongFormat, prefix, audiolockNames[i], (long) slot->longs[j].frame,
                        (unsigned long) slot->longs[j].us, tag, scene, comma, slot->lost, tail);
            }
            if (slot->longCount > kept) {
                logInfo(audiolockMoreFormat, prefix, audiolockNames[i], (unsigned long) (slot->longCount - kept), tag,
                        scene, comma, slot->lost, tail);
            }
            if (final) audioidLineEnd();
            k->reported += slot->count;
            slot->count = 0;
        }
    }
}

#undef AUDIOLOCK_BSS
#undef AUDIOLOCK_CONST
#undef AUDIOLOCK_CODE

#endif
