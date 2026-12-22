// HANDPORT: hand-written game logic
// g95burst (UNDERTALE Old only; CMakeLists.txt): the G95 fight's repeated bullet births, kept beside the
// interpreter's own frames.
//
// Why: on the Old 3DS the fight's body Draw event (code entry 2097, 31,812 B of bytecode) runs three counted loops
// whose bodies each call script 165 twice, which calls instance_create, whose Create event (code entry 2025) stores
// seven constants. Every operation goes through the interpreter's dispatch loop, and the Draw's instruction-fetch
// stalls held frames at the loop's peaks (Old 2DS PMU: held frames 6 stock vs 4 with this path). Structural
// answer: run the certified straight-line spans next to the actual birth and its changed-only
// scalar stores, so the dispatch loop stays off this path; everything else stays the interpreter's.
//
// What, per VM allocation (one lease, never per draw, call or process):
//   bind (an eligible 2097 Draw with no generated front): certify the original live bytes after both callees
//     become resident through ordinary loading. Then tag the three PUSHI opcodes and bind 165 and 2025 to
//     g95Script and g95Create. Reset and a competing front release the lease in place.
//   g95Mid (executeLoop's 0x85 case): the loop body as two straight-line halves, with the genuine sin and script
//     CALLs through handleCall at their own addresses, both stores on the new instance, the counter increment and
//     the local backedge. Any check that fails returns the first unconsumed byte; the interpreter continues there.
//   g95Script and g95Create (the bound fronts): the two bodies as the interpreter runs them, with the birth itself
//     (createAndInitInstance's linked Old targets, then the real Create event) and the numeric stores written only
//     when they change. A decline before the first effect runs the interpreter from the start; later, from the first
//     unconsumed byte.
// Certified inputs: the startup-verified Windows data (z_cacheupgrade.c), the counts, names and operands (g95Inputs),
// the live 2097 allocation (g95Owner), SHA-256 of 2097 and of 165, 2025 and their facts (ctr_data_version.c),
// unedited play tables, no actor floor, close branch, M0B trace or recorder. Original's state, pictures and RNG are
// the interpreter's: the same values in the same order (Original runs this path as Split does).
#if !defined(CTRPORT_TARGET_O3DS) || defined(CTRPORT_TARGET_N3DS) || !defined(ENABLE_WAD16) || \
    !defined(CTRPORT_FLIGHT_PLAY) || !defined(CTRPORT_M0B) || !VM_HAS_AOT || defined(CTRPORT_AOT_MODULES) || \
    defined(CTRPORT_AOT_STRESS) || defined(CTRPORT_ROOMPLAN_RECORDER) || defined(ENABLE_M0REC) || \
    defined(CTRPORT_M0REC) || defined(ENABLE_VM_TRACING) || defined(ENABLE_VM_OPCODE_PROFILER) || \
    defined(ENABLE_VM_GML_PROFILER) || defined(PLATFORM_PS2)
#error g95burst needs UNDERTALE Old with the AOT single table, play and M0B, and no recorder, tracing or profiler
#endif
#include "ctr_data_version.h"
#define G95_COLD __attribute__((noinline, optimize("Os"), section(".text.late.g95burst")))
#define G95_HOT __attribute__((noinline, optimize("O2"), section(".text.late.g95burst")))
// The two bodies with real arithmetic: IEEE as the interpreter computes it, no contraction.
#define G95_IEEE __attribute__((noinline, optimize("no-fast-math", "fp-contract=off"), section(".text.late.g95burst")))
#define G95_CONST __attribute__((section(".rodata.late.g95burst")))
#define G95_LOCAL __attribute__((section(".text.late.g95burst"))) // a helper's out-of-line copy, if GCC makes one
// The interpreter's small inline helpers, always inlined into these differently optimized bodies: GCC cannot inline
// a plain inline function across an optimize attribute, and the out-of-line copy it would emit instead changes how
// the rest of vm.c inlines it (base code would call the copy).
static inline __attribute__((always_inline, flatten)) RValue g95Real(GMLReal v) {
    return RValue_makeReal(v);
}
static inline __attribute__((always_inline, flatten)) void g95Coerce(RValue* v, uint8_t type) {
    coerceIntStoreToRealInPlace(v, type);
}
static inline __attribute__((always_inline, flatten)) int32_t g95PopInt32(VMContext* c) {
    return stackPopInt32(c);
}
static const struct G95Site { uint16_t at, end; } g95Sites[3] G95_CONST = {
    {0x11fc, 0x131c}, {0x35f4, 0x3764}, {0x4098, 0x4178}
};
// Two straight-line halves per take. Only scalar operands survive preparation:
// never a pointer to a slot, an instance, the script cache or a frame.
typedef struct {
    uint16_t at, call;
    int16_t side, base, step, offset, origin, period, amplitude, delay, shift;
} G95Half;
#ifdef G95BURST_COUNT
// Development builds (no release URL): the counts behind G95Burst_report's lines.
typedef struct {
    unsigned first, last, opp, take, done, script, exitPC;
} G95Counts;
#define G95_COUNT(x) (x)
#else
#define G95_COUNT(x) ((void) 0)
#endif
typedef struct {
    VMContext vm;
    unsigned active;
    uint32_t generation, blob, stockReported;
    bool drawNull; // Our context's real AOT lookup found no generated Draw front.
    uint8_t* bytes;
    const DataWinCodeBlob *scriptBlob, *createBlob;
    void *sine, *create;
    G95Half half[3][2];
    AotFn priorScript, priorCreate;
    const uint8_t *scriptBytes, *createBytes;
#ifdef G95BURST_COUNT
    unsigned binds, leases, refused;
    G95Counts hits[3], fronts[2];
    struct { unsigned more, stop; } edges[3];
    unsigned births, handed;
#endif
} G95VM;

bool G95Burst_digest(const uint8_t*, size_t);
bool G95Burst_pairDigest(const DataWin*, const uint8_t*, const uint8_t*);
bool G95Burst_tracing(void);
void G95Burst_freeData(DataWin*);
static RValue g95Create(VMContext*);
static RValue g95Script(VMContext*);
#ifdef UTSW_ON
void* Utsw_plainCreate(void*, int32_t);
#endif

// Reasons 0-5 are G95DataIdentity refusals. Report each reason at most once
// per VM, including the cold wait; repeats don't touch the logger.
enum {
    G95_COLD_CODE = G95_DATA_GOG + 1, G95_SCOPE, G95_COMPETING_FRONT, G95_RETIRED,
    G95_INPUTS, G95_OWNER, G95_DRAW_PIN, G95_PAIR_PIN, G95_DRAW_SHAPE, G95_SCRIPT_SHAPE,
    G95_BIRTH_SHAPE, G95_POST_CALL, G95_BACKEDGE
};
static const char g95Expected[] G95_CONST =
    "g95burst: interpreter EXPECTED (G95BURST_EXPECTED), reason %u\n";
