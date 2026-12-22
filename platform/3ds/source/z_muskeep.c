// muskeep (UNDERTALE only, CMakeLists.txt): a song played again within a second of game time
// after its stop starts from its kept decoder instead of a new open.
//
// Why: a stream's open (the file's folder lookup, Tremor's headers and end scan, the ring's first reads) is the whole
// wait between the game's play and the music on the Old 3DS: 160-221 ms with nothing else playing (measured in the
// barrier room). The game often stops a song and plays it again at once: two of that room's eight music starts are
// replays less than a second after their stops, and so were 7 of the room-start opens in other play (4.9 s).
//
// What: the decode thread's close of a stream (finishStream: GUN_STREAM_CLOSE, UNDERTALE Old through gunClose) moves an
// open Ogg Vorbis file decoder here with its path instead of closing it, ring and all. The opener's next open of that
// path within MUSKEEP_FRAMES game frames takes it and seeks it to the audio's start with the call a fresh open ends with
// (ov_raw_seek to the first link's data offset: Tremor's _open_seekable2), so the same file and the same decoding state
// from there: the same PCM. The ring's 32 KB file head (ctr_read_ahead.c) serves that seek without the card. A decoder
// whose ring failed a required read is neither kept nor taken (its replay would end where the ring failed), and one
// with no ring (its file read on the decode thread) is not kept. Another song's open leaves them: the game's own replays
// come after one (in the cast roll, the change to the credits' dodge room stops the second Asriel
// song, that room's song opens, and the Asriel song plays again 0.4 s after its stop); closing one on an open put its
// file close on that song's start. The take judges a kept decoder's age itself: one
// MUSKEEP_FRAMES game frames old (the audio system's frame update counts them, so a room's load frame is one: on the
// Old 2DS the cast roll's load frame took 1488 ms between the stop and the replay), or MUSKEEP_CAP_MS
// old whatever the frames (a frozen game, a load longer than any room's), is never taken.
//
// Closes: a kept decoder's close makes no card call on the thread that services the streams. Its ring
// stops scheduling reads at the park (the take's rewind can start them again). The read-ahead thread closes the file
// (FSFILE_Close) after the slot detaches. One past its time is closed at the opener's next wait (the opener services
// no stream); any is closed by a third stop (the oldest), an attach that finds no free ring (ctr_read_ahead.c), or the
// audio system's shutdown (on the game thread). An opener stuck in an SD open only keeps the memory longer: the take
// refuses the decoder and an attach can reclaim its ring when the worker is not still using the slot.
//
// Hooks (ctr_audio_utaudio.h), each on an existing line of ctr_audio_system.c: the frame update (CtrMuskeep_frame),
// flowend's open wrap (opener thread, every stream open: CtrMuskeep_opening names the stream's decoder and path),
// flowhitch's file open (CtrMuskeep_open), the watchdog note wrap (CtrMuskeep_note: which thread decodes, and both
// threads' waits) and the stream's close; and ctr_read_ahead.c's attaches (CtrMuskeep_giveRing).
//
// Cost: MUSKEEP_SLOTS decoders' state and the names here (static) and, while one is kept, the memory its open took
// (Tremor's state, the FILE and its 16 KB buffer: on UNDERTALE Old in the audio threads' own arena, not the game's heap;
// an arena that can't serve a block gives it from the heap, as for any audio block) and its ring slot, until the
// opener's first wait after its time, a third stop, or an attach that wants the ring.
//
// Threads: park runs on the decode thread, take on the opener's, drop at the opener's wait, an attach (either thread)
// and shutdown; the frame count is the game thread's (it alone writes it). The slots and the clock and frame reads that
// judge them are under muskeepLock; a decoder is closed only outside it, after it has left its slot. A name is the
// opener's (written at a stream's open); the decode thread reads and clears it at that stream's close, which comes after.

#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctr_audio_decoder.h"
#include "ctr_read_ahead.h"

