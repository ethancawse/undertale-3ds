// Ordered, uniform-colour upright sprite parts under a single renderer placement.
#define WAVER_CODE __attribute__((noipa, section(".text_waverbatch")))

typedef struct {
    float x[4], y[4], uv[4];
} WaverQuad;
// The quads held for one reservation, in the caller's storage: room for every row it hands waverEmit.
typedef struct {
    C3D_Tex* tex;
    unsigned n;
    bool multiSafe;
    WaverQuad* quads;
} WaverSpan;

static struct {
    WaverQuad quads[CTR_WAVER_ROWS];
    CtrStripPart parts[CTR_WAVER_ROWS];
} *waverStorage;

__typeof__(bpDrawSpritePart) waverBonePart __asm__("bpDrawSpritePart");
extern int16_t waverBoneObjects[BONEPULSE_OBJECTS] __asm__("bonePieceObj");

static inline __attribute__((always_inline)) unsigned waverPartGuard(const Renderer* renderer, const RendererVtable* inner) {
    if (inner == nullptr) return CTR_WAVER_STATE;
    if (inner->drawSpritePart == e5xDrawSpritePart) return 0;
    if (inner->drawSpritePart != waverBonePart) return CTR_WAVER_STATE;
    const VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    if (inst == nullptr || vm->currentEventType != EVENT_DRAW) return 0;
    if (waverBoneObjects[0] == -2) return CTR_WAVER_BONEPULSE;
    if (inst->objectIndex < 0) return 0;
    for (unsigned k = 0; k < BONEPULSE_OBJECTS; ++k)
        if (inst->objectIndex == waverBoneObjects[k]) return CTR_WAVER_BONEPULSE;
    return 0;
}

unsigned WAVER_CODE CtrWaver_emitGuard(Renderer* renderer, const RendererVtable* inner, int32_t tpagIndex) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    unsigned reason = waverPartGuard(renderer, inner);
    if (reason != 0) return reason;
    if (r->boundSurface >= 0 && (renderer->runner == nullptr || r->boundSurface != renderer->runner->applicationSurfaceId))
        return CTR_WAVER_BOUND_SURFACE;
    // reserveBatch releases held work before reserving the next draw, in order.
    if (!r->inFrame || r->boundTarget == nullptr ||
        r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->palNextB != nullptr ||
        r->smart.emitting || r->magnifier.active || recordingSurface(r) != nullptr ||
        r->addHold.mode == ADD_HOLD_EMITTING || r->spillLoadPending ||
        (uint32_t) tpagIndex >= r->originalTpagCount)
        return CTR_WAVER_STATE;
    if (r->boundSurface >= 0) {
        const CtrSurface* s = &r->surfaces[r->boundSurface];
        if (s->pattern.version == s->version || s->skipRec != nullptr || s->lazy != nullptr) return CTR_WAVER_STATE;
    }
    int32_t pageId = renderer->dataWin->tpag.items[tpagIndex].texturePageId;
    return (uint32_t) pageId < r->textures.pageCount && r->textures.pages[pageId].layoutKnown ? 0 : CTR_WAVER_STATE;
}

static void WAVER_CODE waverFlush(CtrRenderer* r, WaverSpan* span, CtrColor c) {
    if (span->n == 0) return;
    const unsigned count = span->n;
    span->n = 0;
    CtrVertex* v = reserveBatch(r, span->tex, count * 6, span->multiSafe, count);
    if (v == nullptr) return;
#ifndef CTRPORT_M0B_T1 // the lab and -pt forms' counts (CtrWaver_report); the release form keeps none
    CtrWaver_counts.quads += count;
    ++CtrWaver_counts.flushes;
#endif
    if (r->boundSurface >= 0 && count > 1) {
        // Each reference reservation advances the surface version once.
        r->contentSerial += count - 1;
        r->surfaces[r->boundSurface].version = r->contentSerial;
    }
    const float z = r->vertexZ;
    for (unsigned k = 0; k < count; ++k) {
        const float* x = span->quads[k].x;
        const float* y = span->quads[k].y;
        const float* uv = span->quads[k].uv;
        setVertex(&v[0], x[0], y[0], z, uv[0], uv[1], c);
        setVertex(&v[1], x[1], y[1], z, uv[2], uv[1], c);
        setVertex(&v[2], x[2], y[2], z, uv[2], uv[3], c);
        if (r->batchQuads) {
            setVertex(&v[3], x[3], y[3], z, uv[0], uv[3], c);
            v += 4;
        } else {
            setVertex(&v[3], x[0], y[0], z, uv[0], uv[1], c);
            setVertex(&v[4], x[2], y[2], z, uv[2], uv[3], c);
            setVertex(&v[5], x[3], y[3], z, uv[0], uv[3], c);
            v += 6;
        }
    }
}

