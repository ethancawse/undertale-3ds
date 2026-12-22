// ===[ lever1 stars: a turned fine run's batch and the lingering copies, each draw the sprite entry's ]===
// Included twice. At ctr_renderer.c's end after diag/ctr_lever1.inc (the renderer's side), and in diag/ctr_m0b.inc after
// ctr_m0b_fast.inc with LEVER1_STARS_M0B defined (the copies' driver). CTRPORT_LEVER1 builds only (every draw path
// UNDERTALE Old build). Armed by default with the lever, as the strips front is: CtrLever1_starsOff is 0 in BSS, and a
// compose_m0b_fastrow line (lever1Arm, which keeps an --ini line over settings.ini's) arms both with bits 1048576 and
// 2097152 and disarms the stars without either. Disarmed, every draw goes as without this file.
//
// Asriel's star volley (G255 turn 12) draws its stars as turned fine runs of an item whose source spans tiles of its
// page. lever1 C (lever1BatchNone) gives each such batch back, so the runner's m0bRunCall draws each position by
// CtrFbr_plainAt, and each of those draws is ctrDrawSprite's: fbrFineSprite is aslFineSprite, whose ssFineDraw sends an
// item that spans tiles the full way, and CtrGameover_drawSprite is goDrawSprite, which hands a draw outside game over
// that is not the soul's (GO_HEART, GO_FAKE) to ctrDrawSprite unchanged. The lingering copies (compose's pool, drawn by
// m0bLingerSprite) are drawn the same way, a bracket each.
//
// - Stars (lever1Stars): the batch is drawn here, each position as ctrDrawSprite draws it: the corners by
//   ctrDrawSprite's compiled sums (l1sCorners), then smartSpriteFine, drawSymmetric or emitPageRegion and the asg bracket
//   of each averaged draw, the renderer's own code. Once a batch: the item and its page (acquireTpagPage) and the
//   matrix. CtrFbr_plainAt's per-draw decisions stay, each read after the draw before it ended its bracket: the held
//   test (l1sHeld: the hold asgEnd really left, never an open bracket), the calls gate's count (fbrTakes' statements,
//   l1sCount) and R1's held refusal (lever1HeldThrough's test: the batch ends there and the runner refuses it itself).
// - Copies (m0bL1sDraw): a pass's copies are resolved in the pool's order, as m0bLingerSprite does, with its box
//   (m0bSpriteBox; m0bQuad's widening sends a copy the old way). A copy of an item that spans tiles (the stars' item
//   test), whose pieces are plain moves, at most one a panel, and whose commit leaves its resolver's class as it was,
//   joins its panel's bucket. A bucket is drawn under one bracket of the union box, its copies in order, when a copy of
//   another item, origin, depth or piece comes, before a copy that goes the old way, and at the pass's end. The two
//   panels are separate targets, so each keeps its own order (m0bL1sFlush). Each copy is drawn as a star is. A copy is
//   committed and its transcript record made only after the backend accepted its bracket (m0bL1sSettle); a refused
//   bracket is the reference's refusal (m0bRefuse with its reason: the interval ends), and its copies are not
//   committed. Every other copy goes m0bLingerSprite's way with the answer resolved once (m0bL1sHad).
// Every decline is counted by name, its first firing said, and the counts said at the composer's report (lever1Say):
// STARS_RUN_BACK, STARS_RUN_FAULT, STARS_COPIES_BACK, STARS_COPY_ONE, STARS_COPY_FAULT, STARS_STEADY_AWAY,
// STARS_FRONT_AWAY (tools/analysis/fallback_table.json).
// - Steady parts (fastrow bit 8388608 with the stars; ctr_renderer.c's L1S_STEADY, before seamLookup): a batch's or a
//   bucket's first draw notes the parts seamTiles makes of its region from the copy it found; each later draw of the
//   batch whose region, colour, copy and tiles let seamEmitRegion make the same parts takes them from the note. A
//   later draw that can't goes the usual way, counted (STARS_STEADY_AWAY).
// - Fused front (fastrow bit 16777216 with the stars; L1S_FRONT, below): between two averaged draws of a batch or a
//   bucket, asgEnd's push path for the first and asgBegin's continue path for the next (its pop of the batch just
//   pushed) change only what l1sSwap writes, and smartSpriteFine's answer for a fine, clean item is l1sFine's. So a
//   draw whose asgEnd would push leaves its bracket open, and the next draw takes l1sSwap in place of the three when
//   l1sFine and l1sSwapOk hold; else the real asgEnd runs first and the draw goes the usual way, counted
//   (STARS_FRONT_AWAY). The batch's or bucket's end closes an open bracket with the real asgEnd.
#ifndef CTR_LEVER1_STARS_SHARED
#define CTR_LEVER1_STARS_SHARED
#define LEVER1_STARS_BIT 2097152
#define LEVER1_STEADY_BIT 8388608
#define LEVER1_FRONT_BIT 16777216
// The decline names, in the count line's order.
enum {
    L1S_RUN_BACK,    // EXPECTED: a batch given back to lever1 C (game over, the soul's run, not a fine item)
    L1S_RUN_FAULT,   // UNEXPECTED: a batch given back because its item or page could not be taken
    L1S_COPIES_BACK, // EXPECTED: an ask with copies due that the driver doesn't take (the adapter's mode or test options)
    L1S_COPY_ONE,    // EXPECTED: a copy drawn the old way (its box, frame, pieces or an excursion)
    L1S_COPY_FAULT,  // UNEXPECTED: a bucket the renderer could not draw, drawn copy by copy through the sprite entry
    L1S_STEADY_AWAY, // EXPECTED: a later draw of a batch or bucket not drawn from its first draw's note
    L1S_FRONT_AWAY,  // EXPECTED: a draw after an open bracket that could not take the fused front
    L1S_FALLS
};
// One lingering copy for the renderer's draw.
typedef struct {
    float x, y, xscale, yscale, angle, alpha;
    uint32_t color;
} CtrLever1Copy;
extern uint8_t CtrLever1_starsOff;
void CtrLever1_starsFell(uint32_t id, int32_t frame);
bool CtrLever1_starCopies(Renderer* renderer, int32_t tpagIndex, float originX, float originY, const CtrLever1Copy* copies, uint32_t count);
bool CtrLever1_starItem(Renderer* renderer, int32_t tpagIndex);
#endif

#ifndef LEVER1_STARS_M0B
// =====[ the renderer's side (ctr_renderer.c's end) ]=====
#define L1S_BSS __attribute__((section(".bss_lever1,\"aw\",%nobits @")))
#define L1S_IN static inline __attribute__((always_inline))

