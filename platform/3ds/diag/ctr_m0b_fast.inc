// ===[ The fast entries (compose_m0b_fast; a prototype) ]===
// With the pieces as the placement (compose_m0b = 9) and a backend that draws every piece (backend 2), most of what
// m0bBefore, m0bPlaceWay and m0bAfter do for a draw serves the existing route beside it: its class word, the layers
// it would use, the read-back, the counts of both, the piece list's number. None of it reaches the composer or the
// backend. The entries here make a whole sprite's draw, a sprite part's, a rectangle's and a text's with the rest only: what the composer is
// told (the site, the operands, the target, the instance, the sequence), the draw's context for the backend, each
// piece, the game's call under it, the commit and the landed bit. Each is the full entry's, field for field:
//   - a draw the short forms below do not cover goes to the full entry, whole, before anything is asked or drawn
//     (M0B_FAST_NO_*): the composer's answer is asked with the sequence number not yet taken, and Compose_resolve
//     writes no state, so the full entry asks again and gets the same answer;
//   - compose_m0b_fast = 2 is the shadow check: the full entries draw every draw, the short forms run beside them
//     and are compared (m0bFastCheckAsk, m0bFastCheckDraw). A difference is a FAIL line and a count in the report.
// Off (0, the default) nothing here runs and the entries are the full ones.
// Not kept on a fast draw: the existing route's reading (why, layers, the class word's marks), the counts made from
// it (the report's "the existing way" line, its answers by kind and by case, the view's left edge), and the piece
// list's number, so compose_m0b_list, the trace, the site watch and the group fixture turn the fast entries off
// for the run.
#define M0B_FAST_CODE __attribute__((noinline, section(".text_m0b_lean")))
#define M0B_FAST_IN static inline __attribute__((always_inline))

enum {
    M0B_FAST_OK = 0,
    M0B_FAST_NO_INSTANCE, // no drawing instance, or its object is none the composer takes
    M0B_FAST_NO_SITE,     // the object has draw rows (its call's site is asked), or an instance never asked is counted
    M0B_FAST_NO_TURN,     // a turned call (none since the sprite and part entries take turned calls; kept for the report's line)
    M0B_FAST_NO_MATRIX,   // the game's world matrix moves the draw
    M0B_FAST_NO_BOX,      // a box with a side that is no finite number, or one not proved (m0bSpriteBoxOf, m0bPartBoxOf: the full
                          // entry tells the composer unknown and counts it, M0B_BOX_UNKNOWN)
    M0B_FAST_NO_NEAR,     // a whole sprite that may hold the view (the quad test is the full entry's)
    M0B_FAST_NO_TARGET,   // a draw on a surface
    M0B_FAST_NO_ANSWER,   // the answer has a fill, a group piece, a pass or too many pieces
    M0B_FAST_NO_INTERVAL, // a refusal ended the interval in this frame
    M0B_FAST_NO_COVER,    // a draw that may cover missing ink for the read (m0bFastCoverDraw: the full entry notes covers)
    M0B_FAST_WHYS,
};

// What the composer is told of the draw, and its answer.
typedef struct {
    ComposeSite site;
    ComposeOperands op;
    uint32_t instance;
    Instance* inst;
    float rows[2]; // a text call's ink: the rows m0bTextRows gives, when `ink` says so
    uint8_t ink;   // a call whose bounds are not actual: the sides its rows bound (2 | 8), or 0
    uint8_t alpha; // the call's draw alpha (m0bAlphaByte), for CtrPlaceDraw.alpha: the entry sets it
} M0bFastAsk;
// A call's kind and its bounds' kind, in one word.
#define M0B_FAST_AS(call, kind) ((uint32_t) (call) | (uint32_t) (kind) << 8)
typedef struct {
    M0bFastAsk a;
    M0bDraw d; // the answer (res) and its extend, as m0bPartCopies reads them; the rest only for a refusal's line
    uint8_t whole;       // the backend took the draw whole at its bracket (CTR_PLACE_WHOLE or _WHOLE_NONE), else 0
    uint8_t unbracketed; // the backend was not told of the draw (m0bFastBegin): 1 the test word's draw of no pieces, 2 a draw
                         // the renderer's entry drops (compose_m0b_quiet, m0bQuiet), whose pieces are not placed
} M0bFastDraw;
// The pieces an entry places: none of a draw the renderer's entry drops; one call of a draw the backend took whole
// (none when nothing of it shows).
M0B_FAST_IN uint32_t m0bFastPieces(const M0bFastDraw* f) {
    if (f->whole != 0) return f->whole == CTR_PLACE_WHOLE ? 1u : 0u;
    return __builtin_expect(f->unbracketed == 2, 0) ? 0u : f->d.res.count;
}
// The composer's pieces are the interface's moves as they are (ctr_place_piece.h, CtrPlaceMove).
_Static_assert(sizeof(ComposePiece) == sizeof(CtrPlaceMove), "a move is a composer's piece");
_Static_assert(__builtin_offsetof(ComposePiece, panel) == __builtin_offsetof(CtrPlaceMove, panel) &&
                   __builtin_offsetof(ComposePiece, copy) == __builtin_offsetof(CtrPlaceMove, copy) &&
                   __builtin_offsetof(ComposePiece, op) == __builtin_offsetof(CtrPlaceMove, op) &&
                   __builtin_offsetof(ComposePiece, geom) == __builtin_offsetof(CtrPlaceMove, geom) &&
                   __builtin_offsetof(ComposePiece, clip) == __builtin_offsetof(CtrPlaceMove, clipIndex) &&
                   __builtin_offsetof(ComposePiece, flags) == __builtin_offsetof(CtrPlaceMove, flags) &&
                   __builtin_offsetof(ComposePiece, placement) == __builtin_offsetof(CtrPlaceMove, placement) &&
                   __builtin_offsetof(ComposePiece, alpha) == __builtin_offsetof(CtrPlaceMove, alpha) &&
                   __builtin_offsetof(ComposePiece, dx) == __builtin_offsetof(CtrPlaceMove, dx) &&
                   __builtin_offsetof(ComposePiece, dy) == __builtin_offsetof(CtrPlaceMove, dy) &&
                   __builtin_offsetof(ComposePiece, clipRect) == __builtin_offsetof(CtrPlaceMove, clip) &&
                   __builtin_offsetof(ComposeRect, x0) == 0 && __builtin_offsetof(ComposeRect, y0) == 2 && __builtin_offsetof(ComposeRect, x1) == 4 &&
                   __builtin_offsetof(ComposeRect, y1) == 6,
               "a move's fields are a composer's piece's");
_Static_assert((int) COMPOSE_PANEL_TOP == (int) CTR_PLACE_TOP && (int) COMPOSE_PANEL_BOTTOM == (int) CTR_PLACE_BOTTOM &&
                   (int) COMPOSE_OP_TRANSLATE == (int) CTR_PLACE_TRANSLATE && (int) COMPOSE_PIECE_DYNAMIC == (int) CTR_PLACE_MOVE_DYNAMIC &&
                   (int) COMPOSE_PIECE_UNCULLED == (int) CTR_PLACE_MOVE_UNCULLED && (int) COMPOSE_PLACEMENT_DYNAMIC == CTR_PLACE_MOVE_NO_KEY &&
                   (int) COMPOSE_PIECE_WIDE_ROW == (int) CTR_PLACE_MOVE_WIDE_ROW, "a move's values are a composer's piece's");

typedef struct {
    uint32_t draws, pieces;       // the fast entries' draws and their pieces since the last report
    uint32_t left[M0B_FAST_WHYS]; // the draws they gave to the full entries, by why
    // The shadow check (m0bFastArmed: a full entry is drawing a draw the short forms were asked first).
    uint8_t why;                  // their word for it
    M0bFastAsk ask;
    uint32_t asked, same, fail, said;
    uint32_t refusedIn; // the draws a backend refused inside (m0bFastRefused)
    uint32_t unbracketed, emptyKept; // draws of no pieces: not bracketed (the test word), bracketed all the same
} M0bFast;
static M0bFast m0bFast;

// ---[ The fallbacks of the fast entries and the runs, by name (no silent fallbacks) ]---
// Each "try X, else Y" in this file has a stable name. The first firing of a name since the last report logs
// "m0bf: FALLBACK <NAME> first at game frame N"; the report lines carry every name's count. Which are expected where
// is specified by the fallback table for each route.
enum {
    M0B_FALL_FAST_FULL,         // a fast entry gives its draw to the full entry (the why: M0B_FAST_NO_*; report line)
    M0B_FALL_FAST_REFUSED,      // a backend refused a piece inside a fast draw: the interval ends there
    M0B_FALL_FAST_TEST_REFUSAL, // the test word's refusal (compose_m0b_refuseat), made by the real backend
    M0B_FALL_RUN_LEFT,          // a run's position the fast entries do not answer: the runner draws it and the rest
    M0B_FALL_RUN_REFUSED,       // a refusal at a run's bracket: its later positions go back to the runner uncommitted
    M0B_FALL_RUN_BROKEN,        // the renderer's run cannot draw a position: the renderer's full draw, the run ends
    M0B_FALL_RUN_SINGLE_LEFT,   // a run's single position (CtrUtk_plainAt) the fast entries do not answer
    M0B_FALL_RUN_TURNED,        // a turned run's position: not answered, the full way
    M0B_FALL_RUN_SWARM,         // a batch with no drawable list (the swarm): not answered, one by one
    M0B_FALL_RUN_STEADY_ENDED,  // the guard ended the renderer's steady way after a placed batch (CTR_UTK_STEADY)
    M0B_FALL_RUN_SHADOW_LOST,   // the runs' shadow closed a position it never compared
    M0B_FALL_RUN_ARM_DEFERRED,  // a culled default draw left the next position eligible to prove the run
    M0B_FALL_RUN_GATED,         // a fine run's held frame whose gate says no (CtrFbr_m0bGated): the full draw, the run ends
    M0B_FALL_CAPTURE_REFUSED,   // read proof did not return a single map
    M0B_FALL_CAPTURE_COPY_FAILED, // the mapped read could not create a sprite
#if defined(CTRPORT_STRIPFRONT)
    // The strips front's frame of rows (CtrM0b_strips): each one sends the frame's rows one by one
    // through the entry (m0bFastPart), the way they go without the front.
    M0B_FALL_STRIP_LEFT,   // the fast entries are not drawing the frame (a refusal, a test word, a cover, an observer result)
    M0B_FALL_STRIP_SHAPE,  // a row the one bracket cannot carry: not 1-2 plain pieces at alpha 255 under REFLECT, or not row 0's
    M0B_FALL_STRIP_CROSS,  // a copy of one piece could reach the other piece's clip
    M0B_FALL_STRIP_PIECES, // the backend answered the one bracket with its pieces (or refused it)
    M0B_FALL_STRIP_QUIET,  // the rows' alpha is near 0 under compose_m0b_quiet: the entry drops each (expected before the flash)
    M0B_FALL_STRIP_DRAWS,  // a kind's draw callback could refuse a row's draw (none is registered: CTR_ROWS_NO_DRAWS)
    M0B_FALL_STRIP_PROOF,  // a row or a copy not certified under the puts (a row with no proved box the renderer may draw, a corner past the grid's numbers)
    M0B_FALL_STRIP_VIEW,   // the view or grid in force after the bracket is not the certified one
    M0B_FALL_STRIP_COPIES, // the frame's REFLECT copies could pass the batch's M0B_STRIP_COPIES slots (unexpected: the slots
                           // are 1.5x G255's measured peak; the frame goes one by one, same pictures, its batch lost)
#endif
    M0B_FALLS
};
static const char* const m0bFallName[M0B_FALLS] = {
    "M0B_FAST_FULL",     "M0B_FAST_REFUSED", "M0B_FAST_TEST_REFUSAL", "M0B_RUN_LEFT",          "M0B_RUN_REFUSED",          "M0B_RUN_BROKEN",
    "M0B_RUN_SINGLE_LEFT", "M0B_RUN_TURNED",   "M0B_RUN_SWARM",         "M0B_RUN_STEADY_ENDED", "M0B_RUN_SHADOW_LOST",
    "M0B_RUN_ARM_DEFERRED", "M0B_RUN_GATED", "M0B_CAPTURE_REFUSED", "M0B_CAPTURE_COPY_FAILED",
#if defined(CTRPORT_STRIPFRONT)
    "M0B_STRIP_LEFT", "M0B_STRIP_SHAPE", "M0B_STRIP_CROSS", "M0B_STRIP_PIECES", "M0B_STRIP_QUIET", "M0B_STRIP_DRAWS", "M0B_STRIP_PROOF", "M0B_STRIP_VIEW",
    "M0B_STRIP_COPIES",
#endif
};
_Static_assert(32 >= M0B_FALLS, "a fall's first firing is one bit of m0bFallSeen");
static uint32_t m0bFallCount[M0B_FALLS], m0bFallSeen;
static M0B_CODE void m0bFellFirst(uint32_t id, int32_t frame) {
    m0bFallSeen |= 1u << id;
    logInfo("m0bf: FALLBACK %s first at game frame %d\n", m0bFallName[id], (int) frame);
}
// Share the refusal counters and first-firing check across the exceptional paths.
static M0B_CODE void m0bFell(uint32_t id, int32_t frame) {
    m0bFallCount[id]++;
    if (__builtin_expect((m0bFallSeen >> id & 1u) == 0, 0)) m0bFellFirst(id, frame);
}
// The report's line of every name's count since the last one, and the first-firing marks cleared.
static M0B_CODE void m0bFallReport(void) {
    uint32_t any = 0;
    for (uint32_t i = 0; M0B_FALLS > i; i++) any |= m0bFallCount[i];
    if (any != 0) {
        char line[512];
        int32_t at = 0;
        for (uint32_t i = 0; M0B_FALLS > i && (int32_t) sizeof(line) - 48 > at; i++)
            if (m0bFallCount[i] != 0) at += snprintf(line + at, sizeof(line) - (size_t) at, " %s=%u", m0bFallName[i], (unsigned) m0bFallCount[i]);
        logInfo("m0bf: fallbacks since the last report:%s\n", line);
    }
    memset(m0bFallCount, 0, sizeof(m0bFallCount));
    m0bFallSeen = 0;
}

// Section 6.1 tests the untrimmed sprite frame, including when the stored item is smaller.
M0B_FAST_IN bool m0bFastFar(const M0b* m, float x, float y, float originX, float originY, float xscale, float yscale, float angleDeg) {
    return m0bRuleQuadFar(x, y, originX, originY, xscale, yscale, angleDeg, m->view);
}
// An infinity or no number (the exponent's bits all set).
M0B_FAST_IN bool m0bFastOdd(float v) {
    union {
        float f;
        uint32_t u;
    } b = { v };
    return (b.u << 1) >= 0xFF000000u;
}

// m0bBefore's `plain` (the world matrix leaves the draw where it is: w[0] and w[5] 1, w[1], w[4], w[12] and w[13] 0) by
// the bits, the same answer: 1.0f is one pattern, 0.0f two (the sign), and any other value (a no-number too) is
// neither. Six integer loads and one branch, where the float test is six compares, each its own branch.
M0B_FAST_IN bool m0bFastPlain(const float* w) {
    uint32_t a0, a1, a4, a5, a12, a13;
    memcpy(&a0, &w[0], 4);
    memcpy(&a1, &w[1], 4);
    memcpy(&a4, &w[4], 4);
    memcpy(&a5, &w[5], 4);
    memcpy(&a12, &w[12], 4);
    memcpy(&a13, &w[13], 4);
    return ((a0 ^ 0x3F800000u) | (a5 ^ 0x3F800000u) | ((a1 | a4 | a12 | a13) << 1)) == 0u;
}

// Whether backend 2's top panel shows each piece whole (m0bRuleB2Top, the full entry's test before its draw begins).
M0B_FAST_IN bool m0bFastTopWhole(const CtrPlaceDraw* c, const ComposePiece* pieces, uint32_t count) {
    for (uint32_t k = 0; count > k; k++) {
        CtrPlacePiece p;
        m0bRulePiece(&pieces[k], &p);
        if (m0bRuleB2Top(c, &p) != CTR_PLACE_EMIT) return false;
    }
    return true;
}

// This handles a sprite call whose item the pack proved opaque, while missing ink waits for a cover on the
// read's map. Only the full entry notes covers (m0bCoverNote, m0bCoverPiece), so the draw goes there; without this,
// the borders (fast entries, every one) never covered Muffet's missing rows, and those frames were refused.
M0B_FAST_IN bool m0bFastCoverDraw(const M0b* m, int32_t tpag) {
    if (0 > tpag || !m->readCover.mismatch || m->readCover.unknown || m->readCover.overflow) return false;
    for (uint32_t i = 0; i < m->coverItemCount; i++)
        if (m->coverItems[i] == (uint32_t) tpag) return true;
    return false;
}

// The cover ask, out of the per-draw ask (m0bFastAskOf), where it cost every
// draw of every scene a test (Asriel: +3.357 kI, no cover live). A frame whose read may take a cover
// (readCoverLive, set at the frame's start) gets the cover entries (m0bFastCoverSprite, m0bFastCoverPart: m0bFastFrame);
// the strips front and the waver ask once a call; the runs are off on such a frame (m0bRunTable: its drawSprite is not
// m0bFastSprite), so their positions come to the cover entry one by one. A batch commits no cover's mismatch
// (m0bFastEnd's note is the single entries'), so one ask a call answers each of its rows as the per-row ask did.
M0B_FAST_IN bool m0bFastCover(const M0b* m, int32_t tpag) {
    return __builtin_expect(m->readCoverLive, 0) && m0bFastCoverDraw(m, tpag);
}

