// Game-over presentation only. Compiled independently by utwindow_compile.py;
// its ordinary renderer bodies and data are discarded. Keep the unit removable.
#if defined(ENABLE_WAD16) && defined(CTRPORT_GAMEOVERSCREEN_HELPER)
#include "instance.h"
#include "vm.h"
#include "stb_ds.h"
#include "ctr_battletouch.h"
#include "ctr_bottom_view.h"
#include "ctr_place.h"
#include "ctr_argui_paint.h"

#define GO_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gameoverscreen")))
// deathheart (relreset carry gate): the unit's new code and constants go in its own late section, appended
// after every earlier unit (late_reserve.ld's .text_gameoverlate line).
#define GO_LATE_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gameoverlate")))
#define GO_LATE_DATA __attribute__((section(".rodata_gameoverlate")))
enum { GO_ROOM, GO_HEART, GO_FAKE, GO_DEFEATED, GO_SHARD, GO_LOGO, GO_UNFADER, GO_FADER };
enum { GO_ACTIVE=1, GO_ENTER=2, GO_DELTA=4, GO_FAKE_SEEN=8, GO_GAME=16, GO_GIVEN=32, GO_TOP_PENDING=64 };
// The death's move to the SOUL's screen and GAME OVER's hand-back to the player's game screen come as one,
// under one guard: the composer's builds (CTRPORT_M0B, which the 1.0 release links) have both; every other
// build has neither, and its whole death stays on the game screen as before game over moved at all.
#ifdef CTRPORT_M0B
#define GO_SPLIT_DEATH 1
#else
#define GO_SPLIT_DEATH 0
#endif
enum { GO_BACK=256, GO_BACK_RETIRING=512, GO_BACK_SETUP=1024, GO_TOP_RETIRING=2048, GO_UP=4096 };
// gosplit (Split Game Over): GO_SPLITA marks a Split Game Over
// room's own draws. CtrGameover_viewport sets it before each of the room's Draws (from the room's state, goSplit, at
// the end of this unit) and CtrGameover_splitYield clears it at main's once-a-frame yield, before the unit's yield reads
// go.flags, so no existing test of go.flags outside the room's Draw sees it; an assignment that drops it in between is
// undone at the next Draw. Bit 30: GO_ACTIVE | GO_SPLITA is one ARM immediate (0x40000001), so the fold's test keeps
// its instruction count.
enum { GO_SPLITA=0x40000000 };
enum { GO_LOGO_SEEN = 128 };
// After a death whose room never showed the title (Asriel's refusal), the exit's move keeps the Bottom's
// last picture and the Bottom stays held (CtrGameover_holdsBottom) until the next room's own Bottom flip, at most
// GO_KEEP_PRESENTS presents (goKeepStep).
enum { GO_KEEP=8192, GO_KEEP_PRESENTS=8 };
// GO_SOULTOP: a Split death shown on the Top while the player's Game screen is the Bottom (goSoulScreen):
// the death plays on the Top, where the game is, and GAME OVER goes down to his screen once the shards are gone
// (goStopgapHand). It is not GO_ACTIVE: until then the room runs as a death on the game screen does. The death keeps the
// Game screen it began with: the options menu stays shut until the room ends, as it does for GO_ACTIVE
// (__wrap_CtrMenutime_open), and a choice already pending from the fight stays pending (CtrMidfight_roomLoaded).
enum { GO_SOULTOP=0x20000000 };
// goSplit.map. GO_MAP_OLD: the composed map on the screens is the last room's (it was shown at the
// room change) until the first present of a Draw in this room (goMapPresent); GO_MAP_DREW: this frame has drawn (each
// Draw's start sets it, main's once-a-frame yield clears it, so a paused present has none).
enum { GO_MAP_OLD=1, GO_MAP_DREW=2 };
// The title's move on its screen: +58 display rows, 116 room pixels at the halved scale.
#define GO_TITLE_DY 116.0f
static struct {
    DataWin* dw;
    uint16_t id[8];
    float shownX, shownY, dx, dy;
    int32_t frame;
    uint32_t display, flags;
} go __attribute__((section(".bss_gameoverscreen,\"aw\",%nobits @")));
_Static_assert(sizeof(go)==48, "approved game-over state ceiling");
// quickShift (the laser encounters, CtrGameover_quickShift): an encounter that translates its
// shown SOUL at present hands over the signed displacement it applied, in death-room coordinates, at each such present
// (GQ_SEEN). The next room change takes it only if it goes to room_gameover, for that one visit (GQ_ARMED): the
// defeated heart and the shards draw displaced by it (goDrawSprite), so the death starts where the SOUL was seen. Any
// other room change drops it; room_gameover's exit clears it. It lives with goSplit's statics (.bss_gosplit, a section
// the game-over pass keeps: a plain static of this file is the pass's own definition, which its extraction drops).
enum { GQ_SEEN=1, GQ_ARMED=2 };
static struct {
    float dx, dy;
    uint8_t state;
} goQuick __attribute__((section(".bss_gosplit,\"aw\",%nobits @")));
static const char goNames[120] __attribute__((section(".rodata_gameoverscreen"))) =
    "room_gameover\0obj_heart\0obj_fakeheart\0obj_heartdefeated\0obj_heartshard\0obj_gameoverbg\0obj_unfader\0obj_persistentfader";

bool CtrBattlesplit_gameoverOther(void);
void CtrBattlesplit_gameoverReturn(Renderer* renderer);
bool CtrLayout_gameoverRole(Renderer* renderer, bool below);
void CtrLayout_chain18(Renderer* renderer);
void CtrLayout_display18(Renderer* renderer, const CtrDisplaySettings* settings);
void __real_CtrRenderer_chainDisplayInputlate(Renderer* renderer, const CtrDisplaySettings* settings);
void CtrLayout_yield8(Renderer* renderer, bool yield);
void __real_Runner_handlePendingRoomChange(Runner* runner);
void CtrDlgtop_begin(Renderer* renderer);
extern bool CtrScreens_gameGiven;
void __real_CtrMenutime_open(void* menu, PrintConsole* console,
                           const CtrDisplaySettings* settings, CtrDisplayCaps caps);

static GO_CODE void goResolve(Runner* runner) {
    if (go.dw == runner->dataWin) return;
    // Every ID and every live pose/display field is overwritten before use.
    // Retire the old session without clearing unused storage or calling memset.
    go.flags = 0;
    goQuick.state = 0;
    go.dw = runner->dataWin;
    go.frame = -4;
    const char* name = goNames;
    for (unsigned i=0; i<8; i++) {
        // WAD16 asset IDs fit uint16_t; the missing-name value -1 becomes 65535.
        go.id[i] = (uint16_t) shget(runner->assetsByName, (char*) name);
        name += strlen(name)+1;
    }
}

// Outside game over a SOUL's draw (obj heart or fake heart, alpha above 0) draws as it came and latches where the
// SOUL is shown on Bottom. goDrawSprite takes it from the drawing instance; Neon-X (CtrGameover_soulSeen) takes it
// ahead from the draw's live owner, its replay then reaching goDrawSprite with no instance.
static inline __attribute__((always_inline)) void goSoulLatch(Runner* runner, int32_t obj, float x, float y) {
    CtrBottomView view;
    if (!CtrBattlesplit_gameoverOther()) go.frame = -4;
    else if (CtrLayout_bottomView(runner, &view) &&
        (go.frame != runner->frameCount || (go.flags & GO_FAKE_SEEN) == 0 || obj == go.id[GO_FAKE])) {
        go.shownX = (x-view.roomX0)/view.roomPerPx*2.0f;
        go.shownY = (y-view.roomY0)/view.roomPerPx*2.0f;
        int32_t seam, lift;
        if (CtrLayout_bottomSeam(&seam, &lift) && go.shownY*0.5f+(float) lift >= (float) seam)
            go.shownY += 2.0f*(float) lift;
        go.frame = runner->frameCount;
        go.flags = (go.flags & (GO_KEEP | GO_BACK_SETUP)) | (obj == go.id[GO_FAKE] ? GO_FAKE_SEEN : 0);
    }
}

