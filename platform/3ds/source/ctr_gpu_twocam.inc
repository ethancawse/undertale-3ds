// ===[ K: the frame's lists so far to the GPU in mid-frame (a CTRPORT_TWOCAM build only) ]===
// Included at ctr_gpu_queue.c's end under #ifdef CTRPORT_TWOCAM, so nothing above it moves. Every function here is new
// late text in its own post-camera area, .text_kick (late_reserve.ld's .late.text.kick, after the camera's fixed end),
// its strings .rodata_kick, its statics the camera's .bss_twocam, its state heap.
//
// asrholds' lever K (lab ee613bb, o2ds rows: Asriel's fight 270 holds to 147): after the two-camera strip run that
// draws Asriel's rainbow, the renderer ends a command list (CtrDrawpath_twocamKick) and the frame's GX entries so far
// go to the GPU, which draws them while the CPU makes the rest of the frame. The lab changed seven functions above in
// place (startQueue, CtrGpu_waitIdle, CtrGpu_busy, CtrGpu_frameEndBehind, finishFrame, C3D_FrameEnd, CtrGpu_waitDraws).
// This form changes none of them: the hand-over is a run of this file's own kind, so the fence above covers it as it is.
// - The entries are copied to a view queue, and the view is run as startQueue runs a frame (frameBusy, doneEvent,
//   queueRuns); with a frame still on the GPU it waits as a frame handed over behind it does (pendingQueue), and that
//   frame's finishFrame starts it. Its finish (gpuTcFinished) moves the frame's queue past the entries, so the frame's
//   end runs only what came after, and ends the run as finishFrame does, without a completion: the frame's own run is
//   the one that counts. Completions then reach a due counted with the view on the GPU a frame later, never sooner.
// - So whatever waits for the GPU waits for the view: CtrGpu_waitIdle (C3D_FrameEnd's wait, the command ring's wrap,
//   the vertex ring), CtrGpu_waitDraws (drawsDone stays false), CtrGpu_busy and CtrGpu_completionDue (frees are held
//   to the frame's own completion), CtrGpu_frameEndBehind (a frame ends behind it), presentpub's lend.
// - A frame ended behind the view (CtrGpu_frameEndBehind while it runs: the lab refused that) is started by the view's
//   finish and counted by name ("ended behind the view"), so a row says whether the shipped form ever differs there.
// - The recording's epoch moves at the hand-over: a copy queued before it is not one CtrGpu_cancelCopy takes back.
// - The whole linear heap is flushed first, as at the frame's end (GSPGPU_FlushDataCache, the recipe K's rows ran);
//   a failed flush refuses (FLUSH) before anything is handed over. Builds whose flush recipe is another (listflush,
//   flushcut: their heap flush is no flush, each list asks GSP for its own range) are refused here at compile time
//   until K is proven with them.
// - The view's GPU time is the frame's: added to frameGpuTicks once the frame's own run is on (gpuTcCarry stands in
//   for the frame's queue's callback until that run's first finish, and puts it back on every way out), so [pace]'s
//   gpu and C3D_GetDrawingTime are the frame's whole, as in the lab. The fps box's hooks are put back as its watch
//   wants them each time the callback is (gpuTcPutBack).
// One hand-over a C3D frame (cpuTime's start marks the frame), none while one is out. Every ask's outcome is counted by
// name in a 128-frame bucket of the game's frame (CtrGpu_twocamKickCount), and CtrGpu_twocamKickReport logs them.
// Measurement builds only (CTR_TC_MEASURE: twocam with drawbasepmu, never a ship build): the bucket's command-ring
// high-water and linear-heap low-water (CtrGpu_twocamMargins, with compose_twocam_ksample = 1, each camera frame), and
// the command ring's cliffs in every frame, K on or off (the wraps and early runs, gpuTcCliffs). And the lab
// (measurement builds): what K costs the main thread, and a narrow flush behind compose_twocam_kflush (the block above
// CtrGpu_twocamKickCheck).
#include "ctr_gpu_twocam.h"
// K's statics follow every camera static (late_reserve.ld's .bss_kick, the kick area's): none of them moves.
#if defined(__arm__) // (an ELF section; the host tests' compilers are not ARM)
#define GPU_TC_BSS __attribute__((section(".bss_kick,\"aw\",%nobits @")))
#else
#define GPU_TC_BSS
#endif
#if defined(CTRPORT_LISTFLUSH) || defined(CTRPORT_FLUSHCUT)
#error "K's hand-over flushes the whole linear heap (GSPGPU_FlushDataCache), the recipe its rows ran; with listflush or flushcut the recipe is another: prove K with it before composing them"
#endif
// pendingQueue by its assembler name, not as the file's static. ARM's section anchors place a .bss static where the
// first function emitted uses it; K's functions come out early, so a direct use moved pendingQueue (and every release
// static after it in this object's .bss). The same object, reached through its symbol's address.
extern gxCmdQueue_s* volatile gpuTcPendingQueue __asm__("pendingQueue");
#define pendingQueue gpuTcPendingQueue

#define GPU_TC_CODE __attribute__((noinline, section(".text_kick")))
#define GPU_TC_RO __attribute__((section(".rodata_kick")))
#define GPU_TC_BUCKETS 64u
#define GPU_TC_TIGHT_TICKS ((uint64_t) CPU_TICKS_PER_MSEC / 2u) // a frame run begun within 0.5 ms of the view's finish
#ifdef CTR_TC_MEASURE
// The lab's costs on the main thread: K's whole call (CtrDrawpath_twocamKick, timed by the
// adapter), the whole-heap flush, the gate lock's wait, the view's submission (startQueue: libctru's queue run, an IPC
// to GSP), and the waits for the GPU after a hand-over in its frame (CtrGpu_waitIdle from other objects).
enum { GPU_TC_CALL, GPU_TC_FLUSH, GPU_TC_LOCK, GPU_TC_SUBMIT, GPU_TC_WAIT, GPU_TC_COSTS };
typedef struct {
    uint64_t ticks;
    uint32_t n, max;
} GpuTcCost;
#endif