static const char g95Unexpected[] G95_CONST =
    "g95burst: interpreter UNEXPECTED (G95BURST_UNEXPECTED), reason %u\n";
static G95_COLD void g95Stock(G95VM* g, unsigned reason) {
    uint32_t bit = 1u << reason;
    if (g->stockReported & bit) return;
    g->stockReported |= bit;
    if (reason < G95_INPUTS) logInfo(g95Expected, reason);
    else logWarn(g95Unexpected, reason);
}

// VM_create's allocation, zeroed: the VM first, so VM_free's free(ctx) releases the whole block.
static inline G95_LOCAL size_t g95Size(void) {
    return sizeof(G95VM);
}

#ifdef G95BURST_COUNT
static const char g95Line[] G95_CONST = "g95burst: null=%u leases=%u live=%u refusal=%u births=%u handed=%u\n";
static const char g95SiteLine[] G95_CONST =
    "g95burst: at=%x first=%u last=%u opp=%u take=%u done=%u script=%u exit=%x more=%u stop=%u\n";
static const char g95FrontLine[] G95_CONST = "g95burst: code=%u first=%u last=%u opp=%u take=%u done=%u exit=%x\n";
// The bench's end (ctr_m0b_twocam.inc, CtrM0b_twocamBenchEnd): the bound VM's counts so far.
G95_COLD void G95Burst_report(void) {
    G95VM* g = (G95VM*) aotBoundCtx;
    if (!g) return;
    logInfo(g95Line, g->binds, g->leases, (unsigned) (g->bytes != nullptr), g->refused, g->births, g->handed);
    for (unsigned i = 0; i < 3; ++i) {
        G95Counts* h = &g->hits[i];
        logInfo(g95SiteLine, (unsigned) g95Sites[i].at, h->first, h->last, h->opp, h->take, h->done, h->script,
                h->exitPC, g->edges[i].more, g->edges[i].stop);
    }
    for (unsigned i = 0; i < 2; ++i) {
        G95Counts* h = &g->fronts[i];
        logInfo(g95FrontLine, i ? 2025u : 165u, h->first, h->last, h->opp, h->take, h->done, h->exitPC);
    }
}
#endif

static G95_LOCAL uint32_t g95Name(const char* s) {
    if (!s) return 0;
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t) *s++) * 16777619u;
    return h;
}

static G95_LOCAL bool g95Overlap(uintptr_t a, uint32_t n, uintptr_t b, uint32_t m) {
    return a <= b ? b - a < n : a - b < m;
}

// The post-cache lazy loader, room and battle placement all give a singleton this
// large an owned block; never accept the old contiguous buffer, aliases, a grouped
// prefetch or an editor copy. Check allocation identity, not the movable list header.
static G95_COLD bool g95Owner(G95VM* g) {
    DataWin* d = g->vm.dataWin;
    CodeEntry* e = &d->code.entries[G95_DRAW];
    const uint8_t* bytes = e->bytecode;
    if (!d->bytecodeFile || !d->codeBlobs || !bytes || bytes != g->vm.bytecodeBase || ((uintptr_t) bytes & 3)) return false;
    unsigned blocks = 0;
    for (ptrdiff_t i = 0; i < arrlen(d->codeArenaBlocks); ++i) blocks += d->codeArenaBlocks[i] == bytes;
    if (blocks != 1) return false;
    for (uint32_t i = 0; i < d->code.count; ++i) {
        CodeEntry* k = &d->code.entries[i];
        if (k == e || !k->length) continue;
        if (g95Overlap(e->bytecodeAbsoluteOffset, e->length, k->bytecodeAbsoluteOffset, k->length) ||
            (k->bytecode && g95Overlap((uintptr_t) bytes, e->length, (uintptr_t) k->bytecode, k->length))) return false;
    }
    uint32_t b = UINT32_MAX;
    for (uint32_t i = 0; i < d->codeBlobCount; ++i) {
        DataWinCodeBlob* k = &d->codeBlobs[i];
        if (k->bytes == bytes && k->length == e->length && k->absoluteOffset == e->bytecodeAbsoluteOffset &&
            k->group == i && b == UINT32_MAX && (i + 1 == d->codeBlobCount || d->codeBlobs[i + 1].group != i)) b = i;
        else if (g95Overlap(e->bytecodeAbsoluteOffset, e->length, k->absoluteOffset, k->length) ||
                 (k->bytes && g95Overlap((uintptr_t) bytes, e->length, (uintptr_t) k->bytes, k->length))) return false;
    }
    g->blob = b;
    return b != UINT32_MAX;
}

static G95_LOCAL bool g95Event(Runner* r, int obj, int event, int code) {
    int32_t slot = EventSlotMap_lookup(&r->eventSlotMap, event, 0), owner = -1;
    int found = slot < 0 ? -1 : ResolvedEventTable_lookup(&r->eventTable, obj, slot, &owner);
    return found == code && (code < 0 || owner == obj);
}