// Same sprite ABI, below the logical draw hash and all smoothing dispatch.
// No VM field, instance coordinate, alarm or RNG state is written.
static GO_CODE void goDrawSprite(bool coarse, Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                    float sx, float sy, float angle, uint32_t color, float alpha) {
    Runner* runner = renderer->runner;
    Instance* inst = runner != nullptr && runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
    if (inst != nullptr && go.dw == runner->dataWin) {
        int32_t obj = inst->objectIndex;
        if ((go.flags & GO_ACTIVE) != 0) {
            if (obj == go.id[GO_DEFEATED] || obj == go.id[GO_SHARD]) {
                if ((go.flags & GO_DELTA) == 0) {
                    go.dx = go.shownX-x;
                    go.dy = go.shownY-y;
                    go.flags |= GO_DELTA;
                }
                x += go.dx;
                y += go.dy;
            }
        } else if ((obj == go.id[GO_HEART] || obj == go.id[GO_FAKE]) && alpha > 0.0f) {
            goSoulLatch(runner, obj, x, y);
        } else if (goQuick.state == GQ_ARMED && (obj == go.id[GO_DEFEATED] || obj == go.id[GO_SHARD])) {
            x += goQuick.dx;
            y += goQuick.dy;
            coarse = false; // drawn once by the sprite entry: the coarse body's full-way fallback comes back here
        }
    }
    if (coarse && (go.flags & GO_ACTIVE) == 0)
        utkDrawSpriteBody(renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
    else
        ctrDrawSprite(renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
}

// Both entry points keep the original sprite ABI. The coarse guard records a
// Crisp SOUL too; during death it bypasses batching so every shard is translated.
GO_CODE void CtrGameover_drawSprite(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                    float sx, float sy, float angle, uint32_t color, float alpha) {
    goDrawSprite(false, renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
}
GO_CODE void CtrGameover_coarseSprite(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                      float sx, float sy, float angle, uint32_t color, float alpha) {
    goDrawSprite(true, renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
}
// Neon-X's admission of a SOUL's draw (ctr_neonx_render.inc's CtrNeonX_terminal, ctr_neonx_m0b.inc's nxDrawSprite):
// in game over the draw itself is moved (the cameras' own); else its latch, once, with the owner, place and alpha.
// New code: the unit's appended late section, so the old sections keep their shape.
GO_LATE_CODE bool CtrGameover_soulMoves(void) {
    return (go.flags & GO_ACTIVE) != 0;
}
GO_LATE_CODE void CtrGameover_soulSeen(Renderer* renderer, const Instance* owner, float x, float y, float alpha) {
    Runner* runner = renderer->runner;
    if (owner == nullptr || runner == nullptr || go.dw != runner->dataWin || (go.flags & GO_ACTIVE) != 0 || !(alpha > 0.0f))
        return;
    int32_t obj = owner->objectIndex;
    if (obj == go.id[GO_HEART] || obj == go.id[GO_FAKE]) goSoulLatch(runner, obj, x, y);
}
// The R308 encounters' hand-over (metentrySub's caller, after the present that showed the translated SOUL): the
// displacement applied, (0, 0) for a shown pose it left in place. The last shown present's wins. Original takes none.
GO_LATE_CODE void CtrGameover_quickShift(Renderer* renderer, float dx, float dy) {
    const Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (runner == nullptr || go.dw != runner->dataWin || CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL) {
        goQuick.state = 0;
        return;
    }
    goQuick.dx = dx;
    goQuick.dy = dy;
    goQuick.state = GQ_SEEN;
}
// At each real room change (CtrGameover_pendingRoom): armed only on a distinct change to the bound game-over room.
// Even a same-room restart creates new instances and ends the previous room lifetime.
static GO_LATE_CODE void goQuickRoom(const Runner* runner, int32_t to) {
    if (goQuick.state == 0 || to == -1) return;
    // The ordinary screen hand-over already owns the death's place, including after its GO_ACTIVE phase ends.
    bool take = goQuick.state == GQ_SEEN && go.dw == runner->dataWin && (go.flags & GO_ACTIVE) == 0 &&
        to != runner->currentRoomIndex && to == go.id[GO_ROOM] && CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL;
    goQuick.state = take ? GQ_ARMED : 0;
}
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
// lever1 stars (diag/ctr_lever1_stars.inc, the ordinary pass, which sees none of this unit): whether a run of this
// object's draws may skip goDrawSprite, which does nothing for them then: the fold's own test (GO_MAY_ACT below: the
// death's moves, a Split Game Over room's Draw, the SOUL's own draws); any of them gives the run back to the sprite entry.
GO_CODE bool CtrGameover_plainRun(const DataWin* dw, int32_t object) {
    if (go.dw != dw) return true;
    return (go.flags & (GO_ACTIVE | GO_SPLITA)) == 0 && object != go.id[GO_HEART] && object != go.id[GO_FAKE];
}
#endif

void CtrGameover_prepare(CtrRenderer* r);
GO_CODE void CtrGameover_beginFrame(Renderer* renderer) {
    if (renderer->runner != nullptr && renderer->runner->dataWin != nullptr) goResolve(renderer->runner);
    if ((go.flags & GO_ACTIVE) == 0) {
        CtrLayout_chain18(renderer);
        return;
    }
    CtrRenderer* r = (CtrRenderer*) renderer;
    if ((go.flags & GO_ENTER) != 0) CtrGameover_prepare(r);
    r->displayDirty = false;
    r->bottomYielded = false;
    CtrDlgtop_begin(renderer);
    r->dlg.shown = true;
}

// Gate both main callers before timing, page composition, sound or audio hold.
// Nothing is queued: this request is consumed, not replayed after hand-back.
GO_CODE void __wrap_CtrMenutime_open(void* menu, PrintConsole* console,
                                   const CtrDisplaySettings* settings, CtrDisplayCaps caps) {
    if ((go.flags & (GO_ACTIVE | GO_SOULTOP))==0) __real_CtrMenutime_open(menu, console, settings, caps);
}

// Real beginFrame takes the screenshot before dirty setup. Keep that readback
// and notice lifetime, but never interpret this held role as a Game pick.
GO_CODE void CtrGameover_configure(CtrRenderer* renderer) {
#ifdef CTRPORT_SHOT_EPOCH
    // Lab builds: a quiet capture's notice deadline and dirty flag put back first (z_shotepoch.c's CtrShotepoch_settle).
    { bool CtrShotepoch_settle(void* renderer); if (CtrShotepoch_settle(renderer)) return; }
#endif
    if ((go.flags & GO_ACTIVE)==0) configureScreens(renderer);
}

// After a deathheart hand-back (GO_BACK) the Bottom has one owner until CtrGameover_backStep gives it to the consoles.
// Unheld, the set-up the hand-back's display change asks for blackens the Bottom's shown buffer (lit
// before it, black after, no flip) while the Top is not yet lit: with Other screen Off (bottom_mode 1,
// BOTTOM_MODE_OFF) the set-up blanks the screen without the game and powers its backlight off. So the set-up asks here
// (ctr_display.h's CTR_GO_HOLDS_BOTTOM) and, held, leaves those to that owner; the Top's part (its target, wide, 3D)
// runs as asked, so no frame of the game shows in the wrong mode. The settings are never changed for it. Each held
// answer is recorded (GO_BACK_SETUP): the whole set-up is asked again at the first frame after the Bottom's hand-over
// (CtrGameover_yield, main's once a frame, after setDisplay), where the Bottom's part is right.
// GO_KEEP (set at the room exit after a death that never showed the title): the Bottom keeps showing the
// death room's last picture until the next room's own Bottom flip is on the LCD (goKeepStep), so the exit's move keeps
// that page (ctr_renderer.c's scanoutMove asks CtrGameover_keepsBottom) and the set-up's Off clear waits. Taken, nothing
// is asked again: the fight's own present owns the Bottom. Not taken within GO_KEEP_PRESENTS presents (a refused Split
// return), or another room change first, the hold ends with the set-up asked again.
// scanoutMove's question: GO_KEEP, in a move of the game up (the Bottom kept is BGR8 there; asked here so the move's
// own code keeps its frozen shape and saved registers).
GO_LATE_CODE bool CtrGameover_keepsBottom(void) {
    return (go.flags & GO_KEEP) != 0 && !CtrScreens_gameBelow();
}

#ifdef CTRPORT_M0B
enum { GW_NONE, GW_TOP, GW_BOTTOM };
static bool goWhiteKeeps(uint8_t panel);
#endif
GO_LATE_CODE bool CtrGameover_holdsBottom(void) {
    if ((go.flags & GO_KEEP) != 0) return true;
#ifdef CTRPORT_M0B
    if (!CtrScreens_onBottom && goWhiteKeeps(GW_BOTTOM)) return true;
#endif
    if ((go.flags & GO_BACK) == 0) return false;
    go.flags |= GO_BACK_SETUP;
    return true;
}

// The set-up's Bottom backlight (ctr_display.h's CTR_GO_BOTTOM_BACKLIGHT), here and not in the renderer's own compile:
// The light follows the Original pad's ownership once the game-over hand-back releases it.
void goApplyBacklight(CtrRenderer* r) __asm__("applyOriginalBottomBacklight");
GO_LATE_CODE void CtrGameover_bottomBacklight(CtrRenderer* r) {
    if (!CtrGameover_holdsBottom()) goApplyBacklight(r);
}

// Keep the clear and Top-light decisions together with the hand-back's display policy.
#define GO_TOUCH_CODE __attribute__((noipa, used, optimize("Os"), section(".text_touchorig_gameover")))
static GO_TOUCH_CODE bool goOtherOff(CtrRenderer* r, bool below) {
    extern bool CtrScreens_otherOff;
    return CtrScreens_otherOff || (below && !CtrOptmenu_onTop && CtrLayout_originalBottom(&r->base));
}

GO_TOUCH_CODE bool CtrGameover_offClear(CtrRenderer* r, bool below) {
    extern bool CtrScreens_sharedBacklight;
#ifdef CTRPORT_M0B
    if (goWhiteKeeps(below ? GW_TOP : GW_BOTTOM)) return false;
#endif
    return goOtherOff(r, below) && !r->bottomYielded && !CtrGameover_holdsBottom() &&
        (CtrScreens_sharedBacklight || below);
}

GO_TOUCH_CODE bool CtrGameover_topOff(CtrRenderer* r, bool below, bool notice) {
#ifdef CTRPORT_M0B
    if (goWhiteKeeps(GW_TOP)) return false;
#endif
    return below && !notice && goOtherOff(r, below);
}
#undef GO_TOUCH_CODE

// Main's dialogue-close and console paths (main.c's BLANK_SHOWN, linked here by CMakeLists.txt in
// place of CtrDlgtop_consoleShown) ask the same owner as the set-up. While the hand-back holds the Bottom the answer is
// "shown": no dialogue-close clear (the blank query's reclaim of the shown Bottom page) and no stats or log console
// there while the Top may not yet have shown a game frame. After the hand-over the query is the dialogue's again.
bool CtrDlgtop_consoleShown(void* renderer);
GO_LATE_CODE bool CtrGameover_dialogueShown(void* renderer) {
    if ((go.flags & GO_BACK) != 0) return true;
    return CtrDlgtop_consoleShown(renderer);
}

GO_CODE void CtrGameover_display(Renderer* renderer, const CtrDisplaySettings* settings) {
    if ((go.flags & GO_ACTIVE) == 0) {
        CtrLayout_display18(renderer, settings);
        return;
    }
    // The frame's input still goes in (battletouch's game-over tap is a stylus sample): inputlate's link, as
    // CtrLayout_display18 calls it inside a frame, given the renderer's own display, so its real setDisplay is a no-op.
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (r->inFrame) __real_CtrRenderer_chainDisplayInputlate(renderer, &r->display);
    r->displayDirty = false;
}

void CtrGameover_yield(Renderer* renderer, bool yield) __asm__("goLateYield"); // the link's CtrGameover_yield is gosplit's
GO_LATE_CODE void CtrGameover_yield(Renderer* renderer, bool yield) {
    if ((go.flags & GO_ACTIVE) == 0) {
        CtrLayout_yield8(renderer, yield);
        if ((go.flags & ~(uint32_t) GO_FAKE_SEEN) == GO_BACK_SETUP) {
            // The Bottom was handed over; preserve the returning fight's SOUL record.
            ((CtrRenderer*) renderer)->displayDirty = true;
            go.flags &= GO_FAKE_SEEN;
        }
        return;
    }
    CtrRenderer* r = (CtrRenderer*) renderer;
    r->bottomYielded = false;
    r->displayDirty = false;
    r->dlg.shown = true;
}

// utfade has already queued the game's black outgoing fade before this link.
// Return physical ownership before initRoom, not on the first revealed frame.
void CtrGameover_pendingRoom(Runner* runner) __asm__("goLatePendingRoom"); // the link's is gosplit's, which calls it
GO_LATE_CODE void CtrGameover_pendingRoom(Runner* runner) {
    int32_t to = runner->pendingRoom;
    // Release an untaken Bottom before the destination's SOUL classification can replace the flags.
    if (to != -1 && to != runner->currentRoomIndex &&
        ((go.flags & GO_KEEP) != 0 || (go.flags & (GO_BACK | GO_BACK_SETUP)) == GO_BACK_SETUP)) {
        go.flags &= ~(uint32_t) (GO_KEEP | GO_BACK_SETUP);
        ((CtrRenderer*) runner->renderer)->displayDirty = true;
    }
#ifdef CTRPORT_M0B
    void CtrGameover_m0bRoom(Runner* runner, int32_t to);
    CtrGameover_m0bRoom(runner, to);
#endif
    if (to != -1 && to != runner->currentRoomIndex) {
        if ((go.flags & GO_ACTIVE) != 0) {
            CtrRenderer* r = (CtrRenderer*) runner->renderer;
            CtrScreens_game = (go.flags & GO_GAME) != 0;
            CtrScreens_gameGiven = (go.flags & GO_GIVEN) != 0;
            uint32_t keep = 0;
#if GO_SPLIT_DEATH
            // A death whose room never showed the GAME OVER title (Asriel's refusal) handed nothing
            // back in it (goStopgapHand), and its room change returns to the fight, whose Split picture takes the
            // Bottom at its first present. Until then the Bottom keeps its last picture (GO_KEEP) instead of one black
            // present between the white fade and the fight. A titled death or restart gives the Bottom back.
            if (to >= 0 && (go.flags & GO_LOGO_SEEN) == 0) keep = GO_KEEP;
#endif
            CtrBattlesplit_gameoverReturn(runner->renderer);
            CtrRenderer_bsMoveGame(runner->renderer, false, go.display);
            go.flags |= keep;
            CtrLayout_gameoverRole(runner->renderer, CtrScreens_gameBelow());
            r->dlg.shown = false;
            go.flags &= GO_KEEP;
            go.frame = -4;
            go.display = 0; // GO_KEEP's page and its presents, read at the next present (goKeepStep)
        } else if (GO_SPLIT_DEATH && to == go.id[GO_ROOM] && go.dw == runner->dataWin && CtrLayout_targetsHeld() &&
                   (unsigned) (runner->frameCount-go.frame) <= 2u) {
            // deathrule: a Split place above the Bottom was classified (CtrGameover_m0bRoom's goSoulScreen) and left no
            // record, so it isn't moved here.
            go.flags = GO_ACTIVE | GO_ENTER | (CtrScreens_game ? GO_GAME : 0) | (CtrScreens_gameGiven ? GO_GIVEN : 0);
            // The other LCD becomes black. Keep room-load messages on SD;
            // queuing them for its retiring console makes CtrGameover_prepare drain them
            // while the player is still looking at the last SOUL frame.
            CtrLog_setConsoleEnabled(false);
        } else if (to != go.id[GO_ROOM] && (go.flags & (GO_BACK | GO_BACK_SETUP)) == 0) {
            // A shown place is its room's. Any other room change drops the last one, so a death in
            // the next room before its first SOUL draw has none (said by CtrGameover_m0bRoom).
            go.flags &= GO_SPLITA;
            go.frame = -4;
        }
    }
    goQuickRoom(runner, to);
    __real_Runner_handlePendingRoomChange(runner);
}

// Only the two room-change branches in main reach this path. The frame
// that entered the room has already completed its normal skipPresent path
// before the prefetch chain returns.
#define GO_WAIT_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gameoverwait")))
static struct {
    Runner* runner;
    int32_t frame;
} goSkippedRoom __attribute__((section(".bss_gameoverwait,\"aw\",%nobits @")));

void __real_CtrRenderer_skipPresent(Renderer* renderer);
void CtrPacer_rephaseSkippedRoom(void);
void CtrGameover_markSkippedRoom(Renderer* renderer);
void CtrGameover_finishRoomPrefetch(Renderer* renderer);

GO_WAIT_CODE void CtrGameover_markSkippedRoom(Renderer* renderer) {
    __real_CtrRenderer_skipPresent(renderer);
    CtrRenderer* r = (CtrRenderer*) renderer;
    Runner* runner = renderer->runner;
    goSkippedRoom.runner = nullptr;
    if (runner == nullptr || go.dw == nullptr || runner->dataWin != go.dw || runner->pendingRoom != go.id[GO_ROOM] ||
        runner->currentRoomIndex == runner->pendingRoom || !r->inFrame || r->skip.active ||
        r->skip.half || r->skip.levels != 0 || r->skip.max != 0) return;
    goSkippedRoom.runner = runner;
    goSkippedRoom.frame = runner->frameCount;
}

GO_WAIT_CODE void CtrGameover_finishRoomPrefetch(Renderer* renderer) {
    CTR_PREFETCHROOM_AFTER_ROOMPLAN(renderer);
    Runner* runner = renderer->runner;
    if (goSkippedRoom.runner == nullptr) return;
    bool entered = runner == goSkippedRoom.runner && runner->frameCount == goSkippedRoom.frame &&
        runner->dataWin == go.dw && runner->currentRoomIndex == go.id[GO_ROOM];
    goSkippedRoom.runner = nullptr;
    if (entered && (uint32_t) (Runner_getEffectiveGameSpeed(runner) + 0.5) == 30)
        CtrPacer_rephaseSkippedRoom();
}

// asgsmart: utkDrawSprite and this unit's two sprite entries as one call. utwindow_compile.py points the
// alpha stub's target word for utkDrawSprite (abqTargets slot 25) here, so the stub's alpha adaptation still comes
// first. Whatever game over could act on (its active state, or the current object being either heart) goes to
// utkDrawSprite whole, before the gate counts. Otherwise goDrawSprite would only hand the call on unchanged, so this
// makes its two calls direct: utkDrawSprite's rejection branch as it is, and its plain body. The renderer's gate and
// draws are reached by their assembler names in the combined assembly; utwindow_compile.py checks each one.
// Timing and forced-split builds keep the old path (their utaTakes differs, or UTK_DRAW_SPRITE is ctrDrawSprite).
#if !defined(CTRPORT_RENDER_TIMING) && ASG_FORCE_SPLIT == 0
// Whether game over could act on this draw: GO_ACTS, its active state or a Split Game Over room's Draw (the defeated
// heart's and the shards' moves, the title's place), or GO_SOUL, the current object being either heart (goDrawSprite
// notes the SOUL's shown place on those draws). One text for the fold's test and omegafuse's CtrGameover_spritePlain.
#define GO_ACTS ((go.flags & (GO_ACTIVE | GO_SPLITA)) != 0)
#define GO_SOUL(obj) ((obj) == go.id[GO_HEART] || (obj) == go.id[GO_FAKE])
#define GO_DRAW_INSTANCE(runner) (runner != nullptr && runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr)
#define GO_MAY_ACT(inst) (GO_ACTS || (inst != nullptr && GO_SOUL(inst->objectIndex)))
__attribute__((noinline, noipa, used)) UT_COLD_TEXT(asgfuse)
void CtrGameover_fuseSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                            float xscale, float yscale, float angleDeg, uint32_t color, float alpha) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    Runner* runner = renderer->runner;
    Instance* inst = GO_DRAW_INSTANCE(runner);
    if (GO_MAY_ACT(inst)) {
        utkDrawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        return;
    }
    if (0 > tpagIndex || (uint32_t) tpagIndex >= r->originalTpagCount ||
        (r->smart.active && r->smart.itemState != nullptr && (r->smart.itemState[tpagIndex] & ITEM_FINE) != 0) || !utkPlainState(r)) {
        if (utaTakes(r)) aslFineSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        else ctrDrawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        return;
    }
    utkDrawSpriteBody(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}
#endif

#ifdef CTRPORT_M0B
void CtrGameover_frameEnd(u8 flags) __asm__("goLateFrameEnd"); // the link's CtrGameover_frameEnd is gosplit's
#endif
static void goRetireTop(void);
bool CtrGameover_ownsBottom(void);

// Place the death draw on Bottom, leaving both battle scanouts in place.
GO_LATE_CODE void CtrGameover_prepare(CtrRenderer* r) {
    // The player's Game screen once room_gameover has loaded, after the Midfight commit of a
    // pending Game edit (CtrMidfight_roomLoaded, inside the room load that follows the entry's snapshot), and with a
    // battle's automatic move up told apart (GO_UP: the player's screen is the Bottom though the game sits on the Top).
    bool CtrLayout_autoUp(void);
    go.flags = (go.flags & ~(GO_GAME|GO_UP)) | (CtrScreens_game ? GO_GAME : 0) | (CtrLayout_autoUp() ? GO_UP : 0);
    CtrGpu_waitIdle();
    while (!CtrPacer_screenReady(GFX_TOP)) CtrScreens_pacerWaitShown(GFX_TOP, true);
    while (!CtrPacer_screenReady(GFX_BOTTOM)) CtrScreens_pacerWaitShown(GFX_BOTTOM, true);
    CtrLog_setConsoleEnabled(false);
    CtrRenderer_bsLeave8(&r->base, false);
    CtrLayout_gameoverRole(&r->base, true);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_BGR8_OES);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    CtrPacer_setGameScreen(GFX_BOTTOM);
    CtrScreens_onBottom = true;
    go.display = CtrRenderer_bsMoveGame(&r->base, true, 0);
    CtrScreens_game = 1;
    CtrScreens_gameGiven = true;
    go.frame = 0; // until the Top's retire: the Bottom buffer the last transferring present drew to (frameEnd)
    go.flags = (go.flags & ~GO_ENTER) | GO_TOP_PENDING;
}

// The Top's retire at entry, stepped at presents like the hand-back's (CtrGameover_backStep): at the present that
// finds the Bottom's LCD scanning the first game over frame, the Top's spare is cleared and shown RGB565 (no refresh
// wait); at the first later present that finds that flip shown, the consoles move onto it, single buffered.
// Measured without this (Undyne, the entry frame held 47 ms): the entry's present waited for the
// Bottom's flip after its transfer and then for the Top's, one more refresh in the entry frame (the Bottom's first
// flip at vblank 1836, the Top's black at 1837, the next game frame at 1839, not 1838).
static GO_LATE_CODE void goRetireTop(void) {
    CtrLog_beginConsole();
    // A screenshot taken during the hold can leave the Top single buffered.
    gfxSetDoubleBuffering(GFX_TOP, true);
    u8* spare = CtrPacer_backFramebuffer(GFX_TOP, GFX_LEFT);
    memset(spare, 0, 400u*240u*2u);
    CtrArgui_paintPrepared(spare, GFX_TOP, true);
    GSPGPU_FlushDataCache(spare, 400u*240u*2u);
    gfxSetScreenFormat(GFX_TOP, GSP_RGB565_OES);
    CtrScreens_pacerShow(GFX_TOP);
    CtrLog_endConsole();
    go.flags |= GO_TOP_RETIRING;
}

static GO_LATE_CODE void goRetireStep(void) {
    if (!CtrPacer_screenReady(GFX_TOP)) return;
    CtrLog_beginConsole();
    gfxSetDoubleBuffering(GFX_TOP, false);
    CtrScreens_moveConsoles(true);
    CtrLog_endConsole();
    go.flags &= ~GO_TOP_RETIRING;
}

// The physical buffer a screen's LCD scans now (framebuffer A or B by the select bit): what is shown, where a pending
// or held flip says nothing (0x400468 the Top's registers, 0x400568 the Bottom's).
static GO_LATE_CODE uint32_t goScans(uint32_t regs) {
    u32 reg[5] = { 0 };
    GSPGPU_ReadHWRegs(regs, reg, sizeof(reg)); // framebuffer A, B, format, -, select
    return (reg[4] & 1u) != 0 ? reg[1] : reg[0];
}

// GO_KEEP at each present's end, before its transfer (CtrGameover_frameEnd; a skipped end calls none). The first reads
// the page the exit's move left on the Bottom's LCD (the move waits until it is scanned, and no transfer runs before
// this): that page, kept. Another page scanned is the next room's own Bottom flip: the hold ends, nothing asked again.
// GO_KEEP_PRESENTS presents still on the kept page (no owner took the Bottom: a refused Split return) end it with the
// whole set-up asked again at the next yield (GO_BACK_SETUP, CtrGameover_yield), as after a hand-back.
// The presents are counted in go.display's low four bits (a framebuffer's physical address is 16-byte aligned), never
// go.frame: the fight's first Draw latches its SOUL there (goSoulLatch), which ended the hold at that frame's present
// with the set-up asked again, and the re-run set-up showed one black Bottom between the refusal's white and the
// fight's.
static GO_LATE_CODE void goKeepStep(void) {
    _Static_assert(GO_KEEP_PRESENTS < 16, "the keep's count fits the page's alignment");
    uint32_t shown = goScans(0x400568u);
    if (go.display == 0) go.display = shown;
    else if (shown != (go.display & ~15u)) {
        go.flags &= ~(uint32_t) GO_KEEP;
        return;
    }
    if ((++go.display & 15u) >= GO_KEEP_PRESENTS) go.flags = (go.flags & ~(uint32_t) GO_KEEP) | GO_BACK_SETUP;
}

#ifdef CTRPORT_M0B
void CtrGameover_backStep(void);
// A held page (or its deferred setup) does not own go.frame; it can hold a stale SOUL record too.
static inline __attribute__((always_inline)) void goMapDrop(void) {
    if ((go.flags & ~(uint32_t) (GO_FAKE_SEEN | GO_SPLITA | GO_KEEP | GO_BACK_SETUP)) == 0) go.frame = -4;
}
static bool goMapRoom(const Runner* runner, int32_t to);
static void goMapPresent(void);
#endif
GO_LATE_CODE void CtrGameover_frameEnd(u8 flags) {
    if ((go.flags & GO_TOP_PENDING) == 0) {
        if ((go.flags & GO_TOP_RETIRING) != 0) goRetireStep();
#ifdef CTRPORT_M0B
        goMapPresent();
        CtrGameover_backStep();
#endif
        if ((go.flags & GO_KEEP) != 0) goKeepStep();
        C3D_FrameEnd(flags);
        return;
    }

    // Before this present's transfer, the last transfer's flip (normally shown long since; else waited for, as the
    // pacer would): once the Bottom's LCD scans the buffer a game over frame went to, the Top retires. A skipped,
    // dropped or transfer-free present keeps both old scanouts, and the next transferring one is the one looked for.
    // Nothing waits after a transfer.
    if (!CtrPacer_screenReady(GFX_BOTTOM)) {
        CtrGpu_waitIdle();
        while (!CtrPacer_screenReady(GFX_BOTTOM)) CtrScreens_pacerWaitShown(GFX_BOTTOM, true);
    }
    if (go.frame != 0 && goScans(0x400568u) == (uint32_t) go.frame) {
        go.flags &= ~GO_TOP_PENDING;
        CtrGpu_waitIdle();
        goRetireTop();
    } else {
        go.frame = (int32_t) osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT));
    }
    C3D_FrameEnd(flags);
}

