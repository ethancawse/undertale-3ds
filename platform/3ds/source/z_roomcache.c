// roomcache (UNDERTALE, both models): keeps the last rooms' payload bytes so that going
// back to a room doesn't read data.win again.
//
// Why. A room change reads the room's payload from data.win on the game thread (initRoom ->
// DataWin_loadRoomPayloadSized, z_utpolish_room.c: one read() the size of the room). On the Old 3DS that read waits
// behind any log.txt write the log writer thread has under way, and those writes hold the card for 0.6-1.5 s whatever
// their size (docs/3ds-hardware-2.md). Walk-back stalls of 370-440 ms were such reads. On an
// Old 3DS walk-back test (60 crossings between two rooms) the cache took the room change from a median of 17.0 ms
// (max 191 ms, 6 over 50 ms) to 6.5 ms (max 41.8 ms, none over 50 ms).
//
// What. One 64 KB arena from the heap at the first room read, holding up to 4 rooms' payload windows, packed (no
// per-room allocation, so nothing fragments the heap). A room read from the card is kept, least recently used first
// out, when its window is 64 KB or less; a room whose window is already kept fills the window from the arena instead
// of the card. The bytes are data.win's own, at the same file offsets, so the parse and the room are unchanged: only
// the card read goes. A room bigger than the arena, or one z_utpolish_room.c doesn't read in one go (no span, or the
// sized read failed: the parse then reads the usual way), is read from the card and not kept.
//
// The kept bytes belong to one data.win. They are dropped when another DataWin loads a room, and the arena is freed
// when its DataWin is (DataWin_free: chapter or game changes unload and parse a data.win in the same process, maybe at
// the same address).
//
// The cache never makes the room window's allocation fail. Every room payload load allocates a 128 KB window
// (BinaryReader_beginWindow aborts when malloc fails), through DataWin_loadRoomPayloadSized or a direct
// DataWin_loadRoomPayload. While the arena is held, that allocation is tried first, and if it fails the arena is freed,
// one line says so, and the load allocates as it would without the cache. The cache is then off for the run. Only the
// window is covered: allocations the parse makes after it are not. If the arena can't be had at all, the cache is off
// for the run too, with one line.
//
// One "Room payload:" line per change: the room, the payload's read and parse time (taken before the line is logged),
// and what happened: cache hit, read, read the usual way (no span, or the sized read FAILED), cache off.
//
// Reached through the linker (CMakeLists.txt: --wrap=DataWin_loadRoomPayloadSized,--wrap=BinaryReader_beginRoomWindow,
// --wrap=DataWin_free), so initRoom, DataWin_loadRoomPayload and the unloads keep their code and z_utpolish_room.c
// keeps its bytes. Code and constants in the post-camera area .late.text.roomcache (late_reserve.ld, late-order.json),
// and 4 B of late .bss (the arena's pointer, .bss_roomcache), so no existing symbol moves. Host test:
// tools/analysis/test_roomcache.py.
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "binary_reader.h"
#include "data_win.h"
#include "log.h"

#if defined(__3DS__)
#include <3ds.h>
#else
#include <time.h>
#endif

#if defined(__3DS__)
#define RC_CODE __attribute__((noinline, section(".text_roomcache")))
#define RC_RO __attribute__((section(".rodata_roomcache")))
#define RC_BSS __attribute__((section(".bss_roomcache,\"aw\",%nobits @")))
#else // the host test (tools/analysis/test_roomcache.py)
#define RC_CODE __attribute__((noinline))
#define RC_RO
#define RC_BSS
#endif

#define RC_SLOTS 4
#define RC_BYTES (64u * 1024u)
// The largest span z_utpolish_room.c reads in one go (its window size).
#define RC_SPAN_MAX (128u * 1024u)

typedef struct {
    int32_t room;    // -1: a free slot
    uint32_t base;   // the window's data.win offset
    uint32_t length; // its bytes; 0 for a free slot
    uint32_t offset; // where they are in the arena's data
    uint32_t lastUse;
} RcEntry;

enum { RC_READ, RC_HIT, RC_TOO_BIG, RC_NO_SPAN, RC_FILL_FAILED, RC_OFF, RC_RELEASED_OFF };

typedef struct {
    const DataWin* dw; // the data.win the kept bytes are from
    int32_t room;      // the room DataWin_loadRoomPayloadSized is loading, -1 outside it
    int outcome;
    uint32_t use;
    uint32_t used; // bytes of data in use: the kept windows, packed from 0
    RcEntry entries[RC_SLOTS];
    uint8_t data[RC_BYTES];
} RcArena;

