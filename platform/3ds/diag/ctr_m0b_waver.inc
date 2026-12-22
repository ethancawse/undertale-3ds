// Keep the ordinary composer ask and commit for each admitted row. One
// backend bracket is safe only when every answer is the same plain move. Off the fast part, a recorder hold around it
// and a hand-over say their own reason, and anything else is the existing route's (WAVER_LEGACY). retiredel: the legacy
// Split's armed bit has no writer, so it no longer gates that; WAVER_ROUTE, an armed legacy Split draw on an unknown
// table, has no producer (retiredel-cut).
#include "ctr_waverbatch_3ds.h"

unsigned __attribute__((noipa, section(".text_waverbatch")))
CtrM0b_waver(Renderer* renderer, int32_t tpag, const CtrStripPart* rows, unsigned count, uint32_t colour, float alpha) {
#if defined(CTRPORT_STRIPFRONT)
    M0b* m = m0bState;
#endif
    if (renderer->vtable->drawSpritePart != m0bFastPart && renderer->vtable->drawSpritePart != m0bFastCoverPart) {
        if (renderer->vtable->drawSpritePart == m0bhPart && m0bh.mode == M0BH_RECORD &&
            (m0bh.inner.drawSpritePart == m0bFastPart || m0bh.inner.drawSpritePart == m0bFastCoverPart))
            return CTR_WAVER_HOLD_RECORD;
#if defined(CTRPORT_STRIPFRONT)
        if (m != nullptr && !m->admitted && m->handedOver) return CTR_WAVER_HANDOVER;
#endif
        return CTR_WAVER_LEGACY;
    }
#if defined(CTRPORT_STRIPFRONT)
    if (m->refused || m0bUniform || m0bUncut || m0bFastUn.on || !CtrRenderer_bsAppBound(renderer))
        return CTR_WAVER_LEFT;
    if (m0bQuietOn && !(alpha >= 0.0625f)) return CTR_WAVER_QUIET;
    if (m->backend != &CtrPlace_emitter) return CTR_WAVER_BACKEND;
    unsigned reason = CtrWaver_emitGuard(renderer, BS_IN, tpag);
    if (reason != 0) return reason;
    // A cover's rows: the cover entry's, one by one (m0bFastCover, once a call; the row ask's answer before unit 4).
    if (m0bFastCover(m, tpag)) return CTR_WAVER_PLACEMENT;
    static const ComposeTarget target __attribute__((section(".rodata_waverbatch"))) = {
        COMPOSE_TARGET_APPLICATION, { 0, 0, 0 }, 0,
    };
    static const uint8_t copies[CTR_WAVER_ROWS][2] __attribute__((section(".rodata_waverbatch")));
    uint8_t unknown[CTR_WAVER_ROWS];
    ComposeClassState cls = m->cls;
    CtrPlaceDraw draw;
    ComposePiece piece;
    for (unsigned k = 0; k < count; ++k) {
        M0bFastAsk ask;
        if (m0bStripAsk(m, renderer, tpag, &rows[k], alpha, &ask, &unknown[k]) != M0B_FAST_OK)
            return CTR_WAVER_PLACEMENT;
        ComposeResolved res;
        Compose_resolve(&m->frame, &ask.site, ask.instance, &ask.op, &target, &cls, m->sequence + k, &res);
        // A staged class commit cannot record the live read cover's ink. Let the row entries commit it in order.
        if (m->readCoverLive && (res.observerMissing || res.observerUnknown)) return CTR_WAVER_PLACEMENT;
        if (res.count != 1 || res.landed || res.pieces[0].alpha != 255 ||
            (res.writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_REFUSED)) ||
            (m->extendAny && m0bRuleExtends(m->extends, res.resolver) &&
             Compose_caseExtend(m->admission.interval, res.resolver) != COMPOSE_EXTEND_NONE))
            return CTR_WAVER_PLACEMENT;
        if (k == 0) {
            if (!m0bFastDrawOf(m, &res, &ask, &draw)) return CTR_WAVER_PLACEMENT;
            piece = res.pieces[0];
        } else if (memcmp(&piece, res.pieces, sizeof piece) != 0) {
            return CTR_WAVER_PLACEMENT;
        }
        Compose_commit(&cls, &m->frame, &res);
    }
    draw.moves = (const CtrPlaceMove*) &piece;
    draw.list = nullptr;
    const CtrDrawpathRows batch = { rows, nullptr, copies, unknown, count, tpag, COMPOSE_EXTEND_NONE };
    if (CtrDrawpath_beginRows(renderer, &draw, &batch) != CTR_PLACE_WHOLE) return CTR_WAVER_BACKEND;
    m->placeDraw = draw;
    m->groupLast = 0;
    CtrWaver_emit(renderer, tpag, rows, count, colour, alpha, BS_IN);
    m->backend->endDraw(renderer);
    m->placeDraw.moves = nullptr;
    m->cls = cls;
    m->sequence += count;
    m->draws += count;
    m->placedDraws += count;
    m->placedPieces += count;
    m0bFast.draws += count;
    m0bFast.pieces += count;
    for (unsigned k = 0; k < count; ++k)
        if (unknown[k] != 0) m0bBoxNote(renderer, M0B_BOX_UNPROVED - 1u + unknown[k], tpag);
    return 0;
#else
    (void) tpag;
    (void) rows;
    (void) count;
    (void) colour;
    (void) alpha;
    return CTR_WAVER_BACKEND;
#endif
}
