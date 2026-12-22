// smartcompact A (UNDERTALE only): touch fewer instruction-cache lines per Smart sprite on Old 3DS,
// where the original fine path nearly fills the 16 KiB I-cache
// (511 distinct 32 B lines per sprite in Split Asgore frame 655, against 512). Three exact
// shortcuts, all in late code (.text_smartcompact):
// - E1: a Smart draw's texture ensure, skipped when it would change nothing (below).
// - E2: Smart's quad cull, the Crisp path's axis-aligned test in front (ctr_renderer.c's end, helper pass only).
// - The fold: the drawSprite chain's pass-through layers in one test (below).
// ctr_renderer.c's call operands are routed here in assembly (tools/analysis/utwindow_compile.py, route_smartcompact),
// so no instruction of the ordinary pass changes but the call targets.
#include "ctr_textures.h"
#include "renderer.h"
#include "ctr_crispart.h"

#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
#define SC_TEXT __attribute__((noinline, section(".text_smartcompact")))

// ===[ E1 ]===
// Smart's fine path asks for its tiles on every sprite: 135 calls in f655 (smartEmitAveraged's CtrTextures_ensureTiles
// and emitPageTiles' CtrTextures_ensureTilesBut), each through entryload's wrap, tilenames' scan and the real loop.
// Crisp's utk path first tests each tile with utkTileDone (ctr_renderer.c); this is that test, in front of the call.
// Exact: when every tile of the range is used this frame, resident, and recorded for this room visit if a room is being
// recorded, the chain changes nothing:
// - the real loop (ctr_textures.c, CtrTextures_ensureTilesBut): no recordTile (seen this visit); no hot-list entry (that
//   needs lastUsedFrame + 1 == frame); lastUsedFrame written with the value it holds; tileMissing false (valid), so no
//   request and no load. A page the cache doesn't own returns before the loop: nothing either way.
// - entryload's wrap (elInstall) installs only a tile tileMissing calls missing.
// - tilenames' tnEnsure logs only after the real call loaded from the card, and treats a page with no tile table as
//   fresh; a range with no table is never skipped here.
// - flowdiag's and frametrace's wraps (diagnostic builds) count the calls they see; they see fewer.
// drawnElsewise's tiles are tested too (stricter than the real loop, which still records them). Anything else, an
// empty range, or a range outside the page's tiles: the call as before. tools/analysis/test_smartcompact.py runs the
// real loop against this one on the host.
// The tile test (utkTileDone's).
static inline __attribute__((always_inline)) bool scTileDone(const CtrTextureCache* cache, const CtrTile* tile) {
    return tile->lastUsedFrame == cache->frame && tile->valid && (0 > cache->recordRoom || tile->seenVisit == cache->recordVisit);
}

// A range of more than one tile: one copy for both wrappers (fewer code lines per sprite).
static bool scRangeDone(const CtrTextureCache* cache, const CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) SC_TEXT;
static bool scRangeDone(const CtrTextureCache* cache, const CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) {
    if (page->tiles == nullptr || 0 > tx0 || 0 > ty0 || tx0 > tx1 || ty0 > ty1 || tx1 >= page->tilesX || ty1 >= page->tilesY) return false;
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        const CtrTile* tile = &page->tiles[ty * page->tilesX + tx0];
        for (int32_t tx = tx0; tx1 >= tx; tx++, tile++) {
            if (!scTileDone(cache, tile)) return false;
        }
    }
    return true;
}

// Most of Smart's calls ask for one tile: that test first, in the wrapper itself, with no call and no frame for the
// rest (the same answer as scRangeDone for a one-tile range: tiles present, the tile inside the page, the tile done).
static inline __attribute__((always_inline)) bool scOneDone(const CtrTextureCache* cache, const CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1,
                                                            int32_t ty1) {
    // One test a branch (GCC turned the && chain into flag arithmetic).
    if (tx0 != tx1) return false;
    if (ty0 != ty1) return false;
    const CtrTile* tiles = page->tiles;
    if (tiles == nullptr) return false;
    if (0 > (tx0 | ty0)) return false;
    if (tx0 >= page->tilesX) return false;
    if (ty0 >= page->tilesY) return false;
    return scTileDone(cache, &tiles[ty0 * page->tilesX + tx0]);
}

static void scFoldInstall(void);

static void scEnsureTilesRest(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) SC_TEXT;
static void scEnsureTilesRest(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) {
    scFoldInstall();
    if ((tx0 != tx1 || ty0 != ty1) && scRangeDone(cache, page, tx0, ty0, tx1, ty1)) return;
    CtrTextures_ensureTiles(cache, page, tx0, ty0, tx1, ty1);
}

void CtrSmartcompact_ensureTiles(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) SC_TEXT;
void CtrSmartcompact_ensureTiles(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) {
    if (scOneDone(cache, page, tx0, ty0, tx1, ty1)) {
        scFoldInstall();
        return;
    }
    scEnsureTilesRest(cache, page, tx0, ty0, tx1, ty1);
}

static void scEnsureTilesButRest(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1,
                                 uint64_t drawnElsewise) SC_TEXT;
