#include "ctr_safe_save.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define saveMkdir(path) _mkdir(path)
#define saveSync(file) _commit(_fileno(file))
#define saveUnlink(path) _unlink(path)
#else
#include <unistd.h>
#define saveMkdir(path) mkdir(path, 0777)
#define saveSync(file) fsync(fileno(file))
#define saveUnlink(path) unlink(path)
#endif
#ifdef ENABLE_WAD16
#include <strings.h>
#include "log.h"
#include "real_type.h"
#endif

bool CtrSave_failed;

void CtrSafeSave_failed(void) {
    __atomic_store_n(&CtrSave_failed, true, __ATOMIC_RELEASE);
}

static char* sidePath(const char* path, const char* suffix) {
    size_t length = strlen(path), extra = strlen(suffix);
    if (length > SIZE_MAX - extra - 1) return NULL;
    char* out = malloc(length + extra + 1);
    if (out != NULL) {
        memcpy(out, path, length);
        memcpy(out + length, suffix, extra + 1);
    }
    return out;
}

static void makeParents(const char* path) {
    char* parent = sidePath(path, "");
    if (parent == NULL) return;
    for (char* p = parent + 1; *p != '\0'; p++) {
        if (*p != '/'
#ifdef _WIN32
            && *p != '\\'
#endif
        ) continue;
        *p = '\0';
        saveMkdir(parent); // Existing folders and drive roots need no work.
        *p = '/';
    }
    free(parent);
}

// A whole save in memory. A file over SAVE_READ_MAX is not judged: it is read as having no text.
#define SAVE_READ_MAX (1024 * 1024)
typedef struct {
    int state; // 1: read; 0: absent; -1: could not read it
    char* text; // with a NUL past size
    size_t size;
} Save;

static Save readOnce(const char* path) {
    Save save = {-1, NULL, 0};
    FILE* f = fopen(path, "rb");
    if (f == NULL) {
        struct stat st;
        if (errno == ENOENT && stat(path, &st) != 0) save.state = 0; // a stat that finds it contradicts the open
        return save;
    }
    long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (size > SAVE_READ_MAX) {
        save = (Save) {1, NULL, (size_t) size};
    } else if (size >= 0 && fseek(f, 0, SEEK_SET) == 0 && (save.text = malloc((size_t) size + 1)) != NULL) {
        save.size = fread(save.text, 1, (size_t) size, f);
        save.text[save.size] = '\0';
        if (save.size == (size_t) size && !ferror(f)) save.state = 1;
    }
    if (fclose(f) != 0) save.state = -1;
    if (save.state < 0) {
        free(save.text);
        save.text = NULL;
    }
    return save;
}

static Save readSave(const char* path) {
    Save save = readOnce(path);
    for (int again = 2; save.state < 0 && again > 0; again--) {
        save = readOnce(path);
        if (save.state == 0) save.state = -1; // only a first open says that a file is absent (docs/hardware/filesystem.md)
    }
    return save;
}

enum { OLDER_ABSENT = 2, OLDER_UNREAD = -1, NEWER_UNREAD = -2 }; // what covers answers besides yes and no

// ===[ Reading a save's shape (UNDERTALE) ]===
//
// A card can give back an empty file, a cut one, or one with sectors that were never written (0x00 or 0xFF).
// - clearlyDamaged: start-up then restores the backup and tells the player, so it must never be true of a file the game
//   can load. It misses some damage.
// - whole: every value the game writes is there. It only chooses which of two older copies to keep.
//
// A numbered slot (file0, file8, file9) holds 549 values, one to a line: the name, then numbers. The game reads the room
// from line 548, so a file that ends before it can't be loaded, whichever version wrote it. An INI's size says nothing:
// a True Reset starts a short one. It is clearly damaged when its last value has no closing quote (engine/src/ini.c).
// Not seen: a cut inside the last number (a slot's play time) or between two of an INI's lines.
#ifdef ENABLE_WAD16
enum { SLOT_VALUES = 549, SLOT_ROOM = 548 };
#define BLANKS " \t\r\v\f"

const char* const CtrSafeSave_names[CTR_SAVE_FILES] = {"file0", "file8", "file9", "undertale.ini", "config.ini"};