#ifdef CTRPORT_M0B
// The composer's own fights (backend 2, the draw path: every composed interval) draw the SOUL from
// pieces, never through goDrawSprite, so a death there recorded no shown place and the whole death went to the game
// screen (in Split with Sans, the heart jumped to the top screen). When the frame on the screens is a
// composed Split frame, the place is taken at the room change from the SOUL instance, through that frame's bottom
// map (the stylus's; CtrLayout_bottomView, CtrLayout_bottomSeam), exactly as goDrawSprite takes a legacy one. The
// instance's place is the one the game itself hands room_gameover. Legacy-armed fights keep their draw record.
static const char goComposedSaid[] GO_LATE_DATA =
    "gameover: room %d frame %d: the SOUL's composed Split place %s (shown %d,%d)%s\n";
static const char goComposedWords[] GO_LATE_DATA =
    "taken\0has no SOUL instance\0has no bottom map\0\0; GAME OVER stays on the game screen (UNEXPECTED)";
static const char goHandSaid[] GO_LATE_DATA =
    "gameover: room %d frame %d: GAME OVER handed to the game screen, %d frames after the title appeared "
    "(the title's frames on the SOUL's screen while shards fell there; deathheart stopgap b)\n";
static const char goLegacySaid[] GO_LATE_DATA =
    "gameover: room %d frame %d: the SOUL's place from the legacy draw record (shown %d,%d)%s\n";
static const char goExpected[] GO_LATE_DATA = " (EXPECTED)";
static const char goUnshown[] GO_LATE_DATA =
    "has no shown SOUL (no composed present and no SOUL draw in this room)";
static const char goStaysSaid[] GO_LATE_DATA =
    "gameover: room %d frame %d: GAME OVER stays on the SOUL's screen, the player's Game screen%s (EXPECTED)\n";
static const char goUpWords[] GO_LATE_DATA =
    " (the battle's move up ends with the room)";
static const char goTopSaid[] GO_LATE_DATA =
    "gameover: the Top first showed a game frame %d presents after the hand-back; the Bottom touched at that present\n";
static const char goBackSaid[] GO_LATE_DATA =
    "gameover: the Bottom given back to the consoles %d presents after the hand-back; Renderer: the game shows on the "
    "top screen\n";
static const char goHandDownSaid[] GO_LATE_DATA =
    "gameover: room %d frame %d: GAME OVER handed down to the Game screen, the Bottom, %d frames after the title "
    "appeared (the death on the Top, the SOUL's screen; deathscreens)\n";

// The SOUL's screen at a death, read at the room change to room_gameover from this room's fresh,
// held shown place (a SOUL draw's record or the composed fallback; goSplit.map), by CtrGameover_m0bRoom (goSoulScreen).
// A Stylus move (any battle layout: the whole fight below) and a fight without 3DS battles move the death to the Bottom
// as before. With 3DS battles on (the setting the Split Game Over follows) the place decides: the SOUL's burst plays
// on the screen it was on, GAME OVER shows on the player's Game screen, and the words show on the
// other.
// - On the Bottom, or across its top edge (some of the heart's 16 sprite rows there, the hinge): moved there, as before.
// - Wholly above it (the Top, or the gap between the screens): the death stays on the game screen, the Top; with his
//   Game screen the Bottom (a battle's move up, or his setting) GAME OVER goes down to it once the shards are gone
//   (GO_SOULTOP, goStopgapHand), the title drawn there from its first frame meanwhile (goTitleArm).
// - Unknown (no place of this room, or the pair not held): the death and GAME OVER stay on the game screen, as PC's,
//   said by CtrGameover_m0bRoom.
static const char goPlaceHinge[] GO_LATE_DATA =
    "gameover: room %d frame %d: the SOUL across the Bottom's top edge (shown %d,%d): its death plays on the Bottom "
    "(EXPECTED)\n";
static const char goPlaceTop[] GO_LATE_DATA =
    "gameover: room %d frame %d: the SOUL shown above the Bottom (shown %d,%d): its death plays on the Top%s (EXPECTED)\n";
static const char goPlaceDown[] GO_LATE_DATA = "; GAME OVER goes down to the Game screen, the Bottom";

// The hand-back to the game screen (the title is drawn on the game screen from its first
// frame while the shards finish beside it). GAME OVER appears on the player's game screen. While the death runs on
// the SOUL's screen, the game is given back to the player's screen at the first frame boundary at which the title
// exists and no shard is on that screen any more (the game's own instances, at the place they are drawn: their place
// plus the death's shift). The defeated heart (GO_DEFEATED) is not asked: it is room_gameover's controller and lives
// the whole room (it runs the GAME OVER text), and its heart is never drawn once the shards exist. Presentation only:
// the move is the room exit's own hand-back. This runs in the room-change link of every frame, after the frame's
// endFrame (postkick), outside any frame.
static GO_LATE_CODE bool goShardShown(Runner* runner) {
    uint32_t obj = go.id[GO_SHARD];
    if (obj >= runner->dataWin->objt.count) return false;
    Instance** list = runner->instancesByObject[obj];
    float w = runner->currentRoom != nullptr ? (float) runner->currentRoom->width : 640.0f;
    float h = runner->currentRoom != nullptr ? (float) runner->currentRoom->height : 480.0f;
    for (ptrdiff_t i = 0; arrlen(list) > i; i++) {
        const Instance* s = list[i];
        if (!s->active || s->destroyed) continue;
        float x = s->x+go.dx, y = s->y+go.dy;
        if (x > -24.0f && w+24.0f > x && y > -24.0f && h+24.0f > y) return true;
    }
    return false;
}
static GO_LATE_CODE void goStopgapHand(Runner* runner) {
    // A death on the Top with his Game screen the Bottom (GO_SOULTOP): once the title exists and no shard
    // is left in the room, GAME OVER goes down to his screen, by the entry's own move at the next frame (GO_ENTER,
    // CtrGameover_prepare, which reads his screen again); from then on it is a death on his screen (it stays). A Game
    // screen edit that took the game below meanwhile leaves nothing to hand.
    if ((go.flags & GO_SOULTOP) != 0) {
        if (go.dw != runner->dataWin || runner->currentRoomIndex != go.id[GO_ROOM] ||
            (uint32_t) go.id[GO_LOGO] >= runner->dataWin->objt.count ||
            arrlen(runner->instancesByObject[go.id[GO_LOGO]]) == 0) return;
        if ((go.flags & GO_LOGO_SEEN) == 0) {
            go.flags |= GO_LOGO_SEEN;
            go.frame = runner->frameCount;
        }
        go.dx = go.dy = 0.0f; // the shards at their own place: nothing moves them on the game screen
        if (goShardShown(runner)) return;
        if (CtrScreens_onBottom) {
            go.flags &= GO_SPLITA;
            return;
        }
        logInfo(goHandDownSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, (int) (runner->frameCount-go.frame));
        go.flags = GO_ACTIVE | GO_ENTER | GO_DELTA | GO_LOGO_SEEN | (go.flags & GO_SPLITA) |
                   (CtrScreens_game ? GO_GAME : 0) | (CtrScreens_gameGiven ? GO_GIVEN : 0);
        CtrLog_setConsoleEnabled(false);
        return;
    }
    // An automatic move up (GO_UP) means the player's selected game screen was the Bottom.
    if ((go.flags & (GO_ACTIVE|GO_ENTER|GO_TOP_PENDING|GO_TOP_RETIRING)) != GO_ACTIVE || go.dw != runner->dataWin ||
        runner->currentRoomIndex != go.id[GO_ROOM] || (uint32_t) go.id[GO_LOGO] >= runner->dataWin->objt.count ||
        arrlen(runner->instancesByObject[go.id[GO_LOGO]]) == 0) return;
    bool stays = (go.flags & (GO_GAME|GO_UP)) != 0;
    if ((go.flags & GO_LOGO_SEEN) == 0) {
        go.flags |= GO_LOGO_SEEN;
        go.frame = runner->frameCount; // unused while active: the title's first frame
        if (stays) logInfo(goStaysSaid, (int) runner->currentRoomIndex, (int) runner->frameCount,
                           (go.flags & GO_UP) != 0 ? goUpWords : goComposedWords + 45);
    }
    if (stays || goShardShown(runner)) return;
    // The move to his screen without scanoutMove's refresh waits (its 73 ms held frame at f617 Sans, f771 Undyne), and
    // with the Bottom untouched (no flip, no clear) until the Top has shown a game frame (measured: both
    // screens black for three refreshes when the Bottom was cleared before the Top's first flip was shown). Here,
    // between frames, the frame just ended has its Bottom flip pending; that flip is waited for (at most this frame's
    // own slot, which the next present waits for anyway), so the pacer's game screen moves with nothing held. The Top
    // becomes the game's double-buffered BGR8 screen and the pair is placed (the next present draws there). Its back
    // buffer is go.display; with a Split title's last flip still pending, goBackScans retakes it at that present.
    CtrGpu_waitIdle();
    while (!CtrPacer_screenReady(GFX_BOTTOM)) CtrScreens_pacerWaitShown(GFX_BOTTOM, true);
    logInfo(goHandSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, (int) (runner->frameCount-go.frame));
    CtrRenderer* r = (CtrRenderer*) runner->renderer;
    CtrScreens_game = 0;
    CtrScreens_gameGiven = (go.flags & GO_GIVEN) != 0;
    CtrBattlesplit_gameoverReturn(runner->renderer);
    CtrRenderer_bsMoveGame(runner->renderer, false, go.display);
    gfxSetDoubleBuffering(GFX_TOP, true);
    gfxSetScreenFormat(GFX_TOP, GSP_BGR8_OES);
    go.display = osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_TOP, GFX_LEFT));
    CtrPacer_setGameScreen(GFX_TOP);
    CtrScreens_onBottom = false;
    CtrLayout_gameoverRole(runner->renderer, CtrScreens_gameBelow()); // onBottom false: places the pair, no move
    r->dlg.shown = false;
    go.flags = GO_BACK;
    go.frame = 0; // presents since the hand-back (the room exit's go.frame test is never near it)
}
// gosplit: the Top's scanout as CtrGameover_backStep counts it after the hand-back: its one call, on backStep's
// hand-back path (GO_BACK, not retiring), so no ordinary frame reaches this; backStep retires the Bottom once this
// equals go.display, and an answer of ~go.display never does. At the first present after the hand-back (go.frame 1
// there) the buffer its transfer writes is taken, the Top's back buffer, which the GPU queue reads as it lets the
// transfer through (backStep runs after CtrGpu_waitIdle and CtrPacer_frameEnding); goStopgapHand's buffer is from
// before the Top's last flip was shown. With no Top flip outstanding that buffer isn't shown (the hand-back's own
// buffer, as before). With the Top's last flip (a Split Game Over title's) still pending it is the buffer on the LCD,
// still the title's or older (bit 0 of go.display) until the LCD has left it, or shows it with no flip outstanding:
// every Top flip since is a game frame's, asked once its transfer into that buffer ran (a dropped transfer asks none).
// Readiness and the scanout are read at two times, and a vblank between them can take the title's flip: so once the Top
// is ready the scanout is read again (nothing can ask a Top flip before this present's transfer), and only that read
// counts. Never waits. Its code is in the gosplit area (GS_CODE's section; it is defined here, before backStep, so GCC
// emits the frozen section's functions in their old order).
static __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gosplit")))
uint32_t goBackScans(uint32_t regs) {
    uint32_t shown = goScans(regs);
    if (go.frame == 1) {
        go.display = osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_TOP, GFX_LEFT));
        if (shown == go.display) go.display |= 1u;
        return ~go.display;
    }
    if ((go.display & 1u) != 0) {
        if (shown == (go.display & ~1u)) {
            if (!CtrPacer_screenReady(GFX_TOP)) return ~go.display; // can't tell yet
            shown = goScans(regs);
        }
        go.display &= ~1u;
    }
    return shown;
}
// At each present after the hand-back, before its own transfer: once the Top's scanout reads the buffer the first game
// frame went to (the LCD register, not a pending-flip flag: a held flip says nothing about what is shown), the
// Bottom's spare is cleared and shown RGB565; once that flip is shown, the consoles move onto it, single buffered, as
// goRetireTop does for the Top at entry. Nothing here waits for a refresh.
GO_LATE_CODE void CtrGameover_backStep(void) {
    if ((go.flags & GO_BACK) == 0) return;
    go.frame++;
    if ((go.flags & GO_BACK_RETIRING) != 0) {
        if (!CtrPacer_screenReady(GFX_BOTTOM)) return;
        CtrLog_beginConsole();
        gfxSetDoubleBuffering(GFX_BOTTOM, false);
        { void CtrDlgtop_bindConsoles(void* shown); u16 w, h; CtrDlgtop_bindConsoles(CtrPacer_shownFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h)); } CtrScreens_moveConsoles(false); // deathheart: the consoles first bound to the Bottom's cleared page (main.c's exported pointer rebinding), as the menu's page is still the Top's (the title since the hand-back): the move then copies nothing
        CtrLog_endConsole();
        logInfo(goBackSaid, (int) go.frame);
        go.flags &= GO_BACK_SETUP; // a held set-up's Bottom part is asked for at the next yield (CtrGameover_yield)
        go.frame = -4;
        return;
    }
    uint32_t shown = goBackScans(0x400468u), display = go.display; if (shown != display) return; // display: after it
    logInfo(goTopSaid, (int) go.frame);
    CtrGpu_waitIdle();
    CtrLog_beginConsole();
    CtrScreens_noticeShown = false;
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    u8* spare = CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT);
    memset(spare, 0, 320u*240u*3u);
    CtrArgui_paintPrepared(spare, GFX_BOTTOM, false); // the RGB8 console wrapper keeps physical Bottom BGR8
    GSPGPU_FlushDataCache(spare, 320u*240u*3u);
    gfxSetScreenFormat(GFX_BOTTOM, GSP_RGB565_OES);
    CtrScreens_pacerShow(GFX_BOTTOM);
    CtrLog_endConsole();
    go.flags |= GO_BACK_RETIRING;
}

