// A dedicated shop Draw runs once, in its usual PC coordinates. The mixed
// Draw events select the art or UI target at their generated call sites.
#include "ctr_shopcentre_place.h"
#include "ctr_battletouch.h"
#include "z_composeevent.h"

#define SHOP_FN __attribute__((noinline, noipa, optimize("Os"), section(".text_shopcentre")))
#define SHOP_RO __attribute__((section(".rodata_shopcentre")))
#define SHOP_BSS __attribute__((section(".bss_shopcentre,\"aw\",%nobits @")))

#define SHOP_STRING(name, value) static const char name[] SHOP_RO = value
SHOP_STRING(shopRoomPrefix, "room_shop");
SHOP_STRING(shopWriterName, "gml_Object_obj_base_writer_Draw_0");
SHOP_STRING(shopLanguageName, "language");
SHOP_STRING(shopJapanese, "ja");
SHOP_STRING(shopBlackSprite, "spr_pixblk");
SHOP_STRING(shopNoName, "<none>");
SHOP_STRING(shopUnnamed, "<unnamed>");
SHOP_STRING(shopExpected, "EXPECTED");
SHOP_STRING(shopUnexpected, "UNEXPECTED");
SHOP_STRING(shopLogEnd, "shopcentre: %s room %d frames from %d: %s ended after %u frames\n");
SHOP_STRING(shopLogStart, "shopcentre: %s room %d frame %d: %s\n");
SHOP_STRING(shopLogSite, "shopcentre: UNEXPECTED room %d frame %d: unclassified draw event %s (%d:%u), object %s\n");
SHOP_STRING(shopBadRecord, "admission: S3 record refused");
SHOP_STRING(shopBadBinding, "admission: shop code or language refused");
SHOP_STRING(shopBadView, "admission: native room view refused");
SHOP_STRING(shopBadPair, "prepare: held pair refused");
SHOP_STRING(shopBadLoan, "prepare: native layer or screen loan refused");
SHOP_STRING(shopBadMode, "prepare: renderer mode refused");
SHOP_STRING(shopBadTarget, "begin: native target changed");
SHOP_STRING(shopBadDraw, "draw: a shop site or UI surface was refused");
SHOP_STRING(shopBadOwner, "end: another owner or transition suppressed presentation");
SHOP_STRING(shopBadCamera, "end: camera presentation refused");
SHOP_STRING(shopBadRoom, "end: room changed before presentation");
SHOP_STRING(shopEnteredLate, "begin: shop entered after target preparation");
SHOP_STRING(shopNotArmed, "begin: Split was not armed");
SHOP_STRING(shopEntrySuppressed, "game presentation suppressed at entry");
SHOP_STRING(shopNoFrame, "admission heap or frame preparation unavailable");
SHOP_STRING(shopLogNoFrame, "shopcentre: %s room %d frame %d: %s, 1 frame\n");
SHOP_STRING(shopEventFile, __FILE__);
SHOP_STRING(shopEventAllocError, "FATAL: calloc(%zu, %zu) failed at %s:%d\n");

typedef struct { uint16_t code, at; uint8_t kind; } ShopDrawSite;
#include SHOPCENTRE_SITES_FILE

#ifdef CTRPORT_SHOPCENTRE_TRACE
typedef struct {
    int32_t code;
    uint32_t at;
    enum ShopDraw kind;
    bool bottom;
    float x0, y0, x1, y1;
} ShopPiece;
#endif

typedef struct {
    Renderer* renderer;
    RendererVtable* inner;
    RendererVtable table;
    const DataWin* data;
    ComposeEventReader event;
    int32_t language, room, shownRoom;
    int32_t fallbackRoom, fallbackFrame;
    uint32_t fallbackCount;
    const char* fallback;
    const char* refusal;
    bool expected, requested, ownsLayer, routed, split, drew, badSite, japanese;
    bool unknown, unknownLogged;
    unsigned drawn;
    int shownPage, shownDy;
    const void* shownArt;
    int32_t artFrame; Renderer* asker; // the renderer whose begin asked for this frame (shoptaken, below)
#ifdef CTRPORT_SHOPCENTRE_TRACE
    CtrShopSelection settings;
    int32_t touch;
    ShopPiece piece;
    ShopPiece* pieceLog;
#endif
} ShopFrame;

