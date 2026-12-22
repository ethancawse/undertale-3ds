#include "ctr_file_system.h"

#include <3ds.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "ctr_log.h"
void CtrExit_waitCondition(CondVar* cond, LightLock* lock);
void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));
#include "ctr_safe_save.h"
#include "ctr_r216_ut.h" // UNDERTALE only (R216_PICK, R216_UT)
#include "ctr_watchdog.h"
#include "gettime.h"
#include "overlay_file_system.h"
#include "stb_ds.h"
#include "utils.h"
#include "z_memreclaim.h" // MEMRECLAIM_SMALL_STACKS (UNDERTALE Old)
#ifdef ENABLE_WAD16
#include "ctr_perfsignals.h"
#endif

#define WRITER_STACK_SIZE (MEMRECLAIM_SMALL_STACKS ? 16 * 1024 : 32 * 1024)

// Save files kept in memory: each at most this big, all of them together at
// most CACHE_TOTAL_MAX. DELTARUNE's whole save folder is about 300 KB.
#define CACHE_FILE_MAX (128 * 1024)
#define CACHE_TOTAL_MAX (1024 * 1024)

// The writer waits this long after a write is queued before it starts. Games
// save on a room change, the moment the new room's music starts, and a slow
// card can take seconds over a write, holding up every read meanwhile. The
// delay lets the stream open and its read-ahead fill first.
#define WRITE_DELAY_NS (500ull * 1000000ull)

#ifdef ENABLE_WAD16
#include "sandbox_file_system.h" // SandboxSaveEvent, also where ctr_file_system.h's WAD16 part isn't seen (host views)
enum SaveProofState { SAVE_UNPROVEN, SAVE_PENDING, SAVE_PERSISTED };
typedef struct {
    char* key;
    struct {
        const uint8_t* pending; // borrows a live job's buffer until its terminal outcome
        uint32_t epoch;
        enum SaveProofState state;
    } value;
} TouchedFile;
typedef struct {
    uint32_t generation, succeeded;
    uint8_t pending, roles;
    bool open, failed;
} SaveReceipt;
#endif

typedef struct {
    char* key;
    uint8_t* data; // text writes keep a terminating NUL past size
    int32_t size;
    uint64_t queuedAt;
#ifdef ENABLE_WAD16
    ptrdiff_t touch;
    uint32_t observer;
#endif
} WriteJob;

typedef struct {
    char* key;
    bool value;
} ExistsEntry;

// A save file's contents. data has a NUL past size, so it also serves text
// reads.
typedef struct {
    char* key; // lowercase name in the save folder
    uint8_t* data;
    int32_t size; R216_UT(bool fromWrite;)
} CachedFile;

typedef struct {
    FileSystem base;
    FileSystem* inner;
    char* saveDir; // ends with '/'
    char* bundleDir; char *saveRoot, *bundleRoot; // each ends with '/'; the roots resolved (canonical)

    // The queue in order. The writer leaves a job at the front while it
    // writes it, so reads still find the contents until they are on the card.
    LightLock lock;
    CondVar wake; // a job was queued, or stop was set
    CondVar idle; // the queue became empty
    WriteJob* queue;
    bool stop;
    int hurry; // threads waiting in CtrFileSystem_flush: no write delay
    bool writeFailed; // the card may not hold what the game wrote: always write
    Thread thread;
    // Save files the writer reads into memory when it has nothing to write,
    // and what it has read, for the game thread to take.
    char** preloadNames;
    ptrdiff_t preloadNext;
    const char* reading; // the one of preloadNames the writer has open, else null
    CachedFile* preloaded; R216_UT(ptrdiff_t judgedNames;) // names CtrFileSystem_checkSaves judges, listed first; 0 once read

    // Only touched by the game thread.
    ExistsEntry* exists;
    // What the save folder holds (lowercase names of its files and folders),
    // listed once at start and then kept up to date, so checking for a save
    // file or reading one doesn't first ask the SD card whether it's there.
    // false when the folder couldn't be listed: every call then asks the
    // overlay file system as before.
    bool indexed;
    ExistsEntry* saveNames;
    CachedFile* contents;
    int32_t contentBytes;
    R216_PICK(TouchedFile, ExistsEntry)* touched; // changed since start: preloads of these are stale
#ifdef ENABLE_WAD16
    uint32_t proofEpoch;
    SaveReceipt receipt;
#endif
} CtrFileSystem;

// Reads retain the overlay's streaming handle. Writable binary files are
// buffered until close and then use the same safe queue as whole-file saves.
typedef struct {
    void* inner;
    char* key;
    uint8_t* data;
    int32_t size, position, capacity;
    bool failed;
} CtrBinaryHandle;

static FileSystemVtable ctrFileSystemVtable;

#ifdef ENABLE_WAD16
static uint32_t lastReceipt; // game thread, across CFS lifetimes; zero is invalid and IDs never repeat
static struct {
    FileSystem* endpoint;
    CtrFileSystem* backing;
    unsigned role;
    bool enabled, forwarded;
} saveRoute;

_Static_assert(__atomic_always_lock_free(sizeof(uint32_t), 0), "SAVE receipt reads must not wait on the writer");

static void publishReceipt(SaveReceipt* receipt) {
    if (!receipt->open && !receipt->failed && !receipt->pending && receipt->roles == 7)
        __atomic_store_n(&receipt->succeeded, receipt->generation, __ATOMIC_RELEASE);
}

void CtrSavereceipt_abandon(uint32_t generation) {
    if (!generation || !saveRoute.backing) return;
    CtrFileSystem* cfs = saveRoute.backing;
    LightLock_Lock(&cfs->lock);
    SaveReceipt* receipt = &cfs->receipt;
    if (receipt->generation == generation) {
        receipt->generation = 0;
        receipt->open = false;
        saveRoute.role = 0;
        saveRoute.forwarded = false;
        __atomic_store_n(&receipt->succeeded, 0, __ATOMIC_RELEASE);
    }
    LightLock_Unlock(&cfs->lock);
}

void CtrSavereceipt_unbind(FileSystem* endpoint) {
    if (!endpoint || endpoint != saveRoute.endpoint) return;
    CtrSavereceipt_abandon(saveRoute.backing->receipt.generation);
    saveRoute.endpoint = nullptr;
    saveRoute.backing = nullptr;
}

void CtrSavereceipt_bind(FileSystem* endpoint, FileSystem* backing) {
    CtrSavereceipt_unbind(saveRoute.endpoint);
    saveRoute.endpoint = endpoint;
    saveRoute.backing = (CtrFileSystem*) backing;
    saveRoute.enabled = true; // refuse until the bound sandbox reports its current mode
}

void CtrSavereceipt_endpointEvent(FileSystem* endpoint, SandboxSaveEvent event) {
    if (endpoint != saveRoute.endpoint) return;
    if (event == SANDBOX_TEXT_FORWARD) {
        saveRoute.forwarded = saveRoute.role != 0;
    } else if (event == SANDBOX_DESTROYED) {
        CtrSavereceipt_unbind(endpoint);
    } else {
        CtrSavereceipt_abandon(saveRoute.backing->receipt.generation);
        saveRoute.enabled = event == SANDBOX_ENABLED;
    }
}

uint32_t CtrSavereceipt_begin(FileSystem* endpoint) {
    if (!endpoint || endpoint != saveRoute.endpoint || saveRoute.enabled) return 0;
    CtrFileSystem* cfs = saveRoute.backing;
    LightLock_Lock(&cfs->lock);
    SaveReceipt* receipt = &cfs->receipt;
    uint32_t id = lastReceipt == UINT32_MAX ? 0 : ++lastReceipt;
    receipt->generation = id;
    receipt->roles = receipt->pending = 0;
    receipt->failed = false;
    receipt->open = id != 0;
    saveRoute.role = 0;
    saveRoute.forwarded = false;
    __atomic_store_n(&receipt->succeeded, 0, __ATOMIC_RELEASE);
    LightLock_Unlock(&cfs->lock);
    return id;
}

void CtrSavereceipt_role(uint32_t generation, unsigned role) {
    if (!generation || !saveRoute.backing || generation != saveRoute.backing->receipt.generation) return;
    saveRoute.role = saveRoute.backing->receipt.open ? role : 0;
    saveRoute.forwarded = false;
}

void CtrSavereceipt_seal(uint32_t generation) {
    if (!generation || !saveRoute.backing) return;
    CtrFileSystem* cfs = saveRoute.backing;
    LightLock_Lock(&cfs->lock);
    SaveReceipt* receipt = &cfs->receipt;
    if (receipt->generation == generation && receipt->open) {
        saveRoute.role = 0;
        saveRoute.forwarded = false;
        receipt->open = false;
        publishReceipt(receipt);
    }
    LightLock_Unlock(&cfs->lock);
}

bool CtrSavereceipt_succeeded(uint32_t generation) {
    return generation && saveRoute.backing &&
           __atomic_load_n(&saveRoute.backing->receipt.succeeded, __ATOMIC_ACQUIRE) == generation;
}

static unsigned takeSaveRole(CtrFileSystem* cfs) {
    if (saveRoute.backing != cfs || !saveRoute.forwarded) return 0;
    unsigned role = saveRoute.role;
    saveRoute.role = 0;
    saveRoute.forwarded = false;
    return role;
}
#endif

// The same file is always found under the same key however the game spells
// the path: forward slashes and no leading "./".
static char* makeKey(const char* path) {
    while (path[0] == '.' && (path[1] == '/' || path[1] == '\\')) path += 2;
    char* key = safeStrdup(path);
    for (char* c = key; *c != '\0'; c++) {
        if (*c == '\\') *c = '/';
    }
    return key;
}

static char* lowerDup(const char* s) {
    char* out = safeStrdup(s);
    for (char* c = out; *c != '\0'; c++) *c = (char) tolower((unsigned char) *c);
    return out;
}

static char* joinDir(const char* dir, const char* name) {
    size_t dirLen = strlen(dir), nameLen = strlen(name);
    char* out = safeMalloc(dirLen + nameLen + 1);
    memcpy(out, dir, dirLen);
    memcpy(out + dirLen, name, nameLen + 1);
    return out;
}

static char* withSlash(const char* dir) {
    size_t len = strlen(dir);
    if (len > 0 && dir[len - 1] == '/') return safeStrdup(dir);
    return joinDir(dir, "/");
}

// The key relative to the save folder when it names a file in it by its full
// path, else the key itself. Only UNDERTALE's save receipt (proofPath) uses it.
static __attribute__((unused)) const char* saveRelative(const CtrFileSystem* cfs, const char* key) {
    size_t len = strlen(cfs->saveDir);
    if (strncmp(key, cfs->saveDir, len) == 0) return key + len;
    return key;
}

// A plain name, which the overlay looks for in the save folder and then in
// the bundle folder.
static bool isTopLevel(const char* rel) {
    return rel[0] != '\0' && strchr(rel, '/') == nullptr && strchr(rel, ':') == nullptr && strcmp(rel, ".") != 0 &&
           strcmp(rel, "..") != 0;
}

