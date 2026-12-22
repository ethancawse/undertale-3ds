// The options menu's Controls page, in the menu's own
// look: every 3DS button a row whose value is what it does in the game (left or right, or A, step through the
// choices), then Layout (Default or B confirms; anything else shows Custom) and Back. It replaces ctr_menu.c's
// console-text page, which stays linked but unused (removing it would move main's code).
//
// - Buttons: Nothing, Confirm, Cancel, Menu, Up, Down, Left, Right. The D-pad, Circle Pad and C-stick: Move or
//   Nothing. Confirm is Z (Enter on START, as by default), Cancel X, Menu C; a saved Shift or Ctrl shows as Cancel
//   or Menu, which is what they do. ZL, ZR and the C-stick are grey on an Old 3DS (the cursor passes over them).
// - Layout: right or A step Default, B confirms, Custom, and left steps back; Custom is in the cycle once a custom map
//   has been seen, and comes back unchanged (ctlLayoutCycle). The main page's Controls row does the same on left or
//   right (it did nothing before), and A there opens this page.
// - UNDERTALE's Battle help row opens a read-only page. A or B there returns to that row; on the list, B or Back
//   returns to Options, its cursor on Controls. SELECT returns to the game from either view.
// - A change that would take the last Confirm, Cancel, Menu or Move (a pad on Move, or all four directions on
//   buttons) off the buttons this model has is refused, the help line saying why: no layout can
//   leave the game unplayable. A map already short of one (a New 3DS's on an Old) still takes every other change.
//
// Hooked with two call changes in ctr_optmenu.c (optActivate's Controls row calls CtrCtrlui_main, and optKeys hands
// the keys of a page other than its own to CtrCtrlui_update instead of the screens' menu), both functions keeping
// their slots. While the page is up, menu->page is MENU_PAGE_CONTROLS, so optmenu's flush copies the menu screen's
// spare buffer (where this page is drawn, as the legal pages are) to the shown one each frame; a press that changed
// something has the menu's sound (optKeysHeard), and optKeys marks the options page to be drawn again when it comes back.
// Drawn as optmenu's optCompose draws a page: the same frame, rows 14 px apart, label at x 24, value at x 148, the
// heart at x 11, the help line at y 221, yellow for the cursor's row and grey for one that can't change. Glyphs come
// from optmenu's table (CtrOptmenu_text). All code and constants in .text.ctrlui_late / .rodata.ctrlui_in_text and the
// state in .bss.ctrlui_late (late_reserve.ld, last), named outside .text.late.* so no catch-all line takes them.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctr_input_map.h"
#include "ctr_log.h"
#include "ctr_menu.h"
#ifdef CTRPORT_PLAYER_SHOTS
#include "log.h"
#endif

#if defined(__3DS__) && defined(__GNUC__)
#pragma GCC optimize("Os")
#endif
#define CTL_CODE __attribute__((noinline, section(".text.ctrlui_late")))
#define CTL_RO __attribute__((section(".rodata.ctrlui_in_text")))
#define CTL_BSS __attribute__((section(".bss.ctrlui_late")))

void CtrOptmenu_text(uint16_t* fb, int32_t x, int32_t y, const char* s, uint32_t col);
CtrMenuAction CtrCtrlui_main(CtrMenu* menu, int32_t dir);
CtrMenuAction CtrCtrlui_update(CtrMenu* menu, u32 down);
static void ctlDrawHeard(const CtrMenu* menu); // the sound, then ctlDraw: at the file's end
static void ctlLayoutCycle(CtrInputMap* map); // Layout's step, Custom kept: at the file's end

enum {
    CTL_LAYOUT = MAP_ROW_COUNT,
#ifdef ENABLE_WAD16
    CTL_BATTLE_HELP,
#endif
    CTL_BACK, CTL_ROWS
};
#define CTL_WHITE 0xFFFFu
#define CTL_YELLOW 0xFFE0u
#define CTL_GREY 0x8410u
#define CTL_RED 0xF800u

// NUL-separated: each row's label, each job's value, the layouts' values, the help lines.
static const char ctlLabels[] CTL_RO = "A\0B\0X\0Y\0L\0R\0ZL\0ZR\0START\0D-pad\0Circle Pad\0C-stick\0Layout\0"
#ifdef ENABLE_WAD16
                                      "Battle help\0"
