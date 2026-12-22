// bootfast (UNDERTALE): boot-time reads moved off the game thread's path, and the story room
// shown before all its pictures are in, which cuts the boot time at a low cost.
// CMake adds this file to UNDERTALE builds only. On Old 2DS, warm boot: D took the parse from 2417 to 2050 ms,
// B the first room from 1111 to 923 ms; storyfill the first story picture from 10153 to 8603 ms (save boot 9386 to
// 8607), with the same held frames and the same pictures.
//   D  data.win's parse: the chunks it parses whole are read ahead on a thread with its own FS handle, in file order,
//      while the game thread parses (engine/src/data_win.c's UNDERTALE console hooks). Before, each chunk's read
//      waited for the previous chunk's parse; the parse is now bound by its CPU work, not the card. Old and New.
//   B  bytecode of 256 KB or more (UNDERTALE's two text tables) is kept in memory through the bytecode's move to
//      cache/bytecode.bin (z_btlentry.c's CtrCodeVerify_move), where it was read back from the card in the first room
//      0.5 s later; memreclaim frees it after its run as it did the read copy. Old only (New keeps all bytecode).
// Both only move reads: the bytes the parse and the VM get are the same bytes, and a failed or short read falls back to
// the read the boot did before.
//   storyfill (CTRPORT_STORYFILL, Old): below.
//
// Lab build word "bootfast" (CTRPORT_BOOTFAST, never a release): --ini bootfast=MASK switches B (2) and D (8), 0 by
// default; the story's fill-in, reader refusals and closes are logged; the boot trail keeps its file open.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "data_win.h"
#include "log.h"
#include "stb_ds.h"

static uint64_t bfTicks(void) {
    return svcGetSystemTick();
}

static double bfMs(uint64_t ticks) {
    return (double) ticks / (double) CPU_TICKS_PER_MSEC;
}

enum { BF_B = 2, BF_D = 8 }; // the lab mask's bits

#ifdef CTRPORT_BOOTFAST
#include <stdio.h>
#include "ctr_launch_args.h"

CtrLaunchArgs* CtrBenchIo_launch(void); // main.c

// The mask: from the launch list (a console row's --ini; main.c parses it first thing), else from settings.ini's
// "bootfast = N" line (az.py's --ini writes settings.ini, which the settings parser leaves alone), read once with the
// FS service directly (the game folder layer may be listing when this is first asked).
static int bfFileMask = -1;
int CtrBootfast_mask(void) {
    CtrLaunchArgs* a = CtrBenchIo_launch();
    for (int i = 0; a != nullptr && a->iniCount > i && LAUNCH_ARGS_INI_MAX > i; i++) {
        if (strncmp(a->ini[i], "bootfast=", 9) == 0) return atoi(a->ini[i] + 9) & 0xFF;
    }
    if (bfFileMask >= 0) return bfFileMask;
    bfFileMask = 0;
    char text[4096];
    size_t got = 0;
#ifdef CTRPORT_ROW_SETTINGS
    size_t snapshotSize = 0;
    const char* snapshot = CtrRowSettings_text(&snapshotSize);
    if (snapshot != nullptr) {
        got = snapshotSize < sizeof(text) - 1 ? snapshotSize : sizeof(text) - 1;
        memcpy(text, snapshot, got);
    } else
#endif
    {
        Handle file = 0;
        if (R_FAILED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""),
                                             fsMakePath(PATH_ASCII, "/3ds/undertale-3ds/settings.ini"), FS_OPEN_READ, 0))) {
            return 0;
        }
        u32 read = 0;
        if (R_SUCCEEDED(FSFILE_Read(file, &read, 0, text, sizeof(text) - 1))) got = read;
        FSFILE_Close(file);
    }
    text[got] = '\0';
    for (char* line = text; line != nullptr && *line != '\0';) {
        char* next = strchr(line, '\n');
        if (next != nullptr) *next++ = '\0';
        int value;
        if (sscanf(line, " bootfast = %d", &value) == 1) bfFileMask = value & 0xFF;
        line = next;
    }
    return bfFileMask;
}

// z_benchfid_window.c's settings link: 1 accepted, -1 ours with a bad value, 0 another setting.
int CtrBootfast_line(const char* line) {
    char key[64];
    int value;
    if (sscanf(line, " %63[^= ] = %d", key, &value) != 2 || strcmp(key, "bootfast") != 0) return 0;
    return 0 <= value && value <= 255 ? 1 : -1;
}

