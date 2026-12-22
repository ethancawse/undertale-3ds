// Only the selected bundle's generated caches are invalidated. The data.win
// receipt (including consent for unknown data) survives a release upgrade.
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __3DS__
#include "ctr_release_contract.h"
#include "ctr_data_version.h"
#include "log.h"
#if !defined(CTRPORT_PACER_CSV_DIAG)
// A stamp must also be published when a timing run creates a new cache. Its
// regular mkdir wrapper intentionally suppresses cache directory creation.
int __real_mkdir(const char*, mode_t);
#define mkdir __real_mkdir
#endif
#endif

#define CACHE_PATH_SIZE 1024
#ifdef ENABLE_WAD16
// UNDERTALE's loading screen (z_loadscreen.c): from here a first time setup's line. Game thread; once a load.
void CtrLoadscreen_beginSetup(void);
#endif

static bool endsWith(const char* name, const char* suffix) {
    size_t n = strlen(name), s = strlen(suffix);
    return n >= s && strcasecmp(name + n - s, suffix) == 0;
}

static bool generated(const char* name) {
    return (strncasecmp(name, "page", 4) == 0 && endsWith(name, ".dtx")) ||
           strcasecmp(name, "complete") == 0 || strcasecmp(name, "rooms.dtm") == 0 ||
           strcasecmp(name, "repack.bin") == 0 || strcasecmp(name, "bytecode.bin") == 0 ||
           (strncasecmp(name, "flowcode-", 9) == 0 && endsWith(name, ".bin"));
}

static bool alternate(const char* name) {
    if (strcasecmp(name, "cache_exact") == 0) return true;
    const char* digits;
    if (strncasecmp(name, "cache_lt_", 9) == 0) digits = name + 9;
    else if (strncasecmp(name, "cache_exact_lt_", 15) == 0) digits = name + 15;
    else return false;
    return *digits != '\0' && digits[strspn(digits, "0123456789")] == '\0';
}

static bool join(char out[CACHE_PATH_SIZE], const char* dir, const char* name) {
    int n = snprintf(out, CACHE_PATH_SIZE, "%s/%s", dir, name);
    return n >= 0 && n < CACHE_PATH_SIZE;
}

// Never recursively remove an entire directory: unknown files (including a
// misplaced save) are not ours. Remove an alternate directory only if empty.
static bool clearCache(const char* dir, bool removeDir) {
    DIR* files = opendir(dir);
    if (files == NULL) return errno == ENOENT;
    bool ok = true, empty = true;
    char path[CACHE_PATH_SIZE];
    for (;;) {
        errno = 0;
        struct dirent* entry = readdir(files);
        if (entry == NULL) {
            if (errno != 0) ok = false;
            break;
        }
        const char* name = entry->d_name;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0) continue;
        if (!generated(name)) {
            empty = false;
            continue;
        }
        if (!join(path, dir, name) || unlink(path) != 0) {
            ok = false;
            break;
        }
    }
    if (closedir(files) != 0) ok = false;
    return ok && (!removeDir || !empty || rmdir(dir) == 0);
}

static bool clearAlternates(const char* bundle) {
    DIR* dirs = opendir(bundle);
    if (dirs == NULL) return false;
    bool ok = true;
    char path[CACHE_PATH_SIZE];
    for (;;) {
        errno = 0;
        struct dirent* entry = readdir(dirs);
        if (entry == NULL) {
            if (errno != 0) ok = false;
            break;
        }
        if (alternate(entry->d_name) &&
            (!join(path, bundle, entry->d_name) || !clearCache(path, true))) {
            ok = false;
            break;
        }
    }
    if (closedir(dirs) != 0) ok = false;
    return ok;
}

