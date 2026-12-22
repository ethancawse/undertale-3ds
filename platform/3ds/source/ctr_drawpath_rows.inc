// A batch of rows under one bracket (ctr_drawpath_rows.h). Included by ctr_drawpath.inc after
// dpBeginDraw, which asks dpRowsSure of a listed batch before any of it is in force.
#include "ctr_drawpath_rows.h"

// (Late text is scarce on Old, and a batch is asked once a frame: for size, and the equal-draw test out of line.)
#define DP_ROWS_CODE DP_CODE __attribute__((optimize("Os")))
#define DP_ROWS_SAFE 16000.0f // gridExcess's bias is proved for |s| below 16384
static struct {
    C3D_Mtx cull;  // the cull view the certified bracket puts in force
    float grid[4]; // and the pixel grid its quads are placed by
    bool asked, sure;
} dpRows;

// A quad the batch may draw: finite, its first corner's surface place inside the grid's numbers, and (certify) dropped
// by the renderer's own test under each of the n volumes.
static DP_ROWS_CODE bool dpRowsQuad(CtrRenderer* r, const C3D_Mtx* volumes, uint32_t n, bool certify, const CtrStripPart* q) {
    float px[4] = { q->x, q->x + q->sw * q->xs, q->x + q->sw * q->xs, q->x }; // (as ctrDrawSpritePartColor makes them)
    float py[4] = { q->y, q->y, q->y + q->sh * q->ys, q->y + q->sh * q->ys };
    for (uint32_t i = 0; 3u > i; i += 2) // (corners 0 and 2 hold every value; by the bits: a build may have finite math)
        if ((floatBits(px[i]) << 1) >= 0xFF000000u || (floatBits(py[i]) << 1) >= 0xFF000000u) return false;
    if ((r->gridMap.kx != 0.0f && !(DP_ROWS_SAFE > fabsf(r->gridMap.kx * px[0] + r->gridMap.ox))) ||
        (r->gridMap.ky != 0.0f && !(DP_ROWS_SAFE > fabsf(r->gridMap.ky * py[0] + r->gridMap.oy))))
        return false;
    if (!certify) return true;
    const C3D_Mtx* was = r->cullView;
    bool out = n != 0;
    for (uint32_t i = 0; out && n > i; i++) {
        r->cullView = &volumes[i];
        out = quadOutsideView(r, px, py);
    }
    r->cullView = was;
    return out;
}

// The volumes the batch's quads are tested under, n puts of `next` (moved: a moved set): v[0] is the cull view in force
// for its calls. A moved set of several: each put's own too (the union's rounding is no proof that it holds them).
_Static_assert(offsetof(DpState, cull) > offsetof(DpState, cullBase) && offsetof(DpState, cullAll) > offsetof(DpState, cull) &&
                   offsetof(DpState, cullA) > offsetof(DpState, cullBase) && offsetof(DpState, cullAll) > offsetof(DpState, cullA) &&
                   offsetof(DpState, cullN) > offsetof(DpState, cullBase) && offsetof(DpState, cullAll) > offsetof(DpState, cullN), "what dpCullOf reads and writes");
static DP_ROWS_CODE uint32_t dpRowsVolumes(const CtrRenderer* r, DpState* d, uint32_t n, bool moved, C3D_Mtx* v) {
    v[0] = *dpGameProjection(r, d); // (what dpLeave puts back, and dpSetShift reads)
    if (!moved) return 1;
    // dpCullOf's own answer: what it reads and writes (cullBase to cullAll) is put back (a moved set may be in force).
    uint8_t kept[offsetof(DpState, cullAll) + sizeof(d->cullAll) - offsetof(DpState, cullBase)];
    memcpy(kept, &d->cullBase, sizeof(kept));
    d->cullBase = v[0];
    d->cullN = (uint8_t) n;
    for (uint32_t i = 0; n > i; i++) memcpy(d->cullA[i], d->next[i].a, sizeof(d->cullA[i]));
    dpCullOf(d);
    for (uint32_t i = 0; n > i; i++) v[1 + i] = d->cullBase;
    v[0] = d->cull;
    memcpy(&d->cullBase, kept, sizeof(kept));
    if (2 > n) return 1;
    for (uint32_t i = 0; n > i; i++) dpApply(&v[1 + i], d->next[i].a);
    return 1 + n;
}