// The arena: null until a room read takes it; RC_NO_ARENA once its allocation failed, RC_RELEASED once it was freed
// for a room window (the cache is off for the run in both).
#define RC_NO_ARENA ((RcArena*) 1)
#define RC_RELEASED ((RcArena*) 2)
static RcArena* rcArena RC_BSS;

static const char rcPayloadLine[] RC_RO = "Room payload: %s %.1f ms to read and parse, not counting this line (%s)\n";
static const char rcNoArena[] RC_RO = "Room payload cache: off (no 64 KB arena)\n";
static const char rcReleasedLine[] RC_RO = "Room payload cache: off (arena released for %lu B)\n";
// By outcome, NUL separated.
static const char rcOutcomes[] RC_RO =
    "read\0cache hit\0read, too big to keep\0read the usual way: no single-read span\0"
    "read the usual way: the sized read FAILED\0read, cache off: no 64 KB arena\0read, cache off: arena released\0";
static const char rcUnknownRoom[] RC_RO = "?";

void __real_DataWin_loadRoomPayloadSized(DataWin* dw, int32_t roomIndex);
void __real_BinaryReader_beginRoomWindow(BinaryReader* reader, size_t capacity);
void __real_DataWin_free(DataWin* dw);
void __wrap_DataWin_loadRoomPayloadSized(DataWin* dw, int32_t roomIndex) RC_CODE;
void __wrap_BinaryReader_beginRoomWindow(BinaryReader* reader, size_t capacity) RC_CODE;
void __wrap_DataWin_free(DataWin* dw) RC_CODE;

static RC_CODE double rcNowMs(void) {
#if defined(__3DS__)
    return (double) svcGetSystemTick() * (1000.0 / (double) SYSCLOCK_ARM11);
#else
    return (double) clock() * (1000.0 / (double) CLOCKS_PER_SEC);
#endif
}

static RC_CODE const char* rcOutcomeText(int outcome) {
    const char* p = rcOutcomes;
    for (int i = 0; outcome > i; i++) p += strlen(p) + 1;
    return p;
}

static RC_CODE RcArena* rcLive(void) {
    return rcArena == RC_NO_ARENA || rcArena == RC_RELEASED ? NULL : rcArena;
}

static RC_CODE void rcClear(RcArena* a) {
    for (int i = 0; RC_SLOTS > i; i++) {
        a->entries[i].room = -1;
        a->entries[i].length = 0;
    }
    a->used = 0;
}

static RC_CODE RcArena* rcGetArena(void) {
    if (rcArena == NULL) {
        RcArena* a = (RcArena*) malloc(sizeof(RcArena));
        if (a == NULL) {
            rcArena = RC_NO_ARENA;
            logInfo(rcNoArena);
            return NULL;
        }
        memset(a, 0, sizeof(*a) - RC_BYTES);
        rcClear(a);
        a->room = -1;
        rcArena = a;
    }
    return rcLive();
}

// The span z_utpolish_room.c reads in one go for this room (its DataWin_loadRoomPayloadSized and
// BinaryReader_beginRoomWindow, worked out the same way), or 0 when it reads none.
static RC_CODE uint32_t rcPayloadStart(const Room* room) {
    uint32_t offsets[5] = {room->backgroundsFileOffset, room->viewsFileOffset, room->gameObjectsFileOffset, room->tilesFileOffset,
                           room->layersFileOffset};
    uint32_t start = 0;
    for (int i = 0; 5 > i; i++) {
        if (offsets[i] != 0 && (start == 0 || start > offsets[i])) start = offsets[i];
    }
    return start;
}

static RC_CODE size_t rcSpanBytes(const DataWin* dw, int32_t roomIndex, size_t capacity) {
    if (0 > roomIndex || (uint32_t) roomIndex >= dw->room.count) return 0;
    const Room* room = &dw->room.rooms[roomIndex];
    uint32_t offsets[5] = {room->backgroundsFileOffset, room->viewsFileOffset, room->gameObjectsFileOffset, room->tilesFileOffset,
                           room->layersFileOffset};
    size_t start = rcPayloadStart(room);
    size_t last = 0;
    for (int i = 0; 5 > i; i++) {
        if (offsets[i] > last) last = offsets[i];
    }
    size_t end = dw->fileSize;
    for (uint32_t i = 0; dw->room.count > i; i++) {
        if ((int32_t) i == roomIndex) continue;
        size_t other = rcPayloadStart(&dw->room.rooms[i]);
        if (other > last && end > other) end = other;
    }
    if (start == 0 || last >= end || end - start > RC_SPAN_MAX || end - start > capacity) return 0;
    return end - start;
}

