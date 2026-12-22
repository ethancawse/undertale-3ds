// The split battle layout (UNDERTALE): in a battle room, the enemy and its grid on the top screen;
// the box, SOUL, attacks, battle text, HUD and buttons on the bottom, on black.
// This unit decides which layer each draw goes to (by the drawing instance's object class) and when a
// frame is split; ctr_renderer.c's end has the layer itself and the present. Original (the default) arms nothing:
// one room-index compare per frame.
//
// Links: CtrRenderer_beginFrame (inputlate -> here -> real), CtrRenderer_endFrame (nopromo -> here -> postkick),
// Runner_drawViews (--wrap, main.c's call), and the argui settings chain (smalltext -> here -> argui) for
// battle_layout. All code, constants and state are late (late_reserve.ld): no earlier address moves, no BSS.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "data_win.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#ifdef CTRPORT_M0B
#include "vm_fastpath.h"
#endif
#ifdef CTRPORT_PLAY_ADMISSION
#include "play/play_change.h"
#endif

#ifdef CTRPORT_M0REC
#include "cli/m0rec.h"
#endif

#include "ctr_battlesplit.h"
#ifdef CTRPORT_M0B
#include "ctr_benchmark.h"
#endif
#include "ctr_battletouch.h"
#include "ctr_display.h"
#include "ctr_bottom_view.h"
#include "ctr_touch_original.h"
#include "ctr_wrap_chain.h"

#include "ctr_settings_line.h"

#if defined(CTRPORT_M0B) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_DRAWPATH)
#define M0B_SWIPE 1
#include "../diag/ctr_m0b_swipe.h"
#endif
#define BS_CODE __attribute__((noinline, section(".text_battlesplit")))
#define OT_SPLIT_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_touchorig")))
#define BS_STATE __attribute__((section(".data_battlesplit")))

#define BS_CENSUS_DRAW() ((void) 0) // RETIREDEL-PHASE1: goes with the legacy draw sites
#define BS_CENSUS_PROBE() ((void) 0)

// Test builds that wrap Runner_drawViews themselves: the half census never splits; the counter probe does (below).
#ifdef CTRPORT_HALF_CENSUS
#define BS_DRAWVIEWS_WRAPPED 0
#define __wrap_Runner_drawViews Battlesplit_drawViewsUnlinked // their wrapper has the name
#else
#define BS_DRAWVIEWS_WRAPPED 1 // the counter probe's wrapper calls this one by that name (CMakeLists.txt, asgsmart)
#endif

#ifdef CTRPORT_BS_PLACESWITCH
// Test builds only (build.sh bsplace; never a release build): preset A's placement is (b), the whole bottom moved up
// by the encounter's lift, or (c), the same lift for the layer's rows above BS_C_SEAM while the HP line and the
// buttons (the rows from BS_C_SEAM down) stay at the bottom. Every fight starts in (c), and battle
// layout is Split unless settings.ini says otherwise (a playtest build needs no settings.ini edits); a release build
// takes each fight's bsSeamB entry. battle_place_c = 1 or 0 (--ini or settings.ini) forces (c) or (b).
#include <3ds.h>
#define BS_C_SEAM 196
int32_t CtrRenderer_bsSeam; // the layer row CtrRenderer_bsPresent splits at; 0: one piece
static int8_t bsPlaceC = 2; // 0: the seam table (bsSeamB), 1: (b), 2: (c); (c) until L
// The L switch is off: L also pages the options menu's Legal and Credits pages, and L presses there during
// Toriel's fight would leave every later fight in (b). Its tick, the seam-crossing log and their statics are
// gone too, as nothing used them.
static const char bsPlaceFmt[] = " battle_place_c = %d";
#endif

bool CtrScreens_gameBelow(void);
bool CtrLayout_originalPadView(const Runner* runner);
bool CtrLayout_originalTwin(const Renderer* renderer);
extern bool CtrScreens_onBottom;
extern uint8_t CtrScreens_game;
extern const char LoadScreen_settingsPath[];
bool __real_CtrArgui_override(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
void __real_CtrArgui_saveEdits(const CtrDisplaySettings* before, const CtrDisplaySettings* after, const char* path, CtrDisplayCaps caps);
bool CtrArgui_chainOverrideBattlesplit(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
void CtrArgui_chainSaveEditsBattlesplit(const CtrDisplaySettings* before, const CtrDisplaySettings* after, const char* path,
                                        CtrDisplayCaps caps);
void __real_CtrRenderer_beginFrame(Renderer* renderer); int32_t CtrBattlesplit_prepareBsr(Renderer* renderer, bool on);
void __real_Runner_drawViews(Runner* runner, int32_t gameW, int32_t gameH, bool debugShowCollisionMasks);
void __wrap_Runner_drawViews(Runner* runner, int32_t gameW, int32_t gameH, bool debugShowCollisionMasks);

// The standard band: surface rows 0..124, room y 0..249 (the enemy, its bubbles and the grid above the box).
#define BS_BAND_STANDARD 125

// Object classes. TOP is the default: the grid, enemies, bubbles, damage numbers, slashes. BY_CALL (an encounter's
// table only): each draw call by its own place, for an object whose one Draw event draws above and inside the box.
// COVER (an encounter's table only): top, but a draw that covers the whole view goes on both (an overlay that dims
// what was drawn before it, on the box's screen too).
// BS_SOUL (name table only): a SOUL object. BS_LEDGER and BS_HAZARD are working bits while the classes are built;
// BS_HIT marks an object the in-box detector has already logged, BS_CHECK a draw the detector looks at.
// BS_GUARD (a draw's want only): a bottom draw the lift's guard looks at (bsGuard).
enum { BS_TOP = 0, BS_BOTTOM = 1, BS_BY_ROW = 2, BS_BOTH = 3, BS_BY_CALL = 4, BS_COVER = 5, BS_CLASS = 7, BS_PREFIX = 4,
       BS_SOUL = 8, BS_CHECK = 8, BS_LEDGER = 0x10, BS_GUARD = 0x10, BS_HAZARD = 0x20, BS_OWN = 0x40, BS_HIT = 0x40, BS_SEEN = 0x80 };

// The battle room (306 in UNDERTALE 1.08). A room with a split scene of its own in the scene table (the first Flowey,
// 307) splits too, as group BS_ROOM_SCENE (battlesplit10, at the end of this file). The others stay Original: the fast
// dodges (308, step 4) and New Home's story scenes (309), as battlecat classes them. Omega Flowey (room_floweyx) is no
// battle room.
static const char bsRoom[] = "room_battle";
static const char bsGroupVar[] = "battlegroup";
// Objects whose instance turns the rest of the battle Original (one way, until the room changes): the Annoying Dog of
// Toriel's hard-mode interruption (group 22's ending, battlecat ORIGINAL).
// The second (the SOUL) counts only in a bench run with battle_probe bit 4: the control that a trigger alive when the
// battle starts gives no split frame.
#define BS_TRIGGERS 2
static const char bsTriggers[] = "obj_hard_dog\0obj_heart\0";
// The admissions, encounter tables and places are the scene table's (at the end of this file). A
// place's lift is up to 12 rows under the highest row the fight drew in the dense check; those are sampled heights,
// not bounds, so the lift has a runtime guard (bsGuard): a bottom draw that reaches the hidden rows ends the lift for
// the rest of that battle.
#define BS_CONST9 __attribute__((section(".rodata_battlesplit9")))
// The box, for the detector: left, top, right, bottom.
static const char bsBorders[] = "obj_lborder\0obj_uborder\0obj_rborder\0obj_dborder\0";
// Rooms that start an automatic move up for Split/Top layout, followed by the death room that keeps it.
#define BS_TOUCH_STARTS 3
static const char bsTouchRooms[] = "room_floweybattle\0room_fastbattle\0room_storybattle\0room_gameover\0";
static const char bsKeyFmt[] = " battle_layout = %d";
static const char bsProbeFmt[] = " battle_probe = %d";
// battle_probe's values: 0 to 31; development builds with stalecarry (CMakeLists.txt) take 0 to 63, for its 32: the
// death flash watch (z_stalecarry.c, the accessor at the end of this file).
#ifdef CTRPORT_STALECARRY
#define BS_PROBE_END 64
#else
#define BS_PROBE_END 32
#endif
static const char bsSaveFmt[] = "battle_layout = %d\n";
static const char bsRead[] = "r";
static const char bsAppend[] = "a";
static const char bsLogArm[] = "battlesplit: room %d split, layout %d, band %d rows, top at %d, bottom at %d\n";
static const char bsLogDisarm[] = "battlesplit: room %d back to the player's screens after %u split frames; layer switches up to %u a frame\n";
static const char bsLogObject[] = "battlesplit: room %d draws %s on layer %d\n";
static const char bsUnnamed[] = "?";

// battlesplit14f: one of Muffet's draws that reaches above room row 0 (bsTopDraw14), replayed at present.
typedef struct {
    int32_t tpagIndex;
    float x, y, originX, originY, xscale, yscale, angleDeg, alpha;
    uint32_t color;
    float high; // room y of its highest row (a turned draw's: at most)
} BsTop14;
#define BS_TOPS14 24 // her body is at most 37 draws a frame, the few at her head reach above row 0
#define BS_TALLS 150 // bstall: the strip's draws a frame keeps (Asgore's densest frame: 82, on Azahar)

// One battle room's split: the table put in front of the renderer's during drawViews and the object classes.
typedef struct {
    RendererVtable outer;
    RendererVtable* inner;
    Renderer* renderer;
    uint8_t* cls;       // per object index: class, BS_SEEN once drawn
    uint32_t count;
    Instance* lastInst; // the class cache: the last drawing instance and its layer
    int32_t lastObject;
    int32_t lastWant;
    int32_t layer;      // the layer draws go to now
    float splitY;       // room y from which BY_ROW and BY_CALL draws go to the bottom (the standard band's bottom)
    float bandY;        // room y of the band's bottom (the encounter's band: what the top screen shows)
    float hideY;        // room y above which the lift (preset A, bottomDy < 0) hides the arena layer; viewTop: no lift
    float prim[4];      // the open primitive's vertices' place (left > right: none yet), for the guard
    CtrLayoutPlace place;
    int32_t layout;
    int32_t room;
    int32_t group;      // the battle group the classes are for
    bool probe;         // the detector is on (bench runs only)
    bool boxOk;         // box holds this frame's box
    uint8_t handF;      // R6-1: 1 a split handed over from an entry's flight whose first follow frame is not taken yet
                        // (bsClearLayerF). In this Bs, so a split made again never inherits it. In the padding before box.
    bool seamActive;    // this Draw owns a lifted seam, latched by bsSClear
    float box[4];       // left, top, right, bottom (room), grown by BS_BOX_MARGIN
    float viewLeft, viewTop, viewRight, viewBottom; // the view, in the room
    float* hitBottom;   // the detector: per object, the lowest draw logged
    uint32_t frames, switches, maxSwitches;
    // The menu-pick log (.text_battlesplit6, at the end of this file). Appended: the fields above keep their places.
    float pickSeamY;     // room y of BS_C_SEAM: text from splitY down to here is in the box rows
    uint32_t boxText;    // this frame's text draws in the box rows
    // The retired pickAt word pays for outer.cameraDestroyed on ARM; the strip still starts at 0x630.
    uint32_t pickBlack;  // split frames since the pick with nothing drawn on the bottom
    VMContext* pickVm;   // the VM pickVar is for
    int32_t pickVar[3];  // varNameMap ids of global.myfight, mnfight, bmenuno; -1 none
    int16_t pickMenu;    // the bmenuno picked (1 FIGHT, 2 ACT, 3 ITEM, 4 MERCY)
    uint8_t pickHow;     // 0 a script, 1 A, 2 the pen
    bool pickRow;        // last split frame ended with the button row up
    // The pick log's second version. Appended after the first's fields.
    int32_t pickFrame;   // the pick's frame (runner->frameCount)
    uint32_t pickSeq[2]; // what the bottom screen showed at each present from the pick, 2 bits each (bsPickSample8)
    int16_t pickGroup;   // the group the pick fields are for
    uint8_t pickShown;   // presents recorded in pickSeq
    int8_t pickTextAt;   // frames from the pick to the first box-row text call; -1 none yet
    // The pick log v2's fixes (.text_battlesplit8). Appended.
    uint8_t pickPieces;  // the seam at the pick: 0 one piece, 1 two pieces
    // The capture hook (.text_battlesplit9). Appended.
    uint8_t capLogged;   // bit per layer: a capture from it logged in this battle
    // The close seam (.aacout.text.battlesplit14). In the padding after capLogged: sizeof (Bs) is the same.
    uint8_t turn14;      // mode 5's attack: 0 the menu box, 1 centred, 2 close seam, 3 whole, 4 off, 5 whole until the menu box (bsPlaceTurn14)
    int8_t mode14;       // the encounter's close-seam mode (bsMode14), 0 none
    // Muffet above room row 0 (battlesplit14f, .aacout.text.battlesplit14). Appended.
    int16_t muffet14;    // obj_spiderb_body's object index in a mode 5 battle, else -1
    uint8_t tops14;      // her draws in top14 this frame
    BsTop14 top14[BS_TOPS14];
    // Pyrope's heat wave (battlesplit15, .aacout.text.battlesplit14). In spare14: sizeof (Bs) is the same.
    int16_t heat15;      // obj_heatwaver's object index + 1; 0 not looked up yet in this battle, -1 none
    // The encounter's end triggers (battlesplit16, .aacout.text.battlesplit14). In spare14: sizeof (Bs) is the same.
    int16_t end16[2];    // objects of class "original" in the encounter's scene, index + 1 (bsEnds16); 0 none
    // spare14[0]: battlesplit17's band clip state (bsBoth17, __wrap_CtrRenderer_bsLayer); spare14[1] free.
    uint8_t spare14[2];  // keeps sizeof (Bs) an ARM immediate: bsMake's calloc size stays one mov, its bytes the same
    // bstall (this file's end): the draws kept for the top screen's strip this frame, tall[0..talls-1]
    // (in a group 47 or 100 split), and whether this battle had a frame with more (logged once). Appended at 0x630:
    // the fields above keep their places. Heap only (the battle's Bs, calloc'd by bsMake, freed with it): 6608 bytes
    // more, 0x630 to 0x2000 (the byte after tallFull keeps its size an ARM immediate).
    union {
        BsTop14 tall[BS_TALLS];
        struct { uint32_t exBottomIds[1024]; int16_t exShotOwners[3]; }; // G80/G81 only.
    };
    uint8_t tallFull;
    bool quickShown; // this quick entry's landed SOUL was shown on the Bottom
    int16_t row0Owners[3]; // Object index plus one. G100 uses slot 0; EX uses all three.
} Bs;
_Static_assert(sizeof(Bs) == 0x2000, "bsMake's calloc size must stay an ARM immediate (one mov, as 14e's 0x204)");
_Static_assert(__builtin_offsetof(Bs, tall) == 0x630, "bstall's records after every field before them");
_Static_assert(__builtin_offsetof(Bs, box) == __builtin_offsetof(Bs, boxOk) + 3, "handF must stay in boxOk's padding");
_Static_assert(__builtin_offsetof(Bs, seamActive) + 1 == __builtin_offsetof(Bs, box),
               "the seam flag uses the last byte before box");
#define BS_BOX_MARGIN 16.0f

typedef struct {
    int8_t given;    // --ini battle_layout + 1; 0: none
    int8_t file;     // settings.ini's battle_layout + 1; 0: none
    int8_t probe;    // battle_probe (--ini's, else settings.ini's), honoured only while a bench runs: 1 the in-box
                     // detector, 2 admit groups that have a table, 4 the SOUL counts as a trigger, 8 Stylus on,
                     // 16 every group lifted BS_A_UP under preset A (the lift guard's test)
    bool fileRead;
    bool armed;      // this frame is split (beginFrame to endFrame)
    bool shown;      // the last frame begun was split (CtrLayout_bottomView)
    bool roomBattle; // lastRoom is a battle room
    bool failed;     // no memory for the split in lastRoom, or a trigger: Original until the room changes
    bool ledgerLogged;
    int8_t menu;        // the options menu's battle_layout + 1; 0: unchanged (in the padding before lastRoom)
    uint8_t quick;      // bsQuickMove's BS_QUICK_* (the quick fight's move below), 0: none
    uint8_t quickSaved; // the display fields CtrLayout_moveGame narrowed for it, for the way back
    int32_t lastRoom;
    DataWin* namesFor;            // the data file the indices below are for
    VMContext* varFor;            // the VM groupVar is for
    int32_t battleRoom;           // room_battle's index, -1 none
    int32_t groupVar;             // varNameMap id of battlegroup, -1 none
    int32_t trigger[BS_TRIGGERS]; // object indices, -1 none
    int32_t border[4];            // the box's border objects (bsBorders), -1 none
    Bs* bs;
} BsState;
static BsState bsState BS_STATE = { .lastRoom = -1, .battleRoom = -1, .groupVar = -1, .trigger = { -1, -1 }, .border = { -1, -1, -1, -1 } };
bool CtrBench_running(void);
// battlesplit10 (at the end of this file): a room's own split scene (the first Flowey): the room as a battle room,
// its group, its admission, its classes and its place, from the scene table.
static int32_t bsTouchRoom10(Runner* runner, int32_t room);
static int32_t bsGroup10(Runner* runner);
static bool bsGroupSplits10(int32_t group);
static bool bsPlace10(int32_t layout, int32_t group, CtrLayoutPlace* out);
// battlesplit11 (at the end of this file): the lift's guard without a move.
// battlesplit11f (at the end of this file): the router in place of bsRouteAt (same calls).
// group 56 (at the end of this file, .text_bsfollow): bsRouteAt for 11f's plain route, a BS_BOTH copy cut in mode 5.
static void bsSLayer(Renderer* renderer, int32_t layer);
static void bsSClip(Renderer* renderer, int32_t row);
#ifdef CTRPORT_M0REC
// The recorder sits above the split (engine/src/cli/m0rec.c; format 2.15
// SPLIT_LOGICAL): it records the game's logical calls, one op per engine-level renderer call. While it records, a Split
// route's front table goes BELOW it (M0Rec_interpose exchanges the table it calls), not in front, so the adapter's note
// of a draw lands inside that call (the recorder takes a note only at depth one) and the route's lowered draws (pieces,
// each layer's copy) are the backend's, unrecorded. With the recorder off, as in every other build, the front table is
// the renderer's.
static RendererVtable* bsUnderRec; // the front table under the recorder now, or nullptr
// The table a front table goes in front of: the renderer's, or the one the recorder calls (read by putting it back).
static inline RendererVtable* bsRecBelow(Renderer* renderer) {
    if (!M0Rec_active()) return renderer->vtable;
    RendererVtable* below = M0Rec_interpose(nullptr);
    M0Rec_interpose(below);
    return below;
}
static inline void bsRecFront(Renderer* renderer, RendererVtable* front) {
    if (!M0Rec_active()) {
        renderer->vtable = front;
        return;
    }
    bsUnderRec = front;
    M0Rec_interpose(front);
}
static inline void bsRecBack(Renderer* renderer, RendererVtable* front, RendererVtable* below) {
    if (bsUnderRec == front) {
        bsUnderRec = nullptr;
        M0Rec_interpose(below);
    } else if (renderer->vtable == front) {
        renderer->vtable = below;
    }
}
// In a recorder-enabled Split adapter all installs use the interposing BS_FRONT below: the shared room draw for
// both routes, entry flight, draw path and the outside-view hold watch. Other builds have no attestation.
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_M0B) && defined(ENABLE_M0REC)
bool CtrM0Rec_splitInterposeReady(void) { return true; }
#endif
#define BS_BELOW(renderer) bsRecBelow(renderer)
#define BS_FRONT(renderer, front) bsRecFront((renderer), (front))
#define BS_BACK(renderer, front, below) bsRecBack((renderer), (front), (below))
#define BS_FRONT_IS(renderer, front) ((renderer)->vtable == (front) || bsUnderRec == (front))
#else
#define BS_BELOW(renderer) ((renderer)->vtable)
#define BS_FRONT(renderer, front) ((renderer)->vtable = (front))
#define BS_BACK(renderer, front, below) do { if ((renderer)->vtable == (front)) (renderer)->vtable = (below); } while (0)
#define BS_FRONT_IS(renderer, front) ((renderer)->vtable == (front))
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
bool CtrShopsplit_armedNow(void);

static inline __attribute__((always_inline)) bool bsComposedDraw(const Renderer* renderer) {
    const Bs* bs = bsState.bs;
    return bs != nullptr && bs->inner != nullptr && BS_FRONT_IS(renderer, &bs->outer) &&
           (bs->outer.drawText != bs->inner->drawText || bs->outer.drawTextColor != bs->inner->drawTextColor);
}
#endif
// G47 (this file's end, AAC): Undyne's arena drawn higher, the HUD in place. The route and the layer switch, each
// called in place of the one it calls (the same calls).
static void bs47Layer(Renderer* renderer, int32_t layer);
// bstall (this file's end, named Old late override): the Split's tall space for groups 47 and 100, each called in place of the G47
// function it calls first (the same calls).
static void bsTallLayer(Renderer* renderer, int32_t layer);
// battlesplit17 (at the end of this file, AAC): bsRouteAt for an automatic straddle, its arena copy cut at the band.
// battlesplit18 (at the end of this file, AAC): bsTouchRoom10 and the frame's CtrBattlesplit_setting with the move up
// (the same calls, other targets).
static int32_t bsTouchRoom18(Runner* runner, int32_t room);
static bool bsQuickNamed(const Runner* runner, int32_t room, int32_t k); // the quick fights (after bsTouchOn)
void CtrBattlesplit_quickShift(const Runner* runner, float dst[4], Renderer* shown, float* cut); // present asks it too
void CtrGameover_quickShift(Renderer* renderer, float dx, float dy); // the broken heart follows a shown move
#ifdef CTRPORT_M0B
extern bool CtrOmega_topLease;
#endif
#define BS_REPICK "bsRepick18"
int32_t CtrBattlesplit_layout18(void);
// battlesplit13 (ctr_renderer.c, appended): CtrRenderer_bsBegun with the split's bottom target made again when the
// screen set-up inside beginFrame dropped it. Called in place of CtrRenderer_bsBegun (same call).
bool CtrRenderer_bsBegun13(Renderer* renderer); bool CtrBattlesplit_begunBsr(Renderer* renderer); // battlesplit-rework

// ===[ Settings ]===

static BS_CODE int8_t bsParse(const char* line) {
    int value;
    if (sscanf(line, bsKeyFmt, &value) == 1 && value >= 0 && CTR_BATTLE_LAYOUT_COUNT > value) return (int8_t) (value + 1);
    return 0;
}

static BS_CODE int8_t bsReadFile(const char* path, int8_t* probe) {
    int8_t found = 0;
    FILE* f = fopen(path, bsRead);
    if (f == nullptr) return 0;
    char line[CTR_BATTLE_SETTINGS_BUFFER]; BS_M0B_FILE_BEGIN();
    unsigned flags = 0;
#ifdef CTRPORT_M0B_T1
    flags |= CTR_BATTLE_SETTINGS_LK2;
#endif
#ifdef CTRPORT_BS_PLACESWITCH
    flags |= CTR_BATTLE_SETTINGS_PLACE;
#endif
#if BS_PROBE_END == 64
    flags |= CTR_BATTLE_SETTINGS_STALE;
#endif
    while (CtrBattleSettings_readChunk(line, flags, f) != nullptr) {
        int8_t v = bsParse(line);
        if (v != 0) found = v;
        int p;
        if (probe != nullptr && sscanf(line, bsProbeFmt, &p) == 1 && p >= 0 && BS_PROBE_END > p) *probe = (int8_t) p;
        BS_M0B_FILE(probe, line);
#ifdef CTRPORT_BS_PLACESWITCH
        // settings.ini's battle_place_c too, for a run with no --ini (the .3dsx from the card, Azahar).
        if (probe != nullptr && sscanf(line, bsPlaceFmt, &p) == 1) bsPlaceC = p != 0 ? 2 : 1;
#endif
    }
    fclose(f);
    return found;
}

static BS_CODE void bsReadSettings(void) {
    BsState* st = &bsState;
    if (st->fileRead) return;
    st->fileRead = true;
    int8_t given = st->probe; // --ini's battle_probe wins over the file's
    st->file = bsReadFile(LoadScreen_settingsPath, &st->probe);
    if (given != 0) st->probe = given;
}

BS_CODE int32_t CtrBattlesplit_setting(void) {
    BsState* st = &bsState;
    if (st->menu != 0) return st->menu - 1;
    if (st->given != 0) return st->given - 1;
    bsReadSettings();
#if defined(CTRPORT_BS_PLACESWITCH) || defined(CTRPORT_BS_DEVSPLIT) // dev builds: CMakeLists.txt, devsplit
    return st->file != 0 ? st->file - 1 : CTR_BATTLE_LAYOUT_A; // the playtest: Split by default
#else
    return st->file != 0 ? st->file - 1 : CTR_BATTLE_LAYOUT_ORIGINAL;
#endif
}

BS_CODE void CtrBattlesplit_setSetting(int32_t value) {
    if (value >= 0 && CTR_BATTLE_LAYOUT_COUNT > value) bsState.menu = (int8_t) (value + 1);
}

// The test switches: none outside a bench run.
static BS_CODE int32_t bsProbe(void) {
    bsReadSettings();
    return bsState.probe != 0 && CtrBench_running() ? bsState.probe : 0;
}

// --ini lines: for this run only (a save never writes them). battle_probe too, so console rows can set the test
// switches (still honoured only while a bench runs).
BS_CODE bool CtrArgui_chainOverrideBattlesplit(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    int8_t v = bsParse(line);
    int p;
#ifdef CTRPORT_BS_PLACESWITCH
    if (v == 0 && sscanf(line, bsPlaceFmt, &p) == 1) {
        bsPlaceC = p != 0 ? 2 : 1;
        return true;
    }
#endif
    if (v == 0 && sscanf(line, bsProbeFmt, &p) == 1 && p >= 0 && BS_PROBE_END > p) {
        bsState.probe = (int8_t) p;
        return true;
    }
    if (v == 0) return BS_M0B_INI(line) __real_CtrArgui_override(settings, line, caps);
    bsState.given = v;
    return true;
}

// The options menu's save rewrites the display lines and drops the others: settings.ini's battle_layout line goes back,
// or the menu's value once it has changed it.
BS_CODE void CtrArgui_chainSaveEditsBattlesplit(const CtrDisplaySettings* before, const CtrDisplaySettings* after, const char* path,
                                                CtrDisplayCaps caps) {
    int8_t v = bsState.menu != 0 ? bsState.menu : bsReadFile(path, nullptr);
    __real_CtrArgui_saveEdits(before, after, path, caps);
    if (v == 0) return;
    FILE* f = fopen(path, bsAppend);
    if (f == nullptr) return;
    fprintf(f, bsSaveFmt, (int) (v - 1));
    fclose(f);
}

// ===[ Layout ]===

// Preset A's bottom screen: the arena layer moved up BS_A_UP rows, so the menu box (layer rows 125-195) is centred
// (85-155) and the HUD and buttons follow it. Layer rows
// 0-39 are not shown: the fights that draw there keep their bottom in place (no lift; design section 15).
#define BS_A_UP 40

BS_CODE bool CtrLayout_place(int32_t layout, int32_t bandRows, CtrLayoutPlace* out) {
    if (out == nullptr || 0 >= bandRows || bandRows > 240) return false;
    out->bandRows = (int16_t) bandRows;
    if (layout == CTR_BATTLE_LAYOUT_A) {
        out->topDy = (int16_t) ((240 - bandRows) / 2);
        out->bottomDy = -BS_A_UP;
        return true;
    }
    if (layout == CTR_BATTLE_LAYOUT_C) {
        out->topDy = (int16_t) (240 - bandRows);
        out->bottomDy = (int16_t) (2 - bandRows);
        return true;
    }
    return false;
}

BS_CODE void CtrLayout_policy(const CtrDisplaySettings* settings, CtrLayoutPolicy* out) {
    out->dialogueBottom = settings != nullptr && settings->dialogueBottom;
    out->battleLayout = CtrBattlesplit_setting();
}

// The strong definition of battletouch's weak one (ctr_bottom_view.h). With the game on the bottom screen it answers as
// battletouch's does: the view's corner (the room's, without views) and its width over 320. On a split frame the
// bottom screen shows the arena layer, room rows at 2 per pixel from the view's top, moved down by bottomDy rows.
#ifdef CTRPORT_M0B
static OT_SPLIT_CODE bool bottomViewComposed(Runner* runner) {
    return CtrM0b_touchShown() || CtrLayout_originalPadView(runner);
}
#endif

BS_CODE bool CtrLayout_bottomView(Runner* runner, CtrBottomView* out) {
    if (runner == nullptr || out == nullptr) return false;
    Bs* bs = bsState.bs;
    bool split = bsState.shown && bs != nullptr;
#ifdef CTRPORT_M0B
    bool composed = bottomViewComposed(runner);
    if (!split && !composed && !CtrScreens_onBottom) return false;
#else
    if (!split && !CtrScreens_onBottom && !CtrLayout_originalPadView(runner)) return false;
#endif
    if (runner->viewsEnabled && runner->views[0].enabled) {
        GMLCamera* cam = Runner_getCameraForView(runner, 0);
        if (cam == nullptr || 0 >= cam->viewWidth) return false;
        *out = (CtrBottomView) { cam->viewX, cam->viewY, (float) cam->viewWidth / 320.0f };
    } else {
        if (runner->currentRoom == nullptr) return false;
        *out = (CtrBottomView) { 0.0f, 0.0f, (float) runner->currentRoom->width / 320.0f };
    }
    // The quick lasers' play area centred in 3DS mode (CtrBattlesplit_quickShift): the pen's map moves with the picture.
    if (!split && CtrScreens_onBottom) {
        float dst[4] = { 0.0f, 0.0f, 320.0f, 240.0f };
        CtrBattlesplit_quickShift(runner, dst, nullptr, nullptr);
        out->roomX0 -= out->roomPerPx * dst[0];
        out->roomY0 -= out->roomPerPx * dst[1];
    }
#ifdef CTRPORT_M0B
    if (composed && BS_M0B_TOUCH_VIEW(out)) return true;
#endif
    if (split) out->roomY0 -= out->roomPerPx * (float) bs->place.bottomDy;
    return true;
}

// ===[ Classes ]===

// The class an object takes from its nearest parent with a class of its own (BS_TOP if none).

static BS_CODE int32_t bsObject(DataWin* dw, const char* want) {
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* name = dw->objt.objects[i].name;
        if (name != nullptr && strcmp(name, want) == 0) return (int32_t) i;
    }
    return -1;
}

// The battle room's index and the trigger and border objects', once per data file.
static BS_CODE void bsResolve(DataWin* dw) {
    BsState* st = &bsState;
    if (st->namesFor == dw) return;
    st->namesFor = dw;
    st->battleRoom = -1;
    for (uint32_t i = 0; dw->room.count > i; i++) {
        const char* name = dw->room.rooms[i].name;
        if (name != nullptr && strcmp(name, bsRoom) == 0) {
            st->battleRoom = (int32_t) i;
            break;
        }
    }
    const char* t = bsTriggers;
    for (int32_t k = 0; BS_TRIGGERS > k; k++, t += strlen(t) + 1) st->trigger[k] = bsObject(dw, t);
    t = bsBorders;
    for (int32_t k = 0; 4 > k; k++, t += strlen(t) + 1) st->border[k] = bsObject(dw, t);
}

// global.battlegroup, or -1 (as z_roomplan.c's battleGroup).
static BS_CODE int32_t bsGroup(Runner* runner) {
    BsState* st = &bsState;
    VMContext* ctx = runner->vmContext;
    if (ctx == nullptr || ctx->globalScopeInstance == nullptr) return -1;
    if (st->varFor != ctx) {
        ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) bsGroupVar);
        st->groupVar = 0 > slot ? -1 : (int32_t) ctx->varNameMap[slot].value;
        st->varFor = ctx;
    }
    if (0 > st->groupVar) return -1;
    RValue* value = IntRValueHashMap_findSlot(&ctx->globalScopeInstance->selfVars, st->groupVar);
    if (value == nullptr) return -1;
    if (value->type == RVALUE_REAL) return (int32_t) value->real;
    if (value->type == RVALUE_INT32) return value->int32;
    return -1;
}

// The first live instance of an object (or a child), or nullptr.
static BS_CODE Instance* bsLive(Runner* runner, int32_t o) {
    if (0 > o || runner->instancesByObject == nullptr) return nullptr;
    Instance** list = runner->instancesByObject[o];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
        if (!list[j]->destroyed) return list[j];
    }
    return nullptr;
}

