// Included by z_seamcopy.c for the retained uniform slots and for the appended camera paths.
#if SEAM_CAMERA || defined(SEAM_VALIDATE)
// Whether the tiles k copied still hold what it copied: each one copied resident with the same texels, each one
// left out still clear.
static bool SEAM_VARIANT_TEXT seamCurrent(const SeamCopy* k) {
#if SEAM_CAMERA
    const uint8_t (*formats)[2] = CtrSeam_formats[k->slot];
#endif
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            const CtrTile* t = &k->page->tiles[(k->ty0 + l) * k->page->tilesX + k->tx0 + m];
            if (k->data[l][m] == nullptr ? t->valid : !t->valid || t->tex.data != k->data[l][m] || t->format != SEAM_CAPTURED_FORMAT) return false;
        }
    }
    return true;
}
#endif

#if SEAM_CAMERA || defined(SEAM_PLAN)
// Whether page texels [x0, x1) x [y0, y1) could have a copy: on at most 2 x 2 tiles of 16 bits a texel and the tile
// size, whose parts with their rings, out to whole blocks, don't meet. These are seamLayout's and seamBuild's tests, by shifts (the ARM11
// divides in software) and without their work, so that a region no copy can hold, drawn many times a frame, costs a
// few instructions a draw and is not counted.
static bool SEAM_VARIANT_TEXT seamFits(const CtrPage* page, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t tileW = page->tileW, tileH = page->tileH;
    if (0 >= tileW || 0 >= tileH || (tileW & (tileW - 1)) != 0 || (tileH & (tileH - 1)) != 0) return false;
    int32_t sw = __builtin_ctz((unsigned) tileW), sh = __builtin_ctz((unsigned) tileH);
    int32_t tx0 = x0 >> sw, ty0 = y0 >> sh, tx1 = (x1 - 1) >> sw, ty1 = (y1 - 1) >> sh;
    if (tx1 >= page->tilesX || ty1 >= page->tilesY || tx1 - tx0 > 1 || ty1 - ty0 > 1) return false;
    if (tx1 != tx0) {
        int32_t a = x0 - (tx0 << sw), b = x1 - (tx1 << sw);
        if (((tileW > b ? b : tileW - 1) | 7) >= ((0 < a ? a - 1 : 0) & ~7)) return false;
    }
    if (ty1 != ty0) {
        int32_t a = y0 - (ty0 << sh), b = y1 - (ty1 << sh);
        if (((tileH > b ? b : tileH - 1) | 7) >= ((0 < a ? a - 1 : 0) & ~7)) return false;
    }
#if SEAM_CAMERA
    bool narrow = false, wide = false;
#endif
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            const CtrTile* t = &page->tiles[ty * page->tilesX + tx];
#if SEAM_CAMERA
            // Mixed copies: a tile of 32 or 24 bits a texel may join a 16-bit one (seamLayout).
            if (t->valid && CTR_SEAM_MIXED_ON) {
                if (t->tex.width != tileW || t->tex.height != tileH) return false;
                if (seamBpp(t->format) == 2u) narrow = true;
                else wide = true;
                continue;
            }
#endif
            if (t->valid && (seamBpp(t->format) != 2u || t->tex.width != tileW || t->tex.height != tileH)) return false;
        }
    }
#if SEAM_CAMERA
    if (wide && !narrow) return false;
#endif
    return true;
}

