// Two cameras' quick ink (twocam, the put fix's cheap form). A dual camera puts a draw by its ink:
// whether the PC box CtrRenderer_m0bDrawPC gives the draw lies inside the camera's moved view, on the sides where the
// camera's clip passes that view (dpOutOf, ctr_drawpath.inc). That test only ever asks whether a box side stays on
// the view's side of an edge, so a box that holds DrawPC's box and passes it means DrawPC's box passes it too. This
// header is that outer box, made from the call's own arguments: no grid, Smart or symmetric decision is made or read,
// and none of DrawPC's arithmetic (m0bSpritePixels, ctr_renderer.c) is done. The caller
// (ctr_drawpath_twocam.inc CtrDrawpath_twocamQuickPC) first checks every condition DrawPC refuses on, and asks DrawPC
// whenever the box does not settle the put.
//
// DrawPC's box is the item's quad (its corners as m0bBoxCorners makes them, from the texture page item's target
// rectangle), moved by the renderer, then mapped to PC pixels through the game's projection with nativeOffset
// (m0bSpritePixels, ctr_renderer.c:35840-35849). This box maps the corners' box through that same matrix, so the
// native offset is already in it and is no term. The moves, in surface pixels, each side's worst case:
// - grid snap (gridSnapQuad, ctr_renderer.c:4607-4628; m0bSpritePixels:35792): the quad moves by -gridExcess or
//   -gridExcessTo (4485-4494) of corner 0, each in [-0.5, 1.5]: 1.5 left and up, 0.5 right and down;
// - drawSymmetric's step (m0bSpritePixels:35795-35810): columns only, -gridExcess of the snapped left edge, 1.5 left,
//   0.5 right, and never with Smart's fine path (`sym = !fine && ...`);
// - Smart's fine path (m0bSpritePixels:35813-35839), either its spans (m0bSmartAxes:35671 through
//   ctr_smart_region_axes.inc: a0 = floor(x0 + 0.5), a1 = a0 + floor(x1 - x0 + 0.5); a leading fringe a0 - 1 and a
//   trailing one a1 + 1, smartLeadingFringe/smartTrailingFringe 4727-4732, nativeSpans 4746, fullSpans 4779; less
//   `back`, 0.5 at half resolution: smartSpanRoom 4733), 0.5 + 1 + 0.5 = 2.0 left and up, 1 + 1 = 2.0 right and
//   down; or smartShiftQuad (5414-5420), 0.5 left and up. Fine excludes the symmetric step, so a column moves by the
//   snap and the larger of the two: 1.5 + 2.0 = 3.5 left, 0.5 + 2.0 = 2.5 right; a row by the snap and Smart: 3.5
//   up, 2.5 down;
// - a turned draw (angle not 0) is never snapped, stepped or spanned (all need quadUpright), only Smart-shifted; its
//   corners are R(-angle) (xs lx, ys ly) + (x, y) (m0bBoxCorners), so they lie within the radius
//   |(xs lx, ys ly)|'s largest of (x, y), the box of that circle taken here (no sine or cosine), grown by the
//   rounding of cosf and sinf and their products (CTR_TCQ_TURN_GROW of the radius).
// Then CTR_TCQ_SLACK more on every side for what the bound leaves out: the rounding of the products and of the
// drawn-room round trip the exact ink takes (m0bDrawRoom, m0bTcInkOf), and a grid projection whose scale is not quite
// the game's (CtrDrawpath_gridProjection). Worst case: 3.5 + 2.0 = 5.5 surface pixels left and up, 2.5 + 2.0 = 4.5
// right and down, which is 5.5 and 4.5 PC pixels on a 320 x 240 application surface and half that on a 640 x 480 one.
#ifndef CTR_TWOCAM_QUICK_H
#define CTR_TWOCAM_QUICK_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>

#ifndef CTR_TCQ_FN
#define CTR_TCQ_FN static inline
#endif

