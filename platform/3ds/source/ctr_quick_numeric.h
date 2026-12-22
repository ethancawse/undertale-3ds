#pragma once

// Included after the typed AOT declarations, in the strict-FP numeric object.
#include <float.h>
#include "ctr_quick.h"
#include "runner.h"
#include "vm_builtins.h"

typedef struct {
    CtrQuickGrid grid;
    uint32_t builtin, width_var, width_ip, exit_ip;
    GMLReal left, height;
} CtrQuickNumeric;

static inline bool ctrQuickNumericLive(const VMContext* ctx, const Renderer* renderer, const DataWin* data) {
    const Runner* runner = ctx->runner;
    return runner->renderer == renderer && renderer->runner == runner && runner->vmContext == ctx &&
           renderer->dataWin == data && runner->dataWin == data && ctx->dataWin == data;
}

// Renderer_drawSpritePartExt's source clip at unit scale. Keep the two
// conditional destination adds separate from the per-cell GMLReal addition.
static inline bool ctrQuickNumericClip(DataWin* data, uint32_t items, int32_t sprite_id, int32_t subimg,
                                       float left, float top, float width, float height, struct PreparedPart* out) {
    int32_t index = Renderer_resolveTPAGIndex(data, sprite_id, subimg);
    if (index < 0 || (uint32_t)index >= items || (uint32_t)index >= data->tpag.count) return false;
    const TexturePageItem* tpag = &data->tpag.items[index];
    if (tpag->texturePageId < 0) return false;

    *out = (struct PreparedPart){.tpag = index};
    if (tpag->targetX > left) {
        float off = tpag->targetX - left;
        out->shift_x = true;
        out->offset_x = off;
        width -= off;
        left = 0;
    } else {
        left -= tpag->targetX;
    }
    if (tpag->targetY > top) {
        float off = tpag->targetY - top;
        out->shift_y = true;
        out->offset_y = off;
        height -= off;
        top = 0;
    } else {
        top -= tpag->targetY;
    }
    if (width > tpag->sourceWidth - left) width = tpag->sourceWidth - left;
    if (height > tpag->sourceHeight - top) height = tpag->sourceHeight - top;
    if (width <= 0 || height <= 0) return false;
    out->left = left;
    out->top = top;
    out->width = width;
    out->height = height;
    return true;
}

// Without a loan: the whole grid as the renderer's one span (ctr_quick.h CtrQuick_span), or 0 with nothing done (the
// typed region then draws it). The cells are CtrQuick_numeric's own, below: each group from y0 = base_y + row with dy
// added a row, dx added a group, all in GMLReal, each position converted to float and its clip offset added. A span
// draws no script, so no exception can start inside it (the typed check is constant false here, as in the loan's tail).
static inline uint32_t ctrQuickNumericSpan(VMContext* ctx, Renderer* renderer, CtrQuickSpanFn span,
                                           const struct PreparedPart* p, const CtrQuickNumeric* spec, GMLReal x,
                                           GMLReal y0, RValue* group, RValue* dest_y, RValue* part, RValue* dest_x) {
    const CtrQuickGrid* grid = &spec->grid;
    if (grid->groups > CTR_QUICK_SPAN_MAX || grid->rows > CTR_QUICK_SPAN_MAX ||
        grid->groups * grid->rows > CTR_QUICK_SPAN_MAX) {
        CTR_QUICK_SPAN_NOTE(CTR_QUICK_SPAN_PRODUCER);
        return 0;
    }
    float xs[CTR_QUICK_SPAN_MAX], ys[CTR_QUICK_SPAN_MAX];
    GMLReal y = y0;
    for (unsigned j = 0; j < grid->rows; ++j) {
        float py = (float)y;
        if (p->shift_y) py += p->offset_y;
        ys[j] = py;
        y += grid->dy;
    }
    for (unsigned g = 0; g < grid->groups; ++g) {
        const float px = (float)x;
        xs[g] = p->shift_x ? px + p->offset_x : px;
        x += grid->dx;
    }
    // Each draw's IP is the call's, as the typed region sets it; a refusal leaves the prior one.
    const uint32_t saved_ip = ctx->ip;
    ctx->ip = grid->ip;
    if (span(renderer, p, xs, grid->groups, ys, grid->rows, renderer->drawAlpha) != 0) {
        ctx->ip = saved_ip;
        return 0;
    }
    TYPED_WB(group, TYPED_KR((GMLReal)grid->groups, GML_TYPE_VARIABLE));
    TYPED_WB(dest_y, TYPED_KR(y, GML_TYPE_VARIABLE));
    TYPED_WB(part, TYPED_KR((GMLReal)grid->rows, GML_TYPE_VARIABLE));
    TYPED_WB(dest_x, TYPED_KR(x, GML_TYPE_VARIABLE));
    return (spec->exit_ip << 1) | 1;
}

