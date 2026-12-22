#include "ctr_smooth_writer.h"

#if defined(SMART_DIRECT) && !defined(CTRPORT_RENDER_TIMING)
#define SWR_CODE __attribute__((noinline, noipa, section(".text_textship")))
#define SWR_RO __attribute__((section(".rodata_textship")))
#define SWR_ASCII 95
#define SWR_PROFILES 2

// The projection guard makes the span's drawing coordinates exact half pixels.
typedef struct {
    int16_t lo, hi;
    float uv0, uv1;
} SmoothWriterAxis;

typedef struct {
    SmoothWriterAxis x[3], y[3];
    CtrColor colour[3][3];
    uint8_t nx, ny;
    bool multiSafe;
} SmoothWriterShape;

typedef struct {
    const Font* font;
    const CtrPage* page;
    uint32_t colour;
    bool straight;
    bool evenLatin; // fntmainEvenScan: snap each letter as its own Draw, just as wfEmit does
    SmoothWriterShape glyph[SWR_ASCII][4];
} SmoothWriterProfile;

typedef struct {
    CtrTextureCache* owner;
    uint32_t nextProfile;
    SmoothWriterProfile profile[SWR_PROFILES];
} SmoothWriterCache;

typedef struct {
    const SmoothWriterShape* shape;
    int16_t x, y;
} SmoothWriterPlaced;

enum { SWR_USED, SWR_SPLIT, SWR_STATE, SWR_FAILURE, SWR_MIXED, SWR_INPUT, SWR_GLYPH_CODE, SWR_GLYPH_SIZE, SWR_COUNT };

static SmoothWriterCache* smoothWriterCache __attribute__((section(".bss.textship_late")));
static uint32_t smoothWriterCounts[SWR_COUNT] __attribute__((section(".bss.textship_late")));
_Static_assert(sizeof(SmoothWriterCache) <= 86 * 1024, "Smooth writer cache capacity");

static const char smoothWriterUsed[] SWR_RO = "Smooth writer: %lu batched runs\n";
static const char smoothWriterSplit[] SWR_RO = "Smooth writer: Split text placement decline %lu (EXPECTED)\n";
static const char smoothWriterState[] SWR_RO = "Smooth writer: draw outside batch eligibility %lu (EXPECTED)\n";
static const char smoothWriterFailure[] SWR_RO = "Smooth writer: cache, tile or vertex reservation failed %lu (UNEXPECTED)\n";
static const char smoothWriterMixed[] SWR_RO = "Smooth writer: mixed font, colour, scale or # decline %lu (EXPECTED)\n";
static const char smoothWriterInput[] SWR_RO = "Smooth writer: invalid run size or font data %lu (UNEXPECTED)\n";
static const char smoothWriterGlyphCode[] SWR_RO = "Smooth writer: glyph code outside ASCII table %lu (UNEXPECTED)\n";
static const char smoothWriterGlyphSize[] SWR_RO = "Smooth writer: glyph size mismatch %lu (UNEXPECTED)\n";

static SWR_CODE bool smoothWriterCount(unsigned kind, const char* message) {
    uint32_t count = ++smoothWriterCounts[kind];
    if ((count & (count - 1)) == 0) logInfo(message, (unsigned long) count);
    return kind == SWR_USED;
}

bool SWR_CODE CtrSmoothWriter_declineMixedRun(Renderer* renderer) {
    if (renderer == nullptr || !((CtrRenderer*) renderer)->smart.active) return false;
    return smoothWriterCount(SWR_MIXED, smoothWriterMixed);
}

void SWR_CODE CtrSmoothWriter_destroyTextures(CtrTextureCache* cache) {
    if (smoothWriterCache != nullptr && smoothWriterCache->owner == cache) {
        free(smoothWriterCache);
        smoothWriterCache = nullptr;
    }
    SEAM_DESTROY_NEXT(cache);
}