static void WAVER_CODE waverAppend(CtrRenderer* r, WaverSpan* span, C3D_Tex* tex, const float* x,
                                    const float* y, const float* uv, CtrColor c) {
    bool multiSafe = uv[1] >= MULTI_MIN_V && uv[3] >= MULTI_MIN_V && 1.0f >= uv[1] && 1.0f >= uv[3];
    if (span->n != 0 && (span->tex != tex || span->multiSafe != multiSafe))
        waverFlush(r, span, c);
    span->tex = tex;
    span->multiSafe = multiSafe;
    unsigned n = span->n++;
    memcpy(span->quads[n].x, x, sizeof span->quads[n].x);
    memcpy(span->quads[n].y, y, sizeof span->quads[n].y);
    memcpy(span->quads[n].uv, uv, sizeof span->quads[n].uv);
}

static inline __attribute__((always_inline)) bool waverSmartCandidate(CtrRenderer* r, int32_t tpagIndex, float alpha) {
    if (!r->smart.active || 0.0f >= alpha) return false;
    uint8_t known = r->smart.itemState != nullptr ? r->smart.itemState[tpagIndex] : 0;
    return known == 0 || (known & ITEM_FINE) != 0;
}

static inline __attribute__((always_inline)) bool waverNeedsSmart(CtrRenderer* r, int32_t tpagIndex, const CtrStripPart* row,
                                                                  const float* px, const float* py, float alpha) {
    if (!waverSmartCandidate(r, tpagIndex, alpha)) return false;
    // Match smartSpriteFine under the installed placement, including the clipped row endpoints.
    return !(smartTexelSide(r, (px[1] - px[0]) / row->sw, (py[1] - py[0]) / row->sw,
                            (px[3] - px[0]) / row->sh, (py[3] - py[0]) / row->sh) >= SMART_FINE_SIDE);
}

static inline __attribute__((always_inline)) uint8_t waverAlphaByte(float alpha, uint8_t rounded) {
    // The ordinary part renderer reaches makeColor through the ABQ alpha stub.
    // That stub makes its result truncate alpha * 255 in the open unit interval.
    return alpha > 0.0f && alpha < 1.0f ? (uint8_t) (alpha * 255.0f) : rounded;
}

