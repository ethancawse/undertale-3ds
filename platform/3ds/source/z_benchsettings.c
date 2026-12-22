// Settings use stdio, whereas the game's bench sandbox implements FileSystem.
// Block persistent settings opens before either gamedir's RAM cache or SD sees
// them. Menu changes still apply to this run, including the prompt labels.
#include <stdio.h>
#include <errno.h>
#include <stdbool.h>
#include <string.h>
#include <strings.h>

#ifdef ENABLE_WAD16
#define BS_CODE __attribute__((noinline, section(".aacout.text.benchsettings")))
#define BS_RO __attribute__((section(".aacout.rodata.benchsettings")))
#else
#define BS_CODE __attribute__((noinline, section(".text.late.benchsettings")))
#define BS_RO __attribute__((section(".rodata.benchsettings_in_text")))
#endif

bool CtrBench_running(void);
bool CtrBench_pickerOpen(void);
bool CtrScreens_benchLaunched(void);
static const char bsSettings[] BS_RO = "settings.ini";

BS_CODE FILE* CtrBenchSettings_fopen(const char* path, const char* mode) {
    if (mode[0] != 'r' || strchr(mode, '+') != NULL) {
        const char* name = strrchr(path, '/');
        name = name != NULL ? name + 1 : path;
        if (strcasecmp(name, bsSettings) == 0 &&
            (CtrBench_running() || CtrBench_pickerOpen() || CtrScreens_benchLaunched())) {
            errno = EROFS; // skipped, including all append links after a failed rewrite
            return NULL;
        }
    }
    return fopen(path, mode);
}

#ifdef ENABLE_WAD16
#include <ctype.h>
#include <stdint.h>
#include "ctr_battlesplit.h"
#include "ctr_settings_line.h"
#include "log.h"
#ifdef CTRPORT_ROW_SETTINGS
#include "ctr_launch_args.h"
#endif

enum { BS_REFUSE_LAYOUT = 1, BS_REFUSE_PROBE = 2, BS_REFUSE_PLACE = 4, BS_FILE_REST = 8, BS_LEGACY_LAYOUT = 16 };
#define BS_SETTINGS_CODE __attribute__((noinline, optimize("Os"), section(".text_utfix1130")))
#define BS_SETTINGS_RO __attribute__((section(".rodata_utfix1130")))
static uint8_t bsFileFlags __attribute__((section(".data_utfix1130"))) = 0;
static const char bsLayoutKey[] BS_SETTINGS_RO = "battle_layout";
static const char bsProbeKey[] BS_SETTINGS_RO = "battle_probe";
static const char bsPlaceKey[] BS_SETTINGS_RO = "battle_place_c";

// A saved Split C played Original under a 3DS Mode label after its renderer was retired. Both boot and the next
// Options save read this line, so migrate the persistent value to 3DS Mode (A). Explicit lab input stays C, whether
// it came from --ini (which does not read a file here) or a row snapshot (served in place of settings.ini).
static BS_SETTINGS_CODE void bsLegacyLayout(char* line) {
#ifdef CTRPORT_ROW_SETTINGS
    size_t size;
    if (CtrRowSettings_text(&size) != NULL) return;
#endif
    _Static_assert(CTR_BATTLE_LAYOUT_A == 1, "the line written below");
    static const char current[] BS_SETTINGS_RO = "battle_layout = 1\n";
    _Static_assert(sizeof(current) <= CTR_BATTLE_SETTINGS_BUFFER, "the reader's buffer");
    memcpy(line, current, sizeof(current));
    if (!(bsFileFlags & BS_LEGACY_LAYOUT)) {
        bsFileFlags |= BS_LEGACY_LAYOUT;
        static const char notice[] BS_SETTINGS_RO =
            "battlesplit: EXPECTED %s = 2 (the retired Split C) in settings.ini loads as 3DS Mode (1)\n";
        logWarn(notice, bsLayoutKey);
    }
}

static BS_SETTINGS_CODE bool bsRefuseSetting(char* line, const char* key, bool whole, int limit, unsigned notice) {
    const char* at = line;
    while (isspace((unsigned char) *at)) at++;
    size_t n = strlen(key);
    if (strncmp(at, key, n) != 0) return false;
    at += n;
    if (*at != '=' && *at != '\0' && !isspace((unsigned char) *at)) return false;
    while (*at == ' ' || *at == '\t') at++;
    int value = whole && *at == '=' ? CtrSettings_decimal(at + 1) : -1;
    if (value >= 0 && value < limit) {
        if (notice == BS_REFUSE_LAYOUT && value == CTR_BATTLE_LAYOUT_C) bsLegacyLayout(line);
        return false;
    }
    if (!(bsFileFlags & notice)) {
        bsFileFlags |= notice;
        static const char format[] BS_SETTINGS_RO = "battlesplit: EXPECTED %s ignored in settings.ini (%s)\n";
        static const char badValue[] BS_SETTINGS_RO = "invalid value";
        static const char longLine[] BS_SETTINGS_RO = "line longer than the reader's buffer";
        logWarn(format, key, whole ? badValue : longLine);
    }
    return true;
}

// The caller reads to EOF before closing. Keep each chunk's length so the
// composer's own LK2 reader can still recognize a long line it handles.
BS_SETTINGS_CODE char* CtrBattleSettings_readChunk(char line[CTR_BATTLE_SETTINGS_BUFFER], unsigned flags, FILE* file) {
    char* chunk = fgets(line, CTR_BATTLE_SETTINGS_BUFFER, file);
    bool continuation = (bsFileFlags & BS_FILE_REST) != 0;
    bool rest = chunk != NULL && CtrSettings_chunkContinues(line, strlen(line), CTR_BATTLE_SETTINGS_BUFFER);
    bsFileFlags = (uint8_t) ((bsFileFlags & ~BS_FILE_REST) | (rest ? BS_FILE_REST : 0));
    if (chunk == NULL) return NULL;
    int probeEnd = (flags & CTR_BATTLE_SETTINGS_STALE) ? 64 : 32;
    bool refuse = continuation
        || bsRefuseSetting(line, bsLayoutKey, !rest, CTR_BATTLE_LAYOUT_COUNT, BS_REFUSE_LAYOUT)
        || bsRefuseSetting(line, bsProbeKey, !rest, probeEnd, BS_REFUSE_PROBE)
        || ((flags & CTR_BATTLE_SETTINGS_PLACE) && bsRefuseSetting(line, bsPlaceKey, !rest, 1000, BS_REFUSE_PLACE))
        || (rest && !(flags & CTR_BATTLE_SETTINGS_LK2));
    if (refuse) line[0] = '#';
    return chunk;
}
#endif
