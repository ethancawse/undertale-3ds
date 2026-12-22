// citro3d's frame and render target functions, from source/renderqueue.c of
// citro3d v1.7.1, altered so that the CPU can record a frame while the GPU
// still runs the one before (see ctr_gpu_queue.h). Being linked in, these take
// the place of libcitro3d's renderqueue.o, which defines nothing else.
//
// Changes from the original:
// - Frames alternate between two GX queues: citro3d's own and a second one.
// - CtrGpu_frameBeginOverlapped begins a frame without waiting for the GPU,
//   recording after the last frame's commands in the command buffer.
// - C3D_FrameEnd waits for the frame before, if it is still running, before
//   adding the screens' transfers and starting the queue.
// - The screens' transfers are held back in the queue until each screen's last
//   flip has been shown, and let through from the vblank callbacks (see
//   "Held-back transfers" below); the frame's draws start at once.
// - C3D_RenderTargetDelete no longer waits for the GPU: ctr_memory.c holds the
//   buffers' VRAM back until the GPU is done.
// - The queue's finish callback counts completions.
// - CtrGpu_frameEndBehind ends a frame that uses no screen without waiting for
//   the GPU: with a frame still running, it runs after it (fixed 2:1 frame
//   skip's unshown frames). A third queue then takes
//   the next frame.
//
// The original's notice:
//
//   Copyright (C) 2014-2018 fincs
//
//   This software is provided 'as-is', without any express or implied
//   warranty.  In no event will the authors be held liable for any
//   damages arising from the use of this software.
//
//   Permission is granted to anyone to use this software for any
//   purpose, including commercial applications, and to alter it and
//   redistribute it freely, subject to the following restrictions:
//
//   1. The origin of this software must not be misrepresented; you
//      must not claim that you wrote the original software. If you use
//      this software in a product, an acknowledgment in the product
//      documentation would be appreciated but is not required.
//   2. Altered source versions must be plainly marked as such, and
//      must not be misrepresented as being the original software.
//   3. This notice may not be removed or altered from any source
//      distribution.
#include "ctr_gpu_queue.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <3ds.h>
#include <citro3d.h>

#include "common.h"
#include "ctr_frame_pacer.h"
#ifdef ENABLE_WAD16
#include "ctr_bottom_view.h"
#include "ctr_layout.h"
#endif
#include "log.h"

#ifdef CTRPORT_PANEL_TRACE
// All mutations except the render thread's tap flag are under gateLock.
bool CtrPanel_tapHeld;
static void panelSubmit(unsigned targets, bool kept);
static void panelRelease(unsigned screen, u32 page);
static void panelComplete(void);
static void panelDrop(unsigned screen);
static void panelVblank(unsigned screen);
static void panelDump(void);
#endif

#ifdef CTRPORT_PLAY_TEST_BOOT
#include "z_heldslow.h"
static void heldTimingBottom(bool ready);
static void heldTimingFinish(bool completed, uint64_t queueTicks, uint64_t gpuTicks);
#endif
// flushcut (lab build option). With CtrFlushcut_bits bit 0 (diag/ctr_flushcut.inc,
// one binary for both arms) each command list is flushed by range as GSP takes it (GX_CMDLIST_FLUSH), so C3D_FrameEnd
// and CtrGpu_frameEndBehind skip their whole-heap GSPGPU_FlushDataCache; a CPU reader of GPU-written linear memory
// invalidates, and a linear render target is flushed when made (tools/analysis/test_gpu_cache_writers.py holds the
// rest). Bit 1: releaseReady's LCD register read (the [pace] shown-buffer count) is skipped on the frame-end path.
// Without the word every macro is 0, nothing or the call it stands for, and the file compiles as before.
// listflush (the product form of bits 0 and 1, CMake's CTRPORT_LISTFLUSH): the per-list flush, the linear target
// flush and copyShown's invalidate always in, the heap flush always out; no timing, no arm. Every listflush hunk is a
// call target: this file compiles to the default's code, function for function the same size, and
// only some callees differ, each in ctr_listflush.c's late text. In-place hunks moved DELTARUNE Old's hot pins (the
// link stopped) and UNDERTALE Old's hot AOT code. So FLUSHCUT_FLAG is 0 and FLUSHCUT_TARGET nothing here, as in the
// default; GX_ProcessCommandList's one call goes to CtrListflush_processCommandList (which adds GX_CMDLIST_FLUSH), the
// two heap flushes to CtrListflush_heapFlushGone (nothing), copyShown's memcpy to CtrListflush_copyShown (invalidate,
// then copy), and the linear target's flush is CMake's --wrap of CtrGpu_renderTargetAnywhere (its callers are in
// other objects). Bit 1: readScreenRegs reads through FLUSHCUT_LCD_READ, which fails on the
// main thread without an IPC. The main thread releases only at the frame end; the vblank and queue-finish releases
// (GSP event-thread callbacks) still read.
#if (defined(CTRPORT_FLUSHCUT) || defined(CTRPORT_LISTFLUSH)) && defined(CTR_GPU_KICK)
#error "flushcut/listflush can't go with the GPU kick: the kick drops GX_CMDLIST_FLUSH and keeps its own heap flushes"
#elif defined(CTRPORT_FLUSHCUT) && defined(CTRPORT_LISTFLUSH)
#error "flushcut (lab) and listflush (product) are the same change: build one"
#elif defined(CTRPORT_FLUSHCUT)
extern volatile u8 CtrFlushcut_bits;
void CtrFlushcut_frameEnd(void);
#define FLUSHCUT_FLAG ((CtrFlushcut_bits & 1u) != 0 ? GX_CMDLIST_FLUSH : 0)
#define FLUSHCUT_SKIP_REGS ((CtrFlushcut_bits & 2u) != 0)
#define FLUSHCUT_FRAME_END() CtrFlushcut_frameEnd()
#define FLUSHCUT_TARGET(tex) \
    do { if (FLUSHCUT_FLAG && !addrIsVRAM((tex)->data)) GSPGPU_FlushDataCache((tex)->data, (tex)->size); } while (0)
#define FLUSHCUT_LCD_READ GSPGPU_ReadHWRegs
#define FLUSHCUT_PROCESS_LIST GX_ProcessCommandList
#define FLUSHCUT_HEAP_FLUSH GSPGPU_FlushDataCache
#define FLUSHCUT_COPY memcpy
#elif defined(CTRPORT_LISTFLUSH)
#define FLUSHCUT_FLAG 0
#define FLUSHCUT_SKIP_REGS 0
#define FLUSHCUT_FRAME_END() ((void) 0)
#define FLUSHCUT_TARGET(tex) ((void) 0)
Result CtrListflush_screenRegs(u32 regAddr, u32* data, u8 size);
Result CtrListflush_processCommandList(u32* buf0a, u32 buf0s, u8 flags);
Result CtrListflush_heapFlushGone(const void* adr, u32 size);
void* CtrListflush_copyShown(void* to, const void* from, size_t bytes);
#define FLUSHCUT_LCD_READ CtrListflush_screenRegs
#define FLUSHCUT_PROCESS_LIST CtrListflush_processCommandList
#define FLUSHCUT_HEAP_FLUSH CtrListflush_heapFlushGone
#define FLUSHCUT_COPY CtrListflush_copyShown
#else
#define FLUSHCUT_FLAG 0
#define FLUSHCUT_SKIP_REGS 0
#define FLUSHCUT_FRAME_END() ((void) 0)
#define FLUSHCUT_TARGET(tex) ((void) 0)
#define FLUSHCUT_LCD_READ GSPGPU_ReadHWRegs
#define FLUSHCUT_PROCESS_LIST GX_ProcessCommandList
#define FLUSHCUT_HEAP_FLUSH GSPGPU_FlushDataCache
#define FLUSHCUT_COPY memcpy
#endif

// ===[ citro3d internals (its internal.h) ]===

// The start of citro3d's context, which is where its queue and command buffer are.
typedef struct {
    gxCmdQueue_s gxQueue;
    u32* cmdBuf;
    size_t cmdBufSize; // in words
} CitroContextHead;

extern uint8_t __C3D_Context[];
#define CITRO_CONTEXT ((CitroContextHead*) (void*) __C3D_Context)

bool C3Di_SplitFrame(u32** pBuf, u32* pSize);
void C3Di_RenderQueueInit(void);
void C3Di_RenderQueueExit(void);
void C3Di_RenderQueueWaitDone(void);
void C3Di_RenderQueueEnableVBlank(void);
void C3Di_RenderQueueDisableVBlank(void);

static inline bool addrIsVRAM(const void* addr) {
    u32 vaddr = (u32) addr;
    return vaddr >= OS_VRAM_VADDR && vaddr < OS_VRAM_VADDR + OS_VRAM_SIZE;
}

static inline vramAllocPos addrGetVRAMBank(const void* addr) {
    u32 vaddr = (u32) addr;
    return vaddr < OS_VRAM_VADDR + OS_VRAM_SIZE / 2 ? VRAM_ALLOC_A : VRAM_ALLOC_B;
}

// ===[ State ]===

static C3D_RenderTarget *firstTarget, *lastTarget;
static C3D_RenderTarget* linkedTarget[3];

static TickCounter cpuTime;

static bool inFrame, inSafeTransfer;

#if defined(CTRPORT_DRAWPATH) && defined(ENABLE_WAD16)
#include "ctr_held_guard.h"
bool CtrGpu_heldPassGuarded, CtrGpu_heldPanelsReady, CtrGpu_heldBottomLent, CtrGpu_lastPassKeptScreens;
uint8_t CtrGpu_heldLender; // the lent bottom's taker, main's yield's (z_savewarn.c SW_*; 0 none known)
static CtrHeldGuard heldGuard;
// CtrDrawpath_guardHeldPass: the guard, tagged with the GPU frame it is armed in.
void CtrGpu_armHeldPass(void);
__attribute__((section(".text_m0b"))) void CtrGpu_armHeldPass(void) {
    CtrGpu_heldPanelsReady = false;
    CtrGpu_heldPassGuarded = true;
    ctrHeldGuardArm(&heldGuard, inFrame);
}
// ctr_renderer.c's endFrameEarly and resumeFrame, around their C3D_FrameEnd and C3D_FrameBegin: a split of one
// frame (the GPU runs what is recorded so far), which neither takes the guard nor begins a frame.
void CtrGpu_splitFrame(bool on);
__attribute__((section(".text_m0b"))) void CtrGpu_splitFrame(bool on) {
    ctrHeldGuardSplit(&heldGuard, on);
}
// ctr_m0b_hold.inc defines it in the builds that set the guard; weak, so a drawpath build without that hold side
// links (it never sets the guard, so the call is never reached there).
bool CtrM0b_publishHeldPass(bool panelsReady) __attribute__((weak));

// Held passes published with the top panel alone, the bottom screen lent (CtrDrawpath_present), by the lender main's
// yield chose (`lender`: z_savewarn.c's SW_BENCH 1, SW_MENU 2, SW_SAVE 3; any other, none known), never silent: the
// performance test's is expected (its set-up and settle run the game); the others are not (the options menu and the
// save warning pause the game and give the screen back with a settle frame first). Each lender's first is said at once,
// and its exact count at the next frame end with no held pass (`lender` -1: the hold is over, or paused), so no pass
// goes unsaid and none is filed under another lender.
static __attribute__((noinline, section(".text_m0b"))) void gpuHeldBottomLent(int lender) {
    static const char* const by[4] = {"the performance test has it", "the options menu has it", "the save warning has it",
                                      "no lender known"};
    static uint32_t count[4], said[4];
    static bool open;
    if (lender < 0 && !open) return;
    if (lender >= 0) {
        count[lender >= 1 && lender <= 3 ? lender - 1 : 3]++;
        open = true;
    }
    for (unsigned c = 0; c < 4; ++c) {
        if (count[c] == said[c] || (lender >= 0 && said[c] != 0)) continue;
        said[c] = count[c];
        if (c == 0)
            logInfo("GPU: DP_HELD_BOTTOM_LENT: a held pass was published with the top panel alone, the bottom screen lent "
                    "(%s) (expected; %u so far)\n", by[c], (unsigned) count[c]);
        else
            logWarn("GPU: DP_HELD_BOTTOM_LENT: a held pass was published with the top panel alone, the bottom screen lent "
                    "(%s) (unexpected; %u so far)\n", by[c], (unsigned) count[c]);
    }
    if (lender < 0) open = false;
}

// Only the render thread writes these flags. Keep the preceding frame's
// queued transfers/flips intact. With no new used output, the usual queue
// still runs all offscreen commands and publishes neither LCD.
static __attribute__((noinline, section(".text_m0b"))) void gpuFinishHeldPass(void) {
    if (ctrHeldGuardSplitEnd(&heldGuard)) return; // a split end (endFrameEarly): the frame goes on, its guard too
    CtrGpu_lastPassKeptScreens = false;
    if (!CtrGpu_heldPassGuarded) {
        gpuHeldBottomLent(-1);
        return;
    }
    CtrGpu_heldPassGuarded = false;
    uint32_t armedAt = heldGuard.armedAt;
    bool armedInFrame = heldGuard.armedInFrame;
    if (ctrHeldGuardTake(&heldGuard) != 1) { // its own GPU frame never reached an end: dropped, shown as today, and said
        CtrGpu_heldPanelsReady = false;
        uint32_t n = heldGuard.stale;
        if (n <= 8 || (n & (n - 1)) == 0)
            logWarn("GPU: DP_HELD_GUARD_STALE: a held pass's guard armed %s %u reached the end of GPU frame %u; dropped, "
                    "published as today (unexpected; %u so far)\n", armedInFrame ? "in GPU frame" : "outside a GPU frame, after frame",
                    (unsigned) armedAt, (unsigned) heldGuard.begins, (unsigned) n);
        return;
    }
    // Every LCD the game has this pass gets the pass's panel: the top, and the bottom unless the path said main lent it
    // (CtrDrawpath_present); a lent bottom's LCD gets nothing of the pass (no target linked there), else it is not whole.
    bool pair = CtrGpu_heldPanelsReady && linkedTarget[0] != nullptr && linkedTarget[0]->used &&
                (CtrGpu_heldBottomLent ? linkedTarget[2] == nullptr : linkedTarget[2] != nullptr && linkedTarget[2]->used);
    CtrGpu_heldPanelsReady = false;
    if (CtrM0b_publishHeldPass == nullptr) { // a guard with no hold side to answer it: shown as today, and said
        static uint32_t unanswered;
        uint32_t n = ++unanswered;
        if (n <= 8 || (n & (n - 1)) == 0)
            logWarn("GPU: DP_HELD_NO_PUBLISHER: a held pass was guarded with no CtrM0b_publishHeldPass; published as today "
                    "(unexpected; %u so far)\n", (unsigned) n);
        return;
    }
    if (CtrM0b_publishHeldPass(pair)) {
        if (pair && CtrGpu_heldBottomLent) gpuHeldBottomLent(CtrGpu_heldLender); // shown with the top panel alone: said
        return;
    }
    for (unsigned i = 0; i < 3; ++i)
        if (linkedTarget[i] != nullptr) linkedTarget[i]->used = false;
    CtrGpu_lastPassKeptScreens = true;
}
#define GPU_FINISH_HELD_PASS() gpuFinishHeldPass()
#define GPU_NOTE_FRAME_BEGIN() (ctrHeldGuardBegin(&heldGuard), CtrGpu_shotBottomForget(nullptr))
#else
#define GPU_FINISH_HELD_PASS() ((void) 0)
#define GPU_NOTE_FRAME_BEGIN() CtrGpu_shotBottomForget(nullptr) // a frame begun: no screenshot owner (ctr_gpu_queue.h)
#endif
static bool needSwapTop, needSwapBot, isTopStereo;
// statslog: the last frame end with transfers sent the Bottom none (main thread). See CtrGpu_bottomReleased.
static bool bottomQuiet;

// statslog: C3D_FrameEnd is the one place every game
// picture for the Bottom goes, whoever drew it (dialogue, Split, Original's pad or twin, a release's black). A frame
// end that sends one claims the consoles' panel before its transfer can run; one that sends pictures but none to the
// Bottom lets main hand the panel back (CtrGpu_bottomReleased). A frame end with no transfer (a skipped frame) says
// neither.
static void panelFrameEnd(bool bottomSent, bool anySent) {
    extern bool CtrScreens_consolesOnTop;
    extern void CtrLog_claimPanel(void);
    if (bottomSent) {
        bottomQuiet = false;
        if (!CtrScreens_consolesOnTop) CtrLog_claimPanel();
    } else if (anySent) {
        bottomQuiet = true;
    }
}

static float framerate = 60.0f;
static float framerateCounter[2] = { 60.0f, 60.0f };
static u32 frameCounter[2];
static void (*frameEndCb)(void*);
static void* frameEndCbData;

#if defined(ENABLE_WAD16)
// The menu lift's producer and its queue are joined by the actual display transfer, after the retained-pass verdict.
// A hold, a missing target or a dropped transfer must never be taken for the new picture.
static struct {
    const C3D_RenderTarget* target;
    void (*held)(void*);
    void* param;
} tapBottom __attribute__((section(".bss.taphold"))); // main: a watch (no callback) or a guarded hold
static bool tapBottomInRun __attribute__((section(".bss.taphold"))); // gateLock
static bool tapBottomShown __attribute__((section(".bss.taphold"))); // gateLock
// Original's twin: the present tags the Bottom target it drew (main thread). Only that target's transferred picture
// carries the tag into the run. The pacer can hold its swap, and GSP may still have it pending once issued; until
// both have drained the preceding picture keeps its authority. A foreign Bottom publication replaces it with none.
typedef struct {
    u32 menu, owner;
    bool on, tappable;
} TapTwinId;
static struct {
    TapTwinId id;
    const C3D_RenderTarget* target;
} tapTwin __attribute__((section(".bss.taphold"))); // main
static TapTwinId tapTwinRun __attribute__((section(".bss.taphold")));   // gateLock
static TapTwinId tapTwinShown __attribute__((section(".bss.taphold"))); // gateLock
static TapTwinId tapTwinPending __attribute__((section(".bss.taphold"))); // gateLock
static bool tapTwinAwaiting __attribute__((section(".bss.taphold"))); // gateLock; includes a pending foreign swap
// C3D_FrameEnd after its transfers (gateLock): the run carries the tag only when its own target is the Bottom target
// transferred (bottom; none: no Bottom transfer), and a frame end that transferred anything uses the tag up (an early
// end, every screen undrawn, transfers nothing and leaves it to the real one).
static inline void tapTwinLatch(const C3D_RenderTarget* bottom, bool transfers) {
    tapTwinRun = bottom != nullptr && bottom == tapTwin.target ? tapTwin.id : (TapTwinId) {0};
    if (transfers) tapTwin.target = nullptr;
}
// gateLock held, as at releaseReady's pacer check. Read before replacing a pending identity and before using the
// shown one. No wait: while the next swap is pending, its predecessor may still take a stroke on the same menu.
static __attribute__((noinline, noipa, section(".text_taphold"))) void tapTwinDrain(void) {
    if (CtrPacer_screenReady(GFX_BOTTOM)) {
        tapTwinShown = tapTwinPending;
        tapTwinAwaiting = false;
    }
}
static inline void tapTwinFlipped(void) {
    tapTwinPending = tapTwinRun;
    tapTwinAwaiting = tapTwinRun.on || tapTwinShown.on;
    tapTwinRun = (TapTwinId) {0};
}
#endif

// Frames alternate between these: citro3d's queue and a second one. Without
// the second, frames wait for each other as citro3d's do. The third is made
// when CtrGpu_frameEndBehind is first used: a frame begun while one frame is
// on the GPU and another handed over behind it takes it.
static gxCmdQueue_s secondQueue, thirdQueue;
static gxCmdQueue_s* queues[3];
static int queueIndex;
static bool overlapReady;
// A frame handed over behind the one on the GPU (CtrGpu_frameEndBehind); that
// one's finish starts it, and the GPU counts as busy until it is done too.
static gxCmdQueue_s* volatile pendingQueue;
// Words of the command buffer: where the last frame's commands ended, where
// this frame's began, and whether it may still go on at the start.
static u32 ringEnd;
static u32 frameStart;
static bool mayWrap;
static volatile u32 completions;
// Queue runs started, which hand the GPU what was queued.
static u32 queueRuns;
// The recording's epoch, main thread only: a new one at each frame's begin and at each mid-frame hand-over of the
// commands recorded so far (K, the GPU kick's seals), never when the GSP thread starts a queue handed over before.
// A texture copy's ticket (CtrGpu_lastQueued) holds it; CtrGpu_cancelCopy takes back only a copy of this epoch.
static u32 recordEpoch;
static uint64_t waitTicks, waitTotalTicks;


static void C3Di_RenderTargetDestroy(C3D_RenderTarget* target);

static inline gxCmdQueue_s* boundQueue(void) {
    return queues[queueIndex] != nullptr ? queues[queueIndex] : &CITRO_CONTEXT->gxQueue;
}

// ===[ Overlap ]===

// Starts a queue, noting that its finish callback is to come.
#ifdef CTRPORT_RENDER_TIMING
// What the GPU's time goes on, from when each GX command finishes: the time
// since the one before finished (or the queue started) is charged to it.
// GSP runs the commands one after another.
static volatile uint64_t opLastTick;
static volatile uint64_t opTicks[CTR_GPU_OP_KINDS];
static volatile uint32_t opCounts[CTR_GPU_OP_KINDS];

static volatile bool tracing;
static volatile uint32_t traceCount;
static CtrGpuTraceOp traceOps[CTR_GPU_TRACE_MAX];
// The commands of each queue run since CtrGpu_traceStart, as it starts.
static gxCmdEntry_s traceEntries[CTR_GPU_TRACE_MAX];
static uint32_t traceEntryCount;

static void onGpuOpDone(void* data) {
    uint32_t kind = (uint32_t) (uintptr_t) data;
    uint64_t now = svcGetSystemTick();
    opTicks[kind] += now - opLastTick;
    opCounts[kind]++;
    if (tracing && CTR_GPU_TRACE_MAX > traceCount) {
        traceOps[traceCount] = (CtrGpuTraceOp) { (uint8_t) kind, (uint32_t) (now - opLastTick) };
        traceCount++;
    }
    opLastTick = now;
}

void CtrGpu_traceStart(void) {
    traceCount = 0;
    traceEntryCount = 0;
    tracing = true;
}

uint32_t CtrGpu_traceTake(CtrGpuTraceOp* ops, gxCmdEntry_s* entries, uint32_t* entryCount) {
    tracing = false;
    uint32_t n = traceCount;
    memcpy(ops, traceOps, n * sizeof(CtrGpuTraceOp));
    memcpy(entries, traceEntries, traceEntryCount * sizeof(gxCmdEntry_s));
    *entryCount = traceEntryCount;
    return n;
}

static void setOpCallbacks(bool on) {
    gspSetEventCallback(GSPGPU_EVENT_P3D, on ? onGpuOpDone : nullptr, (void*) (uintptr_t) CTR_GPU_OP_DRAW, false);
    gspSetEventCallback(GSPGPU_EVENT_PSC0, on ? onGpuOpDone : nullptr, (void*) (uintptr_t) CTR_GPU_OP_FILL, false);
    gspSetEventCallback(GSPGPU_EVENT_PSC1, on ? onGpuOpDone : nullptr, (void*) (uintptr_t) CTR_GPU_OP_FILL, false);
    gspSetEventCallback(GSPGPU_EVENT_PPF, on ? onGpuOpDone : nullptr, (void*) (uintptr_t) CTR_GPU_OP_COPY, false);
}

void CtrGpu_takeOpStats(CtrGpuOpStats* out) {
    for (int i = 0; CTR_GPU_OP_KINDS > i; i++) {
        out->ms[i] = (float) ((double) opTicks[i] / CPU_TICKS_PER_MSEC);
        out->count[i] = opCounts[i];
        opTicks[i] = 0;
        opCounts[i] = 0;
    }
}
#endif

// ===[ Held-back transfers ]===
//
// A frame's screen transfers write the buffer each screen shows until its
// last flip takes effect on a vblank, so they can't run before then. citro3d
// started the frame's whole queue only after that (the frame pacer waited for
// the flips), and the GPU sat idle from finishing one frame to the next
// vblank whenever it was the slow part. Here the frame's draws start as soon
// as the frame ends, and its transfers wait in the queue: libctru hands the
// GPU a queue's entries up to numEntries only, so the transfers are kept
// past it and moved in, a screen at a time, once that screen has no flip
// pending in GSP or held by the frame pacer. The vblank callbacks (on the GSP
// event thread, which also runs the queue's interrupts, one at a time) and
// C3D_FrameEnd let them through; each screen's destination is read then,
// when its last flip has been asked for, as citro3d reads it.
//
// A frame is done when its transfers have run too: libctru marks the queue
// idle (gxCmdQueueWait returns) and calls the finish callback once the draws
// are done, and again after the transfers. frameBusy and doneEvent cover both.
typedef struct {
    gfxScreen_t screen;
    gfx3dSide_t side;
} HeldTransfer;

static LightLock gateLock;
static LightEvent doneEvent;
// Work handed to the GPU isn't done yet (its transfers included).
static volatile bool frameBusy;
// The queue the GPU runs, its transfers still held back (they follow its
// numEntries, in this order), and whether the GPU has run out of the rest.
static gxCmdQueue_s* runQueueNow;
static HeldTransfer held[3];
static u32 heldCount;
static bool drawsDone;
// The GPU's time on the frame so far, the time its work last (re)started,
// and the last finished frame's total, in ticks.
static uint64_t frameGpuTicks, segmentStart, lastGpuTicks;
// What the queue run last is: a frame with screen transfers, one without
// (an unshown frame), or one of citro3d's one-off transfers. And when it began.
typedef enum { RUN_SCREENS, RUN_NO_SCREENS, RUN_OTHER } RunKind;
static RunKind runKind;
static uint64_t runStart;
// The GPU's time on finished frames by kind (RUN_SCREENS, RUN_NO_SCREENS),
// since CtrGpu_takeFrameGpuStats.
static uint64_t kindTicks[2], kindMaxTicks[2];
static uint32_t kindFrames[2];
// Test hook (CtrGpu_setSimulatedGpu): a frame's draws count as done no sooner
// than simTicks[kind] after its queue began. A finish that comes earlier is
// put off (once per run) and made by simThread at simDue.
static uint64_t simTicks[2];
static bool simPutOff;
static gxCmdQueue_s* volatile simQueue;
static volatile uint64_t simDue;
static LightEvent simEvent;
static Thread simThread;
// When the GPU last ran out of work.
static uint64_t idleStart;
static CtrGpuPaceStats paceStats;
// Set by CtrGpu_setGateEnabled(false), the tear check's negative control.
static bool gateOff;
// For hang reports: where the GSP event thread is in the callbacks below, the
// step releaseReady is on (either thread), and the vblank callbacks run.
static const char* volatile gspAt = "not in a callback";
static const char* volatile gateStep = "none";
static volatile uint32_t vblankCallbacks[2];

// The last gate events, for hang reports.
typedef struct {
    const char* what;
    void* from;
    gxCmdQueue_s* queue;
    u16 entries, sent, done;
    u8 held, busy, drawsDone, running;
    u32 vblank;
} GateEvent;
#define GATE_EVENTS 32
static GateEvent gateEvents[GATE_EVENTS];
static volatile u32 gateEventCount;
bool __real_gxCmdQueueWait(gxCmdQueue_s* queue, s64 timeout);

