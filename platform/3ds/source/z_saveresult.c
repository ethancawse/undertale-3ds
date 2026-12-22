#include "z_saveresult.h"

#include "ctr_file_system.h"
#include "ctr_safe_save.h"
#include "ctr_savepage.h"
#include "gml_array.h"
#include "instance.h"
#include "runner.h"
#include "stb_ds.h"
#include "string_compat.h"

// One game-thread view of a manual SAVE. The worker only owns the receipt identified by generation.
static struct {
    VMContext* vm;
    FileSystem* endpoint;
    const CallFrame* root;
    uint32_t owner;
    uint32_t generation;
} attempt;
static struct {
    const VMContext* vm;
    const uint8_t* bytes;
} drawBinding;
static const VMContext* neutralDraw;

enum { DRAW_OWNER = 1531, NAMING = 55, PROCESS = 61, TEXT_CLOSE = 190, INI_CLOSE = 202 };
enum { PRIMARY = 1, CONTINUATION = 2, SUMMARY = 4 };

// Steam and GOG share these WAD16 entry bodies and AOT reference identities. The digests check the
// resident patched code and the recorded VARI (varID, instanceType, name) and FUNC (name) references.
// Never load CODE to test a site. The reference indices are in the stock AOT metadata order.
static const uint16_t drawVars[] = {
    15, 18, 20, 24, 25, 32, 35, 42, 50, 51, 55, 57, 61, 84, 121, 240, 246, 255, 307, 308, 309, 310,
    312, 315, 357, 359, 360, 361, 365, 367, 375, 376, 378, 379, 380, 403, 466, 575, 604, 605, 1025, 1215,
    9296, 9297, 9298, 9299, 9300, 9301, 9302, 9303, 9304, 9305, 9306, 9307, 9308, 9309, 9310, 9311,
    9312, 9313, 9314, 9315, 9316, 9317, 9318, 9319, 9320, 9321, 9322, 9323, 9324, 9325, 9326, 9327,
    9328, 9329, 9330, 9331, 9332, 9333, 9334, 9335,
};
static const uint16_t drawFuncs[] = {
    0, 1, 2, 4, 5, 7, 8, 10, 19, 26, 62, 65, 76, 85, 92, 98, 99, 100, 101, 102, 103, 106, 107,
    108, 109, 153, 218, 372, 373, 374,
};
static const uint16_t saveVars[] = {23, 61, 240, 255, 367, 371, 384, 386};
static const uint16_t saveFuncs[] = {0, 8, 9, 10, 11, 120};
static const uint16_t processVars[] = {
    15, 18, 20, 35, 45, 55, 61, 77, 165, 240, 255, 357, 359, 360, 361, 367, 368, 369, 370, 371, 372,
    373, 374, 375, 376, 377, 378, 379, 380,
};
static const uint16_t processFuncs[] = {2, 115, 116, 117, 118, 119};
static const uint16_t textVars[] = {8, 329, 802, 805};
static const uint16_t textFuncs[] = {38, 162, 165, 166};
static const uint16_t iniVars[] = {329, 802, 811, 845};
static const uint16_t iniFuncs[] = {163, 165, 177};

typedef struct {
    int32_t codeId;
    uint32_t size;
    const char* name;
    const uint16_t *vars, *funcs;
    unsigned varCount, funcCount;
    uint64_t codeHash, varHash, funcHash;
} SaveCode;