static bool SEAM_VARIANT_TEXT seamLayout(CtrPage* page, int32_t x0, int32_t y0, int32_t x1, int32_t y1, SeamCopy* k, SEAM_RINGS* g) {
    int32_t tileW = page->tileW, tileH = page->tileH;
    int32_t tx0 = x0 / tileW, ty0 = y0 / tileH, tx1 = (x1 - 1) / tileW, ty1 = (y1 - 1) / tileH;
    if (tx1 >= page->tilesX || ty1 >= page->tilesY || tx1 - tx0 > 1 || ty1 - ty0 > 1) return false;
    memset(k, 0, sizeof(*k));
#if SEAM_CAMERA
    memset(g->formats, 0, sizeof(g->formats));
#endif
    k->page = page;
    k->x0 = x0, k->y0 = y0, k->x1 = x1, k->y1 = y1;
    k->tx0 = tx0, k->ty0 = ty0, k->ntx = tx1 - tx0 + 1, k->nty = ty1 - ty0 + 1;
    // The ring is the texel before the part and the one after it, where the tile has them (at the tile's edge clamping
    // reads the edge texel, as it does at the copy's), out to whole blocks (tiles are whole blocks). Two columns' (rows')
    // parts must not meet.
    for (int32_t m = 0; k->ntx > m; m++) {
        int32_t s = (tx0 + m) * tileW, a = x0 > s ? x0 - s : 0, b = x1 < s + tileW ? x1 - s : tileW;
        g->lx[m][0] = (0 < a ? a - 1 : 0) & ~7;
        g->lx[m][1] = (tileW > b ? b : tileW - 1) | 7;
    }
    for (int32_t l = 0; k->nty > l; l++) {
        int32_t s = (ty0 + l) * tileH, a = y0 > s ? y0 - s : 0, b = y1 < s + tileH ? y1 - s : tileH;
        g->ly[l][0] = (0 < a ? a - 1 : 0) & ~7;
        g->ly[l][1] = (tileH > b ? b : tileH - 1) | 7;
    }
    if ((k->ntx == 2 && g->lx[1][1] >= g->lx[0][0]) || (k->nty == 2 && g->ly[1][1] >= g->ly[0][0])) return false;
    bool any = false;
#if SEAM_CAMERA
    bool narrow = false; // a 16-bit tile among them (a mixed copy takes the first one's format)
#endif
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            const CtrTile* t = &page->tiles[(ty0 + l) * page->tilesX + tx0 + m];
            if (!t->valid) {
                // A clear tile draws nothing (emitPageTiles skips it); one not loaded yet can't be copied.
                if (t->format != CTR_TILE_EMPTY || t->reserved) return false;
                continue;
            }
#if SEAM_CAMERA
            g->formats[l][m] = t->format;
            if (CTR_SEAM_MIXED_ON) {
                if (t->tex.width != tileW || t->tex.height != tileH) return false;
                if (!narrow && seamBpp(t->format) == 2u) k->format = t->format, narrow = true;
                k->data[l][m] = t->tex.data;
                any = true;
                continue;
            }
#endif
            if (t->tex.width != tileW || t->tex.height != tileH || (any && t->format != k->format)) return false;
            k->format = t->format;
            k->data[l][m] = t->tex.data;
            any = true;
        }
    }
#if SEAM_CAMERA
    // Mixed: no 16-bit tile, no copy (a copy of 32 or 24 bits a texel is too large, as before).
    if (CTR_SEAM_MIXED_ON && !narrow) return false;
#endif
    // What the parts' blocks come to.
    g->fill = 0;
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            if (k->data[l][m] != nullptr) g->fill += (uint32_t) ((g->lx[m][1] - g->lx[m][0] + 1) * (g->ly[l][1] - g->ly[l][0] + 1));
        }
    }
    g->fill *= seamBpp(k->format);
    return any;
}
#endif

#if SEAM_CAMERA || defined(SEAM_CONSTRUCT)
// Queues a GX copy of each of k's parts (with their rings) to its place on the copy, its place on its tile. A tiled
// texture's blocks lie row by row, each block's 64 texels together (ctr_renderer.c's holoMorton), so a part is lines of
// whole blocks with a gap between them, in units of 16 bytes (a block is 128 bytes at 16 bits a texel). Only the parts
// are written: nothing draws from the texels between them.
static void SEAM_VARIANT_TEXT seamFill(const SeamCopy* k, const SEAM_RINGS* g) {
#if SEAM_CAMERA
    const uint8_t* staged = (const uint8_t*) g->staging; // the converted parts, in this order (seamStage)
#endif
    int32_t blocksW = k->page->tileW >> 3;
    uint32_t block = 64u * seamBpp(k->format), line = (uint32_t) blocksW * block;
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            if (k->data[l][m] == nullptr) continue;
            int32_t bx0 = g->lx[m][0] >> 3, by0 = g->ly[l][0] >> 3;
            uint32_t run = (uint32_t) ((g->lx[m][1] >> 3) - bx0 + 1) * block, rows = (uint32_t) ((g->ly[l][1] >> 3) - by0 + 1);
            uint32_t at = ((uint32_t) by0 * (uint32_t) blocksW + (uint32_t) bx0) * block;
            u32 dim = GX_BUFFER_DIM(run >> 4, (line - run) >> 4);
#if SEAM_CAMERA
            if (g->formats[l][m] != k->format) {
                // A converted part: its lines lie one after another in linear memory.
                GX_TextureCopy((u32*) staged, GX_BUFFER_DIM(run >> 4, 0), (u32*) ((uint8_t*) k->tex.data + at), dim, run * rows,
                               GX_TRANSFER_RAW_COPY(1));
                staged += run * rows;
                continue;
            }
#endif
            GX_TextureCopy((u32*) ((const uint8_t*) k->data[l][m] + at), dim, (u32*) ((uint8_t*) k->tex.data + at), dim, run * rows,
                           GX_TRANSFER_RAW_COPY(1));
        }
    }
}

