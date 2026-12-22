#include "ctr_read_ahead.h"
#include "ctr_watchdog.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void CtrExit_waitCondition(CondVar* cond, LightLock* lock);
Result CtrAudio_exitJoin(Thread thread, u64 timeout);

// Two rings: the music and a crossfade or a second track. At 512 KB each a
// ring holds 45 s of a typical Undertale track (90 kbps) and 20 s of all but
// the biggest Deltarune ones (196 kbps at the 90th percentile).
// UNDERTALE: four rings of 256 KB, the same linear memory. Its scripted scenes play three
// songs at once (the barrier: xpart_b, musicbox and xpart_back; the cast roll: xpart_b and two cast songs in their
// hand-off), and a third stream with no ring read the card on the decode thread itself: one read stalled behind the
// card for 511 ms and every stream underran (on an Old 3DS). A ring of 224 KB (below) still holds 20 s of a
// 90 kbps track.
// Each UNDERTALE slot also keeps the file's first 32 KB apart from its ring (the slot's first 32 KB; the ring is the
// other 224 KB), read when the card has nothing else to do for the rings: a song's loop rewinds there, and with the
// head held the ring reads on from its end while the decoder plays it (1.3 s at 196 kbps, 2.8 s at 90). Without it
// every loop waited for the card with only the stream's 0.37 s of PCM queued: the rewind goes below where the open
// left the file and the ring began (on an Old 3DS a 224 KB song's loop waited 750 ms and underran).
#ifdef ENABLE_WAD16
#define RA_SLOTS 4
#define RA_SLOT_BYTES (256u * 1024u)
#define RA_HEAD_BYTES (32u * 1024u)
#else
#define RA_SLOTS 2
#define RA_SLOT_BYTES (512u * 1024u)
#define RA_HEAD_BYTES 0u
#endif
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
// muskeep (z_muskeep.c): reclaim parked rings only after an actual attach miss, after the SD size query.
bool CtrMuskeep_giveRing(void);
#define RA_RETRY_SLOT(ra) do { if ((ra) == NULL) (ra) = raRetrySlot(); } while (0)
// muskeep: the files a kept decoder's detach left to this thread to close (CtrReadAhead_detachLater).
#define RA_CLOSE_LATER() raCloseLater()
#define RA_SHUTDOWN_LATER() do { LightLock_Lock(&gLock); while (raCloseLater()) {} LightLock_Unlock(&gLock); } while (0)
#define RA_PARKED(ra) ((ra)->parked)
#else
#define RA_RETRY_SLOT(ra) ((void) 0)
#define RA_CLOSE_LATER() false
#define RA_SHUTDOWN_LATER() ((void) 0)
#define RA_PARKED(ra) false
#endif
#define RA_RING_BYTES (RA_SLOT_BYTES - RA_HEAD_BYTES)
// One read of the card. Small enough not to hold it long when the game wants
// it too (texture tiles come from the SD card cache).
#define RA_CHUNK (32u * 1024u)
#define RA_STACK_SIZE (16 * 1024)

struct CtrReadAhead {
    // All fields under gLock.
    bool used;
    bool closing; // detached; the worker still owns the read or the file close
    bool inflight;
    bool failed;
    bool filled; // was read ahead as far as it goes at least once
    bool head; // buf[0, RA_HEAD_BYTES) holds the file's head (UNDERTALE)
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
    bool parked; // a kept decoder: no reads until a decoder reads from it again
#endif
    bool headMissed; // its read failed or came short: no head for this file (the stream reads on as without one)
    FILE* file;
    void* fileBuffer;
    int fd;
    uint8_t* buf; // RA_SLOT_BYTES of linear memory: the head, then the ring (file offset o at ringAt(o))
    int64_t size;
    // The ring holds the file's bytes [start, end). The decoder reads at pos;
    // bytes before pos stay until the space is needed (cheap backward seeks,
    // and a file that fits loops without touching the card). With the head
    // held, a decoder inside it reads there and the ring reads on from its end.
    int64_t start, end, pos;
    uint32_t gen; // bumped when the decoder moves outside the ring
};

