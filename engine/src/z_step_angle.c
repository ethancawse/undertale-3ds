// An event run can perform an angle add directly after proving the bytecode
// and the instance's values. A true condition runs the whole original event.
#if defined(CTRPORT_EXACT_STEP) && !defined(ENABLE_VM_TRACING) && !defined(ENABLE_VM_GML_PROFILER)
#include "step_exact.h"
#include "runner.h"
#include "step_angle.h"
#include "vm_builtins.h"
#include "vm_fastpath.h"

#define STEP_ANGLE_TEXT __attribute__((noipa, section(".text_stepangle")))
#define STEP_ANGLE_HELPER __attribute__((section(".text_stepangle")))
#define VARIABLE_TYPES ((GML_TYPE_VARIABLE << 4) | GML_TYPE_VARIABLE)

static struct {
    const VMEventRun* run;
    GMLReal constant;
    int32_t addend, condition;
    uint8_t compare;
    bool constantFirst;
} angleStep;

static uint32_t readWord(const uint8_t* bytes) {
    uint32_t word;
    memcpy(&word, bytes, sizeof(word));
    return word;
}

static const Variable* plainVariable(const DataWin* data, const uint8_t* operand) {
    uint32_t ref = readWord(operand);
    uint32_t index = ref & UINT32_C(0x07ffffff);
    if (((ref >> 24) & 0xf8u) != VARTYPE_NORMAL || index >= data->vari.variableCount) return nullptr;
    return &data->vari.variables[index];
}

static bool angleVariable(const Variable* variable) {
    return variable != nullptr && variable->varID == VARIABLE_BUILTIN && variable->builtinVarId == BUILTIN_VAR_IMAGE_ANGLE;
}

static bool selfScope(uint32_t word) {
    int16_t scope = (int16_t) word;
    return scope == INSTANCE_SELF || scope == INSTANCE_BUILTIN;
}

static STEP_ANGLE_HELPER bool pushesAngle(const DataWin* data, const uint8_t* bytes) {
    uint32_t word = readWord(bytes);
    uint32_t opcode = word >> 24;
    return (opcode == OP_PUSH || opcode == OP_PUSHBLTN) && ((word >> 16) & 0xfu) == GML_TYPE_VARIABLE &&
           selfScope(word) && angleVariable(plainVariable(data, bytes + 4));
}

static STEP_ANGLE_HELPER int32_t selfSlot(const DataWin* data, const uint8_t* bytes) {
    uint32_t word = readWord(bytes);
    if (word != ((uint32_t) OP_PUSH << 24 | (uint32_t) GML_TYPE_VARIABLE << 16 | (uint16_t) INSTANCE_SELF)) return -1;
    const Variable* variable = plainVariable(data, bytes + 4);
    return variable != nullptr ? variable->varID : -1;
}

static uint32_t readConstant(const uint8_t* bytes, uint32_t available, GMLReal* value) {
    if (available < 4) return 0;
    uint32_t word = readWord(bytes);
    uint32_t opcode = word >> 24;
    uint32_t type = (word >> 16) & 0xfu;
    if (opcode == OP_PUSHI && type == GML_TYPE_INT16) {
        *value = (int16_t) word;
        return 4;
    }
    if (opcode == OP_PUSH && type == GML_TYPE_INT32 && available >= 8) {
        *value = (int32_t) readWord(bytes + 4);
        return 8;
    }
    if (opcode == OP_PUSH && type == GML_TYPE_DOUBLE && available >= 12) {
        double constant;
        memcpy(&constant, bytes + 4, sizeof(constant));
        *value = (GMLReal) constant;
        return 12;
    }
    return 0;
}

