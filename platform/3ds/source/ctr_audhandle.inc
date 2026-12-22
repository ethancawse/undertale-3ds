// UNDERTALE's game-thread playback state. NDSP channels can retire or finish
// their startup at any point between steps. Neither changes a script handle,
// its lifetime, or its position. The backend keeps its own voices and clock.
#ifdef ENABLE_WAD16

#include "ctr_drop_notice.h"

#ifndef CTRPORT_AUDHANDLE_REQUIRED
#define CTRPORT_AUDHANDLE_REQUIRED 0
#endif

#define AUDHANDLE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text.late.audhandle")))
#define AUDHANDLE_INLINE static inline __attribute__((always_inline))
#define AUDHANDLE_ID_SPAN (INSTANCE_ID_SPAN - VOICE_COUNT - 1)
#define AUDHANDLE_VOICE_MASK ((UINT32_C(1) << VOICE_COUNT) - 1)

typedef struct {
    double position, since;
    float length, pitch;
    int32_t id, asset, priority;
    uint32_t sequence;
    bool loop, paused, stream;
} AudhandleVoice;

typedef struct {
    AudioSystemVtable vtable;
    const AudioSystemVtable* inner;
    Runner* runner;
    double now;
    int frame;
    uint32_t live, sequence, nextId;
    bool menuRequest;
    AudhandleVoice voices[VOICE_COUNT];
    float lengths[];
} Audhandle;

// The existing allocation holds the duration cache and asset seek defaults.
// The new state follows both, and the existing destroy frees the whole block.
AUDHANDLE_INLINE size_t audhandleOffset(const CtrAudioSystem* ca) {
    return 2 * sizeof(float) * (ca->soundCount ? ca->soundCount : 1u);
}
_Static_assert(2 * sizeof(float) % _Alignof(Audhandle) == 0, "audio state alignment");

AUDHANDLE_INLINE Audhandle* audhandleState(const CtrAudioSystem* ca) {
    return (Audhandle*) ((uint8_t*) ca->soundLengths + audhandleOffset(ca));
}

// One stop deadline per asset follows the contiguous ROMFS lengths.
AUDHANDLE_INLINE uint32_t* audhandleStops(Audhandle* a, uint32_t count) {
    return (uint32_t*) (a->lengths + count);
}

AUDHANDLE_INLINE bool audhandleMatches(const AudhandleVoice* v, int32_t id) {
    return (id >= SOUND_INSTANCE_ID_BASE && id < AUDIO_STREAM_INDEX_BASE ? v->id : v->asset) == id;
}

AUDHANDLE_INLINE double audhandlePosition(const Audhandle* a, const AudhandleVoice* v) {
    return v->paused ? v->position : v->position + (a->now - v->since) * v->pitch;
}

AUDHANDLE_INLINE float audhandlePitch(float pitch) {
    if (!(pitch > 0.01f)) return 0.01f;
    return pitch > 8.0f ? 8.0f : pitch;
}

AUDHANDLE_CODE static void audhandleExpire(Audhandle* a) {
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        unsigned i = (unsigned) __builtin_ctz(rest);
        const AudhandleVoice* v = &a->voices[i];
        if (!v->loop && audhandlePosition(a, v) >= v->length)
            a->live &= ~(UINT32_C(1) << i);
    }
}

AUDHANDLE_CODE static int audhandleSlot(const Audhandle* a, int limit, int32_t priority) {
    uint32_t free = AUDHANDLE_VOICE_MASK & ~a->live;
    if (free) {
        if (limit == VOICE_COUNT) return __builtin_ctz(free);
        int active = 0;
        for (uint32_t rest = a->live; rest; rest &= rest - 1) active++;
        if (active < limit) return __builtin_ctz(free);
    }

    int victim = -1;
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        int i = __builtin_ctz(rest);
        const AudhandleVoice* v = &a->voices[i];
        if (v->priority > priority) continue;
        if (victim < 0) {
            victim = i;
            continue;
        }
        const AudhandleVoice* best = &a->voices[victim];
        if (v->priority < best->priority ||
            (v->priority == best->priority && (v->stream != best->stream ? !v->stream :
                (int32_t) (v->sequence - best->sequence) < 0)))
            victim = i;
    }
    return victim;
}

// The upper end of the instance range is private to the options menu and to
// any old DSP voice still finishing when the script instance range wraps.
AUDHANDLE_CODE static int32_t audhandlePrivateId(const CtrAudioSystem* ca) {
    for (int32_t id = AUDIO_STREAM_INDEX_BASE - 1;; id--) {
        bool used = false;
        for (int i = 0; i < VOICE_COUNT; i++) {
            const Voice* v = &ca->voices[i];
            if (v->kind != VOICE_FREE && v->instanceId == id) used = true;
        }
        if (!used) return id;
    }
}

