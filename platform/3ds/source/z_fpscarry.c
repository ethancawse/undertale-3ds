// Preserve the game pixels under the counter when Bottom gameplay carries up to Top.
#if defined(ENABLE_WAD16) || defined(FPSCARRY_HOST)
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#ifndef FPSCARRY_HOST
#include "ctr_argui_paint.h"
#define FPSCARRY_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_fpscarry")))
#define FPSCARRY_BSS __attribute__((section(".bss_fpscarry_late,\"aw\",%nobits @")))
#else
#define FPSCARRY_CODE
#define FPSCARRY_BSS
#endif

// The CPU paint starts at (2,2), at most eleven glyph columns by twelve
// rows, with scale 1..3. Save continuous BGR8 spans in LCD column order.
enum { CARRY_SX = 11, CARRY_SY = 12, CARRY_MAX_SCALE = 3, CARRY_BPP = 3, CARRY_STRIDE = 240 * CARRY_BPP };
typedef struct {
    const void* page;
    unsigned scale;
    uint8_t underlay[CARRY_SX * CARRY_SY * CARRY_BPP * CARRY_MAX_SCALE * CARRY_MAX_SCALE];
} FpsCarryPage;
static FpsCarryPage fpsCarry[2] FPSCARRY_BSS;

// Stock transfers replace exactly one page at a time. The queue serializes
// its destination lookup and swap painter, and moves drain it before copying
// or seeding a carry. The spare and shown page may have different art/scale.
FPSCARRY_CODE void CtrFpscarry_invalidate(const void* page) {
    if (fpsCarry[0].page == page) fpsCarry[0].page = NULL;
    if (fpsCarry[1].page == page) fpsCarry[1].page = NULL;
}

FPSCARRY_CODE void CtrFpscarry_reset(void) {
    fpsCarry[0].page = fpsCarry[1].page = NULL;
}

static inline FpsCarryPage* carryPage(const void* page) {
    if (fpsCarry[0].page == page) return &fpsCarry[0];
    if (fpsCarry[1].page == page) return &fpsCarry[1];
    return NULL;
}

static inline unsigned carryCropOffset(unsigned span) { return 3u * CARRY_STRIDE - 2u * CARRY_BPP - span; }

FPSCARRY_CODE void CtrFpscarry_remember(const void* page, unsigned scale) {
    if (carryPage(page)) return;
    FpsCarryPage* keep = &fpsCarry[fpsCarry[0].page != NULL];
    unsigned span = CARRY_SY * CARRY_BPP * scale, cols = CARRY_SX * scale;
    const uint8_t* from = (const uint8_t*)page + carryCropOffset(span);
    uint8_t* to = keep->underlay;
    for (unsigned x = 0; x < cols; ++x, from += CARRY_STRIDE, to += span) memcpy(to, from, span);
    keep->scale = scale;
    keep->page = page;
}

FPSCARRY_CODE void CtrFpscarry_mirror(void* dst, const void* src, size_t bytes) {
    memcpy(dst, src, bytes);
    // A freshly carried Bottom frame is the first (and only) owner.
    if (fpsCarry[0].page != src) return;
    unsigned scale = fpsCarry[0].scale;
    memcpy(fpsCarry[1].underlay, fpsCarry[0].underlay, CARRY_SX * CARRY_SY * CARRY_BPP * scale * scale);
    fpsCarry[1].scale = scale;
    fpsCarry[1].page = dst;
}

FPSCARRY_CODE void* CtrFpscarry_gameCopy(void* dst, const void* src, size_t bytes) {
    memcpy(dst, src, bytes);
    const FpsCarryPage* keep = carryPage(src);
    if (keep) {
        unsigned span = CARRY_SY * CARRY_BPP * keep->scale, cols = CARRY_SX * keep->scale;
        const uint8_t* from = keep->underlay;
        uint8_t* to = (uint8_t*)dst + carryCropOffset(span);
        for (unsigned x = 0; x < cols; ++x, from += span, to += CARRY_STRIDE) memcpy(to, from, span);
    }
    return dst;
}
#endif