static bool hasName(ExistsEntry* set, const char* lkey) {
    return shgeti(set, lkey) >= 0;
}

// path as Windows resolves it for the PC game: forward slashes, no empty or "." parts, and each ".." takes away the
// part before it. At a root ("/", "sdmc:/") a ".." stays at the root; with nothing before it in a relative path it is
// kept. A trailing slash is kept.
static char* canonical(const char* path) {
    char* key = safeStrdup(path);
    size_t length = strlen(key), root = 0;
    for (char* c = key; *c != '\0'; c++) {
        if (*c == '\\') *c = '/';
    }
    const char* colon = strchr(key, ':');
    const char* slash = strchr(key, '/');
    if (key[0] == '/') root = 1;
    else if (colon != nullptr && (slash == nullptr || colon < slash)) root = (size_t) (colon + 1 - key) + (colon[1] == '/');
    bool trailing = length > root && key[length - 1] == '/';
    // Parts move down in place; each written part ends with '/', never past the end of the part just read.
    size_t out = root, floor = root;
    for (size_t at = root; at < length;) {
        size_t end = at;
        while (end < length && key[end] != '/') end++;
        size_t part = end - at;
        if (part == 2 && key[at] == '.' && key[at + 1] == '.') {
            if (out > floor) {
                for (out--; out > floor && key[out - 1] != '/';) out--;
            } else if (root == 0) {
                memcpy(key + out, "../", 3);
                floor = out += 3;
            }
        } else if (part > 1 || (part == 1 && key[at] != '.')) {
            memmove(key + out, key + at, part);
            out += part;
            key[out++] = '/';
        }
        at = end + 1;
    }
    if (out > root && !trailing) out--;
    key[out] = '\0';
    return key;
}

static char* saveWritePath(const CtrFileSystem* cfs, const char* key);

// A key's path is used as given, under the save folder when it is relative (saveWritePath). Only its identity below,
// for the index, cache and queue, comes from the resolved path. True when a relative key's read falls back to the
// bundle folder (the overlay's resolveForRead).
static bool joinsSaveDir(const CtrFileSystem* cfs, const char* key) {
    return key[0] != '/' && strncmp(key, cfs->saveDir, strlen(cfs->saveDir)) != 0 &&
           strncmp(key, cfs->bundleDir, strlen(cfs->bundleDir)) != 0;
}

// The save folder file a full path (freed here) names once resolved (canonical), as the index names it (lowercase,
// relative to the save folder; the card's names aren't case sensitive), or nullptr for none. *outUnplaced, if asked,
// says the resolved path is outside the save and bundle folders: it may still be a save file under another name (a
// "/3ds/..." path without its "sdmc:", say), so CFS can't place it.
static char* placeIn(const CtrFileSystem* cfs, char* full, bool* outUnplaced) {
    char* path = canonical(full);
    free(full);
    size_t save = strlen(cfs->saveRoot), bundle = strlen(cfs->bundleRoot);
    char* id = nullptr;
    if (strncasecmp(path, cfs->saveRoot, save) == 0 && path[save] != '\0') id = lowerDup(path + save);
    if (outUnplaced != nullptr) {
        // A root spelled without its slash is the folder itself.
        bool inSave = strncasecmp(path, cfs->saveRoot, save - 1) == 0 &&
                      (path[save - 1] == '/' || path[save - 1] == '\0');
        bool inBundle = strncasecmp(path, cfs->bundleRoot, bundle - 1) == 0 &&
                        (path[bundle - 1] == '/' || path[bundle - 1] == '\0');
        *outUnplaced = !inSave && !inBundle;
    }
    free(path);
    return id;
}

// Which save folder file key's writes land on. The root is chosen first, as saveWritePath chooses it, and only then
// is the full path resolved, so no spelling moves a key to another folder.
static char* saveIdentity(const CtrFileSystem* cfs, const char* key, bool* outUnplaced) {
    return placeIn(cfs, saveWritePath(cfs, key), outUnplaced);
}

// True when a relative key's bundle fallback is another save folder file than the key's own: with the save folder
// inside the bundle folder (UNDERTALE's SAVE_DIR in GAME_DIR), "saves/x" names save file "saves/x" and falls back to
// save file x. Which of the two a read finds depends on what is on the card, so such a read or fileExists first waits
// for the queue to empty.
static bool fallsIntoSaves(const CtrFileSystem* cfs, const char* key) {
    if (!joinsSaveDir(cfs, key)) return false;
    char* fallback = placeIn(cfs, joinDir(cfs->bundleDir, key), nullptr);
    if (fallback == nullptr) return false;
    char* own = saveIdentity(cfs, key, nullptr);
    bool into = own == nullptr || strcmp(own, fallback) != 0;
    free(own);
    free(fallback);
    return into;
}

static bool unplaced(const CtrFileSystem* cfs, const char* key) {
    bool lost;
    free(saveIdentity(cfs, key, &lost));
    return lost;
}

// True when what is on the card decides which file key names, or CFS can't tell (unplaced): reading it, or asking
// whether it is there, first waits for the queue to empty, so the card answers after every earlier write.
static bool askCard(const CtrFileSystem* cfs, const char* key) {
    return unplaced(cfs, key) || fallsIntoSaves(cfs, key);
}

// The key for a path the game gives. Every key is placed here, once: a full path into the save or bundle folder
// spelled with other case after its device ("sdmc:/3DS/..."), the same folder on the card, whose names aren't case
// sensitive, gets the folder's configured spelling, so the overlay, saveWritePath and the index all place it there.
// The device must match exactly (newlib finds devices case sensitively), and a relative folder (the host tests') is
// matched exactly, as the overlay matches it.
static char* gameKey(const CtrFileSystem* cfs, const char* path) {
    char* key = makeKey(path);
    const char* const roots[] = {cfs->saveDir, cfs->bundleDir}; // the save folder may be inside the bundle folder
    for (int r = 0; r < 2; r++) {
        const char* root = roots[r];
        const char* colon = strchr(root, ':');
        const char* slash = strchr(root, '/');
        size_t device = 0, length = strlen(root);
        if (colon != nullptr && (slash == nullptr || colon < slash)) device = (size_t) (colon + 1 - root);
        else if (root[0] != '/') continue;
        if (strncmp(key, root, device) == 0 && strncasecmp(key + device, root + device, length - device) == 0) {
            memcpy(key, root, length);
            break;
        }
    }
    return key;
}

// A write, delete or rename through key. Another spelling's cached answer about whether a file is there may be about
// this one, so all are dropped. After a change through a key CFS can't place, the index and cached contents can't be
// trusted either: from then on every lookup asks the card, as when the save folder can't be listed. Returns the file's
// name in the index, or nullptr while the index is off or the file isn't in the save folder.
static char* noteChange(CtrFileSystem* cfs, const char* key) {
    bool lost;
    char* lkey = saveIdentity(cfs, key, &lost);
    shfree(cfs->exists);
    sh_new_strdup(cfs->exists);
    if (lost && cfs->indexed) {
        for (ptrdiff_t i = 0; shlen(cfs->contents) > i; i++) free(cfs->contents[i].data);
        shfree(cfs->contents);
        sh_new_strdup(cfs->contents);
        cfs->contentBytes = 0;
        cfs->indexed = false;
    }
    if (cfs->indexed) return lkey;
    free(lkey);
    return nullptr;
}

// What a queued write is matched by: the save folder file it lands on, else its key as given.
static char* pendingName(const CtrFileSystem* cfs, const char* key) {
    char* id = saveIdentity(cfs, key, nullptr);
    char* name = joinDir(id != nullptr ? "s:" : "k:", id != nullptr ? id : key);
    free(id);
    return name;
}

// Reads a whole file into memory with a NUL after it. Fails when the file is
// missing or bigger than maxSize.
static bool readWhole(const char* fullPath, int32_t maxSize, uint8_t** outData, int32_t* outSize) {
    FILE* f = fopen(fullPath, "rb");
    if (f == nullptr) return false;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return false; }
    long size = ftell(f);
    if (0 > size || size > maxSize || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }
    uint8_t* data = safeMalloc((size_t) size + 1);
    size_t bytesRead = fread(data, 1, (size_t) size, f);
    bool ok = bytesRead == (size_t) size && !ferror(f);
    if (fclose(f) != 0) ok = false;
    if (!ok) { free(data); return false; }
    data[bytesRead] = '\0';
    *outData = data;
    *outSize = (int32_t) bytesRead;
    return true;
}

#ifdef ENABLE_WAD16
// The game thread alone changes keys. This lookup doesn't write the map pointer or the shared hash temporary;
// proof values and growth are serialized with the writer by the queue lock.
static ptrdiff_t touchedIndex(const CtrFileSystem* cfs, const char* lkey) {
    ptrdiff_t at;
    stbds_hmget_key_ts(cfs->touched, sizeof(*cfs->touched), (void*)lkey,
                     sizeof(cfs->touched->key), &at, STBDS_HM_STRING);
    return at;
}

static ptrdiff_t touchFile(CtrFileSystem* cfs, const char* lkey) {
    LightLock_Lock(&cfs->lock);
    ptrdiff_t at = shputi(cfs->touched, lkey, ((TouchedFile){0}).value);
    LightLock_Unlock(&cfs->lock);
    return at;
}

static bool proofPath(const CtrFileSystem* cfs, const char* key, const char* rel) {
    return isTopLevel(rel) && (key == rel || strncmp(key, cfs->saveDir, (size_t)(rel - key)) == 0);
}

static void advanceProofEpoch(CtrFileSystem* cfs) {
    if (cfs->proofEpoch < UINT32_MAX) ++cfs->proofEpoch;
}

// Non-canonical paths can change a live file without updating that file's cached name.
static void invalidateAlias(CtrFileSystem* cfs, const char* key, const char* rel) {
    if (proofPath(cfs, key, rel)) return;
    LightLock_Lock(&cfs->lock);
    advanceProofEpoch(cfs);
    LightLock_Unlock(&cfs->lock);
}
#endif

// ===[ Save file contents ]===

static void cacheDrop(CtrFileSystem* cfs, const char* lkey) {
    ptrdiff_t i = shgeti(cfs->contents, lkey);
    if (0 > i) return;
    cfs->contentBytes -= cfs->contents[i].size;
    free(cfs->contents[i].data);
    (void) shdel(cfs->contents, lkey);
}

// Takes ownership of data (size bytes and a NUL).
static void cachePut(CtrFileSystem* cfs, const char* lkey, uint8_t* data, int32_t size R216_UT(, bool fromWrite)) {
    cacheDrop(cfs, lkey);
    if (size > CACHE_FILE_MAX || cfs->contentBytes + size > CACHE_TOTAL_MAX) {
        free(data);
        return;
    }
    CachedFile entry = { (char*) lkey, data, size R216_UT(, fromWrite) };
    shputs(cfs->contents, entry);
    cfs->contentBytes += size;
}

