// UNDERTALE's Omega Flowey vine burst: the vine's Create without its four sound script calls'
// frames, and the burst's sound calls made together after the burst's creation loop.
//
// In the final fight, the master's user event 9 makes 30 vines in one step (repeat (30) { m = instance_create(...,
// the vine object); with (m) { ... } }), the last code of that branch. Each vine's Create sets six variables and then
// calls stop(A), play(A), stop(B), play(B), scripts that only call audio_stop_sound(argument0) and
// audio_play_sound(argument0, 80, 0). On the Old 3DS that step is the scene's heaviest: each create runs the
// creation code, two event dispatches, the Create, four script frames, four builtins and the audio code, far more
// code than the 16 KB instruction cache holds, so every create misses it again (the same sound call costs 2.3-3.4x
// more right after the creation code than after another sound call).
//
// tools/aot/gmlaot.py binds both code entries here only when their bytecode is exactly the shape in UTF_NATIVE (the
// FNV-1a digest of their full tokens: every instruction, constant and variable), through small wrappers (aotu_<k>)
// that pass the generated function and the operands.
//  - UtBurst_vineCreate makes the six stores as the generated function does (the same values and types, through the
//    same site function or the Pop fast path's result), then calls the two builtins the scripts call, with the
//    arguments the scripts pass, in the same order. Each script is exactly that call: on UNDERTALE Old
//    (UTBURST_BOUND) gmlaot.py checks it at build time and the body checks that the script's code runs as the
//    function generated from that checked code (aotBind matched it: name, place, the digest of every byte, every
//    variable and function reference); elsewhere the body checks the script's words once per data.win. Nothing
//    else runs in a script frame: the scripts have no locals, and their results are dropped. Scripts that aren't
//    exactly those calls (or not proven so) run the generated function instead, before any store; so does a self
//    variable the Pop fast path wouldn't take (the stores before it store the same constants again).
//  - UtBurst_masterBatch runs the master's event with the vines' sound calls held: each vine's Create counts itself
//    instead of calling, and when the event returns, the held calls are made in their order (stop A, play A, stop B,
//    play B, a vine at a time). Between the first held call and the event's end only the creation loop runs, which
//    makes no sound call and reads no sound state (instance_create of the vine, whose Create is the only event it
//    runs, the with block's variable writes, random and point_direction); any other path (a Create that falls back,
//    a store's site that hands over to the interpreter) makes the held calls first.
//    With 3 or more vines held, every play of the batch is left for the frame's audio update to start
//    (CtrAudio_burstDeferAll, flowend's burst deferral from the batch's first play): the plays that would have started
//    at once are a vine's first two, each stopped by the next vine's stops of the same sound inside the same batch.
//  - UtBurst_vineLoop runs that creation loop itself (burst469 measured it on the Old 3DS: about 1.2 ms off each
//    30-vine birth Step). gmlaot.py puts its call at the loop's head in the master's generated function, and the
//    master's wrapper passes the loop's operands to UtBurst_masterBatch, which keeps them for the loop while the event
//    runs. Each iteration makes the generated code's calls (random, instance_create, whose Create runs as before,
//    point_direction), builtin writes and reads, and slot stores, in the same order, with the same values and types.
//    What it can't do the generated code does: the whole loop when a check fails before the first iteration, and the
//    rest of an iteration in the interpreter (the generated code's own way out there) when instance_create leaves the
//    stack elsewhere or m isn't an instance id; no call is made twice.
//  - UtBurst_vineHit returns at once from the vine's collision with the heart (30 a Step while the vines live) when
//    neither that event nor its parent's, which event_inherited runs, can have an effect (see there).
//
// All code is in .text.utburst_late (platform/3ds/late_reserve.ld places it for a frozen link; UNDERTALE's default
// plain-S link has no fixed addresses). UNDERTALE only, and only builds with generated code (the
// bodies are only bound from there).
#include "wad_versions.h"

#if defined(ENABLE_WAD16) && defined(CTRPORT_AOT) && defined(__GNUC__)

#include "aot/vm_aot.h"
#include "data_win.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "rvalue.h"
#include "runner.h"
#include "vm.h"
#include "vm_builtins.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if defined(__arm__) && defined(__3DS__)
#define UTB_LATE __attribute__((noinline, section(".text.utburst_late")))
#define UTB_BSS __attribute__((section(".bss.utburst_late")))
#else
#define UTB_LATE __attribute__((noinline))
#define UTB_BSS
#endif

