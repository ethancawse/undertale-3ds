// newgame (UNDERTALE Old):
// a boot with no save loads its new-game path behind the loading bar.
//
// A boot with no save walks the story, the intro picture, the menu (Settings maybe), the naming, the cymbal and the
// fall, the Ruins' first two rooms and Flowey's battle. On an Old 3DS each of those first uses read the SD card
// when it came: the first Ruins room's change 471 ms (its tiles), Flowey's
// battle 434 ms, the naming's code at Begin Game's press, the menu's and the second Ruins room's payloads 127-307 and
// 162 ms. The room plan has the new-game set (tools/roomplan/build_plan.py's
// new_game): seven scenes of room NEWGAME_ROOM, one for each path room (sub NEWGAME_SUB + the room: the code the room
// can run and, for the Ruins rooms and Flowey's battle, the room's whole tile set) and the calls scene (sub NEWGAME_SUB
// + NEWGAME_CALLS: the scripts that code calls), every one of them present, empty or not; no loader takes them.
//
// Which boot. One decision a process, at its first story load (the boot's; a restart's or a bench's later story load
// never decides again): z_utstall.c's call of bootahead's CtrBootahead_begin is pointed here (CtrNewgame_bootahead,
// CMakeLists.txt, the same size), which takes bootahead's own reading of the card (the menu's level) and adds nothing
// to a boot with a save. Level 0 is taken; any other level declines, and so does level 0 with an undertale.ini that
// can't be read again or that says EndF after all (bootahead read none). One line says why a boot declined.
//
// What. When the story's room load is over (its picture still the full loading bar), on the chosen boot, with the
// plan's whole new-game set (else one line names what is wrong with it), in order:
//   1. the payload windows of NEWGAME_AHEAD's rooms, read into roomcache's arena as their room changes would keep them
//      (z_roomcache.c's CtrRoomcache_ahead: a short read keeps nothing; no room is parsed or pinned);
//   2. the path rooms' own code, then, only if all of it was read, the scripts it calls, with codeclose's recoverable
//      pass (z_roomload.c's CtrRoomload_readCodeList: rlReadCode into rlArena, which gives up instead of aborting, a
//      heap floor and probe before each pass, NEWGAME_CODE_NANOS, and reads that never pass NEWGAME_CODE_CAP); the
//      line names what stopped each list;
//   3. the scenes' tiles, those the texture budget less its headroom has room for, in one room load of
//      NEWGAME_TILE_NANOS. A scene page the cache doesn't know yet first takes its grid and tile table from its cache
//      file's header (ngProbe: the header read and checks of the page's own first load, with nothing
//      that can abort; any failure leaves the page as it was, and its tiles are counted, not read). On an Old 3DS that
//      moved Flowey's battle entry's 14 tiles (171 ms, a frame held 13 vblanks) behind the bar. Such a page loads from
//      its cache file only (ctr_textures.c's CtrTextures_speculativePages): a tile that
//      fails its check, a file that can't be opened or read, or no memory gives the page up as it is, with no image
//      decode and no file removed; the room's own load then recovers it as usual.
//      Every tile is one its room's own load takes at entry (the plan's whole set for the room, utstall's, or what the
//      room load itself marks), through the same CtrTextures_roomLoadFinish, so a known page's reads can fail only as
//      that load's would, earlier. A page this load found it couldn't decode, or left waiting after running out of
//      memory, is given back to the draws (failed taken back, the wait ended), so the room's own load tries it as it
//      would anyway.
// The cymbal is not loaded ahead: the loader would publish a decode that stopped early to its play,
// and its check could only run at room loads, not where the play takes it.
// At each path room's own load, while the path lasts (until a room off it): the Ruins' first two rooms name Flowey's
// song to the music spare (too long to cache), so its first play finds it open.
// One "New game:" line for the story's load, one for each path room, one when the path ends.
//
// Loading only: no game state, script or timing the game sees changes; every tile, code entry and payload is the same
// bytes whenever it loads. Every New model's and every DELTARUNE build's loads are today's (this file compiles empty
// there, and their plans have no new-game scenes).
//
// Reached through the room load's end: z_selectland.c's call of the Old room load (CtrTextures_roomLoadedOld, pointed
// at leftcode's by name) is pointed at CtrNewgame_roomLoaded (CMakeLists.txt), which calls leftcode's first. Code and
// constants in .late.text.newgame, 1 B of state in .late.bss's .bss_newgame (late_reserve.ld, late-order.json). Host
// tests: tools/roomplan/test_new_game.py (the set's admission and the boot's decision, this file compiled with
// NEWGAME_HOST; ngProbe with NEWGAME_HOST_PROBE and stand-in texture cache headers) and tools/analysis/test_roomcache.py.
#if defined(ENABLE_WAD16) && (defined(CTRPORT_TARGET_O3DS) || defined(NEWGAME_HOST))
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_win.h"
#include "file_system.h"
#include "ini.h"
#include "log.h"
#include "roomplan_format.h"
#include "runner.h"