static G95_COLD bool g95Inputs(G95VM* g) {
    VMContext* c = &g->vm;
    DataWin* d = c->dataWin;
    if (d->gen8.wadVersion != 16 || d->code.count != 6272 || d->func.functionCount != 427 ||
        d->vari.variableCount != 10899 || d->scpt.count != 238 || d->objt.count != 1709 ||
        aotT != &aotTable || !aotT->entryCount || aotBoundCount != d->code.count) return false;
    static const struct { uint16_t index, length; uint32_t name; } entries[] G95_CONST = {
        {G95_DRAW,31812,0x49a145ba}, {G95_SCRIPT,232,0xdd3dc42d}, {G95_CREATE,84,0xa1e41d0b}
    };
    for (unsigned i = 0; i < 3; ++i) {
        const CodeEntry* e = &d->code.entries[entries[i].index];
        if (!e->present || e->length != entries[i].length || e->offset || e->localsCount != 1 ||
            e->argumentsCount || g95Name(e->name) != entries[i].name) return false;
        for (uint32_t j = 0; j < aotT->entryCount; ++j)
            if (!aotNameDiffers(&aotT->entries[j], e)) return false;
    }
    static const struct { uint16_t index; int16_t id; uint32_t name; } vars[] G95_CONST = {
        {8,-6,0xea516572}, {18,15,0xec0c35c4}, {75,66,0x5127f14d}, {94,-6,0xe95163df},
        {95,-6,0xe851624c}, {96,-6,0xeb516705}, {121,-6,0xfc0c4ef4}, {122,-6,0xfd0c5087},
        {208,111,0xcbfd36f8}, {515,-6,0x892d4162}, {712,398,0xdb90e18f}, {716,400,0x46c5bb96},
        {999,465,0xbe27ad3e}, {4214,1753,0x20a6cacf}, {4243,1775,0xb0f32cb5},
        {4244,1776,0xadf327fc}, {4245,1777,0xa8f3201d}
    };
    for (unsigned i = 0; i < sizeof(vars)/sizeof(*vars); ++i) {
        const Variable* v = &d->vari.variables[vars[i].index];
        if (v->varID != vars[i].id || v->instanceType != (vars[i].index == 208 ? -5 : -1) ||
            g95Name(v->name) != vars[i].name) return false;
        int id = v->varID == VARIABLE_BUILTIN ? VMBuiltins_resolveBuiltinVarId(v->name) : BUILTIN_VAR_UNKNOWN;
        if (id != v->builtinVarId || (id == BUILTIN_VAR_UNKNOWN && v->varID == VARIABLE_BUILTIN)) return false;
    }
    Function* f = d->func.functions;
    Script* s = &d->scpt.scripts[166];
    if (g95Name(f[6].name) != 0x69b6561f || g95Name(f[53].name) != 0xe0302a4d ||
        g95Name(f[304].name) != 0x3fe142ee || !s->present || s->codeId != G95_SCRIPT || !s->name ||
        strcmp(f[304].name, s->name) || VM_findBuiltin(c, f[304].name)) return false;
    g->sine = (void*) VM_findBuiltin(c, f[53].name);
    g->create = (void*) VM_findBuiltin(c, f[6].name);
    return d->vari.variables[122].builtinVarId == BUILTIN_VAR_X &&
           g->sine && g->create && g95Event(c->runner, 518, EVENT_DRAW, G95_DRAW) &&
           g95Event(c->runner, 500, EVENT_CREATE, G95_CREATE) && g95Event(c->runner, 500, EVENT_PRECREATE, -1);
}

static G95_LOCAL bool g95Entry(int code) {
    return code == G95_DRAW || code == G95_SCRIPT || code == G95_CREATE;
}


// Stock room/battle loading populates the blob before it publishes the
// CodeEntry pointer. Find the descriptor once; a cold retry just tests bytes.
static G95_COLD const DataWinCodeBlob* g95Blob(const DataWin* d, int code) {
    const CodeEntry* e = &d->code.entries[code];
    uint32_t lo = 0, hi = d->codeBlobCount;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (d->codeBlobs[mid].absoluteOffset < e->bytecodeAbsoluteOffset) lo = mid + 1;
        else hi = mid;
    }
    if (lo == d->codeBlobCount) return nullptr;
    const DataWinCodeBlob* b = &d->codeBlobs[lo];
    return b->absoluteOffset == e->bytecodeAbsoluteOffset && b->length == e->length ? b : nullptr;
}

// The two small bodies may be grouped; neither is ever written.
static G95_COLD bool g95Callee(const DataWin* d, int code, const uint8_t* bytes) {
    const CodeEntry* e = &d->code.entries[code];
    if (((uintptr_t) bytes & 3) || (e->bytecode && e->bytecode != bytes)) return false;
    uint32_t name = g95Name(e->name);
    for (unsigned i = 0; i < d->code.count; ++i) {
        const CodeEntry* k = &d->code.entries[i];
        if (k == e || !k->present) continue;
        if ((k->length == e->length && g95Name(k->name) == name) ||
            (k->length && (g95Overlap(e->bytecodeAbsoluteOffset, e->length, k->bytecodeAbsoluteOffset, k->length) ||
             (k->bytecode && g95Overlap((uintptr_t) bytes, e->length, (uintptr_t) k->bytecode, k->length))))) return false;
    }
    return true;
}

static G95_COLD bool g95Unedited(void) {
    for (unsigned i = 0; i < CtrPlay_table.count; ++i) {
        const CtrPlayFight* f = &CtrPlay_table.fights[i];
        for (unsigned j = 0; j < f->entryCount; ++j) if (g95Entry(f->entries[j].codeIndex)) return false;
        if (f->flight && f->flight->close && g95Entry(f->flight->close->codeIndex)) return false;
    }
    return true;
}

static inline G95_LOCAL bool g95Mode(VMContext* c) {
    if (G95Burst_tracing()) return false;
    const CtrFlightEncounter* flight = CtrPlay_flight(c->runner);
    return !flight || (!flight->closeBranch && !CtrFlight_usesActorFloor(flight, G95_DRAW) &&
                       !CtrFlight_usesActorFloor(flight, G95_SCRIPT) && !CtrFlight_usesActorFloor(flight, G95_CREATE));
}

static inline G95_LOCAL bool g95SlotsFree(void) {
    return (!aotBound[G95_SCRIPT] || aotBound[G95_SCRIPT] == AOT_UNBOUND) &&
           (!aotBound[G95_CREATE] || aotBound[G95_CREATE] == AOT_UNBOUND);
}

// Before publication both slots must be available. Afterwards it requires
// *both* of our functions, not just a non-null binding.
static G95_HOT bool g95Bound(G95VM* g) {
    VMContext* c = &g->vm;
    if (aotBoundCtx != c || !aotBound || aotBoundCount <= G95_DRAW || aotBound[G95_DRAW] ||
        !c->runner || c->runner->vmContext != c || c->runner->dataWin != c->dataWin || !g95Mode(c)) return false;
    if (g->bytes) {
        const CodeEntry* e = c->dataWin->code.entries;
        if (aotBound[G95_SCRIPT] != g95Script || aotBound[G95_CREATE] != g95Create ||
            e[G95_SCRIPT].bytecode != g->scriptBytes || e[G95_CREATE].bytecode != g->createBytes ||
            e[G95_DRAW].bytecode != g->bytes) return false;
    } else if (!g95SlotsFree()) return false;
    FuncCallCache* f = c->funcCallCache;
    if (!f || c->funcCallCacheCount != 427 || f[304].builtin || f[304].forward ||
        f[304].scriptCodeIndex != G95_SCRIPT || f[304].namedCodeIndex != G95_SCRIPT ||
        f[53].builtin != g->sine || f[53].forward || f[53].scriptCodeIndex != -1 ||
        f[6].forward || f[6].scriptCodeIndex != -1) return false;
#ifdef UTSW_ON
    return Utsw_plainCreate(f[6].builtin, 500) == g->create;
#else
    return f[6].builtin == g->create;
#endif
}

static inline G95_LOCAL bool g95DrawFrame(VMContext* c) {
    return c->currentCodeIndex == G95_DRAW && c->currentEventObjectIndex == 518 &&
           c->currentEventType == EVENT_DRAW && !c->currentEventSubtype && c->currentInstance &&
           c->currentInstance->objectIndex == 518 && c->currentInstance->active;
}