typedef struct {
    uint32_t asked, unasked, kicks, deferred, refused[CTR_GPU_TC_WHYS];
    uint32_t entries, bytes;             // GX entries and command-list bytes handed over
    uint64_t gpuTicks;                   // the views' GPU time, start to finish
    uint32_t gpuMax;
    uint64_t gapTicks;                   // the view's finish to its frame's run (the frame's end) starting
    uint32_t gaps, tight, carried, lost; // of the views: their time added to the frame's GPU time, or not
    uint32_t behind, stale;              // frames ended behind the view; carries never taken (put back at the next ask)
#ifdef CTR_TC_MEASURE
    uint32_t samples, ringMax, linMin;   // camera frames sampled: the last frame's end word in the command ring, linear bytes free
    GpuTcCost cost[GPU_TC_COSTS];        // the lab's (a): the main thread's time in K
    uint32_t narrow, wideOther, wideTarget; // the lab's (b): handed over with GSP's list flushes; the whole heap, and why
    uint32_t vramFill, vramDisplay, vramCopy; // (b): VRAM-only fills, display transfers, texture copies in narrow ones
    uint32_t linearKind[4];              // (b): the entries that sent a hand-over whole, by kind (fill, display, copy, other)
#endif
} GpuTcBucket;

typedef struct {
    gxCmdQueue_s view;
    gxCmdEntry_s entries[CTR_GPU_QUEUE_ENTRIES];
    gxCmdQueue_s* recording;             // the frame's queue whose first entries the view runs
    gxCmdQueue_s* chained;               // the queue gpuTcCarry stands in on (only ever this one), and its own callback
    void (*saved)(gxCmdQueue_s*);
    uint64_t carry, finished, frameKey;
    u32 submittedEnd;
    u32 carryRuns;                       // queueRuns at the view's finish: the carry is the next run's only (the frame's)
    volatile bool out;                   // handed over, not finished
#ifdef CTR_TC_MEASURE
    bool callOpen;                       // handed over, K's call not yet timed (CtrGpu_twocamKickCall)
#endif
    GpuTcBucket* at;                     // the hand-over's bucket
    GpuTcBucket b[GPU_TC_BUCKETS];
    GpuTcBucket shown[GPU_TC_BUCKETS];   // the report's copy (logged outside the lock)
} GpuTc;
static GpuTc* gpuTc GPU_TC_BSS;
static uint32_t gpuTcNoState GPU_TC_BSS; // asks refused for memory with no state to count them in (the report says so)
uint8_t CtrGpu_twocamKickPhase GPU_TC_BSS; // where CtrDrawpath_twocamKick is (CTR_GPU_TC_PHASE_*): the cliffs file by it

static GPU_TC_CODE GpuTc* gpuTcState(void) {
    if (gpuTc == nullptr) gpuTc = (GpuTc*) calloc(1, sizeof(GpuTc));
    return gpuTc;
}

static void gpuTcCarry(gxCmdQueue_s* queue);

// With gateLock held: the frame's queue's own callback back from gpuTcCarry, and the fps box's hooks as its watch
// wants them (fpsQueueHooks leaves a queue alone while gpuTcCarry stands in on it). Every way out goes through here.
static GPU_TC_CODE void gpuTcPutBack(GpuTc* k) {
    gxCmdQueue_s* q = k->chained;
    if (q != nullptr && q->callback == gpuTcCarry) q->callback = k->saved;
    k->chained = nullptr;
    k->carry = 0;
#if defined(ENABLE_WAD16) && defined(__3DS__)
    FpsWatch* watch = (FpsWatch*) CtrFpsbox_watch();
    if (watch != NULL) fpsQueueHooks(watch, watch->active);
#endif
}

// The frame's queue's callback, standing in from its view's finish to the first finish of the frame's own run: the
// view's GPU time into the frame's when that run is the one finishing, then the queue's own callback (put back first,
// as the fps box's watch wants it now).
static GPU_TC_CODE void gpuTcCarry(gxCmdQueue_s* queue) {
    LightLock_Lock(&gateLock);
    GpuTc* k = gpuTc;
    if (frameBusy && runQueueNow == queue && queueRuns == k->carryRuns + 1u) { // the frame's run, the first after the view
        frameGpuTicks += k->carry;
        k->at->carried++;
        uint64_t gap = runStart > k->finished ? runStart - k->finished : 0;
        k->at->gapTicks += gap;
        k->at->gaps++;
        if (GPU_TC_TIGHT_TICKS > gap) k->at->tight++;
    } else {
        k->at->lost++;
    }
    gpuTcPutBack(k);
    void (*own)(gxCmdQueue_s*) = queue->callback;
    LightLock_Unlock(&gateLock);
    own(queue);
}

// The view's finish (GSP's thread): the frame's queue past the entries it ran; a frame ended behind it started; or the
// run ended as finishFrame ends one, without a completion, and the frame's queue's callback stood in for.
static GPU_TC_CODE void gpuTcFinished(gxCmdQueue_s* view) {
    LightLock_Lock(&gateLock);
    GpuTc* k = gpuTc;
    if (k == nullptr || view != &k->view || runQueueNow != view || !k->out) {
        LightLock_Unlock(&gateLock);
        return;
    }
    uint64_t now = svcGetSystemTick();
    uint64_t ticks = frameGpuTicks + (now - segmentStart);
    GpuTcBucket* b = k->at;
    b->gpuTicks += ticks;
    if (ticks > b->gpuMax) b->gpuMax = (uint32_t) ticks;
    gxCmdQueue_s* rec = k->recording;
    rec->curEntry = rec->lastEntry = (u16) k->submittedEnd;
    k->out = false;
    k->finished = now;
    gxCmdQueue_s* next = pendingQueue;
    if (next != nullptr) {
        __atomic_store_n(&pendingQueue, nullptr, __ATOMIC_RELEASE);
        bool any = next->lastEntry < next->numEntries;
        startQueue(next, RUN_NO_SCREENS);
        if (next == rec) {
            frameGpuTicks += ticks;
            b->behind++;
            b->carried++;
            b->gaps++;
            b->tight++;
        } else {
            b->lost++;
        }
        if (any) {
            LightLock_Unlock(&gateLock);
            return;
        }
    } else {
        gpuTcPutBack(k);
        k->carry = ticks;
        k->chained = rec;
        k->saved = rec->callback;
        k->carryRuns = queueRuns; // (a later run of this queue, after an empty suffix ran none: not the frame's, lost)
        rec->callback = gpuTcCarry;
    }
    idleStart = now;
    frameBusy = false;
    LightEvent_Signal(&doneEvent);
    LightLock_Unlock(&gateLock);
}

