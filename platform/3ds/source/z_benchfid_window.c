// Run-only short-window option. Keep parsing, reporting and wrapper logic out
// of the original display and benchmark translation units and string pools.
#include <stdio.h>
#include <string.h>

#include "ctr_benchmark.h"
#include "ctr_benchmark_rows_sink.h"
#include "ctr_benchfid_window.h"
#include "ctr_log.h"
#ifdef CTRPORT_REND2_LAB
#include "ctr_renderer.h"
#endif

#define LATE __attribute__((noinline, noclone, section(".text.late.benchfid")))
#define RODATA __attribute__((section(".rodata.late.benchfid")))
static bool noSettle __attribute__((section(".bss.late.benchfid")));
static const char settleKey[] RODATA = "bench_settle_frames";
static const char settleParse[] RODATA = " %63[^= ] = %d";
static const char benchfidReadMode[] RODATA = "r";
static const char linkPrefix[] RODATA = "[result] ";

void __real_CtrDisplay_load(CtrDisplaySettings*, const char*, CtrDisplayCaps);
bool __real_CtrDisplay_override(CtrDisplaySettings*, const char*, CtrDisplayCaps);

// 0: another setting; 1: accepted; -1: our setting with an invalid value.
static int LATE settleLine(const char* line) {
    char key[64];
    int value;
    if (sscanf(line, settleParse, key, &value) != 2 || strcmp(key, settleKey) != 0) return 0;
    if (value != 0 && value != 90) return -1;
    noSettle = value == 0;
    return 1;
}

#ifdef CTRPORT_FIGHTLOAD
// fightload (UNDERTALE Old; ctr_fightload.h, z_fightload.c), from settings.ini or --ini: 0 a fight's entry as before
// (its lines only), 1 the entry waits until its music, code and sound effects are resident, 2 (the default) those
// waits with the fight's sound copies started at the encounter.
#include "ctr_fightload.h"
#include "ctr_wrap_chain.h"
#include "log.h"
static const char fightloadKey[] RODATA = "fightload";
static const char fightloadLog[] RODATA = "Fightload: %d\n";
static const char fightloadSaveFmt[] RODATA = "fightload = %d\n";
static const char fightloadAppend[] RODATA = "a";
static int fightloadFile = -1; // settings.ini's line when it was last read, -1: none
static bool fightloadGiven;    // --ini fightload: this run only
static int LATE fightloadLine(const char* line) {
    char key[64];
    int value;
    if (sscanf(line, settleParse, key, &value) != 2 || strcmp(key, fightloadKey) != 0 || 0 > value || value > FIGHTLOAD_ENCOUNTER) {
        return -1;
    }
    return value;
}

// A link of CtrDisplay_save's chain (ctr_wrap_chain.h), as battletouch's: the display's rewrite of settings.ini keeps
// only its own keys, so the file's fightload line goes back as the file had it (none if it had none). A launch
// override is never written.
void LATE CtrFightload_displaySave(const CtrDisplaySettings* settings, const char* path) {
    CTR_DISPLAYSAVE_AFTER_FIGHTLOAD(settings, path);
    if (0 > fightloadFile) return;
    FILE* f = fopen(path, fightloadAppend);
    if (f != NULL) {
        fprintf(f, fightloadSaveFmt, fightloadFile);
        fclose(f);
    }
}
#endif
#ifdef CTRPORT_STORYFILL
// storyfill (UNDERTALE Old; z_bootfast.c), from settings.ini or --ini: 1 (the default) the boot's story room shows its
// first frame and fills in the rest while it plays, 0 it waits for all its tiles in its load as before.
#include "ctr_wrap_chain.h"
#include "log.h"
void CtrBootfast_setStoryFill(bool on);
static const char storyfillKey[] RODATA = "storyfill";
static const char storyfillLog[] RODATA = "Storyfill: %d\n";
static const char storyfillSaveFmt[] RODATA = "storyfill = %d\n";
static const char storyfillAppend[] RODATA = "a";
static int storyfillFile = -1; // settings.ini's line when it was last read, -1: none
static bool storyfillGiven;    // --ini storyfill: this run only
static int LATE storyfillLine(const char* line) {
    char key[64];
    int value;
    if (sscanf(line, settleParse, key, &value) != 2 || strcmp(key, storyfillKey) != 0 || 0 > value || value > 1) return -1;
    return value;
}

