// The geometry of a resolver's `extend`: compose_extend.h has the rules. Build with -fno-fast-math -ffp-contract=off,
// as compose.c: the forms are exact, one rounding per operation.
#include "compose_extend.h"

#if defined(__FAST_MATH__)
#error "compose_extend.c needs -fno-fast-math -ffp-contract=off: its float forms are exact"
#endif

#if defined(__GNUC__)
#define COMPOSE_EXTEND_CODE __attribute__((noinline, section(".text.compose_cold")))
#else
#define COMPOSE_EXTEND_CODE
#endif

// A value arithmetic can go on with: no NaN and no infinity.
static inline bool extendFinite(float v) {
    return v - v == 0.0f;
}

COMPOSE_EXTEND_CODE bool ComposeExtend_known(uint32_t mode) {
    return mode == COMPOSE_EXTEND_REFLECT || mode == COMPOSE_EXTEND_PANEL_BOTTOM || mode == COMPOSE_EXTEND_MIRROR_LEFT;
}

COMPOSE_EXTEND_CODE void ComposeExtend_mirrorLeft(const ComposeExtendPart* part, float origin, float pivot, float left, float px,
                                                ComposeExtendPart out[2]) {
    const float col = (pivot - left) / px;
    const int32_t whole = (int32_t) col;
    const int32_t right = whole - (col < (float) whole);
    const float seam = left + (((float) right - 0.5f) * px + 0.5f);
    const bool reversed = part->xs < 0.0f;
    const float far = part->sw - origin;
    const float width = reversed ? far : origin;
    const float span = width * part->xs;
    // At a texel edge the two triangles' interpolants can round to opposite columns. Bias the source at the seam
    // toward the increasing texel, leaving the outside UV and both destination edges in place.
    const float room = origin < far ? origin : far;
    const float bias = (room < 1.0f ? room : 1.0f) * (1.0f / 64.0f);
    out[0] = *part;
    if (reversed) out[0].sx += origin + bias;
    out[0].sw = width + (reversed ? -bias : bias);
    out[0].xs = span / out[0].sw;
    out[0].x = reversed ? seam : seam - span;
    out[1] = out[0];
    out[1].x = seam + (seam - out[0].x);
    out[1].xs = -out[0].xs;
}

// The PC row line `row` (ComposeExtend_line's one form, inline where this file asks it).
static inline float extendLine(const ComposeExtendView* view, float row) {
    return view->top + view->perPixel * row;
}

COMPOSE_EXTEND_CODE float ComposeExtend_line(const ComposeExtendView* view, float row) {
    return extendLine(view, row);
}

// Whether every number of a part is one arithmetic can go on with, and with them the texel and the place of the
// corner opposite its first (a sum that is finite has no term that is not).
static inline bool extendPartFinite(const ComposeExtendPart* p) {
    return extendFinite(p->sx + p->sw) && extendFinite(p->sy + p->sh) && extendFinite(p->x + p->sw * p->xs) && extendFinite(p->y + p->sh * p->ys);
}

// The PC rows a piece shows of its call, [rows[0], rows[1]); false when it shows none or is not a placed piece.
static bool extendRows(const ComposePiece* p, float* rows) {
    if (p->op != COMPOSE_OP_TRANSLATE || p->clipRect.y0 >= p->clipRect.y1) return false;
    rows[0] = (float) p->clipRect.y0 - p->dy;
    rows[1] = (float) p->clipRect.y1 - p->dy;
    return extendFinite(rows[0]) && extendFinite(rows[1]);
}

COMPOSE_EXTEND_CODE bool ComposeExtend_bottomTarget(const ComposePiece* pieces, uint32_t count, const ComposeExtendView* view,
                                                    float* target) {
    bool any = false;
    float last = 0.0f;
    for (uint32_t i = 0; count > i; i++) {
        float rows[2];
        if (pieces[i].panel != COMPOSE_PANEL_BOTTOM || !extendRows(&pieces[i], rows)) continue;
        if (!any || rows[1] > last) last = rows[1];
        any = true;
    }
    *target = any ? ComposeExtend_line(view, last) : 0.0f;
    return any;
}