static uint8_t* copyWithNul(const uint8_t* data, int32_t size) {
    uint8_t* copy = safeMalloc((size_t) size + 1);
    memcpy(copy, data, (size_t) size);
    copy[size] = '\0';
    return copy;
}

// Takes what the writer has read ahead. Contents of files the game has
// changed since are out of date and dropped.
static void adoptPreloaded(CtrFileSystem* cfs) {
    if (cfs->thread == nullptr) return;
    LightLock_Lock(&cfs->lock);
    CachedFile* list = cfs->preloaded;
    cfs->preloaded = nullptr;
    LightLock_Unlock(&cfs->lock);
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
#ifdef ENABLE_WAD16
        if (touchedIndex(cfs, list[i].key) >= 0 || shgeti(cfs->contents, list[i].key) >= 0) {
#else
        if (hasName(cfs->touched, list[i].key) || shgeti(cfs->contents, list[i].key) >= 0) {
#endif
            free(list[i].data);
        } else {
            cachePut(cfs, list[i].key, list[i].data, list[i].size R216_UT(, false));
        }
        free(list[i].key);
    }
    arrfree(list);
}

// Copies a save file's contents from memory, or reads it straight from the
// save folder (it is known to be there, at key's own path) and keeps it.
static bool readSaveFile(CtrFileSystem* cfs, const char* key, const char* lkey, uint8_t** outData, int32_t* outSize) {
    ptrdiff_t i = shgeti(cfs->contents, lkey);
    if (i >= 0) {
        *outData = copyWithNul(cfs->contents[i].data, cfs->contents[i].size);
        *outSize = cfs->contents[i].size;
        return true;
    }
    char* full = saveWritePath(cfs, key);
    bool ok = CtrFileSystem_readWhole(full, INT32_MAX, outData, outSize); // missing only if gone
    struct stat st;
    // On the game thread that is "not found". The index and a stat have the file, so it is never an empty save.
    if (!ok && threadGetCurrent() == nullptr && stat(full, &st) == 0 && S_ISREG(st.st_mode)) {
        ok = CtrFileSystem_readWhole(full, INT32_MAX, outData, outSize);
        if (!ok) CtrMain_fatalScreen(CTR_SAVE_READ_ERROR);
    }
    free(full);
    if (ok) cachePut(cfs, lkey, copyWithNul(*outData, *outSize), *outSize R216_UT(, false));
    return ok;
}

// Records that the game created or replaced a file. contents may be null.
static R216_PICK(ptrdiff_t, void) noteWritten(CtrFileSystem* cfs, const char* key, const uint8_t* contents, int32_t size) {
    char* lkey = noteChange(cfs, key); // the file's name in the index, whatever spelling key is
    if (!cfs->indexed) return R216_UT(-1);
    R216_UT(const char* rel = saveRelative(cfs, key); if (!contents) invalidateAlias(cfs, key, rel);)
    if (lkey != nullptr && isTopLevel(lkey)) {
        shput(cfs->saveNames, lkey, true);
#ifdef ENABLE_WAD16
        ptrdiff_t at = touchFile(cfs, lkey);
#else
        shput(cfs->touched, lkey, true);
#endif
        if (contents != nullptr) cachePut(cfs, lkey, copyWithNul(contents, size), size R216_UT(, true));
        else cacheDrop(cfs, lkey);
        R216_UT(free(lkey); return proofPath(cfs, key, rel) ? at : -1;) // else freed below
    } else if (lkey != nullptr) {
        // A file in a subfolder: writing it creates the subfolder.
        char* slash = strchr(lkey, '/');
        if (slash != nullptr) *slash = '\0';
        if (slash != nullptr && isTopLevel(lkey)) shput(cfs->saveNames, lkey, true);
    }
    free(lkey); R216_UT(return -1;)
}

// Discard cached bytes even if removal was refused. Only remove the name from the index when it is known gone.
static void noteRemoval(CtrFileSystem* cfs, const char* key, bool gone) {
    char* lkey = noteChange(cfs, key); // the file's name in the index, whatever spelling key is
    if (!cfs->indexed) return;
    R216_UT(invalidateAlias(cfs, key, saveRelative(cfs, key));)
    if (lkey == nullptr || !isTopLevel(lkey)) { free(lkey); return; }
    if (gone) (void) shdel(cfs->saveNames, lkey);
#ifdef ENABLE_WAD16
    (void) touchFile(cfs, lkey);
#else
    shput(cfs->touched, lkey, true);
#endif
    cacheDrop(cfs, lkey);
    free(lkey);
}

// Lists the save folder. Returns false when it can't be read.
static bool entryIsDirectory(const CtrFileSystem* cfs, const struct dirent* entry) {
#ifdef DT_DIR
    (void) cfs;
    return entry->d_type == DT_DIR;
#else
    char* path = joinDir(cfs->saveDir, entry->d_name);
    struct stat st;
    bool directory = stat(path, &st) == 0 && S_ISDIR(st.st_mode);
    free(path);
    return directory;
#endif
}

// 1: listed; 0: the card says there is no such folder; -1: it could not be opened.
static int indexSaveFolder(CtrFileSystem* cfs) {
    size_t len = strlen(cfs->saveDir);
    char* path = safeStrdup(cfs->saveDir);
    if (len > 1) path[len - 1] = '\0';
    DIR* dir = opendir(path);
    int err = errno;
    free(path);
    if (dir == nullptr) return err == ENOENT ? 0 : -1;
    struct dirent* ent;
    while ((ent = readdir(dir)) != nullptr) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;
        char* lkey = lowerDup(ent->d_name);
        shput(cfs->saveNames, lkey, true);
        // The game never reads these, and the start check, a delete or a rename may move them. The card takes .BAK for .bak.
        const char* suffix = strrchr(lkey, '.');
        bool side = suffix != nullptr && (strcmp(suffix, CTR_SAVE_KEPT) == 0 || strcmp(suffix, CTR_SAVE_BACKUP) == 0 ||
                                          strcmp(suffix, CTR_SAVE_OLD_BACKUP) == 0 || strcmp(suffix, CTR_SAVE_NEW_RUN) == 0 ||
                                          strncmp(suffix, CTR_SAVE_UNREAD, strlen(CTR_SAVE_UNREAD)) == 0);
        free(lkey);
        if (side || entryIsDirectory(cfs, ent)) continue;
        R216_UT(int file = CtrSafeSave_file(ent->d_name); if (file >= 0 && file != CTR_SAVE_TEMPORARY) { arrins(cfs->preloadNames, cfs->judgedNames, safeStrdup(ent->d_name)); cfs->judgedNames++; continue; })
        arrput(cfs->preloadNames, safeStrdup(ent->d_name));
    }
    closedir(dir);
    return 1;
}
R216_UT(static uint64_t saveguardStamp(void); static int saveguardSame(const char*, const char*);)
#ifdef ENABLE_WAD16
// These helpers touch mutable receipt and proof state under the queue lock. Only text ingress has a role.
static void enrolSave(SaveReceipt* receipt, unsigned role, WriteJob* job, enum SaveProofState state) {
    if (!role || !receipt->open) return;
    if ((role != 1 && role != 2 && role != 4) || (receipt->roles & role)) {
        receipt->failed = true;
        return;
    }
    receipt->roles |= role;
    if (state == SAVE_PENDING) {
        if (job->observer != receipt->generation) {
            job->observer = receipt->generation;
            ++receipt->pending;
        }
    } else if (state != SAVE_PERSISTED) {
        receipt->failed = true;
    }
}

static void observeUnchanged(CtrFileSystem* cfs, const char* key, const char* rel, const char* lkey,
                             bool fromWrite, unsigned role) {
    if (!role) return;
    LightLock_Lock(&cfs->lock);
    ptrdiff_t at = touchedIndex(cfs, lkey);
    enum SaveProofState state = SAVE_UNPROVEN;
    WriteJob* same = nullptr;
    if (proofPath(cfs, key, rel) && cfs->proofEpoch != UINT32_MAX) {
        if (!fromWrite && at < 0 && !cfs->proofEpoch) {
            state = SAVE_PERSISTED; // read or preload of an untouched live file, not the optimistic write cache
        } else if (fromWrite && at >= 0 && cfs->touched[at].value.epoch == cfs->proofEpoch) {
            state = cfs->touched[at].value.state;
            if (state == SAVE_PENDING) {
                const uint8_t* pending = cfs->touched[at].value.pending;
                for (ptrdiff_t i = arrlen(cfs->queue); i-- > 0;) {
                    if (cfs->queue[i].data == pending) { same = &cfs->queue[i]; break; }
                }
                // A pending proof must still own this exact buffer. Don't credit an unbound cache entry.
                if (!same) state = SAVE_UNPROVEN;
            }
        }
    }
    enrolSave(&cfs->receipt, role, same, state);
    LightLock_Unlock(&cfs->lock);
}

static void observeAccepted(CtrFileSystem* cfs, WriteJob* job, unsigned role) {
    if (job->touch >= 0) {
        cfs->touched[job->touch].value = (typeof(cfs->touched[job->touch].value)){
            job->data, cfs->proofEpoch, SAVE_PENDING,
        };
    } else {
        advanceProofEpoch(cfs);
    }
    enrolSave(&cfs->receipt, role, job, SAVE_PENDING);
}

static void observeReplacement(SaveReceipt* receipt, const WriteJob* old, WriteJob* newer) {
    if (!old->observer || old->observer != receipt->generation) return;
    if (old->size == newer->size && memcmp(old->data, newer->data, (size_t)old->size) == 0) {
        if (newer->observer == receipt->generation) --receipt->pending;
        else newer->observer = receipt->generation;
    } else {
        --receipt->pending;
        receipt->failed = true;
    }
}

// A write CFS can't place (unplaced) may be any save file under another name, so it may supersede any role write
// still queued behind the front one, as a replacement would: the receipt can't be credited.
static void observeUnplaced(SaveReceipt* receipt, const WriteJob* queue) {
    for (ptrdiff_t i = arrlen(queue) - 1; i >= 1; i--) {
        if (queue[i].observer && queue[i].observer == receipt->generation) receipt->failed = true;
    }
}

static void observeTerminal(CtrFileSystem* cfs, const WriteJob* dispatched, bool persisted) {
    LightLock_Lock(&cfs->lock);
    // The writer's dispatched copy predates any identical write that joined the in-flight live head.
    const WriteJob* job = cfs->thread ? &cfs->queue[0] : dispatched;
    if (job->touch >= 0 && cfs->touched[job->touch].value.pending == job->data) {
        cfs->touched[job->touch].value.pending = nullptr;
        cfs->touched[job->touch].value.state = persisted ? SAVE_PERSISTED : SAVE_UNPROVEN;
    }
    SaveReceipt* receipt = &cfs->receipt;
    if (job->observer && job->observer == receipt->generation) {
        --receipt->pending;
        receipt->failed |= !persisted;
        publishReceipt(receipt);
    }
    LightLock_Unlock(&cfs->lock);
}
#endif