void logInfo(const char* format, ...);
bool __real_CtrDecoder_openFile(CtrDecoder* dec, const char* path);
void CtrAudioSystem_roomAheadCold(const char* playing);
void CtrMuskeep_close(CtrDecoder* dec);
bool CtrMuskeep_open(CtrDecoder* dec, const char* path);
void CtrMuskeep_opening(CtrDecoder* dec, const char* path);
void CtrMuskeep_note(const char* state);
bool CtrMuskeep_park(CtrDecoder* dec, const char* path);
bool CtrMuskeep_take(CtrDecoder* dec, const char* path, uint32_t* ageMs, uint32_t* ageFrames);
uint32_t CtrMuskeep_drop(bool all);
bool CtrMuskeep_giveRing(void);
void CtrMuskeep_frame(void);

#define MUSKEEP_SLOTS 2 // a room change can stop two songs together and play one of them again
#define MUSKEEP_NAMES 8 // the audio system's stream contexts
#define MUSKEEP_FRAMES 30u // a second of game frames at UNDERTALE's 30 fps
#define MUSKEEP_CAP_MS 4000u // above the 1488 ms load frame; a room load may run 3000 ms past its 1000 ms budget
#define MUSKEEP_PATH 256
#define MUSKEEP_INITSET 4 // Tremor's ready_state once its decoder is set up: then vf.vb.vd points into vf

typedef struct {
    CtrDecoder dec;
    u64 tick; // when it was kept
    uint32_t frame; // the game frame it was kept in
    bool used;
    char path[MUSKEEP_PATH];
} MuskeepSlot;

static MuskeepSlot muskeep[MUSKEEP_SLOTS];
static LightLock muskeepLock = 1; // libctru's unlocked
static const CtrDecoder* muskeepNameDec[MUSKEEP_NAMES]; // a stream's decoder and the path its open was given
static const char* muskeepNamePath[MUSKEEP_NAMES];
static uint32_t muskeepNameNext;
static uint32_t muskeepFrame; // game frames counted (the game thread's audio update)
static Thread muskeepOpener, muskeepDecoder; // the threads seen opening and decoding (NULL: not yet)
static const char muskeepWaiting[] = "waiting for a stream to open";
static const char muskeepServicing[] = "servicing streams";
static const char muskeepTakeLog[] = "Audio: '%s' played again %lu ms (%lu frames) after its stop: its decoder was kept\n";
static const char muskeepDropLog[] = "Audio: %lu kept decoder(s) closed unused\n";

// Moves a decoder to another place: Tremor's callbacks get the decoder, and its block points at its own dsp state.
static void muskeepMove(CtrDecoder* to, const CtrDecoder* from) {
    memcpy(to, from, sizeof(*to));
    to->vf.datasource = to;
    if (to->vf.ready_state >= MUSKEEP_INITSET) to->vf.vb.vd = &to->vf.vd;
}

static uint32_t muskeepAge(const MuskeepSlot* k, u64 now) {
    if (now <= k->tick) return 0;
    u64 ms = (now - k->tick) / CPU_TICKS_PER_MSEC;
    return ms > UINT32_MAX ? UINT32_MAX : (uint32_t) ms;
}

static uint32_t muskeepFrames(const MuskeepSlot* k, uint32_t frame) { return frame - k->frame; }

// Under muskeepLock: whether a kept decoder is past its time (MUSKEEP_FRAMES game frames or MUSKEEP_CAP_MS).
static bool muskeepOld(const MuskeepSlot* k, u64 now, uint32_t frame) {
    return muskeepFrames(k, frame) >= MUSKEEP_FRAMES || muskeepAge(k, now) >= MUSKEEP_CAP_MS;
}

static bool muskeepRingFailed(const CtrDecoder* dec) {
    return dec->readAhead != NULL && CtrReadAhead_failed(dec->readAhead);
}

// A kept decoder's close (any thread): the read-ahead thread closes the file.
static void muskeepClose(CtrDecoder* d) {
    CtrReadAhead_detachLater(d->readAhead);
    d->readAhead = NULL;
    CtrDecoder_close(d);
}

