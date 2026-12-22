#include "ctr_frame_pacer.h"
#include "ctr_fpsbox.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <3ds.h>
#include <citro3d.h>

#include "common.h"
#include "ctr_gpu_queue.h"

#include "log.h"
#ifdef CTRPORT_FALLSCAN
#include "ctr_fallback.h"
#define NOTE_LEAD_ARRIVAL(published, history) \
    if ((published) == 3 && (history) != 3) CtrFallback_note(CTR_FALLBACK_LEAD_ARRIVAL);
#else
#define NOTE_LEAD_ARRIVAL(published, history)
#endif
#ifdef CTRPORT_BENCH_HELD
#define CTR_MOVEHOLD_SWAP_TARGET "CtrBenchHeld_swap"
#else
#define CTR_MOVEHOLD_SWAP_TARGET "CtrMovehold_swapBody"
#endif
// citro3d flips a screen from its GX queue's finish callback, on libctru's GSP
// event thread, and GSP shows the new buffer on the next vblank. That call is
// wrapped (-Wl,--wrap=gfxScreenSwapBuffers, see CMakeLists.txt) so a frame the
// GPU finished early is held until the last vblank of its slot has gone by.
//
// The vblank count is citro3d's frame counter, which counts every vblank while
// citro3d's frame rate stays at 60; C3D_FrameSync is never used.
//
// The GPU only starts a frame once the main thread has stepped and drawn it,
// and it runs that frame while the main thread steps and draws the next
// (ctr_gpu_queue.h), so a frame takes the longer of the two rather than
// both; the main thread waits for the GPU before handing it the next frame.
// It doesn't wait for that frame's flips: the next frame's draws start at
// once, and only its screen transfers wait in the GPU's queue until the
// flips have been shown (and let go here, see CtrPacer_screenReady). Held
// flips are let go from the game screen's vblank callback (pacebot, end).
// A frame is still shown after its CPU and GPU time together, though.
// Low input delay is invariant. A missed deadline
// drops or extends that picture; it never arms an extra vblank for later
// pictures. Ordinary slots may realign after an actual late flip. Explicit
// frame-skip and Auto display-rate choices keep their existing schedules.










void __real_gfxScreenSwapBuffers(gfxScreen_t screen, bool hasStereo);
void __wrap_gfxScreenSwapBuffers(gfxScreen_t screen, bool hasStereo);

typedef struct {
    uint32_t frames;
    // Top screen flips by how many vblanks the previous one stayed up: 1, 2, 3, 4 or more.
    uint32_t shown[4];
    // Flips that replaced one GSP hadn't shown yet.
    uint32_t dropped;
    // Flips held for the last vblank of their slot.
    uint32_t held;
    // Slots the main thread reached after their first vblank had begun, and the furthest behind one was.
    uint32_t late;
    uint32_t worstLate;
    // Slots moved to the vblank the last frame showed on, which the GPU finished too late for its own.
    uint32_t shifted;
    // Retired adaptive-delay counter: retained for layout/log schema, always zero.
    uint32_t delayed;
    // Late frames that went unshown so the next could catch up.
    uint32_t skipped;
    // The main thread's time from a slot's start to waiting for the next.
    uint64_t busyTicks, busyMaxTicks;
    // From a slot's start to the GPU finishing that frame.
    uint64_t doneTicks, doneMaxTicks;
    uint32_t doneCount;
    // C3D_FrameEnd, which also flushes the CPU's data cache.
    uint64_t endTicks, endMaxTicks;
    // The main thread waiting for the GPU to finish the frame before.
    uint64_t gpuWaitTicks, gpuWaitMaxTicks;
    float gpuMs, gpuMaxMs;
    // Top screen flips by how many vblanks the previous one stayed up (CtrFlipStats).
    CtrFlipStats flips;
} PaceStats;

static struct {
    bool ready;
    bool aptHookRegistered;
    LightLock lock;
    float vblanksPerFrame;
    float carry;
    bool started;
    // The main thread reached this slot a whole vblank or more after it
    // began: a slow frame (loading a room, say), not one a little long.
    bool slotLate;
    uint32_t slotStart;
    uint32_t slotLength;
    uint64_t slotTick;
    // Late frames keep to the schedule rather than starting it over.
    bool catchUp;
    // This frame goes unshown, and how many before it in a row did too.
    bool skipping;
    int32_t skipsInRow;
    // Frames to go before skipping is tried again, after a skipped frame took
    // a whole slot anyway.
    uint32_t skipBlocked;
    // Set from the frame handed to the GPU last.
    bool holding;
    uint32_t holdUntil;
    uint64_t frameSlotTick;
    bool doneRecorded;
    bool heldTop, heldTopStereo, heldBottom;
    uint32_t lastShown;
    bool lastShownValid, adoptOut, adoptValid, adoptLevelMode; uint8_t adoptLevel, adoptScreen, adoptBlack;
    uint64_t endTick;
    // pacestress.txt: the most milliseconds the main thread is held up before
    // each frame's end (at random), and the generator's state.
    uint32_t stressMaxMs;
    uint32_t stressSeed;
    // Retired adaptive-delay storage, kept for layout/log compatibility: delay is initialized/reset to zero and never
    // becomes nonzero. countedShown, in the retired inTimeRun's place: the vblank the last counted present was shown on.
    uint32_t delay;
    uint32_t countedShown;
    // Frames begun so far; a retired field; and whether this step's frame is of its level's cadence (CtrPacer_frameBegun).
    uint32_t frameIndex;
    uint32_t lateFrame;
    bool stepInBeat;
    // The vblank the last frame handed to the GPU is shown on without the
    // delay, and the vblank count when the GPU finished it.
    uint32_t frameDue;
    uint32_t doneVblank;
    bool doneValid;
    // Fixed 2:1 overlap (CtrPacer_setHalfRateOverlap), and whether a frame went unshown by CtrPacer_skipSlot since the
    // last shown frame.
    bool overlap;
    bool halfSkipped;
    // Auto's levels (CtrPacer_setLevelMode): on, picking the level itself, the level, and the steps since it began.
    bool levelMode, levelAuto;
    int32_t level;
    uint32_t phase;
    // Whether the step under way and the one before it are shown.
    bool stepShown, prevShown;
    bool stepValid;
    // The vblank the last shown frame was due on (without the delay); one still to be checked for lateness.
    uint32_t displayDue;
    bool displayDueValid;
    bool checkPending;
    uint32_t checkDue;
    // The level the frame handed to the GPU last was shown at (for its flip).
    int32_t flipLevel;
    // CtrGpu_waitTotalTicks at the step's start.
    uint64_t waitTotalAt;
    // Costs by kind ([0] shown, [1] unshown), averaged: the main thread's time less its GPU waits, and the GPU's.
    float cpuMs[2], gpuMs[2];
    uint32_t cpuSamples[2], gpuSamples[2];
    // The last steps' busy times (ms), for misses.
    float window[12];
    uint32_t windowCount, windowPos;
    // Steps to go before deciding again (a new room), steps in a row with room to go up, steps before looking down
    // again after nothing helped, all steps, and the step the level was entered on (and whether upward).
    uint32_t settle, upRun, holdOff, steps, enteredStep;
    bool enteredUp;
    // Steps of headroom needed before going up to each level again (after hunting), and steps without hunting.
    uint32_t backoff[CTR_LEVEL_COUNT];
    uint32_t calm;
    CtrLevelTotals levelTotals;
    // pacestress.txt "cpu" and "cpuskip" (ms).
    float stressCpuMs[2];
    PaceStats stats;
    // The flips since CtrPacer_init (CtrPacer_getFlipTotals).
    CtrFlipStats flipTotals;
#if defined(CTRPORT_FRAMETRACE) || defined(CTRPORT_FIGHTGAL)
    // Trace readers compare successive totals, not the counts in each [pace] report.
    uint32_t loggedShifts;
#endif
} pace;

// Adaptive late-flip trigger and recovery thresholds retired. No cushion.

// Held counts ([pace]'s, the flip totals and their readers): UNDERTALE Old counts the vblank GSP took each present on
// (CtrFramelead_presented, this file's end); elsewhere the prediction. Scheduling reads lastShown (now + 1) everywhere.
#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__)
void CtrFramelead_presented(int screen);
#define PACER_ADOPTS 1
#define PACER_PRESENTED(screen) CtrFramelead_presented(screen)
#ifdef CTRPORT_HELDSLOW
void CtrFramelead_replaced(int screen);
#define PACER_REPLACED(screen) CtrFramelead_replaced(screen)
#else
#define PACER_REPLACED(screen) ((void)(screen))
#endif
// countedShown is the reporting endpoint; lastShown is only the scheduling endpoint.
#define PACER_RATE_RESET(p) ((void)0)
#else
#define PACER_ADOPTS 0
#define PACER_PRESENTED(screen) ((void) (screen))
#define PACER_REPLACED(screen) ((void)(screen))
// No adoption callback on these targets.
#define PACER_RATE_RESET(p) ((p).countedShown = 0)
#endif
// utfade's door black (CtrPacer_utfadeBlack, below; UNDERTALE): the game screen's spare page, filled black, held
// for its own vblank (due) apart from the frames' hold (holding, holdUntil, heldTop/heldBottom), from the room change
// until the room's entry is done (z_utfade.c's CtrUtfade_roomEntered, after the entry prefetch). arming: its swap is
// on its way through the frames' swap (CtrScreens_pacerSwap takes it); held: not yet given to GSP. Under the lock.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#define FADEFIX_COVER 1
static struct {
    bool arming, held;
    uint8_t screen;
    uint32_t due;
} fadefixCover;
static void fadefixCoverDue(uint32_t now);
#endif
// The scanout observer does not feed the scheduler. All state but the idle fast-path bit is under pace.lock.
// On Old the new-room mark rides the queued present until adoption. Elsewhere we use the predicted
// endpoint from flipTotals. The outgoing cover is cancelled before the new room can submit a frame.
// A flip belongs to the span by the vblank its picture went up on, after the change frame's slot edge (spanEdge),
// not by when it was counted: Old counts at adoption, and framelead starts a frame before its slot's vblank.
static struct {
    CtrBenchFlip recent[CTR_BENCH_FLIPS];
    CtrFlipStats start;
    uint32_t loadFrame, adoptRoom, spanEdge;
#if !PACER_ADOPTS
    uint32_t predictedSerial, predictedSum;
#endif
    bool active, changedThisFrame, roomPresent;
} benchScan __attribute__((section(".bss.benchshown_late")));

static __attribute__((noinline)) void benchFlipEnded(uint32_t vblanks, uint32_t arrivingLoad) {
    bool arrival = arrivingLoad != 0 && arrivingLoad == benchScan.loadFrame;
    if (vblanks != 0) {
        uint32_t serial = pace.flipTotals.flips;
#if PACER_ADOPTS
        uint32_t edge = pace.countedShown; // the adopted edge flAdopted just counted
#else
        uint32_t edge = pace.lastShown; // the predicted edge of the swap just counted
#endif
        bool inSpan = arrival || 0 < (int32_t) (edge - benchScan.spanEdge);
        uint32_t load = inSpan ? benchScan.loadFrame : 0;
        benchScan.recent[serial % CTR_BENCH_FLIPS] = (CtrBenchFlip){serial, vblanks, load, edge, arrival};
    }
    if (arrival) benchScan.loadFrame = 0;
}

static inline uint32_t benchTakeRoomPresent(void) {
    if (!benchScan.roomPresent) return 0;
    benchScan.roomPresent = false;
    return benchScan.loadFrame;
}

#if PACER_ADOPTS
static void benchCatchAdoption(void);
#endif

void CtrPacer_benchFrameStart(bool active) {
    if (!pace.ready || (!active && !__atomic_load_n(&benchScan.active, __ATOMIC_RELAXED))) return;
    LightLock_Lock(&pace.lock);
    if (active) {
#if PACER_ADOPTS
        if (benchScan.active) benchCatchAdoption();
#else
        if (!benchScan.active) {
            benchScan.predictedSerial = pace.flipTotals.flips;
            benchScan.predictedSum = (uint32_t) pace.flipTotals.sum;
        }
#endif
        benchScan.start = pace.flipTotals;
        benchScan.changedThisFrame = false;
    } else {
        benchScan.loadFrame = 0;
        benchScan.adoptRoom = 0;
        benchScan.roomPresent = false;
    }
    __atomic_store_n(&benchScan.active, active, __ATOMIC_RELAXED);
    LightLock_Unlock(&pace.lock);
}

void CtrPacer_benchRoomChange(uint32_t frame) {
    LightLock_Lock(&pace.lock);
    if (benchScan.loadFrame == 0) {
        // The room request arrives after Step. Retrospectively mark only flips since this frame's snapshot whose
        // picture went up after this frame's slot edge; benchshownRead never consumes them before the next frame start.
        benchScan.spanEdge = pace.slotStart;
        uint32_t serial = pace.flipTotals.flips;
        for (uint32_t n = 0; n < CTR_BENCH_FLIPS && serial != benchScan.start.flips; n++, serial--) {
            CtrBenchFlip* flip = &benchScan.recent[serial % CTR_BENCH_FLIPS];
            if (flip->serial == serial && flip->loadFrame == 0 && 0 < (int32_t) (flip->edge - benchScan.spanEdge))
                flip->loadFrame = frame;
        }
    }
    benchScan.loadFrame = frame;
    benchScan.changedThisFrame = true;
    benchScan.roomPresent = false;
    LightLock_Unlock(&pace.lock);
}

void CtrPacer_readBenchFlips(CtrBenchFlipRead* out) {
    LightLock_Lock(&pace.lock);
    out->totals = benchScan.start;
    memcpy(out->recent, benchScan.recent, sizeof(out->recent));
    LightLock_Unlock(&pace.lock);
}

#if !PACER_ADOPTS
// A screen handover accounts for the outgoing page inside the wrapped swap. Read after it, when both the
// ordinary and handover paths have committed their counts. This wrapper runs only for accepted game swaps.
static __attribute__((noinline)) void benchPredictedSwap(gfxScreen_t screen, bool stereo) {
    __real_gfxScreenSwapBuffers(screen, stereo);
    uint32_t serial = pace.flipTotals.flips, sum = (uint32_t) pace.flipTotals.sum;
    benchFlipEnded(serial != benchScan.predictedSerial ? sum - benchScan.predictedSum : 0, benchTakeRoomPresent());
    benchScan.predictedSerial = serial;
    benchScan.predictedSum = sum;
}
#endif

static inline uint32_t vblankCount(void) {
    return C3D_FrameCounter(0);
}

static inline uint64_t maxU64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

static void countFlip(CtrFlipStats* f, uint32_t vblanks) {
    f->count[vblanks > CTR_FLIP_BUCKETS ? CTR_FLIP_BUCKETS - 1 : vblanks - 1]++;
    f->flips++;
    f->sum += vblanks;
    f->sumSq += (uint64_t) vblanks * vblanks;
}

// Called with the lock held.
static void flip(gfxScreen_t screen, bool hasStereo, uint32_t now) {
    if (screen == GFX_TOP) {
        if (gspIsPresentPending(GFX_TOP)) {
            pace.stats.dropped++;
            PACER_REPLACED(GFX_TOP);
        } else {
            uint32_t shownAt = now + 1;
            if (!PACER_ADOPTS && pace.lastShownValid) {
                uint32_t vblanks = shownAt - pace.lastShown;
                if (vblanks > 0) {
                    pace.stats.shown[vblanks >= 4 ? 3 : vblanks - 1]++;
                    countFlip(&pace.stats.flips, vblanks);
                    countFlip(&pace.flipTotals, vblanks);
                    if (pace.levelMode) {
                        countFlip(&pace.levelTotals.flips[pace.flipLevel], vblanks);
                        if (vblanks > pace.levelTotals.maxVblanks[pace.flipLevel]) pace.levelTotals.maxVblanks[pace.flipLevel] = vblanks;
                    }
                }
            }
            PACER_PRESENTED(GFX_TOP); pace.lastShown = shownAt;
            pace.lastShownValid = true;
#if !PACER_ADOPTS
            if (__builtin_expect(benchScan.active, false)) {
                benchPredictedSwap(screen, hasStereo);
                return;
            }
#endif
        }
    }
    __real_gfxScreenSwapBuffers(screen, hasStereo);
}

// Called with the lock held. Flips what was held once its vblank has gone by, or now if forced.
static void releaseHeld(uint32_t now, bool force) {
    if (!pace.holding || (!force && 0 > (int32_t) (now - pace.holdUntil))) return;
    pace.holding = false;
    if (pace.heldTop) flip(GFX_TOP, pace.heldTopStereo, now);
    if (pace.heldBottom) flip(GFX_BOTTOM, false, now);
    pace.heldTop = pace.heldBottom = false;
}

// Paints the interface over the page (ctr_argui.c), then CtrScreens_pacerSwap (at the end of this file) counts the
// game screen's flips.
void CtrArgui_pacerSwap(gfxScreen_t screen, bool hasStereo);
void __wrap_gfxScreenSwapBuffers(gfxScreen_t screen, bool hasStereo) {
    CtrArgui_pacerSwap(screen, hasStereo);
}

// Runs before the renderer's and citro3d's hooks (hooks run newest first),
// so nothing is held while the HOME Menu captures the screens. The frame on
// the GPU is then finished here, its held-back transfers let through by the
// next vblanks: citro3d's own hook turns the vblank callbacks off while the
// app is suspended, and the GPU is handed over after the hooks.
static void onAptEvent(APT_HookType hook, void* param) {
    (void) param;
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP) {
        LightLock_Lock(&pace.lock);
        releaseHeld(vblankCount(), true);
        // The interrupted counting epoch cannot prove the first new-room present. Leave later holds visible.
        benchScan.loadFrame = 0;
        pace.lastShownValid = false;
        if (PACER_ADOPTS) { __atomic_store_n(&pace.adoptOut, false, __ATOMIC_RELAXED); pace.adoptValid = false; }
        LightLock_Unlock(&pace.lock);
        CtrGpu_waitIdle(); CTR_PP_LIFECYCLE(); // presentpub: the spare given back before the renderer's restore
        if (PACER_ADOPTS) {
            LightLock_Lock(&pace.lock);
            __atomic_store_n(&pace.adoptOut, false, __ATOMIC_RELAXED);
            pace.adoptValid = false;
            LightLock_Unlock(&pace.lock);
        }
    }
}

void CtrPacer_onVBlank(void) {
    if (!pace.ready) return;
    LightLock_Lock(&pace.lock);
    uint32_t now = vblankCount();
    releaseHeld(now, false);
#ifdef FADEFIX_COVER
    // A room entry finishing at this edge must not cancel the cover between the two releases.
    if (fadefixCover.held && fadefixCover.screen == GFX_TOP) fadefixCoverDue(now);
#endif
    LightLock_Unlock(&pace.lock);
}

bool CtrPacer_screenReady(gfxScreen_t screen) {
    if (!pace.ready) return !gspIsPresentPending(screen);
    LightLock_Lock(&pace.lock);
    // A held flip let go is pending before it stops being held, and both
    // change only under the lock.
    bool heldFlip = pace.holding && (screen == GFX_TOP ? pace.heldTop : pace.heldBottom);
    bool ready = !heldFlip && !gspIsPresentPending(screen);
#ifdef FADEFIX_COVER
    // A door's black still held is that page's picture until its vblank lets it go or the room's entry drops it.
    ready = ready && !(fadefixCover.held && fadefixCover.screen == (uint8_t) screen);
#endif
    LightLock_Unlock(&pace.lock);
    return ready;
}

u8* CtrPacer_backFramebuffer(gfxScreen_t screen, gfx3dSide_t side) {
    const bool lockReady = pace.ready;
    if (lockReady) LightLock_Lock(&pace.lock);
    u8* fb = gfxGetFramebuffer(screen, side, nullptr, nullptr);
    if (lockReady) LightLock_Unlock(&pace.lock);
    return fb;
}

__attribute__((optimize("Os"))) u8* CtrPacer_shownFramebuffer(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height) {
    // With double buffering off for the call, libctru returns the buffer on
    // screen. A flip meanwhile (flips go through here, under the lock) would
    // swap nothing, and the next transfer would write the shown buffer.
    const bool lockReady = pace.ready;
    if (lockReady) LightLock_Lock(&pace.lock);
    gfxSetDoubleBuffering(screen, false);
    u8* fb = gfxGetFramebuffer(screen, side, width, height);
    gfxSetDoubleBuffering(screen, true);
    if (lockReady) LightLock_Unlock(&pace.lock);
    return fb;
}

void CtrPacer_loadStress(const char* path) {
    FILE* f = fopen(path, "r");
    if (f == nullptr) return;
    char text[128] = { 0 };
    size_t n = fread(text, 1, sizeof(text) - 1, f);
    fclose(f);
    text[n] = 0;
    unsigned ms = 0;
    const char* jitter = strstr(text, "jitter");
    if (jitter != nullptr) sscanf(jitter + 6, "%u", &ms);
    pace.stressMaxMs = ms;
    pace.stressSeed = 0x2545F491u;
    bool noGate = strstr(text, "nogate") != nullptr;
    CtrGpu_setGateEnabled(!noGate);
    logInfo("Pacer: stress test (%s): frame ends held up 0-%u ms at random, transfers %s\n", path, ms,
            noGate ? "NOT held back (negative control)" : "held back");
    // "gpu<ms>" and "gpuskip<ms>": the GPU's time on frames with screen transfers and without, made up (an emulator's
    // GPU takes none). "gpuskip" first, as "gpu" matches it too.
    float gpuMs = 0.0f, skipMs = 0.0f;
    const char* gpuSkip = strstr(text, "gpuskip");
    if (gpuSkip != nullptr) sscanf(gpuSkip + 7, "%f", &skipMs);
    for (const char* g = strstr(text, "gpu"); g != nullptr; g = strstr(g + 3, "gpu")) {
        if (g != gpuSkip && sscanf(g + 3, "%f", &gpuMs) == 1) break;
    }
    // "cpu<ms>" and "cpuskip<ms>": the main thread held up that long on each shown and unshown step (CtrPacer_stressStep).
    const char* cpuSkip = strstr(text, "cpuskip");
    if (cpuSkip != nullptr) sscanf(cpuSkip + 7, "%f", &pace.stressCpuMs[1]);
    for (const char* c = strstr(text, "cpu"); c != nullptr; c = strstr(c + 3, "cpu")) {
        if (c != cpuSkip && sscanf(c + 3, "%f", &pace.stressCpuMs[0]) == 1) break;
    }
    if (pace.stressCpuMs[0] > 0.0f || pace.stressCpuMs[1] > 0.0f) {
        logInfo("Pacer: stress test: steps held up %.1f ms shown, %.1f ms unshown\n", (double) pace.stressCpuMs[0], (double) pace.stressCpuMs[1]);
    }
    if (gpuMs > 0.0f || skipMs > 0.0f) {
        CtrGpu_setSimulatedGpu(gpuMs, skipMs);
        logInfo("Pacer: stress test: the GPU's time made up to at least %.1f ms a shown frame, %.1f ms an unshown one\n", (double) gpuMs,
                (double) skipMs);
    }
}

