// inputlatch 0b18ff39, attached through existing calls: no main/engine body grows.
#include <3ds.h>
#include <stdlib.h>
#include "ctr_benchmark.h"
#include "ctr_chapters.h"
#include "ctr_input.h"
#include "ctr_input_delivery.h"
#include "ctr_menu.h"
#include "ctr_renderer.h"
#include "ctr_wrap_chain.h"
#include "input_recording.h"
#include "log.h"
#include "z_composestep.h" // a declared hold's questions (CTRPORT_M0B; nothing without)

#define CODE __attribute__((noinline, section(".text.late.inputlate")))
#define BSS __attribute__((section(".bss.late.inputlate")))
#define RO __attribute__((section(".rodata.inputlate_in_text")))
// The next beginFrame link (ctr_wrap_chain.h: battlesplit's); the real one where none is set (the host test).
#ifndef CTR_BEGINFRAME_AFTER_INPUTLATE
#define CTR_BEGINFRAME_AFTER_INPUTLATE __real_CtrRenderer_beginFrame
#endif

static Runner* game BSS;
static Renderer* gameRenderer BSS;
static uint32_t previousKeys BSS;
static CtrInputStats stats BSS;
static bool inputlateInFrame BSS;
static bool menuOpen BSS;
static bool menuWasOpen BSS;
static bool benchWasActive BSS;
static bool benchPaused BSS;
static bool suppressHeld BSS;
static bool blockPolledKeys BSS;
static bool playback BSS;
#ifdef ENABLE_WAD16
void CtrBattletouch_tipBegin(Runner* runner, bool enabled);
void CtrBattletouch_tipEnd(Runner* runner, uint32_t held, uint32_t down, bool allowLatchedTap);
#endif
#ifdef CTRPORT_M0B
static ComposeKeptKeys keptKeys BSS; // the takes a declared hold owes the game (z_composestep.h, Compose_keptKeys)
void CtrBattletouch_beginKeptInput(bool deferring);
void CtrBattletouch_keptInput(ComposeKeptKeys* queue, bool kept, bool paused, uint32_t previous, CtrInputEdges* input);
void CtrBattletouch_resetKeptInput(void);
// The stylus waits while key edges are owed (COMPOSE_TOUCH_WAITS): its move is a later take's.
bool CtrM0b_keysOwed(void) {
    return keptKeys.count != 0;
}
// Takes with an edge that found the queue full in the run (a fault: the hold's report says it). Its own appended late
// section: a release links it only since its holds are live, and in .text it moved the warm text 16 B.
__attribute__((section(".text_holdon"))) uint32_t CtrM0b_keysMerged(void) {
    return keptKeys.merged;
}
#endif
static const char startFailed[] RO = "Input: could not start the HID sampler\n";
static const char stopped[] RO = "Input: stopped, worker core %d, %lu samples / %lu worker drains, %lu read retries, %lu history overruns; %lu main takeovers, %lu worker returns, %lu retry misses, %lu main drains; elapsed %.3f ms, max worker gap %.3f ms\n";

