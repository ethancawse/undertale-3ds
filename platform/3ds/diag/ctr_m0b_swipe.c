#include "ctr_m0b_swipe.h"

#include <string.h>

#include "ctr_battlesplit.h"
#include "ctr_m0b_cap.h"
#define M0B_RULE static inline __attribute__((always_inline))
#include "ctr_m0b_rule.h"
#undef M0B_RULE
#include "renderer.h"
#include "ctr_layout.h"

#define SWIPE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_undyswipe")))
#define SWIPE_NAME __attribute__((section(".rodata_undyswipe")))

static const char bodyName[] SWIPE_NAME = "obj_undynex_body";
static const char markerName[] SWIPE_NAME = "obj_npc_marker";
static const char spriteName[] SWIPE_NAME = "spr_undyneb_smear";
static const char stillName[] SWIPE_NAME = "slash";
static const char moveName[] SWIPE_NAME = "slash2";

static SWIPE_CODE void bindCatalog(CtrM0bSwipe* swipe, const DataWin* dw) {
    swipe->body = swipe->marker = swipe->sprite = -1;
    for (uint32_t i = 0; i < dw->objt.count; ++i) {
        const char* name = dw->objt.objects[i].name;
        if (name == nullptr) continue;
        if (strcmp(name, bodyName) == 0) swipe->body = (int32_t) i;
        else if (strcmp(name, markerName) == 0) swipe->marker = (int32_t) i;
    }
    for (uint32_t i = 0; i < dw->sprt.count; ++i) {
        const char* name = dw->sprt.sprites[i].name;
        if (name != nullptr && strcmp(name, spriteName) == 0) {
            swipe->sprite = (int32_t) i;
            break;
        }
    }
    const M0bVarRows rows = { (const uint8_t*) dw->vari.variables, dw->vari.variableCount, sizeof(Variable),
                              offsetof(Variable, name), offsetof(Variable, varID), offsetof(Variable, instanceType) };
    uint32_t entries;
    int32_t id;
    bool named = m0bRuleVarFind(&rows, stillName, INSTANCE_SELF, &entries, &id);
    swipe->slash = m0bRuleScoped(entries, id, named, -1);
    named = m0bRuleVarFind(&rows, moveName, INSTANCE_SELF, &entries, &id);
    swipe->slash2 = m0bRuleScoped(entries, id, named, -1);
}

static SWIPE_CODE int32_t markerId(Instance* body, int32_t var) {
    const RValue v = IntRValueHashMap_get(&body->selfVars, var);
    switch (v.type) {
        case RVALUE_REAL:
            return v.real > 0.0 && v.real < 2147483648.0 && v.real == (GMLReal) (int32_t) v.real ? (int32_t) v.real : 0;
        case RVALUE_INT32:
        case RVALUE_BOOL:
            return v.int32 > 0 ? v.int32 : 0;
#ifndef NO_RVALUE_INT64
        case RVALUE_INT64:
            return v.int64 > 0 && v.int64 <= INT32_MAX ? (int32_t) v.int64 : 0;
#endif
        default:
            return 0;
    }
}

static inline __attribute__((always_inline)) bool live(const Instance* inst) {
    return inst != nullptr && inst->active && !inst->destroyed;
}

static SWIPE_CODE const Instance* marker(const CtrM0bSwipe* swipe, const Runner* runner, int32_t id) {
    // stb_ds can write back through the lookup's lvalue. Do not write to the runner's map or lookup cache.
    __typeof_unqual__(runner->instancesById) byId = runner->instancesById;
    ptrdiff_t at;
    const Instance* inst = byId != nullptr && id > 0 ? hmget_ts(byId, id, at) : nullptr;
    return live(inst) && inst->objectIndex == swipe->marker && inst->spriteIndex == swipe->sprite ? inst : nullptr;
}

SWIPE_CODE bool CtrM0bSwipe_arm(CtrM0bSwipe* swipe, const Runner* runner, uint32_t generation) {
    swipe->moving = 0;
    if (generation == 0 || swipe->generation != generation) {
        bindCatalog(swipe, runner->dataWin);
        swipe->generation = generation;
    }
    if (swipe->body < 0 || swipe->marker < 0 || swipe->sprite < 0 || swipe->slash < 0 || swipe->slash2 < 0) return false;
    Instance** bucket = runner->instancesByExactObject[swipe->body];
    for (ptrdiff_t i = 0; i < arrlen(bucket); ++i) {
        Instance* body = bucket[i];
        if (!live(body)) continue;
        int32_t moving = markerId(body, swipe->slash2);
        if (marker(swipe, runner, moving) == nullptr) continue;
        // The birth Draw is stock; the marker's separation at its actual Draw supplies age after the boss moves it.
        int32_t still = markerId(body, swipe->slash);
        if (still <= 0 || still == moving) continue;
        swipe->moving = moving;
        return true;
    }
    return false;
}

SWIPE_CODE int32_t CtrM0bSwipe_age(const CtrM0bSwipe* swipe, Renderer* renderer, int32_t item,
                                  float xs, float ys, float angle, float alpha) {
    const Runner* runner = renderer->runner;
    const VMContext* vm = runner->vmContext;
    const Instance* moving = vm->currentInstance;
    if (swipe->moving == 0 || !live(moving) ||
        !m0bRuleSwipeOwnDraw(moving->instanceId, (uint32_t) swipe->moving, moving->objectIndex, swipe->marker,
                            moving->spriteIndex, swipe->sprite, vm->currentEventType == EVENT_DRAW, xs, ys, angle, alpha) ||
        Renderer_resolveTPAGIndex(renderer->dataWin, moving->spriteIndex, (int32_t) moving->imageIndex) != item ||
        !CtrRenderer_bsAppBound(renderer)) return 0;
    // Stock dispatch sets EVENT_DRAW but can leave stale subtype and room/startup code. A real object-event
    // site (including a nested script in an explicit Draw) is not a stock Draw.
    ComposeEventSite site;
    if (CtrM0b_capSite(vm, &site)) return 0;
    // Read the stationary reference at the actual Draw. This also rejects a marker superseded since admission.
    Instance** bucket = runner->instancesByExactObject[swipe->body];
    for (ptrdiff_t i = 0; i < arrlen(bucket); ++i) {
        Instance* body = bucket[i];
        if (!live(body) || markerId(body, swipe->slash2) != swipe->moving) continue;
        const Instance* still = marker(swipe, runner, markerId(body, swipe->slash));
        return still != nullptr && still != moving ? m0bRuleSwipeAge(moving->y - still->y) : 0;
    }
    return 0;
}

SWIPE_CODE uint32_t CtrM0bSwipe_pieces(int32_t age, int32_t hinge, int32_t bandDy,
                                      float inkTop, float inkBottom, CtrPlacePiece out[6]) {
    return m0bRuleSwipePieces(age, hinge, bandDy, inkTop, inkBottom, out);
}

__typeof__(CtrLayout_originalTwin) __real_CtrLayout_originalTwin;

// Only originalDrawUnarmed calls this continuation, after admission and before the game Draw (CMakeLists.txt, at the wrap).
SWIPE_CODE bool __wrap_CtrLayout_originalTwin(Renderer* renderer) {
    CtrM0bSwipe_admit(renderer);
    return __real_CtrLayout_originalTwin(renderer);
}
