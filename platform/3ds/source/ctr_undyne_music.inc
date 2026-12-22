// undmusic (UNDERTALE Old with Tremor): the two songs of Undyne's transformation, opened ahead into the phase-song spare.
//
// In the Monster Kid fight before Undyne the Undying, the fight's controller plays the slow first song when its cutscene
// counter reaches 39 and the second at the start of the next battle (counter 49, or 204 on the route back after a Game
// Over: the room restarts with the next group and the battle controller's Create plays the song on that load frame).
// From play to stream start the Old 2DS took 267.1 ms (first) and 270.3 ms (second) opening each at its play, 5.2 and
// 5.8 ms opened ahead (the source prototype's logged lab pair, Original, same route; not a frame-time result).
//
// The game thread publishes a visit word each frame (CtrAudioSystem_undyneFrame), never a path or a decoder: a
// generation that changes with the fight's controller instance, the cue (1 first song, 2 second song) and a parked bit
// (4) from the room restart to the second song's play. The opener alone owns the spare. At a quiet second, with no live
// open queued, the first spare idle and the phase spare free, it resolves the cue's sound to the play's own path and
// opens it into the spare (undyneWait); the play's path then takes it like any phase-song spare (flowendSongTake). A
// spare stays this feature's (undyneOwned) only while the visit still wants that cue: a cancelled or replaced visit's
// spare goes at the next wait (undyneClean, from musguess's link, before the encounter plan's link can find it busy),
// and a first spare holding the same path keeps priority at the play. Every drop and take of the spare (flowendSongDrop,
// loadclassDrop, flowendSongTake, and the Sans links bound to them) clears the ownership. A cue is opened at most once.
// The encounter plan's link (CtrMusicAhead_battle) runs earlier in every wait that reaches undyneWait and forgets its
// own taken spare (held) while the spare is free, so it never mistakes this feature's spare for its own.
// The open itself leaves the spare's state at 0 until it ends (loadclassOpen sets 2 or 0), so the fight entry's wait
// (CtrFightload_audioPending) never counts it as the encounter plan's open. A crowded card's shed inside the open
// (flowendSongDrop) only clears the ownership; the retry's result decides it again.
//
// The IDs are the Steam and GOG 1.08 data's: room 306, the controller object 285 (its counter is self variable 50),
// global variable 241 (the battle group: 91 for the Monster Kid fight, 92 for the next) and SOND 393 / 392. Other data
// never arms it (CtrAudioSystem_undyneData).
#define UNDYNE_CODE __attribute__((noinline, optimize("Os"), section(".text.late.undmusic")))
enum {
    UNDYNE_ROOM = 306, UNDYNE_ACTOR = 285, UNDYNE_COUNTER = 50, UNDYNE_GROUP = 241, UNDYNE_FIGHT = 91, UNDYNE_NEXT = 92,
    UNDYNE_FIRST_SOUND = 393, UNDYNE_SECOND_SOUND = 392,
    UNDYNE_FIRST = 1, UNDYNE_SECOND = 2, UNDYNE_PARKED = 4, UNDYNE_GENERATION = 8, UNDYNE_GRACE = 30
};

typedef struct UndyneVisit {
    uint32_t generation, actor, word;
    uint8_t grace;
} UndyneVisit;

static UndyneVisit undyneVisit; // game thread
static const Runner* undyneRunner; // game thread
static int undyneFrameCount; // game thread
static bool undyneKnown; // set at the data check, before the audio threads start
static uint32_t undyneWanted; // game thread publishes the visit word, the opener acquires it

// A counter value the controller sets (whole numbers only; GameMaker keeps them as reals).
static inline int undyneWhole(double value) {
    if (!(value >= 0 && value <= 204)) return -1;
    int n = (int) value;
    return (double) n == value ? n : -1;
}

