// Lets the CPU record a frame while the GPU still runs the one before.
//
// citro3d's C3D_FrameBegin waits for the GPU to finish the last frame before
// recording can start, so a frame took the CPU's time plus the GPU's.
// ctr_gpu_queue.c replaces citro3d's frame functions (its renderqueue.c) with
// a version that alternates two GX queues and records each frame into the
// command buffer after the last one's commands (a ring), so the frame before
// can stay on the GPU while the next is recorded. C3D_FrameEnd then waits for
// it before handing over the new one, as the screens' transfers and flips
// must follow it.
//
// What the GPU still reads while the next frame is recorded has to stay put:
// its commands and vertices (rings), and the memory it samples, which
// ctr_memory.c keeps from being reused until the GPU is done with it (it
// holds back linear and VRAM frees made while the GPU is busy).
#ifndef CTRPORT_CTR_GPU_QUEUE_H
#define CTRPORT_CTR_GPU_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <3ds.h>
#include <citro3d.h>
#include "ctr_vertex_ring.h"

// C3D_FrameBegin without waiting for the GPU: the frame's commands follow the
// last frame's in the command buffer, or start it over (after waiting) when
// fewer than minWords are left after them.
bool CtrGpu_frameBeginOverlapped(uint32_t minWords);

// Waits until the GPU has run everything handed to it, a frame's held-back
// screen transfers included (and so its flips asked for). Recording a frame
// hands it nothing until C3D_FrameEnd (or C3D_FrameBegin's full wait).
void CtrGpu_waitIdle(void);

// Whether work handed to the GPU isn't done yet (held-back transfers too).
bool CtrGpu_busy(void);

// How many times the GPU has finished the work handed to it; anything
// handed over before a count was read is done once the count has moved on.
uint32_t CtrGpu_completions(void);
// Main recording thread only. An intersecting previous queue may stop
// reading vertices before its screen transfers finish.
#ifdef CTR_VERTEX_RING_LIMIT
unsigned CtrGpu_vertexSlot(void);
void CtrGpu_vertexFallback(CtrVertexSite site, bool inFrame);
unsigned CtrGpu_vertexReaders(unsigned waitMask, CtrVertexSite site);
#endif
// The count at which everything handed over so far is done: one more than
// now, or two with a frame waiting behind the one on the GPU
// (CtrGpu_frameEndBehind). Memory freed now is reusable from then on.
uint32_t CtrGpu_completionDue(void);

// C3D_FrameEnd for a frame that drew on no screen (fixed 2:1 frame skip's
// unshown frames), without waiting for the frame
// before: if that is still on the GPU, this one waits behind it in the GPU's
// queue and is started when it finishes (from the GSP thread), and the GPU
// counts as busy until both are done. The next frame then records into a
// third queue. False, with the frame still open, if it drew on a screen.
bool CtrGpu_frameEndBehind(void);
// The GX commands (command lists, fills, copies) the frame being recorded has
// queued so far, and how many of them are fills and copies; its last command
// list is added when it ends.
uint32_t CtrGpu_frameCommands(uint32_t* fills, uint32_t* copies);

// The GPU's time on the frames it finished since the last call: [0] frames
// with screen transfers (shown), [1] those without (unshown, skipped).
typedef struct {
    uint32_t frames[2];
    float avgMs[2], maxMs[2];
} CtrGpuFrameStats;
void CtrGpu_takeFrameGpuStats(CtrGpuFrameStats* out);

// Test hook (pacestress.txt "gpu<ms>" and "gpuskip<ms>", CtrPacer_loadStress):
// the GPU counts a frame's draws as done no sooner than this long after the
// frame's queue started, for frames with screen transfers and without, so an
// emulator that runs the GPU's work at once shows a console's GPU-bound
// pacing. 0 turns it off.
void CtrGpu_setSimulatedGpu(float screensMs, float noScreensMs);

// The GX commands a frame's queue holds. citro3d's 32 are raised to
// CTR_GPU_QUEUE_ENTRIES when there is memory for them. Nothing takes commands
// out of the queue until the frame ends, and libctru panics when it is full.
#define CTR_GPU_QUEUE_ENTRIES 128
uint32_t CtrGpu_queueCapacity(void);

// Once the command buffer's end is near: whether this frame can carry on at
// its start, with at least minWords there, rather than having the GPU run the
// frame so far. True only if the frame began past the start (an overlapped
// begin) and hasn't wrapped yet.
bool CtrGpu_canWrapCommandBuffer(uint32_t minWords);

// Carries on at the command buffer's start, after waiting for the frame
// before. Call right after C3D_FrameSplit, with nothing recorded since, and
// only when CtrGpu_canWrapCommandBuffer said so.
void CtrGpu_wrapCommandBuffer(void);

