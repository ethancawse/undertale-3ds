// Compiled separately. The stock renderer's Draw and present branches are
// redirected one-for-one by utwindow_compile.py.
#include "ctr_fallback.h"

#define FADE_CODE __attribute__((noinline, noipa, used, section(".text_stockfade")))
#define OT_FADE_CODE __attribute__((noinline, noipa, used, section(".text_touchorig_stockfade")))

void CtrDlgtop_viewport(CtrRenderer*, int32_t, int32_t, int32_t, int32_t, bool);
void CtrDlgtop_present(CtrRenderer*, const CtrSurface*, C3D_Tex*);
C3D_RenderTarget* CtrTwintap_presentOriginalPad(CtrRenderer*); // CtrRenderer_presentOriginalPad and the twin's receipt
bool CtrLayout_otherText(void);
bool CtrStockFade_statsLog(void);
CtrFallbackId CtrStockFade_yieldOwner(Renderer*);

bool stockFadeVisible(Renderer*, float*, float*, float*, float*) __asm__("visibleWorldRect");
void stockFadeRect(CtrRenderer*, float, float, float, float, CtrColor) __asm__("emitRect");
// ctrDrawRectangle's own fill (FILL_RECT, ctr_renderer.c "A filled rectangle on the PC's raster"): the routed branch
// replaces its call to g20origFillRect, so the game's rectangle is drawn on the PC's raster as before routing. The fade
// checks the game's edges; the raster's moved edges could fall short of stockFadeCovers' 1/1024 tolerance (a fill
// to x 640 on the 640-wide surface ends at 639.5 on the raster).
void stockFadeRasterRect(CtrRenderer*, float, float, float, float, CtrColor) __asm__("g20origFillRect");
void stockFadeCopyState(CtrRenderer*) __asm__("copyState");
void stockFadeScreenProjection(CtrRenderer*) __asm__("screenProjection");
void stockFadeFlush(CtrRenderer*) __asm__("flushBatch");
bool stockFadeTexel(CtrRenderer*, CtrPage*, int32_t, int32_t, uint32_t*, bool*) __asm__("palPageTexel");
void stockFadeDrawSprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float) __asm__("ctrDrawSprite");
#ifndef CTRPORT_RENDER_TIMING
void stockFadeDrawCoarseSprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float) __asm__("utkDrawSpriteBody");
#endif

FADE_CODE void CtrStockFade_viewport(CtrRenderer* r, int32_t x, int32_t y, int32_t w, int32_t h, bool scissor) {
    r->stockFadeAlpha = 0;
    r->stockFadeEnabled = CtrLayout_otherText();
    CtrDlgtop_viewport(r, x, y, w, h, scissor);
}

// Check the logical application surface, viewport and scissor before
// calling a draw full-screen. A room's camera can start away from (0, 0).
// These checks define the supported draw state for detection. A draw
// outside that scope never reaches the mirror or its fallback reporting.
static FADE_CODE bool stockFadeView(CtrRenderer* r, float* x0, float* y0, float* x1, float* y1) {
    Runner* runner = r->base.runner;
    if (!r->inFrame || !r->gameProjection || r->boundTarget == nullptr || runner == nullptr ||
        r->boundSurface < 0 || r->boundSurface != runner->applicationSurfaceId ||
        r->shaderFx != SHADER_FX_NONE || r->base.currentShader >= 0 || r->fogEnable ||
        !r->blendEnable || r->blendOverridden || r->blendMode != bm_normal ||
        r->base.blendFactors.src != bm_src_alpha || r->base.blendFactors.dst != bm_inv_src_alpha ||
        r->alphaTestEnable || !r->colorWrite[0] || !r->colorWrite[1] || !r->colorWrite[2]) return false;
    const CtrSurface* app = &r->surfaces[r->boundSurface];
    if (app->target != r->boundTarget || app->windowed || r->viewport.x != 0 || r->viewport.y != 0 ||
        r->viewport.w != app->width || r->viewport.h != app->height) return false;
    if (r->scissorEnabled && (r->scissor.x != 0 || r->scissor.y != 0 ||
                              r->scissor.w < app->width || r->scissor.h < app->height)) return false;
    if (!stockFadeVisible(&r->base, x0, y0, x1, y1)) return false;
    *x0 = r->visible.exactX0;
    *y0 = r->visible.exactY0;
    *x1 = r->visible.exactX1;
    *y1 = r->visible.exactY1;
    return true;
}

