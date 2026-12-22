// The game folder's names from one listing, and settings.ini's contents from one read (gamedir).
//
// On an Old 3DS a lookup in the game folder is slow, and slower still for a name that isn't there: the FAT folder is
// read through to its end (rows utflames13: about 200 ms for a missing name's open, about 400 ms for its stat,
// 55-75 ms for a name that exists, on the test consoles). Boot looked up about 25 missing names (test switches such as
// loadshot.txt, and the game's own file_exists checks), 8-9 s in all, and opened settings.ini 16 times (about 1 s).
//
// A layer over the card's device (the one ctr_open_files tracks, so every caller is under it: stat, fopen, open, the
// game's file_exists) answers "no such file" at once for a name in the game folder that the folder's listing doesn't
// have, and calls the card for everything else. Exact:
// - The listing is made once, at the first lookup there. A listing error turns the layer off for the run (every call
//   goes to the card). So does a name outside plain printable ASCII on DELTARUNE; UNDERTALE skips such a name (gdList).
// - Only names: a path into a folder below, a relative path, or a name FAT could match another way (an 8.3 alias with
//   '~', a trailing dot or space, characters FAT refuses) is the card's to answer.
// - Our creates add their name before they return: an open that may create, a rename's new name, mkdir, link. A write
//   by a path that isn't in the plain form (it could name a file there another way) turns the layer off, as does the
//   folder itself made anew after the listing.
// - Files the lab's guard and the watchdog write directly through the FS service (crash.txt, hang.txt, labboot.txt,
//   and their .prev copies) are never answered from the listing.
// - The listing is a 32768-bit Bloom filter of the names (case folded, as FAT compares): a name it has is looked up
//   on the card, so a false match only costs the old lookup.
// - settings.ini, opened only to read, is served from one read of it while no one writes it; any write, rename or
//   removal of it drops the copy.
// - settings.ini written as newlib's fopen "w" and "a" open it, once listed: the writes go to a copy in memory, the
//   reads see it at once (the options menu's save opens the file four times, 0.2-1.2 s on the game thread in a large
//   folder, rows smuxm4), and a worker thread writes it once the writes go quiet. Never a truncated settings.ini: the
//   worker writes settings.ini.tmp, renames it settings.ini.new (whole), removes settings.ini, renames the new one in;
//   the next listing finishes a save cut short (a .new goes in, a .tmp goes; a .new it can't put in holds back every
//   settings write for the rest of the run, gd.newPending). A save while one is being written is
//   written after it, the latest contents only; the exit waits for the last. Only settings.ini: every other file (the
//   game's saves) is written through at once, as before.
// Late code over the device table, installed by a wrap of CtrOpenFiles_track (main()'s first call); a wrap of
// CtrLog_openFile logs the listing's line once the log file is open. No existing object changes but those three
// calls (main.c, z_loadscreen.c, ctr_exit.c; CMakeLists.txt).
//
// Two rules for any call made here straight to the device below (gamedir2, the o3ds/o2ds crash of rows smuxm6):
// - libctru's sdmc device finds its archive through r->deviceData, which newlib's dispatch sets before every call it
//   routes. Only some of its calls (open, stat) fall back to the path when it is NULL; archive_rename reads through it
//   at once. A call made by this layer outside a dispatch (the worker, the exit) sets it first (gdSaveNow): the
//   worker's first rename read address 0x1 on every Old console. Azahar reads unmapped memory as zero, so it passed.
// - The worker never outlives the exit: the exit (atexit, which HOME -> Close also reaches by main's return) tells it
//   to stop, joins it after any write it is making, then writes what is still newer than the card on its own thread
//   (gdExit). No thread of this layer wakes after libctru unmaps the heap its stack is on.

#include <errno.h>
#include <stddef.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifdef CTRPORT_ROW_SETTINGS
#include "ctr_launch_args.h"
#include "miniz.h"
static bool gdRowSettings;
static unsigned gdRowKeys;
#endif

#ifdef GAMEDIR_HOST_TEST
// The host test test_gamedir.c defines the device table, LightLock, logInfo and the device calls first.
#else
#include <3ds.h>
#include <sys/iosupport.h>
#include <sys/syslimits.h> // NAME_MAX: readdir's name buffer (sys/dirent.h)
// This file's log lines go through gdLogInfo, logInfo's in all but one (gdKeepOn below).
#define logInfo gdLogInfo
#include "log.h"
#include "ctr_wrap_chain.h"
#define GD_TICKS() svcGetSystemTick()
#define GD_TICKS_PER_MS 268111u
#define GD_REENT() _REENT
#endif

#ifndef GD_GAME
#define GD_GAME CTRPORT_GAME_DIR
#endif

#ifndef GD_CODE
#define GD_CODE __attribute__((noinline, section(".text.late.gamedir")))
#define GD_BSS __attribute__((section(".bss.late.gamedir")))
// Its constants: late constants (late_reserve.ld, last), but in late text on DELTARUNE Old 3DS (505 B of late constants
// were left, these are 554 B).
#if defined(ENABLE_WAD17) && defined(CTRPORT_TARGET_O3DS)
#define GD_RO __attribute__((section(".rodata.gamedir_in_text")))
#else
#define GD_RO __attribute__((section(".rodata_gamedir2_late")))
#endif
#endif

// UNDERTALE skips a stray name the listing can't hold, where DELTARUNE's bytes still stop the listing (gdList; host
// tests build it both ways).
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
#define GD_SKIP_NAMES
#define GD_SKIP_MAX 4096
#endif

#define GD_BITS 32768u
#define GD_SETTINGS_MAX 8192u
#define GD_WRITE_MAX 65536u
#define GD_SLOTS 6
// ARM newlib sets O_BINARY for fopen modes with 'b'.
#define GD_QUIET_NS 100000000LL // the worker's wait for the writes to go quiet
#define GD_STACK 8192

void CTR_OPENFILES_AFTER_GAMEDIR(void);
void CTR_OPENFILES_GAMEDIR(void);
void __real_CtrLog_openFile(const char* path);
void __wrap_CtrLog_openFile(const char* path);

static const char gdFolder[] GD_RO = GD_GAME;          // "sdmc:/3ds/<game>-3ds"
static const char gdSettings[] GD_RO = "settings.ini";
// Retired with lab mode's borrowing of the old folder; kept so the late constants after
// them don't move.
static const char gdOldSettings[] GD_RO __attribute__((used)) = "legacycfg.ini";
static const char gdRefused[] GD_RO = "\\:*?\"<>|";
// Written straight through the FS service (ctr_lab.c, ctr_watchdog.c, ctr_boot_trail.c), not through this layer.
static const char gdDirect[] GD_RO = "crash.txt\0hang.txt\0labboot.txt\0";
static const char gdListed[] GD_RO = "Game folder: %d names listed in %lu ms (%s); lookups of missing names answered from it\n";
static const char gdOff[] GD_RO = "Game folder: listing off for this run (%s)\n";
static const char gdWhyList[] GD_RO = "listing failed";
static const char gdWhyName[] GD_RO = "a name outside plain ASCII";
static const char gdWhyPath[] GD_RO = "a write by an unusual path";
static const char gdWhyFolder[] GD_RO = "the folder made anew";
static const char gdWhyMoved[] GD_RO __attribute__((used)) = "the old folder borrowed after the listing"; // retired
static const char gdSaved[] GD_RO = "Settings: written in %lu ms, off the game thread\n";
static const char gdNotSaved[] GD_RO = "Settings: not written (step %d, error %d)\n";
static const char gdRecovered[] GD_RO = "Settings: a write cut short finished at the listing (%d)\n";
static const char gdNewKept[] GD_RO = "Settings: settings.ini.new not put in (error %d); changes not saved this run\n";
static const char gdTmp[] GD_RO = ".tmp";
static const char gdNew[] GD_RO = ".new";
// The file as read (at boot, the first read): a row after an edit and an exit compares it with Azahar's file.
static const char gdReadLine[] GD_RO = "Settings: %lu B read (FNV-1a %08lx)\n";

typedef struct {
    struct stat st;          // the device's fstat of it
    uint32_t size, cap;
    uint32_t refs;           // opens it serves (and the worker writing it)
    char text[];
} GdCopy;

typedef struct {
    void* fd;                // the device's file state of an open served from a copy
    GdCopy* copy;
    off_t pos;
    uint8_t mode;            // 0 read, 1 write, 2 append
} GdSlot;

static struct {
    devoptab_t tab;          // this layer
    const devoptab_t* real;  // the device below (ctr_open_files' or libctru's)
    uint32_t* bits;          // the listing, once made
    LightLock lock;
    int8_t state;            // 0 not listed, 1 listed, -1 off
    uint32_t retired[4];     // write retry and shutdown state
    uint32_t roomScan[4];   // sparse ROOM count offset/value and table offset/count
    GdCopy* beforeEdit;      // the complete file before the Options writers run
    bool editing, editFailed;
    bool newPending, editInvalidated; // unresolved boot journal; card mutation superseded this edit's rollback copy
    uint32_t editLost;        // an options change could not be kept to be written (the game's thread only)
    uint32_t optionsWrite;    // an options change published, not a notice's line: 1 on its way, 2 its write failed (atomic)
    uint32_t retiredSpace[5]; // unused; keeps the settings cache and later fields at their frozen offsets
    // settings.ini: its contents while no one writes it through, and the opens served from them
    GdCopy* copy;
    GdCopy* work;            // the contents the open "w"/"a" sessions write (the copy once the last closes)
    uint8_t writers;         // opens to write it through (no copy is made while there are any)
    uint8_t served;
    uint8_t dirty, saving;   // the copy is newer than the card; the worker is writing it
    uint8_t leftNew;         // a whole settings.ini.new might still be on the card (under io)
    uint32_t gen;            // copies made by sessions (the worker waits until it stops changing)
    LightLock io;            // one card write at a time
#ifndef GAMEDIR_HOST_TEST
    Thread thread;
    LightEvent wake;
    uint8_t quit;            // the exit has begun: the worker stops, a later save is written by its caller
#endif
    // what the listing found, for the log once it opens (the listing usually comes first)
    uint32_t count, ms;
    uint32_t readSize, readHash; // the last read of the file (gdFill), for the log once it opens
    const char* why;
    void* writer[2];
    GdSlot slot[GD_SLOTS];
} gd GD_BSS;

