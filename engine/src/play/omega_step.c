// HANDPORT: hand-written game logic
// Omega's knife SOUL: native knife Step and, in Split, band-aid setup before the first green Step.
//
// Why: the knife's Step is one 11.6 KB generated function that runs once per knife (~77 of them) and bounces through
// the site helpers, the builtin-variable switch and three builtins spread across the program's text. It does not fit
// the Old 3DS's 16 KB instruction cache, so every knife fetches it again: at the knife SOUL's first green Step (Omega's
// attack 12 -> 13) the Old 2DS spent half the Step waiting on instruction fetches and held a frame. With all four parts
// below, that Step went from 14.73 to 5.58 ms on the Old 2DS and fetch stalls from 2.03M to 0.34M cycles.
//
// What:
//   1  The knife's Step as a short C body per knife, value for value: the same reads, the same double arithmetic in
//      the same order, the builtins (instance_exists, distance_to_object, move_towards_point) through the VM's own
//      bound pointers with the knife as the current instance, the builtin variables through the VM's setter
//      (VMBuiltins_setVariable: its spatial grid marks), a self variable written with an Add or Sub as the VM stores
//      the result. A knife this can't take runs the generated event, from its start, before anything was written:
//      type 2 (its shake draws from random(), the generated code's own call: EXPECTED), a variable missing or not a
//      plain number, an instance_exists result that isn't a bool, an ACT that exists but can't be found, a missing
//      heart (UNEXPECTED). instance_exists false is the bytecode's own no-ACT branch, taken natively.
//   2  A run of knives in the runner's snapshot that are all white (type 0) or all green (type 1) runs phase by phase:
//      white, one instance_exists and the placement and wrap per knife; green, distance_to_object for every knife, then
//      move_towards_point, then the speed steps and the turn. A knife's Step reads itself, the ACT and the heart and
//      writes only itself, never creates, destroys, deactivates or changes the room, and the bound object checks keep
//      the ACT and heart distinct from the knife (omega_step_bind.h), so the order across knives changes no value; the
//      spatial grid's dirty marks keep their order (one kind of knife per run). Anything else goes knife by knife (1).
//   4  Split: after the help Draw and the band-aid births, try to reserve space for the green Step's distance key
//      only when its insert would grow the map. Refusal leaves the original map in place for the ordinary insert.
//   8  Split: the band-aid births run right after the help frame's Draw GUI instead of at the next Step's start
//      (CtrPlay_lifeAfterDraw). No game event runs between the two; the diagnostic state hash does see the earlier
//      birth at that frame boundary, which the player can't see.
// Original gets 1 and 2 (its knives are the same); 4 and 8 exist only in Split's band-aid path.
//
// Binding: omega_step_bind.h checks the loaded program (the knife's own normal Step by its complete patched bytecode,
// UNDERTALE 1.08 Steam and GOG, and every operand) once per data.win at load, before its bytecode can move to the SD
// cache; nothing here reads bytecode. A requested binding's refusal logs once and keeps the generated event.
// The omega_step setting (ctr_display.c; settings.ini or --ini, default 1) turns all four off: every knife runs the stock event
// and the births wait for the Step, as in a build without this file.
//
// Logs: the binding and the setting at load; per room, the first native knife Step and each kind of fallback once,
// with its class (osSay's names). Builds without a release URL (OMEGASTEP_COUNT) also count every knife and log one
// line per stretch of frames with knife Steps.
#include "wad_versions.h"

#if defined(ENABLE_WAD16) && defined(CTRPORT_OMEGASTEP)

#include "play/omega_step.h"
#include "play/omega_step_bind.h"
#include "play/play_change.h"

#include "data_win.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "runner.h"
#include "vm.h"
#include "vm_builtins.h"
#include "vm_fastpath.h"

int32_t OmegaStep_code = -1;

// The lines said once per room visit (os.said).
enum { OS_SAY_ON = 1, OS_SAY_SHAKE = 2, OS_SAY_VALUE = 4, OS_SAY_ACT = 8, OS_SAY_HEART = 16, OS_SAY_OTHER = 32,
       OS_SAY_PRESIZE = 64 };

static struct {
    OmegaStepBinding b;
    const VMContext* vm; // the VM the binding is for, null when none
    BuiltinFunc exists, dist, move;
    uint8_t said;
#ifdef OMEGASTEP_COUNT
    struct {
        uint32_t native, batched, batches, fallback, grew, presized;
    } frame, window;
    int32_t windowStart;
    bool inWindow;
#endif
} os;

