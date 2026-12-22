// The border run (UNDERTALE Old only): Sans's bone walls and the other border-self bullets.
// It draws a run at its first member; later compatible members skip their individual draws.
//
// draw_self_border_true(0, 0) is the script z_asgborder.c has a native body for (UtFlames_borderDraw). An object
// whose own Draw event is draw_self_border() and nothing else (tools/aot/borderrun.py lists them from the bytecode at
// build time: Sans's bone wall and 23 more in the Steam and GOG data) draws through it once an instance a frame. A wall
// attack draws 52 to 70 walls a frame, one event each: the event's dispatch, two script calls, the body's 21
// out-of-line arithmetic steps, then the renderer's whole path for one sprite part, 58 times over (fablehunt's replay
// of sweep=ut_sans, f2650: 84 kI of calls, 173 kI of border arithmetic, 343 kI of renderer, each pass through code
// several times the 16 KiB instruction cache).
//
// This file's BorderRun_borderDraw stands in front of that body, in its own appended late area (late_reserve.ld's
// .late.text.borderrun), so the body keeps its name, place and bytes in the frozen release. Both of the script's
// callers (its AOT wrapper and SansSpawn_borderFirst) reach the firebreak link wrap (__wrap_UtFlames_borderDraw,
// ctr_renderer.c), whose real call CMakeLists.txt points here on UNDERTALE Old; this file calls the body as
// __real_UtFlames_borderDraw, which the link wrap resolves to it (a build without that wrap doesn't link).
//
// Values. The script's work on a wall is worked out on plain reals (this file is compiled without -ffast-math and
// without contraction, so each step is the IEEE step vmArithNumbers makes, in the script's order) and each stored
// value is built once, as the body would leave it. A wall whose numbers are not the usual ones (a slot owning a
// reference, a sprite size or a rounding that is not a real) goes to the body. The reads every wall shares (the two
// border objects' x, the box edges, the bound builtins) are made once a run.
//
// The run. When the wall's object is on the build's list and this call is its own Draw Normal event's, made at the
// draw loop's own turn for that wall (BORDER_RUN_SKIP said the loop goes on to its event, and this is the first script
// call since), the drawables that follow it in the frame's list and are instances of the same object are a run:
// nothing but this script runs between their draws. An explicit Draw of a wall (event_perform, which sets the same
// event fields, from another instance's event) is not the loop's turn: it draws its wall alone, and the later walls
// wait for theirs. Their values are worked out at the first wall's call, and their part draws are made there too,
// in the list's order, each with its own instance as the VM's current one and its drawable's depth as the runner's
// draw depth. The ten variables of a later wall are stored earlier in the frame than before; the script itself
// overwrites all ten before it reads any, and nothing else reads them, so the frame ends with the same values; the
// draws reach the renderer in the same order with the same arguments. A run stops before a drawable the composer has a
// copy due before (CtrM0b_lingerFirst), at a wall the body would take, and after BR_RUN_MAX walls.
//
// A wall's first call (its ten variables not there yet): they are made here in SansSpawn_borderFirst's order under
// its checks, so a new attack's walls are a run in their first frame too. In a run a later wall's are made at the
// run's first call: nothing between that call and the wall's own event runs GML or can see that a key exists, which
// is what z_sansspawn.c's exactness rests on.
//
// The skip. The later walls' events then have nothing left to do: the event's only code is the call, the script's
// stores and its draw are made. utkDrawRoom (runner.c, BORDER_RUN_SKIP, z_borderrun.h) passes such a drawable by as it
// passes an invisible instance, while the object is the loop's noRunObject (the wall's own path through the loop would
// change none of the loop's state) and the frame is not a skipped one (whose events are counted). A wall the loop
// doesn't pass by still gets its event, which finds its values stored and its draw made. The same call makes dskip's
// test (runner.c's), so the hook replaces that test's code in utkDrawRoom; z_borderrun.h's pad keeps the
// function's frozen size, so it and every later late byte keep their addresses. The call's common path (not dskip's
// star, no run on) is a leaf: dskip's test, the skip flag's and the cursor's store, then back; only a run's walls go
// on to brSkipNext.
//
// Visible: every 600 frames at a call, the walls line (runs, walls ahead, events passed by, single calls, the body's
// calls, runs cut short, faults: a wall the run drew whose own call never came; and every way a run stopped short of
// the object's last wall in the list: a composer copy due, the 96-wall cap, a persistence or layer change, a wall the
// run can't work out). An empty list (the build's data not a checked version) or a failed table allocation turns the
// run off and is logged once; every wall then takes the body.
#include "wad_versions.h"
#include "runner.h"
#include "z_borderrun.h"