// The receipt path identifies the cache root even for private boot trials.
// The stamp is written LAST: interruption or a failed removal must never mark
// a partially invalidated cache as current. No cache consumer runs on failure.
// An empty or oversized version is refused before anything is touched: an
// empty stamp left by a power cut must never read as current.
bool CtrCacheUpgrade_prepare(const char* receipt, const char* version);
bool CtrCacheUpgrade_prepare(const char* receipt, const char* version) {
    const char suffix[] = "/cache/data-version.txt";
    char got[64];
    size_t want = strlen(version);
    if (want == 0 || want >= sizeof(got)) return false;
    size_t len = strlen(receipt), tail = sizeof(suffix) - 1;
    if (len <= tail || len >= CACHE_PATH_SIZE || strcmp(receipt + len - tail, suffix) != 0) return false;
    char bundle[CACHE_PATH_SIZE], cache[CACHE_PATH_SIZE], stamp[CACHE_PATH_SIZE];
    memcpy(bundle, receipt, len - tail);
    bundle[len - tail] = '\0';
    if (!join(cache, bundle, "cache") || !join(stamp, cache, "app-version.txt")) return false;

    FILE* f = fopen(stamp, "rb");
    if (f != NULL) {
        // fread, never fgetc: no release link has newlib's fgetc members, which
        // would land in ordinary text and move it. One byte more than the
        // version tells a longer stamp apart.
        size_t n = fread(got, 1, want + 1, f);
        bool current = n == want && !ferror(f) && memcmp(got, version, want) == 0;
        if (fclose(f) != 0) return false;
        if (current) return true;
    }
#ifdef __3DS__
    logInfo("Cache: release stamp missing or changed; refreshing %s for %s", cache, version);
#endif
#ifdef ENABLE_WAD16
    CtrLoadscreen_beginSetup(); // a fresh install or a new release: its generated files are made again
#endif
    if (!clearCache(cache, false) || !clearAlternates(bundle)) return false;
#ifdef _WIN32
    if (mkdir(cache) != 0 && errno != EEXIST) return false;
#else
    if (mkdir(cache, 0777) != 0 && errno != EEXIST) return false;
#endif
    f = fopen(stamp, "wb");
    if (f == NULL) return false;
    bool written = fwrite(version, 1, want, f) == want;
    if (fclose(f) != 0) written = false;
    if (!written) unlink(stamp);
    return written;
}

#ifdef __3DS__
#ifdef CTRPORT_G95BURST
#include "data_win.h"
#define G95_BOOT __attribute__((noinline, optimize("Os"), section(".text.late.g95burst")))

// Only this startup caller sees the authoritative result, after both the GOG
// and Mac links. Check the same path and metadata around verification/parse,
// without a second file hash or any change to how receipts are trusted.
static struct {
    char path[CACHE_PATH_SIZE];
    off_t size;
    time_t mtime;
    G95DataIdentity identity;
    const DataWin* loaded;
} g95Data __attribute__((section(".bss.late.g95burst")));

// Use only the authoritative Windows store rows, not other known UT data.
static const char g95Game[] __attribute__((section(".rodata.late.g95burst"))) = "undertale";
static const struct {
    off_t size;
    char digest[65];
    G95DataIdentity identity;
} g95Windows[] __attribute__((section(".rodata.late.g95burst"))) = {
#define DATA_VERSIONS_UT_STEAM_ONLY
#define DATA_VERSION(game, part, size, digest) {size, digest, G95_DATA_STEAM},
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_UT_STEAM_ONLY
#define DATA_VERSIONS_GOG_ONLY
#define DATA_VERSION(game, part, size, digest) {size, digest, G95_DATA_GOG},
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_GOG_ONLY
};
_Static_assert(sizeof(g95Windows) / sizeof(*g95Windows) == 2, "G95 needs the two Windows store rows");

static G95_BOOT void g95BeforeCheck(const char* path) {
    g95Data.loaded = nullptr;
    g95Data.identity = G95_DATA_ABSENT;
    size_t len = strlen(path);
    if (len >= sizeof(g95Data.path)) {
        g95Data.path[0] = '\0';
        return;
    }
    memcpy(g95Data.path, path, len + 1);
    struct stat st;
    if (stat(path, &st) != 0) {
        g95Data.identity = errno == ENOENT ? G95_DATA_MISSING : G95_DATA_UNREADABLE;
    } else if (st.st_size < 0) {
        g95Data.identity = G95_DATA_UNREADABLE;
    } else {
        g95Data.size = st.st_size;
        g95Data.mtime = st.st_mtime;
    }
}

