// A sprite draw's box as the renderer draws it: one helper for every producer of the composer's bounds (the m0b
// adapter's full and short paths, and the fast entries). The producers previously scaled
// the near edge and the size apart, ((tx - ox) * s) + (w * s), where the renderer adds the size before it scales,
// s * ((tx - ox) + w); in binary32 the two differ, and an upright 8x15 item at origin Y 20,000,000, y 22,000,224 and
// yscale 1.1 advertised rows [224, 240) for a bottom vertex at 242.
//
// What this box is, side by side, and how far it is proved:
// 1. The four corners, bit for bit as the renderer makes them: utkDrawSpriteBody and ctrDrawSprite (ctr_renderer.c)
//    take lx0 = targetX - originX, lx1 = lx0 + targetWidth (and the same in y), then setDrawTransform's matrix and
//    Matrix4f_transformPoint: px = m0 * lx + m4 * ly + x, py = m1 * lx + m5 * ly + y, with m0 = xscale, m4 = 0,
//    m1 = 0, m5 = yscale when the angle is 0, else Matrix4f_setTransform2D's cosine and sine of
//    -angle * (pi / 180). The same expressions in the same order on the same compiler and library give the same
//    bits (the 3DS's VFP multiply-accumulate rounds the product, as a separate multiply does).
// 2. The pixel grid (gridSnapQuad, drawSymmetric). An upright quad drawn on the application surface may be moved
//    onto even surface pixels: gridExcess(s) = s - (ceil(s - 0.5) & ~1) is in [-0.5, 1.5] for a surface
//    coordinate s of magnitude below 16384 (its bias 16384.5 - s then converts as a floor; the rounding of that sum
//    is below 2^-9). The quad moves by -gridExcess / k, k surface pixels to the drawing unit: rows at most 1.5 / k
//    up and 0.5 / k down; columns twice in drawSymmetric (the snap, then the left edge onto an even column), so at
//    most 3 / k left and 1 / k right. The box is widened by those, with 0.01 of a pixel more for the products.
//    UNDERTALE's point-sampled draws go to the PC's place instead (gridPcPlace: the quad moves by gridPcCentre,
//    phase - P / 2, under P / 2 / k either way; origphase). P is 1 where a texel is an odd number of
//    surface pixels, and the move then stays inside the even move's box. P is 2 where it is an even number: the move
//    reaches 1 / k down and the moved edges land on surface pixel centres, so on a frame drawn at full resolution a
//    GPU's snap may draw the row whose centre is the moved bottom edge. Such a quad is a whole even number of surface
//    pixels high (texels of an even size), so a box that size (within M0B_BOX_SIZE_SLACK) takes M0B_BOX_PC_DOWN
//    below instead; every other box keeps the even move's.
//    Proved when the caller knows k and the grid's offset o (unitsX, unitsY: drawing units to the surface pixel,
//    1 / k, 0 where the grid is off, so nothing moves; offX, offY: o, updateGridMap's surface pixel of drawing unit 0)
//    and, at each extreme v of the box, the surface coordinate k * v + o is below M0B_BOX_SURFACE in magnitude, so
//    corner 0's and the left edge's s stay inside 16384 (past it the bias's floor is wrong and the move reaches
//    2.49 pixels, as with a camera whose top is at -11900). The product k * v is kept below
//    M0B_BOX_SAFE too: its rounding is part of s, and the 0.01 of a pixel holds only while it is below 2^-10.
// 3. The rasterizer's pixel-centre rule: a pixel is drawn when its centre is inside the moved quad, so every drawn
//    pixel's centre is inside the widened box.
// A side the helper cannot prove (a corner that is no finite number, a corner too far out for the grid's arithmetic, k
// not known) is flagged in the returned mask; the caller counts it and tells the composer the bounds are unknown.
// The box is then the exact corners' (or the point (x, y) when a corner is not finite). A box with an infinite side
// only encloses the draw, and is never ACTUAL (not on a grid-off axis either), so a corner
// that is no number or an infinity flags every side, whichever axis it is on and whether the grid is on there or not.
#ifndef CTR_M0B_BOX_H
#define CTR_M0B_BOX_H

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#ifdef CTRPORT_TWOCAM
#include "ctr_omega_basis.h"
#endif

