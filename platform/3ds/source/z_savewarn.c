// In UNDERTALE, a failed save never leaves
// the game running while the bottom panel it draws goes to no screen.
//
// Before: main.c's yield took the bottom screen for its save warning (bottomBorrowed = menu || test || saveFailed) for
// the rest of the run, and did not pause. In Split the battle box, its text and the HUD were then drawn to no screen.
//
// Now:
// - Each new failed save (each write ctr_file_system.c gives up on, counted at CtrSafeSave_failed, link-wrapped, after
//   its flag is set) pauses the game the way the options menu does (main's paused path: no Step, music on,
//   no game input: z_inputlate.c
//   sees the pause as a test's) and shows the warning on the bottom screen until A. The first second's presses don't
//   count (a player mashing through text), and a run no player drives goes on by itself after 3 s, logged. The
//   press's own frame is the last paused one, in every layout: its buttons and pen never reach a Step, and a pen held
//   through it is dropped until lifted. A key the game had down before the warning and let go under it reaches the
//   game as up with no release (a paused frame's key edges are dropped at the yield), so the game sees no edge the
//   player didn't make in a frame it ran. Then the bottom screen goes back to the game; the log keeps the failure.
// - The page is the options menu's: its frame, font and colours (swDraw). Its last line, "A: Continue", shows only when A
//   counts; another failure while it is up starts the first second again, and the line goes until that is over.
// - The game's clock (current_time, get_timer, delta_time) leaves a frame paused here out, as it does every frame the
//   game doesn't step (z_gameclock.c).
// - The options menu over the warning: the warning waits and is shown again when the menu closes. A failure while
//   the menu is open: the warning waits behind the menu, then shows. The performance test picked in that menu
//   (development builds) has the screen and
//   its own presses, with no SAVE FAILED line over its pages; the warning shows again in the frame it gives the screen
//   back (B), before any Step.
// - A Split frame that would begin without its bottom target after the menu or the warning gave the screen back is
//   held one more paused frame (the target is lent at the next frame's start), so the game never runs one frame
//   blind. The test's own hand-back is left alone (it would move its window).
// - Every Split frame the game ran and showed with its bottom panel going to no screen is counted at the shared place
//   (main's one yield a frame, which every route and the composer's doors pass) and logged as a run, "Split bottom to
//   no screen", EXPECTED for the test's warm-up, its hand-back, or the game-over role, UNEXPECTED otherwise. A frame
//   main shows on neither screen (a room change's, one skipped whole) has no panel to lose and is not counted.
//
// Every existing function keeps its code; only call targets change: main.c's yield, its SAVE FAILED line and its
// question to the test (CMakeLists.txt's renames), and z_inputlate.c's (and z_titandiag.c's) call of the real test's
// frame start. Code and constants in .text_savewarn and .rodata_savewarn_in_text (late text, appended); the state is
// carved from z_sdmigrate.c's placeholder (SM_CARVE_SAVEWARN), so no late static moves.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctr_benchmark.h"
#include "ctr_bottom_view.h"
#include "ctr_display.h"
#include "ctr_fallback.h"
#include "ctr_fpsbox.h"
#include "ctr_frame_pacer.h"
#include "ctr_gpu_queue.h"
#include "ctr_log.h"
#include "ctr_lab.h"
#include "ctr_layout.h"
#include "ctr_menu.h"
#include "ctr_renderer.h"
#include "ctr_wrap_chain.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"

#define SW_CODE __attribute__((noinline, noipa, section(".text_savewarn")))
#define SW_UIFIX5 __attribute__((noinline, noipa, used, section(".text_uifix5")))
#define SW_RO __attribute__((no_reorder, section(".rodata_savewarn_in_text"), aligned(4)))
#define SW_BSS __attribute__((used, section(".bss_savewarn_late,\"aw\",%nobits @"), aligned(4)))

enum {
    SW_ARM_FRAMES = 30,       // a hold's first frames: A doesn't count yet (about 1 s)
    SW_UNATTENDED_FRAMES = 90 // an unattended run's hold goes on by itself after this many frames
};
#include "ctr_savewarn_state.h"

SwState CtrSavewarn_state SW_BSS;
#define sw CtrSavewarn_state
_Static_assert(sizeof(SwState) == 56, "savewarn's state is z_sdmigrate.c's SM_CARVE_SAVEWARN (56 B)");

__attribute__((noinline, noipa, optimize("Os"), section(".text_fpshonest")))
bool CtrSavewarn_fpsPaused(void) { return sw.paused; }

__attribute__((noinline, noipa, optimize("Os"), section(".text_fpshonest")))
bool CtrSavewarn_fpsBottomOwned(void) {
    if (sw.lastYield || sw.renderer == nullptr) return false;
    return *(void* const*) ((const char*) sw.renderer + Layout_renderer.bottomTarget) != nullptr;
}

// The start of argui's state (ctr_argui.c CtrArgui_state; ctr_rosalina.c reads it the same way): whether the options
// menu is open.
typedef struct {
    uint8_t cfg[3];
    bool menuIsOpen;
} SwArguiHead;
extern SwArguiHead CtrArgui_state;
extern bool CtrSave_failed;