uint8_t CtrLever1_starsOff L1S_BSS; // 1: a fastrow line without bit 2097152 (or without lever1's) disarmed the stars
uint8_t CtrLever1_steadyOff L1S_BSS; // 1: the steady parts disarmed (the stars off, or a fastrow line without bit 8388608)
uint8_t CtrLever1_frontOff L1S_BSS; // 1: the fused front disarmed (the stars off, or a fastrow line without bit 16777216)
static struct {
    uint32_t batches, draws, copies; // batches drawn here and their positions; copies drawn from buckets
    uint32_t fell[L1S_FALLS];
    uint32_t said;                   // a bit a name: its first firing said
} l1s L1S_BSS;
static const char l1sNames[L1S_FALLS][18] LEVER1_RO = { "STARS_RUN_BACK", "STARS_RUN_FAULT", "STARS_COPIES_BACK", "STARS_COPY_ONE",
                                                        "STARS_COPY_FAULT", "STARS_STEADY_AWAY", "STARS_FRONT_AWAY" };
static const char l1sFirst[] LEVER1_RO = "lever1: fallback %s (%s), frame %d\n";
static const char l1sLine[] LEVER1_RO = "lever1 stars: %u batches (%u draws), %u copies in buckets; STARS_RUN_BACK %u, STARS_RUN_FAULT %u, "
                                        "STARS_COPIES_BACK %u, STARS_COPY_ONE %u, STARS_COPY_FAULT %u\n";
static const char l1sExpected[] LEVER1_RO = "expected";
static const char l1sUnexpected[] LEVER1_RO = "unexpected";
static const char l1sArmLine[] LEVER1_RO = "lever1 stars: fastrow %d: the stars' batches and the copies' buckets %s; the steady parts %s; "
                                           "the fused front %s\n";
#if defined(L1S_STEADY)
static const char l1sSteadyLine[] LEVER1_RO = "lever1 steady: %u plans, %u draws from them (%u without the cull test); STARS_STEADY_AWAY %u\n";
#endif
// The fused front leaves asgBegin and asgEnd's own counting (CTRPORT_RENDER_TIMING) and test splits (ASG_FORCE_SPLIT)
// alone: there each draw goes the usual way.
#if !defined(CTRPORT_RENDER_TIMING) && ASG_FORCE_SPLIT == 0
#define L1S_FRONT 1
// The fused front's bracket: the last draw's asgEnd is deferred (its push path was due), with the filter its asgBegin
// kept.
static struct {
    uint8_t open;
    int8_t keep;
    uint32_t fused, opened; // draws that took l1sSwap; brackets left open (the report's counts)
} l1sFront L1S_BSS;
static const char l1sFrontLine[] LEVER1_RO = "lever1 front: %u fused, %u opened; STARS_FRONT_AWAY %u\n";
#endif
// The arm, from lever1Arm's line (after it set lever1.off): lever1's bit and these. lever1Arm hands it the whole
// fastrow word, so it masks it with the literal bits (LEVER1_STARS_BIT, LEVER1_STEADY_BIT, LEVER1_FRONT_BIT), which
// test_gpu_cache_writers checks are clear of flushcut's bits 29 and 30.
static LEVER1_TEXT void lever1StarsArm(int p) {
    CtrLever1_starsOff = lever1.off != 0 || (p & 2097152) == 0 ? 1 : 0;
    CtrLever1_steadyOff = CtrLever1_starsOff != 0 || (p & 8388608) == 0 ? 1 : 0;
    CtrLever1_frontOff = CtrLever1_starsOff != 0 || (p & 16777216) == 0 ? 1 : 0;
    logInfo(l1sArmLine, p, CtrLever1_starsOff == 0 ? lever1On : lever1Off, CtrLever1_steadyOff == 0 ? lever1On : lever1Off,
            CtrLever1_frontOff == 0 ? lever1On : lever1Off);
}

LEVER1_TEXT void CtrLever1_starsFell(uint32_t id, int32_t frame) {
    l1s.fell[id]++;
    if ((l1s.said >> id & 1u) != 0) return;
    l1s.said |= 1u << id;
    logInfo(l1sFirst, l1sNames[id], id == L1S_RUN_FAULT || id == L1S_COPY_FAULT ? l1sUnexpected : l1sExpected, (int) frame);
}

// The counts since the last line, if any (lever1Say's caller, CtrLever1_flush, at the composer's report).
static LEVER1_TEXT void lever1StarsSay(void) {
    uint32_t any = l1s.batches | l1s.copies;
    for (uint32_t i = 0; L1S_FALLS > i; i++) any |= l1s.fell[i];
    if (any == 0) return;
    logInfo(l1sLine, (unsigned) l1s.batches, (unsigned) l1s.draws, (unsigned) l1s.copies, (unsigned) l1s.fell[0], (unsigned) l1s.fell[1],
            (unsigned) l1s.fell[2], (unsigned) l1s.fell[3], (unsigned) l1s.fell[4]);
#if defined(L1S_STEADY)
    if ((l1sPlan.plans | l1s.fell[L1S_STEADY_AWAY]) != 0)
        logInfo(l1sSteadyLine, (unsigned) l1sPlan.plans, (unsigned) l1sPlan.steady, (unsigned) l1sPlan.inside, (unsigned) l1s.fell[L1S_STEADY_AWAY]);
    l1sPlan.plans = l1sPlan.steady = l1sPlan.inside = 0;
#endif
#if defined(L1S_FRONT)
    if ((l1sFront.opened | l1s.fell[L1S_FRONT_AWAY]) != 0)
        logInfo(l1sFrontLine, (unsigned) l1sFront.fused, (unsigned) l1sFront.opened, (unsigned) l1s.fell[L1S_FRONT_AWAY]);
    l1sFront.fused = l1sFront.opened = 0;
#endif
    l1s.batches = l1s.draws = l1s.copies = 0;
    for (uint32_t i = 0; L1S_FALLS > i; i++) l1s.fell[i] = 0;
}

