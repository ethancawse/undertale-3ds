// Retail G95 loads its music on entry and cues it later from the boss's Draw event.
// Entering the room grants no work until a frame for this visit has reached the game LCD.
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
#define SANS_MUSIC_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_sansmusic")))
#define SANS_MUSIC_CONST __attribute__((section(".rodata_sansmusic_in_text")))
#define SANS_MUSIC_ADDR(type, name) ({ type* at_; __asm__ volatile("ldr %0, 1f\n\tb 2f\n1:\t.word " #name "\n2:" : "=r"(at_) : : "memory"); at_; })
#define SANS_BATTLE_GROUP 95
#define SANS_BATTLE_ROOM 0x2A71258Du
#define SANS_MUSIC_FILE 0xAA868E50u

typedef struct SansMusicState {
    // Game thread writes the visit and cue stamps. Only the opener writes the ready stamp and owns the spare.
    uint32_t serial, visit, presented, cue, warm, ready;
    int32_t room;
    uint32_t attempted, handled;
    const char* fallback;
} SansMusicState;

_Static_assert(offsetof(CtrAudioSystem, threadBusyTicks) ==
               (offsetof(CtrAudioSystem, statsLock) + sizeof(LightLock) + _Alignof(u64) - 1) / _Alignof(u64) * _Alignof(u64),
               "Sans music state pointer must fit in the existing audio alignment slot");

static const char sansFallbackLog[] SANS_MUSIC_CONST = "Audio: Sans music fallback %s\n";
static const char sansNoState[] SANS_MUSIC_CONST = "EXPECTED no memory for preparation state";
static const char sansSpareBusy[] SANS_MUSIC_CONST = "EXPECTED phase spare busy";
static const char sansFilesBusy[] SANS_MUSIC_CONST = "EXPECTED spare shed for file pressure";
static const char sansRingBusy[] SANS_MUSIC_CONST = "EXPECTED no free read-ahead ring";
static const char sansNoOpener[] SANS_MUSIC_CONST = "EXPECTED no stream opener";
static const char sansNoPath[] SANS_MUSIC_CONST = "UNEXPECTED music path could not be prepared";
static const char sansNoDecoder[] SANS_MUSIC_CONST = "UNEXPECTED decoder open failed";
static const char sansNoRing[] SANS_MUSIC_CONST = "UNEXPECTED read-ahead attach failed";
static const char sansNoPresentation[] SANS_MUSIC_CONST = "UNEXPECTED first battle presentation unconfirmed";
static const char sansSpareLost[] SANS_MUSIC_CONST = "UNEXPECTED prepared decoder unavailable at cue";
static const char sansRingNotReady[] SANS_MUSIC_CONST = "UNEXPECTED read-ahead readiness unconfirmed at cue";

void CtrSansMusic_watch(int32_t room, uint32_t entered);
bool CtrSansMusic_battleShown(int32_t room, uint32_t current);
void CtrMidfight_beginFrame(struct Renderer* renderer);
void CtrSansMusic_beginFrame(struct Renderer* renderer);
void CTR_PREFETCHROOM_AFTER_FLOWHITCH(struct Renderer* renderer);
int32_t RoomPlan_utstallGroup(Runner* runner);
uint32_t sansMusicPathHash(const char* file) __asm__("loadclassHash");
bool sansMusicAsk(CtrAudioSystem* ca, uint32_t want) __asm__("loadclassAskShort");
void sansMusicOpen(CtrAudioSystem* ca) __asm__("loadclassOpenAny");
bool sansMusicOtherAhead(CtrAudioSystem* ca) __asm__("loadclassAhead");
bool sansMusicTakePhase(CtrDecoder* dec, const char* path) __asm__("flowendSongTake");
void sansMusicDropPhase(void) __asm__("flowendSongDrop");
bool __real_CtrDecoder_startReadAhead(CtrDecoder* dec);

SANS_MUSIC_CODE void CtrSansMusic_room(struct Renderer* renderer) {
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca != NULL) {
        SansMusicState* s = __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE);
        Runner* runner = renderer->runner;
        int32_t room = runner != NULL ? runner->currentRoomIndex : -1;
        DataWin* dw = renderer->dataWin;
        const char* name = dw != NULL && room >= 0 && (uint32_t) room < dw->room.count ? dw->room.rooms[room].name : NULL;
        uint32_t visit = 0;
        if (name != NULL && RoomPlan_fnv1a((const uint8_t*) name, strlen(name)) == SANS_BATTLE_ROOM &&
            RoomPlan_utstallGroup(runner) == SANS_BATTLE_GROUP) {
            if (s == NULL) {
                s = calloc(1, sizeof(*s));
                if (s == NULL) MSGLOCK_POST(ca, sansFallbackLog, sansNoState);
                else __atomic_store_n(&ca->sansMusic, s, __ATOMIC_RELEASE);
            }
            if (s != NULL) {
                visit = ++s->serial;
                if (visit == 0) visit = ++s->serial;
                s->room = room;
                CtrSansMusic_watch(room, (uint32_t) runner->frameCount);
            }
        } else if (s != NULL && __atomic_load_n(&s->visit, __ATOMIC_RELAXED) != 0) {
            CtrSansMusic_watch(-1, 0);
        }
        if (s != NULL) __atomic_store_n(&s->visit, visit, __ATOMIC_RELEASE);
    }
    CTR_PREFETCHROOM_AFTER_FLOWHITCH(renderer);
}