#endif
                                      "Back";
static const char ctlJobs[] CTL_RO =
    "< Nothing >\0< Confirm >\0< Cancel >\0< Menu >\0< Up >\0< Down >\0< Left >\0< Right >\0< Move >";
static const char ctlLayouts[] CTL_RO = "< Default >\0< B confirms >\0< Custom >";
static const char ctlHelp[] CTL_RO = "Left or right: what this button does.\0Left or right: change the layout.    \0"
                                     "Back to the options.\0New 3DS only.\0Keep a Confirm, Cancel, Menu and Move.";
static const char ctlHeart[] CTL_RO = "\x01";
#ifdef ENABLE_WAD16
static const char ctlOpen[] CTL_RO = ">";
static const char ctlOpenHelp[] CTL_RO = "A or right: Read the battle controls.";
static const char ctlStylus[] CTL_RO = "Stylus";
static const char ctlTapMenus[] CTL_RO = "Menus and SOUL: Tap menus.";
static const char ctlDrag[] CTL_RO = "Drag anywhere to move the SOUL.";
static const char ctlStylusScope[] CTL_RO = "Menus: Tap menus only. Off: No stylus.";
static const char ctlBlue[] CTL_RO = "Blue SOUL";
static const char ctlBlueFlick[] CTL_RO = "With Menus and SOUL, flick the";
static const char ctlBlueJump[] CTL_RO = "stylus up to jump.";
static const char ctlYellow[] CTL_RO = "Yellow SOUL";
static const char ctlFireConfirm[] CTL_RO = "Press your Confirm button:";
static const char ctlFireLater[] CTL_RO = "Once you can move, press Confirm.";
static const char ctlFireRemap[] CTL_RO = "Map a button to Confirm to fire.";
static const char ctlFireStylus[] CTL_RO = "Menus and SOUL: L or R fires.";
static const char ctlFireTap[] CTL_RO = "Once you can move, tap to fire too.";
static const char ctlBackToList[] CTL_RO = "A or B: Back to Controls.";
#endif
#ifdef CTRPORT_PLAYER_SHOTS
static const char ctlLogDrawn[] CTL_RO = "ctrlui: page drawn off screen in %lu us\n";
#endif
// Each game key's job (ctlJobs' index), and each job's key (Confirm: Z; START's is Enter).
static const uint8_t ctlJob[GAME_KEY_COUNT] CTL_RO = { 0, 1, 2, 3, 1, 4, 5, 6, 7, 2, 3, 8 };
static const uint8_t ctlKey[8] CTL_RO = { GAME_KEY_NONE, GAME_KEY_Z, GAME_KEY_X, GAME_KEY_C,
                                          GAME_KEY_UP, GAME_KEY_DOWN, GAME_KEY_LEFT, GAME_KEY_RIGHT };
// CtrInputMap_defaults' map as a table: the header's inline helpers, emitted out of line here, would land in main's
// text (.text.CtrInputMap_*) and move it.
static const uint8_t ctlDefault[MAP_ROW_COUNT] CTL_RO = { GAME_KEY_Z, GAME_KEY_X, GAME_KEY_C, GAME_KEY_C, 0, 0, 0, 0,
                                                          GAME_KEY_ENTER, GAME_KEY_ARROWS, GAME_KEY_ARROWS, 0 };

