// btlentry (UNDERTALE Old): a battle's planned tiles are read during the encounter animation, before the room change.
//
// Battle screen entrance lag on the Old models. When a battle starts, the screen goes black and the
// soul blinks and flies to the FIGHT button (about 31 frames); then the game goes to the battle room, and on the 64 MB Old
// models the room change frame loads the battle group's whole tile set (z_utstall.c item 5) and its code: 0.5-1.15 s at
// the first fight of each group on an Old 3DS XL (Asgore 1153 ms, Mettaton 922 ms, Mad Dummy 805 ms), with the soul frozen
// on screen. Nearly all of it is tiles from the SD card, one page at a time on the game thread (10-110 ms a page), and
// the tile reader's read-ahead brought nothing ("read ahead 0 KB"): its reads want 8 MiB of heap free besides their
// bytes, and the Old heap has 6-7 MB free in play.
//
// So, once a frame in the overworld (from RoomLoad_collect's chain, as flowstream: utflPkCollect -> here -> flowstream),
// while an obj_battler or obj_battleblcon exists (the battle's start; neither reads anything here), the plan scene of
// global.battlegroup (the one the battle room's load will take) is walked in order, and its missing tiles are read on
// the reader thread, a page's missing planned tiles in one read (its header once, neighbouring tiles in one run) and
// three reads at a time (on different pages), admitted as flowstream's refill reads are (the promotion reserve, 4 MiB
// on UT Old, plus its bytes; heap relief off). A read whose bytes are in is installed tile by tile in later frames
// (CtrTextures_btlentryInstall: installTile, one tile's check, unpack and flush, 3-4 ms on the Old models), one a frame
// and more only while the frame's installs stay within BT_INSTALL_MS (by the costliest tile so far), each tile only if
// the texture budget and the linear floor leave room for it. A read is released once its last
// tile is done. A page not loaded from yet this session takes its grid and tile table
// from the read's header, as its first load would (setLayout, applyView). The room change releases whatever is still
// in flight or not installed yet (releaseReads, which frees nothing installed), and the room load then finds the
// installed tiles resident and skips them, and reads the rest itself.
//
// The installs run in CtrTextures_beginFrame, before main.c takes the frame's start time, so a frame with installs
// starts (as the bench counts starts) that much after its slot, and the start interval into it is longer by the same
// (measured: one ~42 ms interval in the encounter room = 33.3 ms and two 3-4 ms installs of two reads,
// every frame still shown on time). BT_INSTALL_MS keeps a frame's installs within those two (which held on
// all three Old models), so the interval stays under ~42 ms; the log line gives the most install time one frame took.
//
// The collector installs nothing now. On an Old 2DS those installs held 4
// encounter frames (a frame's start late by them, its image a vblank late), so every finished read
// waits in its slot and CtrBtHand_roomLoad installs it at the battle room's load, in the hidden transition (a tile
// without room is left to the room load). The two paragraphs above describe the encounter installs this replaced;
// CtrStoryEntry_flight installs in the encounter again, in its one timed pass a frame.
//
// Optional all the way: the game thread never does a read of ours (a wait for one of its own reads that
// takes ours from the queue gets no file, as flowstream's refill); the tile's texture is allocated here without
// evicting anything and counted as a read's reserved tile, so installTile allocates nothing; and the read record
// and a learned tile table are allocated with heap relief off.
//
// The pool (rounds 4 and 2b; Asgore: the cache is full at the encounter, 26.0 of 26.0 MB): a tile without room is read
// too while the pool covers it and the tiles already taken on it, for CtrStoryEntry_makeRoom to make room for: in a
// story battle's flight, else in the room load's hidden transition. The pool is counted once, at the encounter's first
// armed frame, up to BT_POOL_ENOUGH: the bytes of the tiles last drawn before it that neither the battle's planned set
// nor the room the encounter starts in may use (btRoomUses: wanted, in its plan scene, CtrUtstall_activeScene, or among
// the tiles it drew on its last visits' entries). The plan scene is the room's whole set (tools/roomplan/build_plan.py
// whole_set: every frame of each sprite the records drew from, the room's backgrounds, tiles and placed objects' sprites,
// and the sprites of objects created in recorded play). A room with no plan scene, a scene without tiles (5 UT rooms
// have code only) or one cut at ROOMPLAN_TILES_MAX has no such proof: its pool is empty.
//
// The battle's code (about 95-120 ms of the hold is otherwise spent in the room load's bytecode reads,
// z_roomload.c rlReadCode, 8.5 ms a read on the Old models): while armed, the plan scene's code entries (the list the
// room load reads, RoomPlan_roomCode) whose group isn't in memory are read on the reader too, in file order, one read
// at a time of up to BT_CODE_SPANS runs (neighbouring groups with at most BT_CODE_GAP bytes between them in one run)
// and BT_CODE_BYTES. The read is a tile read with no cache page (pageId BT_CODE_PAGE): the reader's own file for it is
// the bytecode cache file (DataWin_moveBytecodeToFile's path, kept by its wrap), its "header" is that file's header,
// checked, and its "tiles" are the runs, in a one-column grid set up before it is queued; it is admitted and allocated
// as the tile reads are. Once its bytes are in, each of its groups not in memory meanwhile gets its code memory as the
// lazy path would give it (data_win.c allocCodeArena's 32 KB blocks and sizes; heap relief off, the promotion reserve
// left free) and its bytes, and its blobs point there: what DataWin_loadCodeBytes and
// rlReadCode do, on the game thread, with the same bytes from the same file. A group refused memory, a read refused
// or emptied (the game thread's wait gets no file for it), and whatever the room change finds still in flight
// are left to the room load's own reads, as before.
//
// Textures and code loads only: no game state, script, timing the game sees or RNG changes; every tile is the same
// texels and every group the same bytes whenever it loads. Late code and statics only (late_reserve.ld, last).
#include <3ds.h>
#include <errno.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(ENABLE_WAD16) && defined(CTRPORT_FLOWSTREAM_READ)
#include "collision.h"
#include "ctr_frame_pacer.h"
#include "ctr_textures.h"
#include "ctr_tile_reader.h"
#ifdef CTRPORT_K6_TRACE
extern uint64_t CtrK6Trace_now(void);
extern void CtrK6Trace_event(char kind, uint64_t start, uint32_t arg);
#endif
#include "log.h"
#include "roomplan_format.h"
#include "runner.h"
#include "stb_ds.h"
#ifdef CTRPORT_FIGHTLOAD
#include "ctr_fightload.h"
#endif

// Late code, every function here (no noinline: GCC may inline a static into its callers, all of them in this section;
// that keeps btlentry inside its fixed 7,428 B slot, late_reserve.ld).
#ifdef CTRPORT_BTLENTRY_DIAG
#define BT_TEXT __attribute__((section(".text.btlentry_diag"))) // LAB ONLY: the diag's hooks outgrow the slot; .text takes it
#else
#define BT_TEXT __attribute__((section(".text.btlentry_late")))
#endif
#define BT_CONST __attribute__((aligned(4), section(".rodata.btlentry_in_text")))
#define BT_BSS __attribute__((section(".bss.btlentry_late")))
#define BT_READS 3u // in flight, on different pages
#define BT_READ_TILES 16u             // a read's tiles at most
#define BT_READ_BYTES (160u * 1024u)  // and their compressed bytes, where the page's tile table is known
#ifdef CTRPORT_BTLENTRY_FAULT
#define BT_INSTALL_MS 0u // LAB ONLY: one tile a frame, so every read's installs cross frames
#define ST_INSTALL_MS BT_INSTALL_MS
#else
#define BT_INSTALL_MS 8u // game-thread install time a frame: one tile, then another only if it fits within this
#define ST_INSTALL_MS 12u // game-thread time a frame for a story battle's flight installs (CtrStoryEntry_flight)
#endif
#define BT_FLOOR (3u * 1024u * 1024u + 256u * 1024u) // flowstream's linear floor and spare
#define BT_LIFT (8u * 1024u * 1024u)                 // ctr_tile_reader.c's READER_HEAP_RESERVE
#define BT_KEY_MASK 0x07FFFFFFu
#define BT_POOL_ENOUGH (4u * 1024u * 1024u) // the most the victim pool is counted to (Asgore evicts at most 2.7 MB)
#define BT_CODE_PAGE 0xFFFFu        // a code read's pageId: no cache page has it
#define BT_CODE_SPANS 16u           // a code read's runs at most
#define BT_CODE_BYTES (64u * 1024u) // and its bytes (z_roomload.c's ROOMLOAD_SPAN_BYTES)
#define BT_CODE_GAP 256u            // bytes between groups one run reads over (ROOMLOAD_GAP_BYTES)
#define BT_CODE_HEADER 20u          // data_win.c's CodeCacheHeader: magic, version, base, size, checksum
#define BT_CODE_MAGIC 0x31434244u   // its CODE_CACHE_MAGIC
#define BT_ARENA_BLOCK (32u * 1024u) // its CODE_ARENA_BLOCK
#define BT_LIST_ROOM 16u            // block list entries added when it is full
#ifdef CTRPORT_BTLENTRY_DIAG
#define BTD(...) __VA_ARGS__ // LAB ONLY (btlentry heap proof): see the end of this file
// Out of line, in .text: never inlined into the late code, so the diag twins fit btlentry's slot too.
#define BTD_TEXT __attribute__((noinline))
static BTD_TEXT void btdMark(const char* what);
static BTD_TEXT void btdQueued(uint32_t k);
static BTD_TEXT uint32_t btdFault(uint32_t k, uint32_t kind);
static BTD_TEXT bool btdFile(uint32_t pageId);
static BTD_TEXT void btdMain(const CtrTileRead* read);
static BTD_TEXT bool btdHold(void);
#else
#define BTD(...)
#endif

void __real_CtrFlowstream_collect(CtrTextureCache* cache, bool drop);
void __wrap_CtrFlowstream_collect(CtrTextureCache* cache, bool drop);
bool __real_CtrFlowstream_readHeader(const uint8_t* data, size_t size, const CtrPackKey* key, uint32_t blobOffset, uint32_t blobSize,
                                     CtrPackView* out);
bool __wrap_CtrFlowstream_readHeader(const uint8_t* data, size_t size, const CtrPackKey* key, uint32_t blobOffset, uint32_t blobSize,
                                     CtrPackView* out);
struct mallinfo __real_CtrFlowstream_readMallinfo(void);
struct mallinfo __wrap_CtrFlowstream_readMallinfo(void);
void* __real_CtrFlowstream_readMalloc(size_t size);
void* __wrap_CtrFlowstream_readMalloc(size_t size);
FILE* __real_CtrFlowstream_gameFile(uint32_t pageId);
FILE* __wrap_CtrFlowstream_gameFile(uint32_t pageId);
FILE* __real_CtrFlowstream_openFile(uint32_t pageId, bool* busy);
FILE* __wrap_CtrFlowstream_openFile(uint32_t pageId, bool* busy);
const uint8_t* RoomPlan_utstallPlan(const CtrTextureCache* cache);
const uint8_t* CtrUtstall_activeScene(const CtrTextureCache* cache); // z_utstall.c: the plan scene this room visit loaded
int32_t RoomPlan_utstallGroup(Runner* runner);
bool CtrTextures_btlentryInstall(CtrTextureCache* cache, CtrPage* page, int32_t t); // ctr_textures.c's end
bool CtrMemory_allowRelief(bool allow);
bool __real_DataWin_moveBytecodeToFile(DataWin* dw, const char* cachePath);
bool __wrap_DataWin_moveBytecodeToFile(DataWin* dw, const char* cachePath);
void CtrOpenFiles_beginCacheOpen(void);
void CtrOpenFiles_endCacheOpen(void);
bool CtrOpenFiles_missing(int err);
extern u32 __ctru_heap_size;

static BT_BSS struct {
    const DataWin* objectsOf;     // the data.win the object indices are for
    int32_t objects[2];           // obj_battler, obj_battleblcon (or -1)
    CtrTileRead* volatile performing; // a read of ours, on the reader between its header and its allocation
    const DataWin* codeOf;        // the data.win whose bytecode moved to the file at codePath
    char codePath[84];            // the path is 43 characters; a longer one turns code reads off (84: bt stays 512 B)
    const DataWin* namesOf;       // the data.win the name indices are for (btNames)
    int16_t flier, story, early, storyRoom; // the flying soul, the story battle's starters (object, or -1); its room
    // From here on, a room visit's (cleared at a room change):
    const CtrTextureCache* cache; // the cache and its room visit
    uint32_t roomStart;
    const uint8_t* scene;         // the battle group's plan scene, once a battle starts
    int32_t group;
    uint32_t frames, installed, missing, untabled; // frames armed, tiles installed; at the first look: missing, on pages with no tile table
    uint32_t reads, installTicks, maxTicks, tileTicks; // reads queued; install time in all, in the costliest frame, of the costliest tile
    CtrTileRead* volatile read[BT_READS]; // the reads in flight, each set before it is queued; their pages
    uint32_t page[BT_READS];
    uint16_t next[BT_READS];              // the next tile of the read to install
    bool dropped[BT_READS];               // a tile of the read was not installed
    uint32_t encounter;                   // the encounter's first frame
    uint32_t pool, poolTaken;             // the pool at the encounter (btPool); the bytes of no-room tiles read on it
    CtrTileRead* volatile codeRead;       // the code read in flight: its groups in dstSize[], each one's run in dstFormat[]
    uint32_t codeGroups, codeAt;          // its groups; where in the bytecode the next one starts looking (UINT32_MAX: done)
    uint32_t codeReads, codePlaced, codeBytes, codeLeft; // code reads queued; groups placed and their bytes; not placed
} bt;

static const char btObject0[] BT_CONST = "obj_battler";
static const char btObject1[] BT_CONST = "obj_battleblcon";
static const char btLog[] BT_CONST =
    "Battle entry (btlentry): group %ld: %u of %u missing planned tiles read ahead in %u frames (%u untabled), "
    "%u reads; installs %.1f ms, %.1f ms most a frame; code %u groups (%u KB) placed from %u reads, %u not placed\n";

static BT_TEXT bool btStarting(Runner* runner) {
    const DataWin* dw = runner->dataWin;
    if (bt.objectsOf != dw) {
        bt.objectsOf = dw;
        bt.objects[0] = bt.objects[1] = -1;
        for (uint32_t i = 0; dw->objt.count > i; i++) {
            const char* name = dw->objt.objects[i].name;
            if (name == nullptr) continue;
            if (strcmp(name, btObject0) == 0) bt.objects[0] = (int32_t) i;
            if (strcmp(name, btObject1) == 0) bt.objects[1] = (int32_t) i;
        }
    }
    for (uint32_t k = 0; 2 > k; k++) {
        int32_t o = bt.objects[k];
        if (0 <= o && runner->instancesByExactObject != nullptr && arrlen(runner->instancesByExactObject[o]) > 0) return true;
    }
    return false;
}

static inline __attribute__((always_inline)) const uint8_t* btFindScene(const uint8_t* plan, int32_t group) {
    RoomPlanHeader h;
    memcpy(&h, plan, sizeof(h));
    size_t at = sizeof(h);
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        RoomPlanScene scene;
        memcpy(&scene, plan + at, sizeof(scene));
        if (scene.sub != ROOMPLAN_NO_SUB && (int32_t) scene.sub == group) return plan + at;
        at += RoomPlan_sceneSize(&scene);
    }
    return nullptr;
}

static BT_TEXT const uint8_t* btScene(const uint8_t* plan, int32_t group) {
    return btFindScene(plan, group);
}

// Texture memory for the tile, and linear memory above flowstream's floor and spare after it, with nothing evicted.
// A tile's texture bytes (what btRoomFor makes room for and btReserve checks the texture against).
static __attribute__((noinline)) BT_TEXT uint32_t btTileBytes(const CtrPage* page, const CtrTile* tile) {
    return (uint32_t) page->tileW * (uint32_t) page->tileH * CtrPack_texelBytes((CtrTileFormat) tile->format);
}

static BT_TEXT bool btRoomFor(const CtrTextureCache* cache, const CtrPage* page, const CtrTile* tile) {
    uint32_t bytes = btTileBytes(page, tile);
    uint32_t linear = linearSpaceFree();
    return cache->residentBytes + bytes <= cache->budgetBytes && linear >= BT_FLOOR && linear - BT_FLOOR >= bytes;
}

// Whether the tile (page << 8 | tile) is in the plan scene's tiles.
static BT_TEXT bool btPlanned(const uint8_t* scene, uint32_t key) {
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    for (uint32_t i = 0; s.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, scene + sizeof(s) + (size_t) i * 4u, 4);
        if ((entry & BT_KEY_MASK) == key) return true;
    }
    return false;
}

// Whether the tile may be needed by the room the encounter starts in (rev 2): wanted by it, in its plan scene, or among
// the tiles its last visits drew on entry.
static BT_TEXT bool btRoomUses(const CtrTextureCache* cache, const uint8_t* room, const CtrTile* tile, uint32_t key) {
    if (tile->wanted || btPlanned(room, key)) return true;
    int32_t r = cache->runner->currentRoomIndex;
    if (0 > r || (uint32_t) r >= cache->roomCount) return true;
    const uint32_t* drew = cache->roomTiles[r];
    for (ptrdiff_t i = 0; arrlen(drew) > i; i++) {
        if ((drew[i] & BT_KEY_MASK) == key) return true;
    }
    return false;
}

// The plan scene that proves what the room the encounter starts in may use (nullptr: none does).
static BT_TEXT const uint8_t* btRoomProof(const CtrTextureCache* cache) {
    const uint8_t* room = CtrUtstall_activeScene(cache);
    if (room == nullptr) return nullptr;
    RoomPlanScene s;
    memcpy(&s, room, sizeof(s));
    return s.tileCount == 0 || s.tileCount >= ROOMPLAN_TILES_MAX ? nullptr : room;
}

// The pool: the bytes of the tiles last drawn before the encounter, outside the battle's planned set and the room's
// (btRoomUses), counted up to BT_POOL_ENOUGH.
static BT_TEXT uint32_t btPool(CtrTextureCache* cache) {
    const uint8_t* room = btRoomProof(cache);
    uint32_t sum = 0;
    for (uint32_t p = 0; room != nullptr && cache->pageCount > p; p++) {
        CtrPage* each = &cache->pages[p];
        if (each->residentTiles == 0) continue;
        for (int32_t i = 0; each->tilesX * each->tilesY > i; i++) {
            CtrTile* other = &each->tiles[i];
            uint32_t key = p << 8 | (uint32_t) i;
            if (!other->valid || other->lastUsedFrame >= bt.encounter || btPlanned(bt.scene, key) || btRoomUses(cache, room, other, key))
                continue;
            if ((sum += other->tex.size) >= BT_POOL_ENOUGH) return sum;
        }
    }
    return sum;
}

// Room for the tile, or a pool that still covers it after the no-room tiles already read on it.
static BT_TEXT bool btFits(const CtrTextureCache* cache, const CtrPage* page, const CtrTile* tile) {
    if (btRoomFor(cache, page, tile)) return true;
    uint32_t bytes = btTileBytes(page, tile);
    return bt.pool > 0 && bytes > 0 && bt.pool >= bt.poolTaken && bt.pool - bt.poolTaken >= bytes;
}

// Whether the heap keeps the promotion reserve free after bytes more.
static BT_TEXT bool btHeapFor(uint32_t bytes) {
    struct mallinfo mi = mallinfo();
    return __ctru_heap_size >= (uint32_t) mi.uordblks + CtrTileReader_heapReserve() + bytes;
}

// A read record, allocated with heap relief off.
static BT_TEXT CtrTileRead* btNewRead(void) {
    bool allowed = CtrMemory_allowRelief(false);
    CtrTileRead* read = CtrTileReader_newRead();
    CtrMemory_allowRelief(allowed);
    return read;
}

// ---- The battle's code.

// The bytecode file's path, for the reader's own handle on it (the game thread's, dw->bytecodeFile, is its own).
// The function at this file's end is called by its link name only: a call GCC sees into it makes GCC place this
// wrap after the file's other late code, moving per-frame functions.
bool cvMoveViaLink(DataWin* dw, const char* cachePath) __asm__("CtrCodeVerify_move");
BT_TEXT bool __wrap_DataWin_moveBytecodeToFile(DataWin* dw, const char* cachePath) {
    bool moved = cvMoveViaLink(dw, cachePath);
    bt.codeOf = nullptr;
    if (moved && sizeof(bt.codePath) > strlen(cachePath)) {
        strcpy(bt.codePath, cachePath);
        bt.codeOf = dw;
    }
    return moved;
}

// As ctr_texture_pack.c's CtrPack_openFile, for the bytecode file: on the reader only. The mode is late rodata (a
// literal would go to the merged strings of .rodata and move what follows).
static const char btRead[] BT_CONST = "rb";
static BT_TEXT FILE* btOpenCode(bool* busy) {
    CtrOpenFiles_beginCacheOpen();
    errno = 0;
    FILE* f = fopen(bt.codePath, btRead);
    if (busy != nullptr) *busy = f == nullptr && !CtrOpenFiles_missing(errno);
    CtrOpenFiles_endCacheOpen();
    if (f != nullptr) setvbuf(f, nullptr, _IONBF, 0);
    return f;
}

// The blob starting at offset (z_roomload.c's rlBlobOf), and a group's end (by its first blob, rlGroupEnd).
static BT_TEXT uint32_t btBlobOf(const DataWin* dw, uint32_t offset) {
    uint32_t low = 0, high = dw->codeBlobCount;
    while (high > low) {
        uint32_t mid = low + (high - low) / 2u;
        if (offset > dw->codeBlobs[mid].absoluteOffset) low = mid + 1u;
        else high = mid;
    }
    return low;
}

static BT_TEXT uint32_t btGroupEnd(const DataWin* dw, uint32_t first) {
    uint32_t end = 0;
    for (uint32_t b = first; dw->codeBlobCount > b && dw->codeBlobs[b].group == first; b++) {
        uint32_t blobEnd = dw->codeBlobs[b].absoluteOffset + dw->codeBlobs[b].length;
        if (blobEnd > end) end = blobEnd;
    }
    return end;
}