#include <stdbool.h>
#include <stdint.h>

#if defined(__arm__) && defined(__3DS__)
#define BR_LATE __attribute__((noinline, section(".text_borderrun")))
#define BR_RO __attribute__((section(".rodata_borderrun_in_text"), aligned(4)))
#define BR_BSS __attribute__((section(".bss_borderrun,\"aw\",%nobits @")))
#else
#define BR_LATE __attribute__((noinline))
#define BR_RO
#define BR_BSS
#endif

bool BorderRun_skipOn BR_BSS;

// The covered-star key is emitted by runner.c only with the plain draw loop. Without that loop there is no dskip.
#if defined(UTK_PLAIN_RUNS)
extern const int32_t utkDskipKey[2] __asm__("utkDskipKey");
#endif
static inline bool brDskip(const struct Instance* inst) {
#if defined(UTK_PLAIN_RUNS)
    return inst->objectIndex == utkDskipKey[0] && inst->depth == utkDskipKey[1] && inst->imageAngle == 0;
#else
    (void) inst;
    return false;
#endif
}

#if defined(ENABLE_WAD16) && defined(CTRPORT_AOT) && !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_M0REC)
#define BR_RUN 1
#endif

#if defined(ENABLE_WAD16) && defined(CTRPORT_AOT)

#include "aot/vm_aot.h"
#include "data_win.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "rvalue.h"
#include "stb_ds.h"
#include "vm.h"
#include "vm_builtins.h"

#include <stdlib.h>
#include <string.h>

// The script's native body (z_asgborder.c's UtFlames_borderDraw, by the link wrap's real name; see above).
RValue __real_UtFlames_borderDraw(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a);
RValue BorderRun_borderDraw(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) BR_LATE;

#if !defined(BR_RUN)
// Tracing, stress and m0rec builds test the generated code itself (the body hands every call to it); m0rec's recorder
// keeps a code frame per wall, as the host's, which has no run.
RValue BorderRun_borderDraw(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) {
    return __real_UtFlames_borderDraw(ctx, k, generated, a);
}
#else

#include "borderrun_objects.inc"
#include "dskip_key.inc"

#define BR_X(object) (object),
static const int16_t brObjects[BORDER_RUN_COUNT + 1] BR_RO = {BORDER_RUN_OBJECTS(BR_X) -1};
#define BR_CHECK_DSKIP(object) _Static_assert((object) != DSKIP_OBJECT, "the covered-star key's object is a border-self object");
BORDER_RUN_OBJECTS(BR_CHECK_DSKIP)

RValue* UtFlames_slot(Instance* inst, int32_t varID);
#ifdef CTRPORT_M0B
extern bool CtrM0b_lingerDue;
bool CtrM0b_lingerFirst(const struct Runner* runner, const Drawable* d);
#endif

#define BR_RUN_MAX 96u
#define BR_LOG_FRAMES 600

typedef struct {
    Instance* inst;
    int32_t depth;
    uint8_t draw;  // the script reaches its part draw
    uint8_t drawn; // the run made it already
    RValue c[8];   // the part draw's arguments, first argument lowest
} BrEntry;

// What every wall of a run reads alike.
typedef struct {
    const int32_t* a;
    BuiltinFunc round, part;
    const RValue* b2;
    const RValue* b3;
    RValue lbx, rbx;   // the border objects' x, as the body's asbBuiltin gives them
    RValue arg0, arg1; // the script's arguments
} BrShared;

typedef struct {
    BrEntry e[BR_RUN_MAX];
    uint32_t n, at;     // the run's entries, and the next one a call takes
    int32_t frame;
    uint32_t calls;     // the script's calls
    uint32_t call0;     // its count at the run's first
    int32_t script;     // the script's code entry at the run's first call
    BuiltinFunc part;
    RValue arg0, arg1;
    int32_t listed;     // the last object found on the list
    int32_t logged;
    // counts
    uint32_t runs, ahead, longest, runDraws, single, body, cuts, faults, skips, toBody, made;
    // the ways a run stopped before the object's last wall in the list (brGather)
    uint32_t stopCopy, stopCap, stopKind, stopWall;
} BrState;

