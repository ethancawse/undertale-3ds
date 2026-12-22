#ifndef COMPOSE_TWO_H
#define COMPOSE_TWO_H
// The two_endpoint map (compose.h, "Exact forms", two_endpoint), the one copy of its arithmetic: the composer's Draw
// (Compose_frame's terms, resolveTwo's offset) and Split play (play/shot_stretch.h, where a Step puts a shot so that
// its drawn place moves as PC's does) both call these, and nothing else works the map out. Binary32, one rounding per
// operation, in the order written (the composer's build flags: no fast math, no contraction).
//
// Rows: g is a PC row of the view (room y less viewY, over cy); u the stacked row on the Top panel's scale (Top rows
// [0, 240), the hinge's [240, 240 + H), Bottom row r at 240 + H + r). a, b: the endpoints' rows; S(from), S(to): each
// endpoint plane's stacked offset (its panel row offset, plus 240 + H on the Bottom panel).
#include <stdbool.h>

// terms = {a, b, U0, U1}. False: the row is off (not b > a); the terms are written either way.
static inline bool Compose_twoTerms(float fromY, float toY, float viewY, float cy, float sFrom, float sTo, float terms[4]) {
    float a = (fromY - viewY) / cy, b = (toY - viewY) / cy;
    terms[0] = a;
    terms[1] = b;
    terms[2] = a + sFrom;
    terms[3] = b + sTo;
    return b > a;
}

// u of a row past `from` (g > a): on the stretch while g < b, then at the `to` plane's offset.
static inline float Compose_twoU(const float terms[4], float g) {
    float a = terms[0], b = terms[1], u0 = terms[2], u1 = terms[3];
    return g < b ? u0 + (u1 - u0) * ((g - a) / (b - a)) : u1 + (g - b);
}

// The row g whose u is `u`, for u past U0 (the inverse of Compose_twoU; within a rounding of it on the stretch).
static inline float Compose_twoG(const float terms[4], float u) {
    float a = terms[0], b = terms[1], u0 = terms[2], u1 = terms[3];
    return u < u1 ? a + (u - u0) * ((b - a) / (u1 - u0)) : b + (u - u1);
}
#endif