#if defined(L1S_STEADY)
// The steady parts around a batch or a bucket (ctr_renderer.c's L1S_STEADY). Before its first draw: arm the note (its
// first seamEmitRegion takes it), and forget the last batch's.
L1S_IN void l1sSteadyBegin(void) {
    l1sPlan.arm = l1sPlan.first = CtrLever1_steadyOff == 0 ? 1 : 0;
    l1sPlan.on = l1sPlan.ended = l1sPlan.noting = l1sPlan.n = l1sPlan.bad = 0;
    l1sPlan.k = nullptr;
}
// After each draw (steady: l1sPlan.steady before it). After the first: the note answers the later draws if the first
// draw's seamEmitRegion took it (arm used), its seamTiles noted every part from the copy, and no lookup ended it.
// After a later one: STARS_STEADY_AWAY if it was not drawn from the note.
L1S_IN void l1sSteadyNext(uint32_t steady, int32_t frame) {
    if (CtrLever1_steadyOff != 0) return;
    if (l1sPlan.first != 0) {
        l1sPlan.first = 0;
        if (l1sPlan.arm == 0 && l1sPlan.k != nullptr && l1sPlan.n != 0 && l1sPlan.bad == 0 && l1sPlan.ended == 0) {
            l1sPlan.on = 1;
            l1sPlan.plans++;
        }
        l1sPlan.arm = 0;
        return;
    }
    if (l1sPlan.steady == steady) CtrLever1_starsFell(L1S_STEADY_AWAY, frame);
}
// After the last draw: no draw outside the batch takes the note.
L1S_IN void l1sSteadyEnd(void) {
    l1sPlan.arm = l1sPlan.first = l1sPlan.on = l1sPlan.noting = 0;
}
#define L1S_STEADY_BEGIN() l1sSteadyBegin()
#define L1S_STEADY_NEXT(frame) l1sSteadyNext(steadyWas, (frame))
#define L1S_STEADY_WAS() uint32_t steadyWas = l1sPlan.steady
#define L1S_STEADY_END() l1sSteadyEnd()
#else
#define L1S_STEADY_BEGIN() ((void) 0)
#define L1S_STEADY_NEXT(frame) ((void) 0)
#define L1S_STEADY_WAS() ((void) 0)
#define L1S_STEADY_END() ((void) 0)
#endif

// The item of a run or a bucket: ssFineDraw's test (its source spans tiles of its page), then ctrDrawSprite's
// acquireTpagPage and local box.
typedef struct {
    int32_t idx;
    TexturePageItem* tpag;
    CtrPage* page;
    float lx0, ly0, lx1, ly1, sw, sh;
} L1sItem;

// ssFineDraw's test, reading only: the item's source spans tiles of its page, whose layout is known.
static LEVER1_TEXT bool l1sSpans(const CtrRenderer* r, int32_t idx) {
    const DataWin* dw = r->base.dataWin;
    if (dw == nullptr || 0 > idx || (uint32_t) idx >= r->originalTpagCount || dw->tpag.count <= (uint32_t) idx) return false;
    const TexturePageItem* t = &dw->tpag.items[idx];
    if (0 > t->texturePageId || r->textures.pageCount <= (uint32_t) t->texturePageId) return false;
    const CtrPage* pg = &r->textures.pages[t->texturePageId];
    return pg->layoutKnown && pg->tileW > 0 && pg->tileH > 0 && (pg->tilesX != 1 || pg->tilesY != 1) && ssSpansTiles(pg, t);
}

static LEVER1_TEXT bool l1sItem(CtrRenderer* r, int32_t idx, float originX, float originY, L1sItem* it) {
    if (!l1sSpans(r, idx)) return false;
    it->idx = idx;
    it->page = acquireTpagPage(r, idx, &it->tpag);
    if (it->page == nullptr) return false;
    it->lx0 = (float) it->tpag->targetX - originX;
    it->ly0 = (float) it->tpag->targetY - originY;
    it->lx1 = (float) it->tpag->targetWidth + it->lx0;
    it->ly1 = (float) it->tpag->targetHeight + it->ly0;
    it->sw = (float) it->tpag->sourceWidth;
    it->sh = (float) it->tpag->sourceHeight;
    return true;
}

// setDrawTransform's matrix as ctrDrawSprite compiles it (-ffast-math, CMakeLists.txt): m = m0, m1, m4, m5 from
// angle * -pi/180, cosf then sinf, m4 = -(s * ys). Each operation pinned (utaKeep) so the compiler can't reorder it.
L1S_IN void l1sMatrix(float xs, float ys, float a, float* m) {
    if (a != 0.0f) {
        float rad = utaKeep(-a * ((float) M_PI / 180.0f));
        float c = utaKeep(cosf(rad));
        float s = utaKeep(sinf(utaKeep(rad)));
        m[0] = utaKeep(xs * c);
        m[1] = utaKeep(xs * s);
        m[2] = utaKeep(-utaKeep(s * ys));
        m[3] = utaKeep(ys * c);
    } else {
        m[0] = xs;
        m[1] = a;
        m[2] = a;
        m[3] = ys;
    }
}

// transformPoint's four corners as ctrDrawSprite compiles them: (x + ly * m4) + lx * m0, (y + ly * m5) + lx * m1, each
// product rounded, in this order. Exact output depends on the order (verified against 704 Azahar captures).
L1S_IN void l1sCorners(const L1sItem* it, float x, float y, const float* m, float* px, float* py) {
    float a0 = utaKeep(x + utaKeep(it->ly0 * m[2])), a1 = utaKeep(x + utaKeep(it->ly1 * m[2]));
    float b0 = utaKeep(y + utaKeep(it->ly0 * m[3])), b1 = utaKeep(y + utaKeep(it->ly1 * m[3]));
    float p0 = utaKeep(it->lx0 * m[0]), p1 = utaKeep(it->lx1 * m[0]);
    float q0 = utaKeep(it->lx0 * m[1]), q1 = utaKeep(it->lx1 * m[1]);
    px[0] = utaKeep(p0 + a0), px[1] = utaKeep(p1 + a0), px[2] = utaKeep(a1 + p1), px[3] = utaKeep(a1 + p0);
    py[0] = utaKeep(q0 + b0), py[1] = utaKeep(q1 + b0), py[2] = utaKeep(b1 + q1), py[3] = utaKeep(b1 + q0);
}

#if defined(L1S_FRONT)
// asgEnd's push path with cont (asgRun.cont: the draw continued the run), with vertices pending: they are held as one
// batch and the run left open and held.
L1S_IN bool l1sPushDue(const CtrRenderer* r) {
    const CtrAddHold* h = &r->addHold;
    return asgRun.cont && h->mode == ADD_HOLD_EMITTING && r->smart.emitting && r->vertexCount != r->batchStart && r->batchTex != nullptr &&
           r->batchTexCount == 1 && r->batchTexB == nullptr && ADD_HOLD_BATCHES > h->count;
}

// asgBegin's continue path on the state the push path leaves (it sets the run open and held, its frame, target and
// batchStart = vertexCount, and smart.emitting false itself; l1sFine leaves smart.copy nullptr): asgRoom makes no room,
// no page is held, the premultiplied blend is set. The push path writes no command and draws no vertex, so these
// read now are what asgBegin would read.
L1S_IN bool l1sSwapOk(const CtrRenderer* r) {
    if (r->inFrame && (r->vertexCount + ASG_ROOM_VERTICES > r->vertexLimit ||
                       (gpuCmdBuf != nullptr && gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize)))
        return false;
    return r->addHold.page == nullptr && CITRO_WORD(r->citroBlendAt) == blendFuncWord(ASG_PREMULT);
}