// ===[ Write queue ]===
static bool racefixSave(const char* path, const uint8_t* data, size_t size); static void racefixLost(void); // end of file
static void freeJob(WriteJob* job) {
    free(job->key);
    free(job->data);
}
R216_UT(static void saveguardRun(CtrFileSystem*, const WriteJob*);) // file end
static void noteSaveFailure(CtrFileSystem* cfs, const char* key) {
    racefixLost();
    LightLock_Lock(&cfs->lock);
    cfs->writeFailed = true;
    LightLock_Unlock(&cfs->lock);
    logWarn("Files: could not save %s; previous data retained at the save path or .bak\n", key);
}

// Match the overlay's write-path rules, without its truncating writer.
static char* saveWritePath(const CtrFileSystem* cfs, const char* key) {
    if (key[0] == '/' || strncmp(key, cfs->saveDir, strlen(cfs->saveDir)) == 0
        || strncmp(key, cfs->bundleDir, strlen(cfs->bundleDir)) == 0) return safeStrdup(key);
    return joinDir(cfs->saveDir, key);
}

// Only a yes proves anything: a failed stat is never "not there".
static bool saveFolderThere(const CtrFileSystem* cfs) {
    char* path = safeStrdup(cfs->saveDir);
    size_t len = strlen(path);
    if (len > 1) path[len - 1] = '\0';
    struct stat st;
    bool there = stat(path, &st) == 0;
    free(path);
    return there;
}

// Ends what a cut SAVE left. Answers as indexSaveFolder does.
static int recoverSaveFolder(CtrFileSystem* cfs) {
    DIR* dir = opendir(cfs->saveDir);
    if (dir == nullptr) return errno == ENOENT ? 0 : -1;
    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        const char* suffix = strrchr(entry->d_name, '.');
        if (suffix == nullptr || suffix == entry->d_name || entryIsDirectory(cfs, entry) || (strcmp(suffix, CTR_SAVE_BACKUP) != 0 &&
            strcmp(suffix, CTR_SAVE_OLD_BACKUP) != 0 && strcmp(suffix, CTR_SAVE_NEW_RUN) != 0)) continue;
        char* original = joinDir(cfs->saveDir, entry->d_name);
        original[strlen(original) - strlen(suffix)] = '\0';
        // A .bak beside its file is how a SAVE ends. The other two are there only when one was cut.
        struct stat st;
        bool ended = strcmp(suffix, CTR_SAVE_BACKUP) == 0 && stat(original, &st) == 0;
        if (!ended && !CtrSafeSave_recover(original)) noteSaveFailure(cfs, original);
        free(original);
    }
    closedir(dir);
    return 1;
}

static void runJob(CtrFileSystem* cfs, const WriteJob* job) {
    uint64_t start = nowNanos();
    char* path = saveWritePath(cfs, job->key);
    bool ok = racefixSave(path, job->data, (size_t) job->size);
    free(path); R216_UT(observeTerminal(cfs, job, ok);)
    double ms = (double) (nowNanos() - start) / 1000000.0;
    if (ok) {
        logInfo("Files: saved %s (%d bytes) in %.0f ms (staged)\n", job->key, (int) job->size, ms);
    } else {
        noteSaveFailure(cfs, job->key);
    }
}

static void writerMain(void* arg) {
    CtrFileSystem* cfs = arg;
    uint64_t preloadStart = nowNanos();
    int preloadedFiles = 0;
    long preloadedBytes = 0;
    CtrWatchdog_nameThread("save writer");
    LightLock_Lock(&cfs->lock);
    while (true) {
        while (arrlen(cfs->queue) == 0 && cfs->preloadNext >= arrlen(cfs->preloadNames) && !cfs->stop) {
            CtrWatchdog_note("waiting for work");
            CondVar_Wait(&cfs->wake, &cfs->lock);
        }
        CtrWatchdog_note("taking a job");
        if (arrlen(cfs->queue) > 0) {
            uint64_t age = nowNanos() - cfs->queue[0].queuedAt;
            if (cfs->hurry == 0 && !cfs->stop && WRITE_DELAY_NS > age) {
                CondVar_WaitTimeout(&cfs->wake, &cfs->lock, (s64) (WRITE_DELAY_NS - age));
                continue;
            }
            WriteJob job = cfs->queue[0];
            LightLock_Unlock(&cfs->lock);
            CtrWatchdog_note("writing a save file");
            R216_PICK(saveguardRun, runJob)(cfs, &job);
            LightLock_Lock(&cfs->lock);
            freeJob(&cfs->queue[0]);
            arrdel(cfs->queue, 0);
            if (arrlen(cfs->queue) == 0) CondVar_Broadcast(&cfs->idle);
            continue;
        }
        if (cfs->stop) break;

        // Nothing to write: read the next save file ahead.
        const char* name = cfs->preloadNames[cfs->preloadNext++];
        bool last = cfs->preloadNext == arrlen(cfs->preloadNames);
        cfs->reading = name;
        LightLock_Unlock(&cfs->lock);
        CtrWatchdog_note("reading a save file ahead");
        char* full = joinDir(cfs->saveDir, name);
        uint8_t* data = nullptr;
        int32_t size = 0;
        bool ok = readWhole(full, CACHE_FILE_MAX, &data, &size);
        free(full);
        if (ok) {
            preloadedFiles++;
            preloadedBytes += size;
        }
        LightLock_Lock(&cfs->lock);
        if (ok) {
            CachedFile entry = { lowerDup(name), data, size R216_UT(, false) };
            arrput(cfs->preloaded, entry);
        } R216_UT(if (cfs->preloadNext == cfs->judgedNames) cfs->judgedNames = 0;)
        cfs->reading = nullptr;
        CondVar_Broadcast(&cfs->idle);
        if (last) {
            LightLock_Unlock(&cfs->lock);
            logInfo("Files: read %d save files (%ld KB) ahead in %.0f ms\n", preloadedFiles, (preloadedBytes + 1023) / 1024,
                    (double) (nowNanos() - preloadStart) / 1000000.0);
            LightLock_Lock(&cfs->lock);
        }
    }
    LightLock_Unlock(&cfs->lock);
}

static inline __attribute__((always_inline)) void waitForEmptyQueue(CtrFileSystem* cfs) {
    cfs->hurry++;
    CondVar_Signal(&cfs->wake);
    while (arrlen(cfs->queue) > 0) CtrExit_waitCondition(&cfs->idle, &cfs->lock);
    cfs->hurry--;
}

void CtrFileSystem_flush(FileSystem* fs) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    LightLock_Lock(&cfs->lock);
    if (arrlen(cfs->queue) > 0) waitForEmptyQueue(cfs);
    LightLock_Unlock(&cfs->lock);
}

static bool readsAhead(const CtrFileSystem* cfs, const char* key) {
    const char* name = key;
    for (const char* p = key; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') name = p + 1;
    }
    return cfs->reading != nullptr && strcasecmp(cfs->reading, name) == 0;
}

// Before the game thread deletes the save file key names, or renames it to newKey: the writer reads no more ahead, and if
// it has either open, that read ends first. Another file's read is in nobody's way, and the copies beside a save are never
// read ahead. A card that does not answer for as long as the start check waits (z_dropnotice.c) is not waited for: the
// card then says whether it lets go.
#define READ_AHEAD_WAIT_MS 3000
static void endReadAhead(CtrFileSystem* cfs, const char* key, const char* newKey) {
    uint64_t deadline = svcGetSystemTick() + (uint64_t) SYSCLOCK_ARM11 * READ_AHEAD_WAIT_MS / 1000;
    LightLock_Lock(&cfs->lock);
    cfs->preloadNext = arrlen(cfs->preloadNames); R216_UT(cfs->judgedNames = 0;)
    while ((readsAhead(cfs, key) || readsAhead(cfs, newKey)) && deadline > svcGetSystemTick())
        CondVar_WaitTimeout(&cfs->idle, &cfs->lock, 10000000ll);
    LightLock_Unlock(&cfs->lock);
}

// True when the save folder file key names is known to hold exactly these
// bytes already (on the card, or queued to be), so writing it changes nothing.
// Undertale writes config.ini whenever its settings menu closes, changed or
// not, and Deltarune rewrites a chapter's filech*_9 with the same bytes.
static bool alreadyHolds(CtrFileSystem* cfs, const char* key, const uint8_t* data, int32_t size R216_UT(, unsigned role)) {
    if (!cfs->indexed R216_UT(|| (CtrSafeSave_file(key) == 0 && __atomic_load_n(&CtrSafeSave_newRun, __ATOMIC_ACQUIRE)))) return false;
    LightLock_Lock(&cfs->lock);
    bool failed = cfs->writeFailed;
    LightLock_Unlock(&cfs->lock);
    if (failed) return false;
    char* lkey = saveIdentity(cfs, key, nullptr); // the file's name in the index, whatever spelling key is
    if (lkey == nullptr || !isTopLevel(lkey)) { free(lkey); return false; }
    adoptPreloaded(cfs);
    R216_UT(const char* rel = saveRelative(cfs, key);) // a proof needs the plain name or full path (proofPath)
    bool same = false;
    if (hasName(cfs->saveNames, lkey)) {
        ptrdiff_t i = shgeti(cfs->contents, lkey);
        same = i >= 0 && cfs->contents[i].size == size && memcmp(cfs->contents[i].data, data, (size_t) size) == 0; R216_UT(if (same) observeUnchanged(cfs, key, rel, lkey, cfs->contents[i].fromWrite, role);)
    }
    free(lkey);
    return same;
}

// Takes ownership of key and data.
static void queueWrite(CtrFileSystem* cfs, char* key, uint8_t* data, int32_t size R216_UT(, unsigned role)) {
    if (alreadyHolds(cfs, key, data, size R216_UT(, role))) {
        logInfo("Files: %s unchanged (%d bytes), not written\n", key, (int) size);
        free(key);
        free(data);
        return;
    }
    R216_UT(ptrdiff_t touch =) noteWritten(cfs, key, data, size);
    WriteJob job = { key, data, size, R216_PICK(saveguardStamp, nowNanos)() R216_UT(, touch, 0) }; R216_UT(LightLock_Lock(&cfs->lock); observeAccepted(cfs, &job, role);)
    if (cfs->thread == nullptr) {
        R216_UT(LightLock_Unlock(&cfs->lock);) runJob(cfs, &job);
        freeJob(&job);
        return;
    }
#ifndef ENABLE_WAD16
    LightLock_Lock(&cfs->lock);
#endif
    // An older write of the same file, under any spelling, that hasn't started is replaced. The front job may be being
    // written right now, so it stays.
    char* name = pendingName(cfs, key); R216_UT(if (unplaced(cfs, key)) observeUnplaced(&cfs->receipt, cfs->queue);)
    for (ptrdiff_t i = arrlen(cfs->queue) - 1; i >= 1; i--) {
        char* other = pendingName(cfs, cfs->queue[i].key);
        int differs = R216_PICK(saveguardSame, strcmp)(other, name);
        free(other);
        if (differs == 0) { R216_UT(observeReplacement(&cfs->receipt, &cfs->queue[i], &job);)
            freeJob(&cfs->queue[i]);
            arrdel(cfs->queue, i);
        }
    }
    free(name);
    arrput(cfs->queue, job);
    CondVar_Signal(&cfs->wake);
    LightLock_Unlock(&cfs->lock);
}

