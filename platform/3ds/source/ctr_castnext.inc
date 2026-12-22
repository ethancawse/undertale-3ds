// castnext: in the true ending's cast roll on an Old 3DS, one song ran into the next for a moment, and later the music
// had a short gap. Included at ctr_audio_system.c's end, UNDERTALE with Tremor.
// Two links, neither of which changes what the game reads or what any stream plays.
//
// (1) The roll's next song named to flowend's first spare. The roll plays seven songs, one per room, each at its room's
// start, and each room lasts as many frames as its song lasts. Every song after the first opens ahead from flowend's
// number guess (the song before it, number + 1), so its play takes the spare in no time and it starts on its room's
// first frame, as on PC. The guess is made from the file the opener opened last, at the first quiet second after it.
// On an Old 3DS the first song's take was followed, 284 ms later, by the restart of a song from the
// last fight that the game keeps looping at a volume of about 5.6e-17 (its object outlives the fight, and it restarts
// the song when it finds it stopped). That open became the last one, its name has no number, so no guess was made, and
// the second song opened cold at its play (220.2 ms). It started that late, so it ended that late, 0.17-0.24 s into the
// third song (which starts by its room's frame count). Here, at the opener's waits, once flowend's own guess for the
// last open has run, the newest playing roll song names the song after it, the first through the sixth: the highest roll song
// a playing stream context's sound names (the roll only goes forward), read under the contexts' locks, so one play's
// fields; when the sixth and seventh overlap the seventh is the newest and nothing is asked. Outside the roll no lock
// is taken: the game thread counts each roll song it asks for (castnextPublish, at startStream's publish, under that
// context's lock: an atomic add, release), and the opener looks under the locks only while that count differs from
// the one it noted when the contexts last held nothing to ask after (no roll song asked for or playing, or only the
// seventh: while one of the first six still sounds beside it, the count is left unnoted, so when the seventh stops
// first the opener asks after the sixth). The count is the one word both threads touch outside the locks; what the contexts hold is read under them
// only. Every lock is tried, never waited on: if one is busy, those taken are dropped and the next wait
// tries again, so the opener never holds one context's lock while another's holder runs, and no play is held up by
// it. Flowend's wait opens the song at its quiet second, as it opens its own guesses, and the play takes it. Asked
// once per song and play: the song's hash and the asking play's voice serial are kept in castnext's own state, so a
// new play of the same song asks again (a spare dropped since, say for open files, is opened anew), and a failed or
// dropped ask is not retried within one play.
// A first spare that holds or wants that song is kept; one for another file is replaced (closed if open): in the roll
// no other song plays, and an unused guess from before it is kept 120 s, which would hold off the ask (on Azahar,
// the last song's open named the title song from the stream table, so every ask waited). The replace
// is decided under every stream context's lock with no play waiting: a play published before it takes
// its spare first, one published after it opens its own file. Loadclass's first-song spare is the other spare. This
// link runs after every other note link.
// A wrong name costs one open in a quiet second and plays nothing: the spare reaches only a play of its exact path.
//
// (2) A stream that started with no free read-ahead ring takes one when one frees. Two rings serve every stream
// (ctr_read_ahead.c); a stream that finds both taken at its start reads its file on the decode thread, so a slow card
// read (a save, or the card itself) stalls that thread and every stream's queue with it. In the same session the third
// song started while the second still played (it held one ring) and the looping silent song held the other, so it
// read directly; the second song's ring was free 0.24 s later and stayed free for the 150 s the third played. 120 s
// into it both queues ran dry at once (o3ds, 3872.30 s: two underruns, the decode thread 61.5% busy in that window).
// Now a ring-less stream's read tries to attach a ring each time its position crosses a 16384-frame mark (0.37 s at
// 44.1 kHz): CtrDecoder_startReadAhead, as the stream's open does, from the FILE's position (ftell), on the decode
// thread that owns the decoder while the stream plays, between two reads. The ring reads the same file bytes, so the
// decode, the samples and every position are the same; only who reads the card changes. A try is made only while a
// ring is free, asked under the rings' own lock (CtrReadAhead_anyFree, castnext's code at ctr_read_ahead.c's end), so
// no try costs a file-size query while every ring is held; a ring taken between that check and the attach costs one
// (utpolish's CtrReadAhead_attachLate puts the descriptor back). Logged once per take.
//
// Flowend's statics and the file's own functions are reached through address words and assembler names (soulahead's
// and samestart's pattern): a new C reference reorders the file's late code. Placed per model (ctr_place.h): the code
// is an appended late section (.text_castnext) on both models (UNDERTALE Old by a named capacity override), with the
// ring check from ctr_read_ahead.c; its one string Old's AAC text (.aacout.text.castnext). Its state, 16 B, is a late
// static (.bss_castnext, appended last before the ballast's, so no other late static moves).
// The roll's songs are named by the FNV-1a hashes of their file names before the extension (RoomPlan_fnv1a, as
// flowend's and loadclass's tables). Their names differ only in the last character, one digit higher each time, and
// each hash is the one before minus the FNV prime (all seven checked), so the first one's hash names them all.
#if defined(ENABLE_WAD16)
#ifdef CTRPORT_HAVE_TREMOR
#include "ctr_place.h"
#define CASTNEXT_CODE __attribute__((noinline, noipa, optimize("Os"))) UT_COLD_TEXT(castnext)
#ifndef CASTNEXT_ADDR // (a host test supplies its own)
#define CASTNEXT_ADDR(type, name) ({ type* at_; __asm__ volatile("ldr %0, 1f\n\tb 2f\n1:\t.word " #name "\n2:" : "=r"(at_) : : "memory"); at_; })
#endif
#define CASTNEXT_FIRST 0xD1C9C77Au // the roll's first song (loadclass's LOADCLASS_CAST1)
#define CASTNEXT_STEP 0x01000193u // the FNV prime: one roll song's hash minus the next one's
#define CASTNEXT_SONGS 7
#define CASTNEXT_RING_SHIFT 14 // a ring-less stream tries for a ring each 2^14 frames