static G95_BOOT void g95AfterCheck(const char* game, CtrDataVersionResult result, const char digest[65]) {
    // The check already validates the effective part, including the lab GOG
    // link's remap to root. Main's raw bundle basename is not that part.
    if (g95Data.identity != G95_DATA_ABSENT || !g95Data.path[0] || strcmp(game, g95Game)) return;
    if (result == CTR_DATA_UNREADABLE) g95Data.identity = G95_DATA_UNREADABLE;
    else if (result != CTR_DATA_KNOWN) g95Data.identity = G95_DATA_UNKNOWN;
    else {
        g95Data.identity = G95_DATA_OTHER_KNOWN;
        for (unsigned i = 0; i < sizeof(g95Windows) / sizeof(*g95Windows); ++i) {
            if (g95Data.size == g95Windows[i].size && strcmp(digest, g95Windows[i].digest) == 0) {
                g95Data.identity = g95Windows[i].identity;
                break;
            }
        }
    }
}

DataWin* Memreclaim_dataWinParse(const char* path, DataWinParserOptions options);
DataWin* G95Burst_parseVerified(const char* path, DataWinParserOptions options);
G95_BOOT DataWin* G95Burst_parseVerified(const char* path, DataWinParserOptions options) {
    // The frozen loadscreen still makes one parse call; retain Old's unbuffering here.
    DataWin* data = Memreclaim_dataWinParse(path, options);
    bool matches = strcmp(g95Data.path, path) == 0;
    g95Data.path[0] = '\0'; // One startup decision, for the immediately following parse only.
    if (!matches) return data;
    if (g95Data.identity >= G95_DATA_STEAM) {
        struct stat st;
        if (stat(path, &st) != 0 || st.st_size != g95Data.size || st.st_mtime != g95Data.mtime ||
            data->fileSize != (size_t) g95Data.size) g95Data.identity = G95_DATA_CHANGED;
    }
    g95Data.loaded = data;
    return data;
}

G95_BOOT G95DataIdentity G95Burst_dataIdentity(const DataWin* data) {
    return g95Data.loaded == data ? g95Data.identity : G95_DATA_ABSENT;
}

G95_BOOT void G95Burst_clearIdentity(const DataWin* data) {
    if (g95Data.loaded == data) g95Data.loaded = nullptr;
}
#undef G95_BOOT
#endif

void CtrMain_fatalScreen(const char*, ...) __attribute__((noreturn));
#ifdef ENABLE_WAD16
CtrDataVersionResult CtrDrop_checkVersion(const char*, const char*, const char*, const char*, void (*)(void), bool*, char[65]);
#endif
CtrDataVersionResult CtrCacheUpgrade_checkVersion(const char*, const char*, const char*, const char*, void (*)(void), bool*, char[65]);
CtrDataVersionResult CtrCacheUpgrade_checkVersion(const char* path, const char* game, const char* part,
                                                   const char* receipt, void (*progress)(void), bool* cached, char digest[65]) {
    // Keep the existing data.win check and its notices. Never touch its receipt.
#ifdef CTRPORT_G95BURST
    g95BeforeCheck(path);
#endif
#ifdef ENABLE_WAD16
    CtrDataVersionResult result = CtrDrop_checkVersion(path, game, part, receipt, progress, cached, digest);
#else
    CtrDataVersionResult result = CtrDataVersion_check(path, game, part, receipt, progress, cached, digest);
#endif
    if (!CtrCacheUpgrade_prepare(receipt, CTR_RELEASE_LABEL "\n"))
        CtrMain_fatalScreen("Could not refresh the cache.\nCheck that the SD card is writable.\n%s\n", receipt);
#ifdef CTRPORT_G95BURST
    g95AfterCheck(game, result, digest);
#endif
    return result;
}
#endif
