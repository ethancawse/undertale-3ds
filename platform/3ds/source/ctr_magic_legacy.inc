// Compiled in utwindow_compile.py's helper pass. Keep the ordinary renderer's
// layout and route the existing allocation, release and draw operands here.
#include "ctr_magic.h"

#define MAGIC_LEGACY_CODE __attribute__((noinline, noipa, used, section(".text_magicrow")))

typedef struct {
    CtrRenderer renderer;
    const DataWin* data;
    CtrMagicTable* table;
    const VMContext* vm;
    int32_t groupVar;
    bool crisp;
#if defined(UTK_PLAIN_RUNS)
    int32_t armedItem;
    uint8_t* runVerdict;
    bool runArmed;
#endif
} CtrMagicLegacy;

static const char magicGroupName[] __attribute__((section(".rodata_magicrow"))) = "battlegroup";

void* CtrMagic_rendererAlloc(size_t count, size_t size);
void CtrMagic_rendererFree(void* ptr);
void CtrMagic_setLegacyCrisp(Renderer* renderer, bool crisp);
bool CtrMagic_tableRefused(Renderer* renderer);

MAGIC_LEGACY_CODE void* CtrMagic_rendererAlloc(size_t count, size_t size) {
    return calloc(count, size + sizeof(CtrMagicLegacy) - sizeof(CtrRenderer));
}

MAGIC_LEGACY_CODE void CtrMagic_rendererFree(void* ptr) {
    CtrMagicLegacy* state = ptr;
    if (state->table != nullptr) CtrMagic_setLoaded(false);
    free(state->table);
    free(state);
}

MAGIC_LEGACY_CODE void CtrMagic_setLegacyCrisp(Renderer* renderer, bool crisp) {
    CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;
    if (state->data != renderer->dataWin) {
        free(state->table);
        state->data = renderer->dataWin;
        state->table = CtrMagic_load(state->data, CtrMagic_path);
        state->vm = nullptr;
        CtrMagic_setLoaded(state->table != nullptr);
    }
    state->crisp = crisp && state->table != nullptr;
}

// DTMA was tried for the renderer's data.win and refused (ctr_krsharp.c's frame hook hides the Bones group then).
// False before the first try, so a frame never hides it while the table is still to load. Built where its one caller
// is (UNDERTALE), so DELTARUNE's helper pass gains nothing.
#if !defined(ENABLE_WAD17) && defined(ENABLE_WAD16)
MAGIC_LEGACY_CODE bool CtrMagic_tableRefused(Renderer* renderer) {
    const CtrMagicLegacy* state = (const CtrMagicLegacy*) renderer;
    return state->data == renderer->dataWin && state->table == nullptr;
}
#endif

static inline __attribute__((always_inline)) bool magicLegacyActive(const CtrMagicLegacy* state) {
    const CtrRenderer* r = &state->renderer;
    // The item's Smart verdict and grid phase only affect the application
    // surface. Frame-skip recordings are always on other surfaces.
    return state->crisp && r->base.runner != nullptr && r->inFrame &&
           r->boundSurface == r->base.runner->applicationSurfaceId;
}

static MAGIC_LEGACY_CODE bool magicLegacyMatches(CtrMagicLegacy* state, int32_t item, CtrMagicKind kind) {
    Renderer* renderer = &state->renderer.base;
    const Runner* runner = renderer->runner;
    VMContext* vm = runner->vmContext;
    const Instance* owner = vm != nullptr ? vm->currentInstance : nullptr;
    if (owner == nullptr || owner->objectIndex < 0) return false;

    if (!CtrMagic_hasObject(state->table, owner->objectIndex)) return false;

    if (state->vm != vm) {
        ptrdiff_t slot = shgeti(vm->varNameMap, (char*) magicGroupName);
        state->groupVar = slot < 0 ? -1 : (int32_t) vm->varNameMap[slot].value;
        state->vm = vm;
    }
    int32_t group = -1;
    if (state->groupVar >= 0 && vm->globalScopeInstance != nullptr) {
        const RValue* value = IntRValueHashMap_findSlot(&vm->globalScopeInstance->selfVars, state->groupVar);
        if (value != nullptr) {
            if (value->type == RVALUE_REAL) group = (int32_t) value->real;
            else if (value->type == RVALUE_INT32) group = value->int32;
        }
    }
    return CtrMagic_matches(state->table, runner->currentRoomIndex, group, owner->objectIndex, kind, -1, item);
}