static BrState* br BR_BSS;
static uint8_t brOff BR_BSS; // 1: the run is off (logged)
// The instance the draw loop is about to dispatch on its own (BorderRun_skipInstance), until the next script call
// takes it: a run forms only at that wall's own turn in the loop, never at an explicit Draw of it.
static const Instance* brCursor BR_BSS;

static const char brEmptyMessage[] BR_RO =
    "borderrun: the build's list of border-self objects is empty (its data is not a checked version); every wall takes "
    "the script's body (EXPECTED for such data)\n";
static const char brNoMemoryMessage[] BR_RO =
    "borderrun: no memory for the run's table; every wall takes the script's body (unexpected)\n";
static const char brWallsMessage[] BR_RO =
    "borderrun: f=%d walls: runs %lu, walls worked out ahead %lu (longest run %lu), drawn in their run %lu, events "
    "passed by %lu, single calls %lu, the body's calls %lu (walls the run left to it %lu), runs cut short %lu, faults "
    "%lu; walls whose variables were made here %lu; run stops: composer copy %lu, 96-wall cap %lu, persistence/layer "
    "%lu, refused wall %lu\n";

static inline Variable* brVar(VMContext* ctx, int32_t ref) {
    return &ctx->dataWin->vari.variables[(uint32_t) ref & 0x07FFFFFFu];
}

// The body's asbBuiltin.
static inline void brBuiltin(VMContext* ctx, Instance* inst, int32_t ref, RValue* out) {
    Variable* v = brVar(ctx, ref);
    *out = VMBuiltins_getVariable(ctx, inst, v->builtinVarId, v->name, -1);
    out->gmlStackType = GML_TYPE_VARIABLE;
}

static inline __attribute__((always_inline)) bool brPositive(const RValue* p) {
    RValue v;
    vmWeakCopyInto(&v, p);
    return aotCmpFastK(&v, (GMLReal) 0, CMP_GT) != 0;
}

static inline __attribute__((always_inline)) bool brLess(const RValue* p, const RValue* q) {
    RValue v, u;
    vmWeakCopyInto(&v, p);
    vmWeakCopyInto(&u, q);
    return vmCmpNumbers(&v, &u, CMP_LT) != 0;
}

// The table, made at the first call that could use it. False: the run is off.
static BR_LATE bool brReady(void) {
    if (br != nullptr) return true;
    if (brOff != 0) return false;
    brOff = 1;
    if (BORDER_RUN_COUNT == 0) {
        logInfo(brEmptyMessage);
        return false;
    }
    br = (BrState*) calloc(1, sizeof(BrState));
    if (br == nullptr) {
        logWarn(brNoMemoryMessage);
        return false;
    }
    br->listed = -1;
    br->logged = -BR_LOG_FRAMES;
    brOff = 0;
    return true;
}

// Whether object is on the build's list (tools/aot/borderrun.py).
static BR_LATE bool brListed(int32_t object) {
    if (object == br->listed) return true;
    for (const int16_t* p = brObjects; *p >= 0; p++) {
        if (*p == object) {
            br->listed = object;
            return true;
        }
    }
    return false;
}

