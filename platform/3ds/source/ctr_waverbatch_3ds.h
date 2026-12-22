#pragma once

#include "ctr_waverbatch.h"
#include "ctr_stripfront.h"

unsigned CtrM0b_waver(Renderer* renderer, int32_t tpag, const CtrStripPart* rows, unsigned count, uint32_t colour, float alpha);
unsigned CtrWaver_emitGuard(Renderer* renderer, const RendererVtable* inner, int32_t tpag);
void CtrWaver_emit(Renderer* renderer, int32_t tpag, const CtrStripPart* rows, unsigned count, uint32_t colour, float alpha,
                   const RendererVtable* inner);