#define CTR_TCQ_SNAP_LO 1.5f   // grid snap: left and up
#define CTR_TCQ_SNAP_HI 0.5f   // grid snap: right and down
#define CTR_TCQ_SYM_LO 1.5f    // drawSymmetric's step: left (columns only)
#define CTR_TCQ_SYM_HI 0.5f    // drawSymmetric's step: right
#define CTR_TCQ_SMART_LO 2.0f  // Smart's spans (or its shift, 0.5): left and up
#define CTR_TCQ_SMART_HI 2.0f  // Smart's spans: right and down
#define CTR_TCQ_SLACK 2.0f     // the few pixels more
#define CTR_TCQ_TURN_GROW (1.0f / 4096.0f)
// The margins in surface pixels: a column moves by the snap and the larger of the step and Smart (never both), a row
// by the snap and Smart.
#define CTR_TCQ_MAX(a, b) ((a) > (b) ? (a) : (b))
#define CTR_TCQ_COL_LO (CTR_TCQ_SNAP_LO + CTR_TCQ_MAX(CTR_TCQ_SYM_LO, CTR_TCQ_SMART_LO) + CTR_TCQ_SLACK)
#define CTR_TCQ_COL_HI (CTR_TCQ_SNAP_HI + CTR_TCQ_MAX(CTR_TCQ_SYM_HI, CTR_TCQ_SMART_HI) + CTR_TCQ_SLACK)
#define CTR_TCQ_ROW_LO (CTR_TCQ_SNAP_LO + CTR_TCQ_SMART_LO + CTR_TCQ_SLACK)
#define CTR_TCQ_ROW_HI (CTR_TCQ_SNAP_HI + CTR_TCQ_SMART_HI + CTR_TCQ_SLACK)
// DrawPC refuses a corner at or past 16000 surface pixels (m0bSpritePixels:35784-35790; the spans' range,
// ctr_smart_region_axes.inc): a box that reaches 15000 gives no bound, so DrawPC is asked and refuses as it does.
#define CTR_TCQ_RANGE 15000.0f

// What a quick ask came to (CtrDrawpath_twocamQuickPC, then the adapter's m0bTcQuickIn), counted per reason in the
// m0btc log: TAKEN, the box settled the put; every other value asked DrawPC. STATE: a refusal of m0bDrawPixels or
// m0bSpritePixels on the renderer's state; PROJECTION: the game's matrix is not the plain 2D one DrawPC takes; PIXGRID:
// an item pixgrid draws; SCALE: an upright draw scaled past 2.5 (DrawPC's boxedge refusal); SMART: Smart's verdict, page
// or ink not known yet; COLD: a fine item whose clean copy may still be made; SYM: drawSymmetric's verdict not known
// yet; RANGE: no bound (a value no number, past CTR_TCQ_RANGE); NOTSPRITE: not a placed whole-sprite draw under a plain
// world (the adapter's); EDGE: the box reaches past a dual camera's moved view, where DrawPC's box may not.
enum {
    CTR_TCQ_TAKEN,
    CTR_TCQ_STATE,
    CTR_TCQ_PROJECTION,
    CTR_TCQ_PIXGRID,
    CTR_TCQ_SCALE,
    CTR_TCQ_SMART,
    CTR_TCQ_COLD,
    CTR_TCQ_SYM,
    CTR_TCQ_RANGE_OUT,
    CTR_TCQ_NOTSPRITE,
    CTR_TCQ_EDGE,
    CTR_TCQ_WHYS
};

// A run group's quick asks (the batch reuse; the adapter's m0bTcRunGroup): everything
// CtrDrawpath_twocamQuickPC tests and reads before the box depends on the renderer, the item, the call's origin, scale
// and angle and whether alpha is above 0, never on the place (x, y). So within one group, where nothing is drawn and the
// renderer is not changed between positions, a later position of the same item, arguments and alpha side needs only
// ctrTcqBox with what the first TAKEN ask read: the same function on the same values, so the same box and answer.
// `live` 0: nothing kept (the next ask is asked whole and, TAKEN, kept).
typedef struct {
    uint8_t live, lit; // lit: the kept ask's alpha was above 0
    int32_t item;
    float f[5];        // ox, oy, xs, ys, angle as the kept ask had them
    float p[6], tr[4], view[2]; // the rows, the item rectangle and the view's width and height ctrTcqBox read
} CtrTcqMemo;

// An infinity or no number, by the bits (m0bBoxOdd's test), so no compiler option folds it.
CTR_TCQ_FN bool ctrTcqOdd(float v) {
    union {
        float f;
        uint32_t u;
    } b = { v };
    return (b.u << 1) >= 0xFF000000u;
}