static LightLock gLock;
static CondVar gWake; // work for the thread
static CondVar gData; // a read finished
static Thread gThread;
static volatile bool gQuit;
static bool gReady;
static bool gThreadWaiting;
static CtrReadAhead gSlots[RA_SLOTS];
static CtrReadAheadStats gStats;
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
// Enter and leave with gLock held; closing a kept decoder may itself detach its ring.
static CtrReadAhead* raRetrySlot(void) {
    LightLock_Unlock(&gLock);
    CtrMuskeep_giveRing();
    LightLock_Lock(&gLock);
    for (int i = 0; i < RA_SLOTS; i++) {
        if (!gSlots[i].used) return &gSlots[i];
    }
    return NULL;
}

// Files and buffers left to close (gLock). If full, the detached ring itself still owns the file.
static FILE* gLaterFile[RA_SLOTS];
static void* gLaterBuffer[RA_SLOTS];
#endif

static void resetStats(void) {
    memset(&gStats, 0, sizeof(gStats));
    gStats.lowestAheadBytes = UINT32_MAX;
}

static void wakeThread(void) {
    if (gThreadWaiting) CondVar_Signal(&gWake);
}

// Where the ring reads from: the decoder's position, or the head's end while the decoder reads the head.
static int64_t edgeOf(const CtrReadAhead* ra) {
    return RA_HEAD_BYTES > 0 && ra->head && ra->pos < (int64_t) RA_HEAD_BYTES ? (int64_t) RA_HEAD_BYTES : ra->pos;
}

static uint32_t ringAt(int64_t offset) {
    return RA_HEAD_BYTES + (uint32_t) (offset % RA_RING_BYTES);
}

static int64_t aheadOf(const CtrReadAhead* ra) {
    return ra->end - edgeOf(ra);
}

// Bytes that can be read into the ring without dropping any at or after pos.
static int64_t roomIn(const CtrReadAhead* ra) {
    return (int64_t) RA_RING_BYTES - aheadOf(ra);
}

static bool wantsRead(const CtrReadAhead* ra) {
    if (!ra->used || ra->closing || ra->failed || RA_PARKED(ra) || ra->end >= ra->size) return false;
    int64_t edge = edgeOf(ra);
    if (ra->start > edge || edge > ra->end) return false; // the decoder seeked away and hasn't read yet
    int64_t room = roomIn(ra);
    return room >= (int64_t) RA_CHUNK || ra->end + room >= ra->size;
}

// The head is read once no ring wants a read, and tried once per file.
static bool wantsHead(const CtrReadAhead* ra) {
    return RA_HEAD_BYTES > 0 && ra->used && !ra->closing && !ra->failed && !RA_PARKED(ra) &&
           !ra->head && !ra->headMissed && ra->size > 0;
}

// Takes the slot's file out and frees the slot. Under gLock.
static void releaseSlot(CtrReadAhead* ra, FILE** outFile, void** outBuffer) {
    *outFile = ra->file;
    *outBuffer = ra->fileBuffer;
    uint8_t* buf = ra->buf;
    memset(ra, 0, sizeof(*ra));
    ra->buf = buf;
    ra->fd = -1;
}

static void closeFile(FILE* file, void* buffer) {
    if (file != NULL) fclose(file);
    free(buffer);
}

#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
// Enter and leave with gLock held. Pick one close, then let the worker check required reads and the list again.
static bool raCloseLater(void) {
    FILE* file = NULL;
    void* buffer = NULL;
    for (int i = 0; i < RA_SLOTS; i++) {
        if (gLaterFile[i] == NULL && gLaterBuffer[i] == NULL) continue;
        file = gLaterFile[i];
        buffer = gLaterBuffer[i];
        gLaterFile[i] = NULL;
        gLaterBuffer[i] = NULL;
        break;
    }
    if (file == NULL && buffer == NULL) {
        for (int i = 0; i < RA_SLOTS; i++) {
            CtrReadAhead* ra = &gSlots[i];
            if (!ra->closing || ra->inflight) continue;
            releaseSlot(ra, &file, &buffer);
            break;
        }
        if (file == NULL && buffer == NULL) return false;
    }
    LightLock_Unlock(&gLock);
    closeFile(file, buffer);
    LightLock_Lock(&gLock);
    return true;
}
#endif

