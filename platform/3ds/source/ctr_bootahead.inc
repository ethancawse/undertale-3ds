// bootahead (included at ctr_audio_system.c's end, UNDERTALE only): the
// game thread names the song the menu will ask for (z_bootahead.c), and the opener opens it into the flowend spare
// (ctr_audio_system.c, "flowend") before the menu asks.
//
// The game thread only hands the name over: CtrAudioSystem_aheadHint copies it to the heap, swaps the copy into
// bootaheadAsk (an older copy it gets back, one the opener hasn't taken, is freed) and wakes the opener. It writes none
// of the spare's statics: they are the opener's. (If the game thread wrote them itself, after an
// idle check that reserved nothing, so the opener could build a guess at the same time, and the open of the hinted
// name then went over the guess's open decoder, leaking its handle. tools/analysis/test_bootahead_race.py keeps that
// interleaving.) The opener takes the name at its next wait (CtrAudioSystem_chainNoteBootahead, the first link of
// flowend's note chain, so in the same note as flowend's own code): a spare holding another name is closed, unless it
// already holds this one; the name is wanted with no guess due, and the note's quiet second is taken as passed, with
// the signature the note computes, so flowend's code opens it in that same wait if nothing changed in between. The play
// that asks for that path takes the spare as it always does; a wrong name wastes one open and goes as any unused spare
// goes.
//
// This is ctr_audio_system.c's code, because the spare's statics are that file's. It reaches them only through their
// addresses, loaded from words inside the function (flowhitchOwner's pattern), and is noipa: a new C reference to them,
// even from the file's end, changed how the compiler laid out functions far above (the prototype's
// CtrAudioSystem_chainNoteFlowhitch grew 12 B, moving every late function after it). Boot-only code: it and its
// constants sit in UNDERTALE's retired AAC slot (.aacout.text.bootahead, aacout.cmake), and bootaheadAsk (4 B) is
// late bss (.bss.bootahead_late).
//
// The menu's music, kept ahead (CtrAudioSystem_menuMusic). After a menu song opens (sounds 220-226,
// 220 + the save's level, as z_bootahead.c reads them), flowend's number guess wanted the next level's song, which a
// session never plays: coming back from Settings reopened the menu song cold (72-77 ms on Azahar Old). Instead, the
// first spare takes the menu song's own file again (kept 120 s as any unused spare: Settings and back take less), and
// flowend's second spare, idle in the menu, takes the Settings jingle (sound 423), which opened cold at the Settings
// press (60-67 ms). Both open at quiet seconds, the jingle first. The opener does it all, in this link, at its waits.
// When something other than a menu song opens while the jingle is still held (Continue, Reset), the jingle's spare
// closes, so no extra decoder outlives the menu. Settings' own song still opens when it plays: which one the game
// picks is its own rule.
#if defined(ENABLE_WAD16)
bool CtrAudioSystem_aheadHint(const char* path);
bool CtrAudioSystem_aheadRoomHint(const char* path);
void CtrAudioSystem_aheadRoomEnd(void);
bool CtrAudioSystem_aheadRoomSongs(uint32_t room, const char* list, size_t bytes, bool now);
#if defined(CTRPORT_HAVE_TREMOR)
#define BOOTAHEAD_ADDR(type, name) ({ type* at_; __asm__ volatile("ldr %0, 1f\n\tb 2f\n1:\t.word " #name "\n2:" : "=r"(at_) : : "memory"); at_; })
static char* bootaheadAsk __attribute__((section(".bss.bootahead_late"))); // the game thread's name, not yet taken