// smartSpriteFine's true for the draw (and its smart.copy nullptr): an item whose verdict is known fine and clean,
// smartTexelSide on the draw's corners under SMART_FINE_SIDE with a margin (so a rounding of the four quotients
// other than smartSpriteFine's gives the same answer), smartPerDrawState, and ink in its box. False: ask
// smartSpriteFine.
L1S_IN bool l1sFine(CtrRenderer* r, const L1sItem* it, const float* px, const float* py, float alpha) {
    float sw = it->sw, sh = it->sh;
    if (!r->smart.active || 0.0f >= alpha || 0.0f >= sw || 0.0f >= sh || r->smart.itemState == nullptr || r->smart.itemInk == nullptr) return false;
    int32_t idx = it->idx;
    if (0 > idx || (uint32_t) idx >= r->originalTpagCount || 0 > it->tpag->texturePageId || !it->page->layoutKnown) return false;
    uint8_t v = r->smart.itemState[idx];
    if ((v & ITEM_FINE) == 0 || (v & ITEM_CLEAN) == 0) return false;
    float ux = (px[1] - px[0]) / sw, uy = (py[1] - py[0]) / sw, vx = (px[3] - px[0]) / sh, vy = (py[3] - py[0]) / sh;
    if (!(smartTexelSide(r, ux, uy, vx, vy) < SMART_FINE_SIDE * 0.999f)) return false;
    if (!smartPerDrawState(r)) return false;
    const uint8_t* ink = r->smart.itemInk[idx];
    return !(maxF((float) ink[0] - 0.0f, 0.0f) >= minF((float) ink[2] - 0.0f, sw) || maxF((float) ink[1] - 0.0f, 0.0f) >= minF((float) ink[3] - 0.0f, sh));
}

// What asgEnd's push path and then asgBegin's continue path leave changed, together: the batch pushed is popped back
// whole (its start, textures, plain flag and quads as they were), the run open and continued at this frame, target
// and vertex, and the sprite being emitted linearly. (The push's held-batch slot past h->count, which nothing reads,
// is not written.)
L1S_IN void l1sSwap(CtrRenderer* r) {
    asgRun.adjacent = false;
    asgRun.open = true;
    asgRun.frame = asgRun.endFrame = r->frame;
    asgRun.endVertex = r->vertexCount;
    asgRun.target = r->boundTarget;
    asgRun.cont = true;
    asgRun.word = blendFuncWord(ASG_PREMULT);
    r->batchTex = r->batchTexes[0];
    r->batchMultiOk = false;
    r->batchQuadsAuto = r->batchQuads;
    r->filterOverride = FILTER_LINEAR;
    r->smart.copy = nullptr;
    r->smart.straight = false;
    r->smart.emitting = true;
}

// The deferred asgEnd, for real: before anything the usual way does, and at the batch's or bucket's end.
L1S_IN void l1sFrontClose(CtrRenderer* r) {
    if (l1sFront.open == 0) return;
    l1sFront.open = 0;
    asgEnd(r, l1sFront.keep);
}
#define L1S_FRONT_END(r) l1sFrontClose(r)
#else
#define L1S_FRONT_END(r) ((void) 0)
#endif

// One draw: ctrDrawSprite's body after its corners, its asg bracket too (opened for a draw smartSpriteFine averages and
// closed after it), so the hold the next draw finds is the one asgEnd left.
static LEVER1_TEXT void l1sOne(CtrRenderer* r, const L1sItem* it, float x, float y, const float* m, uint32_t color, float alpha) {
    float px[4], py[4];
    l1sCorners(it, x, y, m, px, py);
    CtrColor c = makeColor(color, alpha);
    CtrColor cs[4] = { c, c, c, c };
    const TexturePageItem* t = it->tpag;
#if defined(L1S_FRONT)
    if (l1sFront.open != 0) {
        // The last draw's push path is due (l1sPushDue held at its end, and nothing has run since).
        if (l1sFine(r, it, px, py, alpha) && l1sSwapOk(r)) {
            l1sSwap(r);
            l1sFront.fused++;
            emitPageRegion(r, it->page, t->sourceX, t->sourceY, t->sourceX + t->sourceWidth, t->sourceY + t->sourceHeight, px, py, cs);
            if (!l1sPushDue(r)) l1sFrontClose(r); // else it stays open, with the same keep
            return;
        }
        CtrLever1_starsFell(L1S_FRONT_AWAY, r->base.runner != nullptr ? r->base.runner->frameCount : 0);
        l1sFrontClose(r);
    }
#endif
    bool linear = smartSpriteFine(r, it->idx, it->tpag, it->page, px, py, 0.0f, 0.0f, it->sw, it->sh, alpha);
    if (!linear && drawSymmetric(r, it->idx, it->tpag, it->page, px, py, cs)) return;
    int8_t keep = linear ? asgBegin(r) : 0;
    emitPageRegion(r, it->page, t->sourceX, t->sourceY, t->sourceX + t->sourceWidth, t->sourceY + t->sourceHeight, px, py, cs);
    if (!linear) return;
#if defined(L1S_FRONT)
    if (CtrLever1_frontOff == 0 && l1sPushDue(r)) {
        l1sFront.open = 1;
        l1sFront.keep = keep;
        l1sFront.opened++;
        return;
    }
#endif
    asgEnd(r, keep);
}

// CtrFbr_plainAt's held test (the add-hold's held run of this frame), as it reads it.
L1S_IN bool l1sHeld(const CtrRenderer* r) {
#ifdef CTRPORT_ASG_PROBE
    if (utaOff) return false;
#endif
#if defined(L1S_FRONT)
    // An open bracket: its deferred asgEnd takes the push path, which leaves the run open and held in this frame.
    if (l1sFront.open != 0) return true;
#endif
    return fbrAsg.open && r->addHold.mode == ADD_HOLD_HELD && r->frame == fbrAsg.endFrame;
}

// fbrTakes' count of a held draw: the frame's first counted call sets the gate from the last frame's count.
L1S_IN void l1sCount(const CtrRenderer* r) {
    if (fbrGateFrame != r->frame) {
#ifdef CTRPORT_ASG_PROBE
        fbrGateOn = fbrGateCalls >= utaGateProbe;
#else
        fbrGateOn = fbrGateCalls >= UTA_GATE_CALLS;
#endif
        fbrGateCalls = 0;
        fbrGateFrame = r->frame;
    }
    fbrGateCalls++;
#ifdef CTRPORT_ASG_PROBE
    if (!fbrGateOn) utaWhy[41]++;
    utaWhy[42]++;
#endif
}

// goDrawSprite's test (ctr_gameoverscreen.inc, the game-over unit's own pass): whether it does nothing for this object.
bool CtrGameover_plainRun(const DataWin* dw, int32_t object);