// The draw's box b (left, top, right, bottom) in the game's room, before the matrix: target rectangle tr (the item's
// targetX, targetY, targetWidth, targetHeight), place (x, y), origin, scale and angle as the call gives them.
CTR_TCQ_FN void ctrTcqLocal(const float* tr, float x, float y, float ox, float oy, float xs, float ys, float angle, float* b) {
    float lx0 = tr[0] - ox, ly0 = tr[1] - oy;
    float lx1 = lx0 + tr[2], ly1 = ly0 + tr[3];
    if (angle == 0.0f) {
        // (m0bBoxCorners' upright corners, m0 * lx + x and m5 * ly + y: the same products and sums)
        float a0 = xs * lx0 + x, a1 = xs * lx1 + x, c0 = ys * ly0 + y, c1 = ys * ly1 + y;
        b[0] = a0 < a1 ? a0 : a1, b[2] = a0 < a1 ? a1 : a0;
        b[1] = c0 < c1 ? c0 : c1, b[3] = c0 < c1 ? c1 : c0;
    } else {
        float ax = fabsf(xs * lx0) > fabsf(xs * lx1) ? fabsf(xs * lx0) : fabsf(xs * lx1);
        float ay = fabsf(ys * ly0) > fabsf(ys * ly1) ? fabsf(ys * ly0) : fabsf(ys * ly1);
        float rad = sqrtf(ax * ax + ay * ay);
        rad += rad * CTR_TCQ_TURN_GROW;
        b[0] = x - rad, b[2] = x + rad;
        b[1] = y - rad, b[3] = y + rad;
    }
}

// Box b's four corners through the matrix rows p (a turned view maps a box to a parallelogram: its box), into pc.
CTR_TCQ_FN void ctrTcqCorners(const float* b, const float* p, float* pc) {
    const float cx[4] = { b[0], b[2], b[2], b[0] }, cy[4] = { b[1], b[1], b[3], b[3] };
    for (int k = 0; 4 > k; k++) {
        float u = (1.0f + (p[0] * cx[k] + p[1] * cy[k] + p[2])) * 160.0f;
        float v = (1.0f - (p[3] * cx[k] + p[4] * cy[k] + p[5])) * 120.0f;
        if (k == 0) {
            pc[0] = pc[2] = u;
            pc[1] = pc[3] = v;
        } else {
            pc[0] = u < pc[0] ? u : pc[0], pc[2] = u > pc[2] ? u : pc[2];
            pc[1] = v < pc[1] ? v : pc[1], pc[3] = v > pc[3] ? v : pc[3];
        }
    }
}

// ctrTcqCorners under a matrix without a turn (p[1] = p[3] = 0, which the caller tests): u is the same at the corners
// of one column and v at the corners of one row (p[1] * y and p[3] * x are zeros, whose sign the sum's other terms
// absorb), so the four corners' fold is two per axis, met in ctrTcqCorners' order (corner 0 first, then the column
// and the row of corner 2: a value no number at corner 0 stays, one past it is passed over, as there).
CTR_TCQ_FN void ctrTcqAxes(const float* b, const float* p, float* pc) {
    float u0 = (1.0f + (p[0] * b[0] + p[1] * b[1] + p[2])) * 160.0f, u1 = (1.0f + (p[0] * b[2] + p[1] * b[1] + p[2])) * 160.0f;
    float v0 = (1.0f - (p[3] * b[0] + p[4] * b[1] + p[5])) * 120.0f, v1 = (1.0f - (p[3] * b[0] + p[4] * b[3] + p[5])) * 120.0f;
    pc[0] = pc[2] = u0;
    pc[1] = pc[3] = v0;
    pc[0] = u1 < pc[0] ? u1 : pc[0], pc[2] = u1 > pc[2] ? u1 : pc[2];
    pc[1] = v1 < pc[1] ? v1 : pc[1], pc[3] = v1 > pc[3] ? v1 : pc[3];
}

// The outer box pc (PC pixels: left, top, right, bottom) of the box DrawPC gives a whole sprite draw (ctrTcqLocal's
// arguments); p the uploaded projection's rows as DrawPC reads them (r[0].x, r[0].y, r[0].w, r[1].x, r[1].y, r[1].w,
// the game's matrix with nativeOffset: ctrTcqRows); vw, vh the application viewport's size in surface pixels. False:
// no bound (a value no number, a box past CTR_TCQ_RANGE, no viewport). Proved for views under 2^26 room units from 0: past that the sums' cancellation is not bounded here.
CTR_TCQ_FN bool ctrTcqBox(const float* tr, float x, float y, float ox, float oy, float xs, float ys, float angle, const float* p, float vw,
                          float vh, float* pc) {
    if (!(vw > 0.0f && vh > 0.0f)) return false;
    float b[4];
    ctrTcqLocal(tr, x, y, ox, oy, xs, ys, angle, b);
    if (p[1] == 0.0f && p[3] == 0.0f) ctrTcqAxes(b, p, pc);
    else ctrTcqCorners(b, p, pc);
    // Surface pixels to PC pixels: a surface column is 320 / vw PC columns, a row 240 / vh PC rows (the viewport is the
    // whole application surface, at 0, 0: DrawPC refuses any other).
    float sx = 320.0f / vw, sy = 240.0f / vh;
    pc[0] -= CTR_TCQ_COL_LO * sx, pc[2] += CTR_TCQ_COL_HI * sx;
    pc[1] -= CTR_TCQ_ROW_LO * sy, pc[3] += CTR_TCQ_ROW_HI * sy;
    for (int k = 0; 4 > k; k++) {
        if (ctrTcqOdd(pc[k])) return false;
    }
    float lim = CTR_TCQ_RANGE;
    return lim * sx > fabsf(pc[0]) && lim * sx > fabsf(pc[2]) && lim * sy > fabsf(pc[1]) && lim * sy > fabsf(pc[3]);
}

