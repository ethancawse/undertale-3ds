// Native SAVE label receipts. Included at the text emitter so the stock drawTextImpl
// keeps its release slot, and timing builds keep their ordinary glyph path too.
static bool saveAppUnchanged(CtrRenderer* r) {
    const CtrSurface* app = getSurface(r, r->base.runner->applicationSurfaceId);
    return app != nullptr && !app->spilled && app->target != nullptr && app->target == saveInk.appTarget &&
           app->target->frameBuf.colorBuf == saveInk.appColor && app->shift == saveInk.appShift && app->version == saveInk.appVersion;
}

// A native SAVE label call (slot 1 SAVE, 2 RETURN, 3 the Result) has just drawn. It counts only at its native place in
// a stock 320 x 240 view, in the stock font, with its own visible ink: recorded ops for the popup, or the bound
// application surface's submitted draws for the game's own picture. first: the recorder's op count before it, or -1.
static __attribute__((noinline)) void saveNoteLabel(CtrRenderer* r, int slot, float x, float y, float xscale, float yscale,
                                                     float angle, ptrdiff_t first, bool drawn) {
    if (saveInk.bad) return;
    Runner* runner = r->base.runner;
    const Instance* actor = runner->vmContext->currentInstance;
    ptrdiff_t end = first >= 0 ? arrlen(r->dlg.rec.ops) : -1;
    bool recorded = end > first;
    int32_t font = r->base.drawFont;
    bool ja = font == 14;
    GMLCamera* view = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    if (view == nullptr || view->viewWidth != 320.0f || view->viewHeight != 240.0f || view->viewAngle != 0.0f ||
        runner->views[0].portX != 0 || runner->views[0].portY != 0 || runner->views[0].portWidth != 640 ||
        runner->views[0].portHeight != 480 || angle != 0.0f || xscale != 1.0f || yscale != 1.0f) {
        saveRefuse("UNEXPECTED a label outside the stock view");
        return;
    }
    float want = slot == 1 ? (ja ? 92.0f : 85.0f) : slot == 2 ? (ja ? 187.0f : 175.0f) : 85.0f;
    if ((font != 2 && !ja) || r->base.drawHalign != 0 || r->base.drawValign != 0 || x - view->viewX != want ||
        y - view->viewY != 120.0f) {
        saveRefuse("UNEXPECTED a label off its native place or font");
        return;
    }
    CtrSurface* app = recorded ? nullptr : getSurface(r, runner->applicationSurfaceId);
    if (!saveInk.complete || (recorded ? end - first != saveInk.glyphs || end >= REC_MAX_OPS || r->dlg.rec.recDropped
                                     : !drawn || app == nullptr || r->boundSurface != runner->applicationSurfaceId ||
                                       r->boundTarget == nullptr || r->boundTarget != app->target || app->spilled)) {
        saveRefuse("UNEXPECTED a label without its ink");
        return;
    }
    if ((slot == 2 ? saveInk.slots != 1 : saveInk.labels != 0) ||
        (saveInk.labels && (saveInk.renderer != r || saveInk.actor != actor || saveInk.recorded != recorded ||
                            saveInk.ja != ja || saveInk.viewX != view->viewX || saveInk.viewY != view->viewY))) {
        saveRefuse("UNEXPECTED labels out of their native order");
        return;
    }
    if (saveInk.labels == 0) {
        saveInk.renderer = r;
        saveInk.actor = actor;
        saveInk.object = actor->objectIndex;
        saveInk.owner = actor->instanceId;
        saveInk.recorded = recorded;
        saveInk.ja = ja;
        saveInk.viewX = view->viewX;
        saveInk.viewY = view->viewY;
    }
    if (recorded) {
        saveInk.label[saveInk.labels].first = (uint16_t) first;
        saveInk.label[saveInk.labels].end = (uint16_t) end;
    } else {
        saveInk.appTarget = app->target;
        saveInk.appColor = app->target->frameBuf.colorBuf;
        saveInk.appShift = app->shift;
        saveInk.appVersion = app->version;
    }
    saveInk.labels++;
    saveInk.slots |= (uint8_t) (1u << (slot - 1));
}
static void saveLose(void) {
    saveInk.base.key = 0;
    if (!saveInk.staged) return;
    saveInk.staged = false;
    CtrLift_forget();
}