// Classify a held SOUL place above Bottom; Original or a place on Bottom needs no such handoff.
static GO_LATE_CODE void goSoulScreen(Runner* runner) {
    bool CtrLayout_autoUp(void);
    if (CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL || go.shownY >= 0.0f)
        return;
    CtrBottomView view;
    if (CtrLayout_bottomView(runner, &view) && go.shownY + 32.0f/view.roomPerPx > 0.0f) {
        logInfo(goPlaceHinge, (int) runner->currentRoomIndex, (int) runner->frameCount, (int) go.shownX, (int) go.shownY);
        return;
    }
    bool down = CtrScreens_game != 0 || CtrLayout_autoUp();
    logInfo(goPlaceTop, (int) runner->currentRoomIndex, (int) runner->frameCount, (int) go.shownX, (int) go.shownY,
            down ? goPlaceDown : goPlaceDown + sizeof(goPlaceDown) - 1);
    go.frame = -4;
    go.flags = (go.flags & GO_SPLITA) | (down ? GO_SOULTOP : 0);
}

GO_LATE_CODE void CtrGameover_m0bRoom(Runner* runner, int32_t to) {
    if (to == -1) {
        goStopgapHand(runner);
        return;
    }
    bool stale = goMapRoom(runner, to);
    if (to != go.id[GO_ROOM] || to == runner->currentRoomIndex || go.dw != runner->dataWin || (go.flags & GO_ACTIVE) != 0) return;
    if (stale) goMapDrop(); // a place read through the last room's map is none
    if ((unsigned) (runner->frameCount-go.frame) <= 2u) { // a legacy Split or Stylus fight drew the SOUL: its record
        logInfo(goLegacySaid, (int) runner->currentRoomIndex, (int) runner->frameCount, (int) go.shownX, (int) go.shownY,
                CtrLayout_targetsHeld() ? goExpected : goComposedWords + 46);
        if (CtrLayout_targetsHeld()) goSoulScreen(runner);
        return;
    }
    if (!CtrM0b_touchShown() || stale) { // stale: the map on the screens is the last room's
        if (CtrBattlesplit_gameoverOther())
            logInfo(goComposedSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, goUnshown, 0, 0, goComposedWords + 46);
        return;
    }
    Instance* soul = nullptr;
    unsigned kind = GO_HEART;
    for (; soul == nullptr && GO_FAKE >= kind; kind++) {
        uint32_t obj = go.id[kind];
        if (obj >= runner->dataWin->objt.count) continue;
        Instance** list = runner->instancesByObject[obj];
        for (ptrdiff_t i = 0; soul == nullptr && arrlen(list) > i; i++)
            if (list[i]->active && !list[i]->destroyed) soul = list[i];
    }
    CtrBottomView view;
    const char* why = goComposedWords;                       // "taken"
    if (soul == nullptr) why += 6;                           // "has no SOUL instance"
    else if (!CtrLayout_bottomView(runner, &view)) why += 27; // "has no bottom map"
    else {
        go.shownX = (soul->x-view.roomX0)/view.roomPerPx*2.0f;
        go.shownY = (soul->y-view.roomY0)/view.roomPerPx*2.0f;
        int32_t seam, lift;
        if (CtrLayout_bottomSeam(&seam, &lift) && go.shownY*0.5f+(float) lift >= (float) seam)
            go.shownY += 2.0f*(float) lift;
        go.frame = runner->frameCount;
        go.flags = kind-1u == GO_FAKE ? GO_FAKE_SEEN : 0;
    }
    bool placed = why == goComposedWords;
    logInfo(goComposedSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, why, (int) go.shownX, (int) go.shownY,
            placed && CtrLayout_targetsHeld() ? goComposedWords + 45 : goComposedWords + 46);
    if (placed && CtrLayout_targetsHeld()) goSoulScreen(runner);
}
#endif

// ===[ gosplit: the Split Game Over ]===
// With 3DS battles on, the GAME OVER title is centred vertically on the game
// screen and the Game Over words are centred vertically on the other screen, PC x kept; that screen lights for the words
// even when set Off and is otherwise black; Game Screen Bottom mirrors it; text, typing, voice, timing and flags are the
// game's. It follows the 3DS battles setting only (not the dialogue setting, not where the SOUL was). Nothing
// here writes a game variable, an instance or the RNG. Its code, constants and state are the gosplit area's, appended
// after every earlier late area (late_reserve.ld): the link's CtrGameover_yield and CtrGameover_pendingRoom are this
// area's entries, which call the unit's own bodies.
// - The room: CtrGameover_viewport reads the setting at the room's first Draw (goSplit's GS_SEEN, GS_SPLIT) and marks
//   each of a Split room's Draws (GO_SPLITA); its exit (the room change, or a Draw in another room) gives the other
//   screen back.
// - The title (the GAME OVER sprite's object, GO_LOGO): its draw place moves GO_TITLE_DY down on whichever screen shows
//   it, from its first frame (the death's screen while the shards fall, then the game screen after the hand-back).
//   utwindow_compile.py sends goDrawSprite's two draw calls (stock fade's sprite mirrors) through the title entries
//   below, and GO_ACTS sends every sprite draw of the room through goDrawSprite, so no route misses it.
// - The words: one message at a time, a message being one writer instance's life (it types every page, then destroys
//   itself). At its start the writer is latched by its instance id (no pointer kept): to the other screen when it is the
//   room's one writer, has shown no glyph yet, and the other screen can take it; to the game when it has (or when its
//   message can't be laid out here, said once). Nothing switches screens until that writer is gone; the next message
//   chooses again. The dialogue recorder (ctr_renderer.c: a dialogue object's Draw-event draws, instance by instance) is
//   armed after the pre-Draw seams and z_popbot.c's gate keeps it armed (CtrGameover_wordsAllowed); its per-instance
//   answer (__wrap_CtrDlghome_redirects) admits only the latched writer. CtrGameover_present replays the recorded quads
//   on the other screen's held target at half scale, across where that screen shows the room (PC x), moved by one
//   vertical offset fixed at the message's start: the whole message laid out as the writer lays it out (every page,
//   its control syntax, its font's glyphs at its scale, each line vspacing below the last from writingy), its block
//   the union of those glyphs and the pen's lines, centred. Nothing moves while it types, turns a page or draws a
//   taller glyph.
// - Asriel's refusal line: words without a title follow the player's chosen Game screen. Chosen Bottom: the
//   line stays with the death and its SOUL on the Bottom, at PC's place. Chosen Top: the death and its SOUL keep the
//   Bottom (the temporary role), and the line goes to the Top as above (goWordsUp), its whole block centred there
//   across as well as down (goWordsLayout's span: the Draw's own pen and font, fixed at the latch).
#define GS_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text_gosplit")))
#define GS_DATA __attribute__((section(".rodata_gosplit")))
// The room's state, apart from go.flags (which the death's lifecycle assigns whole). GS_SEEN: the room's setting is read;
// GS_SPLIT: it is a Split Game Over room. GS_WORDS: the words are on the other screen, which is lit for them; GS_FLUSH:
// they went, one more black present is owed there; GS_LIT_TOP: that screen is the Top. GS_ARMED: this frame's dialogue
// recorder is armed for the latched writer (z_popbot.c's gate's one extra yes). GS_SAID: the room's refusal is logged.
// GS_OTHER / GS_GAME: the latched message (writer: its instance id) goes to the other screen (oy, dx: its fixed
// offsets) or stays with the game. fresh: the one writer the last arm saw untyped (this frame's Draw shows its first
// glyphs at most). death: the instance id of the last death logged outside room_gameover (goSplitFrame). GS_HELD: this
// frame the room holds the screen without the game (settled, not borrowed): black there unless its words show.
// GS_TITLE: this frame the title may go to his game screen while the death's shards are still on the other
// (goTitleArm); GS_TITLE_LIT:
// a title draw with some alpha went there (from then on every one does, and that screen shows them); GS_TITLE_SAID:
// the room's refusal of that is logged. GS_WHITE_DRAW: a new Split Game Over Draw can supply a refusal sample.
// GS_WHITE_SAID and GS_WHITE_LIT log companion refusal and submission once each.
// Each flag is room state, never a fixed frame or timer of the native death.
enum { GS_SEEN=1, GS_SPLIT=2, GS_WORDS=4, GS_FLUSH=8, GS_LIT_TOP=16, GS_ARMED=32, GS_SAID=64, GS_OTHER=128, GS_GAME=256,
       GS_HELD=512, GS_TITLE=1024, GS_TITLE_SAID=2048, GS_TITLE_LIT=4096, GS_WHITE_DRAW=8192, GS_WHITE_SAID=16384,
       GS_WHITE_LIT=32768 };
static struct {
    uint32_t flags, writer, fresh, death;
    float oy;
    uint16_t vsflowey; // obj_vsflowey_heartdefeated, resolved with the data (goSplitFrame); 0: not yet
    uint8_t map;       // GO_MAP_OLD, GO_MAP_DREW, GO_MAP_PENDING (in the padding: its size stays 24 B)
    int8_t dx;         // the latched message's move across from PC x (screen pixels): its block centred, else 0
} goSplit __attribute__((section(".bss_gosplit,\"aw\",%nobits @")));
_Static_assert(sizeof(goSplit) == 24, "goSplit's size: the late statics after it keep their addresses");
#ifdef CTRPORT_M0B
// A SOUL place read through the composed map on the screens is this room's only once this room
// published that map. The map is kept over a pause present and a skipped one (ctr_m0b.inc's touch rule), and a room's
// first Draws read the last room's (CtrLayout_bottomView), so a room change with a map shown marks it the last room's
// (GO_MAP_OLD) until the first present of a Draw here (after it the map is this room's, or none): a death before then
// takes no place from it, and a record its first Draws latched through it is dropped (goMapDrop). The touch
// maps stay as they are for the stylus.
// mapguard: main.c runs a room-changing frame's room change before that frame's CtrRenderer_endFrame, whose composer
// present (BS_M0B_PRESENT: CtrM0b_present, then CtrM0b_touchPresent) can still publish that frame's map, the last
// room's. So a room change with no map shown leaves the question open (GO_MAP_PENDING) until main's next yield
// (goMapYield), the first call after that present and before this room's first Step or Draw.
#define GO_MAP_PENDING 4
// At every room change (CtrGameover_m0bRoom): whether the map was the last room's before it.
static GS_CODE bool goMapRoom(const Runner* runner, int32_t to) {
    bool stale = (goSplit.map & GO_MAP_OLD) != 0;
    if (to != runner->currentRoomIndex) goSplit.map = CtrM0b_touchShown() ? GO_MAP_OLD : GO_MAP_PENDING;
    return stale;
}
// At main's once-a-frame yield (CtrGameover_splitYield): a map shown now that was not at the room change is the last
// room's; and the frame's Draw mark goes.
static GS_CODE void goMapYield(void) {
    if (goSplit.map == GO_MAP_PENDING) goSplit.map = CtrM0b_touchShown() ? GO_MAP_OLD : 0;
    goSplit.map &= (uint8_t) ~GO_MAP_DREW;
}
// At every present (CtrGameover_frameEnd).
static GS_CODE void goMapPresent(void) {
    if ((goSplit.map & (GO_MAP_OLD | GO_MAP_DREW)) != (GO_MAP_OLD | GO_MAP_DREW)) return;
    goSplit.map = 0;
    goMapDrop();
}
#endif
void CtrDimlight_topBacklight(void* renderer, bool off);