RValue UtBurst_vineCreate(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) UTB_LATE;
RValue UtBurst_masterBatch(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) UTB_LATE;
uint32_t UtBurst_vineLoop(VMContext* ctx, int32_t top, RValue* counter) UTB_LATE;
RValue UtBurst_vineHit(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) UTB_LATE;

#if !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_VM_GML_PROFILER)

#if defined(UTBURST_BOUND)
// vm.c's late VM_aotBoundFn (UNDERTALE Old writerfront builds): the function bound to a code entry in this context,
// nullptr when none is (not looked up yet, interpreted, generated code off).
AotFn VM_aotBoundFn(VMContext* ctx, int32_t codeIndex);
#else
// z_utkill_vapor.c: a code entry's bytecode (operands patched) against a template, calls by name.
typedef struct {
    uint32_t word;
    const char* name;
} UtkillCall;
bool Utkill_codeIs(DataWin* dw, int32_t codeId, const uint32_t* words, uint32_t wordCount, const UtkillCall* calls,
                   uint32_t callCount);
#endif
// ctr_audio_system.c (UNDERTALE): the rest of this step's plays are left for the update to start.
void CtrAudio_burstDeferAll(void);

// The stop script: audio_stop_sound(argument0). The play script: audio_play_sound(argument0, 80, 0). Word 1 (and 5)
// is argument0's operand (patched), the call word is matched by the function's name.
#if !defined(UTBURST_BOUND)
static const uint32_t utbStopWords[5] = { 0xC305FFFF, 0xA0000008, 0xD9020001, 0, 0x9E050000 };
static const UtkillCall utbStopCall = { 3, "audio_stop_sound" };
static const uint32_t utbPlayWords[9] = {
    0x840F0000, 0x07520000, 0x840F0050, 0x07520000, 0xC305FFFF, 0xA0000008, 0xD9020003, 0, 0x9E050000,
};
static const UtkillCall utbPlayCall = { 7, "audio_play_sound" };
#endif
static const union {
    uint64_t u;
    double d;
} utbTenth = { 0x3FB999999999999AULL }; // the Push.d at 000C: 0.1

#if !defined(UTBURST_BOUND)
static const DataWin* utbDw UTB_BSS;   // the data.win the checks below are for
#endif
static BuiltinFunc utbStop UTB_BSS;    // audio_stop_sound, when the stop script is exactly the call above; else nullptr
static BuiltinFunc utbPlay UTB_BSS;    // audio_play_sound, likewise
static uint8_t utbBatch UTB_BSS;       // the master's event is running: vines hold their sound calls
static uint16_t utbHeld UTB_BSS;       // vines held
static int32_t utbHeldA UTB_BSS;       // their sounds (the binding's constants: the same for every vine)
static int32_t utbHeldB UTB_BSS;
static const int32_t* utbLoopOps UTB_BSS; // the master's operands while UtBurst_masterBatch runs it, else nullptr

#if !defined(UTBURST_BOUND)
// The builtin a script that is exactly `words` calls, or nullptr (also when the function isn't a script).
static BuiltinFunc utbScriptBuiltin(VMContext* ctx, int32_t fn, const uint32_t* words, uint32_t count,
                                    const UtkillCall* call) UTB_LATE;
static BuiltinFunc utbScriptBuiltin(VMContext* ctx, int32_t fn, const uint32_t* words, uint32_t count,
                                    const UtkillCall* call) {
    DataWin* dw = ctx->dataWin;
    FuncCallCache* fc = &ctx->funcCallCache[fn];
    int32_t code = fc->scriptCodeIndex;
    if (fc->builtin != nullptr || !Utkill_codeIs(dw, code, words, count, call, 1)) return nullptr;
    uint32_t w;
    memcpy(&w, DataWin_codeBytes(dw, &dw->code.entries[code]) + 4 * call->word, sizeof w);
    return (BuiltinFunc) ctx->funcCallCache[w].builtin;
}
#endif