// What the composer is told of a call, as m0bBefore tells it. as: the call and its bounds' kind. r: the
// bounds (m0bRuleBounds' of the box the full entry's wrapper passes). tpag: a sprite call's item, else -1. far: no
// quad (a part, a rectangle, a text; a whole sprite by m0bFastFar). M0B_FAST_OK, or why the full entry must make the
// draw. Reads only.
M0B_FAST_IN uint32_t m0bFastAskOf(const M0b* m, const Renderer* renderer, uint32_t as, int32_t tpag, const float* r, float x, float y, bool far,
                                  M0bFastAsk* a) {
    const VMContext* vm = renderer->runner->vmContext;
    Instance* inst = vm->currentInstance;
    if (inst == nullptr || 0 > inst->objectIndex || inst->objectIndex >= COMPOSE_MAX_OBJECTS) return M0B_FAST_NO_INSTANCE;
    uint32_t own = (uint32_t) inst->objectIndex;
    // m0bDrawnAs: m0bSiteOf's count is the full entry's to make, and so is a draw row's question.
    if (!inst->siteAsked && CtrM0b_createOn && (m->scoped[own / 32u] >> (own % 32u) & 1u) != 0) return M0B_FAST_NO_SITE;
    if ((m->sited[own / 32u] >> (own % 32u) & 1u) != 0 || m0bSansSpeechInst(m, inst)) return M0B_FAST_NO_SITE;
    if (!m0bFastPlain(renderer->gmlMatrices[MATRIX_WORLD].m)) return M0B_FAST_NO_MATRIX;
    // By the bits: this file is built with finite math, where a float test for a side that is no number is no test.
    if (m0bFastOdd(r[0]) || m0bFastOdd(r[1]) || m0bFastOdd(r[2]) || m0bFastOdd(r[3])) return M0B_FAST_NO_BOX;
    if (!far) return M0B_FAST_NO_NEAR;
    a->site.object = (uint16_t) m0bRuleSiteOf(inst->siteObject, own);
    // A tracked site's own draw: its excursion operand and record are m0bBefore's (m0bExcBefore, m0bExcAfter).
    if (__builtin_expect(m->excOn, 0) && COMPOSE_MAX_OBJECTS > a->site.object &&
        (m->excTracked[a->site.object / 32u] >> (a->site.object % 32u) & 1u) != 0)
        return M0B_FAST_NO_SITE;
    int32_t sub = vm->currentEventSubtype;
    a->site.event = vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                    : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW);
    a->site.call = (uint8_t) as;
    a->site.asset = 0 > tpag || m->sprites == nullptr || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES ? -1
                                                                                                                         : m->sprites[tpag];
    a->op.instY = (float) inst->y; m0bEntryOperands(&m->frame, inst, &a->op);
    a->op.x = x;
    a->op.y = y;
    a->op.bounds[0] = r[0];
    a->op.bounds[1] = r[1];
    a->op.bounds[2] = r[2];
    a->op.bounds[3] = r[3];
    a->op.boundsKind = (uint8_t) (as >> 8);
    if (a->site.call == COMPOSE_CALL_SPRITE) a->ink = 0;
    a->op.landed = CtrM0b_landed(inst) ? 1 : 0;
    a->op.quad = 0;
    a->op.excursion = 0; // (no tracked site, above)
    a->instance = inst->instanceId;
    a->inst = inst;
    return M0B_FAST_OK;
}

// The draw's context for the backend from the answer, as m0bPlaceWay fills it, and whether every piece is one the
// short loop draws: a full-alpha moved copy on a panel, drawn once, that backend 2's top panel shows whole. False: the full
// entry's draw (a faded copy, a fill, a group piece, a pass, a REPEAT piece or a refused one (m0bRepeatRefusal), or a top piece
// m0bRuleB2Top refuses, which the full entry refuses by name).
M0B_FAST_IN bool m0bFastDrawOf(const M0b* m, const ComposeResolved* res, const M0bFastAsk* a, CtrPlaceDraw* c) {
    if (res->count > COMPOSE_MAX_PIECES || (res->writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_REFUSED)) != 0) return false;
    uint32_t odd = 0;
    for (uint32_t k = 0; res->count > k; k++)
        odd |= (uint32_t) res->pieces[k].op | ((uint32_t) res->pieces[k].panel & ~1u) |
               ((uint32_t) res->pieces[k].flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR)) | (255u ^ res->pieces[k].alpha);
    if (odd != 0) return false; // COMPOSE_OP_TRANSLATE is 0, the panels are 0 and 1
    const ComposeFrame* fr = &m->frame;
    float q[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    uint32_t ink = 15;
    if (__builtin_expect(a->op.boundsKind == COMPOSE_BOUNDS_ACTUAL, 1)) {
        q[0] = a->op.bounds[0] - fr->viewX;
        q[1] = a->op.bounds[1] - fr->viewY;
        q[2] = a->op.bounds[2] - fr->viewX;
        q[3] = a->op.bounds[3] - fr->viewY;
        if (!(fr->cx == 1.0f && fr->cy == 1.0f)) { // a division by exactly 1 gives its dividend
            q[0] = q[0] / fr->cx;
            q[1] = q[1] / fr->cy;
            q[2] = q[2] / fr->cx;
            q[3] = q[3] / fr->cy;
        }
    } else { // a text: its rows, or nothing
        ink = a->ink;
        if (ink != 0) {
            q[1] = (a->rows[0] - fr->viewY) / fr->cy;
            q[3] = (a->rows[1] - fr->viewY) / fr->cy;
        }
    }
    c->sequence = res->sequence;
    c->instance = a->instance;
    c->object = a->site.object;
    c->call = a->site.call;
    c->target = 0;
    c->pieces = res->count;
    c->ink = (uint8_t) ink;
    c->once = 0;
    c->extend = 0;
    c->alpha = a->alpha;
    c->moves = nullptr; // (set after, by the producer's side of the seam)
    if (m->extendAny && m0bRuleExtends(m->extends, res->resolver)) {
        c->extend = (uint8_t) Compose_caseExtend(m->admission.interval, res->resolver);
        if (c->extend == COMPOSE_EXTEND_MIRROR_LEFT) return false; // the full sprite entry replaces the geometry
        c->ink = 0;
    }
    c->bounds[0] = q[0];
    c->bounds[1] = q[1];
    c->bounds[2] = q[2];
    c->bounds[3] = q[3];
    return m0bFastTopWhole(c, res->pieces, res->count);
}

// A fast entry's draw that is the full entry's: its count.
static M0B_CODE uint32_t m0bFastLeft(uint32_t why) {
    m0bFast.left[M0B_FAST_WHYS > why ? why : 0]++;
    m0bFallCount[M0B_FALL_FAST_FULL]++; // (counted, not logged first: it is the everyday way of a draw the fast entries leave)
    return why;
}

// A piece the backend refused, with the draw begun: the full entry's end of the interval (m0bRefuse), with what its
// line prints. The frame's later draws are the full entries' (M0b.refused).
static M0B_CODE void m0bFastRefused(M0b* m, Renderer* renderer, M0bFastDraw* f, uint32_t got, uint32_t index) {
    M0bDraw* d = &f->d;
    d->instance = f->a.instance;
    d->object = f->a.site.object;
    d->call = f->a.site.call;
    d->ink = m->placeDraw.ink;
    memcpy(d->pc, m->placeDraw.bounds, sizeof(d->pc));
    d->refuse = (uint8_t) got;
    m0bFast.refusedIn++;
    m0bFell(M0B_FALL_FAST_REFUSED, renderer->runner->frameCount);
    m0bRefuse(m, renderer, d, got, index);
}

// ---[ A test: a draw's pieces not cut to its box (compose_m0b_uncut = 1) ]---
// A fast draw with an actual box is drawn by every piece of its table placement, the ones its box misses too, where
// the cull is the only thing that parts the two lists (moved copies on a panel, none gated). The composer's own
// answer is put back before its history is written. The question it asks of a backend: does a piece the box misses
// leave the picture as it was? Run against run, by pictures.
static struct {
    const ComposePiece* pieces;
    uint8_t count, on;
    uint32_t draws, more, whole, left;
    ComposeResolved again;
} m0bFastUn;
static M0B_CODE void m0bFastUncutOf(const M0b* m, M0bFastDraw* f) {
    ComposeResolved* res = &f->d.res;
    const ComposeFrame* fr = &m->frame;
    if (f->a.op.boundsKind != COMPOSE_BOUNDS_ACTUAL || f->a.op.bounds[0] > f->a.op.bounds[2] || res->count > COMPOSE_MAX_PIECES) return;
    uint32_t place = COMPOSE_PLACEMENT_DYNAMIC;
    bool whole = res->count == 0;
    if (!whole) {
        place = res->pieces[0].placement;
    } else if (res->status == COMPOSE_RESOLVED_CULLED && (res->writes & COMPOSE_WRITE_LOST) == 0) {
        // Culled whole: the placement is the one the same row gives a box of no kind (no cull is made of it).
        static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
        ComposeOperands o = f->a.op;
        o.boundsKind = COMPOSE_BOUNDS_UNKNOWN;
        Compose_resolve(fr, &f->a.site, f->a.instance, &o, &target, &m->cls, m->sequence, &m0bFastUn.again);
        if (m0bFastUn.again.count != 0 && m0bFastUn.again.resolver == res->resolver) place = m0bFastUn.again.pieces[0].placement;
    }
    if (place >= fr->placementCount) {
        if (whole) m0bFastUn.left++;
        return;
    }
    const ComposePlacement* pl = &fr->placements[place];
    const ComposePiece* t = &fr->pieces[pl->first];
    if (res->count >= pl->count || pl->count > COMPOSE_MAX_PIECES) return;
    for (uint32_t k = 0; pl->count > k; k++) {
        if (t[k].op != COMPOSE_OP_TRANSLATE || t[k].panel > 1 || t[k].placement != place ||
            (t[k].flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS | COMPOSE_PIECE_DYNAMIC | COMPOSE_PIECE_REPEAT)) != 0) {
            m0bFastUn.left++;
            return;
        }
    }
    if (!m0bFastTopWhole(&m->placeDraw, t, pl->count)) { // a piece the top panel would cut: the composer's own list
        m0bFastUn.left++;
        return;
    }
    m0bFastUn.pieces = res->pieces;
    m0bFastUn.count = res->count;
    m0bFastUn.on = 1;
    m0bFastUn.draws++;
    m0bFastUn.more += (uint32_t) pl->count - res->count;
    if (whole) m0bFastUn.whole++;
    res->pieces = t;
    res->count = pl->count;
}
static M0B_CODE void m0bFastUncutEnd(M0bFastDraw* f) {
    f->d.res.pieces = m0bFastUn.pieces;
    f->d.res.count = m0bFastUn.count;
    m0bFastUn.on = 0;
}

// ---[ A row's answer for the frame (compose_m0b_uniform; the composer's mark) ]---
// compose.h, "A row's answer for the frame": the caller may skip Compose_commit for a draw whose answer is marked
// (Compose_answerUniform), and may keep per frame, by (site object, Compose_siteKey), what it worked out from a marked
// answer that Compose_keepable says holds for the frame's later draws of that key.
//   1: a fast draw whose answer is marked is not committed (m0bUniEnd). Nothing else changes.
//   2: the shadow check. Every draw is committed as before; beside it a second class state takes every commit but
//      the marked draws', and each fast draw is answered again from it (Compose_resolve is pure): any field or piece
//      that differs is a FAIL. The keep table is filled on a miss where Compose_keepable holds and the placement is not
//      fixed none (count 0: never kept; such keys are only counted), with the placement of
//      Compose_answerPlace, and each later draw of an entry's key is tested against the promise (the same resolver
//      and class bits; no observer, source or draw-dependent offset; status OK, DEFAULT or CULLED; none of FILL,
//      GATED, HOLDS, CROSSES; every surviving piece of that placement; the operands' landed bit, and status OK or
//      DEFAULT with pieces left, CULLED with none, and then the placement's writes and its maps where the box meets
//      PC's image, else none): any that differs is a FAIL. The table is only tested here, not used: a hit would spare the
//      producer little while Compose_resolve still runs for each draw (the cull's tail is not yet the producer's to
//      call). Both answers compared are Compose_resolve's on the draw's own operands (its ACTUAL bounds): never an
//      answer asked again on other bounds (such an oracle can take another resolver). Before a hit
//      may stand in for an answer, the answer it builds is to be compared with Compose_resolve's field for field
//      (pieces, count, maps, writes).
// Only in a tree whose composer has the mark (COMPOSE_ON_UNIFORM); elsewhere the hooks do nothing.
#ifdef COMPOSE_ON_UNIFORM
#define M0B_UNI_SLOTS 64u
typedef struct {
    uint32_t gen, key, place;
    uint16_t object, resolver;
    uint8_t classBits;
} M0bUniKeep;
static struct {
    uint32_t gen;          // Compose_frame calls, never reset: a keep entry is the frame's whose gen it holds
    ComposeClassState cls; // the shadow's class state: every commit but the marked draws'
    ComposeResolved again;
    M0bUniKeep keep[M0B_UNI_SLOTS];
    M0bUniKeep none[M0B_UNI_SLOTS]; // the keys a fixed-none answer would have filled: counted, never kept
    uint32_t draws, marked, asked, same, fail, said, hits, promised, broke, filled, notKeepable, collide, noneRefused, noneHits;
} m0bUni;
static M0B_CODE void m0bUniFrame(void) {
    m0bUni.gen++;
}
static M0B_CODE void m0bUniReset(void) {
    memset(&m0bUni.cls, 0, sizeof(m0bUni.cls));
}
// A full entry's draw (m0bAfter), shadow only: its commit to the shadow's class state, unless its answer is marked.
static M0B_CODE void m0bUniFull(const M0b* m, const ComposeResolved* res) {
    if (!Compose_answerUniform(&m->frame, res)) Compose_commit(&m0bUni.cls, &m->frame, res);
}
static M0B_CODE bool m0bUniSame(const ComposeResolved* a, const ComposeResolved* b) {
    if (a->count != b->count || a->status != b->status || a->resolver != b->resolver || a->classBefore != b->classBefore ||
        a->classAfter != b->classAfter || a->dynamic != b->dynamic || a->clears != b->clears || a->source != b->source ||
        a->observers != b->observers || a->writes != b->writes || a->landed != b->landed || a->maps != b->maps)
        return false;
    return a->count == 0 || memcmp(a->pieces, b->pieces, a->count * sizeof(ComposePiece)) == 0;
}
static M0B_CODE void m0bUniSay(const M0b* m, const char* what, const M0bFastDraw* f, uint32_t have, uint32_t want) {
    m0bUni.fail++;
    if (m0bUni.said >= 20) return;
    m0bUni.said++;
    logInfo("m0bu: FAIL %s: frame %u draw %u object %u key %08x resolver %u status %u count %u: %u, want %u\n", what, (unsigned) m->epoch,
            (unsigned) (m->sequence - 1u), (unsigned) f->a.site.object, (unsigned) Compose_siteKey(&f->a.site), (unsigned) f->d.res.resolver,
            (unsigned) f->d.res.status, (unsigned) f->d.res.count, (unsigned) have, (unsigned) want);
}
// The shadow check of one fast draw (compose_m0b_uniform = 2), before its own commit.
static M0B_CODE void m0bUniShadow(const M0b* m, const M0bFastDraw* f) {
    static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
    const ComposeResolved* res = &f->d.res;
    const ComposeFrame* fr = &m->frame;
    bool marked = Compose_answerUniform(fr, res);
    // The answer from a class state that skipped the marked draws' commits.
    Compose_resolve(fr, &f->a.site, f->a.instance, &f->a.op, &target, &m0bUni.cls, m->sequence - 1u, &m0bUni.again);
    m0bUni.asked++;
    if (m0bUniSame(&m0bUni.again, res)) m0bUni.same++;
    else m0bUniSay(m, "the answer without the marked commits", f, m0bUni.again.resolver, res->resolver);
    // The keep table.
    uint32_t key = Compose_siteKey(&f->a.site);
    M0bUniKeep* k = &m0bUni.keep[(f->a.site.object * 31u + (key ^ key >> 16)) % M0B_UNI_SLOTS];
    M0bUniKeep* n = &m0bUni.none[k - m0bUni.keep];
    if (n->gen == m0bUni.gen && n->object == f->a.site.object && n->key == key) {
        // A later draw of a key whose keepable answer was fixed none (count 0): what a keep would have answered.
        m0bUni.noneHits++;
    } else if (k->gen == m0bUni.gen && k->object == f->a.site.object && k->key == key) {
        m0bUni.hits++;
        const ComposePlacement* pl = &fr->placements[k->place];
        uint32_t bad = 0;
        if (!marked) bad |= 1;
        if (res->resolver != k->resolver) bad |= 2;
        if (res->classBefore != k->classBits || res->classAfter != k->classBits) bad |= 4;
        if (res->observers != 0 || res->source != COMPOSE_SOURCE_NONE || res->dynamic != 0) bad |= 8;
        if (res->status != COMPOSE_RESOLVED_OK && res->status != COMPOSE_RESOLVED_DEFAULT && res->status != COMPOSE_RESOLVED_CULLED) bad |= 16;
        if ((res->writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_GATED | COMPOSE_WRITE_HOLDS | COMPOSE_WRITE_CROSSES)) != 0) bad |= 32;
        if (res->count > pl->count) bad |= 64;
        for (uint32_t i = 0; res->count > i; i++)
            if (res->pieces[i].placement != k->place) bad |= 128;
        if (!Compose_keepable(fr, &f->a.site, res)) bad |= 256;
        // The words a hit cannot carry from the filling draw, by the host oracle's rules
        // (they change with the draw's box and operands): landed is the operands' bit; with pieces left the
        // status is OK, or DEFAULT under the default resolver; with none, CULLED.
        // A CULLED hit in full too (the writes and maps): m0bRuleKeepWords, bits 512 and 1024
        // (tools/compose/test_m0b_keep.py forces both cases through it).
        bad |= m0bRuleKeepWords(fr, &f->a.op, pl, res);
        if (bad == 0) m0bUni.promised++;
        else {
            m0bUni.broke++;
            m0bUniSay(m, "a keep entry's promise", f, bad, 0);
        }
    } else if (marked) {
        if (Compose_keepable(fr, &f->a.site, res)) {
            uint32_t p = Compose_answerPlace(fr, res);
            if (p == COMPOSE_ANSWER_NONE || p >= fr->placementCount) {
                m0bUniSay(m, "a keepable answer's placement", f, p, fr->placementCount);
            } else if (fr->placements[p].count == 0) {
                // A fixed-none placement (count 0) is never kept, whatever Compose_keepable
                // says. Its answer is writes LOST, landed 0 and maps carried unconditionally, which the keep oracle
                // does not model (m0bRuleKeepWords bit 1024). The fill is the guard: such keys are only counted.
                n->gen = m0bUni.gen;
                n->key = key;
                n->object = f->a.site.object;
                m0bUni.noneRefused++;
            } else {
                if (k->gen == m0bUni.gen) m0bUni.collide++;
                k->gen = m0bUni.gen;
                k->key = key;
                k->object = f->a.site.object;
                k->resolver = res->resolver;
                k->classBits = res->classBefore;
                k->place = p;
                m0bUni.filled++;
            }
        } else {
            m0bUni.notKeepable++;
        }
    }
    if (!marked) Compose_commit(&m0bUni.cls, fr, res);
}
// At a fast draw's end: whether to commit it.
M0B_FAST_IN bool m0bUniEnd(const M0b* m, const M0bFastDraw* f) {
    if (__builtin_expect(m0bUniform == 2, 0)) m0bUniShadow(m, f);
    m0bUni.draws++;
    if (!Compose_answerUniform(&m->frame, &f->d.res)) return true;
    m0bUni.marked++;
    return m0bUniform != 1;
}
static M0B_CODE void m0bUniReport(const M0b* m) {
    if (m0bUniform == 0) return;
    logInfo("m0bu: room %d group %d: %s: %u fast draws, %u marked (%s); shadow: %u asked, %u the same; keep table: %u hits, %u as "
            "promised, %u not, %u filled, %u marked but not keepable, %u collisions; fixed none: %u refused, %u later draws; %u FAIL\n",
            (int) m->battle.room, (int) m->battle.group, m0bUniform == 1 ? "marked commits skipped" : "the shadow check", (unsigned) m0bUni.draws,
            (unsigned) m0bUni.marked, m0bUniform == 1 ? "not committed" : "committed", (unsigned) m0bUni.asked, (unsigned) m0bUni.same,
            (unsigned) m0bUni.hits, (unsigned) m0bUni.promised, (unsigned) m0bUni.broke, (unsigned) m0bUni.filled, (unsigned) m0bUni.notKeepable,
            (unsigned) m0bUni.collide, (unsigned) m0bUni.noneRefused, (unsigned) m0bUni.noneHits, (unsigned) m0bUni.fail);
    m0bUni.draws = m0bUni.marked = m0bUni.asked = m0bUni.same = m0bUni.hits = m0bUni.promised = m0bUni.broke = m0bUni.filled = 0;
    m0bUni.notKeepable = m0bUni.collide = m0bUni.noneRefused = m0bUni.noneHits = 0; // (FAIL counts for the run)
}
#else
static M0B_CODE void m0bUniFrame(void) {}
static M0B_CODE void m0bUniReset(void) {}
static M0B_CODE void m0bUniFull(const M0b* m, const ComposeResolved* res) {
    (void) m;
    (void) res;
}
#endif