int CtrSafeSave_file(const char* path) {
    const char* name = path;
    for (const char* p = path; *p != '\0'; p++) {
        if (*p == '/' || *p == '\\') name = p + 1;
    }
    for (int i = 0; CTR_SAVE_FILES > i; i++) {
        if (strcasecmp(name, CtrSafeSave_names[i]) == 0) return i;
    }
    return -1;
}

static bool clearlyDamaged(int file, const Save* save) {
    if (save->text == NULL) return false;
    if (save->size == 0 || memchr(save->text, 0x00, save->size) != NULL ||
        memchr(save->text, 0xFF, save->size) != NULL) return true;
    const char* last = save->text;
    int lines = 1;
    for (const char* end; (end = strchr(last, '\n')) != NULL; last = end + 1) lines++;
    last += strspn(last, BLANKS);
    if (file < CTR_SAVE_SLOTS) return lines - (*last == '\0') < SLOT_ROOM;
    const char* value = *last != '\0' && strchr(";#[", *last) == NULL ? strchr(last, '=') : NULL;
    if (value == NULL) return false;
    value += 1 + strspn(value + 1, BLANKS);
    size_t length = strlen(value);
    while (length != 0 && strchr(BLANKS, value[length - 1]) != NULL) length--;
    return length != 0 && value[0] == '"' && (length == 1 || value[length - 1] != '"');
}

static bool whole(int file, const Save* save) {
    if (save->state <= 0 || save->text == NULL || clearlyDamaged(file, save)) return false;
    int values = 0;
    for (const char* p = save->text; file < CTR_SAVE_SLOTS && values < SLOT_VALUES; values++) {
        size_t line = strcspn(p, "\n");
        if (strspn(p, BLANKS) >= line) return false;
        if (values != 0) { // a number as file_text_read_real reads it (RValue_numericStrtod), and nothing after it
            char* end;
            GMLReal_strtod(p, &end);
            if (end == p || end + strspn(end, BLANKS) < p + line) return false;
        }
        p += line + (p[line] == '\n');
    }
    return true;
}

// Steps to an INI's next key, as engine/src/ini.c reads its lines. section and key point into the text.
typedef struct {
    const char *at, *section, *key;
    size_t sectionLength, keyLength;
} IniKey;

static bool nextKey(IniKey* k) {
    while (*k->at != '\0') {
        const char* line = k->at + strspn(k->at, " \t");
        size_t length = strcspn(line, "\n");
        k->at = line + length + (line[length] == '\n');
        const char* end = memchr(line, line[0] == '[' ? ']' : '=', length);
        if (end == NULL || line[0] == ';' || line[0] == '#' || (line[0] != '[' && k->section == NULL)) continue;
        if (line[0] == '[') {
            k->section = line + 1;
            k->sectionLength = (size_t) (end - k->section);
            continue;
        }
        k->key = line;
        k->keyLength = (size_t) (end - line);
        while (k->keyLength != 0 && strchr(" \t\r", line[k->keyLength - 1]) != NULL) k->keyLength--;
        return true;
    }
    return false;
}

static bool hasEveryKey(const char* text, const char* older) {
    for (IniKey need = {.at = older}; nextKey(&need);) {
        IniKey has = {.at = text};
        bool found = false;
        while (!found && nextKey(&has)) {
            found = has.sectionLength == need.sectionLength && memcmp(has.section, need.section, need.sectionLength) == 0 &&
                    has.keyLength == need.keyLength && memcmp(has.key, need.key, need.keyLength) == 0;
        }
        if (!found) return false;
    }
    return true;
}

