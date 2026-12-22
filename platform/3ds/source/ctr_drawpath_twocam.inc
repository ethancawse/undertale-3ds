// ===[ Two cameras on the draw path (the two-camera Split; a CTRPORT_TWOCAM build only) ]===
// Included at ctr_drawpath.inc's end. The adapter (diag/ctr_m0b_twocam.inc) hands the frame's camera set
// (engine/src/twocam/twocam.h) over once a composed frame, and asks for the cameras that draw each draw by mask. A
// camera is one put of the draw path's own (dpWhereAt: its panel, its move, its clip), so the cameras a draw asks for
// are a set like any listed draw's: every batch made under it is drawn once per put, put by put. A set of the same
// mask stays open from one draw to the next (the adapter's cost is a load and a compare a draw); a draw placed any
// other way (a draw the adapter gives to the backend's brackets: a per-draw answer, the composer's pieces) opens its
// own set, and the next camera draw opens the cameras' again (dpState->sets tells the two apart).
//
// Every function here is late text's .text_twocam (late_reserve.ld), after every unit before it, so nothing moves.
#include "twocam/twocam.h"

#define DP_TWOCAM_CODE __attribute__((noinline, section(".text_twocam")))
// The ink-free arm (twocam.h TWOCAM_LAB_INKFREE): a lab and -pt switch. The release form (CTRPORT_M0B_T1) has no reader
// for its key, so there this is the constant 0 and its two tests are no code.
#ifndef CTRPORT_M0B_T1
#define DP_TC_INKFREE ((TwoCam_labOn & TWOCAM_LAB_INKFREE) != 0u)
#else
#define DP_TC_INKFREE 0
#endif

// Every camera of a set is a put of the draw path's set (dpTwocamOpen fills d->set[] with the mask's on cameras).
_Static_assert(DP_SET >= TWOCAM_MAX, "the draw path's set holds every camera (DP_SET, ctr_drawpath.inc)");

// The frame's set: the cameras of `pair` that are on, as puts (built at the first camera draw of the frame).
void CtrDrawpath_twocamBegin(Renderer* renderer, const TwoCamPair* pair);
DP_TWOCAM_CODE void CtrDrawpath_twocamBegin(Renderer* renderer, const TwoCamPair* pair) {
    (void) renderer;
    ctrTcSetIn = 0;
    DpState* d = dpState;
    if (d == nullptr || !d->live) return;
    if (d->side == nullptr) d->side = (uint32_t*) malloc(4u * DP_SIDE_WORDS);
    d->tcOn = true;
    d->tcBuilt = false;
    d->tcMask = 0;
    d->tcIn = 0;
    d->tcDual = 0;
    d->tcCustomN = 0;
    d->tcCount = pair->count > TWOCAM_MAX ? (uint8_t) TWOCAM_MAX : pair->count;
    memcpy(d->tcCam, pair->cam, sizeof(d->tcCam));
}

#ifdef ASG_H9
// ---[ The levers of ctr_renderer.c's ASG_H9 block ]---
_Static_assert(ASG_H9_GATE40 == TWOCAM_LAB_H9_GATE40 && ASG_H9_ASGKEEP == TWOCAM_LAB_H9_ASGKEEP &&
                   ASG_H9_COUNT_REHELD == TWOCAM_LAB_COUNT_REHELD && sizeof(TwoCam_labCount) == 4 * sizeof(uint32_t),
               "ctr_renderer.c's ASG_H9 names are twocam.h's");

#ifdef ASG_H9_GATE
// The gate of the fine sprites' short path (utaTakes) answers once a frame, at the frame's first counted call,
// from the count it has kept since it last answered: UTA_GATE_CALLS, 80 on Old, which Original's fights were measured
// to need. Under the cameras a held call costs more and the short path saves more (Asgore's fire attacks
// hold 40 to 79 calls a frame), so in a camera frame the gate opens from DP_TWOCAM_GATE_CALLS. asgEnd's held path
// asks here (a frame's first counted call comes after its first held sprite): where the gate has not answered this
// frame and the kept count is 40 to 79, the count is raised to UTA_GATE_CALLS, and nothing else is written. The
// gate's own test then answers yes where it stands, at the moment it always answered, and zeroes the count as it
// always did; every reader that looks ahead of it (CtrFbr_plainAt's `>= need`) reads the same yes. So the lever is
// the gate with 40 for 80, and the calls it counts are the same with the lever on and off. A frame that is not the
// cameras' keeps 80. Which draws take the short path changes; what they draw does not (any draw may go the full way).
#define DP_TWOCAM_GATE_CALLS 40u
_Static_assert(UTA_GATE_CALLS > DP_TWOCAM_GATE_CALLS, "the cameras' gate opens before the gate's own count");
static DP_TWOCAM_CODE void dpTwocamGate40(uint32_t frame) {
    const DpState* d = dpState;
    if (utaGateFrame == frame || DP_TWOCAM_GATE_CALLS > utaGateCalls || utaGateCalls >= UTA_GATE_CALLS || d == nullptr || !d->tcOn) return;
    utaGateCalls = UTA_GATE_CALLS;
    TwoCam_labCount[TWOCAM_LAB_COUNT_GATE40]++;
}
#endif

// A held run of fine draws (asgEnd) ends when the cameras' set changes: dpTwocamInstall's flush draws its
// batches under the outgoing set and puts the game's blend back, and the next fine sprite starts a run again the full
// way (smartLinearBegin, the premultiplied blend, asgEnd's first hold). Asgore's flames change set some 50 times a
// frame. With the lever on, the flush is the same call, and after the new set is in force the run is open again as
// asgEnd would have left it after a sprite that put no vertex in a batch begun there: the premultiplied blend set (the
// word the next fine sprite's smartLinearBegin would write), and one held batch of no vertices, of quads, of the
// pending batch's texture, at the pending vertices. The next fine sprite then continues the run by any of its ways
// (asgBegin, aslFineDraw, the loop), which draw what the full way draws. For the draws and sets asked, the GPU gets
// the same triangles in the same order under the same sets and state; a run that nothing continues draws no vertex
// and puts the game's blend back (asgHoldDraw). No key, plan or set-up of a fine draw is kept across the change: each
// batch of the loop proves its key again (fbrSetup), as it always has.
//
// Kept only for a set a run's batch asks: the runner names a batch for the call only (CtrUtk_batchAt, runner.c's
// utkRunBatch; CtrUtk_batchInst, its swarm's utswDrawSpan; z_composestep.h). The batch is what needs the run:
// CtrFbr_plainBatch continues an open held run and draws none without one, so each of its positions goes the full
// way and the adapter is asked for the rest again. A single draw's change of set keeps nothing: its sprite takes the
// fine path's way to a run of one, which costs more than it saves.
extern const int32_t* CtrUtk_batchAt;
extern const struct Instance* CtrUtk_batchInst;

// Before the flush: whether what is held is a run of fine draws (asgBegin's tests of one it would continue, and
// asgState, the test asgEnd makes before it holds a first batch) with nothing pending, at a multiple of four vertices
// where quad indices can be used: there reserveBatch would begin a batch of quads for the next sprite (the plans keep
// room for six vertices a quad, as it tests before four are used).
static DP_TWOCAM_CODE bool dpTwocamKeepAsk(CtrRenderer* r) {
    const CtrAddHold* h = &r->addHold;
    TwoCam_labCount[TWOCAM_LAB_COUNT_KEEP_ASK]++;
    return asgRun.open && h->mode == ADD_HOLD_HELD && h->page == nullptr && h->count != 0 && r->frame == asgRun.frame &&
           r->batchStart == r->vertexCount && (r->vertexCount & 3u) == 0 && r->quadIndices != nullptr && r->quadIndexOk && r->batchTex != nullptr &&
           r->batchTexB == nullptr && !r->batchQuads && asgState(r);
}

// After the flush and the new set, where the flush was the run's release and nothing else (the caller: no frame split
// or run of the frame so far, which start the command buffer over) and the run's target is still the bound one: the
// run open again. The pending batch is as the release and flushBatch's end left it, which is as asgEnd leaves it.
static DP_TWOCAM_CODE void dpTwocamKeepOpen(CtrRenderer* r) {
    CtrAddHold* h = &r->addHold;
    if (r->boundTarget != asgRun.target) return;
    setBlendFunc(r, ASG_PREMULT);
    CtrHeldBatch* b = &h->batches[h->count++];
    b->start = r->vertexCount;
    b->count = 0;
    memcpy(b->texes, r->batchTexes, sizeof(b->texes));
    b->texCount = 1;
    b->quads = true;
    b->plainOnly = false;
    h->page = nullptr;
    h->passes = h->firstCount = 0;
    h->mode = ADD_HOLD_HELD;
    asgRun.open = true;
    asgRun.frame = asgRun.endFrame = r->frame;
    asgRun.endVertex = r->vertexCount;
    TwoCam_labCount[TWOCAM_LAB_COUNT_KEPT]++;
}
#endif

// Install `n` prepared puts into `d->set[]` as the active camera set.
static DP_TWOCAM_CODE void dpTwocamInstall(CtrRenderer* r, DpState* d, BsGpu* g, const DpPut* puts, uint32_t n) {
#ifdef ASG_H9
    // Only from a set in force: the held vertices are drawn once, under the outgoing puts, by the flush below.
    bool keep = d->setOn && (TwoCam_labOn & TWOCAM_LAB_H9_ASGKEEP) != 0u && (CtrUtk_batchAt != nullptr || CtrUtk_batchInst != nullptr) &&
                dpTwocamKeepAsk(r);
    uint32_t splits = r->frameStats.splits;
#endif
    if (d->setOn) flushBatch(r);
    else {
        dpLeave(r, d);
        flushBatch(r);
    }
    if (r->boundTarget != g->appTarget) {
        r->boundTarget = g->appTarget;
        r->boundTargetDrawn = true;
        r->clearedTarget = nullptr;
        C3D_FrameDrawOn(g->appTarget);
        d->binds++;
        applyViewport(r);
        dpProjection(r, d);
    }
    dpSetUnshift(r, d);
    memset(d->setProj, 0, sizeof(d->setProj));
    bool shift = false;
    d->sideN = 0;
    for (uint32_t i = 0; n > i; i++) {
        d->set[i] = puts[i];
        if (d->set[i].side != 0) d->sideN++;
        if (d->set[i].a[4] != 0.0f || d->set[i].a[5] != 0.0f) shift = true;
    }
    d->setN = n;
    d->setSlow = d->setImmediate = false;
    d->setOn = true;
    d->nextSet = false; // (no listed draw's `next` is this set: the equal-draw test never takes it)
    d->stale = true;
    d->sets++;
    if (shift) dpSetShift(r, d);
    d->tcSets = d->sets;
    d->tcOpens++;
#ifdef ASG_H9
    if (keep && r->frameStats.splits == splits) dpTwocamKeepOpen(r);
#endif
}

// A camera's sums as dpWhereAt makes them, in panel pixels: v[0] to v[3] the clip its panel shows, v[4] to v[7] its
// moved view (the wider volume's margin too). False where the panel has no place (dpWhereAt then refuses the put).
static DP_TWOCAM_CODE bool dpTwocamView(const CtrRenderer* r, const DpState* d, const TwoCamCamera* c, float* v) {
    uint32_t panel = c->panel == TWOCAM_PANEL_BOTTOM ? CTR_PLACE_BOTTOM : CTR_PLACE_TOP;
    int32_t ox, w, h;
    if (dpPanelAt(r, panel, &ox, &w, &h) != 0) return false;
    int32_t lo = panel == CTR_PLACE_TOP ? 0 : ox, hi = panel == CTR_PLACE_TOP ? w + 2 * ox : ox + w;
    v[0] = (float) (c->clip[0] > lo ? c->clip[0] : lo), v[1] = (float) (c->clip[1] > 0 ? c->clip[1] : 0);
    v[2] = (float) (hi > c->clip[2] ? c->clip[2] : hi), v[3] = (float) (h > c->clip[3] ? c->clip[3] : h);
    uint32_t k = d->volume > 1 ? d->volume : 1;
    float wx = floorf((float) c->dx), wy = floorf((float) c->dy);
    float ex = (float) ((int32_t) (k - 1) * w / 2), ey = (float) ((int32_t) (k - 1) * h / 2);
    v[4] = wx - ex, v[5] = wy - ey, v[6] = wx + (float) w + ex, v[7] = wy + (float) h + ey;
    return true;
}

// Whether a camera has two puts: its clip passes its moved view on some side (dpOutOf with no ink), so dpWhereAt
// gives a draw whose ink ends inside the view the viewport's corner and any other draw the projection's move.
static inline bool dpTwocamDualAt(const TwoCamCamera* c, const float* v) {
    return dpOutOf(0, v, v, (float) c->dx, (float) c->dy);
}

// A camera's put (dpWhereAt reads the bracket's ink, set here and put back). `in`: the put of a draw whose ink ends
// inside the camera's moved view (ink bounds no side passes: the viewport's corner, as dpWhereAt puts such a draw's
// piece); else the put of a draw of unknown ink (none: where the clip passes the moved view the projection carries
// the move, DP_HOW_WHOLE).
static DP_TWOCAM_CODE uint32_t dpTwocamPut(const CtrRenderer* r, DpState* d, const TwoCamCamera* c, bool in, DpPut* o) {
    uint8_t ink = d->ink;
    float bounds[4];
    memcpy(bounds, d->bounds, sizeof(bounds));
    d->ink = in ? 15 : 0;
    d->bounds[0] = d->bounds[1] = 1.0e30f;
    d->bounds[2] = d->bounds[3] = -1.0e30f;
    uint32_t got = dpWhereAt(r, d, c->panel == TWOCAM_PANEL_BOTTOM ? CTR_PLACE_BOTTOM : CTR_PLACE_TOP, c->clip, (float) c->dx, (float) c->dy, o);
    d->ink = ink;
    memcpy(d->bounds, bounds, sizeof(bounds));
    return got;
}

