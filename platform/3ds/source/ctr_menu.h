// Options menu on the bottom screen, opened with SELECT. The game is paused
// while it is open; display changes apply immediately so they can be judged
// on the top screen.
#ifndef CTRPORT_CTR_MENU_H
#define CTRPORT_CTR_MENU_H

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "ctr_display.h"

typedef enum {
    MENU_ACTION_NONE,
    MENU_ACTION_CHANGED, // settings were edited; apply them
    MENU_ACTION_RESUME,
    MENU_ACTION_QUIT,
    MENU_ACTION_PERF_TEST, // open the performance test (ctr_benchmark.h)
} CtrMenuAction;

typedef enum {
    MENU_PAGE_OPTIONS,
    MENU_PAGE_CONTROLS, // which key each button sends (settings.controls)
} CtrMenuPage;

typedef struct {
    bool open;
    CtrMenuPage page;
    int32_t cursor;         // on the options page
    int32_t controlsCursor; // on the Controls page
    CtrDisplaySettings settings;
    CtrDisplayCaps caps;
    bool edited; // since opening, so closing knows whether to save
    PrintConsole* console;
} CtrMenu;

#ifdef ENABLE_WAD16
struct Renderer;
#define MF_PENDING_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_midpending")))
#define MF_MENU_CODE MF_PENDING_CODE __attribute__((no_reorder))
#define MF_PARENT_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_midparents")))

#define MF_STYLUS_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_splitall_stylus_defer")))
// MF_SCENE: the credits dodger, a steered scene with no fight; its Game screen change
// (and every other picture setting, as in the other steered scenes) waits for its end with the pending star.
enum { MF_OUTSIDE = 0, MF_SCENE = 1, MF_OMEGA = 2, MF_CHOICE, MF_DATE, MF_ENTRY, MF_BATTLE };
#ifdef CTRPORT_SHOPCENTRE
enum { MF_SHOP = MF_BATTLE + 1 };
#endif

// Visible choices. Stylus and FPS size each have three values and use two bits.
enum {
    MF_PARTS = 0x0F, MF_SMOOTH_OFF = 1 << 5,
    MF_DIALOGUE = 1 << 6, MF_LAYOUT = 1 << 7, MF_STYLUS = 3 << 8,
    MF_FPS_ON = 1 << 10, MF_FPS_SCREEN = 1 << 11, MF_FPS_SIZE = 3 << 12,
    MF_LOG = 1 << 14, MF_GAME = 1 << 15
};
typedef struct {
    uint8_t phase, ready, changed, deferGameScreen, screenEdited, observedRoom;
    uint8_t game, screenAtOpen, autoUp, autoDown;
    struct {
        int8_t layout, stylus, textFile, textGiven, preset;
        uint8_t fpsScreen, fpsSize, fpsPref, smoothCustom, smoothParts, smoothTouched, smoothOrig;
    } render;
    uint16_t pending;
    CtrBottomMode bottom;
    CtrSmoothing smoothing;
    bool dialogue;
    CtrMenu* menu;
    CtrDisplaySettings* display;
    CtrDisplaySettings atOpen;
} CtrFightOptions;

static inline bool CtrMidfight_defersStylus(const CtrFightOptions* fight) {
    // The phases that defer stylus changes occupy one range.
    return (unsigned) fight->phase - MF_DATE <= MF_BATTLE - MF_DATE;
}

static inline void CtrMidfight_stylusView(CtrFightOptions* fight, int8_t* applied, bool capture) {
    int8_t old = *applied;
    if (!capture && CtrMidfight_defersStylus(fight)) *applied = fight->render.stylus;
    fight->render.stylus = old;
}