static inline G95_LOCAL bool g95Ready(G95VM* g) {
    return g95DrawFrame(&g->vm) && g->vm.codeEnd == 31812 && g95Bound(g);
}

static inline G95_LOCAL int16_t g95Literal(const uint8_t* at) {
    return (int16_t) BinaryUtils_readUint32Aligned(at);
}

// Called only behind the whole-entry digest. The first two pairs share the
// sin shape. The last has one ADD/SUB instead. All end in the same 24-byte
// counter increment before the back B. No constants from the game embedded.
static G95_COLD void g95Decode(G95VM* g) {
    for (unsigned i = 0; i < 3; ++i) {
        uint32_t start = g95Sites[i].at, stride = (g95Sites[i].end - 24 - start) / 2;
        for (unsigned j = 0; j < 2; ++j) {
            G95Half* h = &g->half[i][j];
            h->at = start + j * stride;
            const uint8_t* b = g->bytes + h->at;
            h->side = g95Literal(b);
            h->base = g95Literal(b + 8);
            if (i != 2) {
                h->step = g95Literal(b + 0x14);
                h->offset = g95Literal(b + 0x20);
                h->origin = g95Literal(b + 0x28);
                h->period = g95Literal(b + 0x34);
                h->amplitude = g95Literal(b + 0x48);
                h->call = h->at + 0x54;
                h->delay = g95Literal(b + 0x68);
            } else {
                h->offset = g95Literal(b + 0x18);
                h->origin = g95Literal(b + 0x20);
                h->call = h->at + 0x30;
            }
            if (i != 0) h->shift = g95Literal(b + stride - 0x10);
        }
    }
}

// Returns false only if a later Draw may be eligible.
static G95_COLD bool g95Bind(VMContext* c) {
    G95VM* g = (G95VM*) c;
    if (g->active || c->ip || !c->runner || !g95DrawFrame(c)) {
        g95Stock(g, G95_SCOPE);
        return false;
    }

    DataWin* d = c->dataWin;
    unsigned refused;
    if (!g->scriptBlob) {
        G95DataIdentity identity = G95Burst_dataIdentity(d);
        if (identity < G95_DATA_STEAM) {
            refused = identity;
            goto refuse;
        }
        if (d->code.count <= G95_DRAW || !d->codeBlobs || !d->bytecodeFile ||
            !(g->scriptBlob = g95Blob(d, G95_SCRIPT)) || !(g->createBlob = g95Blob(d, G95_CREATE))) {
            refused = G95_OWNER;
            goto refuse;
        }
    }
    const uint8_t *script = g->scriptBlob->bytes, *create = g->createBlob->bytes;
    if (!script || !create) {
        g95Stock(g, G95_COLD_CODE);
        return false;
    }
    if (!g95Mode(c)) {
        g95Stock(g, G95_SCOPE);
        return false;
    }
    G95_COUNT(++g->binds);
    if (g->generation == UINT32_MAX) refused = G95_RETIRED;
    else if (!g95SlotsFree()) refused = G95_COMPETING_FRONT;
    else if (!g95Unedited()) refused = G95_SCOPE;
    else if (!g95Inputs(g) || !g95Ready(g)) refused = G95_INPUTS;
    else if (!g95Owner(g)) refused = G95_OWNER;
    else if (!G95Burst_digest(c->bytecodeBase, c->codeEnd)) refused = G95_DRAW_PIN;
    else if (!g95Callee(d, G95_SCRIPT, script) || !g95Callee(d, G95_CREATE, create) ||
             !G95Burst_pairDigest(d, script, create)) refused = G95_PAIR_PIN;
    else {
        // Associate already-resident blobs just as the stock loader would.
        // No allocation, I/O or VM re-entry through the end of publication.
        g->bytes = c->bytecodeBase;
        ++g->generation;
        G95_COUNT(++g->leases);
        g->scriptBytes = d->code.entries[G95_SCRIPT].bytecode = script;
        g->createBytes = d->code.entries[G95_CREATE].bytecode = create;
        g->priorScript = aotBound[G95_SCRIPT];
        g->priorCreate = aotBound[G95_CREATE];
        aotBound[G95_SCRIPT] = g95Script;
        aotBound[G95_CREATE] = g95Create;
        g95Decode(g);
        for (unsigned i = 0; i < 3; ++i) g->bytes[g95Sites[i].at + 3] = G95_TAG;
        return true;
    }
refuse:
    G95_COUNT(g->refused = refused);
    g95Stock(g, refused);
    return true;
}

static inline G95_LOCAL bool g95DrawNull(VMContext* c) {
    return ((G95VM*) c)->drawNull;
}

// Draw can reach AOT_UNBOUND only with AOT enabled. Keep the real NULL
// lookup result and poll just the two blobs while cold.
static G95_COLD void g95AfterDrawBind(VMContext* c) {
    G95VM* g = (G95VM*) c;
    g->drawNull = true;
    if ((g->scriptBlob && (!g->scriptBlob->bytes || !g->createBlob->bytes)) || !g95Bind(c))
        aotBound[G95_DRAW] = AOT_UNBOUND;
}

static G95_COLD void g95Retire(VMContext* c) {
    G95VM* g = (G95VM*) c;
    g->scriptBlob = g->createBlob = nullptr;
    if (!g->bytes) return;
    // A nested dispatch can detach. Restore in place before dropping the lease;
    // caller frames still own addresses, so never replace or release the allocation.
    for (unsigned i = 0; i < 3; ++i) g->bytes[g95Sites[i].at + 3] = OP_PUSHI;
    if (aotBound[G95_SCRIPT] == g95Script) aotBound[G95_SCRIPT] = g->priorScript;
    if (aotBound[G95_CREATE] == g95Create) aotBound[G95_CREATE] = g->priorCreate;
    g->scriptBytes = g->createBytes = nullptr;
    g->bytes = nullptr;
}

static G95_COLD void g95Reset(VMContext* c) {
    G95VM* g = (G95VM*) c;
    g95Retire(c);
    if (g->drawNull && aotBoundCtx == c && aotBoundCount > G95_DRAW &&
        aotBound[G95_DRAW] == nullptr) aotBound[G95_DRAW] = AOT_UNBOUND;
}

static G95_COLD void g95Forget(VMContext* c) {
    g95Retire(c);
    ((G95VM*) c)->drawNull = false;
}

// Evaluate an incoming binder as though we had never claimed the slots.
// It can still fail; restore the stock tags/slots only for a successful bind.
static G95_COLD AotFn g95StockFront(VMContext* c, int code, AotFn now) {
    G95VM* g = (G95VM*) c;
    if (code == G95_DRAW && g->drawNull && now == AOT_UNBOUND) return nullptr;
    if (!g->bytes) return now;
    if (code == G95_SCRIPT && now == g95Script) return g->priorScript;
    if (code == G95_CREATE && now == g95Create) return g->priorCreate;
    return now;
}