static MAGIC_LEGACY_CODE uint8_t* magicSpriteVerdict(CtrMagicLegacy* state, int32_t item) {
    if ((uint32_t) item >= state->renderer.originalTpagCount || !magicLegacyMatches(state, item, CTR_MAGIC_SPRITE)) return nullptr;
    // The frame hook has normally made the verdict table already for KR and
    // the break card. Use the same allocation path if it still needs one.
    extern uint8_t* magicVerdicts(Renderer* renderer) __asm__("Krsharp_verdicts");
    uint8_t* verdicts = state->renderer.smart.itemState;
    if (verdicts == nullptr) verdicts = magicVerdicts(&state->renderer.base);
    return verdicts != nullptr ? &verdicts[item] : nullptr;
}

MAGIC_LEGACY_CODE int32_t CtrMagic_tagReplayItem(Renderer* renderer, int32_t item) {
    CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;
    if (magicLegacyActive(state) && (uint32_t) item < CTR_MAGIC_REPLAY_CRISP &&
        (uint32_t) item < state->renderer.originalTpagCount && magicLegacyMatches(state, item, CTR_MAGIC_SPRITE))
        return item | CTR_MAGIC_REPLAY_CRISP;
    return item;
}

#if defined(UTK_PLAIN_RUNS)
// The runner keys a run on owner, sprite and subimage and executes no
// game code between its draws. Scope the first draw's verdict for replay
// without leaving it in the shared item table between calls.
void CtrMagic_armPlain(Renderer* renderer);
bool CtrMagic_plainReady(Renderer* renderer, int32_t item, float x, float y, float ox, float oy, float xs, float ys,
                         float angle, uint32_t color, float alpha);
bool CtrMagic_plainAt(Renderer* renderer, float x, float y);
int32_t CtrMagic_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool CtrMagic_turnedFast(Renderer* renderer, float x, float y, float angle);

#if defined(CTRPORT_TARGET_O3DS)
#define MAGIC_ARM_TARGET __wrap_CtrUtk_armPlain
#define MAGIC_READY_TARGET __wrap_CtrUtk_plainReady
#else
#define MAGIC_ARM_TARGET CtrUtk_armPlain
#define MAGIC_READY_TARGET CtrUtk_plainReady
#endif
bool __wrap_CtrUtk_plainAt(Renderer* renderer, float x, float y);
int32_t __wrap_CtrUtk_plainBatch(Renderer* renderer, const float* xy, int32_t n);
bool __wrap_CtrUtk_turnedFast(Renderer* renderer, float x, float y, float angle);
// The two cameras' release form (z_battlesplit.c's M0B_TC_FRONT): a run draw comes to the cameras' own entry first
// (CtrTcRun_*, diag/ctr_m0b.inc and ctr_m0b_fast.inc), which asks the cameras and then calls the split's wrapper above
// by its own name. On the Old the two plain draws keep fbrtall's entries outermost (__wrap_CtrUtk_plainAt and
// _plainBatch there), which call the cameras' entries in that form (ctr_fbrtall.c), so the asks keep their order.
#if defined(CTRPORT_M0B) && defined(CTRPORT_M0B_T1) && defined(CTRPORT_TWOCAM)
bool CtrTcRun_turnedFast(Renderer* renderer, float x, float y, float angle);
#define MAGIC_TURNED_TARGET CtrTcRun_turnedFast
#if defined(CTRPORT_TARGET_O3DS)
#define MAGIC_AT_TARGET __wrap_CtrUtk_plainAt
#define MAGIC_BATCH_TARGET __wrap_CtrUtk_plainBatch
#else
bool CtrTcRun_plainAt(Renderer* renderer, float x, float y);
int32_t CtrTcRun_plainBatch(Renderer* renderer, const float* xy, int32_t n);
#define MAGIC_AT_TARGET CtrTcRun_plainAt
#define MAGIC_BATCH_TARGET CtrTcRun_plainBatch
#endif
#else
#define MAGIC_TURNED_TARGET __wrap_CtrUtk_turnedFast
#define MAGIC_AT_TARGET __wrap_CtrUtk_plainAt
#define MAGIC_BATCH_TARGET __wrap_CtrUtk_plainBatch
#endif

MAGIC_LEGACY_CODE void CtrMagic_armPlain(Renderer* renderer) {
    CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;
    state->runArmed = state->crisp;
    state->armedItem = -1;
    state->runVerdict = nullptr;
    MAGIC_ARM_TARGET(renderer);
}