#ifdef OMEGASTEP_COUNT
#define OS_COUNT(field, n) (os.frame.field += (n))
#else
#define OS_COUNT(field, n) ((void)0)
#endif

void OmegaStep_load(VMContext* vm) {
    OmegaStep_code = -1;
    os.vm = nullptr;
    os.said = 0;
    OmegaStepBinding b;
    if (!OmegaStep_bind(vm, &b)) return;
    os.b = b;
    os.vm = vm;
    os.exists = (BuiltinFunc)vm->funcCallCache[b.fExists].builtin;
    os.dist = (BuiltinFunc)vm->funcCallCache[b.fDist].builtin;
    os.move = (BuiltinFunc)vm->funcCallCache[b.fMove].builtin;
}

void OmegaStep_setOn(bool on) {
    OmegaStep_code = on && os.vm != nullptr ? os.b.code : -1;
    if (on && os.vm == nullptr) {
        logInfo("omegastep: knife Step refused (OMEGASTEP_BIND_REFUSED)\n");
    } else if (on) {
        const OmegaStepBinding* b = &os.b;
        logInfo("omegastep: knife Step %s (%s): code %d, knife %d, ACT %d, heart %d\n", "bound", "on", (int)b->code,
                (int)b->knife, (int)b->act, (int)b->heart);
    }
    logInfo("omegastep: omega_step = %d: knife Step %s\n", on ? 1 : 0,
            OmegaStep_code >= 0 ? "native" : on ? "generated_unbound" : "generated");
}

void OmegaStep_enterRoom(const Runner* runner) {
    if (runner->vmContext == os.vm) os.said = 0;
}

// Once a room each: the first knife Step taken natively (native), or a knife Step sent to its generated event, named by
// its reason, with its class (tools/analysis/fallback_table.json): type 2's shake, which draws from random()
// (generated_shake, OMEGASTEP_EXPECTED); a variable missing or not a plain number (generated_value); instance_exists not
// a bool, or true with no ACT found (generated_act); no heart (generated_heart); an event of the knife's code that
// isn't the knife's own normal Step (generated_other); optional growth refused (presize_refused). These are
// OMEGASTEP_UNEXPECTED. The separate OMEGASTEP_BIND_REFUSED remains in force for the entire requested load.
static __attribute__((cold, noinline)) void osSay(const Runner* runner, uint8_t what) {
    os.said |= what;
    const char* route = what == OS_SAY_ON      ? "native"
                        : what == OS_SAY_SHAKE ? "generated_shake"
                        : what == OS_SAY_VALUE ? "generated_value"
                        : what == OS_SAY_ACT   ? "generated_act"
                        : what == OS_SAY_HEART ? "generated_heart"
                        : what == OS_SAY_OTHER ? "generated_other"
                                               : "presize_refused";
    logInfo("omegastep: room %d, frame %d: knife Step %s (%s)\n", (int)runner->currentRoomIndex,
            (int)runner->frameCount, route,
            what == OS_SAY_ON ? "on" : what == OS_SAY_SHAKE ? "OMEGASTEP_EXPECTED" : "OMEGASTEP_UNEXPECTED");
}

static inline void osFallback(const Runner* runner, uint8_t what) {
    OS_COUNT(fallback, 1);
    if (!(os.said & what)) osSay(runner, what);
}

// ===[ the knife Step, value for value ]===

static inline GMLReal osNum(const RValue* v) { return v->type == RVALUE_INT32 ? (GMLReal)v->int32 : v->real; }
static inline int osOrder(GMLReal a, GMLReal b) { return vmCmpOrder(a - b); }
static inline RValue* osSlot(Instance* inst, int32_t varID) {
    RValue* s = IntRValueHashMap_findSlot(&inst->selfVars, varID);
    return s && vmIsPlainNumber(s->type) ? s : nullptr;
}
// A self variable written with an Add/Sub's result: the pushed copy of the variable with the result in it (vmArith).
static inline void osStoreArith(RValue* slot, GMLReal v) {
    RValue r = *slot;
    r.real = v;
    r.type = RVALUE_REAL;
    r.ownsReference = false;
    r.gmlStackType = GML_TYPE_VARIABLE;
    *slot = r;
}
static inline void osSet(VMContext* ctx, Instance* self, int16_t id, const char* name, GMLReal v) {
    VMBuiltins_setVariable(ctx, self, id, name, RValue_makeReal(v), -1);
}
static inline GMLReal osSpriteWidth(Runner* runner, const Instance* inst) {
    if (inst->spriteIndex >= 0 && runner->dataWin->sprt.count > (uint32_t)inst->spriteIndex)
        return (GMLReal)runner->dataWin->sprt.sprites[inst->spriteIndex].width * inst->imageXscale;
    return 0.0;
}