void CtrPacer_describeStall(char* out, size_t size) {
    snprintf(out, size,
             "pacer: lock word %ld, vblank %lu, slot %lu+%lu, holding %d (top %d bottom %d) until %lu, delay %lu, last shown %lu (%d)\n",
             (long) pace.lock, (unsigned long) vblankCount(), (unsigned long) pace.slotStart, (unsigned long) pace.slotLength,
             (int) pace.holding, (int) pace.heldTop, (int) pace.heldBottom, (unsigned long) pace.holdUntil, (unsigned long) pace.delay,
             (unsigned long) pace.lastShown, (int) pace.lastShownValid);
}

void CtrPacer_init(void) {
    if (pace.ready) return;
    LightLock_Init(&pace.lock);
    pace.vblanksPerFrame = 1.0f;
    C3D_FrameRate(60.0f);
    pace.ready = true;
}

void __attribute__((noipa, section(".text_pacerboot"))) CtrPacer_attachAptHook(void) {
    static aptHookCookie aptCookie;
    if (!pace.aptHookRegistered) {
        aptHook(&aptCookie, onAptEvent, nullptr);
        pace.aptHookRegistered = true;
    }
}

void CtrPacer_setFrameRate(float fps) {
    pace.vblanksPerFrame = fps > 0.0f ? 60.0f / fps : 1.0f;
    pace.carry = 0.0f;
    pace.delay = 0;
    PACER_RATE_RESET(pace); // The last picture remains on screen across a game-speed change.
    pace.stepInBeat = false;
}

// A vblank of the 3DS's screens (59.83 Hz) in CPU ticks.
#define VBLANK_TICKS ((uint64_t) SYSCLOCK_ARM11 * 1000 / 59831)
// How long skipping stays off after a skipped frame saved too little.
#define SKIP_RETRY_FRAMES 150

static int32_t skipPolicy;

void CtrPacer_setSkipPolicy(int32_t policy) {
    skipPolicy = policy;
}

void CtrPacer_setHalfRateOverlap(bool on) {
    pace.overlap = on;
}

void CtrPacer_getFlipTotals(CtrFlipStats* out) {
    LightLock_Lock(&pace.lock);
    *out = pace.flipTotals;
    LightLock_Unlock(&pace.lock);
}

void CtrPacer_skipSlot(void) {
    pace.halfSkipped = true;
    if (!pace.started) {
        pace.started = true;
        pace.slotStart = vblankCount();
    } else {
        pace.slotStart += pace.slotLength;
    }
    // Busy time and lateness are measured at the next shown frame's slot, from this slot's beginning (slotTick is kept).
    pace.skipping = true;
    pace.skipsInRow++;
    pace.stats.skipped++;
    pace.carry += pace.vblanksPerFrame;
    uint32_t length = (uint32_t) pace.carry;
    if (1 > length) length = 1;
    pace.carry = pace.carry > (float) length ? pace.carry - (float) length : 0.0f;
    pace.slotLength = length;
    pace.stats.frames++;
    pace.frameIndex++;
}

bool CtrPacer_waitForSlot(bool catchUp, int32_t skipMax) {
    uint64_t entry = svcGetSystemTick();
    uint32_t now = vblankCount();
    bool wasSkipping = pace.skipping;
    pace.skipping = false;
    if (!catchUp) pace.skipBlocked = 0;
    if (pace.skipBlocked > 0) pace.skipBlocked--;
    if (!pace.started) {
        pace.started = true;
        pace.slotStart = now;
    } else {
        uint64_t busy = entry - pace.slotTick;
        pace.stats.busyTicks += busy;
        pace.stats.busyMaxTicks = maxU64(pace.stats.busyMaxTicks, busy);
        // A skipped frame that took most of a slot all the same (its step and
        // draw events alone take that long) wins little or no time back, and
        // costs a shown frame.
        if (wasSkipping && skipPolicy == 0 && 4 * busy > 3 * pace.slotLength * VBLANK_TICKS) pace.skipBlocked = SKIP_RETRY_FRAMES;
        uint32_t target = pace.slotStart + pace.slotLength;
        int32_t behind = (int32_t) (now - target);
        if (behind >= 0) {
            pace.stats.late++;
            pace.slotLate = behind >= 1;
            if ((uint32_t) behind > pace.stats.worstLate) pace.stats.worstLate = (uint32_t) behind;
            if (catchUp && (uint32_t) behind < pace.slotLength) {
                // Less than a frame behind: drawn and shown as soon as it is
                // done, and the slots keep to their schedule, so the time is
                // won back from frames that finish early.
                pace.slotStart = target;
            } else if (catchUp && skipMax > pace.skipsInRow && pace.skipBlocked == 0 &&
                       (uint32_t) behind < (skipPolicy == 0 ? 2u : 4u) * pace.slotLength) {
                // A whole frame behind. Not shown, so it needn't wait for
                // anything, and the next frame gets the time this one saves.
                pace.skipping = true;
                pace.skipsInRow++;
                pace.stats.skipped++;
                pace.slotStart = target;
            } else {
                // The slot's first vblank has begun: start now, and count the
                // slot from the vblank the frame really starts on.
                pace.slotStart = now;
            }
        } else {
            // Held flips are let go from the vblank callback, before the
            // event that wakes this.
            while (0 > (int32_t) (now - target)) {
                // The event stays signalled until waited for, so a vblank
                // between reading the count and waiting still wakes this.
                gspWaitForEvent(GSPGPU_EVENT_VBlank0, false);
                now = vblankCount();
            }
            pace.slotStart = target;
            pace.slotLate = false;
        }
    }
    pace.catchUp = catchUp;
    pace.carry += pace.vblanksPerFrame;
    uint32_t length = (uint32_t) pace.carry;
    if (1 > length) length = 1;
    pace.carry = pace.carry > (float) length ? pace.carry - (float) length : 0.0f;
    pace.slotLength = length;
    pace.slotTick = svcGetSystemTick();
    pace.stats.frames++;
    pace.frameIndex++;
    if (!pace.skipping) pace.skipsInRow = 0;
    return !pace.skipping;
}

static void levelCheckFlip(void); static bool levelShows(int32_t level, uint32_t phase);

void CtrPacer_frameBegun(void) {
    if (pace.levelMode) {
        // The beat holds only level 1's second of two frames shown in a row just after a skipped step (its phase 1), at
        // 30 fps slots, the last shown frame at level 1 too. A readback or the menu shows every step. Shown steps: lateFrame.
        pace.lateFrame = pace.lateFrame << 1 | pace.stepShown; pace.stepInBeat = pace.slotLength == 2 && pace.flipLevel == 1 && pace.level == 1 && (pace.lateFrame & 7) == 3;
        levelCheckFlip();
        return;
    }
    if (pace.skipping) return;
    LightLock_Lock(&pace.lock);
    // A real late flip may move the next slot. It cannot change input delay. Late counts from this frame's own slot,
    // in overlap too (its slot is already past the skipped one), so a done frame is never held past its slot.
    if (pace.lastShownValid) {
        int32_t late = (int32_t) (pace.lastShown - pace.slotStart);
        if (late > 0 && !pace.catchUp) {
            pace.slotStart += (uint32_t) late;
            pace.stats.shifted++;
        }
    }
    pace.doneValid = false;
    LightLock_Unlock(&pace.lock);
}
































void CtrPacer_frameEnding(void) {
    if (pace.stressMaxMs > 0) {
        pace.stressSeed ^= pace.stressSeed << 13;
        pace.stressSeed ^= pace.stressSeed >> 17;
        pace.stressSeed ^= pace.stressSeed << 5;
        svcSleepThread((int64_t) (pace.stressSeed % (pace.stressMaxMs * 1000u + 1u)) * 1000);
    }
    LightLock_Lock(&pace.lock);
    // Anything still held belongs to an earlier frame.
    releaseHeld(vblankCount(), true);
    if (benchScan.loadFrame != 0 && !benchScan.changedThisFrame) benchScan.roomPresent = true;
    pace.holding = pace.slotLength >= 2;
    pace.holdUntil = pace.slotStart + pace.slotLength - 1;
    pace.frameDue = pace.slotStart + pace.slotLength;
    // No delayed pictures: the retired counter remains zero.
    pace.frameSlotTick = pace.slotTick;
    pace.doneRecorded = false;
    pace.halfSkipped = false;
    if (pace.levelMode) {
        // Auto's levels: due at the slot's end, or one vblank later for a frame of the beat (CtrPacer_frameBegun) due
        // sooner than the beat after the frame before. Never more than one, so no due carries over to later frames.
        static const uint8_t beat[CTR_LEVEL_COUNT] = { 2, 3, 4, 6 };
        uint32_t due = pace.slotStart + pace.slotLength, period = beat[pace.level];
        if (pace.stepInBeat && pace.displayDueValid && 0 > (int32_t) (due - (pace.displayDue + period))) due++;
        pace.displayDue = due;
        pace.displayDueValid = true;
        pace.frameDue = due;
        pace.holdUntil = due - 1;
        pace.checkPending = true;
        pace.checkDue = due;
        pace.flipLevel = pace.level;
    }
    LightLock_Unlock(&pace.lock);
    // A flip still waiting for its vblank leaves the buffer it replaces on
    // screen until then, and that is the buffer this frame's display transfer
    // writes. The transfers wait for it in the GPU's queue (ctr_gpu_queue.c),
    // each screen for its own flip; the frame's draws don't.
    pace.endTick = svcGetSystemTick();
}

void CtrPacer_frameEnded(float gpuMs) {
    uint64_t end = svcGetSystemTick() - pace.endTick;
    uint64_t gpuWait = CtrGpu_takeWaitTicks();
    LightLock_Lock(&pace.lock);
    pace.stats.endTicks += end;
    pace.stats.endMaxTicks = maxU64(pace.stats.endMaxTicks, end);
    pace.stats.gpuWaitTicks += gpuWait;
    pace.stats.gpuWaitMaxTicks = maxU64(pace.stats.gpuWaitMaxTicks, gpuWait);
    pace.stats.gpuMs += gpuMs;
    if (gpuMs > pace.stats.gpuMaxMs) pace.stats.gpuMaxMs = gpuMs;
    LightLock_Unlock(&pace.lock);
}

#ifdef ENABLE_WAD16
void CtrGpu_logPaceWarnings(void);
#else
#define CtrGpu_logPaceWarnings CtrGpu_logShownWrites
#endif
void CtrPacer_logStats(void) {
    LightLock_Lock(&pace.lock);
    PaceStats s = pace.stats;
#if defined(CTRPORT_FRAMETRACE) || defined(CTRPORT_FIGHTGAL)
    pace.loggedShifts += s.shifted;
#endif
    memset(&pace.stats, 0, sizeof(pace.stats));
    LightLock_Unlock(&pace.lock);
    CtrGpuPaceStats g;
    CtrGpu_takePaceStats(&g);
    CtrGpu_logPaceWarnings();
    if (s.frames == 0) return;
    double ms = 1.0 / CPU_TICKS_PER_MSEC;
    double frames = (double) s.frames;
    logInfo("[pace] %u frames of %u vblanks: shown for 1/2/3/4+ vblanks %u/%u/%u/%u, %u never shown, %u held for their vblank; "
            "%u late (worst %u vblanks behind), %u skipped, %u moved after a late flip, %u shown a vblank after their slot; "
            "main %.1f ms max %.1f, GPU done %.1f ms into the slot max %.1f, gpu %.1f ms max %.1f, frame end %.2f ms max %.2f, "
            "waited for the GPU %.1f ms max %.1f; "
            "GPU idle %.1f ms (waiting for a flip %.1f, for the next frame %.1f); transfers held back in %u frames, "
            "%u let through by a vblank, draws done first in %u; %u transfers into a shown buffer "
            "(and %u into a single-buffered screen's only buffer), %u dropped\n",
            (unsigned) s.frames, (unsigned) pace.slotLength, (unsigned) s.shown[0], (unsigned) s.shown[1], (unsigned) s.shown[2],
            (unsigned) s.shown[3], (unsigned) s.dropped, (unsigned) s.held, (unsigned) s.late, (unsigned) s.worstLate, (unsigned) s.skipped,
            (unsigned) s.shifted, (unsigned) s.delayed, (double) s.busyTicks * ms / frames, (double) s.busyMaxTicks * ms,
            s.doneCount > 0 ? (double) s.doneTicks * ms / (double) s.doneCount : 0.0, (double) s.doneMaxTicks * ms,
            (double) s.gpuMs / frames, (double) s.gpuMaxMs, (double) s.endTicks * ms / frames, (double) s.endMaxTicks * ms,
            (double) s.gpuWaitTicks * ms / frames, (double) s.gpuWaitMaxTicks * ms,
            (double) (g.flipIdleTicks + g.mainIdleTicks) * ms / frames, (double) g.flipIdleTicks * ms / frames,
            (double) g.mainIdleTicks * ms / frames, (unsigned) g.framesHeldBack, (unsigned) g.transfersWaited, (unsigned) g.framesFlipIdle,
            (unsigned) g.shownWrites, (unsigned) g.singleBufferWrites, (unsigned) g.droppedTransfers);
    // While frames are skipped: how evenly the shown ones came, finer than the 1/2/3/4+ above.
    const CtrFlipStats* f = &s.flips;
    if (s.skipped > 0 && f->flips > 0) {
        double mean = (double) f->sum / f->flips;
        double var = (double) f->sumSq / f->flips - mean * mean;
        logInfo("[flips] %u flips: shown for 1-7/8+ vblanks %u/%u/%u/%u/%u/%u/%u/%u, mean %.2f vblanks, sd %.2f, delay now %u\n",
                (unsigned) f->flips, (unsigned) f->count[0], (unsigned) f->count[1], (unsigned) f->count[2], (unsigned) f->count[3],
                (unsigned) f->count[4], (unsigned) f->count[5], (unsigned) f->count[6], (unsigned) f->count[7], mean,
                var > 0.0 ? sqrt(var) : 0.0, (unsigned) pace.delay);
    }
}

// ===[ Auto's levels (phase 3) ]===

// Steps in the miss window; a step this many slots behind restarts the schedule (and over this long, isn't a sample).
#define LEVEL_WINDOW 12
#define LEVEL_RESET_SLOTS 3
// Steps with headroom before going up; a level entered upward and left within LEVEL_HUNT_STEPS is hunting, and its
// wait doubles from LEVEL_BACKOFF_STEPS up to LEVEL_BACKOFF_MAX (and halves after that many steps without hunting).
#define LEVEL_UP_STEPS 90
#define LEVEL_HUNT_STEPS 300
#define LEVEL_BACKOFF_STEPS 150
#define LEVEL_BACKOFF_MAX 1800
// No decision for this many steps after a room change, nor looking down again after nothing was found to help.
#define LEVEL_SETTLE_STEPS 30
#define LEVEL_HOLD_STEPS 150
// Unshown frames measured before their costs replace the priors (a share of the shown frame's).
#define LEVEL_K_SAMPLES 8

static const uint8_t levelPeriod[CTR_LEVEL_COUNT] __attribute__((no_reorder)) = { 1, 3, 2, 3 };

static bool levelShows(int32_t level, uint32_t phase) {
    switch (level) {
        case 1: return phase % 3 != 2;
        case 2: return phase % 2 == 0;
        case 3: return phase % 3 == 0;
        default: return true;
    }
}

static float levelCpu(int k) {
    return k == 0 || pace.cpuSamples[1] >= LEVEL_K_SAMPLES ? pace.cpuMs[k] : 0.75f * pace.cpuMs[0];
}

static float levelGpuCost(int k) {
    return k == 0 || pace.gpuSamples[1] >= LEVEL_K_SAMPLES ? pace.gpuMs[k] : 0.5f * pace.gpuMs[0];
}

// The projected time of a step at a level: frame i takes max(cpu_i, gpu_{i-1}), as the main thread waits for the
// frame before's GPU work before handing over its own.
static float levelProjection(int32_t level) {
    uint32_t m = levelPeriod[level];
    float sum = 0.0f;
    for (uint32_t i = 0; m > i; i++) {
        float cpu = levelCpu(levelShows(level, i) ? 0 : 1);
        float gpu = levelGpuCost(levelShows(level, (i + m - 1) % m) ? 0 : 1);
        sum += cpu > gpu ? cpu : gpu;
    }
    return sum / (float) m;
}

static void levelAverage(float* avg, uint32_t* samples, float ms) {
    *avg = *samples == 0 ? ms : *avg + (ms - *avg) / 8.0f;
    if (*samples < UINT32_MAX) (*samples)++;
}

static void levelSet(int32_t level, bool up) {
    if (level == pace.level) return;
    // Entered upward and left downward soon after: hunting. Wait longer before trying that level again.
    if (level > pace.level && pace.enteredUp && LEVEL_HUNT_STEPS > pace.steps - pace.enteredStep) {
        uint32_t* b = &pace.backoff[pace.level];
        *b = *b == 0 ? LEVEL_BACKOFF_STEPS : (2 * *b > LEVEL_BACKOFF_MAX ? LEVEL_BACKOFF_MAX : 2 * *b);
        pace.calm = 0;
    }
    logInfo("[level] %d -> %d at step %lu: projected %.1f/%.1f/%.1f/%.1f ms a step (cpu %.1f/%.1f, gpu %.1f/%.1f ms shown/unshown)\n",
            (int) pace.level, (int) level, (unsigned long) pace.steps, (double) levelProjection(0), (double) levelProjection(1),
            (double) levelProjection(2), (double) levelProjection(3), (double) levelCpu(0), (double) levelCpu(1),
            (double) levelGpuCost(0), (double) levelGpuCost(1));
    pace.enteredUp = up;
    pace.enteredStep = pace.steps;
    pace.level = level;
    pace.phase = 0;
    pace.windowCount = pace.windowPos = 0;
    pace.upRun = 0;
    pace.levelTotals.changes++;
}

// The step that just ended took busy ticks; the new one starts behind vblanks after its slot.
static void levelNoteStep(uint64_t busy, int32_t behind) {
    uint64_t waitTotal = CtrGpu_waitTotalTicks();
    uint64_t waited = waitTotal - pace.waitTotalAt;
    pace.waitTotalAt = waitTotal;
    if (!pace.stepValid) return;
    float slotMs = (float) pace.slotLength * 1000.0f / 59.831f;
    float busyMs = (float) ((double) busy / CPU_TICKS_PER_MSEC);
    if ((float) LEVEL_RESET_SLOTS * slotMs >= busyMs) {
        float cpuMs = busy > waited ? (float) ((double) (busy - waited) / CPU_TICKS_PER_MSEC) : 0.0f;
        int k = pace.stepShown ? 0 : 1;
        levelAverage(&pace.cpuMs[k], &pace.cpuSamples[k], cpuMs);
        pace.window[pace.windowPos] = busyMs;
        pace.windowPos = (pace.windowPos + 1) % LEVEL_WINDOW;
        if (LEVEL_WINDOW > pace.windowCount) pace.windowCount++;
    }
    if (++pace.calm >= LEVEL_BACKOFF_MAX) {
        pace.calm = 0;
        for (int i = 0; CTR_LEVEL_COUNT > i; i++) pace.backoff[i] = LEVEL_BACKOFF_STEPS > pace.backoff[i] / 2 ? 0 : pace.backoff[i] / 2;
    }
    if (pace.holdOff > 0) pace.holdOff--;
    if (!pace.levelAuto || pace.slotLength != 2) return;
    if (pace.settle > 0) {
        pace.settle--;
        return;
    }
    if (LEVEL_WINDOW > pace.windowCount) return;
    // Missing: the window's steps less its longest (one long frame never counts) over the slot, and behind.
    float sum = 0.0f, longest = 0.0f;
    for (int i = 0; LEVEL_WINDOW > i; i++) {
        sum += pace.window[i];
        if (pace.window[i] > longest) longest = pace.window[i];
    }
    bool miss = (sum - longest) / (float) (LEVEL_WINDOW - 1) > 1.02f * slotMs && behind >= 1;
    if (miss) {
        pace.upRun = 0;
        if (pace.holdOff > 0) return;
        int32_t target = -1;
        for (int32_t l = pace.level + 1; CTR_LEVEL_COUNT > l && target < 0; l++) {
            if (0.95f * slotMs >= levelProjection(l)) target = l;
        }
        if (target < 0 && pace.level == 3 && levelProjection(3) > slotMs) target = 2; // 10 shown only where it holds
        if (target < 0) {
            // Nothing holds full speed: the fastest of levels 1-2, if 15% faster than this one.
            float best = levelProjection(pace.level) / 1.15f;
            for (int32_t l = pace.level + 1; 2 >= l; l++) {
                float ms = levelProjection(l);
                if (best >= ms) {
                    best = ms;
                    target = l;
                }
            }
        }
        if (target < 0) {
            pace.holdOff = LEVEL_HOLD_STEPS;
            return;
        }
        levelSet(target, false);
        return;
    }
    if (pace.level > 0 && 0.85f * slotMs >= levelProjection(pace.level - 1)) {
        uint32_t need = pace.backoff[pace.level - 1] > LEVEL_UP_STEPS ? pace.backoff[pace.level - 1] : LEVEL_UP_STEPS;
        if (++pace.upRun >= need) levelSet(pace.level - 1, true);
    } else {
        pace.upRun = 0;
    }
}

void CtrPacer_setLevelMode(bool on, bool automatic, int32_t fixedLevel) {
    if (fixedLevel < 0) fixedLevel = 0;
    if (fixedLevel >= CTR_LEVEL_COUNT) fixedLevel = CTR_LEVEL_COUNT - 1;
    if (on && (!pace.levelMode || pace.levelAuto != automatic || (!automatic && pace.level != fixedLevel))) {
        pace.level = automatic ? 0 : fixedLevel;
        pace.phase = 0;
        pace.windowCount = pace.windowPos = pace.upRun = pace.settle = pace.holdOff = 0;
    }
    pace.levelMode = on;
    pace.levelAuto = automatic;
}