#define BF_ON(bit) ((CtrBootfast_mask() & (bit)) != 0)
#else
#define BF_ON(bit) true
#endif

#ifdef CTRPORT_STORYFILL
// ===[ storyfill: the story room's first frame only (UNDERTALE Old) ]===
//
// The boot's story room (room 1, the first time) loaded its whole tile set and the new game's in its hidden load, about
// 1.5 s on the Old 2DS before the first picture. With storyfill it loads what its first frame draws, its font pages as
// before, and leaves the rest wanted: the room fills them in while the story plays (ctr_textures.c's fillWanted, 4 ms
// a frame as in any room), ahead of the panels that draw them. Two things make that safe on the Old console:
//   - the tile reader's heap reserve is 2 MB, not 8, while the story room fills in (ctr_tile_reader.c): at 6.3 MB free
//     the 8 MB reserve refused every page read, and the fill-in read its tiles on the game thread (frames of 44-48 ms).
//     Least heap free with 2 MB: 4.8 MB (o2ds). Limit this reserve to ordinary story page reads, not battle or refill
//     reads, and check the real heap under its lock. Stop relaxing it when fill-in ends or the room is left.
//   - the page files the fill-in leaves open close one a frame once it is done (ctr_textures.c's
//     CtrBootfast_closeOneFile), not all at the room change, which held the next room's first frame for 7 vblanks.
// Only when tiles load moves: every frame draws the same pictures (Azahar, frames 2-130 of both boots, top and bottom),
// no draw reads a tile late, and the game's state is the same. The setting storyfill (z_benchfid_window.c) turns it off.
#include "ctr_textures.h"
#include <malloc.h>

extern u32 __ctru_heap_size;
void __malloc_lock(struct _reent* r);
void __malloc_unlock(struct _reent* r);
void* __real_malloc(size_t size);
void __real_free(void* ptr);

static bool bfStoryOn = true; // the setting storyfill
static bool bfStoryDone;      // the boot's story room load has been seen
static bool bfStoryActive;   // game thread only, from the load to the next room change
static bool bfReaderRelaxed; // atomic fast check; transitions to false and allocations under the newlib heap lock
static uint8_t bfReaderWarned; // under the heap lock
static bool bfCloseDone;      // the fill-in's page files are closed
static uint32_t bfClosed;
static uint32_t bfFillLast = UINT32_MAX; // the fill-in's last texture frame, UINT32_MAX while it runs; game thread

#ifdef CTRPORT_BOOTFAST
// Lab evidence: the tile reader's page reads in the story room (refused even at 2 MB, admitted only by the lowered
// reserve), each story frame's fill-in, and the closes' time.
static uint32_t bfReaderRefused, bfReaderLowered, bfReaderMinFreeKb = UINT32_MAX, bfReaderMaxWantKb; // heap lock
#define BF_FILL_FRAMES 160
static struct {
    uint32_t count;
    uint16_t frame[BF_FILL_FRAMES], fillUs10[BF_FILL_FRAMES], lookUs10[BF_FILL_FRAMES]; // tenths of a millisecond
    uint8_t tiles[BF_FILL_FRAMES];
} bfFill;
static uint64_t bfCloseNanos, bfCloseMost;

// ctr_textures.c's CtrTextures_beginFrame (lab): one frame's fill-in, kept while the story room fills in.
void CtrBootfast_fillFrame(uint32_t frame, uint64_t fillNanos, uint32_t tiles, uint64_t lookNanos) {
    if (!bfStoryActive || bfFill.count >= BF_FILL_FRAMES) return;
    uint32_t i = bfFill.count++;
    uint64_t f = fillNanos / 100000u, l = lookNanos / 100000u;
    bfFill.frame[i] = (uint16_t) frame;
    bfFill.fillUs10[i] = (uint16_t) (f > 65535u ? 65535u : f);
    bfFill.lookUs10[i] = (uint16_t) (l > 65535u ? 65535u : l);
    bfFill.tiles[i] = (uint8_t) (tiles > 255u ? 255u : tiles);
}

