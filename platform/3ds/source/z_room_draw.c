// Room-bound AOT Draw entries. The builder supplies the code, operands,
// referenced definitions and targets in aot_draw_loop.inc.
#if defined(CTRPORT_DODGEFRONT) && defined(ENABLE_WAD16)
#include <citro3d.h>
#include <string.h>
#include "ctr_wrap_chain.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "vm.h"
#include "vm_builtins.h"
#include "vm_fastpath.h"

#define RD_BODY __attribute__((noinline,section(".text.roomdraw_body")))
#define RD_CHECK __attribute__((unused,noinline,section(".text.roomdraw_check")))
#define RD_MATH __attribute__((unused,noinline,section(".text.roomdraw_math")))
#define RD_META __attribute__((aligned(4),section(".rodata.roomdraw_meta")))
#define RD_LITERAL __attribute__((section(".rodata.roomdraw_literal")))
#define RD_ROUND_BARRIER(v) __asm__("" : "+m"(v))
#define RD_INLINE static inline __attribute__((always_inline))
#define RD_PIECE_CAPACITY 256
#define RD_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct { uint16_t code, func; uint32_t bytes; } RdEntry;
typedef struct { uint32_t code; RValue (*run)(VMContext*); } RdTarget;
extern uint32_t aotEpoch;
extern const uint32_t Smalltext_layout[3];
bool VM_aotBindFront(VMContext*, int32_t, RValue (*)(VMContext*));
RValue aotx_executeLoop(VMContext*);
RValue aotx_scriptFallthroughReturnValue(VMContext*);
void __real_CtrRenderer_prefetchRoom(Renderer*);

#if defined(CTRPORT_ROOM_DRAW_INPUT)
static RD_MATH GMLReal rdNumber(const RValue* arg) {
    return arg->type == RVALUE_INT32 ? (GMLReal)arg->int32 : arg->real;
}

RD_INLINE RValue rdInt(int32_t n) {
    return (RValue){.type=RVALUE_INT32, .gmlStackType=GML_TYPE_INT32, .int32=n};
}

static RD_MATH RValue rdReal(GMLReal n) {
    return (RValue){.type=RVALUE_REAL, .gmlStackType=GML_TYPE_DOUBLE, .real=n};
}

RD_INLINE RValue rdString(const char* s) {
    return (RValue){.type=RVALUE_STRING, .gmlStackType=GML_TYPE_STRING, .string=s};
}

static RD_MATH GMLReal rdQuery(VMContext* ctx, unsigned index, RValue operand) {
    BuiltinFunc fn = (BuiltinFunc)ctx->funcCallCache[index].builtin;
    return fn(ctx, &operand, 1).real;
}

static RD_CHECK bool rdSliceable(const char* text, unsigned delimiter) {
    const char* piece = text;
    for (const char* p = text; *p; p++) {
        if ((unsigned char)*p >= 128 || p - text >= (1 << 20)) return false;
        if ((unsigned char)*p == delimiter) {
            if (p - piece + 1 >= RD_PIECE_CAPACITY) return false;
            piece = p + 1;
        }
    }
    return true;
}

// Bit-level finite bound also works under -ffast-math.
static RD_MATH bool rdSmall(float x, unsigned exponent) {
    uint32_t bits;
    memcpy(&bits, &x, sizeof(bits));
    return ((bits >> 23) & 255) < 127 + exponent;
}

// Whole-line test for a zero-angle text draw with integral coordinates.
// Its caller proves the horizontal expression. Use the renderer's actual
// viewport and a conservative vertical extent including line breaks.
static RD_MATH bool rdOutside(Renderer* rd, const char* text, GMLReal y, GMLReal scaleY) {
    if (!rd || !rd->vtable->rectOutsideView || rd->drawHalign || rd->drawValign || !rd->dataWin ||
        (uint32_t)rd->drawFont >= rd->dataWin->font.count) return false;
    const Font* font = &rd->dataWin->font.fonts[rd->drawFont];
    const C3D_Mtx* projection = (const C3D_Mtx*)((const uint8_t*)rd + Smalltext_layout[0]);
    float fy = (float)y, sy = (float)scaleY * font->scaleY, ascender = -(float)font->ascenderOffset;
    if (font->isSpriteFont || !font->maxGlyphHeight || font->maxGlyphHeight > 1024 || !(projection->r[1].y < 0) ||
        !rdSmall(fy, 20) || fy != (float)(int32_t)fy || !rdSmall(sy, 8) || !rdSmall(ascender, 12)) return false;
    float lines = 3;
    for (; *text; text++) lines += (*text == '#' || *text == '\n' || *text == '\r') ? 1.0f : 0.0f;
    float height = (float)font->maxGlyphHeight;
    float a = fy + sy * (ascender - 2*height - 64), b = fy + sy * (ascender + lines*height + 64);
    return rd->vtable->rectOutsideView(rd, -1e6f, (b > a ? a : b) - 64, 1e6f, (b > a ? b : a) + 64);
}

