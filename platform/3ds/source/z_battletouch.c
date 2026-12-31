// battletouch (UNDERTALE): play a battle's menus with the stylus on the bottom screen.
// The stylus only ever sends game keys a player could press, merged with
// the buttons' keys before the game sees them (CtrInput_take's wrap), plus one write: the menu cursor the arrows
// would have left, with the arrows' move sound. It covers buttons, menu rows and Z on any text or the FIGHT bar. With
// Menus and SOUL, in a defence the red and blue SOULs follow the pen through held arrows, the green SOUL's shield
// turns to the pen's side, and the purple SOUL takes the pen's line and follows it along.
//
// Off (the default) costs one load and one compare a frame. All code and constants are late: names outside
// .text.late.* (late_reserve.ld appends them). The first slot (.text.battletouch_late, .rodata.battletouch_in_text)
// keeps its original bytes: everything added since is in .text_battletouch2 and
// .rodata_battletouch2, appended at the end of late text, and the slot's CtrInput_take wrap is a branch there, padded
// to its old size, so no later late symbol moves. New code goes in the appended sections. The settings are in the paid
// data reserve; the stylus state and the names' ids come from the heap the first frame the stylus is on (no new BSS).
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include <3ds.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ctr_battlesplit.h" // CTR_BATTLE_LAYOUT_* (battletouch18)
#include "ctr_battletouch.h"
#include "ctr_argui_state.h"
#include "ctr_bottom_paint.h"
#include "ctr_bottomrgb8.h"
#include "ctr_bottom_view.h"
#include "ctr_exit_log_state.h" // the log file, for btTapHoldSay
#include "ctr_frame_pacer.h"
#include "ctr_input.h"
#include "ctr_input_map.h"
#include "ctr_layout.h"
#include "ctr_menu.h"
#include "ctr_place.h"
#include "ctr_wrap_chain.h"
#include "data_win.h"
#include "gml_array.h"
#include "instance.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#include "z_composestep.h" // COMPOSE_OR_TOUCH_WAITS: a declared hold's stylus wait (CTRPORT_M0B; no tokens without)
#define TOUCH_INLINE __attribute__((always_inline))
#include "ctr_touch_core.h"

#define BT_CODE __attribute__((noinline, section(".text.battletouch_late")))
#define BT_RO __attribute__((section(".rodata.battletouch_in_text")))
#define BT_STATE __attribute__((section(".data_battletouch")))
// The engine headers' static inline helpers inlined here: kept out of line, each would be a second local
// definition of a name the base already has (check_layout), as snowkick found.
#define BT_FLAT __attribute__((noinline, flatten, section(".text.battletouch_late")))
// The appended sections (after the first slot; see the top).
#define BT_CODE2 __attribute__((noinline, section(".text_battletouch2")))
#define BT_RO2 __attribute__((section(".rodata_battletouch2")))
#define BT_FLAT2 __attribute__((noinline, flatten, section(".text_battletouch2")))
#define BT_ORIGINAL_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_touchorig")))
#define BT_ORIGINAL_RO __attribute__((section(".rodata_touchorig")))
#define BT_ORIGINAL_BSS __attribute__((section(".bss_touchorig,\"aw\",%nobits @")))
// The options rows, and later new code: a third pair, appended at the end of late text, so the
// sections before it keep their size.
#define BT_CODE3 __attribute__((noinline, section(".text_battletouch3")))
#define BT_RO3 __attribute__((section(".rodata_battletouch3")))
// The menus, the pen's scope and the tap on typing text: a fourth pair, after the third, and a fifth for later code.
#define BT_CODE4 __attribute__((noinline, section(".text_battletouch4")))
#define BT_RO4 __attribute__((section(".rodata_battletouch4")))
#define BT_CODE5 __attribute__((noinline, section(".text_battletouch5")))
#define BT_RO5 __attribute__((section(".rodata_battletouch5")))

_Static_assert(TOUCH_KEY_Z == 1u << GAME_KEY_Z && TOUCH_KEY_X == 1u << GAME_KEY_X && TOUCH_KEY_ENTER == 1u << GAME_KEY_ENTER
               && TOUCH_KEY_UP == 1u << GAME_KEY_UP && TOUCH_KEY_DOWN == 1u << GAME_KEY_DOWN
               && TOUCH_KEY_LEFT == 1u << GAME_KEY_LEFT && TOUCH_KEY_RIGHT == 1u << GAME_KEY_RIGHT
               && TOUCH_KEY_SHIFT == 1u << GAME_KEY_SHIFT, "ctr_touch_core.h's keys are CtrGameKey bits");
_Static_assert(sizeof(TouchEdges) == sizeof(CtrInputEdges), "TouchEdges is CtrInputEdges' layout");

CtrInputEdges __real_CtrInput_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                   CtrInputStats* stats);
CtrInputEdges __wrap_CtrInput_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                   CtrInputStats* stats);
void __real_benchfidLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
void __wrap_benchfidLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
bool __real_benchfidOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
bool __wrap_benchfidOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
void __real_CtrDisplay_save(const CtrDisplaySettings* settings, const char* path);
void __wrap_CtrDisplay_save(const CtrDisplaySettings* settings, const char* path);
void Battletouch_loadHint(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps); // the hint (file end)
// The hinge rows' links (z_battlesplit.c's end, ctr_wrap_chain.h): the read's calls the hint's, the save's the display's.
void CtrBattlesplit_hingeLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
void CtrBattlesplit_hingeSave(const CtrDisplaySettings* settings, const char* path);
// --ini touch_hint (the stylus hint, file end), then the settings' other keys (__real_benchfidOverride).
bool Battletouch_hintOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
void CtrOptmenu_text(uint16_t* fb, int32_t x, int32_t y, const char* s, uint32_t col);
void CtrOptmenu_pressSound(void);
int32_t CtrBattlesplit_setting(void);
void CtrBattlesplit_setSetting(int32_t value);
extern bool CtrScreens_onBottom;
extern uint8_t CtrScreens_game;

// ===[ Names: the game's variables and objects, found by name once per data file ]===

enum { G_BMENUNO, G_BMENUCOORD, G_MNFIGHT, G_MYFIGHT, G_IDEALBORDER, G_MONSTER, G_CHOICES, G_ITEM, G_MERCY, G_LANGUAGE,
       G_SP, S_ACTIVE, S_HALT, S_MOVEMENT, S_CONFUSE, V_N };
enum { O_BC, O_WRITER, O_FIGHTBT, O_TALKBT, O_ITEMBT, O_SPAREBT, O_HEART, O_N };
// V_N names (globals then instance variables), then O_N object names; each ends with a 0.
static const char btNameList[] BT_RO =
    "bmenuno\0bmenucoord\0mnfight\0myfight\0idealborder\0monster\0choices\0item\0mercy\0language\0sp\0"
    "active\0halt\0movement\0confuse\0"
    "obj_battlecontroller\0OBJ_WRITER\0obj_fightbt\0obj_talkbt\0obj_itembt\0obj_sparebt\0obj_heart\0";
static const char btKeyFmt[] BT_RO = " %63[^= ] = %d";
static const char btKey[] BT_RO = "battle_touch";
static const char btSaveFmt[] BT_RO = "battle_touch = %d\n";
static const char btModeR[] BT_RO = "r";
static const char btAppend[] BT_RO = "a";
static const char btJa[] BT_RO = "ja";
static const char btSnd[] BT_RO = "audio_play_sound";
static const char btNoNames[] BT_RO = "Stylus: battle variables not found (%d); the stylus stays off in battles\n";

#define BT_SND_MOVE 115 // the arrows' move sound: the literal the battle controller's arrow events play

// The names' ids, on the heap from the first frame the stylus is on (Old's late data reserve is spent).
typedef struct {
    DataWin* namesFor;       // the data file the ids below are for
    int32_t id[V_N];         // variable ids (globals: INSTANCE_GLOBAL entries, the rest INSTANCE_SELF)
    int32_t obj[O_N];
    bool named;              // every name found
} BtNames;

// Names added after the first slot: their own list and fields after BtNames, so the slot's code keeps its offsets.
// X_N instance variables (purple's), then P_N objects.
enum { X_TYPE, X_YNO, X_YAMT, X_YZERO, X_YSPACE, X_YOFF, X_MOVING, X_SHOT, X_N };
enum { P_SHIELD, P_PURPLE, P_N };
static const char btNameList2[] BT_RO2 = "type\0yno\0yamt\0yzero\0yspace\0yoff\0moving\0shot\0obj_spearblocker\0obj_purpleheart\0";
typedef struct {
    BtNames base;            // the slot's names (bt.names points here)
    int32_t id2[X_N];        // INSTANCE_SELF variable ids
    int32_t obj2[P_N];
} BtNamesX;
#define BTX ((BtNamesX*) bt.names)

typedef struct {
    Runner* runner;          // from the Runner_step chain, for the next frame's input sample
    BtNames* names;          // nullptr until the stylus is first on
    int8_t fileValue;        // battle_touch in settings.ini when it was last read, -1: no line
    int8_t given;            // --ini battle_touch, -1: none
    int8_t menuValue;        // the options menu's choice this run, -1: not changed (step 2b)
    uint8_t hintSeen;        // this session's stylus hint (in the padding before live): BT_HS_*
    struct BtLive* live;     // the stylus's own state, from the heap at first use (The merge)
#ifdef CTRPORT_TOUCH_TEST
    bool scriptRead, battleSeen;
    uint16_t lines, next;
    uint32_t frame;          // frames since the battle controller first existed
    bool pen;
    uint32_t keys;           // the scripted buttons held ("key" lines), in the touch core's key bits
    uint32_t lastId;         // the menu id last logged
    uint32_t lastHeld;       // the merged held keys last logged
#endif
} Battletouch;
static Battletouch bt BT_STATE = {.fileValue = -1, .given = -1, .menuValue = -1};

// ===[ Settings: battle_touch = 0 (Off) | 1 (Menus) | 2 (Menus and SOUL) ]===

// 0: another line; 1: ours (into *value); -1: ours with a bad value.
static BT_CODE int btLine(const char* line, int8_t* value) {
    char key[64];
    int v;
    if (sscanf(line, btKeyFmt, key, &v) != 2 || strcmp(key, btKey) != 0) return 0;
    if (0 > v || v > 2) return -1;
    *value = (int8_t) v;
    return 1;
}

// screens' settings read (at boot, and again just before every save rewrites the file): the file's line.
BT_CODE void __wrap_benchfidLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    CTR_BENCHFIDLOAD_AFTER_BATTLETOUCH(settings, path, caps);
    int8_t value = -1;
    FILE* f = fopen(path, btModeR);
    if (f != nullptr) {
        char line[128];
        while (fgets(line, sizeof(line), f) != nullptr) btLine(line, &value);
        fclose(f);
    }
    bt.fileValue = value;
}

// --ini battle_touch=N: this run only (a save never writes it).
BT_CODE bool __wrap_benchfidOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    int8_t value = -1;
    int kind = btLine(line, &value);
    if (kind == 0) return Battletouch_hintOverride(settings, line, caps);
    if (kind > 0) bt.given = value;
    return kind > 0;
}

// The display's rewrite of settings.ini keeps only its own keys: battle_touch goes back as the menu set it this run,
// else as the file had it (none if it had none, so a file that never had the line still has none).
BT_CODE void __wrap_CtrDisplay_save(const CtrDisplaySettings* settings, const char* path) {
    int8_t value = bt.menuValue >= 0 ? bt.menuValue : bt.fileValue;
    CTR_DISPLAYSAVE_AFTER_BATTLETOUCH(settings, path);
    if (0 > value) return;
    FILE* f = fopen(path, btAppend);
    if (f != nullptr) {
        fprintf(f, btSaveFmt, (int) value);
        fclose(f);
    }
}

// The setting in effect: the menu's, --ini's, else the file's (Off without one). A test run reads the file too: the
// stylus does nothing until the screen is touched, and Azahar runs have no --ini.
static BT_CODE int32_t btMode(void) {
    if (bt.menuValue >= 0) return bt.menuValue;
    if (bt.given >= 0) return bt.given;
    return 0 > bt.fileValue ? 0 : bt.fileValue;
}

// For battlesplit (ctr_battletouch.h): the setting in effect.
BT_CODE int32_t CtrBattletouch_mode(void) {
    return btMode();
}

// ===[ The game's state ]===

// The Runner_step chain: inputlate -> here -> swkbd -> real. Keeps the runner for the next frame's input sample,
// which comes before this frame's step.
BT_CODE void Battletouch_step(Runner* runner) {
    bt.runner = runner;
    CTR_STEP_AFTER_BATTLETOUCH(runner);
}

static BT_CODE bool btNames_find(DataWin* dw) {
    const char* name = btNameList;
    for (int32_t k = 0; V_N + O_N > k; k++, name += strlen(name) + 1) {
        int32_t found = -1;
        if (V_N > k) {
            int32_t want = S_ACTIVE > k ? INSTANCE_GLOBAL : INSTANCE_SELF;
            for (uint32_t i = 0; dw->vari.variableCount > i; i++) {
                Variable* v = &dw->vari.variables[i];
                if (v->instanceType != want || v->name == nullptr || strcmp(v->name, name) != 0) continue;
                if (0 > v->varID || (found >= 0 && found != v->varID)) return false;
                found = v->varID;
            }
            bt.names->id[k] = found;
        } else {
            for (uint32_t i = 0; dw->objt.count > i; i++) {
                if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, name) == 0) {
                    found = (int32_t) i;
                    break;
                }
            }
            bt.names->obj[k - V_N] = found;
        }
        if (0 > found) {
            logInfo(btNoNames, (int) k);
            return false;
        }
    }
    return true;
}

// The first live instance of an object, or nullptr.
static BT_CODE Instance* btFirst(Runner* runner, int32_t obj) {
    if (runner->instancesByObject == nullptr) return nullptr;
    Instance** list = runner->instancesByObject[obj];
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        if (!list[i]->destroyed && list[i]->active) return list[i];
    }
    return nullptr;
}

// A number's whole part (toward zero), doubled first when twice (bmenuno's 3.5); fallback when it isn't a number.
static BT_CODE int32_t btInt(const RValue* v, int32_t fallback, int32_t twice) {
    if (v == nullptr) return fallback;
    int32_t times = 1 + twice;
    switch (v->type) {
        case RVALUE_REAL: return (int32_t) (v->real * (GMLReal) times);
        case RVALUE_INT32: case RVALUE_BOOL: return v->int32 * times;
#ifndef NO_RVALUE_INT64
        case RVALUE_INT64: return (int32_t) v->int64 * times;
#endif
        default: return fallback;
    }
}

// A global's slot (nullptr: not set yet).
static BT_FLAT RValue* btGlobal(VMContext* ctx, int32_t k) {
    return IntRValueHashMap_findSlot(&ctx->globalScopeInstance->selfVars, bt.names->id[k]);
}

static inline __attribute__((always_inline)) int32_t btOnce(void) {
    int32_t twice = 0;
#if defined(__3DS__) && !defined(CTRPORT_PEN_LOG)
    // Keep the frozen reader's calls to the three-argument conversion.
    __asm__("" : "+r"(twice));
#endif
    return twice;
}

// global name (index < 0) or global name[index], as btInt reads it.
static BT_FLAT int32_t btGet(VMContext* ctx, int32_t k, int32_t index, int32_t fallback) {
    RValue* slot = btGlobal(ctx, k);
    if (slot == nullptr || 0 > index) return btInt(slot, fallback, btOnce());
    RValue v = GMLArray_getOnArrayRef(slot, index);
    return btInt(&v, fallback, btOnce());
}

#ifdef __3DS__
int32_t CtrBattletouch_originalPhase(Runner* runner);
BT_ORIGINAL_CODE
int32_t CtrBattletouch_originalPhase(Runner* runner) {
    VMContext* vm = runner->vmContext;
    if (bt.names == nullptr || !bt.names->named || vm == nullptr || vm->globalScopeInstance == nullptr) return -1;
    return btInt(btGlobal(vm, G_MNFIGHT), -1, false);
}
#endif

static BT_FLAT int32_t btSelf(Instance* inst, int32_t k, int32_t fallback) {
    return btInt(IntRValueHashMap_findSlot(&inst->selfVars, bt.names->id[k]), fallback, false);
}

#define BT_RECT(x0, y0, x1, y1) ((TouchRect) {(int16_t) (x0), (int16_t) (y0), (int16_t) (x1), (int16_t) (y1)})

// A number times 16, rounded (0 when it isn't a number).
static BT_CODE int32_t btSixteenths(const RValue* v) {
    if (v == nullptr) return 0;
    if (v->type == RVALUE_REAL) return (int32_t) (v->real * 16.0 + (v->real < 0 ? -0.5 : 0.5));
    return btInt(v, 0, false) * 16;
}

// The first slot's SOUL reader (the red SOUL only), kept byte for byte; btRead_soul2 below replaces its
// answer every frame (Battletouch_take2).
static BT_CODE void btRead_soul(Runner* runner, TouchMenu* m) {
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    DataWin* dw = runner->dataWin;
    if (h == nullptr || h->objectIndex != bt.names->obj[O_HEART] || 0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count)
        return;
    if (btSelf(h, S_MOVEMENT, 0) != 1 || btSelf(h, S_CONFUSE, 0) != 0) return;
    Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    // The centre: the sprite's box as the game draws it (origin, size, scale).
    float cx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
    float cy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    m->soul = TOUCH_SOUL_RED;
    m->soulX = (int32_t) (cx * 16.0f);
    m->soulY = (int32_t) (cy * 16.0f);
    m->soulStep = btSixteenths(btGlobal(runner->vmContext, G_SP));
}

// The game's menu as the last Step left it, into *m; the cursor's bmenucoord index into *slot (-1: none).
static BT_CODE void btRead_menu(Runner* runner, TouchMenu* m, int32_t* slot) {
    VMContext* ctx = runner->vmContext;
    *m = (TouchMenu) {0};
    *slot = -1;
    Instance* bc = btFirst(runner, bt.names->obj[O_BC]);
    if (bc == nullptr || ctx->globalScopeInstance == nullptr) return; // not a battle: OFF
    int32_t menu2 = btInt(btGlobal(ctx, G_BMENUNO), -2, true); // bmenuno times 2 (ITEM's page 2 is 3.5)
    int32_t myfight = btGet(ctx, G_MYFIGHT, -1, -1), mnfight = btGet(ctx, G_MNFIGHT, -1, -1);
    int32_t active = btSelf(bc, S_ACTIVE, 0), mercy = btGet(ctx, G_MERCY, -1, 0);
    int32_t ib0 = btGet(ctx, G_IDEALBORDER, 0, 0), ib1 = btGet(ctx, G_IDEALBORDER, 1, 0);
    int32_t ib2 = btGet(ctx, G_IDEALBORDER, 2, 0);
    RValue* lang = btGlobal(ctx, G_LANGUAGE);
    bool ja = lang != nullptr && lang->type == RVALUE_STRING && lang->string != nullptr && strcmp(lang->string, btJa) == 0;
    m->id = ((uint32_t) menu2 & 0xffu) | ((uint32_t) myfight & 0xffu) << 8 | ((uint32_t) mnfight & 0xffu) << 16
            | ((uint32_t) active & 0x7fu) << 24;
    m->ctx = mnfight == 2 ? TOUCH_CTX_DEFENCE : TOUCH_CTX_TAP;
    if (mnfight == 2) {
        if (btMode() == 2) btRead_soul(runner, m);
        return;
    }
    // The rows: the menu-row script's y(k) = idealborder[2] + 28 + 32k (Japanese 27 + 36k), the SOUL drawn there; each
    // row's area from 8 above that to the next row's.
    int32_t rowY = ib2 + (ja ? 27 : 28) - 8, rowH = ja ? 36 : 32, left = ib0 + 16, right = ib1 - 16, split = ib0 + 276;
    // The two-way choice in text: the battle controller's Step (myfight 3, the writer's halt > 0), its cursor
    // bmenucoord[6], moved by the arrows only with bmenuno 6 (KeyPress_39 @0318).
    if (myfight == 3 && mnfight == 0 && menu2 == 12) {
        Instance* writer = btFirst(runner, bt.names->obj[O_WRITER]);
        if (writer == nullptr || btSelf(writer, S_HALT, 0) <= 0) return;
        int32_t y = ib2 + 92 + (ja ? 8 : 0) - 8;
        m->ctx = TOUCH_CTX_MENU;
        m->id |= 1u << 31;
        m->count = 2;
        m->valid = 3;
        m->item[0] = BT_RECT(left, y, ib0 + 268, y + 32);
        m->item[1] = BT_RECT(ib0 + 268, y, right, y + 32);
        *slot = 6;
    } else if (active == 1 && mnfight == 0 && myfight == 0) {
        m->ctx = TOUCH_CTX_MENU;
        // The buttons (FIGHT .. MERCY): each live one's drawn box. Valid as the arrows allow
        // (KeyPress_39 @0094-0100): mercy 2 skips MERCY, mercy 3 keeps the cursor on ACT.
        static const uint8_t buttonObj[4] BT_RO = {O_FIGHTBT, O_TALKBT, O_ITEMBT, O_SPAREBT};
        uint8_t buttons = 0;
        TouchRect box[4] = {{0}};
        DataWin* dw = runner->dataWin;
        for (int32_t k = 0; 4 > k; k++) {
            Instance* b = btFirst(runner, bt.names->obj[buttonObj[k]]);
            if (b == nullptr || 0 > b->spriteIndex || (uint32_t) b->spriteIndex >= dw->sprt.count) continue;
            Sprite* sp = &dw->sprt.sprites[b->spriteIndex];
            float x0 = b->x - (float) sp->originX * b->imageXscale, x1 = x0 + (float) sp->width * b->imageXscale;
            float y0 = b->y - (float) sp->originY * b->imageYscale, y1 = y0 + (float) sp->height * b->imageYscale;
            box[k] = BT_RECT(x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, x0 < x1 ? x1 : x0, y0 < y1 ? y1 : y0);
            if (!(mercy == 2 && k == 3) && !(mercy == 3 && k != 1)) buttons |= (uint8_t) (1u << k);
        }
        if (menu2 == 0) {
            m->atButtons = true;
            m->count = 4;
            m->valid = buttons;
            memcpy(m->item, box, sizeof(box));
            *slot = 0;
        } else {
            m->buttonValid = buttons;
            m->openButton = (int8_t) btGet(ctx, G_BMENUCOORD, 0, 0);
            memcpy(m->button, box, sizeof(box));
            if (menu2 == 2 || menu2 == 4 || menu2 == 22) {
                // Targets (bmenuno 1, 2, 11): bmenucoord[1], a row when monster[k] != 0 (KeyPress_40 @00c4-0200).
                *slot = 1;
                m->count = 3;
                for (int32_t k = 0; 3 > k; k++) {
                    m->item[k] = BT_RECT(left, rowY + rowH * k, right, rowY + rowH * (k + 1));
                    if (btGet(ctx, G_MONSTER, k, 0) != 0) m->valid |= (uint8_t) (1u << k);
                }
            } else if (menu2 == 20) {
                // ACT (bmenuno 10): bmenucoord[2], two columns of three (Step @13e8), a choice when choices[k] != 0.
                *slot = 2;
                m->count = 6;
                for (int32_t k = 0; 6 > k; k++) {
                    int32_t y = rowY + rowH * (3 > k ? k : k - 3);
                    m->item[k] = 3 > k ? BT_RECT(left, y, split, y + rowH) : BT_RECT(split, y, right, y + rowH);
                    if (btGet(ctx, G_CHOICES, k, 0) != 0) m->valid |= (uint8_t) (1u << k);
                }
            } else if ((menu2 == 6 || menu2 == 7) && !ja) {
                // ITEM (English, bmenuno 3 and 3.5): bmenucoord[3], 2x2 (Step @1550: rows + 28 / + 60, columns + 32 /
                // + 280), page 2 is bmenuno 3.5, slot k = item[k + 4 * page]. The page label (third row, right) turns
                // the page through the game's Right from the top right slot (KeyPress_39 @03e4-063c, both pages).
                *slot = 3;
                m->count = 4;
                int32_t page = menu2 == 7 ? 4 : 0;
                for (int32_t k = 0; 4 > k; k++) {
                    int32_t y = rowY + rowH * (k >> 1);
                    m->item[k] = (k & 1) == 0 ? BT_RECT(left, y, split, y + rowH) : BT_RECT(split, y, right, y + rowH);
                    if (btGet(ctx, G_ITEM, k + page, 0) != 0) m->valid |= (uint8_t) (1u << k);
                }
                m->pageValid = btGet(ctx, G_ITEM, 4, 0) != 0;
                m->page = BT_RECT(split, rowY + rowH * 2, right, rowY + rowH * 3);
                m->pageSlot = 1;
            } else if (menu2 == 8) {
                // MERCY (bmenuno 4): bmenucoord[4], Spare, and Flee while mercy < 1 (KeyPress_40 @0778).
                *slot = 4;
                m->count = 2;
                m->valid = (uint8_t) (mercy < 1 ? 3 : 1);
                for (int32_t k = 0; 2 > k; k++) m->item[k] = BT_RECT(left, rowY + rowH * k, right, rowY + rowH * (k + 1));
            }
            // Japanese ITEM (scrolling rows) and any other menu: the buttons only.
        }
    }
    if (*slot >= 0) m->cursor = (int8_t) btGet(ctx, G_BMENUCOORD, *slot, 0);
}

// The cursor write: bmenucoord[slot] = value, the same type as the value there (the arrows' pushi/add keep it), then
// the arrows' move sound through the game's own builtin (the sound script's body: audio_play_sound(115, 80, false)).
static BT_FLAT void btWrite(Runner* runner, int32_t slot, int32_t value, bool sound) {
    VMContext* ctx = runner->vmContext;
    RValue* array = btGlobal(ctx, G_BMENUCOORD);
    if (array == nullptr || array->type != RVALUE_ARRAY COMPOSE_OR_TOUCH_WAITS(runner->keyboard)) return; // a declared hold: z_composestep.h
    RValue now = GMLArray_getOnArrayRef(array, slot);
    VM_setArrayElementInSlot(ctx, array, slot, now.type == RVALUE_REAL ? RValue_makeReal((GMLReal) value) : RValue_makeInt32(value));
    if (sound) {
        BuiltinFunc play = VM_findBuiltin(ctx, btSnd);
        RValue args[3] = {RValue_makeInt32(BT_SND_MOVE), RValue_makeInt32(80), RValue_makeInt32(0)};
        if (play != nullptr) (void) play(ctx, args, 3); // a number: nothing to free
    }
}

#ifdef CTRPORT_TOUCH_TEST
// ===[ Test builds only: touchscript.txt in the game folder drives the pen ]===
// Lines "<frame> pen <x> <y>" (bottom-screen pixels), "<frame> up" and "<frame> key <hex>" (the buttons held from
// then, in the touch core's key bits, entering where the buttons' own do), frames counted from the first frame the
// battle controller exists, or with a line "0 anywhere" from the first sample (touchui's cases outside battle); read
// once. A test (bench) run turns the buttons off, so the script works there too. By default it also maps the pen as
// if the game were on the bottom screen. "0 nativeview" opts into real displayed views and the native no-view path.
#define BT_SCRIPT_MAX 4096
typedef struct { uint32_t frame; int16_t x, y; uint8_t kind; uint32_t keys; } BtScriptLine; // kind 0 up, 1 pen, 2 key
static BtScriptLine btScript[BT_SCRIPT_MAX]; // test builds only: BSS (their layout is never a release's)
static bool btScriptAnywhere;               // test builds only: the clock starts at the first sample
static bool btScriptNativeView;             // test builds only: inject the pen, not an artificial view
static const char btScriptAny[] BT_RO = "%lu anywher%1[e]";
static const char btScriptView[] BT_RO = "%lu nativevie%1[w]";
static const char btScriptPath[] BT_RO = CTRPORT_GAME_DIR "/touchscript.txt";
static const char btScriptPen[] BT_RO = "%lu pen %d %d";
static const char btScriptUp[] BT_RO = "%lu u%1[p]";
static const char btScriptKey[] BT_RO = "%lu key %lx";
static const char btScriptLog[] BT_RO = "[touch] f=%lu pen=%d (%d,%d) ctx=%d id=%08lx cur=%d mode=%d write=%d sound=%d pulse=%02lx\n";
static const char btScriptGame[] BT_RO = "[touch] f=%lu game id=%08lx cur=%d slot=%d held=%03lx pressed=%03lx\n";
static const char btScriptHeld[] BT_RO = "[touch] f=%lu held=%03lx soul=%d (%ld,%ld) step=%ld\n";

static BT_CODE void btScriptRead(void) {
    bt.scriptRead = true;
    FILE* f = fopen(btScriptPath, btModeR);
    if (f == nullptr) return;
    char line[96];
    while (bt.lines < BT_SCRIPT_MAX && fgets(line, sizeof(line), f) != nullptr) {
        unsigned long frame;
        int x, y;
        char u[2];
        unsigned long keys;
        BtScriptLine* l = &btScript[bt.lines];
        if (sscanf(line, btScriptPen, &frame, &x, &y) == 3) *l = (BtScriptLine) {(uint32_t) frame, (int16_t) x, (int16_t) y, 1, 0};
        else if (sscanf(line, btScriptKey, &frame, &keys) == 2) *l = (BtScriptLine) {(uint32_t) frame, 0, 0, 2, (uint32_t) keys};
        else if (sscanf(line, btScriptUp, &frame, u) == 2) *l = (BtScriptLine) {(uint32_t) frame, 0, 0, 0, 0};
        else {
            if (sscanf(line, btScriptAny, &frame, u) == 2) btScriptAnywhere = true;
            else if (sscanf(line, btScriptView, &frame, u) == 2) btScriptNativeView = true;
            continue;
        }
        bt.lines++;
    }
    fclose(f);
    if (btScriptNativeView) logInfo("Touchscript: native displayed views only");
}

// The scripted pen this frame: true when a script is in charge. px, py: set on a pen line, else kept.
static BT_CODE bool btScriptPenNow(Runner* runner, bool* pen, int16_t* px, int16_t* py) {
    if (!bt.scriptRead) btScriptRead();
    if (bt.lines == 0) return false;
    if (!bt.battleSeen) bt.battleSeen = btScriptAnywhere || btFirst(runner, bt.names->obj[O_BC]) != nullptr;
    if (bt.battleSeen) {
        while (bt.next < bt.lines && btScript[bt.next].frame <= bt.frame) {
            const BtScriptLine* l = &btScript[bt.next];
            if (l->kind == 2) bt.keys = l->keys;
            else bt.pen = l->kind == 1;
            if (l->kind == 1) { *px = l->x; *py = l->y; }
            bt.next++;
        }
        bt.frame++;
    }
    *pen = bt.pen;
    return true;
}
#endif

// ===[ The game-on-bottom view (battlesplit's strong definition replaces this) ]===

#ifdef CTRPORT_TOUCH_TEST
#define BT_SCRIPTED (bt.lines > 0)
#define BT_SCRIPTED_VIEW (BT_SCRIPTED && !btScriptNativeView)
#else
#define BT_SCRIPTED false
#define BT_SCRIPTED_VIEW false
#endif

__attribute__((weak)) BT_CODE bool CtrLayout_bottomView(Runner* runner, CtrBottomView* out) {
    if (!CtrScreens_onBottom && !BT_SCRIPTED_VIEW) return false;
    if (runner->viewsEnabled && runner->views[0].enabled) {
        GMLCamera* cam = Runner_getCameraForView(runner, 0);
        if (cam == nullptr || cam->viewWidth <= 0) return false;
        *out = (CtrBottomView) {cam->viewX, cam->viewY, (float) cam->viewWidth / 320.0f};
    } else {
        if (runner->currentRoom == nullptr) return false;
        *out = (CtrBottomView) {0.0f, 0.0f, (float) runner->currentRoom->width / 320.0f};
    }
    return true;
}

#ifdef CTRPORT_TOUCH_TEST
// Test builds: a bench run keeps the game on top, and battlesplit's definition then maps nothing; a scripted run maps
// the pen as if the game were on the bottom screen. Never Original's battle menus (twintap): they take the stylus only
// through the views a release build has, so a scripted run sees what a player's pen does.
static bool btTwinMenuOwned(Runner* runner); // the file's end
static BT_CODE2 bool btTestView(Runner* runner, CtrBottomView* out) {
    if (btTwinMenuOwned(runner)) return false;
    if (runner->viewsEnabled && runner->views[0].enabled) {
        GMLCamera* cam = Runner_getCameraForView(runner, 0);
        if (cam == nullptr || cam->viewWidth <= 0) return false;
        *out = (CtrBottomView) {cam->viewX, cam->viewY, (float) cam->viewWidth / 320.0f};
    } else {
        if (runner->currentRoom == nullptr) return false;
        *out = (CtrBottomView) {0.0f, 0.0f, (float) runner->currentRoom->width / 320.0f};
    }
    return true;
}
#endif

// ===[ Names and the SOUL ]===

// Each name of btNameList2 into BtNamesX: X_N instance variables, then P_N objects (as btNames_find).
static BT_CODE2 bool btNames_find2(DataWin* dw) {
    const char* name = btNameList2;
    for (int32_t k = 0; X_N + P_N > k; k++, name += strlen(name) + 1) {
        int32_t found = -1;
        if (X_N > k) {
            for (uint32_t i = 0; dw->vari.variableCount > i; i++) {
                Variable* v = &dw->vari.variables[i];
                if (v->instanceType != INSTANCE_SELF || v->name == nullptr || strcmp(v->name, name) != 0) continue;
                if (0 > v->varID || (found >= 0 && found != v->varID)) return false;
                found = v->varID;
            }
            BTX->id2[k] = found;
        } else {
            for (uint32_t i = 0; dw->objt.count > i; i++) {
                if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, name) == 0) {
                    found = (int32_t) i;
                    break;
                }
            }
            BTX->obj2[k - X_N] = found;
        }
        if (0 > found) {
            logInfo(btNoNames, (int) (V_N + O_N + k));
            return false;
        }
    }
    return true;
}

// An appended instance variable (X_*), as btSelf reads it; and times 16, rounded (0 when it isn't a number).
static BT_FLAT2 int32_t btSelfX(Instance* inst, int32_t k, int32_t fallback) {
    return btInt(IntRValueHashMap_findSlot(&inst->selfVars, BTX->id2[k]), fallback, false);
}
static BT_FLAT2 int32_t btSelfX16(Instance* inst, int32_t k) {
    return btSixteenths(IntRValueHashMap_findSlot(&inst->selfVars, BTX->id2[k]));
}

// The centre of an instance of obj (itself, not a child): its sprite's box as the game draws it (origin, size,
// scale), into m's soulX/soulY; false without one.
static BT_CODE2 bool btCentre(Runner* runner, Instance* h, int32_t obj, TouchMenu* m) {
    DataWin* dw = runner->dataWin;
    if (h == nullptr || h->objectIndex != obj || 0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count)
        return false;
    Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    float cx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
    float cy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    m->soulX = (int32_t) (cx * 16.0f);
    m->soulY = (int32_t) (cy * 16.0f);
    return true;
}

// The defence's SOUL, into m (Menus and SOUL only; design section 4). Muffet's purple SOUL first: its own object on
// the web's lines (obj_heart waits off screen meanwhile), moved by the arrows in its type 0 only; while one exists
// nothing else is followed. Else obj_heart itself, not confused: red (movement 1), yellow (movement 1 with shot = 1:
// Mettaton's shooter turns; a pen-down on it also fires, ctr_touch_core.h), blue (2, gravity down) or green (3, with
// the spear blocker's shield, which turns to the arrows held). Any other heart or mode stays NONE, on the buttons.
static BT_CODE2 void btRead_soul2(Runner* runner, TouchMenu* m) {
    Instance* p = btFirst(runner, BTX->obj2[P_PURPLE]);
    if (p != nullptr) {
        int32_t lines = btSelfX(p, X_YAMT, 0), line = btSelfX(p, X_YNO, 0), space = btSelfX16(p, X_YSPACE);
        if (btSelfX(p, X_TYPE, -1) != 0 || 0 >= space || 1 > line || line > lines || lines > 100
            || !btCentre(runner, p, BTX->obj2[P_PURPLE], m))
            return;
        m->soul = TOUCH_SOUL_PURPLE;
        m->soulStep = 4 * 16; // the purple SOUL's Step: x -= 4 / x += 4 for the held arrows
        // Line 1's centre: the game puts the SOUL's y at yzero + (yno - 1) * yspace + yoff (less the move under way);
        // the sprite's centre sits a fixed offset from y.
        m->line0 = btSelfX16(p, X_YZERO) + btSelfX16(p, X_YOFF) + m->soulY - (int32_t) (p->y * 16.0f);
        m->lineSpace = space;
        m->line = (int8_t) line;
        m->lines = (int8_t) lines;
        m->lineBusy = btSelfX(p, X_MOVING, 0) != 0;
        return;
    }
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    if (h == nullptr) return;
    int32_t movement = btSelf(h, S_MOVEMENT, 0);
    uint8_t kind = movement == 1 ? (btSelfX(h, X_SHOT, 0) == 1 ? TOUCH_SOUL_YELLOW : TOUCH_SOUL_RED)
                  : movement == 2 ? TOUCH_SOUL_BLUE : TOUCH_SOUL_NONE;
    if (movement == 3 && btFirst(runner, BTX->obj2[P_SHIELD]) != nullptr) kind = TOUCH_SOUL_GREEN;
    if (kind == TOUCH_SOUL_NONE || btSelf(h, S_CONFUSE, 0) != 0 || !btCentre(runner, h, bt.names->obj[O_HEART], m)) return;
    m->soul = kind;
    m->soulStep = btSixteenths(btGlobal(runner->vmContext, G_SP));
}

// Sans's turned gravity: a readable, unconfused heart in movement 11 to 13, no purple SOUL up. btRead_soul2 gives it no
// kind (the core holds nothing for it); btTurned's law steers it. The one test for it: that law's, and the after-Step
// answer's (CtrBattletouch_soulSteered).
static BT_CODE2 bool btSoulTurned(Runner* runner, Instance* h) {
    TouchMenu centre;
    return h != nullptr && (uint32_t) btSelf(h, S_MOVEMENT, 0) - 11u < 3u && btSelf(h, S_CONFUSE, 0) == 0
           && btFirst(runner, BTX->obj2[P_PURPLE]) == nullptr && btCentre(runner, h, bt.names->obj[O_HEART], &centre);
}

// ===[ Appended: the extension hook (ctr_touch_ext.h; touchui's taps outside battle) ]===

#include "ctr_touch_ext.h"

// No extension: nothing claims, nothing changes (touchui's strong definition replaces this one).
__attribute__((weak)) BT_CODE2 bool CtrTouchExt_sample(const CtrTouchExtIn* in, uint32_t* pulse, uint32_t* hold) {
    (void) in;
    (void) pulse;
    (void) hold;
    return false;
}

// Split's two-piece bottom screen (battlesplit, placement (c), the default): rows of the bottom layer above
// the seam (layer row 196: the box and the arena) are shown lifted by L screen px, the HP line and the buttons below
// it stay where they were, and screen rows seamY - L .. seamY - 1 are a black gap. true only when the bottom is two
// pieces this frame (Split shown, (c), L > 0; L can drop to 0 mid-battle, so it is asked every frame), with seamY and
// L in screen px. battlesplit's strong definition replaces this one: one piece.
bool CtrLayout_bottomSeam(int32_t* seamY, int32_t* lift);
__attribute__((weak)) BT_CODE2 bool CtrLayout_bottomSeam(int32_t* seamY, int32_t* lift) {
    (void) seamY;
    (void) lift;
    return false;
}

CtrInputEdges Battletouch_take2(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                CtrInputStats* stats);

// ===[ The merge (Battletouch_take2: the CtrInput_take wrap's body, appended) ]===

#define BT_NOWHERE (-0x4000) // room px: a pen on no target (far above every room)

typedef struct {
    const Runner* runner;
    const Room* room;
    uint32_t controller;     // the battle controller's instance id, 0: none
} BtScope;

typedef struct {
    int16_t extreme;
    uint8_t phase;
} BtJumpStroke;

#include "ctr_touch_original.h" // CtrOriginalTurn (BtLive's end; the line numbers resync after BtLive)
// The stylus's state. It lives on the heap, allocated the first time the stylus is on: Old's late data reserve is
// spent, and with the option off nothing is allocated at all.
typedef struct BtLive {
    uint32_t ePrev, tPrev;   // the buttons' and the stylus's held keys at the end of the last frame
    TouchState s;
    int16_t px, py;          // where the pen last was (bottom-screen px): a lift is where the pen left the screen
    uint32_t apt, aptSeen;   // HOME, sleep and the lid, counted by btApt; the count at the last sample
    bool away;               // between a suspend or sleep and its restore or wake
    aptHookCookie cookie;
    BtScope scope;           // where the pen's press began: runner, room, battle controller
    BtScope extScope;        // the extension's (ctr_touch_ext.h): the scope and data file at the last sample
    const void* extData;
    void* ext;               // the extension's own state (CtrTouchExtIn.state)
    // Appended (the slot's code reads the fields above): the pen's last samples, for the lift (Touch_pen).
    TouchPen pen;
    // The pen log (btPenLog): the pen's samples since the last flush, in a ring (when full, the oldest move goes first,
    // else the oldest; counted). Present in every build, so take2 is the same code in test and public builds; only test
    // builds fill it.
    uint32_t logAt, logLast;   // the frame of the last flush, of the last sample
    uint16_t logHead, logCount, logLost;  // the oldest sample's index, the samples held, the samples lost
    uint32_t log[48];          // per sample: the frame's low 24 bits, then the kind (btPenLog)
    int16_t logX[48], logY[48];
    // Appended: the stylus hints and the FIRE prompt. The GSP thread's paint reads where, level and len.
    uint8_t hintWhere;         // BT_HINT_*: where it is up (0: not up)
    uint8_t hintLevel;         // its brightness, 255 down to 0 in the fade
    uint8_t hintLen;           // characters shown (the full line, or "Tap menus." with Menus)
    uint8_t hintY;             // the FIRE prompt's ink is on the console's page
    bool hintLit;              // the top screen is lit for the FIRE prompt (Other screen Off), to be put out at its end
    // Appended: the menus (btMenuFix). The GSP thread's paint reads menuLit and menuRect.
    uint32_t deadId;           // the menu when a let-go stroke was first seen (a new one under the pen picks it up)
    bool deadSeen;             // deadId is set for this let-go stroke
    uint8_t menuLit;           // 1: a button press in a submenu lights menuRect[0] and puts out menuRect[1]
    uint16_t menuRect[2][4];   // bottom-screen px, x0 y0 x1 y1: the button under the pen, the open one
    uint8_t tap;               // replace the core's Z this take: 1 ordinary tap, BT_TAP_DATE for a date action
    uint8_t tapKey;            // the tap's key: X (the text still typing) or Z
    bool tapZone;              // held arrows don't stop the tap (all but Omega's ACT press)
    bool zone;                 // this stroke went down in the skip zone and has stayed there (btMenuFix)
    // Appended: the relative touchpad (btPad).
    float padX0, padY0;        // this stroke's view corner (room px): the pen-down's place maps to the SOUL's centre
    bool padDown;              // a pad stroke is under way (last frame's pen was down in a pad defence)
    bool padGreen;             // the corner is kept relative to the SOUL (green: padX0/Y0 minus the SOUL's centre)
    // Appended: the menus' state belongs to the core's stroke (btForget).
    uint32_t takes, fixAt;     // btTake's takes so far; the take btMenuFix last ran in
    BtScope fixScope;          // take2's scope and the data file when btMenuFix last ran
    const void* fixData;
    TouchState sPrev;          // the core's state as btMenuFix found it on the last pen-down frame
    bool fixFlip;              // btMenuFix changed the press on that frame (a button, the rows, a picked-up stroke)
    bool fixWait;              // that frame's newest sample waited (Touch_pen's jump): the core used the one before
    int8_t back;               // at the buttons, a lit stroke released off them: 1 + the cursor to put back (btTake)
    uint8_t jump;              // the blue SOUL's jump for this stroke (btBlue): 0 none or spent, 1 its chance, 2 jumping
    // Appended: Omega Flowey (btOmRoom): the data file the ids were found for, its heart's and buttons' objects.
    const void* omData;
    int16_t omHeart, omButton;
    // Appended: the choice screens (btChHeart): the data file the ids were found for, the heart's and buttons' objects.
    const void* chData;
    int16_t chHeart, chButton;
    BtJumpStroke blueStroke, turnedStroke;
    // Appended (uifix3): Madjick's confusion mirrors the pen (CtrBattletouch_soulMirror): the heart's centre (1/16
    // room px) the mirror is anchored at, and whether the last SOUL read was a mirrored one.
    int32_t mirrorX, mirrorY;
    bool mirrored;
    // Appended (metfire): the Mettaton prompt's idle paint (btMfPaintIdle). conGen counts the consoles' uses that may
    // have changed what the screens without the game show (btMfConsoleUsed, from any thread); the rest is what the
    // last paint found: the shown page, conGen, apt, where (0: nothing to reuse) and whether it painted.
    uint32_t conGen;
    uint32_t mfGen, mfApt;
    const uint8_t* mfFb;
    uint8_t mfWhere;
    bool mfPainted;
    bool mfOwed; // a busy console put the paint off and no paint has landed since: the next try waits, as btFireIdle does
    uint8_t fireBottomRelease; // deferred console clear and LCD release, independent of the current hint
    // Appended: the lower screen's choice after the last Step (CtrBattletouch_setBelow) and the turn it
    // followed; the field's latch reads the last turn's.
    CtrOriginalTurn turn;
    uint8_t below; // CtrOriginalLayout
    uint8_t fade;  // origfade: the top screen's battle box and SOUL opacity, 0-255 (in the padding after below)
    uint8_t noFade; // origfade: nothing fades here (the VRAM-proof groups): the box stays, the Bottom follows the layout
} BtLive; _Static_assert(sizeof(BtLive) == ((offsetof(BtLive, below) + _Alignof(BtLive)) & ~(_Alignof(BtLive) - 1)), "origfade's fade must fit BtLive's padding: no heap growth");

// The pen log: test builds write the pen's samples to the log as one [pen] line a while after the pen
// lifts, at most every BT_PEN_EVERY frames, so a player's log carries the console's samples. Public builds compile
// btPenLog empty (CMakeLists.txt defines CTRPORT_PEN_LOG only without the release source URL).
// Kinds: d the pen-down, m a sample, w a sample that waited (Touch_pen's jump), u the lift on the newest sample, U the
// lift gone back to the one before (the place logged is the one used); z after u or U: the release confirmed.
// After each d, where it went down, as the core took it this frame: "(c<ctx> m<mode> <class> w<text>)",
// ctx and mode the core's (TOUCH_CTX_*, TOUCH_*), class z the skip zone (btZone), b a button press, else by the box
// (idealborder): i inside, r within BT_PEN_RING px of it (the ring, where the pen steers), o beyond; w1 with the
// battle's text up (a writer). Then "box<x0>,<y0>-<x1>,<y1>", the box in bottom-screen px, when no box is held in the
// line yet or it changed. The pen's places are bottom-screen px as before.
#define BT_PEN_LOG_FN __attribute__((noinline, noipa, section(".text_battletouch3")))
#ifdef CTRPORT_PEN_LOG
#define BT_PEN_N 48
#define BT_PEN_EVERY 150   // frames between flushes (5 s at 30 fps, the [perf] lines' period)
#define BT_PEN_QUIET 15    // frames after the last sample before a flush (never on the lift's frame or the next)
static const char btPenKinds[] __attribute__((section(".rodata_battletouchpen"))) = "dmwuU";
static const char btPenFormat[] __attribute__((section(".rodata_battletouchpen"))) = "[pen] %s\n";

static __attribute__((noinline, section(".text_battletouchpen"))) char* btPenNum(char* o, int32_t v) {
    char d[12];
    int32_t n = 0;
    uint32_t u = 0 > v ? (uint32_t) -v : (uint32_t) v;
    do d[n++] = (char) ('0' + u % 10u), u /= 10u; while (u != 0u);
    if (0 > v) *o++ = '-';
    while (n > 0) *o++ = d[--n];
    return o;
}

// One sample (kind: an index into btPenKinds, plus 8 when the release confirmed), or (kind -1, no pen this frame) a
// flush when it is time. take2 calls it only with the pen down or lifting, or with samples held: with no pen down and
// nothing held, the cost is one compare.
static __attribute__((noinline, noipa, section(".text_battletouchpen"))) void btPenLogBody(BtLive* L, uint32_t frame, int32_t kind, int32_t x, int32_t y) {
    if (kind >= 0) {
        if (L->logCount == BT_PEN_N) {
            // Full: the oldest move (m or w) goes, so the pen-downs, their context and the
            // lifts stay in the line; with no move held, the oldest. The samples after it close up; the gap shows as @.
            uint32_t n = 0;
            while (BT_PEN_N > n && (L->log[(L->logHead + n) % BT_PEN_N] >> 24) - 1u > 1u) n++;
            for (n = n == BT_PEN_N ? 0 : n; BT_PEN_N - 1u > n; n++) {
                uint32_t to = (L->logHead + n) % BT_PEN_N, from = (to + 1u) % BT_PEN_N;
                L->log[to] = L->log[from], L->logX[to] = L->logX[from], L->logY[to] = L->logY[from];
            }
            L->logCount--;
            L->logLost++;
        }
        uint32_t i = (L->logHead + L->logCount) % BT_PEN_N;
        L->logCount++;
        L->log[i] = (frame & 0xffffffu) | (uint32_t) kind << 24;
        L->logX[i] = (int16_t) x;
        L->logY[i] = (int16_t) y;
        L->logLast = frame;
        return;
    }
    if (L->logCount == 0 || BT_PEN_QUIET > frame - L->logLast || BT_PEN_EVERY > frame - L->logAt) return;
    // "f=<frame> lost=<n>" then per sample "<kind><x>,<y>", "@<frame>" before one that doesn't follow the last.
    char line[BT_PEN_N * 24 + 32];
    char* o = line;
    *o++ = 'f', *o++ = '=';
    uint32_t last = L->log[L->logHead] & 0xffffffu;
    o = btPenNum(o, (int32_t) last);
    *o++ = ' ', *o++ = 'l', *o++ = 'o', *o++ = 's', *o++ = 't', *o++ = '=';
    o = btPenNum(o, L->logLost);
    for (uint32_t n = 0; L->logCount > n; n++) {
        uint32_t i = (L->logHead + n) % BT_PEN_N;
        uint32_t f = L->log[i] & 0xffffffu, k = L->log[i] >> 24;
        if (n > 0 && f != ((last + 1u) & 0xffffffu)) {
            *o++ = ' ', *o++ = '@';
            o = btPenNum(o, (int32_t) f);
        }
        last = f;
        *o++ = ' ';
        *o++ = btPenKinds[k & 7u];
        o = btPenNum(o, L->logX[i]);
        *o++ = ',';
        o = btPenNum(o, L->logY[i]);
        if ((k & 8u) != 0u) *o++ = 'z';
    }
    *o = 0;
    logInfo(btPenFormat, line);
    L->logHead = L->logCount = L->logLost = 0;
    L->logAt = frame;
}
static BT_PEN_LOG_FN void btPenLog(BtLive* L, uint32_t frame, int32_t kind, int32_t x, int32_t y) { btPenLogBody(L, frame, kind, x, y); }
// The context is all in its own pair, .text_battletouchpen and .rodata_battletouchpen, empty in public
// builds. Test builds put that pair in the AAC slots' dev-only inputs (aacout.cmake), with
// btPenLog's body, btPenNum and their strings: btPenLog above keeps the public build's 4 B, a branch to its body.
// take2's two calls go to btPenNote instead (BT_PEN_CALL, the same call to a function of the same type), which
// appends through btPenLog and flushes with btPenFlush, btPenLog's flush plus the context; btPenLog's own flush is
// left in place, unused.
#define BT_PEN_WHERE 5 // the kinds after a d: where it went down, then the box's two corners
#define BT_PEN_BOX0 6
#define BT_PEN_BOX1 7
#define BT_PEN_RING 16 // BT_ZONE: the ring around the box where the pen steers (the skip zone is beyond it)
#define BT_PEN_CODE __attribute__((noinline, section(".text_battletouchpen")))
#define BT_PEN_RO __attribute__((section(".rodata_battletouchpen")))
#define BT_PEN_NOTE_FN __attribute__((noinline, noipa, section(".text_battletouchpen")))
#define BT_PEN_CALL btPenNote
static const char btPenClass[] BT_PEN_RO = "zbiro";

// Where the pen-down went: one sample (x: ctx | mode << 2 | class << 5 | text << 8), then the box's corners if no box
// is held or the last one held differs.
static BT_PEN_CODE void btPenWhere(BtLive* L, uint32_t frame) {
    Runner* runner = bt.runner;
    CtrBottomView v;
    int32_t b[4] = {0, 0, 0, 0}, cls = 4, text = 0;
    if (runner != nullptr && bt.names != nullptr && CtrLayout_bottomView(runner, &v) && v.roomPerPx > 0.0f) {
        VMContext* ctx = runner->vmContext;
        for (int32_t k = 0; 4 > k; k++)
            b[k] = (int32_t) (((float) btGet(ctx, G_IDEALBORDER, k, 0) - (2 > k ? v.roomX0 : v.roomY0)) / v.roomPerPx);
        text = btFirst(runner, bt.names->obj[O_WRITER]) != nullptr;
        int32_t g = BT_PEN_RING, x = L->px, y = L->py;
        cls = b[0] <= x && b[1] > x && b[2] <= y && b[3] > y               ? 2
              : b[0] - g <= x && b[1] + g > x && b[2] - g <= y && b[3] + g > y ? 3
                                                                             : 4;
    }
    if (L->zone) cls = 0;
    else if (L->s.mode == TOUCH_PRESS || L->s.mode == TOUCH_BUTTON) cls = 1;
    btPenLog(L, frame, BT_PEN_WHERE, (int32_t) L->s.ctx | (int32_t) L->s.mode << 2 | cls << 5 | text << 8, 0);
    for (uint32_t n = L->logCount; n-- > 0;) {
        uint32_t i = (L->logHead + n) % BT_PEN_N;
        if (L->log[i] >> 24 != BT_PEN_BOX1) continue;
        uint32_t j = (i + BT_PEN_N - 1u) % BT_PEN_N;
        if (n > 0 && L->logX[j] == b[0] && L->logY[j] == b[2] && L->logX[i] == b[1] && L->logY[i] == b[3]) return;
        break;
    }
    btPenLog(L, frame, BT_PEN_BOX0, b[0], b[2]);
    btPenLog(L, frame, BT_PEN_BOX1, b[1], b[3]);
}

// A context sample (kind k, BT_PEN_WHERE to BT_PEN_BOX1) at o: " (c<ctx> m<mode> <class> w<text>)", " box<x>,<y>" or
// "-<x>,<y>".
static BT_PEN_CODE char* btPenContext(char* o, uint32_t k, int32_t w, int32_t y) {
    if (k == BT_PEN_WHERE) {
        *o++ = ' ', *o++ = '(', *o++ = 'c';
        o = btPenNum(o, w & 3);
        *o++ = ' ', *o++ = 'm';
        o = btPenNum(o, w >> 2 & 7);
        *o++ = ' ', *o++ = btPenClass[w >> 5 & 7], *o++ = ' ', *o++ = 'w';
        o = btPenNum(o, w >> 8 & 1);
        *o++ = ')';
        return o;
    }
    if (k == BT_PEN_BOX0) *o++ = ' ', *o++ = 'b', *o++ = 'o', *o++ = 'x';
    else *o++ = '-';
    o = btPenNum(o, w);
    *o++ = ',';
    return btPenNum(o, y);
}

// btPenLog's flush (the same line), with the context samples printed by btPenContext and kept out of the @ bookkeeping.
static BT_PEN_CODE void btPenFlush(BtLive* L, uint32_t frame) {
    if (L->logCount == 0 || BT_PEN_QUIET > frame - L->logLast || BT_PEN_EVERY > frame - L->logAt) return;
    char line[BT_PEN_N * 24 + 32];
    char* o = line;
    *o++ = 'f', *o++ = '=';
    uint32_t last = L->log[L->logHead] & 0xffffffu;
    o = btPenNum(o, (int32_t) last);
    *o++ = ' ', *o++ = 'l', *o++ = 'o', *o++ = 's', *o++ = 't', *o++ = '=';
    o = btPenNum(o, L->logLost);
    for (uint32_t n = 0; L->logCount > n; n++) {
        uint32_t i = (L->logHead + n) % BT_PEN_N;
        uint32_t f = L->log[i] & 0xffffffu, k = L->log[i] >> 24;
        if (k >= BT_PEN_WHERE && (k & 8u) == 0u) { // the context after a d (u and U with z are 11 and 12)
            o = btPenContext(o, k, L->logX[i], L->logY[i]);
            continue;
        }
        if (n > 0 && f != ((last + 1u) & 0xffffffu)) {
            *o++ = ' ', *o++ = '@';
            o = btPenNum(o, (int32_t) f);
        }
        last = f;
        *o++ = ' ';
        *o++ = btPenKinds[k & 7u];
        o = btPenNum(o, L->logX[i]);
        *o++ = ',';
        o = btPenNum(o, L->logY[i]);
        if ((k & 8u) != 0u) *o++ = 'z';
    }
    *o = 0;
    logInfo(btPenFormat, line);
    L->logHead = L->logCount = L->logLost = 0;
    L->logAt = frame;
}

// take2's pen log call in test builds: btPenLog's sample, then the context after a d; or the flush.
static BT_PEN_NOTE_FN void btPenNote(BtLive* L, uint32_t frame, int32_t kind, int32_t x, int32_t y) {
    if (0 > kind) {
        btPenFlush(L, frame);
        return;
    }
    btPenLog(L, frame, kind, x, y);
    if (kind == 0) btPenWhere(L, frame);
}
#else
#define BT_PEN_CALL btPenLog
static BT_PEN_LOG_FN __attribute__((used, no_reorder)) void
btPenLog(BtLive* L, uint32_t frame, int32_t kind, int32_t x, int32_t y) {
    (void) L, (void) frame, (void) kind, (void) x, (void) y;
}
#endif

// HOME, sleep and the lid (an APT hook, as ctr_input.c's own): counted, and "away" until the restore or wake. It can
// run on another thread than the samples, hence the atomics.
static BT_CODE void btApt(APT_HookType hook, void* param) {
    BtLive* L = param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP) __atomic_store_n(&L->away, true, __ATOMIC_RELEASE);
    else if (hook == APTHOOK_ONRESTORE || hook == APTHOOK_ONWAKEUP) __atomic_store_n(&L->away, false, __ATOMIC_RELEASE);
    else return;
    __atomic_add_fetch(&L->apt, 1u, __ATOMIC_ACQ_REL);
}

// Where a press is: a new runner, room or battle controller is somewhere else.
static BT_CODE BtScope btScope(Runner* runner) {
    Instance* bc = btFirst(runner, bt.names->obj[O_BC]);
    return (BtScope) {runner, runner->currentRoom, bc != nullptr ? bc->instanceId : 0u};
}

// The pen lets go of whatever it was doing; a pen still down does nothing until it is lifted (Touch_reset).
static BT_CODE void btLetGo(BtLive* L, bool pen) {
    L->s.pen = pen;
    Touch_reset(&L->s);
}

// take2's one call of the real CtrInput_take goes through here: the buttons' pressed keys as
// the latch gave them, before the stylus's merge. A key pressed and let go between two takes comes back held 0 but
// pressed, so the look's player-key test (btTakeM, which reads them on the same take) reads these, not
// take2's held keys. noipa: take2 calls it as it called CtrInput_take, and its bytes stay as built.
#ifdef PLATFORM_3DS
// An underscore section name needs explicit NOBITS, as the port's other late state does (z_menulag.c's pattern).
#define BT_BSSM __attribute__((section(".bss_battletouchmenu,\"aw\",%nobits @")))
#else
#define BT_BSSM __attribute__((section(".bss_battletouchmenu")))
#endif
static uint32_t btRawPressed BT_BSSM;
static uint32_t btRawTap BT_BSSM; // completed, unpromoted key taps with no native held level
#if defined(CTRPORT_M0B)
static uint32_t btRawHeld, btRawReleased;
static bool btRawSeen;
#endif
static __attribute__((noipa, section(".text_battletouchmenu"))) CtrInputEdges btRawTake(const CtrInputMap* map,
        uint32_t held, uint32_t down, bool enabled, bool suppressHeld, CtrInputStats* stats) {
    CtrInputEdges e = __real_CtrInput_take(map, held, down, enabled, suppressHeld, stats);
    btRawTap = e.pressed & e.released & ~e.held;
#ifdef CTRPORT_GREENSWIPE_TEST
    CtrInputEdges CtrGreenswipe_testKeys(CtrInputEdges e); // greenswipe's self-test D-pad (the file's end)
    e = CtrGreenswipe_testKeys(e);
#endif
    btRawPressed = e.pressed;
#if defined(CTRPORT_M0B)
    btRawHeld = e.held;
    btRawReleased = e.released;
    btRawSeen = true;
#endif
    return e;
}

bool Battletouch_view(Runner* runner, CtrBottomView* out); // the view, and the menus first (the file's end)
// This code sits beside runner.c's drawSelfLook in release builds; touch-test builds append it with the rest.
#ifdef CTRPORT_TOUCH_TEST
#define BT_FILL ".text_battletouchmenu"
#else
#define BT_FILL ".text_battletouchfill"
#endif
// take2's menu read (unit M): btRead_menu, then English ITEM's rectangles kept out of the edge strips (the file's end).
static __attribute__((noinline, noclone, section(BT_FILL))) void btReadT(Runner* runner, TouchMenu* m, int32_t* slot);
static void btReadOm(Runner* runner, TouchMenu* m, int32_t* slot); // Omega (the file's end): btReadT's wrap
static void btSoulOm(Runner* runner, TouchMenu* m);                 // and btRead_soul2's
static void btReadCh(Runner* runner, TouchMenu* m, int32_t* slot); // the choice screens (the file's end): btReadOm's wrap
static void btSoulCh(Runner* runner, TouchMenu* m);                 // and btSoulOm's
#if defined(__3DS__) && defined(ENABLE_WAD16)
static uint32_t btSoulPickTap(Runner* runner, const BtLive* L, bool pen, bool penWas, uint32_t blocked);
static bool btOriginalSteeringTap(void);
#endif
// Share the split-row correction without moving the integer conversions in take2's frozen slot.
// The free-SOUL rectangle test instead uses the unrounded room pixel centres.
#define BT_ROOM_PEN(type, x, y, view, px, py, splitRows) \
    type x = (type) ((view).roomX0 + ((float) (px) + 0.5f) * (view).roomPerPx); \
    type y = (type) ((view).roomY0 + ((float) (py) + 0.5f) * (view).roomPerPx); \
    do { \
        int32_t seamY = 0, lift = 0; \
        if ((splitRows) && CtrLayout_bottomSeam(&seamY, &lift) && lift > 0 && (py) >= seamY - lift) { \
            y = (py) >= seamY ? (type) ((view).roomY0 + ((float) ((py) - lift) + 0.5f) * (view).roomPerPx) : BT_NOWHERE; \
        } \
    } while (0)
// The free-SOUL tap's refusing keys (btSoulPickTap): every one on an input cut or an extension's claim, else the
// player's keys pressed or held this take or held the last. A Confirm target refuses any; battle speech only those the
// mapped skip zone refuses (BT_ZONE_KEYS: the arrows keep dodging, bttalk168).
#define BT_PICK_KEYS(cut, pressed, held, prev) \
    (((cut) ? TOUCH_KEY_ABANDON : 0u) | (((pressed) | (held) | (prev)) & TOUCH_KEY_ABANDON))

#ifdef CTRPORT_PLAY_TEST_BOOT
static uint8_t tourTrackpadMode;
static bool tourTrackpadPen;
static touchPosition tourTrackpadPosition;
int32_t CtrTourTrackpad_offset(void);
bool CtrTourTrackpad_input(bool allowed, uint32_t* held, uint32_t* down);
bool CtrTourTrackpad_input(bool allowed, uint32_t* held, uint32_t* down) {
    if (tourTrackpadMode != 2) return false;
    const bool was = tourTrackpadPen;
    const int32_t t = allowed ? CtrTourTrackpad_offset() : -1;
    tourTrackpadPen = t >= 9;
    if (!allowed || (!was && !tourTrackpadPen)) return false;
    *held = tourTrackpadPen ? KEY_TOUCH : 0;
    *down = tourTrackpadPen && !was ? KEY_TOUCH : 0;
    if (tourTrackpadPen) {
        // Field samples, reflected so the held pen never jumps at a period boundary.
        static const uint8_t path[32][2] = {
            {215,100},{216,99},{216,98},{217,97},{217,96},{217,95},{218,95},{217,95},
            {218,95},{218,95},{219,96},{220,97},{220,97},{220,97},{219,96},{218,95},
            {216,94},{214,93},{212,93},{211,93},{211,92},{213,92},{215,92},{216,92},
            {220,93},{222,92},{224,92},{228,95},{232,98},{233,101},{235,103},{234,103}
        };
        unsigned i = (unsigned) (t - 9) & 63u;
        if (i >= 32) i = 63 - i;
        tourTrackpadPosition.px = (u16) (path[i][0] + 4);
        tourTrackpadPosition.py = (u16) (path[i][1] + 22);
    }
    return true;
}
#endif
#ifdef ENABLE_WAD16
static const char btStoryRooms[];
static int32_t btSceneKind(const Runner* runner);
static Instance* btChHeart(Runner* runner, BtLive* L);
static const char btOverRoom[];
#endif
BT_CODE2 CtrInputEdges Battletouch_take2(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                         CtrInputStats* stats) {
    CtrInputEdges e = btRawTake(map, held, down, enabled, suppressHeld, stats);
    Runner* runner = bt.runner;
    if (runner == nullptr || btMode() == 0 COMPOSE_OR_TOUCH_WAITS(runner->keyboard)) return e; // the pen waits: z_composestep.h
    BtNames* names = bt.names;
    if (names == nullptr) {
        names = calloc(1, sizeof(BtNamesX));
        if (names == nullptr) return e;
        bt.names = names;
    }
    if (names->namesFor != runner->dataWin) {
        names->namesFor = runner->dataWin;
        names->named = btNames_find(runner->dataWin) && btNames_find2(runner->dataWin);
    }
    if (!names->named) return e;
    BtLive* L = bt.live;
    if (L == nullptr) {
        // No memory: the stylus stays off and the buttons work alone; the next frame tries again.
        L = calloc(1, sizeof(BtLive));
        if (L == nullptr) return e;
        __atomic_store_n(&bt.live, L, __ATOMIC_RELEASE);
        aptHook(&L->cookie, btApt, L);
    }
    bool pen = (held & KEY_TOUCH) != 0;
    bool on = enabled;
#ifdef CTRPORT_TOUCH_TEST
    if (btScriptPenNow(runner, &pen, &L->px, &L->py)) {
        on = true;
        uint32_t k = bt.keys, was = L->ePrev;
        e = (CtrInputEdges) {e.held | k, e.pressed | (k & ~was), e.released | (was & ~k)};
    } else
#endif
    if (pen) {
        // Read only while touched (the panel reports 0, 0 when not); a lift keeps the last place.
        touchPosition t;
#ifdef CTRPORT_PLAY_TEST_BOOT
        if (tourTrackpadPen) t = tourTrackpadPosition;
        else
#endif
        hidTouchRead(&t);
        L->px = (int16_t) t.px;
        L->py = (int16_t) t.py;
    }
    // The menus and the SOUL see the pen through its last samples (because of the lift: Touch_pen); the
    // extension sees the newest.
    int32_t px = 0, py = 0;
    bool penWas = L->pen.pen;
    bool back = Touch_pen(&L->pen, pen, L->px, L->py, &px, &py);
    TouchOut out = {.write = -1};
    TouchMenu m = {0};
    int32_t slot = -1;
    // The same resets as the buttons': Options, a test or playback (enabled false), the buttons' own release-to-arm
    // (suppressHeld: a menu closed, a notice dismissed), and HOME, sleep or the lid, at either end.
    uint32_t apt = __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE);
    bool away = __atomic_load_n(&L->away, __ATOMIC_ACQUIRE);
    bool cut = !on || suppressHeld || away || apt != L->aptSeen;
    L->aptSeen = apt;
    // The extension (ctr_touch_ext.h) sees every sample and may claim one with no battle controller: the claim's keys
    // are the stylus's this frame, and the battle's press lets go. A battle owns the pen whatever is claimed.
    BtScope scope = btScope(runner);
    CtrTouchExtIn xin = {.runner = runner, .pen = pen, .battle = scope.controller != 0u, .px = L->px, .py = L->py,
                         .held = e.held, .pressed = e.pressed, .state = &L->ext};
    xin.reset = cut || runner->dataWin != L->extData || scope.runner != L->extScope.runner
                || scope.room != L->extScope.room || scope.controller != L->extScope.controller;
#ifdef ENABLE_WAD16
    // Off or a skipped sample can hide the start of a physical stroke from the extension.
    xin.reset |= !xin.battle && pen && !penWas && (held & KEY_TOUCH) && !(down & KEY_TOUCH);
#endif
    L->extData = runner->dataWin;
    L->extScope = scope;
    uint32_t xPulse = 0, xHold = 0;
    // Nothing claimed is merged on a reset sample (ctr_touch_ext.h): every reset, not only the input cuts.
    bool claimed = CtrTouchExt_sample(&xin, &xPulse, &xHold) && !xin.battle && !xin.reset;
    if (cut || claimed) btLetGo(L, pen);
    if (claimed) {
        out.pulse = xPulse;
        out.hold = xHold;
    } else if (!cut && (pen || L->s.pen || L->s.mode != TOUCH_IDLE || BT_SCRIPTED)) {
        // A press begun under another runner, room or battle controller is let go too (a battle's end, a game
        // over, a room restart): the menu it was in is gone even when the next one looks the same.
        if ((L->s.pen || L->s.mode != TOUCH_IDLE)
            && (scope.runner != L->scope.runner || scope.room != L->scope.room || scope.controller != L->scope.controller))
            btLetGo(L, pen);
        L->scope = scope;
        CtrBottomView view = {0.0f, 0.0f, 0.0f};
        bool shown = Battletouch_view(runner, &view);
#ifdef CTRPORT_TOUCH_TEST
        if (!shown && BT_SCRIPTED_VIEW) shown = btTestView(runner, &view);
#endif
        if (shown) btReadCh(runner, &m, &slot);
        // The slot's reader knows red only: read every SOUL kind again.
        if (m.ctx == TOUCH_CTX_DEFENCE && btMode() == 2) {
            m.soul = TOUCH_SOUL_NONE;
            btSoulCh(runner, &m);
        }
        // Defence steering keeps the arena's mapping on both pieces, so it does not jump at the seam.
        BT_ROOM_PEN(int32_t, x, y, view, px, py, shown && m.ctx == TOUCH_CTX_MENU);
        Touch_stepAt(&L->s, pen, x, y, back, &m, e.pressed, e.held, &out);
#ifdef CTRPORT_TOUCH_TEST
        if (pen || L->s.pen || L->s.mode != TOUCH_IDLE || out.pulse != 0)
            logInfo(btScriptLog, (unsigned long) bt.frame, (int) pen, (int) x, (int) y, (int) m.ctx, (unsigned long) m.id,
                    (int) m.cursor, (int) L->s.mode, (int) out.write, (int) out.sound, (unsigned long) out.pulse);
#endif
        // The hover has no sound effect, only the confirm does, to keep it consistent
        // with the game": the cursor moves silently on the pen-down, and the game's own confirm on the release is the
        // one sound. The core's sound flag is still logged in test builds.
        // The false goes through an empty asm so the compiler can't fold it into btWrite (a slot function, whose
        // bytes stay as built: its sound path is kept, only never taken).
        bool sound = false;
        __asm__("" : "+r"(sound));
        if (out.write >= 0 && slot >= 0) btWrite(runner, slot, out.write, sound);
    }
#if defined(CTRPORT_PEN_LOG) || !defined(__3DS__) || !defined(ENABLE_WAD16)
    // The pen log: the raw sample while the pen is down; at the lift, the place
    // used and whether it confirmed.
    if (pen || penWas) {
        int32_t kind = !pen ? (back ? 4 : 3) + ((out.pulse & TOUCH_KEY_Z) != 0 ? 8 : 0) : !penWas ? 0 : back ? 2 : 1;
        BT_PEN_CALL(L, (uint32_t) runner->frameCount, kind, pen ? L->px : px, pen ? L->py : py);
    } else if (L->logCount != 0) {
        BT_PEN_CALL(L, (uint32_t) runner->frameCount, -1, 0, 0);
    }
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16)
    if (pen || penWas) {
        out.pulse |= btSoulPickTap(runner, L, pen, penWas,
                                   BT_PICK_KEYS(cut || claimed, e.pressed, e.held, L->ePrev));
    }
#endif
#ifdef ENABLE_WAD16
    // Only a fresh, unowned tap is ordinary Confirm. A scene's refusal to emit a key is not permission:
    // later continuations also handle story speech, choice screens and steering outside the battle controller.
    if (!claimed && !xin.reset && scope.controller == 0 && pen && !penWas && (down & KEY_TOUCH)
        && (unsigned) L->px < 320 && (unsigned) L->py < 240
        && m.ctx == TOUCH_CTX_OFF && L->tap == 0 && (out.pulse | out.hold) == 0
        && ((e.pressed | e.held | L->ePrev) & ~TOUCH_KEY_ARROWS) == 0
        && runner->pendingRoom == -1 && !runner->shouldExit && scope.room != nullptr
        && scope.room->name != nullptr && strcmp(scope.room->name, btOverRoom) != 0 && !btSceneKind(runner)) {
        const char* story = btStoryRooms;
        while (*story && strcmp(scope.room->name, story) != 0) story += strlen(story) + 1;
        if (!*story && btChHeart(runner, L) == nullptr) out.pulse = TOUCH_KEY_Z;
    }
#endif
    TouchEdges t = Touch_edges(out.pulse, out.hold, L->tPrev);
    TouchEdges r = Touch_merge((TouchEdges) {e.held, e.pressed, e.released}, t, L->ePrev, L->tPrev);
    L->ePrev = e.held;
    L->tPrev = t.held;
#ifdef CTRPORT_TOUCH_TEST
    if (BT_SCRIPTED && (m.id != bt.lastId || r.pressed != 0)) {
        bt.lastId = m.id;
        logInfo(btScriptGame, (unsigned long) bt.frame, (unsigned long) m.id, (int) m.cursor, (int) slot, (unsigned long) r.held,
                (unsigned long) r.pressed);
    }
    if (BT_SCRIPTED && (r.held != bt.lastHeld || m.soul != 0)) {
        bt.lastHeld = r.held;
        logInfo(btScriptHeld, (unsigned long) bt.frame, (unsigned long) r.held, (int) m.soul, (long) m.soulX, (long) m.soulY,
                (long) m.soulStep);
    }
#endif
    return (CtrInputEdges) {r.held, r.pressed, r.released};
}

// ===[ The slot's CtrInput_take wrap ]===

// The slot's CtrInput_take wrap: a branch to btTake, then Battletouch_take2 (same arguments, same return). Its pad to
// its old size (0x8ac B) is now part of the battletouch hole (late_reserve.ld), which
// keeps every later symbol where it was.
#define BT_UNUSED __attribute__((unused))
__attribute__((naked, noinline, section(".text.battletouch_late")))
CtrInputEdges __wrap_CtrInput_take(BT_UNUSED const CtrInputMap* map, BT_UNUSED uint32_t held, BT_UNUSED uint32_t down,
                                   BT_UNUSED bool enabled, BT_UNUSED bool suppressHeld, BT_UNUSED CtrInputStats* stats) {
    __asm__("b Battletouch_tapTakeT\n"); // btTapTakeU, then btTapTake, btTakeM, btTake (the file's end), take2
}

// The options-page cursor and modal state (3DS Options).
static struct {
    uint8_t pageRow;
    bool onPage;
} btm BT_STATE;

// battlesplit's Layout setting (its strong definitions replace these where it is linked; then gc-sections drops these).
__attribute__((weak, noinline, section(".text.battletouch_unused"))) int32_t CtrBattlesplit_setting(void) {
    return 0;
}
__attribute__((weak, noinline, section(".text.battletouch_unused"))) void CtrBattlesplit_setSetting(int32_t value) {
    (void) value;
}

// ===[ The options menu's battle settings: their text, and optmenu's state ]===
//
// The 3DS Options page (the file's end) shows them. UNDERTALE's compiler launcher (tools/buildcache/builderx_compile.py)
// routes optKeysHeard's call of optKeys and optComposeShown's call of optCompose there, and names the originals, optRow
// and the menu's state for it.

// optmenu's OptRow, and the first fields of its OptState (ctr_optmenu.c checks both at its end).
typedef struct {
    const char* label;
    const char* value;
    const char* help;
    bool dis;
} ObRow;
typedef struct {
    uint32_t pointers[4]; // menu, spareBase, shownBase, restore (32-bit pointers)
    uint8_t page;   // 0: the main page
    uint8_t cur[4]; // each page's cursor; [0] the main page's
    uint8_t scr;
    uint8_t pref;
    bool placed;
    bool dirty;     // the page is drawn again at the frame's flush
} ObState;
_Static_assert(__builtin_offsetof(ObState, page) == 16 && __builtin_offsetof(ObState, cur) == 17 &&
               __builtin_offsetof(ObState, dirty) == 24 && (sizeof(void*) != 4 || __builtin_offsetof(ObRow, dis) == 12),
               "optmenu's layout");
extern ObState CtrOptbattle_state;
void CtrOptbattle_row(const CtrMenu* menu, uint32_t page, uint32_t i, ObRow* r);
CtrMenuAction CtrOptbattle_keysOriginal(CtrMenu* menu, u32 down);
void CtrOptbattle_composeOriginal(const CtrMenu* menu, uint16_t* fb);
bool CtrLegal_shown(void);

// Our rows' text, NUL-separated in this order (stylus values/help in stored battle_touch order, not selector order).
enum { OB_ORIGINAL, OB_SPLIT, OB_HLP_SPLIT, OB_OFF, OB_MENUS, OB_SOUL, OB_HLP_OFF, OB_HLP_MENUS };
static const char obText[] BT_RO3 = "< Original >\0< 3DS Mode >\0Enemies on top. Box, HP and buttons below.\0"
                                    "< Off >\0< Menus >\0< Menus and SOUL >\0"
                                    "Battles use the buttons only.\0Tap the battle buttons and menus.";

static BT_CODE3 const char* obNth(uint32_t i) {
    const char* s = obText;
    for (; i != 0; i--) s += strlen(s) + 1;
    return s;
}

// ===[ The stylus hints' line and colours ]===
// The line is the Battle stylus row's help; the glyphs come from the options menu's table (CtrOptmenu_glyphs, filled at
// room loads), so there is no card or texture-cache read, and a line is drawn only when every glyph in it is there.
#ifdef __3DS__
#define BT_TRACKPAD_HINT_RO UT_COLD_TEXT_CONST(btdrag)
#else
#define BT_TRACKPAD_HINT_RO
#endif
static const char btHintTrackpad[] BT_TRACKPAD_HINT_RO = "Tap menus. Drag anywhere to move the SOUL.";

#define BT_HINT_FADE 30                  // the last 1 s
#define BT_GLYPH_SET 0x8000u             // optmenu's OPT_GLYPH_SET: every texel of the slot is in its rows

enum { BT_HINT_OFF, BT_HINT_LOG = 3, BT_HINT_BOTTOM }; // hintWhere: not up, one log line, the bottom band

extern const uint16_t CtrOptmenu_glyphs[96][12]; // optmenu's optGlyphs (an alias at ctr_optmenu.c's end)
extern bool CtrScreens_otherOff, CtrScreens_topBacklightOff;
bool CtrScreens_benchLaunched(void);
void CtrLog_beginConsole(void);
void CtrLog_endConsole(void);
bool CtrLog_panelTaken(void);
void __real_CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo);
void Battletouch_pacerSwap(gfxScreen_t screen, bool hasStereo);
void Battletouch_swapSafe(gfxScreen_t screen, bool hasStereo); // the stylus hint's (hintsafe's, the section's end)

// The opening line's log format, where the stats and log own the Bottom.
static const char btHintLog[] BT_RO4 = "%.*s\n";

// Every glyph of the published line's first len characters is in the menu's table.
static BT_CODE4 bool btHintLoaded(uint32_t len) {
    const char* s = btHintTrackpad;
    for (uint32_t i = 0; len > i; i++) {
        uint32_t ch = (uint8_t) s[i];
        if (ch != ' ' && (ch - 33u >= 94u || (__atomic_load_n(&CtrOptmenu_glyphs[ch - 31u][0], __ATOMIC_RELAXED) & BT_GLYPH_SET) == 0))
            return false;
    }
    return true;
}

// The frames' swap (heldslow's wrap continues here, then to the real swap; ctr_frame_pacer.c's define). The menus' lit
// and put-out buttons are drawn by touchui's draw hook (CtrBattletouch_menuLook), not here.
BT_CODE4 void Battletouch_pacerSwap(gfxScreen_t screen, bool hasStereo) {
    Battletouch_swapSafe(screen, hasStereo); // the stylus hint's paint, then the real swap
}

// ===[ The stylus hint, once a session ]===
//
// The Battle stylus row's help line (Menus: its first sentence) as a reminder that the stylus is on. This is its session
// state, its --ini key and its paint; hintsafe (below) decides when and where it shows. Nothing is read from or written to
// settings.ini for it: an older build's touch_hint_seen is ignored.
// - Armed for the session at launch (the first settings read, btHintLoad). A test (bench) launch keeps it off unless its
//   arguments carry --ini touch_hint=1 (that run only, never stored): the argument can only turn it on, and only there.
// - Colour: libctru's console text (console.c colorTable[7], the default console's foreground: 0xC618 RGB565),
//   bit-replicated for BGR8 (198, 195, 198), faded from there to 0.
// BtLive's fields: hintWhere the place it is up (0: not up), hintLevel its brightness (the GSP thread's paint reads both,
// and hintLen), hintLit the top screen lit for the FIRE prompt.
#define BT_HS_CODE __attribute__((noinline, section(".text_battletouchhint")))
#define BT_HS_LINK __attribute__((used, noinline, section(".text_battletouchhint")))
#define BT_HS_RO __attribute__((section(".rodata_battletouchhint")))
#define BT_HINT_ROW 171         // the bottom's cell top row (12 rows): the black band above the HP row
#define BT_HINT_MARGIN 2        // px around the cell that must be black too
#define BT_HINT_565 0xC618u     // libctru console.c colorTable[7] (defaultConsole's fg 7): the console's text
#define BT_HINT_C8(v, bits) ((v) << (8 - (bits)) | (v) >> (2 * (bits) - 8)) // a 5- or 6-bit channel to 8 bits
#define BT_HINT_R8 BT_HINT_C8(BT_HINT_565 >> 11, 5)
#define BT_HINT_G8 BT_HINT_C8(BT_HINT_565 >> 5 & 63u, 6)
#define BT_HINT_B8 BT_HINT_C8(BT_HINT_565 & 31u, 5)
#define BT_HINT_IW(len) (7u * (len) - 5u) // the line's ink width: 7 px a glyph, 2 for its last ('.')
_Static_assert(BT_HINT_R8 == 198 && BT_HINT_G8 == 195 && BT_HINT_B8 == 198, "0xC618 bit-replicated");
_Static_assert(((BT_HINT_R8 >> 3) << 11 | (BT_HINT_G8 >> 2) << 5 | BT_HINT_B8 >> 3) == BT_HINT_565, "and back");
enum { BT_HS_UNSET, BT_HS_ARMED, BT_HS_DONE, BT_HS_BENCH }; // bt.hintSeen: this session's hint

static const char btHintKey[] BT_HS_RO = "touch_hint";

// --ini touch_hint=N (the first slot's override wrap, after battle_touch): 1 arms a bench launch's hint; 0, or any
// launch that isn't a bench one, leaves it as it is. Read after the settings (main.c: CtrDisplay_load, then
// applyIniOverrides).
static BT_HS_LINK bool btHintOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    char key[64];
    int v;
    if (sscanf(line, btKeyFmt, key, &v) != 2 || strcmp(key, btHintKey) != 0) return __real_benchfidOverride(settings, line, caps);
    if (v == 1 && bt.hintSeen == BT_HS_BENCH) bt.hintSeen = BT_HS_ARMED;
    return 1u >= (uint32_t) v;
}

#ifdef CTRPORT_TOUCH_TEST
// Test builds: touchhint.txt in the game folder ("touch_hint=1") goes through the --ini override, for emulator runs
// (no launch arguments there).
static const char btHintTestPath[] BT_HS_RO = CTRPORT_GAME_DIR "/touchhint.txt";
static const char btHintTestUp[] BT_HS_RO = "[touch] hint up f=%lu where=%d len=%d bottom=%d\n";
static const char btHintTestArmed[] BT_HS_RO = "[touch] hint session=%d\n";
#define BT_HS_TEST(...) logInfo(__VA_ARGS__)
#else
#define BT_HS_TEST(...) ((void) 0)
#endif
// screens' settings read (battletouch's link, at boot and before each save): the session's state, once.
static BT_HS_LINK void btHintLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    __real_benchfidLoad(settings, path, caps);
    if (bt.hintSeen != BT_HS_UNSET) return;
    bt.hintSeen = CtrScreens_benchLaunched() ? BT_HS_BENCH : BT_HS_ARMED;
#ifdef CTRPORT_TOUCH_TEST
    FILE* f = bt.hintSeen == BT_HS_BENCH ? fopen(btHintTestPath, btModeR) : nullptr;
    if (f != nullptr) {
        char line[32];
        if (fgets(line, sizeof(line), f) != nullptr) btHintOverride(settings, line, caps);
        fclose(f);
    }
    BT_HS_TEST(btHintTestArmed, (int) bt.hintSeen);
#endif
}

// v / 255 for v below 65535, by shifts (the colour's scaling: 198 * 255 at most).
#define BT_HINT_DIV255(v) (((v) + 1u + ((v) >> 8)) >> 8)

// The published line's first len characters into a framebuffer (columns of 240 rows, the bottom row first; bpp
// 2 RGB565, 3 BGR8), its cell's left column x0 and top row y, at level (0-255), its glyphs' pixels only, then written
// back for the LCD. With check, first the cell and BT_HINT_MARGIN px around it must be 0 in every byte apart from the
// line's own pixels (a frame the line was painted into before stays its own). False, and nothing written, if not, or
// if a glyph isn't in the menu's table (never half a line).
static BT_HS_CODE bool btHintDraw(uint8_t* fb, uint32_t bpp, uint32_t x0, uint32_t y, uint32_t len, uint32_t level,
                                  bool check) {
    if (!btHintLoaded(len)) return false;
    const char* s = btHintTrackpad;
    uint32_t column = 240u * bpp, w = BT_HINT_IW(len) + 2u * BT_HINT_MARGIN;
    uint8_t* cols = fb + (x0 - BT_HINT_MARGIN) * column;     // the band's first column
    uint8_t* top = cols + (239u - y + BT_HINT_MARGIN) * bpp; // and its top row there
    uint32_t r = BT_HINT_DIV255(BT_HINT_R8 * level), g = BT_HINT_DIV255(BT_HINT_G8 * level);
    uint32_t b = BT_HINT_DIV255(BT_HINT_B8 * level);
    uint32_t c565 = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
    uint8_t col[3] = {(uint8_t) (bpp == 2u ? c565 : b), (uint8_t) (bpp == 2u ? c565 >> 8 : g), (uint8_t) r};
    if (check) GSPGPU_InvalidateDataCache(cols, w * column);
    for (uint32_t pass = check ? 0u : 1u; 2u > pass; pass++) {
        // Band column k is the line's column k - BT_HINT_MARGIN: glyph q - 1's column d (q 0: before the line), and
        // glyph q - 2's column d + 7 while d + 7 is in its 9 (glyphs reach 2 px into the next cell).
        for (uint32_t k = 0, q = 0, d = 7u - BT_HINT_MARGIN; w > k; k++) {
            uint32_t ink = 0;
            for (uint32_t i = q + 1u, e = d; i-- != 0u && 9u > e; e += 7u) {
                if (i == 0u || i > len || s[i - 1u] == ' ') continue;
                const uint16_t* gl = CtrOptmenu_glyphs[(uint8_t) s[i - 1u] - 31u];
                for (uint32_t gy = 0; 12u > gy; gy++) ink |= (gl[gy] >> e & 1u) << (gy + BT_HINT_MARGIN);
            }
            if (++d == 7u) d = 0, q++;
            uint8_t* p = top + k * column;
            for (uint32_t row = 0; 12u + 2u * BT_HINT_MARGIN > row; row++, p -= bpp) {
                bool on = ink >> row & 1u;
                for (uint32_t n = 0; bpp > n; n++) {
                    if (pass == 0u && !on && p[n] != 0u) return false;
                    if (pass != 0u && on) p[n] = col[n];
                }
            }
        }
    }
    GSPGPU_FlushDataCache(cols, w * column);
    return true;
}

// Flowey's steering lesson (the opening's), painted and put out by hintsafe.
#define BT_HI_CODE __attribute__((noinline, section(".text_battletouchhint_intro")))
#define BT_HI_RO __attribute__((section(".rodata_battletouchhint_intro")))
#define BT_HI_IN __attribute__((always_inline)) inline
enum { BT_HS_SOUL_SHOWN = BT_HS_BENCH + 1, BT_HS_SOUL_DONE };
enum { BT_HINT_NORMAL, BT_HINT_INTRO_WAIT, BT_HINT_INTRO_MOVE };
static const char btHintDragSoul[] BT_HI_RO = "Drag anywhere to move the SOUL.";
enum { BT_HINT_MENU_LEN = 10, BT_HINT_DRAG_LEN = sizeof(btHintDragSoul) - 1 };

#ifdef CTRPORT_STEERED_SCENE_ROUTE
int32_t Battletouch_hintIntro(Runner* runner);
#else
#define Battletouch_hintIntro(runner) BT_HINT_NORMAL
#endif

static BT_HI_IN const char* btHintSoulText(uint32_t len) {
    if (len == BT_HINT_DRAG_LEN) return btHintDragSoul;
    return nullptr;
}

static BT_HI_CODE bool btHintGlyphs(uint32_t len) {
    const char* s = btHintSoulText(len);
    if (s == nullptr) return btHintLoaded(len);
    for (; *s != '\0'; s++) {
        uint32_t ch = (uint8_t) *s;
        if (ch != ' ' && (ch - 33u >= 94u || (__atomic_load_n(&CtrOptmenu_glyphs[ch - 31u][0], __ATOMIC_RELAXED) & BT_GLYPH_SET) == 0))
            return false;
    }
    return true;
}

// Where the opening's line goes: nowhere without the stylus's view, or with the game below and Other screen Off.
static BT_HI_IN uint32_t btHintIntroPlace(Runner* runner) {
    CtrBottomView view;
    if (!CtrLayout_bottomView(runner, &view)) return BT_HINT_OFF;
    if (CtrScreens_onBottom) return CtrScreens_otherOff ? BT_HINT_OFF : BT_HINT_LOG;
    return CtrScreens_game != 0 ? BT_HINT_LOG : BT_HINT_BOTTOM;
}

// The three launch lessons share picture writers; yellow has its own native shot completion.
#define BT_FIRE_CODE __attribute__((noinline, noipa, used)) UT_COLD_TEXT(btdrag)
// used: since bluejump only btFireLine (by its assembler name) reads it.
static const char btFireText[] __attribute__((used)) UT_COLD_TEXT_CONST(btdrag) = "FIRE: Tap screen or press L/R or ";
// BT_JUMP_LEN: bluejump's line ("Flick the stylus up to jump."). BT_FIRE_TAG: the
// hint's length (hintLen) while the prompt is up, which no stylus hint line has (the prompt's own length once matched
// "Drag anywhere to move the SOUL.", so its length alone can't tell them apart).
enum { BT_FIRE_LEN = sizeof(btFireText) - 1, BT_FIRE_MAX = BT_FIRE_LEN + sizeof("START") - 1, BT_JUMP_LEN = 28,
       BT_FIRE_TAG = BT_FIRE_MAX, BT_FIRE_IDLE_TOP = 5, BT_FIRE_IDLE_BOTTOM, BT_FIRE_CONSOLE_BOTTOM, BT_FIRE_DARK_BOTTOM };
_Static_assert((int) BT_FIRE_TAG != (int) BT_HINT_MENU_LEN && (int) BT_FIRE_TAG != (int) BT_HINT_DRAG_LEN
               && BT_FIRE_TAG != sizeof(btHintTrackpad) - 1,
               "the prompt's hintLen is no stylus hint's");
enum { BT_LINE_MAX = sizeof(btHintTrackpad) - 1, BT_RAW_LABEL = 64, BT_TUTORIAL_LABEL = 80,
       BT_MENU_LABEL = 0x7D, BT_GENERAL_LABEL, BJ_LABEL };
enum { HS_GENERAL = 1, HS_BLUE = 2, HS_YELLOW = 4, HS_LESSONS = 7 };
_Static_assert(BT_LINE_MAX >= (int) BT_FIRE_MAX && 7 * BT_LINE_MAX + 6 <= 320, "prompt band fits Bottom");
enum { BT_FIRE_CACHE = 1, BT_FIRE_IDLE_ONLY = 2, BT_FIRE_CLEAR = 4 };
enum { BT_FIRE_RELEASE_CLEAR = 1, BT_FIRE_RELEASE_OFF = 2 };
// Label (7 bits), remaining fade (5 bits), and for the console's receipt only, the Top screen bit.
static struct {
    uint16_t want, console;
} btPrompt
#ifdef __3DS__
    __attribute__((section(".bss_btdrag_late,\"aw\",%nobits @")))
#endif
    ;
static bool btDrFireFight(Runner* runner);
static bool bjBlueLesson(Runner* runner);
static bool bjSoulBlue(Runner* runner);  // bluehint: the SOUL blue in the dodging turn (bluejump's late section)
bool CtrMidfight_splitShown(void);
bool CtrDimlight_rosalinaHeld(void);
extern bool CtrScreens_noticeShown;


#define BT_UIFIX5 __attribute__((noinline, noipa, used, section(".text_uifix5")))
extern const char CtrBtnprompt_rowNames[MAP_ROW_START + 1][8];
extern uint8_t CtrBtnprompt_liveRows[3];
uint8_t CtrBtnprompt_rawConfirm(void);
_Static_assert(BT_HINT_FADE <= 31, "prompt receipt stores the shared fade");
_Static_assert(7 * BT_FIRE_MAX + 2 <= 320, "FIRE must fit either screen");

static unsigned btFireLine(char line[BT_LINE_MAX], unsigned label); // the hint section's end

static BT_UIFIX5 bool btPromptGlyphs(unsigned label) {
    char line[BT_LINE_MAX];
    unsigned len = btFireLine(line, label);
    for (unsigned i = 0; i < len; ++i) {
        unsigned ch = line[i];
        if (ch != ' ' && !(__atomic_load_n(&CtrOptmenu_glyphs[ch - 31u][0], __ATOMIC_RELAXED) & BT_GLYPH_SET))
            return false;
    }
    return true;
}

static inline __attribute__((always_inline)) unsigned hsLevel(unsigned fade) {
    return fade * (510u / BT_HINT_FADE) >> 1;
}

static inline __attribute__((always_inline)) unsigned btPromptColour(unsigned bpp, unsigned fade) {
    unsigned level = hsLevel(fade);
    unsigned r = BT_HINT_DIV255(BT_HINT_R8 * level), g = BT_HINT_DIV255(BT_HINT_G8 * level);
    unsigned b = BT_HINT_DIV255(BT_HINT_B8 * level);
    return bpp == 2 ? (r >> 3) << 11 | (g >> 2) << 5 | b >> 3 : r << 16 | g << 8 | b;
}

static BT_UIFIX5 bool btPromptPaintAt(uint8_t* fb, unsigned width, unsigned bpp, unsigned y, unsigned flags,
                                      unsigned label, int dx, unsigned fade, unsigned oldFade) {
    char line[BT_LINE_MAX];
    unsigned len = btFireLine(line, label);
    unsigned bandWidth = 7u * len + 2u;
    bool clear = (flags & BT_FIRE_CLEAR) != 0;
    unsigned colour = btPromptColour(bpp, fade), oldColour = btPromptColour(bpp, oldFade);
    const uint8_t ink[] = {(uint8_t) colour, (uint8_t) (colour >> 8), (uint8_t) (colour >> 16)};
    unsigned stride = 240u * bpp;
    uint8_t* band = fb + ((int) ((width - bandWidth) / 2u) + dx) * (int) stride;
    if (flags & BT_FIRE_CACHE) GSPGPU_InvalidateDataCache(band, bandWidth * stride);
    if (flags & BT_FIRE_IDLE_ONLY) {
        for (unsigned x = 0; x < bandWidth; ++x) {
            const uint8_t* p = band + x * stride + (239u - y) * bpp;
            for (unsigned row = 0; row < 12u; ++row, p -= bpp) {
                bool black = true, ours = true;
                for (unsigned b = 0; b < bpp; ++b) {
                    black &= p[b] == 0;
                    ours &= p[b] == (uint8_t) (oldColour >> (8u * b));
                }
                if (!black && !ours) return false;
            }
        }
    }
    for (unsigned i = 0; i < len; ++i) {
        unsigned ch = line[i];
        if (ch == ' ') continue;
        const uint16_t* glyph = CtrOptmenu_glyphs[ch - 31u];
        uint8_t* top = band + i * 7u * stride + (239u - y) * bpp;
        for (unsigned row = 0; row < 12u; ++row, top -= bpp) {
            for (unsigned x = 0; x < 9u; ++x) {
                if (!(glyph[row] & (1u << x))) continue;
                uint8_t* p = top + x * stride;
                if (clear && memcmp(p, ink, bpp) != 0) continue;
                for (unsigned b = 0; b < bpp; ++b) p[b] = clear ? 0 : ink[b];
            }
        }
    }
    if (flags & BT_FIRE_CACHE) GSPGPU_FlushDataCache(band, bandWidth * stride);
    return true;
}

static BT_UIFIX5 bool btFirePaintLive(uint8_t* fb, unsigned width, unsigned bpp, unsigned y, unsigned flags) {
    const unsigned top = width == 400u ? 0x8000u : 0u;
    unsigned old = btPrompt.console;
    if (flags & BT_FIRE_CLEAR) {
        if (old == 0u) return true;
        if ((old & 0x8000u) != top) return false;
        btPrompt.console = 0;
        return btPromptPaintAt(fb, width, bpp, y, flags, old & 127u, 0, (old >> 7) & 31u, 0);
    }
    unsigned ink = __atomic_load_n(&btPrompt.want, __ATOMIC_ACQUIRE);
    if (old != 0u && (old & 0x8000u) == top && (old & 127u) != (ink & 127u)) {
        btPromptPaintAt(fb, width, bpp, y, BT_FIRE_CACHE | BT_FIRE_CLEAR, old & 127u, 0, (old >> 7) & 31u, 0);
        old = btPrompt.console = 0;
    }
    unsigned oldFade = (old & 0x8000u) == top ? (old >> 7) & 31u : 0u;
    if (!btPromptPaintAt(fb, width, bpp, y, flags, ink & 127u, 0, ink >> 7, oldFade)) return false;
    btPrompt.console = (uint16_t) (top | ink);
    return true;
}

static BT_FIRE_CODE bool btFireIdle(Runner* runner, uint8_t where, bool clear) {
    gfxScreen_t screen = where == BT_FIRE_IDLE_TOP ? GFX_TOP : GFX_BOTTOM;
    if (CtrScreens_game == screen || CtrMidfight_splitShown() || CtrScreens_noticeShown ||
        CtrArgui_state.menuIsOpen || CtrDimlight_rosalinaHeld() || !CtrPacer_screenReady(screen)) return false;
    CtrLog_beginConsole();
    unsigned bpp = CtrRgb8_consoleBpp(screen);
    u16 rows = 0, columns = 0;
    uint8_t* fb = bpp ? CtrRgb8_peekShown(screen, GFX_LEFT, &rows, &columns) : nullptr;
    bool painted = fb != nullptr && rows == 240u && columns == (screen == GFX_TOP ? 400u : 320u) &&
                   btFirePaintLive(fb, columns, bpp, BT_HINT_ROW, BT_FIRE_CACHE | (clear ? BT_FIRE_CLEAR : BT_FIRE_IDLE_ONLY));
    CtrLog_endConsole();
    if (painted && screen == GFX_TOP && CtrScreens_otherOff) {
        BtLive* L = bt.live;
        if (clear && L->hintLit) CtrDimlight_topBacklight(runner->renderer, true);
        else if (!clear && CtrScreens_topBacklightOff) {
            L->hintLit = true;
            CtrDimlight_topBacklight(runner->renderer, false);
        }
    }
    return painted;
}

// The idle bottom advertiser shares the existing provider. Its callback gets
// a borrowed spare page after the renderer verifies it has no gameplay.
static BT_FIRE_CODE CtrBottomIdleAction btFireBottomUpdate(void* user, Runner* runner, bool eligible, uint32_t generation) {
    (void) user;
    (void) runner;
    (void) generation;
    static uint16_t previous;
    BtLive* L = bt.live;
    if (!eligible || L == nullptr || L->hintWhere != BT_FIRE_IDLE_BOTTOM) return CTR_BOTTOM_IDLE_DIM;
    uint16_t ink = __atomic_load_n(&btPrompt.want, __ATOMIC_ACQUIRE);
    bool dirty = ink != previous;
    previous = ink;
    return dirty ? CTR_BOTTOM_IDLE_DIRTY : CTR_BOTTOM_IDLE_KEEP;
}

static bool hsIdlePaint(const CtrBottomPaintSurface* surface);
static BT_FIRE_CODE bool btFireBottomPaint(void* user, const CtrBottomPaintSurface* surface) {
    (void) user;
    return hsIdlePaint(surface);
}
static bool hsIdlePublish(void* user);
static const CtrBottomIdlePainter btFireBottomPainter UT_COLD_TEXT_CONST(btdrag) = {
    .update = btFireBottomUpdate, .paint = btFireBottomPaint, .publish = hsIdlePublish,
};

// The BGR8 console already owns the idle scanout page, so borrow that page
// directly. An Original twin or trackpad has its own Bottom content.
bool CtrLayout_originalPad(const Renderer* renderer);
bool CtrLayout_originalTwin(const Renderer* renderer);
Result CtrDimlight_bottomOffInit(void);
Result CtrDimlight_powerOn(u32 screen);
Result CtrDimlight_powerOff(u32 screen);
extern bool CtrScreens_sharedBacklight;
bool __real_CtrArgui_keepLit(u32 screen);
#define BT_FIRE_FIX __attribute__((noinline, noipa, used, section(".text_uifix4")))
static BT_FIRE_FIX void btFireReleaseBottom(Runner* runner, BtLive* L, bool nextDarkPrompt);

bool CtrBattletouch_keepLit(u32 screen);
BT_FIRE_FIX bool CtrBattletouch_keepLit(u32 screen) {
    const BtLive* L = bt.live;
    return __real_CtrArgui_keepLit(screen) ||
           (screen == GSPLCD_SCREEN_BOTTOM && L != nullptr &&
            __atomic_load_n(&L->hintWhere, __ATOMIC_ACQUIRE) == BT_FIRE_DARK_BOTTOM &&
            __atomic_load_n(&L->hintY, __ATOMIC_ACQUIRE) != 0);
}

static BT_FIRE_FIX bool btFireDarkBottom(Runner* runner, bool clear) {
    BtLive* L = bt.live;
    if (clear) {
        // Drop the claim before the screen wrapper sees Off. Keep the clear
        // and the light request separately from the hint's retired state.
        L->fireBottomRelease |= BT_FIRE_RELEASE_CLEAR | (L->hintLit ? BT_FIRE_RELEASE_OFF : 0u);
        __atomic_store_n(&L->hintY, 0, __ATOMIC_RELEASE);
        btFireReleaseBottom(runner, L, false);
        return !(L->fireBottomRelease & BT_FIRE_RELEASE_CLEAR);
    }
    if (CtrLayout_originalPad(runner->renderer) || CtrLayout_originalTwin(runner->renderer))
        return false;
    bool painted = btFireIdle(runner, BT_FIRE_CONSOLE_BOTTOM, false);
    if (CtrScreens_game != GFX_TOP || !CtrScreens_otherOff || CtrMidfight_splitShown() ||
        CtrScreens_noticeShown || CtrArgui_state.menuIsOpen || CtrDimlight_rosalinaHeld() ||
        CtrScreens_sharedBacklight) return painted;
    if (painted) {
        L->fireBottomRelease = 0; // the new paint and light claim supersede the old prompt
        if (!L->hintLit) {
            L->hintLit = true; // record the request even if dimlight has to retry it
            if (R_SUCCEEDED(CtrDimlight_bottomOnInit())) {
                CtrDimlight_powerOn(GSPLCD_SCREEN_BOTTOM);
                gspLcdExit();
            }
        }
    }
    return painted;
}

static BT_FIRE_FIX uint8_t btFireWhere(void) {
    if (CtrMidfight_splitShown()) return BT_HINT_BOTTOM;
    if (CtrScreens_game == GFX_BOTTOM) return CtrScreens_otherOff ? BT_HINT_OFF : BT_FIRE_IDLE_TOP;
    if (!CtrScreens_otherOff) return BT_FIRE_CONSOLE_BOTTOM;
    return gfxGetScreenFormat(GFX_BOTTOM) == GSP_BGR8_OES ? BT_FIRE_DARK_BOTTOM : BT_FIRE_IDLE_BOTTOM;
}

static BT_FIRE_FIX bool btFireIdleWithBacklight(Runner* runner, uint8_t where, bool clear) {
    return where == BT_FIRE_DARK_BOTTOM ? btFireDarkBottom(runner, clear) : btFireIdle(runner, where, clear);
}

#define BT_MF_CODE __attribute__((noinline, noipa, used, section(".text_metfire")))
extern void* const CtrBottomPaint_logState[5]; // ctr_log.c: consoleEnabled, consoleQueued, consoleLock, consoleHeld, printedFramebuffer
void __real_CtrLog_endConsole(void);
void __wrap_CtrLog_endConsole(void);
Result __real_CtrRgb8_flushPrinted(const void* fb, u32 packedBytes);
Result __wrap_CtrRgb8_flushPrinted(const void* fb, u32 packedBytes);

// A console use: counted once the stylus's state exists (the prompt's cache is in it).
static BT_MF_CODE void btMfConsoleUsed(void) {
    BtLive* L = __atomic_load_n(&bt.live, __ATOMIC_ACQUIRE);
    if (L != nullptr) __atomic_add_fetch(&L->conGen, 1u, __ATOMIC_SEQ_CST);
}

// Counted before the lock is let go: a paint holding it sees every use that ended before it (CtrLog_endConsole).
BT_MF_CODE void __wrap_CtrLog_endConsole(void) {
    btMfConsoleUsed();
    __real_CtrLog_endConsole();
}

// The writer's flush of a page it printed on: counted before the writer lets the page go (printedFramebuffer null).
BT_MF_CODE Result __wrap_CtrRgb8_flushPrinted(const void* fb, u32 packedBytes) {
    Result result = __real_CtrRgb8_flushPrinted(fb, packedBytes);
    btMfConsoleUsed();
    return result;
}

static BT_MF_CODE bool btMfClaim(void) {
    volatile u32* queued = CtrBottomPaint_logState[1];
    void** printed = CtrBottomPaint_logState[4];
    RecursiveLock* lock = CtrBottomPaint_logState[2];
    if (__atomic_load_n(queued, __ATOMIC_ACQUIRE) != 0 || __atomic_load_n(printed, __ATOMIC_ACQUIRE) != nullptr ||
        RecursiveLock_TryLock(lock) != 0)
        return false;
    if (__atomic_load_n(queued, __ATOMIC_ACQUIRE) != 0 || __atomic_load_n(printed, __ATOMIC_ACQUIRE) != nullptr) {
        RecursiveLock_Unlock(lock);
        return false;
    }
    ++*(int32_t*) CtrBottomPaint_logState[3];
    return true;
}

static BT_FIRE_FIX void btFireReleaseBottom(Runner* runner, BtLive* L, bool nextDarkPrompt) {
    if (CtrScreens_game != GFX_TOP || CtrMidfight_splitShown() ||
        CtrLayout_originalPad(runner->renderer) || CtrLayout_originalTwin(runner->renderer)) {
        L->fireBottomRelease = 0;
        return;
    }
    if (!CtrScreens_otherOff || CtrScreens_sharedBacklight || __real_CtrArgui_keepLit(GSPLCD_SCREEN_BOTTOM))
        L->fireBottomRelease &= ~BT_FIRE_RELEASE_OFF;
    if (CtrScreens_noticeShown || CtrArgui_state.menuIsOpen || !CtrPacer_screenReady(GFX_BOTTOM)) return;
    if (CtrRgb8_consoleBpp(GFX_BOTTOM) != 3u) {
        // The old console page is gone, but we may still own the light.
        L->fireBottomRelease &= ~BT_FIRE_RELEASE_CLEAR;
    }
    // A new dark prompt takes over on its first paint. Until it does, keep
    // the old request in case that prompt ends before it gets a console page.
    if (nextDarkPrompt || CtrDimlight_rosalinaHeld()) return;
    uint8_t release = L->fireBottomRelease;
    if ((release & BT_FIRE_RELEASE_CLEAR) && btFireIdle(runner, BT_FIRE_CONSOLE_BOTTOM, true))
        release &= ~BT_FIRE_RELEASE_CLEAR;
    L->fireBottomRelease = release & ~BT_FIRE_RELEASE_OFF;
    if (release & BT_FIRE_RELEASE_OFF) {
        // Dimlight owns retries once it receives the request.
        if (R_SUCCEEDED(CtrDimlight_bottomOffInit())) {
            CtrDimlight_powerOff(GSPLCD_SCREEN_BOTTOM);
            gspLcdExit();
        }
    }
}

// ===[ hintsafe: no stylus hint where anything can draw over it ]===
// The Runner_step chain's link (CTR_STEP_AFTER_BATTLETOUCH's Battletouch_stepSafe) and the frames' swap
// (Battletouch_pacerSwap's Battletouch_swapSafe) name hsStep and hsSwap by the assembler aliases below. Its own
// appended section, called through those aliases only.
// - The menu hint and Flowey's SOUL line (btHintSoulText) are painted only on a band (the line and 2 px around
//   it) that is black on the finished frame; the first swap that finds it taken puts the hint out and is
//   logged. A menu hint refused (that, or the battle's box reaching its place) stays out to the end of the menu turn.
// - The first pen-down in the field (a defence stroke, or a pad stroke) puts a shown SOUL line out at once, before the
//   pen's SOUL shows, and keeps one never shown out for the rest of the phase (not a refusal: not logged).
// - A refused hint is logged once a battle, even when its phase or battle ends before the next Step.
// - A console page keeps the log above its tip under the console lock, and gives those rows back after a clear.
// - General, blue and yellow each spend one visible showing per launch. Real input to general/blue, or a native
//   shot for yellow, starts the shared rundown only if that lesson actually reached a display.
#define HS_CODE __attribute__((noinline, noipa, used, section(".text_hintsafe")))
// The FIRE prompt's global rule, in its own late area (late_reserve.ld's .late.text.hintsafe2).
#define HS_CODE2 __attribute__((noinline, noipa, used, section(".text_hintsafe2")))
#define HS_RO __attribute__((section(".rodata_hintsafe_in_text")))
#ifdef __3DS__
#define HS_BSS __attribute__((section(".bss_hintsafe,\"aw\",%nobits @")))
#define HS_BSS2 __attribute__((section(".bss_hintsafe2,\"aw\",%nobits @")))
// main.c's log console, reached by the symbol at its end (the console's address plus 4).
extern const unsigned char CtrScreens_logConsole4[]; // main.c

static HS_CODE PrintConsole* hsLog(void) {
    uintptr_t at = (uintptr_t) CtrScreens_logConsole4;
    __asm__("" : "+r"(at));
    return (PrintConsole*) (at - 4u);
}
#else
#define HS_BSS
#define HS_BSS2
PrintConsole* hsLog(void); // the host test's
#endif
static const char hsDrawnOver[] HS_RO = "Touch hint not shown: something is drawn where it goes.\n";
static const char hsBoxOver[] HS_RO = "Touch hint not shown: the battle box reaches its place.\n";
// The last controller whose refusal was logged; owed is a deferred console clear (1 Top, 2 Bottom).
static struct {
    uint32_t battle, controller, owner;
    uint8_t logged : 1, openingClosed : 1, owed : 2, pen : 1, introOff : 1, blueClosed : 1, yellowClosed : 1;
    uint8_t logFull, logKeep, tip, fade;
    const Room* room;
} hsState HS_BSS;
// The epoch owns a line at one place. A take or dismissal can fence first sight without cancelling a shown line.
enum { HS_TAKING = 8u, HS_FIRST_VETO = 16u, HS_EPOCH_STEP = 32u };
#define HS_EPOCH_MASK (~(uint32_t) (HS_EPOCH_STEP - 1u))
static uint32_t hsReceipt HS_BSS2;
static inline uint32_t hsEpoch(void) { return __atomic_load_n(&hsReceipt, __ATOMIC_ACQUIRE) & HS_EPOCH_MASK; }

// Only the game thread moves the epoch. An ownership cut can reject an old page without undoing a first-sight veto.
static inline void hsAdvanceEpoch(bool resetTake) {
    uint32_t receipt = __atomic_load_n(&hsReceipt, __ATOMIC_RELAXED);
    uint32_t advance = (receipt & HS_EPOCH_MASK) == HS_EPOCH_MASK ? 2u * HS_EPOCH_STEP : HS_EPOCH_STEP;
    __atomic_fetch_add(&hsReceipt, advance - (resetTake ? receipt & (HS_TAKING | HS_FIRST_VETO) : 0u), __ATOMIC_RELEASE);
}
static bool hsYellowLearned HS_BSS2;
static uint32_t hsTakeApt HS_BSS2;
static bool hsTakeEnabled HS_BSS2;

static inline bool hsTakeCurrent(const BtLive* L) {
    return hsTakeEnabled && L != nullptr && hsTakeApt == __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&L->away, __ATOMIC_ACQUIRE);
}

static bool hsBlockedByUI(void);
static RValue* btSlot4(IntRValueHashMap* map, int32_t key);
static struct {
    const DataWin* data;
    int32_t object, normal, platform, tutorial, con;
    bool born;
} hsShot HS_BSS2;
static const char hsShotObject[] HS_RO = "obj_heartshot";
static const char hsShotNormal[] HS_RO = "obj_heart";
static const char hsShotPlatform[] HS_RO = "obj_heart_pl";
static const char hsShotTutorial[] HS_RO = "obj_cutsceneheart";

static HS_CODE2 void hsShotNames(Runner* runner) {
    if (hsShot.data == runner->dataWin) return;
    hsShot.data = runner->dataWin;
    hsShot.object = shget(runner->assetsByName, (char*) hsShotObject);
    hsShot.normal = shget(runner->assetsByName, (char*) hsShotNormal);
    hsShot.platform = shget(runner->assetsByName, (char*) hsShotPlatform);
    hsShot.tutorial = shget(runner->assetsByName, (char*) hsShotTutorial);
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = shgeti(vm->varNameMap, "con");
    hsShot.con = slot >= 0 ? vm->varNameMap[slot].value : -1;
}

static HS_CODE2 Instance* hsTutorialHeart(Runner* runner, int32_t* con) {
    hsShotNames(runner);
    Instance* heart = hsShot.tutorial >= 0 && hsShot.con >= 0 ? btFirst(runner, hsShot.tutorial) : nullptr;
    if (heart != nullptr) *con = btInt(btSlot4(&heart->selfVars, hsShot.con), -1, false);
    return heart;
}

#if defined(CTRPORT_M0B) || !defined(__3DS__)
// The existing native Create observer only calls the lesson on this exact object while native Step is running.
uint32_t CtrBattletouch_shotArmed HS_BSS2; // object index plus one, zero when not armed
void CtrBattletouch_shotMade(Runner* runner);
HS_CODE2 void CtrBattletouch_shotMade(Runner* runner) {
    const VMContext* vm = runner->vmContext;
    const Instance* caller = vm->currentInstance;
    int32_t owner = vm->currentEventObjectIndex;
    // Create has returned to the native caller. Observe birth even if the shot is removed before the following Draw.
    if (runner == bt.runner && caller != nullptr && vm->currentEventType == EVENT_STEP && vm->currentEventSubtype == 0 &&
        caller->objectIndex == owner && (owner == hsShot.normal || owner == hsShot.platform || owner == hsShot.tutorial) &&
        hsTakeCurrent(bt.live) && !hsBlockedByUI()) {
        if (hsState.tip == HS_YELLOW) __atomic_fetch_or(&hsReceipt, HS_FIRST_VETO, __ATOMIC_ACQ_REL);
        hsShot.born = true;
        CtrBattletouch_shotArmed = 0;
    }
}
#endif

static HS_CODE2 bool hsTutorialYellow(Runner* runner, bool* platform) {
    int32_t con = -1;
    bool tutorial = hsTutorialHeart(runner, &con) != nullptr && con >= 3 && con <= 5;
    *platform = hsShot.platform >= 0 && btFirst(runner, hsShot.platform) != nullptr;
    return tutorial; // teach during the committed lead-in, before Alarm 4 arms firing
}
static struct {
    const Room* room;
    uint32_t owner, apt;
    uint8_t tip;
} hsInput HS_BSS2;
static uint32_t hsIdleEpoch HS_BSS2, hsIdleApt HS_BSS2;
static uint8_t hsIdleTip HS_BSS2; // accompanies the actual spare image under the painter lock
// One atomic receipt for the Original twin: state (1 ink, 2 clean requested), label, column and row.
// The console can acquire it even when the swap side is replacing one ink page with another.
static uint32_t hsATwinInk HS_BSS2;
// The Step's visible lesson epoch changes on a new phase, controller, place or line, not on each fade tick.
// FrameEnd freezes the paint data (and its serial) after Draw, before its Bottom destination can be selected.
static uint32_t hsApt HS_BSS2;
static uint16_t hsInk HS_BSS2; // high byte: prompt label, low byte: fade or the Flowey line length
static struct {
    uint32_t serial, epoch, controller, apt;
    uint8_t len, level, label, tip;
    bool split, pad, twin, boxed;
    int32_t x, y;
} hsFrame HS_BSS2;
static struct {
    uint32_t epoch, apt;
    unsigned x, y, bpp;
    uint16_t ink;
    uint8_t tip, label, fade;
    bool twin;
} hsStamp HS_BSS2;
// Paint/refusal receipts are for the phase they actually reached, not the Step that happens to read them.
static uint32_t hsPainted HS_BSS2, hsBlocked HS_BSS2, hsPending HS_BSS2, hsRefusedBy HS_BSS2;
static bool hsRefusedBox HS_BSS2;
u8* CtrTap_takeHintBottom(u32* serial);
void CtrTap_markTipBottom(void);
void CtrBattleTip_shake(const Runner* runner, bool split, int32_t off[2]);
extern bool CtrScreens_consolesOnTop; // ctr_screens.c
u32 CtrBattletouch_bindHintBottom(bool gated);

// Original's battle with the stylus on: its menus are drawn on the Bottom too (the twin). The general reminder goes on
// the rail there that FIRE and the jump tip use, and with the game's own picture on the Bottom, in the band above HP.
static HS_CODE2 bool hsGeneralTwin(const Runner* runner) {
    return CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL && !CtrMidfight_splitShown() &&
           CtrLayout_originalTwin(runner->renderer);
}

// The tip is one of Original's, on the twin's or the pad's page: it shares the Bottom with the stats and log.
static HS_CODE2 bool hsOriginalRail(const Runner* runner, uint8_t tip) {
    return tip == HS_BLUE || tip == HS_YELLOW || (tip == HS_GENERAL && hsGeneralTwin(runner));
}

HS_CODE2 u32 CtrBattletouch_bindHintBottom(bool gated) {
    static uint32_t serial;
    const BtLive* L = bt.live;
    if (!gated || hsInk == 0u || L == nullptr || btMode() == 0 || CtrScreens_onBottom || CtrScreens_game != GFX_TOP ||
        hsApt != __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE)) {
        hsFrame.serial = 0;
        return 0;
    }
    if (++serial == 0u) ++serial; // zero is never a receipt
    hsFrame.serial = serial;
    hsFrame.epoch = hsEpoch();
    hsFrame.controller = hsState.controller;
    hsFrame.apt = hsApt;
    hsFrame.len = (uint8_t) hsInk;
    hsFrame.level = __atomic_load_n(&L->hintLevel, __ATOMIC_ACQUIRE);
    hsFrame.label = (uint8_t) (hsInk >> 8);
    hsFrame.tip = hsState.tip;
    if (hsFrame.tip != 0u) {
        // The frame has passed the composer's present verdict, but this exact Bottom transfer has not run yet.
        // Never use the pre-Step pen view, which can still describe the uncomposed entry frame.
        Runner* runner = bt.runner;
        hsFrame.split = CtrMidfight_splitShown();
        bool rail = !hsFrame.split && hsOriginalRail(runner, hsFrame.tip);
        bool originalPad = rail && CtrLayout_originalPad(runner->renderer);
        hsFrame.pad = hsFrame.tip == HS_BLUE && originalPad;
        hsFrame.twin = rail && !hsFrame.pad;
        if (hsFrame.twin &&
            ((!originalPad && !CtrLayout_originalTwin(runner->renderer)) ||
             (!CtrScreens_otherOff && !CtrScreens_consolesOnTop && hsState.logKeep == 0u))) return hsFrame.serial = 0;
        int32_t off[2];
        CtrBattleTip_shake(runner, hsFrame.split, off);
        hsFrame.x = off[0], hsFrame.y = off[1];
        hsFrame.boxed = false;
        if (hsFrame.tip == HS_GENERAL && !hsFrame.twin) {
            CtrBottomView view;
            if (!CtrLayout_bottomView(runner, &view)) return hsFrame.serial = 0;
            float band = view.roomY0 + (float) (BT_HINT_ROW - BT_HINT_MARGIN + off[1]) * view.roomPerPx;
            hsFrame.boxed = (float) btGet(runner->vmContext, G_IDEALBORDER, 3, 0) > band;
        }
    }
    return hsFrame.serial;
}

// The log console's bytes a pixel: z_rgb8_console's rgb8Print draws BGR8 on the shown Bottom page, libctru RGB565.
static HS_CODE unsigned hsLogBpp(const PrintConsole* log) {
    return log->PrintChar != nullptr && CtrRgb8_consoleBpp(GFX_BOTTOM) == 3u
                   && (const void*) log->frameBuffer == CtrRgb8_peekShown(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr)
               ? 3u : 2u;
}

// A deferred give-back of the old rows must not retire newer ink on the upper rail or on Split.
static HS_CODE2 void hsLogLeaseCut(void) {
    uint8_t tip = hsState.tip;
    if (hsOriginalRail(bt.runner, tip) && bt.live->hintWhere == BT_HINT_BOTTOM &&
        !CtrScreens_otherOff && !CtrScreens_consolesOnTop && !CtrMidfight_splitShown() &&
        (tip != HS_BLUE || !CtrLayout_originalPad(bt.runner->renderer))) hsAdvanceEpoch(false);
}

// Under the console's lock: the log's lines end above screen row `row`. libctru's window and cursor are 1-based
// character cells: line k of a window at windowY covers screen rows (windowY + k - 2) * 8 to that + 7. Lines kept stay
// where they are; a cursor below the kept lines scrolls them up as the writer's newline would (the cursor's line
// becoming the last kept one); only the lines given up are cleared, and the cursor keeps its place otherwise.
// Columns of the page run bottom row first. While the panel is the game's (ctr_log.c), the page is its picture and
// holds no lines: only the window moves, and main's hand-back clears the page before any line prints in it.
static HS_CODE void hsLogHold(PrintConsole* log, unsigned row) {
    int keep = (int) (row / 8u) - log->windowY + 1, height = log->windowHeight;
    if (hsState.logKeep != 0u) {
        if (height == hsState.logKeep) return; // held
        hsLogLeaseCut();
        hsState.logKeep = 0;
    }
    unsigned px = (unsigned) height * 8u, top = (unsigned) (log->windowY - 1) * 8u;
    if (keep < 1 || height <= keep || log->windowX < 1 || log->windowY < 1 || top + px > 240u) return;
    unsigned up = log->cursorY > keep ? (unsigned) (log->cursorY - keep) * 8u : 0u;
    if (!CtrLog_panelTaken()) {
        unsigned bpp = hsLogBpp(log), column = 240u * bpp, cut = (unsigned) (height - keep) * 8u;
        uint8_t* cols = (uint8_t*) log->frameBuffer + (unsigned) (log->windowX - 1) * 8u * column;
        uint8_t* low = cols + (240u - top - px) * bpp;
        for (int x = 0; x < log->windowWidth * 8; x++, low += column) {
            if (up != 0u) memmove(low + up * bpp, low, (px - up) * bpp);
            memset(low, 0, cut * bpp);
        }
        GSPGPU_FlushDataCache(cols, (unsigned) log->windowWidth * 8u * column);
    }
    log->windowHeight = keep;
    if (up != 0u) log->cursorY = keep;
    hsState.logFull = (uint8_t) height;
    hsState.logKeep = (uint8_t) keep;
}

// The held lines given back (cursor kept), once the console is free; busy: the next Step tries again.
static HS_CODE void hsLogRelease(void) {
    if (hsState.logKeep == 0u || !btMfClaim()) return;
    PrintConsole* log = hsLog();
    hsLogLeaseCut();
    if (log->windowHeight == hsState.logKeep) log->windowHeight = hsState.logFull;
    hsState.logKeep = hsState.logFull = 0;
    __real_CtrLog_endConsole();
}

// True: the band (ink `ink` px wide from x0, 12 rows from `row`, and 2 px around) is black on the frame.
static HS_CODE bool hsBandClear(const uint8_t* fb, unsigned bpp, unsigned x0, unsigned ink, unsigned row) {
    unsigned w = ink + 2u * BT_HINT_MARGIN, column = 240u * bpp;
    const uint8_t* cols = fb + (x0 - BT_HINT_MARGIN) * column;
    const uint8_t* band = cols + (240u - row - 12u - BT_HINT_MARGIN) * bpp;
    GSPGPU_InvalidateDataCache(cols, w * column);
    for (unsigned x = 0; x < w; x++, band += column) {
        for (unsigned n = 0; n < (12u + 2u * BT_HINT_MARGIN) * bpp; n++) {
            if (band[n] != 0u) return false;
        }
    }
    return true;
}

// The SOUL line `s` at the menu hint's row: its glyphs loaded and its band black, then painted.
static HS_CODE bool hsIntroDraw(uint8_t* fb, uint32_t bpp, const char* s, uint32_t len, uint32_t level) {
    for (const char* c = s; *c != '\0'; c++) {
        uint32_t ch = (uint8_t) *c;
        if (ch != ' ' && (ch - 33u >= 94u || (__atomic_load_n(&CtrOptmenu_glyphs[ch - 31u][0], __ATOMIC_RELAXED) & BT_GLYPH_SET) == 0))
            return false;
    }
    uint32_t x0 = (320u - BT_HINT_IW(len)) / 2u, column = 240u * bpp, w = BT_HINT_IW(len) + 2u * BT_HINT_MARGIN;
    if (!hsBandClear(fb, bpp, x0, BT_HINT_IW(len), BT_HINT_ROW)) return false;
    uint32_t r = BT_HINT_DIV255(BT_HINT_R8 * level), g = BT_HINT_DIV255(BT_HINT_G8 * level);
    uint32_t b = BT_HINT_DIV255(BT_HINT_B8 * level);
    uint32_t c565 = (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
    uint8_t col[3] = {(uint8_t) (bpp == 2u ? c565 : b), (uint8_t) (bpp == 2u ? c565 >> 8 : g), (uint8_t) r};
    uint8_t* glyph = fb + x0 * column + (239u - BT_HINT_ROW) * bpp;
    for (uint32_t i = 0; i < len; i++, glyph += 7u * column) {
        if (s[i] == ' ') continue;
        const uint16_t* rows = CtrOptmenu_glyphs[(uint8_t) s[i] - 31u];
        for (uint32_t row = 0; row < 12u; row++) {
            uint32_t bits = rows[row] & (i + 1u == len ? 3u : 0x1FFu);
            uint8_t* pixel = glyph - row * bpp;
            for (; bits != 0u; bits >>= 1, pixel += column) {
                if (bits & 1u) {
                    for (uint32_t n = 0; n < bpp; n++) pixel[n] = col[n];
                }
            }
        }
    }
    GSPGPU_FlushDataCache(fb + (x0 - BT_HINT_MARGIN) * column, w * column);
    return true;
}

// btMfPaintIdle, with the log held above the band, on the page it paints and under the same lock, before the paint;
// a window set full again since (a move of the consoles) is not vouched for by the cache.
static HS_CODE bool hsPaintIdle(Runner* runner, uint8_t where) {
    BtLive* L = bt.live;
    gfxScreen_t screen = where == BT_FIRE_IDLE_TOP ? GFX_TOP : GFX_BOTTOM;
    if (CtrScreens_game == screen || CtrMidfight_splitShown() || CtrScreens_noticeShown ||
        CtrArgui_state.menuIsOpen || CtrDimlight_rosalinaHeld() || !CtrPacer_screenReady(screen)) {
        L->mfWhere = 0;
        return false;
    }
    PrintConsole* log = hsLog();
    bool dark = screen == GFX_TOP && CtrScreens_otherOff && CtrScreens_topBacklightOff;
    unsigned bpp = CtrRgb8_consoleBpp(screen);
    uint8_t* fb = bpp ? CtrRgb8_peekShown(screen, GFX_LEFT, nullptr, nullptr) : nullptr;
    uint32_t apt = __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE);
    bool busy = __atomic_load_n((volatile u32*) CtrBottomPaint_logState[1], __ATOMIC_ACQUIRE) != 0 ||
                __atomic_load_n((void**) CtrBottomPaint_logState[4], __ATOMIC_ACQUIRE) != nullptr;
    bool held = hsState.logKeep == 0u || log->windowHeight == hsState.logKeep;
    if (!busy && held && !L->mfOwed && L->mfWhere == where && L->mfFb == fb && L->mfApt == apt &&
        L->mfGen == __atomic_load_n(&L->conGen, __ATOMIC_ACQUIRE) && !(L->mfPainted && dark))
        return L->mfPainted;
    if (!btMfClaim()) {
        if (!L->mfOwed) {
            L->mfOwed = true;
            return false;
        }
        CtrLog_beginConsole();
    }
    uint32_t gen = __atomic_load_n(&L->conGen, __ATOMIC_ACQUIRE); // no use ends while this holds the lock
    bpp = CtrRgb8_consoleBpp(screen);
    u16 rows = 0, columns = 0;
    fb = bpp ? CtrRgb8_peekShown(screen, GFX_LEFT, &rows, &columns) : nullptr;
    bool fits = fb != nullptr && rows == 240u && columns == (screen == GFX_TOP ? 400u : 320u);
    if (fits && (void*) log->frameBuffer == fb) hsLogHold(log, BT_HINT_ROW - BT_HINT_MARGIN);
    bool painted = fits && btFirePaintLive(fb, columns, bpp, BT_HINT_ROW, BT_FIRE_CACHE | BT_FIRE_IDLE_ONLY);
    __real_CtrLog_endConsole();
    L->mfFb = fb;
    L->mfGen = gen;
    L->mfApt = apt;
    L->mfPainted = painted;
    L->mfWhere = where;
    if (painted) L->mfOwed = false;
    if (painted && screen == GFX_TOP && CtrScreens_otherOff && CtrScreens_topBacklightOff) {
        L->hintLit = true;
        CtrDimlight_topBacklight(runner->renderer, false);
    }
    return painted;
}

#ifdef CTRPORT_TOUCH_TEST
static const char hsTestRetired[] HS_RO = "[touch] hintsafe SOUL line out at pen-down f=%lu shown=%d\n";
#endif

// Tips on a game surface use the finished Bottom page. Only Original Trackpad blue uses its upper rail.
#define HS_A_TWIN_ROW 202u // Original's bottom: the box's bottom edge ends at row 199, the buttons start at 216
#define HS_BLUE_PAD_ROW 24u // Blue only: inside the upper field, guarded on the completed, shaken pad picture.

static HS_CODE2 uint8_t hsWhere(Runner* runner, uint8_t tip) {
    if (CtrMidfight_splitShown()) return BT_HINT_BOTTOM;
    if (tip == HS_GENERAL) {
        if (CtrScreens_onBottom || CtrScreens_game != GFX_TOP)
            return CtrScreens_otherOff ? BT_HINT_OFF : BT_FIRE_IDLE_TOP;
        CtrBottomView view;
        // Stage the first opening even while Split is still being admitted; the bound frame must prove the view.
        return CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL || hsGeneralTwin(runner) ||
               CtrLayout_bottomView(runner, &view) ? BT_HINT_BOTTOM : BT_HINT_OFF;
    }
    if (CtrScreens_game == GFX_TOP && (CtrLayout_originalPad(runner->renderer) || CtrLayout_originalTwin(runner->renderer)))
        return BT_HINT_BOTTOM;
    return btFireWhere();
}

// Original's bottom with the stats and log there: the log's lines end above the prompt's band before the swap may paint
// it. False: the console busy and the log not held yet (the next Step tries again).
static HS_CODE2 bool hsATwinHold(void) {
    PrintConsole* log = hsLog();
    if (hsState.logKeep != 0u && log->windowHeight == hsState.logKeep) return true;
    if (!btMfClaim()) return false;
    hsLogHold(log, HS_A_TWIN_ROW - BT_HINT_MARGIN);
    __real_CtrLog_endConsole();
    return true;
}


// Whether the Original bottom's page last shown with the prompt (hsATwinInk) is gone, so the log may have its lines
// back: a later clean Bottom page is shown (not only requested: the pacer may hold its flip); or the bottom no longer
// draws the battle. The page is the game's then: main's hand-back clears it before a line prints (ctr_log.c), and
// nothing here writes it.
static HS_CODE2 void hsATwinSet(unsigned label, unsigned x, unsigned y, unsigned fade) {
    __atomic_store_n(&hsATwinInk, 1u | (label << 2) | (x << 9) | (y << 18) | (fade << 26), __ATOMIC_RELEASE);
}

static HS_CODE2 bool hsATwinGone(Runner* runner) {
    uint32_t ink = __atomic_load_n(&hsATwinInk, __ATOMIC_ACQUIRE);
    if (ink == 0u) return true;
    if ((ink & 3u) != 2u && (CtrMidfight_splitShown() || (CtrScreens_game == 0 &&
        (CtrLayout_originalPad(runner->renderer) || CtrLayout_originalTwin(runner->renderer)))))
        return false;
    // A held or pending Bottom finishes first. Only the exact receipt read is consumed: a replacement before the
    // CAS goes through on the next Step.
    return CtrPacer_screenReady(GFX_BOTTOM) &&
        __atomic_compare_exchange_n(&hsATwinInk, &ink, 0u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

// Retire the old writer before publishing a tip to a new place. Deferred clears and light claims survive the tip.
static HS_CODE2 void hsPromptPlace(Runner* runner, uint8_t where, uint16_t ink, bool replaced) {
    BtLive* L = bt.live;
    bool prompt = L->hintLen == BT_FIRE_TAG;
    bool twinLog = where == BT_HINT_BOTTOM && hsOriginalRail(runner, hsState.tip) && !CtrMidfight_splitShown() &&
                   !(hsState.tip == HS_BLUE && CtrLayout_originalPad(runner->renderer)) &&
                   !CtrScreens_otherOff && !CtrScreens_consolesOnTop;
    if (twinLog && !hsATwinHold()) where = BT_HINT_OFF, twinLog = false;
    if (prompt && (replaced || L->hintWhere != where)) {
        uint8_t previous = L->hintWhere;
        if (L->hintY && (previous == BT_FIRE_IDLE_TOP || previous >= BT_FIRE_CONSOLE_BOTTOM) &&
            !btFireIdleWithBacklight(runner, previous, true) && (previous == BT_FIRE_IDLE_TOP || previous == BT_FIRE_CONSOLE_BOTTOM))
            hsState.owed = previous == BT_FIRE_IDLE_TOP ? 1u : 2u;
        if (L->hintLit && previous == BT_FIRE_IDLE_BOTTOM) CtrBottomPaint_setIdle(nullptr);
        __atomic_store_n(&L->hintWhere, BT_HINT_OFF, __ATOMIC_RELEASE);
        L->hintLen = 0;
        L->hintLit = false;
        __atomic_store_n(&L->hintY, 0, __ATOMIC_RELEASE);
        L->mfWhere = 0;
        prompt = false;
    }
    if (hsState.owed != 0u) {
        uint8_t place = hsState.owed == 1u ? BT_FIRE_IDLE_TOP : BT_FIRE_CONSOLE_BOTTOM;
        if (where == place || btFireWhere() != place || btFireIdleWithBacklight(runner, place, true)) hsState.owed = 0;
    }
    if (L->fireBottomRelease != 0u && (where != BT_FIRE_DARK_BOTTOM || !L->hintY))
        btFireReleaseBottom(runner, L, where == BT_FIRE_DARK_BOTTOM);
    bool console = twinLog || where == BT_FIRE_IDLE_TOP || where == BT_FIRE_CONSOLE_BOTTOM;
    if (!console && hsState.owed == 0u && hsATwinGone(runner)) hsLogRelease();
    if (where == BT_HINT_OFF) {
        hsState.tip = 0;
        return;
    }
    __atomic_store_n(&L->hintLevel, (uint8_t) hsLevel(ink >> 7), __ATOMIC_RELAXED);
    uint16_t old = __atomic_exchange_n(&btPrompt.want, ink, __ATOMIC_ACQ_REL);
    if (!prompt || old != ink) L->mfWhere = 0;
    if (!prompt) {
        L->hintLen = BT_FIRE_TAG;
        L->hintLit = false;
        __atomic_store_n(&L->hintY, 0, __ATOMIC_RELEASE);
        L->mfOwed = false;
        __atomic_store_n(&L->hintWhere, where, __ATOMIC_RELEASE);
    }
    if (where == BT_FIRE_IDLE_BOTTOM && !L->hintLit) L->hintLit = CtrBottomPaint_setIdle(&btFireBottomPainter);
    if (where == BT_FIRE_DARK_BOTTOM ? btFireIdleWithBacklight(runner, where, false) :
        (where == BT_FIRE_IDLE_TOP || where == BT_FIRE_CONSOLE_BOTTOM) && hsPaintIdle(runner, where)) {
        __atomic_store_n(&L->hintY, 1, __ATOMIC_RELEASE);
        // This console writer runs on the game thread, outside the input take.
        __atomic_fetch_or(&hsReceipt, hsState.tip, __ATOMIC_RELEASE);
    }
}

static HS_CODE2 uint32_t hsController(Runner* runner) {
    BtNames* names = bt.names;
    Instance* bc = names != nullptr && names->named && runner->vmContext->globalScopeInstance != nullptr
                       ? btFirst(runner, names->obj[O_BC]) : nullptr;
    return bc != nullptr ? bc->instanceId : 0u;
}

static HS_CODE2 bool hsArmed(void) {
    return bt.hintSeen == BT_HS_ARMED || bt.hintSeen >= BT_HS_SOUL_SHOWN;
}

static HS_CODE2 void hsSetInk(uint16_t ink) {
    hsInk = ink;
    hsAdvanceEpoch(true);
}

// The room/restart and chapter handoffs own the cut, even if initRoom uses the same Room address again.
void CtrBattletouch_tipRoomCut(void);
HS_CODE2 void CtrBattletouch_tipRoomCut(void) {
    hsSetInk(0);
    hsInput.tip = hsState.tip = 0;
    hsState.room = nullptr;
}

// Before replacing the Split place or Original's rail. A yellow line can stay on the lower rail through Twin -> Pad.
void CtrBattletouch_tipPlaceCut(void);
HS_CODE2 void CtrBattletouch_tipPlaceCut(void) {
    if (hsState.tip != 0u) hsAdvanceEpoch(false);
}

void CtrBattletouch_tipOriginalCut(bool padChanged, bool bottomChanged);
HS_CODE2 void CtrBattletouch_tipOriginalCut(bool padChanged, bool bottomChanged) {
    if (((hsState.tip == HS_BLUE && padChanged) ||
         (bottomChanged && hsState.tip != 0u && hsOriginalRail(bt.runner, hsState.tip))) && !CtrMidfight_splitShown())
        hsAdvanceEpoch(false);
}

static HS_CODE2 void hsHintOff(BtLive* L) {
    __atomic_store_n(&L->hintLevel, 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&L->hintWhere, BT_HINT_OFF, __ATOMIC_RELEASE);
}

// Flowey keeps its original accepted steering stroke (rather than the general/blue raw input rule).
static HS_CODE2 void hsTeachOpening(Runner* runner, BtLive* L) {
    bool down = L->s.pen && !hsState.pen;
    hsState.pen = L->s.pen;
    if (!hsArmed() || bt.hintSeen == BT_HS_SOUL_DONE || btMode() != 2) return;
    uint8_t where = L->hintWhere;
    bool soul = where != BT_HINT_OFF && btHintSoulText(L->hintLen) != nullptr;
    uint32_t epoch = hsEpoch();
    if (soul && (where == BT_HINT_LOG || (where == BT_HINT_BOTTOM &&
                __atomic_load_n(&hsPainted, __ATOMIC_ACQUIRE) == epoch)) && bt.hintSeen == BT_HS_ARMED)
        bt.hintSeen = BT_HS_SOUL_SHOWN;
    if ((!down && !soul && !L->padDown) || Battletouch_hintIntro(runner) != BT_HINT_INTRO_MOVE || hsState.introOff ||
        !L->s.pen || (L->s.ctx != TOUCH_CTX_DEFENCE && !L->padDown)) return;
    if (bt.hintSeen == BT_HS_SOUL_SHOWN) {
        bt.hintSeen = BT_HS_SOUL_DONE;
        if (soul) hsHintOff(L);
    } else {
        hsState.introOff = 1;
    }
    if (hsInk != 0u) hsSetInk(0);
    BT_HS_TEST(hsTestRetired, (unsigned long) runner->frameCount, (int) (bt.hintSeen == BT_HS_SOUL_DONE));
}

static HS_CODE2 bool hsBlockedByUI(void) {
    return CtrArgui_state.menuIsOpen || CtrScreens_noticeShown || CtrDimlight_rosalinaHeld();
}

static HS_CODE2 uint32_t hsTipReceipt(uint32_t epoch, uint32_t apt, uint8_t tip, uint8_t where) {
    const BtLive* L = __atomic_load_n(&bt.live, __ATOMIC_ACQUIRE);
    if (L == nullptr || hsBlockedByUI() || __atomic_load_n(&L->away, __ATOMIC_ACQUIRE) ||
        apt != __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) || where != __atomic_load_n(&L->hintWhere, __ATOMIC_ACQUIRE) ||
        epoch == __atomic_load_n(&hsBlocked, __ATOMIC_ACQUIRE)) return 0;
    // Read after the guards: the producer can retire this epoch at a room, owner, or place cut. This is admission
    // for already-shown ink; first sight still has to win the receipt CAS against producer invalidation and input.
    uint32_t receipt = __atomic_load_n(&hsReceipt, __ATOMIC_ACQUIRE);
    if ((receipt & HS_EPOCH_MASK) != epoch || (!(receipt & tip) && (receipt & HS_FIRST_VETO))) return 0;
    return receipt;
}

static HS_CODE2 bool hsTipPublish(uint32_t epoch, uint32_t apt, uint8_t tip, uint8_t where) {
    uint32_t receipt = hsTipReceipt(epoch, apt, tip, where);
    if (receipt & tip) return true; // Only first sight needs to compete with the input/shot fence.
    // The queue may have painted during sampling, but a first flip must wait for an edgeless result.
    return receipt != 0u && !(receipt & HS_TAKING) &&
           __atomic_compare_exchange_n(&hsReceipt, &receipt, receipt | tip, true, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

static HS_CODE2 bool hsIdlePaint(const CtrBottomPaintSurface* surface) {
    // bpUpdate is the producer; VBlank1 may only use the spare and its stamp under the painter lock.
    hsIdleTip = hsState.tip;
    if (hsIdleTip == 0u) return false;
    unsigned ink = __atomic_load_n(&btPrompt.want, __ATOMIC_ACQUIRE);
    hsIdleEpoch = hsEpoch();
    hsIdleApt = hsApt;
    memset(surface->pixels, 0, 320u * 240u * sizeof(*surface->pixels));
    return btPromptPaintAt((uint8_t*) surface->pixels, 320u, 2u, BT_HINT_ROW, 0, ink & 127u, 0, ink >> 7, 0);
}

static HS_CODE2 bool hsIdlePublish(void* user) {
    (void) user;
    return hsIdleTip != 0u && hsTipPublish(hsIdleEpoch, hsIdleApt, hsIdleTip, BT_FIRE_IDLE_BOTTOM);
}

static HS_CODE2 bool hsBlue(Runner* runner, int32_t mode, uint32_t owner, int32_t mnfight) {
    return mode == 2 && owner != 0u && mnfight == 2 && bjBlueLesson(runner);
}

static HS_CODE2 uint8_t hsInputLesson(Runner* runner, uint32_t* owner) {
    int32_t mode = btMode();
    if (bt.runner != runner || mode == 0 || hsBlockedByUI() || Battletouch_hintIntro(runner) != BT_HINT_NORMAL) return 0;
    *owner = hsController(runner);
    if (*owner == 0u) return 0;
    int32_t phase = btGet(runner->vmContext, G_MNFIGHT, -1, -1);
    return hsBlue(runner, mode, *owner, phase) ? HS_BLUE :
           phase == 0 && btGet(runner->vmContext, G_MYFIGHT, -1, -1) == 0 ? HS_GENERAL : 0;
}

static inline bool hsInputMatches(const Runner* runner, uint32_t owner, uint8_t tip) {
    return hsState.room == runner->currentRoom && hsState.owner == owner && hsState.tip == tip &&
           hsApt == hsTakeApt && hsState.fade == BT_HINT_FADE;
}

void CtrBattletouch_tipBegin(Runner* runner, bool enabled);
HS_CODE2 void CtrBattletouch_tipBegin(Runner* runner, bool enabled) {
    BtLive* L = bt.live;
    hsTakeApt = L != nullptr ? __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) : 0;
    hsTakeEnabled = enabled && (L == nullptr || (hsTakeApt == L->aptSeen && !__atomic_load_n(&L->away, __ATOMIC_ACQUIRE)));
    if (!hsTakeEnabled) {
        hsInput.tip = 0; // options, release-to-arm, playback or reset: do not carry a held pass across owners
        return; // a cancelled edge cannot close the next phase, but an already-vetoed page stays vetoed
    }
    // The raw latch can yield a tap even with no current HID down. Fence only this eligible first showing, before
    // either sample; an unknown or edgeless take is not itself a dismissal.
    uint8_t tip = hsState.tip;
    if ((tip == HS_GENERAL || tip == HS_BLUE) &&
        !(__atomic_load_n(&hsReceipt, __ATOMIC_ACQUIRE) & (tip | HS_FIRST_VETO))) {
        uint32_t owner;
        if (hsInputLesson(runner, &owner) == tip && hsInputMatches(runner, owner, tip))
            __atomic_fetch_or(&hsReceipt, HS_TAKING, __ATOMIC_ACQ_REL);
    }
}

void CtrBattletouch_tipEnd(Runner* runner, uint32_t held, uint32_t down, bool allowLatchedTap);
HS_CODE2 void CtrBattletouch_tipEnd(Runner* runner, uint32_t held, uint32_t down, bool allowLatchedTap) {
    if (!hsTakeEnabled) return;
    // Digital buttons and HID's thresholded directional bits, or a complete tap from before stylus/key injection.
    const uint32_t keys = 0xFF00CFFFu;
    BtLive* L = bt.live;
    if (((down & keys) != 0 || (held & down & KEY_TOUCH) != 0 ||
        (allowLatchedTap && (btRawTap || (btRawPressed && CtrInput_lastTakePromotedTap())))) && hsTakeCurrent(L)) {
        uint32_t owner;
        uint8_t tip = hsInputLesson(runner, &owner);
        if (tip != 0u) {
            // Kept passes can queue real input without a Step. The veto outlives an edgeless take, not its epoch.
            hsInput.room = runner->currentRoom;
            hsInput.owner = owner;
            hsInput.apt = hsTakeApt;
            hsInput.tip = tip;
            if (hsInputMatches(runner, owner, tip)) __atomic_fetch_or(&hsReceipt, HS_FIRST_VETO, __ATOMIC_ACQ_REL);
        }
    }
    if (__atomic_load_n(&hsReceipt, __ATOMIC_RELAXED) & HS_TAKING)
        __atomic_fetch_and(&hsReceipt, ~(uint32_t) HS_TAKING, __ATOMIC_RELEASE);
}

static HS_CODE2 void hsFireStep(Runner* runner) {
    BtLive* L = bt.live;
    uint8_t inputTip = hsInput.tip;
    hsInput.tip = 0;
    if (L != nullptr) hsTeachOpening(runner, L);
    uint32_t receipt = __atomic_load_n(&hsReceipt, __ATOMIC_ACQUIRE);
    uint32_t epoch = receipt & HS_EPOCH_MASK;
    uint8_t previousTip = hsState.tip;
    if (inputTip != 0u && (hsInput.room != runner->currentRoom || L == nullptr || hsBlockedByUI() ||
        __atomic_load_n(&L->away, __ATOMIC_ACQUIRE) || hsInput.apt != __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE))) inputTip = 0;
    bool dismiss = inputTip != 0u && hsInput.owner == hsState.owner && inputTip == previousTip && hsState.fade == BT_HINT_FADE;
    // Retire a vetoed first picture even if the edge was cancelled before Step. A shown predecessor stays
    // eligible through native Step; the settled owner, phase, place and line below decide if it survives.
    if ((receipt & HS_FIRST_VETO) && !(receipt & previousTip)) hsSetInk(0);
#if defined(CTRPORT_M0B) || !defined(__3DS__)
    if (!hsYellowLearned && hsTakeCurrent(L) && btMode() == 2 && bt.names != nullptr && bt.names->named) {
        hsShotNames(runner);
        CtrBattletouch_shotArmed = (uint32_t) hsShot.object + 1u;
    }
    hsShot.born = false;
#endif
    CTR_STEP_SWKBD(runner);
    bool fired = false;
#if defined(CTRPORT_M0B) || !defined(__3DS__)
    CtrBattletouch_shotArmed = 0;
    fired = hsShot.born;
    if (fired) hsYellowLearned = true;
#endif
    L = bt.live;
    if (L == nullptr) return;

    int32_t mode = btMode();
    bool available = mode != 0 && !__atomic_load_n(&L->away, __ATOMIC_ACQUIRE) && !hsBlockedByUI();
    int32_t intro = mode != 0 ? Battletouch_hintIntro(runner) : BT_HINT_NORMAL;
    uint32_t owner = intro == BT_HINT_NORMAL && mode != 0 ? hsController(runner) : 0u;
    bool replaced = owner != hsState.owner || runner->currentRoom != hsState.room;
    uint32_t apt = __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE);
    int32_t phase = owner != 0u ? btGet(runner->vmContext, G_MNFIGHT, -1, -1) : -1;
    int32_t action = owner != 0u ? btGet(runner->vmContext, G_MYFIGHT, -1, -1) : -1;
    bool menu = phase == 0 && action == 0;
    bool blue = hsBlue(runner, mode, owner, phase);
    bool platform = false;
    // Read after learning too: a shot in the tutorial's con5 or on the platform SOUL runs its rundown while
    // obj_heart is still unarmed. A new showing is gated by hsYellowLearned below.
    bool tutorial = mode == 2 && owner != 0u && hsTutorialYellow(runner, &platform);
    bool yellow = tutorial || platform || (mode == 2 && owner != 0u && btDrFireFight(runner));
    if (replaced) hsState.openingClosed = hsState.blueClosed = hsState.yellowClosed = 0;
    if (phase > 0 || action > 0 || yellow) hsState.openingClosed = 1;
    if (!blue) hsState.blueClosed = 0;
    if (yellow && !tutorial && phase == 2) hsState.yellowClosed = 1;
    if (inputTip != 0u && owner == hsInput.owner && apt == hsInput.apt && runner->currentRoom == hsInput.room) {
        if (inputTip == HS_GENERAL) hsState.openingClosed = 1;
        else if (blue) hsState.blueClosed = 1;
    }

    uint32_t pending = __atomic_exchange_n(&hsPending, 0u, __ATOMIC_ACQ_REL);
    uint32_t refusedBy = pending != 0u ? __atomic_load_n(&hsRefusedBy, __ATOMIC_RELAXED) : owner;
    const char* why = pending == 0u ? nullptr : __atomic_load_n(&hsRefusedBox, __ATOMIC_RELAXED) ? hsBoxOver : hsDrawnOver;
    bool blocked = pending != 0u && pending == epoch && !replaced;
    if (intro != BT_HINT_INTRO_MOVE) hsState.introOff = 0;
    if (blocked) {
        if (previousTip == HS_GENERAL) hsState.openingClosed = 1;
        if (previousTip == HS_BLUE && blue) hsState.blueClosed = 1;
        if (previousTip == HS_YELLOW) hsState.yellowClosed = 1;
        if (intro == BT_HINT_INTRO_MOVE) hsState.introOff = 1;
    }

    unsigned shown = __atomic_load_n(&hsReceipt, __ATOMIC_ACQUIRE) & HS_LESSONS;
    bool teachYellow = yellow && !hsYellowLearned && !hsState.yellowClosed && !(shown & HS_YELLOW);
    uint8_t tip = 0, where = BT_HINT_OFF, fade = BT_HINT_FADE;
    bool same = !replaced && apt == hsApt;
    bool live = previousTip == HS_GENERAL ? menu : previousTip == HS_BLUE ? blue : yellow || fired;
    if (previousTip == HS_GENERAL && !menu) {
        // Player action (timing, result or text) and the enemy lead-in can finish a shown dismissal.
        // Never start the lesson here, carry it into defence/return, or displace a shooting lesson.
        live = (shown & HS_GENERAL) && (dismiss || hsState.fade < BT_HINT_FADE) &&
               (phase == 0 || phase == 1) && action >= 0 && action <= 4 && !teachYellow;
    }
    uint8_t oldWhere = L->hintWhere;
    if (available && same && live && !blocked && previousTip != 0u) {
        bool wasShown = (shown & previousTip) != 0u;
        bool stop = dismiss || (previousTip == HS_YELLOW && (fired || hsYellowLearned));
        where = hsWhere(runner, previousTip);
        if (oldWhere == where && (!stop || wasShown) &&
            (previousTip != HS_YELLOW || wasShown || !hsState.yellowClosed)) {
            fade = hsState.fade;
            if (fade != BT_HINT_FADE || stop) --fade;
            if (fade != 0u) tip = previousTip;
        }
    }
    if (available && tip == 0u) {
        if (teachYellow) tip = HS_YELLOW;
        else if (blue && !hsState.blueClosed && !(shown & HS_BLUE)) tip = HS_BLUE;
        else if (menu && !hsState.openingClosed && hsArmed() && !(shown & HS_GENERAL)) tip = HS_GENERAL;
        where = tip != 0u ? hsWhere(runner, tip) : BT_HINT_OFF;
        fade = BT_HINT_FADE;
    }
    unsigned label = tip == HS_BLUE ? BJ_LABEL : tip == HS_YELLOW ? CtrBtnprompt_liveRows[0] + 1u :
                     mode == 2 && bt.hintSeen == BT_HS_ARMED ? BT_GENERAL_LABEL : BT_MENU_LABEL;
    if (tip == HS_YELLOW && hsYellowLearned && previousTip == HS_YELLOW) {
        // Finish the very line the player just followed, including a tutorial SOUL that is gone after this Step.
        label = __atomic_load_n(&btPrompt.want, __ATOMIC_ACQUIRE) & 127u;
    } else if (tip == HS_YELLOW && (tutorial || platform)) {
        unsigned row = CtrBtnprompt_rawConfirm();
        if (!tutorial && row > MAP_ROW_START) where = BT_HINT_OFF;
        else label = (tutorial ? BT_TUTORIAL_LABEL : BT_RAW_LABEL) + row;
    }
    if (where == BT_HINT_OFF || !btPromptGlyphs(label)) tip = 0, where = BT_HINT_OFF;
    bool changed = !same || tip != previousTip || where != oldWhere ||
                   (tip != 0u && label != (__atomic_load_n(&btPrompt.want, __ATOMIC_ACQUIRE) & 127u));
    if (changed && previousTip != 0u) hsSetInk(0);
    hsState.tip = tip;
    hsState.fade = fade;
    hsApt = apt;
    hsPromptPlace(runner, where, (uint16_t) (label | (fade << 7)), !same || tip != previousTip);

    bool opening = available && mode == 2 && intro == BT_HINT_INTRO_MOVE && hsArmed() &&
                   bt.hintSeen != BT_HS_SOUL_DONE && !hsState.introOff;
    uint8_t direct = opening ? btHintIntroPlace(runner) : BT_HINT_OFF;
    if (L->hintLen != BT_FIRE_TAG) {
        if (direct == BT_HINT_OFF || (direct != BT_HINT_LOG && !btHintGlyphs(BT_HINT_DRAG_LEN))) {
            hsHintOff(L);
        } else {
            if (direct != oldWhere || L->hintLen != BT_HINT_DRAG_LEN) {
                if (direct == BT_HINT_LOG) {
                    logInfo(btHintLog, BT_HINT_DRAG_LEN, btHintDragSoul);
                    bt.hintSeen = BT_HS_SOUL_SHOWN;
                }
                BT_HS_TEST(btHintTestUp, (unsigned long) runner->frameCount, (int) direct, BT_HINT_DRAG_LEN,
                           (int) gfxGetScreenFormat(GFX_BOTTOM));
            }
            L->hintLen = BT_HINT_DRAG_LEN;
            __atomic_store_n(&L->hintLevel, 255u, __ATOMIC_RELAXED);
            __atomic_store_n(&L->hintWhere, direct, __ATOMIC_RELEASE);
        }
    }

    hsState.room = runner->currentRoom;
    hsState.owner = hsState.controller = owner;
    uint16_t ink = L->hintWhere != BT_HINT_BOTTOM ? 0 : hsState.tip != 0u ? (uint16_t) ((label << 8) | fade) : L->hintLen;
    if (changed || (ink >> 8) != (hsInk >> 8) || ((ink == 0u) != (hsInk == 0u))) hsSetInk(ink);
    else hsInk = ink;
    // Refusal belongs to the frame's owner, even when its battle ended inside Step.
    if (why != nullptr && (!hsState.logged || hsState.battle != refusedBy)) {
        hsState.battle = refusedBy;
        hsState.logged = 1;
        logInfo(why);
    }
}

static HS_CODE void hsStep(Runner* runner) { hsFireStep(runner); }

// After a Bottom page without the prompt is requested: the twin's ink page, if any, goes once that one is shown.
static HS_CODE2 void hsATwinClean(void) {
    uint32_t ink = __atomic_load_n(&hsATwinInk, __ATOMIC_ACQUIRE);
    if ((ink & 3u) == 1u)
        __atomic_compare_exchange_n(&hsATwinInk, &ink, (ink & ~3u) | 2u, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
}

static HS_CODE2 void hsRefuseFrame(bool boxed) {
    __atomic_store_n(&hsBlocked, hsFrame.epoch, __ATOMIC_RELEASE);
    __atomic_store_n(&hsRefusedBy, hsFrame.controller, __ATOMIC_RELAXED);
    __atomic_store_n(&hsRefusedBox, boxed, __ATOMIC_RELAXED);
    __atomic_store_n(&hsPending, hsFrame.epoch, __ATOMIC_RELEASE);
}

// The finished frame determines whether the *moved* band is safe. Do not clamp to another rail or try again in
// the same stretch when the band is taken. Original Trackpad's blue label never tries the lower rail.
static HS_CODE2 bool hsTipPaint(uint8_t* fb, unsigned bpp) {
    char line[BT_LINE_MAX];
    unsigned label = hsFrame.label, fade = hsFrame.len;
    unsigned len = btFireLine(line, label);
    bool general = hsFrame.tip == HS_GENERAL;
    unsigned ink = general ? BT_HINT_IW(len) : 7u * len + 2u;
    bool twin = hsFrame.twin;
    int x = (int) ((320u - ink) / 2u) + hsFrame.x;
    int y = (int) (hsFrame.pad ? HS_BLUE_PAD_ROW : twin ? HS_A_TWIN_ROW : BT_HINT_ROW) + hsFrame.y;
    if (hsFrame.boxed || x < BT_HINT_MARGIN || x + (int) ink + BT_HINT_MARGIN > 320 || y < BT_HINT_MARGIN ||
        y + 12 + BT_HINT_MARGIN > 240 || !hsBandClear(fb, bpp, (unsigned) x, ink, (unsigned) y)) {
        hsRefuseFrame(hsFrame.boxed);
        return false;
    }
    bool painted = general ? btHintDraw(fb, bpp, (unsigned) x, (unsigned) y, len, hsLevel(fade), false) :
                   btPromptPaintAt(fb, 320u, bpp, (unsigned) y, BT_FIRE_CACHE, label, hsFrame.x, fade, 0);
    if (!painted) return false;
    hsStamp.epoch = hsFrame.epoch, hsStamp.apt = hsFrame.apt;
    hsStamp.x = (unsigned) x, hsStamp.y = (unsigned) y, hsStamp.bpp = bpp;
    hsStamp.tip = hsFrame.tip, hsStamp.ink = (uint16_t) ink, hsStamp.twin = twin;
    hsStamp.label = (uint8_t) label, hsStamp.fade = (uint8_t) fade;
    CtrTap_markTipBottom();
    return twin;
}

void CtrBattletouch_finishTipBottom(u8* page);
HS_CODE2 void CtrBattletouch_finishTipBottom(u8* page) {
    if (hsTipPublish(hsStamp.epoch, hsStamp.apt, hsStamp.tip, BT_HINT_BOTTOM)) {
        if (hsStamp.twin) hsATwinSet(hsStamp.label, hsStamp.x, hsStamp.y, hsStamp.fade);
        return;
    }
    // The queue painted onto a proven-black band, but the page's flip was held past this lesson's end. Restore
    // only that band on the reserved page. The game transfer, page reservation and swap itself still go through.
    unsigned ink = hsStamp.ink;
    unsigned bpp = hsStamp.bpp, stride = 240u * bpp;
    uint8_t* col = page + hsStamp.x * stride;
    uint8_t* band = col + (240u - hsStamp.y - 12u) * bpp;
    for (unsigned x = 0; x < ink; x++, band += stride) memset(band, 0, 12u * bpp);
    GSPGPU_FlushDataCache(col, ink * stride);
    if (hsStamp.twin) hsATwinClean();
}

// Paint only the finished Bottom frame that admitted this exact decision, and never on the shown-page fallback.
static HS_CODE2 void hsSwap(gfxScreen_t screen, bool hasStereo) {
    bool tipTwin = false;
    if (screen == GFX_BOTTOM) {
        uint32_t serial;
        uint8_t* fb = CtrTap_takeHintBottom(&serial);
        if (fb != nullptr && serial == hsFrame.serial && hsTipReceipt(hsFrame.epoch, hsFrame.apt, hsFrame.tip, BT_HINT_BOTTOM)) {
            GSPGPU_FramebufferFormat format = gfxGetScreenFormat(GFX_BOTTOM);
            unsigned bpp = format == GSP_BGR8_OES ? 3u : format == GSP_RGB565_OES ? 2u : 0u;
            if (bpp != 0u && hsFrame.tip != 0u) {
                tipTwin = hsTipPaint(fb, bpp);
            } else if (bpp != 0u) {
                uint32_t len = hsFrame.len;
                uint32_t x0 = (320u - BT_HINT_IW(len)) / 2u;
                const char* soul = btHintSoulText(len);
                bool clear = soul != nullptr
                                 ? hsIntroDraw(fb, bpp, soul, len, hsFrame.level)
                                 : hsBandClear(fb, bpp, x0, BT_HINT_IW(len), BT_HINT_ROW) &&
                                       btHintDraw(fb, bpp, x0, BT_HINT_ROW, len, hsFrame.level, true);
                if (!clear) {
                    hsRefuseFrame(false);
                } else {
                    __atomic_store_n(&hsPainted, hsFrame.epoch, __ATOMIC_RELEASE);
                }
            }
        }
    }
    __real_CtrScreens_pacerSwap(screen, hasStereo);
    if (screen == GFX_BOTTOM && !tipTwin) hsATwinClean();
}

// ===[ bluejump: the blue SOUL's jump prompt ]===
// A tooltip for the Papyrus fight, for when stylus mode is enabled. The flick your stylus to jump text shows only
// while the SOUL is actually blue. The default "tap the touch screen" message can still show at the beginning of the
// fight, but it switches cleanly to the other one when the SOUL goes blue.
// The independent blue tip shares the guarded prompt painter, not FIRE's lesson or the ordinary reminder's lifetime.
// The live blue heart test covers normal and turned gravity. BJ_LABEL is not a Controls row.
//
//
#ifdef __3DS__
#define BJ_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_bluejump")))
#define BJ_RO __attribute__((section(".rodata_bluejump")))
extern const char bjFireText[] __asm__("btFireText");
#else
#define BJ_CODE __attribute__((noinline, noipa, used))
#define BJ_RO
#define bjFireText btFireText
#endif
_Static_assert(BJ_LABEL > MAP_ROW_START + 1 && BJ_LABEL < 0x80, "no confirm row's label, and clear of the Top bit");
static const char bjJumpLine[] BJ_RO = "Flick the stylus up to jump.";
_Static_assert(sizeof(bjJumpLine) - 1 == BT_JUMP_LEN && BT_JUMP_LEN <= BT_FIRE_MAX, "hsAPaint's band holds the line");
int32_t RoomPlan_utstallGroup(Runner* runner);

static const char bjSansController[] BJ_RO = "obj_sansb";
static const char bjSansNormalFight[] BJ_RO = "normalfight";
static struct {
    const DataWin* data;
    int32_t object;
} bjSansNames HS_BSS2;

// Read the opening's own flag, not the first blue turn. Sans sets it to 0 for the opening and to 1 when
// regular combat begins (also when the native skip is taken). The Gallery uses this same controller.
static BJ_CODE bool bjSansOpening(Runner* runner) {
    const DataWin* data = runner->dataWin;
    if (bjSansNames.data != data) {
        bjSansNames.data = data;
        bjSansNames.object = -1;
        for (uint32_t i = 0; i < data->objt.count; i++) {
            const char* name = data->objt.objects[i].name;
            if (name != nullptr && strcmp(name, bjSansController) == 0) {
                bjSansNames.object = (int32_t) i;
                break;
            }
        }
    }
    Instance* sans = bjSansNames.object < 0 ? nullptr : btFirst(runner, bjSansNames.object);
    if (sans == nullptr) return false;
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) bjSansNormalFight);
    return slot >= 0 && btInt(btSlot4(&sans->selfVars, vm->varNameMap[slot].value), -1, false) == 0;
}

// Teach jumping in the standalone fights, never during the Lost Souls reunion.
static BJ_CODE bool bjBlueLesson(Runner* runner) {
    int32_t group = RoomPlan_utstallGroup(runner);
    return (group == 27 || group == 95) && bjSoulBlue(runner) &&
           (group != 95 || !bjSansOpening(runner));
}

// The FIRE prompt's line for its labels; BJ_LABEL: Papyrus's jump line.
static BJ_CODE unsigned btFireLine(char line[BT_LINE_MAX], unsigned label) {
    if (label == BJ_LABEL) {
        const char* s = bjJumpLine;
        unsigned len = 0;
        for (; s[len] != '\0'; ++len) line[len] = s[len];
        return len;
    }
    if (label == BT_MENU_LABEL || label == BT_GENERAL_LABEL) {
        unsigned len = label == BT_MENU_LABEL ? BT_HINT_MENU_LEN : BT_LINE_MAX;
        memcpy(line, btHintTrackpad, len);
        return len;
    }
    if ((label >= BT_RAW_LABEL && label <= BT_RAW_LABEL + MAP_ROW_START) ||
        (label >= BT_TUTORIAL_LABEL && label <= BT_TUTORIAL_LABEL + MAP_ROW_COUNT)) {
        static const char press[] BJ_RO = "FIRE: Press ";
        static const char triggers[] BJ_RO = "L/R or ";
        unsigned len = sizeof(press) - 1u;
        memcpy(line, press, len);
        unsigned row = label - BT_RAW_LABEL;
        if (label >= BT_TUTORIAL_LABEL) {
            row = label - BT_TUTORIAL_LABEL;
            unsigned n = row == MAP_ROW_COUNT ? 3u : sizeof(triggers) - 1u;
            memcpy(line + len, triggers, n);
            len += n;
        }
        if (row <= MAP_ROW_START) {
            const char* key = CtrBtnprompt_rowNames[row];
            for (; *key != '\0'; ++key) line[len++] = *key;
        }
        return len;
    }
    unsigned len = BT_FIRE_LEN;
    if (label == 0 || label > MAP_ROW_START + 1u) len -= sizeof(" or ") - 1;
    for (unsigned i = 0; i < len; ++i) line[i] = bjFireText[i];
    if (len == BT_FIRE_LEN) {
        const char* key = CtrBtnprompt_rowNames[label - 1u];
        for (unsigned i = 0; key[i] != '\0'; ++i) line[len++] = key[i];
    }
    return len;
}


__asm__(".global Battletouch_loadHint\n.set Battletouch_loadHint, btHintLoad\n"
        ".global Battletouch_stepSafe\n.set Battletouch_stepSafe, hsStep\n"
        ".global Battletouch_hintOverride0\n.set Battletouch_hintOverride0, btHintOverride\n"
        ".global Battletouch_swapSafe\n.set Battletouch_swapSafe, hsSwap\n");


#if defined(ENABLE_WAD16) && defined(__3DS__)
__attribute__((noinline, noipa, optimize("Os"), section(".text_fpsghost_hintpage")))
bool CtrTap_hintBottom(void) {
    BtLive* L = __atomic_load_n(&bt.live, __ATOMIC_ACQUIRE);
    return L != nullptr && __atomic_load_n(&L->hintWhere, __ATOMIC_ACQUIRE) == BT_HINT_BOTTOM;
}
#endif

// ===[ The menus: every button from every menu activates on release ]===
//
// Every button can be reached from any place or menu. The pen can press and drag off, and only a release on a
// specific button confirms, so that an accidental tap or a last-second change of mind chooses nothing.
// Nothing that changes the menu happens before
// a release on a target. The core (ctr_touch_core.h) follows the pen over one menu's items (the cursor write: the
// arrows' own result) and confirms on a release on one; this runs before it each frame and moves its state where the
// core alone would stop:
// - in a submenu, the pen on a button (put down on it, or dragged onto it from the submenu's rows or anywhere) is a
//   button press (the core's TOUCH_BUTTON), and it follows the pen from button to button. The button under the pen is
//   lit on the screen by touchui's draw hook (menuLit and menuRect, read by CtrBattletouch_menuLook): nothing in the
//   game changes, the submenu stays as it is. A release on it is the core's way there: the game's Cancel, one every other frame, to the buttons, then the
//   cursor and Confirm (the open button: back to the buttons, nothing confirmed). Dragged off the buttons,
//   it stays a button press until the pen lifts: still lit, the open button still out, the rows not pressed; a release
//   there chooses nothing, and the open one comes back only then. At the buttons, a stroke that
//   lit one keeps it lit off them (the game's cursor), and its release puts the cursor back where the stroke found it;
// - a stroke the core let go of (a pen put down where the stylus does nothing, a press whose menu changed) comes back
//   when a new menu appears under the held pen, unless a button is held (the player's own keys win).
// It runs inside take2's view call, which names Battletouch_view (a second name): the second pair changes call target
// only. A call of the menu read itself from take2 would cost take2 bytes (GCC's register knowledge of a local callee).
// The menu is read here a second time (take2 reads it again after this; only while a press is under way).
static BT_CODE4 void btMenuPress(TouchState* s, const TouchMenu* m) {
    // A press with nothing lit yet, as the core's own on a pen-down off the items: it lights what the pen is on.
    s->mode = TOUCH_PRESS;
    s->ctx = m->ctx;
    s->id = m->id;
    s->item = s->pItem = -1;
    s->saved = s->pCur = m->cursor;
    s->lit = s->pLit = false;
}
// A button's box (room px) on the bottom screen (px, clamped), as take2's pen maps back: below the seam, lift rows down.
static BT_CODE4 void btMenuRect(const CtrBottomView* v, TouchRect r, int32_t seamY, int32_t lift, uint16_t* out) {
    int32_t c[4] = {r.x0, r.y0, r.x1, r.y1};
    for (int32_t i = 0; 4 > i; i++) {
        float o = (i & 1) != 0 ? v->roomY0 : v->roomX0;
        int32_t s = (int32_t) (((float) c[i] - o) / v->roomPerPx);
        if ((i & 1) != 0 && lift > 0 && s + lift >= seamY) s += lift;
        int32_t max = (i & 1) != 0 ? 240 : 320;
        out[i] = (uint16_t) (0 > s ? 0 : s > max ? max : s);
    }
}
// A variable's slot (IntRValueHashMap_findSlot) from this section's own bytes: the header's inline copy is inlined
// here (flatten), never emitted out of line (a local copy of it in the object's catch-all .text would move every late
// word after it: t6's layout check, 104 B).
static BT_CODE4 __attribute__((noinline, flatten)) RValue* btSlot4(IntRValueHashMap* map, int32_t key) {
    return IntRValueHashMap_findSlot(map, key);
}
// The battle's text writer is typing: not waiting (halt 0) and its page not all shown (stringpos short of the length
// the game's X sets it to: the page's characters). Read on a pen-down, or at a speech tap's lift (btSoulPickTap).
static const char btTypeVars[] BT_RO4 = "stringpos\0originalstring";
static BT_CODE4 bool btTyping(Runner* runner) {
    VMContext* ctx = runner->vmContext;
    Instance* w = btFirst(runner, bt.names->obj[O_WRITER]);
    if (w == nullptr || btInt(btSlot4(&w->selfVars, bt.names->id[S_HALT]), 1, false) != 0) return false;
    RValue* v[2];
    const char* name = btTypeVars;
    for (int32_t k = 0; 2 > k; k++, name += strlen(name) + 1) {
        ptrdiff_t at = shgeti(ctx->varNameMap, (char*) name);
        v[k] = 0 > at ? nullptr : btSlot4(&w->selfVars, ctx->varNameMap[at].value);
    }
    if (v[1] == nullptr || v[1]->type != RVALUE_STRING || v[1]->string == nullptr) return false;
    int32_t n = 0;
    for (const char* c = v[1]->string; *c != '\0'; c++) n += ((uint8_t) *c & 0xc0u) != 0x80u;
    return n > btInt(v[0], n, false);
}
// Only the flavour box accepts X to finish typing. Enemy/scripted speech gets the core's Z here; while it types,
// btViewT makes that X and Z, and the game's own readers decide. Control ownership is
// unchanged.
static __attribute__((noinline, section(".text_battletouchbubble"))) bool btFlavourTyping(Runner* runner) {
    return btGet(runner->vmContext, G_MNFIGHT, -1, -1) == 0 && btTyping(runner);
}
// A text tap for btTake: key in place of the core's Z on this take, let go on the next by take2's merge. The player's
// arrows don't stop it: a tap acts as A while the left hand moves.
static BT_CODE4 void btTap(BtLive* L, uint32_t key) {
    L->tap = 1;
    L->tapKey = (uint8_t) key;
    L->tapZone = true;
}
// The skip zone (Papyrus's blue SOUL: a tap on the outer part of the display skips the text, but not right outside
// the box, so that it is a bit lenient without being too
// loose): in a defence with the battle's text up, the bottom screen beyond the box (idealborder) by more than
// BT_ZONE px. Never with the yellow SOUL (movement 1, shot 1), where Z shoots. Never on Original's Trackpad
// (CtrLayout_originalPadView): its box is on Top only, so the whole pad steers and a short still tap anywhere skips
// (btSoulPickTap). The keys of the player's that stop a zone tap: confirm and cancel (the arrows dodge).
#define BT_ZONE 16
#define BT_ZONE_KEYS (TOUCH_KEY_Z | TOUCH_KEY_X | TOUCH_KEY_ENTER | TOUCH_KEY_SHIFT)
enum { BT_TAP_DATE = 2 };
static BT_CODE4 bool btZone(Runner* runner, const CtrBottomView* v, int32_t x, int32_t y) {
    VMContext* ctx = runner->vmContext;
    if (btFirst(runner, bt.names->obj[O_WRITER]) == nullptr) return false;
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    if (h != nullptr && btInt(btSlot4(&h->selfVars, bt.names->id[S_MOVEMENT]), 0, false) == 1
        && btInt(btSlot4(&h->selfVars, BTX->id2[X_SHOT]), 0, false) == 1)
        return false;
    int32_t g = (int32_t) ((float) BT_ZONE * v->roomPerPx);
    return btGet(ctx, G_IDEALBORDER, 0, 0) - g > x || x >= btGet(ctx, G_IDEALBORDER, 1, 0) + g
           || btGet(ctx, G_IDEALBORDER, 2, 0) - g > y || y >= btGet(ctx, G_IDEALBORDER, 3, 0) + g;
}
// The menus' state of a stroke the core let go of: the skip zone, the let-go stroke's menu, the lit
// button, the release's restore point. take2 resets the core (btLetGo) on an input cut (Options, playback, the
// buttons' release-to-arm, HOME, sleep, the lid) or an extension's claim, and then skips its view call; on a new
// runner, room or battle controller it resets it before the view call. btTake forgets after a take whose view call
// didn't reach btMenuFix; btMenuFix forgets when take2's scope or the data file changed since it last ran.
static BT_CODE4 void btForget(BtLive* L) {
    L->zone = false;
    L->deadSeen = false;
    L->fixFlip = false;
    __atomic_store_n(&L->menuLit, (uint8_t) 0, __ATOMIC_RELEASE);
}
// At the buttons: whether the core finds the pen on a button this frame (its lit one within the grown edge, or any),
// on the sample state it uses (the one before the newest when its lift goes back).
static BT_CODE4 __attribute__((noinline)) bool btOnButton(const TouchState* s, const TouchMenu* m, bool back, int32_t x, int32_t y) {
    int32_t item = back ? s->pItem : s->item;
    if ((back ? s->pLit : s->lit) && item >= 0 && Touch_inside(m->item[item], x, y, TOUCH_GROW)) return true;
    return Touch_hit(m->item, m->count, m->valid, x, y) >= 0;
}
static BT_CODE4 void btMenuFix(Runner* runner, CtrBottomView* v) {
    BtLive* L = bt.live;
    TouchState* s = &L->s;
    const TouchPen* p = &L->pen;
    const BtScope* scope = &L->scope;
    if (scope->runner != L->fixScope.runner || scope->room != L->fixScope.room
        || scope->controller != L->fixScope.controller || runner->dataWin != L->fixData)
        btForget(L);
    L->fixScope = *scope;
    L->fixData = runner->dataWin;
    L->fixAt = L->takes;
    if (s->mode != TOUCH_DEAD) L->deadSeen = false;
    __atomic_store_n(&L->menuLit, (uint8_t) 0, __ATOMIC_RELEASE);
    TouchMenu m;
    int32_t slot;
    btRead_menu(runner, &m, &slot);
    // The pen in room px, as take2 maps it for the core this frame: the sample Touch_pen chose (while down, the newest
    // unless it waits; on the release, the newest still one: the sample before when the newest moved more than
    // TOUCH_STILL from it, or when the last frame's waited), and the seam's rows.
    bool still = p->n >= 2 && !Touch_near(p, 0, TOUCH_STILL) && (p->n == 2 || Touch_near(p, 1, TOUCH_STILL));
    int32_t i = p->pen ? p->wait : p->n >= 2 && (L->fixWait || still), py = p->y[i];
    int32_t x = (int32_t) (v->roomX0 + ((float) p->x[i] + 0.5f) * v->roomPerPx);
    int32_t y = (int32_t) (v->roomY0 + ((float) py + 0.5f) * v->roomPerPx);
    int32_t seamY = 0, lift = 0;
    if (m.ctx == TOUCH_CTX_MENU && CtrLayout_bottomSeam(&seamY, &lift) && lift > 0 && py >= seamY - lift)
        y = py >= seamY ? (int32_t) (v->roomY0 + ((float) (py - lift) + 0.5f) * v->roomPerPx) : BT_NOWHERE;
    else
        lift = 0;
    // The two-way choice in text (Papyrus's FLIRT): each answer is three rows of text, and the first
    // slot's rows cover the lowest one only (idealborder[2] + 84 up to 116). A pen above it in the box is on the row
    // below it: the view's corner moves for this sample, so take2 maps it onto the row's top.
    if ((m.id >> 31) != 0 && m.ctx == TOUCH_CTX_MENU && lift == 0 && y >= btGet(runner->vmContext, G_IDEALBORDER, 2, 0)
        && m.item[0].y0 > y) {
        v->roomY0 += (float) (m.item[0].y0 - y);
        y = m.item[0].y0;
    }
    if (!p->pen) {
        // The release: when it goes back to the sample before the newest, and the newest changed the
        // press here (a button for another, a row or the page for a button, a button for the rows), the state that
        // sample left comes back first, so the core's release acts on it (its own step back, pItem, made neutral).
        if (L->fixFlip && !L->fixWait && still) {
            bool pen = s->pen;
            *s = L->sPrev;
            s->pen = pen;
            s->pItem = s->item;
            s->pLit = s->lit;
            s->pCur = m.cursor;
        }
        L->fixFlip = false;
        // At the buttons (the earlier choice comes back only on the release): a stroke that lit a button,
        // released off every button, puts the cursor back where the stroke found it (btTake, after the core).
        if (m.ctx == TOUCH_CTX_MENU && m.atButtons && s->mode == TOUCH_PRESS && s->id == m.id && s->item >= 0
            && !btOnButton(s, &m, i != 0, x, y))
            L->back = (int8_t) (s->saved + 1);
        // The skip zone's tap if its stroke stayed there (text still up, no key of the player's).
        if (L->zone && m.ctx == TOUCH_CTX_DEFENCE && (L->ePrev & BT_ZONE_KEYS) == 0
            && btFirst(runner, bt.names->obj[O_WRITER]) != nullptr)
            btTap(L, btFlavourTyping(runner) ? TOUCH_KEY_X : TOUCH_KEY_Z);
        L->zone = false;
        return;
    }
    L->sPrev = *s;
    L->fixFlip = false;
    L->fixWait = p->wait;
    uint32_t mode = s->mode;
    // The skip zone (btZone): a pen-down there is held from the core (no pen-down for it, so the SOUL isn't steered
    // toward the pen) and waits for its release, the tap. Into the box and its margin, the stroke steers from there
    // (the core's follow: a new SOUL kind, so it starts from the next frame) and never skips.
    if (m.ctx != TOUCH_CTX_DEFENCE || (L->ePrev & BT_ZONE_KEYS) != 0 || CtrLayout_originalPadView(runner)) {
        L->zone = false;
    } else if (mode == TOUCH_IDLE && !s->pen) {
        if (btZone(runner, v, x, y)) {
            L->zone = true;
            s->pen = true;
            s->mode = TOUCH_DEAD;
            s->ctx = m.ctx;
            s->id = m.id;
            return;
        }
    } else if (L->zone && !btZone(runner, v, x, y)) {
        L->zone = false;
        s->mode = TOUCH_FOLLOW;
        s->soul = 0xff;
        s->locked = 0;
        s->face = 0;
        s->lineKey = false;
        return;
    }
    // A pen-down on battle text still typing skips through the dialogue, as a button does:
    // flavour text uses X to finish the line (btTake); enemy/scripted speech retains the core's Z even
    // while typing. On the buttons, a pen-down above them while the flavour box types is X, and nothing once typed
    // (a Z there would pick a button). Native enemy restrictions and live control priority remain native.
    if (mode == TOUCH_IDLE && !s->pen && (m.ctx == TOUCH_CTX_TAP || (m.atButtons && m.item[0].y0 > y)) && btFlavourTyping(runner))
        btTap(L, TOUCH_KEY_X);
    if (mode == TOUCH_DEAD) {
        // The menu (or text) when the let-go stroke is first seen, and again while a button is held: a new menu
        // picks the stroke up.
        if (!L->deadSeen || (L->ePrev & TOUCH_KEY_ABANDON) != 0) {
            L->deadSeen = true;
            L->deadId = m.id;
            return;
        }
        if (m.id == L->deadId || m.ctx != TOUCH_CTX_MENU) return;
        btMenuPress(s, &m);
        L->fixFlip = true;
        mode = TOUCH_PRESS;
    }
    if (m.ctx != TOUCH_CTX_MENU) return;
    // At the buttons, a stroke that lit a button and is off every button keeps it lit (the game's cursor on it) until
    // the pen lifts; the release puts the cursor back (above). Nothing to light here.
    if (m.atButtons) return;
    // The button under the pen. A button press keeps its own within its grown box (as the core's release), and off
    // every button too: the pressed button stays lit and the open one out until the pen lifts (the drag-off rule).
    int32_t k = Touch_hit(m.button, 4, m.buttonValid, x, y);
    if (mode == TOUCH_BUTTON && (0 > k || Touch_inside(m.button[s->item], x, y, TOUCH_GROW))) k = s->item;
    bool down = !s->pen && mode == TOUCH_IDLE; // the core's pen-down makes the same button press
    if (k >= 0 && (down || mode == TOUCH_PRESS || mode == TOUCH_PAGE || mode == TOUCH_BUTTON)) {
        if (!down) {
            L->fixFlip |= mode != TOUCH_BUTTON || s->item != k;
            s->mode = TOUCH_BUTTON;
            s->item = (int8_t) k;
        }
        if (k != m.openButton) {
            // Lit as the game lights the chosen button, and the open one as the others, for this frame's picture.
            btMenuRect(v, m.button[k], seamY, lift, L->menuRect[0]);
            btMenuRect(v, m.button[m.openButton & 3], seamY, lift, L->menuRect[1]);
            __atomic_store_n(&L->menuLit, (uint8_t) 1, __ATOMIC_RELEASE);
        }
    }
}
static BT_CODE4 __attribute__((used)) bool btView(Runner* runner, CtrBottomView* out) {
    bool shown = CtrLayout_bottomView(runner, out);
#ifdef CTRPORT_TOUCH_TEST
    if (!shown && BT_SCRIPTED_VIEW) shown = btTestView(runner, out); // as take2 maps a scripted pen without a view
#endif
    if (shown) btMenuFix(runner, out);
    return shown;
}
// take2's view call reaches btView through btPad (the pad's view, the file's end) and btViewT (battletouchtap,
// below): Battletouch_menus is btViewT's name, Battletouch_menus0 btView's.

#ifdef CTRPORT_TOUCH_TEST
static const char btTapLog[] BT_RO4 = "[touch] f=%lu tap held=%03lx pressed=%03lx\n";
static const char btEarlyLog[] BT_RO4 = "[touch] f=%lu early cur=%d write=%d\n";
static const char btBackLog[] BT_RO4 = "[touch] f=%lu back cur=%d write=%d\n";
#endif
// The cursor early: the cascade's last cancel takes the game back to the buttons
// with the cursor still on the open button, and the button released on was only written two frames later, with the
// Confirm (the cancels' rest frame between): the old button's SOUL showed for those frames. Here the cursor
// (bmenucoord[0]) is written before the Step of the cancel that reaches the buttons, so the buttons appear with the
// released button already chosen; the core's write with the Confirm then finds it there. A stylus-only state with no
// PC twin (a tap has none): one frame early against the arrows (the arrows can move the cursor only once the buttons
// are up). Only from a menu whose Cancel goes straight to the buttons: obj_battlecontroller's Step, with active 1
// and the Cancel pressed, sets bmenuno 0 from 0 < bmenuno < 6, and from 10 (ACT's choices) when obj_talkbt's spec is
// 1 (a special monster, bcstep 0x1234-0x124c; else 10 goes to 2, and 11 to 3: their cascade's next cancel is the one;
// the two-way choice in text is 12). The core sends its cancels from a submenu only (a menu, not the buttons:
// buttonValid is read there), never with a key of the player's pressed (it gives the press up). Only a button one
// arrow from the open one (the class the key twin proved): Left or Right, the row wrapping, past the
// buttons the arrows skip (KeyPress_39: MERCY with mercy 2; mercy 3 keeps ACT). Two arrows away, nothing early. After
// take2 (the core's own decision, on the pen sample it chose) and before the game's Step, which sees this frame's
// keys. On those frames only.
// bmenucoord[0] = k in the type that is there (the arrows' pushi/add keep it), as take2's write. The header's inline
// array read and value makers are inlined here (flatten, as btSlot4).
static BT_CODE4 __attribute__((noinline, flatten)) bool btCursor4(VMContext* ctx, int32_t k) {
    RValue* array = btSlot4(&ctx->globalScopeInstance->selfVars, bt.names->id[G_BMENUCOORD]);
    if (array == nullptr || array->type != RVALUE_ARRAY) return false;
    RValue now = GMLArray_getOnArrayRef(array, 0);
    VM_setArrayElementInSlot(ctx, array, 0, now.type == RVALUE_REAL ? RValue_makeReal((GMLReal) k) : RValue_makeInt32(k));
    return true;
}
static const char btSpecName[] BT_RO4 = "spec";
static BT_CODE4 __attribute__((noinline)) void btCursorEarly(BtLive* L) {
    Runner* runner = bt.runner;
    VMContext* ctx = runner->vmContext;
    TouchMenu m;
    int32_t slot;
    btRead_menu(runner, &m, &slot);
    uint32_t menu2 = m.id & 0xffu, k = (uint32_t) L->s.target, open = (uint32_t) m.openButton & 3u;
    if (menu2 == 20) {
        Instance* t = btFirst(runner, bt.names->obj[O_TALKBT]);
        ptrdiff_t at = shgeti(ctx->varNameMap, (char*) btSpecName);
        if (t == nullptr || 0 > at || btInt(btSlot4(&t->selfVars, ctx->varNameMap[at].value), 0, false) != 1) return;
    } else if (menu2 >= 12) {
        return;
    }
    if ((m.buttonValid >> k & 1u) == 0) return;
    uint32_t r = open, l = open;
    do r = (r + 1u) & 3u; while ((m.buttonValid >> r & 1u) == 0 && r != open);
    do l = (l + 3u) & 3u; while ((m.buttonValid >> l & 1u) == 0 && l != open);
    if (k != r && k != l) return;
    if (!btCursor4(ctx, (int32_t) k)) return;
#ifdef CTRPORT_TOUCH_TEST
    logInfo(btEarlyLog, (unsigned long) bt.frame, (int) m.openButton, (int) k);
#endif
}
// The cursor put back: at the buttons, a stroke that lit a button and was released off every button
// leaves the cursor where the stroke found it (btMenuFix's release: L->back), not on the last button it lit. After
// take2, before the game's Step, as the core's own writes; not with a key of the player's held (their press reads the
// cursor as it is), nor once the buttons are gone or that button can't be chosen.
static BT_CODE5 void btCursorBack(BtLive* L) {
    int32_t k = L->back - 1;
    L->back = 0;
    Runner* runner = bt.runner;
    TouchMenu m;
    int32_t slot;
    btRead_menu(runner, &m, &slot);
    if ((L->ePrev & TOUCH_KEY_ABANDON) != 0 || m.ctx != TOUCH_CTX_MENU || !m.atButtons || 0 > k || k > 3
        || (m.valid >> k & 1u) == 0 || k == m.cursor)
        return;
    if (!btCursor4(runner->vmContext, k)) return;
#ifdef CTRPORT_TOUCH_TEST
    logInfo(btBackLog, (unsigned long) bt.frame, (int) m.cursor, (int) k);
#endif
}
// The slot's CtrInput_take wrap branches here (a second name, Battletouch_take): take2, then a text tap's key
// (btMenuFix: X, or Z in the skip zone once the text is typed) in place of the core's Z, on this frame. A button held,
// or pressed this take (a whole physical tap between samples has its pressed edge and no held level), is
// the player's: no tap (L->tapZone: confirm and cancel only, the arrows walk or dodge on). The tap is the stylus's key
// itself: this frame's edges are take2's merge as it would be with the tap's key for the core's Z (the
// player holds neither now: the check above), and take2's tPrev holds the key, so the next frame's merge lets it go,
// or keeps it held under a physical press of the same key, and a physical Z is not taken for the stylus's.
#if defined(CTRPORT_M0B)
static CtrInputEdges btTakeWait(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled,
                                bool suppressHeld, CtrInputStats* stats);
#define BT_TAKE2 btTakeWait
#else
#define BT_TAKE2 Battletouch_take2
#endif
static BT_CODE4 __attribute__((used)) CtrInputEdges btTake(const CtrInputMap* map, uint32_t held, uint32_t down,
                                                           bool enabled, bool suppressHeld, CtrInputStats* stats) {
    BtLive* L = bt.live;
    uint32_t ePrev = L != nullptr ? L->ePrev : 0u, tPrev = L != nullptr ? L->tPrev : 0u; // last frame's, as take2's
    CtrInputEdges e = BT_TAKE2(map, held, down, enabled, suppressHeld, stats);
    L = bt.live;
    if (L == nullptr) return e;
    // take2 didn't reach the menus this take (a cut, a claim, no bottom view, nothing under way): btForget.
    if (L->fixAt != L->takes) btForget(L);
    L->takes++;
    // A cancel of the core's going to the game this frame (rest: sent this frame; pressed: not merged away under the
    // player's held X) with a button to open at the buttons: btCursorEarly.
    if (L->s.mode == TOUCH_CASCADE && L->s.rest && L->s.target >= 0 && (e.pressed & TOUCH_KEY_X) != 0)
        btCursorEarly(L);
    if (L->back != 0) btCursorBack(L);
    if (L->tap == 0) return e;
    uint32_t key = L->tapKey;
    uint32_t competing = btRawPressed;
    if (L->tap == BT_TAP_DATE) {
        // The native action samples held Z/Enter or X/Shift. A completed physical press/release of the
        // same action cannot supply that hold: let the admitted stylus tap supply it instead. A held
        // (including promoted) button or a press for the other action still takes precedence.
        uint32_t action = key == TOUCH_KEY_Z ? TOUCH_KEY_Z | TOUCH_KEY_ENTER : TOUCH_KEY_X | TOUCH_KEY_SHIFT;
        competing &= ~(btRawTap & action);
    }
    L->tap = 0;
    if (((L->ePrev | competing) & (L->tapZone ? BT_ZONE_KEYS : TOUCH_KEY_ABANDON)) != 0) return e;
    uint32_t z = L->tPrev & TOUCH_KEY_Z & ~key; // the core's Z this frame, which the tap replaces
    e.held = (e.held & ~z) | key;
    e.pressed = (e.pressed & ~(z | key)) | (key & ~ePrev);
    e.released = (e.released & ~key) | (z & (ePrev | tPrev));
    L->tPrev = (L->tPrev & ~z) | key;
#ifdef CTRPORT_TOUCH_TEST
    logInfo(btTapLog, (unsigned long) bt.frame, (unsigned long) e.held, (unsigned long) e.pressed);
#endif
    return e;
}
__asm__(".global Battletouch_take0\n.set Battletouch_take0, btTake\n");

// ===[ The relative touchpad: an Original battle on the top screen with nothing of it below ]===
//
// Classic shows the battle on the top screen only, and a two-target layout whose Original battle
// could not move down (a refused pair) keeps it there: no bottom view (CtrLayout_bottomView false), so the stylus had
// nothing to map to. There, in a defence with Menus and SOUL, the bottom screen is a laptop-style pad: the pen-down's
// place stands for the SOUL's centre, and the SOUL is steered by the pen's motion from there, 2 room px per screen px
// (one top-screen px per bottom px). It is a view (take2's straight-line map, its corner moved), so the core runs as it
// does on the bottom screen: the follow law (held arrows at the game's speed), every SOUL's rule, the merge, the lift.
// A still pen holds the SOUL still; a new stroke starts again from where the SOUL is (the clutch).
// - The target travels across the arena. At a wall, move the corner by the overshoot so the next inward sample
//   can steer away immediately. Purple's y still selects a thread.
// - Green: the corner moves with the SOUL (the game glides it into place), so the pad is a stick around the pen-down.
// - Yellow: the pen-down is on the SOUL by construction, so each stroke starts with one shot (the core's yellow
//   pen-down); steering never shoots after it. Z on a button fires the rest.
// - No menu taps (the bottom screen shows nothing of the menus, so taps on it would be blind): with a menu
//   up the pad maps nothing and the buttons play the menus. Text that waits for Z and the FIGHT bar take a tap
//   anywhere, as on the bottom screen (TOUCH_CTX_TAP is position-free).
// The SOUL's centre is read here as btCentre reads it (Muffet's purple SOUL while it exists, else obj_heart): a direct
// call of btCentre or btRead_soul2 from this section would let GCC clone them and move existing code. Test builds keep
// scripted runs on their test view unless the game folder has touchpad.txt.
#define BT_PAD_GAIN 2.0f
#ifdef CTRPORT_TOUCH_TEST
static const char btPadPath[] BT_RO4 = CTRPORT_GAME_DIR "/touchpad.txt";
static int8_t btPadAsked = -1; // test builds only
static BT_CODE4 bool btPadTest(void) {
    if (0 > btPadAsked) {
        FILE* f = fopen(btPadPath, btModeR);
        btPadAsked = f != nullptr;
        if (f != nullptr) fclose(f);
    }
    return btPadAsked != 0;
}
#endif
bool Battletouch_menus(Runner* runner, CtrBottomView* out);
static bool btPadClamp(Runner* runner, Instance* soul, bool purple, bool scene, float* x, float* y);
static void btPadJumpLead(Runner* runner, Instance* soul, float x, float y, float* cx, float* cy);
static BT_CODE5 __attribute__((used)) bool btPad(Runner* runner, CtrBottomView* out) {
    bool asked = false;
#ifdef CTRPORT_TOUCH_TEST
    asked = BT_SCRIPTED_VIEW && btPadTest();
#endif
    if (!asked && Battletouch_menus(runner, out)) return true;
    BtLive* L = bt.live;
    const TouchPen* p = &L->pen;
    bool was = L->padDown;
    L->padDown = false;
    if ((BT_SCRIPTED_VIEW && !asked) || CtrScreens_onBottom || !p->pen) return false;
    TouchMenu m;
    int32_t slot;
    btRead_menu(runner, &m, &slot);
    if (m.ctx == TOUCH_CTX_TAP) {
        *out = (CtrBottomView) {0.0f, 0.0f, BT_PAD_GAIN};
        return true;
    }
    Instance* h = nullptr;
    int32_t obj = BTX->obj2[P_PURPLE];
    if (m.ctx == TOUCH_CTX_DEFENCE && btMode() == 2) {
        h = btFirst(runner, obj);
        if (h == nullptr) h = btFirst(runner, obj = bt.names->obj[O_HEART]);
    }
    DataWin* dw = runner->dataWin;
    if (h == nullptr || h->objectIndex != obj || 0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count) {
        // Test builds (touchpad.txt): a pen on nothing, so take2's test view never maps a menu (as Classic).
        if (asked) *out = (CtrBottomView) {(float) BT_NOWHERE, (float) BT_NOWHERE, 0.0f};
        return asked;
    }
    Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    float sx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
    float sy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    // The pen as take2 maps it this frame (the sample Touch_pen chose), at the pad's scale.
    int32_t i = p->wait ? 1 : 0;
    float px = ((float) p->x[i] + 0.5f) * BT_PAD_GAIN, py = ((float) p->y[i] + 0.5f) * BT_PAD_GAIN;
    // Green: the player never moves the SOUL, but the game does (it glides to the box's centre as Undyne's turn
    // starts), so the corner moves with it: the pad is a stick around the pen-down, centred on the SOUL wherever the
    // game has it (a pen put down during the glide would otherwise aim off-centre the whole turn: Azahar pad47b).
    // The kind is the one the core followed last frame: btRead_menu's answer is the first slot's (red only), and
    // btRead_soul2 runs after this call (calling it here would clone it). A change re-anchors a frame later.
    bool green = L->s.soul == TOUCH_SOUL_GREEN;
    float cx = green ? sx : 0.0f, cy = green ? sy : 0.0f;
    if (!was || !L->s.pen || green != L->padGreen) {
        // The core's pen-down (or the first frame of a defence under a held pen, or a new SOUL under it): the pen
        // stands for the SOUL.
        L->padX0 = sx - px - cx;
        L->padY0 = sy - py - cy;
        L->padGreen = green;
    }
    if (!green) {
        bool purple = obj == BTX->obj2[P_PURPLE];
        float x = h->x + L->padX0 + px - sx, y = h->y + L->padY0 + py - sy;
        if (btPadClamp(runner, h, purple, false, &x, &y)) {
            L->padX0 = x - h->x + sx - px;
            L->padY0 = y - h->y + sy - py;
            if (!purple) btPadJumpLead(runner, h, x, y, &cx, &cy);
        }
    }
    L->padDown = true;
    *out = (CtrBottomView) {L->padX0 + cx, L->padY0 + cy, BT_PAD_GAIN};
    return true;
}
__asm__(".global Battletouch_view1\n.set Battletouch_view1, btPad\n"); // take2's call: btDrView (stylus2, the end)

// ===[ Taps on speech, a stroke held into a defence, the game over ]===
//
// A stylus tap on battle dialogue, the lines before the soul arena included, skips or plays out the text, as B does
// on console and as the game does for its normal dialogue. A tap while an enemy's line is playing skips it as the
// real game would. Tapping the dialogue in the game-over screen works too, but the game gives no way to skip that
// text, so a tap there acts only between lines, as in the game. The rules also keep the purple SOUL following the
// pen, where it would otherwise be left behind when the pen was down before
// Muffet's box moved. The rules, each on take2's view call, after btMenuFix and before the core's step:
// (a) A pen-down on battle text still typing outside the flavour box (mnfight neither 0, btMenuFix's X, nor 2, the
//     defence) presses X and Z together on that frame, as a player pressing both keys. The game's readers decide.
//     The base text writer reads Z only, and only once its page is typed (Other_10: halt 1 the next page, 2 and 4
//     the end; at halt 0 Z does nothing). The X skips write the string position only, never a ready halt (1, 2 or
//     4) for the typing writer before its Z is read, so the pair never turns a page that is still typing.
//     X finishes the line where the game has an X skip for that speech (Muffet's own Step, not gated by mnfight;
//     the shared text-skip script's callers; Mettaton's third form), and Z ends it where the enemy's own timer
//     reads Z (Undyne's alarm 5 gate and the bosses built the same way), as before. Once typed, the core's Z alone.
// (b) The skip zone's tap (btMenuFix's, a defence with text up) while the text types: X and Z, for the same reason.
// (c) A text tap held into a defence: the core gave that stroke up (TOUCH_DEAD) and the SOUL waited for a lift; it
//     follows the pen from the defence's first frame now, as a pen put down then (while the pen is held
//     the SOUL is driven toward the point under the pen every frame, within the game's limits). Only a text tap's
//     stroke (ctx TAP): a defence's own stroke the defence's end gave up stays given up, and the skip zone keeps its
//     strokes until they enter the box.
// (d) The game-over room (no battle controller): a pen-down is one Z, the key its writer and the defeated SOUL
//     read there (nothing reads X), so a tap does what Z does: nothing while a line types, the next
//     page once it is typed, the screen's end after the last. One press a pen-down. The whole panel, as touchui's
//     text taps (the game may be on either screen).
// (e) In trackpad mode a tap on the bottom screen skips dialogue too:
//     btMenuFix's flavour X (mnfight 0, the box's text typing) runs only where a Bottom view maps the pen. With none
//     (Original with the game on Top, the twin's box text after a menu, Menus only's dark Bottom, a battle 3DS Mode
//     keeps on Top) the pad still gave that text the core's Z, which a typing page ignores. There, the same pen-down
//     on the same text (ctx TAP or the root's typing flavour; not a list) is the same X, which picks nothing.
// A tap goes through btTake as btMenuFix's do (btTap): in place of the core's Z, never with the player's confirm or
// cancel held; held arrows don't stop it. btPad's call of Battletouch_menus reaches btViewT, which calls btView by its
// second name (Battletouch_menus0).
#define BT_CODET __attribute__((noipa, used, section(".text_battletouchtap")))
#define BT_ROT __attribute__((section(".rodata_battletouchtap")))
bool Battletouch_menus0(Runner* runner, CtrBottomView* out);
static const char btOverRoom[] BT_ROT = "room_gameover";
static uint32_t btDateText(Runner* runner, bool down);
static BT_CODET bool btViewT(Runner* runner, CtrBottomView* out) {
    BtLive* L = bt.live;
    TouchState* s = &L->s;
    bool down = L->pen.pen && !s->pen && s->mode == TOUCH_IDLE; // the core's pen-down this frame
    bool shown = Battletouch_menus0(runner, out);
    uint32_t key = 0;
    bool date = false;
    if (btFirst(runner, bt.names->obj[O_BC]) == nullptr) {
        // (d) The game over: Z, once a pen-down (what its writer and the defeated SOUL read). The dates: their speech
        // and their open two-way choice (btDateText).
        const Room* room = runner->currentRoom;
        key = btDateText(runner, down);
        date = key != 0;
        if (down && room != nullptr && room->name != nullptr && strcmp(room->name, btOverRoom) == 0)
            key = TOUCH_KEY_Z;
    } else if (runner->vmContext->globalScopeInstance != nullptr) {
        int32_t mnfight = btGet(runner->vmContext, G_MNFIGHT, -1, -1);
        if (mnfight == 2) {
            // (b) The skip zone's Z while the page types: X and Z.
            if (L->tap != 0 && L->tapZone && L->tapKey == TOUCH_KEY_Z && btTyping(runner))
                L->tapKey = (uint8_t) (TOUCH_KEY_X | TOUCH_KEY_Z);
            if (btMode() == 2 && L->pen.pen && s->pen && s->mode == TOUCH_DEAD && s->ctx == TOUCH_CTX_TAP && !L->zone) {
                // (c) As btMenuFix's zone stroke into the box: a new SOUL kind, so the core's law reads the pen next frame.
                s->mode = TOUCH_FOLLOW;
                s->ctx = TOUCH_CTX_DEFENCE;
                s->soul = 0xff;
                s->locked = 0;
                s->face = 0;
                s->lineKey = false;
            }
        } else if (mnfight != 0 && down && L->tap == 0 && btTyping(runner)) {
            key = TOUCH_KEY_X | TOUCH_KEY_Z; // (a) speech while it types
        } else if (mnfight == 0 && !shown && down && L->tap == 0 && btTyping(runner)) {
            TouchMenu m;
            int32_t slot;
            btRead_menu(runner, &m, &slot);
            if (m.ctx == TOUCH_CTX_TAP || m.atButtons) key = TOUCH_KEY_X; // (e) the flavour box's X with no Bottom view
        }
    }
    if (key != 0) {
        btTap(L, key);
        if (date) L->tap = BT_TAP_DATE;
    }
    return shown;
}
__asm__(".global Battletouch_menus0\n.set Battletouch_menus0, CtrBattletouch_twinMenus\n" // twinone (the file's end)
        ".global Battletouch_menus\n.set Battletouch_menus, btViewT\n");

// ===[ The menus' look: no menu SOUL after a touch, all orange after a re-tap, ITEM's edges (battletouch) ]===
//
// The menu layout and hit targets follow the same draw hook. touchui's
// draw hook (runner.c, the default sprite draw) owns the picture, the buttons' included: it reads
// CtrBattletouch_menuHide, then asks CtrBattletouch_menuLook() about the instance being drawn, and leaves out the menu
// SOUL or draws a button's frame 0 (its icon) in yellow or orange ink instead of the game's frame. This section keeps
// the state behind the answer, and ITEM's edges. No existing byte
// changes: btTake keeps its body and gets a second name (Battletouch_take0); Battletouch_take (the slot's branch)
// names this section's btTakeM, which calls it first. Own sections (.text_battletouchmenu, .rodata_battletouchmenu,
// .bss_battletouchmenu), appended after every older late tenant; the existing helpers are called, never copied.
// - Provenance (CtrBattletouch_menuHide): set by an admitted menu touch (a stroke the core takes as a press in a menu:
//   an item, a button, the page label, or the pen off them all, which follows onto one) with no key of the player's
//   on that take. Cleared by the first physical press, in the battle menu, of a game key the menus read, by the
//   logical key so a remap follows it: Z, X, C, Enter, Shift, Ctrl and the arrows (A, B, X, Y, START, the D-pad and
//   Circle Pad as shipped; L, R, ZL, ZR and SELECT send none). Keys taken outside the menu (the defence, enemy speech,
//   the FIGHT bar) leave it: it carries across turns. The stylus's own keys (a tap, a cancel, a confirm, an edge's
//   Left or Right) are never the player's: take2 keeps those apart (its ePrev is the buttons' alone).
// - The look (the query, at draw time, from the live setting and phase): the stylus on (Menus and SOUL, or Menus),
//   provenance set in this battle, the battle in its menu (active 1, mnfight 0, myfight 0): at the buttons, or in a
//   list the stylus can tap until the pen lights one of its options (then the stock heart, on that option, for as long
//   as that list is up; a list entered again, or another, starts hidden). BT_LOOK_HIDE for the menu SOUL (obj_heart);
//   BT_LOOK_FRAME0 for the chosen button (bmenucoord[0]; in a list, any, the open one): its icon, yellow.
//   Never the defence (the same instance), enemy speech, the FIGHT bar, ACT's or ITEM's text, the two-way choice,
//   Japanese ITEM.
// - A held stroke's lit or put-out button (what btMenuPaint recoloured; btMenuFix's menuLit, this frame): in a list, the
//   pressed button BT_LOOK_FRAME0 (lit, yellow), on it or dragged off every button, and the open one BT_LOOK_FRAME0 |
//   BT_LOOK_ORANGE (put out: plain frame 0) until the pen lifts; at the buttons nothing (the game's cursor is on the
//   pressed button). Equal rects (only the open one out) are no longer set.
// - All orange (BT_LOOK_ORANGE): set when a release on the open button goes back to the buttons (the core's cascade
//   with no target). Cleared by the stylus's next confirm, the player's first menu key, or leaving the menu.
// - ITEM's edges (English): no item's rectangle reaches the bottom screen's outer 32 px columns (btReadT, take2's
//   menu read), so a pen-down there is a press on nothing (or the page label's), and the core's
//   press on nothing there is held from the core (TOUCH_DEAD, as the skip zone). Two pages: released in its column
//   (4 px grown), the cursor goes to that side's column of its row (btWrite) and the game's own Left or Right turns
//   the page. One page: its lift does nothing, and the stroke changes no look. Released elsewhere, under a key, or
//   after the menu changed: nothing.
// - Lifetime: Options (enabled false) keeps every flag and takes no key as the player's; the setting Off clears them.
//   A new battle controller (a new battle, a replaced controller), none (the battle's end, the game over, a load)
//   or another data file clears them.
#define BT_CODEM __attribute__((noipa, used, section(".text_battletouchmenu")))
#define BT_ROM __attribute__((section(".rodata_battletouchmenu")))
// BT_BSSM: the menus' late state, NOBITS on 3DS (with btRawPressed, above).
// The query's flags (BT_LOOK_HIDE, BT_LOOK_ORANGE, BT_LOOK_FRAME0) and the two exports, in one header shared with
// touchui's draw hook. Three lines, as the three #defines were: no line below moves.
#include "ctr_battletouch_look.h"
#define BT_LOOK_KEYS (TOUCH_KEY_ABANDON | 1u << GAME_KEY_C | 1u << GAME_KEY_CTRL)
#define BT_EDGE 32        // ITEM's edge columns, bottom-screen px
typedef struct {
    uint8_t orange;      // all orange
    uint8_t shown;       // the list where the pen lit an option (bmenuno times 2, or 1: ITEM's pages one list)
    uint8_t edge;        // the held stroke's ITEM edge: 1 left, 2 right; 0 none
    uint8_t spare;
    uint32_t edgeId;     // the menu the edge's stroke went down in
    uint32_t controller; // the battle controller's instance id when provenance was set
    const void* data;    // the data file then
} BtLook;
static BtLook btLook BT_BSSM;
// The one byte touchui's forwarder reads before it calls CtrBattletouch_menuLook()
// (exported by this name, its only one). It means only: touch provenance is live and the setting is on. It is set
// from the touch alone (btTakeM, on the take of the admitted touch, before that frame's game Step), never from the
// menu's phase, so a menu the game opens on the touch's own frame is already hidden at that frame's draw. It is
// cleared by the player's menu key, the setting Off, and a new or absent battle or data file. A stale 1 (the setting
// just turned Off, the battle gone) is harmless: the query reads the live setting and phase at draw time. A stale 0
// while the last menu input was a touch can't happen.
uint8_t CtrBattletouch_menuHide BT_BSSM;
#ifdef CTRPORT_TOUCH_TEST
static const char btLookLog[] BT_ROM = "[touch] f=%lu look hide=%d orange=%d shown=%d edge=%d pulse=%03lx\n";
#endif

// The stylus on and this data file's names read: the runner, else none.
static BT_CODEM Runner* btLookOn(void) {
    Runner* runner = bt.runner;
    BtNames* names = bt.names;
    return runner != nullptr && names != nullptr && names->named && names->namesFor == runner->dataWin && btMode() != 0
           ? runner : nullptr;
}
// Appended, out of the pad (28 B): the pad's room went to drawSelfLook's two-draw ink.
static BT_CODEM void btLookReset(void) {
    CtrBattletouch_menuHide = 0;
    btLook.orange = btLook.shown = btLook.edge = 0;
    btLook.spare = 0; // turned gravity's state (btTurned, below)
}
// The battle's menu as the touch reads it (btRead_menu, into *m and *slot), when the battle is in it (btRead_menu's
// menu context: active 1, mnfight 0, myfight 0; or the two-way choice, its id's top bit, left out): bmenuno times 2,
// else -1. A list the stylus taps has
// *slot 1 or more (targets, ACT, English ITEM, MERCY; not Japanese ITEM's scrolling rows).
#define BT_MENU8 __attribute__((aligned(8))) // btLookMenu's callers' TouchMenu: its hint's alignment
static void bjOneTarget(Runner* runner, TouchMenu* m, int32_t slot); // a one-name target list's row is the box (below)
static BT_CODEM int32_t btLookMenu(Runner* runner, TouchMenu* m, int32_t* slot) {
    // m as aligned as the old callers' locals (GCC passes a pointer's known alignment into btRead_menu's copies). True
    // for both callers: their locals are BT_MENU8 (tools/analysis/battletouch_menu_align.py checks the
    // built objects' call sites).
    btRead_menu(runner, __builtin_assume_aligned(m, 8), slot);
    // A one-name target list's row as take2's read (btReadCh) makes it, the whole box: Original's twin takes its
    // strokes from this read, so both routes tap the same rows.
    bjOneTarget(runner, m, *slot);
    return m->ctx == TOUCH_CTX_MENU && (int32_t) m->id >= 0 ? (int32_t) (m->id & 0xffu) : -1;
}

// ===[ The menu's SOUL: the outgoing attack's leftovers ]===
// Once the battle controller has handed the SOUL back to the menu (the player's turn: global mnfight 0, written in the
// same Step as the SOUL's place at the buttons), the outgoing attack's leftover projectiles do not damage it in Split.
// Collisions are tested and run as on PC, every callback included; what is not run is the hit itself, where the game's
// assets show it to be the attack's and damage alone: a declared projectile's user event called from its own SOUL
// collision event (CtrBattletouch_menuSpares, asked by vm_builtins.c's event_user). While the SOUL can still be steered
// (the attack, the rise before the hand-back) and from the next attack on (mnfight 1, 2), the hit runs; so it does in
// Original and in a Split battle with no composed interval standing (CtrM0b_splitStands), and for every projectile no
// row declares. Pictures, positions, lifetimes and every other event are unchanged. The stylus's menu SOUL
// (btMenuSoulReachable, below) counts a declared leftover as no reach on the same admission, btSpareRow (without it,
// after G256's first blaster turn the SOUL showed on ACT for about a second, touch the last input).
// Each row is a projectile that only its attack makes, and a user event that is damage alone, as the game's bytecode
// shows:
//   G256, its leftover bullet (BT_SPARE_BULLET), user event 7. Only the attack's generator makes it (the volleys of its
//   Step, and its Keyboard 32 event), a generator the boss body starts for this attack; its one child (a trail) has no
//   collision event, and the SOUL has none for it. Its SOUL collision event is event_user(7) alone, its parent's
//   damage event: the standard damage (HP, invulnerability, the hurt sound and shake) and the boss's HP floor.
#if defined(CTRPORT_M0B)
bool CtrM0b_splitStands(Runner* runner, int32_t group); // ctr_m0b.inc: a composed Split interval of `group` stands now
enum { BT_SPARE_HEART, BT_SPARE_PURPLE, BT_SPARE_BULLET, BT_SPARE_PHASE, BT_SPARE_GROUP, BT_SPARE_NAMES };
static const char btSpareNames[] BT_ROM = "obj_heart\0obj_purpleheart\0obj_ultimabullet\0mnfight\0battlegroup";
static const struct {
    int16_t group;
    uint8_t object, user;
} btSpared[] BT_ROM = {{256, BT_SPARE_BULLET, 7}};
static struct {
    const DataWin* dw;            // the data the ids are for (nullptr: none yet)
    int32_t id[BT_SPARE_NAMES];   // object indices, then the two globals' variable ids (-1: not in the data)
} btSpare BT_BSSM;
#if defined(CTRPORT_TOUCH_TEST)
static const char btSpareLog[] BT_ROM = "[touch] menu SOUL: step %d: user event %d of %s left out (the outgoing attack's)\n";
static uint8_t btSpareSaid BT_BSSM; // lines said (the first 8)
#endif

// The names in the loaded data, once a data.
static BT_CODEM __attribute__((noinline)) void btSpareLook(const DataWin* dw) {
    btSpare.dw = dw;
    const char* n = btSpareNames;
    for (uint32_t k = 0; BT_SPARE_NAMES > k; k++, n += strlen(n) + 1) {
        btSpare.id[k] = -1;
        if (BT_SPARE_PHASE > k) {
            for (uint32_t i = 0; dw->objt.count > i && 0 > btSpare.id[k]; i++)
                if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, n) == 0) btSpare.id[k] = (int32_t) i;
        } else {
            for (uint32_t i = 0; dw->vari.variableCount > i && 0 > btSpare.id[k]; i++) {
                const Variable* v = &dw->vari.variables[i];
                if (v->name != nullptr && 0 <= v->varID && v->instanceType == INSTANCE_GLOBAL && strcmp(v->name, n) == 0)
                    btSpare.id[k] = v->varID;
            }
        }
    }
}

// Whether battle global `k` (BT_SPARE_PHASE, BT_SPARE_GROUP) is now a number equal to `want`, as GML's == compares.
static BT_CODEM bool btSpareIs(Runner* runner, int32_t k, GMLReal want) {
    const RValue* v = 0 > btSpare.id[k] ? nullptr : IntRValueHashMap_findSlot(&runner->vmContext->globalScopeInstance->selfVars, btSpare.id[k]);
    GMLReal x;
    if (v == nullptr) return false;
    switch (v->type) {
        case RVALUE_REAL: x = v->real; break;
        case RVALUE_INT32: case RVALUE_BOOL: x = (GMLReal) v->int32; break;
#ifndef NO_RVALUE_INT64
        case RVALUE_INT64: x = (GMLReal) v->int64; break;
#endif
        default: return false;
    }
    return GMLReal_fabs(x - want) <= GML_MATH_EPSILON;
}

// The one admission the hit and the stylus's SOUL both ask: the row `object` is in the battle's group, the battle in
// the player's turn (the SOUL in the menu), a composed Split interval of that group standing (-1: none; the hit runs).
static BT_CODEM __attribute__((noinline)) int32_t btSpareRow(Runner* runner, int32_t object) {
    if (btSpare.dw != runner->dataWin) btSpareLook(runner->dataWin);
    for (uint32_t k = 0; sizeof btSpared / sizeof btSpared[0] > k; k++) {
        if (0 > object || object != btSpare.id[btSpared[k].object] || !btSpareIs(runner, BT_SPARE_GROUP, btSpared[k].group))
            continue;
        return btSpareIs(runner, BT_SPARE_PHASE, 0) && CtrM0b_splitStands(runner, btSpared[k].group) ? (int32_t) k : -1;
    }
    return -1;
}

// A SOUL object: the purple SOUL, or the red SOUL's object or a descendant (the data's own SOUL objects).
static BT_CODEM bool btSpareSoul(Runner* runner, int32_t object) {
    return 0 <= object && (object == btSpare.id[BT_SPARE_PURPLE] ||
                           (0 <= btSpare.id[BT_SPARE_HEART] &&
                            VM_isObjectOrDescendant(runner->dataWin, object, btSpare.id[BT_SPARE_HEART])));
}

// vm_builtins.c's event_user, before `inst`'s user event `user` runs (asked only from a collision event): true leaves
// the hit out. The call is `inst`'s own collision event with the SOUL as the dispatch runs it (self `inst`, the handler
// `inst`'s own object's, its subtype a SOUL object, other a live SOUL instance), and `user` is the row's.
BT_CODEM bool CtrBattletouch_menuSpares(Runner* runner, const Instance* inst, int32_t user) {
    const VMContext* vm = runner->vmContext;
    const Instance* soul = vm->otherInstance;
    if (vm->currentEventType != EVENT_COLLISION || vm->currentInstance != inst ||
        vm->currentEventObjectIndex != inst->objectIndex || soul == nullptr || soul->destroyed)
        return false;
    int32_t k = btSpareRow(runner, inst->objectIndex);
    if (0 > k || btSpared[k].user != user || !btSpareSoul(runner, vm->currentEventSubtype) ||
        !btSpareSoul(runner, soul->objectIndex))
        return false;
#if defined(CTRPORT_TOUCH_TEST)
    if (8 > btSpareSaid) btSpareSaid++, logInfo(btSpareLog, (int) runner->frameCount, (int) user, runner->dataWin->objt.objects[inst->objectIndex].name);
#endif
    return true;
}
#endif

// bluejump (the SOUL has to be on screen while the UI bones can damage it): the
// menu SOUL is hidden after a stylus menu touch only while nothing can hit it. It stays drawn (the game's own draw, its
// hit flicker included, where its hitbox is) while a live instance of an object with a collision event against it (or
// its ancestors) is up, seen or not (a collision ignores visible): Sans's menu bones in his second half, and any other
// attack that reaches the menu. The SOUL's own events (the box's four walls, always up) say nothing about bullets.
// Both looks (the stock one here, Original's twin at the file's end) ask it. Which objects can hit the SOUL is the
// game data's (the flattened collision events: a child inherits its parent's), so it is worked out once per data and
// SOUL object: btReach keeps only the roots, the objects that hit it with no ancestor that does, because a root's
// instance list (instancesByObject) holds its descendants' instances too. UNDERTALE Steam and GOG: 69 objects own such
// an event, 141 have one once flattened, 26 roots (test_battletouch.py's census checks BT_REACH_MAX against both). Past
// BT_REACH_MAX every ask scans the events, as the first version did; each ask otherwise reads the roots' live
// instances only (no walk of the 850 events on each draw).
#ifdef __3DS__
#if defined(CTRPORT_TOUCH_TEST)
static const char btReachLog[] BT_ROM = "[touch] menu SOUL reachable: %s\n";
static int32_t btReachLast BT_BSSM; // the object last logged, plus 1; 0: none
#endif
enum { BT_REACH_MAX = 32 }; // UNDERTALE: 26 roots
static struct {
    const void* made; // the flattened events the list was made from (nullptr: none)
    int32_t soul;     // the SOUL's object index it was made for
    uint8_t n;        // roots in obj; BT_REACH_MAX + 1: more than fit (each ask scans the events)
    int16_t obj[BT_REACH_MAX];
} btReach BT_BSSM;
// An event of ev names the SOUL's object or one of its ancestors.
static BT_CODEM __attribute__((noinline)) bool btReachHits(const DataWin* dw, const FlattenedCollisionEventList* ev,
                                                         int32_t soul) {
    for (uint32_t e = 0; ev->eventCount > e; e++) {
        uint32_t target = ev->events[e].targetObjectIndex;
        int32_t t = soul;
        for (int32_t d = 0; 0 <= t && (uint32_t) t < dw->objt.count && 32 > d; d++, t = dw->objt.objects[t].parentId)
            if ((uint32_t) t == target) return true;
    }
    return false;
}
static BT_CODEM __attribute__((noinline)) bool btMenuSoulReachable(Runner* runner, const Instance* soul) {
    int32_t* objs = runner->objectsWithAnyEventOfType != nullptr ? runner->objectsWithAnyEventOfType[EVENT_COLLISION] : nullptr;
    const FlattenedCollisionEventList* all = runner->flattenedCollisionEvents;
    DataWin* dw = runner->dataWin;
    if (objs == nullptr || all == nullptr) return false;
    int32_t me = soul->objectIndex;
    if (btReach.made != all || btReach.soul != me) {
        btReach.made = all, btReach.soul = me, btReach.n = 0;
        for (ptrdiff_t k = 0; arrlen(objs) > k; k++) {
            int32_t o = objs[k];
            if (o == me || !btReachHits(dw, &all[o], me)) continue;
            bool root = true; // no ancestor hits it (that one's list holds o's instances)
            for (int32_t a = dw->objt.objects[o].parentId, d = 0; root && 0 <= a && (uint32_t) a < dw->objt.count && 32 > d;
                 a = dw->objt.objects[a].parentId, d++)
                root = a == me || !btReachHits(dw, &all[a], me);
            if (!root) continue;
            if (BT_REACH_MAX == btReach.n) {
                btReach.n = BT_REACH_MAX + 1;
                break;
            }
            btReach.obj[btReach.n++] = (int16_t) o;
        }
    }
    bool every = btReach.n > BT_REACH_MAX;
    ptrdiff_t count = every ? arrlen(objs) : (ptrdiff_t) btReach.n;
    for (ptrdiff_t k = 0; count > k; k++) {
        int32_t o = every ? objs[k] : btReach.obj[k];
        if (every && (o == me || !btReachHits(dw, &all[o], me))) continue;
        Instance** list = runner->instancesByObject[o];
        for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
            const Instance* b = list[i];
            if (b->destroyed || !b->active) continue;
#if defined(CTRPORT_M0B)
            if (0 <= btSpareRow(runner, b->objectIndex)) continue; // a leftover whose hit the menu leaves out (above)
#endif
#if defined(CTRPORT_TOUCH_TEST)
            if (btReachLast != b->objectIndex + 1) logInfo(btReachLog, dw->objt.objects[b->objectIndex].name);
            btReachLast = b->objectIndex + 1;
#endif
            return true;
        }
    }
#if defined(CTRPORT_TOUCH_TEST)
    if (btReachLast != 0) logInfo(btReachLog, "none");
    btReachLast = 0;
#endif
    return false;
}
#else
static bool (*btMenuSoulReachTest)(const Instance* soul); // the host tests' answer (none: never reachable)
static bool btMenuSoulReachable(Runner* runner, const Instance* soul) {
    (void) runner;
    return btMenuSoulReachTest != nullptr && btMenuSoulReachTest(soul);
}
#endif

// A button switch's cancels (one from a list, two from ACT's choices) reach the buttons before a take sends Confirm.
// Keep the committed destination lit just as it was under the pen on every cascade frame, in the lists between too,
// even if two arrows separate it from the game's cursor (at the buttons) or its open button (in a list).
// The core's cascade owns the lifetime; no cursor store, key, or independent timer. A hittable native SOUL
// keeps its own cursor and art.
static inline uint32_t btSwitchLook(Runner* runner, const TouchMenu* m, int32_t k, int32_t chosen) {
    const TouchState* s = &bt.live->s;
    int32_t target = s->target;
    uint32_t valid = m->atButtons ? m->valid : m->buttonValid;
    if (s->mode != TOUCH_CASCADE || target < 0 || target > 3 || (valid >> target & 1u) == 0 ||
        (k != target && k != chosen))
        return 0u;
    Instance* soul = btFirst(runner, bt.names->obj[O_HEART]);
    if (soul != nullptr && btMenuSoulReachable(runner, soul)) return 0u;
    return k == target ? BT_LOOK_FRAME0 : BT_LOOK_FRAME0 | BT_LOOK_ORANGE;
}

static inline bool btOnCommand(const Instance* soul, const Instance* button) {
    return soul->x == button->x + 8.0f && soul->y == button->y + 14.0f;
}

static inline bool btMenuSoulHidden(Runner* runner, const Instance* soul, int32_t menu2, int32_t slot) {
    return (menu2 == 0 || (slot > 0 && btLook.shown != (menu2 | 1))) && !btMenuSoulReachable(runner, soul);
}

// For touchui's default-draw hook: hide the menu SOUL, draw a button's icon or empty socket, or keep the native draw.
// Reads only: objects other than the SOUL and the four buttons cost no menu read.
BT_CODEM uint32_t CtrBattletouch_menuLook(void) {
    Runner* runner = btLookOn();
    BtLive* L = bt.live;
    if (CtrBattletouch_menuHide == 0 || runner == nullptr || L == nullptr) return 0u;
    BtNames* names = bt.names;
    Instance* inst = runner->vmContext->currentInstance;
    int32_t o = O_HEART;
    while (inst != nullptr && o >= O_FIGHTBT && names->obj[o] != inst->objectIndex) o--;
    if (inst == nullptr || O_FIGHTBT > o) return 0u;
    Instance* bc = btFirst(runner, names->obj[O_BC]);
    TouchMenu m BT_MENU8;
    int32_t slot, menu2 = btLookMenu(runner, &m, &slot);
    if (0 > menu2 || bc->instanceId != btLook.controller) return 0u; // in the menu: bc is live
    if (o == O_HEART)
        return btMenuSoulHidden(runner, inst, menu2, slot) ? BT_LOOK_HIDE : 0u;
    // A button (FIGHT, ACT, ITEM, MERCY: the enum's order). The one the game shows chosen: the cursor's at the buttons,
    // the open one in a list.
    const TouchState* s = &L->s;
    int32_t k = o - O_FIGHTBT, chosen = menu2 == 0 ? m.cursor : m.openButton;
    // Sans (battle group 95, BJ_SANS below): a reachable SOUL belongs to the actual command cursor,
    // not to the pending pen highlight. Native command buttons put it at x+8,y+14 and draw frame 1 (the empty icon
    // slot). Keep that frame in Split, without moving the real SOUL or changing touch hit areas. Other fights keep
    // the touch icon.
    bool root = menu2 == 0 && k == chosen;
    bool firstList = menu2 >= 2 && menu2 <= 8 && (menu2 & 1) == 0; // Japanese ITEM's slot-0 rows too
    if ((root || firstList) && CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL &&
        RoomPlan_utstallGroup(runner) == 95) {
        Instance* soul = btFirst(runner, names->obj[O_HEART]);
        if (soul != nullptr && btOnCommand(soul, inst)) {
            if (root && btMenuSoulReachable(runner, soul)) return 0u;
            // Confirm changes the menu before native Step moves the SOUL to its list row. A touch switch can also
            // change the selection on that Step, so the old anchor may now have native frame 0.
            if (firstList && soul->visible && soul->spriteIndex >= 0 && soul->imageAlpha > 0.0f &&
                btFirst(runner, names->obj[o]) == inst && !btMenuSoulHidden(runner, soul, menu2, slot)) {
                bool occupied = true;
                for (int32_t b = O_FIGHTBT; b < O_HEART; b++) {
                    if (b == o) continue;
                    const Instance* other = btFirst(runner, names->obj[b]);
                    if (other != nullptr && btOnCommand(soul, other)) {
                        occupied = false;
                        break;
                    }
                }
                if (occupied) return BT_LOOK_FRAME1;
            }
        }
    }
    uint32_t switching = btSwitchLook(runner, &m, k, chosen);
    if (switching != 0u) return switching;
    if (L->menuLit != 0) // btMenuFix's, this frame (only with the pen down): the chosen one out, the lit one if any
        return k == chosen ? BT_LOOK_FRAME0 | BT_LOOK_ORANGE
               : k == s->item && memcmp(L->menuRect[0], L->menuRect[1], sizeof(L->menuRect[0])) != 0 ? BT_LOOK_FRAME0 : 0u;
    if (k != chosen) return 0u; // a list's open one too: its icon kept, not the empty slot
    // All orange (its cascade's frames in the list too), but not while the pen holds a button (its chosen yellow).
    return BT_LOOK_FRAME0 | (btLook.orange != 0 && !(s->pen && s->mode == TOUCH_PRESS) ? BT_LOOK_ORANGE : 0u);
}

// ITEM's edges, on the take of a stroke's pen-down (the claim: the core's press on nothing) or of its lift (the
// stroke held from the core to the end). Returns the Left or Right to merge, after the cursor's write.
static __attribute__((noipa, used, section(BT_FILL))) uint32_t btLookEdge(Runner* runner, BtLive* L, const TouchMenu* m, uint32_t ePrev) {
    BtLook* k = &btLook;
    const TouchPen* p = &L->pen;
    uint32_t side = k->edge;
    k->edge = 0;
    if (m->pageSlot == 0) return 0u; // btRead_menu's: English ITEM in the menu, one page or two
    if (side == 0) {
        // The claim: the pen-down's sample in a column (the core found nothing under it: no item, button or label).
        int32_t sx = p->x[0];
        side = BT_EDGE > sx ? 1u : sx >= 320 - BT_EDGE ? 2u : 0u;
        if (side == 0u) return 0u;
        L->s.mode = TOUCH_DEAD;
        k->edge = (uint8_t) side;
        k->edgeId = m->id;
        return 0u;
    }
    // The lift: the sample before the newest (a lift's newest can be a smear; the column is grown 4 px for the rest),
    // the same menu, no key of the player's held on the take before (one pressed on this one has reset the look).
    int32_t sx = p->x[p->n >= 2];
    if (!m->pageValid || m->id != k->edgeId || (ePrev & TOUCH_KEY_ABANDON) != 0
        || (side == 1u ? sx >= BT_EDGE + 4 : 320 - BT_EDGE - 4 > sx))
        return 0u;
    // That side's column of the cursor's row (as take2 writes: no sound), then the game's own Left or Right from it.
    // The values go through an empty asm, so the compiler makes no copy of btWrite for constants, and keep the ranges
    // take2's call gives (slot and value not negative), so btWrite's own code is unchanged.
    int32_t at = 3, col = (m->cursor & 2) | (side == 2u ? 1 : 0);
    bool sound = false;
    __asm__("" : "+r"(at), "+r"(col), "+r"(sound));
    if (0 > at || 0 > col) __builtin_unreachable();
    btWrite(runner, at, col, sound);
    return side == 1u ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT;
}

// take2's menu read (a tap at ITEM's edge must not use an item). English ITEM's item rectangles end
// TOUCH_GROW short of the bottom screen's outer BT_EDGE columns, as take2 maps the pen there (this frame's view, as
// btView reads it), so neither the core's hit nor its grown confirm edge reaches a strip: a pen-down there is on no
// item (btLookEdge claims it), and a lit item dragged into one is let go. The page label keeps its rectangle.
static __attribute__((noinline, noclone, section(BT_FILL))) void btReadT(Runner* runner, TouchMenu* m, int32_t* slot) {
    btRead_menu(runner, __builtin_assume_aligned(m, 8), slot);
    CtrBottomView v; bool CtrBattletouch_itemView(Runner* runner, CtrBottomView* out); // take2's view (twinone)
    bool shown = *slot == 3 && CtrBattletouch_itemView(runner, &v);
#ifdef CTRPORT_TOUCH_TEST
    if (*slot == 3 && !shown && BT_SCRIPTED_VIEW) shown = btTestView(runner, &v);
#endif
    if (!shown) return;
    // The room x of the last left-strip column, and of the first right-strip one (take2's mapping: x only).
    int32_t a = (int32_t) (v.roomX0 + ((float) BT_EDGE - 0.5f) * v.roomPerPx) + 1 + TOUCH_GROW;
    int32_t b = (int32_t) (v.roomX0 + ((float) (320 - BT_EDGE) + 0.5f) * v.roomPerPx) - TOUCH_GROW;
    for (int32_t k = 0; 4 > k; k++) {
        TouchRect* r = &m->item[k];
        if (a > r->x0) r->x0 = (int16_t) a;
        if (r->x1 > b) r->x1 = (int16_t) b;
    }
}

// The blue SOUL's jump, law v2: press and hold, not click and drag, and the stylus follows the buffer rules.
// The core holds Up while the pen is above the SOUL (law v1);
// here, after take2 and before the game's keys, that Up reaches the game only as one jump per stroke:
// - The stroke's chance is its first grounded frame as a blue SOUL: the pen-down frame if the SOUL stands on the
//   ground then, else the frame it lands (the buffer: a press in the air jumps on landing). Grounded is the game's
//   own test for a jump (obj_heart's Up event: jumpstage 1 and vspeed 0), read before its keys run. If the pen is
//   above the SOUL on that frame, Up goes through and the jump starts; if not, the chance is gone: a pen dragged above
//   later never jumps.
// - The jump holds Up while the pen stays above (the game cuts a jump when Up is let go). Once Up is let go or the SOUL
//   lands, the stroke is spent: no re-hold in the air, no second jump on landing.
// - A stroke that did not go down on a blue SOUL the core follows (red turned blue under the pen, the skip zone, a
//   menu) owns no jump.
// - The touchpad: its pen-down stands for the SOUL, so it is never above at first; with bluejump a pad stroke's
//   chance is its first grounded take too, and a jump after that needs the quick flick (bjFlick).
// Up the game sees from the stylus otherwise is taken back out of this frame's edges and out of take2's tPrev (as a
// let-go), so the merge stays consistent next frame. Gravity, the jump's height and the game's jump rules are the
// game's: the stylus only decides when Up is held, as the key twin's arrows would. A button's Up is never touched: the
// core gives the up/down axis to the buttons on every take one holds Up or Down (TouchState locked; btBlue gives it back
// once none does), so the stylus never holds Up under a button's, and its Up this frame is the stylus's alone. The
// let-go counts last frame's holders of either side (ePrev, tPrev): a button's Up let go on the pen-down frame was
// merged into the stylus's, so the game has seen it held.
#define BT_JUMP_CHANCE 1
#define BT_JUMP_UP 2
enum { BT_FALL_OFF, BT_FALL_WAIT, BT_FALL_HIGH, BT_FALL_LOW, BT_FALL_QUEUED, BT_FALL_LANDED };
enum { BT_FALL_DROP = 8, BT_FALL_RISE = 4 };
static bool btInTrackpad(void);

// BlueSoul6's fall gesture (in the air, the direct stylus only) and bluejump's flick (on the ground under the Trackpad):
// bjFlick, after btTurned.

static const char btJumpVar[] BT_ROM = "jumpstage";
#ifdef CTRPORT_TOUCH_TEST
static const char btBlueLog[] BT_ROM = "[touch] f=%lu blue jump=%d ground=%d up=%d vs=%d y=%d\n";
#endif
static void btBlue(BtLive* L, CtrInputEdges* e, uint32_t ePrev, uint32_t tPrev); // after btTurned's comment

// ===[ Turned gravity (law v3): the injector ]===
//
// Sans's turned gravity (obj_heart movement 11: gravity right, 12: up, 13: left; probe s95probe) moves the SOUL with
// the arrows turned: the jump key is the arrow against gravity (11 Left, 12 Down, 13 Right), the walk keys run along
// the wall, and the key toward gravity is never the stylus's. btRead_soul2 maps these movements to NONE, so the core
// follows them holding nothing. Law v3 is law v2 rotated: walk toward the pen (the follow law's band), one jump per
// stroke against gravity while the pen is beyond the 16 px line, and a turn of gravity spends the stroke's jump.
// Every take (btTakeM, after btBlue) btTurned works the law out and merges the stylus's arrows into the take's edges as
// Touch_merge would, with L->tPrev; a change to or from turned gravity spends L->jump. Its own state is btLook.spare,
// a byte nothing else owns. Test builds log each admitted take. Host tests only: BT_TURNED_INJECT 0 builds step 1's
// observer (shadow state only: the game's input as without btTurned), BT_TURNED_OFF leaves the call out (the A build).
#ifndef BT_TURNED_OFF
#define BT_TURNED 1
#endif
#ifndef BT_TURNED_INJECT
#define BT_TURNED_INJECT 1
#endif
// btLook.spare: bits 0-2 the movement at the last take (0 unknown or no heart, 1 movement 1, 2 movement 2, 3-5
// movements 11 to 13, 6 other); bits 3-4 the stroke's turned jump (0 none or spent, BT_JUMP_CHANCE, BT_JUMP_UP); bit 5
// admitted; bit 6 (BT_TV_LAST << 1) its law steered (live), bit 7 (<< 2) the take sampled (pen SOUL's). btLookReset: 0.
#define BT_TV_LAST 0x20u
typedef struct {
    uint32_t code, view, jump, c, s; // view: 0 none, 1 the bottom view, 2 the test view, 3 the pad's
    uint32_t held, pressed, released, tPrev, ePrev; // the take's edges and L's holds, after the merge (if any)
    int32_t i, x, y, cx, cy, js, step, d;
    float hs, vs;
    bool admitted, turn, live, ground, beyond, clear;
} BtTurnedSeen;
#if defined(CTRPORT_TOUCH_TEST) || defined(BT_TURNED_HOST)
#define BT_TURNED_SEEN 1 // each take's record: test builds' log line, the host test's copy
#ifdef BT_TURNED_HOST
static void btTurnedReport(const BtTurnedSeen* w); // the host test's record
#else
static const char btTurnedLog[] BT_ROM = "[touch] f=%lu turned mv=%lu adm=%d turn=%d live=%d view=%lu i=%d x=%d y=%d "
                                         "cx=%d cy=%d js=%d hs=%d vs=%d ground=%d beyond=%d c=%03lx s=%03lx jump=%lu "
                                         "clear=%d e=%03lx/%03lx/%03lx tprev=%03lx eprev=%03lx\n";
static BT_CODEM void btTurnedReport(const BtTurnedSeen* w) {
    logInfo(btTurnedLog, (unsigned long) bt.frame, (unsigned long) w->code, (int) w->admitted, (int) w->turn,
            (int) w->live, (unsigned long) w->view, (int) w->i, (int) w->x, (int) w->y, (int) w->cx, (int) w->cy,
            (int) w->js, (int) (w->hs * 100.0f), (int) (w->vs * 100.0f), (int) w->ground, (int) w->beyond,
            (unsigned long) w->c, (unsigned long) w->s, (unsigned long) w->jump, (int) w->clear, (unsigned long) w->held,
            (unsigned long) w->pressed, (unsigned long) w->released, (unsigned long) w->tPrev, (unsigned long) w->ePrev);
}
#endif
#endif
// btTakeM's call. The body is after btTakeM in the source; GCC emits it before btTakeM in the menu pair.
static void btTurned(BtLive* L, CtrInputEdges* e, uint32_t ePrev, uint32_t tPrev);
static uint32_t btDrTurnedView(Runner* runner, CtrBottomView* out);

// The slot's CtrInput_take wrap (Battletouch_take): btTake (take2, the text taps), then the blue SOUL's jump
// (btBlue), then the look's state from this take, then an edge's key, merged as btTake merges a tap.
CtrInputEdges Battletouch_take0(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                CtrInputStats* stats);
static CtrInputEdges btDrTake(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                              CtrInputStats* stats);
static BT_CODEM CtrInputEdges btTakeM(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled,
                                      bool suppressHeld, CtrInputStats* stats) {
    BtLive* L = bt.live;
    uint32_t ePrev = 0u, tPrev = 0u, mode0 = TOUCH_IDLE; // the keys (buttons', stylus's) and the stroke, as the last
                                                         // take left them
    bool pen0 = false, live0 = false;
    if (L != nullptr) {
        ePrev = L->ePrev, tPrev = L->tPrev, mode0 = L->s.mode, pen0 = L->s.pen;
        live0 = pen0 && L->s.ctx == TOUCH_CTX_MENU
                && (mode0 == TOUCH_PRESS || mode0 == TOUCH_BUTTON || mode0 == TOUCH_PAGE);
    }
    CtrInputEdges e = btDrTake(map, held, down, enabled, suppressHeld, stats);
    uint32_t raw = btRawPressed; // this take's: btTake's take2 calls btRawTake first, every take
    L = bt.live;
    Runner* runner = btLookOn();
    BtLook* k = &btLook;
    if (L != nullptr) btBlue(L, &e, ePrev, tPrev);
    if (L == nullptr || runner == nullptr) {
        btLookReset();
        return e;
    }
#ifdef BT_TURNED
    btTurned(L, &e, ePrev, tPrev);
#endif
    TouchState* s = &L->s;
    bool hide = CtrBattletouch_menuHide != 0;
    bool admitted = !live0 && s->pen && s->ctx == TOUCH_CTX_MENU
                    && (s->mode == TOUCH_PRESS || s->mode == TOUCH_BUTTON || s->mode == TOUCH_PAGE);
    // The player's presses this take: the buttons' pressed keys before the stylus's merge, the ones the game gets (a
    // key pressed and let go since the last take counts). Options, playback and release-to-arm take
    // none; HOME, sleep and the lid give none (CtrInput_take samples no key while suspended, and its wake clears the
    // edges and ignores keys held through it).
    uint32_t phys = raw;
#ifdef CTRPORT_TOUCH_TEST
    phys |= L->ePrev & ~ePrev; // test builds' scripted keys, merged after btRawTake: their newly held ones
#endif
    phys = enabled && !suppressHeld ? phys & BT_LOOK_KEYS : 0u;
    uint32_t pulse = 0u;
    // The edge's stroke lets go when the core resets it (an input cut, HOME, sleep, another room or battle:
    // Touch_reset's context 0). One the core picks up in another menu (btMenuFix's press) has another id at its lift.
    // And when take2 didn't reach the menus this take (no bottom view: btTake counted the take, btMenuFix
    // didn't run): no input from a menu the player can't see. For the rest of the stroke: the core's let-go stroke
    // stays let go in the same menu when the view comes back before the lift, and nothing claims it again.
    if (s->ctx != TOUCH_CTX_MENU || L->fixAt + 1u != L->takes) k->edge = 0;
    if (hide || admitted || k->edge != 0) {
        TouchMenu m BT_MENU8;
        int32_t slot, menu2 = btLookMenu(runner, &m, &slot);
        uint32_t id = L->extScope.controller; // take2's, this take
        if (hide && (id != k->controller || runner->dataWin != k->data)) {
            btLookReset(); // another battle, none, or another data file
            hide = false;
        }
        bool was = hide; // the look before this take's touch (unit M: a one-page column's stroke leaves it)
        if (admitted && phys == 0u) {
            hide = true;
            k->controller = id;
            k->data = runner->dataWin;
        }
        if (phys != 0u && menu2 >= 0) {
            // The player's key in the menu: the stock heart, at once (and no edge).
            btLookReset();
            hide = false;
        } else {
            if ((admitted && !pen0 && s->mode == TOUCH_PRESS && s->item < 0) || (k->edge != 0 && !s->pen))
                pulse = btLookEdge(runner, L, &m, ePrev);
            if (k->edge != 0 && !m.pageValid) hide = was; // claimed, and its lift does nothing: no touch of the menu
            if (hide) {
                // A list's reveal: the pen lights one of its options. Another menu ends it.
                if (s->mode == TOUCH_PRESS && s->lit && s->item >= 0 && slot > 0)
                    k->shown = (uint8_t) (menu2 | 1);
                else if ((menu2 | 1) != k->shown)
                    k->shown = 0;
                // All orange: the release on the open button (the cascade back, no target). Ended by the stylus's
                // confirm, or the buttons gone.
                if (s->mode == TOUCH_CASCADE && mode0 == TOUCH_BUTTON && 0 > s->target)
                    k->orange = 1;
                else if ((L->tPrev & TOUCH_KEY_Z) != 0 || (s->mode != TOUCH_CASCADE && menu2 != 0))
                    k->orange = 0;
            }
        }
    }
    CtrBattletouch_menuHide = (uint8_t) hide;
    // The edge's key: the stylus's, as btTake's tap (pressed this take, released the next through take2's tPrev). The
    // buttons hold no arrow (the lift's rule), so it is pressed and nothing of theirs is released under it.
    e.held |= pulse;
    e.pressed |= pulse;
    L->tPrev |= pulse;
#ifdef CTRPORT_TOUCH_TEST
    if (pulse != 0u || admitted || phys != 0u)
        logInfo(btLookLog, (unsigned long) bt.frame, (int) hide, (int) k->orange, (int) k->shown, (int) k->edge,
                (unsigned long) pulse);
#endif
    return e;
}
__asm__(".global Battletouch_take\n.set Battletouch_take, btTakeM\n");

// ===[ The tap switch, and the story screens' taps ]===
//
// A stylus tap from one page's submenu to another button flickered: the box showed the main menu's "*" alone
// (the cascade's rest step, the flavor writer restarted), then over the new list, and the buttons'
// colours changed between (19 switches on Azahar).
// - No rest before the button: the cascade's last cancel reaches the buttons, and its rest take (the core's
//   `rest` branch, nothing sent) is where the button's Confirm now goes, as the core would send it on the take after:
//   the released button written as the cursor (silent, as take2's writes), Z merged as btTake merges a tap (pressed
//   this take, let go the next through tPrev), and the cascade over. As the fastest keys (X, then Right+Z on the next
//   frame): the tap takes as many frames as the keys. A cancel after a cancel keeps its rest (a
//   key press needs a release between). Not with a key of the player's held on this take or the last (the core's own
//   next take decides then), nor unless the menu is at the buttons with the target choosable.
// - The bottom held: the frames a tap switch is under way (the cascade, then the take its Z goes to the game,
//   or a button tapped at the buttons) show a mix of two pages, as the PC's keys do (the "*" over the new list, an
//   enemy's name over an action). Keys stay as the PC is; on a tap the bottom screen keeps its last picture
//   until the new page's first (CtrRenderer_tapHold: this frame's end only), which appears on the frame it would.
//   A target only: a re-tap of the open button goes back to the buttons, whose typing the keys show too (no hold).
//   Bounded by the core: a cascade sends at most four cancels and ends on one that changes nothing.
// - menu_tap_hold: the optional full cascade hold remains as before. At default 0,
//   the auxiliary Bottom holds only the target-confirm Draw, which has transient flavour ink over the new list.
//   Cancel frames remain live: btSwitchLook preserves the destination highlight without changing the cursor.
//   The main game display, every key the game gets, and the Top screen are unchanged.
// - The story screens, whose text a tap also has to move on: rooms that look like a battle but
//   have no battle controller and no dialoguer, so neither the battle's taps nor touchui's reach them. New Home's
//   story encounters (room_storybattle: obj_storybattle_gen's balloon writers), the first Flowey (room_floweybattle:
//   obj_floweybattle1) and Flowey's regret (room_flowey_regret: obj_endflowey_regret). Their text is OBJ_WRITER's,
//   which reads Z alone (Z at a typed page: the next, or the end); X is read only by the room's own skip
//   (scr_textskip: New Home's when the ini's Tale is set, or in its Flowey part; the first Flowey's), which writes the
//   string position only. So a pen-down is one press, as the battle's speech tap, and only
//   where a writer takes it: Z while a live writer (OBJ_WRITER or a child) waits for it (halt 1: the
//   next page; 2 and 4: the end; obj_base_writer's Other_10), else X and Z while the first types (halt 0, its page not
//   all shown: btTyping's test); nothing with no writer, with one in any other state, or while a choice is up (a
//   writer at halt 5, an obj_choicer) or an obj_anybt is alive. The game decides, so the tap skips where
//   the keys skip. Not with the player's confirm or cancel held (any key, btStoryKey), nor on a sample
//   take2 did not give the battle's core:
//   an input cut (Options, HOME, sleep) or the extension's claim (ctr_touch_ext.h) lets the pen go there and never
//   reaches take2's `L->scope = scope`, which this take's marker reads. The two-button choices themselves are owned
//   by btchoice; only the native waits between Flowey's MERCY choices use this story path.
// - The setting Off: take2 returns before the core, so nothing the core left armed holds the bottom.
// The take wrap (__wrap_CtrInput_take) branches here; btTakeM (Battletouch_take) keeps its code. The tap switch's
// code and constants are an AAC input (.aacout.text/.rodata.btswitch, aacout.cmake), with
// ctr_renderer.c's hold and ctr_gpu_queue.c's setter: release Old's late text keeps its floor. The story screens'
// code and constants (a tenant before the reclaim block never grows) are their own input,
// .aacout.text.btstory, appended after the block: btswitch keeps its bytes (btTapTake unchanged), and the wrap's
// alias goes to btTapTakeU, which wraps btTapTake.
#if defined(ENABLE_WAD16) // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#define BT_CODES __attribute__((noinline, noipa, used, section(".aacout.text.btswitch")))
#define BT_ROS __attribute__((section(".aacout.rodata.btswitch")))
#else
#define BT_CODES __attribute__((noinline, noipa, used))
#define BT_ROS
#endif
// The story screens' code (BT_CODEU) and constants (BT_TEXTRO) are one text-only input, .aacout.text.btstory: dev
// links two readonly inputs in late text, so a non-empty rodata input after them would sit at another address
// in dev than in release (check_devonly_aac). The name's tail ends GCC's own flags in an ARM
// assembler comment (@), so the constants share the code's "ax" section.
#if defined(ENABLE_WAD16) // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __arm__
#define BT_CODEU __attribute__((noinline, noipa, used, section(".aacout.text.btstory")))
#define BT_TEXTRO __attribute__((section(".aacout.text.btstory,\"ax\",%progbits @")))
#else
#define BT_CODEU __attribute__((noinline, noipa, used))
#define BT_TEXTRO // host tests: plain .rodata
#endif
#else
#define BT_CODEU __attribute__((noinline, noipa, used))
#define BT_TEXTRO
#endif
static const char btStoryRooms[] BT_TEXTRO = "room_storybattle\0room_floweybattle\0room_flowey_regret\0";
static const char btStoryNot[] BT_TEXTRO = "obj_anybt\0obj_choicer\0"; // any one alive: no story tap
static const char btEndChoiceRoom[] BT_TEXTRO = "room_flowey_endchoice";
static const char btEndChoiceActor[] BT_TEXTRO = "obj_flowey_wilt";
static const char btEndChoiceCon[] BT_TEXTRO = "con";
static const char btEndChoiceWriting[] BT_TEXTRO = "writing";
enum { BT_STORY_NONE, BT_STORY_NORMAL, BT_STORY_END_CHOICE };
#ifdef CTRPORT_TOUCH_TEST
static const char btSkipLog[] BT_ROS = "[touch] f=%lu norest write=%d\n";
static const char btStoryLog[] BT_TEXTRO = "[touch] f=%lu story key=%lu\n";
#endif
static bool btTapHoldOn(void); static uint32_t btTapHoldShown(Runner* runner, bool confirm, bool hold); // tapc1, below
static void btTapTargetPrepare(Runner* runner, uint32_t page);
CtrInputEdges Battletouch_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                               CtrInputStats* stats);
static BT_CODEU int32_t btStoryKind(Runner* runner) {
    const Room* room = runner->currentRoom;
    if (bt.names == nullptr || !bt.names->named || room == nullptr || room->name == nullptr) return BT_STORY_NONE;
    if (btFirst(runner, bt.names->obj[O_BC]) != nullptr) return BT_STORY_NONE;
    if (strcmp(room->name, btEndChoiceRoom) == 0) return BT_STORY_END_CHOICE;
    for (const char* n = btStoryRooms; *n != '\0'; n += strlen(n) + 1) {
        if (strcmp(room->name, n) == 0) return BT_STORY_NORMAL;
    }
    return BT_STORY_NONE;
}

// MERCY destroys both buttons and the fake heart. Flowey creates the writer without saving its ID, and only the
// earlier replies use writing=1; the last reply instead waits for the writer to die at con 16. The later narrator
// and FIGHT have their own automatic exits, with no native key wait or typing skip.
static BT_CODEU bool btEndChoiceTalk(Runner* runner) {
    int32_t obj = shget(runner->assetsByName, (char*) btEndChoiceActor);
    Instance* flowey = obj >= 0 ? btFirst(runner, obj) : nullptr;
    if (flowey == nullptr) return false;
    VMContext* ctx = runner->vmContext;
    ptrdiff_t at = shgeti(ctx->varNameMap, (char*) btEndChoiceCon);
    if (at < 0) return false;
    int32_t con = btInt(btSlot4(&flowey->selfVars, ctx->varNameMap[at].value), -1, false);
    if (con == 16) return true;
    if (con < 1 || con > 12) return false;
    at = shgeti(ctx->varNameMap, (char*) btEndChoiceWriting);
    return at >= 0 && btInt(btSlot4(&flowey->selfVars, ctx->varNameMap[at].value), 0, false) == 1;
}

// Resolve the key on the admitted pen-down only; nothing is queued into the next page or back into the choice.
// physical: last take's held keys and this take's presses, less a completed A/Enter, which the
// game's held-key control_update never sees; one still held the caller refuses.
static BT_CODEU uint32_t btStoryKey(Runner* runner, uint32_t physical) {
    int32_t kind = btStoryKind(runner);
    if (kind == BT_STORY_NONE || runner->instancesByObject == nullptr) return 0u;
    bool endChoice = kind == BT_STORY_END_CHOICE;
    if (endChoice && ((physical & TOUCH_KEY_ABANDON) != 0 || runner->pendingRoom != -1 || runner->shouldExit ||
                      !btEndChoiceTalk(runner))) return 0u;
    const DataWin* dw = runner->dataWin;
    for (const char* n = btStoryNot; *n != '\0'; n += strlen(n) + 1) {
        for (uint32_t i = 0; dw->objt.count > i; i++) {
            if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, n) == 0) {
                if (btFirst(runner, (int32_t) i) != nullptr) return 0u;
                break;
            }
        }
    }
    int32_t writer = bt.names->obj[O_WRITER];
    Instance** list = runner->instancesByObject[writer];
    bool wait = false, seen = false;
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        if (list[i]->destroyed || !list[i]->active) continue;
        int32_t halt = btInt(btSlot4(&list[i]->selfVars, bt.names->id[S_HALT]), -1, false);
        if (halt == 5) return 0u; // a choice
        if (!endChoice) {
            wait = wait || halt == 1 || halt == 2 || halt == 4;
        } else if (halt != 3) { // retirement isn't a live page
            // Z is shared by the native writers. Decline an ambiguous target or another writer that takes Z.
            if (list[i]->objectIndex == writer) {
                if (seen) return 0u;
                seen = true;
                wait = halt == 1 || halt == 2;
            } else if (halt == 1 || halt == 2 || halt == 4) return 0u;
        }
    }
    if (endChoice) return wait ? TOUCH_KEY_Z : 0u;
    return wait ? TOUCH_KEY_Z : btTyping(runner) ? (TOUCH_KEY_X | TOUCH_KEY_Z) : 0u;
}
static uint32_t btStoryKeyOm(Runner* runner, uint32_t physical); // Omega (the file's end): btStoryKey's wrap
static BT_CODES CtrInputEdges btTapTake(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled,
                                        bool suppressHeld, CtrInputStats* stats) {
    BtLive* L = bt.live;
    bool rest0 = L != nullptr && L->s.mode == TOUCH_CASCADE && L->s.rest;
    uint32_t ePrev = L != nullptr ? L->ePrev : 0u;
    uint32_t rowId = L != nullptr && L->s.pen && L->s.ctx == TOUCH_CTX_MENU && L->s.mode == TOUCH_PRESS ? L->s.id : 0;
    CtrInputEdges e = Battletouch_take(map, held, down, enabled, suppressHeld, stats);
    L = bt.live;
    Runner* runner = bt.runner;
    if (L == nullptr || runner == nullptr) return e;
    TouchState* s = &L->s;
    bool hold = s->mode == TOUCH_CASCADE && s->target >= 0;
    bool confirm = false;
    bool go = hold && rest0 && !s->rest && ((L->ePrev | ePrev) & TOUCH_KEY_ABANDON) == 0;
    if (go || (L->tPrev & TOUCH_KEY_Z) != 0) {
        TouchMenu m;
        int32_t slot;
        btRead_menu(runner, &m, &slot);
        bool buttons = m.ctx == TOUCH_CTX_MENU && m.atButtons;
        if (go && buttons && (m.valid >> s->target & 1u) != 0) {
            if (slot >= 0) btWrite(runner, slot, s->target, false);
            e.held |= TOUCH_KEY_Z;
            e.pressed |= TOUCH_KEY_Z;
            e.released &= ~TOUCH_KEY_Z;
            L->tPrev |= TOUCH_KEY_Z;
            s->mode = s->pen ? TOUCH_DEAD : TOUCH_IDLE;
#ifdef CTRPORT_TOUCH_TEST
            logInfo(btSkipLog, (unsigned long) bt.frame, (int) s->target);
#endif
        }
        // The stylus's Z to the game at the buttons: only the actual pressed edge holds the confirmation picture
        // by default. The full-hold setting keeps its original, broader condition.
        if (buttons && (L->tPrev & TOUCH_KEY_Z) != 0) {
            hold = true;
            confirm = (e.pressed & TOUCH_KEY_Z) != 0;
        }
    }
    CtrRenderer_tapHold(runner->renderer, btTapHoldShown(runner, confirm, hold));
    // The core's row lift, not a pen location or a generic Z: the same press ended, and the stylus's Z
    // survived the merge as a fresh edge with no competing player key. The game's resulting page is checked after Step.
    uint32_t page = rowId & 0xffu;
    if ((page == 2 || page == 4) && s->id == rowId && s->mode == TOUCH_IDLE && !s->pen &&
        (e.pressed & L->tPrev & TOUCH_KEY_Z) != 0 && ((btRawPressed | L->ePrev | ePrev) & BT_LOOK_KEYS) == 0)
        btTapTargetPrepare(runner, page);
    return e;
}
// The full take (the wrap's alias, below): btTapTake (the core's take, then the tap switch's hold) inside the story
// screens' admission marker, then the setting Off's release of the hold and the story screens' pen-down key. Where a
// key can come (no battle controller) the tap switch neither reads nor writes the stylus's Z, so merging it after
// btTapTake is what merging it before was; with the setting Off the core does not step, so btTapTake's hold is
// released here before the frame's end, as before.
static BT_CODEU CtrInputEdges btTapTakeU(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled,
                                         bool suppressHeld, CtrInputStats* stats) {
    BtLive* L = bt.live;
    uint32_t ePrev = L != nullptr ? L->ePrev : 0u, tPrev = L != nullptr ? L->tPrev : 0u; // last take's, as btTake's
    // A pen-down can come this take: the core idle with the pen up, and nothing that cuts the take (take2's `cut`).
    uint32_t apt0 = L != nullptr ? __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) : 0u;
    bool idle = L != nullptr && !L->s.pen && L->s.mode == TOUCH_IDLE && (enabled || BT_SCRIPTED) && !suppressHeld
                && apt0 == L->aptSeen && !__atomic_load_n(&L->away, __ATOMIC_ACQUIRE);
    // The admission marker (BT51-2): take2 sets L->scope only on a sample it gives the core (neither cut nor claimed),
    // and reads it only with the pen down or a press under way, which idle rules out until that set. Put back if unset.
    BtScope scope0 = {0};
    if (idle) {
        scope0 = L->scope;
        L->scope.runner = nullptr;
    }
    CtrInputEdges e = btTapTake(map, held, down, enabled, suppressHeld, stats);
    bool admitted = false;
    if (idle) {
        admitted = L->scope.runner != nullptr;
        if (!admitted) L->scope = scope0;
    }
    L = bt.live;
    Runner* runner = bt.runner;
    if (L == nullptr || runner == nullptr) return e;
    if (btMode() == 0) {
        CtrRenderer_tapHold(runner->renderer, BT_TAP_SHOW); // BT51-L1
        return e;
    }
    TouchState* s = &L->s;
    uint32_t key = 0u;
    if (admitted && s->pen && L->aptSeen == apt0 && !__atomic_load_n(&L->away, __ATOMIC_ACQUIRE)
        && (L->ePrev & BT_ZONE_KEYS) == 0) // held arrows don't stop a speech tap (btTap)
        key = btStoryKeyOm(runner, ePrev | (btRawPressed & ~(TOUCH_KEY_Z | TOUCH_KEY_ENTER)));
    if (key != 0u) {
        // The story screens' pen-down: one press, merged as btTake merges a tap.
        uint32_t z = L->tPrev & TOUCH_KEY_Z & ~key;
        e.held = (e.held & ~z) | key;
        e.pressed = (e.pressed & ~(z | key)) | (key & ~ePrev);
        e.released = (e.released & ~key) | (z & (ePrev | tPrev));
        L->tPrev = (L->tPrev & ~z) | key;
#ifdef CTRPORT_TOUCH_TEST
        logInfo(btStoryLog, (unsigned long) bt.frame, (unsigned long) key);
#endif
    }
    return e;
}
__asm__(".global Battletouch_tapTake\n.set Battletouch_tapTake, btTapTakeU\n.global Battletouch_tapTakeT\n.set Battletouch_tapTakeT, btTapTakeU\n"); // twinone: the twin's menus are take2's (the end)

// After take2 and btBlue, past btTakeM's guard (the runner, the names bound to this data file, the setting on, a
// BtLive). ePrev and tPrev: btTakeM's, the buttons' and the stylus's holds as the last take left them.

// ===[ bluejump: the blue SOUL jumps on a quick flick of the Trackpad ]===
// Without this, a stylus that barely moves upwards triggers a new jump on the ground in the blue soul mode, which is
// too easy to do by accident. The flick rule keeps the sensitivity low enough to minimize such accidental
// jumps. On the ground under the Trackpad (Split and Original alike: both are a pad stroke, btInTrackpad; every
// gravity: btTurned's rotated law), the stylus jumps only on a quick flick against gravity: the pen's sample is at least
// D bottom-panel px past the lowest of its samples in the last W vblanks (bjFlick; the window opens where the stroke went
// down on the ground or the SOUL landed). The window is time, not takes: the same stroke at the same speed gives the
// same answer at 2 or 3 vblanks a take. The sample waits by greenswipe's lift rule (ctr_touch_green.h's
// TouchGreen_waits, one rule for both): a sample more than 8 px from the one before waits a take unless that one
// already rose 3 px against gravity (blue's arrow; green's is its sector), and a lift before that take drops it
// (bjSettle). A waiting sample is judged in its own window and jumps a take later once the pen confirms it, so the
// wait costs latency, never the answer; a flick under way counts on its last sample before a lift, whatever its size,
// and a still pen's jump as it lifts, or a spike while steering across, never does. A slow drift never jumps, however
// far, so the ghost may sit above the SOUL while the SOUL follows it sideways.
// The other rules:
// - the line's chance (the pen beyond its 16 room px line) counts on a stroke's first grounded take only: the landing of
//   a stroke put down in the air (the held key's buffer), or the pen-down (where the Trackpad's target is the SOUL, so
//   never beyond). If a pad stroke kept it while grounded, a slow drift past the line would jump.
// - the in-air re-buffer (BT_FALL_DROP toward gravity, then BT_FALL_RISE back: a jump on landing) is the direct stylus's
//   only. Under the Trackpad a swipe up is the jump and there is no buffer rule: with that rule, the
//   one-take landing jump was a tiny hop that ordinary steering wobble set off (13% of the airborne
//   stretches in 129 steering strokes), so there a stylus jump is a flick; the buttons keep the game's own buffer;
// - a flick made in the fall jumps on landing (a swipe up a little before the blue SOUL hits the ground still
//   registers as a jump): under the Trackpad the window also runs while the SOUL falls (the
//   game's jumpstage 2, not rising; a rise closes it, so nothing of an upward flight or the ground before it counts),
//   and a flick there is kept (bj.early) for the first grounded take at most BJ_EARLY game steps later (the runner's
//   frameCount: a held presentation repeat is no step), once. A flick ending on the landing take counts as on the
//   ground. Nothing reaches the game before the ground. It is spent by the landing (jump or not), BJ_EARLY steps, the
//   pen coming back TOUCH_GREEN_STILL px toward gravity from its top, a button's arrow, a new pen-down, an invalid take
//   (a slam's jumpstage 0, the axis a button's), another SOUL, gravity or confusion, and the end of the defence
//   (mnfight, an input cut: Options, HOME, a room or battle change; bjEarly). The pen lifted after the flick keeps it
//   (the gesture, not the lift's noise: a waiting sample a lift drops was never a flick), and the jump then is the one
//   a ground flick and the same lift make (one take of the key; Sans's BJ_SANS_HOLD);
// - slamghost's landing: btSlamRide leaves a held stroke LANDED at the last flight sample, and the window
//   opens there, so a flick on the landing take jumps and a still pen never does;
// - the jump then holds while the pen stays beyond the line, and gravity, height and the cut are the game's.
// Three presets (bjTunes); every build but the fight gallery's has P2. The gallery (CTRPORT_GREENSWIPE_TEST, never a
// release) gets greenswipe's switch shape, CtrBluejump_cycle and CtrBluejump_label, for its one L+R and panel to step
// both. The lesson observes input independently of jump delivery.
// btBlue, btTurned and the flick are .text_bluejump, their state
// .bss_bluejump (92 B on Old: the window's samples, Sans's hold, the flick kept from the fall, the ride), and
// the file's statics are called by their assembler names (no new call-graph edges), with the bodies' text as it was.
#ifdef __3DS__
#define BJ_MCODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_bluejump")))
#define BJ_MRO __attribute__((section(".rodata_bluejump")))
#define BJ_BSS __attribute__((section(".bss_bluejump,\"aw\",%nobits @")))
#else
#define BJ_MCODE __attribute__((noinline, noipa, used))
#define BJ_MRO
#define BJ_BSS
#endif
enum { BJ_FALL_FLICK = BT_FALL_LANDED + 1 }; // on the ground under the Trackpad: the flick's window is open
enum { BJ_RING = 8, BJ_W_MAX = 7, BJ_SANS = 95 }; // samples kept (W vblanks back at one a take); Sans's group
#include "ctr_touch_green.h" // TouchGreen_waits (bjSettle)
typedef struct {
    uint8_t d, w; // a flick: the pen D px past the lowest of its samples in the last W vblanks (W at most BJ_W_MAX)
    uint8_t k;    // the sideways weight in halves: r past that low, s across from it, jump at r >= D (1 + k/2 (s/r)^2)
} BjTune;
_Static_assert(BJ_W_MAX < BJ_RING, "W vblanks back at one vblank a take fit the ring");
// P1 light, P2 medium (release), P3 firm, each within 6 vblanks: three game frames at 30 fps, the window the 129-stroke
// count was made with. The rule before it (8 px past the stroke's low since landing, at any speed) would have jumped in
// 24% of 129 logged steering strokes (red SOUL drags, every one a deliberate move); straight 16 px
// (P2's first D) in 8%. A drift of 30 px over a second (1 px a frame) jumps in none. The direction (more
// sensitive straight up, less up and to the side): D is the straight rise, 2 px under the first tunes, and k = 1
// (half the squared slope): P2 jumps at 14 px straight, 15.3 at the most sideways logged jump (s/r 0.44), 21 at
// 45 degrees. On the logged strokes: 8 of the 129 steering strokes jump (10 at straight 16), and all 26 flick
// jumps with recorded samples still jump, the two up and to the side (s/r 0.39, 0.44) included.
static const BjTune bjTunes[3] BJ_MRO = {{10, 6, 1}, {14, 6, 1}, {18, 6, 1}};
// Sans (one sweep over a run of short bones must jump each). From the game: his shortest
// floor bone is 20 room px (the bone script's height in his body's attacks: 20, and choose(20, 30, 40, 60)), 10 Bottom px
// at the Trackpad's 2 room px a px, so the jump starts at half of it, 5 px (S2; S1 4, S3 6). The window keeps the
// drift bound above, 1 px a frame never jumps: 8 vblanks (4 px of drift < 5; S1's 6, 3 px < 4). It runs through the
// air (bjFlick's through), so the baseline of a jump in one sweep is the pen's lowest sample of the last W vblanks,
// landing or not. A flick in his fight holds Up for BJ_SANS_HOLD takes after the jump's: obj_heart's own jump table
// (vspeed -6, +0.2 a frame while <= -4) rises 22 px in 4 frames held, 23 with the cut's coast, so a flick clears the
// 20 px bone; the pen beyond its line holds Up longer, higher, as before. No direction weight (k 0): the sweep goes
// across by design, and no Sans strokes were logged to tune one on.
static const BjTune bjSansTunes[3] BJ_MRO = {{4, 6, 0}, {5, 8, 0}, {6, 8, 0}};
enum { BJ_SANS_HOLD = 3 };
#if defined(CTRPORT_M0B)
static bool btOwedDeferring, btOwedKick;
#define BJ_SPEND() do { if (!btOwedDeferring) bj.hold--; } while (0)
#define BJ_KICK() (btOwedKick = true)
#else
#define BJ_SPEND() do { bj.hold--; } while (0)
#define BJ_KICK() ((void) 0)
#endif
#if defined(CTRPORT_GREENSWIPE_TEST) || defined(BT_TURNED_HOST)
#define BJ_SWITCH 1 // the presets switch: the fight gallery (never release) and the host test
#endif
static struct {
    int16_t at[BJ_RING]; // the window's samples, [head] the newest
    int16_t ax[BJ_RING]; // each sample's place across gravity (the direction weight's s)
    uint8_t age[BJ_RING]; // each sample's age in vblanks (at most 255)
    uint8_t head, n;     // n: samples since the window opened (at most BJ_RING)
    uint16_t vblank;     // the vblank count at the last take with a stroke (bjFlick's call)
    int16_t pend;        // the newest sample waited a take and rose this far in its window then (0: none or short)
    int16_t pendSide;    // and moved this far across from that window's low sample
    uint8_t hold;        // Sans: the takes a flick's jump still holds Up whatever the line (BJ_SANS_HOLD)
    uint8_t early;       // a flick made in the fall, kept for the ground: the SOUL's movement then (0: none)
    int16_t earlyTop;    // the pen's furthest sample against gravity since (bjFlick's measure)
    uint32_t earlyAt;    // the game step it was made at (the runner's frameCount)
    uint32_t earlyId;    // the SOUL's instance then
    int16_t plat;        // obj_boneplat's object index in platFor (-1: none), bjRide
    const void* platFor; // the data it was found in
    float rideX, rideY;  // the stroke's forced moves so far (platform carry, slam ride): Original's ghost leaves them out
    float preX, preY;    // the SOUL's place after the last Step, before its Draw (CtrBluejump_afterStep), for bjRide
    uint32_t preId;      // its instance; preOn 0: none recorded (no platform up)
    uint8_t preOn;
#ifdef BJ_SWITCH
    uint8_t preset;      // the preset's index minus one, mod 3 (zero: P2)
#endif
} bj BJ_BSS;
#ifdef BJ_SWITCH
#define BJ_PRESET ((bj.preset + 1u) % 3u)
static const char bjLabels[3][18] BJ_MRO = {"blue P1 10/6 S4/6", "blue P2 14/6 S5/8", "blue P3 18/6 S6/8"};
#else
#define BJ_PRESET 1u
#endif
#if defined(CTRPORT_PEN_LOG) && defined(__3DS__)
#ifdef BJ_SWITCH
static const char bjPresetLog[] BJ_MRO = "[bluejump] f=%lu preset %s\n";
#endif
static const char bjJumpLog[] BJ_MRO = "[bluejump] f=%lu jump: rise %d px, P%u (%u px within %u vblanks)%s\n";
static const char bjQueued[] BJ_MRO = " (queued in the air)";
static const char bjMadeEarly[] BJ_MRO = " (flicked in the fall)";
static const char bjNone[] BJ_MRO = "";
#endif

#ifdef __3DS__
Instance* bjFirst(Runner* runner, int32_t obj) __asm__("btDrFirst");
int32_t bjSelf(Instance* inst, int32_t k, int32_t fallback) __asm__("btDrSelf");
int32_t bjInt(const RValue* v, int32_t fallback, int32_t twice) __asm__("btInt");
RValue* bjSlot4(IntRValueHashMap* map, int32_t key) __asm__("btSlot4");
int32_t bjSixteenths(const RValue* v) __asm__("btSixteenths");
int32_t bjMode(void) __asm__("btMode");
bool bjInTrackpad(void) __asm__("btInTrackpad");
uint32_t bjTurnedView(Runner* runner, CtrBottomView* out) __asm__("btDrTurnedView");
uint32_t bjVblanks(int id) __asm__("C3D_FrameCounter"); // the game screen's vblanks (the pacer's wrap)
extern BtLook bjLook __asm__("btLook");
extern const char bjJumpVar[] __asm__("btJumpVar");
#define btFirst bjFirst
#define btSelf bjSelf
#define btInt bjInt
#define btSlot4 bjSlot4
#define btSixteenths bjSixteenths
#define btMode bjMode
#define btInTrackpad bjInTrackpad
#define btDrTurnedView bjTurnedView
#define btLook bjLook
#define btJumpVar bjJumpVar
#else
uint32_t bjVblanks(int id); // the host test's clock
#endif
int32_t RoomPlan_utstallGroup(Runner* runner);

#ifdef BJ_SWITCH
// The gallery's switch (beside CtrGreenswipe_cycle): the next preset, logged.
void CtrBluejump_cycle(uint32_t frame);
BJ_MCODE void CtrBluejump_cycle(uint32_t frame) {
    bj.preset = (uint8_t) ((bj.preset + 1u) % 3u);
#if defined(CTRPORT_PEN_LOG) && defined(__3DS__)
    logInfo(bjPresetLog, (unsigned long) frame, bjLabels[BJ_PRESET]);
#else
    (void) frame;
#endif
}
// The panel's line: the preset in use.
const char* CtrBluejump_label(void);
BJ_MCODE const char* CtrBluejump_label(void) {
    return bjLabels[BJ_PRESET];
}
#endif

// The pen's newest sample on the measure (against gravity: along's arrow), its one before in *prev, both across gravity
// in side[0] and side[1], and whether greenswipe's rule waits it a take (*wait), its "already moving" taken on the same
// arrow: a sample before that rose TOUCH_GREEN_MOVING px against gravity, so steering across never admits a lift's jump.
static BJ_MCODE int32_t bjSettle(const TouchPen* p, uint32_t along, int32_t* prev, int32_t* side, bool* wait) {
    *wait = TouchGreen_waits(p->x, p->y, p->n, along);
    bool xAxis = along == TOUCH_KEY_LEFT || along == TOUCH_KEY_RIGHT;
    bool negate = along == TOUCH_KEY_LEFT || along == TOUCH_KEY_UP;
    int32_t v0 = xAxis ? p->x[0] : p->y[0], v1 = xAxis ? p->x[1] : p->y[1];
    side[0] = xAxis ? p->y[0] : p->x[0];
    side[1] = xAxis ? p->y[1] : p->x[1];
    *prev = negate ? -v1 : v1;
    return negate ? -v0 : v0;
}

enum { BJ_EARLY = 3 }; // the game steps a flick made in the fall waits for the ground (~100 ms at 30 fps)

// The stroke's tap: what it was put down on, until the lift presses it (btSoulPickTap). bjFlick takes it from a flick.
static CtrOriginalTargetTap originalTargetTap BT_ORIGINAL_BSS;

// obj_heart's jumpstage (0: none, or no heart).
static BJ_MCODE int32_t bjStage(Instance* h) {
    VMContext* ctx = bt.runner->vmContext;
    ptrdiff_t at = h != nullptr ? shgeti(ctx->varNameMap, (char*) btJumpVar) : -1;
    return 0 <= at ? btInt(btSlot4(&h->selfVars, ctx->varNameMap[at].value), 0, false) : 0;
}

// Every take of a flick made in the fall (bj.early, bjFlick): it stays for the SOUL, gravity and defence it was made
// in, BJ_EARLY game steps, while its stroke holds (held: the SOUL law's take with the pen down) or the core's lift left
// it (no input cut, new stroke or button's arrow since: an input cut resets the core's context). True while it stays
// with the pen lifted: the caller's take to jump on the ground.
static BJ_MCODE bool bjEarly(const BtLive* L, Instance* h, bool held, bool legal) {
    Runner* runner = bt.runner;
    bool lifted = !L->pen.pen && L->s.mode == TOUCH_IDLE && L->s.ctx == TOUCH_CTX_DEFENCE
                  && (L->ePrev & TOUCH_KEY_ARROWS) == 0;
    if (bj.early != 0 && (!legal || (btRawPressed & TOUCH_KEY_ARROWS) != 0 || !(held || lifted)
                          || h == nullptr || h->instanceId != bj.earlyId
                          || btSelf(h, S_MOVEMENT, 0) != bj.early || btSelf(h, S_CONFUSE, 0) != 0
                          || (uint32_t) runner->frameCount - bj.earlyAt > BJ_EARLY
                          || btGet(runner->vmContext, G_MNFIGHT, -1, -1) != 2))
        bj.early = 0;
    return bj.early != 0 && lifted;
}

// The flick's test (bjTunes): r px past the window's low and s px across from that same sample.
static inline __attribute__((always_inline)) bool bjRises(int32_t r, int32_t s, const BjTune* t) {
    return r >= t->d && 2 * r * r * r >= (int32_t) t->d * (2 * r * r + (int32_t) t->k * s * s);
}

// One take of a stroke (its measure: bottom-panel px, positive against gravity; at the core's sample, flick
// and prev bjSettle's newest and the one before, and wait its answer). In the air with the direct stylus, BlueSoul6's
// fall gesture as before, at the core's sample: a renewed drop cancels the queue and makes that point the bottom of the
// next rise; under the Trackpad nothing is queued in the air. On the ground under the Trackpad, the flick: the window
// opens on the stroke's first grounded take (at the slam's last flight sample, a take ago, when btSlamRide left the
// stroke LANDED, else at this sample, or the one before when this one waits), and a sample D px past the lowest of those
// in the last W vblanks jumps, more if it also moved across from that sample (bjRises, bjTunes; side: bjSettle's across
// values). A waiting sample is measured at its own take, in its own window, and jumps on the next take if that one
// confirms it (the pen still down, not back more than TOUCH_GREEN_STILL px toward gravity): the wait costs a take, never
// the answer. Without the Trackpad, only the queue, on landing. Under the Trackpad the window also runs in the fall
// (sampling: the game's jumpstage 2, not rising), and a flick there is kept for the ground (bj.early, made once, its
// window spent) and jumps on the first grounded take; a rise closes the window. In Sans's fight (sans) the tune is
// bjSansTunes and the window runs through the rise too, but a flick completed there is spent, never carried into the
// fall or the landing. sampling: also the direct stylus's fall gesture may watch this take. h: the SOUL.
static BJ_MCODE bool bjFlick(BtJumpStroke* stroke, int16_t at, int32_t flick, int32_t prev, const int32_t* side,
                             bool wait, bool valid, bool sampling, bool grounded, bool trackpad, bool freeKey,
                             bool sans, Instance* h) {
    uint16_t now = (uint16_t) bjVblanks(0);
    uint32_t gone = (uint16_t) (now - bj.vblank);
    bj.vblank = now;
    if (gone > 255u) gone = 255u;
    if (!valid) {
        stroke->phase = BT_FALL_OFF;
        bj.early = 0;
        return false;
    }
    const BjTune* t = sans ? &bjSansTunes[BJ_PRESET] : &bjTunes[BJ_PRESET];
    bool through = sans && trackpad;
    bool queued = stroke->phase == BT_FALL_QUEUED;
    int32_t fire = 0; // the rise that jumps, 0 none
    // A flick made in the fall is spent when the pen comes back TOUCH_GREEN_STILL px toward gravity from its top.
    if (bj.earlyTop < flick) bj.earlyTop = (int16_t) flick;
    if (bj.earlyTop - flick >= TOUCH_GREEN_STILL) bj.early = 0;
    if (trackpad && (grounded || sampling || through)) {
        bool landed = grounded && stroke->phase == BT_FALL_LANDED;
        bool open = !landed && (through ? stroke->phase != BT_FALL_OFF : stroke->phase == BJ_FALL_FLICK);
        if (!open) {
            open = landed || wait;
            bj.head = 0;
            bj.n = 1;
            bj.at[0] = (int16_t) (landed ? stroke->extreme : wait ? prev : flick);
            if (!landed) bj.ax[0] = (int16_t) side[wait ? 1 : 0]; // btSlamRide seeded both axes for LANDED
            bj.age[0] = (uint8_t) (open ? gone : 0u);
            bj.pend = 0;
            stroke->phase = BJ_FALL_FLICK;
        } else {
            for (uint32_t k = 0; bj.n > k; k++) {
                uint32_t a = bj.age[k] + gone;
                bj.age[k] = (uint8_t) (a > 255u ? 255u : a);
            }
            // The waiting sample's jump, if the pen confirms it: not back more than TOUCH_GREEN_STILL px, and still D px
            // past that window's low (a 9 px spike back to 1 px over its low is no S2 flick).
            if (bj.pend != 0 && flick - bj.at[bj.head] >= -TOUCH_GREEN_STILL
                && bjRises(flick - bj.at[bj.head] + bj.pend, bj.pendSide, t))
                fire = bj.pend;
            bj.pend = 0;
        }
        if (open) {
            int32_t low = flick, lowSide = side[0];
            for (uint32_t k = 0; bj.n > k; k++) {
                uint32_t i = (bj.head + BJ_RING - k) % BJ_RING;
                if (bj.age[i] > t->w) break;
                if (low > bj.at[i]) low = bj.at[i], lowSide = bj.ax[i];
            }
            bj.head = (uint8_t) ((bj.head + 1u) % BJ_RING);
            bj.at[bj.head] = (int16_t) flick;
            bj.ax[bj.head] = (int16_t) side[0];
            bj.age[bj.head] = 0;
            if (BJ_RING > bj.n) bj.n++;
            int32_t across = abs(side[0] - lowSide);
            if (bjRises(flick - low, across, t)) {
                if (wait) bj.pend = (int16_t) (flick - low), bj.pendSide = (int16_t) across;
                else if (fire == 0) fire = flick - low;
            }
        }
        // One stroke, one act: a flick, jumped at once, kept for the ground or spent, is no tap at its lift.
        if (fire != 0) originalTargetTap.target.runner = nullptr;
        // Made in the air, a flick is never the window's rise again. In the fall it is kept for the ground, once (no
        // renewal while kept); in Sans's rise it is spent, its waiting sample too.
        if (!grounded && (fire != 0 || (!sampling && bj.pend != 0))) {
            if (sampling && bj.early == 0 && (btRawPressed & TOUCH_KEY_ARROWS) == 0) {
                bj.early = (uint8_t) btSelf(h, S_MOVEMENT, 0);
                bj.earlyTop = (int16_t) flick;
                bj.earlyAt = (uint32_t) bt.runner->frameCount;
                bj.earlyId = h->instanceId;
            }
            bj.head = 0;
            bj.n = 1;
            bj.at[0] = (int16_t) flick;
            bj.ax[0] = (int16_t) side[0];
            bj.age[0] = 0;
            bj.pend = 0;
        }
    }
    if (grounded) {
        bool early = bj.early != 0;
        bj.early = 0; // the ground spends it, jump or not
        if (!trackpad) {
            if (stroke->phase == BT_FALL_OFF) return false;
            stroke->phase = BT_FALL_LANDED;
        } else {
            stroke->phase = BJ_FALL_FLICK;
        }
        if (freeKey && (queued || fire != 0 || early)) {
#if defined(CTRPORT_PEN_LOG) && defined(__3DS__)
            logInfo(bjJumpLog, (unsigned long) (bt.runner != nullptr ? bt.runner->frameCount : 0), (int) fire,
                    (unsigned) BJ_PRESET + 1u, (unsigned) t->d, (unsigned) t->w,
                    queued ? bjQueued : fire == 0 ? bjMadeEarly : bjNone);
#endif
            stroke->phase = BT_FALL_WAIT;
            bj.hold = (uint8_t) (sans ? BJ_SANS_HOLD : 0);
            return true;
        }
    } else if (trackpad && !through && !sampling) {
        stroke->phase = BT_FALL_OFF; // a rise closes the window: a flick in the fall is measured in the fall
    } else if (!trackpad && sampling && stroke->phase != BT_FALL_OFF) {
        if (stroke->phase <= BT_FALL_WAIT || stroke->phase >= BT_FALL_LANDED) {
            stroke->phase = BT_FALL_HIGH;
            stroke->extreme = at;
        } else if (stroke->phase == BT_FALL_LOW) {
            if (at < stroke->extreme) stroke->extreme = at;
            if (at - stroke->extreme >= BT_FALL_RISE) {
                stroke->phase = BT_FALL_QUEUED;
                stroke->extreme = at;
            }
        } else {
            if (at > stroke->extreme) stroke->extreme = at;
            if (stroke->extreme - at >= BT_FALL_DROP) {
                stroke->phase = BT_FALL_LOW;
                stroke->extreme = at;
            }
        }
    }
    return false;
}

// A stylus jump for movement 2: Up pressed and held this take, the stroke's jump under way.
static BJ_MCODE void bjPress(BtLive* L, CtrInputEdges* e) {
    L->jump = BT_JUMP_UP;
    BJ_KICK();
    e->held |= TOUCH_KEY_UP;
    e->pressed |= TOUCH_KEY_UP;
    e->released &= ~TOUCH_KEY_UP;
    L->tPrev |= TOUCH_KEY_UP;
}

// Law v2 (its comment is above btBlue's declaration), with the flick and the chance on the stroke's first
// grounded take only. Under the Trackpad a stroke has no chance (the buffer rule is removed there
// entirely): its pen-down stands for the SOUL, so the chance only ever counted for a pen put down in the air, where
// the target the SOUL fell away from held Up on landing (the attack's opening drop jumped the SOUL back up).
static BJ_MCODE void btBlue(BtLive* L, CtrInputEdges* e, uint32_t ePrev, uint32_t tPrev) {
    if (bt.runner != nullptr && (false COMPOSE_OR_TOUCH_WAITS(bt.runner->keyboard))) return;
    const TouchState* s = &L->s;
    bool blue = s->mode == TOUCH_FOLLOW && s->soul == TOUCH_SOUL_BLUE;
    uint32_t u = TOUCH_KEY_UP;
    bool freeKey = ((tPrev | ePrev | L->ePrev) & u) == 0; // no Up held last take (stylus or button), nor a button's now
    if (L->pen.pen && L->pen.n == 1) { // the stroke's pen-down
        L->jump = blue && !btInTrackpad() ? BT_JUMP_CHANCE : 0;
        bj.early = 0;
    }
    if (!blue || !L->pen.pen || L->pen.n == 1) L->blueStroke.phase = BT_FALL_OFF;
    if (!blue) {
        Instance* lifted = bj.early == 2 || (L->jump == BT_JUMP_UP && bj.hold != 0)
                           ? btFirst(bt.runner, bt.names->obj[O_HEART]) : nullptr;
        // A lift keeps the flick, not permission to jump through a scripted flight or a physical press.
        if (bj.early == 2) {
            int32_t stage = bjStage(lifted);
            bool ground = stage == 1 && lifted->vspeed == 0.0f;
            bool falling = stage == 2 && lifted->vspeed >= 0.0f;
            if (bjEarly(L, lifted, false, ground || falling) && ground) {
                bj.early = 0;
                if (freeKey) {
                    bj.hold = (uint8_t) (RoomPlan_utstallGroup(bt.runner) == BJ_SANS ? BJ_SANS_HOLD : 0);
                    bjPress(L, e);
                    return;
                }
            }
        }
        // Sans: a flick's jump keeps its hold through a lift (the lift ends FOLLOW, not the jump): Up stays
        // held for the takes left while the SOUL still rises, so a flick then a lift clears his 20 px bone.
        if (L->jump == BT_JUMP_UP && bj.hold != 0 && lifted != nullptr && lifted->vspeed < 0.0f
            && btSelf(lifted, S_MOVEMENT, 0) == 2) {
            BJ_SPEND();
            e->held |= TOUCH_KEY_UP;
            e->released &= ~TOUCH_KEY_UP;
            L->tPrev |= TOUCH_KEY_UP;
        }
        return;
    }
    // A button's arrow on the jump axis is a jump, not a steer (as a steer, a D-pad jump with the pen down left
    // the ghost on x and no flick for the rest of the stroke): it takes the axis while a button holds it, and gives it
    // back to the pen on the first take none does. The core's lock is that (Touch_follow, every axis);
    // btDrView leaves this axis's target as it was (the surface a key's jump lands on).
    bool up = (L->tPrev & u) != 0; // the stylus's Up this frame
    Runner* runner = bt.runner;
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    int32_t stage = bjStage(h);
    bool ground = stage == 1 && h->vspeed == 0.0f;
    bool trackpad = btInTrackpad();
    bool valid = stage != 0 && s->pen && L->pen.pen && (s->locked & 2u) == 0;
    bool sampling = stage == 2 && h->vspeed >= 0.0f;
    if (bj.early != 0) bjEarly(L, h, true, valid && (ground || sampling));
    int16_t panel = (int16_t) -L->pen.y[L->pen.wait ? 1 : 0];
    bool wait = false;
    int32_t prev = 0, side[2], flick = bjSettle(&L->pen, TOUCH_KEY_UP, &prev, side, &wait);
    if (bjFlick(&L->blueStroke, panel, flick, prev, side, wait, valid, sampling, ground, trackpad, freeKey,
                RoomPlan_utstallGroup(runner) == BJ_SANS, h)) {
        bjPress(L, e);
        return;
    }
    if (!ground && L->blueStroke.phase == BT_FALL_QUEUED) L->jump = 0;
#ifdef CTRPORT_TOUCH_TEST
    logInfo(btBlueLog, (unsigned long) bt.frame, (int) L->jump, (int) ground, (int) up,
            h != nullptr ? (int) (h->vspeed * 100.0f) : 0, h != nullptr ? (int) h->y : 0);
#endif
    if (L->jump == BT_JUMP_CHANCE && ground) {
        if (up) {
            L->blueStroke.phase = BT_FALL_WAIT;
            L->jump = BT_JUMP_UP;
            BJ_KICK();
            bj.hold = 0;
            return;
        }
        L->jump = 0; // the chance was this grounded take's only, a pad stroke's too: a later jump is a flick
    } else if (L->jump == BT_JUMP_UP) {
        if (!ground && bj.hold != 0) { // Sans: a flick's jump clears his shortest bone (bjSansTunes)
            BJ_SPEND();
            e->held |= u;
            e->released &= ~u;
            L->tPrev |= u;
            return;
        }
        if (up && !ground) return;
        L->jump = 0;
    }
    if (!up) return;
    e->held &= ~u;
    e->pressed &= ~u;
    e->released = (e->released & ~u) | (u & (ePrev | tPrev));
    L->tPrev &= ~u;
}

// Law v3 (its comment is above), with the flick and the chance on the stroke's first grounded take only.
static BJ_MCODE void btTurned(BtLive* L, CtrInputEdges* e, uint32_t ePrev, uint32_t tPrev) {
    BtTurnedSeen w = {0};
    uint32_t spare = btLook.spare, was = spare & 7u, jump = spare >> 3 & 3u;
    bool last = (spare & BT_TV_LAST) != 0;
    if (btMode() != 2) {
        L->turnedStroke.phase = BT_FALL_OFF;
        bj.early = 0;
        btLook.spare = 0; // Menus only: no SOUL law; the next take under Menus and SOUL is a first observation
        return;
    }
    Runner* runner = bt.runner; // btLookOn's: btTakeM's guard
    if (false COMPOSE_OR_TOUCH_WAITS(runner->keyboard)) return (void) (btLook.spare &= (uint8_t) ~(BT_TV_LAST * 6u));
    const BtNames* names = bt.names;
    VMContext* ctx = runner->vmContext;
    Instance* h = btFirst(runner, names->obj[O_HEART]);
    int32_t mv = h != nullptr ? btSelf(h, S_MOVEMENT, 0) : 0;
    uint32_t code = h == nullptr ? 0u : (uint32_t) mv - 1u < 2u ? (uint32_t) mv
                    : (uint32_t) mv - 11u < 3u ? (uint32_t) mv - 8u : 6u; // 1, 2; 11 to 13 as 3 to 5; any other 6
    bool turned = 3u <= code && 5u >= code;
    // A turn: another movement than the last take's, a first observation, no heart, or no turned gravity. L->jump
    // (btBlue's) is spent by any change to or from turned gravity, admitted or not (a return to 2 never is).
    w.code = code;
    w.turn = code != was || !turned;
    w.clear = code != was && (turned || (3u <= was && 5u >= was));
    if (BT_TURNED_INJECT && w.clear) L->jump = 0;
    // Admitted: the core followed the pen in a defence this take with nothing held (FOLLOW, NONE: take2 stepped it
    // with the pen down; a cut, a claim, another scope, a lift or no view ends FOLLOW), a turned SOUL the pen steers
    // (btSoulTurned), and the view take2 used (below).
    const TouchState* s = &L->s;
    const TouchPen* p = &L->pen;
    DataWin* dw = runner->dataWin;
    bool adm = s->mode == TOUCH_FOLLOW && s->ctx == TOUCH_CTX_DEFENCE && s->soul == TOUCH_SOUL_NONE && s->pen && p->pen
               && btSoulTurned(runner, h);
    // Reuse the drag view admitted by take2, or read the absolute view. The legacy pad is the fallback when the
    // bottom view is hidden. A green pad corner on a turn holds nothing.
    CtrBottomView v; // read only when a view filled it (w.view != 0)
    bool asked = false;
#ifdef CTRPORT_TOUCH_TEST
    asked = BT_SCRIPTED_VIEW && btPadTest();
#endif
    if (adm && !asked) {
        w.view = btDrTurnedView(runner, &v);
#ifdef CTRPORT_TOUCH_TEST
        if (w.view == 0 && BT_SCRIPTED_VIEW && btTestView(runner, &v)) w.view = 2;
#endif
    }
    if (adm && w.view == 0 && (asked || !BT_SCRIPTED_VIEW) && L->padDown && !L->padGreen) {
        v = (CtrBottomView) {L->padX0, L->padY0, BT_PAD_GAIN};
        w.view = 3;
    }
    adm = adm && w.view != 0;
    // Live: admitted, not a turn, and the pen went down this take or the last take was admitted (a stroke admitted
    // mid-way lets go one take, as the core does for a new SOUL kind). A take that is not live holds nothing and
    // spends the stroke's jump, UP and CHANCE alike: only a pen-down gives a chance again.
    bool down = p->pen && p->n == 1;
    w.admitted = adm;
    w.live = adm && !w.turn && (down || last);
    // The held and lifted paths use the same native grounded/falling and movement permission.
    uint32_t jumped = jump; // the last take's jump (Sans's hold through a lift, below)
    if (!w.live) jump = 0u;
    if (!w.live || down) L->turnedStroke.phase = BT_FALL_OFF;
    int32_t stage = 0, step = 0;
    float speed = 0.0f; // positive toward gravity
    if (w.live || (turned && bj.early > 2)) {
        stage = bjStage(h);
        speed = code == 4u ? -h->vspeed : code == 3u ? h->hspeed : -h->hspeed;
        // Same move as the core's soulStep, halved by the buttons' X.
        step = btSixteenths(btSlot4(&ctx->globalScopeInstance->selfVars, names->id[G_SP]));
        if ((L->ePrev & TOUCH_KEY_X) != 0) step /= 2;
    }
    w.ground = stage == 1 && speed == 0.0f;
    bool falling = stage == 2 && speed >= 0.0f;
    bool early = bj.early > 2 && bjEarly(L, h, w.live, step > 0 && (w.ground || falling));
    if (w.live) {
        // The pen as take2 mapped it (the sample Touch_pen chose while the pen is down), the SOUL's centre as
        // btCentre makes it, sixteenths.
        w.i = p->wait ? 1 : 0;
        w.x = (int32_t) (v.roomX0 + ((float) p->x[w.i] + 0.5f) * v.roomPerPx);
        w.y = (int32_t) (v.roomY0 + ((float) p->y[w.i] + 0.5f) * v.roomPerPx);
        Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
        float fx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
        float fy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
        w.cx = (int32_t) (fx * 16.0f);
        w.cy = (int32_t) (fy * 16.0f);
        // Walk along the wall toward the pen, the jump key beyond the line against gravity; a button's arrow takes its
        // axis until the lift (TouchState locked: 1 left/right, 2 up/down). Gravity up (12): walk on x, jump on y;
        // right or left (11, 13): walk on y, jump on x, the distance from the wall's side.
        int32_t wt = w.x * 16, wc = w.cx, jt = w.y * 16, jc = w.cy;
        uint32_t less = TOUCH_KEY_LEFT, walk = 1u, key = TOUCH_KEY_DOWN;
        if (code != 4u) {
            wt = jt, jt = w.x * 16, wc = jc, jc = w.cx;
            less = TOUCH_KEY_UP, walk = 2u;
            key = code == 3u ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT;
        }
        // As btBlue: each axis is a button's only while one holds an arrow on it (the core's lock, Touch_follow, set
        // from this take's keys before this law runs). The walk axis a button lets go comes back to the stroke on the
        // SOUL (btDrView put its target there at this take's sample); the jump axis keeps its target, the surface a
        // key's jump lands on (a stylus jump is still the flick's, bjFlick).
        uint32_t unlocked = ~(uint32_t) s->locked; // the axes no button's arrow holds
        if ((unlocked & walk) != 0) w.c = Touch_axis(wt, wc, step / 2, less, less << 1);
        int32_t d = (unlocked & (walk ^ 3u)) == 0 ? 0 : code == 3u ? jc - jt : jt - jc;
        if (0 >= step) w.c = 0u, d = 0; // the core holds nothing then
        w.step = step, w.d = d;
        w.beyond = d > TOUCH_BLUE_ABOVE;
        w.js = stage;
        w.hs = h->hspeed, w.vs = h->vspeed;
        bool trackpad = btInTrackpad();
        bool valid = w.js != 0 && (unlocked & (walk ^ 3u)) != 0 && step > 0;
        int16_t panel = code == 4u ? p->y[w.i] : p->x[w.i];
        if (code == 3u) panel = (int16_t) -panel;
        bool wait = false;
        uint32_t along = code == 4u ? TOUCH_KEY_DOWN : code == 3u ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT; // against gravity
        int32_t prev = 0, side[2], flick = bjSettle(p, along, &prev, side, &wait);
        bool repeat = bjFlick(&L->turnedStroke, panel, flick, prev, side, wait, valid,
                              falling, w.ground, trackpad,
                              ((tPrev | ePrev | L->ePrev) & key) == 0, RoomPlan_utstallGroup(runner) == BJ_SANS, h);
        if (!w.ground && L->turnedStroke.phase == BT_FALL_QUEUED) jump = 0u;
        // Law v2's machine (btBlue), rotated: the chance at the pen-down (none under the Trackpad, as btBlue), taken on
        // the first grounded take when beyond, else spent (a later jump is a flick); the jump held while beyond and
        // airborne.
        bool hold = false;
        if (down) jump = trackpad ? 0u : BT_JUMP_CHANCE;
        if (jump == BT_JUMP_CHANCE && w.ground) {
            if (w.beyond) {
                L->turnedStroke.phase = BT_FALL_WAIT;
                jump = BT_JUMP_UP, hold = true, bj.hold = 0;
                BJ_KICK();
            }
            else jump = 0u;
        } else if (jump == BT_JUMP_UP) {
            if (!w.ground && bj.hold != 0) { BJ_SPEND(); hold = true; } // Sans: btBlue's minimum hold
            else if (w.beyond && !w.ground) hold = true;
            else jump = 0u;
        }
        if (repeat) {
            jump = BT_JUMP_UP, hold = true;
            BJ_KICK();
        }
        w.s = w.c | (hold ? key : 0u);
    } else if (early) {
        // btBlue's flick made in the fall then lifted, rotated: the first grounded take jumps as the pen held would have.
        uint32_t key = code == 4u ? TOUCH_KEY_DOWN : code == 3u ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT;
        if (w.ground) {
            bj.early = 0;
            if (((tPrev | ePrev | L->ePrev) & key) == 0) {
                jump = BT_JUMP_UP;
                w.s = key;
                bj.hold = (uint8_t) (RoomPlan_utstallGroup(runner) == BJ_SANS ? BJ_SANS_HOLD : 0);
                BJ_KICK();
            }
        }
    } else if (jumped == BT_JUMP_UP && bj.hold != 0 && turned && !w.turn && h != nullptr
               && (code == 4u ? h->vspeed > 0.0f : code == 3u ? h->hspeed < 0.0f : h->hspeed > 0.0f)) {
        // Sans: btBlue's hold through a lift, rotated: the jump key while the SOUL still rises.
        BJ_SPEND();
        jump = BT_JUMP_UP;
        w.s = code == 4u ? TOUCH_KEY_DOWN : code == 3u ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT;
    }
    w.jump = jump;
    // The merge, as Touch_merge would make it with the stylus holding w.s (take2's stylus side held no arrow): held,
    // a press only for a key neither side held, no release under the stylus's hold; then the stylus's holds for the
    // next take's merge. Nothing outside w.s changes: physical keys are never taken out.
    if (BT_TURNED_INJECT) {
        uint32_t fresh = w.s & ~tPrev & ~L->ePrev & ~ePrev;
        e->held |= w.s;
        e->pressed |= fresh;
        e->released &= ~w.s;
        L->tPrev |= w.s;
    }
    btLook.spare = (uint8_t) (code | jump << 3 | (adm ? BT_TV_LAST : 0u) | (w.live ? BT_TV_LAST * 6u : BT_TV_LAST << 2));
#ifdef BT_TURNED_SEEN
    w.held = e->held, w.pressed = e->pressed, w.released = e->released, w.tPrev = L->tPrev, w.ePrev = L->ePrev;
    if (adm || code != was) btTurnedReport(&w);
#endif
}

#if defined(CTRPORT_M0B)
// The composer FIFO blocks new pen sampling as soon as an edge is owed. There is consequently just one admitted
// jump/target across that debt, even when a physical edge or pen lift changes an individual take's permission.
// Store the per-take permission beside its physical edges, not a second FIFO or a historical synthetic held bit.
enum { BT_OWED_KICK = 1u << 16, BT_OWED_HEIGHT = 1u << 17, BT_OWED_TIMER = 1u << 18 };
static struct {
    BtScope scope;
    const DataWin* data;
    uint32_t instance, key, take;
    int32_t movement, target, lead;
    uint32_t delivered, physical;
    bool active, targetValid;
} btOwed;
static bool btWaitLift;

static void btOwedRetire(void) {
    if (!btOwed.active) return;
    btOwed.active = false;
    bj.hold = 0;
    if (bt.live != nullptr) {
        if (btOwed.movement == 2) bt.live->jump = 0;
        else btLook.spare &= (uint8_t) ~(3u << 3);
    }
}

static uint32_t btOwedKey(const BtLive* L, int32_t* movement) {
    uint32_t code = btLook.spare & 7u;
    *movement = L->jump == BT_JUMP_UP ? 2 :
        (btLook.spare >> 3 & 3u) == BT_JUMP_UP && 3u <= code && code <= 5u ? (int32_t) code + 8 : 0;
    return *movement == 2 ? TOUCH_KEY_UP : *movement == 11 ? TOUCH_KEY_LEFT :
           *movement == 12 ? TOUCH_KEY_DOWN : *movement == 13 ? TOUCH_KEY_RIGHT : 0u;
}

static void btOwedNote(BtLive* L, Runner* runner, CtrInputEdges e) {
    int32_t movement;
    uint32_t key = btOwedKey(L, &movement);
    Instance* h = btMode() == 2 && (L->tPrev & key) != 0 && (e.held & key) != 0 &&
                  bt.names != nullptr && bt.names->named && bt.names->namesFor == runner->dataWin
                  ? btFirst(runner, bt.names->obj[O_HEART]) : nullptr;
    if (h == nullptr || btSelf(h, S_MOVEMENT, 0) != movement) {
        // When the latest sample ends a state-dependent jump without starting a new steering key,
        // the executing Step releases it. Do not turn its synthetic release into a fabricated debt.
        if (btOwedDeferring && (L->tPrev & btOwed.key) == 0) {
            btOwed.take = btOwed.key;
            btOwedRetire();
            return;
        }
        btOwed.key = btOwed.take = 0;
        btOwed.active = false;
        return;
    }
    bool horizontal = movement == 11 || movement == 13;
    btOwed.scope = L->scope;
    btOwed.data = runner->dataWin;
    btOwed.instance = h->instanceId;
    btOwed.movement = movement;
    btOwed.key = key;
    btOwed.active = true;
    btOwed.targetValid = false;
    if (L->s.mode == TOUCH_FOLLOW && L->pen.pen &&
        (L->s.locked & (horizontal ? 1u : 2u)) == 0) {
        CtrBottomView view;
        uint32_t shown = btDrTurnedView(runner, &view);
        if (shown == 0 && L->padDown && !L->padGreen) {
            view = (CtrBottomView) {L->padX0, L->padY0, BT_PAD_GAIN};
            shown = 3;
        }
        if (shown != 0) {
            int i = L->pen.wait ? 1 : 0;
            float offset = ((float) (horizontal ? L->pen.x[i] : L->pen.y[i]) + 0.5f) * view.roomPerPx;
            float origin = horizontal ? view.roomX0 : view.roomY0;
            int32_t target = (int32_t) (origin + offset) * 16;
            // The admitted mapping may offset the target at a wall: retain it only until the native SOUL reaches
            // the un-led target, as btDrJumpLead does. The stored pad corner is the physical target.
            btOwed.target = L->padDown ? (int32_t) ((horizontal ? L->padX0 : L->padY0) + offset) * 16 : target;
            btOwed.lead = target - btOwed.target;
            btOwed.targetValid = true;
        }
    }
    btOwed.take = key | BT_OWED_TIMER | (btOwed.targetValid ? BT_OWED_HEIGHT : 0u);
    if (btOwedKick) btOwed.take |= BT_OWED_KICK;
}

// Only an executing Step spends a minimum-hold tick, and only the admitted jump can continue. A landing,
// native gravity/owner change, or release ends that continuation permanently, even if older takes are owed.
static bool btOwedContinue(uint32_t take) {
    Runner* runner = bt.runner;
    if (!btOwed.active || runner == nullptr || runner != btOwed.scope.runner || runner->dataWin != btOwed.data ||
        runner->currentRoom != btOwed.scope.room || btScope(runner).controller != btOwed.scope.controller ||
        btMode() != 2 || btGet(runner->vmContext, G_MNFIGHT, -1, -1) != 2) return false;
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    int32_t mv = btOwed.movement;
    if (h == nullptr || h->instanceId != btOwed.instance || btSelf(h, S_MOVEMENT, 0) != mv ||
        btSelf(h, S_CONFUSE, 0) != 0) return false;
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) btJumpVar);
    int32_t stage = at >= 0 ? btInt(btSlot4(&h->selfVars, vm->varNameMap[at].value), 0, false) : 0;
    float speed = mv == 2 ? h->vspeed : mv == 11 ? h->hspeed : mv == 12 ? -h->vspeed : -h->hspeed;
    if (stage != 2) return false; // a continuation cannot start a new jump, even on its native landing
    if ((take & BT_OWED_TIMER) != 0 && bj.hold != 0 &&
        ((take & BT_OWED_HEIGHT) != 0 || speed < 0.0f)) {
        bj.hold--;
        return true;
    }
    if ((take & BT_OWED_HEIGHT) == 0 || !btOwed.targetValid ||
        btSixteenths(btSlot4(&vm->globalScopeInstance->selfVars, bt.names->id[G_SP])) <= 0) return false;
    DataWin* dw = runner->dataWin;
    if (h->spriteIndex < 0 || (uint32_t) h->spriteIndex >= dw->sprt.count) return false;
    Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    bool horizontal = mv == 11 || mv == 13;
    float centre = horizontal ? h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale
                              : h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    int32_t d = (int32_t) (centre * 16.0f) - btOwed.target;
    if (mv == 12 || mv == 13) d = -d;
    if (d > 0) d += mv == 12 || mv == 13 ? btOwed.lead : -btOwed.lead;
    return d > TOUCH_BLUE_ABOVE;
}

// Before sampling, distinguish a normal executing take (its existing jump law runs unchanged) from an owed take.
void CtrBattletouch_beginKeptInput(bool deferring) {
    btOwedDeferring = deferring;
    btRawSeen = false;
    btOwed.take = 0;
    btOwedKick = false;
}

void CtrBattletouch_resetKeptInput(void) {
    memset(&btOwed, 0, sizeof btOwed);
    btWaitLift = btOwedDeferring = false;
    bj.hold = 0;
}

// The raw physical jump key was captured before Touch_merge. Queue that key's own edges and the kick in order,
// alongside all unaffected merged input. Only its state-dependent continuation is resolved at delivery.
void CtrBattletouch_keptInput(ComposeKeptKeys* queue, bool kept, bool paused, uint32_t previous, CtrInputEdges* input) {
    if (!btRawSeen) {
        // Another input owner (e.g. a quiz) took over before take2. It is not our old jump stroke.
        if (btOwedDeferring) btOwedRetire();
        btOwed.key = btOwed.take = 0;
    } else if (bt.live != nullptr && bt.runner != nullptr && !COMPOSE_TOUCH_WAITS(bt.runner->keyboard)) {
        btOwedNote(bt.live, bt.runner, *input);
    }
    uint32_t tag = btOwed.take, key = tag & TOUCH_KEY_ARROWS;
    if (!kept && !queue->on) {
        btOwed.delivered = btOwed.active && bt.live != nullptr ? bt.live->tPrev & key : 0;
        btOwed.physical = btRawSeen ? btRawHeld : input->held;
        return;
    }
    uint32_t last = (previous & ~key) | (btOwed.physical & key);
    if (key != 0) {
        input->held = (input->held & ~key) | (btRawHeld & key);
        input->pressed = (input->pressed & ~key) | (btRawPressed & key);
        input->released = (input->released & ~key) | (btRawReleased & key);
    }
    tag = Compose_keptKeysTagged(queue, kept, paused, last, &input->held, &input->pressed, &input->released,
                                tag, (tag & BT_OWED_KICK) != 0);
    if (kept || paused) {
        *input = (CtrInputEdges) {previous, 0, 0};
        return;
    }
    key = tag & TOUCH_KEY_ARROWS;
    if (key != 0) {
        bool kick = (tag & BT_OWED_KICK) != 0;
        uint32_t syn = kick || btOwedContinue(tag) ? key : 0u;
        if (syn == 0) btOwedRetire();
        uint32_t physical = input->held;
        TouchEdges e = {input->held & key, input->pressed & key, input->released & key};
        TouchEdges t = Touch_edges(kick ? key : 0u, syn, btOwed.delivered & key);
        TouchEdges r = Touch_merge(e, t, btOwed.physical & key, btOwed.delivered & key);
        input->held = (input->held & ~key) | r.held;
        input->pressed = (input->pressed & ~key) | r.pressed;
        input->released = (input->released & ~key) | r.released;
        btOwed.delivered = syn;
        btOwed.physical = physical;
        if (bt.live != nullptr) bt.live->tPrev = (bt.live->tPrev & ~key) | syn;
    } else {
        btOwed.delivered = 0;
        btOwed.physical = input->held;
    }
}

// take2 deliberately cannot move a cursor or sample a new stroke while a confirm is owed. Its early return is the
// physical keyboard alone, not a new stylus sample. Carry forward the last steering level, let one-take taps go,
// and merge real lifts and physical keys into the same keyboard before the composer queues edges.
// A defence stroke's lift seen in a wait stays take2's to finish once the wait ends (its own lift rules run then). The
// pen down again before that is a new stroke: btWaitLift remembers the lift, and the recontact retires the old stroke
// as take2's lift leaves it (core and pen samples up), so the next sample is a pen-down: a fresh axis lock, anchor and
// yellow shot.
static __attribute__((noinline, noipa, optimize("Os"))) CtrInputEdges btTakeWait(
    const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld, CtrInputStats* stats) {
    BtLive* L = bt.live;
    bool pen = (held & KEY_TOUCH) != 0;
    // Retire before take2, including a recontact on the very first sampling take after the drain.
    if (btWaitLift && pen) {
        bj.early = 0;
        if (L != nullptr && L->s.mode == TOUCH_FOLLOW) {
            L->s.pen = false, L->s.mode = TOUCH_IDLE;
            L->pen.pen = false, L->pen.wait = false;
        }
        if (btOwedDeferring) btOwedRetire();
        btWaitLift = false;
    }
    CtrInputEdges e = Battletouch_take2(map, held, down, enabled, suppressHeld, stats);
    Runner* runner = bt.runner;
    L = bt.live;
    if (runner == nullptr || L == nullptr || btMode() == 0) {
        if (btOwedDeferring) btOwedRetire();
        btOwed.take = btOwed.key;
        btWaitLift = false;
        return e;
    }
    if (!COMPOSE_TOUCH_WAITS(runner->keyboard)) {
        btWaitLift = false; // take2 sampled: no lift is pending
        return e;
    }

    bool cut = !enabled || suppressHeld || __atomic_load_n(&L->away, __ATOMIC_ACQUIRE)
               || __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) != L->aptSeen;
    TouchState* s = &L->s;
    uint32_t keep = 0;
    if (cut || (btRawPressed & TOUCH_KEY_ARROWS) != 0 || (pen && !L->pen.pen)) bj.early = 0;
    if (cut) btWaitLift = false;
    else if (s->mode == TOUCH_FOLLOW && s->pen && !pen) btWaitLift = true;
    if (cut) {
        btLetGo(L, pen);
    } else if (s->mode == TOUCH_FOLLOW) {
        const uint32_t across = TOUCH_KEY_LEFT | TOUCH_KEY_RIGHT, along = TOUCH_KEY_UP | TOUCH_KEY_DOWN;
        // A physical arrow owns its axis (Touch_follow); its let-go is the next sampled take's (btDrView rebases it).
        if ((e.held & across) != 0) s->locked |= 1u;
        if ((e.held & along) != 0) s->locked |= 2u;
        if (pen && (s->soul != TOUCH_SOUL_GREEN || s->locked == 0)) {
            keep = L->tPrev & TOUCH_KEY_ARROWS & ~((s->locked & 1u) != 0 ? across : 0u)
                   & ~((s->locked & 2u) != 0 || s->lineKey ? along : 0u);
        }
        s->lineKey = false;
    } else if ((e.pressed & TOUCH_KEY_ABANDON) != 0 &&
               (s->mode == TOUCH_PRESS || s->mode == TOUCH_BUTTON || s->mode == TOUCH_PAGE || s->mode == TOUCH_CASCADE)) {
        btLetGo(L, pen);
    }
    // The raw physical levels and edges are still available here. Keep the old jump's tag even on a cut,
    // so queued physical edges cannot be mistaken for an old synthetic jump. It is resolved only at delivery.
    uint32_t key = btOwed.key;
    btOwed.take = key;
    if (cut) btOwedRetire();
    if (btOwed.active) {
        btOwed.take |= BT_OWED_TIMER;
        if (pen && s->mode == TOUCH_FOLLOW && btOwed.targetValid &&
            (s->locked & ((key & (TOUCH_KEY_LEFT | TOUCH_KEY_RIGHT)) != 0 ? 1u : 2u)) == 0)
            btOwed.take |= BT_OWED_HEIGHT;
    }
    keep &= ~key;
    TouchEdges t = Touch_edges(0u, keep, L->tPrev);
    TouchEdges r = Touch_merge((TouchEdges) {e.held, e.pressed, e.released}, t, L->ePrev, L->tPrev);
    // The adapter owns the jump bit until its actual executing Step.
    L->ePrev = e.held;
    L->tPrev = t.held;
    return (CtrInputEdges) {r.held, r.pressed, r.released};
}
#endif

// The platform ride: when the blue SOUL lands on a moving platform in the Sans fight, it follows the
// platform. Sans's platforms (obj_boneplat, made by his platform script and makers, his fight's only
// carrier) move the SOUL in their Draw, after the frame's motion: a platform the SOUL stands on (its lock 1) adds its
// own hspeed and vspeed to the SOUL's place (held inside the box); a judgement platform then speeds up (+0.25 a Draw)
// or turns, a sine one sets its speed first and carries with it. Each later take of a Trackpad stroke (btSlamRide's,
// Split or Original) moves the stroke's corner by exactly what that Draw moved the SOUL: its place at the take less its
// place after the Step (CtrBluejump_afterStep, main.c's after-Step point; neither the
// platform's speed nor its own move is the carry for all three kinds). With a still pen the SOUL rides as it does on PC
// with no key held, and the pen's own moves steer from the ridden place; a wall's clamp of the carry is in that move.
// The carry is the game's: the stylus only stops cancelling it.
static const char bjPlatName[] BJ_MRO = "obj_boneplat";
static const char bjLockVar[] BJ_MRO = "lock";
static BJ_MCODE void bjRide(Runner* runner, BtLive* L, bool rebase) {
    DataWin* dw = runner->dataWin;
    if (bj.platFor != dw) {
        bj.platFor = dw;
        bj.plat = -1;
        for (uint32_t i = 0; dw->objt.count > i && 0 > bj.plat; i++)
            if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, bjPlatName) == 0) bj.plat = (int16_t) i;
    }
    VMContext* vm = runner->vmContext;
    if (rebase) bj.rideX = bj.rideY = 0.0f;
    ptrdiff_t at = rebase || 0 > bj.plat ? -1 : shgeti(vm->varNameMap, (char*) bjLockVar);
    if (0 > at) return;
    Instance** list = runner->instancesByObject[bj.plat];
    bool on = false; // the SOUL stands on a platform (its lock 1)
    for (ptrdiff_t i = 0; !on && arrlen(list) > i; i++)
        on = !list[i]->destroyed && btInt(btSlot4(&list[i]->selfVars, vm->varNameMap[at].value), 0, false) == 1;
    Instance* h = on && bj.preOn != 0 ? btFirst(runner, bt.names->obj[O_HEART]) : nullptr;
    if (h == nullptr || h->instanceId != bj.preId) return;
    float cx = h->x - bj.preX, cy = h->y - bj.preY; // what the frame's Draw moved the SOUL
    L->padX0 += cx, bj.rideX += cx;
    L->padY0 += cy, bj.rideY += cy;
}
// main.c's after-Step point (cold/ctr_midfight.c's CtrMidfight_afterStep), before the frame's Draw: while one of Sans's platforms
// is up (bjRide has found the object in this data), the SOUL's place, for the next take's bjRide.
void CtrBluejump_afterStep(Runner* runner);
BJ_MCODE void CtrBluejump_afterStep(Runner* runner) {
    bj.preOn = 0;
    if (runner == nullptr || bt.names == nullptr || bj.platFor != runner->dataWin || 0 > bj.plat
        || arrlen(runner->instancesByObject[bj.plat]) == 0)
        return;
    Instance* h = btFirst(runner, bt.names->obj[O_HEART]);
    if (h == nullptr) return;
    bj.preOn = 1, bj.preId = h->instanceId, bj.preX = h->x, bj.preY = h->y;
}

// One name, the whole box. This holds for every fight, and the big button behaves as it would if the text itself were
// tapped. A target list
// (slot 1: FIGHT's bmenuno 1, ACT's 2, and 11, the stock item-target list the game tests but never opens) that shows
// exactly one name (one valid row: the game's monster[k], the arrows' rule) takes the battle box (idealborder) as that
// row's rect. It stays the same item, only bigger: the core's press, light, sound, drag-off (out of the box grown by
// TOUCH_GROW lets go) and release are the row's own. Two or three names keep a row each; a fight with several enemies
// goes whole-box once one is left. A box that doesn't hold the row (unread or empty) leaves the row's own rect. Every
// view that reads the menu through take2 (btReadCh's callers) and the look's read (btLookMenu: Original's twin). Keys
// unchanged; both reads run only with the stylus on.
static BJ_MCODE void bjOneTarget(Runner* runner, TouchMenu* m, int32_t slot) {
    uint32_t v = m->valid;
    if (slot != 1 || v == 0u || (v & (v - 1u)) != 0u) return;
    VMContext* ctx = runner->vmContext;
    TouchRect box = {(int16_t) btGet(ctx, G_IDEALBORDER, 0, 0), (int16_t) btGet(ctx, G_IDEALBORDER, 2, 0),
                     (int16_t) btGet(ctx, G_IDEALBORDER, 1, 0), (int16_t) btGet(ctx, G_IDEALBORDER, 3, 0)};
    TouchRect* row = &m->item[__builtin_ctz(v)];
    if (box.x0 <= row->x0 && row->x1 <= box.x1 && box.y0 <= row->y0 && row->y1 <= box.y1) *row = box;
}
#ifdef __3DS__
#undef btFirst
#undef btSelf
#undef btInt
#undef btSlot4
#undef btSixteenths
#undef btMode
#undef btInTrackpad
#undef btDrTurnedView
#undef btLook
#undef btJumpVar
#endif

// ===[ Omega Flowey with the stylus ]===
// room_floweyx has no battle controller, so btRead_menu answers OFF
// and the core does nothing there. In Original with touch on, battlesplit's Omega unit (z_battlesplit.c's end) puts the
// fight on the bottom screen; in 3DS Mode it stays on Top (omegatop) and the Bottom is a Trackpad with no view (btDrView).
// Here the pen drives it as a battle's defence and text:
// - The SOUL (obj_vsflowey_heart while its "move" is 1, the player's turn to move it): a defence with a red SOUL, the
//   core's follow law ("draw", not teleport, because waiting for the SOUL to move is part of the decision),
//   at the heart's own speed (its Step moves 4 px a frame per held arrow), centred on its sprite's box. Menus and SOUL
//   only, as every SOUL; with Menus the defence follows nothing (soul NONE), as a battle's.
// - The buttons (obj_centeract_parent's children: the FIGHT button and the six SOULs' ACT buttons): the game lights one
//   (image_index 1: its Begin Step clears it, its Collision with the heart sets it) while the SOUL touches it and takes
//   Z on it at its next Begin Step. omegatap: with Menus and SOUL, while a button is lit and armed,
//   a new pen-down anywhere (the mapped picture or the Trackpad) is its press: one Z on the pen-down, once, however
//   the pen moves after. It replaces the short still tap that pressed it at the lift (btSoulPickTap), which a move
//   cancelled. The same stroke
//   then steers the SOUL as any other: the pen-down grabs it (a still pen holds it, the Trackpad anchored there) and
//   the Z goes with it as a text tap's (btTake: in place of the core's Z, never with a key of the player's held).
//   Armed (without this check, touch input was not accepted after the pan's ACT): a press the
//   game would take. A button's Collision with the heart lights it whether or not it is spent; each ACT's User 4
//   runs only while its con is 0 (the book's also needs type 0) and spends it (con or type 1, then con 2.1, 3 while
//   it stays up until the SOUL's sequence ends); FIGHT has neither and destroys itself. So a spent button under the
//   SOUL presses nothing and every new stroke grabs the SOUL (a Z there reaches its help text's writer). The game may
//   take the heart under a held stroke (move 0) and give it back: the stroke then steers again from its next sample,
//   the Trackpad anchored where the pen is then (no jump, no Z, nothing while it has the heart). With
//   Menus only (the keys move the SOUL) the pen-down must land inside the lit button on the mapped picture, as
//   before: the core's TAP, the stroke dead until the lift. A pen-down with no button lit grabs the SOUL, and a drag
//   onto a button presses nothing. Not with a key of the player's held (the core's abandon). Flowey's end choice
//   (SPARE/MERCY) is another room and another reader (btReadCh's).
// - The talk (OBJ_WRITER's text) while no heart moves: a pen-down is what the writer takes, as on the story screens
//   (btStoryKey: Z at a typed page, X and Z while it types, nothing at a choice).
// The same calls, other targets: take2 calls btReadOm in place of btReadT and btSoulOm in place of btRead_soul2, and
// btTapTakeU btStoryKeyOm in place of btStoryKey. take2's code still moves (8 B longer in late text): GCC built it
// knowing the old callees, which it cannot know of these. Each wrapper makes the old call itself, first
// (btReadT) or in every other room (the other two). The objects are found once per data file into BtLive's appended
// fields. Code and constants are a new AAC input (.aacout.text.btomega, text only: the constants share the code's
// section as BT_TEXTRO's do, since readonly inputs are linked in late text), appended after the reclaim block
// (aacout.cmake).
#if defined(ENABLE_WAD16) // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __arm__
#define BT_CODEOM __attribute__((noinline, noipa, used, section(".aacout.text.btomega")))
#define BT_ROOM __attribute__((section(".aacout.text.btomega,\"ax\",%progbits @")))
#else
#define BT_CODEOM __attribute__((noinline, noipa, used))
#define BT_ROOM // host tests: plain .rodata
#endif
#else
#define BT_CODEOM __attribute__((noinline, noipa, used))
#define BT_ROOM
#endif
#define BT_OM_HEART 13 // offsets in btOmNames
#define BT_OM_BUTTON (BT_OM_HEART + 19)
#define BT_OM_MOVE (BT_OM_BUTTON + 21)
#define BT_OM_CON (BT_OM_MOVE + 5)
#define BT_OM_TYPE (BT_OM_CON + 4)
static const char btOmNames[] BT_ROOM = "room_floweyx\0obj_vsflowey_heart\0obj_centeract_parent\0move\0con\0type";
_Static_assert(sizeof btOmNames == BT_OM_TYPE + sizeof "type", "btOmNames' offsets");
// In Omega Flowey's room with no battle controller and its two objects found (once per data file): true.
static BT_CODEOM bool btOmRoom(Runner* runner, BtLive* L) {
    const Room* room = runner->currentRoom;
    if (L == nullptr || room == nullptr || room->name == nullptr || strcmp(room->name, btOmNames) != 0) return false;
    if (runner->instancesByObject == nullptr || btFirst(runner, bt.names->obj[O_BC]) != nullptr) return false;
    DataWin* dw = runner->dataWin;
    if (L->omData != dw) {
        L->omData = dw;
        L->omHeart = L->omButton = -1;
        for (uint32_t i = 0; dw->objt.count > i && 0x7fffu > i; i++) {
            const char* n = dw->objt.objects[i].name;
            if (n == nullptr) continue;
            if (strcmp(n, btOmNames + BT_OM_HEART) == 0) L->omHeart = (int16_t) i;
            if (strcmp(n, btOmNames + BT_OM_BUTTON) == 0) L->omButton = (int16_t) i;
        }
    }
    return L->omHeart >= 0 && L->omButton >= 0;
}
// An instance's variable named at btOmNames + name, as a whole number; 0 when it has none.
static BT_CODEOM int32_t btOmSelf(Runner* runner, Instance* h, int32_t name) {
    VMContext* ctx = runner->vmContext;
    ptrdiff_t at = shgeti(ctx->varNameMap, (char*) (btOmNames + name));
    return 0 > at ? 0 : btInt(btSlot4(&h->selfVars, ctx->varNameMap[at].value), 0, false);
}
// The heart while the player moves it ("move" 1), or nullptr.
static BT_CODEOM Instance* btOmHeart(Runner* runner, BtLive* L) {
    Instance* h = btFirst(runner, L->omHeart);
    if (h == nullptr || h->objectIndex != L->omHeart) return nullptr;
    return btOmSelf(runner, h, BT_OM_MOVE) != 1 ? nullptr : h;
}
// An instance's sprite box in room px (as the game draws it: origin, size, scale); false without a sprite.
static BT_CODEOM bool btOmBox(Runner* runner, const Instance* h, float* box) {
    DataWin* dw = runner->dataWin;
    if (0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count) return false;
    const Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    float x0 = h->x - (float) sp->originX * h->imageXscale, x1 = x0 + (float) sp->width * h->imageXscale;
    float y0 = h->y - (float) sp->originY * h->imageYscale, y1 = y0 + (float) sp->height * h->imageYscale;
    box[0] = x0 < x1 ? x0 : x1;
    box[1] = y0 < y1 ? y0 : y1;
    box[2] = x0 < x1 ? x1 : x0;
    box[3] = y0 < y1 ? y1 : y0;
    return true;
}

#if defined(__3DS__) && defined(ENABLE_WAD16)
static bool btSoulPickLegacyBox(Runner* runner, const Instance* button, float* box);
#define btLegacyTargetBox btSoulPickLegacyBox
#else
#define btLegacyTargetBox btOmBox
#endif

// A lit button under the mapped pen (Menus only), or anywhere in the scene (Menus and SOUL); armed: only one whose
// User 4 would run on a Z (con and type 0, the section's head).
static BT_CODEOM bool btOmButtonAt(Runner* runner, const BtLive* L, bool anywhere, bool armed) {
    float x = 0.0f, y = 0.0f;
    if (!anywhere) {
        CtrBottomView v;
        if (!CtrLayout_bottomView(runner, &v)) return false;
        const TouchPen* p = &L->pen;
        int32_t i = p->wait ? 1 : 0;
        x = v.roomX0 + ((float) p->x[i] + 0.5f) * v.roomPerPx;
        y = v.roomY0 + ((float) p->y[i] + 0.5f) * v.roomPerPx;
    }
    Instance** list = runner->instancesByObject[L->omButton]; // its children too
    for (ptrdiff_t k = 0; arrlen(list) > k; k++) {
        Instance* b = list[k];
        float box[4];
        if (b->destroyed || !b->active || (int32_t) b->imageIndex != 1) continue;
        if (armed && (btOmSelf(runner, b, BT_OM_CON) != 0 || btOmSelf(runner, b, BT_OM_TYPE) != 0)) continue;
        if (anywhere || (btLegacyTargetBox(runner, b, box) && x >= box[0] && box[2] > x && y >= box[1] && box[3] > y))
            return true;
    }
    return false;
}
// take2's menu read: btReadT, then Omega's defence, and a lit button's press on a pen-down (omegatap). take2 and the
// Trackpad's view (btDrView) both read it before the core's step, so a pen-down queues the same one Z for both.
static BT_CODEOM void btReadOm(Runner* runner, TouchMenu* m, int32_t* slot) {
    btReadT(runner, m, slot);
    BtLive* L = bt.live;
    if (m->ctx != TOUCH_CTX_OFF || !btOmRoom(runner, L) || btOmHeart(runner, L) == nullptr) return;
    m->ctx = TOUCH_CTX_DEFENCE;
    const TouchPen* p = &L->pen;
    TouchState* s = &L->s;
    bool anywhere = btMode() == CTR_BATTLETOUCH_MENUS_SOUL;
    if (anywhere && p->pen && s->pen && s->mode == TOUCH_DEAD && s->ctx == TOUCH_CTX_DEFENCE) {
        // The defence this stroke went down in let it go while the game had the heart: a new SOUL kind, so the core
        // reads the pen from the next take; btDrView found no stroke to hold, so the Trackpad anchors on this sample.
        s->mode = TOUCH_FOLLOW;
        s->soul = 0xff;
        // This is still the same stroke: a physical arrow owns its axis until the pen lifts.
        s->face = 0;
        s->lineKey = false;
        return;
    }
    if (!p->pen || s->pen || s->mode != TOUCH_IDLE || (L->ePrev & TOUCH_KEY_ABANDON) != 0u) return;
    if (!btOmButtonAt(runner, L, anywhere, anywhere)) return;
    if (!anywhere) {
        m->ctx = TOUCH_CTX_TAP;
        return;
    }
    // The defence's own pen-down grabs the SOUL. Like the core's TAP, the ACT press yields even to a
    // physical tap completed between samples, which has a pressed edge but is not held.
    if ((btRawPressed & TOUCH_KEY_ABANDON) != 0u) return;
    L->tap = 1;
    L->tapKey = TOUCH_KEY_Z;
    L->tapZone = false;
}
// take2's SOUL read: Omega's heart in its room (red, 4 px a frame), else btRead_soul2.
static BT_CODEOM void btSoulOm(Runner* runner, TouchMenu* m) {
    BtLive* L = bt.live;
    if (!btOmRoom(runner, L)) {
        btRead_soul2(runner, m);
        return;
    }
    Instance* h = btOmHeart(runner, L);
    float box[4];
    if (h == nullptr || !btOmBox(runner, h, box)) return;
    m->soul = TOUCH_SOUL_RED;
    m->soulX = (int32_t) ((box[0] + box[2]) * 8.0f); // the centre, times 16
    m->soulY = (int32_t) ((box[1] + box[3]) * 8.0f);
    m->soulStep = 4 * 16;
}
// The same writer key decision for a story pen-down and a tap released while the SOUL can move.
static BT_CODEOM uint32_t btOmWriterKey(Runner* runner) {
    Instance** w = runner->instancesByObject[bt.names->obj[O_WRITER]]; // its children too
    uint32_t key = 0u;
    for (ptrdiff_t k = arrlen(w); k-- > 0;) {
        if (w[k]->destroyed || !w[k]->active) continue;
        int32_t h = btInt(btSlot4(&w[k]->selfVars, bt.names->id[S_HALT]), -1, false);
        if (h == 5) return 0u; // a writer's choice: the game's own keys
        if (h == 1 || h == 2 || h == 4) key = TOUCH_KEY_Z; // a typed page: the next, or the end
    }
    if (key == 0u && btTyping(runner)) key = TOUCH_KEY_X | TOUCH_KEY_Z; // typing: the page at once
    return key;
}
// btTapTakeU's pen-down key: Omega's talk while no heart moves, else btStoryKey.
static BT_CODEOM uint32_t btStoryKeyOm(Runner* runner, uint32_t physical) {
    BtLive* L = bt.live;
    if (!btOmRoom(runner, L)) return btStoryKey(runner, physical);
    if (btOmHeart(runner, L) != nullptr) return 0u;
    return btOmWriterKey(runner);
}

// ===[ The choice screens with the stylus (btchoice) ]===
// On the two-button choice screens the pen drags the heart onto a button, lifts, and the next tap
// inside that lit button confirms (one Z). The heart travels at its own speed, because waiting for it to move is
// part of the decision. The game has one such kind: two button objects (one object, named in btChNames) with a
// moving heart (the other), made by Asgore's ending (FIGHT, MERCY; the battle room, its battle controller still
// alive) and Flowey's end choice (FIGHT, MERCY; Flowey's last room, no battle controller). The heart's Step moves it
// global.sp a frame per held arrow; a button's Collision with it sets `on`, its Step shows image_index 1 while `on`
// lasts and takes Z then as the choice. So, while that heart moves (movement 1) and a button is alive, wherever the
// room:
// - the screen is a defence with a red SOUL, the heart's box centre, step global.sp: a pen-down grabs it and the
//   core holds the arrows toward the pen (Menus and SOUL only, as every SOUL; with Menus it follows nothing);
// - a pen-down inside a lit button (image_index 1) is the core's TAP: one Z, the stroke dead until the lift, the heart
//   not moved. The game takes that Z on the lit button. A tap on an unlit one grabs the heart, as anywhere else;
//   so does a tap on a lit one while a key of the player's is held (pressed now, or held at the last take).
// Every key works as before (the core's abandon: a key of the player's held lets the stroke go). Not the dates (their
// heart roams the picture, no buttons) nor the rooms with that heart and no button (the first Flowey's).
// The same calls, other targets: take2 calls btReadCh in place of btReadOm and btSoulCh in place of btSoulOm; each makes
// the old call first (btReadCh) or whenever no choice screen is up (btSoulCh). The objects are found once per data file
// into BtLive's appended fields. Placed per model (ctr_place.h, late-order.json per_model): code in the AAC text
// slot on UNDERTALE Old and appended late text on New; its names in the AAC rodata slot on both models.
#include "ctr_place.h"
#define BT_CODECH __attribute__((noinline, noipa, used)) UT_COLD_TEXT(btchoice)
#define BT_CH_BUTTON 14 // offset in btChNames
static const char btChNames[] UT_COLD_RODATA(btchoice) = "obj_fakeheart\0obj_anybt";
_Static_assert(sizeof btChNames == BT_CH_BUTTON + 10, "btChNames' offsets"); // the button object's 9 + NUL
// The choice screen's heart: the fakeheart while it moves (movement 1) and a button is alive; else nullptr.
static BT_CODECH Instance* btChHeart(Runner* runner, BtLive* L) {
    if (L == nullptr || runner->instancesByObject == nullptr) return nullptr;
    DataWin* dw = runner->dataWin;
    if (L->chData != dw) {
        L->chData = dw;
        L->chHeart = L->chButton = -1;
        for (uint32_t i = 0; dw->objt.count > i && 0x7fffu > i; i++) {
            const char* n = dw->objt.objects[i].name;
            if (n == nullptr) continue;
            if (strcmp(n, btChNames) == 0) L->chHeart = (int16_t) i;
            if (strcmp(n, btChNames + BT_CH_BUTTON) == 0) L->chButton = (int16_t) i;
        }
    }
    if (0 > L->chHeart || 0 > L->chButton || btFirst(runner, L->chButton) == nullptr) return nullptr;
    Instance* h = btFirst(runner, L->chHeart);
    if (h == nullptr || h->objectIndex != L->chHeart) return nullptr;
    return btInt(btSlot4(&h->selfVars, bt.names->id[S_MOVEMENT]), 0, false) == 1 ? h : nullptr;
}
// Read the choice screen's live SOUL even without a Bottom view. Only a visible button takes a direct tap.
static BT_CODECH void btReadCh(Runner* runner, TouchMenu* m, int32_t* slot) {
    btReadOm(runner, m, slot);
    bjOneTarget(runner, m, *slot); // a one-name target list's row is the whole box
    BtLive* L = bt.live;
    CtrBottomView v;
    if (btChHeart(runner, L) == nullptr) return;
    *m = (TouchMenu) {0};
    *slot = -1;
    m->ctx = TOUCH_CTX_DEFENCE;
    const TouchPen* p = &L->pen;
    // A key of the player's held since the last take: no TAP (the core abandons on a fresh press only).
    // The pen-down then grabs the heart, as anywhere else.
    if (!p->pen || (L->ePrev & TOUCH_KEY_ABANDON) != 0u || !CtrLayout_bottomView(runner, &v)) return;
    // The pen-down's place as take2 maps it (the sample Touch_pen chose).
    int32_t i = p->wait ? 1 : 0;
    float x = v.roomX0 + ((float) p->x[i] + 0.5f) * v.roomPerPx, y = v.roomY0 + ((float) p->y[i] + 0.5f) * v.roomPerPx;
    Instance** list = runner->instancesByObject[L->chButton];
    for (ptrdiff_t k = 0; arrlen(list) > k; k++) {
        const Instance* b = list[k];
        float box[4];
        if (b->destroyed || !b->active || (int32_t) b->imageIndex != 1 || !btLegacyTargetBox(runner, b, box)) continue;
        if (x >= box[0] && box[2] > x && y >= box[1] && box[3] > y) {
            m->ctx = TOUCH_CTX_TAP;
            return;
        }
    }
}
// take2's SOUL read: the choice screen's heart (red, global.sp a frame), else btSoulOm.
static BT_CODECH void btSoulCh(Runner* runner, TouchMenu* m) {
    Instance* h = btChHeart(runner, bt.live);
    if (h == nullptr) {
        btSoulOm(runner, m);
        return;
    }
    float box[4];
    if (!btOmBox(runner, h, box)) return;
    const RValue* sp = btSlot4(&runner->vmContext->globalScopeInstance->selfVars, bt.names->id[G_SP]);
    m->soul = TOUCH_SOUL_RED;
    m->soulX = (int32_t) ((box[0] + box[2]) * 8.0f); // the centre, times 16
    m->soulY = (int32_t) ((box[1] + box[3]) * 8.0f);
    m->soulStep = sp != nullptr && sp->type == RVALUE_REAL ? (int32_t) (sp->real * 16.0 + 0.5) : btInt(sp, 0, false) * 16;
}

// ===[ The stylus scheme: drag-to-move (Trackpad) and the yellow tap ]===
// Drag-to-move (Trackpad) is the only scheme wherever the stylus steers the SOUL, Original and 3DS Mode alike:
// the pen's stroke moves the SOUL from where it is, and the SOUL does not jump to the pen.
// Hold-to-follow (Follow), the other scheme, is deprecated, because Trackpad feels better in every fight.
// A saved choice of Follow is still read, as described here:
// - stylus_scheme in settings.ini (and --ini, this run only): 1 is Trackpad; a saved 0 (Follow) loads as Trackpad with
//   one log line and is written back as 1 at the next settings save. Drag-to-move in a defence with a
//   bottom view (Split's box below, or the game on the bottom screen) is the relative touchpad's law at the picture's
//   own scale (the view's roomPerPx: one bottom px of pen moves the SOUL's target one bottom px of the picture). The
//   pen-down anywhere stands for the SOUL's centre, and the stroke steers it from there. The corner slides at the
//   arena's limits;
//   green's corner rides the SOUL (a stick around the pen-down). Purple (P2): x bounded by the web,
//   y kept on the web (a still pen keeps its thread outside the pet climb) and held within
//   half a spacing of the end threads (nothing banked); the stroke's length picks the thread, one press at a time.
//   Without a bottom view (Asriel and the Lost Souls in Original): btPad's own map at BT_PAD_GAIN.
//   The corner is set when the core's stroke starts following (the pen-down, a text tap or a skip-zone stroke
//   handed to the SOUL, a defence begun under a held pen, a new green-or-not kind, on or off the web), so a stroke
//   steers from where the SOUL is when it takes over.
// Yellow Trackpad shoots once on pen-down and keeps moving on the same stroke. The stylus Z holds for one take and
// physical Z edges keep priority. The game decides whether its cooldown permits a shot.
// Menus, text taps and the skip zone keep the pen's real place: btView's map (btMenuFix) runs once a frame as
// before, through Battletouch_menus. The core and the game are unchanged: held arrows at the game's speed, its walls,
// the button arrows' lock, every SOUL's own rule (blue's jump reads the pad's target).
// The view call (Battletouch_view) names btDrView. The settings read and save name Battletouch_dragLoad
// and Battletouch_dragSave, which call the hinge rows first; other --ini lines go to Battletouch_hintOverride0.
#define BT_CODEDR __attribute__((noinline, noipa, used)) UT_COLD_TEXT(btdrag)
#define BT_RODR UT_COLD_TEXT_CONST(btdrag)
#define BT_TAP_FRAMES 9 // 300 ms at 30 fps
#define BT_TAP_PX 10    // bottom px, each axis
enum { BT_DR_FOLLOW, BT_DR_TRACKPAD };
enum { BT_TAP_NONE, BT_TAP_TRACKPAD };
enum { BT_TAP_CUT, BT_TAP_READY };
// The saved setting's value plus one (0 means absent), and the next save's value for a legacy setting migration.
typedef struct {
    CtrBottomView relative; // the defence view passed to take2, with zero scale when there is no drag
    int32_t line0, lineSpace;
    char* settingsLines;
    size_t settingsLength;
    int8_t file, chosen;
    // ghost_soul (ghostopt): plus one (0: none) from the file, from --ini (this run only) and from the
    // menu (until a save writes it). Off (1) hides the trackpad's ghost; no value is On.
    int8_t ghost, ghostGiven, ghostChosen;
    // menu_tap_hold (taptoggle): plus one (0: none) from the file and from --ini (this run only); said: the value in
    // effect plus one that the log last named (0: none yet).
    int8_t tapHold, tapHoldGiven, tapHoldSaid;
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
    uint32_t tapStart;
    uint16_t excursion;
    int16_t x0, y0;
    uint8_t tap, tapResult, trackpadResult;
#endif
    uint8_t web;
    uint8_t shot;   // the keys the last take's pen-down pressed (Z, and X on typing text), 0 none
    uint8_t hybrid; // this take's trigger remap (BT_FIRE_*)
    bool fire, settingsReadFailed;
    uint32_t tutorialHeld; // triggers already down at tutorial admission; keep their normal mapping until release
} BtDr;
#ifdef __3DS__
static BtDr btDr __attribute__((section(".bss_btdrag_late,\"aw\",%nobits @")));
// The file's statics by their assembler names (z_battletouch.c's call graph keeps its edges). Only names GCC keeps
// whole in the built object: btFirst and btSelf exist only as clones (btFirst.isra.0, btSelf.constprop.0, their
// arguments changed), so this unit has its own copies of those two (below), reading btInt by name.
int32_t btDrMode(void) __asm__("btMode");
void btDrMenu(Runner* runner, TouchMenu* m, int32_t* slot) __asm__("btRead_menu");
int32_t btDrSelfX(Instance* inst, int32_t k, int32_t fallback) __asm__("btSelfX");
int32_t btDrInt(const RValue* v, int32_t fallback, int32_t twice) __asm__("btInt");
void btDrSoul2(Runner* runner, TouchMenu* m) __asm__("btRead_soul2");
// btFirst's copy: the first live instance of an object, or nullptr. (Its own names: test_battletouch.py's state
// controls find btFirst's lines by their text.)
static BT_CODEDR Instance* btDrFirst(Runner* runner, int32_t obj) {
    Instance*** byObject = runner->instancesByObject;
    if (byObject == nullptr) return nullptr;
    Instance** all = byObject[obj];
    for (ptrdiff_t i = 0; arrlen(all) > i; i++) {
        if (!all[i]->destroyed && all[i]->active) return all[i];
    }
    return nullptr;
}
// btSelf's copy (the engine header's slot lookup inlined, as btSelf has it).
static BT_CODEDR __attribute__((flatten)) int32_t btDrSelf(Instance* inst, int32_t k, int32_t fallback) {
    return btDrInt(IntRValueHashMap_findSlot(&inst->selfVars, bt.names->id[k]), fallback, false);
}
#else
static BtDr btDr;
#define btDrMode btMode
#define btDrFirst btFirst
#define btDrMenu btRead_menu
#define btDrSelf btSelf
#define btDrSelfX btSelfX
#define btDrSoul2 btRead_soul2
#define btDrInt btInt
#endif

static BT_CODEDR uint32_t btDrTurnedView(Runner* runner, CtrBottomView* out) {
    if (btDr.relative.roomPerPx > 0.0f) {
        *out = btDr.relative;
        return 3;
    }
    return CtrLayout_bottomView(runner, out) ? 1 : 0;
}

#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
static const char btDrInterrupted[] BT_RODR = "interrupted";
static const char btDrTrackpadLog[] BT_RODR =
    "[yellow] down=%lu end=%lu frames=%lu max_px=%u fired=%d why=%s\n";
static const char btDrPenDown[] BT_RODR = "pen-down";
#endif

static uint8_t btDrHybrid(Runner* runner);
enum { BT_FIRE_NO_REMAP, BT_FIRE_NORMAL_REMAP, BT_FIRE_TUTORIAL_REMAP };
#ifdef __3DS__
#define BT_GHOST_BSS __attribute__((section(".bss_btdrag_late,\"aw\",%nobits @")))
#define BT_GHOST_CODE __attribute__((noinline, noipa, used)) UT_COLD_TEXT(btdrag)
#else
#define BT_GHOST_BSS
#define BT_GHOST_CODE __attribute__((noinline, noipa, used))
#endif
const Instance* CtrBattletouch_ghostOwner BT_GHOST_BSS;
static struct {
    const Room* room;
    uint32_t id;
    float x, y;
    float launch;
    int16_t clutchX, clutchY;
    uint8_t gravity; // a grounded sample for the current SOUL and gravity direction
    bool penMoved, ceilingPinned;
} btGhost BT_GHOST_BSS;
static float btCeiling BT_ORIGINAL_BSS;

static BT_CODEDR CtrInputEdges btDrTake(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled,
                                       bool suppressHeld, CtrInputStats* stats) {
    const uint32_t previous = btDr.shot;
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
    uint8_t stroke = btDr.tap;
    btDr.tapResult = BT_TAP_CUT;
#endif
    btDr.fire = false;
    btDr.shot = 0;
    CtrBattletouch_ghostOwner = nullptr;
    uint8_t remap = enabled && !suppressHeld ? btDrHybrid(bt.runner) : BT_FIRE_NO_REMAP;
    const uint32_t triggers = CTR_MAP_L | CTR_MAP_R;
    uint32_t continued = held & ~down & triggers;
    if (!btDr.hybrid && remap == BT_FIRE_TUTORIAL_REMAP) btDr.tutorialHeld = continued;
    else btDr.tutorialHeld &= remap != BT_FIRE_NO_REMAP ? continued : 0u;
    btDr.hybrid = remap;
    // With the stylus on, R or L fires the yellow SOUL (the
    // game's Z) for this take, whatever the Controls page gives them, so either hand's trigger fires while the other
    // holds the stylus; the D-pad stays arrows and the confirm key keeps firing as the game's own key. L keeps the
    // Controls page's one-frame wait for an L+SELECT screenshot, as for any L mapped to a game key.
    CtrInputMap fightMap;
    if (remap != BT_FIRE_NO_REMAP) {
        fightMap = *map;
        if ((btDr.tutorialHeld & CTR_MAP_R) == 0) fightMap.keys[MAP_ROW_R] = GAME_KEY_Z;
        if ((btDr.tutorialHeld & CTR_MAP_L) == 0) fightMap.keys[MAP_ROW_L] = GAME_KEY_Z;
        map = &fightMap;
    }
    // greenswipe (z_battletouch.c's end): the green SOUL's shield on the pen's strokes, around the take.
    uint32_t CtrGreenswipe_before(uint32_t held, uint32_t* down, bool on);
    bool CtrGreenswipe_after(CtrInputEdges* e, bool on); // true: green's ghost, which needs no ordinary pen follow
    held = CtrGreenswipe_before(held, &down, enabled && !suppressHeld);
    CtrInputEdges e = Battletouch_take0(map, held, down, enabled, suppressHeld, stats);
    bool greenGhost = CtrGreenswipe_after(&e, enabled && !suppressHeld);
    const uint32_t z = TOUCH_KEY_Z;
    bool physicalPress = (btRawPressed & z) != 0;
    BtLive* L = bt.live;
    if (CtrBattletouch_ghostOwner != nullptr && !greenGhost && (!L->s.pen || L->s.mode != TOUCH_FOLLOW))
        CtrBattletouch_ghostOwner = nullptr;
    // Touch_merge coalesces a press into the stylus's old hold. Deliver its release and the new physical press.
    e.pressed |= previous & btRawPressed;
    e.released |= previous & btRawPressed;
    if (btDr.fire && !physicalPress && (L->ePrev & z) == 0) {
        // On text still typing, X goes with it, as every battle speech tap (btViewT's rule a): where the game reads B
        // there, the line finishes (a tap skips typing wherever B can).
        const uint32_t keys = z | (btTyping(bt.runner) ? TOUCH_KEY_X & ~(L->ePrev | btRawPressed) : 0u);
        // Leave a coincident physical release intact. sendInput delivers it before the new press.
        e.held |= keys;
        e.pressed |= keys;
        L->tPrev |= keys;
        btDr.shot = (uint8_t) keys;
    }
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
    if (btDr.tap == BT_TAP_TRACKPAD && stroke != BT_TAP_TRACKPAD)
        btDr.trackpadResult = btDr.shot != 0 ? BT_TAP_READY : BT_TAP_CUT;
    if (btDr.tapResult == BT_TAP_CUT && (L == nullptr || !L->pen.pen || !L->s.pen || L->s.mode != TOUCH_FOLLOW))
        btDr.tap = BT_TAP_NONE;
    if (stroke != BT_TAP_NONE && btDr.tap == BT_TAP_NONE && bt.runner != nullptr) {
        uint32_t frame = (uint32_t) bt.runner->frameCount;
        bool fired = btDr.trackpadResult == BT_TAP_READY;
        logInfo(btDrTrackpadLog, (unsigned long) btDr.tapStart, (unsigned long) frame,
                (unsigned long) (frame - btDr.tapStart), (unsigned) btDr.excursion,
                (int) fired, fired ? btDrPenDown : btDrInterrupted);
    }
#endif
    return e;
}

// The gallery polls before this frame's input take. Cancel a pending L or R tap if the triggers belonged to the
// previous yellow take (even if the turn has ended), and refuse a new tap if the current turn is about to fire with them.
#if defined(CTRPORT_GREENSWIPE_TEST) || !defined(__3DS__) // the gallery's builds and the host tests
bool CtrBattletouch_yellowFire(void);
BT_CODEDR bool CtrBattletouch_yellowFire(void) {
    return btDr.hybrid != BT_FIRE_NO_REMAP || btDrHybrid(bt.runner) != BT_FIRE_NO_REMAP;
}
#endif

// The legacy setting migration and the 3DS Options menu.
#ifdef __3DS__
#define BT_FG_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_followgone")))
#define BT_FG_RO __attribute__((section(".rodata_followgone")))
#else
#define BT_FG_CODE
#define BT_FG_RO
#endif

static BT_GHOST_CODE bool btInTrackpad(void) {
    return bt.live->padDown;
}

// ghostopt: the 3DS Options page's Ghost SOUL row. Off hides the translucent ghost of every SOUL
// (CtrBattletouch_ghostSprite, CtrGreenswipe_ghost) and the page picture's; the input, the ghost's place and the
// Bottom's full-opacity pen SOUL are the same either way. A picture setting: it takes effect at once, in a fight too.
bool CtrBattletouch_ghostShown(void);
BT_GHOST_CODE bool CtrBattletouch_ghostShown(void) {
    int8_t v = btDr.ghostChosen != 0 ? btDr.ghostChosen : btDr.ghostGiven != 0 ? btDr.ghostGiven : btDr.ghost;
    return v != 1;
}

void CtrBattletouch_setGhostShown(bool shown);
BT_GHOST_CODE void CtrBattletouch_setGhostShown(bool shown) {
    btDr.ghostChosen = (int8_t) (shown ? 2 : 1);
}

// menu_tap_hold = 1 keeps the auxiliary Bottom's picture throughout a battle menu tap, 0 holds only the
// target-confirm frame. --ini's value wins over the file's for the run.
static BT_GHOST_CODE bool btTapHoldOn(void) {
    return (btDr.tapHoldGiven != 0 ? btDr.tapHoldGiven : btDr.tapHold) == 2;
}

// A stylus confirm shows the new page immediately. Its Step retires the old flavour/rows writers (halt = 3), but
// their Begin Step has already run, so they would otherwise draw over the new page once more.
// Split skips their Draw, which also skips their random calls. Original's twin never
// skips a Draw: their Draw runs as usual and only its ink on the twin's lower layer is left out (ctr_renderer.c's
// originalTwinText wrappers ask CtrBattletouch_tapMaskWriter), and only once the game took the confirm (left the
// buttons), so the Top, the game's state and its RNG are PC's. Original with the game on the Bottom (its picture is
// the stock game's) and the full-hold setting keep the hold; under the full hold the twin's target rows draw natively.
// The confirm's take (before its Step) snapshots the writers; cold/ctr_midfight.c's after-Step hides (Split) or masks
// (the twin) the snapshot's visible ones the Step retired (tapDrawBegin, never on a borrowed frame); z_utorder.c's
// drawGUI wrap, right after that frame's Draw, shows them again, ends the mask and drops the snapshot (tapDrawEnd).
// A paused frame has no Step and no Draw: the next take drops its snapshot unused.
typedef struct CtrBattletouchTapDraw {
    const Room* room;
    uint32_t controller;
    uint32_t targetPage; // zero for button confirms, otherwise the target list's doubled menu number
    size_t count;  // the snapshot's ids
    size_t hidden; // ids[0, hidden): the ones tapDrawBegin hid, shown again by tapDrawEnd
    uint32_t ids[];
} CtrBattletouchTapDraw;
static CtrBattletouchTapDraw* btTapDraw BT_GHOST_BSS;
static const char btTapAllocFailed[] BT_RODR =
    "Tap fallback UNEXPECTED: writer snapshot allocation failed; holding the Bottom confirm frame\n";
static const char btTapTargetAllocFailed[] BT_RODR =
    "Tap fallback UNEXPECTED: target writer snapshot allocation failed; drawing the native confirm frame\n";

// Snapshot only writers that could be retired by this Step. Return true only when allocation failed;
// no snapshot is needed when there aren't any eligible writers.
static BT_GHOST_CODE bool btTapDrawPrepare(Runner* runner, uint32_t targetPage) {
    if (btDrMode() == CTR_BATTLETOUCH_OFF || runner->pendingRoom != -1 || bt.names == nullptr || !bt.names->named ||
        runner->instancesByObject == nullptr) return false;
    const Instance* controller = btDrFirst(runner, bt.names->obj[O_BC]);
    if (controller == nullptr) return false;
    Instance** writers = runner->instancesByObject[bt.names->obj[O_WRITER]];
    ptrdiff_t count = arrlen(writers);
    CtrBattletouchTapDraw* tap = nullptr;
    for (ptrdiff_t i = 0; count > i; i++) {
        Instance* w = writers[i];
        if (w->destroyed || !w->active || btDrSelf(w, S_HALT, -1) == 3) continue;
        if (tap == nullptr) {
            tap = malloc(sizeof(*tap) + (size_t) count * sizeof(tap->ids[0]));
            if (tap == nullptr) {
                logWarn(targetPage != 0 ? btTapTargetAllocFailed : btTapAllocFailed);
                return true;
            }
            tap->room = runner->currentRoom;
            tap->controller = controller->instanceId;
            tap->targetPage = targetPage;
            tap->count = tap->hidden = 0;
        }
        tap->ids[tap->count++] = w->instanceId;
    }
    btTapDraw = tap;
    return false;
}

static BT_GHOST_CODE void btTapTargetPrepare(Runner* runner, uint32_t page) {
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL ||
        (CtrLayout_originalTwin(runner->renderer) && !btTapHoldOn()))
        btTapDrawPrepare(runner, page);
}

// G092 ACT choices -> FIGHT: the lift's native cancel creates the ACT target writer but draws the outgoing ACT
// choices one last time. Keep only the outgoing box ink on that frame (the FIGHT button already lights via
// btSwitchLook). Use the existing auxiliary Bottom hold for at most the next two cancels, and only if the clean
// lift's Bottom picture actually reached a swap. The native FIGHT Step/Draw already supplies both name and gauge.
// Mask only retired box ink on confirm. Never change writer visibility, execute a different Draw, or change a key.
// Split and Original's twin alike (instmenu168): the twin's ink is masked on its lower layer (ctr_renderer.c's
// originalTwinText), and the hold binds the Bottom target the twin's present actually returned that frame.
enum { BT_PASS_NONE, BT_PASS_LIFT, BT_PASS_KEEP, BT_PASS_CONFIRM };
static struct {
    const Room* room;
    uint32_t controller, from;
    uint8_t phase;
    bool oldInk, newInkMasked;
} btTapPass BT_GHOST_BSS;
bool CtrBattletouch_tapBoxMask BT_GHOST_BSS;

static BT_GHOST_CODE int32_t btTapPage(Runner* runner) {
    return btInt(btGlobal(runner->vmContext, G_BMENUNO), -2, true);
}

static BT_GHOST_CODE bool btTapPassLive(Runner* runner) {
    if (runner->pendingRoom != -1 || runner->shouldExit || runner->currentRoom != btTapPass.room) return false;
    const Instance* controller = btDrFirst(runner, bt.names->obj[O_BC]);
    return controller != nullptr && controller->instanceId == btTapPass.controller;
}

static BT_GHOST_CODE uint32_t btTapHoldShown(Runner* runner, bool confirm, bool hold) {
    CtrBattletouch_tapDrawEnd(runner); // a paused frame's snapshot (no Step, no Draw): nothing hidden, dropped
    bool full = btTapHoldOn();
    const TouchState* s = &bt.live->s;
    bool lift = s->mode == TOUCH_CASCADE && s->steps == 1 && s->rest && (s->id & 0xffu) == 20;
    if (!full && s->target == 0 && (lift || btTapPass.from != 0) &&
        (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL || CtrLayout_originalTwin(runner->renderer))) {
        if (btTapPass.from != 0 && btTapPassLive(runner)) {
            if (s->mode == TOUCH_CASCADE && s->steps <= 2 && btTapPage(runner) == 4) {
                if (btTapPass.oldInk && btTapPass.newInkMasked) btTapPass.phase = BT_PASS_KEEP;
                return BT_TAP_SHOW;
            }
            if (confirm && s->steps == 2 && btTapPage(runner) == 0) {
                btTapPass.from = runner->nextInstanceId;
                btTapPass.phase = BT_PASS_CONFIRM;
                return BT_TAP_SHOW;
            }
        }
        if (lift && RoomPlan_utstallGroup(runner) == 92) {
            const Instance* controller = btDrFirst(runner, bt.names->obj[O_BC]);
            if (controller != nullptr) {
                btTapPass.room = runner->currentRoom;
                btTapPass.controller = controller->instanceId;
                btTapPass.from = runner->nextInstanceId;
                btTapPass.phase = BT_PASS_LIFT;
                btTapPass.oldInk = btTapPass.newInkMasked = false;
                return BT_TAP_SHOW;
            }
        }
    }
    btTapPass.from = 0;
    if (full) return confirm || hold ? BT_TAP_HOLD : BT_TAP_SHOW;
    if (!confirm) return BT_TAP_SHOW;
    if (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL && !CtrLayout_originalTwin(runner->renderer)) return BT_TAP_HOLD;
    return btTapDrawPrepare(runner, 0) ? BT_TAP_HOLD : BT_TAP_SHOW;
}

// Called only for the box's own text (Split's box, or the ink Original's twin draws on its lower layer), with its
// native owner still current. The object list also covers writer children. The native Draw (including RNG, draw state
// and any other output) runs as usual. A snapshot (a target, or the twin's button confirm) masks only its own writers
// the Step retired; the G092 pass, which takes no snapshot, masks by birth.
BT_GHOST_CODE bool CtrBattletouch_tapMaskWriter(Runner* runner) {
    Instance* writer = runner->vmContext->currentInstance;
    if (writer == nullptr) return false;
    if (btTapDraw != nullptr) {
        for (size_t i = 0; btTapDraw->count > i; i++)
            if (writer->instanceId == btTapDraw->ids[i]) return btDrSelf(writer, S_HALT, -1) == 3;
        return false;
    }
    Instance** list = runner->instancesByObject[bt.names->obj[O_WRITER]];
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        if (writer != list[i]) continue;
        bool born = writer->instanceId >= btTapPass.from;
        bool retired = btDrSelf(list[i], S_HALT, -1) == 3;
        if (btTapPass.phase == BT_PASS_CONFIRM) return !born && retired;
        btTapPass.oldInk |= !born && retired;
        btTapPass.newInkMasked |= born;
        return born;
    }
    return false;
}

// Hide only the snapshot's IDs that are still visible and retired. ID lookup tolerates the Step deleting an instance
// or moving it to another object list.
BT_GHOST_CODE void CtrBattletouch_tapDrawBegin(Runner* runner) {
    if (btTapPass.phase != BT_PASS_NONE) {
        if (!btTapPassLive(runner)) return;
        if (btTapPass.phase == BT_PASS_KEEP) {
            // Step may have interrupted the switch. Only its expected result can use the previous picture.
            // The queue checks that picture after the lift's DMA has drained, not at input time.
            if (btTapPage(runner) == (bt.live->s.steps == 1 ? 4 : 0))
                CtrRenderer_tapHold(runner->renderer, BT_TAP_KEEP_LIFT);
            return;
        }
        const bool lift = btTapPass.phase == BT_PASS_LIFT;
        CtrBattletouch_tapBoxMask = btTapPage(runner) == (lift ? 4 : 2);
        if (lift && CtrBattletouch_tapBoxMask) CtrRenderer_tapWatchBottom(runner->renderer);
        return;
    }
    CtrBattletouchTapDraw* tap = btTapDraw;
    const bool twin = CtrLayout_originalTwin(runner->renderer);
    if (tap == nullptr || runner->pendingRoom != -1 || runner->shouldExit || runner->currentRoom != tap->room ||
        (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL && !twin)) return;
    const Instance* controller = btDrFirst(runner, bt.names->obj[O_BC]);
    if (controller == nullptr || controller->instanceId != tap->controller) return;
    if (tap->targetPage != 0) {
        // A successful FIGHT target enters the timing bar; a successful ACT target opens the choices.
        // Unlike the legacy button path, only the retiring writer's Bottom box text is skipped.
        VMContext* vm = runner->vmContext;
        int32_t fight = btGet(vm, G_MYFIGHT, -1, -1);
        CtrBattletouch_tapBoxMask = btGet(vm, G_MNFIGHT, -1, -1) == 0 &&
            (tap->targetPage == 2 ? fight == 1 : fight == 0 && btTapPage(runner) == 20);
        return;
    }
    if (twin) {
        // The twin's button confirm: every writer stays visible and draws; the retired ones' ink stays off the twin,
        // only when the game took the confirm (left the buttons). A refused one masks nothing.
        CtrBattletouch_tapBoxMask = btTapPage(runner) > 0;
        return;
    }
    for (size_t i = 0; tap->count > i; i++) {
        uint32_t id = tap->ids[i];
        Instance* w = RUNNER_INSTANCE_BY_ID(runner, id);
        if (w == nullptr || w->destroyed || !w->active || !w->visible || btDrSelf(w, S_HALT, -1) != 3) continue;
        w->visible = false;
        tap->ids[tap->hidden++] = id;
    }
}

// Right after the Draw: before state hashing, room changes or any later take see the writers.
BT_GHOST_CODE void CtrBattletouch_tapDrawEnd(Runner* runner) {
    CtrBattletouch_tapBoxMask = false;
    btTapPass.phase = BT_PASS_NONE;
    CtrBattletouchTapDraw* tap = btTapDraw;
    if (tap == nullptr) return;
    for (size_t i = 0; tap->hidden > i; i++) {
        Instance* w = RUNNER_INSTANCE_BY_ID(runner, tap->ids[i]);
        if (w != nullptr) w->visible = true;
    }
    free(tap);
    btTapDraw = nullptr;
}

#ifdef __3DS__
static const char btDrKey[] BT_RODR = "stylus_scheme";
static const char btDrModes[] BT_RODR = "rb\0ab";
static const char btDrSaveFmt[] BT_RODR = "stylus_scheme = %d\n";
static const char btDrGhostKey[] BT_RODR = "ghost_soul";
static const char btDrGhostFmt[] BT_RODR = "ghost_soul = %d\n";
static const char btDrTapKey[] BT_RODR = "menu_tap_hold";
static const char btDrTapFmt[] BT_RODR = "menu_tap_hold = %d\n";
static const char btDrTapSaid[] BT_RODR = "Stylus: menu_tap_hold = %d (%s): the auxiliary Bottom %s through a battle menu tap\n";
static const char btDrTapFrom[] BT_RODR = "--ini\0no line, the default";
static const char btDrTapHow[] BT_RODR = "holds only the confirm frame\0keeps its picture";
static const char btDrBadFmt[] BT_RODR = "Invalid stylus setting in %s: %.*s\n";
static const char btDrReadFmt[] BT_RODR = "Could not read stylus settings in %s\n";
static const char btDrWriteFmt[] BT_RODR = "Could not preserve stylus settings in %s\n";


// Expand the parser in btDrLine to retain its frozen release extent. The lab keys reuse the same parser.
// A settings line: -1 another key, -2 an invalid value, else the value.
#define BT_DR_VALUE(key, keyLength, lo, hi) \
    while (isspace((unsigned char) *line)) ++line; \
    const char* start = line; \
    while (*line != '\0' && *line != '=' && !isspace((unsigned char) *line)) ++line; \
    if (line - start != (keyLength) || memcmp(start, (key), (keyLength)) != 0) return -1; \
    while (isspace((unsigned char) *line)) ++line; \
    if (*line != '=') return -2; \
    char* end; \
    long v = strtol(++line, &end, 10); \
    if (end == line || v < (lo) || v > (hi)) return -2; \
    while (isspace((unsigned char) *end)) ++end; \
    return *end == '\0' || *end == '#' || *end == ';' ? (int32_t) v : -2

static BT_CODEDR int32_t btDrLine(const char* line) {
    BT_DR_VALUE(btDrKey, sizeof(btDrKey) - 1, BT_DR_FOLLOW, BT_DR_TRACKPAD);
}

// ghostopt: ghost_soul = 0 (Off) or 1 (On), as btDrLine reads its key.
static BT_CODEDR int32_t btDrGhostLine(const char* line) {
    BT_DR_VALUE(btDrGhostKey, sizeof(btDrGhostKey) - 1, 0, 1);
}

// taptoggle: menu_tap_hold = 0 or 1, as btDrLine reads its key.
static BT_CODEDR int32_t btDrTapHoldLine(const char* line) {
    BT_DR_VALUE(btDrTapKey, sizeof(btDrTapKey) - 1, 0, 1);
}

#undef BT_DR_VALUE

static BT_CODEDR bool btDrReserve(char** bytes, size_t* capacity, size_t needed) {
    if (needed <= *capacity) return true;
    size_t size = *capacity <= SIZE_MAX / 2 ? *capacity * 2 : needed;
    if (size < 128) size = 128;
    if (size < needed) size = needed;
    char* grown = realloc(*bytes, size);
    if (grown == nullptr) return false;
    *bytes = grown;
    *capacity = size;
    return true;
}

static BT_CODEDR bool btDrSettingsRead(FILE* f, const char* path) {
    char* line = nullptr;
    size_t capacity = 0, savedCapacity = 0;
    bool ok = true;
    for (;;) {
        size_t len = 0;
        char ch;
        while (fread(&ch, 1, 1, f) == 1) {
            ok = btDrReserve(&line, &capacity, len + 2);
            if (!ok) break;
            line[len++] = ch;
            if (ch == '\n') break;
        }
        if (!ok || len == 0) break;
        line[len] = '\0';
        int32_t v = btDrLine(line), ghost = -1, tap = -1;
        if (v == -1) {
            // ghost_soul's and menu_tap_hold's valid lines go: the save writes the value in effect (btDrSave). Invalid
            // ones stay, as ours.
            ghost = btDrGhostLine(line);
            if (ghost == -1) tap = btDrTapHoldLine(line);
            if (ghost == -1 && tap == -1) continue;
            v = ghost == -2 || tap == -2 ? -2 : ghost != -1 ? -3 : -4;
        }
        if (memchr(line, '\0', len) != nullptr) v = -2;
        if (v == -2) {
            size_t printed = len;
            if (printed > 0 && line[printed - 1] == '\n') --printed;
            if (printed > 0 && line[printed - 1] == '\r') --printed;
            logWarn(btDrBadFmt, path, (int) printed, line);
        } else if (v == -3) {
            btDr.ghost = (int8_t) (ghost + 1);
            continue;
        } else if (v == -4) {
            btDr.tapHold = (int8_t) (tap + 1);
            continue;
        } else {
            btDr.file = (int8_t) (v + 1);
            if (btDr.chosen != 0) continue; // The menu replaces older valid assignments at this save.
        }
        // Preserve the original text and order, including duplicate and invalid lines. Terminate the last line
        // so the other settings writers can append their keys.
        ok = btDrReserve(&btDr.settingsLines, &savedCapacity, btDr.settingsLength + len + 1);
        if (!ok) break;
        memcpy(btDr.settingsLines + btDr.settingsLength, line, len);
        btDr.settingsLength += len;
        if (line[len - 1] != '\n') btDr.settingsLines[btDr.settingsLength++] = '\n';
    }
    free(line);
    return ok && !ferror(f);
}

// taptoggle: name menu_tap_hold's value in effect and where it came from, once at boot and again only when it changes
// (--ini's, or a file the next read finds changed). path: the file read, unused while --ini's value holds.
// Lines logged before the log file opens are lost (z_gamedir.c's CtrLog_openFile wrap), and the loading screen reads
// the settings that early at boot (z_loadscreen.c's Loadgame_prepare): a read then says nothing and leaves the line
// to the next read, main.c's once the log is open.
#ifdef __3DS__
#define btLogOpen() (*CtrExit_logState.file != nullptr)
#endif
static BT_CODEDR void btTapHoldSay(const char* path) {
    int8_t v = btDr.tapHoldGiven != 0 ? btDr.tapHoldGiven : btDr.tapHold != 0 ? btDr.tapHold : 1;
    if (v == btDr.tapHoldSaid || !btLogOpen()) return;
    btDr.tapHoldSaid = v;
    const char* from = btDr.tapHoldGiven != 0 ? btDrTapFrom : btDr.tapHold != 0 ? path : btDrTapFrom + sizeof("--ini");
    logInfo(btDrTapSaid, (int) v - 1, from, v == 2 ? btDrTapHow + sizeof("holds only the confirm frame") : btDrTapHow);
}

// battletouch's settings read (at boot, and again before each save): the hinge rows' read, then the file's lines.
// Static, named by the alias below: a definition of the chain's public name in this file would change GCC's order of
// the first slot's functions (the wrappers that call it moved 128-336 B in the play link's check_layout).
// followgone: a saved Follow (stylus_scheme = 0, the last valid line) loads as Trackpad, says so once, and has the
// next settings save write stylus_scheme = 1 in its place (btDrSave, through btDr.chosen). The read before that save
// sees chosen set, so it neither keeps the old line nor says it again.
static const char fgRemoved[] BT_FG_RO = "Stylus: removed setting stylus_scheme = 0 (Follow) in %s loaded as Trackpad\n";
static BT_FG_CODE void btDrLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    CtrBattlesplit_hingeLoad(settings, path, caps);
    free(btDr.settingsLines);
    btDr.settingsLines = nullptr;
    btDr.settingsLength = 0;
    int8_t previous = btDr.file, previousGhost = btDr.ghost, previousTap = btDr.tapHold;
    btDr.file = btDr.ghost = btDr.tapHold = 0;
    FILE* f = fopen(path, btDrModes);
    btDr.settingsReadFailed = f == nullptr && errno != ENOENT;
    if (f != nullptr) {
        btDr.settingsReadFailed = !btDrSettingsRead(f, path);
        fclose(f);
    }
    if (btDr.settingsReadFailed) {
        btDr.file = previous;
        btDr.ghost = previousGhost;
        btDr.tapHold = previousTap;
        logWarn(btDrReadFmt, path);
    } else if (btDr.file == BT_DR_FOLLOW + 1 && btDr.chosen == 0) {
        btDr.chosen = BT_DR_TRACKPAD + 1;
        logInfo(fgRemoved, path);
    }
    btTapHoldSay(path);
}

// Save the display and hinge settings first. Append the stylus lines only after a successful read: the kept lines, a
// changed scheme, then ghost_soul as the menu or the file has it (none if neither has it), then menu_tap_hold as the
// file has it (none if it has none; never --ini's).
static BT_CODEDR void btDrSave(const CtrDisplaySettings* settings, const char* path) {
    CtrBattlesplit_hingeSave(settings, path);
    if (btDr.settingsReadFailed) {
        logWarn(btDrWriteFmt, path);
        return;
    }
    int8_t ghost = btDr.ghostChosen != 0 ? btDr.ghostChosen : btDr.ghost;
    if (btDr.settingsLength == 0 && btDr.chosen == 0 && ghost == 0 && btDr.tapHold == 0) return;
    FILE* f = fopen(path, btDrModes + 3);
    if (f == nullptr) {
        logWarn(btDrWriteFmt, path);
        return;
    }
    bool ok = btDr.settingsLength == 0 || fwrite(btDr.settingsLines, 1, btDr.settingsLength, f) == btDr.settingsLength;
    if (ok && btDr.chosen != 0) ok = fprintf(f, btDrSaveFmt, (int) btDr.chosen - 1) >= 0;
    if (ok && ghost != 0) ok = fprintf(f, btDrGhostFmt, (int) ghost - 1) >= 0;
    if (ok && btDr.tapHold != 0) ok = fprintf(f, btDrTapFmt, (int) btDr.tapHold - 1) >= 0;
    if (fclose(f) != 0 || !ok) {
        logWarn(btDrWriteFmt, path);
        return;
    }
    if (btDr.chosen != 0) {
        btDr.file = btDr.chosen;
        btDr.chosen = 0;
    }
    // The menu's choice is the player's from now on: it wins over --ini's for the rest of the run.
    if (btDr.ghostChosen != 0) btDr.ghostGiven = 0;
    btDr.ghost = ghost;
    btDr.ghostChosen = 0;
}

// battletouch's --ini call for a line not its own: ours (this run only), else the hint's. False for ours with a bad
// value, so main.c names it. Only Trackpad steers (followgone): stylus_scheme = 1 changes nothing, and a 0 says so.
// ghost_soul (ghostopt) and menu_tap_hold (taptoggle) are ours too.
bool Battletouch_hintOverride0(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
static const char fgIni[] BT_FG_RO = "--ini";
#ifdef CTRPORT_PLAY_TEST_BOOT
static const char tourTrackpadFmt[] = " tour_trackpad = %d";
#endif
static BT_FG_CODE bool btDrOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
#ifdef CTRPORT_PLAY_TEST_BOOT
    int mode;
    if (sscanf(line, tourTrackpadFmt, &mode) == 1) {
        if (mode != 1 && mode != 2) return false;
        tourTrackpadMode = (uint8_t) mode;
        btDr.ghostGiven = 2;
        logInfo("Tour Trackpad: %s (lab-relative)\n", mode == 2 ? "stroke" : "idle");
        return true;
    }
#endif
    int32_t v = btDrLine(line);
    if (v == -1) {
        int32_t ghost = btDrGhostLine(line);
        if (ghost == -1) {
            int32_t tap = btDrTapHoldLine(line);
            if (tap == -1) return Battletouch_hintOverride0(settings, line, caps);
            if (tap >= 0) {
                btDr.tapHoldGiven = (int8_t) (tap + 1);
                btTapHoldSay(nullptr);
            }
            return tap >= 0;
        }
        if (ghost >= 0) btDr.ghostGiven = (int8_t) (ghost + 1);
        return ghost >= 0;
    }
    if (0 > v) return false;
    if (v == BT_DR_FOLLOW) logInfo(fgRemoved, fgIni);
    return true;
}
__asm__(".global Battletouch_hintOverride\n.set Battletouch_hintOverride, btDrOverride\n"
        ".global Battletouch_dragLoad\n.set Battletouch_dragLoad, btDrLoad\n"
        ".global Battletouch_dragSave\n.set Battletouch_dragSave, btDrSave\n");
#endif

// The yellow SOUL (btRead_soul2's test: obj_heart, movement 1, shot 1, not confused; Muffet's purple heart absent).
static BT_CODEDR bool btDrYellow(Runner* runner, Instance* h) {
    return btDrFirst(runner, BTX->obj2[P_PURPLE]) == nullptr && btDrSelf(h, S_MOVEMENT, 0) == 1
           && btDrSelfX(h, X_SHOT, 0) == 1 && btDrSelf(h, S_CONFUSE, 0) == 0;
}

int32_t RoomPlan_utstallGroup(Runner* runner);

// FIRE belongs to the yellow SOUL's shot flag, not to the separate blue lesson or a list of fights.
static BJ_MCODE bool btDrFireFight(Runner* runner) {
    Instance* heart = btDrFirst(runner, bt.names->obj[O_HEART]);
    return heart != nullptr && btDrSelfX(heart, X_SHOT, 0) == 1;
}

// The SOUL blue now (bluehint, for btFireLearn's jump lesson): its movement 2, or 11 to 13 (Sans's turned gravity, still
// the blue SOUL), in the dodging turn. The SOUL's Step puts movement to 0 outside mnfight 2, so movement alone can lag
// the turn's end by a frame; and the menu's heart may stay drawn blue (Papyrus keeps its blue sprite), where no jump is.
static BJ_MCODE bool bjSoulBlue(Runner* runner) {
    Instance* heart = btDrFirst(runner, bt.names->obj[O_HEART]);
    uint32_t mv = heart != nullptr ? (uint32_t) btDrSelf(heart, S_MOVEMENT, 0) : 0u;
    return (mv == 2u || mv - 11u < 3u) && btGet(runner->vmContext, G_MNFIGHT, -1, -1) == 2;
}

// Hybrid fire (tap, R or confirm fires the yellow SOUL) is keyed to the SOUL itself
// (btDrYellow), so it reaches every shooter rather than depending on a fight list.
static BT_CODEDR uint8_t btDrHybrid(Runner* runner) {
    if (runner == nullptr || btDrMode() != 2 || bt.names == nullptr || !bt.names->named
        || runner->vmContext == nullptr || runner->vmContext->globalScopeInstance == nullptr
        || btGet(runner->vmContext, G_MNFIGHT, -1, -1) != 2
        COMPOSE_OR_TOUCH_WAITS(runner->keyboard)) return false;
#ifdef __3DS__
    // take2 refreshes the cached object IDs after this input routing decision.
    if (bt.names->namesFor != runner->dataWin) return false;
#endif
    BtLive* L = bt.live;
    if (L == nullptr || __atomic_load_n(&L->away, __ATOMIC_ACQUIRE)
        || __atomic_load_n(&L->apt, __ATOMIC_ACQUIRE) != L->aptSeen
        || btDrFirst(runner, bt.names->obj[O_BC]) == nullptr) return false;
    CtrBottomView view;
    if (CtrScreens_onBottom && !CtrLayout_bottomView(runner, &view)) return false;
    Instance* heart = btDrFirst(runner, bt.names->obj[O_HEART]);
    if (heart != nullptr && btDrYellow(runner, heart)) return BT_FIRE_NORMAL_REMAP;
    int32_t con = -1;
    Instance* tutorial = hsTutorialHeart(runner, &con);
    // Alarm 4 advances con3 before Normal Step's first Z check. At con5 the final Alarm advances to con6,
    // handing off to the regular SOUL, but the outgoing Step still checks raw Z after its destroy call.
    return tutorial != nullptr && (con == 5 || (con == 3 && tutorial->alarm[4] == 1))
               ? BT_FIRE_TUTORIAL_REMAP : BT_FIRE_NO_REMAP;
}

// Match take2's native UNDERTALE route, which the compiler adapter applies to its two call sites.
#ifdef CTRPORT_STEERED_SCENE_ROUTE
static void btReadScene(Runner* runner, TouchMenu* menu, int32_t* slot);
static void btSoulScene(Runner* runner, TouchMenu* menu);
static int32_t btSceneKind(const Runner* runner);
static Instance* btSceneHeart(Runner* runner, int32_t kind);
static bool btSceneFakeWalls(Runner* runner, const Instance* soul, float* loX, float* hiX, float* loY, float* hiY);
#define btDrReadScene btReadScene
#define btDrSoulScene btSoulScene
#else
#define btDrReadScene btReadCh
#define btDrSoulScene btSoulCh
#endif

// The ordinary late text on both models. The Old AAC window also has a
// physical end before the later linker gaps, even when its reserve is lowered.
static BT_GHOST_CODE Instance* btGhostScene(Runner* runner) {
    Instance* soul;
#ifdef CTRPORT_STEERED_SCENE_ROUTE
    soul = btSceneHeart(runner, btSceneKind(runner));
    if (soul != nullptr) return soul;
#endif
    soul = btChHeart(runner, bt.live);
    if (soul != nullptr) return soul;
    return btOmRoom(runner, bt.live) ? btOmHeart(runner, bt.live) : nullptr;
}

static BT_GHOST_CODE bool btGhostPenMoved(int16_t x, int16_t y, bool rebase, bool webScrolled) {
    if (rebase) {
        btGhost.clutchX = x;
        btGhost.clutchY = y;
        btGhost.penMoved = false;
    } else if (webScrolled || x != btGhost.clutchX || y != btGhost.clutchY) {
        btGhost.penMoved = true;
    }
    // While the pen is still clutched, gravity and moving walls may move the live SOUL on their own.
    return btGhost.penMoved;
}

static inline __attribute__((always_inline)) float btGhostLimit(float value, float lo, float hi) {
    return value < lo ? lo : value > hi ? hi : value;
}

static const char btGhostPurpleMid[] BT_RODR = "xmid", btGhostPurpleRange[] BT_RODR = "xlen";
static const char btPurplePetType[] BT_RODR = "ttype";

static BT_GHOST_CODE bool btPurplePet(Runner* runner, Instance* purple) {
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) btPurplePetType);
    return 0 <= at && btInt(btSlot4(&purple->selfVars, vm->varNameMap[at].value), 0, false) == 1;
}


static inline __attribute__((always_inline)) void btPadWalls(VMContext* vm, float* loX, float* hiX,
                                                              float* loY, float* hiY) {
    *loX = (float) btGet(vm, G_IDEALBORDER, 0, 0) + 4.0f;
    *hiX = (float) btGet(vm, G_IDEALBORDER, 1, 0) - 16.0f;
    *loY = (float) btGet(vm, G_IDEALBORDER, 2, 0) + 4.0f;
    *hiY = (float) btGet(vm, G_IDEALBORDER, 3, 0) - 16.0f;
}

// ghostopt: nothing blocks the ghost SOUL where nothing visible shows a wall: while the SOUL's ignore_border is
// set, the box's walls don't
// hold it (the game sets it with the box hidden: Asriel's Hyper Goner, whose own Draw keeps the SOUL in the room, and
// Sans's sleep), so neither the target nor the ghost stops at them: the room bounds them, as a steered scene's.
static const char btIgnoreBorder[] BT_RODR = "ignore_border";
static BT_GHOST_CODE bool btPadFree(Runner* runner, Instance* soul) {
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) btIgnoreBorder);
    return at >= 0 && btInt(btSlot4(&soul->selfVars, vm->varNameMap[at].value), 0, false) != 0;
}

static BT_GHOST_CODE __attribute__((flatten)) bool btPadClamp(Runner* runner, Instance* soul, bool purple,
                                                              bool scene, float* x, float* y) {
    // Bound the stroke accumulator and the visible target by the game's walls.
    float loX, hiX, loY, hiY;
    int32_t movement = scene || purple ? 1 : btDrSelf(soul, S_MOVEMENT, 0);
    if (movement != 1 && movement != 2 && (movement < 11 || movement > 13)) return false;
    if (!scene && !purple && btDrSelf(soul, S_CONFUSE, 0) != 0) return false;
    if (scene || (!purple && btPadFree(runner, soul))) {
        const Room* room = runner->currentRoom;
        if (room == nullptr || soul->spriteIndex < 0 || (uint32_t) soul->spriteIndex >= runner->dataWin->sprt.count)
            return false;
        const Sprite* sprite = &runner->dataWin->sprt.sprites[soul->spriteIndex];
        loX = loY = 0.0f;
        hiX = (float) room->width - (float) sprite->width;
        hiY = (float) room->height - (float) sprite->height;
#ifdef CTRPORT_STEERED_SCENE_ROUTE
        if (scene) btSceneFakeWalls(runner, soul, &loX, &hiX, &loY, &hiY);
#endif
        // Omega's hidden room limits are enforced by its native movement event.
        // A dark heal phase has no inner limits; even in the normal phase the
        // ghost may cross invisible walls.
    } else {
        VMContext* vm = runner->vmContext;
        btPadWalls(vm, &loX, &hiX, &loY, &hiY);
        if (purple) {
            ptrdiff_t mid = shgeti(vm->varNameMap, (char*) btGhostPurpleMid);
            ptrdiff_t span = shgeti(vm->varNameMap, (char*) btGhostPurpleRange);
            if (mid < 0 || span < 0) return false;
            const RValue* midValue = IntRValueHashMap_findSlot(&soul->selfVars, vm->varNameMap[mid].value);
            const RValue* spanValue = IntRValueHashMap_findSlot(&soul->selfVars, vm->varNameMap[span].value);
            if (midValue == nullptr || spanValue == nullptr) return false;
            float centre = btSixteenths(midValue) * (1.0f / 16.0f);
            float range = btSixteenths(spanValue) * (1.0f / 16.0f);
            loX = centre - range;
            hiX = centre + range;
        }
    }
    if (hiX < loX || (!purple && hiY < loY)) return false;
    *x = btGhostLimit(*x, loX, hiX);
    if (!purple) *y = btGhostLimit(*y, loY, hiY);
    return true;
}

static const char btCoolDudeBorder[] BT_ORIGINAL_RO = "border";

static BT_ORIGINAL_CODE bool btDrCoolDude(Runner* runner) {
    // blt_coolbus Draw selects preset 51 while Up can extend the jump and the box follows the SOUL.
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) btCoolDudeBorder);
    return at >= 0 && btInt(btSlot4(&vm->globalScopeInstance->selfVars, vm->varNameMap[at].value), 0, false) == 51
        && RoomPlan_utstallGroup(runner) == 27;
}

// webghost (Muffet): the purple ghost shows the pen's own aim (y) between the web's threads, never
// snapped to the thread it picks: the core still steps the SOUL to the nearest thread (Touch_webLine), and btDrView's
// web band bounds the aim at half a spacing past the end threads (the Original Bottom's end cut stops there too).
static BT_GHOST_CODE void btGhostAim(Runner* runner, Instance* soul, float x, float y, int32_t movement, bool rebase,
                                     bool show) {
    if (rebase || btGhost.room != runner->currentRoom || btGhost.id != soul->instanceId
        || btGhost.gravity != movement) btGhost.gravity = 0;
    if (movement == 2 || (movement >= 11 && movement <= 13)) {
        bool across = movement == 11 || movement == 13;
        bool positive = movement == 12 || movement == 13;
        float pos = across ? soul->x : soul->y;
        float* aim = across ? &x : &y;
        VMContext* vm = runner->vmContext;
        ptrdiff_t at = shgeti(vm->varNameMap, (char*) btJumpVar);
        if ((across ? soul->hspeed : soul->vspeed) == 0.0f && at >= 0
            && btInt(btSlot4(&soul->selfVars, vm->varNameMap[at].value), 0, false) == 1) {
            btGhost.launch = pos;
            btGhost.gravity = (uint8_t) movement;
        }
        // Preview the full jump from the surface the SOUL left. Until a stroke sees a landing, the wall gravity pulls
        // it to stands for that surface, or the SOUL itself where it is past that jump's top (ghostopt: the top was the
        // SOUL alone until then, so the ghost rode the falling SOUL and jumped up to the pen on its landing).
        float apex;
        if (btGhost.gravity != 0) {
            apex = btGhost.launch + (positive ? 66.3f : -66.3f);
        } else {
            float loX, hiX, loY, hiY;
            btPadWalls(vm, &loX, &hiX, &loY, &hiY);
            apex = across ? (positive ? loX : hiX) : (positive ? loY : hiY);
            apex += positive ? 66.3f : -66.3f;
            if (positive ? pos > apex : pos < apex) apex = pos;
        }
        if (positive ? *aim > apex : *aim < apex) *aim = apex;
    }
    btGhost.room = runner->currentRoom;
    btGhost.id = soul->instanceId;
    if (!show) return;
    btGhost.x = x;
    btGhost.y = y;
    CtrBattletouch_ghostOwner = soul;
}

// With 3DS Mode off the ghost has its own pen origin. The carried target less the forced moves (ux, uy:
// before the walls' clamp) is clamped on its own, and bj.rideX, bj.rideY become what the clamped target (x, y) is past
// that ghost, so the part of a carry the walls took never moves the ghost off a still pen.
static BT_ORIGINAL_CODE void bjGhostOrigin(Runner* runner, Instance* target, bool purple, bool scene,
                                           float ux, float uy, float x, float y) {
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL) return;
    float gx = ux - bj.rideX, gy = uy - bj.rideY;
    if (!btPadClamp(runner, target, purple, scene, &gx, &gy)) return;
    bj.rideX = x - gx;
    bj.rideY = y - gy;
}

static BT_ORIGINAL_CODE void btOriginalGhostAim(Runner* runner, Instance* soul, float x, float y, int32_t movement,
                                                bool rebase, bool show) {
    // With 3DS Mode off the Top ghost stays where the pen points; the forced moves
    // since the stroke began (bj.rideX, bj.rideY: the platform carry and the slam ride) move the real SOUL's target only.
    // In 3DS Mode the ghost rides them.
    if (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL)
        x -= bj.rideX, y -= bj.rideY;
    btGhostAim(runner, soul, x, y, movement, rebase, show);
    // The live blue jump can follow the growing ceiling past the ordinary predicted apex.
    if (show && movement == 2 && btDrCoolDude(runner)) btGhost.y = y;
}


static BT_GHOST_CODE void btDrJumpLead(VMContext* vm, const Instance* soul, int32_t movement,
                                       float x, float y, float* cx, float* cy) {
    // At the wall opposite gravity, let the jump key stay held until the SOUL reaches it.
    // Only the key mapping gets extra distance, so reversing from the wall has no slack.
    const float lead = (float) (TOUCH_BLUE_ABOVE / 16 + 1);
    switch (movement) {
        case 2:
            if (y < soul->y && y == (float) btGet(vm, G_IDEALBORDER, 2, 0) + 4.0f) *cy -= lead;
            break;
        case 11:
            if (x < soul->x && x == (float) btGet(vm, G_IDEALBORDER, 0, 0) + 4.0f) *cx -= lead;
            break;
        case 12:
            if (y > soul->y && y == (float) btGet(vm, G_IDEALBORDER, 3, 0) - 16.0f) *cy += lead;
            break;
        case 13:
            if (x > soul->x && x == (float) btGet(vm, G_IDEALBORDER, 1, 0) - 16.0f) *cx += lead;
            break;
    }
}

static BT_GHOST_CODE void btPadJumpLead(Runner* runner, Instance* soul, float x, float y, float* cx, float* cy) {
    btDrJumpLead(runner->vmContext, soul, btDrSelf(soul, S_MOVEMENT, 0), x, y, cx, cy);
    // The turned-gravity path needs the same key mapping as the normal blue path.
    // Keep the pad's stored corner at the physical wall.
    if (*cx != 0.0f || *cy != 0.0f) {
        const BtLive* L = bt.live;
        btDr.relative = (CtrBottomView) {L->padX0 + *cx, L->padY0 + *cy, BT_PAD_GAIN};
    }
}

#if defined(CTRPORT_M0B) || defined(CTRPORT_TOUCH_TEST)
static const char btGhostLog[] BT_RODR =
    "[trackpad-ghost] frame=%lu instance=%lu sprite=%ld target=%.3f,%.3f real=%.3f,%.3f alpha=%.3f\n";
#endif

void CtrBattletouch_ghostSprite(Renderer* renderer, int32_t sprite, int32_t subimg,
                              float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha);
BT_GHOST_CODE void CtrBattletouch_ghostSprite(Renderer* renderer, int32_t sprite, int32_t subimg,
                                             float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha) {
    Runner* runner = bt.runner;
    const Instance* soul = CtrBattletouch_ghostOwner;
    if (soul == nullptr || runner == nullptr || renderer != runner->renderer || runner->currentRoom != btGhost.room ||
        runner->vmContext->currentInstance != soul || runner->vmContext->currentEventType != EVENT_DRAW ||
        btGhost.id != soul->instanceId || sprite != soul->spriteIndex || alpha <= 0.0f || !CtrBattletouch_ghostShown())
        return;
    uint8_t locked = bt.live->s.locked;
    float dx = (locked & 1u) ? 0.0f : btGhost.x - soul->x;
    float dy = (locked & 2u) ? 0.0f : btGhost.y - soul->y;
    if (-0.125f < dx && dx < 0.125f && -0.125f < dy && dy < 0.125f) return;
    float ghostAlpha = alpha * CTR_BATTLETOUCH_AID_ALPHA;
#if defined(CTRPORT_M0B) || defined(CTRPORT_TOUCH_TEST)
    logInfo(btGhostLog, (unsigned long) runner->frameCount, (unsigned long) soul->instanceId, (long) sprite,
            (double) (x + dx), (double) (y + dy), (double) x, (double) y, (double) ghostAlpha);
#endif
    // trackpadpensoul: not the Top's SOUL, so not the pen SOUL's record of it (ctr_renderer.c): unarmed for this draw.
    const bool armed = CtrRenderer_penArmed;
    CtrRenderer_penArmed = false;
    Renderer_drawSpriteExt(renderer, sprite, subimg, x + dx, y + dy, xs, ys, angle, colour, ghostAlpha);
    CtrRenderer_penArmed = armed;
}

// greenswipe's ghost on the circle (z_battletouch.c's end), drawn under the green SOUL.
void CtrGreenswipe_ghost(Renderer* renderer, int32_t sprite, int32_t subimg, float x, float y, float xs, float ys,
                         float angle, uint32_t colour, float alpha);
BT_GHOST_CODE void CtrBattletouch_drawTrackpadSprite(Renderer* renderer, int32_t sprite, int32_t subimg,
                                                    float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha) {
    if (CtrBattletouch_ghostOwner != nullptr && bt.runner != nullptr && renderer == bt.runner->renderer &&
        bt.runner->vmContext->currentInstance == CtrBattletouch_ghostOwner) {
        CtrBattletouch_ghostSprite(renderer, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
        CtrGreenswipe_ghost(renderer, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
    }
    Renderer_drawSpriteExt(renderer, sprite, subimg, x, y, xs, ys, angle, colour, alpha);
}

// take2's view call. Keep the target reader with its clamp in ordinary late text on both models.
bool Battletouch_view1(Runner* runner, CtrBottomView* out); // btPad
static BT_ORIGINAL_CODE float btDrCeilingShift(Runner* runner, const Instance* target, float y, bool rebase) {
    float ceiling = (float) btGet(runner->vmContext, G_IDEALBORDER, 2, 0) + 4.0f;
    // Start a pinned stroke at the new ceiling so moving inward still reverses immediately.
    if (!rebase && btGhost.ceilingPinned && ceiling < btCeiling && btGhost.room == runner->currentRoom &&
        btGhost.id == target->instanceId && btDrCoolDude(runner)) {
        y += ceiling - btCeiling;
    }
    btCeiling = ceiling;
    return y;
}


static BT_ORIGINAL_CODE void btDrYellowStart(BtLive* L) {
    TouchState* s = &L->s;
    // The stroke steers from this take. The shared input merge supplies its one fire edge (a pen down always
    // fires), text up or not: as the player's A, the game's readers turn a page and shoot.
    s->pen = true;
    s->mode = TOUCH_FOLLOW;
    s->ctx = TOUCH_CTX_DEFENCE;
    s->soul = TOUCH_SOUL_YELLOW;
    s->locked = 0;
    s->face = 0;
    s->lineKey = false;
    btDr.fire = true;
}

#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
static BT_ORIGINAL_CODE void btDrYellowTrace(Runner* runner, const BtLive* L, uint8_t tap, bool start, bool held) {
    if (start) {
        tap = BT_TAP_TRACKPAD;
        const TouchPen* p = &L->pen;
        btDr.tapStart = (uint32_t) runner->frameCount;
        btDr.excursion = 0;
        btDr.x0 = (int16_t) p->x[0];
        btDr.y0 = (int16_t) p->y[0];

        btDr.tapResult = BT_TAP_READY;
    } else if (tap != BT_TAP_NONE && held) {
        const TouchPen* p = &L->pen;
        // Use the raw samples for excursion, including large flicks the steering filter holds back.
        uint32_t dx = (uint32_t) abs(p->x[0] - btDr.x0), dy = (uint32_t) abs(p->y[0] - btDr.y0);
        uint32_t excursion = dx > dy ? dx : dy;
        if (excursion > btDr.excursion) btDr.excursion = (uint16_t) excursion;
    } else if (!held) {
        tap = BT_TAP_NONE;
    }
    btDr.tap = tap;
}
#endif

// ===[ slamghost: the Trackpad target rides the game's slam (Sans) ]===
// When something other than the player moves the SOUL, the ghost SOUL is offset by that movement, so it takes a
// deliberate swipe or movement in the other direction to make the blue SOUL jump after it is
// slammed into a wall. The game flings the blue SOUL at a wall with jumpstage 0 (Sans's slams, to a new movement or
// the same one, and his corridor's push) and nothing else moves it along gravity until it lands with jumpstage 1 and no
// speed along gravity: no gravity, no jump key. Sans's body sets a slam in its Draw, after the frame's motion, so the
// move between two takes was made under the earlier take's state. The rule, every Trackpad take (bottom view or none,
// Split or Original): when the last take saw the flight and this one is still in it or has landed on the wall, the
// stroke's corner moves by the SOUL's move along the last take's flight axis, so the target (the core's and the ghost's)
// keeps its place against the SOUL. Any other take (a fall, the player's own jump, a red SOUL, a new stroke or SOUL)
// moves nothing and drops the ride: the walk along the wall, and the move before a slam's first sample, stay the pen's.
// At the landing take a held stroke's flick is measured from the pen's place at the last flight sample (BT_FALL_LANDED,
// bjFlick's window, even on that first take), so a still pen never jumps. A stroke put down in the flight has
// no buffer (bluehint: no CHANCE under the Trackpad): dragged against gravity and held through the
// landing, it jumps nothing; a flick on the ground does. Its own post-camera area (.late.text.slamghost) and statics
// (.bss_slamghost).
#ifdef __3DS__
#define BT_SLAM_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_slamghost")))
#define BT_SLAM_BSS __attribute__((section(".bss_slamghost,\"aw\",%nobits @")))
#else
#define BT_SLAM_CODE __attribute__((noinline, noipa, used))
#define BT_SLAM_BSS
#endif
static struct {
    float x, y;     // the SOUL at the last Trackpad take
    uint32_t id;    // its instance (0 none)
    int16_t px, py; // that take's pen sample (bottom px, the one take2 mapped)
    uint8_t axis;   // that take's flight axis (1 x, 2 y), 0 out of a flight
} btSlam BT_SLAM_BSS;
static BT_SLAM_CODE void btSlamRide(Runner* runner, Instance* soul, int32_t movement, bool rebase) {
    BtLive* L = bt.live;
    bjRide(runner, L, rebase); // bluejump: a platform's carry
    const TouchPen* p = &L->pen;
    int32_t i = p->wait ? 1 : 0;
    uint32_t axis = 0u, was = 0u;
    int32_t js = -1;
    if (soul != nullptr) {
        axis = movement == 11 || movement == 13 ? 1u : movement == 2 || movement == 12 ? 2u : 0u;
        VMContext* vm = runner->vmContext;
        ptrdiff_t at = shgeti(vm->varNameMap, (char*) btJumpVar);
        // btDrSelf's form: the header's slot lookup inlined (flatten), btInt by its assembler name (no new call-graph
        // edge to the file's statics, so GCC compiles every other function as before).
        if (axis != 0u && 0 <= at) js = btDrInt(IntRValueHashMap_findSlot(&soul->selfVars, vm->varNameMap[at].value), -1, false);
        if (!rebase && soul->instanceId == btSlam.id) was = btSlam.axis;
    }
    bool landed = js == 1 && (axis == 1u ? soul->hspeed : soul->vspeed) == 0.0f;
    if (js == 0 || landed) {
        if (was & 1u) L->padX0 += soul->x - btSlam.x, bj.rideX += soul->x - btSlam.x;
        if (was & 2u) L->padY0 += soul->y - btSlam.y, bj.rideY += soul->y - btSlam.y;
    }
    if (landed && was != 0u) {
        BtJumpStroke* stroke = movement == 2 ? &L->blueStroke : &L->turnedStroke;
        if (stroke->phase == BT_FALL_OFF) {
            // btBlue's and btTurned's measure (positive against gravity) of the last flight sample.
            int16_t last = axis == 1u ? btSlam.px : btSlam.py;
            stroke->phase = BT_FALL_LANDED;
            stroke->extreme = movement == 12 || movement == 13 ? last : (int16_t) -last;
            bj.ax[0] = axis == 1u ? btSlam.py : btSlam.px; // across from exactly the same sample
        }
    }
    btSlam.axis = (uint8_t) (js == 0 ? axis : 0u);
    btSlam.id = soul != nullptr ? soul->instanceId : 0u;
    if (soul != nullptr) btSlam.x = soul->x, btSlam.y = soul->y;
    btSlam.px = p->x[i], btSlam.py = p->y[i];
}

    // ghostopt: so that the ghost SOUL does not teleport or jump, the Trackpad ghost moves
// only when the pen does, or in 3DS Mode with the forced moves bluejump records (bj.rideX, bj.rideY: a Sans slam's ride
    // and a platform's carry; the ghost rides them in 3DS Mode, never with it
// off, btOriginalGhostAim). Each take, on each axis, it goes toward where this take puts it (the target, blue's apex
// preview) by at most twice the pen's move (twice: a ghost held back catches up while the pen moves, as ghostfree's
// push eases), after that take's forced move. So a still pen never moves it otherwise, whatever else changes the
    // target: the box's walls returning (Hyper Goner's end: 254 room px in one frame) or moving under it,
// Papyrus's growing ceiling, the game placing, landing or dropping the SOUL, a raised landing's new apex, a SOUL mode
// change mid-stroke. A new stroke, a new SOUL, a hidden ghost and the purple web start it where the take puts it (the
// purple aim rides the web as its SOUL does, or stays put on Muffet's pet ladder; the web's band moves it at its ends).
static struct {
    float gx, gy;      // the ghost last shown
    float px, py;      // the pen then (room px at the pad's gain)
    float rx, ry;      // bj.rideX, bj.rideY then
    uint32_t id;       // its SOUL
    bool valid;
} btSteady BT_GHOST_BSS;

static inline __attribute__((always_inline)) float btSteadyStep(float ghost, float want, float allowed) {
    float d = want - ghost;
    return d > allowed ? ghost + allowed : d < -allowed ? ghost - allowed : want;
}

// fresh: the axes (1 x, 2 y, 3 both) that start where this take puts them, as a new stroke does (btDrView's hand-back).
static BT_GHOST_CODE void btGhostSteady(const Instance* soul, bool purple, float px, float py, uint32_t fresh) {
    bool shown = CtrBattletouch_ghostOwner == soul;
    if (shown && !purple && fresh != 3u && btSteady.valid && btSteady.id == soul->instanceId) {
        bool ride = CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL;
        float rx = ride ? bj.rideX - btSteady.rx : 0.0f, ry = ride ? bj.rideY - btSteady.ry : 0.0f;
        if ((fresh & 1u) == 0) btGhost.x = btSteadyStep(btSteady.gx + rx, btGhost.x, 2.0f * fabsf(px - btSteady.px));
        if ((fresh & 2u) == 0) btGhost.y = btSteadyStep(btSteady.gy + ry, btGhost.y, 2.0f * fabsf(py - btSteady.py));
    }
    btSteady = (__typeof__(btSteady)) {btGhost.x, btGhost.y, px, py, bj.rideX, bj.rideY, soul->instanceId, shown};
}

// The Bottom preview accumulates only the part of each pen delta that the Top box lets through.
// A wall or forced SOUL move can also change the target under a still pen; never count that as pen travel.
static struct {
    float x, y, penX, penY;
    uint32_t frame, id;
} btPadPreview;
// penbind: the SOUL this take steers, as btDrView picks it: its target (the purple SOUL while there is one,
// else the heart; a steered scene's, Omega's or a choice screen's heart), or the green SOUL itself (the shield's heart).
// frame is the take's + 1 (the Step's, the Draw's and the present's), 0 for none: every view call (each take that
// reads the pen) clears it first, so it is always the last such take's. CtrBattletouch_penOwner reads it.
static struct {
    const Runner* runner;
    const DataWin* data;
    const Room* room;
    uint32_t frame, id;
    int32_t object;
} btPenTake;

static inline float btPreviewDelta(float delta, float cut) {
    return delta - (delta < 0.0f ? btGhostLimit(cut, delta, 0.0f) : btGhostLimit(cut, 0.0f, delta));
}

static BT_GHOST_CODE void btPadPreviewTake(Runner* runner, const Instance* soul, bool rebase,
                                          float x, float y, float cutX, float cutY) {
    if (rebase || btPadPreview.frame != (uint32_t) runner->frameCount || btPadPreview.id != soul->instanceId) {
        btPadPreview.x = x;
        btPadPreview.y = y;
    } else {
        btPadPreview.x += btPreviewDelta(x - btPadPreview.penX, cutX);
        btPadPreview.y += btPreviewDelta(y - btPadPreview.penY, cutY);
    }
    btPadPreview.penX = x;
    btPadPreview.penY = y;
    btPadPreview.frame = (uint32_t) runner->frameCount + 1u;
    btPadPreview.id = soul->instanceId;
}
// Sans's special attack reveals a new mini-attack in its shadow generator's Alarm 0.
// The native event increments shadow_num when it places the SOUL for that reveal.
// Do not rebase on ordinary movement, slams, web scroll or a different fight's teleports.
static const char btSansShadowName[] BT_RODR = "obj_sansshadowgen";
static const char btSansShadowCount[] BT_RODR = "shadow_num";
static struct {
    const DataWin* data;
    int32_t object;
    uint32_t id;
    int32_t reveal;
} btSansCut BT_GHOST_BSS;

static BT_GHOST_CODE bool btSansRebase(Runner* runner, Instance* soul) {
    if (soul == nullptr || RoomPlan_utstallGroup(runner) != BJ_SANS) {
        btSansCut.id = 0;
        return false;
    }
    const DataWin* dw = runner->dataWin;
    if (btSansCut.data != dw) {
        btSansCut.data = dw;
        btSansCut.object = -1;
        btSansCut.id = 0;
        for (uint32_t i = 0; i < dw->objt.count; ++i)
            if (dw->objt.objects[i].name != nullptr && strcmp(dw->objt.objects[i].name, btSansShadowName) == 0) {
                btSansCut.object = (int32_t) i;
                break;
            }
    }
    Instance* gen = btSansCut.object < 0 ? nullptr : btDrFirst(runner, btSansCut.object);
    if (gen == nullptr) {
        btSansCut.id = 0;
        return false;
    }
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) btSansShadowCount);
    int32_t reveal = at < 0 ? -1 : btDrInt(btSlot4(&gen->selfVars, vm->varNameMap[at].value), -1, false);
    bool cut = reveal > 0 && (btSansCut.id != gen->instanceId || btSansCut.reveal != reveal);
    btSansCut.id = gen->instanceId;
    btSansCut.reveal = reveal;
    if (cut) {
        // The preceding mini-attack may have left a pending blue flick or queued jump.
        BtLive* L = bt.live;
        L->blueStroke.phase = L->turnedStroke.phase = BT_FALL_OFF;
        L->jump = 0;
        bj.n = bj.hold = 0;
        bj.pend = 0;
    }
    return cut;
}

static BT_GHOST_CODE bool btDrView(Runner* runner, CtrBottomView* out) {
    btDr.relative.roomPerPx = 0.0f, btPenTake.frame = 0u; // penbind: this take records anew (or steers nothing)
    if (btDrMode() != 2) return Battletouch_view1(runner, out);
    BtLive* L = bt.live;
    TouchState* s = &L->s;
    const TouchPen* p = &L->pen;
    // The core's stroke as the last frame left it, before btMenuFix or a text tap hands a stroke to the SOUL.
    bool held = s->pen && s->mode == TOUCH_FOLLOW;
    bool down = p->pen && !s->pen && s->mode == TOUCH_IDLE; // the core's pen-down this frame (btViewT's test)
    bool was = L->padDown;
    L->padDown = false;
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
    uint8_t tap = btDr.tap;
    btDr.tap = BT_TAP_NONE; // kept below while the yellow stroke goes on
#endif
    CtrBottomView v = {0.0f, 0.0f, 0.0f};
    bool shown = Battletouch_menus(runner, &v);
    *out = v;
    if (!shown && (BT_SCRIPTED_VIEW || CtrScreens_onBottom)) return false;
    TouchMenu m BT_MENU8;
    int32_t slot;
    // A HUD-less scene on Top uses the same relative trackpad as an ordinary whole battle.
    // In Omega Flowey's room the scene reader runs even with no live SOUL (btOmRoom, as btGhostScene's own test).
    if (shown || btGhostScene(runner) != nullptr || btOmRoom(runner, bt.live)) btDrReadScene(runner, &m, &slot);
    else btDrMenu(runner, &m, &slot);
    float gain = shown ? v.roomPerPx : BT_PAD_GAIN;
    if (!shown && m.ctx == TOUCH_CTX_TAP) {
        *out = (CtrBottomView) {0.0f, 0.0f, gain};
        return true;
    }
    if (m.ctx != TOUCH_CTX_DEFENCE) return shown;
    // The normal controller includes mnfight=2 in its defence id. The scene readers leave it zero.
    bool sceneHeart = m.id == 0;
    if (!p->pen) return shown;
    // The tutorial's own heart (G057, obj_cutsceneheart) shoots on Z before the SOUL is armed: a pen-down there is that Z,
    // on the takes the triggers have it (btDrHybrid). The core keeps the stroke, so one held through the handoff is no
    // second pen-down.
    if (btDr.hybrid == BT_FIRE_TUTORIAL_REMAP) {
        btDr.fire = down && !s->pen && s->mode == TOUCH_IDLE;
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
        btDrYellowTrace(runner, L, tap, btDr.fire, held);
#endif
    }
    int32_t obj = BTX->obj2[P_PURPLE];
    Instance* h = nullptr;
    float sx, sy;
    if (sceneHeart) {
        btDrSoulScene(runner, &m);
        if (m.soul != TOUCH_SOUL_RED) return shown;
        sx = (float) m.soulX * (1.0f / 16.0f);
        sy = (float) m.soulY * (1.0f / 16.0f);
    } else {
        h = btDrFirst(runner, obj);
        if (h == nullptr) h = btDrFirst(runner, obj = bt.names->obj[O_HEART]);
        DataWin* dw = runner->dataWin;
        if (h == nullptr || h->objectIndex != obj || 0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count)
            return shown;
        Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
        sx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
        sy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    }
    bool purple = !sceneHeart && obj == BTX->obj2[P_PURPLE];
    // The pen as take2 maps it this frame (the sample Touch_pen chose).
    int32_t i = p->wait ? 1 : 0;
    float qx = (float) p->x[i] + 0.5f, qy = (float) p->y[i] + 0.5f;
    {
        float px = qx * gain, py = qy * gain;
        int32_t movement = !purple && !sceneHeart ? btDrSelf(h, S_MOVEMENT, 0) : 1;
        // The relative corner normally rides the web. During Muffet's pet ladder it stays in background
        // coordinates, so a still pen climbs as the web scrolls.
        TouchMenu w = {0};
        if (!sceneHeart && (purple || s->soul == TOUCH_SOUL_GREEN || movement == 3))
            btDrSoul2(runner, &w);
        // Green's corner rides the SOUL even while the game moves it into place.
        bool green = w.soul == TOUCH_SOUL_GREEN;
        float cx = green ? sx : 0.0f, cy = green ? sy : 0.0f;
        bool web = w.soul == TOUCH_SOUL_PURPLE && w.lineSpace > 0 && w.lines > 0;
        float l0 = web ? (float) w.line0 * (1.0f / 16.0f) : 0.0f;
        cy += l0;
        bool webScrolled = false;
        bool cut = btSansRebase(runner, !sceneHeart && !purple ? h : nullptr);
        bool rebase = cut || !was || !held || green != L->padGreen || web != (btDr.web != 0);
        if (rebase) {
            L->padX0 = sx - px - cx;
            L->padY0 = sy - py - cy;
            L->padGreen = green;
            btDr.web = web;
        } else if (web && w.lineSpace == btDr.lineSpace) {
            int32_t delta = w.line0 - btDr.line0;
            if (delta != 0 && btPurplePet(runner, h)) {
                // The purple SOUL's Step (ttype 1) adds yadd to yoff, then resets yoff when it
                // reaches yspace. Undo both the scroll and the renumbering in the pen map.
                L->padY0 -= (float) delta * (1.0f / 16.0f);
                webScrolled = true;
            } else {
                // Line 1 still jumps if the SOUL move cancels the wrap's row renumbering.
                int32_t half = w.lineSpace / 2;
                float space = (float) w.lineSpace * (1.0f / 16.0f);
                if (delta < -half) L->padY0 += space;
                else if (delta > half) L->padY0 -= space;
            }
        }
        btDr.line0 = w.line0;
        btDr.lineSpace = w.lineSpace;
        float webCut = 0.0f; // the pen's travel past the web's end threads this take, room px (the Bottom stops with it)
        if (web) {
            float space = (float) w.lineSpace * (1.0f / 16.0f), y = L->padY0 + cy + py;
            float lo = l0 - space * 0.5f;
            // The core gives a midpoint to the lower thread. Stay inside after its whole-pixel quantization,
            // even if a thread is later added below this one.
            float hi = l0 + ((float) w.lines - 0.5f) * space - 1.0f;
            if (lo > y) L->padY0 += lo - y, webCut = y - lo;
            else if (y > hi) L->padY0 -= y - hi, webCut = y - hi;
        }
        btSlamRide(runner, h, movement, rebase);
        // axisback: a Circle Pad bump during a drag does not take that axis from the stylus until the lift:
        // an axis a button held at the last take goes back to this stroke on the SOUL. Each such take its corner is
        // set so this take's sample maps to the SOUL's centre there (the image the core steers for a confused heart,
        // CtrBattletouch_soulMirror), with no forced ride carried from before: when the core sees the hold let go, a
        // still pen holds nothing, the next move of the pen steers from there, and neither the target from before the
        // hold nor the pen's travel under it comes back. The ghost starts there too. Gravity's jump axis keeps its own
        // target (btBlue and btTurned give it back as before: a key's jump lands on the surface the target stands for).
        uint32_t jumpAxis = movement == 2 || movement == 12 ? 2u : movement == 11 || movement == 13 ? 1u : 0u;
        uint32_t glue = rebase ? 0u : s->locked & ~jumpAxis;
        if (glue != 0u) {
            bool mirrored = L->mirrored && !sceneHeart && !purple;
            if ((glue & 1u) != 0) {
                L->padX0 = (mirrored ? (float) L->mirrorX * (2.0f / 16.0f) - sx : sx) - px - cx;
                bj.rideX = 0.0f;
            }
            if ((glue & 2u) != 0) {
                L->padY0 = (mirrored && movement == 1 ? (float) L->mirrorY * (2.0f / 16.0f) - sy : sy) - py - cy;
                bj.rideY = 0.0f;
                webCut = 0.0f;
            }
        }
        Instance* target = green ? nullptr : sceneHeart ? btGhostScene(runner) : h;
        const Instance* steered = green ? h : target; // penbind: the Bottom's pen SOUL is this take's own
        btPenTake = (__typeof__(btPenTake)) {runner, runner->dataWin, runner->currentRoom,
                                             steered != nullptr ? (uint32_t) runner->frameCount + 1u : 0u,
                                             steered != nullptr ? steered->instanceId : 0u,
                                             steered != nullptr ? steered->objectIndex : -1};
        // greenswipe: the SOUL stays put. The core's target is the SOUL's centre, so its green follow
        // holds no arrow; CtrGreenswipe_after turns the shield on the pen's strokes and draws the ghost on the circle.
        if (green) cx -= L->padX0 + px, cy -= L->padY0 + py;
        if (target != nullptr) {
            float dx = sx - target->x, dy = sy - target->y;
            float x = L->padX0 + px - dx, y = L->padY0 + cy + py - dy;
            if (movement == 2) y = btDrCeilingShift(runner, target, y, rebase);
            btGhost.ceilingPinned = false;
            bool original = CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL;
            float ux = x, uy = y; // the target before the walls (bjGhostOrigin)
            if (btPadClamp(runner, target, purple, sceneHeart, &x, &y)) {
                L->padX0 = x + dx - px;
                if (!purple) L->padY0 = y + dy - py;
                {
                    bool show = btGhostPenMoved(p->x[i], p->y[i], rebase, webScrolled);
                    btGhost.ceilingPinned = movement == 2 && y == btCeiling;
                    bjGhostOrigin(runner, target, purple, sceneHeart, ux, uy, x, y);
                    btOriginalGhostAim(runner, target, x, y, movement, rebase, show);
                    bool boundedScene = false;
#ifdef CTRPORT_STEERED_SCENE_ROUTE
                    if (sceneHeart) {
                        float loX, hiX, loY, hiY;
                        boundedScene = btSceneFakeWalls(runner, target, &loX, &hiX, &loY, &hiY);
                        // The visible box's actual new edge wins over the ordinary steady-ghost preview.
                        if (boundedScene) {
                            btGhost.x = btGhostLimit(btGhost.x, loX, hiX);
                            btGhost.y = btGhostLimit(btGhost.y, loY, hiY);
                        }
                    }
#endif
                    btGhostSteady(target, purple, qx * gain, qy * gain, rebase || boundedScene ? 3u : glue);
                    if (original) {
                        btPadPreviewTake(runner, target, rebase, qx - 0.5f, qy - 0.5f,
                                         (ux - x) / gain, (uy - y + webCut) / gain);
                        // The steady preview may lag a moving wall. Apply the same limits as the pad target last.
                        if (show && !boundedScene) {
                            btPadClamp(runner, target, purple, sceneHeart, &btGhost.x, &btGhost.y);
                            btSteady.gx = btGhost.x;
                            btSteady.gy = btGhost.y;
                        }
                    }
                    btDrJumpLead(runner->vmContext, target, movement, x, y, &cx, &cy);
                }
            }
        }
        L->padDown = true;
        *out = (CtrBottomView) {L->padX0 + cx, L->padY0 + cy, gain};
        btDr.relative = *out;
    }
    if (sceneHeart || purple || !btDrYellow(runner, h)) return true;
    bool start = down && !s->pen && s->mode == TOUCH_IDLE;
    if (start) btDrYellowStart(L);
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_YELLOW_LOG)
    btDrYellowTrace(runner, L, tap, start, held);
#endif
    return true;
}
__asm__(".global Battletouch_view\n.set Battletouch_view, btDrView\n");

void CtrBattletouch_soulMirror(Runner* runner, TouchMenu* menu); // uifix3, after btSoulScene: btSoulCh, mirrored
/* Read the steered scene and its live heart without changing either. */
#define BT_SCENE_CODE __attribute__((noinline, noipa, section(".text_splitall_steered")))
#define BT_SCENE_RO __attribute__((section(".rodata_splitall_steered")))
// BT_SCENE_ADATE (Alphys's date) steers nothing: it is a scene only so the ordinary Confirm stays out of it (btDateText).
enum { BT_SCENE_NONE, BT_SCENE_CREDITS, BT_SCENE_OMEGA, BT_SCENE_OPENING,
       BT_SCENE_FAST, BT_SCENE_STORY, BT_SCENE_DATE, BT_SCENE_CHOICE, BT_SCENE_ADATE };
static const char btSceneRooms[] BT_SCENE_RO =
    "room_creditsdodger\0" "room_floweyx\0" "room_floweybattle\0" "room_fastbattle\0"
    "room_storybattle\0" "room_papdate\0" "room_flowey_endchoice\0" "room_adate\0";
static const char btSceneCredits[] BT_SCENE_RO = "obj_creditsheart";
static const char btSceneDate[] BT_SCENE_RO = "obj_dateheart";
static const char btScenePapdate[] BT_SCENE_RO = "obj_papdate";
static const char btSceneAdate[] BT_SCENE_RO = "obj_adate";
static const char btSceneChoicer[] BT_SCENE_RO = "choicer";
static const char btSceneMovement[] BT_SCENE_RO = "movement";
static const char btSceneBorders[] BT_SCENE_RO = "obj_lborder\0" "obj_rborder\0" "obj_uborder\0" "obj_dborder\0";
static struct {
    const Room* room;
    const DataWin* data;
    int32_t kind, credits, fake, date, papdate, adate;
    int32_t border[4];
    uint32_t dateDue;    // btDateText: the take a typed page's Z is due on (0: none)
    uint32_t dateWriter; // and the writer it is for
} btScene __attribute__((section(".bss_splitall_steered,\"aw\",%nobits @")));

static BT_SCENE_CODE int32_t btSceneKind(const Runner* runner) {
    const Room* room = runner->currentRoom;
    if (room != btScene.room) {
        btScene.room = room;
        btScene.kind = BT_SCENE_NONE;
        if (room != nullptr && room->name != nullptr) {
            int32_t kind = BT_SCENE_CREDITS;
            for (const char* name = btSceneRooms; *name != '\0'; name += strlen(name) + 1, ++kind) {
                if (strcmp(name, room->name) != 0) continue;
                btScene.kind = kind;
                break;
            }
        }
    }
    return btScene.kind;
}

static BT_SCENE_CODE Instance* btSceneHeart(Runner* runner, int32_t kind) {
    if (kind != BT_SCENE_CREDITS && kind != BT_SCENE_DATE && kind != BT_SCENE_ADATE &&
        !(kind >= BT_SCENE_OPENING && kind <= BT_SCENE_STORY)) return nullptr;
    const DataWin* dw = runner->dataWin;
    if (dw == nullptr || runner->vmContext == nullptr) return nullptr;
    if (btScene.data != dw) {
        btScene.data = dw;
        btScene.credits = btScene.fake = btScene.date = btScene.papdate = btScene.adate = -1;
        for (int k = 0; k < 4; ++k) btScene.border[k] = -1;
        for (uint32_t i = 0; i < dw->objt.count; ++i) {
            const char* name = dw->objt.objects[i].name;
            if (name == nullptr) continue;
            if (strcmp(name, btSceneCredits) == 0) btScene.credits = (int32_t) i;
            if (strcmp(name, btChNames) == 0) btScene.fake = (int32_t) i;
            if (strcmp(name, btSceneDate) == 0) btScene.date = (int32_t) i;
            if (strcmp(name, btScenePapdate) == 0) btScene.papdate = (int32_t) i;
            if (strcmp(name, btSceneAdate) == 0) btScene.adate = (int32_t) i;
            const char* wall = btSceneBorders;
            for (int k = 0; k < 4; ++k, wall += strlen(wall) + 1)
                if (strcmp(name, wall) == 0) btScene.border[k] = (int32_t) i;
        }
    }
    if (kind == BT_SCENE_ADATE) return nullptr;
    int32_t owner = kind == BT_SCENE_CREDITS ? btScene.credits :
                    kind == BT_SCENE_DATE ? btScene.date : btScene.fake;
    Instance* heart = owner >= 0 ? btFirst(runner, owner) : nullptr;
    if (heart == nullptr || heart->objectIndex != owner) return nullptr;
    if (kind == BT_SCENE_CREDITS) return heart;
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) btSceneMovement);
    if (slot < 0 || btInt(btSlot4(&heart->selfVars, vm->varNameMap[slot].value), 0, false) != 1) return nullptr;
    return heart;
}

// A fake SOUL collides with the live box, not its requested (ideal) size: use its exact collision thresholds on the
// steering accumulator and the ghost, so a reversal at a moving wall has no slack. A collision ignores visible and
// alpha, so a hidden wall still holds; other steered rooms, or a box with a wall instance gone, keep the room bounds.
#ifdef CTRPORT_STEERED_SCENE_ROUTE
static __attribute__((noinline, noipa)) bool btSceneFakeWalls(Runner* runner, const Instance* soul,
        float* loX, float* hiX, float* loY, float* hiY) {
    const DataWin* dw = runner->dataWin;
    if (btScene.data != dw || soul->objectIndex != btScene.fake ||
        soul->spriteIndex < 0 || (uint32_t) soul->spriteIndex >= dw->sprt.count) return false;
    int kind = btSceneKind(runner);
    if (kind < BT_SCENE_OPENING || kind > BT_SCENE_STORY) return false;
    Instance* wall[4];
    for (int k = 0; k < 4; ++k) {
        if (btScene.border[k] < 0) return false;
        wall[k] = btFirst(runner, btScene.border[k]);
        if (wall[k] == nullptr ||
            wall[k]->spriteIndex < 0 || (uint32_t) wall[k]->spriteIndex >= dw->sprt.count) return false;
    }
    const Sprite* sprite = &dw->sprt.sprites[soul->spriteIndex];
    float left = wall[0]->x + (float) dw->sprt.sprites[wall[0]->spriteIndex].width * wall[0]->imageXscale;
    float right = wall[1]->x - (float) sprite->width * soul->imageXscale;
    float top = wall[2]->y + (float) dw->sprt.sprites[wall[2]->spriteIndex].height * wall[2]->imageYscale;
    float bottom = wall[3]->y - (float) sprite->height * soul->imageYscale;
    if (left > right || top > bottom) return false;
    *loX = left, *hiX = right, *loY = top, *hiY = bottom;
    return true;
}
#endif

// After Omega, Flowey's end choice is a fight. In 3DS Mode it takes the 3DS Mode battle layout
// whatever Game screen says (Flowey on Top, the choice box on Bottom: its own split scene, bsTouchRoomCh), so it is
// no steered scene there. Original's pad claim (ctr_midfight.c) is this test's caller; no screen moves for it.
bool CtrBattletouch_steeredScene(Runner* runner);
BT_SCENE_CODE bool CtrBattletouch_steeredScene(Runner* runner) {
    int32_t kind = btSceneKind(runner);
    if (kind == BT_SCENE_CHOICE && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_A) return false;
    if (kind == BT_SCENE_DATE || kind == BT_SCENE_ADATE) return btSceneHeart(runner, kind) != nullptr;
    return kind != BT_SCENE_NONE;
}

// The build routes take2's two calls after compilation to retain the old touch layout.
static BT_SCENE_CODE __attribute__((used)) void btReadScene(Runner* runner, TouchMenu* menu, int32_t* slot) {
    if (btSceneHeart(runner, btSceneKind(runner)) == nullptr) {
        btReadCh(runner, menu, slot);
        return;
    }
    *menu = (TouchMenu) {.ctx = TOUCH_CTX_DEFENCE};
    *slot = -1;
}

static BT_SCENE_CODE __attribute__((used)) void btSoulScene(Runner* runner, TouchMenu* menu) {
    int32_t kind = btSceneKind(runner);
    Instance* heart = btSceneHeart(runner, kind);
    if (heart == nullptr) {
        CtrBattletouch_soulMirror(runner, menu);
        return;
    }
    float box[4];
    if (!btOmBox(runner, heart, box)) return;
    menu->soul = TOUCH_SOUL_RED;
    menu->soulX = (int32_t) ((box[0] + box[2]) * 8.0f);
    menu->soulY = (int32_t) ((box[1] + box[3]) * 8.0f);
    if (kind == BT_SCENE_CREDITS) {
        menu->soulStep = 4 * 16;
    } else menu->soulStep = btSixteenths(btGlobal(runner->vmContext, G_SP));
}

// The dates (ghostopt): Papyrus's and Alphys's, each run by its own controller.
// Their speech is the text
// writer in a bubble, not a dialoguer box (touchui's), and the rooms have no battle controller (btViewT's battle
// rules), so only this rule reads a tap there; Alphys's room is a scene only to keep the ordinary Confirm (take2's
// fresh unowned tap) out. Each controller's own two-way choice is open while its choicer is 1: its Draw takes Left
// and Right, then Z as the confirm of the cursor (choicer 2). Papyrus's inspect phase (the date heart steered) is
// btSoulPickTap's: nothing here.
// With the room's own controller alive and its choicer read, on a pen-down:
// - choicer 1 (open before this take: only the controller's Step opens it, after the frame's input): Z, the confirm of
//   the answer the player's arrows chose, as A. A pen still down from before is no pen-down, so the tap that typed out
//   or turned to a choice's page never also answers it.
// - choicer 0, its writer typing (btTyping): X, the native skip. The controller's own Step (its text skip) decides
//   whether this speech may be skipped; X only finishes the page (string position), and never opens or answers.
// - choicer 0, its writer's page typed (halt 1, 2 or 4): Z on the next take, for that writer only
//   and only while choicer is still 0. A choice's page typed by the Draw before the pen-down opens the choice in this
//   take's Step, whose Draw would read a Z sent now as the confirm: a take later it is open and the Z is dropped.
//   Alphys's choices that open on no writer follow her Z's end of the last page, which clears that Z (control_clear).
// Otherwise (no controller, choicer 2, no writer, a page in another state, a pending room change) nothing: no Z on
// speech that types, nothing in her timed waits between a page's end and her choice.
static BT_SCENE_CODE uint32_t btDateText(Runner* runner, bool down) {
    uint32_t due = btScene.dateDue, dueWriter = btScene.dateWriter;
    btScene.dateDue = 0;
    int32_t kind = btSceneKind(runner);
    if ((kind != BT_SCENE_DATE && kind != BT_SCENE_ADATE) || btSceneHeart(runner, kind) != nullptr
        || btScene.data != runner->dataWin || runner->pendingRoom != -1 || runner->shouldExit)
        return 0u;
    int32_t owner = kind == BT_SCENE_DATE ? btScene.papdate : btScene.adate;
    Instance* date = owner >= 0 ? btFirst(runner, owner) : nullptr;
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) btSceneChoicer);
    if (date == nullptr || date->objectIndex != owner || slot < 0) return 0u;
    int32_t choicer = btInt(btSlot4(&date->selfVars, vm->varNameMap[slot].value), -1, false);
    if (choicer == 1) return down ? TOUCH_KEY_Z : 0u;
    Instance* w = btFirst(runner, bt.names->obj[O_WRITER]);
    if (choicer != 0 || w == nullptr) return 0u;
    int32_t halt = btInt(btSlot4(&w->selfVars, bt.names->id[S_HALT]), -1, false);
    bool typed = halt == 1 || halt == 2 || halt == 4;
    uint32_t now = (uint32_t) runner->frameCount;
    if (!down) return typed && due == now && due != 0u && dueWriter == w->instanceId ? TOUCH_KEY_Z : 0u;
    if (btTyping(runner)) return TOUCH_KEY_X;
    if (typed) btScene.dateDue = now + 1u, btScene.dateWriter = w->instanceId;
    return 0u;
}

// ===[ Madjick's confusion reverses the stylus too ]===
// While the controls are mirrored the stylus responds as the regular inputs do, inverted. The game:
// while the battle SOUL's confuse is 1 (Madjick's Step sets it, and clears it from its Step or Destroy), its arrow
// events move it the other way: movement 1 (red, and yellow) on both axes, movement 2 (blue) left and right only (its
// jump is not reversed). Its other values move nothing, and green and every other heart never read it. btRead_soul2
// leaves a confused heart to the buttons (NONE). Here, after the SOUL read (btSoulScene's last call), a confused
// heart is read again, and the core steers its mirror image: the heart reflected, on the reversed axes, through the
// anchor, the heart's centre on the frame the core's stroke began steering it confused (a pen-down, or a stroke
// already steering when the confusion began). The core holds the arrows that move that image toward the pen and the
// game reverses them, so the heart moves the other way by the same distance: drag left, the heart goes right.
// The pen-down stands for the heart, which is the anchor; every rule of the core holds (the game's speed,
// its walls, a button arrow takes its axis). The confusion's end is read the frame the game clears it, the frame its
// keys go back to normal: btRead_soul2 reads the heart again and the pen steers it directly. Nothing runs with the
// stylus off, or with a heart the stylus already steers. The statics are
// called by their assembler names (no new call-graph edges into this file's code).
#define BT_U3_CODE __attribute__((noinline, noipa, used, section(".text_uifix3")))
#ifdef __3DS__
void btU3SoulCh(Runner* runner, TouchMenu* m) __asm__("btSoulCh");
void btU3Soul2(Runner* runner, TouchMenu* m) __asm__("btRead_soul2");
Instance* btU3ChHeart(Runner* runner, BtLive* L) __asm__("btChHeart");
bool btU3OmRoom(Runner* runner, BtLive* L) __asm__("btOmRoom");
Instance* btU3First(Runner* runner, int32_t obj) __asm__("btDrFirst");
int32_t btU3Self(Instance* inst, int32_t k, int32_t fallback) __asm__("btDrSelf");
int32_t btU3SelfX(Instance* inst, int32_t k, int32_t fallback) __asm__("btSelfX");
RValue* btU3Slot(IntRValueHashMap* map, int32_t key) __asm__("btSlot4");
int32_t btU3Int(const RValue* v, int32_t fallback, int32_t twice) __asm__("btInt");
#else
#define btU3SoulCh btSoulCh
#define btU3Soul2 btRead_soul2
#define btU3ChHeart btChHeart
#define btU3OmRoom btOmRoom
#define btU3First btDrFirst
#define btU3Self btDrSelf
#define btU3SelfX btSelfX
#define btU3Slot btSlot4
#define btU3Int btInt
#endif

// A confused battle SOUL (confuse 1, movement 1 or 2) as btRead_soul2 reads an unconfused one, into m (its kind, centre
// and step), with its movement and its centre's offset from its x and y (off[2]): true. Never for Muffet's purple
// SOUL, a choice screen's heart or Omega's (their readers answer for those scenes).
static BT_U3_CODE bool btU3Confused(Runner* runner, TouchMenu* m, int32_t* movement, float* off) {
    BtLive* L = bt.live;
    if (btU3ChHeart(runner, L) != nullptr || btU3OmRoom(runner, L) || btU3First(runner, BTX->obj2[P_PURPLE]) != nullptr)
        return false;
    int32_t obj = bt.names->obj[O_HEART];
    Instance* h = btU3First(runner, obj);
    DataWin* dw = runner->dataWin;
    if (h == nullptr || h->objectIndex != obj || 0 > h->spriteIndex || (uint32_t) h->spriteIndex >= dw->sprt.count)
        return false;
    if (btU3Self(h, S_CONFUSE, 0) != 1) return false;
    int32_t mv = btU3Self(h, S_MOVEMENT, 0);
    if (mv != 1 && mv != 2) return false;
    const Sprite* sp = &dw->sprt.sprites[h->spriteIndex];
    float cx = h->x + ((float) sp->width * 0.5f - (float) sp->originX) * h->imageXscale;
    float cy = h->y + ((float) sp->height * 0.5f - (float) sp->originY) * h->imageYscale;
    bool shot = btU3SelfX(h, X_SHOT, 0) == 1;
    m->soul = mv == 2 ? TOUCH_SOUL_BLUE : shot ? TOUCH_SOUL_YELLOW : TOUCH_SOUL_RED;
    m->soulX = (int32_t) (cx * 16.0f);
    m->soulY = (int32_t) (cy * 16.0f);
    // global.sp times 16, rounded, as btSixteenths reads it.
    const RValue* step = btU3Slot(&runner->vmContext->globalScopeInstance->selfVars, bt.names->id[G_SP]);
    m->soulStep = step != nullptr && step->type == RVALUE_REAL
                      ? (int32_t) (step->real * 16.0 + (step->real < 0 ? -0.5 : 0.5)) : btU3Int(step, 0, false) * 16;
    *movement = mv;
    off[0] = cx - h->x;
    off[1] = cy - h->y;
    return true;
}

// global.idealborder[index] (0 when unset), as btGet reads it (btGet itself only as its compiler-made clone on 3DS;
// host builds call it, so their fixtures' box answers).
#ifdef __3DS__
static BT_U3_CODE float btU3Border(Runner* runner, int32_t index) {
    RValue* slot = btU3Slot(&runner->vmContext->globalScopeInstance->selfVars, bt.names->id[G_IDEALBORDER]);
    if (slot == nullptr) return 0.0f;
    RValue v = GMLArray_getOnArrayRef(slot, index);
    return (float) btU3Int(&v, 0, false);
}
#else
static float btU3Border(Runner* runner, int32_t index) {
    return (float) btGet(runner->vmContext, G_IDEALBORDER, index, 0);
}
#endif

// The pad's corner (Trackpad, and the pad without a bottom view: padDown, their view ran this frame) held at the
// mirror image's walls. btPadClamp keeps an unconfused heart's target inside the game's walls (idealborder: x + 4 to
// x1 - 16, y + 4 to y1 - 16, the heart's Step clamp) and refuses a confused heart, whose target then ran on past the
// wall: the heart stood at the wall while the pen went on, and a pen turned back still held the outward arrow. Here
// the image's walls are the heart's reflected through the anchor (y only for movement 1), and the corner slides as
// btPadClamp's does, so the next frame's target is at the wall and the first inward sample turns the heart.
static BT_U3_CODE void btU3PadWalls(Runner* runner, BtLive* L, int32_t movement, const float* off) {
    float lo[2] = {btU3Border(runner, 0) + 4.0f + off[0], btU3Border(runner, 2) + 4.0f + off[1]};
    float hi[2] = {btU3Border(runner, 1) - 16.0f + off[0], btU3Border(runner, 3) - 16.0f + off[1]};
    float anchor[2] = {(float) L->mirrorX * (1.0f / 16.0f), (float) L->mirrorY * (1.0f / 16.0f)};
    float gain = btDr.relative.roomPerPx > 0.0f ? btDr.relative.roomPerPx : BT_PAD_GAIN;
    int32_t i = L->pen.wait ? 1 : 0;
    float pen[2] = {((float) L->pen.x[i] + 0.5f) * gain, ((float) L->pen.y[i] + 0.5f) * gain};
    float* corner[2] = {&L->padX0, &L->padY0};
    for (int32_t axis = 0; 2 > axis; axis++) {
        if (hi[axis] < lo[axis]) continue;
        float a = lo[axis], b = hi[axis];
        if (axis == 0 || movement == 1) {
            a = 2.0f * anchor[axis] - hi[axis];
            b = 2.0f * anchor[axis] - lo[axis];
        }
        float target = *corner[axis] + pen[axis];
        if (a > target) *corner[axis] += a - target;
        else if (target > b) *corner[axis] -= target - b;
    }
}

// btSoulScene's call: btSoulCh, then a confused heart's mirror image (above).
BT_U3_CODE void CtrBattletouch_soulMirror(Runner* runner, TouchMenu* m) {
    btU3SoulCh(runner, m);
    BtLive* L = bt.live;
    int32_t movement = 0;
    float off[2];
    if (m->soul != TOUCH_SOUL_NONE || !btU3Confused(runner, m, &movement, off)) {
        L->mirrored = false;
        return;
    }
    if (!L->mirrored || !L->s.pen || L->s.mode != TOUCH_FOLLOW) {
        L->mirrorX = m->soulX;
        L->mirrorY = m->soulY;
    }
    L->mirrored = true;
    m->soulX = 2 * L->mirrorX - m->soulX;
    if (movement == 1) m->soulY = 2 * L->mirrorY - m->soulY;
    if (L->padDown) btU3PadWalls(runner, L, movement, off);
}

// Whether the pen steers a battle's SOUL, asked after the Step (CtrBattletouch_originalScene: the Trackpad's live pad,
// its outline and both ghosts): the readers the take steers by, so the two can't disagree. A kind of the core's
// (btRead_soul2), a confused heart (soulMirror) or turned gravity (btTurned's law).
bool CtrBattletouch_soulSteered(Runner* runner);
BT_U3_CODE bool CtrBattletouch_soulSteered(Runner* runner) {
    TouchMenu m = {0};
    int32_t movement;
    float off[2];
    btU3Soul2(runner, &m);
    return m.soul != TOUCH_SOUL_NONE || btU3Confused(runner, &m, &movement, off)
           || btSoulTurned(runner, btU3First(runner, bt.names->obj[O_HEART]));
}

#endif


// ===[ 3DS Options ]===
//
// The options menu's main page loses Dialogue box, Battle layout and Battle stylus and gains one row, 3DS Options (its
// value the battle mode), which opens a page of three rows, each relative to Game screen and never grey: Dialogue (With
// the game / Other screen: text_place's meaning, with the game on either screen), Battles (Original / 3DS Mode; Top
// screen is gone, and ctr_battlesplit.h's CTR_BATTLE_LAYOUT_COUNT refuses a saved 3), Stylus (battletouch's row, its
// values and order), then Back and a picture of two little consoles, Walking and Fights (a miniature of the game on
// each screen), drawn from the predicates the game uses: the player's game below (layout's Dialogue box
// row grey), CtrLayout_places (of the menu's settings), CtrBattlesplit_setting and CtrBattletouch_touchMoves (the stylus
// rule, battletouch's name, here).
//
// builderx_compile.py routes optKeysHeard's call of optKeys and optComposeShown's call of optCompose here. Other pages, and
// every press on optmenu's own rows but Up and Down, go to optmenu's originals unchanged. optmenu's main cursor sits on
// the row's own index, and on OPT_MAIN_DIALOGUE (no longer on the page) for 3DS Options and while its page is up:
// btm.onPage says the page is up and btm.pageRow is its cursor.
// The menu's open puts optmenu's cursor on Game
// screen, which ends the page. Only global names are called (no new call edge into this file's statics), and every
// constant is in opt3ds's appended AAC rodata input. Code uses ctr_place.h: AAC text on Old, appended late text on
// New. Existing tenants retain their order. Menu code: runs only while the options menu is open.
#if defined(__3DS__) && defined(ENABLE_WAD16)
#include "ctr_renderer.h"
#define MF_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_midfight")))
void CtrMidfight_splitSettings(CtrFightOptions*, bool);
void CtrMidfight_screenSettings(CtrFightOptions*, bool);
void CtrMidfight_filterSettings(CtrFightOptions*, bool);
void CtrMidfight_fpsSettings(CtrFightOptions*, bool);
bool CtrMidfight_splitShown(void);
void CtrMidfight_screenChoice(CtrFightOptions*, bool);
void CtrMidfight_moveOriginal(Renderer*, uint8_t);

// The game uses the original option readers throughout. Only synchronous
// menu handling and persistence borrow the pending settings.
MF_STYLUS_CODE void CtrMidfight_optionsView(CtrFightOptions* fight, bool capture) {
    CtrMidfight_stylusView(fight, &bt.menuValue, capture);
    CtrMidfight_splitSettings(fight, capture);
    CtrMidfight_screenSettings(fight, capture);
    CtrMidfight_filterSettings(fight, capture);
    CtrMidfight_fpsSettings(fight, capture);
}

MF_STYLUS_CODE void CtrMidfight_finishStylus(int8_t mode) {
    bt.menuValue = mode;
}

static MF_CODE void mfLayoutPick(Renderer* renderer) {
    if (!CtrMidfight_active.phase) CtrLayout_pick18(renderer);
}

enum { O3_PARK = 1 }; // ctr_optmenu.c's OPT_MAIN_DIALOGUE: optmenu's cursor for 3DS Options and its page
static const char mfStar[] __attribute__((no_reorder, section(".rodata_midfight"))) = "*";
static const char mfNote[] __attribute__((no_reorder, section(".rodata_midfight"))) = "* Applies after this battle.";
#ifdef CTRPORT_SHOPCENTRE
static const char mfShopNote[] __attribute__((section(".rodata_shopcentre"))) = "* Applies after leaving the shop.";
// The two positions share one text call in the fixed Options slot. Only the bottom note is shop-specific.
static __attribute__((noinline, noipa, section(".text_shopcentre")))
void mfShopNoteText(uint16_t* fb, int32_t x, int32_t y, const char* text, uint32_t color) {
    CtrOptmenu_text(fb, x, y, y == 225 && CtrMidfight_active.phase == MF_SHOP ? mfShopNote : text, color);
}
#define MF_NOTE_TEXT mfShopNoteText
#else
#define MF_NOTE_TEXT CtrOptmenu_text
#endif
static __attribute__((noinline, noipa, optimize("Os"), section(".text_midstarcolumn")))
void mfDrawStar(uint16_t* fb, int32_t y) {
    // Values start at 148. sizeof includes the blank cell after the widest value.
    enum { VALUE_X = 148, ADVANCE = 7, DEBUG_PAGE = 2 }; // OPT_PAGE_DEBUG in ctr_optmenu.c
    unsigned cells;
    if (!CtrOptbattle_state.page) {
        cells = btm.onPage && CtrOptbattle_state.cur[0] == O3_PARK
            ? sizeof("< Menus and SOUL >") : sizeof("< Dual + Stylus >");
    } else {
        // FPS and Smoothing have the same widest value length (Medium and Smooth). Debug's widest is the FPS
        // counter's row ("Bottom  >"), wider than Stats and log's "< Off >".
        cells = CtrOptbattle_state.page == DEBUG_PAGE ? sizeof("Bottom  >") : sizeof("< Medium >");
    }
    CtrOptmenu_text(fb, VALUE_X + ADVANCE * cells, y, mfStar, 0xA508);
}

MF_MENU_CODE void CtrMidfight_markRow(uint16_t* fb, int32_t y, bool selected) {
    const uint16_t pending = 0xA508;
    if (!selected) {
        for (int x = 24; x < 312; ++x) {
            uint16_t* column = fb + x * 240 + 239 - y;
            for (int dy = 0; dy < 12; ++dy)
                if (column[-dy] == 0xFFFF) column[-dy] = pending;
        }
    }
    mfDrawStar(fb, y);
}

// The timing note under the row's own help (followgone: SOUL control's note beside Back went with its row).
static MF_MENU_CODE void mfPendingNote(uint16_t* fb) {
    // Fit the row's own help and the timing note below the preview (last row 207).
    for (int x = 2; x < 318; ++x) {
        uint16_t* column = fb + x * 240 + 239;
        column[-210] = 0xFFFF;
        memmove(column - 223, column - 232, 12 * sizeof(*fb));
        memset(column - 236, 0, 13 * sizeof(*fb));
    }
    MF_NOTE_TEXT(fb, 12, 225, mfNote, 0xFFFF);
}
#undef MF_NOTE_TEXT
#endif

#ifdef ENABLE_WAD16 // (the AAC tenant's own guard, as test_aacslot_shared asks)
#ifdef __3DS__
#include "ctr_place.h"
#include "ctr_benchromfs.h" // CtrRomfs_init
#define O3_CODE UT_COLD_TEXT(opt3ds) __attribute__((noinline, noipa, used, optimize("Os")))
bool CtrLayout_chainOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
bool CtrBattletouch_touchMoves(void);
CtrMenuAction CtrOpt3ds_keys(CtrMenu* menu, u32 down);
void CtrOpt3ds_compose(const CtrMenu* menu, uint16_t* fb);

// The page's rows by id (btm.pageRow holds an id). Ghost SOUL (ghostopt) shows under Stylus, above Back.
enum { O3_PAGE_DIALOGUE, O3_PAGE_BATTLES, O3_PAGE_STYLUS, O3_PAGE_BACK, O3_PAGE_GHOST, O3_PAGE_SLOTS };
// The main page, top to bottom, by optmenu's row index (O3_PARK is 3DS Options), and each row's y. First Game screen
// and last Quit game, as optmenu's held-key repeat expects (optHoldMoves: a list's ends are its first and last index).
// The FPS counter's row (optmenu's OPT_MAIN_FPS) is on the Debug page: Smoothing's block keeps
// Smoothing (and Exact colours on New), and Debug, Legal notices and Credits move up a row. The tables keep their
// O3_SLOTS bytes (their AAC rodata places); the last byte is never read.
#ifdef CTRPORT_TARGET_O3DS
enum { O3_ROWS = 9, O3_SLOTS = 10 };
#define O3_ORDER { 0, 1, 4, 2, 5, 6, 7, 8, 9 }
#define O3_Y { 8, 22, 36, 55, 74, 88, 102, 182, 196 }
#else
enum { O3_ROWS = 10, O3_SLOTS = 11 };
#define O3_ORDER { 0, 1, 5, 2, 3, 6, 7, 8, 9, 10 }
#define O3_Y { 8, 22, 36, 55, 69, 88, 102, 116, 182, 196 }
#endif
// The strings, NUL-separated in this order; the main page's order and y; the page's rows' y by id. The page's rows are
// Dialogue, Battles, Stylus, Ghost SOUL while the stylus steers the SOUL (ghostopt), and Back. There is no row for
// SOUL control and there are no strings for it. Back sits at its own y while Ghost SOUL is hidden, and below
// Ghost SOUL where that row shows (o3PageRowY).
enum { O3_LBL, O3_HLP, O3_VAL_SPLIT, O3_VAL_ORIGINAL, O3_LBL_DIALOGUE, O3_LBL_BATTLES, O3_LBL_STYLUS, O3_LBL_BACK,
       O3_WITH, O3_OTHER, O3_HLP_WITH, O3_HLP_BOTTOM, O3_HLP_TOP, O3_HLP_TOUCH, O3_HLP_BACK, O3_WALKING, O3_FIGHTS,
       O3_INI_WITH, O3_INI_OTHER, O3_ROMFS, O3_ART, O3_READ, O3_HEART, O3_EMPTY };
const char o3Text[] UT_COLD_RODATA(opt3ds) =
    "3DS Options\0"
    "Dialogue, battle screens and stylus.\0"
    "3DS Mode  >\0"
    "Original  >\0"
    "Dialogue\0"
    "Battles\0"
    "Stylus\0"
    "Back\0"
    "< With the game >\0"
    "< Other screen >\0"
    "Dialogue stays in the game.\0"
    "Dialogue and menus move to the bottom.\0"
    "Dialogue and menus move to the top.\0"
    "The whole battle on the touch screen.\0"
    "Back to the options.\0"
    "Walking\0"
    "Fights\0"
    "text_place = 0\0"
    "text_place = 1\0"
    "romfs\0"
    "romfs:/loadscreen.bin\0"
    "rb\0"
    "\1\0";
const uint8_t o3Order[O3_SLOTS] UT_COLD_RODATA(opt3ds) = O3_ORDER;
const uint8_t o3Y[O3_SLOTS] UT_COLD_RODATA(opt3ds) = O3_Y;
const uint8_t o3PageY[O3_PAGE_SLOTS] UT_COLD_RODATA(opt3ds) = { 8, 22, 36, 55, 50 };
_Static_assert(O3_SLOTS == O3_ROWS + 1 && sizeof o3Order == O3_SLOTS && sizeof o3Y == O3_SLOTS,
               "Options row order and y tables must match their row counts");
// The most of the enemy's file the picture reads, on the stack (o3Enemy; tools/aot/loadscreen_art.py,
// ENEMY_MOST_BYTES).
enum { O3_ART_MAX = 5120 };
// The enemy's file as o3Art (below, with optart's code) keeps it: read once a session. UNREAD: not
// read yet; KEPT: bytes holds a complete read (at most O3_ART_MAX bytes); NONE: the file holds no sprite (shorter than
// any); CARD: no heap for the copy, so each draw reads the card; FAILED: the open or the read failed, so the page draws
// the rectangles and tries again at its next entry (o3ArtRetry), never at each redraw.
enum { O3_ART_UNREAD, O3_ART_KEPT, O3_ART_NONE, O3_ART_CARD, O3_ART_FAILED };
static struct {
    uint8_t* bytes;
    uint32_t size;
    uint8_t state;
} o3ArtFile;

// The page's entry (o3Keys): a failed read is tried again.
static O3_CODE void o3ArtRetry(void) {
    if (o3ArtFile.state == O3_ART_FAILED) o3ArtFile.state = O3_ART_UNREAD;
}

// The picture: a miniature of the game, drawn instead of a description in text. Each
// little screen is the console's at 1/5: the top 80x48, the bottom 64x48. What the game shows there is drawn from
// rectangles in the game's own picture at 1/5 (320x240 as 64x48, centred on the wider top screen), in the game's
// colours: the SOUL's red, the HP bar's yellow, the buttons' orange, white on black.
// A rectangle's kind: its colour (o3Pal), its part of the game (the bit of a screen's parts that draws it), and
// O3_HOLLOW for its outline alone.
enum { O3_BLACK, O3_WHITE, O3_GREY, O3_RED, O3_YELLOW, O3_ORANGE, O3_WALL, O3_FLOOR, O3_HAIR, O3_SKIN, O3_SHIRT,
       O3_STRIPE, O3_COLOUR = 0x0F, O3_HOLLOW = 0x80 };
// The parts: the line between the two consoles (the picture's own frame draws it), the room and the player, the
// dialogue box, the log (Debug's Stats and log), the enemy, the battle box with the SOUL, the HP line and the buttons.
enum { O3_P_LINE, O3_P_ROOM, O3_P_TEXT, O3_P_LOG, O3_P_ENEMY, O3_P_BOX, O3_P_HUD };
// A screen's parts as bits, and O3_MOVED: the parts at their place away from the whole game's picture (o3Moved).
enum { O3_MOVED = 0x80 };
#define O3_BIT(part) (1u << (part))
#define O3_K(part, colour) ((part) << 4 | (colour))
// The colours as the game's own frames have them (5:6:5): the buttons' orange, the HP bar's yellow, the SOUL's red,
// and for Walking a wall, a floor and the player's four colours from the game's first rooms.
const uint16_t o3Pal[] UT_COLD_RODATA(opt3ds) = { 0x0000, 0xFFFF, 0x8410, 0xF800, 0xFFE0, 0xFBC5, 0x818F, 0xA254,
                                                  0x3882, 0xFE22, 0x6D3B, 0xE05E };
// The frames: x, y, half the width, height. The picture's own, then Walking's two screens and Fights' two. The page's
// fifth row (stylus2's SOUL control, gone since followgone) put the picture's top at 86 and its screens at 89 and 139.
const uint8_t o3Frames[] UT_COLD_RODATA(opt3ds) = { 11, 86, 149, 122, 45, 89, 40, 48, 53, 139, 32, 48,
                                                    194, 89, 40, 48, 202, 139, 32, 48 };
// Rows down a part moves when it is drawn away from the whole game's picture: the dialogue box on the other screen
// is centred there (presentDialogue), 3DS Mode shows the box centred on the bottom screen, the HP line and the buttons
// where they were, and the enemy alone in the middle of the top screen (this is the enemy drawn from rectangles,
// without art in the file: o3Screen).
const int8_t o3Moved[] UT_COLD_RODATA(opt3ds) = { 0, 0, -15, 0, 7, -8, 0 };
// The rectangles: left, top, right, bottom (in the game's picture at 1/5), kind. Drawn in this order. The player is
// 6x9, centred on the screen: hair, face, the shirt with its stripe, the legs apart. The table keeps its 36 rectangles
// (180 B): it is a fixed place in Old's AAC rodata, and its size is the drawing loop's bound.
//
const uint8_t o3Items[] UT_COLD_RODATA(opt3ds) = {
    32, 3, 32, 115, O3_K(O3_P_LINE, O3_GREY),
    6, 4, 57, 10, O3_K(O3_P_ROOM, O3_WALL),
    6, 11, 57, 41, O3_K(O3_P_ROOM, O3_FLOOR),
    29, 20, 34, 24, O3_K(O3_P_ROOM, O3_HAIR),
    30, 22, 33, 24, O3_K(O3_P_ROOM, O3_SKIN),
    29, 25, 34, 27, O3_K(O3_P_ROOM, O3_SHIRT),
    29, 26, 34, 26, O3_K(O3_P_ROOM, O3_STRIPE),
    30, 28, 30, 28, O3_K(O3_P_ROOM, O3_HAIR),
    33, 28, 33, 28, O3_K(O3_P_ROOM, O3_HAIR),
    4, 32, 59, 44, O3_K(O3_P_TEXT, O3_BLACK),
    3, 31, 60, 45, O3_K(O3_P_TEXT, O3_WHITE) | O3_HOLLOW,
    7, 35, 40, 35, O3_K(O3_P_TEXT, O3_WHITE),
    7, 38, 31, 38, O3_K(O3_P_TEXT, O3_WHITE),
    7, 41, 36, 41, O3_K(O3_P_TEXT, O3_WHITE),
    3, 4, 24, 4, O3_K(O3_P_LOG, O3_WHITE),
    3, 7, 36, 7, O3_K(O3_P_LOG, O3_WHITE),
    3, 10, 18, 10, O3_K(O3_P_LOG, O3_WHITE),
    27, 12, 36, 20, O3_K(O3_P_ENEMY, O3_WHITE),
    29, 14, 30, 15, O3_K(O3_P_ENEMY, O3_BLACK),
    33, 14, 34, 15, O3_K(O3_P_ENEMY, O3_BLACK),
    28, 21, 29, 21, O3_K(O3_P_ENEMY, O3_WHITE),
    34, 21, 35, 21, O3_K(O3_P_ENEMY, O3_WHITE),
    24, 24, 40, 37, O3_K(O3_P_BOX, O3_WHITE) | O3_HOLLOW,
    31, 28, 31, 28, O3_K(O3_P_BOX, O3_RED),
    33, 28, 33, 28, O3_K(O3_P_BOX, O3_RED),
    30, 29, 34, 30, O3_K(O3_P_BOX, O3_RED),
    31, 31, 33, 31, O3_K(O3_P_BOX, O3_RED),
    32, 32, 32, 32, O3_K(O3_P_BOX, O3_RED),
    3, 39, 9, 40, O3_K(O3_P_HUD, O3_WHITE),
    12, 39, 16, 40, O3_K(O3_P_HUD, O3_WHITE),
    25, 39, 31, 40, O3_K(O3_P_HUD, O3_YELLOW),
    34, 39, 41, 40, O3_K(O3_P_HUD, O3_WHITE),
    3, 42, 13, 45, O3_K(O3_P_HUD, O3_ORANGE) | O3_HOLLOW,
    18, 42, 28, 45, O3_K(O3_P_HUD, O3_ORANGE) | O3_HOLLOW,
    34, 42, 44, 45, O3_K(O3_P_HUD, O3_ORANGE) | O3_HOLLOW,
    50, 42, 60, 45, O3_K(O3_P_HUD, O3_ORANGE) | O3_HOLLOW,
};

static O3_CODE const char* o3Nth(uint32_t i) {
    const char* s = o3Text;
    for (; i != 0; i--) s += strlen(s) + 1;
    return s;
}

// The stylus rule (battletouch's name, its body one line): any stylus setting takes an Original fight to the
// touch screen, bsTouchOn's read outside a bench. The page's picture and Battles help read it.
O3_CODE bool CtrBattletouch_touchMoves(void) {
    return CtrBattletouch_modeNow() != CTR_BATTLETOUCH_OFF;
}

// The text's place in the menu's own settings (layout's reading, CtrLayout_places): a press changes them at once, and
// a refusal's revert goes into them too (CtrLayout_menuRefused). CtrLayout_otherText reads main's display instead,
// which takes the menu's settings only after the update that drew the page (main.c, MENU_ACTION_CHANGED), so a page
// drawn from it kept the old place until the next press redrew it.
static O3_CODE bool o3Other(const CtrMenu* menu) {
    CtrLayoutPlaces places;
    CtrLayout_places(&menu->settings, &places);
    return places.text == CTR_LAYOUT_OTHER;
}

// The Dialogue row's step: the other place, with the game on either screen. text_place's meaning, marked known from now
// on as an --ini line marks it (so the places read it with the game below too), and marked the player's; a
// refused place reverts (CtrLayout_menuRefused). The menu's save, and after a refused one the next, writes text_place
// with dialogue_bottom (CtrLayout_chainSaveEdits, in its own write): a
// dialogue_bottom = 1 from before text_place, hidden while the game is below (read as With the game until a
// text_place line says otherwise), keeps the bit at Other screen (the page reaches that state, so it
// closes it). No file call here: a press stays a menu frame (settings writes to a card took 953-1520 ms).
static O3_CODE void o3Dialogue(CtrMenu* menu) {
    CtrLayout_chainOverride(&menu->settings, o3Nth(o3Other(menu) ? O3_INI_WITH : O3_INI_OTHER), menu->caps);
    CtrLayout_textChosen();
}

// The player's game is below: layout's Dialogue box row is grey exactly then (the game below, or a battle's move up
// with the game below), as the main page's Game screen row then shows Bottom.
static O3_CODE bool o3Below(const CtrMenu* menu) {
    ObRow d;
    CtrLayout_optRow(menu, 0, O3_PARK, &d);
    return d.dis;
}

// ===[ presets ]===
//
// The main page's 3DS Options row shows a preset made from the three dials: Original (Dialogue with the game, Battles
// Original, Stylus Off), Dual Screen (Dialogue on the other screen, Battles 3DS Mode, Stylus Off), Dual + Stylus (the
// same with Menus and SOUL), else Custom, which only shows. 3DS Mode is either of its stored layouts. No settings line
// of its own: a settings.ini reads as its dials say.
// Left and Right step Original, Dual Screen and Dual + Stylus, wrapping (from Custom, Right goes to Original and Left to
// Dual + Stylus); A opens the dials' page. A step sets each dial that differs through the page's own setters (o3Dialogue,
// the Battles step with mfLayoutPick, bt.menuValue), so their saves, refusals and a battle's pending stars are theirs.
// The presets and their help are shared by the main row and the page's controls.
#define PR_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_presets")))
#define PR_RO __attribute__((section(".rodata_presets")))
enum { PR_ORIGINAL, PR_DUAL, PR_STYLUS, PR_CUSTOM, PR_STEPS = PR_CUSTOM };
// The presets' values and help lines (each line 43 cells at most: the help line's x 12 to the frame), in that order.
static const char prValues[] PR_RO = "< Original >\0< Dual Screen >\0< Dual + Stylus >\0< Custom >";
static const char prHelps[] PR_RO = "Nothing added. The game as on PC.\0"
                                    "Dialogue on its own screen, fights on both.\0"
                                    "Dual Screen, plus touch menus and SOUL.\0"
                                    "Your own mix. A changes each setting.";

static PR_CODE const char* prNth(const char* s, uint32_t i) {
    for (; i != 0; i--) s += strlen(s) + 1;
    return s;
}

static BT_FG_CODE uint32_t prPreset(const CtrMenu* menu) {
    bool other = o3Other(menu), split = CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL;
    int32_t mode = CtrBattletouch_mode();
    if (other != split) return PR_CUSTOM;
    if (mode == CTR_BATTLETOUCH_OFF) return other ? PR_DUAL : PR_ORIGINAL;
    return other && mode == CTR_BATTLETOUCH_MENUS_SOUL ? PR_STYLUS : PR_CUSTOM;
}

// The preset's Dialogue: the page's step when the place differs; Original also clears a dialogue_bottom = 1 from before
// text_place that the game below hides (read as With the game, CtrLayout_places), so Game screen Top later keeps With
// the game. The save then writes text_place = 0 with dialogue_bottom, the player's (CtrLayout_chainSaveEdits).
static PR_CODE void prDialogue(CtrMenu* menu, bool other) {
    if (o3Other(menu) != other) o3Dialogue(menu);
    else if (!other && menu->settings.dialogueBottom) {
        CtrLayout_chainOverride(&menu->settings, o3Nth(O3_INI_WITH), menu->caps);
        CtrLayout_textChosen();
    }
}


static BT_FG_CODE CtrMenuAction prStep(CtrMenu* menu, bool right) {
    uint32_t from = prPreset(menu), to;
    if (from == PR_CUSTOM) to = right ? PR_ORIGINAL : PR_STYLUS;
    else to = (from + (right ? 1u : PR_STEPS - 1u)) % PR_STEPS;
    bool dual = to != PR_ORIGINAL;
    prDialogue(menu, dual);
    if ((CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL) != dual) {
        CtrBattlesplit_setSetting(dual ? CTR_BATTLE_LAYOUT_A : CTR_BATTLE_LAYOUT_ORIGINAL);
        if (bt.runner != nullptr) mfLayoutPick(bt.runner->renderer);
    }
    bt.menuValue = (int8_t) (to == PR_STYLUS ? CTR_BATTLETOUCH_MENUS_SOUL : CTR_BATTLETOUCH_OFF);
    CtrOptbattle_state.dirty = true;
    menu->edited = true;
    return MENU_ACTION_CHANGED;
}

// The main page's row k: optmenu's row (with layout's note), or 3DS Options with its preset (a refusal's note in place
// of the preset's line, as the Dialogue box row had it).
static PR_CODE void o3MainRow(const CtrMenu* menu, uint32_t k, ObRow* r) {
    uint32_t id = o3Order[k];
    if (id != O3_PARK) {
        CtrLayout_optRow(menu, 0, id, r);
        return;
    }
    uint32_t preset = prPreset(menu);
    const char* note = CtrLayout_menuNoteFor(CTR_LAYOUT_ROW_TEXT);
    r->dis = false;
    r->label = o3Nth(O3_LBL);
    r->value = prNth(prValues, preset);
    r->help = note != nullptr ? note : prNth(prHelps, preset);
}

// The page's row i. Dialogue shows the place the menu's settings give (o3Other), as the picture does.
static O3_CODE bool o3SoulEnabled(void) {
    return CtrBattletouch_mode() == CTR_BATTLETOUCH_MENUS_SOUL;
}

// ghostopt: the page's rows from the top, Ghost SOUL fourth while Stylus is Menus and
// SOUL, else no row there and Back moves up.
//
bool CtrBattletouch_ghostShown(void);
void CtrBattletouch_setGhostShown(bool shown);
static O3_CODE uint32_t o3PageRows(void) {
    return o3SoulEnabled() ? 5u : 4u;
}

// The id of the page's row k from the top, and the place from the top of the row with this id.
static O3_CODE uint32_t o3PageAt(uint32_t k) {
    return k < O3_PAGE_BACK ? k : k == O3_PAGE_BACK && o3SoulEnabled() ? (uint32_t) O3_PAGE_GHOST : O3_PAGE_BACK;
}

static O3_CODE uint32_t o3PagePlace(uint32_t id) {
    return id < O3_PAGE_BACK ? id : id == O3_PAGE_GHOST ? (uint32_t) O3_PAGE_BACK : o3PageRows() - 1u;
}

static O3_CODE int32_t o3PageRowY(uint32_t id) {
    enum { BACK_UNDER_GHOST = 69 }; // Back's y under SOUL control before followgone
    return id == O3_PAGE_BACK && o3SoulEnabled() ? BACK_UNDER_GHOST : o3PageY[id];
}

static BT_FG_CODE void o3PageRow(const CtrMenu* menu, uint32_t i, ObRow* r) {
    static const char topBattle[] __attribute__((section(".rodata_uifix5"))) = "The whole battle stays on top.";
    static const char topMenus[] __attribute__((section(".rodata_uifix5"))) =
        "Menus on the touch screen, fight on top.";
    r->dis = false;
    r->value = o3Nth(O3_EMPTY);
    const char* note = CtrLayout_menuNoteFor(CTR_LAYOUT_ROW_TEXT);
    if (i == O3_PAGE_DIALOGUE) {
        bool other = o3Other(menu);
        r->label = o3Nth(O3_LBL_DIALOGUE);
        r->value = o3Nth(other ? O3_OTHER : O3_WITH);
        r->help = note != nullptr ? note : o3Nth(!other ? O3_HLP_WITH : o3Below(menu) ? O3_HLP_TOP : O3_HLP_BOTTOM);
    } else if (i == O3_PAGE_BATTLES) {
        bool split = CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL;
        r->label = o3Nth(O3_LBL_BATTLES);
        r->value = obNth(split ? OB_SPLIT : OB_ORIGINAL);
        if (note != nullptr) r->help = note;
        else if (split) r->help = obNth(OB_HLP_SPLIT);
        else if (o3Below(menu)) r->help = o3Nth(O3_HLP_TOUCH);
        else r->help = o3SoulEnabled() ? topMenus : topBattle;
    } else if (i == O3_PAGE_STYLUS) {
        uint32_t mode = (uint32_t) CtrBattletouch_mode();
        r->label = o3Nth(O3_LBL_STYLUS);
        r->value = obNth(OB_OFF + mode);
        r->help = mode == CTR_BATTLETOUCH_MENUS_SOUL ? btHintTrackpad : obNth(OB_HLP_OFF + mode);
    } else if (i == O3_PAGE_GHOST) {
        static const char ghostLabel[] = "Ghost SOUL", ghostOn[] = "< On >", ghostOff[] = "< Off >";
        static const char ghostOnHelp[] = "A faint SOUL shows where the pen aims.";
        static const char ghostOffHelp[] = "No faint SOUL. The stylus steers the same.";
        bool shown = CtrBattletouch_ghostShown();
        r->label = ghostLabel;
        r->value = shown ? ghostOn : ghostOff;
        r->help = shown ? ghostOnHelp : ghostOffHelp;
    } else {
        r->label = o3Nth(O3_LBL_BACK);
        r->help = o3Nth(O3_HLP_BACK);
    }
}

// The page's keys. B, and A on Back: the main page, the cursor on 3DS Options. Up and Down wrap only on a press: a held
// key's repeat (optHoldTick: the key still held, not newly down) stops at the list's end, with no sound.
static BT_FG_CODE CtrMenuAction o3PageKeys(CtrMenu* menu, u32 down, u32 folded) {
    ObState* o = &CtrOptbattle_state;
    uint32_t row = btm.pageRow;
    if (row == O3_PAGE_GHOST && !o3SoulEnabled()) row = O3_PAGE_BACK; // its row went with Stylus's Menus and SOUL
    if ((down & KEY_B) || (row == O3_PAGE_BACK && (down & KEY_A) && !(folded & 0xF0u))) {
        btm.onPage = false; // silent, as leaving any page (CtrMenuquiet_press)
        o->dirty = true;
        return MENU_ACTION_NONE;
    }
    u32 move = folded & (KEY_DUP | KEY_DDOWN);
    if (move != 0) {
        bool press = (CTR_MENU_FOLD(hidKeysDown()) & move) != 0 || (CTR_MENU_FOLD(hidKeysHeld()) & move) == 0;
        uint32_t at = o3PagePlace(row), rows = o3PageRows(), to = at;
        if (move & KEY_DUP) to = at != 0 ? at - 1u : press ? rows - 1u : at;
        else to = at + 1u != rows ? at + 1u : press ? 0u : at;
        if (to == at) return MENU_ACTION_NONE;
        btm.pageRow = (uint8_t) o3PageAt(to);
        o->dirty = true;
        CtrOptmenu_pressSound();
        return MENU_ACTION_NONE;
    }
    int32_t dir = (folded & KEY_DRIGHT) ? 1 : ((folded & KEY_DLEFT) ? -1 : 0);
    if ((dir == 0 && !(down & KEY_A)) || row == O3_PAGE_BACK) return MENU_ACTION_NONE;
    o->dirty = true;
    if (row == O3_PAGE_DIALOGUE) {
        o3Dialogue(menu);
    } else if (row == O3_PAGE_BATTLES) {
        // Original and 3DS Mode; layout takes or lets go the pair at once (battletouch18's step without Top screen).
        CtrBattlesplit_setSetting(CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL ? CTR_BATTLE_LAYOUT_ORIGINAL
                                                                                          : CTR_BATTLE_LAYOUT_A);
        if (bt.runner != nullptr) mfLayoutPick(bt.runner->renderer);
    } else if (row == O3_PAGE_GHOST) {
        // On and Off: Left, Right and A each turn it over. Only the picture changes, at once (a fight's too).
        CtrBattletouch_setGhostShown(!CtrBattletouch_ghostShown());
    } else {
        // Off, Menus and SOUL, Menus: Right and A forward, Left back; stored values 0, 2, 1 (battletouch's row).
        int32_t v = CtrBattletouch_mode() - (dir < 0 ? -1 : 1);
        bt.menuValue = (int8_t) (v > 2 ? 0 : (0 > v ? 2 : v));
    }
    menu->edited = true;
    return MENU_ACTION_CHANGED;
}

// The main page's keys and the page's (optKeysHeard's call; its sound for an action or a changed optmenu cursor, this
// code's for a press that changes only the page or its cursor).
static O3_CODE CtrMenuAction o3Keys(CtrMenu* menu, u32 down) {
    ObState* o = &CtrOptbattle_state;
    if (menu->page != MENU_PAGE_OPTIONS || CtrLegal_shown() || o->page != 0) return CtrOptbattle_keysOriginal(menu, down);
    if (o->cur[0] != O3_PARK) btm.onPage = false; // the menu's open ended the page
    u32 folded = CTR_MENU_FOLD(down);
    if (btm.onPage && !(down & KEY_SELECT)) return o3PageKeys(menu, down, folded);
    if (down & (KEY_SELECT | KEY_B)) return CtrOptbattle_keysOriginal(menu, down);
    if (folded & (KEY_DUP | KEY_DDOWN)) {
        // Up and Down wrap, and pass over grey rows (as optKeys).
        uint32_t k = 0;
        while (O3_ROWS - 1u > k && o3Order[k] != o->cur[0]) k++;
        for (uint32_t n = 0; O3_ROWS > n; n++) {
            if (folded & KEY_DUP) k = k == 0 ? O3_ROWS - 1u : k - 1u;
            else k = k + 1u == O3_ROWS ? 0u : k + 1u;
            ObRow r;
            o3MainRow(menu, k, &r);
            if (!r.dis) break;
        }
        o->cur[0] = o3Order[k];
        o->dirty = true;
        return MENU_ACTION_NONE;
    }
    if (o->cur[0] != O3_PARK) return CtrOptbattle_keysOriginal(menu, down);
    // 3DS Options opens its page on A (CtrOpt3ds_keys takes Left and Right for its preset first).
    if (!(down & KEY_A) && !(folded & KEY_DRIGHT)) return MENU_ACTION_NONE;
    btm.onPage = true;
    o3ArtRetry();
    btm.pageRow = 0;
    o->dirty = true;
    CtrOptmenu_pressSound();
    return MENU_ACTION_NONE;
}

// presets: on the main page's 3DS Options row Left and Right step its preset (o3Keys keeps A, which opens the page).
// Every other key is o3Keys' as before: B, SELECT, Up and Down, and the page's rows.
BT_FG_CODE CtrMenuAction CtrOpt3ds_keys(CtrMenu* menu, u32 down) {
    const ObState* o = &CtrOptbattle_state;
    u32 folded = CTR_MENU_FOLD(down);
    bool row = menu->page == MENU_PAGE_OPTIONS && !CtrLegal_shown() && o->page == 0 && o->cur[0] == O3_PARK &&
               !(down & (KEY_SELECT | KEY_B)) && !(folded & (KEY_DUP | KEY_DDOWN));
    if (row && !btm.onPage && !(down & KEY_A) && (folded & (KEY_DLEFT | KEY_DRIGHT)))
        return prStep(menu, (folded & KEY_DRIGHT) != 0);
    return o3Keys(menu, down);
}

// A rectangle on the page, filled or its outline alone (x across, y down; the framebuffer is the bottom screen's,
// column-major from the bottom).
static O3_CODE void o3Rect(uint16_t* fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t kind) {
    uint32_t col = o3Pal[kind & O3_COLOUR];
    for (int32_t x = x0; x1 >= x; x++) {
        uint16_t* column = fb + x * 240 + 239;
        if ((kind & O3_HOLLOW) != 0 && x != x0 && x != x1) {
            column[-y0] = (uint16_t) col;
            column[-y1] = (uint16_t) col;
            continue;
        }
        for (int32_t y = y0; y1 >= y; y++) column[-y] = (uint16_t) col;
    }
}

// The enemy from the game's own art (pixel art based on a real boss), where a screen's parts have it
// and loadscreen.bin has its two sprites: 254, the enemy alone on 3DS Mode's top screen, the file's first message, and
// 253, above the box in the whole battle, at the offset in the head's last field (tools/aot/loadscreen_art.py,
// pack_enemy and pack_undertale; the file's format: z_loadscreen.c, lsReadArt). A sprite's pixels are 5:6:5, column
// by column (0, black or clear, not drawn); its message's width field is 8 times its width and its height field twice
// its height, so 1-bit readers pass over it; its last field is its top row. Drawn at 1x, centred across the screen
// `f` (o3Frames). Anything else in the file (short, an offset out of range or off a 4-byte boundary, another target or
// format, a size that isn't whole or doesn't fit inside the frame with a row and a column to spare, pixels past what
// was read) leaves the enemy to the rectangles, which show. The parts left for the rectangles: all of them without
// the sprite. The file's bytes come from o3Art (tapstutter, with optart's code below): read once a session.
typedef uint16_t __attribute__((may_alias)) O3Pixel;
static const uint8_t* o3Art(uint8_t* read, uint32_t* size);
static O3_CODE uint32_t o3Enemy(uint16_t* fb, const uint8_t* f, uint32_t parts) {
    if ((parts & O3_BIT(O3_P_ENEMY)) == 0) return parts;
    uint8_t read[O3_ART_MAX] __attribute__((aligned(4)));
    uint32_t size, alone = (parts & O3_MOVED) != 0;
    const uint8_t* art = o3Art(read, &size);
    uint32_t at = size < 28 ? size : alone != 0 ? 20u : art[18] | (uint32_t) art[19] << 8;
    if ((at & 3u) != 0 || at + 8 > size) return parts; // the message's head inside what was read, 4-byte aligned
    const uint8_t* m = art + at;
    uint32_t wide = m[2] | (uint32_t) m[3] << 8, h = m[4] | (uint32_t) m[5] << 8, top = m[6] | (uint32_t) m[7] << 8;
    uint32_t w = wide / 8u, odd = (m[0] ^ (253 + alone)) | (m[1] ^ 16u) | (wide & 7u) | (h & 1u);
    h /= 2u;
    // Rows: the top in 1..height-2 and the foot above the frame's last row; columns: a column to spare each side.
    if (odd != 0 || w - 1u > 2u * f[2] - 3u || top - 1u >= f[3] - 2u || h - 1u >= f[3] - 1u - top ||
        at + 8 + 2 * w * h > size)
        return parts;
    uint16_t* column = fb + (f[0] + f[2] - (int32_t) (w / 2u)) * 240 + 239 - f[1] - (int32_t) top;
    for (const O3Pixel* p = (const O3Pixel*) (m + 8); w != 0; w--, column += 240) {
        uint16_t* to = column;
        for (const O3Pixel* end = p + h; p != end; p++, to--) {
            if (*p != 0) *to = *p;
        }
    }
    return parts & ~O3_BIT(O3_P_ENEMY);
}

// One frame of the picture (o3Frames) and the parts of the game it shows: white with any part, grey and empty with
// none (a screen the game leaves off). The enemy is the game's own sprite where the file has it (o3Enemy).
enum { O3_ORIGINAL_TOP = 0x100, O3_ORIGINAL_FIELD = 0x200 };

static void o3Screen(uint16_t* fb, uint32_t frame, uint32_t parts); // optart's, below o3Picture

static BT_UIFIX5 void o3ScreenLive(uint16_t* fb, uint32_t frame, uint32_t parts) {
    const uint8_t* f = &o3Frames[4u * frame];
    parts = o3Enemy(fb, f, parts);
    int32_t x = f[0], y = f[1];
    o3Rect(fb, x, y, x + 2 * f[2] - 1, y + f[3] - 1, (parts != 0 ? O3_WHITE : O3_GREY) | O3_HOLLOW);
    x += f[2] - 32; // the game's picture, 64 across, centred
    for (const uint8_t* it = o3Items; it != o3Items + sizeof(o3Items); it += 5) {
        uint32_t part = it[4] >> 4 & 7u;
        if ((parts >> part & 1u) == 0) continue;
        bool button = part == O3_P_HUD && it[1] >= 42;
        bool soul = part == O3_P_BOX && !(it[4] & O3_HOLLOW);
        if ((parts & O3_ORIGINAL_TOP) && (button || soul)) continue;
        uint32_t kind = it[4];
        if (parts & O3_ORIGINAL_FIELD) {
            if (soul || (part == O3_P_HUD && !button)) continue;
            if (part == O3_P_BOX) kind = O3_HOLLOW | O3_GREY;
        }
        int32_t py = (parts & O3_MOVED) != 0 ? y + o3Moved[part] : y;
        o3Rect(fb, x + it[0], py + it[1], x + it[2], py + it[3], kind);
    }
}

// Walking and Fights: what each screen shows with these settings. Walking: the room on the game's screen, and the
// dialogue box there or on the other screen, which else shows Debug's log or stays off (a saved magnifier is Off,
// ctr_screens.c). Fights: 3DS Mode's enemy above and box below, or the whole battle on the game's screen.
// With Original on Top and Menus and SOUL, the trackpad turn: the battle on Top, the field below (o3Screen).
static BT_UIFIX5 void o3Picture(const CtrMenu* menu, uint16_t* fb) {
    bool below = o3Below(menu);
    uint32_t log = menu->settings.bottomMode == BOTTOM_MODE_CONSOLE ? O3_BIT(O3_P_LOG) : 0u;
    uint32_t game = O3_BIT(O3_P_ROOM) | O3_BIT(O3_P_TEXT), other = log;
    if (o3Other(menu)) {
        game = O3_BIT(O3_P_ROOM);
        other = O3_BIT(O3_P_TEXT) | O3_MOVED;
    }
    o3Screen(fb, 0, O3_BIT(O3_P_LINE));
    o3Screen(fb, 1, below ? other : game);
    o3Screen(fb, 2, below ? game : other);
    CtrOptmenu_text(fb, 85 - 7 * 7 / 2, 190, o3Nth(O3_WALKING), 0xFFFFu);
    uint32_t top = O3_BIT(O3_P_ENEMY) | O3_MOVED, bottom = O3_BIT(O3_P_BOX) | O3_BIT(O3_P_HUD) | O3_MOVED;
    if (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL) {
        uint32_t battle = O3_BIT(O3_P_ENEMY) | O3_BIT(O3_P_BOX) | O3_BIT(O3_P_HUD);
        // The free screen shows Debug's log as in play (Original keeps the fight on the Game screen, z_battlesplit.c's
        // bsTouchMode), but Menus and SOUL's twin on Top takes the Bottom (and on Bottom the Top is dark: o3Screen).
        top = below ? log : battle;
        bottom = below ? battle : log;
        if (!below && o3SoulEnabled()) {
            top |= O3_ORIGINAL_TOP;
            bottom = O3_BIT(O3_P_BOX) | O3_BIT(O3_P_HUD) | O3_ORIGINAL_FIELD;
        }
    }
    o3Screen(fb, 3, top);
    o3Screen(fb, 4, bottom);
    CtrOptmenu_text(fb, 234 - 6 * 7 / 2, 190, o3Nth(O3_FIGHTS), 0xFFFFu);
}

// ===[ optart: the real trackpad field, the SOUL, the ghost and the stylus ]===
// The screen (o3Screen): o3ScreenLive's drawing, then
// - with Original on Top and Menus and SOUL (the trackpad turn, the only place the field shows; the stylus steers
//   as Trackpad everywhere): the SOUL in the Top's box, and below the
//   buttons the field as the game draws it in the SOUL's turn (z_touch_original.c's CtrTouchOriginal_field): its line
//   at the ghost's CTR_BATTLETOUCH_AID_ALPHA over black (CtrTouchOriginal_fieldOpacity, so the two are
//   consistent; the page follows it), its padding CTR_TOUCH_ORIGINAL_FIELD_PAD at 1/5 from the screen's sides
//   and top and above the button row (the picture's row 42), its line 1 px (3 px at 1/5), with the red ghost SOUL at
//   CTR_BATTLETOUCH_AID_ALPHA over its black and the
//   stylus tapping it, the two together in the field's middle (each may sit off-centre);
// - on each Bottom screen while the stylus is on, a stylus tapping it: in every combination of the settings the pen does
//   something there (walking: touchui's text taps take the whole panel; fights: the menus, the SOUL, or the trackpad's
//   position-free taps on text and the FIGHT bar; Off: btMode() stops the touch read). Its tip is on what the pen acts
//   on: Menus and SOUL's SOUL in a fight (in the field its ghost), else the FIGHT
//   button, else Walking's dialogue box; where none of these is on the screen (a tap anywhere), low on the right.
// Its own appended late area (late_reserve.ld's .late.text.optart).
#define OA_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_optart")))
#define OA_RO __attribute__((section(".rodata_optart")))
#ifdef __arm__
// The shipped statics by their assembler names: no new call-graph edge into this file's statics.
void o3RectArt(uint16_t* fb, int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t kind) __asm__("o3Rect");
void o3ScreenOld(uint16_t* fb, uint32_t frame, uint32_t parts) __asm__("o3ScreenLive");
#else
#define o3RectArt o3Rect
#define o3ScreenOld o3ScreenLive
#endif
// The stylus, our own pixels: rows top to bottom, 0 clear, then oaInk's white, light, mid, dark grey and the HP bar's
// yellow (the tap's spark). The tip is the bottom row's third pixel; it leans up to the right, away from what it taps.
// The ghost's place in the field: OA_GHOST_DX/DY from the Top SOUL's, so that it and the stylus on it (the spark and
// the ghost's left edge to the pen's top right) are centred in the field together, to the half pixel.
enum { OA_STYLUS_W = 19, OA_STYLUS_H = 16, OA_GHOST_DX = -8, OA_GHOST_DY = -3 };
static const char oaStylus[] OA_RO = "0000000000000000444"
                                     "0000000000000004234"
                                     "0000000000000042340"
                                     "0000000000000423400"
                                     "0000000000004134000"
                                     "0000000000042340000"
                                     "0000000000423400000"
                                     "0000000004134000000"
                                     "0000000042340000000"
                                     "0000000423400000000"
                                     "0000004134000000000"
                                     "0000042340000000000"
                                     "0000423400000000000"
                                     "0004234000000000000"
                                     "0041400000000000000"
                                     "5010000000000000000";
static const uint16_t oaInk[] OA_RO = { 0xFFFF, 0xBDD7, 0x73AE, 0x4208, 0xFFE0 };
// Where the tip goes, in the game's picture at 1/5, first match of the screen's parts: the SOUL's right edge, so the
// spark lands on its middle and the pen leans away from it (Menus and SOUL only), the FIGHT button's middle, the
// dialogue box's; then a tap anywhere: inside the field with either padding, right of 3DS Mode's box and above its HP
// line.
static const uint8_t oaAim[] OA_RO = { O3_P_BOX, 34, 30, O3_P_HUD, 8, 43, O3_P_TEXT, 32, 38, O3_P_LINE, 46, 33 };
_Static_assert(sizeof oaStylus == OA_STYLUS_W * OA_STYLUS_H + 1, "the stylus's rows");

static OA_CODE void o3Screen(uint16_t* fb, uint32_t frame, uint32_t parts) {
    bool field = (parts & O3_ORIGINAL_FIELD) != 0, soul = CtrBattletouch_mode() == CTR_BATTLETOUCH_MENUS_SOUL;
    // Fights' Top with the log is Original's free screen with the game on Bottom. Menus and SOUL's encounter claims
    // it there (ctr_midfight.c's afterStep; z_layout.c's CtrLayout_setOriginalBottom darkens it): off, no log.
    if (frame == 3 && (parts & O3_BIT(O3_P_LOG)) != 0 && soul) parts = 0;
    o3ScreenOld(fb, frame, field ? parts & ~O3_BIT(O3_P_BOX) : parts);
    const uint8_t* f = &o3Frames[4u * frame];
    int32_t x = f[0] + f[2] - 32, y = f[1]; // the game's picture, 64 across, centred
    enum { PAD = (CTR_TOUCH_ORIGINAL_FIELD_PAD + 2) / 5 };
    if (field) {
        // White at the aid's opacity over black, to 5:6:5 as the ghost's red (255 x 1/3 = 85: 10, 21, 10).
        uint16_t line = (uint16_t) ((uint32_t) (31.0f * CTR_BATTLETOUCH_AID_ALPHA) << 11 |
                                    (uint32_t) (63.0f * CTR_BATTLETOUCH_AID_ALPHA) << 5 |
                                    (uint32_t) (31.0f * CTR_BATTLETOUCH_AID_ALPHA));
        int32_t x0 = x + PAD, y0 = y + PAD, x1 = x + 63 - PAD, y1 = y + 41 - PAD;
        for (int32_t px = x0; x1 >= px; px++) fb[px * 240 + 239 - y0] = fb[px * 240 + 239 - y1] = line;
        for (int32_t py = y0; y1 >= py; py++) fb[x0 * 240 + 239 - py] = fb[x1 * 240 + 239 - py] = line;
    }
    if (parts & (O3_ORIGINAL_TOP | O3_ORIGINAL_FIELD)) {
        // The SOUL (5x5, centred at the game picture's 32, 30): the Top's in its box; the ghost OA_GHOST_DX/DY from
        // there, while Ghost SOUL is On (ghostopt; the stylus stays where it taps).
        uint16_t ghost = (uint16_t) ((uint32_t) (31.0f * CTR_BATTLETOUCH_AID_ALPHA) << 11);
        for (const uint8_t* it = o3Items; it != o3Items + sizeof(o3Items); it += 5) {
            if ((it[4] >> 4 & 7u) != O3_P_BOX || (it[4] & O3_HOLLOW) != 0) continue;
            if (!field) {
                o3RectArt(fb, x + it[0], y + it[1], x + it[2], y + it[3], it[4]);
                continue;
            }
            if (!CtrBattletouch_ghostShown()) break;
            for (int32_t px = x + it[0] + OA_GHOST_DX; x + it[2] + OA_GHOST_DX >= px; px++) {
                for (int32_t py = y + it[1] + OA_GHOST_DY; y + it[3] + OA_GHOST_DY >= py; py++)
                    fb[px * 240 + 239 - py] = ghost;
            }
        }
    }
    if ((frame == 2 || frame == 4) && CtrBattletouch_touchMoves()) {
        const uint8_t* a = oaAim + (soul ? 0 : 3);
        while (a[0] != O3_P_LINE && (parts >> a[0] & 1u) == 0) a += 3;
        int32_t dx = field ? OA_GHOST_DX : 0, dy = field ? OA_GHOST_DY : (parts & O3_MOVED) != 0 ? o3Moved[a[0]] : 0;
        int32_t x0 = x + a[1] + dx - 2, y0 = y + a[2] + dy - (OA_STYLUS_H - 1);
        const char* p = oaStylus;
        for (int32_t sy = 0; OA_STYLUS_H > sy; sy++) {
            for (int32_t sx = 0; OA_STYLUS_W > sx; sx++, p++) {
                if (*p != '0') fb[(x0 + sx) * 240 + 239 - (y0 + sy)] = oaInk[*p - '1'];
            }
        }
    }
}

// ===[ tapstutter: the enemy's file, read once ]===
// o3Enemy's bytes. Each draw of the 3DS Options page read loadscreen.bin from the card: its compose took 21-22 ms on
// the Old 3DS against 5.7 ms for the main page, 38-39 ms when both screens show the enemy, so a press on the page held
// a frame. The first draw that wants the enemy reads the file as before and keeps an exact-size heap copy of a
// complete read for the session (o3ArtFile; nothing for a player who never opens the page). A failed open or read
// keeps nothing: that draw shows the rectangles, and the page's next entry tries again. No copy (the heap full): every
// draw reads the card as before, logged once.
static const char oaArtCard[] OA_RO = "3DS Options: no heap for loadscreen.bin's %lu bytes; the page reads the card at "
                                      "each draw\n";

static OA_CODE const uint8_t* o3Art(uint8_t* read, uint32_t* size) {
    uint8_t state = o3ArtFile.state;
    *size = o3ArtFile.size;
    if (state == O3_ART_KEPT || state == O3_ART_NONE || state == O3_ART_FAILED) return o3ArtFile.bytes;
    const char* romfs = o3Nth(O3_ROMFS); // o3Text: "romfs", then O3_ART's path and O3_READ's mode
    CtrRomfs_init(romfs);
    FILE* file = fopen(romfs + sizeof("romfs"), romfs + sizeof("romfs") + sizeof("romfs:/loadscreen.bin"));
    bool failed = file == NULL;
    *size = 0;
    if (!failed) {
        uint32_t n = (uint32_t) fread(read, 1, O3_ART_MAX, file);
        failed = ferror(file) != 0; // a short count alone is the file's end: the whole file, or its first O3_ART_MAX
        fclose(file);
        if (!failed) *size = n;
    }
    if (state == O3_ART_CARD) return read;
    if (failed) {
        o3ArtFile.state = O3_ART_FAILED;
        return read;
    }
    if (*size < 28) { // the shortest file o3Enemy reads a sprite from
        o3ArtFile.state = O3_ART_NONE;
        return read;
    }
    uint8_t* kept = malloc(*size);
    if (kept == NULL) {
        o3ArtFile.state = O3_ART_CARD;
        logInfo(oaArtCard, (unsigned long) *size);
        return read;
    }
    memcpy(kept, read, *size);
    o3ArtFile.bytes = kept;
    o3ArtFile.size = *size;
    o3ArtFile.state = O3_ART_KEPT;
    return kept;
}

// The main page and the 3DS Options page, drawn off screen (optComposeShown's call): argui's frame, the line above the
// help, each row's label and value, the cursor's heart and help line (as optCompose); another page as before. Every
// row's help is one line.
BT_UIFIX5 __attribute__((optimize("Os"))) void CtrOpt3ds_compose(const CtrMenu* menu, uint16_t* fb) {
    const ObState* o = &CtrOptbattle_state;
    if (o->page != 0) {
        CtrOptbattle_composeOriginal(menu, fb);
        return;
    }
    CtrOptmenu_frame565(fb);
    bool page = btm.onPage && o->cur[0] == O3_PARK;
    uint32_t rows = page ? o3PageRows() : O3_ROWS, sel = page ? o3PagePlace(btm.pageRow) : 0;
    if (!page) {
        while (O3_ROWS - 1u > sel && o3Order[sel] != o->cur[0]) sel++;
    }
    for (uint32_t k = 0; rows > k; k++) {
        ObRow r;
        if (page) o3PageRow(menu, o3PageAt(k), &r);
        else o3MainRow(menu, k, &r);
        int32_t y = page ? o3PageRowY(o3PageAt(k)) : o3Y[k];
        uint32_t col = r.dis ? 0x8410u : (k == sel ? 0xFFE0u : 0xFFFFu);
        CtrOptmenu_text(fb, 24, y, r.label, col);
        CtrOptmenu_text(fb, 148, y, r.value, col);
        if (k == sel) {
            CtrOptmenu_text(fb, 11, y, o3Nth(O3_HEART), 0xF800u);
            void CtrOptmenu_helpText(uint16_t*, int32_t, int32_t, const char*, uint32_t);
            CtrOptmenu_helpText(fb, 12, 221, r.help, 0xFFFFu);
        }
    }
    if (page) o3Picture(menu, fb);
}

#include "ctr_midfight_opt3ds.inc"
#endif
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_touch_original.h"

static __attribute__((noinline, noipa, optimize("Os"), section(".text_touchorig")))
bool btOriginalSteeringTap(void) {
    return btMode() == CTR_BATTLETOUCH_MENUS_SOUL && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL;
}

__attribute__((noinline, noipa, optimize("Os"), section(".text_touchorig")))
bool CtrBattletouch_originalTrackpad(void) {
    return btOriginalSteeringTap();
}

// Read the same native owners as the pen path, before any screen mapping.
__attribute__((noinline, noipa, optimize("Os"), section(".text_touchorig")))
CtrOriginalScene CtrBattletouch_originalScene(Runner* runner, bool entering) {
    static const char groupName[] __attribute__((section(".rodata_touchorig"))) = "battlegroup";
    CtrOriginalScene scene = {0};
    VMContext* vm = runner->vmContext;
    if (bt.names == nullptr || bt.names->namesFor != runner->dataWin || !bt.names->named ||
        vm == nullptr || vm->globalScopeInstance == nullptr || runner->instancesByObject == nullptr) return scene;

    bool controller = btFirst(runner, bt.names->obj[O_BC]) != nullptr;
    if (controller || entering) {
        ptrdiff_t slot = shgeti(vm->varNameMap, (char*) groupName);
        if (slot >= 0) {
            const RValue* value = btSlot4(&vm->globalScopeInstance->selfVars, vm->varNameMap[slot].value);
            int32_t group = btInt(value, -1, false);
            scene.needsVramProof = group == 255 || group == 256 || (group >= 87 && group <= 90);
        }
    }
    if (btOmRoom(runner, bt.live)) {
        scene.steering = btOmHeart(runner, bt.live) != nullptr;
        return scene;
    }
    if (btChHeart(runner, bt.live) != nullptr || btSceneHeart(runner, btSceneKind(runner)) != nullptr) {
        scene.steering = true;
        return scene;
    }
    if (!controller) return scene;
    int32_t phase = CtrBattletouch_originalPhase(runner);
    // FIGHT sets myfight to 1 and leaves mnfight at 0 while the timing bar is live.
    scene.menuBox = phase == 0;
    scene.steering = phase == 2 && CtrBattletouch_soulSteered(runner);
    return scene;
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// ===[ the FPS counter on the Debug page ]===
// The FPS counter is in the Debug menu and stays as configurable as it was on the main page. The main
// page has no FPS counter row (O3_ORDER); the Debug page lists it after Stats and log: optmenu's own row (its
// label, its value with the ">" and its help), whose A or Right opens optmenu's FPS counter page as the main page's
// row did, unchanged, with its settings and their saving (fps_counter, fps_size, fps_screen). That page's Back and B
// come back here, onto the row. Debug's other rows (Stats and log, the lab builds' Performance test, Back) and the
// page's B and SELECT stay optmenu's, through the 3DS Options keys as before; this code takes Up and Down and the FPS
// counter row, and draws the page as optmenu draws one (its frame, rows, heart and help line). The cursor is optmenu's
// Debug cursor, the FPS counter row the index after optmenu's Debug rows, so optmenu's held-key repeat still ends at
// Stats and log and at Back. ctr_midfight_opt3ds.inc's keys and compose call these in place of the 3DS Options keys
// and compose, so in a battle a change is starred on this row (and on the main page's Debug row) and kept for the
// battle's end as before. Menu code only (the options menu open); its own appended section.
#define U3_MENU_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_uifix3")))
#define U3_MENU_RO __attribute__((section(".rodata_uifix3")))
enum { U3_PAGE_MAIN, U3_PAGE_FPS, U3_PAGE_DEBUG }; // ctr_optmenu.c's OPT_PAGE_* (checked at its end)
// CtrOptmenu_debugRows (ctr_optmenu.c's end): OPT_DEBUG_LOG, _PERF, _BACK, _COUNT, OPT_MAIN_FPS, OPT_MAIN_DEBUG.
enum { U3_LOG, U3_PERF, U3_BACK, U3_FPS, U3_MAIN_FPS, U3_MAIN_DEBUG };
extern const uint8_t CtrOptmenu_debugRows[6];
// The rows' y, top to bottom: Stats and log and the FPS counter (the settings), the Performance test (lab builds), Back.
static const uint8_t u3DebugY[4] U3_MENU_RO = { 8, 22, 42, 62 };
static const char u3Heart[] U3_MENU_RO = "\x01";
CtrMenuAction __real_CtrOpt3ds_keys(CtrMenu* menu, u32 down);
void __real_CtrOpt3ds_compose(const CtrMenu* menu, uint16_t* fb);
void CtrLayout_optRow(const void* menu, uint32_t page, uint32_t i, void* row);

// The Debug page's rows, top to bottom, as optmenu's Debug cursor values (the FPS counter's: U3_FPS's): how many.
static U3_MENU_CODE uint32_t u3DebugRows(uint8_t* rows) {
    const uint8_t* id = CtrOptmenu_debugRows;
    uint32_t n = 0;
    rows[n++] = id[U3_LOG];
    rows[n++] = id[U3_FPS];
    if (id[U3_PERF] < id[U3_FPS]) rows[n++] = id[U3_PERF];
    rows[n++] = id[U3_BACK];
    return n;
}

// The Debug page's keys, else the 3DS Options keys (and the FPS counter page's way back to this page).
U3_MENU_CODE CtrMenuAction CtrOpt3ds_debugKeys(CtrMenu* menu, u32 down) {
    ObState* o = &CtrOptbattle_state;
    const uint8_t* id = CtrOptmenu_debugRows;
    bool options = menu->page == MENU_PAGE_OPTIONS && !CtrLegal_shown();
    uint8_t rows[4];
    uint32_t n = u3DebugRows(rows), k = 0;
    while (n - 1u > k && rows[k] != o->cur[U3_PAGE_DEBUG]) k++;
    u32 folded = CTR_MENU_FOLD(down);
    if (!options || o->page != U3_PAGE_DEBUG || (down & (KEY_SELECT | KEY_B)) || (rows[k] != id[U3_FPS] &&
                                                                                 !(folded & (KEY_DUP | KEY_DDOWN)))) {
        uint8_t page = o->page;
        if (options && page == U3_PAGE_DEBUG) o->cur[U3_PAGE_DEBUG] = rows[k];
        CtrMenuAction action = __real_CtrOpt3ds_keys(menu, down);
        // The FPS counter page's Back or B (optmenu's: the main page, its cursor on that page's old row) come here.
        if (options && page == U3_PAGE_FPS && o->page == U3_PAGE_MAIN) {
            o->page = U3_PAGE_DEBUG;
            o->cur[U3_PAGE_DEBUG] = id[U3_FPS];
            o->cur[U3_PAGE_MAIN] = id[U3_MAIN_DEBUG];
        }
        return action;
    }
    o->dirty = true;
    if (folded & (KEY_DUP | KEY_DDOWN)) {
        // As optKeys: a press wraps (a held key's repeat ends at the list's ends: optHoldMoves).
        if (folded & KEY_DUP) k = k == 0 ? n - 1u : k - 1u;
        else k = k + 1u == n ? 0u : k + 1u;
        o->cur[U3_PAGE_DEBUG] = rows[k];
        return MENU_ACTION_NONE;
    }
    // The FPS counter row: A or Right open its page, as the main page's row did (optActivate).
    int32_t dir = (folded & KEY_DRIGHT) ? 1 : ((folded & KEY_DLEFT) ? -1 : 0);
    if ((dir != 0 || (down & KEY_A)) && dir >= 0) o->page = U3_PAGE_FPS;
    return MENU_ACTION_NONE;
}

// The Debug page, drawn as optmenu draws a page (optCompose), else the 3DS Options compose.
U3_MENU_CODE void CtrOpt3ds_debugCompose(const CtrMenu* menu, uint16_t* fb) {
    const ObState* o = &CtrOptbattle_state;
    if (o->page != U3_PAGE_DEBUG) {
        __real_CtrOpt3ds_compose(menu, fb);
        return;
    }
    CtrOptmenu_frame565(fb);
    const uint8_t* id = CtrOptmenu_debugRows;
    uint8_t rows[4];
    uint32_t n = u3DebugRows(rows);
    for (uint32_t k = 0; n > k; k++) {
        ObRow r;
        bool fps = rows[k] == id[U3_FPS], sel = rows[k] == o->cur[U3_PAGE_DEBUG];
        if (fps) CtrLayout_optRow(menu, U3_PAGE_MAIN, id[U3_MAIN_FPS], &r);
        else CtrLayout_optRow(menu, U3_PAGE_DEBUG, rows[k], &r);
        int32_t y = u3DebugY[k];
        uint32_t col = r.dis ? 0x8410u : (sel ? 0xFFE0u : 0xFFFFu);
        CtrOptmenu_text(fb, 24, y, r.label, col);
        CtrOptmenu_text(fb, 148, y, r.value, col);
        if (sel) {
            CtrOptmenu_text(fb, 11, y, u3Heart, 0xF800u);
            CtrOptmenu_text(fb, 12, 221, r.help, 0xFFFFu);
        }
        // In a battle, the counter's pending change is starred here (mfPendingSubpage stars Stats and log).
        if (fps && CtrMidfight_active.phase && (CtrMidfight_active.pending & (MF_FPS_ON | MF_FPS_SCREEN | MF_FPS_SIZE)))
            CtrMidfight_markRow(fb, y, sel);
    }
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_STEERED_SCENE_ROUTE)
// Read the same live heart as the steering path. The alias keeps a new caller out of its compiler call graph.
Instance* btHintSceneHeart(Runner* runner, int32_t kind) __asm__("btSceneHeart");
BT_HI_CODE int32_t Battletouch_hintIntro(Runner* runner) {
    if (btSceneKind(runner) != BT_SCENE_OPENING) return BT_HINT_NORMAL;
    return btHintSceneHeart(runner, BT_SCENE_OPENING) != nullptr ? BT_HINT_INTRO_MOVE : BT_HINT_INTRO_WAIT;
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// ===[ Original's twin: when it is up, and its view ]===
// Original with the game on Top and Menus and SOUL draws the stock battle menu again on the lower screen (the twin,
// CtrLayout_originalTwin). twinone (below) gives take2 the twin's view, so its menus are 3DS mode's.
#define BT_TWIN_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_twintap")))

int32_t btTwinLookMenu(Runner* runner, TouchMenu* m, int32_t* slot) __asm__("btLookMenu");
bool CtrLayout_originalTwin(const Renderer* renderer);

// Original with the stylus on, the names bound to this data file.
static BT_TWIN_CODE bool btTwinOriginal(const Runner* runner) {
    const BtNames* names = bt.names;
    return names != nullptr && names->named && names->namesFor == runner->dataWin && CtrBattletouch_mode() != 0
           && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL;
}

#ifdef CTRPORT_TOUCH_TEST
// For btTestView: Original's stylus is on and the battle is in a menu.
static BT_TWIN_CODE bool btTwinMenuOwned(Runner* runner) {
    TouchMenu m BT_MENU8;
    int32_t slot;
    if (!btTwinOriginal(runner)) return false;
    btTwinLookMenu(runner, &m, &slot);
    return m.ctx == TOUCH_CTX_MENU;
}
#endif

// The lower screen's view of the menu: the twin shows the room's view (or the room) scaled to the screen's width
// (CtrRenderer_originalTwinViews).
static BT_TWIN_CODE bool btTwinView(Runner* runner, CtrBottomView* out) {
    bool twin = CtrLayout_originalTwin(runner->renderer);
    if (!CtrTouchOriginal_menuTaps(CtrBattletouch_mode(), true, CtrScreens_onBottom, twin)) return false;
    if (runner->viewsEnabled && runner->views[0].enabled) {
        GMLCamera* cam = Runner_getCameraForView(runner, 0);
        if (cam == nullptr || cam->viewWidth <= 0) return false;
        *out = (CtrBottomView) {cam->viewX, cam->viewY, (float) cam->viewWidth / 320.0f};
    } else {
        if (runner->currentRoom == nullptr) return false;
        *out = (CtrBottomView) {0.0f, 0.0f, (float) runner->currentRoom->width / 320.0f};
    }
    return true;
}

#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// ===[ The lower screen follows the turn ]===
// The buttons stay on the lower screen for the whole fight, and the trackpad field's picture
// follows the turn or scene (only input follows the SOUL's lock). CtrMidfight_afterStep asks for the turn after each
// Step and keeps its choice here, in the stylus's heap state; the twin's draw routing and frame read it back
// (z_touch_original.c). All of it is in its own late area (.text_origfield).
#define BT_FIELD_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_origfield")))

BT_FIELD_CODE CtrOriginalTurn CtrBattletouch_turn(Runner* runner, CtrOriginalScene scene, bool sceneLive) {
    // Without the stylus's state (not allocated yet, or no names for this data file): no latch and no buttons, the
    // earlier picture (the field only while steering).
    CtrOriginalTurn turn = {.field = scene.steering};
    const BtLive* L = bt.live;
    const BtNames* names = bt.names;
    if (L == nullptr || names == nullptr || !names->named || names->namesFor != runner->dataWin) return turn;
    // The button row: FIGHT's drawn top, as btRead_menu reads the buttons.
    Instance** list = runner->instancesByObject != nullptr ? runner->instancesByObject[names->obj[O_FIGHTBT]] : nullptr;
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        const Instance* b = list[i];
        if (b->destroyed || !b->active) continue;
        float y = b->y;
        const DataWin* dw = runner->dataWin;
        if (b->spriteIndex >= 0 && (uint32_t) b->spriteIndex < dw->sprt.count)
            y -= (float) dw->sprt.sprites[b->spriteIndex].originY * b->imageYscale;
        turn.buttons = true;
        turn.buttonY = (int16_t) y;
        break;
    }
    // From the first steerable frame until the menu comes back (with buttons) or the scene ends (without).
    turn.field = scene.steering || (L->turn.field && (turn.buttons ? !scene.menuBox : sceneLive));
    return turn;
}

BT_FIELD_CODE void CtrBattletouch_setBelow(CtrOriginalLayout layout, CtrOriginalTurn turn) {
    BtLive* L = bt.live;
    if (L == nullptr) return;
    L->below = (uint8_t) layout;
    L->turn = turn;
}

// origfade: the top screen's box and SOUL opacity, and whether this frame fades at all, kept in BtLive's padding.
// In origfade's own part of the origfield area, after origfield's code, so origfield's functions keep their places.
#ifdef __3DS__
#define BT_FADE_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_origfade")))
#else
#define BT_FADE_CODE
#endif
BT_FADE_CODE void CtrBattletouch_setFade(uint8_t fade, bool noFade) {
    BtLive* L = bt.live;
    if (L == nullptr) return;
    L->fade = fade;
    L->noFade = noFade;
}

BT_FADE_CODE uint8_t CtrBattletouch_fade(void) {
    const BtLive* L = bt.live;
    return L != nullptr ? L->fade : 0;
}

BT_FADE_CODE bool CtrBattletouch_noFade(void) {
    const BtLive* L = bt.live;
    return L != nullptr && L->noFade;
}

BT_FADE_CODE bool CtrBattletouch_hasLive(void) {
    return bt.live != nullptr;
}

BT_FIELD_CODE CtrOriginalLayout CtrBattletouch_below(CtrOriginalTurn* turn) {
    const BtLive* L = bt.live;
    if (L == nullptr) {
        *turn = (CtrOriginalTurn) {0};
        return OT_LAYOUT_STOCK;
    }
    *turn = L->turn;
    return (CtrOriginalLayout) L->below;
}

#endif

#if defined(__3DS__) && defined(ENABLE_WAD16)
#define BT_SOULPICK_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_soulpick")))
// Free-SOUL Confirm: one relative stroke decision for Original and 3DS Mode. Menus-only retains mapped choices.
static BT_SOULPICK_CODE bool btSoulPickLegacyBox(Runner* runner, const Instance* button, float* box) {
    return btMode() != CTR_BATTLETOUCH_MENUS_SOUL && btOmBox(runner, button, box);
}

static BT_SOULPICK_CODE const Instance* btSoulPickLit(Instance** buttons) {
    const Instance* lit = nullptr;
    for (ptrdiff_t k = 0; k < arrlen(buttons); ++k) {
        const Instance* button = buttons[k];
        if (button->destroyed || !button->active || (int32_t) button->imageIndex != 1) continue;
        if (lit != nullptr) return nullptr;
        lit = button;
    }
    return lit;
}


// blocked: take2's BT_PICK_KEYS. A Confirm target and Omega's talk refuse any of them; defence speech only the skip
// zone's (BT_ZONE_KEYS), so a held or released arrow still dodges under the tap, as on the mapped Bottom.
static BT_SOULPICK_CODE uint32_t btSoulPickTap(Runner* runner, const BtLive* L, bool pen, bool penWas, uint32_t blocked) {
    if (penWas && originalTargetTap.target.runner == nullptr) return 0;
    CtrOriginalTarget target = {0};
    CtrBottomView view = {0.0f, 0.0f, 0.0f};
    bool omega = btOmRoom(runner, bt.live);
    bool speech = false;
    int32_t mode = btMode();
    bool steering = mode == CTR_BATTLETOUCH_MENUS_SOUL;
    bool tapAllowed = (blocked & BT_ZONE_KEYS) == 0;
    // Menus only can skip defence speech just as on a mapped Bottom. Only Menus and SOUL takes relative choices.
    bool defence = tapAllowed && mode != CTR_BATTLETOUCH_OFF && !omega && CtrBattletouch_originalPhase(runner) == 2;
    if ((tapAllowed && steering) || defence) {
        // omegatap: Omega's buttons take the pen-down itself (btReadOm), so no lift tap here as well.
        const Instance* heart = omega ? nullptr : btChHeart(runner, bt.live);
        const Instance* button = heart != nullptr ? btSoulPickLit(runner->instancesByObject[L->chButton]) : nullptr;
        if (!omega && heart == nullptr) {
            const Instance* fight = CtrTouchOriginal_escapeFight(runner);
            if (fight != nullptr) {
                Instance* soul = btDrFirst(runner, bt.names->obj[O_HEART]);
                if (soul != nullptr && btDrSelf(soul, S_MOVEMENT, 0) == 1) {
                    heart = soul;
                    button = fight;
                }
            }
        }
#ifdef CTRPORT_STEERED_SCENE_ROUTE
        if (!omega && heart == nullptr && btSceneKind(runner) == BT_SCENE_DATE) {
            heart = btSceneHeart(runner, BT_SCENE_DATE);
            // The native event tests the body parts and plays the sound of a miss.
            if (heart != nullptr) button = heart;
        }
#endif
        // A Confirm target owns the stroke even while a held arrow refuses it: speech never takes its place.
        if (steering && button != nullptr && blocked == 0) {
            target = (CtrOriginalTarget) {runner, runner->dataWin, runner->currentRoomIndex,
                                          heart->instanceId, button->instanceId};
        }
        // With no box on the Bottom (no view, or Original's live Trackpad), a relative stroke begins on the SOUL, so it
        // cannot reach the mapped speech skip zone without moving. Give a short stationary tap to the same
        // native writer and battle controller; a drag still steers. Z is fire in yellow defence, and
        // green's quick strokes turn the shield anywhere on the pad (greenswipe, Menus and SOUL only).
        if (button == nullptr && defence) {
            Instance* writer = btDrFirst(runner, bt.names->obj[O_WRITER]);
            Instance* bc = btDrFirst(runner, bt.names->obj[O_BC]);
            if (writer != nullptr && bc != nullptr
                && (CtrLayout_originalPadView(runner) || !CtrLayout_bottomView(runner, &view))) {
                Instance* h = btDrFirst(runner, bt.names->obj[O_HEART]);
                int32_t movement = h != nullptr ? btDrSelf(h, S_MOVEMENT, 0) : 0;
                bool yellow = movement == 1 && btDrSelfX(h, X_SHOT, 0) == 1;
                bool green = steering && movement == 3 && btDrFirst(runner, BTX->obj2[P_PURPLE]) == nullptr;
                if (!yellow && !green) {
                    target = (CtrOriginalTarget) {runner, runner->dataWin, runner->currentRoomIndex,
                                                  writer->instanceId, bc->instanceId};
                    speech = true;
                }
            }
        }
        // Flowey's talk while his heart still moves (his outburst of disbelief
        // after the last hit: Flowey's own writer, an OBJ_WRITER child) has no battle
        // controller, and btStoryKeyOm gives the pen-down to the moving heart. So the same short still tap goes to the
        // writer, on any picture; a drag still steers. Not a stroke whose pen-down pressed a lit button (L->tap).
        if (steering && omega && L->tap == 0 && blocked == 0) {
            Instance* moving = btOmHeart(runner, bt.live);
            Instance* writer = moving != nullptr ? btDrFirst(runner, bt.names->obj[O_WRITER]) : nullptr;
            if (writer != nullptr) {
                target = (CtrOriginalTarget) {runner, runner->dataWin, runner->currentRoomIndex,
                                              writer->instanceId, moving->instanceId};
                speech = true;
            }
        }
    }
    // Give Omega speech the menu's 4-panel-pixel jitter allowance, even if that already steers the red SOUL.
    // A longer drag cancels; other relative taps keep their existing travel limit. A flick never gets here (bjFlick).
    uint32_t key = CtrTouchOriginal_targetTap(&originalTargetTap, target.runner != nullptr ? &target : nullptr,
                                             pen, penWas, L->px, L->py, (uint32_t) runner->frameCount,
                                             omega && speech ? TOUCH_GROW / 2 : BT_TAP_PX, BT_TAP_FRAMES);
    if (key != 0 && speech && omega) {
        // A button may have moved under a still SOUL during the tap; the lift must not press it.
        return btOmButtonAt(runner, L, true, false) ? 0u : btOmWriterKey(runner);
    }
    return key != 0 && speech && btTyping(runner) ? key | TOUCH_KEY_X : key;
}
#endif

// ===[ greenswipe: the green SOUL's shield follows the pen's strokes ]===
//
// Every UNDERTALE build, release included: the Trackpad's green defence (Menus and SOUL, the Trackpad applied). The
// rule and its logic: ctr_touch_green.h. Here: the game's side of it, once a take, around btDrTake's call of btTake
// (before: the skip zone's tap is off while green is up; after: the step, and the pen handed to the red SOUL when
// green turns red under it), and the look. btDrView points the core's green follow at the SOUL itself (no arrow: the
// SOUL stays put). The reach and speed gate are the medium preset (8 px within 4 frames).
//
// The look: a ghost on the circle. The SOUL's own sprite and frame at the Trackpad ghost's
// opacity, drawn under the real SOUL in its own draw (CtrBattletouch_drawTrackpadSprite, so it blinks with a hurt and
// shakes with the screen), centred on the thin green circle the shield draws (the shield object's Draw: draw_circle
// at its x, y, radius GS_RING room px), at the angle of the last stroke that counted (reached the preset's reach: it
// turned the shield or kept it; ctr_touch_green.h's look vector), any angle, not snapped (the shield still snaps to
// four). Below the reach the pen never moves it (no jumping around the ring on a near-still pen).
// From a pen-down until a stroke counts, and after the buttons or the game turn the shield, it sits at the shield's
// facing. Pen up or a pause: no ghost.
//
// The log (CTRPORT_PEN_LOG builds, never a release): each green turn's start and end, and each change of the shield's
// facing with what turned it (pen, buttons or game), one line each, with the frame and the preset; a pen turn the game
// didn't take gets a line too.
//
// The fight gallery (z_fightgal.c, CTRPORT_GREENSWIPE_TEST from its CMake block; never a release) drives this same
// path: its L+R and panel switch the three presets and the look, and greenswipe_test.txt in the game folder plays a
// scripted pen through every green turn at the touch screen's own read (hidTouchRead is wrapped there), with a
// summary at each turn's end and pictures of the ghost on the circle on the first.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_touch_green.h"
#define GS_CODE BT_CODE5
#define GS_RO BT_RO5
#define GS_BSS BT_GHOST_BSS
#if defined(CTRPORT_PEN_LOG) || defined(CTRPORT_GREENSWIPE_TEST)
#define GS_LOG
#endif

// Small, medium, large: the reach and the speed gate grow together. The margin is 5 degrees in each
// (10 held the facing through deliberate swipes; tan 50 degrees). Medium is 8 px / 4 f
// and the default; only the gallery switches.
static const TouchGreenTune gsTunes[3] GS_RO = {
    {6, 3, 1.1917536f},  // 1 small: 6 px within 3 frames (2.0 px a frame)
    {8, 4, 1.1917536f},  // 2 medium: 8 px within 4 frames (2.0 px a frame), the default
    {11, 5, 1.1917536f}, // 3 large: 11 px within 5 frames (2.2 px a frame)
};
static const char gsIdealdir[] GS_RO = "idealdir";
#ifdef GS_LOG
static const char gsDirNames[5][6] GS_RO = {"?", "left", "right", "up", "down"};
static const char gsSources[3][8] GS_RO = {"pen", "buttons", "game"};
static const char gsStartLog[] GS_RO = "[greenswipe] f=%lu P%d green turn %u starts, shield %s%s\n";
static const char gsHeldNote[] GS_RO = " (pen held into it: a new stroke from where it is)";
static const char gsHeldOn[] GS_RO = ", pen held: the red SOUL's follow takes it, re-anchored on the SOUL";
static const char gsEmpty[] GS_RO = "";
// The core's state as green ends, before the handoff: its pen, its mode (ctr_touch_core.h: 1 waits for a lift,
// 6 follows) and the axes the buttons locked.
static const char gsEndLog[] GS_RO = "[greenswipe] f=%lu P%d green turn %u ends%s (core pen %d mode %d locked %u)\n";
static const char gsTurnLog[] GS_RO = "[greenswipe] f=%lu P%d shield %s -> %s (%s)\n";
static const char gsSwallowLog[] GS_RO = "[greenswipe] f=%lu P%d margin kept a move toward %s on the facing %s\n";
static const char gsMissLog[] GS_RO = "[greenswipe] f=%lu P%d pen turn %s not taken (shield %s)\n";
#endif

#ifdef CTRPORT_GREENSWIPE_TEST
static const char gsPresetNames[3][8] GS_RO = {"small", "medium", "large"};
static const char gsTestPath[] GS_RO = CTRPORT_GAME_DIR "/greenswipe_test.txt";
static const char gsModeR[] GS_RO = "r";
static const char gsLabelFmt[] GS_RO = "green P%d %s %dpx/%df";
static const char gsPresetLog[] GS_RO = "[greenswipe] f=%lu preset P%d %s: R %d px within %d frames, margin 5 deg\n";
static const char gsLookNames[2][20] GS_RO = {"A ghost on circle", "off"};
static const char gsLookFmt[] GS_RO = "look %s";
static const char gsLookLog[] GS_RO = "[greenswipe] f=%lu look %s\n";
static const char gsShotLog[] GS_RO = "[greenswipe] selftest shot f=%lu look %s stroke %d,%d ghost %.1f,%.1f centre %.1f,%.1f\n";
static const char gsTestLog[] GS_RO = "[greenswipe] selftest turn %u: pen turns left %u right %u up %u down %u angled %u, "
                                      "wrong %u, quiet turns %u, script %s\n";
static const char gsTestDone[] GS_RO = "done";
static const char gsTestCut[] GS_RO = "cut";
static const char gsTestOn[] GS_RO = "[greenswipe] selftest on (greenswipe_test.txt, script %s)\n";
static const char gsKeyLog[] GS_RO = "[greenswipe] selftest f=%lu D-pad Right %s\n";
static const char gsPanelLog[] GS_RO = "[greenswipe] selftest f=%lu panel asked open for %d frames, pen held\n";
static const char gsScriptNames[4][8] GS_RO = {"strokes", "wiggle", "handkey", "handcut"};

// The self-test's pen: segments of frames, each pen up or down moving (dx, dy) bottom px a frame. quiet: a segment
// whose pen must never turn the shield (a slow drift, a still press). want: the arrow a turn in it must be (its
// gsDirIndex; 5: up, the angled stroke, counted apart; 6: a wiggle, its move's sign alternating each frame; 7: the
// D-pad's Right held as well; 8: the gallery's panel asked open, GS_PANEL_FRAMES, with the pen held still under it).
// shot: a picture as it moves (the first green turn).
typedef struct {
    uint8_t frames;
    int8_t dx, dy;
    bool pen, quiet;
    uint8_t want;
    bool shot;
} GsSeg;
#define GS_PANEL_FRAMES 30
static const GsSeg gsScript[] GS_RO = {
    {20, 0, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false},     // a still pen (held in from red): no turn
    {3, 0, 0, true, false, 0, false}, {5, -6, 0, true, false, 1, false}, {3, 0, 0, true, false, 0, false},
    {6, 0, 0, false, false, 0, false},                                          // left
    {3, 0, 0, true, false, 0, false}, {5, 6, 0, true, false, 2, true}, {3, 0, 0, true, false, 0, false},
    {6, 0, 0, false, false, 0, false},                                          // right
    {3, 0, 0, true, true, 0, false}, {24, -1, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false}, // drift
    {3, 0, 0, true, false, 0, false}, {4, 0, -6, true, false, 3, true}, {4, 0, 6, true, false, 4, false},
    {3, 0, 0, true, false, 0, false}, {6, 0, 0, false, false, 0, false},       // up, then down, one stroke
    {12, 0, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false},        // a still press and lift: no turn
    {3, 0, 0, true, false, 0, false}, {5, 3, -5, true, false, 5, true}, {3, 0, 0, true, false, 0, false},
    {6, 0, 0, false, false, 0, false},                                          // NNE, 31 degrees off up: up
    {255, 0, 0, true, true, 0, false},                                          // held to the turn's end (gsHoldPen)
};
// greenswipe_test.txt starting "wiggle" (the buffer): the facing set by a stroke left, held with
// small wiggles for 2 s, then a swipe 90 degrees away (up), wiggles again, then 180 degrees away (down).
static const GsSeg gsWiggle[] GS_RO = {
    {20, 0, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false},     // a still pen (held in from red): no turn
    {3, 0, 0, true, false, 0, false}, {4, -5, 0, true, false, 1, false}, {3, 0, 0, true, false, 0, false}, // left
    {60, 2, 2, true, true, 6, false},                                       // wiggles, 2 s
    {4, 0, -5, true, false, 3, false}, {3, 0, 0, true, false, 0, false},   // up: 90 degrees away
    {40, 2, 2, true, true, 6, false},                                       // wiggles
    {4, 0, 5, true, false, 4, false}, {3, 0, 0, true, false, 0, false},    // down: 180 degrees away
    {6, 0, 0, false, false, 0, false}, {255, 0, 0, true, true, 0, false},  // lift, then held to the end
};
// "handkey" and "handcut" (one pen-down through green -> red): a stroke left, then the D-pad's Right
// held 4 frames with the pen still down (handkey) or the gallery's panel opened and closed over it (handcut), then a
// stroke up, and the pen held into whatever comes next (gsHoldPen: in a red defence, dragged right; the SOUL must
// follow).
static const GsSeg gsHandKey[] GS_RO = {
    {20, 0, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false},
    {3, 0, 0, true, false, 0, false}, {5, -6, 0, true, false, 1, false}, {3, 0, 0, true, false, 0, false}, // left
    {4, 0, 0, true, false, 7, false}, {3, 0, 0, true, false, 0, false},    // Right on the D-pad, the pen down
    {4, 0, -6, true, false, 3, false}, {3, 0, 0, true, false, 0, false},   // up
    {255, 0, 0, true, true, 0, false},                                      // held to the end
};
static const GsSeg gsHandCut[] GS_RO = {
    {20, 0, 0, true, true, 0, false}, {6, 0, 0, false, true, 0, false},
    {3, 0, 0, true, false, 0, false}, {5, -6, 0, true, false, 1, false}, {3, 0, 0, true, false, 0, false}, // left
    {1, 0, 0, true, true, 8, false}, {6, 0, 0, true, true, 0, false},      // the panel over a held pen
    {4, 0, -6, true, false, 3, false}, {3, 0, 0, true, false, 0, false},   // up
    {255, 0, 0, true, true, 0, false},                                      // held to the end
};
#define GS_SEGS ((int32_t) gs.segs)
#endif

static struct {
    TouchGreen g;
    uint8_t preset;             // the preset index minus one, mod 3 (zero: medium, the default)
    uint8_t look;               // 0 the ghost on the circle, 1 off (the gallery's switch)
    uint16_t frame, turns;      // frames into this green turn; green turns so far
    uint32_t facing, turn, out; // last take's: the game's facing, a pen turn, the arrows the game saw
    const Instance* heart;      // this take's look: drawn in this SOUL's draw (nullptr: nothing)
    uint32_t heartId;
    float ox, oy;               // the ghost's offset from the SOUL, room px
#ifdef CTRPORT_GREENSWIPE_TEST
    uint8_t test;               // 0 not asked yet, 1 off, 2 on
    bool inject, injected;      // the self-test's pen this take, and last take's
    int16_t tx, ty;             // its place
    uint16_t penTurns[5], wrong, quiet; // pen turns by want (left, right, up, down, angled), wrong ones, quiet ones
    char label[40], lookLabel[28];
    uint16_t hold;              // the pen held past green's end: frames, from 1 (0: none)
    uint16_t panelAt;           // the turn frame (plus one) whose panel segment asked the panel open (0: none)
    bool key, keyWas;           // this take's D-pad Right (a want 7 segment), and the last take's as the game got it
    const GsSeg* script;        // the script (gsScript, gsWiggle, gsHandKey or gsHandCut) and its segments
    uint8_t segs;
#endif
} gs GS_BSS;

static GS_CODE int32_t gsPreset(void) {
    return (gs.preset + 1) % 3;
}

#ifdef GS_LOG
static GS_CODE int32_t gsDirIndex(uint32_t key) {
    return key == TOUCH_KEY_LEFT ? 1 : key == TOUCH_KEY_RIGHT ? 2 : key == TOUCH_KEY_UP ? 3 : key == TOUCH_KEY_DOWN ? 4 : 0;
}
#endif

// A green defence under the Trackpad: Menus and SOUL, the drag scheme applied, the battle's defence, the green SOUL
// (movement 3, not confused) with the shield up. *shield: the shield's instance.
static GS_CODE bool gsGreen(Runner* runner, Instance** shield) {
    if (bt.names == nullptr || !bt.names->named || btDrMode() != 2) return false;
    if (CtrBattletouch_originalPhase(runner) != 2 || btDrFirst(runner, BTX->obj2[P_PURPLE]) != nullptr) return false;
    Instance* h = btDrFirst(runner, bt.names->obj[O_HEART]);
    if (h == nullptr || btDrSelf(h, S_MOVEMENT, 0) != 3 || btDrSelf(h, S_CONFUSE, 0) != 0) return false;
    *shield = btDrFirst(runner, BTX->obj2[P_SHIELD]);
    return *shield != nullptr;
}

// The shield's facing (its idealdir: the arrows' 0 left, 90 down, 180 right, 270 up) as its arrow, 0 when unknown.
static GS_CODE uint32_t gsFacing(Runner* runner, Instance* shield) {
    VMContext* vm = runner->vmContext;
    ptrdiff_t at = shgeti(vm->varNameMap, (char*) gsIdealdir);
    if (0 > at) return 0;
    switch (btDrInt(btSlot4(&shield->selfVars, vm->varNameMap[at].value), -1, false)) {
        case 0: return TOUCH_KEY_LEFT;
        case 90: return TOUCH_KEY_DOWN;
        case 180: return TOUCH_KEY_RIGHT;
        case 270: return TOUCH_KEY_UP;
        default: return 0;
    }
}

#define GS_RING 30.0f // the shield object's circle: draw_circle(x, y, r = 30, outline)

#ifdef CTRPORT_GREENSWIPE_TEST
// ===[ The gallery's switches and self-test (CTRPORT_GREENSWIPE_TEST: the fight gallery only) ]===

// The gallery's switch (L+R in play, a touch in its panel): the next preset, logged.
void CtrGreenswipe_cycle(uint32_t frame);
GS_CODE void CtrGreenswipe_cycle(uint32_t frame) {
    gs.preset = (uint8_t) ((gs.preset + 1) % 3);
    int32_t p = gsPreset();
    logInfo(gsPresetLog, (unsigned long) frame, (int) p + 1, gsPresetNames[p], (int) gsTunes[p].reach,
            (int) gsTunes[p].window);
}

// The panel's line: the preset in use.
const char* CtrGreenswipe_label(void);
GS_CODE const char* CtrGreenswipe_label(void) {
    int32_t p = gsPreset();
    snprintf(gs.label, sizeof(gs.label), gsLabelFmt, (int) p + 1, gsPresetNames[p], (int) gsTunes[p].reach,
             (int) gsTunes[p].window);
    return gs.label;
}

// The panel's touch on its right half: the look on or off, logged.
void CtrGreenswipe_cycleLook(uint32_t frame);
GS_CODE void CtrGreenswipe_cycleLook(uint32_t frame) {
    gs.look = (uint8_t) !gs.look;
    logInfo(gsLookLog, (unsigned long) frame, gsLookNames[gs.look]);
}

const char* CtrGreenswipe_lookLabel(void);
GS_CODE const char* CtrGreenswipe_lookLabel(void) {
    snprintf(gs.lookLabel, sizeof(gs.lookLabel), gsLookFmt, gsLookNames[gs.look & 1]);
    return gs.lookLabel;
}

// The self-test's ask for the gallery's panel (z_fightgal.c opens it and closes it after this many of its frames).
uint8_t CtrGreenswipe_testPanel GS_BSS;

// The self-test's segment index at this turn's frame, and the frame within it; -1 once the script is over.
static GS_CODE int32_t gsSegAt(uint16_t frame, int32_t* within) {
    int32_t at = frame;
    for (int32_t k = 0; GS_SEGS > k; k++) {
        if (gs.script[k].frames > at) {
            *within = at;
            return k;
        }
        at -= gs.script[k].frames;
    }
    return -1;
}

// The SOUL of a red or blue defence under the Trackpad, else nullptr.
static GS_CODE Instance* gsDefenceHeart(Runner* runner) {
    if (runner == nullptr || runner->vmContext == nullptr || bt.names == nullptr || !bt.names->named || btDrMode() != 2)
        return nullptr;
    if (CtrBattletouch_originalPhase(runner) != 2 || btDrFirst(runner, BTX->obj2[P_PURPLE]) != nullptr) return nullptr;
    Instance* h = btDrFirst(runner, bt.names->obj[O_HEART]);
    if (h == nullptr) return nullptr;
    int32_t m = btDrSelf(h, S_MOVEMENT, 0);
    return (m == 1 || m == 2) && btDrSelf(h, S_CONFUSE, 0) == 0 ? h : nullptr;
}

// The self-test's pen held through a switch (one pen-down for the whole fight). A green turn whose
// script ends holds the pen to its end; if green turns red with it still down, it stays down: still for GS_HOLD_STILL
// frames (the SOUL must not jump), then dragged right GS_HOLD_DRAG frames at 2 px a frame (the SOUL must follow), then
// still until the next green turn (its first segment holds it still: the shield must not turn), at most GS_HOLD_MOST.
#define GS_HOLD_STILL 10
#define GS_HOLD_DRAG 20
#define GS_HOLD_MOST 1200
static const char gsHoldLog[] GS_RO = "[greenswipe] selftest hold f=%lu frame %d %s soul %.1f,%.1f movement %d\n";
static const char gsHoldRed[] GS_RO = "red";
static const char gsHoldNone[] GS_RO = "no red/blue defence";

// The test pen while the hold goes on (gs.hold: frames since green ended under it, from 1). True when it holds.
static GS_CODE bool gsHoldPen(uint32_t* held) {
    if (gs.hold == 0 || !gs.injected) return gs.hold = 0, false;
    if (gs.hold > GS_HOLD_MOST) return gs.hold = 0, false;
    int32_t k = gs.hold++ - 1;
    Instance* h = gsDefenceHeart(bt.runner);
    if (k > GS_HOLD_STILL && GS_HOLD_STILL + GS_HOLD_DRAG >= k && h != nullptr) gs.tx = (int16_t) (gs.tx + 2);
    if (k == 0 || k == 1 || k == GS_HOLD_STILL || k == GS_HOLD_STILL + GS_HOLD_DRAG / 2 || k == GS_HOLD_STILL + GS_HOLD_DRAG + 2)
        logInfo(gsHoldLog, (unsigned long) bt.runner->frameCount, (int) k, h != nullptr ? gsHoldRed : gsHoldNone,
                h != nullptr ? (double) h->x : 0.0, h != nullptr ? (double) h->y : 0.0,
                h != nullptr ? (int) btDrSelf(h, S_MOVEMENT, 0) : -1);
    gs.inject = true;
    *held |= KEY_TOUCH;
    return true;
}

// ghostfree's self-test (Azahar only): ghostfree_test.txt in the game folder plays a pen in each red or blue defence
// under the Trackpad, the first two of them: pushed left past the wall, then up past the top (blue: past its highest
// jump), each held still while a picture is saved, with a log line of the SOUL, the ghost and the box's walls.
static const GsSeg gfScript[] GS_RO = {
    {15, 0, 0, false, false, 0, false},
    {3, 0, 0, true, false, 0, false}, {20, -4, 0, true, false, 0, false}, {8, 0, 0, true, true, 0, false},
    {10, 0, 0, false, false, 0, false}, // left
    {3, 0, 0, true, false, 0, false}, {20, 0, -4, true, false, 0, false}, {8, 0, 0, true, true, 0, false},
    {10, 0, 0, false, false, 0, false}, // up
};
static const char gfTestPath[] GS_RO = CTRPORT_GAME_DIR "/ghostfree_test.txt";
static const char gfShotLog[] GS_RO = "[ghostfree] shot f=%lu defence %u movement %d soul %.1f,%.1f ghost %.1f,%.1f "
                                      "ghost-of-this-soul %d walls %d,%d,%d,%d split %d\n";
static struct {
    uint8_t test;     // 0 not asked yet, 1 off, 2 on
    bool live;        // last take's: a red or blue defence
    uint8_t turns;    // defences so far
    uint16_t frame;   // frames into this one
} gf GS_BSS;
void CtrRenderer_requestScreenshot(Renderer* renderer);

// The test's pen this take (as greenswipe's: gs.inject and the wrapped hidTouchRead). True when it holds the pen.
static GS_CODE bool gfPen(uint32_t* held, uint32_t* down, bool on) {
    if (gf.test == 0) {
        FILE* f = fopen(gfTestPath, gsModeR);
        gf.test = f != nullptr ? 2 : 1;
        if (f != nullptr) fclose(f);
    }
    if (gf.test != 2 || !on) return false;
    Runner* runner = bt.runner;
    Instance* h = gsDefenceHeart(runner);
    if (h == nullptr) {
        gf.live = false;
        return false;
    }
    if (!gf.live) gf.turns++, gf.frame = 0;
    gf.live = true;
    if (gf.turns > 2) return false;
    int32_t at = gf.frame++, k = 0;
    for (; (int32_t) (sizeof(gfScript) / sizeof(gfScript[0])) > k && gfScript[k].frames <= at; k++) at -= gfScript[k].frames;
    if ((int32_t) (sizeof(gfScript) / sizeof(gfScript[0])) <= k || !gfScript[k].pen) return false;
    const GsSeg* s = &gfScript[k];
    if (!gs.injected) gs.tx = 160, gs.ty = (int16_t) (s == &gfScript[1] ? 120 : 160);
    gs.tx = (int16_t) (gs.tx + s->dx);
    gs.ty = (int16_t) (gs.ty + s->dy);
    if (s->quiet && at == 4) {
        // The renderer saves the frame drawn before this take: the pen held still at its farthest for 4 frames.
        CtrRenderer_requestScreenshot(runner->renderer);
        VMContext* vm = runner->vmContext;
        logInfo(gfShotLog, (unsigned long) runner->frameCount, (unsigned) gf.turns, (int) btDrSelf(h, S_MOVEMENT, 0),
                (double) h->x, (double) h->y, (double) btGhost.x, (double) btGhost.y,
                (int) (btGhost.id == h->instanceId), (int) btGet(vm, G_IDEALBORDER, 0, 0),
                (int) btGet(vm, G_IDEALBORDER, 2, 0), (int) btGet(vm, G_IDEALBORDER, 1, 0),
                (int) btGet(vm, G_IDEALBORDER, 3, 0), (int) CtrMidfight_splitShown());
    }
    gs.inject = true;
    if (!gs.injected) *down |= KEY_TOUCH;
    *held |= KEY_TOUCH;
    return true;
}

// The self-test's input this take, before btTake: its pen goes in as the panel's (KEY_TOUCH held, its place from the
// wrapped hidTouchRead), and a want 7 segment holds the D-pad's Right too (CtrGreenswipe_testKeys, in the latch's
// edges, where the pad's own keys come from). The pen holds still through a pause.
static GS_CODE uint32_t gsTestInput(uint32_t held, uint32_t* down, bool on) {
    gs.injected = gs.inject;
    gs.inject = false;
    if (gs.test == 0) {
        FILE* f = fopen(gsTestPath, gsModeR);
        gs.test = f != nullptr ? 2 : 1;
        gs.script = gsScript, gs.segs = (uint8_t) (sizeof(gsScript) / sizeof(gsScript[0]));
        if (f != nullptr) {
            char word[8] = {0};
            int32_t pick = 0;
            if (fread(word, 1, 7, f) >= 6) {
                if (memcmp(word, "wiggle", 6) == 0) pick = 1;
                else if (memcmp(word, "handkey", 7) == 0) pick = 2;
                else if (memcmp(word, "handcut", 7) == 0) pick = 3;
            }
            if (pick == 1) gs.script = gsWiggle, gs.segs = (uint8_t) (sizeof(gsWiggle) / sizeof(gsWiggle[0]));
            if (pick == 2) gs.script = gsHandKey, gs.segs = (uint8_t) (sizeof(gsHandKey) / sizeof(gsHandKey[0]));
            if (pick == 3) gs.script = gsHandCut, gs.segs = (uint8_t) (sizeof(gsHandCut) / sizeof(gsHandCut[0]));
            fclose(f);
            logInfo(gsTestOn, gsScriptNames[pick]);
        }
    }
    bool key = false;
    if (!gs.g.active && gs.test == 2 && gsHoldPen(&held)) {
        // The hold (below) holds no key.
    } else
    if (!gs.g.active && gfPen(&held, down, on)) {
    } else
    if (gs.test == 2 && gs.g.active) {
        int32_t within = 0, k = gsSegAt(gs.frame, &within);
        const GsSeg* s = k >= 0 ? &gs.script[k] : nullptr;
        if (s != nullptr && s->pen) {
            if (!gs.injected) gs.tx = 200, gs.ty = 120;
            if (on) {
                int32_t flip = s->want == 6 && (within & 1) ? -1 : 1;
                gs.tx = (int16_t) (gs.tx + s->dx * flip);
                gs.ty = (int16_t) (gs.ty + s->dy * flip);
            }
            if (s->want == 8 && on && gs.panelAt != gs.frame + 1) {
                gs.panelAt = (uint16_t) (gs.frame + 1);
                CtrGreenswipe_testPanel = GS_PANEL_FRAMES;
                logInfo(gsPanelLog, (unsigned long) bt.runner->frameCount, GS_PANEL_FRAMES);
            }
            key = s->want == 7;
            gs.inject = true;
            if (!gs.injected) *down |= KEY_TOUCH;
            held |= KEY_TOUCH;
        }
    }
    if (key != gs.key) logInfo(gsKeyLog, (unsigned long) bt.runner->frameCount, key ? "down" : "up");
    gs.key = key;
    return held;
}

// The take's buttons as the latch gave them, plus the self-test's D-pad Right (btRawTake): held, and its edges.
CtrInputEdges CtrGreenswipe_testKeys(CtrInputEdges e);
GS_CODE CtrInputEdges CtrGreenswipe_testKeys(CtrInputEdges e) {
    const uint32_t r = TOUCH_KEY_RIGHT;
    if (gs.key) e.held |= r;
    if (gs.key && !gs.keyWas) e.pressed |= r;
    if (!gs.key && gs.keyWas) e.released |= r;
    gs.keyWas = gs.key;
    return e;
}

void __real_hidTouchRead(touchPosition* pos);
void __wrap_hidTouchRead(touchPosition* pos);
GS_CODE void __wrap_hidTouchRead(touchPosition* pos) {
    if (!gs.inject) {
        __real_hidTouchRead(pos);
        return;
    }
    pos->px = (u16) gs.tx;
    pos->py = (u16) gs.ty;
}

void CtrRenderer_requestScreenshot(Renderer* renderer);

// The look's picture on the first green turn's shot segments. The renderer saves a picture at its next frame's start,
// after this take: the frame drawn before it, so the ask comes on a shot segment's third frame (the pen two frames into
// the stroke).
static GS_CODE void gsTestShot(Runner* runner, float vx, float vy, float gx, float gy, const Instance* shield) {
    int32_t within = 0, k = gsSegAt(gs.frame, &within);
    if (gs.test == 2 && gs.turns == 1 && k >= 0 && gs.script[k].shot && within == 2) {
        CtrRenderer_requestScreenshot(runner->renderer);
        logInfo(gsShotLog, (unsigned long) runner->frameCount, gsLookNames[gs.look], (int) vx, (int) vy, (double) gx,
                (double) gy, (double) shield->x, (double) shield->y);
    }
}

// A pen turn the game took: counted by the segment the stroke came from (the frame before's, or the one before it: a
// turn shown as the stroke's hold begins).
static GS_CODE void gsTestTurn(uint32_t facing) {
    if (gs.test != 2 || !gs.injected) return;
    int32_t within = 0, k = gsSegAt((uint16_t) (gs.frame - 1), &within);
    if (k > 0 && gs.script[k].want == 0 && !gs.script[k].quiet) k--;
    uint32_t want = k >= 0 ? gs.script[k].want : 0;
    if (k >= 0 && gs.script[k].quiet) gs.quiet++;
    else if (want != 0 && want <= 5 && (want == 5 ? 3 : want) == (uint32_t) gsDirIndex(facing)) gs.penTurns[want - 1]++;
    else gs.wrong++;
}

static GS_CODE void gsTestEnd(void) {
    if (gs.test != 2) return;
    int32_t within = 0, k = gsSegAt(gs.frame, &within);
    logInfo(gsTestLog, (unsigned) gs.turns, (unsigned) gs.penTurns[0], (unsigned) gs.penTurns[1],
            (unsigned) gs.penTurns[2], (unsigned) gs.penTurns[3], (unsigned) gs.penTurns[4], (unsigned) gs.wrong,
            (unsigned) gs.quiet, k == GS_SEGS - 1 ? gsTestDone : gsTestCut);
    if (gs.injected) gs.hold = 1;
}
#endif

// Before btTake: while green is up, no stroke ends in the skip zone's tap (the pen works anywhere).
uint32_t CtrGreenswipe_before(uint32_t held, uint32_t* down, bool on);
GS_CODE uint32_t CtrGreenswipe_before(uint32_t held, uint32_t* down, bool on) {
    BtLive* L = bt.live;
    if (L != nullptr && gs.g.active) L->zone = false;
#ifdef CTRPORT_GREENSWIPE_TEST
    held = gsTestInput(held, down, on);
#else
    (void) down, (void) on;
#endif
    return held;
}

// This take's look: the SOUL it is drawn with and where, or none. The Trackpad's own ghost stays off (its owner's id
// is never a real one), and the room's draw takes the Trackpad route to CtrBattletouch_drawTrackpadSprite.
static GS_CODE void gsLook(Runner* runner, bool live) {
    gs.heart = nullptr;
    if (!live || gs.look != 0 || !gs.g.pen) return;
    Instance* heart = btDrFirst(runner, bt.names->obj[O_HEART]);
    Instance* shield = btDrFirst(runner, BTX->obj2[P_SHIELD]);
    if (heart == nullptr || shield == nullptr || 0 > heart->spriteIndex
        || (uint32_t) heart->spriteIndex >= runner->dataWin->sprt.count) return;
    // The last stroke that counted (ctr_touch_green.h), else the shield's facing.
    float vx = (float) gs.g.gx, vy = (float) gs.g.gy;
    float len = sqrtf(vx * vx + vy * vy);
    if (2.0f > len) {
        uint32_t f = gs.g.facing;
        if (f == 0) return;
        vx = f == TOUCH_KEY_LEFT ? -1.0f : f == TOUCH_KEY_RIGHT ? 1.0f : 0.0f;
        vy = f == TOUCH_KEY_UP ? -1.0f : f == TOUCH_KEY_DOWN ? 1.0f : 0.0f;
        len = 1.0f;
    }
    // The ghost's centre on the circle; its offset from the SOUL's own centre.
    const Sprite* sp = &runner->dataWin->sprt.sprites[heart->spriteIndex];
    float hx = heart->x + ((float) sp->width * 0.5f - (float) sp->originX) * heart->imageXscale;
    float hy = heart->y + ((float) sp->height * 0.5f - (float) sp->originY) * heart->imageYscale;
    gs.ox = shield->x + vx * (GS_RING / len) - hx;
    gs.oy = shield->y + vy * (GS_RING / len) - hy;
    gs.heart = heart;
    gs.heartId = heart->instanceId;
    btGhost.id = 0;
    CtrBattletouch_ghostOwner = heart;
#ifdef CTRPORT_GREENSWIPE_TEST
    gsTestShot(runner, vx, vy, hx + gs.ox, hy + gs.oy, shield);
#endif
}

// The SOUL's own draw on the Trackpad route (CtrBattletouch_drawTrackpadSprite): the ghost on the circle, under it.
GS_CODE void CtrGreenswipe_ghost(Renderer* renderer, int32_t sprite, int32_t subimg, float x, float y, float xs,
                                 float ys, float angle, uint32_t colour, float alpha) {
    Runner* runner = bt.runner;
    const Instance* heart = gs.heart;
    if (heart == nullptr || heart != CtrBattletouch_ghostOwner || runner == nullptr || renderer != runner->renderer
        || runner->vmContext->currentInstance != heart || runner->vmContext->currentEventType != EVENT_DRAW
        || heart->instanceId != gs.heartId || sprite != heart->spriteIndex || alpha <= 0.0f
        || !CtrBattletouch_ghostShown()) return;
    // trackpadpensoul: not the Top's SOUL, so not the pen SOUL's record of it (ctr_renderer.c): unarmed for this draw.
    const bool armed = CtrRenderer_penArmed;
    CtrRenderer_penArmed = false;
    Renderer_drawSpriteExt(renderer, sprite, subimg, x + gs.ox, y + gs.oy, xs, ys, angle, colour,
                           alpha * CTR_BATTLETOUCH_AID_ALPHA);
    CtrRenderer_penArmed = armed;
}

// After btTake: the step, its logs, and the pen handed to the red SOUL when green ends under it. on: the game takes
// input this frame; a frame it doesn't (a menu, the gallery's panel, and the frame after) is a pause: green goes on.
bool CtrGreenswipe_after(CtrInputEdges* e, bool on);
GS_CODE bool CtrGreenswipe_after(CtrInputEdges* e, bool on) {
    BtLive* L = bt.live;
    Runner* runner = bt.runner;
    if (L == nullptr || runner == nullptr || runner->vmContext == nullptr) return false;
    Instance* shield = nullptr;
    bool was = gs.g.active;
    bool active = on ? gsGreen(runner, &shield) : was;
    uint32_t facing = on && active ? gsFacing(runner, shield) : 0;
    int32_t p = gsPreset();
#ifdef GS_LOG
    unsigned long frame = (unsigned long) runner->frameCount;
#endif
    if (active && !was) {
        gs.turns++;
        gs.frame = 0;
#ifdef CTRPORT_GREENSWIPE_TEST
        gs.quiet = gs.wrong = 0;
        gs.hold = gs.panelAt = 0;
        memset(gs.penTurns, 0, sizeof(gs.penTurns));
#endif
#ifdef GS_LOG
        logInfo(gsStartLog, frame, (int) p + 1, (unsigned) gs.turns, gsDirNames[gsDirIndex(facing)],
                L->pen.pen ? gsHeldNote : gsEmpty);
#endif
    } else if (active && facing != 0 && gs.facing != 0 && facing != gs.facing) {
#ifdef GS_LOG
        int32_t from = gs.turn == facing ? 0 : (gs.out & facing) != 0 ? 1 : 2;
        logInfo(gsTurnLog, frame, (int) p + 1, gsDirNames[gsDirIndex(gs.facing)], gsDirNames[gsDirIndex(facing)],
                gsSources[from]);
#endif
#ifdef CTRPORT_GREENSWIPE_TEST
        if (gs.turn == facing) gsTestTurn(facing);
#endif
    }
#ifdef GS_LOG
    if (active && was && gs.turn != 0 && facing != 0 && facing != gs.turn)
        logInfo(gsMissLog, frame, (int) p + 1, gsDirNames[gsDirIndex(gs.turn)], gsDirNames[gsDirIndex(facing)]);
#endif
    TouchGreenIn in = {active, L->pen.pen, L->pen.x[0], L->pen.y[0], facing, !on};
    TouchEdges t = {e->held, e->pressed, e->released};
    uint32_t turn = TouchGreen_step(&gs.g, &gsTunes[p], &in, &t);
    *e = (CtrInputEdges) {t.held, t.pressed, t.released};
#ifdef GS_LOG
    if (gs.g.swallow != 0 && on)
        logInfo(gsSwallowLog, frame, (int) p + 1, gsDirNames[gsDirIndex(gs.g.swallow)], gsDirNames[gsDirIndex(gs.g.facing)]);
#endif
    if (on || !active) gs.turn = turn, gs.out = gs.g.out; // a pause keeps what the game last took
    if (facing != 0 || !active) gs.facing = facing;
    gsLook(runner, active && on);
    if (active) {
        if (on && 65535 > gs.frame) gs.frame++;
    } else if (was) {
        // A pen still down goes on as the red SOUL's (one pen-down through green -> red -> green).
        // Green never needed the core's stroke, so an input cut (Options, the gallery's panel) may have left it waiting
        // for a lift, and a D-pad arrow pressed during green may have locked one of its axes: the core takes the pen as
        // a fresh follow from the next take, no axis locked, and btDrView re-anchors the Trackpad on the red SOUL (the
        // follow is new), so the SOUL doesn't jump.
        TouchState* s = &L->s;
#ifdef GS_LOG
        logInfo(gsEndLog, frame, (int) p + 1, (unsigned) gs.turns, L->pen.pen ? gsHeldOn : gsEmpty, (int) s->pen,
                (int) s->mode, (unsigned) s->locked);
#endif
        if (s->pen && (s->mode == TOUCH_FOLLOW || s->mode == TOUCH_DEAD)) {
            s->mode = TOUCH_FOLLOW;
            s->ctx = TOUCH_CTX_DEFENCE;
            s->locked = 0;
            s->face = 0;
            s->lineKey = false;
        }
#ifdef CTRPORT_GREENSWIPE_TEST
        gsTestEnd();
#endif
    }
    return gs.heart != nullptr; // gsLook drew the ghost and owns it
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// ===[ trackpadpensoul: the pen's sample for the Bottom's pen SOUL ]===
// z_touch_original.c's CtrTouchOriginal_penSoul draws the SOUL under the pen on the trackpad field at the present. It
// reads the pen here, as this frame's take left it (the take runs before the Step, the present after the Draw, and
// nothing between writes the stylus's state): the sample Touch_pen chose for the take (btPad's), while the take's stroke
// steered the SOUL in a defence and the Step left it steerable. The stroke this needs (pen down, a defence) is one
// hsAfter retires the first fight's SOUL line for, in the same frame's after-Step, before this present and the swap that
// paints it. No HID read, no write, no change to the Step, hsAfter, the present or the swap. Plain-S section.
// The green SOUL too: the Bottom's marker follows the pen while the real SOUL stays put; greenswipe's
// ghost on the Top's shield circle is a separate look and unchanged.
// The current take (one predicate for both kinds): btTurned, which runs after take2 on every
// take, publishes with the take's other state in btLook.spare bit 7 (BT_TV_LAST << 2) that the take sampled (take2
// updated the pen and the stroke) and bit 6 (BT_TV_LAST << 1) that its law steered Sans's turned-gravity SOUL (movements
// 11 to 13: its `live`). Both clear on a take that sampled nothing (a declared hold's wait: take2 and btTurned return
// first), Menus only and every btLookReset; so the pen and stroke read below are this take's, never an earlier one's.
// The take steered: the core followed a SOUL kind (a locked SOUL is none: btSoulCh), or its law did, or
// greenswipe took this take's pen: CtrGreenswipe_after, after the take, left green active
// with the pen held and not paused (TouchGreen_step's g.pen), so the shield takes the stroke whatever the core's own
// mode (a pen held in TOUCH_DEAD through an input cut or a tap phase into a live green turn). The marker follows the
// pen, not the shield's reach: the shield's threshold and the Top ghost are greenswipe's own.
// The Step left it steerable (the Top's one lock signal): the after-Step scene's steering,
// which also takes the Top's ghost away (CtrMidfight_afterStep: scene.steering, kept as the pad's live view,
// CtrLayout_originalPadView). A SOUL the Step locks shows the field without the marker that frame; a SOUL the Step
// frees shows it from the next take, as the Top's ghost.
#define BT_PENSOUL_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text.pensoul")))
BT_PENSOUL_CODE bool CtrBattletouch_penSample(float* px, float* py) {
    const BtLive* L = bt.live;
    Runner* runner = bt.runner;
    const uint32_t take = btLook.spare;
    const bool green = gs.g.active && gs.g.pen;
    if (L == nullptr || runner == nullptr || (take & BT_TV_LAST << 2) == 0 || !L->pen.pen ||
        (!green && (!L->s.pen || L->s.mode != TOUCH_FOLLOW || L->s.ctx != TOUCH_CTX_DEFENCE ||
                    (L->s.soul == TOUCH_SOUL_NONE && (take & BT_TV_LAST << 1) == 0))) ||
        !CtrLayout_originalPadView(runner))
        return false;
    if (!green && btPadPreview.frame == (uint32_t) runner->frameCount) {
        *px = btPadPreview.x;
        *py = btPadPreview.y;
    } else {
        int i = L->pen.wait ? 1 : 0;
        *px = (float) L->pen.x[i];
        *py = (float) L->pen.y[i];
    }
    return true;
}

// penbind: the SOUL the Bottom's pen SOUL shows, by identity: the one this frame's take
// steered (btDrView's btPenTake), as the Step left it: that same instance (its object and id), live and active, in the
// runner, data file and room the take saw. None for an older take's, or one the Step destroyed or replaced (a new
// instance is another id: it shows from the take that steers it), or one instance_change made another object (the
// same pointer and id, still listed under its old object as an ancestor: its object must still be the take's). The
// marker (z_touch_original.c's psSoul) and the Top's draw record (ctr_renderer.c's psCandidate) both take it, so
// neither infers the SOUL from a Draw.
BT_PENSOUL_CODE const void* CtrBattletouch_penOwner(const Runner* runner) {
    if (runner == nullptr || runner != btPenTake.runner || runner->dataWin != btPenTake.data ||
        runner->currentRoom != btPenTake.room || btPenTake.frame != (uint32_t) runner->frameCount ||
        runner->instancesByObject == nullptr || btPenTake.object < 0 ||
        (uint32_t) btPenTake.object >= runner->dataWin->objt.count)
        return nullptr;
    Instance** list = runner->instancesByObject[btPenTake.object];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i)
        if (list[i]->instanceId == btPenTake.id)
            return list[i]->objectIndex == btPenTake.object && !list[i]->destroyed && list[i]->active ? list[i] : nullptr;
    return nullptr;
}
// The Top's per-draw test (ctr_renderer.c's psCandidate, every sprite draw while the field is armed): whether the
// drawing instance is penOwner's. Any other draw is rejected on this frame's record, its object and its id, before
// penOwner's lookup runs.
BT_PENSOUL_CODE bool CtrBattletouch_penOwnerIs(const Runner* runner, const void* instance) {
    const Instance* self = instance;
    return btPenTake.frame == (uint32_t) runner->frameCount && self->instanceId == btPenTake.id &&
           self->objectIndex == btPenTake.object && CtrBattletouch_penOwner(runner) == self;
}
#endif

// ===[ twinone: Original's twin takes the 3DS-mode menus' own path ]===
// The menu code of the other mode is reused: with the stylus on and the game on Top, the twin's menu is
// 3DS mode's. The menus' view (Battletouch_menus0, which take2's view call reaches through btViewT) answers the twin's
// view while the twin's displayed picture authorizes the stroke (the receipt's tag, ctr_gpu_queue.c), including a
// transition picture for a cascade it already took, so take2 reads the menu, steps the same core with
// btMenuFix's rules, writes the cursor and confirms on the lift's own take, and btTakeM sets the same look. Every other
// case gets btView, as before. The present's receipt (Battletouch_twinReceipt) tags the queue's Bottom.
#ifdef __3DS__
#define TW1_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_twinone")))
#define TW1_BSS __attribute__((section(".bss_twinone,\"aw\",%nobits @")))
#else
#define TW1_CODE
#define TW1_BSS
#endif
// twinone is UNDERTALE's battle menus: DELTARUNE's 3DS builds (no ENABLE_WAD16) compile none of it. The host tests
// build its plain view path (no __3DS__), with the twin's branch closed as below.
#if defined(ENABLE_WAD16) || !defined(__3DS__)
bool tw1View(Runner* runner, CtrBottomView* out) __asm__("btView");
#if defined(ENABLE_WAD16) && defined(__3DS__)
void tw1MenuFix(Runner* runner, CtrBottomView* v) __asm__("btMenuFix");
bool tw1TwinView(Runner* runner, CtrBottomView* out) __asm__("btTwinView");
bool tw1Original(const Runner* runner) __asm__("btTwinOriginal");

struct C3D_RenderTarget_tag;
void CtrGpu_tapTagBottom(const struct C3D_RenderTarget_tag* target, uint32_t menu, uint32_t owner, bool tappable);
bool CtrGpu_tapShownBottom(uint32_t* menu, uint32_t* owner, bool cascade);

// After each present of Original's lower screen (ctr_renderer.c's CtrTwintap_presentOriginalPad): tag the drawn twin with its battle, but name a tappable page only when a menu cursor drew below outside
// a cascade. A cascade's own frames (including the G092 lift's masked ink) may not depict their native menu.
TW1_CODE void Battletouch_twinReceipt(const Renderer* renderer, const struct C3D_RenderTarget_tag* target) {
    uint32_t owner = 0, page = 0;
    bool menu = false;
    if (target != nullptr && bt.runner != nullptr && bt.runner->renderer == renderer && bt.live != nullptr) {
        owner = bt.live->extScope.controller;
        if (owner != 0u && bt.live->s.mode != TOUCH_CASCADE && CtrTouchOriginal_drawsBelow(OT_CURSOR)) {
            TouchMenu m BT_MENU8;
            int32_t slot;
            btTwinLookMenu(bt.runner, &m, &slot);
            menu = m.ctx == TOUCH_CTX_MENU;
            if (menu) page = m.id;
        }
    }
    CtrGpu_tapTagBottom(owner != 0u ? target : nullptr, page, owner, menu);
}

// A fresh stroke needs the same menu actually displayed in this battle. A cascade already admitted on a shown menu
// reads the game's native menus across held and transition pictures, but not once another owner replaced the twin.
static TW1_CODE bool tw1Shown(Runner* runner, CtrBottomView* out) {
    if (!tw1Original(runner) || !CtrLayout_originalTwin(runner->renderer)) return false;
    TouchMenu m BT_MENU8;
    int32_t slot;
    btTwinLookMenu(runner, &m, &slot);
    if (m.ctx != TOUCH_CTX_MENU) return false;
    uint32_t menu, owner;
    bool cascade = bt.live->s.mode == TOUCH_CASCADE;
    if (!CtrGpu_tapShownBottom(&menu, &owner, cascade) || owner != bt.live->extScope.controller || (!cascade && menu != m.id))
        return false;
    return tw1TwinView(runner, out);
}
#endif

// take2's view (Battletouch_menus0): the shown twin's with btMenuFix's rules, else btView's.
TW1_CODE bool CtrBattletouch_twinMenus(Runner* runner, CtrBottomView* out) {
#if defined(ENABLE_WAD16) && defined(__3DS__)
    if (tw1Shown(runner, out)) {
        tw1MenuFix(runner, out);
        return true;
    }
#endif
    return tw1View(runner, out);
}

// English ITEM's edge columns (btReadT) on the screen take2 maps the pen from: the bottom screen's view, or the shown
// twin's (the bottom view alone would leave the twin's rows unclipped, so an edge tap would pick an item).
TW1_CODE bool CtrBattletouch_itemView(Runner* runner, CtrBottomView* out) {
    if (CtrLayout_bottomView(runner, out)) return true;
#if defined(ENABLE_WAD16) && defined(__3DS__)
    return tw1Shown(runner, out);
#else
    return false;
#endif
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// SAVE's adopted-page actions need requalification at delivery, unlike ordinary queued keys.
bool CtrBattletouch_inputDeferred(void) {
#ifdef CTRPORT_M0B
    return btOwedDeferring;
#else
    return false;
#endif
}
#endif
