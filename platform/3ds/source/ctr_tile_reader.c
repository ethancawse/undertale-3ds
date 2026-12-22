#include "ctr_tile_reader.h"

#include <3ds.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ctr_exit.h"
#include "ctr_lz.h"
#include "ctr_open_files.h"
#include "ctr_watchdog.h"
#include "gettime.h"
#if defined(CTRPORT_FLOWSTREAM_READ)
// UNDERTALE Old (z_flowstream.c): a floor refill's read of one evicted tile is admitted with the promotion reserve and
// allocated with relief off. Three calls change target only: heapFree's mallinfo, perform's header parse and malloc.
struct mallinfo CtrFlowstream_readMallinfo(void);
bool CtrFlowstream_readHeader(const uint8_t* data, size_t size, const CtrPackKey* key, uint32_t blobOffset, uint32_t blobSize,
                              CtrPackView* out);
// The file's one malloc keeps GCC's builtin malloc semantics (so perform compiles as before) and links to the hook.
extern __typeof(malloc) malloc __asm__("CtrFlowstream_readMalloc");
// fs5 rev 2: the page file the game thread's wait takes for a read it performs meanwhile (performNextOnGameFile, and
// performNext in the original) is nullptr for the refill read, before any open or read: perform then reads nothing.
// The reader thread's opens (readerFile) pass straight through. Call targets change only.
extern __typeof(CtrPack_openFile) CtrPack_openFile __asm__("CtrFlowstream_openFile");
FILE* CtrTextures_readerGameFile(uint32_t pageId) __asm__("CtrFlowstream_gameFile");
#define CTR_READ_MALLINFO CtrFlowstream_readMallinfo
#define CTR_READ_HEADER CtrFlowstream_readHeader
#define CTR_READ_MALLOC malloc
#else
#define CTR_READ_MALLINFO mallinfo
#define CTR_READ_HEADER CtrPack_parseHeader
#define CTR_READ_MALLOC malloc
#endif
#include "z_memreclaim.h" // MEMRECLAIM_SMALL_STACKS (UNDERTALE Old)
#define READER_STACK_SIZE (MEMRECLAIM_SMALL_STACKS ? 16 * 1024 : 32 * 1024)
#define DECODER_STACK_SIZE (16 * 1024)
// The tiles' bytes are only read while this much heap stays free besides
// them: the game's own allocations matter more than a quicker room entry.
#define READER_HEAP_RESERVE (8u * 1024u * 1024u)
// A whole-file read (a promotion) was admitted with its size and this reserve free (ctr_textures.c, makePromotionRoom,
// which reclaims only just enough). UNDERTALE on the Old models sets it lower (CMakeLists.txt, packed-tier fix).
#ifndef READER_PROMOTION_RESERVE
#define READER_PROMOTION_RESERVE READER_HEAP_RESERVE
#endif
// It starts if 1 MB of that has gone meanwhile (a room's first frames took that much on the Old models; roomload 6).
#define READER_WHOLE_START_RESERVE (READER_PROMOTION_RESERVE - 1024u * 1024u)

uint32_t CtrTileReader_heapReserve(void) {
    return READER_PROMOTION_RESERVE;
}
// How often a wait for a read in progress looks again.
#define WAIT_SLICE_NS 500000
// Cache files the thread keeps open while reads are queued, and files the
// game thread read from waiting for the thread to close them.
#define READER_OPEN_FILES 6
// A whole file is read this much at a time. Reads of the SD card take turns,
// so a tile the game thread reads meanwhile waits for one piece at most
// (about 12 ms on an Old 3DS) rather than for the whole file (a 1.3 MB page
// takes 250 ms there).
#define WHOLE_READ_PIECE (64u * 1024u)

extern u32 __ctru_heap_size;

typedef enum {
    READ_QUEUED,
    READ_READING,
    READ_DECODE_QUEUED,
    READ_DECODING,
    READ_FINISHED,
} ReadState;

typedef struct {
    CtrTileRead* head; // oldest first
    CtrTileRead* tail;
} ReadQueue;

struct CtrTileReader {
    Thread thread;
    Thread decoder;        // nullptr if tiles aren't decoded off the game thread
    LightLock lock;
    LightEvent wake;
    LightEvent decodeWake;
    CtrPackKey key;
    // The thread's:
    FILE* open[READER_OPEN_FILES];
    uint32_t openPages[READER_OPEN_FILES];
    uint32_t openCount;
    // Guarded by lock:
    ReadQueue reads;
    ReadQueue decodes;
    bool quit;
    FILE* toClose[READER_OPEN_FILES];
    uint32_t toCloseCount;
    // A file to write once nothing is queued (see CtrTileReader_writeFile).
    char writePath[CTR_PACK_PATH_MAX];
    uint8_t* writeData;
    size_t writeSize;
};

// ===[ Queues (the lock must be held) ]===

static void push(ReadQueue* q, CtrTileRead* read) {
    read->next = nullptr;
    if (q->tail != nullptr) q->tail->next = read;
    else q->head = read;
    q->tail = read;
}

static CtrTileRead* pop(ReadQueue* q) {
    CtrTileRead* read = q->head;
    if (read == nullptr) return nullptr;
    q->head = read->next;
    if (q->head == nullptr) q->tail = nullptr;
    read->next = nullptr;
    return read;
}

static bool removeFrom(ReadQueue* q, CtrTileRead* read) {
    CtrTileRead* prev = nullptr;
    for (CtrTileRead* r = q->head; r != nullptr; prev = r, r = r->next) {
        if (r != read) continue;
        if (prev != nullptr) prev->next = r->next;
        else q->head = r->next;
        if (q->tail == r) q->tail = prev;
        r->next = nullptr;
        return true;
    }
    return false;
}

// ===[ Writing ]===

// Writes to a temporary file renamed into place, so the file is either
// whole or as it was, even if the console is switched off meanwhile.
static void writeWhole(const char* path, const uint8_t* data, size_t size) {
    char temp[CTR_PACK_PATH_MAX + 8];
    snprintf(temp, sizeof(temp), "%s.tmp", path);
    CtrPack_makeCacheDir();
    FILE* f = fopen(temp, "wb");
    if (f == nullptr) return;
    bool ok = fwrite(data, 1, size, f) == size;
    ok = fclose(f) == 0 && ok;
    // The SD card's rename does not replace an existing file.
    if (ok) remove(path);
    if (!ok || rename(temp, path) != 0) remove(temp);
}

// Takes the file waiting to be written, if any. The lock must be held.
static uint8_t* takeWrite(CtrTileReader* reader, char* path, size_t* size) {
    uint8_t* data = reader->writeData;
    if (data == nullptr) return nullptr;
    memcpy(path, reader->writePath, sizeof(reader->writePath));
    *size = reader->writeSize;
    reader->writeData = nullptr;
    return data;
}