void CtrMidfight_finishStylus(int8_t mode);
extern CtrFightOptions CtrMidfight_active;
void CtrMidfight_beginFrame(struct Renderer*);
bool CtrMidfight_afterStep(struct Renderer*, bool borrowed);
void CtrMidfight_roomLoaded(struct Renderer*);
void CtrMidfight_roomLoadedLogged(struct Renderer*, bool firstRoom);
void CtrMidfight_open(CtrMenu*, PrintConsole*, CtrDisplaySettings*, CtrDisplayCaps);
CtrMenuAction CtrMidfight_update(CtrMenu*, u32);
void CtrMidfight_save(const CtrDisplaySettings*, const CtrDisplaySettings*, const char*, CtrDisplayCaps);
void CtrMidfight_endSession(struct Renderer*);
void CtrMidfight_optionsView(CtrFightOptions*, bool);
void CtrMidfight_screenChoice(CtrFightOptions*, bool);
void CtrMidfight_finishScreen(uint8_t);
bool CtrMidfight_splitShown(void);
void CtrMidfight_markRow(uint16_t*, int32_t, bool);
unsigned CtrMidfight_fpsRows(void);
void CtrMidfight_markSubpage(uint16_t*, unsigned);
void CtrMidfight_dialogueRefused(bool dialogueBottom, CtrMenu* menu);
void CtrMidfight_syncRefusal(bool dialogueBottom, CtrMenu* openMenu);

// Paint the 320 x 240 packed Options backing, before rows, previews and the final border copy.
void CtrOptmenu_frame565(uint16_t* fb);
#endif

// console must cover the whole bottom screen.
void CtrMenu_open(CtrMenu* menu, PrintConsole* console, const CtrDisplaySettings* settings, CtrDisplayCaps caps);
// down is this frame's newly pressed keys.
CtrMenuAction CtrMenu_update(CtrMenu* menu, u32 down);
void CtrMenu_close(CtrMenu* menu);

void CtrArgui_menuOpen(CtrMenu* menu, PrintConsole* console, const CtrDisplaySettings* settings, CtrDisplayCaps caps);
CtrMenuAction CtrArgui_menuUpdate(CtrMenu* menu, u32 down);
void CtrArgui_menuClose(CtrMenu* menu);
#ifdef CTRPORT_CTR_ARGUI_REDIRECT
#define CtrMenu_open CtrArgui_menuOpen
#define CtrMenu_update CtrArgui_menuUpdate
#define CtrMenu_close CtrArgui_menuClose
#endif

// libctru places C-stick directions four bits below the Circle Pad's directions.
// Keep Old 3DS and DELTARUNE's existing input/code unchanged.
#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_N3DS)
#define CTR_MENU_PAD_RIGHT (KEY_CPAD_RIGHT | KEY_CSTICK_RIGHT)
#define CTR_MENU_PAD_LEFT (KEY_CPAD_LEFT | KEY_CSTICK_LEFT)
#define CTR_MENU_PAD_UP (KEY_CPAD_UP | KEY_CSTICK_UP)
#define CTR_MENU_PAD_DOWN (KEY_CPAD_DOWN | KEY_CSTICK_DOWN)
#if defined(__arm__)
// Three ARM instructions, as in the old Circle Pad fold: retain the menu bodies' slots.
static inline __attribute__((always_inline)) u32 CtrMenu_fold(u32 down) {
    u32 folded;
    __asm__("orr %0, %1, %1, lsl #4\n\t"
            "and %0, %0, #0xf0000000\n\t"
            "orr %0, %1, %0, lsr #24"
            : "=&r" (folded) : "r" (down));
    return folded;
}
#define CTR_MENU_FOLD(down) CtrMenu_fold(down)
#else
#define CTR_MENU_FOLD(down) ((down) | ((((down) | ((down) << 4)) & 0xF0000000u) >> 24))
#endif
#else
#define CTR_MENU_PAD_RIGHT KEY_CPAD_RIGHT
#define CTR_MENU_PAD_LEFT KEY_CPAD_LEFT
#define CTR_MENU_PAD_UP KEY_CPAD_UP
#define CTR_MENU_PAD_DOWN KEY_CPAD_DOWN
#define CTR_MENU_FOLD(down) ((down) | (((down) >> 24) & 0xF0u))
#endif

// Whether the menu's close writes settings.ini. Shots builds' --ini opt_probe=3 (console rows, with the console's
// settings.ini left as it was) turns it off: main.c's save and the 3DS page's owed line both ask.
// Every other build: true, as a constant.
#ifdef CTRPORT_PLAYER_SHOTS
extern bool CtrOptmenu_probeNoSave;
#define CTR_MENU_SAVES (!CtrOptmenu_probeNoSave)
#else
#define CTR_MENU_SAVES true
#endif

#endif