SANS_MUSIC_CODE void CtrSansMusic_beginFrame(struct Renderer* renderer) {
    CtrMidfight_beginFrame(renderer);
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    SansMusicState* s = ca != NULL ? __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE) : NULL;
    if (s == NULL) return;
    uint32_t visit = __atomic_load_n(&s->visit, __ATOMIC_RELAXED);
    if (visit == 0 || __atomic_load_n(&s->presented, __ATOMIC_RELAXED) == visit) return;
    Runner* runner = renderer->runner;
    if (runner != NULL && runner->currentRoomIndex == s->room && runner->pendingRoom < 0 &&
        CtrSansMusic_battleShown(s->room, (uint32_t) runner->frameCount)) {
        __atomic_store_n(&s->presented, visit, __ATOMIC_RELEASE);
        if (ca->opener != NULL) LightEvent_Signal(&ca->openEvent);
    }
}

// The game thread stamps the first matching request under the stream lock. Later work on the opener cannot upgrade
// a cold request, even if the ring becomes ready before the opener gets scheduled to serve it.
SANS_MUSIC_CODE void CtrSansMusic_publish(LightLock* lock) {
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    SansMusicState* s = ca != NULL ? __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE) : NULL;
    if (s != NULL) {
        const StreamContext* stream = (const StreamContext*) lock;
        uint32_t visit = __atomic_load_n(&s->visit, __ATOMIC_RELAXED);
        if (visit != 0 && __atomic_load_n(&s->cue, __ATOMIC_RELAXED) != visit &&
            stream->path != NULL && sansMusicPathHash(stream->path) == SANS_MUSIC_FILE) {
            uint32_t ready = __atomic_load_n(&s->ready, __ATOMIC_ACQUIRE);
            __atomic_store_n(&s->warm, ready == visit ? visit : 0, __ATOMIC_RELAXED);
            __atomic_store_n(&s->cue, visit, __ATOMIC_RELEASE);
            if (ca->opener == NULL) MSGLOCK_POST(ca, sansFallbackLog, sansNoOpener);
        }
    }
    castnextPublishLink(lock);
}

SANS_MUSIC_CODE static bool sansMusicHasSpare(void) {
    return *SANS_MUSIC_ADDR(uint8_t, flowendSongState) == 2 &&
           sansMusicPathHash(SANS_MUSIC_ADDR(const char, flowendSongPath)) == SANS_MUSIC_FILE;
}

SANS_MUSIC_CODE void CtrSansMusic_shedSongs(void) {
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    SansMusicState* s = ca != NULL ? __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE) : NULL;
    if (s != NULL && sansMusicHasSpare()) {
        __atomic_store_n(&s->ready, 0u, __ATOMIC_RELEASE);
        s->fallback = sansFilesBusy;
    }
    sansMusicDropPhase();
}

// The opener and decoder are joined, and the existing keeper has closed all the spares.
SANS_MUSIC_CODE void CtrSansMusic_shutdownRings(void) {
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca != NULL) free(__atomic_exchange_n(&ca->sansMusic, NULL, __ATOMIC_ACQ_REL));
    __real_CtrReadAhead_shutdown();
}

// Publish the actual stream metadata through the same queue that receives a successful long-track probe. The game
// thread still installs it in its normal update. Keep any probe or result already queued by playback or length reads.
SANS_MUSIC_CODE static void sansMusicPublishMetadata(CtrAudioSystem* ca, const CtrDecoder* decoder) {
    const DataWin* data = ca->base.audioGroups[0];
    if (decoder->channels == 0 || decoder->sampleRate == 0 || decoder->totalFrames > UINT32_MAX ||
        decoder->totalFrames * decoder->channels * sizeof(int16_t) <= PREP_MAX_PCM_BYTES) return;
    int32_t index = -1;
    for (uint32_t i = 0; i < data->sond.count; i++) {
        const char* file = data->sond.sounds[i].file;
        if (file != NULL && sansMusicPathHash(file) == SANS_MUSIC_FILE) {
            index = (int32_t) i;
            break;
        }
    }
    if (index < 0) return;
    LightLock_Lock(&ca->loadLock);
    PrepJob* slot = NULL;
    for (int i = 0; i < PREP_SLOTS; i++) {
        PrepJob* job = &ca->preps[i];
        if (job->state == PREP_FREE) {
            if (slot == NULL) slot = job;
        } else if (job->soundIndex == index) {
            slot = NULL;
            break;
        }
    }
    if (slot != NULL) {
        memset(slot, 0, sizeof(*slot));
        slot->soundIndex = index;
        slot->stream = true;
        slot->channels = decoder->channels;
        slot->sampleRate = decoder->sampleRate;
        slot->frames = (uint32_t) decoder->totalFrames;
        slot->state = PREP_DONE;
    }
    LightLock_Unlock(&ca->loadLock);
}