#ifndef GAMEDIR_HOST_TEST
// Frozen 3DS layout: keep the sparse scan and Options state in separate slots without moving the cache.
_Static_assert(sizeof(gd) == 0x1a8, "gd size");
_Static_assert(offsetof(__typeof__(gd), roomScan) == 0xa0, "gd ROOM scan offset");
_Static_assert(offsetof(__typeof__(gd), beforeEdit) == 0xb0, "gd Options snapshot offset");
_Static_assert(offsetof(__typeof__(gd), editing) == 0xb4 && offsetof(__typeof__(gd), editFailed) == 0xb5,
               "gd Options state offsets");
_Static_assert(offsetof(__typeof__(gd), copy) == 0xd4, "gd settings cache offset");
#endif

static GD_CODE int gdFold(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

static GD_CODE const char* gdDir(void) { return gdFolder; }

// The name after "<sdmc:>/3ds/<game>-3ds/" (gdDir) if the path is that folder's plain form, "" if the path is plain and
// elsewhere (or the folder itself), NULL if it isn't plain: relative, "//", a part ending in a dot or space ("." and
// ".." too) or starting with a space, a trailing '/', '~', characters outside printable ASCII or that FAT refuses.
static GD_CODE const char* gdName(const char* path) {
    const char* p = path;
    if (strncmp(p, gdFolder, 5) == 0) p += 5; // "sdmc:"
    if (*p != '/') return NULL;
    const char* name = p;
    for (const char* q = p;; q++) {
        int c = (unsigned char) *q;
        if (c == '/' || c == '\0') {
            if (q != p && (q[-1] == '/' || q[-1] == '.' || q[-1] == ' ')) return NULL;
            if (c == '\0') break;
            if (q[1] == ' ') return NULL;
            name = q + 1;
        } else if (c < 0x20 || c > 0x7e || c == '~' || strchr(gdRefused, c) != NULL) {
            return NULL;
        }
    }
    const char* f = gdDir() + 5;
    size_t n = strlen(f);
    // (gdFolder's own NUL as the "": a string literal would be a mergeable constant outside the late area)
    return strncasecmp(p, f, n) == 0 && name == p + n + 1 ? name : gdFolder + sizeof(gdFolder) - 1;
}

// A plain path that is the game folder or a folder above it ("sdmc:/3ds").
static GD_CODE bool gdAbove(const char* path) {
    const char* f = gdDir();
    const char* p = strncmp(path, f, 5) == 0 ? path + 5 : path;
    size_t n = strlen(p);
    return n <= strlen(f) - 5 && strncasecmp(p, f + 5, n) == 0 && (f[5 + n] == '/' || f[5 + n] == '\0');
}

static GD_CODE uint32_t gdHash(const char* name) {
    uint32_t h = 2166136261u;
    while (*name != '\0') h = (h ^ (uint32_t) gdFold((unsigned char) *name++)) * 16777619u;
    return h;
}

// The 3 bits of a name: bit i of the result's step is set, or tested.
static GD_CODE bool gdBloom(const char* name, bool add) {
    uint32_t h = gdHash(name), step = ((h >> 17) | (h << 15)) * 0x85ebca6bu | 1u;
    bool all = true;
    for (int i = 0; i < 3; i++, h += step) {
        uint32_t bit = h & (GD_BITS - 1u);
        if (add) gd.bits[bit >> 5] |= 1u << (bit & 31u);
        else all = all && (gd.bits[bit >> 5] & (1u << (bit & 31u))) != 0;
    }
    return all;
}

static GD_CODE void gdDropSettings(void);
static GD_CODE int gdSettingsPart(const char* name);
static GD_CODE bool gdRecover(struct _reent* r, int found);
void gdKeepOn(const char* why);

// Off for the rest of the run (the caller holds the lock): every call goes to the card, settings.ini's too.
static GD_CODE void gdTurnOff(const char* why) {
    if (gd.state == -1) return;
    __atomic_store_n(&gd.state, -1, __ATOMIC_RELEASE);
    gd.why = why;
    gdDropSettings();
    logInfo(gdOff, why);
#ifdef GAMEDIR_HOST_TEST
    gdKeepOn(why); // (on the console gdLogInfo calls it: below)
#endif
}

// The listing (the caller holds the lock). False turns the layer off.
static GD_CODE bool gdList(struct _reent* r) {
    int err = r->_errno, count = 0, found = 0;
    uint64_t t0 = GD_TICKS();
    gd.bits = calloc(GD_BITS / 32u, sizeof(uint32_t));
    DIR_ITER dir = { 0, malloc(gd.real->dirStateSize) };
    char* name = malloc(NAME_MAX + 1);
    struct stat st;
    bool ok = gd.bits != NULL && dir.dirStruct != NULL && name != NULL && gd.real->diropen_r != NULL &&
              gd.real->dirnext_r != NULL && gd.real->diropen_r(r, &dir, gdDir()) != NULL;
    const char* why = gdWhyList;
#ifdef GD_SKIP_NAMES
    int skips = 0;
#endif
    if (ok) {
#ifdef GD_SKIP_NAMES
        // A stray name in the folder (one outside plain ASCII, or one that can't be converted) is skipped, because it
        // must not cost every missing name a card lookup, every boot until the file is gone. On a normal
        // install, a name outside plain ASCII left out of the listing can't change what a lookup finds: a lookup that
        // could reach it by its own name or by an 8.3 alias (which has a '~' or a byte outside ASCII) is not plain, so
        // gdName gives it to the card, and every other name is still listed, so it goes to the card as before.
        // Two gaps are accepted because they cover a normal install, not arbitrary renamed files: a plain lookup whose
        // only match is a skipped Unicode case-fold twin (U+212A for 'k') reads as missing, and so does a plain name of
        // 255 bytes or more. A settings file renamed to such a twin could look absent.
        // libctru's archive_dirnext has moved past the entry when it fails on converting its name: EILSEQ for bad
        // UTF-16, ENAMETOOLONG for 255 or more UTF-8 bytes (the FS can give 765; it fills at most NAME_MAX of `name`, and
        // returns none of it). Those two are skipped too, up to a cumulative 4,096 name-error limit in case a dirnext
        // ever doesn't move: a hang at boot is worse. The limit counts only those errors; a read that succeeds moves on,
        // so a non-ASCII name it returns doesn't count.
#endif
        for (;;) {
            r->_errno = 0;
            if (gd.real->dirnext_r(r, &dir, name, &st) != 0) {
#ifdef GD_SKIP_NAMES
                if (r->_errno == EILSEQ || r->_errno == ENAMETOOLONG) {
                    if (++skips < GD_SKIP_MAX) continue;
                    why = gdWhyName;
                }
#endif
                ok = r->_errno == ENOENT; // the end; anything else is an error
                break;
            }
#ifdef GD_SKIP_NAMES
            const char* c = name;
            while ((unsigned char) *c >= 0x20 && (unsigned char) *c <= 0x7e) c++;
            if (*c != '\0') continue;
#else
            for (const char* c = name; *c != '\0'; c++)
                if ((unsigned char) *c < 0x20 || (unsigned char) *c > 0x7e) ok = false;
            if (!ok) {
                why = gdWhyName;
                break;
            }
#endif
            gdBloom(name, true);
            found |= 1 << gdSettingsPart(name); // bit 1 settings.ini, 2 .tmp, 3 .new
            count++;
        }
        gd.real->dirclose_r(r, &dir);
    }
    free(name);
    free(dir.dirStruct);
    r->_errno = err;
    if (!ok) {
        gdTurnOff(why);
        return false;
    }
    if ((found & 12) != 0 && !gdRecover(r, found)) gd.newPending = true;
    gd.count = (uint32_t) count;
    gd.ms = (uint32_t) ((GD_TICKS() - t0) / GD_TICKS_PER_MS);
    __atomic_store_n(&gd.state, 1, __ATOMIC_RELEASE); // the bits first
    logInfo(gdListed, count, (unsigned long) gd.ms, gdDir());
    return true;
}

// True: the name isn't in the game folder, so the card would say ENOENT.
static GD_CODE bool gdMissing(struct _reent* r, const char* name) {
    if (name == NULL || *name == '\0') return false;
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings && gdSettingsPart(name) == 1) return false;
#endif
    for (const char* d = gdDirect; *d != '\0'; d += strlen(d) + 1)
        if (strncasecmp(name, d, strlen(d)) == 0) return false;
    int state = __atomic_load_n(&gd.state, __ATOMIC_ACQUIRE);
    if (state == 0) {
        LightLock_Lock(&gd.lock);
        if (gd.state == 0) gdList(r);
        state = gd.state;
        LightLock_Unlock(&gd.lock);
    }
    return state == 1 && !gdBloom(name, false);
}

// A create (or a rename's new name) at this path has happened: once the folder is listed, its name joins the listing
// (before, the listing will find it on the card; a listing in progress holds the lock until it ends). A create by a
// path that isn't plain turns the layer off. So does the game folder itself, or a folder above it, made anew by a
// rename or mkdir after the listing; before it (the SD folder move on the first launch) the copy goes, if any.
static GD_CODE void gdCreated(const char* path) {
    const char* name = gdName(path);
    bool folder = name != NULL && *name == '\0';
    if (folder && !gdAbove(path)) return;
    LightLock_Lock(&gd.lock);
    if (name == NULL) gdTurnOff(gdWhyPath);
    else if (folder && gd.state == 1) gdTurnOff(gdWhyFolder);
    else if (folder) gdDropSettings();
    else if (gd.state == 1) gdBloom(name, true);
    LightLock_Unlock(&gd.lock);
}

// A write at this path is about to happen (an open to write, an unlink, a rename's old name): by an unusual path, one
// that could name a file here another way (settings.ini, say), it turns the layer off.
static GD_CODE void gdWriting(const char* path) {
    if (gdName(path) != NULL) return;
    LightLock_Lock(&gd.lock);
    gdTurnOff(gdWhyPath);
    LightLock_Unlock(&gd.lock);
}