#ifdef CTRPORT_PLAYER_SHOTS
// --ini opt_probe=2 (shots builds; optmenu's probe, which opens the menu at frame 300): six ups from the main page's
// first row reach Controls on every target (it is the sixth row from the end, and the cursor wraps), A opens this page,
// four downs reach L, right then left (Confirm, then back), B back, SELECT to the game, which then plays on. Each
// change is undone before the menu closes, so the console's settings.ini keeps what it had. Shots (kind 2) after
// each step; kind 3 after the close. {frames since the open (kind 3: the close), kind 1 key / 2 shot, key}.
typedef struct {
    uint16_t tick;
    uint8_t kind;
    uint8_t key;
} CtlStep;
const CtlStep CtrCtrlui_probe[] CTL_RO = {
    { 5, 2, 0x00 }, { 10, 1, 0x40 }, { 12, 1, 0x40 }, { 14, 1, 0x40 }, { 16, 1, 0x40 }, { 18, 1, 0x40 },
    { 20, 1, 0x40 }, { 22, 2, 0x00 }, { 24, 1, 0x01 }, { 26, 2, 0x00 }, { 28, 1, 0x80 }, { 30, 1, 0x80 },
    { 32, 1, 0x80 }, { 34, 1, 0x80 }, { 36, 2, 0x00 }, { 38, 1, 0x10 }, { 40, 2, 0x00 }, { 42, 1, 0x20 },
    { 44, 2, 0x00 }, { 46, 1, 0x02 }, { 48, 2, 0x00 }, { 50, 1, 0x04 }, { 20, 3, 0x00 }, { 120, 3, 0x00 },
};
const uint8_t CtrCtrlui_probeCount CTL_RO = sizeof(CtrCtrlui_probe) / sizeof(CtrCtrlui_probe[0]);
#endif

static struct {
    uint8_t row;  // the cursor
    bool isNew;   // a New 3DS (ZL, ZR and the C-stick there)
    bool refused; // the last change was refused: the help line says why
#ifdef ENABLE_WAD16
    bool battleHelp;
#endif
} ctl CTL_BSS;

// String i of NUL-separated strings.
CTL_CODE static const char* ctlNth(const char* s, uint32_t i) {
    for (; i != 0; i--) s += strlen(s) + 1;
    return s;
}

CTL_CODE static bool ctlGrey(uint32_t row) {
    return !ctl.isNew && (row == MAP_ROW_ZL || row == MAP_ROW_ZR || row == MAP_ROW_CSTICK);
}

// The jobs no usable button has, of Confirm (bit 1), Cancel (2), Menu (3) and Move (8: a pad on Move, or every
// direction, bits 4 to 7, on some button).
CTL_CODE static uint32_t ctlMissing(const uint8_t* k) {
    uint32_t have = 0;
    for (uint32_t r = 0; MAP_ROW_COUNT > r; r++) {
        if (!ctlGrey(r)) have |= 1u << (GAME_KEY_COUNT > k[r] ? ctlJob[k[r]] : 0u);
    }
    if ((have & 0xF0u) == 0xF0u) have |= 0x100u;
    return ~have & 0x10Eu;
}

// 0 Default, 1 B confirms (A and B swapped), 2 Custom: as the main page's Controls row reads it.
CTL_CODE static uint32_t ctlLayout(const CtrInputMap* map) {
    const uint8_t* k = map->keys;
    if (memcmp(k + 2, ctlDefault + 2, MAP_ROW_COUNT - 2) != 0) return 2u;
    if (k[0] == GAME_KEY_Z && k[1] == GAME_KEY_X) return 0;
    return k[0] == GAME_KEY_X && k[1] == GAME_KEY_Z ? 1u : 2u;
}

// Default to B confirms, anything else to Default. (ctlLayoutCycle's two moves.)
CTL_CODE static void ctlLayoutStep(CtrInputMap* map) {
    bool swap = ctlLayout(map) == 0;
    const uint8_t* from = ctlDefault;
    __asm__("" : "+r"(from)); // else GCC copies the table's bytes into a constant of its own, in main's .rodata
    memcpy(map->keys, from, MAP_ROW_COUNT);
    if (swap) {
        map->keys[MAP_ROW_A] = GAME_KEY_X;
        map->keys[MAP_ROW_B] = GAME_KEY_Z;
    }
}

// A button's next job (dir >= 0) or previous one; a pad's Move or Nothing.
CTL_CODE static void ctlStep(CtrInputMap* map, uint32_t row, int32_t dir) {
    uint32_t key = map->keys[row], job = GAME_KEY_COUNT > key ? ctlJob[key] : 0u;
    if (CtrInputMap_isDirectional((CtrMapRow) row)) {
        map->keys[row] = job == 8u ? GAME_KEY_NONE : GAME_KEY_ARROWS;
        return;
    }
    job = (job + (dir < 0 ? 7u : 1u)) & 7u;
    map->keys[row] = job == 1u && row == MAP_ROW_START ? GAME_KEY_ENTER : ctlKey[job];
}