#ifdef CTR_TC_MEASURE
// ===[ The lab (measurement builds only, never a ship build) ]===
// The stall rows found the core halted for 0.41 ms of each hand-over frame's Draw (Draw's wall ticks against the
// PMU's cycle counter, which stops while the core is halted: the main thread blocked, nothing else to run).
// (a) What K costs the main thread, each hand-over into its bucket (GpuTcCost), and the waits for the GPU in other
//     frames (gpuTcOtherWaits): which call holds that time.
// (b) compose_twocam_kflush = 1, the narrow flush: no whole-heap flush at the hand-over; GSP flushes each list handed
//     over by its own range as it takes it (the entry's last word, libctru's GX_CMDLIST_FLUSH: what listflush ships
//     for every list). The lists' words are in those ranges (the side stream is spliced into them). Everything else
//     the lists read that the CPU writes is flushed by its writer (tools/analysis/test_gpu_cache_writers.py: the
//     vertices by flushVertexCache before K's split, a tile as it is installed). What the entries write can carry a
//     dirty line an earlier owner left only if it is linear: a fill or transfer whose buffers are all in VRAM is not
//     exposed (listflush leaves those unflushed too) and keeps the narrow path, counted by kind; one touching linear
//     memory, or any other GX command, takes the whole heap. So does a linear render target the last whole-heap flush
//     at a hand-over did not see (citro3d's target list, walked: a colour buffer outside VRAM, a target and buffer
//     pair not among those seen). Each fallback is counted by name, and the targets then are the seen ones. The
//     frame's end flushes the whole heap as before.
#define GPU_TC_SEEN 8u // (more linear targets than this: those past it read as new, and every hand-over goes whole)
static uint8_t gpuTcNarrow;
static uint32_t gpuTcSeenCount;
static struct { const C3D_RenderTarget* target; const void* buf; } gpuTcSeen[GPU_TC_SEEN];
static GpuTcCost gpuTcOtherWaits;
static const char gpuTcFlushLine[] GPU_TC_RO = "m0btc-kick: compose_twocam_kflush = %d: %s; the hand-over's flush is %s\n";

static GPU_TC_CODE void gpuTcCostAdd(GpuTcCost* c, uint64_t ticks) {
    c->ticks += ticks;
    c->n++;
    if (ticks > c->max) c->max = ticks > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t) ticks;
}

// The ini line (diag/ctr_m0b.inc): 0 the whole heap (as K ships), 1 narrow; any other value refused, and said.
GPU_TC_CODE void CtrGpu_twocamKickFlush(int p) {
    bool known = p == 0 || p == 1;
    if (known) gpuTcNarrow = (uint8_t) p;
    logInfo(gpuTcFlushLine, p, known ? "taken" : "UNEXPECTED, refused", gpuTcNarrow != 0 ? "narrow (GSP flushes each list by range)" : "the whole heap");
}

static GPU_TC_CODE bool gpuTcLinear(const C3D_RenderTarget* t) {
    u32 at = (u32) t->frameBuf.colorBuf;
    return t->frameBuf.colorBuf != nullptr && (at < OS_VRAM_VADDR || at >= OS_VRAM_VADDR + OS_VRAM_SIZE);
}

// Whether a linear target exists that the last whole-heap flush at a hand-over did not see.
static GPU_TC_CODE bool gpuTcTargetNew(void) {
    for (const C3D_RenderTarget* t = firstTarget; t != nullptr; t = t->next) {
        if (!gpuTcLinear(t)) continue;
        bool seen = false;
        for (uint32_t i = 0; gpuTcSeenCount > i && !seen; i++) seen = gpuTcSeen[i].target == t && gpuTcSeen[i].buf == t->frameBuf.colorBuf;
        if (!seen) return true;
    }
    return false;
}

static GPU_TC_CODE bool gpuTcVram(u32 at) {
    return at >= OS_VRAM_VADDR && at < OS_VRAM_VADDR + OS_VRAM_SIZE;
}

// A GX entry other than a list: 2 a fill, 3 a display transfer, 4 a texture copy whose buffers are all in VRAM
// (libctru's words: a fill's buffers [data[1], data[3]) and [data[4], data[6]), a start of 0 unused; a transfer's
// input data[1] and output data[2], by their starts); 0 anything else (linear memory touched, another command).
static GPU_TC_CODE u32 gpuTcVramKind(const gxCmdEntry_s* e) {
    u32 id = e->data[0] & 0xFFu;
    if (id == 0x02u) {
        bool a = e->data[1] == 0u || (gpuTcVram(e->data[1]) && gpuTcVram(e->data[3] - 1u));
        bool c = e->data[4] == 0u || (gpuTcVram(e->data[4]) && gpuTcVram(e->data[6] - 1u));
        return a && c ? id : 0u;
    }
    if (id == 0x03u || id == 0x04u) return gpuTcVram(e->data[1]) && gpuTcVram(e->data[2]) ? id : 0u;
    return 0u;
}