#define BS_IN (bsState.bs->inner)
#ifdef CTRPORT_M0B
// The composer's (diag/ctr_m0b.inc's) helpers: an M0B build's only, since the legacy router went (retiredel).
// The drawing instance's class this draw: BS_TOP, BS_BOTTOM, BS_BOTH, BS_BY_CALL or BS_COVER (BY_ROW resolved), with
// BS_CHECK when the detector should see the draw's place.
static BS_CODE int32_t bsWant(Bs* bs, Runner* runner) {
    VMContext* vm = runner->vmContext;
    Instance* inst = vm->currentInstance;
    if (inst == nullptr || vm->currentEventType != EVENT_DRAW) return BS_TOP;
    int32_t object = inst->objectIndex;
    if (inst == bs->lastInst && object == bs->lastObject) return bs->lastWant;
    int32_t want = BS_TOP;
    if (0 <= object && bs->count > (uint32_t) object) {
        uint8_t c = bs->cls[object];
        bs->cls[object] = (uint8_t) (c | BS_SEEN);
        c &= BS_CLASS;
        want = c == BS_BY_ROW ? (inst->y >= bs->splitY ? BS_BOTTOM : BS_TOP) : (int32_t) c;
        // An object the detector has logged is not looked at again.
        if (bs->probe && (want == BS_TOP || want >= BS_BY_CALL) && (bs->cls[object] & BS_HIT) == 0) want |= BS_CHECK;
        if (want == BS_BOTTOM && bs->hideY > bs->viewTop) want |= BS_GUARD;
    }
    bs->lastInst = inst;
    bs->lastObject = object;
    bs->lastWant = want;
    return want;
}

static BS_CODE void bsplitSwitch(Bs* bs, Renderer* renderer, int32_t layer) {
    if (bs->layer == layer) return;
    CtrRenderer_bsLayer(renderer, layer);
    bs->layer = layer;
    bs->switches++;
}
#define BS_BOX(a, b, c, d) bsBox(r_, (a), (b), (c), (d))

static BS_CODE void bsBox(float* r, float x1, float y1, float x2, float y2) {
    r[0] = x1 < x2 ? x1 : x2;
    r[2] = x1 < x2 ? x2 : x1;
    r[1] = y1 < y2 ? y1 : y2;
    r[3] = y1 < y2 ? y2 : y1;
}

static BS_CODE void bsGrow(float* r, float x, float y) {
    if (r[0] > r[2]) {
        r[0] = r[2] = x;
        r[1] = r[3] = y;
        return;
    }
    if (r[0] > x) r[0] = x;
    if (x > r[2]) r[2] = x;
    if (r[1] > y) r[1] = y;
    if (y > r[3]) r[3] = y;
}

// A sprite's place: its texture item's target rectangle, scaled about the origin and turned by angleDeg (GameMaker:
// counterclockwise, y down). An unknown item: the point.
static BS_CODE void bsSpritePlace(float* r, Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                  float yscale, float angleDeg) {
    DataWin* dw = renderer->dataWin;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    if (dw != nullptr && 0 <= tpagIndex && dw->tpag.count > (uint32_t) tpagIndex) {
        TexturePageItem* t = &dw->tpag.items[tpagIndex];
        x0 = ((float) t->targetX - originX) * xscale;
        y0 = ((float) t->targetY - originY) * yscale;
        x1 = x0 + (float) t->targetWidth * xscale;
        y1 = y0 + (float) t->targetHeight * yscale;
    }
    r[0] = 1.0f;
    r[2] = 0.0f;
    float c = 1.0f, s = 0.0f;
    if (angleDeg != 0.0f) {
        float a = angleDeg * 0.017453292f;
        c = cosf(a);
        s = sinf(a);
    }
    const float xs[4] = { x0, x1, x1, x0 }, ys[4] = { y0, y0, y1, y1 };
    for (int32_t k = 0; 4 > k; k++) bsGrow(r, x + xs[k] * c + ys[k] * s, y - xs[k] * s + ys[k] * c);
}

static BS_CODE void bsPointsPlace(float* r, const float* xs, const float* ys, int32_t count, int32_t stride) {
    r[0] = 1.0f;
    r[2] = 0.0f;
    for (int32_t k = 0; count > k; k++) bsGrow(r, xs[k * stride], ys[k * stride]);
}

static BS_CODE void bsQuadPlace(float* r, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4) {
    bsBox(r, x1, y1, x2, y2);
    bsGrow(r, x3, y3);
    bsGrow(r, x4, y4);
}

// A vertex buffer's place: its submitted vertices' positions (clamped as ctrDrawVertexBuffer clamps them).
static BS_CODE void bsBufferPlace(float* r, const VertexBuffer* buffer, int32_t offset, int32_t count) {
    r[0] = 1.0f;
    r[2] = 0.0f;
    if (buffer == nullptr || buffer->format == nullptr || buffer->data == nullptr || buffer->format->stride == 0) return;
    const VertexFormat* f = buffer->format;
    int32_t n = (int32_t) (buffer->size / f->stride), e = 0;
    while (f->numElements > e && (f->elements[e].usage != VERTEX_USAGE_POSITION ||
                                  (f->elements[e].type != VERTEX_TYPE_FLOAT2 && f->elements[e].type != VERTEX_TYPE_FLOAT3)))
        e++;
    if (e >= f->numElements) return;
    if (0 > offset) offset = 0;
    if (offset > n) offset = n;
    if (0 > count || count > n - offset) count = n - offset;
    for (int32_t i = 0; count > i; i++) {
        float xy[2];
        memcpy(xy, buffer->data + (size_t) (offset + i) * f->stride + f->elements[e].offset, sizeof(xy));
        bsGrow(r, xy[0], xy[1]);
    }
}
#endif

static OT_SPLIT_CODE void originalDrawUnarmed(Runner* runner, int32_t gameW, int32_t gameH,
                                               bool debugShowCollisionMasks) {
    Renderer* renderer = runner->renderer;
    if (renderer != nullptr && renderer->vtable != nullptr && CtrLayout_originalTwin(renderer))
        CtrRenderer_originalTwinViews(runner, gameW, gameH, debugShowCollisionMasks, __real_Runner_drawViews);
    else
        __real_Runner_drawViews(runner, gameW, gameH, debugShowCollisionMasks);
}
#ifdef CTRPORT_PLAY_ADMISSION
static void m0bFlightDrawDone(Runner* runner);
#endif

// main.c's Draw: the room's draws, with the composer's door around them (CtrM0b_leave takes the frame when the draw
// path made its targets, CtrM0b_left ends it); every other frame is Original.
BS_CODE void __wrap_Runner_drawViews(Runner* runner, int32_t gameW, int32_t gameH, bool debugShowCollisionMasks) {
    BS_M0B_LEAVE();
    originalDrawUnarmed(runner, gameW, gameH, debugShowCollisionMasks);
    BS_M0B_LEFT();
#ifdef CTRPORT_PLAY_ADMISSION
    m0bFlightDrawDone(runner);
#endif
}

// ===[ Arming ]===

static BS_CODE void bsFree(Bs* bs) {
    if (bs->cls != nullptr) {
        for (uint32_t i = 0; bs->count > i; i++) {
            if ((bs->cls[i] & BS_SEEN) == 0) continue;
            const char* name = bs->renderer->dataWin != nullptr ? bs->renderer->dataWin->objt.objects[i].name : nullptr;
            logInfo(bsLogObject, (int) bs->room, name != nullptr ? name : bsUnnamed, (int) (bs->cls[i] & BS_CLASS));
        }
        free(bs->cls);
    }
    free(bs->hitBottom);
    logInfo(bsLogDisarm, (int) bs->room, (unsigned) bs->frames, (unsigned) bs->maxSwitches);
    free(bs);
}

// The scene table's (this file's end): the calls below go there.
static bool bsGroupSplitsS3(int32_t group);
static bool bsHasTableS3(int32_t group);
static bool bsPlaceS3(int32_t layout, int32_t group, CtrLayoutPlace* out);

// W1's twins of CtrBattlesplit_layout18 and bsGroupSplits10 (the entry, this file's end): the arming condition's calls.
static int32_t bsLayoutE(void);
static bool bsGroupSplitsE(int32_t group);
#ifdef CTRPORT_M0B
static bool bsEntryArmsE(Renderer* renderer, int32_t group); // entryall: the entry's arming, the composer's answer
#endif

// soulentry: the one armed battle that opens in a SOUL turn, Undyne's (47). All of her starters (her trigger in
// room 134, her chase in 135-137) set global.border 12 and stand where PC's entry flight aims at her SOUL's place
// (xx + 156, yy + 116), and that small box opens at the PC place: her scene's lift (undertale-undyne.json, trk_lift)
// is 0 on the battle's first frame (Azahar, room 134: the SOUL at bottom (159,119)). So her flight keeps PC's target
// (bsSlLand; a target of our own from another room could land after the room change, since distance_to_point measures
// to the box edge) and lands unlifted: her entry's lift is 0 (CtrBattlesplit_entryW1), not the menu box's 40
// (bsFDest), which put the landing 40 rows above her SOUL.
#define BS_SL_TURN 47

// An encounter's entry Bs (retiredel: state only). The composer's door takes the entry's frames on it
// (diag/ctr_m0b.inc, m0bEntryBs): its view, place and lift, which the entry scenes' soul_drop reads. Nothing draws,
// clears or presents through it: no class table, no outer table, no renderer preparation. Same size as the legacy
// route's (0x2080: Bs, then its projection state, which the adapter reads after it).
static BS_CODE Bs* bsMakeE(Renderer* renderer, Runner* runner, int32_t layout, int32_t group, bool probe) {
    Bs* bs = (Bs*) calloc(1, 0x2080);
    if (bs == nullptr) return nullptr;
    bs->renderer = renderer;
    bs->room = runner->currentRoomIndex;
    bs->layout = layout;
    bs->group = group;
    bs->probe = probe;
    bs->lastObject = -1;
    if (!bsPlace10(layout, group, &bs->place)) {
        free(bs);
        return nullptr;
    }
    logInfo(bsLogArm, (int) bs->room, (int) layout, (int) bs->place.bandRows, (int) bs->place.topDy, (int) bs->place.bottomDy);
    return bs;
}

// ===[ Battle rooms for the layout's move up (Stylus's own move is retired) ]===

// 2 a battle's first room for the move up (room_battle's is decided by its group), 1 a room that keeps a move up
// (the game over after a battle), 0 elsewhere. Omega Flowey's room (room_floweyx) is in neither.
static BS_CODE int32_t bsTouchRoom(Runner* runner, int32_t room) {
    if (room == bsState.battleRoom) return 2;
    if (0 > room || (uint32_t) room >= runner->dataWin->room.count) return 0;
    const char* name = runner->dataWin->room.rooms[room].name;
    if (name == nullptr) return 0;
    int32_t k = 0;
    for (const char* t = bsTouchRooms; *t != '\0'; t += strlen(t) + 1, k++) {
        if (strcmp(name, t) == 0) return BS_TOUCH_STARTS > k ? 2 : 1;
    }
    return 0;
}

// Asriel (255, 256) and the Lost Souls inside his fight (87-90) stay where the player put the game: moving back to the
// top needs the top screen's 384,000 B of VRAM in the most starved scenes (the same goes for Omega Flowey).
static BS_CODE bool bsTouchGroup(int32_t group) {
    return group != 255 && group != 256 && (87 > group || group > 90);
}

#ifdef CTRPORT_M0B // bsTouchOn's callers: ctr_m0b.inc's m0bTouch, and CtrM0Rec_touchOn (M0REC implies M0B in CMake)
static OT_SPLIT_CODE int32_t bsTouchProbe(void) {
    return CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL ? 0 : bsProbe();
}

static OT_SPLIT_CODE int32_t bsTouchMode(void) {
    return CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL ?
        CTR_BATTLETOUCH_OFF : CtrBattletouch_modeNow();
}

// Applied Split stylus setting, independent of screen ownership; bench probe bit 8 can also force it on.
static BS_CODE bool bsTouchOn(void) {
    return bsTouchMode() != CTR_BATTLETOUCH_OFF ||
           (CtrBench_running() && (bsTouchProbe() & 8) != 0);
}
#ifdef CTRPORT_M0REC
bool CtrM0Rec_touchOn(void) { return bsTouchOn(); }
#endif
#endif

// ===[ The quick fights ]===
// The four Waterfall spear and six laser quick fights: a source room's obj_battlerquick goes to room_fastbattle (the
// pack's Original scene, route 1 reason 33) and back. Where the fight shows:
//   - 3DS mode (Battle layout Split) with the stylus on: the Bottom, whatever the Game screen, even when that is
//     set to Top. With
//     the game on Top it moves below for the fight (bsQuickMove: the retained automatic move, CtrLayout_moveGame) and
//     back after it; a game over that follows keeps it below, as the move up keeps one on Top.
//   - Otherwise it follows the Game screen: bsTouchRoom18 never makes the layout's move up here.
// Asked every frame, so a stylus, layout or Game screen change in the fight applies at once. A Game screen pick in a
// menu ends the move (CtrLayout_autoDown false); the rule then decides again from where the player put the game.
enum { BS_QUICK_ROOM = 1, BS_QUICK_OVER = 3 }; // bsTouchRooms' quick fight room and game-over room
enum { BS_QUICK_ON = 1, BS_QUICK_GIVEN = 2 }; // GIVEN: this move set CtrScreens_gameGiven (a test)
extern bool CtrScreens_gameGiven;
// Layout's own header: CtrLayout_moveGame, CtrLayout_autoDown and the move's carries (CTR_LAYOUT_QUICK_*).
#include "ctr_layout.h"
#ifdef CTRPORT_M0B
static bool bsQuickCrossedE(Bs* bs); // (this file's end, after the composer's door)
static void bsQuickPresentedE(Renderer* renderer, bool skipped, bool whole, int32_t room, bool entry);
#define BS_QUICK_BSS __attribute__((section(".bss_bsentry_late,\"aw\",%nobits @")))
static uint8_t bsQuickWas BS_QUICK_BSS;   // the last frame was the quick fight's room
// quickcentre: what the move this frame start made carries to the game's new screen (ctr_layout.h's
// CTR_LAYOUT_QUICK_*; 0 the game's last frame, as before), taken once by z_layout.c's CtrLayout_carry18 and dropped at
// the next frame start.
static uint8_t bsQuickCarry BS_QUICK_BSS;
static float bsQuickPanel[2] BS_QUICK_BSS; // the game rectangle present showed last (width, height), for the flight
#endif

// The room is bsTouchRooms' k-th name.
static BS_CODE bool bsQuickNamed(const Runner* runner, int32_t room, int32_t k) {
    if (0 > room || (uint32_t) room >= runner->dataWin->room.count) return false;
    const char* name = runner->dataWin->room.rooms[room].name;
    const char* t = bsTouchRooms;
    while (k-- > 0) t += strlen(t) + 1;
    return name != nullptr && strcmp(name, t) == 0;
}

#ifdef CTRPORT_M0B
static const char bsLogQuick[] = "battlesplit: room %d: the quick fight's game goes to the %s screen (stylus %d)\n";
static const char bsLogQuickDrop[] = "battlesplit: room %d: a Game screen pick ended the quick fight's move\n";
static const char bsLogQuickCarry[] = "battlesplit: room %d: the quick fight's move carries %s\n";
static BS_CODE void bsQuickMove(Renderer* renderer, int32_t room, bool below, uint32_t carry) {
    BsState* st = &bsState;
    bsQuickCarry = (uint8_t) carry;
    if (carry != 0) logInfo(bsLogQuickCarry, (int) room, carry == CTR_LAYOUT_QUICK_KEEP ? "the Bottom's own picture" : "black");
    if (below) {
        st->quick = BS_QUICK_ON;
        if (CtrBench_running() && !CtrScreens_gameGiven) {
            CtrScreens_gameGiven = true;
            st->quick |= BS_QUICK_GIVEN;
        }
        CtrScreens_game = 1;
        st->quickSaved = (uint8_t) CtrLayout_moveGame(renderer, true, 0);
    } else {
        CtrScreens_game = 0;
        if ((st->quick & BS_QUICK_GIVEN) != 0) CtrScreens_gameGiven = false;
        st->quick = 0;
        CtrLayout_moveGame(renderer, false, st->quickSaved);
    }
    logInfo(bsLogQuick, (int) room, below ? "bottom" : "top", (int) bsTouchOn());
}

// Before the frame, after the room block (outside the GPU frame, as the move up): make or end the quick fight's move.
// quickcentre, the move's carry: it keeps the SOUL and the fading box from jumping to the top screen.
// Into the fight after the composed crossing (bsQuickCrossedE: the source room's last frame
// was the quick entry's, the SOUL on the Bottom where the fight's first frame shows it) the Bottom keeps its own
// picture: no field frame is carried there. Out of the fight straight from its room (its fade ended on the Bottom) the
// Top gets black until the field's first frame, which PC fades in from black. A game over's way out and a setting
// changed in the fight carry as before. A carry no move took (none made, or screensMoveGame's) is dropped here next
// frame.
static BS_CODE void bsQuickFrame(Renderer* renderer, Runner* runner, int32_t room) {
    BsState* st = &bsState;
    bsQuickCarry = 0;
    if (st->quick != 0 && !CtrLayout_autoDown()) {
        if ((st->quick & BS_QUICK_GIVEN) != 0 && CtrScreens_game != 1) CtrScreens_gameGiven = false;
        st->quick = 0;
        logInfo(bsLogQuickDrop, (int) room);
    }
    bool in = bsQuickNamed(runner, room, BS_QUICK_ROOM), was = bsQuickWas != 0;
    bsQuickWas = in;
    bool want = in && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_A && bsTouchOn();
    if (st->quick != 0) {
        if (!want && !bsQuickNamed(runner, room, BS_QUICK_OVER))
            bsQuickMove(renderer, room, false, !in && was ? CTR_LAYOUT_QUICK_BLACK : 0);
    } else if (want && CtrScreens_game == 0) {
        bsQuickMove(renderer, room, true, bsQuickCrossedE(st->bs) ? CTR_LAYOUT_QUICK_KEEP : 0);
    }
}

// CtrLayout_carry18's question: the carry asked for this frame's move, once.
BS_CODE uint32_t CtrBattlesplit_quickCarryTake(void) {
    uint32_t carry = bsQuickCarry;
    bsQuickCarry = 0;
    return carry;
}
#endif

// The ten quick fights in 3DS mode, the lasers' and the spears': their box is centred both vertically and
// horizontally on the panel that shows it. PC draws it below
// the view's centre, the lasers' right of it too (lasers: PC pixels 129-275 by 125-194, global.idealborder 258-547 by
// 250-385 in the 640x480 view; spears: 119-200 by 125-194, 237-397 by 250-385; each border drawn from its edge 5 room
// pixels right or down, BS_QUICK_FRAME). The picture of the box moves so its drawn centre is the centre of the panel
// that shows it: the shift uses the presented rectangle's dimensions (including Wide), and CtrLayout_bottomView applies
// its inverse to the pen. The HUD row under the box (LV, HP label, bars and numbers, room rows 400 to
// 420) stays where PC draws it: *cut is its band's first
// row on the unmoved rectangle (the frame's bottom edge, room 390), and present shows the rows from there down unmoved.
// Nothing the game reads changes: the SOUL, the bars' Draw-time hits and every position stay PC's. The bars and the
// spears draw only inside the box (the blue bar object's Draw tests idealborder[0] < x <= idealborder[1]; the spear's
// Draw is draw_self_border), so the move shows nothing PC keeps off screen and no ink crosses the band's edge. Original
// keeps PC's place.
#ifdef CTRPORT_M0B
static const char bsQuickVars[] = "flag\0idealborder\0";
enum { BS_QUICK_FRAME = 5 }; // the border objects' sprites: each drawn from its idealborder edge, 5 room pixels thick
static BS_CODE bool bsQuickGlobal(VMContext* vm, const char* name, int32_t index, GMLReal* out) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    if (0 > slot) return false;
    RValue* array = IntRValueHashMap_findSlot(&vm->globalScopeInstance->selfVars, (int32_t) vm->varNameMap[slot].value);
    if (array == nullptr || array->type != RVALUE_ARRAY) return false;
    RValue v = GMLArray_getOnArrayRef(array, index);
    if (v.type != RVALUE_REAL && v.type != RVALUE_INT32) return false;
    *out = RValue_toReal(v);
    return true;
}

// The quick fight's drawn frame in room units (left, right, top, bottom: idealborder's edges, the right and bottom ones
// plus BS_QUICK_FRAME), for a spear (global.flag[370] 1) or laser (2, 3) fight in 3DS mode; false in Original, or before
// the starter set the flag and the border.
static BS_CODE bool bsQuickBox(VMContext* vm, GMLReal b[4]) {
    GMLReal kind;
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_A || !bsQuickGlobal(vm, bsQuickVars, 370, &kind) ||
        !(kind == 1.0 || kind == 2.0 || kind == 3.0))
        return false;
    for (int32_t k = 0; 4 > k; k++)
        if (!bsQuickGlobal(vm, bsQuickVars + sizeof "flag", k, &b[k])) return false;
    b[1] += BS_QUICK_FRAME;
    b[3] += BS_QUICK_FRAME;
    return true;
}

// The whole panel pixels (s[0], s[1]) that put that frame's centre at the centre of dst, which shows the view at (vx, vy),
// vw by vh room units.
static BS_CODE void bsQuickPx(const GMLReal b[4], float vx, float vy, float vw, float vh, const float dst[4], float s[2]) {
    float dx = vx + vw * 0.5f - (float) ((b[0] + b[1]) * 0.5);
    float dy = vy + vh * 0.5f - (float) ((b[2] + b[3]) * 0.5);
    float perX = dst[2] / vw, perY = dst[3] / vh;
    s[0] = floorf(dx * perX + 0.5f);
    s[1] = floorf(dy * perY + 0.5f);
}
#endif

// shown: present's renderer (nullptr for the pen map), which also keeps the rectangle's size for the entry's flight
// (bsQuickLand). Every shown frame in the quick room tells the game-over screen the shown displacement in room units (0, 0
// when nothing moved: Original), so a death's broken heart starts where the SOUL was last seen (CtrGameover_quickShift);
// the game over room shares the battle room's 640x480 view. cut (or nullptr): the HUD band's first row on the unmoved
// rectangle, -1 when nothing moved.
BS_CODE void CtrBattlesplit_quickShift(const Runner* runner, float dst[4], Renderer* shown, float* cut) {
#ifdef CTRPORT_M0B
    if (cut != nullptr) *cut = -1.0f;
    if (shown != nullptr) bsQuickPanel[0] = dst[2], bsQuickPanel[1] = dst[3];
    if (runner == nullptr || runner->dataWin == nullptr || runner->vmContext == nullptr ||
        runner->vmContext->globalScopeInstance == nullptr || !bsQuickNamed(runner, runner->currentRoomIndex, BS_QUICK_ROOM))
        return;
    GMLReal b[4];
    GMLCamera* cam = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView((Runner*) runner, 0) : nullptr;
    bool moved = cam != nullptr && 0 < cam->viewWidth && 0 < cam->viewHeight && bsQuickBox(runner->vmContext, b);
    float roomX = 0.0f, roomY = 0.0f;
    if (moved) {
        float s[2], vw = (float) cam->viewWidth, vh = (float) cam->viewHeight;
        bsQuickPx(b, cam->viewX, cam->viewY, vw, vh, dst, s);
        if (cut != nullptr) *cut = dst[1] + floorf(((float) b[3] - cam->viewY) * (dst[3] / vh) + 0.5f);
        dst[0] += s[0];
        dst[1] += s[1];
        roomX = s[0] / (dst[2] / vw);
        roomY = s[1] / (dst[3] / vh);
    }
    if (shown != nullptr) CtrGameover_quickShift(shown, roomX, roomY);
#else
    (void) runner;
    (void) dst;
    (void) shown;
    if (cut != nullptr) *cut = -1.0f;
#endif
}
#ifndef CTRPORT_M0B
// retiredel: a build without the composer (a release build can be one) has no Split. A room
// that is a battle's for battlesplit (the battle room, a room with its own split scene such as room 307's: bsTouchRoom10,
// an encounter's entry: bsLatchE) with Split chosen plays in Original layout and says so once a room visit: a registered
// UNEXPECTED notice (tools/compose/test_m0b_names.py), never silent. Asked every frame, as the entry's latch comes after
// the room's first frame. The game below is no Split request in the battle room (Original on the
// bottom screen), but is one at an entry, whose lift was drawn already.
static int32_t bsUnbuiltRoom1; // the room said + 1; 0 after a room change
static BS_CODE void bsUnbuiltSay(Runner* runner, int32_t room) {
    const BsState* st = &bsState;
    if (!st->roomBattle || bsUnbuiltRoom1 == room + 1 || CtrBattlesplit_layout18() == CTR_BATTLE_LAYOUT_ORIGINAL ||
        (room == st->battleRoom && CtrScreens_gameBelow())) return;
    bsUnbuiltRoom1 = room + 1;
    logInfo("battlesplit: room %d group %d: Split is chosen and this build has no Split renderer: the battle "
            "plays in Original layout (game frame %d; M0B_SPLIT_UNBUILT)\n", (int) room,
            (int) bsGroup10(runner), (int) runner->frameCount);
}
#endif

// Before the frame (before Step): the room's latches and an encounter's entry Bs. Nothing here splits
// a frame: Split is the composer's (the legacy Split renderer is gone), taken by the draw path's
// door (diag/ctr_m0b.inc, CtrM0b_frameStart) in a build that has one, and Original in any other. The entry's Bs is state
// only (bsMakeE): the door composes the entry's frames on it; the battle room's frames are the door's own.
BS_CODE void CtrRenderer_chainBeginFrameBattlesplit(Renderer* renderer) {
    BsState* st = &bsState;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (BS_DRAWVIEWS_WRAPPED && runner != nullptr && runner->renderer == renderer && runner->dataWin != nullptr) {
        int32_t room = runner->currentRoomIndex;
        if (room != st->lastRoom) {
            bsResolve(runner->dataWin);
            st->lastRoom = room;
            st->roomBattle = room == st->battleRoom && room >= 0;
#ifndef CTRPORT_M0B
            bsUnbuiltRoom1 = 0;
#endif
#ifdef CTRPORT_M0B
            if (!CtrOmega_topLease)
#endif
                bsTouchRoom18(runner, room);
        }
#ifdef CTRPORT_M0B
        bsQuickFrame(renderer, runner, room);
#endif
#ifndef CTRPORT_M0B
        bsUnbuiltSay(runner, room);
#endif
        // Split admission and entry preparation are independent of the stylus setting.
        bool split = false;
        int32_t layout = CTR_BATTLE_LAYOUT_ORIGINAL, group = -1, probe = 0;
        if (st->roomBattle) layout = bsLayoutE();
        if (layout != CTR_BATTLE_LAYOUT_ORIGINAL) {
            group = bsGroup10(runner);
            probe = bsProbe();
            split = (bsGroupSplitsE(group) || ((probe & 2) != 0 && bsHasTableS3(group))) && !CtrScreens_gameBelow();
        }
        // The entry's Bs lives through the entry's room only: the battle room's frames are the door's stand-in's.
        bool entry = split && room != st->battleRoom;
#ifdef CTRPORT_M0B
        // entryall: an encounter's entry for a battle the composer would compose (m0bBattleSplits: m0bAdmit's own ask of
        // the battle room's scene, as a trial), not the legacy table's; its frames are then the generic entry's or its
        // exact row's (Compose_entryKey at the admission), or refused with the notice.
        if (room != st->battleRoom)
            entry = layout != CTR_BATTLE_LAYOUT_ORIGINAL && !CtrScreens_gameBelow() && bsEntryArmsE(renderer, group);
#endif
        Bs* bs = st->bs;
        if (bs != nullptr && (!entry || bs->renderer != renderer || bs->layout != layout || bs->room != room || bs->group != group ||
                              bs->probe != ((probe & 1) != 0))) {
            bsFree(bs);
            st->bs = nullptr;
        }
        if (entry && st->bs == nullptr) st->bs = bsMakeE(renderer, runner, layout, group, (probe & 1) != 0);
    } else if (st->bs != nullptr) {
        bsFree(st->bs);
        st->bs = nullptr;
    }
    BS_M0B_START(renderer);
    __real_CtrRenderer_beginFrame(renderer);
    BS_M0B_BEGUN(renderer);
}

// The frame's end: the composer's present on a frame its door took (CtrM0b_present), then the post-kick.
BS_CODE void CtrRenderer_chainEndFrameBattlesplit(Renderer* renderer) {
    BS_M0B_PRESENT(renderer);
    CTR_ENDFRAME_POSTKICK(renderer);
}

// ===[ Placement (c) ]===
// (c) is the default: the layer's rows above BS_C_SEAM move up by the encounter's
// lift (the box centred, as in (b)), and the rows from BS_C_SEAM down (the HP line and FIGHT/ACT/ITEM/MERCY) stay at
// the very bottom, with the lift's rows between them black. A fight whose shots cross the seam would be torn there,
// so it keeps (b), the whole bottom moved up: bsSeamB, one bit per group. At lift 0 the two are
// the same picture. Appended after the earlier constants (code and table), so nothing before them moves.
#define BS_CONST5 __attribute__((section(".rodata_battlesplit5")))
#define BS_CODE5 __attribute__((noinline, section(".text_battlesplit5")))
#ifndef BS_C_SEAM
#define BS_C_SEAM 196
#endif
// (b) for these groups that cross the seam: 42, 49, 50, 52, 55, 60, 68, 76, 77, 78, 135, 140, and every lifted
// fight measured to cross it (all 65 fights, Old and New the same: 6, 30, 31, 33, 36, 41, 44, 61-67,
// 79, 82, 84, 85, 120, 125-127, 131-134). Not 20 (Napstablook): his
// close seam keeps the HP line and the buttons at the foot, though his tears cross it.
// Not 49, 52 and 78 (the Royal Guards, Pyrope): the box-follow lift (this file's end) lifts them only while nothing
// crosses the seam, so they are (c), the HP line and the buttons at the foot. With the centred default,
// every group above is followed, lifted only in its menu (its attacks' cap is 0, the PC place), so they are (c)
// too: the HP line and the buttons stay at their PC rows when the menu box is centred (140 by its own row).
static const uint8_t bsSeamB[33] BS_CONST5 = { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                               0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                               0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 };

// The layer row the bottom splits at this frame: BS_C_SEAM in (c), 0 for one piece ((b), or no lift).
int32_t CtrDatesplit_seamOutside(int32_t group);
BS_CODE5 int32_t CtrBattlesplit_seam(void) {
    Bs* bs = bsState.bs;
    if (bs == nullptr || bs->place.bottomDy >= 0) return 0;
#ifdef CTRPORT_BS_PLACESWITCH
    if (bsPlaceC != 0) return bsPlaceC == 2 ? BS_C_SEAM : 0;
#endif
    int32_t g = bs->group;
    if ((uint32_t) g >= sizeof(bsSeamB) * 8u) {
#if defined(__arm__)
        // An ordinary C call reorders existing functions and shrinks this slot.
        // Keep its 8 B tail and r0/r2/r3 clobbers; the helper ABI is checked.
        register int32_t tailGroup __asm__("r3") = g;
        __asm__ volatile("mov r0, %0\n\tb CtrDatesplit_seamOutside"
                         : "+r" (tailGroup) : : "r0", "r2", "cc");
        __builtin_unreachable();
#else
        return CtrDatesplit_seamOutside(g);
#endif
    }
    bool b = (bsSeamB[g >> 3] & (1u << (g & 7))) != 0;
    return b ? 0 : BS_C_SEAM;
}
// The cameras' release form (M0B_TC_FRONT: m0b's T1 with the two cameras): the runner's run draws reach the cameras'
// own entries first (CtrTcRun_*, diag/ctr_m0b.inc and ctr_m0b_fast.inc, selected by their callers: ctr_magic_legacy.inc
// and, on the Old, ctr_fbrtall.c), which make the cameras' ask that CtrM0b_runAt and CtrM0b_batch make in other builds
// and then call the split's run wrappers below by their own names. So the wrappers keep the bodies, names and slots of
// the build without cameras: the ask in CtrM0b_runAt and CtrM0b_batch would grow
// .text_battlesplit11f by 116 B and leave a 40 B CtrM0b_batch in ordinary late text.
#if defined(CTRPORT_M0B) && defined(CTRPORT_M0B_T1) && defined(CTRPORT_TWOCAM) && defined(UTK_PLAIN_RUNS)
#define M0B_TC_FRONT 1
#endif

// For touch (battletouch): true when the bottom is two pieces this frame. Screen rows from *seamY down show the layer
// unlifted (the HP line and buttons), rows above *seamY - *lift show it lifted (CtrLayout_bottomView), and the rows
// between are black. The lift can end mid-battle (the guard), so callers ask every frame.
BS_CODE5 bool CtrLayout_bottomSeam(int32_t* seamY, int32_t* lift) {
    Bs* bs = bsState.bs;
    BS_M0B_TOUCH_SEAM(seamY, lift);
    if (!bsState.shown || bs == nullptr) return false;
    int32_t seam = CtrBattlesplit_seam();
    if (seam == 0) return false;
    if (seamY != nullptr) *seamY = seam;
    if (lift != nullptr) *lift = -bs->place.bottomDy;
    return true;
}