// 1 settings.ini, 2 settings.ini.tmp, 3 settings.ini.new, else 0.
static GD_CODE int gdSettingsPart(const char* name) {
    if (name == NULL) return 0;
    const char* s = gdSettings;
    size_t n = strlen(s), m = strlen(name);
    if (strncasecmp(name, s, n) != 0) return 0;
    if (m == n) return 1;
    if (m != n + 4) return 0;
    return strcasecmp(name + n, gdTmp) == 0 ? 2 : strcasecmp(name + n, gdNew) == 0 ? 3 : 0;
}

// "<folder>/settings.ini" and a suffix (gdTmp, gdNew or ""): false if it doesn't fit.
static GD_CODE bool gdPath(char* out, size_t size, const char* suffix) {
    const char* dir = gdDir();
    const char* s = gdSettings;
    size_t a = strlen(dir), b = strlen(s), c = strlen(suffix);
    if (a + b + c + 2 > size) return false;
    memcpy(out, dir, a);
    out[a] = '/';
    memcpy(out + a + 1, s, b);
    memcpy(out + a + 1 + b, suffix, c + 1);
    return true;
}

// An unusual spelling still reaches the device. Recognize separator and dot aliases for invalidation only;
// the original spelling goes to the device, which decides whether the operation succeeds.
static GD_CODE int gdMutationPart(const char* path, const char* name) {
    if (name != NULL) return gdSettingsPart(name);
    const char* dir = gdDir() + 5;
    if (strncmp(path, gdFolder, 5) == 0) path += 5;
    for (;;) {
        if (*path++ != '/') return 0;
        while (*path == '/' || (path[0] == '.' && path[1] == '/')) path += *path == '/' ? 1 : 2;
        if (*dir == '\0') return gdSettingsPart(path);
        ++dir;
        while (*dir != '\0' && *dir != '/') {
            if (gdFold((unsigned char) *path++) != gdFold((unsigned char) *dir++)) return 0;
        }
    }
}

// settings.ini's three paths: the file, its .tmp and its .new (false if they don't fit).
static GD_CODE bool gdPaths(char (*path)[96]) {
    return gdPath(path[0], sizeof(path[0]), gdFolder + sizeof(gdFolder) - 1) && gdPath(path[1], sizeof(path[1]), gdTmp) &&
           gdPath(path[2], sizeof(path[2]), gdNew);
}

// A copy is freed once it is dropped and no open it serves is left (the caller holds the lock).
static GD_CODE void gdRelease(GdCopy* copy) {
    if (copy != NULL && copy != gd.copy && copy != gd.work && copy->refs == 0) free(copy);
}

// The copy's contents are newer than the card's file (the caller holds the lock).
static GD_CODE bool gdNewer(void) {
    return gd.dirty || gd.saving || gd.work != NULL || gd.editing || gd.retired[0] != 0;
}

// The copy is dropped (the caller holds the lock): opens already served keep theirs. A failed write is still owed
// even when it isn't scheduled. The worker drops the copy once written, if the layer is off by then.
static GD_CODE void gdDropSettings(void) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings) return;
#endif
    if (gdNewer()) return;
    GdCopy* copy = gd.copy;
    gd.copy = NULL;
    gdRelease(copy);
}

// An open served from a copy, in a free slot i (the caller holds the lock): mode 0 read, 1 write, 2 append.
static GD_CODE void gdServe(int i, void* fd, GdCopy* copy, int mode) {
    gd.slot[i].fd = fd;
    gd.slot[i].copy = copy;
    gd.slot[i].pos = 0;
    gd.slot[i].mode = (uint8_t) mode;
    copy->refs++;
    gd.served++;
}

// A successful explicit replacement supersedes only the version present before its card operation (under gd.lock).
static GD_CODE void gdSupersede(uint32_t gen) {
    if (gd.gen == gen) {
        gd.dirty = 0;
        gd.retired[0] = 0;
        if (gd.editing) gd.editInvalidated = true;
    }
}

static GD_CODE int gdSlot(void* fd) {
    if (gd.served != 0)
        for (int i = 0; i < GD_SLOTS; i++)
            if (gd.slot[i].fd == fd) return i;
    return -1;
}

// A new copy: the text of "text" (none: empty), the fstat of "from" (none: a plain file's).
static GD_CODE GdCopy* gdNewCopy(const GdCopy* text, const GdCopy* from, uint32_t cap) {
    if (text != NULL && text->size > cap) cap = text->size;
    GdCopy* copy = malloc(sizeof(GdCopy) + cap);
    if (copy == NULL) return NULL;
    if (from != NULL) {
        copy->st = from->st;
    } else {
        memset(&copy->st, 0, sizeof(copy->st));
        copy->st.st_mode = S_IFREG;
    }
    copy->size = text != NULL ? text->size : 0;
    copy->cap = cap;
    copy->refs = 0;
    if (text != NULL) memcpy(copy->text, text->text, text->size);
    copy->st.st_size = (off_t) copy->size;
    return copy;
}

#ifdef CTRPORT_ROW_SETTINGS
static int gdBase64(unsigned char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-') return 62;
    if (c == '_') return 63;
    return -1;
}

// The installed snapshot, pinned by one reference of its own: a session's write replaces (and would free) the cache's
// copy, while CtrRowSettings_text keeps answering with the bytes the row was admitted with.
static GdCopy* gdRowSnapshot;

// Install exact host file bytes in the normal settings cache before the first reader.
// No SD writes or restoration on exit are needed, including after a crash.
bool CtrRowSettings_install(const char* blob) {
    unsigned char packed[768];
    size_t len = strlen(blob), used = 0;
    unsigned bits = 0, acc = 0;
    if (gd.real == NULL || len == 0 || len > 1024 || len % 4 == 1) return false;
    for (size_t i = 0; i < len; ++i) {
        int v = gdBase64((unsigned char) blob[i]);
        if (v < 0) return false;
        acc = (acc << 6) | (unsigned) v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            packed[used++] = (unsigned char) (acc >> bits);
        }
    }
    GdCopy* copy = gdNewCopy(NULL, NULL, GD_SETTINGS_MAX);
    if (copy == NULL) return false;
    size_t size = tinfl_decompress_mem_to_mem(copy->text, copy->cap, packed, used, TINFL_FLAG_PARSE_ZLIB_HEADER);
    if (size == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED || memchr(copy->text, '\0', size)) {
        free(copy);
        return false;
    }
    copy->size = (uint32_t) size;
    copy->st.st_size = (off_t) size;
    gdRowKeys = 0;
    for (size_t i = 0; i < size;) {
        while (i < size && (copy->text[i] == ' ' || copy->text[i] == '\t' || copy->text[i] == '\r')) i++;
        if (i < size && copy->text[i] != '#' && copy->text[i] != ';' && copy->text[i] != '\n') gdRowKeys++;
        while (i < size && copy->text[i++] != '\n') {}
    }
    copy->refs = 1; // the pin (gdRelease frees only an unreferenced copy)
    LightLock_Lock(&gd.lock);
    gdDropSettings();
    gd.copy = copy;
    gdRowSnapshot = copy;
    gdRowSettings = true;
    gd.newPending = false; // the snapshot replaces the persistent settings session, not the card's files
    LightLock_Unlock(&gd.lock);
    return true;
}

const char* CtrRowSettings_text(size_t* size) {
    if (gdRowSnapshot == NULL) return NULL;
    *size = gdRowSnapshot->size;
    return gdRowSnapshot->text;
}

unsigned CtrRowSettings_keyCount(void) { return gdRowKeys; }
#endif

// The one read of settings.ini, through the device below, with its fstat (the caller holds the lock). 1 the copy is
// made, 0 there is no such file, -1 neither (too big, or an error: reads go to the card).
static GD_CODE int gdFill(struct _reent* r, void* fd, const char* path) {
    if (gd.real->open_r(r, fd, path, O_RDONLY, 0) == -1) return r->_errno == ENOENT ? 0 : -1;
    struct stat st;
    GdCopy* copy = NULL;
    bool complete = false;
    if (gd.real->fstat_r != NULL && gd.real->fstat_r(r, fd, &st) == 0
        && st.st_size >= 0 && st.st_size <= (off_t) GD_WRITE_MAX) {
        copy = malloc(sizeof(GdCopy) + (size_t) st.st_size);
    }
    if (copy != NULL) {
        copy->size = 0;
        copy->cap = (uint32_t) st.st_size;
        copy->refs = 0;
        copy->st = st;
        while (copy->size < copy->cap) {
            ssize_t n = gd.real->read_r(r, fd, copy->text + copy->size, copy->cap - copy->size);
            if (n <= 0) break;
            copy->size += (uint32_t) n;
        }
        char extra;
        complete = copy->size == copy->cap && gd.real->read_r(r, fd, &extra, 1) == 0;
    }
    gd.real->close_r(r, fd);
    if (complete) {
        gd.copy = copy;
        uint32_t h = 2166136261u;
        for (uint32_t i = 0; i < copy->size; i++) h = (h ^ (uint8_t) copy->text[i]) * 16777619u;
        gd.readSize = copy->size + 1u; // (0: nothing read yet)
        gd.readHash = h;
        logInfo(gdReadLine, (unsigned long) copy->size, (unsigned long) h);
        return 1;
    }
    free(copy);
    return -1;
}

static GD_CODE void gdSaveNow(void);
static void gdWritten(const char* fmt, unsigned long ms);
static void gdNotWritten(const char* fmt, int step, int err);

// The copy written to the card if it is newer (on this thread, after any write the worker is making), before a call
// that goes to the card's own settings.ini. Not while a session writes it (on this thread, the caller's own).
static GD_CODE void gdSettle(void) {
    LightLock_Lock(&gd.lock);
    bool newer = gd.dirty || gd.saving;
    LightLock_Unlock(&gd.lock);
    if (newer) gdSaveNow();
}

static GD_CODE void gdKick(void);