// Whether the hand-over of e[0..count) may go without the whole-heap flush, and its VRAM-only entries counted by
// kind; when it may not, why (counted), and the linear targets now are the seen ones (the whole flush covers them).
static GPU_TC_CODE bool gpuTcNarrowOk(GpuTcBucket* b, const gxCmdEntry_s* e, u32 count) {
    if (gpuTcNarrow == 0) return false;
    bool other = false;
    uint32_t kinds[3] = {0u, 0u, 0u}, linear[4] = {0u, 0u, 0u, 0u};
    for (u32 i = 0; count > i; i++) {
        u32 id = e[i].data[0] & 0xFFu;
        if (id == 0x01u) continue; // (GSP's 0x01: a command list)
        u32 kind = gpuTcVramKind(&e[i]);
        if (kind != 0u) kinds[kind - 2u]++;
        else other = true, linear[id >= 0x02u && id <= 0x04u ? id - 2u : 3u]++;
    }
    bool target = gpuTcTargetNew();
    if (!other && !target) {
        b->vramFill += kinds[0], b->vramDisplay += kinds[1], b->vramCopy += kinds[2];
        return true;
    }
    gpuTcSeenCount = 0;
    for (const C3D_RenderTarget* t = firstTarget; t != nullptr && GPU_TC_SEEN > gpuTcSeenCount; t = t->next)
        if (gpuTcLinear(t)) gpuTcSeen[gpuTcSeenCount].target = t, gpuTcSeen[gpuTcSeenCount++].buf = t->frameBuf.colorBuf;
    if (other) {
        b->wideOther++;
        for (uint32_t w = 0; 4 > w; w++) b->linearKind[w] += linear[w];
    }
    else b->wideTarget++;
    return false;
}

// (a)'s call: K's whole call on the main thread (the adapter times CtrDrawpath_twocamKick), for a hand-over only.
GPU_TC_CODE void CtrGpu_twocamKickCall(uint32_t frame, uint64_t ticks) {
    GpuTc* k = gpuTc;
    (void) frame;
    if (k == nullptr || !k->callOpen) return;
    k->callOpen = false;
    gpuTcCostAdd(&k->at->cost[GPU_TC_CALL], ticks);
}

// (a)'s waits: a wait for a GPU busy at the call, from another object (C3D_FrameEnd's own is not one: CMake's --wrap),
// into the hand-over's bucket in the hand-over's frame after it; any other into the other frames' sum.
void __real_CtrGpu_waitIdle(void);
void __wrap_CtrGpu_waitIdle(void);
GPU_TC_CODE void __wrap_CtrGpu_waitIdle(void) {
    bool busy = frameBusy;
    uint64_t t = svcGetSystemTick();
    __real_CtrGpu_waitIdle();
    if (!busy) return;
    t = svcGetSystemTick() - t;
    GpuTc* k = gpuTc;
    bool after = k != nullptr && k->at != nullptr && k->frameKey == cpuTime.reference;
    gpuTcCostAdd(after ? &k->at->cost[GPU_TC_WAIT] : &gpuTcOtherWaits, t);
}

#endif

// The refusal a hand-over now would meet, asked before the renderer ends a list for it (0: none).
GPU_TC_CODE uint32_t CtrGpu_twocamKickCheck(void) {
    GpuTc* k = gpuTcState();
    if (k == nullptr) return CTR_GPU_TC_MEMORY;
    if (!inFrame) return CTR_GPU_TC_NOT_IN_FRAME;
    if (k->frameKey == cpuTime.reference) return CTR_GPU_TC_AGAIN;
    if (k->out) return CTR_GPU_TC_OUT;
    if (pendingQueue != nullptr) return CTR_GPU_TC_BEHIND;
    return 0;
}

// After a C3D_FrameSplit: the frame's entries so far to the GPU, now or behind the frame on it. 0, or the refusal.
GPU_TC_CODE uint32_t CtrGpu_twocamKick(uint32_t frame) {
    extern u32 __ctru_linear_heap;
    extern u32 __ctru_linear_heap_size;
    uint32_t why = CtrGpu_twocamKickCheck();
    if (why != 0) return why;
    GpuTc* k = gpuTc;
    gxCmdQueue_s* queue = boundQueue();
    u32 first = queue != nullptr ? queue->curEntry : 0u;
    u32 count = queue != nullptr ? (u32) queue->numEntries - first : 0u;
    if (queue == nullptr || first >= queue->numEntries || count > CTR_GPU_QUEUE_ENTRIES || queue->lastEntry != first)
        return CTR_GPU_TC_EMPTY;
#ifdef CTR_TC_MEASURE
    GpuTcBucket* at = &k->b[(frame >> 7) & (GPU_TC_BUCKETS - 1u)];
    bool narrow = gpuTcNarrowOk(at, queue->entries + first, count);
    uint64_t t0 = svcGetSystemTick();
#else
    const bool narrow = false;
#endif
    Result flushed = narrow ? 0 : GSPGPU_FlushDataCache((void*) __ctru_linear_heap, __ctru_linear_heap_size);
#ifdef CTR_TC_MEASURE
    uint64_t t1 = svcGetSystemTick();
    if (!narrow) gpuTcCostAdd(&at->cost[GPU_TC_FLUSH], t1 - t0);
#endif
    if (R_FAILED(flushed)) return CTR_GPU_TC_FLUSH; // (a line the GPU reads may still be dirty: nothing handed over)
    LightLock_Lock(&gateLock); // (pendingQueue is set only on this thread: the check above still holds)
#ifdef CTR_TC_MEASURE
    gpuTcCostAdd(&at->cost[GPU_TC_LOCK], svcGetSystemTick() - t1);
#endif
    GpuTcBucket* b = &k->b[(frame >> 7) & (GPU_TC_BUCKETS - 1u)];
    if (k->chained != nullptr) { // the last view's frame ran no finish (nothing after the view): its carry is dropped
        b->stale++;
        gpuTcPutBack(k);
    }
    memcpy(k->entries, queue->entries + first, count * sizeof(gxCmdEntry_s));
    for (u32 i = 0; count > i; i++) {
        if ((k->entries[i].data[0] & 0xFFu) == 0x01u) b->bytes += k->entries[i].data[2]; // GX_ProcessCommandList's size
    }
#ifdef CTR_TC_MEASURE
    if (narrow) { // GSP flushes each list's [data[1], data[1] + data[2]) as it takes it (a fill's last word is its own)
        for (u32 i = 0; count > i; i++)
            if ((k->entries[i].data[0] & 0xFFu) == 0x01u) k->entries[i].data[7] = 1u;
        b->narrow++;
    }
    k->callOpen = true;
#endif
    b->entries += count;
    b->kicks++;
    k->view.entries = k->entries;
    k->view.maxEntries = CTR_GPU_QUEUE_ENTRIES;
    k->view.numEntries = (u16) count;
    k->view.curEntry = k->view.lastEntry = 0;
    k->view.callback = gpuTcFinished;
    k->view.user = nullptr;
    k->recording = queue;
    k->submittedEnd = queue->numEntries;
    k->at = b;
    k->frameKey = cpuTime.reference;
    k->out = true;
    queueRuns++; recordEpoch++; // (a copy queued before this is no longer one CtrGpu_cancelCopy may take back)
#ifdef CTRPORT_DRAWBASE_PMU
    drawBaseViewQueue = &k->view;
    drawBaseViewFrame = DrawBase_gpuFrame();
#endif
    if (frameBusy) {
        __atomic_store_n(&pendingQueue, &k->view, __ATOMIC_RELEASE); // finishFrame starts it
        b->deferred++;
    } else {
#ifdef CTR_TC_MEASURE
        uint64_t t = svcGetSystemTick();
        startQueue(&k->view, RUN_NO_SCREENS);
        gpuTcCostAdd(&b->cost[GPU_TC_SUBMIT], svcGetSystemTick() - t);
#else
        startQueue(&k->view, RUN_NO_SCREENS);
#endif
    }
    LightLock_Unlock(&gateLock);
    return 0;
}

