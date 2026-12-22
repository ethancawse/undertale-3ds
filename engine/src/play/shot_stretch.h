#ifndef CTR_SHOT_STRETCH_H
#define CTR_SHOT_STRETCH_H
// A shot on a two_endpoint stretch at PC's drawn speed: it travels at normal PC speed, goes through the hinge and hits
// its target. The game's own acceleration is kept; only the projection's extra, wholly hidden travel at the global 1.3x
// is taken away. The arithmetic alone; which shots, which Steps and
// whose terms are play/shot_stretch.inc's.
//
// The Draw places a shot at stacked row u = map(g) (compose_two.h: Compose_twoU past `from`, the from plane's offset
// before it, the to plane's past the box top). On PC its drawn row moves by its own vspeed a Step (dy room units, dy /
// cy rows). Here the motion pass has moved it from y0 by dy, as on PC; this puts it at the y whose drawn row is the
// one PC's motion gives the drawn row: u moves by dy / cy, k times as fast while its whole extent is in the hinge's
// rows [240, 240 + H) (CtrHinge_stepY, the hinge transit's own split of the Step), then back through the map. A Step
// that starts and ends in one translated part of the map (before `from`, or past the box top) and touches no hidden
// row keeps the motion pass's own y, bit for bit. On the stretch the game's y moves less than PC's by the stretch's
// scale, so the shot reaches him later than on PC, with its own Steps' speed and size.
#include "compose/compose_two.h"
#include "play/hinge_transit.h"

// terms: Compose_twoTerms of this Step's endpoints (on: b > a); sFrom: S(from); [top, bottom]: the drawn extent about
// the origin, room units (CtrHinge_extentY); hinge: H rows; k: the hinge factor; dirs: CTR_HINGE_UP and/or DOWN.
static inline float CtrStretch_stepY(float y0, float dy, float viewY, float cy, const float terms[4], float sFrom,
                                     double top, double bottom, int hinge, double k, int dirs) {
    float yn = y0 + dy; // the motion pass's own
    float g0 = (y0 - viewY) / cy, gn = (yn - viewY) / cy;
    float u0 = g0 > terms[0] ? Compose_twoU(terms, g0) : g0 + sFrom;
    double du = dy / cy, rowTop = top / cy, rowBottom = bottom / cy;
    bool hidden = ((dy > 0.0f ? CTR_HINGE_DOWN : CTR_HINGE_UP) & dirs) != 0 &&
                  CtrHinge_hiddenTime(u0, du, k, 240.0 - rowTop, 240.0 + hinge - rowBottom) > 0.0;
    bool before = !(g0 > terms[0]) && !(gn > terms[0]), after = g0 >= terms[1] && gn >= terms[1];
    if (!hidden && (before || after)) return yn;
    float u1 = (float)CtrHinge_stepY(u0, du, rowTop, rowBottom, 240.0, 240.0 + hinge, k, dirs);
    float g1 = u1 > terms[2] ? Compose_twoG(terms, u1) : u1 - sFrom;
    return viewY + cy * g1;
}
#endif