// One frame of the visit: the word this frame wants (0: none).
static inline uint32_t undyneStep(UndyneVisit* v, int room, int pending, int group, uint32_t actor, int counter) {
    uint32_t cue = 0;
    if (room == UNDYNE_ROOM) {
        if (pending == UNDYNE_ROOM && group == UNDYNE_NEXT && actor != 0 && actor == v->actor &&
            (v->word & 3) == UNDYNE_SECOND && (counter == 49 || counter == 204)) {
            // The restart's load frame doesn't spend the grace; the second song plays on it.
            v->grace = UNDYNE_GRACE;
            return v->word |= UNDYNE_PARKED;
        }
        if (pending == -1 && group == UNDYNE_NEXT && v->grace != 0 && --v->grace != 0) return v->word;
        if (pending == -1 && group == UNDYNE_FIGHT && actor != 0) {
            if (27 <= counter && counter <= 39) cue = UNDYNE_FIRST;
            else if ((40 <= counter && counter <= 49) || (202 <= counter && counter <= 204)) cue = UNDYNE_SECOND;
        }
    }
    if (cue == 0) {
        v->actor = 0;
        v->grace = 0;
        return v->word = 0;
    }
    if (v->grace != 0 || v->actor != actor || ((v->word & 3) == UNDYNE_SECOND && cue == UNDYNE_FIRST)) {
        v->generation += UNDYNE_GENERATION;
        if (v->generation == 0) v->generation = UNDYNE_GENERATION;
    }
    v->actor = actor;
    v->grace = 0;
    return v->word = v->generation | cue;
}

// Whether the opener keeps the spare it opened for owned (always ready: owned outlives an open only on success) while
// the visit wants latest: the same generation and cue, parked or not, or the first song through the second song's cue
// (its play is still to come) until the restart parks the visit.
static inline bool undyneKeeps(uint32_t owned, uint32_t latest) {
    if ((owned & ~7u) != (latest & ~7u)) return false;
    return (owned & 3) == (latest & 3) ||
           ((owned & 3) == UNDYNE_FIRST && (latest & 3) == UNDYNE_SECOND && (latest & UNDYNE_PARKED) == 0);
}

// Flattened: the slot lookup stays in this section instead of an out-of-line copy in the object's shared text.
UNDYNE_CODE __attribute__((flatten)) static int undyneRead(Instance* inst, int var) {
    if (inst == NULL) return -1;
    const RValue* value = IntRValueHashMap_findSlot(&inst->selfVars, var);
    if (value == NULL) return -1;
    if (value->type == RVALUE_INT32) return value->int32;
    return value->type == RVALUE_REAL ? undyneWhole(value->real) : -1;
}

// Data check (main.c's checkDataVersion, at each game load): only the known Steam and GOG data carry these IDs.
UNDYNE_CODE void CtrAudioSystem_undyneData(bool known, const char* digest) {
#define DATA_VERSION(game, part, size, digest) const char* steam = digest;
#define DATA_VERSIONS_UT_STEAM_ONLY
#include "../data_versions.inc"
#undef DATA_VERSIONS_UT_STEAM_ONLY
#undef DATA_VERSION
#define DATA_VERSION(game, part, size, digest) const char* gog = digest;
#define DATA_VERSIONS_GOG_ONLY
#include "../data_versions.inc"
#undef DATA_VERSIONS_GOG_ONLY
#undef DATA_VERSION
    undyneKnown = known && (strcmp(digest, steam) == 0 || strcmp(digest, gog) == 0);
}

// Game thread, once a frame after the audio update (main.c): publish the visit's word when it changes.
UNDYNE_CODE void CtrAudioSystem_undyneFrame(Runner* runner) {
    if (!undyneKnown || (runner->currentRoomIndex != UNDYNE_ROOM && undyneVisit.word == 0)) return;
    CtrAudioSystem* ca = gShutdownTarget;
    if (ca == NULL || ca->opener == NULL) return;
    uint32_t old = undyneVisit.word;
    if (undyneRunner != runner || runner->frameCount < undyneFrameCount) {
        undyneVisit.actor = 0;
        undyneVisit.word = 0;
        undyneVisit.grace = 0;
        undyneRunner = runner;
    }
    undyneFrameCount = runner->frameCount;
    int group = -1, counter = -1;
    uint32_t actor = 0;
    if (runner->currentRoomIndex == UNDYNE_ROOM) {
        if (runner->vmContext != NULL) group = undyneRead(runner->vmContext->globalScopeInstance, UNDYNE_GROUP);
        if ((group == UNDYNE_FIGHT || runner->pendingRoom == UNDYNE_ROOM) && runner->instancesByExactObject != NULL) {
            Instance** controllers = runner->instancesByExactObject[UNDYNE_ACTOR];
            for (ptrdiff_t i = 0; i < arrlen(controllers); i++) {
                Instance* inst = controllers[i];
                if (!inst->active || inst->destroyed) continue;
                if (actor != 0) { // two controllers: no visit
                    actor = 0;
                    break;
                }
                actor = inst->instanceId;
                counter = undyneRead(inst, UNDYNE_COUNTER);
            }
        }
    }
    uint32_t word = undyneStep(&undyneVisit, runner->currentRoomIndex, runner->pendingRoom, group, actor, counter);
    if (word != old) {
        __atomic_store_n(&undyneWanted, word, __ATOMIC_RELEASE);
        LightEvent_Signal(&ca->openEvent);
    }
}