void __real_CtrSafeSave_failed(void);
void __wrap_CtrSafeSave_failed(void);
CtrBenchFrame __real_CtrBench_beginFrameTimed(u32 down, double seconds);
CtrBenchFrame CtrSavewarn_beginFrameTimed(u32 down, double seconds);
void CtrBench_yieldBottom(void* renderer, bool yield);
void CtrSavewarn_yield(void* renderer, bool yield);
bool CtrBench_wantsBottomScreenWithPace(void);         // z_pacealign.c
bool CtrSavewarn_wantsBottom(void);
void CtrOptmenu_saveWarn(const char* line);            // ctr_optmenu.c
void CtrSavewarn_line(const char* line);
bool CtrGamedir_optionsLost(void);                     // z_gamedir.c
bool CtrMidfight_splitShown(void);                     // z_battlesplit.c: this frame began split
bool CtrGameover_ownsBottom(void);                    // ctr_gameoverscreen.inc: the ordinary target owns Bottom
#ifdef CTRPORT_M0B
// A composer build's Split frame is also one the composer alone splits (diag/ctr_m0b.inc: its own targets, made and
// begun, with no route Split; CtrMidfight_splitShown is the route's). Without this, with Game
// Top, Other screen Off and no dialogue below, a failed save was taken as the consoles' line and lent the bottom.
bool CtrM0b_bottomShown(void);
#define SW_SPLIT_SHOWN() (CtrMidfight_splitShown() || CtrM0b_bottomShown())
#else
#define SW_SPLIT_SHOWN() CtrMidfight_splitShown()
#endif
bool CtrScreens_gameBelow(void);
bool CtrMain_unattendedLaunch(void); // main.c: --lab, --exit-after or a valid --timeout
bool CtrInputlate_replaying(void);   // z_inputlate.c: replay still owns gameplay input
extern bool CtrScreens_onBottom;                       // the game is on the bottom screen (the consoles on top)
extern bool CtrScreens_otherOff;                       // Other screen: Off
void CtrMidfight_endSession(Renderer* renderer);       // ctr_midfight.inc: main's call as its loop ends
void CtrSavewarn_endSession(Renderer* renderer);
// The options menu's own drawing (ctr_optmenu.c optPlace, optFlush): the shown buffer once no flip is on its way, the
// spare, the font's painter, the copy to the shown buffer (the frame's third pixel, the bottom screen's format) and its
// flush.
u8* CtrTap_optionsShown(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height); // z_fpsghost_hintpage.c
u8* CtrPacer_backFramebuffer(gfxScreen_t screen, gfx3dSide_t side);                     // ctr_frame_pacer.c
void CtrBlank_consolesSingle(gfxScreen_t screen, bool on);                              // ctr_gpu_queue.c
unsigned CtrRgb8_consoleBpp(gfxScreen_t screen);                                        // ctr_bottomrgb8.h
Result CtrRgb8_flushMenu(const void* shown, u32 bytes);                                 // ctr_bottomrgb8.h
void CtrOptmenu_text(uint16_t* fb, int32_t x, int32_t y, const char* s, uint32_t col);  // ctr_optmenu.c
void* CtrMenuborder_copy(void* to, const void* from, size_t bytes);                     // z_menuborder.c

// Log and page strings in the shipped late-section order.
static const char swCauseBench[] SW_RO = "EXPECTED (harness): the test has the bottom screen (warm-up or hand-back)";
static const char swCauseMenu[] SW_RO = "UNEXPECTED: the options menu had the bottom screen";
static const char swCauseSave[] SW_RO = "UNEXPECTED: the save warning had the bottom screen";
static const char swCauseTarget[] SW_RO = "UNEXPECTED: no bottom target";
static const char swRunEnd[] SW_RO =
    "Split bottom to no screen: frames %ld-%ld (%ld frames), %s; totals %lu expected, %lu unexpected\n";
static const char swRunFrom[] SW_RO = "Split bottom to no screen from frame %ld: %s\n";
static const char swAck[] SW_RO = "Save warning: gone on at frame %ld after %ld paused frames (%s)\n";
static const char swMore[] SW_RO = "Save warning: %lu more failed save(s) (%lu in all) at frame %ld while it is up\n";
static const char swNew[] SW_RO =
    "Save warning: %lu new failed save(s) (%lu in all) at frame %ld with game content on the bottom screen (Split, the "
    "game below, the magnifier or dialogue below): the game is paused for the warning. Previous saves are at their "
    "normal names or in saves/*.bak; copy saves/ to a PC before repairs\n";
static const char swLater[] SW_RO =
    "Save warning: %lu new failed save(s) (%lu in all) at frame %ld, written later before the warning could show\n";
static const char swConsoles[0x7f] SW_RO =
    "Save warning: %lu new failed save(s) (%lu in all) at frame %ld; the game is paused for the warning\n";
static const char swOptions[] SW_RO =
    "Save warning: %lu options change not on the card (%lu failed saves so far) at frame %ld; the game is paused for it\n";