// A GX command added to the queue of the frame being recorded (epoch: the recording's, CtrGpu_cancelCopy), which
// the GPU is handed when the frame ends, it is ended early or its commands so far are handed over mid-frame.
typedef struct {
    void* queue;
    uint32_t epoch;
    uint16_t index;
} CtrGpuQueued;

// The GX command added last.
CtrGpuQueued CtrGpu_lastQueued(void);

// Turns a queued texture copy from `from` to `to` into one that changes
// nothing (16 bytes of its destination onto themselves), if the GPU hasn't
// been handed it yet. The queue keeps its length, so the GPU's completions
// still count as before.
bool CtrGpu_cancelCopy(CtrGpuQueued queued, const void* from, const void* to);

// Whether the frame being recorded holds a texture copy, not yet handed to
// the GPU, that writes somewhere in [start, start + size) from elsewhere (a
// cancelled copy writes its destination onto itself and doesn't count).
bool CtrGpu_queuedCopyInto(const void* start, uint32_t size);

// A render target over tex wherever it is, linear memory included (citro3d
// allows only VRAM). Used by the FCRAM self-test and cached source patches.
C3D_RenderTarget* CtrGpu_renderTargetAnywhere(C3D_Tex* tex);

// System ticks the main thread waited for idle, vertex overlap or spare draws since the last call.
uint64_t CtrGpu_takeWaitTicks(void);
// The same, since the start (CtrGpu_takeWaitTicks doesn't reset it).
uint64_t CtrGpu_waitTotalTicks(void);

// The word of the command buffer the frame being recorded began at, and the
// whole buffer (flickerprobe.txt's records and its "flush" switch).
uint32_t CtrGpu_frameStartWord(void);
void CtrGpu_commandBuffer(uint32_t** words, uint32_t* bytes);

// A frame's screen transfers are held back in its queue until each screen's
// last flip has been shown (and let go by the frame pacer); the frame's draws
// don't wait for that. Counts since the last call:
typedef struct {
    // The GPU idle with transfers held back (waiting for a flip), and idle
    // with nothing handed to it (waiting for the main thread to end a frame).
    uint64_t flipIdleTicks, mainIdleTicks;
    // Frames with transfers held back at C3D_FrameEnd, and those whose draws
    // were done before the transfers were let through.
    uint32_t framesHeldBack, framesFlipIdle;
    // Transfers let through from a vblank (or a finished queue).
    uint32_t transfersWaited;
    // Transfers let through into the buffer the screen's LCD registers said
    // it was showing: a tear. Never expected; the check reads the hardware,
    // not this file's own state.
    uint32_t shownWrites;
    // Transfers into the shown buffer of a single-buffered screen (the
    // bottom one while it has the debug console): into the same buffer as
    // the screen's last transfer, which is the only one it has. Not a tear
    // the gate can prevent. A tear on a double-buffered screen writes the
    // other buffer than the last transfer did (the one a pending flip is
    // leaving), so it is never counted here.
    uint32_t singleBufferWrites;
    // Held-back transfers dropped because no vblank let them through (the
    // vblank callbacks are off while suspended).
    uint32_t droppedTransfers;
} CtrGpuPaceStats;

// Logs the first few transfers into a shown buffer since the last call: the
// screen, when it was let through, and the registers it was checked against.
void CtrGpu_logShownWrites(void);
void CtrGpu_takePaceStats(CtrGpuPaceStats* out);

// Off, transfers go through at once as citro3d's did, but without the frame
// pacer waiting for the flips first: the tear check's negative control
// (pacestress.txt with "nogate"). On by default.
void CtrGpu_setGateEnabled(bool enabled);

// For hang reports (ctr_watchdog.c): the gate's state and where the GSP event
// thread is in this file's callbacks, read without locks (one of them may be
// what is stuck) and printed without the heap.
void CtrGpu_describeStall(char* out, size_t size);
// The last gate events, oldest first, one a line.
void CtrGpu_describeEvents(char* out, size_t size);

#ifdef CTRPORT_RENDER_TIMING
// The GPU's time by kind of GX command, since the last call.
enum { CTR_GPU_OP_DRAW, CTR_GPU_OP_FILL, CTR_GPU_OP_COPY, CTR_GPU_OP_KINDS };
typedef struct {
    float ms[CTR_GPU_OP_KINDS];
    uint32_t count[CTR_GPU_OP_KINDS];
} CtrGpuOpStats;
void CtrGpu_takeOpStats(CtrGpuOpStats* out);

