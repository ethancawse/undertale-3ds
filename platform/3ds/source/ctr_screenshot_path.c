#include "ctr_screenshot_path.h"

#include <dirent.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <sys/stat.h>

// The scan prefix lives in late constants (.rodata.snapname_late, late_reserve.ld, last): "shot_" stays merged with
// ctr_link_files.c's copy, and a new "snap_" literal in the string pool would move every later .rodata address by 8 B.
#if defined(__3DS__)
__attribute__((section(".rodata.snapname_late")))
#endif
static const char snapPrefix[] = "snap_";

bool CtrScreenshot_nextPath(const char* directory, char* path, size_t capacity) {
    DIR* dir = opendir(directory);
    if (dir == NULL) return false;
    unsigned long next = 1;
    bool ok = true;
    struct dirent* entry;
    while (true) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) { if (errno != 0) ok = false; break; }
        if (strncasecmp(entry->d_name, snapPrefix, 5) != 0) continue;
        const char* digits = entry->d_name + 5;
        if (*digits < '0' || *digits > '9') continue;
        char* end;
        unsigned long number = strtoul(digits, &end, 10);
        if (strcasecmp(end, ".bmp") != 0) continue;
        if (errno == ERANGE || number >= UINT32_MAX) { ok = false; break; }
        if (number >= next) next = number + 1;
    }
    if (closedir(dir) != 0) ok = false;
    if (!ok) return false;
    int length = snprintf(path, capacity, "%s/snap_%05lu.bmp", directory, next);
    if (length < 0 || (size_t) length >= capacity) return false;
    struct stat st;
    // A directory or any other existing entry also reserves its number.
    return stat(path, &st) != 0 && errno == ENOENT;
}

#ifdef CTRPORT_PLAYER_SHOTS
#include <string.h>

// The screenshot directory is fixed for a game session. Find the first number lazily, then remember it across
// renderer/chapter changes. A failed first scan is not cached. Only an actual directory change requires a new scan.
FILE* CtrScreenshot_openNext(const char* directory, char* path, size_t capacity) {
    static char cachedDirectory[256];
    static unsigned long next;
    static bool initialized;
    size_t length = strlen(directory);
    if (length >= sizeof(cachedDirectory)) return NULL;
    if (!initialized || strcmp(directory, cachedDirectory) != 0) {
        if (!CtrScreenshot_nextPath(directory, path, capacity)) return NULL;
        next = strtoul(path + length + 6, NULL, 10); // "/snap_" before the decimal number
        memcpy(cachedDirectory, directory, length + 1);
        initialized = true;
    }
    while (next != 0) {
        int n = snprintf(path, capacity, "%s/snap_%05lu.bmp", directory, next);
        if (n < 0 || (size_t) n >= capacity) return NULL;
        FILE* file = fopen(path, "wbx"); // reserve and open in one call; never truncate an existing picture
        // libctru's archive error table maps 0x082044BE to EEXIST, but the SD service also
        // returns the failure-level 0xC82044BE (file already exists), passed through as errno.
        if (file == NULL && errno != EEXIST && errno != EISDIR && (uint32_t) errno != UINT32_C(0xC82044BE)) return NULL;
        next = next == UINT32_MAX ? 0 : next + 1;
        if (file != NULL) return file;
    }
    return NULL;
}
#endif