static uint32_t heapFree(void) {
    struct mallinfo mi = CTR_READ_MALLINFO();
    return __ctru_heap_size > (u32) mi.uordblks ? __ctru_heap_size - (u32) mi.uordblks : 0;
}

static void freeRead(CtrTileRead* read) {
    free(read->data);
    CtrPacked_free(read->packed);
    free(read);
}

// Tile row ty's run of wanted tiles with bytes (stored one after another, so one read covers it, along with any
// unwanted tiles between): its size (0: none) and its first and last tiles.
static uint32_t rowRun(const CtrTileRead* read, int32_t ty, int32_t* first, int32_t* last) {
    const CtrPageLayout* layout = &read->view.layout;
    *first = -1;
    *last = -1;
    for (int32_t tx = 0; layout->tilesX > tx; tx++) {
        int32_t i = ty * layout->tilesX + tx;
        if (!read->want[i] || read->view.tileSize[i] == 0) continue;
        if (0 > *first) *first = i;
        *last = i;
    }
    return 0 > *last ? 0 : read->view.tileOffset[*last] + read->view.tileSize[*last] - read->view.tileOffset[*first];
}

#if defined(CTRPORT_STORYFILL) && defined(CTRPORT_FLOWSTREAM_READ)
// UNDERTALE Old: the ordinary page reads since the room's read-ahead line last took them
// (CtrTileReader_takeOrdinaryCounts), by either thread: refused (no heap for the first run, before or after the open),
// cut short (only the leading rows' runs had heap), failed to allocate (heapTake refused what the test passed), read
// short (the card gave fewer bytes than taken), and the least heap free after a read's allocation (KB, 0: none).
static uint32_t ordinaryCounts[5];
enum { ORDINARY_REFUSED, ORDINARY_CUT, ORDINARY_FAILED, ORDINARY_SHORT, ORDINARY_LEAST_KB };

static void countOrdinary(int which) {
    __atomic_fetch_add(&ordinaryCounts[which], 1, __ATOMIC_RELAXED);
}

static uint32_t heapSpare(void) {
    uint32_t used = (uint32_t) mallinfo().uordblks;
    uint32_t freeBytes = __ctru_heap_size > used ? __ctru_heap_size - used : 0;
    return freeBytes > READER_PROMOTION_RESERVE ? freeBytes - READER_PROMOTION_RESERVE : 0;
}

void CtrTileReader_takeOrdinaryCounts(uint32_t counts[5]) {
    for (int i = 0; 5 > i; i++) counts[i] = __atomic_exchange_n(&ordinaryCounts[i], 0, __ATOMIC_RELAXED);
}

