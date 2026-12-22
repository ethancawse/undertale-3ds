// Keep the game's draw prefix for the declared application-image read. Only
// the two Heat scenes install these entries. The Split entries still present
// the frame, and the read replays the prefix once in application space.
#define HEAT_CODE __attribute__((noinline, noipa, section(".text_heat")))

// Victory dust peaked at 1,315 draws in G52 and 1,361 in G78. The next
// doubling step keeps 687 slots of margin over the larger prefix.
enum { HEAT_INITIAL_OPS = 256, HEAT_MAX_OPS = 2048, HEAT_STATES = 24, HEAT_DATA = 4096 };
enum {
    HEAT_OK, HEAT_UNSUPPORTED, HEAT_DRAW_LIMIT, HEAT_DRAW_ALLOC, HEAT_TEXT_LIMIT, HEAT_DEPTH, HEAT_SHADER,
    HEAT_STATE_LIMIT, HEAT_RECORDER_ALLOC, HEAT_NOT_INSTALLED, HEAT_STALE_FRAME, HEAT_NO_CLEAR, HEAT_EMPTY,
    HEAT_NO_DRAWPATH, HEAT_INACTIVE_DRAWPATH, HEAT_OTHER_RENDERER, HEAT_OPEN_BATCH, HEAT_NO_GPU, HEAT_NO_SURFACE,
    HEAT_OTHER_SURFACE, HEAT_BAD_RECT, HEAT_NO_TARGET, HEAT_OPEN_RUN, HEAT_WRONG_TARGET, HEAT_COPY_FAILED,
};
_Static_assert(HEAT_MAX_OPS == 8 * HEAT_INITIAL_OPS, "Heat capacity reaches its cap in three doublings");
_Static_assert(HEAT_COPY_FAILED <= 31, "Heat refusal bits fit below the adapter's clear bit");

typedef struct {
    RendererVtable below;
    RendererVtable* outer;
    const RendererVtable* original;
    CtrSkipOp* ops;
    size_t capacity;
    CtrSkipState states[HEAT_STATES];
    uint8_t data[HEAT_DATA];
    int32_t frame;
    uint32_t count, stateCount, used;
    bool cleared;
    uint8_t failure;
} HeatRead;

static HeatRead* heatRead __attribute__((section(".bss_heat,\"aw\",%nobits @")));

// Keep the frozen skip replay callers independent of Heat's state helpers.
static HEAT_CODE void heatSaveTarget(CtrRenderer* r, CtrTargetState* st) {
    st->viewport = r->viewport;
    st->scissorEnabled = r->scissorEnabled;
    st->scissor = r->scissor;
    st->hostPass = r->hostPass;
    memcpy(st->gmlMatrices, r->base.gmlMatrices, sizeof(st->gmlMatrices));
    st->cameraCurrent = r->base.cameraCurrent;
    st->portX = r->base.CPortX;
    st->portY = r->base.CPortY;
    st->portW = r->base.CPortW;
    st->portH = r->base.CPortH;
}

static HEAT_CODE void heatStateCapture(CtrRenderer* r, CtrSkipState* st) {
    memset(st, 0, sizeof(*st)); // compared whole, padding too
    heatSaveTarget(r, &st->target);
    st->blendFactors = r->base.blendFactors;
    st->blendMode = r->blendMode;
    st->font = r->base.drawFont;
    st->halign = r->base.drawHalign;
    st->valign = r->base.drawValign;
    st->fogColor = r->fogColor;
    st->blendEnable = r->blendEnable;
    st->alphaTestEnable = r->alphaTestEnable;
    st->fogEnable = r->fogEnable;
    st->texFilter = r->base.texFilter;
    memcpy(st->colorWrite, r->colorWrite, sizeof(st->colorWrite));
    st->alphaTestRef = r->alphaTestRef;
    st->filterOverride = r->filterOverride;
    st->shaderFx = r->shaderFx;
    st->fxShader = r->fxShader;
}