static void noteEvent(const char* what, gxCmdQueue_s* queue, void* from) {
    u32 i = __atomic_fetch_add(&gateEventCount, 1, __ATOMIC_RELAXED) % GATE_EVENTS;
    GateEvent* e = &gateEvents[i];
    e->what = what;
    e->from = from;
    e->queue = queue;
    e->entries = queue != nullptr ? queue->numEntries : 0;
    e->sent = queue != nullptr ? queue->curEntry : 0;
    e->done = queue != nullptr ? queue->lastEntry : 0;
    e->held = (u8) heldCount;
    e->busy = frameBusy;
    e->drawsDone = drawsDone;
    e->running = !__real_gxCmdQueueWait(queue, 0);
    e->vblank = vblankCallbacks[0];
}
// With gateLock held: done with the queue run last, transfers and flips included.
static void finishFrame(gxCmdQueue_s* queue);

// A screen's buffers and which one it shows, read from the LCD's registers
// (physical addresses). GSP sets them on the vblank that takes a flip.
typedef struct {
    u32 a, b, select;
} ScreenRegs;

static bool readScreenRegs(gfxScreen_t screen, gfx3dSide_t side, ScreenRegs* out) {
    u32 base = screen == GFX_TOP ? 0x400400 : 0x400500;
    u32 regs[5]; // 0x68: left buffer A, 0x6C: left B, 0x70, 0x74, 0x78: which one shows (bit 0)
    if (R_FAILED(FLUSHCUT_LCD_READ(base + 0x68, regs, sizeof(regs)))) return false;
    out->a = regs[0];
    out->b = regs[1];
    out->select = regs[4];
    if (side == GFX_RIGHT) {
        u32 right[2]; // 0x94: right buffer A, 0x98: right B
        if (R_FAILED(FLUSHCUT_LCD_READ(base + 0x94, right, sizeof(right)))) return false;
        out->a = right[0];
        out->b = right[1];
    }
    return true;
}

#ifdef ENABLE_WAD16
// A popup's hit map belongs to its completed Bottom pixels, not to the twin tag or to a frame's swap request.
#define LIFT_CODE __attribute__((noinline, noipa, section(".text.late.liftscan")))
enum { LIFT_FIRST = 82, LIFT_END = 403, LIFT_LINES = 414, LIFT_MAX_LINE_TICKS = 11000 };
typedef struct {
    int32_t object;
    uint32_t owner, floors;
    float ox, oy;
} LiftMap;
static struct {
    struct {
        LiftMap map;
        const void *target, *color;
        u32 recording;
    } stage;
    struct {
        LiftMap map;
        gxCmdQueue_s* queue;
        u32 source, front;
    } held;
    struct {
        LiftMap map;
        gxCmdQueue_s* queue;
        u32 source, page, destination;
        u16 entry;
        bool finished, spare, selected;
        u64 tick; // completed/selected scan anchor
    } write;
    LiftMap shown;
    const void* backing;
    u32 shownPage, epoch;
    bool timing;
} lift __attribute__((section(".bss.late.liftscan"))); // gateLock covers all fields; epoch is never recycled

static bool liftScope(const LiftMap* a, int32_t object, u32 owner, u32 floors) {
    return a->object == object && a->owner == owner && a->floors == floors;
}

static bool liftSame(const LiftMap* a, const LiftMap* b) {
    return liftScope(a, b->object, b->owner, b->floors) && a->ox == b->ox && a->oy == b->oy;
}

static void liftRevoke(void) {
    lift.shown.floors = 0;
    lift.backing = lift.stage.target = nullptr;
    lift.held.queue = nullptr;
    lift.write.page = 0;
}

static bool liftInterrupted __attribute__((section(".bss.late.liftscan")));
uint32_t CtrLift_interrupts __attribute__((section(".bss.late.liftscan"))); // suspends, sleeps and their ends (the main thread's)
LIFT_CODE void CtrLift_interrupt(void) {
    CtrLift_interrupts++;
    __atomic_store_n(&liftInterrupted, true, __ATOMIC_RELEASE);
}

static void liftCheckInterrupt(void) {
    if (__atomic_exchange_n(&liftInterrupted, false, __ATOMIC_ACQ_REL)) {
        liftRevoke();
        lift.timing = false;
    }
}

LIFT_CODE void CtrLift_forget(void) {
    LightLock_Lock(&gateLock);
    liftRevoke();
    lift.timing = false;
    LightLock_Unlock(&gateLock);
}

LIFT_CODE void CtrLift_stage(const void* target, const void* color, int32_t object, uint32_t owner,
                             uint32_t floors, float ox, float oy) {
    LiftMap map = {object, owner, floors, ox, oy};
    LightLock_Lock(&gateLock);
    liftCheckInterrupt();
    if ((lift.backing && lift.backing != target) ||
        (lift.shown.floors && !liftSame(&lift.shown, &map)) ||
        (lift.held.queue && !liftSame(&lift.held.map, &map)) ||
        (lift.write.page && !liftSame(&lift.write.map, &map))) liftRevoke();
    lift.stage.map = map;
    lift.backing = lift.stage.target = target;
    lift.stage.color = color;
    lift.stage.recording = recordEpoch;
    LightLock_Unlock(&gateLock);
}

LIFT_CODE uint32_t CtrLift_shown(int32_t object, uint32_t owner, uint32_t floors, float* ox, float* oy) {
    LightLock_Lock(&gateLock);
    liftCheckInterrupt();
    u32 epoch = 0;
    if ((lift.shown.floors && !liftScope(&lift.shown, object, owner, floors)) ||
        (lift.stage.target && !liftScope(&lift.stage.map, object, owner, floors)) ||
        (lift.held.queue && !liftScope(&lift.held.map, object, owner, floors)) ||
        (lift.write.page && !liftScope(&lift.write.map, object, owner, floors))) liftRevoke();
    if (lift.shown.floors) {
        *ox = lift.shown.ox;
        *oy = lift.shown.oy;
        epoch = lift.epoch;
    }
    LightLock_Unlock(&gateLock);
    return epoch;
}

// The SAVE page's reader (CtrSavePage_adopted) names no scope: it reads the shown map as it is and judges it against
// the live game. Unlike CtrLift_shown, a scope it doesn't expect revokes nothing.
uint32_t CtrLift_peek(int32_t* object, uint32_t* owner, uint32_t* floors, float* ox, float* oy) {
    LightLock_Lock(&gateLock);
    liftCheckInterrupt();
    u32 epoch = 0;
    if (lift.shown.floors) {
        *object = lift.shown.object;
        *owner = lift.shown.owner;
        *floors = lift.shown.floors;
        *ox = lift.shown.ox;
        *oy = lift.shown.oy;
        epoch = lift.epoch;
    }
    LightLock_Unlock(&gateLock);
    return epoch;
}

// The phase bounds below are for the stock 450 x 414 timing (nominal 10824 ARM11 ticks per line, as in flPhase).
// 11000 bounds a supported stock line from above; a visible scan takes more than 10 ms. A failed read proves neither.
static bool liftPhase(u32* line) {
    if (!lift.timing) {
        u32 regs[22];
        if (R_FAILED(GSPGPU_ReadHWRegs(0x400500, regs, sizeof(regs))) || regs[0] != 450u || regs[9] != 413u ||
            (regs[16] & 0xffffu) != 404u) return false;
        lift.timing = true;
    }
    return R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400554, line, sizeof(*line))) && *line < LIFT_LINES;
}

static LIFT_CODE void liftTargetGone(const C3D_RenderTarget* target) {
    LightLock_Lock(&gateLock);
    if (lift.backing == target) liftRevoke();
    LightLock_Unlock(&gateLock);
}

static LIFT_CODE void liftBind(gxCmdQueue_s* queue, const C3D_RenderTarget* bottom, bool gated) {
    if (bottom) {
        if (!gated || bottom != lift.stage.target || bottom->frameBuf.colorBuf != lift.stage.color ||
            lift.stage.recording != recordEpoch || bottom->side != GFX_LEFT) liftRevoke();
        else {
            lift.held.queue = queue;
            lift.held.map = lift.stage.map;
            lift.held.source = (u32)(uintptr_t)lift.stage.color;
            lift.held.front = 0;
        }
    }
    lift.stage.target = nullptr;
}

// The finished write's page is selected, and any required in-place scan has been proved.
static LIFT_CODE bool liftAdopt(void) {
    if (!lift.shown.floors) {
        if (lift.epoch == UINT32_MAX) {
            liftRevoke();
            return false;
        }
        ++lift.epoch;
    }
    lift.shown = lift.write.map;
    lift.shownPage = lift.write.page;
    lift.write.page = 0;
    return true;
}

static LIFT_CODE void liftRelease(gxCmdQueue_s* queue, const gxCmdEntry_s* entry, u32 page, u32 front) {
    // Do not claim a Bottom destination that the hint painter or presentpub's early swap also owns.
    extern u8* CtrTap_paintFramebuffer(gfxScreen_t, gfx3dSide_t);
    if (lift.held.queue != queue || (entry->data[0] & 0xffu) != 3u || lift.held.source != entry->data[1] ||
        !page || gateOff || CtrTap_paintFramebuffer(GFX_BOTTOM, GFX_LEFT)
#ifdef CTRPORT_PRESENTPUB
        || CtrGpu_ppPublish != 0 || CTR_PP_OWNS()
#endif
    ) {
        liftRevoke();
        return;
    }
    // A paced Bottom flip can latch before VBlank0 releases the next transfer, ahead of VBlank1.
    // The ready gate already sampled the selected page. Credit the preceding finished spare before
    // replacing its receipt; an in-place write still needs liftVblank's full-scan proof.
    if (front && front == lift.write.page && lift.write.finished && lift.write.spare && !liftAdopt()) return;
    lift.write.map = lift.held.map;
    lift.held.queue = nullptr;
    lift.write.queue = queue;
    lift.write.source = entry->data[1];
    lift.write.page = page;
    lift.write.destination = entry->data[2];
    lift.write.entry = (u16)(entry - queue->entries);
    lift.write.spare = front && page != front;
    lift.write.selected = front == page;
    // Keep the identical hit map only while its proven page is still selected,
    // even if a redraw writes the spare. This says nothing about pixel equality.
    if (!liftSame(&lift.shown, &lift.write.map) ||
        !(lift.write.selected ? lift.shownPage == page : lift.write.spare && lift.shownPage == front))
        lift.shown.floors = 0;
    lift.write.finished = false;
}

// Called by the real queue-finish path, before its own Bottom swap (never the draws-only or drop path).
static LIFT_CODE void liftComplete(gxCmdQueue_s* queue) {
    if (!lift.write.page || lift.write.finished) return;
    u16 index = lift.write.entry;
    if (queue != lift.write.queue || index >= queue->numEntries || queue->lastEntry <= index ||
        (queue->entries[index].data[0] & 0xffu) != 3u || queue->entries[index].data[1] != lift.write.source ||
        queue->entries[index].data[2] != lift.write.destination) {
        liftRevoke();
        return;
    }
    if (!lift.write.selected && !lift.write.spare) {
        // The exact transfer finished, but no release-side selection sample survived. Read before our swap:
        // the gate had already drained the preceding swap, and this frame has not asked for one yet.
        ScreenRegs regs;
        if (readScreenRegs(GFX_BOTTOM, GFX_LEFT, &regs)) {
            u32 front = regs.select & 1u ? regs.b : regs.a;
            lift.write.selected = front == lift.write.page;
            lift.write.spare = front && !lift.write.selected;
        }
    }
    lift.write.tick = svcGetSystemTick(); // upper bound on GX completion and any completion-side selection sample
    lift.write.finished = true;
}

static LIFT_CODE void liftVblank(void) {
    if (!lift.write.page || !lift.write.finished || !CtrPacer_screenReady(GFX_BOTTOM)) return;
    ScreenRegs regs;
    if (!readScreenRegs(GFX_BOTTOM, GFX_LEFT, &regs) ||
        (regs.select & 1u ? regs.b : regs.a) != lift.write.page) {
        liftRevoke();
        return;
    }
    if (!lift.write.spare && !lift.shown.floors) {
        // A new in-place picture needs a whole visible scan after completion. With no intervening foreign write or
        // publication, the observed selected page owns that scan. An unclassified destination first needs selection.
        u64 now = svcGetSystemTick(); // lower bound on the line sample time
        u32 line;
        if (!lift.write.selected) {
            lift.write.selected = true;
            lift.write.tick = svcGetSystemTick(); // after the first confirmed selection read
            return;
        }
        if (!liftPhase(&line)) {
            liftRevoke();
            return;
        }
        // During active scan, count back to the preceding scan, not the one that has yet to finish.
        u32 sinceStart = line + (line < LIFT_END ? LIFT_LINES : 0u) - LIFT_FIRST + 1u;
        if (now - lift.write.tick < sinceStart * LIFT_MAX_LINE_TICKS) return;
    }
    liftAdopt();
}
#undef LIFT_CODE
#endif

// The first few transfers into a shown buffer since CtrGpu_logShownWrites.
typedef struct {
    gfxScreen_t screen;
    gfx3dSide_t side;
    bool atFrameEnd;
    u32 vblank, to;
    ScreenRegs regs;
} ShownWrite;
#define SHOWN_WRITES_KEPT 4
static ShownWrite shownWrites[SHOWN_WRITES_KEPT];
static u32 shownWritesKept;
// Each screen's last transfer destination (physical): top left, top right, bottom.
static u32 lastTo[3];

// dlgblank (UNDERTALE; the file's end): a bottom transfer into the buffer on screen waits for the
// bottom's blank. Only these two calls change here, and to the compiler they stay outside calls (assembler names), so
// it orders and compiles the functions above the late code as before.
#if defined(ENABLE_WAD16)
bool blankBottomReady(gfxScreen_t screen) __asm__("CtrBlank_bottomReady");
void blankVblank1Lock(LightLock* lock) __asm__("CtrBottomPaint_vblank1Lock");
#define BLANK_BOTTOM_READY blankBottomReady
#define BLANK_VBLANK1_LOCK blankVblank1Lock
#else
#define BLANK_BOTTOM_READY CtrPacer_screenReady
#define BLANK_VBLANK1_LOCK LightLock_Lock
#endif
#if defined(ENABLE_WAD16) && defined(CTRPORT_HELDSLOW)
// heldslow's bottom count (the file's end): releaseReady asks it, and it asks dlgblank. A declaration
// only, by assembler name as above, so the functions above the late code compile and order as before.
bool hsbBottomReady(gfxScreen_t screen) __asm__("CtrHeldslow_bottomReady");
#undef BLANK_BOTTOM_READY
#define BLANK_BOTTOM_READY hsbBottomReady
#endif

