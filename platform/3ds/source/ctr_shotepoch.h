// Bench/test target captures describe rendered content, not LCD delivery.
#ifndef CTRPORT_SHOTEPOCH_H
#define CTRPORT_SHOTEPOCH_H
#include <stdbool.h>
#include <stdint.h>
#include <3ds.h>

typedef struct {
    uint32_t publication, observed, vblank;
    bool publicationValid, held, pending;
} CtrShotepoch;

void CtrShotepoch_snapshot(gfxScreen_t screen, CtrShotepoch* out);
#endif
