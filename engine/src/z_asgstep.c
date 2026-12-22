// HANDPORT: hand-written game logic
// asgstep (UNDERTALE only): the Step events of
// Asgore's fire bullets (helix, ember and, from hunt 9's H9-5a, the generic fire), run without the event's set-up when
// nothing can differ, and the motion trig behind them.
//
// Why: at Asgore's peaks some 250 helix bullets and 140-190 embers run their Step every frame. Each event pays for
// VM_runEventBound's set-up and tear-down (context fields, a locals block, the generated function's call) around a
// body of a dozen arithmetic steps, and every helix bullet's rectangle test reads its own box. On an Old 3DS that is
// most of the fight's Step time (6.15 -> 5.30 ms average on Old 2DS; held frames 723 -> 690 Old 2DS, 725 -> 683
// Old 3DS XL). In the fire attacks the generic fire bullets' Step is the same kind of
// cost (a prototype with a sprite cache and larger trig tables that this port omits: Fire window Step 5.754 ->
// 5.002 ms on Old 2DS).
//
// What, per bullet, inside the runner's event run (runner.c's VM_BEGIN_EVENT_RUN / VM_RUN_EVENT_IN_RUN; both wrapped
// here at link time, so runner.c and z_evguard.c keep their code). The run is begun as before (the real begin), and for
// each instance of a bound run the same steps as the bound native body (z_utflames.c's UtFlames_helixStep and
// UtFlames_emberStep, which do what the generated code does) are taken here on locals, every value through the same
// helpers (vm_fastpath.h: vmWeakCopyInto, vmArithNumbers, vmDivNumbers, vmCmpNumbers, vmCmpOrder / vmCmpHolds), or,
// when every variable is a real, the same double operations on the values directly, the same libm sin and
// cos, and the same setters' rule for x, y and the scales (store and mark the spatial grid only when the float
// changes). Everything that decides is worked out before anything is written; anything this does not take
// runs the stock event (the real VM_runEventGuarded) for that instance, from the start:
//   helix (the helix bullet's Step, 220 B of bytecode):
//       counts its timer s up by one and moves x by the sine of s over sv, times sf;
//       destroys itself once y is more than 100 below the room's height;
//       runs its user event 0 when its bounding box touches an instance of object 744 (a box test, not precise).
//     taken unless the room test holds (a destroy) or the bullet's box comes within 2 px of a candidate's box (a
//     possible hit): far boxes cannot collide, so the builtin would return noone.
//   ember (the orange ember's Step, 392 B):
//       moves size by 0.03 towards goalsize while the two are more than 0.1 apart;
//       sets both image scales to size and lowers the alpha by 0.01;
//       destroys itself once the alpha is under 0.01;
//       counts siner up by one, then moves x by its sine (over gg, times rr) and y by its cosine (over gg, times vv).
//     taken unless the fade test holds (a destroy).
//   fire (the generic fire bullet's Step, 120 B):
//       runs its user event 0 on the same box test against object 744 as the helix;
//       lowers its speed by negaspeed.
//     taken when the helix's prefilter, on the bullet's box as it is, rules the hit out; speed is then stored as the
//     setter stores it and its components computed (the wrapped body below). A possible hit, whose user event may
//     draw from the RNG or change anything, is the stock event's. Nothing about a bullet's sprite is kept from one
//     bullet to the next (a stock event's sprite_set_offset would leave a sprite cache stale).
// All three: every variable there and a plain number (int32 or real; an int32 counter stays an int32, wrapping, as
// there), nothing owned on a stored one. sin and cos come from bit-keyed memos: a slot answers only for the exact
// argument bits it was filled from by the same function, so a result is always that function's for that argument; a
// collision overwrites the slot.
//
// Motion: Instance_computeComponentsFromSpeed (the parity body, parity_motion_body.inc) is wrapped; while a bound run
// has run in the current room, the body is taken here with its cosine and sine from a memo keyed by direction's bits
// (the radians are a function of those bits alone); everywhere else the real body runs.
//
// Binding: each code entry by its name's FNV-1a 32 hash, bytecode length and the FNV-1a 64 digest of its bytecode (as
// loaded, operands patched; aotMatches' and writerfront's digest, UNDERTALE 1.08 Steam and GOG alike), exactly once
// each, the variables by the patched operands (name and self scope checked). Checked once per data.win; a refusal
// logs once and leaves every event to the stock path. Development builds count fast and stock events per room and log
// the counts once at the room's end (ASGSTEP_COUNT). All code, constants and statics in appended late sections
// (.text_asgstep, .rodata_asgstep, .bss_asgstep: platform/3ds/late_reserve.ld), so nothing that existed moves.
#include "wad_versions.h"

#if defined(ENABLE_WAD16) && defined(CTRPORT_ASGSTEP)

#include "collision.h"
#include "data_win.h"
#include "instance.h"
#include "log.h"
#include "runner.h"
#include "rvalue.h"
#include "spatial_grid.h"
#include "vm.h"
#include "vm_fastpath.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#if defined(__arm__) && defined(__3DS__)
#define AS_CODE __attribute__((noinline, section(".text_asgstep")))
#define AS_RO __attribute__((section(".rodata_asgstep")))
#define AS_BSS __attribute__((section(".bss_asgstep,\"aw\",%nobits @")))
#else
#define AS_CODE __attribute__((noinline))
#define AS_RO
#define AS_BSS
#endif

// The prefilter's margin in pixels (asgstep.md: 2 is what rounding and compatibility mode's right/bottom less one can
// add). build.sh asgstep-mutant (test builds only) makes it -4, a deliberate error the state hash must catch.
#if defined(ASGSTEP_MUTANT)
#define AS_MARGIN (-4.0)
#else
#define AS_MARGIN 2.0
#endif

void __real_VM_beginEventRunGuard(VMContext* ctx, VMEventRun* run, int32_t codeIndex, int32_t eventType, int32_t eventSubtype, int32_t ownerObjectIndex);
void __real_VM_runEventGuarded(VMContext* ctx, VMEventRun* run, Instance* instance);
void __real_Instance_computeComponentsFromSpeed(Instance* inst);
void __wrap_VM_beginEventRunGuard(VMContext* ctx, VMEventRun* run, int32_t codeIndex, int32_t eventType, int32_t eventSubtype, int32_t ownerObjectIndex) AS_CODE;
void __wrap_VM_runEventGuarded(VMContext* ctx, VMEventRun* run, Instance* instance) AS_CODE;
void __wrap_Instance_computeComponentsFromSpeed(Instance* inst) AS_CODE;