static void bfLabLog(void) {
    logInfo("bootfast A2: story reads refused for heap %u, admitted only by the lowered reserve %u (least heap free "
            "%u KB, largest read %u KB)\n", (unsigned) bfReaderRefused, (unsigned) bfReaderLowered,
            (unsigned) (bfReaderMinFreeKb == UINT32_MAX ? 0 : bfReaderMinFreeKb), (unsigned) bfReaderMaxWantKb);
    // One line per 8 frames: f<frame>:<fill ms>/<tiles>, then +<second look ms> when it ran.
    char line[320];
    for (uint32_t i = 0; bfFill.count > i; i += 8) {
        int at = snprintf(line, sizeof(line), "bootfast fill:");
        for (uint32_t k = i; bfFill.count > k && i + 8 > k && (int) sizeof(line) - 40 > at; k++) {
            at += snprintf(line + at, sizeof(line) - (size_t) at, " f%u:%u.%u/%u", (unsigned) bfFill.frame[k],
                           (unsigned) (bfFill.fillUs10[k] / 10), (unsigned) (bfFill.fillUs10[k] % 10), (unsigned) bfFill.tiles[k]);
            if (bfFill.lookUs10[k] > 0)
                at += snprintf(line + at, sizeof(line) - (size_t) at, "+%u.%u", (unsigned) (bfFill.lookUs10[k] / 10),
                               (unsigned) (bfFill.lookUs10[k] % 10));
        }
        logInfo("%s\n", line);
    }
    logInfo("bootfast A4: closes %.1f ms in all, most %.1f ms\n", (double) bfCloseNanos / 1e6, (double) bfCloseMost / 1e6);
}
#endif

// z_benchfid_window.c: the setting storyfill, from settings.ini or --ini.
void CtrBootfast_setStoryFill(bool on) {
    bfStoryOn = on;
}

// Revocation waits for any relaxed allocation (not an SD read) to finish. No game or worker can then take the
// reduced reserve for the next room, and the lab's reader counters are stable.
static void bfRevoke(void) {
    if (!__atomic_load_n(&bfReaderRelaxed, __ATOMIC_ACQUIRE)) return;
    __malloc_lock(_REENT);
    __atomic_store_n(&bfReaderRelaxed, false, __ATOMIC_RELEASE);
    __malloc_unlock(_REENT);
}

// ctr_textures.c's queueRead (UNDERTALE Old): the story room's reads have their own floor (CtrBootfast_readTiles).
bool CtrBootfast_readerRelaxed(void) {
    return __atomic_load_n(&bfReaderRelaxed, __ATOMIC_ACQUIRE);
}

// ctr_textures.c's fillWanted when a room's fill-in is over (and closeTurn): the story's fill-in ends with this frame.
void CtrBootfast_fillEnded(uint32_t frame) {
    if (bfStoryActive && bfFillLast == UINT32_MAX) bfFillLast = frame;
    bfRevoke();
}

// z_perfsignals.c's tile-load frames: a frame of the story's fill-in, whose tile loads are the fill-in's (expected).
bool CtrBootfast_fillInFrame(uint32_t frame) {
    return bfStoryActive && frame <= bfFillLast;
}

// At room change or reader shutdown: even an interrupted fill-in ends here.
void CtrBootfast_roomChange(void) {
    if (!bfStoryActive) return;
    bfRevoke();
    bfStoryActive = false;
    logInfo("Storyfill: %u story page files closed after the fill-in; any remaining files use the normal close path\n",
            (unsigned) bfClosed);
#ifdef CTRPORT_BOOTFAST
    bfLabLog();
#endif
}

// z_utstall.c, the room load's finish: true once, for the boot's story room load, with storyfill on.
bool CtrBootfast_storyFill(int32_t room, bool readerReady) {
    if (room != 1 || bfStoryDone) return false;
    bfStoryDone = true;
    if (!bfStoryOn) return false;
    if (!readerReady) {
        logInfo("Storyfill: EXPECTED no tile reader; normal room load\n");
        return false;
    }
    bfStoryActive = true;
    __atomic_store_n(&bfReaderRelaxed, true, __ATOMIC_RELEASE);
    logInfo("Storyfill: the story room waits for its first frame only; the rest fills in\n");
    return true;
}

// z_newgame.c: the story's load is storyfill's.
bool CtrBootfast_storyActive(void) {
    return bfStoryActive;
}

// ctr_textures.c's font pages step in the room load (and entryload's kept font tiles): 300 ms from now in the story
// room's load, as when the room load waited for the whole set, where the first frame's deadline would cut them short.
uint64_t nowNanos(void);
uint64_t CtrBootfast_fontDeadline(uint64_t deadline) {
    if (!bfStoryActive) return deadline;
    uint64_t at = nowNanos() + 300000000ull;
    return at > deadline ? at : deadline;
}