void CtrSavePage_close(void) {
    saveInk.closed = true;
    saveInk.logged = nullptr;
    saveLose();
}

// The frame's labels make a whole page: the Choices' two, or the Result's one, and nothing refused or closed since.
static bool saveWhole(void) {
    if (saveInk.bad || saveInk.labels == 0) return false;
    if (saveInk.closed) saveRefuse("EXPECTED the prompt closed in its Draw");
    else if (saveInk.slots != 3 && saveInk.slots != 4) saveRefuse("UNEXPECTED an incomplete set of labels");
    return !saveInk.bad;
}

static uint32_t saveKey(bool other, int ox, int oy) {
    return SAVE_PAGE_KEY | (other ? SAVE_PAGE_OTHER : 0u) | (saveInk.ja ? SAVE_PAGE_JA : 0u) |
           (saveInk.slots == 4 ? SAVE_PAGE_RESULT : 0u) | SAVE_PAGE_PLACE(ox, oy);
}

// The game's own picture on the Bottom: present has just copied the whole application surface 1:1 onto the game's
// target, which is the Bottom's, and nothing drew on that surface after the labels.
static __attribute__((noinline)) void saveStageDirect(CtrRenderer* r) {
    if (saveInk.renderer != r || saveInk.recorded || !saveWhole()) return;
    Runner* runner = r->base.runner;
    C3D_RenderTarget* target = r->topTarget;
    if (!CtrScreens_onBottom || r->bottomYielded || target == nullptr || !target->linked || !target->used ||
        target->screen != GFX_BOTTOM || target->side != GFX_LEFT || target->frameBuf.colorBuf == nullptr ||
        target->frameBuf.height != BOTTOM_SCREEN_W || target->frameBuf.width != TOP_SCREEN_H) {
        saveRefuse("EXPECTED the game's picture not on the Bottom");
        return;
    }
    CtrSurface* app = getSurface(r, runner->applicationSurfaceId);
    CtrBottomView view;
    if (app == nullptr || app->width != 640 || app->height != 480 || r->presentScale != 0.5f ||
        !CtrLayout_bottomView(runner, &view) || view.roomPerPx != 1.0f || view.roomX0 != saveInk.viewX ||
        view.roomY0 != saveInk.viewY) {
        saveRefuse("UNEXPECTED the game's picture not 1:1 on the Bottom");
        return;
    }
    if (!saveAppUnchanged(r)) {
        saveRefuse("UNEXPECTED a later draw on the game's picture");
        return;
    }
    if (saveInk.copyTarget != target || saveInk.copyColor != target->frameBuf.colorBuf) {
        saveRefuse("UNEXPECTED the game's picture not drawn on the Bottom");
        return;
    }
    CtrLift_stage(target, target->frameBuf.colorBuf, saveInk.object, saveInk.owner, saveKey(false, 0, 0), saveInk.viewX,
                  saveInk.viewY);
    saveInk.staged = saveInk.replayed = true;
}

// The frame's end: a presented frame that staged no page drops the page (its Bottom no longer shows it, or no longer
// provably). An unshown frame changes no screen. A refusal is logged when it differs from the last one logged.
static __attribute__((noinline)) void saveEnd(CtrRenderer* r, bool presented) {
    if (presented && saveInk.replayed && r->stockFadeEnabled && r->stockFadeAlpha) {
        saveInk.replayed = false;
        saveRefuse("EXPECTED a fade over the page");
    }
    if (saveInk.labels != 0 && !saveInk.replayed && saveInk.why == nullptr)
        saveRefuse(saveInk.recorded ? "EXPECTED the popup not presented" : "EXPECTED the game's picture not presented");
    if (presented && !saveInk.replayed) saveLose();
    if (saveInk.why != nullptr && saveInk.why != saveInk.logged) {
        logInfo("SAVE page: not staged: %s\n", saveInk.why);
        saveInk.logged = saveInk.why;
    }
}