// Opener thread: the spare goes unless the visit still wants it, or a first spare holding the path playing now takes
// the play (playing: a live open's path, else NULL). Never starts I/O.
UNDYNE_CODE static void undyneClean(const char* playing) {
    if (undyneOwned == 0) return;
    uint32_t latest = __atomic_load_n(&undyneWanted, __ATOMIC_ACQUIRE);
    if (!undyneKeeps(undyneOwned, latest) ||
        (playing != NULL && flowendAheadState == 2 && strcmp(flowendAheadPath, playing) == 0 && strcmp(flowendSongPath, playing) == 0))
        flowendSongDrop();
}

// Opener thread, at a wait (the note's wrap, before the stock spares' quiet-second work): open the visit's cue into the
// free phase-song spare (true: this quiet second is used, opened or not).
UNDYNE_CODE static bool undyneWait(CtrAudioSystem* ca, u64 t0) {
    if (flowendAheadOwner != ca || ca->openerQuit || FLOWEND_AHEAD_IDLE_MS > TICKS_TO_MS(t0 - flowendLastOpen)) return false;
    uint32_t want = __atomic_load_n(&undyneWanted, __ATOMIC_ACQUIRE);
    if (want == 0 || (want & UNDYNE_PARKED) != 0 || want == undyneTried || flowendAheadState == 1 || flowendGuessDue ||
        flowendSongState != 0 || __atomic_load_n(&flowhitchRoomIs, __ATOMIC_RELAXED))
        return false;
    for (int i = 0; STREAM_CONTEXTS > i; i++) {
        if (ca->streams[i].state == CTX_OPEN_REQUESTED) return false;
    }
    const DataWin* dw = ca->base.audioGroups[0];
    uint32_t id = (want & 3) == UNDYNE_FIRST ? UNDYNE_FIRST_SOUND : UNDYNE_SECOND_SOUND;
    char* path = id < dw->sond.count ? resolveExternalPath(ca, &dw->sond.sounds[id]) : NULL;
    // Resolving reads the card: don't start a decoder open after shutdown, a queued play, or a change of visit.
    bool queued = false;
    for (int i = 0; STREAM_CONTEXTS > i; i++) queued |= ca->streams[i].state == CTX_OPEN_REQUESTED;
    if (ca->openerQuit || queued || __atomic_load_n(&undyneWanted, __ATOMIC_ACQUIRE) != want) {
        free(path);
        return false;
    }
    undyneTried = want;
    // Already playing, or in the first spare: its play needs no second copy.
    if (path == NULL || strlen(path) >= LOADCLASS_ASKED || strcmp(flowendLastPath, path) == 0 ||
        (flowendAheadState == 2 && strcmp(flowendAheadPath, path) == 0)) {
        free(path);
        return false;
    }
    memcpy(flowendSongPath, path, strlen(path) + 1);
    memset(flowendSongPath + LOADCLASS_ASKED, 0, FLOWEND_AHEAD_PATH - LOADCLASS_ASKED); // no loadclass words
    free(path);
    undyneOwned = want;
    loadclassOpen(ca);
    undyneOwned = flowendSongState == 2 ? want : 0;
    undyneClean(NULL); // the visit may have moved on during the open
    return true;
}
#undef UNDYNE_CODE