// The newest queued write of the file key names, under any spelling (pendingName), or nullptr. Under the queue lock.
static const WriteJob* newestQueued(const CtrFileSystem* cfs, const char* key) {
    char* name = nullptr;
    const WriteJob* found = nullptr;
    for (ptrdiff_t i = arrlen(cfs->queue) - 1; i >= 0 && found == nullptr; i--) {
        if (strcmp(cfs->queue[i].key, key) != 0) {
            if (name == nullptr) name = pendingName(cfs, key);
            char* other = pendingName(cfs, cfs->queue[i].key);
            bool same = strcmp(other, name) == 0;
            free(other);
            if (!same) continue;
        }
        found = &cfs->queue[i];
    }
    free(name);
    return found;
}

// Copies the newest queued contents of the file key names. Returns false when
// the file has no queued write.
static bool readQueued(CtrFileSystem* cfs, const char* key, uint8_t** outData, int32_t* outSize) {
    if (askCard(cfs, key)) CtrFileSystem_flush(&cfs->base);
    LightLock_Lock(&cfs->lock);
    const WriteJob* job = newestQueued(cfs, key);
    if (job != nullptr) {
        *outData = safeMalloc((size_t) job->size + 1);
        memcpy(*outData, job->data, (size_t) job->size);
        (*outData)[job->size] = '\0';
        *outSize = job->size;
    }
    LightLock_Unlock(&cfs->lock);
    return job != nullptr;
}

// True when a write of the file key names is queued, under any spelling.
static bool queued(CtrFileSystem* cfs, const char* key) {
    LightLock_Lock(&cfs->lock);
    bool found = newestQueued(cfs, key) != nullptr;
    LightLock_Unlock(&cfs->lock);
    return found;
}

// True when an earlier fileExists or write showed the file isn't there, so a
// read can fail without touching the card.
static bool knownMissing(CtrFileSystem* cfs, const char* key) {
    ptrdiff_t i = shgeti(cfs->exists, key);
    return i >= 0 && !cfs->exists[i].value;
}

static void forgetAll(CtrFileSystem* cfs) {
    shfree(cfs->exists);
    sh_new_strdup(cfs->exists);
}

// How a path is looked up once the save folder is indexed.
typedef enum {
    LOOKUP_OVERLAY, // not a plain name: ask the overlay file system
    LOOKUP_SAVE, // in the save folder
    LOOKUP_BUNDLE, // not in the save folder, so only the bundle folder can have it
    LOOKUP_MISSING, // a full path into the save folder that isn't there
} Lookup;

// The index answers for a file in the save folder itself, however key spells it. A key is still read at its own path,
// and a relative one falls back to the bundle folder as the overlay's would.
static Lookup lookup(CtrFileSystem* cfs, const char* key, char** outLkey) {
    *outLkey = nullptr;
    if (!cfs->indexed) return LOOKUP_OVERLAY;
    char* lkey = saveIdentity(cfs, key, nullptr);
    if (lkey == nullptr || !isTopLevel(lkey)) { free(lkey); return LOOKUP_OVERLAY; }
    *outLkey = lkey;
    if (hasName(cfs->saveNames, lkey)) return LOOKUP_SAVE;
    return joinsSaveDir(cfs, key) ? LOOKUP_BUNDLE : LOOKUP_MISSING;
}

// Reads a file through the save folder index. Returns false when the overlay
// has to answer.
static bool readIndexed(CtrFileSystem* cfs, const char* key, bool* outOk, uint8_t** outData, int32_t* outSize) {
    char* lkey = nullptr;
    Lookup where = lookup(cfs, key, &lkey);
    if (where == LOOKUP_OVERLAY) return false;
    adoptPreloaded(cfs);
    bool ok = false;
    if (where == LOOKUP_SAVE) {
        ok = readSaveFile(cfs, key, lkey, outData, outSize);
    } else if (where == LOOKUP_BUNDLE && !knownMissing(cfs, key)) {
        char* full = joinDir(cfs->bundleDir, key);
        ok = CtrFileSystem_readWhole(full, INT32_MAX, outData, outSize); // missing only if gone
        free(full);
        shput(cfs->exists, key, ok);
    }
    free(lkey);
    *outOk = ok;
    return true;
}

// ===[ Vtable ]===

static char* ctrResolvePath(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    return cfs->inner->vtable->resolvePath(cfs->inner, relativePath);
}

static bool ctrFileExists(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    char* key = gameKey(cfs, relativePath);
    if (askCard(cfs, key)) CtrFileSystem_flush(&cfs->base);
    char* lkey = nullptr;
    Lookup where = lookup(cfs, key, &lkey);
    free(lkey);
    bool exists;
    if (where == LOOKUP_SAVE || where == LOOKUP_MISSING) {
        exists = where == LOOKUP_SAVE;
    } else if (queued(cfs, key)) {
        exists = true; // written under another spelling, not on the card yet
    } else {
        ptrdiff_t i = shgeti(cfs->exists, key);
        if (i >= 0) {
            exists = cfs->exists[i].value;
        } else {
            if (where == LOOKUP_BUNDLE) {
                // What the overlay would find after missing in the save folder.
                char* full = joinDir(cfs->bundleDir, key);
                struct stat st;
                exists = stat(full, &st) == 0;
                free(full);
            } else {
                exists = cfs->inner->vtable->fileExists(cfs->inner, key);
            }
            shput(cfs->exists, key, exists);
        }
    }
    free(key);
    return exists;
}

static char* ctrReadFileText(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    char* key = gameKey(cfs, relativePath);
    uint8_t* data = nullptr;
    int32_t size = 0;
    char* text = nullptr;
    bool ok = false;
    bool pending = readQueued(cfs, key, &data, &size);
    // The game reads file0 only to load it: this is the run that wrote it, whatever the naming screen began before.
    R216_UT(if (!pending && CtrSafeSave_file(key) == 0) __atomic_store_n(&CtrSafeSave_newRun, false, __ATOMIC_RELEASE);)
    if (pending) {
        text = (char*) data;
    } else if (readIndexed(cfs, key, &ok, &data, &size)) {
        text = ok ? (char*) data : nullptr;
    } else if (!knownMissing(cfs, key)) {
        text = cfs->inner->vtable->readFileText(cfs->inner, key);
        shput(cfs->exists, key, text != nullptr);
    }
    free(key);
    return text;
}

static bool ctrReadFileBinary(FileSystem* fs, const char* relativePath, uint8_t** outData, int32_t* outSize) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    char* key = gameKey(cfs, relativePath);
    bool ok = readQueued(cfs, key, outData, outSize);
    if (!ok && !readIndexed(cfs, key, &ok, outData, outSize) && !knownMissing(cfs, key)) {
        ok = cfs->inner->vtable->readFileBinary(cfs->inner, key, outData, outSize);
        shput(cfs->exists, key, ok);
    }
    free(key);
    return ok;
}

// queueWrite, then for a key CFS can't place (unplaced), waits until it is on the card: reads under another spelling
// go to the card, and must not find it behind a queued write.
static void queueSave(CtrFileSystem* cfs, char* key, uint8_t* data, int32_t size R216_UT(, unsigned role)) {
    bool settle = unplaced(cfs, key);
    queueWrite(cfs, key, data, size R216_UT(, role));
    if (settle) CtrFileSystem_flush(&cfs->base);
}

static bool ctrWriteFileText(FileSystem* fs, const char* relativePath, const char* contents) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    size_t len = strlen(contents);
    uint8_t* data = safeMalloc(len + 1);
    memcpy(data, contents, len + 1);
    queueSave(cfs, gameKey(cfs, relativePath), data, (int32_t) len R216_UT(, takeSaveRole(cfs)));
    return true;
}

static bool ctrWriteFileBinary(FileSystem* fs, const char* relativePath, const uint8_t* data, int32_t size) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    uint8_t* copy = safeMalloc((size_t) size + 1);
    memcpy(copy, data, (size_t) size);
    queueSave(cfs, gameKey(cfs, relativePath), copy, size R216_UT(, 0));
    return true;
}

static bool ctrDeleteFile(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    char* key = gameKey(cfs, relativePath);
    char* full = saveWritePath(cfs, key);
    endReadAhead(cfs, key, key);
    bool ok = false, gone = false;
    if (!CtrSafeSave_forgetBackup(full)) {
        noteSaveFailure(cfs, relativePath);
    } else {
        ok = cfs->inner->vtable->deleteFile(cfs->inner, key); // the file full names, however the game spelled it
        int err = errno; // overlayDeleteFile preserves remove's answer, for the log
        gone = ok || CtrFileSystem_nothingAt(full);
        if (!gone) {
            // True Reset reopens the file after deleting it. Warn if it can still read the old keys.
            logWarn("Files: could not delete %s (error %d)\n", relativePath, err);
            noteSaveFailure(cfs, relativePath);
        }
    }
    noteRemoval(cfs, key, gone); // a refused delete must not publish an earlier failed write's optimistic bytes
    free(full);
    free(key);
    return ok;
}

static bool ctrRenameFile(FileSystem* fs, const char* oldRelativePath, const char* newRelativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    // The card renames the very files the keys name, the same ones the index notes, however the game spelled them.
    // A backup that can't be forgotten leaves both names as they were.
    char* oldKey = gameKey(cfs, oldRelativePath);
    char* newKey = gameKey(cfs, newRelativePath);
    char* full = saveWritePath(cfs, oldKey);
    endReadAhead(cfs, oldKey, newKey);
    bool ok = CtrSafeSave_forgetBackup(full);
    free(full);
    if (!ok) noteSaveFailure(cfs, oldRelativePath);
    // noteRemoval and noteWritten drop every cached answer about whether
    // a file is there, whichever spelling it was asked under.
    ok = ok && cfs->inner->vtable->renameFile(cfs->inner, oldKey, newKey);
    if (ok) {
        noteRemoval(cfs, oldKey, true);
        noteWritten(cfs, newKey, nullptr, 0);
    }
    free(oldKey);
    free(newKey);
    return ok;
}