static const char swHeading[] SW_RO = "Saving failed";
static const char swLost[] SW_RO = "Your latest progress may not be saved.";
static const char swCheck[] SW_RO = "Check the SD card and free space.";
static const char swIfSave[] SW_RO = "If a SAVE failed,";
static const char swRetry[] SW_RO = "try saving again before quitting.";
static const char swOptHeading[] SW_RO = "Options not saved";
static const char swOptLost[] SW_RO = "Your options could not be saved.";
static const char swOptWhen[] SW_RO = "Changes may be lost when you close";
static const char swOptGame[] SW_RO = "the game.";
static const char swOptLock[] SW_RO = "Check that the SD card is not locked";
static const char swOptSpace[] SW_RO = "and has free space.";
static const char swContinue[] SW_RO = "A: Continue";
static const char swAckTest[] SW_RO = "by itself: savefail_ack";
static const char swAckAuto[] SW_RO = "by itself: unattended run";
static const char swByMenu[] SW_RO = "options menu";
static const char swBySave[] SW_RO = "save warning";
static const char swAckWithdrawn[] SW_RO = "withdrawn: the save was written later";
static const char swAckA[] SW_RO = "A";
static const char swUnplaced[] SW_RO =
    "Save warning: UNEXPECTED: the screen's shown buffer could not take the page (format or buffer); the game is paused "
    "without it\n";
static const char swSettle[] SW_RO =
    "Save warning: frame %ld held one more paused frame for Split's bottom screen (given back by the %s)\n";

static SW_CODE const char* swCause(uint32_t cause) {
    if (cause == SW_BENCH) return swCauseBench;
    if (cause == SW_MENU) return swCauseMenu;
    if (cause == SW_SAVE) return swCauseSave;
    return swCauseTarget;
}

static SW_CODE int32_t swFrame(void) {
    Renderer* renderer = sw.renderer;
    return renderer != nullptr && renderer->runner != nullptr ? (int32_t) renderer->runner->frameCount : -1;
}

static SW_CODE bool swFailed(void) {
    return __atomic_load_n(&CtrSave_failed, __ATOMIC_ACQUIRE);
}

bool CtrSavewarn_visible(void);
SW_UIFIX5 bool CtrSavewarn_visible(void) {
    return sw.hold != 0;
}

// The bottom screen is the game's this frame: a split battle, the game below, the magnifier, dialogue below (shown or
// not: the next text needs the screen before it is drawn). Not the consoles (stats and log) or Off.
static SW_CODE bool swGameBelow(void) {
    if (SW_SPLIT_SHOWN() || CtrScreens_gameBelow()) return true;
    if (sw.renderer == nullptr) return false;
    CtrDisplaySettings d = CtrRenderer_getDisplay(sw.renderer);
    return d.bottomMode == BOTTOM_MODE_MAGNIFIER || d.dialogueBottom;
}

// It is the game's by the dialogue below setting alone, and the consoles are what it shows: Other screen's stats and log,
// no text on them. The settings are this frame's (a menu's close applied); the text is the renderer's, or, while the
// screen is lent (a box is put away for that, and no Step can make one), what it showed as it was lent.
static SW_CODE bool swConsolesIdle(void) {
    if (SW_SPLIT_SHOWN() || CtrScreens_gameBelow() || sw.renderer == nullptr) return false;
    CtrDisplaySettings d = CtrRenderer_getDisplay(sw.renderer);
    bool text = sw.lastYield ? sw.boxBefore : CtrRenderer_dialogueShown(sw.renderer);
    return d.bottomMode == BOTTOM_MODE_CONSOLE && !CtrScreens_otherOff && !text;
}

// ===[ Failed saves, counted where they are given up on (any thread) ]===
// The flag first, then the count: a reader that sees the count (read first) and a clear flag knows a later write cleared
// it, never that the flag is still to come.
SW_CODE void __wrap_CtrSafeSave_failed(void) {
    __real_CtrSafeSave_failed();
    __atomic_add_fetch(&sw.failures, 1u, __ATOMIC_ACQ_REL);
}

#ifdef CTRPORT_SAVEWARN_TEST
static void swTestRaise(void);
static void swTestShot(void);
#endif
static void swCharge(void);

// ===[ The frame's start: the pause (z_inputlate.c's call of the real test's, so the input latch sees it) ]===
static inline bool swTestHold(void) {
#ifdef CTRPORT_SAVEWARN_TEST
    return sw.testHold;
#else
    return false;
#endif
}

static SW_CODE void swClearHold(void) {
    sw.hold = 0;
    sw.holdFrames = 0;
    sw.placed = 0;
    sw.drawn = 0;
    if (sw.options == 1) sw.options = 2;
#ifdef CTRPORT_SAVEWARN_TEST
    sw.testHold = 0;
#endif
}

static SW_CODE void swEndHold(const char* why) {
    logInfo(swAck, (long) swFrame(), (long) sw.holdFrames, why);
    swClearHold();
}

// The sandbox can drive its script but cannot own the player's failed writes. In particular beginTest flushes the
// player's write queue *before* entering the sandbox; do not drain its warning during a measurement without Bottom.
static inline bool swDeferWrites(void) {
    return CtrBench_running() && !CtrMain_unattendedLaunch();
}

static SW_CODE void swSuspendHold(void) {
    if (sw.options == 1) {
        swClearHold();
        sw.options = 0; // its turn comes again
        return;
    }
#ifdef CTRPORT_SAVEWARN_TEST
    if (swTestHold()) sw.testPending += sw.hold;
    else
#endif
        sw.seen -= sw.hold;
    swClearHold();
}