static ShopFrame* shopState SHOP_BSS;
static inline ShopFrame* shopFrame(void) { return shopState; }
#ifdef CTRPORT_SHOPCENTRE_TRACE
enum { SHOP_TRACE_ON = 1, SHOP_TRACE_GIVEN = 2 };
static uint8_t shopTrace SHOP_BSS;
static inline bool shopTracing(void) { return (shopTrace & SHOP_TRACE_ON) != 0; }
#endif

SHOP_FN bool CtrShopCentre_room(const Runner* runner) {
    if (runner == nullptr || runner->currentRoom == nullptr || runner->currentRoom->name == nullptr) return false;
    const char* name = runner->currentRoom->name;
    return strncmp(name, shopRoomPrefix, sizeof(shopRoomPrefix) - 1) == 0 &&
           name[9] >= '1' && name[9] <= '5' && name[10] == '\0';
}

#ifdef CTRPORT_SHOPCENTRE_TRACE
SHOP_FN bool CtrShopCentre_traceSetting(const char* line, bool given) {
    int value;
    char extra;
    if (sscanf(line, " shopcentre_trace = %d %c", &value, &extra) != 1 || (value != 0 && value != 1)) return false;
    if (given || !(shopTrace & SHOP_TRACE_GIVEN))
        shopTrace = (value ? SHOP_TRACE_ON : 0) | (given ? SHOP_TRACE_GIVEN : 0);
    return true;
}

static SHOP_FN void shopReportSettings(ShopFrame* f, const Runner* runner, CtrShopSelection selection) {
    int32_t touch = CtrBattletouch_modeNow();
    if (f->room == runner->currentRoomIndex && f->settings.layout == selection.layout &&
        f->settings.gameBottom == selection.gameBottom && f->settings.textOther == selection.textOther &&
        f->touch == touch) return;
    f->settings = selection;
    f->touch = touch;
    logInfo("[shopsettings] %s %d battle_layout=%d game_screen=%d text_place=%d dialogue_bottom=%d battle_touch=%d\n",
            runner->currentRoom->name, (int) runner->frameCount, (int) selection.layout, selection.gameBottom,
            selection.textOther, selection.gameBottom != selection.textOther, (int) touch);
}
#endif

static SHOP_FN void shopFallback(ShopFrame* f, const Runner* runner, const char* reason, bool expected) {
    if (runner != nullptr && f->fallback == reason && f->fallbackRoom == runner->currentRoomIndex && f->expected == expected) {
        if (reason != nullptr) f->fallbackCount++;
        return;
    }
    if (f->fallback != nullptr) {
        logInfo(shopLogEnd, f->expected ? shopExpected : shopUnexpected, (int) f->fallbackRoom, (int) f->fallbackFrame,
                f->fallback, (unsigned) f->fallbackCount);
    }
    f->fallback = reason;
    f->expected = expected;
    f->fallbackCount = reason != nullptr;
    if (reason != nullptr && runner != nullptr) {
        f->fallbackRoom = runner->currentRoomIndex;
        f->fallbackFrame = runner->frameCount;
        logInfo(shopLogStart, expected ? shopExpected : shopUnexpected,
                (int) f->fallbackRoom, (int) f->fallbackFrame, reason);
    }
}

// Keep inline copies of these helpers inside this unit, not in renderer's
// ordinary function sections. Other renderer users keep their own copies.
static SHOP_FN __attribute__((flatten)) void shopOpenEvent(ComposeEventReader* reader, const DataWin* data) {
    if (reader->events != nullptr) return;
    reader->codes = data->code.count;
    size_t bytes = (size_t) reader->codes / 8u + 1u;
    reader->events = calloc(bytes, 1);
    if (reader->events == nullptr) {
        logError(shopEventAllocError, bytes, (size_t) 1, shopEventFile, __LINE__);
        abort();
    }
    ComposeEvent_index(reader, data);
}

static SHOP_FN __attribute__((flatten)) bool shopReadEvent(ComposeEventReader* reader, const VMContext* vm,
                                                         ComposeEventSite* site) {
    return ComposeEvent_site(reader, vm, site);
}

static SHOP_FN __attribute__((flatten)) const RValue* shopFindSlot(IntRValueHashMap* vars, int32_t key) {
    return IntRValueHashMap_findSlot(vars, key);
}