// A link of CtrDisplay_save's chain (ctr_wrap_chain.h), after fightload's: settings.ini's storyfill line goes back as
// the file had it (none if it had none). A launch override is never written.
void LATE CtrStoryfill_displaySave(const CtrDisplaySettings* settings, const char* path) {
    CTR_DISPLAYSAVE_AFTER_STORYFILL(settings, path);
    if (0 > storyfillFile) return;
    FILE* f = fopen(path, storyfillAppend);
    bool ok = false;
    if (f != NULL) {
        ok = fprintf(f, storyfillSaveFmt, storyfillFile) >= 0;
        ok = fclose(f) == 0 && ok;
    }
    if (!ok) logInfo("Storyfill: UNEXPECTED could not preserve setting in settings.ini\n");
}
#endif
#ifdef CTRPORT_SONGAHEAD_LAB
// songahead (z_utsfx.c, UNDERTALE): --ini songahead=0|1, a launch-only lab switch (never read from or written to
// settings.ini): 0 sends no room's song list, for a same-package A/B. Recognized here, so the run logs it as a setting
// ("Remote: setting songahead=N for this run").
void UtSfx_setSongahead(bool on);
static const char songaheadKey[] RODATA = "songahead";
static int LATE songaheadLine(const char* line) {
    char key[64];
    int value;
    if (sscanf(line, settleParse, key, &value) != 2 || strcmp(key, songaheadKey) != 0 || 0 > value || value > 1) return -1;
    return value;
}
#endif

void LATE benchfidLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    __real_CtrDisplay_load(settings, path, caps);
    noSettle = false;
#ifdef CTRPORT_FIGHTLOAD
    fightloadFile = -1;
#endif
#ifdef CTRPORT_STORYFILL
    storyfillFile = -1;
#endif
    FILE* f = fopen(path, benchfidReadMode);
    if (f != NULL) {
        char line[128];
        while (fgets(line, sizeof(line), f) != NULL) {
#ifdef CTRPORT_FIGHTLOAD
            int mode = fightloadLine(line);
            if (mode >= 0) {
                fightloadFile = mode;
                continue;
            }
#endif
#ifdef CTRPORT_STORYFILL
            int story = storyfillLine(line);
            if (story >= 0) {
                storyfillFile = story;
                continue;
            }
#endif
            settleLine(line);
        }
        fclose(f);
    }
#ifdef CTRPORT_FIGHTLOAD
    if (!fightloadGiven) {
        CtrFightload_setMode(fightloadFile < 0 ? FIGHTLOAD_DEFAULT : (uint8_t) fightloadFile);
        if (fightloadFile >= 0) logInfo(fightloadLog, fightloadFile);
    }
#endif
#ifdef CTRPORT_STORYFILL
    if (!storyfillGiven) {
        CtrBootfast_setStoryFill(storyfillFile != 0);
        if (storyfillFile >= 0) logInfo(storyfillLog, storyfillFile);
    }
#endif
}

bool LATE benchfidOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
#ifdef CTRPORT_REND2_LAB
    // Recognize the launch setting for the caller's log. The renderer consumes it at creation.
    if (CtrRend2_override(NULL, line)) return true;
#endif
#ifdef CTRPORT_ROOMSTALL
    // roomstall lab spike (z_roomstall.c): its two launch settings, recognized here so the caller logs them as
    // settings and the launch list keeps them (the app's argument echo shows every key the row sent).
    { bool CtrRoomstall_override(const char* line); if (CtrRoomstall_override(line)) return true; }
#endif
#ifdef CTRPORT_FIGHTLOAD
    int mode = fightloadLine(line);
    if (mode >= 0) {
        fightloadGiven = true;
        CtrFightload_setMode((uint8_t) mode);
        logInfo(fightloadLog, mode);
        return true;
    }
#endif
#ifdef CTRPORT_STORYFILL
    int story = storyfillLine(line);
    if (story >= 0) {
        storyfillGiven = true;
        CtrBootfast_setStoryFill(story != 0);
        logInfo(storyfillLog, story);
        return true;
    }
#endif
#ifdef CTRPORT_SONGAHEAD_LAB
    int songs = songaheadLine(line);
    if (songs >= 0) {
        UtSfx_setSongahead(songs != 0);
        return true;
    }
#endif
#ifdef CTRPORT_BOOTFAST
    // bootfast lab spike (z_bootfast.c): --ini bootfast=MASK, recognized so the run logs it as a setting.
    { int CtrBootfast_line(const char* line); int kind = CtrBootfast_line(line); if (kind != 0) return kind > 0; }
#endif
    int kind = settleLine(line);
    return kind != 0 ? kind > 0 : __real_CtrDisplay_override(settings, line, caps);
}

CtrBenchFrame LATE benchfidBeginFrame(u32 down, double frameMs) {
    CtrBenchFrame result = CtrBench_beginFrame(down, frameMs);
    if (result == BENCH_FRAME_RUN && noSettle) {
        BenchfidWindowHook hook = benchfidWindowHook();
        if (hook.ready) hook.open();
    }
    return result;
}

void LATE benchfidEmitWindow(FILE* f, const char* format, int frames, int historicalSettle) {
    char line[512];
    snprintf(line, sizeof(line), format, frames, noSettle ? 0 : historicalSettle);
    if (f != NULL) CtrBench_resultPuts(line, f);
    if (CtrLog_linkOpen()) {
        CtrLog_linkWrite(linkPrefix);
        CtrLog_linkWrite(line);
    }
}