// Game thread: the name goes to the opener (false: no opener to take it, or too long a path for the spare).
__attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bootahead"))) bool CtrAudioSystem_aheadHint(const char* path) {
    CtrAudioSystem* ca = *BOOTAHEAD_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca == NULL || ca->opener == NULL || ca->openerQuit || strnlen(path, FLOWEND_AHEAD_PATH) >= FLOWEND_AHEAD_PATH) return false;
    char* ask = strdup(path);
    if (ask == NULL) return false;
    free(__atomic_exchange_n(&bootaheadAsk, ask, __ATOMIC_ACQ_REL));
    LightEvent_Signal(&ca->openEvent);
    return true;
}
// A room hint has a shorter lifetime than the boot/menu guesses. The game thread publishes only a request and
// invalidates its generation on exit. The opener owns the adopted request and the decoder, including cancellation.
//
// songahead: a request holds a list of songs, in the order the room first plays them
// (z_utsfx.c, from the sound plan's song scene), opened one at a time into the spare. A song's play takes its open
// spare as before; the list then moves on, and the next song opens at the opener's next quiet second, so no open
// ahead shares the card with a play's own open or the room's load. musintro's single song opens at once (now): its
// room's load is long and its song plays in the room's first frame. A song the room plays in another order skips
// the list past it. The game thread leaves out a song already playing (one carried over from the last room plays on).
// An Ogg the game opens at its play SONGAHEAD_LATE_MS or more after
// the room change that the room's list doesn't name (or a room with no list) is logged once per room visit, so a
// room missing from the song lists shows. The game's play calls are not touched: only where the open happens.
#define SONGAHEAD_LATE_MS 2000.0
#define SONGAHEAD_SEEN 8
typedef struct {
    uint32_t generation;
    enum { SPARE_PENDING, SPARE_ADOPTED, SPARE_LOST } spare;
    bool now;       // open at once, without waiting for a quiet second (musintro)
    bool told;      // the unlisted-song line was logged for this visit
    bool candidate; // first unlisted play; only a real file open reports it
    uint8_t seen;   // opens of this visit remembered in hashes
    uint32_t room;
    u64 since;      // the hint's tick (the room change)
    char* at;       // the song wanted next (an empty string: none left)
    uint32_t hashes[SONGAHEAD_SEEN]; // files opened in this visit
    char path[];    // the list: NUL-terminated paths, then an empty one
} RoomAheadRequest;
static RoomAheadRequest* roomAheadAsk; // atomic mailbox, game thread -> opener
static RoomAheadRequest* roomAhead;    // opener only until shutdown joins it
static uint32_t roomAheadGeneration;
static const char songaheadUnlisted[] = "Song ahead: room %lu: '%s' opened at its play %.1f s in; the room's list %s (EXPECTED cold open)\n";
static const char songaheadNone[] = "has none";
static const char songaheadOther[] = "doesn't name it";

// Game thread: list holds bytes of NUL-terminated paths (0 bytes: the room has no list). The opener checks
// each path against the size of the spare before adopting it.
bool CtrAudioSystem_aheadRoomSongs(uint32_t room, const char* list, size_t bytes, bool now) {
    CtrAudioSystem* ca = *BOOTAHEAD_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca == NULL || ca->opener == NULL || ca->openerQuit) return false;
    RoomAheadRequest* ask = malloc(sizeof(*ask) + bytes + 1);
    if (ask == NULL) return false;
    memset(ask, 0, sizeof(*ask));
    ask->generation = __atomic_load_n(&roomAheadGeneration, __ATOMIC_ACQUIRE);
    ask->now = now;
    ask->room = room;
    ask->since = svcGetSystemTick();
    memcpy(ask->path, list, bytes);
    ask->path[bytes] = '\0';
    ask->at = ask->path;
    free(__atomic_exchange_n(&roomAheadAsk, ask, __ATOMIC_ACQ_REL));
    LightEvent_Signal(&ca->openEvent);
    return true;
}

bool CtrAudioSystem_aheadRoomHint(const char* path) {
    size_t len = strnlen(path, FLOWEND_AHEAD_PATH);
    return FLOWEND_AHEAD_PATH > len && CtrAudioSystem_aheadRoomSongs(UINT32_MAX, path, len + 1, true);
}

void CtrAudioSystem_aheadRoomEnd(void) {
    __atomic_add_fetch(&roomAheadGeneration, 1, __ATOMIC_ACQ_REL);
    free(__atomic_exchange_n(&roomAheadAsk, NULL, __ATOMIC_ACQ_REL));
    CtrAudioSystem* ca = *BOOTAHEAD_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca != NULL && ca->opener != NULL) LightEvent_Signal(&ca->openEvent);
}