// The bracket of a fast draw (or a run's group) whose context is m->placeDraw: its pieces as moves when every one is
// a plain move (m0bFastDrawOf: each a TRANSLATE on a panel; here alpha 255 and no extend), else as pieces
// (CtrPlaceDraw.list), and the backend's answer. A draw it takes whole (CTR_PLACE_WHOLE, _WHOLE_NONE) has one game
// call or none and no piece call (m0bFastPieces, m0bFastPiece). The moves stay valid to the end bracket: they are
// the draw's own answer's pieces.
M0B_FAST_IN void m0bFastBracket(M0b* m, Renderer* renderer, M0bFastDraw* f) {
    uint32_t odd = m->placeDraw.extend;
    for (uint32_t k = 0; f->d.res.count > k; k++) odd |= 255u ^ f->d.res.pieces[k].alpha;
    if (odd == 0) {
        m->placeDraw.moves = (const CtrPlaceMove*) f->d.res.pieces;
        m->placeDraw.list = nullptr;
    } else {
        for (uint32_t k = 0; f->d.res.count > k; k++) m0bRulePiece(&f->d.res.pieces[k], &m->placeList[k]);
        m->placeDraw.moves = nullptr;
        m->placeDraw.list = m->placeList;
    }
    uint32_t got = m->backend->beginDraw(renderer, &m->placeDraw);
    f->whole = got == CTR_PLACE_WHOLE || got == CTR_PLACE_WHOLE_NONE ? (uint8_t) got : 0;
}

// The three steps the entries share. The first: the composer asked and the draw begun at the backend
// (M0B_FAST_OK), or nothing asked of the backend and nothing counted but the why: the full entry's draw.
static M0B_FAST_CODE uint32_t m0bFastBegin(Renderer* renderer, uint32_t as, int32_t tpag, const float* r, bool far, float x, float y,
                                           float alpha, M0bFastDraw* f) {
    M0b* m = m0bState;
    if (__builtin_expect(m->refused != 0, 0)) return m0bFastLeft(M0B_FAST_NO_INTERVAL);
    uint32_t why = m0bFastAskOf(m, renderer, as, tpag, r, x, y, far, &f->a);
    if (why == M0B_FAST_OK && !CtrRenderer_bsAppBound(renderer)) why = M0B_FAST_NO_TARGET;
    if (__builtin_expect(why != M0B_FAST_OK, 0)) return m0bFastLeft(why);
    static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
    Compose_resolve(&m->frame, &f->a.site, f->a.instance, &f->a.op, &target, &m->cls, m->sequence, &f->d.res);
    f->unbracketed = 0;
    f->whole = 0;
    if (f->d.res.count == 0 && m0bNoEmpty != 0 && (f->d.res.writes & COMPOSE_WRITE_FILL) == 0) {
        // The test word (compose_m0b_noempty = 1): a draw of no pieces is not bracketed at the backend. The interface
        // brackets every draw (ctr_place_piece.h: a group's run ends at a draw outside it), so this is a test until
        // that text says otherwise. Bracketed all the same: a draw after one that gave a group piece (its run may be
        // open, and this draw is outside it), and the uncut test's draws.
        if (m->groupLast == 0 && m0bUncut == 0) {
            f->unbracketed = 1;
            f->d.extend = COMPOSE_EXTEND_NONE;
            return M0B_FAST_OK;
        }
        m0bFast.emptyKept++;
    }
    if (m0bQuiet(renderer, &f->d.res, alpha, true)) { // (compose_m0b_quiet = 1: committed and landed at m0bFastEnd)
        f->unbracketed = 2;
        f->d.extend = COMPOSE_EXTEND_NONE;
        return M0B_FAST_OK;
    }
    if (__builtin_expect(!m0bFastDrawOf(m, &f->d.res, &f->a, &m->placeDraw), 0)) return m0bFastLeft(M0B_FAST_NO_ANSWER);
    if (__builtin_expect(m0bUncut != 0, 0) && m->placeDraw.extend == 0) { // the test: the placement's whole list
        m0bFastUncutOf(m, f);
        m->placeDraw.pieces = f->d.res.count;
    }
    f->d.extend = m->placeDraw.extend;
    m->groupLast = 0; // (a fast draw has no group piece: m0bFastDrawOf)
    m0bFastBracket(m, renderer, f);
    return M0B_FAST_OK;
}
// A piece to the backend, as m0bPlacePiece: its answer (CTR_PLACE_EMIT: the entry makes the game's call; a refusal:
// the entry's loop ends).
static M0B_FAST_CODE uint32_t m0bFastPiece(Renderer* renderer, M0bFastDraw* f, uint32_t index) {
    if (f->whole != 0) return CTR_PLACE_EMIT; // (the one call of a draw taken whole)
    M0b* m = m0bState;
    CtrPlacePiece p;
    const CtrPlacePiece* q = &p;
    if (m->placeDraw.list != nullptr) q = &m->placeList[index];
    else m0bRulePiece(&f->d.res.pieces[index], &p);
    uint32_t got = m->backend->piece(renderer, q);
    if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) m0bFastRefused(m, renderer, f, got, index);
    return got;
}
// After the draw's pieces, as m0bPlaceEnd and m0bAfter: the backend's bracket, the composer's history, the
// instance's landed bit, the counts that are kept.
static M0B_FAST_CODE void m0bFastEnd(Renderer* renderer, M0bFastDraw* f) {
    M0b* m = m0bState;
    const ComposeResolved* res = &f->d.res;
    if (__builtin_expect(f->unbracketed == 0, 1)) m->backend->endDraw(renderer);
    else if (f->unbracketed == 1) m0bFast.unbracketed++;
    if (__builtin_expect(m0bFastUn.on != 0, 0)) m0bFastUncutEnd(f); // the test's list: the composer's own answer again
    // Fast entries do not add cover tiles, but a later missing draw still invalidates the earlier tiles.
    if (m->readCoverLive && (res->observerMissing || res->observerUnknown))
        Compose_coverMismatch(&m->readCover, res->observerUnknown != 0);
    m->sequence++;
#ifdef COMPOSE_ON_UNIFORM
    if (__builtin_expect(m0bUniform == 0, 1) || m0bUniEnd(m, f)) Compose_commit(&m->cls, &m->frame, res);
#else
    Compose_commit(&m->cls, &m->frame, res);
#endif
    if (res->landed != 0 && !CtrM0b_landed(f->a.inst)) {
        CtrM0b_land(f->a.inst);
        m->landed++;
    }
    m->draws++;
    m->placedDraws++;
    m->placedPieces += res->count;
    m0bFast.draws++;
    m0bFast.pieces += res->count;
}

uint8_t CtrM0b_armProbe;
M0B_FAST_CODE void CtrM0b_deferArm(int32_t frame) {
    m0bFell(M0B_FALL_RUN_ARM_DEFERRED, frame);
}

// The drawSprite entry, upright or turned (the box bsSpritePlace gives; a turned sprite is never a quad).
static M0B_FAST_CODE void m0bFastSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                        float yscale, float angleDeg, uint32_t color, float alpha) {
    tpagIndex = m0bNapstaDrawItem(m0bState, renderer, tpagIndex);
    M0bFastDraw f;
#if defined(CTRPORT_HGSKIP_DIAG)
    // (lab HGS_LAB_LATE, 256: the first sprite after a skip in its frame forces a backend refusal, the late refusal's case)
    if (__builtin_expect((m0bHgsLab & 256u) != 0 && m0bHgsFrame == m0bGameFrame() && m0bHgsForced != m0bHgsFrame, 0)) m0bHgsForceLate(m0bState);
#endif
    float r[4];
    f.a.alpha = m0bAlphaByte(alpha);
    uint32_t raw = m0bSpriteBox(r, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, alpha);
    uint32_t kind = m0bBoxKindOf(raw);
    uint32_t why = m0bFastBegin(renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, kind), tpagIndex, r,
                                m0bFastFar(m0bState, x, y, originX, originY, xscale, yscale, angleDeg), x, y, alpha, &f);
    if (__builtin_expect(why != M0B_FAST_OK, 0)) {
        m0bDrawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        return;
    }
    if (CtrM0b_armProbe == M0B_PROBE_ARMED && m0bRunsOn && f.d.res.status == COMPOSE_RESOLVED_CULLED && m0bFastPieces(&f) == 0)
        CtrM0b_armProbe = M0B_PROBE_CULLED;
    m0bBoxUsed(renderer, raw, tpagIndex);
    for (uint32_t k = 0, n = m0bFastPieces(&f); n > k; k++) {
        uint32_t got = m0bFastPiece(renderer, &f, k);
        if (got == CTR_PLACE_EMIT) BS_IN->drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        else if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) break;
    }
    // The kept last draw (m0bRetainSprite): the full entry's check, from the fast answer. Placed whole: bracketed, and
    // no piece refused (a refusal sets m->refused; f.d.refuse is not the fast entry's).
    if (__builtin_expect(m0bRetainOn != 0, 0))
        m0bRetainSprite(renderer, &f.d.res, m0bState->refused == 0 && f.unbracketed == 0 && COMPOSE_MAX_PIECES >= f.d.res.count ? (1u << f.d.res.count) - 1u : 0u,
                        f.a.site.object, f.a.instance, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
    m0bFastEnd(renderer, &f);
}

// The drawSpritePart entry: a part upright or turned (m0bPartBox: a turned part's box is no bound of its ink), and under
// a resolver that extends its copies (m0bPartCopies; m0bRuleExtendPart makes none of a turned part). An upright part
// whose box is not proved is the full entry's.
static M0B_FAST_CODE void m0bFastPart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x,
                                      float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color,
                                      float alpha) {
    M0bFastDraw f;
    float r[4];
    f.a.alpha = m0bAlphaByte(alpha);
    uint32_t raw = m0bPartBox(r, renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, alpha);
    uint32_t kind = m0bBoxKindOf(raw);
    f.a.ink = 0; // a turned part's box: no ink for the backend (m0bFastDrawOf), as m0bPlaceWay gives a box not actual
    uint32_t why = m0bFastBegin(renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, kind), tpagIndex, r, true, x, y, alpha, &f);
    if (__builtin_expect(why != M0B_FAST_OK, 0)) {
        m0bDrawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha);
        return;
    }
    m0bBoxUsed(renderer, raw, tpagIndex);
    for (uint32_t k = 0, n = m0bFastPieces(&f); n > k; k++) {
        uint32_t got = m0bFastPiece(renderer, &f, k);
        if (got == CTR_PLACE_EMIT) {
            BS_IN->drawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha);
            if (f.d.extend != COMPOSE_EXTEND_NONE)
                m0bPartCopies(renderer, &f.d, k, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, color, alpha);
        } else if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) {
            break;
        }
    }
    m0bFastEnd(renderer, &f);
}

// The entries of a frame whose read may take a cover (m0bFastFrame installs them for readCoverLive only): a cover's draw
// to the full entry, which notes it (m0bCoverNote, m0bCoverPiece), every other to the fast one. After a refusal the
// fast entry gives the draw to the full one by that name (M0B_FAST_NO_INTERVAL), as before the claw-back.
static M0B_FAST_CODE void m0bFastCoverSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                             float xscale, float yscale, float angleDeg, uint32_t color, float alpha) {
    const M0b* m = m0bState;
    if (m->refused == 0 && m0bFastCover(m, tpagIndex)) {
        m0bFastLeft(M0B_FAST_NO_COVER);
        m0bDrawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        return;
    }
    m0bFastSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}
static M0B_FAST_CODE void m0bFastCoverPart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH,
                                           float x, float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY,
                                           uint32_t color, float alpha) {
    const M0b* m = m0bState;
    if (m->refused == 0 && m0bFastCover(m, tpagIndex)) {
        m0bFastLeft(M0B_FAST_NO_COVER);
        m0bDrawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha);
        return;
    }
    m0bFastPart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha);
}

#if defined(CTRPORT_STRIPFRONT)
// ---[ The strips front's rows, one bracket a frame (z_stripfront.c, CtrM0b_strips) ]---
// The strips front gives a frame's rows (each one part call of the strips after the renderer's clip, in the event's
// order, at the frame's colour and alpha) here in place of one entry call each. Pass 1 writes no state: each row is
// asked of the composer as m0bFastPart asks it (m0bFastAskOf, Compose_resolve at the row's own sequence). Asking every
// row before any commit gives each row the answer it gets one by one: Compose_resolve reads only the class state's
// cls[resolver] (chainPlace), and Compose_commit writes there the classAfter that resolve copied from it; the
// instance's landed bit, which a row's end may set, is carried from row to row here. Every row must be one or two
// plain moves at alpha 255 under REFLECT, with row 0's panels, offsets and clips (the backend's set is made of those:
// dpWhereAt). Each piece's REFLECT copies are made (m0bRuleExtendPart, the entry's rule) and none may reach the other
// piece's clip (m0bNatTake's test). Then one bracket with row 0's pieces as its moves (extend 0, ink 0), begun as a batch
// (CtrDrawpath_beginRows): a row whose box is not proved is asked as UNKNOWN, as m0bFastPart asks it, and is admitted
// when the renderer makes nothing of it or of its copies under every put. Taken whole, each row's draw callbacks
// (CtrDrawpath_rowDraw), its part, then piece 0's copies, then piece 1's (the native route's order, row after row); then
// the end bracket once, and for each row in order what m0bFastEnd does after it. Every other answer comes before anything
// is written or drawn, and names why (ctr_stripfront.h's CTR_STRIPS_*): the front counts it and sends each row to the
// table, which draws it as it goes. A table whose part entry is not m0bFastPart is CTR_STRIPS_HOLD_RECORD on the frame a
// frame hold records (m0bhPart over m0bFastPart: m0bStripsHoldRecord), CTR_STRIPS_HANDOVER on a split frame after the
// adapter's own expected hand-over ended the interval (m0baHandover sets handedOver; m0bAdmit clears it),
// CTR_STRIPS_ROUTE on any other split frame (the existing Split route, or a test word's entry) and CTR_STRIPS_UNSPLIT
// otherwise (Original, the unsplit census, backend 2); a refusal here is a named fall (M0B_STRIP_*), counted by m0bFell,
// and CTR_STRIPS_QUIET, CTR_STRIPS_UNBATCHED or CTR_STRIPS_FELL by the name's class (m0bStripsFall).
#include "ctr_drawpath_rows.h"
_Static_assert(sizeof(CtrStripPart) == sizeof(ComposeExtendPart) && __builtin_offsetof(CtrStripPart, sx) == __builtin_offsetof(ComposeExtendPart, sx) &&
                   __builtin_offsetof(CtrStripPart, sy) == __builtin_offsetof(ComposeExtendPart, sy) &&
                   __builtin_offsetof(CtrStripPart, sw) == __builtin_offsetof(ComposeExtendPart, sw) &&
                   __builtin_offsetof(CtrStripPart, sh) == __builtin_offsetof(ComposeExtendPart, sh) &&
                   __builtin_offsetof(CtrStripPart, x) == __builtin_offsetof(ComposeExtendPart, x) &&
                   __builtin_offsetof(CtrStripPart, y) == __builtin_offsetof(ComposeExtendPart, y) &&
                   __builtin_offsetof(CtrStripPart, xs) == __builtin_offsetof(ComposeExtendPart, xs) &&
                   __builtin_offsetof(CtrStripPart, ys) == __builtin_offsetof(ComposeExtendPart, ys),
               "a strip row is a part as the extend rule takes it");