// With gateLock held: moves the held-back transfers of every screen ready for
// them in front of the rest and lets the GPU have them, restarting the queue
// if it ran out.
static void releaseReady(bool atFrameEnd) {
    if (heldCount == 0) return;
    gxCmdQueue_s* queue = runQueueNow;
    gateStep = "asking the pacer which screens are ready";
    bool ready[2] = { gateOff || CtrPacer_screenReady(GFX_TOP), gateOff || BLANK_BOTTOM_READY(GFX_BOTTOM) };
#ifdef CTRPORT_PLAY_TEST_BOOT
    heldTimingBottom(ready[1]);
#endif
    gateStep = "none";
    // Only a held transfer's own screen counts: the GPU is restarted below
    // only when something was let through, and with nothing let through, a
    // restart would find the queue empty and the next release (draws done
    // no longer set) would wait for a restart that never came.
    bool any = false;
    for (u32 i = 0; heldCount > i; i++) any = any || ready[held[i].screen == GFX_TOP ? 0 : 1];
    if (!any) return;
    u16 first = queue->numEntries;
    gxCmdEntry_s entries[3];
    HeldTransfer was[3];
    memcpy(entries, &queue->entries[first], heldCount * sizeof(gxCmdEntry_s));
    memcpy(was, held, heldCount * sizeof(HeldTransfer));
    u32 count = heldCount, released = 0, kept = 0;
    for (int pass = 0; 2 > pass; pass++) {
        for (u32 i = 0; count > i; i++) {
            bool go = ready[was[i].screen == GFX_TOP ? 0 : 1];
            if (go != (pass == 0)) continue;
            gxCmdEntry_s* e = &queue->entries[first + released + kept];
            *e = entries[i];
            if (go) {
                // GX_DisplayTransfer(in, out, ...): the screen's back buffer now.
                gateStep = "reading the back buffer from the pacer";
#if defined(ENABLE_WAD16)
                extern u8* CtrTap_destination(gfxScreen_t, gfx3dSide_t);
                u32* out = (u32*) CtrTap_destination(was[i].screen, was[i].side);
#else
                u32* out = (u32*) CtrPacer_backFramebuffer(was[i].screen, was[i].side);
#endif

                e->data[2] = (u32) out;
                gateStep = "reading the LCD registers";
                ScreenRegs regs;
                u32 to = osConvertVirtToPhys(out);
                u32 slot = was[i].screen == GFX_TOP ? (was[i].side == GFX_RIGHT ? 1 : 0) : 2;
                bool sameAsLast = to == lastTo[slot];
                lastTo[slot] = to;
#ifdef CTRPORT_PANEL_TRACE
                if (slot != 1) panelRelease(was[i].screen, to);
#endif
#if defined(ENABLE_WAD16)
#if defined(CTRPORT_LISTFLUSH)
                bool skipRead = atFrameEnd; // its stats hook deliberately omits the main-thread read
#else
                bool skipRead = atFrameEnd && FLUSHCUT_SKIP_REGS;
#endif
                bool read = !skipRead && readScreenRegs(was[i].screen, was[i].side, &regs);
                u32 front = read ? (regs.select & 1u ? regs.b : regs.a) : 0;
                if (slot == 2 && (lift.held.queue || lift.shown.floors || lift.write.page)) {
                    // Use only the current gate sample. When the stats read ran,
                    // it must agree; an absent, failed or conflicting sample is unknown.
                    u32 gateFront = lift.held.front;
                    liftRelease(queue, e, to, skipRead || front == gateFront ? gateFront : 0);
                }
                if (read && to == front) {
#else
                if (!(atFrameEnd && FLUSHCUT_SKIP_REGS) && readScreenRegs(was[i].screen, was[i].side, &regs) && to == ((regs.select & 1) != 0 ? regs.b : regs.a)) {
#endif
                    if (sameAsLast) {
                        paceStats.singleBufferWrites++;
                    } else {
                        paceStats.shownWrites++;
                        if (SHOWN_WRITES_KEPT > shownWritesKept) {
                            shownWrites[shownWritesKept++] = (ShownWrite) { was[i].screen, was[i].side, atFrameEnd, vblankCallbacks[0], to, regs };
                        }
                    }
                }
                gateStep = "none";
                released++;
            } else {
                held[kept++] = was[i];
            }
        }
    }
    heldCount = kept;
    queue->numEntries = (u16) (first + released);
    noteEvent(atFrameEnd ? "released at the frame end" : "released at a vblank", queue, nullptr);
    if (!atFrameEnd) paceStats.transfersWaited += released;
#ifdef CTRPORT_RENDER_TIMING
    for (u32 i = first; tracing && !atFrameEnd && queue->numEntries > i && CTR_GPU_TRACE_MAX > traceEntryCount; i++) traceEntries[traceEntryCount++] = queue->entries[i];
#endif
    if (drawsDone) {
        drawsDone = false;
        uint64_t now = svcGetSystemTick();
        paceStats.flipIdleTicks += now - idleStart;
        segmentStart = now;
#ifdef CTRPORT_RENDER_TIMING
        opLastTick = now;
#endif
        gateStep = "restarting the queue";
        gxCmdQueueRun(queue);
        noteEvent("restarted for the transfers", queue, nullptr);
        gateStep = "none";
    }
}

#ifdef CTRPORT_DRAWBASE_PMU
typedef struct DrawBaseFrame DrawBaseFrame;
DrawBaseFrame* DrawBase_gpuFrame(void);
void DrawBase_gpuRun(DrawBaseFrame* frame, uint64_t now, bool screens);
void DrawBase_gpuDone(uint64_t now, uint64_t busy);
#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_STRIPFRONT)
// The existing camera view can be submitted from the previous frame's completion, not the game thread.
static gxCmdQueue_s* drawBaseViewQueue;
static DrawBaseFrame* drawBaseViewFrame;
#endif
#endif
// With gateLock held: hands the GPU a queue. It counts as busy until
// finishFrame, its held-back transfers included.
static void startQueue(gxCmdQueue_s* queue, RunKind kind) {
    queueRuns++;
    runKind = kind;
    simPutOff = false;
    uint64_t now = svcGetSystemTick();
    if (idleStart != 0) paceStats.mainIdleTicks += now - idleStart;
    idleStart = 0;
    runQueueNow = queue;
    frameGpuTicks = 0;
    segmentStart = runStart = now;
#ifdef CTRPORT_DRAWBASE_PMU
    if (kind == RUN_SCREENS) DrawBase_gpuRun(DrawBase_gpuFrame(), now, true);
#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_STRIPFRONT)
    else if (queue == drawBaseViewQueue) {
        DrawBase_gpuRun(drawBaseViewFrame, now, false);
        drawBaseViewQueue = nullptr;
        drawBaseViewFrame = nullptr;
    }
#endif
#endif
    bool any = queue->lastEntry < queue->numEntries;
#ifdef CTRPORT_RENDER_TIMING
    opLastTick = now;
    for (u32 i = queue->curEntry; tracing && queue->numEntries > i && CTR_GPU_TRACE_MAX > traceEntryCount; i++) traceEntries[traceEntryCount++] = queue->entries[i];
#endif
    if (any || heldCount > 0) {
        frameBusy = true;
        LightEvent_Clear(&doneEvent);
    }
    // Run even with nothing to hand over yet: the queue becomes libctru's
    // current one, so the next frame's (the other queue) isn't started as
    // its commands are added.
    noteEvent("run: before", queue, __builtin_return_address(0));
    gxCmdQueueRun(queue);
    noteEvent("run: after", queue, nullptr);
    if (!any) {
        idleStart = now;
        if (heldCount > 0) drawsDone = true;
    }
}

// Hands the GPU a queue (C3D_FrameEnd, citro3d's one-off transfers).
static void runQueue(gxCmdQueue_s* queue, RunKind kind) {
    LightLock_Lock(&gateLock);
    startQueue(queue, kind);
    LightLock_Unlock(&gateLock);
}

// How long held-back transfers may wait, from the GPU finishing the rest,
// before CtrGpu_waitIdle drops them: no vblank came to let them through (the
// vblank callbacks are off while the app is suspended). The screens then keep
// what they show.
#define HELD_WAIT_LIMIT_TICKS ((uint64_t) SYSCLOCK_ARM11 / 4)
#define WAIT_STEP_NS (20 * 1000 * 1000)

static bool dropLogged;
static void shotBottomCancel(void);

static inline __attribute__((always_inline)) void dropHeldTransfersBody(void) {
    bool warn = false;
    LightLock_Lock(&gateLock);
    if (frameBusy && drawsDone && heldCount > 0 && svcGetSystemTick() - idleStart > HELD_WAIT_LIMIT_TICKS) {
#if defined(ENABLE_WAD16)
        if (lift.held.queue || lift.write.page) liftRevoke();
#endif
        paceStats.droppedTransfers += heldCount;
        for (u32 i = 0; heldCount > i; i++) {
#ifdef CTRPORT_PANEL_TRACE
            panelDrop(held[i].screen);
#endif
            if (held[i].screen == GFX_TOP) needSwapTop = false;
            else {
                needSwapBot = false;
                shotBottomCancel();
#if defined(ENABLE_WAD16)
                tapBottomInRun = false;
                tapTwinRun = (TapTwinId) {0};
#endif
            }
        }
        heldCount = 0;
        drawsDone = false;
        noteEvent("dropped held transfers", runQueueNow, nullptr);
        paceStats.flipIdleTicks += svcGetSystemTick() - idleStart;
#ifdef CTRPORT_PLAY_TEST_BOOT
        heldTimingFinish(false, 0, 0);
#endif
#ifdef CTRPORT_DRAWBASE_PMU
        if (runKind == RUN_SCREENS) DrawBase_gpuDone(0, 0);
#endif
        finishFrame(runQueueNow);
        warn = !dropLogged;
        dropLogged = true;
    }
    LightLock_Unlock(&gateLock);
    if (warn) logWarn("GPU: no vblank let a frame's screen transfers through for 250 ms; dropped them\n");
}

void CtrGpu_waitIdle(void) {
    if (!frameBusy) return;
    noteEvent("waiting for the GPU", runQueueNow, __builtin_return_address(0));
    uint64_t start = svcGetSystemTick();
    while (frameBusy) {
        LightEvent_WaitTimeout(&doneEvent, WAIT_STEP_NS);
        if (frameBusy) dropHeldTransfersBody();
    }
    uint64_t waited = svcGetSystemTick() - start;
    waitTicks += waited;
    waitTotalTicks += waited;
}

bool CtrGpu_busy(void) {
    return frameBusy;
}

void CtrGpu_takePaceStats(CtrGpuPaceStats* out) {
    LightLock_Lock(&gateLock);
    *out = paceStats;
    memset(&paceStats, 0, sizeof(paceStats));
    LightLock_Unlock(&gateLock);
}

void CtrGpu_logShownWrites(void) {
    ShownWrite kept[SHOWN_WRITES_KEPT];
    LightLock_Lock(&gateLock);
    u32 count = shownWritesKept;
    memcpy(kept, shownWrites, sizeof(kept));
    shownWritesKept = 0;
    LightLock_Unlock(&gateLock);
    for (u32 i = 0; count > i; i++) {
        const ShownWrite* w = &kept[i];
        logInfo("GPU: transfer into the shown buffer: %s%s, let through at %s (vblank %lu), to %08lx; LCD buffers %08lx/%08lx, select %08lx\n",
                w->screen == GFX_TOP ? "top" : "bottom", w->side == GFX_RIGHT ? " right" : "", w->atFrameEnd ? "the frame end" : "a vblank",
                (unsigned long) w->vblank, (unsigned long) w->to, (unsigned long) w->regs.a, (unsigned long) w->regs.b,
                (unsigned long) w->regs.select);
    }
}

void CtrGpu_setGateEnabled(bool enabled) {
    LightLock_Lock(&gateLock);
    gateOff = !enabled;
    LightLock_Unlock(&gateLock);
}

void CtrGpu_describeStall(char* out, size_t size) {
    gxCmdQueue_s* queue = runQueueNow;
    u32 count = heldCount;
    char heldText[32] = "";
    for (u32 i = 0; count > i && 3 > i; i++) {
        size_t len = strlen(heldText);
        snprintf(heldText + len, sizeof(heldText) - len, "%s%s", i > 0 ? "," : "",
                 held[i].screen == GFX_TOP ? (held[i].side == GFX_RIGHT ? "top right" : "top") : "bottom");
    }
    snprintf(out, size,
             "gpu: busy %d, draws done %d, %lu transfers held (%s), gate %s, gate lock word %ld; queue %p entries %u sent %u done %u; "
             "flips pending in GSP: top %d bottom %d; vblank callbacks %lu/%lu; GSP event thread at \"%s\", gate step \"%s\"\n",
             (int) frameBusy, (int) drawsDone, (unsigned long) count, heldText, gateOff ? "off" : "on", (long) gateLock, (void*) queue,
             queue != nullptr ? (unsigned) queue->numEntries : 0u, queue != nullptr ? (unsigned) queue->curEntry : 0u,
             queue != nullptr ? (unsigned) queue->lastEntry : 0u, (int) gspIsPresentPending(GFX_TOP), (int) gspIsPresentPending(GFX_BOTTOM),
             (unsigned long) vblankCallbacks[0], (unsigned long) vblankCallbacks[1], gspAt, gateStep);
}

void CtrGpu_describeEvents(char* out, size_t size) {
    size_t len = 0;
    out[0] = 0;
    u32 count = gateEventCount;
    u32 first = count > GATE_EVENTS ? count - GATE_EVENTS : 0;
    for (u32 n = first; count > n && size > len + 1; n++) {
        const GateEvent* e = &gateEvents[n % GATE_EVENTS];
        char q = e->queue == nullptr ? '-' : e->queue == queues[0] ? 'A' : e->queue == queues[1] ? 'B' : '?';
        int w = snprintf(out + len, size - len, "  #%lu v%lu %s: queue %c %u/%u/%u, held %u, busy %u, draws done %u, running %u, from %p\n",
                         (unsigned long) n, (unsigned long) e->vblank, e->what != nullptr ? e->what : "?", q, (unsigned) e->entries,
                         (unsigned) e->sent, (unsigned) e->done, (unsigned) e->held, (unsigned) e->busy, (unsigned) e->drawsDone,
                         (unsigned) e->running, e->from);
        if (0 > w) break;
        len += (size_t) w;
    }
}

uint32_t CtrGpu_completions(void) {
    return completions;
}

uint32_t CtrGpu_queueCapacity(void) {
    gxCmdQueue_s* queue = boundQueue();
    return secondQueue.entries != nullptr && secondQueue.maxEntries < queue->maxEntries ? secondQueue.maxEntries : queue->maxEntries;
}

CtrGpuQueued CtrGpu_lastQueued(void) {
    gxCmdQueue_s* queue = boundQueue();
    return (CtrGpuQueued) { queue, recordEpoch, (uint16_t) (queue->numEntries - 1) };
}

bool CtrGpu_cancelCopy(CtrGpuQueued queued, const void* from, const void* to) {
    gxCmdQueue_s* queue = boundQueue();
    if (!inFrame || queued.queue != queue || queued.epoch != recordEpoch || queued.index >= queue->numEntries) return false;
    // Nothing of this epoch has been handed to the GPU.
    u32* cmd = queue->entries[queued.index].data;
    if ((cmd[0] & 0xFF) != 0x04 || cmd[1] != (u32) from || cmd[2] != (u32) to) return false; // GX_TextureCopy(from, to)
    cmd[1] = cmd[2];
    cmd[3] = 16;
    cmd[4] = cmd[5] = GX_BUFFER_DIM(1, 0);
    return true;
}

bool CtrGpu_queuedCopyInto(const void* start, uint32_t size) {
    if (!inFrame) return false;
    gxCmdQueue_s* queue = boundQueue();
    u32 lo = (u32) start, hi = (u32) start + size;
    for (u32 i = queue->curEntry; queue->numEntries > i; i++) {
        u32* cmd = queue->entries[i].data;
        if ((cmd[0] & 0xFF) != 0x04 || cmd[1] == cmd[2]) continue; // GX_TextureCopy(from, to), not a cancelled one
        if (cmd[2] >= lo && hi > cmd[2]) return true;
    }
    return false;
}

// Whether the GPU runs the queue, or has it waiting behind the one it runs.
static bool queueBusy(gxCmdQueue_s* queue) {
    LightLock_Lock(&gateLock);
    bool busy = frameBusy && (queue == runQueueNow || queue == pendingQueue);
    LightLock_Unlock(&gateLock);
    return busy;
}

uint32_t CtrGpu_frameCommands(uint32_t* fills, uint32_t* copies) {
    *fills = *copies = 0;
    if (!inFrame) return 0;
    gxCmdQueue_s* queue = boundQueue();
    for (u32 i = 0; queue->numEntries > i; i++) {
        u32 id = queue->entries[i].data[0] & 0xFF;
        if (id == 0x02) (*fills)++;                    // GX_MemoryFill
        else if (id == 0x03 || id == 0x04) (*copies)++; // GX_DisplayTransfer, GX_TextureCopy
    }
    return queue->numEntries;
}

uint32_t CtrGpu_completionDue(void) {
    // The pending frame before the count: one started in between is counted
    // twice (memory is held a frame longer), never missed.
    bool pending = __atomic_load_n(&pendingQueue, __ATOMIC_ACQUIRE) != nullptr;
    uint32_t done = __atomic_load_n(&completions, __ATOMIC_ACQUIRE);
    return done + (pending ? 2u : 1u);
}

void CtrGpu_takeFrameGpuStats(CtrGpuFrameStats* out) {
    LightLock_Lock(&gateLock);
    for (int k = 0; 2 > k; k++) {
        out->frames[k] = kindFrames[k];
        out->avgMs[k] = kindFrames[k] > 0 ? (float) ((double) kindTicks[k] / kindFrames[k] / CPU_TICKS_PER_MSEC) : 0.0f;
        out->maxMs[k] = (float) ((double) kindMaxTicks[k] / CPU_TICKS_PER_MSEC);
        kindTicks[k] = kindMaxTicks[k] = 0;
        kindFrames[k] = 0;
    }
    LightLock_Unlock(&gateLock);
}

uint64_t CtrGpu_waitTotalTicks(void) {
    return waitTotalTicks;
}

uint64_t CtrGpu_takeWaitTicks(void) {
    uint64_t ticks = waitTicks;
    waitTicks = 0;
    return ticks;
}

bool CtrGpu_frameBeginOverlapped(uint32_t minWords) {
    if (inFrame) return false;
    if (!overlapReady) return C3D_FrameBegin(0);
    CitroContextHead* ctx = CITRO_CONTEXT;
    // The other queue's frame was done before the last frame went to the GPU
    // (C3D_FrameEnd waits for it), so it is idle. After CtrGpu_frameEndBehind
    // it may still run, with the last frame waiting behind it: the third queue
    // is idle then.
    // Without the third queue (no frame ever ended behind), exactly the two-queue alternation as before.
    int next = queueIndex == 1 ? 0 : 1;
    if (queues[2] != nullptr && queueBusy(queues[next])) next = 3 - queueIndex - next;
    queueIndex = next;
    gxCmdQueue_s* queue = queues[queueIndex];
    noteEvent("frame begins (overlapped): clear", queue, nullptr);
    gxCmdQueueClear(queue);
    GX_BindQueue(queue);
    u32 start = ringEnd;
    if (start + minWords > ctx->cmdBufSize) {
        CtrGpu_waitIdle();
        start = 0;
    }
    inFrame = true; recordEpoch++; // a new recording: no ticket of the queue's last one matches
    GPU_NOTE_FRAME_BEGIN();
    osTickCounterStart(&cpuTime);
    GPUCMD_SetBuffer(ctx->cmdBuf + start, ctx->cmdBufSize - start, 0);
    frameStart = start;
    mayWrap = start > 0;
    return true;
}

uint32_t CtrGpu_frameStartWord(void) {
    return frameStart;
}

void CtrGpu_commandBuffer(uint32_t** words, uint32_t* bytes) {
    *words = CITRO_CONTEXT->cmdBuf;
    *bytes = (uint32_t) CITRO_CONTEXT->cmdBufSize * 4u;
}

bool CtrGpu_canWrapCommandBuffer(uint32_t minWords) {
    return inFrame && mayWrap && frameStart >= minWords;
}

void CtrGpu_wrapCommandBuffer(void) {
    if (!CtrGpu_canWrapCommandBuffer(0) || gpuCmdBufOffset != 0) svcBreak(USERBREAK_PANIC);
    // The start of the buffer holds the frame before's commands until it is done.
    CtrGpu_waitIdle();
    mayWrap = false;
    GPUCMD_SetBuffer(CITRO_CONTEXT->cmdBuf, frameStart, 0);
}

static void onQueueFinish(gxCmdQueue_s* queue);

// The third queue, made the first time a frame waits behind another.
static bool makeThirdQueue(void) {
    if (queues[2] != nullptr) return true;
    if (!overlapReady) return false;
    thirdQueue.maxEntries = secondQueue.maxEntries;
    thirdQueue.entries = (gxCmdEntry_s*) malloc(thirdQueue.maxEntries * sizeof(gxCmdEntry_s));
    if (thirdQueue.entries == nullptr) return false;
    gxCmdQueueClear(&thirdQueue);
    gxCmdQueueSetCallback(&thirdQueue, onQueueFinish, nullptr);
    queues[2] = &thirdQueue;
    return true;
}

bool CtrGpu_frameEndBehind(void) {
    CitroContextHead* ctx = CITRO_CONTEXT;
    if (!inFrame || !overlapReady) return false;
    // A screen's transfer has to wait for the frame before's flip, and the flip for the frame.
    for (int i = 0; 3 > i; i++) {
        if (linkedTarget[i] != nullptr && linkedTarget[i]->used) return false;
    }
    if (!makeThirdQueue()) return false;
    // As C3D_FrameEnd, up to its wait for the frame before.
    if (frameEndCb) frameEndCb(frameEndCbData);
    GPU_FINISH_HELD_PASS();
    C3D_FrameSplit(FLUSHCUT_FLAG);
    ringEnd = gpuCmdBuf != nullptr ? (u32) (gpuCmdBuf - ctx->cmdBuf) : 0;
    GPUCMD_SetBuffer(nullptr, 0, 0);
    osTickCounterUpdate(&cpuTime);
    inFrame = false;
    extern u32 __ctru_linear_heap;
    extern u32 __ctru_linear_heap_size;
    if (!FLUSHCUT_FLAG) FLUSHCUT_HEAP_FLUSH((void*) __ctru_linear_heap, __ctru_linear_heap_size);
    gxCmdQueue_s* queue = boundQueue();
    // Even with nothing recorded, the queue is run (now or behind the GPU's) as C3D_FrameEnd runs it: it becomes
    // libctru's current one, so the next frame's commands aren't started as they are added to the queue before.
    // One frame waits behind the GPU's at most.
    if (pendingQueue != nullptr) CtrGpu_waitIdle();
    LightLock_Lock(&gateLock); CTR_PP_FRAME_END(false); // presentpub: a frame behind binds no transfer (ctr_gpu_queue.h)
    if (frameBusy) {
        __atomic_store_n(&pendingQueue, queue, __ATOMIC_RELEASE);
        noteEvent("frame end: behind the frame on the GPU", queue, nullptr);
    } else {
        startQueue(queue, RUN_NO_SCREENS);
    }
    LightLock_Unlock(&gateLock);
    return true;
}

// ===[ citro3d's renderqueue.c ]===

static bool framerateLimit(int id) {
    framerateCounter[id] -= framerate;
    if (framerateCounter[id] <= 0.0f) {
        framerateCounter[id] += 60.0f;
        return true;
    }
    return false;
}

// Each screen's flip takes effect on its own vblank (VBlank0 the top,
// VBlank1 the bottom), so either can let held-back transfers through. The
// top's also lets the frame pacer flip what it held for that vblank, first,
// so that a transfer never goes ahead of the flip it waits for.
static void onVBlank0(void* unused) {
    (void) unused;
    vblankCallbacks[0]++;
    if (framerateLimit(0)) frameCounter[0]++;
    gspAt = "VBlank0: letting the pacer flip";
    CtrPacer_onVBlank();
    gspAt = "VBlank0: taking the gate lock";
    LightLock_Lock(&gateLock);
#ifdef CTRPORT_PANEL_TRACE
    panelVblank(GFX_TOP);
#endif
    gspAt = "VBlank0: letting transfers through";
    releaseReady(false); CTR_PP_VBLANK(); // presentpub: the spare given back once drained (ctr_gpu_queue.h)
    LightLock_Unlock(&gateLock);
    gspAt = "not in a callback";
}

static void onVBlank1(void* unused) {
    (void) unused;
    vblankCallbacks[1]++;
    if (framerateLimit(1)) frameCounter[1]++;
    gspAt = "VBlank1: taking the gate lock";
    BLANK_VBLANK1_LOCK(&gateLock);
#ifdef CTRPORT_PANEL_TRACE
    panelVblank(GFX_BOTTOM);
#endif
    gspAt = "VBlank1: letting transfers through";
#if defined(ENABLE_WAD16)
    if (lift.write.page) liftVblank(); // before releasing any newer transfer into the page just observed
#endif
    releaseReady(false); CTR_PP_VBLANK(); // presentpub: the spare given back once drained (ctr_gpu_queue.h)
    LightLock_Unlock(&gateLock);
    gspAt = "not in a callback";
}

static void onQueueFinishFlips(gxCmdQueue_s* queue);

// With gateLock held: the queue's work is all done, transfers included. A
// frame handed over behind it (CtrGpu_frameEndBehind) starts now, and the GPU
// stays busy.
static void finishFrame(gxCmdQueue_s* queue) {
    noteEvent("finished", queue, nullptr);
    uint64_t now = svcGetSystemTick();
    frameGpuTicks += now - segmentStart;
    lastGpuTicks = frameGpuTicks;
#ifdef CTRPORT_DRAWBASE_PMU
    if (queue == runQueueNow && runKind == RUN_SCREENS) DrawBase_gpuDone(now, frameGpuTicks);
#endif
#ifdef CTRPORT_PLAY_TEST_BOOT
    if (queue == runQueueNow && runKind == RUN_SCREENS) heldTimingFinish(true, now - runStart, frameGpuTicks);
#endif
    if (RUN_OTHER != runKind) {
        kindTicks[runKind] += frameGpuTicks;
        if (frameGpuTicks > kindMaxTicks[runKind]) kindMaxTicks[runKind] = frameGpuTicks;
        kindFrames[runKind]++;
    }
    // The count before the pending frame goes (CtrGpu_completionDue reads them the other way round).
    __atomic_store_n(&completions, completions + 1, __ATOMIC_RELEASE);
    onQueueFinishFlips(queue);
    gxCmdQueue_s* next = pendingQueue;
    if (next != nullptr) {
        __atomic_store_n(&pendingQueue, nullptr, __ATOMIC_RELEASE);
        noteEvent("starting the frame handed over behind it", next, nullptr);
        // An empty one only becomes libctru's current queue; the GPU is idle.
        bool any = next->lastEntry < next->numEntries;
        startQueue(next, RUN_NO_SCREENS);
        if (any) return;
    }
    idleStart = now;
    frameBusy = false;
    LightEvent_Signal(&doneEvent);
}

static void onQueueFinishLocked(gxCmdQueue_s* queue);

// With gateLock held, from onQueueFinish: puts the finish of the run's draws off
// to the made-up GPU time, if it came sooner (test hook, CtrGpu_setSimulatedGpu).
static bool simPutOffFinish(gxCmdQueue_s* queue) {
    if (RUN_OTHER == runKind || simTicks[runKind] == 0 || simPutOff || queue != runQueueNow) return false;
    uint64_t due = runStart + simTicks[runKind];
    if (svcGetSystemTick() >= due) return false;
    simPutOff = true;
    simQueue = queue;
    simDue = due;
    LightEvent_Signal(&simEvent);
    return true;
}

static void simThreadMain(void* unused) {
    (void) unused;
    for (;;) {
        LightEvent_Wait(&simEvent);
        int64_t left = (int64_t) (simDue - svcGetSystemTick());
        if (left > 0) svcSleepThread(left * 1000LL / (int64_t) (SYSCLOCK_ARM11 / 1000000));
        LightLock_Lock(&gateLock);
        onQueueFinishLocked(simQueue);
        LightLock_Unlock(&gateLock);
    }
}

void CtrGpu_setSimulatedGpu(float screensMs, float noScreensMs) {
    if (simThread == nullptr) {
        LightEvent_Init(&simEvent, RESET_ONESHOT);
        s32 priority = 0x30;
        svcGetThreadPriority(&priority, CUR_THREAD_HANDLE);
        simThread = threadCreate(simThreadMain, nullptr, 4096, priority > 0x18 ? priority - 1 : priority, -2, true);
        if (simThread == nullptr) return;
    }
    LightLock_Lock(&gateLock);
    simTicks[RUN_SCREENS] = (uint64_t) ((double) screensMs * CPU_TICKS_PER_MSEC);
    simTicks[RUN_NO_SCREENS] = (uint64_t) ((double) noScreensMs * CPU_TICKS_PER_MSEC);
    LightLock_Unlock(&gateLock);
}

// libctru calls this (on the GSP event thread) when the GPU has run all of
// the queue's entries up to its numEntries: with transfers still held back,
// only the draws are done.
static void onQueueFinish(gxCmdQueue_s* queue) {
    gspAt = "queue finished: taking the gate lock";
    LightLock_Lock(&gateLock);
    gspAt = "queue finished";
    if (!simPutOffFinish(queue)) onQueueFinishLocked(queue);
    LightLock_Unlock(&gateLock);
    gspAt = "not in a callback";
}

static void onQueueFinishLocked(gxCmdQueue_s* queue) {
    noteEvent(queue == runQueueNow ? "finish callback" : "finish callback (not the run queue)", queue, nullptr);
#ifdef CTRPORT_PANEL_TRACE
    if (queue == runQueueNow && runKind == RUN_SCREENS && !inSafeTransfer) panelComplete();
#endif
    if (heldCount > 0 && queue == runQueueNow) {
        uint64_t now = svcGetSystemTick();
        frameGpuTicks += now - segmentStart;
        drawsDone = true;
        idleStart = now;
        paceStats.framesFlipIdle++;
        releaseReady(false);
    } else {
        gspAt = "queue finished: flipping";
        finishFrame(queue);
    }
}

static void onQueueFinishFlips(gxCmdQueue_s* queue) {
    if (inSafeTransfer) {
        inSafeTransfer = false;
        if (inFrame) {
            noteEvent("safe transfer done in a frame: stop", queue, nullptr);
            gxCmdQueueStop(queue);
            gxCmdQueueClear(queue);
        }
    } else {
        if (needSwapTop) {
            gfxScreenSwapBuffers(GFX_TOP, isTopStereo);
            needSwapTop = false;
        }
        if (needSwapBot) {
#if defined(ENABLE_WAD16)
            if (lift.write.page && queue == runQueueNow && runKind == RUN_SCREENS) liftComplete(queue);
            if (tapTwinAwaiting) tapTwinDrain();
#endif
            CTR_PP_SWAP_BOTTOM(); // presentpub: not again when asked with the top's (ctr_gpu_queue.h)
            needSwapBot = false;
#if defined(ENABLE_WAD16)
            tapBottomShown = tapBottomInRun;
            tapBottomInRun = false;
            tapTwinFlipped();
#endif
        }
    }
}

void C3D_FrameSync(void) {
    u32 cur[2];
    u32 start[2] = { frameCounter[0], frameCounter[1] };
    do {
        gspWaitForAnyEvent();
        cur[0] = frameCounter[0];
        cur[1] = frameCounter[1];
    } while (cur[0] == start[0] || cur[1] == start[1]);
}

u32 C3D_FrameCounter(int id) {
    return frameCounter[id];
}

static bool C3Di_WaitAndClearQueue(s64 timeout) {
    gxCmdQueue_s* queue = boundQueue();
    if (0 > timeout) {
        CtrGpu_waitIdle();
    } else if (frameBusy) {
        if (timeout > 0) LightEvent_WaitTimeout(&doneEvent, timeout);
        if (frameBusy) return false;
    }
    noteEvent("wait and clear: stop", queue, __builtin_return_address(0));
    gxCmdQueueStop(queue);
    gxCmdQueueClear(queue);
    return true;
}

void C3Di_RenderQueueEnableVBlank(void) {
    gspSetEventCallback(GSPGPU_EVENT_VBlank0, onVBlank0, nullptr, false);
    gspSetEventCallback(GSPGPU_EVENT_VBlank1, onVBlank1, nullptr, false);
}

void C3Di_RenderQueueDisableVBlank(void) {
    gspSetEventCallback(GSPGPU_EVENT_VBlank0, nullptr, nullptr, false);
    gspSetEventCallback(GSPGPU_EVENT_VBlank1, nullptr, nullptr, false);
}

void C3Di_RenderQueueInit(void) {
    CitroContextHead* ctx = CITRO_CONTEXT;

    LightLock_Init(&gateLock);
    LightEvent_Init(&doneEvent, RESET_STICKY);
    frameBusy = false;
    heldCount = 0;
    drawsDone = false;
    idleStart = 0;
    C3Di_RenderQueueEnableVBlank();
#ifdef CTRPORT_RENDER_TIMING
    setOpCallbacks(true);
#endif

    // citro3d's queue holds 32 commands, which a frame drawing through several
    // surfaces passes (see CtrGpu_queueCapacity). libctru hands the GPU the
    // queued commands as it makes room, so the queue's size is only memory.
    gxCmdEntry_s* grown = (gxCmdEntry_s*) realloc(ctx->gxQueue.entries, CTR_GPU_QUEUE_ENTRIES * sizeof(gxCmdEntry_s));
    if (grown != nullptr) {
        ctx->gxQueue.entries = grown;
        ctx->gxQueue.maxEntries = CTR_GPU_QUEUE_ENTRIES;
    }

    queues[0] = &ctx->gxQueue;
    queues[1] = queues[2] = nullptr;
    queueIndex = 0;
    ringEnd = 0;
    secondQueue.maxEntries = ctx->gxQueue.maxEntries;
    secondQueue.entries = (gxCmdEntry_s*) malloc(secondQueue.maxEntries * sizeof(gxCmdEntry_s));
    overlapReady = secondQueue.entries != nullptr;
    if (overlapReady) {
        gxCmdQueueClear(&secondQueue);
        gxCmdQueueSetCallback(&secondQueue, onQueueFinish, nullptr);
        queues[1] = &secondQueue;
    }

    GX_BindQueue(&ctx->gxQueue);
    gxCmdQueueSetCallback(&ctx->gxQueue, onQueueFinish, nullptr);
    gxCmdQueueRun(&ctx->gxQueue);
}

void C3Di_RenderQueueExit(void) {
    int i;
    C3D_RenderTarget *a, *next;

    C3Di_WaitAndClearQueue(-1);
#ifdef CTRPORT_RENDER_TIMING
    setOpCallbacks(false);
#endif
    gxCmdQueueSetCallback(&CITRO_CONTEXT->gxQueue, nullptr, nullptr);
    GX_BindQueue(nullptr);
    if (overlapReady) {
        gxCmdQueueSetCallback(&secondQueue, nullptr, nullptr);
        free(secondQueue.entries);
        secondQueue.entries = nullptr;
        overlapReady = false;
    }
    if (queues[2] != nullptr) {
        gxCmdQueueSetCallback(&thirdQueue, nullptr, nullptr);
        free(thirdQueue.entries);
        thirdQueue.entries = nullptr;
    }
    queues[0] = queues[1] = queues[2] = nullptr;
    queueIndex = 0;

    C3Di_RenderQueueDisableVBlank();

    for (i = 0; i < 3; i++) linkedTarget[i] = nullptr;

    for (a = firstTarget; a; a = next) {
        next = a->next;
        C3Di_RenderTargetDestroy(a);
    }
}

void C3Di_RenderQueueWaitDone(void) {
    C3Di_WaitAndClearQueue(-1);
}

float C3D_FrameRate(float fps) {
    float old = framerate;
    if (fps > 0.0f && fps <= 60.0f) {
        framerate = fps;
        framerateCounter[0] = fps;
        framerateCounter[1] = fps;
    }
    return old;
}

bool C3D_FrameBegin(u8 flags) {
    CitroContextHead* ctx = CITRO_CONTEXT;
    if (inFrame) return false;

    if (flags & C3D_FRAME_SYNCDRAW) C3D_FrameSync();
    if (!C3Di_WaitAndClearQueue((flags & C3D_FRAME_NONBLOCK) ? 0 : -1)) return false;

    inFrame = true; recordEpoch++; // a new recording: no ticket of the queue's last one matches
    GPU_NOTE_FRAME_BEGIN();
    osTickCounterStart(&cpuTime);
    GPUCMD_SetBuffer(ctx->cmdBuf, ctx->cmdBufSize, 0);
    frameStart = 0;
    mayWrap = false;
    return true;
}

bool C3D_FrameDrawOn(C3D_RenderTarget* target) {
    if (!inFrame) return false;

    target->used = true;
    C3D_SetFrameBuf(&target->frameBuf);
    C3D_SetViewport(0, 0, target->frameBuf.width, target->frameBuf.height);
    return true;
}

void C3D_FrameSplit(u8 flags) {
    u32 *cmdBuf, cmdBufSize;
    if (!inFrame) return;
    flags |= FLUSHCUT_FLAG;
    if (C3Di_SplitFrame(&cmdBuf, &cmdBufSize)) FLUSHCUT_PROCESS_LIST(cmdBuf, cmdBufSize * 4, flags);
}

#if defined(ENABLE_WAD16) && defined(__3DS__)
static bool fpsTracking;
static void fpsPublish(unsigned screens);
#define FPS_HANDOVER(transfers, count) do { \
    if (fpsTracking) { \
        unsigned screens = 0; \
        for (unsigned i = 0; i < (count); i++) \
            if ((transfers)[i].side == GFX_LEFT) screens |= 1u << (transfers)[i].screen; \
        fpsPublish(screens); \
    } \
} while (0)
#else
#define FPS_HANDOVER(transfers, count) ((void) 0)
#endif