void CtrPacer_levelReset(void) {
    if (pace.levelAuto) pace.level = 0;
    pace.phase = 0;
    pace.stepValid = false;
    pace.windowCount = pace.windowPos = pace.upRun = pace.settle = pace.holdOff = pace.calm = 0;
    memset(pace.cpuSamples, 0, sizeof(pace.cpuSamples));
    memset(pace.gpuSamples, 0, sizeof(pace.gpuSamples));
    memset(pace.backoff, 0, sizeof(pace.backoff));
    pace.displayDueValid = false;
}

void CtrPacer_levelRoomChanged(void) {
    pace.settle = LEVEL_SETTLE_STEPS;
    pace.windowCount = pace.windowPos = 0;
    pace.upRun = 0;
}

bool CtrPacer_levelWait(bool mayskip) {
    uint64_t entry = svcGetSystemTick();
    uint32_t now = vblankCount();
    bool shown = true;
    if (!pace.started) {
        pace.started = true;
        pace.slotStart = now;
        pace.waitTotalAt = CtrGpu_waitTotalTicks();
    } else {
        uint64_t busy = entry - pace.slotTick;
        pace.stats.busyTicks += busy;
        pace.stats.busyMaxTicks = maxU64(pace.stats.busyMaxTicks, busy);
        uint32_t target = pace.slotStart + pace.slotLength;
        int32_t behind = (int32_t) (now - target);
        levelNoteStep(busy, behind);
        // After the decision, which may have changed the level (and its phase).
        shown = !mayskip || pace.slotLength != 2 || levelShows(pace.level, pace.phase);
        if (behind >= 0) {
            pace.stats.late++;
            if ((uint32_t) behind > pace.stats.worstLate) pace.stats.worstLate = (uint32_t) behind;
        }
        if (behind >= (int32_t) (LEVEL_RESET_SLOTS * pace.slotLength)) {
            // Too far behind to catch up: the game loses the time once.
            pace.slotStart = now;
            pace.levelTotals.resets++;
        } else if (behind >= 0 || !shown) {
            // Late, or unshown: starts at once, and the slots keep to their schedule.
            pace.slotStart = target;
        } else {
            while (0 > (int32_t) (now - target)) {
                gspWaitForEvent(GSPGPU_EVENT_VBlank0, false);
                now = vblankCount();
            }
            pace.slotStart = target;
        }
    }
    pace.slotLate = false;
    pace.catchUp = true;
    pace.skipping = !shown;
    if (shown) {
        pace.skipsInRow = 0;
    } else {
        pace.skipsInRow++;
        pace.stats.skipped++;
    }
    pace.carry += pace.vblanksPerFrame;
    uint32_t length = (uint32_t) pace.carry;
    if (1 > length) length = 1;
    pace.carry = pace.carry > (float) length ? pace.carry - (float) length : 0.0f;
    pace.slotLength = length;
    pace.slotTick = svcGetSystemTick();
    pace.stats.frames++;
    pace.frameIndex++;
    pace.prevShown = pace.stepShown;
    pace.stepShown = shown;
    pace.stepValid = true;
    pace.phase++;
    pace.steps++;
    pace.levelTotals.steps[pace.level]++;
    return shown;
}

void CtrPacer_levelGpu(float gpuMs) {
    if (!pace.levelMode || !pace.stepValid) return;
    float slotMs = (float) pace.slotLength * 1000.0f / 59.831f;
    if (gpuMs <= 0.0f || gpuMs > (float) LEVEL_RESET_SLOTS * slotMs) return;
    int k = pace.prevShown ? 0 : 1;
    levelAverage(&pace.gpuMs[k], &pace.gpuSamples[k], gpuMs);
}

// Auto's display beat is unchanged. Its adaptive delay is retired too.
static void levelCheckFlip(void) {
    LightLock_Lock(&pace.lock);
    if (pace.checkPending && pace.lastShownValid) {
        pace.checkPending = false;
        pace.doneValid = false;
    }
    LightLock_Unlock(&pace.lock);
}






















void CtrPacer_getLevelTotals(CtrLevelTotals* out) {
    LightLock_Lock(&pace.lock);
    *out = pace.levelTotals;
    LightLock_Unlock(&pace.lock);
}

void CtrPacer_logLevelStats(void) {
    if (!pace.levelMode) return;
    const CtrLevelTotals* t = &pace.levelTotals;
    logInfo("[level] level %d (%s), steps at 30/20/15/10 shown %lu/%lu/%lu/%lu, %lu changes, %lu resets, delay %lu; "
            "cpu %.1f/%.1f gpu %.1f/%.1f ms shown/unshown (%lu/%lu unshown samples); projected %.1f/%.1f/%.1f/%.1f ms a step\n",
            (int) pace.level, pace.levelAuto ? "auto" : "fixed", (unsigned long) t->steps[0], (unsigned long) t->steps[1],
            (unsigned long) t->steps[2], (unsigned long) t->steps[3], (unsigned long) t->changes, (unsigned long) t->resets,
            (unsigned long) pace.delay, (double) pace.cpuMs[0], (double) pace.cpuMs[1], (double) pace.gpuMs[0], (double) pace.gpuMs[1],
            (unsigned long) pace.cpuSamples[1], (unsigned long) pace.gpuSamples[1], (double) levelProjection(0), (double) levelProjection(1),
            (double) levelProjection(2), (double) levelProjection(3));
}

void CtrPacer_logLevels(const char* id, const CtrLevelTotals* start, double seconds) {
    if (!pace.levelMode) return;
    CtrLevelTotals now;
    CtrPacer_getLevelTotals(&now);
    const double vblankMs = 1000.0 / 59.831;
    static const char* names[CTR_LEVEL_COUNT] = { "30", "20", "15", "10" };
    char text[512];
    uint32_t changes = now.changes - start->changes;
    int n = snprintf(text, sizeof(text), "Bench: %s: levels: %lu changes (%.1f a minute), %lu resets;", id, (unsigned long) changes,
                     seconds > 0.0 ? 60.0 * (double) changes / seconds : 0.0, (unsigned long) (now.resets - start->resets));
    for (int l = 0; CTR_LEVEL_COUNT > l && n > 0 && (int) sizeof(text) > n; l++) {
        uint32_t steps = now.steps[l] - start->steps[l];
        if (steps == 0) continue;
        const CtrFlipStats* a = &now.flips[l];
        const CtrFlipStats* b = &start->flips[l];
        uint32_t flips = a->flips - b->flips;
        double mean = flips > 0 ? (double) (a->sum - b->sum) / flips : 0.0;
        // p95 from the histogram, in whole vblanks (the last bucket is 8 or more).
        uint32_t p95 = 0, seen = 0;
        for (int i = 0; CTR_FLIP_BUCKETS > i && flips > 0; i++) {
            seen += a->count[i] - b->count[i];
            if (seen * 100u >= flips * 95u) {
                p95 = (uint32_t) i + 1u;
                break;
            }
        }
        // The longest is since the program began: it can't be split by scene.
        n += snprintf(text + n, sizeof(text) - (size_t) n, " %s shown: %lu steps, %lu flips, mean %.1f ms, p95 %.1f ms, max %.1f ms;",
                      names[l], (unsigned long) steps, (unsigned long) flips, mean * vblankMs, (double) p95 * vblankMs,
                      (double) now.maxVblanks[l] * vblankMs);
    }
    logInfo("%s\n", text);
}

void CtrPacer_stressStep(bool shown) {
    float ms = pace.stressCpuMs[shown ? 0 : 1];
    if (ms > 0.0f) svcSleepThread((int64_t) (ms * 1000000.0f));
}

// ===[ The game screen's flips (screens-port, late code) ]===
//
// With game_screen bottom the game's frames flip the bottom screen, so its flips are the frames' (shown, dropped,
// held, when a frame was done) and the top screen's are the consoles'. __wrap_gfxScreenSwapBuffers above branches to
// its copy here, keeping its address and size; with the game on top that copy calls flip as before. flip itself stays
// as it was: releaseHeld inlines its bottom-screen call, which is why the vblank's release of held flips is wrapped
// here too (CtrPacer_onVBlank, link option in CMakeLists.txt) while the game is on the bottom. `pace` is reached by its
// assembler name, so the functions above keep their code (docs/3ds-hardware.md, "A function rewritten as a late
// copy keeps its slot").

#if defined(__3DS__) && defined(__GNUC__)
#define SCREENS_LATE __attribute__((noinline, section(".text.late.screens")))
#else
#define SCREENS_LATE
#endif

extern uint8_t CtrScreens_pacerGame; // the game's gfxScreen_t: GFX_TOP (0) until CtrPacer_setGameScreen (ctr_screens.c)
void CtrScreens_pacerFlip(gfxScreen_t screen, bool hasStereo, uint32_t now);
void CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo);
void CtrPacer_setGameScreen(gfxScreen_t screen);

// Called with the lock held.
SCREENS_LATE void CtrScreens_pacerFlip(gfxScreen_t screen, bool hasStereo, uint32_t now) {
    extern __typeof__(pace) screensPace __asm__("pace");
    if (screen == (gfxScreen_t) CtrScreens_pacerGame) {
        if (gspIsPresentPending(screen)) {
            screensPace.stats.dropped++;
            PACER_REPLACED(screen);
        } else {
            uint32_t shownAt = now + 1;
            if (!PACER_ADOPTS && screensPace.lastShownValid) {
                uint32_t vblanks = shownAt - screensPace.lastShown;
                if (vblanks > 0) {
                    screensPace.stats.shown[vblanks >= 4 ? 3 : vblanks - 1]++;
                    countFlip(&screensPace.stats.flips, vblanks);
                    countFlip(&screensPace.flipTotals, vblanks);
                    if (screensPace.levelMode) {
                        countFlip(&screensPace.levelTotals.flips[screensPace.flipLevel], vblanks);
                        if (vblanks > screensPace.levelTotals.maxVblanks[screensPace.flipLevel]) {
                            screensPace.levelTotals.maxVblanks[screensPace.flipLevel] = vblanks;
                        }
                    }
                }
            }
            PACER_PRESENTED(screen); screensPace.lastShown = shownAt;
            screensPace.lastShownValid = true;
#if !PACER_ADOPTS
            if (__builtin_expect(benchScan.active, false)) {
                benchPredictedSwap(screen, hasStereo);
                return;
            }
#endif
        }
    }
    __real_gfxScreenSwapBuffers(screen, hasStereo);
}

#ifdef FADEFIX_COVER
// A door's black held for its vblank (fadefixCover) goes to GSP from its screen's vblank callback once due, as a held
// frame's flip does, and is counted as the game screen's present. Called with the lock held.
SCREENS_LATE static void fadefixCoverDue(uint32_t now) {
    if (fadefixCover.held && 0 <= (int32_t) (now - fadefixCover.due)) {
        fadefixCover.held = false;
        CtrScreens_pacerFlip((gfxScreen_t) fadefixCover.screen, false, now);
    }
}
#endif

SCREENS_LATE void CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) screensPace __asm__("pace");
    if (!screensPace.ready) {
        __real_gfxScreenSwapBuffers(screen, hasStereo);
        return;
    }
    uint64_t tick = svcGetSystemTick();
    LightLock_Lock(&screensPace.lock);
    uint32_t now = vblankCount();
    bool game = screen == (gfxScreen_t) CtrScreens_pacerGame;
    if (game && !screensPace.doneRecorded && screensPace.frameSlotTick != 0) {
        screensPace.doneRecorded = true;
        uint64_t done = tick - screensPace.frameSlotTick;
        screensPace.stats.doneTicks += done;
        screensPace.stats.doneMaxTicks = maxU64(screensPace.stats.doneMaxTicks, done);
        screensPace.stats.doneCount++;
        screensPace.doneVblank = now;
        screensPace.doneValid = true;
    }
#ifdef FADEFIX_COVER
    if (game && fadefixCover.arming) {
        // A door's black (CtrPacer_utfadeBlack): held for its own vblank, apart from the frames' hold, which the room change
        // frame's end lets go (CtrPacer_frameEnding).
        fadefixCover.arming = false;
        if (0 > (int32_t) (now - fadefixCover.due)) {
            fadefixCover.screen = (uint8_t) screen;
            fadefixCover.held = true;
            screensPace.stats.held++;
        } else {
            CtrScreens_pacerFlip(screen, hasStereo, now);
        }
    } else
#endif
    if (screensPace.holding && 0 > (int32_t) (now - screensPace.holdUntil)) {
        if (screen == GFX_TOP) {
            screensPace.heldTop = true;
            screensPace.heldTopStereo = hasStereo;
        } else {
            screensPace.heldBottom = true;
        }
        if (game) screensPace.stats.held++;
    } else if (CtrScreens_pacerGame == GFX_TOP) {
        flip(screen, hasStereo, now);
    } else {
        CtrScreens_pacerFlip(screen, hasStereo, now);
    }
    LightLock_Unlock(&screensPace.lock);
}

// releaseHeld with the game on the bottom screen, counting its held flip as flip would the top one's.
void __real_CtrPacer_onVBlank(void);
void __wrap_CtrPacer_onVBlank(void);
SCREENS_LATE void __wrap_CtrPacer_onVBlank(void) {
    extern __typeof__(pace) screensPace __asm__("pace");
    if (CtrScreens_pacerGame == GFX_TOP || !screensPace.ready) {
        __real_CtrPacer_onVBlank();
        return;
    }
    LightLock_Lock(&screensPace.lock);
    uint32_t now = vblankCount();
    if (screensPace.holding && 0 <= (int32_t) (now - screensPace.holdUntil)) {
        screensPace.holding = false;
        if (screensPace.heldTop) CtrScreens_pacerFlip(GFX_TOP, screensPace.heldTopStereo, now);
        if (screensPace.heldBottom) CtrScreens_pacerFlip(GFX_BOTTOM, false, now);
        screensPace.heldTop = screensPace.heldBottom = false;
    }
    LightLock_Unlock(&screensPace.lock);
}

// Shows a screen's other buffer and its format once, outside the frames' flips and their counts: the game's last
// frame on the screen it moved to (ctr_renderer.c's screensMoveGame).
void CtrScreens_pacerShow(gfxScreen_t screen);
SCREENS_LATE void CtrScreens_pacerShow(gfxScreen_t screen) {
    extern __typeof__(pace) screensPace __asm__("pace");
    const bool lockReady = screensPace.ready;
    if (lockReady) LightLock_Lock(&screensPace.lock);
    __real_gfxScreenSwapBuffers(screen, false);
    if (lockReady) LightLock_Unlock(&screensPace.lock);
}

// The screen the game shows on: its flips are counted as the frames' from the next one. Call with nothing held (the
// GPU idle).
SCREENS_LATE void CtrPacer_setGameScreen(gfxScreen_t screen) {
    extern __typeof__(pace) screensPace __asm__("pace");
    LightLock_Lock(&screensPace.lock);
    CtrScreens_pacerGame = (uint8_t) screen;
    screensPace.lastShownValid = false;
    LightLock_Unlock(&screensPace.lock);
}

// The adaptive cushion prototype is retired.
// Its former wrapper options are rejected in CMake.
// Historical prototype evidence cannot enter a shipping build.

#include "ctr_frame_pacer_slots.inc"

#if defined(CTRPORT_FRAMETRACE) || defined(CTRPORT_FIGHTGAL)
// frametrace (z_frametrace.c; build.sh ... frametrace, test builds only): the pacer's state as a frame's Step begins.
// out: slot start, slot length, delay, the vblank the last flip shows on, flips so far, shifts so far, the frame goes
// unshown (skipping), the slot began a whole vblank late. The fight gallery's trace reads it too (its late text).
#ifdef CTRPORT_FRAMETRACE
__attribute__((section(".text.frametrace_late")))
#else
__attribute__((section(".text_fightgal")))
#endif
void CtrPacer_ftState(uint32_t* out) {
    LightLock_Lock(&pace.lock);
    out[0] = pace.slotStart;
    out[1] = pace.slotLength;
    out[2] = pace.delay;
    out[3] = pace.lastShown;
    out[4] = pace.flipTotals.flips;
    out[5] = pace.loggedShifts + pace.stats.shifted;
    out[6] = pace.skipping;
    out[7] = pace.slotLate;
    LightLock_Unlock(&pace.lock);
}
#endif
// main's numbering resumes here (the gallery's lines above), so release __LINE__ values stay put

// ===[ pacebot: the game screen's vblanks (late code) ]===
//
// GSP shows a screen's present from that screen's own vblank: VBlank0 the top, VBlank1 the bottom (docs/3ds-hardware.md,
// "The bottom screen flips on its own vblank"). With the game on the bottom screen the pacer keeps to VBlank1, so a
// frame held for its slot's last vblank shows at the slot's end on the bottom screen as on the top. With the game on
// top nothing here changes what runs. Link options in CMakeLists.txt; sections last in late_reserve.ld.
// - C3D_FrameCounter(0) counts the game screen's vblanks: the pacer's vblankCount (slots, holds, forced releases at
//   suspend and at the next frame, shown counts) and every other caller's (the FPS counters, the Rosalina probe).
// - The two slot waits (the only gspWaitForEvent(VBlank0, false) calls: every other caller passes true) wait on
//   VBlank1.
// - Held flips are let go from VBlank1's callback, chained ahead of the GPU queue's own (onVBlank1) on the GSP event
//   thread that runs every callback, so it takes the pacer's lock as onVBlank0's release does and lets it go before
//   the queue's callback runs (no lock is held across the two). The queue's callback counts this vblank after it, so
//   the release reads the count it is about to make (count + 1: the pacer sets citro3d's rate to 60 at init, so the
//   queue counts every vblank), as onVBlank0 counts before it lets the pacer flip. The top
//   screen's release (CtrPacer_onVBlank's wrap above) stays as a no-op fallback: it finds nothing held past its vblank.
//   Not the top screen's callback with the bottom count instead: on a New 3DS VBlank1's callback ran 0.03-0.16 ms
//   after VBlank0's, so the two interrupts are near-simultaneous and a flip let go from
//   VBlank0's callback could land on either side of VBlank1's (a vblank late or not); from VBlank1's own callback it
//   always shows at the next bottom vblank.
// - A screen change mid-game (the options menu) moves the schedule into the new screen's count: both count every
//   vblank, so they differ by a constant.
// - The next frame's forced release (CtrPacer_frameEnding) counts the game screen's flip, as the vblank's does.
// - The game moved between the screens: its carried frame is waited for on its own screen's vblank.
// - Suspend, sleep, HOME: citro3d's hook turns both callbacks off and on together (the VBlank1 one is chained again as
//   it is set), and both counts stop together, as they did for the top screen's.

#define PACEBOT_TEXT __attribute__((noinline, optimize("Os"), section(".text.pacebot_late")))
#define PACEBOT_BSS __attribute__((section(".bss.pacebot_late")))

static ThreadFunc pacebotQueueVBlank1 PACEBOT_BSS;

u32 __real_C3D_FrameCounter(int id);
u32 __wrap_C3D_FrameCounter(int id);
PACEBOT_TEXT u32 __wrap_C3D_FrameCounter(int id) {
    extern uint8_t CtrScreens_pacerGame;
    return __real_C3D_FrameCounter(id == 0 ? (int) CtrScreens_pacerGame : id);
}

void __real_gspWaitForEvent(GSPGPU_Event id, bool nextEvent);
void __wrap_gspWaitForEvent(GSPGPU_Event id, bool nextEvent);
PACEBOT_TEXT void __wrap_gspWaitForEvent(GSPGPU_Event id, bool nextEvent) {
    extern uint8_t CtrScreens_pacerGame;
    if (id == GSPGPU_EVENT_VBlank0 && !nextEvent && CtrScreens_pacerGame != GFX_TOP) id = GSPGPU_EVENT_VBlank1;
    __real_gspWaitForEvent(id, nextEvent);
}

void CtrScreens_pacerFlip(gfxScreen_t screen, bool hasStereo, uint32_t now);

// releaseHeld with the game on the bottom screen, counting the game screen's flip (CtrScreens_pacerFlip), as the top
// screen's vblank release above does. Called with the lock held.
PACEBOT_TEXT static void pacebotRelease(uint32_t now, bool force) {
    extern __typeof__(pace) pacebotPace __asm__("pace");
    if (!pacebotPace.holding || (!force && 0 > (int32_t) (now - pacebotPace.holdUntil))) return;
    pacebotPace.holding = false;
    if (pacebotPace.heldTop) CtrScreens_pacerFlip(GFX_TOP, pacebotPace.heldTopStereo, now);
    if (pacebotPace.heldBottom) CtrScreens_pacerFlip(GFX_BOTTOM, false, now);
    pacebotPace.heldTop = pacebotPace.heldBottom = false;
}

PACEBOT_TEXT static void pacebotOnVBlank1(void* data) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(pace) pacebotPace __asm__("pace");
    if (CtrScreens_pacerGame != GFX_TOP && pacebotPace.ready) {
        LightLock_Lock(&pacebotPace.lock);  // a bottom-to-top move may have rebased to the top clock meanwhile
        if (CtrScreens_pacerGame != GFX_TOP) pacebotRelease(__real_C3D_FrameCounter(1) + 1u, false);
#ifdef FADEFIX_COVER
        if (CtrScreens_pacerGame != GFX_TOP) fadefixCoverDue(__real_C3D_FrameCounter(1) + 1u);
#endif
        LightLock_Unlock(&pacebotPace.lock);
    }
    pacebotQueueVBlank1(data);
}

// The next frame's forced release of anything still held (CtrPacer_frameEnding's releaseHeld, which counts only the
// top screen's flips) done first with the game on the bottom, so the game screen's forced flip is counted as the
// game's; frameEnding then finds nothing held. (Under pacestress, a test control, it now comes before the stress sleep.)
// The APT hook's forced release stays as it was: it invalidates the shown count right after.
void __real_CtrPacer_frameEnding(void);
void __wrap_CtrPacer_frameEnding(void);
PACEBOT_TEXT void __wrap_CtrPacer_frameEnding(void) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(pace) pacebotPace __asm__("pace");
    if (CtrScreens_pacerGame != GFX_TOP) {
        LightLock_Lock(&pacebotPace.lock);
        pacebotRelease(__real_C3D_FrameCounter(1), true);
        LightLock_Unlock(&pacebotPace.lock);
    }
    __real_CtrPacer_frameEnding();
}

void __real_gspSetEventCallback(GSPGPU_Event id, ThreadFunc cb, void* data, bool oneShot);
void __wrap_gspSetEventCallback(GSPGPU_Event id, ThreadFunc cb, void* data, bool oneShot);
PACEBOT_TEXT void __wrap_gspSetEventCallback(GSPGPU_Event id, ThreadFunc cb, void* data, bool oneShot) {
    if (id == GSPGPU_EVENT_VBlank1 && cb != nullptr) {
        pacebotQueueVBlank1 = cb;
        cb = pacebotOnVBlank1;
    }
    __real_gspSetEventCallback(id, cb, data, oneShot);
}