// The body's checks before it writes anything, and the reads every wall shares. False: the body's own path.
static BR_LATE bool brShared(VMContext* ctx, const int32_t* a, BrShared* s) {
    Instance* inst = (Instance*) ctx->currentInstance;
    Instance* global = (Instance*) ctx->globalScopeInstance;
    if (inst == nullptr || inst->objectIndex == STRUCT_OBJECT_INDEX || global == nullptr ||
        (uint32_t) a[11] >= ctx->funcCallCacheCount || (uint32_t) a[12] >= ctx->funcCallCacheCount)
        return false;
    s->a = a;
    s->round = (BuiltinFunc) ctx->funcCallCache[a[11]].builtin;
    s->part = (BuiltinFunc) ctx->funcCallCache[a[12]].builtin;
    const RValue* args = ctx->scriptArgs;
    if (s->round == nullptr || s->part == nullptr || args == nullptr || 2 > ctx->scriptArgCount ||
        !vmIsPlainNumber(args[0].type) || !vmIsPlainNumber(args[1].type))
        return false;
    s->arg0 = args[0];
    s->arg1 = args[1];
    const RValue* edges = UtFlames_slot(global, a[7]);
    if (edges == nullptr) return false;
    RValue u;
    AOT_SET_INT(&u, 2, GML_TYPE_INT16);
    s->b2 = aotArrayFastCell(ctx, edges, &u);
    AOT_SET_INT(&u, 3, GML_TYPE_INT16);
    s->b3 = aotArrayFastCell(ctx, edges, &u);
    if (s->b2 == nullptr || s->b3 == nullptr || !vmIsPlainNumber(s->b2->type) || !vmIsPlainNumber(s->b3->type)) return false;
    Instance* lb = VM_findInstanceByTarget(ctx, a[13]);
    Instance* rb = VM_findInstanceByTarget(ctx, a[14]);
    if (lb == nullptr || rb == nullptr || lb->objectIndex == STRUCT_OBJECT_INDEX || rb->objectIndex == STRUCT_OBJECT_INDEX)
        return false;
    // The body reads these two after its first stores; they are another instance's builtin x, which no store of the
    // script changes. Anything but a plain number here is the body's own business.
    brBuiltin(ctx, lb, a[15], &s->lbx);
    brBuiltin(ctx, rb, a[16], &s->rbx);
    return vmIsPlainNumber(s->lbx.type) && vmIsPlainNumber(s->rbx.type);
}

// A plain number's value as vmArithNumbers and the comparisons read it.
static inline GMLReal brNum(const RValue* p) {
    return p->type == RVALUE_INT32 ? (GMLReal) p->int32 : p->real;
}

// What the body's asbBin leaves when at least one operand is a real: a weak copy of its left operand holding the real
// result, typed as a variable. out may be left.
static inline void brImg(RValue* out, const RValue* left, GMLReal value) {
    RValue r = *left;
    r.ownsReference = false;
    r.real = value;
    r.type = RVALUE_REAL;
    r.gmlStackType = GML_TYPE_VARIABLE;
    *out = r;
}