#define MAGIC_RUN_CALL(type, target, ...)                                       \
    uint8_t* verdict = ((CtrMagicLegacy*) renderer)->runVerdict;                  \
    if (verdict == nullptr) return target(renderer, __VA_ARGS__);                \
    uint8_t saved = *verdict;                                                    \
    *verdict = ITEM_KNOWN;                                                       \
    type result = target(renderer, __VA_ARGS__);                                 \
    *verdict = saved;                                                            \
    return result

MAGIC_LEGACY_CODE bool CtrMagic_plainReady(Renderer* renderer, int32_t item, float x, float y, float ox, float oy, float xs,
                                           float ys, float angle, uint32_t color, float alpha) {
    CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;
    state->runArmed = false;
    uint8_t* verdict = state->runVerdict;
    if (item != state->armedItem || verdict == nullptr) {
        state->runVerdict = nullptr;
        return MAGIC_READY_TARGET(renderer, item, x, y, ox, oy, xs, ys, angle, color, alpha);
    }
    // Even the readiness checks can inspect the item's Fine bit.
    uint8_t saved = *verdict;
    *verdict = ITEM_KNOWN;
    bool ready = MAGIC_READY_TARGET(renderer, item, x, y, ox, oy, xs, ys, angle, color, alpha);
    *verdict = saved;
    if (!ready) state->runVerdict = nullptr;
    return ready;
}

MAGIC_LEGACY_CODE bool CtrMagic_plainAt(Renderer* renderer, float x, float y) {
    MAGIC_RUN_CALL(bool, MAGIC_AT_TARGET, x, y);
}

MAGIC_LEGACY_CODE int32_t CtrMagic_plainBatch(Renderer* renderer, const float* xy, int32_t n) {
    MAGIC_RUN_CALL(int32_t, MAGIC_BATCH_TARGET, xy, n);
}

MAGIC_LEGACY_CODE bool CtrMagic_turnedFast(Renderer* renderer, float x, float y, float angle) {
    MAGIC_RUN_CALL(bool, MAGIC_TURNED_TARGET, x, y, angle);
}
#undef MAGIC_RUN_CALL
#undef MAGIC_ARM_TARGET
#undef MAGIC_READY_TARGET
#endif

#if defined(UTK_PLAIN_RUNS)
#define MAGIC_ARM_DRAW()                                                        \
    do {                                                                        \
        if (state->runArmed && verdict != nullptr && utkRun.state == 1) {         \
            state->armedItem = item;                                             \
            state->runVerdict = verdict;                                        \
        }                                                                       \
    } while (0)
#else
#define MAGIC_ARM_DRAW() ((void) 0)
#endif

#define MAGIC_SPRITE_CALL(target, ...)                                           \
    MAGIC_SPRITE_SCOPED(((void) 0), target, item, __VA_ARGS__)

#define MAGIC_SPRITE_SCOPED(armed, target, ...)                                  \
    do {                                                                        \
        CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;                      \
        uint8_t* verdict = magicLegacyActive(state) ? magicSpriteVerdict(state, item) : nullptr; \
        armed;                                                                  \
        if (verdict == nullptr || *verdict == ITEM_KNOWN) {                      \
            target(renderer, __VA_ARGS__);                                       \
            return;                                                             \
        }                                                                       \
        uint8_t saved = *verdict;                                                \
        *verdict = ITEM_KNOWN;                                                   \
        target(renderer, __VA_ARGS__);                                           \
        *verdict = saved;                                                        \
    } while (0)

#define MAGIC_SPRITE_ARGS Renderer* renderer, int32_t item, float x, float y, float ox, float oy, float xs, float ys, float angle, uint32_t color, float alpha
#if !defined(CTRPORT_RENDER_TIMING) && ASG_FORCE_SPLIT == 0
#define MAGIC_WHOLE_TARGET "CtrGameover_fuseSprite"
#elif !defined(CTRPORT_RENDER_TIMING)
#define MAGIC_WHOLE_TARGET "utkDrawSprite"
#else
#define MAGIC_WHOLE_TARGET "ctrDrawSprite"
#endif
void magicSpriteNext(MAGIC_SPRITE_ARGS) __asm__(MAGIC_WHOLE_TARGET);
void magicSkipSpriteNext(MAGIC_SPRITE_ARGS) __asm__("skipDrawSprite");
void CtrMagic_drawSprite(MAGIC_SPRITE_ARGS);
void CtrMagic_skipSprite(MAGIC_SPRITE_ARGS);