static SeamCopy* SEAM_VARIANT_TEXT seamBuild(CtrTextureCache* cache, CtrPage* page, uint32_t frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                                     SeamAsk* ask) {
    uint32_t asked = ask->count;
    SeamCopy k;
    SEAM_RINGS g;
    if (!seamLayout(page, x0, y0, x1, y1, &k, &g)) {
        // Its tiles differ in size or format, or one is not loaded yet: tried again later, not at every draw.
        ask->until = frame + SEAM_RETRY_FRAMES;
        return nullptr;
    }
#if SEAM_CAMERA
    uint32_t staged = seamStageBytes(&k, &g); // a mixed copy's staging (0: not mixed)
#endif
    k.bytes = (uint32_t) page->tileW * (uint32_t) page->tileH * seamBpp(k.format);
    if (k.bytes > SEAM_COPY_BYTES_MAX) {
        ask->until = frame + SEAM_RETRY_FRAMES;
        return nullptr;
    }
    if (!seamMayBuild(frame, g.fill)) {
        // This frame's copies are spent: the next frame, or later if no frame's would do.
        ask->until = frame + (g.fill > SEAM_FILL_MAX ? SEAM_RETRY_FRAMES : 1u);
#if SEAM_CAMERA
        if (staged != 0 && (8 >= ++seamCapped || (seamCapped & 0xffu) == 0)) {
            logInfo(seamCapFmt, (long) (page - cache->pages), (long) x0, (long) y0, (long) x1, (long) y1, (unsigned long) g.fill,
                    (unsigned long) staged, (unsigned long) store.buildsInFrame, (unsigned long) store.fillInFrame, (unsigned long) seamCapped);
        }
#endif
        return nullptr;
    }
    // A region whose copy was retired waits, so the one that outranked it gets the room.
    if (store.coolPage == page && store.coolX0 == x0 && store.coolY0 == y0 && store.coolX1 == x1 && store.coolY1 == y1 &&
        (int32_t) (store.coolUntil - frame) > 0) {
        ask->until = store.coolUntil;
        return nullptr;
    }
#if SEAM_CAMERA
    if (staged != 0) {
        // A mixed copy (z_seamcopy.c's "Mixed copies"); its try is charged here when its proof runs.
        int32_t lossX, lossY;
        uint8_t lossFormat;
        int mixed = seamMixedCheck(&k, &g, staged, &lossX, &lossY, &lossFormat);
        if (mixed == SEAM_MIXED_ROOM) {
            ask->until = frame + (staged > SEAM_STAGE_MAX ? SEAM_RETRY_FRAMES : 1u);
            if (8 >= ++seamRoomed || (seamRoomed & 0xffu) == 0) {
                logInfo(seamRoomFmt, (long) (page - cache->pages), (long) x0, (long) y0, (long) x1, (long) y1, (unsigned long) staged,
                        (unsigned long) seamStaging.used, (unsigned long) seamRoomed);
            }
            return nullptr;
        }
        if (mixed == SEAM_MIXED_LOSSY) {
            // Its converted texels would read differently: no copy.
            seamLossy++;
            if (8 >= seamLossy || (seamLossy & 0xffu) == 0) {
                logInfo(seamLossFmt, (long) (page - cache->pages), (long) x0, (long) y0, (long) x1, (long) y1, (long) lossX, (long) lossY,
                        (int) lossFormat, (int) k.format, (unsigned long) seamLossy);
            }
            ask->until = frame + SEAM_RETRY_FRAMES;
            return nullptr;
        }
    }
#endif
    // A slot, and room under SEAM_BYTES_MAX: copies not drawn this frame or the one before go, oldest first.
    SeamCopy* slot;
#if SEAM_CAMERA
    uint8_t ordinal = 0;
#endif
    for (;;) {
        slot = nullptr;
        for (int32_t i = 0; CTR_SEAM_SLOTS > i && slot == nullptr; i++) {
            if (store.slots[i].page == nullptr) {
                slot = &store.slots[i];
#if SEAM_CAMERA
                ordinal = (uint8_t) i;
#endif
            }
        }
        if (slot != nullptr && SEAM_BYTES_MAX >= store.bytes + k.bytes) break;
        SeamCopy* old = nullptr;
        for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
            SeamCopy* c = &store.slots[i];
            if (c->page != nullptr && frame - c->usedFrame >= 2 && (old == nullptr || frame - c->usedFrame > frame - old->usedFrame)) old = c;
        }
        if (old == nullptr) {
            // Every copy has been drawn lately: the least drawn retires if this region outranks it.
            SeamCopy* weak = nullptr;
            uint32_t least = 0;
            for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
                SeamCopy* c = &store.slots[i];
                if (c->page == nullptr || c->stale) continue;
                uint32_t n = seamDrawsNow(c, frame), l = seamDrawsLast(c, frame);
                n = n > l ? n : l;
                if (weak == nullptr || least > n) weak = c, least = n;
            }
            if (weak != nullptr && asked / SEAM_RETIRE_FACTOR >= least) {
                weak->stale = true;
                store.retired++;
                store.coolPage = weak->page;
                store.coolX0 = weak->x0, store.coolY0 = weak->y0, store.coolX1 = weak->x1, store.coolY1 = weak->y1;
                store.coolUntil = frame + SEAM_COOLDOWN_FRAMES;
                // Its room is free two frames on.
                ask->until = frame + 2u;
            } else if (weak != nullptr) {
                // Tried again when drawn often enough in this frame to outrank the least drawn copy.
                ask->need = least * SEAM_RETIRE_FACTOR;
            } else {
                // Every copy is on its way out.
                ask->until = frame + 1u;
            }
            store.refused++;
            return nullptr;
        }
        seamFree(old);
    }
    // The try is charged before the allocation, which is what costs (a mixed copy's was, before its proof).