static SWR_CODE SmoothWriterProfile* smoothWriterProfile(CtrRenderer* r, Font* font, CtrPage* page, uint32_t colour, bool straight) {
    if (smoothWriterCache == nullptr) {
        smoothWriterCache = calloc(1, sizeof(*smoothWriterCache));
        if (smoothWriterCache == nullptr) return nullptr;
        smoothWriterCache->owner = &r->textures;
    }
    if (smoothWriterCache->owner != &r->textures) return nullptr;
    for (int i = 0; SWR_PROFILES > i; i++) {
        SmoothWriterProfile* p = &smoothWriterCache->profile[i];
        if (p->font == font && p->page == page && p->colour == colour && p->straight == straight) return p;
    }
    SmoothWriterProfile* p = &smoothWriterCache->profile[smoothWriterCache->nextProfile++ % SWR_PROFILES];
    memset(p, 0, sizeof(*p));
    p->font = font;
    p->page = page;
    p->colour = colour;
    p->straight = straight;
    p->evenLatin = fntmainEvenScan(font) == 2;
    return p;
}

static SWR_CODE bool smoothWriterPlan(CtrRenderer* r, SmoothWriterShape* shape, const FontGlyph* glyph,
                                     const TexturePageItem* item, const SmartTile* tile, unsigned parity, uint32_t colour, bool straight) {
    extern __typeof__(nativeSpans) writerSpans __asm__("nativeSpans");
    extern __typeof__(smartColoursAxes) writerColours __asm__("smartColoursAxes");
    float sx = (float) (item->sourceX + glyph->sourceX), sy = (float) (item->sourceY + glyph->sourceY);
    int32_t x = (int32_t) (parity & 1u), y = (int32_t) (parity >> 1);
    float xs[3][5], ys[3][5];
    int32_t nx = writerSpans(x, x + glyph->sourceWidth, sx, sx + glyph->sourceWidth, xs);
    int32_t ny = writerSpans(y, y + glyph->sourceHeight, sy, sy + glyph->sourceHeight, ys);
    SmartAxis xa[3], ya[3];
    smartAxes((const float (*)[5]) xs, nx, 0.5f, 0.0f, 1.0f, x, glyph->sourceWidth, false, xa);
    smartAxes((const float (*)[5]) ys, ny, 0.5f, 0.0f, 1.0f, y, glyph->sourceHeight, false, ya);
    CtrColor flat = makeColor(colour, 1.0f);
    CtrColor corners[4] = {flat, flat, flat, flat};
    r->smart.straight = straight;
    writerColours(r, corners, xa, nx, ya, ny, tile, shape->colour);
    r->smart.straight = false;

    // The admission checks put the whole source glyph inside this tile.
    // Fractions (0,1) must keep the ordinary Smart emitter's sides intact.
    bool multiSafe = ya[0].uv[0] >= MULTI_MIN_V && ya[0].uv[1] >= MULTI_MIN_V && 1.0f >= ya[0].uv[0] && 1.0f >= ya[0].uv[1];
    for (int j = 0; ny > j; j++) {
        SmartAxis* a = &ya[j];
        bool safe = a->uv[0] >= MULTI_MIN_V && a->uv[1] >= MULTI_MIN_V && 1.0f >= a->uv[0] && 1.0f >= a->uv[1];
        if (safe != multiSafe || !a->on || (!tile->whole && (a->s[0] != 0.0f || a->s[1] != 1.0f))) return false;
        shape->y[j] = (SmoothWriterAxis) {(int16_t) (2.0f * (a->q0 - y)), (int16_t) (2.0f * (a->q1 - y)), a->uv[0], a->uv[1]};
        for (int i = 0; nx > i; i++) {
            if (shape->colour[j][i].a == 0) return false;
        }
    }
    for (int i = 0; nx > i; i++) {
        SmartAxis* a = &xa[i];
        if (!a->on || (!tile->whole && (a->s[0] != 0.0f || a->s[1] != 1.0f))) return false;
        shape->x[i] = (SmoothWriterAxis) {(int16_t) (2.0f * (a->q0 - x)), (int16_t) (2.0f * (a->q1 - x)), a->uv[0], a->uv[1]};
    }
    shape->multiSafe = multiSafe;
    shape->ny = (uint8_t) ny;
    shape->nx = (uint8_t) nx;
    return true;
}

