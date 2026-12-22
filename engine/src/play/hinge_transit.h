#ifndef CTR_HINGE_TRANSIT_H
#define CTR_HINGE_TRANSIT_H
// Split's hinge transit (only the vertical speed of a bullet increases, its horizontal speed stays
// consistent; k = 1.3): while a projectile's whole visible extent is inside the
// hidden band between the screens, its vertical motion runs k times as fast. x, the on-screen speed and everything else
// keep PC's clock. This file is the arithmetic alone; which projectiles, which band and when are the play's
// (play/hinge_transit.inc).
//
// One Step's vertical motion: the motion pass moves the origin from y0 by dy (PC's displacement for the whole Step).
// The extent is [y + top, y + bottom] (top <= bottom, room units about the origin), wholly hidden while y is in
// [a, b] = [b0 - top, b1 - bottom] for the band [b0, b1) (room units). Outside that interval the origin moves at PC's
// rate, dy a Step; inside it at k dy. The Step's time is split exactly: native travel up to the entry point, faster
// travel through at most the rest of the interval, native travel for the time left after the exit. Crossing the
// whole interval costs (b - a) / (k |dy|) Steps, not (b - a) / |dy|.
#include <math.h>
#include <stdbool.h>

enum { CTR_HINGE_DOWN = 1, CTR_HINGE_UP = 2 }; // the directions a rule allows (a bit set)

// The fraction of the Step's time (0..1) spent wholly hidden: dy a Step outside [a, b], k dy inside.
static inline double CtrHinge_hiddenTime(double y0, double dy, double k, double a, double b) {
    if (!(a <= b) || dy == 0.0 || !(k >= 1.0)) return 0.0;
    double v = dy > 0.0 ? dy : -dy;
    double enter, inside; // native time before the entry point; distance inside the interval from there
    if (dy > 0.0) {
        if (y0 >= b) return 0.0;
        enter = y0 < a ? (a - y0) / v : 0.0;
        inside = b - (y0 < a ? a : y0);
    } else {
        if (y0 <= a) return 0.0;
        enter = y0 > b ? (y0 - b) / v : 0.0;
        inside = (y0 > b ? b : y0) - a;
    }
    if (enter >= 1.0) return 0.0;
    double t = inside / (k * v);
    return t < 1.0 - enter ? t : 1.0 - enter;
}

// The origin's y after the Step: y0 + dy (1 + (k - 1) tau), tau the hidden time. y0 + dy when the direction is not
// allowed (dirs: CTR_HINGE_DOWN and/or CTR_HINGE_UP), the band is empty or lower than the extent is tall, or the
// extent is never wholly inside it during the Step.
static inline double CtrHinge_stepY(double y0, double dy, double top, double bottom, double b0, double b1, double k,
                                    int dirs) {
    if (dy == 0.0 || !((dy > 0.0 ? CTR_HINGE_DOWN : CTR_HINGE_UP) & dirs)) return y0 + dy;
    double tau = CtrHinge_hiddenTime(y0, dy, k, b0 - top, b1 - bottom);
    return tau > 0.0 ? y0 + dy * (1.0 + (k - 1.0) * tau) : y0 + dy;
}

// A sprite's visible extent along y about its origin (the pivot), the same at every image_angle: the circle through
// the farthest corner of its opaque bounds (margins as the data stores them, right and bottom inclusive), each axis
// scaled about the origin. Rotation-invariant, so a spinning projectile's band does not change with its angle, and
// never smaller than the drawn image at any angle. False for an empty box.
static inline bool CtrHinge_extentY(double marginLeft, double marginRight, double marginTop, double marginBottom,
                                    double originX, double originY, double xscale, double yscale, double* top,
                                    double* bottom) {
    if (marginRight < marginLeft || marginBottom < marginTop) return false;
    double ax = xscale < 0.0 ? -xscale : xscale, ay = yscale < 0.0 ? -yscale : yscale;
    double r2 = 0.0;
    for (int c = 0; c < 4; ++c) {
        double dx = ((c & 1) ? marginRight + 1.0 - originX : marginLeft - originX) * ax;
        double dy = ((c & 2) ? marginBottom + 1.0 - originY : marginTop - originY) * ay;
        double d2 = dx * dx + dy * dy;
        if (d2 > r2) r2 = d2;
    }
    double r = sqrt(r2);
    *top = -r;
    *bottom = r;
    return true;
}
#endif