#if GO_SPLIT_DEATH
static struct {
    uint32_t page;
    int32_t fromRoom;
    uint16_t object;
    uint8_t alpha, panel, presents;
    bool bottomLight, returnTopLight, recheck;
} goWhite __attribute__((section(".bss_gosplit,\"aw\",%nobits @")));
static const char goWhiteObject[] GS_DATA = "obj_screenwhiter";

static GS_CODE bool goWhiteKeeps(uint8_t panel) {
    return goWhite.presents != 0 && goWhite.panel == panel;
}

// Don't darken a borrowed Top. If it comes back while the room still owns the spare, restore the ordinary light.
static GS_CODE void goWhiteRestoreTop(CtrRenderer* r) {
    if (!goWhite.returnTopLight) return;
    if (CtrScreens_onBottom) {
        if (r->bottomYielded || CtrLayout_topHolder() != CTR_LAYOUT_TOP_FREE) return;
        CtrDimlight_topBacklight(r, goOtherOff(r, true) && r->screenshotNoticeUntil == 0);
    }
    goWhite.returnTopLight = false;
}

// A fade owns only the light it claimed. A replacement picture or a new game role owns its own light.
static GS_CODE void goWhiteRelease(CtrRenderer* r, bool replacement) {
    if (goWhite.bottomLight) {
        goWhite.bottomLight = false;
        if (!replacement && (go.flags & GO_ACTIVE) == 0) {
            r->dlg.shown = false;
            if (!CtrScreens_onBottom) CtrGameover_bottomBacklight(r);
        }
    }
    if (goWhite.presents != 0) return; // returning battle will take the page, not the Off set-up
    if (!replacement && goWhite.panel == GW_TOP) goWhite.returnTopLight = true;
    goWhite.panel = GW_NONE;
    goWhiteRestoreTop(r);
}

static GS_CODE void goWhiteStopKeep(void) {
    goWhite.presents = 0;
    goWhite.panel = GW_NONE;
}

void CtrGameover_splitFrameEnd(u8 flags) __asm__("CtrGameover_frameEnd");
GS_CODE void CtrGameover_splitFrameEnd(u8 flags) {
    if (goWhite.presents != 0) {
        bool top = goWhite.panel == GW_TOP;
        gfxScreen_t screen = top ? GFX_TOP : GFX_BOTTOM;
        // The first settled read excludes a still-pending flip from the death room. No other owner can flip this
        // page through Off set-up or the consoles while it is kept; a different scanned page is the successor's.
        if (CtrPacer_screenReady(screen)) {
            uint32_t shown = goScans(top ? 0x400468u : 0x400568u);
            if (goWhite.page != 0 && shown != goWhite.page) goWhiteStopKeep();
            else goWhite.page = shown;
        }
        if (goWhite.presents != 0 && ++goWhite.presents > GO_KEEP_PRESENTS) {
            goWhiteStopKeep();
            goWhite.recheck = true;
        }
    }
    CtrGameover_frameEnd(flags);
}
#endif

// A moved death whose player chose the Top (neither GO_GAME nor GO_UP): the death holds the Bottom only for the room,
// and the Top, the screen without the game meanwhile, is still his Game screen. Asriel's refusal line goes there once
// the death's entry is done (goWordsArm), and that screen's light stays his Game screen's (goWordsDark).
static GS_CODE bool goWordsUp(void) {
    return (go.flags & (GO_ACTIVE | GO_GAME | GO_UP)) == GO_ACTIVE;
}

// The other screen's light back to his setting: the Top as the dialogue's Top replay gives it back (dlgtopShown), the
// Bottom through its owner (CtrGameover_bottomBacklight), with the dialogue flag that held it lit (and the consoles off
// it) cleared, unless the death's lifecycle holds that flag itself (GO_ACTIVE).
static GS_CODE void goWordsDark(CtrRenderer* r) {
    extern bool CtrScreens_otherOff;
    if ((goSplit.flags & GS_LIT_TOP) != 0) {
        CtrDimlight_topBacklight(r, CtrScreens_otherOff && r->screenshotNoticeUntil == 0 && !goWordsUp());
    } else {
        if ((go.flags & GO_ACTIVE) == 0) r->dlg.shown = false;
        CtrGameover_bottomBacklight(r);
    }
    goSplit.flags &= ~(uint32_t) (GS_WORDS | GS_FLUSH | GS_LIT_TOP);
}

// The room's end: the other screen's light given back, the room's state cleared, and after a Split room the screens'
// roles given again by the next set-up (its Draws took the bottom role, goWordsArm).
static GS_CODE void goSplitEnd(CtrRenderer* r) {
#if GO_SPLIT_DEATH
    goWhiteRelease(r, false);
    goWhite.returnTopLight = false; // subsequent setup owns its light, including any current borrower
    goWhite.alpha = 0;
#endif
    if ((goSplit.flags & GS_WORDS) != 0) goWordsDark(r);
    if ((goSplit.flags & GS_SPLIT) != 0) r->displayDirty = true;
    goSplit.flags = 0;
    go.flags &= ~(uint32_t) GO_SPLITA;
}

static void goSpeechYield(CtrRenderer* r, bool yield);
static void goSpeechReset(CtrRenderer* r, bool settle);
// The link's CtrGameover_yield and CtrGameover_pendingRoom. Main's once-a-frame yield, before the
// Step: GO_SPLITA cleared, as the unit's yield reads go.flags whole (the next Draw marks it again). The room change:
// leaving a Split Game Over room gives its other screen back before the death's own exit restores the screens.
void CtrGameover_splitYield(Renderer* renderer, bool yield) __asm__("CtrGameover_yield");
GS_CODE void CtrGameover_splitYield(Renderer* renderer, bool yield) {
    go.flags &= ~(uint32_t) GO_SPLITA;
#if GO_SPLIT_DEATH
    goMapYield();
    goSplit.flags &= ~(uint32_t) GS_WHITE_DRAW;
    if (yield && (go.flags & GO_ACTIVE) == 0 && goWhite.presents != 0) {
        goWhiteStopKeep(); // a real borrower is the new owner, not a fade frame
        goWhite.recheck = true;
    }
    if (goWhite.recheck) {
        ((CtrRenderer*) renderer)->displayDirty = true;
        goWhite.recheck = false;
    }
#endif
    goSpeechYield((CtrRenderer*) renderer, yield);
    CtrGameover_yield(renderer, yield);
}
void CtrGameover_splitPendingRoom(Runner* runner) __asm__("CtrGameover_pendingRoom");
GS_CODE void CtrGameover_splitPendingRoom(Runner* runner) {
    int32_t to = runner->pendingRoom;
    if (to != -1) goSpeechReset((CtrRenderer*) runner->renderer, true);
    if (to != -1 && to != runner->currentRoomIndex) {
        CtrRenderer* r = (CtrRenderer*) runner->renderer;
#if GO_SPLIT_DEATH
        if (goWhite.presents != 0) {
            goWhiteStopKeep();
            r->displayDirty = true;
        }
        // Only the same battle's return takes a submitted refusal page. With no moved death's Bottom hold,
        // this also protects a death that stayed on physical Top from the shared-backlight Off clear.
        if (goWhite.panel != GW_NONE && !r->bottomYielded &&
            goWhite.panel == (CtrScreens_onBottom ? GW_TOP : GW_BOTTOM) &&
            (goWhite.panel != GW_TOP || CtrLayout_topHolder() == CTR_LAYOUT_TOP_FREE) &&
            to >= 0 && to == goWhite.fromRoom) {
            goWhite.page = 0;
            goWhite.presents = 1;
        }
#endif
        if (goSplit.flags != 0) goSplitEnd(r);
#if GO_SPLIT_DEATH
        goWhite.fromRoom = go.dw == runner->dataWin && to == go.id[GO_ROOM] ? runner->currentRoomIndex : -1;
#endif
    }
    CtrGameover_pendingRoom(runner);
#if GO_SPLIT_DEATH
    // An existing role move already gave the kept companion to the game (the moved death's GO_KEEP is separate).
    if (goWhiteKeeps(CtrScreens_onBottom ? GW_BOTTOM : GW_TOP)) goWhiteStopKeep();
#endif
}