MAGIC_LEGACY_CODE void CtrMagic_drawSprite(MAGIC_SPRITE_ARGS) {
    MAGIC_SPRITE_SCOPED(MAGIC_ARM_DRAW(), magicSpriteNext, item, x, y, ox, oy, xs, ys, angle, color, alpha);
}

MAGIC_LEGACY_CODE void CtrMagic_skipSprite(MAGIC_SPRITE_ARGS) {
    MAGIC_SPRITE_CALL(magicSkipSpriteNext, x, y, ox, oy, xs, ys, angle, color, alpha);
}

#define MAGIC_POS_ARGS Renderer* renderer, int32_t item, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float alpha
#define MAGIC_POS_WRAPPER(name, target)                                          \
    void name##Next(MAGIC_POS_ARGS) __asm__(#target);                             \
    void name(MAGIC_POS_ARGS);                                                   \
    MAGIC_LEGACY_CODE void name(MAGIC_POS_ARGS) {                                \
        MAGIC_SPRITE_CALL(name##Next, x1, y1, x2, y2, x3, y3, x4, y4, alpha);     \
    }
MAGIC_POS_WRAPPER(CtrMagic_drawSpritePos, ctrDrawSpritePos)
MAGIC_POS_WRAPPER(CtrMagic_skipSpritePos, skipDrawSpritePos)
#undef MAGIC_POS_WRAPPER
#undef MAGIC_POS_ARGS

#define MAGIC_PART_ARGS Renderer* renderer, int32_t item, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys, \
                        float angle, float px, float py
#define MAGIC_PART_WRAPPER(name, target, colors, ...)                            \
    void name##Next(MAGIC_PART_ARGS, colors, float alpha) __asm__(#target);        \
    void name(MAGIC_PART_ARGS, colors, float alpha);                              \
    MAGIC_LEGACY_CODE void name(MAGIC_PART_ARGS, colors, float alpha) {           \
        MAGIC_SPRITE_CALL(name##Next, sx, sy, sw, sh, x, y, xs, ys, angle, px, py, __VA_ARGS__, alpha); \
    }
#define MAGIC_ONE_COLOR uint32_t color
#define MAGIC_FOUR_COLORS uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4
MAGIC_PART_WRAPPER(CtrMagic_drawSpritePart, partDrawSprite, MAGIC_ONE_COLOR, color)
MAGIC_PART_WRAPPER(CtrMagic_skipSpritePart, skipDrawSpritePart, MAGIC_ONE_COLOR, color)
MAGIC_PART_WRAPPER(CtrMagic_drawSpritePartColor, ctrDrawSpritePartColor, MAGIC_FOUR_COLORS, c1, c2, c3, c4)
MAGIC_PART_WRAPPER(CtrMagic_skipSpritePartColor, skipDrawSpritePartColor, MAGIC_FOUR_COLORS, c1, c2, c3, c4)
#if defined(UTK_PLAIN_RUNS) && defined(CTRPORT_TARGET_O3DS) && defined(CTRPORT_AOT) && ASG_FORCE_SPLIT == 0
// The Old border script can use its fine-parts shortcut before the alpha table.
void CtrMagic_partBy(Renderer* renderer, bool bp, int32_t item, float sx, float sy, float sw, float sh, float x, float y,
                     float xs, float ys, float angle, float px, float py, uint32_t color, float alpha);
MAGIC_LEGACY_CODE void CtrMagic_partBy(Renderer* renderer, bool bp, int32_t item, float sx, float sy, float sw, float sh,
                                      float x, float y, float xs, float ys, float angle, float px, float py, uint32_t color, float alpha) {
    MAGIC_SPRITE_SCOPED(((void) 0), fbrPartByAt, bp, item, sx, sy, sw, sh, x, y, xs, ys, angle, px, py, color, alpha);
}
#endif
#undef MAGIC_FOUR_COLORS
#undef MAGIC_ONE_COLOR
#undef MAGIC_PART_WRAPPER
#undef MAGIC_PART_ARGS

// An attack submitted as glyphs uses the existing raw font path. The outer
// Text Crisp atlas still takes the draws it already handled.
#define MAGIC_TEXT_ARGS Renderer* renderer, const char* text, float x, float y, float xs, float ys, float angle
#define MAGIC_TEXT_WRAPPER(name, target, ...)                                     \
    void name##Next(MAGIC_TEXT_ARGS, __VA_ARGS__, float separation) __asm__(#target); \
    void name(MAGIC_TEXT_ARGS, __VA_ARGS__, float separation);
MAGIC_TEXT_WRAPPER(CtrMagic_drawTextColor, ctrDrawTextColor, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha)
MAGIC_TEXT_WRAPPER(CtrMagic_skipTextColor, skipDrawTextColor, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha)
#undef MAGIC_TEXT_WRAPPER

#define MAGIC_TEXT_CALL(target, ...)                                            \
    do {                                                                        \
        CtrMagicLegacy* state = (CtrMagicLegacy*) renderer;                      \
        bool* smart = &state->renderer.smart.active;                             \
        if (!*smart || !magicLegacyActive(state) || !magicLegacyMatches(state, -1, CTR_MAGIC_TEXT)) { \
            target(renderer, text, x, y, xs, ys, angle, __VA_ARGS__);            \
            return;                                                             \
        }                                                                       \
        *smart = false;                                                         \
        target(renderer, text, x, y, xs, ys, angle, __VA_ARGS__);                \
        *smart = true;                                                          \
    } while (0)

void magicTextNext(MAGIC_TEXT_ARGS, float separation) __asm__("ctrDrawText");
void magicSkipTextNext(MAGIC_TEXT_ARGS, float separation) __asm__("skipDrawText");
void CtrMagic_drawText(MAGIC_TEXT_ARGS, float separation);
void CtrMagic_skipText(MAGIC_TEXT_ARGS, float separation);

MAGIC_LEGACY_CODE void CtrMagic_drawText(MAGIC_TEXT_ARGS, float separation) {
    MAGIC_TEXT_CALL(magicTextNext, separation);
}

MAGIC_LEGACY_CODE void CtrMagic_skipText(MAGIC_TEXT_ARGS, float separation) {
    MAGIC_TEXT_CALL(magicSkipTextNext, separation);
}

MAGIC_LEGACY_CODE void CtrMagic_drawTextColor(MAGIC_TEXT_ARGS, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float separation) {
    MAGIC_TEXT_CALL(CtrMagic_drawTextColorNext, c1, c2, c3, c4, alpha, separation);
}

MAGIC_LEGACY_CODE void CtrMagic_skipTextColor(MAGIC_TEXT_ARGS, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float separation) {
    MAGIC_TEXT_CALL(CtrMagic_skipTextColorNext, c1, c2, c3, c4, alpha, separation);
}
#undef MAGIC_TEXT_CALL
#undef MAGIC_TEXT_ARGS
#undef MAGIC_WHOLE_TARGET
#undef MAGIC_SPRITE_ARGS
#undef MAGIC_SPRITE_CALL
#undef MAGIC_SPRITE_SCOPED
#undef MAGIC_ARM_DRAW
#undef MAGIC_LEGACY_CODE

// Keep the Magic helpers and their state prefix pinned. The existing lifetime
// call, draw targets, and cross-object calls can reach the new entry points
// without growing their original slots.
#define ARROW_CODE __attribute__((noinline, noipa, used, section(".text_undynecrisp")))
#define ARROW_CONST __attribute__((used, section(".rodata_undynecrisp_in_text")))
enum { CTR_MAGIC_ARROW_CELL = 32, CTR_MAGIC_ARROW_WIDTH = 128, CTR_MAGIC_ARROW_HEIGHT = 64,
       CTR_MAGIC_ARROW_FRAMES = 8, CTR_MAGIC_ARROW_TEXELS = 128 * 64 };
enum { ARROW_UNKNOWN, ARROW_EXACT, ARROW_ROUNDED, ARROW_MIXED };

typedef struct {
    uint16_t room, object, sprites[4];
} CtrArrowBindings;

typedef struct {
    uint32_t tag, version, dataSize, gameId;
    uint64_t timestamp;
    uint32_t rooms, objects, sprites;
    CtrArrowBindings bindings;
} CtrArrowHeader;
_Static_assert(sizeof(CtrArrowHeader) == 48, "DTUA header");

typedef struct {
    CtrMagicLegacy magic;
    CtrArrowBindings arrows;
    int32_t arrowSource[CTR_MAGIC_ARROW_FRAMES];
    int32_t arrowItem[2][CTR_MAGIC_ARROW_FRAMES];
    uint8_t arrowFormat[CTR_MAGIC_ARROW_FRAMES];
    bool arrowTried, arrowReady;
} CtrArrowRenderer;

static const char arrowPath[] ARROW_CONST = "romfs:/layout/undertale.dtua";
static const char arrowMode[] ARROW_CONST = "rb";
static const char arrowRefused[] ARROW_CONST = "Magic: Crisp shield-arrow atlas refused [UNEXPECTED]\n";
static const char arrowFormatRefused[] ARROW_CONST = "Magic: Crisp shield-arrow tile format refused [UNEXPECTED]\n";

static ARROW_CODE bool magicArrowRead(const DataWin* dw, CtrArrowBindings* bindings, void* abgr, void* rgb5551) {
    FILE* file = fopen(arrowPath, arrowMode);
    if (file == nullptr) return false;
    CtrArrowHeader header;
    uint8_t extra;
    bool ok = fread(&header, sizeof(header), 1, file) == 1 &&
        header.tag == 0x41555444u && header.version == 1 &&
        header.dataSize == dw->fileSize && header.gameId == dw->gen8.gameID && header.timestamp == dw->gen8.timestamp &&
        header.rooms == dw->room.count && header.objects == dw->objt.count && header.sprites == dw->sprt.parsedCount &&
        header.bindings.room < header.rooms && header.bindings.object < header.objects &&
        fread(abgr, CTR_MAGIC_ARROW_TEXELS * 4, 1, file) == 1 &&
        fread(rgb5551, CTR_MAGIC_ARROW_TEXELS * 2, 1, file) == 1 &&
        fread(&extra, 1, 1, file) == 0 && !ferror(file);
    fclose(file);
    if (ok) *bindings = header.bindings;
    return ok;
}

void* CtrArrow_rendererAlloc(size_t count, size_t size);
ARROW_CODE void* CtrArrow_rendererAlloc(size_t count, size_t size) {
    return CtrMagic_rendererAlloc(count, size + sizeof(CtrArrowRenderer) - sizeof(CtrMagicLegacy));
}

void CtrArrow_rendererFree(void* ptr);
ARROW_CODE void CtrArrow_rendererFree(void* ptr) {
    CtrArrowRenderer* state = ptr;
    if (state->arrowReady) {
        DataWin* dw = state->magic.renderer.base.dataWin;
        for (unsigned format = 0; format < 2; format++) {
            for (unsigned i = 0; i < CTR_MAGIC_ARROW_FRAMES; i++) {
                dw->tpag.items[state->arrowItem[format][i]].texturePageId = -1;
            }
        }
    }
    CtrMagic_rendererFree(ptr);
}

// A texture item with the same target rect, backed by the immutable atlas. The
// renderer's surface-sprite page already supports linear textures and replays.
static ARROW_CODE bool magicArrowSources(CtrArrowRenderer* state, TexturePageItem* aliases) {
    const DataWin* dw = state->magic.data;
    for (uint32_t i = 0; i < CTR_MAGIC_ARROW_FRAMES; i++) {
        uint32_t sprite = state->arrows.sprites[i / 2];
        if (sprite >= dw->sprt.parsedCount) return false;
        const Sprite* s = &dw->sprt.sprites[sprite];
        if (s->textureCount != 2) return false;
        int32_t item = s->tpagIndices[i % 2];
        if ((uint32_t) item >= state->magic.renderer.originalTpagCount) return false;
        for (uint32_t j = 0; j < i; j++) {
            if (state->arrowSource[j] == item) return false;
        }
        TexturePageItem t = dw->tpag.items[item];
        if (!t.present || t.texturePageId < 0 || !t.sourceWidth || !t.sourceHeight ||
            t.sourceWidth != t.targetWidth || t.sourceHeight != t.targetHeight ||
            t.targetX + t.targetWidth > CTR_MAGIC_ARROW_CELL || t.targetY + t.targetHeight > CTR_MAGIC_ARROW_CELL)
            return false;
        t.sourceX = t.targetX + (i % 4) * CTR_MAGIC_ARROW_CELL;
        t.sourceY = t.targetY + (i / 4) * CTR_MAGIC_ARROW_CELL;
        state->arrowSource[i] = item;
        aliases[i] = t;
    }
    return true;
}

static ARROW_CODE bool magicArrowLoad(CtrArrowRenderer* state) {
    CtrRenderer* r = &state->magic.renderer;
    DataWin* dw = r->base.dataWin;
    state->arrowTried = true;
    if (dw->tpag.capacity - dw->tpag.count < 2 * CTR_MAGIC_ARROW_FRAMES || arrlen(r->surfaceSprites) >= INT16_MAX - 1)
        return false;
    CtrSurfaceSprite* atlas[2] = {nullptr, nullptr};
    TexturePageItem aliases[CTR_MAGIC_ARROW_FRAMES];
    int32_t slot = arrlen(r->surfaceSprites);
    for (uint32_t format = 0; format < 2; format++) {
        atlas[format] = calloc(1, sizeof(*atlas[format]));
        if (atlas[format] == nullptr ||
            !C3D_TexInit(&atlas[format]->linearTex, CTR_MAGIC_ARROW_WIDTH, CTR_MAGIC_ARROW_HEIGHT,
                         format == 0 ? GPU_RGBA8 : GPU_RGBA5551)) goto failed;
    }
    if (!magicArrowRead(dw, &state->arrows, atlas[0]->linearTex.data, atlas[1]->linearTex.data) ||
        !magicArrowSources(state, aliases)) goto failed;
    CtrSurfaceSprite** slots = CTR_ARRAY_ADD(r->surfaceSprites, 2);
    if (slots == nullptr) goto failed;
    for (uint32_t format = 0; format < 2; format++) {
        CtrSurfaceSprite* page = atlas[format];
        C3D_TexFlush(&page->linearTex);
        C3D_TexSetFilter(&page->linearTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&page->linearTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        page->surfaceId = page->slot = page->spriteIndex = page->tpagIndex = -1;
        slots[format] = page;
        for (uint32_t i = 0; i < CTR_MAGIC_ARROW_FRAMES; i++) {
            uint32_t item = DataWin_3dsAllocTpagSlot(dw, r->originalTpagCount);
            aliases[i].texturePageId = surfaceSpritePageId(slot + format);
            dw->tpag.items[item] = aliases[i];
            state->arrowItem[format][i] = item;
        }
    }
    return true;

failed:
    for (uint32_t format = 0; format < 2; format++) {
        if (atlas[format] == nullptr) continue;
        if (atlas[format]->linearTex.data != nullptr) C3D_TexDelete(&atlas[format]->linearTex);
        free(atlas[format]);
    }
    return false;
}


void __real_CtrMagic_setLegacyCrisp(Renderer* renderer, bool crisp);
void __wrap_CtrMagic_setLegacyCrisp(Renderer* renderer, bool crisp);
ARROW_CODE void __wrap_CtrMagic_setLegacyCrisp(Renderer* renderer, bool crisp) {
    CtrArrowRenderer* state = (CtrArrowRenderer*) renderer;
    __real_CtrMagic_setLegacyCrisp(renderer, crisp);
    if (state->magic.crisp && !state->arrowTried) {
        state->arrowReady = magicArrowLoad(state);
        if (!state->arrowReady) logWarn(arrowRefused);
    }
}

// Use the source tile's storage format so the existing colored texels retain
// their display values, including after the rounded texture cache is used.
static ARROW_CODE uint8_t magicArrowFormat(CtrRenderer* r, int32_t item) {
    const TexturePageItem* t = &r->base.dataWin->tpag.items[item];
    CtrPage* page = CtrTextures_acquire(&r->textures, t->texturePageId);
    if (page == nullptr || page->tiles == nullptr || page->tileW <= 0 || page->tileH <= 0) return ARROW_UNKNOWN;
    int32_t tx0 = t->sourceX / page->tileW, ty0 = t->sourceY / page->tileH;
    int32_t tx1 = (t->sourceX + t->sourceWidth - 1) / page->tileW;
    int32_t ty1 = (t->sourceY + t->sourceHeight - 1) / page->tileH;
    if (tx1 >= page->tilesX || ty1 >= page->tilesY) return ARROW_MIXED;
    uint8_t format = ARROW_UNKNOWN;
    for (int32_t y = ty0; y <= ty1; y++) {
        for (int32_t x = tx0; x <= tx1; x++) {
            const CtrTile* tile = &page->tiles[y * page->tilesX + x];
            if (!page->formatsKnown && !tile->valid) return ARROW_UNKNOWN;
            if (tile->format == CTR_TILE_EMPTY) continue;
            uint8_t choice = tile->format == CTR_TILE_RGBA5551 ? ARROW_ROUNDED : ARROW_EXACT;
            if (format != ARROW_UNKNOWN && format != choice) return ARROW_MIXED;
            format = choice;
        }
    }
    return format;
}

static ARROW_CODE int32_t magicArrowItem(CtrArrowRenderer* state, int32_t item) {
    const Runner* runner = state->magic.renderer.base.runner;
    if (runner->currentRoomIndex != state->arrows.room) return item;
    VMContext* vm = runner->vmContext;
    const Instance* owner = vm != nullptr ? vm->currentInstance : nullptr;
    if (owner == nullptr || owner->objectIndex != state->arrows.object) return item;
    // Keep the pinned Magic matcher independent of this caller's lookup.
    CtrMagicLegacy* magic = &state->magic;
    if (magic->vm != vm) {
        extern const char arrowGroupName[] __asm__("magicGroupName");
        ptrdiff_t slot = shgeti(vm->varNameMap, (char*) arrowGroupName);
        magic->groupVar = slot < 0 ? -1 : (int32_t) vm->varNameMap[slot].value;
        magic->vm = vm;
    }
    if (magic->groupVar < 0 || vm->globalScopeInstance == nullptr) return item;
    const RValue* value = IntRValueHashMap_findSlot(&vm->globalScopeInstance->selfVars, magic->groupVar);
    if (value == nullptr) return item;
    int32_t group = -1;
    if (value->type == RVALUE_REAL) group = (int32_t) value->real;
    else if (value->type == RVALUE_INT32) group = value->int32;
    if (group != 47 && group != 87 && group != 92) return item;
    for (uint32_t i = 0; i < CTR_MAGIC_ARROW_FRAMES; i++) {
        if (state->arrowSource[i] != item) continue;
        uint8_t format = state->arrowFormat[i];
        if (format == ARROW_UNKNOWN) {
            state->arrowFormat[i] = format = magicArrowFormat(&state->magic.renderer, item);
            if (format == ARROW_MIXED) logWarn(arrowFormatRefused);
        }
        if (format == ARROW_EXACT || format == ARROW_ROUNDED) return state->arrowItem[format - ARROW_EXACT][i];
        break;
    }
    return item;
}


static inline __attribute__((always_inline)) int32_t magicArrowDrawItem(Renderer* renderer, int32_t item) {
    CtrArrowRenderer* state = (CtrArrowRenderer*) renderer;
    if (state->arrowReady && magicLegacyActive(&state->magic)) return magicArrowItem(state, item);
    return item;
}

int32_t __real_CtrMagic_tagReplayItem(Renderer* renderer, int32_t item);
int32_t __wrap_CtrMagic_tagReplayItem(Renderer* renderer, int32_t item);
ARROW_CODE int32_t __wrap_CtrMagic_tagReplayItem(Renderer* renderer, int32_t item) {
    item = magicArrowDrawItem(renderer, item);
    return __real_CtrMagic_tagReplayItem(renderer, item);
}

// Whether Magic's answer for the item holds for the rest of the frame: a shield arrow has none of its own until its
// tiles' format is known, which a draw can load in the middle of one.
bool CtrArrow_settled(const Renderer* renderer, int32_t item);
ARROW_CODE bool CtrArrow_settled(const Renderer* renderer, int32_t item) {
    const CtrArrowRenderer* state = (const CtrArrowRenderer*) renderer;
    if (!state->arrowReady) return true;
    for (uint32_t i = 0; i < CTR_MAGIC_ARROW_FRAMES; i++) {
        if (state->arrowSource[i] == item) return state->arrowFormat[i] != ARROW_UNKNOWN;
    }
    return true;
}

#define ARROW_DRAW_ARGS Renderer* renderer, int32_t item, float x, float y, float ox, float oy, \
                        float xs, float ys, float angle, uint32_t color, float alpha
void CtrArrow_drawSprite(ARROW_DRAW_ARGS);
ARROW_CODE void CtrArrow_drawSprite(ARROW_DRAW_ARGS) {
    CtrMagic_drawSprite(renderer, magicArrowDrawItem(renderer, item), x, y, ox, oy, xs, ys, angle, color, alpha);
}

void CtrArrow_skipSprite(ARROW_DRAW_ARGS);
ARROW_CODE void CtrArrow_skipSprite(ARROW_DRAW_ARGS) {
    CtrMagic_skipSprite(renderer, magicArrowDrawItem(renderer, item), x, y, ox, oy, xs, ys, angle, color, alpha);
}
#undef ARROW_DRAW_ARGS
#undef ARROW_CODE
#undef ARROW_CONST