static HEAT_CODE bool heatStateSame(const CtrRenderer* r, const CtrSkipState* st) {
    return st->shaderFx == r->shaderFx && st->fxShader == r->fxShader && st->blendMode == r->blendMode && st->blendEnable == r->blendEnable &&
           st->alphaTestEnable == r->alphaTestEnable &&
           st->alphaTestRef == r->alphaTestRef && st->fogEnable == r->fogEnable && st->texFilter == r->base.texFilter &&
           st->filterOverride == r->filterOverride && st->font == r->base.drawFont && st->halign == r->base.drawHalign &&
           st->valign == r->base.drawValign && st->fogColor == r->fogColor && memcmp(st->colorWrite, r->colorWrite, sizeof(st->colorWrite)) == 0 &&
           memcmp(&st->blendFactors, &r->base.blendFactors, sizeof(st->blendFactors)) == 0 &&
           st->target.cameraCurrent == r->base.cameraCurrent && st->target.portX == r->base.CPortX && st->target.portY == r->base.CPortY &&
           st->target.portW == r->base.CPortW && st->target.portH == r->base.CPortH && st->target.hostPass == r->hostPass &&
           st->target.scissorEnabled == r->scissorEnabled && memcmp(&st->target.viewport, &r->viewport, sizeof(r->viewport)) == 0 &&
           memcmp(&st->target.scissor, &r->scissor, sizeof(r->scissor)) == 0 &&
           memcmp(st->target.gmlMatrices, r->base.gmlMatrices, sizeof(st->target.gmlMatrices)) == 0;
}

static HEAT_CODE void heatStateApply(CtrRenderer* r, const CtrSkipState* st) {
    restoreState(r, &st->target); // the viewport, scissor and projection
    r->base.blendFactors = st->blendFactors;
    r->blendMode = st->blendMode;
    r->base.drawFont = st->font;
    r->base.drawHalign = st->halign;
    r->base.drawValign = st->valign;
    r->fogColor = st->fogColor;
    r->blendEnable = st->blendEnable;
    r->alphaTestEnable = st->alphaTestEnable;
    r->fogEnable = st->fogEnable;
    r->base.texFilter = st->texFilter;
    memcpy(r->colorWrite, st->colorWrite, sizeof(r->colorWrite));
    r->alphaTestRef = st->alphaTestRef;
    r->filterOverride = st->filterOverride;
    if (r->shaderFx != st->shaderFx || r->fxShader != st->fxShader) {
        flushBatch(r);
        r->shaderFx = st->shaderFx;
        r->fxShader = st->fxShader;
    }
    applyBlend(r);
    applyAlphaTest(r);
    applyColorWrite(r);
    applyTexEnv(r);
}

static HEAT_CODE bool heatApplication(Renderer* renderer) {
    return ((CtrRenderer*) renderer)->boundSurface == renderer->runner->applicationSurfaceId;
}

// A dying monster can add hundreds of dust draws before the observer reads.
// Keep the larger heap buffer for the application session, including later
// fights. Reuse it across clears and allocate only when capacity grows.
static HEAT_CODE uint8_t heatGrow(HeatRead* heat) {
    if (heat->capacity == HEAT_MAX_OPS) return HEAT_DRAW_LIMIT;
    size_t capacity = heat->capacity == 0 ? HEAT_INITIAL_OPS : 2 * heat->capacity;
    CtrSkipOp* ops = realloc(heat->ops, capacity * sizeof(*ops));
    if (ops == nullptr) return HEAT_DRAW_ALLOC;
    heat->ops = ops;
    heat->capacity = capacity;
    return HEAT_OK;
}