void C3D_FrameEnd(u8 flags) {
    CitroContextHead* ctx = CITRO_CONTEXT;
    if (!inFrame) return;
    flags |= FLUSHCUT_FLAG;
    FLUSHCUT_FRAME_END();

    if (frameEndCb) frameEndCb(frameEndCbData);

    C3D_FrameSplit(flags);
    ringEnd = gpuCmdBuf != nullptr ? (u32) (gpuCmdBuf - ctx->cmdBuf) : 0;
    GPUCMD_SetBuffer(nullptr, 0, 0);
    osTickCounterUpdate(&cpuTime);
    inFrame = false;

    // Flush the entire linear memory if the user did not explicitly mandate to flush the command list
    if (!(flags & GX_CMDLIST_FLUSH)) {
        extern u32 __ctru_linear_heap;
        extern u32 __ctru_linear_heap_size;
        FLUSHCUT_HEAP_FLUSH((void*) __ctru_linear_heap, __ctru_linear_heap_size);
    }

    // The frame before may still be on the GPU, its transfers too. Its
    // queue's end flips the screens: the transfers below are held back until
    // those flips have been shown (releaseReady).
    CtrGpu_waitIdle();

    gxCmdQueue_s* queue = boundQueue();
    GPU_FINISH_HELD_PASS();
#if defined(ENABLE_WAD16)
    if (tapBottom.held != nullptr && tapBottom.target == linkedTarget[2] && tapBottom.target->used) {
        LightLock_Lock(&gateLock);
        bool shown = tapBottomShown;
        LightLock_Unlock(&gateLock);
        if (shown) tapBottom.held(tapBottom.param);
    }
#endif
    u16 firstTransfer = queue->numEntries;
    HeldTransfer added[3];
    u32 addedCount = 0;
    int i;
    C3D_RenderTarget* target;
#if defined(ENABLE_WAD16)
    bool tapSubmitted = false;
#endif
    const C3D_RenderTarget* bottomSent = nullptr;
    isTopStereo = false;
    for (i = 2; i >= 0; i--) {
        target = linkedTarget[i];
        if (!target || !target->used) continue;
        target->used = false;
        // One GX_DisplayTransfer each; its destination is set again when it is let through.
        C3D_FrameBufTransfer(&target->frameBuf, target->screen, target->side, target->transferFlags);
        added[addedCount++] = (HeldTransfer) { target->screen, target->side };
        if (target->screen == GFX_TOP) {
            needSwapTop = true;
            if (target->side == GFX_RIGHT) isTopStereo = true;
        } else if (target->screen == GFX_BOTTOM) {
            needSwapBot = true;
            bottomSent = target;
#if defined(ENABLE_WAD16)
            tapSubmitted = target == tapBottom.target && tapBottom.held == nullptr;
#endif
        }
    }
#if defined(ENABLE_WAD16)
    tapBottom.target = nullptr;
    tapBottom.held = nullptr;
#endif
    panelFrameEnd(bottomSent != nullptr, addedCount != 0); // before the gate: the console lock comes first

    LightLock_Lock(&gateLock);
#if defined(ENABLE_WAD16)
    tapBottomInRun = tapSubmitted;
    tapTwinLatch(bottomSent, addedCount != 0);
#endif
#ifdef CTR_PP_TRACKPAD
    // A rendered Trackpad is eligible only if this run actually emits its Bottom and a Top through the transfer gate.
    // Neither a tap hold nor a replacement target may leave the mark for a later frame.
    if (CtrGpu_trackpadTarget != nullptr) {
        if (needSwapTop && bottomSent == CtrGpu_trackpadTarget &&
            queue->numEntries == firstTransfer + addedCount && !CtrGpu_ppOff) CtrGpu_ppDrawn = CTR_PP_TRACKPAD_KIND;
        CtrGpu_trackpadTarget = nullptr;
    }
#endif
    noteEvent("frame end: transfers added", queue, nullptr); CTR_PP_FRAME_END(addedCount != 0); // presentpub: the verdict bound
#ifdef CTRPORT_PANEL_TRACE
    panelSubmit(needSwapTop | (needSwapBot << 1), CtrGpu_lastPassKeptScreens);
#endif
#ifdef CTRPORT_PLAY_TEST_BOOT
    CtrHeldslow_playSubmission();
#endif
    bool queuedTransfers = queue->numEntries == firstTransfer + addedCount;
#if defined(ENABLE_WAD16)
    if (lift.stage.target || (bottomSent && (lift.shown.floors || lift.write.page))) liftBind(queue, bottomSent, queuedTransfers);
    // The prior queue finished; bind only an emitted Bottom taking the gated destination path.
    extern void CtrTap_bindHintBottom(bool gated);
    if (needSwapBot) CtrTap_bindHintBottom(queuedTransfers);
#endif
    if (queuedTransfers) {
        if (bottomSent != nullptr) CtrGpu_shotBottomSent(bottomSent);
        memcpy(held, added, addedCount * sizeof(HeldTransfer));
        heldCount = addedCount;
        queue->numEntries = firstTransfer;
        runQueueNow = queue;
        drawsDone = false; FPS_HANDOVER(added, addedCount);
        releaseReady(true);
        if (heldCount > 0) paceStats.framesHeldBack++;
    }
    LightLock_Unlock(&gateLock);
    runQueue(queue, addedCount > 0 ? RUN_SCREENS : RUN_NO_SCREENS); CTR_PP_SAY(); // presentpub: its lines, the GPU started
}

// statslog: the Bottom drained: its last picture is on the LCD, no swap owed, held or pending (a pending flip would
// land the game's page after the consoles bound the one on screen). Main thread; the one definition of drained.
bool CtrGpu_bottomDrained(void) {
    if (needSwapBot) return false;
    LightLock_Lock(&gateLock);
    bool bottomHeld = false;
    for (u32 i = 0; heldCount > i; i++) bottomHeld = bottomHeld || held[i].screen == GFX_BOTTOM;
    LightLock_Unlock(&gateLock);
    return !bottomHeld && CtrPacer_screenReady(GFX_BOTTOM);
}

// statslog: main may hand the Bottom back to the consoles: drained, and a presented frame since the game's last Bottom
// picture sent the Bottom none. Main thread.
bool CtrGpu_bottomReleased(void) {
    return bottomQuiet && CtrGpu_bottomDrained();
}

void C3D_FrameEndHook(void (*hook)(void*), void* param) {
    frameEndCb = hook;
    frameEndCbData = param;
}

#if defined(ENABLE_WAD16)
// battletouch's tap hold (ctr_renderer.c's CtrRenderer_tapHold): the same two
// stores as C3D_FrameEndHook, in the AAC slot (aacout.cmake's btswitch). C3D_FrameEndHook stays unreferenced, so
// gc-sections still drops it and nothing before the late reserve moves (calling it added 24 B there and overfilled
// UNDERTALE Old's release H1 holes).
void CtrGpu_frameEndHookBts(void (*hook)(void*), void* param);
__attribute__((noinline, noipa, used, section(".aacout.text.btswitch"))) void CtrGpu_frameEndHookBts(void (*hook)(void*),
                                                                                                    void* param) {
    frameEndCb = hook;
    frameEndCbData = param;
}

void CtrGpu_tapResetBottom(void);
void CtrGpu_tapExpectBottom(const C3D_RenderTarget* target);
void CtrGpu_tapGuardBottom(const C3D_RenderTarget* target, void (*held)(void*), void* param);
__attribute__((noinline, noipa, section(".text_taphold"))) void CtrGpu_tapResetBottom(void) {
    LightLock_Lock(&gateLock);
    tapBottomInRun = false;
    tapBottomShown = false;
    LightLock_Unlock(&gateLock);
}
__attribute__((noinline, noipa, section(".text_taphold"))) void CtrGpu_tapExpectBottom(const C3D_RenderTarget* target) {
    tapBottom.target = target;
    tapBottom.held = nullptr;
}
__attribute__((noinline, noipa, section(".text_taphold"))) void CtrGpu_tapGuardBottom(const C3D_RenderTarget* target,
                                                                                   void (*held)(void*), void* param) {
    tapBottom.target = target;
    tapBottom.held = held;
    tapBottom.param = param;
}

// Original's twin menu (tapTwin above). The present's tag: the drawn target, or none (main thread).
void CtrGpu_tapTagBottom(const C3D_RenderTarget* target, u32 menu, u32 owner, bool tappable);
// The last displayed Bottom picture's twin identity; only an already owned cascade can use a transition picture.
bool CtrGpu_tapShownBottom(u32* menu, u32* owner, bool cascade);
// A screen reconfiguration (a yield or its end, HOME, sleep, a display change): nothing tagged, on its way or shown.
void CtrGpu_tapForgetBottom(void);
__attribute__((noinline, noipa, section(".text_taphold"))) void CtrGpu_tapTagBottom(const C3D_RenderTarget* target, u32 menu,
                                                                                  u32 owner, bool tappable) {
    tapTwin.target = target;
    tapTwin.id = (TapTwinId) {menu, owner, target != nullptr, tappable};
}
__attribute__((noinline, noipa, section(".text_taphold"))) bool CtrGpu_tapShownBottom(u32* menu, u32* owner, bool cascade) {
    LightLock_Lock(&gateLock);
    if (tapTwinAwaiting) tapTwinDrain();
    TapTwinId id = tapTwinShown;
    LightLock_Unlock(&gateLock);
    *menu = id.menu;
    *owner = id.owner;
    return id.on && (id.tappable || cascade);
}
__attribute__((noinline, noipa, section(".text_taphold"))) void CtrGpu_tapForgetBottom(void) {
    tapTwin.target = nullptr;
    LightLock_Lock(&gateLock);
    tapTwinRun = tapTwinPending = tapTwinShown = (TapTwinId) {0};
    tapTwinAwaiting = false;
    liftRevoke(); // display reconfiguration; the gate is already held
    lift.timing = false;
    LightLock_Unlock(&gateLock);
}
#endif

// The GPU's time on the last frame it finished, without the time its
// transfers waited for a flip.
float C3D_GetDrawingTime(void) {
    return (float) ((double) lastGpuTicks / CPU_TICKS_PER_MSEC);
}

float C3D_GetProcessingTime(void) {
    return osTickCounterRead(&cpuTime);
}

static C3D_RenderTarget* C3Di_RenderTargetNew(void) {
    C3D_RenderTarget* target = (C3D_RenderTarget*) malloc(sizeof(C3D_RenderTarget));
    if (!target) return nullptr;
    memset(target, 0, sizeof(C3D_RenderTarget));
    return target;
}

static void C3Di_RenderTargetFinishInit(C3D_RenderTarget* target) {
    target->prev = lastTarget;
    target->next = nullptr;
    if (lastTarget) lastTarget->next = target;
    if (!firstTarget) firstTarget = target;
    lastTarget = target;
}

C3D_RenderTarget* C3D_RenderTargetCreate(int width, int height, GPU_COLORBUF colorFmt, C3D_DEPTHTYPE depthFmt) {
    GPU_DEPTHBUF depthFmtReal = GPU_RB_DEPTH16;
    void* depthBuf = nullptr;
    void* colorBuf = vramAlloc(C3D_CalcColorBufSize(width, height, colorFmt));
    if (!colorBuf) goto _fail0;
    if (C3D_DEPTHTYPE_OK(depthFmt)) {
        depthFmtReal = C3D_DEPTHTYPE_VAL(depthFmt);
        size_t depthSize = C3D_CalcDepthBufSize(width, height, depthFmtReal);
        vramAllocPos vramBank = addrGetVRAMBank(colorBuf);
        depthBuf = vramAllocAt(depthSize, vramBank ^ VRAM_ALLOC_ANY); // Attempt opposite bank first...
        if (!depthBuf) depthBuf = vramAllocAt(depthSize, vramBank);   // ... if that fails, attempt same bank
        if (!depthBuf) goto _fail1;
    }

    C3D_RenderTarget* target = C3Di_RenderTargetNew();
    if (!target) goto _fail2;

    C3D_FrameBuf* fb = &target->frameBuf;
    C3D_FrameBufAttrib(fb, width, height, false);
    C3D_FrameBufColor(fb, colorBuf, colorFmt);
    target->ownsColor = true;
    if (depthBuf) {
        C3D_FrameBufDepth(fb, depthBuf, depthFmtReal);
        target->ownsDepth = true;
    }
    C3Di_RenderTargetFinishInit(target);
    return target;

_fail2:
    if (depthBuf) vramFree(depthBuf);
_fail1:
    vramFree(colorBuf);
_fail0:
    return nullptr;
}

C3D_RenderTarget* C3D_RenderTargetCreateFromTex(C3D_Tex* tex, GPU_TEXFACE face, int level, C3D_DEPTHTYPE depthFmt) {
    if (!addrIsVRAM(tex->data)) return nullptr; // Render targets must be in VRAM
    C3D_RenderTarget* target = C3Di_RenderTargetNew();
    if (!target) return nullptr;

    C3D_FrameBuf* fb = &target->frameBuf;
    C3D_FrameBufTex(fb, tex, face, level);

    if (C3D_DEPTHTYPE_OK(depthFmt)) {
        GPU_DEPTHBUF depthFmtReal = C3D_DEPTHTYPE_VAL(depthFmt);
        size_t depthSize = C3D_CalcDepthBufSize(fb->width, fb->height, depthFmtReal);
        vramAllocPos vramBank = addrGetVRAMBank(tex->data);
        void* depthBuf = vramAllocAt(depthSize, vramBank ^ VRAM_ALLOC_ANY); // Attempt opposite bank first...
        if (!depthBuf) depthBuf = vramAllocAt(depthSize, vramBank);         // ... if that fails, attempt same bank
        if (!depthBuf) {
            free(target);
            return nullptr;
        }

        C3D_FrameBufDepth(fb, depthBuf, depthFmtReal);
        target->ownsDepth = true;
    }

    C3Di_RenderTargetFinishInit(target);
    return target;
}

// A render target over a texture anywhere the GPU can reach, linear memory
// included, which C3D_RenderTargetCreateFromTex refuses. For the renderer's
// FCRAM render-target self-test and source-patch construction; no depth buffer.
C3D_RenderTarget* CtrGpu_renderTargetAnywhere(C3D_Tex* tex) {
    FLUSHCUT_TARGET(tex);
    C3D_RenderTarget* target = C3Di_RenderTargetNew();
    if (!target) return nullptr;
    C3D_FrameBufTex(&target->frameBuf, tex, GPU_TEXFACE_2D, 0);
    C3Di_RenderTargetFinishInit(target);
    return target;
}

static void C3Di_RenderTargetDestroy(C3D_RenderTarget* target) {
    CtrGpu_shotBottomForget(target); // before its address can be a new target's (ctr_gpu_queue.h)
#if defined(ENABLE_WAD16)
    liftTargetGone(target);
#endif
    if (target->ownsColor) vramFree(target->frameBuf.colorBuf);
    if (target->ownsDepth) vramFree(target->frameBuf.depthBuf);

    C3D_RenderTarget** prevNext = target->prev ? &target->prev->next : &firstTarget;
    C3D_RenderTarget** nextPrev = target->next ? &target->next->prev : &lastTarget;
    *prevNext = target->next;
    *nextPrev = target->prev;
    free(target);
}

void C3D_RenderTargetDelete(C3D_RenderTarget* target) {
    if (inFrame) svcBreak(USERBREAK_PANIC); // Shouldn't happen.
    // citro3d waits for the GPU here when the target isn't linked to a
    // screen. Its buffers' VRAM is only freed once the GPU is done with them
    // (ctr_memory.c), and the target itself is only ever read by the CPU.
    if (target->linked) C3D_RenderTargetDetachOutput(target);
    C3Di_RenderTargetDestroy(target);
}

void C3D_RenderTargetSetOutput(C3D_RenderTarget* target, gfxScreen_t screen, gfx3dSide_t side, u32 transferFlags) {
    int id = 0;
    if (screen == GFX_BOTTOM) id = 2;
    else if (side == GFX_RIGHT) id = 1;
    if (linkedTarget[id]) {
        linkedTarget[id]->linked = false;
        if (!inFrame) C3Di_WaitAndClearQueue(-1);
    }
    linkedTarget[id] = target;
    if (target) {
        target->linked = true;
        target->transferFlags = transferFlags;
        target->screen = screen;
        target->side = side;
    }
}

static void C3Di_SafeDisplayTransfer(u32* inadr, u32 indim, u32* outadr, u32 outdim, u32 flags) {
    C3Di_WaitAndClearQueue(-1);
    inSafeTransfer = true;
    GX_DisplayTransfer(inadr, indim, outadr, outdim, flags);
    runQueue(boundQueue(), RUN_OTHER);
}

static void C3Di_SafeTextureCopy(u32* inadr, u32 indim, u32* outadr, u32 outdim, u32 size, u32 flags) {
    C3Di_WaitAndClearQueue(-1);
    inSafeTransfer = true;
    GX_TextureCopy(inadr, indim, outadr, outdim, size, flags);
    runQueue(boundQueue(), RUN_OTHER);
}

static void C3Di_SafeMemoryFill(u32* buf0a, u32 buf0v, u32* buf0e, u16 control0, u32* buf1a, u32 buf1v, u32* buf1e, u16 control1) {
    C3Di_WaitAndClearQueue(-1);
    inSafeTransfer = true;
    GX_MemoryFill(buf0a, buf0v, buf0e, control0, buf1a, buf1v, buf1e, control1);
    runQueue(boundQueue(), RUN_OTHER);
}

// Waits for the transfer a C3Di_Safe* call just queued: the queue held
// nothing else (they wait for it first), so this waits for that one transfer.
// Not gspWaitForPPF: libctru doesn't discard an event already signalled, and
// every frame's display transfers to the screens signal PPF with nothing
// waiting for it, so that returned at once, before the copy had run. The CPU
// then read pixels not yet copied (surface readback, screenshots).
static void waitSafeTransfer(void) {
    C3Di_WaitAndClearQueue(-1);
}

void C3D_SyncDisplayTransfer(u32* inadr, u32 indim, u32* outadr, u32 outdim, u32 flags) {
    if (inFrame) {
        C3D_FrameSplit(0);
        GX_DisplayTransfer(inadr, indim, outadr, outdim, flags);
    } else {
        C3Di_SafeDisplayTransfer(inadr, indim, outadr, outdim, flags);
        waitSafeTransfer();
    }
}

void C3D_SyncTextureCopy(u32* inadr, u32 indim, u32* outadr, u32 outdim, u32 size, u32 flags) {
    if (inFrame) {
        C3D_FrameSplit(0);
        GX_TextureCopy(inadr, indim, outadr, outdim, size, flags);
    } else {
        C3Di_SafeTextureCopy(inadr, indim, outadr, outdim, size, flags);
        waitSafeTransfer();
    }
}

void C3D_SyncMemoryFill(u32* buf0a, u32 buf0v, u32* buf0e, u16 control0, u32* buf1a, u32 buf1v, u32* buf1e, u16 control1) {
    if (inFrame) {
        C3D_FrameSplit(0);
        GX_MemoryFill(buf0a, buf0v, buf0e, control0, buf1a, buf1v, buf1e, control1);
    } else {
        C3Di_SafeMemoryFill(buf0a, buf0v, buf0e, control0, buf1a, buf1v, buf1e, control1);
        waitSafeTransfer();
    }
}

// ===[ Ring start reuse (contention, late code) ]===
//
// A frame that would begin too near the end of the command ring waited for the GPU to go idle and began at word 0
// (CtrGpu_frameBeginOverlapped). On the Old models that wait is the whole GPU time of the frame before, 8-78 ms on
// the o3DS. This begins such a frame at word 0 without the wait, in the words before the last
// frame's start, when the GPU's completion count proves that nothing in them is still to run.
//
// Reached through the linker (-Wl,--wrap=CtrGpu_frameBeginOverlapped in CMakeLists.txt): CtrRenderer_beginFrame, the
// one caller, calls this, and the code before stays as it was.
//
// The fence. At each begin here, under gateLock, due = completions + 0 with the GPU idle, + 1 with a queue run on it,
// + 2 with one more waiting behind that (pendingQueue): the count at which every run handed to the GPU so far is done.
// That holds because:
//  - runs are strictly in order. A run starts only with the GPU idle (C3D_FrameEnd and the one-off transfers after
//    CtrGpu_waitIdle, CtrGpu_frameEndBehind when !frameBusy), or from finishFrame, for the one frame waiting behind;
//  - the run on the GPU (frameBusy) always ends in exactly one finishFrame, which adds 1 to completions;
//  - at most one more waits behind it. If that one turns out empty, it never counts, which only puts the proof off.
// So completions reaching due proves each run handed before it done. It is CtrGpu_waitIdle's own accounting
// (frameBusy, finishFrame) and ctr_memory.c's fence for held frees (CtrGpu_completionDue).
//
// The rule. Let L be the last frame, begun here at word S = frameStart > 0 (only this begin sets frameStart above 0;
// C3D_FrameBegin, runFrameSoFar's resume, waits for the GPU and sets it to 0), with its due recorded, and ended at
// E = ringEnd. If E > S, L didn't go round mid-frame (CtrGpu_wrapCommandBuffer leaves E <= S), so its commands are
// [S, E). Every command word in [0, S) was then written before L began, by frames handed to the GPU before L's begin,
// all done once completions reaches L's due. So the new frame takes [0, S) without waiting only when:
//  - S > 0, the record is L's (ringReuse.start == S), and E > S (L in one piece);
//  - no frame waits behind the GPU's (pendingQueue; frame skip ends frames behind);
//  - the GPU is idle, or completions has reached L's due;
//  - S >= minWords: room for the reserve.
// Otherwise it waits as before. The new frame's buffer ends at word S, with mayWrap off. When makeCommandRoom finds it
// nearly full, the frame runs on past S instead (__wrap_CtrGpu_canWrapCommandBuffer): past S are L's commands and,
// past E, older frames', all handed before the new frame began, so done once completions reaches its due. If the
// count isn't there, it waits for the GPU then; either way it goes on in the words it would have taken after a wait
// at its begin. A frame needing more than the whole ring is run so far by makeCommandRoom (runFrameSoFar), as before.
//
// The frame after a reuse (R, with K the frame before it at [S, E)) begins at R's end. Below S, it runs on over [S, E):
// K was handed before R's begin, so it is done once completions reaches R's due; if the GPU still runs and the count
// isn't there, that begin waits for the GPU first. Past S, R ran on, which proved those words free. From then on,
// everything past the last frame's end is from frames proven done, as in the ring without reuse (only a wait to word 0).
//
// The check. At each reuse (and each begin after one that doesn't wait), every queue's command list the GPU hasn't
// finished (entries from lastEntry on, libctru's own progress, not the count above) that lies in the words being
// taken is counted and logged as an overlap.
#define RING_LATE __attribute__((noinline, section(".text.late.ringstart")))
#define RING_LATE_RO __attribute__((section(".rodata.late.ringstart")))
#define RING_LOGGED_WAITS 32u
#define RING_LOGGED_OVERLAPS 16u
#define RING_SUMMARY_EVERY 64u
#define RING_TICKS_PER_US 268u // SYSCLOCK_ARM11 / 1e6 = 268.1 (a wait is far below the 16 s a u32 of ticks holds)

#ifdef ENABLE_WAD16
#include "ctr_perfsignals.h"
#endif

enum { RING_WAIT_START0, RING_WAIT_WRAPPED, RING_WAIT_BEHIND, RING_WAIT_UNPROVEN, RING_WAIT_SMALL, RING_WAIT_KINDS };

static struct {
    bool valid;  // the rest are the last begin's here
    bool reused; // it took the ring's start without waiting
    u32 start;   // its first word
    u32 due;     // completions by which everything on the GPU before it was done
    u32 cap;     // a frame that took the ring's start: the word its buffer ends at (the last frame's start)
    bool extended; // and it ran on past it
    u32 reuses, afterWaits, overlaps, loggedWaits; // capped per window on UT, capped per session on DR
    u32 waits[RING_WAIT_KINDS];
    u32 extensions, extendWaits, falls; // ran on past the cap; of those, waited for the GPU first; ran so far instead
    u32 extendWaitUs; // those waits, in microseconds (u32 and integer maths: no 8-byte alignment in late sections)
} ringReuse __attribute__((section(".bss.late.ringstart")));

#ifdef CTRPORT_RING_FINISH_CHECK
// The finish callback check (ringFinishCheck): written on the GSP thread under gateLock, logged by the main thread.
// Identity and diagnostic builds only (CTRPORT_RING_FINISH_CHECK): it adds a lock per queue finish.
static struct {
    u32 checked, mismatches, logged;
    gxCmdQueue_s *queue, *runQueue; // the first mismatch's (the main thread logs them as queue indices)
    bool busy;
    u32 completions;
} ringFinish __attribute__((section(".bss.late.ringstart")));
#endif

static const char ringReuseFirstLog[] RING_LATE_RO =
    "GPU: a frame took the command ring's start without waiting for the GPU (words 0-%lu; the frame before %lu-%lu)\n";
#ifdef CTRPORT_RING_FINISH_CHECK
static const char ringReuseSummaryLog[] RING_LATE_RO =
    "GPU: ring start: %lu frames took it without waiting; %lu waited (frame before at word 0 %lu, went round %lu, a "
    "frame behind %lu, unproven %lu, too small %lu); %lu waits after a reuse; %lu overlaps; %lu ran on past the "
    "ring start's end (%lu waited for the GPU first, %lu.%03lu ms), %lu ran so far instead; %lu finish callbacks, %lu "
    "mismatched\n";
static const char ringFinishMismatchLog[] RING_LATE_RO =
    "GPU: FINISH MISMATCH: %lu of %lu finish callbacks so far; the first: queue %d finished while the run queue was %d "
    "(busy %d, %lu completions)\n";
#else
static const char ringReuseSummaryLog[] RING_LATE_RO =
    "GPU: ring start: %lu frames took it without waiting; %lu waited (frame before at word 0 %lu, went round %lu, a "
    "frame behind %lu, unproven %lu, too small %lu); %lu waits after a reuse; %lu overlaps; %lu ran on past the "
    "ring start's end (%lu waited for the GPU first, %lu.%03lu ms), %lu ran so far instead\n";
#endif
static const char ringReuseExtendLog[] RING_LATE_RO =
    "GPU: a frame that took the ring's start ran on past word %lu at word %lu (waited %lu us for the GPU first)\n";
static const char ringReuseWaitLog[] RING_LATE_RO =
    "GPU: a frame begin at the ring's end waits for the GPU (%s): the frame before %lu-%lu of %lu words\n";
static const char ringReuseOverlapLog[] RING_LATE_RO =
    "GPU: RING OVERLAP: queue %d entry %lu of %lu (%lu done) has a command list at words %ld-%ld, in %lu-%lu being taken\n";
static const char ringReuseWaitNames[RING_WAIT_KINDS][24] RING_LATE_RO = {
    "frame before at word 0", "went round", "a frame behind", "unproven", "too small",
};

bool __wrap_CtrGpu_frameBeginOverlapped(uint32_t minWords) RING_LATE;
bool __wrap_CtrGpu_canWrapCommandBuffer(uint32_t minWords) RING_LATE;
// The real one, called through the linker's name: a call by its own name would be inlined here (as in
// CtrGpu_wrapCommandBuffer), leaving no reference, and --gc-sections would drop it and move the text after it.
bool __real_CtrGpu_canWrapCommandBuffer(uint32_t minWords);
#ifdef CTRPORT_RING_FINISH_CHECK
void ringFinishCheck(gxCmdQueue_s* queue) RING_LATE;
#endif
static void ringReuseCheck(gxCmdQueue_s* const* all, u32 base, u32 lo, u32 hi) RING_LATE;
static void ringReuseSummary(void) RING_LATE;

// Counts (and logs the first few) command lists the GPU hasn't finished in words [lo, hi) of the ring at base. The
// queues and the ring come from the caller: GCC compiles this helper before the file's other functions, and a static
// it named first would be placed first among the file's (section anchors), moving the rest.
static void ringReuseCheck(gxCmdQueue_s* const* all, u32 base, u32 lo, u32 hi) {
    for (int q = 0; 3 > q; q++) {
        gxCmdQueue_s* queue = all[q];
        if (queue == nullptr || queue->entries == nullptr) continue;
        u32 count = queue->numEntries;
        for (u32 i = queue->lastEntry; count > i; i++) {
            const u32* cmd = queue->entries[i].data;
            if ((cmd[0] & 0xFF) != 0x01) continue; // GX_ProcessCommandList(address, bytes)
            int32_t from = (int32_t) (cmd[1] - base) / 4, to = (int32_t) (cmd[1] + cmd[2] - base) / 4;
            if (from >= (int32_t) hi || (int32_t) lo >= to) continue;
            ringReuse.overlaps++;
            if (ringReuse.overlaps <= RING_LOGGED_OVERLAPS) {
                logInfo(ringReuseOverlapLog, q, (unsigned long) i, (unsigned long) count, (unsigned long) queue->lastEntry, (long) from,
                        (long) to, (unsigned long) lo, (unsigned long) hi);
            }
        }
    }
}