// ctrTcqBox for an upright part draw, whose corners DrawPC is given as m0bPartBox makes them: x, y
// and x + pw * xs, y + ph * ys (pw, ph the part's size in texels). The same margins: a part takes the snap and Smart's
// moves and never the symmetric step, so the columns' are wider than it needs. pc[4]: a PC row DrawPC's bottom is at or
// below (the mapped bottom less the upward moves), for a test that only asks whether the bottom is past a row.
CTR_TCQ_FN bool ctrTcqPart(float pw, float ph, float x, float y, float xs, float ys, const float* p, float vw, float vh, float* pc) {
    if (!(vw > 0.0f && vh > 0.0f)) return false;
    float x1 = x + pw * xs, y1 = y + ph * ys;
    const float b[4] = { x < x1 ? x : x1, y < y1 ? y : y1, x < x1 ? x1 : x, y < y1 ? y1 : y };
    if (p[1] == 0.0f && p[3] == 0.0f) ctrTcqAxes(b, p, pc);
    else ctrTcqCorners(b, p, pc);
    float sx = 320.0f / vw, sy = 240.0f / vh;
    pc[4] = pc[3] - CTR_TCQ_ROW_LO * sy;
    pc[0] -= CTR_TCQ_COL_LO * sx, pc[2] += CTR_TCQ_COL_HI * sx;
    pc[1] -= CTR_TCQ_ROW_LO * sy, pc[3] += CTR_TCQ_ROW_HI * sy;
    for (int k = 0; 5 > k; k++) {
        if (ctrTcqOdd(pc[k])) return false;
    }
    float lim = CTR_TCQ_RANGE;
    return lim * sx > fabsf(pc[0]) && lim * sx > fabsf(pc[2]) && lim * sy > fabsf(pc[1]) && lim * sy > fabsf(pc[3]);
}

// The inner box of an upright draw's quick box pc (ctrTcqBox's or ctrTcqPart's; vw, vh as theirs): each side moved in
// by both of its margins. A margin is how far the renderer's moves take any corner one way (the terms above: left and
// up by at most the LO margin, right and down by at most the HI one), and pc's side is the mapped corner moved out by
// one of them, so DrawPC's side lies between pc's and this one. A test that asks whether a side stays on a line's side
// therefore has DrawPC's answer wherever pc and the inner box agree. Not for a turned draw, whose pc is its circle's.
CTR_TCQ_FN void ctrTcqInner(const float* pc, float vw, float vh, float* inner) {
    float sx = 320.0f / vw, sy = 240.0f / vh;
    inner[0] = pc[0] + (CTR_TCQ_COL_LO + CTR_TCQ_COL_HI) * sx, inner[2] = pc[2] - (CTR_TCQ_COL_LO + CTR_TCQ_COL_HI) * sx;
    inner[1] = pc[1] + (CTR_TCQ_ROW_LO + CTR_TCQ_ROW_HI) * sy, inner[3] = pc[3] - (CTR_TCQ_ROW_LO + CTR_TCQ_ROW_HI) * sy;
}

// The rows ctrTcqBox reads (p: r[0].x, r[0].y, r[0].w, r[1].x, r[1].y, r[1].w) of the game's matrix (its r[0], r[1] and
// r[3] x, y and w, passed one by one: no copy of the matrix is made) as nativeOffset (ctr_renderer.c) leaves them on the
// application surface (bound, so `shift` is its whole test), surface sw x sh: half a surface pixel in clip space, the
// same products and sums on the rows it reads; its z column is not read.
CTR_TCQ_FN void ctrTcqRows(float x0, float y0, float w0, float x1, float y1, float w1, float x3, float y3, float w3, bool shift, float sw,
                           float sh, float* p) {
    if (shift) {
        float dx = 1.0f / sw, dy = -1.0f / sh;
        x0 += dx * x3, y0 += dx * y3, w0 += dx * w3;
        x1 += dy * x3, y1 += dy * y3, w1 += dy * w3;
    }
    p[0] = x0, p[1] = y0, p[2] = w0, p[3] = x1, p[4] = y1, p[5] = w1;
}

#endif