COMPOSE_EXTEND_CODE bool ComposeExtend_panelBottom(const float* xy, uint32_t points, const ComposeExtendView* view, float target,
                                                   float* out) {
    if (points > COMPOSE_EXTEND_POINTS) points = COMPOSE_EXTEND_POINTS;
    for (uint32_t i = 0; 2u * points > i; i++) out[i] = xy[i];
    if (2u > points) return false;
    uint32_t apex = 0, low = 0;
    for (uint32_t i = 0; points > i; i++) {
        if (!extendFinite(xy[2u * i]) || !extendFinite(xy[2u * i + 1u])) return false;
        if (xy[2u * apex + 1u] > xy[2u * i + 1u]) apex = i;
        if (xy[2u * i + 1u] > xy[2u * low + 1u]) low = i;
    }
    float xa = xy[2u * apex], ya = xy[2u * apex + 1u], yl = xy[2u * low + 1u];
    for (uint32_t i = 0; points > i; i++) {
        if (i != apex && xy[2u * i + 1u] == ya) return false; // two vertices on the least line: no apex
    }
    float bottom = ComposeExtend_line(view, (float) COMPOSE_EXTEND_VIEW);
    if (!extendFinite(target) || !(target > yl)) return false;
    for (uint32_t i = 0; points > i; i++) {
        // Every vertex but the apex is at the view's bottom edge or past it. One above it ends an edge inside the
        // view, which PC shows whole: moved, the shape would cover rows of the view that the call's own does not.
        if (i != apex && !(xy[2u * i + 1u] >= bottom)) return false;
    }
    float s = (target - ya) / (yl - ya);
    if (!extendFinite(s)) return false;
    float moved[2 * COMPOSE_EXTEND_POINTS];
    for (uint32_t i = 0; points > i; i++) {
        float x = xy[2u * i], y = xy[2u * i + 1u];
        if (i != apex) {
            x = xa + (x - xa) * s;
            y = y == yl ? target : ya + (y - ya) * s;
            if (!extendFinite(x) || !extendFinite(y)) return false;
        }
        moved[2u * i] = x;
        moved[2u * i + 1u] = y;
    }
    for (uint32_t i = 0; 2u * points > i; i++) out[i] = moved[i];
    return true;
}

COMPOSE_EXTEND_CODE uint32_t ComposeExtend_reflect(const ComposeExtendPart* part, const ComposePiece* piece, const ComposeExtendView* view,
                                                   ComposeExtendPart* out) {
    float rows[2];
    if (!extendRows(piece, rows)) return 0;
    if (!(part->ys > 0.0f) || !(part->sh > 0.0f) || part->xs == 0.0f || !extendFinite(part->xs) || !extendFinite(part->y)) return 0;
    if (!(part->sw > 0.0f)) return 0; // no columns: nothing to show
    if (!extendPartFinite(part)) return 0;
    float h = part->sh * part->ys;
    if (!extendFinite(h) || !(h > 0.0f)) return 0;
    // The rows outside the PC view that the piece shows: above its first line, and from the line after its last.
    float top = extendLine(view, 0.0f), bottom = extendLine(view, (float) COMPOSE_EXTEND_VIEW);
    float shown0 = extendLine(view, rows[0]), shown1 = extendLine(view, rows[1]);
    if (!(extendFinite(top) && extendFinite(bottom) && extendFinite(shown0) && extendFinite(shown1))) return 0; // no view to be outside of
    float window[2][2] = { { shown0, top > shown1 ? shown1 : top }, { shown0 > bottom ? shown0 : bottom, shown1 } };
    // Only these tests decide which copies are drawn; the three below leave out work that cannot draw one. A window
    // with no rows takes no copy (t >= its first line, b <= its last). And a copy's lines only grow with k (y plus a
    // rounded k h: both steps keep the order), so once a copy starts at or after the last line of every window, no
    // copy from there on reaches one; and a copy that ends at or before the first line of every window reaches none.
    uint32_t open = (window[0][1] > window[0][0] ? 1u : 0u) | (window[1][1] > window[1][0] ? 2u : 0u);
    if (open == 0) return 0;
    float last = (open & 2u) ? window[1][1] : window[0][1]; // (the second window's last line is the later)
    float first = (open & 1u) ? window[0][0] : window[1][0]; // (and the first window's first line the earlier)
    uint32_t n = 0;
    for (int32_t k = COMPOSE_EXTEND_REFLECT_FIRST; COMPOSE_EXTEND_REFLECT_LAST >= k; k++) {
        if (k == 0) continue;
        bool mirrored = (k & 1) != 0;
         // The copy's rows are from line k to line k + 1, each one sum (layout revision 14):
        // the line two neighbours meet on is one number, the last line of one and the first of the next.
        float lo = part->y + (float) k * h, hi = part->y + (float) (k + 1) * h;
        if (lo >= last) break;
        if (first >= hi) continue; // (a copy that ends at or before the first line of every window)
        float y = mirrored ? hi : lo;
        float ys = mirrored ? -part->ys : part->ys;
        for (uint32_t w = 0; 2u > w; w++) {
            if (!(open >> w & 1u)) continue;
            float t = window[w][0] > lo ? window[w][0] : lo, b = hi > window[w][1] ? window[w][1] : hi;
            if (!(b > t) || n >= COMPOSE_EXTEND_REFLECT_MAX) continue;
            float edge = mirrored ? b : t; // the copy's first corner: its lower edge when it is drawn upward
            ComposeExtendPart* c = &out[n++];
            *c = *part;
            c->sy = part->sy + (edge - y) / ys;
            c->sh = (b - t) / part->ys;
            c->y = edge;
            c->ys = ys;
            if (!extendPartFinite(c)) return 0; // (a source height at the float's end, divided back: no copy at all then)
        }
    }
    return n;
}

