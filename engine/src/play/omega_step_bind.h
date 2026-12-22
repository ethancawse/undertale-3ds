#ifndef OMEGA_STEP_BIND_H
#define OMEGA_STEP_BIND_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "data_win.h"
#include "runner.h"
#include "vm.h"
#include "vm_builtins.h"

// The knife SOUL's native Step (play/omega_step.c) bound to the loaded VM program, not to a CODE name.
typedef struct {
    int32_t code, knife, act, heart;
    int32_t vType, vRelx, vRely, vInita, vDd;
    int32_t fExists, fDist, fMove;
} OmegaStepBinding;

static uint32_t omegaStepWord(const uint8_t* bytes, uint32_t at) {
    uint32_t word;
    memcpy(&word, bytes + at, sizeof(word));
    return word;
}

static int32_t omegaStepObject(const DataWin* dw, const char* name) {
    int32_t found = -1;
    for (uint32_t i = 0; i < dw->objt.count; ++i) {
        const GameObject* obj = &dw->objt.objects[i];
        if (!obj->present || obj->name == nullptr || strcmp(obj->name, name) != 0) continue;
        if (found >= 0 || i >= INSTANCE_ID_BASE) return -1;
        found = (int32_t)i;
    }
    return found;
}

static const Variable* omegaStepVar(const DataWin* dw, const uint8_t* bytes, uint32_t at, const char* name) {
    const uint32_t index = omegaStepWord(bytes, at) & 0x07ffffffu;
    if (index >= dw->vari.variableCount) return nullptr;
    const Variable* var = &dw->vari.variables[index];
    return var->instanceType == INSTANCE_SELF && var->name != nullptr && strcmp(var->name, name) == 0 ? var : nullptr;
}

static bool omegaStepBuiltinVar(const DataWin* dw, const uint8_t* bytes, uint32_t at, const char* name, int16_t id) {
    const Variable* var = omegaStepVar(dw, bytes, at, name);
    return var != nullptr && var->varID == VARIABLE_BUILTIN && var->builtinVarId == id;
}

static int32_t omegaStepFunc(const VMContext* vm, const uint8_t* bytes, uint32_t at, const char* name) {
    const uint32_t index = omegaStepWord(bytes, at);
    const Func* func = &vm->dataWin->func;
    if (index >= func->functionCount || index >= vm->funcCallCacheCount) return -1;
    const char* actual = func->functions[index].name;
    return actual != nullptr && strcmp(actual, name) == 0 && vm->funcCallCache[index].builtin != nullptr
        ? (int32_t)index : -1;
}