AUDHANDLE_CODE static uint32_t audhandleNext(const Audhandle* a) {
    for (uint32_t next = a->nextId;;) {
        bool used = false;
        for (uint32_t rest = a->live; rest; rest &= rest - 1) {
            if (a->voices[__builtin_ctz(rest)].id == SOUND_INSTANCE_ID_BASE + (int32_t) next) used = true;
        }
        if (!used) return next;
        next = (next + 1) % AUDHANDLE_ID_SPAN;
    }
}

AUDHANDLE_CODE static int32_t audhandlePlay(AudioSystem* audio, int32_t asset, int32_t priority, bool loop) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    if (a->menuRequest) {
        uint32_t saved = ca->instanceCounter;
        ca->instanceCounter = audhandlePrivateId(ca) - SOUND_INSTANCE_ID_BASE;
        int32_t id = a->inner->playSound(audio, asset, priority, loop);
        ca->instanceCounter = saved;
        return id;
    }

    float pitch, position = 0.0f, length;
    bool stream;
    if ((uint32_t) asset < ca->soundCount) {
        const Sound* sound = &audio->dw->sond.sounds[asset];
        if (!sound->present) return 0;
        pitch = sound->pitch > 0.0f ? sound->pitch : 1.0f;
        position = ca->soundLengths[ca->soundCount + (uint32_t) asset];
        length = a->lengths[asset];
        stream = (sound->flags & AUDIO_ENTRY_FLAG_REGULAR) == AUDIO_ENTRY_FLAG_REGULAR &&
                 !(sound->flags & (AUDIO_ENTRY_FLAG_IS_EMBEDDED | AUDIO_ENTRY_FLAG_IS_COMPRESSED));
    } else if (asset >= AUDIO_STREAM_INDEX_BASE && asset - AUDIO_STREAM_INDEX_BASE < MAX_STREAM_ENTRIES) {
        StreamEntry* entry = &ca->streamEntries[asset - AUDIO_STREAM_INDEX_BASE];
        if (!entry->active) return 0;
        pitch = entry->initialPitch;
        length = entry->lengthSeconds;
        stream = true;
    } else {
        return 0;
    }
    // With no known duration, refuse before issuing an id. Do not use the
    // backend's asynchronously filled cache or start a file probe here.
    if (!(length > 0.0f) || !isfinite(length)) return -1;

    audhandleExpire(a);
    int slot = audhandleSlot(a, ca->voiceLimit, priority);
    if (slot < 0) return -1;
    uint32_t next = audhandleNext(a);
    int32_t id = SOUND_INSTANCE_ID_BASE + (int32_t) next;
    for (int i = 0; i < VOICE_COUNT; i++) {
        Voice* v = &ca->voices[i];
        if (v->kind != VOICE_FREE && v->instanceId == id) v->instanceId = audhandlePrivateId(ca);
    }
    ca->instanceCounter = next;
    a->inner->playSound(audio, asset, priority, loop);
    a->nextId = (next + 1) % AUDHANDLE_ID_SPAN;
    a->voices[slot] = (AudhandleVoice) {
        .position = position, .since = a->now, .length = length, .pitch = audhandlePitch(pitch),
        .id = id, .asset = asset, .priority = priority, .sequence = a->sequence++,
        .loop = loop, .stream = stream
    };
    a->live |= UINT32_C(1) << slot;
    return id;
}

AUDHANDLE_CODE static void audhandleUpdate(AudioSystem* audio, float dt) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    int frame = a->runner->frameCount;
    // Runner_step owns frameCount. The first step after closing the menu can
    // run while the backend is still suspended, until its update below.
    if (frame != a->frame) a->now += (double) dt;
    a->frame = frame;
    a->inner->update(audio, dt);
}

AUDHANDLE_CODE static bool audhandleIsPlaying(AudioSystem* audio, int32_t id) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    audhandleExpire(a);
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        if (audhandleMatches(&a->voices[__builtin_ctz(rest)], id)) return true;
    }
    if ((uint32_t) id >= ca->soundCount || a->runner->currentRoomIndex < 0) return false;
    uint32_t until = audhandleStops(a, ca->soundCount)[id];
    return until != 0 && (int32_t) (until - (uint32_t) a->runner->frameCount) >= 0;
}