static HEAT_CODE CtrSkipOp* heatRecord(Renderer* renderer, uint8_t kind, const void* data, size_t bytes) {
    HeatRead* heat = heatRead;
    if (!heat->cleared || heat->failure != HEAT_OK || !heatApplication(renderer)) return nullptr;
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (bytes > HEAT_DATA - heat->used) heat->failure = HEAT_TEXT_LIMIT;
    else if (r->depth.active) heat->failure = HEAT_DEPTH;
    else if (r->shaderFx != SHADER_FX_NONE) heat->failure = HEAT_SHADER;
    if (heat->failure != HEAT_OK) return nullptr;
    if (heat->count == heat->capacity && (heat->failure = heatGrow(heat)) != HEAT_OK) return nullptr;
    if (heat->stateCount == 0 || !heatStateSame(r, &heat->states[heat->stateCount - 1])) {
        if (heat->stateCount == HEAT_STATES) {
            heat->failure = HEAT_STATE_LIMIT;
            return nullptr;
        }
        heatStateCapture(r, &heat->states[heat->stateCount++]);
    }
    CtrSkipOp* op = &heat->ops[heat->count++];
    *op = (CtrSkipOp) {.kind = kind, .state = heat->stateCount - 1};
    if (bytes != 0) {
        op->i[6] = heat->used;
        memcpy(heat->data + heat->used, data, bytes);
        heat->used += (bytes + 3u) & ~3u;
    }
    return op;
}

static HEAT_CODE void heatClear(Renderer* r, uint32_t color, float alpha) {
    if (heatApplication(r)) {
        HeatRead* heat = heatRead;
        heat->count = heat->stateCount = heat->used = 0;
        heat->cleared = true;
        heat->failure = HEAT_OK;
        CtrSkipOp* op = heatRecord(r, SR_CLEAR, nullptr, 0);
        if (op != nullptr) {
            op->c[0] = color;
            op->f[0] = alpha;
        }
    }
    heatRead->below.clearScreen(r, color, alpha);
}

static HEAT_CODE void heatSprite(Renderer* r, int32_t item, float x, float y, float ox, float oy, float sx, float sy,
                                 float angle, uint32_t color, float alpha) {
    CtrSkipOp* op = heatRecord(r, SR_SPRITE, nullptr, 0);
    if (op != nullptr) {
        op->i[0] = item;
        op->c[0] = color;
        SKIP_F(op, x, y, ox, oy, sx, sy, angle, alpha);
    }
    heatRead->below.drawSprite(r, item, x, y, ox, oy, sx, sy, angle, color, alpha);
}

static HEAT_CODE void heatPart(Renderer* r, int32_t item, float u, float v, float w, float h, float x, float y, float sx,
                              float sy, float angle, float px, float py, uint32_t color, float alpha) {
    CtrSkipOp* op = heatRecord(r, SR_SPRITE_PART, nullptr, 0);
    if (op != nullptr) {
        op->i[0] = item;
        op->c[0] = color;
        SKIP_F(op, u, v, w, h, x, y, sx, sy, angle, px, py, alpha);
    }
    heatRead->below.drawSpritePart(r, item, u, v, w, h, x, y, sx, sy, angle, px, py, color, alpha);
}

static HEAT_CODE void heatTiled(Renderer* r, int32_t item, float ox, float oy, float x, float y, float sx, float sy,
                                bool tileX, bool tileY, float w, float h, uint32_t color, float alpha) {
    CtrSkipOp* op = heatRecord(r, SR_SPRITE_TILED, nullptr, 0);
    if (op != nullptr) {
        op->i[0] = item;
        op->flag = tileX | (tileY << 1);
        op->c[0] = color;
        SKIP_F(op, ox, oy, x, y, sx, sy, w, h, alpha);
    }
    heatRead->below.drawSpriteTiled(r, item, ox, oy, x, y, sx, sy, tileX, tileY, w, h, color, alpha);
}

static HEAT_CODE void heatRect(Renderer* r, float x0, float y0, float x1, float y1, uint32_t color, float alpha, bool outline) {
    CtrSkipOp* op = heatRecord(r, SR_RECT, nullptr, 0);
    if (op != nullptr) {
        op->flag = outline;
        op->c[0] = color;
        SKIP_F(op, x0, y0, x1, y1, alpha);
    }
    heatRead->below.drawRectangle(r, x0, y0, x1, y1, color, alpha, outline);
}