static char* binaryWriteKey(CtrFileSystem* cfs, const char* key) {
    char* target = saveWritePath(cfs, key);
    struct stat st;
    if (stat(target, &st) != 0 && errno == ENOENT) {
        char* bundle = cfs->inner->vtable->resolvePath(cfs->inner, key);
        if (bundle != nullptr && stat(bundle, &st) == 0) { free(target); return bundle; }
        free(bundle);
    }
    return target;
}

static void* ctrBinaryOpen(FileSystem* fs, const char* relativePath, int32_t mode) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    CtrBinaryHandle* h = safeCalloc(1, sizeof(*h));
    h->key = gameKey(cfs, relativePath);
    if (mode == GML_FILE_BIN_READ) {
        h->inner = cfs->inner->vtable->binaryOpen(cfs->inner, h->key, mode);
        if (h->inner == nullptr) { free(h->key); free(h); return nullptr; }
        return h;
    }
    if (mode == GML_FILE_BIN_READWRITE) {
        if (!ctrReadFileBinary(fs, h->key, &h->data, &h->size) && ctrFileExists(fs, h->key)) {
            noteSaveFailure(cfs, h->key);
            free(h->key);
            free(h);
            return nullptr;
        }
        // Preserve the overlay's read-write rule: an existing bundle file
        // is modified there when no save-folder file overrides it.
        char* target = binaryWriteKey(cfs, h->key);
        free(h->key);
        h->key = target;
    }
    h->data = safeRealloc(h->data, (size_t) h->size + 1);
    h->data[h->size] = '\0';
    h->capacity = h->size;
    return h;
}

static void ctrBinaryClose(FileSystem* fs, void* handle) {
    if (handle == nullptr) return;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    if (h->inner != nullptr) { cfs->inner->vtable->binaryClose(cfs->inner, h->inner); free(h->key); }
    else if (!h->failed) queueSave(cfs, h->key, h->data, h->size R216_UT(, 0));
    else { free(h->key); free(h->data); }
    free(h);
}

static int32_t ctrBinaryRead(FileSystem* fs, void* handle, void* dst, int32_t n) {
    if (handle == nullptr || n <= 0) return 0;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    if (h->inner != nullptr) return cfs->inner->vtable->binaryRead(cfs->inner, h->inner, dst, n);
    if (h->position >= h->size) return 0;
    if (n > h->size - h->position) n = h->size - h->position;
    memcpy(dst, h->data + h->position, (size_t) n);
    h->position += n;
    return n;
}

static int32_t ctrBinaryWrite(FileSystem* fs, void* handle, const void* src, int32_t n) {
    if (handle == nullptr || n <= 0) return 0;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    if (h->inner != nullptr) {
        int32_t written = cfs->inner->vtable->binaryWrite(cfs->inner, h->inner, src, n);
        if (written != n) noteSaveFailure(cfs, h->key);
        return written;
    }
    if (h->failed || n > INT32_MAX - h->position) {
        if (!h->failed) noteSaveFailure(cfs, h->key);
        h->failed = true;
        return 0;
    }
    int32_t end = h->position + n;
    if (end > h->capacity) {
        int32_t capacity = h->capacity <= (INT32_MAX - 256) / 2 ? h->capacity * 2 + 256 : INT32_MAX;
        if (capacity < end) capacity = end;
        h->data = safeRealloc(h->data, (size_t) capacity + 1);
        h->capacity = capacity;
    }
    if (h->position > h->size) memset(h->data + h->size, 0, (size_t) (h->position - h->size));
    memcpy(h->data + h->position, src, (size_t) n);
    h->position = end;
    if (end > h->size) h->size = end;
    h->data[h->size] = '\0';
    return n;
}

static int32_t ctrBinaryTell(FileSystem* fs, void* handle) {
    if (handle == nullptr) return 0;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    return h->inner != nullptr ? cfs->inner->vtable->binaryTell(cfs->inner, h->inner) : h->position;
}

static bool ctrBinarySeek(FileSystem* fs, void* handle, int32_t pos) {
    if (handle == nullptr || pos < 0) return false;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    if (h->inner != nullptr) return cfs->inner->vtable->binarySeek(cfs->inner, h->inner, pos);
    h->position = pos;
    return true;
}

static int32_t ctrBinarySize(FileSystem* fs, void* handle) {
    if (handle == nullptr) return 0;
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrBinaryHandle* h = handle;
    return h->inner != nullptr ? cfs->inner->vtable->binarySize(cfs->inner, h->inner) : h->size;
}

static void ctrBinaryRewrite(FileSystem* fs, void* handle) {
    if (handle == nullptr) return;
    CtrBinaryHandle* h = handle;
    if (h->inner != nullptr) {
        CtrFileSystem* cfs = (CtrFileSystem*) fs;
        char* target = binaryWriteKey(cfs, h->key);
        cfs->inner->vtable->binaryClose(cfs->inner, h->inner);
        h->inner = nullptr;
        free(h->key);
        h->key = target;
        h->data = safeCalloc(1, 1);
    }
    h->size = h->position = 0;
    h->data[0] = '\0';
}

static bool ctrDirectoryExists(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs); char* key = gameKey(cfs, relativePath);
    bool exists = cfs->inner->vtable->directoryExists(cfs->inner, key); free(key); return exists;
}

static bool ctrCreateDirectory(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    forgetAll(cfs);
    char* key = gameKey(cfs, relativePath); bool ok = cfs->inner->vtable->createDirectory(cfs->inner, key);
    if (ok) {
        // the key, so the folder the index notes is the one made
        noteWritten(cfs, key, nullptr, 0);
    }
    free(key);
    return ok;
}

static bool ctrDeleteDirectory(FileSystem* fs, const char* relativePath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    forgetAll(cfs);
    char* key = gameKey(cfs, relativePath); bool ok = cfs->inner->vtable->deleteDirectory(cfs->inner, key);
    if (ok) {
        // the key, so the folder the index forgets is the one removed
        noteRemoval(cfs, key, true);
    }
    free(key);
    return ok;
}

static FileSystemDirEntry* ctrListDirectory(FileSystem* fs, const char* relativeDirPath) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    CtrFileSystem_flush(fs);
    return cfs->inner->vtable->listDirectory(cfs->inner, relativeDirPath);
}

// ===[ Lifecycle ]===

FileSystem* CtrFileSystem_create(const char* bundlePath, const char* savePath) {
    CtrFileSystem* cfs = safeCalloc(1, sizeof(CtrFileSystem));
    ctrFileSystemVtable = (FileSystemVtable) {
        .resolvePath = ctrResolvePath,
        .fileExists = ctrFileExists,
        .readFileText = ctrReadFileText,
        .writeFileText = ctrWriteFileText,
        .deleteFile = ctrDeleteFile,
        .readFileBinary = ctrReadFileBinary,
        .writeFileBinary = ctrWriteFileBinary,
        .renameFile = ctrRenameFile,
        .binaryOpen = ctrBinaryOpen,
        .binaryClose = ctrBinaryClose,
        .binaryRead = ctrBinaryRead,
        .binaryWrite = ctrBinaryWrite,
        .binaryTell = ctrBinaryTell,
        .binarySeek = ctrBinarySeek,
        .binarySize = ctrBinarySize,
        .binaryRewrite = ctrBinaryRewrite,
        .directoryExists = ctrDirectoryExists,
        .createDirectory = ctrCreateDirectory,
        .deleteDirectory = ctrDeleteDirectory,
        .listDirectory = ctrListDirectory,
    };
    cfs->base.vtable = &ctrFileSystemVtable;
    cfs->inner = (FileSystem*) OverlayFileSystem_create(bundlePath, savePath);
    cfs->saveDir = withSlash(savePath); cfs->saveRoot = canonical(cfs->saveDir);
    cfs->bundleDir = withSlash(bundlePath); cfs->bundleRoot = canonical(cfs->bundleDir);
    sh_new_strdup(cfs->exists);
    sh_new_strdup(cfs->saveNames);
    sh_new_strdup(cfs->contents);
    sh_new_strdup(cfs->touched);
    LightLock_Init(&cfs->lock);
    CondVar_Init(&cfs->wake);
    CondVar_Init(&cfs->idle);
    // A refused open can answer "not found". The folder is there if either open or a stat finds it, and then both are tried
    // again. Without the repair the only save may be a .bak, so UNDERTALE stops. Without the list the card is asked.
    uint64_t start;
    int repaired, listed;
    bool there = false;
    for (int tries = 1; ; tries++) {
        repaired = recoverSaveFolder(cfs);
        start = nowNanos();
        listed = indexSaveFolder(cfs);
        there = there || repaired > 0 || listed > 0 || saveFolderThere(cfs);
        if (!there || (repaired > 0 && listed > 0) || tries == 3) break;
        while (arrlen(cfs->preloadNames) > 0) free(arrpop(cfs->preloadNames));
        R216_UT(cfs->judgedNames = 0;)
        shfree(cfs->saveNames);
        sh_new_strdup(cfs->saveNames);
    }
    R216_UT(if (there && repaired <= 0) CtrMain_fatalScreen(CTR_SAVE_READ_ERROR);)
    cfs->indexed = listed > 0 || (!there && listed == 0 && repaired == 0); // no save folder yet means no saves
    if (cfs->indexed) {
        logInfo("Files: save folder has %d entries (listed in %.0f ms)\n", (int) shlen(cfs->saveNames),
                (double) (nowNanos() - start) / 1000000.0);
    } else {
        logWarn("Files: could not list %s\n", cfs->saveDir);
    }

    // Below the game thread on its core: the writer mostly waits on the SD
    // card, and the game should win whenever both want the CPU.
    s32 priority = 0x30;
    svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
    priority += 1;
    if (priority > 0x3F) priority = 0x3F;
    cfs->thread = threadCreate(writerMain, cfs, WRITER_STACK_SIZE, priority, -2, false);
    if (cfs->thread == nullptr) logWarn("Files: no writer thread, saving on the game thread\n");
    return &cfs->base;
}

void CtrFileSystem_destroy(FileSystem* fs) {
    if (fs == nullptr) return;
    CtrFileSystem* cfs = (CtrFileSystem*) fs; R216_UT(if (saveRoute.backing == cfs) CtrSavereceipt_unbind(saveRoute.endpoint);)
    if (cfs->thread != nullptr) {
        LightLock_Lock(&cfs->lock);
        cfs->stop = true;
        CondVar_Signal(&cfs->wake);
        LightLock_Unlock(&cfs->lock);
        // The writer empties the queue before it sees stop.
        threadJoin(cfs->thread, U64_MAX);
        threadFree(cfs->thread);
    }
    arrfree(cfs->queue);
    for (ptrdiff_t i = 0; arrlen(cfs->preloadNames) > i; i++) free(cfs->preloadNames[i]);
    arrfree(cfs->preloadNames);
    for (ptrdiff_t i = 0; arrlen(cfs->preloaded) > i; i++) {
        free(cfs->preloaded[i].key);
        free(cfs->preloaded[i].data);
    }
    arrfree(cfs->preloaded);
    for (ptrdiff_t i = 0; shlen(cfs->contents) > i; i++) free(cfs->contents[i].data);
    shfree(cfs->contents);
    shfree(cfs->exists);
    shfree(cfs->saveNames);
    shfree(cfs->touched);
    free(cfs->saveDir);
    free(cfs->bundleDir); free(cfs->saveRoot); free(cfs->bundleRoot);
    OverlayFileSystem_destroy((OverlayFileSystem*) cfs->inner);
    free(cfs);
}