// Type 0: placement on the ACT (act, when instance_exists said it is there) and the wrap at the room's edges. The
// slots are found by the caller just before (nothing in between inserts a key).
static void osWhite(Runner* runner, VMContext* ctx, Instance* self, const Instance* act, RValue* relx, RValue* rely,
                    const RValue* inita) {
    if (act) {
        osSet(ctx, self, BUILTIN_VAR_X, "x", osNum(relx) + (GMLReal)act->x);
        osSet(ctx, self, BUILTIN_VAR_Y, "y", osNum(rely) + (GMLReal)act->y);
        osSet(ctx, self, BUILTIN_VAR_IMAGE_ANGLE, "image_angle", act->imageAngle + osNum(inita));
    }
    const GMLReal rh = runner->currentRoom ? (GMLReal)runner->currentRoom->height : -1.0;
    const GMLReal rw = runner->currentRoom ? (GMLReal)runner->currentRoom->width : -1.0;
    if (osOrder((GMLReal)self->y, rh + 60.0) > 0) {
        GMLReal k = osSpriteWidth(runner, self) * 6.0;
        osSet(ctx, self, BUILTIN_VAR_Y, "y", (GMLReal)self->y - k);
        k = osSpriteWidth(runner, self) * 6.0;
        osStoreArith(rely, osNum(rely) - k);
    }
    if (osOrder((GMLReal)self->y, -60.0) < 0) {
        GMLReal k = osSpriteWidth(runner, self) * 6.0;
        osSet(ctx, self, BUILTIN_VAR_Y, "y", (GMLReal)self->y + k);
        k = osSpriteWidth(runner, self) * 6.0;
        osStoreArith(rely, osNum(rely) + k);
    }
    if (osOrder((GMLReal)self->x, rw + 60.0) > 0) {
        GMLReal k = osSpriteWidth(runner, self) * 7.0;
        osSet(ctx, self, BUILTIN_VAR_X, "x", (GMLReal)self->x - k);
        k = osSpriteWidth(runner, self) * 7.0;
        osStoreArith(relx, osNum(relx) - k);
    }
    if (osOrder((GMLReal)self->x, -60.0) < 0) {
        GMLReal k = osSpriteWidth(runner, self) * 7.0;
        osSet(ctx, self, BUILTIN_VAR_X, "x", (GMLReal)self->x + k);
        k = osSpriteWidth(runner, self) * 7.0;
        osStoreArith(relx, osNum(relx) + k);
    }
}

// The green phases, each with the knife as the current instance around its builtin, as the VM's event has it.
static void osGreenDist(VMContext* ctx, Instance* self) {
    RValue arg = RValue_makeInt32(os.b.heart);
    arg.gmlStackType = GML_TYPE_VARIABLE; // Conv.i.v
    ctx->currentInstance = self;
    RValue r = os.dist(ctx, &arg, 1);
    r.gmlStackType = GML_TYPE_VARIABLE; // stackPushTyped
#ifdef OMEGASTEP_COUNT
    const IntRValueEntry* was = self->selfVars.entries;
#endif
    RValue* dd = IntRValueHashMap_getOrInsertUndefined(&self->selfVars, os.b.vDd);
#ifdef OMEGASTEP_COUNT
    OS_COUNT(grew, self->selfVars.entries != was);
#endif
    if (dd->ownsReference) RValue_free(dd);
    *dd = r;
}
static void osGreenMove(VMContext* ctx, Instance* self) {
    const Instance* heart = VM_findInstanceByTarget(ctx, os.b.heart);
    RValue args[3];
    args[0] = RValue_makeReal((GMLReal)heart->x + 8.0);
    args[0].gmlStackType = GML_TYPE_VARIABLE;
    args[1] = RValue_makeReal((GMLReal)heart->y + 8.0);
    args[1].gmlStackType = GML_TYPE_VARIABLE;
    args[2] = RValue_makeInt32(1);
    args[2].gmlStackType = GML_TYPE_VARIABLE;
    ctx->currentInstance = self;
    RValue r = os.move(ctx, args, 3);
    if (r.ownsReference) RValue_free(&r);
}
// dd is found again here: the insert above may have moved the map.
static void osGreenSpeed(VMContext* ctx, Instance* self) {
    const GMLReal dd = osNum(IntRValueHashMap_findSlot(&self->selfVars, os.b.vDd));
    if (osOrder(dd, 240.0) < 0) osSet(ctx, self, BUILTIN_VAR_SPEED, "speed", 2.0);
    if (osOrder(dd, 180.0) < 0) osSet(ctx, self, BUILTIN_VAR_SPEED, "speed", 3.0);
    if (osOrder(dd, 120.0) < 0) osSet(ctx, self, BUILTIN_VAR_SPEED, "speed", 4.0);
    if (osOrder(dd, 60.0) < 0) osSet(ctx, self, BUILTIN_VAR_SPEED, "speed", 5.0);
    if (osOrder(dd, 30.0) < 0) osSet(ctx, self, BUILTIN_VAR_SPEED, "speed", 6.0);
    osSet(ctx, self, BUILTIN_VAR_IMAGE_ANGLE, "image_angle", self->imageAngle + (GMLReal)self->speed);
}