#ifndef CASTNEXT_BSS // (a host test supplies its own)
#define CASTNEXT_BSS __attribute__((section(".bss_castnext,\"aw\",%nobits @")))
#endif
static struct {
    uint32_t plays; // roll songs the game thread asked for: its atomic add (release), the opener's load (acquire)
    uint32_t seen;  // opener: plays when the contexts last held nothing to ask after
    uint32_t ask[2]; // opener: the last ask, the song's hash and the asking play's voice serial
} castnext CASTNEXT_BSS;

static const char castnextRingLog[] UT_COLD_TEXT_CONST(castnext) = "Audio: stream '%s' took a free read-ahead ring %.1f s in\n";

int32_t castnextReadNext(CtrDecoder* dec, int16_t* out, uint32_t maxFrames) __asm__("slRead"); // the read chain's next
void castnextPost(CtrAudioSystem* ca, const char* fmt, ...) __asm__("postMessage"); // decode thread -> update()

// The FNV-1a hash of a path's last part before its extension; *base and *len get that part.
CASTNEXT_CODE static uint32_t castnextName(const char* path, const char** base, size_t* len) {
    const char* b = strrchr(path, '/');
    b = b != NULL ? b + 1 : path;
    const char* dot = strrchr(b, '.');
    *base = b;
    *len = dot != NULL ? (size_t) (dot - b) : strlen(b);
    return RoomPlan_fnv1a((const uint8_t*) b, *len);
}

// Opener thread: tries every stream context's lock, in index order, waiting on none: 1 with all of them held, 0 with
// none (one was busy; those taken are dropped). The game thread publishes a play under its context's lock (startStream)
// and no other thread holds two of them, so while this thread holds them all no play is published and the contexts'
// fields are one moment's; and as it never waits holding one, it never holds a lock while another's holder runs.
CASTNEXT_CODE static int castnextLock(CtrAudioSystem* ca) {
    for (int i = 0; STREAM_CONTEXTS > i; i++) {
        if (LightLock_TryLock(&ca->streams[i].lock) != 0) {
            while (i-- > 0) LightLock_Unlock(&ca->streams[i].lock);
            return 0;
        }
    }
    return 1;
}
CASTNEXT_CODE static void castnextUnlock(CtrAudioSystem* ca) {
    for (int i = 0; STREAM_CONTEXTS > i; i++) LightLock_Unlock(&ca->streams[i].lock);
}

