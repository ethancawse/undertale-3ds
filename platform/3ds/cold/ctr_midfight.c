// Keep the main loop's compiler-generated switch tables in their original object.
#include <string.h>
#include "runner.h"
#define CTRPORT_CTR_ARGUI_REDIRECT
#include "ctr_menu.h"
#include "ctr_battlesplit.h"
#include "ctr_renderer.h"
#include "ctr_fpsbox.h"
#include "ctr_battletouch.h"
#include "ctr_battletouch_look.h"
#include "ctr_layout.h"
#include "ctr_touch_original.h"
#include "log.h"

// This zero-initialized draft occupies RAM only. The linker appends it to late BSS.
CtrFightOptions CtrMidfight_active __attribute__((section(".bss_midfight,\"aw\",%nobits @")));

static const char mfFlag[] __attribute__((section(".rodata_midfight"))) = "flag";

// GCC can turn the numeric type checks into a jump table in frozen .rodata.
static __attribute__((section(".text_midfight"), noinline, optimize("no-jump-tables"))) bool mfRefusesDeath(Renderer* renderer) {
    VMContext* vm = renderer->runner->vmContext;
    if (!vm || !vm->globalScopeInstance) return false;
    // The defeated heart reads this flag to choose revival during game over.
    RValue flag = VM_structGetVariableByVarName(vm, vm->globalScopeInstance, mfFlag, 500);
    if (flag.type == RVALUE_REAL) return flag.real == 1;
#ifndef NO_RVALUE_INT64
    if (flag.type == RVALUE_INT64) return flag.int64 == 1;
#endif
    return (flag.type == RVALUE_BOOL || flag.type == RVALUE_INT32) && flag.int32 == 1;
}

#include "ctr_midfight.inc"

extern bool CtrScreens_onBottom;
int32_t RoomPlan_utstallGroup(Runner*);
uint32_t CtrSmooth_get(void);
uint32_t CtrSmooth_effectiveParts(void);

// A room change latches the encounter's settings before composer admission.
// The phase survives Asriel's memory rooms and Omega's game_restart.
void CtrMidfight_roomLoadedLogged(Renderer* renderer, bool firstRoom) {
    uint8_t previous = CtrMidfight_active.phase;
    CtrMidfight_roomLoaded(renderer);
    uint8_t phase = CtrMidfight_active.phase;
    if ((phase != MF_BATTLE && phase != MF_OMEGA) || (!firstRoom && phase == previous)) return;

    Runner* runner = renderer->runner;
    int32_t room = runner->currentRoomIndex;
    const bool split = CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL;
    // These are the applied settings, not a guess at a not-yet-admitted frame's layout.
    int32_t stylus = CtrBattletouch_modeNow();
    CtrSmoothing smoothing = CtrRenderer_getDisplay(renderer).smoothing;
    uint32_t parts = CtrSmooth_effectiveParts();
    const char* sharp = "Crisp";
    const char* soft = "Smooth";
    const char* screen = CtrScreens_onBottom ? "Bottom" : "Top";
    logInfo("Battle: room=%ld group=%ld, Layout=%s, Game screen=%s, Stylus=%s, Smoothing=%s (%s), "
            "Text=%s, Magic=%s, Numbers=%s, SOUL=%s\n",
            (long) room, room == 306 ? (long) RoomPlan_utstallGroup(runner) : -1L,
            split ? "Split (3DS Mode)" : "Original", screen,
            stylus == CTR_BATTLETOUCH_MENUS_SOUL ? "Menus and SOUL (Trackpad)" :
            stylus == CTR_BATTLETOUCH_MENUS ? "Menus" : "Off",
            CtrDisplay_smoothingName(smoothing),
            smoothing == SMOOTHING_OFF ? "Off" : CtrSmooth_get() & 0x80 ? "Custom" : "Recommended",
            parts & 1 ? sharp : soft, parts & 2 ? sharp : soft,
            parts & 4 ? sharp : soft, parts & 8 ? sharp : soft);
}

bool CtrScreens_gameBelow(void);
bool CtrBattletouch_steeredScene(Runner* runner);