STEP_ANGLE_TEXT void StepExact_beginAngleRun(VMContext* ctx, VMEventRun* run, int32_t codeIndex, int32_t eventType,
                                             int32_t eventSubtype, int32_t ownerObjectIndex) {
    VM_beginEventRunGuard(ctx, run, codeIndex, eventType, eventSubtype, ownerObjectIndex);
    angleStep.run = nullptr;
    const uint8_t* bytes = run->bytecode;
    uint32_t length = run->code->length;
    if (eventType != EVENT_STEP || eventSubtype != STEP_NORMAL || run->code->offset != 0 || bytes == nullptr ||
        length < 28 || length % 4 != 0 || ctx->dataWin->gen8.wadVersion != 16) return;

    const DataWin* data = ctx->dataWin;
    int32_t addend;
    if (pushesAngle(data, bytes)) addend = selfSlot(data, bytes + 8);
    else if (pushesAngle(data, bytes + 8)) addend = selfSlot(data, bytes);
    else return;
    if (addend < 0 || readWord(bytes + 16) >> 16 != (OP_ADD << 8 | VARIABLE_TYPES)) return;
    uint32_t pop = readWord(bytes + 20);
    if (pop >> 16 != (OP_POP << 8 | VARIABLE_TYPES) || !selfScope(pop) || !angleVariable(plainVariable(data, bytes + 24))) return;
    if (ctx->runner == nullptr || !ctx->runner->collisionCompatibilityMode || !StepExact_enabled()) return;
#ifdef CTRPORT_FLIGHT_PLAY
    if (CtrFlight_usesActorFloor(CtrPlay_flight(ctx->runner), codeIndex)) return;
#endif

    int32_t condition = -1;
    GMLReal constant = 0;
    uint8_t compare = 0;
    bool constantFirst = false;
    if (length != 28) {
        uint32_t at = 28;
        if (length - at >= 8) condition = selfSlot(data, bytes + at);
        constantFirst = condition < 0;
        if (!constantFirst) at += 8;
        uint32_t constantSize = readConstant(bytes + at, length - at, &constant);
        if (constantSize == 0) return;
        at += constantSize;
        if (constantFirst) {
            if (length - at < 8) return;
            condition = selfSlot(data, bytes + at);
            if (condition < 0) return;
            at += 8;
        }
        if (length - at < 8) return;
        uint32_t cmp = readWord(bytes + at);
        compare = (cmp >> 8) & 0xffu;
        if (cmp >> 24 != OP_CMP || compare - 1u > 5u) return;
        at += 4;
        uint32_t branch = readWord(bytes + at);
        int32_t jump = ((int32_t) (branch << 9)) >> 7;
        if (branch >> 24 != OP_BF || jump <= 0 || (uint32_t) jump != length - at) return;
    }

    angleStep.run = run;
    angleStep.addend = addend;
    angleStep.condition = condition;
    angleStep.constant = constant;
    angleStep.compare = compare;
    angleStep.constantFirst = constantFirst;
}

static bool applyAngle(VMContext* ctx, Instance* inst) {
    if (inst == nullptr || inst->objectIndex == STRUCT_OBJECT_INDEX) return false;
    const RValue* slot = IntRValueHashMap_findSlot(&inst->selfVars, angleStep.addend);
    if (slot == nullptr || !vmIsPlainNumber(slot->type)) return false;
    GMLReal addend = slot->type == RVALUE_INT32 ? (GMLReal) slot->int32 : slot->real;
    if (!isfinite(addend) || !isfinite(inst->imageAngle)) return false;

    if (angleStep.compare != 0) {
        const RValue* cond = IntRValueHashMap_findSlot(&inst->selfVars, angleStep.condition);
        if (cond == nullptr || !vmIsPlainNumber(cond->type)) return false;
        GMLReal value = cond->type == RVALUE_INT32 ? (GMLReal) cond->int32 : cond->real;
        // Keep the bytecode's order. Swapping the operator is wrong for NaN:
        // vmCmpOrder returns +1 for an unordered subtraction in either order.
        GMLReal diff = angleStep.constantFirst ? angleStep.constant - value : value - angleStep.constant;
        if (vmCmpHolds(vmCmpOrder(diff), angleStep.compare)) return false;
    }

    GMLReal next = inst->imageAngle + addend;
    if (next != inst->imageAngle) {
        inst->imageAngle = next;
        SpatialGrid_markInstanceAsDirty(ctx->runner->spatialGrid, inst);
    }
    return true;
}

STEP_ANGLE_TEXT void StepExact_runAngle(VMContext* ctx, VMEventRun* run, Instance* inst) {
    if (angleStep.run == run && applyAngle(ctx, inst)) return;
    VM_runEventGuarded(ctx, run, inst);
}
#endif