// A new failure pauses for the themed warning on either layout. A later successful save can withdraw a real failure.
static SW_CODE void swTake(uint32_t n, uint32_t total, bool failed) {
    const char* what = swLater;
    if (failed) {
        what = sw.options == 1 ? swOptions : !sw.hold ? (swGameBelow() && !swConsolesIdle() ? swNew : swConsoles) : swMore;
        sw.hold = (uint8_t) (n > 255u - sw.hold ? 255u : sw.hold + n);
        sw.holdFrames = 0;
        sw.unattended = CtrMain_unattendedLaunch() || CtrInputlate_replaying() ||
                        (swTestHold() && CtrBench_running()) ? 2 : 1;
    }
    logInfo(what, (unsigned long) n, (unsigned long) total, (long) swFrame());
}

static inline bool swHasPending(uint32_t failures) {
#ifdef CTRPORT_SAVEWARN_TEST
    if (sw.testPending) return true;
#endif
    return failures != sw.seen;
}

static SW_CODE void swTakePending(uint32_t failures, bool failed) {
    if (!swTestHold() && failures != sw.seen && !swDeferWrites()) {
        uint32_t n = failures - sw.seen;
        sw.seen = failures;
        if (failed && sw.options == 1) swClearHold(); // the failed save's page takes the options page's place
        swTake(n, failures, failed);
    }
#ifdef CTRPORT_SAVEWARN_TEST
    if (!sw.hold && sw.testPending) {
        uint32_t raised = (sw.testAt[0] < 0) + (sw.testAt[1] < 0);
        uint8_t n = sw.testPending;
        sw.testPending = 0;
        sw.testHold = 1;
        swTake(n, raised, true);
    }
#endif
}

// Options the card did not take (z_gamedir.c): the same page once a run, never in a fight or another scene the options
// menu treats as one (ctr_midfight.inc's phase, which keeps Omega's through its restart).
static SW_CODE void swTakeOptions(void) {
    if (sw.options != 0 || sw.hold || CtrMidfight_active.phase != MF_OUTSIDE || swDeferWrites() ||
        !CtrGamedir_optionsLost()) return;
    sw.options = 1;
    swTake(1, sw.seen, true);
}

// A frame paused here: the FPS window leaves it out (CtrSavewarn_fpsPaused) and its key edges are dropped (at the
// yield).
static SW_CODE CtrBenchFrame swPause(void) {
    sw.paused = 1;
    sw.heldNow = 1;
    return BENCH_FRAME_PAUSE;
}

// The test gave the bottom screen back in its own frame start (B in the performance picker): a warning that waited for
// it pauses this frame, before a Step runs with Split's bottom target still the test's.
static SW_CODE CtrBenchFrame swAfterTest(bool bench, CtrBenchFrame result) {
    if (!bench || result != BENCH_FRAME_RUN || sw.renderer == nullptr || CtrBench_wantsBottomScreenWithPace()) return result;
    uint32_t failures = __atomic_load_n(&sw.failures, __ATOMIC_ACQUIRE); // before the flag (see the wrap)
    if (swHasPending(failures)) swTakePending(failures, swFailed());
    return sw.hold ? swPause() : result;
}

// A paused frame here (the warning, or the settle frame) doesn't call the real test's frame start: a test's script
// doesn't tick while the game is held, so its keys reach the game at the same game frames with a failed save and
// without (as the composer's menu freeze does for the options menu).
SW_CODE CtrBenchFrame CtrSavewarn_beginFrameTimed(u32 down, double seconds) {
#ifdef CTRPORT_SAVEWARN_TEST
    swTestRaise();
#endif
    swCharge(); // the last frame's panel, before a remote quit leaves (main: after this call, before its yield)
    bool menu = CtrArgui_state.menuIsOpen;
    bool bench = CtrBench_wantsBottomScreenWithPace();
    sw.paused = 0;
    uint32_t failures = __atomic_load_n(&sw.failures, __ATOMIC_ACQUIRE); // before the flag (see the wrap)
    bool failed = swFailed();
    // The test took over from a warning (through the Options picker). Put it back in its own pending queue; a live
    // failure waits for the player even when the benchmark subsequently gives up Bottom for measurement.
    if (sw.hold && (bench || (!swTestHold() && swDeferWrites()))) swSuspendHold();
    if (!bench && sw.renderer != nullptr && swHasPending(failures)) swTakePending(failures, failed);
    if (!bench && !menu && sw.renderer != nullptr) swTakeOptions();
    // This frame is the warning's, also when it ends in it: what was pressed or put down meanwhile is never the game's.
    bool paused = sw.hold != 0;
    if (sw.hold) {
        if (!swTestHold() && !failed && sw.options != 1) {
            swEndHold(swAckWithdrawn);
        } else if (!menu && !sw.menuWas) {
            // Frames with the menu shut, this frame and the last (the press that closed it is the menu's).
            sw.holdFrames++;
            bool timedTest = swTestHold() && sw.ackAfter > 0;
            int32_t after = timedTest ? sw.ackAfter : sw.unattended == 2 ? SW_UNATTENDED_FRAMES : 0;
            if (sw.holdFrames > SW_ARM_FRAMES && (down & KEY_A) != 0) swEndHold(swAckA);
            else if (after > 0 && sw.holdFrames >= after) swEndHold(timedTest ? swAckTest : swAckAuto);
        }
    }
    if (sw.hold) {
        if (sw.placed == 2) {
            logWarn(swUnplaced);
            sw.placed = 3;
        }
#ifdef CTRPORT_SAVEWARN_TEST
        swTestShot();
#endif
    }
    if (paused) {
        swPause();
        sw.paused = !menu; // the options menu's frames are its own
        return BENCH_FRAME_PAUSE;
    }
    // A hand-back to a split frame: the frame began with the bottom screen yielded, so it has no bottom target until
    // the next frame's start. Paused one more frame, unless the test is the one giving it back.
    bool yieldNow = menu || bench;
    if (sw.lastYield && !yieldNow && SW_SPLIT_SHOWN() &&
        (sw.lastBorrow == SW_MENU || sw.lastBorrow == SW_SAVE)) {
        logInfo(swSettle, (long) swFrame(), sw.lastBorrow == SW_MENU ? swByMenu : swBySave);
        return swPause();
    }
    return swAfterTest(bench, __real_CtrBench_beginFrameTimed(down, seconds));
}