static uint32_t bfRealHeapFree(void) {
    uint32_t used = (uint32_t) mallinfo().uordblks;
    return used < __ctru_heap_size ? __ctru_heap_size - used : 0;
}

// Only ordinary page reads call this. Unlike btlentry's and flowstream's reads they have no private allocator or
// deliberately lifted mallinfo. Both game and reader threads can perform(): serialize the real heap measurement
// and the heap-only allocation against each other and all other newlib allocators. Never invoke relief or spill
// into linear memory under this lock. Return false if the normal reader path should be used.
bool CtrBootfast_readTiles(uint32_t total, uint32_t reserve, uint8_t** data) {
    if (!__atomic_load_n(&bfReaderRelaxed, __ATOMIC_ACQUIRE)) return false;
    __malloc_lock(_REENT);
    if (!__atomic_load_n(&bfReaderRelaxed, __ATOMIC_RELAXED)) {
        __malloc_unlock(_REENT);
        return false;
    }
    const uint32_t floor = 2u * 1024u * 1024u;
    uint32_t freeBytes = bfRealHeapFree();
    bool room = freeBytes >= floor && total <= freeBytes - floor;
    *data = room ? __real_malloc(total) : nullptr;
    // Include newlib's block overhead and rounding in the floor, not just the requested payload.
    if (*data != nullptr && bfRealHeapFree() < floor) {
        __real_free(*data);
        *data = nullptr;
        room = false;
    }
#ifdef CTRPORT_BOOTFAST
    if (freeBytes / 1024u < bfReaderMinFreeKb) bfReaderMinFreeKb = freeBytes / 1024u;
    if (total / 1024u > bfReaderMaxWantKb) bfReaderMaxWantKb = total / 1024u;
    if (!room) bfReaderRefused++;
    else if (*data != nullptr && (freeBytes < reserve || total > freeBytes - reserve)) bfReaderLowered++;
#else
    (void) reserve;
#endif
    uint8_t reason = *data != nullptr ? 0 : room ? 2 : 1;
    bool warn = reason != 0 && !(bfReaderWarned & reason);
    bfReaderWarned |= reason;
    __malloc_unlock(_REENT);
    if (warn)
        logInfo(room ? "Storyfill: UNEXPECTED heap allocation failed (%u KB wanted, %u KB heap free); normal tile load fallback\n"
                     : "Storyfill: EXPECTED 2 MiB heap floor (%u KB wanted, %u KB heap free); normal tile load fallback\n",
                (unsigned) (total / 1024u), (unsigned) (freeBytes / 1024u));
    return true;
}

// ctr_textures.c's CtrTextures_beginFrame, each frame with no fill-in pending: once the story room has filled in, one
// page file it left open closes a frame.
bool CtrBootfast_closeOneFile(CtrTextureCache* cache);
void CtrBootfast_closeTurn(CtrTextureCache* cache) {
    if (!bfStoryActive || bfCloseDone) return;
    CtrBootfast_fillEnded(cache->frame); // also covers a story with no fill-in pending at its first frame
#ifdef CTRPORT_BOOTFAST
    uint64_t c0 = nowNanos();
#endif
    if (!CtrBootfast_closeOneFile(cache)) {
        bfCloseDone = true;
        return;
    }
    bfClosed++;
#ifdef CTRPORT_BOOTFAST
    uint64_t took = nowNanos() - c0;
    bfCloseNanos += took;
    if (took > bfCloseMost) bfCloseMost = took;
#endif
}
#endif

// ===[ D: the parse's chunks read ahead ]===

#define BF_AHEAD_MAX 32
#define BF_AHEAD_PIECE (512u * 1024u) // one FS read at most
#define BF_AHEAD_SMALL (64u * 1024u)  // smaller neighbours are read as one run
// Measured UT needs 8.3 MiB of chunks. Leave room for the serial parser's
// sparse ROOM buffer and second CODE copy, rather than borrowing that space.
#define BF_AHEAD_BYTES (9u * 1024u * 1024u)
#define BF_PARSE_RESERVE (8u * 1024u * 1024u)

typedef struct {
    uint32_t start, length;
    uint8_t* buf;
    int done; // 0 not yet, 1 read, -1 failed (atomic: the reader stores, the parse loads)
    bool taken;
} BfChunk;

