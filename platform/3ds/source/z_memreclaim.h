// memreclaim's top screen buffers (z_memreclaim.c): the rule alone, with no 3DS header, so the host test
// (tools/analysis/test_memreclaim.py) compiles this file as it is.
#ifndef Z_MEMRECLAIM_H
#define Z_MEMRECLAIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// libctru 2.7's gfxInitDefault makes each of the top screen's two buffers for 800x240 RGB8: the wide mode's 800
// columns, or the 3D mode's right eye at 288,000 B in. Without either mode one eye's 400x240 is all the screen shows.
#define MEMRECLAIM_TOP_FULL 576000u
#define MEMRECLAIM_TOP_HALF 288000u

// How many top buffers gfxInitDefault may make half size: both when the console has neither wide nor 3D (the
// original 2DS: CtrDisplay_queryCaps), none when it has either. The renderer turns wide and 3D on only where the same
// caps allow them (ctr_renderer.c: d->topMode == TOP_MODE_WIDE && r->displayCaps.wide, ... && r->displayCaps.stereo).
static inline uint8_t Memreclaim_topTrims(bool wide, bool stereo) {
    return wide || stereo ? 0u : 2u;
}

// The size gfxInitDefault's allocation gets: a full top buffer while trims are left (each takes one), any other
// size as asked.
static inline size_t Memreclaim_topSize(uint8_t* trims, uint8_t* trimmed, size_t size) {
    if (*trims == 0 || size != MEMRECLAIM_TOP_FULL) return size;
    (*trims)--;
    (*trimmed)++;
    return MEMRECLAIM_TOP_HALF;
}

// Worker stacks (UNDERTALE Old only; a stackpeak test build keeps the full ones, to measure each thread's high-water
// mark): the decode and opener threads 128 -> 24 KiB, the sound loader 64 -> 16, the texture packer 64 -> 24, the tile
// reader, the save writer and the ADPCM worker 32 -> 16. libctru's stacks have no guard page, so each size is at
// least twice the peak measured on an original 2DS with the full stacks.
#if defined(CTRPORT_TARGET_O3DS) && !defined(ENABLE_WAD17) && !defined(CTRPORT_STACKPEAK)
#define MEMRECLAIM_SMALL_STACKS 1
#else
#define MEMRECLAIM_SMALL_STACKS 0
#endif

#endif