// The frame's puts of every camera that is on (once a frame, at its first camera draw): false when one is refused.
// Each camera's put for a draw of unknown ink (tcPut), and for a dual camera (tcDual: dpTwocamDualAt) its put for a
// draw whose ink ends inside its moved view (tcPutIn) and its sums (tcView), which a draw's ink is tested on.
// A camera's tcPut is one put, never cut at its moved view as the route cuts a listed draw's whole move (dpWholeIn):
// the in-view rows of a draw whose ink crosses the view's edge come from the projection's move, 1-2 of 255 off the
// route's on smoothed edges (Star Blazing's stars over PC row 0). Split takes that look over the
// cut, which sent every batch under the camera twice (Old 2DS attack turns: GPU 16.4-16.9 ms cut, 9.8-10.4 one put).
static DP_TWOCAM_CODE bool dpTwocamBuild(CtrRenderer* r, DpState* d) {
    uint32_t refused = 0;
    d->tcDual = 0;
    for (uint32_t i = 0; d->tcCount > i; i++) {
        const TwoCamCamera* c = &d->tcCam[i];
        if (!c->on) continue;
        uint32_t got = dpTwocamPut(r, d, c, false, &d->tcPut[i]);
        if (got == 0 && !DP_TC_INKFREE && dpTwocamView(r, d, c, d->tcView[i]) && dpTwocamDualAt(c, d->tcView[i])) {
            got = dpTwocamPut(r, d, c, true, &d->tcPutIn[i]);
            d->tcDual |= (uint8_t) (1u << i);
        }
        if (got != 0 && refused == 0) refused = got;
    }
    if (refused != 0) {
        d->tcRefused = (uint8_t) refused;
        d->tcDual = 0;
        return false;
    }
    d->tcBuilt = true;
    return true;
}

// The dual cameras of `dual` whose moved view holds a draw of ink `ink` (dpOutOf's sides: 1 left, 2 top, 4 right,
// 8 bottom) and PC-pixel bounds `b`: dpWhereAt's own test, so each gets the put dpWhereAt gives that draw.
static inline uint8_t dpTwocamInOf(const DpState* d, uint8_t dual, uint32_t ink, const float* b) {
    uint8_t in = 0;
    if (ink == 0) return 0;
    for (; dual != 0; dual &= (uint8_t) (dual - 1u)) {
        uint32_t i = (uint32_t) __builtin_ctz(dual);
        if (!dpOutOf(ink, b, d->tcView[i], (float) d->tcCam[i].dx, (float) d->tcCam[i].dy)) in |= (uint8_t) (1u << i);
    }
    return in;
}

// The puts of the cameras in `mask` (those of `in` their tcPutIn), in force for what is batched from here on. False:
// the draw path cannot draw this draw through cameras (not in a frame, not the application image, a camera's put
// refused); nothing changed.
static DP_TWOCAM_CODE bool dpTwocamOpen(CtrRenderer* r, DpState* d, uint8_t mask, uint8_t in) {
    BsGpu* g = bsGpu;
    if (d == nullptr || !d->live || !d->tcOn || d->side == nullptr || g == nullptr || g->appTarget == nullptr || g->target == nullptr ||
        !r->inFrame || !r->gameProjection || r->base.runner == nullptr || r->boundSurface != r->base.runner->applicationSurfaceId ||
        drawingBothEyes(r) || mask == 0)
        return false;
    if (!d->tcBuilt && !dpTwocamBuild(r, d)) return false;
    in &= d->tcDual;
    DpPut puts[DP_SET];
    uint32_t n = 0;
    for (uint32_t i = 0; d->tcCount > i; i++) {
        if ((mask >> i & 1u) == 0 || !d->tcCam[i].on) continue;
        puts[n++] = (in >> i & 1u) != 0 ? d->tcPutIn[i] : d->tcPut[i];
    }
    if (n == 0) return false;
    dpTwocamInstall(r, d, g, puts, n);
    d->tcMask = mask;
    d->tcIn = in;
    d->tcCustomN = 0;
    ctrTcSetIn = mask; // (the cameras' set in force: CTR_TILE_CULL tests each tile, ctr_renderer.c)
    return true;
}

// A draw the cameras' set draws ends the kinds held open first (dpTwocamEnded, below the frame's take).
static bool dpTwocamEnded(CtrRenderer* r, DpState* d);
// The cameras' set of `mask` in force with nothing to do: CtrDrawpath_twocamUse's fast way (no ink put, no custom set,
// no set installed since), which the identity frames' held set shares (CtrDrawpath_twocamHeld).
static inline __attribute__((always_inline)) bool dpTwocamHeld(const DpState* d, uint8_t mask) {
    return d->setOn && d->tcMask == mask && d->tcIn == 0 && d->tcCustomN == 0 && d->tcSets == d->sets;
}

// The cameras in `mask` for the next draw, each with its put for a draw of unknown ink: true when their set is in
// force (already, or opened now).
bool CtrDrawpath_twocamUse(Renderer* renderer, uint8_t mask);
DP_TWOCAM_CODE bool CtrDrawpath_twocamUse(Renderer* renderer, uint8_t mask) {
    DpState* d = dpState;
    if (__builtin_expect(d != nullptr && d->open != 0, 0) && !dpTwocamEnded((CtrRenderer*) renderer, d)) return false;
    if (__builtin_expect(d != nullptr && dpTwocamHeld(d, mask), 1))
        return true;
    return dpTwocamOpen((CtrRenderer*) renderer, d, mask, 0);
}

// The frame's dual cameras (their put depends on a draw's ink), its puts built first: -1 while they cannot be built
// (then every camera draw falls: CtrDrawpath_twocamUse refuses too). The adapter keeps the answer for the frame and
// asks a draw's ink only where its mask has one (CtrDrawpath_twocamUseInk), else CtrDrawpath_twocamUse.
int32_t CtrDrawpath_twocamDual(Renderer* renderer);
DP_TWOCAM_CODE int32_t CtrDrawpath_twocamDual(Renderer* renderer) {
    DpState* d = dpState;
    if (d == nullptr || !d->live || !d->tcOn) return -1;
    if (!d->tcBuilt && !dpTwocamBuild((CtrRenderer*) renderer, d)) return -1;
    return d->tcDual;
}

// The dual cameras of `mask` whose moved view holds a draw of ink `ink` and PC-pixel bounds `b` (the route without
// cameras' CtrPlaceDraw.ink and .bounds for it): a run's positions are grouped on it as lever1's sided runs are.
uint8_t CtrDrawpath_twocamIn(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b);
DP_TWOCAM_CODE uint8_t CtrDrawpath_twocamIn(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b) {
    (void) renderer;
    const DpState* d = dpState;
    return d != nullptr && d->tcBuilt ? dpTwocamInOf(d, (uint8_t) (d->tcDual & mask), ink, b) : 0;
}

// The cameras in `mask` for a draw of ink `ink` and PC-pixel bounds `b`: each dual camera whose moved view holds the
// ink takes its tcPutIn, every other camera its tcPut; the put dpWhereAt gives the draw's piece in the route without
// cameras.
bool CtrDrawpath_twocamUseInk(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b);
DP_TWOCAM_CODE bool CtrDrawpath_twocamUseInk(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b) {
    DpState* d = dpState;
    if (d == nullptr || !(d->tcBuilt || (d->live && d->tcOn && dpTwocamBuild((CtrRenderer*) renderer, d)))) return false;
    if (__builtin_expect(d->open != 0, 0) && !dpTwocamEnded((CtrRenderer*) renderer, d)) return false;
    uint8_t in = dpTwocamInOf(d, (uint8_t) (d->tcDual & mask), ink, b);
    if (__builtin_expect(d->setOn && d->tcMask == mask && d->tcIn == in && d->tcCustomN == 0 && d->tcSets == d->sets, 1)) return true;
    return dpTwocamOpen((CtrRenderer*) renderer, d, mask, in);
}

// The dual cameras of a custom set (cams, n) whose moved view holds a draw of ink `ink` and PC-pixel bounds `b`, as
// dpTwocamInOf for the frame's (ink 15 and bounds no side passes: every dual camera of the set).
uint8_t CtrDrawpath_twocamCustomIn(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b);
DP_TWOCAM_CODE uint8_t CtrDrawpath_twocamCustomIn(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b) {
    const DpState* d = dpState;
    uint8_t in = 0;
    for (uint32_t i = 0; d != nullptr && ink != 0 && n > i && TWOCAM_MAX > i; i++) {
        float v[8];
        const TwoCamCamera* c = &cams[i];
        if (!DP_TC_INKFREE && dpTwocamView((const CtrRenderer*) renderer, d, c, v) && dpTwocamDualAt(c, v) &&
            !dpOutOf(ink, b, v, (float) c->dx, (float) c->dy))
            in |= (uint8_t) (1u << i);
    }
    return in;
}

// Hunt #4 H3: open a custom moved/clipped camera set (for batched/RunAt draws whose placement overrides frame cameras),
// for a draw of ink `ink` and PC-pixel bounds `b` (0: unknown) as CtrDrawpath_twocamUseInk puts it: a dual camera
// whose moved view holds the ink is put by the viewport's corner (tcIn keeps which, with the cameras, as the set's
// key). Refuses cleanly (returns false, nothing changed) on top-panel side-margin clips (dpSide) or put refusal so
// pieces handle them.
bool CtrDrawpath_twocamUseCustom(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b);
DP_TWOCAM_CODE bool CtrDrawpath_twocamUseCustom(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b) {
    DpState* d = dpState;
    if (d == nullptr || n == 0 || n > DP_SET) return false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (__builtin_expect(d->open != 0, 0) && !dpTwocamEnded(r, d)) return false;
    uint8_t in = CtrDrawpath_twocamCustomIn(renderer, cams, n, ink, b);
    if (__builtin_expect(d->setOn && d->tcSets == d->sets && d->tcCustomN == n && d->tcIn == in &&
                             memcmp(d->tcCustom, cams, n * sizeof(TwoCamCamera)) == 0,
                         1))
        return true;
    BsGpu* g = bsGpu;
    if (!d->live || !d->tcOn || d->side == nullptr || g == nullptr || g->appTarget == nullptr || g->target == nullptr || !r->inFrame ||
        !r->gameProjection || r->base.runner == nullptr || r->boundSurface != r->base.runner->applicationSurfaceId || drawingBothEyes(r))
        return false;
    DpPut puts[DP_SET];
    uint32_t outN = 0;
    for (uint32_t i = 0; n > i; i++) {
        DpPut o;
        if (dpTwocamPut(r, d, &cams[i], (in >> i & 1u) != 0, &o) != 0 || dpSide(&o)) return false;
        if (o.clip[0] < o.clip[2] && o.clip[1] < o.clip[3]) puts[outN++] = o;
    }
    if (outN == 0) return false;
    dpTwocamInstall(r, d, g, puts, outN);
    d->tcMask = 0;
    d->tcIn = in;
    ctrTcSetIn = 0; // (a custom set is moved/clipped per placement: a tile past PC's view may show, so no L5 tile cull)
    d->tcCustomN = (uint8_t) n;
    memcpy(d->tcCustom, cams, n * sizeof(TwoCamCamera));
    return true;
}

// The cameras' set taken off (a draw to a surface, a clear: drawn as the game asked).
void CtrDrawpath_twocamClose(Renderer* renderer);
DP_TWOCAM_CODE void CtrDrawpath_twocamClose(Renderer* renderer) {
    DpState* d = dpState;
    if (d == nullptr) return;
    if (d->setOn && d->tcSets == d->sets) dpSetOff((CtrRenderer*) renderer, d);
    d->tcMask = 0;
    d->tcIn = 0;
    ctrTcSetIn = 0;
    d->tcCustomN = 0;
}

// The frame's counts, read and zeroed at its end: the cameras' set opened, and the put refusal that stopped them (a
// CTR_PLACE_NO_* reason, 0 none).
void CtrDrawpath_twocamTake(uint32_t out[2]);
DP_TWOCAM_CODE void CtrDrawpath_twocamTake(uint32_t out[2]) {
    DpState* d = dpState;
    out[0] = d != nullptr ? d->tcOpens : 0u;
    out[1] = d != nullptr ? d->tcRefused : 0u;
    ctrTcSetIn = 0;
    if (d == nullptr) return;
    d->tcOpens = 0;
    d->tcRefused = 0;
    d->tcOn = false;
}

// The ordinary drawpath retires the old set after flushing its batch.
// A temporary unshift in dpBatchSlow or during camera installation still uses dpSetUnshift.
static DP_TWOCAM_CODE void dpTwocamRetireSet(CtrRenderer* r, DpState* d) {
    dpSetUnshift(r, d);
    ctrTcSetIn = 0;
}

// The backend frame callback resets ownership even when the new frame stays with the composer.
static DP_TWOCAM_CODE DpState* dpTwocamFrameState(void) {
    DpState* d = dpGet();
    if (d != nullptr) ctrTcSetIn = 0;
    return d;
}