static HEAT_CODE void heatText(Renderer* r, const char* text, float x, float y, float sx, float sy, float angle, float sep) {
    CtrSkipOp* op = text != nullptr ? heatRecord(r, SR_TEXT, text, strlen(text) + 1) : nullptr;
    if (op != nullptr) {
        op->c[0] = r->drawColor;
        SKIP_F(op, x, y, sx, sy, angle, sep, r->drawAlpha);
    }
    heatRead->below.drawText(r, text, x, y, sx, sy, angle, sep);
}

static HEAT_CODE void heatTextColor(Renderer* r, const char* text, float x, float y, float sx, float sy, float angle,
                                    int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float sep) {
    CtrSkipOp* op = text != nullptr ? heatRecord(r, SR_TEXT_COLOR, text, strlen(text) + 1) : nullptr;
    if (op != nullptr) {
        op->c[0] = c1;
        op->c[1] = c2;
        op->c[2] = c3;
        op->c[3] = c4;
        SKIP_F(op, x, y, sx, sy, angle, alpha, sep);
    }
    heatRead->below.drawTextColor(r, text, x, y, sx, sy, angle, c1, c2, c3, c4, alpha, sep);
}

// A draw outside the recorded set invalidates the prefix if it writes to the
// application image. Keep optional entries optional for the game renderer.
static HEAT_CODE void heatUnsupported(Renderer* r) {
    if (heatRead->failure == HEAT_OK && heatApplication(r)) heatRead->failure = HEAT_UNSUPPORTED;
}

#define HEAT_UNSUPPORTED(name, signature, args) \
    static HEAT_CODE void heat_##name signature { \
        heatUnsupported(r); \
        heatRead->below.name args; \
    }
HEAT_UNSUPPORTED(drawSpritePartColor, (Renderer* r, int32_t item, float u, float v, float w, float h, float x, float y,
                 float sx, float sy, float a, float px, float py, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float alpha),
                 (r, item, u, v, w, h, x, y, sx, sy, a, px, py, c1, c2, c3, c4, alpha))
HEAT_UNSUPPORTED(drawSpritePos, (Renderer* r, int32_t item, float x1, float y1, float x2, float y2, float x3, float y3, float x4,
                 float y4, float alpha), (r, item, x1, y1, x2, y2, x3, y3, x4, y4, alpha))
HEAT_UNSUPPORTED(drawRectangleColor, (Renderer* r, float x0, float y0, float x1, float y1, uint32_t c1, uint32_t c2, uint32_t c3,
                 uint32_t c4, float alpha, bool outline), (r, x0, y0, x1, y1, c1, c2, c3, c4, alpha, outline))
HEAT_UNSUPPORTED(drawLine, (Renderer* r, float x0, float y0, float x1, float y1, float w, uint32_t c, float a),
                 (r, x0, y0, x1, y1, w, c, a))
HEAT_UNSUPPORTED(drawLineColor, (Renderer* r, float x0, float y0, float x1, float y1, float w, uint32_t c1, uint32_t c2, float a),
                 (r, x0, y0, x1, y1, w, c1, c2, a))
HEAT_UNSUPPORTED(drawLines, (Renderer* r, const float* xy, int32_t n, float w, uint32_t c, float a), (r, xy, n, w, c, a))
HEAT_UNSUPPORTED(drawTriangle, (Renderer* r, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c1, uint32_t c2,
                 uint32_t c3, float a, bool outline), (r, x1, y1, x2, y2, x3, y3, c1, c2, c3, a, outline))
HEAT_UNSUPPORTED(drawTriangleFan, (Renderer* r, float x, float y, const float* xs, const float* ys, int32_t n, uint32_t center,
                 uint32_t edge, float a), (r, x, y, xs, ys, n, center, edge, a))
HEAT_UNSUPPORTED(drawTextUI, (Renderer* r, const char* text, float x, float y, float sx, float sy, float angle,
                 int32_t c1, int32_t c2, int32_t c3, int32_t c4, float a, float sep), (r, text, x, y, sx, sy, angle, c1, c2, c3, c4, a, sep))
