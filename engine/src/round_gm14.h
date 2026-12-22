#ifndef BS_ROUND_GM14_H
#define BS_ROUND_GM14_H

#include "vm.h"

RValue MoveSnap_move(VMContext* ctx, RValue* args, int32_t argCount);
RValue MoveSnap_action(VMContext* ctx, RValue* args, int32_t argCount);
GMLReal Gm14_round(GMLReal value);
float Gm14_roundf(float value);
int32_t Gm14_lerpColor(int32_t color1, int32_t color2, float amount);
uint32_t Gm14_particleColour(uint32_t from, uint32_t to, GMLReal amount);
RValue Gm14_mergeColor(VMContext* ctx, RValue* args, int32_t argCount);
RValue Gm14_drawHealthbar(VMContext* ctx, RValue* args, int32_t argCount);

#endif