// One ask's outcome (0: handed over; CTR_GPU_TC_UNASKED: a run that asks for none), in its 128-frame bucket.
GPU_TC_CODE void CtrGpu_twocamKickCount(uint32_t frame, uint32_t why) {
    GpuTc* k = gpuTcState();
    if (k == nullptr) { // (no state, and none now: counted without allocating, the report's own line)
        if (why != CTR_GPU_TC_UNASKED) gpuTcNoState++;
        return;
    }
    GpuTcBucket* b = &k->b[(frame >> 7) & (GPU_TC_BUCKETS - 1u)];
    if (why == CTR_GPU_TC_UNASKED) {
        b->unasked++;
        return;
    }
    b->asked++;
    if (why != 0) b->refused[why < CTR_GPU_TC_WHYS ? why : CTR_GPU_TC_MEMORY]++;
}

#ifdef CTR_TC_MEASURE
// A camera frame's margins (compose_twocam_ksample, K on or off): the last frame's end word in the command ring
// (ringEnd) and the linear heap's free bytes, the bucket's high-water and low-water.
GPU_TC_CODE void CtrGpu_twocamMargins(uint32_t frame) {
    GpuTc* k = gpuTcState();
    if (k == nullptr) return;
    GpuTcBucket* b = &k->b[(frame >> 7) & (GPU_TC_BUCKETS - 1u)];
    uint32_t ring = ringEnd, lin = (uint32_t) linearSpaceFree();
    if (b->samples == 0 || b->linMin > lin) b->linMin = lin;
    if (ring > b->ringMax) b->ringMax = ring;
    b->samples++;
}

// The command ring's cliffs, counted in every frame, K on or off, since the last report: the renderer's
// makeCommandRoom past 8,192 words from the buffer's end (ctr_renderer.c's CMDBUF_RESERVE_WORDS) either wraps to the
// ring's start (CtrGpu_wrapCommandBuffer, which first waits for the GPU to be idle; ctr_asrsplit_room.inc wraps too) or
// runs the frame so far (endFrameEarly, whose split CtrGpu_splitFrame(true) marks it). An early run with the command
// buffer that near its end is the command room's; any other (the vertex ring's, a suspended frame's) is counted apart.
// Both are wrapped at the link in measurement builds only (CMakeLists.txt, CTR_TC_MEASURE). Each is also filed by
// where K's call is: drawing the run's batch (the renderer's own, before K asks
// anything: K then hands nothing over, MADE_ROOM), or inside K's ask, which its construction rules out (0 expected).
static struct {
    uint32_t wraps, earlyRoom, earlyOther;
    uint32_t wrapsAt[3], earlyAt[3]; // by CtrGpu_twocamKickPhase (both early kinds)
} gpuTcCliffs;
void __real_CtrGpu_wrapCommandBuffer(void);
void __wrap_CtrGpu_wrapCommandBuffer(void);
GPU_TC_CODE void __wrap_CtrGpu_wrapCommandBuffer(void) {
    gpuTcCliffs.wraps++;
    gpuTcCliffs.wrapsAt[CtrGpu_twocamKickPhase > CTR_GPU_TC_PHASE_ASK ? CTR_GPU_TC_PHASE_ASK : CtrGpu_twocamKickPhase]++;
    __real_CtrGpu_wrapCommandBuffer();
}
void __real_CtrGpu_splitFrame(bool on);
void __wrap_CtrGpu_splitFrame(bool on);
GPU_TC_CODE void __wrap_CtrGpu_splitFrame(bool on) {
    if (on) {
        if (gpuCmdBufOffset + 8192u > gpuCmdBufSize) gpuTcCliffs.earlyRoom++;
        else gpuTcCliffs.earlyOther++;
        gpuTcCliffs.earlyAt[CtrGpu_twocamKickPhase > CTR_GPU_TC_PHASE_ASK ? CTR_GPU_TC_PHASE_ASK : CtrGpu_twocamKickPhase]++;
    }
    __real_CtrGpu_splitFrame(on);
}

static const char gpuTcMarginLine[] GPU_TC_RO =
    "m0btc-kick: frames %u-%u: margins over %u camera frames: command ring end word max %u, linear free min %u B; the max in "
    "frames %u-%u, the min in %u-%u\n";