_Static_assert(__builtin_offsetof(ComposePiece, dy) == __builtin_offsetof(ComposePiece, dx) + 4 &&
                   __builtin_offsetof(ComposePiece, clipRect) == __builtin_offsetof(ComposePiece, dx) + 8 && sizeof(ComposeRect) == 8,
               "a piece's offsets and clip are 16 bytes from dx");
#define M0B_STRIP_ROWS 80u    // z_stripfront.c's table (its flush keeps a frame's rows within it)
#define M0B_STRIP_PIECES 2u   // a row's pieces: the batch admits only rows of 1 or 2 (CtrM0b_strips, STRIP_SHAPE before a copy)
#define M0B_STRIP_COPIES 64u  // a frame's REFLECT copies: G255's peak is 26 (every window, p99 24; stripport sp3-peak), x 1.5
                              // up to a power of 2; the guard keeps a piece's most (16) to spare, so every frame of up to 48 is batched
_Static_assert(M0B_STRIP_PIECES == 2u && COMPOSE_MAX_PIECES >= M0B_STRIP_PIECES,
               "two pieces a row: the hinge gap, the cross test and CtrDrawpathRows.copyN are for two");
// Pass 1 resolves each row into one scratch answer and keeps what the commit needs in the row's record: the answer's
// header (ComposeResolved up to `own`) and its pieces, copied (they may be in the scratch's `own`). m0bStripLoad puts
// a row's answer back in the scratch, its pieces the record's, for the bracket's callbacks, the commit and the draw check.
typedef struct {
    uint8_t head[__builtin_offsetof(ComposeResolved, own)];
    ComposePiece piece[M0B_STRIP_PIECES];
} M0bStripRow;
_Static_assert(__builtin_offsetof(ComposeResolved, own) == 20u + sizeof(void*) &&
                   __builtin_offsetof(M0bStripRow, piece) == __builtin_offsetof(ComposeResolved, own),
               "a row's record is the answer's header (24 bytes on the 3DS), then its pieces, as in ComposeResolved");
static ComposeResolved m0bStripScratch;
static M0bStripRow m0bStripRow[M0B_STRIP_ROWS];
static ComposeExtendPart m0bStripCopy[M0B_STRIP_COPIES];
static uint8_t m0bStripCopyN[M0B_STRIP_ROWS][M0B_STRIP_PIECES], m0bStripUnknown[M0B_STRIP_ROWS];
static struct {
    uint32_t asked, taken, rows, whole, keyed, unknown, holdRecord;
    uint32_t copies[2], gapIn[2], gapBelow[2]; // by the panel of the copy's piece (0 top, 1 bottom)
    float gap[2];                              // the last frame's hinge gap: [the first piece's last line, the other's first)
#if defined(CTRPORT_DRAWCHECK)
    uint32_t again, differ;
#endif
} m0bStrip;

// A row as m0bFastPart asks for it: the current adapter's box (m0bPartBox: grid-aware, or the placed route's PC box)
// and the kind the composer is told (m0bBoxKindOf), with the call's alpha. A box not proved is told UNKNOWN, as
// m0bFastPart tells it. *unknown: 0 for a proved box, else 1 + the box's reason above M0B_BOX_UNPROVED, which
// m0bFastPart counts after its ask (m0bBoxUsed) and the batch counts at the row's commit (m0bBoxNote).
_Static_assert(M0B_BOX_COLD_COPY - M0B_BOX_UNPROVED + 1 < 256 && (int) COMPOSE_BOUNDS_ACTUAL < (int) M0B_BOX_UNPROVED, "a row's box reason in a byte");
M0B_FAST_IN uint32_t m0bStripAsk(M0b* m, Renderer* renderer, int32_t tpag, const CtrStripPart* q, float alpha, M0bFastAsk* a, uint8_t* unknown) {
    float r[4];
    uint32_t raw = m0bPartBox(r, renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, alpha);
    *unknown = raw >= M0B_BOX_UNPROVED ? (uint8_t) (raw - M0B_BOX_UNPROVED + 1u) : 0u;
    a->alpha = m0bAlphaByte(alpha);
    a->ink = 0;
    return m0bFastAskOf(m, renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, m0bBoxKindOf(raw)), tpag, r, q->x, q->y, true, a);
}
// Row j's answer back in the scratch: its header, its pieces the record's (they live to the end bracket).
M0B_FAST_IN const ComposeResolved* m0bStripLoad(uint32_t j) {
    memcpy(&m0bStripScratch, m0bStripRow[j].head, sizeof(m0bStripRow[j].head));
    m0bStripScratch.pieces = m0bStripRow[j].piece;
    return &m0bStripScratch;
}

// The falls whose class is expected (tools/analysis/fallback_table.json grades each name so): a frame the fast entries
// do not draw (a refusal or a lab word, each logged by its own name) or one the batch does not carry by design, its rows
// one by one through m0bFastPart with the same pictures. Every other strip fall is a failure of the batch (unexpected).
#define M0B_STRIP_UNBATCHED (1u << M0B_FALL_STRIP_LEFT | 1u << M0B_FALL_STRIP_SHAPE | 1u << M0B_FALL_STRIP_CROSS)
static M0B_CODE __attribute__((noinline)) uint32_t m0bStripsFall(uint32_t id, int32_t frame) {
    m0bFell(id, frame);
    return id == M0B_FALL_STRIP_QUIET ? CTR_STRIPS_QUIET : (M0B_STRIP_UNBATCHED >> id & 1u) != 0 ? CTR_STRIPS_UNBATCHED : CTR_STRIPS_FELL;
}
// The frame a frame hold records (ctr_m0b_hold.inc: m0bhInstall's M0BH_RECORD puts m0bhPart over the adapter's
// m0bFastPart): its held passes draw again the calls it keeps, and a batch would not be among them. So the rows go one
// by one through the recorder to m0bFastPart, as without the front (STRIP_HOLD_RECORD, expected). The first in a
// report's interval is named with its game frame; the report counts them.
static M0B_CODE __attribute__((noinline)) uint32_t m0bStripsHoldRecord(int32_t frame) {
    if (m0bStrip.holdRecord++ == 0)
        logInfo("m0bf: strips front: game frame %d is a frame hold's recording (m0bh): its rows go one by one through the recorder "
                "(STRIP_HOLD_RECORD, expected)\n", (int) frame);
    return CTR_STRIPS_HOLD_RECORD;
}
#if defined(CTRPORT_HGSKIP)
#include "ctr_hgskip.inc" // (hgskip, lab only: m0bHgsEnter, m0bHgsAsk and m0bHgsSkip, asked below)
#define M0B_HGS_SKIPPED hgsSkip
#else
#define M0B_HGS_SKIPPED false
#endif

M0B_FAST_CODE uint32_t CtrM0b_strips(Renderer* renderer, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha) {
    if (renderer->vtable->drawSpritePart != m0bFastPart && renderer->vtable->drawSpritePart != m0bFastCoverPart) {
        const Bs* bs = bsState.bs;
        // Split: the frame is armed, or a split scene's frame that was not (no bottom target) and goes the game's own
        // way. Not: no split scene, and the unsplit census' and backend 2's frames, whose stand-in (m0bDpViews) puts
        // its own table in and arms nothing.
        bool split = bsState.armed || (bs != nullptr && renderer->vtable == bs->inner);
        if (!split) return CTR_STRIPS_UNSPLIT;
        if (renderer->vtable->drawSpritePart == m0bhPart && m0bh.mode == M0BH_RECORD &&
            (m0bh.inner.drawSpritePart == m0bFastPart || m0bh.inner.drawSpritePart == m0bFastCoverPart))
            return m0bStripsHoldRecord(renderer->runner->frameCount);
        // The route's cause, from the adapter's state: its own expected hand-over (holds off, the interval or battle
        // over, a new admission: m0baHandover's class) ended the interval and nothing is admitted since, so the existing
        // route draws by the adapter's choice. Any other cause (another end, a frame left, a test word) is the route's.
        const M0b* m = m0bState;
        if (m != nullptr && !m->admitted && m->handedOver) return CTR_STRIPS_HANDOVER;
        return CTR_STRIPS_ROUTE;
    }
    M0b* m = m0bState;
    int32_t frame = renderer->runner->frameCount;
    m0bStrip.asked++;
#if defined(CTRPORT_HGSKIP)
    if (m0bHgSkipOn != 0) m0bHgsEnter(frame); // (every call of the frame, before pass 1 can return)
#endif
    if (m->refused != 0 || m0bUniform != 0 || m0bUncut != 0 || m0bFastUn.on != 0 || n > M0B_STRIP_ROWS || !CtrRenderer_bsAppBound(renderer))
        return m0bStripsFall(M0B_FALL_STRIP_LEFT, frame);
    if (m0bQuietOn != 0 && !(alpha >= 0.0625f)) return m0bStripsFall(M0B_FALL_STRIP_QUIET, frame); // (m0bQuiet's first look)
    // A cover's rows go one by one to the cover entry, which gives each to the full entry (m0bFastCover: once a call).
    if (m0bFastCover(m, tpag)) return m0bStripsFall(M0B_FALL_STRIP_LEFT, frame);
    static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
    const ComposeFrame* fr = &m->frame;
    M0bFastAsk a;
    CtrPlaceDraw c;
    const ComposePiece* p0 = nullptr;
    uint32_t count = 0, nc = 0, keyed = 0, landed = 0, gapOn = 0;
    uint32_t cp[2] = { 0, 0 }, gi[2] = { 0, 0 }, gb[2] = { 0, 0 };
    float g0 = 0.0f, g1 = 0.0f;
    for (uint32_t j = 0; n > j; j++) {
        const CtrStripPart* q = &parts[j];
        if (m0bStripAsk(m, renderer, tpag, q, alpha, &a, &m0bStripUnknown[j]) != M0B_FAST_OK) return m0bStripsFall(M0B_FALL_STRIP_LEFT, frame);
        if (j == 0) landed = a.op.landed;
        a.op.landed = (uint8_t) landed; // (an earlier row's end lands the instance before the next row asks)
        ComposeResolved* res = &m0bStripScratch;
        Compose_resolve(fr, &a.site, a.instance, &a.op, &target, &m->cls, m->sequence + j, res);
        // A row's record keeps no observer results (they follow `own`): live read cover or not, the row entries commit them.
        if ((res->observerMissing | res->observerUnknown | res->observerCrossing | res->observerWritten) != 0)
            return m0bStripsFall(M0B_FALL_STRIP_LEFT, frame);
        if (res->landed != 0) landed = 1;
        uint32_t ext = m->extendAny && m0bRuleExtends(m->extends, res->resolver) ? (uint8_t) Compose_caseExtend(m->admission.interval, res->resolver) : 0u;
        uint32_t odd = ((uint32_t) res->count - 1u > M0B_STRIP_PIECES - 1u ? 1u : 0u) | (res->writes & COMPOSE_WRITE_FILL) |
                       (ext != COMPOSE_EXTEND_REFLECT ? 1u : 0u);
        if (j == 0) {
            if (odd == 0 && !m0bFastDrawOf(m, res, &a, &c)) odd = 1;
            p0 = res->pieces;
            count = res->count;
        } else if (res->count != count) {
            odd = 1;
        }
        for (uint32_t k = 0; odd == 0 && res->count > k; k++) {
            const ComposePiece* p = &res->pieces[k];
            odd |= (uint32_t) p->op | ((uint32_t) p->panel & ~1u) | (255u ^ p->alpha) | (p->flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS));
            odd |= (uint32_t) (p->panel != p0[k].panel) | (uint32_t) (memcmp(&p->dx, &p0[k].dx, 16) != 0);
            keyed |= (uint32_t) (p->flags != p0[k].flags || p->placement != p0[k].placement || p->copy != p0[k].copy || p->geom != p0[k].geom ||
                                 p->clip != p0[k].clip);
        }
        if (odd != 0) return m0bStripsFall(M0B_FALL_STRIP_SHAPE, frame);
        // The answer kept to the commit (count is at most M0B_STRIP_PIECES: the test above), the scratch the next row's.
        memcpy(m0bStripRow[j].head, res, sizeof(m0bStripRow[j].head));
        memcpy(m0bStripRow[j].piece, res->pieces, sizeof(ComposePiece) * count);
        if (j == 0) p0 = m0bStripRow[0].piece;
        if (j == 0 && count == 2) { // the hinge gap of the pieces' shown rows (extendRows, then the composer's lines)
            float r[2][2];
            for (uint32_t k = 0; 2u > k; k++) {
                r[k][0] = fr->viewY + fr->cy * ((float) p0[k].clipRect.y0 - p0[k].dy);
                r[k][1] = fr->viewY + fr->cy * ((float) p0[k].clipRect.y1 - p0[k].dy);
            }
            uint32_t lo = r[0][0] > r[1][0] ? 1u : 0u;
            g0 = r[lo][1], g1 = r[1u - lo][0];
            gapOn = g1 > g0 ? 1u : 0u;
        }
        ComposeExtendPart part = { q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys };
        // The draw path walks every count of a row (dpRowsSure: copyN[j][0] + copyN[j][1]): a row of fewer pieces than
        // the record's must not keep an earlier frame's (the table is static).
        for (uint32_t k = count; M0B_STRIP_PIECES > k; k++) m0bStripCopyN[j][k] = 0;
        for (uint32_t k = 0; count > k; k++) {
            if (nc + COMPOSE_EXTEND_REFLECT_MAX > M0B_STRIP_COPIES) return m0bStripsFall(M0B_FALL_STRIP_COPIES, frame);
            ComposeExtendPart* out = &m0bStripCopy[nc];
            uint32_t got = m0bRuleExtendPart(COMPOSE_EXTEND_REFLECT, 0.0f, &part, &res->pieces[k], fr->viewY, fr->cy, out);
            m0bStripCopyN[j][k] = (uint8_t) got;
            uint32_t panel = p0[k].panel;
            for (uint32_t i = 0; got > i; i++) {
                const ComposeExtendPart* e = &out[i];
                if (count == 2) { // m0bNatTake's test against the other piece's clip, a pixel wider each way
                    const CtrPlaceMove* o = (const CtrPlaceMove*) &p0[1u - k];
                    float x0 = e->x, x1 = e->x + e->sw * e->xs, y0 = e->y, y1 = e->y + e->sh * e->ys;
                    if (x0 > x1) { float t = x0; x0 = x1; x1 = t; }
                    if (y0 > y1) { float t = y0; y0 = y1; y1 = t; }
                    x0 = (x0 - fr->viewX) / fr->cx + o->dx, x1 = (x1 - fr->viewX) / fr->cx + o->dx;
                    y0 = (y0 - fr->viewY) / fr->cy + o->dy, y1 = (y1 - fr->viewY) / fr->cy + o->dy;
                    if (!(x0 >= (float) o->clip[2] + 1.0f || (float) o->clip[0] - 1.0f >= x1 || y0 >= (float) o->clip[3] + 1.0f ||
                          (float) o->clip[1] - 1.0f >= y1))
                        return m0bStripsFall(M0B_FALL_STRIP_CROSS, frame);
                }
                // The part's own rows the copy repeats, against the hinge gap (evidence for drawcheck's A255 question).
                float lo = part.y + (e->sy - part.sy) * part.ys, hi = lo + e->sh * part.ys;
                cp[panel]++;
                if (gapOn != 0 && hi > g0 && g1 > lo) gi[panel]++;
                else if (gapOn != 0 && lo >= g1) gb[panel]++;
            }
            nc += got;
        }
    }
    // The bracket: row 0's context (m0bFastDrawOf), its pieces the moves, the copies this file's.
    c.extend = 0;
    c.ink = 0;
    c.moves = (const CtrPlaceMove*) p0;
    c.list = nullptr;
    if (m->backend != &CtrPlace_emitter) return m0bStripsFall(M0B_FALL_STRIP_PIECES, frame); // (the batch is that backend's)
#if defined(CTRPORT_HGSKIP)
    // hgskip (lab): the predicate is read before the bracket (its group term is the backend's state before this call),
    // and the skip is taken only inside a bracket the backend admitted: beginRows, every later row's
    // rowDraw and endDraw run as when drawn, so the draw path's set, repeat and kinds state and its draw ordinals are
    // the control's; only the parts' drawSpritePart calls are left out.
    const uint32_t hgsWhy = m0bHgSkipOn != 0 ? m0bHgsAsk(renderer, m, p0, count, frame) : HGS_N;
#endif
    const CtrDrawpathRows batch = { parts, (const CtrStripPart*) m0bStripCopy, m0bStripCopyN, m0bStripUnknown, n, tpag, COMPOSE_EXTEND_REFLECT };
    uint32_t got = CtrDrawpath_beginRows(renderer, &c, &batch);
#if defined(CTRPORT_HGSKIP)
    const bool hgsSkip = hgsWhy != HGS_N && m0bHgsSkip(hgsWhy, got == CTR_PLACE_WHOLE, frame);
#endif
    if (got != CTR_PLACE_WHOLE) // (no answer but WHOLE begins anything: no endDraw)
        return m0bStripsFall(got == CTR_ROWS_VIEW ? M0B_FALL_STRIP_VIEW : got == CTR_ROWS_NO_DRAWS ? M0B_FALL_STRIP_DRAWS
                             : got == CTR_ROWS_NO_PROOF ? M0B_FALL_STRIP_PROOF : M0B_FALL_STRIP_PIECES, frame);
    m->placeDraw = c;
    m->groupLast = 0;
#if defined(CTRPORT_DRAWCHECK)
    // (The draw check's records of the copies: only those of a batch that is drawn.)
    for (uint32_t j = 0, at = 0; n > j && !M0B_HGS_SKIPPED; j++) {
        const CtrStripPart* q = &parts[j];
        const float given[9] = { q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f };
        for (uint32_t k = 0; count > k; at += m0bStripCopyN[j][k], k++)
            M0B_DC_EXTEND(COMPOSE_EXTEND_REFLECT, k, m0bStripRow[j].piece, count, fr->viewY, fr->cy, given, 9u,
                          m0bStripCopyN[j][k] != 0 ? &m0bStripCopy[at].sx : nullptr, 8u * m0bStripCopyN[j][k]);
    }