AUDHANDLE_CODE static void audhandleForget(CtrAudioSystem* ca, Audhandle* a, int32_t id, bool all) {
    audhandleExpire(a);
    uint32_t until = a->runner->currentRoomIndex < 0 ? 0 : (uint32_t) a->runner->frameCount + 1u;
    uint32_t* stops = audhandleStops(a, ca->soundCount);
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        unsigned i = (unsigned) __builtin_ctz(rest);
        const AudhandleVoice* v = &a->voices[i];
        if (!all && !audhandleMatches(v, id)) continue;
        if ((uint32_t) v->asset < ca->soundCount) stops[v->asset] = until;
        a->live &= ~(UINT32_C(1) << i);
    }
}

AUDHANDLE_CODE static void audhandleStop(AudioSystem* audio, int32_t id) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    audhandleForget(ca, a, id, false);
    a->inner->stopSound(audio, id);
}

AUDHANDLE_CODE static void audhandleStopAll(AudioSystem* audio) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    if (a->runner->currentRoomIndex < 0) {
        a->live = 0;
        memset(audhandleStops(a, ca->soundCount), 0, ca->soundCount * sizeof(uint32_t));
    } else {
        audhandleForget(ca, a, 0, true);
    }
    a->inner->stopAll(audio);
}

AUDHANDLE_CODE static bool audhandleDestroyStream(AudioSystem* audio, int32_t id) {
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    Audhandle* a = audhandleState(ca);
    bool destroyed = a->inner->destroyStream(audio, id);
    if (destroyed) audhandleForget(ca, a, id, false);
    return destroyed;
}

AUDHANDLE_CODE static void audhandleSetPaused(Audhandle* a, int32_t id, bool all, bool paused) {
    audhandleExpire(a);
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        AudhandleVoice* v = &a->voices[__builtin_ctz(rest)];
        if (!all && !audhandleMatches(v, id)) continue;
        v->position = audhandlePosition(a, v);
        v->since = a->now;
        v->paused = paused;
    }
}

AUDHANDLE_CODE static void audhandlePause(AudioSystem* audio, int32_t id) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    audhandleSetPaused(a, id, false, true);
    a->inner->pauseSound(audio, id);
}

AUDHANDLE_CODE static void audhandleResume(AudioSystem* audio, int32_t id) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    audhandleSetPaused(a, id, false, false);
    a->inner->resumeSound(audio, id);
}

AUDHANDLE_CODE static void audhandlePauseAll(AudioSystem* audio) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    audhandleSetPaused(a, 0, true, true);
    a->inner->pauseAll(audio);
}

AUDHANDLE_CODE static void audhandleResumeAll(AudioSystem* audio) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    audhandleSetPaused(a, 0, true, false);
    a->inner->resumeAll(audio);
}

AUDHANDLE_CODE static void audhandleSetPitch(AudioSystem* audio, int32_t id, float pitch) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    audhandleExpire(a);
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        AudhandleVoice* v = &a->voices[__builtin_ctz(rest)];
        if (!audhandleMatches(v, id)) continue;
        v->position = audhandlePosition(a, v);
        v->since = a->now;
        v->pitch = audhandlePitch(pitch);
    }
    a->inner->setSoundPitch(audio, id, pitch);
}

AUDHANDLE_CODE static float audhandleGetPosition(AudioSystem* audio, int32_t id) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    if (id < SOUND_INSTANCE_ID_BASE || id >= AUDIO_STREAM_INDEX_BASE)
        return a->inner->getTrackPosition(audio, id);
    audhandleExpire(a);
    for (uint32_t rest = a->live; rest; rest &= rest - 1) {
        const AudhandleVoice* v = &a->voices[__builtin_ctz(rest)];
        if (v->id != id) continue;
        double pos = audhandlePosition(a, v);
        return (float) (v->loop ? fmod(pos, (double) v->length) : pos);
    }
    return 0.0f;
}

AUDHANDLE_CODE static void audhandleSetPosition(AudioSystem* audio, int32_t id, float pos) {
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    if (id >= SOUND_INSTANCE_ID_BASE && id < AUDIO_STREAM_INDEX_BASE) {
        audhandleExpire(a);
        for (uint32_t rest = a->live; rest; rest &= rest - 1) {
            AudhandleVoice* v = &a->voices[__builtin_ctz(rest)];
            if (v->id != id) continue;
            v->position = pos > 0.0f ? pos : 0.0f;
            v->since = a->now;
            break;
        }
    }
    a->inner->setTrackPosition(audio, id, pos);
}

static const char audhandleLengthsFile[] __attribute__((section(".rodata.late.audhandle"))) =
    "romfs:/audio/undertale.asl";
static const char audhandleFileMode[] __attribute__((section(".rodata.late.audhandle"))) = "rb";
static const char audhandleCustomData[] __attribute__((section(".rodata.late.audhandle"))) =
    "Audio: %s is unavailable for this data.win; using backend playback timing.\n";

bool CtrDataRefuse_known(void);