static const char gpuTcCliffLine[] GPU_TC_RO =
    "m0btc-kick: command ring cliffs: %u wraps to the start, %u frames run so far at the command room, %u other early "
    "runs (ring %u words, the room's point %u); K's call: %u wraps and %u early runs drawing the run's batch, %u and %u "
    "in its ask (0 expected)\n";
#endif

// The report: a bucket a line (48 lines of about 600 B over Asriel's fight, 27.5 kB)
// would overflow the log link's ring (ctr_log.c's LINK_RING_SIZE, 32 kB) with the rest of the fight's end, and lose
// buckets. Instead: the sum over the run, in the bucket line's own form (frames A-B its first bucket's start to its
// last one's end, so a reader that sums those lines reads the same totals); the map, every bucket's handed over/asked,
// refusals (r), misses (m) and the views' GPU mean in ms, 16 buckets a line; and on their own lines only the buckets
// with a refusal or a miss (a view's time not carried, a carry dropped, a frame ended behind the view), the first
// GPU_TC_ODD_LINES of them, the rest counted (the sum and the map have them). test_twocam_kick holds a full fight to
// 4 kB and the worst any report can print to 6 kB.
#define GPU_TC_ODD_LINES 2u
#define GPU_TC_MAP_PER_LINE 16u
static const char gpuTcLine[] GPU_TC_RO =
    "m0btc-kick: %sframes %u-%u: runs asked %u (not asked %u: under 16 strips or alpha 0), handed over %u (%u begun by the "
    "frame before's finish); refused: %u surface, %u not in a frame, %u again, %u out (one on the GPU), %u behind, %u "
    "empty, %u side stream lost, %u memory, %u no room (%u at the split), %u held, %u made room, "
    "%u GX full, %u flush failed; GX entries %.1f, list "
    "bytes %.0f; their GPU time mean %.3f ms, max %.3f ms, carried into the frame's %u, not %u; frames ended behind the "
    "view %u; carries dropped %u; the frame's run began %.3f ms after the view's finish (mean), within 0.5 ms %u times\n";
static const char gpuTcSumHead[] GPU_TC_RO = "";
static const char gpuTcOddHead[] GPU_TC_RO = "bucket ";
static const char gpuTcMapLine[] GPU_TC_RO =
    "m0btc-kick: by 128 frames from frame %u (handed over/asked, r refusals, m misses, :their GPU ms mean):%s\n";
static const char gpuTcMapItem[] GPU_TC_RO = " %u/%u";
static const char gpuTcMapRefused[] GPU_TC_RO = "r%u";
static const char gpuTcMapMissed[] GPU_TC_RO = "m%u";
static const char gpuTcMapGpu[] GPU_TC_RO = ":%.1f";
static const char gpuTcMoreLine[] GPU_TC_RO =
    "m0btc-kick: %u more buckets with a refusal or a miss (in the sum and the map)\n";
static const char gpuTcNoStateLine[] GPU_TC_RO =
    "m0btc-kick: %u asks refused for memory with no state to count them in (K's state is %u B)\n";
static const char gpuTcFlightLine[] GPU_TC_RO =
    "m0btc-kick: %u hand-over in flight at this report (the view on the GPU, or its time not yet carried): its outcome is "
    "in the next report's buckets\n";

static GPU_TC_CODE uint32_t gpuTcRefused(const GpuTcBucket* c) {
    uint32_t n = 0;
    for (uint32_t w = 0; CTR_GPU_TC_WHYS > w; w++) n += c->refused[w];
    return n;
}

static GPU_TC_CODE uint32_t gpuTcMissed(const GpuTcBucket* c) {
    return c->lost + c->stale + c->behind;
}

static GPU_TC_CODE void gpuTcAdd(GpuTcBucket* s, const GpuTcBucket* c) {
    s->asked += c->asked, s->unasked += c->unasked, s->kicks += c->kicks, s->deferred += c->deferred;
    for (uint32_t w = 0; CTR_GPU_TC_WHYS > w; w++) s->refused[w] += c->refused[w];
    s->entries += c->entries, s->bytes += c->bytes, s->gpuTicks += c->gpuTicks;
    if (c->gpuMax > s->gpuMax) s->gpuMax = c->gpuMax;
    s->gapTicks += c->gapTicks, s->gaps += c->gaps, s->tight += c->tight, s->carried += c->carried, s->lost += c->lost;
    s->behind += c->behind, s->stale += c->stale;
#ifdef CTR_TC_MEASURE
    for (uint32_t w = 0; GPU_TC_COSTS > w; w++) {
        s->cost[w].ticks += c->cost[w].ticks, s->cost[w].n += c->cost[w].n;
        if (c->cost[w].max > s->cost[w].max) s->cost[w].max = c->cost[w].max;
    }
    s->narrow += c->narrow, s->wideOther += c->wideOther, s->wideTarget += c->wideTarget;
    s->vramFill += c->vramFill, s->vramDisplay += c->vramDisplay, s->vramCopy += c->vramCopy;
    for (uint32_t w = 0; 4 > w; w++) s->linearKind[w] += c->linearKind[w];
#endif
}