// builtin(s) or builtin(s, 80, 0), as handleCall makes the scripts' calls: the arguments in call order (argument0,
// then the play script's 80 and 0: each Push.i, Conv.i.v, an int32 typed Variable), the result freed.
static void utbCall(VMContext* ctx, BuiltinFunc f, int32_t s, int32_t argc) UTB_LATE;
static void utbCall(VMContext* ctx, BuiltinFunc f, int32_t s, int32_t argc) {
    RValue args[3];
    AOT_SET_INT(&args[0], s, GML_TYPE_VARIABLE);
    AOT_SET_INT(&args[1], 80, GML_TYPE_VARIABLE);
    AOT_SET_INT(&args[2], 0, GML_TYPE_VARIABLE);
    RValue r = f(ctx, args, argc);
    if (r.ownsReference) aotFreeCopy(&r);
}

// The held vines' calls, in their order: each vine's stop(A), play(A), stop(B), play(B).
static void utbFlush(VMContext* ctx) UTB_LATE;
static void utbFlush(VMContext* ctx) {
    uint32_t n = utbHeld;
    if (n == 0) return;
    utbHeld = 0;
#if !defined(UTBURST_NO_D1)
    if (n >= 3) CtrAudio_burstDeferAll();
#endif
    for (; n != 0; n--)
        for (int j = 0; 2 > j; j++) {
            int32_t s = j == 0 ? utbHeldA : utbHeldB;
            utbCall(ctx, utbStop, s, 1);
            utbCall(ctx, utbPlay, s, 3);
        }
}
#endif

// a: con, saved, memorymode and active's IDs; the stop and play scripts' function indices; the two sounds (the
// PushI.i16 at 0050 and 0078); the operand words of the Pops at 0004 (visible) and 0018 (image_xscale); the functions
// the stop and play scripts' table entries bind (gmlaot.py checked those scripts' code; nullptr: none generated) and
// the builtins the scripts call (used with UTBURST_BOUND only).
RValue UtBurst_vineCreate(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) {
#if defined(ENABLE_VM_TRACING) || defined(CTRPORT_AOT_STRESS) || defined(ENABLE_VM_GML_PROFILER) || \
    defined(UTBURST_FORCE_FALLBACK)
    (void) k;
    (void) a;
#if defined(UTBURST_FORCE_FALLBACK) && !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && \
    !defined(ENABLE_VM_GML_PROFILER)
    utbFlush(ctx);
#endif
    return generated(ctx);
#else
#if defined(UTBURST_BOUND)
    // Each call runs a script (no builtin of its name), and that script's code runs as the function generated from
    // the code gmlaot.py checked; then the builtins it calls. Checked at every create: a binding can change.
    BuiltinFunc f[2];
    for (int j = 0; 2 > j; j++) {
        const FuncCallCache* fc = &ctx->funcCallCache[a[4 + j]];
        AotFn want = (AotFn) (intptr_t) a[10 + j];
        if (fc->builtin != nullptr || want == nullptr || VM_aotBoundFn(ctx, fc->scriptCodeIndex) != want
            || (f[j] = (BuiltinFunc) ctx->funcCallCache[a[12 + j]].builtin) == nullptr) {
            utbFlush(ctx); // with the held vines' builtins, checked when they were held
            return generated(ctx);
        }
    }
    utbStop = f[0];
    utbPlay = f[1];
#else
    if (utbDw != ctx->dataWin) {
        utbDw = ctx->dataWin;
        utbStop = utbScriptBuiltin(ctx, a[4], utbStopWords, 5, &utbStopCall);
        utbPlay = utbScriptBuiltin(ctx, a[5], utbPlayWords, 9, &utbPlayCall);
    }
    if (utbStop == nullptr || utbPlay == nullptr) {
        utbFlush(ctx);
        return generated(ctx);
    }
#endif
    // The six stores as the generated function makes them. visible = 0 and image_xscale = 0.1 (PushI.i16 / Push.d
    // into the slot at the stack top, Pop.v.i / Pop.v.d) through their sites. con, saved, memorymode = 0 and
    // active = 1 as the Pop fast path stores them (aotPopVarFast: the int stored as a real by
    // coerceIntStoreToRealInPlace, then storeStackValueIntoSlot, a plain copy over a slot that owns nothing).
    const int32_t B = ctx->stack.top;
    RValue* S = &ctx->stack.slots[B];
    for (int i = 0; 2 > i; i++) {
        uint32_t type2 = GML_TYPE_INT32;
        if (i != 0) {
            type2 = GML_TYPE_DOUBLE;
            AOT_SET_REAL(S, (GMLReal) utbTenth.d, GML_TYPE_DOUBLE);
        } else {
            AOT_SET_INT(S, 0, GML_TYPE_INT16);
        }
        uint32_t ip = aotSitePopVar(ctx, B + 1, (uint32_t) ((i != 0 ? 0x18 : 0x04) >> 2) | (type2 << 28), (uint32_t) a[8 + i]);
        if (ip != 0) {
            utbFlush(ctx);
            return aotDeopt(ctx, k, ip);
        }
    }
    Instance* self = (Instance*) ctx->currentInstance;
    for (int i = 0; 4 > i; i++) {
        // vmScopeVarWriteSlot's lookup (IntRValueHashMap_getOrInsertUndefinedFast's result, out of line)
        RValue* dst = self != nullptr ? IntRValueHashMap_getOrInsertUndefined(&self->selfVars, a[i]) : nullptr;
        if (dst == nullptr || dst->ownsReference) {
            utbFlush(ctx);
            return generated(ctx);
        }
        AOT_SET_REAL(dst, (GMLReal) (i == 3), GML_TYPE_DOUBLE);
    }
    // Held in the master's event, else made at once (a single vine: no deferral).
    utbHeldA = a[6];
    utbHeldB = a[7];
    utbHeld++;
    if (!utbBatch) utbFlush(ctx);
    return aotx_scriptFallthroughReturnValue(ctx);
#endif
}