static SWR_CODE void smoothWriterVertices(const SmoothWriterPlaced* placed, uint32_t count, CtrVertex* v, float z, bool quads) {
    for (uint32_t k = 0; count > k; k++) {
        const SmoothWriterPlaced* p = &placed[k];
        const SmoothWriterShape* shape = p->shape;
        for (int j = 0; shape->ny > j; j++) {
            const SmoothWriterAxis* y = &shape->y[j];
            float y0 = (float) p->y + 0.5f * y->lo, y1 = (float) p->y + 0.5f * y->hi;
            for (int i = 0; shape->nx > i; i++) {
                const SmoothWriterAxis* x = &shape->x[i];
                float x0 = (float) p->x + 0.5f * x->lo, x1 = (float) p->x + 0.5f * x->hi;
                CtrColor c = shape->colour[j][i];
                setVertex(&v[0], x0, y0, z, x->uv0, y->uv0, c);
                setVertex(&v[1], x1, y0, z, x->uv1, y->uv0, c);
                setVertex(&v[2], x1, y1, z, x->uv1, y->uv1, c);
                if (quads) {
                    setVertex(&v[3], x0, y1, z, x->uv0, y->uv1, c);
                    v += 4;
                } else {
                    setVertex(&v[3], x0, y0, z, x->uv0, y->uv0, c);
                    setVertex(&v[4], x1, y1, z, x->uv1, y->uv1, c);
                    setVertex(&v[5], x0, y1, z, x->uv0, y->uv1, c);
                    v += 6;
                }
            }
        }
    }
}

// The fallback draws each letter independently, including across wraps and shake.
// Use the same legacy Smart grid delta on the glyph bounds before either culling or emission. This is gridDelta's
// arithmetic (gridExcess, ctr_renderer.c) written out: this code is the textship unit, appended from the helper pass,
// and the ordinary pass inlines gridDelta everywhere, so a call to it here has no symbol to link to.
static inline __attribute__((always_inline)) void smoothWriterSnapGlyph(const CtrRenderer* r, float* x0, float* y0, float* x1, float* y1) {
    float sx = r->gridMap.kx * *x0 + r->gridMap.ox, sy = r->gridMap.ky * *y0 + r->gridMap.oy;
    int32_t fx = 16384 - (int32_t) (16384.5f - sx), fy = 16384 - (int32_t) (16384.5f - sy);
    float dx = -(sx - (float) (fx & ~1)) * r->gridMap.invKx, dy = -(sy - (float) (fy & ~1)) * r->gridMap.invKy;
    *x0 += dx;
    *x1 += dx;
    *y0 += dy;
    *y1 += dy;
}

static SWR_CODE void smoothWriterNote(CtrRenderer* r, const CtrSmoothWriterLetter* letters, Font* font, int32_t count, bool snap) {
    extern __typeof__(cdGlyphOutside) smoothWriterOutside __asm__("cdGlyphOutside");
    // Every ordinary call uses four corners. The retained gate specializes that argument.
    extern void smoothWriterNoteQuad(CtrRenderer*, const float*, const float*) __asm__("smartNoteGate.constprop.0");
    for (int32_t i = 0; count > i; i++) {
        unsigned ch = letters[i].ascii;
        if (ch == ' ' || ch == '\0') continue;
        const FontGlyph* glyph = TextUtils_findGlyph(font, (uint16_t) ch);
        if (glyph == nullptr || glyph->sourceWidth == 0 || glyph->sourceHeight == 0) continue;
        float x = letters[i].x + glyph->offset, y = letters[i].y - font->ascenderOffset;
        float right = letters[i].x + (glyph->offset + glyph->sourceWidth);
        float bottom = letters[i].y + (glyph->sourceHeight - font->ascenderOffset);
        if (snap) smoothWriterSnapGlyph(r, &x, &y, &right, &bottom);
        float px[4] = {x, right, right, x}, py[4] = {y, y, bottom, bottom};
        if (smoothWriterOutside(r, px, py)) continue;
        int32_t before = r->smart.count;
        smoothWriterNoteQuad(r, px, py);
        if (r->smart.count == before) r->smart.merged++;
    }
}