static GPU_TC_CODE void gpuTcLog(const char* head, uint32_t first, uint32_t last, const GpuTcBucket* c) {
    const uint32_t* r = c->refused;
    double n = c->kicks != 0 ? (double) c->kicks : 1.0, g = c->gaps != 0 ? (double) c->gaps : 1.0;
    logInfo(gpuTcLine, head, (unsigned) (first << 7), (unsigned) ((last << 7) + 127u), (unsigned) c->asked, (unsigned) c->unasked,
            (unsigned) c->kicks, (unsigned) c->deferred, (unsigned) r[CTR_GPU_TC_SURFACE], (unsigned) r[CTR_GPU_TC_NOT_IN_FRAME],
            (unsigned) r[CTR_GPU_TC_AGAIN], (unsigned) r[CTR_GPU_TC_OUT], (unsigned) r[CTR_GPU_TC_BEHIND], (unsigned) r[CTR_GPU_TC_EMPTY],
            (unsigned) r[CTR_GPU_TC_SIDE], (unsigned) r[CTR_GPU_TC_MEMORY], (unsigned) (r[CTR_GPU_TC_ROOM] + r[CTR_GPU_TC_ROOM_DRAWN]),
            (unsigned) r[CTR_GPU_TC_ROOM_DRAWN], (unsigned) r[CTR_GPU_TC_HELD], (unsigned) r[CTR_GPU_TC_MADE_ROOM], (unsigned) r[CTR_GPU_TC_GX],
            (unsigned) r[CTR_GPU_TC_FLUSH], (double) c->entries / n, (double) c->bytes / n,
            (double) c->gpuTicks / n / CPU_TICKS_PER_MSEC, (double) c->gpuMax / CPU_TICKS_PER_MSEC, (unsigned) c->carried,
            (unsigned) c->lost, (unsigned) c->behind, (unsigned) c->stale, (double) c->gapTicks / g / CPU_TICKS_PER_MSEC,
            (unsigned) c->tight);
}

// The map's line for buckets from..to (at most GPU_TC_MAP_PER_LINE of them).
static GPU_TC_CODE void gpuTcMap(const GpuTcBucket* shown, uint32_t from, uint32_t to) {
    char items[GPU_TC_MAP_PER_LINE * 40u];
    size_t n = 0;
    for (uint32_t i = from; to >= i && sizeof(items) > n; i++) {
        const GpuTcBucket* c = &shown[i];
        uint32_t r = gpuTcRefused(c), m = gpuTcMissed(c);
        n += (size_t) snprintf(items + n, sizeof(items) - n, gpuTcMapItem, (unsigned) c->kicks, (unsigned) c->asked);
        if (r != 0 && sizeof(items) > n) n += (size_t) snprintf(items + n, sizeof(items) - n, gpuTcMapRefused, (unsigned) r);
        if (m != 0 && sizeof(items) > n) n += (size_t) snprintf(items + n, sizeof(items) - n, gpuTcMapMissed, (unsigned) m);
        if (c->kicks != 0 && sizeof(items) > n)
            n += (size_t) snprintf(items + n, sizeof(items) - n, gpuTcMapGpu, (double) c->gpuTicks / c->kicks / CPU_TICKS_PER_MSEC);
    }
    logInfo(gpuTcMapLine, (unsigned) (from << 7), items);
}

#ifdef CTR_TC_MEASURE
// The lab's lines: (a)'s costs over the run, each as its count, its microseconds a hand-over
// and the most one took; (b)'s outcomes; then by bucket the flush, submission and waits a hand-over (us, 9999 at most),
// 16 buckets a line.
static const char gpuTcCostLine[] GPU_TC_RO =
    "m0btc-kick: lab costs on the main thread, us a hand-over over %u (flush: %s): call %u %.1f max %.1f; heap flush %u "
    "%.1f max %.1f; lock %.1f max %.1f; submit %u %.1f max %.1f; GPU waits after it %u %.1f max %.1f; other frames' waits "
    "%u %.1f each; narrow %u (VRAM-only entries in them: fills %u, display transfers %u, texture copies %u), whole for "
    "a fill or transfer touching linear memory or another GX command %u (those entries: fills %u, display transfers %u, "
    "texture copies %u, other commands %u), for a linear target %u\n";
static const char gpuTcCostMapLine[] GPU_TC_RO =
    "m0btc-kick: lab costs by 128 frames from frame %u (us a hand-over: flush/submit/waits):%s\n";
static const char gpuTcCostItem[] GPU_TC_RO = " %u/%u/%u";

static GPU_TC_CODE double gpuTcUs(uint64_t ticks, uint32_t n) {
    return n != 0 ? (double) ticks / n / (CPU_TICKS_PER_MSEC / 1000.0) : 0.0;
}

static GPU_TC_CODE unsigned gpuTcUsItem(const GpuTcBucket* c, uint32_t w) {
    double us = gpuTcUs(c->cost[w].ticks, c->kicks);
    return us > 9999.0 ? 9999u : (unsigned) (us + 0.5);
}

static GPU_TC_CODE void gpuTcCosts(const GpuTcBucket* shown, const GpuTcBucket* all, uint32_t first, uint32_t last) {
    const GpuTcCost* c = all->cost;
    uint32_t n = all->kicks;
    logInfo(gpuTcCostLine, (unsigned) n, gpuTcNarrow != 0 ? "narrow" : "whole heap", (unsigned) c[GPU_TC_CALL].n,
            gpuTcUs(c[GPU_TC_CALL].ticks, n), gpuTcUs(c[GPU_TC_CALL].max, 1), (unsigned) c[GPU_TC_FLUSH].n,
            gpuTcUs(c[GPU_TC_FLUSH].ticks, n), gpuTcUs(c[GPU_TC_FLUSH].max, 1), gpuTcUs(c[GPU_TC_LOCK].ticks, n),
            gpuTcUs(c[GPU_TC_LOCK].max, 1), (unsigned) c[GPU_TC_SUBMIT].n, gpuTcUs(c[GPU_TC_SUBMIT].ticks, n),
            gpuTcUs(c[GPU_TC_SUBMIT].max, 1), (unsigned) c[GPU_TC_WAIT].n, gpuTcUs(c[GPU_TC_WAIT].ticks, n),
            gpuTcUs(c[GPU_TC_WAIT].max, 1), (unsigned) gpuTcOtherWaits.n, gpuTcUs(gpuTcOtherWaits.ticks, gpuTcOtherWaits.n),
            (unsigned) all->narrow, (unsigned) all->vramFill, (unsigned) all->vramDisplay, (unsigned) all->vramCopy,
            (unsigned) all->wideOther, (unsigned) all->linearKind[0], (unsigned) all->linearKind[1],
            (unsigned) all->linearKind[2], (unsigned) all->linearKind[3], (unsigned) all->wideTarget);
    for (uint32_t from = first; last >= from; from += GPU_TC_MAP_PER_LINE) {
        uint32_t to = last > from + GPU_TC_MAP_PER_LINE - 1u ? from + GPU_TC_MAP_PER_LINE - 1u : last;
        char items[GPU_TC_MAP_PER_LINE * 16u];
        size_t at = 0;
        for (uint32_t i = from; to >= i && sizeof(items) > at + 2u; i++) {
            const GpuTcBucket* b = &shown[i];
            if (b->kicks == 0) items[at++] = ' ', items[at++] = '-', items[at] = '\0';
            else at += (size_t) snprintf(items + at, sizeof(items) - at, gpuTcCostItem, gpuTcUsItem(b, GPU_TC_FLUSH),
                                         gpuTcUsItem(b, GPU_TC_SUBMIT), gpuTcUsItem(b, GPU_TC_WAIT));
        }
        logInfo(gpuTcCostMapLine, (unsigned) (from << 7), items);
    }
}
#endif