// ===[ main.c's yield: who has the bottom screen, and the count of Split frames to no screen ]===
static const char* swSplitCause(int32_t cause);
static void swYieldBottom(void* renderer, bool yield);
static SW_CODE void swRunClose(void) {
    if (sw.runCause == SW_NONE) return;
    logInfo(swRunEnd, (long) sw.runFrom, (long) sw.runTo, (long) (sw.runTo - sw.runFrom + 1), swSplitCause(sw.runCause),
            (unsigned long) sw.expected, (unsigned long) sw.unexpected);
    sw.runCause = SW_NONE;
}

static SW_CODE void swRunCount(int32_t frame, int32_t cause) {
    // A lost panel always has a cause. The expected causes share this signed range.
    if (cause <= SW_BENCH) sw.expected++;
    else sw.unexpected++;
    if (sw.runCause != cause) {
        swRunClose();
        sw.runCause = (int8_t) cause;
        sw.runFrom = frame;
        logInfo(swRunFrom, (long) frame, swSplitCause(cause));
    }
    sw.runTo = frame;
}

// The renderer's shown frames (its present and the Split presenter count one each; a frame skipped whole, or a room
// change's, which main keeps off both screens, counts none), low byte: one frame's change is all that is read.
static SW_CODE uint8_t swPresents(void) {
    CtrRenderStats stats = CtrRenderer_getStats(sw.renderer);
    return (uint8_t) (stats.nativeFrames + stats.fullFrames);
}

// Last frame's panel, once the game has run that frame (a paused frame draws nothing) and its endFrame is over: it is
// counted only if that frame was shown at all. At the next frame's start, or main's yield, or the session's end.
static SW_CODE void swCharge(void) {
    int32_t frame = swFrame();
    if (frame == sw.frame) return;
    if (sw.pendLost && swPresents() != sw.presents) swRunCount(sw.frame, (int8_t) sw.pendCause);
    else swRunClose();
    sw.pendLost = 0;
    sw.frame = frame;
}

void CtrSavewarn_chargeQuitFrame(void);
__attribute__((noinline, section(".text_exitsafe_quit"))) void CtrSavewarn_chargeQuitFrame(void) {
    // The quit iteration can present again without stepping. Sample the last game frame before that present.
    swCharge();
}

SW_CODE void CtrSavewarn_yield(void* renderer, bool yield) {
    sw.renderer = renderer;
    // A frame paused here: the key edges its input delivery made just now (main's setDisplay; a key let go under the
    // warning reads as a release) are not the game's. A frame that runs drops its own after Draw (main.c).
    if (sw.heldNow) {
        sw.heldNow = 0;
        Runner* runner = ((Renderer*) renderer)->runner;
        if (runner != nullptr && runner->keyboard != nullptr) RunnerKeyboard_beginFrame(runner->keyboard);
    }
    bool menu = CtrArgui_state.menuIsOpen;
    bool bench = CtrBench_wantsBottomScreenWithPace();
    // Only claim the warning's screen when its frame-start decision entered the modal.
    yield = menu || bench || sw.hold;
    uint32_t borrow = !yield ? SW_NONE : bench ? SW_BENCH : menu ? SW_MENU : SW_SAVE;
    // Revoke the previous elevator touch session before yielding Bottom to the warning.
    if (borrow == SW_SAVE && sw.lastBorrow != SW_SAVE) CtrLift_forget();
    swCharge();
    // This frame's: split since its start, and its bottom target yielded or never lent (the frame began yielded).
    void* target = *(void* const*) ((const char*) renderer + Layout_renderer.bottomTarget);
    sw.pendLost = SW_SPLIT_SHOWN() && (yield || target == nullptr);
    if (sw.pendLost) sw.presents = swPresents();
    sw.pendCause = (uint8_t) (yield ? borrow : sw.lastBorrow != SW_NONE ? sw.lastBorrow : SW_TARGET);
    sw.lastBorrow = (uint8_t) borrow;
    // The text below as the screen is lent: what the consoles' question asks while it is (swConsolesIdle).
    if (yield && !sw.lastYield) sw.boxBefore = CtrRenderer_dialogueShown(renderer);
    sw.lastYield = yield;
    sw.menuWas = menu; // here, after the menu's update: the frame start isn't called while a frozen menu is open
    swYieldBottom(renderer, yield);
}