// newlib's fopen "w" or "a" of settings.ini once listed: a session on the copy (0), else -2 (to the card).
static GD_CODE int gdOpenWrite(struct _reent* r, void* fd, const char* path, const char* name, int flags) {
    bool missing = gdMissing(r, name); // (the listing, if not yet made)
    int err = r->_errno, got = -2;
    LightLock_Lock(&gd.lock);
    int i = 0;
    while (i < GD_SLOTS && gd.slot[i].fd != NULL) i++;
    if ((gd.state == 1 || gd.editing || gd.retired[0] != 0
#ifdef CTRPORT_ROW_SETTINGS
         || gdRowSettings
#endif
        ) && i < GD_SLOTS && gd.writers == 0) {
        bool append = (flags & O_APPEND) != 0;
        if (gd.work == NULL) {
            int had = gd.copy != NULL ? 1 : missing ? 0 : append ? gdFill(r, fd, path) : -1;
            if (had >= 0 || !append) gd.work = gdNewCopy(append ? gd.copy : NULL, gd.copy, GD_SETTINGS_MAX);
        }
        if (gd.work != NULL) {
            if (!append) gd.work->size = 0; // O_TRUNC
            gd.work->st.st_size = (off_t) gd.work->size;
            gdServe(i, fd, gd.work, append ? 2 : 1);
            if (gd.state == 1
#ifdef CTRPORT_ROW_SETTINGS
                && !gdRowSettings
#endif
            ) gdBloom(name, true); // created (if it wasn't there)
            got = 0;
        }
    }
    LightLock_Unlock(&gd.lock);
    r->_errno = err;
    return got;
}

static GD_CODE int gdOpen(struct _reent* r, void* fd, const char* path, int flags, int mode) {
    const char* name = gdName(path);
    if ((flags & O_CREAT) == 0 && gdMissing(r, name)) {
        r->_errno = ENOENT;
        return -1;
    }
    bool reading = (flags & (O_ACCMODE | O_CREAT | O_TRUNC | O_APPEND)) == O_RDONLY;
    if (!reading) gdWriting(path);
    int part = name == NULL && !reading ? gdMutationPart(path, NULL) : gdSettingsPart(name);
    bool settings = part == 1;
    if (settings && reading) {
        int err = r->_errno;
        LightLock_Lock(&gd.lock);
        if (gd.copy == NULL && gd.writers == 0 && gd.state != -1 && !gdNewer()) gdFill(r, fd, path);
        if (gd.copy != NULL && gd.served < GD_SLOTS) {
            int i = 0;
            while (gd.slot[i].fd != NULL) i++;
            gdServe(i, fd, gd.copy, 0);
            LightLock_Unlock(&gd.lock);
            r->_errno = err;
            return 0;
        }
        if (
#ifdef CTRPORT_ROW_SETTINGS
            gdRowSettings ||
#endif
            (gd.editing && gd.copy != NULL)) {
            gd.editFailed = true;
            LightLock_Unlock(&gd.lock);
            r->_errno = EMFILE;
            return -1;
        }
        LightLock_Unlock(&gd.lock);
        gdSettle(); // (no slot left)
        r->_errno = err;
        return gd.real->open_r(r, fd, path, flags, mode);
    }
    // A .new the boot couldn't put in (gd.newPending) is the last whole settings, and the run read the defaults or an
    // older file: the writers emit what they read (argui's fps_counter, the menu's fps_screen) with any edit, so no
    // write of settings.ini is taken this run. The card keeps the .new; the next boot's listing puts it in.
    if (settings && !reading) {
        gdMissing(r, name); // (the listing first, if not yet made: it sets the flag)
        if (__atomic_load_n(&gd.newPending, __ATOMIC_ACQUIRE)) {
            r->_errno = EIO;
            return -1;
        }
    }
    int modeFlags = flags & ~O_BINARY;
    if (settings && name != NULL &&
        (modeFlags == (O_WRONLY | O_CREAT | O_TRUNC) || modeFlags == (O_WRONLY | O_CREAT | O_APPEND)) &&
        gdOpenWrite(r, fd, path, name, flags) == 0)
        return 0;
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings && part != 0) {
        r->_errno = EIO; // never fall through to the persistent settings file
        return -1;
    }
#endif
    if (part != 0 && !reading) gdSettle();
    bool direct = settings && !reading;
    uint32_t gen = 0;
    if (direct) {
        LightLock_Lock(&gd.io);
        LightLock_Lock(&gd.lock);
        // Non-truncating writes through cannot use the old card contents while a replacement is owed.
        bool blocked = gd.editing || gd.work != NULL || gd.leftNew ||
                       ((flags & O_TRUNC) == 0 && (gd.dirty || gd.retired[0] != 0));
        if (gd.editing) gd.editFailed = true;
        if (!blocked) gd.writers++;
        gen = gd.gen;
        LightLock_Unlock(&gd.lock);
        if (blocked) {
            LightLock_Unlock(&gd.io);
            r->_errno = EIO;
            return -1;
        }
    }
    int got = gd.real->open_r(r, fd, path, flags, mode);
    if (direct) {
        LightLock_Lock(&gd.lock);
        if (got != -1 && (flags & O_TRUNC) != 0) gdSupersede(gen);
        gdDropSettings();
        if (got != -1 && gd.writer[0] == NULL) gd.writer[0] = fd;
        else if (got != -1 && gd.writer[1] == NULL) gd.writer[1] = fd;
        else if (got == -1) gd.writers--;
        // (a third open writer is never counted down: no copy again this run)
        LightLock_Unlock(&gd.lock);
        LightLock_Unlock(&gd.io);
    }
    if (got != -1 && (flags & O_CREAT) != 0) gdCreated(path);
    return got;
}

static GD_CODE int gdClose(struct _reent* r, void* fd) {
    LightLock_Lock(&gd.lock);
    int i = gdSlot(fd);
    if (i >= 0) {
        GdCopy* copy = gd.slot[i].copy;
        gd.slot[i].fd = NULL;
        gd.served--;
        copy->refs--;
        bool kick = copy == gd.work && copy->refs == 0;
        if (kick) {
            // the last session's close: its contents are the file's now, for every read, and the worker's to write
            GdCopy* old = gd.copy;
            gd.copy = copy;
            gd.work = NULL;
            gdRelease(old);
            if (!gd.editing
#ifdef CTRPORT_ROW_SETTINGS
                && !gdRowSettings
#endif
            ) {
                gd.dirty = 1;
                __atomic_store_n(&gd.gen, gd.gen + 1u, __ATOMIC_RELEASE);
            } else {
                kick = false;
            }
        }
        gdRelease(copy);
        LightLock_Unlock(&gd.lock);
        if (kick) gdKick();
        return 0;
    }
    for (int w = 0; w < 2; w++)
        if (gd.writer[w] == fd && fd != NULL) {
            gd.writer[w] = NULL;
            gd.writers--;
        }
    LightLock_Unlock(&gd.lock);
    return gd.real->close_r(r, fd);
}

static GD_CODE ssize_t gdRead(struct _reent* r, void* fd, char* ptr, size_t len) {
    int i = gdSlot(fd);
    if (i < 0) return gd.real->read_r(r, fd, ptr, len);
    GdSlot* s = &gd.slot[i];
    if (s->mode != 0) {
        r->_errno = EBADF; // opened to write only
        return -1;
    }
    off_t left = s->pos < (off_t) s->copy->size ? (off_t) s->copy->size - s->pos : 0;
    if ((off_t) len > left) len = (size_t) left;
    memcpy(ptr, s->copy->text + s->pos, len);
    s->pos += (off_t) len;
    return (ssize_t) len;
}

static GD_CODE ssize_t gdWrite(struct _reent* r, void* fd, const char* ptr, size_t len) {
    int i = gdSlot(fd);
    if (i < 0) return gd.real->write_r(r, fd, ptr, len);
    GdSlot* s = &gd.slot[i];
    if (s->mode == 0) {
        r->_errno = EBADF; // opened to read only
        return -1;
    }
    LightLock_Lock(&gd.lock);
    GdCopy* c = s->copy;
    size_t at = s->mode == 2 ? c->size : (size_t) s->pos, end = at + len;
    if (end > c->cap) {
        // more room (only the sessions hold the work copy)
        size_t cap = c->cap;
        while (cap < end && cap < GD_WRITE_MAX) cap <<= 1;
        GdCopy* grown = cap >= end ? realloc(c, sizeof(GdCopy) + cap) : NULL;
        if (grown == NULL) {
            if (gd.editing) gd.editFailed = true;
            LightLock_Unlock(&gd.lock);
            r->_errno = ENOSPC;
            return -1;
        }
        grown->cap = (uint32_t) cap;
        for (int k = 0; k < GD_SLOTS; k++)
            if (gd.slot[k].fd != NULL && gd.slot[k].copy == c) gd.slot[k].copy = grown;
        gd.work = c = grown;
    }
    if (at > c->size) memset(c->text + c->size, 0, at - c->size);
    memcpy(c->text + at, ptr, len);
    s->pos = (off_t) end;
    if (end > c->size) c->size = (uint32_t) end;
    c->st.st_size = (off_t) c->size;
    LightLock_Unlock(&gd.lock);
    return (ssize_t) len;
}

static GD_CODE off_t gdSeek(struct _reent* r, void* fd, off_t pos, int dir) {
    int i = gdSlot(fd);
    if (i < 0) return gd.real->seek_r(r, fd, pos, dir);
    GdSlot* s = &gd.slot[i];
    off_t at = dir == SEEK_SET ? pos : dir == SEEK_CUR ? s->pos + pos : dir == SEEK_END ? (off_t) s->copy->size + pos : -1;
    if (at < 0) {
        r->_errno = EINVAL;
        return -1;
    }
    return s->pos = at;
}

static GD_CODE int gdFstat(struct _reent* r, void* fd, struct stat* st) {
    int i = gdSlot(fd);
    if (i < 0) return gd.real->fstat_r(r, fd, st);
    *st = gd.slot[i].copy->st;
    return 0;
}


#ifdef CTRPORT_ROW_SETTINGS
static bool gdRowPath(const char* path) {
    return gdRowSettings && gdMutationPart(path, gdName(path)) != 0;
}
#endif
static GD_CODE int gdStat(struct _reent* r, const char* path, struct stat* st) {
    const char* name = gdName(path);
    if (gdMissing(r, name)) {
        r->_errno = ENOENT;
        return -1;
    }
    if (gdSettingsPart(name) == 1) {
        // newer in memory: the copy's (a session's, if it made the file)
        LightLock_Lock(&gd.lock);
        GdCopy* c = (
#ifdef CTRPORT_ROW_SETTINGS
            gdRowSettings ||
#endif
            gdNewer()) ? (gd.copy != NULL ? gd.copy : gd.work) : NULL;
        if (c != NULL) *st = c->st;
        LightLock_Unlock(&gd.lock);
        if (c != NULL) return 0;
    }
    return gd.real->stat_r(r, path, st);
}