static void threadMain(void* arg) {
    (void) arg;
    CtrWatchdog_nameThread("stream read-ahead");
    LightLock_Lock(&gLock);
    while (!gQuit) {
        // The decoder closest to running dry goes first.
        CtrReadAhead* ra = NULL;
        for (int i = 0; i < RA_SLOTS; i++) {
            CtrReadAhead* s = &gSlots[i];
            if (wantsRead(s) && (ra == NULL || aheadOf(ra) > aheadOf(s))) ra = s;
        }
        if (ra == NULL && RA_CLOSE_LATER()) continue;
        bool headJob = false;
        for (int i = 0; ra == NULL && RA_HEAD_BYTES > 0 && i < RA_SLOTS; i++) {
            if (wantsHead(&gSlots[i])) {
                ra = &gSlots[i];
                headJob = true;
            }
        }
        if (ra == NULL) {
            gThreadWaiting = true;
            CtrWatchdog_note("waiting for work");
            CondVar_Wait(&gWake, &gLock);
            CtrWatchdog_note("taking a job");
            gThreadWaiting = false;
            continue;
        }

        int64_t offset = ra->end;
        uint32_t at = ringAt(offset);
        int64_t chunk = RA_CHUNK;
        if (headJob) {
            offset = at = 0;
            chunk = ra->size < (int64_t) RA_HEAD_BYTES ? ra->size : (int64_t) RA_HEAD_BYTES;
        } else {
            if (chunk > roomIn(ra)) chunk = roomIn(ra);
            if (chunk > ra->size - offset) chunk = ra->size - offset;
            if (chunk > (int64_t) (RA_SLOT_BYTES - at)) chunk = RA_SLOT_BYTES - at;
            // The bytes about to be overwritten leave the ring.
            if (offset + chunk - ra->start > (int64_t) RA_RING_BYTES) ra->start = offset + chunk - RA_RING_BYTES;
        }
        ra->inflight = true;
        uint32_t gen = ra->gen;
        int fd = ra->fd;
        uint8_t* dst = ra->buf + at;
        LightLock_Unlock(&gLock);

        CtrWatchdog_note("reading a stream");
        u64 t0 = svcGetSystemTick();
        ssize_t got = -1;
        if (lseek(fd, (off_t) offset, SEEK_SET) == (off_t) offset) got = read(fd, dst, (size_t) chunk);
        u64 ticks = svcGetSystemTick() - t0;

        FILE* closeMe = NULL;
        void* closeBuffer = NULL;
        CtrWatchdog_note("taking a job");
        LightLock_Lock(&gLock);
        ra->inflight = false;
        if (got > 0) gStats.bytesRead += (uint32_t) got;
        if (ticks > gStats.longestReadTicks) gStats.longestReadTicks = ticks;
        if (ra->closing) {
            releaseSlot(ra, &closeMe, &closeBuffer);
        } else if (headJob) {
            // The head is the file's whatever the decoder did meanwhile. It is optional: a failed or short read
            // drops it and leaves the ring as it was (a loop rewinds to the card, as before the head).
            if (got == chunk) ra->head = true;
            else ra->headMissed = true;
        } else if (ra->gen == gen) {
            if (got > 0) {
                ra->end += got;
                if (ra->end >= ra->size || roomIn(ra) < (int64_t) RA_CHUNK) ra->filled = true;
            } else {
                ra->failed = true;
            }
        }
        CondVar_Broadcast(&gData);
        if (closeMe != NULL || closeBuffer != NULL) {
            LightLock_Unlock(&gLock);
            closeFile(closeMe, closeBuffer);
            LightLock_Lock(&gLock);
        }
    }
    LightLock_Unlock(&gLock);
}