// ===[ Menu-pick log ]===
// One line per FIGHT/ACT/ITEM/MERCY pick in a split battle, so a console log can time the bottom after a pick: the
// frame id, the frames from the pick to the first frame with text in the box rows (0: the pick's own frame), and how
// many split frames in between had nothing drawn on the bottom (a black bottom). The pick is the frame whose Step
// moved global.bmenuno off the button row (global.myfight, global.mnfight and bmenuno all 0 the split frame before).
// The text counted is the box's (layer rows from the standard band down to BS_C_SEAM): the HP line is below it. Own
// section, appended after the earlier tables (.text_battlesplit6), so nothing before it moves; the layer clear's call
// into it replaces a call of the same shape. The line is bsPresent8's (below).
//
#include <3ds.h>
#define BS_CODE6 __attribute__((noinline, noipa, section(".text_battlesplit6")))
#define BS_CONST6 __attribute__((section(".rodata_battlesplit6")))
static const char bsPickVars[] BS_CONST6 = "myfight\0mnfight\0bmenuno\0";

#ifdef CTRPORT_M0B
// The existing route's box-text count, read by the composer's text entries (diag/ctr_m0b.inc, ctr_m0b_fast.inc).
static BS_CODE6 void bsPickText(float y) {
    Bs* bs = bsState.bs;
    if (bs != nullptr && y >= bs->splitY && bs->pickSeamY > y) bs->boxText++;
}

// UT.all.writer-row: G092's command box ink is under the band (the Bottom arena), above the HUD. Keep the
// native writer's other text, including Top speech and draws to an independent game surface.
static BS_CODE6 bool bsTapBoxInk(Renderer* renderer, const char* text, float y) {
    const Bs* bs = bsState.bs;
    if (bs == nullptr || text == nullptr || *text == '\0' || renderer->drawAlpha <= 0.0f ||
        !CtrRenderer_bsAppBound(renderer)) return false;
    float seam = bs->viewTop + (bs->viewBottom - bs->viewTop) * ((float) BS_C_SEAM / 240.0f);
    return y >= bs->splitY && y < seam && CtrBattletouch_tapMaskWriter(renderer->runner);
}
static inline bool bsTapBoxText(Renderer* renderer, const char* text, float y) {
    return __builtin_expect(CtrBattletouch_tapBoxMask, 0) && bsTapBoxInk(renderer, text, y);
}
#endif

// IntRValueHashMap_findSlot's lookup, copied: a second call of the header's inline function made GCC emit it out of
// line in .text.* and stop inlining it into bsGroup, which moved bsGroup and everything after it.
static BS_CODE6 RValue* bsPickFind(IntRValueHashMap* map, int32_t key) {
    if (map->capacity == 0) return nullptr;
    uint32_t mask = map->mask, idx = ((uint32_t) key * 0x9E3779B9u) & mask;
    while (true) {
        int32_t slotKey = map->entries[idx].key;
        if (slotKey == key) return &map->entries[idx].value;
        if (slotKey == INT_RVALUE_HASHMAP_EMPTY_KEY) return nullptr;
        idx = (idx + 1) & mask;
    }
}

// A global's value as an integer (the three bsPickVars), or -1.
static BS_CODE6 int32_t bsPickGlobal(Bs* bs, Runner* runner, int32_t k) {
    VMContext* ctx = runner->vmContext;
    if (ctx == nullptr || ctx->globalScopeInstance == nullptr) return -1;
    if (bs->pickVm != ctx) {
        const char* n = bsPickVars;
        for (int32_t i = 0; 3 > i; i++, n += strlen(n) + 1) {
            ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) n);
            bs->pickVar[i] = 0 > slot ? -1 : (int32_t) ctx->varNameMap[slot].value;
        }
        bs->pickVm = ctx;
    }
    if (0 > bs->pickVar[k]) return -1;
    RValue* value = bsPickFind(&ctx->globalScopeInstance->selfVars, bs->pickVar[k]);
    if (value == nullptr) return -1;
    if (value->type == RVALUE_REAL) return (int32_t) value->real;
    if (value->type == RVALUE_INT32) return value->int32;
    return -1;
}

#include "ctr_frame_pacer.h"

// ===[ Captures of the box (Muffet's fake border) ]===
// sprite_create_from_surface of the application surface on a split frame: the box's rows are drawn on the arena layer,
// so a capture of them from the application surface's half view would read black. CtrRenderer_bsSpriteFrom9
// (ctr_renderer.c) reads the layer instead when the region reaches below the split (splitY), else the half view as
// before; only for her fake border's own capture (group 56, obj_fakeborderdraw drawing), any other capture goes
// straight to the inner table, as with no hook. Own sections (.rodata_battlesplit9, .text_battlesplit9).
#define BS_CODE9 __attribute__((noinline, noipa, section(".text_battlesplit9")))
int32_t CtrRenderer_bsSpriteFrom9(Renderer* renderer, RendererVtable* inner, float split, int32_t surfaceID, int32_t x, int32_t y, int32_t w,
                                  int32_t h, bool removeback, bool smooth, int32_t xorig, int32_t yorig, int32_t* layer);

// Only Muffet's fake border is read from the layer: every other capture keeps the PC's source, the half
// view. Undyne's death wave (group 47, obj_undynesiner2) captures her top-layer body in a region that reaches below the
// split; the layer has black there.


// The capture's own: Muffet's encounter, and the drawing instance is her fake border. The name is compared by hand:
// with strcmp of this constant, GCC lays out four functions of the first battlesplit block and six of its constants
// in another order (base addresses move).
#define BS_MUFFET 56

// ===[ The scene table ]===
// The admissions, places and encounter tables from the scene table (ctr_layout.h; romfs:/layout/undertale.lst,
// which build.sh resolves from tools/layout/undertale-scenes.json against the player's data.win). Without a good one
// (no every-room row: no file, or one that failed a check) no encounter is admitted: every battle is Original.
// There are no compiled tables to fall back on. A scene with a placement
// mode other than 0 to BS_MODE_LAST (1 to 5: the close seam; 6 to 8: the group and Mettaton EX scenes,
// which the composer draws) is not admitted.
// Its own section, appended after layout's (late_reserve.ld), so nothing before it moves.
#include "ctr_layout.h"
#define BS_MODE_LAST 8
#define BS_CODE_S3 __attribute__((noinline, noipa, section(".text_bsscene")))

// The encounter's scene (room_battle, group) with placement mode 0 to BS_MODE_LAST, or nullptr; *any: the every-room
// row, nullptr without a good table.
static BS_CODE_S3 const CtrLayoutScene* bsSceneS3(DataWin* dw, int32_t group, const CtrLayoutScene** any) {
    *any = CtrLayout_scene(dw, -1, -1);
    if (*any == nullptr || 0 > group || 0 > bsState.battleRoom) return nullptr;
    const CtrLayoutScene* s = CtrLayout_scene(dw, bsState.battleRoom, group);
    return s != nullptr && BS_MODE_LAST >= s->mode ? s : nullptr;
}

// Admitted (split) or a bench run's battle_probe bit 2 (the encounter has entries of its own); no table: neither.
static BS_CODE_S3 bool bsAdmitS3(int32_t group, bool split) {
    const CtrLayoutScene* any;
    const CtrLayoutScene* s = bsSceneS3(bsState.namesFor, group, &any);
    return s != nullptr && (split ? (s->flags & CTR_LAYOUT_SCENE_SPLIT) != 0 : s->count != 0);
}

static BS_CODE_S3 bool bsGroupSplitsS3(int32_t group) {
    return bsAdmitS3(group, true);
}

static BS_CODE_S3 bool bsHasTableS3(int32_t group) {
    return bsAdmitS3(group, false);
}

static BS_CODE_S3 bool bsPlaceS3(int32_t layout, int32_t group, CtrLayoutPlace* out) {
    const CtrLayoutScene* any;
    const CtrLayoutScene* s = bsSceneS3(bsState.namesFor, group, &any);
    int32_t band = BS_BAND_STANDARD, up = BS_A_UP;
    if (s != nullptr) {
        if (s->band != 0) band = s->band;
        if (s->lift != CTR_LAYOUT_LIFT_DEFAULT) up = s->lift;
    }
    if ((bsProbe() & 16) != 0) up = BS_A_UP; // the guard's test: every group lifted
    if (!CtrLayout_place(layout, band, out)) return false;
    if (layout == CTR_BATTLE_LAYOUT_A) out->bottomDy = (int16_t) -up;
    return true;
}

// A scene's entries over the classes: the bits in mask from the entry, BS_OWN set.

// The classes from the table's rows: the every-room row's, then the hazard ledger (a hazard without an entry is
// bottom), then the encounter's entries over both. Indices checked when the table was read.

// ===[ A room's own split scene (the first Flowey, room_floweybattle), battlesplit10: own section, appended ]===
// The opening tutorial splits like the other fights: Flowey on top, the box and the SOUL on the bottom,
// centred; a pellet may be drawn on the bottom while it starts above. The room is no encounter (global.battlegroup
// says nothing there), so the scene table gives it a scene of its own, the room alone (room_floweybattle, no group:
// its band, lift and entries in tools/layout/undertale-scenes.json). A room with such a scene, split and placement
// mode 0, counts as a battle room (bsTouchRoom10, in place of bsTouchRoom where the room changes) and its group is
// BS_ROOM_SCENE (bsGroup10, in place of bsGroup), past the groups' bits, which only bsGroupSplits10 lets in. Its place
// and classes are the encounter's way (bsPlaceS3, bsBuildClassesS3) with the room's scene. Without a good table there
// is no room scene: the room stays Original.
#define BS_CODE10 __attribute__((noinline, noipa, section(".text_battlesplit10")))
#define BS_ROOM_SCENE 307
static const CtrLayoutScene* bsRoomSceneTut(DataWin* dw, int32_t room); // (the tutorial entry's: this file's end)
// The room's own scene, split and with placement mode 0, or nullptr; nullptr without a good table (no every-room row,
// as bsSceneS3).
static BS_CODE10 const CtrLayoutScene* bsRoomScene10(DataWin* dw, int32_t room) {
    if (dw == nullptr || 0 > room || CtrLayout_scene(dw, -1, -1) == nullptr) return nullptr;
    const CtrLayoutScene* s = CtrLayout_scene(dw, room, -1);
    return s != nullptr && s->mode == 0 && (s->flags & CTR_LAYOUT_SCENE_SPLIT) != 0 ? s : nullptr;
}

// bsTouchRoom, and a room with its own split scene is a battle room. Called once a room change, after roomBattle is set.
static BS_CODE10 int32_t bsTouchRoom10(Runner* runner, int32_t room) {
    if (bsRoomScene10(runner->dataWin, room) != nullptr) bsState.roomBattle = true;
    return bsTouchRoom(runner, room);
}

// bsGroup, or BS_ROOM_SCENE in a room with its own split scene.
static BS_CODE10 int32_t bsGroup10(Runner* runner) {
    int32_t room = runner->currentRoomIndex;
    if (room != bsState.battleRoom && bsRoomSceneTut(runner->dataWin, room) != nullptr) return BS_ROOM_SCENE;
    return bsGroup(runner);
}

// The room scene of the room the split is in (bsState.lastRoom: set before the group is read), for BS_ROOM_SCENE.
static BS_CODE10 const CtrLayoutScene* bsRoomNow10(DataWin* dw, int32_t group) {
    return group == BS_ROOM_SCENE ? bsRoomSceneTut(dw, bsState.lastRoom) : nullptr;
}

static BS_CODE10 bool bsGroupSplits10(int32_t group) {
    if (group == BS_ROOM_SCENE) return bsRoomNow10(bsState.namesFor, group) != nullptr;
    return bsGroupSplitsS3(group);
}

// The encounter's place with its close seam (battlesplit14, at the end of this file), in place of bsPlaceS3.
static bool bsPlace14(int32_t layout, int32_t group, CtrLayoutPlace* out);

// bsPlaceS3's place from the room's scene for BS_ROOM_SCENE, else bsPlace14's (in place of bsPlaceS3 in its two
// callers, same calls).
static BS_CODE10 bool bsPlace10(int32_t layout, int32_t group, CtrLayoutPlace* out) {
    const CtrLayoutScene* s = bsRoomNow10(bsState.namesFor, group);
    if (s == nullptr) return bsPlace14(layout, group, out);
    int32_t band = BS_BAND_STANDARD, up = BS_A_UP;
    if (s->band != 0) band = s->band;
    if (s->lift != CTR_LAYOUT_LIFT_DEFAULT) up = s->lift;
    if ((bsProbe() & 16) != 0) up = BS_A_UP; // the guard's test: every group lifted
    if (!CtrLayout_place(layout, band, out)) return false;
    if (layout == CTR_BATTLE_LAYOUT_A) out->bottomDy = (int16_t) -up;
    return true;
}

// bsBuildClassesS3's classes with the room's scene for BS_ROOM_SCENE: the every-room row, the ledger and its hazards,
// the room's entries, the parents. Else bsBuildClassesS3's (in place of it in its two callers, same calls).

// ===[ Napstablook's tears, the (b) fights without a lift, and the lift's guard without a move ]===
// On an Old 3DS, when Napstablook cried upward to make his hat, the box on the bottom screen jumped down,
// and his tears were on the bottom screen, not with him on top. The tears (blt_crybullet, his first attack;
// blt_streambullet, the streams; blt_crybullet2, the hat's) are hazards, so they were bottom: drawn on the bottom
// screen above the box, and the hat's, which rise to room y 79, reached the rows preset A's lift hides, so the guard
// put the bottom back to its PC place for the rest of the battle. Now the box never moves mid-battle.
// - The tears are on both screens (the scene table's entries for his encounter, 20): with him on the top screen while
//   above the band, and on the bottom where the PC has them. By call lost them: a falling tear inside the box was on
//   neither screen (with lift 0), so they are both, which needs no place. None have children.
// - The buttons and the HP line sit at their PC rows in every split fight (they were raised in some). A
//   fight in bsSeamB had placement (b), the whole bottom moved up by its lift, buttons too, because its shots cross
//   BS_C_SEAM and (c) would tear them there. Those fights now have no lift in the scene table (lift 0): the bottom is
//   the PC's lower half in one piece (no seam, no hidden rows), the box at its PC place. Toriel's fight (22) joins
//   them: its low-HP fire crossed the seam.
// - The guard no longer moves the bottom. A bottom draw that reaches the hidden rows makes its object BS_BOTH for the
//   rest of the battle (the top shows the rows above the band, the bottom what it can), with one log line. That draw
//   itself stays where it was routed.
#define BS_CONST11 __attribute__((section(".rodata_battlesplit11")))
// bsGuard11 without noipa: bsRouteAt (BS_CODE, inlined calls analysed) calls it, and with noipa the draw calls that
// call bsRouteAt compiled smaller, so everything after them moved (128 B on Old). Without it they are byte for byte
// the same, only the call's target differs.
#define BS_CODE11G __attribute__((noinline, section(".text_battlesplit11")))


// ===[ The router and the runs: own section, appended ]===
// - BY_CALL across the band: a draw that starts above the standard line goes up, and the top screen shows the arena
//   down to the band only. One that also reaches below the band now goes on both screens (each shows its part), so
//   no rows of it are lost (rows 249-261 with Flowey's band ending at 260).
// - The guard's own draw: bsGuard11 makes the object BS_BOTH from its next draw on; the draw that showed it reaches
//   the hidden rows now goes on both screens too, the box still where it was.
// - The runs (runner.c's utkill): a run's later instances are drawn onto the layer of the run's first draw, without
//   the table's wrappers, so a class decided by the draw's place (BY_ROW, BY_CALL, COVER, and a bottom draw the
//   guard looks at) was decided once for the whole run (a second friendly pellet below the band stayed
//   on the top layer). Each later draw is now routed as the wrappers would route it; one that goes elsewhere than
//   the run's layer leaves the run and takes the full way, which routes it. Draws whose class does not depend on the
//   place (TOP, BOTTOM without the guard) are not looked at; BS_BOTH draws never prove plain (two draws).
#define BS_CODE11F __attribute__((noinline, section(".text_battlesplit11f")))
#define BS_CODE11FN __attribute__((noinline, noipa, section(".text_battlesplit11f")))
#if defined(UTK_PLAIN_RUNS)
// BY_CALL's layer for a draw at r: up when its place is not known or it starts above the standard line and ends
// within the band; on both when it starts above the line and reaches below the band; else down.
static BS_CODE11F int32_t bsByCall11f(const Bs* bs, const float* r) {
    if (r[0] > r[2]) return BS_TOP;
    if (r[1] >= bs->splitY) return BS_BOTTOM;
    return r[3] > bs->bandY ? BS_BOTH : BS_TOP;
}



// ctr_renderer.c: the run's kept draw (its first): its texture item, and in f its origin, scale and angle.
int32_t CtrUtk_bsRunDraw11f(float* f);
bool __real_CtrUtk_plainAt(Renderer* renderer, float x, float y);
int32_t __real_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool __real_CtrUtk_turnedKept(float x, float y, float angleDeg);
bool __real_CtrUtk_turnedFast(Renderer* renderer, float x, float y, float angleDeg);
bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y);
int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool __wrap_CtrUtk_turnedKept(float x, float y, float angleDeg);
bool __wrap_CtrUtk_turnedFast(Renderer* renderer, float x, float y, float angleDeg);

// The split's state when the run's later draws need routing: a split frame's room draws (the outer table in front),
// the run's object (the class cache's: the run's first draw set it) of a class that depends on the place.
static BS_CODE11FN Bs* bsRunWatch11f(Renderer* renderer) {
    Bs* bs = bsState.bs;
    if (!bsState.armed || bs == nullptr || renderer == nullptr || renderer != bs->renderer || !BS_FRONT_IS(renderer, &bs->outer)) return nullptr;
    int32_t object = bs->lastObject;
    if (0 > object || bs->count <= (uint32_t) object) return nullptr;
    int32_t c = bs->cls[object] & BS_CLASS;
    if (c == BS_TOP || c == BS_BOTH || (c == BS_BOTTOM && !(bs->hideY > bs->viewTop))) return nullptr;
    return bs;
}

// bsSpritePlace's place, the same arithmetic in the same order (a copy: a new call to bsSpritePlace would change how
// the compiler specialises it for the old wrappers' calls, and with that their code).
static BS_CODE11FN void bsSpritePlace11f(float* r, Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                         float xscale, float yscale, float angleDeg) {
    DataWin* dw = renderer->dataWin;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    if (dw != nullptr && 0 <= tpagIndex && dw->tpag.count > (uint32_t) tpagIndex) {
        TexturePageItem* t = &dw->tpag.items[tpagIndex];
        x0 = ((float) t->targetX - originX) * xscale;
        y0 = ((float) t->targetY - originY) * yscale;
        x1 = x0 + (float) t->targetWidth * xscale;
        y1 = y0 + (float) t->targetHeight * yscale;
    }
    float c = 1.0f, s = 0.0f;
    if (angleDeg != 0.0f) {
        float a = angleDeg * 0.017453292f;
        c = cosf(a);
        s = sinf(a);
    }
    const float xs[4] = { x0, x1, x1, x0 }, ys[4] = { y0, y0, y1, y1 };
    for (int32_t k = 0; 4 > k; k++) {
        float px = x + xs[k] * c + ys[k] * s, py = y - xs[k] * s + ys[k] * c;
        if (k == 0) {
            r[0] = r[2] = px;
            r[1] = r[3] = py;
            continue;
        }
        if (r[0] > px) r[0] = px;
        if (px > r[2]) r[2] = px;
        if (r[1] > py) r[1] = py;
        if (py > r[3]) r[3] = py;
    }
}

// Whether the run's later draw at (x, y), turned by angleDeg, goes to another layer than the run's: bsWant's and
// bsRouteAt11f's choice for it (the place is bsSpritePlace's, as the sprite wrapper's), the guard's test for a guarded
// bottom draw (true when it reaches the hidden rows: the full way runs the guard).
static BS_CODE11FN bool bsRunLeaves11f(Bs* bs, float x, float y, float angleDeg, bool turned) {
    int32_t c = bs->cls[bs->lastObject] & BS_CLASS;
    if (c == BS_BY_ROW) c = y >= bs->splitY ? BS_BOTTOM : BS_TOP;
    if (c >= BS_BY_CALL || (c == BS_BOTTOM && bs->hideY > bs->viewTop)) {
        float f[5], r[4];
        int32_t tpag = CtrUtk_bsRunDraw11f(f);
        bsSpritePlace11f(r, bs->renderer, tpag, x, y, f[0], f[1], f[2], f[3], turned ? angleDeg : f[4]);
        if (c == BS_BY_CALL) {
            c = bsByCall11f(bs, r);
        } else if (c == BS_COVER) {
            bool covers = r[2] >= r[0] && bs->viewLeft + 1.0f >= r[0] && bs->viewTop + 1.0f >= r[1] && r[2] + 1.0f >= bs->viewRight &&
                          r[3] + 1.0f >= bs->viewBottom;
            c = covers ? BS_BOTH : BS_TOP;
        } else if (!(r[0] > r[2] || r[1] >= bs->hideY || bs->viewTop >= r[3] || r[0] >= bs->viewRight || bs->viewLeft >= r[2])) {
            return true;
        }
    }
    if (c == BS_BOTH && !CtrRenderer_bsAppBound(bs->renderer)) c = BS_TOP;
    return c != bs->layer;
}

// runner.c's run draws (link wraps, UNDERTALE only): a later draw that leaves the run is not drawn here (false, or
// not counted), and the runner draws it the full way.
__attribute__((noinline, noipa, section(".text_battlesplit11f"))) bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y) {
    BS_M0B_RUN_AT(renderer, x, y, 0.0f, 0);
    Bs* bs = bsRunWatch11f(renderer);
    if (BS_M0B_RUN(bs != nullptr && bsRunLeaves11f(bs, x, y, 0.0f, false))) return false;
    return __real_CtrUtk_plainAt(renderer, x, y);
}
__attribute__((noinline, noipa, section(".text_battlesplit11f"))) int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    BS_M0B_GATHER(renderer, xy, n);
    Bs* bs = bsRunWatch11f(renderer);
    if (bs == nullptr) return BS_M0B_BATCH0(__real_CtrUtk_plainBatch(renderer, xy, n));
    int32_t m = 0;
    while (BS_M0B_BATCH(n > m && !bsRunLeaves11f(bs, xy[2 * m], xy[2 * m + 1], 0.0f, false))) m++;
    return m > 0 ? __real_CtrUtk_plainBatch(renderer, xy, m) : 0;
}
__attribute__((noinline, noipa, section(".text_battlesplit11f"))) bool __wrap_CtrUtk_turnedKept(float x, float y, float angleDeg) {
    Bs* bs = bsState.bs != nullptr ? bsRunWatch11f(bsState.bs->renderer) : nullptr;
    if (BS_M0B_RUN(bs != nullptr && bsRunLeaves11f(bs, x, y, angleDeg, true))) return false;
    return __real_CtrUtk_turnedKept(x, y, angleDeg);
}
__attribute__((noinline, noipa, section(".text_battlesplit11f"))) bool __wrap_CtrUtk_turnedFast(Renderer* renderer, float x, float y, float angleDeg) {
    BS_M0B_RUN_AT(renderer, x, y, angleDeg, 1);
    Bs* bs = bsRunWatch11f(renderer);
    if (BS_M0B_RUN(bs != nullptr && bsRunLeaves11f(bs, x, y, angleDeg, true))) return false;
    return __real_CtrUtk_turnedFast(renderer, x, y, angleDeg);
}
#endif

// ===[ The close seam (Napstablook, Mad Dummy), battlesplit14: in the AAC slot ]===
// A scene's placement mode 1 to 5 (tools/layout/undertale-scenes.json) puts its fight on a close seam under preset A:
// the top screen ends with the band's last row and the bottom screen starts two rows above it (the box's top edge at
// row 2), so what crosses the band goes on across the seam, and the rows from BS_C_SEAM down (the HP line and the
// buttons) stay where they are (CtrBattlesplit_seam: no close-seam group is in bsSeamB). The box never straddles the
// seam:
// - modes 1 and 2: the seam follows the box: each frame's band is the row obj_uborder is on, at most the standard
//   band. When the game resizes its box the top screen's rows slide with its top edge; between, nothing moves.
// - modes 3 and 4: the scene's band, for a fight whose box moves up and down inside an attack (its tallest box top).
// - mode 5 (Muffet): per attack, the close seam following the box as in mode 1, the box centred on the
//   bottom screen (the standard band centred on top, the bottom lifted BS_A_UP, (c)), or the bottom whole; bsPlaceTurn14.
// - modes 2 and 4: the battle grid (obj_battlebg's sprite) is drawn so its last row is the band's last row, wherever
//   the band is, so it stays still on the top screen and none of it lands on the bottom. Its rows that then sit above
//   room row 0 are drawn a second time at the foot of the top layer (rows no screen shows), over black, and copied
//   above the band on the top screen at once (ctr_renderer.c's CtrRenderer_bsStripClear14 and
//   CtrRenderer_bsStripCopy14), before any later draw can land on those rows, so the whole grid shows.
// Presentation only: no instance moves, the draws keep their places in the room. The calls of bsPlaceS3 (bsPlace10's),
// bsBuildClassesS3 (bsBuildClasses10's) and bsClearLayer9 (bsClearLayer6's) are pointed here, the same arguments; bsSceneS3 admits the modes (an in-place edit). CtrBattlesplit_seam names BS_C_SEAM
// on every close seam (bsSeamB). Late code before this section keeps its places only with these exact call edges: a
// call of CtrLayout_scene from drawViews' path, or a static function's address taken here, reorders .text_battlesplit
// and .text_battlesplit10 (GCC's function order follows the call graph), hence bs->mode14 and the extern drawSprite.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#define BS_CODE14 __attribute__((noinline, noipa, section(".aacout.text.battlesplit14")))
#define BS_MODE_FOLLOW 2 // modes 1 and 2 follow the box
#define BS_SEAM_MIN 3    // the band's least rows while following
#define BS_GRID_WIDE 512 // a grid draw is at least this wide (its two items are 609 and 639 texels)
#define BS_MODE_TURN 5   // per attack: centred, following (as 1) or the bottom whole (bsPlaceTurn14)
#define BS_ORIGINAL 6    // a scene entry's class "original" (build_scenes.py): an end trigger (bsEnds16), drawn as top
#define BS_ENDS16 2      // end triggers kept per encounter
_Static_assert(sizeof(((Bs*) 0)->end16) == BS_ENDS16 * sizeof(int16_t), "end16 holds BS_ENDS16 objects");
// Mode 5's attack: obj_spiderb's turnamt as her box narrows is the attack her next turn makes (obj_spiderb's step, at
// mnfight 2: the bullet generator's type, then turnamt + 1; 4, 9 and 15 are the pet's climbs).

// The encounter's close-seam mode (1 to BS_MODE_TURN), 0 for any other place (modes 6 to 8 read 0 here, so this
// section's bytes stay).
static BS_CODE14 int32_t bsMode14(DataWin* dw, int32_t group) {
    if (dw == nullptr || 0 > group || 0 > bsState.battleRoom || CtrLayout_scene(dw, -1, -1) == nullptr) return 0;
    const CtrLayoutScene* s = CtrLayout_scene(dw, bsState.battleRoom, group);
    return s != nullptr && BS_MODE_TURN >= s->mode ? s->mode : 0;
}

// The close seam at a band of seam rows: the band's last row is the top screen's last row, and the bottom screen
// starts two rows above it.
static BS_CODE14 void bsSeam14(CtrLayoutPlace* p, int32_t seam) {
    p->bandRows = (int16_t) seam;
    p->topDy = (int16_t) (240 - seam);
    p->bottomDy = (int16_t) (2 - seam);
}

// A close-seam place: preset A with the top screen's last row the band's (CtrLayout_place's own A centres the band).

// bsPlaceS3's place, then the close seam at the scene's band (at most the standard band) for a scene with a close-seam
// mode (not under the guard's test, which lifts every group BS_A_UP). The scene's band stays preset C's.
static BS_CODE14 bool bsPlace14(int32_t layout, int32_t group, CtrLayoutPlace* out) {
    if (!bsPlaceS3(layout, group, out)) return false;
    int32_t mode = layout == CTR_BATTLE_LAYOUT_A && (bsProbe() & 16) == 0 ? bsMode14(bsState.namesFor, group) : 0;
    if (mode != 0 && mode != BS_MODE_TURN) bsSeam14(out, out->bandRows > BS_BAND_STANDARD ? BS_BAND_STANDARD : out->bandRows);
    return true;
}

// The encounter's end triggers: every object whose resolved class is "original" (BS_ORIGINAL, which
// bsBuildClassesS3 keeps as it keeps every class under BS_CLASS): one its scene names, or an unlisted child of one.
// Each is drawn as top from here and kept in bs->end16 (index + 1, by index); bsClearLayer14 turns the rest of the
// battle Original once one has an instance, as bsTriggers' objects do (Asgore's ending, group 101's scene: battlecat
// ORIGINAL). Returns how many there are; one past int16_t counts as more than BS_ENDS16. More than BS_ENDS16 could
// leave an ending unwatched, so bsBuildClasses14 then keeps the encounter Original whole.

// bsBuildClassesS3's classes, then the encounter's close-seam mode for bsClearLayer14 and its end triggers (bsEnds16)

// The drawSprite entry while a grid mode is on: obj_battlebg's draws go up or down to end on the band's last row, and
// the rows above room row 0 again at the foot of the layer, over black, then straight to the top screen (if they were
// copied at present, a later draw low in the room could overwrite them first); every other draw as bsDrawSprite.
// Each grid draw makes black, stages and copies all the rows it reaches, and only those (otherwise a
// second grid draw that copied rows staged by an earlier one also copied what a draw between them left there). UNDERTALE
// has one grid draw a frame: room_battle places one obj_battlebg, which has no Draw event (one draw_self a step) and
// which no code creates. Extern: see the section's head.
void CtrBattlesplit_drawSprite14(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                 float xscale, float yscale, float angleDeg, uint32_t color, float alpha);

// Mode 5's attacks, by obj_spiderb's turnamt as her box narrows. A census of her attacks (logging, per frame
// and object, the draws within 40 rows of obj_uborder; sweep of turnamt 0-15, Old, Steam) saw a single draw cross the
// box's top edge only in attack 0 (the purple poured from her hands that turns the SOUL) and the pet's climbs
// 4, 9 and 15 (the box itself, obj_fakeborderdraw, and the spiders coming down):
// - BS_TURN_CENTRED, the others: nothing reaches between her and the box, so the box stays centred.
// - BS_TURN_WHOLE, the climbs: the shaken box (obj_fakeborderdraw's capture, tilted) reaches room y 415, below BS_C_SEAM
//   (392), where (c) would leave its corner at the HP line while the rest moves up (and a close seam's would cross the
//   seam under her), so the bottom is the PC's lower half in one piece, as before mode 5; the spiders come down on the
//   bottom screen, where the box climbs to.
// - attack 0: the close seam, following the box (centred, its pour would leap from the top
//   screen's last rows to the bottom screen's first; the hinge-gap paper takes that crossing). None (no obj_spiderb or
//   no counter): the close seam too.
// - Any later value, 16 to 31 (bits 16 to 31 of BS_TURN_CENTRED): centred (the receipt turn's box is not
//   attack 0, but it narrows at a value past 15, which would otherwise take the close seam).
//   Attacks 16 to 19 come only if the telegram never does (obj_spiderbulletgen: 16 makes the vertical spiders of the
//   climbs' kind, from two strings above the box, without a climb; 17 to 19 make nothing); 20 is none.
#define BS_TURN_CENTRED 0xffff7deeu
#define BS_TURN_WHOLE 0x8210u
#define BS_TURN_WIDE 32.0f    // the menu box's left edge (room x)
#define BS_TURN_NARROW 197.0f // her attacks' box's (its left edge moves only as it narrows or widens; her climbs move the others)

// (retiredel: bsSame14 went with its only caller, bsObject14, below)

// The place for the attack her box narrows for (bsTurn14): 1 centred, 2 the close seam, 3 the bottom whole.

// Mode 5's place this frame. The box's left edge says how far it has narrowed (0 the menu box, 1 the attack box); the
// attack's place (bsTurnPlace14) is taken as it starts to narrow and kept in bs->turn14 until it is the menu box again,
// and the place goes from centred to it as the box narrows and back as it widens after, so it moves only while the game
// moves the box. Centred (the menu too): the standard band centred on the top screen and the bottom lifted BS_A_UP, with
// (c)'s HP line and buttons at the foot (CtrBattlesplit_seam: 56 is not in bsSeamB). The close seam follows obj_uborder
// as modes 1 and 2; the bottom whole is not lifted (one piece, nothing hidden), the top as centred.
// A split that begins with the box already narrowed (Split turned on in an attack: turnamt has moved on to the next
// attack by then) starts at 5, the bottom whole, and takes no attack until it has seen the menu box.