#ifdef ENABLE_WAD16
CTL_CODE static void ctlDrawBattleHelp(uint16_t* fb, const CtrInputMap* map) {
    CtrOptmenu_text(fb, 24, 8, ctlNth(ctlLabels, CTL_BATTLE_HELP), CTL_YELLOW);
    CtrOptmenu_text(fb, 24, 36, ctlStylus, CTL_YELLOW);
    CtrOptmenu_text(fb, 24, 50, ctlTapMenus, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 64, ctlDrag, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 78, ctlStylusScope, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 99, ctlBlue, CTL_YELLOW);
    CtrOptmenu_text(fb, 24, 113, ctlBlueFlick, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 127, ctlBlueJump, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 148, ctlYellow, CTL_YELLOW);
    // The first lesson fires on the game's Z key only. Enter confirms in ordinary play, but not there.
    const char* fire = ctlFireRemap;
    for (uint32_t row = 0; row <= MAP_ROW_START; row++) {
        if (ctlGrey(row)) continue;
        if (map->keys[row] == GAME_KEY_Z) {
            fire = ctlFireConfirm;
            CtrOptmenu_text(fb, 24 + 7 * sizeof(ctlFireConfirm), 162, ctlNth(ctlLabels, row), CTL_WHITE);
            break;
        }
        if (map->keys[row] == GAME_KEY_ENTER) fire = ctlFireLater;
    }
    CtrOptmenu_text(fb, 24, 162, fire, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 176, ctlFireStylus, CTL_WHITE);
    CtrOptmenu_text(fb, 24, 190, ctlFireTap, CTL_WHITE);
    CtrOptmenu_text(fb, 11, 204, ctlHeart, CTL_RED); // the list's Back row
    CtrOptmenu_text(fb, 24, 204, ctlNth(ctlLabels, CTL_BACK), CTL_YELLOW);
    CtrOptmenu_text(fb, 12, 221, ctlBackToList, CTL_WHITE);
}
#endif

CTL_CODE static void ctlDrawList(const CtrMenu* menu, uint16_t* fb) {
    const uint8_t* keys = menu->settings.controls.keys;
    for (uint32_t i = 0; CTL_ROWS > i; i++) {
#ifdef ENABLE_WAD16
        int32_t y = 8 + 14 * (int32_t) i; // every row on the map's 14 px pitch: 12 px glyphs with a gap between lines
#else
        int32_t y = MAP_ROW_COUNT > i ? 8 + 14 * (int32_t) i : (i == CTL_LAYOUT ? 182 : 196);
#endif
        const char* value;
        const char* help;
        bool grey = MAP_ROW_COUNT > i && ctlGrey(i);
        if (grey) value = help = ctlNth(ctlHelp, 3);
        else if (MAP_ROW_COUNT > i) {
            value = ctlNth(ctlJobs, GAME_KEY_COUNT > keys[i] ? ctlJob[keys[i]] : 0u);
            help = ctlHelp;
        } else if (i == CTL_LAYOUT) {
            value = ctlNth(ctlLayouts, ctlLayout(&menu->settings.controls));
            help = ctlNth(ctlHelp, 1);
#ifdef ENABLE_WAD16
        } else if (i == CTL_BATTLE_HELP) {
            value = ctlOpen;
            help = ctlOpenHelp;
#endif
        } else {
            value = ctlHeart + 1; // ""
            help = ctlNth(ctlHelp, 2);
        }
        uint32_t col = grey ? CTL_GREY : (i == ctl.row ? CTL_YELLOW : CTL_WHITE);
        CtrOptmenu_text(fb, 24, y, ctlNth(ctlLabels, i), col);
        CtrOptmenu_text(fb, 148, y, value, col);
        if (i == ctl.row) {
            CtrOptmenu_text(fb, 11, y, ctlHeart, CTL_RED);
            CtrOptmenu_text(fb, 12, 221, ctl.refused ? ctlNth(ctlHelp, 4) : help, CTL_WHITE);
        }
    }
}