#define SAVE_CODE(id, span, label, refs, code, vars, funcs) \
    { (id), (span), (label), refs##Vars, refs##Funcs, \
      sizeof(refs##Vars) / sizeof(*refs##Vars), sizeof(refs##Funcs) / sizeof(*refs##Funcs), \
      UINT64_C(code), UINT64_C(vars), UINT64_C(funcs) }
static const SaveCode drawCode = SAVE_CODE(SAVE_RESULT_DRAW, 0x37d8, "gml_Object_obj_overworldcontroller_Draw_0",
    draw, 0xb01ba9e2627a2ed0, 0x2ef1ba26c45dc9d7, 0xe430679e395c3414);
static const SaveCode rootCode = SAVE_CODE(SAVE_RESULT_SCRIPT, 0x164, "gml_Script_scr_save",
    save, 0x804701b5398d2f2e, 0x3475b0a35230f32e, 0x1e294209da6d28ba);
static const SaveCode processCode = SAVE_CODE(PROCESS, 0x580, "gml_Script_scr_saveprocess",
    process, 0x60ba77ba13a318e8, 0x0036880439ea34e5, 0x6c4c98435ae7a8c9);
static const SaveCode textCode = SAVE_CODE(TEXT_CLOSE, 0xc0, "gml_Script_ossafe_file_text_close",
    text, 0x25eaa589b3021afc, 0x99d2266dc49ca14e, 0x750166b78f155004);
static const SaveCode iniCode = SAVE_CODE(INI_CLOSE, 0x74, "gml_Script_ossafe_ini_close",
    ini, 0x6379ff67208c440e, 0x8c5b06b7a210c773, 0x5c53bebbf1558e80);
#undef SAVE_CODE

#define FNV_OFFSET UINT64_C(0xcbf29ce484222325)
static uint64_t hashByte(uint64_t h, uint8_t b) {
    return (h ^ b) * UINT64_C(0x100000001b3);
}

static uint64_t hashWord(uint64_t h, uint32_t n) {
    for (unsigned i = 0; i < 4; i++, n >>= 8) h = hashByte(h, (uint8_t) n);
    return h;
}

static uint64_t hashName(uint64_t h, const char* name) {
    const uint8_t* p = (const uint8_t*) name;
    do {
        h = hashByte(h, *p);
    } while (*p++ != 0);
    return h;
}

static bool matches(const DataWin* dw, const SaveCode* pin, const uint8_t* live, uint32_t size) {
    if (live == nullptr || size != pin->size || (uint32_t) pin->codeId >= dw->code.count) return false;
    const CodeEntry* e = &dw->code.entries[pin->codeId];
    if (!e->present || e->offset != 0 || e->length != size || e->bytecode != live ||
        e->name == nullptr || strcmp(e->name, pin->name) != 0) return false;
    uint64_t hash = FNV_OFFSET;
    for (uint32_t i = 0; i < size; i++) hash = hashByte(hash, live[i]);
    if (hash != pin->codeHash) return false;
    hash = FNV_OFFSET;
    for (unsigned i = 0; i < pin->varCount; i++) {
        const unsigned idx = pin->vars[i];
        if (idx >= dw->vari.variableCount) return false;
        const Variable* v = &dw->vari.variables[idx];
        if (v->name == nullptr) return false;
        hash = hashName(hashWord(hashWord(hash, (uint32_t) v->varID), (uint32_t) v->instanceType), v->name);
    }
    if (hash != pin->varHash) return false;
    hash = FNV_OFFSET;
    for (unsigned i = 0; i < pin->funcCount; i++) {
        const unsigned idx = pin->funcs[i];
        if (idx >= dw->func.functionCount || dw->func.functions[idx].name == nullptr) return false;
        hash = hashName(hash, dw->func.functions[idx].name);
    }
    return hash == pin->funcHash;
}

static bool drawOwner(const VMContext* ctx) {
    return ctx->dataWin->gen8.wadVersion == 16 && ctx->runner != nullptr &&
        ctx->runner->dataWin == ctx->dataWin && ctx->runner->vmContext == ctx && ctx->currentInstance != nullptr &&
        ctx->currentEventType == EVENT_DRAW && ctx->currentEventSubtype == 0 &&
        ctx->currentEventObjectIndex == DRAW_OWNER && ctx->currentInstance->objectIndex == DRAW_OWNER;
}

static bool drawSource(const VMContext* ctx, const uint8_t* live, uint32_t end) {
    // Stock CODE and its binding do not change during the room's native Draws. Do not hash the
    // entire event again at every Result; a different live span or runner needs its own match.
    if (drawBinding.vm == ctx && drawBinding.bytes == live && end == drawCode.size) return true;
    const Runner* r = ctx->runner;
    const int32_t slot = EventSlotMap_lookup(&r->eventSlotMap, EVENT_DRAW, 0);
    int32_t owner = -1;
    if (ResolvedEventTable_lookup(&r->eventTable, DRAW_OWNER, slot, &owner) != SAVE_RESULT_DRAW ||
        owner != DRAW_OWNER || !matches(ctx->dataWin, &drawCode, live, end)) return false;
    drawBinding.vm = ctx;
    drawBinding.bytes = live;
    return true;
}

static bool owns(const VMContext* ctx) {
    return attempt.vm == ctx && ctx->currentInstance != nullptr && attempt.owner == ctx->currentInstance->instanceId;
}

static void abandon(void) {
    if (attempt.generation != 0) CtrSavereceipt_abandon(attempt.generation);
    attempt.vm = nullptr;
    attempt.endpoint = nullptr;
    attempt.root = nullptr;
    attempt.generation = 0;
}

void CtrSaveresult_close(const VMContext* ctx) {
    if (!drawOwner(ctx)) return;
    // Result A, RETURN A and B each close the prompt in its own Draw, after that Draw's labels.
    CtrSavePage_close();
    if (owns(ctx)) abandon();
}

void CtrSaveresult_forget(const Runner* runner) {
    CtrSavePage_close();
    if (attempt.vm != nullptr && attempt.vm->runner == runner) abandon();
    if (drawBinding.vm != nullptr && drawBinding.vm->runner == runner) drawBinding.vm = nullptr;
    if (neutralDraw != nullptr && neutralDraw->runner == runner) neutralDraw = nullptr;
}

void CtrSaveresult_begin(VMContext* ctx, const CallFrame* root) {
    if (!drawOwner(ctx)) return;
    // Every native confirmation supersedes the prior view, including when this attempt is unprovable.
    abandon();
    const DataWin* dw = ctx->dataWin;
    if (dw->scpt.count <= SAVE_RESULT_SCRIPT || !dw->scpt.scripts[SAVE_RESULT_SCRIPT].present ||
        dw->scpt.scripts[SAVE_RESULT_SCRIPT].codeId != SAVE_RESULT_SCRIPT ||
        !drawSource(ctx, root->savedBytecodeBase, root->savedCodeEnd) ||
        !matches(dw, &rootCode, ctx->bytecodeBase, ctx->codeEnd)) return;
    FileSystem* endpoint = ctx->runner->fileSystem;
    const uint32_t generation = CtrSavereceipt_begin(endpoint);
    if (generation == 0) return;
    attempt.vm = ctx;
    attempt.endpoint = endpoint;
    attempt.root = root;
    attempt.owner = ctx->currentInstance->instanceId;
    attempt.generation = generation;
}

void CtrSaveresult_seal(VMContext* ctx, const CallFrame* root) {
    if (attempt.vm != ctx || attempt.root != root) return;
    attempt.root = nullptr;
    CtrSavereceipt_seal(attempt.generation);
}

static unsigned closeRole(VMContext* ctx, FileSystem* endpoint) {
    if (attempt.root == nullptr || !owns(ctx) || endpoint != attempt.endpoint ||
        ctx->runner->fileSystem != endpoint || !drawOwner(ctx)) return 0;
    const DataWin* dw = ctx->dataWin;
    const CallFrame* leaf = ctx->callStack;
    if (ctx->currentCodeIndex == TEXT_CLOSE && ctx->ip == 0x24 && leaf != nullptr &&
        leaf->savedCurrentCodeIndex == PROCESS && leaf->savedIP == 0x57c) {
        const CallFrame* fromSave = leaf->parent;
        if (fromSave == nullptr || fromSave->parent != attempt.root ||
            fromSave->savedCurrentCodeIndex != SAVE_RESULT_SCRIPT ||
            (fromSave->savedIP != 0x10 && fromSave->savedIP != 0x40) ||
            !matches(dw, &processCode, leaf->savedBytecodeBase, leaf->savedCodeEnd) ||
            !matches(dw, &textCode, ctx->bytecodeBase, ctx->codeEnd)) return 0;
        return fromSave->savedIP == 0x10 ? PRIMARY : CONTINUATION;
    }
    if (ctx->currentCodeIndex == INI_CLOSE && ctx->ip == 0x1c && leaf != nullptr &&
        leaf->parent == attempt.root && leaf->savedCurrentCodeIndex == SAVE_RESULT_SCRIPT && leaf->savedIP == 0x154 &&
        matches(dw, &iniCode, ctx->bytecodeBase, ctx->codeEnd)) return SUMMARY;
    return 0;
}

void CtrSaveresult_write(VMContext* ctx, FileSystem* endpoint, const char* path, const char* text) {
    const unsigned role = closeRole(ctx, endpoint);
    const uint32_t generation = attempt.generation;
    // The naming screen's script writes undertale.ini only as it begins a run: a first game, a Reset and a True Reset
    // all pass there, just before the first room. That run's first file0 SAVE must not leave the old run as its backup.
    if (ctx->dataWin->gen8.wadVersion == 16 && ctx->currentCodeIndex == INI_CLOSE && ctx->callStack != nullptr &&
        ctx->callStack->savedCurrentCodeIndex == NAMING) __atomic_store_n(&CtrSafeSave_newRun, true, __ATOMIC_RELEASE);
    if (role != 0) CtrSavereceipt_role(generation, role);
    endpoint->vtable->writeFileText(endpoint, path, text);
    if (role != 0) CtrSavereceipt_role(generation, 0);
}

bool CtrSaveresult_neutral(VMContext* ctx) {
    // Called only at the native yellow setter before any of the four headers. In particular the
    // Japanese centered Room script inherits this color; the label must use the same decision.
    neutralDraw = nullptr;
    if (!drawOwner(ctx) || !drawSource(ctx, ctx->bytecodeBase, ctx->codeEnd)) return false;
    if (owns(ctx) && attempt.endpoint == ctx->runner->fileSystem && CtrSavereceipt_succeeded(attempt.generation)) return false;
    neutralDraw = ctx;
    return true;
}

bool CtrSaveresult_hideLabel(VMContext* ctx) {
    if (neutralDraw != ctx) return false;
    neutralDraw = nullptr;
    return true;
}

int CtrSaveresult_label(const VMContext* ctx) {
    if (ctx->currentCodeIndex != SAVE_RESULT_DRAW || !drawOwner(ctx) || !drawSource(ctx, ctx->bytecodeBase, ctx->codeEnd))
        return 0;
    return ctx->ip == SAVE_PAGE_SAVE ? 1 : ctx->ip == SAVE_PAGE_RETURN ? 2 : ctx->ip == SAVE_RESULT_TEXT ? 3 : 0;
}

// A global's value as an integer, element `index` of an array when index >= 0 (the touch reader's way); else INT32_MIN.
static int32_t globalInt(VMContext* ctx, const char* name, int32_t index) {
    ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) name);
    if (slot < 0) return INT32_MIN;
    RValue* v = IntRValueHashMap_findSlot(&ctx->globalScopeInstance->selfVars, ctx->varNameMap[slot].value);
    if (v != nullptr && index >= 0) v = v->type == RVALUE_ARRAY && v->array != nullptr ? GMLArray_slot(v->array, index) : nullptr;
    if (v == nullptr) return INT32_MIN;
    if (v->type == RVALUE_INT32 || v->type == RVALUE_BOOL) return v->int32;
    if (v->type == RVALUE_REAL && v->real > INT32_MIN && v->real <= INT32_MAX && (double) (int32_t) v->real == v->real)
        return (int32_t) v->real;
    return INT32_MIN;
}