// The script's work on inst on plain reals, each stored value built once: slot[i] is what the body leaves in the
// script's i-th variable, c the part draw's arguments. Nothing is written but slot and c. Returns 1 when the script
// reaches its part draw, 0 when it doesn't, -1 when a check doesn't hold (the body's business then; the bound round was
// called, which changes nothing): a slot that owns a reference (its store would free it), a sprite size that isn't a
// real (two int32s would add as int32s), a rounding that isn't a real. Every step then has a real operand, so every
// result is a real.
static BR_LATE int brTyped(VMContext* ctx, const BrShared* s, Instance* inst, RValue* const* p, const RValue* sw,
                           const RValue* sh, RValue* slot, RValue* c) {
    for (int32_t i = 0; 11 > i; i++) {
        if (i != 7 && p[i]->ownsReference) return -1;
    }
    if (sw->type != RVALUE_REAL || sh->type != RVALUE_REAL || sw->ownsReference || sh->ownsReference) return -1;
    RValue x, y, zero;
    AOT_SET_REAL(&x, (GMLReal) inst->x, GML_TYPE_VARIABLE);
    AOT_SET_REAL(&y, (GMLReal) inst->y, GML_TYPE_VARIABLE);
    AOT_SET_INT(&zero, 0, GML_TYPE_INT16);
    coerceIntStoreToRealInPlace(&zero, GML_TYPE_INT32);
    // 0000-0050
    slot[0] = zero;
    slot[1] = zero;
    slot[2] = *sw;
    slot[3] = *sh;
    vmWeakCopyInto(&slot[4], &s->arg0);
    vmWeakCopyInto(&slot[5], &s->arg1);
    GMLReal xv = x.real, yv = y.real, ox = brNum(&slot[4]), oy = brNum(&slot[5]);
    // 0058-0120: the four overhangs
    brImg(&slot[6], &s->lbx, ((brNum(&s->lbx) - xv) + (GMLReal) 1) - ox);
    brImg(&slot[8], s->b2, ((brNum(s->b2) - yv) + (GMLReal) 1) - oy);
    brImg(&slot[9], &x, ((xv + sw->real) - brNum(&s->rbx)) - (GMLReal) 1);
    brImg(&slot[10], &y, ((yv + sh->real) - brNum(s->b3)) - (GMLReal) 1);
    // 0128-01E0: the trims
    for (int32_t i = 0; 4 > i; i++) {
        const RValue* q = &slot[i == 0 ? 6 : i + 7];
        if (!brPositive(q)) continue;
        brImg(&slot[i], &slot[i], 2 > i ? slot[i].real + q->real : slot[i].real - q->real);
    }
    // 01E8-0240: the roundings, the bound builtin on a weak copy as the body calls it (width, height, left, top)
    for (int32_t i = 0; 4 > i; i++) {
        int32_t which = (i + 2) & 3;
        RValue arg;
        vmWeakCopyInto(&arg, &slot[which]);
        ctx->ip = 0x1F8u + 0x18u * (uint32_t) i;
        RValue r = s->round(ctx, &arg, 1);
        r.gmlStackType = GML_TYPE_VARIABLE;
        if (r.type != RVALUE_REAL || r.ownsReference) return -1;
        slot[which] = r;
    }
    // 0248-02C4: the tests
    RValue t;
    brImg(&t, &slot[2], slot[2].real + ox);
    if (!brPositive(&t)) return 0;
    brImg(&t, &slot[3], slot[3].real + oy);
    if (!brPositive(&t) || !brLess(&slot[0], &slot[2]) || !brLess(&slot[1], &slot[3])) return 0;
    // 02C8-0370: the part draw's arguments
    brImg(&c[7], &y, (yv + slot[1].real) - oy);
    brImg(&c[6], &x, (xv + slot[0].real) - ox);
    brImg(&c[5], &slot[3], (slot[3].real - slot[1].real) + oy);
    brImg(&c[4], &slot[2], (slot[2].real - slot[0].real) + ox);
    vmWeakCopyInto(&c[3], &slot[1]);
    vmWeakCopyInto(&c[2], &slot[0]);
    AOT_SET_REAL(&c[1], (GMLReal) inst->imageIndex, GML_TYPE_VARIABLE);
    AOT_SET_REAL(&c[0], (GMLReal) inst->spriteIndex, GML_TYPE_VARIABLE);
    return 1;
}

// The script's work on inst short of its part draw: its ten variables stored, the draw's arguments in e. False, with
// nothing stored (the variables may have been made), when the sprite's size isn't a plain number or brTyped refuses.
static BR_LATE bool brCompute(VMContext* ctx, const BrShared* s, Instance* inst, BrEntry* e) {
    const int32_t* a = s->a;
    RValue* p[11];
    bool missing = false;
    for (int32_t i = 0; 11 > i; i++) {
        if (i == 7) continue;
        p[i] = UtFlames_slot(inst, a[i]);
        if (p[i] == nullptr) missing = true;
    }
    if (missing) {
        // SansSpawn_borderFirst's work: its checks are brShared's (and more), the sprite's size is read first, so a
        // call the body would send on is sent on with nothing made.
        if (inst->objectIndex == STRUCT_OBJECT_INDEX) return false;
        RValue w, h;
        brBuiltin(ctx, inst, a[17], &w);
        brBuiltin(ctx, inst, a[18], &h);
        if (!vmIsPlainNumber(w.type) || !vmIsPlainNumber(h.type)) return false;
        for (int32_t i = 0; 11 > i; i++) {
            if (i != 7) IntRValueHashMap_getOrInsertUndefined(&inst->selfVars, a[i]);
        }
        for (int32_t i = 0; 11 > i; i++) {
            if (i == 7) continue;
            p[i] = UtFlames_slot(inst, a[i]);
            if (p[i] == nullptr) return false;
        }
        br->made++;
    }
    RValue sw, sh;
    brBuiltin(ctx, inst, a[17], &sw);
    brBuiltin(ctx, inst, a[18], &sh);
    if (!vmIsPlainNumber(sw.type) || !vmIsPlainNumber(sh.type)) return false;
    RValue slot[11];
    int typed = brTyped(ctx, s, inst, p, &sw, &sh, slot, e->c);
    if (0 > typed) {
        br->toBody++;
        return false;
    }
    for (int32_t i = 0; 11 > i; i++) {
        if (i != 7) *p[i] = slot[i];
    }
    e->draw = (uint8_t) typed;
    e->drawn = 0;
    return true;
}