// The stream's close: true when dec was kept (dec is then empty, as a closed decoder); false: the caller closes it.
bool CtrMuskeep_park(CtrDecoder* dec, const char* path) {
    if (path == NULL || dec->kind != CTR_DECODER_VORBIS || !dec->vorbisOpen || dec->readAhead == NULL ||
        muskeepRingFailed(dec))
        return false;
    size_t n = strnlen(path, MUSKEEP_PATH);
    if (n >= MUSKEEP_PATH) return false;
    CtrReadAhead_park(dec->readAhead);
    CtrDecoder old;
    bool evicted = false;
    LightLock_Lock(&muskeepLock);
    int j = 0; // a free slot, else the oldest
    for (int i = 0; i < MUSKEEP_SLOTS; i++) {
        if (!muskeep[i].used) {
            j = i;
            break;
        }
        if (muskeep[i].tick < muskeep[j].tick) j = i;
    }
    MuskeepSlot* k = &muskeep[j];
    if (k->used) {
        muskeepMove(&old, &k->dec);
        evicted = true;
    }
    muskeepMove(&k->dec, dec);
    memcpy(k->path, path, n + 1);
    k->tick = svcGetSystemTick();
    k->frame = __atomic_load_n(&muskeepFrame, __ATOMIC_RELAXED);
    k->used = true;
    LightLock_Unlock(&muskeepLock);
    memset(dec, 0, sizeof(*dec));
    if (evicted) muskeepClose(&old);
    return true;
}

// The opener's open of path: true when a decoder kept for path not yet past its time is in dec, at the audio's start
// (*ageMs, *ageFrames: how long it was kept). A failed seek closes it: the caller opens the file.
bool CtrMuskeep_take(CtrDecoder* dec, const char* path, uint32_t* ageMs, uint32_t* ageFrames) {
    bool taken = false;
    LightLock_Lock(&muskeepLock);
    u64 now = svcGetSystemTick();
    uint32_t frame = __atomic_load_n(&muskeepFrame, __ATOMIC_RELAXED);
    for (int i = 0; i < MUSKEEP_SLOTS && !taken; i++) {
        MuskeepSlot* k = &muskeep[i];
        if (!k->used || strcmp(k->path, path) != 0 || muskeepOld(k, now, frame)) continue;
        *ageMs = muskeepAge(k, now);
        *ageFrames = muskeepFrames(k, frame);
        muskeepMove(dec, &k->dec);
        k->used = false;
        taken = true;
    }
    LightLock_Unlock(&muskeepLock);
    if (!taken) return false;
    // A refill from before the take can fail during a rewind that succeeds using only the head.
    if (muskeepRingFailed(dec) || dec->vf.dataoffsets == NULL || ov_raw_seek(&dec->vf, dec->vf.dataoffsets[0]) != 0 ||
        muskeepRingFailed(dec)) {
        muskeepClose(dec);
        return false;
    }
    dec->positionFrames = 0;
    return true;
}

// Closes kept decoders: all, or those past their time. Returns how many it closed.
uint32_t CtrMuskeep_drop(bool all) {
    uint32_t closed = 0;
    for (;;) {
        CtrDecoder old;
        bool found = false;
        LightLock_Lock(&muskeepLock);
        u64 now = svcGetSystemTick();
        uint32_t frame = __atomic_load_n(&muskeepFrame, __ATOMIC_RELAXED);
        for (int i = 0; i < MUSKEEP_SLOTS && !found; i++) {
            MuskeepSlot* k = &muskeep[i];
            if (!k->used) continue;
            if (!all && !muskeepOld(k, now, frame)) continue;
            muskeepMove(&old, &k->dec);
            k->used = false;
            found = true;
        }
        LightLock_Unlock(&muskeepLock);
        if (!found) return closed;
        muskeepClose(&old);
        closed++;
    }
}

// Kept decoders closed (all, or those past their time), logged; how many.
static uint32_t muskeepDropLogged(bool all) {
    uint32_t n = CtrMuskeep_drop(all);
    if (n > 0) logInfo(muskeepDropLog, (unsigned long) n);
    return n;
}

