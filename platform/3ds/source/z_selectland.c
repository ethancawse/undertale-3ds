// First-use SELECT hint lifetime and idle LCD cleanup. Keep the new functions
// separate so GCC preserves the code and data order of ctr_argui.c.
#include <3ds.h>
#include <string.h>

#include "common.h"
#include "ctr_argui_state.h"
#include "ctr_log.h"
#include "runner.h"
#ifdef ENABLE_WAD16
#include "ctr_bottomrgb8.h"
#endif

#define g CtrArgui_state
#define gFpsScreen g.cfg[0]
#define gHintSeen g.cfg[2]

extern uint8_t CtrScreens_game;
extern bool CtrScreens_otherOff;

void CtrRoomload_prefetchRoom(CtrTextureCache* cache, Runner* runner); // z_roomload.c; it calls __real_
#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS)
// omegaflowey L1: the room load, then the kept-open texture files it left with nothing to read close (ctr_textures.c).
void CtrTextures_roomLoadedOld(CtrTextureCache* cache, Runner* runner);
#define ARGUI_ROOM_LOAD CtrTextures_roomLoadedOld
#else
#define ARGUI_ROOM_LOAD CtrRoomload_prefetchRoom
#endif

#define SELECT_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_selectland")))
#define SELECT_RO __attribute__((section(".rodata_selectland")))
#ifdef __3DS__
_Static_assert(sizeof(ArguiState) == 44 && __builtin_offsetof(ArguiState, fpsVb) == 28,
               "argui mirror layout and late state size");
#endif

#ifdef ENABLE_WAD16
static const char hintBootRoom[] SELECT_RO = "room_start";
static const char hintStoryRoom[] SELECT_RO = "room_introstory";
static const char hintTitleArtRoom[] SELECT_RO = "room_introimage";
static const char hintTitleMenuRoom[] SELECT_RO = "room_intromenu";
static const char hintSettingsRoom[] SELECT_RO = "room_settings";
#else
static const char hintInitRoom[] SELECT_RO = "ROOM_INITIALIZE";
static const char hintLauncherRoom[] SELECT_RO = "room_gms_debug_failsafe";
static const char hintChapterMenuRoom[] SELECT_RO = "PLACE_CHAPTER_SELECT_2x";
static const char hintFileMenuRoom[] SELECT_RO = "PLACE_MENU";
static const char hintTitleRoom[] SELECT_RO = "room_intro";
static const char hintChapterIntro[] SELECT_RO = "room_intro_ch";
#endif

static SELECT_CODE bool arguiStartupRoom(const char* name) {
#ifdef ENABLE_WAD16
    return strcmp(name, hintBootRoom) == 0 || strcmp(name, hintStoryRoom) == 0 ||
           strcmp(name, hintTitleArtRoom) == 0 || strcmp(name, hintTitleMenuRoom) == 0 ||
           strcmp(name, hintSettingsRoom) == 0;
#else
    const size_t prefixLength = sizeof(hintChapterIntro) - 1;
    return strcmp(name, hintInitRoom) == 0 || strcmp(name, hintLauncherRoom) == 0 ||
           strcmp(name, hintChapterMenuRoom) == 0 || strcmp(name, hintFileMenuRoom) == 0 ||
           strcmp(name, hintTitleRoom) == 0 ||
           (strncmp(name, hintChapterIntro, prefixLength) == 0 &&
            name[prefixLength] >= '1' && name[prefixLength] <= '5' && name[prefixLength + 1] == '\0');
#endif
}

void CtrGpu_waitIdle(void);
extern bool CtrScreens_noticeShown;

#ifdef ENABLE_WAD16
// UNDERTALE (gspswap A''): the hint draws with its paint's context (ctr_argui_paint.h); the idle hint's
// buffer is that paint's.
#include "ctr_argui_paint.h"
void CtrHint_draw(ArguiPaint* p, int32_t x, int32_t y, const char* s, uint32_t col);
void CtrSelectland_drawHint(ArguiPaint* p, int32_t x, int32_t y, const char* s, uint32_t col);
SELECT_CODE void CtrSelectland_drawHint(ArguiPaint* p, int32_t x, int32_t y, const char* s, uint32_t col) {
    if (__atomic_load_n(&g.gameplayEntered, __ATOMIC_RELAXED)) return;
    CtrHint_draw(p, x, y, s, col);
    if (p->rgb565) {
        __atomic_store_n(&g.fpsVb, (uint32_t) (uintptr_t) p->fb, __ATOMIC_RELAXED);
        __atomic_store_n(&g.idleHintScreen, (CtrScreens_game ^ 1u) + 1u, __ATOMIC_RELEASE);
    }
}
#else
void CtrHint_draw(int32_t x, int32_t y, const char* s, uint32_t col);

SELECT_CODE void CtrSelectland_drawHint(int32_t x, int32_t y, const char* s, uint32_t col) {
    if (__atomic_load_n(&g.gameplayEntered, __ATOMIC_RELAXED)) return;
    CtrHint_draw(x, y, s, col);
    if (g.rgb565) {
        __atomic_store_n(&g.fpsVb, (uint32_t) (uintptr_t) g.fb, __ATOMIC_RELAXED);
        __atomic_store_n(&g.idleHintScreen, (CtrScreens_game ^ 1u) + 1u, __ATOMIC_RELEASE);
    }
}
#endif