// Whether the copy at newer (save, when its bytes are at hand) holds everything the one at older does, so older may go.
// 1: yes. A whole slot covers any slot, and any copy covers a slot that isn't whole. 0: no, or older is too big to judge.
// A copy that could not be read, or was not found, never goes, nor lets another go.
static int covers(const char* path, const char* newer, const Save* save, const char* older) {
    int file = CtrSafeSave_file(path);
    if (file < 0) return 1;
    Save read = {0, NULL, 0}, old = {-1, NULL, 0};
    char *name = sidePath(path, newer), *other = sidePath(path, older);
    if (save == NULL && name != NULL) read = readSave(name);
    if (save == NULL) save = &read;
    if (other != NULL) old = readSave(other);
    int all = old.state < 0 ? OLDER_UNREAD : NEWER_UNREAD;
    if (old.state == 0) {
        all = OLDER_ABSENT;
    } else if (old.state > 0 && save->state > 0) {
        bool good = whole(file, save);
        if (file < CTR_SAVE_SLOTS) all = good || (old.text != NULL && !whole(file, &old));
        else all = good && old.text != NULL && hasEveryKey(save->text, old.text);
    }
    free(read.text);
    free(old.text);
    free(name);
    free(other);
    return all;
}
#else
static int covers(const char* path, const char* newer, const Save* save, const char* older) {
    (void) path; (void) newer; (void) save; (void) older;
    return 1;
}
#endif

// 1: present; 0: absent; -1: could not establish either. Only a file's own read-only open says that it is absent
// (docs/hardware/filesystem.md): stat, rename and unlink can fail on a missing file with any errno, and libctru's stat
// can answer a refused one with the folder probe's ENOENT. So whatever fails asks here what is on the card.
static int recoveryStatus(const char* path, struct stat* st) {
    if (stat(path, st) == 0) return 1;
    FILE* f = fopen(path, "rb");
    if (f == NULL) return errno == ENOENT ? 0 : -1;
    int result = fstat(fileno(f), st);
    if (fclose(f) != 0) return -1;
    return result == 0 ? 1 : -1;
}

// ===[ The order of a SAVE ]===
//
// Nothing older goes until the new file is whole on the card and in its place:
//   1. the new bytes, written and synced, at .ctrport.tmp
//   2. .bak -> .bakold, then the file -> .bak      (the first SAVE of a new run then makes the mark .newrun)
//   3. .ctrport.tmp -> the file
//   4. .bakold goes if .bak covers it. Otherwise it is .bak again, and the newer copy goes to .kept.
//      (a new run: .bakold and .bak go to .kept, then .newrun, so nothing of the old run can be restored by itself)
// The newest copy is always at the file, else at .bak. A power cut or a refused call leaves names that say where the
// SAVE stopped, and restore puts them right: with the file missing it goes back to where the SAVE began, else it does
// step 4. .newrun is made and undone only while the file is missing, so beside a file it means step 3 is done.
// No SAVE moves anything before the last one's step 4 is done, so the names never tell of two SAVEs at once.
// Nothing ever reads .kept back. It holds one copy, only replaced by one that covers it.
// A copy the card can't read is never in the way of a SAVE or a start, and neither deletes it: it is renamed to .kept
// when nothing is there, else to a free .unread name.
static const char BACKUP[] = CTR_SAVE_BACKUP, OLD_BACKUP[] = CTR_SAVE_OLD_BACKUP, NEW_RUN[] = CTR_SAVE_NEW_RUN,
                  KEPT[] = CTR_SAVE_KEPT;
// A step 4 or a restore was refused since the start. From then on every SAVE looks for one still open, whatever its file.
static bool unfinished;

static int status(const char* path, const char* suffix) {
    char* name = sidePath(path, suffix);
    struct stat st;
    int result = name != NULL ? recoveryStatus(name, &st) : -1;
    if (result > 0 && !S_ISREG(st.st_mode)) result = -1;
    free(name);
    return result;
}

// 1: moved; 0: there was nothing at from; -1: the card refused. The console never moves over an existing file, and says
// ENOENT then too; Azahar does. So every caller has made sure that nothing is at to.
static int move(const char* path, const char* from, const char* to) {
    char *source = sidePath(path, from), *target = sidePath(path, to);
    int result = source == NULL || target == NULL ? -1 : rename(source, target) == 0 ? 1 : status(path, from) == 0 ? 0 : -1;
    free(source);
    free(target);
    return result;
}

static bool drop(const char* path, const char* suffix) {
    char* name = sidePath(path, suffix);
    bool ok = name != NULL && (saveUnlink(name) == 0 || status(path, suffix) == 0);
    free(name);
    return ok;
}