#define SW_GAMEOVER_CODE __attribute__((noinline, noipa, section(".text_utfix1130")))
static SW_GAMEOVER_CODE const char* swSplitCause(int32_t cause) {
    static const char gameover[] __attribute__((section(".rodata_utfix1130"), aligned(4))) =
        "EXPECTED: game over uses the ordinary game target on Bottom";
    return cause == SW_GAMEOVER ? gameover : swCause(cause);
}

Result CtrDimlight_bottomOffInit(void);
Result CtrDimlight_powerOn(u32 screen);
Result CtrDimlight_powerOff(u32 screen);

// A warning can start with Bottom dark, while Step and the renderer's normal screen setup are paused.
// Hand the light back when the last borrower goes away, or let the game take it if it now needs Bottom.
static SW_UIFIX5 void swBorrowBottom(void* renderer, bool yield) {
    extern bool gameBelowForLight(void) __asm__("swGameOwnsBottom");
    extern void releaseBottom(void*, bool) __asm__("swClearReleasedBottom");
    releaseBottom(renderer, yield);
    if (sw.lastBorrow == SW_SAVE && !sw.litBottom && !CtrScreens_onBottom && CtrScreens_otherOff) {
        if (R_SUCCEEDED(CtrDimlight_bottomOnInit())) {
            CtrDimlight_powerOn(GSPLCD_SCREEN_BOTTOM);
            gspLcdExit();
            sw.litBottom = true;
        }
    } else if (!yield && sw.litBottom) {
        if (!CtrScreens_otherOff || gameBelowForLight()) {
            sw.litBottom = false;
        } else if (R_SUCCEEDED(CtrDimlight_bottomOffInit())) {
            CtrDimlight_powerOff(GSPLCD_SCREEN_BOTTOM);
            gspLcdExit();
            sw.litBottom = false;
        }
    }
}

static SW_GAMEOVER_CODE void swYieldBottom(void* renderer, bool yield) {
    // Keep explicit borrowers' causes. Only a missing Split target can be the room handoff.
    if (sw.pendLost && sw.pendCause == SW_TARGET && CtrGameover_ownsBottom()) sw.pendCause = (uint8_t) SW_GAMEOVER;
    extern __typeof__(swBorrowBottom) borrowBottom __asm__("swBorrowBottom");
    borrowBottom(renderer, yield);
}

// Report the actual owner recorded at main's last hand-off to the consoles.
CtrFallbackId CtrStockFade_yieldOwner(Renderer*);
__attribute__((noinline, noipa, section(".text_stockfade")))
CtrFallbackId CtrStockFade_yieldOwner(Renderer* renderer) {
    if (sw.renderer == renderer && sw.lastYield) {
        switch (sw.lastBorrow) {
            case SW_BENCH: return CTR_FALLBACK_STOCK_FADE_BENCH_CONSOLE;
            case SW_MENU: return CTR_FALLBACK_STOCK_FADE_MENU_CONSOLE;
            case SW_SAVE: return CTR_FALLBACK_STOCK_FADE_SAVE_CONSOLE;
        }
    }
    return CTR_FALLBACK_STOCK_FADE_UNKNOWN_YIELD;
}

// main.c's call as its loop ends (a quit leaves it before the yield; a player's quit after its own endFrame, which
// shows the last frame's picture again): the last frame's panel and the run still open.
SW_CODE void CtrSavewarn_endSession(Renderer* renderer) {
    if (sw.renderer != nullptr) swCharge();
    sw.pendLost = 0;
    swRunClose();
    CtrMidfight_endSession(renderer);
}

// main.c uses the menu's console path while the modal owns the screen.
SW_CODE bool CtrSavewarn_wantsBottom(void) {
    return CtrBench_wantsBottomScreenWithPace() || sw.hold;
}

#ifdef CTRPORT_M0B
// A pass of a declared hold (z_inputlate.c: its input is kept, and the test's frame start above, with this file's
// settle, is not called for it): the same hand-back settle. The frame began with the bottom screen lent (the options
// menu, closed in this pass, or the warning's), so it has no bottom target until the next frame's start; a held pass
// run now would show its top panel alone over a bottom the game has again, and is discarded and the hold handed over.
// True: this pass is a paused one, as the menu's were. The game's clock leaves
// it out as it does outside a hold (at the next pass's call here: a hold's passes are on the clock but for its held
// ones, ctr_m0b_rule.h m0bRuleHoldBegin, so the two add). The condition is CtrSavewarn_beginFrameTimed's settle.
SW_CODE bool CtrSavewarn_heldSettle(void) {
    Renderer* renderer = sw.renderer;
    if (sw.paused && renderer != nullptr && renderer->runner != nullptr)
        renderer->runner->gameStartTime += (uint64_t) (renderer->runner->deltaTime * 1000.0);
    sw.paused = 0;
    bool menu = CtrArgui_state.menuIsOpen;
    bool yieldNow = menu || CtrBench_wantsBottomScreenWithPace() || sw.hold;
    if (!sw.lastYield || yieldNow || !SW_SPLIT_SHOWN() || (sw.lastBorrow != SW_MENU && sw.lastBorrow != SW_SAVE))
        return false;
    logInfo(swSettle, (long) swFrame(), sw.lastBorrow == SW_MENU ? swByMenu : swBySave);
    swPause();
    return true;
}
#endif
#ifdef CTRPORT_DRAWPATH
// Who has the bottom screen this frame, as main's yield chose it (SW_*: none, the test, the options menu, the save
// warning): the draw path's held pass names its lender by it (ctr_drawpath.inc, ctr_gpu_queue.c DP_HELD_BOTTOM_LENT).
SW_CODE uint8_t CtrSavewarn_borrow(void) {
    return sw.lastBorrow;
}
#endif