#if SEAM_CAMERA
    if (staged == 0) {
        store.buildsInFrame++;
        store.fillInFrame += g.fill;
    }
#else
    store.buildsInFrame++;
    store.fillInFrame += g.fill;
#endif
    // The copy's texture is a tile's with another place in memory (as a tile's copy in VRAM is), and there is one GX copy
    // a tile.
    const CtrTile* first = nullptr;
    uint32_t parts = 0;
    for (int32_t l = 0; k.nty > l; l++) {
        for (int32_t m = 0; k.ntx > m; m++) {
            if (k.data[l][m] == nullptr) continue;
            parts++;
#if SEAM_CAMERA
            // (A mixed copy's texture is its 16-bit tile's.)
            if (first == nullptr && g.formats[l][m] == k.format) first = &page->tiles[(k.ty0 + l) * page->tilesX + k.tx0 + m];
#else
            if (first == nullptr) first = &page->tiles[(k.ty0 + l) * page->tilesX + k.tx0 + m];
#endif
        }
    }
    void* vram = first->tex.size != k.bytes || SEAM_VRAM_FLOOR + k.bytes > CtrMemory_vramFreeNow() ? nullptr : CtrMemory_vramAllocTop(k.bytes);
    if (vram == nullptr) {
        seamFailed(ask, frame);
        return nullptr;
    }
    if (!CtrSeam_gxRoom(cache, parts)) {
        vramFree(vram);
        seamFailed(ask, frame);
        return nullptr;
    }
#if SEAM_CAMERA
    if (!seamStage(&k, &g, staged)) {
        vramFree(vram);
        seamFailed(ask, frame);
        if (8 >= ++seamNoStage || (seamNoStage & 0xffu) == 0) {
            logInfo(seamStageFmt, (long) (page - cache->pages), (long) x0, (long) y0, (long) x1, (long) y1, (unsigned long) SEAM_STAGE_MAX,
                    (unsigned long) staged, (unsigned long) seamNoStage);
        }
        return nullptr;
    }