// ===[ Muffet above room row 0 ]===
// In her climbs (4, 9 and 15) her Draw (obj_spiderb_body) raises her as the box's top goes above room y 240, by
// 240 - obj_uborder.y, so the PC leaves her head above the screen. The top screen has the place's topDy rows free above
// room row 0 (57 in mode 5's centred and whole places), and her whole body shows there. Her own sprite
// draws that reach above room row 0 are kept as they come (CtrBattlesplit_drawSpriteTop14, mode 5's drawSprite) and
// drawn again at present (bsPresent14), 240 rows lower, on the half view's last rows over black, which then go on the
// top screen just above the band (the strip: CtrRenderer_bsStripClear14 and CtrRenderer_bsStripCopy14). Only her
// object: spiders and bullets that come from above appear as they enter the room, as on PC. Nothing the game reads
// changes. At present no later draw can reach those rows first, and the copy is one more pass on the top screen a frame
// with her above row 0, not one a draw. A draw is drawn again only while its rows stay below the band's on the half
// view (at most 240 - band rows above room row 0), so the band the top screen shows is never reached.

// (retiredel: bsObject14 went with the legacy route; its last callers were asggoodbye's lookups)

// Mode 5's drawSprite: as bsDrawSprite, and her draws that reach above room row 0 kept for present. A turned draw's
// reach is taken as its farthest corner's distance from the origin, bounded above (no cosf, sinf or sqrtf from this
// section): a draw kept that does not reach is drawn again below the half view's rows and shows nothing. Extern: see
// the section's head.
void CtrBattlesplit_drawSpriteTop14(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                    float xscale, float yscale, float angleDeg, uint32_t color, float alpha);

// ===[ Pyrope's heat wave (battlesplit15) ]===
// After Heat Up, obj_heatwaver (groups 52 and 78) captures the box's inside from the application surface each Draw
// (sprite_create_from_screen_x: sprite_create_from_surface of the application surface, room coordinates) and draws it
// back row by row in waves. On a split frame the box's rows are on the arena layer, so the half view has nothing of
// them: its capture reads the layer (CtrRenderer_bsSpriteFrom9, as Muffet's fake border's), and the wave is a
// bottom-class draw (the scene table), so it lands on the layer it was read from, as on PC. Every other capture goes to
// the inner table as with no hook. Muffet's battle keeps bsSprite9 as its hook. Own constants; extern for the reason in
// the section's head.
static const char bsLogHeat15[] __attribute__((section(".aacout.rodata.battlesplit14"))) =
    "battlesplit: room %d group %d: the heat wave's capture (%d,%d %dx%d) reads layer %d (1 the arena layer)\n";
int32_t CtrBattlesplit_sprite15(Renderer* renderer, int32_t surfaceID, int32_t x, int32_t y, int32_t w, int32_t h, bool removeback,
                                bool smooth, int32_t xorig, int32_t yorig);
BS_CODE14 int32_t CtrBattlesplit_sprite15(Renderer* renderer, int32_t surfaceID, int32_t x, int32_t y, int32_t w, int32_t h,
                                          bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    Bs* bs = bsState.bs;
    RendererVtable* inner = bs != nullptr ? bs->inner : nullptr;
    if (inner == nullptr || inner->createSpriteFromSurface == nullptr) return -1;
    Runner* runner = renderer->runner;
    VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    if (!bsState.armed || inst == nullptr || surfaceID != runner->applicationSurfaceId || bs->viewTop >= bs->viewBottom || 0 >= bs->heat15 ||
        inst->objectIndex != bs->heat15 - 1)
        return inner->createSpriteFromSurface(renderer, surfaceID, x, y, w, h, removeback, smooth, xorig, yorig);
    int32_t layer = 0;
    float split = (bs->splitY - bs->viewTop) / (bs->viewBottom - bs->viewTop);
    int32_t sprite = CtrRenderer_bsSpriteFrom9(renderer, inner, split, surfaceID, x, y, w, h, removeback, smooth, xorig, yorig, &layer);
    if ((bs->capLogged & 4) == 0) {
        bs->capLogged |= 4;
        logInfo(bsLogHeat15, (int) bs->room, (int) bs->group, (int) x, (int) y, (int) w, (int) h, (int) layer);
    }
    return sprite;
}

// In bsClearLayer6, in place of bsClearLayer9 (drawViews: bsInstall has filled the table, and the view is this frame's): a
// following mode's band is the box's top row now (obj_uborder), mode 5's place is bsPlaceTurn14's, and drawViews' rows
// from the place again; a grid mode's drawSprite goes through CtrBattlesplit_drawSprite14, mode 5's through
// CtrBattlesplit_drawSpriteTop14 (her draws above room row 0 kept from none). Then bsClearLayer9, and outside Muffet's
// battle the heat wave's capture hook in its place when the game has obj_heatwaver (battlesplit15). Last, the end
// triggers (battlesplit16): one with a live instance turns the rest of the battle Original. beginFrame reads failed
// before Step, so this frame stays split and the next is Original: the latency bsTriggers' check has for an instance
// Step made. The latch is bsState.failed's: it holds until beginFrame sees the room index change, not per encounter, so
// a restart of the room (the same index) or a retry that never leaves the room stays Original too. For Asgore that strands
// nothing: his trigger is his last cutscene, which leaves room_battle; a death goes to the game-over room first.
// UNDERTALE has one such path: group 91 hands over to group 92 by setting the battle group and restarting the room, so
// an end trigger in 91 would keep 92 Original as well; 91 has none.


// battlesplit17: the band clip. An automatic straddle (bsRouteAt11f's first branch: a BY_CALL draw that starts above
// the band and reaches below it) goes on both layers, and its arena copy put again on the layer's rows above the band
// what the top screen already shows there. Only that copy is cut now: the arena layer keeps its rows from the cut row
// down, the lowest of the standard band (BS_BAND_STANDARD), the encounter's band and this frame's box top (the top
// border's row). Explicit both and cover draws call bsRouteAt themselves, and guard-promoted ones pass bsBoth17
// unmarked: none is cut (group 56, bsRouteAt56: in mode 5 every BS_BOTH copy is, and a climb's draw has none).
// spare14[0]: 0 nothing, 1 the next switch to the arena layer is a cut copy's (BS_AGAIN's), 2 the cut is on. The cut
// is the scissor (CtrRenderer_bsClip17, ctr_renderer.c): it holds the scissor fields, the game's kept aside, until the
// switch back to the top layer has sent the copy's draw; then the game's come back. In battlesplit's AAC tenant
// (.aacout.text.battlesplit14), after its earlier functions.
#define BS_CODE17 BS_CODE14
void CtrRenderer_bsClip17(Renderer* renderer, int32_t row);
void __real_CtrRenderer_bsLayer(Renderer* renderer, int32_t layer);
void __wrap_CtrRenderer_bsLayer(Renderer* renderer, int32_t layer);

// bsBoth17: bsRouteAt for bsRouteAt11f's two BS_BOTH calls (the automatic straddle's, and the guard's own draw's),
// which mark the arena copy for the cut only for the first: the guard's draw is the one whose object's class is
// BS_BOTH now (bsGuard11 set it), an automatic straddle's class is BY_CALL. Both calls take the same arguments, so
// 11f keeps its one shared tail (its size stays). noinline and noclone (a clone for BS_BOTH alone made 11f 4 B
// smaller, which moved late text), but not noipa: noipa changed what the compiler knew about 11f's callers, and every
// routed wrapper in .text_battlesplit moved (120 B of late text).
#define BS_CODE17B __attribute__((noinline, noclone, section(".aacout.text.battlesplit14")))

// The cut row in layer rows, or 0 for none.
static BS_CODE17 int32_t bsCut17(Bs* bs) {
    int32_t cut = BS_BAND_STANDARD;
    if (cut > bs->place.bandRows) cut = bs->place.bandRows;
    float perPx = (bs->viewBottom - bs->viewTop) / 240.0f;
    if (0.0f >= perPx) return cut;
    Instance* edge = bsLive(bs->renderer->runner, bsState.border[1]);
    if (edge == nullptr) return cut;
    int32_t top = (int32_t) floorf((edge->y - bs->viewTop) / perPx);
    if (cut > top) cut = top;
    if (0 > cut) cut = 0;
    return cut;
}

// Every layer switch (bsplitSwitch's, and the frame's first in bsClearLayer6) comes here first (-Wl,--wrap).
BS_CODE17 void __wrap_CtrRenderer_bsLayer(Renderer* renderer, int32_t layer) {
    bsSLayer(renderer, layer); // bsseam: the slide's layer, then the complete arena move
    Bs* bs = bsState.bs;
    if (bs == nullptr) return;
    uint8_t state = bs->spare14[0];
    if (state == 0) return;
    bs->spare14[0] = 0;
    if (layer != BS_BOTTOM) {
        if (state == 2) CtrRenderer_bsClip17(renderer, 0);
        return;
    }
    if (state != 1) return;
    int32_t cut = bsCut17(bs);
    if (0 >= cut) return;
    bsSClip(renderer, cut);
    bs->spare14[0] = 2;
}
// ===[ The move up: the game below goes to the top screen for a battle ]===
// The layout choice, not touch input, can lift a battle onto Top. Its automatic move ends on leaving battle rooms.
#define BS_CODE18 __attribute__((noinline, noipa, used, section(".aacout.text.bsup")))
#define BS_HOOK18 __attribute__((noinline, noipa, section(".aacout.text.bsup")))
#define BS_RO18 __attribute__((section(".aacout.rodata.bsup")))
bool CtrLayout_moveUp(Renderer* renderer, bool up);
bool CtrLayout_autoUp(void);
void CtrRenderer_bsSetUp18(Renderer* renderer);
static const char bsLogUp18[] BS_RO18 = "battlesplit: room %d group %d: the game goes to the top screen for the battle\n";
static const char bsLogDown18[] BS_RO18 = "battlesplit: room %d: the game goes back to the bottom screen\n";
// At the end of this file: bsTouchRoom10, with a room that has its own split scene
// counted as a battle's first room outside Original.
static int32_t bsTouchRoomCh(Runner* runner, int32_t room);
static bool bsBelowRoom(const Runner* runner, int32_t room);

// Classify the room and make or release the layout's automatic move up. The barrier break's move up with the Game
// screen on Bottom (bsTouchRoomCh, bsBelowBreak) is for the Split picture alone: a pick of Top screen in its room ends
// it as Original does.
static BS_HOOK18 int32_t bsTouchRoom18(Runner* runner, int32_t room) {
    int32_t where = bsTouchRoomCh(runner, room);
    Renderer* renderer = runner->renderer;
    if (CtrLayout_autoUp()) {
        if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_A && bsBelowRoom(runner, room)) where = 0;
        if (where != 0 && CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL) return 1;
        CtrLayout_moveUp(renderer, false);
        logInfo(bsLogDown18, (int) room);
        return 0;
    }
    BsState* st = &bsState;
    if (where != 2) return where;
    int32_t setting = CtrBattlesplit_setting();
    if (CtrScreens_game == 0) return setting == CTR_BATTLE_LAYOUT_TOP ? 1 : 2;
    // The quick fights follow the Game screen, or go below for the stylus (bsQuickFrame).
    if (setting == CTR_BATTLE_LAYOUT_ORIGINAL || !CtrScreens_gameBelow() || bsQuickNamed(runner, room, BS_QUICK_ROOM))
        return where;
    int32_t g = st->roomBattle ? bsGroup10(runner) : -1;
    if (st->roomBattle && !bsTouchGroup(g)) return where;
    if (!CtrLayout_moveUp(renderer, true)) return where;
    CtrRenderer_bsSetUp18(renderer); // the screens set up now: bsAllowed reads the top target's size
    logInfo(bsLogUp18, (int) room, (int) g);
    return 1;
}

// A Battle layout pick applies in the room it was made in. Layout's CtrLayout_chain18 calls this at
// the next frame's start with a pick waiting, before this file's chain: outside the frame, as the room block's move
// at a room's entry. A room with a battle (bsTouchRoom10 nonzero), unchanged since the room block's last look: the
// pick's set-up first (the pair taken for Split or Top screen, or refused: Original back with the row's note),
// then bsTouchRoom18 again for the same room. A room change in that frame is the room block's own.
static const char bsLogPick18[] BS_RO18 = "battlesplit: room %d: a Battle layout pick in the room (%d)\n";
static BS_CODE18 void bsRepick18(Renderer* renderer) {
    BsState* st = &bsState;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (!BS_DRAWVIEWS_WRAPPED || runner == nullptr || runner->renderer != renderer || runner->dataWin == nullptr) return;
    int32_t room = runner->currentRoomIndex;
    if (room != st->lastRoom || bsTouchRoomCh(runner, room) == 0) return;
    CtrRenderer_bsSetUp18(renderer);
    int32_t where = bsTouchRoom18(runner, room);
    logInfo(bsLogPick18, (int) room, (int) where);
}
__asm__(".global CtrBattlesplit_repick18\n.set CtrBattlesplit_repick18, " BS_REPICK "\n");

// The frame's layout: Top screen is the whole battle on the top screen, Original here.
static BS_CODE18 int32_t bsLayout18(void) {
    int32_t v = CtrBattlesplit_setting();
    return v == CTR_BATTLE_LAYOUT_TOP ? CTR_BATTLE_LAYOUT_ORIGINAL : v;
}
__asm__(".global CtrBattlesplit_layout18\n.set CtrBattlesplit_layout18, bsLayout18\n");

// Layout's CtrLayout_canMoveUp (commit D): the groups the move up is for, asked by battlesplit T1 at the SOUL flight's
// start with global.battlegroup.
bool CtrBattlesplit_touchGroup18(int32_t group);
__attribute__((noinline, noipa, used, section(".text_layoutd"))) bool CtrBattlesplit_touchGroup18(int32_t group) {
    return bsTouchGroup(group);
}

// ===[ The SOUL's entry: the SOUL travels to its real split position ]===
// An encounter in a room that is not split (obj_battler alive, Split chosen, the group splits): its frames to the room
// change are split already, with the entry's place, the whole half view on the top screen (band 240, no move) and the
// battle's own bottom (its lift and seam), and no class: every draw on the top, as Original. The travelling SOUL
// (obj_transheart) is drawn twice: on the top at the PC's place plus its drop, and on the bottom where the stacked
// screens put that place (the bottom 240 rows below the top, centred). The drop is the PC's travel share (the way gone
// from its start to its own target, 17 moves or 8, 1 once snapped, speed 0) of the way to the battle SOUL's place on the bottom (the target's row,
// lifted unless at or below the seam), so it lands where the battle room's first frame shows the SOUL, and it crosses
// from the top's last row to the bottom's first at an even speed. The PC frames, motion and RNG are the game's: only
// where the two draws go. At the battle room's first frame the entry's split goes on as the battle's (its place and
// classes back, frames from 0), so no remake. Same-size edits: layout's chain18 calls CtrBattlesplit_entryW1 in place
// of the chain, bsClearLayer6 calls bsClearLayerE in place of bsClearLayer14. Bs's free spare14[1]: 1 an entry split,
// 2 a moved fight's (below). Part C (below) moves the SOUL's draw in flight with the game below and Split: the unarmed
// path's draw calls bsDrawViewsC. Appended last in late text (.text_bsentry, .rodata_bsentry); their state (bsMovedE,
// part C's) is late BSS (.bss_bsentry_late).
#define BS_CODEE __attribute__((noinline, noipa, optimize("Os"), section(".text_bsentry"))) // Os: run once a frame or a draw
#define BS_ROE __attribute__((aligned(4), section(".rodata_bsentry")))
#define BS_E_SOUL 142 // obj_transheart in UNDERTALE 1.08 (Steam and GOG); obj_battler follows it (both names checked)
// obj_battlerflowey's (144) is "": it never matches (the tutorial's entry is its own, CtrBattlesplit_entryTut).
static const char bsENames[5][17] BS_ROE = { "obj_transheart", "obj_battler", "", "obj_battlerquick", "obj_battlerstory" };
#ifdef CTRPORT_SHOPCENTRE
void CtrShopCentre_begin(Renderer* renderer);
#define BS_SHOP_BEGIN CtrShopCentre_begin
#else
void __wrap_CtrRenderer_chainBeginFrameBattlesplit(Renderer* renderer);
#define BS_SHOP_BEGIN __wrap_CtrRenderer_chainBeginFrameBattlesplit
#endif
void CtrBattlesplit_entryW1(Renderer* renderer), CtrBattlesplit_entryTut(Renderer* renderer);

static BS_CODEE bool bsEIs(DataWin* dw, uint32_t k) {
    uint32_t o = BS_E_SOUL + k;
    const char* name = dw->objt.count > o ? dw->objt.objects[o].name : nullptr;
    return name != nullptr && strcmp(name, bsENames[k]) == 0;
}

// The travelling SOUL's own target (its Create's mychoicex, mychoicey) in t, or false. Its moves are not always 17: with
// global.flag[16] == 1 (a spear or laser start, the barrier's Asgore, until a reset) it goes back to its start and takes
// 8, and its target is per room (5 and 77, 134-137). The target and the start give the share for any count.
// shgeti's stbds_hmget_key through a separate declaration (same symbol, same code): a first call of the old
// declaration from this section moves bsCut17 after bsPlaceTurn14 in .aacout.text.battlesplit14 (GCC's order follows
// the call graph; arm-none-eabi-gcc -O2, the o3ds flags).
extern void* bsHmgetE(void* a, size_t elemsize, void* key, size_t keysize, int mode) __asm__("stbds_hmget_key");
static const char bsEVars[2][10] BS_ROE = { "mychoicex", "mychoicey" };
#undef stbds_hmget_key_wrapper
#define stbds_hmget_key_wrapper bsHmgetE
static BS_CODEE bool bsETarget(VMContext* vm, Instance* inst, float* t) {
    for (uint32_t k = 0; 2 > k; k++) {
        ptrdiff_t slot = shgeti(vm->varNameMap, (char*) bsEVars[k]);
        RValue* v = 0 <= slot ? bsPickFind(&inst->selfVars, (int32_t) vm->varNameMap[slot].value) : nullptr;
        if (v == nullptr || (v->type != RVALUE_REAL && v->type != RVALUE_INT32)) return false;
        t[k] = v->type == RVALUE_REAL ? (float) v->real : (float) v->int32;
    }
    return true;
}
#undef stbds_hmget_key_wrapper
#define stbds_hmget_key_wrapper stbds_hmget_key

// The travelling SOUL's share of its way (0 at its start, 1 once snapped, speed 0), and its target's row in *ty.
// used: soulfly's fix A (CtrBattlesplit_entrySF) calls it by its assembler name, the only caller left.
static BS_CODEE __attribute__((used)) float bsEShare(VMContext* vm, Instance* inst, float* ty) {
    float frac = 1.0f;
    *ty = inst->y;
    if (inst->speed > 0.0f) {
        // no target read: the end of the 17 moves of its usual Create (its motion is a straight line from the start)
        float tg[2];
        if (!bsETarget(vm, inst, tg)) tg[0] = inst->xstart + 17.0f * inst->hspeed, tg[1] = inst->ystart + 17.0f * inst->vspeed;
        // the share of the way from its start to the target still to go, taken off 1 (0 at the start)
        float ax = tg[0] - inst->xstart, ay = tg[1] - inst->ystart, rx = tg[0] - inst->x, ry = tg[1] - inst->y;
        float all = sqrtf(ax * ax + ay * ay), left = sqrtf(rx * rx + ry * ry);
        frac = left >= all ? 0.0f : 1.0f - left / all;
        *ty = tg[1];
    }
    return frac;
}

// The composer still reads the old moved-entry flag. Stylus no longer creates such entries.
static uint8_t bsMovedE __attribute__((used, section(".bss_bsentry_late,\"aw\",%nobits @")));

#define BS_BSSE __attribute__((section(".bss_bsentry_late,\"aw\",%nobits @")))
bool CtrLayout_canUp18(void);
static int16_t bsUpC[2] BS_BSSE;              // this frame's lift (bottomDy; 0 none) and seam (0 one piece)
// An entry's flight and the battle's first split frame use one lift, bsFDest's (the box-follow lift's
// first menu frame for a followed group, else the scene's). The split handed over keeps the flight's lift, and its
// first follow frame starts there (its Bs's handF 1) instead of taking the wanted lift at once.
static int32_t bsFDest(const DataWin* dw, int32_t layout, int32_t g, int32_t sceneDy);

// soulentry: the latch's admission and the entry's arming trial are the battle's own in a build with the
// composer (this file's end).
#ifdef CTRPORT_M0B
static bool bsLatchSplitsSe(int32_t group), bsArmsSe(Renderer* renderer, int32_t group);
#else
#define bsLatchSplitsSe bsGroupSplits10
#endif
// Latch a normal encounter and calculate its entry lift when the layout will move the game up.
static BS_CODEE void bsLatchE(Runner* runner, int32_t room) {
    BsState* st = &bsState;
    DataWin* dw = runner->dataWin;
    int32_t layout = CtrBattlesplit_layout18();
    bool original = layout == CTR_BATTLE_LAYOUT_ORIGINAL, ordinary = !st->roomBattle && !original;
    bool up = !original && CtrLayout_canUp18();
    Instance* b = ordinary || up ? bsLive(runner, BS_E_SOUL + 1) : nullptr;
    if (b == nullptr || b->objectIndex != BS_E_SOUL + 1) return;
    if (ordinary) st->roomBattle = true;
    if (!up || CtrLayout_scene(dw, -1, -1) == nullptr || bsTouchRoom(runner, room) != 0) return;
    int32_t g = bsGroup(runner);
    if (!bsTouchGroup(g)) return;
    bool admitted = bsLatchSplitsSe(g) || ((bsProbe() & 2) != 0 && bsHasTableS3(g));
    CtrLayoutPlace p;
    int32_t dy = 0;
    if (admitted && bsPlace10(layout, g, &p) && 0 > (dy = bsFDest(dw, layout, g, p.bottomDy))) {
        bool one = g >= 0 && (int32_t) (sizeof(bsSeamB) * 8u) > g && (bsSeamB[g >> 3] & (1u << (g & 7))) != 0;
#ifdef CTRPORT_BS_PLACESWITCH
        if (bsPlaceC != 0) one = bsPlaceC != 2;
#endif
        bsUpC[0] = (int16_t) dy;
        bsUpC[1] = one ? 0 : BS_C_SEAM;
    }
}

// The chain's twins (its calls of CtrBattlesplit_layout18 and bsGroupSplits10 come here).
static BS_CODEE int32_t bsLayoutE(void) {
    return CtrBattlesplit_layout18();
}

static BS_CODEE bool bsGroupSplitsE(int32_t group) {
    return bsGroupSplits10(group);
}

#ifdef CTRPORT_M0B
static bool m0bBattleSplits(Renderer* renderer, int32_t group), m0bArmsTut(Renderer* renderer, int32_t group); // (below)
// The entry arms if the composer would compose and the adapter would take the battle.
static BS_CODEE bool bsEntryArmsE(Renderer* renderer, int32_t group) {
    return bsArmsSe(renderer, group);
}
#endif

// ===[ The game below with Split (the SOUL stays on the bottom) ]===
// With the player's game below and Battle layout Split, the battle's first room moves the game up (bsTouchRoom18) and
// an admitted group's battle splits with its box on the bottom, lifted (bottomDy; unlifted from its seam down). The
// SOUL flies on the bottom as on PC, unsplit: without this it lands at the PC place and the first split frame shows it
// up to 12 rows higher. In flight its draw goes up by its share of that lift, so it lands where the battle shows it.
// The latch is the move up's own test (layout's predicate, the room, the group) and the chain's admission, each frame
// in a room that is not split. The hook is the unarmed draw's: a copy of the renderer's table for that one call, its
// drawSprite swapped, as the split's own outer table around the same call. Late BSS only.

// In place of the chain (layout's chain18): the entry's start, around the chain. retiredel: the hand-over that turned
// the entry's Bs into the battle's at the battle room is gone with the legacy route: the chain ends the entry's Bs there
// and the battle room's frames are the composer's door's (its stand-in), so nothing would read a handed-over Bs.
BS_CODEE void CtrBattlesplit_entryW1(Renderer* renderer) {
    BsState* st = &bsState;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    DataWin* dw = runner != nullptr ? runner->dataWin : nullptr;
    int32_t room = -2;
    int16_t upC = bsUpC[0]; // last frame's part C lift: nonzero on the battle room's first frame after a C flight
    bsUpC[0] = 0;
    if (BS_DRAWVIEWS_WRAPPED && dw != nullptr && runner->renderer == renderer && st->namesFor == dw && 0 <= st->battleRoom) {
        room = runner->currentRoomIndex;
        if (room == st->lastRoom && room != st->battleRoom && !st->failed && bsEIs(dw, 0) && bsEIs(dw, 1))
            bsLatchE(runner, room);
    }
    BS_SHOP_BEGIN(renderer);
    // A split made in a room that is not split, for an encounter's group (not a room's own scene): the entry's.
    Bs* bs = st->bs;
    if (bs == nullptr || bs->room != room || bs->frames != 0 || bs->spare14[1] != 0) return;
    if (room == st->battleRoom) {
        // part C's hand-over: the battle's new split (the move up made it this frame) keeps the C flight's lift
        if (upC != 0) bs->place.bottomDy = upC, bs->handF = 1;
    } else if (bs->group != BS_ROOM_SCENE) {
        bs->spare14[1] = 1;
        bs->count = 0;
        bs->place.bandRows = 240;
        bs->place.topDy = 0;
        // A SOUL-turn battle opens with its box at the PC place; leave its entry unlifted.
        bs->place.bottomDy = bs->group == BS_SL_TURN ? 0 : (int16_t) bsFDest(dw, bs->layout, bs->group, bs->place.bottomDy);
    }
}

// ===[ The box-follow lift (Pyrope, the Royal Guards, the menu text) ]===
// The centred default, so that the core encounters have the centred battle box too:
// every followed group (bsFWho below: each mode-0 group with a scene row but the exceptions:
// 20 24 45 48 seam modes, 56 Muffet, 22 Toriel, 80 81 Mettaton EX, 57, 58; 101 at cap 0)
// lifts with its box as below, the menu box centred. In the enemy's turn
// (global.mnfight 1, the speech, and 2, the attack; or not known) the lift is at most the group's attack cap: the
// least top row its measured attacks draw on the bottom, 0 for a group whose shots cross the
// seam or that drew above the screen, the scene's lift for a group that was not measured. The box moves
// between turns: down from the speech's first frame, and if it is not yet at the cap on the attack's first frame it
// goes there at once; in the attack it does not rise. 49, 52 and 78 keep their own rules (the generator class, no
// turn rule).
// Preset A lifts a fight's bottom by its scene's lift, the same for the whole battle, with the HP line and buttons at
// the foot. A fight whose draws cross the seam or whose box is too tall for the lift had none (lift 0): its box, the
// menu text and the speech sat at the PC place, low on the bottom screen. For the Royal Guards (49) and Pyrope (52,
// 78) the lift follows the box instead, each frame, after bsClearLayer14 (presentation only: bottomDy and hideY, as
// the place's lift; no instance moves; touch reads the place each frame, CtrLayout_bottomSeam):
// - The lift wanted puts the box's centre (obj_uborder's and obj_dborder's y) where BS_A_UP puts the PC's menu box
//   (room 250-385), from 0 to BS_A_UP: BS_A_UP for the menu, the speech and Pyrope's rope box.
// - An attack whose shots reach the seam wants 0: the Royal Guards' (obj_carrotstargen: its first carrot or star is
//   8 frames after it, some at the box's bottom edge) and Pyrope's bombs (obj_bombgen: its first bomb is 3 frames
//   after it; the blasts reach the HP line). The lift falls BS_F_DOWN rows a frame, so it is 0 before the first shot.
//   While a bomb or a blast (obj_bombbul, obj_blastbul) lives it is 0 at once, whatever the frames were.
// - It rises at most BS_F_UP rows a frame and never while a bullet (blt_parent's) lives, so after an attack it comes
//   back up with the box as the game shrinks it. On the battle's first frame (a new split, Split turned on again,
//   or a group change in the same split) it is taken at once (no slide in), but not up while a bullet lives. A split
//   handed over from an entry keeps the lift its SOUL flew to (bsFDest: BS_A_UP, the menu box's) on its first
//   frame, so the flight's last frame and the battle's first show one place, and moves from there as on any later
//   frame. An attack still goes down to its cap at once (a battle that opens in an attack).
// Objects by index, as in UNDERTALE 1.08's Steam and GOG data (the two files the builder takes, by hash: both 1709
// objects, the same indices); data with another count keeps its scene's lift.
#define BS_CODEF __attribute__((noinline, noipa, optimize("Os"), section(".text_bsfollow"))) // Os: once a frame
#define BS_ROF __attribute__((aligned(4), section(".rodata_bsfollow")))
#define BS_BSSF __attribute__((section(".bss_bsfollow_late,\"aw\",%nobits @")))
#define BS_F_MID 118.75f  // the box centre's layer row that takes no lift: the menu box's (158.75) less BS_A_UP
#define BS_F_DOWN 14      // the most rows the lift falls in a frame: BS_A_UP to 0 in the 3 frames before a bomb
#define BS_F_UP 8         // the most rows it rises in a frame (the box's edges move 7.5 rows an update)
#define BS_F_BOMB 345     // obj_blastbul, then obj_bombbul and obj_bombgen
#define BS_F_CARROTS 701  // obj_carrotstargen
#define BS_F_BULLET 680   // blt_parent: every shot of these fights
#define BS_F_OBJECTS 1709 // UNDERTALE 1.08's objects (Steam and GOG)
#define BS_F_GROUPS 141   // bsFWho's groups (0..140)
#define BS_F_CAPS 70      // bsFWho[BS_F_CAPS + class]: the class's cap (classes 1..5; 0 is not followed)
#define BS_F_GEN 0x80     // in a cap: the generator rules only, no turn rule (49, 52, 78)
// r5: a class per group, two to a byte (the even group's in the low nibble), then the caps of classes 1 to 5: 0, 4
// (43), 35 (54), 40, and the generator class's
static const uint8_t bsFWho[76] BS_ROF = { 0x40, 0x44, 0x44, 0x41, 0x44, 0x44, 0x44, 0x44, 0x44, 0x44, 0x40, 0x40,
                                           0x40, 0x44, 0x04, 0x11, 0x14, 0x44, 0x01, 0x00, 0x14, 0x21, 0x01, 0x11,
                                           0x50, 0x41, 0x45, 0x13, 0x00, 0x40, 0x14, 0x11, 0x11, 0x11, 0x04, 0x00,
                                           0x00, 0x00, 0x11, 0x15, 0x00, 0x01, 0x11, 0x04, 0x00, 0x00, 0x44, 0x00,
                                           0x00, 0x00, 0x11, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                           0x41, 0x44, 0x14, 0x11, 0x44, 0x14, 0x11, 0x11, 0x00, 0x00, 0x01, 0x00,
                                           0x04, 0x23, 0x28, 0xa8 };
// global.mnfight through bsPickGlobal, called by a pointer GCC cannot see through (volatile): a direct
// call from here changed the order GCC emits .text_battlesplit6's functions in (bsPickGlobal before bsClearLayer6, same
// size), and so that section's bytes. With the pointer only .text_bsfollow, .rodata_bsfollow and bsSeamB change.
static int32_t (*const volatile bsFPick)(Bs*, Runner*, int32_t) BS_ROF = bsPickGlobal;

// Group g's class (bsFWho; 0: not followed, or data without UNDERTALE 1.08's objects).
static BS_CODEF uint32_t bsFClass(const DataWin* dw, int32_t g) {
    uint32_t i = BS_F_GROUPS > (uint32_t) g ? bsFWho[g >> 1] >> (g & 1) * 4 & 15u : 0u;
    return dw != nullptr && dw->objt.count == BS_F_OBJECTS ? i : 0u;
}

// R5-1: the lift (bottomDy) an entry's flight lands at, which the battle's first split frame keeps: a followed group's
// is the menu box's (BS_A_UP: BS_F_MID puts the menu box's centre there), any other the scene's (sceneDy).
static BS_CODEF int32_t bsFDest(const DataWin* dw, int32_t layout, int32_t g, int32_t sceneDy) {
    return layout == CTR_BATTLE_LAYOUT_A && bsFClass(dw, g) != 0 ? -BS_A_UP : sceneDy;
}

#endif // ENABLE_WAD16 (battlesplit14)

#ifdef CTRPORT_STALECARRY
// Development builds only (CMakeLists.txt's stalecarry block): battle_probe's 32 while a bench runs, the death flash
// watch's switch (z_stalecarry.c). Any thread, so settings.ini is not read here: the rows' --ini line sets it at start.
bool CtrBattlesplit_flashProbe(void);
__attribute__((noinline, noipa, optimize("Os"), section(".text_stalecarry"))) bool CtrBattlesplit_flashProbe(void) {
    return (bsState.probe & 32) != 0 && CtrBench_running();
}
#endif
#endif