// The first group in file order, starting at from or later, of the plan scene's code entries not in memory (the
// first blob's index), or UINT32_MAX. missing, if not nullptr: all of them counted, wherever they start.
static BT_TEXT uint32_t btNextGroup(const DataWin* dw, const uint8_t* scene, uint32_t from, uint32_t* missing) {
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    const uint8_t* codes = scene + sizeof(s) + (size_t) s.tileCount * 4u + (((size_t) s.tileCount + 3u) & ~(size_t) 3u);
    uint32_t best = UINT32_MAX, bestAt = UINT32_MAX;
    for (uint32_t i = 0; s.codeCount > i; i++) {
        uint16_t index;
        memcpy(&index, codes + (size_t) i * 2u, 2);
        if (index >= dw->code.count) continue;
        const CodeEntry* code = &dw->code.entries[index];
        if (!code->present || code->bytecode != nullptr) continue;
        uint32_t b = btBlobOf(dw, code->bytecodeAbsoluteOffset);
        if (b >= dw->codeBlobCount || dw->codeBlobs[b].absoluteOffset != code->bytecodeAbsoluteOffset || dw->codeBlobs[b].bytes != nullptr)
            continue;
        uint32_t g = dw->codeBlobs[b].group;
        uint32_t at = dw->codeBlobs[g].absoluteOffset;
        if (missing != nullptr) (*missing)++;
        if (at >= from && bestAt > at) best = g, bestAt = at;
    }
    return best;
}

// Queues the next code read, if none is in flight and the heap leaves the promotion reserve after its most bytes.
static BT_TEXT void btQueueCode(CtrTextureCache* cache) {
    DataWin* dw = cache->dataWin;
    if (bt.codeRead != nullptr || bt.codeAt == UINT32_MAX || bt.codeOf != dw || dw->bytecodeFile == nullptr || dw->codeBlobs == nullptr)
        return;
    uint32_t g = btNextGroup(dw, bt.scene, bt.codeAt, nullptr);
    if (g == UINT32_MAX) {
        bt.codeAt = UINT32_MAX;
        return;
    }
    CtrTileRead* read = btHeapFor(BT_CODE_BYTES) ? btNewRead() : nullptr;
    if (read == nullptr) return;
    // The runs, as a page of one column: run r is tile r, at its offset in the file.
    uint32_t base = (uint32_t) dw->bytecodeBufferBase;
    uint32_t groups = 0, total = 0, row = 0, runStart = 0, runEnd = 0;
    while (g != UINT32_MAX && CTR_PAGE_MAX_TILES > groups) {
        uint32_t start = dw->codeBlobs[g].absoluteOffset, end = btGroupEnd(dw, g);
        bool join = groups > 0 && runEnd + BT_CODE_GAP >= start;
        uint32_t add = end - (join ? runEnd : start);
        if (total + add > BT_CODE_BYTES || (!join && groups > 0 && row + 1u == BT_CODE_SPANS)) break;
        total += add;
        if (!join && groups > 0) row++;
        if (!join) runStart = start;
        runEnd = end;
        read->want[row] = true;
        read->view.tileOffset[row] = BT_CODE_HEADER + runStart - base;
        read->view.tileSize[row] = runEnd - runStart;
        read->dstSize[groups] = g; // dst stays nullptr: nothing is decoded
        read->dstFormat[groups++] = (uint8_t) row;
        g = btNextGroup(dw, bt.scene, end, nullptr);
    }
    bt.codeAt = groups > 0 ? runEnd : dw->codeBlobs[g].absoluteOffset + 1u; // a group alone over BT_CODE_BYTES is left
    if (groups == 0) {
        CtrTileReader_release(cache->reader, read);
        return;
    }
    read->view.layout.tilesX = 1;
    read->view.layout.tilesY = (int32_t) row + 1;
    read->view.totalSize = BT_CODE_HEADER + dw->codeStats.totalBytes;
    read->pageId = BT_CODE_PAGE;
    bt.codeGroups = groups;
    bt.codeRead = read;
    bt.codeReads++;
    BTD(btdQueued(BT_READS));
    CtrTileReader_queue(cache->reader, read);
}

// Room in the code block list for one more block (arrput's part of allocCodeArena), admitted as the blocks are: a full
// list is moved to a new copy with BT_LIST_ROOM entries more, and the old one (arrput's, maybe linear memory) freed.
static BT_TEXT bool btListRoom(DataWin* dw) {
    stbds_array_header* old = dw->codeArenaBlocks != nullptr ? stbds_header(dw->codeArenaBlocks) : nullptr;
    if (old != nullptr && old->capacity > old->length) return true;
    size_t capacity = (old != nullptr ? old->length : 0) + BT_LIST_ROOM;
    uint32_t bytes = (uint32_t) (sizeof(*old) + capacity * sizeof(uint8_t*));
    stbds_array_header* list = (void*) CtrQuickAhead_block(bytes);
    if (list == nullptr) return false;
    if (old == nullptr) {
        *list = (stbds_array_header) {0};
    } else {
        memcpy(list, old, sizeof(*old) + old->length * sizeof(uint8_t*));
        free(old);
    }
    CtrQuickAhead_list(list, bytes);
    list->capacity = capacity;
    dw->codeArenaBlocks = (uint8_t**) (list + 1);
    return true;
}

// Code memory for a group of size bytes, as data_win.c's allocCodeArena gives it, but only with the promotion reserve
// still free after it (while quick ahead places: its own floor and budget), and with heap relief off; nullptr otherwise.
static BT_TEXT uint8_t* btArena(DataWin* dw, uint32_t size) {
    size = (size + 3u) & ~3u;
    bool own = size > BT_ARENA_BLOCK / 4u;
    uint32_t take = own ? size : size > dw->codeArenaLeft ? BT_ARENA_BLOCK : 0;
    if (take > 0) {
        uint8_t* block = btListRoom(dw) ? CtrQuickAhead_block(take) : nullptr;
        if (block == nullptr) return nullptr;
        dw->codeArenaBlocks[stbds_header(dw->codeArenaBlocks)->length++] = block;
        dw->codeStats.residentBytes += take;
        if (own) return block;
        dw->codeArena = block;
        dw->codeArenaLeft = BT_ARENA_BLOCK;
    }
    uint8_t* at = dw->codeArena;
    if (!CtrQuickAhead_place(at, size, take)) return nullptr;
    dw->codeArena += size;
    dw->codeArenaLeft -= size;
    return at;
}

// The one code placer. A finished code read's groups (bt.codeGroups) still not in memory get their memory and bytes
// (rlPlace and rlReadCode's copy, a group at a time), then the read is released. A full block list is given room
// (btListRoom): it once refused the groups, which were then read again on the game thread (doorhold3060's R56 east door;
// 22 of 68 battle entries, opusaudit-loading). The caller has tested that the read is finished and its own to place, and
// limits the time if it must: the ticks it took are returned, for the caller's slice.
static BT_TEXT uint32_t btPlaceCode(CtrTextureCache* cache, CtrTileRead* read) {
    uint64_t start = svcGetSystemTick();
    DataWin* dw = cache->dataWin;
    DataWinCodeBlob* blobs = dw->codeBlobs;
    uint32_t base = (uint32_t) dw->bytecodeBufferBase;
    BTD(uint32_t left = bt.codeLeft;)
    bool allowed = CtrMemory_allowRelief(false);
    for (uint32_t i = 0; bt.codeGroups > i; i++) {
        uint32_t g = read->dstSize[i], row = read->dstFormat[i];
        if (blobs[g].bytes != nullptr) continue; // run meanwhile, so read by the lazy path
        uint32_t from = blobs[g].absoluteOffset, end = btGroupEnd(dw, g);
        uint8_t* at = read->headerOk && read->data != nullptr && read->tileAt[row] != CTR_READ_NOT_READ BTD(&& !btdFault(BT_READS, 3))
                          ? btArena(dw, end - from)
                          : nullptr;
        if (at == nullptr) {
            bt.codeLeft++;
            continue;
        }
        memcpy(at, read->data + read->tileAt[row] + (BT_CODE_HEADER + from - base - read->view.tileOffset[row]), end - from);
        for (uint32_t b = g; dw->codeBlobCount > b && blobs[b].group == g; b++) blobs[b].bytes = at + (blobs[b].absoluteOffset - from);
        bt.codePlaced++;
        bt.codeBytes += end - from;
    }
    CtrMemory_allowRelief(allowed);
    BTD(if (read->data == nullptr || bt.codeLeft != left) btdFault(BT_READS, read->data == nullptr ? 4 : 5);)
    CtrTileReader_release(cache->reader, read);
    bt.codeRead = nullptr;
    return (uint32_t) (svcGetSystemTick() - start);
}

// The game thread's file for a read of ours that its wait took from the queue (performNextOnGameFile's gameFile, the
// original wait's openFile): none, so it reads nothing and is dropped, as flowstream's refill (fsStolen). One read a
// page, so the page's read is ours.
static BT_TEXT bool btStolen(uint32_t pageId) {
    if (threadGetCurrent() != nullptr || bt.cache == nullptr || pageId >= bt.cache->pageCount) return false;
    for (uint32_t k = 0; BT_READS > k; k++) {
        if (bt.read[k] != nullptr && bt.page[k] == pageId && bt.cache->pages[pageId].read == bt.read[k]) return BTD(btdFault(k, 6),) true;
    }
    return false;
}

BT_TEXT FILE* __wrap_CtrFlowstream_gameFile(uint32_t pageId) {
    if (pageId == BT_CODE_PAGE) return BTD(btdFault(BT_READS, 6),) nullptr;
    return btStolen(pageId) BTD(|| btdFile(pageId)) ? nullptr : __real_CtrFlowstream_gameFile(pageId);
}

// A code read's file is the bytecode file, opened by the reader only (none on the game thread, as btStolen).
BT_TEXT FILE* __wrap_CtrFlowstream_openFile(uint32_t pageId, bool* busy) {
    if (pageId == BT_CODE_PAGE) return threadGetCurrent() == nullptr ? (BTD(btdFault(BT_READS, 6),) nullptr) : BTD(btdFile(pageId) ? nullptr :) btOpenCode(busy);
    return btStolen(pageId) BTD(|| btdFile(pageId)) ? nullptr : __real_CtrFlowstream_openFile(pageId, busy);
}

// A planned tile the reader may read now (*outPage set if it is missing, or its page's grid isn't known yet): on a
// cache page with a cache file not known to be missing, that no read or copy holds, and, if the page's tile table is
// known, with room for it (else the read learns the table first, from its header). 1: yes; 0: not now (or not missing).
static BT_TEXT bool btReadable(CtrTextureCache* cache, uint32_t entry, CtrPage** outPage, uint32_t* outTile) {
    uint32_t p = (entry & BT_KEY_MASK) >> 8;
    uint32_t t = entry & 0xFFu;
    if (p >= cache->pageCount) return 0;
    CtrPage* page = &cache->pages[p];
    if (page->failed || page->cacheFile == CTR_CACHE_FILE_MISSING || cache->dataWin->txtr.textures[p].externalPath != nullptr) return 0;
    CtrTile* tile = nullptr;
    if (page->layoutKnown) {
        if (t >= (uint32_t) (page->tilesX * page->tilesY)) return 0;
        tile = &page->tiles[t];
        if (tile->valid || (page->formatsKnown && tile->format == CTR_TILE_EMPTY)) return 0;
    }
    *outPage = page;
    *outTile = t;
    return cache->frame >= page->retryFrame && page->packed == nullptr && page->read == nullptr &&
           (!page->packInfo || btFits(cache, page, tile));
}

// Late code appended outside the 7,428 B slot (late_reserve.ld); its 12 B of state come out
// of the code path's buffer, so bt keeps its 512 B and the bss slot its pad.
// 1. The soul does not reach its spot before the battle loads, so it jumps: its flight to its battle spot
//    (obj_transheart, moving until it lands) is the only motion of an encounter, so nothing is installed and no code
//    placed while it flies (btMoving); both run in the blink before it and the still frames after it.
// 2. A New Home story battle: its room (room_storybattle) loads its own whole set, not a battle
//    group's, so while one starts (obj_battlerstory there, or the alert with an early story battle's object) the
//    reads are of that room's own scene (btTarget), and its room change finds them resident.
#define BT_R6 __attribute__((noinline, section(".text.btmoving_late")))
#define BT_R6_CONST __attribute__((aligned(4), section(".rodata.btmoving_in_text")))
static const char btFlier[] BT_R6_CONST = "obj_transheart";
static const char btStory[] BT_R6_CONST = "obj_battlerstory";
static const char btEarly[] BT_R6_CONST = "obj_earlystorybattle";
static const char btStoryRoom[] BT_R6_CONST = "room_storybattle";

static BT_R6 void btNames(const DataWin* dw) {
    if (bt.namesOf == dw) return;
    bt.namesOf = dw;
    bt.flier = bt.story = bt.early = bt.storyRoom = -1;
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* name = dw->objt.objects[i].name;
        if (name == nullptr) continue;
        if (strcmp(name, btFlier) == 0) bt.flier = (int16_t) i;
        if (strcmp(name, btStory) == 0) bt.story = (int16_t) i;
        if (strcmp(name, btEarly) == 0) bt.early = (int16_t) i;
    }
    for (uint32_t i = 0; dw->room.count > i; i++) {
        const char* name = dw->room.rooms[i].name;
        if (name != nullptr && strcmp(name, btStoryRoom) == 0) bt.storyRoom = (int16_t) i;
    }
}

static BT_R6 Instance** btList(const Runner* runner, int32_t o) {
    return 0 <= o && runner->instancesByExactObject != nullptr ? runner->instancesByExactObject[o] : nullptr;
}
bool CtrStoryEntry_flight(bool flying); // z_btlentry.c's end (storyentry): the encounter's installs; true if it has one
static BT_R6 bool btMoving(const Runner* runner) {
    btNames(runner->dataWin);
    Instance** list = btList(runner, bt.flier);
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        if (list[i]->speed != 0.0f) return true;
    }
    return false;
}

// The scene to read ahead, or null: a story battle's (its encounter's scene, else its room's own), else btlentry's
// battle group scene.
const uint8_t* CtrStoryEntry_select(Runner* runner, const uint8_t* plan, int32_t room, int32_t* group);
static BT_R6 const uint8_t* btTarget(Runner* runner, const uint8_t* plan, int32_t* group) {
    bool battle = btStarting(runner); // looks up the alert (bt.objects[1])
    btNames(runner->dataWin);
    if (arrlen(btList(runner, bt.story)) > 0 || (battle && arrlen(btList(runner, bt.early)) > 0 && arrlen(btList(runner, bt.objects[1])) > 0))
        return CtrStoryEntry_select(runner, plan, bt.storyRoom, group);
    // storyentry: a New Home story battle reads its encounter's plan scene (sub 0x8100 + flag[450],
    // build_plan.py story_encounters) when the plan has one, so its monsters' art is read during the soul's flight
    // with the rest of the room's set; z_storyentry.c picks it, and falls back to the room's own scene (group -1), as
    // the plan scan here did before. The scan moved there whole; these comment lines keep this file's
    // line numbers, and storyentry's pad (this file's end) keeps .text.btmoving_late at its size, so no later late
    // symbol moves. Story battle or not is decided as before (its battler object there, or the alert with an early story
    // battle's object); only which of the story room's scenes is read changes.
    //
    //
    if (!battle) return nullptr;
    *group = RoomPlan_utstallGroup(runner);
    return 0 <= *group ? btScene(plan, *group) : nullptr;
}

BT_TEXT void __wrap_CtrFlowstream_collect(CtrTextureCache* cache, bool drop) {
    __real_CtrFlowstream_collect(cache, drop);
    Runner* runner = cache != nullptr ? cache->runner : nullptr;
    if (runner == nullptr || cache->reader == nullptr) return;
    if (bt.cache != cache || bt.roomStart != cache->roomStartFrame) {
        // A room change: the cache released our reads with the room's.
        if (bt.codeRead != nullptr && bt.cache == cache) {
            BTD(btdFault(BT_READS, 9);)
            CtrTileReader_release(cache->reader, bt.codeRead); // the room load reads the rest
        }
        if (bt.scene != nullptr)
            logInfo(btLog, (long) bt.group, (unsigned) bt.installed, (unsigned) bt.missing, (unsigned) bt.frames, (unsigned) bt.untabled,
                    (unsigned) bt.reads, (double) bt.installTicks / (double) (SYSCLOCK_ARM11 / 1000u),
                    (double) bt.maxTicks / (double) (SYSCLOCK_ARM11 / 1000u), (unsigned) bt.codePlaced,
                    (unsigned) ((bt.codeBytes + 1023u) / 1024u), (unsigned) bt.codeReads, (unsigned) bt.codeLeft);
        BTD(btdMark(bt.scene != nullptr ? "the encounter animation and the battle room load" : nullptr));
        memset((void*) &bt.cache, 0, sizeof(bt) - offsetof(__typeof__(bt), cache));
        bt.cache = cache;
        bt.roomStart = cache->roomStartFrame;
    }
    BTD(btdMark(cache->frame - bt.roomStart == 300u ? "the room's first 300 frames" : nullptr));
    // No untimed installs here: installing every finished tile in the collector put each tile's check, unpack and
    // flush (3-8 ms) before Step on encounter frames, and on o2ds G47 that held 4 frames. The encounter's installs and
    // code placing are CtrStoryEntry_flight's, the frame's one pass, in the collector's one slice (whole units only), so
    // a finished read frees its slot for the next. What is left waits in its slot for the battle room's load:
    // CtrBtHand_roomLoad installs it there, in the hidden transition, by its own rules. A read the cache took (drawn,
    // or released) leaves its slot here, as before.
    bool flying = btMoving(runner);
    if (!CtrStoryEntry_flight(flying) && !flying && bt.codeRead != nullptr && CtrTileReader_finished(cache->reader, bt.codeRead)
        BTD(&& !btdHold()))
        btPlaceCode(cache, bt.codeRead); // no encounter: a door's code read, as before
    if (flying) goto look; // no slot upkeep while the soul flies
    for (uint32_t k = 0; BT_READS > k; k++) {
        CtrTileRead* read = bt.read[k];
        if (read != nullptr && cache->pages[bt.page[k]].read != read) bt.read[k] = nullptr;
    }
look:;
    const uint8_t* plan = RoomPlan_utstallPlan(cache);
    int32_t group = -1;
    const uint8_t* scene = plan != nullptr ? btTarget(runner, plan, &group) : nullptr;
    if (scene == nullptr) {
#ifdef CTRPORT_FIGHTLOAD
        CtrFightload_cancelEncounter();
        if (!drop && plan != nullptr && bt.scene == nullptr) CtrFightload_childAhead(cache);
#endif
        return;
    }
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    if (s.room == (uint32_t) runner->currentRoomIndex) {
#ifdef CTRPORT_FIGHTLOAD
        CtrFightload_cancelEncounter();
#endif
        return;
    }
    bool first = bt.scene != scene;
    BTD(btdMark(first ? "the overworld visit before the encounter" : nullptr));
    if (first) bt.encounter = cache->frame - 1u; // obj_battler came in the last frame's step, before its draw
    bt.scene = scene;
    bt.group = group;
    if (first) bt.pool = btPool(cache);
#ifdef CTRPORT_FIGHTLOAD
    if (CtrFightload_mode == FIGHTLOAD_ENCOUNTER) CtrFightload_encounter(runner, s.room, group);
#endif
    bt.frames++;
#ifdef CTRPORT_K6_TRACE
    if (s.room == 309 && group == 33030) {
        uint64_t at = CtrK6Trace_now();
        unsigned slots = 0;
        for (unsigned j = 0; j < BT_READS; j++) slots += bt.read[j] != nullptr;
        CtrK6Trace_event('K', at, (bt.installed << 16) | (slots << 2) |
                         (cache->fillPending ? 2u : 0u) | (bt.codeRead != nullptr ? 1u : 0u));
    }
#endif
    btQueueCode(cache);
    uint32_t k = 0;
    for (uint32_t i = 0; s.tileCount > i; i++) {
        while (BT_READS > k && bt.read[k] != nullptr) k++;
        if (BT_READS == k && !first) break;
        uint32_t entry;
        memcpy(&entry, scene + sizeof(s) + (size_t) i * 4u, 4);
        CtrPage* page = nullptr;
        uint32_t t = 0;
        bool readable = btReadable(cache, entry, &page, &t);
        if (first && page != nullptr) bt.missing++, bt.untabled += !page->packInfo;
        if (!readable || BT_READS == k || cache->fillPending) continue;
        // The page's planned tiles still missing, in plan order from this one (the page's first), up to a read's limits.
        uint32_t p = (uint32_t) (page - cache->pages);
        uint8_t want[BT_READ_TILES];
        uint32_t tiles = 0, bytes = 0;
        for (uint32_t j = i; s.tileCount > j && BT_READ_TILES > tiles; j++) {
            uint32_t other;
            memcpy(&other, scene + sizeof(s) + (size_t) j * 4u, 4);
            CtrPage* same = nullptr;
            uint32_t u = 0;
            if (((other & BT_KEY_MASK) >> 8) != p || memchr(want, (int) (other & 0xFFu), tiles) != nullptr || !btReadable(cache, other, &same, &u))
                continue;
            uint32_t size = page->packInfo ? page->tiles[u].size : 0;
            if (tiles > 0 && bytes + size > BT_READ_BYTES) break;
            want[tiles++] = (uint8_t) u;
            bytes += size;
            if (page->packInfo && !btRoomFor(cache, page, &page->tiles[u]))
                bt.poolTaken += btTileBytes(page, &page->tiles[u]);
        }
        CtrTileRead* read = btHeapFor(bytes) ? btNewRead() : nullptr;
        if (read == nullptr) {
#ifdef CTRPORT_K6_TRACE
            CtrK6Trace_event('M', CtrK6Trace_now(), p);
#endif
            break;
        }
        for (uint32_t j = 0; tiles > j; j++) read->want[want[j]] = true;
        const Texture* txtr = &cache->dataWin->txtr.textures[p];
        read->pageId = p;
        read->blobOffset = txtr->blobOffset;
        read->blobSize = txtr->blobSize;
        page->read = read;
        bt.page[k] = p;
        bt.next[k] = 0;
        bt.dropped[k] = false;
        bt.read[k] = read; // before the queue's lock hands it to the reader
        bt.reads++;
        BTD(btdQueued(k));
        CtrTileReader_queue(cache->reader, read);
    }
}

// The reader's hooks (ctr_tile_reader.c's CTR_READ_*, through flowstream's): a read of ours is admitted with the
// promotion reserve plus its bytes, and its buffer allocated with heap relief off, as flowstream's refill read is.
#define ST_READ_BODY __attribute__((noipa, used, section(".text_storyhitch_tail")))
BT_TEXT bool __wrap_CtrFlowstream_readHeader(const uint8_t* data, size_t size, const CtrPackKey* key, uint32_t blobOffset, uint32_t blobSize,
                                             CtrPackView* out) {
    CtrTileRead* read = (CtrTileRead*) (void*) ((uint8_t*) out - offsetof(CtrTileRead, view));
    if (threadGetCurrent() != nullptr) {
        bt.performing = nullptr;
        for (uint32_t k = 0; BT_READS > k; k++) {
            if (read == bt.read[k] && read->pageId == bt.page[k]) bt.performing = read BTD(, btdFault(k, 0));
        }
        if (read == bt.codeRead && read->pageId == BT_CODE_PAGE) {
            // The bytecode file's header: its magic (perform checks the file's size); the view was set up when it was queued.
            bt.performing = read BTD(, btdFault(BT_READS, 0));
            uint32_t magic;
            memcpy(&magic, data, 4);
            return size >= 4u && magic == BT_CODE_MAGIC;
        }
    } BTD(else btdMain(read);)
    return __real_CtrFlowstream_readHeader(data, size, key, blobOffset, blobSize, out);
}