// screensMoveGame's wait for the game's carried frame (ctr_renderer.c): that frame's own screen's vblank, where it waited
// for the top screen's (gspWaitForVBlank); the same three words at the call, so screensMoveGame keeps its size.
void CtrScreens_pacerWaitShown(gfxScreen_t screen, bool nextEvent);
PACEBOT_TEXT void CtrScreens_pacerWaitShown(gfxScreen_t screen, bool nextEvent) {
    __real_gspWaitForEvent(screen == GFX_BOTTOM ? GSPGPU_EVENT_VBlank1 : GSPGPU_EVENT_VBlank0, nextEvent);
}

// CtrPacer_setGameScreen (above, kept in its slot) with the schedule moved to the new screen's vblanks. ctr_renderer.c
// calls it with nothing held (the GPU idle).
void __wrap_CtrPacer_setGameScreen(gfxScreen_t screen);
PACEBOT_TEXT void __wrap_CtrPacer_setGameScreen(gfxScreen_t screen) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(pace) pacebotPace __asm__("pace");
    LightLock_Lock(&pacebotPace.lock);
    uint32_t shift = __real_C3D_FrameCounter((int) screen) - CtrFpsbox_moveOrigin((int) CtrScreens_pacerGame);
    pacebotPace.slotStart += shift;
    pacebotPace.holdUntil += shift;
    pacebotPace.frameDue += shift;
    pacebotPace.doneVblank += shift;
    pacebotPace.displayDue += shift;
    pacebotPace.checkDue += shift;
#ifdef FADEFIX_COVER
    // A door's black not yet given to GSP belongs to the screen the game leaves: dropped, never shown there.
    if (fadefixCover.screen != (uint8_t) screen) fadefixCover.held = false;
#endif
    CtrScreens_pacerGame = (uint8_t) screen;
    pacebotPace.lastShownValid = false;
    LightLock_Unlock(&pacebotPace.lock);
}

#ifdef ENABLE_WAD16
void CtrPacer_rephaseSkippedRoom(void);
__attribute__((noinline, noipa, optimize("Os"), section(".text_gameoverwait")))
void CtrPacer_rephaseSkippedRoom(void) {
    extern __typeof__(pace) gameOverPace __asm__("pace");
    LightLock_Lock(&gameOverPace.lock);
    // The skipped frame used this vblank but submitted no picture. Make
    // it the next target while it is still current. The stock wait then
    // starts on that vblank and schedules the same two-vblank period.
    if (gameOverPace.started && !gameOverPace.levelMode && !gameOverPace.catchUp &&
        gameOverPace.slotLength == 2 && gameOverPace.vblanksPerFrame == 2.0f &&
        vblankCount() == gameOverPace.slotStart)
        gameOverPace.slotStart -= gameOverPace.slotLength;
    LightLock_Unlock(&gameOverPace.lock);
}
#endif

// ===[ utfade: a door's room change goes black only past PC's hold (late; UT only) ]===
//
// z_utfade.c calls this twice in a door's room change. The change frame shows no picture of its own, so the last
// fade-out frame (56 % dark on a plain door) stays up through the load, as PC holds it 4 vblanks before the new room's
// first frame. fill true, before the room change: once the GPU is done and the game screen shows the last frame's flip
// (none held, none pending), its spare page is filled black and goes through the frames' own swap (its paints), where
// CtrScreens_pacerSwap gives it its own hold (fadefixCover, above), due on the vblank the new room's first frame shows
// on when the load fits PC's hold (slotStart + 2 slots). That screen's vblank callback gives it to GSP once due
// (fadefixCoverDue), under the pacer lock, only if the room's entry is still running then: fill false, once the entry
// is done (z_utfade.c's CtrUtfade_roomEntered: after the room change, the change frame's end and the entry prefetch
// main.c runs after that end), drops a black still held under the same lock, and its page is the next frame's to
// write. Until then that screen isn't ready (CtrPacer_screenReady), so no transfer or wait takes the page. The frames'
// hold is not the black's: the change frame's end (CtrPacer_frameEnding, which lets an earlier frame's held flip go and
// sets the next hold) neither shows it early nor moves its vblank, and a skipped change frame changes nothing. So a new
// room ready for PC's vblank is never kept from it (the decision is taken on that vblank, not the one before), and a
// black shows one vblank after it, until the new room's first frame, only while the load and the entry prefetch
// outlast PC's hold (a black dropped right after a fast load would let a long entry prefetch keep the fade frame
// up, 39 vblanks on the door into room 96 and 27 on the one into 139). A black given
// to GSP stays: the next frame's transfer waits for GSP to show it, as for any flip. A screen move (pacebot's
// CtrPacer_setGameScreen) drops a black still held. No suspend or quit comes between the two calls: APT's hooks run
// only in the main loop's aptMainLoop, after the entry. A black that showed is this frame's own picture, so this
// frame keeps catchUp set (only CtrPacer_frameBegun reads it, at the frame's end; else it takes the black for the frame
// before's late flip and moves the schedule). No fill at all when the change ends a game over (its
// owner says so: CtrGameover_ownsBottom, the game-over target on the Bottom): it isn't a door, and its exit, which runs
// after this fill (z_utfade.c's link calls game over's), restores the player's screen and moves the scanout back to the
// Top before the load (z_layout.c's CtrLayout_gameoverRole), which would first wait for a held black.
// The screen setting isn't asked: game over has set it to the Bottom until then. `pace` by its assembler name.
#if defined(ENABLE_WAD16) && defined(__3DS__)
void CtrPacer_utfadeBlack(bool fill);
__attribute__((noinline, noipa, used, optimize("Os"), section(".text_fadefix")))
void CtrPacer_utfadeBlack(bool fill) {
    extern uint8_t CtrScreens_pacerGame;
    bool CtrGameover_ownsBottom(void);
    extern __typeof__(pace) utfadePace __asm__("pace");
    gfxScreen_t screen = (gfxScreen_t) CtrScreens_pacerGame;
    if (!fill) {
        LightLock_Lock(&utfadePace.lock);
        fadefixCover.held = false;
        LightLock_Unlock(&utfadePace.lock);
        return;
    }
    if (CtrGameover_ownsBottom()) return;
    CtrGpu_waitIdle();
    while (!CtrPacer_screenReady(screen)) CtrScreens_pacerWaitShown(screen, true);
    u16 w, h;
    u8* fb = gfxGetFramebuffer(screen, GFX_LEFT, &w, &h);
    u32 bytes = (u32) w * h * 3u; // the game screen is BGR8 (ctr_renderer.c's screensMoveGame)
    memset(fb, 0, bytes);
    GSPGPU_FlushDataCache(fb, bytes);
    LightLock_Lock(&utfadePace.lock);
    fadefixCover.due = utfadePace.slotStart + 2u * utfadePace.slotLength;
    fadefixCover.arming = true; // taken by this swap's CtrScreens_pacerSwap
    utfadePace.catchUp = true;
    LightLock_Unlock(&utfadePace.lock);
    gfxScreenSwapBuffers(screen, false);
}
#endif

// ===[ pacealign: where a bench window's edges cut the pacer's numbers (late code; UNDERTALE only) ]===
//
// The bench marks a window's opening in its step of the window's first frame A and its end in its step of the frame
// after its last, B+1 (z_pacealign.c). The cut waits for that frame E's end, here: CtrRenderer_endFrame waits for the
// GPU to finish frame E-1, then hands the pacer that frame's GPU time with E's own frame end (CtrPacer_frameEnded,
// wrapped for UNDERTALE in CMakeLists.txt). The report a cut closes has:
//   - the main thread's time of every frame up to E-1, which E's slot wait charged before the bench's step: a window's
//     last is B's, and nothing the bench did after that wait;
//   - the GPU time of every frame up to E-1, taken here after the GPU finished it: B's too, also with --exit-after,
//     whose last frame ends the same way before the game leaves;
//   - the frame end and GPU wait of every frame up to E-1; E's go to the report the cut opens.
// E's slot (its frame count, and its skip if it goes unshown) goes to the report the cut opens too, unless that would
// leave the closing one at 0 frames, for which CtrPacer_logStats prints nothing and drops what it had: then the stats
// block ran in E-1 (or a cut there kept E-1's slot the same way), the slot stays, and the report the cut opens starts
// at 0 frames, which its next slot wait counts before a print can come (main.c prints every 5 s; a cut in E+1 keeps
// the slot the same way). So at such a collision a report's frame count is one off; the sum of each report's frames
// times its averages, and the maxima, are still the window's exactly, and its "Bench: ... measured frames A-B" line
// gives its frame count. GSP's callbacks count flips when they happen (a frame's done time and hold at its GPU finish,
// how long the picture before stayed up at its flip), so a window's last flips can come after its end. A frame that
// goes unshown has no frame end or GPU time (CtrRenderer_endFrame returns before CtrPacer_frameEnded), so its cut is
// in CtrPacer_frameBegun, which every frame calls after the GPU wait. `pace` by its assembler name, so the functions
// above keep their code.
#ifdef CTRPORT_PACEALIGN
void __real_CtrPacer_frameBegun(void);
void __real_CtrPacer_frameEnded(float gpuMs);
void __wrap_CtrPacer_frameBegun(void);
void __wrap_CtrPacer_frameEnded(float gpuMs);

// The cut: the edges' lines and the closing report (z_pacealign.c), then E's frame end and GPU wait if it is shown.
__attribute__((noinline, noclone, noipa, section(".text_pacealign"))) static void paceCut(bool shown, uint64_t end,
                                                                                          uint64_t gpuWait) {
    extern __typeof__(pace) cutPace __asm__("pace");
    LightLock_Lock(&cutPace.lock);
    uint32_t moved = cutPace.stats.frames >= 2 ? 1 : 0;
    uint32_t skipped = moved != 0 && cutPace.skipping && cutPace.stats.skipped > 0 ? 1 : 0;
    cutPace.stats.frames -= moved;
    cutPace.stats.skipped -= skipped;
    LightLock_Unlock(&cutPace.lock);
    CtrBench_paceCutLog();
    LightLock_Lock(&cutPace.lock);
    cutPace.stats.frames += moved;
    cutPace.stats.skipped += skipped;
    if (shown) {
        cutPace.stats.endTicks += end;
        if (end > cutPace.stats.endMaxTicks) cutPace.stats.endMaxTicks = end;
        cutPace.stats.gpuWaitTicks += gpuWait;
        if (gpuWait > cutPace.stats.gpuWaitMaxTicks) cutPace.stats.gpuWaitMaxTicks = gpuWait;
    }
    LightLock_Unlock(&cutPace.lock);
}

// CtrPacer_frameEnded's own numbers, with the cut between frame E-1's GPU time and frame E's frame end.
__attribute__((noinline, noclone, noipa, section(".text_pacealign"))) void __wrap_CtrPacer_frameEnded(float gpuMs) {
    extern __typeof__(pace) cutPace __asm__("pace");
    if (!CtrBench_paceCutDue()) {
        __real_CtrPacer_frameEnded(gpuMs);
        return;
    }
    uint64_t end = svcGetSystemTick() - cutPace.endTick;
    uint64_t gpuWait = CtrGpu_takeWaitTicks();
    LightLock_Lock(&cutPace.lock);
    cutPace.stats.gpuMs += gpuMs;
    if (gpuMs > cutPace.stats.gpuMaxMs) cutPace.stats.gpuMaxMs = gpuMs;
    LightLock_Unlock(&cutPace.lock);
    paceCut(true, end, gpuWait);
}

// An unshown frame's cut (its slot wait set pace.skipping; CtrRenderer_endFrame calls no CtrPacer_frameEnded for it).
__attribute__((noinline, noclone, noipa, section(".text_pacealign"))) void __wrap_CtrPacer_frameBegun(void) {
    extern __typeof__(pace) cutPace __asm__("pace");
    __real_CtrPacer_frameBegun();
    if (cutPace.skipping && CtrBench_paceCutDue()) paceCut(false, 0, 0);
}
#endif

// heldslow (UNDERTALE only, CTRPORT_HELDSLOW): a record of each game-screen
// image that stayed up longer than its frames' slots planned, printed by z_heldslow.c every [perf] window.
// - The frame's hand-over to the GPU (CtrHeldslow_transfer: ctr_gpu_queue.c's C3D_FrameEnd calls it by name for each
//   screen's display transfer, on the main thread, after the frame before is done) notes, for the game screen, the
//   frame (main.c's liveRunner, read by a function appended there), its room, and the vblanks its predecessor was
//   planned to stay up: the slot length (the larger of this frame's and the last handed-over one's) times the slots
//   since, counting the unshown frames the pacer meant (CtrPacer_skipSlot's half rate, counted as ctr_renderer.c's
//   call comes here by name; every step at Auto's levels, which show by a beat), and at Auto's levels the vblank a
//   beat moved this frame (CtrPacer_frameEnding's due, one past its slot) less the one it moved the frame before. A
//   frame skip's catch-up, a late frame, a room change's unshown frame and its load are not planned, so they make
//   records. All of it is read then, on the main thread, never from the main thread's state when the GPU is done:
//   by then the main thread may be in the next frame.
// - The frames' swap (CtrScreens_pacerSwap, wrapped: ctr_argui.c's branch to it is the only caller), when the GPU is
//   done with the frame, takes that note for the flip that shows it (the next hand-over comes only after this swap).
//   A swap with no new hand-over since the last has no plan and makes no record.
// - The flips (this file's calls of __real_gfxScreenSwapBuffers, pointed here by name in CMakeLists.txt) compare the
//   game screen's flip totals with the last: one counted flip more, and the vblanks it added (how long the image it
//   replaces stayed up) over plan, is a record. The totals count nothing across a suspend or a screen change, so
//   those make none. The flips run with the lock held.
// State on the heap (allocated at the first game-screen hand-over); one pointer in the late data (4 bytes).
#ifdef CTRPORT_HELDSLOW
#include <stdlib.h>
#include "runner.h"
#include "ctr_startup_clock.h"
#include "z_heldslow.h"

#define HS_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_heldslow")))

typedef struct {
    // Latest transfer and swap tags, plus Old's pending and prior adopted tags.
    uint32_t pendFrame, shownFrame, priorFrame, adoptPlanned, adoptFrame;
    int16_t pendRoom, shownRoom, priorRoom, adoptRoom;
    uint32_t pendPlanned;
    // The game screen's flip totals at its last flip.
    uint32_t flips;
    uint64_t sum;
    // The last hand-over's note (main thread; read by the swap after it): its frame, room and plan, and its count.
    uint32_t subFrame, subPlanned, subSeq, takenSeq;
    int16_t subRoom;
    // Main thread only: pace.frameIndex, the slot length, Auto's levels and the vblank its beat moved the frame, at the
    // last hand-over; and CtrPacer_skipSlot's unshown frames since.
    uint32_t subIndex, subLength, subAdj, skips;
    bool subLevel;
    uint32_t heldCount, heldMore;
    // Whether a flip of the game screen has come by since the state was made (the frame on it is known).
    bool primed;
    bool adoptTagged, priorTagged;
    CtrHeldRecord held[CTR_HELD_RECORDS];
    // G2 (main thread only): the ticks at this frame's step, draw, audio and present marks; the slot start seen at the
    // last wait mark and that mark's tick; the slow frames kept since the last take, and how many more.
    uint64_t tick[4], seenSlot, lastWait;
    uint32_t slowCount, slowMore;
    // The suspends, sleeps and their ends (CtrHeldslow_onApt, the APT thread or the main one) and the count at the last
    // wait mark; the hook's cookie.
    uint32_t pauses, seenPauses;
    aptHookCookie aptCookie;
    CtrSlowRecord slow[CTR_SLOW_RECORDS];
    // The bottom's count (ctr_gpu_queue.c's appended code, either thread, under the GPU queue's lock; atomic for the
    // take): its transfers into the buffer on screen let through outside its blank, dlgblank's forced goes, and
    // whether it gave up holding them for the session.
    uint32_t bottomOutside, bottomForced;
    bool bottomGaveUp;
    // movehold (the end of this file; under the pacer's lock): at the game screen's last counted-from flip, its shown
    // vblank, the flip totals, the suspend/sleep count, which screen it was, and whether these are set.
    bool mhValid;
    uint8_t mhGame;
    uint32_t mhShown, mhFlips, mhPauses;
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
    int32_t sansWatchRoom; // room index + 1, 0 when inactive
    uint32_t sansEntered, sansShownFrame, sansShownAt;
#endif
#ifdef CTRPORT_PLAY_TEST_BOOT
    uint32_t pendSeq, playWorkFrame, playWorkSeq, adoptSeq;
    CtrHeldTiming playWork;
    bool playWorkValid;
    CtrHeldTimingQueue* playQueue;
#endif
} CtrHeldslowState;

// NULL until the first game-screen swap; 1 if that allocation failed (nothing is recorded then).
CtrHeldslowState* CtrHeldslow_state __attribute__((section(".data.heldslow_late"))) = NULL;
Runner* CtrHeldslow_liveRunner(void); // main.c's liveRunner (its appended late text)
#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
void CtrHeldslow_realSwap(gfxScreen_t screen, bool hasStereo) __asm__("CtrSansMusic_finalSwap");
#elif defined(ENABLE_WAD16)
void CtrHeldslow_realSwap(gfxScreen_t screen, bool hasStereo) __asm__("CtrTap_finalSwap");
#else
void CtrHeldslow_realSwap(gfxScreen_t screen, bool hasStereo) __asm__("__real_gfxScreenSwapBuffers");
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_fpsbox.h"

// The queue lock publishes this hand-over to the enabled FPS observer. A
// reused image can have a new submission sequence and the same game step.
__attribute__((noinline, noipa, optimize("Os"), section(".text_fpshonest")))
bool CtrFpsbox_submission(uint32_t* sequence, uint32_t* step) {
    extern __typeof__(CtrHeldslow_state) fpsHandOver __asm__("CtrHeldslow_state");
    const CtrHeldslowState* s = fpsHandOver;
    if (s == NULL || s == (CtrHeldslowState*) 1 || s->subRoom < 0) return false;
    *sequence = s->subSeq;
    *step = s->subFrame;
    return true;
}
#endif
void __real_CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo);
void __wrap_CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo);
void CtrHeldslow_swap(gfxScreen_t screen, bool hasStereo);
void CtrHeldslow_skipSlot(void);

void CtrHeldslow_transfer(C3D_FrameBuf* frameBuf, gfxScreen_t screen, gfx3dSide_t side, u32 transferFlags);
void CtrHeldslow_onApt(APT_HookType hook, void* param);

#ifdef CTRPORT_PLAY_TEST_BOOT
#define HS_PLAY __attribute__((noinline, noipa, optimize("Os"), section(".text_held_timing")))
static inline uint16_t playTenths(double ms) {
    double tenths = ms * 10.0 + 0.5;
    return tenths >= UINT16_MAX ? UINT16_MAX : (uint16_t) tenths;
}

HS_PLAY void CtrHeldslow_playWork(double stepMs, double drawMs) {
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s == NULL || s == (CtrHeldslowState*) 1 || s->playQueue == NULL) return;
    Runner* runner = CtrHeldslow_liveRunner();
    if (runner == NULL) return;
    s->playWorkFrame = (uint32_t) runner->frameCount;
    s->playWork.step = playTenths(stepMs);
    s->playWork.draw = playTenths(drawMs);
    s->playWorkValid = true;
}

HS_PLAY CtrHeldTimingQueue* CtrHeldslow_playQueue(void) {
    CtrHeldslowState* s = CtrHeldslow_state;
    return s == NULL || s == (CtrHeldslowState*) 1 ? NULL : s->playQueue;
}

// Bind Step/Draw to a submission sequence. The runner's frame number can be reused across sessions.
HS_PLAY void CtrHeldslow_playSubmission(void) {
    CtrHeldTimingQueue* queue = CtrHeldslow_playQueue();
    if (queue == NULL) return;
    CtrHeldslowState* s = CtrHeldslow_state;
    queue->active.seq = s->playWorkSeq;
    queue->active.timing = s->playWork;
    s->playWorkSeq = 0;
}
#endif

// The main thread's hand-over of a frame's display transfer (C3D_FrameEnd, after its wait for the frame before): for
// the game screen's (left) one, the frame's note. The state is made at the first.
HS_CODE void CtrHeldslow_transfer(C3D_FrameBuf* frameBuf, gfxScreen_t screen, gfx3dSide_t side, u32 transferFlags) {
    extern __typeof__(pace) hsPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    if (screen == (gfxScreen_t) CtrScreens_pacerGame && side == GFX_LEFT && hsPace.ready &&
        s != (CtrHeldslowState*) 1) {
        uint32_t length = hsPace.slotLength;
        if (s == NULL) {
            s = calloc(1, sizeof(*s));
            if (s != NULL) {
                LightLock_Lock(&hsPace.lock);
                s->flips = hsPace.flipTotals.flips;
                s->sum = hsPace.flipTotals.sum;
                LightLock_Unlock(&hsPace.lock);
                s->subIndex = hsPace.frameIndex - 1;
                s->subLength = length;
                s->shownRoom = s->pendRoom = s->subRoom = s->priorRoom = s->adoptRoom = -1;
#ifdef CTRPORT_PLAY_TEST_BOOT
                // Allocate once on the main thread before publishing the state. Failure leaves ordinary hold logging on.
                s->playQueue = calloc(1, sizeof(*s->playQueue));
#endif
                __atomic_store_n(&CtrHeldslow_state, s, __ATOMIC_RELEASE);
                // As the other hooks made after start-up (z_sleepflush.c's): no parameter; the hook reads the state.
                aptHook(&s->aptCookie, CtrHeldslow_onApt, NULL);
            } else {
                __atomic_store_n(&CtrHeldslow_state, (CtrHeldslowState*) 1, __ATOMIC_RELEASE);
            }
        }
        if (s != NULL) {
            uint32_t slot = length > s->subLength ? length : s->subLength;
            // Auto's levels: the vblank the beat moved this frame's due (CtrPacer_frameEnding), at most one.
            uint32_t adj = hsPace.levelMode && hsPace.frameDue - hsPace.slotStart - length == 1u ? 1u : 0u;
            uint32_t planned = hsPace.levelMode || s->subLevel
                                   ? slot * (hsPace.frameIndex - s->subIndex) + adj - s->subAdj
                                   : slot * (1 + s->skips);
            if (1 > (int32_t) planned) planned = 1;
            Runner* runner = CtrHeldslow_liveRunner();
            s->subPlanned = planned;
            s->subFrame = runner != NULL ? (uint32_t) runner->frameCount : 0;
            s->subRoom = runner != NULL ? (int16_t) runner->currentRoomIndex : -1;
            s->subIndex = hsPace.frameIndex;
            s->subLength = length;
            s->subLevel = hsPace.levelMode;
            s->subAdj = adj;
            s->skips = 0;
#ifdef CTRPORT_PLAY_TEST_BOOT
            s->playWorkSeq = s->playWorkValid && runner != NULL && s->playWorkFrame == s->subFrame ? s->subSeq + 1u : 0;
            s->playWorkValid = false;
#endif
            // The GPU queue's lock (taken after this, before the GPU has the frame) hands it to the swap's thread.
            __atomic_store_n(&s->subSeq, s->subSeq + 1u, __ATOMIC_RELEASE);
        }
    }
    C3D_FrameBufTransfer(frameBuf, screen, side, transferFlags);
}