#ifndef M0B_BOX_FN
#define M0B_BOX_FN static inline
#endif

enum { M0B_BOX_LEFT = 1u, M0B_BOX_TOP = 2u, M0B_BOX_RIGHT = 4u, M0B_BOX_BOTTOM = 8u, M0B_BOX_ALL = 15u };
// The grid's move in surface pixels (2. above), each with 0.01 of a pixel for the rounding of the products.
#define M0B_BOX_SNAP_LEFT 3.01f
#define M0B_BOX_SNAP_RIGHT 1.01f
#define M0B_BOX_SNAP_UP 1.51f
#define M0B_BOX_SNAP_DOWN 0.51f
// The PC place's centring at P 2 (2. above): rows up to 1 down, for a box a whole even number of surface pixels high.
// The size test takes twice the renderer's GRID_SIZE_SLACK (1/256), so a quad gridPcCentre takes as whole is never
// missed for the rounding of the box's own sum. Only where the PC place exists (M0B_BOX_PC: UNDERTALE; DELTARUNE
// keeps the even move everywhere).
#define M0B_BOX_PC_DOWN 1.01f
#define M0B_BOX_SIZE_SLACK (2.0f / 256.0f)
#ifndef M0B_BOX_PC
#ifdef ENABLE_WAD16
#define M0B_BOX_PC 1
#else
#define M0B_BOX_PC 0
#endif
#endif
// The surface coordinate the grid's arithmetic is proved for (2. above; DrawPC's own refusal, m0bSpritePixels, has
// the same bound), and the largest product k * v whose rounding the 0.01 of a pixel holds.
#define M0B_BOX_SURFACE 16000.0f
#define M0B_BOX_SAFE 12000.0f

// An infinity or no number (the exponent's bits all set): by the bits, as m0bFastOdd, so no compiler option folds it.
M0B_BOX_FN bool m0bBoxOdd(float v) {
    union {
        float f;
        uint32_t u;
    } b = { v };
    return (b.u << 1) >= 0xFF000000u;
}

// The renderer's corners of a sprite draw (1. above), in its order: corner k is (px[k], py[k]) for the item's
// (lx0, ly0), (lx1, ly0), (lx1, ly1), (lx0, ly1).
M0B_BOX_FN void m0bBoxCorners(float tx, float ty, float tw, float th, float x, float y, float originX, float originY, float xscale,
                              float yscale, float angleDeg, float* px, float* py) {
    float lx0 = tx - originX;
    float ly0 = ty - originY;
    float lx1 = lx0 + tw;
    float ly1 = ly0 + th;
    float m0 = xscale, m1 = 0.0f, m4 = 0.0f, m5 = yscale;
    if (angleDeg != 0.0f) {
#ifdef CTRPORT_TWOCAM
        const CtrOmegaBasis* b = omegaRotate(angleDeg, xscale, yscale);
        if (b != NULL) {
            m0 = b->m0; m1 = b->m1; m4 = b->m4; m5 = b->m5;
        } else
#endif
        {
            float a = -angleDeg * ((float) M_PI / 180.0f);
            float c = cosf(a), s = sinf(a);
            m0 = c * xscale; m1 = s * xscale;
            m4 = -s * yscale; m5 = c * yscale;
        }
    }
    const float lx[4] = { lx0, lx1, lx1, lx0 }, ly[4] = { ly0, ly0, ly1, ly1 };
    for (int k = 0; 4 > k; k++) {
        px[k] = m0 * lx[k] + m4 * ly[k] + x;
        py[k] = m1 * lx[k] + m5 * ly[k] + y;
    }
}