static SHOP_FN bool shopBind(ShopFrame* f, const Runner* runner) {
    const DataWin* data = runner->dataWin;
    if (f->data == data) return f->language >= 0;
    ComposeEvent_close(&f->event);
    f->data = data;
    f->language = -1;
    if (data == nullptr || SHOP_WRITER_CODE >= data->code.count) return false;
    const char* writer = data->code.entries[SHOP_WRITER_CODE].name;
    if (writer == nullptr || strcmp(writer, shopWriterName) != 0) return false;
    shopOpenEvent(&f->event, data);
    for (uint32_t i = 0; i < data->vari.variableCount; ++i) {
        const Variable* v = &data->vari.variables[i];
        if (v->instanceType != INSTANCE_GLOBAL || v->name == nullptr || strcmp(v->name, shopLanguageName) != 0) continue;
        if (v->varID < 0 || (f->language >= 0 && v->varID != f->language)) {
            f->language = -1;
            break;
        }
        f->language = v->varID;
    }
    return f->language >= 0;
}

static SHOP_FN enum ShopDraw shopSite(ShopFrame* f, const VMContext* vm, ComposeEventSite* site, bool cover) {
    if (cover) return SHOP_DRAW_FADE;
    if (vm == nullptr || !shopReadEvent(&f->event, vm, site)) return SHOP_DRAW_ART;
    if (site->code == SHOP_WRITER_CODE) return SHOP_DRAW_DIALOGUE;

    uint32_t lo = 0, hi = sizeof(shopDrawSites) / sizeof(shopDrawSites[0]);
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const ShopDrawSite* row = &shopDrawSites[mid];
        if (row->code < site->code || (row->code == site->code && row->at < site->at)) lo = mid + 1;
        else hi = mid;
    }
    if (lo < sizeof(shopDrawSites) / sizeof(shopDrawSites[0]) && shopDrawSites[lo].code == site->code) {
        if (!VM_aotIsFront(vm, site->code) && ComposeEvent_siteIsCall(site) && shopDrawSites[lo].at == site->at)
            return shopDrawSites[lo].kind;
        return SHOP_DRAW_UNKNOWN;
    }
    for (unsigned i = 0; i < sizeof(shopArtEvents) / sizeof(shopArtEvents[0]); ++i)
        if (shopArtEvents[i] == site->code) return SHOP_DRAW_ART;
    return SHOP_DRAW_UNKNOWN;
}

static SHOP_FN const char* shopObject(const Runner* runner) {
    const VMContext* vm = runner->vmContext;
    const Instance* inst = vm != nullptr ? vm->currentInstance : nullptr;
    if (inst == nullptr || (uint32_t) inst->objectIndex >= runner->dataWin->objt.count) return shopNoName;
    const char* name = runner->dataWin->objt.objects[inst->objectIndex].name;
    return name != nullptr ? name : shopUnnamed;
}

static SHOP_FN void shopUnknown(ShopFrame* f, const Runner* runner, const ComposeEventSite* site) {
    f->unknown = true;
    if (f->unknownLogged) return;
    f->unknownLogged = true;
    const char* event = (uint32_t) site->code < f->data->code.count ? f->data->code.entries[site->code].name : nullptr;
    logInfo(shopLogSite,
            (int) runner->currentRoomIndex, (int) runner->frameCount, event != nullptr ? event : shopNoName,
            (int) site->code, (unsigned) site->at, shopObject(runner));
}

static SHOP_FN enum ShopDraw shopStartPiece(ShopFrame* f, Renderer* renderer, bool cover) {
    Runner* runner = renderer->runner;
    ComposeEventSite site = {.code = -1};
    bool app = CtrRenderer_bsAppBound(renderer);
    enum ShopDraw kind = shopSite(f, runner->vmContext, &site, app && cover);
    bool ui = kind >= SHOP_DRAW_WINDOW && kind <= SHOP_DRAW_DIALOGUE;
    if (f->split && !f->drew) CtrRenderer_bsClearLayer(renderer);
    f->drew = true;
    if (kind == SHOP_DRAW_UNKNOWN) shopUnknown(f, runner, &site);
    f->badSite |= ui && !app;
    if (kind != SHOP_DRAW_UNKNOWN) f->drawn |= 1u << kind;
    if (f->split && app && f->routed != ui) {
        CtrRenderer_bsLayer(renderer, ui);
        f->routed = ui;
    }
#ifdef CTRPORT_SHOPCENTRE_TRACE
    f->piece = (ShopPiece) {.kind = SHOP_DRAW_ART};
    if (shopTracing() && ui) {
        f->piece = (ShopPiece) {site.code, site.at, kind, f->split, INFINITY, INFINITY, -INFINITY, -INFINITY};
    }
#endif
    return kind;
}