// When the GPU is done with a frame (its queue's finish, the GSP thread): the game screen's swap takes its note.
HS_CODE void __wrap_CtrScreens_pacerSwap(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) hsPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    if (screen == (gfxScreen_t) CtrScreens_pacerGame && hsPace.ready && s != NULL && s != (CtrHeldslowState*) 1) {
        uint32_t seq = __atomic_load_n(&s->subSeq, __ATOMIC_ACQUIRE);
        // Read by the flip under the pacer's lock, which the swap takes before any flip of this frame.
        if (seq != s->takenSeq) {
            s->takenSeq = seq;
            s->pendPlanned = s->subPlanned;
            s->pendFrame = s->subFrame;
            s->pendRoom = s->subRoom;
#ifdef CTRPORT_PLAY_TEST_BOOT
            s->pendSeq = seq;
#endif
        } else {
            s->pendPlanned = UINT32_MAX;
        }
    }
    __real_CtrScreens_pacerSwap(screen, hasStereo);
}

// APT's suspends, sleeps and their ends, on the main thread (libctru apt.o: aptMainLoop+0x8 > aptHandleSleep, aptJump-
// ToHomeMenu+0xd0 > aptWaitForWakeUp; aptEventHandler runs no hook): G2 counts no frame they fall in (CtrHeldslow_mark).
HS_CODE void CtrHeldslow_onApt(APT_HookType hook, void* param) {
    (void) param;
    CtrHeldslowState* s = CtrHeldslow_state;
    if (hook != APTHOOK_ONEXIT && s != NULL && s != (CtrHeldslowState*) 1) {
        __atomic_fetch_add(&s->pauses, 1u, __ATOMIC_RELEASE);
    }
}

HS_CODE void CtrHeldslow_skipSlot(void) {
    CtrPacer_skipSlot();
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s != NULL && s != (CtrHeldslowState*) 1) s->skips++;
}

// The flips' way in (CtrHeldslow_swap, the name CMake gives this file's __real_gfxScreenSwapBuffers calls) is one
// assembler branch to the body: to the compiler this file's flips still call an outside function, as before. A call to
// a function defined here would change the order the compiler emits this file's own functions in, and move them.
#ifdef __3DS__
__asm__(".pushsection .text_heldslow,\"ax\",%progbits\n.global CtrHeldslow_swap\n.type CtrHeldslow_swap,%function\n"
        "CtrHeldslow_swap:\n\tb CtrHeldslow_swapBody\n.size CtrHeldslow_swap,4\n.popsection\n");
#endif
void CtrHeldslow_swapBody(gfxScreen_t screen, bool hasStereo);
#ifdef CTRPORT_DRAWBASE_PMU
void DrawBase_flip(uint32_t shown, uint32_t replacedBy, int32_t room, uint32_t fromVblank, uint32_t vblanks);
#endif
// Record at the point the interval is counted: latched adoption tags on Old, swap tags elsewhere.
static inline __attribute__((always_inline)) void hsRecord(CtrHeldslowState* s, uint32_t from, uint32_t vblanks) {
    uint32_t planned = PACER_ADOPTS ? s->adoptPlanned : s->pendPlanned;
    uint32_t frame = PACER_ADOPTS ? s->adoptFrame : s->pendFrame;
    int16_t room = PACER_ADOPTS ? s->adoptRoom : s->pendRoom;
    uint32_t priorFrame = PACER_ADOPTS ? s->priorFrame : s->shownFrame;
    int16_t priorRoom = PACER_ADOPTS ? s->priorRoom : s->shownRoom;
#ifdef CTRPORT_DRAWBASE_PMU
    DrawBase_flip(priorFrame, planned == UINT32_MAX ? 0 : frame, priorRoom, from, vblanks);
#endif
    if (vblanks > planned) {
        if (CTR_HELD_RECORDS > s->heldCount) {
            CtrHeldRecord* r = &s->held[s->heldCount++];
            r->frame = frame;
            r->room = room;
            r->shownFrame = priorFrame;
            r->shownRoom = priorRoom;
            r->fromVblank = from;
            r->vblanks = vblanks > 0xFFFFu ? 0xFFFFu : (uint16_t) vblanks;
            r->planned = planned > 0xFFFFu ? 0xFFFFu : (uint16_t) planned;
            r->ms = (uint32_t) (CtrStartup_elapsedUs() / 1000u);
#ifdef CTRPORT_PLAY_TEST_BOOT
            r->replacementSeq = PACER_ADOPTS ? s->adoptSeq : s->pendSeq;
#endif
        } else {
            s->heldMore++;
        }
    }
}

#if PACER_ADOPTS
#ifdef CTRPORT_BENCH_ADOPT
// Store the actual counted adoption, not the swap or a sample of the main thread's frame.
// Consecutive same-screen, same-duration gameplay flips extend a run. No allocation, I/O or unlocked writers.
typedef struct {
    uint32_t serial, source, replacement, edge, duration, screen, count;
} BenchAdoptRun;
static const char benchAdoptRunLine[] = "[bench-adopt/v1] run %lu %lu %lu %lu %lu %lu %lu\n";
static struct {
    BenchAdoptRun runs[1024];
    uint32_t count;
    bool armed, frozen, lost;
} benchAdopt;

static HS_CODE void benchAdoptRecord(uint32_t source, uint32_t replacement, uint32_t edge, uint32_t duration) {
    if (benchAdopt.frozen) return;
    uint32_t serial = pace.flipTotals.flips, screen = pace.adoptScreen;
    if (benchAdopt.armed && benchAdopt.count != 0) {
        BenchAdoptRun* run = &benchAdopt.runs[benchAdopt.count - 1];
        if (source != 0 && run->source != 0 && replacement != 0 && run->replacement != 0 &&
            serial == run->serial + run->count && source == run->source + run->count &&
            replacement == run->replacement + run->count && screen == run->screen &&
            duration == run->duration && edge == run->edge + duration * run->count) {
            run->count++;
            return;
        }
    }
    if (!benchAdopt.armed) benchAdopt.count = 0; // retain one anchor before the opening snapshot
    if (benchAdopt.count == sizeof(benchAdopt.runs) / sizeof(benchAdopt.runs[0])) {
        benchAdopt.lost = true;
        return;
    }
    benchAdopt.runs[benchAdopt.count++] = (BenchAdoptRun) {serial, source, replacement, edge, duration, screen, 1};
}

void CtrBenchAdopt_arm(void) {
    LightLock_Lock(&pace.lock);
    benchAdopt.armed = true;
    LightLock_Unlock(&pace.lock);
}

void CtrBenchAdopt_dump(void) {
    if (!pace.ready) return;
    LightLock_Lock(&pace.lock);
    // Once: a later wrapped exit call must not repeat the runs after their end record.
    const uint32_t count = benchAdopt.armed && !benchAdopt.frozen ? benchAdopt.count : 0;
    const bool lost = benchAdopt.lost;
    benchAdopt.frozen = true;
    LightLock_Unlock(&pace.lock);
    if (count == 0) return;
    for (uint32_t i = 0; i < count; i++) {
        const BenchAdoptRun* run = &benchAdopt.runs[i];
        logInfo(benchAdoptRunLine, (unsigned long) run->serial, (unsigned long) run->source,
                (unsigned long) run->replacement, (unsigned long) run->edge, (unsigned long) run->duration,
                (unsigned long) run->screen, (unsigned long) run->count);
    }
    logInfo("[bench-adopt/v1] end %lu %u\n", (unsigned long) count, (unsigned) lost);
}
#endif
// Under the pacer's lock. A raw handover swap never tags an adoption.
static HS_CODE void hsAdoptTag(void) {
    CtrHeldslowState* s = __atomic_load_n(&CtrHeldslow_state, __ATOMIC_ACQUIRE);
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
    s->adoptTagged = true;
    s->adoptFrame = s->pendFrame;
    s->adoptRoom = s->pendRoom;
    s->adoptPlanned = s->pendPlanned;
#ifdef CTRPORT_PLAY_TEST_BOOT
    s->adoptSeq = s->pendSeq;
#endif
}

static HS_CODE void hsAdopted(uint32_t from, uint32_t vblanks) {
    CtrHeldslowState* s = __atomic_load_n(&CtrHeldslow_state, __ATOMIC_ACQUIRE);
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
#ifdef CTRPORT_BENCH_ADOPT
    if (vblanks != 0) {
        bool tagged = s->adoptTagged && s->priorTagged && s->adoptPlanned != UINT32_MAX;
        benchAdoptRecord(tagged ? s->priorFrame : 0, tagged ? s->adoptFrame : 0, from + vblanks, vblanks);
    }
#endif
    if (s->adoptTagged && s->priorTagged && vblanks != 0) hsRecord(s, from, vblanks);
    s->priorFrame = s->adoptFrame;
    s->priorRoom = s->adoptRoom;
    s->priorTagged = s->adoptTagged;
    s->adoptTagged = false;
}
#endif

// Main initializes the pacer before graphics startup. Wrapped game-screen swaps can count during loading.
HS_CODE void CtrHeldslow_swapBody(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) hsPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s != NULL && s != (CtrHeldslowState*) 1 && screen == (gfxScreen_t) CtrScreens_pacerGame) {
        if (!PACER_ADOPTS) {
            uint32_t flips = hsPace.flipTotals.flips;
            uint64_t sum = hsPace.flipTotals.sum;
            uint32_t vblanks = (uint32_t) (sum - s->sum);
            if (s->primed && flips == s->flips + 1) hsRecord(s, hsPace.lastShown - vblanks, vblanks);
            s->flips = flips;
            s->sum = sum;
        }
        s->shownFrame = s->pendFrame;
        s->shownRoom = s->pendRoom;
        s->primed = true;
    }
    CtrHeldslow_realSwap(screen, hasStereo);
}

#if defined(ENABLE_WAD16) && defined(CTRPORT_HAVE_TREMOR)
#define SANS_SWAP_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_sansmusic")))
void CtrTap_finalSwap(gfxScreen_t screen, bool hasStereo);
void CtrSansMusic_finalSwap(gfxScreen_t screen, bool hasStereo);
void CtrSansMusic_watch(int32_t room, uint32_t entered);
bool CtrSansMusic_battleShown(int32_t room, uint32_t current);

SANS_SWAP_CODE void CtrSansMusic_watch(int32_t room, uint32_t entered) {
    extern __typeof__(pace) shownPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
    LightLock_Lock(&shownPace.lock);
    s->sansWatchRoom = room + 1;
    s->sansEntered = entered;
    s->sansShownFrame = 0;
    LightLock_Unlock(&shownPace.lock);
}

// The game-screen pacer holds its lock through the flip. Wait for a tagged packet that can be accepted by GSP;
// a pending packet, a hand-over, or a frame from a previous visit cannot be the battle's first presentation.
SANS_SWAP_CODE void CtrSansMusic_finalSwap(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) shownPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    bool witness = s != NULL && s != (CtrHeldslowState*) 1 && s->sansWatchRoom != 0 &&
                   s->sansShownFrame == 0 && s->sansWatchRoom == s->shownRoom + 1 &&
                   s->sansEntered < s->shownFrame && s->pendPlanned != UINT32_MAX &&
                   screen == (gfxScreen_t) CtrScreens_pacerGame && shownPace.lastShownValid &&
                   !gspIsPresentPending(screen);
    CtrTap_finalSwap(screen, hasStereo);
    if (witness) {
        s->sansShownAt = shownPace.lastShown;
        s->sansShownFrame = s->shownFrame;
    }
}

SANS_SWAP_CODE bool CtrSansMusic_battleShown(int32_t room, uint32_t current) {
    extern __typeof__(pace) shownPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s == NULL || s == (CtrHeldslowState*) 1) return false;
    LightLock_Lock(&shownPace.lock);
    bool shown = s->sansWatchRoom == room + 1 && s->sansShownFrame != 0 && s->sansShownFrame <= current &&
                 (int32_t) (C3D_FrameCounter(0) - s->sansShownAt) >= 0;
    LightLock_Unlock(&shownPace.lock);
    return shown;
}
#endif

HS_CODE uint32_t CtrHeldslow_takeHeld(CtrHeldRecord* out, uint32_t* more) {
    extern __typeof__(pace) hsPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    *more = 0;
    if (s == NULL || s == (CtrHeldslowState*) 1) return 0;
    LightLock_Lock(&hsPace.lock);
    uint32_t count = s->heldCount;
    memcpy(out, s->held, count * sizeof(*out));
    *more = s->heldMore;
    s->heldCount = s->heldMore = 0;
    LightLock_Unlock(&hsPace.lock);
    return count;
}

// heldslow, slow frames: a record of each frame whose main thread took over 33.4 ms, from
// its slot's start (pace.slotTick, the pacer's own "main" time) to the next frame's wait, split at main.c's watchdog
// marks (its calls of CtrWatchdog_mark come here by name, CMakeLists.txt): before the step, the step, the draw, audio
// and the room change, present and the frame's end. A frame that waited for no slot (CtrPacer_skipSlot's half rate
// keeps slotTick) counts from the last frame's wait. A frame a suspend (the HOME Menu) or a sleep falls in makes no
// record: an APT hook (registered with the state) counts them. Printed with the held images (z_heldslow.c); kept in
// the same state. Four ticks a frame at the step, draw, audio and present marks and one at the wait;
// CTRPORT_SLOWLOG_ONETICK keeps only the wait's (the frame's total, no parts).
#include "ctr_watchdog.h"

void CtrHeldslow_mark(const char* phase);

static HS_CODE uint16_t slowTenths(uint64_t ticks) {
    uint64_t tenths = ticks * 10u / (uint64_t) CPU_TICKS_PER_MSEC;
    return tenths >= CTR_SLOW_UNKNOWN ? (uint16_t) (CTR_SLOW_UNKNOWN - 1u) : (uint16_t) tenths;
}

HS_CODE void CtrHeldslow_mark(const char* phase) {
    extern __typeof__(pace) hsPace __asm__("pace");
    CtrWatchdog_mark(phase);
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
    char c = phase[0];
#ifndef CTRPORT_SLOWLOG_ONETICK
    if (c == 's' && phase[1] == 't') { s->tick[0] = svcGetSystemTick(); return; } // "step"
    if (c == 'd') { s->tick[1] = svcGetSystemTick(); return; }                    // "draw"
    if (c == 'a') { s->tick[2] = svcGetSystemTick(); return; }                    // "audio update"
    if (c == 'p') { s->tick[3] = svcGetSystemTick(); return; }                    // "present"
#endif
    if (c != 'w') return;                                                          // "wait for frame"
    uint64_t now = svcGetSystemTick();
    uint64_t slot = hsPace.slotTick;
    uint64_t start = slot != s->seenSlot ? slot : s->lastWait;
    s->seenSlot = slot;
    s->lastWait = now;
    // A suspend (the HOME Menu), a sleep or their end since the last wait: the time blocked in them is no frame's
    // work, so this frame makes no record. The next counts from its own slot or this wait, after them.
    uint32_t pauses = __atomic_load_n(&s->pauses, __ATOMIC_ACQUIRE);
    if (pauses != s->seenPauses) {
        s->seenPauses = pauses;
        return;
    }
    if (start == 0) return;
    uint64_t busy = now - start;
    if ((uint64_t) (33.4 * CPU_TICKS_PER_MSEC) >= busy) return;
    if (CTR_SLOW_RECORDS > s->slowCount) {
        CtrSlowRecord* r = &s->slow[s->slowCount++];
        Runner* runner = CtrHeldslow_liveRunner();
        r->frame = runner != NULL ? (uint32_t) runner->frameCount : 0;
        r->room = runner != NULL ? (int16_t) runner->currentRoomIndex : -1;
        r->ms = (uint32_t) (CtrStartup_elapsedUs() / 1000u);
        r->tenths[0] = slowTenths(busy);
#ifndef CTRPORT_SLOWLOG_ONETICK
        // Each part only if its marks came in order this frame (a tick before the start is an earlier frame's).
        uint64_t at[6] = { start, s->tick[0], s->tick[1], s->tick[2], s->tick[3], now };
        for (int i = 0; 5 > i; i++) {
            r->tenths[1 + i] = at[i] >= start && at[i + 1] >= at[i] ? slowTenths(at[i + 1] - at[i]) : CTR_SLOW_UNKNOWN;
        }
#else
        for (int i = 0; 5 > i; i++) r->tenths[1 + i] = CTR_SLOW_UNKNOWN;
#endif
    } else {
        s->slowMore++;
    }
}

HS_CODE uint32_t CtrHeldslow_takeSlow(CtrSlowRecord* out, uint32_t* more) {
    CtrHeldslowState* s = CtrHeldslow_state;
    *more = 0;
    if (s == NULL || s == (CtrHeldslowState*) 1) return 0;
    uint32_t count = s->slowCount;
    memcpy(out, s->slow, count * sizeof(*out));
    *more = s->slowMore;
    s->slowCount = s->slowMore = 0;
    return count;
}

// The bottom's count: from ctr_gpu_queue.c's appended code, after dlgblank let a transfer into the bottom's shown buffer
// through without its blank (a forced go, or any go once it gave up), and for z_heldslow.c's line.
HS_CODE void CtrHeldslow_noteBottom(bool forced, bool outside, bool gaveUp) {
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
    if (outside) __atomic_fetch_add(&s->bottomOutside, 1u, __ATOMIC_RELAXED);
    if (forced) __atomic_fetch_add(&s->bottomForced, 1u, __ATOMIC_RELAXED);
    if (gaveUp) __atomic_store_n(&s->bottomGaveUp, true, __ATOMIC_RELAXED);
}

HS_CODE void CtrHeldslow_takeBottom(uint32_t* outside, uint32_t* forced, bool* gaveUp) {
    CtrHeldslowState* s = CtrHeldslow_state;
    *outside = *forced = 0;
    *gaveUp = false;
    if (s == NULL || s == (CtrHeldslowState*) 1) return;
    *outside = __atomic_exchange_n(&s->bottomOutside, 0u, __ATOMIC_RELAXED);
    *forced = __atomic_exchange_n(&s->bottomForced, 0u, __ATOMIC_RELAXED);
    *gaveUp = __atomic_load_n(&s->bottomGaveUp, __ATOMIC_RELAXED);
}
#else
#endif // CTRPORT_HELDSLOW

// ===[ movehold: the game picture a screen move kept up, counted as its frame's ]===
//
// (UNDERTALE only, late code.) A screen move (ctr_renderer.c's two moves, at an Options toggle) rebases the pacer to the
// new game screen's vblanks (__wrap_CtrPacer_setGameScreen), which clears lastShownValid. The first frame flipped on
// the new screen then counted nothing. So the picture that stayed up across the move, from its last flip on the old
// screen to that first one (CtrScreens_pacerShow's handover presents of it in between), was in no [pace] bucket and
// made no [held] record (bstoggle: frame 900, 75 ms, 0 counted flips at 901).
// - Every swap from this file's flips comes here first: CMake points this file's __real_gfxScreenSwapBuffers here, and
//   this goes on to heldslow's CtrHeldslow_swap. Non-Old counts before the swap; Old counts at adoption.
//   Both hold the pacer's lock once it is ready.
// - Non-Old keeps the screen, predicted shown vblank, flip totals and pauses at the last swap.
//   Old rebases its observed adoption in CtrFramelead_presented instead.
// - The first game flip after a rebase has lastShownValid again, unchanged totals, a different game screen and no
//   suspend or sleep since. Its interval runs from the kept vblank, moved to the new screen's count by the two screens'
//   frame counters now (as the rebase moves the schedule), to this flip's. It goes into the window's shown buckets and
//   the flip totals as flip() would count it, before heldslow's swap reads them: so a move that kept the picture up
//   past its slot makes a [held] record, and [pace] shows it in its buckets.
// - pacerShow's handover presents are part of that interval, not frames: lastShownValid is clear while they run.
// - Counting only: lastShown, lastShownValid and the schedule are untouched. The totals' readers (bench, fpsbox,
//   spikerec, rosalina's log, heldslow) only report. A move with no heldslow state (before the first game hand-over,
//   or a failed allocation) counts nothing, as before.
// State: 16 bytes at the end of heldslow's heap state; no late data.
#ifdef CTRPORT_HELDSLOW
#define MH_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text.movehold_late")))
void CtrMovehold_swapBody(gfxScreen_t screen, bool hasStereo);
// The flips' way in, as heldslow's: one assembler branch, so to the compiler this file's flips still call an outside
// function and its own functions keep their order.
#ifdef __3DS__
__asm__(".pushsection .text.movehold_late,\"ax\",%progbits\n.global CtrMovehold_swap\n.type CtrMovehold_swap,%function\n"
        "CtrMovehold_swap:\n\tb " CTR_MOVEHOLD_SWAP_TARGET "\n.size CtrMovehold_swap,4\n.popsection\n");
#endif

// countFlip's sums, kept here so the flips' own calls of it compile as before.
static MH_CODE void moveHoldCount(CtrFlipStats* f, uint32_t vblanks) {
    f->count[vblanks > CTR_FLIP_BUCKETS ? CTR_FLIP_BUCKETS - 1 : vblanks - 1]++;
    f->flips++;
    f->sum += vblanks;
    f->sumSq += (uint64_t) vblanks * vblanks;
}

