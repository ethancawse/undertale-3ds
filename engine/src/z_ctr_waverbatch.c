#include "wad_versions.h"
#include "ctr_waverbatch.h"

#ifdef CTR_WAVER_LAB
#include "aot/vm_aot.h"
#include "instance.h"
#include "log.h"
#include "runner.h"
#include "vm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define WAVER_CODE __attribute__((noipa, section(".text_waverbatch")))

unsigned CtrWaver_mode;
CtrWaverCounts CtrWaver_counts;
static unsigned waverFalls[CTR_WAVER_FALLBACK_COUNT];

bool WAVER_CODE CtrWaver_ini(const char* line) {
    int mode;
    if (sscanf(line, " waverbatch = %d", &mode) != 1 || (unsigned) mode > CTR_WAVER_SHADOW) return false;
    CtrWaver_mode = (unsigned) mode;
    logInfo("waverbatch: mode %d\n", mode);
    return true;
}

void WAVER_CODE CtrWaver_fallback(unsigned reason, const Renderer* renderer) {
    static const char* const names[] = {
        [CTR_WAVER_SCRIPT] = "WAVER_SCRIPT", [CTR_WAVER_CAPACITY] = "WAVER_CAPACITY",
        [CTR_WAVER_LEGACY] = "WAVER_LEGACY", [CTR_WAVER_HOLD_RECORD] = "WAVER_HOLD_RECORD",
        [CTR_WAVER_HANDOVER] = "WAVER_HANDOVER", [CTR_WAVER_ROUTE] = "WAVER_ROUTE",
        [CTR_WAVER_STATE] = "WAVER_STATE", [CTR_WAVER_PLACEMENT] = "WAVER_PLACEMENT",
        [CTR_WAVER_BACKEND] = "WAVER_BACKEND",
        [CTR_WAVER_MEMORY] = "WAVER_MEMORY",
        [CTR_WAVER_SMART_ROW] = "WAVER_SMART_ROW",
        [CTR_WAVER_BONEPULSE] = "WAVER_BONEPULSE",
        [CTR_WAVER_SURFACE] = "WAVER_SURFACE",
        [CTR_WAVER_LEFT] = "WAVER_LEFT",
        [CTR_WAVER_QUIET] = "WAVER_QUIET",
        [CTR_WAVER_BOUND_SURFACE] = "WAVER_BOUND_SURFACE",
    };
    unsigned count = ++waverFalls[reason];
    if (count == 1 || count % 256 == 0)
        logInfo("waverbatch: fallback %s (%s), frame %d, count %u\n", names[reason],
                (reason <= CTR_WAVER_HANDOVER || reason == CTR_WAVER_SMART_ROW || reason == CTR_WAVER_BONEPULSE ||
                 reason == CTR_WAVER_SURFACE || reason == CTR_WAVER_LEFT || reason == CTR_WAVER_QUIET ||
                 reason == CTR_WAVER_BOUND_SURFACE)
                    ? "expected" : "unexpected",
                (int) renderer->runner->frameCount, count);
}

void WAVER_CODE CtrWaver_report(const char* scope) {
    if (CtrWaver_mode != CTR_WAVER_BATCH) return;
    unsigned falls = 0;
    for (unsigned k = 1; k < CTR_WAVER_FALLBACK_COUNT; ++k) falls += waverFalls[k];
    // A batched row emits one quad. Delegated seam and Smart rows are outside the spans.
    logInfo("waverbatch: summary scope=%s rows_batched=%u quads_emitted=%u flushes=%u fallbacks=%u\n",
            scope, CtrWaver_counts.quads, CtrWaver_counts.quads, CtrWaver_counts.flushes, falls);
}

CtrWaverRow* WAVER_CODE CtrWaver_collect(const Renderer* renderer) {
    static CtrWaverRow* rows;
    if (rows == nullptr) {
        rows = malloc(CTR_WAVER_ROWS * sizeof(*rows));
        if (rows == nullptr) CtrWaver_fallback(CTR_WAVER_MEMORY, renderer);
    }
    return rows;
}

CtrWaverRow* WAVER_CODE CtrWaver_collectSprite(const Renderer* renderer, int32_t sprite, int32_t subimg) {
    DataWin* data = renderer->dataWin;
    const int32_t tpag = Renderer_resolveTPAGIndex(data, sprite, subimg);
    if ((uint32_t) tpag >= data->tpag.count) return nullptr;
    // Surface sprite pages count down from -2. Keep the caller's existing surface draw path.
    if (data->tpag.items[tpag].texturePageId < -1) {
        CtrWaver_fallback(CTR_WAVER_SURFACE, renderer);
        return nullptr;
    }
    return CtrWaver_collect(renderer);
}