// The master's user event 9 with the vines' sound calls held until it returns, and the creation loop's operands kept
// for UtBurst_vineLoop meanwhile (a: see there; an inner call's are the same, so the outer one's stay).
RValue UtBurst_masterBatch(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) {
    (void) k;
    (void) a;
#if defined(ENABLE_VM_TRACING) || defined(CTRPORT_AOT_STRESS) || defined(ENABLE_VM_GML_PROFILER) || \
    defined(UTBURST_NO_BATCH)
    return generated(ctx);
#else
    if (utbBatch) return generated(ctx); // inside an outer one, which makes the calls
    utbBatch = 1;
    utbLoopOps = a;
    RValue r = generated(ctx);
    utbLoopOps = nullptr;
    utbBatch = 0;
    utbFlush(ctx);
    return r;
#endif
}

// The vine's collision with the heart, `if (active == 1 && image_alpha > 0.3) event_inherited()`, the entries gmlaot.py
// binds here by their digest (the vine's, and an eye shot's of the same fight: the same code, the same parent). Its
// own code only reads (active is a real: no missing-variable path). event_inherited runs the same event of the event
// owner's parent, the code entry the runner's table resolves (as builtin_event_inherited and
// Runner_executeEventFromObject find it). gmlaot.py checked that entry, the vine parent's
// Collision with the heart: `if (global.my_inv < 0) { ... }` and nothing after the block, and passes its index. When
// the table resolves exactly that entry, its bytecode as the VM runs it still starts PushGlb.v my_inv; PushI.i16 0;
// Cmp.i.v LT; Bf to the entry's end, and global.my_inv is a real >= 0 (so not less than 0, with or without the
// comparison's epsilon), neither event can have an effect, whichever way the vine's test goes: the call returns at
// once. Anything else (my_inv < 0, the damage path; NaN, another type, a missing variable; another parent, entry or
// shape) runs the generated function, before any effect. Everything is read from the live context, table and
// bytecode on each call, so nothing outlives a data.win or a table rebuild; the check itself writes nothing and loads
// nothing. Builds that observe each code run (tracing, stress, profiler, the recorders and the dual event marker)
// always run the generated function.
// a: active's ID, the parent entry's code index and my_inv's ID (-1 when gmlaot.py's check of the parent failed).
#if !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_VM_GML_PROFILER) && \
    !defined(ENABLE_M0REC) && !defined(CTRPORT_ROOMPLAN_RECORDER) && !defined(COMPOSE_EVENT_DUAL)