// Game-over presentation unit: presentation eligibility and automatic-role return only.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#define GO_BS __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gameoverscreen")))
// The battle's picture was composed across the screens, independently of the stylus setting.
GO_BS bool CtrBattlesplit_gameoverOther(void) {
#ifdef CTRPORT_M0B
    if (CtrM0b_touchShown()) return true;
#endif
    return bsState.armed;
}
GO_BS void CtrBattlesplit_gameoverReturn(Renderer* renderer) {
    if (CtrLayout_autoUp()) CtrLayout_moveUp(renderer, false);
}
#endif

// ===[ The flash ]===
// A cover draw (class COVER: the white flash, Asgore's fire storm maker, Mettaton's attack maker, Undyne's darkener)
// that covers the view went on both layers, and the legacy present put the noted ones on the top screen outside the
// band. That route and its present are gone, so nothing notes a draw any more; bsFl keeps the
// notes' storage for the tall-frame strip readers (CtrBattlesplit_row0TallStrip), which see none.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__
static struct {
    CtrBsFlash notes;
} bsFl __attribute__((section(".bss_bsflash_late,\"aw\",%nobits @")));
#endif
#endif

// ===[ Napstablook's descent in Mad Dummy's fight: shift 224, hold alpha ]===
// Mad Dummy's fight (group 45): at con2 33 Mad Dummy's object makes its ghost (blook: an NPC marker drawing
// a Napstablook sprite at twice its size) at room y -200, alpha 0, and it comes down 4 a step (vspeed) fading in by 0.025
// a step (con2 34) to its stop past y 14 (con2 35: vspeed 0). The Original's top screen starts at room row 0, so the
// ghost comes in from the screen's top edge. The Split's top margin shows the 230 room px above that too, where the
// ghost would show at once, faint and whole, from the step it is made. Here, in the Split, it starts 224 room px higher
// (56 steps: whole turns of its 8-step animation), so it comes onto the top screen from its top edge as on PC:
// - The shift: once, at the begin frame after the ghost was made (y -196, alpha 0.025 after its first step, vspeed 4),
//   when that frame is split. The frame it is made in draws it above the view as the Original does (no shift yet: none
//   of it is drawn, the draw below takes only the shifted ghost).
// - The hold: from the begin frame whose y is -208 (the Original's stop less 224: the step of the 55th add, as the
//   Original's last one), its alpha is put back each begin frame to what it was there. It reaches the stop 56 steps
//   later than the Original with the Original's alpha and image index bits (the index: whole turns), so from the stop on
//   Split@N+56 is Original@N bitwise. The hold runs whatever the layout is then (a change to the Original on the way down
//   leaves the ghost the alpha it would have had), and ends at the stop (vspeed 0) or when the ghost is gone.
// - The draw: wholly above the view and reaching the top margin's rows, its drawSprite goes through the renderer's
//   CtrRenderer_bsNapDraw (ctr_renderer.c's end), which lets the culls take it so the battle split can show
//   it on the margin. Only the routed draw onto the half view does: the routing (bs->outer, the layer switches) runs as
//   for any draw, and the ghost's own draw in it reaches CtrRenderer_bsNapDraw through a copy of the inner table.
// Same-size edits only: layout's chain18 calls CtrBattlesplit_entryNap in place of CtrBattlesplit_entryW1, bsClearLayer6
// calls bsClearLayerNap in place of bsClearLayerE (both noipa, so the callers' code stays). The objects and the sprite
// are UNDERTALE 1.08's (Steam and GOG alike); a data file without them has no ghost here to look at.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__
#define BS_CODENAP __attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bsnap")))
#define BS_NAP_GROUP 45     // Mad Dummy's battle group
#define BS_NAP_OWNER 288    // Mad Dummy's object
#define BS_NAP_GHOST 1365   // the NPC marker object
#define BS_NAP_SPRITE 203   // the ghost's Napstablook sprite
#define BS_NAP_SHIFT 224.0f // room px: 56 steps of 4
typedef void (*BsNapDraw)(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                          float yscale, float angleDeg, uint32_t color, float alpha);
// (retiredel: CtrRenderer_bsNapDraw's declaration went with ctr_renderer.c's legacy ghost draw)
static struct {
    BsNapDraw next;  // the outer table's drawSprite bsClearLayerNap found
    BsNapDraw draw;  // the inner table's, during the ghost's routed draw
    VMContext* varFor;
    int32_t var;     // Mad Dummy's blook: its variable id in varFor, -1 none
    uint32_t id;     // the shifted ghost's instance id, 0 none
    float alpha;     // its held alpha
    bool held;
} bsNap __attribute__((section(".bss_bsnap_late,\"aw\",%nobits @")));

// The live NPC marker instance with that id, or nullptr.
static BS_CODENAP Instance* bsNapFind(Runner* runner, uint32_t id) {
    if (runner->instancesByObject == nullptr || runner->dataWin == nullptr || BS_NAP_GHOST >= runner->dataWin->objt.count) return nullptr;
    Instance** list = runner->instancesByObject[BS_NAP_GHOST];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++)
        if (list[j]->instanceId == id && !list[j]->destroyed) return list[j];
    return nullptr;
}

// Mad Dummy's blook, or nullptr.
static BS_CODENAP Instance* bsNapGhost(Runner* runner) {
    VMContext* ctx = runner->vmContext;
    if (ctx == nullptr || runner->instancesByObject == nullptr || runner->dataWin == nullptr || BS_NAP_GHOST >= runner->dataWin->objt.count)
        return nullptr;
    if (bsNap.varFor != ctx) {
        uint32_t name[2]; // "blook", made in code (no constant)
        name[0] = 0x6f6f6c62u;
        name[1] = 0x6bu;
        ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) name);
        bsNap.var = 0 > slot ? -1 : (int32_t) ctx->varNameMap[slot].value;
        bsNap.varFor = ctx;
    }
    if (0 > bsNap.var) return nullptr;
    Instance** owners = runner->instancesByObject[BS_NAP_OWNER];
    for (ptrdiff_t j = 0; arrlen(owners) > j; j++) {
        if (owners[j]->destroyed) continue;
        RValue* v = bsPickFind(&owners[j]->selfVars, bsNap.var);
        if (v == nullptr) return nullptr;
        int32_t id = v->type == RVALUE_REAL ? (int32_t) v->real : v->type == RVALUE_INT32 ? v->int32 : 0;
        return 0 < id ? bsNapFind(runner, (uint32_t) id) : nullptr;
    }
    return nullptr;
}

// Each begin frame, after the entry and the chain (CtrBattlesplit_entryNap): the hold, else the shift.
static BS_CODENAP void bsNapStep(Renderer* renderer) {
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (runner == nullptr) return;
    if (bsNap.id != 0) {
        Instance* g = bsNapFind(runner, bsNap.id);
        if (g == nullptr || g->vspeed != 4.0f) {
            bsNap.id = 0;
            bsNap.held = false;
            return;
        }
        if (g->y >= 16.0f - BS_NAP_SHIFT) {
            if (!bsNap.held) bsNap.alpha = g->imageAlpha;
            bsNap.held = true;
            g->imageAlpha = bsNap.alpha;
        }
        return;
    }
    Bs* bs = bsState.bs;
    if (!bsState.armed || bs == nullptr || bs->layout != CTR_BATTLE_LAYOUT_A || bs->group != BS_NAP_GROUP) return;
    Instance* g = bsNapGhost(runner);
    if (g == nullptr || g->y != -196.0f || g->vspeed != 4.0f || g->imageAlpha != 0.025f || g->spriteIndex != BS_NAP_SPRITE) return;
    g->y -= BS_NAP_SHIFT;
    bsNap.id = g->instanceId;
    bsNap.held = false;
}

// Keep chain18's entry and its 24-byte slot. The unused asm operand retains the unreachable ghost code.
void CtrBattlesplit_entryNap(Renderer* renderer);
#if defined(__arm__)
BS_CODENAP __attribute__((naked)) void CtrBattlesplit_entryNap(Renderer* renderer __attribute__((unused))) {
    __asm__ volatile("push {r4, lr}\n\tmov r4, r0\n\tbl CtrBattlesplit_entryTut\n\t"
                     "mov r0, r4\n\tpop {r4, lr}\n\tbx lr" :: "X"(bsNapStep));
}
#else
BS_CODENAP void CtrBattlesplit_entryNap(Renderer* renderer) {
    CtrBattlesplit_entryTut(renderer);
}
#endif

// The ghost's draw in the routing: the inner table's drawSprite through CtrRenderer_bsNapDraw.

// The outer table's drawSprite while a shifted ghost comes down in the Split: the ghost's draw (its sprite, twice its size,
// upright) wholly above the view and reaching the top margin's rows is routed with the inner table's drawSprite through
// bsNapInner; every other draw as before.

// In place of bsClearLayerE in bsClearLayer6: it, then (a shifted ghost on its way down in Mad Dummy's Split) the ghost's
// draw entry over the outer table's drawSprite the modes set.
#endif
#endif

// ===[ The endings' decision box in Split ]===
// Flowey's ending room has its own split scene row, as the tutorial's room_floweybattle has,
// but bsTouchRooms doesn't name it: bsTouchRoom10 makes it a battle room (roomBattle) and answers 0, so with the game
// on the bottom screen the move up (bsTouchRoom18) never runs and the split is refused (!CtrScreens_gameBelow), and a
// move up that was on ends at the room's entry. Here a room with its own split scene that
// bsTouchRooms doesn't name is a battle's first room (2), as room_floweybattle is, with Battle layout Split or Top
// screen, or while a move up lasts (so Original picked in the room ends it, as in the tutorial). With Original and no
// move up it stays 0: step 3b's Stylus move to the bottom screen never starts there (no new Original move).
// Same-size edits only (nothing that exists moves): bsTouchRoom18 and bsRepick18 call this by its static name in place
// of bsTouchRoom10, and it calls bsTouchRoom10 (and bsRoomScene10), so it takes bsTouchRoom10's place in the call graph
// as bsTouchRoom18 did (static and without "used": a "used" or assembler-name version reorders four sections). The
// object's other sections keep every byte, symbol and size; only the two calls' relocations change (compiled and
// compared on the object; check_layout.py on the link). Its own appended section: .text_bschoice, late_reserve.ld
// after .text_asgfuse (appended last). UNDERTALE only. Host check: test_battlesplit_choicescr.py.
// The barrier break (with the Game screen on Bottom the Split picture is inverted, the white
// rings carrying on onto the Top; the goodbye's dialogue keeps the Text setting). room_goodbyeasriel has no legacy split
// scene (bsRoomScene10 none: with the game on Top its composer scene is the break and its caption, the room's other
// frames ordinary), and with the game below the composer's guard never composes (!CtrScreens_gameBelow). So the break
// alone moves the game up: the composer's ring rule asks for it when a ring of the break is born with Battle layout
// Split and the game below by the player's Game screen (diag/ctr_m0b.inc, m0bR331Lift: bsBelowBreakAsk(true); the next
// Step's start moves it up, m0bR331Move), and the guard's first ordinary frame after the break ends it (m0bR331Over:
// bsBelowBreakAsk(false); the next Step moves it down). While asked for, the room is a battle's first room (2), so
// bsTouchRoom18 moves the game up as for a battle and keeps it up, and the composer's game_below probe picks the scene's
// Game screen Bottom form (undertale-rooms.json UT.R331.below.*): PC's view on the Bottom, the rings and the mirrored
// crack on the Top. Not asked for, the room ends a move as before (0), so bsTouchRoom18 at the end takes the game below.
// Another layout picked drops the ask (bsTouchRoom18 then ends the move: Original or Top screen), and so does any other
// room (its entry ends the move as any other). With the game on Top or another layout nothing changes.
#ifdef ENABLE_WAD16 // UNDERTALE only, as bsTouchRoom18
#define BS_CODECH __attribute__((noinline, noipa, section(".text_bschoice")))
static bool bsBelowBreak; // the barrier break's move up is asked for (above)
static inline void bsBelowBreakAsk(bool on) {
    // The moves are diag/ctr_m0b.inc m0bR331Move's, at the next Step's start: up for the ask, back below for its end
    // (with the closed box's top loan lent again if the move took it).
    bsBelowBreak = on;
}
static BS_CODECH bool bsBelowRoom(const Runner* runner, int32_t room) {
    const DataWin* dw = runner->dataWin;
    const char* name = 0 > room || (uint32_t) room >= dw->room.count ? nullptr : dw->room.rooms[room].name;
    return name != nullptr && strcmp(name, "room_goodbyeasriel") == 0;
}
static BS_CODECH int32_t bsTouchRoomCh(Runner* runner, int32_t room) {
    int32_t where = bsTouchRoom10(runner, room);
    bool asked = bsBelowBreak && bsBelowRoom(runner, room);
    bsBelowBreak = asked && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_A;
    if (where == 0 && bsRoomScene10(runner->dataWin, room) != nullptr &&
        (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL || CtrLayout_autoUp())) where = 2;
    else if (where == 0 && asked &&
             (CtrLayout_autoUp() || (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_A && CtrScreens_gameBelow())))
        where = 2;
    return where;
}
#endif

// Omega's declared Top lease is independent of Stylus.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__

#ifdef CTRPORT_M0B
#define BS_CODEOM __attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.btomega")))
static const char bsOmRooms[] __attribute__((section(".aacout.text.btomega,\"ax\",%progbits @"))) =
    "room_floweyx";
#define BS_OMEGA __attribute__((noinline, optimize("Os"), section(".text_omegatop")))
extern bool CtrOmega_topLease;
// The fake title/start, fake save/cutscene, fight, and post-death phrase are dedicated rooms in both UT data sets.
// The black restart bridge and the separate FIGHT/SPARE choice keep their own screen rules.
bool CtrBattlesplit_omegaTop(const Runner* runner);
BS_OMEGA
bool CtrBattlesplit_omegaTop(const Runner* runner) {
    if (runner == nullptr || runner->dataWin == nullptr || runner->currentRoom == nullptr) return false;
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_A) return false;
    const char* name = runner->currentRoom->name;
    if (name == nullptr) return false;
    if (strcmp(name, bsOmRooms) == 0) return true;
    static const char sequence[][14] __attribute__((section(".rodata_omegatop"))) = {
        "room_f_start", "room_f_intro", "room_f_menu", "room_f_room", "room_f_phrase"
    };
    for (size_t i = 0; i < sizeof sequence / sizeof sequence[0]; i++)
        if (strcmp(name, sequence[i]) == 0) return true;
    return false;
}
#endif

#ifdef CTRPORT_M0B
void CtrBattlesplit_omegaRelease(Renderer* renderer);
BS_OMEGA void CtrBattlesplit_omegaRelease(Renderer* renderer) {
    if (CtrLayout_autoUp()) CtrLayout_moveUp(renderer, false);
}

#endif
#endif
#endif


// ===[ G47: Undyne's arena drawn higher, the HUD in place ]===
// With Split, in Undyne's fight (group 47) the box is not centred, 27.5 px low in her homing spears. A lift
// under (c) cannot fix it: (c) keeps the HP line and the buttons at the foot (box and effects move, the HUD
// fixed) and shows the lifted rows above a seam, so every spear crossing layer row 196 (the homing spears do in 434 of
// 633 frames) would vanish into the lift's black rows and come back that many rows lower. Here nothing is lifted: the
// bottom screen shows the arena layer whole (one piece, lift 0 for the present), and the arena's draws are drawn L
// rows higher on that layer instead, all but the HUD's. So the spears pass over the HP line and the buttons as on PC,
// L rows higher, and no draw jumps.
// - L: the box-follow formula (bsfollow's: the box centre's row less BS_F_MID), uncapped up to BS47_MOST, taken each
//   frame from the box's top and bottom borders, so it changes only while the box does: between the turns. (Holding L
//   while a spear or arrow is alive is wrong: the shots come 1-2 frames before the box's last step, so that would
//   hold a passing value for the whole attack: 9 for the green SOUL's 0, 36 for the homing 28.)
//   Below BS47_LEAST rows it is 0 (the green SOUL's box: 1.25 rows).
//   The menu and the speech box come to 40 (BS_A_UP, as every centred fight), the homing spears' to 28,
//   the rising spears' to 53.
// - Moved: a draw on the arena layer whose class is not COVER (the darkener's cover stays whole on both layers), from
//   any object but the HUD's when it draws in the HUD rows (layer row BS_C_SEAM down): the battle controller (its HP
//   line; its box fill moves), the HP label beside that line (its own object), the five buttons and the SOUL (on the
//   buttons in a menu). The move is the projection's
//   (CtrRenderer_bs47Shift, ctr_renderer.c's end): runs and primitives follow it, no vertex changes.
// - The rows above the layer: a moved bottom draw reaching above row L goes on both layers, its top-layer copy cut to
//   rows 0..L-1 (CtrRenderer_bs47Clip), so those rows show on the top screen where the band shows them and the rest only
//   on the bottom screen: none lost, none twice. Such draws do not ask the lift's guard (nothing is hidden).
// - Touch: the place keeps bottomDy -L, so CtrLayout_bottomView's arena rows and CtrLayout_bottomSeam's (seam 196 and
//   L) match the picture: the stylus SOUL is placed on the moved box, a button tap on the fixed buttons.
// Presentation only: no instance moves, nothing the game reads changes. Objects by index, as in UNDERTALE 1.08's Steam
// and GOG data (both 1709 objects, the same indices; BS_F_OBJECTS); other data is not moved. Same-size edits only: four
// calls (bsClearLayerFl's, bsPresentFl's, bsRouteAtEx's, __wrap_CtrRenderer_bsLayer's) name these in place of the
// functions they call. AAC only (.aacout.text.bsg47, appended last), the same input in every build: no log (its dev
// log, 1,360 B, would not fit the dev-only tail's 8,192 B cap, and nothing would read it). No
// new memory: the state, the renderer's kept projection among it, is the battle's own Bs, in the last of top14's
// entries (Muffet's draws above row 0, written only for her body's draws, which group 47 has none of; and only read
// here in a group 47 split), zero from bsMake's calloc at each battle.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__
#define BS_CODE47 __attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bsg47")))
#define BS_G47 47
#define BS47_MOST 64       // a lift past this is not taken
#define BS47_LEAST 2       // nor one below this (the green SOUL's box)
#define BS47_CONTROLLER 155
#define BS47_HPLABEL 184   // the HP label (its own object; #86b's log named it moved in the HUD rows)
#define BS47_SOUL 744
#define BS47_FIGHTBT 751   // the five buttons, FIGHT to MERCY: 751..755
#define BS47_SPAREBT 755
#define BS47_UBORDER 760
#define BS47_DBORDER 762
#define BS47_RISESPEAR 269 // the rising spears
#define BS47_SPEAR 272     // the homing spears
#define BS47_ARROW 266     // the green SOUL's arrows (and their child object)
void CtrRenderer_bs47Shift(Renderer* renderer, float dy, float* keep);
extern __typeof__(CtrRenderer_bs47Shift) CtrRenderer_g100Shift;
// (retiredel: CtrRenderer_bs47Clip's declaration went with ctr_renderer.c's legacy G47 present)
typedef struct {
    Instance* inst;  // the draw the move is for (the class cache's instance and object)
    int32_t object;
    int16_t lift;    // this frame's L, 0 none
    int8_t on;       // a G47 split frame
    int8_t move;     // that draw's arena copy is moved
    int8_t clip;     // the top-layer copy's cut is on
    int8_t seen;     // lift holds a value (this battle)
    uint8_t talls;   // bstall (this file's end): the frame's draws kept for the top screen's strip, in Bs's tall[0..talls-1]
    uint8_t hinge;   // bstall: the frame's hinge rows
    float keep[17];  // CtrRenderer_bs47Shift's: the projection before the move (16), the move (1)
    // bstall: the outer table's drawSprite before the group's own went in, this frame
    void (*next)(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale,
                 float angleDeg, uint32_t color, float alpha);
} Bs47;
#define BS47_AT (BS_TOPS14 - (int32_t) ((sizeof(Bs47) + sizeof(BsTop14) - 1) / sizeof(BsTop14)))
_Static_assert(BS47_AT >= BS_TOPS14 / 2, "G47's state in top14's last entries only");

// The battle's G47 state: in a group 47 split's Bs only (see above), else nullptr.
static BS_CODE47 Bs47* bs47Of(Bs* bs) {
    if (bs == nullptr || bs->group != BS_G47 || bs->layout != CTR_BATTLE_LAYOUT_A || bs->count != BS_F_OBJECTS) return nullptr;
    return (Bs47*) (void*) &bs->top14[BS47_AT];
}

// Whether this draw's arena copy is moved (r: its place; nullptr, or r[0] > r[2], when not known).
__attribute__((used, noipa, optimize("Os"), section(".text_splitall_undyne_corner"))) static int32_t bs47Moves(Bs* bs, Bs47* s, int32_t want, const float* r) {
    (void) s; // unused (the development log's bs47WhyLog reads the same)
    if ((want & BS_CLASS) == BS_COVER) return 0;
    // The entry fade covers both the lifted box and the fixed HUD.
    if (bs->group == BS_G47 && r != nullptr && r[0] <= bs->viewLeft && r[1] <= bs->viewTop &&
        r[2] >= bs->viewRight && r[3] >= bs->viewBottom) return 0;
    int32_t o = bs->lastObject;
    float seam = bs->viewTop + (bs->viewBottom - bs->viewTop) * ((float) BS_C_SEAM / 240.0f);
    bool known = r != nullptr && r[2] >= r[0];
    if (o == BS47_CONTROLLER || o == BS47_HPLABEL || o == BS47_SOUL || (BS47_FIGHTBT <= o && BS47_SPAREBT >= o))
        return known && seam > r[1] ? 1 : 0;
    return 1;
}

// bsClearLayer6 (the frame's place: bsfollow's lift among it), then this frame's L for a G47 split frame.

// The present: one piece (lift 0), the top copy's cut off and the projection as the frame left it taken back first.

// The arena's move for a draw on layer: up L rows on the arena layer for a moved draw, else none.
static BS_CODE47 void bs47Apply(Renderer* renderer, Bs* bs, Bs47* s, int32_t layer) {
    float dy = 0.0f;
    if (layer == BS_BOTTOM && s->move) dy = -(bs->viewBottom - bs->viewTop) * ((float) s->lift / 240.0f);
    CtrRenderer_g100Shift(renderer, dy, s->keep);
}


// Every layer switch (in __wrap_CtrRenderer_bsLayer's first call): the top copy's cut off, the switch, then the move.
// A draw that did not pass bs47Route (an automatic straddle's, bsBoth17) is moved unless it is the HUD's.
static BS_CODE47 void bs47Layer(Renderer* renderer, int32_t layer) {
    Bs* bs = bsState.bs;
    Bs47* s = bs47Of(bs);
    if (s != nullptr && s->clip) {
        s->clip = 0;
        CtrRenderer_bsClip17(renderer, 0);
    }
    __real_CtrRenderer_bsLayer(renderer, layer);
    if (s == nullptr || !s->on) return;
    if (s->inst != bs->lastInst || s->object != bs->lastObject) {
        s->inst = bs->lastInst;
        s->object = bs->lastObject;
        s->move = (int8_t) bs47Moves(bs, s, bs->lastWant, nullptr);
    }
    bs47Apply(renderer, bs, s, layer);
}
#endif
#endif

// ===[ The entry flight across the seam (soulfly) ]===
// An ordinary entry (spare14[1] 1) whose battle has a lift and a seam (placement (c)) showed its bottom as the battle
// will: layer rows from the lift to the seam at the screen's top, black below them down to the seam, the rows from the
// seam down where they are. bsEAt lifts the flying SOUL only above the seam, so no frame could show it in the black
// band: crossing it the SOUL was cut in two pieces |lift| rows apart, or drawn |lift| rows low, and then went back up
// (Azahar, f243-f246 of bat_snow, bat_water and bat_papyrus). In the entry the bottom holds the SOUL alone, so
// when it lands at or below the seam its frames run with no lift: bsEAt then reads no seam and no lift (its drop leaves
// the lift out, as before for such a landing; its layer row is its screen row) and present shows the bottom unlifted in
// one piece. The rows it lands on and every frame's timing stay, and nothing the game reads changes.
// - Each begin frame (layout's chain18 calls CtrBattlesplit_entrySF in place of CtrBattlesplit_entryNap): the entry's
//   lift is put back first, so the entry, its hand-over and the chain see it as before; then, while the frame's entry
//   still flies (spare14[1] 1, lift and seam) with a live SOUL whose target row is at or below the seam, the lift is
//   kept in spare14[1] (BS_SF_MARK | -lift, nonzero: bsClearLayerE's test) and the place's bottomDy is 0 to present.
// - A SOUL landing above the seam never crosses the band and flies as before, as does the battle from its first room
//   frame (the hand-over sets spare14[1] 0 with the lift put back).
// - No call edge in this file's call graph: the three callees are reached by their assembler names.
// - Placed by ctr_place.h's UT_COLD_TEXT(soulfly): the AAC text slot on Old (.aacout.text.soulfly, after bsg47), late
//   text on New (.text_soulfly, after bschoice).
#ifdef ENABLE_WAD16
#ifdef __3DS__
#include "ctr_place.h"
#define BS_CODESF __attribute__((noinline, noipa, optimize("Os"))) UT_COLD_TEXT(soulfly)
#define BS_SF_MARK 0x80u
extern float bsEShareSF(VMContext* vm, Instance* inst, float* ty) __asm__("bsEShare");
extern int32_t bsSeamSF(void) __asm__("CtrBattlesplit_seam");
extern void bsEntryNapSF(Renderer* renderer) __asm__("CtrBattlesplit_entryNap");

void CtrBattlesplit_entrySF(Renderer* renderer);
BS_CODESF void CtrBattlesplit_entrySF(Renderer* renderer) {
    Bs* bs = bsState.bs;
    if (bs != nullptr && (bs->spare14[1] & BS_SF_MARK) != 0) {
        bs->place.bottomDy = (int16_t) -(int32_t) (bs->spare14[1] & (BS_SF_MARK - 1u));
        bs->spare14[1] = 1;
    }
    bsEntryNapSF(renderer);
    bs = bsState.bs;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    int32_t lift = bs != nullptr ? -(int32_t) bs->place.bottomDy : 0;
    if (bs == nullptr || bs->spare14[1] != 1 || 0 >= lift || lift >= (int32_t) BS_SF_MARK || runner == nullptr ||
        runner->instancesByObject == nullptr)
        return;
    int32_t seam = bsSeamSF();
    float perPx = (bs->viewBottom - bs->viewTop) / 240.0f;
    if (seam == 0 || !(0.0f < perPx)) return;
    Instance** list = runner->instancesByObject[BS_E_SOUL];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
        Instance* heart = list[j];
        if (heart->destroyed || heart->objectIndex != BS_E_SOUL) continue;
        float ty;
        bsEShareSF(runner->vmContext, heart, &ty);
        if ((ty - bs->viewTop) / perPx >= (float) seam) {
            bs->spare14[1] = (uint8_t) (BS_SF_MARK | (uint32_t) lift);
            bs->place.bottomDy = 0;
        }
        return;
    }
}
#endif
#endif

// ===[ Physical hinge gap in screen-pitch rows: per-model table and override ]===
// Split battles account for the gap between the screens. The hinge rows count how many rows
// of the screens' pitch lie between the top screen's last row and the bottom screen's first, on each model, one byte a
// model in the system's model order below. The calibrated defaults are 75 on Old 3DS, 25 on Old 2DS, and 60 on
// both 3DS XLs. For the two models without a pick, use the mean ratio of those defaults to their in-plane lit gaps
// (0.7513): New 3DS 90.5 rows maps to 68, New 2DS XL 85.1 to 64. These are estimates, not measurements on those units.
// settings.ini's hinge_rows (0 to 160; 0: none) overrides the default for
// one console; the options menu does not show it. CtrBattlesplit_hingeRows (ctr_battlesplit.h) gives the rows in
// effect: the file's line as read at boot, else the model's (an unknown model: 0). Read with battletouch's settings
// read (at boot, and again before each save), and kept
// through the display's rewrite of the file, which keeps only its own keys: the line goes back as the file had it at
// the read just before (none if it had none). Nothing here draws; the crossing that uses the rows is its own unit.
// Two same-size edits (ctr_wrap_chain.h: battletouch's settings read and save name CtrBattlesplit_hingeLoad and
// CtrBattlesplit_hingeSave in place of the hint's read and the display's rewrite, which they call first). AAC only
// (.aacout.text.bshinge); its paired constants input stays empty: the key and the table are in the code. Late state:
// six bytes (.bss_bshinge_late).
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__
#include <3ds.h>
#define BS_CODEH __attribute__((noinline, noipa, optimize("Os"), section(".aacout.text.bshinge")))
// The hinge rows of the six models, in the system's model order (CFG_MODEL_3DS to CFG_MODEL_N2DSXL).
#define BS_HINGE6(a, b, c, d, e, f)                                                                                              \
    ((uint64_t) (a) | (uint64_t) (b) << 8 | (uint64_t) (c) << 16 | (uint64_t) (d) << 24 | (uint64_t) (e) << 32 | (uint64_t) (f) << 40)
//                        Old 3DS, Old 3DS XL, New 3DS, Old 2DS, New 3DS XL, New 2DS XL
#define BS_HINGES BS_HINGE6(75, 60, 68, 25, 60, 64)
#define BS_HINGE_MOST 160 // the most hinge_rows takes
// The key, packed little-endian: its first eight characters, then its last two.
#define BS_HINGE_KEY0 0x6F725F65676E6968ULL
#define BS_HINGE_KEY1 0x7377u
static struct {
    int16_t file; // hinge_rows as settings.ini had it at the last read, -1 none
    int16_t rows; // the hinge rows in effect
    uint8_t read; // 1: rows set
} bsHinge __attribute__((section(".bss_bshinge_late,\"aw\",%nobits @")));

// The key's i-th character (0 to 9).
static BS_CODEH char bsHingeKey(int32_t i) {
    return (char) (8 > i ? BS_HINGE_KEY0 >> (8 * i) : BS_HINGE_KEY1 >> (8 * (i - 8)));
}

// A settings.ini line "key = N" (spaces optional) for this key: N, else -1 (another line, or N past BS_HINGE_MOST).
static BS_CODEH int32_t bsHingeLine(const char* p) {
    while (*p == ' ' || *p == '\t') p++;
    for (int32_t i = 0; 10 > i; i++, p++) {
        if (*p != bsHingeKey(i)) return -1;
    }
    while (*p == ' ' || *p == '\t') p++;
    if (*p++ != '=') return -1;
    while (*p == ' ' || *p == '\t') p++;
    int32_t n = 0, digits = 0;
    for (; '0' <= *p && *p <= '9' && 4 > digits; p++, digits++) n = n * 10 + (*p - '0');
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
    return digits != 0 && *p == '\0' && BS_HINGE_MOST >= n ? n : -1;
}

// The model's hinge rows (0 for a model the table does not know, or no answer).
static BS_CODEH int32_t bsHingeModel(void) {
    u8 model = 0xFF;
    if (R_SUCCEEDED(cfguInit())) {
        if (R_FAILED(CFGU_GetSystemModel(&model))) model = 0xFF;
        cfguExit();
    }
    return 6 > model ? (int32_t) (BS_HINGES >> (8u * model) & 0xFFu) : 0;
}

// battletouch's settings read (ctr_wrap_chain.h: after battletouch's line): the hint's read, then the file's hinge_rows;
// the first time, the hinge rows in effect: the file's, else the model's.
void Battletouch_loadHint(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
void CtrBattlesplit_hingeLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps);
BS_CODEH void CtrBattlesplit_hingeLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    Battletouch_loadHint(settings, path, caps);
    char mode[2] = { 'r', '\0' };
    int32_t value = -1;
    FILE* f = fopen(path, mode);
    if (f != nullptr) {
        char line[128];
        while (fgets(line, sizeof(line), f) != nullptr) {
            int32_t n = bsHingeLine(line);
            if (0 <= n) value = n;
        }
        fclose(f);
    }
    bsHinge.file = (int16_t) value;
    if (bsHinge.read != 0) return;
    bsHinge.read = 1;
    bsHinge.rows = (int16_t) (0 <= value ? value : bsHingeModel());
}

// battletouch's save (ctr_wrap_chain.h): the display's rewrite, then hinge_rows as the file had it at the read just
// before (screens read the file again before each save).
void __real_CtrDisplay_save(const CtrDisplaySettings* settings, const char* path);
void CtrBattlesplit_hingeSave(const CtrDisplaySettings* settings, const char* path);
BS_CODEH void CtrBattlesplit_hingeSave(const CtrDisplaySettings* settings, const char* path) {
    __real_CtrDisplay_save(settings, path);
    int32_t n = bsHinge.file;
    if (0 > n || BS_HINGE_MOST < n) return;
    char line[20], mode[2] = { 'a', '\0' };
    int32_t i = 0;
    for (; 10 > i; i++) line[i] = bsHingeKey(i);
    line[i++] = ' ';
    line[i++] = '=';
    line[i++] = ' ';
    if (n >= 100) line[i++] = (char) ('0' + n / 100);
    if (n >= 10) line[i++] = (char) ('0' + n / 10 % 10);
    line[i++] = (char) ('0' + n % 10);
    line[i++] = '\n';
    line[i] = '\0';
    FILE* f = fopen(path, mode);
    if (f == nullptr) return;
    fputs(line, f);
    fclose(f);
}