// The lower screen follows the turn (z_battletouch.c's CtrBattletouch_turn): the twin stays up in the turn's text and
// trackpad phases too (TURN, FIELD), so the buttons never leave it. The scenes whose pad needs the VRAM loan's proof
// (battle groups 87-90, 255 and 256) keep the earlier picture: no turn latch, no twin outside
// the menu, the outline only while steering, and a refusal stays visible.
#if defined(__3DS__) && defined(__arm__)
// Grown by origfade's fade and the entry glide, and in its area.
#define MF_AFTER_STEP static __attribute__((noinline, noipa, used, optimize("Os"), section(".text_origfade"))) \
    bool mfAfterStepNow
#elif defined(CTRPORT_SHOPCENTRE)
#define MF_AFTER_STEP static bool mfAfterStepNow
#else
#define MF_AFTER_STEP bool CtrMidfight_afterStep
#endif
MF_AFTER_STEP(Renderer* renderer, bool borrowed) {
    bool encounter = false;
    bool claim = false, livePad = false, outline = false, twin = false, proof = false;
    CtrOriginalLayout layout = OT_LAYOUT_STOCK;
    CtrOriginalTurn turn = {0};
    uint8_t fade = 0;
    bool noFade = false, date = false;
    const bool touch = CtrBattletouch_modeNow() == CTR_BATTLETOUCH_MENUS_SOUL &&
                       CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_ORIGINAL;
    Runner* runner = renderer->runner;
    int32_t room = runner->currentRoomIndex;
    uint8_t previous = CtrMidfight_active.phase;
    enum { GAME_OVER = 310 };
    uint8_t phase = mfScenePhase(previous, room);
    bool encounterRoom = phase != MF_OUTSIDE ||
                         (touch && room == GAME_OVER && previous == MF_BATTLE && CtrLayout_originalBottom(renderer));
    bool starter = !encounterRoom && CtrTouchOriginal_entryActive(runner);
    // Every Battles and Stylus setting holds an encounter's settings from its live starter on (Split, and also
    // Original's Off and Menus), so a menu edit in the starter's room is pending until the
    // fight ends and never applies mid-flight; a canceled starter ends the hold (ctr_midfight.inc mfObserveEntry).
    // Only Original with Menus and SOUL also lays out the lower screen from it.
    mfObserveEntry(starter, encounterRoom);
    if (touch) {
        date = phase == MF_DATE;
        bool steered = CtrBattletouch_steeredScene(runner);
        if (CtrScreens_gameBelow()) encounter = encounterRoom || starter || steered;
        else if (!borrowed) {
            bool trackpad = CtrBattletouch_originalTrackpad();
            CtrOriginalScene scene = CtrBattletouch_originalScene(runner, starter);
            // The ghost follows input and never shows while the SOUL is locked, by the one lock
            // signal: this frame's post-Step steering. The take before Step may have aimed it at a SOUL Step locked.
            if (!scene.steering) CtrBattletouch_ghostOwner = nullptr;
            if (scene.needsVramProof) turn.field = scene.steering;
            else turn = CtrBattletouch_turn(runner, scene, encounterRoom || starter || steered);
            layout = CtrTouchOriginal_layout(scene, turn, CTR_BATTLETOUCH_MENUS_SOUL, false, true);
            // Only the plain starter can glide to a box or button below. A refused twin still draws the stock flight.
            if (starter && layout == OT_LAYOUT_DARK_BOTTOM && !scene.needsVramProof && CtrBattletouch_hasLive())
                layout = CtrTouchOriginal_entryLayout(runner);
            livePad = scene.steering && trackpad;
            // origfade: the top screen's box and SOUL fade with the turn, from this Step's border travel. The VRAM-proof
            // groups keep today's picture: the box always shown, and the Bottom by the layout alone (noFade: the menu
            // mirrors the borders, the field only while steering), not read from the opacity.
            noFade = scene.needsVramProof;
            fade = noFade ? 255 : CtrTouchOriginal_fadeStep(runner, layout, scene.steering, CtrBattletouch_fade());
            // A battle that opens at its box hands off to the real SOUL there until the normal Top box comes in.
            if (phase == MF_BATTLE && layout == OT_LAYOUT_TURN && fade == 0) {
                CtrOriginalTurn lastTurn;
                CtrOriginalLayout last = CtrBattletouch_below(&lastTurn);
                if (last == OT_LAYOUT_ENTRY_BOX || last == OT_LAYOUT_OPENING_TURN) layout = OT_LAYOUT_OPENING_TURN;
            }
            twin = layout == OT_LAYOUT_TWIN || layout == OT_LAYOUT_TURN || layout == OT_LAYOUT_FIELD ||
                   layout == OT_LAYOUT_ENTRY || layout == OT_LAYOUT_ENTRY_BOX || layout == OT_LAYOUT_OPENING_TURN;
            outline = layout == OT_LAYOUT_PAD || layout == OT_LAYOUT_FIELD;
            claim = twin || (encounterRoom && CtrLayout_originalPadClaim()) ||
                    (trackpad && (encounterRoom || starter || livePad || steered));
            proof = claim && scene.needsVramProof;
            float beamTop;
            if (scene.needsVramProof && CtrBattletouch_hasLive() && CtrTouchOriginal_lastBeam(runner, &beamTop) &&
                CtrRenderer_beginHeldBeam(renderer, beamTop)) {
                layout = OT_LAYOUT_HELD_BEAM;
                twin = claim = proof = true;
                outline = false;
            }
        }
    }
    if (!borrowed) {
        CtrBattletouch_setBelow(layout, turn);
        CtrBattletouch_setFade(fade, noFade); CtrBattletouch_tapDrawBegin(renderer->runner); // tapc1: confirm frame
    }
    // dateonset: the date's field fades in from the first Step that chooses it, as the turn's fade above steps.
    if (!borrowed) CtrTouchOriginal_dateOnsetStep(renderer->runner, date && layout == OT_LAYOUT_PAD);
    bool dark = CtrLayout_setOriginalBottom(renderer, encounter, borrowed);
    return CtrLayout_setOriginalPad(renderer, claim, livePad, outline, twin, proof, borrowed) || dark;
}