#ifdef CTRPORT_SHOPCENTRE_TRACE
static SHOP_FN void shopBoundsQuad(CtrRenderer* r, const float* px, const float* py) {
    ShopFrame* f = shopFrame();
    if (f == nullptr || f->renderer != &r->base || f->piece.kind == SHOP_DRAW_ART) return;
    ShopPiece* piece = &f->piece;
    piece->bottom &= bsGpu != nullptr && r->boundTarget == bsGpu->target;
    for (unsigned i = 0; i < 4; i++) {
        piece->x0 = minF(piece->x0, px[i]);
        piece->y0 = minF(piece->y0, py[i]);
        piece->x1 = maxF(piece->x1, px[i]);
        piece->y1 = maxF(piece->y1, py[i]);
    }
}

static SHOP_FN void shopEndPiece(ShopFrame* f) {
    ShopPiece* p = &f->piece;
    if (p->kind == SHOP_DRAW_ART) return;
    // Source extent visible through the original PC view.
    p->x0 = maxF(0.0f, p->x0);
    p->y0 = maxF(0.0f, p->y0);
    p->x1 = minF(320.0f, p->x1);
    p->y1 = minF(240.0f, p->y1);
    if (p->x1 > p->x0 && p->y1 > p->y0) arrput(f->pieceLog, *p);
    p->kind = SHOP_DRAW_ART;
}
#else
static inline void shopEndPiece(ShopFrame* f) { (void) f; }
#endif

// A plain, full-view black fill in front of the writer covers both cameras.
// Each camera's black LCD padding has the same value with or without the fill.
static SHOP_FN bool shopFadeSprite(const Runner* runner, int32_t t, float x, float y, float ox, float oy,
                                   float sx, float sy, float angle) {
    if (runner->drawDepth >= -500 || angle != 0 || sx <= 0 || sy <= 0) return false;
    const DataWin* data = runner->dataWin;
    const Instance* inst = runner->vmContext != nullptr ? runner->vmContext->currentInstance : nullptr;
    if (inst == nullptr || (uint32_t) inst->spriteIndex >= data->sprt.count || (uint32_t) t >= data->tpag.count)
        return false;
    const Sprite* sprite = &data->sprt.sprites[inst->spriteIndex];
    if (sprite->name == nullptr || strcmp(sprite->name, shopBlackSprite) != 0 || sprite->textureCount != 1 ||
        sprite->tpagIndices[0] != t) return false;
    const TexturePageItem* item = &data->tpag.items[t];
    float x0 = x + ((float) item->targetX - ox) * sx;
    float y0 = y + ((float) item->targetY - oy) * sy;
    return CtrShopCentre_fullCover(x0, y0, x0 + item->targetWidth * sx, y0 + item->targetHeight * sy);
}

static SHOP_FN void shop_drawSprite(Renderer* renderer, int32_t t, float x, float y, float ox, float oy,
                                   float sx, float sy, float a, uint32_t c, float al) {
    ShopFrame* f = shopFrame();
    bool cover = shopFadeSprite(renderer->runner, t, x, y, ox, oy, sx, sy, a);
    enum ShopDraw kind = shopStartPiece(f, renderer, cover);
    f->inner->drawSprite(renderer, t, x, y, ox, oy, sx, sy, a, c, al);
    if (kind == SHOP_DRAW_FADE) {
        if (f->split) {
            CtrRenderer_bsLayer(renderer, 1);
            f->inner->drawSprite(renderer, t, x, y, ox, oy, sx, sy, a, c, al);
            CtrRenderer_bsLayer(renderer, 0);
        }
#ifdef CTRPORT_SHOPCENTRE_TRACE
        if (shopTracing())
            logInfo("[shopfade] %d %s %.6f\n", (int) renderer->runner->frameCount,
                    shopObject(renderer->runner), (double) al);
#endif
    }
    shopEndPiece(f);
}

#define SHOP_DRAW_WRAP(name, params, args) \
    static SHOP_FN void shop_##name params { \
        ShopFrame* f = shopFrame(); \
        shopStartPiece(f, renderer, false); \
        f->inner->name args; \
        shopEndPiece(f); \
    }
SHOP_DRAW_WRAP(drawSpritePart,
    (Renderer* renderer, int32_t t, float u, float v, float w, float h, float x, float y, float sx, float sy, float a,
     float px, float py, uint32_t c, float al), (renderer, t, u, v, w, h, x, y, sx, sy, a, px, py, c, al))