// Call once per loaded program, after VM_create has patched references and resolved builtins but before CODE
// is spilled. Never load bytecode here: refusal must also leave VM/data caches alone. The result holds IDs only.
static bool OmegaStep_bind(VMContext* vm, OmegaStepBinding* out) {
    const DataWin* dw = vm->dataWin;
    if (dw->gen8.wadVersion != 16) return false;

    OmegaStepBinding b;
    b.knife = omegaStepObject(dw, "obj_6knife");
    if (b.knife < 0) return false;
    const ObjectEventList* steps = &dw->objt.objects[b.knife].eventLists[EVENT_STEP];
    const ObjectEvent* step = nullptr;
    for (uint32_t i = 0; i < steps->eventCount; ++i) {
        const ObjectEvent* event = &steps->events[i];
        if (event->eventSubtype != STEP_NORMAL) continue;
        if (step != nullptr || event->actionCount != 1) return false;
        step = event;
    }
    if (step == nullptr) return false;
    b.code = step->actions[0].codeId;
    if ((uint32_t)b.code >= dw->code.count) return false;
    const CodeEntry* code = &dw->code.entries[b.code];
    if (!code->present || code->length != 996 || code->offset != 0 || code->argumentsCount != 0 ||
        code->localsCount != 1 || code->bytecode == nullptr) return false;

    // Like aotMatches: the complete patched blob pins control flow, stack types, constants and every operand
    // occurrence. Steam and GOG 1.08 have the same pin. Separately check what the operand indices resolve to.
    const uint8_t* bytes = code->bytecode;
    uint64_t digest = UINT64_C(0xcbf29ce484222325);
    for (uint32_t i = 0; i < code->length; ++i)
        digest = (digest ^ bytes[i]) * UINT64_C(0x100000001b3);
    if (digest != UINT64_C(0x34ef67bf748dfb4e)) return false;

    b.act = (uint16_t)omegaStepWord(bytes, 0x030);   // instance_exists argument; also the placement reads
    b.heart = (uint16_t)omegaStepWord(bytes, 0x2dc); // distance_to_object argument; also the movement reads
    if (b.act != omegaStepObject(dw, "obj_6knife_act") || b.heart != omegaStepObject(dw, "obj_vsflowey_heart"))
        return false;

    // Phase-major execution must not write to a knife that is also eligible as an ACT/heart target through
    // inheritance. The two targets are distinct from the knife by the object checks above.
    uint32_t hops = 0;
    for (int32_t parent = dw->objt.objects[b.knife].parentId; parent >= 0; parent = dw->objt.objects[parent].parentId) {
        if ((uint32_t)parent >= dw->objt.count || ++hops >= dw->objt.count || parent == b.act || parent == b.heart)
            return false;
    }

    // No other declared Step may use this code. Inherited dispatch must still be gated by the caller on the
    // concrete knife object, owner, Step subtype and code index, not on a code index alone.
    for (uint32_t i = 0; i < dw->objt.count; ++i) {
        steps = &dw->objt.objects[i].eventLists[EVENT_STEP];
        for (uint32_t j = 0; j < steps->eventCount; ++j) {
            const ObjectEvent* event = &steps->events[j];
            if (event == step) continue;
            for (uint32_t k = 0; k < event->actionCount; ++k)
                if (event->actions[k].codeId == b.code) return false;
        }
    }

    // One reference per distinct variable; the digest pins every repeat, including the stock-only shake branch.
    const Variable* vars[] = {
        omegaStepVar(dw, bytes, 0x004, "type"), omegaStepVar(dw, bytes, 0x04c, "relx"),
        omegaStepVar(dw, bytes, 0x068, "rely"), omegaStepVar(dw, bytes, 0x08c, "inita"),
        omegaStepVar(dw, bytes, 0x2f0, "dd"), omegaStepVar(dw, bytes, 0x23c, "shake"),
    };
    for (unsigned i = 0; i < sizeof(vars) / sizeof(vars[0]); ++i) {
        if (vars[i] == nullptr || vars[i]->varID < 0) return false;
        for (unsigned j = 0; j < i; ++j)
            if (vars[i]->varID == vars[j]->varID) return false;
    }
    b.vType = vars[0]->varID;
    b.vRelx = vars[1]->varID;
    b.vRely = vars[2]->varID;
    b.vInita = vars[3]->varID;
    b.vDd = vars[4]->varID;
    if (!omegaStepBuiltinVar(dw, bytes, 0x054, "x", BUILTIN_VAR_X) ||
        !omegaStepBuiltinVar(dw, bytes, 0x070, "y", BUILTIN_VAR_Y) ||
        !omegaStepBuiltinVar(dw, bytes, 0x084, "image_angle", BUILTIN_VAR_IMAGE_ANGLE) ||
        !omegaStepBuiltinVar(dw, bytes, 0x0a8, "room_height", BUILTIN_VAR_ROOM_HEIGHT) ||
        !omegaStepBuiltinVar(dw, bytes, 0x0c8, "sprite_width", BUILTIN_VAR_SPRITE_WIDTH) ||
        !omegaStepBuiltinVar(dw, bytes, 0x16c, "room_width", BUILTIN_VAR_ROOM_WIDTH) ||
        !omegaStepBuiltinVar(dw, bytes, 0x344, "speed", BUILTIN_VAR_SPEED)) return false;

    b.fExists = omegaStepFunc(vm, bytes, 0x03c, "instance_exists");
    b.fDist = omegaStepFunc(vm, bytes, 0x2e8, "distance_to_object");
    b.fMove = omegaStepFunc(vm, bytes, 0x320, "move_towards_point");
    if (b.fExists < 0 || b.fDist < 0 || b.fMove < 0 || omegaStepFunc(vm, bytes, 0x26c, "random") < 0)
        return false;

    *out = b;
    return true;
}

#endif