enum { PHASE, PERIOD, AMPLITUDE, THICKNESS, ROW, VAR_COUNT };
static int32_t scanlineCode;
static int32_t scanlineVar[VAR_COUNT];
static int32_t scanlineDrawFunc;

uint32_t UtFlames_waverDigest(const uint8_t* bytes, uint32_t length);
int32_t UtFlames_waverOperandVar(VMContext* ctx, const uint8_t* bytes, uint32_t off);
RValue* UtFlames_slot(Instance* inst, int32_t varID);

typedef struct {
    CtrWaverRow row;
    int32_t sprite, subimg;
    float left, width, sx, sy, alpha;
    uint32_t colour;
} ScanlineDraw;

static struct {
    ScanlineDraw native[CTR_WAVER_ROWS];
    unsigned count, seen, calls, bad;
    bool different;
} *scanlineShadow;

static RValue WAVER_CODE scanlineRecord(VMContext* ctx, RValue* args, int32_t argCount) {
    (void) argCount;
    int32_t subimg = RValue_toInt32(args[1]);
    if (subimg < 0 && ctx->currentInstance != nullptr) subimg = (int32_t) ctx->currentInstance->imageIndex;
    ScanlineDraw draw = {
        { (float) RValue_toReal(args[3]), (float) RValue_toReal(args[5]), (float) RValue_toReal(args[6]), (float) RValue_toReal(args[7]) },
        RValue_toInt32(args[0]), subimg, (float) RValue_toReal(args[2]), (float) RValue_toReal(args[4]),
        (float) RValue_toReal(args[8]), (float) RValue_toReal(args[9]), (float) RValue_toReal(args[11]), RValue_toColour(args[10]),
    };
    unsigned at = scanlineShadow->seen++;
    if (at >= scanlineShadow->count || memcmp(&draw, &scanlineShadow->native[at], sizeof draw) != 0)
        scanlineShadow->different = true;
    Renderer* renderer = ctx->runner->renderer;
    if (renderer != nullptr)
        Renderer_drawSpritePartExt(renderer, draw.sprite, draw.subimg, draw.left, draw.row.top, draw.width, draw.row.height,
                                   draw.row.x, draw.row.y, draw.sx, draw.sy, 0, 0, 0, draw.colour, draw.alpha);
    return RValue_makeUndefined();
}

static GMLReal WAVER_CODE scanlineSize(const VMContext* ctx, const Instance* inst, bool height) {
    if ((uint32_t) inst->spriteIndex >= ctx->dataWin->sprt.count) return 0;
    const Sprite* sprite = &ctx->dataWin->sprt.sprites[inst->spriteIndex];
    return height ? (GMLReal) sprite->height * inst->imageYscale : (GMLReal) sprite->width * inst->imageXscale;
}

