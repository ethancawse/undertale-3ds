#define RValue_toRealOther Gm14Round_toRealOther
#define RValue_toInt32Other Gm14Round_toInt32Other
#include "round_gm14.h"
#include "instance.h"
#include "runner.h"
#include "spatial_grid.h"

#if defined(__3DS__) && defined(__GNUC__)
#define ROUND_GM14_TEXT __attribute__((section(".text_round_gm14")))
#else
#define ROUND_GM14_TEXT
#endif

static ROUND_GM14_TEXT void snapInstance(VMContext* ctx, RValue* args) {
    Instance* inst = ctx->currentInstance;
    if (inst == nullptr) return;

    GMLReal hsnap = RValue_toReal(args[0]);
    GMLReal vsnap = RValue_toReal(args[1]);
    // Both native GM 1.4 entries round the grid quotient to the nearest even integer at a tie.
    if (hsnap > 0.0) {
        inst->x = (float) (GMLReal_bankersRound(inst->x / hsnap) * hsnap);
        SpatialGrid_markInstanceAsDirty(ctx->runner->spatialGrid, inst);
    }
    if (vsnap > 0.0) {
        inst->y = (float) (GMLReal_bankersRound(inst->y / vsnap) * vsnap);
        SpatialGrid_markInstanceAsDirty(ctx->runner->spatialGrid, inst);
    }
}

ROUND_GM14_TEXT RValue MoveSnap_move(VMContext* ctx, RValue* args, MAYBE_UNUSED int32_t argCount) {
    snapInstance(ctx, args);
    return RValue_makeReal(0.0);
}

ROUND_GM14_TEXT RValue MoveSnap_action(VMContext* ctx, RValue* args, MAYBE_UNUSED int32_t argCount) {
    snapInstance(ctx, args);
    return RValue_makeUndefined();
}

ROUND_GM14_TEXT GMLReal Gm14_round(GMLReal value) {
    return GMLReal_bankersRound(value);
}

ROUND_GM14_TEXT float Gm14_roundf(float value) {
    return (float) GMLReal_bankersRound((GMLReal) value);
}

ROUND_GM14_TEXT int32_t Gm14_lerpColor(int32_t color1, int32_t color2, float amount) {
    float inverse = (float) (1.0 - (double) amount);
    uint32_t color = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        int32_t first = ((uint32_t) color1 >> shift) & 0xffu;
        int32_t second = ((uint32_t) color2 >> shift) & 0xffu;
        double channel = (double) first * inverse + (double) second * amount;
        double rounded = GMLReal_bankersRound((GMLReal) channel);
        // GM 1.4 stores the low byte of the rounded signed integer.
        if (rounded >= -2147483648.0 && rounded < 2147483648.0) {
            color |= ((uint32_t) (int32_t) rounded & 0xffu) << shift;
        }
    }
    return (int32_t) color;
}

#if !defined(CTRPORT_LAYERFIX_RELEASE_LAYOUT)
uint32_t Gm14_particleColour(uint32_t from, uint32_t to, GMLReal amount) {
    uint32_t result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        GMLReal first = (from >> shift) & 0xffu;
        GMLReal second = (to >> shift) & 0xffu;
        GMLReal rounded = GMLReal_bankersRound(first + (second - first) * amount);
        uint32_t channel = rounded > 255 ? 255 : rounded > 0 ? (uint32_t) rounded : 0;
        result |= channel << shift;
    }
    return result;
}
#endif

ROUND_GM14_TEXT RValue Gm14_mergeColor(MAYBE_UNUSED VMContext* ctx, RValue* args, MAYBE_UNUSED int32_t argCount) {
    int32_t color1 = (int32_t) RValue_toColour(args[0]);
    int32_t color2 = (int32_t) RValue_toColour(args[1]);
    float amount = (float) RValue_toReal(args[2]);
    return RValue_makeReal((GMLReal) Gm14_lerpColor(color1, color2, amount));
}

#define DRAW_HEALTHBAR_ENTRY ROUND_GM14_TEXT RValue Gm14_drawHealthbar
#define DRAW_HEALTHBAR_LERP Gm14_lerpColor
#include "draw_healthbar_body.inc"
#undef DRAW_HEALTHBAR_LERP
#undef DRAW_HEALTHBAR_ENTRY