// The rows in order, into span's storage; true when a Smart row went through the part entry.
static bool WAVER_CODE waverEmit(Renderer* renderer, int32_t tpagIndex, const CtrStripPart* parts, unsigned count,
                                 uint32_t colour, float alpha, const RendererVtable* inner, WaverSpan* span) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    const TexturePageItem* tpag = &renderer->dataWin->tpag.items[tpagIndex];
    CtrPage* page = &r->textures.pages[tpag->texturePageId];
    span->n = 0;
    CtrColor c = makeColor(colour, alpha);
    // Before the ABQ stub, the ordinary part entry tests the rounded alpha for an early skip.
    if (c.a == 0 && transparentDrawIsNoop(r)) return false;
    c.a = waverAlphaByte(alpha, c.a);
    const CtrColor colours[4] = { c, c, c, c };
    const bool bonePlain = inner->drawSpritePart == waverBonePart;
    float zero = 0.0f;
    __asm__("" : "+t"(zero)); // Preserve bpDrawSpritePart's addition of positive zero under -ffast-math.
    bool smartRows = false;
    for (unsigned k = 0; k < count; ++k) {
        const CtrStripPart* q = &parts[k];
        float x0 = bonePlain ? q->x + zero : q->x;
        float y0 = bonePlain ? q->y + zero : q->y;
        float px[4] = { x0, x0 + q->sw * q->xs, x0 + q->sw * q->xs, x0 };
        float py[4] = { y0, y0, y0 + q->sh * q->ys, y0 + q->sh * q->ys };
        page->lastUsedFrame = r->textures.frame;
        if (quadOutsideView(r, px, py)) continue;
        if (waverNeedsSmart(r, tpagIndex, q, px, py, alpha)) {
            waverFlush(r, span, c);
            e5xDrawSpritePart(renderer, tpagIndex, q->sx, q->sy, q->sw, q->sh, x0, y0,
                              q->xs, q->ys, 0, 0, 0, colour, alpha);
            smartRows = true;
            continue;
        }
        float sx0 = tpag->sourceX + q->sx, sy0 = tpag->sourceY + q->sy;
        float sx1 = sx0 + q->sw, sy1 = sy0 + q->sh;
        float gx[4], gy[4];
        const float *x = px, *y = py;
        // partEmit's placement (v8): the page rectangle's edges, so the row takes the PC's place as the part way does.
        if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) x = gx, y = gy;
        utkTilePart(page, sx0, sy0, sx1, sy1);
        if (utkTile.tile == -2) {
            // The ordinary split-page loop emits the seam's texture quads in row-major order.
            waverFlush(r, span, c);
            REGION_TILES(r, page, sx0, sy0, sx1, sy1, x, y, colours);
            continue;
        }
        if (utkTile.tile < 0) continue;
        CtrTile* tile = &page->tiles[utkTile.tile];
        const int32_t tx = utkTile.whole ? 0 : utkTile.tx0, ty = utkTile.whole ? 0 : utkTile.ty0;
        if (tile->lastUsedFrame != r->textures.frame || !tile->valid ||
            (r->textures.recordRoom >= 0 && tile->seenVisit != r->textures.recordVisit)) {
            // Texture residency work may flush the renderer or change a sampled texture.
            waverFlush(r, span, c);
            CtrTextures_ensureTilesBut(&r->textures, page, tx, ty, tx, ty, 0);
        }
        if (!tile->valid || (!utkTile.whole && !utkTile.part)) continue;
        // As in emitQuad, a quantized zero only skips emission after the tile work.
        if (c.a == 0 && transparentDrawIsNoop(r)) continue;
        float qx[4], qy[4];
        if (!utkTile.whole) {
            const float* s = utkTile.s;
            quadPosition(x, y, s[0], s[1], &qx[0], &qy[0]);
            quadPosition(x, y, s[2], s[1], &qx[1], &qy[1]);
            quadPosition(x, y, s[2], s[3], &qx[2], &qy[2]);
            quadPosition(x, y, s[0], s[3], &qx[3], &qy[3]);
            x = qx, y = qy;
        }
        waverAppend(r, span, CtrTextures_drawTex(tile), x, y, utkTile.uv, c);
    }
    waverFlush(r, span, c);
    return smartRows;
}

void WAVER_CODE CtrWaver_emit(Renderer* renderer, int32_t tpagIndex, const CtrStripPart* parts, unsigned count,
                             uint32_t colour, float alpha, const RendererVtable* inner) {
    WaverSpan span = { .quads = waverStorage->quads };
    if (waverEmit(renderer, tpagIndex, parts, count, colour, alpha, inner, &span))
        CtrWaver_fallback(CTR_WAVER_SMART_ROW, renderer);
}

#ifdef CTR_QUICK_SPAN_ON
// The numeric grid's span without a loan (ctr_quick.h CtrQuick_span; its producer is ctr_quick_numeric.h): the cells
// p at (xs[g], ys[j]), each the call the typed region makes through Renderer_drawSpritePartExt's clip (unit scale,
// no angle, white, the draw alpha), in its order. All or nothing, decided before any effect: CtrWaver_emitGuard's
// refusals, and an item Smart smoothing may average (CtrWaver_draw's own rule), go back to the typed region. Its storage
// is fixed and small (the grid's bound), in no frame's stack and never allocated.
static struct {
    WaverQuad quads[CTR_QUICK_SPAN_MAX];
    CtrStripPart parts[CTR_QUICK_SPAN_MAX];
} quickSpanStore TWOCAM_BSS;