static RValue WAVER_CODE scanlineWaver(VMContext* ctx, RValue* args, int32_t argCount) {
    Renderer* renderer = ctx->runner->renderer;
    Instance* inst = ctx->currentInstance;
    RValue saved[VAR_COUNT];
    if (CtrWaver_mode == CTR_WAVER_CONTROL) goto script;
    if (inst == nullptr || inst->objectIndex == STRUCT_OBJECT_INDEX || argCount != 3) goto unsupported;
    for (unsigned k = 0; k < 3; ++k)
        if (!vmIsPlainNumber(args[k].type)) goto unsupported;
    for (unsigned k = 0; k < VAR_COUNT; ++k) {
        const RValue* slot = UtFlames_slot(inst, scanlineVar[k]);
        saved[k] = slot != nullptr ? *slot : RValue_makeUndefined();
        if (saved[k].ownsReference) goto unsupported;
    }
    if (saved[PHASE].type != RVALUE_REAL) goto unsupported;
    GMLReal height = scanlineSize(ctx, inst, true);
    // The bounded collector must be able to hold every row before any of the stores.
    if (!(height <= CTR_WAVER_ROWS)) {
        if (renderer != nullptr) CtrWaver_fallback(CTR_WAVER_CAPACITY, renderer);
        goto script;
    }
    const bool shadow = CtrWaver_mode == CTR_WAVER_SHADOW;
    CtrWaverRow* rows = nullptr;
    if (shadow) {
        if (scanlineShadow == nullptr) scanlineShadow = calloc(1, sizeof(*scanlineShadow));
        if (scanlineShadow == nullptr) {
            if (renderer != nullptr) CtrWaver_fallback(CTR_WAVER_MEMORY, renderer);
            goto script;
        }
        scanlineShadow->count = 0;
    } else if (renderer != nullptr) {
        rows = CtrWaver_collect(renderer);
        if (rows == nullptr) goto script;
    }
    for (unsigned k = PERIOD; k <= THICKNESS; ++k) {
        RValue value;
        vmWeakCopyInto(&value, &args[k - PERIOD]);
        *IntRValueHashMap_getOrInsertUndefinedFast(&inst->selfVars, scanlineVar[k]) = value;
    }
    RValue phase, one, row, bound, two;
    AOT_SET_INT(&one, 1, GML_TYPE_INT16);
    AOT_SET_INT(&two, 2, GML_TYPE_INT16);
    vmWeakCopyInto(&phase, &saved[PHASE]);
    vmArithNumbers(&phase, &one, VM_ARITH_ADD, GML_TYPE_VARIABLE);
    *UtFlames_slot(inst, scanlineVar[PHASE]) = phase;
    AOT_SET_INT(&row, 0, GML_TYPE_INT16);
    coerceIntStoreToRealInPlace(&row, GML_TYPE_INT32);
    *IntRValueHashMap_getOrInsertUndefinedFast(&inst->selfVars, scanlineVar[ROW]) = row;
    AOT_SET_REAL(&bound, height, GML_TYPE_VARIABLE);
    const RValue period = *UtFlames_slot(inst, scanlineVar[PERIOD]);
    const RValue amplitude = *UtFlames_slot(inst, scanlineVar[AMPLITUDE]);
    const RValue thickness = *UtFlames_slot(inst, scanlineVar[THICKNESS]);
    const int32_t sprite = inst->spriteIndex;
    const int32_t subimg = (int32_t) inst->imageIndex;
    float left = 0.0f;
    __asm__("" : "+m"(left));
    const float width = (float) scanlineSize(ctx, inst, false);
    const float alpha = (float) inst->imageAlpha;
    const uint32_t colour = 0xffffffu;
    unsigned count = 0;
    while (vmCmpNumbers(&row, &bound, CMP_LT) != 0) {
        vmArithNumbers(&phase, &one, VM_ARITH_ADD, GML_TYPE_VARIABLE);
        __asm__("" : "+m"(phase));
        RValue yy = row;
        vmArithNumbers(&yy, &two, VM_ARITH_MUL, GML_TYPE_VARIABLE);
        __asm__("" : "+m"(yy));
        RValue y;
        AOT_SET_REAL(&y, (GMLReal) inst->y, GML_TYPE_VARIABLE);
        vmArithNumbers(&y, &yy, VM_ARITH_ADD, GML_TYPE_VARIABLE);
        RValue offset = phase;
        vmDivNumbers(&offset, &period, false, GML_TYPE_VARIABLE, ctx->currentCodeName);
        __asm__("" : "+m"(offset));
        AOT_SET_REAL(&offset, aotMathSin(offset.real), GML_TYPE_VARIABLE);
        __asm__("" : "+m"(offset));
        vmArithNumbers(&offset, &amplitude, VM_ARITH_MUL, GML_TYPE_VARIABLE);
        __asm__("" : "+m"(offset));
        RValue x;
        AOT_SET_REAL(&x, (GMLReal) inst->x, GML_TYPE_VARIABLE);
        vmArithNumbers(&x, &offset, VM_ARITH_ADD, GML_TYPE_VARIABLE);
        RValue h;
        AOT_SET_REAL(&h, aotMathSin(phase.real), GML_TYPE_VARIABLE);
        __asm__("" : "+m"(h));
        vmArithNumbers(&h, &one, VM_ARITH_MUL, GML_TYPE_INT32);
        __asm__("" : "+m"(h));
        vmArithNumbers(&h, &thickness, VM_ARITH_MUL, GML_TYPE_VARIABLE);
        CtrWaverRow part = { (float) row.real, (float) h.real, (float) x.real, (float) y.real };
        if (shadow)
            scanlineShadow->native[scanlineShadow->count++] = (ScanlineDraw){ part, sprite, subimg, left, width, 2, 2, alpha, colour };
        else if (rows != nullptr && part.height > 0)
            rows[count++] = part;
        vmArithNumbers(&row, &one, VM_ARITH_ADD, GML_TYPE_VARIABLE);
        __asm__("" : "+m"(row));
    }
    if (!shadow) {
        if (renderer != nullptr && count != 0) CtrWaver_draw(renderer, sprite, subimg, left, width, 2, colour, alpha, count, rows);
        *UtFlames_slot(inst, scanlineVar[PHASE]) = phase;
        *UtFlames_slot(inst, scanlineVar[ROW]) = row;
        return aotx_scriptFallthroughReturnValue(ctx);
    }
    RValue want[VAR_COUNT] = { phase, period, amplitude, thickness, row };
    for (unsigned k = 0; k < VAR_COUNT; ++k) *UtFlames_slot(inst, scanlineVar[k]) = saved[k];
    scanlineShadow->seen = 0;
    scanlineShadow->different = false;
    BuiltinFunc original = ctx->funcCallCache[scanlineDrawFunc].builtin;
    ctx->funcCallCache[scanlineDrawFunc].builtin = scanlineRecord;
    RValue result = VM_callCodeIndex(ctx, scanlineCode, args, argCount);
    ctx->funcCallCache[scanlineDrawFunc].builtin = original;
    for (unsigned k = 0; k < VAR_COUNT; ++k) {
        const RValue* got = UtFlames_slot(inst, scanlineVar[k]);
        if (got == nullptr || got->type != want[k].type || got->gmlStackType != want[k].gmlStackType ||
            got->ownsReference != want[k].ownsReference ||
            (got->type == RVALUE_REAL ? memcmp(&got->real, &want[k].real, sizeof got->real) != 0 : got->int32 != want[k].int32))
            scanlineShadow->different = true;
    }
    ++scanlineShadow->calls;
    if (scanlineShadow->different || scanlineShadow->count != scanlineShadow->seen) {
        ++scanlineShadow->bad;
        logInfo("waverbatch: scanline shadow FAIL frame %d, rows %u/%u\n",
                (int) ctx->runner->frameCount, scanlineShadow->count, scanlineShadow->seen);
    }
    if (scanlineShadow->calls == 1 || scanlineShadow->calls % 64 == 0)
        logInfo("waverbatch: scanline shadow calls %u, mismatches %u\n", scanlineShadow->calls, scanlineShadow->bad);
    return result;

unsupported:
    if (renderer != nullptr) CtrWaver_fallback(CTR_WAVER_SCRIPT, renderer);
script:
    return VM_callCodeIndex(ctx, scanlineCode, args, argCount);
}