#if defined(NEWGAME_HOST)
#define NG_CODE __attribute__((noinline))
#define NG_RO
#define NG_BSS
#else
#define NG_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_newgame")))
#define NG_RO __attribute__((aligned(4), section(".rodata_newgame")))
#define NG_BSS __attribute__((section(".bss_newgame,\"aw\",%nobits @")))
#endif

#define NEWGAME_ROOM 0u            // build_plan.py's NEWGAME_ROOM, NEWGAME_SUB, NEWGAME_ROOMS and NEWGAME_CALLS
#define NEWGAME_SUB 0x8200u
#define NEWGAME_CALLS 0x1FFu
#define NEWGAME_KEYS 7u            // the six path rooms, then the calls scene
#define NEWGAME_STORY_ROOM 1u      // the intro story: the boot's first room load after the loading bar

enum { NG_UNDECIDED, NG_GO, NG_DECLINED, NG_TAKEN, NG_OVER };
// The admission's outcomes (CtrNewgame_admit).
enum { NG_ADMIT_OK, NG_ADMIT_MISSING, NG_ADMIT_TWICE, NG_ADMIT_STRANGE };

typedef struct {
    uint8_t boot; // NG_*: the one decision of this process, then what became of it
} NgState;
static NgState ng NG_BSS;

int CtrBootahead_begin(Runner* runner); // z_bootahead.c
int CtrNewgame_bootahead(Runner* runner);
int CtrNewgame_admit(const uint8_t* plan, const uint8_t** at);

static const uint16_t ngKeys[NEWGAME_KEYS] NG_RO = {2, 3, 288, 4, 5, 307, NEWGAME_CALLS};
static const char ngIni[] NG_RO = "undertale.ini";
static const char ngEnd[] NG_RO = "EndF"; // section and key
static const char ngDeclined[] NG_RO = "New game: not this boot (%s, menu level %d)\n";
// By reason, NUL separated: a save, undertale.ini unreadable, undertale.ini's EndF.
static const char ngWhy[] NG_RO = "a save\0undertale.ini can't be read again\0undertale.ini says EndF\0";

NG_CODE static const char* ngNth(const char* list, int n) {
    for (int i = 0; n > i; i++) list += strlen(list) + 1;
    return list;
}

// The plan's new-game set, at[k] the scene of ngKeys[k]: NG_ADMIT_OK only with each key exactly once and no other
// scene of NEWGAME_ROOM in the set's subs.
NG_CODE int CtrNewgame_admit(const uint8_t* plan, const uint8_t** at) {
    RoomPlanHeader h;
    memcpy(&h, plan, sizeof(h));
    for (uint32_t k = 0; NEWGAME_KEYS > k; k++) at[k] = nullptr;
    int why = NG_ADMIT_OK;
    size_t offset = sizeof(h);
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        RoomPlanScene scene;
        memcpy(&scene, plan + offset, sizeof(scene));
        if (scene.room == NEWGAME_ROOM && scene.sub >= NEWGAME_SUB && NEWGAME_SUB + NEWGAME_CALLS >= scene.sub) {
            uint32_t k = 0;
            while (NEWGAME_KEYS > k && ngKeys[k] != scene.sub - NEWGAME_SUB) k++;
            if (k == NEWGAME_KEYS) why = NG_ADMIT_STRANGE;
            else if (at[k] != nullptr) why = NG_ADMIT_TWICE;
            else at[k] = plan + offset;
        }
        offset += RoomPlan_sceneSize(&scene);
    }
    for (uint32_t k = 0; NEWGAME_KEYS > k && why == NG_ADMIT_OK; k++) {
        if (at[k] == nullptr) why = NG_ADMIT_MISSING;
    }
    return why;
}