bool CtrReadAhead_init(int core, s32 priority) {
    if (gReady) return true;
    LightLock_Init(&gLock);
    CondVar_Init(&gWake);
    CondVar_Init(&gData);
    resetStats();
    for (int i = 0; i < RA_SLOTS; i++) {
        memset(&gSlots[i], 0, sizeof(gSlots[i]));
        gSlots[i].fd = -1;
        gSlots[i].buf = (uint8_t*) linearAlloc(RA_SLOT_BYTES);
        if (gSlots[i].buf == NULL) {
            for (int j = 0; j < i; j++) {
                linearFree(gSlots[j].buf);
                gSlots[j].buf = NULL;
            }
            return false;
        }
    }
    gQuit = false;
    gThread = threadCreate(threadMain, NULL, RA_STACK_SIZE, priority, core, false);
    if (gThread == NULL) {
        for (int i = 0; i < RA_SLOTS; i++) {
            linearFree(gSlots[i].buf);
            gSlots[i].buf = NULL;
        }
        return false;
    }
    gReady = true;
    return true;
}

void CtrReadAhead_shutdown(void) {
    if (!gReady) return;
    LightLock_Lock(&gLock);
    gQuit = true;
    CondVar_Signal(&gWake);
    LightLock_Unlock(&gLock);
    CtrAudio_exitJoin(gThread, U64_MAX);
    threadFree(gThread);
    gThread = NULL;
    RA_SHUTDOWN_LATER();
    for (int i = 0; i < RA_SLOTS; i++) {
        FILE* file = NULL;
        void* buffer = NULL;
        if (gSlots[i].used) releaseSlot(&gSlots[i], &file, &buffer);
        closeFile(file, buffer);
        linearFree(gSlots[i].buf);
        gSlots[i].buf = NULL;
    }
    gReady = false;
}

uint32_t CtrReadAhead_slotBytes(void) {
    return RA_SLOT_BYTES;
}

int CtrReadAhead_slotCount(void) {
    return RA_SLOTS;
}

CtrReadAhead* CtrReadAhead_attach(FILE* file, void* fileBuffer, long pos) {
    if (!gReady || file == NULL || pos < 0) return NULL;
    int fd = fileno(file);
    if (fd < 0) return NULL;
    off_t size = lseek(fd, 0, SEEK_END);
    if (size < 0 || pos > (long) size) return NULL;

    CtrReadAhead* ra = NULL;
    LightLock_Lock(&gLock);
    for (int i = 0; i < RA_SLOTS; i++) {
        if (!gSlots[i].used) {
            ra = &gSlots[i];
            break;
        }
    }
    RA_RETRY_SLOT(ra);
    if (ra != NULL) {
        ra->used = true;
        ra->closing = ra->inflight = ra->failed = ra->filled = false;
        ra->file = file;
        ra->fileBuffer = fileBuffer;
        ra->fd = fd;
        ra->size = (int64_t) size;
        ra->start = ra->end = ra->pos = pos;
        ra->gen++;
        wakeThread();
    }
    LightLock_Unlock(&gLock);
    return ra;
}

