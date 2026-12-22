// In both games the game's clock
// (current_time, get_timer, delta_time) runs only while the game runs.
//
// On the desktop the runner steps every frame it is up, and current_time and get_timer are the time since the game
// started. On the 3DS the game also sits through frames it doesn't step (the options menu, a paused test's screens,
// the save-failure warning) and through time it is not running at all (the HOME Menu, sleep, a library applet such as
// the keyboard). Before, all of that counted on current_time and get_timer: the first Step after the options menu saw
// them jump on by the time the menu was up. delta_time (main.c measures it from the last frame start, paused or not)
// was about one frame after frames not stepped, but took the whole time away after the HOME Menu or sleep, and was 0
// after a pause under the state hash's virtual clock (no time passes while paused). Only the save-failure warning's
// own frames were taken off current_time (z_savewarn.c, until this unit).
//
// Now the game's clock is main's clock (nowNanos, monotonic) less the time left out, and this file is the one place
// that leaves time out:
// - Frames main didn't step: from the frame start of the first (main's input scan, before the menu or anything else
//   takes over and does its opening work) to the last moment before the game steps again (the next Step's frame start
//   here, after the menu's closing work). It is seen as the runner's frame count not having moved. Whatever paused the
//   game (the menu, a test, the warning) is not asked. The last Step's offset (its frame start to this point) is
//   given back, so the game's clock from that Step to the next is main's one frame, as if nothing had been in between.
// - Every stretch the app was suspended or asleep, from APT's own hooks (suspend to restore, sleep to wakeup): libctru
//   calls them on the main thread, inside aptMainLoop for the HOME Menu and sleep and inside the applet's launch for
//   a library applet. The time is taken off as the hook returns, so a Step that called the keyboard already reads
//   the clock without it.
// Both move the runner's gameStartTime (what current_time and get_timer subtract) on by the time left out.
// delta_time: a Step after time was left out, and the Step after that one, get the game's clock between their frame
// starts (the first: the frame before the stretch, one frame; the second: a frame less any closing work). Every other
// Step keeps main's measurement untouched, so a run that leaves nothing out is as before to the bit.
// current_hour, current_day and the other date builtins stay the wall clock, as on the desktop.
//
// No cap: the time left out is measured, not guessed. Each stretch is logged once it is over: the frames not stepped,
// the time away and the first resumed delta_time; a stretch away also with osGetTime's count beside the system tick's
// (whether the tick runs in sleep). Whole nanoseconds and milliseconds, so no floating point formatting here.
// Not left out: a setup notice's time (main.c already keeps it off delta_time; on current_time as before), a test's
// fake video suspend, Rosalina's menu (it freezes the app without APT).
//
// Every existing function keeps its code; only call targets change (CMakeLists.txt's renames): main.c's input scan and
// its call of the test's frame start come here first, and z_argcrash.c's call of the real CtrWatchdog_watch gives the
// runner here first. Keep per-frame code out of cold text and minimize late-text growth:
// what runs every frame (the input scan's mark and the common frame start: the last frame stepped, nothing left out
// or pending) is late text (.text_gameclock, appended), no logging, no division, no call but nowNanos and the calls
// main made; everything else (a stretch, the time away, APT's hook, the runner's hand-on, the log lines) is cold text
// (.text.cold.gameclock, .rodata.cold.gameclock: late_reserve.ld's shared .text.cold page after the late reserve).
// The state is carved from z_sdmigrate.c's placeholder (SM_CARVE_GAMECLOCK), so no late static moves.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "ctr_benchmark.h"
#include "gettime.h"
#include "log.h"
#include "runner.h"

#define GC_CODE __attribute__((noinline, section(".text_gameclock")))
#define GC_COLD __attribute__((noinline, section(".text.cold.gameclock")))
#define GC_RO __attribute__((section(".rodata.cold.gameclock"), aligned(4)))
#define GC_BSS __attribute__((used, section(".bss_gameclock_late,\"aw\",%nobits @"), aligned(4)))

// 4-aligned, so the carve needs no pad after the tenant before it (GCC reads these as two words).
typedef uint64_t GcU64 __attribute__((aligned(4)));