// The code entries: bytecode length, the name's FNV-1a 32 hash, the digest's low and high words.
enum { AS_HELIX, AS_EMBER, AS_FIRE };
static const uint32_t asPin[3][4] AS_RO = {{220u, 0x9369E845u, 0x165CE6AAu, 0xC885434Fu},
                                           {392u, 0x0E782A8Au, 0x5215C5D7u, 0xEC5ABE09u},
                                           {120u, 0x60577CB9u, 0xC07019DEu, 0xCA29A3D1u}};
// The variables' operand words (byte offsets in the bytecode) and their names, in the bodies' order: helix s, sv, sf;
// ember goalsize, size, siner, gg, rr, vv; fire negaspeed. The helix's object operand is the PushI.e at 0x90; the
// fire's, at 0x10, is the same object (both are in the pinned bytes), so as.object serves both rectangle tests.
static const uint16_t asVarAt[10] AS_RO = {0x04, 0x2C, 0x40, 0x04, 0x0C, 0xFC, 0x124, 0x138, 0x174, 0x68};
static const char asVarNames[] AS_RO = "s\0sv\0sf\0goalsize\0size\0siner\0gg\0rr\0vv\0negaspeed\0";
static const char asLogRefused[] AS_RO =
    "asgstep: not bound (step %d): every helix, ember and fire Step runs the stock event\n";
#if defined(ASGSTEP_COUNT)
static const char asLogBound[] AS_RO = "asgstep: bound helix=%d ember=%d fire=%d object=%d\n";
static const char asLogRoom[] AS_RO = "asgstep: room %d helix fast=%lu stock=%lu, ember fast=%lu stock=%lu, motion "
                                      "memo=%lu computed=%lu, fire fast=%lu stock=%lu\n";
// Why the stock runs ran (every fallback that fires is visible, by name, expected or not). Expected: the
// event's own branches (a possible hit, which runs event_user(0); a destroy) and a recipe that forces the stock event
// (ASGSTEP_FALLBACK). Unexpected, a warning (tools/analysis/fallback_table.json's ASGSTEP_UNEXPECTED): an input UT
// never makes (a variable missing, not a number or owning a reference), more than one SOUL candidate, or a bullet
// shape the prefilter doesn't cover (not compatibility collisions, WAD 17, turned, no sprite, sides past 2^20).
static const char asLogExpected[] AS_RO = "asgstep: room %d stock expected: possible hit %lu, destroy %lu, forced %lu\n";
static const char asLogUnexpected[] AS_RO =
    "asgstep: room %d stock UNEXPECTED: inputs %lu, candidates %lu, shape %lu (ASGSTEP_UNEXPECTED)\n";
#endif
enum { AS_W_FORCED, AS_W_HIT, AS_W_DESTROY, AS_W_INPUT, AS_W_SOULS, AS_W_SHAPE, AS_W_N };

typedef struct { uint64_t bits; double r; } AsSinSlot;
typedef struct { uint64_t bits; double s, c; } AsSinCosSlot;
typedef struct { uint32_t bits; float c, s; } AsMotionSlot;

static struct {
    const DataWin* dw;     // the data.win the lookups below are for
    int32_t code[3];       // the bound entries' indices (-1: none)
    int32_t var[10];       // the variables' IDs, asVarAt's order
    int32_t object;        // the helix's and the fire's rectangle test's object operand
    int32_t owner[3];      // the one object whose Step (STEP_NORMAL) event runs each bound entry
    int8_t bound;          // 1 bound, -1 refused (logged)
    // The run being taken here: the one most recently begun for a bound entry (see asBegin).
    const VMEventRun* run;
    uint8_t kind;          // AS_HELIX, AS_EMBER or AS_FIRE
    uint8_t soulState;     // helix and fire runs: 0 to be worked out, 1 ready, 2 more than one candidate (stock)
    Instance* soul;        // the one candidate with a box, or nullptr
    InstanceBBox soulBox;  // its box, as the builtin's Collision_hitBBox gives it
    // Rooms: active while a bound run has begun in room (the motion memo's gate).
    uint8_t active;
    int32_t room;
#if defined(ASGSTEP_COUNT)
    uint32_t count[8];     // helix fast, stock, ember fast, stock, motion memo, computed, fire fast, stock
    uint32_t why[AS_W_N];  // the stock runs by reason (all three kinds)
    uint8_t stockWhy;      // the reason the running body gave (AS_W_FORCED until one does)
#endif
} as AS_BSS;

static AsSinSlot asHelixSin[64] AS_BSS;
static AsSinCosSlot asEmberSinCos[64] AS_BSS;
static AsMotionSlot asMotion[128] AS_BSS;

#if defined(ASGSTEP_COUNT)
#define AS_COUNT(i) (as.count[(i)]++)
#define AS_NO(w) (as.stockWhy = (w), false)
#else
#define AS_COUNT(i) ((void) 0)
#define AS_NO(w) false
#endif

// Helpers are always inlined: an out-of-line copy would be emitted in .text, outside this unit's sections.
#define AS_INLINE static inline __attribute__((always_inline))

// The parity body's radians (parity_motion_body.inc), from direction alone.
AS_INLINE float asMotionRadians(float direction) {
    return (float) (((double) direction * (double) 0x1.921fb6p+1f) / 180.0);
}

// Each memo slot holds a key and that key's results from the same function. The slots start as +0's (filled here, so
// no slot ever holds a result that isn't its key's). The asm keeps GCC from merging a sin and a cos of one value into
// one sincos call, so each is the libm function the stock path calls.
static void asFillMemos(void) AS_CODE;
static void asFillMemos(void) {
    double z = 0.0, zc = 0.0;
    __asm__("" : "+w"(zc));
    const double s0 = sin(z), c0 = cos(zc);
    const float r0 = asMotionRadians(0.0f);
    double rd = (double) r0, rc = (double) r0;
    __asm__("" : "+w"(rc));
    const float ms0 = (float) sin(rd), mc0 = (float) cos(rc);
    for (int i = 0; 64 > i; i++) {
        asHelixSin[i] = (AsSinSlot) {0, s0};
        asEmberSinCos[i] = (AsSinCosSlot) {0, s0, c0};
    }
    for (int i = 0; 128 > i; i++) asMotion[i] = (AsMotionSlot) {0, mc0, ms0};
}