// ===[ racefix: a save that failed is tried again, and "Saving failed" ends once every lost file is saved ]===
//
// The writer used to try a save once and drop it: a write that met the card's open-file limit (a crowded scene: music
// streams, sounds and the caches' kept-open files) was lost, and "Saving failed" stayed until the exit even after the
// same file saved fine later. Now runJob's write is tried up to RACEFIX_TRIES times, RACEFIX_GAP_NS apart (about 1.75 s
// in all, on the writer thread; CtrFileSystem_flush waits that long only while a save keeps failing), and the save
// path of each write given up on is kept (a hash, RACEFIX_LOST_MAX of them). A later write of that path that succeeds
// forgets it, and once none is left, CtrSave_failed is cleared. Any other failure noteSaveFailure reports (a delete or
// rename that couldn't drop a .bak, a binary handle's write, the startup recovery), or a lost write with the list
// full, keeps the warning to the exit, as before. Late code and statics (late_reserve.ld), so nothing earlier moves.
#ifdef __3DS__
#define RACEFIX_CODE __attribute__((noinline, optimize("Os"), section(".text.racefix_late")))
#define RACEFIX_BSS __attribute__((section(".bss.racefix_late")))
#define RACEFIX_RO __attribute__((section(".rodata.racefix_late")))
#else // tools/analysis/test_safe_saves.py
#define RACEFIX_CODE __attribute__((noinline))
#define RACEFIX_BSS
#define RACEFIX_RO
#endif
#define RACEFIX_TRIES 8
#define RACEFIX_GAP_NS (250ll * 1000000ll)
#define RACEFIX_LOST_MAX 8

static LightLock racefixLock RACEFIX_BSS; // zero is unlocked
static uint32_t racefixLostPaths[RACEFIX_LOST_MAX] RACEFIX_BSS; // hashes (never 0) of the save paths lost; 0: free
static bool racefixKeep RACEFIX_BSS; // a failure no later save makes good: the warning stays to the exit
static bool racefixOwn RACEFIX_BSS; // racefixSave just gave up on racefixThread, whose noteSaveFailure comes next
static Thread racefixThread RACEFIX_BSS; // nullptr on the main thread
static const char racefixSavedText[] RACEFIX_RO = "Files: saved %s at try %d%s\n";
static const char racefixClearedText[] RACEFIX_RO = "; Saving failed cleared";
R216_UT(static bool saveguardWrite(const char*, const uint8_t*, size_t);) // file end
// runJob's CtrSafeSave_write (which is safe to repeat: it recovers, compares, then writes a temporary and promotes it).
static RACEFIX_CODE bool racefixSave(const char* path, const uint8_t* data, size_t size) {
    bool ok = false;
    int tries = 0;
    while (!ok && RACEFIX_TRIES > tries) {
        if (0 < tries++) svcSleepThread(RACEFIX_GAP_NS);
        ok = R216_PICK(saveguardWrite, CtrSafeSave_write)(path, data, size);
    }
    uint32_t h = 2166136261u; char* resolved = canonical(path); // FNV-1a of the path resolved, case folded; never 0
    for (const char* c = resolved; *c != '\0'; c++) h = (h ^ (uint32_t) tolower((unsigned char) *c)) * 16777619u;
    free(resolved);
    h |= 1u;
    bool cleared = false;
    LightLock_Lock(&racefixLock);
    int slot = -1;
    bool lost = false;
    for (int i = 0; RACEFIX_LOST_MAX > i; i++) {
        if (racefixLostPaths[i] == h) racefixLostPaths[i] = 0;
        if (racefixLostPaths[i] == 0) slot = i;
        else lost = true;
    }
    if (!ok) {
        if (0 <= slot) racefixLostPaths[slot] = h;
        else racefixKeep = true;
        racefixOwn = true;
        racefixThread = threadGetCurrent();
    } else if (!lost && !racefixKeep && __atomic_load_n(&CtrSave_failed, __ATOMIC_ACQUIRE)) {
        __atomic_store_n(&CtrSave_failed, false, __ATOMIC_RELEASE);
        cleared = true;
    }
    LightLock_Unlock(&racefixLock);
    if (ok && (1 < tries || cleared))
        logInfo(racefixSavedText, path, tries, cleared ? racefixClearedText : racefixClearedText + sizeof(racefixClearedText) - 1);
    return ok;
}

// noteSaveFailure's CtrSafeSave_failed: every failure it reports that racefixSave didn't just give up on keeps the
// warning to the exit.
static RACEFIX_CODE void racefixLost(void) {
    LightLock_Lock(&racefixLock);
    if (racefixOwn && racefixThread == threadGetCurrent()) racefixOwn = false;
    else racefixKeep = true;
    CtrSafeSave_failed();
    LightLock_Unlock(&racefixLock);
}

// ===[ sleepflush: the sleep/HOME hook's flush has a deadline ]===
//
// CtrFileSystem_flush waits for the queue with no time limit, which the exit can afford. z_sleepflush.c's APT hook
// can't: libctru sends the sleep reply and hands the screens to the HOME Menu only after the hook returns, and a card
// whose writes fail (8 tries, 250 ms apart, per file) or hang would hold that up for seconds or for good. So this wait
// stops at deadline (svcGetSystemTick ticks, one for the whole transition: every job and retry in it) and returns the
// number of jobs still queued. 0: every job reached the card or was given up on (CtrSave_failed says which). More:
// the deadline came first; those jobs keep their place, and the writer goes on with them after the hook, before the
// console sleeps and after it wakes (by then they are past their write delay). The queue's idle signal ends the wait
// as soon as a healthy card is done; the 10 ms slices only bound the wait's overrun past the deadline. The code is
// late, after sleepflush r1's (late_reserve.ld: .text_sleepflush_r2), so nothing of this file's earlier code moves.
#ifdef __3DS__
#define SLEEPFLUSH_FS_CODE __attribute__((noinline, section(".text_sleepflush_r2")))
#else // tools/analysis/test_sleep_flush.py
#define SLEEPFLUSH_FS_CODE __attribute__((noinline))
#endif
#define SLEEPFLUSH_SLICE_NS (10ll * 1000000ll)

SLEEPFLUSH_FS_CODE int CtrFileSystem_flushBy(FileSystem* fs, uint64_t deadline) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    LightLock_Lock(&cfs->lock);
    if (arrlen(cfs->queue) > 0) {
        cfs->hurry++;
        CondVar_Signal(&cfs->wake);
        while (arrlen(cfs->queue) > 0 && deadline > svcGetSystemTick()) CondVar_WaitTimeout(&cfs->idle, &cfs->lock, SLEEPFLUSH_SLICE_NS);
        cfs->hurry--;
    }
    int left = (int) arrlen(cfs->queue);
    LightLock_Unlock(&cfs->lock);
    return left;
}

// overlayread: readWhole for z_overlayread.c's CtrFileSystem_readWhole, which readSaveFile and
// readIndexed call instead of readWhole (an external call: a call to a function of this file would change the order
// GCC emits this file's functions in, and with it every later address). This keeps readWhole's callers as many as
// before, so it stays out of line, with INT32_MAX as readSaveFile and readIndexed passed it (its maxSize range). Late
// (late_reserve.ld).
#ifdef __3DS__
#define OVERLAYREAD_FS_CODE __attribute__((noinline, section(".text_overlayread_fs")))
#else
#define OVERLAYREAD_FS_CODE __attribute__((noinline))
#endif
OVERLAYREAD_FS_CODE bool CtrFileSystem_readStrict(const char* fullPath, uint8_t** outData, int32_t* outSize) {
    return readWhole(fullPath, INT32_MAX, outData, outSize);
}

#ifdef ENABLE_WAD16 // UNDERTALE only (ctr_r216_ut.h)
// ===[ saveguard: no save after a fatal claim, as on PC ]===
//
// On PC a save is written at the save action, so every save made before a crash is already on the disk and nothing
// saves after it. Here the writer thread writes a save 0.5 s after it is queued (WRITE_DELAY_NS), so a fault could
// come between, and a save could still be queued, or written, after the fault. ctr_lab.c's fatal claim (the thread
// that takes the leave first: a fault, CtrLab_fail, a hang, or an exit that has to end the run itself) now closes the
// queue. CtrLab_fatalAt (ctr_lab.c's end) answers 0 before the claim and the claim's clock after it: the clock read on
// the claimer's way in, a few instructions before its claim (or a later read by a thread on its way in, still before
// the claim), never a read after it, and no look by an observer before it (a card
// write stalled before the fault made that look seconds old). So a save queued before the claim has its 2 s from the
// claim, and no write starts later than 2 s after the claim, however late the claimer or anyone else asks.
//  - A save queued before the claim still goes to the card, until SAVEGUARD_UNITS (2 s) past that clock: room for its
//    0.5 s write delay and a few files. Past the deadline the writer starts no write and no retry, and drops the jobs
//    left (saveguardRun, saveguardWrite). A write already under way at the deadline, or when the process ends, can't
//    leave half a save: CtrSafeSave_write writes a temporary and swaps it in by renames, and the next start restores
//    the .bak (as for a power cut).
//  - A save queued after the claim never reaches the card: its job is stamped SAVEGUARD_LATE, replaces no job queued
//    before (saveguardSame), and is dropped at its turn (saveguardRun). After the claim only the writer thread's
//    dispatch of a job stamped before it may write (saveguardWrite): with no writer thread, the game thread's own
//    write is refused. The cache (noteWritten) still holds it, for reads in this run only.
//  - The crash's exit (ctr_lab.c leave) waits, up to the same deadline, until every save queued before the claim has
//    been written or dropped, then ends the run as before (CtrSaveguard_exit). The test is a count of outstanding
//    saves, no clock: saveguardIssued counts each save at its stamp, and saveguardEnded each that is
//    done with: written or dropped by the writer (saveguardRun) or made after the claim (at its stamp). Both count
//    modulo 2^32; every save is done with when they are equal. A save replaced in the queue by a newer save of the same
//    file is never counted done (saveguardSame only compares), nor is a save written on the game
//    thread at its stamp with no writer thread (threadCreate failed): after either, the exit waits out the deadline.
// Outside the guard: a delete or rename of a save (the game's file_delete or file_rename, at once on the game thread).
// Every old function keeps its size: queueWrite's clock and name compare, writerMain's runJob and racefixSave's
// CtrSafeSave_write only call these instead. Every static here is read and written only atomically.
// Late code and statics, after every other late input (late_reserve.ld: .text_saveguard, .bss.saveguard_late). No
// string, so no late rodata.
#ifdef __3DS__
#define SAVEGUARD_CODE __attribute__((noinline, noipa, section(".text_saveguard")))
#define SAVEGUARD_BSS __attribute__((section(".bss.saveguard_late")))
uint32_t CtrLab_fatalAt(void);
#else // tools/analysis/test_saveguard.py sets the hook; the other host tests of this file leave it unset (no claim)
#define SAVEGUARD_CODE __attribute__((noinline))
#define SAVEGUARD_BSS
uint32_t (*CtrSaveguard_hostFatalAt)(void);
static uint32_t CtrLab_fatalAt(void) {
    return CtrSaveguard_hostFatalAt != nullptr ? CtrSaveguard_hostFatalAt() : 0;
}
#endif
#define SAVEGUARD_UNITS 2045u // 2 s in CtrLab_fatalAt's units: 2 * SYSCLOCK_ARM11 (268,111,856 Hz) >> 18
#define SAVEGUARD_LATE UINT64_MAX // the queue clock of a save made after the claim
#define SAVEGUARD_SLICE_NS (10ll * 1000000ll)