// Wrapped swaps take the pacer lock during loading too. The loading screen swaps the top buffer directly.
MH_CODE void CtrMovehold_swapBody(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) mhPace __asm__("pace");
    CtrHeldslowState* s = CtrHeldslow_state;
    uint8_t game = CtrScreens_pacerGame;
    if (!PACER_ADOPTS && s != NULL && s != (CtrHeldslowState*) 1 && mhPace.ready && mhPace.lastShownValid &&
        screen == (gfxScreen_t) game) {
        uint32_t pauses = __atomic_load_n(&s->pauses, __ATOMIC_ACQUIRE);
        uint32_t flips = mhPace.flipTotals.flips;
        if (s->mhValid && game != s->mhGame && flips == s->mhFlips && pauses == s->mhPauses) {
            uint32_t from = s->mhShown + (__real_C3D_FrameCounter((int) game) - __real_C3D_FrameCounter((int) s->mhGame));
            uint32_t vblanks = mhPace.lastShown - from;
            if (vblanks > 0u && 0x10000u > vblanks) {
                mhPace.stats.shown[vblanks >= 4u ? 3u : vblanks - 1u]++;
                moveHoldCount(&mhPace.stats.flips, vblanks);
                moveHoldCount(&mhPace.flipTotals, vblanks);
                if (mhPace.levelMode) {
                    moveHoldCount(&mhPace.levelTotals.flips[mhPace.flipLevel], vblanks);
                    if (vblanks > mhPace.levelTotals.maxVblanks[mhPace.flipLevel]) {
                        mhPace.levelTotals.maxVblanks[mhPace.flipLevel] = vblanks;
                    }
                }
                flips++;
            }
        }
        s->mhShown = mhPace.lastShown;
        s->mhFlips = flips;
        s->mhPauses = pauses;
        s->mhGame = game;
        s->mhValid = true;
    }
    CtrHeldslow_swap(screen, hasStereo);
}
#endif // CTRPORT_HELDSLOW (movehold)

// ===[ bottomflip: the second screen's held flip on its own vblank, and both screens' real shown counts ]===
//
// (UNDERTALE only, late code; docs/3ds-hardware-2.md, "The bottom screen's held flip".)
// With the game on top, a frame that also flips a double-buffered bottom screen has both flips held for the slot's
// last vblank when it is done before it, and the top's vblank callback let both go
// (releaseHeld). GSP applies a present at its own screen's vblank, and VBlank1 comes 0.02-1.36 ms after VBlank0
// (docs/3ds-hardware.md, "Both screens' vblanks fire together"). So a held bottom flip mostly beat GSP's VBlank1 and
// showed one vblank early, now and then lost and showed on time, while a frame done after that vblank (not held)
// showed on time too: whenever frames moved between held and not held, the bottom screen showed frames for 3 then 1
// vblanks while the top kept 2/2/2. The pacer counts only the game screen's flips, so no [pace] or [held] line saw it.
// - A held bottom flip let go from the top's vblank callback (the GSP event thread, the game on top) is kept here and
//   presented from the bottom's own vblank callback, which runs right after: it shows a vblank later, with the top's.
//   Until then the bottom reads as present-pending, so nothing writes its buffers (the GPU queue's transfers,
//   bottompaint's copy and every screen-ready wait ask gspIsPresentPending, through the pacer or directly). Forced
//   releases on other threads (the next frame's frame end, suspend) present at once, as before. A newer present
//   for the bottom replaces a kept one.
// - Each screen's presents are counted, and at each bottom vblank a present no longer pending has been shown: the
//   vblanks it stayed up (1/2/3/4+), judder (an interval 2 or more from the one before, a 3-then-1 pair) and presents
//   replaced before they showed. One [screens] line per [pace] window that showed anything on the bottom screen. The
//   top's counts are the real ones that the pacer's inferred shown counts stand for.
// - Main starts the pacer before graphics startup. During renderer setup the bottomflip wrapper allocates its
//   state before the first frame. One late-data pointer holds it. If allocation fails, the usual presents continue.
//   (Made at the first [pace] window instead, the state would not cover the first window's frames.)
// Hooks are link wraps: gspPresentBuffer and gspIsPresentPending (libctru), the bottom's vblank callback's lock call
// (CtrBottomPaint_vblank1Lock, ctr_gpu_queue.c's onVBlank1, after it counts the vblank), CtrGpu_takePaceStats
// (CtrPacer_logStats's call, for the line) and CtrPacer_init (called by CtrPacer_rendererInit for the state; DELTARUNE's
// pixfix wraps it there, and this is UNDERTALE only). No existing body changes.
#if defined(CTRPORT_BOTTOMFLIP) && defined(__3DS__)
#include <stdlib.h>
#define BF_CODE __attribute__((noinline, optimize("Os"), section(".text.bottomflip_late")))
#define BF_CONST __attribute__((aligned(4), section(".rodata.bottomflip_in_text")))

#include "z_bottomflip.h" // CtrBfCounts, CtrBfState (the fight gallery's trace reads the counts too)
// main's numbering again, after the struct block moved to z_bottomflip.h

// NULL until the pacer starts; 1 if that allocation failed.
CtrBfState* CtrBottomflip_state __attribute__((section(".data.bottomflip_late"))) = NULL;

static const char bfLine[] BF_CONST =
    "[screens] top shown for 1/2/3/4+ vblanks %lu/%lu/%lu/%lu, judder %lu, replaced %lu, single buffer %lu; bottom shown "
    "for 1/2/3/4+ vblanks %lu/%lu/%lu/%lu, judder %lu, replaced %lu, single buffer %lu; %lu held bottom flips moved to its vblank\n";

static inline CtrBfState* bfReady(void) {
    CtrBfState* s = CtrBottomflip_state;
    return s == NULL || s == (CtrBfState*) 1 ? NULL : s;
}

bool __real_gspIsPresentPending(unsigned screen);
bool __wrap_gspIsPresentPending(unsigned screen);
BF_CODE bool __wrap_gspIsPresentPending(unsigned screen) {
    CtrBfState* s = bfReady();
    if (s != NULL && screen == GFX_BOTTOM && __atomic_load_n(&s->kept, __ATOMIC_ACQUIRE)) return true;
    return __real_gspIsPresentPending(screen);
}

bool __real_gspPresentBuffer(unsigned screen, unsigned swap, const void* fb_a, const void* fb_b, u32 stride, u32 mode);
bool __wrap_gspPresentBuffer(unsigned screen, unsigned swap, const void* fb_a, const void* fb_b, u32 stride, u32 mode);
BF_CODE bool __wrap_gspPresentBuffer(unsigned screen, unsigned swap, const void* fb_a, const void* fb_b, u32 stride, u32 mode) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(pace) bfPace __asm__("pace");
    CtrBfState* s = bfReady();
    if (s == NULL || screen > GFX_BOTTOM) return __real_gspPresentBuffer(screen, swap, fb_a, fb_b, stride, mode);
    if (fb_a == s->lastFb[screen]) __atomic_fetch_add(&s->counts[screen].same, 1u, __ATOMIC_RELAXED);
    s->lastFb[screen] = fb_a;
    if (screen == GFX_BOTTOM && CtrScreens_pacerGame == GFX_TOP && bfPace.ready && bfPace.heldBottom && !bfPace.holding &&
        s->gspThread != nullptr && threadGetCurrent() == s->gspThread) {
        // releaseHeld from the top's vblank callback, pace's lock held: keep it for the bottom's vblank.
        if (s->kept) s->counts[GFX_BOTTOM].replaced++;
        s->keptSwap = swap;
        s->keptA = fb_a;
        s->keptB = fb_b;
        s->keptStride = stride;
        s->keptMode = mode;
        __atomic_store_n(&s->kept, true, __ATOMIC_RELEASE);
        s->moved++;
        return false;
    }
    // A newer bottom present replaces a kept one; callers without pace's lock (screen setup) count atomically.
    bool replaced = screen == GFX_BOTTOM && __atomic_exchange_n(&s->kept, false, __ATOMIC_ACQ_REL);
    if (replaced || __real_gspIsPresentPending(screen)) __atomic_fetch_add(&s->counts[screen].replaced, 1u, __ATOMIC_RELAXED);
    bool r = __real_gspPresentBuffer(screen, swap, fb_a, fb_b, stride, mode);
    __atomic_add_fetch(&s->seq[screen], 1u, __ATOMIC_RELEASE);
    return r;
}

void __real_CtrBottomPaint_vblank1Lock(LightLock* gate);
void __wrap_CtrBottomPaint_vblank1Lock(LightLock* gate);
BF_CODE void __wrap_CtrBottomPaint_vblank1Lock(LightLock* gate) {
    extern __typeof__(pace) bfPace __asm__("pace");
    CtrBfState* s = bfReady();
    if (s != NULL) {
        s->gspThread = threadGetCurrent();
        LightLock_Lock(&bfPace.lock);
        s->vblanks++;
        for (unsigned i = 0; 2 > i; i++) {
            uint32_t q = __atomic_load_n(&s->seq[i], __ATOMIC_ACQUIRE);
            if (q == s->seen[i] || __real_gspIsPresentPending(i)) continue;
            s->seen[i] = q;
            if (s->lastShownValid[i]) {
                uint32_t iv = s->vblanks - s->lastShown[i];
                if (iv > 0) {
                    CtrBfCounts* c = &s->counts[i];
                    c->shown[iv >= 4u ? 3u : iv - 1u]++;
                    if (s->prevInterval[i] != 0 && (iv >= s->prevInterval[i] + 2u || s->prevInterval[i] >= iv + 2u)) c->judder++;
                    s->prevInterval[i] = iv;
                }
            }
            s->lastShown[i] = s->vblanks;
            s->lastShownValid[i] = true;
        }
        if (s->kept) {
            // Shown at the next bottom vblank, with the top's flip of the same frame.
            __atomic_store_n(&s->kept, false, __ATOMIC_RELEASE);
            __real_gspPresentBuffer(GFX_BOTTOM, s->keptSwap, s->keptA, s->keptB, s->keptStride, s->keptMode);
            __atomic_add_fetch(&s->seq[GFX_BOTTOM], 1u, __ATOMIC_RELEASE);
        }
        LightLock_Unlock(&bfPace.lock);
    }
    __real_CtrBottomPaint_vblank1Lock(gate);
}

void __real_CtrPacer_init(void);
void __wrap_CtrPacer_init(void);
BF_CODE void __wrap_CtrPacer_init(void) {
    if (CtrBottomflip_state == NULL) {
        CtrBfState* made = (CtrBfState*) calloc(1, sizeof(CtrBfState));
        __atomic_store_n(&CtrBottomflip_state, made != NULL ? made : (CtrBfState*) 1, __ATOMIC_RELEASE);
    }
    __real_CtrPacer_init();
}

void __real_CtrGpu_takePaceStats(CtrGpuPaceStats* out);
void __wrap_CtrGpu_takePaceStats(CtrGpuPaceStats* out);
BF_CODE void __wrap_CtrGpu_takePaceStats(CtrGpuPaceStats* out) {
    extern __typeof__(pace) bfPace __asm__("pace");
    __real_CtrGpu_takePaceStats(out);
    CtrBfState* s = bfReady();
    if (s == NULL) return;
    CtrBfCounts c[2];
    LightLock_Lock(&bfPace.lock);
    memcpy(c, s->counts, sizeof(c));
    memset(s->counts, 0, sizeof(s->counts));
    uint32_t moved = s->moved;
    s->moved = 0;
    LightLock_Unlock(&bfPace.lock);
    const CtrBfCounts* b = &c[GFX_BOTTOM];
    if (b->shown[0] + b->shown[1] + b->shown[2] + b->shown[3] + b->replaced + b->same + moved == 0) return;
    logInfo(bfLine, (unsigned long) c[0].shown[0], (unsigned long) c[0].shown[1], (unsigned long) c[0].shown[2],
            (unsigned long) c[0].shown[3], (unsigned long) c[0].judder, (unsigned long) c[0].replaced, (unsigned long) c[0].same, (unsigned long) b->shown[0],
            (unsigned long) b->shown[1], (unsigned long) b->shown[2], (unsigned long) b->shown[3], (unsigned long) b->judder,
            (unsigned long) b->replaced, (unsigned long) b->same, (unsigned long) moved);
}
#endif // CTRPORT_BOTTOMFLIP

// A port menu has already presented this iteration by copying at its screen's
// vblank. Its schedule must not then follow the paused game's late GPU flip.
// Use the existing per-frame keep-schedule policy, as utfadeBlack does above;
// waitForSlot/levelWait overwrites it before the next frame, including resume.
// Only the qualified final Options/Legal/Credits and setup-notice copies call
// here. No GPU, event or extra vblank wait; keep the copy's scan-safe wait.
// The assembler alias keeps every pre-existing pacer body byte-identical.
#if defined(ENABLE_WAD16) && defined(__3DS__)
void* CtrPortmenu_copy(void* to, const void* from, size_t bytes);
#include "ctr_bottomrgb8.h"
__attribute__((noinline, noipa, optimize("Os"), section(".text.late.noticescroll_menucopy")))
void* CtrPortmenu_copy(void* to, const void* from, size_t bytes) {
    extern __typeof__(pace) menuCopyPace __asm__("pace");
    menuCopyPace.catchUp = true;
    return CtrRgb8_copyMenu(to, from, bytes);
}
// The bottom can show either a single-buffered menu or a double-buffered
// game in BGR8. Sample the page and restore its buffering under the flip lock.
BOTTOMRGB8_CODE u8* CtrRgb8_peekShown(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height) {
    extern __typeof__(pace) capturePace __asm__("pace");
    const bool lockReady = capturePace.ready;
    if (lockReady) LightLock_Lock(&capturePace.lock);
    u8* before = gfxGetFramebuffer(screen, side, NULL, NULL);
    gfxSetDoubleBuffering(screen, false);
    u8* shown = gfxGetFramebuffer(screen, side, width, height);
    gfxSetDoubleBuffering(screen, before != shown);
    if (lockReady) LightLock_Unlock(&capturePace.lock);
    return shown;
}
// Console reclaim can receive the old LCD page or a packed text workspace.
BOTTOMRGB8_CODE bool CtrRgb8_isBottomPage(const void* fb) {
    extern __typeof__(pace) pagePace __asm__("pace");
    const bool lockReady = pagePace.ready;
    if (lockReady) LightLock_Lock(&pagePace.lock);
    u8* before = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    u8* shown = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    u8* spare = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM, before != shown);
    if (lockReady) LightLock_Unlock(&pagePace.lock);
    return fb == shown || fb == spare;
}
#endif

// stalecarry's reader of bottomflip's counts (UNDERTALE development builds only: CMake defines
// CTRPORT_STALECARRY only without a release source URL; the probe is source/z_stalecarry.c). For one screen: its
// presents, the presents seen shown, the bottom vblanks counted, the one its last present was seen shown at, whether
// that one is valid, and its last presented buffer. False before bottomflip's state exists. Nothing above calls it.
#if defined(CTRPORT_STALECARRY) && defined(CTRPORT_BOTTOMFLIP) && defined(ENABLE_WAD16) && defined(__3DS__)
bool CtrStale_bottomflip(unsigned screen, u32 out[6]);
__attribute__((noinline, noipa, optimize("Os"), section(".text_stalecarry")))
bool CtrStale_bottomflip(unsigned screen, u32 out[6]) {
    CtrBfState* s = CtrBottomflip_state;
    if (s == NULL || s == (CtrBfState*) 1 || screen > GFX_BOTTOM) return false;
    out[0] = __atomic_load_n(&s->seq[screen], __ATOMIC_ACQUIRE);
    out[1] = s->seen[screen];
    out[2] = s->vblanks;
    out[3] = s->lastShown[screen];
    out[4] = s->lastShownValid[screen];
    out[5] = (u32) s->lastFb[screen];
    return true;
}
#endif

// ===[ framelead: a frame's work starts frame_lead_ms before its slot's vblank (UNDERTALE) ]===
//
// Frame-start offset: on the Old 3DS a frame may start its work a few ms
// before the vblank that begins its slot, so every frame has that much more time before its flip is due, at the cost of
// the same few ms of input delay, a constant (input delay has to stay low and even, so frame_lead_ms never
// changes with load). Only the wake moves. The slot, its hold (holdUntil), the flip and every count stay in vblanks
// as before: the frame is still shown on the vblank it would have been shown on, or later only if it is late anyway.
// - The slot wait (CtrPacer_waitForSlot, the 2:1 and fixed-rate frames; not Auto's CtrPacer_levelWait, not utfade's
//   black, not a screen move's wait) waits for vblank events while the game screen's count is short of the slot's
//   target. Here, when the count is one short (the vblank before the target has begun), the wait for the next vblank
//   event becomes a wait until frame_lead_ms before that vblank's estimated time (the last vblank's time, stamped by its
//   callback, plus one vblank), and the next read of the count on the main thread reports the target: the loop leaves
//   as it would at the vblank, frame_lead_ms early. If the frame is already past that time it returns at once. No lead
//   without a fresh stamp of the vblank before the target (after a suspend the counts stand still: a stamp over two
//   vblanks old is stale), or with frame_lead_ms 0.
// - A vblank's callback can begin late. If its tick were taken as the vblank's time, a callback
//   8 ms late would move the next wake 8 ms later: 2 ms after the target vblank at lead 6, where lead 0 starts on it. So
//   (1) the stamp is an estimate a late callback can't move (flStamp: the earliest of the last time plus one vblank and
//   this tick, rising at most 1 us a vblank); (2) the led wait also ends at the target vblank's callback, so a frame
//   never starts later than it would with no lead (it then starts as it would, not armed); (3) each led wake is
//   checked against its target vblank's time as that vblank's own callback leaves it (never after the callback began,
//   whatever the estimate before it said): [lead]'s early and woke-after counts and the mean lead are that check's, and
//   [lead] also gives the game screen's callbacks' most lateness past the estimate and how many were over 1 ms.
// - The count read is only changed once, on the main thread, inside that wait; the GSP thread's reads (the vblank
//   callbacks' releases) and every other read are the real count.
// - The vblank stamps chain after each screen's own callback (the GPU queue's, after pacebot's VBlank1 link), so the
//   count stamped is the one that callback just made.
// - The pacer's slot tick (the start of the slot's busy and done times) is moved to the slot's estimated vblank when the
//   frame began early, so [pace]'s done and busy keep their meaning (from the slot's vblank: done over 2 vblanks is
//   still a late flip); a frame woken after that vblank keeps its own start. A led frame can end, or its GPU finish,
//   before that vblank: the pacer's elapsed times from the slot tick are unsigned, so each reader is shown a slot tick
//   no later than its own time: the slot wait's and Auto's level wait's busy (at their entry, before
//   they set the next slot's tick), [slow]'s frame time at main.c's "wait for frame" mark (for that call only: the
//   tick, and heldslow's slot seen at that mark, are put back, so a 2:1 unshown frame after it still counts from that
//   mark and the next slot wait from the vblank) and done at the game screen's swap (its copy, frameSlotTick, read
//   once a frame). Such a frame's busy, [slow] time and done are 0 (it is not slow); none of them is ever before 0.
//   [slow]'s parts of a led slow frame that began before its slot tick are "?" (heldslow keeps a part only from the
//   slot tick on); its total is right.
// UNDERTALE Old only: New and DELTARUNE build none of it (New's frames start on their vblank).
// frame_lead_ms 0-8 (settings.ini, kept by a save, or --ini for a run; out of range is not a known setting), else
// FRAMELEAD_DEFAULT_MS, 6, picked from measurements (Old 3DS XL in Sans, Old 2DS in Undyne, creddodge).
// frame_lead_ms = 0 in settings.ini turns it off.
// Every Old timing row runs led unless it names frame_lead_ms, so a Step/Draw/GPU-done comparison
// pins it (0 or 6) on both arms (queue_lint asks every Old row on a framelead build to name it).
// Logged once at the first slot ("Frame lead: N ms")
// and, while on, a [lead] line after each [pace] line: frames begun early, their mean lead, and wakes past their vblank.
// Readers that need 2 vblanks + frame_lead_ms: none in the pacer (done keeps its meaning, above). A frame's interval
// (start to start) may now be up to 2 vblanks + frame_lead_ms with no frame held; Step + Draw times are unchanged. The
// boards (tools/analysis/ut_beta_board.py: held cause, sweep play bound and slot edge, tiers, a room change's held
// vblanks) read the "Frame lead" line. Not changed: the bench's held-frame line picks frame F+1 over
// F when F+1's interval is over 2 vblanks + 0.5 ms and F's (ctr_benchheld.inc); with a lead it can name
// F+1 for F's hold. Adding frame_lead_ms there costs 16 B in each of two late inputs, which moved 268 late symbols,
// so it is left out: only the named frame can differ, never a count; at lead 0 nothing differs.
// Links: CMakeLists.txt (framelead, UNDERTALE Old). Code and constants are placed per model (ctr_place.h; late-order.json
// per_model, text only): on Old they are the AAC text slot's last input (aacout.cmake), the constants in it too
// (UT_COLD_TEXT_CONST): an AAC rodata input after the release-only reclaims fails check_devonly_aac. Its 100 B of
// state are carved from sdmigrate's placeholder after soulahead's (z_sdmigrate.c SM_CARVE_FRAMELEAD, late_reserve.ld),
// so no late static moves.
#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__)
#include "ctr_display.h"
#include "ctr_place.h"

#define FL_TEXT __attribute__((noinline, optimize("Os"))) UT_COLD_TEXT(framelead)
#define FL_RO UT_COLD_TEXT_CONST(framelead)
// Carved from smSpare (z_sdmigrate.c). An underscore section name needs explicit NOBITS (z_battletouch.c's BT_BSSM):
// without it GCC makes it PROGBITS, and ld turns the whole .late.bss into file bytes.
#define FL_BSS __attribute__((section(".bss_framelead_late,\"aw\",%nobits @")))
#ifndef FRAMELEAD_DEFAULT_MS
#define FRAMELEAD_DEFAULT_MS 6
#endif
#define FL_MAX_MS 8
#define FL_TICKS_PER_MS 268112u // SYSCLOCK_ARM11 / 1000, rounded
#define FL_RISE_TICKS 268u      // the most a vblank's estimated time moves later per vblank: 1 us (flStamp)
#define FL_PHASE_WITNESS 1
#define FL_LATE_BOUND_TICKS (2u * FL_TICKS_PER_MS) // r6: 1.25 ms observed max + 0.75 ms margin; below half a period
#define FL_PUBLISHED(s) (fl.edgeState[s] & 1u)
_Static_assert(2u * FL_LATE_BOUND_TICKS < VBLANK_TICKS, "framelead recovery bound must be below half a period");
#ifdef CTRPORT_FRAMELEAD_UNDER_TITANDIAG
#define FL_SLOT_NAME CtrFramelead_waitForSlot // titandiag's wraps call them (CMakeLists.txt)
#define FL_LEVEL_NAME CtrFramelead_levelWait
#else
#define FL_SLOT_NAME __wrap_CtrPacer_waitForSlot
#define FL_LEVEL_NAME __wrap_CtrPacer_levelWait
#endif
#ifdef CTRPORT_FRAMELEAD_UNDER_SDLAT
#define FL_STATS_NAME CtrFramelead_logStats // sdlat's wrap calls it (CMakeLists.txt)
#else
#define FL_STATS_NAME __wrap_CtrPacer_logStats
#endif