void __real_CtrBench_sessionStarted(const CtrBenchSession* session);
void __wrap_CtrBench_sessionStarted(const CtrBenchSession* session);
void __real_CtrRenderer_setDisplay(Renderer* renderer, const CtrDisplaySettings* settings);
void __real_CtrRenderer_beginFrame(Renderer* renderer);
void __wrap_CtrRenderer_beginFrame(Renderer* renderer);
void __real_CtrRenderer_endFrame(Renderer* renderer);
void __wrap_CtrRenderer_endFrame(Renderer* renderer);
CtrBenchFrame __real_CtrBench_beginFrameTimed(u32 down, double seconds);
CtrBenchFrame __wrap_CtrBench_beginFrameTimed(u32 down, double seconds);
#ifdef CTRPORT_TITANDIAG_INPUTLATE_CHAIN
CtrBenchFrame Titandiag_beginFrameTimed(u32 down, double seconds);
#endif
u32 __real_hidKeysHeld(void);
u32 __wrap_hidKeysHeld(void);
void __real_RunnerKeyboard_onKeyDown(RunnerKeyboardState* kb, int32_t key);
void __wrap_RunnerKeyboard_onKeyDown(RunnerKeyboardState* kb, int32_t key);
void __real_RunnerKeyboard_onKeyUp(RunnerKeyboardState* kb, int32_t key);
void __wrap_RunnerKeyboard_onKeyUp(RunnerKeyboardState* kb, int32_t key);
void __real_Runner_step(Runner* runner);
void __wrap_Runner_step(Runner* runner);
InputRecording* __real_InputRecording_createPlayer(const char* path, const char* record);
InputRecording* __wrap_InputRecording_createPlayer(const char* path, const char* record);
void __real_InputRecording_processFrame(InputRecording* recording, RunnerKeyboardState* kb, int frame);
void __wrap_InputRecording_processFrame(InputRecording* recording, RunnerKeyboardState* kb, int frame);
bool __real_CtrChapters_takeGameChange(CtrGameSession* session, Runner* runner);
bool __wrap_CtrChapters_takeGameChange(CtrGameSession* session, Runner* runner);
void __real__exit(int status) __attribute__((noreturn));
void __wrap__exit(int status) __attribute__((noreturn));
void CtrInput_getCleanStats(CtrInputStats* stats);

CODE static void inputlateFinish(void) {
#ifdef ENABLE_WAD16
    CtrBattletouch_tipBegin(game, false);
#endif
    blockPolledKeys = inputlateInFrame = false;
    CtrInput_stop();
    CtrInput_getCleanStats(&stats);
    if (game != nullptr) {
        logInfo(stopped, stats.core, (unsigned long) stats.samples, (unsigned long) stats.drains,
                (unsigned long) stats.retries, (unsigned long) stats.overruns,
                (unsigned long) stats.mainTakeovers, (unsigned long) stats.workerReturns,
                (unsigned long) stats.retryMisses, (unsigned long) stats.mainDrains,
                (double) stats.elapsedTicks / CPU_TICKS_PER_MSEC, (double) stats.maxGapTicks / CPU_TICKS_PER_MSEC);
    }
    game = nullptr;
    gameRenderer = nullptr;
}

CODE void __wrap_CtrBench_sessionStarted(const CtrBenchSession* session) {
    inputlateFinish();
    game = session->runner;
#ifdef CTRPORT_M0B
    keptKeys.on = false;
    keptKeys.count = keptKeys.merged = 0;
    CtrBattletouch_resetKeptInput();
#endif
    gameRenderer = session->renderer;
    previousKeys = 0;
    stats = (CtrInputStats) {0};
    menuOpen = menuWasOpen = benchWasActive = benchPaused = suppressHeld = false;
    if (!CtrInput_start(session->isNew3ds, &session->display.controls)) {
        logError(startFailed);
        abort();
    }
    __real_CtrBench_sessionStarted(session);
}

CODE void __wrap_CtrRenderer_beginFrame(Renderer* renderer) {
    if (renderer == gameRenderer && game != nullptr) {
        blockPolledKeys = false;
        inputlateInFrame = true;
        menuWasOpen = menuOpen;
        benchWasActive = CtrBench_pickerOpen() || CtrBench_running();
    }
    CTR_BEGINFRAME_AFTER_INPUTLATE(renderer);
    COMPOSE_PASS_BEGUN(); // after the frame wait: where a pass's time starts
}

CODE void __wrap_CtrRenderer_endFrame(Renderer* renderer) {
    if (renderer == gameRenderer) blockPolledKeys = inputlateInFrame = false;
    CTR_ENDFRAME_AFTER_INPUTLATE(renderer);
}

CODE u32 __wrap_hidKeysHeld(void) {
    u32 held = __real_hidKeysHeld();
    // main reads held outside the begin/end bracket after setupNotices, to
    // suppress the dismissing button. The sampler never calls this API.
    if (game != nullptr && !inputlateInFrame) suppressHeld = true;
    return held;
}