SELECT_CODE bool CtrSelectland_keepLit(u32 screen) {
    return (!gHintSeen && !__atomic_load_n(&g.gameplayEntered, __ATOMIC_RELAXED)) | (gFpsScreen == screen);
}

static SELECT_CODE void arguiRetireIdleHint(gfxScreen_t screen) {
    if (__atomic_load_n(&g.idleHintScreen, __ATOMIC_ACQUIRE) != (unsigned) screen + 1u) return;

    // The idle display may retain its last CPU paint indefinitely. Clear the
    // hint ink on that same page, leaving the FPS digits and other ink alone.
    CtrGpu_waitIdle();
    CtrLog_beginConsole();
    u16 w = 0, h = 0;
#ifdef ENABLE_WAD16
    unsigned bpp = CtrRgb8_consoleBpp(screen);
    u8* shown = CtrRgb8_peekShown(screen, GFX_LEFT, &w, &h);
#else
    unsigned bpp = gfxGetScreenFormat(screen) == GSP_RGB565_OES ? 2 : 0;
    u8* back = gfxGetFramebuffer(screen, GFX_LEFT, nullptr, nullptr);
    gfxSetDoubleBuffering(screen, false);
    u8* shown = gfxGetFramebuffer(screen, GFX_LEFT, &w, &h);
    gfxSetDoubleBuffering(screen, back != shown);
#endif
    if (bpp && shown != nullptr && (uintptr_t) shown == __atomic_load_n(&g.fpsVb, __ATOMIC_RELAXED) &&
        w == 240 && h >= 78) {
        u8* band = shown + bpp * 2u * w;
        u32 bytes = bpp * 76u * w;
        GSPGPU_InvalidateDataCache(band, bytes);
        for (unsigned x = 0; x < 76; ++x) {
            for (unsigned y = 0; y < 12; ++y) {
                u8* pixel = band + bpp * (x * w + y);
                if (bpp == 2) {
                    uint16_t* packed = (uint16_t*) pixel;
                    if (*packed == 0x9CF3u) *packed = 0;
                }
#ifdef ENABLE_WAD16
                else {
                    u8 ink[3];
                    rgb8MenuPixel(ink, 0x9CF3u);
                    if (pixel[0] == ink[0] && pixel[1] == ink[1] && pixel[2] == ink[2])
                        pixel[0] = pixel[1] = pixel[2] = 0;
                }
#endif
            }
        }
        GSPGPU_FlushDataCache(band, bytes);
    }
    CtrLog_endConsole();
}

#ifdef ENABLE_WAD16
extern bool CtrScreens_sharedBacklight;
extern const u32 CtrScreens_backlightMask;
static const char selectlandPowerLog[] SELECT_RO =
    "SELECT hint backlight: lcd=%lu shared=%u requested=%u rc=%08lX dark=%u\n";

static SELECT_CODE void arguiRecheckBacklight(gfxScreen_t screen) {
    u32 lcd = screen == GFX_TOP ? GSPLCD_SCREEN_TOP : GSPLCD_SCREEN_BOTTOM;
    if (CtrSelectland_keepLit(lcd)) return;

    bool shared = CtrScreens_sharedBacklight;
    bool requested = false;
    Result result = 0;
    if (!shared) {
        result = gspLcdInit();
        if (R_SUCCEEDED(result)) {
            requested = true;
            result = GSPLCD_PowerOffBacklight(lcd);
            gspLcdExit();
        }
    }
    bool dark = (__atomic_load_n(&CtrScreens_backlightMask, __ATOMIC_ACQUIRE) & lcd) != 0;
    logInfo(selectlandPowerLog, (unsigned long) lcd, (unsigned) shared, (unsigned) requested,
            (unsigned long) result, (unsigned) dark);
}
#endif

static SELECT_CODE void arguiEnterGameplay(const Runner* runner) {
    if (__atomic_load_n(&g.gameplayEntered, __ATOMIC_RELAXED) ||
        runner->currentRoom == nullptr || arguiStartupRoom(runner->currentRoom->name)) return;
    __atomic_store_n(&g.gameplayEntered, true, __ATOMIC_RELAXED);
    if (gHintSeen || !CtrScreens_otherOff || g.menuIsOpen ||
        CtrScreens_noticeShown || CtrLog_consoleEnabled()) return;
    gfxScreen_t screen = (gfxScreen_t) (CtrScreens_game ^ 1u);
    arguiRetireIdleHint(screen);
#ifdef ENABLE_WAD16
    // The renderer's cached Off setting did not change when the hint released the LCD.
    arguiRecheckBacklight(screen);
#endif
}

SELECT_CODE void CtrSelectland_prefetch(CtrTextureCache* cache, Runner* runner) {
    arguiEnterGameplay(runner);
    ARGUI_ROOM_LOAD(cache, runner);
}

#ifdef ENABLE_WAD16
void CtrLoadmix_boundary(Runner* runner, bool loaded);
SELECT_CODE void CtrSelectland_roomLoaded(Runner* runner, bool loaded) {
    // The room change runs before the first gameplay picture is submitted.
    // Fixture paths that bypass it still get the ordinary prefetch check.
    CtrLoadmix_boundary(runner, loaded);
    arguiEnterGameplay(runner);
}
#endif