BT_TEXT struct mallinfo __wrap_CtrFlowstream_readMallinfo(void) {
    struct mallinfo mi = __real_CtrFlowstream_readMallinfo();
    if (bt.performing != nullptr && threadGetCurrent() != nullptr BTD(&& !btdFault(0, 1))) {
        uint32_t lift = BT_LIFT - CtrTileReader_heapReserve();
        mi.uordblks = (uint32_t) mi.uordblks > lift ? (int) ((uint32_t) mi.uordblks - lift) : 0;
    }
    return mi;
}

BT_TEXT void* __wrap_CtrFlowstream_readMalloc(size_t size) {
    if (bt.performing == nullptr || threadGetCurrent() == nullptr) return __real_CtrFlowstream_readMalloc(size);
    bt.performing = nullptr;
    return BTD(btdFault(0, 2) ? nullptr :) CtrTileReader_heapTake((uint32_t) size); // perform's lifted test, made again atomically
}

#ifdef CTRPORT_BTLENTRY_DIAG
// LAB ONLY, never release (CTRPORT_BTLENTRY_DIAG): the smallest heap free
// (__ctru_heap_size less mallinfo's bytes in use, as ctr_tile_reader.c's heapFree) after every heap allocation of any
// thread (newlib's _malloc_r, _calloc_r, _realloc_r and _memalign_r are wrapped, so stdio's buffers count too), logged
// per window: the overworld visit before an encounter, the encounter animation with the battle room's load, and the
// battle room's first 300 frames. With CTRPORT_BTLENTRY_FAULT, our reads cycle through five outcomes (normal, refused
// at the reader's reserve, payload allocation failed, texture allocation failed at install, no file as a read the
// game thread took gets) to prove each falls back to the room load's own read with the same results. Our reads whose
// header the game thread read (a file of ours opened on it) are counted; they must stay 0.
static struct {
    uint32_t minFree, queued, outcome[10]; // [9]: code reads released by the room change
    uint8_t kind[BT_READS + 1u]; // each read in flight's fault (the code read's last) (0 none, 1 refused, 2 allocation fails, 3 texture fails, 7 no file)
    uint8_t performingK;
} btd = {.minFree = UINT32_MAX};

static void btdSample(void) {
    struct mallinfo mi = mallinfo();
    uint32_t used = (uint32_t) mi.uordblks;
    uint32_t free = __ctru_heap_size > used ? __ctru_heap_size - used : 0;
    uint32_t seen = __atomic_load_n(&btd.minFree, __ATOMIC_RELAXED);
    while (seen > free && !__atomic_compare_exchange_n(&btd.minFree, &seen, free, false, __ATOMIC_RELAXED, __ATOMIC_RELAXED)) {}
}

void* __real__malloc_r(struct _reent* r, size_t n);
void* __real__calloc_r(struct _reent* r, size_t c, size_t n);
void* __real__realloc_r(struct _reent* r, void* p, size_t n);
void* __real__memalign_r(struct _reent* r, size_t a, size_t n);
void* __wrap__malloc_r(struct _reent* r, size_t n);
void* __wrap__calloc_r(struct _reent* r, size_t c, size_t n);
void* __wrap__realloc_r(struct _reent* r, void* p, size_t n);
void* __wrap__memalign_r(struct _reent* r, size_t a, size_t n);
void* __wrap__malloc_r(struct _reent* r, size_t n) {
    void* q = __real__malloc_r(r, n);
    if (q != nullptr) btdSample();
    return q;
}
void* __wrap__calloc_r(struct _reent* r, size_t c, size_t n) {
    void* q = __real__calloc_r(r, c, n);
    if (q != nullptr) btdSample();
    return q;
}
void* __wrap__realloc_r(struct _reent* r, void* p, size_t n) {
    void* q = __real__realloc_r(r, p, n);
    if (q != nullptr) btdSample();
    return q;
}
void* __wrap__memalign_r(struct _reent* r, size_t a, size_t n) {
    void* q = __real__memalign_r(r, a, n);
    if (q != nullptr) btdSample();
    return q;
}

static void btdMark(const char* what) {
    if (what == nullptr) return;
    uint32_t low = __atomic_exchange_n(&btd.minFree, UINT32_MAX, __ATOMIC_RELAXED);
    // The sample follows every allocation, so a chunk CtrTileReader_heapTake took and gave back at once (refused at the
    // reserve) counts too: below the floor may be that transient (doorhold3060).
    logInfo("Battle entry diag: %s: smallest heap free %lu KB (floor 4096 KB; transient refused chunks included), %s; reads queued %lu (since boot): installed, "
            "taken or released %lu, finished empty %lu, not installed %lu, game-thread files refused %lu, read on the game thread %lu; faults: refused %lu, allocation failed %lu, texture failed %lu, no file %lu; code reads released by a room change %lu\n", what,
            (unsigned long) (low / 1024), low >= 4096u * 1024u ? "above" : "BELOW", (unsigned long) btd.queued,
            (unsigned long) (btd.queued - btd.outcome[4] - btd.outcome[5]), (unsigned long) btd.outcome[4],
            (unsigned long) btd.outcome[5], (unsigned long) btd.outcome[6], (unsigned long) btd.outcome[8], (unsigned long) btd.outcome[1], (unsigned long) btd.outcome[2],
            (unsigned long) btd.outcome[3], (unsigned long) btd.outcome[7], (unsigned long) btd.outcome[9]);
}

static void btdQueued(uint32_t k) {
#ifdef CTRPORT_BTLENTRY_FAULT
    static const uint8_t cycle[5] = {0, 1, 2, 3, 7};
    btd.kind[k] = cycle[btd.queued % 5u];
#else
    btd.kind[k] = 0;
#endif
    btd.queued++;
}

// kind 0: the reader is performing read k (remember it); 1: may its reserve be lifted? (nonzero: no, refused);
// 2: may its allocation succeed? (nonzero: no); 3: may its texture be allocated? (nonzero: no, dropped);
// 4, 5, 6: a read finished empty / not installed / its file refused to the game thread (counted).
static uint32_t btdFault(uint32_t k, uint32_t kind) {
    if (kind == 0) {
        btd.performingK = (uint8_t) k;
        return 0;
    }
    if (kind >= 4) {
        btd.outcome[kind]++;
        return 0;
    }
    uint32_t at = kind == 3 ? k : btd.performingK;
    if (btd.kind[at] != kind) return 0;
    btd.outcome[kind]++;
    return 1;
}

// A file of ours the reader thread asks for, refused under CTRPORT_BTLENTRY_FAULT for the no-file reads (fault 7).
static bool btdFile(uint32_t pageId) {
    if (pageId == BT_CODE_PAGE && btd.kind[BT_READS] == 7) return btd.outcome[7]++, true;
    if (threadGetCurrent() == nullptr || bt.cache == nullptr || pageId >= bt.cache->pageCount) return false;
    for (uint32_t k = 0; BT_READS > k; k++) {
        if (bt.read[k] != nullptr && bt.page[k] == pageId && bt.cache->pages[pageId].read == bt.read[k] && btd.kind[k] == 7) {
            btd.outcome[7]++;
            return true;
        }
    }
    return false;
}

// A header the game thread read: one of ours must never be among them.
static void btdMain(const CtrTileRead* read) {
    for (uint32_t k = 0; BT_READS > k; k++) {
        if (read == bt.read[k]) btd.outcome[8]++;
    }
    if (read == bt.codeRead) btd.outcome[8]++;
}

// With CTRPORT_BTLENTRY_FAULT, a code read with no fault is never placed: the room change releases it, in whatever
// state it is (queued, being read or finished), and the room load reads its groups.
static bool btdHold(void) {
#ifdef CTRPORT_BTLENTRY_FAULT
    return btd.kind[BT_READS] == 0;
#else
    return false;
#endif
}
#endif

// ---- The bytecode file read back once, on the boot that writes it.
// DataWin_moveBytecodeToFile trusts a file whose header and length match on later boots, so a write the card lost
// (a bad or fake-capacity card, a write dropped without an error) would be run as bytecode on every boot after.
// writeCodeCache's rename of its finished temporary file into place (rename's wrap below knows it by the path's
// pointer, set only during the move) first reads the payload back against the resident bytes it was written from.
// A difference fails the rename, so writeCodeCache deletes the file and the move returns false with the bytecode
// still in memory. The hook then runs the move once more, which writes a new file and reads it back again. A
// second difference leaves the bytecode in memory, the move's own "could not use" path. The payload's size is the
// one the move gives the header (the end of the last code entry), never read from a file. Damage after a good
// write stays a card-damage case. Own sections (late_reserve.ld, after lshalt); the one call is in the wrap above.
#define CV_TEXT __attribute__((noinline, section(".text_codeverify")))
#define CV_CHUNK 8192u
static struct { DataWin* dw; const char* path; uint32_t bad; } cv __attribute__((section(".bss.codeverify_late")));
static const char cvRead[] __attribute__((aligned(4), section(".rodata.codeverify_in_text"))) = "rb";

// True when the file at from holds the resident payload. Its own function, so only the bytecode's rename has its
// 8 KB frame; every other rename is the wrap's pointer compare and the real call.
CV_TEXT static bool cvMatches(const char* from) {
    DataWin* dw = cv.dw;
    const uint8_t* buf = dw->bytecodeBuffer;
    uint32_t base = (uint32_t) dw->bytecodeBufferBase, size = 0;
    for (uint32_t i = 0; dw->code.count > i; i++) {
        CodeEntry* e = &dw->code.entries[i];
        if (e->present && e->bytecodeAbsoluteOffset + e->length - base > size) size = e->bytecodeAbsoluteOffset + e->length - base;
    }
    uint8_t chunk[CV_CHUNK]; // on the main thread's 32 KB stack, at boot
    FILE* f = fopen(from, cvRead);
    // Unbuffered (set before any other use of the stream): each chunk is one read of the card, not one per
    // stdio buffer. 20: data_win.c's CodeCacheHeader.
    bool bad = f == nullptr || setvbuf(f, nullptr, _IONBF, 0) != 0 || fseek(f, 20, SEEK_SET) != 0;
    for (uint32_t at = 0; !bad && size > at; at += CV_CHUNK) {
        uint32_t n = size - at > CV_CHUNK ? CV_CHUNK : size - at;
        bad = fread(chunk, 1, n, f) != n || memcmp(chunk, buf + at, n) != 0;
    }
    if (f != nullptr) fclose(f);
    return !bad;
}

int __real_rename(const char* from, const char* to);
CV_TEXT int __wrap_rename(const char* from, const char* to) {
    if (to == cv.path && !cvMatches(from)) {
        cv.bad = 1;
        return -1;
    }
    return __real_rename(from, to);
}

void CtrBootfast_keepBegin(const DataWin* dw);    // z_bootfast.c B: big scripts' bytes kept through the move
void CtrBootfast_keepEnd(DataWin* dw, bool moved);
CV_TEXT bool CtrCodeVerify_move(DataWin* dw, const char* cachePath) {
    cv.dw = dw;
    cv.path = cachePath;
    cv.bad = 0;
    CtrBootfast_keepBegin(dw);
    bool moved = __real_DataWin_moveBytecodeToFile(dw, cachePath);
    if (cv.bad) moved = __real_DataWin_moveBytecodeToFile(dw, cachePath); // the file was lost: write it once more
    cv.path = nullptr; // the caller's path is its stack: a later rename must not match it
    CtrBootfast_keepEnd(dw, moved);
    return moved;
}
#endif

#if defined(ENABLE_WAD16) && defined(CTRPORT_FLOWSTREAM_READ)
// ---- utfade A (UNDERTALE, Old models): a door's destination read during the door's fade-out.
// On the Old models a door's first visit holds the black (z_utfade.c) 7 to 35 vblanks, against PC's 4: the room load
// reads the new room's planned tiles and its code from the SD card on the game thread (the
// tiles and code are 65-78 % of the hold). The eight plain doors (uaNames: A, B, C and D, and their music-fading
// variants; touching one sets its alarm 2 to 8 steps, 13 on the music doors, and its Alarm 2 changes the room) go to
// the room the room order gives: A the next room, B the previous one, C two on, D two back, unless the plan declares an
// edge of theirs that holds (one A door goes elsewhere on a flag). The other doors pick their room
// in their own Alarm event from a table of rooms, some by a flag: the plan declares their edges (roomplan_format.h
// RoomPlanDoor; build_plan.py door_edges), and a door arms while its edge's alarm runs and its test holds. Where a
// door's room differs from the one read the reads are only released.
//
// So, once a frame (flowstream's once-a-frame call, z_utstall.c's utflPkCollect: here, then btlentry's wrap above,
// then flowstream), while such a door's alarm 2 runs, the destination's room plan scene (the set its room load takes,
// z_utstall.c item 5) is read on the reader as btlentry reads a battle's: its missing tiles a page at a time, in btlentry's
// read slots (bt.read, three in flight: btlentry's reader hooks admit and allocate them as its own, and a game thread's
// wait never performs one), and its code entries in file order (bt.codeRead, placed by btlentry's btPlaceCode). The
// reads stay ours (ua.read) until released: btlentry's once-a-frame installs never take one. While its
// collect runs, its calls of CtrTileReader_finished (pointed at CtrUtfadeA_finished by the build) find ours not
// finished; they are installed here, after it, BT_INSTALL_MS a frame. Nothing is evicted for them: a tile is read only
// while the texture budget and linear memory above UA_FLOOR cover it with every tile still in flight, and its texture is
// allocated only while they still cover it, then kept only if linear memory is still at UA_FLOOR or above (a page's
// first read learns the tile sizes only from its header); a tile turned away is released, and the door reads no more.
// UA_FLOOR is flowstream's floor and spare (BT_FLOOR) plus the
// 364 KB that Omega Flowey's whole set leaves after the late-code reserve, so the two rooms' tiles side by
// side never take linear memory below what the boss needs. A battle starting (btlentry's own test, before its collect
// can queue) or the door no longer fading to that room (another door, or none and no room change pending)
// releases our reads and the code read; the tiles already in stay, and the next door arms as usual.
//
// When the room load starts (ctr_textures.c's CtrTextures_roomLoadedOld calls here, then the room load) and the room is
// the door's destination, the reads still in flight are waited for (the room load would read the same bytes on the
// game thread; UA_WAIT_MS at most), the finished ones installed and their code placed with no time limit, under the same
// rules, and every read released. Then the room load finds those tiles resident and those groups in memory, and reads
// only the rest. The room change frame isn't presented, and the black (z_utfade.c) is on screen through it.
//
// Textures and code loads only, as btlentry: no game state, script, timing the game sees or RNG changes; every tile is
// the same texels and every group the same bytes whenever it loads. Its own late sections (late_reserve.ld, after
// dlgtop).
#define UA_TEXT __attribute__((section(".text_utfadea")))
#define UA_CONST __attribute__((aligned(4), section(".rodata.utfadea_in_text")))
#ifdef ENABLE_WAD16
#ifdef CTRPORT_N8A_RODATA
#undef UA_CONST
#define UA_CONST __attribute__((aligned(4), section(".aacout.rodata.n8a_utfadea")))
#endif
#endif
#define UA_DOORS 8u
#define UA_FLOOR (BT_FLOOR + 364u * 1024u)
#define UA_WAIT_MS 1000u           // the most the room load waits for the reads in flight
#define UA_SLICE_NS 1000000LL      // a wait's poll
#define UA_NEAR 56                 // px around a door's box within which the player's approach arms its reads
#define UA_FAILED 4                // pages an approach read failed for, not read ahead again this room visit
#define UA_UNIT_MS 7u              // the least an install unit is charged (o2ds costliest tiles 5.8-6.7 ms)
void CtrUtfadeA_collect(CtrTextureCache* cache, bool drop);
void CtrUtfadeA_roomLoad(CtrTextureCache* cache, Runner* runner);
bool uaFinished(CtrTileReader* reader, CtrTileRead* read) __asm__("CtrTileReader_finished"); // the reader's own
void CtrFlowstream_collect(CtrTextureCache* cache, bool drop);       // btlentry's wrap (--wrap)
void CtrRoomload_prefetchRoom(CtrTextureCache* cache, Runner* runner); // z_utstall.c's wrap (--wrap)

static struct {
    const DataWin* objectsOf;  // the data.win the object indices are for
    int32_t objects[UA_DOORS]; // the doors' (or -1)
    const uint8_t* edgesOf;    // the plan and room the door edges below are for
    int32_t edgesRoom;
    const uint8_t* edges;      // that room's door edges (RoomPlanDoor), edgeCount of them
    uint32_t edgeCount;
    int32_t player;            // obj_mainchara's (or -1)
    uint64_t sliceStart;       // this frame's collector entry: the one install slice's start (uaSliceFits, stFits)
    // From here on, a room visit's (cleared at a room change):
    const CtrTextureCache* cache;
    uint32_t roomStart;
    const uint8_t* scene;      // the destination's plan scene, once a door's fade-out started
    int32_t from, dest;
    uint32_t frames, missing, reads, linearLeast; // frames armed; missing planned tiles at the first look; reads queued
    uint16_t inRam, held, noRoom; // of the missing at the first look: a packed copy in RAM; a read on the page; no room
    CtrTileRead* read[BT_READS]; // ours in btlentry's slots (bt.read[k] the same), until released; their pages
    uint32_t page[BT_READS];
    uint16_t next[BT_READS];     // the next tile of the read to install
    bool code;                   // bt.codeRead, if set, is ours (no battle in this visit queues one)
    volatile bool shield;        // btlentry's collect is running: our reads aren't finished for it
    uint32_t installed, turned, tileTicks; // tiles in; turned away at install (no room); the costliest install unit
    bool away, near; // the player has been clear of every door this visit; this frame's destination is an approach's
    uint32_t failedCount;       // approach reads through with a wanted tile not in (no payload, a failed install): their
    uint16_t failed[UA_FAILED]; // pages, left to the room load for the rest of this visit
} ua __attribute__((section(".bss.utfadea_late")));

// The doors, in the order A, B, C, D: the room order steps +1, -1, +2, -2.
static const char uaNames[] UA_CONST = "obj_doorA\0obj_doorB\0obj_doorC\0obj_doorD\0"
                                       "obj_doorAmusicfade\0obj_doorBmusicfade\0obj_doorCmusicfade\0obj_doorDmusicfade";
static const char uaPlayer[] UA_CONST = "obj_mainchara";
static const char uaLog[] UA_CONST =
    "Door ahead (utfade A): room %ld -> %ld: %u of %u missing planned tiles in before the load (%u at its start, "
    "waited %.1f ms, %.1f ms in all), %u reads in %u frames (at the first look %u packed in RAM, %u held by a read, "
    "%u without room; %u turned away at install); code %u groups (%u KB) placed from %u reads, %u not; linear free %u KB "
    "least\n";
static const char uaOther[] UA_CONST = "Door ahead (utfade A): room %ld -> %ld read ahead, but the room is %ld\n";
static const char uaStop[] UA_CONST = "Door ahead (utfade A): room %ld -> %ld stopped (%s), %u tiles in\n";
static const char uaStopBattle[] UA_CONST = "a battle";
static const char uaStopDoor[] UA_CONST = "the door";

// The current room's door edges (RoomPlan_doors), the first and their count, in a checked plan (null: none).
static UA_TEXT const uint8_t* uaEdges(const uint8_t* plan, int32_t room, uint32_t* count) {
    if (ua.edgesOf != plan || ua.edgesRoom != room) {
        ua.edgesOf = plan;
        ua.edgesRoom = room;
        ua.edges = nullptr;
        ua.edgeCount = 0;
        uint32_t doors = 0;
        const uint8_t* door = plan != nullptr ? RoomPlan_doors(plan, &doors) : nullptr;
        for (uint32_t d = 0; doors > d; d++, door += sizeof(RoomPlanDoor)) {
            uint16_t at;
            memcpy(&at, door + offsetof(RoomPlanDoor, room), sizeof(at));
            if ((int32_t) at > room) break; // sorted by room
            if ((int32_t) at != room) continue;
            if (ua.edges == nullptr) ua.edges = door;
            ua.edgeCount++;
        }
    }
    *count = ua.edgeCount;
    return ua.edges;
}

// Whether a door edge's test holds now: ROOMPLAN_DOOR_ALWAYS, or its global array element is an integer (an int32 or
// a real with no fraction; anything else never holds) that compares with its value as the test says. The VM keeps a
// global under its VARI entry's id in the global scope's map (the edge's var); the probe is written out as
// z_storyentry.c's stEncounter writes it, and the element read as GMLArray_slot reads it.
static UA_TEXT bool uaEdgeHolds(Runner* runner, const RoomPlanDoor* door) {
    if (door->test == ROOMPLAN_DOOR_ALWAYS) return true;
    VMContext* ctx = runner->vmContext;
    if (ctx == nullptr || ctx->globalScopeInstance == nullptr) return false;
    const IntRValueHashMap* map = &ctx->globalScopeInstance->selfVars;
    const RValue* value = nullptr;
    uint32_t idx = ((uint32_t) door->var * 0x9E3779B9u) & map->mask;
    for (uint32_t n = 0; map->capacity > n; n++, idx = (idx + 1u) & map->mask) {
        if (map->entries[idx].key == door->var) {
            value = &map->entries[idx].value;
            break;
        }
        if (map->entries[idx].key == INT_RVALUE_HASHMAP_EMPTY_KEY) break;
    }
    if (value == nullptr || value->type != RVALUE_ARRAY || value->array == nullptr) return false;
    const GMLArray* array = value->array;
    const RValue* cell = nullptr;
    if (array->type == GML_LEGACY_ARRAY) {
        if (array->legacy.rowCount > 0 && array->legacy.rows[0].length > door->element) cell = &array->legacy.rows[0].data[door->element];
    } else if (array->modern.length > door->element) {
        cell = &array->modern.data[door->element];
    }
    GMLReal v;
    if (cell != nullptr && cell->type == RVALUE_INT32) v = (GMLReal) cell->int32;
    else if (cell != nullptr && cell->type == RVALUE_REAL && (GMLReal) 1e9 >= cell->real && cell->real >= (GMLReal) -1e9
             && cell->real == (GMLReal) (int32_t) cell->real) v = cell->real;
    else return false;
    GMLReal k = (GMLReal) door->value;
    switch (door->test) {
        case 1: return k > v;
        case 2: return k >= v;
        case 3: return v == k;
        case 4: return v != k;
        case 5: return v >= k;
        case 6: return v > k;
        default: return false;
    }
}

