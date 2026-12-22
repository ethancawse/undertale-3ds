#pragma once

#include "collision.h"

bool StepExact_rotatedInsideRoom(Runner* runner, Instance* inst, int32_t width, int32_t height);
bool StepExact_rotatedCollisionMiss(Runner* runner, Instance* inst, const InstanceBBox* other);
void StepExact_restoreSolidPositions(Runner* runner, Instance* self, Instance* other);
