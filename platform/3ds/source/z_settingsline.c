// Emit one log line at boot that
// says which settings.ini this run started with, by its raw bytes: their count and SHA-256, hashed before anything
// parses the file.
//
//   Settings file: 870 bytes, SHA-256 cecbd282...b8fe0 (sdmc:/3ds/undertale-3ds/settings.ini)
//   Settings file: none (sdmc:/3ds/undertale-3ds/settings.ini)
//   Settings file: not readable (sdmc:/3ds/undertale-3ds/settings.ini)
//
// Why: a lab row that claims a player's own settings can name only a few keys as --ini words
// (the runner takes 16), so the card's file decides the rest, and nothing in a run's output said which file that
// was. A card can hold a player's file plus staged keys while its rows are read as that player's settings. With this
// line the run's own log proves the file: tools read the hash, never a key list.
//
// UNDERTALE builds without CTRPORT_RELEASE_SOURCE_URL only (lab and playtest builds: CMakeLists.txt compiles this
// file with labguard's condition, CTRPORT_LABGUARD_ON, and main.c's call is under CTRPORT_LABGUARD). Public and
// builder builds compile none of it and keep every byte. Late code and constants in the unit's own sections
// (late_reserve.ld: .text_settingsline, .rodata_settingsline, empty in every other build); no state but the row
// settings' one-time flag below.
//
// The SHA-256 is the data.win check's own (ctr_data_version.c, the "Data version:" line): this calls the check's
// first link, __real_CtrDataVersion_check, below every wrapper of the chain (ctr_wrap_chain.h), so none of them acts
// on a settings file. The cache path names no device (slNoCache): newlib's FindDevice finds none for it, so the
// check's two opens of it fail (ENOSYS) before any device sees them; the check can neither read a cached digest nor
// write one: it always hashes the file as it is now, and leaves nothing on the card. (An empty path would go
// to the card's own device: the game folder's layer, z_gamedir.c, takes that write-open of a path that isn't plain as
// an unusual write and turns its listing off for the run, "Game folder: listing off", so every later lookup of a
// missing name goes to the card again.)
// The empty game and part match no known file, so its answer is CTR_DATA_UNKNOWN (hashed) or CTR_DATA_UNREADABLE.
//
// main.c calls it once a boot, before the first reader of the file (CtrNotice_init), through CtrSettingsLine_noticeInit
// below: a notice dismissed during this boot, or a save from the options menu, rewrites the file after the line was
// logged.
//
// UNDERTALE notes whether the check's 64 KB buffer could be allocated (ctrDataVersionNoMemory, the latest call's
// outcome), and the crash screen reads the note for a data.win that couldn't be read (z_argcrash.c). The data.win
// check allocates nothing when its cached digest answers, so the note is put back here to what it was: this call
// never titles a later data.win stop.
#include <stdbool.h>
#include <stddef.h>
#include <sys/stat.h>
#include "ctr_data_version.h"
#include "ctr_wrap_chain.h" // __real_CtrDataVersion_check
#include "ctr_notice.h" // CtrNotice_init, the file's first reader
#include "log.h"

#if defined(__GNUC__) && defined(__3DS__)
#define SL_CODE __attribute__((noinline, section(".text_settingsline")))
#define SL_RO __attribute__((section(".rodata_settingsline")))
#else
#define SL_CODE
#define SL_RO
#endif

static const char slFound[] SL_RO = "Settings file: %llu bytes, SHA-256 %s (%s)\n";
static const char slNone[] SL_RO = "Settings file: none (%s)\n";
static const char slUnreadable[] SL_RO = "Settings file: not readable (%s)\n";
static const char slNothing[] SL_RO = ""; // no game, no part
static const char slNoCache[] SL_RO = "nocache:"; // no such device: no cache file

extern volatile bool ctrDataVersionNoMemory; // ctr_data_version.c (ctr_data_version_mem.h renames malloc: not included)