HEAT_UNSUPPORTED(primitiveEnd, (Renderer* r), (r))
HEAT_UNSUPPORTED(drawVertexBuffer, (Renderer* r, VertexBuffer* b, int32_t p, int32_t t, int32_t off, int32_t n), (r, b, p, t, off, n))
HEAT_UNSUPPORTED(drawTile, (Renderer* r, RoomTile* tile, float x, float y), (r, tile, x, y))
HEAT_UNSUPPORTED(drawTiledPart, (Renderer* r, int32_t i, int32_t u, int32_t v, int32_t w, int32_t h, float x, float y, float dw,
                 float dh, uint32_t c, float a), (r, i, u, v, w, h, x, y, dw, dh, c, a))
HEAT_UNSUPPORTED(drawSurface, (Renderer* r, int32_t id, int32_t u, int32_t v, int32_t w, int32_t h, float x, float y, float sx,
                 float sy, float angle, uint32_t c, float a), (r, id, u, v, w, h, x, y, sx, sy, angle, c, a))
HEAT_UNSUPPORTED(drawSurfaceColor, (Renderer* r, int32_t id, int32_t u, int32_t v, int32_t w, int32_t h, float x, float y, float sx,
                 float sy, float angle, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float a),
                 (r, id, u, v, w, h, x, y, sx, sy, angle, c1, c2, c3, c4, a))
HEAT_UNSUPPORTED(drawSurfaceTiled, (Renderer* r, int32_t id, float x, float y, float sx, float sy, float w, float h,
                 uint32_t c, float a), (r, id, x, y, sx, sy, w, h, c, a))
#undef HEAT_UNSUPPORTED

void CtrDrawpath_heatFrame(Renderer* renderer, RendererVtable* outer, const RendererVtable* original);
HEAT_CODE void CtrDrawpath_heatFrame(Renderer* renderer, RendererVtable* outer, const RendererVtable* original) {
    if (heatRead == nullptr) heatRead = calloc(1, sizeof(*heatRead));
    HeatRead* heat = heatRead;
    if (heat == nullptr) return;
    heat->frame = renderer->runner->frameCount;
    heat->cleared = false;
    heat->outer = outer;
    heat->original = original;
    heat->below = *outer;
    outer->clearScreen = heatClear;
    outer->drawSprite = heatSprite;
    outer->drawSpritePart = heatPart;
    outer->drawRectangle = heatRect;
    outer->drawText = heatText;
    outer->drawTextColor = heatTextColor;
    if (outer->drawSpriteTiled != nullptr) outer->drawSpriteTiled = heatTiled;
#define HEAT_WRAP(name) if (outer->name != nullptr) outer->name = heat_##name
    HEAT_WRAP(drawSpritePartColor);
    HEAT_WRAP(drawSpritePos);
    HEAT_WRAP(drawRectangleColor);
    HEAT_WRAP(drawLine);
    HEAT_WRAP(drawLineColor);
    HEAT_WRAP(drawLines);
    HEAT_WRAP(drawTriangle);
    HEAT_WRAP(drawTriangleFan);
    HEAT_WRAP(drawTextUI);
    HEAT_WRAP(primitiveEnd);
    HEAT_WRAP(drawVertexBuffer);
    HEAT_WRAP(drawTile);
    HEAT_WRAP(drawTiledPart);
    HEAT_WRAP(drawSurface);
    HEAT_WRAP(drawSurfaceColor);
    HEAT_WRAP(drawSurfaceTiled);
#undef HEAT_WRAP
}