static bool roomAheadOwnsSpare(CtrAudioSystem* ca) {
    return roomAhead->spare == SPARE_ADOPTED && *BOOTAHEAD_ADDR(CtrAudioSystem*, flowendAheadOwner) == ca &&
           *BOOTAHEAD_ADDR(uint8_t, flowendAheadState) != 0 &&
           strcmp(BOOTAHEAD_ADDR(char, flowendAheadPath), roomAhead->at) == 0;
}

static void roomAheadForget(CtrAudioSystem* ca, bool drop) {
    if (roomAhead == NULL) return;
    if (drop && roomAheadOwnsSpare(ca)) flowendDropAhead();
    free(roomAhead);
    roomAhead = NULL;
}

// Keep the rest of the request, but do not repeat a failed speculation. The real play or a skip advances it.
static bool roomAheadFailed(CtrAudioSystem* ca, const char* stage) {
    if (roomAhead == NULL || !roomAheadOwnsSpare(ca)) return false;
    MSGLOCK_POST(ca, "Song ahead: UNEXPECTED %s failed for '%s'; will open at play\n", stage, roomAhead->at);
    flowendDropAhead(); // wanted on an open failure; already open on a failed first read
    if (roomAhead->now) roomAheadForget(ca, false);
    else roomAhead->spare = SPARE_LOST;
    return true;
}

// The list moves past entry: its spare is the play's to take when open (keep), else no longer wanted.
static void roomAheadPast(CtrAudioSystem* ca, char* entry, bool keep) {
    if (!keep && roomAheadOwnsSpare(ca)) flowendDropAhead();
    roomAhead->at = entry + strlen(entry) + 1;
    roomAhead->spare = SPARE_PENDING;
}

// A real open of playing: the list's next song, a later one (the room played them in another order), or a song the
// list doesn't name, logged once when it comes late in the visit and wasn't opened before in it.
static void roomAheadPlayed(CtrAudioSystem* ca, const char* playing) {
    RoomAheadRequest* r = roomAhead;
    r->candidate = false;
    for (char* e = r->at; *e != '\0'; e += strlen(e) + 1) {
        if (strcmp(e, playing) != 0) continue;
        // The wanted song: its open spare is the play's. A later one: the wanted song's spare goes with the skip.
        roomAheadPast(ca, e, e == r->at && *BOOTAHEAD_ADDR(uint8_t, flowendAheadState) == 2);
        // A request with no room to report on (musintro's) has nothing left to do once its songs played.
        if (r->room == UINT32_MAX && r->at[0] == '\0') roomAheadForget(ca, false);
        return;
    }
    if (r->told || r->room == UINT32_MAX) return;
    const char* dot = strrchr(playing, '.');
    if (dot == NULL || strcmp(dot, ".ogg") != 0) return;
    uint32_t h = 2166136261u; // FNV-1a
    for (const char* c = playing; *c != '\0'; c++) h = (h ^ (uint8_t) *c) * 16777619u;
    for (int i = 0; r->seen > i; i++)
        if (r->hashes[i] == h) return;
    if (SONGAHEAD_SEEN > r->seen) r->hashes[r->seen++] = h;
    for (const char* e = r->path; *e != '\0'; e += strlen(e) + 1)
        if (strcmp(e, playing) == 0) return; // listed, already past: a replay
    r->candidate = true;
}

// Called on the opener only, after all spares and the kept-file cache declined this play.
void CtrAudioSystem_roomAheadCold(const char* playing);
void CtrAudioSystem_roomAheadCold(const char* playing) {
    RoomAheadRequest* r = roomAhead;
    if (r == NULL || !r->candidate) return;
    double ms = TICKS_TO_MS(svcGetSystemTick() - r->since);
    if (SONGAHEAD_LATE_MS > ms) return;
    r->told = true;
    CtrAudioSystem* ca = *BOOTAHEAD_ADDR(CtrAudioSystem*, gShutdownTarget);
    MSGLOCK_POST(ca, songaheadUnlisted, (unsigned long) r->room, playing, ms / 1000.0, r->path[0] != '\0' ? songaheadOther : songaheadNone);
}