// Every tile of a glyph op's source span is resident: emitPageTiles drew all of it, not some of its tiles. Same
// half-open tile span as emitPageTiles (source endpoints are glyph pixels).
static bool glyphResident(const CtrPage* page, float sx0, float sy0, float sx1, float sy1) {
    if (!(sx0 >= 0 && sx0 < sx1 && sx1 <= page->width && sy0 >= 0 && sy0 < sy1 && sy1 <= page->height) ||
        page->tiles == nullptr || page->tileW <= 0 || page->tileH <= 0) return false;
    int x0 = (int) (sx0 / page->tileW), x1 = (int) ((sx1 - 0.001f) / page->tileW);
    int y0 = (int) (sy0 / page->tileH), y1 = (int) ((sy1 - 0.001f) / page->tileH);
    if (x1 >= page->tilesX || y1 >= page->tilesY) return false;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
        if (!page->tiles[y * page->tilesX + x].valid) return false;
    return true;
}

static bool saveInkFits(const float x[4], const float y[4], float left, float top, float right, float bottom) {
    if (!(x[0] < x[2] && y[0] < y[2])) return false;
    for (unsigned k = 0; 4 > k; k++)
        if (!(left <= x[k] && x[k] <= right && top <= y[k] && y[k] <= bottom)) return false;
    return true;
}

// drawTextImpl calls this for each non-space glyph actually emitted, after line snap. Recording and real drawing are
// mutually exclusive here. The latter must use the stock, unplaced game projection and keep every piece of the glyph.
static __attribute__((noinline)) bool saveGlyphDrawn(CtrRenderer* r, CtrPage* page, const float src[4], const float x[4], const float y[4],
                                                     ptrdiff_t before, uint32_t used) {
    if (before >= 0 && arrlen(r->dlg.rec.ops) != before) {
        if (arrlen(r->dlg.rec.ops) != before + 1 || r->vertexUsed != used) return false;
        const CtrRecOp* op = &r->dlg.rec.ops[before];
        return op->pageId >= 0 && recOpUpright(op) && op->sx0 == src[0] && op->sy0 == src[1] &&
               op->sx1 == src[2] && op->sy1 == src[3] &&
               saveInkFits(op->x, op->y, 0, 0, 640, 480);
    }
    if (r->vertexUsed == used || r->boundTarget == nullptr || !r->gameProjection || r->hostPass || r->stereoActive ||
        r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.emitting || r->opAlphaCut ||
        !r->blendEnable || r->blendMode != bm_normal || r->blendOverridden || r->depth.active ||
        !glyphResident(page, src[0], src[1], src[2], src[3])) return false;
#ifdef CTRPORT_DRAWPATH
    if (CTR_TILE_CULL(r) || CTR_TILE_INSIDE) return false;
#endif
    const CtrSurface* app = getSurface(r, r->base.runner->applicationSurfaceId);
    if (app == nullptr || app->shift > 1 || app->target != r->boundTarget || r->boundSurface != r->base.runner->applicationSurfaceId)
        return false;
    int shift = app->shift, round = (1 << shift) - 1;
    float sx[4], sy[4];
    for (unsigned k = 0; 4 > k; k++) {
        worldToPixel(r, x[k], y[k], &sx[k], &sy[k]);
        if (shift) { // applyEyeViewport halves the app; nativeOffset adds half a texel after the logical projection.
            sx[k] = sx[k] * 0.5f + 0.5f;
            sy[k] = sy[k] * 0.5f + 0.5f;
        }
    }
    const CtrRect* vp = &r->viewport;
    int vx = vp->x >> shift, vy = vp->y >> shift;
    if (!saveInkFits(sx, sy, 0, 0, 640 >> shift, 480 >> shift) ||
        !saveInkFits(sx, sy, vx, vy, vx + ((vp->w + round) >> shift), vy + ((vp->h + round) >> shift))) return false;
    const CtrRect* sc = &r->scissor;
    return !r->scissorEnabled || saveInkFits(sx, sy, sc->x >> shift, sc->y >> shift,
                                             (sc->x + sc->w + round) >> shift, (sc->y + sc->h + round) >> shift);
}

// An emitted glyph can still disappear at the Bottom's clip edge or have no visible colour.
static bool saveGlyphComplete(const CtrPage* page, const CtrRecOp* op, const float x[4], const float y[4], float ox, float oy) {
    if (op->pageId < 0 || !recOpUpright(op) ||
        !(fabsf(x[2] - x[0] - (op->sx1 - op->sx0)) < 0.01f && fabsf(y[2] - y[0] - (op->sy1 - op->sy0)) < 0.01f) ||
        !saveInkFits(x, y, maxF(0, ox), maxF(0, oy), minF(BOTTOM_SCREEN_W, ox + 320), minF(TOP_SCREEN_H, oy + 240))) return false;
    for (unsigned k = 0; 4 > k; k++)
        if (!op->c[k].a || !(op->c[k].r | op->c[k].g | op->c[k].b)) return false;
    return glyphResident(page, op->sx0, op->sy0, op->sx1, op->sy1);
}