static bool aside(const char* path, const char* from) {
    char name[] = CTR_SAVE_UNREAD "1";
    while (name[sizeof(name) - 2] <= '9' && status(path, name) != 0) name[sizeof(name) - 2]++;
    bool ok = name[sizeof(name) - 2] <= '9' && move(path, from, name) > 0;
#ifdef ENABLE_WAD16
    logWarn("Files: UNEXPECTED: %s%s could not be read, %s%s\n", path, from, ok ? "it is now " : "and stays", ok ? name : "");
#endif
    return ok;
}

// After covers: the older copy leaves its name. One that was not found isn't deleted, it must really be absent.
static bool makeRoom(const char* path, const char* older, int better) {
    if (better == OLDER_ABSENT) return status(path, older) == 0;
    return better > 0 ? drop(path, older) : aside(path, older);
}

static bool keep(const char* path, const char* from) {
    if (status(path, from) == 0) return true;
    int better = covers(path, from, NULL, KEPT);
    if (better == NEWER_UNREAD) return aside(path, from);
#ifdef ENABLE_WAD16
    logInfo("Files: %s%s %s\n", path, from, better ? "is now the copy kept as .kept" : "goes, .kept has data it lacks");
#endif
    if (better == 0) return drop(path, from);
    return makeRoom(path, KEPT, better) && move(path, from, KEPT) > 0;
}

static bool endRotation(const char* path, const Save* backup) {
    int better = covers(path, BACKUP, backup, OLD_BACKUP);
    if (better > 0 || better == OLDER_UNREAD) return makeRoom(path, OLD_BACKUP, better);
    return keep(path, BACKUP) && move(path, OLD_BACKUP, BACKUP) > 0;
}

static bool endNewRun(const char* path) {
    return keep(path, OLD_BACKUP) && keep(path, BACKUP) && drop(path, NEW_RUN);
}

static bool markNewRun(const char* path) {
    char* name = sidePath(path, NEW_RUN);
    FILE* f = name != NULL ? fopen(name, "wb") : NULL;
    free(name);
    return f != NULL && fclose(f) == 0;
}

// 1: the file was missing and an older copy took its place; 0: it is there, or there is none; -1: the card refused.
static int restore(const char* path) {
    struct stat st;
    int live = recoveryStatus(path, &st), found = 0;
    if (live == 0) {
        found = status(path, BACKUP);
        if (found == 0) return 0;
        if (found > 0 && (!drop(path, NEW_RUN) || move(path, BACKUP, "") <= 0)) found = -1;
    }
    bool ok = live >= 0 && found >= 0;
    int old = ok ? status(path, OLD_BACKUP) : -1, run = ok ? status(path, NEW_RUN) : -1;
    ok = old >= 0 && run >= 0;
    if (ok && run > 0) ok = endNewRun(path);
    else if (ok && old > 0) ok = status(path, BACKUP) == 0 ? move(path, OLD_BACKUP, BACKUP) > 0 : endRotation(path, NULL);
    if (!ok) __atomic_store_n(&unfinished, true, __ATOMIC_RELEASE);
    return ok ? found : -1;
}

bool CtrSafeSave_recover(const char* path) {
    return restore(path) >= 0;
}

bool CtrSafeSave_forgetBackup(const char* path) {
    return drop(path, OLD_BACKUP) && drop(path, BACKUP) && drop(path, NEW_RUN);
}

#ifdef ENABLE_WAD16
bool CtrSafeSave_newRun;
uint8_t CtrSafeSave_notice[2];

CtrSaveRepair CtrSafeSave_startup(const char* path) {
    int found = restore(path), file = CtrSafeSave_file(path);
    struct stat st;
    if (found < 0 && recoveryStatus(path, &st) <= 0) return CTR_SAVE_FAILED;
    if (found <= 0) return CTR_SAVE_WHOLE; // or a clean-up the card refused, which the next SAVE does: the file is there
    logWarn("Files: UNEXPECTED: %s was missing, its backup was restored\n", path);
    if (file >= 0 && file != CTR_SAVE_TEMPORARY) CtrSafeSave_notice[0] |= (uint8_t) (1u << file);
    return CTR_SAVE_RESTORED;
}