// Called in the opener at waits and before a real stream's open. A real open wins even if the hint was not taken
// from the mailbox yet, or was waiting for the quiet period: do not open the same file again after the play.
void CtrAudioSystem_roomAheadPoll(CtrAudioSystem* ca, const char* playing) {
    RoomAheadRequest* ask = NULL;
    if (__atomic_load_n(&roomAheadAsk, __ATOMIC_ACQUIRE) != NULL)
        ask = __atomic_exchange_n(&roomAheadAsk, NULL, __ATOMIC_ACQ_REL);
    if (ask != NULL) {
        roomAheadForget(ca, true);
        roomAhead = ask;
    }
    if (roomAhead == NULL) return;
    CtrAudioSystem** owner = BOOTAHEAD_ADDR(CtrAudioSystem*, flowendAheadOwner);
    uint8_t* wanted = BOOTAHEAD_ADDR(uint8_t, flowendAheadState);
    char* held = BOOTAHEAD_ADDR(char, flowendAheadPath);
    if (roomAhead->generation != __atomic_load_n(&roomAheadGeneration, __ATOMIC_ACQUIRE) || ca->openerQuit ||
        (*owner != NULL && *owner != ca)) {
        roomAheadForget(ca, true);
        return;
    }
    if (roomAhead->spare == SPARE_ADOPTED && !roomAheadOwnsSpare(ca)) {
        MSGLOCK_POST(ca, "Song ahead: EXPECTED spare shed or replaced for '%s'\n", roomAhead->at);
        if (roomAhead->now) { roomAheadForget(ca, false); return; }
        roomAhead->spare = SPARE_LOST;
    }
    if (playing != NULL) {
        roomAheadPlayed(ca, playing);
        return;
    }
    if (roomAhead->spare != SPARE_PENDING || roomAhead->at[0] == '\0') return;
    size_t len = strnlen(roomAhead->at, FLOWEND_AHEAD_PATH);
    if (len == FLOWEND_AHEAD_PATH) {
        MSGLOCK_POST(ca, "Song ahead: UNEXPECTED room %lu: path too long for spare\n", (unsigned long) roomAhead->room);
        roomAheadPast(ca, roomAhead->at, true);
        return;
    }
    *owner = ca;
    if (!(*wanted == 2 && strcmp(held, roomAhead->at) == 0)) {
        flowendDropAhead();
        memcpy(held, roomAhead->at, len + 1);
        *wanted = 1;
    }
    roomAhead->spare = SPARE_ADOPTED;
    *BOOTAHEAD_ADDR(uint8_t, flowendGuessDue) = 0;
    if (!roomAhead->now) {
        // Silence before the room change does not count. A later stream or tile load still restarts the wait.
        u64* last = BOOTAHEAD_ADDR(u64, flowendLastOpen);
        if (*last < roomAhead->since) *last = roomAhead->since;
        return;
    }
    uint32_t sig = CtrTextures_flowendLoads();
    for (int i = 0; STREAM_CONTEXTS > i; i++) sig = sig * 33u + (uint32_t) ca->streams[i].state + (uint32_t) (uintptr_t) ca->streams[i].path;
    *BOOTAHEAD_ADDR(uint32_t, flowendCtxSig) = sig;
    *BOOTAHEAD_ADDR(u64, flowendLastOpen) = svcGetSystemTick() - (u64) ((FLOWEND_AHEAD_IDLE_MS + 1.0) * CPU_TICKS_PER_MSEC);
}

// The game thread may touch the opener's request and decoder only after joining it.
void CtrAudioSystem_roomAheadShutdown(CtrAudioSystem* ca) {
    free(__atomic_exchange_n(&roomAheadAsk, NULL, __ATOMIC_ACQ_REL));
    roomAheadForget(ca, true);
}