static RC_CODE RcEntry* rcFind(RcArena* a, int32_t room) {
    for (int i = 0; RC_SLOTS > i; i++) {
        if (a->entries[i].length != 0 && a->entries[i].room == room) return &a->entries[i];
    }
    return NULL;
}

// Takes e's bytes out of the arena: the windows after them move down, so the kept bytes stay packed from 0.
static RC_CODE void rcDrop(RcArena* a, RcEntry* e) {
    uint32_t end = e->offset + e->length;
    memmove(a->data + e->offset, a->data + end, a->used - end);
    for (int i = 0; RC_SLOTS > i; i++) {
        RcEntry* o = &a->entries[i];
        if (o->length != 0 && o->offset > e->offset) o->offset -= e->length;
    }
    a->used -= e->length;
    e->room = -1;
    e->length = 0;
}

// Keeps a window read from the card: least recently used windows go until there is a free slot and room for it.
static RC_CODE void rcKeep(RcArena* a, int32_t room, const BinaryReader* reader) {
    uint32_t length = (uint32_t) reader->windowLength;
    for (;;) {
        RcEntry* free_ = NULL;
        RcEntry* oldest = NULL;
        for (int i = 0; RC_SLOTS > i; i++) {
            RcEntry* e = &a->entries[i];
            if (e->length == 0) {
                if (free_ == NULL) free_ = e;
            } else if (oldest == NULL || oldest->lastUse > e->lastUse) {
                oldest = e;
            }
        }
        if (free_ != NULL && RC_BYTES - a->used >= length) {
            memcpy(a->data + a->used, reader->window, length);
            free_->room = room;
            free_->base = (uint32_t) reader->windowBase;
            free_->length = length;
            free_->offset = a->used;
            free_->lastUse = ++a->use;
            a->used += length;
            return;
        }
        // length is at most RC_BYTES here, so dropping every window makes room.
        rcDrop(a, oldest);
    }
}

void __wrap_BinaryReader_beginRoomWindow(BinaryReader* reader, size_t capacity) {
    RcArena* a = rcLive();
    if (a != NULL) {
        // The window is a required allocation (BinaryReader_beginWindow aborts without it), on every load, armed or
        // direct: try it first, and if it can't be had while the arena is held, free the arena so the load allocates
        // as it would without the cache.
        void* probe = malloc(capacity);
        if (probe == NULL) {
            free(a);
            rcArena = RC_RELEASED;
            logInfo(rcReleasedLine, (unsigned long) capacity);
            a = NULL;
        } else {
            free(probe);
        }
    }
    if (a == NULL || 0 > a->room) {
        __real_BinaryReader_beginRoomWindow(reader, capacity);
        return;
    }
    int32_t room = a->room;
    a->room = -1; // one window per room load
    RcEntry* hit = rcFind(a, room);
    if (hit != NULL && capacity >= hit->length) {
        // As z_utpolish_room.c fills the window, from the kept bytes.
        BinaryReader_beginWindow(reader, capacity);
        memcpy(reader->window, a->data + hit->offset, hit->length);
        reader->windowBase = hit->base;
        reader->windowLength = hit->length;
        hit->lastUse = ++a->use;
        a->outcome = RC_HIT;
        return;
    }
    __real_BinaryReader_beginRoomWindow(reader, capacity);
    if (reader->window == NULL || reader->windowLength == 0) {
        // No sized read: the parse reads the usual way, and there is nothing to keep.
        a->outcome = rcSpanBytes(a->dw, room, capacity) != 0 ? RC_FILL_FAILED : RC_NO_SPAN;
        return;
    }
    if (reader->windowLength > RC_BYTES) {
        a->outcome = RC_TOO_BIG;
        return;
    }
    rcKeep(a, room, reader);
}