// Draw into the menu screen's spare 320 x 240 RGB565 buffer (column-major, bottom row first).
CTL_CODE static void ctlDraw(const CtrMenu* menu) {
#ifdef CTRPORT_PLAYER_SHOTS
    uint64_t t0 = svcGetSystemTick();
#endif
    uint16_t* fb = (uint16_t*) menu->console->frameBuffer;
#ifdef ENABLE_WAD16
    const uint16_t border = 0xFFFFu;
    const uint32_t divider = 239u - 218u; // below Back (y 204-215), with the same footer baseline
#else
    const uint16_t border = 0x9D18u;
    const uint32_t divider = 25u;
#endif
    uint16_t* p = fb;
    for (uint32_t x = 0; 320u > x; x++) {
        for (uint32_t y = 0; 240u > y; y++) *p++ = (x - 2u >= 316u || y - 2u >= 236u || y == divider) ? border : 0u;
    }
#ifdef ENABLE_WAD16
    if (ctl.battleHelp) ctlDrawBattleHelp(fb, &menu->settings.controls);
    else
#endif
        ctlDrawList(menu, fb);
#ifdef CTRPORT_PLAYER_SHOTS
    logInfo(ctlLogDrawn, (unsigned long) ((svcGetSystemTick() - t0) / 268u));
#endif
}

// The main page's Controls row (optActivate): A (dir 0) opens the page, left or right switch the layout.
CTL_CODE CtrMenuAction CtrCtrlui_main(CtrMenu* menu, int32_t dir) {
    if (dir != 0) {
        ctlLayoutCycle(&menu->settings.controls);
        menu->edited = true;
        return MENU_ACTION_CHANGED;
    }
    APT_CheckNew3DS(&ctl.isNew);
    ctl.row = 0;
    ctl.refused = false;
#ifdef ENABLE_WAD16
    ctl.battleHelp = false;
#endif
    menu->page = MENU_PAGE_CONTROLS;
    ctlDrawHeard(menu);
    return MENU_ACTION_NONE;
}

// The menu's keys while the page is up (optKeys, for any page but its own; down is never 0 here).
CTL_CODE CtrMenuAction CtrCtrlui_update(CtrMenu* menu, u32 down) {
    if (menu->page != MENU_PAGE_CONTROLS) return CtrMenu_update(menu, down); // the screens' menu, as before
    if (down & KEY_SELECT) return MENU_ACTION_RESUME;
    u32 folded = CTR_MENU_FOLD(down); // the Circle Pad and C-stick as the D-pad, as in optKeys
#ifdef ENABLE_WAD16
    if (ctl.battleHelp) {
        if ((down & KEY_B) || ((down & KEY_A) && !(folded & 0xF0u))) {
            ctl.battleHelp = false;
            ctlDrawHeard(menu);
        }
        return MENU_ACTION_NONE;
    }
#endif
    ctl.refused = false;
    if (down & KEY_B) {
        menu->page = MENU_PAGE_OPTIONS; // optmenu draws its page this frame (optKeys marked it)
        return MENU_ACTION_NONE;
    }
    uint32_t i = ctl.row;
    if (folded & (KEY_DUP | KEY_DDOWN)) {
        do {
            if (folded & KEY_DUP) i = i == 0 ? CTL_ROWS - 1u : i - 1u;
            else i = i + 1u == CTL_ROWS ? 0u : i + 1u;
        } while (MAP_ROW_COUNT > i && ctlGrey(i));
        ctl.row = (uint8_t) i;
        ctlDrawHeard(menu);
        return MENU_ACTION_NONE;
    }
    int32_t dir = (folded & KEY_DRIGHT) ? 1 : ((folded & KEY_DLEFT) ? -1 : 0);
    if (dir == 0 && !(down & KEY_A)) return MENU_ACTION_NONE;
#ifdef ENABLE_WAD16
    if (i == CTL_BATTLE_HELP) {
        if (dir >= 0) {
            ctl.battleHelp = true;
            ctlDrawHeard(menu);
        }
        return MENU_ACTION_NONE;
    }
#endif
    if (i == CTL_BACK) {
        if (dir == 0) menu->page = MENU_PAGE_OPTIONS;
        return MENU_ACTION_NONE;
    }
    if (MAP_ROW_COUNT > i && ctlGrey(i)) return MENU_ACTION_NONE;
    uint8_t* keys = menu->settings.controls.keys;
    if (i == CTL_LAYOUT) ctlLayoutCycle(&menu->settings.controls);
    else {
        uint32_t was = ctlMissing(keys), old = keys[i];
        ctlStep(&menu->settings.controls, i, dir);
        if (ctlMissing(keys) & ~was) {
            keys[i] = (uint8_t) old; // refused, as optmenu refuses a grey row's change: no sound, no change
            ctl.refused = true;
            ctlDrawHeard(menu);
            return MENU_ACTION_NONE;
        }
    }
    menu->edited = true;
    ctlDrawHeard(menu);
    return MENU_ACTION_CHANGED;
}

