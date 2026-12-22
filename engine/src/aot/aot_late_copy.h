// UNDERTALE's late copies of generated functions (utflowey; gmlaot.py's LATE_COPIES).
//
// A few small code entries run on hundreds of instances every frame in the heaviest bullet patterns (Photoshop
// Flowey's spinning eyes: some 250 at once). Each writes builtins on self (its angle and scale),
// and a builtin write in generated code goes the slow way, as the interpreter's Pop.v.v does: a site function that
// reads the instruction, the variable's definition, then VMBuiltins_setVariable's checks and switch. gmlaot.py gives
// such an entry, picked by its bytecode's digest, a second copy of its generated function (aotl_<k>, in aot_late.c,
// linked into late text) where those writes are the setter's own work, inline. The table points at the copy,
// and aotf_<k> stays in its original slot. Where self isn't an instance the copy runs aotf_<k> instead.
// The Old Opera copy and its private helpers use the late-text tail to preserve the Flowey layout.
//
// Each AOT_LATE_SET_* below is VMBuiltins_setVariable's case for its builtin on self with a real value (no
// coercion: coerceIntStoreToReal leaves a real alone, and RValue_toReal of a real is its value), and the site (slow)
// for everything else: no instance, a struct, any other type. A tracing build always takes the site, which logs.
#ifndef AOT_LATE_COPY_H
#define AOT_LATE_COPY_H

#if defined(CTRPORT_TARGET_O3DS) && !defined(AOT_SHARED_HELPERS)
#include "vm.h"
// vm_aot.h defines its helpers once per translation unit. Of the current late copies,
// only Opera calls the private aotPushVarFast, so this rename leaves both Flowey bodies
// and their helper calls unchanged. The private helper links beside its Opera caller.
#define aotPushVarFast operaPetalPushVarFast
static bool aotPushVarFast(VMContext*, RValue*, int32_t, int32_t)
    __attribute__((section(".text_opera_petal")));
#endif
#include "aot/vm_aot.h"
#include "log.h"
#include "runner.h"
#include "spatial_grid.h"

// self is an instance (not a struct, not none): the copy's case.
static inline bool aotLateSelfIsInstance(VMContext* ctx) {
    Instance* inst = (Instance*) ctx->currentInstance;
    return inst != nullptr && inst->objectIndex != STRUCT_OBJECT_INDEX;
}

#if defined(CTRPORT_TARGET_O3DS) && defined(ENABLE_WAD16)
enum { OPERA_PETAL_NO_SELF, OPERA_PETAL_STORE };

static const char operaPetalNoSelf[] __attribute__((section(".rodata_opera_petal_in_text"))) =
    "Opera petal fallback UNEXPECTED: self is not an instance\n";
#ifdef ENABLE_VM_TRACING
static const char operaPetalStore[] __attribute__((section(".rodata_opera_petal_in_text"))) =
    "Opera petal fallback EXPECTED: VM tracing requires the ordinary angle store\n";
#else
static const char operaPetalStore[] __attribute__((section(".rodata_opera_petal_in_text"))) =
    "Opera petal fallback UNEXPECTED: angle store value is not real\n";
#endif

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((noclone))
#endif
__attribute__((noinline, unused, section(".text_opera_petal")))
static void operaPetalFallback(VMContext* ctx, int reason) {
    Runner* runner = ctx->runner;
    SpatialGrid* grid = runner != nullptr ? runner->spatialGrid : nullptr;
    uint8_t notice = 1;
#ifdef ENABLE_VM_TRACING
    if (reason == OPERA_PETAL_STORE) notice = 2; // An expected notice must leave the unexpected one armed.
#endif
    if (grid != nullptr) {
        if (grid->operaPetalFallbackLogged & notice) return;
        grid->operaPetalFallbackLogged |= notice;
    }
#ifdef ENABLE_VM_TRACING
    if (reason == OPERA_PETAL_STORE) {
        logInfo(operaPetalStore);
        return;
    }
#endif
    logWarn(reason == OPERA_PETAL_NO_SELF ? operaPetalNoSelf : operaPetalStore);
}
#endif

#ifdef ENABLE_VM_TRACING
#define AOT_LATE_SELF_REAL(d, slow, inst_, v_, body) do { slow; } while (0)
#else
#define AOT_LATE_SELF_REAL(d, slow, inst_, v_, body) \
    do { \
        Instance* inst_ = (Instance*) ctx->currentInstance; \
        const RValue* v_ = &S[(d) - 1]; \
        if (__builtin_expect(inst_ != nullptr && inst_->objectIndex != STRUCT_OBJECT_INDEX && v_->type == RVALUE_REAL, 1)) { \
            body \
        } else { \
            slow; \
        } \
    } while (0)
#endif

// x, y, image_xscale, image_yscale: a float, and the spatial grid told when it changes.
#define AOT_LATE_SET_FLOAT_DIRTY(d, field, slow) \
    AOT_LATE_SELF_REAL(d, slow, inst_, v_, { \
        float value_ = (float) v_->real; \
        if (value_ != inst_->field) { \
            inst_->field = value_; \
            SpatialGrid_markInstanceAsDirty(((Runner*) ctx->runner)->spatialGrid, inst_); \
        } \
    })

// image_angle: a GMLReal, likewise.
#define AOT_LATE_SET_REAL_DIRTY(d, field, slow) \
    AOT_LATE_SELF_REAL(d, slow, inst_, v_, { \
        GMLReal value_ = v_->real; \
        if (value_ != inst_->field) { \
            inst_->field = value_; \
            SpatialGrid_markInstanceAsDirty(((Runner*) ctx->runner)->spatialGrid, inst_); \
        } \
    })

// image_index, image_speed, image_alpha: a float.
#define AOT_LATE_SET_FLOAT(d, field, slow) \
    AOT_LATE_SELF_REAL(d, slow, inst_, v_, { inst_->field = (float) v_->real; })

#endif // AOT_LATE_COPY_H