// The hinge rows in effect (ctr_battlesplit.h). Before the boot read (none in a normal run: screens read the file at
// boot), the model's, kept.
BS_CODEH int CtrBattlesplit_hingeRows(void) {
    if (bsHinge.read == 0) {
        bsHinge.read = 1;
        bsHinge.file = -1;
        bsHinge.rows = (int16_t) bsHingeModel();
    }
    return bsHinge.rows;
}
#endif
#endif

// bsmexr (Mettaton EX's slide up after his heart turns, his ratings on the top screen) went with z_bsmex.c, whose
// CtrBsmex_slide was its only switch (retiredel): __wrap_CtrRenderer_bsLayer's layer switch is bsTallLayer again. The
// renderer's cut keeps its assembler name for the seam's clip and the adapter's cut.
#ifdef ENABLE_WAD16
#ifdef __3DS__
void bsRClip17_0(Renderer* renderer, int32_t row) __asm__("CtrRenderer_bsClip17");
#endif
#endif

// ===[ bstall: the Split's tall space for Undyne (group 47) and Asgore (group 100) ]===
// In Split, every battle treats both screens and the hinge between them as one play space, the bullets at
// their PC places against the box. In the tall space the bottom screen shows the arena rows from L down (G47's lift:
// the box centred, the HUD in place), the H rows above them sit behind the hinge (CtrBattlesplit_hingeRows: the model's,
// or settings.ini's hinge_rows), and the rows above those show on the top screen below the band: PC row y on top
// screen row 240 + H + y - L. So a shot that starts closer than L + H rows above the bottom screen is hidden behind the
// hinge and comes out on the bottom screen; one that starts higher shows on the top screen first, passes the hinge and
// comes out on the bottom screen; each drawn once, in PC order. The rows of that space that fall inside the band (a
// small hinge) stay the band's: the band shows the top layer as on PC (Asgore, the by_row objects above the band, the
// covers), and the tall space is cut at the band's foot.
// - Groups 47 and 100 (UNDERTALE 1.08's objects, BS_F_OBJECTS), layout A. G47's own code (.aacout.text.bsg47) is
//   unchanged and still called (each function by one caller, as before): these four are called in place of its four
//   and call it first. G100 gets G47's lift and arena move here, and both lose G47's top-layer copy of a moved draw
//   reaching above row L (it showed those rows in the band, where the tall space has the hinge): bsTallRoute hands
//   bs47Route that draw's place from row L down (only the place's top changes; of a moved bottom draw's place G47 reads
//   only the top, against BS_C_SEAM in its HUD test, far below L), so bs47Route routes it to the arena layer only.
// - The HUD: G47's objects (in place in the HUD rows) and, in G100, the MERCY button's pieces as it shatters.
// - The strip: a moved arena draw (a sprite: the outer table's drawSprite) that reaches the strip's rows is kept, its
//   arguments in Bs's tall (appended for it). At present, before G47's present: the top layer's last rows made
//   black, the kept draws drawn there 240 + H - L rows lower in their order, cut at the band's foot, and those rows put
//   on the top screen's rows below the band, both eyes (the strip clear and copy; CtrRenderer_bsTallClip,
//   ctr_renderer.c's end, is the cut). On a flash frame too (two of Asgore's attacks carry notes on every
//   frame, 120-150 frames each, so a skip hid their bullets), in the game's order (PC draws those attacks'
//   black half cover before the bullets, so a fill over the strip greyed them): each kept draw holds the count of the
//   frame's cover notes before it (high), each note is drawn on the strip's rows before the first draw that came after
//   it (the rest after the last), and after the present, whose fill went over the strip's rows as over the rest of the
//   margin, those rows get the strip again (CtrRenderer_bsTallCopy, ctr_renderer.c's end). A frame keeps at most
//   BS_TALLS draws (a cap of 22 was reached; Asgore's densest frame kept 82 on Azahar): one past that is not shown on the
//   top screen (it stays drawn where it was, behind the hinge or above the view), and the battle's first such frame is
//   logged.
// - hideY: the lift's row, at least 1, so a run's later draw that reaches above it leaves the run and
//   comes through the outer table's drawSprite; the guard never sees a moved draw (no lift hides anything).
// Presentation only: no instance moves, nothing the game reads changes. Memory: the battle's Bs (G47's state's spare
// bytes and one pointer more, still within top14's last two entries; the kept draws in tall, appended to Bs: heap).
// Four same-size call edits (bsRLayer, bsClearLayerFl, bsRPresent, bsRouteAtR). UT_COLD_TEXT(bstall): the named Old
// capacity override and New both use ordinary late text. bsLive, bs47Of, bs47Moves and bs47Apply are written out here (a call to one of those
// statics would be a new call-graph edge, and could move it). BS_FBRT: bstall's
// strip test, one copy for ctr_fbrtall.c's run wrappers, in its own section at late text's end
// (late_reserve.ld, after .text_firebreak) on both models.
#ifdef ENABLE_WAD16 // AAC tenants carry an explicit guard (test_aacslot_shared.py)
#ifdef __3DS__
#include "ctr_place.h"
#define BS_CODET __attribute__((noinline, noipa, optimize("Os"))) UT_COLD_TEXT(bstall)
#define BS_FBRT __attribute__((noinline, noipa, optimize("Os"), section(".text_fbrtall")))
#define BS_TALL_G100 100
#define BS_TALL_PART 480    // the MERCY button's pieces as it shatters: its two objects, 480 and
#define BS_TALL_SHATTER 481 // 481
bool CtrRenderer_bsTallClip(Renderer* renderer, int32_t row);
bool CtrRenderer_bsTallCopy(Renderer* renderer, int32_t rows);
// asgtrident (this file's end): CtrRenderer_bs47Shift, then battlesplit17's cut moved with the lift, by an assembler
// name (no new call edge in this file, as tallq's bsTallApplyTq); bsTallApply's one call names it (a same-size edit).
void bsTallShiftAt(Renderer* renderer, float dy, float* keep) __asm__("CtrBattlesplit_floorShift"); // asgfloor (this file's end): a floor entry's draw is not moved; then CtrBattlesplit_tallCutMoved

// The battle's tall state: in a group 47 or 100 split's Bs only, else nullptr.
__attribute__((no_reorder))
static BS_CODET Bs47* bsTallOf(Bs* bs) {
    if (bs == nullptr || bs->layout != CTR_BATTLE_LAYOUT_A || bs->count != BS_F_OBJECTS) return nullptr;
    if (bs->group != BS_G47 && bs->group != BS_TALL_G100) return nullptr;
    return (Bs47*) (void*) &bs->top14[BS47_AT];
}

// bsLive, written out: the first live instance of an object (or a child), or nullptr.

// Whether this draw's arena copy is moved (r: its place; nullptr, or r[0] > r[2], when not known): G47's test, with the
// MERCY button's pieces in the HUD.
__attribute__((used, noipa, optimize("Os"), section(".text_splitall_undyne_corner"))) static int32_t bsTallMoves(Bs* bs, int32_t want, const float* r) {
    if ((want & BS_CLASS) == BS_COVER) return 0;
    // The entry fade covers both the lifted box and the fixed HUD.
    if (bs->group == BS_G47 && r != nullptr && r[0] <= bs->viewLeft && r[1] <= bs->viewTop &&
        r[2] >= bs->viewRight && r[3] >= bs->viewBottom) return 0;
    int32_t o = bs->lastObject;
    bool hud = o == BS47_CONTROLLER;
    if (o == BS47_HPLABEL) hud = true;
    if (o == BS47_SOUL) hud = true;
    if (BS47_FIGHTBT <= o && BS47_SPAREBT >= o) hud = true;
    if (BS_TALL_PART <= o && BS_TALL_SHATTER >= o) hud = true;
    if (!hud) return 1;
    float seam = bs->viewTop + (bs->viewBottom - bs->viewTop) * ((float) BS_C_SEAM / 240.0f);
    if (r == nullptr) return 0;
    if (r[0] > r[2]) return 0;
    return seam > r[1] ? 1 : 0;
}

// A tall frame's strip test (below), one copy for ctr_fbrtall.c's run wrappers.
bool CtrBattlesplit_tallKeeps(Renderer* renderer, int32_t tpagIndex, float y, float originX, float originY, float xscale,
                              float yscale, float angleDeg);
void bsRow0SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                      float xscale, float yscale, float angle, uint32_t color, float alpha)
    __asm__("CtrBattlesplit_g47SaveSprite");
// The arena's move for a draw on layer: up L rows on the arena layer for a moved draw, else none.
__attribute__((no_reorder))
static BS_CODET void bsTallApply(Renderer* renderer, Bs* bs, Bs47* s, int32_t layer) {
    float dy = 0.0f;
    if (layer == BS_BOTTOM && s->move) dy = -(bs->viewBottom - bs->viewTop) * ((float) s->lift / 240.0f);
    bsTallShiftAt(renderer, dy, s->keep);
}

// The strip's test of a draw, the layer, move and on tests in front of it aside: whether this frame's strip
// (bsState.bs, a group 47 or 100 split's Bs with its strip on) keeps the draw. ctr_fbrtall.c's run wrappers all call
// it with the arguments the full way would give: one compiled copy decides for every one of them, whatever order or fusing -ffast-math gives its float operations (noipa: never inlined, cloned
// or specialised; check_fbrtall_keeps.cmake proves it on every UNDERTALE link). In .text_fbrtall (BS_FBRT).
BS_FBRT bool CtrBattlesplit_tallKeeps(Renderer* renderer, int32_t tpagIndex, float y, float originX, float originY,
                                       float xscale, float yscale, float angleDeg) {
    const Bs* bs = bsState.bs;
    const Bs47* s = (const Bs47*) (const void*) &bs->top14[BS47_AT];
    const DataWin* dw = renderer->dataWin;
    if (dw == nullptr || 0 > tpagIndex || dw->tpag.count <= (uint32_t) tpagIndex) return false;
    const TexturePageItem* t = &dw->tpag.items[tpagIndex];
    float y0 = ((float) t->targetY - originY) * yscale, y1 = y0 + (float) t->targetHeight * yscale;
    float top = y0 < y1 ? y0 : y1, low = y0 < y1 ? y1 : y0;
    if (angleDeg != 0.0f) {
        float x0 = ((float) t->targetX - originX) * xscale, x1 = x0 + (float) t->targetWidth * xscale;
        float ax = fabsf(x0) > fabsf(x1) ? fabsf(x0) : fabsf(x1), ay = fabsf(y0) > fabsf(y1) ? fabsf(y0) : fabsf(y1);
        // The farthest corner's distance, at most (a >= b >= 0: sqrt(a*a + b*b) <= a + (sqrt(2) - 1) * b), as Muffet's.
        low = ax > ay ? ax + 0.41422f * ay : ay + 0.41422f * ax;
        top = -low;
    }
    float perPx = (bs->viewBottom - bs->viewTop) / 240.0f;
    float shift = perPx * (float) (240 + (int32_t) s->hinge - (int32_t) s->lift); // room px: PC row y to top screen row
    float foot = bs->viewTop + perPx * (float) (bs->place.topDy + bs->place.bandRows); // the strip's first row
    return bs->viewBottom > y + top + shift && y + low + shift > foot;
}

// In place of bs47Clear in bsClearLayerFl: it, then this frame's lift (G47's formula, for G100 too), hinge rows and
// hideY, and the strip's draw entry in the outer table.


// In place of bs47Layer in __wrap_CtrRenderer_bsLayer: it (the switch), then the move as bs47Layer makes it, G100's too.
static BS_CODET void bsTallLayer(Renderer* renderer, int32_t layer) {
    bs47Layer(renderer, layer);
    Bs* bs = bsState.bs;
    Bs47* s = bsTallOf(bs);
    if (s == nullptr || !s->on) return;
    if (s->inst != bs->lastInst || s->object != bs->lastObject) {
        s->inst = bs->lastInst;
        s->object = bs->lastObject;
        s->move = (int8_t) bsTallMoves(bs, bs->lastWant, nullptr);
    }
    bsTallApply(renderer, bs, s, layer);
}

// (retiredel: bsRow0TallSprite and bsRow0TallStrip went with the legacy tall strip)

// In place of bs47Present in bsPresentFl: the projection as the frame left it, the strip, then bs47Present (the present
// in one piece: bottomDy 0).
#endif
#endif

// ===[ datesplit: the room-scene seam tail ]===
#if defined(ENABLE_WAD16) && defined(__3DS__)
// The room-scene sentinel is outside the encounter seam table. Dates lift their
// entire box; the other room scenes have no lift. Keep every other group's seam.
// The original seam's out-of-range tail calls here without growing its slot.
__attribute__((noinline, section(".text_datesplit")))
int32_t CtrDatesplit_seamOutside(int32_t group) {
    return group == BS_ROOM_SCENE ? 0 : BS_C_SEAM;
}
#endif

// (the part run) The table the split's routed draws call (BS_IN) while its outer table is the
// renderer's, else nullptr: ctr_renderer.c's wrapper of the border script (UNDERTALE Old) stands in that table's
// drawSpritePart for one call of the script. This wrapper is appended in its own late section.
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_TARGET_O3DS) && defined(CTRPORT_AOT)
RendererVtable* CtrBattlesplit_innerOf(const Renderer* renderer);
__attribute__((noinline, noipa, section(".text_firebreak"))) RendererVtable* CtrBattlesplit_innerOf(const Renderer* renderer) {
    const Bs* bs = bsState.bs;
    return bs != nullptr && BS_FRONT_IS(renderer, &bs->outer) ? bs->inner : nullptr;
}
#endif

// (fine runs and bstall's strip; late text's .text_fbrtall) Whether bstall's strip is
// on this frame, for ctr_fbrtall.c's run wrappers, which then ask CtrBattlesplit_tallKeeps of each draw. The
// layer and move tests are the route's, set for each draw as it goes the full way, so the wrappers leave them out (they
// hand back every draw the strip could keep).
#ifdef ENABLE_WAD16
#if defined(UTK_PLAIN_RUNS) && defined(__3DS__) && defined(CTRPORT_TARGET_O3DS) && (!defined(ASG_FORCE_SPLIT) || ASG_FORCE_SPLIT == 0)
bool CtrBattlesplit_stripOn(void);
__attribute__((noinline, noipa, optimize("Os"), section(".text_fbrtall"))) bool CtrBattlesplit_stripOn(void) {
    const Bs* bs = bsState.bs;
    if (bs == nullptr || (bs->group != BS_G47 && bs->group != BS_TALL_G100)) return false;
    const Bs47* s = (const Bs47*) (const void*) &bs->top14[BS47_AT];
    return s->on != 0;
}
#endif
#endif

// ===[ tallq: the tall space's short way for a plain arena sprite (Asgore, group 100) ]===
// In a tall frame (bstall, above) hideY is always below the view's top, so asgsmart's fast path sends every bottom
// draw the full way: bsDrawSprite's place, bsRouteAt11f, bsRouteAtEx, bsRouteAtR, bsTallRoute, bs47Route,
// bsRouteAt56, bsRouteAt and the arena's move, about 1,200 instructions a sprite over eight late sections before the
// renderer's own draw (Azahar, one Asgore battle frame: 369 sprite draws, 444,000 of the frame's 1,405,625
// Draw instructions). For Asgore's arena sprites the whole chain ends the same way each time: the layer stays the
// arena's, the draw is a moved one, no guard runs, and the place it computed is read by nobody.
// bsTallNext is that draw written out. It stands in Bs47's next for a group 100 tall frame. A draw takes it when all of this holds, and goes to the entry
// that was there (fast path, then the full path) before anything is written when a condition fails:
// - the arena layer is bound, the instance is in its Draw event, the detector is off, no Mettaton EX place;
// - its class is BOTTOM (bsWant's cache, or the table's; a BY_ROW object at or below the standard line, and not above
//   the band's line: bsRouteAtEx's Mettaton EX test reads that) with the lift's rows hidden (always, in a tall frame);
// - its object is not the HUD's (bsTallMoves decides those by the draw's place).
// Then the full way does exactly this and nothing else: bsWant's cache and SEEN writes; bsRouteAt11f passes it on (not
// BY_CALL); bsRouteAtEx passes it on; bsRouteAtR finds no slide and no ratings meter; bsTallRoute sets move 1, takes
// the guard off (so the place, its only reader gone, is dead), bs47Route is bsRouteAt56 for group 100, which is
// bsRouteAt, whose bsplitSwitch finds the layer already bound; bsTallRoute then notes the instance, the object and the
// move and calls the arena's move (CtrRenderer_bs47Shift, called here with the same value); bsRouteAt11f's guard test
// fails (the cached want is not BOTH); the inner table draws it once. bsClearLayerTq stands in bsClearLayerFl's call
// in drawViews (a same-size edit): it, then this frame's entry. Presentation only; nothing the game reads changes.
#ifdef ENABLE_WAD16 // UNDERTALE only
#ifdef __3DS__
#define BS_CODETQ __attribute__((noinline, noipa, section(".text_tallq")))
// The arena's move by an assembler name: no new call edge in this file (as asgsmart's bsDrawSpriteFullQ), so the
// order of the old functions stays; noipa, so the call is an ordinary one. tallq v2 (L5) binds it to
// CtrBattlesplit_tallApplySame (this file's end): bsTallApply's move with ctr_renderer.c's no-change test first.
void bsTallApplyTq(Renderer* renderer, Bs* bs, Bs47* s, int32_t layer) __asm__("CtrBattlesplit_tallApplySame");

// In place of bsClearLayerFl in drawViews: it, then, for a group 100 tall frame whose strip entry passes on to
// asgsmart's fast path (the only entry bsTallNext hands back to), bsTallNext in its place. bsTallClear writes next
// again every tall frame (bsInstall starts each frame's table over), so a frame this does not take runs as before.
#endif
#endif

// tallq v2 (a comparator in its narrow form). bsTallNext's move (bsTallApply for a
// moved BOTTOM draw, called by this assembler name) with the shift's no-change test first: CtrRenderer_bs47Same is
// true exactly when CtrRenderer_bs47Shift would return at once without a write, so the shift runs only when it would
// do something. Its own late section (.text_tallq2), after tallq v1's code, at the file's end; v1's bsTallNext is
// byte for byte as it was but for the call's target.
#ifdef ENABLE_WAD16 // UNDERTALE only
#ifdef __3DS__
bool CtrRenderer_bs47Same(Renderer* renderer, float dy, const float* keep);
extern __typeof__(CtrRenderer_bs47Same) CtrRenderer_g100Same;
void CtrBattlesplit_tallApplySame(Renderer* renderer, Bs* bs, Bs47* s, int32_t layer);
__attribute__((noinline, noipa, section(".text_tallq2"))) void CtrBattlesplit_tallApplySame(Renderer* renderer, Bs* bs, Bs47* s,
                                                                                             int32_t layer) {
    (void) layer; // bsTallNext's only call passes BS_BOTTOM, with s->move 1
    // bsTallApply's dy, bit for bit. -ffast-math compiles bsTallApply's -(viewBottom - viewTop) * ((float) lift /
    // 240.0f) as ((viewTop - viewBottom) * lift) * (1/240); the same source elsewhere can come out as
    // (viewTop - viewBottom) * (lift * (1/240)), which can differ in the last bit. So the same steps, the product held
    // in a register before the last multiply so it cannot be regrouped.
    float dy = (bs->viewTop - bs->viewBottom) * (float) s->lift;
    __asm__("" : "+t"(dy));
    dy *= 1.0f / 240.0f;
    if (!CtrRenderer_g100Same(renderer, dy, s->keep)) CtrRenderer_g100Shift(renderer, dy, s->keep);
}
#endif
#endif

// ===[ L2: a fine run's moved arena draws stay in the run in a tall frame ]===
// In a tall frame (bstall, above) the split's run test (bsRunLeaves11f) sends back every later draw of a run that
// reaches the rows above hideY, and v9's wrappers (ctr_fbrtall.c) every draw bstall's strip keeps, so the runner draws
// that one the full way and ends the object's runs for the frame (Asgore's flames: about 1 of 9 gathered draws drawn).
// For a run whose object is a moved arena draw, the full way does the same for every draw (tallq's note,
// above: the layer stays the arena's, the move is 1, no guard runs, the clamped place is read by nobody): bsTallRoute
// calls bsTallApply with the same values, and the inner table draws it once. So ctr_fbrtall.c's run entries (in front
// of the split's run wrappers) ask CtrBattlesplit_runMoves; when it says yes they draw the whole batch in the run and
// keep, after it and in its order, each drawn draw the strip keeps (CtrBattlesplit_tallKeeps, then
// CtrBattlesplit_tallRecord). Presentation only; nothing the game reads changes. In late text's own .text_fbrl2.
#ifdef ENABLE_WAD16
#if defined(UTK_PLAIN_RUNS) && defined(__3DS__) && defined(CTRPORT_TARGET_O3DS) && (!defined(ASG_FORCE_SPLIT) || ASG_FORCE_SPLIT == 0)
bool CtrBattlesplit_runMoves(Renderer* renderer);
void CtrBattlesplit_tallRecord(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                               float yscale, float angleDeg, uint32_t color, float alpha);

// Whether the run in progress (its first draw went the full way and set the route's state) is a moved arena draw of a
// group 47 or 100 tall frame, as bsTallNext admits a draw: the split frame's room draws with the outer table in front
// (bsRunWatch11f's test), the arena layer bound, the move 1 for the run's own instance and object, no detector, an
// object outside the HUD (bsTallMoves decides those by the draw's place) whose class is BOTTOM with the lift's rows
// hidden. Then the arena's move again, by bsTallApply itself with the same values (a no-op when
// the projection is still moved: CtrRenderer_bs47Shift), so the run's draws have the move every full-way draw gets.
__attribute__((noinline, noipa, optimize("Os"), section(".text_fbrl2"))) bool CtrBattlesplit_runMoves(Renderer* renderer) {
    Bs* bs = bsState.bs;
    if (!bsState.armed || bs == nullptr || renderer == nullptr || renderer != bs->renderer || !BS_FRONT_IS(renderer, &bs->outer)) return false;
    if (bs->layout != CTR_BATTLE_LAYOUT_A || bs->count != BS_F_OBJECTS || (bs->group != BS_G47 && bs->group != BS_TALL_G100)) return false;
    Bs47* s = (Bs47*) (void*) &bs->top14[BS47_AT];
    if (!s->on || s->move != 1 || bs->layer != BS_BOTTOM || bs->probe) return false;
    int32_t object = bs->lastObject;
    if (0 > object || bs->count <= (uint32_t) object || s->object != object || s->inst != bs->lastInst) return false;
    if (object == BS47_CONTROLLER || object == BS47_HPLABEL || object == BS47_SOUL || (BS47_FIGHTBT <= object && BS47_SPAREBT >= object) ||
        (BS_TALL_PART <= object && BS_TALL_SHATTER >= object))
        return false;
    if ((bs->cls[object] & BS_CLASS) != BS_BOTTOM || !(bs->hideY > bs->viewTop)) return false;
    bsTallApplyTq(renderer, bs, s, BS_BOTTOM);
    return true;
}

static const char bsLogTall[] UT_COLD_RODATA(bstall) =
    "battlesplit: room %d frame %d: more than %d draws for the top screen's strip, the rest not shown there (once a battle)\n";

// Keeps a draw the run drew for the strip.
__attribute__((noinline, noipa, optimize("Os"), section(".text_fbrl2"))) void CtrBattlesplit_tallRecord(
    Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale, float angleDeg,
    uint32_t color, float alpha) {
    Bs* bs = bsState.bs;
    Bs47* s = (Bs47*) (void*) &bs->top14[BS47_AT];
    if (s->talls >= BS_TALLS) {
        if (bs->tallFull) return;
        bs->tallFull = 1;
        logInfo(bsLogTall, (int) bs->room, renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1, BS_TALLS);
        return;
    }
    bsRow0SaveSprite(bs, s, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}
#endif
#endif

// ===[ asgtrident (UT): battlesplit17's cut moved with the lift in a tall frame ]===
// To match PC, the cut row moves by the lift in a tall frame. Without that:
// (a) after the blue/orange swipe the crescent covered the box on the bottom screen only from bottom row 125 down, the
// upper box and the SOUL bare, where PC covers the whole box; (b) in the MERCY button's break the trident showed on
// the bottom screen only from row 125 down. Both are automatic straddles (bsRouteAt11f's first branch: by_call draws
// that start above the band and reach below it), drawn on both layers with the arena copy cut by battlesplit17 at
// bsCut17's row: the lowest of the standard band, the encounter's band and the box top (room row 125 in both). That
// row is a half-view row; in a tall frame (bstall: groups 47 and 100) a moved draw's arena copy is up L rows
// (bsTallApply), so the scissor at layer row 125 cut it at room row 125 + L, inside the box. Here the cut is that row
// less L: the copy is kept from the same room row down as without a lift, the rows above it the top screen's (one copy
// each side of the cut, as battlesplit17 intends).
// bsTallApply's one shift call comes here, in every tall-frame layer switch and route, after the switch itself
// (bsTallLayer: bs47Layer first) and before battlesplit17's wrapper reads its note (__wrap_CtrRenderer_bsLayer calls
// bsRLayer, then reads spare14[0]). A note (spare14[0] 1, bsBoth17's) is pending only between bsBoth17 and its
// BS_AGAIN switch to the arena layer, which is this call. With the copy moved (dy < 0) the moved cut goes on here and
// the note stays: the wrapper's own cut then finds a cut on (CtrRenderer_bsClip17 keeps the first one) and marks it
// (2), so the switch back takes it off as before. A moved cut at or above the bottom screen's first row takes the note
// (the copy whole, nothing to take off). A copy that is not moved (dy 0: the HUD's objects, a lift of 0; or a move the
// renderer declined, CtrRenderer_bs47Shift's keep[16] 0) keeps the wrapper's cut. bsCut17 (a static in battlesplit's AAC tenant) and bsLive are written out (a call to either would be
// a new call-graph edge). No state of its own. Presentation only: no instance moves, nothing the game reads changes;
// outside a tall frame bsTallApply is never called.
#ifdef ENABLE_WAD16 // UNDERTALE only
#ifdef __3DS__
void CtrBattlesplit_tallCutMoved(Renderer* renderer, float dy, float* keep);
__attribute__((noinline, noipa, section(".text_asgtrident"))) void CtrBattlesplit_tallCutMoved(Renderer* renderer, float dy, float* keep) {
    CtrRenderer_g100Shift(renderer, dy, keep);
    Bs* bs = bsState.bs;
    // the move the renderer made (keep[16], Bs47Keep's dy), not the one asked for: it declines one (keep[16] 0) when the
    // arena target is bound without the game's projection, and then the wrapper's own cut stays
    if (bs == nullptr || bs->spare14[0] != 1 || !(0.0f > keep[16])) return;
    // bsCut17's row, written out
    int32_t cut = BS_BAND_STANDARD;
    if (cut > bs->place.bandRows) cut = bs->place.bandRows;
    float perPx = (bs->viewBottom - bs->viewTop) / 240.0f;
    Runner* runner = renderer->runner;
    int32_t o = bsState.border[1];
    if (0.0f < perPx && runner != nullptr && 0 <= o && runner->instancesByObject != nullptr) {
        Instance** list = runner->instancesByObject[o];
        for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
            if (list[j]->destroyed) continue;
            int32_t top = (int32_t) floorf((list[j]->y - bs->viewTop) / perPx);
            if (top < cut) cut = top; // bsCut17's bound (written so other tests' anchors stay single)
            break;
        }
    }
    if (0 > cut) cut = 0;
    const Bs47* s = (const Bs47*) (const void*) &bs->top14[BS47_AT];
    cut -= s->lift;
    if (0 >= cut) {
        bs->spare14[0] = 0;
        return;
    }
    CtrRenderer_bsClip17(renderer, cut);
}
#endif
#endif

// ===[ asgsmash (UT): the MERCY smash's trident on Split's longer path ]===
// In Split the MERCY smash stays on the top screen with Asgore centred there,
// and the trident is thrown all the way down to the MERCY button on the bottom screen: a longer path than PC's, which
// it covers in the game's own frames (draw-only: no audio delay, no timing change; the hit, the button's break and the
// sound stay on the game's frames). The final intro's controller (its con 19) sets the thrown trident's vspeed to
// 100 at its rest in Asgore's hand (room y BS_SM_REST); it falls 100 room px a frame, each frame leaving an
// afterimage object of its sprite where it is, and the frame after the PC pose (room y BS_SM_POSE: the head just above
// the button) it meets the button (the breakable MERCY button's collision: the break, then con 40).
// The drawn place: a stacked row u (the top screen's rows 0..239, the hinge's H rows, the bottom screen's rows), one
// straight line through the game's own positions: u = topDy + g at the rest (as drawn now, in Asgore's hand), and
// u = 240 + H + g at the pose (the PC pose on the bottom screen, beside the button, which is not lifted), g a draw's
// PC row; past the pose (the hit, the fall on) u = 240 + H + g, so the bottom screen shows PC's frames from the pose
// on; the whole sprite moved with it (not stretched). A draw at u goes on the top layer at top row u (the band
// shows rows topDy.. topDy + band - 1, the margin the rows above it) and on the arena layer at bottom row
// u - 240 - H (a moved draw: up L rows; bstall's strip shows it in the top screen's rows below the band, at
// 240 + H + y - L, the same u), each layer showing its part. In a group 100 tall frame (layout A) whose trident falls
// at the throw's speed, bsClearLayerSm puts bsSmashSprite in front of the flash's entry for that frame
// (bsFl.sprite: bsClearLayerFl writes it again every frame, from the entry bsTallClear just wrote, and puts bsFlSprite
// in the table in front of it); it passes every draw on unchanged but the trident's and its afterimages'
// (the sprite's) below the rest, which it draws twice, the object's class TOP then BOTTOM for the
// one draw each (the class and the class cache as they were after). Presentation only: no instance moves, nothing the
// game reads changes.
#ifdef ENABLE_WAD16 // UNDERTALE only
#ifdef __3DS__
#define BS_CODESM __attribute__((noinline, noipa, no_reorder, section(".text_asgsmash")))
#define BS_SM_SPEAR 482   // the thrown trident's object
#define BS_SM_TRAIL 109   // the afterimage object
#define BS_SM_SPRITE 641  // the trident's sprite
#define BS_SM_FAST 50.0f  // the throw's vspeed is 100; the drift before it under 3
// The rest and the pose, read on Azahar (a logging test build, bf_asgintro, Old): y -147.6 to frame 1859, then -47.6,
// 52.4 (frame 1861, PC's pc-trident-1861: the head just above the button), 152.4 (1862: the button broken); H 82,
// L 40, topDy 53. The afterimage left at the rest is at the rest's y, so it stays as drawn now.
#define BS_SM_REST -147.6f // room y of the trident's rest in Asgore's hand (con 19)
#define BS_SM_POSE 52.4f   // room y two frames on: the PC pose, the frame before the hit
// The game never destroys the thrown trident: it falls on at the throw's speed to the fight's end (bf_asgintro: frame
// 3009, y 114,756), so with the entry in, every sprite draw of every group 100 frame went through bsSmashSprite and
// the off-screen trident was drawn twice (measured on an Old console: 0.17 ms of CPU a frame more). The entry
// goes in only while the trident is above the view's bottom + BS_SM_PAST (room px; the game's own trident untouched).
// Below that nothing it could draw reaches a screen: the sprite (641: 240x62, origin 60,31, UT 1.08) at scale 2
// reaches at most 2 * sqrt(180^2 + 31^2) < 366 room px from its origin at any angle; at view row g (perPx room px a
// row) its draws land on canvas rows g (as drawn now), g + L (the arena layer's) and 240 + H + g - topDy (the top
// layer's, topDy <= 240), all >= g, and a canvas row shows at screen row r - L or more (lift L <= 240), less a shake
// under 240 / perPx rows; g > 240 + 2048 / perPx, so its top row is past 240 + (2048 - 366 - 240) / perPx - L
// >= 240 for perPx <= 6 (this view: 2), whatever the hinge.
#define BS_SM_PAST 2048.0f



// In place of bsTallPresent in bsRPresent (a same-size edit): it, in a tall frame with strip records, with the strip's
// room rows taken in the camera the present draws under. bstall's strip (its clear, the cover notes, the records) is
// placed in room px from bs->viewTop, but the present comes after the engine's GUI pass, whose camera (viewY 0, the
// GUI's size) is the one bound: in a shaken frame (the MERCY smash's hit: viewTop 6 at frames 1863 and 1864) the whole
// strip landed viewTop / perPx rows low, and the band's last rows above it kept what the frame drew there (bf_asgintro:
// top rows 187-189 white, the arena's). So bsTallPresent
// runs with the view and the records moved by the bound camera's top less the view's (a camera of the view's height,
// unrotated; else as before), which puts them where the game drew them; the view and the records' own y values (saved,
// exact) go back after: a game frame keeps its records until bsTallClear and can be presented again without one (a
// pause, the pacer re-presenting, a refused present), so each present starts from the game's values. The
// renderer's present never reads the view. Tall state: bsTallOf's test, written out (a call would be a new call edge
// into bstall). Other frames: bsTallPresent as before.
#endif
#endif