// The room a door edge of the current room (uaEdges) goes to: the first whose door object (only, if not -1) has a live
// instance, with the edge's alarm running if fading, and whose test holds, else -1.
static UA_TEXT int32_t uaEdgeDest(Runner* runner, int32_t only, bool fading) {
    const uint8_t* plan = ua.cache != nullptr ? RoomPlan_utstallPlan(ua.cache) : nullptr;
    const DataWin* dw = runner->dataWin;
    uint32_t count = 0;
    const uint8_t* edge = plan != nullptr && runner->instancesByExactObject != nullptr
                        ? uaEdges(plan, runner->currentRoomIndex, &count) : nullptr;
    for (uint32_t e = 0; count > e; e++, edge += sizeof(RoomPlanDoor)) {
        RoomPlanDoor door;
        memcpy(&door, edge, sizeof(door));
        if (door.object >= dw->objt.count || (0 <= only && (int32_t) door.object != only)) continue;
        Instance** list = runner->instancesByExactObject[door.object];
        for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
            if (!list[j]->active || list[j]->destroyed || (fading && 0 >= list[j]->alarm[door.alarm])) continue;
            if (uaEdgeHolds(runner, &door)) return door.dest;
            break;
        }
    }
    return -1;
}

// Plain door i's (object o) destination from the current room, or -1: an edge of its own the plan declares that holds
// (uaEdgeDest; fading: its alarm 2 runs), else its room order step (uaNames).
static UA_TEXT int32_t uaPlainDest(Runner* runner, uint32_t i, int32_t o, bool fading) {
    int32_t edge = uaEdgeDest(runner, o, fading);
    if (0 <= edge) return edge;
    const DataWin* dw = runner->dataWin;
    int32_t step = (i & 2u) != 0 ? 2 : 1;
    int32_t at = -1;
    for (uint32_t r = 0; 0 > at && dw->gen8.roomOrderCount > r; r++) {
        if (dw->gen8.roomOrder[r] == runner->currentRoomIndex) at = (int32_t) r + ((i & 1u) != 0 ? -step : step);
    }
    return 0 <= at && (int32_t) dw->gen8.roomOrderCount > at ? dw->gen8.roomOrder[at] : -1;
}

// The door the player walks up to: the fade-out's 8 frames left Door ahead too little time for a
// big scene (o2ds, Hotland's prelab door: 6 of 12 tiles in), so its reads start while the player's box is within
// UA_NEAR px of a door's, before the door's alarm 2 runs; ua.near says so, and the collector installs on approach. Not
// before the player has been clear of every door in this room visit, so the door just come through doesn't arm at the
// room's start. Plain doors only, each to the room uaPlainDest gives (its own edge's test read now, the alarm not yet
// running; the fade reads it again). Tiles only: the scene's code is queued once the door fades (a walk that turns back
// would leave it in the code arena for good). The destination, or -1.
static UA_TEXT int32_t uaApproach(Runner* runner) {
    Instance** players = 0 <= ua.player ? runner->instancesByExactObject[ua.player] : nullptr;
    if (arrlen(players) == 0 || !players[0]->active || players[0]->destroyed) return -1;
    InstanceBBox me = Colexact_sharedBBox(runner, players[0]);
    if (!me.valid) return -1;
    int32_t dest = -1;
    bool near = false;
    for (uint32_t i = 0; UA_DOORS > i && 0 > dest; i++) {
        Instance** list = 0 <= ua.objects[i] ? runner->instancesByExactObject[ua.objects[i]] : nullptr;
        for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
            if (!list[j]->active || list[j]->destroyed) continue;
            InstanceBBox door = Colexact_sharedBBox(runner, list[j]);
            if (!door.valid || me.left > door.right + UA_NEAR || door.left - UA_NEAR > me.right || me.top > door.bottom + UA_NEAR ||
                door.top - UA_NEAR > me.bottom)
                continue;
            near = true;
            dest = uaPlainDest(runner, i, ua.objects[i], false);
            break;
        }
    }
    if (!near) ua.away = true;
    if (!ua.away) return -1;
    ua.near = 0 <= dest;
    return dest;
}

// The room the fading door goes to, Quick ahead's, a custom door's whose alarm runs, or the door the player walks up
// to, in that order, or -1 (none, or a door whose room the plan doesn't declare).
static UA_TEXT int32_t uaDoorDest(Runner* runner) {
    const DataWin* dw = runner->dataWin;
    if (ua.objectsOf != dw) {
        ua.objectsOf = dw;
        ua.player = -1;
        for (uint32_t i = 0; UA_DOORS > i; i++) ua.objects[i] = -1;
        for (uint32_t o = 0; dw->objt.count > o; o++) {
            const char* name = dw->objt.objects[o].name;
            const char* each = uaNames;
            for (uint32_t i = 0; name != nullptr && UA_DOORS > i; i++, each += strlen(each) + 1u) {
                if (strcmp(name, each) == 0) ua.objects[i] = (int32_t) o;
            }
            if (name != nullptr && strcmp(name, uaPlayer) == 0) ua.player = (int32_t) o;
        }
    }
    ua.near = false;
    if (runner->instancesByExactObject == nullptr) return -1;
    for (uint32_t i = 0; UA_DOORS > i; i++) {
        int32_t o = ua.objects[i];
        if (0 > o) continue;
        Instance** list = runner->instancesByExactObject[o];
        for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
            if (!list[j]->active || list[j]->destroyed || 0 >= list[j]->alarm[2]) continue;
            return uaPlainDest(runner, i, o, true);
        }
    }
    int32_t quick = CtrQuickAhead_dest(runner);
    if (0 <= quick) return quick;
    int32_t edge = uaEdgeDest(runner, -1, true);
    return 0 <= edge ? edge : uaApproach(runner);
}

// The room's own plan scene (sub ROOMPLAN_NO_SUB), or nullptr.
static UA_TEXT const uint8_t* uaScene(const uint8_t* plan, int32_t room) {
    RoomPlanHeader h;
    memcpy(&h, plan, sizeof(h));
    size_t at = sizeof(h);
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        RoomPlanScene scene;
        memcpy(&scene, plan + at, sizeof(scene));
        if (scene.sub == ROOMPLAN_NO_SUB && (int32_t) scene.room == room) return plan + at;
        at += RoomPlan_sceneSize(&scene);
    }
    return nullptr;
}

static UA_TEXT uint32_t uaTileBytes(const CtrPage* page, const CtrTile* tile) {
    return (uint32_t) page->tileW * (uint32_t) page->tileH * CtrPack_texelBytes((CtrTileFormat) tile->format);
}

// Texture budget and linear memory above UA_FLOOR for bytes more, with nothing evicted.
static UA_TEXT bool uaRoomFor(const CtrTextureCache* cache, uint32_t bytes) {
    uint32_t linear = linearSpaceFree();
    if (ua.linearLeast > linear) ua.linearLeast = linear;
    return cache->budgetBytes >= cache->residentBytes && cache->budgetBytes - cache->residentBytes >= bytes && linear >= UA_FLOOR &&
           linear - UA_FLOOR >= bytes;
}

// The texture bytes of the tiles our reads in flight still hold.
static UA_TEXT uint32_t uaInFlight(const CtrTextureCache* cache) {
    uint32_t bytes = 0;
    for (uint32_t k = 0; BT_READS > k; k++) {
        const CtrTileRead* read = ua.read[k];
        const CtrPage* page = read != nullptr ? &cache->pages[ua.page[k]] : nullptr;
        if (page == nullptr || page->read != read || !page->packInfo) continue;
        for (int32_t t = 0; page->tilesX * page->tilesY > t; t++) {
            if (read->want[t] && !page->tiles[t].valid) bytes += uaTileBytes(page, &page->tiles[t]);
        }
    }
    return bytes;
}

// A tile of a page whose grid is known still to come: not in, and not a transparent cell (once the tile table says).
static UA_TEXT bool uaMissing(const CtrPage* page, const CtrTile* tile) {
    return !tile->valid && !(page->formatsKnown && tile->format == CTR_TILE_EMPTY);
}

// A planned tile: 0 not missing; 2 readable now (btlentry's btReadable, with the tiles in flight and those taken so far,
// extra, counted against the budget and the floor); else missing, not readable now: 3 its page's packed copy in RAM
// (the room load takes it from there, no SD read), 4 a read holds the page, 5 no room, 1 retrying after a failure.
// Its page, tile and texture bytes out.
static UA_TEXT uint32_t uaReadable(CtrTextureCache* cache, uint32_t entry, uint32_t extra, CtrPage** outPage, uint32_t* outTile,
                                   uint32_t* outBytes) {
    uint32_t p = (entry & BT_KEY_MASK) >> 8;
    uint32_t t = entry & 0xFFu;
    if (p >= cache->pageCount) return 0;
    CtrPage* page = &cache->pages[p];
    if (page->failed || page->cacheFile == CTR_CACHE_FILE_MISSING || cache->dataWin->txtr.textures[p].externalPath != nullptr) return 0;
    uint32_t bytes = 0;
    if (page->layoutKnown) {
        if (t >= (uint32_t) (page->tilesX * page->tilesY)) return 0;
        const CtrTile* tile = &page->tiles[t];
        if (!uaMissing(page, tile)) return 0;
        if (page->packInfo) bytes = uaTileBytes(page, tile);
    }
    *outPage = page;
    *outTile = t;
    *outBytes = bytes;
    for (uint32_t f = 0; ua.failedCount > f; f++) {
        if (ua.failed[f] == p) return 1;
    }
    if (cache->frame < page->retryFrame || !CtrQuickAhead_tabled(page)) return 1;
    if (page->packed != nullptr) return 3;
    if (page->read != nullptr) return 4;
    return uaRoomFor(cache, extra + bytes) ? 2 : 5;
}

static UA_TEXT bool uaHeapFor(uint32_t bytes) {
    struct mallinfo mi = mallinfo();
    return __ctru_heap_size >= (uint32_t) mi.uordblks + CtrTileReader_heapReserve() + bytes;
}

static UA_TEXT CtrTileRead* uaNewRead(uint32_t bytes) {
    if (!uaHeapFor(bytes)) return nullptr;
    bool allowed = CtrMemory_allowRelief(false);
    CtrTileRead* read = CtrTileReader_newRead();
    CtrMemory_allowRelief(allowed);
    return read;
}

// The scene's missing tiles, a page's in one read, in btlentry's free read slots.
static UA_TEXT void uaQueueTiles(CtrTextureCache* cache, bool first) {
    RoomPlanScene s;
    memcpy(&s, ua.scene, sizeof(s));
    const uint8_t* entries = ua.scene + sizeof(s);
    uint32_t extra = uaInFlight(cache);
    uint32_t k = 0;
    for (uint32_t i = 0; s.tileCount > i; i++) {
        while (BT_READS > k && (bt.read[k] != nullptr || ua.read[k] != nullptr)) k++;
        if (BT_READS == k && !first) break;
        uint32_t entry;
        memcpy(&entry, entries + (size_t) i * 4u, 4);
        CtrPage* page = nullptr;
        uint32_t t = 0, bytes = 0;
        uint32_t state = uaReadable(cache, entry, extra, &page, &t, &bytes);
        if (first && state > 0) ua.missing++, ua.inRam += state == 3, ua.held += state == 4, ua.noRoom += state == 5;
        if (state != 2 || BT_READS == k || cache->fillPending) continue;
        uint32_t p = (uint32_t) (page - cache->pages);
        uint8_t want[BT_READ_TILES];
        uint32_t tiles = 0, size = 0, tex = 0;
        for (uint32_t j = i; s.tileCount > j && BT_READ_TILES > tiles; j++) {
            uint32_t other;
            memcpy(&other, entries + (size_t) j * 4u, 4);
            CtrPage* same = nullptr;
            uint32_t u = 0, b = 0;
            if (((other & BT_KEY_MASK) >> 8) != p || memchr(want, (int) (other & 0xFFu), tiles) != nullptr ||
                uaReadable(cache, other, extra + tex, &same, &u, &b) != 2)
                continue;
            uint32_t packed = page->packInfo ? page->tiles[u].size : 0;
            if (tiles > 0 && size + packed > BT_READ_BYTES) break;
            want[tiles++] = (uint8_t) u;
            size += packed;
            tex += b;
        }
        CtrTileRead* read = CtrQuickAhead_tileRead(page, want, tiles, size);
        if (read == nullptr) break;
        for (uint32_t j = 0; tiles > j; j++) read->want[want[j]] = true;
        const Texture* txtr = &cache->dataWin->txtr.textures[p];
        read->pageId = p;
        read->blobOffset = txtr->blobOffset;
        read->blobSize = txtr->blobSize;
        page->read = read;
        bt.page[k] = p;
        bt.next[k] = 0;
        bt.dropped[k] = false;
        ua.read[k] = read; // ours (the shield's), then btlentry's slot: both before the queue's lock hands it to the reader
        ua.page[k] = p;
        ua.next[k] = 0;
        bt.read[k] = read;
        ua.reads++;
        extra += tex;
        CtrTileReader_queue(cache->reader, read);
    }
}

// ---- The scene's code (as btlentry reads the battle's code, for the destination's scene).

static UA_TEXT void uaQueueCode(CtrTextureCache* cache) {
    DataWin* dw = cache->dataWin;
    if (bt.codeRead != nullptr || bt.codeAt == UINT32_MAX || bt.codeOf != dw || dw->bytecodeFile == nullptr || dw->codeBlobs == nullptr)
        return;
    uint32_t g = btNextGroup(dw, ua.scene, bt.codeAt, nullptr);
    if (g == UINT32_MAX) {
        bt.codeAt = UINT32_MAX;
        return;
    }
    CtrTileRead* read = CtrQuickAhead_codeRead();
    if (read == nullptr) return;
    uint32_t base = (uint32_t) dw->bytecodeBufferBase;
    uint32_t groups = 0, total = 0, row = 0, runStart = 0, runEnd = 0;
    while (g != UINT32_MAX && CTR_PAGE_MAX_TILES > groups) {
        uint32_t start = dw->codeBlobs[g].absoluteOffset, end = btGroupEnd(dw, g);
        bool join = groups > 0 && runEnd + BT_CODE_GAP >= start;
        uint32_t add = end - (join ? runEnd : start);
        if (total + add > BT_CODE_BYTES || (!join && groups > 0 && row + 1u == BT_CODE_SPANS)) break;
        total += add;
        if (!join && groups > 0) row++;
        if (!join) runStart = start;
        runEnd = end;
        read->want[row] = true;
        read->view.tileOffset[row] = BT_CODE_HEADER + runStart - base;
        read->view.tileSize[row] = runEnd - runStart;
        read->dstSize[groups] = g;
        read->dstFormat[groups++] = (uint8_t) row;
        g = btNextGroup(dw, ua.scene, end, nullptr);
    }
    bt.codeAt = groups > 0 ? runEnd : dw->codeBlobs[g].absoluteOffset + 1u;
    if (groups == 0) {
        CtrTileReader_release(cache->reader, read);
        return;
    }
    read->view.layout.tilesX = 1;
    read->view.layout.tilesY = (int32_t) row + 1;
    read->view.totalSize = BT_CODE_HEADER + dw->codeStats.totalBytes;
    read->pageId = BT_CODE_PAGE; CtrQuickAhead_codeQueued(read, total);
    bt.codeGroups = groups;
    ua.code = true;
    bt.codeRead = read;
    bt.codeReads++;
    CtrTileReader_queue(cache->reader, read);
}

