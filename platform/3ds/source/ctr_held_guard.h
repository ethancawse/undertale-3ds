// The draw path's held-pass guard, tagged with the GPU frame it was armed in (ctr_gpu_queue.c, drawpath builds).
// The hold side arms it in the Step of a held pass, inside the GPU frame begun for that game frame; the frame's end
// (gpuFinishHeldPass) takes it. A guard that reaches the end of any other GPU frame, or one armed outside a GPU frame,
// is stale: its own frame never reached an end. It is dropped (the frame is published as today) and counted, and the
// caller says so (DP_HELD_GUARD_STALE, unexpected). Plain C with no 3DS types: tools/analysis/test_held_guard.py
// drives it on the host.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t begins;   // GPU frames begun
    uint32_t armedAt;  // begins when the guard was armed
    uint32_t stale;    // guards dropped as stale
    bool armed, armedInFrame;
    bool splitting;    // inside a split end or resume of one frame (ctr_renderer.c endFrameEarly, resumeFrame)
} CtrHeldGuard;

// A split of one frame: its end neither takes the guard nor ends the frame, its resume begins no new frame.
static inline void ctrHeldGuardSplit(CtrHeldGuard* g, bool on) { g->splitting = on; }
static inline bool ctrHeldGuardSplitEnd(const CtrHeldGuard* g) { return g->splitting; }

static inline void ctrHeldGuardBegin(CtrHeldGuard* g) {
    if (!g->splitting) g->begins++;
}

static inline void ctrHeldGuardArm(CtrHeldGuard* g, bool inFrame) {
    g->armed = true;
    g->armedAt = g->begins;
    g->armedInFrame = inFrame;
}

// At a GPU frame's end. 0: no guard. 1: the guard of this frame (taken). 2: a stale guard (taken and counted).
// 3: a split end: nothing taken (the caller returns on ctrHeldGuardSplitEnd before this).
static inline int ctrHeldGuardTake(CtrHeldGuard* g) {
    if (g->splitting) return 3;
    if (!g->armed) return 0;
    g->armed = false;
    if (g->armedInFrame && g->armedAt == g->begins) return 1;
    g->stale++;
    return 2;
}