// The title's two draw entries (goDrawSprite's ctrDrawSprite and utkDrawSpriteBody calls, routed to stock fade's
// mirrors and then here by utwindow_compile.py): the draw place, and, while the death's shards still fall on the SOUL's
// screen and his game screen is the other one (GS_TITLE, goTitleArm), the screen: from its first draw with some alpha
// (before that it shows nowhere), the title's draw goes to the dialogue recorder, which CtrGameover_present replays on
// his game screen, so none of it reaches the SOUL's screen. The recorder's per-instance answer is given for this one
// draw (dlgRedirecting's cache: it asks nothing more for the instance it last answered); the recorder's state before the draw is put back after it.
void CtrStockFade_sprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
static inline __attribute__((always_inline)) bool goTitleDraw(const Renderer* renderer) {
    const Runner* runner = renderer->runner;
    const Instance* inst = runner != nullptr && runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
    return (go.flags & GO_SPLITA) != 0 && inst != nullptr && go.dw == runner->dataWin && inst->objectIndex == go.id[GO_LOGO];
}
typedef struct { Instance* inst; bool armed, answer, routed; } GoTitleRec;
static inline __attribute__((always_inline)) GoTitleRec goTitleRecord(Renderer* renderer, float alpha) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    GoTitleRec was = { r->dlg.lastInst, r->dlg.armed, r->dlg.lastAnswer,
                       (goSplit.flags & GS_TITLE) != 0 && (alpha > 0.0f || (goSplit.flags & GS_TITLE_LIT) != 0) };
    if (was.routed) {
        goSplit.flags |= GS_TITLE_LIT;
        r->dlg.armed = true;
        r->dlg.lastInst = renderer->runner->vmContext->currentInstance;
        r->dlg.lastAnswer = true;
    }
    return was;
}
static inline __attribute__((always_inline)) void goTitleRecorded(Renderer* renderer, GoTitleRec was) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (!was.routed) return;
    r->dlg.armed = was.armed;
    r->dlg.lastInst = was.inst;
    r->dlg.lastAnswer = was.answer;
}
GS_CODE void CtrGameover_titleSprite(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                          float sx, float sy, float angle, uint32_t color, float alpha) {
    if (!goTitleDraw(renderer)) {
        CtrStockFade_sprite(renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
        return;
    }
    GoTitleRec was = goTitleRecord(renderer, alpha);
    CtrStockFade_sprite(renderer, tpag, x, y + GO_TITLE_DY, ox, oy, sx, sy, angle, color, alpha);
    goTitleRecorded(renderer, was);
}
#ifndef CTRPORT_RENDER_TIMING
void CtrStockFade_coarseSprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
GS_CODE void CtrGameover_titleCoarse(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                          float sx, float sy, float angle, uint32_t color, float alpha) {
    if (!goTitleDraw(renderer)) {
        CtrStockFade_coarseSprite(renderer, tpag, x, y, ox, oy, sx, sy, angle, color, alpha);
        return;
    }
    GoTitleRec was = goTitleRecord(renderer, alpha);
    // A moved title is drawn once, by the sprite entry. The coarse body's full-way fallback
    // (utkDrawSpriteBody's ctrDrawSprite calls, which utwindow_compile.py sends back through goDrawSprite) re-enters the
    // title entry and moves it a second time: always while the recorder is armed (recordingSurface:
    // title rows 134-222 on the Bottom, 76-163 once the game drew it there), and for any draw that goes the full way.
    CtrStockFade_sprite(renderer, tpag, x, y + GO_TITLE_DY, ox, oy, sx, sy, angle, color, alpha);
    goTitleRecorded(renderer, was);
}
#endif

#if GO_SPLIT_DEATH
C3D_RenderTarget* CtrLayout_gameoverOther(Renderer* renderer);
// The renderer's own presenters, by their assembler names (the stock fade mirror's way): the replay's GPU primitives.
// Each name is a whole entry in the ordinary pass, so this unit calls it with the full AAPCS contract; utwindow_compile's
// game-over reference check fails the build when one is not (GCC inlines emitColoredQuad everywhere, and keeps only
// bindTarget.part.0, so bindTarget is called as the stock fade calls it, and a colour quad as emitColoredQuad draws it).
void goCopyState(CtrRenderer*) __asm__("copyState");
void goProjection(CtrRenderer*) __asm__("screenProjection");
void goFlush(CtrRenderer*) __asm__("flushBatch");
void goQuad(CtrRenderer*, C3D_Tex*, const float*, const float*, float, float, float, float, const CtrColor*)
    __asm__("emitQuad");
void goPageTiles(CtrRenderer*, CtrPage*, float, float, float, float, const float*, const float*, const CtrColor*)
    __asm__("emitPageTiles");
CtrPage* goSpritePage(CtrRenderer*, int16_t) __asm__("surfaceSpritePage");

// The writer's variables read here (the typer's text setup sets them at its Create, the JA font and pitch included;
// base writer's Draw and its newline script use them as below).
static const char goWordsPages[] GS_DATA = "mystring";      // its pages, as its Create copied them
static const char goWordsPitchName[] GS_DATA = "vspacing";   // its line pitch (the newline script's step)
static const char goWordsTopName[] GS_DATA = "writingy";     // its first line's top
static const char goWordsFontName[] GS_DATA = "myfont";      // its font (draw_text_transformed's)
static const char goWordsScaleName[] GS_DATA = "vtextscale"; // its glyphs' vertical scale
static const char goWordsVertName[] GS_DATA = "vtext";       // vertical text (columns, not rows)
static const char goWordsEdgeName[] GS_DATA = "writingxend"; // its wrap edge (a new line past it)
static const char goWordsTypedName[] GS_DATA = "stringpos";  // how far it has typed on its page
static const char goWordsPageName[] GS_DATA = "stringno";    // its page
static const char goWordsLeftName[] GS_DATA = "writingx";    // each line's first pen place
static const char goWordsStepName[] GS_DATA = "spacing";     // the pen's step after a letter
static const char goWordsWideName[] GS_DATA = "htextscale";  // its glyphs' horizontal scale
static const char goWordsLangName[] GS_DATA = "language";    // global: "en" or "ja"
static const char goWordsTyperName[] GS_DATA = "typer";      // global: the typer (18 has its own kerning)
static const char goWordsJa[] GS_DATA = "ja";
static const char goWordsEn[] GS_DATA = "en";
static const char goWordsColours[] GS_DATA = "RGWYXBOLPp";   // the colour escapes ("\R" ...): no layout of their own
static const char goWordsSaid[] GS_DATA =
    "gameover: room %d frame %d: the Game Over words stay with the game: %s (UNEXPECTED)\n";
static const char goUntitledSaid[] GS_DATA =
    "gameover: room %d frame %d: words without the GAME OVER title (the refusal) keep PC's place (EXPECTED)\n";
static const char goWhyMany[] GS_DATA = "more than one writer";
static const char goWhyEarly[] GS_DATA = "its message showed with the game before it could go to the other screen";
static const char goWhyPages[] GS_DATA = "no whole message in its pages";
static const char goWhyPen[] GS_DATA = "no pen (writingy, vspacing, vtextscale) or vertical text";
static const char goWhyWrap[] GS_DATA = "its wrap edge is inside the room";
static const char goWhyFont[] GS_DATA = "a font this layout doesn't model";
static const char goWhyMarkup[] GS_DATA = "markup this layout doesn't model";
static const char goWhyCentre[] GS_DATA = "its block is too far from the room's centre";

// Whether the death stays on the player's selected screen.
static GS_CODE bool goDeathStays(void) {
    return (go.flags & (GO_GAME | GO_UP)) != 0;
}

// The game screen is where it stays for the room: no entry or retire step and no hand-back running, and either the
// hand-back made (GO_ACTIVE clear) or the death's screen the player's own.
static GS_CODE bool goWordsSettled(void) {
    if ((go.flags & (GO_ENTER | GO_TOP_PENDING | GO_TOP_RETIRING | GO_BACK | GO_BACK_RETIRING | GO_SOULTOP)) != 0)
        return false;
    return (go.flags & GO_ACTIVE) == 0 || goDeathStays();
}

// The writer: the room's one live instance whose Draw the dialogue policy records (the defeated heart's writer; the
// title, the heart and the faders are none). count: how many there are; titled: whether the title exists (the words
// of a Game Over come after it; the refusal's line in Asriel's fight comes without one).
static GS_CODE Instance* goWordsWriter(const CtrRenderer* r, Runner* runner, unsigned* count, bool* titled) {
    const CtrDialoguePolicy* policy = &r->dlg.policy;
    *count = 0;
    *titled = false;
    if (policy->redirect == nullptr || runner->instancesByObject == nullptr ||
        (uint32_t) go.id[GO_LOGO] >= runner->dataWin->objt.count) return nullptr;
    *titled = arrlen(runner->instancesByObject[go.id[GO_LOGO]]) != 0;
    Instance* writer = nullptr;
    for (ptrdiff_t i = 0; arrlen(runner->instances) > i; i++) {
        Instance* inst = runner->instances[i];
        if (!inst->active || inst->destroyed || 0 > inst->objectIndex || inst->objectIndex >= policy->objectCount ||
            policy->redirect[inst->objectIndex] == 0) continue;
        writer = inst;
        ++*count;
    }
    return *count == 1 ? writer : nullptr;
}

// A non-owning read of one of the writer's variables (nothing inserted, no reference taken). flatten: the map's inline
// lookup is compiled into this body (only this unit's own sections are kept from its pass, never a header's copy).
static GS_CODE __attribute__((flatten)) RValue goMember(const Runner* runner, const Instance* inst, const char* name) {
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = vm != nullptr ? shgeti(vm->varNameMap, (char*) name) : -1;
    return slot >= 0 ? IntRValueHashMap_get(&inst->selfVars, vm->varNameMap[slot].value) : RValue_makeUndefined();
}

static GS_CODE float goWordsReal(const Runner* runner, const Instance* writer, const char* name) {
    RValue v = goMember(runner, writer, name);
    return v.type == RVALUE_REAL ? (float) v.real : v.type == RVALUE_INT32 ? (float) v.int32 : NAN;
}

// The writer's whole message laid out as base writer's Draw lays it out, page after page until the one that ends it
// ('/' then '%': its halt 2, gone at the next confirm; "%%": gone at once; a lone '%' or a '/' halt turns to the next
// page): '&' a new line vspacing down (the newline script), "^n" a pause, "\X" with X a colour escape nothing drawn,
// every other character a glyph of its font at its scale from its line's top. The block: from writingy to the lowest
// of the pen's last line and every glyph's bottom (room pixels; GameMaker's glyph cells hang from the line's top, and
// the renderer lifts them by the font's ascender offset). nullptr when laid out, else why it can't be (nothing guessed).
// span (Asriel's refusal line on the chosen Top): the block across too, and both axes in the font the Draw
// draws with (its font script: with language "ja", fonts 1, 2 and 4 are 13, 14 and 17). Its edges are the inked
// glyphs' (no space, '#' or ideographic space), [0] left and [1] right. Each line's pen starts at writingx; a letter
// is drawn at the pen (its glyph's quad from offset to offset + width at htextscale), then the pen steps by spacing,
// less with "ja" half of it (floored) after a space or a half-width letter (U+FF61 on) and 0.4 of it (floored) after
// another below U+0400 or U+2013. What changes the pen otherwise (the "en" kerning of writer fonts 8 and 9 and of
// typer 18; with "ja", writer fonts 10, 11, 13 and 14; another language) isn't modelled: refused.
// flatten: the glyph lookup's inline body is compiled in here, as in goMember.
static GS_CODE __attribute__((flatten)) const char* goWordsLayout(const Runner* runner, const Instance* writer,
                                                                  float* span, float* top, float* bottom) {
    RValue pages = goMember(runner, writer, goWordsPages);
    float y0 = goWordsReal(runner, writer, goWordsTopName), pitch = goWordsReal(runner, writer, goWordsPitchName);
    float sy = goWordsReal(runner, writer, goWordsScaleName), font = goWordsReal(runner, writer, goWordsFontName);
    if (pages.type != RVALUE_ARRAY || pages.array == nullptr) return goWhyPages;
    if (!(y0 == y0) || !(pitch > 0.0f) || !(sy > 0.0f) || goWordsReal(runner, writer, goWordsVertName) != 0.0f)
        return goWhyPen;
    // No wrap: the Game Over typers' edge is 9999. One inside the room could wrap, which this doesn't lay out.
    const Room* room = runner->currentRoom;
    if (room == nullptr || !(goWordsReal(runner, writer, goWordsEdgeName) >= (float) room->width)) return goWhyWrap;
    float x0 = 0.0f, step = 0.0f, sx = 0.0f;
    bool ja = false;
    if (span != nullptr) {
        const Instance* g = runner->vmContext != nullptr ? runner->vmContext->globalScopeInstance : nullptr;
        x0 = goWordsReal(runner, writer, goWordsLeftName);
        step = goWordsReal(runner, writer, goWordsStepName);
        sx = goWordsReal(runner, writer, goWordsWideName);
        if (!(x0 == x0) || !(step == step) || !(sx > 0.0f)) return goWhyPen;
        if (g == nullptr) return goWhyFont;
        RValue lang = goMember(runner, g, goWordsLangName);
        if (lang.type != RVALUE_STRING || lang.string == nullptr) return goWhyFont;
        ja = strcmp(lang.string, goWordsJa) == 0;
        if (ja ? font == 10.0f || font == 11.0f || font == 13.0f || font == 14.0f :
                 strcmp(lang.string, goWordsEn) != 0 || font == 8.0f || font == 9.0f ||
                 goWordsReal(runner, g, goWordsTyperName) == 18.0f) return goWhyFont;
        if (ja) font = font == 1.0f ? 13.0f : font == 2.0f ? 14.0f : font == 4.0f ? 17.0f : font;
        span[0] = INFINITY;
        span[1] = -INFINITY;
    }
    const FontChunk* fonts = &runner->dataWin->font;
    if (!(font >= 0.0f) || font >= (float) fonts->count) return goWhyFont;
    Font* f = &fonts->fonts[(int32_t) font];
    if (!f->present || f->isSpriteFont || f->ascenderOffset != 0) return goWhyFont;
    float low = y0 + pitch;
    int32_t count = GMLArray_length1D(pages.array);
    for (int32_t i = 0; count > i && 32 > i; i++) {
        RValue page = GMLArray_get(pages.array, i);
        if (page.type != RVALUE_STRING || page.string == nullptr) return goWhyPages;
        const char* s = page.string;
        int32_t len = (int32_t) strlen(s), at = 0;
        float y = y0, x = x0;
        while (len > at && s[at] != '/' && s[at] != '%') {
            char c = s[at];
            if (c == '^' || c == '\\') {
                if (len > at + 1 && (c == '^' ? s[at + 1] != '0' : strchr(goWordsColours, s[at + 1]) != nullptr)) {
                    at += 2;
                    continue;
                }
                return goWhyMarkup;
            }
            if (c == '&') {
                y += pitch;
                x = x0;
                low = fmaxf(low, y + pitch);
                at++;
                continue;
            }
            uint16_t ch = TextUtils_decodeUtf8(s, len, &at);
            const FontGlyph* g = TextUtils_findGlyph(f, ch);
            if (g != nullptr) low = fmaxf(low, y + (float) g->sourceHeight * sy);
            if (span == nullptr) continue;
            if (g != nullptr && ch != ' ' && ch != '#' && ch != 0x3000) {
                float left = x + (float) g->offset * sx;
                span[0] = fminf(span[0], left);
                span[1] = fmaxf(span[1], left + (float) g->sourceWidth * sx);
            }
            x += step;
            if (ja && (ch == ' ' || ch >= 0xFF61)) x -= floorf(step * 0.5f);
            else if (ja && (0x400 > ch || ch == 0x2013)) x -= floorf(step * 0.4f);
        }
        if (at == len) return goWhyPages; // a page without its halt: the writer stops on it
        if (s[at + 1] == '%') {
            if (span != nullptr && !(span[1] > span[0])) return goWhyPages; // no ink
            *top = y0;
            *bottom = low;
            return nullptr;
        }
    }
    return goWhyPages;
}

// Whether the writer has typed anything yet: its stringpos past 0 on its first page, or a later page.
static GS_CODE bool goWordsTyped(const Runner* runner, const Instance* writer) {
    return goWordsReal(runner, writer, goWordsTypedName) > 0.0f || goWordsReal(runner, writer, goWordsPageName) != 0.0f;
}

// The latched writer, while it lives: found by instance id among the live instances (none is kept between frames).
static GS_CODE bool goWordsAlive(const Runner* runner) {
    for (ptrdiff_t i = 0; arrlen(runner->instances) > i; i++) {
        const Instance* inst = runner->instances[i];
        if (inst->instanceId == goSplit.writer) return !inst->destroyed;
    }
    return false;
}

// Before each Split Game Over frame's Draw (after the stock fade's and the dialogue's pre-Draw seams, which may disarm
// the recorder: no box is open): the other screen kept black once the game screen has settled (no magnifier, dialogue
// or fade picture of its own: its bottom role is taken from the renderer for the frame), and the recorder armed for the
// latched message. A message goes to the other screen from its first glyph. Its writer has shown
// none when the last arm (the last Draw's) saw it as the one writer, untyped: this frame's Draw shows what it typed
// since. It is latched there once the game screen has settled, the other screen is free and its whole message is laid
// out (the offset is fixed then). Until then an unshown writer waits; one that has shown glyphs with the game, or whose
// message can't be laid out, is latched to the game (said once), never moved part-way. While a menu or the layout has
// the other screen, a message latched there is still recorded and shows nowhere; it comes back after. Two writers:
// neither is latched while both live, and each has shown with the game once it types. Words without a title (Asriel's
// refusal) keep PC's place unless his Game screen is the Top while the death holds the Bottom (goWordsUp): then the
// moved death is their settled room, and while latched the Top is held as a settled room's other screen is.
static GS_CODE void goWordsArm(CtrRenderer* r) {
    goSplit.flags &= ~(uint32_t) (GS_ARMED | GS_HELD | GS_TITLE);
    Runner* runner = r->base.runner;
    bool settled = goWordsSettled();
    if ((settled || (go.flags & GO_SOULTOP) != 0) && !r->bottomYielded) { // GO_SOULTOP: black there, as settled
        r->bottomTarget = nullptr;
        goSplit.flags |= GS_HELD;
    }
    if ((goSplit.flags & (GS_OTHER | GS_GAME)) != 0 && !goWordsAlive(runner))
        goSplit.flags &= ~(uint32_t) (GS_OTHER | GS_GAME); // the message ended: the next one chooses again
    if ((goSplit.flags & GS_GAME) != 0) return;
    if ((goSplit.flags & GS_OTHER) == 0) {
        unsigned count;
        bool titled;
        Instance* writer = goWordsWriter(r, runner, &count, &titled);
        uint32_t fresh = goSplit.fresh;
        goSplit.fresh = 0;
        if (count == 0) return;
        if (!titled) {
            // No GAME OVER title: the words keep PC's place, said once for the room, except on
            // his chosen Top.
            if (goWordsUp()) settled = (go.flags & (GO_ENTER | GO_TOP_PENDING | GO_TOP_RETIRING)) == 0;
            else {
                if ((goSplit.flags & GS_SAID) == 0)
                    logInfo(goUntitledSaid, (int) runner->currentRoomIndex, (int) runner->frameCount);
                goSplit.flags |= GS_SAID;
                return;
            }
        }
        if (count > 1) {
            if ((goSplit.flags & GS_SAID) == 0)
                logInfo(goWordsSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, goWhyMany);
            goSplit.flags |= GS_SAID;
            return;
        }
        bool typed = goWordsTyped(runner, writer);
        if (typed && fresh != writer->instanceId) {
            goSplit.writer = writer->instanceId;
            goSplit.flags |= GS_GAME;
            logInfo(goWordsSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, goWhyEarly);
            return;
        }
        if (!settled || r->bottomYielded || CtrLayout_gameoverOther(&r->base) == nullptr) {
            if (!typed) goSplit.fresh = writer->instanceId;
            return;
        }
        // Laid out once, as it is latched (or refused). The refusal's line (untitled here) is centred across too, its
        // whole block's middle on the screen's (the room's half, 160 of its 320 from PC x's left), a half pixel's tie
        // taken down as goWordsShow takes a half-pixel place up; a titled message keeps PC x (dx 0).
        float top = 0.0f, bottom = 0.0f, span[2]; // set below: an initializer is a .rodata literal the extraction drops
        span[0] = span[1] = 320.0f;
        const char* why = goWordsLayout(runner, writer, titled ? nullptr : span, &top, &bottom);
        float dx = ceilf(160.0f - (span[0] + span[1]) * 0.25f - 0.5f);
        if (why == nullptr && !(dx >= -128.0f && 127.0f >= dx)) why = goWhyCentre;
        goSplit.writer = writer->instanceId;
        if (why != nullptr) {
            goSplit.flags |= GS_GAME;
            logInfo(goWordsSaid, (int) runner->currentRoomIndex, (int) runner->frameCount, why);
            return;
        }
        // The block centred on the screen's rows at half scale (2 lines of 36 from 320 come to rows 102-138).
        goSplit.oy = floorf((float) TOP_SCREEN_H * 0.5f - (bottom - top) * 0.25f + 0.5f) - floorf(top * 0.5f);
        goSplit.dx = (int8_t) dx;
        goSplit.flags |= GS_OTHER;
    }
    if (!r->bottomYielded) { // a settled room's hold already; the refusal's latched line on his Top too
        r->bottomTarget = nullptr;
        goSplit.flags |= GS_HELD;
    }
    r->dlg.armed = true;
    r->dlg.lastInst = nullptr;
    r->dlg.lastAnswer = false;
    goSplit.flags |= GS_ARMED;
}

// PC's window ends at the room's right edge, and the game screen with it; the Top's other screen is wider than the
// room's half (400 for 320), so a quad (screen pixels, upright) is cut there, its texture span with it. Retail JA Sans
// reaches room x 654 of 640 with its last glyph. false: nothing of it is left.
static GS_CODE bool goWordsClip(float* qx, float* sx0, float* sx1, float right) {
    if (qx[0] >= right) return false;
    if (qx[1] > right && qx[1] > qx[0]) {
        *sx1 = *sx0 + (*sx1 - *sx0) * (right - qx[0]) / (qx[1] - qx[0]);
        qx[1] = qx[2] = right;
    }
    return true;
}

// One picture for the other screen: cleared to black, the recorded quads at half scale moved by (ox, oy) and cut at
// right (the room's right edge there), on the held target linked to that screen (the stock fade mirror's link: double
// buffered, its own format).
static GS_CODE void goWordsShow(CtrRenderer* r, C3D_RenderTarget* target, gfxScreen_t screen, ptrdiff_t n, float ox,
                                     float oy, float right) {
    gfxSetDoubleBuffering(screen, true);
    uint32_t flags = gfxGetScreenFormat(screen) == GSP_RGB565_OES ? RGB565_TRANSFER_FLAGS : DISPLAY_TRANSFER_FLAGS;
    if (!target->linked || target->screen != screen || target->transferFlags != flags)
        C3D_RenderTargetSetOutput(target, screen, GFX_LEFT, flags);
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, 0x000000FF, 0);
    bindTarget(r, target, -1);
    if (n == 0) return;
    goCopyState(r);
    goProjection(r);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA);
    // Recorded without effects (dlgRedirecting); the game's state left from its last draw doesn't apply to them.
    uint8_t savedFx = r->shaderFx, savedPal = r->palKind;
    r->shaderFx = SHADER_FX_NONE;
    r->palKind = PAL_NONE;
    r->palNextB = nullptr;
    r->filterOverride = FILTER_NEAREST;
    for (ptrdiff_t i = 0; n > i; i++) {
        const CtrRecOp* op = &r->dlg.rec.ops[i];
        float qx[4], qy[4], sx0 = op->sx0, sx1 = op->sx1;
        for (int32_t k = 0; 4 > k; k++) {
            qx[k] = op->x[k] * 0.5f + ox;
            qy[k] = op->y[k] * 0.5f + oy;
        }
        if (op->x[0] == op->x[3] && op->x[1] == op->x[2] && op->y[0] == op->y[1] && op->y[2] == op->y[3]) {
            // Onto whole pixels, keeping whole sizes whole (the dialogue replays' rule).
            float w = qx[1] - qx[0], h = qy[3] - qy[0];
            float left = roundf(qx[0]), top = roundf(qy[0]);
            if (fabsf(w - roundf(w)) < 0.01f) w = roundf(w);
            if (fabsf(h - roundf(h)) < 0.01f) h = roundf(h);
            qx[0] = qx[3] = left;
            qx[1] = qx[2] = left + w;
            qy[0] = qy[1] = top;
            qy[2] = qy[3] = top + h;
            if (!goWordsClip(qx, &sx0, &sx1, right)) continue;
        }
        if (op->pageId == REC_COLOR_PAGE) {
            goQuad(r, &r->white, qx, qy, 0.5f, 0.5f, 0.5f, 0.5f, op->c); // emitColoredQuad's draw
            continue;
        }
        if (REC_SURFACE_PAGE >= op->pageId) continue; // another surface's picture: never a letter
        CtrPage* page = 0 <= op->pageId ? CtrTextures_acquire(&r->textures, (uint32_t) op->pageId) :
                                          goSpritePage(r, (int16_t) op->pageId);
        if (page == nullptr) continue;
        float ratio = fabsf((sx1 - sx0) / (qx[1] - qx[0] != 0.0f ? qx[1] - qx[0] : 1.0f));
        int8_t filter = r->display.smoothing && ratio > 1.01f ? FILTER_LINEAR : FILTER_NEAREST;
        if (filter != r->filterOverride) {
            goFlush(r);
            r->filterOverride = filter;
        }
        goPageTiles(r, page, sx0, op->sy0, sx1, op->sy1, qx, qy, op->c);
    }
    goFlush(r);
    r->filterOverride = 0;
    r->shaderFx = savedFx;
    r->palKind = savedPal;
}