// lever1 C's batch (LEVER1_BATCH where lever1BatchNone holds: a run lever1 acts on, its item spanning tiles): how many
// positions are drawn here, from the first; 0 is lever1 C's hand-back (the runner draws them by CtrFbr_plainAt).
static LEVER1_TEXT int32_t lever1Stars(CtrRenderer* r, const float* xy, int32_t n) {
    if (CtrLever1_starsOff != 0 || 0 >= n) return 0;
    const Runner* runner = r->base.runner;
    int32_t frame = runner != nullptr ? runner->frameCount : 0;
    // goDrawSprite's own work (game over; the soul's draws: a plain run is of one object, its first drawable's), and
    // CtrFbr_plainAt's first refusal: lever1 C's way.
    const Instance* head = runner != nullptr && CtrUtk_batchAt != nullptr ? runner->cachedDrawables[CtrUtk_batchAt[0]].instance : nullptr;
    if (head == nullptr || !CtrGameover_plainRun(runner->dataWin, head->objectIndex) || !fbrFineItem(r, fbr.tpagIndex)) {
        CtrLever1_starsFell(L1S_RUN_BACK, frame);
        return 0;
    }
    L1sItem it;
    if (!l1sItem(r, fbr.tpagIndex, fbr.originX, fbr.originY, &it)) {
        CtrLever1_starsFell(L1S_RUN_FAULT, frame);
        return 0;
    }
    float m[4];
    l1sMatrix(fbr.xscale, fbr.yscale, fbr.angleDeg, m);
#ifdef CTRPORT_ASG_PROBE
    uint32_t need = utaGateProbe;
#else
    uint32_t need = UTA_GATE_CALLS;
#endif
    int32_t i = 0;
    L1S_STEADY_BEGIN();
    for (; n > i; i++) {
        // CtrFbr_plainAt's held test, after the draw before ended its bracket (asgEnd may leave the hold off: a first
        // average not adjacent to the last).
        bool held = l1sHeld(r);
        // R1: a held draw the gate answers off goes through only in a batch grouped by the side rule (lever1Sided);
        // else CtrFbr_plainAt refuses it, which the runner asks itself after this batch.
        if (held && !(fbrGateFrame == r->frame ? fbrGateOn != 0 : fbrGateCalls >= need) && lever1Sided == 0) break;
        if (held) l1sCount(r);
        L1S_STEADY_WAS();
        l1sOne(r, &it, xy[2 * i], xy[2 * i + 1], m, fbr.color, fbr.alpha);
        L1S_STEADY_NEXT(frame);
    }
    L1S_FRONT_END(r);
    L1S_STEADY_END();
    l1s.batches++;
    l1s.draws += (uint32_t) i;
    return i;
}

// A copies' bucket (m0bL1sFlushOne, under its bracket): each copy as a star is drawn. False: nothing was drawn (the item
// or its page could not be taken).
LEVER1_TEXT bool CtrLever1_starCopies(Renderer* renderer, int32_t tpagIndex, float originX, float originY, const CtrLever1Copy* copies,
                                      uint32_t count) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    L1sItem it;
    if (!l1sItem(r, tpagIndex, originX, originY, &it)) return false;
    float m[4];
#if defined(L1S_STEADY)
    int32_t frame = r->base.runner != nullptr ? r->base.runner->frameCount : 0;
#endif
    L1S_STEADY_BEGIN();
    for (uint32_t i = 0; count > i; i++) {
        const CtrLever1Copy* cp = &copies[i];
        if (i == 0 || fbrBits(cp->angle) != fbrBits(copies[i - 1].angle) || fbrBits(cp->xscale) != fbrBits(copies[i - 1].xscale) ||
            fbrBits(cp->yscale) != fbrBits(copies[i - 1].yscale))
            l1sMatrix(cp->xscale, cp->yscale, cp->angle, m);
        L1S_STEADY_WAS();
        l1sOne(r, &it, cp->x, cp->y, m, cp->color, cp->alpha);
        L1S_STEADY_NEXT(frame);
    }
    L1S_FRONT_END(r);
    L1S_STEADY_END();
    l1s.copies += count;
    return true;
}

// The copies' driver's item test before a copy joins a bucket (the item and page test of l1sItem, without taking the
// page): an item that doesn't span tiles of its page goes m0bLingerSprite's way.
LEVER1_TEXT bool CtrLever1_starItem(Renderer* renderer, int32_t tpagIndex) {
    return l1sSpans((const CtrRenderer*) renderer, tpagIndex);
}

#else // LEVER1_STARS_M0B
// =====[ the copies' driver (diag/ctr_m0b.inc, after ctr_m0b_fast.inc) ]=====
#define L1S_M0B_TEXT __attribute__((noinline, section(".text_m0b_lean")))
#define L1S_M0B_BSS __attribute__((section(".bss_lever1,\"aw\",%nobits @")))
// The state transcript (engine/src/cli/state_hash.c): whether it wraps the renderer's table, and the record its
// drawSprite wrapper makes, for draws that go past the table (StateHash_runFallback: ctr_m0b_fast.inc).
bool StateHash_hashing(void);
void StateHash_runDraw(int32_t tpag, float x, float y, float ox, float oy, float xs, float ys, float a, uint32_t c, float al);

// A panel's bucket: its copies in the pass's order, under the first one's piece (the later ones' are the same:
// m0bRunSamePiece), the union of their boxes in PC pixels, the first one's sequence, instance and object, and the
// place of its first copy in the waiting list.
typedef struct {
    ComposePiece piece;
    float pc[4];
    uint32_t seq, instance;
    uint16_t object;
    uint8_t first;
    uint32_t count;
    CtrLever1Copy copies[COMPOSE_LINGER_MAX];
} M0bL1sBucket;

// A resolved copy waiting for its brackets' answers (m0bL1sFlush): Compose_commit's inputs from its answer, every member
// Compose_commit, commitObserved and commitClear read (test_lever1_stars.py's commit-inputs cases list them from
// compose.c; the pieces are the buckets', and a waiting copy never clears), its slot, its pieces, their panels (a bit
// each) and the first one's panel. Its commit and transcript records wait for the backend's acceptance.
typedef struct {
    uint32_t maps, sequence;
    uint16_t resolver;
    uint8_t slot, pieces, panels, firstPanel, status, classAfter, dynamic, observers, writes;
    uint8_t observerMissing, observerCrossing, observerWritten, observerUnknown; // the runtime observers' results (commitObserved)
    uint8_t missingRows[2]; // known missing ink's PC rows (addMissingRows; obsread, merged at rcjoin r15)
    uint16_t missingCols[2]; // and its PC columns (a later opaque cover)
} M0bL1sPend;