static unsigned WAVER_CODE quickSpan(Renderer* renderer, const struct PreparedPart* p, const float* xs, unsigned groups,
                                     const float* ys, unsigned rows, float alpha) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    // reserveBatch checks six vertices per quad before choosing the indexed stride. If the largest possible span
    // would cross the ring's limit, let the typed region reserve each cell: it can fit more indexed quads, and only
    // waits, wraps or restarts when the next ordinary draw actually needs room. Seam quads already reserve separately.
    if (CtrWaver_emitGuard(renderer, renderer->vtable, p->tpag) != 0 ||
        r->vertexCount + 6u * groups * rows > r->vertexLimit)
        return CTR_QUICK_SPAN_NOTE(CTR_QUICK_SPAN_GUARD), 1;
    if (waverSmartCandidate(r, p->tpag, alpha)) return CTR_QUICK_SPAN_NOTE(CTR_QUICK_SPAN_SMART), 1;
    CtrStripPart* parts = quickSpanStore.parts;
    unsigned n = 0;
    for (unsigned g = 0; g < groups; ++g)
        for (unsigned j = 0; j < rows; ++j)
            parts[n++] = (CtrStripPart){ p->left, p->top, p->width, p->height, xs[g], ys[j], 1.0f, 1.0f };
    WaverSpan span = { .quads = quickSpanStore.quads };
    // Not a Smart candidate, so no row goes through the part entry.
    (void) waverEmit(renderer, p->tpag, parts, n, 0xFFFFFF, alpha, renderer->vtable, &span);
    CTR_QUICK_SPAN_NOTE(CTR_QUICK_SPAN_TAKE);
#ifndef CTRPORT_M0B_T1
    CtrQuick_spanCounts[CTR_QUICK_SPAN_CELLS] += n;
#endif
    return 0;
}
#endif

void WAVER_CODE CtrWaver_draw(Renderer* renderer, int32_t sprite, int32_t subimg, float left, float width, float scale,
                             uint32_t colour, float alpha, unsigned count, const CtrWaverRow* rows) {
    const int32_t tpagIndex = Renderer_resolveTPAGIndex(renderer->dataWin, sprite, subimg);
    if (tpagIndex < 0) return;
    if (waverStorage == nullptr) {
        waverStorage = malloc(sizeof(*waverStorage));
        if (waverStorage == nullptr) {
            CtrWaver_fallback(CTR_WAVER_MEMORY, renderer);
            for (unsigned k = 0; k < count; ++k) {
                const CtrWaverRow* row = &rows[k];
                Renderer_drawSpritePartExt(renderer, sprite, subimg, left, row->top, width, row->height,
                                           row->x, row->y, scale, scale, 0, 0, 0, colour, alpha);
            }
            return;
        }
    }
    const TexturePageItem* tpag = &renderer->dataWin->tpag.items[tpagIndex];
    CtrStripPart* parts = waverStorage->parts;
    unsigned n = 0;
    for (unsigned k = 0; k < count; ++k) {
        const CtrWaverRow* row = &rows[k];
        float l = left, t = row->top, w = width, h = row->height, x = row->x, y = row->y;
        if (tpag->targetX > l) {
            float off = tpag->targetX - l;
            x += off * scale;
            w -= off;
            l = 0;
        } else {
            l -= tpag->targetX;
        }
        if (tpag->targetY > t) {
            float off = tpag->targetY - t;
            y += off * scale;
            h -= off;
            t = 0;
        } else {
            t -= tpag->targetY;
        }
        if (w > tpag->sourceWidth - l) w = tpag->sourceWidth - l;
        if (h > tpag->sourceHeight - t) h = tpag->sourceHeight - t;
        if (w <= 0 || h <= 0) continue;
        parts[n++] = (CtrStripPart){ l, t, w, h, x, y, scale, scale };
    }
    if (n == 0) return;
    unsigned reason = CtrWaver_emitGuard(renderer, renderer->vtable, tpagIndex);
    if (reason == 0) {
        // Even coarse rows of these items use the full part route under Smart.
        if (!waverSmartCandidate((CtrRenderer*) renderer, tpagIndex, alpha)) {
            CtrWaver_emit(renderer, tpagIndex, parts, n, colour, alpha, renderer->vtable);
            return;
        }
        reason = CTR_WAVER_SMART_ROW;
    } else if (renderer->vtable->drawSpritePart != e5xDrawSpritePart &&
               renderer->vtable->drawSpritePart != waverBonePart) {
        reason = CtrM0b_waver(renderer, tpagIndex, parts, n, colour, alpha);
    }
    if (reason == 0) return;
    CtrWaver_fallback(reason, renderer);
    for (unsigned k = 0; k < n; ++k) {
        const CtrStripPart* q = &parts[k];
        renderer->vtable->drawSpritePart(renderer, tpagIndex, q->sx, q->sy, q->sw, q->sh, q->x, q->y, q->xs, q->ys,
                                         0, 0, 0, colour, alpha);
    }
}

#undef WAVER_CODE