// The page, as the options menu draws its own: composed in the spare buffer of the screen the consoles have (the frame,
// the line above the bottom line, the font), then copied to the one shown at that screen's vblank. The bottom screen,
// or the top if the game could not leave the bottom (CtrGsfix_yield); the game below goes to the top at the next frame's
// start, so the page waits two frames for that. Drawn again when the shown buffer changes, when A's line does, after the
// options menu, in the first frames (a box put away clears the screen), and once a second. Main selected the consoles' lock for this call.
#define SW_PAGE_BYTES (320u * 240u * 2u)
#define SW_TOP_SIDE (40u * 240u) // the top screen's left side bar, in pixels
static SW_CODE void swDraw(void) {
    bool top = CtrScreens_onBottom;
    if (top && 3 > sw.holdFrames) return;
    gfxScreen_t screen = top ? GFX_TOP : GFX_BOTTOM;
    u16 w = 0, h = 0;
    uint16_t* shown = nullptr;
    uint16_t* spare = nullptr;
    if (CtrRgb8_consoleBpp(screen) != 0) {
        shown = (uint16_t*) CtrTap_optionsShown(screen, GFX_LEFT, &w, &h);
        spare = (uint16_t*) CtrPacer_backFramebuffer(screen, GFX_LEFT);
        CtrBlank_consolesSingle(screen, false); // the shown read turned double buffering on
    }
    if (shown == nullptr || spare == nullptr || shown == spare || w != 240u) {
        if (sw.placed == 0) sw.placed = 2;
        return;
    }
    bool armed = sw.holdFrames >= SW_ARM_FRAMES;
    uint8_t key = (uint8_t) (((uintptr_t) shown >> 10 & 0xFCu) | (armed ? 3u : 1u));
    if (sw.drawn == key && sw.holdFrames > 4 && sw.holdFrames % SW_ARM_FRAMES != 0) return;
    sw.drawn = key;
    GSPGPU_Event vblank = top ? GSPGPU_EVENT_VBlank0 : GSPGPU_EVENT_VBlank1;
    gspWaitForEvent(vblank, true); // a flip just made shows at its screen's next vblank: the spare is off the LCD then
    if (top) {
        memset(shown, 0, (size_t) w * h * 2u);
        GSPGPU_FlushDataCache(shown, (u32) w * h * 2u);
        shown += SW_TOP_SIDE;
        spare += SW_TOP_SIDE;
    }
    uint16_t* p = spare;
    for (uint32_t x = 0; 320u > x; x++) {
        for (uint32_t y = 0; 240u > y; y++) *p++ = (x - 2u >= 316u || y - 2u >= 236u || y == 25u) ? 0xFFFFu : 0u;
    }
    bool options = sw.options == 1;
    CtrOptmenu_text(spare, 12, 8, options ? swOptHeading : swHeading, 0xFFE0u);
    CtrOptmenu_text(spare, 24, 36, options ? swOptLost : swLost, 0xFFFFu);
    CtrOptmenu_text(spare, 24, 50, options ? swOptWhen : swCheck, 0xFFFFu);
    if (options) CtrOptmenu_text(spare, 24, 64, swOptGame, 0xFFFFu);
    CtrOptmenu_text(spare, 24, 78, options ? swOptLock : swIfSave, 0xFFFFu);
    CtrOptmenu_text(spare, 24, 92, options ? swOptSpace : swRetry, 0xFFFFu);
    if (armed) CtrOptmenu_text(spare, 12, 221, swContinue, 0xFFFFu);
    gspWaitForEvent(vblank, true);
    CtrMenuborder_copy(shown, spare, SW_PAGE_BYTES);
    CtrRgb8_flushMenu(shown, SW_PAGE_BYTES);
    GSPGPU_FlushDataCache(spare, SW_PAGE_BYTES); // the game's next transfer goes there: no line of the page after it
}

// main.c's SAVE FAILED line (its saveFailureWarning, the menu console selected): the warning's page while it is up and
// the menu shut; the line where the consoles have the bottom screen; nothing over the game's, nor over the test's
// pages while a failure waits for them (its warning is shown after).
SW_CODE void CtrSavewarn_line(const char* line) {
    if (!sw.hold) {
        bool waits = CtrBench_wantsBottomScreenWithPace() && __atomic_load_n(&sw.failures, __ATOMIC_ACQUIRE) != sw.seen;
        if (sw.lastYield && !waits) CtrOptmenu_saveWarn(line);
    } else if (CtrArgui_state.menuIsOpen) {
        sw.drawn = 0;
        if (sw.options != 1) CtrOptmenu_saveWarn(line);
    } else {
        swDraw();
    }
}

