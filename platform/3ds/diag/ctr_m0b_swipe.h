#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "ctr_place_piece.h"

typedef struct Runner Runner;

typedef struct {
    uint32_t generation;
    int32_t body, marker, sprite, slash, slash2;
    int32_t moving;
} CtrM0bSwipe;

bool CtrM0bSwipe_arm(CtrM0bSwipe* swipe, const Runner* runner, uint32_t generation);
int32_t CtrM0bSwipe_age(const CtrM0bSwipe* swipe, Renderer* renderer, int32_t item,
                       float xscale, float yscale, float angle, float alpha);
uint32_t CtrM0bSwipe_pieces(int32_t age, int32_t hinge, int32_t bandDy,
                           float inkTop, float inkBottom, CtrPlacePiece out[6]);

/* Post-admission continuation of the wrapped Draw query; installs the encounter's sprite client. */
void CtrM0bSwipe_admit(Renderer* renderer);
bool __wrap_CtrLayout_originalTwin(Renderer* renderer);