AS_INLINE uint64_t asBits(double x) {
    uint64_t b;
    memcpy(&b, &x, sizeof b);
    return b;
}

AS_INLINE double asSin(double x) {
    const uint64_t bits = asBits(x);
    AsSinSlot* slot = &asHelixSin[(bits * 0x9E3779B97F4A7C15ull) >> 58];
    if (slot->bits != bits) {
        slot->r = sin(x);
        slot->bits = bits;
    }
    return slot->r;
}

AS_INLINE void asSinCos(double x, double* s, double* c) {
    const uint64_t bits = asBits(x);
    AsSinCosSlot* slot = &asEmberSinCos[(bits * 0x9E3779B97F4A7C15ull) >> 58];
    if (slot->bits != bits) {
        double xc = x;
        __asm__("" : "+w"(xc));
        slot->s = sin(x);
        slot->c = cos(xc);
        slot->bits = bits;
    }
    *s = slot->s;
    *c = slot->c;
}

AS_INLINE void asNoCodes(void) {
    for (int k = 0; 3 > k; k++) as.code[k] = -1;
}

// The lookups, once per data.win: 0 when all match, else the step that didn't (for the log): an entry missing (1
// helix, 2 ember, 15 fire) or pinned twice (3), a variable (4-6), the object operand (7, 8), an owner (13 helix, 14
// ember, 16 fire).
static int32_t asCheck(DataWin* dw) AS_CODE;
static int32_t asCheck(DataWin* dw) {
    for (int k = 0; 3 > k; k++) {
        as.code[k] = -1;
        for (uint32_t i = 0; dw->code.count > i; i++) {
            CodeEntry* code = &dw->code.entries[i];
            if (code->length != asPin[k][0] || code->offset != 0 || code->name == nullptr) continue;
            uint32_t nh = 0x811C9DC5u;
            for (const char* c = code->name; *c != '\0'; c++) nh = (nh ^ (uint8_t) *c) * 0x01000193u;
            const uint8_t* bytes = nh == asPin[k][1] ? DataWin_codeBytes(dw, code) : nullptr;
            if (bytes == nullptr) continue;
            uint64_t h = 0xCBF29CE484222325ull;
            for (uint32_t j = 0; code->length > j; j++) h = (h ^ bytes[j]) * 0x100000001B3ull;
            if (h != (((uint64_t) asPin[k][3] << 32) | asPin[k][2])) continue;
            if (as.code[k] >= 0) return 3;
            as.code[k] = (int32_t) i;
        }
        if (0 > as.code[k]) return k == AS_FIRE ? 15 : 1 + k;
    }
    const char* name = asVarNames;
    for (int v = 0; 10 > v; v++, name += strlen(name) + 1) {
        CodeEntry* code = &dw->code.entries[as.code[3 > v ? AS_HELIX : 9 > v ? AS_EMBER : AS_FIRE]];
        const uint8_t* bytes = DataWin_codeBytes(dw, code);
        if (bytes == nullptr) return 4;
        uint32_t word;
        memcpy(&word, bytes + asVarAt[v], sizeof word);
        const uint32_t index = word & 0x07FFFFFFu;
        if (index >= dw->vari.variableCount) return 5;
        const Variable* var = &dw->vari.variables[index];
        if (var->instanceType != INSTANCE_SELF || 0 > var->varID || var->name == nullptr || strcmp(var->name, name) != 0)
            return 6;
        as.var[v] = var->varID;
    }
    const uint8_t* helix = DataWin_codeBytes(dw, &dw->code.entries[as.code[AS_HELIX]]);
    if (helix == nullptr) return 7;
    int16_t object;
    memcpy(&object, helix + 0x90, sizeof object);
    if (0 > object || (uint32_t) object >= dw->objt.count) return 8;
    as.object = object;
    // Each entry's one owner: the object whose Step event (STEP_NORMAL) lists it, and no other Step event of any
    // object. A run then binds only with that event's metadata (__wrap_VM_beginEventRunGuard).
    for (int k = 0; 3 > k; k++) {
        as.owner[k] = -1;
        for (uint32_t o = 0; dw->objt.count > o; o++) {
            const ObjectEventList* list = &dw->objt.objects[o].eventLists[EVENT_STEP];
            for (uint32_t e = 0; list->eventCount > e; e++) {
                const ObjectEvent* ev = &list->events[e];
                for (uint32_t a = 0; ev->actionCount > a; a++) {
                    if (ev->actions[a].codeId != as.code[k]) continue;
                    if (ev->eventSubtype != STEP_NORMAL || as.owner[k] >= 0) return k == AS_FIRE ? 16 : 13 + k;
                    as.owner[k] = (int32_t) o;
                }
            }
        }
        if (0 > as.owner[k]) return k == AS_FIRE ? 16 : 13 + k;
    }
    return 0;
}

static void asBind(DataWin* dw) AS_CODE;
static void asBind(DataWin* dw) {
    as.dw = dw;
    as.run = nullptr;
    const int32_t step = asCheck(dw);
    if (step != 0) {
        asNoCodes();
        as.bound = -1;
        logWarn(asLogRefused, (int) step);  // a warning: never dropped by the log writer (ctr_log.c postLine)
        return;
    }
    asFillMemos();
    as.bound = 1;
#if defined(ASGSTEP_COUNT)
    logInfo(asLogBound, (int) as.code[AS_HELIX], (int) as.code[AS_EMBER], (int) as.code[AS_FIRE], (int) as.object);
#endif
}

// The room a bound run last began in has ended: the counts (development builds), and the motion memo goes off.
static void asRoomEnd(void) AS_CODE;
static void asRoomEnd(void) {
#if defined(ASGSTEP_COUNT)
    logInfo(asLogRoom, (int) as.room, (unsigned long) as.count[0], (unsigned long) as.count[1],
            (unsigned long) as.count[2], (unsigned long) as.count[3], (unsigned long) as.count[4],
            (unsigned long) as.count[5], (unsigned long) as.count[6], (unsigned long) as.count[7]);
    logInfo(asLogExpected, (int) as.room, (unsigned long) as.why[AS_W_HIT], (unsigned long) as.why[AS_W_DESTROY],
            (unsigned long) as.why[AS_W_FORCED]);
    if (as.why[AS_W_INPUT] | as.why[AS_W_SOULS] | as.why[AS_W_SHAPE])
        logWarn(asLogUnexpected, (int) as.room, (unsigned long) as.why[AS_W_INPUT],
                (unsigned long) as.why[AS_W_SOULS], (unsigned long) as.why[AS_W_SHAPE]);
    memset(as.count, 0, sizeof as.count);
    memset(as.why, 0, sizeof as.why);
#endif
    as.active = 0;
}