// Asriel's refusal on the other screen: black, its n recorded quads of the refusal line
// latched there (at its fixed offsets), and over where that screen shows the room (PC x, every row; ox to right) one
// white quad at the alpha a the game's fade drew this frame, source over: the game viewport's white over what that
// screen shows, as the cover, the room's last draw, goes over the line on PC. The margins stay black. Nothing of the
// game is copied.
static GS_CODE void goRefusalShow(CtrRenderer* r, C3D_RenderTarget* target, gfxScreen_t screen, ptrdiff_t n, float ox,
                                  float right, uint8_t a) {
    float dx = (float) goSplit.dx;
    goWordsShow(r, target, screen, n, ox + dx, goSplit.oy, right + dx); // linked, cleared black, bound, the line drawn
    goCopyState(r);
    goProjection(r);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA);
    uint8_t savedFx = r->shaderFx, savedPal = r->palKind;
    r->shaderFx = SHADER_FX_NONE;
    r->palKind = PAL_NONE;
    r->palNextB = nullptr;
    // The rows live in the unit's own section: as a local initializer they were a .rodata literal the extraction drops.
    static const float qy[4] GS_DATA = { 0.0f, 0.0f, (float) TOP_SCREEN_H, (float) TOP_SCREEN_H };
    float qx[4] = { ox, right, right, ox };
    const CtrColor c[4] = { { 255, 255, 255, a }, { 255, 255, 255, a }, { 255, 255, 255, a }, { 255, 255, 255, a } };
    goQuad(r, &r->white, qx, qy, 0.5f, 0.5f, 0.5f, 0.5f, c); // emitColoredQuad's draw
    goFlush(r);
    r->shaderFx = savedFx;
    r->palKind = savedPal;
}

static const char goWhiteLitSaid[] GS_DATA =
    "gameover: room %d frame %d: Asriel's refusal fades to white on both screens, from alpha %d (EXPECTED)\n";

static const char goWhiteSaid[] GS_DATA =
    "gameover: room %d frame %d: Asriel's refusal fades on the game's screen only: the other screen isn't free "
    "(UNEXPECTED)\n";

static GS_CODE bool goWhiteBusy(void) {
    return (go.flags & (GO_ENTER | GO_TOP_PENDING | GO_TOP_RETIRING | GO_BACK | GO_BACK_RETIRING | GO_BACK_SETUP | GO_KEEP)) != 0;
}

// At the frame's present, after the stock presenter, on the screen without the game (the layout's held target): the
// refusal's actual drawn fade, if no other owner needs that screen; else the
// title while the death still holds the other screen (GS_TITLE); else, in a held room, the words, or once they have gone
// that screen black for two presents (both of its buffers) and then its light given back, and black otherwise: black
// for two presents after each set-up (the HOME Menu, sleep, a menu's or a notice's borrow leave anything there; the
// set-up counts the magnifier's blank presents from 0, as the dialogue's Top replay does), then left as it is.
static GS_CODE void goWordsPresent(CtrRenderer* r, const CtrSurface* app) {
    bool armed = (goSplit.flags & GS_ARMED) != 0 && r->dlg.armed;
    bool held = (goSplit.flags & GS_HELD) != 0, title = (goSplit.flags & GS_TITLE) != 0;
    bool drew = (goSplit.flags & GS_WHITE_DRAW) != 0;
    uint8_t white = drew ? goWhite.alpha : 0;
    goSplit.flags &= ~(uint32_t) (GS_ARMED | GS_HELD | GS_TITLE | GS_WHITE_DRAW);
    if (armed) r->dlg.armed = false; // what is drawn from here on is the screens'
    bool top = CtrScreens_onBottom;
    C3D_RenderTarget* target = r->bottomYielded ? nullptr : CtrLayout_gameoverOther(&r->base);
    if ((goSplit.flags & GS_WORDS) != 0 && (target == nullptr || ((goSplit.flags & GS_LIT_TOP) != 0) != top)) {
        goWordsDark(r); // the screen was taken (a menu, the pair let go) or the game changed screens: given back
    }
    gfxScreen_t screen = top ? GFX_TOP : GFX_BOTTOM;
    uint8_t panel = top ? GW_TOP : GW_BOTTOM;
    bool otherUsed = target != nullptr && target->used;
    bool replacement = title || armed || (goSplit.flags & GS_WORDS) != 0 || otherUsed;
    bool fadeFrame = white != 0 || goWhite.panel != GW_NONE;
    bool busy = fadeFrame && goWhiteBusy();
    C3D_RenderTarget* game = r->topTarget;
    // This room's own words there (the refusal line) don't refuse the fade: it covers them (goRefusalShow).
    if (white != 0 && (target == nullptr || title || otherUsed || busy || game == nullptr || !game->linked ||
                       !game->used || game->screen == screen)) {
        if ((goSplit.flags & GS_WHITE_SAID) == 0) {
            logInfo(goWhiteSaid, (int) r->base.runner->currentRoomIndex, (int) r->base.runner->frameCount);
            goSplit.flags |= GS_WHITE_SAID;
        }
        white = 0;
    }
    if (goWhite.panel != GW_NONE && (goWhite.panel != panel || (drew && white == 0))) {
        // An actual zero on our still-free panel retires the old picture through the existing black present;
        // a yielded, loaned or already written panel is never cleared by the outgoing owner.
        if (goWhite.panel == panel && target != nullptr && !replacement && !busy) {
            r->magnifier.blankSent = 0;
            held = true;
        }
        goWhiteRelease(r, goWhite.panel == panel && replacement);
    }
    if (replacement && top) goWhite.returnTopLight = false;
    else if (white == 0) goWhiteRestoreTop(r);
    if (target == nullptr || (fadeFrame && !replacement && busy)) return;
    // PC x: the room's 640 across the screen's width, as the game screen shows it, cut where it ends.
    float ox = floorf(((float) target->frameBuf.height - (float) app->width * 0.5f) * 0.5f);
    float right = ox + (float) app->width * 0.5f;
    if (white != 0) {
        if (top) {
            goWhite.returnTopLight = false;
            CtrDimlight_topBacklight(r, false);
        } else if (!r->dlg.shown) {
            goWhite.bottomLight = true;
            r->dlg.shown = true;
            CtrGameover_bottomBacklight(r);
        }
        goRefusalShow(r, target, screen, armed ? arrlen(r->dlg.rec.ops) : 0, ox, right, white);
        // The fade owns the screen and its light from here (goWhiteRelease); a line still latched comes under it.
        goSplit.flags &= ~(uint32_t) (GS_WORDS | GS_FLUSH | GS_LIT_TOP);
        goWhite.panel = panel;
        if ((goSplit.flags & GS_WHITE_LIT) == 0)
            logInfo(goWhiteLitSaid, (int) r->base.runner->currentRoomIndex, (int) r->base.runner->frameCount, (int) white);
        goSplit.flags |= GS_WHITE_LIT;
        return;
    }
    if (fadeFrame && otherUsed && !title && !armed && (goSplit.flags & GS_WORDS) == 0) return;
    if (title) {
        // His game screen, where the game itself shows the title from the hand-back on: the title as the game draws it
        // (its place moved GO_TITLE_DY, its alpha), on black, lit. Nothing until a title draw with some alpha went there.
        if ((goSplit.flags & GS_TITLE_LIT) == 0) return;
        if (top) CtrDimlight_topBacklight(r, false);
        goWordsShow(r, target, screen, arrlen(r->dlg.rec.ops), ox, 0.0f, right);
        return;
    }
    ptrdiff_t n = armed ? arrlen(r->dlg.rec.ops) : 0;
    if (n == 0 && (goSplit.flags & GS_WORDS) == 0) { // no words shown (none yet, or lit with the first letter)
        if (held && 2 > r->magnifier.blankSent) {
            goWordsShow(r, target, screen, 0, 0.0f, 0.0f, 0.0f);
            r->magnifier.blankSent++;
        }
        return;
    }
    if (!armed) { // nothing of the latched message this frame (it ended): black for two presents, then the light back
        goWordsShow(r, target, screen, 0, 0.0f, 0.0f, 0.0f);
        if ((goSplit.flags & GS_FLUSH) == 0) goSplit.flags |= GS_FLUSH;
        else {
            goWordsDark(r);
            r->magnifier.blankSent = 2;
        }
        return;
    }
    if ((goSplit.flags & GS_WORDS) == 0)
        goSplit.flags = (goSplit.flags & ~(uint32_t) (GS_FLUSH | GS_LIT_TOP)) | GS_WORDS | (top ? GS_LIT_TOP : 0);
    goSplit.flags &= ~(uint32_t) GS_FLUSH;
    // Lit at every present while the words show: a set-up (the HOME Menu's or sleep's return) turns an Off screen's
    // light off, and nothing else gives it back (the Top's call does nothing when it is on; on the Bottom, the set-up
    // clears the dialogue flag that held it lit, and the consoles off it).
    if (top) CtrDimlight_topBacklight(r, false);
    else if (!r->dlg.shown) {
        r->dlg.shown = true;
        CtrGameover_bottomBacklight(r);
    }
    goWordsShow(r, target, screen, n, ox + (float) goSplit.dx, goSplit.oy, right + (float) goSplit.dx);
}

static const char goTitleSaid[] GS_DATA =
    "gameover: room %d frame %d: the GAME OVER title stays on the SOUL's screen until the hand-back: his game screen "
    "isn't free (UNEXPECTED)\n";