#if defined(ENABLE_WAD16) && defined(__3DS__)
#define G45_CODE __attribute__((noinline, noipa, section(".text_g45ghost")))

#endif
// (retiredel: asggoodbye, bsGoodbyeAlive/Check/End, its names, ids and log, and bsTouchRoomGoodbye, went with bsAlive16)

// ===[ bsseam: compose each arena draw at one lift, before the stationary HUD ]===
// The source-row cut cannot distinguish a leg from the HUD behind it. Keep the existing route and draw order,
// move the complete arena contribution before rasterization, and present the composed bottom in one piece.
// The projection move is outside the slide's: take it back before any route/layer operation, let that operation
// finish (including nested layer changes), then apply it once. No game coordinates, events or random calls change.
// State follows Bs in its allocation, leaving Bs and every existing member at their old offsets. 0x2080 is an ARM
// immediate, so the larger calloc keeps bsMake's instruction count. No new late data or BSS.
// Keep the caller's bounds from escaping through bsSRouteB into noipa bsSMoves: a local copy preserves the old
// drawing wrappers' tail calls. The flash input's no_reorder and Rect-before-Sprite source order retain S4c's
// linked order; the new call graph otherwise exchanges its Clear/Present and drawViews/chainBeginFrame pairs.
#ifdef ENABLE_WAD16
#ifdef __3DS__
#define BS_CODES __attribute__((noinline, noipa, optimize("Os"), section(".text_bsseam")))
typedef struct {
    float keep[17];
    Instance* inst;
    int32_t object;
    int16_t lift;
    uint8_t move, depth;
} BsS;
_Static_assert(sizeof(Bs) + sizeof(BsS) <= 0x2080, "bsseam state must fit the battle's allocation");



// The common HUD objects also draw inside the box: classify those contributions by their original draw row.
// Other arena sprites move in full, even if their entire draw is below the old seam. A full-view overlay stays
// over both the arena and the HUD in its original order. Unknown bounds never classify an overlay as full-view.
static BS_CODES uint8_t bsSMoves(Bs* bs, int32_t want, const float* r) {
    if ((want & BS_CLASS) == BS_COVER) return 0;
    bool known = r != nullptr && r[2] >= r[0];
    if (known && r[0] <= bs->viewLeft && r[1] <= bs->viewTop && r[2] >= bs->viewRight && r[3] >= bs->viewBottom) return 0;
    int32_t o = bs->lastObject;
    if (o == BS47_CONTROLLER || o == BS47_HPLABEL || o == BS47_SOUL || o == 364 || o == 448 ||
        (o >= BS47_FIGHTBT && o <= BS47_SPAREBT)) {
        float seam = bs->viewTop + (bs->viewBottom - bs->viewTop) * ((float) BS_C_SEAM / 240.0f);
        return known && r[1] < seam;
    }
    return 1;
}

static BS_CODES void bsSApply(Renderer* renderer, Bs* bs, BsS* s) {
    if (s->depth != 0) return;
    float dy = bs->layer == BS_BOTTOM && s->move ? -(bs->viewBottom - bs->viewTop) * ((float) s->lift / 240.0f) : 0.0f;
    CtrRenderer_bs47Shift(renderer, dy, s->keep);
}

// The band cut belongs to the arena contribution too. Its old source row would clip a moved copy away
// (the purple pour is one such copy). Zero means no band cut; the renderer keeps the game's own scissor.
static BS_CODES void bsSClip(Renderer* renderer, int32_t row) {
    Bs* bs = bsState.bs;
    if (bs != nullptr && bs->seamActive) {
        const BsS* s = (const BsS*) (const void*) (bs + 1);
        if (s->move) {
            row -= s->lift;
            if (row < 0) row = 0;
        }
    }
    bsRClip17_0(renderer, row);
}



static BS_CODES void bsSLayer(Renderer* renderer, int32_t layer) {
    Bs* bs = bsState.bs;
    if (bs == nullptr || !bs->seamActive) {
        bsTallLayer(renderer, layer);
        return;
    }
    BsS* s = (BsS*) (void*) (bs + 1);
    CtrRenderer_bs47Shift(renderer, 0.0f, s->keep);
    bsTallLayer(renderer, layer);
    if (s->inst != bs->lastInst || s->object != bs->lastObject) {
        s->inst = bs->lastInst;
        s->object = bs->lastObject;
        s->move = bsSMoves(bs, bs->lastWant, nullptr);
    }
    // bsplitSwitch writes bs->layer after this callback; apply against the layer being bound now.
    int32_t was = bs->layer;
    bs->layer = layer;
    bsSApply(renderer, bs, s);
    bs->layer = was;
}

#endif
#endif

// ===[ asgfloor: a floor entry's draws keep their PC rows in a tall frame ]===
// Without it (Asgore, group 100): a black strip behind the HP line and the buttons where PC's purple
// floor glow goes on to the screen's last row, and the embers rising from that strip's top line instead of from the
// screen's foot. Cause: the glow is anchored to the room's bottom edge and grows up from it (nothing of it exists below
// the edge), and the embers are born a few rows past the same edge; both were ordinary arena draws, so bstall moved
// them up L rows with the box: the room's edge on bottom row 240 - L, the rows below it past the edge, empty, and the
// floor 12 rows up or down with every change of L between the menu and an attack. (Showing PC's rows again in the
// strip under the moved copy is no cure: one rising ramp twice, L rows apart, so its value falls where the two
// meet. No second copy can be continuous; tools/analysis/test_asgfloor.py holds the check and that control.) The
// floor is the screen's, as the HUD is. A floor entry's draws are not moved: they are drawn on the arena
// layer at their PC rows, behind the HUD's rows too, to the last row, one copy, the game's own; the box, the shots and
// the SOUL move as before.
// The engine's form: a scene entry of class "floor" or "floor_by_row" (tools/layout/build_scenes.py: class bottom or
// by_row with CTR_LAYOUT_ENTRY_FLOOR in the entry's flags; group 100's glow, and its embers by row, today), read where a
// tall frame moves a draw:
// - bsTallApply's shift (every tall-frame route and layer switch; its assembler name) comes to
//   CtrBattlesplit_floorShift: when the draw the move is for is a floor object's, the tall state's move is 0 (so
//   CtrBattlesplit_runMoves says no: a draw that is not moved has no rows on the top screen's strip) and the shift asked for is none; then asgtrident's CtrBattlesplit_tallCutMoved as before.
// - tallq's short way (bsTallNext's one call) came to CtrBattlesplit_floorApplySame; bsTallNext went with the legacy
//   route (retiredel) and that front with it. The fine-run move that stays (bsTallApplyTq, CtrBattlesplit_tallApplySame)
//   takes no floor test, as before.
// Whether an object is a floor entry's is kept in its class byte, in two bits no reader of a class byte asks at run
// time (each masks it with BS_CLASS or asks one of BS_SEEN and BS_HIT; every write but a battle's build keeps the other
// bits): BS_FLOOR_ASKED once the battle's scene has been asked about the object (bsFloorAsk: the scene's row, then
// its few entries; once for an object in a battle, the class bytes being the battle's), and BS_FLOOR when an entry
// says so. So a draw costs one more test of a byte the route has just read (on the short way BS_FLOOR_NONE, in a
// front with no frame of its own), and a frame nothing.
// Old code decides everything else as for a moved arena draw (the arena layer, no guard: nothing of the floor is
// hidden, the present shows that layer whole). A floor object's fine run (UNDERTALE Old) is not asked for by group
// 100: the embers differ in scale and alpha, so none forms; one that did would go by the split's own run test (drawn
// right, by the longer way).
// A floor entry is of its class everywhere else (other layouts, a frame that is not tall), drawn as the class says.
// A by-row floor entry (the embers: PC draws them from the floor up past the opponent) is by_row to every old
// reader, so the instance's row chooses the screen as usual: above the standard line the draw is the top
// layer's, in the band at its PC place (the full way; nothing moves a top draw); at or below it the arena layer's,
// and only there is the move taken away. Each ember is drawn once, on one screen. (Class bottom alone would leave the
// embers above the line on the bottom screen, behind the box drawn higher: PC's embers beside the opponent were
// gone.)
// Children of a floor object are not floor objects (an entry's own object only). Presentation only: no instance
// moves, nothing the game reads changes. Same-size edits: two calls' targets (bsTallApply's shift, bsTallNext's
// move), both by assembler names, so no old function has a new callee in this file and none is emitted elsewhere.
// No memory of its own.
#ifdef ENABLE_WAD16 // UNDERTALE only
#ifdef __3DS__
#define BS_CODEFR __attribute__((noinline, noipa, section(".text_asgfloor")))
#define BS_FLOOR 0x20       // in a class byte at run time (BS_HAZARD's bit while the classes are built): a floor entry's object
#define BS_FLOOR_ASKED 0x10 // in a class byte at run time (BS_LEDGER's bit while they are built): its scene has been asked
// Whether class byte c is a floor entry's whose class is still one a floor entry has (bottom or by_row).
#define BS_FLOOR_IS(c) (((c) & BS_FLOOR) != 0 && (((c) & BS_CLASS) == BS_BOTTOM || ((c) & BS_CLASS) == BS_BY_ROW))
// Whether the object of class byte c (bs->cls[o], o inside the class bytes) is a floor entry's, of such a class still.
#define BS_FLOOR_OF(bs, o, c) (((c) & BS_FLOOR_ASKED) == 0 ? bsFloorAsk(bs, o) : BS_FLOOR_IS(c))
void CtrBattlesplit_floorShift(Renderer* renderer, float dy, float* keep);
// (retiredel: CtrBattlesplit_floorApplySame's declaration and BS_FLOOR_NONE went with the short way's floor front)

// The first time an object is asked about in a battle: the scene's entries say, and its class byte keeps the answer.
// The scene is the one the battle's classes were built from (bsSceneS3's lookup, written out).
static BS_CODEFR bool bsFloorAsk(Bs* bs, int32_t o) {
    uint8_t c = (uint8_t) (bs->cls[o] | BS_FLOOR_ASKED);
    const CtrLayoutScene* scene = nullptr;
    if (0 <= bsState.battleRoom) scene = CtrLayout_scene(bsState.namesFor, bsState.battleRoom, (int32_t) bs->group);
    if (scene != nullptr && BS_MODE_LAST >= scene->mode) {
        const CtrLayoutEntry* e = CtrLayout_entries(scene);
        for (uint32_t k = 0; scene->count > k; k++) {
            if ((int32_t) e[k].object == o && (e[k].flags & CTR_LAYOUT_ENTRY_FLOOR) != 0) c |= BS_FLOOR;
        }
    }
    bs->cls[o] = c;
    return BS_FLOOR_IS(c);
}

BS_CODEFR void CtrBattlesplit_floorShift(Renderer* renderer, float dy, float* keep) {
    Bs* bs = bsState.bs;
    if (bs != nullptr) {
        // the tall state (bsTallApply's s; keep is its keep): the move, and the draw it is for
        Bs47* s = (Bs47*) (void*) &bs->top14[BS47_AT];
        int32_t o = s->object;
        if (s->move && 0 <= o && bs->count > (uint32_t) o) {
            uint8_t c = bs->cls[o];
            if (BS_FLOOR_OF(bs, o, c)) {
                s->move = 0;
                dy = 0.0f;
            }
        }
    }
    CtrBattlesplit_tallCutMoved(renderer, dy, keep);
}

// (retiredel: bsFloorApplyAsk and CtrBattlesplit_floorApplySame went with bsTallNext, their only caller)
#ifdef CTRPORT_M0B
#include "../diag/ctr_m0b.inc"
#endif
#endif
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
#define BS_ROW0_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_row0hazards")))

// (retiredel: CtrRenderer_row0Begin/End's declarations went with ctr_renderer.c's row-zero hazards)


void CtrBattlesplit_row0SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                                    float xscale, float yscale, float angle, uint32_t color, float alpha);
BS_ROW0_CODE void CtrBattlesplit_row0SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                                                float xscale, float yscale, float angle, uint32_t color, float alpha) {
    // Invalid texture indices have no sprite to replay. In particular, -1
    // must never be recorded as the clip tag for texture item zero.
    if (tpag < 0) return;
    BsTop14* draw = &bs->tall[tall->talls++];
    bool clip = bs->group == BS_TALL_G100 && tall->object >= 0 && tall->object == bs->row0Owners[0] - 1;
    draw->tpagIndex = clip ? ~tpag : tpag;
    draw->x = x;
    draw->y = y;
    draw->originX = originX;
    draw->originY = originY;
    draw->xscale = xscale;
    draw->yscale = yscale;
    draw->angleDeg = angle;
    draw->alpha = alpha;
    draw->color = color;
    draw->high = (float) bsFl.notes.n; // Preserve the order of sprites and cover notes at present.
}

// (retiredel: CtrBattlesplit_row0TallSprite and row0TallStrip went with the legacy tall strip's present)


#undef BS_ROW0_CODE
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
__attribute__((noipa, section(".text_splitall_undyne_corner")))
bool CtrBattlesplit_g100Corner(void) {
    const Bs* bs = bsState.bs;
    return bsState.armed && bs != nullptr && bs->layout == CTR_BATTLE_LAYOUT_A &&
           (bs->group == BS_TALL_G100 || bs->group == BS_G47);
}
#endif

// ===[ Mid-fight Options: the rendered layout and Original screen ownership ]===
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_menu.h"
__attribute__((noinline, noipa, optimize("Os"), section(".text_midboxrefusal")))
void CtrBattlesplit_refuseLayout(int32_t fallback) {
    CtrBattlesplit_setSetting(fallback);
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase || !fight->ready) return;
    // A failed allocation tried the running layout. Leave a different pending choice for exit.
    if (!(fight->pending & MF_LAYOUT)) fight->render.layout = bsState.menu;
    else if (fight->render.layout == bsState.menu) fight->pending &= ~MF_LAYOUT;
}
__attribute__((noinline, section(".text_midfight")))
void CtrMidfight_splitSettings(CtrFightOptions* m, bool capture) {
    int8_t old = bsState.menu;
    if (!capture) bsState.menu = m->render.layout;
    m->render.layout = old;
}
// quickband14: the quick fight's move below (bsQuickFrame, at its fight's first frame start) hands the Bottom to the
// whole ordinary game. The composed entry's maps stay published (CtrM0b_touchShown: the stylus and the game over screen
// read them) until that game's first present, but no Split frame begins under the move: room_fastbattle has no split
// scene, and the quick entry and the composer's door both refuse the game below.
__attribute__((noinline, section(".text_midfight")))
bool CtrMidfight_splitShown(void) {
#ifdef CTRPORT_M0B
    if (CtrM0b_touchShown() && bsState.quick == 0) return true;
#endif
    return bsState.shown;
}

// Apply the chosen Game screen to the held whole picture.
__attribute__((noinline, section(".text_midfight")))
void CtrMidfight_moveOriginal(Renderer* renderer, uint8_t game) {
    Runner* runner = renderer->runner;
    if (!runner || !runner->dataWin || runner->currentRoomIndex != bsState.lastRoom) return;
    CtrMidfight_finishScreen(game);
}
#endif


#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_magic.h"

#define BS_MAGIC_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_magicrow")))

extern __typeof__(CtrBattlesplit_row0SaveSprite) bsMagicSaveNext __asm__("CtrBattlesplit_row0SaveSprite");
// (retiredel: bsMagicStripNext went with CtrMagic_row0TallStrip)

void CtrMagic_row0SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                            float xscale, float yscale, float angle, uint32_t color, float alpha);
BS_MAGIC_CODE void CtrMagic_row0SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                                           float xscale, float yscale, float angle, uint32_t color, float alpha) {
    // The existing writer preserves the tag, including when it complements
    // the item for row-zero clipping. The replay table decodes it after clipping.
    int32_t tagged = CtrMagic_tagReplayItem(bs->renderer, tpag);
    bsMagicSaveNext(bs, tall, tagged, x, y, originX, originY, xscale, yscale, angle, color, alpha);
}

// (retiredel: BsMagicStrip, bsMagicStripSprite and CtrMagic_row0TallStrip went with the legacy tall strip)
#undef BS_MAGIC_CODE
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
// ===[ G47 projectile strip ink ]===
#define BS_G47_STRIP_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_undynebottom")))
// A positive non-item goes through the ordinary replay branch, outside G100's negative clip tags.
#define BS_TALL_NO_INK INT32_MAX

void bsG47SaveNext(Bs* bs, Bs47* tall, int32_t tpag, float x, float y, float originX, float originY,
                   float xscale, float yscale, float angle, uint32_t color, float alpha)
    __asm__("CtrMagic_row0SaveSprite");
// (retiredel: bsG47ReplayNext went with CtrBattlesplit_g47TallSprite)

static inline __attribute__((always_inline)) bool bsG47BottomOnly(const Bs* bs, int32_t tpag) {
    // Object and sprite IDs are shared by Steam and GOG UNDERTALE 1.08.
    enum { ARROW = 266, TURNING_ARROW = 267, RISING_SPEAR = 269, HOMING_SPEAR = 272,
           GENERIC_BULLET = 681, SIDE_SPEAR_SPRITE = 1538 };
    switch (bs->lastObject) {
        case ARROW:
        case TURNING_ARROW:
        case RISING_SPEAR:
        case HOMING_SPEAR:
            return true;
        case GENERIC_BULLET: {
            const DataWin* dw = bs->renderer->dataWin;
            if (dw == nullptr || SIDE_SPEAR_SPRITE >= dw->sprt.count) return false;
            const Sprite* side = &dw->sprt.sprites[SIDE_SPEAR_SPRITE];
            return side->textureCount == 1 && side->tpagIndices[0] == tpag;
        }
        default:
            return false;
    }
}

BS_G47_STRIP_CODE void CtrBattlesplit_g47SaveSprite(Bs* bs, Bs47* tall, int32_t tpag, float x, float y,
                                                  float originX, float originY, float xscale, float yscale,
                                                  float angle, uint32_t color, float alpha) {
    // The last record owns strip presentation even when it contributes no pixels. Preserve
    // the count and cover-note order so a projectile-only strip still clears, copies and stashes.
    // Classify the item before Magic can tag it, and install the sentinel after tagging.
    bool hide = bs->group == BS_G47 && tpag >= 0 && bsG47BottomOnly(bs, tpag);
    bsG47SaveNext(bs, tall, tpag, x, y, originX, originY, xscale, yscale, angle, color, alpha);
    if (hide) bs->tall[tall->talls - 1].tpagIndex = BS_TALL_NO_INK;
}

// (retiredel: CtrBattlesplit_g47TallSprite went with the legacy tall strip)
#undef BS_TALL_NO_INK
#undef BS_G47_STRIP_CODE
#endif

// origgate A0621 (credits, Original): a text line drawn in 2x pixels (ctr_renderer.c drawTextImpl's snapText 1) starts
// on the even pixel at or before the PC's first one, floor(s + 0.5), when its Draw is Original's; a Split Draw keeps
// the legacy start, gridDelta's. The centred credit names start at x.5, where the two differ by 2 px (ctr_textpc.inc).
// Only with the point sampling that shows the PC's own pixels (pick: grid.pick, no Smart average being emitted). The
// Draw is read at the line. A composed Split Draw: CtrM0b_views put the composer's own text entries on bs->outer only
// for a composed frame, and m0bDpViews put that table in front for the Draw (text it draws into a surface too); a
// refused or fallen-back Draw is taken back to the table below (BS_BACK), and a prepared-but-declined state never goes
// in front. An armed Split shop: CtrShopsplit_armedNow, answered by the word's owner for its recipe (z_shopsplit.c's
// bit, or ctr_shopcentre.inc's live ShopFrame split). Read, not kept: the next frame and any other route are Original.
// Here, not in ctr_renderer.c, whose static layout an added function there moves; its own late section.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_textpc.inc"
void CtrTextpc_lineDelta(Renderer* renderer, bool pick, float x, float y, float kx, float ox, float invKx, float ky,
                         float oy, float invKy, float* dx, float* dy);
__attribute__((noinline, noipa, section(".text_textpc"))) void CtrTextpc_lineDelta(Renderer* renderer, bool pick, float x,
        float y, float kx, float ox, float invKx, float ky, float oy, float invKy, float* dx, float* dy) {
    bool composed = bsComposedDraw(renderer);
    bool original = pick && textPcOriginalDraw(composed, CtrShopsplit_armedNow());
    *dx = -textLineExcess(kx * x + ox, original) * invKx;
    *dy = -textLineExcess(ky * y + oy, original) * invKy;
}

bool CtrRectpc_nativeApp(Renderer* renderer);
bool CtrRectpc_originalApp(Renderer* renderer);
__attribute__((noinline, noipa, section(".text_textpc"))) bool CtrRectpc_originalApp(Renderer* renderer) {
    return CtrRectpc_nativeApp(renderer) && !bsComposedDraw(renderer) && !CtrShopsplit_armedNow();
}

#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
const Renderer* ctrBsReplayDraw;
#endif
__attribute__((noinline, noipa, section(".text_g20orig"))) bool CtrBattlesplit_originalPageDraw(const Renderer* renderer) {
#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (ctrBsReplayDraw == renderer) return false;
#endif
    return !bsComposedDraw(renderer) && !CtrShopsplit_armedNow();
}
#endif

// A room-only battle can reuse the generic entry: first Flowey and the New Home stories.
// Live, exact native starters keep their own flashing Draw and flight timing. The source room takes the destination's
// room scene and the generic entry until the pending room change. Use the destination declaration's first lift from
// m0bArmsTut; the room's own Draw then puts the settled SOUL in that same arena. No game coordinates change.
#define BS_TUT_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_floweyentry")))
#define BS_TUT_RO __attribute__((aligned(4), section(".rodata_floweyentry_in_text")))
#define BS_TUT_BSS __attribute__((section(".bss_floweyentry,\"aw\",%nobits @")))
// The source room + 1 and its destination (0: none this room), and the lift its SOUL lands at there (m0bArmsTut).
static int16_t bsTut[2] BS_TUT_BSS;
static int16_t bsTutLift BS_TUT_BSS;
static inline __attribute__((always_inline)) bool bsTutIn(int32_t room) {
    return bsTut[0] != 0 && bsTut[0] == room + 1;
}

#ifdef CTRPORT_M0B
// quickcentre: the quick fights' source room + 1 when the latch is theirs (bsQuickEntryTo), else 0. Their room
// (room_fastbattle) has no split scene: the source room's entry takes this one, the standard place with no lift and no
// entries (CtrBattlesplit_entryTut then sets the entry's band and lift). Only the composer's latch sets it.
static int16_t bsTutQuick BS_TUT_BSS;
static const CtrLayoutScene bsTutQuickScene BS_TUT_RO = { CTR_LAYOUT_ANY, CTR_LAYOUT_ANY, 0, 0, 0, 0, 0,
                                                          CTR_LAYOUT_SCENE_SPLIT };
#endif

// bsRoomScene10 for bsGroup10 and bsRoomNow10: in the tutorial's source room, its destination's scene.
static BS_TUT_CODE const CtrLayoutScene* bsRoomSceneTut(DataWin* dw, int32_t room) {
#ifdef CTRPORT_M0B
    if (bsTutIn(room) && bsTutQuick == room + 1) return &bsTutQuickScene; // (latched with the every-room row alone)
#endif
    return bsRoomScene10(dw, bsTutIn(room) ? bsTut[1] : room);
}

#if defined(ENABLE_WAD16) && defined(__3DS__)
#ifdef CTRPORT_M0B // (the entry is armed by the composer's trial alone)
static const char bsTutNames[3][20] BS_TUT_RO = { "room_area1_2", "room_floweybattle", "obj_battlerflowey" };

static BS_TUT_CODE int32_t bsRoomNamedTut(DataWin* dw, const char* name) {
    for (uint32_t i = 0; dw->room.count > i; i++) {
        const char* n = dw->room.rooms[i].name;
        if (n != nullptr && strcmp(n, name) == 0) return (int32_t) i;
    }
    return -1;
}

// Verified 1.08 room IDs: three house rooms, four basement rooms and the final corridor.
// Only the exact story starter takes their proved entry (compose_pack.py's ENTRY_TRANSITIONS).
enum { BS_STORY_ROOM = 309 };
static const char bsStoryRoomName[] BS_TUT_RO = "room_storybattle";

static BS_TUT_CODE bool bsStoryStarter(const Instance* b, int32_t room) {
    return b != nullptr && b->objectIndex == BS_E_SOUL + 4 && b->active && !b->destroyed &&
           b->roomIndex == room && (b->alarm[2] >= 0 || b->alarm[3] >= 0);
}

static BS_TUT_CODE int32_t bsStoryRoomEntry(DataWin* dw, const Instance* b, int32_t room) {
    if (room < 220 || room > 230 || (room > 222 && room < 226) || !bsStoryStarter(b, room) || !bsEIs(dw, 4) ||
        dw->room.count <= BS_STORY_ROOM)
        return -1;
    const char* dest = dw->room.rooms[BS_STORY_ROOM].name;
    return dest != nullptr && strcmp(dest, bsStoryRoomName) == 0 ? BS_STORY_ROOM : -1;
}

// quickcentre: a quick fight's starter (obj_battlerquick, live in its
// room) takes the generic entry down to the Bottom when its fight shows there and the game is on Top now: 3DS mode with
// the stylus on and the Game screen Top (bsQuickFrame moves the game below at room_fastbattle's first frame). Its
// destination, else -1. The door keys the source room's generic entry (m0bEntryKeyTut); a room the pack does not list
// for it (compose_pack.py's ENTRY_TRANSITIONS) is refused there with its notice (COMPOSE_REFUSE_SOURCE 3), as an
// encounter's, and its flight stays on Top. The fight on the game's own screen takes no entry: its flight lands there
// (bsQuickLand).
static BS_TUT_CODE bool bsQuickStarter(const Instance* b, int32_t room) {
    return b != nullptr && b->objectIndex == BS_E_SOUL + 3 && b->active && !b->destroyed && b->roomIndex == room;
}

static BS_TUT_CODE int32_t bsQuickEntryTo(Runner* runner, const Instance* b, int32_t room) {
    DataWin* dw = runner->dataWin;
    if (!bsQuickStarter(b, room) || !bsEIs(dw, 3) || CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_A || !bsTouchOn() ||
        CtrScreens_game != 0 || CtrScreens_gameBelow() || CtrLayout_scene(dw, -1, -1) == nullptr)
        return -1;
    for (int32_t r = 0; dw->room.count > (uint32_t) r; r++)
        if (bsQuickNamed(runner, r, BS_QUICK_ROOM)) return r;
    return -1;
}

static BS_TUT_CODE bool bsTutLatch(Runner* runner, const Instance* b, int32_t room) {
    DataWin* dw = runner->dataWin;
    if (0 > b->alarm[2] && 0 > b->alarm[3]) return false;
    int32_t dest = bsQuickEntryTo(runner, b, room);
    bsTutQuick = (int16_t) (0 <= dest ? room + 1 : 0);
    if (0 > dest) {
        uint32_t o = (uint32_t) b->objectIndex;
        const char* name = o == BS_E_SOUL + 2 && dw->objt.count > o ? dw->objt.objects[o].name : nullptr;
        dest = name != nullptr && strcmp(name, bsTutNames[2]) == 0 && bsRoomNamedTut(dw, bsTutNames[0]) == room
             ? bsRoomNamedTut(dw, bsTutNames[1]) : bsStoryRoomEntry(dw, b, room);
        if (bsRoomScene10(dw, dest) == nullptr) return false;
    }
    bsTut[0] = (int16_t) (room + 1);
    bsTut[1] = (int16_t) dest;
    return true;
}
#endif

// chain18's entry (CtrBattlesplit_entryNap's call), around CtrBattlesplit_entryW1: before it, the tutorial's latch where
// W1 would test its own (the same room tests, and bsLatchE's ordinary latch: no battle latched, a layout that is not
// Original, last frame not a moved fight's); after it, the entry's Bs the chain made this frame for the destination's
// scene (W1 marks an encounter's alone) is an ordinary entry at the destination's lift.
BS_TUT_CODE void CtrBattlesplit_entryTut(Renderer* renderer) {
    BsState* st = &bsState;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    int32_t room = runner != nullptr ? runner->currentRoomIndex : -2;
    if (!bsTutIn(room)) bsTut[0] = 0; // (the source room's alone)
#ifdef CTRPORT_M0B
    DataWin* dw = runner != nullptr ? runner->dataWin : nullptr;
    if (bsTutIn(room) && bsTut[1] == BS_STORY_ROOM) {
        Instance* story = bsLive(runner, BS_E_SOUL + 4);
        if (!bsStoryStarter(story, room)) {
            bsTut[0] = 0;
            st->roomBattle = false;
        }
    }
    if (bsTutIn(room) && bsTutQuick == room + 1 && 0 > bsQuickEntryTo(runner, bsLive(runner, BS_E_SOUL + 1), room)) {
        bsTut[0] = 0; // (a quick starter gone before its room change, or its fight no longer below)
        st->roomBattle = false;
    }
    if (BS_DRAWVIEWS_WRAPPED && dw != nullptr && runner->renderer == renderer && st->namesFor == dw && 0 <= st->battleRoom &&
        room == st->lastRoom && room != st->battleRoom && !st->failed && !st->roomBattle &&
        CtrBattlesplit_layout18() != CTR_BATTLE_LAYOUT_ORIGINAL && bsEIs(dw, 0) && bsEIs(dw, 1)) {
        Instance* b = bsLive(runner, BS_E_SOUL + 1);
        if (b != nullptr && bsTutLatch(runner, b, room)) st->roomBattle = true;
    }
#endif
    CtrBattlesplit_entryW1(renderer);
    Bs* bs = st->bs;
    if (!bsTutIn(room) || bs == nullptr || bs->room != room || bs->frames != 0 || bs->spare14[1] != 0 ||
        bs->group != BS_ROOM_SCENE)
        return;
    bs->spare14[1] = 1;
    bs->count = 0;
    bs->place.bandRows = 240;
    bs->place.topDy = 0;
    bs->place.bottomDy = (int16_t) -bsTutLift;
}

#ifdef CTRPORT_M0B
// Success belongs to the source entry, not to the compositor's in-Draw state. A skipped present (including the
// pending room change, which has already switched the runner's room here) cannot publish a new picture.
static BS_TUT_CODE void bsQuickPresentedE(Renderer* renderer, bool skipped, bool whole, int32_t room, bool entry) {
    Bs* bs = bsState.bs;
    if (bs == nullptr || bs->renderer != renderer || bs->room + 1 != bsTutQuick || bs->group != BS_ROOM_SCENE ||
        bs->spare14[1] == 0 || skipped || renderer->runner->currentRoomIndex != bs->room)
        return;
    Instance* soul = whole && entry && room == bs->room ? bsLive(renderer->runner, BS_E_SOUL) : nullptr;
    bs->quickShown = soul != nullptr && soul->active && soul->roomIndex == room && soul->speed == 0.0f;
}

static BS_TUT_CODE bool bsQuickCrossedE(Bs* bs) {
    if (bs == nullptr) return false;
    bool shown = bs->quickShown && bs->room + 1 == bsTutQuick;
    bs->quickShown = false;
    return shown;
}
// m0bAdmit's entry key: Compose_entryKey's, and for the tutorial's Bs (its group the destination's room scene, the room
// alone, which is no entry's key) the generic entry of its source room, as Compose_entryKey does with no exact row.
static BS_TUT_CODE void m0bEntryKeyTut(const ComposeDeclaration* d, const ComposeSettings* s, ComposeIntervalKey* key) {
    Compose_entryKey(d, s, key);
    if (key->group < 0 && bsTutIn(key->room))
        key->group = (int32_t) (s->gamePanel == COMPOSE_PANEL_BOTTOM ? COMPOSE_PACK_ENTRY_BELOW : COMPOSE_PACK_ENTRY);
}
#ifdef M0B_TC_ID
// The quick laser fight's identity frames (Old's builds; ctr_neonx_m0b.inc nxIdAsk):
// the battle state a camera frame draws is R147's quick flight as the composer admitted it, and no other. The state
// this admission recorded (m->battle: its Bs and generation, m0bSplitGen), room 147's own state of the tutorial's group
// (BS_ROOM_SCENE), in the live quick latch (bsTutIn, and bsTutQuick: bsTutLatch sets it only for bsQuickEntryTo's
// destination, room_fastbattle; never Flowey's or a story's; CtrBattlesplit_entryTut drops the latch when the starter
// goes or its fight is no longer below), admitted composed by the generic entry's row on Top (m0bAdmit's key through
// m0bEntryKeyTut, which takes only an ordinary entry's Bs: not the stand-in, the battle room or a moved fight; not
// ENTRY_BELOW, not an exact row), the game on top now. (The ordinary entry's note, nxEntryNoteAdmit, never takes this
// group: its cull is not this fight's.) Inline: nxIdAsk alone calls it, in Neon-X's section.
// The room, as BS_STORY_ROOM: Hotland's first laser room's 1.08 index (room 147), the one source room
// of the quick fights (compose_pack.py's ENTRY_TRANSITIONS) whose identity frames were proved.
enum { BS_QUICK_ID_ROOM = 147 };
static inline __attribute__((always_inline)) bool bsQuickIdScope(const M0b* m, const Bs* bs) {
    return bs != nullptr && m->battle.split == bs && m->battle.gen == m0bSplitGen(bs) &&
           bs->room == BS_QUICK_ID_ROOM && bs->group == BS_ROOM_SCENE && bsTutIn(bs->room) && bsTutQuick == bs->room + 1 &&
           m->admission.route == COMPOSE_ROUTE_COMPOSED && m->admission.sceneGroup == COMPOSE_PACK_ENTRY &&
           m->frame.gamePanel == COMPOSE_PANEL_TOP;
}
#endif