typedef struct {
    Handle file;
    Thread thread;
    BfChunk chunk[BF_AHEAD_MAX];
    int count;
    void (*freeBuf)(void*);
    uint64_t readTicks;
    uint64_t waitTicks;
    uint32_t bytes;
    uint32_t reads;
    bool stop; // atomic: parser requests cancellation; reader checks between reads
    bool readError, shortRead, runAllocFailed;
    bool lengthMismatch;
} BfAhead;

// The parse reads STRG in its first pass, ROOM as headers only, TXTR and AUDO as tables: the rest it reads whole.
static bool bfAheadWanted(const char* name) {
    static const char skip[] = "STRGROOMTXTRAUDO";
    for (const char* n = skip; *n != '\0'; n += 4) {
        if (memcmp(n, name, 4) == 0) return false;
    }
    return true;
}

static bool bfRead(BfAhead* ah, uint32_t at, uint8_t* dst, uint32_t size) {
    while (size > 0) {
        uint32_t piece = size > BF_AHEAD_PIECE ? BF_AHEAD_PIECE : size;
        u32 got = 0;
        if (__atomic_load_n(&ah->stop, __ATOMIC_ACQUIRE)) return false;
        if (R_FAILED(FSFILE_Read(ah->file, &got, at, dst, piece))) {
            ah->readError = true;
            return false;
        }
        if (got != piece) {
            ah->shortRead = true;
            return false;
        }
        ah->reads++;
        at += piece;
        dst += piece;
        size -= piece;
    }
    return true;
}

// In file order: a chunk of BF_AHEAD_SMALL or more into its own buffer; a run of smaller neighbours (only their
// 8-byte headers between them) in one read, then copied out.
static void bfAheadThread(void* arg) {
    BfAhead* ah = (BfAhead*) arg;
    uint64_t t0 = bfTicks();
    for (int i = 0; ah->count > i && !__atomic_load_n(&ah->stop, __ATOMIC_ACQUIRE);) {
        BfChunk* c = &ah->chunk[i];
        if (c->length >= BF_AHEAD_SMALL) {
            int done = bfRead(ah, c->start, c->buf, c->length) ? 1 : -1;
            ah->bytes += c->length;
            __atomic_store_n(&c->done, done, __ATOMIC_RELEASE);
            i++;
            continue;
        }
        int last = i;
        while (ah->count > last + 1 && BF_AHEAD_SMALL > ah->chunk[last + 1].length &&
               ah->chunk[last + 1].start == ah->chunk[last].start + ah->chunk[last].length + 8 &&
               ah->chunk[last + 1].start + ah->chunk[last + 1].length - c->start <= BF_AHEAD_PIECE) last++;
        uint32_t from = c->start;
        uint32_t size = ah->chunk[last].start + ah->chunk[last].length - from;
        uint8_t* run = (uint8_t*) malloc(size);
        if (run == nullptr) ah->runAllocFailed = true;
        bool ok = run != nullptr && bfRead(ah, from, run, size);
        for (int k = i; last >= k; k++) {
            BfChunk* s = &ah->chunk[k];
            if (ok) memcpy(s->buf, run + (s->start - from), s->length);
            __atomic_store_n(&s->done, ok ? 1 : -1, __ATOMIC_RELEASE);
        }
        free(run);
        ah->bytes += size;
        i = last + 1;
    }
    ah->readTicks = bfTicks() - t0;
}

