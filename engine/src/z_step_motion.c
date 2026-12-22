// Old UNDERTALE has the GM 1.4 forward-motion body in its retained slot.
// Repeated direction writes and friction updates can share its trig work.
#ifdef CTRPORT_EXACT_STEP
#include "step_exact.h"
#include "instance.h"
#include "ctr_battlesplit.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

enum { DIRECTION_CACHE_BITS = 7, DIRECTION_CACHE_SIZE = 1 << DIRECTION_CACHE_BITS };

typedef struct {
    uint32_t directionBits;
    float cosine, sine;
    bool valid;
} DirectionCacheEntry;

static DirectionCacheEntry* directionCache;
static bool directionCacheUnavailable;
#ifdef CTRPORT_STEP_BENCH
bool StepExact_benchDisabled;
#endif

// The float subtraction and strict epsilon are the same as parity_motion_body.inc.
// Widen before adding half so rounding the addition cannot cross an integer.
static inline float snapComponent(float value) {
    if (fabsf(value) < 0x1p23f) {
        double wide = value;
        int32_t nearest = (int32_t) (wide >= 0.0 ? wide + 0.5 : wide - 0.5);
        float rounded = (float) nearest;
        if (fabsf(value - rounded) < 0x1.a36e2ep-14f) return rounded;
    }
    return value;
}

__attribute__((noipa, section(".text_stepmotion")))
bool StepExact_enabled(void) {
#ifdef CTRPORT_STEP_BENCH
    if (StepExact_benchDisabled) return false;
#endif
    int32_t layout = CtrBattlesplit_setting();
    return layout == CTR_BATTLE_LAYOUT_A || layout == CTR_BATTLE_LAYOUT_C;
}

__attribute__((noipa, section(".text_stepmotion")))
void StepExact_computeComponents(Instance* inst) {
    if (!StepExact_enabled() || directionCacheUnavailable || !isfinite(inst->direction) || !isfinite(inst->speed)) {
        Instance_computeComponentsFromSpeed(inst);
        return;
    }
    if (directionCache == nullptr) {
        directionCache = calloc(DIRECTION_CACHE_SIZE, sizeof(*directionCache));
        if (directionCache == nullptr) {
            directionCacheUnavailable = true;
            Instance_computeComponentsFromSpeed(inst);
            return;
        }
    }

    uint32_t bits;
    memcpy(&bits, &inst->direction, sizeof(bits));
    uint32_t mixed = bits ^ (bits >> 16);
    DirectionCacheEntry* entry = &directionCache[(mixed * UINT32_C(0x9e3779b9)) >> (32 - DIRECTION_CACHE_BITS)];
    if (!entry->valid || entry->directionBits != bits) {
        // Each narrowing and the division match the retained body's stages.
        float radians = (float) (((double) inst->direction * (double) 0x1.921fb6p+1f) / 180.0);
        *entry = (DirectionCacheEntry) {
            .directionBits = bits, .cosine = (float) cos((double) radians), .sine = (float) sin((double) radians),
            .valid = true,
        };
    }
    inst->hspeed = snapComponent(inst->speed * entry->cosine);
    inst->vspeed = snapComponent(-inst->speed * entry->sine);
}
#endif