#endif
    CtrVramTouch_touch(vram, k.bytes);
    k.tex = first->tex;
    k.tex.data = vram;
    seamFill(&k, &g);
    // Those GX copies read their tiles' texels only once this frame goes to the GPU, and the draw that asked may use none
    // of the tiles (its parts culled, or clear). So each tile one reads is used in this frame as a drawn tile is
    // (CtrTextures_ensureTilesBut's mark): the cache evicts no tile used in the current frame (ctr_textures.c's
    // oldestEvictable), and from the next one on ctr_memory.c holds its free until the GPU is done. A converted part's
    // GX copy reads the staging buffer instead (seamStage), and its tile is left as it was.
    for (int32_t l = 0; k.nty > l; l++) {
        for (int32_t m = 0; k.ntx > m; m++) {
#if SEAM_CAMERA
            if (k.data[l][m] == nullptr || g.formats[l][m] != k.format) continue;
#else
            if (k.data[l][m] == nullptr) continue;
#endif
            CtrTile* t = &page->tiles[(k.ty0 + l) * page->tilesX + k.tx0 + m];
            if (t->lastUsedFrame + 1u == cache->frame && t->mirror == nullptr && CTR_HOT_MAX > cache->hotCount) cache->hot[cache->hotCount++] = t;
            t->lastUsedFrame = cache->frame;
        }
    }
    C3D_TexSetWrap(&k.tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    k.usedFrame = frame;
    k.builtFrame = frame;
    k.hitsFrame = frame, k.hitsNow = asked, k.hitsLast = asked;
#if SEAM_CAMERA
    k.slot = ordinal;
    memcpy(CtrSeam_formats[ordinal], g.formats, sizeof(g.formats));
    seamSlotMixed[ordinal] = staged != 0;
#endif
    *slot = k;
    store.builds++;
    store.bytes += k.bytes;
    CtrSeam_drawn.held = store.bytes;
    if (store.bytes > store.peakBytes) {
        store.peakBytes = store.bytes;
        logInfo(seamPeakFmt, (unsigned long) store.peakBytes, (unsigned long) store.builds, (unsigned long) store.freed,
                (unsigned long) store.refused, (unsigned long) store.retired);
    }
    if (8 >= store.builds || (store.builds & 0xffu) == 0) {
        logInfo(seamBuildFmt, (unsigned long) store.builds, (long) (page - cache->pages), (long) x0, (long) y0, (long) x1, (long) y1, (long) k.ntx,
                (long) k.nty, (int) page->tileW, (int) page->tileH, (int) k.format, (unsigned long) k.bytes, (unsigned long) store.bytes);
    }
    return slot;
}
#endif

#if SEAM_CAMERA || defined(SEAM_FRAME)
void SEAM_VARIANT_TEXT CtrSeam_beginFrame(CtrTextureCache* cache, uint32_t frame) {
    CtrTextures_beginFrame(cache, frame);
    if (store.cache != cache) {
        // Another cache's copies: their owner is gone.
        seamDrain();
        store.cache = cache;
    }
    // Copies changed, or not drawn from for SEAM_IDLE_FRAMES, go once the GPU is done with them.
    bool held = store.bytes != 0;
#if SEAM_CAMERA
    // The mixed copies' GX copies of the frame before have gone to the GPU: the staging buffer waits for them.
    seamStageSeal();
#endif
    for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
        SeamCopy* c = &store.slots[i];
        uint32_t age = frame - c->usedFrame;
        if (c->page != nullptr && age >= 2 && (c->stale || age > SEAM_IDLE_FRAMES)) seamFree(c);
    }
    if (store.bytes != 0 && SEAM_VRAM_LOW > CtrMemory_vramFreeNow()) {
        for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
            if (store.slots[i].page != nullptr) seamFree(&store.slots[i]);
        }
    }
    if (held && store.bytes == 0) {
        logInfo(seamNoneFmt, (unsigned long) frame, (unsigned long) store.builds, (unsigned long) store.freed, (unsigned long) store.refused,
                (unsigned long) store.failed);
    }
}
#endif