// The title on his game screen from its first frame with some alpha, while the death still shows on
// the SOUL's screen: the death's lifecycle hands the game to his screen only once no shard is left there
// (goStopgapHand, after a frame's present, unchanged), and the title is made before that (retail: 3 to 37 frames
// before, fading in from 0). From its entry and Top retire done until that hand-back, whenever the title exists and the
// death doesn't stay where it is, this frame's title draws may go to his screen (GS_TITLE: the title entries above,
// CtrGameover_present). Shards, the defeated heart and every other draw stay on the SOUL's screen. No menu has the
// screens meanwhile (the death's lifecycle refuses every yield while it is active, CtrGameover_yield). If his screen
// isn't free (a loan of the Top), the title stays where the game draws it, said once.
static GS_CODE void goTitleArm(CtrRenderer* r) {
    Runner* runner = r->base.runner;
    bool down = (go.flags & GO_SOULTOP) != 0 && !CtrScreens_onBottom; // his screen is the Bottom
    if ((!down && ((go.flags & (GO_ACTIVE | GO_ENTER | GO_TOP_PENDING | GO_TOP_RETIRING)) != GO_ACTIVE ||
                   goDeathStays())) ||
        runner->instancesByObject == nullptr || (uint32_t) go.id[GO_LOGO] >= runner->dataWin->objt.count ||
        arrlen(runner->instancesByObject[go.id[GO_LOGO]]) == 0) return;
    if (CtrLayout_gameoverOther(&r->base) == nullptr) {
        if ((goSplit.flags & GS_TITLE_SAID) == 0)
            logInfo(goTitleSaid, (int) runner->currentRoomIndex, (int) runner->frameCount);
        goSplit.flags |= GS_TITLE_SAID;
        return;
    }
    goSplit.flags |= GS_TITLE;
}

// Asriel's refusal: in his fights the death
// doesn't end the game. room_gameover's defeated heart (GO_DEFEATED) takes its refusal state (heartcon 5) only when the
// fight marked the death as refused; in it, by its own timer (after the refusal's words the first time, without words
// after that), it makes a white cover that fades the whole view in, and the game returns to the fight as it peaks; the
// same cover fades out over the fight. With 3DS battles on the fight uses both screens, so the fade does too: from its
// first translucent frame, the other screen shows the same white at the same alpha over its black (goRefusalShow at the
// present), until the room ends; the fight's own pictures take both screens from there (GO_KEEP's hold unchanged).
// The rectangle seam below sees the same raster byte as the native fill, after the VM or hand port and the alpha
// stub. Current Draw owner, current Split Game Over room, refusal state and full application view all have to match.
static const char goRefusalCon[] GS_DATA = "heartcon";
static GS_CODE bool goRefusing(Runner* runner) {
    uint32_t obj = go.id[GO_DEFEATED];
    if (runner->instancesByObject == nullptr || obj >= runner->dataWin->objt.count) return false;
    Instance** list = runner->instancesByObject[obj];
    for (ptrdiff_t i = 0; arrlen(list) > i; i++)
        if (list[i]->active && !list[i]->destroyed && goWordsReal(runner, list[i], goRefusalCon) == 5.0f) return true;
    return false;
}
void CtrStockFade_rectangle(CtrRenderer*, float, float, float, float, CtrColor);
bool goWhiteView(CtrRenderer*, float*, float*, float*, float*) __asm__("stockFadeView");
void goWhiteRaster(CtrRenderer*, float, float, float, float, CtrColor) __asm__("g20origFillRect");
GS_CODE void CtrGameover_rectangle(CtrRenderer* r, float x0, float y0, float x1, float y1, CtrColor c) {
    if ((goSplit.flags & GS_WHITE_DRAW) != 0 && c.a != 0 && (c.r & c.g & c.b) == 255) {
        Runner* runner = r->base.runner;
        Instance* inst = runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
        float l, t, right, b;
        if (inst != nullptr && inst->objectIndex == goWhite.object && goRefusing(runner) &&
            goWhiteView(r, &l, &t, &right, &b) && x0 <= l && y0 <= t && x1 >= right && y1 >= b) {
            goWhite.alpha = c.a;
            goWhiteRaster(r, x0, y0, x1, y1, c); // native fill exactly once; never mix it with generic fade inputs
            return;
        }
    }
    CtrStockFade_rectangle(r, x0, y0, x1, y1, c);
}

static const char goVsfloweyName[] GS_DATA = "obj_vsflowey_heartdefeated";
static const char goVsfloweySaid[] GS_DATA =
    "gameover: room %d frame %d: Photoshop Flowey's death (obj_vsflowey_heartdefeated, its own writer) keeps its words "
    "with the game: the Split Game Over is room_gameover's (EXPECTED)\n";

// Each Draw's start, in every room: the Game Over room's first Draw reads the 3DS battles setting (only
// that setting; the menu's live value while it is open, as everywhere else); a Split room's every Draw is marked
// for the fold and the title (GO_SPLITA) and its words prepared. A Draw in another room ends a room the room change
// didn't (a restart).
static GS_CODE void goSplitFrame(CtrRenderer* r) {
    Runner* runner = r->base.runner;
    if (runner == nullptr || go.dw == nullptr || runner->dataWin != go.dw || runner->currentRoomIndex != go.id[GO_ROOM]) {
        if (goSplit.flags != 0) goSplitEnd(r);
        if (runner == nullptr || go.dw == nullptr || runner->dataWin != go.dw) return;
        // Photoshop Flowey's death stays in its own room with its own heart and writer (not this room's): with 3DS
        // battles on it keeps PC's place, said once per death.
        if (goSplit.vsflowey == 0) {
            ptrdiff_t id = shget(runner->assetsByName, (char*) goVsfloweyName);
            goSplit.vsflowey = 0 > id || id >= 0xFFFF ? 0xFFFF : (uint16_t) (id + 1);
        }
        uint32_t obj = goSplit.vsflowey - 1u;
        if (obj >= runner->dataWin->objt.count || runner->instancesByObject == nullptr ||
            arrlen(runner->instancesByObject[obj]) == 0) return;
        const Instance* death = runner->instancesByObject[obj][0];
        if (death->instanceId == goSplit.death || CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL) return;
        goSplit.death = death->instanceId;
        logInfo(goVsfloweySaid, (int) runner->currentRoomIndex, (int) runner->frameCount);
        return;
    }
    if ((goSplit.flags & GS_SEEN) == 0) {
        goSplit.flags = GS_SEEN | (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL ? GS_SPLIT : 0);
        if ((goSplit.flags & GS_SPLIT) != 0) {
            ptrdiff_t obj = shget(runner->assetsByName, (char*) goWhiteObject);
            goWhite.object = 0 <= obj && obj < UINT16_MAX ? (uint16_t) obj : UINT16_MAX;
        }
    }
    if ((goSplit.flags & GS_SPLIT) == 0) return;
    go.flags |= GO_SPLITA;
    goWordsArm(r);
    goTitleArm(r);
    goWhite.alpha = 0;
    goSplit.flags |= GS_WHITE_DRAW;
}
#endif

static void goSpeechDraw(CtrRenderer* r);
static bool goSpeechTakeIntent(void);
static void goSpeechEndPresent(CtrRenderer* r, bool settle);
// ctrBeginFrame's pre-Draw viewport call (utwindow_compile.py: after the stock fade's and the dialogue's seams).
void CtrStockFade_viewport(CtrRenderer*, int32_t, int32_t, int32_t, int32_t, bool);
GS_CODE void CtrGameover_viewport(CtrRenderer* r, int32_t x, int32_t y, int32_t w, int32_t h, bool scissor) {
    CtrStockFade_viewport(r, x, y, w, h, scissor);
#if GO_SPLIT_DEATH
    goSplit.map |= GO_MAP_DREW;
    goSplitFrame(r);
#endif
    goSpeechDraw(r);
}

// The stock presenter's call (utwindow_compile.py: in place of the stock fade's).
void CtrTouchOriginal_fadePresent(CtrRenderer*, const CtrSurface*, C3D_Tex*);
GS_CODE void CtrGameover_present(CtrRenderer* r, const CtrSurface* app, C3D_Tex* tex) {
    bool settle = goSpeechTakeIntent();
    CtrTouchOriginal_fadePresent(r, app, tex);
    goSpeechEndPresent(r, settle);
#if GO_SPLIT_DEATH
    if ((goSplit.flags & (GS_WORDS | GS_ARMED | GS_HELD | GS_TITLE | GS_WHITE_DRAW)) != 0) goWordsPresent(r, app);
#endif
}

// z_popbot2.c's gate for z_popbot.c's (CtrPopbot2_gameoverAllowed, which __wrap_CtrDialogue_allowed calls), its one
// extra yes: this frame's recorder was armed for the admitted Game Over writer, in the Split Game Over room. Any other
// room, writer or setting: no.
GS_CODE bool CtrGameover_wordsAllowed(const Runner* runner) {
    return (goSplit.flags & GS_ARMED) != 0 && runner != nullptr && runner->dataWin == go.dw &&
           runner->currentRoomIndex == go.id[GO_ROOM];
}

// The dialogue recorder's per-instance answer (ctr_renderer.c's dlgRedirecting; the link wraps it,
// CMakeLists.txt): while a Split Game Over message is latched to the other screen, only its writer's draws are recorded;
// every other answer, room and frame is dlghome's own.
bool __real_CtrDlghome_redirects(CtrDialoguePolicy* policy, Runner* runner, const Instance* draw);
GS_CODE bool __wrap_CtrDlghome_redirects(CtrDialoguePolicy* policy, Runner* runner, const Instance* draw) {
    bool redirects = __real_CtrDlghome_redirects(policy, runner, draw);
    return redirects && ((goSplit.flags & GS_ARMED) == 0 || draw->instanceId == goSplit.writer);
}

// Main's console question (main.c's BLANK_SHOWN, CtrGameover_dialogueShown by CMakeLists.txt's define; the link wraps
// it there): in a Split Game Over room the screen without the game is the room's from its first frame (black, or the
// words), so no stats or log console prints on it. The answer only: the setting stays as he set it, and a borrow (the
// menu, a save error, a test) still takes the screen, as main gives it the console whatever this says. Once the room
// ends the answer is the death's and the dialogue's again (main's reclaim gives the consoles back).
bool __real_CtrGameover_dialogueShown(void* renderer);
GS_CODE bool __wrap_CtrGameover_dialogueShown(void* renderer) {
#if GO_SPLIT_DEATH
    // Main uses this for the spare panel's consoles as well as the dialogue-close clear.
    if (goWhiteKeeps(CtrScreens_onBottom ? GW_TOP : GW_BOTTOM)) return true;
    const Runner* runner = ((const Renderer*) renderer)->runner;
    if (runner != nullptr && go.dw != nullptr && runner->dataWin == go.dw && runner->currentRoomIndex == go.id[GO_ROOM] &&
        ((goSplit.flags & GS_SEEN) != 0 ? (goSplit.flags & GS_SPLIT) != 0 :
                                          CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL))
        return true;
#endif
    return __real_CtrGameover_dialogueShown(renderer);
}

__attribute__((noinline, noipa, section(".text_utfix1130"))) bool CtrGameover_ownsBottom(void) {
    // GO_ENTER is cleared only after the ordinary game target moves to Bottom.
    return (go.flags & (GO_ACTIVE | GO_ENTER)) == GO_ACTIVE;
}

// Only the brightness intent crosses a present. The writer id is a pre/post
// Draw witness for the current pass, never a reason to keep a box or a target.
enum { SPEECH_LIGHT_IDLE, SPEECH_LIGHT_DEFERRED, SPEECH_LIGHT_DUE };
static struct {
    uint32_t writer;
    uint8_t intent;
} goSpeech __attribute__((section(".bss_gosplit,\"aw\",%nobits @")));

bool CtrLayout_otherText(void);
uint32_t CtrUndlg_continuingWriter(const CtrDialoguePolicy*, Runner*, uint32_t outgoing);

static GS_CODE bool goSpeechOwner(CtrRenderer* r) {
    if (r->bottomYielded || r->displayDirty || CtrScreens_onBottom || CtrScreens_gameBelow() || CtrOptmenu_onTop ||
        r->screenshotNoticeUntil != 0 || (go.flags & (GO_ACTIVE | GO_BACK | GO_BACK_SETUP | GO_KEEP | GO_SOULTOP)) != 0)
        return false;
#if GO_SPLIT_DEATH
    if (goWhiteKeeps(GW_BOTTOM)) return false;
#endif
    return CtrLayout_topHolder() == CTR_LAYOUT_TOP_FREE &&
        !CtrLayout_originalPad(&r->base) && !CtrLayout_originalTwin(&r->base);
}

static GS_CODE bool goSpeechRoute(CtrRenderer* r) {
    return r->bottomTarget != nullptr && r->display.dialogueBottom && r->display.bottomMode == BOTTOM_MODE_OFF &&
        !CtrScreens_sharedBacklight && CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL &&
        CtrLayout_otherText() && goSpeechOwner(r);
}

static GS_CODE void goSpeechSettle(CtrRenderer* r) {
    if (!r->dlg.shown && goSpeechOwner(r)) CtrGameover_bottomBacklight(r);
}

static GS_CODE void goSpeechReset(CtrRenderer* r, bool settle) {
    bool deferred = goSpeech.intent != SPEECH_LIGHT_IDLE;
    goSpeech.writer = 0;
    goSpeech.intent = SPEECH_LIGHT_IDLE;
    if (deferred && settle) goSpeechSettle(r);
}

static GS_CODE void goSpeechYield(CtrRenderer* r, bool yield) {
    goSpeech.writer = 0;
    if (goSpeech.intent == SPEECH_LIGHT_IDLE) return;
    if (yield || !goSpeechOwner(r)) goSpeechReset(r, false);
    else if (r->skip.active || goSpeech.intent == SPEECH_LIGHT_DUE) goSpeechReset(r, true);
    else goSpeech.intent = SPEECH_LIGHT_DUE;
}

static GS_CODE void goSpeechDraw(CtrRenderer* r) {
    Runner* runner = r->base.runner;
    if (runner->currentRoomIndex == 134 && r->dlg.shown && r->dlg.armed && !r->skip.active && goSpeechRoute(r))
        goSpeech.writer = CtrUndlg_continuingWriter(&r->dlg.policy, runner, 0);
}

static GS_CODE bool goSpeechTakeIntent(void) {
    bool due = goSpeech.intent == SPEECH_LIGHT_DUE;
    if (due) goSpeech.intent = SPEECH_LIGHT_IDLE;
    return due;
}

static GS_CODE void goSpeechEndPresent(CtrRenderer* r, bool settle) {
    goSpeech.writer = 0;
    if (settle && goSpeech.intent == SPEECH_LIGHT_IDLE) goSpeechSettle(r);
}

// The compiler adapter retargets only dlgSetShown's lighting call. The
// existing callback has already changed shown and cleared the target.
GS_CODE void CtrGameover_speechVisibility(CtrRenderer* r) {
    if (!r->dlg.shown && goSpeech.writer != 0 && goSpeechRoute(r) &&
        CtrUndlg_continuingWriter(&r->dlg.policy, r->base.runner, goSpeech.writer) != 0) {
        goSpeech.intent = SPEECH_LIGHT_DEFERRED;
        return;
    }
    CtrGameover_bottomBacklight(r);
}

// HOME, display changes and a fresh renderer use existing dirty setup. It
// already recomputes light for the current owner; do not replay an old intent.
GS_CODE void CtrGameover_speechConfigure(CtrRenderer* r) {
    goSpeechReset(r, false);
    CtrGameover_configure(r);
}
#endif