SHOP_DRAW_WRAP(drawRectangle, (Renderer* renderer, float x0, float y0, float x1, float y1, uint32_t c, float al, bool o),
    (renderer, x0, y0, x1, y1, c, al, o))
SHOP_DRAW_WRAP(drawText, (Renderer* renderer, const char* t, float x, float y, float sx, float sy, float a, float sep),
    (renderer, t, x, y, sx, sy, a, sep))
SHOP_DRAW_WRAP(drawTextColor,
    (Renderer* renderer, const char* t, float x, float y, float sx, float sy, float a, int32_t c1, int32_t c2,
     int32_t c3, int32_t c4, float al, float sep), (renderer, t, x, y, sx, sy, a, c1, c2, c3, c4, al, sep))
SHOP_DRAW_WRAP(drawTextUI,
    (Renderer* renderer, const char* t, float x, float y, float sx, float sy, float a, int32_t c1, int32_t c2,
     int32_t c3, int32_t c4, float al, float sep), (renderer, t, x, y, sx, sy, a, c1, c2, c3, c4, al, sep))
#undef SHOP_DRAW_WRAP

static SHOP_FN void shopInstall(ShopFrame* f, Renderer* renderer) {
    f->renderer = renderer;
    f->inner = renderer->vtable;
    f->table = *f->inner;
    f->table.drawSprite = shop_drawSprite;
    f->table.drawSpritePart = shop_drawSpritePart;
    f->table.drawRectangle = shop_drawRectangle;
    f->table.drawText = shop_drawText;
    f->table.drawTextColor = shop_drawTextColor;
    if (f->inner->drawTextUI != nullptr) f->table.drawTextUI = shop_drawTextUI;
    renderer->vtable = &f->table;
}

static SHOP_FN bool shopFixedView(Runner* runner) {
    if (!runner->viewsEnabled || !runner->views[0].enabled || runner->widescreenExtraWidth != 0 ||
        runner->freeCamPanX != 0 || runner->freeCamPanY != 0 || (runner->freeCamZoom > 0 && runner->freeCamZoom != 1))
        return false;
    GMLCamera* view = Runner_getCameraForView(runner, 0);
    return view != nullptr && view->viewX == 0 && view->viewY == 0 && view->viewWidth == 320 &&
           view->viewHeight == 240 && view->viewAngle == 0;
}

SHOP_FN bool CtrShopCentre_touchView(Runner* runner, CtrBottomView* out, int* page) {
    ShopFrame* f = shopFrame();
    if (f == nullptr || f->renderer != runner->renderer || f->data != runner->dataWin ||
        f->shownRoom != runner->currentRoomIndex || ((CtrRenderer*) f->renderer)->bottomYielded ||
        !CtrShopmove_centreOnTop()) return false;
    *out = (CtrBottomView) {0.0f, (float) -f->shownDy, 1.0f};
    *page = f->shownPage;
    return true;
}

static SHOP_FN bool shopLanguage(ShopFrame* f, const Runner* runner) {
    const VMContext* vm = runner->vmContext;
    if (vm == nullptr || vm->globalScopeInstance == nullptr) return false;
    const RValue* v = shopFindSlot(&vm->globalScopeInstance->selfVars, f->language);
    if (v == nullptr || v->type != RVALUE_STRING || v->string == nullptr) return false;
    f->japanese = strcmp(v->string, shopJapanese) == 0;
    return true;
}

static SHOP_FN void shopBlit(CtrRenderer* r, C3D_RenderTarget* target, C3D_Tex* tex, const CtrShopCamera* camera) {
    const CtrShopRect* b = &camera->source;
    C3D_RenderTargetClear(target, C3D_CLEAR_ALL, 0x000000FF, 0);
    bindTarget(r, target, -1);
    float dst[4] = {b->x0 + camera->dx, b->y0 + camera->dy, b->x1 - b->x0, b->y1 - b->y0};
    blitApp(r, tex, b->x0, b->y0, dst[2], dst[3], 0.0f, 0.0f, dst, false);
}

