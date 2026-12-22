// bottomflip's state (the late code at the end of ctr_frame_pacer.c): its types alone, shared with
// the fight gallery's frame trace (z_fightgal.c), which reads the shown counts. Types only: no object changes.
#pragma once

#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t shown[4], judder, replaced, same;
} CtrBfCounts;

typedef struct {
    // Presents per screen (any thread, atomic) and the count seen at the last bottom vblank.
    uint32_t seq[2], seen[2];
    // Bottom vblanks counted here; each screen's last shown one and the interval before.
    uint32_t vblanks, lastShown[2], prevInterval[2];
    bool lastShownValid[2];
    // The kept bottom present (pace's lock held to change it).
    bool kept;
    unsigned keptSwap;
    const void* keptA;
    const void* keptB;
    u32 keptStride, keptMode;
    // Each screen's last presented buffer: a present of the same one is a single buffer's (the transfer, not the
    // present, changes the picture).
    const void* lastFb[2];
    // The GSP event thread (seen at the bottom's vblank callback).
    Thread gspThread;
    // This window's counts (pace's lock held), and the held flips moved to the bottom's vblank.
    CtrBfCounts counts[2];
    uint32_t moved;
} CtrBfState;

// NULL until the pacer starts; 1 if that allocation failed.
extern CtrBfState* CtrBottomflip_state;