#endif
    {
        const ComposeExtendPart* e = m0bStripCopy;
        c.extend = batch.extend; // (a row's own bracket)
        for (uint32_t j = 0; n > j; j++) {
            const CtrStripPart* q = &parts[j];
            if (j != 0) { // (row 0's callbacks are the bracket's)
                const ComposeResolved* res = m0bStripLoad(j);
                c.sequence = res->sequence;
                c.moves = (const CtrPlaceMove*) res->pieces;
                CtrDrawpath_rowDraw(renderer, &c);
            }
            if (M0B_HGS_SKIPPED) continue;
            BS_IN->drawSpritePart(renderer, tpag, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys, 0.0f, 0.0f, 0.0f, color, alpha);
            for (uint32_t k = 0; count > k; k++)
                for (uint32_t i = 0, cn = m0bStripCopyN[j][k]; cn > i; i++, e++)
                    BS_IN->drawSpritePart(renderer, tpag, e->sx, e->sy, e->sw, e->sh, e->x, e->y, e->xs, e->ys, 0.0f, 0.0f, 0.0f, color, alpha);
        }
        m0bStrip.whole++;
    }
    m->backend->endDraw(renderer);
    // What m0bFastEnd does for each row, in order (the end bracket above is the one each made).
    Instance* inst = a.inst;
    for (uint32_t j = 0; n > j; j++) {
        const ComposeResolved* res = m0bStripLoad(j);
        m->sequence++;
        Compose_commit(&m->cls, &m->frame, res);
        if (res->landed != 0 && !CtrM0b_landed(inst)) {
            CtrM0b_land(inst);
            m->landed++;
        }
        m->draws++;
        m->placedDraws++;
        m->placedPieces += res->count;
        if (m0bStripUnknown[j] != 0) { // (m0bFastPart's m0bBoxUsed: the box's count, the draw a fast one all the same)
            m0bBoxNote(renderer, M0B_BOX_UNPROVED - 1u + m0bStripUnknown[j], tpag);
            m0bStrip.unknown++;
        }
        m0bFast.draws++;
        m0bFast.pieces += res->count;
#if defined(CTRPORT_DRAWCHECK)
        // The draw check's proof of pass 1: the next row asked again after this row's commit and landing, as one by one.
        if (n > j + 1) {
            M0bFastAsk b;
            ComposeResolved t;
            m0bStrip.again++;
            const ComposeResolved* want = m0bStripLoad(j + 1); // (row j is done with the scratch: its commit is above)
            uint8_t u;
            bool same = m0bStripAsk(m, renderer, tpag, &parts[j + 1], alpha, &b, &u) == M0B_FAST_OK && u == m0bStripUnknown[j + 1];
            if (same) {
                Compose_resolve(fr, &b.site, b.instance, &b.op, &target, &m->cls, m->sequence, &t);
                same = t.count == want->count && t.status == want->status && t.resolver == want->resolver && t.landed == want->landed &&
                       t.writes == want->writes && t.maps == want->maps && t.classBefore == want->classBefore &&
                       memcmp(t.pieces, want->pieces, sizeof(ComposePiece) * t.count) == 0;
            }
            if (!same && m0bStrip.differ++ == 0)
                logInfo("m0bf: strips front: row %u asked again after row %u's commit is not its pass-1 answer (game frame %d)\n", (unsigned) (j + 1),
                        (unsigned) j, (int) frame);
        }
#endif
    }
    m0bStrip.taken++;
    m0bStrip.rows += n;
    m0bStrip.keyed += keyed;
    for (uint32_t k = 0; 2u > k; k++) {
        m0bStrip.copies[k] += cp[k];
        m0bStrip.gapIn[k] += gi[k];
        m0bStrip.gapBelow[k] += gb[k];
    }
    m0bStrip.gap[0] = g0;
    m0bStrip.gap[1] = g1;
    return CTR_STRIPS_TAKEN;
}
#endif

// A rectangle's call and bounds to the composer, as m0bDrawRectangle gives them (m0bRuleRect, m0bRuleBounds).
M0B_FAST_IN uint32_t m0bFastRectBox(float* r, float x1, float y1, float x2, float y2, bool outline) {
    float low, high;
    uint32_t call = m0bRuleRect(outline, &low, &high);
    bsBox(r, x1, y1, x2, y2);
    r[0] -= low;
    r[1] -= low;
    r[2] += high;
    r[3] += high;
    return M0B_FAST_AS(call, COMPOSE_BOUNDS_ACTUAL);
}
// A text call's rows for the backend, as m0bPlaceWay asks them of a call under a plain matrix.
static M0B_CODE void m0bFastTextInk(const Renderer* renderer, const char* text, float y, float yscale, float angleDeg, float lineSeparation,
                                    M0bFastAsk* a) {
    const M0bText t = { text, yscale, angleDeg, lineSeparation };
    float top = 0.0f, bottom = 0.0f;
    a->ink = 0;
    a->rows[0] = a->rows[1] = 0.0f;
    if (m0bTextRows(renderer, &t, y, 2.0f * m0bState->frame.cy, &top, &bottom)) {
        a->ink = 2 | 8;
        a->rows[0] = top;
        a->rows[1] = bottom;
    }
}

// The drawRectangle entry: filled, or an outline (a primitive to the composer).
static M0B_FAST_CODE void m0bFastRect(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    M0bFastDraw f;
    float r[4];
    uint32_t as = m0bFastRectBox(r, x1, y1, x2, y2, outline);
    f.a.alpha = m0bAlphaByte(alpha);
    if (__builtin_expect(m0bFastBegin(renderer, as, -1, r, true, x1, y1, alpha, &f) != M0B_FAST_OK, 0)) {
        m0bDrawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline);
        return;
    }
    for (uint32_t k = 0, n = m0bFastPieces(&f); n > k; k++) {
        uint32_t got = m0bFastPiece(renderer, &f, k);
        if (got == CTR_PLACE_EMIT) BS_IN->drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline);
        else if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) break;
    }
    m0bFastEnd(renderer, &f);
}

// Refine the corner-only answer with the text's ink rows before committing. Unknown ink can look missing to a
// runtime observer (G56), or cross a moving observer's map through a different offset (G47). An extending resolver
// can change the geometry, so the ink rows supplied by the text entry cannot bound its output.
static M0B_CODE void m0bFastTextObserved(const M0b* m, M0bFastDraw* f) {
    const ComposeFrame* fr = &m->frame;
    if (f->a.ink != (2 | 8) || (m->extendAny && m0bRuleExtends(m->extends, f->d.res.resolver))) return;
    Compose_observeInkRows(fr, &f->d.res, (f->a.rows[0] - fr->viewY) / fr->cy, (f->a.rows[1] - fr->viewY) / fr->cy);
}

// The drawText entry: the call's corner to the composer, its rows to the backend, and the count the existing
// route's entry makes after its draw.
static M0B_FAST_CODE void m0bFastText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                      float lineSeparation) {
    if (bsTapBoxText(renderer, text, y)) return;
    M0bFastDraw f;
    const float r[4] = { x, y, x, y };
    m0bFastTextInk(renderer, text, y, yscale, angleDeg, lineSeparation, &f.a);
    f.a.alpha = m0bAlphaByte(renderer->drawAlpha); // (m0bDrawText's)
    if (__builtin_expect(m0bFastBegin(renderer, M0B_FAST_AS(COMPOSE_CALL_TEXT, COMPOSE_BOUNDS_FIRST_CORNER), -1, r, true, x, y, 1.0f, &f) !=
                         M0B_FAST_OK,
                         0)) {
        m0bDrawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation);
        return;
    }
    for (uint32_t k = 0, n = m0bFastPieces(&f); n > k; k++) {
        uint32_t got = m0bFastPiece(renderer, &f, k);
        if (got == CTR_PLACE_EMIT) BS_IN->drawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation);
        else if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) break;
    }
    if (__builtin_expect(f.d.res.observerUnknown || (f.d.res.writes & COMPOSE_WRITE_CROSSES), 0)) m0bFastTextObserved(m0bState, &f);
    m0bFastEnd(renderer, &f);
    bsPickText(y);
}

// ---[ The shadow check (compose_m0b_fast = 2) ]---
// The entries below ask the short forms and then make the draw the full way. The full entry calls m0bFastCheckAsk
// where it has what it tells the composer, and m0bFastCheckDraw where it has the draw's context for the backend.
static M0B_CODE void m0bFastFail(const M0b* m, const char* what, uint32_t have, uint32_t want) {
    m0bFast.fail++;
    m0bFastArmed = false;
    if (m0bFast.said >= 16u) return;
    m0bFast.said++;
    logInfo("m0bf: FAIL room %d group %d frame %u draw %u: the short form's %s is %08lx, the full entry's %08lx\n", (int) m->battle.room,
            (int) m->battle.group, (unsigned) m->epoch, (unsigned) m->sequence, what, (unsigned long) have, (unsigned long) want);
}
static M0B_CODE bool m0bFastSame(float a, float b) {
    return a == b || m0bBits(a) == m0bBits(b);
}
static M0B_CODE void m0bFastCheckAsk(const M0b* m, const ComposeSite* site, uint32_t instance, const Instance* lander, const ComposeOperands* op,
                                     const ComposeTarget* target) {
    M0bFast* f = &m0bFast;
    const M0bFastAsk* a = &f->ask;
    f->asked++;
    if (f->why == M0B_FAST_OK && target->kind != COMPOSE_TARGET_APPLICATION) f->why = M0B_FAST_NO_TARGET; // the entry's own test
    if (f->why != M0B_FAST_OK) {
        f->left[f->why]++;
        m0bFastArmed = false;
        return;
    }
    if (a->site.object != site->object) m0bFastFail(m, "site object", a->site.object, site->object);
    else if (a->site.event != site->event) m0bFastFail(m, "site event", a->site.event, site->event);
    else if (a->site.call != site->call) m0bFastFail(m, "site call", a->site.call, site->call);
    else if (a->site.asset != site->asset) m0bFastFail(m, "site asset", (uint32_t) a->site.asset, (uint32_t) site->asset);
    else if (a->instance != instance) m0bFastFail(m, "instance", a->instance, instance);
    else if (a->inst != lander) m0bFastFail(m, "landing instance", 0, 1);
    else if (!m0bFastSame(a->op.instY, op->instY)) m0bFastFail(m, "instance y", m0bBits(a->op.instY), m0bBits(op->instY));
    else if (!m0bFastSame(a->op.x, op->x)) m0bFastFail(m, "x", m0bBits(a->op.x), m0bBits(op->x));
    else if (!m0bFastSame(a->op.y, op->y)) m0bFastFail(m, "y", m0bBits(a->op.y), m0bBits(op->y));
    else if (!m0bFastSame(a->op.bounds[0], op->bounds[0])) m0bFastFail(m, "left", m0bBits(a->op.bounds[0]), m0bBits(op->bounds[0]));
    else if (!m0bFastSame(a->op.bounds[1], op->bounds[1])) m0bFastFail(m, "top", m0bBits(a->op.bounds[1]), m0bBits(op->bounds[1]));
    else if (!m0bFastSame(a->op.bounds[2], op->bounds[2])) m0bFastFail(m, "right", m0bBits(a->op.bounds[2]), m0bBits(op->bounds[2]));
    else if (!m0bFastSame(a->op.bounds[3], op->bounds[3])) m0bFastFail(m, "bottom", m0bBits(a->op.bounds[3]), m0bBits(op->bounds[3]));
    else if (a->op.boundsKind != op->boundsKind) m0bFastFail(m, "bounds kind", a->op.boundsKind, op->boundsKind);
    else if (a->op.landed != op->landed) m0bFastFail(m, "landed bit", a->op.landed, op->landed);
    else if (a->op.quad != op->quad) m0bFastFail(m, "quad", a->op.quad, op->quad);
}
static M0B_CODE void m0bFastCheckDraw(const M0b* m, const M0bDraw* d, uint32_t way) {
    M0bFast* f = &m0bFast;
    CtrPlaceDraw c;
    memset(&c, 0, sizeof(c));
    m0bFastArmed = false;
    if (!m0bFastDrawOf(m, &d->res, &f->ask, &c)) {
        f->left[M0B_FAST_NO_ANSWER]++;
        return;
    }
    const CtrPlaceDraw* w = &m->placeDraw;
    if (way != M0B_PIECES) m0bFastFail(m, "way", M0B_PIECES, way);
    else if (c.sequence != w->sequence) m0bFastFail(m, "sequence", c.sequence, w->sequence);
    else if (c.instance != w->instance) m0bFastFail(m, "draw instance", c.instance, w->instance);
    else if (c.object != w->object) m0bFastFail(m, "draw object", c.object, w->object);
    else if (c.call != w->call || c.target != w->target || c.once != w->once)
        m0bFastFail(m, "call, target, once", (uint32_t) c.call << 16 | (uint32_t) c.target << 8 | c.once,
                    (uint32_t) w->call << 16 | (uint32_t) w->target << 8 | w->once);
    else if (c.pieces != w->pieces) m0bFastFail(m, "piece count", c.pieces, w->pieces);
    else if (c.ink != w->ink) m0bFastFail(m, "ink", c.ink, w->ink);
    else if (c.extend != w->extend) m0bFastFail(m, "extend", c.extend, w->extend);
    else if (c.alpha != w->alpha) m0bFastFail(m, "alpha", c.alpha, w->alpha);
    else if (!m0bFastSame(c.bounds[0], w->bounds[0])) m0bFastFail(m, "PC left", m0bBits(c.bounds[0]), m0bBits(w->bounds[0]));
    else if (!m0bFastSame(c.bounds[1], w->bounds[1])) m0bFastFail(m, "PC top", m0bBits(c.bounds[1]), m0bBits(w->bounds[1]));
    else if (!m0bFastSame(c.bounds[2], w->bounds[2])) m0bFastFail(m, "PC right", m0bBits(c.bounds[2]), m0bBits(w->bounds[2]));
    else if (!m0bFastSame(c.bounds[3], w->bounds[3])) m0bFastFail(m, "PC bottom", m0bBits(c.bounds[3]), m0bBits(w->bounds[3]));
    else f->same++;
}
// The shadow's entries: the short forms asked (what m0bFastBegin asks, in its order), then the full entry's draw.
static M0B_CODE void m0bShadowAsk(Renderer* renderer, uint32_t as, int32_t tpag, const float* r, bool far, float x, float y) {
    M0bFast* f = &m0bFast;
    const M0b* m = m0bState;
    f->why = m->refused != 0 ? M0B_FAST_NO_INTERVAL : (uint8_t) m0bFastAskOf(m, renderer, as, tpag, r, x, y, far, &f->ask);
    m0bFastArmed = true;
}
static M0B_CODE void m0bShadowSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                     float yscale, float angleDeg, uint32_t color, float alpha) {
    tpagIndex = m0bNapstaDrawItem(m0bState, renderer, tpagIndex);
    float r[4];
    m0bFast.ask.alpha = m0bAlphaByte(alpha);
    uint32_t raw = m0bSpriteBox(r, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, alpha);
    uint32_t kind = m0bBoxKindOf(raw);
    m0bShadowAsk(renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, kind), tpagIndex, r,
                 m0bFastFar(m0bState, x, y, originX, originY, xscale, yscale, angleDeg), x, y);
    m0bDrawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
    m0bFastArmed = false;
}
static M0B_CODE void m0bShadowPart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y,
                                   float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color, float alpha) {
    float r[4];
    m0bFast.ask.alpha = m0bAlphaByte(alpha);
    uint32_t raw = m0bPartBox(r, renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, alpha);
    uint32_t kind = m0bBoxKindOf(raw);
    m0bFast.ask.ink = 0; // (m0bFastPart's)
    m0bShadowAsk(renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, kind), tpagIndex, r, true, x, y);
    m0bDrawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha);
    m0bFastArmed = false;
}

static M0B_CODE void m0bShadowRect(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    float r[4];
    uint32_t as = m0bFastRectBox(r, x1, y1, x2, y2, outline);
    m0bFast.ask.alpha = m0bAlphaByte(alpha); // (m0bFastRect's)
    m0bShadowAsk(renderer, as, -1, r, true, x1, y1);
    m0bDrawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline);
    m0bFastArmed = false;
}
static M0B_CODE void m0bShadowText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                   float lineSeparation) {
    const float r[4] = { x, y, x, y };
    m0bFastTextInk(renderer, text, y, yscale, angleDeg, lineSeparation, &m0bFast.ask);
    m0bFast.ask.alpha = m0bAlphaByte(renderer->drawAlpha); // (m0bFastText's)
    m0bShadowAsk(renderer, M0B_FAST_AS(COMPOSE_CALL_TEXT, COMPOSE_BOUNDS_FIRST_CORNER), -1, r, true, x, y);
    m0bDrawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation);
    m0bFastArmed = false;
}