CODE CtrBenchFrame __wrap_CtrBench_beginFrameTimed(u32 down, double seconds) {
#ifdef CTRPORT_M0B
    if (!menuOpen && !benchPaused) CtrM0b_beforeInput(game);
#endif
#if defined(CTRPORT_M0B) && defined(CTR_HELD_SETTLE_INPUTLATE)
    // A held pass skips the test's frame start below, and with it savewarn's (CMakeLists.txt): the hand-back settle
    // a Split frame needs after the options menu or the warning gave the bottom screen back is asked here.
    // Asked on every held pass: it also takes a paused pass's time off the clock.
    if (COMPOSE_INPUT_KEPT() && !COMPOSE_HOLD_YIELDS(CtrBench_pickerOpen())) {
        bool CTR_HELD_SETTLE_INPUTLATE(void);
        bool settle = CTR_HELD_SETTLE_INPUTLATE();
        return COMPOSE_HELD_TICK() || settle || benchPaused ? BENCH_FRAME_PAUSE : BENCH_FRAME_RUN;
    }
#else
    if (COMPOSE_INPUT_KEPT() && !COMPOSE_HOLD_YIELDS(CtrBench_pickerOpen())) return COMPOSE_HELD_TICK() || benchPaused ? BENCH_FRAME_PAUSE : BENCH_FRAME_RUN;
#endif
    if (COMPOSE_MENU_FREEZE() && menuOpen) return benchPaused ? BENCH_FRAME_PAUSE : BENCH_FRAME_RUN; // a test's aid: its script waits out the menu
#ifdef CTRPORT_TITANDIAG_INPUTLATE_CHAIN
    CtrBenchFrame result = Titandiag_beginFrameTimed(down, seconds);
#else
    CtrBenchFrame result = __real_CtrBench_beginFrameTimed(down, seconds);
#endif
    benchPaused = result == BENCH_FRAME_PAUSE;
    return result;
}

// Screens remains at its original address; only its downstream call changes.
CODE void CTR_DISPLAY_INPUTLATE(Renderer* renderer, const CtrDisplaySettings* settings) {
    __real_CtrRenderer_setDisplay(renderer, settings);
    if (game == nullptr || renderer != gameRenderer || !inputlateInFrame) return;
    bool enabled = !menuOpen && !benchPaused && !menuWasOpen && !benchWasActive && !CtrBench_running() && !playback;
#ifdef CTRPORT_BENCH_HID
    // benchhid (lab builds, platform/3ds/diag/ctr_bench_hid.c): once a test's scene script presses SELECT, L, R or the
    // stylus, this take is the script's (its buttons and pen alone) under the same rules, the test's own aside.
    bool CtrBenchHid_ownsGame(void);
    void CtrBenchHid_gameInput(uint32_t* held, uint32_t* down);
    bool benchHid = CtrBenchHid_ownsGame();
    if (benchHid) enabled = !menuOpen && !benchPaused && !menuWasOpen && !playback;
#endif
#ifdef CTRPORT_M0B
    bool kept = COMPOSE_INPUT_KEPT(), paused = menuOpen || benchPaused;
    CtrBattletouch_beginKeptInput(kept || paused || keptKeys.on);
#endif
#ifdef ENABLE_WAD16
    // The previous page may publish during the sample or latch take, even before gameplay has delivered an edge.
    CtrBattletouch_tipBegin(game, enabled && !suppressHeld);
#endif
    uint32_t held = __real_hidKeysHeld(), down = hidKeysDown();
#ifdef CTRPORT_BENCH_HID
    if (benchHid) CtrBenchHid_gameInput(&held, &down);
#endif
#ifdef ENABLE_WAD16
    uint32_t physicalHeld = held, physicalDown = down;
    bool allowLatchedTap = true;
#endif
#ifdef CTRPORT_PLAY_TEST_BOOT
    bool CtrTourTrackpad_input(bool allowed, uint32_t* held, uint32_t* down);
    bool synthetic = CtrTourTrackpad_input(!menuWasOpen && !paused && !playback, &held, &down);
    enabled |= synthetic;
#ifdef ENABLE_WAD16
    allowLatchedTap = !synthetic;
#endif
#endif
    CtrInputEdges input = CtrInput_take(&settings->controls, held, down, enabled, suppressHeld, nullptr);
#ifdef ENABLE_WAD16
    CtrBattletouch_tipEnd(game, physicalHeld, physicalDown, allowLatchedTap);
#endif
    suppressHeld = false;
    blockPolledKeys = false;
#ifdef CTRPORT_M0B
    // Queue the physical edges and one-shot taps; resolve a defence jump's owned continuation at its Step.
    CtrBattletouch_keptInput(&keptKeys, kept, paused, previousKeys, &input);
#endif
    sendInput(game, input, &previousKeys);
    // From setDisplay to Runner_step/endFrame the only onKeyDown/Up calls
    // for this keyboard are main's inlined, frame-polled adapter. Replay
    // disarms this guard before processing its recording. Game events run
    // after Runner_step disarms it, including simulated keyboard events.
    blockPolledKeys = true;
}