// Already-scheduled writes settle as before; don't retry a failed save during play. Exclude card write-back
// during the mutation, but allow a newer in-memory edit to publish while the card call runs.
static GD_CODE int gdMutateSettings(struct _reent* r, const char* from, const char* to, int fromPart, int toPart) {
    gdSettle();
    LightLock_Lock(&gd.io);
    bool primary = fromPart == 1 || toPart == 1;
    // An unresolved .new must not undo a successful delete or replacement at the next boot.
    if (primary && fromPart != 3 && (gd.leftNew || __atomic_load_n(&gd.newPending, __ATOMIC_ACQUIRE))) {
        LightLock_Unlock(&gd.io);
        r->_errno = EIO;
        return -1;
    }
    LightLock_Lock(&gd.lock);
    uint32_t gen = gd.gen;
    LightLock_Unlock(&gd.lock);
    int got = to != NULL ? gd.real->rename_r(r, from, to) : gd.real->unlink_r(r, from);
    LightLock_Lock(&gd.lock);
    if (got == 0) {
        if (primary) gdSupersede(gen);
        if (fromPart == 3 && toPart != 3) {
            gd.leftNew = 0;
            __atomic_store_n(&gd.newPending, false, __ATOMIC_RELEASE);
        } else if (toPart == 3) {
            gd.leftNew = 1;
        }
    }
    gdDropSettings();
    LightLock_Unlock(&gd.lock);
    LightLock_Unlock(&gd.io);
    return got;
}

static GD_CODE int gdRename(struct _reent* r, const char* from, const char* to) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowPath(from) || gdRowPath(to)) { r->_errno = EIO; return -1; }
#endif
    gdWriting(from);
    int fromPart = gdMutationPart(from, gdName(from)), toPart = gdMutationPart(to, gdName(to));
    int got = (fromPart != 0 || toPart != 0) ? gdMutateSettings(r, from, to, fromPart, toPart) :
                                             gd.real->rename_r(r, from, to);
    if (got == 0) gdCreated(to);
    return got;
}

static GD_CODE int gdUnlink(struct _reent* r, const char* path) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowPath(path)) { r->_errno = EIO; return -1; }
#endif
    gdWriting(path);
    int part = gdMutationPart(path, gdName(path));
    return part != 0 ? gdMutateSettings(r, path, NULL, part, 0) : gd.real->unlink_r(r, path);
}

static GD_CODE int gdMkdir(struct _reent* r, const char* path, int mode) {
    int got = gd.real->mkdir_r(r, path, mode);
    if (got == 0) gdCreated(path);
    return got;
}

static GD_CODE int gdLink(struct _reent* r, const char* existing, const char* link) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowPath(existing) || gdRowPath(link)) { r->_errno = EIO; return -1; }
#endif
    int got = gd.real->link_r(r, existing, link);
    if (got == 0) gdCreated(link);
    return got;
}

// ===[ The card's settings.ini from the copy: settings.ini.tmp written whole, renamed .new, the old one removed, .new
// renamed in; any step cut short leaves a settings.ini whole (the old or the new) or a .new the listing puts in ]===

// The steps through the device below; 0 done, else the step that failed.
static GD_CODE int gdWriteOut(struct _reent* r, const GdCopy* c) {
    char path[3][96], *ini = path[0], *tmp = path[1], *neu = path[2];
    if (!gdPaths(path)) return 1;
    void* fd = malloc(gd.real->structSize);
    if (fd == NULL) return 1;
    int step = 1;
    if (gd.real->open_r(r, fd, tmp, O_WRONLY | O_CREAT | O_TRUNC, 0666) != -1) {
        gdCreated(tmp);
        step = 0;
        for (uint32_t at = 0; at < c->size && step == 0;) {
            ssize_t n = gd.real->write_r(r, fd, c->text + at, c->size - at);
            if (n <= 0) step = 2;
            else at += (uint32_t) n;
        }
        if (gd.real->close_r(r, fd) != 0 && step == 0) step = 2;
    }
    free(fd);
    if (step != 0) return step;
    if (gd.real->rename_r(r, tmp, neu) != 0) return 3;
    gd.leftNew = 1;
    gdCreated(neu);
    if (gd.real->unlink_r(r, ini) != 0 && r->_errno != ENOENT) return 4;
    if (gd.real->rename_r(r, neu, ini) != 0) return 5;
    gd.leftNew = 0;
    gdCreated(ini);
    return 0;
}

// Writes the copy while it is newer than the card, the latest each time (the worker; the exit, and a call that needs
// the card's own file, on their thread after any write the worker is making).
static GD_CODE void gdSaveNow(void) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings) return;
#endif
    if (gd.real == NULL) return;
    struct _reent* r = GD_REENT();
    int err = r->_errno;
    // Outside newlib's dispatch (the worker, the exit) r->deviceData is whatever this thread's last dispatched call
    // left there (NULL on the worker, romfs's after a romfs read): libctru's archive_rename reads through it.
    void* dev = r->deviceData;
    r->deviceData = gd.real->deviceData;
    LightLock_Lock(&gd.io);
    for (;;) {
        LightLock_Lock(&gd.lock);
        GdCopy* c = gd.dirty && !gd.editing ? gd.copy : NULL;
        if (c != NULL) {
            c->refs++;
            gd.dirty = 0;
            gd.saving = 1;
        } else {
            gd.saving = 0;
            if (gd.state == -1) gdDropSettings();
        }
        LightLock_Unlock(&gd.lock);
        if (c == NULL) break;
        uint64_t t0 = GD_TICKS();
        r->_errno = 0;
        int step = gdWriteOut(r, c);
        // (gdWritten and gdNotWritten log as logInfo did, then keep a failed copy for a later try)
        if (step == 0) gdWritten(gdSaved, (unsigned long) ((GD_TICKS() - t0) / GD_TICKS_PER_MS));
        else gdNotWritten(gdNotSaved, step, r->_errno);
        LightLock_Lock(&gd.lock);
        c->refs--;
        gdRelease(c);
        LightLock_Unlock(&gd.lock);
    }
    LightLock_Unlock(&gd.io);
    r->deviceData = dev;
    r->_errno = err;
}

// A write cut short, found by the listing (the caller holds the lock): a .tmp may be partial, so it goes; a .new is
// whole, so it goes in, over settings.ini if that is still there. False: a .new is left (its rename refused).
static GD_CODE bool gdRecover(struct _reent* r, int found) {
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings) return true;
#endif
    char path[3][96], *ini = path[0], *tmp = path[1], *neu = path[2];
    if (!gdPaths(path)) return (found & 8) == 0;
    int err = r->_errno;
    bool in = true;
    if ((found & 4) != 0) gd.real->unlink_r(r, tmp);
    if ((found & 8) != 0) {
        if ((found & 2) != 0) gd.real->unlink_r(r, ini);
        r->_errno = 0;
        in = gd.real->rename_r(r, neu, ini) == 0;
        // Listed before it was there; listed after a refused rename too: a card may have made it, and a name listed
        // by mistake costs only a lookup.
        gdBloom(strrchr(ini, '/') + 1, true);
    }
    if (in) logInfo(gdRecovered, found);
    else logInfo(gdNewKept, r->_errno);
    r->_errno = err;
    return in;
}

// ===[ A failed write tried again ]===
// gdSaveNow takes the copy off gd.dirty before it writes, so a write that failed (the .tmp's create or write refused:
// a full or busy card, the open-file limit) was never tried again, not even at the exit, and the change was lost at the
// next boot with the old settings.ini on the card. Now a failed copy stays owed: the next save writes the latest anyway,
// and the exit tries it again (twice more if that fails too: a bounded number of tries, not a bound in time, since each
// try waits for the card). Not at once during play: gdSaveNow would loop on a dead card. Late code of its own
// (.text_gdretry, late_reserve.ld) so nothing of the layer moves: gdSaveNow only calls these two in place of logInfo.
// Its state in gd.retired is read and written under gd.lock: [0] a copy owed to the card, [1] the
// exit's tries, [2] the exit's call registered (under gd.io), [3] the exit begun (host tests only).
// The exit's call (atexit, registered at the first failure, after gdExit, so it runs first) stops the worker as gdExit
// does and joins it before it takes the debt: a write the worker was still making, or still waiting to make, between
// the start of the exit and gdExit (other exit calls run in between) can't fail after the debt is taken and be
// forgotten. Then it writes what is owed itself, so the debt is written whichever of the two runs last (a first failure
// during the exit registers it then, and newlib runs it after the call under way, possibly gdExit).
#ifdef GAMEDIR_HOST_TEST
#define GDR_CODE __attribute__((noipa, unused))
#define GD_QUITTING() (gd.retired[3] != 0)
#define GD_PAUSE() ((void) 0)
#ifndef GD_JOIN
#define GD_JOIN() ((void) 0) // (a fixture's worker runs here: its write still under way at the exit)
#endif
#define GD_STOP() (gd.retired[3] = 1, GD_JOIN())
#else
#define GDR_CODE __attribute__((noipa, section(".text_gdretry")))
#define GD_QUITTING() (__atomic_load_n(&gd.quit, __ATOMIC_ACQUIRE) != 0)
#define GD_PAUSE() svcSleepThread(50000000LL)
#define GD_STOP() gdStopWorker()
// As gdExit's first lines: the worker told to stop, and joined after any write it is making (twice is harmless: a
// finished thread's join returns at once).
static GDR_CODE void gdStopWorker(void) {
    __atomic_store_n(&gd.quit, 1, __ATOMIC_RELEASE);
    Thread t = gd.thread;
    if (t != NULL && t != threadGetCurrent()) {
        LightEvent_Signal(&gd.wake);
        threadJoin(t, U64_MAX);
    }
}
#endif

// The exit's call for a copy owed: the worker stopped first, then the debt is newer than the card again, and written.
static GDR_CODE void gdOwedAtExit(void) {
    GD_STOP();
    LightLock_Lock(&gd.lock);
    if (gd.retired[0] != 0 && gd.copy != NULL) gd.dirty = 1;
    gd.retired[0] = 0;
    LightLock_Unlock(&gd.lock);
    gdSaveNow();
}