// ctr_screens.c's open (__wrap_CtrMenu_open) ends here instead of in its showOptions, which cleared the menu's
// console (libctru's consoleClear prints all 1,200 cells as spaces) and printed the screens' own options page (about
// 900 characters) into the spare buffer, which optmenu's page then covered whole: never shown, and about 30 ms of the
// open's frame on an Old 3DS. What showOptions also did stays: the options page, and stdout on the
// menu's console. (Nothing prints there before clearing it: the legal summary and the close clear it first.)
// Its own section, which late_reserve.ld places after the Controls page's code and constants, so neither moves.
//
__attribute__((noinline, section(".text.ctrlui_open"))) void CtrCtrlui_openPage(CtrMenu* menu) {
    menu->page = MENU_PAGE_OPTIONS;
    CtrLog_beginConsole();
    consoleSelect(menu->console);
    CtrLog_endConsole();
}

// Calls retargeted, so that their functions keep their sizes: every draw here but a refusal's follows a change (a new
// row, value, layout or the page itself), and the sound comes before it.
void CtrOptmenu_pressSound(void);
__attribute__((noinline, section(".text_menupress"))) static void ctlDrawHeard(const CtrMenu* menu) {
    if (!ctl.refused) CtrOptmenu_pressSound();
    ctlDraw(menu);
}

// Held Up or Down has a row to go to (optHoldTick): the list's end stops a hold, without a wrap.
bool CtrCtrlui_holdMoves(u32 key);
__attribute__((noinline, section(".text_menuhold"))) bool CtrCtrlui_holdMoves(u32 key) {
#ifdef ENABLE_WAD16
    // optmenu also uses the down boundary to recognize an A press on Back as a silent exit.
    if (ctl.battleHelp) return false;
#endif
    return ctl.row != (key == KEY_DUP ? 0u : CTL_ROWS - 1u);
}

// Layout's step (works as Smoothing's does): left or right on Custom used to make it
// Default, and the custom map was gone. Custom now stays in the cycle Default, B confirms, Custom and comes back byte
// for byte. The map is kept here from the moment Layout leaves it, for as long as the game runs: settings.ini holds
// only the map in use, so one left behind on Default or B confirms doesn't outlive a restart. Without a custom map the
// cycle is the two presets, as before. Reached by two retargeted calls, so that neither caller moves.
#if defined(__3DS__) && defined(__GNUC__)
#define CTL_CUSTOM __attribute__((section(".bss.menupress_late")))
#else
#define CTL_CUSTOM
#endif
bool CtrOptmenu_pressLeft(void);
static struct { uint8_t keys[MAP_ROW_COUNT]; bool have; } ctlCustom CTL_CUSTOM;
__attribute__((noinline, section(".text_menupress"))) static void ctlLayoutCycle(CtrInputMap* map) {
    uint32_t now = ctlLayout(map);
    if (now == 2u) {
        memcpy(ctlCustom.keys, map->keys, MAP_ROW_COUNT);
        ctlCustom.have = true;
    }
    uint32_t count = ctlCustom.have ? 3u : 2u;
    uint32_t next = now + (CtrOptmenu_pressLeft() ? count - 1u : 1u);
    if (next >= count) next -= count;
    if (next == 2u) {
        memcpy(map->keys, ctlCustom.keys, MAP_ROW_COUNT);
        return;
    }
    if (next == 1u && now != 0u) ctlLayoutStep(map); // Custom to B confirms goes by way of Default
    ctlLayoutStep(map);
}