// The candidates collision_rectangle would test for the helix's object operand: the active instances of
// instancesByObject[object] (Runner_pushInstancesForTarget's list) with a valid box (the builtin skips the others).
// Fast instances change nothing here (only their own variables, x, speed and its components, and spatial grid entry),
// so this holds until the next stock event, after which it is worked out again.
static void asSoul(Runner* runner) AS_CODE;
static void asSoul(Runner* runner) {
    Instance** list = runner->instancesByObject[as.object];
    const int32_t n = (int32_t) arrlen(list);
    as.soul = nullptr;
    as.soulState = 1;
    for (int32_t i = 0; n > i; i++) {
        Instance* other = list[i];
        if (!other->active) continue;
        InstanceBBox box = Collision_hitBBox(runner, other);
        if (!box.valid) continue;
        if (as.soul != nullptr) {
            as.soulState = 2;
            return;
        }
        as.soul = other;
        as.soulBox = box;
    }
}

AS_INLINE double asNum(const RValue* v) {
    return v->type == RVALUE_INT32 ? (double) v->int32 : v->real;
}

AS_INLINE bool asPlain(const RValue* v) {
    return v != nullptr && vmIsPlainNumber(v->type);
}

// The self variable's slot, or nullptr: IntRValueHashMap_findSlot's body (int_rvalue_hashmap.h, as z_utflames.c's
// UtFlames_slot calls it), inlined here so the bodies' nine lookups are no calls (asgstep8). Kept always inline: an
// out-of-line copy of the header's would land in .text, outside this unit's sections.
AS_INLINE RValue* asSlot(Instance* inst, int32_t varID) {
    IntRValueHashMap* map = &inst->selfVars;
    if (map->capacity == 0) return nullptr;
    IntRValueEntry* entries = map->entries;
    uint32_t mask = map->mask;
    uint32_t idx = ((uint32_t) varID * 0x9E3779B9u) & mask;
    while (true) {
        int32_t slotKey = entries[idx].key;
        if (slotKey == varID) return &entries[idx].value;
        if (slotKey == INT_RVALUE_HASHMAP_EMPTY_KEY) return nullptr;
        idx = (idx + 1) & mask;
    }
}

// The setters' rule for x, y, image_xscale and image_yscale (VMBuiltins_setVariable): a changed float is stored and
// marks the instance in the spatial grid (once marked, later marks in the same event do nothing). The mark is left out
// when the instance is already marked, active and not destroyed: SpatialGrid_markInstanceAsDirty then returns having
// done nothing (asgstep8).
AS_INLINE void asSetField(Runner* runner, Instance* inst, float* field, float value) {
    if (value != *field) {
        *field = value;
        if (!inst->spatialGridDirty || !inst->active || inst->destroyed)
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
    }
}

// The counter step both bodies share: Push.v, PushI.e 1, Add.i.v, Pop.v.v, into v from a weak copy of p (an int32
// stays an int32, wrapping).
AS_INLINE void asPlusOne(RValue* v, const RValue* p) {
    const RValue one = {.int32 = 1, .type = RVALUE_INT32, .gmlStackType = GML_TYPE_INT16};
    vmWeakCopyInto(v, p);
    vmArithNumbers(v, &one, VM_ARITH_ADD, GML_TYPE_VARIABLE);
}

// The rectangle test collision_rectangle(bbox_left, bbox_top, bbox_right, bbox_bottom, object, 0, 1), prefiltered
// (asgstep.md, "Soul box"), for the bullet at x (the helix's new one, the fire's own) and its current y, scales,
// angle and sprite: true when the builtin's answer is noone, every candidate's box more than AS_MARGIN px from the
// bullet's unrounded box on some axis; false (stock) for anything else. The sprite is read for each bullet.
AS_INLINE bool asClear(Runner* runner, Instance* inst, float x) {
    if (as.soulState == 0) asSoul(runner);
    if (as.soulState != 1) return AS_NO(AS_W_SOULS);
    if (as.soul == nullptr || as.soul == inst) return true;
    if (!runner->collisionCompatibilityMode || runner->dataWin->gen8.wadVersion > 16 || (float) inst->imageAngle != 0.0f)
        return AS_NO(AS_W_SHAPE);
    const Sprite* own = Collision_getSprite(runner->dataWin, inst);
    if (own == nullptr) return AS_NO(AS_W_SHAPE);
    const double ml = own->bboxMode == 1 ? 0.0 : (double) own->marginLeft;
    const double mr = own->bboxMode == 1 ? (double) own->width : (double) own->marginRight + 1.0;
    const double mt = own->bboxMode == 1 ? 0.0 : (double) own->marginTop;
    const double mb = own->bboxMode == 1 ? (double) own->height : (double) own->marginBottom + 1.0;
    double left = (double) x + (double) inst->imageXscale * (ml - (double) own->originX);
    double right = (double) x + (double) inst->imageXscale * (mr - (double) own->originX);
    double top = (double) inst->y + (double) inst->imageYscale * (mt - (double) own->originY);
    double bottom = (double) inst->y + (double) inst->imageYscale * (mb - (double) own->originY);
    if (left > right) { double t = left; left = right; right = t; }
    if (top > bottom) { double t = top; top = bottom; bottom = t; }
    // Sides within 2^20 keep the proof's rounding terms negligible; NaN fails here too.
    if (!(fabs(left) <= 1048576.0 && fabs(right) <= 1048576.0 && fabs(top) <= 1048576.0 && fabs(bottom) <= 1048576.0))
        return AS_NO(AS_W_SHAPE);
    const InstanceBBox* b = &as.soulBox;
    const bool clear = left - AS_MARGIN >= b->right || b->left > right + AS_MARGIN || top - AS_MARGIN >= b->bottom
        || b->top > bottom + AS_MARGIN;
    return clear || AS_NO(AS_W_HIT);
}