static G95_COLD void g95YieldFront(VMContext* c, int code) {
    G95VM* g = (G95VM*) c;
    if (code == G95_DRAW) g->drawNull = false;
    if (g->bytes && g95Entry(code)) {
        g95Stock(g, G95_COMPETING_FRONT);
        g95Retire(c);
    }
}

// DataWin_free (data_win.c): the bound VM's lease on that data's bytes ends first.
G95_COLD void G95Burst_freeData(DataWin* d) {
    G95Burst_clearIdentity(d);
    if (aotBoundCtx && aotBoundCtx->dataWin == d) {
        G95VM* g = (G95VM*) aotBoundCtx;
        if (g->active) abort(); // destruction during an executing frame is not a supported VM operation
        g95Forget(aotBoundCtx);
    }
}

static inline G95_LOCAL bool g95Live(G95VM* g, uint32_t generation) {
    DataWin* d = g->vm.dataWin;
    return g->generation == generation && g->bytes && g->vm.bytecodeBase == g->bytes &&
           d->code.entries[G95_DRAW].bytecode == g->bytes && d->codeBlobs[g->blob].bytes == g->bytes;
}

static G95_COLD void g95AfterCall(G95VM* g, uint32_t generation) {
    if (!g->bytes || g->generation != generation) g95Stock(g, G95_RETIRED);
    else g95Stock(g, g95Mode(&g->vm) ? G95_POST_CALL : G95_SCOPE);
}

// Entry and every previous callback have passed g95Ready: live pair, checked
// cache identity, no forward, trace or actor floor. No reentry between that
// check and dispatch (resident script, ordinary argument and local blocks).
// Leave the first forward decision entirely to handleCall.
static G95_HOT bool g95Call(G95VM* g, uint32_t pc, uint32_t w, uint32_t generation, bool script) {
    VMContext* c = &g->vm;
    CallFrame* frame = c->callStack;
    Instance* self = c->currentInstance;
    EnvFrame* env = c->envStack;
    RValue *locals = c->localVars, *args = c->scriptArgs;
    int depth = c->callDepth, buf = c->callArgBufferDepth, balance = c->savearefBalance, argc = c->scriptArgCount;
    uint32_t count = c->localVarCount;
    c->ip = pc + 8;
    aotx_handleCall(c, w, c->bytecodeBase + pc + 4);
    int result = script ? 0 : 4;
    return g95Live(g, generation) && g95Ready(g) && c->ip == pc + 8 && c->currentInstance == self &&
           c->currentCodeName == c->dataWin->code.entries[G95_DRAW].name && c->callStack == frame &&
           c->envStack == env && c->callDepth == depth && c->callArgBufferDepth == buf &&
           c->savearefBalance == balance && c->localVars == locals && c->localVarCount == count &&
           c->scriptArgs == args && c->scriptArgCount == argc && c->stack.top == result + 1 &&
           c->stack.slots[result].type == RVALUE_REAL && !c->stack.slots[result].ownsReference &&
           c->stack.slots[result].gmlStackType == GML_TYPE_VARIABLE && (!script || c->funcCallCache[304].forwardChecked);
}

// The two plain SELF operands. Address and value are both reacquired after
// every script call: even a different Draw on this VM can grow either map.
static inline G95_LOCAL RValue* g95Counter(VMContext* c) {
    RValue* v = vmScopeVarSlot(c, INSTANCE_SELF, 15);
    return v && vmIsPlainNumber(v->type) && !v->ownsReference ? v : nullptr;
}

static inline G95_LOCAL Instance* g95Target(VMContext* c) {
    const RValue* v = vmScopeVarSlot(c, INSTANCE_SELF, 398);
    if (!v || v->ownsReference) return nullptr;
    int32_t id;
    if (v->type == RVALUE_INT32) id = v->int32;
    else if (v->type == RVALUE_REAL && v->real >= INSTANCE_ID_BASE && v->real < 2147483648.0)
        id = (int32_t) v->real; // CONV 25
    else return nullptr;
    if (id < INSTANCE_ID_BASE) return nullptr;
    Instance* t = VM_findInstanceByTarget(c, id);
    return t && t->instanceId == (uint32_t) id && t->objectIndex == 500 && t->active && !t->destroyed ? t : nullptr;
}

// The weak PUSH of the counter followed by MUL 52 or ADD 52. Keep integer
// wrap, the original value's asset tag, and the variable result stack type.
static inline G95_LOCAL RValue g95Term(const RValue* index, int literal, int op) {
    RValue v, k = RValue_makeInt32(literal);
    vmWeakCopyInto(&v, index);
    vmArithNumbers(&v, &k, op, GML_TYPE_VARIABLE);
    return v;
}