#ifdef ENABLE_WAD16
#include "ctr_bottomrgb8.h"

// Bulk clear only a full-height window at (1,1) with a blank black space glyph.
// The stock painter writes 16-bit pixels (up to 50 columns); the RGB8 callback
// paints 24-bit pixels only on the shown Bottom console (up to 40 columns).
// Painting those 1200 cells separately can show a partly cleared page at refresh.
__attribute__((always_inline)) static inline unsigned optbugsFastClear(const PrintConsole* c) {
    if (c->flags != 0 || c->bg != 0 || c->frameBuffer == NULL || c->font.gfx == NULL ||
        c->font.asciiOffset != 0 || c->font.numChars <= ' ' || c->windowX != 1 || c->windowY != 1 ||
        c->windowHeight != 30) return 0;
    for (int i = 0; i < 8; i++) if (c->font.gfx[' ' * 8 + i] != 0) return 0;
    unsigned lastColumn = (unsigned)c->windowWidth - 1u;
    if (c->PrintChar == NULL) return lastColumn < 50u ? 2u : 0u;
    return lastColumn < 40u && CtrRgb8_consolePaints(c) ? 3u : 0u;
}

__attribute__((noinline, section(".text_optbugs")))
void CtrOptbugs_closeMenu(CtrMenu* menu) {
    if (!menu->open) return;
    menu->open = false;
    CtrLog_beginConsole();
    PrintConsole* c = menu->console;
    consoleSelect(c);
    unsigned bytes = optbugsFastClear(c);
    if (bytes != 0) {
        memset(c->frameBuffer, 0, (size_t)c->windowWidth * 8u * 240u * bytes);
        c->cursorX = 1;
        c->cursorY = 1;
        gfxFlushBuffers();
    } else {
        consoleClear();
    }
    CtrLog_endConsole();
}

// Availability is independent of the saved choice. Preserve its value so a
// corrected build can use it, and explain why a refused pack cannot apply it.
typedef struct {
    const char* label;
    const char* value;
    const char* help;
    bool dis;
} OptbugsRow;
static const char optbugsNoCrisp[] __attribute__((section(".rodata_optbugs"))) = "Crisp data unavailable. See README.";
static const char optbugsNoOption[] __attribute__((section(".rodata_optbugs"))) = "Unavailable";
static const char optbugsNoPreview[] __attribute__((section(".rodata_optbugs"))) = "Preview unavailable.";
uint32_t CtrOptbugs_smoothingCaps(void);
void CtrOptbugs_smoothOriginal(uint32_t part, OptbugsRow* row);
void CtrOptbugs_previewOriginal(uint16_t* fb, uint32_t part);
const uint16_t* CtrSmooth_preview(uint32_t part, uint32_t crisp, uint32_t* w, uint32_t* h);
void CtrOptbugs_text(uint16_t* fb, int32_t x, int32_t y, const char* text, uint32_t colour) __asm__("CtrOptmenu_text");

__attribute__((noinline, section(".text_optbugs")))
void CtrOptbugs_smoothRow(uint32_t part, OptbugsRow* row) {
    CtrOptbugs_smoothOriginal(part, row);
    if (part < 4u && (CtrOptbugs_smoothingCaps() & (1u << part)) == 0) {
        row->value = optbugsNoOption;
        row->help = optbugsNoCrisp;
        row->dis = true;
    }
}

__attribute__((noinline, section(".text_optbugs")))
void CtrOptbugs_preview(uint16_t* fb, uint32_t part) {
    CtrOptbugs_previewOriginal(fb, part);
    for (uint32_t crisp = 0; crisp < 2u; crisp++) {
        uint32_t w = 0, h = 0;
        if (CtrSmooth_preview(part, crisp, &w, &h) == NULL || w == 0 || h == 0 || w > 140u || h > 99u) {
            // Fit each notice inside its own panel, above the existing caption.
            CtrOptbugs_text(fb, crisp != 0 ? 165 : 16, 174, optbugsNoPreview, 0xFFE0u);
        }
    }
}
#endif