// z_utstall.c's story load asks bootahead for the menu's level through this (CMakeLists.txt). The first ask of the
// process decides (the header above); the level goes back as it came.
NG_CODE int CtrNewgame_bootahead(Runner* runner) {
    int level = CtrBootahead_begin(runner);
    if (ng.boot != NG_UNDECIDED) return level;
    int why = level != 0 ? 0 : -1;
    FileSystem* fs = runner->fileSystem;
    if (why < 0 && fs->vtable->fileExists(fs, ngIni)) {
        // Bootahead found no EndF above 0, which is also what it finds when it can't read the file: read it again.
        char* text = fs->vtable->readFileText(fs, ngIni);
        IniFile* ini = text != nullptr ? Ini_parse(text) : nullptr;
        free(text);
        const char* end = ini != nullptr ? Ini_getString(ini, ngEnd, ngEnd) : nullptr;
        if (ini == nullptr) why = 1;
        else if (end != nullptr && atof(end) > 0.0) why = 2;
        if (ini != nullptr) Ini_free(ini);
    }
    ng.boot = why < 0 ? NG_GO : NG_DECLINED;
    if (why >= 0) logInfo(ngDeclined, ngNth(ngWhy, why), level);
    return level;
}
#endif

#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && (!defined(NEWGAME_HOST) || defined(NEWGAME_HOST_PROBE))
#include <malloc.h>

#include "ctr_textures.h"
#include "gettime.h"

#define NEWGAME_FLOWEY_FIRST 4u    // the Ruins' first two rooms name Flowey's song to the spare
#define NEWGAME_FLOWEY_LAST 5u
#define NEWGAME_MARKS 128u
#define NEWGAME_TILE_NANOS (6000ull * 1000000ull)
#define NEWGAME_TILE_HEADROOM (4u * 1024u * 1024u)    // z_utstall.c's UTSTALL_WHOLE_HEADROOM
#define NEWGAME_CODE_NANOS (1500ull * 1000000ull)
#define NEWGAME_CODE_CAP (512u * 1024u)               // build_plan.py's NEWGAME_CODE_CAP
// Roomcache keeps 4 windows: the payloads read ahead are the three the path paid for on the o3dsxl (the menu 127-307 ms,
// Settings 46 ms, the second Ruins room 162 ms), leaving a window for the rooms read on the way (the intro picture, the
// first Ruins room); each counts as NEWGAME_AHEAD_USES uses ahead, so those reads take older windows first.
#define NEWGAME_AHEAD_COUNT 3u
#define NEWGAME_AHEAD_USES 16u
#define NEWGAME_TILE_PAGE(entry) (((entry) & 0x07FFFFFFu) >> 8)
#define NEWGAME_TILE_INDEX(entry) ((int32_t) ((entry) & 0xFFu))

void CtrLeftcode_roomLoaded(CtrTextureCache* cache, Runner* runner); // z_roomload.c's end
void CtrNewgame_roomLoaded(CtrTextureCache* cache, Runner* runner);
const uint8_t* RoomPlan_utstallPlan(const CtrTextureCache* cache);
void __real_CtrTextures_roomLoadFinish(CtrTextureCache* cache, uint64_t deadline, uint32_t* nowTiles, uint32_t* otherTiles);
bool CtrAudioSystem_aheadHint(const char* path);                                      // ctr_bootahead.inc
int CtrRoomcache_ahead(DataWin* dw, int32_t roomIndex, uint32_t lead);                // z_roomcache.c's end
int CtrRoomload_readCodeList(DataWin* dw, const int32_t* ids, uint32_t count, uint64_t deadline, uint32_t cap,
                             uint32_t* outReads, uint32_t* outBytes, uint32_t* outLeft); // z_roomload.c's end
extern uint32_t __ctru_heap_size;
bool CtrMemory_allowRelief(bool allow);                                               // ctr_memory.c
void CtrTextures_speculativePages(const uint8_t* pages, uint8_t bit);                 // ctr_textures.c (utflowey)