size_t CtrReadAhead_read(CtrReadAhead* ra, void* dst, size_t n) {
    uint8_t* out = (uint8_t*) dst;
    size_t done = 0;
    u64 waitStart = 0;
    LightLock_Lock(&gLock);
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
    if (ra->parked) {
        ra->parked = false;
        wakeThread();
    }
#endif
    while (done < n && ra->pos < ra->size) {
        if (RA_HEAD_BYTES > 0 && ra->head && ra->pos < (int64_t) RA_HEAD_BYTES) {
            // In the head (a loop's rewind): the ring reads on from the head's end meanwhile.
            if (ra->start > (int64_t) RA_HEAD_BYTES || (int64_t) RA_HEAD_BYTES > ra->end) {
                ra->start = ra->end = RA_HEAD_BYTES;
                ra->filled = false;
                ra->gen++;
                wakeThread();
            }
            size_t k = n - done;
            int64_t left = (ra->size < (int64_t) RA_HEAD_BYTES ? ra->size : (int64_t) RA_HEAD_BYTES) - ra->pos;
            if ((int64_t) k > left) k = (size_t) left;
            memcpy(out + done, ra->buf + ra->pos, k);
            ra->pos += (int64_t) k;
            done += k;
            continue;
        }
        if (ra->pos >= ra->start && ra->pos < ra->end) {
            if (ra->filled && ra->end < ra->size && (uint64_t) aheadOf(ra) < gStats.lowestAheadBytes) {
                gStats.lowestAheadBytes = (uint32_t) aheadOf(ra);
            }
            uint32_t at = ringAt(ra->pos);
            size_t k = n - done;
            if ((int64_t) k > aheadOf(ra)) k = (size_t) aheadOf(ra);
            if (k > RA_SLOT_BYTES - at) k = RA_SLOT_BYTES - at;
            memcpy(out + done, ra->buf + at, k);
            ra->pos += (int64_t) k;
            done += k;
            continue;
        }
        if (ra->failed) break;
        // Outside the ring: start it over here. At its end: wait for the read.
        if (ra->pos != ra->end || ra->pos < ra->start) {
            ra->start = ra->end = ra->pos;
            ra->filled = false;
            ra->gen++;
        }
        if (waitStart == 0) waitStart = svcGetSystemTick();
        wakeThread();
        CtrExit_waitCondition(&gData, &gLock);
    }
    if (waitStart != 0) {
        u64 waited = svcGetSystemTick() - waitStart;
        gStats.waits++;
        gStats.waitTicks += waited;
        if (waited > gStats.longestWaitTicks) gStats.longestWaitTicks = waited;
    }
    if (wantsRead(ra)) wakeThread();
    LightLock_Unlock(&gLock);
    return done;
}

bool CtrReadAhead_seek(CtrReadAhead* ra, long offset, int whence) {
    LightLock_Lock(&gLock);
    int64_t base = 0;
    if (whence == SEEK_CUR) base = ra->pos;
    else if (whence == SEEK_END) base = ra->size;
    int64_t target = base + offset;
    bool ok = target >= 0 && target <= ra->size;
    if (ok) ra->pos = target;
    LightLock_Unlock(&gLock);
    return ok;
}

long CtrReadAhead_tell(CtrReadAhead* ra) {
    LightLock_Lock(&gLock);
    long pos = (long) ra->pos;
    LightLock_Unlock(&gLock);
    return pos;
}

void CtrReadAhead_detach(CtrReadAhead* ra) {
    if (ra == NULL) return;
    FILE* file = NULL;
    void* buffer = NULL;
    LightLock_Lock(&gLock);
    if (ra->inflight) ra->closing = true;
    else releaseSlot(ra, &file, &buffer);
    LightLock_Unlock(&gLock);
    closeFile(file, buffer);
}

void CtrReadAhead_takeStats(CtrReadAheadStats* out) {
    if (!gReady) {
        memset(out, 0, sizeof(*out));
        out->lowestAheadBytes = UINT32_MAX;
        return;
    }
    LightLock_Lock(&gLock);
    *out = gStats;
    resetStats();
    LightLock_Unlock(&gLock);
}

#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
#include "ctr_place.h"
// castnext (ctr_castnext.inc): whether a ring is free, read under the rings' lock. The decode
// thread asks before a ring-less stream's late attach, so a try that finds none costs no file-size query.
__attribute__((noinline)) UT_COLD_TEXT(castnext) bool CtrReadAhead_anyFree(void) {
    bool any = false;
    LightLock_Lock(&gLock);
    for (int i = 0; gReady && RA_SLOTS > i; i++) any |= !gSlots[i].used;
    LightLock_Unlock(&gLock);
    return any;
}