// The first two slices are the native application and Split layer. Borrow a
// third only from the same live VRAM allocation. Check its allocator extent
// independently of the texture metadata before constructing any slice pointer.
static HEAT_CODE bool heatTarget(CtrRenderer* r, CtrSurface* s, C3D_RenderTarget* target) {
    const BsGpu* g = bsGpu;
    void* app = s->tex.data;
    uintptr_t base = (uintptr_t) app;
    uintptr_t vramEnd = OS_VRAM_VADDR + OS_VRAM_SIZE;
    if (base < OS_VRAM_VADDR || base >= vramEnd || (base & 0x7fu) != 0 ||
        app != r->appView.tex.data || app != g->appData ||
        s->target == nullptr || s->target != g->appTarget || s->shift != 1 || g->target == nullptr) return false;

    size_t backing = r->appView.tex.size;
    size_t slice = s->tex.size;
    if (backing > vramEnd - base || backing > vramGetSize(app) || slice == 0 || slice > backing) return false;
    size_t stride = (slice + 0xfffu) & ~0xfffu;
    if (2 * stride > backing - slice) return false;

    const C3D_FrameBuf* original = &s->target->frameBuf;
    const C3D_FrameBuf* split = &g->target->frameBuf;
    unsigned width = s->tex.width, height = s->tex.height, rows = original->height;
    if (s->tex.fmt != GPU_RGBA8 || C3D_TexGetType(&s->tex) != GPU_TEX_2D || width < 8 || width > 1024 ||
        (width & (width - 1)) != 0 || height < 8 || height > 1024 || (height & (height - 1)) != 0 ||
        rows == 0 || (rows & 7u) != 0 || rows > height ||
        original->colorBuf != app || original->depthBuf != nullptr || original->block32 ||
        original->width != width || original->colorFmt != GPU_RB_RGBA8 || slice != width * rows * 4u ||
        g->tex.size != slice || g->tex.data != (void*) (base + stride) || split->colorBuf != g->tex.data ||
        split->width != width || split->height != rows || split->colorFmt != GPU_RB_RGBA8 ||
        split->depthBuf != nullptr || split->block32) return false;

    // An unlinked descriptor owns no image or depth and is never registered with
    // the frame queue. C3D_SetFrameBuf copies the framebuffer into its context.
    C3D_Tex source = s->tex;
    source.data = (void*) (base + 2 * stride);
    C3D_FrameBufTex(&target->frameBuf, &source, GPU_TEXFACE_2D, 0);
    target->frameBuf.height = original->height;
    return true;
}

// Keep GCC's dispatch inside the Heat area. An ARM jump table would go in
// the renderer's frozen .rodata.
static HEAT_CODE __attribute__((optimize("no-jump-tables")))
void heatDraw(Renderer* renderer, const HeatRead* heat, const CtrSkipOp* op) {
    const RendererVtable* original = heat->original;
    const float* f = op->f;
    const uint32_t* c = op->c;
    const int32_t* i = op->i;
    switch (op->kind) {
    case SR_CLEAR: ctrClearScreen(renderer, c[0], f[0]); break;
    case SR_SPRITE: original->drawSprite(renderer, i[0], f[0], f[1], f[2], f[3], f[4], f[5], f[6], c[0], f[7]); break;
    case SR_SPRITE_PART:
        original->drawSpritePart(renderer, i[0], f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], c[0], f[11]);
        break;
    case SR_SPRITE_TILED:
        original->drawSpriteTiled(renderer, i[0], f[0], f[1], f[2], f[3], f[4], f[5], (op->flag & 1) != 0, (op->flag & 2) != 0,
                                  f[6], f[7], c[0], f[8]);
        break;
    case SR_RECT: original->drawRectangle(renderer, f[0], f[1], f[2], f[3], c[0], f[4], op->flag != 0); break;
    case SR_TEXT:
        renderer->drawColor = c[0];
        renderer->drawAlpha = f[6];
        original->drawText(renderer, (const char*) heat->data + i[6], f[0], f[1], f[2], f[3], f[4], f[5]);
        break;
    case SR_TEXT_COLOR:
        original->drawTextColor(renderer, (const char*) heat->data + i[6], f[0], f[1], f[2], f[3], f[4], c[0], c[1], c[2], c[3], f[5], f[6]);
        break;
    }
}