static void ringReuseSummary(void) {
    u32 waited = 0;
    for (int i = 0; RING_WAIT_KINDS > i; i++) waited += ringReuse.waits[i];
    u32 us = ringReuse.extendWaitUs;
    logInfo(ringReuseSummaryLog, (unsigned long) ringReuse.reuses, (unsigned long) waited, (unsigned long) ringReuse.waits[RING_WAIT_START0],
            (unsigned long) ringReuse.waits[RING_WAIT_WRAPPED], (unsigned long) ringReuse.waits[RING_WAIT_BEHIND],
            (unsigned long) ringReuse.waits[RING_WAIT_UNPROVEN], (unsigned long) ringReuse.waits[RING_WAIT_SMALL],
            (unsigned long) ringReuse.afterWaits, (unsigned long) ringReuse.overlaps, (unsigned long) ringReuse.extensions,
            (unsigned long) ringReuse.extendWaits, (unsigned long) (us / 1000u), (unsigned long) (us % 1000u), (unsigned long) ringReuse.falls
#ifdef CTRPORT_RING_FINISH_CHECK
            , (unsigned long) ringFinish.checked, (unsigned long) ringFinish.mismatches
#endif
            );
}

bool __wrap_CtrGpu_frameBeginOverlapped(uint32_t minWords) {
    if (inFrame || !overlapReady) return CtrGpu_frameBeginOverlapped(minWords);
    CitroContextHead* ctx = CITRO_CONTEXT;
#ifdef CTRPORT_RING_FINISH_CHECK
    // The finish callback check goes in front of onQueueFinish on every queue that has it (again after a queue is made
    // or set up).
    for (int q = 0; 3 > q; q++) {
        if (queues[q] == nullptr) continue;
        if (queues[q]->callback == onQueueFinish) queues[q]->callback = ringFinishCheck;
    }
#endif
    LightLock_Lock(&gateLock);
    bool busy = frameBusy, behind = pendingQueue != nullptr;
    u32 done = completions;
#ifdef CTRPORT_RING_FINISH_CHECK
    u32 mismatches = ringFinish.mismatches;
#endif
    LightLock_Unlock(&gateLock);
#ifdef CTRPORT_RING_FINISH_CHECK
    if (mismatches != ringFinish.logged && RING_LOGGED_OVERLAPS > ringFinish.logged) {
        ringFinish.logged = mismatches;
        int finished = -1, run = -1; // -1: none, or not one of ours
        for (int q = 0; 3 > q; q++) {
            if (queues[q] != nullptr && queues[q] == ringFinish.queue) finished = q;
            if (queues[q] != nullptr && queues[q] == ringFinish.runQueue) run = q;
        }
        logInfo(ringFinishMismatchLog, (unsigned long) mismatches, (unsigned long) ringFinish.checked, finished, run, (int) ringFinish.busy,
                (unsigned long) ringFinish.completions);
    }
#endif
    // Every run handed to the GPU so far is done once completions reaches this (see above). pendingQueue is only
    // set, and only left set, while frameBusy.
    u32 due = done + (busy ? (behind ? 2u : 1u) : 0u);
    bool lastDone = !busy || (int32_t) (done - ringReuse.due) >= 0; // everything before the last begin here is done
    u32 start = frameStart, end = ringEnd, size = ctx->cmdBufSize;
    // The last frame took the ring's start and ended past its cap without running on: makeCommandRoom ran it so far.
    if (ringReuse.valid && ringReuse.reused && !ringReuse.extended && end > ringReuse.cap) ringReuse.falls++;
    ringReuse.extended = false;
    if (end + minWords > size) {
        int wait = -1;
        if (start == 0 || !ringReuse.valid || ringReuse.start != start) wait = RING_WAIT_START0;
        else if (start >= end) wait = RING_WAIT_WRAPPED;
        else if (behind) wait = RING_WAIT_BEHIND;
        else if (!lastDone) wait = RING_WAIT_UNPROVEN;
        else if (minWords > start) wait = RING_WAIT_SMALL;
        if (0 > wait) {
            ringReuseCheck(queues, (u32) ctx->cmdBuf, 0, start);
            // The queue switch as before; with no words asked for, it doesn't wait (ringEnd fits).
            CtrGpu_frameBeginOverlapped(0);
            GPUCMD_SetBuffer(ctx->cmdBuf, start, 0);
            frameStart = 0;
            mayWrap = false;
            ringReuse.valid = ringReuse.reused = true;
            ringReuse.start = 0;
            ringReuse.due = due;
            ringReuse.cap = start;
            ringReuse.reuses++;
            if (ringReuse.reuses == 1) logInfo(ringReuseFirstLog, (unsigned long) start, (unsigned long) start, (unsigned long) end);
            else if (ringReuse.reuses % RING_SUMMARY_EVERY == 0) ringReuseSummary();
            return true;
        }
        ringReuse.waits[wait]++;
        if (RING_LOGGED_WAITS > ringReuse.loggedWaits) {
            ringReuse.loggedWaits++;
#ifdef ENABLE_WAD16
            CtrPerf_noteRingBeginWait(ringReuseWaitLog, ringReuseWaitNames[wait], (unsigned long) start, (unsigned long) end, (unsigned long) size);
#else
            logInfo(ringReuseWaitLog, ringReuseWaitNames[wait], (unsigned long) start, (unsigned long) end, (unsigned long) size);
#endif
        }
    } else if (ringReuse.valid && ringReuse.reused && start == 0) {
        // After a reuse this frame runs on from the last's end over the frame before it, done once completions
        // reaches the last's due.
        if (!lastDone) {
            ringReuse.afterWaits++;
            CtrGpu_waitIdle();
        } else {
            ringReuseCheck(queues, (u32) ctx->cmdBuf, end, size);
        }
    }
    bool begun = CtrGpu_frameBeginOverlapped(minWords);
    ringReuse.valid = begun;
    ringReuse.reused = false;
    ringReuse.start = frameStart;
    ringReuse.due = due;
    return begun;
}

// makeCommandRoom asks this when the frame's buffer is nearly full. A frame that took the ring's start ends its
// buffer at the last frame's start (ringReuse.cap); past that, to the ring's end, every word is from frames handed
// before it began, done once completions reaches its due (the rule above). So instead of running the frame so far
// (two waits: for the frame before, then for this one's draws so far), it waits for the GPU only if the count isn't
// there yet, then lets the buffer run on to the ring's end. The commands go on in the same words, in the same order,
// as after a wait at the frame's begin; makeCommandRoom then finds room and returns, with no split.
bool __wrap_CtrGpu_canWrapCommandBuffer(uint32_t minWords) {
    CitroContextHead* ctx = CITRO_CONTEXT;
    if (!inFrame || !ringReuse.valid || !ringReuse.reused || ringReuse.extended || gpuCmdBuf == nullptr) return __real_CtrGpu_canWrapCommandBuffer(minWords);
    u32 base = (u32) (gpuCmdBuf - ctx->cmdBuf), size = ctx->cmdBufSize;
    if (base + gpuCmdBufSize != ringReuse.cap) return __real_CtrGpu_canWrapCommandBuffer(minWords); // run so far already
    u32 at = base + gpuCmdBufOffset;
    if (at + minWords > size) {
        // No room past the cap either: run so far, as before (and not counted again at the next begin).
        ringReuse.falls++;
        ringReuse.cap = UINT32_MAX;
        return __real_CtrGpu_canWrapCommandBuffer(minWords);
    }
    LightLock_Lock(&gateLock);
    bool done = !frameBusy || (int32_t) (completions - ringReuse.due) >= 0;
    LightLock_Unlock(&gateLock);
    u32 waitedUs = 0;
    if (!done) {
        uint64_t from = svcGetSystemTick();
        CtrGpu_waitIdle();
        waitedUs = (u32) (svcGetSystemTick() - from) / RING_TICKS_PER_US;
        ringReuse.extendWaits++;
        ringReuse.extendWaitUs += waitedUs;
    }
    ringReuseCheck(queues, (u32) ctx->cmdBuf, ringReuse.cap, size);
    gpuCmdBufSize += size - ringReuse.cap;
    ringReuse.extended = true;
    ringReuse.extensions++;
    if (ringReuse.extensions == 1) {
        logInfo(ringReuseExtendLog, (unsigned long) ringReuse.cap, (unsigned long) at, (unsigned long) waitedUs);
    }
    return true;
}

#ifdef CTRPORT_RING_FINISH_CHECK
// The finish callback check (ringreview, section 3), log-only: libctru calls this, on the GSP event thread, in front
// of onQueueFinish. The completion count the ring's reuse trusts is finishFrame's, which onQueueFinishLocked reaches
// for any queue. So a finish should only ever come for the queue last handed to the GPU, while it counts as busy:
// neither can change before this callback runs (a new run needs frameBusy cleared, which only this finish does). A
// mismatch is counted and kept here, and the main thread logs it at the next frame begin. Raw GX commands bound to no
// queue of ours, or a finish that matches by chance, aren't caught.
void ringFinishCheck(gxCmdQueue_s* queue) {
    LightLock_Lock(&gateLock);
    ringFinish.checked++;
    if (queue != runQueueNow || !frameBusy) {
        if (ringFinish.mismatches++ == 0) {
            ringFinish.queue = queue;
            ringFinish.runQueue = runQueueNow;
            ringFinish.busy = frameBusy;
            ringFinish.completions = completions;
        }
    }
    LightLock_Unlock(&gateLock);
    onQueueFinish(queue);
}
#endif


#ifdef ENABLE_WAD16
// The waits accumulate even when there are no successful reuses to trigger a ring summary.
void CtrGpu_reportRingBeginWaits(void) __attribute__((noinline, section(".text_perfsignals_cold")));
void CtrGpu_reportRingBeginWaits(void) {
    if (ringReuse.loggedWaits == 0) return;
    u32 n = 0;
    for (int i = 0; i < RING_WAIT_KINDS; ++i) n += ringReuse.waits[i];
    if (CtrPerf_reportRingBeginWaits(n)) ringReuse.loggedWaits = 0;
}

void CtrGpu_logPaceWarnings(void) __attribute__((section(".text_perfsignals_cold")));
void CtrGpu_logPaceWarnings(void) {
    CtrGpu_logShownWrites();
    CtrGpu_reportRingBeginWaits();
    CtrPerf_reportGpuFences();
}
#endif

// ===[ Waiting for the draws alone (engfix) ]===
//
// Waits until the GPU has run the draws and copies handed to it, a held-back frame's screen transfers aside: those
// wait for a vblank and read only the screen targets. For the CPU about to write memory that the frame before may
// still sample (ctr_renderer.c, initLinearTextureForCpu); CtrGpu_waitIdle would also wait for that frame's vblank.
#ifdef ENABLE_WAD16
void CtrPerf_unlockDrawFence(LightLock* gate);
void CtrPerf_sleepDrawFence(int64_t nanos);
#define DRAW_FENCE_UNLOCK CtrPerf_unlockDrawFence
#define DRAW_FENCE_SLEEP CtrPerf_sleepDrawFence

// The probe reads these under gateLock only while a draw wait is active.
__asm__(
    ".pushsection .rodata_perfsignals_in_text,\"a\",%progbits\n.balign 4\n"
    ".global CtrPerf_drawFenceState\n.type CtrPerf_drawFenceState,%object\n"
    "CtrPerf_drawFenceState:\n.word frameBusy,drawsDone,pendingQueue\n"
    ".size CtrPerf_drawFenceState,.-CtrPerf_drawFenceState\n.popsection\n"
);
#else
#define DRAW_FENCE_UNLOCK LightLock_Unlock
#define DRAW_FENCE_SLEEP svcSleepThread
#endif
__attribute__((noinline, section(".text.late.engfix")))
void CtrGpu_waitDraws(void) {
    for (;;) {
        LightLock_Lock(&gateLock);
        bool done = !frameBusy || (drawsDone && pendingQueue == nullptr);
        DRAW_FENCE_UNLOCK(&gateLock);
        if (done) return;
        DRAW_FENCE_SLEEP(100 * 1000);
    }
}

#if defined(ENABLE_WAD17) && defined(CTRPORT_TARGET_N3DS)
// ===[ Completions of the draws alone (flowergpu, DELTARUNE New) ]===
//
// CtrGpu_completions, with the queue on the GPU counted once its draws are done: finishFrame counts it only after its
// held-back screen transfers, at a vblank. Only the queue running can be in that state, and the one waiting behind it
// starts after it, so every queue the count covers has had all its draws run. For the vertex ring (vine_new_retain.inc,
// cut 5c), which needs only the draws of the frames before the last done.
__attribute__((noinline, section(".text.late.flowergpu")))
uint32_t CtrGpu_drawCompletions(void) {
    LightLock_Lock(&gateLock);
    uint32_t n = completions + (frameBusy && drawsDone ? 1u : 0u);
    LightLock_Unlock(&gateLock);
    return n;
}
#endif

#if defined(ENABLE_WAD16)
// ===[ dlgblank: a bottom transfer into the buffer on screen starts in the bottom's blank ]===
//
// With the game on top the bottom screen is single buffered, so bottom dialogue's transfer writes the buffer the LCD
// is scanning, wherever the scan is when the frame's draws finish. That shows as a line down the box, one
// side changing before the other. The bottom's scan leaves 93 of its 413 lines blank, 3.7 ms, where the top leaves 13
// (PDC timing tables, docs/3ds-hardware.md), so the bottom can afford this and the top could not.
//
// CtrBlank_bottomReady stands in for the pacer's answer in releaseReady. A transfer that would land on the shown
// buffer goes only once the frame's draws are done, VBlank1 was just now and the LCD's line counter agrees; anything else takes the
// pacer's answer, the game on the bottom and every frame without a bottom transfer at no cost. finishFrame flips only
// after all transfers, so the frame's top flip goes here when just this transfer is left: it must not wait with it.
#define BLANK_TEXT __attribute__((noinline, noipa, section(".text_dlgblank")))
#define BLANK_BSS __attribute__((section(".bss.dlgblank_late")))
// How long after VBlank1 a transfer or clear may start. A write goes the way the scan does and faster, so it stays
// ahead of the scan if it starts before the picture does. The bottom's picture is lines 82 to 402 of 413 (Luma3DS and
// GodMode9 PDC tables), about 3.3 ms after line 0. VBlank1's callback can be late, so its time alone proves nothing: the
// LCD's own line counter decides (o2ds rows: 0x400554 follows the clock at 40.4 us a line). Writes measured on the
// o2ds: transfer at most 1.6 ms, clear at most 1.5 ms, with the reads around them.
#define BLANK_TRANSFER_TICKS ((uint64_t) SYSCLOCK_ARM11 / 400) // 2.5 ms
#define BLANK_CLEAR_TICKS ((uint64_t) SYSCLOCK_ARM11 / 667)    // 1.5 ms
#define BLANK_TRANSFER_LINE 50u
#define BLANK_CLEAR_LINE 40u
#define BLANK_PICTURE_END 403u
#define BLANK_HOLD_TICKS ((uint64_t) SYSCLOCK_ARM11 / 62) // 16.1 ms: the gate's longest hold, by the clock
#define BLANK_CLOSE_WAITS 8u // frames a close may wait for the blank before it clears anyway
#define BLANK_FORCED_LIMIT 30u // forced goes in a row, a second of box frames, before the hold stops for the session

static uint64_t blankTick BLANK_BSS;
static uint64_t blankHoldStart BLANK_BSS;
static bool blankBoxWasShown BLANK_BSS;
static bool blankYielded BLANK_BSS;
static bool blankHolding BLANK_BSS;
static uint8_t blankCloseWaits BLANK_BSS;
static uint8_t blankForcedRun BLANK_BSS;
static bool blankGaveUp BLANK_BSS;

BLANK_TEXT static bool blankLineBefore(u32 line) {
    u32 now = 0;
    if (R_FAILED(GSPGPU_ReadHWRegs(0x400554, &now, sizeof(now)))) return true;
    return line > now || now >= BLANK_PICTURE_END;
}

BLANK_TEXT bool CtrBlank_bottomReady(gfxScreen_t screen) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(held) blankHeld __asm__("held");
    extern __typeof__(heldCount) blankHeldCount __asm__("heldCount");
    extern __typeof__(drawsDone) blankDrawsDone __asm__("drawsDone");
    extern __typeof__(needSwapTop) blankNeedSwapTop __asm__("needSwapTop");
    extern __typeof__(isTopStereo) blankTopStereo __asm__("isTopStereo");
    extern __typeof__(inSafeTransfer) blankInSafeTransfer __asm__("inSafeTransfer");
    if (lift.held.queue) lift.held.front = 0;
    if (!CtrPacer_screenReady(screen)) return false;
    if (CtrScreens_pacerGame == GFX_TOP) { CTR_PP_BOTTOM_READY(); }
    if (CtrScreens_pacerGame != GFX_TOP || blankGaveUp) {
        // No Bottom blank-window wait on the game panel or after the escape. A receipt still needs the front.
        if (lift.held.queue) {
            u32 regs[5];
            if (R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400568, regs, sizeof(regs))))
                lift.held.front = (regs[4] & 1u) ? regs[1] : regs[0];
        }
        return true;
    }
    bool bottom = false, top = false;
    for (u32 i = 0; blankHeldCount > i; i++) {
        if (blankHeld[i].screen == GFX_TOP) top = true;
        else bottom = true;
    }
    if (!bottom) return true;
    u32 regs[5]; // the bottom's 0x68: buffer A, 0x6C: buffer B, 0x78: which one shows (bit 0)
    u32 to = osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT));
    if (R_FAILED(GSPGPU_ReadHWRegs(0x400568, regs, sizeof(regs)))) return true;
    u32 front = (regs[4] & 1u) ? regs[1] : regs[0];
    if (lift.held.queue) lift.held.front = front;
    if (to != front) return true;
    if (!blankDrawsDone) return false;
    if (!top && blankNeedSwapTop && !blankInSafeTransfer) {
        blankNeedSwapTop = false;
        gfxScreenSwapBuffers(GFX_TOP, blankTopStereo);
    }
    if (!top && !blankInSafeTransfer && CTR_PP_HINT_READY(to)) {
        blankHolding = false;
        blankForcedRun = 0;
        return true;
    }
    uint64_t now = svcGetSystemTick();
    if (BLANK_TRANSFER_TICKS > now - blankTick && blankLineBefore(BLANK_TRANSFER_LINE)) {
        blankHolding = false;
        blankForcedRun = 0;
        return true;
    }
    // Not in the blank. On time, the next VBlank1 comes within 15 ms of this and is in it. Callbacks are no count of
    // refreshes: late ones queue up. So the clock ends the hold: the first decision past it goes wherever the scan is, a
    // tear where a longer hold would cost a frame. Nothing wakes the queue for that, so it comes when a decision does:
    // about 33 ms at worst with one each refresh, later if they stop, down to the 250 ms escape. A run of these with no
    // window between means no window here: a counter that reads wrong or callbacks always late. Holding then costs
    // time and still tears, so the hold stops for the session. Page settling and the close's wait for a transfer stay.
    if (!blankHolding) {
        blankHolding = true;
        blankHoldStart = now;
        return false;
    }
    if (BLANK_HOLD_TICKS > now - blankHoldStart) return false;
    blankHolding = false;
    if (BLANK_FORCED_LIMIT <= ++blankForcedRun) blankGaveUp = true;
    return true;
}

// onVBlank1 takes the gate lock through here, its one call retargeted: its time, and a hold whose transfer went another
// way (dropped by the 250 ms escape) ends.
BLANK_TEXT void CtrBlank_vblank1Lock(LightLock* lock) {
    extern __typeof__(heldCount) blankHeldCount __asm__("heldCount");
    blankTick = svcGetSystemTick();
    LightLock_Lock(lock);
    if (blankHeldCount == 0) blankHolding = false;
}

// main.c's call each frame, just before its question below: a borrowed screen (the menu, a test's page) keeps its text.
BLANK_TEXT void CtrBlank_yieldBottom(void* renderer, bool yield) {
    extern void blankRealYield(void*, bool) __asm__("CtrRenderer_yieldBottomScreen");
    // The Trackpad's give-back is main.c's handBackBottom, served drained after Step.
    blankYielded = yield; CTR_PP_YIELD(yield);
    blankRealYield(renderer, yield);
}

// Off on the original 2DS: its backlight stays on, the screen blanked instead. The renderer uses consoles and now sends
// the close's black transfer; main still sees Off and does not clear. Keep the CPU clear for reclaim and paths without
// dlgSetShown, after the pending bottom transfer has finished (o2ds rows, S6 too).
BLANK_TEXT static void blankClearShown(void) {
    extern void CtrLog_beginConsole(void);
    extern void CtrLog_endConsole(void);
    u16 w = 0, h = 0;
    CtrLog_beginConsole();
    u8* shown = CtrPacer_shownFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h);
    gfxSetDoubleBuffering(GFX_BOTTOM, false); // it turned them on; the single buffer stays, or the next box goes unseen
    if (shown != nullptr) {
        u32 bytes = (u32) w * h * gspGetBytesPerPixel(gfxGetScreenFormat(GFX_BOTTOM));
        memset(shown, 0, bytes);
        GSPGPU_FlushDataCache(shown, bytes);
    }
    CtrLog_endConsole();
}

// main.c's question each frame. When a box goes and the consoles take the screen, main clears the shown buffer at once
// and turns the consoles on. The answer stays "shown" until that clear can start in the blank with no transfer on its
// way, so no writer and no page can come before it and nothing clears later: the consoles stay off until then. With
// Other screen Off the answer changes nothing in main, which neither clears nor prints; on the original 2DS this clears
// (the release's build has every model clear here: fpsghost_return_compile.py). That clear also needs the Bottom released
// (statslog's CtrGpu_bottomReleased): a fight's pad or twin can take the Bottom in the frame the box goes, and its
// picture is not this clear's. Still owned at the last wait: no clear, the box's page is long replaced.
BLANK_TEXT bool CtrBlank_dialogueShown(void* renderer) {
    extern bool blankRealShown(void*) __asm__("CtrRenderer_dialogueShown");
    extern __typeof__(needSwapBot) blankNeedSwapBot __asm__("needSwapBot");
    extern bool CtrScreens_otherOff, CtrScreens_sharedBacklight;
    if (blankRealShown(renderer)) {
        blankBoxWasShown = true;
        blankCloseWaits = 0;
        return true;
    }
    if (!blankBoxWasShown) return false;
    bool off = CtrScreens_otherOff && CtrScreens_sharedBacklight && !blankYielded;
    // A stylus tap hold can publish Top alone while deliberately keeping the fight's last Bottom picture.
    bool owned = off && (!CtrGpu_bottomReleased() || CtrLayout_originalPad(renderer) || CtrLayout_originalTwin(renderer));
    if (BLANK_CLOSE_WAITS > blankCloseWaits && !blankYielded
        && (blankNeedSwapBot || owned || (!blankGaveUp && (BLANK_CLEAR_TICKS <= svcGetSystemTick() - blankTick || !blankLineBefore(BLANK_CLEAR_LINE))))) {
        blankCloseWaits++;
        return true;
    }
    blankBoxWasShown = false;
    if (off && !owned) blankClearShown();
    return false;
}

// A page the CPU is about to put on the shown buffer for good (the menu's, main.c's kept text) waits for the frame's
// transfer, which would land over it, up to the next VBlank1. The menu stops the game anyway.
BLANK_TEXT static void blankSettle(void) {
    extern __typeof__(needSwapBot) blankNeedSwapBot __asm__("needSwapBot");
    extern __typeof__(CtrGpu_waitIdle) blankWaitIdle __asm__("CtrGpu_waitIdle");
    if (blankNeedSwapBot) blankWaitIdle();
}

// CtrPacer_shownFramebuffer for the menu's optPlace.
BLANK_TEXT u8* CtrBlank_settledShown(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height) {
    if (screen == GFX_BOTTOM) blankSettle();
    return CtrPacer_shownFramebuffer(screen, side, width, height);
}

// memcpy for reclaimBottomForConsoles' kept text.
BLANK_TEXT void* CtrBlank_copyShown(void* to, const void* from, size_t bytes) {
    blankSettle();
    if (FLUSHCUT_FLAG) GSPGPU_InvalidateDataCache(from, bytes);
    return FLUSHCUT_COPY(to, from, bytes);
}
#endif

#if defined(CTR_GPU_KICK) && defined(CTR_KICK_REV5)
// KM rev 5: the kick launcher's second helper pass only; its first pass
// keeps KM rev 4.1 (below) in place (tools/analysis/cheaplevers_kick_compile.py).
#include "ctr_gpu_kick5.inc"
#elif defined(CTR_GPU_KICK)
#include "ctr_gpu_kick.inc"
#endif

#if defined(ENABLE_WAD16)
// Read under the queue's existing gate; invisible to the private call graph.
__asm__(
    ".pushsection .rodata.paintchg_idle_late,\"a\",%progbits\n.balign 4\n"
    ".global CtrBottomPaint_gpuState\n.type CtrBottomPaint_gpuState,%object\n"
    "CtrBottomPaint_gpuState:\n.word needSwapBot,blankBoxWasShown\n"
    ".size CtrBottomPaint_gpuState,.-CtrBottomPaint_gpuState\n.popsection\n"
);
#endif

// heldslow bottom count (UNDERTALE only, CTRPORT_HELDSLOW): how many bottom
// transfers into the shown buffer went outside the bottom's blank, the tear dlgblank holds them to avoid. releaseReady
// asks this (the declaration after dlgblank's), and this asks dlgblank's CtrBlank_bottomReady first, unchanged and
// where it was. Nothing more is done when it says wait or lets a transfer through in the blank; a forced go (its hold
// ran out) and, once it gave up for the session, a go into the shown buffer, are checked against the blank (the clock
// since VBlank1 and the LCD's line counter, as dlgblank checks them) and counted in the [held]/[slow] state
// (ctr_frame_pacer.c's CtrHeldslow_noteBottom), printed each window when there are any. Late code; no data.
#if defined(ENABLE_WAD16) && defined(CTRPORT_HELDSLOW)
#define HSB_TEXT __attribute__((noinline, noipa, section(".text_heldslow_blank")))

void CtrHeldslow_noteBottom(bool forced, bool outside, bool gaveUp);
bool CtrHeldslow_bottomReady(gfxScreen_t screen);

HSB_TEXT static bool hsbOutsideBlank(void) {
    extern uint64_t hsbBlankTick __asm__("blankTick");
    if (svcGetSystemTick() - hsbBlankTick >= BLANK_TRANSFER_TICKS) return true;
    u32 line = 0;
    if (R_FAILED(GSPGPU_ReadHWRegs(0x400554, &line, sizeof(line)))) return false;
    return BLANK_TRANSFER_LINE <= line && BLANK_PICTURE_END > line;
}