#ifdef CTRPORT_SHOPCENTRE
#if defined(__3DS__) && defined(__arm__)
#define MF_AFTER_STEP_SHOP static MF_SHOP_CODE bool mfAfterStepShop
#else
#define MF_AFTER_STEP_SHOP bool CtrMidfight_afterStep
#endif
MF_AFTER_STEP_SHOP(Renderer* renderer, bool borrowed) {
    // RoomLoaded need not have run: Step can enter the shop before the Original owner publishes.
    if (!mfShopRoom(renderer->runner->currentRoomIndex)) {
        return mfAfterStepNow(renderer, borrowed);
    }
    if (!borrowed) {
        CtrBattletouch_setBelow(OT_LAYOUT_STOCK, (CtrOriginalTurn) {0});
        CtrBattletouch_setFade(0, false);
    }
    bool dark = CtrLayout_setOriginalBottom(renderer, false, borrowed);
    return CtrLayout_setOriginalPad(renderer, false, false, false, false, false, borrowed) || dark;
}
#endif

// First the battle sweep's pins (ctr_benchmark.c's CtrBench_afterStep: the pins again after the game's own pick in
// this Step, before the frame's Draw), and the SOUL's place before the Draw (z_battletouch.c's CtrBluejump_afterStep:
// a Sans platform's carry, for the next take). Then, after the lower screen's choice, Sans's escape
// (z_touch_original.c's CtrTouchOriginal_escapeStep).
#if defined(__3DS__) && defined(__arm__)
__attribute__((noinline, noipa, used, optimize("Os"), section(".text_origsans")))
bool CtrMidfight_afterStep(Renderer* renderer, bool borrowed) {
    void CtrBench_afterStep(void);
    CtrBench_afterStep();
#ifdef ENABLE_WAD16
    void CtrBluejump_afterStep(Runner* runner);
    CtrBluejump_afterStep(renderer->runner);
#endif
#ifdef CTRPORT_SHOPCENTRE
    bool shown = mfAfterStepShop(renderer, borrowed);
#else
    bool shown = mfAfterStepNow(renderer, borrowed);
#endif
    if (!borrowed) CtrTouchOriginal_escapeStep(renderer->runner);
    return shown;
}
#endif