// The knife's kind: 0 white, 1 green, 3 neither (its Step does nothing), or minus the OS_SAY_* fallback.
static int osKind(Instance* self) {
    RValue* t = osSlot(self, os.b.vType);
    if (!t) return -OS_SAY_VALUE;
    const GMLReal type = osNum(t);
    if (osOrder(type, 2.0) == 0) return -OS_SAY_SHAKE;
    if (osOrder(type, 0.0) == 0)
        return osSlot(self, os.b.vRelx) && osSlot(self, os.b.vRely) && osSlot(self, os.b.vInita) ? 0 : -OS_SAY_VALUE;
    if (osOrder(type, 1.0) == 0) return 1;
    return 3;
}

// instance_exists(<ACT>) through the bound builtin as the generated code calls it, with self current: 1 or 0, or -1
// when its result isn't a bool (nothing else is changed by the call).
static int osActExists(VMContext* ctx, Instance* self) {
    RValue arg = RValue_makeInt32(os.b.act);
    arg.gmlStackType = GML_TYPE_VARIABLE;
    ctx->currentInstance = self;
    RValue r = os.exists(ctx, &arg, 1);
    if (r.type != RVALUE_BOOL) {
        if (r.ownsReference) RValue_free(&r);
        return -1;
    }
    return r.int32 != 0;
}

// The ACT for a white knife's placement, decided before anything is written: true with *act null when
// instance_exists said no (the bytecode's own skip), false when it can't be decided here.
static bool osAct(VMContext* ctx, Instance* self, const Instance** act) {
    const int e = osActExists(ctx, self);
    *act = e > 0 ? VM_findInstanceByTarget(ctx, os.b.act) : nullptr;
    return e == 0 || (e > 0 && *act);
}

// One knife (lever 1): true when its Step ran here.
static bool osKnife(Runner* runner, VMContext* ctx, Instance* self) {
    const int kind = osKind(self);
    if (kind < 0) {
        osFallback(runner, (uint8_t)-kind);
        return false;
    }
    Instance* saved = ctx->currentInstance;
    if (kind == 0) {
        const Instance* act;
        if (!osAct(ctx, self, &act)) {
            ctx->currentInstance = saved;
            osFallback(runner, OS_SAY_ACT);
            return false;
        }
        osWhite(runner, ctx, self, act, osSlot(self, os.b.vRelx), osSlot(self, os.b.vRely), osSlot(self, os.b.vInita));
    } else if (kind == 1) {
        if (!VM_findInstanceByTarget(ctx, os.b.heart)) {
            osFallback(runner, OS_SAY_HEART);
            return false;
        }
        osGreenDist(ctx, self);
        osGreenMove(ctx, self);
        osGreenSpeed(ctx, self);
    }
    ctx->currentInstance = saved;
    OS_COUNT(native, 1);
    return true;
}