// The camera route's pre-pass: asked after beginDraw answered CTR_PLACE_PIECES,
// before the first piece call, it answers 0 only when the live loop (dpPiece, piece by piece, the game's call made
// after each EMIT) will refuse none of the pieces. Anything it cannot decide that way is a refusal here, so the
// adapter sends the frame to its full entries before any piece is drawn. Nothing is set and nothing counted.
// Per piece, as dpPiece answers it:
// - the draw path not live: NO_STATE; a latched refusal: that refusal; a listed draw (a set placed at the bracket):
//   0, since dpPiece's listed branch refuses none;
// - dpAsk's refusals (an op or a panel it does not know);
// - a move (dpPlaceMove): dpWhere's refusal; PANEL_WIDE's (dpSide and dpWide); with side puts (dpPlaceSides) only a
//   set over capacity (NO_CLIP) or a moved set without the game's projection (NO_X, or NO_Y with no x move);
//   else dpSet's: a top clip past the target's columns is NO_CLIP whatever path places it (the packet path only
//   takes a put inside its target). A non-empty put the projection carries refuses in dpShift without the game's
//   projection (NO_X, or NO_Y with no x move); taken as a refusal on either path (the packet path may not refuse it:
//   the pre-pass then sends a frame to its full entries that the live loop would have drawn, never the reverse);
// - an alpha piece (dpAlphaAsk, then dpPlace: dpWhere and dpSet, no side puts): the same dpSet answers;
// - the rest are refused here, with *undecided naming why (1 a kind held open from an earlier draw, whose `other`
//   may refuse; 2 the test's transform; 3 a replay, whose answer is the renderer's state after the call; 4 any other
//   kind: fill, group, transform; the camera producer makes none of them).
// `emitted` follows the live loop exactly (an EMIT is a non-empty put, a side put's rows included), because the
// next piece's kind depends on it (a replay under `once`).
// 0, with *at = n and *undecided = 0; else the refusal, with *at the piece's index.
enum { DP_TC_DECIDED, DP_TC_OPEN, DP_TC_XFORM, DP_TC_REPLAY, DP_TC_KIND };
static DP_TWOCAM_CODE uint32_t dpTcSet(const CtrRenderer* r, const DpPut* o, bool* emit) {
    int32_t x0 = o->clip[0] - o->ox, y0 = o->clip[1], x1 = o->clip[2] - o->ox, y1 = o->clip[3];
    if (0 > x0 || x1 > o->w) {
        if (o->panel == CTR_PLACE_TOP) return CTR_PLACE_NO_CLIP;
        if (0 > x0) x0 = 0;
        if (x1 > o->w) x1 = o->w;
    }
    if (0 > y0) y0 = 0;
    if (y1 > o->h) y1 = o->h;
    *emit = x0 < x1 && y0 < y1;
    if (*emit && !dpSame(o->a, dpNone, 6) && (!r->inFrame || !r->gameProjection)) return o->a[4] != 0.0f ? CTR_PLACE_NO_X : CTR_PLACE_NO_Y;
    return 0;
}
uint32_t CtrDrawpath_twocamSure(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n, uint32_t* at, uint32_t* undecided);
DP_TWOCAM_CODE uint32_t CtrDrawpath_twocamSure(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n, uint32_t* at, uint32_t* undecided) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    DpState* d = dpState;
    *at = 0;
    *undecided = DP_TC_DECIDED;
    if (d == nullptr || !d->live) return CTR_PLACE_NO_STATE;
    if (d->refused != 0) return d->refused;
    *at = n;
    if (d->listed) return 0;
    uint32_t emitted = d->emitted;
    for (uint32_t k = 0; n > k; k++) {
        const CtrPlacePiece* p = &pieces[k];
        *at = k;
        uint32_t why = d->open != 0 ? DP_TC_OPEN : d->xform != 0 ? DP_TC_XFORM : DP_TC_DECIDED;
        if (why != DP_TC_DECIDED) {
            *undecided = why;
            return CTR_PLACE_NO_STATE;
        }
        if (p->op == CTR_PLACE_PASS) continue;
        CtrPlacePiece edged;
        if (d->edge && p->panel == CTR_PLACE_BOTTOM && p->op == CTR_PLACE_TRANSLATE && 0.0f > p->m[5] && TOP_SCREEN_H > p->clip[3] &&
            (float) p->clip[3] == (float) TOP_SCREEN_H + p->m[5]) {
            edged = *p;
            edged.clip[3] = TOP_SCREEN_H;
            p = &edged;
        }
        uint32_t kind, got = dpAsk(p, d->once, emitted, &kind);
        if (got != CTR_PLACE_DONE) return got;
        if (kind != DP_MOVE && kind != DP_ALPHA) {
            *undecided = kind == DP_REPLAY ? DP_TC_REPLAY : DP_TC_KIND;
            return CTR_PLACE_NO_STATE;
        }
        DpPut o, m[DP_WIDE];
        uint32_t sides = 0;
        got = dpWhere(r, d, p, p->m[4], p->m[5], &o);
        if (got != 0) return got;
        bool emit = false;
        if (kind == DP_MOVE && dpSide(&o) && dpWide(r, d, &o, p->m[4], p->m[5], (p->flags & CTR_PLACE_WIDE_ROW) != 0, m, &sides) != 0)
            return CTR_PLACE_NO_CLIP;
        if (sides != 0) {
            // (dpPlaceSides: the main put's cut, the set's size, the game's projection for a moved put with pixels.)
            uint32_t cut, puts;
            got = dpSidesCan(r, &o, m, &sides, p->m[4], p->m[5], &cut, &puts);
            if (got != 0) return got;
            emit = puts != 0;
        } else {
            got = dpTcSet(r, &o, &emit);
            if (got != 0) return got;
        }
        if (emit) emitted++;
    }
    // These are the pieces dpPiece will receive, including any side cuts made since the bracket's move list.
    d->moveRefusal = 0;
    *at = n;
    return 0;
}

// A draw the cameras' set draws (CtrDrawpath_twocamUse, UseInk, UseCustom) has no brackets: its ink reaches a panel
// without dpBeginDraw, so a kind held open from an earlier draw (a faded run of GROUP pieces) is ended first, as
// dpPiece ends one before a piece of another kind (dpOthers), or the run's copies land over this draw's ink (G255:
// Asriel's faded body run shown at the frame's end over his eye, drawn after it). A show the run refuses ends every
// kind and is latched as dpBeginDraw latches a run ended at a draw outside it (d->refused, dpRefuse: the frame's
// refusal): false, and the caller falls.
static DP_TWOCAM_CODE bool dpTwocamEnded(CtrRenderer* r, DpState* d) {
    uint32_t got = dpOthers(r, d, DP_KINDS);
    if (CTR_PLACE_NO_GROUP > got) return true;
    for (uint32_t k = 0; DP_KINDS > k; k++)
        if (dpKinds[k].end != nullptr) dpKinds[k].end(r, d);
    d->refused = (uint8_t) dpRefuse(r, d, got);
    return false;
}

// A kind held open (the pre-pass's undecided 1) that the live loop ends before the draw's first piece whatever that
// piece is: a group run alone, which the draw is known to have no GROUP piece of (dpGroupDraw's
// `none`: a list without one, or a draw given as moves, as the camera producer's are). dpPiece then shows the run on
// the first piece (dpGroupAside false, dpOthers); this shows it now, the same way, so the pre-pass can decide the
// draw. A show the run refuses ends every kind and is latched (dpTwocamEnded), so the pre-pass answers it and the
// frame still falls. False, nothing done: another kind open, or a run that may take a piece of the draw.
// (G255: the battle box's border object, a move after an afterimage or writer run, sent 88 frames to full entries.)
bool CtrDrawpath_twocamSettle(Renderer* renderer);
DP_TWOCAM_CODE bool CtrDrawpath_twocamSettle(Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    const DpGroup* g = d != nullptr ? (const DpGroup*) d->blocks[DP_GROUP] : nullptr;
    if (g == nullptr || d->open != 1u << DP_GROUP || !g->open || !g->none || g->had) return false;
    (void) dpTwocamEnded(r, d);
    return true;
}

// The side-column fallback: the refusing top piece's clip cut into the panel columns the application
// target holds (bsPresent shows its 320 at columns ox..ox+w), both ends, so a clip wholly in a side column becomes an
// empty clip inside the target (dpSet's DP_EMPTY, not its NO_CLIP), as dpWide cuts the main put of a draw whose ink
// does not reach the side columns. Only that piece: a piece already admitted is never changed. True when the clip
// changed. The draw's ink in the side columns, if it has any there, is then not drawn: the adapter says so on an
// UNEXPECTED line.
bool CtrDrawpath_twocamSideCut(Renderer* renderer, CtrPlacePiece* p);
DP_TWOCAM_CODE bool CtrDrawpath_twocamSideCut(Renderer* renderer, CtrPlacePiece* p) {
    int32_t ox, w, h;
    if (p->panel != CTR_PLACE_TOP || dpPanelAt((const CtrRenderer*) renderer, CTR_PLACE_TOP, &ox, &w, &h) != 0) return false;
    int32_t lo = ox, hi = ox + w;
    int32_t c0 = p->clip[0] < lo ? lo : p->clip[0] > hi ? hi : p->clip[0];
    int32_t c2 = p->clip[2] > hi ? hi : p->clip[2] < lo ? lo : p->clip[2];
    if (c0 > c2) c2 = c0;
    if (c0 == p->clip[0] && c2 == p->clip[2]) return false;
    p->clip[0] = (int16_t) c0;
    p->clip[2] = (int16_t) c2;
    return true;
}

#ifdef CTRPORT_DRAWCHECK
// The draw check's records of a camera draw (diag/ctr_drawcheck.c, the format the backend's brackets write): its
// begin (DRWB) and its first piece (PIEC, answered EMIT: the call follows) before the call, at the vertex the call
// starts at; the later pieces (DONE: drawn by the set from the same vertices) and the end (DRWE) after it. A draw of
// no piece writes its begin and its end. `pieces` are the cameras as pieces: the effective transform (the camera's
// move, any per-draw override applied) in m, the clip each draws in.
void CtrDrawpath_twocamCheckBegin(Renderer* renderer, const CtrPlaceDraw* draw, const CtrPlacePiece* pieces);
DP_TWOCAM_CODE void CtrDrawpath_twocamCheckBegin(Renderer* renderer, const CtrPlaceDraw* draw, const CtrPlacePiece* pieces) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (d == nullptr) return;
    DP_CHECK_BEGIN(r, draw);
    if (draw->pieces == 0) return;
    d->how = DP_HOW_SET;
    DP_CHECK_PIECE(r, &pieces[0], CTR_PLACE_EMIT, DP_MOVE);
}
void CtrDrawpath_twocamCheckEnd(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n);
DP_TWOCAM_CODE void CtrDrawpath_twocamCheckEnd(Renderer* renderer, const CtrPlacePiece* pieces, uint32_t n) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (d == nullptr) return;
    d->how = DP_HOW_SET;
    for (uint32_t i = 1; n > i; i++) DP_CHECK_PIECE(r, &pieces[i], CTR_PLACE_DONE, DP_MOVE);
    DP_CHECK_END(r);
}
#endif

#if defined(CTRPORT_STRIPFRONT) && !defined(CTRPORT_DRAWCHECK)
#include "ctr_stripfront.h"
// A run of strips under the cameras' set (Neon): the calls the inner table's part
// entry `entry` would make for each strip, made from here with its checks taken once for the run. Taken only where
// `entry` is the renderer's own front:
// - bpDrawSpritePart moves nothing: no object's Draw event, or an object its list doesn't name (the list made); it then
//   calls e5x at x + 0, y + 0 (bonePieceDx's 0, which also zeroes bonePieceDyNow). The +0 is kept (-0 becomes +0).
// - e5xDrawSpritePart (bonegate's entry, or bp's next) returns without drawing only for an alpha whose byte is 0; else
//   it calls E5X_OPAQUE(ABQ(partDrawSprite)) with its own arguments, as each strip here does.
// Refused (false, nothing drawn or changed; the caller sends each strip to `entry`): any other entry (a wrapper such
// as the border's fbrPart), a listed object's Draw event or the list not made yet, an alpha whose byte is 0.
//
// L6b (how & CTR_TC_L6B, the inlined form): where the run takes the part way of partDrawSprite for every
// strip (dpL6bRun), each strip's partDrawSprite, partEmit and, for one across tiles, seamEmitRegion and emitPageTiles
// are made here with the run's checks taken once: the same tests, stamps, seam questions and quads, in the same order.
// A strip on one tile goes to partEmit itself. Across tiles, each tile's part comes from emitPageTiles' own arithmetic
// as the console's GCC compiles it there (seamTiles' recipe, pinned), and a tile the placed view cannot show is
// dropped by utkOutside (quadOutsideView's answer for an upright rectangle, which it asks for any other quad) before
// its texture coordinates are made. Anything else goes to the strip's own call. With how & CTR_TC_L6B_CHECK (lab): each
// strip goes to its own call, and L6b's quads for each one across tiles are made after it and compared, bit for bit
// and in order, with what the call put in the batch. out (CTR_TC_L6B_OUT counts, added to): [0] runs L6b took, its
// strips [1] across tiles (L6b's loop), [2] to partEmit, [3] to their own call (corners not finite), [4] culled whole,
// [5] drawn from a seam copy; the check's strips [6] compared, [7] differing, [8] incomparable (batch data unavailable); runs
// dpL6bRun refused, by dpL6bWhy's class [9 + class]; [16] runs that took L6b with fractional input alpha; incomparable
// causes [17] ring wrap or flush, [18] quad limit, [19] unaligned batch, [20] missing texture; L6 dispatch refusals
// [21] unsupported entry, [22] zero alpha byte, [23] unready bone piece list, [24] listed bone piece object.
#define CTR_TC_L6B 1u
#define CTR_TC_L6B_CHECK 2u
#define CTR_TC_L6B_HOOK 4u
#define CTR_TC_L6B_OUT 25
#if defined(SEAM_COPY) && defined(UTPART_SHARE_UTK) && defined(ENABLE_WAD16) && !defined(ENABLE_WAD17) && !defined(CTRPORT_RENDER_TIMING) && \
    !defined(CTRPORT_SEAM_CHECK) && defined(CTRPORT_DRAWPATH)