// The body's part draw, with the arguments brCompute left.
static BR_LATE void brDraw(VMContext* ctx, BuiltinFunc part, BrEntry* e) {
    RValue c[8];
    memcpy(c, e->c, sizeof(c));
    ctx->ip = 0x370;
    RValue r = part(ctx, c, 8);
    if (r.ownsReference) RValue_free(&r);
}

static inline bool brSameValue(const RValue* p, const RValue* q) {
    return p->type == q->type && (p->type == RVALUE_INT32 ? p->int32 == q->int32 : aotDoubleBits(p->real) == aotDoubleBits(q->real));
}

static BR_LATE void brLog(const Runner* runner) {
    br->logged = runner->frameCount;
    logInfo(brWallsMessage, (int) runner->frameCount, (unsigned long) br->runs, (unsigned long) br->ahead,
            (unsigned long) br->longest, (unsigned long) br->runDraws, (unsigned long) br->skips, (unsigned long) br->single,
            (unsigned long) br->body, (unsigned long) br->toBody, (unsigned long) br->cuts, (unsigned long) br->faults,
            (unsigned long) br->made, (unsigned long) br->stopCopy, (unsigned long) br->stopCap,
            (unsigned long) br->stopKind, (unsigned long) br->stopWall);
}

// The run's walls after the first: the drawables after inst's that are instances of its object, while its own Draw
// event is the script's only caller there. Each one's values are worked out. The run ends at the first drawable that
// is not one of them; every other stop is counted (the walls line).
static BR_LATE void brGather(VMContext* ctx, Runner* runner, const BrShared* s, Instance* inst) {
    const Drawable* list = runner->cachedDrawables;
    int32_t count = (int32_t) arrlen(list), at = -1;
    for (int32_t i = 0; count > i; i++) {
        if (list[i].type == DRAWABLE_INSTANCE && list[i].instance == inst) {
            at = i;
            break;
        }
    }
    for (int32_t j = at + 1; at >= 0 && count > j; j++) {
        const Drawable* d = &list[j];
        if (d->type != DRAWABLE_INSTANCE || d->layerOrder != 0 || d->objectIndex != inst->objectIndex || UTSW_IS_SPAN(d)) break;
        if (br->n == BR_RUN_MAX) { // another wall follows: it takes its own call
            br->stopCap++;
            break;
        }
#ifdef CTRPORT_M0B
        if (CtrM0b_lingerDue && CtrM0b_lingerFirst(runner, d)) {
            br->stopCopy++;
            break;
        }
#endif
        Instance* q = d->instance;
        if (q->objectIndex != inst->objectIndex) break;
        if (q->persistent != inst->persistent || q->layer != inst->layer) {
            br->stopKind++;
            break;
        }
        if (!q->active || !q->visible) continue; // the loop passes these by
        BrEntry* e = &br->e[br->n];
        if (!brCompute(ctx, s, q, e)) {
            br->stopWall++;
            break;
        }
        e->inst = q;
        e->depth = d->depth;
        br->n++;
    }
}

