// (firebreak, bstall's strip) The split's run wrappers' real functions on UNDERTALE Old,
// in late text's own .text_fbrtall at its end (with z_battlesplit.c's strip test and gate, no
// AAC tenant). z_battlesplit.c's compile definitions send __real_CtrUtk_plainAt and
// __real_CtrUtk_plainBatch here; ctr_renderer.c's CtrFbr_plainAt and CtrFbr_plainBatch, the run's own draws, are as
// before. (In this file, not that one: a new function body there moved old code.)
//
// A fine run's later draw that bstall's strip could keep goes the full way (false, or left out of the count), so it
// comes through the outer table's drawSprite as it does without fine runs. The split's run test in
// front (bsRunLeaves11f) sends back a draw that reaches the rows above hideY inside the view, but the strip also keeps
// an arena draw wholly above the view or beside it: those stayed in the run, whose off-view test dropped them unseen
// by the strip (fire bullets).
//
// The decision is z_battlesplit.c's CtrBattlesplit_tallKeeps, the one function the run entries below also ask, given the arguments the full way would give it. The run's item, origin, scale and angle are its first draw's
// as the renderer's table got them (fbr; CtrUtk_plainReady proved them equal, bit for bit, to Renderer_drawSelf's),
// the same for every later draw of the run but the position (runner.c's run key), and y is the position the runner
// would draw at. The same compiled code on the same values gives the same answer, whatever order or fusing -ffast-math
// gives its float operations, so no numeric bound is needed.
// The tests in front of it, the draw's layer and move, are the route's for each draw as it goes the full
// way; the wrappers leave them out (CtrBattlesplit_stripOn asks only that the strip is on), so they hand back every
// draw the strip keeps. check_fbrtall_keeps.cmake proves on every UNDERTALE link that the function is one copy that
// both wrappers and both run entries call; test_fbrtall_keeps.py checks the arguments and runs the wrappers on the host.
#include <stdbool.h>
#include <stdint.h>

#include "data_win.h"
#include "renderer.h"
#include "runner.h" // UTK_PLAIN_RUNS

#ifdef ENABLE_WAD16
#if defined(UTK_PLAIN_RUNS) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__)
#ifndef ASG_FORCE_SPLIT
#define ASG_FORCE_SPLIT 0 // as ctr_renderer.c's default (test builds set it for every file)
#endif
#define FBR_TALL __attribute__((noinline, noipa, optimize("Os"), section(".text_fbrtall")))
#define FBR_L2 __attribute__((noinline, noipa, optimize("Os"), section(".text_fbrl2"))) // L2: late text's end, after .text_fbrtall
bool CtrFbr_plainAt(Renderer* renderer, float x, float y);
int32_t CtrFbr_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool CtrFbrTall_plainAt(Renderer* renderer, float x, float y);
int32_t CtrFbrTall_plainBatch(Renderer* renderer, const float* xy, int32_t n);
// The split's run wrappers (z_battlesplit.c's __wrap_CtrUtk_plainAt and __wrap_CtrUtk_plainBatch, renamed there by its
// compile definitions on UNDERTALE Old): this file's run entries below stand in front of them (L2).
bool CtrBsRun_plainAt(Renderer* renderer, float x, float y);
int32_t CtrBsRun_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y);
int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n);
#ifdef CTRPORT_M0B
#if defined(CTRPORT_M0B_T1) && defined(CTRPORT_TWOCAM)
// The two cameras' release form (z_battlesplit.c's M0B_TC_FRONT): this file's entries go on to the cameras' own entries
// (CtrTcRun_*, diag/ctr_m0b.inc and ctr_m0b_fast.inc) where they go on to the split's wrappers in other builds; those
// ask the cameras as the wrappers' first call does in other builds, then call the wrappers by their own names.
bool CtrTcRun_plainAt(Renderer* renderer, float x, float y);
int32_t CtrTcRun_plainBatch(Renderer* renderer, const float* xy, int32_t n);
#define FBR_BS_AT CtrTcRun_plainAt
#define FBR_BS_BATCH CtrTcRun_plainBatch
#else // (every other m0b build)
#define FBR_BS_AT CtrBsRun_plainAt
#define FBR_BS_BATCH CtrBsRun_plainBatch
#endif // (the cameras' release form)
#else
#define FBR_BS_AT CtrBsRun_plainAt
#define FBR_BS_BATCH CtrBsRun_plainBatch
#endif
#if ASG_FORCE_SPLIT == 0
bool CtrBattlesplit_stripOn(void);
bool CtrBattlesplit_tallKeeps(Renderer* renderer, int32_t tpagIndex, float y, float originX, float originY, float xscale,
                              float yscale, float angleDeg);
bool CtrBattlesplit_runMoves(Renderer* renderer);
void CtrBattlesplit_tallRecord(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                               float yscale, float angleDeg, uint32_t color, float alpha);
#ifdef CTRPORT_M0B
bool CtrM0b_runOff(void);
bool CtrM0b_batchOff(void);
// (m0b builds: the adapter's, diag/ctr_m0b.inc. While a composed frame's room draw runs, a run's later draws go the
// full way, one at a time, and no batch is drawn, so the adapter is asked about each draw, as the split's wrappers
// have it: BS_M0B_RUN and BS_M0B_BATCH0.)
#endif
// ctr_renderer.c's run state (its fbr, whose alias this is), member for member (test_fbrtall_keeps checks the two
// definitions match).
typedef void (*FbrSprite)(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale,
                          float angleDeg, uint32_t color, float alpha);