static void scEnsureTilesButRest(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1,
                                 uint64_t drawnElsewise) {
    scFoldInstall();
    if ((tx0 != tx1 || ty0 != ty1) && scRangeDone(cache, page, tx0, ty0, tx1, ty1)) return;
    CtrTextures_ensureTilesBut(cache, page, tx0, ty0, tx1, ty1, drawnElsewise);
}

void CtrSmartcompact_ensureTilesBut(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1,
                                    uint64_t drawnElsewise) SC_TEXT;
void CtrSmartcompact_ensureTilesBut(CtrTextureCache* cache, CtrPage* page, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1,
                                    uint64_t drawnElsewise) {
    if (scOneDone(cache, page, tx0, ty0, tx1, ty1)) {
        scFoldInstall();
        return;
    }
    scEnsureTilesButRest(cache, page, tx0, ty0, tx1, ty1, drawnElsewise);
}

// ===[ The fold ]===
// Every sprite of a battle goes through the drawSprite chain z_smalltext.c, ctr_boxedge.c and ctr_pixgrid.c built in
// front of ctr_renderer.c's table: stDrawSprite > boxedgeDrawSprite > pixgridDrawSprite > the table's entry (e5x's, or
// bonepulse's while bonegate has it on). Each layer acts on a few sprites and hands every other one on unchanged, and
// the three hand-ons touch about 25 code lines a sprite (st 60, boxedge 50, pixgrid 10 instructions in f655). This is
// stDrawSprite with the three hand-ons as one test: where the chain is that shape and none of the three acts on the
// sprite, it calls what pixgridDrawSprite would call, with the same arguments; anything else goes to stDrawSprite.
// Exact, as each layer's hand-on is a plain call with the arguments as they came and nothing written:
// - st (z_smalltext.c) acts on its KR frame (tpag == krTpag - 1), a soul frame (soulMap[tpag] != 0), a card frame
//   (tpag == cardTpag[c] - 1, cardTpag[c] != 0) and a battle-button frame (hudart: exact sparse item lookup),
//   and on no other; those all go to stDrawSprite here, whatever their scale, angle or state (st's own further tests
//   decide there).
// - boxedge moves a draw only when |xscale| or |yscale| is over 2.5 (with angle 0, alpha >= 1 and normal blending);
//   any draw with a scale over 2.5, or NaN, goes to stDrawSprite here. Its next entry is boxedgeSaved when set.
// - pixgrid keeps the draws whose tpag is its slot's, as its own test (the same compare).
// The chain is read on every call (bonegate and frame skip rewrite entries mid-run; a layer that puts itself in front
// of st's table never reaches here), so the fold is stDrawSprite for every caller that holds st.outer's entry, in any
// state. It is put there by E1's first call once st has installed its table (st sets the entry at a room change; a
// later st install puts stDrawSprite back, and E1 puts the fold back). The symbols are the three files' own statics,
// set by their assembler (their ends: CtrSc_*), with the types pinned there.
typedef void (*ScDraw)(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale,
                       float angleDeg, uint32_t color, float alpha);
extern RendererVtable* CtrSc_stPrev;
extern ScDraw CtrSc_stOuterDraw;
extern int32_t CtrSc_stKr;
extern bool CtrSc_stSoulOn;
extern uint8_t* CtrSc_stSoulMap;
extern uint32_t CtrSc_stSoulMapCount;
extern int32_t CtrSc_stCardTpag[2];
extern ScDraw CtrSc_boxedgeSaved;
extern const RendererVtable* CtrSc_pixgridInner;
extern int32_t CtrSc_pixgridSlot[3];
void CtrSc_stDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
void CtrSc_boxedgeDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
void CtrSc_pixgridDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);

static inline __attribute__((always_inline)) float scAbs(float v) {
    return 0.0f > v ? -v : v;
}

void CtrSmartcompact_drawSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                float yscale, float angleDeg, uint32_t color, float alpha) SC_TEXT;
void CtrSmartcompact_drawSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                float yscale, float angleDeg, uint32_t color, float alpha) {
    uint32_t t1 = (uint32_t) tpagIndex + 1u;
    if (CtrSc_stPrev->drawSprite == CtrSc_boxedgeDraw && CtrSc_boxedgeSaved == CtrSc_pixgridDraw && t1 != (uint32_t) CtrSc_stKr &&
        t1 != (uint32_t) CtrSc_stCardTpag[0] && t1 != (uint32_t) CtrSc_stCardTpag[1] &&
        !CtrSc_stArtHas(tpagIndex) &&
        !(CtrSc_stSoulOn && CtrSc_stSoulMapCount > (uint32_t) tpagIndex && CtrSc_stSoulMap[tpagIndex] != 0) && scAbs(xscale) <= 2.5f &&
        scAbs(yscale) <= 2.5f && tpagIndex != CtrSc_pixgridSlot[(tpagIndex & 8) >> 2]) {
        CtrSc_pixgridInner->drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
        return;
    }
    CtrSc_stDraw(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}

static inline __attribute__((always_inline)) void scFoldInstall(void) {
    if (CtrSc_stOuterDraw == CtrSc_stDraw) CtrSc_stOuterDraw = CtrSmartcompact_drawSprite;
}
#endif
