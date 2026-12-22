#ifndef COMPOSE_READ_COVER_H
#define COMPOSE_READ_COVER_H

#include <stdbool.h>
#include <stdint.h>

#ifndef COMPOSE_READ_COVER_CODE
#define COMPOSE_READ_COVER_CODE static inline
#endif
#ifndef COMPOSE_READ_COVER_HELPER
#define COMPOSE_READ_COVER_HELPER static inline
#endif

#define COMPOSE_READ_COVER_MAX 6

typedef struct {
    float x0, y0, x1, y1; // half-open geometry in 320x240 view units
} ComposeCoverRect;

typedef struct {
    uint16_t x0, y0, x1, y1;
} ComposeCoverPixels;

typedef struct {
    ComposeCoverPixels pc[COMPOSE_READ_COVER_MAX];
    ComposeCoverPixels sample[COMPOSE_READ_COVER_MAX];
    uint8_t count;
    bool mismatch, unknown, overflow;
} ComposeReadCover;

COMPOSE_READ_COVER_CODE void Compose_coverMismatch(ComposeReadCover* cover, bool unknown) {
    cover->mismatch = true;
    cover->unknown |= unknown;
    cover->count = 0;
}

static inline ComposeCoverRect Compose_coverIntersect(ComposeCoverRect a, ComposeCoverRect b) {
    return (ComposeCoverRect) {a.x0 > b.x0 ? a.x0 : b.x0, a.y0 > b.y0 ? a.y0 : b.y0,
                               a.x1 < b.x1 ? a.x1 : b.x1, a.y1 < b.y1 ? a.y1 : b.y1};
}

COMPOSE_READ_COVER_HELPER uint16_t Compose_coverEdge(float edge, uint16_t limit) {
    if (!(edge > 0.0f)) return 0;
    if (edge >= limit) return limit;
    uint16_t whole = (uint16_t) edge;
    return whole + (edge > whole);
}

COMPOSE_READ_COVER_HELPER ComposeCoverPixels Compose_coverRaster(ComposeCoverRect rect, unsigned scale) {
    if (!(rect.x0 < rect.x1 && rect.y0 < rect.y1)) return (ComposeCoverPixels) {0};
    // Count centres strictly inside the paint, with more than one 1/16-pixel raster step of clearance.
    const float inset = 0.0625f + 0.0009765625f;
    return (ComposeCoverPixels) {
        Compose_coverEdge(rect.x0 * scale - 0.5f + inset, 320 * scale),
        Compose_coverEdge(rect.y0 * scale - 0.5f + inset, 240 * scale),
        Compose_coverEdge(rect.x1 * scale - 0.5f - inset, 320 * scale),
        Compose_coverEdge(rect.y1 * scale - 0.5f - inset, 240 * scale),
    };
}

COMPOSE_READ_COVER_CODE void Compose_coverAdd(ComposeReadCover* cover, ComposeCoverRect rect, ComposeCoverRect placed,
                                             float dx, float dy, uint32_t alpha, bool normalBlend, bool certified, bool submitted) {
    if (alpha != 255 || !normalBlend || !certified || !submitted) return;
    // Pull the sampled panel's integer translation back to the PC view. Its native texels can have different
    // neighbours at a box edge, so tile the two pixel grids independently.
    placed.x0 -= dx;
    placed.y0 -= dy;
    placed.x1 -= dx;
    placed.y1 -= dy;
    if (cover->count == COMPOSE_READ_COVER_MAX) {
        cover->overflow = true;
        return;
    }
    cover->pc[cover->count] = Compose_coverRaster(rect, 2);
    cover->sample[cover->count++] = Compose_coverRaster(placed, 1);
}

COMPOSE_READ_COVER_HELPER bool Compose_coverTiled(const ComposeCoverPixels* tiles, uint32_t count, ComposeCoverPixels read) {
    // Cover one row, then advance to the first row where one of the chosen tiles ends.
    for (uint32_t y = read.y0; y < read.y1;) {
        uint32_t next = read.y1;
        for (uint32_t x = read.x0; x < read.x1;) {
            uint32_t right = x, bottom = next;
            for (uint32_t i = 0; i < count; i++) {
                const ComposeCoverPixels* rect = &tiles[i];
                if (rect->y0 <= y && y < rect->y1 && rect->x0 <= x && right < rect->x1) {
                    right = rect->x1;
                    bottom = rect->y1;
                }
            }
            if (right == x) return false;
            if (bottom < next) next = bottom;
            x = right;
        }
        y = next;
    }
    return true;
}

// Both rectangles must be nonempty and within their respective pixel grids.
COMPOSE_READ_COVER_CODE bool Compose_coverBoth(const ComposeReadCover* cover, ComposeCoverPixels pc, ComposeCoverPixels sample) {
    return cover->mismatch && !cover->unknown && !cover->overflow &&
           Compose_coverTiled(cover->pc, cover->count, pc) && Compose_coverTiled(cover->sample, cover->count, sample);
}

COMPOSE_READ_COVER_CODE bool Compose_coverContains(const ComposeReadCover* cover, ComposeCoverPixels pc) {
    if (pc.x0 >= pc.x1 || pc.y0 >= pc.y1 || pc.x1 > 640 || pc.y1 > 480) return false;
    // The copy uses nearest sampling on the half-resolution target. Include every texel the logical request
    // touches, including the final texel when the right or bottom coordinate is odd.
    ComposeCoverPixels sample = {pc.x0 / 2, pc.y0 / 2, (pc.x1 + 1) / 2, (pc.y1 + 1) / 2};
    return Compose_coverBoth(cover, pc, sample);
}

// Missing ink's pixels: `missing` is in PC view pixels, the read's pixels that can hold ink its
// map lacks (Compose_missingRect). The covers after the last missing draw must hold each of them on the read's own map,
// on the native grid alone (`sample`, the pixels the copy takes). There, the map with the ink drawn and then the opaque
// cover equals the map with the cover only. Each sampled centre lies more than 1/16 px inside a cover
// (Compose_coverRaster), so no answer rests on a rasterizer's tie rule, the hardware's included. The PC grid is not
// asked: the copy is made of the map's native pixels. The whole-read cover above still asks both grids.
COMPOSE_READ_COVER_CODE bool Compose_coverMissing(const ComposeReadCover* cover, ComposeCoverPixels missing) {
    if (missing.x0 >= missing.x1 || missing.y0 >= missing.y1 || missing.x1 > 320 || missing.y1 > 240) return false;
    return cover->mismatch && !cover->unknown && !cover->overflow && Compose_coverTiled(cover->sample, cover->count, missing);
}

#endif
