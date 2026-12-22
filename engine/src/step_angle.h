#pragma once

#include "vm.h"

void StepExact_beginAngleRun(VMContext* ctx, VMEventRun* run, int32_t codeIndex, int32_t eventType,
                             int32_t eventSubtype, int32_t ownerObjectIndex);
void StepExact_runAngle(VMContext* ctx, VMEventRun* run, struct Instance* instance);