void WAVER_CODE CtrWaver_registerScanline(VMContext* ctx) {
    DataWin* dw = ctx->dataWin;
    // VM_create freezes the function cache before the renderer reads settings.ini.
    // Bind the digest match now and let scanlineWaver choose the arm at call time.
    if (dw->gen8.wadVersion != 16) return;
    scanlineDrawFunc = -1;
    for (uint32_t k = 0; k < dw->func.functionCount; ++k) {
        const char* name = dw->func.functions[k].name;
        if (name != nullptr && strcmp(name, "draw_sprite_part_ext") == 0) {
            scanlineDrawFunc = (int32_t) k;
            break;
        }
    }
    if (scanlineDrawFunc < 0) return;
    for (uint32_t k = 0; k < dw->scpt.count; ++k) {
        Script* script = &dw->scpt.scripts[k];
        if (script->name == nullptr || (uint32_t) script->codeId >= dw->code.count) continue;
        CodeEntry* code = &dw->code.entries[script->codeId];
        if (!code->present || code->offset != 0 || code->length != 364) continue;
        const uint8_t* bytes = DataWin_codeBytes(dw, code);
        if (bytes == nullptr || UtFlames_waverDigest(bytes, code->length) != 0x50E85C59u) continue;
        static const uint16_t offsets[VAR_COUNT] = { 0x34, 0x0c, 0x1c, 0x2c, 0x50 };
        for (unsigned v = 0; v < VAR_COUNT; ++v) {
            scanlineVar[v] = UtFlames_waverOperandVar(ctx, bytes, offsets[v]);
            if (scanlineVar[v] < 0) return;
        }
        if (VM_findBuiltin(ctx, script->name) != nullptr) return;
        scanlineCode = script->codeId;
        VM_registerBuiltin(ctx, script->name, scanlineWaver);
        logInfo("waverbatch: scanline native registered\n");
        return;
    }
}
#endif