// data_win.c, after the first pass: the chunks (name, data start, length) in file order. nullptr: no read-ahead, the
// parse reads every chunk itself as before.
void* CtrBootfast_aheadBegin(const char* path, const char (*names)[4], const uint32_t* starts, const uint32_t* lengths,
                             int count, void* (*allocBuf)(size_t), void (*freeBuf)(void*)) {
#ifdef CTRPORT_BOOTFAST
    int mask = CtrBootfast_mask();
    logInfo("bootfast: mask %d (B big bytecode kept %d, D parse ahead %d)\n", mask, (mask & BF_B) != 0, (mask & BF_D) != 0);
#endif
    if (!BF_ON(BF_D)) return nullptr;
    if (strncmp(path, "sdmc:", 5) == 0) path += 5;
    BfAhead* ah = (BfAhead*) calloc(1, sizeof(BfAhead));
    if (ah == nullptr) {
        logInfo("bootfast D: UNEXPECTED read-ahead context allocation failed; serial parse\n");
        return nullptr;
    }
    ah->freeBuf = freeBuf;
    uint32_t reserve = BF_PARSE_RESERVE;
    for (int i = 0; count > i; i++) {
        // ROOM's sparse read reserves its full chunk; CODE makes an owned copy.
        if (lengths[i] > reserve && (memcmp(names[i], "ROOM", 4) == 0 || memcmp(names[i], "CODE", 4) == 0))
            reserve = lengths[i];
    }
    reserve += BF_AHEAD_PIECE; // worker's coalesced-read scratch may also use linear memory
    uint32_t freeLinear = linearSpaceFree();
    uint32_t budget = freeLinear > reserve ? freeLinear - reserve : 0;
    if (budget > BF_AHEAD_BYTES) budget = BF_AHEAD_BYTES;
    for (int i = 0; count > i && BF_AHEAD_MAX > ah->count; i++) {
        if (lengths[i] == 0 || !bfAheadWanted(names[i])) continue;
        if (lengths[i] > budget) {
            logInfo("bootfast D: EXPECTED read-ahead byte budget reached; remaining chunks read serially\n");
            break;
        }
        BfChunk* c = &ah->chunk[ah->count];
        c->start = starts[i];
        c->length = lengths[i];
        c->buf = (uint8_t*) allocBuf(lengths[i]);
        if (c->buf == nullptr) {
            logInfo("bootfast D: UNEXPECTED chunk allocation failed; releasing speculative buffers for serial parse\n");
            goto fail;
        }
        budget -= lengths[i];
        ah->count++;
    }
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (ah->count == 0) goto fail;
    if (R_FAILED(FSUSER_OpenFileDirectly(&ah->file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, path),
                                         FS_OPEN_READ, 0))) {
        logInfo("bootfast D: UNEXPECTED read-ahead file open failed; serial parse\n");
        goto fail;
    }
    ah->thread = threadCreate(bfAheadThread, ah, 16 * 1024, prio > 0x18 ? prio - 1 : prio, -2, false);
    if (ah->thread != nullptr) return ah;
    logInfo("bootfast D: UNEXPECTED reader thread creation failed; serial parse\n");
fail:
    if (ah->file != 0) FSFILE_Close(ah->file);
    for (int i = 0; ah->count > i; i++) freeBuf(ah->chunk[i].buf);
    free(ah);
    return nullptr;
}

// data_win.c, pass two: the chunk's bytes read ahead (the caller owns and frees them as its own buffer), or nullptr
// for the caller to read it itself (not read ahead, asked for another length, or the read failed).
uint8_t* CtrBootfast_aheadTake(void* p, size_t start, size_t length) {
    BfAhead* ah = (BfAhead*) p;
    if (ah == nullptr) return nullptr;
    for (int i = 0; ah->count > i; i++) {
        BfChunk* c = &ah->chunk[i];
        if (c->start != start || c->taken || c->buf == nullptr) continue;
        if (c->length != length) {
            ah->lengthMismatch = true;
            return nullptr;
        }
        uint64_t t0 = bfTicks();
        int done;
        while ((done = __atomic_load_n(&c->done, __ATOMIC_ACQUIRE)) == 0) svcSleepThread(50000);
        ah->waitTicks += bfTicks() - t0;
        if (done < 0) {
            ah->freeBuf(c->buf);
            c->buf = nullptr;
            return nullptr;
        }
        c->taken = true;
        return c->buf;
    }
    return nullptr;
}

// data_win.c, after pass two: the reader is done; buffers the parse didn't take are freed.
void CtrBootfast_aheadEnd(void* p) {
    BfAhead* ah = (BfAhead*) p;
    if (ah == nullptr) return;
    __atomic_store_n(&ah->stop, true, __ATOMIC_RELEASE);
    threadJoin(ah->thread, U64_MAX);
    threadFree(ah->thread);
    FSFILE_Close(ah->file);
    int taken = 0;
    for (int i = 0; ah->count > i; i++) {
        if (ah->chunk[i].taken) taken++;
        else if (ah->chunk[i].buf != nullptr) ah->freeBuf(ah->chunk[i].buf);
    }
    if (ah->readError) logInfo("bootfast D: UNEXPECTED SD read failure; affected chunks read serially\n");
    if (ah->shortRead) logInfo("bootfast D: UNEXPECTED short SD read; affected chunks read serially\n");
    if (ah->runAllocFailed) logInfo("bootfast D: UNEXPECTED coalesced read allocation failed; affected chunks read serially\n");
    if (ah->lengthMismatch) logInfo("bootfast D: EXPECTED different requested chunk length; read serially\n");
    logInfo("Parse: %d of %d chunks read ahead (%u KB in %u reads, %.0f ms on the reader); the parse waited %.0f ms\n",
            taken, ah->count, (unsigned) (ah->bytes / 1024), (unsigned) ah->reads, bfMs(ah->readTicks), bfMs(ah->waitTicks));
    free(ah);
}