static SWR_CODE bool smoothWriterView(const CtrRenderer* r, const struct CtrFontReach* reach) {
    const C3D_Mtx* p = &r->projection;
#ifdef CTRPORT_DRAWPATH
    const C3D_Mtx* CtrDrawpath_smartPlanProjection(const CtrRenderer*);
    if (CtrDrawpath_smartPlanProjection(r) != p || CTR_CULL_VIEW(r) != p) return false;
#endif
    if (p->r[0].y != 0.0f || p->r[1].x != 0.0f || p->r[3].x != 0.0f || p->r[3].y != 0.0f || p->r[3].w != 1.0f) return false;
    float hw = 0.5f * r->viewport.w, hh = 0.5f * r->viewport.h;
    if (p->r[0].x * hw != 1.0f || -p->r[1].y * hh != 1.0f ||
        (p->r[0].w + 1.0f) * hw + r->viewport.x != 0.0f || (1.0f - p->r[1].w) * hh + r->viewport.y != 0.0f) return false;
    float side = minF(r->smart.scaleX, r->smart.scaleY);
    return side < SMART_FINE_SIDE && (side * 2.0f < SMART_FINE_SIDE || reach->smart == SMART_FINE);
}

bool SWR_CODE CtrSmoothWriter_draw(Renderer* renderer, int32_t fontIndex, uint32_t colour, float sx, float sy,
                                  const CtrSmoothWriterLetter* letters, int32_t count) {
    if (renderer == nullptr) return false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (!r->smart.active) return false;
    if (count <= 0 || count > CTR_SMOOTH_WRITER_LIMIT) return smoothWriterCount(SWR_INPUT, smoothWriterInput);
    bool hash = false;
    if (!CtrSmoothWriter_textEntry(renderer, fontIndex, &hash)) {
        extern __typeof__(bsGpu) smoothWriterSplitGpu __asm__("bsGpu");
        if (smoothWriterSplitGpu != nullptr && smoothWriterSplitGpu->target != nullptr)
            return smoothWriterCount(SWR_SPLIT, smoothWriterSplit);
        return smoothWriterCount(SWR_STATE, smoothWriterState);
    }
    if (!r->inFrame || r->boundTarget == nullptr || r->boundSurface < 0 || r->boundSurface != renderer->runner->applicationSurfaceId ||
        !r->gameProjection || r->smart.emitting || r->smart.straight || r->smart.copy != nullptr || r->dlg.armed || r->trackText ||
        r->fogEnable || r->gridHold != 0 || r->depth.active || r->palNextB != nullptr ||
        renderer->drawAlpha != 1.0f || renderer->drawHalign != 0 || renderer->drawValign != 0 ||
        !r->blendEnable || r->blendMode != bm_normal || renderer->blendFactors.src != bm_src_alpha ||
        renderer->blendFactors.dst != bm_inv_src_alpha || r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE)
        return smoothWriterCount(SWR_STATE, smoothWriterState);
    CtrMagicLegacy* magic = (CtrMagicLegacy*) r;
    if (magicLegacyActive(magic) && magicLegacyMatches(magic, -1, CTR_MAGIC_TEXT))
        return smoothWriterCount(SWR_STATE, smoothWriterState);
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (shopTracing()) return smoothWriterCount(SWR_STATE, smoothWriterState);
#endif
    const CtrSurface* bound = &r->surfaces[r->boundSurface];
    const DataWin* dw = renderer->dataWin;
    if (bound->shift <= 0 || bound->pattern.version == bound->version || bound->skipRec != nullptr || bound->lazy != nullptr ||
        r->spillLoadPending)
        return smoothWriterCount(SWR_STATE, smoothWriterState);
    if (dw == nullptr || (uint32_t) fontIndex >= dw->font.count || (uint32_t) fontIndex >= r->fontReachCount)
        return smoothWriterCount(SWR_INPUT, smoothWriterInput);
    Font* font = &dw->font.fonts[fontIndex];
    const struct CtrFontReach* reach = &r->fontReach[fontIndex];
    if (font->isSpriteFont || sx * font->scaleX != 1.0f || sy * font->scaleY != 1.0f ||
        !reach->ready || reach->evenSteps || (reach->clean != 1 && reach->clean != 4) || !smoothWriterView(r, reach))
        return smoothWriterCount(SWR_STATE, smoothWriterState);
    if ((uint32_t) font->tpagIndex >= dw->tpag.count) return smoothWriterCount(SWR_INPUT, smoothWriterInput);
    const TexturePageItem* item = &dw->tpag.items[font->tpagIndex];
    if (item->texturePageId < 0) return smoothWriterCount(SWR_INPUT, smoothWriterInput);
    CtrPage* page = CtrTextures_acquire(&r->textures, (uint32_t) item->texturePageId);
    if (page == nullptr) return smoothWriterCount(SWR_FAILURE, smoothWriterFailure);
    bool straight = reach->clean == 4;
    SmoothWriterProfile* profile = smoothWriterProfile(r, font, page, colour, straight);
    if (profile == nullptr) return smoothWriterCount(SWR_FAILURE, smoothWriterFailure);

    extern __typeof__(cdGlyphOutside) smoothWriterOutside __asm__("cdGlyphOutside");
    SmoothWriterPlaced placed[CTR_SMOOTH_WRITER_LIMIT];
    uint32_t n = 0, quads = 0, pixels = 0;
    SmartTile tile = {.whole = page->tilesX == 1 && page->tilesY == 1, .tileW = page->tileW, .tileH = page->tileH};
    bool snap = profile->evenLatin && gridActive(r);
    for (int32_t i = 0; count > i; i++) {
        unsigned ch = letters[i].ascii;
        if (ch == ' ' || ch == '\0') continue; // '\0': a letter past the string's end, string_char_at's "": no glyph
        if (ch < 32 || ch > 126) return smoothWriterCount(SWR_GLYPH_CODE, smoothWriterGlyphCode);
        const FontGlyph* glyph = TextUtils_findGlyph(font, (uint16_t) ch);
        if (glyph == nullptr || glyph->sourceWidth == 0 || glyph->sourceHeight == 0) continue;
        float x0 = letters[i].x + glyph->offset, y0 = letters[i].y - font->ascenderOffset;
        float x1 = letters[i].x + (glyph->offset + glyph->sourceWidth);
        float y1 = letters[i].y + (glyph->sourceHeight - font->ascenderOffset);
        // This range gives exact integer and half-integer positions, without
        // having to convert a potentially out-of-range input to an integer.
        if (!(x0 >= -16000.0f && y0 >= -16000.0f && x1 <= 16000.0f && y1 <= 16000.0f))
            return smoothWriterCount(SWR_STATE, smoothWriterState);
        if (snap) smoothWriterSnapGlyph(r, &x0, &y0, &x1, &y1);
        if (x0 < 2.0f || y0 < 2.0f || x1 > (float) r->viewport.w - 2 || y1 > (float) r->viewport.h - 2) {
            float px[4] = {x0, x1, x1, x0}, py[4] = {y0, y0, y1, y1};
            if (smoothWriterOutside(r, px, py)) continue;
        }
        int32_t x = (int32_t) floorf(x0 + 0.5f), y = (int32_t) floorf(y0 + 0.5f);
        if ((float) glyph->sourceWidth != x1 - x0 || (float) glyph->sourceHeight != y1 - y0)
            return smoothWriterCount(SWR_GLYPH_SIZE, smoothWriterGlyphSize);
        int32_t u = item->sourceX + glyph->sourceX, v = item->sourceY + glyph->sourceY;
        int32_t tx = tile.whole ? 0 : u / page->tileW, ty = tile.whole ? 0 : v / page->tileH;
        if (tx >= page->tilesX || ty >= page->tilesY || (tx + 1) * page->tileW < u + glyph->sourceWidth ||
            (ty + 1) * page->tileH < v + glyph->sourceHeight)
            return smoothWriterCount(SWR_STATE, smoothWriterState);
        if (tile.tile == nullptr) {
            tile.tx = tx;
            tile.ty = ty;
            tile.tile = &page->tiles[ty * page->tilesX + tx];
        } else if (tile.tx != tx || tile.ty != ty) {
            return smoothWriterCount(SWR_STATE, smoothWriterState);
        }
        SmoothWriterShape* shape = &profile->glyph[ch - 32][(x & 1) | ((y & 1) << 1)];
        if (shape->nx == 0 && !smoothWriterPlan(r, shape, glyph, item, &tile, (unsigned) ((x & 1) | ((y & 1) << 1)), colour, straight))
            return smoothWriterCount(SWR_STATE, smoothWriterState);
        if (n != 0 && shape->multiSafe != placed[0].shape->multiSafe)
            return smoothWriterCount(SWR_STATE, smoothWriterState);
        placed[n++] = (SmoothWriterPlaced) {shape, (int16_t) x, (int16_t) y};
        quads += shape->nx * shape->ny;
        pixels += (uint32_t) glyph->sourceWidth * glyph->sourceHeight;
    }
    if (n == 0 || r->vertexCount + 6 * quads + 3 > r->vertexLimit)
        return smoothWriterCount(SWR_STATE, smoothWriterState);
    if (tile.tile->lastUsedFrame != r->textures.frame || !tile.tile->valid ||
        (r->textures.recordRoom >= 0 && tile.tile->seenVisit != r->textures.recordVisit))
        CtrTextures_ensureTiles(&r->textures, page, tile.tx, tile.ty, tile.tx, tile.ty);
    if (!tile.tile->valid) return smoothWriterCount(SWR_FAILURE, smoothWriterFailure);

    extern int8_t CtrRenderer_smoTextBegin(CtrRenderer*);
    extern void CtrRenderer_smoTextEnd(CtrRenderer*, int8_t);
    extern __typeof__(reserveBatch) smoothWriterReserve __asm__("reserveBatch");
    r->depth.flat = true;
    r->smart.straight = straight;
    int8_t keep = CtrRenderer_smoTextBegin(r);
    CtrVertex* out = smoothWriterReserve(r, CtrTextures_drawTex(tile.tile), 6 * quads, placed[0].shape->multiSafe, quads);
    r->palNextB = nullptr;
    if (out != nullptr) {
        smoothWriterVertices(placed, n, out, r->vertexZ, r->batchQuads);
        r->smart.pixels += pixels;
#ifndef CTRPORT_SMART_BOXES
        if (!r->screenshotRequested) r->smart.merged += (int32_t) n;
        else
#endif
            smoothWriterNote(r, letters, font, count, snap);
    }
    CtrRenderer_smoTextEnd(r, keep);
    r->depth.flat = false;
    if (out == nullptr) return smoothWriterCount(SWR_FAILURE, smoothWriterFailure);
    if (hash) StateHash_writerText(renderer, fontIndex, colour, sx, sy, letters, count);
    return smoothWriterCount(SWR_USED, smoothWriterUsed);
}
#else
__attribute__((noinline, section(".text_textship")))
bool CtrSmoothWriter_declineMixedRun(Renderer* renderer) {
    (void) renderer;
    return false;
}

__attribute__((noinline, section(".text_textship")))
bool CtrSmoothWriter_draw(Renderer* renderer, int32_t font, uint32_t colour, float sx, float sy,
                          const CtrSmoothWriterLetter* letters, int32_t count) {
    (void) renderer;
    (void) font;
    (void) colour;
    (void) sx;
    (void) sy;
    (void) letters;
    (void) count;
    return false;
}
#endif