// A room change's read-ahead bytes (CTR_READ_ROOM_CHANGE), taken as btlentry's and flowstream's reads take theirs
// (CtrTileReader_heapTake: the promotion reserve, 4 MiB, free after them). READER_HEAP_RESERVE's 8 MiB was never free
// in play on an Old console (an 18 MB heap, 4-6 MB free at room changes), so every such read opened its page file,
// read the header and gave up, and the room load then opened the file again. When the spare heap can't take the whole
// page's runs, the leading rows' runs that fit are taken; the room load reads the rest itself. Reads made in play keep
// the stock floor (perform). Returns the bytes taken (0: none, read->data stays nullptr).
static uint32_t takeOrdinary(CtrTileRead* read, uint32_t total) {
    uint32_t spare = heapSpare();
    uint32_t take = total;
    if (take > spare) {
        take = 0;
        int32_t first, last;
        for (int32_t ty = 0; read->view.layout.tilesY > ty; ty++) {
            uint32_t run = rowRun(read, ty, &first, &last);
            if (take + run > spare) break;
            take += run;
        }
    }
    read->data = take != 0 ? CtrTileReader_heapTake(take) : nullptr;
    if (read->data == nullptr) {
        countOrdinary(take != 0 ? ORDINARY_FAILED : ORDINARY_REFUSED);
        return 0;
    }
    if (total > take) countOrdinary(ORDINARY_CUT);
    uint32_t used = (uint32_t) mallinfo().uordblks;
    uint32_t freeKb = (__ctru_heap_size > used ? __ctru_heap_size - used : 0) / 1024u;
    uint32_t least = __atomic_load_n(&ordinaryCounts[ORDINARY_LEAST_KB], __ATOMIC_RELAXED);
    while ((least == 0 || least > freeKb) &&
           !__atomic_compare_exchange_n(&ordinaryCounts[ORDINARY_LEAST_KB], &least, freeKb, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {
    }
    return take;
}
#endif

// Reads a row's run into to. An ordinary page read on UNDERTALE Old reads it in pieces (one SD request each) and stops
// before the next once it is released (abandoned): nothing will use its bytes, and the card is wanted elsewhere.
static bool readRun(CtrTileReader* reader, CtrTileRead* read, FILE* f, uint8_t* to, uint32_t size) {
#if defined(CTRPORT_STORYFILL) && defined(CTRPORT_FLOWSTREAM_READ)
    for (uint32_t done = 0; read->ordinaryPage && size > done;) {
        LightLock_Lock(&reader->lock);
        bool abandoned = read->abandoned;
        LightLock_Unlock(&reader->lock);
        uint32_t piece = size - done > WHOLE_READ_PIECE ? WHOLE_READ_PIECE : size - done;
        if (abandoned || fread(to + done, 1, piece, f) != piece) return false;
        done += piece;
        if (done == size) return true;
    }
#else
    (void) reader;
    (void) read;
#endif
    return fread(to, 1, size, f) == size;
}

const uint8_t* CtrTileReader_tileData(const CtrTileRead* read, int32_t i) {
    return read->data != nullptr ? read->data + read->tileAt[i] : CtrPacked_at(read->src, read->tileAt[i]);
}

// ===[ Reading ]===

// Reads the header from the page's open cache file f (nullptr if there is
// none), then each tile row's run of wanted tiles (they are stored one
// after another, so one read covers a run, along with any unwanted tiles
// between).
static void perform(CtrTileReader* reader, CtrTileRead* read, FILE* f) {
    read->performed = true;
    if (f == nullptr) return;
    long size = CtrPack_fileSize(f);
    if (size > 0) {
        uint8_t head[CTR_PACK_HEADER_MAX];
        size_t headSize = (size_t) size < sizeof(head) ? (size_t) size : sizeof(head);
        read->headerOk = fread(head, 1, headSize, f) == headSize &&
                         CTR_READ_HEADER(head, headSize, &reader->key, read->blobOffset, read->blobSize, &read->view) &&
                         read->view.totalSize == (uint32_t) size;
    }
    if (!read->headerOk) return;
    if (read->whole) {
        uint32_t size = read->view.totalSize;
        if (size + READER_WHOLE_START_RESERVE > CTR_PKLIN_HEAP_FREE() || (read->packed = CtrPacked_new(&read->view)) == nullptr) return;
        if (CtrPacked_read(read->packed, f, WHOLE_READ_PIECE)) {
            read->bytes = size;
        } else {
            CtrPacked_free(read->packed);
            read->packed = nullptr;
        }
        return;
    }
    const CtrPageLayout* layout = &read->view.layout;
    uint32_t total = 0;
    int32_t first, last;
    for (int32_t ty = 0; layout->tilesY > ty; ty++) total += rowRun(read, ty, &first, &last);
#ifdef CTRPORT_STORYFILL
    // Only the ordinary page queue can borrow the story room's smaller reserve. Other reads keep their own hooks.
    bool CtrBootfast_readTiles(uint32_t total, uint32_t reserve, uint8_t** data);
    uint8_t* CtrQuickAhead_payload(const CtrTileRead* read, uint32_t total); // z_btlentry.c's end
    if (total == 0) return;
    if (read->quickPayload != 0) {
        // Quick ahead's read (its own admission, under its own heap lock): not allocated for once released (abandoned
        // under this lock); released later, it is freed with its bytes by handOn as any read.
        LightLock_Lock(&reader->lock);
        bool abandoned = read->abandoned;
        LightLock_Unlock(&reader->lock);
        if (!abandoned) read->data = CtrQuickAhead_payload(read, total);
        if (read->data == nullptr) return;
    } else if (read->ordinaryPage && CtrBootfast_readTiles(total, READER_HEAP_RESERVE, &read->data)) {
        if (read->data == nullptr) return;
#ifdef CTRPORT_FLOWSTREAM_READ
    } else if (read->ordinaryPage == CTR_READ_ROOM_CHANGE) {
        if ((total = takeOrdinary(read, total)) == 0) return;
#endif
    } else
#endif
    if (total == 0 || total + READER_HEAP_RESERVE > heapFree() || (read->data = CTR_READ_MALLOC(total)) == nullptr) return;
    uint32_t at = 0;
    bool whole = true;
    for (int32_t ty = 0; layout->tilesY > ty; ty++) {
        uint32_t runSize = rowRun(read, ty, &first, &last);
        if (runSize == 0) continue;
        if (at + runSize > total) break; // the runs takeOrdinary had no heap for
        uint32_t start = read->view.tileOffset[first];
        if (fseek(f, (long) start, SEEK_SET) != 0 || !readRun(reader, read, f, read->data + at, runSize)) {
            whole = false;
            break;
        }
        for (int32_t i = first; last >= i; i++) {
            if (read->view.tileSize[i] > 0) read->tileAt[i] = at + (read->view.tileOffset[i] - start);
        }
        at += runSize;
    }
    read->bytes = at;
#if defined(CTRPORT_STORYFILL) && defined(CTRPORT_FLOWSTREAM_READ)
    if (!whole && read->ordinaryPage) {
        LightLock_Lock(&reader->lock);
        bool abandoned = read->abandoned;
        LightLock_Unlock(&reader->lock);
        if (!abandoned) countOrdinary(ORDINARY_SHORT);
    }
#else
    (void) whole;
#endif
}

static void closeFiles(CtrTileReader* reader);

// The page's cache file, from the thread's open files or opened (in place
// of the one opened first, if they are all in use or many files are open).
static FILE* readerFile(CtrTileReader* reader, uint32_t pageId) {
    for (uint32_t i = 0; reader->openCount > i; i++) {
        if (reader->openPages[i] == pageId) return reader->open[i];
    }
    bool busy = false;
    CTR_OPEN_SITE('R');
    FILE* f = CtrPack_openFile(pageId, &busy);
    if (f == nullptr && busy) {
        // Too many files open: this thread's kept-open ones go first.
        closeFiles(reader);
        f = CtrPack_openFile(pageId, nullptr);
    }
    if (f == nullptr) return nullptr;
    if (reader->openCount == READER_OPEN_FILES || (0 < reader->openCount && !CtrOpenFiles_mayKeep())) {
        CTR_TRACE_CLOSE(reader->open[0], 'R', reader->openPages[0]);
        reader->openCount--;
        memmove(&reader->open[0], &reader->open[1], reader->openCount * sizeof(reader->open[0]));
        memmove(&reader->openPages[0], &reader->openPages[1], reader->openCount * sizeof(reader->openPages[0]));
    }
    reader->open[reader->openCount] = f;
    reader->openPages[reader->openCount] = pageId;
    reader->openCount++;
    return f;
}

// The read's page file for the thread (readerFile). On UNDERTALE Old, none (nullptr: perform reads nothing) for an
// ordinary page read that has lost the heap it was queued with (ctr_textures.c's readHasHeap) by the time the thread
// takes it: nothing is free above its floor (a room change's heapTake floor, else the stock one), so its open would be
// for nothing. The story room's reads keep their own floor. Nor for one released between its pop and here (the
// room change's end, CtrTextures_roomChangeEnded): it reads nothing at all.
static FILE* readFile(CtrTileReader* reader, CtrTileRead* read) {
#if defined(CTRPORT_STORYFILL) && defined(CTRPORT_FLOWSTREAM_READ)
    bool CtrBootfast_readerRelaxed(void); // z_bootfast.c
    if (read->ordinaryPage) {
        LightLock_Lock(&reader->lock);
        bool abandoned = read->abandoned;
        LightLock_Unlock(&reader->lock);
        if (abandoned) return nullptr;
    }
    uint32_t floor = read->ordinaryPage == CTR_READ_ROOM_CHANGE ? READER_PROMOTION_RESERVE : READER_HEAP_RESERVE;
    if (read->ordinaryPage && !CtrBootfast_readerRelaxed() && floor >= heapFree()) {
        countOrdinary(ORDINARY_REFUSED);
        return nullptr;
    }
#endif
    return readerFile(reader, read->pageId);
}

// Once nothing is queued: closes the thread's files and those the game
// thread read from.
static void closeFiles(CtrTileReader* reader) {
    for (uint32_t i = 0; reader->openCount > i; i++) CTR_TRACE_CLOSE(reader->open[i], 'C', reader->openPages[i]);
    reader->openCount = 0;
    FILE* toClose[READER_OPEN_FILES];
    LightLock_Lock(&reader->lock);
    uint32_t count = reader->toCloseCount;
    memcpy(toClose, reader->toClose, count * sizeof(toClose[0]));
    reader->toCloseCount = 0;
    LightLock_Unlock(&reader->lock);
    for (uint32_t i = 0; count > i; i++) CTR_TRACE_CLOSE(toClose[i], 'C', UINT32_MAX);
}

// Whether the read has texture memory to decode into. Only the caller sets
// dst, before queueing or (with the lock held) while queued.
static bool hasDst(const CtrTileRead* read) {
    for (int32_t i = 0; CTR_PAGE_MAX_TILES > i; i++) {
        if (read->dst[i] != nullptr) return true;
    }
    return false;
}

// After reading: has the tiles decoded if there is a decoder and something
// was read, else marks the read finished. Frees it if it was released
// meanwhile.
static void handOn(CtrTileReader* reader, CtrTileRead* read, uint64_t start) {
    read->ms = (float) ((double) (nowNanos() - start) / 1e6);
    LightLock_Lock(&reader->lock);
    bool abandoned = read->abandoned;
    bool decode = !abandoned && reader->decoder != nullptr && read->headerOk && read->data != nullptr && hasDst(read);
    if (decode) push(&reader->decodes, read);
    read->state = decode ? READ_DECODE_QUEUED : READ_FINISHED;
    LightLock_Unlock(&reader->lock);
    if (abandoned) freeRead(read);
    if (decode) LightEvent_Signal(&reader->decodeWake);
}

static void shedFiles(void* owner) {
    closeFiles((CtrTileReader*) owner);
}

static void wakeReader(void* owner) {
    LightEvent_Signal(&((CtrTileReader*) owner)->wake);
}

#if defined(CTRPORT_FLOWSTREAM_READ)
static __attribute__((noipa, section(".text_storyhitch_tail"))) void closeOrReadPrivate(CtrTileReader* reader);
#endif

static void readerMain(void* arg) {
    CtrTileReader* reader = arg;
    CtrWatchdog_nameThread("tile reader");
    int keeper = CtrOpenFiles_addKeeper(shedFiles, wakeReader, reader);
    for (;;) {
        CtrWatchdog_note("waiting for work");
        LightEvent_Wait(&reader->wake);
        for (;;) {
            CtrWatchdog_note("taking a job");
            CtrOpenFiles_poll();
            LightLock_Lock(&reader->lock);
            if (reader->quit) {
                LightLock_Unlock(&reader->lock);
                CtrOpenFiles_removeKeeper(keeper);
                closeFiles(reader);
                return;
            }
            CtrTileRead* read = pop(&reader->reads);
            char path[CTR_PACK_PATH_MAX];
            size_t size = 0;
            uint8_t* data = nullptr;
            if (read != nullptr) read->state = READ_READING;
            else data = takeWrite(reader, path, &size);
            LightLock_Unlock(&reader->lock);
            if (data != nullptr) {
                CtrWatchdog_note("writing a file");
                writeWhole(path, data, size);
                free(data);
                continue;
            }
            if (read == nullptr) {
                // Closing costs about as much as opening: it waits until
                // the reading is done.
                CtrWatchdog_note("closing files");
#if defined(CTRPORT_FLOWSTREAM_READ)
                closeOrReadPrivate(reader);
#else
                closeFiles(reader);
#endif
                break;
            }

            CtrWatchdog_note("reading tiles");
            uint64_t start = nowNanos();
            perform(reader, read, readFile(reader, read));
            handOn(reader, read, start);
        }
    }
}

// ===[ Decoding ]===

// Decodes the read's wanted tiles that the caller reserved texture memory of
// the right format for. Tiles that fail their checksum are left for the game
// thread, which finds them damaged itself. Decoding into the heap instead,
// for the game thread to copy in, took about 5 MB more heap at the peak (of
// DELTARUNE Chapter 5's 44) for 15-25 ms off a room's entry, so the others
// are left compressed.
static void decode(CtrTileRead* read) {
    uint64_t start = nowNanos();
    const CtrPackView* view = &read->view;
    uint32_t texels = (uint32_t) view->layout.tileW * (uint32_t) view->layout.tileH;
    int32_t tiles = view->layout.tilesX * view->layout.tilesY;
    for (int32_t i = 0; tiles > i && CTR_PAGE_MAX_TILES > i; i++) {
        if (read->dst[i] == nullptr || !read->want[i] || read->tileAt[i] == CTR_READ_NOT_READ || view->tileSize[i] == 0) continue;
        if (__atomic_load_n(&read->cancel, __ATOMIC_ACQUIRE)) break;
        uint8_t format = view->layout.formats[i];
        uint32_t size = texels * CtrPack_texelBytes((CtrTileFormat) format);
        if (format == CTR_TILE_EMPTY || read->dstFormat[i] != format || read->dstSize[i] != size) continue;
        const uint8_t* in = CtrTileReader_tileData(read, i);
        if (!CtrPack_checkTile(in, view->tileSize[i], view->tileChecksum[i])) continue;
        read->decoded[i] = CtrLz_decompress(in, view->tileSize[i], read->dst[i], size);
        if (read->decoded[i]) read->decodedTiles++;
    }
    read->decodeMs = (float) ((double) (nowNanos() - start) / 1e6);
}

static void decoderMain(void* arg) {
    CtrTileReader* reader = arg;
    CtrWatchdog_nameThread("tile decoder");
    for (;;) {
        CtrWatchdog_note("waiting for work");
        LightEvent_Wait(&reader->decodeWake);
        CtrWatchdog_note("decoding tiles");
        for (;;) {
            LightLock_Lock(&reader->lock);
            if (reader->quit) {
                LightLock_Unlock(&reader->lock);
                return;
            }
            CtrTileRead* read = pop(&reader->decodes);
            if (read != nullptr) read->state = READ_DECODING;
            LightLock_Unlock(&reader->lock);
            if (read == nullptr) break;
            decode(read);
            // Released reads are waited for while decoding, never abandoned.
            LightLock_Lock(&reader->lock);
            read->state = READ_FINISHED;
            LightLock_Unlock(&reader->lock);
        }
    }
}

// ===[ Interface ]===

static void freeList(CtrTileRead* read) {
    while (read != nullptr) {
        CtrTileRead* next = read->next;
        freeRead(read);
        read = next;
    }
}

#ifdef ENABLE_WAD16
Result CtrPerf_checkDecoderCore(bool* isNew3ds);
Thread CtrPerf_startTileDecoder(ThreadFunc entry, void* arg, size_t stack, int priority, int core, bool detached);
#else
#define CtrPerf_checkDecoderCore APT_CheckNew3DS
#define CtrPerf_startTileDecoder threadCreate
#endif

CtrTileReader* CtrTileReader_start(const CtrPackKey* key) {
    CtrTileReader* reader = calloc(1, sizeof(CtrTileReader));
    if (reader == nullptr) return nullptr;
    reader->key = *key;
    LightLock_Init(&reader->lock);
    LightEvent_Init(&reader->wake, RESET_ONESHOT);
    LightEvent_Init(&reader->decodeWake, RESET_ONESHOT);
    // Just above the game thread, on its core: the thread mostly waits for
    // the SD card, and when a read comes back it only starts the next one.
    // Below the game thread it would wait for the game's step to finish,
    // which is the time it is meant to use.
    s32 gamePriority = 0x30;
    svcGetThreadPriority(&gamePriority, CUR_THREAD_HANDLE);
    s32 priority = gamePriority > 0x18 ? gamePriority - 1 : gamePriority;
    reader->thread = threadCreate(readerMain, reader, READER_STACK_SIZE, priority, -2, false);
    if (reader->thread == nullptr) {
        free(reader);
        return nullptr;
    }
    // The New 3DS's third core is the app's. The audio threads there run
    // above the game thread's priority (they must never be late); decoding
    // runs below them and above the background texture packer.
    bool isNew3ds = false;
    CtrPerf_checkDecoderCore(&isNew3ds);
    if (isNew3ds) {
        s32 decodePriority = gamePriority + 2 > 0x3E ? 0x3E : gamePriority + 2;
        reader->decoder = CtrPerf_startTileDecoder(decoderMain, reader, DECODER_STACK_SIZE, decodePriority, 2, false);
    }
    return reader;
}

void CtrTileReader_stop(CtrTileReader* reader) {
    if (reader == nullptr) return;
    LightLock_Lock(&reader->lock);
    reader->quit = true;
    CtrTileRead* reads = reader->reads.head;
    CtrTileRead* decodes = reader->decodes.head;
    reader->reads = (ReadQueue) { nullptr, nullptr };
    reader->decodes = (ReadQueue) { nullptr, nullptr };
    LightLock_Unlock(&reader->lock);
    freeList(reads);
    freeList(decodes);
    LightEvent_Signal(&reader->wake);
    threadJoin(reader->thread, U64_MAX);
    threadFree(reader->thread);
    if (reader->decoder != nullptr) {
        LightEvent_Signal(&reader->decodeWake);
        threadJoin(reader->decoder, U64_MAX);
        threadFree(reader->decoder);
    }
    // A file not written yet is written now.
    char path[CTR_PACK_PATH_MAX];
    size_t size = 0;
    uint8_t* data = takeWrite(reader, path, &size);
    if (data != nullptr) {
        writeWhole(path, data, size);
        free(data);
    }
    free(reader);
}

bool CtrTileReader_decodes(const CtrTileReader* reader) {
    return reader != nullptr && reader->decoder != nullptr;
}

void CtrTileReader_writeFile(CtrTileReader* reader, const char* path, uint8_t* data, size_t size) {
    LightLock_Lock(&reader->lock);
    uint8_t* replaced = reader->writeData;
    snprintf(reader->writePath, sizeof(reader->writePath), "%s", path);
    reader->writeData = data;
    reader->writeSize = size;
    LightLock_Unlock(&reader->lock);
    free(replaced);
    LightEvent_Signal(&reader->wake);
}

CtrTileRead* CtrTileReader_newRead(void) {
    CtrTileRead* read = calloc(1, sizeof(CtrTileRead));
    if (read == nullptr) return nullptr;
    for (int32_t i = 0; CTR_PAGE_MAX_TILES > i; i++) read->tileAt[i] = CTR_READ_NOT_READ;
    return read;
}

void CtrTileReader_queue(CtrTileReader* reader, CtrTileRead* read) {
    LightLock_Lock(&reader->lock);
    read->state = READ_QUEUED;
    push(&reader->reads, read);
    LightLock_Unlock(&reader->lock);
    LightEvent_Signal(&reader->wake);
}

bool CtrTileReader_queueDecode(CtrTileReader* reader, CtrTileRead* read) {
    if (reader->decoder == nullptr) return false;
    read->performed = true;
    LightLock_Lock(&reader->lock);
    read->state = READ_DECODE_QUEUED;
    push(&reader->decodes, read);
    LightLock_Unlock(&reader->lock);
    LightEvent_Signal(&reader->decodeWake);
    return true;
}

bool CtrTileReader_finished(CtrTileReader* reader, CtrTileRead* read) {
    LightLock_Lock(&reader->lock);
    bool finished = read->state == READ_FINISHED;
    LightLock_Unlock(&reader->lock);
    return finished;
}

bool CtrTileReader_addTile(CtrTileReader* reader, CtrTileRead* read, int32_t tile, uint8_t* dst, uint32_t dstSize, uint8_t dstFormat) {
    LightLock_Lock(&reader->lock);
    bool queued = read->state == READ_QUEUED;
    if (queued) {
        read->want[tile] = true;
        read->dst[tile] = dst;
        read->dstSize[tile] = dstSize;
        read->dstFormat[tile] = dstFormat;
    }
    LightLock_Unlock(&reader->lock);
    return queued;
}

bool CtrTileReader_unqueue(CtrTileReader* reader, CtrTileRead* read) {
    LightLock_Lock(&reader->lock);
    bool taken = read->state == READ_QUEUED && removeFrom(&reader->reads, read);
    // Finished as far as the caller is concerned: nothing was read.
    if (taken) read->state = READ_FINISHED;
    LightLock_Unlock(&reader->lock);
    return taken;
}

// Performs the next queued read on the calling (game) thread, if there is
// one; the thread closes the file later. Returns false if none was queued.
static bool performNext(CtrTileReader* reader) {
    LightLock_Lock(&reader->lock);
    CtrTileRead* next = reader->reads.head;
    while (next != nullptr && next->whole) next = next->next;
    if (next != nullptr) {
        removeFrom(&reader->reads, next);
        next->state = READ_READING;
    }
    LightLock_Unlock(&reader->lock);
    if (next == nullptr) return false;
    uint64_t start = nowNanos();
    CTR_OPEN_SITE('P');
    FILE* f = CtrPack_openFile(next->pageId, nullptr);
    perform(reader, next, f);
    if (f != nullptr) {
        LightLock_Lock(&reader->lock);
        bool handed = READER_OPEN_FILES > reader->toCloseCount && CtrOpenFiles_mayKeep();
        if (handed) reader->toClose[reader->toCloseCount++] = f;
        LightLock_Unlock(&reader->lock);
        if (handed) LightEvent_Signal(&reader->wake);
        else CTR_TRACE_CLOSE(f, 'P', next->pageId);
    }
    handOn(reader, next, start);
    return true;
}

double CtrTileReader_wait(CtrTileReader* reader, CtrTileRead* read) {
    uint64_t start = nowNanos();
    for (;;) {
        LightLock_Lock(&reader->lock);
        uint8_t state = read->state;
        // Not decoded yet: the caller decodes the tiles it needs itself.
        if (state == READ_DECODE_QUEUED && removeFrom(&reader->decodes, read)) state = read->state = READ_FINISHED;
        LightLock_Unlock(&reader->lock);
        if (state == READ_FINISHED) break;
        // Instead of only waiting, read the next page meanwhile: the game
        // wants the pages in the order queued, and two reads at a time
        // finish sooner than one after the other.
        if (state == READ_DECODING || !performNext(reader)) svcSleepThread(WAIT_SLICE_NS);
    }
    return (double) (nowNanos() - start) / 1e6;
}

void CtrTileReader_release(CtrTileReader* reader, CtrTileRead* read) {
    if (read == nullptr) return;
    LightLock_Lock(&reader->lock);
    if (read->state == READ_QUEUED) removeFrom(&reader->reads, read);
    if (read->state == READ_DECODE_QUEUED) removeFrom(&reader->decodes, read);
    bool reading = read->state == READ_READING;
    bool decoding = read->state == READ_DECODING;
    // Not decoded once read: the thread frees it.
    if (reading) read->abandoned = true;
    if (decoding) __atomic_store_n(&read->cancel, true, __ATOMIC_RELEASE);
    LightLock_Unlock(&reader->lock);
    if (reading) return;
    // Stopped after the tile in progress.
    while (decoding && !CtrTileReader_finished(reader, read)) svcSleepThread(WAIT_SLICE_NS);
    freeRead(read);
}

// ===[ Reads done on the game thread use its open files ]===

// Late code, the --wrap of CtrTileReader_wait (CMakeLists.txt): CtrTileReader_wait above, except that the read it
// performs meanwhile takes the page's file from the game thread's own open cache files (ctr_textures.c's cacheFile)
// instead of opening one and handing it to this thread to close once its queue drains. That is an open and a close
// fewer each time, and no file held past the read beyond the game thread's own, which count against the same limit.
#define UTSTALL8_TEXT __attribute__((noinline, section(".text.utstall8_late")))

FILE* CtrTextures_readerGameFile(uint32_t pageId);
bool CtrTextures_readerUsesGameFiles(void);
double __real_CtrTileReader_wait(CtrTileReader* reader, CtrTileRead* read);

UTSTALL8_TEXT static bool performNextOnGameFile(CtrTileReader* reader, CtrTileRead* waited) {
    LightLock_Lock(&reader->lock);
    CtrTileRead* next = reader->reads.head;
#if defined(CTRPORT_STORYFILL) && defined(CTRPORT_FLOWSTREAM_READ)
    // UNDERTALE Old: only the read waited for. Another page's, taken here, would hold the game until
    // it was read, even once the one waited for had been; the card does one request at a time, so reading two at once
    // finishes no sooner.
    while (next != nullptr && (next != waited || next->whole)) next = next->next;
#else
    (void) waited;
    while (next != nullptr && next->whole) next = next->next;
#endif
    if (next != nullptr) {
        removeFrom(&reader->reads, next);
        next->state = READ_READING;
    }
    LightLock_Unlock(&reader->lock);
    if (next == nullptr) return false;
    uint64_t start = nowNanos();
    // The file stays the game thread's: it is open for the reads it makes itself, which are made one at a time.
    // A worker fatal is displayed at the next main-side poll. This synchronous SD request delays that poll until
    // it returns. The kernel provides no timeout for this request.
    perform(reader, next, CtrTextures_readerGameFile(next->pageId));
    handOn(reader, next, start);
    return true;
}

UTSTALL8_TEXT double __wrap_CtrTileReader_wait(CtrTileReader* reader, CtrTileRead* read) {
    // Only if no texture cache started the reader (CtrTextures_init always does): the original, which stays linked.
    if (!CtrTextures_readerUsesGameFiles()) return __real_CtrTileReader_wait(reader, read);
    uint64_t start = nowNanos();
    for (;;) {
        LightLock_Lock(&reader->lock);
        uint8_t state = read->state;
        if (state == READ_DECODE_QUEUED && removeFrom(&reader->decodes, read)) state = read->state = READ_FINISHED;
        LightLock_Unlock(&reader->lock);
        if (state == READ_FINISHED) break;
        CtrExit_pollWorkerFatal();
        if (state == READ_DECODING || !performNextOnGameFile(reader, read)) svcSleepThread(WAIT_SLICE_NS);
    }
    return (double) (nowNanos() - start) / 1e6;
}

#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS)
// ===[ closehand (UNDERTALE Old): the room change's file closes go to the thread ]===
//
// After a room load the game thread closes the kept-open texture files the room no longer needs
// (CtrTextures_roomLoadedOld). The FS service does one card request at a time, so a close waits behind whatever is
// ahead of it: back from a battle into the fan room and the cooler, a song's open (its folder
// lookup on a slow card) held one close 216 ms, the battle's last frame up for that long. The thread takes the file
// as it takes those the game thread read from (performNext): it closes them once no read is queued (closeFiles), and
// waits behind the lookup instead of the game. Called by ctr_textures.c's CtrTextures_closehandFile. Late code, named
// outside .text.late.*; no strings.
__attribute__((noinline, section(".text_closehand"))) void CtrTileReader_closeOrHand(CtrTileReader* reader, FILE* f) {
    bool handed = false;
    if (reader != nullptr) {
        LightLock_Lock(&reader->lock);
        // A quitting thread has closed its list or is about to: the file would stay open.
        handed = !reader->quit && READER_OPEN_FILES > reader->toCloseCount && CtrOpenFiles_mayKeep();
        if (handed) reader->toClose[reader->toCloseCount++] = f;
        LightLock_Unlock(&reader->lock);
    }
    if (handed) LightEvent_Signal(&reader->wake);
    else CTR_TRACE_CLOSE(f, CTR_SITE_GAME, UINT32_MAX);
}
#endif

#if defined(CTRPORT_FLOWSTREAM_READ)
#include <errno.h>
#include "ctr_memory.h"

#define PRIVATE_TEXT __attribute__((noipa, section(".text_storyhitch_tail")))
#define PRIVATE_READ_CHUNK (32u * 1024u)

// The stock reader's allocation and header hooks track an active refill.
// Private staging neither sets that state nor consumes it.
extern void* privateMalloc(size_t bytes) __asm__("malloc");
extern bool CtrStoryEntry_readPrivateHeader(CtrTileRead* read, const CtrPackKey* key,
                                            const uint8_t* data, size_t size);

// Keep ordinary readers and the order of their queue intact. Both operations that
// take the mailbox and the reader lock take the reader lock first.
static LightLock privateLock __attribute__((section(".data_storyhitch"))) = 1;
static CtrTileReader* privateOwner __attribute__((section(".bss_storyhitch,\"aw\",%nobits @")));
static CtrTileRead* privateNext __attribute__((section(".bss_storyhitch,\"aw\",%nobits @")));

PRIVATE_TEXT bool CtrTileReader_queuePrivate(CtrTileReader* reader, CtrTileRead* read) {
    LightLock_Lock(&reader->lock);
    LightLock_Lock(&privateLock);
    bool idle = reader->reads.head == nullptr && reader->writeData == nullptr && !reader->quit &&
                privateNext == nullptr;
    if (idle) {
        read->privateState = CTR_PRIVATE_READ;
        read->state = READ_QUEUED;
        privateOwner = reader;
        privateNext = read;
    }
    LightLock_Unlock(&privateLock);
    LightLock_Unlock(&reader->lock);
    if (idle) LightEvent_Signal(&reader->wake);
    return idle;
}

PRIVATE_TEXT void CtrTileReader_releasePrivate(CtrTileReader* reader, CtrTileRead* read) {
    if (read == nullptr) return;
    LightLock_Lock(&reader->lock);
    LightLock_Lock(&privateLock);
    if (privateNext == read && privateOwner == reader) {
        privateNext = nullptr;
        privateOwner = nullptr;
    }
    LightLock_Unlock(&privateLock);
    bool reading = read->state == READ_READING;
    if (reading) {
        read->abandoned = true;
        __atomic_store_n(&read->cancel, true, __ATOMIC_RELEASE);
    }
    LightLock_Unlock(&reader->lock);
    if (!reading) {
        free(read->data);
        free(read);
    }
}

PRIVATE_TEXT static CtrTileRead* takePrivate(CtrTileReader* reader) {
    CtrTileRead* read = nullptr;
    LightLock_Lock(&reader->lock);
    if (reader->reads.head == nullptr && reader->writeData == nullptr && !reader->quit) {
        LightLock_Lock(&privateLock);
        if (privateOwner == reader) {
            read = privateNext;
            privateNext = nullptr;
            privateOwner = nullptr;
            read->state = READ_READING;
        }
        LightLock_Unlock(&privateLock);
    }
    LightLock_Unlock(&reader->lock);
    return read;
}

PRIVATE_TEXT static bool privateInterrupted(CtrTileReader* reader, CtrTileRead* read) {
    if (__atomic_load_n(&read->cancel, __ATOMIC_ACQUIRE)) return true;
    LightLock_Lock(&reader->lock);
    bool interrupted = reader->quit || reader->reads.head != nullptr || reader->writeData != nullptr;
    LightLock_Unlock(&reader->lock);
    return interrupted;
}

PRIVATE_TEXT static bool privateSpan(const CtrTileRead* read, int32_t row, int32_t* first, int32_t* last) {
    int32_t width = read->view.layout.tilesX;
    *first = -1;
    for (int32_t i = row * width; (row + 1) * width > i; i++) {
        if (!read->want[i] || read->view.tileSize[i] == 0) continue;
        if (*first < 0) *first = i;
        *last = i;
    }
    return *first >= 0;
}

PRIVATE_TEXT static void readPrivateTiles(CtrTileReader* reader, CtrTileRead* read, FILE* f) {
    long size = CtrPack_fileSize(f);
    if (size <= 0 || privateInterrupted(reader, read)) return;
    uint8_t head[CTR_PACK_HEADER_MAX];
    size_t headSize = (size_t) size < sizeof(head) ? (size_t) size : sizeof(head);
    read->headerOk = fread(head, 1, headSize, f) == headSize &&
        CtrStoryEntry_readPrivateHeader(read, &reader->key, head, headSize) &&
        read->view.totalSize == (uint32_t) size;
    if (!read->headerOk || privateInterrupted(reader, read)) return;

    uint32_t total = 0;
    for (int32_t row = 0; read->view.layout.tilesY > row; row++) {
        int32_t first, last;
        if (privateSpan(read, row, &first, &last))
            total += read->view.tileOffset[last] + read->view.tileSize[last] - read->view.tileOffset[first];
    }
    if (total == 0 || total > CTR_PRIVATE_MAX_BYTES) return;
    struct mallinfo mi = mallinfo();
    if ((uint64_t) (uint32_t) mi.uordblks + total + READER_PROMOTION_RESERVE > __ctru_heap_size ||
        (read->data = privateMalloc(total)) == nullptr) {
        read->privateState = CTR_PRIVATE_HEAP_REFUSED;
        return;
    }

    uint32_t at = 0;
    for (int32_t row = 0; read->view.layout.tilesY > row; row++) {
        int32_t first, last;
        if (!privateSpan(read, row, &first, &last)) continue;
        uint32_t start = read->view.tileOffset[first];
        uint32_t left = read->view.tileOffset[last] + read->view.tileSize[last] - start;
        if (privateInterrupted(reader, read) || fseek(f, (long) start, SEEK_SET) != 0) goto discard;
        uint32_t offset = at;
        while (left != 0) {
            if (privateInterrupted(reader, read)) goto discard;
            uint32_t take = left < PRIVATE_READ_CHUNK ? left : PRIVATE_READ_CHUNK;
            if (fread(read->data + at, 1, take, f) != take) goto discard;
            at += take;
            left -= take;
        }
        for (int32_t i = first; last >= i; i++) {
            if (read->view.tileSize[i] > 0) read->tileAt[i] = offset + read->view.tileOffset[i] - start;
        }
    }
    read->bytes = at;
    return;

discard:
    free(read->data);
    read->data = nullptr;
}

#ifdef CTRPORT_STORYFILL
// Quick ahead's table read (z_btlentry.c's end) from the page's cache file: the fixed header first; from it (checked:
// magic, version, key, blob, payload bound, grid) exactly the tile table it names, never a tile's bytes; then
// CtrPack_parseHeader over the two (checksum, formats, sizes adding up to the payload) and the file's size, all to
// this stack. Given up (left 2) when the reader gets other work or a read fails; a file too short for its header is a
// bad one (3).
PRIVATE_TEXT static void quickTableFrom(CtrTileReader* reader, CtrTileRead* read, Handle file) {
    u64 size = 0;
    if (R_FAILED(FSFILE_GetSize(file, &size)) || size == 0 || size > UINT32_MAX || privateInterrupted(reader, read)) return;
    uint8_t head[CTR_PACK_HEADER_MAX];
    if (CTR_PACK_FIXED_HEADER > size) {
        read->quickTable = 3;
        return;
    }
    u32 got = 0;
    if (R_FAILED(FSFILE_Read(file, &got, 0, head, CTR_PACK_FIXED_HEADER)) || got != CTR_PACK_FIXED_HEADER) return;
    read->bytes = CTR_PACK_FIXED_HEADER;
    size_t whole = CtrPack_headerBytes(head, CTR_PACK_FIXED_HEADER, &reader->key, read->blobOffset, read->blobSize);
    if (whole == 0 || whole > sizeof(head) || whole > size) {
        read->quickTable = 3;
        return;
    }
    if (privateInterrupted(reader, read)) return;
    u32 table = (u32) (whole - CTR_PACK_FIXED_HEADER);
    if (R_FAILED(FSFILE_Read(file, &got, CTR_PACK_FIXED_HEADER, head + CTR_PACK_FIXED_HEADER, table)) || got != table) return;
    read->bytes = (uint32_t) whole;
    read->quickTable = 3;
    read->headerOk = CtrPack_parseHeader(head, whole, &reader->key, read->blobOffset, read->blobSize, &read->view) &&
        read->view.totalSize == (uint32_t) size;
}

// Its close: FSFILE_Close's two steps, the FS service's Close and then the handle's release, without its early
// returns. In the pinned libctru.a (5e72cd24...), FSFILE_Close returns before svcCloseHandle when the request or the
// service fails, which would leave the handle open. Here the handle is released exactly once, whatever the Close
// gave. Returns 0 closed; 1 the request or the FS service failed, the handle released; 2 the release itself failed.
PRIVATE_TEXT static uint8_t closeQuickTable(Handle file) {
    u32* cmd = getThreadCommandBuffer();
    cmd[0] = IPC_MakeHeader(0x808, 0, 0); // FSFILE_Close's request
    Result closed = svcSendSyncRequest(file);
    if (R_SUCCEEDED(closed)) closed = (Result) cmd[1];
    if (R_FAILED(svcCloseHandle(file))) return 2;
    return R_FAILED(closed) ? 1 : 0;
}

// Its open and close, in place of closeOrReadPrivate's: through the FS service directly, so no stdio and no heap, and
// not ctr_open_files.c's tracked open (which, on a failure, asks other threads to close their kept files and waits
// for them). Tried once, and only while ctr_open_files.c's count leaves room for another kept file
// (CtrOpenFiles_mayKeep): not opened, the read is given up (left 1), nothing else asked or waited for. Only a
// successful open owns a handle. The handle is open for the two reads only, and is not in that count. A failed close
// is never put in: one the FS service refused, its handle released, is given up (2, made again); one whose handle
// wasn't released is 4 (no more table reads this arm).
PRIVATE_TEXT static void readQuickTable(CtrTileReader* reader, CtrTileRead* read) {
    char path[CTR_PACK_PATH_MAX];
    Handle file = 0;
    // quickslot: a file handed to close (CtrTileReader_takeToClose) before this read was queued is in the
    // list by its claim (both under the reader lock), but closeOrReadPrivate's closeFiles may have taken its snapshot
    // before the hand: closed here first, so the count below no longer holds it. Not when the read is already given
    // up or the reader has other work: the list is then closed at the next idle, as before.
    if (privateInterrupted(reader, read)) return;
    closeFiles(reader);
    if (privateInterrupted(reader, read) || !CtrOpenFiles_mayKeep() || !CtrPack_quickPath(read->pageId, path, sizeof(path)) ||
        R_FAILED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, path), FS_OPEN_READ, 0)))
        return;
    read->quickTable = 2;
    quickTableFrom(reader, read, file);
    uint8_t closed = closeQuickTable(file);
    if (closed != 0) {
        read->headerOk = false;
        read->quickTable = closed == 2 ? 4 : 2;
    }
}