static bool saveguardOver SAVEGUARD_BSS; // the deadline has passed (it stays so)
static bool saveguardLateSeen SAVEGUARD_BSS; // a save was made after the claim
static Thread saveguardWriter SAVEGUARD_BSS; // the writer thread while it dispatches a save stamped before the claim
static uint32_t saveguardIssued SAVEGUARD_BSS; // saves stamped (modulo 2^32)
static uint32_t saveguardEnded SAVEGUARD_BSS; // of those, the ones done with (modulo 2^32)

// Whether the claim's deadline has passed (at: CtrLab_fatalAt's answer, 0 before the claim).
static SAVEGUARD_CODE bool saveguardExpired(uint32_t at) {
    if (at == 0) return false;
    if (!__atomic_load_n(&saveguardOver, __ATOMIC_ACQUIRE) &&
        SAVEGUARD_UNITS <= (uint32_t) (svcGetSystemTick() >> 18) - at)
        __atomic_store_n(&saveguardOver, true, __ATOMIC_RELEASE);
    return __atomic_load_n(&saveguardOver, __ATOMIC_ACQUIRE);
}

// A save is done with.
static SAVEGUARD_CODE void saveguardEnd(void) {
    __atomic_add_fetch(&saveguardEnded, 1u, __ATOMIC_SEQ_CST);
}

// queueWrite's clock for its new job (nowNanos before). The save is counted first, then the claim is asked: with the
// fence here and the one in CtrSaveguard_settle, a save stamped as the claim comes is either late or counted in the
// claimer's settle (no store-buffer reordering between the two threads).
static SAVEGUARD_CODE uint64_t saveguardStamp(void) {
    __atomic_add_fetch(&saveguardIssued, 1u, __ATOMIC_SEQ_CST);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (CtrLab_fatalAt() != 0) {
        __atomic_store_n(&saveguardLateSeen, true, __ATOMIC_RELEASE);
        saveguardEnd();
        return SAVEGUARD_LATE;
    }
    return nowNanos();
}

// queueWrite's compare of a queued job's name with the new one's (strcmp before), under the queue's lock, once for
// each queued job behind the front: once a save has been made after the claim (saveguardStamp, which queueWrite calls
// first), no job is replaced, so a save queued before the claim keeps its place and its contents. Not declared pure
// (R216b3 finding 3: its answer follows saveguardLateSeen, which another thread sets). Without pure, queueWrite's code
// is 36 bytes shorter; nine nops on its last line keep its size, so nothing after it moves (only queueWrite's own bytes
// differ). A replaced save is not counted done (R216b2 finding 2): the exit then waits out the deadline.
static SAVEGUARD_CODE int saveguardSame(const char* queued, const char* key) {
    if (__atomic_load_n(&saveguardLateSeen, __ATOMIC_ACQUIRE)) return 1;
    return strcmp(queued, key);
}

// writerMain's dispatch of the front job (runJob before).
static SAVEGUARD_CODE void saveguardRun(CtrFileSystem* cfs, const WriteJob* job) {
    if (job->queuedAt == SAVEGUARD_LATE) { observeTerminal(cfs, job, false); return; } // done with at its stamp
    if (!saveguardExpired(CtrLab_fatalAt())) {
        __atomic_store_n(&saveguardWriter, threadGetCurrent(), __ATOMIC_RELEASE);
        runJob(cfs, job);
        __atomic_store_n(&saveguardWriter, nullptr, __ATOMIC_RELEASE);
    } else observeTerminal(cfs, job, false);
    saveguardEnd();
}

// racefixSave's write and each retry (CtrSafeSave_write before). After the claim, only the writer's dispatch of a
// save stamped before it may write, and only until the deadline.
static SAVEGUARD_CODE bool saveguardWrite(const char* path, const uint8_t* data, size_t size) {
    uint32_t at = CtrLab_fatalAt();
    if (at != 0) {
        Thread writer = __atomic_load_n(&saveguardWriter, __ATOMIC_ACQUIRE);
        if (writer == nullptr || writer != threadGetCurrent() || saveguardExpired(at)) return false;
    }
    return CtrSafeSave_write(path, data, size);
}

// Waits, up to the deadline, until every save stamped before the claim is done with. Returns at once before a claim.
// Ended is read before issued: a save stamped between the two reads (a late one, counted done at once) can only make
// them differ, so the wait can only last longer, never end early.
SAVEGUARD_CODE void CtrSaveguard_settle(void) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    uint32_t at = CtrLab_fatalAt();
    while (at != 0 && !saveguardExpired(at)) {
        uint32_t ended = __atomic_load_n(&saveguardEnded, __ATOMIC_SEQ_CST);
        if (__atomic_load_n(&saveguardIssued, __ATOMIC_SEQ_CST) == ended) break;
        svcSleepThread(SAVEGUARD_SLICE_NS);
    }
}

#ifdef __3DS__
void CtrExitFiles_labExit(void) __attribute__((noreturn));
void CtrLab_claimMark(void);
void LabProto_append(char* buffer, size_t size, const char* text);

// ctr_lab.c leave's end (CtrExitFiles_labExit before): the saves queued before the claim settle, then the exit.
SAVEGUARD_CODE __attribute__((noreturn)) void CtrSaveguard_exit(void) {
    CtrSaveguard_settle();
    CtrExitFiles_labExit();
}

// ctr_lab.c's every LabProto_append (renamed at its top): after the claim, the claim's clock is fixed if nothing has
// fixed it yet (CtrLab_claimMark, ctr_lab.c's end), then the append as before.
SAVEGUARD_CODE void CtrSaveguard_labAppend(char* buffer, size_t size, const char* text) {
    CtrLab_claimMark();
    LabProto_append(buffer, size, text);
}
#endif
#endif

#ifdef ENABLE_WAD16
// savebackup: the writer has been reading the save files ahead since the start, these first, so judging their bytes
// opens nothing: only a repair does. z_dropnotice.c calls this once the loads beside that reading are done.
bool CtrFileSystem_savesRead(FileSystem* fs) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    LightLock_Lock(&cfs->lock);
    bool read = cfs->thread == nullptr || cfs->judgedNames == 0;
    LightLock_Unlock(&cfs->lock);
    return read;
}

void CtrFileSystem_checkSaves(FileSystem* fs) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    uint64_t start = nowNanos();
    adoptPreloaded(cfs);
    int judged = 0, opened = 0;
    for (int i = 0; CTR_SAVE_FILES > i; i++) {
        const char* name = CtrSafeSave_names[i];
        if (i == CTR_SAVE_TEMPORARY || !hasName(cfs->saveNames, name)) continue;
        judged++;
        char* path = joinDir(cfs->saveDir, name);
        ptrdiff_t at = shgeti(cfs->contents, name);
        if (at < 0) opened++; // too big to keep, or its read failed, or no writer thread
        CtrSaveRepair found = CtrSafeSave_judge(path, at >= 0 ? (const char*) cfs->contents[at].data : nullptr,
                                                at >= 0 ? (size_t) cfs->contents[at].size : 0);
        if (found == CTR_SAVE_RESTORED) { // the backup now has the file's name
            char* backup = joinDir(name, CTR_SAVE_BACKUP);
            (void) shdel(cfs->saveNames, backup);
            cacheDrop(cfs, backup);
            cacheDrop(cfs, name);
            free(backup);
        }
        free(path);
        if (found == CTR_SAVE_FAILED) CtrMain_fatalScreen(CTR_SAVE_READ_ERROR);
    }
    logInfo("Files: checked %d save files for damage in %.1f ms, %d opened again\n", judged,
            (double) (nowNanos() - start) / 1000000.0, opened);
}

// homesave: report names, never file contents. Card I/O runs outside this lock.
// Do not start another lock wait after the handoff deadline. If contended, the
// callback's count is still logged; a progressing writer may already be done.
void CtrHomesave_logPending(FileSystem* fs, const char* format);
#if !defined(__clang__)
__attribute__((noclone, optimize("Os")))
#endif
__attribute__((noinline, section(".homesave_code")))
void CtrHomesave_logPending(FileSystem* fs, const char* format) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    if (LightLock_TryLock(&cfs->lock) != 0) return;
    for (ptrdiff_t i = 0; i < arrlen(cfs->queue); i++) logInfo(format, cfs->queue[i].key);
    LightLock_Unlock(&cfs->lock);
}

static __attribute__((noipa, section(".text_perfsignals"))) void flushForOperation(FileSystem* fs, CtrSaveBarrier operation) {
    CtrFileSystem* cfs = (CtrFileSystem*) fs;
    LightLock_Lock(&cfs->lock);
    if (arrlen(cfs->queue) == 0) {
        LightLock_Unlock(&cfs->lock);
        return;
    }
    uint64_t start = svcGetSystemTick();
    waitForEmptyQueue(cfs);
    LightLock_Unlock(&cfs->lock);
    CtrPerf_noteSaveQueueWait(operation, svcGetSystemTick() - start);
}

#define SAVE_BARRIER_CODE __attribute__((section(".text_perfsignals")))
// The compiler launcher redirects the existing calls by owner after preserving the original section order.
void CtrPerf_flushSaveOpen(FileSystem* fs);
void CtrPerf_flushSaveRename(FileSystem* fs);
void CtrPerf_flushSaveDir(FileSystem* fs);
SAVE_BARRIER_CODE void CtrPerf_flushSaveOpen(FileSystem* fs) { flushForOperation(fs, CtrSaveOpen); }
SAVE_BARRIER_CODE void CtrPerf_flushSaveRename(FileSystem* fs) { flushForOperation(fs, CtrSaveRename); }
SAVE_BARRIER_CODE void CtrPerf_flushSaveDir(FileSystem* fs) { flushForOperation(fs, CtrSaveDirectory); }
#endif