static HEAT_CODE bool heatReplay(CtrRenderer* r, HeatRead* heat, C3D_RenderTarget* target) {
    CtrSkipState saved;
    heatStateCapture(r, &saved);
    uint32_t color = r->base.drawColor;
    float alpha = r->base.drawAlpha;
    C3D_RenderTarget* previous = r->boundTarget;
    C3D_RenderTarget* cleared = r->clearedTarget;
    bool drawn = r->boundTargetDrawn;
    bool quad = r->quadClears;
    flushBatch(r);
    if (!C3D_FrameDrawOn(target)) return false;
    r->boundTarget = target;
    r->boundTargetDrawn = false;
    r->clearedTarget = nullptr;
    r->quadClears = true;
    unsigned state = HEAT_STATES;
    for (unsigned i = 0; i < heat->count; ++i) {
        const CtrSkipOp* op = &heat->ops[i];
        if (op->state != state) {
            state = op->state;
            heatStateApply(r, &heat->states[state]);
        }
        heatDraw(&r->base, heat, op);
    }
    flushBatch(r);
    r->boundTarget = previous;
    r->boundTargetDrawn = drawn;
    r->clearedTarget = cleared;
    r->quadClears = quad;
    r->base.drawColor = color;
    r->base.drawAlpha = alpha;
    C3D_FrameDrawOn(previous);
    heatStateApply(r, &saved);
    return true;
}

static HEAT_CODE int32_t heatCopy(Renderer* renderer, void* source, int32_t x, int32_t y, int32_t w, int32_t h,
                                 bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    // Copy the requested Original-space rectangle from the replay, with its
    // original odd-pixel phase. An allocation can relocate the surface array.
    CtrRenderer* r = (CtrRenderer*) renderer;
    int32_t id = renderer->runner->applicationSurfaceId;
    r->boundTargetDrawn = true;
    r->surfaces[id].tex.data = source;
    int32_t sprite = ctrCreateSpriteFromSurface(renderer, id, x, y, w, h, removeback, smooth, xorig, yorig);
    r->surfaces[id].tex.data = bsGpu->appData;
    return sprite;
}

int32_t CtrDrawpath_heatCapture(Renderer* renderer, int32_t x, int32_t y, int32_t w, int32_t h,
                               bool removeback, bool smooth, int32_t xorig, int32_t yorig, const char** reason);
// File-scope names leave GCC's existing function-local constant numbering alone.
#define HEAT_REASON(code, message) \
    static const char heatReason_##code[] __attribute__((section(".rodata.heat"))) = message
HEAT_REASON(HEAT_RECORDER_ALLOC, "recorder allocation failed");
HEAT_REASON(HEAT_STALE_FRAME, "recorder belongs to another frame");
HEAT_REASON(HEAT_NOT_INSTALLED, "recorder not installed");
HEAT_REASON(HEAT_NO_CLEAR, "recorder did not see the application clear");
HEAT_REASON(HEAT_DRAW_LIMIT, "draw limit reached");
HEAT_REASON(HEAT_DRAW_ALLOC, "draw buffer allocation failed");
HEAT_REASON(HEAT_TEXT_LIMIT, "recorded text exceeds its buffer");
HEAT_REASON(HEAT_DEPTH, "depth drawing is active");
HEAT_REASON(HEAT_SHADER, "a shader effect is active");
HEAT_REASON(HEAT_STATE_LIMIT, "draw state limit reached");
HEAT_REASON(HEAT_UNSUPPORTED, "unsupported application draw in prefix");
HEAT_REASON(HEAT_EMPTY, "draw prefix is empty");
HEAT_REASON(HEAT_NO_DRAWPATH, "draw path has no state");
HEAT_REASON(HEAT_INACTIVE_DRAWPATH, "draw path frame is inactive");
HEAT_REASON(HEAT_OTHER_RENDERER, "draw path does not own the application layer");
HEAT_REASON(HEAT_OPEN_BATCH, "draw path batch is still open");
HEAT_REASON(HEAT_NO_GPU, "Split targets are unavailable");
HEAT_REASON(HEAT_NO_SURFACE, "application surface is missing");
HEAT_REASON(HEAT_OTHER_SURFACE, "another surface is bound");
HEAT_REASON(HEAT_BAD_RECT, "capture rectangle is outside the application surface");
HEAT_REASON(HEAT_NO_TARGET, "application replay target could not be made");
HEAT_REASON(HEAT_OPEN_RUN, "draw path run could not be closed");
HEAT_REASON(HEAT_WRONG_TARGET, "application target was not restored");
HEAT_REASON(HEAT_COPY_FAILED, "sprite copy failed after replay");
#undef HEAT_REASON