PRIVATE_TEXT void CtrTileReader_releaseQuickTable(CtrTileReader* reader, CtrTileRead* read) {
    LightLock_Lock(&reader->lock);
    LightLock_Lock(&privateLock);
    if (privateNext == read && privateOwner == reader) {
        privateNext = nullptr;
        privateOwner = nullptr;
    }
    LightLock_Unlock(&privateLock);
    bool reading = read->state == READ_READING;
    if (reading) {
        read->abandoned = true;
        __atomic_store_n(&read->cancel, true, __ATOMIC_RELEASE);
    }
    LightLock_Unlock(&reader->lock);
    if (!reading) free(read);
}
#endif
PRIVATE_TEXT static void closeOrReadPrivate(CtrTileReader* reader) {
    closeFiles(reader);
    CtrTileRead* read = takePrivate(reader);
    if (read == nullptr) return;

    uint64_t start = nowNanos();
#ifdef CTRPORT_STORYFILL
    if (read->quickTable != 0) readQuickTable(reader, read); // its own open, never the one below
    else
#endif
    if (!privateInterrupted(reader, read)) {
        bool allowed = CtrMemory_allowRelief(false);
        CTR_OPEN_SITE('R');
        errno = 0;
        FILE* f = CtrPack_openFile(read->pageId, nullptr);
        if (f != nullptr) {
            readPrivateTiles(reader, read, f);
            CTR_TRACE_CLOSE(f, 'R', read->pageId);
        } else if (errno == ENOMEM) {
            read->privateState = CTR_PRIVATE_HEAP_REFUSED;
        }
        CtrMemory_allowRelief(allowed);
    }
    read->performed = true;
    read->ms = (float) ((double) (nowNanos() - start) / 1e6);
    LightLock_Lock(&reader->lock);
    bool abandoned = read->abandoned;
    read->state = READ_FINISHED;
    LightLock_Unlock(&reader->lock);
    if (abandoned) {
        free(read->data);
        free(read);
    }
}
#endif