static GDR_CODE void gdWritten(const char* fmt, unsigned long ms) {
    logInfo(fmt, ms);
    LightLock_Lock(&gd.lock);
    gd.retired[0] = 0; // (gd.io held: the latest copy is on the card, or a newer one is dirty and written next)
    if (!gd.dirty) __atomic_store_n(&gd.optionsWrite, 0u, __ATOMIC_RELEASE);
    LightLock_Unlock(&gd.lock);
}

// gdKeepOn's and gdNotWritten's branches to gdPaths and gdRecover (the asm below; why: at gdKeepOn).
#ifdef GAMEDIR_HOST_TEST
#define gdKeepPaths gdPaths
#define gdKeepRecover gdRecover
#else
bool gdKeepPaths(char (*path)[96]);
bool gdKeepRecover(struct _reent* r, int found);
#endif

// gdSaveNow's failed write (gd.io held, not gd.lock).
// A write that failed after its .tmp became the .new (gdWriteOut steps 4, 5), or one stopped by a .new already there
// (step 3), can leave that .new the only whole copy: the next write removed it (gd.leftNew) before its own .tmp became
// the .new, so a power cut there left no settings at all, or only a settings.ini a write outside the copy cut
// short. A .new is whole (only a written, closed .tmp becomes one). No write removes a .new. A .new found on
// the card is put in at once, over settings.ini if that is there,
// as a boot's listing puts it in (gdRecover); if that fails too it stays, the run's next writes stop at their rename
// onto it (step 3, the .tmp left; the card renames onto no existing name) and try again to put it in, and so does the
// next boot. Whether settings.ini is there says nothing of whether it is whole. Two stats, on a failed write
// only.
static GDR_CODE void gdNotWritten(const char* fmt, int step, int err) {
    logInfo(fmt, step, err);
    char path[3][96];
    bool put = false;
    struct stat st;
    struct _reent* r = GD_REENT(); // (gdSaveNow set its deviceData; gdRecover keeps its errno)
    // A refused rename onto .new can mean it already exists; stat alone can't prove absence on error.
    if (step == 3) gd.leftNew = 1;
    if (gdKeepPaths(path) && gd.real->stat_r(r, path[2], &st) == 0) {
        int found = gd.real->stat_r(r, path[0], &st) == 0 ? 8 | 2 : 8;
        LightLock_Lock(&gd.lock);
        gd.leftNew = !gdKeepRecover(r, found);
        LightLock_Unlock(&gd.lock);
        put = step > 3 && !gd.leftNew; // this copy's own .new; at step 3 an earlier one's
    }
    bool quitting = GD_QUITTING(), again = false, owed;
    LightLock_Lock(&gd.lock);
    // (gd.dirty set: a newer copy came meanwhile, and the loop writes it next)
    if (!gd.dirty && gd.copy != NULL) {
        if (!quitting) gd.retired[0] = 1;
        else again = gd.retired[1]++ < 2u;
        gd.dirty = again;
        if (gd.optionsWrite != 0) __atomic_store_n(&gd.optionsWrite, put ? 0u : 2u, __ATOMIC_RELEASE);
    }
    owed = gd.retired[0] != 0;
    LightLock_Unlock(&gd.lock);
    if (again) GD_PAUSE();
    if (!quitting && owed && gd.retired[2] == 0) {
        gd.retired[2] = 1;
        atexit(gdOwedAtExit);
    }
}

// ===[ settings.ini kept whole when the listing fails ]===
//
// Off, every settings.ini write went to the card as the writers make it: the options menu's save truncates the file
// (ctr_display.c's fopen "w") and appends four parts, with no error checks, so a card error mid-save left a cut file
// and the old settings lost. A listing that fails, or finds a name outside plain ASCII, says nothing about
// settings.ini's copy, which needs only the file's plain name: then the layer stays on with a listing that has every
// name (each lookup goes to the card, as off), and settings.ini's writes keep going to the copy and out whole
// (gdWriteOut, and gdNotWritten's retry). Off for good, as before, after a write by an unusual path or the folder made
// anew (the copy can't be trusted then), or with no memory for the listing. The log line at the log's opening then
// reads "0 names listed" (gd.count). gdTurnOff (the caller holds the lock) calls it in place of logInfo.
// gdTurnOff's line is the hook, not a call of its own: a call of anything else there makes the compiler emit the
// layer's functions and constants in another order (every one moves). So on the console every logInfo of this file is
// gdLogInfo (the #define at the top), which goes straight on to logInfo, and after gdTurnOff's line (its format,
// gdOff) to gdKeepOn too. gdKeepOn never names the reasons' constants either (that too reorders): their first letters
// tell them apart (gdWhyList "listing failed", gdWhyName "a name outside plain ASCII"; gdWhyPath "a write ...",
// gdWhyFolder "the folder ...").
// No listing then finds a write cut short: a settings.ini.new left by a power cut after the old settings.ini
// went is the only whole copy, and the first read of settings.ini (the listing comes first) would find none and the
// game its defaults, and the next save remove that .new. Open the .new directly before any read of settings.ini:
// libctru's stat can turn a refused file open into ENOENT. Put it in with gdRecover (a .tmp is left: gdWriteOut opens
// it truncated). Unless the open proves absence or recovery succeeds, refuse the run's settings writes and let the
// next boot try again. A lab snapshot is independent of both persistent files. On the console gdPaths and gdRecover
// are reached through two branches in the asm below (gdKeepPaths,
// gdKeepRecover), for the same reason: a call of either from here moves the layer's functions (gdRead goes ahead of
// gdRelease). They keep their own names (a clone would not link).
GDR_CODE __attribute__((used)) void gdKeepOn(const char* why) {
    if (why[0] != 'l' && why[2] != 'n') return;
    if (gd.bits == NULL) gd.bits = malloc(GD_BITS / 8u);
    if (gd.bits == NULL) {
#ifdef CTRPORT_ROW_SETTINGS
        if (!gdRowSettings)
#endif
            gd.newPending = true; // recovery needs the listing; do not write over an unprobed replacement
        return;
    }
    memset(gd.bits, 0xff, GD_BITS / 8u);
    gd.count = 0;
#ifdef CTRPORT_ROW_SETTINGS
    if (!gdRowSettings)
#endif
    {
        struct _reent* r = GD_REENT();
        void* dev = r->deviceData;
        int err = r->_errno;
        r->deviceData = gd.real->deviceData; // (as gdSaveNow: inside the dispatch it already is)
        gd.newPending = true;
        char path[3][96];
        if (gdKeepPaths(path)) {
            void* fd = malloc(gd.real->structSize);
            if (fd != NULL) {
                r->_errno = 0;
                if (gd.real->open_r(r, fd, path[2], O_RDONLY, 0) == -1) {
                    gd.newPending = r->_errno != ENOENT;
                } else if (gd.real->close_r(r, fd) == 0) {
                    // (2: settings.ini removed first if it is there; none is fine)
                    gd.newPending = !gdKeepRecover(r, 8 | 2);
                }
                free(fd);
            }
        }
        r->deviceData = dev;
        r->_errno = err;
    }
    __atomic_store_n(&gd.state, 1, __ATOMIC_RELEASE); // the bits first
}
#ifndef GAMEDIR_HOST_TEST
// r0 the format, r1 on: logInfo's arguments, untouched on the way to it.
__asm__(".pushsection .text_gdretry, \"ax\", %progbits\n\t"
        ".align 2\n\t"
        ".global gdLogInfo\n\t"
        ".type gdLogInfo, %function\n"
        "gdLogInfo:\n\t"
        "ldr ip, 1f\n\t"
        "cmp r0, ip\n\t"
        "bne logInfo\n\t"
        "push {r1, lr}\n\t"
        "bl logInfo\n\t"
        "pop {r0, lr}\n\t"
        "b gdKeepOn\n"
        "1:\t.word gdOff\n\t"
        ".size gdLogInfo, . - gdLogInfo\n\t"
        ".global gdKeepPaths\n\t"
        ".type gdKeepPaths, %function\n"
        "gdKeepPaths:\n\t"
        "b gdPaths\n\t"
        ".size gdKeepPaths, . - gdKeepPaths\n\t"
        ".global gdKeepRecover\n\t"
        ".type gdKeepRecover, %function\n"
        "gdKeepRecover:\n\t"
        "b gdRecover\n\t"
        ".size gdKeepRecover, . - gdKeepRecover\n\t"
        ".popsection");
#endif

#ifdef GAMEDIR_HOST_TEST
static GD_CODE void gdKick(void) { GD_KICK(); }
// As on the console: the exit's owed-copy call (atexit, registered after gdExit, so first: it stops the worker), then
// gdExit's own write.
static GD_CODE void gdExit(void) {
    gdOwedAtExit();
    gd.retired[3] = 1;
    gdSaveNow();
}
#else
// The worker: woken by a session's last close, it waits for the writes to go quiet (the menu's save closes and
// reopens the file four times), then writes the latest copy. The exit's signal (gd.quit) ends any wait at once; a
// write already under way finishes first (the exit joins the thread).
static GD_CODE void gdWorker(void* arg) {
    (void) arg;
    for (;;) {
        LightEvent_Wait(&gd.wake);
        uint32_t gen;
        do {
            if (__atomic_load_n(&gd.quit, __ATOMIC_ACQUIRE)) return;
            gen = __atomic_load_n(&gd.gen, __ATOMIC_ACQUIRE);
            LightEvent_WaitTimeout(&gd.wake, GD_QUIET_NS); // a later close, or the exit, ends it early
        } while (gen != __atomic_load_n(&gd.gen, __ATOMIC_ACQUIRE) || __atomic_load_n(&gd.work, __ATOMIC_ACQUIRE) != NULL ||
                 __atomic_load_n(&gd.quit, __ATOMIC_ACQUIRE));
        gdSaveNow();
    }
}

static GD_CODE void gdKick(void) {
    if (__atomic_load_n(&gd.quit, __ATOMIC_ACQUIRE)) {
        gdSaveNow(); // the exit has begun: written here, now
        return;
    }
    if (gd.thread == NULL) {
        // below the caller's priority, on its core: it runs while the game thread waits (for the frame, say). Not
        // detached: the exit joins it.
        s32 prio = 0x30;
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        LightEvent_Init(&gd.wake, RESET_ONESHOT);
        gd.thread = threadCreate(gdWorker, NULL, GD_STACK, prio < 0x3F ? prio + 1 : prio, -2, false);
        if (gd.thread == NULL) {
            gdSaveNow(); // no worker: written here, as before
            return;
        }
    }
    LightEvent_Signal(&gd.wake);
}