static const uint16_t ngAhead[NEWGAME_AHEAD_COUNT] NG_RO = {3, 288, 5};
static const char ngOgg[] NG_RO = "%s.ogg";
static const char ngAs[] NG_RO = "%s";
static const char ngFlowey[] NG_RO = "mus_flowey";
static const char ngRefused[] NG_RO = "New game: not taken: %s\n";
// By reason, NUL separated: no plan, then CtrNewgame_admit's outcomes.
static const char ngRefusals[] NG_RO =
    "no room plan\0\0the plan's new-game set lacks a scene\0the plan's new-game set has a scene twice\0"
    "the plan has a new-game scene this build doesn't know\0";
static const char ngStoryLog[] NG_RO =
    "New game: payloads %u of %u read ahead; code %u reads, %u KB in %.0f ms, own %u left (%s), calls %u left (%s); "
    "pages %u probed, %u not, in %.0f ms; "
    "tiles %u marked, %u loaded, %u left (%u resident, %u wanted, %u empty, %u on pages not known yet, not read, %u over "
    "the budget%s), %u pages given back, in %.0f ms, %u KB resident; %.0f ms in all; heap free %u KB\n";
// CtrRoomload_readCodeList's outcomes, then the list's own memory, then the calls not tried, NUL separated.
static const char ngCodeStops[] NG_RO =
    "all read\0the heap floor\0no room for the code list\0the time\0the bytes\0a read or allocation failed\0"
    "no memory for the list\0not tried: the rooms' own code wasn't all read\0";
static const char ngNoSnapshot[] NG_RO = "; none: no memory for the pages' state";
static const char ngNothing[] NG_RO = "";
static const char ngRoomLog[] NG_RO = "New game: room %ld: %u of %u planned tiles resident; Flowey's song %d\n";
static const char ngOverLog[] NG_RO = "New game: the path is over at room %ld\n";

NG_CODE static uint32_t ngHeapFree(void) {
    struct mallinfo mi = mallinfo();
    return __ctru_heap_size > (uint32_t) mi.uordblks ? __ctru_heap_size - (uint32_t) mi.uordblks : 0;
}

// The sound named name's file, resolved as the audio system's open resolves it (z_bootahead.c's rule); a heap string.
NG_CODE static int32_t ngSound(Runner* runner, const char* name, char** path) {
    DataWin* dw = runner->dataWin;
    *path = nullptr;
    for (uint32_t i = 0; dw->sond.count > i; i++) {
        const Sound* sound = &dw->sond.sounds[i];
        if (sound->name == nullptr || strcmp(sound->name, name) != 0) continue;
        if (sound->file == nullptr || sound->file[0] == 0) return -1;
        char file[256];
        snprintf(file, sizeof(file), strchr(sound->file, '.') != nullptr ? ngAs : ngOgg, sound->file);
        *path = runner->fileSystem->vtable->resolvePath(runner->fileSystem, file);
        return *path != nullptr ? (int32_t) i : -1;
    }
    return -1;
}

NG_CODE static uint64_t ngTileBytes(const CtrPage* page, const CtrTile* tile) {
    return (uint64_t) page->tileW * (uint64_t) page->tileH * (page->formatsKnown ? CtrPack_texelBytes((CtrTileFormat) tile->format) : 4u);
}

typedef struct {
    uint32_t marks, loaded, left, resident, wanted, empty, unknown, over, probed, unprobed;
    uint64_t bytes;
    uint16_t page[NEWGAME_MARKS];
    uint8_t tile[NEWGAME_MARKS];
} NgTiles;