HSB_TEXT bool CtrHeldslow_bottomReady(gfxScreen_t screen) {
    extern uint8_t hsbForcedRun __asm__("blankForcedRun");
    extern bool hsbGaveUp __asm__("blankGaveUp");
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(held) hsbHeld __asm__("held");
    extern __typeof__(heldCount) hsbHeldCount __asm__("heldCount");
    uint8_t forcedRun = hsbForcedRun;
    bool gaveUp = hsbGaveUp;
    bool go = CtrBlank_bottomReady(screen);
    if (!go) return false;
    // Its forced go counts one more in its run; a go in the blank sets the run back to 0.
    if (hsbForcedRun == (uint8_t) (forcedRun + 1u)) {
        CtrHeldslow_noteBottom(true, hsbOutsideBlank(), hsbGaveUp);
    } else if (gaveUp && CtrScreens_pacerGame == GFX_TOP) {
        // dlgblank answered before its checks: is a bottom transfer going into the buffer on screen?
        bool bottom = false;
        for (u32 i = 0; hsbHeldCount > i; i++) bottom = bottom || hsbHeld[i].screen != GFX_TOP;
        u32 regs[5];
        if (bottom && R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400568, regs, sizeof(regs))) &&
            osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT)) == ((regs[4] & 1) != 0 ? regs[1] : regs[0])) {
            CtrHeldslow_noteBottom(false, hsbOutsideBlank(), true);
        }
    }
    return true;
}
#endif // CTRPORT_HELDSLOW bottom

#if defined(ENABLE_WAD16)
// ===[ main.c's reclaimBottomForConsoles: only the consoles' screen goes single buffered ]===
//
// main.c makes the bottom single buffered when dialogue leaves it and the consoles show there. Split's bottom box also
// goes when the game moves to the bottom, and with bottom_mode=2 that counts as consoles, so the call came on the
// game's own screen (BGR8). CtrPacer_shownFramebuffer had just turned double buffering on, and nothing turned it on
// again: every game frame was drawn into the buffer the LCD was scanning, no transfer held for a vblank (bftrans
// timing rows, New, pre and fix alike: 150 of 150 transfers into a single-buffered screen's only buffer). A
// screenshot turned double buffering back on (CtrPacer_shownFramebuffer), so no picture run showed it
// (docs/3ds-hardware-2.md). Track the active game screen across moves when restoring single buffering.
// Late text, called where main called gfxSetDoubleBuffering, so main keeps its size and every address.
#include "ctr_bottomrgb8.h"
__attribute__((noinline, noipa, optimize("Os"), section(".text.reclaim_late")))
void CtrBlank_consolesSingle(gfxScreen_t screen, bool on) {
    if (on || CtrRgb8_consoleBpp(screen)) gfxSetDoubleBuffering(screen, on);
}
#endif // ENABLE_WAD16 (reclaim)

#if defined(ENABLE_WAD16) && defined(CTRPORT_PRESENTPUB)
// presentpub (ctr_presentpub.h, the decisions and why; ctr_gpu_queue.h, the hooks; every m0b + drawpath build).
// Like dlgblank's, these name the queue's statics by assembler name, so the functions above compile as without the
// word, and their hooks sit on lines that were there (ctr_gpu_queue.h's CTR_PP_ macros), so every line keeps its number.
// Lock order: the gate, then pace.lock (CtrPacer_presentpubSet). Everything here but the bytes the hooks test is
// read and written with the gate lock held.
#define PP_TEXT __attribute__((noinline, noipa, section(".text_presentpub")))
#define PP_BSS __attribute__((section(".bss_presentpub,\"aw\",%nobits @")))
#define PP_RODATA __attribute__((section(".rodata_presentpub_in_text"), aligned(4)))
extern __typeof__(gateLock) ppGateLock __asm__("gateLock");
extern __typeof__(held) ppHeld __asm__("held");
extern __typeof__(heldCount) ppHeldCount __asm__("heldCount");
extern __typeof__(drawsDone) ppDrawsDone __asm__("drawsDone");
extern __typeof__(needSwapTop) ppNeedSwapTop __asm__("needSwapTop");
extern __typeof__(needSwapBot) ppNeedSwapBot __asm__("needSwapBot");
extern __typeof__(isTopStereo) ppTopStereo __asm__("isTopStereo");
extern __typeof__(inSafeTransfer) ppInSafeTransfer __asm__("inSafeTransfer");
extern __typeof__(frameBusy) ppFrameBusy __asm__("frameBusy");
extern __typeof__(paceStats) ppPaceStats __asm__("paceStats");
extern void CtrScreens_pacerWaitShown(gfxScreen_t screen, bool nextEvent);
extern __typeof__(vblankCallbacks) ppVblanks __asm__("vblankCallbacks");
// The hooks' bytes (ctr_gpu_queue.h): this frame's draw verdict (main thread, until its frame end binds it), anything
// to do (a composed generation or the spare owned; set true only on the main thread), a known borrower has the bottom,
// a line to say, presentpub = 0 (the stock single page in the same package: the A arm), and a generation was bound
// this session (the session end's line has counts to say; every other helper runs after the first frame end's).
volatile uint8_t CtrGpu_ppDrawn PP_BSS, CtrGpu_ppLive PP_BSS, CtrGpu_ppLent PP_BSS, CtrGpu_ppSay PP_BSS, CtrGpu_ppOff PP_BSS;
volatile uint8_t CtrGpu_ppRan PP_BSS;
// The bottom's swap with the top's (CtrGpu_presentpubPublish): 1 asked at the gate's GO, 2 asked as its transfer was
// let through (the queue's finish then does not ask it again), 0 neither. Set only inside the helpers, gate lock held.
volatile uint8_t CtrGpu_ppPublish PP_BSS;
static CtrPpOwner ppOwner PP_BSS;
static uint8_t ppGen PP_BSS, ppOwnerKind PP_BSS; // the bound generation and the interval that took the spare
static bool ppHadSplit PP_BSS;
uint8_t CtrGpu_ppConsoleReturn PP_BSS; // drained Trackpad give-back; serviced on the game thread
static bool ppEnding PP_BSS; // the Split exit, the Off clear or the session's end since the last composed generation
static bool ppHintOff PP_BSS, ppHintFlight PP_BSS;
static uint8_t ppEnded PP_BSS; // an interval's summary is due (said once the spare is not owned): 2 given back, 1 not owned
static u32 ppGens PP_BSS, ppComposed PP_BSS; // GX generations bound (the FALLBACK lines' frame), composed ones
// The composed bottom gate's answers: go after the top, wait for the top, kept queued (address unverified), stock.
static u32 ppGos PP_BSS, ppWaits PP_BSS, ppQueued PP_BSS, ppStocks PP_BSS, ppLifecycles PP_BSS;
static u32 ppWithTops PP_BSS; // of the goes, the bottom's swap asked with the top's
// "Answered stock after a wait on the same transfer": the held bottom transfer was answered WAIT (either kind) and has
// not gone (ppWaited); since then its last answer was the stock present (-1: the spare lost before the next ask, or a
// borrower), with the queue's drops then (ppStockDrops). It counts once the transfer has gone with no later ask of B's
// (dlgblank's path let it through: the seam where B's wait is followed by dlgblank's, or a cadence gate's): at the next
// frame end with transfers, HOME/sleep, or the session's end, and not when the queue's 250 ms escape dropped it.
static bool ppWaited PP_BSS, ppStockPending PP_BSS;
static u32 ppStockDrops PP_BSS, ppStockAfterWait PP_BSS;
static u32 ppFell[CTR_PP_FALLBACKS] PP_BSS, ppFellAt[CTR_PP_FALLBACKS] PP_BSS;
static uint8_t ppFellNew PP_BSS; // first hits not said yet
// In late text's read-only inputs, so the words add nothing to .rodata (late_reserve.ld); no pointers.
static const char ppFellNames[CTR_PP_FALLBACKS][16] PP_RODATA = {
    "PP_NO_SPARE", "PP_LCD_UNKNOWN", "PP_MODE_CHANGED", "PP_EXIT_MODE", "PP_BORROWED", "PP_GAME_MOVED", "PP_LIFECYCLE",
    "PP_UNDRAINED"
};
static const char ppFellWhy[CTR_PP_FALLBACKS][104] PP_RODATA = {
    "the bottom has no second page (missing or the same): the composed route keeps the stock single page",
    "the bottom LCD's address was not read: the composed transfer stays queued (never written blind)",
    "the bottom's buffering changed under the owner in a composed interval: the spare taken again",
    "the Split exit set the bottom's buffering before the give-back: left as the renderer set it",
    "a known borrower (the menu, a test's page, the save-failure page) took the bottom: given back",
    "the game moved off the top: the mover set the buffering, the ownership dropped",
    "HOME or sleep came with the bottom's flip still on its way: given back undrained",
    "the Off clear or the session's end came with the bottom's flip still on its way: given back undrained",
};
static const char ppClass[2][12] PP_RODATA = { "unexpected", "expected" };
static const char ppFellFormat[] PP_RODATA = "FALLBACK %s first at GX frame %u (presentpub, %s: %s; %u so far)\n";
static const char ppSummaryWhy[3][44] PP_RODATA = {
    "the spare given back", "a composed run ended, the spare not owned", "the session ends"
};
static const char ppSummary[] PP_RODATA =
    "presentpub: %s (GX frames %u, composed %u; taken %u, given back %u, dropped %u, refused %u, lifecycle %u; composed "
    "bottom gate: %u go after the top (%u swapped with the top), %u wait for the top, %u kept queued, %u stock, %u "
    "answered stock after a wait on "
    "the same transfer; fallbacks: PP_NO_SPARE %u, PP_LCD_UNKNOWN %u, PP_MODE_CHANGED %u, PP_EXIT_MODE %u, PP_BORROWED "
    "%u, PP_GAME_MOVED %u, PP_LIFECYCLE %u, PP_UNDRAINED %u)\n";
static const char ppKey[] PP_RODATA = " presentpub = %d";
static const char ppHintKey[] PP_RODATA = " present_hint_spare = %d";
const C3D_RenderTarget* CtrGpu_trackpadTarget PP_BSS;
static const char ppExitWait[] PP_RODATA =
    "presentpub (%s): the Split exit waited for the hint swap in flight: GPU idle %u.%03u ms, its flip %u.%03u ms\n";

// A fallback fired: counted, and its line said once by the main thread (CTR_PP_SAY), never from a callback.
static PP_TEXT void ppFall(unsigned k) {
    if (ppFell[k]++ == 0) {
        ppFellAt[k] = ppGens;
        ppFellNew |= (uint8_t) (1u << k);
        CtrGpu_ppSay = 1;
    }
}

static PP_TEXT bool ppBottomHeld(bool* top) {
    bool bottom = false;
    *top = false;
    for (u32 i = 0; ppHeldCount > i; i++) {
        if (ppHeld[i].screen == GFX_TOP) *top = true;
        else bottom = true;
    }
    return bottom;
}

// No bottom GX write on its way (a held one's page is chosen when it is let through).
static PP_TEXT bool ppGxDrained(void) {
    bool top;
    return ctrPpGateDrained(ppNeedSwapBot, ppBottomHeld(&top), ppInSafeTransfer);
}

static PP_TEXT void ppIntervalEnd(uint8_t why, uint8_t kind) {
#ifndef CTRPORT_PP_TRACKPAD_LOG
    if (kind == CTR_PP_TRACKPAD_KIND) return;
#else
    (void) kind;
#endif
    ppEnded = why;
    CtrGpu_ppSay = 1;
}

// Game thread only (main.c handBackBottom, after its drain check): console lock, then GX gate; never log under the gate.
// The painter may be active. The give-back is read and consumed under the gate the vblank callbacks post it under, so
// the hand-back decides once: 1 the give-back served (the drained page bound as it stands, or nothing of the consoles'
// on this spare), 0 none asked, -1 asked but not yet servable (the spare owned or lent, the flip not shown).
// Hold the gate while reading the drained single page so the spare cannot be taken; do not repaint or flip it.
PP_TEXT int CtrGpu_presentpubConsoleReturn(void) {
    extern bool CtrScreens_consolesOnTop;
    extern uint8_t CtrScreens_pacerGame;
    extern void CtrLog_holdConsole(void), CtrLog_endConsole(void), CtrScreens_bindConsolePage(void*);
    extern u8* CtrRgb8_peekShown(gfxScreen_t, gfx3dSide_t, u16*, u16*);
    CtrLog_holdConsole();
    LightLock_Lock(&ppGateLock);
    int served = 0;
    if (__atomic_load_n(&CtrGpu_ppConsoleReturn, __ATOMIC_RELAXED) == 0) {
        served = 0;
    } else if (CtrScreens_consolesOnTop || CtrScreens_pacerGame != GFX_TOP) {
        __atomic_store_n(&CtrGpu_ppConsoleReturn, 0, __ATOMIC_RELAXED);
        served = 1;
    } else if (!ppOwner.owns && !CtrGpu_ppLent && CtrPacer_screenReady(GFX_BOTTOM)) {
        CtrScreens_bindConsolePage(CtrRgb8_peekShown(GFX_BOTTOM, GFX_LEFT, nullptr, nullptr));
        __atomic_store_n(&CtrGpu_ppConsoleReturn, 0, __ATOMIC_RELAXED);
        served = 1;
    } else {
        served = -1;
    }
    LightLock_Unlock(&ppGateLock);
    CtrLog_endConsole();
    return served;
}

// The owner as `want` asks, when nothing of the bottom's is on its way (no flip either: CtrPacer_presentpubSet).
static PP_TEXT int ppSet(bool want, bool gxDrained) {
    bool owned = ppOwner.owns;
    int r = CtrPacer_presentpubSet(&ppOwner, want, gxDrained);
    if (r == CTR_PP_TAKEN) ppOwnerKind = ppGen;
    else if (r == CTR_PP_REFUSED) ppFall(CTR_PP_F_NO_SPARE);
    else if (r == CTR_PP_MOVED) ppFall(CTR_PP_F_GAME_MOVED);
    else if (r == CTR_PP_CHANGED && CtrGpu_ppLent == 0) ppFall(ppEnding || !ppGen ? CTR_PP_F_EXIT_MODE : CTR_PP_F_MODE_CHANGED);
    if (owned && !ppOwner.owns) {
        if (r == CTR_PP_GIVEN && ppOwnerKind == CTR_PP_TRACKPAD_KIND && !ppOwner.previousDouble)
            __atomic_store_n(&CtrGpu_ppConsoleReturn, 1, __ATOMIC_RELAXED);
        ppIntervalEnd(2, ppOwnerKind);
    }
    CtrGpu_ppLive = ppGen || ppOwner.owns;
    return r;
}
// A give-back that waits no longer: the bottom's flip may still be on its way, and that is said (k).
static PP_TEXT void ppForce(unsigned k) {
    extern uint8_t CtrScreens_pacerGame;
    ppFall(k);
    // The timeout waives the drain, not the flip lock. VBlank0 releases held flips before it takes the GX gate.
    CtrPacer_presentpubFlips(true);
    (void) ctrPpApply(&ppOwner, false, true, CtrScreens_pacerGame == GFX_TOP);
    CtrPacer_presentpubFlips(false);
    ppIntervalEnd(2, ppOwnerKind);
}
// A hint swap given up on with its flip still held or pending (k said): the reserved page dropped as well, so no later
// bottom transfer is sent there and a held swap, when it goes, shows the single page again (CtrTap_dropHint).
static PP_TEXT void ppHintForce(unsigned k) {
    extern void CtrTap_dropHint(void);
    ppFall(k);
    ppHintFlight = false;
    CtrTap_dropHint();
}

// The waited transfer, once no bottom is held: counted when it went with the stock present (see ppStockPending).
static PP_TEXT void ppStockSettle(void) {
    bool top;
    if (ppBottomHeld(&top)) return; // still held: B is asked again
    if (ppStockPending && (u32) ppPaceStats.droppedTransfers == ppStockDrops) ppStockAfterWait++;
    ppWaited = ppStockPending = false;
}

// C3D_FrameEnd (CTR_PP_FRAME_END), the gate lock held, the frame before finished (its transfers run, its swaps asked)
// and this frame's transfers not admitted yet: this generation's decision, the draw verdict, bound to it. Nothing a
// later frame does changes it while its transfers are held.
PP_TEXT void CtrGpu_presentpubFrameEnd(bool transfers) {
    uint8_t drawn = CtrGpu_ppDrawn;
    CtrGpu_ppDrawn = 0;
    ppGens++;
    CtrGpu_ppRan = 1;
    ppStockSettle(); // the frame before's transfers have gone (a frame behind's keeps a held one: B is asked again)
    if (transfers) CtrGpu_ppPublish = 0; // the frame before's swaps are asked (C3D_FrameEnd waited for its finish)
    uint8_t was = ppGen;
    ppGen = ctrPpBind(was, drawn, transfers);
    if (transfers && drawn) {
        ppComposed++;
        ppHadSplit |= drawn == CTR_PP_SPLIT_KIND;
        ppEnding = false;
    }
    if (was && !ppGen && !ppOwner.owns && ppEnded == 0) ppIntervalEnd(1, was);
    CtrGpu_ppLive = ppGen || ppOwner.owns || ppHintFlight;
}

// A held bottom transfer answered with the stock present (-1): pending when B had answered it WAIT before.
static PP_TEXT int ppStockAnswer(void) {
    if (ppWaited) {
        ppStockPending = true;
        ppStockDrops = (u32) ppPaceStats.droppedTransfers;
    }
    return -1;
}

// With the hint up, keep paint and swap at the queue's finish. Only after
// Top is released may dlgblank substitute a verified spare for its hold.
static PP_TEXT bool ppComposedNow(void) {
    extern bool CtrTap_hintBottom(void);
    return ppGen && CtrGpu_ppLent == 0 && !CtrTap_hintBottom();
}

// gateLock spans this decision through releaseReady's destination lookup.
// No loan, ordinary composed publish, exit, or pre-Top transfer participates.
PP_TEXT bool CtrGpu_presentpubHint(uint32_t front) {
    extern bool CtrTap_hintBottom(void);
    extern bool CtrTap_reserveHint(u32);
    if (!front || ppHintOff || ppGen != CTR_PP_SPLIT_KIND || ppEnding || ppOwner.owns || CtrGpu_ppLent || CtrGpu_ppPublish ||
        !CtrTap_hintBottom()) return false;
    // Refused with every condition met: no distinct second page (the transfer takes dlgblank's hold), said.
    if (!CtrTap_reserveHint(front)) {
        ppFall(CTR_PP_F_NO_SPARE);
        return false;
    }
    ppHintFlight = true;
    return true;
}

// CtrBlank_bottomReady's first question (CTR_PP_BOTTOM_READY), the gate lock held, no bottom present on its way
// (CtrPacer_screenReady) and the game on top: 1 let the held bottom transfer through, 0 hold it, -1 dlgblank's own.
// The owner is first made as the held generation asks (its bottom transfer is held: no bottom GX write is on its way,
// and C3D_FrameEnd waited for the frame before).
PP_TEXT int CtrGpu_presentpubBottomReady(void) {
    bool top;
    if (!ppBottomHeld(&top)) return -1;
    ppHintFlight = false; // next Bottom, last GX write and flip both drained
    ppStockPending = false; // asked again: the last stock answer did not send it
    bool composed = ppComposedNow();
    // After the Split exit dropped the spare (PP_EXIT_MODE below) the renderer's buffering stands: a generation still
    // held is not given the spare again (its bottom takes dlgblank's single page; the gate answers stock).
    if (composed != ppOwner.owns && !(composed && ppEnding)) (void) ppSet(composed, !ppInSafeTransfer);
    if (!composed) return ppStockAnswer();
    u32 regs[5] = { 0 }; // the bottom's 0x68: buffer A, 0x6C: buffer B, 0x78: which one shows (bit 0)
    u32 to = osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT));
    bool read = R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400568, regs, sizeof(regs)));
    u32 shown = (regs[4] & 1) != 0 ? regs[1] : regs[0];
    read = read && to != 0 && shown != 0;
    if (read && ppOwner.owns && to == shown) {
        // Owned, and the target is the scanned page: another writer made the bottom single. In the interval the spare
        // is taken again (the buffering found now given back at the exit); after the Split exit the renderer's choice
        // stands and dlgblank's single page answers.
        ppOwner.owns = false;
        ppOwner.drops++;
        ppIntervalEnd(2, ppOwnerKind);
        if (ppEnding) {
            ppFall(CTR_PP_F_EXIT_MODE);
        } else {
            ppFall(CTR_PP_F_MODE_CHANGED);
            if (ppSet(true, !ppInSafeTransfer) == CTR_PP_TAKEN) to = osConvertVirtToPhys(CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT));
        }
        CtrGpu_ppLive = ppGen || ppOwner.owns;
    }
    int gate = ctrPpBottomGate(composed, read, ppOwner.owns, to != shown, top, ppNeedSwapTop && !ppDrawsDone);
    if (gate == CTR_PP_STOCK) {
        ppStocks++;
        return ppStockAnswer();
    }
    if (gate == CTR_PP_WAIT) {
        if (read) {
            ppWaits++;
        } else {
            ppQueued++;
            ppFall(CTR_PP_F_LCD_UNKNOWN);
        }
        ppWaited = true;
        return 0;
    }
    ppGos++;
    ppWaited = false;
    // The top's transfer is done (draws done): its swap is asked before the bottom's write starts, as dlgblank's is.
    if (ppNeedSwapTop && !ppInSafeTransfer) {
        ppNeedSwapTop = false;
        gfxScreenSwapBuffers(GFX_TOP, ppTopStereo);
    }
    // Its own swap right behind, as its transfer is let through (CtrGpu_presentpubPublish): shown with the top when the
    // top finished just before a vblank (ctr_presentpub.h). The callbacks run on this thread: counts that differ mean
    // the top's vblank callback has run and the bottom's not yet.
    if (ctrPpWithTop(ppNeedSwapTop, ppInSafeTransfer, ppDrawsDone, ppVblanks[0] != ppVblanks[1])) CtrGpu_ppPublish = 1;
    return 1;
}

// The queue's final destination lookup for the bottom transfer the gate just let through (ctr_frame_pacer.h's
// CTR_PP_DEST, CtrGpu_ppPublish 1; the gate lock held): the page as the stock lookup gives it, then the bottom's swap,
// asked now through the same swap chain as the queue's finish would (the pacer's hold included). The GPU is idle, so
// the transfer starts as releaseReady restarts the queue, before the swap can latch at the bottom's next vblank.
PP_TEXT u8* CtrGpu_presentpubPublish(gfx3dSide_t side) {
    u8* page = CtrPacer_backFramebuffer(GFX_BOTTOM, side);
    // The Bottom gate already saw the preceding flip drain. Adopt its tag before asking this flip: by queue
    // finish the new flip may already be pending, hiding whether the preceding menu was adopted.
    if (tapTwinAwaiting) tapTwinDrain();
    CtrGpu_ppPublish = 2;
    ppWithTops++;
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
    return page;
}

// The queue's finish swap of the bottom (CTR_PP_SWAP_BOTTOM, CtrGpu_ppPublish not 0; the gate lock held): asked again
// only when the destination did not ask it (the stylus hint page took the transfer: its swap comes here, after it).
PP_TEXT void CtrGpu_presentpubPublished(void) {
    if (CtrGpu_ppPublish != 2) gfxScreenSwapBuffers(GFX_BOTTOM, false);
    CtrGpu_ppPublish = 0;
}

// The vblank callbacks (CTR_PP_VBLANK), the gate lock held, after their releases: the spare given back once the
// generation submitted last is not composed (or a borrower has the bottom) and the bottom has drained, whether or not
// that generation has a bottom transfer of its own. The previous generation's last transfer and swap came first: its
// transfers ran before C3D_FrameEnd bound the next, and its flip must be shown (CtrPacer_presentpubSet). After the
// Split exit (ppEnding) the composed generation submitted last is the last on these pages: once its bottom is written
// (none held) and drained, the spare is given back with or without a successor (one with no screen transfer binds
// nothing, and none may come before the renderer's Off clear or the session's end).
PP_TEXT void CtrGpu_presentpubSettle(void) {
    bool top;
    bool last = ppEnding && !ppBottomHeld(&top);
    if (ppOwner.owns && (last || !ppComposedNow())) (void) ppSet(false, ppGxDrained());
    if (ppHintFlight && ppGxDrained() && CtrPacer_screenReady(GFX_BOTTOM)) ppHintFlight = false;
    CtrGpu_ppLive = ppGen || ppOwner.owns || ppHintFlight;
}

// The renderer's Off clear (CTR_PP_RECONFIGURE, the GPU idle: both bottom pages about to be cleared and the bottom made
// single) and the session's end: the composed generation submitted last is the last (ppEnding), so the spare is given
// back once its bottom's flip is shown (CtrGpu_presentpubSettle, here and on the vblank callbacks), before either page
// changes. The wait polls as HOME's does (2 ms sleeps); a flip still not shown after 80 ms is given back undrained, and
// said (PP_UNDRAINED). A hint swap can be pending without a composed owner.
PP_TEXT void CtrGpu_presentpubRetire(void) {
    for (unsigned tries = 0;; tries++) {
        LightLock_Lock(&ppGateLock);
        ppEnding = true;
        CtrGpu_presentpubSettle();
        if (ppOwner.owns && tries >= 40u) ppForce(CTR_PP_F_UNDRAINED);
        if (ppHintFlight && tries >= 40u) ppHintForce(CTR_PP_F_UNDRAINED);
        bool owns = ppOwner.owns || ppHintFlight;
        CtrGpu_ppLive = ppGen || owns;
        LightLock_Unlock(&ppGateLock);
        if (!owns) return;
        svcSleepThread(2000000);
    }
}

// The main thread's lines (CTR_PP_SAY after C3D_FrameEnd's run; CTR_PP_SAY_END at the session's end, --exit-after
// included): each fallback's first hit, then an interval's summary once it ended (said even when the next composed
// generation took the spare again before this line). The session end's call is bare (main.c's frozen slot), so its
// guard is here, first: with no generation bound this session (Original, presentpub = 0) it returns before the lock.
// With one, the spare is given back first (no successor comes: CtrGpu_presentpubRetire), so the summary is final.
PP_TEXT void CtrGpu_presentpubSay(bool end) {
#ifdef CTRPORT_PANEL_TRACE
    if (end) panelDump();
#endif
    if (end && CtrGpu_ppRan == 0) return;
    if (end) CtrGpu_presentpubRetire();
    u32 fell[CTR_PP_FALLBACKS], at[CTR_PP_FALLBACKS];
    LightLock_Lock(&ppGateLock);
    if (end) ppStockSettle(); // the waited transfer's last answer, when no frame end came after it
    CtrGpu_ppSay = 0;
    uint8_t fresh = ppFellNew;
    ppFellNew = 0;
    bool any = ppComposed != 0 || ppOwner.acquires != 0;
    for (unsigned k = 0; CTR_PP_FALLBACKS > k; k++) {
        fell[k] = ppFell[k];
        at[k] = ppFellAt[k];
        any = any || fell[k] != 0;
    }
#ifndef CTRPORT_PP_TRACKPAD_LOG
    any = any && ppHadSplit;
#endif
    bool summary = end ? any : ppEnded != 0;
    unsigned why = end ? 2u : ppEnded == 2 ? 0u : 1u;
    if (summary && !end) ppEnded = 0;
    CtrPpOwner o = ppOwner;
    u32 gens = ppGens, composed = ppComposed, gos = ppGos, waits = ppWaits, queued = ppQueued, stocks = ppStocks;
    u32 lifecycles = ppLifecycles, stockAfterWait = ppStockAfterWait, withTops = ppWithTops;
    LightLock_Unlock(&ppGateLock);
    for (unsigned k = 0; CTR_PP_FALLBACKS > k; k++)
        if ((fresh >> k & 1u) != 0)
            logWarn(ppFellFormat, ppFellNames[k], (unsigned) at[k], ppClass[(CTR_PP_EXPECTED_FALLBACKS >> k) & 1u], ppFellWhy[k],
                    (unsigned) fell[k]);
    if (summary)
        logInfo(ppSummary, ppSummaryWhy[why], (unsigned) gens, (unsigned) composed, (unsigned) o.acquires, (unsigned) o.releases,
                (unsigned) o.drops, (unsigned) o.refusals, (unsigned) lifecycles, (unsigned) gos, (unsigned) withTops,
                (unsigned) waits, (unsigned) queued, (unsigned) stocks, (unsigned) stockAfterWait, (unsigned) fell[0], (unsigned) fell[1],
                (unsigned) fell[2], (unsigned) fell[3], (unsigned) fell[4], (unsigned) fell[5], (unsigned) fell[6], (unsigned) fell[7]);
}