// A trace of the GPU's work: each GX command's time, as it finishes, from
// CtrGpu_traceStart on. CtrGpu_traceTake (with the GPU idle) stops it and
// hands out the times and the GX commands of the queue run last, in order.
#define CTR_GPU_TRACE_MAX 1024
typedef struct {
    uint8_t kind; // CTR_GPU_OP_*
    uint32_t ticks;
} CtrGpuTraceOp;
void CtrGpu_traceStart(void);
uint32_t CtrGpu_traceTake(CtrGpuTraceOp* ops, gxCmdEntry_s* entries, uint32_t* entryCount);
#endif

// Waits until the GPU has run the draws handed to it; a held-back frame's screen transfers may
// still wait for their vblank (ctr_gpu_queue.c).
void CtrGpu_waitDraws(void);
// Record after the last user was submitted. The CPU spare wait returns and accounts the ticks if it slept.
uint32_t CtrGpu_submittedDrawFence(void);
uint64_t CtrGpu_waitSpareDrawFence(uint32_t due);

typedef enum {
    CTR_GPU_ATLAS_CRISPART, CTR_GPU_ATLAS_SMALLTEXT, CTR_GPU_ATLAS_COUNT
} CtrGpuAtlas;
// Expected waits during teardown between frames, outside gameplay wait accounting.
void CtrGpu_waitAtlasTeardown(CtrGpuAtlas atlas);
#ifdef ENABLE_WAD17
void CtrGpu_waitCrispartTeardown(void);
void CtrGpu_waitSmalltextTeardown(void);
#endif
#if defined(ENABLE_WAD17) && defined(CTRPORT_TARGET_N3DS)
// CtrGpu_completions with the queue on the GPU counted once its draws are done, its screen transfers aside.
uint32_t CtrGpu_drawCompletions(void);
#endif
#ifdef CTRPORT_PRESENTPUB
// presentpub (ctr_presentpub.h; every m0b + drawpath build, CMake's CTRPORT_DRAWPATH): composed Split and Original
// Trackpad use libctru's spare Bottom page. Builds without the draw path compile out these hooks. With it, an
// ordinary frame with no spare generation or hand-back has just the hook tests, no owner call or lock.
// - CTR_PP_DRAWN: CtrDrawpath_present's verdict (the draw path drew this frame whole), main thread.
// - CTR_PP_FRAME_END: C3D_FrameEnd, the gate lock held, before the frame's transfers are admitted: binds the verdict to
//   the GX generation (ctrPpBind).
// - CTR_PP_BOTTOM_READY: dlgblank's first question (CtrBlank_bottomReady), the gate lock held.
// - CTR_PP_VBLANK: the vblank callbacks, the gate lock held: the spare given back once a generation that is not
//   composed (or a borrower) has drained, with or without a bottom transfer of its own.
// - CTR_PP_SAY / CTR_PP_SAY_END: the main thread's lines, after the frame end's lock and at the session's end; the end's
//   call is bare (main() is a frozen loadgame slot), so Say(true) tests ppRan first and returns before its lock.
// - CTR_PP_YIELD: main.c's borrower (the menu, a test's page, the save-failure page), published under the gate lock;
//   the menu's own placement lends first (ctr_frame_pacer.h's CTR_PP_LEND).
// - CTR_PP_HANDOFF: the renderer's Split exit (bsLeave8): its reconfiguration may set the bottom's buffering next.
// - CTR_PP_RECONFIGURE: the renderer's Off clear (its configureScreens branches, the GPU idle): the spare given back,
//   the last composed bottom shown, before both pages are cleared and the bottom made single.
// - CTR_PP_LIFECYCLE: HOME and sleep (the pacer's APT hook): drained and given back before the renderer's restore.
// - CTR_PP_SWAP_BOTTOM: the queue's finish swap of the bottom (onQueueFinishFlips, the gate lock held): with
//   CtrGpu_ppPublish set (only inside CtrGpu_presentpubBottomReady) the bottom's swap was asked with the top's, as its
//   transfer started (ctr_frame_pacer.h's CTR_PP_DEST), so it is not asked again (CtrGpu_presentpubPublished).
extern volatile uint8_t CtrGpu_ppDrawn, CtrGpu_ppLive, CtrGpu_ppLent, CtrGpu_ppSay, CtrGpu_ppOff, CtrGpu_ppRan, CtrGpu_ppPublish;
void CtrGpu_presentpubFrameEnd(bool transfers);
int CtrGpu_presentpubBottomReady(void);
bool CtrGpu_presentpubHint(uint32_t front);
void CtrGpu_presentpubSettle(void);
void CtrGpu_presentpubSay(bool end);
void CtrGpu_presentpubYield(bool yield);
void CtrGpu_presentpubHandoff(void);
void CtrGpu_presentpubLifecycle(void);
void CtrGpu_presentpubRetire(void);
bool CtrGpu_presentpubIni(const char* line);
void CtrGpu_presentpubPublished(void);
// Main thread: a rendered Trackpad target, not yet a transfer. C3D_FrameEnd consumes the mark.
extern const C3D_RenderTarget* CtrGpu_trackpadTarget;
extern uint8_t CtrGpu_ppConsoleReturn;
int CtrGpu_presentpubConsoleReturn(void);
enum { CTR_PP_SPLIT_KIND = 1, CTR_PP_TRACKPAD_KIND = 2 };
#define CTR_PP_TRACKPAD(target) do { if ((target) != nullptr) CtrGpu_trackpadTarget = (target); } while (0)
#define CTR_PP_SWAP_BOTTOM() do { if (CtrGpu_ppPublish == 0) gfxScreenSwapBuffers(GFX_BOTTOM, false); else CtrGpu_presentpubPublished(); } while (0)
#define CTR_PP_DRAWN() (CtrGpu_ppDrawn = CtrGpu_ppOff ? 0 : CTR_PP_SPLIT_KIND)
#define CTR_PP_FRAME_END(transfers) do { if ((CtrGpu_ppDrawn | CtrGpu_ppLive) != 0) CtrGpu_presentpubFrameEnd(transfers); } while (0)
#define CTR_PP_BOTTOM_READY() do { if (CtrGpu_ppLive != 0) { int pp_ = CtrGpu_presentpubBottomReady(); if (pp_ >= 0) return pp_ != 0; } } while (0)
#define CTR_PP_HINT_READY(front) (CtrGpu_ppLive != 0 && CtrGpu_presentpubHint(front))
#define CTR_PP_VBLANK() do { if (CtrGpu_ppLive != 0) CtrGpu_presentpubSettle(); } while (0)
#define CTR_PP_SAY() do { if (CtrGpu_ppSay != 0) CtrGpu_presentpubSay(false); } while (0)
#define CTR_PP_SAY_END() CtrGpu_presentpubSay(true)
#define CTR_PP_YIELD(yield) do { if (CtrGpu_ppLive == 0) CtrGpu_ppLent = (uint8_t) (yield); else if ((uint8_t) (yield) != CtrGpu_ppLent) CtrGpu_presentpubYield(yield); } while (0)
#define CTR_PP_HANDOFF(on) do { if (!(on) && CtrGpu_ppLive != 0) CtrGpu_presentpubHandoff(); } while (0)
#define CTR_PP_RECONFIGURE() do { if (CtrGpu_ppLive != 0) CtrGpu_presentpubRetire(); } while (0)
#define CTR_PP_LIFECYCLE() do { if (CtrGpu_ppLive != 0) CtrGpu_presentpubLifecycle(); } while (0)
#else
#define CTR_PP_DRAWN() ((void) 0)
#define CTR_PP_FRAME_END(transfers) ((void) 0)
#define CTR_PP_BOTTOM_READY() ((void) 0)
#define CTR_PP_HINT_READY(front) false
#define CTR_PP_VBLANK() ((void) 0)
#define CTR_PP_SAY() ((void) 0)
#define CTR_PP_SAY_END() ((void) 0)
#define CTR_PP_YIELD(yield) ((void) 0)
#define CTR_PP_HANDOFF(on) ((void) 0)
#define CTR_PP_RECONFIGURE() ((void) 0)
#define CTR_PP_LIFECYCLE() ((void) 0)
#define CTR_PP_SWAP_BOTTOM() gfxScreenSwapBuffers(GFX_BOTTOM, false)
#endif