// ctr_read_ahead.c's attach found no free slot (opener or decode thread): every kept decoder gives its ring back.
bool CtrMuskeep_giveRing(void) { return muskeepDropLogged(true) > 0; }

// The audio system's frame update (game thread, once a game frame): kept decoders age by game frames.
void CtrMuskeep_frame(void) {
    __atomic_store_n(&muskeepFrame, __atomic_load_n(&muskeepFrame, __ATOMIC_RELAXED) + 1u, __ATOMIC_RELAXED);
}

// flowend's open wrap, on the opener thread, at every stream open: dec's path for its close.
void CtrMuskeep_opening(CtrDecoder* dec, const char* path) {
    __atomic_store_n(&muskeepOpener, threadGetCurrent(), __ATOMIC_RELAXED);
    uint32_t i = 0; // dec's name, else a free one, else the next in turn
    while (i < MUSKEEP_NAMES && __atomic_load_n(&muskeepNameDec[i], __ATOMIC_RELAXED) != dec) i++;
    if (i == MUSKEEP_NAMES) {
        i = 0;
        while (i < MUSKEEP_NAMES && __atomic_load_n(&muskeepNameDec[i], __ATOMIC_RELAXED) != NULL) i++;
    }
    if (i == MUSKEEP_NAMES) i = muskeepNameNext++ % MUSKEEP_NAMES;
    muskeepNamePath[i] = path;
    __atomic_store_n(&muskeepNameDec[i], dec, __ATOMIC_RELEASE);
}

// flowhitch's file open (opener thread): the song's kept decoder at its start, else the file.
bool CtrMuskeep_open(CtrDecoder* dec, const char* path) {
    uint32_t age = 0, frames = 0;
    if (!CtrMuskeep_take(dec, path, &age, &frames)) {
        CtrAudioSystem_roomAheadCold(path);
        return __real_CtrDecoder_openFile(dec, path);
    }
    logInfo(muskeepTakeLog, path, (unsigned long) age, (unsigned long) frames);
    return true;
}

// The watchdog note wrap, every thread's note: the decode thread names itself at a pass; at the opener's wait a decoder
// past its time is closed (the decode thread's waits close none: it services the streams).
void CtrMuskeep_note(const char* state) {
    Thread self = threadGetCurrent();
    if (self == NULL) return;
    if (self == __atomic_load_n(&muskeepOpener, __ATOMIC_RELAXED)) {
        if (strcmp(state, muskeepWaiting) == 0) muskeepDropLogged(false);
    } else if (self != __atomic_load_n(&muskeepDecoder, __ATOMIC_RELAXED) && strcmp(state, muskeepServicing) == 0) {
        __atomic_store_n(&muskeepDecoder, self, __ATOMIC_RELAXED);
    }
}

// A stream's close. On the decode thread (finishStream) an open file decoder is kept for the path its open was given;
// on the game thread (shutdown) every kept one is closed too; the opener's (a stream stopped before it opened) closes.
void CtrMuskeep_close(CtrDecoder* dec) {
    const char* path = NULL;
    for (int i = 0; i < MUSKEEP_NAMES && path == NULL; i++) {
        if (__atomic_load_n(&muskeepNameDec[i], __ATOMIC_ACQUIRE) != dec) continue;
        path = muskeepNamePath[i];
        __atomic_store_n(&muskeepNameDec[i], NULL, __ATOMIC_RELAXED); // used once: the next open names it again
    }
    Thread self = threadGetCurrent();
    if (self != NULL && self == __atomic_load_n(&muskeepDecoder, __ATOMIC_RELAXED)) {
        if (CtrMuskeep_park(dec, path)) return;
    } else if (self != __atomic_load_n(&muskeepOpener, __ATOMIC_RELAXED)) {
        CtrMuskeep_drop(true);
    }
    CtrDecoder_close(dec);
}

#else
typedef int CtrMuskeepUnused; // builds without Tremor: nothing here
#endif