// The box r = { left, top, right, bottom } that holds every pixel centre the renderer draws for the quad of corners
// px, py, as the renderer made them (2. and 3. above), and the mask of its sides that are not proved; (x, y) the point
// given when a corner is not finite. unitsX, unitsY: drawing units to the surface pixel the grid moves the quad by
// (0: the grid is off in that axis, nothing moves; below 0: not known, no side of it is proved); offX, offY: the
// grid's offset, the surface pixel of drawing unit 0 (unused in an axis whose units are 0).
M0B_BOX_FN uint32_t m0bBoxQuad(float* r, const float* px, const float* py, float x, float y, float unitsX, float unitsY, float offX,
                               float offY) {
    r[0] = r[2] = px[0];
    r[1] = r[3] = py[0];
    for (int k = 0; 4 > k; k++) {
        if (m0bBoxOdd(px[k]) || m0bBoxOdd(py[k])) {
            r[0] = r[2] = x;
            r[1] = r[3] = y;
            return M0B_BOX_ALL;
        }
        if (r[0] > px[k]) r[0] = px[k];
        if (px[k] > r[2]) r[2] = px[k];
        if (r[1] > py[k]) r[1] = py[k];
        if (py[k] > r[3]) r[3] = py[k];
    }
    uint32_t unknown = 0;
    // A side is moved out only where the move is exact enough to keep its meaning (the sum leaves the corner). The
    // surface bound is taken in drawing units, |v + o / k| < M0B_BOX_SURFACE / k: a multiply, not a divide per side.
    if (unitsX == 0.0f) {
    } else if (unitsX > 0.0f && M0B_BOX_SAFE * unitsX > fabsf(r[0]) && M0B_BOX_SAFE * unitsX > fabsf(r[2]) &&
               M0B_BOX_SURFACE * unitsX > fabsf(r[0] + offX * unitsX) && M0B_BOX_SURFACE * unitsX > fabsf(r[2] + offX * unitsX)) {
        float a = r[0] - M0B_BOX_SNAP_LEFT * unitsX, b = r[2] + M0B_BOX_SNAP_RIGHT * unitsX;
        if (a < r[0]) r[0] = a; else unknown |= M0B_BOX_LEFT;
        if (b > r[2]) r[2] = b; else unknown |= M0B_BOX_RIGHT;
    } else {
        unknown |= M0B_BOX_LEFT | M0B_BOX_RIGHT;
    }
    if (unitsY == 0.0f) {
    } else if (unitsY > 0.0f && M0B_BOX_SAFE * unitsY > fabsf(r[1]) && M0B_BOX_SAFE * unitsY > fabsf(r[3]) &&
               M0B_BOX_SURFACE * unitsY > fabsf(r[1] + offY * unitsY) && M0B_BOX_SURFACE * unitsY > fabsf(r[3] + offY * unitsY)) {
        float down = M0B_BOX_SNAP_DOWN;
#if M0B_BOX_PC
        // A whole even number of surface pixels high: the PC place may centre it up to 1 down (2. above).
        float t = (r[3] - r[1]) / unitsY, n = (float) (int32_t) (0.5f * t + 0.5f);
        if (n >= 1.0f && M0B_BOX_SIZE_SLACK > fabsf(t - 2.0f * n)) down = M0B_BOX_PC_DOWN;
#endif
        float a = r[1] - M0B_BOX_SNAP_UP * unitsY, b = r[3] + down * unitsY;
        if (a < r[1]) r[1] = a; else unknown |= M0B_BOX_TOP;
        if (b > r[3]) r[3] = b; else unknown |= M0B_BOX_BOTTOM;
    } else {
        unknown |= M0B_BOX_TOP | M0B_BOX_BOTTOM;
    }
    return unknown;
}

// A sprite draw's box (1., 2. and 3. above): its corners as the renderer makes them, then m0bBoxQuad.
M0B_BOX_FN uint32_t m0bBoxSprite(float* r, float tx, float ty, float tw, float th, float x, float y, float originX, float originY,
                                 float xscale, float yscale, float angleDeg, float unitsX, float unitsY, float offX, float offY) {
    float px[4], py[4];
    m0bBoxCorners(tx, ty, tw, th, x, y, originX, originY, xscale, yscale, angleDeg, px, py);
    return m0bBoxQuad(r, px, py, x, y, unitsX, unitsY, offX, offY);
}

#endif