#ifdef CTRPORT_SAVEWARN_TEST
// ===[ savefail test builds (build.sh savefail): a failed save on demand ]===
// --ini savefail_at=F[,G] raises a diagnostic warning at the game's frame F (and G), without changing the real
// save-failure flag. --ini savefail_ack=K lets the injected warning go on after K frames. main.c's --ini calls come here
// (CtrArgui_override renamed on main.c; ballast's builds take the same call, so the two words don't mix); main logs
// each line it takes ("Remote: setting ... for this run"), so nothing logs here (its first call is before the log).
#define SW_TEST_CODE __attribute__((noinline, noipa, section(".text_savewarntest")))
#define SW_TEST_RO __attribute__((section(".rodata_savewarntest_in_text"), aligned(4)))
// "key=" prefixes, as the bench keys are matched (the row linter reads a build's keys in that form).
static const char swTestAtKey[] SW_TEST_RO = "savefail_at=";
static const char swTestAckKey[] SW_TEST_RO = "savefail_ack=";
static const char swTestTwo[] SW_TEST_RO = " %ld , %ld %n";
static const char swTestOne[] SW_TEST_RO = " %ld %n";
static const char swTestRaised[] SW_TEST_RO = "Save warning test: a failed save raised at frame %ld (savefail_at %ld)\n";

bool CtrArgui_override(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
bool CtrSavewarn_override(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);

SW_TEST_CODE bool CtrSavewarn_override(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    int at = -1, end = -1;
    long a = 0, b = 0;
    if (strncmp(line, swTestAtKey, sizeof swTestAtKey - 1) == 0) {
        at = (int) sizeof swTestAtKey - 1;
        int n = sscanf(line + at, swTestTwo, &a, &b, &end);
        if (n != 2) {
            end = -1;
            b = 0;
            n = sscanf(line + at, swTestOne, &a, &end);
        }
        if (n < 1 || end < 0 || line[at + end] != '\0' || a <= 0 || b < 0 || a > 0x7fffffffL || b > 0x7fffffffL) return false;
        // Taken again at every game load (main's second call): a frame already raised (-1) stays raised.
        if (sw.testAt[0] >= 0) sw.testAt[0] = (int32_t) a;
        if (sw.testAt[1] >= 0) sw.testAt[1] = (int32_t) b;
        return true;
    }
    if (strncmp(line, swTestAckKey, sizeof swTestAckKey - 1) == 0) {
        at = (int) sizeof swTestAckKey - 1;
        if (sscanf(line + at, swTestOne, &a, &end) != 1 || end < 0 || line[at + end] != '\0' || a <= 0 || a > 30000) return false;
        sw.ackAfter = (int16_t) a;
        return true;
    }
    return CtrArgui_override(settings, line, caps);
}

// The warning's pictures (shot_<frame>v.bmp and w.bmp, both screens, saved as the next paused frame begins): before A's
// line and with it.
static const char swTestShotSuffix[] SW_TEST_RO = "w";
static const char swTestShotEarly[] SW_TEST_RO = "v";
static SW_TEST_CODE void swTestShot(void) {
    if ((sw.holdFrames == 15 || sw.holdFrames == SW_ARM_FRAMES + 5) && sw.renderer != nullptr)
        CtrRenderer_requestScreenshotSuffixed(sw.renderer, sw.holdFrames == 15 ? swTestShotEarly : swTestShotSuffix);
}

static SW_TEST_CODE void swTestRaise(void) {
    int32_t frame = swFrame();
    for (int k = 0; 2 > k; k++) {
        int32_t at = sw.testAt[k];
        if (at <= 0 || at > frame) continue;
        sw.testAt[k] = -1;
        logInfo(swTestRaised, (long) frame, (long) at);
        sw.testPending++;
    }
}
#endif

// These helpers follow the frozen warning slots. A configured but idle dialogue screen is free here.
#define SW_RELEASE_CODE __attribute__((noinline, noipa, used, section(".text_uifix5numbers")))
static SW_RELEASE_CODE bool swGameOwnsBottom(void) {
    if (SW_SPLIT_SHOWN() || CtrScreens_onBottom || CtrScreens_gameBelow() || CtrGameover_ownsBottom()) return true;
    CtrDisplaySettings d = CtrRenderer_getDisplay(sw.renderer);
    return d.bottomMode == BOTTOM_MODE_MAGNIFIER ||
           (d.dialogueBottom && (sw.boxBefore || CtrRenderer_dialogueShown(sw.renderer)));
}

static SW_RELEASE_CODE void swClearReleasedBottom(void* renderer, bool yield) {
    if (!yield && sw.pendCause == SW_SAVE &&
        *(const bool*) ((const char*) renderer + Layout_renderer.bottomYielded) && !swGameOwnsBottom()) {
        // Like a test's hand-back, blacken both buffers at their full RGB8 size before restoring console ownership.
        CtrGpu_waitIdle();
        CtrLog_beginConsole();
        u16 w = 0, h = 0;
        u8* shown = CtrPacer_shownFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h);
        u8* back = CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT);
        CtrBlank_consolesSingle(GFX_BOTTOM, false);
        u32 bytes = (u32) w * h * 3u;
        if (shown != nullptr) {
            memset(shown, 0, bytes);
            GSPGPU_FlushDataCache(shown, bytes);
        }
        if (back != nullptr && back != shown) {
            memset(back, 0, bytes);
            GSPGPU_FlushDataCache(back, bytes);
        }
        CtrLog_endConsole();
    }
    CtrBench_yieldBottom(renderer, yield);
}