RValue BorderRun_borderDraw(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) {
    const Instance* cursor = brCursor; // the loop's turn, taken by this call whatever it is
    brCursor = nullptr;
    if (!brReady()) return __real_UtFlames_borderDraw(ctx, k, generated, a);
    Runner* runner = ctx->runner;
    Instance* inst = (Instance*) ctx->currentInstance;
    const RValue* args = ctx->scriptArgs;
    br->calls++;
    // The run's next wall: its values are stored, its draw made here or made already.
    if (br->n > br->at) {
        BrEntry* e = &br->e[br->at];
        if (e->inst == inst && runner != nullptr && br->frame == runner->frameCount && br->calls == br->call0 + br->at &&
            br->script == ctx->currentCodeIndex && args != nullptr && ctx->scriptArgCount >= 2 &&
            brSameValue(&args[0], &br->arg0) && brSameValue(&args[1], &br->arg1)) {
            br->at++;
            if (e->draw != 0 && e->drawn == 0) brDraw(ctx, br->part, e);
            ctx->ip = e->draw != 0 ? 0x370 : 0x240;
            return aotx_scriptFallthroughReturnValue(ctx);
        }
        // Not the call the run was made for: the run is cut short. A wall the run drew whose own call never came is a
        // fault (counted and logged): its draw was made and its event's would be made again.
        br->cuts++;
        for (uint32_t j = br->at; br->n > j; j++) {
            if (br->e[j].drawn != 0) br->faults++;
        }
        br->n = br->at = 0;
        BorderRun_skipOn = false;
    }
    BrShared s;
    BrEntry* first = &br->e[0];
    if (!brShared(ctx, a, &s) || !brCompute(ctx, &s, inst, first)) {
        br->body++;
        return __real_UtFlames_borderDraw(ctx, k, generated, a);
    }
    first->inst = inst;
    br->n = 1;
    br->at = 1;
    br->script = ctx->currentCodeIndex;
    br->part = s.part;
    br->arg0 = s.arg0;
    br->arg1 = s.arg1;
    br->call0 = br->calls;
    br->frame = runner != nullptr ? runner->frameCount : -1;
    if (runner != nullptr && !runner->drawSkip.active && cursor == inst && ctx->currentEventType == EVENT_DRAW &&
        ctx->currentEventSubtype == DRAW_NORMAL && ctx->currentEventObjectIndex == inst->objectIndex &&
        brListed(inst->objectIndex)) {
        brGather(ctx, runner, &s, inst);
    }
    if (first->draw != 0) brDraw(ctx, s.part, first);
    if (br->n > 1) {
        br->runs++;
        br->ahead += br->n - 1;
        if (br->n > br->longest) br->longest = br->n;
        int32_t depth = runner->drawDepth;
        for (uint32_t j = 1; br->n > j; j++) {
            BrEntry* e = &br->e[j];
            ctx->currentInstance = e->inst;
            runner->drawDepth = e->depth;
            if (e->draw != 0) brDraw(ctx, s.part, e);
            e->drawn = 1;
            br->runDraws++;
        }
        ctx->currentInstance = inst;
        runner->drawDepth = depth;
        BorderRun_skipOn = true;
    } else {
        br->single++;
    }
    if (runner != nullptr && runner->frameCount - br->logged >= BR_LOG_FRAMES) brLog(runner);
    ctx->ip = first->draw != 0 ? 0x370 : 0x240;
    return aotx_scriptFallthroughReturnValue(ctx);
}

// The run's next wall (BorderRun_skipInstance with the skip flag on): true when the loop passes it by, its event's work
// done, while no plain run is on and the object is the loop's noRunObject (the wall's own path through the loop would
// then change none of the loop's state). Anything else is the loop's own business (a wall whose event then comes here).
static BR_LATE bool brSkipNext(struct Runner* runner, const struct Instance* inst, bool plainRun, int32_t noRunObject) {
    if (plainRun || noRunObject != inst->objectIndex) return false;
    if (br == nullptr || br->at >= br->n || br->frame != runner->frameCount || runner->drawSkip.active) {
        BorderRun_skipOn = false;
        return false;
    }
    BrEntry* e = &br->e[br->at];
    if (e->inst != inst || e->drawn == 0) return false;
    br->at++;
    br->calls++; // the call that now never comes: the next wall's call is still the run's next
    br->skips++;
    if (br->at == br->n) BorderRun_skipOn = false;
    return true;
}

// utkDrawRoom's BORDER_RUN_SKIP (z_borderrun.h): inst is the active visible instance the loop is about to dispatch on
// its own. True when the loop passes it by: dskip's star (brDskip), or the run's next wall (brSkipNext). Otherwise the
// loop dispatches it: it is the cursor, so its Draw event's call may make a run. With no run on, two tests and a store.
BR_LATE bool BorderRun_skipInstance(struct Runner* runner, const struct Instance* inst, bool plainRun, int32_t noRunObject) {
    if (brDskip(inst)) return true;
    if (BorderRun_skipOn && brSkipNext(runner, inst, plainRun, noRunObject)) return true;
    brCursor = inst;
    return false;
}

#endif
#endif

#if !defined(BR_RUN)
// No run in this build (tracing, stress, or no UNDERTALE AOT): the loop passes only dskip's star by.
bool BorderRun_skipInstance(struct Runner* runner, const struct Instance* inst, bool plainRun, int32_t noRunObject) {
    (void) runner;
    (void) plainRun;
    (void) noRunObject;
    return brDskip(inst);
}
#endif