// The lines (asked outside the measured window: the battle's or the bench's end), and the counts zeroed.
// (The cliffs' line comes first and always: with K off and nothing sampled there is no state.)
GPU_TC_CODE void CtrGpu_twocamKickReport(void) {
#ifdef CTR_TC_MEASURE
    logInfo(gpuTcCliffLine, (unsigned) gpuTcCliffs.wraps, (unsigned) gpuTcCliffs.earlyRoom, (unsigned) gpuTcCliffs.earlyOther,
            (unsigned) CITRO_CONTEXT->cmdBufSize, (unsigned) CITRO_CONTEXT->cmdBufSize - 8192u,
            (unsigned) gpuTcCliffs.wrapsAt[CTR_GPU_TC_PHASE_FLUSH], (unsigned) gpuTcCliffs.earlyAt[CTR_GPU_TC_PHASE_FLUSH],
            (unsigned) gpuTcCliffs.wrapsAt[CTR_GPU_TC_PHASE_ASK], (unsigned) gpuTcCliffs.earlyAt[CTR_GPU_TC_PHASE_ASK]);
    memset(&gpuTcCliffs, 0, sizeof(gpuTcCliffs));
#endif
    if (gpuTcNoState != 0) logInfo(gpuTcNoStateLine, (unsigned) gpuTcNoState, (unsigned) sizeof(GpuTc));
    gpuTcNoState = 0;
    GpuTc* k = gpuTc;
    if (k == nullptr) return;
    LightLock_Lock(&gateLock);
    memcpy(k->shown, k->b, sizeof(k->shown)); // (copied under the lock, logged outside it: GSP's thread takes it)
    memset(k->b, 0, sizeof(k->b));
    // A hand-over still out, or its time not yet carried: its outcome lands in the buckets just zeroed, which the next
    // report shows (a bucket with any count, not only asks).
    uint32_t flight = k->out || k->chained != nullptr ? 1u : 0u;
    LightLock_Unlock(&gateLock);
    if (flight != 0) logInfo(gpuTcFlightLine, (unsigned) flight);
    GpuTcBucket all;
    memset(&all, 0, sizeof(all));
    uint32_t first = GPU_TC_BUCKETS, last = 0, odd = 0;
    for (uint32_t i = 0; GPU_TC_BUCKETS > i; i++) {
        const GpuTcBucket* c = &k->shown[i];
        if ((c->asked | c->unasked | c->kicks | c->carried | gpuTcMissed(c)) == 0 && c->gpuTicks == 0) continue;
        if (first == GPU_TC_BUCKETS) first = i;
        last = i;
        gpuTcAdd(&all, c);
    }
    if (first != GPU_TC_BUCKETS) {
        gpuTcLog(gpuTcSumHead, first, last, &all);
        for (uint32_t i = first; last >= i; i += GPU_TC_MAP_PER_LINE)
            gpuTcMap(k->shown, i, last > i + GPU_TC_MAP_PER_LINE - 1u ? i + GPU_TC_MAP_PER_LINE - 1u : last);
        for (uint32_t i = first; last >= i; i++) {
            const GpuTcBucket* c = &k->shown[i];
            if (gpuTcRefused(c) + gpuTcMissed(c) == 0) continue;
            if (GPU_TC_ODD_LINES > odd) gpuTcLog(gpuTcOddHead, i, i, c);
            odd++;
        }
        if (odd > GPU_TC_ODD_LINES) logInfo(gpuTcMoreLine, (unsigned) (odd - GPU_TC_ODD_LINES));
    }
#ifdef CTR_TC_MEASURE
    // The margins over the run (each camera frame sampled, K on or off), and the buckets that held the max and the min.
    uint32_t samples = 0, ringMax = 0, linMin = 0, atMax = 0, atMin = 0, from = GPU_TC_BUCKETS, to = 0;
    for (uint32_t i = 0; GPU_TC_BUCKETS > i; i++) {
        const GpuTcBucket* c = &k->shown[i];
        if (c->samples == 0) continue;
        if (from == GPU_TC_BUCKETS) from = i;
        to = i;
        if (samples == 0 || c->ringMax > ringMax) ringMax = c->ringMax, atMax = i;
        if (samples == 0 || linMin > c->linMin) linMin = c->linMin, atMin = i;
        samples += c->samples;
    }
    if (samples != 0)
        logInfo(gpuTcMarginLine, (unsigned) (from << 7), (unsigned) ((to << 7) + 127u), (unsigned) samples, (unsigned) ringMax,
                (unsigned) linMin, (unsigned) (atMax << 7), (unsigned) ((atMax << 7) + 127u), (unsigned) (atMin << 7),
                (unsigned) ((atMin << 7) + 127u));
    if (all.kicks != 0) gpuTcCosts(k->shown, &all, first, last);
    memset(&gpuTcOtherWaits, 0, sizeof(gpuTcOtherWaits));
#endif
}