AUDHANDLE_CODE static FILE* audhandleOpenLengths(const CtrAudioSystem* ca) {
    FILE* f = fopen(audhandleLengthsFile, audhandleFileMode);
    if (f == NULL) return NULL;
    uint32_t header[3];
    if (fread(header, sizeof(*header), 3, f) == 3 && header[0] == UINT32_C(0x314c5341) &&
        header[1] == ca->base.dw->fileSize && header[2] == ca->soundCount) return f;
    fclose(f);
    return NULL;
}

// main's factory call is redirected here. Runner creation initializes the
// backend and registers its DSP and SFX layers before we wrap its vtable.
Runner* Audhandle_createRunner(DataWin*, VMContext*, Renderer*, FileSystem*, AudioSystem*, uint32_t);
AUDHANDLE_CODE Runner* Audhandle_createRunner(DataWin* dw, VMContext* vm, Renderer* renderer,
                                            FileSystem* fs, AudioSystem* audio, uint32_t seed) {
    Runner* runner = Hitcheck_createRunner(dw, vm, renderer, fs, audio, seed);
    CtrAudioSystem* ca = (CtrAudioSystem*) audio;
    if (!CTRPORT_AUDHANDLE_REQUIRED || runner == NULL || ca->soundLengths == NULL) return runner;
    size_t oomBytes = 0;
    FILE* f = audhandleOpenLengths(ca);
    if (f == NULL) goto invalidTable;

    size_t bytes = audhandleOffset(ca) + sizeof(Audhandle) + ca->soundCount * (sizeof(float) + sizeof(uint32_t));
    float* lengths = realloc(ca->soundLengths, bytes);
    if (lengths == NULL) {
        fclose(f);
        oomBytes = bytes;
        goto invalidTable;
    }
    ca->soundLengths = lengths;
    Audhandle* a = audhandleState(ca);
    bool complete = fread(a->lengths, sizeof(float), ca->soundCount, f) == ca->soundCount;
    fclose(f);
    if (!complete) goto invalidTable;

    memset(a, 0, offsetof(Audhandle, lengths));
    memset(audhandleStops(a, ca->soundCount), 0, ca->soundCount * sizeof(uint32_t));
    a->runner = runner;
    a->frame = runner->frameCount;
    a->inner = audio->vtable;
    a->vtable = *a->inner;
    a->vtable.playSound = audhandlePlay;
    a->vtable.update = audhandleUpdate;
    a->vtable.isPlaying = audhandleIsPlaying;
    a->vtable.stopSound = audhandleStop;
    a->vtable.stopAll = audhandleStopAll;
    a->vtable.pauseSound = audhandlePause;
    a->vtable.resumeSound = audhandleResume;
    a->vtable.pauseAll = audhandlePauseAll;
    a->vtable.resumeAll = audhandleResumeAll;
    a->vtable.setSoundPitch = audhandleSetPitch;
    a->vtable.getTrackPosition = audhandleGetPosition;
    a->vtable.setTrackPosition = audhandleSetPosition;
    a->vtable.destroyStream = audhandleDestroyStream;
    audio->vtable = &a->vtable;
    return runner;

invalidTable:
    if (CtrDataRefuse_known()) CtrMain_failAudioStartup(runner, audhandleLengthsFile, oomBytes);
    logWarn(audhandleCustomData, audhandleLengthsFile);
    return runner;
}

// The capture probe wraps the original entry in diagnostic builds and
// forwards here after recording the call.
#ifdef CTR_AUDIO_CAPTURE_WRAP_H
#define AUDHANDLE_MENU_SOUND Audhandle_menuSound
#else
#define AUDHANDLE_MENU_SOUND __wrap_CtrAudio_menuSound
#endif
void __real_CtrAudio_menuSound(AudioSystem* audio, int32_t id);
void AUDHANDLE_MENU_SOUND(AudioSystem* audio, int32_t id);
AUDHANDLE_CODE void AUDHANDLE_MENU_SOUND(AudioSystem* audio, int32_t id) {
    // The options menu also runs with no loaded runner.
    Runner* runner = CtrHeldslow_liveRunner();
    if (runner == NULL || runner->audioSystem != audio || audio->vtable->isPlaying != audhandleIsPlaying) {
        __real_CtrAudio_menuSound(audio, id);
        return;
    }
    Audhandle* a = audhandleState((CtrAudioSystem*) audio);
    a->menuRequest = true;
    __real_CtrAudio_menuSound(audio, id);
    a->menuRequest = false;
}

#undef AUDHANDLE_MENU_SOUND
#undef AUDHANDLE_VOICE_MASK
#undef AUDHANDLE_ID_SPAN
#undef AUDHANDLE_INLINE
#undef AUDHANDLE_CODE

#endif