// The page's grid and tile table from its cache file's header: what the room's own load learns at the page's first
// use (ctr_textures.c's loadPackInfo, then setLayout and applyView), learned here with nothing that can abort. Only a
// page no one has looked at yet (no layout, not failed, no wait, no packed copy, no read in flight, a cache file not
// known missing, its image in data.win) is tried. The file is opened, its header read and checked as loadPackInfo
// checks it (the cache key, the page's blob, the file's size), and closed; the memory comes with heap relief off. Any
// failure (no file, a short read, a header that doesn't match, no memory) changes nothing on the page: its first use
// tries it as today. True when the page took the layout.
NG_CODE static bool ngProbe(CtrTextureCache* cache, uint32_t pageId, CtrPage* page) {
    Texture* txtr = &cache->dataWin->txtr.textures[pageId];
    if (page->layoutKnown || page->failed || page->retryFrame > cache->frame || page->packed != nullptr || page->read != nullptr ||
        page->cacheFile == CTR_CACHE_FILE_MISSING || txtr->externalPath != nullptr)
        return false;
    bool relief = CtrMemory_allowRelief(false);
    CtrPackView* view = (CtrPackView*) malloc(sizeof(CtrPackView));
    uint8_t* head = (uint8_t*) malloc(CTR_PACK_HEADER_MAX);
    FILE* f = view != nullptr && head != nullptr ? CtrPack_openFile(pageId, nullptr) : nullptr;
    bool ok = false;
    if (f != nullptr) {
        long size = CtrPack_fileSize(f);
        size_t headSize = size > 0 && (size_t) size < CTR_PACK_HEADER_MAX ? (size_t) size : CTR_PACK_HEADER_MAX;
        ok = size > 0 && fread(head, 1, headSize, f) == headSize &&
             CtrPack_parseHeader(head, headSize, &cache->key, txtr->blobOffset, txtr->blobSize, view) && view->totalSize == (uint32_t) size;
        fclose(f);
    }
    int32_t count = ok ? view->layout.tilesX * view->layout.tilesY : 0;
    CtrTile* tiles = count > 0 ? (CtrTile*) calloc((size_t) count, sizeof(CtrTile)) : nullptr;
    CtrMemory_allowRelief(relief);
    if (tiles != nullptr) {
        page->width = view->layout.width;
        page->height = view->layout.height;
        page->tileW = view->layout.tileW;
        page->tileH = view->layout.tileH;
        page->tilesX = view->layout.tilesX;
        page->tilesY = view->layout.tilesY;
        for (int32_t i = 0; count > i; i++) {
            tiles[i].format = view->layout.formats[i];
            tiles[i].offset = view->tileOffset[i];
            tiles[i].size = view->tileSize[i];
            tiles[i].checksum = view->tileChecksum[i];
        }
        page->tiles = tiles;
        page->layoutKnown = true;
        page->formatsKnown = true;
        page->packInfo = true;
        page->cacheFile = CTR_CACHE_FILE_VALID;
        // takeView's rule: the image is only needed again if the cache file turns out damaged.
        if (txtr->blobData != nullptr && !txtr->mapped) {
            free(txtr->blobData);
            txtr->blobData = nullptr;
        }
    }
    free(head);
    free(view);
    return tiles != nullptr;
}

// Probes each page of the scene's tiles not known yet, once a load (tried[page] bit 8; bit 16 once it took the layout).
NG_CODE static void ngProbePages(CtrTextureCache* cache, const uint8_t* found, uint8_t* tried, NgTiles* m) {
    RoomPlanScene scene;
    memcpy(&scene, found, sizeof(scene));
    for (uint32_t i = 0; scene.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, found + sizeof(scene) + (size_t) i * 4, 4);
        uint32_t pageId = NEWGAME_TILE_PAGE(entry);
        if (pageId >= cache->pageCount || (tried[pageId] & 8u) != 0 || cache->pages[pageId].layoutKnown) continue;
        tried[pageId] |= 8u;
        if (ngProbe(cache, pageId, &cache->pages[pageId])) {
            tried[pageId] |= 16u;
            m->probed++;
        } else {
            m->unprobed++;
        }
    }
}