// ---[ A test: a refusal inside a draw (compose_m0b_refuseat = a game frame) ]---
// In that game frame the backend's table is one that has the real backend refuse the first piece of the first sprite
// call from draw M0B_FAST_TEST_FROM on, once a run, and passes every other call on. The full entries and the fast ones
// meet the same refusal at the same draw: their pictures and lines are compared run against run. The refusal is the
// backend's own (a refusal answered here, before the backend saw the piece, would leave its placement
// in force): that draw is begun with its pieces asked one by one (no moves, no list), and its first piece goes to the
// backend as one it refuses, a panel piece at alpha 128 without CTR_PLACE_ALPHA_CALL (CTR_PLACE_NO_ALPHA),
// so the backend's refusal cleanup runs. A backend that draws such a piece instead is said in the log.
#define M0B_FAST_TEST_FROM 60u
static const CtrPlaceBackend* m0bFastTestReal;
static CtrPlaceBackend m0bFastTestBackend;
static uint32_t m0bFastTestSeq;
static uint8_t m0bFastTestCall, m0bFastTestFired;
static M0B_CODE uint32_t m0bFastTestBeginDraw(Renderer* renderer, const CtrPlaceDraw* draw) {
    m0bFastTestSeq = draw->sequence;
    m0bFastTestCall = draw->call;
    if (m0bFastTestFired == 0 && draw->sequence >= M0B_FAST_TEST_FROM && draw->call == COMPOSE_CALL_SPRITE && (draw->moves != nullptr || draw->list != nullptr)) {
        // The draw the test refuses a piece of: given to the backend without its moves or list, so its pieces are asked.
        CtrPlaceDraw c = *draw;
        c.moves = nullptr;
        c.list = nullptr;
        return m0bFastTestReal->beginDraw(renderer, &c);
    }
    return m0bFastTestReal->beginDraw(renderer, draw);
}
static M0B_CODE uint32_t m0bFastTestPiece(Renderer* renderer, const CtrPlacePiece* piece) {
    if (m0bFastTestFired == 0 && m0bFastTestSeq >= M0B_FAST_TEST_FROM && m0bFastTestCall == COMPOSE_CALL_SPRITE) {
        m0bFastTestFired = 1;
        CtrPlacePiece faded = *piece;
        faded.panel = faded.panel == CTR_PLACE_BOTTOM ? CTR_PLACE_BOTTOM : CTR_PLACE_TOP;
        faded.op = CTR_PLACE_TRANSLATE;
        faded.alpha = 128;
        faded.flags &= (uint8_t) ~CTR_PLACE_ALPHA_CALL;
        faded.m[0] = 1.0f, faded.m[1] = 0.0f, faded.m[2] = 0.0f, faded.m[3] = 1.0f;
        uint32_t got = m0bFastTestReal->piece(renderer, &faded);
        int32_t frame = renderer->runner->frameCount;
        m0bFell(M0B_FALL_FAST_TEST_REFUSAL, frame);
        logInfo("m0bf: the test refusal (compose_m0b_refuseat = %d): game frame %d draw %u: the backend answered %u%s\n", (int) m0bRefuseAt,
                (int) frame, (unsigned) m0bFastTestSeq, (unsigned) got, got >= CTR_PLACE_NO_GROUP ? "" : " (NOT A REFUSAL: the test drew a faded piece)");
        return got;
    }
    return m0bFastTestReal->piece(renderer, piece);
}

// ---[ The runner's plain runs on the pieces (compose_m0b_runs) ]---
// With the fast entries in (compose_m0b_fast = 1), a run of plain draws (runner.c, utkDrawRoom: instances of one
// object with no Draw event and one draw but the position) is answered here, where it would otherwise end at its
// second draw (CtrM0b_runOff) and every later instance be drawn the full way. Each position is the drawSprite call the
// full way makes (Renderer_drawSelf's: the run's kept draw, its item, origin, scale and angle, with the instance's colour
// and alpha), asked for its own instance (its site, its landed bit) in the context drawInstanceNormally gives it (the
// instance, EVENT_DRAW), resolved and committed in order, as m0bFastSprite asks it. Positions in a row whose answers are
// one piece, the same piece, of the same site object, bracketed and with no extend, share one bracket at the backend
// (its box the union of theirs): the piece is placed once and its call draws them all, by the renderer's run
// (CtrUtk_plainBatch, then CtrUtk_plainAt). Every other position is bracketed alone, as m0bFastSprite brackets it.
// A position the fast entries give to the full entry ends the batch there, and the runner draws it the full way, as
// before. Turned runs and the swarm's batches are not answered (the swarm's positions come one by one, through
// CtrUtk_plainAt, and those are). A position the renderer's run cannot draw is the renderer's full draw under the same
// bracket (as m0bFastSprite's call), and the run ends at the next position (m0bRuns.broken).
//   compose_m0b_runs = 1: answered. 2: the shadow check: nothing is answered (the full way draws each position, as
//   before), and before each of a run's first batch's positions is drawn the kept draw's answer is asked beside the
//   call's own, field by field, with the groups they would make. compose_m0b_runlog = 1: a line a game frame with the
//   counts; 2: and a line a batch. compose_m0b_runguard = 0 (a test): the renderer's run keeps its steady way across a
//   batch the placement drew (ctr_renderer.h, CTR_UTK_STEADY), to show what the guard prevents.
const int32_t* CtrUtk_batchAt;
typedef struct {
    uint32_t batches, gathered, answered, brackets, grouped, alone, unbracketed, left, singles, singleLeft, turned, swarm, broken;
    uint32_t refused;  // refusal events at a run's bracket (one a refusal, whatever its group's size)
    uint32_t returned; // positions a batch had asked and gave back to the runner uncommitted after a refusal
    uint32_t flushed, flushKept;
} M0bRunN;
static struct {
    int32_t frame;
    uint8_t broken; // the renderer's run drew a position the full way: the run ends at its next position (2: M0B_RUN_GATED's)
    M0bRunN n, total;
} m0bRuns;

// The renderer's run met a batch the placement drew (CTR_UTK_STEADY): its steady way ends, unless the test word keeps it
// (compose_m0b_runguard: bit 1 the guard, on by default; bit 2 the test's flush before the renderer's batch, m0bRunCall).
bool CtrM0b_runFlushed(bool* steady) {
    if ((m0bOptions.runGuard & 1) == 0) {
        m0bRuns.n.flushKept++;
        return true;
    }
    m0bRuns.n.flushed++;
    m0bFell(M0B_FALL_RUN_STEADY_ENDED, m0bRuns.frame);
    *steady = false;
    return false;
}

// A game frame's counts: its line (compose_m0b_runlog), then the report's sums.
static M0B_CODE void m0bRunFlush(void) {
    M0bRunN* n = &m0bRuns.n;
    if (m0bRunLog != 0 && (n->batches | n->singles | n->singleLeft | n->turned | n->swarm | n->flushed | n->flushKept) != 0)
        logInfo("m0br: frame %d: %u batches of %u positions, %u answered in %u brackets (%u grouped, %u alone, %u unbracketed), %u left; "
                "%u single positions answered, %u left; turned %u, swarm %u; %u drawn the full way by the renderer, %u refusals (%u "
                "positions given back); the renderer's run after a placed batch: %u ended, %u kept (the test)\n",
                (int) m0bRuns.frame, (unsigned) n->batches, (unsigned) n->gathered, (unsigned) n->answered, (unsigned) n->brackets,
                (unsigned) n->grouped, (unsigned) n->alone, (unsigned) n->unbracketed, (unsigned) n->left, (unsigned) n->singles,
                (unsigned) n->singleLeft, (unsigned) n->turned, (unsigned) n->swarm, (unsigned) n->broken, (unsigned) n->refused,
                (unsigned) n->returned, (unsigned) n->flushed, (unsigned) n->flushKept);
    uint32_t* t = (uint32_t*) &m0bRuns.total;
    const uint32_t* a = (const uint32_t*) n;
    for (uint32_t i = 0; sizeof(M0bRunN) / 4u > i; i++) t[i] += a[i];
    memset(n, 0, sizeof(*n));
}

#if defined(UTK_PLAIN_RUNS)
#define M0B_RUN_MAX 64 // runner.c's UTK_BATCH
typedef struct {
    int32_t tpag;
    float f[5]; // origin x and y, scale x and y, angle (CtrUtk_bsRunDraw11f)
} M0bRunKept;
// What a group is made by: a bracketed answer of one piece, no extend; its site object and its piece.
typedef struct {
    ComposePiece piece;
    uint16_t object;
    uint8_t ok;
} M0bRunKey;
// Two pieces byte for byte (memcmp's answer), by words: ComposePiece is 24 bytes with no padding.
_Static_assert(sizeof(ComposePiece) == 24, "ComposePiece is six words");
M0B_FAST_IN bool m0bRunSamePiece(const ComposePiece* a, const ComposePiece* b) {
    uint32_t x[6], y[6];
    memcpy(x, a, sizeof(x));
    memcpy(y, b, sizeof(y));
    return ((x[0] ^ y[0]) | (x[1] ^ y[1]) | (x[2] ^ y[2]) | (x[3] ^ y[3]) | (x[4] ^ y[4]) | (x[5] ^ y[5])) == 0;
}
M0B_FAST_IN bool m0bRunOk(const M0bFastDraw* f) {
    return f->unbracketed == 0 && f->d.res.count == 1 && f->d.extend == COMPOSE_EXTEND_NONE;
}
M0B_FAST_IN void m0bRunKeyOf(const M0bFastDraw* f, M0bRunKey* k) {
    k->ok = m0bRunOk(f);
    k->object = f->a.site.object;
    if (k->ok) memcpy(&k->piece, &f->d.res.pieces[0], sizeof(ComposePiece));
}
M0B_FAST_IN bool m0bRunJoins(const M0bRunKey* a, const M0bRunKey* b) {
    return a->ok && b->ok && a->object == b->object && m0bRunSamePiece(&a->piece, &b->piece);
}
// m0bRunJoins on the answers themselves (b already known to be m0bRunOk, as the group's head a is).
M0B_FAST_IN bool m0bRunJoinsDraw(const M0bFastDraw* a, const M0bFastDraw* b) {
    return a->a.site.object == b->a.site.object && m0bRunSamePiece(&a->d.res.pieces[0], &b->d.res.pieces[0]);
}

static M0B_FAST_CODE void m0bRunShadowSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                             float xscale, float yscale, float angleDeg, uint32_t color, float alpha);
// The frame's table, when its entries are the fast ones (or the runs' shadow): the split's, with the renderer drawing
// through it. Not a frame whose read may take a cover (m0bFastCoverSprite): its run positions go one by one to the
// cover entry, which asks each (m0bFastCover), and the batch asks none.
M0B_FAST_IN bool m0bRunTable(const M0b* m, const Renderer* renderer) {
    const Bs* bs = bsState.bs;
    return m0bMode == M0B_PLACED && m != nullptr && m->live && m->composed && bs != nullptr && renderer == bs->renderer &&
           BS_FRONT_IS(renderer, &bs->outer) && (bs->outer.drawSprite == m0bFastSprite || bs->outer.drawSprite == m0bRunShadowSprite);
}
M0B_FAST_IN void m0bRunTick(const Renderer* renderer) {
    int32_t frame = renderer->runner->frameCount;
    if (__builtin_expect(frame != m0bRuns.frame, 0)) {
        m0bRunFlush();
        m0bRuns.frame = frame;
        m0bRuns.broken = 0;
    }
}

// m0bFastBegin's answer after its asking, without the bracket: the composer's answer, a draw left unbracketed, or the
// draw's context for the backend (c).
M0B_FAST_IN uint32_t m0bRunAnswer(M0b* m, Renderer* renderer, float alpha, M0bFastDraw* f, CtrPlaceDraw* c) {
    static const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0 };
    Compose_resolve(&m->frame, &f->a.site, f->a.instance, &f->a.op, &target, &m->cls, m->sequence, &f->d.res);
    f->unbracketed = 0;
    f->whole = 0;
    f->d.extend = COMPOSE_EXTEND_NONE;
    if (f->d.res.count == 0 && m0bNoEmpty != 0 && (f->d.res.writes & COMPOSE_WRITE_FILL) == 0 && m->groupLast == 0) {
        f->unbracketed = 1;
        return M0B_FAST_OK;
    }
    if (m0bQuiet(renderer, &f->d.res, alpha, true)) {
        f->unbracketed = 2;
        return M0B_FAST_OK;
    }
    if (__builtin_expect(!m0bFastDrawOf(m, &f->d.res, &f->a, c), 0)) return M0B_FAST_NO_ANSWER;
    f->d.extend = c->extend;
    return M0B_FAST_OK;
}
// One position: what m0bFastSprite asks of the call (k's draw at (x, y), alpha) in drawInstanceNormally's context for
// inst (none: the context as it is). M0B_FAST_OK with f and c filled, or why the full entry must make it. Writes no
// state but m0bQuiet's counts.
static M0B_FAST_CODE uint32_t m0bRunAsk(M0b* m, Renderer* renderer, Instance* inst, const M0bRunKept* k, float x, float y, float alpha,
                                        M0bFastDraw* f, CtrPlaceDraw* c) {
    f->a.alpha = m0bAlphaByte(alpha); // the position's draw alpha, for CtrPlaceDraw.alpha (m0bFastDrawOf), as m0bFastSprite's
    if (m->refused != 0) return M0B_FAST_NO_INTERVAL;
    VMContext* vm = renderer->runner->vmContext;
    Instance* was = vm->currentInstance;
    const Instance* draw = inst != nullptr ? inst : was;
    // A run shares one texture item. Let the sprite entry substitute the ghost's own draw.
    if (draw != nullptr && m0bNapstaItem(m, draw->objectIndex, k->tpag) != k->tpag) return M0B_FAST_NO_ANSWER;
    int32_t wasType = vm->currentEventType;
    if (inst != nullptr) {
        vm->currentInstance = inst;
        vm->currentEventType = EVENT_DRAW;
    }
    const float* g = k->f;
    float r[4];
    uint32_t raw = m0bSpriteBox(r, renderer, k->tpag, x, y, g[0], g[1], g[2], g[3], g[4], alpha);
    // A run unions its positions' ink. Give an unproved position back to the ordinary sprite entry.
    uint32_t kind = m0bBoxKindOf(raw);
    uint32_t why = M0B_FAST_NO_BOX;
    if (kind == COMPOSE_BOUNDS_ACTUAL)
        why = m0bFastAskOf(m, renderer, M0B_FAST_AS(COMPOSE_CALL_SPRITE, kind), k->tpag, r, x, y,
                           m0bFastFar(m, x, y, g[0], g[1], g[2], g[3], g[4]), &f->a);
    if (why == M0B_FAST_OK && !CtrRenderer_bsAppBound(renderer)) why = M0B_FAST_NO_TARGET;
    if (why == M0B_FAST_OK) why = m0bRunAnswer(m, renderer, alpha, f, c);
    vm->currentInstance = was;
    vm->currentEventType = wasType;
    return why;
}
// m0bFastEnd's after the bracket: the composer's history, the landed bit, the counts.
M0B_FAST_IN void m0bRunCommit(M0b* m, const M0bFastDraw* f) {
    const ComposeResolved* res = &f->d.res;
    m->sequence++;
    Compose_commit(&m->cls, &m->frame, res);
    if (res->landed != 0 && !CtrM0b_landed(f->a.inst)) {
        CtrM0b_land(f->a.inst);
        m->landed++;
    }
    m->draws++;
    m->placedDraws++;
    m->placedPieces += res->count;
    m0bFast.draws++;
    m0bFast.pieces += res->count;
}
// The bracket of a group (or of one position): c is its context, f its first position's answer.
static M0B_FAST_CODE void m0bRunBegin(Renderer* renderer, M0bFastDraw* f, const CtrPlaceDraw* c) {
    M0b* m = m0bState;
    m->placeDraw = *c;
    m->groupLast = 0; // a fast draw has no group piece (m0bFastDrawOf)
    m0bFastBracket(m, renderer, f); // (a group's positions have its first one's piece: m0bRunJoinsDraw)
}
void StateHash_runFallback(Renderer* renderer, const RendererVtable* table, int32_t tpag, float x, float y, float ox, float oy,
                           float xs, float ys, float angle, uint32_t color, float alpha);
// Whether a no from the renderer's run was a fine run's gate (UNDERTALE Old's fine path, ctr_renderer.c's
// CtrFbr_m0bGated; M0B_RUN_BROKEN): there is no fine path elsewhere. Asked of the run's own entry
// here (z_battlesplit.c's __real_CtrUtk_plainAt is ctr_fbrtall.c's CtrFbrTall_plainAt), whose strip keep says no before
// CtrFbr_plainAt runs: CtrFbrTall_m0bGated rules that out first, at the position's y.
#if defined(UTK_PLAIN_RUNS) && defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && defined(__3DS__) && \
    !(defined(ASG_FORCE_SPLIT) && ASG_FORCE_SPLIT != 0)