typedef struct {
    FbrSprite saved;    // the table's own entry while fbrWatch stands in it
    uint32_t seen;      // sprite draws that came to the table since the arm
    uint32_t used;      // vertexUsed after the first of them
    bool armed;
    bool on;            // the run in progress is a fine run, of the draw below
    int32_t tpagIndex;  // the first draw that came to the table since the arm
    float x, y, originX, originY, xscale, yscale, angleDeg;
    uint32_t color;
    float alpha;
} FbrRunView;
extern const FbrRunView CtrFbr_runState;
FBR_TALL bool CtrFbrTall_plainAt(Renderer* renderer, float x, float y) {
    const FbrRunView* f = &CtrFbr_runState;
    if (f->on && CtrBattlesplit_stripOn() &&
        CtrBattlesplit_tallKeeps(renderer, f->tpagIndex, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg)) {
        return false;
    }
    return CtrFbr_plainAt(renderer, x, y);
}
// (CtrFbr_plainBatch draws none for a count of 0, and says so.)
FBR_TALL int32_t CtrFbrTall_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    const FbrRunView* f = &CtrFbr_runState;
    if (f->on && CtrBattlesplit_stripOn()) {
        int32_t m = 0;
        while (n > m && !CtrBattlesplit_tallKeeps(renderer, f->tpagIndex, xy[2 * m + 1], f->originX, f->originY, f->xscale,
                                                  f->yscale, f->angleDeg)) {
            m++;
        }
        n = m;
    }
    return CtrFbr_plainBatch(renderer, xy, n);
}
// runner.c's run draws (the link wraps) come here first. A fine run whose object is a moved arena draw of a
// tall frame (CtrBattlesplit_runMoves, which also gives the run the arena's move as bsTallApply does) draws in the run
// every later draw the split's run test and the wrappers above would send back: the full way would draw it on the same
// layer with the same move, and keep it for the strip when CtrBattlesplit_tallKeeps says so, which is what the run
// does after its draw (CtrBattlesplit_tallRecord, the draw's arguments: the run's first draw's, and its position).
// Any other run goes to the split's wrapper as before.
FBR_L2 bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y) {
    const FbrRunView* f = &CtrFbr_runState;
#ifdef CTRPORT_M0B
    if (CtrM0b_runOff()) return FBR_BS_AT(renderer, x, y); // (before runMoves, which moves the projection)
#endif
    if (!f->on || !CtrBattlesplit_runMoves(renderer)) return FBR_BS_AT(renderer, x, y);
    if (!CtrFbr_plainAt(renderer, x, y)) return false;
    if (CtrBattlesplit_tallKeeps(renderer, f->tpagIndex, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg)) {
        CtrBattlesplit_tallRecord(renderer, f->tpagIndex, x, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg, f->color, f->alpha);
    }
    return true;
}
FBR_L2 int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    const FbrRunView* f = &CtrFbr_runState;
#ifdef CTRPORT_M0B
    if (CtrM0b_batchOff()) return FBR_BS_BATCH(renderer, xy, n);
#endif
    if (!f->on || !CtrBattlesplit_runMoves(renderer)) return FBR_BS_BATCH(renderer, xy, n);
    int32_t m = CtrFbr_plainBatch(renderer, xy, n);
    for (int32_t i = 0; m > i; i++) {
        float x = xy[2 * i], y = xy[2 * i + 1];
        if (CtrBattlesplit_tallKeeps(renderer, f->tpagIndex, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg)) {
            CtrBattlesplit_tallRecord(renderer, f->tpagIndex, x, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg, f->color,
                                      f->alpha);
        }
    }
    return m;
}
#ifdef CTRPORT_M0B
// The adapter's question after CtrFbrTall_plainAt said no (diag/ctr_m0b_fast.inc's
// m0bRunCall, whose __real_CtrUtk_plainAt is CtrFbrTall_plainAt in these builds: z_battlesplit.c's compile definitions):
// whether CtrFbr_plainAt's own gate said it (ctr_renderer.c's CtrFbr_m0bGated, M0B_RUN_GATED), and not the strip's keep
// above, which says no before CtrFbr_plainAt runs (M0B_RUN_BROKEN). The keep's test is CtrFbrTall_plainAt's, word for
// word (test_m0b_rungate), on the same values: CtrBattlesplit_tallKeeps reads state alone, and nothing between the two
// calls changes it.
bool CtrFbr_m0bGated(const Renderer* renderer);
bool CtrFbrTall_m0bGated(Renderer* renderer, float y);
__attribute__((noinline, optimize("Os"), section(".text_m0b"))) bool CtrFbrTall_m0bGated(Renderer* renderer, float y) {
    const FbrRunView* f = &CtrFbr_runState;
    if (f->on && CtrBattlesplit_stripOn() &&
        CtrBattlesplit_tallKeeps(renderer, f->tpagIndex, y, f->originX, f->originY, f->xscale, f->yscale, f->angleDeg)) {
        return false;
    }
    return CtrFbr_m0bGated(renderer);
}
#endif
#else
// The forced split's builds (ASG_FORCE_SPLIT, tests) have no fine path.
FBR_TALL bool CtrFbrTall_plainAt(Renderer* renderer, float x, float y) {
    return CtrFbr_plainAt(renderer, x, y);
}
FBR_TALL int32_t CtrFbrTall_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    return CtrFbr_plainBatch(renderer, xy, n);
}
FBR_L2 bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y) {
    return FBR_BS_AT(renderer, x, y);
}
FBR_L2 int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    return FBR_BS_BATCH(renderer, xy, n);
}
#endif
#endif
#endif