// Marks the scene's missing tiles on pages whose layout is known (none is opened here; the header) that the budget
// less the headroom has room for (z_utstall.c's baMark rule), counting why the others aren't marked.
NG_CODE static void ngMark(CtrTextureCache* cache, const uint8_t* found, NgTiles* m) {
    RoomPlanScene scene;
    memcpy(&scene, found, sizeof(scene));
    const uint8_t* tiles = found + sizeof(scene);
    for (uint32_t i = 0; scene.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, tiles + (size_t) i * 4, 4);
        uint32_t pageId = NEWGAME_TILE_PAGE(entry);
        int32_t t = NEWGAME_TILE_INDEX(entry);
        CtrPage* page = pageId < cache->pageCount && pageId <= UINT16_MAX ? &cache->pages[pageId] : nullptr;
        if (page == nullptr || !page->layoutKnown || page->failed || page->tiles == nullptr || t >= page->tilesX * page->tilesY) {
            m->unknown++;
            continue;
        }
        CtrTile* tile = &page->tiles[t];
        if (tile->valid) {
            m->resident++;
        } else if (tile->wanted) {
            m->wanted++;
        } else if (page->formatsKnown && tile->format == CTR_TILE_EMPTY) {
            m->empty++;
        } else if (NEWGAME_MARKS <= m->marks ||
                   m->bytes + ngTileBytes(page, tile) + NEWGAME_TILE_HEADROOM > (uint64_t) cache->budgetBytes) {
            m->over++;
        } else {
            m->bytes += ngTileBytes(page, tile);
            tile->wanted = true;
            m->page[m->marks] = (uint16_t) pageId;
            m->tile[m->marks] = (uint8_t) t;
            m->marks++;
        }
    }
}

// The scene's code entries, appended to ids at count; the new count.
NG_CODE static uint32_t ngCodeOf(const uint8_t* scene, int32_t* ids, uint32_t count) {
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    const uint8_t* code = scene + sizeof(s) + (size_t) s.tileCount * 4 + (((size_t) s.tileCount + 3) & ~(size_t) 3);
    for (uint32_t i = 0; s.codeCount > i; i++) {
        uint16_t index;
        memcpy(&index, code + (size_t) i * 2, 2);
        ids[count++] = index;
    }
    return count;
}