// The exit (atexit; main's return after HOME -> Close, the menu's quit or SELECT+START, and exit() after an error
// screen all come here; lab mode's crash path leaves without it and keeps the card's whole old file): the worker stops
// after any write it is making, then whatever is still newer than the card is written here, before libctru's exit
// closes the FS session and unmaps the heap the worker's stack is on.
static GD_CODE void gdExit(void) {
    __atomic_store_n(&gd.quit, 1, __ATOMIC_RELEASE);
    Thread t = gd.thread;
    if (t != NULL) {
        if (t == threadGetCurrent()) return; // (never: the worker doesn't exit; a fault there leaves by lab's path)
        LightEvent_Signal(&gd.wake);
        threadJoin(t, U64_MAX);
    }
    gdSaveNow();
}
#endif

// Options rewrites a file in several fopen/close calls. Keep those intermediate copies in RAM until all the
// writers have supplied their keys, then publish the complete file once to the existing worker.
#define GD_EDIT __attribute__((noinline, section(".text_settings_edit")))
static const char gdEditFailed[] __attribute__((section(".rodata_settings_edit"))) =
    "Settings: could not preserve the original file at %s; changes were not saved\n";
enum { GD_EDIT_CONFIRM_ALIAS = 0 };
static const char gdEditAliases[][2][16] __attribute__((section(".rodata_settings_edit"))) = {
    [GD_EDIT_CONFIRM_ALIAS] = {"confirm_with_b", "map_a"},
    {"other_screen", "bottom_mode"},
    {"stereo_hd", "stereo_mode"},
    {"smooth_text", "crisp_text"},
    {"smooth_bones", "crisp_bones"},
    {"smooth_numbers", "crisp_numbers"},
    {"smooth_soul", "crisp_soul"},
};
static const char gdEditMapB[] __attribute__((section(".rodata_settings_edit"))) = "map_b";

GD_EDIT bool CtrGamedir_beginSettings(const char* path) {
    bool ok = false;
    const char* name = gdName(path);
    if (gd.real != NULL && gdSettingsPart(name) == 1) {
        struct _reent* r = GD_REENT();
        void* device = r->deviceData;
        r->deviceData = gd.real->deviceData;
        gdMissing(r, name); // finish recovery of an earlier write before taking its snapshot (a .new not put in: refused)
        LightLock_Lock(&gd.lock);
        if (!gd.newPending && !gd.editing && gd.work == NULL && gd.writers == 0) {
            if (gd.copy != NULL) {
                ok = true;
            } else {
                void* fd = malloc(gd.real->structSize);
                if (fd != NULL) {
                    ok = gdFill(r, fd, path) >= 0;
                    free(fd);
                }
            }
            if (ok) {
                gd.beforeEdit = gd.copy;
                if (gd.beforeEdit != NULL) gd.beforeEdit->refs++;
                gd.editFailed = false;
                gd.editInvalidated = false;
                gd.editing = true;
            }
        }
        LightLock_Unlock(&gd.lock);
        r->deviceData = device;
    }
    if (!ok) {
        gd.editLost = 1;
        logInfo(gdEditFailed, path);
    }
    return ok;
}

static GD_EDIT const char* gdEditLineEnd(const char* line, const char* end) {
    const char* newline = memchr(line, '\n', (size_t)(end - line));
    return newline != NULL ? newline + 1 : end;
}