// Only lab and -pt count refusals. The typed continuation is the same with or without the counters.
static inline uint32_t ctrQuickNumericDecline(CtrQuickSpanFn span, [[maybe_unused]] unsigned reason) {
    if (span != nullptr) CTR_QUICK_SPAN_NOTE(CTR_QUICK_SPAN_PRODUCER);
    else CTR_QUICK_NOTE(reason);
    return 0;
}

// Zero is possible only before the first effect: the caller keeps the whole
// typed region as its continuation. Once admitted, only this producer owns
// the live current cell, exception handover and VM writeback.
static uint32_t CtrQuick_numeric(VMContext* ctx, RValue* stack, RValue* group, RValue* source_y,
                                 RValue* dest_y, RValue* part, RValue* dest_x, const CtrQuickNumeric* spec) {
    const CtrQuickFn tail = CtrQuick_repeat;
    const CtrQuickSpanFn span = tail == nullptr ? CtrQuick_span : nullptr;
    const Instance* self = ctx->currentInstance;
    Renderer* renderer = ctx->runner->renderer;
    if ((tail == nullptr && span == nullptr) || self == nullptr || self->objectIndex == STRUCT_OBJECT_INDEX ||
        TYPED_EXCEPTION_PENDING() || spec->builtin >= ctx->funcCallCacheCount ||
        !Utold_scalarPartIsBuiltin((BuiltinFunc)ctx->funcCallCache[spec->builtin].builtin))
        return ctrQuickNumericDecline(span, CTR_QUICK_NUM_STATE);
    if (group->type != RVALUE_REAL || group->real != 0.0 || group->assetRefType != 0 || group->ownsReference ||
        dest_x->type != RVALUE_REAL || dest_x->assetRefType != 0 || dest_x->ownsReference ||
        (source_y->type != RVALUE_REAL && source_y->type != RVALUE_INT32) ||
        source_y->assetRefType != 0 || source_y->ownsReference ||
        !(self->imageIndex >= 0 && (GMLReal)self->imageIndex <= (GMLReal)INT32_MAX))
        return ctrQuickNumericDecline(span, CTR_QUICK_NUM_OPERAND);

    uint32_t sprites, items;
    if (!CtrQuick_scope(ctx, renderer, &sprites, &items)) return ctrQuickNumericDecline(span, CTR_QUICK_NUM_SCOPE);
    DataWin* data = renderer->dataWin;
    if ((uint32_t)self->spriteIndex >= sprites) return ctrQuickNumericDecline(span, CTR_QUICK_NUM_SPRITE);

    const GMLReal row = AOT_NUM(source_y), base_y = (GMLReal)self->y;
    GMLReal x = dest_x->real;
    const GMLReal limit = FLT_MAX / 2.0;
    if (!(x > -limit && x < limit && base_y > -limit && base_y < limit && row > -limit && row < limit))
        return ctrQuickNumericDecline(span, CTR_QUICK_NUM_RANGE);

    // This particular getter is a read of sprite dimensions and scale. Use
    // its real bytecode IP, but leave the prior IP intact on a decline. It
    // raises nothing (vm_builtins.c's sprite_width: a real, 0 without a
    // sprite), so a decline after it never repeats an exception.
    if (spec->width_var >= data->vari.variableCount ||
        data->vari.variables[spec->width_var].builtinVarId != BUILTIN_VAR_SPRITE_WIDTH)
        return ctrQuickNumericDecline(span, CTR_QUICK_NUM_SPRITE);
    const int32_t sprite_id = self->spriteIndex, subimg = (int32_t)self->imageIndex;
    uint32_t saved_ip = ctx->ip;
    ctx->ip = spec->width_ip;
    const GMLReal width = typedBuiltinArrayReal(ctx, spec->width_var, -1);
    ctx->ip = saved_ip;
    if (!(width > 0 && width <= FLT_MAX)) return ctrQuickNumericDecline(span, CTR_QUICK_NUM_SPRITE);
    struct PreparedPart clipped;
    if (!ctrQuickNumericClip(data, items, sprite_id, subimg, (float)spec->left, (float)row,
                             (float)width, (float)spec->height, &clipped))
        return ctrQuickNumericDecline(span, CTR_QUICK_NUM_CLIP);
    if (span != nullptr)
        return ctrQuickNumericSpan(ctx, renderer, span, &clipped, spec, x, base_y + row, group, dest_y, part, dest_x);
    CTR_QUICK_NOTE(CTR_QUICK_NUM_TAKE);

    const CtrQuickGrid* grid = &spec->grid;
    bool prepared = true;
    GMLReal y = 0.0;
    for (unsigned g = 0; g < grid->groups; ++g) {
        y = base_y + row;
        const float px = (float)x;
        float shifted_x = prepared && clipped.shift_x ? px + clipped.offset_x : px;
        for (unsigned j = 0; j < grid->rows; ++j) {
            ctx->ip = grid->ip;
            if (prepared) {
                float py = (float)y;
                if (clipped.shift_y) py += clipped.offset_y;
                renderer->vtable->drawSpritePart(renderer, clipped.tpag, clipped.left, clipped.top,
                    clipped.width, clipped.height, shifted_x, py, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f,
                    0xFFFFFF, renderer->drawAlpha);
                // The head above is real. Only the already-selected backend
                // can consume its tail, and a decline never retries later.
                if (g == 0 && j == 0 && tail == CtrQuick_repeat && !TYPED_EXCEPTION_PENDING() &&
                    ctrQuickNumericLive(ctx, renderer, data)) {
                    CtrQuickCursor last = {x, y, 0, 0};
                    tail(ctx, renderer, &clipped, grid, &last);
                    if (last.group != 0 || last.row != 0) CTR_QUICK_NOTE(CTR_QUICK_TAIL_TAKE);
                    g = last.group;
                    j = last.row;
                    x = last.x;
                    y = last.y;
                    shifted_x = clipped.shift_x ? (float)x + clipped.offset_x : (float)x;
                } else if (g == 0 && j == 0 && tail != CtrQuick_repeat) {
                    CTR_QUICK_NOTE(CTR_QUICK_NUM_SHUT);
                }
            } else {
                (void)Utold_scalarPart(ctx, sprite_id, subimg, spec->left, row, width, spec->height, x, y);
            }
            if (TYPED_EXCEPTION_PENDING()) {
                CTR_QUICK_NOTE(CTR_QUICK_NUM_LIVE);
                if (g != 0) TYPED_WB(group, TYPED_KR((GMLReal)g, GML_TYPE_VARIABLE));
                TYPED_WB(dest_y, TYPED_KR(y, GML_TYPE_VARIABLE));
                TYPED_WB(part, TYPED_KR((GMLReal)j, j == 0 ? GML_TYPE_DOUBLE : GML_TYPE_VARIABLE));
                if (g != 0) TYPED_WB(dest_x, TYPED_KR(x, GML_TYPE_VARIABLE));
                RValue result = RValue_makeUndefined();
                result.gmlStackType = GML_TYPE_VARIABLE;
                stack[0] = result;
                ctx->stack.top = (int32_t)(stack - ctx->stack.slots) + 1;
                return grid->ip << 1;
            }
            // Never reuse the prepared clip after the live renderer/atlas is
            // replaced (including a replacement by the last issued cell).
            if (prepared && !(prepared = ctrQuickNumericLive(ctx, renderer, data))) CTR_QUICK_NOTE(CTR_QUICK_NUM_LIVE);
            y += grid->dy;
        }
        x += grid->dx;
    }
    TYPED_WB(group, TYPED_KR((GMLReal)grid->groups, GML_TYPE_VARIABLE));
    TYPED_WB(dest_y, TYPED_KR(y, GML_TYPE_VARIABLE));
    TYPED_WB(part, TYPED_KR((GMLReal)grid->rows, GML_TYPE_VARIABLE));
    TYPED_WB(dest_x, TYPED_KR(x, GML_TYPE_VARIABLE));
    return (spec->exit_ip << 1) | 1;
}