// A run of n knives (lever 2), the runner's checks passed for the first and true for all (no knife's Step can change
// them): phase by phase when every active one is white or every one green; false, nothing changed, otherwise.
static bool osRun(Runner* runner, VMContext* ctx, Instance** list, int32_t n) {
    Instance* first = nullptr;
    int kind = -1;
    for (int32_t i = 0; i < n; ++i) {
        if (!list[i]->active) continue;
        const int k = osKind(list[i]);
        if (k < 0 || k == 3 || (first && k != kind)) return false;
        if (!first) {
            first = list[i];
            kind = k;
        }
    }
    if (!first) return false;
    Instance* saved = ctx->currentInstance;
    uint32_t taken = 0;
    if (kind == 0) {
        // instance_exists and the ACT are the same for every knife: no knife's Step creates, destroys or moves one.
        const Instance* act;
        if (!osAct(ctx, first, &act)) {
            ctx->currentInstance = saved;
            return false;
        }
        for (int32_t i = 0; i < n; ++i) {
            Instance* self = list[i];
            if (!self->active) continue;
            osWhite(runner, ctx, self, act, osSlot(self, os.b.vRelx), osSlot(self, os.b.vRely), osSlot(self, os.b.vInita));
            ++taken;
        }
    } else {
        if (!VM_findInstanceByTarget(ctx, os.b.heart)) return false;
        for (int32_t i = 0; i < n; ++i) {
            if (!list[i]->active) continue;
            osGreenDist(ctx, list[i]);
            ++taken;
        }
        for (int32_t i = 0; i < n; ++i)
            if (list[i]->active) osGreenMove(ctx, list[i]);
        for (int32_t i = 0; i < n; ++i)
            if (list[i]->active) osGreenSpeed(ctx, list[i]);
    }
    ctx->currentInstance = saved;
    OS_COUNT(native, taken);
    OS_COUNT(batched, taken);
    OS_COUNT(batches, 1);
    (void)taken;
    return true;
}

int32_t OmegaStep_take(Runner* runner, VMContext* vm, Instance** list, int32_t at, int32_t count, int32_t eventType,
                       int32_t eventSubtype, int32_t ownerObjectIndex, int32_t* runEnd) {
    const int32_t knife = os.b.knife;
    if (vm != os.vm || eventType != EVENT_STEP || eventSubtype != STEP_NORMAL || ownerObjectIndex != knife ||
        list[at]->objectIndex != knife) {
        osFallback(runner, OS_SAY_OTHER);
        return 0;
    }
    int32_t taken = 0;
    if (at >= *runEnd) {
        // The first knife of the snapshot's run of knives: the run whole once, else knife by knife.
        int32_t end = at + 1;
        while (count > end && list[end]->objectIndex == knife) end++;
        *runEnd = end;
        if (end - at > 1 && runner->pendingRoom == -1 && !runner->shouldExit && osRun(runner, vm, list + at, end - at))
            taken = end - at;
    }
    if (!taken && osKnife(runner, vm, list[at])) taken = 1;
    if (taken && !(os.said & OS_SAY_ON)) osSay(runner, OS_SAY_ON);
    return taken;
}

// ===[ Split's band-aids ]===

void OmegaStep_presize(Runner* runner, Instance* inst) {
    IntRValueHashMapGrowth growth = IntRValueHashMap_tryGrowForKey(&inst->selfVars, os.b.vDd);
    if (growth == INT_RVALUE_GREW) {
        OS_COUNT(presized, 1);
    } else if (growth == INT_RVALUE_GROWTH_REFUSED && !(os.said & OS_SAY_PRESIZE)) {
        osSay(runner, OS_SAY_PRESIZE);
    }
}

void OmegaStep_afterDraw(Runner* runner) {
    if (OmegaStep_code >= 0 && ctrPlayLifeRunner == runner) CtrPlay_lifeAfterDraw(runner);
#ifdef OMEGASTEP_COUNT
    // One line per stretch of frames whose Steps ran knives (frameCount went up at the Step's end).
    const int32_t f = (int32_t)runner->frameCount - 1;
    if (os.frame.native || os.frame.fallback || os.frame.presized) {
        if (!os.inWindow) {
            os.inWindow = true;
            os.windowStart = f;
            memset(&os.window, 0, sizeof os.window);
        }
        os.window.native += os.frame.native;
        os.window.batched += os.frame.batched;
        os.window.batches += os.frame.batches;
        os.window.fallback += os.frame.fallback;
        os.window.grew += os.frame.grew;
        os.window.presized += os.frame.presized;
        memset(&os.frame, 0, sizeof os.frame);
    } else if (os.inWindow) {
        os.inWindow = false;
        logInfo("[omegastep] Steps %d-%d: knives %u native, %u batched in %u runs, %u generated; maps %u grew, %u presized\n",
                (int)os.windowStart, (int)f - 1, (unsigned)os.window.native, (unsigned)os.window.batched,
                (unsigned)os.window.batches, (unsigned)os.window.fallback, (unsigned)os.window.grew,
                (unsigned)os.window.presized);
    }
#endif
}

#endif
