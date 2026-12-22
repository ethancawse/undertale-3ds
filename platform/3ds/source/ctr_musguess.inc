// musguess (fightload; UNDERTALE with Tremor): a bench scene and a fight gallery entry start with the opener's
// song spare as a fresh boot has it.
//
// A song opened ahead on a table's guess (flowend's and fadefix's song after song: the barrier song -> Asgore's song)
// is dropped only when a later table song opens. A bench scene that ends before the guessed song plays
// (m0b_entry_asgore ends at the barrier) left it open through the next scenes' restarts, and the next planned
// encounter found the spare taken: musahead declined it ("spare held by another feature") and Napstablook's song
// opened at its play, 251 ms late on the Old 2DS and 161 ms on the New 3DS.
// The fight gallery jumps between fights the same way. Story play never comes here.
//
// The game thread asks (CtrAudioSystem_freshSongSpare: a bench scene's start, through audioid's scene links below, and
// the gallery's group start) and wakes the opener; the opener drops the spare at its next wait, first in flowend's note
// chain (FLOWHITCH_NOTE_NEXT), so every later link of that wait sees it free.
#if defined(ENABLE_WAD16)
#ifdef CTRPORT_HAVE_TREMOR
#define MUSGUESS_CODE __attribute__((noinline, noipa, optimize("Os")))
static uint32_t musguessAsked; // game thread sets, opener clears

// Game thread: the opener drops the song spare at its next wait, woken now (as musahead's publish wakes it).
MUSGUESS_CODE void CtrAudioSystem_freshSongSpare(void) {
    CtrAudioSystem* ca = gShutdownTarget;
    if (ca == NULL || ca->opener == NULL) return;
    __atomic_store_n(&musguessAsked, 1, __ATOMIC_RELEASE);
    LightEvent_Signal(&ca->openEvent);
}

// Opener thread, at each note: flowend's chain's first link. An asked drop at the spares' owner's wait, then the rest
// (castnext's link).
MUSGUESS_CODE void CtrAudioSystem_chainNoteMusguess(const char* state) {
    CtrAudioSystem* ca = gShutdownTarget;
#ifdef CTR_UNDYNE_MUSIC
    // undmusic: a cancelled or replaced visit's spare goes first, so this wait's encounter plan finds the spare free.
    if (ca != NULL && ca->opener != NULL && threadGetCurrent() == ca->opener && flowendAheadOwner == ca &&
        strcmp(state, flowendWaiting) == 0) undyneClean(NULL);
#endif
    if (__atomic_load_n(&musguessAsked, __ATOMIC_ACQUIRE) != 0 && ca != NULL && ca->opener != NULL &&
        threadGetCurrent() == ca->opener && flowendAheadOwner == ca && strcmp(state, flowendWaiting) == 0) {
        __atomic_store_n(&musguessAsked, 0, __ATOMIC_RELAXED);
        loadclassDrop();
        memset(flowendSongPath, 0, sizeof(flowendSongPath)); // no request, no words, as at boot
#ifdef CTRPORT_FIGHTGAL
        memcpy(flowendLastPath, "-", 2); // galcue (below): the song opened before the entry is forgotten too
#endif
    }
    CtrAudioSystem_chainNoteCastnext(state);
}

// A bench scene's start (ctr_audioid.inc's wrap of startNextScene's CtrBench_lateSceneStart and the room tour's
// CtrBench_tourScene call these in place of their line): the ask, then the line and sandbox step as before.
MUSGUESS_CODE void CtrAudioSystem_sceneMusguess(const char* format, const char* id, const char* title) {
    CtrAudioSystem_freshSongSpare();
    __real_CtrBench_lateSceneStart(format, id, title);
}

MUSGUESS_CODE void CtrAudioSystem_tourMusguess(const char* format, const char* id, const char* title) {
    CtrAudioSystem_freshSongSpare();
    logInfo(format, id, title);
}

#ifdef CTRPORT_FIGHTGAL
// galcue (fight gallery builds only, so the shipping paths keep their code): an entry's
// fresh spare, taken by the first opener step that comes after the entry's ask.
// - The song opened last is forgotten too ("-": a name no table hashes to). The drop alone left it as the guess's
//   source: an entry picked while the title's story played re-asked the title noise into the spare at the next wait,
//   and Undyne the Undying's planned song then found the spare held ("spare held by another feature") and opened
//   cold. A song played after the entry opens after this and is remembered as before.
// - Besides the note link above, two steps take it first: a live open (the open wrap; keep: its path, a spare with
//   that very file is kept for the play to take) and an encounter's new request (musahead). The game thread asks
//   before the entry plays or publishes anything, so each play or request of the entry sees the ask. Taken only at
//   the next wait, the drop would close the request's open (left tried: no second) or forget the play. A play queued
//   before the entry whose open lands after the ask counts as later, as it did at stock's next wait. The loadclass
//   link reads the song opened last again after the encounter's link, so that wait doesn't ask the noise either.
MUSGUESS_CODE static void galcueFresh(const char* keep) {
    if (__atomic_load_n(&musguessAsked, __ATOMIC_ACQUIRE) == 0) return;
    __atomic_store_n(&musguessAsked, 0, __ATOMIC_RELAXED);
    if (keep == NULL || flowendSongState != 2 || strcmp(flowendSongPath, keep) != 0) {
        loadclassDrop();
        memset(flowendSongPath, 0, sizeof(flowendSongPath)); // no request, no words, as at boot
    }
    memcpy(flowendLastPath, "-", 2);
}
#endif
#endif // CTRPORT_HAVE_TREMOR
#endif // ENABLE_WAD16