typedef struct {
    GcU64 scanAt;      // nowNanos at main's input scan: the frame start, before the menu or a test takes over
    GcU64 mark;        // where a stretch begun by the last frame starts: its input scan plus the last Step's offset (its
                       // frame start here, if it was itself in a stretch)
    GcU64 nextLead;    // the last frame's offset (its input scan to its frame start here), the base's if it stepped
    GcU64 cand;        // the game's clock at the last frame's start (the frame start a Step's delta_time counts from)
    GcU64 prevStep;    // the same for the last frame that stepped
    GcU64 lead;        // the last stepped frame's lead: its input scan to its frame start here (ns)
    GcU64 awayAt;      // nowNanos as the app went away (suspended or asleep), while away
    GcU64 awayNs;      // time away since the last frame start (already off the clock)
    GcU64 runPausedNs; // the current stretch left out: its frames not stepped (ns)
    GcU64 runAwayNs;   // and its time away (ns)
    Runner* runner;    // the game's (main's CtrWatchdog_watch), nullptr between games
    aptHookCookie cookie;
    int32_t frameCount; // the runner's frame count at the last frame start
    uint32_t runFrames; // frames not stepped in the current stretch
    uint32_t awayRtc;   // osGetTime as the app went away (ms, low word)
    uint8_t away;       // suspended (bit 0) and asleep (bit 1)
    uint8_t started;    // a frame start has been seen for this runner
    uint8_t paused;     // the last frame start was in a stretch of frames not stepped
    uint8_t fast;       // the next frame start may take the common path: started, the last frame stepped (not in a
                        // stretch), nothing away since and nothing to log
} GcState;
GcState CtrGameclock_state GC_BSS;
#define gc CtrGameclock_state
_Static_assert(sizeof(GcState) == 112 || sizeof(void*) != 4, "gameclock's state is z_sdmigrate.c's SM_CARVE_GAMECLOCK (112 B)");

void __real_CtrWatchdog_watch(Runner* runner);
void CtrGameclock_watch(Runner* runner);
void CtrGameclock_onApt(APT_HookType hook, void* param);
void CtrGameclock_scanInput(void);
CtrBenchFrame CtrGameclock_beginFrameTimed(u32 down, double seconds);

static const char gcRunText[] GC_RO = "Game clock: %lu frames not stepped (%llu ns), %llu ns away; delta_time %llu ns\n";
static const char gcAwayText[] GC_RO = "Game clock: away %llu ns by the tick, %lu ms by osGetTime\n";

// APT's hook (main thread): the time away is off the clock as the app comes back. A sleep inside a suspension (or the
// other way round) is one stretch, from the first going away to the last coming back.
GC_COLD void CtrGameclock_onApt(APT_HookType hook, void* param) {
    (void) param;
    if (hook > APTHOOK_ONWAKEUP) return;
    bool leaving = (hook & 1) == 0;                     // APTHOOK_ONSUSPEND, APTHOOK_ONSLEEP
    uint8_t bit = hook < APTHOOK_ONSLEEP ? 1u : 2u;     // suspend and restore; sleep and wakeup
    if (leaving) {
        if (gc.away == 0) {
            gc.awayAt = nowNanos();
            gc.awayRtc = (uint32_t) osGetTime();
        }
        gc.away |= bit;
        return;
    }
    if ((gc.away & bit) == 0) return; // a return whose leaving came before the hook was in
    gc.away &= (uint8_t) ~bit;
    if (gc.away != 0) return;
    uint64_t ns = nowNanos() - gc.awayAt;
    gc.awayNs += ns;
    gc.fast = 0;
    if (gc.runner != nullptr) gc.runner->gameStartTime += ns;
    logInfo(gcAwayText, (unsigned long long) ns, (unsigned long) ((uint32_t) osGetTime() - gc.awayRtc));
}