#ifdef CTRPORT_TWOCAM
#if defined(__GNUC__)
#define COMPOSE_EXTEND_CAMERA __attribute__((noinline, section(".text_twocam")))
#else
#define COMPOSE_EXTEND_CAMERA
#endif

COMPOSE_EXTEND_CAMERA bool ComposeExtend_reflectPrep(const ComposePiece* piece, const ComposeExtendView* view,
                                                     ComposeExtendReflectPrep* prep) {
    float rows[2];
    if (!extendRows(piece, rows)) return false;
    float top = extendLine(view, 0.0f), bottom = extendLine(view, (float) COMPOSE_EXTEND_VIEW);
    float shown0 = extendLine(view, rows[0]), shown1 = extendLine(view, rows[1]);
    if (!(extendFinite(top) && extendFinite(bottom) && extendFinite(shown0) && extendFinite(shown1))) return false;
    prep->window[0][0] = shown0;
    prep->window[0][1] = top > shown1 ? shown1 : top;
    prep->window[1][0] = shown0 > bottom ? shown0 : bottom;
    prep->window[1][1] = shown1;
    uint32_t open = (prep->window[0][1] > prep->window[0][0] ? 1u : 0u) | (prep->window[1][1] > prep->window[1][0] ? 2u : 0u);
    if (open == 0) return false;
    prep->open = open;
    prep->last = (open & 2u) ? prep->window[1][1] : prep->window[0][1];
    prep->first = (open & 1u) ? prep->window[0][0] : prep->window[1][0];
    return true;
}

COMPOSE_EXTEND_CAMERA uint32_t ComposeExtend_reflectFast(const ComposeExtendPart* part, const ComposeExtendReflectPrep* prep,
                                                         ComposeExtendPart* out) {
    if (prep->open == 0) return 0;
    if (!(part->ys > 0.0f) || !(part->sh > 0.0f) || part->xs == 0.0f || !extendFinite(part->xs) || !extendFinite(part->y)) return 0;
    if (!(part->sw > 0.0f)) return 0;
    if (!extendPartFinite(part)) return 0;
    float h = part->sh * part->ys;
    if (!extendFinite(h) || !(h > 0.0f)) return 0;
    uint32_t open = prep->open;
    float first = prep->first, last = prep->last;
    uint32_t n = 0;
    for (int32_t k = COMPOSE_EXTEND_REFLECT_FIRST; COMPOSE_EXTEND_REFLECT_LAST >= k; k++) {
        if (k == 0) continue;
        bool mirrored = (k & 1) != 0;
        float lo = part->y + (float) k * h, hi = part->y + (float) (k + 1) * h;
        if (lo >= last) break;
        if (first >= hi) continue;
        float y = mirrored ? hi : lo;
        float ys = mirrored ? -part->ys : part->ys;
        for (uint32_t w = 0; 2u > w; w++) {
            if (!(open >> w & 1u)) continue;
            float t = prep->window[w][0] > lo ? prep->window[w][0] : lo, b = hi > prep->window[w][1] ? prep->window[w][1] : hi;
            if (!(b > t) || n >= COMPOSE_EXTEND_REFLECT_MAX) continue;
            float edge = mirrored ? b : t;
            ComposeExtendPart* c = &out[n++];
            *c = *part;
            c->sy = part->sy + (edge - y) / ys;
            c->sh = (b - t) / part->ys;
            c->y = edge;
            c->ys = ys;
            if (!extendPartFinite(c)) return 0;
        }
    }
    return n;
}
#endif
