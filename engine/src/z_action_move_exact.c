/* Give the late copy a distinct symbol from the engine's retained conversions. */
#define RValue_toRealOther ActionMove_toRealOther
#include "vm_builtins.h"
#include "runner.h"

#if defined(ENABLE_WAD16)
#if defined(__3DS__) && defined(__GNUC__)
#define ACTION_MOVE_TEXT __attribute__((section(".text_action_move_exact")))
#define ACTION_MOVE_RODATA __attribute__((section(".rodata_action_move_exact")))
#else
#define ACTION_MOVE_TEXT
#define ACTION_MOVE_RODATA
#endif

static const float angles[9] ACTION_MOVE_RODATA = {
    225, 270, 315,
    180,   0,   0,
    135,  90,  45,
};

ACTION_MOVE_TEXT RValue RNGExact_action_move(VMContext* ctx, RValue* args, MAYBE_UNUSED int32_t count) {
    char* dirs = RValue_toString(args[0], ctx->runner->dataWin);
    GMLReal speed = RValue_toReal(args[1]);
    unsigned enabled = 0;
    for (unsigned cell = 0; cell < 9 && dirs[cell] != '\0'; cell++) {
        if (dirs[cell] == '1') enabled |= 1u << cell;
    }
    free(dirs);
    if (!enabled) return RValue_makeUndefined();

    // GM 1.4 samples the whole grid until it hits an enabled cell, even for a singleton.
    unsigned pick;
    do {
        pick = Random_nextUInt32(&ctx->runner->random) % 9u;
    } while (!(enabled & (1u << pick)));

    Instance* inst = ctx->currentInstance;
    if (inst != nullptr) {
        inst->direction = angles[pick];
        if (pick == 4) {
            inst->speed = 0;
        } else if (ctx->actionRelativeFlag) {
            inst->speed += (float) speed;
        } else {
            inst->speed = (float) speed;
        }
        Instance_computeComponentsFromSpeed(inst);
    }
    return RValue_makeUndefined();
}
#endif