// A pass draws each slot once (no take happens inside one ask), so a bucket and the list hold COMPOSE_LINGER_MAX.
static struct {
    int32_t tpag, depth;
    float ox, oy;
    uint32_t pends;
    M0bL1sBucket panel[2]; // by the piece's panel: 0 CTR_PLACE_TOP, 1 CTR_PLACE_BOTTOM
    M0bL1sPend pend[COMPOSE_LINGER_MAX];
} m0bL1s L1S_M0B_BSS;

// Whether an ask has copies due, as m0bLingerNext would take them (at the pass's end, flush: any left), without
// taking one. For the count of an ask the driver declines.
static inline bool m0bL1sDue(const M0b* m, int32_t depth, bool tile, int32_t key, bool flush) {
    if (m0bAsksWalk != 0) {
        uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
        return m0bRuleCopyNext(m->pool.copy, m->lingerLeft, count, depth, tile, key, flush) >= 0;
    }
    return flush ? m->lingerOrders > m->lingerAt : m0bLingerDue(m, depth, tile, key);
}

// A bucket's bracket refused: the reference's refusal of its first copy's piece (m0bPlacePiece: m0bRefuse with the
// reason, which ends the interval), counted as the stars' fault.
static L1S_M0B_TEXT void m0bL1sRefused(M0b* m, Runner* runner, Renderer* renderer, const M0bL1sBucket* b, uint32_t got) {
    M0bDraw d;
    memset(&d, 0, sizeof(d));
    d.res.pieces = &b->piece;
    d.res.count = 1;
    d.res.sequence = b->seq;
    d.instance = b->instance;
    d.object = b->object;
    d.call = COMPOSE_CALL_SPRITE;
    d.ink = 15;
    memcpy(d.pc, b->pc, sizeof(d.pc));
    d.refuse = (uint8_t) got;
    m0bRefuse(m, renderer, &d, got, 0);
    CtrLever1_starsFell(L1S_COPY_FAULT, runner->frameCount);
}

// A bucket's bracket and draw: 0, accepted (drawn, or the backend's own), or the refusal, with nothing drawn.
static L1S_M0B_TEXT uint32_t m0bL1sBracket(M0b* m, Runner* runner, Renderer* renderer, M0bL1sBucket* b) {
    uint32_t count = b->count;
    b->count = 0;
    int32_t depth = runner->drawDepth;
    runner->drawDepth = m0bL1s.depth;
    CtrPlaceDraw c;
    c.sequence = b->seq;
    c.instance = b->instance;
    c.object = b->object;
    c.call = COMPOSE_CALL_SPRITE;
    c.target = 0;
    c.pieces = 1;
    c.ink = 15;
    c.once = 0;
    c.extend = 0;
    c.alpha = 255;
    memcpy(c.bounds, b->pc, sizeof(c.bounds));
    c.moves = (const CtrPlaceMove*) &b->piece;
    c.list = nullptr;
    m->placeDraw = c;
    m->groupLast = 0;
    uint32_t got = m->backend->beginDraw(renderer, &m->placeDraw), refused = 0;
    bool emit = got == CTR_PLACE_WHOLE;
    if (got != CTR_PLACE_WHOLE && got != CTR_PLACE_WHOLE_NONE) {
        CtrPlacePiece pp;
        m0bRulePiece(&b->piece, &pp);
        uint32_t pgot = m->backend->piece(renderer, &pp);
        if (pgot == CTR_PLACE_EMIT) emit = true;
        else if (pgot >= CTR_PLACE_NO_GROUP) m0bL1sRefused(m, runner, renderer, b, refused = pgot);
    }
    if (emit && !CtrLever1_starCopies(renderer, m0bL1s.tpag, m0bL1s.ox, m0bL1s.oy, b->copies, count)) {
        CtrLever1_starsFell(L1S_COPY_FAULT, runner->frameCount);
        // Through the sprite entry, unrecorded (StateHash_runFallback): the settling makes each copy's record.
        for (uint32_t i = 0; count > i; i++) {
            const CtrLever1Copy* cp = &b->copies[i];
            StateHash_runFallback(renderer, BS_IN, m0bL1s.tpag, cp->x, cp->y, m0bL1s.ox, m0bL1s.oy, cp->xscale, cp->yscale, cp->angle, cp->color,
                                  cp->alpha);
        }
    }
    m->backend->endDraw(renderer);
    runner->drawDepth = depth;
    return refused;
}

// A copy's commit and counts, as m0bLingerSprite's after its draw (m0bAfter's commit: a copy has no lander).
static inline __attribute__((always_inline)) void m0bL1sCommit(M0b* m, const Runner* runner, const ComposeResolved* res) {
    Compose_commit(&m->cls, &m->frame, res);
    m->draws++;
    m->placedDraws++;
    m->placedPieces += res->count;
    m->lingerDrawn++;
    int32_t frame = runner->frameCount;
    if (0 > m->lingerFirst) m->lingerFirst = frame;
    m->lingerLast = frame;
    if (m0bh.mode == M0BH_RECORD && m0bh.why == M0BH_OK) m0bh.why = M0BH_NO_LINGER;
}

// Both panels' buckets drawn, then the waiting copies settled in the pass's order. The bucket whose first copy comes
// first is asked first; refused, the other is not drawn (the reference stops at its first refused piece). A copy is
// committed, with a transcript record a piece (m0bLingerSprite's drawSprite, which the transcript wraps), only when it
// comes before the first copy of a refused bucket: that copy and every later one are the reference's refusals (the
// backend's, then the ended interval's), not committed, not recorded. (On such a frame the accepted panel shows its
// later copies, which the reference would not draw: the interval ends there.)
static L1S_M0B_TEXT void m0bL1sFlush(M0b* m, Runner* runner, Renderer* renderer) {
    if (m0bL1s.pends == 0) return;
    M0bL1sBucket *a = &m0bL1s.panel[0], *b = &m0bL1s.panel[1];
    if (b->count != 0 && (a->count == 0 || a->first > b->first)) {
        M0bL1sBucket* t = a;
        a = b;
        b = t;
    }
    uint32_t until = m0bL1s.pends, drawnPanel = 2u;
    if (a->count != 0) {
        drawnPanel = a->piece.panel;
        if (m0bL1sBracket(m, runner, renderer, a) != 0) until = a->first, drawnPanel = 2u, b->count = 0;
    }
    if (b->count != 0 && m0bL1sBracket(m, runner, renderer, b) != 0) until = b->first;
    bool hashed = StateHash_hashing();
    for (uint32_t i = 0; m0bL1s.pends > i; i++) {
        const M0bL1sPend* e = &m0bL1s.pend[i];
        const ComposeLingerCopy* c = &m->pool.copy[e->slot];
        if (i >= until) {
            // The refused copy's first piece stays drawn and recorded when its bracket was accepted, as m0bPlacePiece's.
            if (i == until && hashed && e->pieces == 2u && e->firstPanel == drawnPanel)
                StateHash_runDraw(m0bL1s.tpag, c->x, c->y, m0bL1s.ox, m0bL1s.oy, c->xscale, c->yscale, c->angle, c->blend, c->alpha);
            m0bLingerRefuse(m, runner, e->slot, M0B_LR_ROUTE, i == until ? "the backend refused a piece" : "the interval has ended this frame");
            continue;
        }
        ComposeResolved res;
        res.pieces = nullptr; // read only by a clear's commit (commitClear)
        res.count = e->pieces;
        res.status = e->status;
        res.resolver = e->resolver;
        res.classAfter = e->classAfter;
        res.dynamic = e->dynamic;
        res.clears = 0;
        res.observers = e->observers;
        res.writes = e->writes;
        res.maps = e->maps;
        res.sequence = e->sequence;
        res.observerMissing = e->observerMissing;
        res.observerCrossing = e->observerCrossing;
        res.observerWritten = e->observerWritten;
        res.observerUnknown = e->observerUnknown;
        res.missingRows[0] = e->missingRows[0];
        res.missingRows[1] = e->missingRows[1];
        res.missingCols[0] = e->missingCols[0];
        res.missingCols[1] = e->missingCols[1];
        m0bL1sCommit(m, runner, &res);
        for (uint32_t k = 0; hashed && e->panels != 0 && e->pieces > k; k++)
            StateHash_runDraw(m0bL1s.tpag, c->x, c->y, m0bL1s.ox, m0bL1s.oy, c->xscale, c->yscale, c->angle, c->blend, c->alpha);
    }
    m0bL1s.pends = 0;
}