// The roll song (0 the first .. 6 the seventh) a sound's name is, or -1. Read under the context's lock.
CASTNEXT_CODE static int castnextSong(const char* name) {
    const char* base;
    size_t len;
    uint32_t k = CASTNEXT_FIRST - castnextName(name, &base, &len);
    return k % CASTNEXT_STEP == 0 && k / CASTNEXT_STEP < CASTNEXT_SONGS ? (int) (k / CASTNEXT_STEP) : -1;
}

// Game thread, at startStream's publish (GOM_PUBLISH, ctr_audio_utaudio.h), with the context's lock held: a roll song's
// play is counted for the opener's first look, then gomusic's publish runs (it lets the lock go). The lock is the
// context's first field. gomRequested is called in C: a static function, kept by its one C call, now this one.
CASTNEXT_CODE void castnextPublish(LightLock* lock) {
    _Static_assert(offsetof(StreamContext, lock) == 0, "castnext: a context's lock is its first field");
    if (castnextSong(((const StreamContext*) lock)->name) >= 0) __atomic_fetch_add(&castnext.plays, 1, __ATOMIC_RELEASE);
    gomRequested(lock);
}

// Opener thread, at a wait of the spares' owner, after every other note link: (1) in the header.
CASTNEXT_CODE static void castnextStep(CtrAudioSystem* ca) {
    uint8_t* state = CASTNEXT_ADDR(uint8_t, flowendAheadState); // 0 none, 1 path wanted, 2 open
    const char* last = CASTNEXT_ADDR(const char, flowendLastPath);
    if (*CASTNEXT_ADDR(uint8_t, flowendGuessDue) != 0 || last[0] == 0) return;
    DataWin* dw = ca->base.audioGroups != NULL ? ca->base.audioGroups[0] : NULL;
    if (dw == NULL) return;
    // The newest roll song a stream plays: the highest of the roll's songs a playing context's sound names (the roll
    // only goes forward, so when two overlap the later one is the newer), with its play's voice serial (startStream
    // sets the context's owner under its lock, after the voice's serial). Looked for only while the game has asked for
    // a roll song since the contexts last held nothing to ask after; read under the contexts' locks.
    uint32_t plays = __atomic_load_n(&castnext.plays, __ATOMIC_ACQUIRE);
    if (plays == castnext.seen) return; // outside the roll: no lock taken
    if (!castnextLock(ca)) return; // a lock busy: the next wait looks again
    uint32_t ask[2] = {0, 0}; // the song wanted, the play asking
    int top = -1, pending = 0; // pending: a roll song still opening, or one of the first six still sounding
    for (int i = 0; STREAM_CONTEXTS > i; i++) {
        const StreamContext* s = &ca->streams[i];
        int r = s->stopRequested ? -1 : castnextSong(s->name);
        if (r < 0) continue;
        if (s->state == CTX_OPEN_REQUESTED || s->state == CTX_OPENING) pending = 1; // not playing yet: look again
        if ((s->state == CTX_PLAYING || s->state == CTX_DRAINING) && CASTNEXT_SONGS - 1 > r) pending = 1; // sounding: look again
        if ((s->state != CTX_PLAYING && s->state != CTX_DRAINING) || r <= top) continue;
        top = r;
        ask[1] = s->owner >= 0 && VOICE_COUNT > s->owner ? ca->voices[s->owner].serial : 0;
    }
    castnextUnlock(ca);
    if (top < 0 || top >= CASTNEXT_SONGS - 1) { // no roll song playing, or the last one
        if (!pending) castnext.seen = plays; // nothing to ask after until the game asks for another (not while the
        // seventh plays beside the sixth: the seventh can stop first, and the sixth then names it again)
        return;
    }
    uint32_t want = CASTNEXT_FIRST - (uint32_t) (top + 1) * CASTNEXT_STEP;
    ask[0] = want;
    char* held = CASTNEXT_ADDR(char, flowendAheadPath);
    if (!memcmp(castnext.ask, ask, sizeof(ask))) return; // asked once per song and play
    const char* base;
    size_t len;
    if (*state != 0 && castnextName(held, &base, &len) == want) return; // that song wanted or open (flowend's guess)
    // The song's file, in the folder and with the extension of the file opened last (the game's music files sit
    // together, as flowend's song table and soulahead also assume).
    for (uint32_t i = 0; dw->sond.count > i; i++) {
        const char* file = dw->sond.sounds[i].file;
        const char* fb;
        size_t fl;
        if (file == NULL || castnextName(file, &fb, &fl) != want) continue;
        castnextName(last, &base, &len);
        char path[FLOWEND_AHEAD_PATH];
        int n = snprintf(path, sizeof(path), CASTNEXT_ADDR(const char, flowendSongName), (int) (base - last), last, (int) fl, fb, base + len);
        if (n <= 0 || n >= (int) sizeof(path)) return;
        // The replace, ordered against the game's plays: under every context's lock, only while no play waits, so a
        // play published before it takes the spare first (the opener's next open), and one published after finds the
        // spare already renamed and opens its file itself.
        if (!castnextLock(ca)) return; // a lock busy: the next wait tries again
        uint8_t was = *state;
        for (int c = 0; STREAM_CONTEXTS > c; c++) {
            if (ca->streams[c].state == CTX_OPEN_REQUESTED) was = 3;
        }
        if (was != 3) {
            memcpy(held, path, (size_t) n + 1);
            memcpy(castnext.ask, ask, sizeof(ask));
            *state = 1; // flowend's wait opens it at a quiet second
        }
        castnextUnlock(ca);
        if (was == 2) CtrDecoder_close(CASTNEXT_ADDR(CtrDecoder, flowendAhead)); // another file's unused spare
        return;
    }
}