// The links' next calls, by their symbols: this file's own __real_ names are pointed at the links (CMakeLists.txt:
// through CtrFramelead_link_* names bound by --defsym, so GCC sees no call into this file and keeps its order).
u32 flRealCounter(int id) __asm__("__real_C3D_FrameCounter");
void flRealWait(GSPGPU_Event id, bool nextEvent) __asm__("__real_gspWaitForEvent");
void flRealSetCallback(GSPGPU_Event id, ThreadFunc cb, void* data, bool oneShot) __asm__("__real_gspSetEventCallback");
void flRealLoad(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) __asm__("__real_CtrDisplay_load");
bool flRealOverride(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) __asm__("__real_CtrDisplay_override");
void flRealSave(const CtrDisplaySettings* settings, const char* path) __asm__("__real_CtrDisplay_save");

static const char flKey[] FL_RO = "frame_lead_ms";
static const char flFormat[] FL_RO = " %63[^= ] = %d";
static const char flRead[] FL_RO = "r";
static const char flAppend[] FL_RO = "a";
static const char flSaveLine[] FL_RO = "frame_lead_ms = %d\n";
static const char flBootLine[] FL_RO = "Frame lead: %u ms\n";
static const char flFallbackLine[] FL_RO = "[lead] fallback screens=%u\n";
static const char flStatsLine[] FL_RO =
    "[lead] %u ms: %lu of %lu frames began early, by %.2f ms on average; %lu woke at or after their vblank (worst %.2f ms); "
    "vblank callbacks up to %.2f ms late, %lu over 1 ms\n";

static struct {
    volatile uint32_t stampTick[2];  // each screen's last vblank: its time (tick, low word; flStamp's estimate)
    volatile uint32_t stampCount[2]; // and the count that vblank made (written after the tick)
    ThreadFunc next[2];              // the callbacks the stamps run first
    void* main;                      // the main thread's TLS while it is in a slot wait with a lead (else null)
    LightEvent wake;                 // signalled by waitScreen's stamps while main is set: a led wait's end at its vblank
    uint32_t leadTicks;              // frame_lead_ms in ticks (0: off)
    uint32_t target;                 // the count the main thread's next read reports, while armed
    uint32_t vblank;                 // this frame's slot vblank, estimated (tick, low word), when it was led
    uint32_t chkTarget, chkEdge, chkWake; // the check of a led wait: its target count, that vblank's time, its wake
    uint32_t frames, led, late, ledTicks, lateWorst; // since the last [lead] line
    uint32_t cbWorst, cbSlow;        // and the game screen's callbacks past their vblank's time: the most, over 1 ms
    uint8_t ms;                      // the lead in ms
    uint8_t chkScreen, waitScreen;   // the check's screen; the screen whose stamps signal wake
    bool armed, ledThis;
    uint8_t logged;                 // bit 0: boot line; bits 1/2: deferred top/bottom fallback notification
    volatile uint8_t edgeState[2];   // 0: unseeded; 1: filtered; 2: busy; 3: arrival fallback; 4/6/8: rejected 1/2/3
    volatile bool chkGot, chkArmed;  // the target vblank's time is taken (GSP thread); the wake is (main)
    int8_t fileMs, givenMs;          // settings.ini's and --ini's value + 1 (0: none)
} fl FL_BSS;
_Static_assert(sizeof(fl) == 100 || sizeof(void*) != 4, "z_sdmigrate.c carves these 100 B from smSpare (SM_CARVE_FRAMELEAD)");

#ifdef CTRPORT_FRAMELEAD_AUDIO
// The audio lead (build.sh "leadaudio", test builds only): how long before its picture each sound starts.
// A sound starts when a voice's first buffer is queued on a channel not playing (ndspChnWaveBufAdd, any thread; the
// rest of a voice's buffers, within 2 ms on the same channel, and a playing stream's refills are not starts). Each
// frame's end (CtrPacer_frameEnding, before its flip) marks the sounds queued so far as that frame's or earlier
// frames'; the vblank that next shows a new picture of the game screen (its count reaching the pacer's lastShown, as
// read before its callback's release)
// takes the marked sounds: its tick minus each sound's tick, in 0.5 ms bins. [alead] after each [pace] line: count,
// median, p95, max (ms); before = a sound queued after its picture's vblank (none expected), over = 127.5 ms or more.
#define FLA_RING 64u
static const char flaLine[] FL_RO = "[alead] %u ms: %lu sounds, median %.1f, p95 %.1f, max %.1f ms before their picture; "
                                    "%lu before, %lu over, %lu dropped\n";
static struct {
    uint32_t tick[FLA_RING];
    uint32_t chTick[24];
    uint32_t seq, mark, done, shownDone;
    uint16_t bins[256];
    uint32_t count, before, over, dropped, maxTicks;
} fla __attribute__((section(".bss_frameleadaudio_late,\"aw\",%nobits @"))); // test builds only: appended, last

void __real_ndspChnWaveBufAdd(int id, ndspWaveBuf* buf);
void __wrap_ndspChnWaveBufAdd(int id, ndspWaveBuf* buf);
FL_TEXT void __wrap_ndspChnWaveBufAdd(int id, ndspWaveBuf* buf) {
    uint32_t tick = (uint32_t) svcGetSystemTick();
    if (0 <= id && 24 > id && !ndspChnIsPlaying(id) && tick - fla.chTick[id] > 2u * FL_TICKS_PER_MS) {
        uint32_t i = __atomic_fetch_add(&fla.seq, 1u, __ATOMIC_RELAXED);
        fla.tick[i % FLA_RING] = tick;
        fla.chTick[id] = tick;
    }
    __real_ndspChnWaveBufAdd(id, buf);
}

void flaRealFrameEnding(void) __asm__("__real_CtrPacer_frameEnding");
FL_TEXT void CtrFramelead_frameEnding(void) {
    flaRealFrameEnding();
    fla.mark = __atomic_load_n(&fla.seq, __ATOMIC_RELAXED);
}

// GSP thread, the game screen's vblank (after its count): a new picture shows now.
// shown: the pacer's lastShown as the vblank began, before its callback's release could flip the next picture.
static FL_TEXT void flaShown(uint32_t count, uint32_t tick, uint32_t shown) {
    if (shown != count || fla.shownDone == count) return;
    fla.shownDone = count;
    uint32_t mark = fla.mark;
    if (mark - fla.done > FLA_RING) {
        fla.dropped += mark - fla.done - FLA_RING;
        fla.done = mark - FLA_RING;
    }
    for (; fla.done != mark; fla.done++) {
        int32_t d = (int32_t) (tick - fla.tick[fla.done % FLA_RING]);
        if (0 > d) {
            fla.before++;
            continue;
        }
        uint32_t bin = (uint32_t) d / (FL_TICKS_PER_MS / 2u);
        if (bin > 255u) {
            fla.over++;
            bin = 255u;
        }
        fla.bins[bin]++;
        fla.count++;
        if ((uint32_t) d > fla.maxTicks) fla.maxTicks = (uint32_t) d;
    }
}

// The bin (in 0.5 ms) at or below which q of the counted sounds fall.
static FL_TEXT double flaQuantile(uint32_t q100) {
    uint32_t need = (fla.count * q100 + 99u) / 100u, seen = 0;
    for (uint32_t b = 0; 256u > b; b++) {
        seen += fla.bins[b];
        if (seen >= need && need != 0) return 0.5 * b + 0.25;
    }
    return 0.0;
}
#endif

static FL_TEXT void flApply(void) {
    int ms = fl.givenMs != 0 ? fl.givenMs - 1 : fl.fileMs != 0 ? fl.fileMs - 1 : FRAMELEAD_DEFAULT_MS;
    fl.ms = (uint8_t) ms;
    fl.leadTicks = (uint32_t) ms * FL_TICKS_PER_MS;
}

// 0: another setting; 1: frame_lead_ms with v in range; -1: frame_lead_ms out of range.
static FL_TEXT int flLine(const char* line, int* v) {
    char key[64];
    if (sscanf(line, flFormat, key, v) != 2 || strcmp(key, flKey) != 0) return 0;
    return 0 <= *v && FL_MAX_MS >= *v ? 1 : -1;
}

// The settings read (z_benchfid_window.c's call: at boot and before each save): the file's frame_lead_ms.
FL_TEXT void CtrFramelead_load(CtrDisplaySettings* settings, const char* path, CtrDisplayCaps caps) {
    flRealLoad(settings, path, caps);
    fl.fileMs = 0;
    FILE* f = fopen(path, flRead);
    if (f != nullptr) {
        char line[128];
        int v;
        while (fgets(line, sizeof(line), f) != nullptr) {
            if (flLine(line, &v) > 0) fl.fileMs = (int8_t) (v + 1);
        }
        fclose(f);
    }
    flApply();
}

// --ini frame_lead_ms=N (z_cut10.c's call): this run only.
FL_TEXT bool CtrFramelead_override(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    int v;
    int kind = flLine(line, &v);
    if (kind == 0) return flRealOverride(settings, line, caps);
    if (kind > 0) {
        fl.givenMs = (int8_t) (v + 1);
        flApply();
    }
    return kind > 0;
}

// The display's rewrite of settings.ini (battletouch's call) keeps only its own keys: the file's frame_lead_ms goes
// back as the file had it (none if it had none; never --ini's).
FL_TEXT void CtrFramelead_save(const CtrDisplaySettings* settings, const char* path) {
    flRealSave(settings, path);
    if (fl.fileMs == 0) return;
    FILE* f = fopen(path, flAppend);
    if (f != nullptr) {
        fprintf(f, flSaveLine, fl.fileMs - 1);
        fclose(f);
    }
}

// Only bootstrap/recovery reads hardware. A narrow VCount read is bracketed in ticks; each possible sample time
// and position within its line must admit the chosen edge within 49.76 us. The remaining 0.24 us covers the
// nominal pacer period's rounding when predicting the next physical edge. Unsupported timing or a failed/slow
// read leaves history unpublished. No arrival is silently substituted for a failed physical witness.
static FL_TEXT bool flPhase(int screen, uint32_t tick, bool bootstrap, uint32_t* edge) {
    uint32_t regs[22], line;
    uint32_t base = 0x400400u + (uint32_t) screen * 0x100u;
    uint32_t irq = 402u + 2u * (uint32_t) screen;
    if (GSPGPU_ReadHWRegs(base, regs, sizeof(regs)) < 0 || regs[0] != 450u || regs[9] != 413u ||
        (regs[16] & 0xffffu) != irq) return false;
    uint64_t begin = svcGetSystemTick(); // Keep the full clock: a long stall must not alias a short read.
    int32_t result = GSPGPU_ReadHWRegs(base + 0x54u, &line, 4);
    uint64_t elapsed = svcGetSystemTick() - begin;
    const uint32_t tolerance = 13341u;
    if (elapsed > 2u * tolerance - 10824u) return false;
    if (result < 0 || line > 413u) return false;
    int32_t lines = (int32_t) line - (int32_t) irq;
    if (lines < 0) lines += 414;
    uint32_t low = begin - (lines + 1u) * 10824u;
    int32_t offset = (int32_t) (tick - low);
    // A bootstrap arrival certified within half a period cannot alias one omitted edge to the 2 ms continuity
    // window. Keep that original r5 seed, including all normal bounded arrivals; correct larger bootstrap delays.
    if (!(bootstrap && offset >= 0 && (uint32_t) offset < (uint32_t) VBLANK_TICKS / 2u)) {
        int32_t least = (int32_t) elapsed + 10824 - (int32_t) tolerance;
        if (least < 0) least = 0;
        if (offset < (int32_t) least) offset = (int32_t) least;
        if (offset > (int32_t) tolerance) offset = (int32_t) tolerance;
    }
    *edge = low + (uint32_t) offset;
    return true;
}

// A screen's vblank (GSP thread): its own callback first (it counts the vblank), then the stamp: the vblank's time,
// then its count. Its callback can begin late (the GSP thread runs events in turn, behind higher priority threads and
// other events' callbacks), so the time is an estimate that a late callback can't move: the last
// vblank's time plus one vblank, or this callback's tick if that is earlier (it never begins before its vblank), and
// later by at most FL_RISE_TICKS (1 us) a vblank, so a lasting difference of the vblank's period from VBLANK_TICKS is
// followed while one bounded late callback, or many, move it at most 1 us each. Bootstrap and ambiguous intervals
// use an independent physical phase witness, then return to this same filter. A count that did not move is not
// a vblank of the estimate's. Callbacks past the estimate are logged ([lead]: the most, and the count over 1 ms). Then
// the check of a led wait takes its target vblank's time, and a led wait is woken (CtrFramelead_waitEvent).
static FL_TEXT void flAdoptSeen(int screen); // UNDERTALE Old's held counts (CtrFramelead_presented, below)
static FL_TEXT void flStamp(int screen, void* data) {
    extern uint8_t CtrScreens_pacerGame;
    // GSP callbacks are serial, but libctru's callback setter does not wait for an in-flight callback. Claim before
    // sampling time. A callback change resets 2 to 0, so this old callback cannot republish history after the reset.
    uint8_t history = __atomic_exchange_n(&fl.edgeState[screen], 2, __ATOMIC_ACQUIRE);
    uint32_t tick = (uint32_t) svcGetSystemTick();
#ifdef CTRPORT_FRAMELEAD_AUDIO
    extern __typeof__(pace) flaPace __asm__("pace");
    uint32_t shown = flaPace.lastShownValid ? flaPace.lastShown : 0u;
#endif
    flAdoptSeen(screen); fl.next[screen](data); // flAdoptSeen before the count moves: this edge is the count + 1
    uint32_t count = flRealCounter(screen);
    uint32_t moved = count - fl.stampCount[screen];
    uint8_t published = moved != 0u ? (history == 3 ? 3 : 1) : history;
    if (moved != 0u) {
        uint32_t edge = tick;
        int32_t late = (int32_t) (tick - fl.stampTick[screen] - (uint32_t) VBLANK_TICKS);
        if ((history & 1u) && moved == 1u && late >= 0) {
            if (screen == CtrScreens_pacerGame) {
                if ((uint32_t) late > fl.cbWorst) fl.cbWorst = (uint32_t) late;
                if ((uint32_t) late > FL_TICKS_PER_MS) fl.cbSlow++;
            }
            if (history == 1 && late <= (int32_t) FL_LATE_BOUND_TICKS)
                edge = tick - (uint32_t) late + ((uint32_t) late < FL_RISE_TICKS ? (uint32_t) late : FL_RISE_TICKS);
        }
        // Original has no witness IPC; history stays unqualified so a later enable must acquire a fresh seed.
        if (!fl.leadTicks || !(history & 1u) || moved != 1u || late > (int32_t) FL_LATE_BOUND_TICKS) {
            published = fl.leadTicks && flPhase(screen, tick, history == 0, &edge);
            if (fl.leadTicks && !published) {
                // At most one acquisition per callback. After four rejected acquisitions, the
                // arrival policy resolves this hitch; a distinct later hitch may try physical phase again.
                published = history >= 4 ? history + 2 : 4;
                if (published == 10) published = 3;
            }
        }
        __dmb();
        fl.stampTick[screen] = edge;
        __dmb();
        fl.stampCount[screen] = count;
    }
    uint8_t busy = 2;
    if (__atomic_compare_exchange_n(&fl.edgeState[screen], &busy, published,
                                     false, __ATOMIC_RELEASE, __ATOMIC_RELAXED)) {
        if (published == 3 && history != 3)
            __atomic_fetch_or(&fl.logged, (uint8_t) (2u << screen), __ATOMIC_RELAXED);
        NOTE_LEAD_ARRIVAL(published, history) if (moved != 0u && (published & 1u) && screen == fl.chkScreen && count == fl.chkTarget && !fl.chkGot) {
            fl.chkEdge = fl.stampTick[screen];
            __dmb();
            fl.chkGot = true;
        }
    }
    if (fl.main != nullptr && screen == fl.waitScreen) LightEvent_Signal(&fl.wake);
#ifdef CTRPORT_FRAMELEAD_AUDIO
    if (screen == CtrScreens_pacerGame) flaShown(count, tick, shown);
#endif
}

static FL_TEXT void flOnVBlank0(void* data) {
    flStamp(0, data);
}

static FL_TEXT void flOnVBlank1(void* data) {
    flStamp(1, data);
}

// UNDERTALE Old's held counts (PACER_ADOPTS; pace's lock held): the vblank GSP took each present on, not the one the
// pacer predicted (a GPU finish just after an edge, before that edge's callback has counted it, is taken one vblank
// later than predicted). A present the pacer counts stays out until its screen's own vblank callback finds GSP's
// present-pending flag clear (flAdoptSeen, which runs before the counter moves), or the next present sees it
// clear first. Both use count + 1. A move rebases the last adopted edge into the new screen's counter;
// a pause drops history. The vblank count, lastShown and the schedule are untouched.
#ifdef CTRPORT_BENCH_HELD
static FL_TEXT uint8_t heldAdoptProof(int screen, bool continuous);
static FL_TEXT void heldAdoptPublish(void);
#endif
static FL_TEXT uint32_t flAdopted(uint32_t shown) {
    uint32_t vblanks = 0;
    if (pace.adoptValid) {
        vblanks = shown - pace.countedShown;
        if (0 < (int32_t) vblanks) {
            uint32_t level = pace.adoptLevel;
            pace.stats.shown[vblanks >= 4 ? 3 : vblanks - 1]++;
            countFlip(&pace.stats.flips, vblanks);
            countFlip(&pace.flipTotals, vblanks);
            if (pace.adoptLevelMode) {
                countFlip(&pace.levelTotals.flips[level], vblanks);
                if (vblanks > pace.levelTotals.maxVblanks[level]) pace.levelTotals.maxVblanks[level] = vblanks;
            }
#ifdef CTRPORT_BENCH_HELD
            if (vblanks >= 3 && pace.adoptBlack) heldAdoptPublish();
#endif
        } else {
            vblanks = 0;
        }
    }
#ifdef CTRPORT_HELDSLOW
    hsAdopted(pace.countedShown, vblanks);
#endif
    pace.countedShown = shown;
    pace.adoptValid = true;
    __atomic_store_n(&pace.adoptOut, false, __ATOMIC_RELEASE);
    return vblanks;
}

// A bench frame can start after GSP adopted the swap but before its callback. Count that edge before the snapshot.
static void benchCatchAdoption(void) {
    if (pace.adoptOut && !gspIsPresentPending((gfxScreen_t) pace.adoptScreen)) {
        uint32_t vblanks = flAdopted(flRealCounter(pace.adoptScreen) + 1u);
        benchFlipEnded(vblanks, benchScan.adoptRoom);
    }
}

// A screen's vblank callback (flStamp, GSP thread), before its count moves.
static FL_TEXT void flAdoptSeen(int screen) {
    if (!__atomic_load_n(&pace.adoptOut, __ATOMIC_ACQUIRE) || !pace.ready) return;
    LightLock_Lock(&pace.lock);
    if (pace.adoptOut && pace.adoptScreen == screen && !gspIsPresentPending((gfxScreen_t) screen)) {
        uint32_t vblanks = flAdopted(flRealCounter(screen) + 1u);
        if (__builtin_expect(benchScan.active, false)) benchFlipEnded(vblanks, benchScan.adoptRoom);
    }
    LightLock_Unlock(&pace.lock);
}

// A present the pacer counts (flip, CtrScreens_pacerFlip: pace's lock held, before its swap). It is not dropped, so the
// one before on this screen is no longer pending: if no callback has seen it taken, its edge's callback has not run yet.
// One still pending on the screen the game left stays uncounted.
FL_TEXT void CtrFramelead_presented(int screen) {
    if (pace.adoptOut && !gspIsPresentPending((gfxScreen_t) pace.adoptScreen)) {
        uint32_t vblanks = flAdopted(flRealCounter(pace.adoptScreen) + 1u);
        if (__builtin_expect(benchScan.active, false)) {
            benchFlipEnded(vblanks, benchScan.adoptRoom);
            benchScan.adoptRoom = benchTakeRoomPresent();
        }
    } else if (__builtin_expect(benchScan.active, false)) benchScan.adoptRoom = benchTakeRoomPresent();
    bool moved = !pace.lastShownValid;
    if (moved) {
        if (pace.adoptValid && !pace.adoptOut && pace.adoptScreen != screen)
            pace.countedShown += flRealCounter(screen) - flRealCounter(pace.adoptScreen);
        else pace.adoptValid = false;
    }
    pace.adoptScreen = (uint8_t) screen;
    pace.adoptLevel = (uint8_t) pace.flipLevel;
    pace.adoptLevelMode = pace.levelMode;
#ifdef CTRPORT_HELDSLOW
    hsAdoptTag();
#endif
#ifdef CTRPORT_BENCH_HELD
    pace.adoptBlack = heldAdoptProof(screen, !moved && pace.adoptValid);
#endif
    __atomic_store_n(&pace.adoptOut, true, __ATOMIC_RELEASE);
}

#ifdef CTRPORT_HELDSLOW
FL_TEXT void CtrFramelead_replaced(int screen) {
    if (pace.adoptOut && pace.adoptScreen == screen) {
        hsAdoptTag();
        if (__builtin_expect(benchScan.active, false) && benchScan.roomPresent)
            benchScan.adoptRoom = benchTakeRoomPresent();
    }
}
#endif

// A callback change breaks this screen's edge history: its counter can miss even one physical edge (FLR4-1).
// Also discard its pending wake check; a count in the next callback epoch is not that check's target edge.
FL_TEXT void CtrFramelead_setEventCallback(GSPGPU_Event id, ThreadFunc cb, void* data, bool oneShot) {
    if (id == GSPGPU_EVENT_VBlank0 || id == GSPGPU_EVENT_VBlank1) {
        int screen = id == GSPGPU_EVENT_VBlank1;
        __atomic_store_n(&fl.edgeState[screen], 0, __ATOMIC_RELEASE);
        if (screen == fl.chkScreen) fl.chkArmed = fl.chkGot = false;
        if (cb != nullptr) {
            fl.next[screen] = cb;
            cb = screen ? flOnVBlank1 : flOnVBlank0;
        }
    }
    flRealSetCallback(id, cb, data, oneShot);
}