// Whether the listed batch (n puts of `next`; moved: a moved set) may be drawn under one bracket. Nothing is changed
// but the pixel grid, worked out where it is due (as the renderer's next quad would).
static DP_ROWS_CODE bool dpRowsSure(CtrRenderer* r, DpState* d, uint32_t n, bool moved) {
    const CtrDrawpathRows* b = d->rows;
    dpRows.asked = true;
    dpRows.sure = false;
    if (n == 0 || n > DP_SET) return false;
    C3D_Mtx v[1 + DP_SET];
    uint32_t volumes = dpRowsVolumes(r, d, n, moved, v);
    gridActive(r);
    // What ctrDrawSpritePartColor's own drop of a quad out of view needs, for the rows that rely on it.
    const DataWin* dw = r->base.dataWin;
    bool drops = (r->shaderFx == SHADER_FX_NONE || r->fxSuspended) && recordingSurface(r) == nullptr && b->tpag >= 0 &&
                 dw->tpag.count > (uint32_t) b->tpag && dw->tpag.items[b->tpag].texturePageId >= 0;
    const CtrStripPart* e = b->copies;
    for (uint32_t j = 0; b->n > j; j++) {
        bool certify = b->unknown[j] != 0;
        if ((certify && !drops) || !dpRowsQuad(r, v, volumes, certify, &b->rows[j])) return false;
        for (uint32_t i = 0, c = (uint32_t) b->copyN[j][0] + b->copyN[j][1]; c > i; i++, e++)
            if (!dpRowsQuad(r, v, volumes, certify, e)) return false;
    }
    dpRows.cull = v[0];
    dpRows.grid[0] = r->gridMap.kx, dpRows.grid[1] = r->gridMap.ox, dpRows.grid[2] = r->gridMap.ky, dpRows.grid[3] = r->gridMap.oy;
    return dpRows.sure = true;
}

static DP_ROWS_CODE bool dpRowsRepeat(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) { return dpRepeat(r, d, draw, false); }

DP_ROWS_CODE uint32_t CtrDrawpath_beginRows(Renderer* renderer, const CtrPlaceDraw* draw, const CtrDrawpathRows* rows) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (d == nullptr || !d->live || d->seamTest || !r->inFrame) return CTR_ROWS_NO_PIECES;
    for (uint32_t k = 0; DP_KINDS > k; k++)
        if (dpKinds[k].draw != nullptr) return CTR_ROWS_NO_DRAWS; // (a note cannot refuse)
    // What a batch that is not taken leaves as it was (of what outlives a bracket, dpBeginDraw's listing writes these).
    DpPut next[DP_SET];
    uint8_t hows[DP_LIST];
    const uint8_t lastN = d->lastN, nextN = d->nextN;
    const bool nextSet = d->nextSet;
    memcpy(next, d->next, sizeof(next));
    memcpy(hows, d->hows, sizeof(hows));
    dpRows.asked = dpRows.sure = false;
    d->rows = rows;
    uint32_t got = CTR_PLACE_PIECES;
    if (rows->extend != 0) d->lastN = 0; // (row 0's own bracket is no repeat: it extends)
    // (A repeat is in force already, and dpBeginDraw lists it at the test: certified first.) The kinds' callbacks are
    // held back: row 0's are called below, once the batch is certified and what is in force is what was certified (or
    // VIEW), so a batch declined before its set is in force leaves every kind's state as it was. (dpDrawCalls is the
    // mask's only reader.)
    const bool repeat = dpRowsRepeat(r, d, draw);
    const uint8_t kinds = d->drawKinds;
    d->drawKinds = 0;
    if (!repeat || dpRowsSure(r, d, d->nextN, d->lastView[0] != 0)) got = dpBeginDraw(renderer, draw);
    d->drawKinds = kinds;
    d->rows = nullptr;
    if (got != CTR_PLACE_WHOLE) {
        memcpy(d->next, next, sizeof(next));
        memcpy(d->hows, hows, sizeof(hows));
        d->lastN = lastN;
        d->nextN = nextN;
        d->nextSet = nextSet;
        return dpRows.asked && !dpRows.sure ? CTR_ROWS_NO_PROOF : CTR_ROWS_NO_PIECES;
    }
    if (rows->extend != 0) d->lastN = 0; // (the rows' own brackets keep nothing: the next draw is listed in full)
    gridActive(r);
    const float grid[4] = { r->gridMap.kx, r->gridMap.ox, r->gridMap.ky, r->gridMap.oy };
    if (memcmp(CTR_CULL_VIEW(r), &dpRows.cull, sizeof(C3D_Mtx)) != 0 || memcmp(grid, dpRows.grid, sizeof(grid)) != 0) {
        // The set is in force as row 0's own bracket would put it, which then finds it listed (a repeat: no callback),
        // so row 0's callbacks are run here, certified. The draw check has no record: the rows' own brackets make them.
        if (!repeat) dpDrawCalls(r, d, draw);
        return CTR_ROWS_VIEW;
    }
    // Taken: the draw check's records of the bracket (its begin where dpBeginDraw was, its first piece where dpWhole
    // left it), then row 0's callbacks, which dpBeginDraw calls before the listing (none of it reads what they write:
    // DpKind.note).
    DP_CHECK_BEGIN_AT(r, draw, d->rowsAt);
#ifdef CTRPORT_DRAWCHECK
    dpWholeCheck(r, d, draw, CTR_PLACE_WHOLE);
    d->how = d->hows[draw->pieces - 1u]; // (as dpWhole leaves it)
#endif
    if (!repeat) dpDrawCalls(r, d, draw);
    return CTR_PLACE_WHOLE;
}

DP_ROWS_CODE void CtrDrawpath_rowDraw(Renderer* renderer, const CtrPlaceDraw* draw) {
    DpState* d = dpState;
    if (dpRowsRepeat((CtrRenderer*) renderer, d, draw)) return;
    dpDrawCalls((CtrRenderer*) renderer, d, draw);
    if (d->lastN != 0) memcpy(d->last, draw->moves, draw->pieces * sizeof(CtrPlaceMove)); // (as its own listing keeps)
}