static bool utbHitInert(VMContext* ctx, const int32_t* a) UTB_LATE;
static bool utbHitInert(VMContext* ctx, const int32_t* a) {
    DataWin* dw = ctx->dataWin;
    int32_t owner = ctx->currentEventObjectIndex;
    if (ctx->traceEventInherited || 0 > a[1] || (uint32_t) owner >= dw->objt.count) return false;
    // The parent's entry as event_inherited finds it (no slot, no parent, or a parent out of the table: -1).
    Runner* runner = ctx->runner;
    int32_t slot = EventSlotMap_lookup(&runner->eventSlotMap, ctx->currentEventType, ctx->currentEventSubtype);
    if (ResolvedEventTable_lookup(&runner->eventTable, dw->objt.objects[owner].parentId, slot, nullptr) != a[1])
        return false;
    CodeEntry* code = &dw->code.entries[a[1]];
    if (code->offset != 0 || 20 > code->length || (code->length & 3) != 0) return false;
    // The bytecode as the VM runs it, only when loaded (DataWin_codeBytes): a read from file here would be one the
    // event itself may not make (the vine's test false, the parent's code never run).
    const uint8_t* b = code->bytecode;
    if (b == nullptr) return false;
    uint32_t w[5];
    memcpy(w, b, sizeof w);
    uint32_t var = w[1] & 0x07FFFFFF;
    if (w[0] != 0xC205FFFBu || ((w[1] >> 24) & 0xF8) != VARTYPE_NORMAL || var >= dw->vari.variableCount ||
        dw->vari.variables[var].varID != a[2] || w[2] != 0x840F0000u || w[3] != 0x15520100u ||
        w[4] != (0xB8000000u | ((code->length - 16) >> 2)))
        return false;
    const RValue* active = vmScopeVarSlot(ctx, INSTANCE_SELF, a[0]);
    const RValue* inv = vmScopeVarSlot(ctx, INSTANCE_GLOBAL, a[2]);
    return active != nullptr && active->type == RVALUE_REAL && inv != nullptr && inv->type == RVALUE_REAL &&
           inv->real >= 0;
}
#endif

RValue UtBurst_vineHit(VMContext* ctx, uint32_t k, AotFn generated, const int32_t* a) {
    (void) k;
#if defined(ENABLE_VM_TRACING) || defined(CTRPORT_AOT_STRESS) || defined(ENABLE_VM_GML_PROFILER) || \
    defined(ENABLE_M0REC) || defined(CTRPORT_ROOMPLAN_RECORDER) || defined(COMPOSE_EVENT_DUAL)
    (void) a;
    return generated(ctx);
#else
    if (utbHitInert(ctx, a)) return aotx_scriptFallthroughReturnValue(ctx);
    return generated(ctx);
#endif
}

// The master's creation loop (bytecode 024C..0358 of the entry gmlaot.py binds to UtBurst_masterBatch):
//   30 times: create a vine at a random x from 110 up to 510, y 200, keep its id in m, and on that vine set
//   visible, image_xscale, image_yscale and image_alpha to 1 and depth to 12; set xx and yy to the heart's x and y,
//   each plus 8; then set direction to the angle from the vine's position to (xx, yy), and image_angle to that
//   direction.
// called from the generated function at the loop's head (depth 1: the count at S[0], counter, and top = B + 1).
// Returns 0 when it ran every iteration left (the count is then 0, as the generated loop leaves it); 1, changing
// nothing, when the generated loop is to run them (no operands: not in UtBurst_masterBatch; a count that isn't an
// int32; a function no longer a builtin; an operand that isn't what the digest pinned); or the address the
// interpreter carries on from, with the stack, the count and ctx->ip as the generated code would leave them there.
// a: instance_create's, random's and point_direction's function indices; the vine and heart objects (the PushI.i16 at
// 024C, the instance type of the Push.v at 02D0); m's, xx's and yy's IDs; the operand words of the Pops at 0298, 02A4,
// 02B0, 02BC, 02C8 (visible, image_xscale, image_yscale, image_alpha, depth), 0328 (direction), 0338 (image_angle) and
// of the Pushes at 02D0 and 02E8 (heart.x, heart.y).
//
// Each step as the generated code makes it:
//  - the calls through the same table entries with the same arguments: random(400) (Push.i, Conv.i.v: an int32
//    typed Variable) at ip 0270 (aotCallBuiltin's call); instance_create at ip 027C with handleCall's stack (the
//    count only) and arguments (the Add.v.i of 110 and random's result, typed Int32; 200 and the vine, typed
//    Variable), its result typed Variable; point_direction at ip 0328 (x and y as AOT_SELF_FIELD reads them, xx and
//    yy as weak copies of their slots, typed Variable), its result typed Variable;
//  - the Adds as AOT_ADD / AOT_ADD_K: vmArithNumbers, else the interpreter's handler;
//  - m, xx and yy stored into self's slots (found, else inserted) as AOT_CSTORE_T does (Pop.v.v: no coercion);
//  - with (m) as handlePushEnv takes an instance id: skipped when no active instance has it (noone included); self
//    the vine and other the master inside; the env frame's save and restore without the frame;
//  - the builtin writes as aotPopVarSlow makes them for self (VMBuiltins_setVariable with no array index): the
//    Pop.v.i's int stored as a real (coerceIntStoreToReal), direction's and image_angle's values as they are;
//  - heart.x and heart.y as resolveVariableRead reads a builtin through an object (its first active instance,
//    VMBuiltins_getVariable with ArrayAccess's index 0), else the generated code's own site (its warning and 0);
//  - image_angle's value as pushSelfBuiltinVar reads direction (VMBuiltins_getVariable, no array index).
// No step inside the with block can run GML, move the stack or set an exception, so nothing there has a way out.
#if !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && !defined(ENABLE_VM_GML_PROFILER)
static RValue utbAdd(VMContext* ctx, int32_t top, RValue a, RValue b, uint8_t resultType) UTB_LATE;
static RValue utbAdd(VMContext* ctx, int32_t top, RValue a, RValue b, uint8_t resultType) {
    if (vmArithNumbers(&a, &b, VM_ARITH_ADD, resultType)) return a;
    ctx->stack.slots[top] = a;
    ctx->stack.slots[top + 1] = b;
    ctx->stack.top = top + 2;
    aotx_handleAddSlow(ctx, resultType);
    ctx->stack.top = top;
    return ctx->stack.slots[top];
}