// ===[ B: big bytecode kept through the move ]===
//
// A blob this big is memreclaim's one-shot size (z_memreclaim.c MR_ONESHOT_BYTES): DataWin_loadCodeBytes would read
// it alone into a block of its own (allocCodeArena, over a quarter block), which is what B places.
#define BF_KEEP_BYTES (256u * 1024u)
#define BF_KEEP_MAX 4
#define BF_KEEP_TOTAL (2u * 1024u * 1024u)

static struct {
    int count;
    uint32_t at[BF_KEEP_MAX], length[BF_KEEP_MAX], size[BF_KEEP_MAX];
    uint8_t* bytes[BF_KEEP_MAX];
} bfKeep;

// z_btlentry.c's CtrCodeVerify_move, before the move: copies of the big blobs while the parse's buffer still holds them.
void CtrBootfast_keepBegin(const DataWin* dw) {
    bfKeep.count = 0;
    if (!BF_ON(BF_B) || dw->bytecodeBuffer == nullptr) return;
    uint32_t total = 0;
    for (uint32_t i = 0; dw->code.count > i; i++) {
        const CodeEntry* entry = &dw->code.entries[i];
        if (!entry->present || entry->bytecode == nullptr || BF_KEEP_BYTES > entry->length) continue;
        if (BF_KEEP_MAX == bfKeep.count || entry->length > BF_KEEP_TOTAL - total) {
            logInfo("bootfast B: EXPECTED kept-bytecode budget reached; other scripts read on demand\n");
            break;
        }
        uint32_t size = (entry->length + 3u) & ~3u;
        uint8_t* copy = (uint8_t*) malloc(size);
        if (copy == nullptr) {
            logInfo("bootfast B: UNEXPECTED kept-bytecode allocation failed; other scripts read on demand\n");
            break;
        }
        memcpy(copy, entry->bytecode, entry->length);
        bfKeep.at[bfKeep.count] = entry->bytecodeAbsoluteOffset;
        bfKeep.length[bfKeep.count] = entry->length;
        bfKeep.size[bfKeep.count] = size;
        bfKeep.bytes[bfKeep.count++] = copy;
        total += size;
    }
}

// After the move: each copy whose blob is its group alone (as DataWin_loadCodeBytes would have read it) and exactly
// matches the blob length becomes that blob's bytes, in a block of its own in codeArenaBlocks; the rest are freed.
void CtrBootfast_keepEnd(DataWin* dw, bool moved) {
    uint32_t placed = 0;
    int used = 0;
    for (int k = 0; bfKeep.count > k; k++) {
        DataWinCodeBlob* blob = nullptr;
        for (uint32_t b = 0; moved && dw->codeBlobs != nullptr && dw->codeBlobCount > b; b++) {
            if (dw->codeBlobs[b].absoluteOffset == bfKeep.at[k]) {
                blob = &dw->codeBlobs[b];
                break;
            }
        }
        uint32_t index = blob != nullptr ? (uint32_t) (blob - dw->codeBlobs) : 0;
        bool alone = blob != nullptr && blob->bytes == nullptr && blob->group == index && bfKeep.length[k] == blob->length &&
                     (index + 1 >= dw->codeBlobCount || dw->codeBlobs[index + 1].group != index);
        if (!alone) {
            free(bfKeep.bytes[k]);
            continue;
        }
        blob->bytes = bfKeep.bytes[k];
        arrput(dw->codeArenaBlocks, bfKeep.bytes[k]);
        dw->codeStats.residentBytes += bfKeep.size[k];
        placed += bfKeep.size[k];
        used++;
    }
    if (bfKeep.count > 0) logInfo("Bytecode: %d of %d big scripts kept from the parse (%u KB)\n", used, bfKeep.count, (unsigned) (placed / 1024));
    if (used != bfKeep.count) logInfo("bootfast B: EXPECTED move or blob placement declined; other scripts use original path\n");
    bfKeep.count = 0;
}