static SHOP_FN bool shopPresent(CtrRenderer* r, const CtrShopPlacement* place, const void* heldArt) {
    CtrSurface* s = bsApp(r);
    const bool topOnly = heldArt != nullptr;
    if (!r->inFrame || r->skipPresent || r->skip.active || r->bottomYielded != topOnly ||
        CtrScreens_onBottom || r->topW != TOP_SCREEN_W || s == nullptr || bsGpu == nullptr ||
        s->tex.data != bsGpu->appData || s->target != bsGpu->appTarget ||
        (topOnly && s->tex.data != heldArt)) return false;
    // Options can give back Bottom after beginFrame. The held pair already
    // exists, so this only relinks its Bottom target for the resumed Draw.
    if (!topOnly && r->bottomTarget == nullptr) {
        C3D_RenderTarget* bottom = CtrLayout_lendBottom(TOP_SCREEN_H, BOTTOM_SCREEN_W, GPU_RB_RGBA8, -1);
        if (bottom == nullptr) return false;
        C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, BOTTOM_TRANSFER_FLAGS);
        r->bottomTarget = bsGpu->ownBottom = bottom;
    }
    flushBatch(r);
    C3D_Tex* tex = surfaceTexture(r, r->base.runner->applicationSurfaceId);
    if (tex == nullptr) return false;
    shopBlit(r, r->topTarget, tex, &place->top);
    if (r->stereoActive && r->topRightTarget != nullptr) shopBlit(r, r->topRightTarget, tex, &place->top);
    if (!topOnly) shopBlit(r, r->bottomTarget, &bsGpu->tex, &place->bottom);
    r->presentScale = 0.5f;
    r->nativeFrames++;
    r->skipPresent = true;
    return true;
}

#ifdef CTRPORT_SHOPCENTRE_TRACE
static SHOP_FN void shopReportBounds(ShopFrame* f, const Runner* runner, bool presented, const CtrShopCamera* bottom) {
    if (!shopTracing() || !f->drew) return;
    static const char* const names[] SHOP_RO = {
        "art", "window", "main", "buy", "buy-confirm", "buy-info", "sell", "sell-confirm", "talk", "status", "dialogue"
    };
    const int32_t frame = runner->frameCount;
    logInfo("[shopframe] %s %d %s %d %d %u\n", runner->currentRoom->name, (int) frame,
            presented ? "split" : "original", f->japanese, presented ? bottom->dy : 0, (unsigned) arrlenu(f->pieceLog));
    for (size_t i = 0; i < arrlenu(f->pieceLog); i++) {
        const ShopPiece* p = &f->pieceLog[i];
        logInfo("[shoppiece] %d %d:%u %s %s %.4f %.4f %.4f %.4f %d\n", (int) frame, (int) p->code,
                (unsigned) p->at, names[p->kind], p->bottom ? "bottom" : "top",
                (double) p->x0, (double) p->y0, (double) p->x1, (double) p->y1,
                p->bottom ? bottom->source.y0 : 0);
    }
}
#endif

void CtrShopCentre_begin(Renderer* renderer), CtrShopCentre_beginAsked(Renderer*), CtrShopCentre_beginNot(Renderer*);
void CtrShopCentre_end(Renderer* renderer), CtrShopCentre_endTaken(Renderer* renderer);
extern const struct { uint8_t cfg[3]; bool menuIsOpen; } shopOptions __asm__("CtrArgui_state");