// Only two observable boundaries within an argument expression: the genuine
// sin CALL, if any, and the genuine script CALL. Materialize the complete typed
// prefix in the VM's inline slots at each, never an alternate argument stack.
// As in executeLoop, a completed CALL resumes at the saved next instruction,
// even if a nested call retired this generation. Other exits have zero depth.
// Returns the next byte for executeLoop: at itself (run the PUSHI as written),
// the first unconsumed byte, or UINT32_MAX for a tag this VM does not own.
static G95_IEEE uint32_t g95Mid(VMContext* c, uint32_t at) {
    G95VM* g = (G95VM*) c;
    unsigned i = at == g95Sites[0].at ? 0 : at == g95Sites[1].at ? 1 : 2;
    uint32_t generation = g->generation;
    if (at != g95Sites[i].at || c->currentCodeIndex != G95_DRAW || !g95Live(g, generation)) return UINT32_MAX;
#ifdef G95BURST_COUNT
    G95Counts* h = &g->hits[i];
    if (!h->opp++) h->first = c->runner->frameCount;
    h->last = c->runner->frameCount;
#endif
    if (c->stack.top || !g95Ready(g)) {
        g95Stock(g, !g95DrawFrame(c) || !g95Mode(c) ? G95_SCOPE : G95_DRAW_SHAPE);
        return at;
    }
    ++g->active;
    uint32_t pc = at, end = g95Sites[i].end;
    unsigned reason = G95_DRAW_SHAPE;
    RValue* s = c->stack.slots;
again:
    G95_COUNT(++h->take);
    for (unsigned j = 0; j < 2; ++j) {
        const G95Half* half = &g->half[i][j];
        pc = half->at;
        const RValue* index = g95Counter(c);
        if (!index) goto out;
        s[0] = (RValue){ .int32 = half->side, .type = RVALUE_INT32, .gmlStackType = GML_TYPE_VARIABLE };
        s[1] = RValue_makeInt32(half->base);
        s[2] = (RValue){ .int32 = half->offset, .type = RVALUE_INT32, .gmlStackType = GML_TYPE_VARIABLE };
        s[3] = (RValue){ .int32 = half->origin, .type = RVALUE_INT32, .gmlStackType = GML_TYPE_INT16 };
        if (i != 2) {
            RValue term = g95Term(index, half->step, VM_ARITH_MUL);
            vmArithNumbers(&s[1], &term, VM_ARITH_ADD, GML_TYPE_INT32);
            RValue period = g95Real(half->period);
            vmWeakCopyInto(&s[4], index);
            vmDivNumbers(&s[4], &period, false, GML_TYPE_VARIABLE, c->currentCodeName);
            pc += 0x40;
            c->stack.top = 5;
            if (!g95Call(g, pc, BinaryUtils_readUint32Aligned(g->bytes + pc), generation, false)) {
                g95AfterCall(g, generation);
                pc += 8;
                goto leave;
            }
            // A genuine sin result is a non-owning real, checked by g95Call.
            RValue factor = RValue_makeInt32(half->amplitude);
            vmArithNumbers(&s[4], &factor, VM_ARITH_MUL, GML_TYPE_VARIABLE);
            if (!vmArithNumbers(&s[3], &s[4], VM_ARITH_SUB, GML_TYPE_INT32)) {
                pc += 16; // CALL and the literal MUL consumed; SUB still has both inputs
                goto out;
            }
        } else {
            vmArithNumbers(&s[1], index, VM_ARITH_ADD, GML_TYPE_INT32);
            vmArithNumbers(&s[3], index, j ? VM_ARITH_ADD : VM_ARITH_SUB, GML_TYPE_INT32);
        }
        pc = half->call;
        c->stack.top = 4;
        G95_COUNT(++h->script);
        if (!g95Call(g, pc, BinaryUtils_readUint32Aligned(g->bytes + pc), generation, true)) {
            g95AfterCall(g, generation);
            pc += 8;
            goto leave;
        }
        c->stack.top = 0; // POPZ of the checked non-owning real
        pc += 12;

        // Both stores use the newly created ID. Resolve after the script and
        // before either effect. No call into the VM between these two writes.
        Instance* target = g95Target(c);
        if (!target) goto out;
        if (i != 2) {
            index = g95Counter(c);
            if (!index) goto out;
            RValue delay = g95Term(index, half->delay, VM_ARITH_MUL);
            RValue* dst = IntRValueHashMap_getOrInsertUndefined(&target->selfVars, 465);
            if (dst->ownsReference) goto out;
            *dst = delay; // POP 55, non-owning numeric value, no integer conversion
        }
        if (i != 0) {
            // The only stacked builtin here is X. Match the compound POP 52
            // and VMBuiltins_setVariable, including float rounding and dirty order.
            float x = (float) ((GMLReal) target->x + half->shift);
            if (x != target->x) {
                target->x = x;
                SpatialGrid_markInstanceAsDirty(c->runner->spatialGrid, target);
            }
        }
    }
    pc = end - 24;
    RValue* counter = g95Counter(c);
    if (!counter) goto out;
    *counter = g95Term(counter, g95Literal(g->bytes + end - 16), VM_ARITH_ADD);
    G95_COUNT(++h->done);
    pc = end;
    {
        // The first header always ran in executeLoop. The complete live 2097
        // digest certifies B -> PUSH SELF(15), PUSHI, CMP.i.v LT, BF -> end+4.
        // g95Call rechecked ownership, frame, tracing, close and floor after
        // the last callback. No VM reentry since then: the increment's slot
        // is exactly what tryFastVarRead would return at the backedge.
        const uint8_t* b = g->bytes;
        uint32_t back = BinaryUtils_readUint32Aligned(b + end);
        uint32_t bf = BinaryUtils_readUint32Aligned(b + at - 4);
        uint32_t cmp = BinaryUtils_readUint32Aligned(b + at - 8);
        uint32_t literal = BinaryUtils_readUint32Aligned(b + at - 12);
        uint32_t read = BinaryUtils_readUint32Aligned(b + at - 20);
        if (instrOpcode(back) != OP_B || end + instrJumpOffset(back) != at - 20 ||
            instrOpcode(bf) != OP_BF || at - 4 + instrJumpOffset(bf) != end + 4 ||
            instrOpcode(cmp) != OP_CMP || instrCmpKind(cmp) != CMP_LT ||
            instrOpcode(read) != OP_PUSH || instrInstanceType(read) != INSTANCE_SELF || instrType1(read) != GML_TYPE_VARIABLE ||
            resolveVarOperand(b + at - 16) != ((uint32_t) VARTYPE_NORMAL << 24 | 18u) ||
            instrOpcode(literal) != OP_PUSHI || instrType1(literal) != GML_TYPE_INT16 || b[at + 3] != G95_TAG) {
            reason = G95_BACKEDGE;
            goto out;
        }
        // As in executeLoop, B/header/BF move only the local cursor. c->ip
        // stays at the last CALL's next instruction. Both inputs are plain
        // numbers; preserve the real weak PUSH, bool slot and BF pop.
        stackPushWeakCopy(c, counter);
        handlePushI(c, literal);
        int result = vmCmpNumbers(&s[0], &s[1], instrCmpKind(cmp));
        vmSetCmpBoolInPlace(&s[0], result);
        --c->stack.top;
        if (g95PopInt32(c) != 0) {
            G95_COUNT(++g->edges[i].more);
            G95_COUNT(++h->opp);
            goto again;
        }
        G95_COUNT(++g->edges[i].stop);
        pc = end + 4;
    }
    goto leave;
out:
    g95Stock(g, reason);
leave:
    --g->active;
    G95_COUNT(pc != end && pc != end + 4 && !h->exitPC ? (void) (h->exitPC = pc) : (void) 0);
    return pc;
}

// ===[ The bound fronts: scripts 165 and 2025 ]===
// Entered only through the VM's normal bound-call machinery. Script and
// Create frames are the interpreter's, including the real instance_create
// call site. All handoffs resume at the first unconsumed byte in that frame.
static inline G95_LOCAL bool g95Frame(G95VM* g, int code) {
    VMContext* c = &g->vm;
    const CodeEntry* e = &c->dataWin->code.entries[code];
    return g->bytes && c->currentCodeIndex == code && c->bytecodeBase == e->bytecode &&
           c->codeEnd == e->length && c->currentCodeName == e->name && c->currentInstance &&
           c->currentInstance->objectIndex != STRUCT_OBJECT_INDEX && g95Bound(g);
}

static inline G95_LOCAL bool g95Arguments(VMContext* c) {
    if (!c->scriptArgs || c->scriptArgCount != 4 || !c->callStack || c->callDepth <= 0 ||
        !c->funcCallCache[304].forwardChecked) return false;
    for (int i = 0; i < 4; ++i) if (!vmIsPlainNumber(c->scriptArgs[i].type)) return false;
    return true;
}