// The Bottom's screenshot owner. A capture runs outside frames, after the frame it
// shows (CtrRenderer_beginFrame's, before its frame begins), while that frame's Bottom flip may still be held, so the
// Bottom's shown page can be the frame before. It copies the Bottom's render target instead only when that target owns
// the frame's Bottom picture: C3D_FrameEnd records a Bottom queued for transfer (CtrGpu_shotBottomSent), and the
// recording thread cancels it if an idle/vertex wait drops the held Bottom transfer. An end without a Bottom transfer
// (held tap, discarded pass, split or behind end, no Bottom drawn) records nothing. Every frame begin forgets the
// record, so it can only describe the last frame. Deleting the recorded target forgets it too, so a target at a reused
// address is never taken for it. A screen target's colour buffer is written only by draws and clears inside frames, so
// a target still recorded, still owning the same buffer, holds that frame's picture.
void CtrGpu_shotBottomForget(const C3D_RenderTarget* target); // NULL: whatever is recorded
void CtrGpu_shotBottomSent(const C3D_RenderTarget* target);
// NULL: the last frame end transferred `target` to the Bottom and the GPU has finished; the flip need not have landed.
// `target` must still own the same colour buffer, size and format. Otherwise returns the reason for a page read.
const char* CtrGpu_shotBottomUnowned(const C3D_RenderTarget* target);

#endif