#define DP_L6B 1
typedef struct {
    float x[4], y[4], u0, v0, u1, v1;
    const C3D_Tex* tex;
} DpL6bQuad;
#define DP_L6B_QUADS 16

// ABQ(partDrawSprite) quantizes fractional alpha before the part renderer sees it.
static DP_TWOCAM_CODE __attribute__((optimize("no-fast-math"))) float dpL6bAbq(float alpha) {
    if (!(alpha > 0.0f) || alpha >= 1.0f) return alpha;
    uint32_t k = (uint32_t) (alpha * 255.0f);
    float q = ((float) k + 0.25f) / 255.0f;
    if (alpha < 0.55f && q >= 0.55f) {
        uint32_t bits = 0x3f0cccccu;
        memcpy(&q, &bits, sizeof q);
    }
    return q;
}

// Whether partDrawSprite takes the part way for every strip of the run (no angle, effect, palette, Smart's full way,
// magnifier, recording; a data page whose layout is known), with ABQ's alpha already applied in a hook run, nothing
// pending from a palette and no pattern kept. Its page and item to *page and *item.
static inline __attribute__((always_inline)) bool dpL6bRun(CtrRenderer* r, int32_t tpagIndex, float alpha, bool hook, CtrPage** page,
                                                           TexturePageItem** item) {
    DataWin* dw = r->base.dataWin;
    if (!(alpha >= 1.0f) && (!hook || makeColor(0, alpha).a == 0)) return false;
    if (r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->palNextB != nullptr || r->smart.emitting ||
        r->magnifier.active || recordingSurface(r) != nullptr || 0 > tpagIndex || (uint32_t) tpagIndex >= r->originalTpagCount ||
        (uint32_t) tpagIndex >= dw->tpag.count)
        return false;
    uint8_t known = r->smart.itemState != nullptr ? r->smart.itemState[tpagIndex] : 0;
    if (r->smart.active && !(known != 0 && (known & ITEM_FINE) == 0)) return false;
    TexturePageItem* tpag = &dw->tpag.items[tpagIndex];
    if (0 > tpag->texturePageId || (uint32_t) tpag->texturePageId >= r->textures.pageCount) return false;
    CtrPage* p = &r->textures.pages[tpag->texturePageId];
    if (!p->layoutKnown || (0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version))
        return false;
    *page = p;
    *item = tpag;
    return true;
}

// Why dpL6bRun refused a run (lab count, only after a refusal; its tests in its order, the first that fails): 0 alpha
// under 1, 1 a palette's next texture pending, 2 the renderer's state (an effect, palette, Smart emitting, magnifier,
// recording, an item outside the data's), 3 Smart on with the item not yet classified, 4 Smart's fine item, 5 the page
// unknown or its layout not known, 6 the bound surface's kept pattern.
static DP_TWOCAM_CODE uint32_t dpL6bWhy(CtrRenderer* r, int32_t tpagIndex, float alpha, bool hook) {
    if (!(alpha >= 1.0f) && (!hook || makeColor(0, alpha).a == 0)) return 0;
    if (r->palNextB != nullptr) return 1;
    DataWin* dw = r->base.dataWin;
    if (r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.emitting || r->magnifier.active || recordingSurface(r) != nullptr ||
        0 > tpagIndex || (uint32_t) tpagIndex >= r->originalTpagCount || (uint32_t) tpagIndex >= dw->tpag.count)
        return 2;
    uint8_t known = r->smart.itemState != nullptr ? r->smart.itemState[tpagIndex] : 0;
    if (r->smart.active && known == 0) return 3;
    if (r->smart.active && (known & ITEM_FINE) != 0) return 4;
    TexturePageItem* tpag = &dw->tpag.items[tpagIndex];
    if (0 > tpag->texturePageId || (uint32_t) tpag->texturePageId >= r->textures.pageCount || !r->textures.pages[tpag->texturePageId].layoutKnown)
        return 5;
    return 6;
}

// seamEmitRegion's and seamEmitRegionAsked's questions for a region across tiles of a many-tile page, in their order,
// for a uniform colour whose alpha is not 0: true when the draw was made from a copy (seamDraw).
static inline __attribute__((always_inline)) bool dpL6bSeam(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                                                            const float* px, const float* py, const CtrColor* c) {
    union {
        float f;
        uint32_t u;
    } x0 = {sx0}, y0 = {sy0}, x1 = {sx1}, y1 = {sy1};
    uint32_t key = (uint32_t) page ^ x0.u ^ (y0.u >> 15 | y0.u << 17) ^ (x1.u >> 7 | x1.u << 25) ^ (y1.u >> 23 | y1.u << 9);
    if (!CtrSeam_worthAsking(r->frame, key)) return false;
    int32_t tw = page->tileW, th = page->tileH;
    if (CtrSeam_knownNoFit(r->frame) || !(0 < tw && 0 < th && (tw & (tw - 1)) == 0 && (th & (th - 1)) == 0)) return false;
    int32_t ix0 = (int32_t) sx0, iy0 = (int32_t) sy0, ix1 = (int32_t) sx1, iy1 = (int32_t) sy1;
    if ((ix0 ^ ix1) < tw && (iy0 ^ iy1) < th) {
        CtrSeam_noCopy(r->frame);
        return false;
    }
    if (!CtrSeam_demand(ix0 < ix1 ? ix0 : ix1, iy0 < iy1 ? iy0 : iy1)) return false;
    union {
        uint32_t u;
        float f;
    } rw = {(uint32_t) (127 - __builtin_ctz((unsigned) tw)) << 23}, rh = {(uint32_t) (127 - __builtin_ctz((unsigned) th)) << 23};
    float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
    float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
    int32_t tx0 = (int32_t) (minX * rw.f), tx1 = (int32_t) ((maxX - 0.001f) * rw.f);
    int32_t ty0 = (int32_t) (minY * rh.f), ty1 = (int32_t) ((maxY - 0.001f) * rh.f);
    bool may = (tx0 != tx1 || ty0 != ty1) && 1 >= tx1 - tx0 && 1 >= ty1 - ty0 && 0.0f <= minX && 0.0f <= minY && page->tilesX > tx0 &&
               page->tilesY > ty0 && (tx0 == tx1 || (float) (tw - 1) > maxX - minX) && (ty0 == ty1 || (float) (th - 1) > maxY - minY);
    if (may) {
        const CtrTile* t = &page->tiles[ty0 * page->tilesX + tx0];
        may = CTR_SEAM_MIXED_ON || !(t->valid && (t->format == CTR_TILE_RGBA8 || t->format == CTR_TILE_RGB8));
    }
    if (!may) {
        CtrSeam_noCopy(r->frame);
        return false;
    }
    if (sx1 == sx0 || sy1 == sy0) return false;
    const SeamCopy* k = seamLookup(r, page, minX, minY, maxX, maxY);
    if (k == nullptr) return false;
    seamDraw(r, k, page, sx0, sy0, sx1, sy1, px, py, c);
    return true;
}

// emitPageTiles' loop for tiles tx0..tx1 x ty0..ty1 (its range, loaded) of region [sx0, sx1) x [sy0, sy1) onto px/py
// in uniform colour c, no palette: each tile's quad as seamTiles makes it (emitPageTiles' compiled arithmetic), those
// the view cannot show (cull: CTR_TILE_CULL) dropped, the rest put in the batch as emitQuad does, or noted in rec.
static inline __attribute__((always_inline)) int32_t dpL6bTiles(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                                                               int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1, const float* px,
                                                               const float* py, CtrColor c, bool cull, DpL6bQuad* rec) {
    float tileW = (float) page->tileW;
    float tileH = (float) page->tileH;
    float w = sx1 - sx0;
    float h = sy1 - sy0;
    float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
    float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
    float rw = 1.0f / w, rh = 1.0f / h, rtw = 1.0f / tileW, rth = 1.0f / tileH;
    SEAM_PIN(rw);
    SEAM_PIN(rh);
    SEAM_PIN(rtw);
    SEAM_PIN(rth);
    int32_t n = 0;
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) continue;
            float ox = (float) tx * tileW, oy = (float) ty * tileH;
            float cx0 = ox, cx1 = ox + tileW, cy0 = oy, cy1 = oy + tileH;
            if (cx0 < minX) cx0 = minX;
            if (cx1 > maxX) cx1 = maxX;
            if (cy0 < minY) cy0 = minY;
            if (cy1 > maxY) cy1 = maxY;
            if (cx0 >= cx1 || cy0 >= cy1) continue;
            float s0 = (cx0 - sx0) * rw, s2 = (cx1 - sx0) * rw, s1 = (cy0 - sy0) * rh, s3 = (cy1 - sy0) * rh;
            SEAM_PIN(s0);
            SEAM_PIN(s1);
            SEAM_PIN(s2);
            SEAM_PIN(s3);
            float qx[4], qy[4];
            seamPosition(px, py, s0, s1, &qx[0], &qy[0]);
            seamPosition(px, py, s2, s1, &qx[1], &qy[1]);
            seamPosition(px, py, s2, s3, &qx[2], &qy[2]);
            seamPosition(px, py, s0, s3, &qx[3], &qy[3]);
            if (cull && utkOutside(r, qx, qy)) continue;
            float dx = sx0 - ox, dy = sy0 - oy;
            SEAM_PIN(dx);
            SEAM_PIN(dy);
            float p0 = w * s0, p2 = w * s2, p1 = h * s1, p3 = h * s3;
            SEAM_PIN(p0);
            SEAM_PIN(p1);
            SEAM_PIN(p2);
            SEAM_PIN(p3);
            float a0 = dx + p0, a2 = dx + p2, a1 = dy + p1, a3 = dy + p3;
            SEAM_PIN(a0);
            SEAM_PIN(a1);
            SEAM_PIN(a2);
            SEAM_PIN(a3);
            float u0 = a0 * rtw, u1 = a2 * rtw, v0 = a1 * rth, v1 = a3 * rth;
            if (rec != nullptr) {
                if (DP_L6B_QUADS > n) {
                    DpL6bQuad* o = &rec[n];
                    memcpy(o->x, qx, sizeof(qx));
                    memcpy(o->y, qy, sizeof(qy));
                    o->u0 = u0, o->v0 = v0, o->u1 = u1, o->v1 = v1;
                    o->tex = CtrTextures_drawTex(tile);
                }
                n++;
                continue;
            }
            bool multiSafe = v0 >= MULTI_MIN_V && v1 >= MULTI_MIN_V && 1.0f >= v0 && 1.0f >= v1;
            CtrVertex* v = reserveBatch(r, CtrTextures_drawTex(tile), 6, multiSafe, 1);
            if (v != nullptr) {
                float z = r->vertexZ;
                setVertex(&v[0], qx[0], qy[0], z, u0, v0, c);
                setVertex(&v[1], qx[1], qy[1], z, u1, v0, c);
                setVertex(&v[2], qx[2], qy[2], z, u1, v1, c);
                if (r->batchQuads) {
                    setVertex(&v[3], qx[3], qy[3], z, u0, v1, c);
                } else {
                    setVertex(&v[3], qx[0], qy[0], z, u0, v0, c);
                    setVertex(&v[4], qx[2], qy[2], z, u1, v1, c);
                    setVertex(&v[5], qx[3], qy[3], z, u0, v1, c);
                }
            }
            r->palNextB = nullptr;
            n++;
        }
    }
    return n;
}

// The l6b compare's text and triangle corners are the two-camera area's (.rodata_twocam), not the renderer's .rodata
// and its merged strings: an anchored constant or pooled string of camera code there moved the warm functions' data
// (the corners' 8 B shifted selfTestSmart's and CtrRenderer_selfTest's anchor offsets).
#define DP_TWOCAM_RODATA __attribute__((section(".rodata_twocam")))
static const char dpL6bVertexDiff[] DP_TWOCAM_RODATA =
    "l6b-diff frame=%u strip=%u quad=%u vertex=%u field=%c stock=%08x batch=%08x\n";
static const char dpL6bCountDiff[] DP_TWOCAM_RODATA = "l6b-diff frame=%u strip=%u stock-vertices=%u batch-vertices=%u\n";
static const char dpL6bFields[] DP_TWOCAM_RODATA = "xyzuvrgba";
static const uint8_t dpL6bTriangleCorners[] DP_TWOCAM_RODATA = { 0, 1, 2, 0, 2, 3 };

static DP_TWOCAM_CODE bool dpL6bSame(const CtrVertex* v, const CtrVertex* expected, uint32_t frame, uint32_t strip,
                                    uint32_t quad, uint32_t vertex) {
    const uint32_t stock[] = { floatBits(v->x), floatBits(v->y), floatBits(v->z), floatBits(v->u), floatBits(v->v),
                               v->r, v->g, v->b, v->a };
    const uint32_t batch[] = { floatBits(expected->x), floatBits(expected->y), floatBits(expected->z), floatBits(expected->u),
                               floatBits(expected->v), expected->r, expected->g, expected->b, expected->a };
    bool same = true;
    for (uint32_t i = 0; i < sizeof stock / sizeof stock[0]; i++) {
        if (stock[i] == batch[i]) continue;
        logInfo(dpL6bVertexDiff, frame, strip, quad, vertex, dpL6bFields[i], stock[i], batch[i]);
        same = false;
    }
    return same;
}