static inline G95_LOCAL RValue g95Arg(VMContext* c, int i) {
    RValue v;
    vmWeakCopyInto(&v, &c->scriptArgs[i]);
    return v;
}

#ifdef G95BURST_COUNT
static inline G95_LOCAL void g95Enter(G95VM* g, G95Counts* h) {
    ++g->active;
    if (!h->take++) h->first = g->vm.runner->frameCount;
    h->last = g->vm.runner->frameCount;
}
#define G95_ENTER(g, front) g95Enter((g), &(g)->fronts[front])
#else
#define G95_ENTER(g, front) ((void) ++(g)->active)
#endif

static inline G95_LOCAL RValue g95Leave(G95VM* g, unsigned front, uint32_t pc) {
    VMContext* c = &g->vm;
    --g->active;
    c->ip = pc;
#ifdef G95BURST_COUNT
    G95Counts* h = &g->fronts[front];
#else
    (void) front;
#endif
    if (pc != c->codeEnd) {
        G95_COUNT(!h->exitPC ? (void) (h->exitPC = pc) : (void) 0);
        return aotx_executeLoop(c);
    }
    G95_COUNT(++h->done);
    return aotx_scriptFallthroughReturnValue(c);
}

// The VARI operand of the instruction at this offset (certified by G95Burst_pairDigest).
static inline G95_LOCAL const Variable* g95Variable(VMContext* c, unsigned at) {
    return &c->dataWin->vari.variables[BinaryUtils_readUint32Aligned(c->bytecodeBase + at) & 0x07ffffffu];
}

// G95Burst_pairDigest binds every operand and its immutable live VARI tuple,
// including the second Y (read) and Create's sixth store (HSPEED).
_Static_assert(BUILTIN_VAR_X == 0 && BUILTIN_VAR_Y == 1 && BUILTIN_VAR_HSPEED == 36,
               "g95burst_certified_builtin_roles");

static inline G95_LOCAL float g95Float(RValue v) {
    return (float) (v.type == RVALUE_REAL ? v.real : (GMLReal) v.int32);
}

// VMBuiltins_setVariable's x and y: the float, and the grid marked only when it changes.
static inline __attribute__((always_inline)) void g95Position(VMContext* c, Instance* target, float* field, RValue v) {
    float rounded = g95Float(v);
    if (rounded != *field) {
        *field = rounded;
        SpatialGrid_markInstanceAsDirty(c->runner->spatialGrid, target);
    }
}

// VMBuiltins_setVariable's hspeed.
static inline __attribute__((always_inline)) void g95Horizontal(Instance* target, RValue v) {
    target->hspeed = g95Float(v);
    Instance_computeSpeedFromComponents(target); // also for zero; depends on live direction and vspeed
}

// Instance_setSelfVar's store of a plain number. Share the sparse-map path
// across both fronts, but keep it in their text group.
static G95_HOT void g95NumericSelf(Instance* target, int32_t id, RValue v) {
    RValue* dst = IntRValueHashMap_getOrInsertUndefinedFast(&target->selfVars, id);
    RValue_free(dst);
    *dst = v; // a plain number: independent, with the original stack tag
}

#include "z_composestep.h"

// Match createAndInitInstance's *linked* Old UT targets. Only runner.c
// gets the cdpool compile definition and dlgflash registration redirect.
// The frozen cdInstanceCreate shares counts but NOT storage with Old's pool.
Instance* CdPool_instanceCreate(uint32_t id, int32_t object, GMLReal x, GMLReal y);
void CtrDlgflash_registered(Runner* runner, Instance* inst);

// One contiguous birth, not a queue. The script entry just checked the pair,
// event ownership, and raw/swarm-equivalent builtin. The three literal pushes
// left the actual CALL operands on the VM stack.
static G95_HOT void g95Birth(G95VM* g) {
    VMContext* c = &g->vm;
    Runner* r = c->runner;
    Instance* by = c->currentInstance;
    const GameObject* object = &r->dataWin->objt.objects[500];
    // Only the admitted Draw owner with the certified nonphysics
    // hierarchy. Decline before taking a buffer, reserving an ID or moving
    // coordinates; the interpreter still owns the whole CALL in this case.
    uint32_t call = c->callStack->savedIP - 8;
    bool scope = c->callStack->savedCurrentCodeIndex == G95_DRAW && c->callStack->savedBytecodeBase == g->bytes &&
        (call == g->half[0][0].call || call == g->half[0][1].call || call == g->half[1][0].call ||
         call == g->half[1][1].call || call == g->half[2][0].call || call == g->half[2][1].call) &&
        by->objectIndex == 518 && by->active && c->currentEventType == EVENT_DRAW &&
        !c->currentEventSubtype && c->currentEventObjectIndex == 518 && !r->disabledObjects;
    if (!scope || object->usesPhysics || object->parentId != 498 || r->dataWin->objt.objects[498].parentId >= 0 ||
        DataWin_isVersionAtLeast(r->dataWin, 2, 0, 0, 0)) {
        g95Stock(g, scope ? G95_BIRTH_SHAPE : G95_SCOPE);
        G95_COUNT(++g->handed);
        aotx_handleCall(c, BinaryUtils_readUint32Aligned(c->bytecodeBase + 0x18), c->bytecodeBase + 0x1c);
        return;
    }

    G95_COUNT(++g->births);
    RValue* args = popCallArgs(c, 3);
    GMLReal x = args[0].int32, y = args[1].int32;
    bool flight = ctrPlayFlightRunner == r && CtrPlay_beforeCreate(r, 500, &x, &y);
    // Keep the wrapped allocator, order key, bone gate and learned table.
    int32_t id = (int32_t) r->nextInstanceId++;
    Instance* inst = CdPool_instanceCreate(id, 500, x, y);
    COMPOSE_INSTANCE_CREATED(r, inst);
    inst->roomIndex = r->currentRoomIndex;
    if (r->createCounts) ++r->createCounts[500];
    inst->spriteIndex = object->spriteId;
    inst->visible = object->visible;
    inst->solid = object->solid;
    inst->persistent = object->persistent;
    inst->depth = object->depth;
    inst->maskIndex = object->textureMaskId;
    hmput(r->instancesById, id, inst);
    arrput(r->instances, inst);
    CtrDlgflash_registered(r, inst); // wrapped lists, live transition, grid, dialogue
    r->drawableListStructureDirty = true;
    if (flight) CtrPlay_trackBirth(r, inst);
    if (CtrPlay_stream(CtrPlay_flight(r))) CtrPlay_reactionBirth(r, inst);
    // Same-depth write in GM1 has no layer/key effect. PreCreate is
    // certified absent. Keep real pending-room/exit rules and VM frame;
    // reentry may retire this lease, but the builtin must finish once.
    inst->createEventFired = true;
    Runner_executeEvent(r, inst, EVENT_CREATE, 0);
    COMPOSE_INSTANCE_MADE(r, inst);
    if (c->creatorVarID >= 0)
        Instance_setSelfVar(inst, c->creatorVarID, g95Real((GMLReal) by->instanceId));
    RValue result = g95Real((GMLReal) inst->instanceId);
    freeCallArgs(c, args, 3);
    stackPushTyped(c, result, GML_TYPE_VARIABLE);
}

