#ifndef CTR_OMEGA_BASIS_H
#define CTR_OMEGA_BASIS_H

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

// Only the scaled rotation is shared between the bounds ask and terminal replay. The callers
// scope enabled to that draw; no corners, position, grid, clip or placement are cached.
typedef struct {
    float angle, xs, ys;
    float m0, m1, m4, m5;
    bool enabled;
} CtrOmegaBasis;
extern CtrOmegaBasis CtrOmega_basis;

// The caller has already checked for zero angle. With both scales nonzero, the zero-initialized
// key cannot match before the first fill. Match the products in Matrix4f_setTransform2D.
static inline const CtrOmegaBasis* omegaRotate(float angle, float xs, float ys) {
    CtrOmegaBasis* b = &CtrOmega_basis;
    if (!b->enabled || xs == 0.0f || ys == 0.0f) return NULL;
    if (b->angle != angle || b->xs != xs || b->ys != ys) {
        float a = -angle * ((float) M_PI / 180.0f);
        float c = cosf(a), s = sinf(a);
        b->angle = angle; b->xs = xs; b->ys = ys;
        b->m0 = c * xs; b->m1 = s * xs; b->m4 = -s * ys; b->m5 = c * ys;
    }
    return b;
}

#endif