void CtrSettingsLine_log(const char* path);
SL_CODE void CtrSettingsLine_log(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        logInfo(slNone, path);
        return;
    }
    char digest[65];
    bool cached;
    bool noted = ctrDataVersionNoMemory;
    CtrDataVersionResult result = __real_CtrDataVersion_check(path, slNothing, slNothing, slNoCache, NULL, &cached, digest);
    ctrDataVersionNoMemory = noted;
    if (result == CTR_DATA_UNREADABLE) {
        logInfo(slUnreadable, path);
        return;
    }
    logInfo(slFound, (unsigned long long) st.st_size, digest, path);
}

#ifdef CTRPORT_ROW_SETTINGS
// rowsettings: a lab row's frozen settings.ini (--settings-blob, tools/remote/card_settings.py) in the game
// folder's settings cache (z_gamedir.c, CtrRowSettings_install). The same builds as the line above (CMakeLists.txt
// defines CTRPORT_ROW_SETTINGS under labguard's condition). These wrappers replace main's launch parser and settings
// loader so the staged snapshot is installed at parse time and validated when first read.
#include "ctr_battlesplit.h" // CtrBattlesplit_hingeRows
#include "ctr_display.h" // CtrArgui_load, main's CtrDisplay_load
#include "ctr_launch_args.h"
#include <string.h>
CtrLaunchArgs* CtrBenchIo_launch(void); // main.c's post-wrapper launch arguments
void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));

static const char slRowBad[] SL_RO = "Invalid lab settings snapshot\n";
static const char slRowTail[] SL_RO = "Row launch continuation: %s\n";
static const char slRowKeys[] SL_RO = "Row settings: %u keys\n";
static const char slRowHinge[] SL_RO = "Row settings: hinge_rows=%d\n"; // queue_lint's evidence for hinge_rows
static bool slRowLogged;

// The parse, then the snapshot into the cache before anything reads settings.ini. Only for a launch without a
// problem: any wrong argument leaves the cache empty, and the notice hook below stops the boot.
bool CtrRowSettings_parse(CtrLaunchArgs* args, int argc, char** argv);
SL_CODE bool CtrRowSettings_parse(CtrLaunchArgs* args, int argc, char** argv) {
    bool any = CtrLaunchArgs_parse(args, argc, argv);
    const char* blob = CtrLaunchArgs_settingsBlob();
    if (blob != NULL && args->problems == 0) CtrRowSettings_install(blob);
    return any;
}

// The first display settings load logs the key count and file-only hinge before "Display: top".
void CtrRowSettings_load(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
SL_CODE void CtrRowSettings_load(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    bool row = CtrLaunchArgs_settingsBlob() != NULL;
    CtrArgui_load(settings, path, caps);
    if (!row || slRowLogged) return;
    slRowLogged = true;
    logInfo(slRowKeys, CtrRowSettings_keyCount());
    logInfo(slRowHinge, (int) CtrBattlesplit_hingeRows());
}
#endif

// main.c names this in CtrNotice_init's one call. Refuse a bad snapshot here even on WAD16, whose early display
// settings reader bypasses CtrRowSettings_load. For long argv the old serve still sees its unverified 511-byte
// prefix; the finish check joins the continuation and independently checks what the guest loaded.
void CtrSettingsLine_noticeInit(const char* path);
SL_CODE void CtrSettingsLine_noticeInit(const char* path) {
#ifdef CTRPORT_ROW_SETTINGS
    if (CtrLaunchArgs_settingsBlob() != NULL) {
        size_t size;
        if (CtrRowSettings_text(&size) == NULL) CtrMain_fatalScreen(slRowBad);
        char description[1280]; // 1024-byte loader argv, with room for the parser's canonical spellings
        CtrLaunchArgs_describe(CtrBenchIo_launch(), description, sizeof(description));
        size_t len = strlen(description);
        if (len >= 511 && len < sizeof(description) - 1) logInfo(slRowTail, description + 511);
    }
#endif
    CtrSettingsLine_log(path);
    CtrNotice_init(path);
}