static G95_IEEE RValue g95Script(VMContext* c) {
    G95VM* g = (G95VM*) c;
    G95_COUNT(++g->fronts[0].opp);
    if (c->ip || c->stack.top || !g95Frame(g, G95_SCRIPT) || !g95Arguments(c)) {
        bool draw = c->callStack && c->callStack->savedCurrentCodeIndex == G95_DRAW &&
                    c->callStack->savedBytecodeBase == g->bytes && g95Mode(c);
        g95Stock(g, draw ? G95_SCRIPT_SHAPE : G95_SCOPE);
        return aotx_executeLoop(c);
    }
    G95_ENTER(g, 0);
    uint32_t generation = g->generation;
    Instance* self = c->currentInstance;
    CallFrame* frame = c->callStack;
    RValue *args = c->scriptArgs, *locals = c->localVars;
    int depth = c->callDepth, buf = c->callArgBufferDepth;
    const uint8_t* b = c->bytecodeBase;
    for (unsigned i = 0; i < 3; ++i)
        c->stack.slots[i] = (RValue){.int32 = g95Literal(b + 8 * i), .type = RVALUE_INT32, .gmlStackType = GML_TYPE_VARIABLE};
    c->stack.top = 3;
    uint32_t call = BinaryUtils_readUint32Aligned(b + 0x18);
    if (call != ((uint32_t) OP_CALL << 24 | GML_TYPE_INT32 << 16 | 3u) || resolveFuncOperand(b + 0x1c) != 6 ||
        c->stack.slots[0].int32 != 500) {
        g95Stock(g, G95_BIRTH_SHAPE);
        G95_COUNT(++g->handed);
        return g95Leave(g, 0, 0x18);
    }
    c->ip = 0x20;
    g95Birth(g);
    // A recursive Create can retire the lease or cause a new one in this VM.
    // Never replay the CALL or assume the old slot/instance is still current.
    uint32_t pc = 0x20;
    if (g->generation != generation || c->ip != pc || c->stack.top != 1 || c->currentInstance != self ||
        c->callStack != frame || c->scriptArgs != args || c->localVars != locals || c->callDepth != depth ||
        c->callArgBufferDepth != buf || !g95Frame(g, G95_SCRIPT) || !g95Arguments(c)) {
        g95AfterCall(g, generation);
        return g95Leave(g, 0, pc);
    }
    // POP.v.v SELF(398) of instance_create's result. A plain number is what storeStackValueIntoSlot does for it
    // (free an owning old value, copy); anything else is the interpreter's own POP at this byte. Not calling the
    // shared helper keeps executeLoop's inlining (and so its code) as without this front.
    RValue* src = &c->stack.slots[c->stack.top - 1];
    if (!vmIsPlainNumber(src->type)) goto hand;
    RValue* dst = vmScopeVarWriteSlot(c, INSTANCE_SELF, 398);
    if (!dst) goto hand;
    --c->stack.top;
    g95Coerce(src, GML_TYPE_VARIABLE);
    if (dst->ownsReference) RValue_free(dst);
    *dst = *src;

    pc = 0x28;
    const RValue* ideal = vmScopeVarSlot(c, INSTANCE_GLOBAL, 111);
    RValue index = RValue_makeInt32(g95Literal(b + 0x2c));
    const RValue* cell = ideal ? aotArrayFastCell(c, ideal, &index) : nullptr;
    Instance* target = g95Target(c);
    if (!cell || !vmIsPlainNumber(cell->type) || !target) goto hand;
    RValue y, arg = g95Arg(c, 0);
    vmWeakCopyInto(&y, cell);
    vmArithNumbers(&y, &arg, VM_ARITH_SUB, GML_TYPE_VARIABLE);
    // No numeric store reenters the VM. Do not carry slots across an insertion.
    g95Position(c, target, &target->y, y);
    g95Horizontal(target, g95Arg(c, 1));
    g95NumericSelf(target, g95Variable(c, 0x8c)->varID, g95Arg(c, 3));
    RValue x = {.int32 = g95Literal(b + 0x90), .type = RVALUE_INT32, .gmlStackType = GML_TYPE_INT16};
    RValue factor = g95Arg(c, 1), scale = g95Arg(c, 2);
    vmArithNumbers(&factor, &scale, VM_ARITH_MUL, GML_TYPE_VARIABLE);
    vmArithNumbers(&x, &factor, VM_ARITH_SUB, GML_TYPE_INT32);
    g95Position(c, target, &target->x, x);
    y = g95Real(target->y);
    y.gmlStackType = GML_TYPE_VARIABLE;
    g95NumericSelf(target, g95Variable(c, 0xe4)->varID, y);
    return g95Leave(g, 0, 232);
hand:
    g95Stock(g, G95_SCRIPT_SHAPE);
    return g95Leave(g, 0, pc);
}

static G95_HOT RValue g95Create(VMContext* c) {
    G95VM* g = (G95VM*) c;
    G95_COUNT(++g->fronts[1].opp);
    bool scope = c->currentInstance && c->currentInstance->objectIndex == 500 &&
                 c->currentEventType == EVENT_CREATE && !c->currentEventSubtype && c->currentEventObjectIndex == 500;
    if (!scope || c->ip || c->stack.top || !g95Frame(g, G95_CREATE)) {
        g95Stock(g, scope && g95Mode(c) ? G95_SCRIPT_SHAPE : G95_SCOPE);
        return aotx_executeLoop(c);
    }
    G95_ENTER(g, 1);
    uint32_t pc = 0;
    for (; pc < 84; pc += 12) {
        RValue v = {.int32 = g95Literal(c->bytecodeBase + pc), .type = RVALUE_INT32, .gmlStackType = GML_TYPE_INT16};
        g95Coerce(&v, GML_TYPE_INT32);
        if (pc == 5 * 12) g95Horizontal(c->currentInstance, v);
        else g95NumericSelf(c->currentInstance, g95Variable(c, pc + 8)->varID, v);
    }
    return g95Leave(g, 1, pc);
}
#undef G95_ENTER
#undef G95_COUNT
#undef G95_COLD
#undef G95_HOT
#undef G95_IEEE
#undef G95_CONST
#undef G95_LOCAL