static GD_EDIT size_t gdEditKey(const char** line, const char* end) {
    const char* p = *line;
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    *line = p;
    if (p == end || *p == '#' || *p == ';') return 0;
    while (p < end && *p != '=' && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
    size_t len = (size_t)(p - *line);
    while (p < end && (*p == ' ' || *p == '\t')) ++p;
    return p < end && *p == '=' ? len : 0;
}

static GD_EDIT bool gdEditHasKey(const GdCopy* copy, const char* key, size_t len) {
    const char* end = copy->text + copy->size;
    for (const char* line = copy->text; line < end;) {
        const char* next = gdEditLineEnd(line, end);
        if (gdEditKey(&line, next) == len && memcmp(line, key, len) == 0) return true;
        line = next;
    }
    return false;
}

static GD_EDIT bool gdEditReplaced(const GdCopy* copy, const char* key, size_t len) {
    if (gdEditHasKey(copy, key, len)) return true;
    for (size_t i = 0; i < sizeof(gdEditAliases) / sizeof(gdEditAliases[0]); ++i) {
        const char* old = gdEditAliases[i][0];
        if (strlen(old) != len || memcmp(key, old, len) != 0) continue;
        const char* modern = gdEditAliases[i][1];
        // The old confirm switch sets both buttons when enabled.
        return gdEditHasKey(copy, modern, strlen(modern))
            && (i != GD_EDIT_CONFIRM_ALIAS || gdEditHasKey(copy, gdEditMapB, sizeof(gdEditMapB) - 1));
    }
    return false;
}

static GD_EDIT GdCopy* gdEditMerge(const GdCopy* old, GdCopy* edit) {
    if (old == NULL) return edit;
    uint32_t cap = old->size + edit->size + 1;
    GdCopy* merged = gdNewCopy(edit, edit, cap < GD_WRITE_MAX ? cap : GD_WRITE_MAX);
    if (merged == NULL) return NULL;
    const char* end = old->text + old->size;
    for (const char* line = old->text; line < end;) {
        const char* next = gdEditLineEnd(line, end);
        const char* key = line;
        size_t len = gdEditKey(&key, next);
        if (len != 0 && !gdEditReplaced(edit, key, len)) {
            size_t bytes = (size_t)(next - line);
            bool newline = merged->size != 0 && merged->text[merged->size - 1] != '\n';
            if (merged->size + newline + bytes > merged->cap) {
                free(merged);
                return NULL;
            }
            if (newline) merged->text[merged->size++] = '\n';
            memcpy(merged->text + merged->size, line, bytes);
            merged->size += bytes;
        }
        line = next;
    }
    merged->st.st_size = (off_t) merged->size;
    return merged;
}

GD_EDIT void CtrGamedir_endSettings(const char* path) {
    LightLock_Lock(&gd.lock);
    GdCopy* original = gd.beforeEdit;
    GdCopy* edit = gd.copy;
    bool changed = edit != original;
    bool failed = gd.editFailed;
    GdCopy* result = !failed && edit != NULL && changed ? gdEditMerge(original, edit) : NULL;
    gd.copy = result != NULL ? result : gd.editInvalidated ? NULL : original;
    gd.editing = false;
    gd.beforeEdit = NULL;
    if (original != NULL) original->refs--;
    gdRelease(original);
    if (changed) gdRelease(edit);
    if (result != NULL
#ifdef CTRPORT_ROW_SETTINGS
        && !gdRowSettings
#endif
    ) {
        gd.dirty = 1;
        __atomic_store_n(&gd.optionsWrite, 1u, __ATOMIC_RELEASE);
        __atomic_store_n(&gd.gen, gd.gen + 1u, __ATOMIC_RELEASE);
    }
    bool kick = gd.dirty;
    LightLock_Unlock(&gd.lock);
    if (kick) gdKick();
    // The benchmark write guard can skip the whole settings rewrite without an I/O error.
    if (result == NULL && (changed || failed)) {
        gd.editLost = 1; // for the rest of the run: a later edit writes only its own changes
        logInfo(gdEditFailed, path);
    }
}

#ifdef ENABLE_WAD16
// Whether an options change is not on the card and its write has failed (z_savewarn.c's page).
GD_EDIT bool CtrGamedir_optionsLost(void) {
    return gd.editLost || __atomic_load_n(&gd.optionsWrite, __ATOMIC_ACQUIRE) == 2;
}
#endif

// The log file opens (ctr_exit.c). DELTARUNE loses the lines logged before it, so it says the listing's line (or why
// it's off) and the settings read again; UNDERTALE's log keeps them (ctr_log.c's early log), so it says them once.
GD_CODE void __wrap_CtrLog_openFile(const char* path) {
#if defined(ENABLE_WAD16) && !defined(GAMEDIR_HOST_TEST)
    extern void CtrPreviousLog_open(const char*);
    CtrPreviousLog_open(path);
#else
    __real_CtrLog_openFile(path);
    if (gd.state == 1) logInfo(gdListed, (int) gd.count, (unsigned long) gd.ms, gdDir());
    else if (gd.state == -1) logInfo(gdOff, gd.why);
    if (gd.readSize != 0) logInfo(gdReadLine, (unsigned long) (gd.readSize - 1u), (unsigned long) gd.readHash);
#endif
}

#ifdef ENABLE_WAD16
bool CtrGamedir_visitBootSettings(void (*line)(const char*, void*), void* context);

// Only the loading screen's complete snapshot, or an already-known absence.
// Never open, fill, or settle settings here. The callback must not do I/O.
GD_CODE bool CtrGamedir_visitBootSettings(void (*line)(const char*, void*), void* context) {
    if (gd.real == NULL) return false;
#ifdef CTRPORT_ROW_SETTINGS
    if (gdRowSettings) return false;
#endif
    LightLock_Lock(&gd.lock);
    const GdCopy* copy = gd.copy;
    bool known = gd.state == 1 && gd.why == NULL && !gdNewer() && gd.writers == 0 &&
                 (copy != NULL || !gdBloom(gdSettings, false));
    if (known && copy != NULL) {
        for (uint32_t at = 0; at < copy->size;) {
            char text[128];
            size_t n = copy->size - at;
            if (n >= sizeof(text)) n = sizeof(text) - 1;
            const char* start = copy->text + at;
            const char* newline = memchr(start, '\n', n);
            if (newline != NULL) n = (size_t) (newline - start) + 1;
            memcpy(text, start, n);
            text[n] = '\0';
            line(text, context);
            at += (uint32_t) n;
        }
    }
    LightLock_Unlock(&gd.lock);
    return known;
}
#endif

// This layer's calls over the device's, each where the device has one; the first 7 it must have (and no symlink_r).
#define GD_CALL(f) ((uint8_t) (offsetof(devoptab_t, f) / sizeof(void*)))
static const uint8_t gdCallAt[11] GD_RO = { GD_CALL(open_r),   GD_CALL(close_r),  GD_CALL(read_r),  GD_CALL(stat_r),
                                            GD_CALL(rename_r), GD_CALL(unlink_r), GD_CALL(mkdir_r), GD_CALL(write_r),
                                            GD_CALL(seek_r),   GD_CALL(fstat_r),  GD_CALL(link_r) };
static const void* const gdCalls[11] GD_RO = { gdOpen,   gdClose,  gdRead,  gdStat,  gdRename, gdUnlink,
                                               gdMkdir,  gdWrite,  gdSeek,  gdFstat, gdLink };

GD_CODE void CTR_OPENFILES_GAMEDIR(void) {
    CTR_OPENFILES_AFTER_GAMEDIR();
    const devoptab_t* real = GetDeviceOpTab(gdFolder);
    if (real == NULL || gd.real != NULL || real->symlink_r != NULL) return;
    gd.tab = *real;
    for (int k = 0; k < 11; k++) {
        const void** at = (const void**) &gd.tab + gdCallAt[k];
        if (*at != NULL) *at = gdCalls[k];
        else if (k < 7) return;
    }
    LightLock_Init(&gd.lock);
    LightLock_Init(&gd.io);
    gd.real = real;
    // Replaces the device of the same name in place.
    if (AddDevice(&gd.tab) < 0) gd.real = NULL;
    else atexit(gdExit); // the exit waits for the last write
}

#if defined(ENABLE_WAD16) && !defined(GAMEDIR_HOST_TEST)
// The cold FS call bypasses devoptab. Keep the notification entry out of this object's captured code block.
void CtrGamedir_noteLogRotation(const char* path);
__attribute__((noipa, section(".text_gamedir_log_rotation")))
void CtrGamedir_noteLogRotation(const char* path) {
    gdCreated(path);
}
#endif

#if defined(ENABLE_WAD16)
// sdboot (UNDERTALE): the watchdog deletes a stale hang.txt as it starts (ctr_watchdog.c), and a
// delete of a name that isn't there costs the card a scan of the whole folder: 1.1 s in a cluttered one on an original
// 2DS, about 60 ms in a tidy folder. The listing is exact for that name at that point, though it never answers for it
// otherwise (gdDirect: written straight through the FS service): it is made at C3D_Init, before the watchdog starts,
// and nothing writes the report before the watchdog does. Placed per model (ctr_place.h; late-order.json per_model):
// code in .text_sdboot on both models (on Old a named capacity override), constants in
// .aacout.text.sdboot on Old and .text_sdboot on New.
#ifdef GAMEDIR_HOST_TEST
#define GD_SDBOOT GD_CODE
#define GD_SDBOOT_RO GD_RO
#else
#include "ctr_place.h"
#define GD_SDBOOT __attribute__((noipa)) UT_COLD_TEXT(sdboot)
#define GD_SDBOOT_RO UT_COLD_TEXT_CONST(sdboot)
#endif
// 1: the game folder's listing may hold this plain name there (a false match included), 0: it doesn't, -1: no answer
// (not listed yet, the listing off, kept on without one, or not a plain name in the game folder). Kept on (gdKeepOn:
// the listing failed or met 4,096 names it couldn't read, gd.why set) the bits are all ones: no answer either, so the
// watchdog's line doesn't call it listed.
int CtrGamedir_listed(const char* path);
GD_SDBOOT int CtrGamedir_listed(const char* path) {
    const char* name = gdName(path);
    if (name == NULL || *name == '\0' || __atomic_load_n(&gd.state, __ATOMIC_ACQUIRE) != 1) return -1;
    LightLock_Lock(&gd.lock);
    int listed = gd.state != 1 || gd.why != NULL ? -1 : gdBloom(name, false) ? 1 : 0;
    LightLock_Unlock(&gd.lock);
    return listed;
}
#endif

// The console's FS calls; the host harness defines its own first (GAMEDIR_HOST_FS).
#if defined(ENABLE_WAD16) && (!defined(GAMEDIR_HOST_TEST) || defined(GAMEDIR_HOST_FS))
#include <stdio.h>
// One line per startup, whatever happened: "Watchdog: /3ds/undertale-3ds/hang.txt not listed, no delete (FS 00000000)",
// "... listed, deleted", "... no full listing, deleted", "... <either>, delete failed (FS c8804478)" (the FS service's
// code: c8804478 is no such file), or "Watchdog: SD card not opened, no delete (FS ...)". UNDERTALE Old's AAC text is
// tight (aac_capacity.py), so the words are short and "listed" is the tail of "not listed".
static const char gdReportLine[] GD_SDBOOT_RO = "Watchdog: %s %s, %s (FS %08lx)\n";
static const char gdReportAbsent[] GD_SDBOOT_RO = "not listed";
static const char gdReportUnknown[] GD_SDBOOT_RO = "no full listing";
static const char gdReportDeleted[] GD_SDBOOT_RO = "deleted";
static const char gdReportFailed[] GD_SDBOOT_RO = "delete failed";
static const char gdReportNoDelete[] GD_SDBOOT_RO = "no delete";
static const char gdReportCard[] GD_SDBOOT_RO = "SD card";
static const char gdReportNotOpened[] GD_SDBOOT_RO = "not opened";
// FSUSER_DeleteFile's place in CtrWatchdog_start: the delete only when the listing may hold the report, or has no
// answer. Not seen: a report written to the card after the listing by a writer that
// goes straight to the FS service (none does before the watchdog starts; the watchdog's own report comes after this)
// is then kept; the next boot's listing has it, and that boot deletes it.
Result CtrGamedir_deleteReport(FS_Archive archive, FS_Path path);
GD_SDBOOT Result CtrGamedir_deleteReport(FS_Archive archive, FS_Path path) {
    int listed = CtrGamedir_listed((const char*) path.data);
    Result result = listed == 0 ? 0 : FSUSER_DeleteFile(archive, path);
    logInfo(gdReportLine, (const char*) path.data,
            listed == 0 ? gdReportAbsent : listed > 0 ? gdReportAbsent + 4 : gdReportUnknown,
            listed == 0 ? gdReportNoDelete : R_FAILED(result) ? gdReportFailed : gdReportDeleted,
            (unsigned long) (uint32_t) result);
    return result;
}
// FSUSER_OpenArchive's place there (the card's archive, for the delete and the watchdog's report): a failed open is
// that startup's line.
Result CtrGamedir_openReportArchive(FS_Archive* archive, FS_ArchiveID id, FS_Path path);
GD_SDBOOT Result CtrGamedir_openReportArchive(FS_Archive* archive, FS_ArchiveID id, FS_Path path) {
    Result result = FSUSER_OpenArchive(archive, id, path);
    if (R_FAILED(result))
        logInfo(gdReportLine, gdReportCard, gdReportNotOpened, gdReportNoDelete, (unsigned long) (uint32_t) result);
    return result;
}

// data.win's sparse ROOM pass (data_win.c readFileRange, UNDERTALE on the console): fread's place. With a 32 KiB merge
// gap a window holds more bytes between headers, which nothing parses (room contents, read when the room is entered);
// a read of them that comes back short would cost the pass, so then the window's headers are read one at a time, as
// they were each in a window of their own at 4 KiB. The pointer table is found from the reads: readRoomHeadersOnly
// reads the 4-byte count first, then the table right after it in the file (count x 4 bytes), then the windows; its
// buffer holds the chunk at the file's offsets, so the table is at the window's address less their distance in the
// file. gd.roomScan records the count's file offset and value, then the table's. Any other short read (the count,
// the table, a header itself) stays short: readRoomHeadersOnly then reads the whole chunk (CtrDataWin_readWhole's line).
static const char gdRoomLine[] GD_SDBOOT_RO = "data.win ROOM: %lu B at %lu read short, %lu headers alone: %s\n";
static const char gdRoomOk[] GD_SDBOOT_RO = "ok";
static const char gdRoomWhole[] GD_SDBOOT_RO = "data.win ROOM: sparse read failed, whole chunk next (seek %d)\n";
size_t LoadTrace_read(void* destination, size_t size, size_t count, FILE* file);
int LoadTrace_seek(FILE* file, long offset, int origin);
size_t CtrDataWin_readAt(void* destination, size_t size, size_t count, FILE* file);
GD_SDBOOT size_t CtrDataWin_readAt(void* destination, size_t size, size_t count, FILE* file) {
    uint32_t* room = gd.roomScan;
    uint8_t* dest = destination;
    uint32_t at = (uint32_t) ftell(file); // (readFileRange's seek: the range's start)
    size_t got = LoadTrace_read(destination, size, count, file);
    if (got != count) {
        uint32_t table = room[2], n = room[3], end = at + (uint32_t) count, headers = 0;
        bool ok = size == 1 && table != 0 && at >= table + 4u * n;
        for (uint32_t i = 0; ok && i < n; i++) {
            uint32_t p;
            memcpy(&p, dest - (at - table) + 4u * i, 4);
            if (p < at || p >= end) continue;
            size_t length = end - p < 128u ? end - p : 128u; // (data_win.c's largest header, clipped as there)
            ok = LoadTrace_seek(file, (long) p, SEEK_SET) == 0 && LoadTrace_read(dest + (p - at), 1, length, file) == length;
            headers++;
        }
        ok = ok && headers != 0;
        logInfo(gdRoomLine, (unsigned long) count, (unsigned long) at, (unsigned long) headers,
                ok ? gdRoomOk : gdReportFailed + 7);
        if (ok) got = count;
    }
    if (got == 4 && count == 4) {
        room[0] = at;
        memcpy(&room[1], dest, 4);
    } else if (got == count && at == room[0] + 4u && count == 4u * (size_t) room[1]) {
        room[2] = at;
        room[3] = room[1];
    }
    return got;
}
// The rewind before that whole-chunk read: fseek's place, and the line.
int CtrDataWin_readWhole(FILE* file, long offset, int origin);
GD_SDBOOT int CtrDataWin_readWhole(FILE* file, long offset, int origin) {
    int result = LoadTrace_seek(file, offset, origin);
    logInfo(gdRoomWhole, result);
    return result;
}
#endif