// A resolved copy put on the waiting list (its pieces' buckets, if any, are the caller's).
static inline __attribute__((always_inline)) uint32_t m0bL1sWait(uint32_t slot, const ComposeResolved* res, uint32_t panels) {
    uint32_t at = m0bL1s.pends++;
    M0bL1sPend* e = &m0bL1s.pend[at];
    e->maps = res->maps;
    e->sequence = res->sequence;
    e->resolver = res->resolver;
    e->slot = (uint8_t) slot;
    e->pieces = res->count;
    e->panels = (uint8_t) panels;
    e->firstPanel = res->count != 0 ? res->pieces[0].panel : 0u;
    e->status = res->status;
    e->classAfter = res->classAfter;
    e->dynamic = res->dynamic;
    e->observers = res->observers;
    e->writes = res->writes;
    e->observerMissing = res->observerMissing;
    e->observerCrossing = res->observerCrossing;
    e->observerWritten = res->observerWritten;
    e->observerUnknown = res->observerUnknown;
    e->missingRows[0] = res->missingRows[0];
    e->missingRows[1] = res->missingRows[1];
    e->missingCols[0] = res->missingCols[0];
    e->missingCols[1] = res->missingCols[1];
    return at;
}

// A copy the driver doesn't take: the buckets first (the order), then m0bLingerSprite with the instance and depth
// CtrM0b_lingerDrawTo had. had: the copy's answer, resolved here already (its sequence taken), which m0bBefore takes in
// place of resolving it again (m0bL1sHad); else nullptr, and m0bLingerSprite does all of it.
static L1S_M0B_TEXT void m0bL1sOld(M0b* m, Runner* runner, uint32_t slot, Instance* inst, int32_t depth, const ComposeResolved* had) {
    m0bL1sFlush(m, runner, runner->renderer);
    CtrLever1_starsFell(L1S_COPY_ONE, runner->frameCount);
    VMContext* vm = runner->vmContext;
    vm->currentInstance = inst;
    runner->drawDepth = depth;
    m0bL1sHad = had;
    m0bLingerSprite(m, runner, slot);
    m0bL1sHad = nullptr;
    vm->currentInstance = nullptr;
}