// The check of the last led wait (main thread), once its target vblank's time is taken (flStamp): a wake before that
// time began early, by the difference; else it woke after its vblank. The time is the estimate as the target vblank's
// own callback leaves it, never after that callback began, so a wake the estimate let run late is seen (FLR3-1).
static FL_TEXT void flSettle(void) {
    if (!fl.chkArmed || !fl.chkGot) return;
    __dmb();
    int32_t early = (int32_t) (fl.chkEdge - fl.chkWake);
    if (early > 0) {
        fl.led++;
        fl.ledTicks += (uint32_t) early;
    } else {
        fl.late++;
        if ((uint32_t) -early > fl.lateWorst) fl.lateWorst = (uint32_t) -early;
    }
    fl.chkArmed = false;
}

// pacebot's gspWaitForEvent link (the event is already the game screen's): in a led slot wait, with the count one
// short of the slot's target and a fresh stamp of that count's vblank, wait until the lead before the next vblank
// instead, and arm the count read. The wait also ends at the target vblank's callback, if that comes first: a frame
// never starts later than it would without leading, and then starts as it would (not armed). Its wake is
// checked against the target vblank's time (flSettle).
FL_TEXT void CtrFramelead_waitEvent(GSPGPU_Event id, bool nextEvent) {
    extern __typeof__(pace) flPace __asm__("pace");
    if (fl.main != nullptr && !nextEvent && (id == GSPGPU_EVENT_VBlank0 || id == GSPGPU_EVENT_VBlank1) &&
        getThreadLocalStorage() == fl.main) {
        int screen = id == GSPGPU_EVENT_VBlank1;
        uint32_t target = flPace.slotStart + flPace.slotLength;
        // The last check (kept while its vblank is to come; dropped a vblank after it, its time not taken), then this
        // target's: set before the count is read, so its vblank's stamp is not missed.
        flSettle();
        if (fl.chkArmed && 0 < (int32_t) (flRealCounter(fl.chkScreen) - fl.chkTarget)) fl.chkArmed = false;
        if (!fl.chkArmed) {
            fl.chkScreen = (uint8_t) screen;
            fl.chkTarget = target;
            fl.chkGot = false;
        }
        __dmb();
        uint32_t count = flRealCounter(screen);
        uint32_t stamped = fl.stampCount[screen];
        __dmb();
        uint32_t tick = fl.stampTick[screen];
        __dmb();
        // A newer vblank's callback counts before it stamps: if the count moved, the tick may be the newer one's.
        if (FL_PUBLISHED(screen) && count + 1u == target && stamped == count && flRealCounter(screen) == count &&
            (uint32_t) svcGetSystemTick() - tick < 2u * (uint32_t) VBLANK_TICKS) {
            uint32_t vblank = tick + (uint32_t) VBLANK_TICKS;
            // The event (one-shot: no lock on the GSP thread's side) is signalled by every stamp of this screen while
            // main is set (an older one's too: the wait then returns at once). A wait that returns has taken the signal,
            // then the count is read: a stamp after that signals again, and one before it has counted (a callback
            // counts before it stamps), so the target vblank is never missed.
            fl.waitScreen = (uint8_t) screen;
            for (;;) {
                if (!FL_PUBLISHED(screen) || flRealCounter(screen) != count) break; // reset or target callback
                int32_t left = (int32_t) (vblank - fl.leadTicks - (uint32_t) svcGetSystemTick());
                if (left <= 0) {
                    fl.vblank = vblank;
                    fl.ledThis = true;
                    fl.target = target;
                    fl.armed = true;
                    break;
                }
                // Rounded up: a wait short of the wake time by under a tick would come back to wait 0 ns.
                int64_t ns = ((int64_t) left * 1000000 + FL_TICKS_PER_MS - 1) / FL_TICKS_PER_MS;
                LightEvent_WaitTimeout(&fl.wake, ns);
            }
            if (!fl.chkArmed && fl.chkTarget == target) {
                fl.chkWake = (uint32_t) svcGetSystemTick();
                __dmb();
                fl.chkArmed = true;
            }
            return;
        }
    }
    flRealWait(id, nextEvent);
}

// pacebot's C3D_FrameCounter link: once armed, the main thread's next read short of the target reports the target.
FL_TEXT u32 CtrFramelead_frameCounter(int id) {
    u32 count = flRealCounter(id);
    if (fl.armed && getThreadLocalStorage() == fl.main && 0 > (int32_t) (count - fl.target)) {
        fl.armed = false;
        return fl.target;
    }
    return count;
}

// A reader's view of a slot tick (the slot's vblank, when its frame was led): no later than now.
static FL_TEXT void flNotAhead(uint64_t* tick) {
    uint64_t now = svcGetSystemTick();
    if (0 > (int64_t) (now - *tick)) *tick = now;
}

// The renderer's slot wait (CtrPacer_waitForSlot, called directly: this file defines it): led while the lead is on.
bool FL_SLOT_NAME(bool catchUp, int32_t skipMax);
FL_TEXT bool FL_SLOT_NAME(bool catchUp, int32_t skipMax) {
    extern __typeof__(pace) flPace __asm__("pace");
    if (!(__atomic_load_n(&fl.logged, __ATOMIC_RELAXED) & 1u)) {
        __atomic_fetch_or(&fl.logged, 1u, __ATOMIC_RELAXED);
        LightEvent_Init(&fl.wake, RESET_ONESHOT); // before main is first set: no stamp signals it until then
        logInfo(flBootLine, (unsigned) fl.ms);
    }
    fl.ledThis = false;
    flNotAhead(&flPace.slotTick);
    if (fl.leadTicks != 0) fl.main = getThreadLocalStorage();
    bool shown = CtrPacer_waitForSlot(catchUp, skipMax);
    fl.main = nullptr;
    fl.armed = false;
    fl.frames++;
    if (fl.ledThis) {
        int32_t early = (int32_t) (fl.vblank - (uint32_t) flPace.slotTick);
        if (early > 0) flPace.slotTick += (uint32_t) early;
    }
    flSettle(); // a wake after its vblank's callback is checked at once
    return shown;
}

// Auto's level wait (wrapped; titandiag's wrap calls it): never led, but it can follow a led slot (Auto turned on).
bool flRealLevelWait(bool mayskip) __asm__("__real_CtrPacer_levelWait");
bool FL_LEVEL_NAME(bool mayskip);
FL_TEXT bool FL_LEVEL_NAME(bool mayskip) {
    extern __typeof__(pace) flPace __asm__("pace");
    flNotAhead(&flPace.slotTick);
    return flRealLevelWait(mayskip);
}

// main.c's watchdog marks (CtrHeldslow_mark, wrapped): heldslow's [slow] time at "wait for frame" with the slot tick no
// later than now, for that call only (above).
void flRealMark(const char* phase) __asm__("__real_CtrHeldslow_mark");
void __wrap_CtrHeldslow_mark(const char* phase);
FL_TEXT void __wrap_CtrHeldslow_mark(const char* phase) {
    extern __typeof__(pace) flPace __asm__("pace");
    uint64_t slot = flPace.slotTick;
    if (phase[0] != 'w' || 0 <= (int64_t) (svcGetSystemTick() - slot)) {
        flRealMark(phase);
        return;
    }
    flNotAhead(&flPace.slotTick);
    flRealMark(phase);
    flPace.slotTick = slot;
    CtrHeldslowState* s = CtrHeldslow_state;
    if (s != NULL && s != (CtrHeldslowState*) 1) s->seenSlot = slot;
}

// The frames' swap (the GSP thread; heldslow's wrap calls it by its link name, CMakeLists.txt), then battletouch's:
// the game screen's done is from frameSlotTick, no later than now while the lead is on.
void flRealSwap(gfxScreen_t screen, bool hasStereo) __asm__("Battletouch_pacerSwap");
void CtrFramelead_pacerSwap(gfxScreen_t screen, bool hasStereo);
FL_TEXT void CtrFramelead_pacerSwap(gfxScreen_t screen, bool hasStereo) {
    extern __typeof__(pace) flPace __asm__("pace");
    extern uint8_t CtrScreens_pacerGame;
    if (fl.leadTicks != 0 && screen == (gfxScreen_t) CtrScreens_pacerGame && flPace.ready) {
        LightLock_Lock(&flPace.lock);
        if (!flPace.doneRecorded && flPace.frameSlotTick != 0) flNotAhead(&flPace.frameSlotTick);
        LightLock_Unlock(&flPace.lock);
    }
    flRealSwap(screen, hasStereo);
}

// [pace]'s line (CtrPacer_logStats, called directly), then [lead]'s while the lead is on.
void FL_STATS_NAME(void);
FL_TEXT void FL_STATS_NAME(void) {
    CtrPacer_logStats();
    flSettle();
    if (fl.ms != 0 && fl.frames != 0) {
        double ms = 1.0 / CPU_TICKS_PER_MSEC;
        logInfo(flStatsLine, (unsigned) fl.ms, (unsigned long) fl.led, (unsigned long) fl.frames,
                fl.led != 0 ? (double) fl.ledTicks * ms / fl.led : 0.0, (unsigned long) fl.late, (double) fl.lateWorst * ms,
                (double) fl.cbWorst * ms, (unsigned long) fl.cbSlow);
    }
    if (fl.ms != 0) {
        unsigned fallback = __atomic_fetch_and(&fl.logged, 1u, __ATOMIC_RELAXED) >> 1;
        if (fallback != 0) logInfo(flFallbackLine, fallback); // main thread; coalesced screen bits, not an event count
    }
    fl.frames = fl.led = fl.late = fl.ledTicks = fl.lateWorst = fl.cbWorst = fl.cbSlow = 0;
#ifdef CTRPORT_FRAMELEAD_AUDIO
    logInfo(flaLine, (unsigned) fl.ms, (unsigned long) fla.count, flaQuantile(50u), flaQuantile(95u),
            (double) fla.maxTicks / CPU_TICKS_PER_MSEC, (unsigned long) fla.before, (unsigned long) fla.over,
            (unsigned long) fla.dropped);
    memset(fla.bins, 0, sizeof(fla.bins));
    fla.count = fla.before = fla.over = fla.dropped = fla.maxTicks = 0;
#endif
}
#endif

#ifdef CTRPORT_SHOT_EPOCH
#include "ctr_shotepoch_pacer.inc"
#endif
// main's numbering resumes here (the held counts' functions above), so later __LINE__ values stay put


#if defined(CTRPORT_PACEALIGN) && defined(CTRPORT_HELDSLOW)
#include "ctr_log.h"

#define BENCH_CLOSE_TEXT __attribute__((noinline, noipa, optimize("Os"), section(".text_benchclose")))
#define BENCH_CLOSE_RO __attribute__((section(".rodata_benchclose")))

void CtrBench_logClosedPicture(uint32_t frame);
void CtrHeldslow_logStats(void);

static const char closingAnchor[] BENCH_CLOSE_RO = "[perf] frame %lu: bench final picture\n";
static const char closingFlips[] BENCH_CLOSE_RO =
    "[pace] 0 frames of %u vblanks: shown for 1/2/3/4+ vblanks %u/%u/%u/%u, %u never shown, "
    "%u held for their vblank; bench final picture\n";

BENCH_CLOSE_TEXT void CtrBench_logClosedPicture(uint32_t frame) {
    extern __typeof__(pace) closePace __asm__("pace");
    gfxScreen_t screen = (gfxScreen_t) CtrScreens_pacerGame;
    // GPU work is complete. Let the ordinary blank callback submit a held
    // swap and wait for the display to take it, on the active game screen.
    for (unsigned blank = 0; blank < 4; blank++) {
        if (CtrPacer_screenReady(screen) && (!PACER_ADOPTS || !__atomic_load_n(&pace.adoptOut, __ATOMIC_ACQUIRE))) break;
        CtrScreens_pacerWaitShown(screen, true);
    }
    if (!CtrPacer_screenReady(screen)) return;
    LightLock_Lock(&closePace.lock);
    CtrHeldslowState* s = CtrHeldslow_state;
    // heldslow tags submissions after Step increments frameCount. The
    // replacement therefore has the current runner frame as its tag.
    bool replaced = s != NULL && s != (CtrHeldslowState*) 1 && s->primed &&
                    closePace.lastShownValid && s->shownFrame == frame && (!PACER_ADOPTS || !closePace.adoptOut);
    uint32_t frames = closePace.stats.frames;
    unsigned shown[4] = { closePace.stats.shown[0], closePace.stats.shown[1],
                          closePace.stats.shown[2], closePace.stats.shown[3] };
    unsigned planned = closePace.slotLength;
    unsigned dropped = closePace.stats.dropped;
    unsigned held = closePace.stats.held;
    LightLock_Unlock(&closePace.lock);
    // A skipped or unswapped replacement is not evidence about the hold.
    if (!replaced) return;

    bool console = CtrLog_consoleEnabled();
    CtrLog_setConsoleEnabled(false);
    logInfo(closingAnchor, (unsigned long) frame);
    // A regular stats print can consume the last slot before its flip.
    // The flip buckets can then still be nonempty with zero new slots.
    if (frames == 0) logInfo(closingFlips, planned, shown[0], shown[1], shown[2], shown[3], dropped, held);
    CtrHeldslow_logStats();
    CtrLog_setConsoleEnabled(console);
}
#endif


#include "ctr_open_files.h"

#define PACER_BOOT_TEXT __attribute__((noipa, section(".text_pacerboot")))

PACER_BOOT_TEXT void CtrPacer_bootAndTrackFiles(void) {
    CtrPacer_init();
    CtrOpenFiles_track();
}

#ifdef CTRPORT_CDTOPUP
// cdtopup's clock (UNDERTALE only, CMakeLists.txt): read by colline_gm14.c's cdTopupStep on
// the main thread, after this frame's slot wait (z_cdtopup.h). The picture is due at the vblank whose count is the
// slot's start plus its length (CtrPacer_frameEnding's frameDue).
// - UNDERTALE Old: that vblank's time from framelead's stamp of the game counter's last vblank (screen 0, whose count
//   the slots are in), when the stamp is the counter's current vblank and no newer one is half-written (its count
//   equals the real counter), else not exact.
// - Otherwise: the slot's start tick plus its length. A frame starts on its slot's vblank unless it started late, which
//   the caller sees in the late count and then leaves the top-up alone.
#include "z_cdtopup.h"
__attribute__((noinline, section(".text_cdtopup"))) void CtrPacer_cdtopupClock(CdtopupClock* clock) {
    clock->end = (uint32_t) pace.endTick;
    clock->late = pace.stats.late;
    clock->exact = false;
    clock->due = (uint32_t) pace.slotTick + pace.slotLength * (uint32_t) VBLANK_TICKS;
#if defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__)
    uint32_t target = pace.slotStart + pace.slotLength;
    uint32_t count = fl.stampCount[0];
    __dmb();
    uint32_t tick = fl.stampTick[0];
    __dmb();
    uint32_t ahead = target - count;
    if (count != 0 && count == fl.stampCount[0] && count == flRealCounter(0) && 4u >= ahead) {
        clock->due = tick + ahead * (uint32_t) VBLANK_TICKS;
        clock->exact = true;
    }
#endif
}
#endif

#ifdef CTRPORT_PRESENTPUB
// presentpub (ctr_frame_pacer.h, ctr_presentpub.h): the bottom's mode changed under the flip lock, after the pacer's
// own drain: no bottom flip held for its slot and none GSP has not shown (bottomflip's kept flip counts as pending,
// its gspIsPresentPending wrap). Giving back with the game moved off the top only drops the ownership: the mover set
// the buffering (ctr_renderer.c's screens move, the game-over screen). The outcome is ctrPpApply's.
__attribute__((noinline, noipa, section(".text_presentpub"))) int CtrPacer_presentpubSet(CtrPpOwner* owner, bool want, bool gxDrained) {
    extern __typeof__(pace) ppPace __asm__("pace");
    extern uint8_t CtrScreens_pacerGame;
    const bool lockReady = ppPace.ready;
    if (lockReady) LightLock_Lock(&ppPace.lock);
    bool flips = ctrPpFlipsDrained(ppPace.holding && ppPace.heldBottom, gspIsPresentPending(GFX_BOTTOM));
    int done = ctrPpApply(owner, want, gxDrained && flips, CtrScreens_pacerGame == GFX_TOP);
    if (lockReady) LightLock_Unlock(&ppPace.lock);
    return done;
}
// presentpub's hint drop (z_fpsghost_hintpage.c CtrTap_dropHint): the flip lock taken (true) and let go (false) around
// its two steps, so no flip (a vblank's releaseHeld) lands between them. The caller holds the GX gate (gate, then pace).
__attribute__((noinline, noipa, section(".text_presentpub"))) void CtrPacer_presentpubFlips(bool lock) {
    extern __typeof__(pace) ppPace __asm__("pace");
    if (!ppPace.ready) return;
    if (lock) LightLock_Lock(&ppPace.lock);
    else LightLock_Unlock(&ppPace.lock);
}
#endif

#ifdef CTRPORT_BENCH_HELD
extern uint32_t CtrBenchHeld_watch;
void CtrBenchHeld_capture(uint32_t flip, bool bottom);
uint8_t CtrBenchHeld_probe(bool bottom);
void CtrBenchHeld_publish(uint32_t flip, uint8_t proof);
void CtrBenchHeld_swap(gfxScreen_t screen, bool hasStereo);
#ifndef CTRPORT_HELDSLOW
void CtrBenchHeld_libctruSwap(gfxScreen_t screen, bool hasStereo) __asm__("__real_gfxScreenSwapBuffers");
#endif

static struct {
    uint32_t watch, flip, sum;
    gfxScreen_t screen;
    bool counted;
    uint32_t timingWindow, captures, maxTicks;
    uint64_t totalTicks;
} heldScanout __attribute__((section(".bss_heldblack_late,\"aw\",%nobits @")));

void CtrBenchHeld_captureTiming(uint32_t window, uint64_t ticks[3]);
__attribute__((noipa, optimize("Os"), section(".text_heldblack")))
void CtrBenchHeld_captureTiming(uint32_t window, uint64_t ticks[3]) {
    ticks[0] = ticks[1] = ticks[2] = 0;
    if (!pace.ready) return;
    LightLock_Lock(&pace.lock);
    if (heldScanout.timingWindow == window) {
        ticks[0] = heldScanout.captures;
        ticks[1] = heldScanout.totalTicks;
        ticks[2] = heldScanout.maxTicks;
    }
    LightLock_Unlock(&pace.lock);
}

#if PACER_ADOPTS
// The outgoing page is intact before publication. Keep its proof with that adoption, not a previous interval ID.
// A lower bound below three is not sampled; a later adoption's hold then has no black proof.
static FL_TEXT uint8_t heldAdoptProof(int screen, bool continuous) {
    uint32_t watch = __atomic_load_n(&CtrBenchHeld_watch, __ATOMIC_ACQUIRE);
    bool sameWindow = heldScanout.watch != 0 && (heldScanout.watch & ~3u) == (watch & ~3u);
    uint8_t proof = 0;
    if (watch != 0 && continuous && screen == GFX_TOP && heldScanout.screen == screen && sameWindow &&
        (int32_t)(flRealCounter(screen) + 1u - pace.countedShown) >= 3) {
        uint32_t window = watch & ~3u;
        if (heldScanout.timingWindow != window) {
            heldScanout.timingWindow = window;
            heldScanout.captures = heldScanout.maxTicks = 0;
            heldScanout.totalTicks = 0;
        }
        uint32_t start = (uint32_t) svcGetSystemTick();
        proof = CtrBenchHeld_probe(((watch | heldScanout.watch) & 2u) != 0);
        uint32_t elapsed = (uint32_t) svcGetSystemTick() - start;
        ++heldScanout.captures;
        heldScanout.totalTicks += elapsed;
        if (elapsed > heldScanout.maxTicks) heldScanout.maxTicks = elapsed;
    }
    heldScanout.watch = watch;
    heldScanout.screen = (gfxScreen_t) screen;
    return proof;
}

static FL_TEXT void heldAdoptPublish(void) {
    uint32_t watch = __atomic_load_n(&CtrBenchHeld_watch, __ATOMIC_ACQUIRE);
    if (watch != 0 && (watch & ~3u) == (heldScanout.watch & ~3u))
        CtrBenchHeld_publish(pace.flipTotals.flips, pace.adoptBlack);
}
#endif

// Non-Old counts at swap; Old binds its black proof to the pending adoption instead (heldAdoptProof).
// Screen moves and uncounted swaps cannot establish an intact outgoing page.
__attribute__((noinline, noipa, optimize("Os"), section(".text_heldblack")))
void CtrBenchHeld_swap(gfxScreen_t screen, bool hasStereo) {
    uint32_t watch = __atomic_load_n(&CtrBenchHeld_watch, __ATOMIC_ACQUIRE);
    if (!PACER_ADOPTS && watch != 0 && pace.ready && screen == (gfxScreen_t) CtrScreens_pacerGame) {
        uint32_t flip = pace.flipTotals.flips;
        uint32_t sum = (uint32_t) pace.flipTotals.sum;
        bool sameWindow = heldScanout.watch != 0 && (heldScanout.watch & ~3u) == (watch & ~3u);
        if (screen == GFX_TOP && heldScanout.screen == screen && sameWindow && heldScanout.counted &&
            flip - heldScanout.flip == 1 && sum - heldScanout.sum >= 3) {
            uint32_t window = watch & ~3u;
            if (heldScanout.timingWindow != window) {
                heldScanout.timingWindow = window;
                heldScanout.captures = heldScanout.maxTicks = 0;
                heldScanout.totalTicks = 0;
            }
            uint32_t start = (uint32_t)svcGetSystemTick();
            CtrBenchHeld_capture(flip, ((watch | heldScanout.watch) & 2u) != 0);
            uint32_t elapsed = (uint32_t)svcGetSystemTick() - start;
            ++heldScanout.captures;
            heldScanout.totalTicks += elapsed;
            if (elapsed > heldScanout.maxTicks) heldScanout.maxTicks = elapsed;
        }
        heldScanout.counted = !sameWindow || flip != heldScanout.flip;
        heldScanout.watch = watch;
        heldScanout.flip = flip;
        heldScanout.sum = sum;
        heldScanout.screen = screen;
    }
#ifdef CTRPORT_HELDSLOW
    CtrMovehold_swapBody(screen, hasStereo);
#else
    CtrBenchHeld_libctruSwap(screen, hasStereo);
#endif
}
#endif