// Compare every field in every vertex, including the repeated triangle corners.
static DP_TWOCAM_CODE bool dpL6bSameQuads(CtrRenderer* r, uint32_t from, const DpL6bQuad* rec, int32_t n, CtrColor c,
                                         const uint8_t* units, uint32_t strip) {
    uint32_t frame = r->base.runner->frameCount;
    uint32_t stride = r->batchQuads ? 4u : 6u;
    float disparity = depthDisparity(r);
    bool same = true;
    uint32_t at = from;
    for (int32_t i = 0; n > i; i++) {
        const DpL6bQuad* q = &rec[i];
        float z = disparity + MULTI_UNIT_Z * (float) units[i];
        for (uint32_t j = 0; stride > j && r->vertexCount > at; j++, at++) {
            uint32_t k = stride == 4 ? j : dpL6bTriangleCorners[j];
            float u = k == 1 || k == 2 ? q->u1 : q->u0;
            float v = k >= 2 ? q->v1 : q->v0;
            CtrVertex expected;
            setVertex(&expected, q->x[k], q->y[k], z, u, v, c);
            if (!dpL6bSame(&r->vertices[at], &expected, frame, strip, (uint32_t) i, j)) same = false;
        }
    }
    if (r->vertexCount - from != (uint32_t) n * stride) {
        logInfo(dpL6bCountDiff, frame, strip, r->vertexCount - from, (uint32_t) n * stride);
        same = false;
    }
    return same;
}

// A live batch supplies the primitive layout and texture-unit assignments.
// If that metadata was flushed or the stock path used a seam texture, the
// ordinary tile records cannot prove the vertices. Never disregard a UV diff.
static DP_TWOCAM_CODE void dpL6bCompare(CtrRenderer* r, uint32_t from, uint32_t ring, const DpL6bQuad* rec,
                                       int32_t n, CtrColor c, uint32_t strip, uint32_t* out) {
    if (from > r->vertexCount || r->vertexCount - r->vertexUsed != ring) {
        out[8]++;
        out[17]++;
        return;
    }
    if (DP_L6B_QUADS < n) {
        out[8]++;
        out[18]++;
        return;
    }
    if (r->batchStart > from) {
        uint32_t aligned = (from + 3u) & ~3u;
        if (r->batchQuads && r->batchStart == aligned) from = aligned;
        else {
            out[8]++;
            out[19]++;
            return;
        }
    }
    uint8_t units[DP_L6B_QUADS];
    for (int32_t i = 0; n > i; i++) {
        uint32_t unit = 0;
        while (r->batchTexCount > unit && r->batchTexes[unit] != rec[i].tex) unit++;
        if (unit == r->batchTexCount) {
            out[8]++;
            out[20]++;
            return;
        }
        units[i] = (uint8_t) unit;
    }
    out[6]++;
    if (!dpL6bSameQuads(r, from, rec, n, c, units, strip)) out[7]++;
}

