// The draw path's transformed pieces (DP_TRANSFORM; included by ctr_drawpath.inc): a piece whose `m` scales, shears,
// turns or mirrors the call's geometry (ctr_place_piece.h: PC pixels to panel pixels). Every
// piece is drawn through a full 2D transform, so a declared Split change (a stretch, a scale, a turn) is always
// possible; stretched art is sampled nearest at native resolution; with 3DS mode off nothing here runs.
//
// How: dpPlaceM (ctr_drawpath_emit.h). The projection becomes the game's times the room's form of `m`, under the
// target's own viewport, with the piece's clip as the scissor, and every texture under the placement sampled nearest
// (DP_M_NEAREST). No vertex is changed, so a call that flushes in its middle is still placed whole, a line's ends land
// where `m` puts them (its width is transformed with it: a declared change to where a line ENDS, its width kept, is a
// resolver's extend, compose_extend.h, not a transform), and the renderer's own cull (quadOutsideView) tests the
// transformed volume. The faces are never culled (GPU_CULL_NONE), so a mirror draws.
//
// What a transformed piece needs of the core:
//   - nearest whole (DP_M_NEAREST_WHOLE, ctr_drawpath_emit.h): Smart smoothing sets the renderer's filter to linear
//     inside the game's call for a fine draw (smartLinearBegin, asgBegin), under any placement, and Smart is the
//     default; the core's nearest placement keeps Smart's averaging off while it is in force. Without the define every
//     transformed piece is refused (CTR_PLACE_NO_TRANSFORM): refused, never misdrawn.
//   - the game's own scissor (DP_M_GAME): carried through an m that keeps the axes, and the piece refused
//     (CTR_PLACE_NO_CLIP) when m turns or shears while the game's scissor is on.
//   - the PC pixel frame from the game's projection in force, not the camera's view (they part in a shake: Azahar,
//     bf_asgore, half a pixel off at twice the size), and the pixel grid's snap worked out from the game's
//     projection under the placement, so the game's vertices are Original's (under the placed one the grid snaps to
//     the transformed picture's pixels, and not at all where m turns or mirrors).
// Nothing produces such a piece yet but the core's test key (drawpath_xform): the composer places by translation only
// (compose.h, "No piece scales or rotates"; the m0b adapter's m is always 1, 0, 0, 1, dx, dy).

// The linear part may be anything that keeps area: a degenerate one would draw the picture as a line or a point,
// which no declared change asks for. The bound keeps the projection's words finite with room to spare (float24 holds
// up to 2^63) and the panel coordinates inside the PICA's range.
#define DP_XFORM_MIN_DET (1.0f / 4096.0f)
#define DP_XFORM_MAX (4096.0f)

static DP_CODE uint32_t dpTransformAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
#ifndef DP_M_NEAREST_WHOLE
    (void) p;
    (void) once;
    (void) emitted;
    return CTR_PLACE_NO_TRANSFORM;
#else
    // dpKind gives this kind a panel piece of op TRANSLATE (a group piece and a fill are theirs first).
    if (p->op != CTR_PLACE_TRANSLATE || p->panel > CTR_PLACE_BOTTOM) return CTR_PLACE_NO_OP;
    // A later piece of a call that can be made once: its vertices are gone (the replay kind's question, refused here
    // as there, since this kind's file answers for the whole piece).
    if (once != 0 && emitted != 0) return CTR_PLACE_NO_REPLAY;
    // An alpha under 255 is the alpha kind's (not built): refused as it refuses, never drawn at the game's alpha.
    if (p->alpha != 255) return CTR_PLACE_NO_ALPHA;
    for (uint32_t i = 0; 6 > i; i++) {
        // Not a number, or out of range (the comparison is false for a NaN, so it refuses that too).
        if (!(DP_XFORM_MAX >= fabsf(p->m[i]))) return CTR_PLACE_NO_TRANSFORM;
    }
    float det = p->m[0] * p->m[3] - p->m[1] * p->m[2];
    if (!(fabsf(det) >= DP_XFORM_MIN_DET)) return CTR_PLACE_NO_TRANSFORM;
    return CTR_PLACE_DONE;
#endif
}

static DP_CODE uint32_t dpTransformPiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
#ifndef DP_M_NEAREST_WHOLE
    (void) r;
    (void) d;
    (void) p;
    return CTR_PLACE_NO_TRANSFORM;
#else
    // The whole of m (its move too) is the projection's: the corner is not used, so the ink the PC view does not
    // hold is drawn wherever m puts it inside the clip.
    uint32_t got = dpPlaceM(r, d, p, p->m, DP_M_NEAREST | DP_M_GAME);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    return got == DP_PLACED ? CTR_PLACE_EMIT : got;
#endif
}