// The story's room load, on the decided boot with the set admitted: payloads, code and tiles (the header).
NG_CODE static void ngStory(CtrTextureCache* cache, Runner* runner, const uint8_t** at) {
    DataWin* dw = runner->dataWin;
    uint64_t start = nowNanos();
    // 1. Payload windows.
    uint32_t ahead = 0;
    for (uint32_t i = 0; NEWGAME_AHEAD_COUNT > i; i++) ahead += CtrRoomcache_ahead(dw, ngAhead[i], NEWGAME_AHEAD_USES) > 0;
    // 2. Code: the path rooms' own, then the scripts they call.
    uint32_t total = 0;
    for (uint32_t k = 0; NEWGAME_KEYS > k; k++) {
        RoomPlanScene s;
        memcpy(&s, at[k], sizeof(s));
        total += s.codeCount;
    }
    int32_t* ids = (int32_t*) malloc(((size_t) total + 1) * sizeof(int32_t));
    uint32_t reads = 0, bytes = 0, ownLeft = 0, callsLeft = 0;
    int ownStop = 6, callsStop = 6;
    uint64_t codeStart = nowNanos();
    if (ids != nullptr) {
        uint32_t own = 0;
        for (uint32_t k = 0; NEWGAME_KEYS - 1 > k; k++) own = ngCodeOf(at[k], ids, own);
        uint32_t calls = ngCodeOf(at[NEWGAME_KEYS - 1], ids + own, 0);
        uint64_t deadline = codeStart + NEWGAME_CODE_NANOS;
        uint32_t r = 0, b = 0;
        ownStop = CtrRoomload_readCodeList(dw, ids, own, deadline, NEWGAME_CODE_CAP, &r, &b, &ownLeft);
        reads += r;
        bytes += b;
        // The scripts the rooms' code calls only when every entry of that code is in memory.
        if (ownStop == 0) {
            callsStop = CtrRoomload_readCodeList(dw, ids + own, calls, deadline, NEWGAME_CODE_CAP - bytes, &r, &b, &callsLeft);
            reads += r;
            bytes += b;
        } else {
            callsStop = 7;
            callsLeft = calls;
        }
        free(ids);
    }
    uint64_t codeEnd = nowNanos(), probeEnd = codeEnd;
    // 3. Tiles: the scenes' pages not known yet probed (ngProbe), every scene's marks, then one room load. Pages that
    //    load found it couldn't decode, or left waiting after running out of memory, go back to the draws as they were.
    NgTiles* m = (NgTiles*) calloc(1, sizeof(NgTiles));
    uint8_t* was = m != nullptr ? (uint8_t*) calloc(cache->pageCount + 1u, 1) : nullptr;
    uint32_t givenBack = 0;
    bool snapshot = was != nullptr;
    if (was != nullptr) {
        for (uint32_t p = 0; cache->pageCount > p; p++) {
            const CtrPage* page = &cache->pages[p];
            was[p] = (uint8_t) ((page->failed ? 1u : 0u) | (cache->dataWin->txtr.textures[p].blobData == nullptr ? 2u : 0u) |
                                (page->retryFrame > cache->frame ? 4u : 0u));
        }
        m->bytes = cache->residentBytes;
        for (uint32_t k = 0; NEWGAME_KEYS > k; k++) ngProbePages(cache, at[k], was, m);
        probeEnd = nowNanos();
        for (uint32_t k = 0; NEWGAME_KEYS > k; k++) ngMark(cache, at[k], m);
        uint32_t nowTiles = 0, otherTiles = 0;
        CtrTextures_speculativePages(was, 16u); // the pages ngProbe took load from their cache files only
#ifdef CTRPORT_STORYFILL
        // storyfill (z_bootfast.c): the marks stay wanted for the filling in, with no load here.
        bool CtrBootfast_storyActive(void);
        bool bfA = CtrBootfast_storyActive();
        if (m->marks > 0 && !bfA) __real_CtrTextures_roomLoadFinish(cache, nowNanos() + NEWGAME_TILE_NANOS, &nowTiles, &otherTiles);
#else
        const bool bfA = false;
        if (m->marks > 0) __real_CtrTextures_roomLoadFinish(cache, nowNanos() + NEWGAME_TILE_NANOS, &nowTiles, &otherTiles);
#endif
        CtrTextures_speculativePages(nullptr, 0);
        for (uint32_t i = 0; m->marks > i; i++) {
            CtrTile* tile = &cache->pages[m->page[i]].tiles[m->tile[i]];
            if (tile->valid) {
                m->loaded++;
            } else if (tile->wanted) {
                if (!bfA) tile->wanted = false; // not loaded: it loads at its first draw, as before
                m->left++;
            }
        }
        for (uint32_t p = 0; cache->pageCount > p; p++) {
            CtrPage* page = &cache->pages[p];
            bool gave = false;
            if ((was[p] & 4u) == 0 && page->retryFrame > cache->frame) {
                // Out of memory in this load: no wait carried over (it was over before), so the room's own load tries.
                page->retryFrame = cache->frame;
                gave = true;
            }
            if ((was[p] & 1u) == 0 && page->failed) {
                // Failed in this load (an image read or decode that went wrong): as if never tried, the image read again.
                page->failed = false;
                Texture* txtr = &cache->dataWin->txtr.textures[p];
                if ((was[p] & 2u) != 0 && txtr->blobData != nullptr && !txtr->mapped) {
                    free(txtr->blobData);
                    txtr->blobData = nullptr;
                }
                gave = true;
            }
            givenBack += gave ? 1u : 0u;
        }
        free(was);
    }
    uint64_t tileEnd = nowNanos();
    NgTiles none = {0};
    const NgTiles* t = m != nullptr ? m : &none;
    uint32_t aheadCount = NEWGAME_AHEAD_COUNT;
    logInfo(ngStoryLog, (unsigned) ahead, (unsigned) aheadCount, (unsigned) reads, (unsigned) ((bytes + 1023) / 1024),
            (double) (codeEnd - codeStart) / 1e6, (unsigned) ownLeft, ngNth(ngCodeStops, ownStop), (unsigned) callsLeft,
            ngNth(ngCodeStops, callsStop), (unsigned) t->probed, (unsigned) t->unprobed,
            (double) (probeEnd - codeEnd) / 1e6, (unsigned) t->marks, (unsigned) t->loaded, (unsigned) t->left, (unsigned) t->resident,
            (unsigned) t->wanted, (unsigned) t->empty, (unsigned) t->unknown, (unsigned) t->over, snapshot ? ngNothing : ngNoSnapshot,
            (unsigned) givenBack, (double) (tileEnd - probeEnd) / 1e6, (unsigned) (cache->residentBytes / 1024),
            (double) (nowNanos() - start) / 1e6, (unsigned) (ngHeapFree() / 1024));
    free(m);
}