static const char m0bTutWhy[6][52] BS_TUT_RO = { "", " (no memory for the trial)", " (no memory for the trial frame)",
                                                 " (no view for the trial frame)",
                                                 " (no lift on a frame of the destination's scene)", "unexpected" };

// bsEntryArmsE's trial: m0bBattleSplits', but for the tutorial's entry (group BS_ROOM_SCENE in its source room) the
// destination's own room scene, asked as m0bAdmit keys a room scene (the room alone, -1), never the battle room's or
// the game's battle group. Composed, the trial also gives the lift its SOUL lands at (bsTutLift): the scene's lift on a
// frame of the trial's interval with nothing sampled, which is the destination declaration's own lift before any box is
// there (its arena's lift probe's `missing`); without that frame the entry is not armed. No memory for that frame, or no
// view of the source room to give it, is no answer of the scene's: nothing is kept, and the next entry probe asks again
// (as for the trial's own block); a frame the composer refuses with both is the scene's answer and is kept.
// BS_ROOM_SCENE outside the tutorial's source room is a room's own scene (bsGroup10: room 307 itself), no encounter's
// entry: the draw path's door admits that room's interval (m0bDpDoor, m0bAdmit), which says its own refusals. No trial
// and no M0B_ENTRY_UNARMED there: an encounter's trial of (battle room, BS_ROOM_SCENE) would ask
// for a key no pack has.
// The kept answer is the entry trials' one (ctr_m0b.inc: m0bArmLast, m0bArmKnown, m0bArmAnswer), m0bBattleSplits' too,
// and this is the only way to either trial. A kept refusal always stands with its m0bArmSaid (said with it, or after an
// earlier line of the same admission); only the next admission (m0bAdmit) clears that latch, so a refusal kept with
// the latch clear is a previous admission's: dropped here before any trial runs, and asked again.
// Positives stay. Limit: after a no-memory line, a refusal of the same admission
// is kept but not said (one line an admission).
static BS_TUT_CODE bool m0bArmsTut(Renderer* renderer, int32_t group) {
    static Bs* standIn BS_TUT_BSS;
    if (!m0bArmSaid && !m0bArmAnswer) m0bArmKnown = false;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (runner == nullptr || group != BS_ROOM_SCENE) return m0bBattleSplits(renderer, group);
    if (!bsTutIn(runner->currentRoomIndex)) return false;
    if (bsTutQuick == runner->currentRoomIndex + 1) { // the quick entry: its destination's picture is Original's own,
        bsTutLift = 0;                                // no scene to try; the SOUL lands on the fight's own place below
        return true;                                  // (bsQuickLand), unlifted. The door keys the generic entry.
    }
    M0b* m = m0bGet();
    if (m == nullptr || runner->dataWin == nullptr) return false;
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr) return false;
    int32_t dest = bsTut[1];
    if (standIn == nullptr) standIn = (Bs*) calloc(1, sizeof(Bs));
    if (standIn == nullptr) return false;
    if (standIn->room != dest || standIn->group != group) {
        memset(standIn, 0, sizeof(*standIn)); // (its global look-ups, bsPickGlobal's, are made again)
        standIn->room = dest;
        standIn->group = group;
        standIn->layout = CTR_BATTLE_LAYOUT_A;
    }
    standIn->renderer = renderer;
    CtrPackKey k = CtrPack_keyFor(runner->dataWin);
    M0bArmKey now;
    memset(&now, 0, sizeof(now));
    now.decl = m->decl;
    now.room = dest;
    now.group = group;
    now.touch = m0bTouch();
    now.hinge = CtrBattlesplit_hingeRows();
    now.mode = m0bMode;
    now.backend = m0bBackendAsked;
    now.dataWinSize = k.dataWinSize;
    now.gameId = k.gameId;
    now.timestamp = k.timestamp;
    now.motion = m0bExcCan(standIn, runner);
#ifdef CTRPORT_PLAY_ADMISSION
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    now.fight = fight;
    now.flightSplit = fight == nullptr || CtrPlay_flightAllowed(runner, fight->id);
#endif
    if (m0bArmKnown && memcmp(&now, &m0bArmLast, sizeof(now)) == 0) return m0bArmAnswer;
    ComposeIntervalKey key = { k.dataWinSize, k.gameId, k.timestamp, dest, -1, 0, 0 };
    ComposeCapabilities caps = m0bAskCaps();
    ComposeSettings settings;
    m0bAskSettings(&settings, now.touch);
    void* block = malloc(COMPOSE_ADMIT_BYTES); // (its own block: an admitted interval keeps m->block)
    ComposeMemory memory = { block, COMPOSE_ADMIT_BYTES, 3, { 0, 0, 0 } };
    ComposeSourcePlan plan;
    ComposeAdmission trial;
    memset(&trial, 0, sizeof(trial));
    M0bAsk asked;
#ifdef CTRPORT_PLAY_ADMISSION
    bool quiet = m->quietFlightAdmission;
    m->quietFlightAdmission = true; // (its m0bplay line is the battle's to say)
#endif
    if (block != nullptr) m0bAsk(m, standIn, runner, &key, &caps, &settings, now.touch, &memory, &plan, &trial, &asked);
#ifdef CTRPORT_PLAY_ADMISSION
    m->quietFlightAdmission = quiet;
#endif
    bool composed = block != nullptr && trial.route == COMPOSE_ROUTE_COMPOSED && trial.interval != nullptr;
    bool lifted = false, retry = block == nullptr;
    uint32_t why = block == nullptr ? 1u : 0u;
    if (composed) { // the destination's lift before its box is there: a frame with nothing sampled
        ComposeFrame* f = (ComposeFrame*) malloc(sizeof(ComposeFrame));
        ComposeProbes none;
        ComposeLatch fresh;
        memset(&none, 0, sizeof(none));
        memset(&fresh, 0, sizeof(fresh));
        none.version = M0B_PROBE_VERSION;
        float v[4];
        bool viewed = m0bView(runner, v);
        none.viewX = v[0], none.viewY = v[1], none.viewW = v[2], none.viewH = v[3];
        retry = f == nullptr || !viewed;
        why = f == nullptr ? 2u : !viewed ? 3u : 0u;
        if (!retry) Compose_frame(trial.interval, &settings, &none, &fresh, 1, f);
        lifted = !retry && f->status == COMPOSE_FRAME_OK && f->route == COMPOSE_ROUTE_COMPOSED && 0 <= f->splitLift &&
                 f->splitLift <= 240;
        if (lifted) bsTutLift = (int16_t) f->splitLift;
        if (!retry && !lifted) why = 4u;
        free(f);
    }
    free(block);
    composed = composed && lifted;
    if (!retry) { // (no memory or no view: nothing kept, asked again by the next entry probe)
        memcpy(&m0bArmLast, &now, sizeof(now));
        m0bArmKnown = true;
        m0bArmAnswer = composed;
    }
    if (!composed && !m0bArmSaid) {
        m0bArmSaid = true;
        bool declared = m0bPackReason(m, dest, -1) == COMPOSE_ORIGINAL_SCENE;
        m0bTutSay((int32_t) runner->currentRoomIndex, group, dest, block != nullptr ? (int32_t) trial.route : -1,
                  block != nullptr ? (int32_t) trial.reason : -1, block != nullptr ? (uint32_t) trial.detail : 0u,
                  m0bTutWhy[why], declared ? m0bTutWhy[5] + 2 : m0bTutWhy[5]); // (ctr_m0b.inc: T1's walk)
    }
    return composed;
}
#endif

#if defined(UTK_PLAIN_RUNS)
// origdust: whether nothing routes the runner's runs now, so that
// a run of monster dust's wide pixels may go to ctr_renderer.c's CtrUtk_plainBatchWide, which no run wrapper sees
// (runner.c's utswDrawSpan). True only when every one of these says plain Original: no split frame armed or last shown,
// the split's table not in front, the recorder not recording; and in a composer build no composer frame live (its
// batch off and its gather counting), its runs not answered here, and no camera frame live. Anything else is false:
// the run keeps one stretch as before, unless the cameras take it (ctr_m0b_twocam.inc's CtrM0b_twocamWide). Appended late code
// (late_reserve.ld's origdust): the state by its assembler names, so nothing here changes existing code or data.
extern __typeof__(bsState) odBsState __asm__("bsState");
#ifdef CTRPORT_M0B
extern __typeof__(m0bState) odM0bState __asm__("m0bState");
#ifndef CTRPORT_M0B_T1 // (only the lab and -pt forms set m0bRunsOn; in m0b's T1 it stays 0 and GCC drops it)
extern __typeof__(m0bRunsOn) odM0bRunsOn __asm__("m0bRunsOn");
#endif
#ifdef CTRPORT_TWOCAM
extern __typeof__(m0bTc) odM0bTc __asm__("m0bTc");
#endif
#endif
#ifdef CTRPORT_ORIGDUST_LAB
uint32_t CtrBattlesplit_plainRefused __attribute__((section(".bss_origdust,\"aw\",%nobits @"))); // lab: spans refused (z_utkill_vapor.c logs it)
#define OD_REFUSE() (CtrBattlesplit_plainRefused++, false)
#else
#define OD_REFUSE() false
#endif
bool CtrBattlesplit_plainRuns(const Renderer* renderer);
__attribute__((noinline, section(".text_origdust"))) bool CtrBattlesplit_plainRuns(const Renderer* renderer) {
    const BsState* st = &odBsState;
    if (st->armed || st->shown) return OD_REFUSE();
    if (st->bs != nullptr && (const RendererVtable*) renderer->vtable == (const RendererVtable*) &st->bs->outer) return OD_REFUSE();
#ifdef CTRPORT_M0REC
    if (M0Rec_active()) return OD_REFUSE();
#endif
#ifdef CTRPORT_M0B
    if (odM0bState != nullptr && odM0bState->live) return OD_REFUSE();
#ifndef CTRPORT_M0B_T1
    if (odM0bRunsOn != 0) return OD_REFUSE();
#endif
#ifdef CTRPORT_TWOCAM
    if (odM0bTc != nullptr && odM0bTc->live != 0) return OD_REFUSE();
#endif
#endif
    return true;
}
#endif
#endif

// ===[ soulentry: an encounter's entry flies where its battle shows the SOUL ]===
// The SOUL flies straight to its place in the battle: it does not move to PC's place first and then jump down to the
// FIGHT button when the room appears. Two deciders of the entry read another answer than the battle room's own:
// - bsLatchE took a fight for a moved one (Stylus: an Original battle, the game below, the SOUL to its PC place) by the
//   scene table's split flag (bsGroupSplits10). The table declares Sans (95) Original, the composer composes his battle,
//   and the battle room showed it Split. With the game on top and a Split layout the composer's answer decides
//   (bsLatchSplitsSe: bsArmsSe's trial, the chain's arming); otherwise the table's, as before (it moves nothing there).
// - The arming trial (m0bBattleSplits) took the composer's answer alone. The adapter then refuses an interval with a
//   tracked site its sweep cannot read (m0bExcRefused, M0B_MOTION_REFUSED; the Royal Guards 03 + 04, group 76), so the
//   SOUL flew to Split's FIGHT button and the battle showed Original. bsArmsSe's trial asks that too, on the interval
//   the composer makes for the battle room, before it is freed.
// Its own late area (.late.text.soulentry, .bss_soulentry: the trial's stand-in): bsLatchE and bsEntryArmsE call these
// in place of the calls they wrap (bsGroupSplits10, m0bArmsTut), so nothing warm moves.
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_M0B)
#define BS_SE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_soulentry")))
#define BS_SE_BSS __attribute__((section(".bss_soulentry,\"aw\",%nobits @")))
// The kept answer's key marks an entry's checked answer (motion | BS_SE_CHECKED; m0bExcCan gives 0 or 1), so the
// composer's answer alone, which m0bBattleSplits keeps in the same slot (G100's AsgRoll asks it directly), never stands
// for a checked one, and a checked one never for the composer's alone.
#define BS_SE_CHECKED 2u
static Bs* bsSeStandIn BS_SE_BSS; // the trial's stand-in for the battle room's split (m0bBattleSplits' standIn)

// bsEntryArmsE's trial. The tutorial's (BS_ROOM_SCENE) is m0bArmsTut's, as it was. An encounter's is m0bBattleSplits'
// ask of (battle room, group) at stage 0 on a stand-in, and, on the interval it composes and before that is freed, the
// adapter's motion check (m0bAdmit's m0bExcRefused; not in the probes arm, as m0bAdmit). Kept only once checked, in
// the trials' one slot (m0bArmLast, m0bArmKnown, m0bArmAnswer) under the checked key. A refusal is said once an
// admission (m0bArmSaid): the motion check's by its own m0bx lines, the composer's by M0B_ENTRY_UNARMED (m0bTutSay,
// the encounter's format), and no memory for the stand-in or the block by M0B_ENTRY_UNARMED's "no memory for the
// trial", with nothing kept, so the next entry probe asks again. A kept refusal with m0bArmSaid clear is a previous
// admission's: dropped and asked again (m0bArmsTut's rule).
static BS_SE_CODE bool bsArmsSe(Renderer* renderer, int32_t group) {
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (runner == nullptr || group == BS_ROOM_SCENE) return m0bArmsTut(renderer, group);
    if (!m0bArmSaid && !m0bArmAnswer) m0bArmKnown = false;
    M0b* m = m0bGet();
    if (m == nullptr || runner->dataWin == nullptr || 0 > group) return false;
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr) return false;
    int32_t room = bsState.battleRoom;
    Bs* standIn = bsSeStandIn;
    if (standIn == nullptr) standIn = bsSeStandIn = (Bs*) calloc(1, sizeof(Bs));
    bool asked = false, composed = false, refused = false;
    ComposeAdmission trial;
    memset(&trial, 0, sizeof(trial));
    if (standIn != nullptr) {
        if (standIn->room != room || standIn->group != group) {
            memset(standIn, 0, sizeof(*standIn)); // (its global look-ups, bsPickGlobal's, are made again)
            standIn->room = room;
            standIn->group = group;
            standIn->layout = CTR_BATTLE_LAYOUT_A;
        }
        standIn->renderer = renderer;
        CtrPackKey k = CtrPack_keyFor(runner->dataWin);
        M0bArmKey now;
        memset(&now, 0, sizeof(now));
        now.decl = m->decl;
        now.room = room;
        now.group = group;
        now.touch = m0bTouch();
        now.hinge = CtrBattlesplit_hingeRows();
        now.mode = m0bMode;
        now.backend = m0bBackendAsked;
        now.dataWinSize = k.dataWinSize;
        now.gameId = k.gameId;
        now.timestamp = k.timestamp;
        now.motion = (uint8_t) (m0bExcCan(standIn, runner) | BS_SE_CHECKED);
#ifdef CTRPORT_PLAY_ADMISSION
        const CtrPlayFight* fight = CtrPlay_entryFight(runner);
        now.fight = fight;
        now.flightSplit = fight == nullptr || CtrPlay_flightAllowed(runner, fight->id);
#endif
        if (m0bArmKnown && memcmp(&now, &m0bArmLast, sizeof(now)) == 0) return m0bArmAnswer;
        void* block = malloc(COMPOSE_ADMIT_BYTES); // (its own block: an admitted interval keeps m->block)
        if (block != nullptr) {
            ComposeIntervalKey key = { k.dataWinSize, k.gameId, k.timestamp, room, group, 0, 0 };
            ComposeCapabilities caps = m0bAskCaps();
            ComposeSettings settings;
            m0bAskSettings(&settings, now.touch);
            ComposeMemory memory = { block, COMPOSE_ADMIT_BYTES, 3, { 0, 0, 0 } };
            ComposeSourcePlan plan;
            M0bAsk retry;
#ifdef CTRPORT_PLAY_ADMISSION
            bool quiet = m->quietFlightAdmission;
            m->quietFlightAdmission = true; // (its m0bplay line is the battle's to say)
#endif
            m0bAsk(m, standIn, runner, &key, &caps, &settings, now.touch, &memory, &plan, &trial, &retry);
#ifdef CTRPORT_PLAY_ADMISSION
            m->quietFlightAdmission = quiet;
#endif
            composed = trial.route == COMPOSE_ROUTE_COMPOSED && trial.interval != nullptr;
            if (composed && m0bMode != M0B_PROBES) { // (the interval lives in block until the free below)
                ComposeAdmission saved = m->admission;
                m->admission = trial;
                refused = m0bExcRefused(m, standIn, runner);
                m->admission = saved;
            }
            free(block);
            asked = true;
            memcpy(&m0bArmLast, &now, sizeof(now));
            m0bArmKnown = true;
            m0bArmAnswer = composed && !refused;
            if (refused) m0bArmSaid = true; // (said by m0bExcRefused's lines)
        }
    }
    if (!composed && !m0bArmSaid) {
        m0bArmSaid = true;
        bool declared = m0bPackReason(m, room, group) == COMPOSE_ORIGINAL_SCENE;
        m0bTutSay((int32_t) runner->currentRoomIndex, group, room, asked ? (int32_t) trial.route : -1,
                  asked ? (int32_t) trial.reason : -1, asked ? (uint32_t) trial.detail : 0u, m0bTutWhy[asked ? 0 : 1],
                  declared ? m0bTutWhy[5] + 2 : m0bTutWhy[5]);
    }
    return composed && !refused;
}

// bsLatchE's admission: with the game on top and a Split layout, whether the battle shows Split (bsArmsSe, the chain's
// own trial), so a fight the composer takes is no moved one; otherwise the scene table's (bsGroupSplits10).
static BS_SE_CODE bool bsLatchSplitsSe(int32_t group) {
    Runner* runner = m0bRunner;
    if (runner == nullptr || CtrScreens_gameBelow() || CtrBattlesplit_layout18() == CTR_BATTLE_LAYOUT_ORIGINAL)
        return bsGroupSplits10(group);
    return bsArmsSe(runner->renderer, group);
}

// ===[ soulland: the entry's SOUL lands where its Split battle first shows it ]===
// In Split the SOUL flies to FIGHT when the battle opens on the menu, to the box when it
// opens straight into a SOUL turn, and never jumps after it lands. PC's obj_transheart Create aims at FIGHT (view + 20,
// 223) but at the screen's middle (156, 116) in rooms 134-137 and at the box (154, 156) in rooms 5 and 77 and with
// global.flag[16] 1, in 8 moves from its start (the spear, laser and story starts, and the barrier's Asgore). The battles
// a Split entry flies to (room_battle's: the quick and story rooms are moved fights, Original) open on the menu or with
// the SOUL hidden, then the menu (G091, G092, G095, G100 and every other gallery group), except Undyne's (G047), which
// shows the SOUL in its box from its first frame (measured over all 110 armed gallery
// groups, plus room 134); the tutorial (BS_ROOM_SCENE) has its own entry. So the Split flight's target is
// FIGHT, PC's own count of moves kept, and a battle that opens in a SOUL turn keeps PC's flight, which in its rooms aims
// at the place it shows the SOUL (unlifted). How a battle opens is the monsters' own code once room_battle
// runs, so nothing can tell it at the entry: BS_SL_TURN declares it. One entry latch decides it: the
// encounter's settings
// held from its live starter (ctr_midfight.inc mfObserveEntry: MF_ENTRY, so no menu edit can take the layout out of Split
// before the battle room), the door's own Split A answer (m0bDpLayoutA: the legacy preset C and Top screen are drawn
// Original), the starter itself (obj_battler, which always goes to room_battle; a story or quick starter goes to its own
// Original room and leaves the global group as the last encounter's), and that battle's arming trial (bsArmsSe). PC's
// target stays otherwise. The game's own object is
// retargeted with UT's own builtins (its Create's mychoicex, mychoicey and spdr, then distance_to_point and
// move_towards_point from the runner's map: colline_gm14's inclusive box edges): the composer's soul_drop and the legacy
// route's share read that target, and no draw of the flight needs an x of its own. Split game state only; the object
// dies at the room change. Called by the runner after every Create event (COMPOSE_INSTANCE_MADE; the link wraps
// CtrM0b_hgCreated, platform/3ds/CMakeLists.txt), so nothing warm moves.
void __real_CtrM0b_hgCreated(Runner* runner, Instance* inst);
extern uint32_t CtrBattletouch_shotArmed;
void CtrBattletouch_shotMade(Runner* runner);
static const char bsSlNames[3][19] BS_ROE = { "spdr", "distance_to_point", "move_towards_point" };

// A self variable's slot by name (bsETarget's lookup), or nullptr unless it holds a number.
static BS_SE_CODE RValue* bsSlNumber(VMContext* vm, Instance* inst, const char* name) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    RValue* v = 0 <= slot ? bsPickFind(&inst->selfVars, (int32_t) vm->varNameMap[slot].value) : nullptr;
    return v != nullptr && (v->type == RVALUE_REAL || v->type == RVALUE_INT32) ? v : nullptr;
}

// UT's own builtin f, called on inst as its Create calls it.
static BS_SE_CODE GMLReal bsSlCall(VMContext* vm, BuiltinFunc f, Instance* inst, RValue* args, int32_t count) {
    Instance* was = vm->currentInstance;
    vm->currentInstance = inst;
    RValue r = f(vm, args, count);
    vm->currentInstance = was;
    return RValue_toReal(r);
}

// The encounter's own starter: obj_battler itself, live in this room (the bucket holds its children too).
static BS_SE_CODE bool bsSlStarter(Runner* runner) {
    Instance** bucket = runner->instancesByObject != nullptr ? runner->instancesByObject[BS_E_SOUL + 1] : nullptr;
    for (ptrdiff_t i = 0; arrlen(bucket) > i; i++) {
        const Instance* b = bucket[i];
        if (b->objectIndex == BS_E_SOUL + 1 && b->active && !b->destroyed && b->roomIndex == runner->currentRoomIndex)
            return true;
    }
    return false;
}

static BS_SE_CODE void bsSlLand(Runner* runner, Instance* inst) {
    VMContext* vm = runner->vmContext;
    DataWin* dw = runner->dataWin;
    if (vm == nullptr || dw == nullptr || !bsEIs(dw, 0) || !bsEIs(dw, 1)) return; // obj_transheart, obj_battler by name
    if (CtrMidfight_active.phase != MF_ENTRY || !m0bDpLayoutA() || !bsSlStarter(runner)) return;
    int32_t group = bsGroup(runner);
    if (0 > group || group == BS_SL_TURN || !bsArmsSe(runner->renderer, group)) return;
    RValue* tx = bsSlNumber(vm, inst, bsEVars[0]);
    RValue* ty = bsSlNumber(vm, inst, bsEVars[1]);
    RValue* spdr = bsSlNumber(vm, inst, bsSlNames[0]);
    BuiltinFunc distance = VM_findBuiltin(vm, bsSlNames[1]), move = VM_findBuiltin(vm, bsSlNames[2]);
    GMLCamera* camera = Runner_getCameraForView(runner, runner->viewCurrent);
    if (tx == nullptr || ty == nullptr || spdr == nullptr || distance == nullptr || move == nullptr || camera == nullptr)
        return;
    // FIGHT: the Create's xx + 20, yy + 223 (xx, yy: view_xview, view_yview of view_current, read by it just now)
    GMLReal fx = (GMLReal) camera->viewX + 20.0, fy = (GMLReal) camera->viewY + 223.0;
    if (RValue_toReal(*tx) == fx && RValue_toReal(*ty) == fy) return;
    // PC's count of moves: its spdr is distance_to_point of its target over 17, or 8 (flag 16)
    RValue at[3] = { *tx, *ty, RValue_makeReal(0.0) };
    GMLReal moves = GMLReal_round(bsSlCall(vm, distance, inst, at, 2) / RValue_toReal(*spdr));
    if (!(moves >= 1.0)) return;
    at[0] = RValue_makeReal(fx);
    at[1] = RValue_makeReal(fy);
    at[2] = RValue_makeReal(bsSlCall(vm, distance, inst, at, 2) / moves);
    *tx = at[0];
    *ty = at[1];
    *spdr = at[2];
    bsSlCall(vm, move, inst, at, 3);
}

// Whether the flight snaps in the eligible frames: GML's real Sub, Abs, Cmp LT, then binary32 motion.
static BS_SE_CODE __attribute__((optimize("no-fast-math"))) bool bsSlSnaps(
    const Instance* inst, GMLReal tx, GMLReal ty, int32_t steps) {
    float x = inst->x, y = inst->y;
    GMLReal speed = inst->speed;
    for (int32_t j = 0; j < steps; j++) {
        if (vmCmpOrder(GMLReal_fabs((GMLReal) x - tx) - speed) < 0 &&
            vmCmpOrder(GMLReal_fabs((GMLReal) y - ty) - speed) < 0) return true;
        x += inst->hspeed;
        y += inst->vspeed;
    }
    return false;
}

// Eight moves by the distance from the SOUL's origin, not its inclusive mask. Let the game's Step snap it.
// Close to the target, equality and component rounding can stall this flight; then use enough speed to snap at birth.
static BS_SE_CODE void bsSlAim(VMContext* vm, BuiltinFunc move, Instance* inst, RValue* spdr, RValue at[3],
                             GMLReal ax, GMLReal ay, int32_t steps) {
    GMLReal dx = ax - (GMLReal) inst->x, dy = ay - (GMLReal) inst->y;
    GMLReal way = GMLReal_sqrt(dx * dx + dy * dy);
    at[2] = RValue_makeReal(way / 8.0);
    bsSlCall(vm, move, inst, at, 3);
    if (way != 0.0 && !bsSlSnaps(inst, ax, ay, steps)) {
        at[2] = RValue_makeReal(2.0 * (way + GML_MATH_EPSILON));
        bsSlCall(vm, move, inst, at, 3);
    }
    *spdr = at[2];
}

// New Home story: the exact live starter must have a composed entry to the story fight.
// Its Alarm 2 deadline excludes the room-change frame's Step and motion; keep any native flight that lands in time.
static BS_SE_CODE const Instance* bsStStarter(Runner* runner, int32_t room) {
    Instance** bucket = runner->instancesByObject != nullptr ? runner->instancesByObject[BS_E_SOUL + 1] : nullptr;
    const Instance* one = nullptr;
    for (ptrdiff_t i = 0; arrlen(bucket) > i; i++) {
        const Instance* b = bucket[i];
        if (!b->active || b->destroyed) continue;
        if (one != nullptr) return nullptr;
        one = b;
    }
    return bsStoryStarter(one, room) && one->alarm[2] >= 0 ? one : nullptr;
}

static BS_SE_CODE void bsStLand(Runner* runner, Instance* inst) {
    VMContext* vm = runner->vmContext;
    DataWin* dw = runner->dataWin;
    int32_t room = runner->currentRoomIndex;
    const Bs* bs = bsState.bs;
    if (vm == nullptr || dw == nullptr || !bsEIs(dw, 0) || !m0bDpLayoutA() || !bsTutIn(room) || bsTut[1] != BS_STORY_ROOM ||
        bs == nullptr || bs->room != room || bs->group != BS_ROOM_SCENE)
        return;
    const Instance* starter = bsStStarter(runner, room);
    RValue* tx = bsSlNumber(vm, inst, bsEVars[0]);
    RValue* ty = bsSlNumber(vm, inst, bsEVars[1]);
    RValue* spdr = bsSlNumber(vm, inst, bsSlNames[0]);
    BuiltinFunc move = VM_findBuiltin(vm, bsSlNames[2]);
    if (starter == nullptr || tx == nullptr || ty == nullptr || spdr == nullptr || move == nullptr) return;
    GMLReal mx = RValue_toReal(*tx), my = RValue_toReal(*ty);
    int32_t steps = starter->alarm[2];
    if (bsSlSnaps(inst, mx, my, steps) || (mx == (GMLReal) inst->x && my == (GMLReal) inst->y)) return;
    RValue at[3] = { *tx, *ty };
    bsSlAim(vm, move, inst, spdr, at, mx, my, steps);
}

// Quick fights: from a starter's Alarm 4 (every frame, sixth firing makes the SOUL) it gets Steps +6 through +19.
// At +20 Alarm 2 and Alarm 3 fire in order, so the pending change blocks that frame's Step and motion.
// The flight targets the box's shifted place on the panel where the fight will first be shown.
static BS_SE_CODE const Instance* bsQuickLive(Runner* runner) {
    Instance** bucket = runner->instancesByObject != nullptr ? runner->instancesByObject[BS_E_SOUL + 1] : nullptr;
    for (ptrdiff_t i = 0; arrlen(bucket) > i; i++)
        if (bsQuickStarter(bucket[i], runner->currentRoomIndex)) return bsEIs(runner->dataWin, 3) ? bucket[i] : nullptr;
    return nullptr;
}

static BS_SE_CODE void bsQuickLand(Runner* runner, Instance* inst, const Instance* starter) {
    VMContext* vm = runner->vmContext;
    DataWin* dw = runner->dataWin;
    GMLReal flag16, b[4];
    if (vm == nullptr || dw == nullptr || vm->globalScopeInstance == nullptr || !bsEIs(dw, 0) ||
        CtrMidfight_active.phase != MF_ENTRY || !bsQuickGlobal(vm, bsQuickVars, 16, &flag16) || flag16 != 1.0 ||
        !bsQuickBox(vm, b))
        return;
    int32_t dest = -1;
    for (int32_t r = 0; 0 > dest && dw->room.count > (uint32_t) r; r++)
        if (bsQuickNamed(runner, r, BS_QUICK_ROOM)) dest = r;
    // room_fastbattle's view: its one view is the whole room (0, 0, 640 by 480, Steam and GOG 1.08), and the 3DS parses a
    // room's views only when it loads the room (main.c: lazyLoadRooms; quickband14: the flight began while R308's views
    // were null and kept PC's endpoint). The header's size is always there.
    const Room* v = 0 <= dest ? &dw->room.rooms[dest] : nullptr;
    GMLCamera* camera = Runner_getCameraForView(runner, runner->viewCurrent);
    RValue* tx = bsSlNumber(vm, inst, bsEVars[0]);
    RValue* ty = bsSlNumber(vm, inst, bsEVars[1]);
    RValue* spdr = bsSlNumber(vm, inst, bsSlNames[0]);
    BuiltinFunc move = VM_findBuiltin(vm, bsSlNames[2]);
    if (v == nullptr || 0 == v->width || 0 == v->height || camera == nullptr || 0 >= camera->viewWidth ||
        0 >= camera->viewHeight || tx == nullptr || ty == nullptr || spdr == nullptr || move == nullptr)
        return;
    bool own = !bsTouchOn() && !CtrScreens_gameBelow() && 0.0f < bsQuickPanel[0] && 0.0f < bsQuickPanel[1];
    float panel[4] = { 0.0f, 0.0f, own ? bsQuickPanel[0] : 320.0f, own ? bsQuickPanel[1] : 240.0f }, s[2];
    bsQuickPx(b, 0.0f, 0.0f, (float) v->width, (float) v->height, panel, s);
    GMLReal ax = RValue_toReal(*tx) + (GMLReal) (s[0] * ((float) camera->viewWidth / panel[2]));
    GMLReal ay = RValue_toReal(*ty) + (GMLReal) (s[1] * ((float) camera->viewHeight / panel[3]));
    RValue at[3] = { RValue_makeReal(ax), RValue_makeReal(ay) };
    *tx = at[0];
    *ty = at[1];
    bsSlAim(vm, move, inst, spdr, at, ax, ay, starter->alarm[2]);
}

BS_SE_CODE void __wrap_CtrM0b_hgCreated(Runner* runner, Instance* inst) {
    __real_CtrM0b_hgCreated(runner, inst);
    if ((uint32_t) inst->objectIndex + 1u == CtrBattletouch_shotArmed) CtrBattletouch_shotMade(runner);
    if (inst->objectIndex != BS_E_SOUL || inst->destroyed) return;
    const Instance* quick = bsQuickLive(runner);
    if (quick != nullptr) {
        bsQuickLand(runner, inst, quick);
    } else {
        if (inst->speed > 0.0f) bsSlLand(runner, inst);
        bsStLand(runner, inst);
    }
}
#endif
