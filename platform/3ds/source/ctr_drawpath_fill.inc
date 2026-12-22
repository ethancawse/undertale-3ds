// The draw path's fills (DP_FILL; included by ctr_drawpath.inc): a FILL piece's colour, or its one texel times the
// colour, over exactly the piece's clip, with the call's own alpha and blend. The clip is the scissor of a placement
// with no move (dpPlaceFill), and the geometry is a rectangle that holds the view with room.
static DP_CODE uint32_t dpFillAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    (void) once;
    (void) emitted;
    if (p->alpha != 255) return CTR_PLACE_NO_ALPHA; // no producer gives a fill one today: refused, never drawn whole
    if (p->fillKind == CTR_PLACE_FILL_COLOR) return CTR_PLACE_DONE;
    if (p->fillKind != CTR_PLACE_FILL_TEXEL) return CTR_PLACE_NO_FILL;
    // A texel outside the item's stored part is clear: such a fill paints nothing, whatever its item.
    return 0.0f <= p->fillU && 0.0f <= p->fillV && 0 > p->fillItem ? CTR_PLACE_NO_FILL : CTR_PLACE_DONE;
}

static DP_CODE uint32_t dpFillPiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    bool texel = p->fillKind == CTR_PLACE_FILL_TEXEL;
    if (texel && (0.0f > p->fillU || 0.0f > p->fillV)) {
        dpNothing(d);
        return CTR_PLACE_DONE;
    }
    uint32_t got = dpPlaceFill(r, d, p);
    if (got != DP_PLACED) return got == DP_EMPTY ? CTR_PLACE_DONE : got;
    Renderer* renderer = &r->base;
    GMLCamera* camera = Runner_getCameraForView(renderer->runner, 0);
    float vx = camera != nullptr ? camera->viewX : 0.0f, vy = camera != nullptr ? camera->viewY : 0.0f;
    float vw = camera != nullptr && 0 < camera->viewWidth ? (float) camera->viewWidth : 640.0f;
    float vh = camera != nullptr && 0 < camera->viewHeight ? (float) camera->viewHeight : 480.0f;
    if (texel) {
        // One texel of the item, sampled by the GPU: a source this much of a texel about the texel's middle, so
        // every vertex samples that texel alone under either filter.
        const float span = 1.0f / 1024.0f;
        ctrVtable.drawSpritePart(renderer, p->fillItem, p->fillU + 0.5f - span * 0.5f, p->fillV + 0.5f - span * 0.5f, span, span, vx - vw, vy - vh,
                                 3.0f * vw / span, 3.0f * vh / span, 0.0f, 0.0f, 0.0f, p->fillColor, p->fillAlpha);
    } else {
        ctrVtable.drawRectangle(renderer, vx - vw, vy - vh, vx + 2.0f * vw, vy + 2.0f * vh, p->fillColor, p->fillAlpha, false);
    }
    return CTR_PLACE_DONE;
}