// A path room's own load: its planned tiles still resident are counted, and the Ruins' first two rooms name Flowey's
// song to the spare.
NG_CODE static void ngPathRoom(CtrTextureCache* cache, Runner* runner, const uint8_t* scene) {
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    uint32_t resident = 0;
    for (uint32_t i = 0; s.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, scene + sizeof(s) + (size_t) i * 4, 4);
        uint32_t pageId = NEWGAME_TILE_PAGE(entry);
        int32_t t = NEWGAME_TILE_INDEX(entry);
        const CtrPage* page = pageId < cache->pageCount ? &cache->pages[pageId] : nullptr;
        if (page != nullptr && page->tiles != nullptr && t < page->tilesX * page->tilesY && page->tiles[t].valid) resident++;
    }
    int32_t index = runner->currentRoomIndex;
    int flowey = 0;
    if (NEWGAME_FLOWEY_FIRST <= (uint32_t) index && NEWGAME_FLOWEY_LAST >= (uint32_t) index) {
        char* path;
        flowey = 0 <= ngSound(runner, ngFlowey, &path) && CtrAudioSystem_aheadHint(path) ? 1 : -1;
        free(path);
    }
    logInfo(ngRoomLog, (long) index, (unsigned) resident, (unsigned) s.tileCount, flowey);
}

NG_CODE static void ngRoomLoad(CtrTextureCache* cache, Runner* runner) {
    CtrLeftcode_roomLoaded(cache, runner);
    if (ng.boot != NG_GO && ng.boot != NG_TAKEN) return;
    if (cache == nullptr || runner == nullptr || runner->dataWin == nullptr || cache->dataWin != runner->dataWin ||
        0 > runner->currentRoomIndex || runner->dataWin->room.count <= (uint32_t) runner->currentRoomIndex)
        return;
    uint32_t index = (uint32_t) runner->currentRoomIndex;
    if (ng.boot == NG_GO && index != NEWGAME_STORY_ROOM) return; // the story's load decides; nothing before it
#ifdef CTRPORT_ROOMPLAN_RECORDER
    const uint8_t* plan = nullptr; // the recorder's runs see each first use where the game makes it
#else
    const uint8_t* plan = RoomPlan_utstallPlan(cache);
#endif
    const uint8_t* at[NEWGAME_KEYS];
    int admit = plan != nullptr ? CtrNewgame_admit(plan, at) : -1;
    if (ng.boot == NG_GO) {
        ng.boot = admit == NG_ADMIT_OK ? NG_TAKEN : NG_OVER;
        if (admit == NG_ADMIT_OK) ngStory(cache, runner, at);
        else logInfo(ngRefused, ngNth(ngRefusals, admit + 1));
        return;
    }
    if (index == NEWGAME_STORY_ROOM) return; // the story again (the title's wait): still on the path
    uint32_t k = 0;
    while (NEWGAME_KEYS - 1 > k && ngKeys[k] != index) k++;
    if (admit == NG_ADMIT_OK && NEWGAME_KEYS - 1 > k) {
        ngPathRoom(cache, runner, at[k]);
        return;
    }
    // A room off the path (a restart's first room, a save's room, a story Continue): the path is over.
    ng.boot = NG_OVER;
    logInfo(ngOverLog, (long) index);
}

// The whole room load on UNDERTALE Old (every CtrTextures_prefetchRoom comes here: a door, a Continue, a restart, a
// quick arrival): leftcode's, then the new-game path's above. After it, before the frame goes on to end the door's
// handoff (main.c's CtrUtfade_roomEntered), the room change's read-ahead still queued or reading is released
// (ctr_textures.c), so none of it runs on into play.
NG_CODE void CtrNewgame_roomLoaded(CtrTextureCache* cache, Runner* runner) {
#ifdef CTRPORT_STORYFILL
    // Revoke before even the outer battle-entry and approach hooks do room-load work.
    void CtrBootfast_roomChange(void);
    CtrBootfast_roomChange();
#endif
    ngRoomLoad(cache, runner);
#ifdef CTRPORT_STORYFILL // CMake gives ctr_textures.c CTRPORT_FLOWSTREAM_READ in every UNDERTALE Old build, not this file
    void CtrTextures_roomChangeEnded(void);
    CtrTextures_roomChangeEnded();
#endif
}
#endif