// The run (dpL6bRun took it): each strip as partDrawSprite's part way makes it (see above). out[0] is set by the caller.
static DP_TWOCAM_CODE void dpL6bStrips(CtrRenderer* r, CtrPage* page, const TexturePageItem* tpag, int32_t tpagIndex, const CtrStripPart* parts,
                                      uint32_t n, bool bp, float zero, uint32_t color, float alpha, float qAlpha, bool check, bool hook,
                                      __typeof__(&partDrawSprite) part, uint32_t* out) {
    CtrColor c = makeColor(color, qAlpha);
    CtrColor cs[4] = {c, c, c, c};
    float tileW = (float) page->tileW;
    float tileH = (float) page->tileH;
    bool pow2 = page->tileW > 0 && page->tileH > 0 && (page->tileW & (page->tileW - 1)) == 0 && (page->tileH & (page->tileH - 1)) == 0;
    float rtw = hook && pow2 ? 1.0f / tileW : 0.0f, rth = hook && pow2 ? 1.0f / tileH : 0.0f;
    bool cull = CTR_TILE_CULL(r);
    for (uint32_t j = 0; n > j; j++) {
        const CtrStripPart* q = &parts[j];
        float x = bp ? q->x + zero : q->x, y = bp ? q->y + zero : q->y;
        uint32_t from = r->vertexCount;
        uint32_t ring = from - r->vertexUsed;
        if (check) part(&r->base, tpagIndex, q->sx, q->sy, q->sw, q->sh, x, y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
        float px[4] = {x, x + q->sw * q->xs, x + q->sw * q->xs, x};
        float py[4] = {y, y, y + q->sh * q->ys, y + q->sh * q->ys};
        if (partOutside(r, px, py)) {
            if (!check) page->lastUsedFrame = r->textures.frame;
            out[4]++;
            continue;
        }
        float sx0 = tpag->sourceX + q->sx, sy0 = tpag->sourceY + q->sy;
        float sx1 = sx0 + q->sw, sy1 = sy0 + q->sh;
        // Match the rounded endpoints passed to the out-of-line tile emitter.
        SEAM_PIN(sx1);
        SEAM_PIN(sy1);
        float sum = sx0 + sy0 + sx1 + sy1;
        if (!(sum - sum == 0.0f)) {
            if (!check) part(&r->base, tpagIndex, q->sx, q->sy, q->sw, q->sh, x, y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
            out[3]++;
            continue;
        }
        if (!check) page->lastUsedFrame = r->textures.frame;
        // utkTilePart's answer: tiles across (emitPageTiles' range), else partEmit's own way.
        float w = sx1 - sx0, h = sy1 - sy0;
        int32_t tx0 = 0, ty0 = 0, tx1 = -1, ty1 = -1;
        if ((page->tilesX != 1 || page->tilesY != 1) && w != 0.0f && h != 0.0f) {
            float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
            float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
            if (hook && pow2) {
                tx0 = (int32_t) (minX * rtw), tx1 = (int32_t) ((maxX - 0.001f) * rtw);
                ty0 = (int32_t) (minY * rth), ty1 = (int32_t) ((maxY - 0.001f) * rth);
            } else {
                tx0 = (int32_t) (minX / tileW), tx1 = (int32_t) ((maxX - 0.001f) / tileW);
                ty0 = (int32_t) (minY / tileH), ty1 = (int32_t) ((maxY - 0.001f) / tileH);
            }
            if (0 > tx0) tx0 = 0;
            if (0 > ty0) ty0 = 0;
            if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
            if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
        }
        if (tx0 > tx1 || ty0 > ty1 || (tx0 == tx1 && ty0 == ty1)) {
            if (!check) partEmit(r, page, sx0, sy0, sx1, sy1, px, py, cs);
            out[2]++;
            continue;
        }
        float gx[4], gy[4];
        const float* qx = px;
        const float* qy = py;
        if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) qx = gx, qy = gy;
        out[1]++;
        if (check) {
            DpL6bQuad rec[DP_L6B_QUADS];
            int32_t k = dpL6bTiles(r, page, sx0, sy0, sx1, sy1, tx0, ty0, tx1, ty1, qx, qy, c, cull, rec);
            dpL6bCompare(r, from, ring, rec, k, c, j, out);
            continue;
        }
        if (dpL6bSeam(r, page, sx0, sy0, sx1, sy1, qx, qy, cs)) {
            out[5]++;
            continue;
        }
        bool settled = hook;
        for (int32_t ty = ty0; settled && ty1 >= ty; ty++) {
            const CtrTile* tile = &page->tiles[ty * page->tilesX + tx0];
            for (int32_t tx = tx0; tx1 >= tx; tx++, tile++) {
                if (partTileDone(r, tile)) continue;
                settled = false;
                break;
            }
        }
        if (!settled) CtrTextures_ensureTilesBut(&r->textures, page, tx0, ty0, tx1, ty1, 0);
        dpL6bTiles(r, page, sx0, sy0, sx1, sy1, tx0, ty0, tx1, ty1, qx, qy, c, cull, nullptr);
    }
}
#endif

bool CtrDrawpath_twocamStrips(Renderer* renderer, __typeof__(((RendererVtable*) 0)->drawSpritePart) entry, int32_t tpag,
                              const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha, uint32_t how, uint32_t* out);
DP_TWOCAM_CODE bool CtrDrawpath_twocamStrips(Renderer* renderer, __typeof__(((RendererVtable*) 0)->drawSpritePart) entry, int32_t tpag,
                                             const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha, uint32_t how,
                                             uint32_t* out) {
#ifdef CTRPORT_ASG_PROBE
    __typeof__(entry)* CtrAsgprobe_partSlot(__typeof__(entry));
    __typeof__(entry)* slot = CtrAsgprobe_partSlot(entry);
    const bool probed = slot != nullptr;
    // Ask what the native admission would have done. The wrapped call still refuses below, before modifying renderer state.
    if (probed) entry = *slot;
#else
    const bool probed = false;
#endif
    bool bp = false;
#if defined(ENABLE_WAD16)
    bp = entry == bpDrawSpritePart;
#endif
    if (!bp && entry != e5xDrawSpritePart) {
        out[21]++;
        return false;
    }
    if (makeColor(0, alpha).a == 0) {
        out[probed ? 21 : 22]++;
        return false;
    }
#if defined(ENABLE_WAD16)
    if (bp) {
        const VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
        const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
        if (inst != nullptr && vm->currentEventType == EVENT_DRAW) {
            if (bonePieceObj[0] == -2) {
                out[probed ? 21 : 23]++;
                return false;
            }
            for (int32_t i = 0; BONEPULSE_OBJECTS > i && 0 <= inst->objectIndex; i++) {
                if (inst->objectIndex == bonePieceObj[i]) {
                    out[probed ? 21 : 24]++;
                    return false;
                }
            }
        }
        if (!probed) bonePieceDyNow = 0.0f;
    }
#endif
#ifdef CTRPORT_ASG_PROBE
    if (probed) {
        void CtrAsgprobe_stripPreempted(int32_t frame);
        CtrAsgprobe_stripPreempted(renderer->runner->frameCount);
        out[21]++;
        return false;
    }
#endif
    float zero = 0.0f;
    __asm__("" : "+r"(zero)); // bp's +0, which -ffast-math would fold away
    __typeof__(&partDrawSprite) part = E5X_OPAQUE(ABQ(partDrawSprite));
#if defined(DP_L6B)
    CtrPage* page;
    TexturePageItem* item;
    if ((how & CTR_TC_L6B) != 0) {
        bool hook = (how & CTR_TC_L6B_HOOK) != 0;
        float qAlpha = hook ? dpL6bAbq(alpha) : alpha;
        if (dpL6bRun((CtrRenderer*) renderer, tpag, qAlpha, hook, &page, &item)) {
            out[0]++;
            out[16] += alpha > 0.0f && alpha < 1.0f;
            dpL6bStrips((CtrRenderer*) renderer, page, item, tpag, parts, n, bp, zero, color, alpha, qAlpha,
                        (how & CTR_TC_L6B_CHECK) != 0, hook, part, out);
            return true;
        }
        out[9 + dpL6bWhy((CtrRenderer*) renderer, tpag, qAlpha, hook)]++;
    }
#else
    (void) how, (void) out;
#endif
    for (uint32_t j = 0; n > j; j++) {
        const CtrStripPart* q = &parts[j];
        float x = q->x, y = q->y;
        if (bp) x = x + zero, y = y + zero;
        part(renderer, tpag, q->sx, q->sy, q->sw, q->sh, x, y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
    }
    return true;
}
#endif

#if defined(CTRPORT_M0B)
// ---[ The put fix's quick ink (diag/ctr_twocam_quick.h) ]---
// A whole sprite draw's outer PC box without CtrRenderer_m0bDrawPC: CTR_TCQ_TAKEN and pc, or the reason DrawPC must be
// asked. Every condition DrawPC refuses on is a reason here, as DrawPC tests it or wider, so a TAKEN box is only ever
// one DrawPC would also give a box for, and holds that box (ctr_twocam_quick.h). Only reads the renderer.
#include "../diag/ctr_twocam_quick.h"
#ifndef ENABLE_WAD17
bool Pixgrid_takes(int32_t tpagIndex);
#endif
// memo (a run group's, CtrTcqMemo in ctr_twocam_quick.h; null outside one): a kept ask of the same item, arguments and
// alpha side takes the kept rows, item rectangle and view; any other is asked whole and, TAKEN, kept. One ctrTcqBox
// call serves both, so it stays inlined.
uint32_t CtrDrawpath_twocamQuickPC(Renderer* renderer, int32_t item, float x, float y, const float* f, float alpha, float* pc,
                                   CtrTcqMemo* memo);
// The quick asks for a part and the edge settle are in their own late area, .text_camdraw (late_reserve.ld's
// post-camera areas), not the camera area.
#define DP_CAMDRAW_CODE __attribute__((noinline, section(".text_camdraw")))
static inline __attribute__((always_inline)) bool dpTcqSame(const CtrTcqMemo* memo, int32_t item, const float* f, float alpha) {
    if (!memo->live || memo->item != item || memo->lit != (alpha > 0.0f)) return false;
    for (int k = 0; 5 > k; k++) { // (by the bits: a zero's sign is an argument too)
        union {
            float f;
            uint32_t u;
        } a = { f[k] }, b = { memo->f[k] };
        if (a.u != b.u) return false;
    }
    return true;
}
// smartPerDrawState's test (ctr_renderer.c), spelled again here: a call of that function from this file takes it out
// of line in the renderer's own callers, which hold it inlined, and that moves warm code. test_camdraw_quick.py asks
// the two the same states.
static inline __attribute__((always_inline)) bool dpTcqPerDraw(const CtrRenderer* r) {
    const BlendFactors* f = &r->base.blendFactors;
    return r->blendEnable && r->blendMode == bm_normal && f->src == bm_src_alpha && f->dst == bm_inv_src_alpha && r->shaderFx == SHADER_FX_NONE &&
           r->palKind == PAL_NONE;
}
// The whole ask: every DrawPC refusal as a reason, else TAKEN with what the box reads (the rows p, the item rectangle tr,
// the view's width and height). part: null for a whole sprite draw (f its origin, scale and angle); else the draw is
// the item's part sx, sy, sw, sh, upright (f: 0, 0, xs, ys, 0), and tr is not written (ctrTcqPart reads the part).
static inline __attribute__((always_inline)) uint32_t dpTcqWhole(Renderer* renderer, int32_t item, const float* part, const float* f, float alpha,
                                                                 float* p, float* tr, float* view) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    // m0bDrawPixels (ctr_renderer.c:35872-35879): the frame, the game's projection, the item, the application
    // surface bound whole, one eye, no window or edge cut, the engine's projection known.
    if (!r->inFrame || !r->gameProjection || renderer->runner == nullptr || renderer->dataWin == nullptr || item < 0 ||
        (uint32_t) item >= r->originalTpagCount || (uint32_t) item >= renderer->dataWin->tpag.count || (uint32_t) r->boundSurface >= r->surfaceCount ||
        r->boundSurface != renderer->runner->applicationSurfaceId || drawingBothEyes(r) || boundWindow(r) != nullptr ||
        (r->edgeCut.live && (r->edgeCut.ax != 1.0f || r->edgeCut.ay != 1.0f)) || !r->m0bEngineProjectionKnown)
        return CTR_TCQ_STATE;
    const CtrSurface* app = &r->surfaces[r->boundSurface];
    if (r->viewport.x != 0 || r->viewport.y != 0 || r->viewport.w != app->width || r->viewport.h != app->height) return CTR_TCQ_STATE;
    // m0bSpritePixels (35727-35732) under the engine's matrix (m0bDrawPixels installs it, 35882-35890): a plain 2D
    // projection; no shader effect, palette, magnifier, Smart emission, recording or snap item; a sized item.
    const C3D_Mtx* gp = &r->m0bEngineProjection;
    if (gp->r[0].z != 0.0f || gp->r[1].z != 0.0f || gp->r[3].x != 0.0f || gp->r[3].y != 0.0f || gp->r[3].z != 0.0f || gp->r[3].w != 1.0f)
        return CTR_TCQ_PROJECTION;
    const TexturePageItem* t = &renderer->dataWin->tpag.items[item];
    if (r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->magnifier.active || r->smart.emitting || recordingSurface(r) != nullptr ||
        r->snapItem.tpag >= 0 || !t->sourceWidth || !t->sourceHeight)
        return CTR_TCQ_STATE;
#ifndef ENABLE_WAD17
    if (part == nullptr && Pixgrid_takes(item)) return CTR_TCQ_PIXGRID; // (35734)
#endif
    float angle = f[4];
    if (part == nullptr && angle == 0.0f && (fabsf(f[2]) > 2.5f || fabsf(f[3]) > 2.5f)) return CTR_TCQ_SCALE; // (35736-35737, wider: any boxedge)
    // (a part that leaves its item: m0bSpritePixels' own test)
    if (part != nullptr && !(part[0] >= 0 && part[1] >= 0 && part[2] > 0 && part[3] > 0 && part[0] + part[2] <= (float) t->sourceWidth &&
                             part[1] + part[3] <= (float) t->sourceHeight))
        return CTR_TCQ_STATE;
    // Smart (m0bSpritePixels' fine branch): DrawPC refuses an item it has no verdict for, whose page layout or ink is not
    // known, or whose clean copy is still to be made (wider than DrawPC: whatever the draw's texel side and the item's
    // ink). As DrawPC, only under smartPerDrawState (dpTcqPerDraw), which its branch needs, and a clean copy is still to
    // be made only while no copy of the item is resident (DrawPC's own loop: a resident copy is the fine path, which
    // the box holds).
    if (r->smart.active && alpha > 0.0f && dpTcqPerDraw(r)) {
        uint8_t verdict = r->smart.itemState != nullptr ? r->smart.itemState[item] : 0;
        if (verdict == 0) return CTR_TCQ_SMART;
        if ((verdict & ITEM_FINE) != 0) {
            if ((uint32_t) t->texturePageId >= r->textures.pageCount || !r->textures.pages[t->texturePageId].layoutKnown || r->smart.itemInk == nullptr)
                return CTR_TCQ_SMART;
            if ((verdict & ITEM_CLEAN) == 0 && (verdict & ITEM_BLACKEN) != 0) {
                bool resident = false;
                for (int32_t i = 0; r->smart.copyCount > i; i++) resident = resident || r->smart.copies[i].tpag == item;
                if (!resident) return CTR_TCQ_COLD;
            }
        }
    }
    // drawSymmetric (m0bSpritePixels' `sym`): an item it may step whose verdict is not known yet (wider than DrawPC:
    // whatever the grid map and the quad's corners). As DrawPC: a whole sprite only, and never while the grid is held
    // or the filter is linear. An upright draw whose width on the surface is not the item's is no step either (the
    // grid map's kx is this matrix's, or 0 with the columns off): DrawPC's test is 0.001 of a surface pixel on the
    // corners' difference, this one a quarter pixel on the arguments' product, and the corners' rounding is under 0.05
    // of a pixel for a draw the box's range passes while the matrix's offset, the origin's reach and the width stay
    // under the limits below (each rounding is at most an ulp of a value under 131072 surface pixels, 1/128).
    if (part == nullptr && r->grid.pick && t->sourceWidth >= 4 && (t->sourceWidth & 1) == 0 && t->sourceWidth == t->targetWidth &&
        t->sourceHeight == t->targetHeight && (r->symState == nullptr || r->symState[item] == 0)) {
        bool linear = r->filterOverride != 0 ? r->filterOverride == FILTER_LINEAR : r->base.texFilter;
        float kx = gp->r[0].x * 0.5f * (float) r->viewport.w;
        float wide = fabsf(f[2] * (float) t->targetWidth * kx);
        bool other = angle == 0.0f && 100000.0f > fabsf((gp->r[0].w + 1.0f) * 0.5f * (float) r->viewport.w) &&
                     60000.0f > fabsf(f[2] * ((float) t->targetX - f[0]) * kx) && 60000.0f > wide &&
                     fabsf(wide - (float) t->sourceWidth) > 0.25f;
        if (r->gridHold == 0 && !linear && !other) return CTR_TCQ_SYM;
    }
    // The matrix DrawPC maps through (35840-35841): the game's under nativeOffset, whose own test is the surface's shift
    // here (the application surface is bound, above). Its rows r[0] and r[1] only, as ctrTcqBox reads them.
    ctrTcqRows(gp->r[0].x, gp->r[0].y, gp->r[0].w, gp->r[1].x, gp->r[1].y, gp->r[1].w, gp->r[3].x, gp->r[3].y, gp->r[3].w, app->shift != 0,
               (float) app->width, (float) app->height, p);
    if (part == nullptr) tr[0] = (float) t->targetX, tr[1] = (float) t->targetY, tr[2] = (float) t->targetWidth, tr[3] = (float) t->targetHeight;
    view[0] = (float) r->viewport.w, view[1] = (float) r->viewport.h;
    return CTR_TCQ_TAKEN;
}
DP_TWOCAM_CODE uint32_t CtrDrawpath_twocamQuickPC(Renderer* renderer, int32_t item, float x, float y, const float* f, float alpha, float* pc,
                                                  CtrTcqMemo* memo) {
    const float *p, *tr, *view;
    float pw[6], trw[4], vw[2];
    bool keep = false;
    if (memo != nullptr && dpTcqSame(memo, item, f, alpha)) {
        p = memo->p, tr = memo->tr, view = memo->view;
    } else {
        uint32_t why = dpTcqWhole(renderer, item, nullptr, f, alpha, pw, trw, vw);
        if (why != CTR_TCQ_TAKEN) return why;
        p = pw, tr = trw, view = vw;
        keep = memo != nullptr;
    }
    if (!ctrTcqBox(tr, x, y, f[0], f[1], f[2], f[3], f[4], p, view[0], view[1], pc)) return CTR_TCQ_RANGE_OUT;
    if (keep) {
        memo->live = 1, memo->lit = alpha > 0.0f, memo->item = item;
        memcpy(memo->f, f, sizeof(memo->f));
        memcpy(memo->p, pw, sizeof(memo->p));
        memcpy(memo->tr, trw, sizeof(memo->tr));
        memcpy(memo->view, vw, sizeof(memo->view));
    }
    return CTR_TCQ_TAKEN;
}
// The quick box of an upright part draw (m0bPartBox's DrawPC ask: the item's part sx, sy, sw, sh at x, y scaled xs, ys):
// TAKEN with pc[0..3] the outer box and pc[4] a PC row its bottom is at or below (ctrTcqPart), or the reason DrawPC
// must be asked, as CtrDrawpath_twocamQuickPC's.
uint32_t CtrDrawpath_twocamQuickPart(Renderer* renderer, int32_t item, const float* part, float x, float y, float xs, float ys, float alpha,
                                     float* pc);
DP_CAMDRAW_CODE uint32_t CtrDrawpath_twocamQuickPart(Renderer* renderer, int32_t item, const float* part, float x, float y, float xs, float ys,
                                                     float alpha, float* pc) {
    float pw[6], trw[4], vw[2];
    const float f[5] = { 0.0f, 0.0f, xs, ys, 0.0f };
    uint32_t why = dpTcqWhole(renderer, item, part, f, alpha, pw, trw, vw);
    if (why != CTR_TCQ_TAKEN) return why;
    return ctrTcqPart(part[2], part[3], x, y, xs, ys, pw, vw[0], vw[1], pc) ? CTR_TCQ_TAKEN : CTR_TCQ_RANGE_OUT;
}
// The inner box of an upright draw's quick box pc (ctrTcqInner): asked only after a TAKEN ask of the same draw, so the
// viewport is the application surface's, as that ask read it.
void CtrDrawpath_twocamQuickInner(Renderer* renderer, const float* pc, float* inner);
DP_CAMDRAW_CODE void CtrDrawpath_twocamQuickInner(Renderer* renderer, const float* pc, float* inner) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    ctrTcqInner(pc, (float) r->viewport.w, (float) r->viewport.h, inner);
}
#endif

// emitPageTiles' tile loop calls this in place of emitQuad (its one call there; utwindow_compile.py route_twocam_tiles
// sets the call's operand after the compile, so emitPageTiles' warm code is the camera-off build's). The loop has
// already dropped a tile its test drops under a moved set (EPT_TILE_CULL, ctr_renderer.c); here is the cameras' half,
// as CTR_TILE_CULL tested it: under the cameras' set (ctrTcSetIn) with the cull view the projection, a tile quad the view
// cannot show is not drawn, unless the part is one utflInView proved wholly in view (CTR_TILE_INSIDE). Its emitQuad call
// is the loop's; what the loop did between its test and the call is pure where no palette shader is on (palTileTex's
// fast path: the two-camera build is UNDERTALE's, which has no GameMaker shaders, docs/shaders.md), and its
// palNextB store after the call is the loop's as before. Under a moved set a part utflInView proved in view is tested
// in the loop too, which then answers "not outside" for each of its quads (utflInView's proof, for the same cull view).
// noipa: the routed loop was compiled against emitQuad, whose facts the route checks (ipa facts); this function's own
// are never assumed by a caller.
void CtrDrawpath_twocamTileQuad(CtrRenderer* r, C3D_Tex* tex, const float* px, const float* py, float u0, float v0,
                                float u1, float v1, const CtrColor* c);
DP_TWOCAM_CODE __attribute__((noipa)) void CtrDrawpath_twocamTileQuad(CtrRenderer* r, C3D_Tex* tex, const float* px,
                                                                      const float* py, float u0, float v0, float u1,
                                                                      float v1, const CtrColor* c) {
    if (ctrTcSetIn != 0 && CTR_CULL_VIEW(r) == &r->projection && !CTR_TILE_INSIDE && quadOutsideView(r, px, py)) return;
    emitQuad(r, tex, px, py, u0, v0, u1, v1, c);
}