static inline bool stockFadeCovers(float x0, float y0, float x1, float y1, float l, float t, float r, float b) {
    // The inverse projection can round its far edge. This tolerance is
    // below one destination sample on the stock application surface.
    const float slop = 1.0f / 1024.0f;
    return x0 <= l + slop && y0 <= t + slop && x1 >= r - slop && y1 >= b - slop;
}

static inline void stockFadeRecord(CtrRenderer* r, uint8_t a) {
    // Two white source-over layers still make one white source-over layer.
    r->stockFadeAlpha = (uint8_t) (a + (r->stockFadeAlpha * (255 - a) + 127) / 255);
}

FADE_CODE void CtrStockFade_rectangle(CtrRenderer* r, float x0, float y0, float x1, float y1, CtrColor c) {
    if (r->stockFadeEnabled && c.a != 0) {
        bool white = (c.r & c.g & c.b) == 255;
        float l, t, right, b;
        if ((white || (c.a == 255 && r->stockFadeAlpha != 0)) &&
            stockFadeView(r, &l, &t, &right, &b) && stockFadeCovers(x0, y0, x1, y1, l, t, right, b)) {
            if (white) stockFadeRecord(r, c.a);
            else r->stockFadeAlpha = 0;
        }
    }
    stockFadeRasterRect(r, x0, y0, x1, y1, c);
}

static FADE_CODE void stockFadeSprite(CtrRenderer* r, int32_t index, float x, float y, float ox, float oy, float sx, float sy, float alpha) {
    if ((uint32_t) index >= r->originalTpagCount) return;
    const TexturePageItem* item = &r->base.dataWin->tpag.items[index];
    if ((uint32_t) item->texturePageId >= r->textures.pageCount || item->targetWidth == 0 || item->targetHeight == 0) return;
    float width = item->targetWidth * sx, height = item->targetHeight * sy;
    const Matrix4f* m = &r->base.gmlMatrices[MATRIX_WORLD_VIEW_PROJECTION];
    if (fabsf(m->m[0] * width) < 1.999f || fabsf(m->m[5] * height) < 1.999f) return;
    float x0 = x + (item->targetX - ox) * sx, y0 = y + (item->targetY - oy) * sy;
    float l, t, right, b;
    if (!stockFadeView(r, &l, &t, &right, &b) ||
        !stockFadeCovers(x0, y0, x0 + width, y0 + height, l, t, right, b)) return;

    // A scaled sprite is a white cover only if every texel sampled inside
    // the view is opaque white. Include both neighbours for linear sampling.
    float xs = item->sourceWidth / width, ys = item->sourceHeight / height;
    float border = r->base.texFilter || r->display.smoothing == SMOOTHING_FULL ? 0.5f : 0.0f;
    int32_t tx0 = (int32_t) floorf(item->sourceX + (l - x0) * xs - border);
    int32_t ty0 = (int32_t) floorf(item->sourceY + (t - y0) * ys - border);
    int32_t tx1 = (int32_t) ceilf(item->sourceX + (right - x0) * xs + border);
    int32_t ty1 = (int32_t) ceilf(item->sourceY + (b - y0) * ys + border);
    // Covers use a small uniform sample. Large images may be scenery or
    // cutscene art. Bound the CPU readback even when those fill the view.
    if (tx1 <= tx0 || ty1 <= ty0) return;
    if (tx1 - tx0 > 8 || ty1 - ty0 > 8) {
        CtrFallback_note(CTR_FALLBACK_STOCK_FADE_SPRITE_SAMPLE_LIMIT);
        return;
    }
    CtrPage* page = &r->textures.pages[item->texturePageId];
    bool quantized = false;
    for (int32_t row = ty0; row < ty1; row++) {
        for (int32_t col = tx0; col < tx1; col++) {
            uint32_t pixel;
            if (!stockFadeTexel(r, page, col, row, &pixel, &quantized)) {
                CtrFallback_note(CTR_FALLBACK_STOCK_FADE_SPRITE_TILE_UNAVAILABLE);
                return;
            }
            if (pixel != UINT32_MAX) return;
        }
    }
    stockFadeRecord(r, makeColor(0xFFFFFFu, alpha).a);
}