__attribute__((noinline, noipa, optimize("Os"), section(".text_sansmusic")))
bool CtrReadAhead_isPrimed(const CtrReadAhead* ring) {
    if (ring == NULL) return false;
    extern __typeof__(gLock) ringLock __asm__("gLock");
    LightLock_Lock(&ringLock);
    int64_t edge = edgeOf(ring);
    bool ready = ring->used && !ring->closing && !ring->failed && ring->filled &&
                 ring->start <= edge && edge < ring->end &&
                 (ring->end == ring->size || ring->end - edge > RA_RING_BYTES - RA_CHUNK);
    LightLock_Unlock(&ringLock);
    return ready;
}

// musopen (z_musopen.c): CtrReadAhead_attach for a file whose opener still holds the bytes [pos, pos + seedLen) at
// seed (NULL when seedLen is 0): the ring starts with them instead of reading them again. The size is asked of the
// card here, as CtrReadAhead_attach asks it. The descriptor is the caller's (the FILE's own reads go through it, so
// fileno names none).
__attribute__((noinline))
CtrReadAhead* CtrReadAhead_attachSeeded(FILE* file, void* fileBuffer, int fd, long pos, const void* seed, long seedLen) {
    if (!gReady || file == NULL || fd < 0 || pos < 0) return NULL;
    off_t size = lseek(fd, 0, SEEK_END);
    if (size < 0 || pos > (long) size) return NULL;
    uint32_t at = ringAt(pos);
    // At most to the file's end and to the ring's end (the thread reads the rest).
    if (seedLen > (long) size - pos) seedLen = (long) size - pos;
    if (seedLen > (long) (RA_SLOT_BYTES - at)) seedLen = (long) (RA_SLOT_BYTES - at);
    if (seed == NULL || seedLen < 0) seedLen = 0;
    CtrReadAhead* ra = NULL;
    LightLock_Lock(&gLock);
    for (int i = 0; RA_SLOTS > i; i++) {
        if (!gSlots[i].used) {
            ra = &gSlots[i];
            break;
        }
    }
    RA_RETRY_SLOT(ra);
    if (ra != NULL) {
        ra->used = true;
        ra->closing = ra->inflight = ra->failed = false;
        ra->file = file;
        ra->fileBuffer = fileBuffer;
        ra->fd = fd;
        ra->size = (int64_t) size;
        ra->start = ra->pos = pos;
        ra->end = (int64_t) pos + seedLen;
        if (seedLen > 0) memcpy(ra->buf + at, seed, (size_t) seedLen);
        // As the thread's own read would leave it.
        ra->filled = ra->end >= ra->size || (int64_t) RA_RING_BYTES - (ra->end - ra->pos) < (int64_t) RA_CHUNK;
        ra->gen++;
        wakeThread();
    }
    LightLock_Unlock(&gLock);
    return ra;
}

// muskeep (z_muskeep.c): whether a ring's required read failed (a kept decoder on it is never taken).
bool CtrReadAhead_failed(const CtrReadAhead* ring) {
    LightLock_Lock(&gLock);
    bool failed = ring->failed;
    LightLock_Unlock(&gLock);
    return failed;
}

void CtrReadAhead_park(CtrReadAhead* ra) {
    LightLock_Lock(&gLock);
    ra->parked = true;
    LightLock_Unlock(&gLock);
}

// An idle ring frees now if the deferred list can own its file. Otherwise keep ownership in the detached slot
// until the worker takes the file. A read in flight also retains its slot until it stops writing into it.
void CtrReadAhead_detachLater(CtrReadAhead* ra) {
    if (ra == NULL) return;
    LightLock_Lock(&gLock);
    ra->closing = true;
    if (!ra->inflight) {
        for (int i = 0; i < RA_SLOTS; i++) {
            if (gLaterFile[i] != NULL || gLaterBuffer[i] != NULL) continue;
            releaseSlot(ra, &gLaterFile[i], &gLaterBuffer[i]);
            break;
        }
        wakeThread();
    }
    LightLock_Unlock(&gLock);
}
#endif