// z_argcrash.c's call of the real CtrWatchdog_watch: main's runner, or none (between games, and at a crash).
GC_COLD void CtrGameclock_watch(Runner* runner) {
    if (runner != nullptr && gc.cookie.callback == nullptr) aptHook(&gc.cookie, CtrGameclock_onApt, nullptr);
    gc.runner = runner;
    gc.started = 0;
    gc.paused = 0;
    gc.fast = 0;
    gc.awayNs = gc.runPausedNs = gc.runAwayNs = 0;
    gc.runFrames = 0;
    __real_CtrWatchdog_watch(runner);
}

// main.c's input scan, right after its frame start (and in its notice and error screens, which only move the mark).
GC_CODE void CtrGameclock_scanInput(void) {
    gc.scanAt = nowNanos();
    hidScanInput();
}

// The frame start here, any frame but the common one: after main's input scan and its menu work, before the frame's
// Step (if it has one).
static GC_COLD void gcFrameStart(Runner* runner, uint64_t now) {
    uint64_t scan = gc.scanAt;
    if (!gc.started) {
        // The runner's first frame start: time away before it is already off its clock, and there is no Step yet.
        gc.started = 1;
        gc.awayNs = 0;
        gc.lead = gc.nextLead = 0;
        gc.cand = gc.prevStep = now - runner->gameStartTime;
        gc.mark = now;
        gc.frameCount = runner->frameCount;
        gc.fast = 1;
        return;
    }
    bool wasPaused = gc.paused;
    if (runner->frameCount != gc.frameCount) {
        // The last frame stepped: a stretch left out before it is over, and that frame is the base.
        if (gc.runFrames != 0 || gc.runAwayNs != 0) {
            logInfo(gcRunText, (unsigned long) gc.runFrames, (unsigned long long) gc.runPausedNs,
                    (unsigned long long) gc.runAwayNs, (unsigned long long) (gc.cand - gc.prevStep));
            gc.runFrames = 0;
            gc.runPausedNs = gc.runAwayNs = 0;
        }
        gc.prevStep = gc.cand;
        if (!wasPaused) gc.lead = gc.nextLead;
        gc.paused = 0;
    } else {
        // The last frame didn't step. The first of a stretch: from its input scan (before the menu's opening work),
        // less the last Step's lead; then from frame start to frame start (the mark). Time away is already off.
        int64_t off = (int64_t) (now - gc.mark - gc.awayNs);
        if (off < 0) off = 0;
        runner->gameStartTime += off;
        gc.runFrames++;
        gc.runPausedNs += off;
        gc.paused = 1;
    }
    bool away = gc.awayNs != 0;
    gc.runAwayNs += gc.awayNs;
    gc.awayNs = 0;
    // The game's frame start: its input scan, or during a stretch the current time minus the last Step's offset.
    uint64_t start = gc.paused ? now - gc.lead : scan;
    uint64_t clock = start - runner->gameStartTime;
    if (gc.paused || wasPaused || away) runner->deltaTime = (GMLReal) ((double) (clock - gc.prevStep) / 1000.0);
    gc.cand = clock;
    gc.nextLead = now - scan;
    gc.mark = gc.paused ? now : scan + gc.lead;
    gc.frameCount = runner->frameCount;
    gc.fast = !gc.paused && !away;
}

// main.c's call of the test's frame start (every frame, paused or not, after deltaTime is measured): the test still
// gets main's measurement. The common frame (the last one stepped, nothing left out, away or to log) is gcFrameStart's
// stepped branch with nothing to log and delta_time untouched, done here; any other goes to gcFrameStart.
GC_CODE CtrBenchFrame CtrGameclock_beginFrameTimed(u32 down, double seconds) {
    Runner* runner = gc.runner;
    if (runner != nullptr) {
        uint64_t now = nowNanos();
        if (gc.fast && runner->frameCount != gc.frameCount) {
            uint64_t scan = gc.scanAt;
            gc.prevStep = gc.cand;
            gc.lead = gc.nextLead;
            gc.cand = scan - runner->gameStartTime;
            gc.nextLead = now - scan;
            gc.mark = scan + gc.lead;
            gc.frameCount = runner->frameCount;
        } else {
            gcFrameStart(runner, now);
        }
    }
    return CtrBench_beginFrameTimed(down, seconds);
}