FADE_CODE void CtrStockFade_sprite(Renderer* renderer, int32_t index, float x, float y, float ox, float oy,
                                  float sx, float sy, float angle, uint32_t color, float alpha) {
    stockFadeDrawSprite(renderer, index, x, y, ox, oy, sx, sy, angle, color, alpha);
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (r->stockFadeEnabled && (color & 0xFFFFFFu) == 0xFFFFFFu && angle == 0.0f && sx > 0.0f && sy > 0.0f && alpha > 0.0f)
        stockFadeSprite(r, index, x, y, ox, oy, sx, sy, alpha);
}

#ifndef CTRPORT_RENDER_TIMING
FADE_CODE void CtrStockFade_coarseSprite(Renderer* renderer, int32_t index, float x, float y, float ox, float oy,
                                        float sx, float sy, float angle, uint32_t color, float alpha) {
    stockFadeDrawCoarseSprite(renderer, index, x, y, ox, oy, sx, sy, angle, color, alpha);
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (r->stockFadeEnabled && (color & 0xFFFFFFu) == 0xFFFFFFu && angle == 0.0f && sx > 0.0f && sy > 0.0f && alpha > 0.0f)
        stockFadeSprite(r, index, x, y, ox, oy, sx, sy, alpha);
}
#endif

// This is reached only by the stock presenter, which is skipped whenever
// the composer or a legacy split has submitted the frame's screen targets.
FADE_CODE void CtrStockFade_present(CtrRenderer* r, const CtrSurface* app, C3D_Tex* tex) {
    CtrDlgtop_present(r, app, tex);
    uint8_t a = r->stockFadeEnabled ? r->stockFadeAlpha : 0;
    if (a == 0) return;
    if (r->bottomYielded) {
        CtrFallback_note(CtrStockFade_yieldOwner(&r->base));
        return;
    }
    bool gameBelow = CtrScreens_onBottom;
    if (CtrStockFade_statsLog()) {
        CtrFallback_note(gameBelow ? CTR_FALLBACK_STOCK_FADE_TOP_STATS_LOG :
                                     CTR_FALLBACK_STOCK_FADE_BOTTOM_STATS_LOG);
        return;
    }

    if (gameBelow && CtrLayout_originalBottom(&r->base)) return;

    // The stock game blit binds its own screen before CtrDlgtop_present.
    // UT does not hold a dialogue replay: a shown box on the bound, used
    // companion target is this frame's picture. A blank transfer isn't a
    // box, and a magnifier already samples the faded application surface.
    C3D_RenderTarget* target = r->boundTarget;
    gfxScreen_t screen = gameBelow ? GFX_TOP : GFX_BOTTOM;
    if (!r->dlg.shown || !r->boundTargetDrawn || !target->used || !target->linked || target->screen != screen) return;

    stockFadeCopyState(r);
    stockFadeScreenProjection(r);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA);
    stockFadeRect(r, 0.0f, 0.0f, (float) target->frameBuf.height, (float) TOP_SCREEN_H,
                  (CtrColor) { 255, 255, 255, a });
    stockFadeFlush(r);
}

OT_FADE_CODE void CtrTouchOriginal_fadePresent(CtrRenderer* r, const CtrSurface* app, C3D_Tex* tex) {
    // The pad/twin and its hand-back belong to their existing presenter.
    if (CtrTwintap_presentOriginalPad(r) == nullptr) CtrStockFade_present(r, app, tex);
}

#undef FADE_CODE
#undef OT_FADE_CODE