// btlentry's btReserve.
static UA_TEXT bool uaReserve(CtrTextureCache* cache, CtrPage* page, CtrTile* tile) {
    uint32_t bytes = uaTileBytes(page, tile);
    if (tile->reserved || !C3D_TexInit(&tile->tex, (u16) page->tileW, (u16) page->tileH, CtrPack_gpuFormat((CtrTileFormat) tile->format)))
        return false;
    if (tile->tex.size != bytes) {
        C3D_TexDelete(&tile->tex);
        return false;
    }
    C3D_TexSetFilter(&tile->tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&tile->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    tile->reserved = true;
    page->bytes += bytes;
    cache->residentBytes += bytes;
    return true;
}

// ctr_textures.c's unreserveTile, for a texture allocated above and turned away.
static UA_TEXT void uaUnreserve(CtrTextureCache* cache, CtrPage* page, CtrTile* tile) {
    uint32_t bytes = tile->tex.size;
    C3D_TexDelete(&tile->tex);
    tile->reserved = false;
    page->bytes -= bytes;
    cache->residentBytes -= bytes;
}

// One tile of ours: its texture allocated only while the budget and linear memory above UA_FLOOR cover it, and kept
// only if linear memory is still at UA_FLOOR or above after (a page's first read learned the tile's size only from its
// header, and the allocation may take more than its bytes); else turned away. True if it went in.
static UA_TEXT bool uaInstallTile(CtrTextureCache* cache, CtrPage* page, CtrTile* tile, uint32_t t) {
    if (!uaRoomFor(cache, uaTileBytes(page, tile)) || !uaReserve(cache, page, tile)) {
        ua.turned++;
        return false;
    }
    uint32_t linear = linearSpaceFree();
    if (ua.linearLeast > linear) ua.linearLeast = linear;
    if (UA_FLOOR > linear) {
        uaUnreserve(cache, page, tile);
        ua.turned++;
        return false;
    }
    bool in = CtrTextures_btlentryInstall(cache, page, (int32_t) t);
    ua.installed += in;
    return in;
}

// The collector's install slice: true while this frame's time since start (CtrUtfadeA_collect's entry, so btlentry's
// and flowstream's collects count too) plus a unit's charge, the costliest install so far but never under UA_UNIT_MS,
// fits BT_INSTALL_MS. No unit goes in free: once the slice is spent, the rest waits for a later frame or the room load.
static UA_TEXT bool uaSliceFits(uint64_t start) {
    uint64_t unit = (uint64_t) UA_UNIT_MS * (SYSCLOCK_ARM11 / 1000u);
    if (ua.tileTicks > unit) unit = ua.tileTicks;
    return (uint64_t) BT_INSTALL_MS * (SYSCLOCK_ARM11 / 1000u) >= svcGetSystemTick() - start + unit;
}

// Our finished read k's tiles from ua.next[k] on (btlentry's install loop, with no eviction), each by uaInstallTile and
// timed whole (room check, texture allocation, upload) as one unit. Timed: each unit only while uaSliceFits. True once
// the read is through.
static UA_TEXT bool uaInstall(CtrTextureCache* cache, uint32_t k, bool timed, uint64_t start) {
    CtrTileRead* read = ua.read[k];
    CtrPage* page = &cache->pages[ua.page[k]];
    const CtrPageLayout* layout = &read->view.layout;
    bool allowed = CtrMemory_allowRelief(false);
    if (read->headerOk && !page->layoutKnown && (page->tiles = calloc((size_t) (layout->tilesX * layout->tilesY), sizeof(CtrTile))) != nullptr) {
        page->width = layout->width;
        page->height = layout->height;
        page->tileW = layout->tileW;
        page->tileH = layout->tileH;
        page->tilesX = layout->tilesX;
        page->tilesY = layout->tilesY;
        page->layoutKnown = true;
    }
    CtrMemory_allowRelief(allowed);
    if (read->headerOk && page->layoutKnown && !page->packInfo && page->width == layout->width && page->height == layout->height &&
        page->tileW == layout->tileW && page->tileH == layout->tileH && page->tilesX == layout->tilesX && page->tilesY == layout->tilesY) {
        for (int32_t i = 0; page->tilesX * page->tilesY > i; i++) {
            CtrTile* each = &page->tiles[i];
            each->format = layout->formats[i];
            each->offset = read->view.tileOffset[i];
            each->size = read->view.tileSize[i];
            each->checksum = read->view.tileChecksum[i];
        }
        page->formatsKnown = true;
        page->packInfo = true;
        page->cacheFile = CTR_CACHE_FILE_VALID;
    }
    for (uint32_t t = ua.next[k]; CTR_PAGE_MAX_TILES > t; t++) {
        if (!read->want[t]) continue;
        CtrTile* tile = page->packInfo && t < (uint32_t) (page->tilesX * page->tilesY) ? &page->tiles[t] : nullptr;
        if (tile == nullptr || tile->valid || !read->headerOk || read->data == nullptr || read->tileAt[t] == CTR_READ_NOT_READ ||
            tile->offset != read->view.tileOffset[t] || tile->size != read->view.tileSize[t])
            continue;
        if (timed && !uaSliceFits(start)) {
            ua.next[k] = (uint16_t) t;
            return false;
        }
        uint64_t before = svcGetSystemTick();
        if (uaInstallTile(cache, page, tile, t)) { // only an install is timed: a quick refusal teaches nothing
            uint32_t took = (uint32_t) (svcGetSystemTick() - before);
            if (took > ua.tileTicks) ua.tileTicks = took;
        }
    }
    ua.next[k] = CTR_PAGE_MAX_TILES;
    return true;
}

// An approach read through (uaInstall true) that failed: no header or tile table, or a wanted tile still missing
// (uaMissing: a transparent cell never is) for want of a payload (a heap refusal) or a failed install. Its page is
// listed so uaReadable leaves it to the room load for the rest of this room visit, rather than reading it again in the
// same collect while the player stands by the door. A full list stops this door's reads (CtrUtfadeA_collect).
static UA_TEXT void uaNoteFailed(const CtrTextureCache* cache, uint32_t k) {
    const CtrTileRead* read = ua.read[k];
    const CtrPage* page = &cache->pages[ua.page[k]];
    bool failed = !read->headerOk || !page->packInfo;
    for (int32_t t = 0; !failed && page->tilesX * page->tilesY > t && CTR_PAGE_MAX_TILES > t; t++) failed = read->want[t] && uaMissing(page, &page->tiles[t]);
    if (failed && UA_FAILED > ua.failedCount) ua.failed[ua.failedCount++] = (uint16_t) ua.page[k];
}

// Our read k released (with the page's, if the cache didn't take it: a texture reserved and not installed is freed),
// and btlentry's slot with it.
static UA_TEXT void uaRelease(CtrTextureCache* cache, uint32_t k) {
    CtrTileRead* read = ua.read[k];
    ua.read[k] = nullptr;
    if (read == nullptr) return;
    CtrPage* page = &cache->pages[ua.page[k]];
    if (page->read == read) CtrTextures_btlentryInstall(cache, page, -1);
    if (bt.read[k] == read) bt.read[k] = nullptr;
}

// btlentry's btStarting, read only (calling it would change how it compiles): a battle's objects in the room.
static UA_TEXT bool uaBattle(Runner* runner) {
    if (bt.objectsOf != runner->dataWin || runner->instancesByExactObject == nullptr) return false;
    for (uint32_t k = 0; 2 > k; k++) {
        int32_t o = bt.objects[k];
        if (0 <= o && arrlen(runner->instancesByExactObject[o]) > 0) return true;
    }
    return false;
}

// The door's read ahead stopped: our reads released (still queued: taken off the queue; in flight: left to the reader
// as the cache's releaseRead does), and our code read; unless a battle has them (bt.scene: btlentry's from then on),
// the code's place is reset for an armed door, even one that queued no code (its scene's code all in memory left the
// place at the end: r220b). The tiles already in stay; the next door arms as the first.
static UA_TEXT void uaCancel(CtrTextureCache* cache, const char* why) {
    for (uint32_t k = 0; BT_READS > k; k++) uaRelease(cache, k);
    if (bt.scene == nullptr) {
        if (ua.code) {
            if (bt.codeRead != nullptr) CtrTileReader_release(cache->reader, bt.codeRead);
            bt.codeRead = nullptr;
        }
        if (ua.code || ua.scene != nullptr) bt.codeAt = 0;
    }
    ua.code = false; CtrQuickAhead_cancel(cache, why);
    if (ua.scene != nullptr) logInfo(uaStop, (long) ua.from, (long) ua.dest, why, (unsigned) ua.installed);
    ua.scene = nullptr;
    ua.frames = ua.missing = ua.reads = ua.installed = ua.turned = 0;
    ua.inRam = ua.held = ua.noRoom = 0;
}

// btlentry's calls of CtrTileReader_finished (the build points them at CtrUtfadeA_finished): while its collect runs,
// our reads aren't finished, so its installs never take one. CtrUtfadeA_finished is this function's second name, set
// in the assembler, so the compiler sees btlentry's calls as calls out of this file, as before (its slot compiles the
// same, but for those call targets).
#ifdef CtrTileReader_finished
bool CtrUtfadeA_shield(CtrTileReader* reader, CtrTileRead* read);
__attribute__((noipa, used)) UA_TEXT bool CtrUtfadeA_shield(CtrTileReader* reader, CtrTileRead* read) {
    for (uint32_t k = 0; ua.shield && BT_READS > k; k++) {
        if (read != nullptr && (ua.read[k] == read || CtrQuickAhead_owns(read))) return false;
    }
    return uaFinished(reader, read);
}
__asm__(".global CtrUtfadeA_finished\n\t.type CtrUtfadeA_finished, %function\n\t.set CtrUtfadeA_finished, CtrUtfadeA_shield");
#endif

static ST_READ_BODY void stCollectWalk(CtrTextureCache* cache, bool drop);

// Once a frame (z_utstall.c's utflPkCollect): collect btlentry and flowstream before the door's reads.
// A fading door keeps its reads ahead; installs wait for the hidden matched room load.
UA_TEXT void CtrUtfadeA_collect(CtrTextureCache* cache, bool drop) {
    uint64_t now = ua.sliceStart = svcGetSystemTick(); // the frame's install slice starts here (uaSliceFits, stFits)
    CtrQuickAhead_after(); Runner* runner = cache != nullptr ? cache->runner : nullptr;
    if (runner == nullptr || cache->reader == nullptr) {
        CtrFlowstream_collect(cache, drop);
        return;
    }
    if (ua.cache != cache || ua.roomStart != cache->roomStartFrame) {
        // A room change: the cache released our reads with the room's, and btlentry's collect clears its slots.
        memset((void*) &ua.cache, 0, sizeof(ua) - offsetof(__typeof__(ua), cache));
        ua.cache = cache;
        ua.roomStart = cache->roomStartFrame;
    }
    // A battle starting (btStarting's test, as btlentry makes it after its installs): before btlentry's collect can
    // queue a read or install by its rules, ours are gone.
    bool visit = bt.cache == cache && bt.roomStart == cache->roomStartFrame;
    if (visit && (bt.scene != nullptr || uaBattle(runner))) uaCancel(cache, uaStopBattle);
    ua.shield = true;
    stCollectWalk(cache, drop);
    ua.shield = false;
    // Not before btlentry has seen this room visit; nor once a battle starts (btlentry has the slots).
    if (bt.cache != cache || bt.roomStart != cache->roomStartFrame) return;
    if (bt.scene != nullptr || uaBattle(runner)) {
        uaCancel(cache, uaStopBattle);
        return;
    }
    // The door no longer fading to that room (another door, or none with no room change pending; a pending one is the
    // door's Alarm 2 done, and the room load checks the room it goes to): stopped before any of its tiles go in.
    int32_t dest = uaDoorDest(runner);
    if (ua.scene != nullptr && dest != ua.dest && (0 <= dest || 0 > runner->pendingRoom)) uaCancel(cache, uaStopDoor);
    for (uint32_t k = 0; BT_READS > k; k++) {
        CtrTileRead* read = ua.read[k];
        if (read == nullptr) continue;
        if (cache->pages[ua.page[k]].read != read) { // the cache took it (drawn, or released)
            ua.read[k] = nullptr;
            if (bt.read[k] == read) bt.read[k] = nullptr;
            continue;
        }
        // Installing in the collector can miss a visible fade frame, so once the door fades, finished reads wait for
        // the matched load. On approach (no fade yet) they go in here, within the collector's install slice, and free
        // their slot for the scene's next page (a failed one's page left to the room load).
        if (ua.near && dest == ua.dest && uaFinished(cache->reader, read) && uaInstall(cache, k, true, now)) {
            uaNoteFailed(cache, k);
            uaRelease(cache, k);
        }
    }
    const uint8_t* plan = RoomPlan_utstallPlan(cache);
    if (plan == nullptr) return;
    bool first = ua.scene == nullptr;
    if (first) {
        const uint8_t* scene = 0 <= dest && dest != runner->currentRoomIndex ? CtrQuickAhead_scene(plan, dest) ?: uaScene(plan, dest) : nullptr;
        if (scene == nullptr) return;
        ua.scene = scene;
        ua.from = runner->currentRoomIndex;
        ua.dest = dest;
        ua.linearLeast = UINT32_MAX;
    }
    ua.frames++; CtrQuickAhead_collect(cache, first);
    if (!ua.near) uaQueueCode(cache); // an approach reads tiles only (uaApproach)
    // Once a tile is turned away, or UA_FAILED pages failed, no more reads for this door.
    if (ua.turned == 0 && UA_FAILED > ua.failedCount) uaQueueTiles(cache, first);
}

// The room load (ctr_textures.c's CtrTextures_roomLoadedOld calls here in place of z_utstall.c's wrap): for the door's
// destination, its reads finished and put in first (no time limit, the same rules); every read of ours released.
UA_TEXT void CtrUtfadeA_roomLoad(CtrTextureCache* cache, Runner* runner) {
    CtrQuickAhead_roomLoad(cache, runner); if (ua.scene != nullptr && ua.cache == cache && cache->reader != nullptr && runner != nullptr) {
        bool match = runner->currentRoomIndex == ua.dest; // else (a door that went elsewhere) only released
        uint64_t start = svcGetSystemTick(), tick = SYSCLOCK_ARM11 / 1000u;
        for (;;) {
            bool waiting = bt.codeRead != nullptr && !uaFinished(cache->reader, bt.codeRead);
            for (uint32_t k = 0; BT_READS > k; k++) {
                CtrTileRead* read = ua.read[k];
                if (read != nullptr && cache->pages[ua.page[k]].read == read && !uaFinished(cache->reader, read)) waiting = true;
            }
            if (!match || !waiting || CtrQuickAhead_loading() || svcGetSystemTick() - start >= (uint64_t) UA_WAIT_MS * tick) break;
            svcSleepThread(UA_SLICE_NS);
        }
        uint64_t waited = svcGetSystemTick() - start;
        CtrTileRead* code = bt.codeRead;
        if (code != nullptr && match && uaFinished(cache->reader, code)) {
            btPlaceCode(cache, code);
        } else if (code != nullptr) { // a door that went elsewhere, or a read not finished: abandoned to the reader
            CtrTileReader_release(cache->reader, code);
            bt.codeRead = nullptr;
        }
        uint32_t before = ua.installed;
        for (uint32_t k = 0; BT_READS > k; k++) {
            CtrTileRead* read = ua.read[k];
            if (read == nullptr) continue;
            if (match && cache->pages[ua.page[k]].read == read && uaFinished(cache->reader, read)) uaInstall(cache, k, false, start);
            uaRelease(cache, k);
        }
        uint32_t atLoad = ua.installed - before;
        uaRoomFor(cache, 0); // the linear memory left with both rooms' tiles in
        if (match)
            logInfo(uaLog, (long) ua.from, (long) ua.dest, (unsigned) ua.installed, (unsigned) ua.missing, (unsigned) atLoad,
                    (double) waited / (double) tick, (double) (svcGetSystemTick() - start) / (double) tick, (unsigned) ua.reads,
                    (unsigned) ua.frames, (unsigned) ua.inRam, (unsigned) ua.held, (unsigned) ua.noRoom, (unsigned) ua.turned,
                    (unsigned) bt.codePlaced, (unsigned) ((bt.codeBytes + 1023u) / 1024u), (unsigned) bt.codeReads, (unsigned) bt.codeLeft,
                    (unsigned) (ua.linearLeast / 1024u));
        else
            logInfo(uaOther, (long) ua.from, (long) ua.dest, (long) runner->currentRoomIndex);
        ua.scene = nullptr;
        ua.code = false;
    }
    CtrRoomload_prefetchRoom(cache, runner);
}
// ---- bthand (UNDERTALE Old): btlentry's reads handed to the battle room's load.
// The room plan includes the art a battle group's monsters create and switch to, so a group's
// whole set grew by up to 8 tiles; btlentry installs about 35-44 tiles before the room change (none while the soul
// flies), and the rest loaded on the room change frame, with the soul still on the black: 94 -> 187 ms there in
// group 32 on Azahar Old with the console's memory. Its reads keep reading during the flight, and a finished one's
// bytes waited in its slot until the room change released them; the room load then read the same tiles again from
// the SD card, on the game thread.
// So, when the room load starts (ctr_textures.c's CtrTextures_roomLoadedOld calls here, then utfade A's, then the room
// load) and the room is the one btlentry read ahead for (its plan scene's room: the battle room, or a story battle's),
// btlentry's reads still in flight are waited for (BH_WAIT_MS at most: the room load would read the same bytes on the
// game thread), and each finished one's tiles not yet in go in with no time limit, by btlentry's install rules with
// nothing evicted (texture budget, and linear memory above BT_FLOOR after the tile); then the read is released, as the
// room load's releaseReads would. The room change frame isn't presented: the black and the soul stay on screen through
// it. A tile without room is left to the room load, which evicts for its whole set as before. A read of a door (utfade
// A's, in the same slot) is left to utfade A.
// Textures only, as btlentry: no game state, script, timing the game sees or RNG changes; every tile is the same texels
// whenever it loads. Its own appended late sections (late_reserve.ld); it reaches utfade A's room load by its
// assembler name.
#define BH_TEXT __attribute__((noinline, section(".text.bthand_late")))
#define BH_CONST __attribute__((aligned(4), section(".rodata.bthand_in_text")))
#define BH_WAIT_MS 1000u // the most the room load waits for btlentry's reads in flight
void CtrBtHand_roomLoad(CtrTextureCache* cache, Runner* runner);
void bhUtfadeRoomLoad(CtrTextureCache* cache, Runner* runner) __asm__("CtrUtfadeA_roomLoad");
static const char bhLog[] BH_CONST =
    "Battle entry (bthand): group %ld: %u of %u reads finished at the room load (waited %.1f ms), %u more tiles in "
    "(%u without room left to the load), %.1f ms in all\n";

BH_TEXT void CtrBtHand_roomLoad(CtrTextureCache* cache, Runner* runner) {
    RoomPlanScene s;
    if (bt.scene != nullptr && bt.cache == cache && cache->reader != nullptr && runner != nullptr &&
        (memcpy(&s, bt.scene, sizeof(s)), s.room == (uint32_t) runner->currentRoomIndex)) {
        uint64_t start = svcGetSystemTick(), tick = SYSCLOCK_ARM11 / 1000u;
        for (;;) {
            bool waiting = false;
            for (uint32_t k = 0; BT_READS > k; k++) {
                CtrTileRead* read = bt.read[k];
                if (read != nullptr && ua.read[k] != read && cache->pages[bt.page[k]].read == read && !uaFinished(cache->reader, read))
                    waiting = true;
            }
            if (!waiting || svcGetSystemTick() - start >= (uint64_t) BH_WAIT_MS * tick) break;
            svcSleepThread(UA_SLICE_NS);
        }
        uint64_t waited = svcGetSystemTick() - start;
        uint32_t reads = 0, finished = 0, in = 0, noRoom = 0;
        for (uint32_t k = 0; BT_READS > k; k++) {
            CtrTileRead* read = bt.read[k];
            if (read == nullptr || ua.read[k] == read) continue;
            CtrPage* page = &cache->pages[bt.page[k]];
            if (page->read != read) continue; // the cache took it
            reads++;
            if (!uaFinished(cache->reader, read)) continue; // left to the room load's releaseReads
            finished++;
            const CtrPageLayout* layout = &read->view.layout;
            bool allowed = CtrMemory_allowRelief(false);
            if (read->headerOk && !page->layoutKnown && (page->tiles = calloc((size_t) (layout->tilesX * layout->tilesY), sizeof(CtrTile))) != nullptr) {
                page->width = layout->width;
                page->height = layout->height;
                page->tileW = layout->tileW;
                page->tileH = layout->tileH;
                page->tilesX = layout->tilesX;
                page->tilesY = layout->tilesY;
                page->layoutKnown = true;
            }
            CtrMemory_allowRelief(allowed);
            if (read->headerOk && page->layoutKnown && !page->packInfo && page->width == layout->width && page->height == layout->height &&
                page->tileW == layout->tileW && page->tileH == layout->tileH && page->tilesX == layout->tilesX && page->tilesY == layout->tilesY) {
                for (int32_t i = 0; page->tilesX * page->tilesY > i; i++) {
                    CtrTile* each = &page->tiles[i];
                    each->format = layout->formats[i];
                    each->offset = read->view.tileOffset[i];
                    each->size = read->view.tileSize[i];
                    each->checksum = read->view.tileChecksum[i];
                }
                page->formatsKnown = true;
                page->packInfo = true;
                page->cacheFile = CTR_CACHE_FILE_VALID;
            }
            for (uint32_t t = bt.next[k]; CTR_PAGE_MAX_TILES > t; t++) {
                if (!read->want[t]) continue;
                CtrTile* tile = page->packInfo && t < (uint32_t) (page->tilesX * page->tilesY) ? &page->tiles[t] : nullptr;
                if (tile == nullptr || tile->valid || tile->reserved || !read->headerOk || read->data == nullptr ||
                    read->tileAt[t] == CTR_READ_NOT_READ || tile->offset != read->view.tileOffset[t] || tile->size != read->view.tileSize[t])
                    continue;
                uint32_t bytes = (uint32_t) page->tileW * (uint32_t) page->tileH * CtrPack_texelBytes((CtrTileFormat) tile->format);
                uint32_t linear = linearSpaceFree();
                if (cache->residentBytes + bytes > cache->budgetBytes || BT_FLOOR > linear || linear - BT_FLOOR < bytes ||
                    !C3D_TexInit(&tile->tex, (u16) page->tileW, (u16) page->tileH, CtrPack_gpuFormat((CtrTileFormat) tile->format))) {
                    noRoom++;
                    continue;
                }
                if (tile->tex.size != bytes || BT_FLOOR > linearSpaceFree()) { // utfade A's r220 F1: the floor after it too
                    C3D_TexDelete(&tile->tex);
                    noRoom++;
                    continue;
                }
                C3D_TexSetFilter(&tile->tex, GPU_NEAREST, GPU_NEAREST);
                C3D_TexSetWrap(&tile->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
                tile->reserved = true; // btlentry's btReserve: installTile takes it as allocated
                page->bytes += bytes;
                cache->residentBytes += bytes;
                in += CtrTextures_btlentryInstall(cache, page, (int32_t) t);
            }
            CtrTextures_btlentryInstall(cache, page, -1); // released: frees a reserved texture whose install failed
            bt.read[k] = nullptr;
        }
        if (reads > 0)
            logInfo(bhLog, (long) bt.group, (unsigned) finished, (unsigned) reads, (double) waited / (double) tick, (unsigned) in,
                    (unsigned) noRoom, (double) (svcGetSystemTick() - start) / (double) tick);
    }
    bhUtfadeRoomLoad(cache, runner);
}
// ---- storyentry (UNDERTALE Old): the battle room's load, before bthand.
// A New Home story battle's room change comes while the soul still flies (the story battler's room change at about frame
// 21, the soul's 17-frame flight from about frame 11: on PC it never lands either), so btlentry never placed its code
// read (btMoving holds it while the soul moves) and the room change released it: the room load read the same
// code again from the SD card (38 groups, 146 KB, 108 ms on the room change frame). And bthand left
// a finished tile without room in the texture budget or linear memory to the room load, which read it again from the
// card (15 of group 48's, 4 of group 58's). So, when the room load starts (ctr_textures.c's
// CtrTextures_roomLoadedOld calls here, then bthand, then utfade A) and the room is the one btlentry read ahead for:
//   1. btlentry's reads in flight, its code read too (not a door's: utfade A owns that), are waited for, BH_WAIT_MS at
//      most (bthand's wait then finds them finished);
//   2. the code read's groups not yet in memory are placed (btPlaceCode), and the read released;
//   3. room is made for the finished reads' tiles that bthand will install (CtrStoryEntry_makeRoom, z_storyentry.c:
//      the eviction the room load's whole set makes a moment later anyway, never a tile of the scene read).
// The room change frame isn't presented. And before it, during every battle's encounter (CtrStoryEntry_flight, which the
// collector and btMoving call), btlentry's finished reads are installed and its code read
// placed, ST_INSTALL_MS a frame, so the room change frame has less left to do. Textures and code bytes only: no game
// state, script, timing the game sees or RNG changes; every tile is the same texels and every code group the same bytes
// whenever it loads.
// Its state is btlentry's bt and utfade A's ua: no bss is added.
#ifdef ENABLE_WAD16 // AAC inputs: an explicit guard (test_aacslot_shared.py)
#define ST_TEXT __attribute__((noinline, section(".aacout.text.storyentry")))
// Constants in the text input (its own name with the assembler flags and a comment mark after it, so the compiler sees
// another section and takes no type conflict with the code): the AAC rodata slot ends in N8a release-only inputs.
#define ST_CONST __attribute__((aligned(4), section(".aacout.text.storyentry,\"ax\",%progbits @")))
#endif
void CtrStoryEntry_roomLoad(CtrTextureCache* cache, Runner* runner);
bool CtrStoryEntry_flightBody(bool flying);
bool CtrStoryEntry_makeRoom(CtrTextureCache* cache, const uint8_t* scene, uint64_t bytes, uint32_t floor); // z_storyentry.c
static const char stLog[] ST_CONST =
    "Battle entry (storyentry): group %ld: waited %.1f ms; code %u groups (%u KB) placed; %u KB evicted for %u KB of "
    "read tiles%s; in flight %u tiles installed, %u code groups placed, %.1f ms most a frame, %.1f ms the costliest\n";
static const char stNoRoom[] ST_CONST = ", still without room";

// A+1 and A+2. A story battle's room change comes mid-flight, so its room load is the hold the player
// sees; a normal battle's room load holds the soul on the black (Mettaton's disco entry: 51 vblanks on
// the Old 2DS, 32 with these installs in its encounter). The collector calls here once a frame (its one install pass;
// flying: btMoving's test, the soul's flight), within one slice from the collector's entry (ua.sliceStart, utfade A's
// too): ST_INSTALL_MS for the story battle's scene and BT_INSTALL_MS for any other. A unit (all of it, from before its
// room is made to after its install or placing) goes in only while the frame's time so far plus its charge (the
// costliest install or placing yet, never under UA_UNIT_MS; a tile that found no room is not timed) fits; none goes in
// free. An ordinary encounter's frames still draw the field: at 12 ms, Lesser Dog's encounter in the snow puzzle room
// held two frames 3 vblanks on the Old 2DS, so it takes the collector's own install budget:
//
//
//   A+2  btlentry's finished code read placed (btPlaceCode), so the collector's btQueueCode later in this frame queues
//        the next: the battle room's code is read during the flight, not on the room change frame;
//   A+1  btlentry's finished tile reads installed (bthand's checks and steps), a read through released and its slot
//        freed for the collector's next read. A tile without room ends the read's installs here, left to the room load.
//        Room is made (as the room load makes it, never a tile of the scene) only while a story battle's soul flies;
//        before it, and in any other encounter, the room's still drawn tiles stay and eviction is the cut's.
// Only while btlentry has a scene of this room visit (a room change or restart clears bt.scene first) and the room isn't
// the scene's yet: then true, and the collector places no code itself. A read or code read utfade A owns (ua.read,
// ua.code) is never touched here. Once a story battle is in its room, the collector works as it does anywhere else.
// The collector calls it by an assembler alias (CtrStoryEntry_flight, after it), as utfade A's CtrUtfadeA_finished: a
// call edge to a function defined in this file changed the order gcc emits btlentry's late functions in (in the Old
// release build the collector and btMoving moved), an external name does not.
static inline __attribute__((always_inline)) bool stFits(uint64_t budget) {
    uint64_t unit = (uint64_t) UA_UNIT_MS * (SYSCLOCK_ARM11 / 1000u);
    if (bt.tileTicks > unit) unit = bt.tileTicks;
    return budget >= svcGetSystemTick() - ua.sliceStart + unit;
}
__attribute__((noipa, used)) ST_TEXT bool CtrStoryEntry_flightBody(bool flying) {
    CtrTextureCache* cache = (CtrTextureCache*) bt.cache;
    const Runner* runner = cache != nullptr ? cache->runner : nullptr;
    if (runner == nullptr || cache->reader == nullptr || bt.roomStart != cache->roomStartFrame || bt.scene == nullptr) return false;
    RoomPlanScene s;
    memcpy(&s, bt.scene, sizeof(s));
    if (s.room == (uint32_t) runner->currentRoomIndex) return false;
    bool story = s.room == (uint32_t) bt.storyRoom, evict = story && flying;
    uint64_t start = svcGetSystemTick();
    uint64_t budget = (uint64_t) (story ? ST_INSTALL_MS : BT_INSTALL_MS) * (SYSCLOCK_ARM11 / 1000u);
    uint32_t units = 0;
    CtrTileRead* code = bt.codeRead;
    if (code != nullptr && !ua.code && uaFinished(cache->reader, code) && stFits(budget)) {
        uint32_t took = btPlaceCode(cache, code);
        if (took > bt.tileTicks) bt.tileTicks = took;
        units++;
    }
    bool over = false;
    for (uint32_t k = 0; BT_READS > k && !over; k++) {
        CtrTileRead* read = bt.read[k];
        if (read == nullptr || ua.read[k] == read || bt.dropped[k]) continue;
        CtrPage* page = &cache->pages[bt.page[k]];
        if (page->read != read || !uaFinished(cache->reader, read)) continue;
        const CtrPageLayout* layout = &read->view.layout;
        bool allowed = CtrMemory_allowRelief(false);
        if (read->headerOk && !page->layoutKnown && (page->tiles = calloc((size_t) (layout->tilesX * layout->tilesY), sizeof(CtrTile))) != nullptr) {
            page->width = layout->width;
            page->height = layout->height;
            page->tileW = layout->tileW;
            page->tileH = layout->tileH;
            page->tilesX = layout->tilesX;
            page->tilesY = layout->tilesY;
            page->layoutKnown = true;
        }
        CtrMemory_allowRelief(allowed);
        if (read->headerOk && page->layoutKnown && !page->packInfo && page->width == layout->width && page->height == layout->height &&
            page->tileW == layout->tileW && page->tileH == layout->tileH && page->tilesX == layout->tilesX && page->tilesY == layout->tilesY) {
            for (int32_t i = 0; page->tilesX * page->tilesY > i; i++) {
                CtrTile* each = &page->tiles[i];
                each->format = layout->formats[i];
                each->offset = read->view.tileOffset[i];
                each->size = read->view.tileSize[i];
                each->checksum = read->view.tileChecksum[i];
            }
            page->formatsKnown = true;
            page->packInfo = true;
            page->cacheFile = CTR_CACHE_FILE_VALID;
        }
        uint32_t t = bt.next[k];
        for (; CTR_PAGE_MAX_TILES > t; t++) {
            if (!read->want[t]) continue;
            CtrTile* tile = page->packInfo && t < (uint32_t) (page->tilesX * page->tilesY) ? &page->tiles[t] : nullptr;
            if (tile == nullptr || tile->valid || tile->reserved || !read->headerOk || read->data == nullptr ||
                read->tileAt[t] == CTR_READ_NOT_READ || tile->offset != read->view.tileOffset[t] || tile->size != read->view.tileSize[t])
                continue;
            if (!stFits(budget)) {
                over = true;
                break;
            }
            uint64_t before = svcGetSystemTick();
            units++;
            uint32_t bytes = (uint32_t) page->tileW * (uint32_t) page->tileH * CtrPack_texelBytes((CtrTileFormat) tile->format);
            uint32_t linear = linearSpaceFree();
            bool room = (cache->residentBytes + bytes <= cache->budgetBytes && linear >= BT_FLOOR && linear - BT_FLOOR >= bytes) ||
                        (evict && CtrStoryEntry_makeRoom(cache, bt.scene, bytes, BT_FLOOR));
            if (room && !C3D_TexInit(&tile->tex, (u16) page->tileW, (u16) page->tileH, CtrPack_gpuFormat((CtrTileFormat) tile->format))) {
                room = false;
            } else if (room && (tile->tex.size != bytes || BT_FLOOR > linearSpaceFree())) { // utfade A's r220 F1: the floor after it too
                C3D_TexDelete(&tile->tex);
                room = false;
            }
            if (room) {
                C3D_TexSetFilter(&tile->tex, GPU_NEAREST, GPU_NEAREST);
                C3D_TexSetWrap(&tile->tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
                tile->reserved = true; // btlentry's btReserve: installTile takes it as allocated
                page->bytes += bytes;
                cache->residentBytes += bytes;
                bt.installed += CtrTextures_btlentryInstall(cache, page, (int32_t) t);
                uint32_t took = (uint32_t) (svcGetSystemTick() - before); // only an install is timed
                if (took > bt.tileTicks) bt.tileTicks = took;
            }
            if (!room) {
                bt.dropped[k] = true; // the rest of this read is the room load's (its room made there, then bthand)
                break;
            }
        }
        bt.next[k] = (uint16_t) t;
        if (CTR_PAGE_MAX_TILES == t) { // through: released (a texture reserved and left uninstalled freed), its slot free
            CtrTextures_btlentryInstall(cache, page, -1);
            bt.read[k] = nullptr;
        }
    }
    if (units > 0) {
        uint32_t total = (uint32_t) (svcGetSystemTick() - start);
        bt.installTicks += total;
        if (total > bt.maxTicks) bt.maxTicks = total;
    }
    return true;
}
__asm__(".global CtrStoryEntry_flight\n\t.type CtrStoryEntry_flight, %function\n\t.set CtrStoryEntry_flight, CtrStoryEntry_flightBody");

// The destination's room-load passes run before the collector clears the source visit.
// The texture prefetch between those passes has already stamped the new visit.
int32_t CtrStoryEntry_roomGroup(const Runner* runner);
__attribute__((noinline, section(".text_storyhitch"))) int32_t CtrStoryEntry_roomGroup(const Runner* runner) {
    const CtrTextureCache* cache = bt.cache;
    if (runner == nullptr || cache == nullptr || cache->runner != runner || bt.namesOf != runner->dataWin ||
        bt.scene == nullptr || bt.group < 0 || bt.storyRoom < 0 || runner->currentRoomIndex != bt.storyRoom ||
        (cache->roomStartFrame != bt.roomStart && cache->roomStartFrame != cache->frame))
        return -1;
    RoomPlanScene scene;
    memcpy(&scene, bt.scene, sizeof(scene));
    return scene.room == (uint32_t) bt.storyRoom && scene.sub == (uint32_t) bt.group ? bt.group : -1;
}

const uint8_t* CtrStoryEntry_scene(Runner* runner, const uint8_t* plan, int32_t room, int32_t* group); // z_storyentry.c

// Keep the existing collector slot. Inspect the approach after the stock collector has run.
bool CtrStoryEntry_readPrivateHeader(CtrTileRead* read, const CtrPackKey* key,
                                     const uint8_t* data, size_t size);
ST_READ_BODY bool CtrStoryEntry_readPrivateHeader(CtrTileRead* read, const CtrPackKey* key,
                                                 const uint8_t* data, size_t size) {
    if (read->pageId != BT_CODE_PAGE)
        return CtrPack_parseHeader(data, size, key, read->blobOffset, read->blobSize, &read->view);
    if (size < sizeof(uint32_t)) return false;
    uint32_t magic;
    memcpy(&magic, data, sizeof(magic));
    return magic == BT_CODE_MAGIC;
}

static ST_READ_BODY void stCollectWalk(CtrTextureCache* cache, bool drop) {
    CtrFlowstream_collect(cache, drop);
    ua.shield = false;
    extern void walkProbe(CtrTextureCache* cache, bool battle, int32_t group, bool drop);
    walkProbe(cache, bt.scene != nullptr || uaBattle(cache->runner), bt.group, drop);
    ua.shield = true;
}

/* Stage private reads on approach and release unclaimed requests on retreat. */
#define SW_TEXT __attribute__((noinline, section(".text_storyhitch_tail")))
#define SW_REPORT_SLOT __attribute__((noipa, no_reorder, section(".text_storyhitch_heap_skip")))
#define SW_CONST __attribute__((used, no_reorder, section(".rodata_storyhitch_heap_skip")))
#define SW_DETAIL __attribute__((noipa, section(".text_storyhitch_report")))
#define SW_DETAIL_CONST __attribute__((section(".rodata_storyhitch_report")))
#define SW_CODE_BATCHES 7u
#define SW_MAX_BYTES (1280u * 1024u)

static struct {
    CtrTileReader* reader;
    const uint8_t* scene;
    uint32_t visit;
    CtrTileRead* tiles[BT_READS];
    CtrTileRead* codes[SW_CODE_BATCHES];
    uint32_t groups[SW_CODE_BATCHES];
    uint32_t tileCount, codeCount, codeAt;
    bool tilesDone;
    bool heapSkipped;
    bool queueRefused, privateLimit; // use the trailing padding; reset on release
} sw __attribute__((section(".bss_storyhitch,\"aw\",%nobits @")));

void walkStage(CtrTextureCache* cache, int32_t encounter);

static const char stStageSkipText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk stage skip: heap\n";
#ifdef CTRPORT_STORYHITCH_WALK_LOG
static const char stStageCancelText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk stage cancel: %u page and %u code reads\n";
#endif
static const char stStageConfirmText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk stage confirm: %u pages and %u code groups in %.2f ms\n";

// These literals follow the shipped ELF order.
static const char stHeapSkipLog[] SW_CONST =
    "%.*s [fallback] BTL_K6_HEAP_SKIP unexpected total=%u\n";
static const char swQueueDecline[] SW_CONST = " BTL_K6_QUEUE_REFUSED";
static const char swNone[] SW_CONST = " none";
static const char swReadPending[] SW_CONST = " BTL_K6_READ_UNFINISHED";
static const char swBudgetDecline[] SW_CONST = " BTL_K6_PLACE_BUDGET";
static const char swHandoffBusy[] SW_CONST = " BTL_K6_HANDOFF_BUSY";
static const char swPrivateLimit[] SW_CONST = " BTL_K6_PRIVATE_LIMIT";
static const char swCodeMissing[] SW_CONST = " BTL_K6_CODE_DEFERRED";
static const char swNewline[] SW_CONST = "\n";
static const char swConfirmStatus[] SW_CONST =
    "%.*s; %u of %u planned groups; declines:%s%s%s%s%s%s%s\n";
static const char swHeapSkip[] SW_CONST = "BTL_K6_HEAP_SKIP";
static const char swNoStage[] SW_CONST = "BTL_K6_NO_STAGE";
static const char swConfirmNone[] SW_CONST = "K6 walk stage confirm: 0 of %u planned groups; decline: %s\n";
static const char stHeapSkipPerf[] SW_CONST = "[perf] fallbacks BTL_K6_HEAP_SKIP unexpected total=%u\n";

static SW_REPORT_SLOT void swNoteHeapSkip(const char* message);
static SW_REPORT_SLOT bool swQueuePrivate(CtrTileReader* reader, CtrTileRead* read);
static void swLogConfirm(const char* format, unsigned pages, unsigned placed, double ms);
static SW_REPORT_SLOT void swConfirm(CtrTextureCache* cache, const uint8_t* scene);

static SW_TEXT void swRelease(void) {
    for (uint32_t i = 0; i < sw.tileCount; i++) CtrTileReader_releasePrivate(sw.reader, sw.tiles[i]);
    for (uint32_t i = 0; i < sw.codeCount; i++) CtrTileReader_releasePrivate(sw.reader, sw.codes[i]);
    memset(&sw, 0, sizeof(sw));
}

static SW_TEXT void swSkipHeap(void) {
    CtrTileReader* reader = sw.reader;
    const uint8_t* scene = sw.scene;
    uint32_t visit = sw.visit;
    swRelease();
    sw.reader = reader;
    sw.scene = scene;
    sw.visit = visit;
    sw.heapSkipped = true;
    swNoteHeapSkip(stStageSkipText);
}

static SW_TEXT bool swHasHeapRefusal(void) {
    for (uint32_t i = 0; i < sw.tileCount; i++)
        if (uaFinished(sw.reader, sw.tiles[i]) && sw.tiles[i]->privateState == CTR_PRIVATE_HEAP_REFUSED) return true;
    for (uint32_t i = 0; i < sw.codeCount; i++)
        if (uaFinished(sw.reader, sw.codes[i]) && sw.codes[i]->privateState == CTR_PRIVATE_HEAP_REFUSED) return true;
    return false;
}

void CtrStoryEntry_stopReader(CtrTileReader* reader);
SW_TEXT void CtrStoryEntry_stopReader(CtrTileReader* reader) {
    if (sw.reader == reader && reader != nullptr) swRelease();
    CtrQuickAhead_stop(reader); CtrTileReader_stop(reader);
}

static SW_TEXT CtrTileRead* swNewRead(void) {
    bool allowed = CtrMemory_allowRelief(false);
    CtrTileRead* read = CtrTileReader_newRead();
    CtrMemory_allowRelief(allowed);
    return read;
}

static SW_TEXT CtrTileRead* swTile(CtrTextureCache* cache, const RoomPlanScene* scene) {
    const uint8_t* entries = sw.scene + sizeof(*scene);
    CtrTileRead* read = nullptr;
    for (uint32_t i = 0; i < scene->tileCount; i++) {
        uint32_t entry;
        memcpy(&entry, entries + i * 4u, sizeof(entry));
        CtrPage* page = nullptr;
        uint32_t tile = 0;
        if (!btReadable(cache, entry, &page, &tile)) continue;
        uint32_t pageId = (uint32_t) (page - cache->pages);
        if (read == nullptr) {
            bool staged = false;
            for (uint32_t j = 0; j < sw.tileCount; j++) {
                if (sw.tiles[j]->pageId == pageId) staged = true;
            }
            if (staged) continue;
            if (!btHeapFor(CTR_PRIVATE_MAX_BYTES) || (read = swNewRead()) == nullptr) {
                swSkipHeap();
                return nullptr;
            }
            read->pageId = pageId;
            const Texture* texture = &cache->dataWin->txtr.textures[pageId];
            read->blobOffset = texture->blobOffset;
            read->blobSize = texture->blobSize;
        }
        if (read->pageId == pageId) read->want[tile] = true;
    }
    return read;
}

static SW_TEXT CtrTileRead* swCodeRead(const DataWin* dw, const uint8_t* scene, uint32_t* cursor, uint32_t* count,
                                      bool* heapRefused) {
    uint32_t g = btNextGroup(dw, scene, *cursor, nullptr);
    if (g == UINT32_MAX) {
        *cursor = UINT32_MAX;
        return nullptr;
    }
    CtrTileRead* read = swNewRead();
    if (read == nullptr) {
        if (heapRefused != nullptr) *heapRefused = true;
        return nullptr;
    }
    // The runs, as a page of one column: run r is tile r, at its offset in the file.
    uint32_t base = (uint32_t) dw->bytecodeBufferBase;
    uint32_t groups = 0, total = 0, row = 0, runStart = 0, runEnd = 0;
    while (g != UINT32_MAX && CTR_PAGE_MAX_TILES > groups) {
        uint32_t start = dw->codeBlobs[g].absoluteOffset, end = btGroupEnd(dw, g);
        bool join = groups > 0 && runEnd + BT_CODE_GAP >= start;
        uint32_t add = end - (join ? runEnd : start);
        if (total + add > BT_CODE_BYTES || (!join && groups > 0 && row + 1u == BT_CODE_SPANS)) break;
        total += add;
        if (!join && groups > 0) row++;
        if (!join) runStart = start;
        runEnd = end;
        read->want[row] = true;
        read->view.tileOffset[row] = BT_CODE_HEADER + runStart - base;
        read->view.tileSize[row] = runEnd - runStart;
        read->dstSize[groups] = g; // dst stays nullptr: nothing is decoded
        read->dstFormat[groups++] = (uint8_t) row;
        g = btNextGroup(dw, scene, end, nullptr);
    }
    *cursor = groups > 0 ? runEnd : dw->codeBlobs[g].absoluteOffset + 1u; // a group alone over BT_CODE_BYTES is left
    if (groups == 0) {
        free(read);
        return nullptr;
    }
    read->view.layout.tilesX = 1;
    read->view.layout.tilesY = (int32_t) row + 1;
    read->view.totalSize = BT_CODE_HEADER + dw->codeStats.totalBytes;
    read->pageId = BT_CODE_PAGE;
    *count = groups;
    return read;
}

SW_TEXT void walkStage(CtrTextureCache* cache, int32_t encounter) {
    if (sw.reader != nullptr && (cache->reader != sw.reader || cache->roomStartFrame != sw.visit))
        swRelease();
    if (encounter < 0) {
        if (sw.reader != nullptr) {
#ifdef CTRPORT_STORYHITCH_WALK_LOG
            logInfo(stStageCancelText,
                (unsigned) sw.tileCount, (unsigned) sw.codeCount);
#endif
            swRelease();
        }
        return;
    }
    if (sw.reader == nullptr) {
        const uint8_t* plan = RoomPlan_utstallPlan(cache);
        if (plan == nullptr) return;
        const uint8_t* scene = btFindScene(plan, 0x8100 + encounter);
        if (scene == nullptr) return;
        sw.reader = cache->reader;
        sw.scene = scene;
        sw.visit = cache->roomStartFrame;
    }
    if (sw.heapSkipped) return;
    if (swHasHeapRefusal()) {
        swSkipHeap();
        return;
    }
    uint32_t bytes = 0;
    for (uint32_t i = 0; i < sw.tileCount; i++) {
        if (!uaFinished(sw.reader, sw.tiles[i])) return;
        bytes += sw.tiles[i]->bytes;
    }
    for (uint32_t i = 0; i < sw.codeCount; i++) {
        if (!uaFinished(sw.reader, sw.codes[i])) return;
        bytes += sw.codes[i]->bytes;
    }
    if (cache->fillPending) return;
    RoomPlanScene scene;
    memcpy(&scene, sw.scene, sizeof(scene));
    if (!sw.tilesDone && sw.tileCount < BT_READS && bytes + CTR_PRIVATE_MAX_BYTES <= SW_MAX_BYTES) {
        CtrTileRead* read = swTile(cache, &scene);
        if (read != nullptr) {
            if (swQueuePrivate(sw.reader, read)) sw.tiles[sw.tileCount++] = read;
            else CtrTileReader_releasePrivate(sw.reader, read);
            return;
        }
        if (sw.heapSkipped) return;
        sw.tilesDone = true;
    }
    if (sw.codeCount == SW_CODE_BATCHES || bytes + BT_CODE_BYTES > SW_MAX_BYTES ||
        sw.codeAt == UINT32_MAX || bt.codeOf != cache->dataWin || cache->dataWin->codeBlobs == nullptr) return;
    if (!btHeapFor(BT_CODE_BYTES)) {
        swSkipHeap();
        return;
    }
    uint32_t next = sw.codeAt, groups = 0;
    bool heapRefused = false;
    CtrTileRead* read = swCodeRead(cache->dataWin, sw.scene, &next, &groups, &heapRefused);
    if (heapRefused) {
        swSkipHeap();
    } else if (read == nullptr) {
        sw.codeAt = next;
    } else if (swQueuePrivate(sw.reader, read)) {
        sw.codeAt = next;
        sw.codes[sw.codeCount] = read;
        sw.groups[sw.codeCount++] = groups;
    } else {
        CtrTileReader_releasePrivate(sw.reader, read);
    }
}

static SW_TEXT void stUseWalkReads(CtrTextureCache* cache, const uint8_t* scene) {
    if (sw.reader == nullptr) return;
    if (sw.scene != scene || sw.reader != cache->reader || sw.visit != cache->roomStartFrame) {
        swRelease();
        return;
    }
    if (sw.heapSkipped || swHasHeapRefusal()) {
        if (!sw.heapSkipped) swSkipHeap();
        swRelease();
        return;
    }
    uint32_t pages = 0;
    for (uint32_t i = 0; i < sw.tileCount; i++) {
        CtrTileRead* read = sw.tiles[i];
        CtrPage* page = &cache->pages[read->pageId];
        if (page->read != nullptr || page->packed != nullptr || !uaFinished(sw.reader, read) ||
            !read->headerOk || read->data == nullptr) continue;
        uint32_t slot = 0;
        while (slot < BT_READS && bt.read[slot] != nullptr) slot++;
        if (slot == BT_READS) break;
        page->read = read;
        bt.read[slot] = read;
        bt.page[slot] = read->pageId;
        bt.next[slot] = 0;
        bt.dropped[slot] = false;
        sw.tiles[i] = nullptr;
        bt.reads++;
        pages++;
    }

    uint64_t start = svcGetSystemTick(), longest = 0;
    uint64_t budget = BT_INSTALL_MS * (SYSCLOCK_ARM11 / 1000u);
    uint32_t before = bt.codePlaced;
    for (uint32_t i = 0; i < sw.codeCount && bt.codeRead == nullptr; i++) {
        CtrTileRead* read = sw.codes[i];
        if (svcGetSystemTick() - start + longest >= budget || !uaFinished(sw.reader, read)) break;
        bt.codeGroups = sw.groups[i];
        uint32_t cost = btPlaceCode(cache, read);
        sw.codes[i] = nullptr;
        bt.codeReads++;
        if (cost > longest) longest = cost;
    }
    swLogConfirm(stStageConfirmText,
        (unsigned) pages, (unsigned) (bt.codePlaced - before),
        (double) (svcGetSystemTick() - start) / (double) (SYSCLOCK_ARM11 / 1000u));
    swRelease();
}

#ifdef CTRPORT_K6_HEAP_PEAK
void CtrK6Peak_finish(void);
#endif

static ST_READ_BODY const uint8_t* stSelectSceneBody(
    Runner* runner, const uint8_t* plan, int32_t room, int32_t* group) {
    const uint8_t* scene = CtrStoryEntry_scene(runner, plan, room, group);
    // The armed lead-in's installs are the collector's one pass (CtrStoryEntry_flight).
    if (scene != nullptr && *group >= 0 && scene != bt.scene) {
        if (bt.cache != nullptr && bt.cache->runner == runner) swConfirm((CtrTextureCache*) bt.cache, scene);
#ifdef CTRPORT_K6_HEAP_PEAK
        CtrK6Peak_finish();
#endif
    }
    return scene;
}

// Keep the public scene selector as a tail branch to the implementation.
__attribute__((naked, noipa, used, section(".text_storyhitch")))
static const uint8_t* stSelectScene(Runner*, const uint8_t*, int32_t, int32_t*) {
    __asm__ volatile("b stSelectSceneBody");
}

__asm__(".global CtrStoryEntry_select\n\t.type CtrStoryEntry_select, %function\n\t.set CtrStoryEntry_select, stSelectScene");

ST_TEXT void CtrStoryEntry_roomLoad(CtrTextureCache* cache, Runner* runner) {
    RoomPlanScene s;
    if (bt.scene != nullptr && bt.cache == cache && cache->reader != nullptr && runner != nullptr &&
        (memcpy(&s, bt.scene, sizeof(s)), s.room == (uint32_t) runner->currentRoomIndex)) {
        uint64_t start = svcGetSystemTick(), tick = SYSCLOCK_ARM11 / 1000u;
        CtrTileRead* code = !ua.code ? bt.codeRead : nullptr;
        for (;;) {
            bool waiting = code != nullptr && !uaFinished(cache->reader, code);
            for (uint32_t k = 0; BT_READS > k; k++) {
                CtrTileRead* read = bt.read[k];
                if (read != nullptr && ua.read[k] != read && cache->pages[bt.page[k]].read == read && !uaFinished(cache->reader, read))
                    waiting = true;
            }
            if (!waiting || svcGetSystemTick() - start >= (uint64_t) BH_WAIT_MS * tick) break;
            svcSleepThread(UA_SLICE_NS);
        }
        uint64_t waited = svcGetSystemTick() - start;
        uint32_t placed = bt.codePlaced, placedBytes = bt.codeBytes;
        if (code != nullptr && uaFinished(cache->reader, code)) btPlaceCode(cache, code); // no time limit here
        placed = bt.codePlaced - placed;
        placedBytes = bt.codeBytes - placedBytes;
        // The finished reads' tiles bthand will install (its own tests, before its texture's): their texture bytes.
        uint64_t want = 0;
        for (uint32_t k = 0; BT_READS > k; k++) {
            CtrTileRead* read = bt.read[k];
            if (read == nullptr || ua.read[k] == read) continue;
            CtrPage* page = &cache->pages[bt.page[k]];
            if (page->read != read || !uaFinished(cache->reader, read) || !read->headerOk || read->data == nullptr) continue;
            const CtrPageLayout* layout = &read->view.layout;
            for (uint32_t t = bt.next[k]; CTR_PAGE_MAX_TILES > t && (uint32_t) (layout->tilesX * layout->tilesY) > t; t++) {
                if (!read->want[t] || read->tileAt[t] == CTR_READ_NOT_READ) continue;
                if (page->packInfo && page->tiles != nullptr && (uint32_t) (page->tilesX * page->tilesY) > t &&
                    (page->tiles[t].valid || page->tiles[t].reserved))
                    continue;
                want += (uint64_t) layout->tileW * (uint64_t) layout->tileH * CtrPack_texelBytes((CtrTileFormat) layout->formats[t]);
            }
        }
        uint32_t before = cache->residentBytes;
        bool room = want == 0 || CtrStoryEntry_makeRoom(cache, bt.scene, want, BT_FLOOR);
        if (code != nullptr || want > 0 || bt.maxTicks > 0)
            logInfo(stLog, (long) bt.group, (double) waited / (double) tick, (unsigned) placed, (unsigned) ((placedBytes + 1023u) / 1024u),
                    (unsigned) ((before > cache->residentBytes ? before - cache->residentBytes : 0) / 1024u),
                    (unsigned) ((want + 1023u) / 1024u), room ? stNoRoom + sizeof(stNoRoom) - 1u : stNoRoom, // its NUL: no literal in shared .rodata
                    (unsigned) bt.installed, (unsigned) (bt.codePlaced - placed), (double) bt.maxTicks / (double) tick,
                    (double) bt.tileTicks / (double) tick);
    }
    CtrBtHand_roomLoad(cache, runner);
}

static uint32_t stHeapSkips __attribute__((section(".bss_storyhitch_heap_skip,\"aw\",%nobits @")));
// Called once on the game thread when an approach abandons its private reads.
static SW_REPORT_SLOT void swNoteHeapSkip(const char* message) {
    logInfo(stHeapSkipLog, (int) sizeof(stStageSkipText) - 2, message, (unsigned) ++stHeapSkips);
}

static SW_REPORT_SLOT bool swQueuePrivate(CtrTileReader* reader, CtrTileRead* read) {
    if (CtrTileReader_queuePrivate(reader, read)) return true;
    sw.queueRefused = true;
    return false;
}

static const char swDetailedStatus[] SW_DETAIL_CONST =
    "%.*s; %u of %u planned groups, %u already available, %u deferred; declines:%s%s%s%s%s%s%s%s\n";
static const char swTileDropped[] SW_DETAIL_CONST = " BTL_K6_TILE_READ_DROPPED";

static SW_DETAIL void swLogConfirm(const char* format, unsigned pages, unsigned placed, double ms) {
    RoomPlanScene scene;
    memcpy(&scene, sw.scene, sizeof(scene));
    bool pending = false, dropped = false, blocked = false, placing = false;
    for (uint32_t i = 0; i < sw.tileCount; i++) {
        CtrTileRead* read = sw.tiles[i];
        if (read == nullptr) continue;
        if (!uaFinished(sw.reader, read)) pending = true;
        else if (!read->headerOk || read->data == nullptr) dropped = true;
    }
    for (uint32_t i = 0; i < sw.codeCount; i++) {
        CtrTileRead* read = sw.codes[i];
        if (read == nullptr) continue;
        bool finished = uaFinished(sw.reader, read);
        if (!blocked) {
            // The handoff loop stops at its first unplaced request.
            placing = finished && bt.codeRead == nullptr;
            blocked = true;
        }
        if (!finished) pending = true;
    }
    const DataWin* dw = bt.codeOf;
    uint32_t deferred = scene.codeCount;
    bool limited = false;
    if (dw != nullptr && dw->codeBlobs != nullptr) {
        deferred = 0;
        bool unqueued = btNextGroup(dw, sw.scene, sw.codeAt, &deferred) != UINT32_MAX;
        limited = sw.privateLimit && unqueued;
    }
    // The generator lists each code group once. Drops and failed placements remain deferred.
    unsigned accounted = placed + deferred;
    unsigned available = accounted <= scene.codeCount ? scene.codeCount - accounted : 0;
    bool busy = blocked && bt.codeRead != nullptr;
    // Queue refusal can be retried before the confirm. Flight and the ordinary reader can still finish
    // deferred work, so the timing ledger decides whether a decline actually cost a displayed vblank.
    bool declined = pending || dropped || placing || busy || limited || deferred != 0;
    const char* empty = swNone + sizeof(swNone) - 1;
    char line[112];
    snprintf(line, sizeof(line), format, pages, placed, ms);
    logInfo(swDetailedStatus, (int) strcspn(line, swNewline), line, placed, (unsigned) scene.codeCount,
            available, (unsigned) deferred, sw.queueRefused ? swQueueDecline : empty, pending ? swReadPending : empty,
            dropped ? swTileDropped : empty, placing ? swBudgetDecline : empty, busy ? swHandoffBusy : empty,
            limited ? swPrivateLimit : empty, deferred != 0 ? swCodeMissing : empty,
            !declined && !sw.queueRefused ? swNone : empty);
}

static SW_REPORT_SLOT void swConfirm(CtrTextureCache* cache, const uint8_t* scene) {
    bool matched = sw.reader != nullptr && sw.scene == scene && sw.reader == cache->reader &&
                   sw.visit == cache->roomStartFrame;
    bool heapSkipped = sw.heapSkipped;
    uint32_t heapSkips = stHeapSkips;
    if (matched && !heapSkipped) {
        uint32_t bytes = 0;
        for (uint32_t i = 0; i < sw.tileCount; i++)
            if (uaFinished(sw.reader, sw.tiles[i])) bytes += sw.tiles[i]->bytes;
        for (uint32_t i = 0; i < sw.codeCount; i++)
            if (uaFinished(sw.reader, sw.codes[i])) bytes += sw.codes[i]->bytes;
        sw.privateLimit = sw.codeCount == SW_CODE_BATCHES || bytes + BT_CODE_BYTES > SW_MAX_BYTES;
    }
    stUseWalkReads(cache, scene);
    if (!matched || heapSkipped || heapSkips != stHeapSkips) {
        RoomPlanScene plan;
        memcpy(&plan, scene, sizeof(plan));
        logInfo(swConfirmNone, (unsigned) plan.codeCount, matched ? swHeapSkip : swNoStage);
    }
}

void CtrStoryEntry_logLevelStats(void);
SW_REPORT_SLOT void CtrStoryEntry_logLevelStats(void) {
    CtrPacer_logLevelStats();
    if (stHeapSkips != 0) logInfo(stHeapSkipPerf, (unsigned) stHeapSkips);
}
#endif

// The two defines in this order: test_utfade_a_host.py finds utfade A's block by the other order.
#if defined(CTRPORT_FLOWSTREAM_READ) && defined(ENABLE_WAD16)
// ---- quick ahead (UNDERTALE Old): a quick battle's destination read during its descent.
// In a quick battle, an object placed in the room creates a starter. The starter counts down its alarms for about a
// second, then one of its Alarm events changes room. The reader is idle all that time. The room change's own load then
// reads the battle room's tiles, and its Create events read their code one by one, on the game thread. R147's quick
// battle is the one measured (Old 2DS pairs): 28/27 vblanks at the hand-off, 9/9 with
// the destination read during the descent.
// The plan (tools/roomplan/build_plan.py QUICK_AHEAD) gives each source room it lists a scene keyed (destination,
// QA_SUB + source). It holds what the destination's own load would read that the source's scene and change code don't
// stage (build_plan.py ahead_parts). Its first code entry is the trigger: the starter's room-changing Alarm event. These
// are numbers only, checked with the plan against this data.win. There is no quick ahead (uaDoorDest's -1, as before)
// for a room without such a scene, a trigger that is not run by exactly one object's Alarm event, or no live instance
// of that object with an alarm running.
// Once armed, the scene is utfade A's: its read slots, UA_FLOOR, nothing evicted and its stops. What differs:
//   - Only tiles on pages whose tile table is known are read (a read's bytes are then known before it is made); the
//     others are left to the room load.
//   - Each finished code read is placed in the frame it is seen finished, during the descent (btlentry's place),
//     so the room change's Create events find their code. btlentry's own collect never takes one (the shield).
//   - The room load waits for nothing: it installs and places what has finished and abandons the rest to the reader.
//   - Admission: the heap floor is the reader's whole-start reserve (ctr_tile_reader.c's READER_WHOLE_START_RESERVE:
//     3 MiB on UNDERTALE Old) instead of the promotion reserve (4 MiB), and quick ahead's heap is held to QA_BUDGET,
//     counted as the most newlib may take for each (QA_CHUNK): what stays allocated, kept for the run and never
//     counted down (each arena block taken, code placed in arena space taken before, a page's tile array, each read's
//     file open: QA_OPEN_BYTES), the block list it made (until another replaces it: CtrQuickAhead_list), and the reads
//     of this arm (each read's record and the most its bytes may take, reserved before it is queued, so a read
//     abandoned later is already counted). An arm drops the reads of the arms
//     before it: each was freed by then, or released in flight, which takes at most its own reservation and is freed
//     with it once the reader finishes it (at most the one read the reader is performing, besides QA_BUDGET; every
//     allocation still keeps the floor). The floor keeps one open's heap aside besides (the reader's open being made
//     is not in mallinfo yet). The reader allocates a quick read's bytes only within that reservation and with the
//     floor still left after them (a read abandoned in flight is freed with its bytes by the reader, as any read; one
//     abandoned before is not allocated for). Every quick allocation, on either thread (a read's record, an arena
//     block, a read's bytes), samples the heap and allocates under one lock (qa.heap, held across nothing else: no
//     other lock, no relief, no SD access), so no other quick allocation can land between the floor's check and the
//     allocation it admits. Other allocations (the game's, ordinary reads') are as before and may land between. Heap
//     relief stays off on both threads (a failed allocation goes nowhere else: neither relief nor linear memory),
//     nothing is evicted and no wait is added. A refused or failed read or place is not made, and the room load reads
//     that part as before.
//   - At the reader's stop, a quick code read still held is released first.
#define QA_TEXT __attribute__((noinline, section(".text_quickahead")))
#define QA_CONST __attribute__((aligned(4), section(".rodata_quickahead")))
// Zero-filled (NOBITS): a section name outside .bss.* is PROGBITS by default, and the linker then warns that .bss
// changed type.
#define QA_BSS __attribute__((section(".bss_quickahead,\"aw\",%nobits @")))
#define QA_SUB 0x8400u            // + the source room: a quick-ahead scene's key (build_plan.py QUICK_SUB)
#define QA_BUDGET (256u * 1024u) // quick ahead's heap: what it keeps for the run, and this arm's reads
// The most heap a request of n bytes takes, with devkitARM's newlib (objdump of its armv6k/fpu libc.a, sha256
// 1ebd98e8ac5e9859...): its chunk (n and a 4 B size word, 8 B aligned, 16 B at least: _malloc_r's add #11, cmp #22,
// bic #7), plus the 8 B more a free chunk may have, as a remainder under 16 B is never split off (each of _malloc_r's
// split tests is cmp #15). malloc over 31 B is _memalign_r(32, n): the same chunk, its leading part freed and its
// tail trimmed only past 15 B, so at most 8 B over too; calloc is _malloc_r's. CtrMemory's wrappers add nothing, and
// the pacer arena hands a non-audio thread's request to newlib's.
#define QA_CHUNK(n) (((uint32_t) (n) + 11u < 16u ? 16u : ((uint32_t) (n) + 11u) & ~7u) + 8u)
// The most one open of a file adds to the heap with the libraries this build links (objdump of devkitARM's armv6k/fpu
// libc.a, libsysbase.a 32c565ca89a761a2... and libctru.a 5e72cd24512b5790...: every function reachable from fopen,
// setvbuf, fseek, ftell, fread and fclose): newlib's __sfp takes _malloc_r(496), a glue of 4 FILEs kept after fclose,
// when no FILE is free; libsysbase's __alloc_handle takes malloc(12 + 16) for libctru's sdmc devoptab (and
// ctr_open_files.c's copy of it) while the file is open; an unbuffered file (setvbuf _IONBF: CtrPack_openFile's and
// btOpenCode's) takes nothing more. Each quick tile or code read is charged one (its file may not be open yet).
#define QA_OPEN_BYTES (QA_CHUNK(496u) + QA_CHUNK(12u + 16u))

static struct {
    // The current room's quick scene (nullptr: none), looked up once per plan and room.
    const uint8_t* planOf;
    int32_t roomOf, dest;
    const uint8_t* scene;
    uint16_t trigger;
    // The object whose Alarm event runs the trigger (-1: none, or more than one), once per data.win and trigger.
    const DataWin* ownerOf;
    int32_t ownerFor, owner;
    bool quick; // uaDoorDest's last answer was quick ahead's
    // The run's (the game thread's): spent, everything (for the log); kept, what stays allocated (only the block list's
    // part is counted down);
    uint32_t spent, kept, held; // held: kept and this arm's reads, against QA_BUDGET (set to kept at each arm)
    const void* list; // the code block list kept holds listCost for (compared, never read; nullptr: none)
    uint32_t listCost;
    const CtrTileRead* pendingCode; // the code read CtrQuickAhead_codeRead made, until queued (compared, never read)
    // The reader's refusals, in the run (whichever thread performs).
    uint32_t payBound, payFloor;
    // Every quick allocation's heap sample and allocation, either thread (made at the first arm, before any quick read).
    LightLock heap;
    bool heapReady;
    // An arm's (cleared at each arm):
    bool armed, loading, placing, report;
    int32_t from;
    uint32_t armFrame;
    const uint8_t* blockLo; // the arena block quick ahead took last (its chunk counted when taken)
    const uint8_t* blockHi;
    uint32_t armSpent, reads, readBytes, blocks, blockBytes, olderBytes, early, earlyBytes, earlyReads, refFloor, refBudget,
        heapLeast;
} qa QA_BSS;

#ifdef CTRPORT_STORYFILL
// ---- quick table (measured on an Old 2DS pair: R147 -> R308's room load
// 85 -> 1 ms and its F102 184.4 -> 58.6 ms, pictures and state hashes unchanged).
// While armed, quick ahead reads only tiles on pages whose tile table is known. R147 -> R308's page 23 is not, so the
// room load opens its cache file and reads its header on the game thread, then waits on the reader's read of it.
// Here, from the frame after the arm, the first scene page with no table gets one private read (ctr_tile_reader.c's
// mailbox: taken only while the reader has nothing else queued, and given up as soon as it has): the fixed header,
// then exactly the table it names (at most CTR_PACK_HEADER_MAX bytes and no tile bytes, to the reader's stack),
// checked as the header always is. The file is opened and read through the FS service directly (ctr_tile_reader.c's
// readQuickTable): no stdio and no heap, one attempt only, and only while ctr_open_files.c's count leaves room for
// another kept file (CtrOpenFiles_mayKeep); a failed open is given up, never retried there, and asks no other thread
// to close its files. Only for a page whose cache file is known valid and that the worker is done with (no worker, or
// CtrPackWorker_utstallState's 2: found or packed, its result taken; the worker's DONE is final, so it won't write
// that file again), with no grid, no table, no read and no packed copy. Once finished, it is put in by the regular
// table-to-page path (ctr_textures.c's CtrTextures_quickTable) only while it is still this arm's, cache's, reader's
// and visit's, the page still has no grid or table, no read and no packed copy, its file is still valid, its blob is
// the one read, and the worker is the same one and still done with the page; quick ahead's own tile admission
// (uaQueueTiles) then sees the page tabled in the same collect. A table the page got meanwhile is compared, never
// replaced; a bad one is not read again this arm; one given up (the reader got other work, no room for the file, or
// the open, a read or the FS service's close failed) is made again, at most QT_TRIES reads. If the file's handle could
// not be released, no other table read is made this arm.
// Admission is quick ahead's (qaTake: under qa.heap with relief off, at the floor, within QA_BUDGET, never counted
// down): the read's record, then the page's tile array. The array is allocated before the page is touched, and if
// that fails (the heap's free space in pieces), the page, its blob and its file are left as they were. Cancel, a new
// arm, the room load and the reader's stop take the read back or abandon it to the thread; nothing marks a file or a
// page bad, and nothing waits.
#define QT_TRIES 4u
enum { QT_NOT_READ, QT_UNFINISHED, QT_PUT_IN, QT_SAME, QT_CHANGED, QT_BAD, QT_STALE, QT_REFUSED, QT_GIVEN_UP, QT_RELEASED,
       QT_UNRELEASED };
static struct {
    CtrTileRead* read; // the arm's, until finished and taken, or released
    CtrTileReader* reader;
    // An arm's (cleared at each arm):
    bool queued, done;
    uint8_t outcome, tries;
    int32_t page;
    const CtrTextureCache* cache;
    const CtrPackWorker* worker; // the cache's when the read was made
    uint32_t roomStart, queueFrame, finishFrame;
    const CtrPackView* view; // qtApplyTake's (under qa.heap)
} qt QA_BSS;
static void qtSay(void);
#endif

static const char qaArmLog[] QA_CONST = "Quick ahead: room %ld -> %ld armed at frame %u (trigger code %u, object %ld)\n";
static const char qaStopLog[] QA_CONST = "Quick ahead: room %ld -> %ld stopped (%s) after %u frames\n";
static const char qaLoadLog[] QA_CONST =
    "Quick ahead: room %ld -> %ld at the room load (room %ld, %u frames armed): %u code groups (%u KB) placed during "
    "the descent from %u reads\n";
static const char qaAdmitLog[] QA_CONST =
    "Quick ahead: room %ld -> %ld admission (floor %u KB, budget %u KB): %u reads (%u B reserved), %u arena blocks "
    "(%u B), %u B placed in older arena space; refused %u at the floor, %u for the budget; %u B this arm, %u B in the "
    "run, %u B kept for it; reader refused %u over the reservation, %u at the floor; heap free least %u KB\n";

static QA_TEXT const uint8_t* qaCodes(const uint8_t* scene) {
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    return scene + sizeof(s) + (size_t) s.tileCount * 4u + (((size_t) s.tileCount + 3u) & ~(size_t) 3u);
}

// uaDoorDest's answer when no door fades: the quick scene's destination while a live instance of the trigger's object
// has an alarm running (its room change is still to come), else -1.
QA_TEXT int32_t CtrQuickAhead_dest(Runner* runner) {
    qa.quick = false;
    const uint8_t* plan = ua.cache != nullptr ? RoomPlan_utstallPlan(ua.cache) : nullptr;
    if (plan == nullptr || runner->instancesByExactObject == nullptr) return -1;
    int32_t room = runner->currentRoomIndex;
    if (qa.planOf != plan || qa.roomOf != room) {
        qa.planOf = plan;
        qa.roomOf = room;
        qa.scene = nullptr;
        RoomPlanHeader h;
        memcpy(&h, plan, sizeof(h));
        size_t at = sizeof(h);
        for (uint32_t s = 0; 0 <= room && 0xFFFFu - QA_SUB >= (uint32_t) room && h.sceneCount > s; s++) {
            RoomPlanScene scene;
            memcpy(&scene, plan + at, sizeof(scene));
            if (scene.sub == QA_SUB + (uint32_t) room && scene.codeCount > 0 && (int32_t) scene.room != room) {
                qa.scene = plan + at;
                qa.dest = scene.room;
                memcpy(&qa.trigger, qaCodes(qa.scene), 2);
                break;
            }
            at += RoomPlan_sceneSize(&scene);
        }
    }
    if (qa.scene == nullptr) return -1;
    const DataWin* dw = runner->dataWin;
    if (qa.ownerOf != dw || qa.ownerFor != (int32_t) qa.trigger) {
        qa.ownerOf = dw;
        qa.ownerFor = qa.trigger;
        qa.owner = -1;
        uint32_t owners = 0;
        for (uint32_t o = 0; dw->objt.count > o; o++) {
            const ObjectEventList* alarms = &dw->objt.objects[o].eventLists[EVENT_ALARM];
            bool runs = false;
            for (uint32_t e = 0; alarms->events != nullptr && alarms->eventCount > e; e++) {
                const ObjectEvent* event = &alarms->events[e];
                for (uint32_t a = 0; event->actions != nullptr && event->actionCount > a; a++)
                    runs |= event->actions[a].codeId == (int32_t) qa.trigger;
            }
            if (runs) {
                owners++;
                qa.owner = (int32_t) o;
            }
        }
        if (owners != 1) qa.owner = -1;
    }
    if (0 > qa.owner) return -1;
    Instance** list = runner->instancesByExactObject[qa.owner];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
        const Instance* in = list[j];
        for (uint32_t k = 0; in->active && !in->destroyed && GML_ALARM_COUNT > k; k++) {
            if (0 <= in->alarm[k]) {
                qa.quick = true;
                return qa.dest;
            }
        }
    }
    return -1;
}

// utfade A's scene for dest: the quick scene when uaDoorDest's answer was quick ahead's, else nullptr (its own).
QA_TEXT const uint8_t* CtrQuickAhead_scene(const uint8_t* plan, int32_t dest) {
    return qa.quick && qa.planOf == plan && qa.dest == dest ? qa.scene : nullptr;
}

static QA_TEXT bool qaOurs(void) {
    return qa.armed && ua.scene != nullptr && ua.scene == qa.scene;
}

// Under qa.heap: the whole-start floor, and one open's heap (the reader opens one file at a time, and the one it is
// opening is not in mallinfo yet), still left after chunk more bytes on the heap as it is now (game: the game thread's
// sample, kept as the arm's least).
static QA_TEXT bool qaFloor(uint32_t chunk, bool game) {
    struct mallinfo mi = mallinfo();
    uint32_t used = (uint32_t) mi.uordblks, left = __ctru_heap_size > used ? __ctru_heap_size - used : 0;
    if (game && qa.heapLeast > left) qa.heapLeast = left;
    uint32_t floor = CtrTileReader_wholeStartReserve() + QA_OPEN_BYTES;
    return floor <= left && left - floor >= chunk;
}

// A read's (this arm's, dropped at the next arm).
static QA_TEXT void qaSpend(uint32_t bytes) {
    qa.spent += bytes;
    qa.armSpent += bytes;
    qa.held += bytes;
}

// What stays allocated: kept for the run.
static QA_TEXT void qaKeep(uint32_t bytes) {
    qaSpend(bytes);
    qa.kept += bytes;
}

// The game thread's quick allocation of cost bytes (newlib chunks; budget counted by the caller): admitted at the
// floor and within the budget, and made by take, under qa.heap with relief off; refusals counted.
static QA_TEXT void* qaTake(uint32_t cost, void* (*take)(uint32_t), uint32_t bytes) {
    bool allowed = CtrMemory_allowRelief(false);
    LightLock_Lock(&qa.heap);
    bool floor = qaFloor(cost, true), budget = QA_BUDGET - qa.held >= cost;
    void* made = floor && budget ? take(bytes) : nullptr;
    LightLock_Unlock(&qa.heap);
    CtrMemory_allowRelief(allowed);
    if (!floor) qa.refFloor++;
    else if (!budget) qa.refBudget++;
    return made;
}

static QA_TEXT void* qaRecord(uint32_t bytes) {
    (void) bytes;
    return CtrTileReader_newRead();
}

static QA_TEXT void* qaMalloc(uint32_t bytes) {
    return malloc(bytes);
}

static QA_TEXT CtrTileRead* qaNewRead(uint32_t cost) {
    CtrTileRead* read = qaTake(cost, qaRecord, 0);
    if (read != nullptr) qa.reads++;
    return read;
}

// uaReadable's: while armed, only a page whose tile table is known (a read's bytes known before it is made).
QA_TEXT bool CtrQuickAhead_tabled(const CtrPage* page) {
    return !qaOurs() || (page->layoutKnown && page->packInfo);
}

// uaQueueTiles's read of the tiles want[0..tiles) of page (size: their compressed bytes): utfade A's own when not
// armed. Armed: the most the reader will allocate for them, as perform counts it (each tile row's run from its first
// wanted tile to its last), is reserved with the read's record, then marked on the read before it is queued.
QA_TEXT CtrTileRead* CtrQuickAhead_tileRead(const CtrPage* page, const uint8_t* want, uint32_t tiles, uint32_t size) {
    if (!qaOurs()) return uaNewRead(size);
    uint32_t span = 0;
    for (int32_t ty = 0; page->tilesY > ty; ty++) {
        int32_t first = -1, last = -1;
        for (uint32_t j = 0; tiles > j; j++) {
            int32_t i = want[j];
            if (i / page->tilesX != ty || page->tiles[i].size == 0) continue;
            if (0 > first || first > i) first = i;
            if (i > last) last = i;
        }
        if (0 <= first) span += page->tiles[last].offset + page->tiles[last].size - page->tiles[first].offset;
    }
    uint32_t cost = QA_CHUNK(sizeof(CtrTileRead)) + QA_OPEN_BYTES + QA_CHUNK(span);
    CtrTileRead* read = span > 0 ? qaNewRead(cost) : nullptr;
    if (read == nullptr) return nullptr;
    qaKeep(QA_OPEN_BYTES); qaSpend(cost - QA_OPEN_BYTES);
    qa.readBytes += span;
    read->quickPayload = span;
    return read;
}

// uaQueueCode's code read: utfade A's own when not armed. Armed: admitted for its record, its open and the most a code
// read takes (BT_CODE_BYTES); the record and open counted now, its bytes when CtrQuickAhead_codeQueued knows them.
QA_TEXT CtrTileRead* CtrQuickAhead_codeRead(void) {
    qa.pendingCode = nullptr;
    if (!qaOurs()) return uaNewRead(BT_CODE_BYTES);
    CtrTileRead* read = qaNewRead(QA_CHUNK(sizeof(CtrTileRead)) + QA_OPEN_BYTES + QA_CHUNK(BT_CODE_BYTES));
    if (read == nullptr) return nullptr;
    qaKeep(QA_OPEN_BYTES); qaSpend(QA_CHUNK(sizeof(CtrTileRead)));
    qa.pendingCode = read;
    return read;
}

// uaQueueCode's, before it queues read: its runs' total bytes (perform's sum, at most BT_CODE_BYTES, admitted above)
// counted and marked on it. Never zero: each queued group adds its bytes.
QA_TEXT void CtrQuickAhead_codeQueued(CtrTileRead* read, uint32_t total) {
    if (read != qa.pendingCode) return;
    qa.pendingCode = nullptr;
    qaSpend(QA_CHUNK(total));
    qa.readBytes += total;
    read->quickPayload = total;
}

// The shield's (btlentry's collect running): a quick read is never finished for it, so its placer never takes one.
QA_TEXT bool CtrQuickAhead_owns(const CtrTileRead* read) {
    return read->quickPayload != 0;
}

// The reader's allocation of a quick read's total bytes (perform, either thread, holding no lock): only within the
// read's reservation, and with the floor still left after them, sampled and allocated under qa.heap; nullptr
// otherwise (the read then holds no bytes).
QA_TEXT uint8_t* CtrQuickAhead_payload(const CtrTileRead* read, uint32_t total) {
    bool game = threadGetCurrent() == nullptr;
    if (!game) bt.performing = nullptr; // btlentry's header hook marks its reads; quick ones skip its allocation hooks
    if (total > read->quickPayload) {
        __atomic_fetch_add(&qa.payBound, 1u, __ATOMIC_RELAXED);
        return nullptr;
    }
    // Off on either thread (CtrMemory's flag is the thread's own): on the reader, a failed malloc would otherwise go
    // to linear memory (CtrMemory_malloc's overflow).
    bool allowed = CtrMemory_allowRelief(false);
    LightLock_Lock(&qa.heap);
    bool floor = qaFloor(QA_CHUNK(total), game);
    uint8_t* data = floor ? malloc(total) : nullptr;
    LightLock_Unlock(&qa.heap);
    CtrMemory_allowRelief(allowed);
    if (!floor) __atomic_fetch_add(&qa.payFloor, 1u, __ATOMIC_RELAXED);
    return data;
}

// btArena's new block of bytes, or its block list's: CtrTileReader_heapTake's unless placing or at the room load; then
// quick ahead's, its chunk admitted at the floor and within the budget, and counted.
QA_TEXT uint8_t* CtrQuickAhead_block(uint32_t bytes) {
    if (!qa.placing && !qa.loading) return CtrTileReader_heapTake(bytes);
    uint8_t* block = qaTake(QA_CHUNK(bytes), qaMalloc, bytes);
    if (block == nullptr) return nullptr;
    qaKeep(QA_CHUNK(bytes));
    qa.blocks++;
    qa.blockBytes += bytes;
    return block;
}

// The code block list is now list; a list of quick ahead's before it is freed, and its bytes are no longer kept. bytes:
// this one's, just made by btListRoom (kept for it when quick ahead made it); 0, only a look: other code grows the list
// too (arrput, z_roomload.c), so each arm looks.
QA_TEXT void CtrQuickAhead_list(const void* list, uint32_t bytes) {
    if (qa.list != nullptr && (qa.list != list || bytes > 0)) {
        qa.kept -= qa.listCost;
        qa.held -= qa.listCost;
        qa.list = nullptr;
    }
    if (bytes > 0 && (qa.placing || qa.loading)) {
        qa.list = list;
        qa.listCost = QA_CHUNK(bytes);
    }
}

// btArena's place of size bytes at at (take: the block it just took for them, or 0). Code placed in arena space taken
// before is counted (refused past the budget); in the block quick ahead took last, its chunk was counted when taken.
QA_TEXT bool CtrQuickAhead_place(const uint8_t* at, uint32_t size, uint32_t take) {
    if (!qa.placing && !qa.loading) return true;
    if (take > 0) {
        qa.blockLo = at;
        qa.blockHi = at + take;
        return true;
    }
    if (qa.blockLo != nullptr && at >= qa.blockLo && qa.blockHi >= at + size) return true;
    if (size > QA_BUDGET - qa.held) {
        qa.refBudget++;
        return false;
    }
    qaKeep(size);
    qa.olderBytes += size;
    return true;
}

// utfade A's room load: no wait for quick ahead's reads.
QA_TEXT bool CtrQuickAhead_loading(void) {
    return qa.loading;
}

static QA_TEXT void qaAdmitSay(void) {
    logInfo(qaAdmitLog, (long) qa.from, (long) qa.dest, (unsigned) (CtrTileReader_wholeStartReserve() / 1024u),
            (unsigned) (QA_BUDGET / 1024u), (unsigned) qa.reads, (unsigned) qa.readBytes, (unsigned) qa.blocks,
            (unsigned) qa.blockBytes, (unsigned) qa.olderBytes, (unsigned) qa.refFloor, (unsigned) qa.refBudget,
            (unsigned) qa.armSpent, (unsigned) qa.spent, (unsigned) qa.kept, (unsigned) __atomic_load_n(&qa.payBound,
            __ATOMIC_RELAXED), (unsigned) __atomic_load_n(&qa.payFloor, __ATOMIC_RELAXED),
            (unsigned) (qa.heapLeast == UINT32_MAX ? 0 : qa.heapLeast / 1024u));
#ifdef CTRPORT_STORYFILL
    qtSay();
#endif
}

#ifdef CTRPORT_STORYFILL
static const char qtLog[] QA_CONST =
    "Quick ahead: room %ld -> %ld, page %ld's tile table %s after %u reads (queued frame %u, finished frame %u)\n";
static const char qtNotRead[] QA_CONST = "not read";
static const char qtUnfinished[] QA_CONST = "not finished";
static const char qtPutIn[] QA_CONST = "put in";
static const char qtSame[] QA_CONST = "the same as the page's own";
static const char qtChanged[] QA_CONST = "unlike the page's own (not put in)";
static const char qtBad[] QA_CONST = "bad";
static const char qtStale[] QA_CONST = "no longer the page's to put in";
static const char qtRefused[] QA_CONST = "refused by the admission";
static const char qtGivenUp[] QA_CONST = "given up";
static const char qtReleased[] QA_CONST = "released";
static const char qtUnreleased[] QA_CONST = "given up (its file's handle not released)";

int32_t CtrPackWorker_utstallState(CtrPackWorker* worker, uint32_t pageId, uint32_t* reserve); // ctr_texture_pack.c

// The worker done with page p for good (see above), or no worker.
static QA_TEXT bool qtWorkerDone(const CtrTextureCache* cache, uint32_t p) {
    uint32_t reserve = 0;
    return cache->worker == nullptr || CtrPackWorker_utstallState(cache->worker, p, &reserve) == 2;
}

static QA_TEXT void qtSay(void) {
    if (0 > qt.page) return;
    const char* word = qtNotRead;
    switch (qt.read != nullptr ? QT_UNFINISHED : qt.outcome) {
    case QT_UNFINISHED: word = qtUnfinished; break;
    case QT_PUT_IN: word = qtPutIn; break;
    case QT_SAME: word = qtSame; break;
    case QT_CHANGED: word = qtChanged; break;
    case QT_BAD: word = qtBad; break;
    case QT_STALE: word = qtStale; break;
    case QT_REFUSED: word = qtRefused; break;
    case QT_GIVEN_UP: word = qtGivenUp; break;
    case QT_RELEASED: word = qtReleased; break;
    case QT_UNRELEASED: word = qtUnreleased; break;
    }
    logInfo(qtLog, (long) qa.from, (long) qa.dest, (long) qt.page, word, (unsigned) qt.tries, (unsigned) qt.queueFrame,
            (unsigned) qt.finishFrame);
}

static QA_TEXT void qtRelease(void) {
    if (qt.read == nullptr) return;
    CtrTileReader_releaseQuickTable(qt.reader, qt.read);
    qt.read = nullptr;
    qt.queued = false;
    qt.done = true;
    qt.outcome = QT_RELEASED;
}

static QA_TEXT void* qtApplyTake(uint32_t bytes) {
    (void) bytes;
    CtrTextureCache* cache = (CtrTextureCache*) qt.cache;
    return CtrTextures_quickTable(cache, (uint32_t) qt.page, qt.view) ? cache : nullptr;
}

static QA_TEXT bool qtSameTable(const CtrPage* page, const CtrPackView* view) {
    const CtrPageLayout* l = &view->layout;
    if (page->width != l->width || page->height != l->height || page->tileW != l->tileW || page->tileH != l->tileH ||
        page->tilesX != l->tilesX || page->tilesY != l->tilesY)
        return false;
    for (int32_t i = 0; page->tilesX * page->tilesY > i; i++) {
        const CtrTile* t = &page->tiles[i];
        if (t->format != l->formats[i] || t->offset != view->tileOffset[i] || t->size != view->tileSize[i] ||
            t->checksum != view->tileChecksum[i])
            return false;
    }
    return true;
}

// A finished table read: put in when it is still the page's to take (see above), compared when the page has a table
// by now, made again when it was given up; then freed.
static QA_TEXT void qtFinish(CtrTextureCache* cache) {
    CtrTileRead* read = qt.read;
    qt.read = nullptr;
    qt.queued = false;
    qt.finishFrame = (uint32_t) cache->runner->frameCount;
    if (read->quickTable == 4) {
        qt.outcome = QT_UNRELEASED; // not put in, and no other handle opened this arm
        qt.done = true;
    } else if (read->quickTable != 3) {
        // Given up before the open or after it (the reader got other work, the open, a read or the close failed): made
        // again.
    } else if (!read->headerOk) {
        qt.outcome = QT_BAD; // not read again this arm: the room load reads the page as before
        qt.done = true;
    } else if (cache != qt.cache || cache->roomStartFrame != qt.roomStart || cache->reader != qt.reader ||
               (int32_t) read->pageId != qt.page) {
        qt.outcome = QT_STALE;
        qt.done = true;
    } else {
        CtrPage* page = &cache->pages[read->pageId];
        const Texture* txtr = &cache->dataWin->txtr.textures[read->pageId];
        qt.done = true;
        if (page->packInfo) {
            qt.outcome = qtSameTable(page, &read->view) ? QT_SAME : QT_CHANGED;
        } else if (page->layoutKnown || page->failed || page->cacheFile != CTR_CACHE_FILE_VALID || cache->worker != qt.worker ||
                   !qtWorkerDone(cache, read->pageId) || page->read != nullptr || page->packed != nullptr ||
                   txtr->blobOffset != read->blobOffset || txtr->blobSize != read->blobSize) {
            qt.outcome = QT_STALE;
        } else {
            uint32_t cost = QA_CHUNK((uint32_t) (read->view.layout.tilesX * read->view.layout.tilesY) * sizeof(CtrTile));
            qt.view = &read->view;
            bool in = qaTake(cost, qtApplyTake, 0) != nullptr;
            qt.view = nullptr;
            if (in) qaKeep(cost);
            qt.outcome = in ? QT_PUT_IN : QT_REFUSED;
        }
    }
    CtrTileReader_releaseQuickTable(qt.reader, read);
}

static QA_TEXT void qtQueue(uint32_t frame) {
    if (!CtrTileReader_queuePrivate(qt.reader, qt.read)) return; // the reader busy: tried again next frame
    qt.queued = true;
    qt.queueFrame = frame;
}

// Each collect while armed (CtrQuickAhead_collect), before quick ahead's own code and tile queueing.
static QA_TEXT void qtStep(CtrTextureCache* cache) {
    if (qt.done) return;
    uint32_t frame = (uint32_t) cache->runner->frameCount;
    if (qt.read != nullptr) {
        if (!qt.queued) qtQueue(frame);
        else if (uaFinished(qt.reader, qt.read)) qtFinish(cache);
        return;
    }
    // Not in the arm's frame: quick ahead's own code and tile reads queue first (its queueing follows this call).
    if (frame == qa.armFrame) return;
    RoomPlanScene s;
    memcpy(&s, ua.scene, sizeof(s));
    const uint8_t* entries = ua.scene + sizeof(s);
    CtrPage* page = nullptr;
    uint32_t p = 0;
    for (uint32_t i = 0; page == nullptr && s.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, entries + (size_t) i * 4u, 4);
        p = (entry & BT_KEY_MASK) >> 8;
        if (p < cache->pageCount && !(cache->pages[p].layoutKnown && cache->pages[p].packInfo)) page = &cache->pages[p];
    }
    if (page == nullptr) {
        qt.done = true;
        return;
    }
    qt.page = (int32_t) p;
    const Texture* txtr = &cache->dataWin->txtr.textures[p];
    if (page->layoutKnown || page->packInfo || page->failed || page->cacheFile != CTR_CACHE_FILE_VALID ||
        txtr->externalPath != nullptr || cache->frame < page->retryFrame || page->read != nullptr || page->packed != nullptr ||
        !qtWorkerDone(cache, p))
        return;
    if (qt.tries >= QT_TRIES) {
        qt.outcome = QT_GIVEN_UP;
        qt.done = true;
        return;
    }
    uint32_t cost = QA_CHUNK(sizeof(CtrTileRead));
    CtrTileRead* read = qaTake(cost, qaRecord, 0);
    if (read == nullptr) return;
    qaSpend(cost);
    qt.tries++;
    // quickslot: the arm's first try, on a crowded card, first gives the reader one kept-open texture file
    // nothing ahead needs, to close before this read's open (ctr_textures.c's end). Once an arm.
    if (qt.tries == 1) CtrTextures_quickSlot(cache, qa.dest);
    read->pageId = p;
    read->blobOffset = txtr->blobOffset;
    read->blobSize = txtr->blobSize;
    read->quickTable = 1;
    qt.read = read;
    qt.reader = cache->reader;
    qt.worker = cache->worker;
    qtQueue(frame);
}

// The room load, before its own reads: a finished read put in (no wait), else released.
static QA_TEXT void qtRoomLoad(CtrTextureCache* cache, Runner* runner) {
    if (qt.read == nullptr) return;
    if (qaOurs() && ua.cache == cache && runner != nullptr && qt.queued && uaFinished(qt.reader, qt.read)) qtFinish(cache);
    else qtRelease();
}
#endif

// utfade A's collect, once armed, before its code and tile queueing: arms at the first frame of a quick scene, and
// places a finished code read now, before the room change's Create events, not at the room load.
QA_TEXT void CtrQuickAhead_collect(CtrTextureCache* cache, bool first) {
    if (first) {
        qa.armed = false;
        if (qa.quick && ua.scene == qa.scene) {
            if (!qa.heapReady) {
                LightLock_Init(&qa.heap);
                qa.heapReady = true;
            }
            memset((void*) &qa.armed, 0, sizeof(qa) - offsetof(__typeof__(qa), armed));
#ifdef CTRPORT_STORYFILL
            qtRelease();
            memset((void*) &qt.queued, 0, sizeof(qt) - offsetof(__typeof__(qt), queued));
            qt.page = -1;
            qt.cache = cache;
            qt.roomStart = cache->roomStartFrame;
#endif
            uint8_t** blocks = cache->dataWin->codeArenaBlocks;
            CtrQuickAhead_list(blocks != nullptr ? stbds_header(blocks) : nullptr, 0);
            qa.armed = true; qa.held = qa.kept; // the arms before: their reads freed (see above)
            qa.from = ua.from;
            qa.armFrame = (uint32_t) cache->runner->frameCount;
            qa.heapLeast = UINT32_MAX;
            logInfo(qaArmLog, (long) qa.from, (long) qa.dest, (unsigned) qa.armFrame, (unsigned) qa.trigger, (long) qa.owner);
        }
    }
#ifdef CTRPORT_STORYFILL
    if (qaOurs() && cache->reader != nullptr) qtStep(cache);
#endif
    if (!qaOurs() || !ua.code || bt.codeRead == nullptr || !uaFinished(cache->reader, bt.codeRead)) return;
    uint32_t placed = bt.codePlaced, bytes = bt.codeBytes;
    qa.placing = true;
    btPlaceCode(cache, bt.codeRead);
    qa.placing = false;
    qa.early += bt.codePlaced - placed;
    qa.earlyBytes += bt.codeBytes - bytes;
    qa.earlyReads++;
}

// uaCancel's: the stop said, with what was admitted.
QA_TEXT void CtrQuickAhead_cancel(CtrTextureCache* cache, const char* why) {
    qa.pendingCode = nullptr;
#ifdef CTRPORT_STORYFILL
    qtRelease();
#endif
    if (!qa.armed) return;
    qa.armed = false;
    logInfo(qaStopLog, (long) qa.from, (long) qa.dest, why, (unsigned) ((uint32_t) cache->runner->frameCount - qa.armFrame));
    qaAdmitSay();
}

// utfade A's room load, before its places: those are quick ahead's until the next collect.
QA_TEXT void CtrQuickAhead_roomLoad(CtrTextureCache* cache, Runner* runner) {
#ifdef CTRPORT_STORYFILL
    qtRoomLoad(cache, runner);
#endif
    if (!qaOurs() || ua.cache != cache || runner == nullptr) return;
    qa.armed = false;
    qa.loading = qa.report = true;
    logInfo(qaLoadLog, (long) qa.from, (long) qa.dest, (long) runner->currentRoomIndex,
            (unsigned) ((uint32_t) runner->frameCount - qa.armFrame), (unsigned) qa.early,
            (unsigned) ((qa.earlyBytes + 1023u) / 1024u), (unsigned) qa.earlyReads);
}

// utfade A's collect, first thing each frame: the room load's admission ended, and said.
QA_TEXT void CtrQuickAhead_after(void) {
    if (!qa.report) return;
    qa.report = qa.loading = false;
    qaAdmitSay();
}

// CtrStoryEntry_stopReader's, before the reader stops (CtrTextures_stopWorker released the pages' reads, ours among
// them): a quick code read still held released (queued: taken back; in flight: abandoned, so never allocated; finished:
// freed), and quick ahead's slots and state cleared. Only the stop of the reader quick ahead's reads went to.
QA_TEXT void CtrQuickAhead_stop(CtrTileReader* reader) {
#ifdef CTRPORT_STORYFILL
    if (reader != nullptr && qt.reader == reader) qtRelease();
#endif
    if (reader == nullptr || ua.cache == nullptr || ua.cache->reader != reader) return;
    if (ua.code && bt.codeRead != nullptr && CtrQuickAhead_owns(bt.codeRead)) {
        CtrTileReader_release(reader, bt.codeRead);
        bt.codeRead = nullptr;
        ua.code = false;
    }
    if (!qaOurs() && !qa.loading) return;
    for (uint32_t k = 0; BT_READS > k; k++) {
        if (ua.read[k] != nullptr && bt.read[k] == ua.read[k]) bt.read[k] = nullptr;
        ua.read[k] = nullptr;
    }
    ua.scene = nullptr;
    qa.armed = qa.loading = qa.placing = qa.report = false;
    qa.pendingCode = nullptr;
}
#endif