#define HEAT_REFUSE(code) do { \
    *reason = heatReason_##code; \
    return -(code); \
} while (0)
HEAT_CODE int32_t CtrDrawpath_heatCapture(Renderer* renderer, int32_t x, int32_t y, int32_t w, int32_t h,
                                         bool removeback, bool smooth, int32_t xorig, int32_t yorig, const char** reason) {
    HeatRead* heat = heatRead;
    if (heat == nullptr) HEAT_REFUSE(HEAT_RECORDER_ALLOC);
    if (heat->frame != renderer->runner->frameCount) HEAT_REFUSE(HEAT_STALE_FRAME);
    if (heat->outer == nullptr) HEAT_REFUSE(HEAT_NOT_INSTALLED);
    *heat->outer = heat->below; // Heat's output rows go directly to the composer's fast entries.
    heat->outer = nullptr;
    if (!heat->cleared) HEAT_REFUSE(HEAT_NO_CLEAR);
    if (heat->failure == HEAT_DRAW_LIMIT) HEAT_REFUSE(HEAT_DRAW_LIMIT);
    if (heat->failure == HEAT_DRAW_ALLOC) HEAT_REFUSE(HEAT_DRAW_ALLOC);
    if (heat->failure == HEAT_TEXT_LIMIT) HEAT_REFUSE(HEAT_TEXT_LIMIT);
    if (heat->failure == HEAT_DEPTH) HEAT_REFUSE(HEAT_DEPTH);
    if (heat->failure == HEAT_SHADER) HEAT_REFUSE(HEAT_SHADER);
    if (heat->failure == HEAT_STATE_LIMIT) HEAT_REFUSE(HEAT_STATE_LIMIT);
    if (heat->failure != HEAT_OK) HEAT_REFUSE(HEAT_UNSUPPORTED);
    if (heat->count == 0) HEAT_REFUSE(HEAT_EMPTY);
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (d == nullptr) HEAT_REFUSE(HEAT_NO_DRAWPATH);
    if (!d->live) HEAT_REFUSE(HEAT_INACTIVE_DRAWPATH);
    if (!d->mine) HEAT_REFUSE(HEAT_OTHER_RENDERER);
    if (d->inBatch) HEAT_REFUSE(HEAT_OPEN_BATCH);
    if (bsGpu == nullptr) HEAT_REFUSE(HEAT_NO_GPU);
    CtrSurface* s = bsApp(r);
    if (s == nullptr) HEAT_REFUSE(HEAT_NO_SURFACE);
    if (!heatApplication(renderer)) HEAT_REFUSE(HEAT_OTHER_SURFACE);
    if (x < 0 || y < 0 || w <= 0 || h <= 0 || w > s->width - x || h > s->height - y)
        HEAT_REFUSE(HEAT_BAD_RECT);
    if (d->open != 0 && dpOthers(r, d, DP_KINDS) >= CTR_PLACE_NO_GROUP)
        HEAT_REFUSE(HEAT_OPEN_RUN);
    dpLeave(r, d);
    if (r->boundTarget != s->target) HEAT_REFUSE(HEAT_WRONG_TARGET);

    C3D_RenderTarget target = {0};
    if (!heatTarget(r, s, &target) || !heatReplay(r, heat, &target)) HEAT_REFUSE(HEAT_NO_TARGET);

    int32_t sprite = heatCopy(renderer, target.frameBuf.colorBuf, x, y, w, h, removeback, smooth, xorig, yorig);
    if (sprite < 0) HEAT_REFUSE(HEAT_COPY_FAILED);
    return sprite;
}
#undef HEAT_REFUSE

#undef HEAT_CODE
