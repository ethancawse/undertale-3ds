// Engine operations for builder-generated, room-bound array traversals.
#if defined(CTRPORT_DODGEFRONT) && defined(CTRPORT_WRITERFRONT) && defined(ENABLE_WAD16)
#include <string.h>
#include "ctr_wrap_chain.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "vm_builtins.h"
#include "vm_fastpath.h"

#define AM_CODE __attribute__((noinline,section(".text.roommap_body")))
#define AM_CHECK __attribute__((noinline,section(".text.roommap_defs")))
#define AM_META __attribute__((aligned(4),section(".rodata.roommap_meta")))
#define AM_CACHE __attribute__((section(".bss.roommap_cache")))
#define AM_COUNT(a) (sizeof(a) / sizeof((a)[0]))

typedef struct { uint32_t index, size; } AmCode;
typedef struct { uint32_t func, code; } AmCall;
typedef struct { uint32_t code; RValue (*run)(VMContext*); } AmTarget;
typedef struct {
    unsigned count;
    char** texts;
    char* key;
    RValue* input;
    RValue* output;
} AmBatch;

bool VM_aotBindFront(VMContext*, int32_t, RValue (*)(VMContext*));
RValue aotx_executeLoop(VMContext*);
RValue aotx_scriptFallthroughReturnValue(VMContext*);
extern uint32_t aotEpoch;
void aotFreeCopy(const RValue*);

#ifdef CTRPORT_ROOM_MAP_INPUT
#define AM_DECLARE_ONLY
#include "aot_array_map.inc"
#undef AM_DECLARE_ONLY
#endif

#ifdef AM_GENERATED
bool CtrStringNumber_matches(BuiltinFunc cached, BuiltinFunc registered);
static bool amReady(VMContext*);

static AM_CODE int amEquals(VMContext* ctx, int id, int literal) {
    RValue* field = vmScopeVarSlot(ctx, INSTANCE_GLOBAL, id);
    RValue value = {.type=RVALUE_INT32, .int32=literal};
    return field ? vmCmpNumbers(field, &value, CMP_EQ) : -1;
}

static bool amInstance(VMContext* ctx) {
    Instance* self = ctx->currentInstance;
    return self && self != ctx->globalScopeInstance && self->objectIndex != STRUCT_OBJECT_INDEX;
}

// Postponing a store can postpone destruction of a referenced object.
// Only old scalars and strings can be released in the batched write phase.
static bool amReplaceable(const RValue* slot) {
    return !slot || !slot->ownsReference || slot->type == RVALUE_STRING;
}

static AM_CODE bool amField(VMContext* ctx, int id) {
    return amReplaceable(vmScopeVarSlot(ctx, INSTANCE_SELF, id));
}

static AM_CODE GMLArray* amRow(RValue* var, unsigned count) {
    if (!var || var->type != RVALUE_ARRAY) return NULL;
    GMLArray* a = var->array;
    return a && a->type == GML_LEGACY_ARRAY && a->legacy.rowCount &&
           a->legacy.rows[0].length >= (int)count ? a : NULL;
}

static AM_CODE bool amArrays(VMContext* ctx, AmBatch* b, int src, int dst) {
    RValue* slot = vmScopeVarSlot(ctx, INSTANCE_GLOBAL, dst);
    GMLArray* output = amRow(slot, b->count);
    GMLArray* input = amRow(vmScopeVarSlot(ctx, INSTANCE_GLOBAL, src), b->count);
    if (!input || !output || input == output || (output->refCount > 1 && output->owner != slot)) return false;
    b->input = input->legacy.rows[0].data;
    b->output = slot;
    return true;
}

static inline RValue amWeak(const RValue* v) {
    RValue copy;
    vmWeakCopyInto(&copy, v);
    return copy;
}

static bool amInteger(const RValue* v, int32_t* number) {
    if (v->type == RVALUE_INT32) {
        *number = v->int32;
    } else if (v->type == RVALUE_REAL) {
        // A bit-level finite test is valid even with -ffast-math.
        uint32_t bits;
        float narrow = (float)v->real;
        memcpy(&bits, &narrow, sizeof(bits));
        if ((bits & 0x7f800000u) == 0x7f800000u ||
            v->real < (GMLReal)-2147483648.0 || v->real >= (GMLReal)2147483648.0) return false;
        *number = (int32_t)v->real;
        if ((GMLReal)*number != v->real) return false;
    } else {
        return false;
    }
    return true;
}