// A known borrower takes the bottom (CTR_PP_LEND: the menu's placement, before it chooses a page; main.c's yield).
// The generation held last keeps its decision through its last transfer, so the loan waits for the GPU (the borrower
// stops the game; this is its thread, so no generation is submitted meanwhile). Then it is published under the gate
// lock, so no later generation takes or keeps the spare, and the spare is given back once the bottom's flip is shown.
// True once it is not owned; else the caller waits for the flip and asks again.
PP_TEXT bool CtrGpu_presentpubLend(void) {
    LightLock_Lock(&ppGateLock);
    bool idle = !ppFrameBusy;
    if (idle) {
        if (CtrGpu_ppLent == 0 && (ppGen || ppOwner.owns)) ppFall(CTR_PP_F_BORROWED);
        CtrGpu_ppLent = 1;
        if (ppOwner.owns) (void) ppSet(false, ppGxDrained());
    }
    bool lent = idle && !ppOwner.owns && (!ppHintFlight || CtrPacer_screenReady(GFX_BOTTOM));
    LightLock_Unlock(&ppGateLock);
    if (!idle) CtrGpu_waitIdle();
    return lent;
}

// main.c's yield each frame (CtrBlank_yieldBottom) while a composed generation or the spare is live, only when it
// changes (CTR_PP_YIELD; with nothing live the macro sets the byte itself: the gate reads it only while live, and
// that starts on this thread). A borrower that did not lend at its placement (a test's page, the save-failure page)
// gets the page now.
PP_TEXT void CtrGpu_presentpubYield(bool yield) {
    if (!yield) {
        LightLock_Lock(&ppGateLock);
        CtrGpu_ppLent = 0;
        LightLock_Unlock(&ppGateLock);
        return;
    }
    for (unsigned tries = 0; !CtrGpu_presentpubLend() && 4u > tries; tries++)
        while (!CtrPacer_screenReady(GFX_BOTTOM)) CtrScreens_pacerWaitShown(GFX_BOTTOM, true);
}

// The renderer's Split exit (bsLeave8's CTR_PP_HANDOFF). Generations still held keep their decision;
// once the last composed one's bottom is written and its flip shown, or a later one that is not composed has drained,
// the vblank callbacks give the spare back (CtrGpu_presentpubSettle), with or without a successor. The Off clear that
// follows waits for that (CtrGpu_presentpubRetire); another reconfiguration that sets the bottom's buffering first is
// the renderer's choice (PP_EXIT_MODE, expected).
PP_TEXT void CtrGpu_presentpubHandoff(void) {
    LightLock_Lock(&ppGateLock);
    ppEnding = true;
    bool hint = ppHintFlight;
    LightLock_Unlock(&ppGateLock);
    // Unlike a composed owner the hint returns to single at the real swap.
    // Drain that transfer and flip before a new screen owner can use either
    // page. No wait for the regular handoff. Never wait holding gateLock. The wait is said (the main thread's own
    // line, expected); a flip still not shown after 80 ms is also said as PP_UNDRAINED by the retire.
    if (hint) {
        uint64_t t0 = svcGetSystemTick();
        CtrGpu_waitIdle();
        uint64_t t1 = svcGetSystemTick();
        CtrGpu_presentpubRetire();
        uint64_t t2 = svcGetSystemTick();
        unsigned idle = (unsigned) ((t1 - t0) * 1000000u / SYSCLOCK_ARM11), flip = (unsigned) ((t2 - t1) * 1000000u / SYSCLOCK_ARM11);
        logInfo(ppExitWait, ppClass[1], idle / 1000u, idle % 1000u, flip / 1000u, flip % 1000u);
    }
}

// HOME and sleep (the pacer's APT hook, CTR_PP_LIFECYCLE, after its forced flips and the GPU's idle): no composed
// generation carries over, and the spare is given back once the bottom's flip is shown, before the renderer's restore
// can reconfigure either page; a hint swap in flight is waited for the same way (the GPU's finish may have asked it
// during that idle, and the pacer may hold it). Resume is unowned; the next composed generation takes the spare afresh.
// The wait polls (2 ms sleeps, no vblank event wait: the lifecycle may stop them); a flip still not shown after 80 ms
// (about five refreshes) is given back undrained, and said (no swap can run then: the GPU is idle and the pacer holds
// nothing, unless the finish's swap came after its forced flips: that one goes with the reserved page dropped).
PP_TEXT void CtrGpu_presentpubLifecycle(void) {
    bool owned = false;
    for (unsigned tries = 0;; tries++) {
        LightLock_Lock(&ppGateLock);
        ppGen = false; // the vblank callbacks give the spare back too now, once drained (CtrGpu_presentpubSettle)
        CtrGpu_ppDrawn = 0;
        CtrGpu_trackpadTarget = nullptr;
        if (ppHintFlight && ppGxDrained() && CtrPacer_screenReady(GFX_BOTTOM)) ppHintFlight = false;
        ppStockSettle(); // the GPU is idle: the waited transfer has gone (or was dropped)
        owned = owned || ppOwner.owns;
        if (ppOwner.owns) {
            if (40u > tries) {
                (void) ppSet(false, !ppFrameBusy && ppGxDrained());
            } else {
                ppForce(CTR_PP_F_LIFECYCLE);
            }
        }
        if (ppHintFlight && tries >= 40u) ppHintForce(CTR_PP_F_LIFECYCLE);
        bool owns = ppOwner.owns || ppHintFlight;
        if (!owns && owned) ppLifecycles++;
        CtrGpu_ppLive = owns;
        LightLock_Unlock(&ppGateLock);
        if (!owns) return;
        svcSleepThread(2000000);
    }
}

// presentpub = 0 (an --ini line, settings.ini's line; ctr_battlesplit.h's BS_M0B_INI): no frame is the composed
// route's, the stock single page in the same package (the A arm of an A/B).
PP_TEXT bool CtrGpu_presentpubIni(const char* line) {
    int v = 0;
    if (sscanf(line, ppHintKey, &v) == 1) {
        ppHintOff = v == 0;
        return true;
    }
    if (sscanf(line, ppKey, &v) != 1) return false;
    CtrGpu_ppOff = (uint8_t) (v == 0);
    return true;
}

PP_TEXT bool CtrGpu_presentpubOwns(void) {
    return ppOwner.owns;
}
#endif

#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "ctr_fpsbox.h"
#include "ctr_menu.h"
#include "runner.h"

// Emit the landed FPS slots in address order, independent of GCC's call graph.
#define FPS_CODE __attribute__((no_reorder, noinline, noipa, optimize("Os"), section(".text_fpshonest")))
#define FPS_FOLLOWUP __attribute__((used, noinline, noipa, optimize("Os"), section(".text_fpshonest_followup")))
#define FPS_WINDOW_VBLANKS 60u
#define FPS_REFRESH_VBLANKS 15u
#define FPS_ROLLING __attribute__((noinline, noipa, optimize("Os"), section(".text_statsline")))

typedef struct {
    uint32_t pendingStep, destination;
    uint32_t shownStep, shownAt, clock;
    uint32_t start, frames, holds;
} FpsLcd;

typedef struct {
    uint64_t shown;
    uint64_t missed; // refreshes past the 2-vblank deadline after a picture
    uint32_t shownStep, shownAt, refreshAt, start;
    uint32_t excluded; // raw LCD clock minus displayed time
    uint32_t pendingStep, destination; // copied gameplay picture awaiting the scanout of this address
    bool joining;      // newly owned during gameplay; use observed time until it has a full history
} FpsHistory;

typedef struct {
    uint32_t raw, displayed;
} FpsStamp;

typedef struct {
    FpsLcd lcd[2];
    uint32_t sequence, step, generation;
    uint32_t bottomStampSequence;
    FpsStamp bottomStamp;
    uint8_t mask, pendingScreens;
    aptHookCookie apt;
    uint32_t aptEpoch, seenEpoch;
    bool active, bottomStamped, rawBottomStamped;
#ifdef CTRPORT_RING_FINISH_CHECK
    uint8_t ringQueues;
#endif
    bool timeFirst, rollingStarted;
    uint8_t rollingRate;
    bool loading;       // a room load runs; it began at each LCD's loadAt refresh
    uint8_t displayMask, displayCopies;
    bool displayChanged;
    uint32_t displaySequence, displayStep;
    uint32_t loadAt[2];
    FpsHistory history[2];
} FpsWatch;

// Call the existing dispatch targets through aliases to preserve their code order.
void fpsVBlank0Base(void*) __asm__("onVBlank0");
void fpsVBlank1Base(void*) __asm__("onVBlank1");
void fpsQueueFinishBase(gxCmdQueue_s*) __asm__("onQueueFinish");

#ifdef CTRPORT_RING_FINISH_CHECK
static void fpsRingFinish(gxCmdQueue_s* queue);
#else
static void fpsQueueFinish(gxCmdQueue_s* queue);
#endif

static FPS_FOLLOWUP void fpsShown(FpsLcd* lcd, uint32_t step, uint32_t vblank) {
    lcd->pendingStep = 0;
    if (lcd->shownStep == step) return;
    uint32_t period = vblank - lcd->shownAt;
    if (lcd->shownStep == 0 || period != 0) lcd->frames++;
    // A reset gives us an elapsed time but no witnessed flip. The first
    // sample may skip a pre-reset submission whose flip is still pending.
    // Only a full window without a new picture establishes a reset stall.
    if (lcd->shownStep != 0 ? period >= 3u :
        period >= FPS_WINDOW_VBLANKS && ((FpsWatch*) CtrFpsbox_watch())->timeFirst) lcd->holds++;
    lcd->shownStep = step;
    lcd->shownAt = vblank;
}

// Bit zero is the current refresh. In a period of P refreshes, the refreshes
// at elapsed 3..P came after the 30 Hz deadline; their ages are P-3..0. This
// also represents an open hold at sample time, without waiting for its
// replacement picture.
static FPS_ROLLING uint64_t fpsLateBits(uint32_t period) {
    if (period <= 2u) return 0;
    uint32_t span = period - 2u;
    return span < 64u ? (UINT64_C(1) << span) - 1u : ~UINT64_C(0);
}

static inline uint32_t fpsDisplayClock(const FpsWatch* watch, unsigned i, uint32_t vblank) {
    return (watch->loading ? watch->loadAt[i] : vblank) - watch->history[i].excluded;
}

static FPS_ROLLING void fpsShownAt(FpsHistory* history, uint32_t step, uint32_t at) {
    history->destination = 0;
    if (history->shown && history->shownStep == step) return;
    uint32_t period = at - history->shownAt;
    history->shownAt = at;
    // A joining head keeps its full observed interval, including a late first flip.
    // Do not infer an inter-picture deadline before the first one.
    history->missed = (period < 64u ? history->missed << period : 0) |
                      (history->shown ? fpsLateBits(period) : 0);
    // Bit zero is the latest shown refresh. The runner's step, not the queue
    // sequence, distinguishes a new picture from a resubmission.
    history->shown = period < 64u ? (history->shown << period) | 1u : 1u;
    history->shownStep = step;
}

// Cut only the paired load slice, not time between the loader and the next FPS read.
FPS_ROLLING void CtrGpu_fpsLoading(bool entering) {
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    FpsWatch* watch = CtrFpsbox_watch();
    if (watch == NULL || !watch->active) return;
    LightLock_Lock(&fpsGate);
    // A first sample inside a loader can activate a watch with no start mark.
    if (watch->loading != entering) {
        watch->loading = entering;
        for (unsigned i = 0; i < 2; i++) {
            uint32_t now = watch->lcd[i].clock;
            if (entering) watch->loadAt[i] = now;
            else watch->history[i].excluded += now - watch->loadAt[i];
        }
    }
    LightLock_Unlock(&fpsGate);
}

static FPS_CODE void fpsQueueHooks(FpsWatch* watch, bool enable) {
    extern __typeof__(queues) fpsQueues __asm__("queues");
    for (unsigned i = 0; i < sizeof(fpsQueues) / sizeof(*fpsQueues); i++) {
        gxCmdQueue_s* queue = fpsQueues[i];
        if (queue == NULL) continue;
#ifdef CTRPORT_RING_FINISH_CHECK
        unsigned bit = 1u << i;
        if (enable && (queue->callback == fpsQueueFinishBase || queue->callback == ringFinishCheck)) {
            watch->ringQueues &= (uint8_t) ~bit;
            if (queue->callback == ringFinishCheck) watch->ringQueues |= (uint8_t) bit;
            queue->callback = fpsRingFinish;
        } else if (!enable && queue->callback == fpsRingFinish) {
            queue->callback = (watch->ringQueues & bit) ? ringFinishCheck : fpsQueueFinishBase;
        }
#else
        (void) watch;
        if (queue->callback == (enable ? fpsQueueFinishBase : fpsQueueFinish))
            queue->callback = enable ? fpsQueueFinish : fpsQueueFinishBase;
#endif
    }
}

static FPS_FOLLOWUP void fpsResetActiveWindow(FpsWatch* watch, uint8_t mask,
                                               const volatile uint32_t clock[2]) {
    watch->mask = mask;
    watch->pendingScreens = 0;
    watch->rawBottomStamped = false;
    watch->timeFirst = watch->generation != 0;
    for (unsigned i = 0; i < 2; i++) {
        uint32_t now = clock[i];
        // Keep the reset clock across empty windows to detect a long stall
        // once the first picture appears.
        watch->lcd[i] = (FpsLcd) {.shownAt = now, .clock = now, .start = now};
    }
}

static FPS_ROLLING void fpsResetHistory(FpsWatch* watch, uint8_t keep, bool joining) {
    for (unsigned i = 0; i < 2; i++) {
        if (keep & (1u << i)) continue;
        uint32_t now = watch->lcd[i].clock;
        watch->history[i] = (FpsHistory) {.shownAt = now, .refreshAt = now, .start = now, .joining = joining};
        if (watch->loading) watch->loadAt[i] = now;
    }
}

static FPS_ROLLING void fpsResetWindow(FpsWatch* watch, uint8_t mask, const volatile uint32_t clock[2]) {
    fpsResetActiveWindow(watch, mask, clock);
    watch->rollingStarted = watch->displayChanged = watch->bottomStamped = false;
    watch->rollingRate = watch->displayCopies = 0;
    watch->displayMask = mask;
    fpsResetHistory(watch, 0, false);
}

static FPS_ROLLING uint32_t fpsCountBits(uint32_t bits) {
    bits -= (bits >> 1) & 0x55555555u;
    bits = (bits & 0x33333333u) + ((bits >> 2) & 0x33333333u);
    bits = (bits + (bits >> 4)) & 0x0f0f0f0fu;
    return (bits * 0x01010101u) >> 24;
}

static FPS_ROLLING uint32_t fpsHistoryCount(uint64_t bits) {
    return fpsCountBits((uint32_t)bits) + fpsCountBits((uint32_t)(bits >> 32) & 0x0fffffffu);
}

static FPS_ROLLING void fpsRefreshWindow(FpsWatch* watch, CtrFpsPresentation* out) {
    if (watch->loading || watch->displayMask == 0) return;
    const uint32_t interval = watch->rollingStarted ? FPS_REFRESH_VBLANKS : FPS_WINDOW_VBLANKS;
    unsigned ready = 0;
    bool due = true, firstJoined = false;
    for (unsigned i = 0; i < 2; i++) {
        unsigned bit = 1u << i;
        if (!(watch->displayMask & bit)) continue;
        const FpsHistory* history = &watch->history[i];
        uint32_t now = fpsDisplayClock(watch, i, watch->lcd[i].clock);
        if (history->joining) {
            if (now - history->start < FPS_REFRESH_VBLANKS) continue;
            firstJoined |= history->refreshAt == history->start;
        } else if (!history->shown) {
            return;
        }
        due &= now - history->refreshAt >= interval;
        ready |= bit;
    }
    if (!ready || (!due && !firstJoined && !watch->displayChanged)) return;
    uint32_t rate = FPS_WINDOW_VBLANKS / 2u;
    for (unsigned i = 0; i < 2; i++) {
        if (!(ready & (1u << i))) continue;
        FpsHistory* history = &watch->history[i];
        uint32_t now = fpsDisplayClock(watch, i, watch->lcd[i].clock);
        // Advance the origin in quarter-second steps even when a sample is late.
        uint32_t elapsed = now - history->refreshAt;
        history->refreshAt = now - elapsed % FPS_REFRESH_VBLANKS;
        uint32_t span = FPS_WINDOW_VBLANKS;
        if (history->joining) {
            uint32_t age = now - history->start;
            history->joining = age < span;
            // Count only actual refreshes since admission. Use whole 30 Hz slots,
            // so either phase of an on-time 2-refresh cadence gets full credit.
            if (history->joining) span = age & ~1u;
        }
        uint32_t sinceShown = now - history->shownAt;
        uint64_t shownBits = sinceShown < span ? history->shown << sinceShown : 0;
        uint64_t missedBits = (sinceShown < span ? history->missed << sinceShown : 0) | fpsLateBits(sinceShown);
        // Two late refreshes cost one picture. A catch-up one refresh after
        // its predecessor doesn't count: a 3+1 pair costs one, as a gap of 4 does.
        shownBits &= ~(shownBits >> 1);
        if (span != FPS_WINDOW_VBLANKS) {
            uint64_t window = (UINT64_C(1) << span) - 1u;
            shownBits &= window;
            missedBits &= window;
        }
        uint32_t shown = fpsHistoryCount(shownBits), missed = fpsHistoryCount(missedBits);
        uint32_t onTime = FPS_WINDOW_VBLANKS / 2u - (missed + 1u) / 2u;
        if (span != FPS_WINDOW_VBLANKS) {
            // Normalize both observations before rounding the rate, not the
            // lost pictures of this short window before multiplying them.
            shown = (shown * FPS_WINDOW_VBLANKS + span / 2u) / span;
            onTime = FPS_WINDOW_VBLANKS / 2u - (missed * (FPS_WINDOW_VBLANKS / 2u) + span / 2u) / span;
        }
        if (shown > onTime) shown = onTime;
        if (shown < rate) rate = shown;
    }
    watch->rollingStarted = true;
    watch->displayChanged = false;
    out->rollingRate = (uint8_t)rate;
    watch->rollingRate = out->rollingRate;
    out->refresh = true;
}

static FPS_ROLLING bool fpsCloseLogWindow(FpsWatch* watch, CtrFpsPresentation* out) {
    uint8_t mask = watch->mask;
    if (!mask) return false;
    for (unsigned i = 0; i < 2; i++) {
        FpsLcd* lcd = &watch->lcd[i];
        if ((mask & (1u << i)) && lcd->clock - lcd->start < FPS_WINDOW_VBLANKS) return false;
    }
    out->mask = mask;
    out->known = true;
    for (unsigned i = 0; i < 2; i++) {
        FpsLcd* lcd = &watch->lcd[i];
        out->lcd[i] = (CtrFpsLcdWindow) {lcd->start, lcd->clock, lcd->frames, lcd->holds};
        if ((mask & (1u << i)) && lcd->shownStep == 0) out->known = false;
        lcd->start = lcd->clock;
        lcd->frames = lcd->holds = 0;
    }
    return true;
}

static FPS_ROLLING bool fpsCloseWindow(FpsWatch* watch, CtrFpsPresentation* out) {
    fpsRefreshWindow(watch, out);
    out->rollingRate = watch->rollingRate;
    return fpsCloseLogWindow(watch, out);
}

// Keep GCC's adjacent-event dispatch in this late function, including its constants.
static FPS_CODE __attribute__((optimize("no-jump-tables")))
void fpsApt(APT_HookType hook, void* context) {
    FpsWatch* watch = context;
    // Low bit marks suspension. A restore advances the epoch even if its
    // matching suspend hook did not run while the counter was enabled.
    uint32_t epoch = __atomic_load_n(&watch->aptEpoch, __ATOMIC_RELAXED);
    if (hook == APTHOOK_ONSUSPEND || hook == APTHOOK_ONSLEEP)
        __atomic_store_n(&watch->aptEpoch, epoch | 1u, __ATOMIC_RELEASE);
    else if (hook == APTHOOK_ONRESTORE || hook == APTHOOK_ONWAKEUP)
        __atomic_store_n(&watch->aptEpoch, (epoch | 1u) + 1u, __ATOMIC_RELEASE);
}

// All GPU and LCD observations use the existing queue lock. Heldslow records
// the step at hand-over, even when the CPU has already started the next step
// before this queue finishes.
static FPS_CODE uint32_t fpsFront(unsigned screen) {
    u32 regs[5];
    u32 base = screen == GFX_TOP ? 0x400400 : 0x400500;
    if (R_FAILED(GSPGPU_ReadHWRegs(base + 0x68, regs, sizeof(regs)))) return 0;
    return regs[(regs[4] & 1u) != 0];
}

#ifdef CTRPORT_PANEL_TRACE
// The tour has many thousands of mostly 2:2 submissions. Compress only
// consecutive frame numbers with exactly that progression, after observation.
// No callback logs, reads pixels, allocates memory or waits for an LCD.
typedef struct {
    uint32_t seq, frame, epoch, edge[2];
    uint16_t n;
    char status[2];
} PanelRun;
typedef struct {
    PanelRun run;
    uint32_t page[2], directClock[2];
} PanelSubmission;
static struct {
    PanelRun runs[4096];
    PanelSubmission queue[8], *active, *pending[2];
    unsigned start, count, nr, seq, lost;
    uint64_t tick[2], first;
    uint32_t epoch, vb;
    unsigned seen;
    bool closed;
} panel;

// P: observed selection after completion. D: transfer into the selected page
// (edge zero unless wholly witnessed in blank). H: explicit hold or reuse.
// N: no target requested. X: dropped. R: replaced. U: evidence incomplete.
// Internal '-' and '+' mean still queued and still awaiting selection.
static void panelRetire(void) {
    while (panel.count) {
        PanelRun* r = &panel.queue[panel.start].run;
        if (r->status[0] == '-' || r->status[1] == '-' || r->status[0] == '+' || r->status[1] == '+') break;
        PanelRun* last = panel.nr ? &panel.runs[panel.nr - 1] : NULL;
        bool merge = last && last->n < UINT16_MAX && last->frame + last->n == r->frame &&
                     last->epoch == r->epoch && last->seq + last->n == r->seq;
        for (unsigned i = 0; merge && i < 2; ++i) {
            merge = last->status[i] == r->status[i] &&
                    (last->edge[i] ? last->edge[i] + 2u * last->n : 0) == r->edge[i];
        }
        if (merge) ++last->n;
        else if (panel.nr < sizeof(panel.runs) / sizeof(panel.runs[0])) panel.runs[panel.nr++] = *r;
        else ++panel.lost;
        panel.start = (panel.start + 1) % 8;
        --panel.count;
    }
}

static void panelBreak(void) {
    for (unsigned n = 0; n < panel.count; ++n) {
        PanelRun* r = &panel.queue[(panel.start + n) % 8].run;
        for (unsigned i = 0; i < 2; ++i) {
            if (r->status[i] == '-' || r->status[i] == '+' || r->edge[i] > panel.vb) {
                r->status[i] = 'U';
                r->edge[i] = 0;
            }
        }
    }
    panel.pending[0] = panel.pending[1] = panel.active = NULL;
    panelRetire();
    ++panel.epoch;
    panel.seen = panel.vb = 0;
    panel.tick[0] = panel.tick[1] = 0;
}

static void panelSubmit(unsigned targets, bool kept) {
    extern Runner* CtrHeldslow_liveRunner(void);
    Runner* runner = CtrHeldslow_liveRunner();
    bool tap = CtrPanel_tapHeld;
    CtrPanel_tapHeld = false;
    panel.active = NULL;
    if (panel.closed || !runner || (!targets && !kept && !tap)) return;
    if (panel.count == 8) panelBreak();
    PanelSubmission* s = &panel.queue[(panel.start + panel.count++) % 8];
    *s = (PanelSubmission){ .run = { .seq = ++panel.seq, .frame = runner->frameCount,
                                    .epoch = panel.vb ? panel.epoch : 0, .n = 1 } };
    for (unsigned i = 0; i < 2; ++i)
        s->run.status[i] = targets & (1u << i) ? '-' : kept || (tap && i == GFX_BOTTOM) ? 'H' : 'N';
    if (targets) panel.active = s;
}

static void panelDrop(unsigned i) {
    if (panel.active && panel.active->run.status[i] == '-') panel.active->run.status[i] = 'X';
}

static void panelRelease(unsigned i, u32 page) {
    PanelSubmission* s = panel.active;
    if (!s || s->run.status[i] != '-') return;
    u32 before = fpsFront(i);
    // A selector transition between observations cannot be attributed to
    // a callback retrospectively, even when this transfer reuses the page.
    if (panel.pending[i] && (!before || before == panel.pending[i]->page[i])) {
        panel.pending[i]->run.status[i] = 'U';
        panel.pending[i] = NULL;
    }
    if (!page || !before) {
        s->run.status[i] = 'U';
        return;
    }
    s->page[i] = page;
    if (page == before) {
        // The normal single-page path is Bottom. A selector alone never
        // dates an in-place write; require both endpoints in this blank.
        s->directClock[i] = UINT32_MAX;
        u32 line;
        if (i == GFX_BOTTOM && panel.tick[i] && svcGetSystemTick() - panel.tick[i] < BLANK_TRANSFER_TICKS &&
            R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400554, &line, sizeof(line))) &&
            (line < BLANK_TRANSFER_LINE || line >= BLANK_PICTURE_END))
            s->directClock[i] = panel.vb + ((panel.seen >> i) & 1u);
    }
}