// Opener thread, at each note (flowend's wrap calls it first, FLOWHITCH_NOTE_NEXT): the rest of the chain (bootahead's
// link first), then this link's step at the spares' owner's waits.
CASTNEXT_CODE void CtrAudioSystem_chainNoteCastnext(const char* state) {
    CtrAudioSystem_chainNoteBootahead(state);
    CtrAudioSystem* ca = *CASTNEXT_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca != NULL && ca->opener != NULL && threadGetCurrent() == ca->opener && !ca->openerQuit &&
        *CASTNEXT_ADDR(CtrAudioSystem*, flowendAheadOwner) == ca && strcmp(state, CASTNEXT_ADDR(const char, flowendWaiting)) == 0)
        castnextStep(ca);
}

// Decode thread, after a read that crossed a mark: (2) in the header. Decoders of no playing stream context are left
// alone (the loader's decodes, the spares, a stream still opening).
CASTNEXT_CODE static void castnextRing(CtrDecoder* dec) {
    CtrAudioSystem* ca = *CASTNEXT_ADDR(CtrAudioSystem*, gShutdownTarget);
    if (ca == NULL) return;
    uintptr_t off = (uintptr_t) dec - (uintptr_t) &ca->streams[0].decoder;
    if (off % sizeof(StreamContext) != 0 || off / sizeof(StreamContext) >= STREAM_CONTEXTS) return;
    StreamContext* s = &ca->streams[off / sizeof(StreamContext)];
    if (s->state != CTX_PLAYING || s->path == NULL) return;
    if (!CtrReadAhead_anyFree() || !CtrDecoder_startReadAhead(dec)) return; // a free ring, under the rings' lock
    castnextPost(ca, castnextRingLog, s->name, dec->sampleRate != 0 ? (double) dec->positionFrames / dec->sampleRate : 0.0);
}

// The stream layer's read (utaDecRead's UTA_PHYS_READ, ctr_audio_utaudio.h): the chain's read, then (2).
CASTNEXT_CODE int32_t castnextRead(CtrDecoder* dec, int16_t* out, uint32_t maxFrames) {
    uint64_t before = dec->positionFrames;
    int32_t got = castnextReadNext(dec, out, maxFrames);
    if (got > 0 && dec->readAhead == NULL && dec->file != NULL && dec->kind == CTR_DECODER_VORBIS &&
        ((before ^ dec->positionFrames) >> CASTNEXT_RING_SHIFT) != 0)
        castnextRing(dec);
    return got;
}
#endif // CTRPORT_HAVE_TREMOR
#endif // ENABLE_WAD16