// The builder reserves 12 bytes after the longest prefix. Writing from
// the end lets the lookup consume the digits without a second copy.
static AM_CODE char* amKey(char* end, const char* prefix, size_t length, int32_t number) {
    uint32_t magnitude = number < 0 ? 0u - (uint32_t)number : (uint32_t)number;
    *end = 0;
    do {
        uint32_t next = magnitude / 10u;
        *--end = (char)('0' + magnitude - 10u * next);
        magnitude = next;
    } while (magnitude);
    if (number < 0) *--end = '-';
    return memcpy(end - length, prefix, length);
}

static AM_CODE bool amLookup(VMContext* ctx, AmBatch* b, unsigned prefix, int mapId, int langId,
                             unsigned excluded, unsigned find, unsigned first, unsigned second) {
    RValue* lang = vmScopeVarSlot(ctx, INSTANCE_GLOBAL, langId);
    RValue* map = vmScopeVarSlot(ctx, INSTANCE_GLOBAL, mapId);
    const char* const* strings = ctx->dataWin->strg.strings;
    if (!map || !vmIsPlainNumber(map->type) || !lang || lang->type != RVALUE_STRING || !lang->string ||
        !strcmp(lang->string, strings[excluded])) return false;
    const char* start = strings[prefix];
    size_t n = strlen(start);
    RValue args[2] = {amWeak(map), {.type=RVALUE_STRING, .gmlStackType=GML_TYPE_VARIABLE}};
    BuiltinFunc lookup = (BuiltinFunc)ctx->funcCallCache[find].builtin;
    const RValue* cells = b->output->array->legacy.rows[0].data;
    int32_t last = 0;
    unsigned i = 0;
    for (; i < b->count; i++) {
        int32_t number;
        if (!amReplaceable(&cells[i]) || !amInteger(&b->input[i], &number)) break;
        // No stores or script calls occur during this gather. An equal key in
        // the same map and prefix needs its own string, but only one lookup.
        if (i && number == last) {
            b->texts[i] = strdup(b->texts[i-1]);
            if (!b->texts[i]) break;
            continue;
        }
        last = number;
        args[1].string = amKey(b->key + n + 11, start, n, number);
        RValue result = lookup(ctx, args, 2);
        if (result.type != RVALUE_STRING || !result.ownsReference || !result.string) {
            aotFreeCopy(&result);
            break;
        }
        const unsigned char* p = (const unsigned char*)result.string;
        while (*p && !(p[0] == first && p[1] == second)) p++;
        if (*p) {
            aotFreeCopy(&result);
            break;
        }
        b->texts[i] = (char*)result.string;
    }
    if (i == b->count) return true;
    while (i) free(b->texts[--i]);
    return false;
}

static AM_CODE void amPublish(AmBatch* b, uint8_t stackType) {
    GMLArray* array = b->output->array;
    if (!array->owner) array->owner = b->output;
    RValue* cells = array->legacy.rows[0].data;
    for (unsigned i = 0; i < b->count; ++i) {
        // amReplaceable proved that every owning cell is a string.
        if (cells[i].ownsReference) free((void*)cells[i].string);
        RValue result = RValue_makeOwnedString(b->texts[i]);
        result.gmlStackType = stackType;
        cells[i] = result;
    }
}

static AM_CODE void amStore(VMContext* ctx, int id, RValue v) {
    RValue* to = vmScopeVarWriteSlot(ctx, INSTANCE_SELF, id);
    if (to) {
        aotFreeCopy(to);
        *to = v;
    }
}

#include "aot_array_map.inc"
#endif

#ifdef AM_GENERATED
static uint32_t amEpoch AM_CACHE;
static int8_t amValid AM_CACHE;
static bool amLogged AM_CACHE;
static const char amLog[] __attribute__((section(".rodata.roommap_log"))) =
    "AOT: room array bound %u entries\n";

