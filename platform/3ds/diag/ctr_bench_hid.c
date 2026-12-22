// benchhid: a bench scene script's button and stylus words reach the console's own input reads.
// UNDERTALE lab builds only (CMakeLists.txt, "benchhid": no release source URL, and none of the builds whose own probes
// take one of these reads). The state machine and its rules are source/ctr_bench_hid.h's; this file is its link to
// libctru's reads and to the port's input code, every one beneath the existing wraps so each wrap sees what libctru
// would have reported:
// - the HID scan (hidScanInput, every caller's): the input epoch. Its own wrap, or in shots builds the continuation of
//   ctr_screens.c's (which reads hidKeysHeld after it, so it sees this epoch too);
// - hidKeysHeld under inputlate's wrap (its continuation), hidKeysUp under optmenu's (which folds SELECT's press into
//   its release and holds the menu back while L or R is held), hidKeysDown and hidTouchRead by their own wraps;
// - main.c's combo and Options decision (its lab-only call, main's own hidKeysUp read passed in): CtrBenchHid_mainCombo;
// - the game's input: inputlate's take asks CtrBenchHid_ownsGame and CtrBenchHid_gameInput, and the input latch's own
//   take (touchquiz's continuation, the innermost) is CtrBenchHid_take;
// - the game keyboard: bench_script.c's VK key calls and inputlate's delivery calls come here first (renamed), so the
//   two script sources make one key state (ctr_bench_hid.h, "One game keyboard");
// - the lab probes that once wrapped the scan or hidKeysDown themselves (one wrap per read, so no two of them could
//   share a build): each is called here in its own build (CMake defines BENCHHID_<its option>), after this epoch.
// Engine side: engine/src/bench_script.c's CtrBenchHid_scriptKey, _scriptEnded and _scriptAlive, under the same gate.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "ctr_bench_hid.h"
#include "ctr_benchmark.h"
#include "ctr_input_combo.h"
#include "ctr_input.h"
#include "log.h"
#include "runner_keyboard.h"

#ifdef CTRPORT_PLAYER_SHOTS
#define BENCHHID_SCAN CtrBenchHid_scanInput // shots builds wrap the scan (ctr_screens.c): theirs continues here
#else
#define BENCHHID_SCAN __wrap_hidScanInput
#endif

static CtrBenchHid hid;
static CtrBenchHidKeys hidKeys;

static const char hidArmed[] = "Bench: the scene script's buttons and stylus from this scan; the player's SELECT, L, R "
                               "and stylus are ignored until the scene ends (START still cancels)\n";
static const char hidHanded[] = "Bench: the scene script's HID input let go; the player's again\n";
static const char hidHuman[] = "Bench: START held: the scene script's HID input withheld while it is\n";
#ifdef CTRPORT_M0B
static const char hidFreeze[] = "Bench: HID input refused: compose_m0b_menutest stops the script under the menu, so a "
                                "scripted SELECT could never close it\n";
#endif
static const char hidIdle[] = "Bench: HID input refused: no test is running\n";
static const char hidOther[] = "Bench: HID input refused: another script holds it\n";
static const char hidStuck[] = "Bench: Options opened by the scene script's SELECT is still up after %d frames\n";
#ifdef BENCHHID_AUDIO_CAPTURE
static uint32_t hidProbeRefused;
static const char hidProbe[] = "Bench: menusound probe presses dropped while the scene script holds the HID reads (once "
                               "logged; they resume when it lets go)\n";
#endif

void __real_hidScanInput(void);
u32 __real_hidKeysHeld(void);
u32 __real_hidKeysDown(void);
u32 __real_hidKeysUp(void);
void __real_hidTouchRead(touchPosition* pos);
CtrInputEdges __real_CtrInput_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                                   CtrInputStats* stats);
#ifdef CTRPORT_M0B
bool CtrM0b_menuFreeze(void);
#endif
void CtrCap_menuScan(void);           // diag/ctr_audio_capture.c: menusound's probe, its frame
u32 CtrCap_menuKeys(void);            // and its presses

void BENCHHID_SCAN(void);
void BENCHHID_SCAN(void) {
    __real_hidScanInput();
    bool armed = hid.armed, human = hid.human;
    CtrBenchHid_scan(&hid, __real_hidKeysHeld(), CtrBench_running());
    if (hid.armed && !armed) logInfo(hidArmed);
    if (!hid.armed && armed) logInfo(hidHanded);
    if (hid.armed && hid.human && !human) logInfo(hidHuman);
#ifdef BENCHHID_AUDIO_CAPTURE
    CtrCap_menuScan();
#endif
}

u32 CtrBenchHid_keysHeld(void);
u32 CtrBenchHid_keysHeld(void) {
    return CtrBenchHid_held(&hid, __real_hidKeysHeld());
}

u32 __wrap_hidKeysDown(void);
u32 __wrap_hidKeysDown(void) {
    u32 down = CtrBenchHid_down(&hid, __real_hidKeysDown());
#ifdef BENCHHID_AUDIO_CAPTURE
    uint32_t refused = hidProbeRefused;
    down |= CtrBenchHid_probe(&hid, CtrCap_menuKeys(), &hidProbeRefused);
    if (refused == 0 && hidProbeRefused != 0) logWarn(hidProbe);
#endif
    return down;
}