extern bool CtrScreens_onBottom;

bool CtrSavePage_adopted(Runner* runner, CtrSavePage* out) {
    int32_t object;
    uint32_t owner, key;
    float roomX0, roomY0;
    uint32_t epoch = runner != nullptr && out != nullptr ? CtrLift_peek(&object, &owner, &key, &roomX0, &roomY0) : 0;
    VMContext* ctx = epoch != 0 ? runner->vmContext : nullptr;
    if (ctx == nullptr || !(key & SAVE_PAGE_KEY) || object != DRAW_OWNER || ctx->runner != runner ||
        runner->dataWin == nullptr || ctx->dataWin != runner->dataWin || runner->dataWin->gen8.wadVersion != 16 ||
        ctx->globalScopeInstance == nullptr || runner->instancesByObject == nullptr ||
        (uint32_t) object >= runner->dataWin->objt.count) return false;
    // The page's owner, still the one live controller, and still drawing.
    Instance** list = runner->instancesByObject[object];
    Instance* live = nullptr;
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        if (list[i]->destroyed) continue;
        if (live != nullptr) return false;
        live = list[i];
    }
    if (live == nullptr || live->instanceId != owner || !live->active || !live->visible) return false;
    // The prompt still open in the adopted phase: Choices with either cursor, the Result with 2.
    bool result = (key & SAVE_PAGE_RESULT) != 0;
    int32_t cursor = globalInt(ctx, "menucoord", 4);
    if (globalInt(ctx, "interact", -1) != 5 || globalInt(ctx, "menuno", -1) != 4 ||
        (result ? cursor != 2 : cursor != 0 && cursor != 1)) return false;
    ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) "language");
    RValue* language = slot < 0 ? nullptr
        : IntRValueHashMap_findSlot(&ctx->globalScopeInstance->selfVars, ctx->varNameMap[slot].value);
    if (language == nullptr || language->type != RVALUE_STRING || language->string == nullptr) return false;
    bool ja = strcmp(language->string, "ja") == 0;
    // The same route and the same view 0 the labels were drawn in.
    int ox = SAVE_PAGE_OX(key), oy = SAVE_PAGE_OY(key);
    GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    if (ja != ((key & SAVE_PAGE_JA) != 0) || ((key & SAVE_PAGE_OTHER) != 0) == CtrScreens_onBottom ||
        camera == nullptr || camera->viewWidth != 320.0f || camera->viewHeight != 240.0f || camera->viewAngle != 0.0f ||
        camera->viewX != roomX0 + (float) ox || camera->viewY != roomY0 + (float) oy) return false;
    *out = (CtrSavePage) {
        .owner = owner,
        .actionToken = epoch,
        .phase = result ? CTR_SAVEPAGE_RESULT : CTR_SAVEPAGE_CHOICES,
        .japanese = ja,
        .cursor = (int8_t) cursor,
        .view = {roomX0, roomY0, 1.0f},
        .clipX0 = (int16_t) (ox > 0 ? ox : 0),
        .clipY0 = (int16_t) (oy > 0 ? oy : 0),
        .clipX1 = (int16_t) (ox + 320 < 320 ? ox + 320 : 320),
        .clipY1 = (int16_t) (oy + 240 < 240 ? oy + 240 : 240),
    };
    return true;
}