CODE void __wrap_RunnerKeyboard_onKeyDown(RunnerKeyboardState* kb, int32_t key) {
    if (!blockPolledKeys || game == nullptr || kb != game->keyboard) __real_RunnerKeyboard_onKeyDown(kb, key);
}
CODE void __wrap_RunnerKeyboard_onKeyUp(RunnerKeyboardState* kb, int32_t key) {
    if (!blockPolledKeys || game == nullptr || kb != game->keyboard) __real_RunnerKeyboard_onKeyUp(kb, key);
}
CODE void __wrap_Runner_step(Runner* runner) {
    blockPolledKeys = false;
    CTR_STEP_AFTER_INPUTLATE(runner);
}
CODE InputRecording* __wrap_InputRecording_createPlayer(const char* path, const char* record) {
    InputRecording* result = __real_InputRecording_createPlayer(path, record);
    playback = result != nullptr && result->isPlayback && result->playbackFrameCount > 0 && !result->playbackEnded;
    return result;
}
CODE void __wrap_InputRecording_processFrame(InputRecording* recording, RunnerKeyboardState* kb, int frame) {
    COMPOSE_PLAYBACK_KEPT(frame);
    blockPolledKeys = false;
    __real_InputRecording_processFrame(recording, kb, frame);
    // Completion belongs to the recording object, which main keeps calling
    // even after its last frame. Live input resumes on the following step.
    playback = recording != nullptr && recording->isPlayback && !recording->playbackEnded;
}

CODE void CTR_MENUOPEN_INPUTLATE(CtrMenu* menu, PrintConsole* console, const CtrDisplaySettings* settings, CtrDisplayCaps caps) {
#ifdef ENABLE_WAD16
    CtrBattletouch_tipBegin(game, false);
#endif
    menuOpen = true;
    CtrMenu_open(menu, console, settings, caps);
}
CODE void CTR_MENUCLOSE_INPUTLATE(CtrMenu* menu) {
    menuOpen = false;
    suppressHeld = true;
    CtrMenu_close(menu);
}

CODE bool __wrap_CtrChapters_takeGameChange(CtrGameSession* session, Runner* runner) {
    inputlateFinish();
    return __real_CtrChapters_takeGameChange(session, runner);
}
CODE void CTR_WATCHDOGSTOP_INPUTLATE(void) {
    inputlateFinish();
    CTR_WATCHDOGSTOP_AFTER_INPUTLATE();
}
CODE const char* CTR_HBLDR_INPUTLATE(const char* path, const char* const* args, int count) {
    // Lab recovery cannot join a possibly faulted thread or wait for its lock.
    CtrInput_stopForTarget(path, args, count);
    return CTR_HBLDR_AFTER_INPUTLATE(path, args, count);
}

CODE void __wrap__exit(int status) {
    // Every exceptional leave reaches newlib _exit, including argcrash's
    // HBLDR early return. Stop before libctru unmaps threadCreate's heap stack.
    // Self/faulted joins are bounded; the dedicated sleep guard covers those.
    CtrInput_stop();
    CTR_EXIT_AFTER_INPUTLATE(status);
}

// Save warnings follow the same latch as gameplay input, including the EOF call after the last recorded Step.
bool CtrInputlate_replaying(void);
CODE bool CtrInputlate_replaying(void) { return playback; }