SHOP_FN void CtrShopCentre_begin(Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    Runner* runner = renderer->runner;
    const bool inShop = CtrShopCentre_room(runner);
    ShopFrame* f = shopFrame();
#ifdef CTRPORT_SHOPCENTRE_TRACE
    CtrShopSelection selection;
    const bool trace = inShop && shopTracing();
    const bool want = inShop && CtrLayout_shopCentreSelected(&r->display, trace ? &selection : nullptr);
#else
    const bool trace = false;
    const bool want = inShop && CtrLayout_shopCentreSelected(&r->display, nullptr);
#endif
    if (!want && !trace && (f == nullptr || f->room == -1)) {
        CtrShopCentre_beginNot(renderer);
        return;
    }
    // A centred frame and the completed-frame stock crop never share the
    // layer. End the stock loan before arming a centred frame.
    if ((ctrShopsplitState & SS_OWNED) != 0) {
        CtrRenderer_bsLeave8(renderer, false);
        ctrShopsplitState = 0;
    }
    if ((want || trace) && f == nullptr) {
        f = calloc(1, sizeof(*f));
        shopState = f;
        if (f != nullptr) f->room = f->shownRoom = -1;
    }
    if (f != nullptr && (!want || f->renderer != renderer || f->data != runner->dataWin ||
                         f->room != runner->currentRoomIndex)) f->shownArt = nullptr;
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (f != nullptr && trace) shopReportSettings(f, runner, selection);
#endif
    bool eligible = false;
    bool bound = f != nullptr && (want || trace) && shopBind(f, runner) && shopLanguage(f, runner);
    const char* refusal = nullptr;
    if (want && f != nullptr) {
        if (!CtrShopCentre_record(runner)) refusal = shopBadRecord;
        else if (!bound) refusal = shopBadBinding;
        else if (!shopFixedView(runner)) refusal = shopBadView;
        else eligible = true;
    }
    if (!CtrShopmove_centre(renderer, eligible) && eligible) {
        refusal = shopBadPair;
        eligible = false;
    }
    bool prepared = false;
    if (eligible) {
        CtrRenderer_bsSetUp18(renderer);
        if (CtrRenderer_bsAllowed(renderer)) {
            f->ownsLayer = true;
            prepared = CtrRenderer_bsPrepare(renderer, true) > 0;
            if (!prepared) refusal = shopBadLoan;
        } else refusal = shopBadMode;
    }
    if (!eligible && f != nullptr && f->ownsLayer) {
        CtrRenderer_bsLeave8(renderer, false);
        f->ownsLayer = false;
    }
    if (!want && !trace) {
        shopFallback(f, runner, nullptr, false);
        f->room = f->shownRoom = -1;
        f->unknownLogged = false;
        CtrShopCentre_beginNot(renderer);
        return;
    }
    CtrShopCentre_beginAsked(renderer);
    if (f == nullptr) return;
    if (want && prepared && !r->skip.active) {
        CtrSurface* app = bsApp(r);
        if (!CtrScreens_onBottom && app != nullptr && app->width == 640 && app->height == 480 &&
            CtrRenderer_bsBegun13(renderer)) {
            f->split = true;
            ctrShopsplitState |= CTR_SHOPSPLIT_CENTRE_ARMED;
            // The shop presents the complete writer on its own UI target.
            r->dlg.armed = false;
        } else refusal = shopBadTarget;
    }
    f->requested = want;
    f->refusal = refusal;
    if (!inShop || f->room != runner->currentRoomIndex || f->renderer != renderer) f->unknownLogged = false;
    f->room = inShop ? runner->currentRoomIndex : -1;
    f->drawn = 0;
    f->drew = f->badSite = f->routed = f->unknown = false;
#ifdef CTRPORT_SHOPCENTRE_TRACE
    arrsetlen(f->pieceLog, 0);
#endif
    if (bound && (f->split || trace)) shopInstall(f, renderer);
}

SHOP_FN void CtrShopCentre_end(Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    Runner* runner = renderer->runner;
    ShopFrame* f = shopFrame();
    const bool inShop = CtrShopCentre_room(runner);
    const bool requested = inShop && CtrLayout_shopCentreSelected(&r->display, nullptr);
    if (!requested && (f == nullptr || f->room == -1)) {
        __wrap_CtrRenderer_chainEndFrameBattlesplit(renderer);
        return;
    }
    const bool suppressed = r->skipPresent || r->skip.active;
    const bool notice = r->bottomYielded || suppressed;
    if (f != nullptr && f->renderer == renderer && renderer->vtable == &f->table) renderer->vtable = f->inner;
    if (f != nullptr && f->split) {
        f->split = false;
        ctrShopsplitState &= ~CTR_SHOPSPLIT_CENTRE_ARMED;
        if (f->routed) CtrRenderer_bsLayer(renderer, 0);
        const bool sameRoom = f->room == runner->currentRoomIndex;
        const CtrShopPlacement place = CtrShopCentre_place(f->drawn, f->japanese);
        // Options stops game Draw. Keep the last art camera on its retained
        // surface while the Options renderer owns Bottom.
        const bool hold = !f->drew && r->bottomYielded && f->shownArt != nullptr &&
                          f->artFrame == runner->frameCount && shopOptions.menuIsOpen && !CtrOptmenu_onTop;
        const bool presented = sameRoom && !suppressed &&
            ((!notice && f->drew) || hold) && shopPresent(r, &place, hold ? f->shownArt : nullptr);
        if (presented && !f->badSite) {
            shopFallback(f, runner, nullptr, false);
            f->shownArt = bsGpu->appData;
            f->artFrame = runner->frameCount;
            f->shownRoom = -1;
            if (f->drew && !f->unknown) {
                f->shownRoom = f->room;
                f->shownDy = place.bottom.dy;
                f->shownPage = CtrShopCentre_page(f->drawn);
            }
        } else {
            f->shownArt = nullptr;
            f->shownRoom = -1;
            if (f->badSite) shopFallback(f, runner, shopBadDraw, false);
            else if (notice) shopFallback(f, runner, shopBadOwner, true);
            else shopFallback(f, runner, sameRoom ? shopBadCamera : shopBadRoom, false);
        }
#ifdef CTRPORT_SHOPCENTRE_TRACE
        if (sameRoom && !notice) shopReportBounds(f, runner, presented && !f->badSite, &place.bottom);
#endif
    } else if (f != nullptr) {
        if (requested && f->room != runner->currentRoomIndex)
            shopFallback(f, runner, shopEnteredLate, suppressed);
        else if (f->requested && notice)
            shopFallback(f, runner, shopBadOwner, true);
        else if (f->requested)
            shopFallback(f, runner, f->refusal != nullptr ? f->refusal : shopNotArmed, false);
        else shopFallback(f, runner, nullptr, false);
#ifdef CTRPORT_SHOPCENTRE_TRACE
        if (inShop && f->room == runner->currentRoomIndex && !notice) {
            const CtrShopPlacement place = CtrShopCentre_place(0, f->japanese);
            shopReportBounds(f, runner, false, &place.bottom);
        }
#endif
        f->shownArt = nullptr;
        f->shownRoom = -1;
    } else if (requested) {
        logInfo(shopLogNoFrame, suppressed ? shopExpected : shopUnexpected,
                (int) runner->currentRoomIndex, (int) runner->frameCount,
                suppressed ? shopEntrySuppressed : shopNoFrame);
    }
    CtrShopCentre_endTaken(renderer); // the chain's end, after the shop's decision is reported
}