#define BOOTAHEAD_MENU_FIRST 220u // the menu object's songs: 220 + the save's level (z_bootahead.c)
#define BOOTAHEAD_MENU_LAST 226u
#define BOOTAHEAD_JINGLE 423u // the Settings room's first music
void CtrAudioSystem_menuMusic(CtrAudioSystem* ca);
void CtrAudioSystem_chainNoteSoulahead(const char* state); // ctr_soulahead.inc, the next note link
int CtrAudioSystem_menuSound(CtrAudioSystem* ca, const char* path, uint32_t first, uint32_t last, const char** name, size_t* len);

// The sound in first..last whose file name (before any extension) is path's last part (its name in *name, its length in
// *len); -1 if none.
__attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bootahead"))) int CtrAudioSystem_menuSound(CtrAudioSystem* ca, const char* path, uint32_t first, uint32_t last, const char** name, size_t* len) {
    const char* base = strrchr(path, '/');
    base = base != NULL ? base + 1 : path;
    const char* dot = strrchr(base, '.');
    size_t n = dot != NULL ? (size_t) (dot - base) : strlen(base);
    DataWin* dw = ca->base.audioGroups != NULL ? ca->base.audioGroups[0] : NULL;
    for (uint32_t i = first; dw != NULL && last >= i && dw->sond.count > i; i++) {
        const char* file = dw->sond.sounds[i].file;
        if (file == NULL) continue;
        const char* fb = strrchr(file, '/');
        fb = fb != NULL ? fb + 1 : file;
        const char* fd = strrchr(fb, '.');
        size_t fl = fd != NULL ? (size_t) (fd - fb) : strlen(fb);
        if (fl != n || memcmp(fb, base, n) != 0) continue;
        if (name != NULL) *name = fb, *len = fl;
        return (int) i;
    }
    return -1;
}

// Opener thread, at its wait, after any handed-over name: the menu's music kept ahead (the header above).
__attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bootahead"))) void CtrAudioSystem_menuMusic(CtrAudioSystem* ca) {
    const char* last = BOOTAHEAD_ADDR(const char, flowendLastPath);
    uint8_t* due = BOOTAHEAD_ADDR(uint8_t, flowendGuessDue);
    uint8_t* song = BOOTAHEAD_ADDR(uint8_t, flowendSongState); // the second spare: 0 none, 1 path wanted, 2 open
    char* songPath = BOOTAHEAD_ADDR(char, flowendSongPath);
    bool menu = CtrAudioSystem_menuSound(ca, last, BOOTAHEAD_MENU_FIRST, BOOTAHEAD_MENU_LAST, NULL, NULL) >= 0;
    if (menu && *due) {
        uint8_t* wanted = BOOTAHEAD_ADDR(uint8_t, flowendAheadState);
        char* held = BOOTAHEAD_ADDR(char, flowendAheadPath);
        *due = 0; // no number guess: the next level's song
        if (!(*wanted != 0 && strcmp(held, last) == 0)) {
            if (*wanted == 2) CtrDecoder_close(BOOTAHEAD_ADDR(CtrDecoder, flowendAhead));
            strcpy(held, last); // shorter than FLOWEND_AHEAD_PATH (the open wrap keeps no longer one)
            *wanted = 1;
        }
        const char* name;
        size_t len;
        // A free second spare only: one wanted or open is another guess's.
        if (*song == 0) {
            DataWin* dw = ca->base.audioGroups[0];
            const char* file = dw->sond.count > BOOTAHEAD_JINGLE ? dw->sond.sounds[BOOTAHEAD_JINGLE].file : NULL;
            if (file != NULL && CtrAudioSystem_menuSound(ca, file, BOOTAHEAD_JINGLE, BOOTAHEAD_JINGLE, &name, &len) >= 0) {
                const char* base = strrchr(last, '/');
                base = base != NULL ? base + 1 : last;
                const char* dot = strrchr(base, '.');
                int n = snprintf(songPath, FLOWEND_AHEAD_PATH, BOOTAHEAD_ADDR(const char, flowendSongName), (int) (base - last), last, (int) len,
                                 name, dot != NULL ? dot : "");
                *song = n > 0 && FLOWEND_AHEAD_PATH > n ? 1 : 0;
            }
        }
    } else if (!menu && *song != 0 && strcmp(songPath, last) != 0 &&
               CtrAudioSystem_menuSound(ca, songPath, BOOTAHEAD_JINGLE, BOOTAHEAD_JINGLE, NULL, NULL) >= 0) {
        if (*song == 2) CtrDecoder_close(BOOTAHEAD_ADDR(CtrDecoder, flowendSong)); // the menu was left another way
        *song = 0;
    }
}