// One helix bullet's Step; false, having changed nothing, when the stock event must run.
static bool asHelix(Runner* runner, Instance* inst) AS_CODE;
static bool asHelix(Runner* runner, Instance* inst) {
#if defined(ASGSTEP_FALLBACK)
    (void) runner; (void) inst;
    return false;
#else
    RValue* p0 = asSlot(inst, as.var[0]);
    RValue* p1 = asSlot(inst, as.var[1]);
    RValue* p2 = asSlot(inst, as.var[2]);
    if (!asPlain(p0) || !asPlain(p1) || !asPlain(p2) || p0->ownsReference) return AS_NO(AS_W_INPUT);

    // 0054-0070: y > room_height + 100 (a real, as the builtin pushes it, plus the int 100), the destroy's branch.
    const double limit = (runner->currentRoom == nullptr ? -1.0 : (double) runner->currentRoom->height) + 100.0;
    if (vmCmpHolds(vmCmpOrder((double) inst->y - limit), CMP_GT)) return AS_NO(AS_W_DESTROY);

    // 0000-0010: s + 1; 0018-004C: x + sin(s / sv) * sf, each a real step once sin's real is in. All three reals (the
    // usual case): the same double steps on the values themselves (vmArithNumbers' real + int 1, asNum's reads), and s
    // is stored as *p0 = s would store it (its value and the variable stack type; the rest is p0's already).
    const bool real = p0->type == RVALUE_REAL && p1->type == RVALUE_REAL && p2->type == RVALUE_REAL;
    RValue s;
    double sReal;
    float x;
    if (real) {
        sReal = p0->real + 1.0;
        x = (float) ((double) inst->x + asSin(sReal / p1->real) * p2->real);
    } else {
        asPlusOne(&s, p0);
        const double q = asNum(&s) / asNum(p1);
        x = (float) ((double) inst->x + asSin(q) * asNum(p2));
    }

    // 0080-00D8: the rectangle test.
    if (!asClear(runner, inst, x)) return false;

    if (real) {
        p0->real = sReal;
        p0->gmlStackType = GML_TYPE_VARIABLE;
    } else {
        *p0 = s;
    }
    asSetField(runner, inst, &inst->x, x);
    return true;
#endif
}

// One fire bullet's Step; false, having changed nothing, when the stock event must run.
static bool asFire(Runner* runner, Instance* inst) AS_CODE;
static bool asFire(Runner* runner, Instance* inst) {
#if defined(ASGSTEP_FALLBACK)
    (void) runner; (void) inst;
    return false;
#else
    RValue* p = asSlot(inst, as.var[9]);
    if (!asPlain(p)) return AS_NO(AS_W_INPUT);
    // 0000-0058: the rectangle test on the bullet as it is; a possible hit runs event_user(0), so stock.
    if (!asClear(runner, inst, inst->x)) return false;
    // 005C-0070: speed (a real, as the getter pushes it) - negaspeed is vmArithNumbers' real step, and the setter
    // (VMBuiltins_setVariable) stores its float and calls Instance_computeComponentsFromSpeed, here the wrap below.
    inst->speed = (float) ((double) inst->speed - asNum(p));
    __wrap_Instance_computeComponentsFromSpeed(inst);
    return true;
#endif
}

// One ember's Step; false, having changed nothing, when the stock event must run.
static bool asEmber(Runner* runner, Instance* inst) AS_CODE;
static bool asEmber(Runner* runner, Instance* inst) {
#if defined(ASGSTEP_FALLBACK)
    (void) runner; (void) inst;
    return false;
#else
    RValue* p[6];
    for (int i = 0; 6 > i; i++) {
        p[i] = asSlot(inst, as.var[3 + i]);
        if (!asPlain(p[i])) return AS_NO(AS_W_INPUT);
    }
    if (p[1]->ownsReference || p[2]->ownsReference) return AS_NO(AS_W_INPUT);

    // 00B0-00E8: image_alpha - 0.01 stored as a float, then read back below 0.01, the destroy's branch.
    const float alpha = (float) ((double) inst->imageAlpha - 0.01);
    if (vmCmpHolds(vmCmpOrder((double) alpha - 0.01), CMP_LT)) return AS_NO(AS_W_DESTROY);

    // All six reals (the usual case): the steps below on the values themselves, each the same double operation as the
    // helpers do it (vmArithNumbers' real +/- real and real + int 1, vmCmpNumbers' vmCmpOrder of the difference), and
    // each store as *p = v would make it (its value and the variable stack type; the rest is p's already).
    if (p[0]->type == RVALUE_REAL && p[1]->type == RVALUE_REAL && p[2]->type == RVALUE_REAL &&
        p[3]->type == RVALUE_REAL && p[4]->type == RVALUE_REAL && p[5]->type == RVALUE_REAL) {
        const double goal = p[0]->real;
        double size = p[1]->real;
        if (vmCmpHolds(vmCmpOrder(goal - (size + 0.1)), CMP_GT)) {
            size = size + 0.03;
            p[1]->real = size;
            p[1]->gmlStackType = GML_TYPE_VARIABLE;
        }
        if (vmCmpHolds(vmCmpOrder(goal - (size - 0.1)), CMP_LT)) {
            size = size - 0.03;
            p[1]->real = size;
            p[1]->gmlStackType = GML_TYPE_VARIABLE;
        }
        const float scale = (float) size;
        asSetField(runner, inst, &inst->imageXscale, scale);
        asSetField(runner, inst, &inst->imageYscale, scale);
        inst->imageAlpha = alpha;
        const double siner = p[2]->real + 1.0;
        p[2]->real = siner;
        p[2]->gmlStackType = GML_TYPE_VARIABLE;
        double sn, cs;
        asSinCos(siner / p[3]->real, &sn, &cs);
        asSetField(runner, inst, &inst->x, (float) ((double) inst->x + sn * p[4]->real));
        asSetField(runner, inst, &inst->y, (float) ((double) inst->y + cs * p[5]->real));
        return true;
    }
    // 0000-0088: the scale eases toward its target: size + 0.1 / size - 0.1 compared, size +/- 0.03 stored.
    static const RValue k01 AS_RO = {.real = 0.1, .type = RVALUE_REAL, .gmlStackType = GML_TYPE_DOUBLE};
    static const RValue k003 AS_RO = {.real = 0.03, .type = RVALUE_REAL, .gmlStackType = GML_TYPE_DOUBLE};
    for (int pass = 0; 2 > pass; pass++) {
        const int op = pass == 0 ? VM_ARITH_ADD : VM_ARITH_SUB;
        RValue goal, bound;
        vmWeakCopyInto(&goal, p[0]);
        vmWeakCopyInto(&bound, p[1]);
        vmArithNumbers(&bound, &k01, op, GML_TYPE_VARIABLE);
        if (vmCmpNumbers(&goal, &bound, pass == 0 ? CMP_GT : CMP_LT) == 0) continue;
        RValue size;
        vmWeakCopyInto(&size, p[1]);
        vmArithNumbers(&size, &k003, op, GML_TYPE_VARIABLE);
        *p[1] = size;
    }

    // 0090-00C8: the scale on both axes, the fade.
    const float scale = (float) asNum(p[1]);
    asSetField(runner, inst, &inst->imageXscale, scale);
    asSetField(runner, inst, &inst->imageYscale, scale);
    inst->imageAlpha = alpha;

    // 00F8-0108: siner + 1; 0110-0180: x + sin(siner / gg) * rr, y + cos(siner / gg) * vv.
    RValue siner;
    asPlusOne(&siner, p[2]);
    *p[2] = siner;
    double sn, cs;
    asSinCos(asNum(p[2]) / asNum(p[3]), &sn, &cs);
    asSetField(runner, inst, &inst->x, (float) ((double) inst->x + sn * asNum(p[4])));
    asSetField(runner, inst, &inst->y, (float) ((double) inst->y + cs * asNum(p[5])));
    return true;
#endif
}