static void panelComplete(void) {
    PanelSubmission* s = panel.active;
    if (!s) return;
    for (unsigned i = 0; i < 2; ++i) {
        if (!s->page[i] || s->run.status[i] != '-') continue;
        if (panel.pending[i]) {
            panel.pending[i]->run.status[i] = 'R';
            panel.pending[i] = NULL;
        }
        if (s->directClock[i]) {
            s->run.status[i] = 'D';
            u32 line;
            if (s->directClock[i] == panel.vb + ((panel.seen >> i) & 1u) &&
                fpsFront(i) == s->page[i] && R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400554, &line, sizeof(line))) &&
                (line < 82u || line >= BLANK_PICTURE_END) && svcGetSystemTick() - panel.tick[i] < BLANK_TRANSFER_TICKS)
                s->run.edge[i] = s->directClock[i];
        } else {
            // Already selected at completion: the first full scan is unknown.
            u32 front = fpsFront(i);
            if (!front || front == s->page[i]) s->run.status[i] = 'U';
            else {
                s->run.status[i] = '+';
                panel.pending[i] = s;
            }
        }
    }
}

// Pair independent callbacks by time, not by equality of the counters at
// boot. A duplicated callback, skew > 4 ms, or gap outside 12..21 ms ends the
// epoch. Nothing observed on just one side of an incomplete pair is retired.
static void panelVblank(unsigned i) {
    if (panel.closed) return;
    uint64_t now = svcGetSystemTick();
    const uint64_t ms = SYSCLOCK_ARM11 / 1000;
    unsigned bit = 1u << i;
    if ((panel.seen & bit) || (panel.seen && now - panel.first > 4 * ms) ||
        (panel.tick[i] && (now - panel.tick[i] < 12 * ms || now - panel.tick[i] > 21 * ms)))
        panelBreak();
    if (!panel.epoch) panel.epoch = 1;
    if (!panel.seen) panel.first = now;
    panel.tick[i] = now;
    panel.seen |= bit;
    PanelSubmission* s = panel.pending[i];
    PanelSubmission* writing = panel.active;
    bool copying = writing && writing->run.status[i] == '-' && writing->page[i] && !writing->directClock[i];
    if (s || copying) {
        u32 front = fpsFront(i);
        if (s && (!front || s->page[i] == front)) {
            s->run.status[i] = front ? 'P' : 'U';
            if (front) s->run.edge[i] = panel.vb + 1;
            panel.pending[i] = NULL;
        }
        // A pre-requested swap can latch before its transfer is confirmed.
        if (copying && (!front || writing->page[i] == front)) writing->run.status[i] = 'U';
    }
    if (panel.seen == 3) {
        ++panel.vb;
        panel.seen = 0;
        panelRetire();
    }
}

static void panelDump(void) {
    LightLock_Lock(&gateLock);
    panel.closed = true;
    panelBreak();
    LightLock_Unlock(&gateLock);
    for (unsigned i = 0; i < panel.nr; ++i) {
        const PanelRun* r = &panel.runs[i];
        logInfo("[panel/v1] seq=%u frame=%u n=%u epoch=%u top=%c:%u bottom=%c:%u\n",
                (unsigned)r->seq, (unsigned)r->frame, (unsigned)r->n, (unsigned)r->epoch,
                r->status[0], (unsigned)r->edge[0], r->status[1], (unsigned)r->edge[1]);
    }
    logInfo("[panel-end/v1] runs=%u rows=%u lost=%u\n", panel.nr, panel.seq, panel.lost);
}
#endif

static inline bool fpsInBottomBlank(uint32_t line) {
    return line < 82u || line >= BLANK_PICTURE_END;
}

static FPS_CODE void fpsCopied(FpsWatch* watch, unsigned screen, uint32_t destination, bool raw, bool display,
                               const FpsStamp* blankStamp) {
    if (!destination) return;
    FpsLcd* lcd = &watch->lcd[screen];
    FpsHistory* history = &watch->history[screen];
    uint32_t generation = watch->generation, step = watch->displayStep;
    raw = raw && generation != lcd->shownStep && generation != lcd->pendingStep;
    display = display && !(history->shown && history->shownStep == step);
    if (!raw && !display) return;
    // A write to the single-buffered Bottom can finish during its blank.
    // A stamped release can precede both the acknowledgement and the end of a load.
    u32 line;
    bool inBlank = (!blankStamp || (raw && !watch->rawBottomStamped)) &&
                   screen == GFX_BOTTOM && destination == fpsFront(screen) &&
                   R_SUCCEEDED(GSPGPU_ReadHWRegs(0x400554, &line, sizeof(line))) && fpsInBottomBlank(line);
    if (raw) {
        if (blankStamp && watch->rawBottomStamped) fpsShown(lcd, generation, blankStamp->raw);
        else if (inBlank) fpsShown(lcd, generation, lcd->clock);
        else lcd->destination = destination, lcd->pendingStep = generation;
    }
    if (display) {
        if (blankStamp) fpsShownAt(history, step, blankStamp->displayed);
        else if (inBlank) fpsShownAt(history, step, fpsDisplayClock(watch, screen, lcd->clock));
        else history->destination = destination, history->pendingStep = step;
    }
}

static inline uint8_t fpsGameMask(bool paused, bool gameBelow, bool splitBottom) {
    if (paused) return 0;
    if (gameBelow) return 2;
    return splitBottom ? 3 : 1;
}

static inline bool fpsPaused(uint32_t epoch) {
    extern const struct { uint8_t cfg[3]; bool menuIsOpen; } fpsArgui __asm__("CtrArgui_state");
    return (epoch & 1u) || fpsArgui.menuIsOpen || CtrSavewarn_fpsPaused();
}

// Publish the display owner and game step under gateLock before any GPU
// callback can observe this hand-over. The raw sampler has its own origin.
static FPS_ROLLING void fpsPublish(unsigned screens) {
    FpsWatch* watch = CtrFpsbox_watch();
    extern uint8_t CtrScreens_pacerGame;
    watch->displayCopies = 0;
    // A console-only copy has no new pacer identity; never borrow the old one.
    if (!(screens & (1u << CtrScreens_pacerGame)) ||
        !CtrFpsbox_submission(&watch->displaySequence, &watch->displayStep)) return;
    bool paused = fpsPaused(__atomic_load_n(&watch->aptEpoch, __ATOMIC_ACQUIRE));
#ifdef CTRPORT_M0B
    extern bool CtrM0b_fpsBottomShown(void);
    bool split = CtrM0b_fpsBottomShown();
#else
    bool split = CtrMidfight_splitShown();
#endif
    uint8_t mask = fpsGameMask(paused, CtrScreens_pacerGame == GFX_BOTTOM, split && CtrSavewarn_fpsBottomOwned());
    if (watch->displayMask != mask) {
        fpsResetHistory(watch, watch->displayMask & mask, watch->rollingStarted);
        watch->displayMask = mask;
        watch->displayChanged = true;
    }
    watch->displayCopies = screens & mask;
}

static FPS_CODE void fpsObserveQueue(gxCmdQueue_s* queue) {
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    extern __typeof__(runQueueNow) fpsRunQueue __asm__("runQueueNow");
    extern __typeof__(runKind) fpsRunKind __asm__("runKind");
    extern __typeof__(needSwapTop) fpsNeedTop __asm__("needSwapTop");
    extern __typeof__(needSwapBot) fpsNeedBottom __asm__("needSwapBot");
    extern __typeof__(held) fpsHeld __asm__("held");
    extern __typeof__(heldCount) fpsHeldCount __asm__("heldCount");
    extern __typeof__(lastTo) fpsLastTo __asm__("lastTo");
    FpsWatch* watch = CtrFpsbox_watch();
    LightLock_Lock(&fpsGate);
    uint32_t sequence, step;
    if (watch->active && queue == fpsRunQueue && fpsRunKind == RUN_SCREENS &&
        CtrFpsbox_submission(&sequence, &step)) {
        if (watch->sequence != sequence) {
            watch->sequence = sequence;
            if (watch->generation == 0 || watch->step != step) {
                watch->step = step;
                if (++watch->generation == 0) watch->generation = 1;
            }
            watch->pendingScreens = watch->mask;
        }
        unsigned done = (fpsNeedTop ? 1u : 0u) | (fpsNeedBottom ? 2u : 0u);
        for (unsigned h = 0; h < fpsHeldCount; h++) done &= ~(1u << fpsHeld[h].screen);
        unsigned raw = done & watch->pendingScreens;
        unsigned display = sequence == watch->displaySequence ? done & watch->displayCopies : 0;
        watch->pendingScreens &= (uint8_t) ~raw;
        watch->displayCopies &= (uint8_t) ~display;
        for (unsigned i = 0; i < 2; i++) {
            unsigned bit = 1u << i;
            if (!((raw | display) & bit)) continue;
            const FpsStamp* stamp = i == GFX_BOTTOM && watch->bottomStamped &&
                watch->bottomStampSequence == sequence ? &watch->bottomStamp : NULL;
            fpsCopied(watch, i, fpsLastTo[i * 2], raw & bit, display & bit, stamp);
        }
    }
    LightLock_Unlock(&fpsGate);
}

// While holding gateLock, after the native handler has made its release
// decision. A front-buffer transfer in this path could only have been let
// through in the blank unless dlgblank forced it or the gate was disabled.
// Record the release refresh even if the finish arrives during scanout.
static FPS_FOLLOWUP void fpsStampBottom(FpsWatch* watch) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(frameBusy) fpsFrameBusy __asm__("frameBusy");
    extern __typeof__(runKind) fpsRunKind __asm__("runKind");
    extern __typeof__(needSwapBot) fpsNeedBottom __asm__("needSwapBot");
    extern __typeof__(held) fpsHeld __asm__("held");
    extern __typeof__(heldCount) fpsHeldCount __asm__("heldCount");
    extern __typeof__(vblankCallbacks) fpsClock __asm__("vblankCallbacks");
    extern __typeof__(lastTo) fpsLastTo __asm__("lastTo");
    extern bool fpsGateOff __asm__("gateOff");
    extern bool fpsBlankGaveUp __asm__("blankGaveUp");
    extern uint8_t fpsBlankForcedRun __asm__("blankForcedRun");
    // startQueue sets frameBusy under the same gate, after FrameEnd stores
    // the held entries. Until then the pacer sequence can already be new
    // while runKind and lastTo still describe the previous frame.
    if (!watch->active || (watch->mask != 3 && !(watch->displayCopies & 2u)) ||
        CtrScreens_pacerGame != GFX_TOP || !fpsFrameBusy || fpsRunKind != RUN_SCREENS || !fpsNeedBottom ||
        fpsGateOff || fpsBlankGaveUp || fpsBlankForcedRun != 0) return;
    uint32_t sequence, step;
    if (!CtrFpsbox_submission(&sequence, &step) ||
        (watch->mask != 3 && sequence != watch->displaySequence) ||
        (watch->bottomStamped && watch->bottomStampSequence == sequence)) return;
    for (unsigned h = 0; h < fpsHeldCount; h++)
        if (fpsHeld[h].screen == GFX_BOTTOM) return;
    if (fpsLastTo[2] == 0 || fpsLastTo[2] != fpsFront(GFX_BOTTOM)) return;
    watch->bottomStampSequence = sequence;
    uint32_t now = fpsClock[GFX_BOTTOM];
    // Queue completion can acknowledge a release timestamp from before a load ended.
    watch->bottomStamp = (FpsStamp) {now, fpsDisplayClock(watch, GFX_BOTTOM, now)};
    watch->bottomStamped = true;
    watch->rawBottomStamped = watch->mask == 3;
}

static FPS_CODE void fpsAfterQueue(void) {
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    LightLock_Lock(&fpsGate);
    fpsStampBottom(CtrFpsbox_watch());
    LightLock_Unlock(&fpsGate);
}

#ifndef CTRPORT_RING_FINISH_CHECK
static FPS_CODE void fpsQueueFinish(gxCmdQueue_s* queue) {
    fpsObserveQueue(queue);
    fpsQueueFinishBase(queue);
    fpsAfterQueue();
}
#endif

static FPS_CODE void fpsVblank(FpsWatch* watch, unsigned screen) {
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    extern __typeof__(vblankCallbacks) fpsClock __asm__("vblankCallbacks");
    LightLock_Lock(&fpsGate);
    fpsStampBottom(watch);
    FpsLcd* lcd = &watch->lcd[screen];
    lcd->clock = fpsClock[screen];
    FpsHistory* history = &watch->history[screen];
    if (watch->active && (history->destination || lcd->pendingStep)) {
        u32 front = fpsFront(screen);
        if (history->destination && history->destination == front)
            fpsShownAt(history, history->pendingStep, fpsDisplayClock(watch, screen, lcd->clock));
        if (lcd->pendingStep && lcd->destination == front) fpsShown(lcd, lcd->pendingStep, lcd->clock);
    }
    LightLock_Unlock(&fpsGate);
}

static FPS_CODE void fpsVBlank1(void* unused) {
    (void) unused;
    fpsVBlank1Base(NULL);
    fpsVblank(CtrFpsbox_watch(), GFX_BOTTOM);
}

static FPS_CODE void fpsVBlank0(void* unused) {
    (void) unused;
    fpsVBlank0Base(NULL);
    fpsVblank(CtrFpsbox_watch(), GFX_TOP);
}

#ifdef CTRPORT_RING_FINISH_CHECK
static FPS_CODE void fpsRingFinish(gxCmdQueue_s* queue) {
    fpsObserveQueue(queue);
    ringFinishCheck(queue);
    fpsAfterQueue();
}
#endif

FPS_CODE void CtrGpu_fpsStop(void* context) {
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    FpsWatch* watch = context;
    if (watch == NULL || !watch->active) return;
    LightLock_Lock(&fpsGate);
    fpsTracking = watch->active = watch->loading = false;
    fpsQueueHooks(watch, false);
    LightLock_Unlock(&fpsGate);
    aptUnhook(&watch->apt);
    __atomic_store_n(&watch->aptEpoch, 0u, __ATOMIC_RELEASE);
    C3Di_RenderQueueEnableVBlank();
}

FPS_CODE bool CtrGpu_fpsRead(void** context, bool reset, CtrFpsPresentation* out) {
    extern uint8_t CtrScreens_pacerGame;
    extern __typeof__(gateLock) fpsGate __asm__("gateLock");
    extern __typeof__(vblankCallbacks) fpsClock __asm__("vblankCallbacks");
    FpsWatch* watch = *context;
    if (watch == NULL) {
        extern Runner* CtrHeldslow_liveRunner(void);
        if (CtrHeldslow_liveRunner() == NULL) return false;
        watch = calloc(1, sizeof(*watch));
        if (watch == NULL) return false;
        __atomic_store_n(context, watch, __ATOMIC_RELEASE);
    }
    // Home/sleep restores the original vblank targets. Rebind at the next
    // enabled sample. With the counter Off, the original targets run directly.
    uint32_t epoch = __atomic_load_n(&watch->aptEpoch, __ATOMIC_ACQUIRE);
    bool bind = !watch->active || watch->seenEpoch != epoch;
    if (bind) {
        watch->seenEpoch = epoch;
        if (!watch->active) aptHook(&watch->apt, fpsApt, watch);
        if (!(epoch & 1u)) {
            gspSetEventCallback(GSPGPU_EVENT_VBlank0, fpsVBlank0, NULL, false);
            gspSetEventCallback(GSPGPU_EVENT_VBlank1, fpsVBlank1, NULL, false);
        }
        reset = true;
    }
    bool paused = fpsPaused(epoch);
    bool split = !paused && CtrMidfight_splitShown();
#ifdef CTRPORT_M0B
    extern bool CtrM0b_fpsBottomShown(void);
    split = split || (!paused && CtrM0b_fpsBottomShown());
#endif
    uint8_t mask = fpsGameMask(paused, CtrScreens_pacerGame == GFX_BOTTOM,
                             !paused && split && CtrSavewarn_fpsBottomOwned());
    LightLock_Lock(&fpsGate);
    fpsQueueHooks(watch, true);
    fpsTracking = watch->active = true;
    bool complete = false;
    if (watch->mask != mask || reset) {
        // Raw diagnostics still exclude any hand-over preceding this sample.
        CtrFpsbox_submission(&watch->sequence, &watch->step);
        if (!bind && watch->rollingStarted && mask && watch->mask) {
            fpsResetActiveWindow(watch, mask, fpsClock);
            if (reset) {
                // A physical game-screen move has no common gameplay head.
                watch->displayMask = mask;
                watch->displayCopies = 0;
                watch->displayChanged = true;
                fpsResetHistory(watch, 0, true);
            }
            fpsRefreshWindow(watch, out);
        } else {
            fpsResetWindow(watch, mask, fpsClock);
        }
    } else {
        complete = fpsCloseWindow(watch, out);
    }
    LightLock_Unlock(&fpsGate);
    return complete;
}
#endif

extern void dropHeldTransfers(void) __asm__("vertexDropTransfers");
static __attribute__((used, noipa, section(".text_vertex_ring"))) void vertexDropTransfers(void) {
    dropHeldTransfersBody();
}

#ifdef CTR_VERTEX_RING_LIMIT
__attribute__((noipa, section(".text_vertex_ring")))
unsigned CtrGpu_vertexSlot(void) {
    return (unsigned)queueIndex;
}

__attribute__((noipa, section(".text_vertex_ring")))
void CtrGpu_vertexFallback(CtrVertexSite site, bool inFrame) {
    // Called by the recording thread. The extra bucket is the batch allocator's outside-frame idle join.
    static unsigned counts[CTR_VERTEX_SITE_COUNT + 1] CTR_VERTEX_RING_BSS;
    static const char restart[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_VERTEX_RUN_RESTART site=%u count=%u\n";
    static const char idle[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_VERTEX_IDLE_JOIN site=%u count=%u\n";
    static const char refused[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_VERTEX_RECORD_REFUSED site=%u count=%u\n";
    unsigned count = ++counts[inFrame ? site : CTR_VERTEX_SITE_COUNT];
    logInfo(!inFrame ? idle : site >= CTR_VERTEX_PRESENT5 ? refused : restart, (unsigned)site, count);
}

// A wait is expected exactly when this reservation intersects a still-live command-list reader.
__attribute__((noipa, section(".text_vertex_ring")))
unsigned CtrGpu_vertexReaders(unsigned waitMask, CtrVertexSite site) {
    static unsigned waits[CTR_VERTEX_SITE_COUNT] CTR_VERTEX_RING_BSS;
    static const char message[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_VERTEX_OVERLAP_WAIT site=%u count=%u slots=%u\n";
    bool slept = false;
    uint64_t start = 0;
    for (;;) {
        unsigned readers = 0;
        LightLock_Lock(&gateLock);
        for (unsigned q = 0; frameBusy && q < 3; q++) {
            gxCmdQueue_s* queue = queues[q];
            if (!queue || (queue != runQueueNow && queue != pendingQueue)) continue;
            // lastEntry is the completed count, including any early prefix
            // skipped on final submission. curEntry includes unfinished work.
            for (unsigned i = __atomic_load_n(&queue->lastEntry, __ATOMIC_ACQUIRE); i < queue->numEntries; i++) {
                if ((queue->entries[i].data[0] & 0xff) == 1) {
                    readers |= 1u << q;
                    break;
                }
            }
        }
        LightLock_Unlock(&gateLock);
        if (!(readers & waitMask)) {
            if (slept) {
                uint64_t ticks = svcGetSystemTick() - start;
                waitTicks += ticks;
                waitTotalTicks += ticks;
                logInfo(message, (unsigned)site, ++waits[site], waitMask);
            }
            return readers;
        }
        if (!slept) {
            start = svcGetSystemTick();
            slept = true;
        }
        svcSleepThread(100 * 1000);
        // A pending reader may be behind a transfer held across sleep/HOME.
        dropHeldTransfers();
    }
}
#endif

// Snapshot only submitted work. An empty behind queue is rebound at completion
// without a GPU run and may not increment completions.
__attribute__((noipa, section(".text_vertex_ring")))
uint32_t CtrGpu_submittedDrawFence(void) {
    LightLock_Lock(&gateLock);
    gxCmdQueue_s* pending = pendingQueue;
    bool queuedWork = pending && pending->lastEntry < pending->numEntries;
    uint32_t due = completions + (frameBusy ? 1u : 0u) + (queuedWork ? 1u : 0u);
    LightLock_Unlock(&gateLock);
    return due;
}

__attribute__((noipa, section(".text_vertex_ring")))
static bool CtrGpu_waitDrawFence(uint32_t due) {
    bool slept = false;
    for (;;) {
        LightLock_Lock(&gateLock);
        uint32_t done = completions + (frameBusy && drawsDone ? 1u : 0u);
        bool ready = !frameBusy || (int32_t)(done - due) >= 0;
        LightLock_Unlock(&gateLock);
        if (ready) return slept;
        slept = true;
        svcSleepThread(100 * 1000);
        dropHeldTransfers();
    }
}

__attribute__((noipa, section(".text_vertex_ring")))
uint64_t CtrGpu_waitSpareDrawFence(uint32_t due) {
    uint64_t start = svcGetSystemTick();
    if (!CtrGpu_waitDrawFence(due)) return 0;
    uint64_t ticks = svcGetSystemTick() - start;
    waitTicks += ticks;
    waitTotalTicks += ticks;
    return ticks;
}

__attribute__((noipa, section(".text_vertex_ring")))
void CtrGpu_waitAtlasTeardown(CtrGpuAtlas atlas) {
    static unsigned waits[CTR_GPU_ATLAS_COUNT] CTR_VERTEX_RING_BSS;
    static const char crispart[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_CRISPART_TEARDOWN_WAIT EXPECTED count=%u\n";
    static const char smalltext[] __attribute__((section(".rodata_vertex_ring"))) =
        "Renderer: REND_SMALLTEXT_TEARDOWN_WAIT EXPECTED count=%u\n";
    if (CtrGpu_waitDrawFence(CtrGpu_submittedDrawFence())) {
        logInfo(atlas == CTR_GPU_ATLAS_CRISPART ? crispart : smalltext, ++waits[atlas]);
    }
}

#ifdef ENABLE_WAD17
// Match the old no-argument teardown calls so the atlas callers keep their slots.
__attribute__((noipa, section(".text_vertex_ring")))
void CtrGpu_waitCrispartTeardown(void) {
    CtrGpu_waitAtlasTeardown(CTR_GPU_ATLAS_CRISPART);
}

#ifdef CTRPORT_TARGET_N3DS
__attribute__((noipa, section(".text_vertex_ring")))
void CtrGpu_waitSmalltextTeardown(void) {
    CtrGpu_waitAtlasTeardown(CTR_GPU_ATLAS_SMALLTEXT);
}
#endif
#endif

// Playtest held-frame timing. The queue gate owns the samples. A Top flip can precede the queue's final callback,
// so the held record joins to the completed generation by submission sequence when the main thread prints it.
#ifdef CTRPORT_PLAY_TEST_BOOT
#define HELD_TIMING_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_held_timing")))

static HELD_TIMING_CODE void heldTimingBottom(bool ready) {
    CtrHeldTimingQueue* queue = CtrHeldslow_playQueue();
    if (queue == NULL || queue->active.seq == 0 || queue->active.timing.bottom == CTR_HELD_BOTTOM_WAITED) return;
    for (uint32_t i = 0; i < heldCount; i++) {
        if (held[i].screen == GFX_BOTTOM) {
            queue->active.timing.bottom = ready ? CTR_HELD_BOTTOM_READY : CTR_HELD_BOTTOM_WAITED;
            return;
        }
    }
}

static inline uint16_t heldTimingTenths(uint64_t ticks) {
    const uint64_t ticksPerMs = (uint64_t) CPU_TICKS_PER_MSEC;
    uint64_t tenths = (ticks * 10u + ticksPerMs / 2u) / ticksPerMs;
    return tenths >= UINT16_MAX ? UINT16_MAX : (uint16_t) tenths;
}

static HELD_TIMING_CODE void heldTimingFinish(bool completed, uint64_t queueTicks, uint64_t gpuTicks) {
    CtrHeldTimingQueue* queue = CtrHeldslow_playQueue();
    if (queue == NULL) return;
    uint32_t seq = queue->active.seq;
    if (seq == 0) return;
    if (completed) {
        queue->active.timing.gpu = heldTimingTenths(gpuTicks);
        queue->active.timing.presentWait = heldTimingTenths(queueTicks > gpuTicks ? queueTicks - gpuTicks : 0);
        queue->slots[seq % CTR_HELD_TIMING_SLOTS] = queue->active;
    }
    queue->active.seq = 0;
}

HELD_TIMING_CODE bool CtrGpu_heldTiming(uint32_t seq, CtrHeldTiming* timing) {
    if (seq == 0) return false;
    LightLock_Lock(&gateLock);
    const CtrHeldTimingQueue* queue = CtrHeldslow_playQueue();
    const CtrHeldTimingSlot* slot = queue != NULL ? &queue->slots[seq % CTR_HELD_TIMING_SLOTS] : NULL;
    bool found = slot != NULL && slot->seq == seq;
    if (found) *timing = slot->timing;
    LightLock_Unlock(&gateLock);
    return found;
}
#endif // CTRPORT_PLAY_TEST_BOOT held timing

// ===[ Bottom screenshot owner (ctr_gpu_queue.h) ]===
// The Bottom target queued at the last C3D_FrameEnd. Only the recording thread writes this record, including the
// idle and vertex waits' drop path. GSP callbacks drive queue completion, not this receipt. The pointer is only compared.
static struct ShotBottom {
    const C3D_RenderTarget* target;
    const void* color;
    u16 width, height;
    GPU_COLORBUF format;
    bool cancelled;
} shotBottom;

static __attribute__((noinline, section(".text_vertex_ring"))) void shotBottomCancel(void) {
    shotBottom.cancelled = true;
}

void CtrGpu_shotBottomForget(const C3D_RenderTarget* target) {
    if (target == nullptr || shotBottom.target == target) shotBottom.target = nullptr;
}

void CtrGpu_shotBottomSent(const C3D_RenderTarget* target) {
    shotBottom.target = target;
    shotBottom.color = target->frameBuf.colorBuf;
    shotBottom.width = target->frameBuf.width;
    shotBottom.height = target->frameBuf.height;
    shotBottom.format = target->frameBuf.colorFmt;
    shotBottom.cancelled = false;
}

const char* CtrGpu_shotBottomUnowned(const C3D_RenderTarget* target) {
    if (target == nullptr) return "none";
    if (shotBottom.target != target) return "unsent";
    if (shotBottom.cancelled) return "cancelled";
    if (CtrGpu_busy()) return "pending"; // the no-application-surface capture need not have joined the GPU
    if (!target->ownsColor) return "borrowed";
    if (target->frameBuf.colorBuf != shotBottom.color || target->frameBuf.width != shotBottom.width ||
        target->frameBuf.height != shotBottom.height || target->frameBuf.colorFmt != shotBottom.format) return "changed";
    return nullptr;
}

#ifdef CTRPORT_DRAWBASE_PMU
#include "ctr_drawbase_pmu_sections.inc"
void DrawBase_gpuDrain(void);
DRAWBASE_PMU_TEXT void DrawBase_gpuDrain(void) {
    CtrGpu_waitIdle();
    // Join the callback even if the queue already reported idle. No new recorded work can be submitted here.
    LightLock_Lock(&gateLock);
    LightLock_Unlock(&gateLock);
}
#endif

#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_STRIPFRONT) // (CMake: only with the strip run, K's one caller)
// K: the two-camera route's mid-frame hand-over; new functions only, after everything above.
#include "ctr_gpu_twocam.inc"
#endif