bool CtrFbrTall_m0bGated(Renderer* renderer, float y);
#define M0B_RUN_GATED(renderer, y) CtrFbrTall_m0bGated(renderer, y)
#else
#define M0B_RUN_GATED(renderer, y) false
#endif
// The call under a piece for n positions: the renderer's run for as many as it takes, the rest one by one; a
// position its run cannot draw is the renderer's full draw (m0bFastSprite's call), and the run ends after the batch.
// The run's no is M0B_RUN_GATED when it was a fine run's held frame whose gate says no (G255 Asriel, game frames
// 585-692 and 4790-4794 on rcjoin r7's recipe): the full draw is then the one the gate counts, as the runner's own loop
// draws it, so the picture is the run's (expected). Any other no is M0B_RUN_BROKEN (unexpected).
static M0B_FAST_CODE void m0bRunCall(Renderer* renderer, const M0bRunKept* k, const float* xy, Instance* const* inst, int32_t n) {
    VMContext* vm = renderer->runner->vmContext;
    for (int32_t i = 0; n > i; i++) {
        // The renderer's batch from here, then the one it stopped at by itself (and the batch again after it), as
        // the runner's own loop gives them (utkRunBatch, then utkRunDraw, then utkRunBatch).
        // The test: a set change's flush before each of the renderer's batches, the first included (the run is
        // steady from the runner's own first draw, or from the bracket before).
        if (__builtin_expect((m0bOptions.runGuard & 2) != 0, 0)) BS_IN->flush(renderer);
        if (m0bRuns.broken == 0) {
            i += __real_CtrUtk_plainBatch(renderer, &xy[2 * i], n - i);
            if (n <= i) break;
        }
        Instance* was = vm->currentInstance;
        int32_t wasType = vm->currentEventType;
        vm->currentInstance = inst[i];
        vm->currentEventType = EVENT_DRAW;
        if (m0bRuns.broken != 0 || !__real_CtrUtk_plainAt(renderer, xy[2 * i], xy[2 * i + 1])) {
            if (m0bRuns.broken == 0) m0bRuns.broken = M0B_RUN_GATED(renderer, xy[2 * i + 1]) ? 2 : 1;
            m0bRuns.n.broken++;
            m0bFell(m0bRuns.broken == 2 ? M0B_FALL_RUN_GATED : M0B_FALL_RUN_BROKEN, m0bRuns.frame);
            StateHash_runFallback(renderer, BS_IN, k->tpag, xy[2 * i], xy[2 * i + 1], k->f[0], k->f[1], k->f[2], k->f[3], k->f[4],
                                  inst[i]->imageBlend, (float) inst[i]->imageAlpha);
        }
        vm->currentInstance = was;
        vm->currentEventType = wasType;
    }
}
// A bracket's draw: n positions under the answer f, as m0bFastSprite draws one. The head (the first position) is
// committed; the later ones of a group are staged (m0bRunStage). True: a backend refused f's piece, which ends the
// interval there (m0bFastRefused) with the pieces before it drawn, as m0bFastSprite's draw ends; nothing more is drawn
// here, and the caller gives the later positions back to the runner uncommitted (M0B_RUN_REFUSED), which draws them
// the full way, as it would have drawn them after m0bFastSprite's refusal.
static M0B_FAST_CODE bool m0bRunDraw(M0b* m, Renderer* renderer, const M0bRunKept* k, M0bFastDraw* f, const CtrPlaceDraw* c, const float* xy,
                                     Instance* const* inst, int32_t n) {
    if (f->unbracketed != 0) {
        if (f->unbracketed == 1) m0bFast.unbracketed++;
        m0bRuns.n.unbracketed++;
        return false;
    }
    if (f->d.res.count == 0 && m0bNoEmpty != 0 && (f->d.res.writes & COMPOSE_WRITE_FILL) == 0) m0bFast.emptyKept++;
    m0bRuns.n.brackets++;
    m0bRunBegin(renderer, f, c);
    bool refused = false;
    for (uint32_t p = 0, count = m0bFastPieces(f); count > p; p++) {
        uint32_t got = m0bFastPiece(renderer, f, p);
        if (got == CTR_PLACE_EMIT) {
            m0bRunCall(renderer, k, xy, inst, n);
        } else if (__builtin_expect(got >= CTR_PLACE_NO_GROUP, 0)) {
            refused = true;
            break;
        }
    }
    m->backend->endDraw(renderer);
    if (__builtin_expect(refused, 0)) {
        m0bRuns.n.refused++; // one event, however many positions its group had
        m0bRuns.n.alone++;   // (its head alone was drawn here)
        m0bFell(M0B_FALL_RUN_REFUSED, m0bRuns.frame);
        return true;
    }
    if (n > 1) m0bRuns.n.grouped += (uint32_t) n;
    else m0bRuns.n.alone++;
    return false;
}

// A group's staged history: its later positions are committed in order, as the next one's
// answer needs, but a refusal at the head's piece gives them back to the runner, so the class state, the sequence, the
// landed bits and the counts go back to the head's. Taken once a group, when its second position joins.
static struct {
    ComposeClassState cls;
    uint32_t sequence, landed, draws, placedDraws, placedPieces, fastDraws, fastPieces;
    uint32_t lands; // the later positions whose commit set their landed bit, and the bit's word before it
    Instance* landInst[M0B_RUN_MAX];
    uint32_t landWas[M0B_RUN_MAX];
} m0bRunSt;
M0B_FAST_IN void m0bRunStage(const M0b* m) {
    memcpy(&m0bRunSt.cls, &m->cls, sizeof(m0bRunSt.cls));
    m0bRunSt.sequence = m->sequence;
    m0bRunSt.landed = m->landed;
    m0bRunSt.draws = m->draws;
    m0bRunSt.placedDraws = m->placedDraws;
    m0bRunSt.placedPieces = m->placedPieces;
    m0bRunSt.fastDraws = m0bFast.draws;
    m0bRunSt.fastPieces = m0bFast.pieces;
    m0bRunSt.lands = 0;
}
// A later position of a group: m0bRunCommit, its landed bit noted first.
M0B_FAST_IN void m0bRunCommitStaged(M0b* m, const M0bFastDraw* f) {
    if (__builtin_expect(f->d.res.landed != 0, 0) && !CtrM0b_landed(f->a.inst) && M0B_RUN_MAX > m0bRunSt.lands) {
        m0bRunSt.landInst[m0bRunSt.lands] = f->a.inst;
        m0bRunSt.landWas[m0bRunSt.lands++] = f->a.inst->landedIn;
    }
    m0bRunCommit(m, f);
}
static M0B_FAST_CODE void m0bRunBack(M0b* m) {
    memcpy(&m->cls, &m0bRunSt.cls, sizeof(m->cls));
    m->sequence = m0bRunSt.sequence;
    m->landed = m0bRunSt.landed;
    m->draws = m0bRunSt.draws;
    m->placedDraws = m0bRunSt.placedDraws;
    m->placedPieces = m0bRunSt.placedPieces;
    m0bFast.draws = m0bRunSt.fastDraws;
    m0bFast.pieces = m0bRunSt.fastPieces;
    for (uint32_t j = m0bRunSt.lands; j-- > 0;) m0bRunSt.landInst[j]->landedIn = m0bRunSt.landWas[j];
}

// The runs' shadow (compose_m0b_runs = 2): a batch's positions, waiting for the full way's draws.
static struct {
    uint32_t n, next;
    float xy[2 * M0B_RUN_MAX];
    Instance* inst[M0B_RUN_MAX];
    M0bRunKept k;
    M0bRunKey head;
    int32_t frame; // the game frame the waiting positions were gathered in
    // expected: positions queued; each ends asked (the full way drew its instance next: compared, a different position
    // a FAIL) or lost (closed uncompared: another instance drawn first, a new batch, a new frame, the report).
    // expected = asked + lost + still waiting, which is 0 after the report's close.
    uint32_t expected, asked, same, fail, said, lost, groups, grouped, lostSaid;
} m0bRunSh;
// The waiting positions closed uncompared (M0B_RUN_SHADOW_LOST), the first such close of a report period logged with
// what the full way drew instead (o: its object, -1 none; -2 the batch, frame or report closed them).
static M0B_CODE void m0bRunShadowClose(int32_t o, int32_t frame, const char* why) {
    if (m0bRunSh.n > m0bRunSh.next) {
        uint32_t left = m0bRunSh.n - m0bRunSh.next;
        m0bRunSh.lost += left;
        m0bFell(M0B_FALL_RUN_SHADOW_LOST, frame);
        if (m0bRunSh.lostSaid == 0) {
            m0bRunSh.lostSaid = 1;
            logInfo("m0br: shadow: game frame %d: %u of %u positions closed uncompared from position %u (%s; object %d)\n", (int) frame,
                    (unsigned) left, (unsigned) m0bRunSh.n, (unsigned) m0bRunSh.next, why, (int) o);
        }
    }
    m0bRunSh.n = m0bRunSh.next = 0;
}

#if defined(CTRPORT_LEVER1)
// lever1 R1 (d) (diag/ctr_lever1.inc, CtrLever1_batch and CtrLever1_side): where the run's held draws go the full way,
// a group holds positions of one side of the moved viewport, so its one bracket gets the draw path's set each of its
// stars gets alone. side: the open group's (-1: the rule doesn't hold, joined as before). A position's answered draw c
// has no moves yet: the move it will be drawn under is its answer's piece (f->d.res.pieces, as m0bFastBracket gives
// them). The head works out the moved view; a joining position's move is the head's (m0bRunJoinsDraw, tested first).
int32_t CtrLever1_side(const Renderer* renderer, const CtrPlaceDraw* c, const CtrPlaceMove* mv, bool open);
void CtrLever1_batch(const Renderer* renderer);
#define LEVER1_RUN_SIDE int32_t side = -1; CtrLever1_batch(renderer);
#define LEVER1_RUN_JOINS(renderer, c, f) && (0 > side || CtrLever1_side((renderer), (c), (const CtrPlaceMove*) (f)->d.res.pieces, false) == side)
#define LEVER1_RUN_OPENS(renderer, c, f) side = CtrLever1_side((renderer), (c), (const CtrPlaceMove*) (f)->d.res.pieces, true);
#else
#define LEVER1_RUN_SIDE
#define LEVER1_RUN_JOINS(renderer, c, f)
#define LEVER1_RUN_OPENS(renderer, c, f)
#endif
// The runner's batch of n positions (CtrUtk_plainBatch; CtrUtk_batchAt names their drawables): how many are drawn here,
// in order, from the first.
static M0B_FAST_CODE int32_t m0bRunBatch(M0b* m, Renderer* renderer, const float* xy, int32_t n) {
    const Drawable* list = renderer->runner->cachedDrawables;
    const int32_t* at = CtrUtk_batchAt;
    M0bRunN* cn = &m0bRuns.n;
    cn->batches++;
    cn->gathered += (uint32_t) n;
    if (n > M0B_RUN_MAX) n = M0B_RUN_MAX;
    if (m0bRunsOn == 2) {
        // The shadow: the full way draws them (the runner's CtrUtk_plainAt is told no: m0bRunAt).
        m0bRunShadowClose(-2, m0bRuns.frame, "a new batch");
        m0bRunSh.expected += (uint32_t) n;
        m0bRunSh.frame = m0bRuns.frame;
        for (int32_t i = 0; n > i; i++) {
            m0bRunSh.inst[i] = list[at[i]].instance;
            m0bRunSh.xy[2 * i] = xy[2 * i];
            m0bRunSh.xy[2 * i + 1] = xy[2 * i + 1];
        }
        m0bRunSh.k.tpag = CtrUtk_bsRunDraw11f(m0bRunSh.k.f);
        m0bRunSh.n = (uint32_t) n;
        m0bRunSh.next = 0;
        m0bRunSh.head.ok = 0;
        return 0;
    }
    if (m0bRuns.broken != 0) return 0;
    M0bRunKept k;
    k.tpag = CtrUtk_bsRunDraw11f(k.f);
    M0bFastDraw slot[2];
    CtrPlaceDraw cs[2];
    float gxy[2 * M0B_RUN_MAX];
    Instance* ginst[M0B_RUN_MAX];
    // gn != 0: a group is open, its head (position gi) answered in slot[h] and committed, its later positions staged
    // (m0bRunStage). A position that does not join is asked first and committed only after the group is drawn: a
    // refusal at the group's head gives every later position back to the runner (M0B_RUN_REFUSED), uncommitted.
    int32_t gn = 0, gi = 0, i = 0; LEVER1_RUN_SIDE
    uint32_t h = 0;
    for (; n > i; i++) {
        Instance* inst = list[at[i]].instance;
        uint32_t s = gn != 0 ? 1u - h : h;
        M0bFastDraw* f = &slot[s];
        float x = xy[2 * i], y = xy[2 * i + 1];
        if (m0bRunAsk(m, renderer, inst, &k, x, y, (float) inst->imageAlpha, f, &cs[s]) != M0B_FAST_OK) {
            cn->left++;
            m0bFell(M0B_FALL_RUN_LEFT, m0bRuns.frame);
            break;
        }
        bool ok = m0bRunOk(f);
        if (gn != 0 && ok && m0bRuns.broken == 0 && m0bRunJoinsDraw(&slot[h], f) LEVER1_RUN_JOINS(renderer, &cs[s], f)) {
            if (gn == 1) m0bRunStage(m);
            m0bRunCommitStaged(m, f); // in order: the next position's answer reads the class state and the landed bits
            cn->answered++;
            float* b = cs[h].bounds;
            const float* q = cs[s].bounds;
            b[0] = q[0] < b[0] ? q[0] : b[0];
            b[1] = q[1] < b[1] ? q[1] : b[1];
            b[2] = q[2] > b[2] ? q[2] : b[2];
            b[3] = q[3] > b[3] ? q[3] : b[3];
            gxy[2 * gn] = x;
            gxy[2 * gn + 1] = y;
            ginst[gn++] = inst;
            continue;
        }
        if (gn != 0) {
            if (m0bRunDraw(m, renderer, &k, &slot[h], &cs[h], gxy, ginst, gn)) {
                if (gn > 1) m0bRunBack(m);
                cn->answered -= (uint32_t) (gn - 1);
                cn->returned += (uint32_t) (i - gi); // the group's later positions and this one, asked
                i = gi + 1;
                gn = 0;
                break;
            }
            gn = 0;
        }
        m0bRunCommit(m, f);
        cn->answered++;
        if (ok && m0bRuns.broken == 0) {
            h = s;
            gi = i;
            gxy[0] = x;
            gxy[1] = y;
            ginst[0] = inst;
            gn = 1; LEVER1_RUN_OPENS(renderer, &cs[s], f)
            continue;
        }
        if (m0bRunDraw(m, renderer, &k, f, &cs[s], &xy[2 * i], &inst, 1) || m0bRuns.broken != 0) {
            i++;
            break;
        }
    }
    if (gn != 0 && m0bRunDraw(m, renderer, &k, &slot[h], &cs[h], gxy, ginst, gn)) {
        if (gn > 1) m0bRunBack(m);
        cn->answered -= (uint32_t) (gn - 1);
        cn->returned += (uint32_t) (gn - 1);
        i = gi + 1;
    }
    if (m0bRunLog == 2)
        logInfo("m0brb: frame %d object %d: %d positions, %d drawn here\n", (int) m0bRuns.frame, (int) list[at[0]].instance->objectIndex, (int) n,
                (int) i);
    return i;
}

#if defined(M0B_TC_FRONT)
// The cameras' release form (ctr_m0b.inc's CtrTcRun_plainAt): the runner's run batches come to the cameras' own entry
// first, which makes the ask CtrM0b_batch makes below in other builds (a count from 0: the cameras' batch), then calls
// the split's wrapper by its own name. In this form the rest of CtrM0b_batch is -1 (the batch off).
M0B_TC_STATE_CODE int32_t CtrTcRun_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) {
        int32_t k = m0bTcBatch(renderer, xy, n);
        if (k >= 0) return k;
    }
    return __wrap_CtrUtk_plainBatch(renderer, xy, n);
}
#endif
// The wrapper of CtrUtk_plainBatch asks first (BS_M0B_GATHER): the count drawn here, or -1 (the wrapper goes on as it did).
int32_t CtrM0b_batch(Renderer* renderer, const float* xy, int32_t n) {
#if defined(CTRPORT_TWOCAM) && !defined(M0B_TC_FRONT) // (in M0B_TC_FRONT's form the cameras' batch front asks first)
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) return m0bTcBatch(renderer, xy, n);
#endif
    CtrM0b_gather(n);
    M0b* m = m0bState;
    if (__builtin_expect(m0bRunsOn == 0, 1) || !m0bRunTable(m, renderer) || 0 >= n) return -1;
    m0bRunTick(renderer);
    if (CtrUtk_batchAt == nullptr) {
        m0bRuns.n.swarm += (uint32_t) n;
        m0bFell(M0B_FALL_RUN_SWARM, m0bRuns.frame);
        return -1;
    }
    if (m0bUncut != 0 || m0bUniform != 0) return -1;
    return m0bRunBatch(m, renderer, xy, n);
}

// CtrM0b_runAt's in mode 9: a later position of a run, by itself (the runner's CtrUtk_plainAt, inside
// drawInstanceNormally's context for its instance). 0: not this code's; 1: the full way (the run ends); 2: drawn here.
static M0B_FAST_CODE int32_t m0bRunAt(Renderer* renderer, float x, float y, int32_t turned) {
    M0b* m = m0bState;
    if (__builtin_expect(m0bRunsOn == 0, 1) || !m0bRunTable(m, renderer)) return 0;
    m0bRunTick(renderer);
    if (turned != 0) {
        m0bRuns.n.turned++;
        m0bFell(M0B_FALL_RUN_TURNED, m0bRuns.frame);
        return 1;
    }
    Instance* inst = renderer->runner->vmContext->currentInstance;
    if (m0bRunsOn == 2 || m0bRuns.broken != 0 || m0bUncut != 0 || m0bUniform != 0 || inst == nullptr) {
        m0bRuns.broken = 0;
        m0bRuns.n.singleLeft++;
        m0bFell(M0B_FALL_RUN_SINGLE_LEFT, m0bRuns.frame);
        return 1;
    }
    M0bRunKept k;
    k.tpag = CtrUtk_bsRunDraw11f(k.f);
    M0bFastDraw f;
    CtrPlaceDraw c;
    if (m0bRunAsk(m, renderer, inst, &k, x, y, (float) inst->imageAlpha, &f, &c) != M0B_FAST_OK) {
        m0bRuns.n.singleLeft++;
        m0bFell(M0B_FALL_RUN_SINGLE_LEFT, m0bRuns.frame);
        return 1;
    }
    m0bRunCommit(m, &f);
    m0bRuns.n.singles++;
    const float xy[2] = { x, y };
    m0bRunDraw(m, renderer, &k, &f, &c, xy, &inst, 1);
    return 2;
}