CtrSaveRepair CtrSafeSave_judge(const char* path, const char* text, size_t size) {
    int file = CtrSafeSave_file(path);
    Save save = {1, (char*) text, size}, read = {0, NULL, 0};
    if (text == NULL) save = read = readSave(path);
    bool damaged = save.state < 0 || (save.state > 0 && clearlyDamaged(file, &save));
    free(read.text);
    if (!damaged) return CTR_SAVE_WHOLE;
    char* name = sidePath(path, BACKUP);
    Save backup = name != NULL ? readSave(name) : (Save) {-1, NULL, 0};
    // Beside the mark .bak is the erased run's. The start has ended every such SAVE, unless a clean-up was refused.
    bool good = whole(file, &backup) && (!__atomic_load_n(&unfinished, __ATOMIC_ACQUIRE) || status(path, NEW_RUN) == 0);
    free(backup.text);
    free(name);
    uint8_t bit = (uint8_t) (1u << file);
    CtrSafeSave_notice[0] &= (uint8_t) ~bit; // restored moments ago for a missing file, and damaged too
    if (!good) {
        logWarn("Files: UNEXPECTED: %s is damaged and has no whole backup, left as it is\n", path);
        // With no backup, an empty INI can't be told from one the player emptied.
        if (file < CTR_SAVE_SLOTS || save.size != 0 || save.state < 0 || backup.state != 0) CtrSafeSave_notice[1] |= bit;
        return CTR_SAVE_DAMAGED;
    }
    if (!keep(path, "") || move(path, BACKUP, "") <= 0) return CTR_SAVE_FAILED;
    logWarn("Files: UNEXPECTED: %s was damaged, its backup was restored\n", path);
    CtrSafeSave_notice[0] |= bit;
    return CTR_SAVE_RESTORED;
}
#endif

bool CtrSafeSave_write(const char* path, const uint8_t* data, size_t size) {
    struct stat st;
    int there = recoveryStatus(path, &st);
    if (there < 0 || ((there == 0 || __atomic_load_n(&unfinished, __ATOMIC_ACQUIRE)) && restore(path) < 0)) return false;
    bool ok = false, newRun = false;
#ifdef ENABLE_WAD16
    newRun = CtrSafeSave_file(path) == 0 && __atomic_load_n(&CtrSafeSave_newRun, __ATOMIC_ACQUIRE);
#endif
    Save old = readSave(path);
    if (old.state == 0 && there > 0) old.state = -1; // stat found it: its open can't make it absent
    if (!newRun && old.state > 0 && old.text != NULL && old.size == size && memcmp(old.text, data, size) == 0) {
        free(old.text);
        return true;
    }
    char* temporary = sidePath(path, ".ctrport.tmp");
    FILE* f = temporary != NULL ? fopen(temporary, "wb") : NULL;
    if (f == NULL && temporary != NULL) {
        makeParents(path);
        f = fopen(temporary, "wb");
    }
    if (f != NULL) {
        ok = fwrite(data, 1, size, f) == size;
        if (fflush(f) != 0) ok = false;
        if (saveSync(f) != 0) ok = false;
        if (fclose(f) != 0) ok = false;
        if (!ok) saveUnlink(temporary);
    }
    free(temporary);
    if (ok) {
        if (old.state != 0) {
            ok = move(path, BACKUP, OLD_BACKUP) >= 0 && move(path, "", BACKUP) > 0 && (!newRun || markNewRun(path));
        }
        if (ok) ok = move(path, ".ctrport.tmp", "") > 0;
        // From here the new file is the save. If what is left refuses, the next SAVE or start does it: .newrun holds what
        // that needs to know, so the flag is free for a run the player begins before then.
        if (!ok) {
            restore(path);
        } else {
#ifdef ENABLE_WAD16
            if (newRun) __atomic_store_n(&CtrSafeSave_newRun, false, __ATOMIC_RELEASE);
#endif
            if (old.state != 0 && !(newRun ? endNewRun(path) : endRotation(path, &old))) {
                __atomic_store_n(&unfinished, true, __ATOMIC_RELEASE);
            }
        }
    }
    free(old.text);
    return ok;
}