static AM_CHECK uint64_t amHash(uint64_t h, const void* data, size_t n) {
    const uint8_t* p = data;
    while (n--) h = (h ^ *p++) * UINT64_C(0x100000001b3);
    return h;
}
static AM_CODE bool amName(uint64_t* h, const char* s) {
    if (!s) return false;
    *h = amHash(*h, s, strlen(s)+1);
    return true;
}

static AM_CHECK int amDefinitions(VMContext* ctx, uint64_t h) {
    DataWin* dw = ctx->dataWin;
    for (unsigned i = 0; i < AM_COUNT(amVars); i++) {
        if (amVars[i] >= dw->vari.variableCount) return -1;
        const Variable* v = &dw->vari.variables[amVars[i]];
        h = amHash(h, &v->instanceType, sizeof(v->instanceType));
        h = amHash(h, &v->varID, sizeof(v->varID));
        if (!amName(&h, v->name)) return -1;
        if ((v->varID == VARIABLE_BUILTIN || v->instanceType == INSTANCE_BUILTIN) &&
            v->builtinVarId != VMBuiltins_resolveBuiltinVarId(v->name)) return -1;
    }
    for (unsigned i = 0; i < AM_COUNT(amLiterals); i++) {
        unsigned k = amLiterals[i];
        if (k >= dw->strg.count || !amName(&h, dw->strg.strings[k])) return -1;
    }
    for (unsigned i = 0; i < AM_COUNT(amBuiltins); i++) {
        unsigned k = amBuiltins[i];
        if (k >= dw->func.functionCount || k >= ctx->funcCallCacheCount ||
            !amName(&h, dw->func.functions[k].name) ||
            !CtrStringNumber_matches((BuiltinFunc)ctx->funcCallCache[k].builtin,
                                     VM_findBuiltin(ctx, dw->func.functions[k].name))) return -1;
    }
    for (unsigned i = 0; i < AM_COUNT(amCalls); i++) {
        unsigned k = amCalls[i].func;
        if (k >= dw->func.functionCount || k >= ctx->funcCallCacheCount || ctx->funcCallCache[k].builtin ||
            ctx->funcCallCache[k].scriptCodeIndex != (int)amCalls[i].code ||
            !amName(&h, dw->func.functions[k].name)) return -1;
    }
    return h == AM_DIGEST ? 1 : -1;
}

// Zero means retry once the interpreter has brought the referenced code into memory.
static AM_CODE int amValidate(VMContext* ctx) {
    DataWin* dw = ctx->dataWin;
    if (dw->gen8.wadVersion != 16) return -1;
    uint64_t h = UINT64_C(0xcbf29ce484222325);
    for (unsigned i = 0; i < AM_COUNT(amCodes); i++) {
        if (amCodes[i].index >= dw->code.count) return -1;
        CodeEntry* e = &dw->code.entries[amCodes[i].index];
        if (e->offset || e->length != amCodes[i].size) return -1;
        if (!e->bytecode) return 0;
    }
    for (unsigned i = 0; i < AM_COUNT(amCodes); i++) {
        CodeEntry* e = &dw->code.entries[amCodes[i].index];
        if (!amName(&h, e->name)) return -1;
        h = amHash(h, e->bytecode, e->length);
    }
    return amDefinitions(ctx, h);
}

static AM_CODE bool amReady(VMContext* ctx) {
    if (!amValid) amValid = amValidate(ctx);
    return amValid > 0;
}
#endif

__attribute__((noinline,section(".text.roommap_hook")))
void CTR_PREFETCHROOM_ITEMFRONT(Renderer* renderer) {
#ifdef AM_GENERATED
    VMContext* ctx = renderer && renderer->runner ? renderer->runner->vmContext : NULL;
    if (ctx && ctx->dataWin) {
        if (amEpoch != aotEpoch) {
            amEpoch = aotEpoch;
            amValid = 0;
            amLogged = false;
        }
        unsigned bound = 0;
        for (unsigned i = 0; i < AM_COUNT(amTargets); i++)
            bound += VM_aotBindFront(ctx, amTargets[i].code, amTargets[i].run);
        if (bound == AM_COUNT(amTargets) && !amLogged) {
            logInfo(amLog, bound);
            amLogged = true;
        }
    }
#endif
    CTR_PREFETCHROOM_AFTER_ITEMFRONT(renderer);
}
#endif