// shoptaken: the frame's end after the shop's own. A frame the end answered (it presented the frame, or said
// the shop's own classed line) is not the draw path's to report: the unsplit report for the room's legacy scene is
// taken (CtrM0b_splitTaken). This repeats the end's decision with the end's own inputs, so it holds with or without
// heap state: no shop frame while requested (shopLogNoFrame), requested in a room the begin did not ask in
// (shopEnteredLate), or this renderer's begin asked (f->asker, f->requested: presented, held, or its classed refusal).
// The end that returns early (not requested, no frame or room) never calls this; a frame that is not requested now or
// was asked by another renderer reports as before. The claim and the request are taken, so neither outlives its frame.
// Then the chain.
void CtrM0b_splitTaken(void);
__attribute__((noinline, noipa, section(".text_shoptaken"))) void CtrShopCentre_endTaken(Renderer* renderer) {
    const Runner* runner = renderer->runner;
    ShopFrame* f = shopFrame();
    const bool requested = CtrShopCentre_room(runner) &&
                           CtrLayout_shopCentreSelected(&((CtrRenderer*) renderer)->display, nullptr);
    const bool answered = f == nullptr ? requested
                          : (requested && f->room != runner->currentRoomIndex) || (f->asker == renderer && f->requested);
    if (f != nullptr && f->asker == renderer) {
        f->asker = nullptr;
        f->requested = false;
    }
    if (answered) CtrM0b_splitTaken();
    __real_CtrRenderer_chainEndFrameBattlesplit(renderer);
}

// shoptaken: the begin's chain calls (append-only on UT Old: the begin keeps its size and calls these in place of the
// chain). The path that may ask (a centred frame wanted, or traced) records the begin's renderer for this frame's end;
// every such begin with a shop frame then sets f->requested to its answer (want), so the claim is this frame's. A
// begin that does not ask (not selected, left the room) clears the claim and the request. f->renderer stays the
// installed table's owner: a refusal before any install, or a frame fresh from calloc, has none. Then the chain.
__attribute__((noinline, noipa, section(".text_shoptaken"))) void CtrShopCentre_beginAsked(Renderer* renderer) {
    ShopFrame* f = shopFrame();
    if (f != nullptr) f->asker = renderer;
    __real_CtrRenderer_chainBeginFrameBattlesplit(renderer);
}

__attribute__((noinline, noipa, section(".text_shoptaken"))) void CtrShopCentre_beginNot(Renderer* renderer) {
    ShopFrame* f = shopFrame();
    if (f != nullptr) {
        f->asker = nullptr;
        f->requested = false;
    }
    __wrap_CtrRenderer_chainBeginFrameBattlesplit(renderer);
}

#undef SHOP_STRING
#undef SHOP_BSS
#undef SHOP_RO
#undef SHOP_FN