// The shadow's check of one full-way draw of a waiting position: the kept draw against the call's arguments, then the
// answer asked from the kept draw for the waiting instance against the call's own in the full way's context, field by
// field, both at the class state the full way's draw meets (nothing is committed here).
static M0B_CODE void m0bRunSay(const M0b* m, const char* what, uint32_t have, uint32_t want) {
    m0bRunSh.fail++;
    if (m0bRunSh.said >= 16u) return;
    m0bRunSh.said++;
    logInfo("m0br: FAIL room %d group %d game frame %d (interval frame %u) draw %u: the kept draw's %s is %08lx, the full way's %08lx\n",
            (int) m->battle.room, (int) m->battle.group, (int) m0bRunSh.frame, (unsigned) m->epoch, (unsigned) m->sequence, what,
            (unsigned long) have, (unsigned long) want);
}
static M0B_CODE void m0bRunShadowAt(M0b* m, Renderer* renderer, uint32_t i, int32_t tpagIndex, float x, float y, const float* g, uint32_t color,
                                    float alpha) {
    M0bFastDraw a, b;
    CtrPlaceDraw ca, cb;
    memset(&a, 0, sizeof(a));
    memset(&b, 0, sizeof(b));
    memset(&ca, 0, sizeof(ca));
    memset(&cb, 0, sizeof(cb));
    Instance* inst = m0bRunSh.inst[i];
    const M0bRunKept* k = &m0bRunSh.k;
    M0bRunKept call = { tpagIndex, { g[0], g[1], g[2], g[3], g[4] } };
    m0bRunSh.asked++;
    uint32_t fails = m0bRunSh.fail;
    if (k->tpag != tpagIndex) m0bRunSay(m, "item", (uint32_t) k->tpag, (uint32_t) tpagIndex);
    for (uint32_t j = 0; 5u > j; j++)
        if (m0bBits(k->f[j]) != m0bBits(g[j])) m0bRunSay(m, "origin, scale or angle", j << 28 | (m0bBits(k->f[j]) >> 4), m0bBits(g[j]) >> 4);
    if (inst->imageBlend != color) m0bRunSay(m, "colour", inst->imageBlend, color);
    if (m0bBits((float) inst->imageAlpha) != m0bBits(alpha)) m0bRunSay(m, "alpha", m0bBits((float) inst->imageAlpha), m0bBits(alpha));
    uint32_t wa = m0bRunAsk(m, renderer, inst, k, m0bRunSh.xy[2 * i], m0bRunSh.xy[2 * i + 1], (float) inst->imageAlpha, &a, &ca);
    uint32_t wb = m0bRunAsk(m, renderer, nullptr, &call, x, y, alpha, &b, &cb);
    if (wa != wb) {
        m0bRunSay(m, "way", wa, wb);
    } else if (wa == M0B_FAST_OK) {
        const ComposeSite *sa = &a.a.site, *sb = &b.a.site;
        const ComposeOperands *oa = &a.a.op, *ob = &b.a.op;
        const ComposeResolved *ra = &a.d.res, *rb = &b.d.res;
        if (sa->object != sb->object || sa->event != sb->event || sa->call != sb->call || sa->asset != sb->asset)
            m0bRunSay(m, "site", (uint32_t) sa->object << 16 | (uint32_t) sa->event << 8 | sa->call,
                      (uint32_t) sb->object << 16 | (uint32_t) sb->event << 8 | sb->call);
        if (a.a.instance != b.a.instance || a.a.inst != b.a.inst) m0bRunSay(m, "instance", a.a.instance, b.a.instance);
        if (memcmp(oa, ob, sizeof(*oa)) != 0) m0bRunSay(m, "operands", m0bBits(oa->x) ^ m0bBits(oa->y), m0bBits(ob->x) ^ m0bBits(ob->y));
        if (a.unbracketed != b.unbracketed) m0bRunSay(m, "unbracketed", a.unbracketed, b.unbracketed);
        if (ra->count != rb->count || ra->status != rb->status || ra->resolver != rb->resolver || ra->classBefore != rb->classBefore ||
            ra->classAfter != rb->classAfter || ra->dynamic != rb->dynamic || ra->clears != rb->clears || ra->source != rb->source ||
            ra->observers != rb->observers || ra->writes != rb->writes || ra->landed != rb->landed || ra->maps != rb->maps ||
            ra->sequence != rb->sequence)
            m0bRunSay(m, "answer", (uint32_t) ra->resolver << 16 | (uint32_t) ra->status << 8 | ra->count,
                      (uint32_t) rb->resolver << 16 | (uint32_t) rb->status << 8 | rb->count);
        else if (ra->count != 0 && ra->count <= COMPOSE_MAX_PIECES && memcmp(ra->pieces, rb->pieces, ra->count * sizeof(ComposePiece)) != 0)
            m0bRunSay(m, "pieces", ra->count, rb->count);
        if (a.unbracketed == 0 && memcmp(&ca, &cb, sizeof(ca)) != 0)
            m0bRunSay(m, "draw context", (uint32_t) ca.pieces << 8 | ca.ink, (uint32_t) cb.pieces << 8 | cb.ink);
        // The group it would join: its piece is the group's by the full way's answer too.
        M0bRunKey ka, kb;
        m0bRunKeyOf(&a, &ka);
        m0bRunKeyOf(&b, &kb);
        if (m0bRunJoins(&m0bRunSh.head, &ka)) {
            m0bRunSh.grouped++;
            if (!m0bRunJoins(&m0bRunSh.head, &kb)) m0bRunSay(m, "group piece", 1, 0);
        } else {
            m0bRunSh.groups++;
            m0bRunSh.head = ka;
        }
    }
    if (m0bRunSh.fail == fails) m0bRunSh.same++;
}
// The runs' shadow's sprite entry: a waiting position's check, then the fast entry. The full way's next draw of the
// waiting position's instance is that position's: compared, and at another place a FAIL ("position"). A draw of
// another instance first, or a later frame, closes the batch (m0bRunShadowClose).
static M0B_FAST_CODE void m0bRunShadowSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                             float yscale, float angleDeg, uint32_t color, float alpha) {
    if (m0bRunSh.n > m0bRunSh.next) {
        M0b* m = m0bState;
        uint32_t i = m0bRunSh.next;
        const Instance* now = renderer->runner->vmContext->currentInstance;
        if (renderer->runner->frameCount != m0bRunSh.frame) {
            m0bRunShadowClose(-2, m0bRunSh.frame, "a new frame");
        } else if (now != m0bRunSh.inst[i]) {
            m0bRunShadowClose(now != nullptr ? now->objectIndex : -1, m0bRunSh.frame, "another instance drawn first");
        } else {
            m0bRunSh.next++;
            if (m0bBits(x) != m0bBits(m0bRunSh.xy[2 * i]) || m0bBits(y) != m0bBits(m0bRunSh.xy[2 * i + 1])) {
                m0bRunSh.asked++;
                m0bRunSay(m, "position", m0bBits(m0bRunSh.xy[2 * i]) ^ m0bBits(m0bRunSh.xy[2 * i + 1]), m0bBits(x) ^ m0bBits(y));
            } else {
                const float g[5] = { originX, originY, xscale, yscale, angleDeg };
                m0bRunShadowAt(m, renderer, i, tpagIndex, x, y, g, color, alpha);
            }
        }
    }
    m0bFastSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}
#else
int32_t CtrM0b_batch(Renderer* renderer, const float* xy, int32_t n) {
    (void) renderer, (void) xy;
    CtrM0b_gather(n);
    return -1;
}
#endif

static M0B_CODE void m0bRunReport(void) {
    if (m0bRunsOn == 0) return;
    m0bRunFlush();
    const M0bRunN* t = &m0bRuns.total;
    logInfo("m0br: %s: %u batches of %u positions, %u answered in %u brackets (%u grouped, %u alone, %u unbracketed), %u left; %u single "
            "positions answered, %u left; turned %u, swarm %u; %u drawn the full way by the renderer, %u refusals (%u positions given "
            "back); the renderer's run after a placed batch: %u ended, %u kept (the test)\n",
            m0bRunsOn == 2 ? "the shadow check" : "answered", (unsigned) t->batches, (unsigned) t->gathered, (unsigned) t->answered,
            (unsigned) t->brackets, (unsigned) t->grouped, (unsigned) t->alone, (unsigned) t->unbracketed, (unsigned) t->left,
            (unsigned) t->singles, (unsigned) t->singleLeft, (unsigned) t->turned, (unsigned) t->swarm, (unsigned) t->broken,
            (unsigned) t->refused, (unsigned) t->returned, (unsigned) t->flushed, (unsigned) t->flushKept);
    memset(&m0bRuns.total, 0, sizeof(m0bRuns.total));
#if defined(UTK_PLAIN_RUNS)
    if (m0bRunsOn == 2) {
        m0bRunShadowClose(-2, m0bRunSh.frame, "the report");
        uint32_t e = m0bRunSh.expected, a = m0bRunSh.asked, l = m0bRunSh.lost;
        logInfo("m0br: shadow: %u positions expected: %u asked (%u the same), %u lost (closed uncompared); %s; they make %u groups, %u "
                "positions joining one; %u FAIL\n",
                (unsigned) e, (unsigned) a, (unsigned) m0bRunSh.same, (unsigned) l, e == a + l ? "reconciled" : "NOT RECONCILED",
                (unsigned) m0bRunSh.groups, (unsigned) m0bRunSh.grouped, (unsigned) m0bRunSh.fail);
        if (e != a + l) m0bRunSh.fail++;
    }
    m0bRunSh.expected = m0bRunSh.asked = m0bRunSh.same = m0bRunSh.lost = m0bRunSh.groups = m0bRunSh.grouped = 0; // (FAIL counts for the run)
    m0bRunSh.lostSaid = 0;
#endif
}

// The frame's entries (m0bViews, after the full ones are in): the fast ones, or the shadow's, where every piece goes
// to a backend that draws it and nothing of the run needs the full entries' reading.
static M0B_CODE void m0bFastFrame(M0b* m, RendererVtable* o, const Runner* runner) {
    m0bFastArmed = false;
    if (m->backend == &m0bFastTestBackend) m->backend = m0bFastTestReal; // the test frame is over
    if (m0bMode != M0B_PLACED || m->backend == nullptr || m->backend == &m0bBackend1) return;
    if (m0bRefuseAt != 0 && runner->frameCount == m0bRefuseAt && m0bFastTestFired == 0) {
        m0bFastTestReal = m->backend;
        m0bFastTestBackend = *m->backend;
        m0bFastTestBackend.beginDraw = m0bFastTestBeginDraw;
        m0bFastTestBackend.piece = m0bFastTestPiece;
        m->backend = &m0bFastTestBackend;
    }
    if (m0bFastOn == 0) return;
    // The draws the last frame gave to the full entry as covers (m0bFastCoverDraw), a line a frame
    // that had any, so a frame's hand-overs can be read beside its picture (the report line gives an interval's total
    // and empties the counts, so a count below the last seen starts again from 0). The covers themselves are judged
    // at the read (m0bCapture's "capture covered" line); by this point the frame's covers are gone.
    static uint32_t coverSeen;
    uint32_t coverNow = m0bFast.left[M0B_FAST_NO_COVER];
    if (coverNow < coverSeen) coverSeen = 0;
    if (__builtin_expect(coverNow != coverSeen, 0)) {
        logInfo("m0bf: game frame %d: %u draws to the full entry as covers\n", (int) runner->frameCount - 1,
                (unsigned) (coverNow - coverSeen));
        coverSeen = coverNow;
    }
    if (m0bList != 0 || m0bTrace != 0 || m0bWatch >= 0 || m0bFakeGroup != 0) return;
    if (m0bFastOn == 2) {
        o->drawSprite = m0bShadowSprite;
        o->drawSpritePart = m0bShadowPart;
        o->drawRectangle = m0bShadowRect;
        o->drawText = m0bShadowText;
        return;
    }
    // A frame whose read may take a cover: the cover entries (m0bFastCover), and the runs off (m0bRunTable).
    bool cover = m->readCoverLive;
    o->drawSprite = cover ? m0bFastCoverSprite : m0bFastSprite;
#if defined(UTK_PLAIN_RUNS)
    if (m0bRunsOn == 2 && !cover) o->drawSprite = m0bRunShadowSprite;
#endif
    o->drawSpritePart = cover ? m0bFastCoverPart : m0bFastPart;
    o->drawRectangle = m0bFastRect;
    o->drawText = m0bFastText;
}

static M0B_CODE void m0bFastReport(const M0b* m) {
    // Captures use these counters even when fast draws are off.
    m0bFallReport();
    M0bFast* f = &m0bFast;
    if (m0bFastOn == 0) return;
    const uint32_t* l = f->left;
    logInfo("m0bf: room %d group %d: %s: %u draws by their %u pieces; the full entries': instance %u site %u turned %u matrix %u box %u near %u "
            "surface %u answer %u, after a refusal %u, cover %u; %u refused inside; %u of no pieces not bracketed (the test word; %u bracketed all the same); shadow: %u asked, "
            "%u the same, "
            "%u FAIL\n",
            (int) m->battle.room, (int) m->battle.group, m0bFastOn == 2 ? "the shadow check" : "the fast entries", (unsigned) f->draws,
            (unsigned) f->pieces, (unsigned) l[M0B_FAST_NO_INSTANCE], (unsigned) l[M0B_FAST_NO_SITE], (unsigned) l[M0B_FAST_NO_TURN],
            (unsigned) l[M0B_FAST_NO_MATRIX], (unsigned) l[M0B_FAST_NO_BOX], (unsigned) l[M0B_FAST_NO_NEAR], (unsigned) l[M0B_FAST_NO_TARGET],
            (unsigned) l[M0B_FAST_NO_ANSWER], (unsigned) l[M0B_FAST_NO_INTERVAL], (unsigned) l[M0B_FAST_NO_COVER], (unsigned) f->refusedIn,
            (unsigned) f->unbracketed, (unsigned) f->emptyKept, (unsigned) f->asked,
            (unsigned) f->same, (unsigned) f->fail);
    if (m0bUncut != 0) {
        logInfo("m0bf: the uncut test: %u draws drawn by their placement's whole list, %u pieces more, %u of the draws culled whole; %u left as "
                "they were (no table placement known, or a piece that is no moved copy)\n",
                (unsigned) m0bFastUn.draws, (unsigned) m0bFastUn.more, (unsigned) m0bFastUn.whole, (unsigned) m0bFastUn.left);
        m0bFastUn.draws = m0bFastUn.more = m0bFastUn.whole = m0bFastUn.left = 0;
    }
#ifdef COMPOSE_ON_UNIFORM
    m0bUniReport(m);
#endif
    f->draws = f->pieces = f->asked = f->same = f->refusedIn = f->unbracketed = f->emptyKept = 0; // FAIL counts for the run
    memset(f->left, 0, sizeof(f->left));
    m0bRunReport();
#if defined(CTRPORT_STRIPFRONT)
    if (m0bStrip.holdRecord != 0)
        logInfo("m0bf: room %d group %d: strips front: %u frames a frame hold recorded, their rows one by one through the recorder "
                "(STRIP_HOLD_RECORD, expected)\n", (int) m->battle.room, (int) m->battle.group, (unsigned) m0bStrip.holdRecord);
    if (m0bStrip.asked != 0 || m0bStrip.holdRecord != 0) {
        logInfo("m0bf: room %d group %d: strips front: %u frames asked, %u taken in one bracket (%u rows, %u of them with no proved box; %u whole), %u rows "
                "whose moves differ from row 0's only in fields the bracket does not use; copies top %u bottom %u, repeating the part's rows in "
                "the hinge gap [%.2f, %.2f): top %u bottom %u, below it: top %u bottom %u\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m0bStrip.asked, (unsigned) m0bStrip.taken, (unsigned) m0bStrip.rows,
                (unsigned) m0bStrip.unknown, (unsigned) m0bStrip.whole, (unsigned) m0bStrip.keyed, (unsigned) m0bStrip.copies[0],
                (unsigned) m0bStrip.copies[1], (double) m0bStrip.gap[0], (double) m0bStrip.gap[1], (unsigned) m0bStrip.gapIn[0],
                (unsigned) m0bStrip.gapIn[1], (unsigned) m0bStrip.gapBelow[0], (unsigned) m0bStrip.gapBelow[1]);
#if defined(CTRPORT_DRAWCHECK)
        logInfo("m0bf: strips front: %u rows asked again after the commit before them, %u not their pass-1 answer\n", (unsigned) m0bStrip.again,
                (unsigned) m0bStrip.differ);
#endif
        memset(&m0bStrip, 0, sizeof(m0bStrip));
    }
#endif
    // The fall report is at the top (m0aread2: captures use these counters even when fast draws are off).
#if defined(CTRPORT_HGSKIP)
    m0bHgsReport();
#endif
#if defined(CTRPORT_LEVER1)
    void CtrLever1_flush(void);
    CtrLever1_flush(); // lever1's counts since its last line, at the runner's own frame (diag/ctr_lever1.inc)
#endif
}
// lever1 (a CTRPORT_LEVER1 measurement build only, at the file's end): whether the composer answers the
// runner's batches on this renderer now, asked at a run's proof, before any batch (CtrUtk_batchAt, set by the runner
// only around a batch, can't be asked there). diag/ctr_lever1.inc uses turned fine runs only
// where the composer answers the runs. All of these conditions must hold:
// - CtrM0b_batch's own gate: the runs answered (m0bRunsOn 1), the pieces' table live and composed, neither test word;
// - the interval not refused: after a backend's refusal the frame's later draws are the full entries' (M0b.refused),
//   and m0bRunAsk gives every position back;
// - the run not broken this frame: after the renderer drew a run's position the full way (m0bRuns.broken, m0bRunCall)
//   m0bRunBatch takes no position until the frame ends (m0bRunTick) or a run's next position clears it (m0bRunAt), as
//   the composer sees it at the batch: set, and set in this runner frame;
// - the applied layout Split, and the split's own: CtrBattlesplit_layout18 (the running choice; Top screen reads
//   Original) equal to the layout the split was made for, and not a moved fight's entry (bsMovedE: the Stylus move
//   makes layout A's split for a fight whose setting may be Original);
// - not a tall frame's group (47, 100), whose moved fine runs ctr_fbrtall.c draws straight in the run, the composer
//   not asked (CtrBattlesplit_runMoves).
#if defined(CTRPORT_LEVER1)
#if !defined(UTK_PLAIN_RUNS)
#error "CTRPORT_LEVER1 needs the runner's plain runs (UTK_PLAIN_RUNS)"
#endif
bool CtrM0b_lever1Answers(const Renderer* renderer);
__attribute__((noinline, section(".text_lever1"))) bool CtrM0b_lever1Answers(const Renderer* renderer) {
    const M0b* m = m0bState;
    if (m0bRunsOn != 1 || !m0bRunTable(m, renderer) || m->refused != 0 || m0bUncut != 0 || m0bUniform != 0) return false;
    if (m0bRuns.broken != 0 && m0bRuns.frame == renderer->runner->frameCount) return false;
    const Bs* bs = bsState.bs; // (m0bRunTable: not null, this renderer's)
    int32_t applied = CtrBattlesplit_layout18();
    return applied != CTR_BATTLE_LAYOUT_ORIGINAL && bs->layout == applied && bsMovedE == 0 && bs->group != BS_G47 &&
           bs->group != BS_TALL_G100;
}
#endif