u32 CtrBenchHid_keysUp(void);
u32 CtrBenchHid_keysUp(void) {
    return CtrBenchHid_up(&hid, __real_hidKeysUp());
}

void __wrap_hidTouchRead(touchPosition* pos);
void __wrap_hidTouchRead(touchPosition* pos) {
    int16_t x = 0, y = 0;
    if (!CtrBenchHid_touch(&hid, &x, &y)) {
        __real_hidTouchRead(pos);
        return;
    }
    pos->px = (u16) x;
    pos->py = (u16) y;
}

// main.c's frame combo and Options decision (its lab-only call; the lines it replaces there, unchanged, then the
// script's admission). up is main's own hidKeysUp call, so every retarget of that call still applies.
CtrInputComboAction CtrBenchHid_mainCombo(CtrInputCombo* state, u32 held, u32 down, u32 up, bool menuOpen);
CtrInputComboAction CtrBenchHid_mainCombo(CtrInputCombo* state, u32 held, u32 down, u32 up, bool menuOpen) {
    bool picker = CtrBench_pickerOpen();
    bool benchActive = picker || CtrBench_running();
    CtrInputComboAction combo = CtrInputCombo_step(state, held, down, up);
    if (benchActive || menuOpen) state->selectAlone = false;
    bool admit = CtrBenchHid_admit(&hid, menuOpen, combo.menu, picker);
    combo.menu = (!menuOpen && !benchActive && combo.menu) || admit;
    return combo;
}

bool CtrBenchHid_ownsGame(void);
bool CtrBenchHid_ownsGame(void) {
    return CtrBenchHid_owns(&hid);
}

void CtrBenchHid_gameInput(uint32_t* held, uint32_t* down);
void CtrBenchHid_gameInput(uint32_t* held, uint32_t* down) {
    CtrBenchHid_game(&hid, held, down);
}

CtrInputEdges CtrBenchHid_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                               CtrInputStats* stats);
CtrInputEdges CtrBenchHid_take(const CtrInputMap* map, uint32_t held, uint32_t down, bool enabled, bool suppressHeld,
                               CtrInputStats* stats) {
    if (!CtrBenchHid_owns(&hid)) {
        CtrBenchHid_takeOff(&hid);
        return __real_CtrInput_take(map, held, down, enabled, suppressHeld, stats);
    }
    // The player's pad: its latch keeps draining the HID ring with its take off, so it delivers nothing now and the
    // test's end re-arms it the usual way (keys held then wait for their release).
    __real_CtrInput_take(map, held, down, false, suppressHeld, stats);
    return CtrBenchHid_takeScript(&hid, map, held, down, enabled, suppressHeld);
}

// The game keyboard's two script sources (CMake renames the calls): one key state between them.
void CtrBenchHid_vkKeyDown(RunnerKeyboardState* kb, int32_t key);
void CtrBenchHid_vkKeyDown(RunnerKeyboardState* kb, int32_t key) {
    if (CtrBenchHid_keyEdge(&hidKeys, kb, CTR_BENCH_HID_VK, key, true)) RunnerKeyboard_onKeyDown(kb, key);
}
void CtrBenchHid_vkKeyUp(RunnerKeyboardState* kb, int32_t key);
void CtrBenchHid_vkKeyUp(RunnerKeyboardState* kb, int32_t key) {
    if (CtrBenchHid_keyEdge(&hidKeys, kb, CTR_BENCH_HID_VK, key, false)) RunnerKeyboard_onKeyUp(kb, key);
}
void CtrBenchHid_padKeyDown(RunnerKeyboardState* kb, int32_t key);
void CtrBenchHid_padKeyDown(RunnerKeyboardState* kb, int32_t key) {
    if (CtrBenchHid_keyEdge(&hidKeys, kb, CTR_BENCH_HID_PAD, key, true)) RunnerKeyboard_onKeyDown(kb, key);
}
void CtrBenchHid_padKeyUp(RunnerKeyboardState* kb, int32_t key);
void CtrBenchHid_padKeyUp(RunnerKeyboardState* kb, int32_t key) {
    if (CtrBenchHid_keyEdge(&hidKeys, kb, CTR_BENCH_HID_PAD, key, false)) RunnerKeyboard_onKeyUp(kb, key);
}

bool CtrBenchHid_scriptKey(const void* script, uint32_t button, int32_t x, int32_t y, bool down);
bool CtrBenchHid_scriptKey(const void* script, uint32_t button, int32_t x, int32_t y, bool down) {
    bool running = CtrBench_running();
    if (down && !running) {
        logWarn(hidIdle);
        return false;
    }
#ifdef CTRPORT_M0B
    if (down && CtrM0b_menuFreeze()) {
        logWarn(hidFreeze);
        return false;
    }
#endif
    bool ok = CtrBenchHid_key(&hid, script, button, x, y, down, running);
    if (!ok && down && running && hid.owner != NULL && hid.owner != script) logWarn(hidOther);
    return ok;
}

void CtrBenchHid_scriptEnded(const void* script);
void CtrBenchHid_scriptEnded(const void* script) {
    CtrBenchHid_ended(&hid, script);
}

bool CtrBenchHid_scriptAlive(const void* script);
bool CtrBenchHid_scriptAlive(const void* script) {
    if (CtrBenchHid_alive(&hid, script)) return true;
    logWarn(hidStuck, CTR_BENCH_HID_MENU_LIMIT);
    return false;
}
