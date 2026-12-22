// Preflight for known mismatches between the Steam and GOG Windows downloads.
// Keep this separate from z_datarefuse.c: the linker puts that file's other .text.* and .rodata.* in late.
#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(DATAREFUSE_HOST_TEST))
#include <string.h>

#ifdef __3DS__
#include <3ds.h>
#include <stdio.h>
#include "ctr_launch_args.h"
#include "ctr_log.h"
#include "ctr_watchdog.h"
#include "log.h"
#endif
#include "ctr_place.h"

void CtrDataRefuse_warn(const char* kind, const char* path, const char* advice);
void CtrDataRefuse_report(const char* kind, const char* path, const char* advice);

#ifdef __3DS__
#define STOREPACK_TEXT __attribute__((noinline, noipa, optimize("Os"))) UT_EVENT_TEXT(storepack)
#else
#define STOREPACK_TEXT
#endif
#define STOREPACK_RO UT_EVENT_RODATA(storepack)
#ifdef CTRPORT_GOG_COMPAT
#define DATA_VERSIONS_UT_STEAM_ONLY
#define STOREPACK_OTHER_STORE "Steam"
#else
#define DATA_VERSIONS_GOG_ONLY
#define STOREPACK_OTHER_STORE "GOG"
#endif
#ifdef CTRPORT_TARGET_O3DS
#define STOREPACK_OTHER_MODEL "Old 3DS"
#else
#define STOREPACK_OTHER_MODEL "New 3DS"
#endif
static const char storepackUnknown[] STOREPACK_RO = "Unknown data.win (";
static const char storepackWrongStore[] STOREPACK_RO =
    "* These game files are from " STOREPACK_OTHER_STORE ".\n"
    "Use the " STOREPACK_OTHER_STORE " download for " STOREPACK_OTHER_MODEL ".\n";
#define DATA_VERSION(game, part, size, digest) static const char storepackOtherDigest[] STOREPACK_RO = digest ")";
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_UT_STEAM_ONLY
#undef DATA_VERSIONS_GOG_ONLY

#ifdef __3DS__
void CtrMain_exitAfterScreen(void) __attribute__((noreturn));
CtrLaunchArgs* CtrBenchIo_launch(void);
bool CtrRosalina_quiet(void);
void __real_gfxScreenSwapBuffers(gfxScreen_t screen, bool hasStereo);
void __real_gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format);
Result CtrDimlight_powerOn(u32 screen);

static const char storepackRefusalLog[] STOREPACK_RO = "Wrong store\n%s";
static const char storepackRefusalPage[] STOREPACK_RO = "UNDERTALE\n\n%s\nPress START to quit.\n";
static const char storepackDisplayError[] STOREPACK_RO = "Wrong-store notice could not be displayed on both screens.\n";

static STOREPACK_TEXT bool storepackWaitPresent(gfxScreen_t screen) {
    // The loading thread is joined, but GSP can still own its last submission. A relay event is not its receipt.
    const u64 started = osGetTime();
    while (gspIsPresentPending(screen)) {
        if (osGetTime() - started >= 100) return false;
        svcSleepThread(1000000);
    }
    return true;
}

static STOREPACK_TEXT bool storepackPaint(gfxScreen_t screen, const char* message) {
    if (!storepackWaitPresent(screen)) return false;
    // Boot already installed libctru's stdout device. Use its stock painter on the physical LCD's spare without
    // consoleInit: that would turn off double buffering and run a wrapped swap for the ordinary boot console.
    gfxSetDoubleBuffering(screen, true);
    u16 width, height;
    u8* fb = gfxGetFramebuffer(screen, GFX_LEFT, &width, &height);
    const u32 bytes = (u32) width * height * sizeof(u16);
    memset(fb, 0, bytes);
    PrintConsole page = *consoleGetDefault();
    page.frameBuffer = (u16*) fb;
    page.consoleWidth = height / 8;
    page.consoleInitialised = true;
    PrintConsole* previous = consoleSelect(&page);
    consoleSetWindow(&page, 3, 3, 38, 16);
    const bool printed = printf(storepackRefusalPage, message) >= 0;
    const bool flushed = fflush(stdout) == 0;
    consoleSelect(previous);
    // Newline flushes can touch the spare, but never publish it. Change the LCD's address and format together only
    // after the complete page is in memory. The final write-back is for this physical screen, not both screens.
    bool ready = printed && flushed && R_SUCCEEDED(GSPGPU_FlushDataCache(fb, bytes));
    if (ready) {
        __real_gfxSetScreenFormat(screen, GSP_RGB565_OES);
        __real_gfxScreenSwapBuffers(screen, false);
    }
    gfxSetDoubleBuffering(screen, false);
    return ready && storepackWaitPresent(screen);
}

// The preflight stops before any game, video, audio or save state is loaded.
// Paint the notice once, then wait for the same quit controls as a boot error.
static __attribute__((noreturn)) STOREPACK_TEXT void storepackRefuse(const char* message) {
    const CtrLaunchArgs* launch = CtrBenchIo_launch();
    const bool unattended = launch->exitAfter || launch->timeoutSeconds > 0 || launch->lab;
    CtrWatchdog_stop();
    CtrLog_setConsoleEnabled(false);
    logError(storepackRefusalLog, message);
    CtrLog_flush();
    CtrRosalina_quiet();

    CtrLog_beginConsole();
    const bool top = storepackPaint(GFX_TOP, message);
    const bool bottom = storepackPaint(GFX_BOTTOM, message);
    CtrLog_endConsole();
    if (!top || !bottom) logError(storepackDisplayError);
    if (R_SUCCEEDED(gspLcdInit())) {
        // Boot refusal uses the same LCD path in release and dev.
        CtrDimlight_powerOn(GSPLCD_SCREEN_BOTH);
        gspLcdExit();
    }

    const u64 shownAt = osGetTime();
    while (aptMainLoop()) {
        hidScanInput();
        if ((hidKeysDown() & KEY_START) || (unattended && osGetTime() - shownAt > 10000)) break;
        svcSleepThread(16666667);
    }
    CtrMain_exitAfterScreen();
}
#else
void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));
#define storepackRefuse CtrMain_fatalScreen
#endif

STOREPACK_TEXT
void CtrDataRefuse_report(const char* kind, const char* path, const char* advice) {
    const size_t prefixSize = sizeof(storepackUnknown) - 1;
    if (strncmp(kind, storepackUnknown, prefixSize) == 0 &&
        strcmp(kind + prefixSize, storepackOtherDigest) == 0) {
        storepackRefuse(storepackWrongStore);
    }
    CtrDataRefuse_warn(kind, path, advice);
}

#endif
