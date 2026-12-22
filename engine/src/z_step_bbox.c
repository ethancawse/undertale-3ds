// Conservative bounds for the GM 1.4 rotated collision box.
#ifdef CTRPORT_EXACT_STEP
#include "step_bbox.h"
#include "step_exact.h"

#define STEP_BBOX_TEXT __attribute__((noipa, section(".text_stepbbox")))

static inline bool useRotatedBounds(const Runner* runner, const Instance* inst) {
    // The reference narrows the angle before converting it to radians.
    return fabs(inst->imageAngle) > 0.0001 && isfinite((float) inst->imageAngle) &&
        runner->collisionCompatibilityMode && runner->dataWin->gen8.wadVersion <= 16 &&
#ifdef CTRPORT_FLIGHT_PLAY
        (!CtrPlay_flight(runner) || !CtrPlay_tracksFlight(runner, inst)) &&
#endif
        StepExact_enabled();
}

static STEP_BBOX_TEXT bool rotatedRadius(const Sprite* sprite, const Instance* inst, double* radius) {
    // Hitcheck_rotatedBBox sorts inclusive margins before making the upper edge exclusive.
    // Subtract origins in double, as it does, before narrowing to binary32 and scaling.
    double left = 0, right = sprite->width;
    double top = 0, bottom = sprite->height;
    if (sprite->bboxMode != 1) {
        int32_t l = sprite->marginLeft, r = sprite->marginRight;
        int32_t t = sprite->marginTop, b = sprite->marginBottom;
        left = l < r ? l : r;
        right = (double) (l > r ? l : r) + 1.0;
        top = t < b ? t : b;
        bottom = (double) (t > b ? t : b) + 1.0;
    }
    float x0 = fabsf(inst->imageXscale * (float) (left - sprite->originX));
    float x1 = fabsf(inst->imageXscale * (float) (right - sprite->originX));
    float y0 = fabsf(inst->imageYscale * (float) (top - sprite->originY));
    float y1 = fabsf(inst->imageYscale * (float) (bottom - sprite->originY));
    // Require each term to be finite before selecting the maxima, including 0 * infinity.
    if (!(x0 < 0x1p20f && x1 < 0x1p20f && y0 < 0x1p20f && y1 < 0x1p20f &&
          fabsf(inst->x) < 0x1p20f && fabsf(inst->y) < 0x1p20f)) return false;
    // The binary32 sin and cos magnitudes are at most one. Each rounded axis
    // product is bounded by the corresponding maximum itself, a binary32 value.
    *radius = (double) (x0 > x1 ? x0 : x1) + (double) (y0 > y1 ? y0 : y1);
    return true;
}

STEP_BBOX_TEXT bool StepExact_rotatedInsideRoom(Runner* runner, Instance* inst, int32_t width, int32_t height) {
    if (!useRotatedBounds(runner, inst)) return false;
    const Sprite* sprite = Collision_getSprite(runner->dataWin, inst);
    double radius;
    if (sprite == nullptr || !rotatedRadius(sprite, inst, &radius)) return false;
    // Leave room for position-first double sums, rounding by up to 0.5 px,
    // and Outside Room's extra 1 px subtraction from the far edges.
    return inst->x - radius >= 2.0 && inst->x + radius <= (double) width - 1.0 &&
           inst->y - radius >= 2.0 && inst->y + radius <= (double) height - 1.0;
}

STEP_BBOX_TEXT bool StepExact_rotatedCollisionMiss(Runner* runner, Instance* inst, const InstanceBBox* other) {
    if (!other->valid || !useRotatedBounds(runner, inst)) return false;
    const Sprite* sprite = Collision_getSprite(runner->dataWin, inst);
    if (sprite == nullptr) return true;

    double radius;
    if (!rotatedRadius(sprite, inst, &radius) || !isfinite(other->left) || !isfinite(other->right) ||
        !isfinite(other->top) || !isfinite(other->bottom)) return false;
    // 0.5 px for bboxRound, plus room for the two position-first double sums.
    double padded = radius + 1.0;
    return inst->x - padded >= other->right || other->left >= inst->x + padded ||
           inst->y - padded >= other->bottom || other->top >= inst->y + padded;
}

// Reuse the two cold solid-response sequences to leave space for the reject in
// dispatchCollisionEvents' retained slot. Write both positions before either mark.
STEP_BBOX_TEXT void StepExact_restoreSolidPositions(Runner* runner, Instance* self, Instance* other) {
    self->x = self->xprevious;
    self->y = self->yprevious;
    if (self->pathIndex >= 0) self->pathPosition = self->pathPositionPrevious;
    other->x = other->xprevious;
    other->y = other->yprevious;
    if (other->pathIndex >= 0) other->pathPosition = other->pathPositionPrevious;
    SpatialGrid_markInstanceAsDirty(runner->spatialGrid, self);
    SpatialGrid_markInstanceAsDirty(runner->spatialGrid, other);
}
#endif