// The first event run of each data.win (AsgStep_firstRun, below): checked again there, never bound unchecked.
#if defined(__arm__) && defined(__3DS__)
void AsgStep_firstRun(DataWin* dw) __attribute__((noinline, section(".text_asgbind")));
#else
void AsgStep_firstRun(DataWin* dw) __attribute__((noinline));
#endif

void __wrap_VM_beginEventRunGuard(VMContext* ctx, VMEventRun* run, int32_t codeIndex, int32_t eventType, int32_t eventSubtype, int32_t ownerObjectIndex) {
    __real_VM_beginEventRunGuard(ctx, run, codeIndex, eventType, eventSubtype, ownerObjectIndex);
    Runner* runner = ctx->runner;
    if (as.active && runner->currentRoomIndex != as.room) asRoomEnd();
    if (__builtin_expect(as.dw != ctx->dataWin, 0)) AsgStep_firstRun(ctx->dataWin);
    // A run of a bound entry, begun as its owner's Step event, is taken here (a nested one takes over; the outer run's
    // remaining events then go the stock way). The same code under any other event or owner, and any other run begun
    // on the same VMEventRun, goes the stock way.
    const int k = codeIndex == as.code[AS_HELIX] ? AS_HELIX : codeIndex == as.code[AS_EMBER] ? AS_EMBER
                  : codeIndex == as.code[AS_FIRE] ? AS_FIRE : -1;
    if (as.bound == 1 && k >= 0 && eventType == EVENT_STEP && eventSubtype == STEP_NORMAL &&
        ownerObjectIndex == as.owner[k]) {
        as.run = run;
        as.kind = (uint8_t) k;
        as.soulState = 0;
        if (!as.active) {
            as.active = 1;
            as.room = runner->currentRoomIndex;
        }
    } else if (as.run == run) {
        as.run = nullptr;
    }
}

void __wrap_VM_runEventGuarded(VMContext* ctx, VMEventRun* run, Instance* instance) {
    if (__builtin_expect(as.run == run, 0)) {
        const uint8_t kind = as.kind;
        Runner* runner = ctx->runner;
#if defined(ASGSTEP_COUNT)
        as.stockWhy = AS_W_FORCED;
#endif
        if (kind == AS_HELIX ? asHelix(runner, instance) : kind == AS_EMBER ? asEmber(runner, instance)
                                                                            : asFire(runner, instance)) {
            AS_COUNT(kind == AS_FIRE ? 6 : 2 * kind);
            return;
        }
        AS_COUNT(kind == AS_FIRE ? 7 : 2 * kind + 1);
#if defined(ASGSTEP_COUNT)
        as.why[as.stockWhy]++;
#endif
        __real_VM_runEventGuarded(ctx, run, instance);
        // Anything may have changed: the candidates are worked out again before the next helix or fire bullet's test.
        as.soulState = 0;
        return;
    }
    __real_VM_runEventGuarded(ctx, run, instance);
}