// CtrM0b_lingerDrawTo's copies due at this ask, drawn here. False: the ask isn't the driver's (the caller's loop
// draws them).
static L1S_M0B_TEXT bool m0bL1sDraw(M0b* m, Runner* runner, int32_t depth, bool tile, int32_t next, bool flush) {
    if (CtrLever1_starsOff != 0) return false;
    Renderer* renderer = runner->renderer;
    const DataWin* dw = renderer->dataWin;
    const int32_t key = flush ? INT32_MAX : m0bDrawKey(&runner->cachedDrawables[next - 1]);
    if (m0bMode != M0B_PLACED || m->refused != 0 || m->backend != &CtrPlace_emitter || m0bList != 0 || m0bTrace != 0 || m0bWatch >= 0 ||
        m0bFakeGroup != 0 || m0bUncut != 0 || m0bUniform != 0 || dw == nullptr || !CtrRenderer_bsAppBound(renderer) ||
        !m0bFastPlain(renderer->gmlMatrices[MATRIX_WORLD].m)) {
        if (m0bL1sDue(m, depth, tile, key, flush)) CtrLever1_starsFell(L1S_COPIES_BACK, runner->frameCount);
        return false;
    }
    const ComposeFrame* fr = &m->frame;
    float ix = fr->cx == 1.0f ? 1.0f : 1.0f / fr->cx, iy = fr->cy == 1.0f ? 1.0f : 1.0f / fr->cy;
    VMContext* vm = runner->vmContext;
    Instance* inst = vm->currentInstance;
    int32_t wasDepth = runner->drawDepth;
    vm->currentInstance = nullptr;
    m0bL1s.tpag = -1;
    m0bL1s.panel[0].count = m0bL1s.panel[1].count = 0;
    m0bL1s.pends = 0;
    for (int32_t si; (si = m0bLingerNext(m, depth, tile, key, flush)) >= 0;) {
        uint32_t slot = (uint32_t) si;
        // M0B_LINGER_LATE, as CtrM0b_lingerDrawTo says it.
        int32_t before = flush ? (int32_t) arrlen(runner->cachedDrawables) - 1 : next - 2;
        if (before >= 0 && arrlen(runner->cachedDrawables) > before) {
            const Drawable* p = &runner->cachedDrawables[before];
            if (m0bRuleCopyBefore(&m->pool.copy[slot], p->depth, p->type == DRAWABLE_TILE, m0bDrawKey(p)) && 8u > m->lingerLate++)
                logInfo("m0bl: room %d group %d: slot %d at depth %d is drawn after a drawable of depth %d (game frame %d; M0B_LINGER_LATE)\n",
                        (int) m->battle.room, (int) m->battle.group, (int) slot, (int) m->pool.copy[slot].depth, (int) p->depth,
                        (int) runner->frameCount);
        }
        const ComposeLingerCopy* c = &m->pool.copy[slot];
#ifdef COMPOSE_LINGER_EXCURSION
        if (Compose_lingerTracksExcursion(&m->pool, slot)) {
            m0bL1sOld(m, runner, slot, inst, wasDepth, nullptr);
            continue;
        }
#endif
        // The item: a frame, no scaled nine-slice (m0bLingerItem), and one the stars draw (it spans tiles of its page).
        uint32_t why = 0;
        int32_t tpag = m0bLingerItem(dw, c, &why);
        if (why != 0 || m->refused != 0 || !CtrLever1_starItem(renderer, tpag)) {
            m0bL1sOld(m, runner, slot, inst, wasDepth, nullptr);
            continue;
        }
        // m0bLingerSprite's box, which m0bBefore passes on as it is (plain, a copy's near and far 0: m0bRuleBounds), and
        // its frame-box widening (m0bQuad), which goes the old way. An odd box too (m0bFastTopWhole's halves).
        const Sprite* sp = &dw->sprt.sprites[c->sprite];
        float ox = (float) sp->originX, oy = (float) sp->originY;
        float r[4] = { 1.0f, 0.0f, 0.0f, 0.0f }, frameBox[4];
        M0bSprite spr = { tpag, ox, oy, c->xscale, c->yscale, c->angle, c->blend, c->alpha, 1 };
        if (m0bSpriteBox(r, renderer, tpag, c->x, c->y, ox, oy, c->xscale, c->yscale, c->angle, c->alpha) != COMPOSE_BOUNDS_ACTUAL ||
            m0bQuad(m, renderer, &spr, c->x, c->y, true, m->view, frameBox) != 0 || m0bFastOdd(r[0]) || m0bFastOdd(r[1]) || m0bFastOdd(r[2]) ||
            m0bFastOdd(r[3])) {
            m0bL1sOld(m, runner, slot, inst, wasDepth, nullptr);
            continue;
        }
        ComposeResolved res;
        // fableasriel (two cameras): as m0bLingerSprite's M0B_TC_LINGER_BEGIN/END around m0bBefore's resolve. The
        // cameras' set comes off, the copy is numbered after the frame's draws so far, and the cameras take the number
        // back at once, so the next copy's (and m0bL1sOld's own BEGIN) start from it.
        M0B_TC_LINGER_BEGIN(m, renderer);
        if (!m0bLingerResolve(m, slot, r, runner->viewCurrent == 0, &res)) {
            m->lingerSeen[slot / 32u] |= 1u << (slot % 32u);
            m->lingerDraws++;
            m->lingerWaits++;
            continue;
        }
        m->sequence++;
        M0B_TC_LINGER_END(m);
        // A commit that leaves the class state as the copies after it read it (Compose_resolve reads only its
        // resolver's class): such a copy can wait for its brackets. Any other is drawn and committed before the next
        // copy is resolved, m0bLingerSprite's way.
        bool waits = res.clears == 0 && (res.resolver == 0xFFFFu || res.classAfter == res.classBefore);
        float pc[4] = { (r[0] - fr->viewX) * ix, (r[1] - fr->viewY) * iy, (r[2] - fr->viewX) * ix, (r[3] - fr->viewY) * iy };
        if (waits && (res.count == 0 || m0bQuiet(renderer, &res, c->alpha, true))) {
            m->lingerSeen[slot / 32u] |= 1u << (slot % 32u);
            m->lingerDraws++;
            (void) m0bL1sWait(slot, &res, 0u);
            continue;
        }
        // Plain moves, at most one a panel, whole on the top (m0bFastTopWhole): a bucket's bracket draws them.
        bool plain = waits && res.count <= 2u && (res.writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_REFUSED)) == 0 &&
                     !(m->extendAny && m0bRuleExtends(m->extends, res.resolver));
        uint32_t seen = 0;
        for (uint32_t k = 0; plain && res.count > k; k++) {
            const ComposePiece* p = &res.pieces[k];
            plain = p->op == COMPOSE_OP_TRANSLATE && 1u >= p->panel && p->alpha == 255u && (p->flags & COMPOSE_PIECE_REPEAT) == 0 &&
                    (seen >> p->panel & 1u) == 0;
            seen |= 1u << p->panel;
        }
        if (plain) {
            CtrPlaceDraw chk;
            chk.ink = 15;
            chk.extend = chk.once = 0; // Sprite copies, not one-shot primitives.
            memcpy(chk.bounds, pc, sizeof(chk.bounds));
            plain = m0bFastTopWhole(&chk, res.pieces, res.count);
        }
        if (!plain) {
            m0bL1sOld(m, runner, slot, inst, wasDepth, &res);
            continue;
        }
        // The buckets drawn first at another item, origin or depth, or another piece on a panel.
        bool ends = m0bL1s.tpag != tpag || m0bL1s.ox != ox || m0bL1s.oy != oy || m0bL1s.depth != c->depth;
        for (uint32_t k = 0; !ends && res.count > k; k++) {
            const M0bL1sBucket* b = &m0bL1s.panel[res.pieces[k].panel];
            ends = b->count != 0 && !m0bRunSamePiece(&b->piece, &res.pieces[k]);
        }
        if (ends) {
            m0bL1sFlush(m, runner, renderer);
            m0bL1s.tpag = tpag, m0bL1s.ox = ox, m0bL1s.oy = oy, m0bL1s.depth = c->depth;
            // A refused bracket ended the interval: this copy and the later ones are the reference's refusals.
            if (m->refused != 0) {
                m0bL1sOld(m, runner, slot, inst, wasDepth, &res);
                continue;
            }
        }
        m->lingerSeen[slot / 32u] |= 1u << (slot % 32u);
        m->lingerDraws++;
        uint32_t at = m0bL1sWait(slot, &res, seen);
        CtrLever1Copy e = { c->x, c->y, c->xscale, c->yscale, c->angle, c->alpha, c->blend };
        for (uint32_t k = 0; res.count > k; k++) {
            const ComposePiece* p = &res.pieces[k];
            M0bL1sBucket* b = &m0bL1s.panel[p->panel];
            if (b->count == 0) {
                b->piece = *p;
                memcpy(b->pc, pc, sizeof(b->pc));
                b->seq = res.sequence;
                b->instance = c->instance;
                b->object = c->object;
                b->first = (uint8_t) at;
            } else {
                if (pc[0] < b->pc[0]) b->pc[0] = pc[0];
                if (pc[1] < b->pc[1]) b->pc[1] = pc[1];
                if (pc[2] > b->pc[2]) b->pc[2] = pc[2];
                if (pc[3] > b->pc[3]) b->pc[3] = pc[3];
            }
            b->copies[b->count++] = e;
        }
    }
    m0bL1sFlush(m, runner, renderer);
    runner->drawDepth = wasDepth;
    vm->currentInstance = inst;
    return true;
}
#endif // LEVER1_STARS_M0B