void __wrap_DataWin_loadRoomPayloadSized(DataWin* dw, int32_t roomIndex) {
    RcArena* a = rcGetArena();
    if (a != NULL) {
        // Kept bytes of another data.win are never this one's.
        if (a->dw != dw) {
            rcClear(a);
            a->dw = dw;
        }
        a->room = roomIndex;
        a->outcome = RC_READ;
    }
    double t0 = rcNowMs();
    __real_DataWin_loadRoomPayloadSized(dw, roomIndex);
    double ms = rcNowMs() - t0;
    // The arena may have been freed for the window meanwhile.
    a = rcLive();
    int outcome = rcArena == RC_RELEASED ? RC_RELEASED_OFF : RC_OFF;
    if (a != NULL) {
        a->room = -1;
        outcome = a->outcome;
    }
    const char* name = (0 > roomIndex || (uint32_t) roomIndex >= dw->room.count) ? rcUnknownRoom : dw->room.rooms[roomIndex].name;
    logInfo(rcPayloadLine, name, ms, rcOutcomeText(outcome));
}

// A data.win's end: its kept bytes go with it, so the next one (at the same address or not) starts with none.
void __wrap_DataWin_free(DataWin* dw) {
    RcArena* a = rcLive();
    if (a != NULL && a->dw == dw) {
        free(a);
        rcArena = NULL;
    }
    __real_DataWin_free(dw);
}

// ===[ newgame's read-ahead (UNDERTALE Old and the host test) ]===
// The story's load on a boot with no save (z_newgame.c) has a path room's payload window read into the arena, as a
// load of that room would have kept it, so the room's change later fills its window from here (a cache hit: the same
// bytes, the same parse) instead of the card. Only a read that gave every byte is kept; a short read, no span, a window
// over the arena or no arena leaves the cache as it was (whatever had to go for the space aside) and the room reads
// the card at its change, as before. Nothing is parsed and no room is pinned. The kept window's last use is set that
// many uses ahead, so that the path's own reads before it (least recently used first, rcKeep) take other windows first.
// Returns 1 kept, 0 kept already or the room loaded, -1 not kept. In .text_newgame, after every existing late symbol.
#if !defined(__3DS__) || defined(CTRPORT_TARGET_O3DS)
#include <unistd.h>
#if defined(__3DS__)
#define RC_AHEAD_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_newgame")))
#else
#define RC_AHEAD_CODE __attribute__((noinline))
#endif
int CtrRoomcache_ahead(DataWin* dw, int32_t roomIndex, uint32_t lead) RC_AHEAD_CODE;
int CtrRoomcache_ahead(DataWin* dw, int32_t roomIndex, uint32_t lead) {
    RcArena* a = rcGetArena();
    if (a == NULL || dw == NULL || dw->lazyLoadFile == NULL || 0 > roomIndex || (uint32_t) roomIndex >= dw->room.count) return -1;
    if (a->dw != dw) {
        rcClear(a);
        a->dw = dw;
    }
    if (dw->room.rooms[roomIndex].payloadLoaded) return 0;
    for (int i = 0; RC_SLOTS > i; i++) {
        if (a->entries[i].length != 0 && a->entries[i].room == roomIndex) return 0;
    }
    uint32_t length = (uint32_t) rcSpanBytes(dw, roomIndex, RC_SPAN_MAX);
    if (length == 0 || length > RC_BYTES) return -1;
    RcEntry* slot = NULL;
    for (;;) {
        RcEntry* oldest = NULL;
        slot = NULL;
        for (int i = 0; RC_SLOTS > i; i++) {
            RcEntry* e = &a->entries[i];
            if (e->length == 0) {
                if (slot == NULL) slot = e;
            } else if (oldest == NULL || oldest->lastUse > e->lastUse) {
                oldest = e;
            }
        }
        if (slot != NULL && RC_BYTES - a->used >= length) break;
        rcDrop(a, oldest); // length is at most RC_BYTES: dropping every window makes room
    }
    // As z_utpolish_room.c's sized read: through the descriptor, the FILE's position put back.
    uint32_t base = rcPayloadStart(&dw->room.rooms[roomIndex]);
    int fd = fileno(dw->lazyLoadFile);
    if (0 > fd) return -1;
    off_t saved = lseek(fd, 0, SEEK_CUR);
    if (0 > saved) return -1;
    bool ok = lseek(fd, (off_t) base, SEEK_SET) == (off_t) base;
    uint32_t done = 0;
    while (ok && length > done) {
        ssize_t n = read(fd, a->data + a->used + done, length - done);
        if (0 >= n) ok = false;
        else done += (uint32_t) n;
    }
    lseek(fd, saved, SEEK_SET);
    if (!ok) return -1;
    slot->room = roomIndex;
    slot->base = base;
    slot->length = length;
    slot->offset = a->used;
    slot->lastUse = ++a->use + lead;
    a->used += length;
    return 1;
}
#endif