// parity_motion_body.inc's body, its cosine and sine from the memo.
void __wrap_Instance_computeComponentsFromSpeed(Instance* inst) {
#if defined(ASGSTEP_FALLBACK)
    if (true) {
#else
    if (!as.active) {
#endif
        __real_Instance_computeComponentsFromSpeed(inst);
        return;
    }
    uint32_t bits;
    memcpy(&bits, &inst->direction, sizeof bits);
    const uint32_t mixed = bits ^ (bits >> 16);
    AsMotionSlot* slot = &asMotion[(mixed * UINT32_C(0x9E3779B9)) >> 25];
    if (slot->bits != bits) {
        const float radians = asMotionRadians(inst->direction);
        double rc = (double) radians, rs = (double) radians;
        __asm__("" : "+w"(rs));
        slot->c = (float) cos(rc);
        slot->s = (float) sin(rs);
        slot->bits = bits;
        AS_COUNT(5);
    } else {
        AS_COUNT(4);
    }
    const float cosine = slot->c;
    const float sine = slot->s;
    float h = inst->speed * cosine;
    float v = -inst->speed * sine;
    float rh = roundf(h);
    float rv = roundf(v);
    if (fabsf(h - rh) < 0x1.a36e2ep-14f) h = rh == 0.0f ? 0.0f : rh;
    if (fabsf(v - rv) < 0x1.a36e2ep-14f) v = rv == 0.0f ? 0.0f : rv;
    inst->hspeed = h;
    inst->vspeed = v;
}

// ===[ Bind-time checks and teardown, in sections of their own after the unit's ]===
// They are linked after .text_asgstep and .rodata_asgstep (late_reserve.ld: .text_asgbind, .rodata_asgbind), so
// everything above keeps its addresses and bytes: the per-frame bodies and wraps are the ones measured.
#if defined(__arm__) && defined(__3DS__)
#define AS_BIND_CODE __attribute__((noinline, section(".text_asgbind")))
#define AS_BIND_RO __attribute__((section(".rodata_asgbind")))
#define AS_BIND_BSS __attribute__((section(".bss_asgbind,\"aw\",%nobits @")))
#else
#define AS_BIND_CODE __attribute__((noinline))
#define AS_BIND_RO
#define AS_BIND_BSS
#endif

// The data.win the load-time check passed, and its VM, until its first event run checks it again (below).
static struct {
    DataWin* loaded;
    VMContext* ctx;
} asb AS_BIND_BSS;

// Every variable and function operand of each event, in bytecode order, by name: the digest covers the operands'
// numbers, not what the data's VARI and FUNC tables name them (FUNC slot 53 renamed from sin to cos keeps
// both pins). A mismatch refuses the binding.
static const char asHelixNames[] AS_BIND_RO = "s\0s\0x\0s\0sv\0sin\0sf\0x\0y\0room_height\0instance_destroy\0"
    "bbox_bottom\0bbox_right\0bbox_top\0bbox_left\0collision_rectangle\0event_user\0";
static const char asEmberNames[] AS_BIND_RO = "goalsize\0size\0size\0size\0goalsize\0size\0size\0size\0size\0"
    "image_xscale\0size\0image_yscale\0image_alpha\0image_alpha\0image_alpha\0instance_destroy\0siner\0siner\0x\0"
    "siner\0gg\0sin\0rr\0x\0y\0siner\0gg\0cos\0vv\0y\0";
static const char asFireNames[] AS_BIND_RO = "bbox_bottom\0bbox_right\0bbox_top\0bbox_left\0collision_rectangle\0"
    "event_user\0speed\0negaspeed\0speed\0";

// Whether code's variable and function operands are exactly want's list, in order, by name and by what the VM runs
// for them (a name alone isn't the identity). A variable the port keeps in a self slot (the ten of
// asVarNames) must be that self variable (instance type self, the varID asCheck read for that name); any other is a
// built-in the port reads natively, so its VARI entry must carry the built-in sentinel (varID -6, vm.c's VM_create).
// A call must resolve to a builtin (VM_create's funcCallCache: a builtin, no script). Each instruction with an operand
// word: bit 30 set; 8 bytes for a double or int64, none for an int16, else 4; variables are Push/PushLoc/PushGlb/
// PushBltn/Pop of type variable, functions are Call. Anything else, a short read included, is a mismatch.
static bool asNamesMatch(VMContext* ctx, CodeEntry* code, const char* want) AS_BIND_CODE;
static bool asNamesMatch(VMContext* ctx, CodeEntry* code, const char* want) {
    DataWin* dw = ctx->dataWin;
    const uint8_t* bytes = DataWin_codeBytes(dw, code);
    if (bytes == nullptr) return false;
    for (uint32_t at = 0; code->length > at;) {
        if (4 > code->length - at) return false;
        uint32_t instr;
        memcpy(&instr, bytes + at, sizeof instr);
        at += 4;
        if ((instr & 0x40000000u) == 0) continue;
        const uint32_t op = instr >> 24, type = (instr >> 16) & 0xFu;
        const uint32_t extra = type == 0xFu ? 0u : type == 0u || type == 3u ? 8u : 4u;
        if (extra > code->length - at) return false;
        const bool call = op == 0xD9u;
        const bool var = type == 5u && (op == 0xC0u || op == 0xC1u || op == 0xC2u || op == 0xC3u || op == 0x45u);
        if (extra == 4u && (call || var)) {
            uint32_t word;
            memcpy(&word, bytes + at, sizeof word);
            const char* name;
            if (call) {
                if (word >= dw->func.functionCount || word >= ctx->funcCallCacheCount) return false;
                const FuncCallCache* target = &ctx->funcCallCache[word];
                if (target->builtin == nullptr || target->scriptCodeIndex >= 0) return false;
                name = dw->func.functions[word].name;
            } else {
                if ((word & 0x07FFFFFFu) >= dw->vari.variableCount) return false;
                const Variable* v = &dw->vari.variables[word & 0x07FFFFFFu];
                name = v->name;
                if (name == nullptr) return false;
                int32_t self = -1;
                const char* n = asVarNames;
                for (int k = 0; 10 > k; k++, n += strlen(n) + 1)
                    if (strcmp(n, name) == 0) self = k;
                if (self >= 0 ? v->instanceType != INSTANCE_SELF || v->varID != as.var[self]
                              : v->varID != VARIABLE_BUILTIN) return false;
            }
            if (name == nullptr || strcmp(name, want) != 0) return false;
            want += strlen(want) + 1;
        }
        at += extra;
    }
    return *want == '\0';
}

// The whole check on the code as it is now: asBind (pins, the ten self variables, the objects; its own refusal steps),
// the helix's and ember's nine self variables in nine distinct slots (step 12: the bodies read every input before
// writing s, size or siner, where the VM writes in event order, so two names sharing one slot would differ; everything
// else the bodies write is a built-in, never a self slot; the fire's one self variable is only read) and every
// operand's identity (step 9 helix, 10 ember, 18 fire). Bound when all pass, else refused and logged.
static void asVerify(VMContext* ctx) AS_BIND_CODE;
static void asVerify(VMContext* ctx) {
    asBind(ctx->dataWin);
    if (as.bound != 1) return;
    int32_t step = 0;
    for (int a = 0; 9 > a; a++)
        for (int b = a + 1; 9 > b; b++)
            if (as.var[a] == as.var[b]) step = 12;
    if (step == 0 && !asNamesMatch(ctx, &ctx->dataWin->code.entries[as.code[AS_HELIX]], asHelixNames)) step = 9;
    if (step == 0 && !asNamesMatch(ctx, &ctx->dataWin->code.entries[as.code[AS_EMBER]], asEmberNames)) step = 10;
    if (step == 0 && !asNamesMatch(ctx, &ctx->dataWin->code.entries[as.code[AS_FIRE]], asFireNames)) step = 18;
    if (step != 0) {
        asNoCodes();
        as.bound = -1;
        logWarn(asLogRefused, (int) step);
    }
}

// Load time: main.c calls VM_findSurfaceReaders once per data.win, right after VM_create and before any event runs.
// The data is checked here (asVerify), but a low-memory Old session then moves the bytecode to the SD cache
// (moveBytecodeToCache), and a cache file whose header and length match is used as it is. So a
// pass only marks the data as having come through the load path: the begin wrap finds it unbound (as.dw cleared) and
// AsgStep_firstRun checks it again on the code that runs. Data that didn't come through here is never bound.
bool* __real_VM_findSurfaceReaders(VMContext* ctx, int32_t* count);
bool* __wrap_VM_findSurfaceReaders(VMContext* ctx, int32_t* count) AS_BIND_CODE;
bool* __wrap_VM_findSurfaceReaders(VMContext* ctx, int32_t* count) {
    asb.loaded = nullptr;
    asb.ctx = nullptr;
    asVerify(ctx);
    if (as.bound == 1) {
        asb.loaded = ctx->dataWin;
        asb.ctx = ctx;
        as.dw = nullptr;
    }
    return __real_VM_findSurfaceReaders(ctx, count);
}

// Data teardown (CtrChapters_unloadGame's last step, before the DataWin is freed): the binding is for that data, so
// it ends here; the next data.win, at the same address or not, is checked afresh.
void __real_Runner_finishChapterUnload(DataWin* dataWin);
void __wrap_Runner_finishChapterUnload(DataWin* dataWin) AS_BIND_CODE;
void __wrap_Runner_finishChapterUnload(DataWin* dataWin) {
    if (dataWin == as.dw || dataWin == asb.loaded) {
        if (as.active) asRoomEnd();
        as.dw = nullptr;
        as.bound = 0;
        as.run = nullptr;
        asNoCodes();
        asb.loaded = nullptr;
        asb.ctx = nullptr;
    }
    __real_Runner_finishChapterUnload(dataWin);
}

// The first event run of a data.win (the begin wrap's call when as.dw isn't it). Data the load path passed is checked
// again now, on the bytecode that runs (the SD cache's when main.c moved it there), and bound only if it passes.
// Anything else (step 11: a reload path that skips VM_findSurfaceReaders) is refused: every helix, ember and fire Step
// runs the stock event for that data. The begin wrap never binds on its own.
void AsgStep_firstRun(DataWin* dw) {
    VMContext* ctx = asb.ctx;
    const bool loaded = dw == asb.loaded && ctx != nullptr && ctx->dataWin == dw;
    asb.loaded = nullptr;
    asb.ctx = nullptr;
    if (loaded) {
        asVerify(ctx);
        return;
    }
    as.dw = dw;
    as.run = nullptr;
    asNoCodes();
    as.bound = -1;
    logWarn(asLogRefused, 11);
}

// ===[ asgember (UNDERTALE): the fade for the battle's embers ]===
// Plain sections of the unit's own name (.text.asgember, .bss.asgember: UNDERTALE links plain-S, no late area); this
// file's IEEE options (no -ffast-math, no contraction) hold for every sum here.
#if defined(__arm__) && defined(__3DS__)
#define AS_EMBER_CODE __attribute__((noinline, section(".text.asgember")))
#define AS_EMBER_BSS __attribute__((section(".bss.asgember")))
#else
#define AS_EMBER_CODE __attribute__((noinline))
#define AS_EMBER_BSS
#endif
#include "z_asgember.h"

// The ember's object (486 in UNDERTALE 1.08): the one owner of the pinned ember Step this data
// bound (asCheck: no other object's Step event lists that code), or -1. No name is looked up.
int32_t AsgStep_emberObject(const DataWin* dw) AS_EMBER_CODE;
int32_t AsgStep_emberObject(const DataWin* dw) {
    return as.bound == 1 && as.dw == dw && as.code[AS_EMBER] >= 0 ? as.owner[AS_EMBER] : -1;
}

// The settled look's fade, m11 (Split G100 only: ctr_m0b_twocam.inc's AsgRoll_setSplit link calls this before each Step
// its battle runs there, Original never). Each live ember's image_alpha is written 0.01 when it was born off the room's
// columns (AsgEmber_bornOff) or can never put ink on the column again (AsgEmber_goneSideways), else from its row and age
// (AsgEmber_agedWrite); a kept new ember's gravity is held at most ASG_EMBER_GRAVITY_MAX. Its Create, Step and RNG are
// PC's; its own Step then takes the 0.01 and destroys it below 0.01. An ember is new when its instance id is above every
// id the last write saw (ids only grow; the mark restarts on another runner or room, and once no ember is left).
// hinge: the console's hinge rows (CtrBattlesplit_hingeRows).
static struct {
    int32_t sprite;      // the sprite `reach` is for (0: none yet; sprite + 1)
    float reach;         // its ink reach either side of x at the largest scale, room units (0: no sprite)
    const Runner* owner; // the runner and room maxId is for
    const Room* room;
    uint32_t maxId;      // the largest live ember id the last write saw (0: none)
} asFade AS_EMBER_BSS;
void AsgStep_emberFade(Runner* runner, int32_t hinge) AS_EMBER_CODE;
void AsgStep_emberFade(Runner* runner, int32_t hinge) {
    const Room* room = runner->currentRoom;
    const DataWin* dw = runner->dataWin;
    const int32_t object = AsgStep_emberObject(dw);
    if (room == nullptr || room->height == 0 || 0 > object || (uint32_t) object >= dw->objt.count ||
        runner->instancesByExactObject == nullptr)
        return;
    if (asFade.owner != runner || asFade.room != room) {
        asFade.owner = runner;
        asFade.room = room;
        asFade.maxId = 0;
    }
    const float h = (float) room->height, w = (float) room->width;
    const uint32_t seen = asFade.maxId;
    uint32_t maxId = 0;
    Instance** bucket = runner->instancesByExactObject[object];
    for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
        Instance* inst = bucket[j];
        if (!inst->active || inst->destroyed) continue;
        if (inst->spriteIndex + 1 != asFade.sprite) {
            asFade.sprite = inst->spriteIndex + 1;
            asFade.reach = 0.0f;
            if (inst->spriteIndex >= 0 && (uint32_t) inst->spriteIndex < dw->sprt.count) {
                const Sprite* s = &dw->sprt.sprites[inst->spriteIndex];
                const int32_t ox = s->originX, rest = (int32_t) s->width - s->originX;
                asFade.reach = ASG_EMBER_SCALE * (float) (ox > rest ? ox : rest);
            }
        }
        const bool born = inst->instanceId > seen;
        if (inst->instanceId > maxId) maxId = inst->instanceId;
        if (born) {
            if (AsgEmber_bornOff(inst->x, w)) {
                inst->imageAlpha = 0.01f;
                continue;
            }
            if (inst->gravityDirection == 270.0f && inst->gravity > ASG_EMBER_GRAVITY_MAX) inst->gravity = ASG_EMBER_GRAVITY_MAX;
        }
        inst->imageAlpha = asFade.reach > 0.0f && AsgEmber_goneSideways(inst->x, inst->hspeed, asFade.reach, w)
                               ? 0.01f
                               : AsgEmber_agedWrite(inst->y, h, hinge, born, inst->imageAlpha);
    }
    asFade.maxId = maxId == 0 ? 0 : maxId > seen ? maxId : seen; // (0: no ember left)
}

#endif // ENABLE_WAD16 && CTRPORT_ASGSTEP