#if !defined(ENABLE_WAD17) && !defined(CTRPORT_RENDER_TIMING)
// Turned sprites wholly in view (ctr_renderer.c's CTR_TILE_INSIDE) for utkEmit, which is warm text and so the
// camera-off build's. utwindow_compile.py route_twocam_utk sets three kinds of call operand after
// the compile: utkEmit's three callers (utkDrawSpriteBody, CtrUtk_plainAt, CtrUtk_turnedAt) call twocamUtkEmit, and
// utkEmit's utflOffView and partEmit calls go to twocamUtkOff and twocamUtkPart. A draw's answer is utflInView's for
// that draw alone: twocamUtkEmit clears it, twocamUtkOff (reached for a turned draw only, as utflOffView is) sets it
// where utflOffView did not drop the draw and the lab word allows (TwoCam_h11Off bit 2), and twocamUtkPart draws the
// part with it as CTR_TILE_INSIDE, clearing that after. A draw that ends another way (the full way, a recording, a
// kept pattern, utkOutside) leaves an answer no later draw reads. noipa: the routed callers were compiled against
// utkEmit, utflOffView and partEmit, whose facts the route checks (ipa facts); these functions' own are never assumed.
static uint8_t dpUtkInView TWOCAM_BSS;
bool CtrDrawpath_twocamUtkEmit(CtrRenderer* r, const UtkPlain* d, CtrPage* page, float x, float y);
DP_TWOCAM_CODE __attribute__((noipa)) bool CtrDrawpath_twocamUtkEmit(CtrRenderer* r, const UtkPlain* d, CtrPage* page,
                                                                     float x, float y) {
    dpUtkInView = 0;
    return utkEmit(r, d, page, x, y);
}
bool CtrDrawpath_twocamUtkOff(CtrRenderer* r, const UtkPlain* d, float x, float y);
DP_TWOCAM_CODE __attribute__((noipa)) bool CtrDrawpath_twocamUtkOff(CtrRenderer* r, const UtkPlain* d, float x, float y) {
    bool off = utflOffView(r, d, x, y);
    bool in = !off && (TwoCam_h11Off & 2u) == 0u && utflInView(r, d, x, y);
    dpUtkInView = in;
    return off;
}
void CtrDrawpath_twocamUtkPart(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                               const float* px, const float* py, const CtrColor* c);
DP_TWOCAM_CODE __attribute__((noipa)) void CtrDrawpath_twocamUtkPart(CtrRenderer* r, CtrPage* page, float sx0, float sy0,
                                                                     float sx1, float sy1, const float* px,
                                                                     const float* py, const CtrColor* c) {
    ctrTileInside = dpUtkInView;
    partEmit(r, page, sx0, sy0, sx1, sy1, px, py, c);
    ctrTileInside = 0;
}
#endif
#define DP_TC_SPLIT_WORDS 32u // C3D_FrameSplit's own at most: citro3d's framebuffer flush, invalidate and depth clear (6),
                              // libctru's GPUCMD_Split a finalize (2) and one more for 16-byte alignment (2): 10
#if defined(CTRPORT_STRIPFRONT) // (K compiles only with its one caller, the adapter's strip run: UNDERTALE Old)
// ===[ K (compose_m0b_fastrow 1024) ]===
// The frame's draws so far to the GPU, after the cameras' strip run (the adapter's m0bTcKickEnd), by the draw check's
// recipe for a split between two draws (dpCheckDump): the run's batch drawn (its packets: a packet a camera), the
// cameras' set off, the side stream spliced in (the bottom panel's packets, into the command buffer before the list
// ends; dpSplice), a command list ended; then the hand-over (ctr_gpu_twocam.inc), and citro3d's state put back for the
// lists after. The next camera draw opens its set again. Asked first (CtrGpu_twocamKickCheck), so a refused ask makes
// no split. 0, or the refusal (CTR_GPU_TC_*): one where the split was made is EMPTY or SIDE (the side stream lost at
// the splice: the lists would lack the bottom's packets).
// The command words: no makeCommandRoom inside the
// ask, by construction. The run's batch is drawn first, the renderer's own way (flushBatch: under the set, its packets
// or the immediate way, a flush a placement, with any context update; held batches before it), before anything of
// K's is asked or changed: whatever it writes, and any room the renderer makes for it (makeCommandRoom's wrap or early
// run, each a split: frameStats.splits), is the renderer's at that batch as at any. A batch that made room ends the
// ask there (MADE_ROOM). Then nothing may be pending or held (else HELD): every flushBatch after it returns before the
// renderer's room check (flushBatch's first lines), and the close, the leave and the flush write no command word
// (dpSetOff, dpLeave: state and flags; dpBlendGuard only takes a word back). What K writes is then the side stream,
// the two splices (the hazard's and the split's wrap) and the list's end, and the renderer's room for a batch
// (CMDBUF_RESERVE_WORDS) must still be free past them: asked of the real offset before the set closes (else ROOM,
// nothing closed), and again before the split (CTR_GPU_TC_ROOM_DRAWN: none expected, the close wrote a word). The
// GX queue must not run mid-frame for the list's entry (reserveGxCommands): GX. CtrGpu_twocamKickPhase says where the
// call is, so the ring's measurement files a wrap or early run at the run's batch or inside the ask (none expected).
#include "ctr_gpu_twocam.h"
// flushVertexCache, written out with flushDataCache's flush, its one-time log of a failed kernel flush and the same
// bookkeeping: a call from K gave that static one more caller, and GCC then stopped inlining it into asgRoomSlow. The
// log's text is the camera's rodata: a literal here would be ctr_renderer.o's merged strings' (flushDataCache has
// the same one), and its first use, now earlier in the file, reordered the pool outside the camera area (unit7b).
static const char dpTwocamFlushFailed[] __attribute__((section(".rodata_twocam"))) = // (DP_TWOCAM_RODATA's section)
    "Renderer: svcFlushProcessDataCache failed for K's %u B of vertices, flushing through GSP\n";
static DP_TWOCAM_CODE void dpTwocamFlushVertices(CtrRenderer* r) {
    if (r->vertexCount <= r->vertexFlushed) return;
    const void* v = &r->vertices[r->vertexFlushed];
    uint32_t bytes = (r->vertexCount - r->vertexFlushed) * sizeof(CtrVertex);
    if (!r->kernelFlush || R_FAILED(svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32) v, bytes))) {
        if (r->kernelFlush) logError(dpTwocamFlushFailed, (unsigned) bytes); // (once: the flag is cleared below)
        r->kernelFlush = false;
        GSPGPU_FlushDataCache(v, bytes);
    }
    r->vertexFlushed = r->vertexCount;
}
uint32_t CtrDrawpath_twocamKick(Renderer* renderer, uint32_t frame);
DP_TWOCAM_CODE uint32_t CtrDrawpath_twocamKick(Renderer* renderer, uint32_t frame) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    Runner* runner = r->base.runner;
    if (d == nullptr || !d->live || !r->inFrame || runner == nullptr || r->boundSurface != runner->applicationSurfaceId ||
        recordingSurface(r) != nullptr || drawingBothEyes(r))
        return CTR_GPU_TC_SURFACE;
    uint32_t why = CtrGpu_twocamKickCheck();
    if (why != 0) return why;
    uint32_t splits = r->frameStats.splits;
    CtrGpu_twocamKickPhase = CTR_GPU_TC_PHASE_FLUSH;
    flushBatch(r);
    CtrGpu_twocamKickPhase = CTR_GPU_TC_PHASE_ASK;
    const uint32_t tail = 2u * DP_SPLICE_WORDS + DP_TC_SPLIT_WORDS + CMDBUF_RESERVE_WORDS;
    do {
        why = CTR_GPU_TC_MADE_ROOM;
        if (r->frameStats.splits != splits) break;
        why = CTR_GPU_TC_HELD;
        if (r->vertexCount != r->batchStart || r->addHold.mode != ADD_HOLD_OFF) break;
        why = CTR_GPU_TC_ROOM;
        if (gpuCmdBuf == nullptr || gpuCmdBufOffset + d->sideAt + tail > gpuCmdBufSize) break;
        why = CTR_GPU_TC_GX;
        if (gxQueueNearlyFull(r, 1)) break;
        uint32_t lost = d->lost;
        CtrDrawpath_twocamClose(renderer);
        dpHazard(r, d, DP_HAZARD_SPLIT);
        dpLeave(r, d);
        flushBatch(r);
        why = CTR_GPU_TC_ROOM_DRAWN; // (the splice used one of the bound's two splices: the split's room and the reserve)
        if (gpuCmdBufOffset + d->sideAt + DP_SPLICE_WORDS + DP_TC_SPLIT_WORDS + CMDBUF_RESERVE_WORDS > gpuCmdBufSize) break;
        dpTwocamFlushVertices(r);
        reserveGxCommands(r, 1);
        C3D_FrameSplit(0); // (its wrap splices what is still in the side stream: __wrap_C3Di_SplitFrame)
        r->frameStats.splits++;
        r->boundTargetDrawn = false;
        r->drawnSinceSplit = false;
        for (uint32_t i = 0; r->surfaceCount > i; i++) r->surfaces[i].drawnSinceSplit = false;
        why = d->lost != lost || d->sideAt != 0 ? CTR_GPU_TC_SIDE : CtrGpu_twocamKick(frame);
        applyAllState(r);
    } while (0);
    CtrGpu_twocamKickPhase = CTR_GPU_TC_PHASE_NONE;
    return why;
}
#endif
#ifdef CTRPORT_ASG_EMBER
// asgember (.text.asgember, CtrDrawpath_twocamUseCustom unchanged): why a custom set that
// CtrDrawpath_twocamUseCustom has just refused was refused, read again from the same state without changing it: an
// earlier batch still open (TWOCAM_CUSTOM_BUSY: its end failed), the path's frame state (TWOCAM_CUSTOM_STATE), the
// refusing put's CTR_PLACE_NO_* reason, a put in the top panel's side columns (TWOCAM_CUSTOM_SIDE) or no camera with a
// pixel (TWOCAM_CUSTOM_EMPTY); 0 if nothing refuses now. The checks are UseCustom's, in its order (dpTwocamPut and
// CtrDrawpath_twocamCustomIn change nothing). diag/ctr_m0b_twocam.inc's embers name their refused set with it.
uint32_t CtrDrawpath_twocamCustomCause(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b)
    __attribute__((noinline, section(".text.asgember")));
uint32_t CtrDrawpath_twocamCustomCause(Renderer* renderer, const TwoCamCamera* cams, uint32_t n, uint32_t ink, const float* b) {
    DpState* d = dpState;
    if (d == nullptr || n == 0 || n > DP_SET) return TWOCAM_CUSTOM_STATE;
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (d->open != 0) return TWOCAM_CUSTOM_BUSY;
    const uint8_t in = CtrDrawpath_twocamCustomIn(renderer, cams, n, ink, b);
    BsGpu* g = bsGpu;
    if (!d->live || !d->tcOn || d->side == nullptr || g == nullptr || g->appTarget == nullptr || g->target == nullptr || !r->inFrame ||
        !r->gameProjection || r->base.runner == nullptr || r->boundSurface != r->base.runner->applicationSurfaceId || drawingBothEyes(r))
        return TWOCAM_CUSTOM_STATE;
    uint32_t shown = 0;
    for (uint32_t i = 0; n > i; i++) {
        DpPut o;
        const uint32_t why = dpTwocamPut(r, d, &cams[i], (in >> i & 1u) != 0, &o);
        if (why != 0) return why;
        if (dpSide(&o)) return TWOCAM_CUSTOM_SIDE;
        shown += o.clip[0] < o.clip[2] && o.clip[1] < o.clip[3];
    }
    return shown == 0 ? TWOCAM_CUSTOM_EMPTY : 0u;
}
#endif
#if defined(CTRPORT_TARGET_O3DS) && !defined(CTRPORT_DRAWCHECK)

// The quick laser fight's identity frames (Old's builds; ctr_m0b_twocam.inc m0bTcIdPart): a run of the identity part
// entry takes a draw only where CtrDrawpath_twocamUse would answer true by its fast way, changing nothing: no kind held
// open and the set of `mask` held (dpTwocamHeld), with the application surface bound (CtrRenderer_bsAppBound).
bool CtrRenderer_bsAppBound(Renderer* renderer);
bool CtrDrawpath_twocamHeld(Renderer* renderer, uint8_t mask);
DP_TWOCAM_CODE bool CtrDrawpath_twocamHeld(Renderer* renderer, uint8_t mask) {
    const DpState* d = dpState;
    return d != nullptr && d->open == 0 && dpTwocamHeld(d, mask) && CtrRenderer_bsAppBound(renderer);
}

#ifdef CTRPORT_QUICK_REPEAT
#include "ctr_quick.h"
CtrQuickAccess CtrQuick_access TWOCAM_BSS;
CtrQuickFn CtrQuick_repeat TWOCAM_BSS;
#ifndef CTRPORT_M0B_T1
extern bool CtrQuick_seatOff;
uint32_t CtrQuick_counts[CTR_QUICK_COUNTS] TWOCAM_BSS;
#endif

DP_TWOCAM_CODE bool CtrQuick_scope(VMContext* ctx, Renderer* renderer, uint32_t* sprites, uint32_t* items) {
    if (renderer == nullptr || renderer != quickRenderer || ctx == nullptr) return false;
    const Runner* runner = ctx->runner;
    const DataWin* dw = renderer->dataWin;
    if (runner == nullptr || runner != renderer->runner || runner->renderer != renderer || runner->vmContext != ctx ||
        dw == nullptr || runner->dataWin != dw || ctx->dataWin != dw) return false;
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    *sprites = r->originalSpriteCount;
    *items = r->originalTpagCount;
    return true;
}

#if defined(DP_L6B) && !defined(CTRPORT_KNIGHTGPU_LAZY_ON) && !defined(CTRPORT_ASG_PROBE)
// Borrow an already-resident single tile and a nonempty batch for this repeat only.
// The tail has already admitted dpL6bRun, nonzero alpha and the held app target.
typedef struct {
    CtrSurface* surface;
    float sx0, sy0, sx1, sy1, z;
    CtrColor color;
    uint8_t stride;
    bool multiSafe;
} QuickSeat;

