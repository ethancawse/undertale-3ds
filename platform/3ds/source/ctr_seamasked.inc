// seamEmitRegionAsked's text (ctr_renderer.c says what it does), included by ctr_renderer.c in two forms.
// SEAM_CAMERA 0 is seamEmitRegionAsked in every build: no copy for a region whose first tile is of 32 or 24
// bits a texel, so its tokens, and in the two-camera build its code and place, are the camera-off build's. SEAM_CAMERA 1,
// the two-camera build's only, is seamEmitRegionAskedMixed: such a region is asked for too while mixed copies may be
// made (CTR_SEAM_MIXED_ON; z_seamcopy.c's seamFits decides).
#if SEAM_CAMERA
static inline __attribute__((always_inline)) void seamEmitRegionAskedMixed(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1,
                                                                          float sy1, const float* px, const float* py, const CtrColor* c) {
#else
static void SEAM_TEXT seamEmitRegionAsked(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1, const float* px, const float* py,
                                          const CtrColor* c) {
#endif
    int32_t tw = page->tileW, th = page->tileH;
    if (!CtrSeam_knownNoFit(r->frame) && 0 < tw && 0 < th && (tw & (tw - 1)) == 0 && (th & (th - 1)) == 0) {
        // Truncated corners in one tile have equal bits above the tile's size, so a draw that fails this lies in one tile
        // (or starts left of or above the page, which has no copy: the sign bit makes the difference negative).
        int32_t ix0 = (int32_t) sx0, iy0 = (int32_t) sy0, ix1 = (int32_t) sx1, iy1 = (int32_t) sy1;
        if ((ix0 ^ ix1) < tw && (iy0 ^ iy1) < th) {
            CtrSeam_noCopy(r->frame);
        } else if (CtrSeam_demand(ix0 < ix1 ? ix0 : ix1, iy0 < iy1 ? iy0 : iy1)) {
            // The tiles emitPageTiles takes (it works them out again, dividing: a power of two's reciprocal gives the same).
            union {
                uint32_t u;
                float f;
            } rw = {(uint32_t) (127 - __builtin_ctz((unsigned) tw)) << 23}, rh = {(uint32_t) (127 - __builtin_ctz((unsigned) th)) << 23};
            float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
            float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
            int32_t tx0 = (int32_t) (minX * rw.f), tx1 = (int32_t) ((maxX - 0.001f) * rw.f);
            int32_t ty0 = (int32_t) (minY * rh.f), ty1 = (int32_t) ((maxY - 0.001f) * rh.f);
            // Spanning tiles, and none of what no copy can hold (z_seamcopy.c's seamFits, which rounds the texels out and
            // so finds as many tiles or more, as wide or wider): more than 2 x 2 tiles, across a seam a tile less a texel
            // wide or high (its parts would meet), or a first tile of 32 or 24 bits a texel (unless mixed copies may be made).
            bool may = (tx0 != tx1 || ty0 != ty1) && 1 >= tx1 - tx0 && 1 >= ty1 - ty0 && 0.0f <= minX && 0.0f <= minY && page->tilesX > tx0 &&
                       page->tilesY > ty0 && (tx0 == tx1 || (float) (tw - 1) > maxX - minX) && (ty0 == ty1 || (float) (th - 1) > maxY - minY);
            if (may) {
                const CtrTile* t = &page->tiles[ty0 * page->tilesX + tx0];
#if SEAM_CAMERA
                may = CTR_SEAM_MIXED_ON || !(t->valid && (t->format == CTR_TILE_RGBA8 || t->format == CTR_TILE_RGB8));
#else
                may = !(t->valid && (t->format == CTR_TILE_RGBA8 || t->format == CTR_TILE_RGB8));
#endif
            }
            if (!may) {
                CtrSeam_noCopy(r->frame);
            } else {
                bool uniform = c[0].r == c[1].r && c[0].g == c[1].g && c[0].b == c[1].b && c[0].a == c[1].a && c[0].r == c[2].r && c[0].g == c[2].g &&
                               c[0].b == c[2].b && c[0].a == c[2].a && c[0].r == c[3].r && c[0].g == c[3].g && c[0].b == c[3].b && c[0].a == c[3].a;
                if (uniform && c[0].a != 0 && sx1 != sx0 && sy1 != sy0) {
                    const SeamCopy* k = seamLookup(r, page, minX, minY, maxX, maxY);
                    if (k != nullptr) {
#ifdef CTRPORT_SEAM_CHECK
                        seam.checkRegion++;
#endif
                        seamDraw(r, k, page, sx0, sy0, sx1, sy1, px, py, c);
                        return;
                    }
                }
            }
        }
    }
    emitPageTiles(r, page, sx0, sy0, sx1, sy1, px, py, c);
}