static bool saveBaseFits(const CtrRenderer* r, const C3D_RenderTarget* target, uint32_t shown) {
    return saveInk.base.key != 0 && saveInk.base.runner == r->base.runner && saveInk.base.actor == saveInk.actor &&
           saveInk.base.owner == saveInk.owner && saveInk.base.target == target && saveInk.base.color == target->frameBuf.colorBuf &&
           saveInk.base.format == target->frameBuf.colorFmt && saveInk.base.shownFrames == shown &&
           memcmp(saveInk.base.label, saveInk.label, sizeof(saveInk.label[0]) * saveInk.labels) == 0;
}

// Old's box cache asks before hiding an otherwise reusable prefix. No partial SAVE label set can lend its pixels.
// A lost receipt or changed native owner is a real clear and repaint, even when the ordinary box bytes still match.
// A complete elevator list on the Bottom's 1:1 popup route also needs a fresh replay. A hidden op would revoke its
// map in presentDialogue. Leave the cache alone when the route cannot stage or a stock fade will revoke the map.
bool CtrSavePage_keepBox(const struct Renderer* renderer, uint32_t prefix, int32_t appW, int32_t appH) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    if (liftInk.actor != nullptr && liftInk.renderer == r && !liftInk.bad && liftInk.written == liftInk.wanted &&
        !CtrScreens_onBottom && appW == 640 && appH == 480 && !(r->stockFadeEnabled && r->stockFadeAlpha)) {
        const C3D_RenderTarget* target = r->bottomTarget;
        if (target != r->topTarget && target->linked && target->screen == GFX_BOTTOM && target->side == GFX_LEFT &&
            target->frameBuf.colorBuf != nullptr && target->frameBuf.height == BOTTOM_SCREEN_W &&
            target->frameBuf.width == TOP_SCREEN_H) return false;
    }
    if (saveInk.renderer != r || !saveInk.recorded || !saveInk.labels) return true;
    unsigned last = saveInk.labels - 1;
    return !saveInk.closed && !saveInk.bad && (saveInk.slots == 3 || saveInk.slots == 4) &&
           prefix >= saveInk.label[last].end && saveBaseFits(r, r->bottomTarget, r->dlg.shownFrames);
}

// Count only glyphs actually drawn. The native label always comes through ctrDrawText
// (a single packed colour); a clipped, skipped or failed glyph leaves the count short.
static __attribute__((noipa, section(".text.late.utpolish.line"))) void saveTextEmit(CtrRenderer* r, CtrPage* page,
        float sx0, float sy0, float sx1, float sy1, const float* x, const float* y, const CtrColor* c) {
    if (!saveInk.noting) {
        emitPageRegion(r, page, sx0, sy0, sx1, sy1, x, y, c);
        return;
    }
    uint32_t used = r->vertexUsed;
    ptrdiff_t before = r->dlg.armed ? arrlen(r->dlg.rec.ops) : -1;
    emitPageRegion(r, page, sx0, sy0, sx1, sy1, x, y, c);
    const float src[4] = { sx0, sy0, sx1, sy1 };
    if (c->a && (c->r | c->g | c->b) && saveInk.glyphs < REC_MAX_OPS && saveGlyphDrawn(r, page, src, x, y, before, used))
        saveInk.glyphs++;
}

// drawTextImpl emits at most once per non-space character. Count the expected
// glyphs only on a SAVE label, not inside every string's hot loop.
static __attribute__((noinline)) bool saveLabelComplete(Renderer* renderer, const char* text) {
    if (!saveInk.glyphs || saveInk.glyphs >= REC_MAX_OPS || renderer->dataWin->font.fonts[renderer->drawFont].isSpriteFont)
        return false;
    int32_t len = (int32_t) strlen(text);
    if (TextUtils_countLines(text, len) != 1) return false;
    unsigned expected = 0;
    for (int32_t pos = 0; pos < len; ) {
        if (TextUtils_decodeUtf8(text, len, &pos) != ' ') expected++;
    }
    return expected == saveInk.glyphs;
}