static RValue utbObjRead(VMContext* ctx, int32_t top, int32_t obj, const Variable* v, uint32_t addr) UTB_LATE;
static RValue utbObjRead(VMContext* ctx, int32_t top, int32_t obj, const Variable* v, uint32_t addr) {
    Instance* inst = VM_findInstanceByTarget(ctx, obj);
    if (inst != nullptr && inst->objectIndex != STRUCT_OBJECT_INDEX) {
        RValue r = VMBuiltins_getVariable(ctx, inst, v->builtinVarId, v->name, 0);
        r.gmlStackType = GML_TYPE_VARIABLE;
        return r;
    }
    (void) aotSitePush(ctx, top, AOT_SITE_WORD(addr, 8, 1, 2)); // pushes one value, whatever it reads
    ctx->stack.top = top;
    return ctx->stack.slots[top];
}

static RValue* utbSlot(VMContext* ctx, int32_t varID) UTB_LATE;
static RValue* utbSlot(VMContext* ctx, int32_t varID) {
    RValue* p = aotSlotFind(ctx, INSTANCE_SELF, varID);
    return p != nullptr ? p : aotSlotWrite(ctx, INSTANCE_SELF, varID); // self is an instance: never nullptr
}

uint32_t UtBurst_vineLoop(VMContext* ctx, int32_t top, RValue* counter) {
    const int32_t* a = utbLoopOps;
    if (a == nullptr || counter->type != RVALUE_INT32) return 1;
    DataWin* dw = ctx->dataWin;
    Instance* master = (Instance*) ctx->currentInstance;
    BuiltinFunc fCreate = (BuiltinFunc) ctx->funcCallCache[a[0]].builtin;
    BuiltinFunc fRandom = (BuiltinFunc) ctx->funcCallCache[a[1]].builtin;
    BuiltinFunc fDirection = (BuiltinFunc) ctx->funcCallCache[a[2]].builtin;
    if (master == nullptr || master->objectIndex == STRUCT_OBJECT_INDEX || fCreate == nullptr || fRandom == nullptr ||
        fDirection == nullptr || dw->objt.count <= (uint32_t) a[3] || 0 > (a[5] | a[6] | a[7]))
        return 1;
    const Variable* v[9];
    for (int i = 0; 9 > i; i++) {
        uint32_t ref = (uint32_t) a[8 + i];
        if (((ref >> 24) & 0xF8u) != VARTYPE_NORMAL || dw->vari.variableCount <= (ref & 0x07FFFFFFu)) return 1;
        v[i] = &dw->vari.variables[ref & 0x07FFFFFFu];
        if (v[i]->varID != VARIABLE_BUILTIN) return 1;
    }
    const int32_t start = counter->int32;
    int32_t left = start;
    uint32_t out = 0;
    for (; left > 0; left--) {
        RValue args[4];
        ctx->stack.top = top;
        AOT_SET_INT(&args[0], 400, GML_TYPE_VARIABLE);
        ctx->ip = 0x270;
        RValue r = fRandom(ctx, args, 1);
        r.gmlStackType = GML_TYPE_VARIABLE;
        RValue k;
        AOT_SET_INT(&k, 110, GML_TYPE_INT16);
        args[0] = utbAdd(ctx, top, k, r, GML_TYPE_INT32);
        AOT_SET_INT(&args[1], 200, GML_TYPE_VARIABLE);
        AOT_SET_INT(&args[2], a[3], GML_TYPE_VARIABLE);
        ctx->ip = 0x27C;
        RValue id = fCreate(ctx, args, 3);
        if (args[0].ownsReference) aotFreeCopy(&args[0]);
        id.gmlStackType = GML_TYPE_VARIABLE;
        if (ctx->stack.top != top || AOT_EXCEPTION_PENDING()) {
            // The Create left the stack elsewhere: handleCall pushes the result there, and the generated code carries
            // on in the interpreter from the Pop of m.
            ctx->stack.slots[ctx->stack.top++] = id;
            out = 0x27C;
            break;
        }
        aotStoreInto(utbSlot(ctx, a[5]), &id);
        int32_t target = RValue_toInt32(id);
        if (INSTANCE_ID_BASE > target) {
            if (target == INSTANCE_NOONE) continue;
            // Self, other, all or an object: the interpreter's with, from the Push of m.
            ctx->ip = 0x284;
            out = 0x284;
            break;
        }
        Instance* vine = VM_findInstanceByTarget(ctx, target);
        if (vine == nullptr || !vine->active) continue;
        Instance* savedOther = (Instance*) ctx->otherInstance;
        ctx->otherInstance = master;
        ctx->currentInstance = vine;
        for (int i = 0; 5 > i; i++)
            VMBuiltins_setVariable(ctx, vine, v[i]->builtinVarId, v[i]->name, RValue_makeReal((GMLReal) (i == 4 ? 12 : 1)), -1);
        for (int i = 0; 2 > i; i++) {
            AOT_SET_INT(&k, 8, GML_TYPE_INT16);
            RValue s = utbAdd(ctx, top, utbObjRead(ctx, top, a[4], v[7 + i], i == 0 ? 0x2D0 : 0x2E8), k, GML_TYPE_VARIABLE);
            aotStoreInto(utbSlot(ctx, a[6 + i]), &s);
        }
        AOT_SET_REAL(&args[0], (GMLReal) vine->x, GML_TYPE_VARIABLE);
        AOT_SET_REAL(&args[1], (GMLReal) vine->y, GML_TYPE_VARIABLE);
        vmWeakCopyInto(&args[2], aotSlotFind(ctx, INSTANCE_SELF, a[6]));
        vmWeakCopyInto(&args[3], aotSlotFind(ctx, INSTANCE_SELF, a[7]));
        ctx->ip = 0x328;
        RValue dir = fDirection(ctx, args, 4);
        dir.gmlStackType = GML_TYPE_VARIABLE;
        VMBuiltins_setVariable(ctx, vine, v[5]->builtinVarId, v[5]->name, dir, -1);
        if (dir.ownsReference) aotFreeCopy(&dir);
        RValue ang = VMBuiltins_getVariable(ctx, vine, v[5]->builtinVarId, v[5]->name, -1);
        ang.gmlStackType = GML_TYPE_VARIABLE;
        VMBuiltins_setVariable(ctx, vine, v[6]->builtinVarId, v[6]->name, ang, -1);
        if (ang.ownsReference) aotFreeCopy(&ang);
        ctx->currentInstance = master;
        ctx->otherInstance = savedOther;
    }
    // The count as the generated loop's Sub.i.i leaves it (an iteration's own count while one is unfinished).
    if (left != start) AOT_SET_INT(counter, left, GML_TYPE_INT32);
    if (out == 0) ctx->ip = 0x344;
    return out;
}
#else
uint32_t UtBurst_vineLoop(VMContext* ctx, int32_t top, RValue* counter) {
    (void) ctx;
    (void) top;
    (void) counter;
    return 1;
}
#endif

#endif