#include "aot_draw_loop.inc"
#endif

#ifdef RD_GENERATED
static RD_CHECK uint64_t rdBytes(uint64_t h, const void* data, size_t length) {
    const uint8_t* p = data;
    while (length--) h = (h ^ *p++) * UINT64_C(0x100000001b3);
    return h;
}

static RD_CHECK bool rdName(uint64_t* hash, const char* name) {
    if (!name) return false;
    *hash = rdBytes(*hash, name, strlen(name) + 1);
    return true;
}

static RD_CHECK bool rdMatches(VMContext* ctx) {
    DataWin* dw = ctx->dataWin;
    if (dw->gen8.wadVersion != 16) return false;
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (size_t i = 0; i < RD_COUNT(rdEntries); i++) {
        const RdEntry* ref = &rdEntries[i];
        if (ref->code >= dw->code.count) return false;
        CodeEntry* code = &dw->code.entries[ref->code];
        if (code->offset || code->length != ref->bytes || !rdName(&h, code->name)) return false;
        const uint8_t* bytes = DataWin_codeBytes(dw, code);
        if (!bytes) return false;
        h = rdBytes(h, bytes, code->length);
    }
    for (size_t i = 0; i < RD_COUNT(rdVariables); i++) {
        if (rdVariables[i] >= dw->vari.variableCount) return false;
        const Variable* v = &dw->vari.variables[rdVariables[i]];
        h = rdBytes(h, &v->instanceType, sizeof(v->instanceType));
        h = rdBytes(h, &v->varID, sizeof(v->varID));
        if (!rdName(&h, v->name)) return false;
        if ((v->varID == VARIABLE_BUILTIN || v->instanceType == -6) &&
            v->builtinVarId != VMBuiltins_resolveBuiltinVarId(v->name)) return false;
    }
    for (size_t i = 0; i < RD_COUNT(rdStrings); i++) {
        if (rdStrings[i] >= dw->strg.count || !rdName(&h, dw->strg.strings[rdStrings[i]])) return false;
    }
    for (size_t i = 0; i < RD_COUNT(rdBuiltins); i++) {
        unsigned k = rdBuiltins[i];
        if (k >= dw->func.functionCount || k >= ctx->funcCallCacheCount) return false;
        const char* name = dw->func.functions[k].name;
        if (!rdName(&h, name) || !ctx->funcCallCache[k].builtin ||
            (BuiltinFunc)ctx->funcCallCache[k].builtin != VM_findBuiltin(ctx, name)) return false;
    }
    for (size_t i = 1; i < RD_COUNT(rdEntries); i++) {
        unsigned k = rdEntries[i].func;
        if (k >= dw->func.functionCount || k >= ctx->funcCallCacheCount || ctx->funcCallCache[k].builtin ||
            ctx->funcCallCache[k].scriptCodeIndex != rdEntries[i].code ||
            !rdName(&h, dw->func.functions[k].name)) return false;
    }
    return h == RD_DIGEST;
}

static uint32_t rdEpoch __attribute__((section(".bss.roomdraw_cache")));
static bool rdValid __attribute__((section(".bss.roomdraw_cache")));
static bool rdLogged __attribute__((section(".bss.roomdraw_cache")));
static const char rdLog[] RD_LITERAL = "AOT: room Draw bound %u entries\n";
#endif

__attribute__((noinline,section(".text.roomdraw_hook")))
void CTR_PREFETCHROOM_TEXTFRONT(Renderer* renderer) {
#ifdef RD_GENERATED
    VMContext* ctx = renderer && renderer->runner ? renderer->runner->vmContext : NULL;
    if (ctx && ctx->dataWin) {
        if (rdEpoch != aotEpoch) {
            rdEpoch = aotEpoch;
            rdValid = rdMatches(ctx);
            rdLogged = false;
        }
        if (rdValid) {
            unsigned bound = 0;
            for (size_t i = 0; i < RD_COUNT(rdTargets); i++)
                bound += VM_aotBindFront(ctx, rdTargets[i].code, rdTargets[i].run);
            if (bound == RD_COUNT(rdTargets) && !rdLogged) {
                rdLogged = true;
                logInfo(rdLog, bound);
            }
        }
    }
#endif
    CTR_PREFETCHROOM_AFTER_TEXTFRONT(renderer);
}

__attribute__((noinline,section(".text.roomdraw_end")))
void CTR_PREFETCHROOM_DODGEFRONT(Renderer* renderer) {
    __real_CtrRenderer_prefetchRoom(renderer);
}
#endif