// Quick ahead's heap floor (z_btlentry.c's end; UNDERTALE Old), in its late area so that no .text moves.
#if defined(CTRPORT_FLOWSTREAM_READ)
__attribute__((noinline, section(".text_quickahead"))) uint32_t CtrTileReader_wholeStartReserve(void) {
    return READER_WHOLE_START_RESERVE;
}

void* __real_malloc(size_t size);
void __real_free(void* ptr);
void __malloc_lock(struct _reent* r);
void __malloc_unlock(struct _reent* r);

// bytes from the heap only with the promotion reserve still free after them as allocated, nullptr otherwise (no
// relief, no linear memory): under newlib's malloc lock, so no other thread's allocation lands between the test and
// the allocation, and tested again after it with the chunk the allocator took (z_bootfast.c's CtrBootfast_readTiles).
// Callers (doorhold3060): btlentry's, utfade A's and storyentry's code blocks and block list, and the payloads of
// btlentry's reads (z_btlentry.c) and flowstream's refills (z_flowstream.c). Not a process-wide floor: others differ.
__attribute__((noinline, section(".text_quickahead"))) void* CtrTileReader_heapTake(uint32_t bytes) {
    __malloc_lock(_REENT);
    struct mallinfo mi = mallinfo();
    void* made = __ctru_heap_size >= (uint32_t) mi.uordblks + READER_PROMOTION_RESERVE + bytes ? __real_malloc(bytes) : nullptr;
    if (made != nullptr) {
        mi = mallinfo();
        if (__ctru_heap_size < (uint32_t) mi.uordblks + READER_PROMOTION_RESERVE) {
            __real_free(made);
            made = nullptr;
        }
    }
    __malloc_unlock(_REENT);
    return made;
}
#endif

#ifdef CTRPORT_STORYFILL
// quickslot (UNDERTALE Old): ctr_textures.c's CtrTextures_quickSlot gives the thread one
// kept-open texture file to close, as CtrTileReader_closeOrHand does, but only when the card is crowded: so there is
// no mayKeep check here, and never a close on the game thread. Not taken (no thread, a quitting one, its list full):
// false, and the caller keeps the file as it was. closeOrReadPrivate's closeFiles closes it before its next private
// read (quick ahead's table read, whose open then finds the room it was refused).
__attribute__((noinline, section(".text_quickahead"))) bool CtrTileReader_takeToClose(CtrTileReader* reader, FILE* f) {
    if (reader == nullptr) return false;
    LightLock_Lock(&reader->lock);
    // A quitting thread has closed its list or is about to: the file would stay open.
    bool taken = !reader->quit && READER_OPEN_FILES > reader->toCloseCount;
    if (taken) reader->toClose[reader->toCloseCount++] = f;
    LightLock_Unlock(&reader->lock);
    if (taken) LightEvent_Signal(&reader->wake);
    return taken;
}
#endif