static DP_TWOCAM_CODE bool quickSeatOpen(QuickSeat* s, CtrRenderer* r, CtrPage* page,
                                       float sx0, float sy0, float sx1, float sy1, CtrColor c, unsigned remaining) {
    // No batch creation, held replay, spill load, depth cache, item classification or cold grid rebuild.
    if (remaining == 0 || remaining > 31 || !r->inFrame || r->boundTarget == nullptr ||
        r->boundSurface < 0 || r->addHold.mode == ADD_HOLD_HELD || r->spillLoadPending ||
        r->vertexCount == r->batchStart || drawingBothEyes(r) || r->snapItem.tpag >= 0 ||
        (r->gridHold == 0 && r->gridMap.surface != r->boundSurface))
        return false;
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (shopTracing()) return false;
#endif
    CtrSurface* surface = &r->surfaces[r->boundSurface];
    // Each reservation advances the serial; a stale pattern must not become current, even across wrap.
    uint32_t nextPattern = surface->pattern.version - r->contentSerial;
    if (surface->skipRec != nullptr || surface->lazy != nullptr || surface->pattern.version == surface->version ||
        (nextPattern != 0 && nextPattern <= remaining))
        return false;
    const unsigned stride = r->batchQuads ? 4u : 6u;
    // reserveBatch checks for six free vertices on each call, even if it eventually uses four.
    if (r->vertexCount > r->vertexLimit || r->vertexLimit - r->vertexCount < 6u + (remaining - 1u) * stride)
        return false;
    if (utkTile.page != page || floatBits(utkTile.sx0) != floatBits(sx0) || floatBits(utkTile.sy0) != floatBits(sy0) ||
        floatBits(utkTile.sx1) != floatBits(sx1) || floatBits(utkTile.sy1) != floatBits(sy1) ||
        utkTile.tileW != page->tileW || utkTile.tileH != page->tileH ||
        utkTile.tilesX != page->tilesX || utkTile.tilesY != page->tilesY ||
        utkTile.tile < 0 || (!utkTile.whole && !utkTile.part))
        return false;
    CtrTile* tile = &page->tiles[utkTile.tile];
    if (!partTileDone(r, tile)) return false;
    C3D_Tex* tex = CtrTextures_drawTex(tile);
    if (tex == &r->white) return false;
    const float v0 = utkTile.uv[1], v1 = utkTile.uv[3];
    const bool multiSafe = v0 >= MULTI_MIN_V && v1 >= MULTI_MIN_V && 1.0f >= v0 && 1.0f >= v1;
    // Only the read-only branches of batchUnitFor: never add a texture unit.
    uint32_t unit = 0;
    if (r->batchTexCount == 1) {
        if (tex != r->batchTex || r->palNextB != r->batchTexB) return false;
    } else {
        if (!multiSafe || !multiTextureAllowed(r)) return false;
        while (unit < r->batchTexCount && r->batchTexes[unit] != tex) ++unit;
        if (unit == r->batchTexCount) return false;
    }
    *s = (QuickSeat){surface, sx0, sy0, sx1, sy1, MULTI_UNIT_Z * (float) unit, c, stride, multiSafe};
    return true;
}

static DP_TWOCAM_CODE void quickSeatEmit(const QuickSeat* s, CtrRenderer* r, const float* px, const float* py) {
    float gx[4], gy[4], qx[4], qy[4];
    if (gridSnapQuad(r, px, py, s->sx0, s->sy0, s->sx1, s->sy1, gx, gy)) {
        px = gx;
        py = gy;
    }
    if (!utkTile.whole) {
        const float* a = utkTile.s;
        quadPosition(px, py, a[0], a[1], &qx[0], &qy[0]);
        quadPosition(px, py, a[2], a[1], &qx[1], &qy[1]);
        quadPosition(px, py, a[2], a[3], &qx[2], &qy[2]);
        quadPosition(px, py, a[0], a[3], &qx[3], &qy[3]);
        px = qx;
        py = qy;
    }
    // Match reserveBatch's same-batch reservation, including invalidation on a second emission.
#if defined(CTRPORT_DRAWPATH) && defined(CTRPORT_M0B) && defined(ENABLE_WAD16)
    if (dpCoverVertex == UINT32_MAX) {
        dpCoverVertex = r->vertexCount + 1;
        dpCoverRing = r->vertexCount - r->vertexUsed;
    } else if (dpCoverVertex != 0) {
        dpCoverVertex = 0;
    }
#endif
    if (!s->multiSafe) r->batchMultiOk = false;
    CtrVertex* v = &r->vertices[r->vertexCount];
    r->vertexCount += s->stride;
    r->vertexUsed += s->stride;
    r->boundTargetDrawn = true;
    r->clearedTarget = nullptr;
    r->drawnSinceSplit = true;
    s->surface->drawnSinceSplit = true;
    s->surface->version = ++r->contentSerial;
    if (0 <= r->spillBound) r->spillDirty = true;
    r->vertexZ = s->z;
    // palNextB was null at entry and stays null on this path.
    const CtrColor c = s->color;
    const float* uv = utkTile.uv;
    const float z = s->z;
    setVertex(&v[0], px[0], py[0], z, uv[0], uv[1], c);
    setVertex(&v[1], px[1], py[1], z, uv[2], uv[1], c);
    setVertex(&v[2], px[2], py[2], z, uv[2], uv[3], c);
    if (s->stride == 4) {
        setVertex(&v[3], px[3], py[3], z, uv[0], uv[3], c);
    } else {
        setVertex(&v[3], px[0], py[0], z, uv[0], uv[1], c);
        setVertex(&v[4], px[2], py[2], z, uv[2], uv[3], c);
        setVertex(&v[5], px[3], py[3], z, uv[0], uv[3], c);
    }
}

// The producer issued (0,0), owns VM writeback, and resumes after *last.
// WAD16's typed exception check is constant false here. Keep ordered real additions and per-slot casts.
static DP_TWOCAM_CODE __attribute__((optimize("no-fast-math", "fp-contract=off"))) void
quickRepeatTail(VMContext* ctx, Renderer* r, const struct PreparedPart* p, const CtrQuickGrid* grid, CtrQuickCursor* last) {
    const CtrQuickAccess* a = &CtrQuick_access;
    CtrRenderer* cr = (CtrRenderer*) r;
    const DataWin* dw = r->dataWin;
    // Every stop is counted by its class (ctr_quick.h; the lab and -pt forms alone).
#define QUICK_STOP(k) do { CTR_QUICK_NOTE(k); return; } while (0)
    if (a->front == nullptr || r->vtable != a->front || a->front->drawSpritePart != a->eager ||
        r->runner != ctx->runner || r->runner->vmContext != ctx) QUICK_STOP(CTR_QUICK_TAIL_LOAN);
    const CtrQuickPart entry = (*a->inner)->drawSpritePart;
    const bool bp = entry == bpDrawSpritePart;
    if (!bp && entry != e5xDrawSpritePart) QUICK_STOP(CTR_QUICK_TAIL_ENTRY);
    M0bTcIdRun* w = a->run;
    if (!w->on || w->vm != ctx) QUICK_STOP(CTR_QUICK_TAIL_NORUN);
    // With this repeat owner, Bonepulse must only clear dy and add positive zero to both axes.
    if (bp && ctx->currentEventType == EVENT_DRAW && ctx->currentInstance != nullptr) {
        if (bonePieceObj[0] == -2) QUICK_STOP(CTR_QUICK_TAIL_ENTRY);
        for (unsigned i = 0; i < BONEPULSE_OBJECTS; ++i)
            if (ctx->currentInstance->objectIndex == bonePieceObj[i]) QUICK_STOP(CTR_QUICK_TAIL_ENTRY);
    }
    const float alpha = r->drawAlpha;
    if (!(alpha > 0.0f && alpha <= 1.0f)) QUICK_STOP(CTR_QUICK_TAIL_ALPHA);
    const float q = alpha == 1.0f ? alpha : dpL6bAbq(alpha);
    const CtrColor c = makeColor(0xffffff, q);
    if (c.a == 0) QUICK_STOP(CTR_QUICK_TAIL_ALPHA);
    const CtrColor cs[4] = {c, c, c, c};
#ifndef CTRPORT_M0B_T1
    const bool seatEnabled = !CtrQuick_seatOff;
#else
    const bool seatEnabled = true;
#endif
    QuickSeat seat;
    bool seated = false;
    CtrPage* page = nullptr;
    TexturePageItem* item = nullptr;
    const GMLReal firstY = last->y;
    GMLReal x = last->x;
    for (unsigned g = 0; g < grid->groups; ++g, x += grid->dx) {
        float left = (float) x;
        if (p->shift_x) left += p->offset_x;
        if (bp) left += 0.0f;
        float right = left + p->width;
        float px[4] = {left, right, right, left};
        GMLReal y = g == 0 ? firstY + grid->dy : firstY;
        for (unsigned j = g == 0; j < grid->rows; ++j, y += grid->dy) {
            if (!seated) {
                // Revalidate the live loan before each ordinary slot. A refusal does not advance the cursor.
                const DpState* d = dpState;
                if (a->front == nullptr || r->vtable != a->front || a->front->drawSpritePart != a->eager || a->run != w ||
                    !w->on || w->vm != ctx || !m0bTcIdSame(w, a->creates) || *a->stores != w->stores || *a->gen != w->gen ||
                    *a->inFull || (TwoCam_labOff & TWOCAM_LAB_H2_OFF) || *a->camMask != w->mask ||
                    d == nullptr || d->open || !dpTwocamHeld(d, w->mask) || cr->boundSurface != ctx->runner->applicationSurfaceId ||
                    (*a->inner)->drawSpritePart != entry || r->drawAlpha != alpha) QUICK_STOP(CTR_QUICK_TAIL_LOAN);
                if (!dpL6bRun(cr, p->tpag, q, true, &page, &item)) QUICK_STOP(CTR_QUICK_TAIL_L6B);
            }
            CTR_QUICK_NOTE(CTR_QUICK_TAIL_CELLS);
            float top = (float) y;
            if (p->shift_y) top += p->offset_y;
            if (bp) top += 0.0f;
            float bottom = top + p->height;
            float py[4] = {top, top, bottom, bottom};
            ctx->ip = grid->ip;
            ++*a->seq;
            ++w->n;
            ++*a->camRun;
            ++a->seenAdd[w->place];
            *a->seenDirty = 1;
            if (bp) bonePieceDyNow = 0.0f;
            page->lastUsedFrame = cr->textures.frame;
            if (!partOutside(cr, px, py)) {
                if (!seated) {
                    float sx = item->sourceX + p->left, sy = item->sourceY + p->top;
                    if (seatEnabled) {
                        // Bound every slot from this one on, including slots that might be culled.
                        unsigned remaining = (grid->groups - g) * grid->rows - j;
                        if (remaining > 1) {
                            seated = quickSeatOpen(&seat, cr, page, sx, sy, sx + p->width, sy + p->height, c, remaining);
                            CTR_QUICK_NOTE(seated ? CTR_QUICK_SEAT_TAKE : CTR_QUICK_SEAT_NO);
                        }
                    }
                    if (!seated) partEmit(cr, page, sx, sy, sx + p->width, sy + p->height, px, py, cs);
                }
                // A seated slot can cull or emit directly, but cannot call back into drawing.
                if (seated) quickSeatEmit(&seat, cr, px, py);
            }
            if (seated) CTR_QUICK_NOTE(CTR_QUICK_SEAT_CELLS);
            *last = (CtrQuickCursor){x, y, g, j};
            if (!seated && (ctx->runner->renderer != r || r->dataWin != dw || ctx->runner->dataWin != dw || ctx->dataWin != dw ||
                            r->runner != ctx->runner || r->runner->vmContext != ctx)) QUICK_STOP(CTR_QUICK_TAIL_LIVE);
        }
    }
}
#undef QUICK_STOP
CtrQuickFn const CtrQuick_backend = quickRepeatTail;
#else
// Instrumented part emitters must retain every ordinary call.
CtrQuickFn const CtrQuick_backend = nullptr;
#endif
// The grid's span without a loan (ctr_quick.h): the waver emitter's (ctr_waverbatch.inc quickSpan, later in this file's
// unit), where the loan's tail is built and the emitter is; never in an instrumented build (as above).
#include "ctr_waverbatch.h"
#if defined(DP_L6B) && !defined(CTRPORT_KNIGHTGPU_LAZY_ON) && !defined(CTRPORT_ASG_PROBE) && defined(CTR_WAVER_LAB) && \
    !defined(CTRPORT_RENDER_TIMING)
#define CTR_QUICK_SPAN_ON
static unsigned quickSpan(Renderer* renderer, const struct PreparedPart* p, const float* xs, unsigned groups,
                          const float* ys, unsigned rows, float alpha);
CtrQuickSpanFn const CtrQuick_span = quickSpan;
#else
CtrQuickSpanFn const CtrQuick_span = nullptr;
#endif
#ifndef CTRPORT_M0B_T1
uint32_t CtrQuick_spanCounts[CTR_QUICK_SPAN_COUNTS] TWOCAM_BSS;
// Said once, at the run's exit (ctr_m0b.inc): the span's takes and why it declined.
DP_TWOCAM_CODE void CtrQuick_spanReport(void) {
    const uint32_t* s = CtrQuick_spanCounts;
    logInfo("quickspan: %s takes=%u cells=%u declines(producer=%u guard=%u smart=%u)\n", CtrQuick_span != nullptr ? "on" : "absent",
            (unsigned) s[CTR_QUICK_SPAN_TAKE], (unsigned) s[CTR_QUICK_SPAN_CELLS], (unsigned) s[CTR_QUICK_SPAN_PRODUCER],
            (unsigned) s[CTR_QUICK_SPAN_GUARD], (unsigned) s[CTR_QUICK_SPAN_SMART]);
}
#endif
#endif
#endif