SANS_MUSIC_CODE static void sansMusicPrepare(CtrAudioSystem* ca) {
    SansMusicState* s = __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE);
    if (s == NULL) return;
    uint32_t visit = __atomic_load_n(&s->visit, __ATOMIC_ACQUIRE);
    if (s->attempted != 0 && s->attempted != visit) {
        __atomic_store_n(&s->ready, 0u, __ATOMIC_RELEASE);
        if (sansMusicHasSpare()) sansMusicDropPhase();
        s->attempted = 0;
        s->fallback = NULL;
    }
    if (visit == 0 || __atomic_load_n(&s->presented, __ATOMIC_ACQUIRE) != visit ||
        __atomic_load_n(&s->cue, __ATOMIC_ACQUIRE) == visit) return;

    CtrDecoder* decoder = SANS_MUSIC_ADDR(CtrDecoder, flowendSong);
    if (s->attempted == visit) {
        if (s->fallback == NULL && sansMusicHasSpare() && CtrReadAhead_isPrimed(decoder->readAhead))
            __atomic_store_n(&s->ready, visit, __ATOMIC_RELEASE);
        return;
    }
    for (int i = 0; i < STREAM_CONTEXTS; i++) {
        if (ca->streams[i].state == CTX_OPEN_REQUESTED) return;
    }
    if (*SANS_MUSIC_ADDR(uint8_t, flowendSongState) != 0) return;
    s->attempted = visit;
    if (!CtrReadAhead_anyFree()) s->fallback = sansRingBusy;
    else if (!sansMusicAsk(ca, SANS_MUSIC_FILE)) s->fallback = sansNoPath;
    else {
        sansMusicOpen(ca);
        if (__atomic_load_n(&s->visit, __ATOMIC_ACQUIRE) != visit ||
            __atomic_load_n(&s->cue, __ATOMIC_ACQUIRE) == visit) {
            if (sansMusicHasSpare()) sansMusicDropPhase();
            return;
        }
        if (!sansMusicHasSpare() || decoder->kind != CTR_DECODER_VORBIS) s->fallback = sansNoDecoder;
        else if (!__real_CtrDecoder_startReadAhead(decoder))
            s->fallback = CtrReadAhead_anyFree() ? sansNoRing : sansRingBusy;
        if (s->fallback != NULL && sansMusicHasSpare()) sansMusicDropPhase();
        if (s->fallback == NULL) sansMusicPublishMetadata(ca, decoder);
    }
}

SANS_MUSIC_CODE bool CtrSansMusic_ahead(CtrAudioSystem* ca) {
    if (sansMusicOtherAhead(ca)) return true;
    sansMusicPrepare(ca);
    return false;
}

SANS_MUSIC_CODE bool CtrSansMusic_take(CtrDecoder* dec, const char* path) {
    CtrAudioSystem* ca = *SANS_MUSIC_ADDR(CtrAudioSystem*, gShutdownTarget);
    SansMusicState* s = ca != NULL ? __atomic_load_n(&ca->sansMusic, __ATOMIC_ACQUIRE) : NULL;
    if (s == NULL) return sansMusicTakePhase(dec, path);
    uint32_t visit = __atomic_load_n(&s->visit, __ATOMIC_ACQUIRE);
    if (visit == 0 && s->attempted == 0) return sansMusicTakePhase(dec, path);
    if (sansMusicPathHash(path) != SANS_MUSIC_FILE) return sansMusicTakePhase(dec, path);

    bool owned = sansMusicHasSpare();
    if (visit == 0 || __atomic_load_n(&s->cue, __ATOMIC_ACQUIRE) != visit || s->handled == visit) {
        if (owned) sansMusicDropPhase();
        return false;
    }
    s->handled = visit;
    if (s->attempted == visit && s->fallback == NULL && owned &&
        __atomic_load_n(&s->warm, __ATOMIC_RELAXED) == visit &&
        CtrReadAhead_isPrimed(SANS_MUSIC_ADDR(CtrDecoder, flowendSong)->readAhead) && sansMusicTakePhase(dec, path))
        return true;

    const char* reason = sansRingNotReady;
    if (s->attempted != visit) {
        reason = __atomic_load_n(&s->presented, __ATOMIC_ACQUIRE) == visit ? sansSpareBusy : sansNoPresentation;
    } else if (s->fallback != NULL) reason = s->fallback;
    else if (!owned) reason = sansSpareLost;
    if (owned) sansMusicDropPhase();
    __atomic_store_n(&s->ready, 0u, __ATOMIC_RELEASE);
    MSGLOCK_POST(ca, sansFallbackLog, reason);
    return false;
}

SANS_MUSIC_CODE bool CtrSansMusic_streamReadAhead(CtrDecoder* decoder) {
    return CtrDecoder_startReadAhead(decoder) || decoder->readAhead != NULL;
}
#endif