// Opener thread, at each note (flowend's wrap calls it first): a name the game thread handed over becomes the spare's
// wanted path at the opener's next wait; then the menu's music. Then soulahead's link (ctr_soulahead.inc), which calls
// loadclass 4c's, as this link did before.
__attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bootahead"))) void CtrAudioSystem_chainNoteBootahead(const char* state) {
    CtrAudioSystem* ca = *BOOTAHEAD_ADDR(CtrAudioSystem*, gShutdownTarget);
    char* ask = NULL;
    if (__atomic_load_n(&bootaheadAsk, __ATOMIC_RELAXED) != NULL && ca != NULL && ca->opener != NULL && threadGetCurrent() == ca->opener &&
        strcmp(state, BOOTAHEAD_ADDR(const char, flowendWaiting)) == 0)
        ask = __atomic_exchange_n(&bootaheadAsk, NULL, __ATOMIC_ACQ_REL);
    if (ask != NULL) {
        CtrAudioSystem** owner = BOOTAHEAD_ADDR(CtrAudioSystem*, flowendAheadOwner);
        uint8_t* wanted = BOOTAHEAD_ADDR(uint8_t, flowendAheadState); // 0 none, 1 path wanted, 2 open
        char* held = BOOTAHEAD_ADDR(char, flowendAheadPath);
        if (*owner == NULL) *owner = ca; // flowhitchOwner's rule: a game that has opened no file yet
        // Another system's spares wait for the open wrap's own switch to drop them; this name goes with them.
        if (*owner == ca && !ca->openerQuit && !(*wanted == 2 && strcmp(held, ask) == 0)) {
            if (*wanted == 2) CtrDecoder_close(BOOTAHEAD_ADDR(CtrDecoder, flowendAhead));
            strcpy(held, ask); // shorter than FLOWEND_AHEAD_PATH (CtrAudioSystem_aheadHint)
            *BOOTAHEAD_ADDR(uint8_t, flowendGuessDue) = 0;
            uint32_t sig = CtrTextures_flowendLoads();
            for (int i = 0; STREAM_CONTEXTS > i; i++) sig = sig * 33u + (uint32_t) ca->streams[i].state + (uint32_t) (uintptr_t) ca->streams[i].path;
            *BOOTAHEAD_ADDR(uint32_t, flowendCtxSig) = sig;
            *BOOTAHEAD_ADDR(u64, flowendLastOpen) = svcGetSystemTick() - (u64) ((FLOWEND_AHEAD_IDLE_MS + 1.0) * CPU_TICKS_PER_MSEC);
            *wanted = 1;
        }
        free(ask);
    }
    if (ca != NULL && ca->opener != NULL && threadGetCurrent() == ca->opener && !ca->openerQuit &&
        strcmp(state, BOOTAHEAD_ADDR(const char, flowendWaiting)) == 0) {
        CtrAudioSystem_roomAheadPoll(ca, NULL);
        if (*BOOTAHEAD_ADDR(CtrAudioSystem*, flowendAheadOwner) == ca) CtrAudioSystem_menuMusic(ca);
    }
    CtrAudioSystem_chainNoteSoulahead(state);
}
#else
__attribute__((noinline, section(".aacout.text.bootahead"))) bool CtrAudioSystem_aheadHint(const char* path) {
    (void) path;
    return false;
}
bool CtrAudioSystem_aheadRoomHint(const char* path) {
    (void) path;
    return false;
}
void CtrAudioSystem_aheadRoomEnd(void) {}
bool CtrAudioSystem_aheadRoomSongs(uint32_t room, const char* list, size_t bytes, bool now) {
    (void) room, (void) list, (void) bytes, (void) now;
    return false;
}
#endif
#endif
