// gspglyph (UNDERTALE): main builds the counter font's texel table, and the swap's
// paint (CtrArgui_pacerSwap, mostly on libctru's GSP event thread) reads only that table. See ctr_gspglyph.h.
//
// Main-thread only here: CtrGspglyph_build (argui's prefetch, before it sets the cache the paint checks, and each
// main iteration's console flush until a table for the current font is whole) and CtrGspglyph_mainTick. Any
// thread: CtrGspglyph_table and CtrGspglyph_miss. The paint itself keeps its state in its own context
// (ctr_argui_paint.h, fix A''), so nothing here saves or restores argui's state.
//
// Late code (late_reserve.ld: .text_gspswap, above listflush) and late bss (the two tables, 2 x 1,148 B) in
// .bss_gspswap_late, appended after every base late-bss line, so no base late static moves.
#ifdef ENABLE_WAD16 // UNDERTALE: DELTARUNE's argui keeps its tile path (its options page draws the menu font)
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>

#include "ctr_argui_state.h"
#include "ctr_gspglyph.h"
#include "ctr_textures.h"
#include "data_win.h"
#include "log.h"

#define GSPGLYPH_CODE __attribute__((noinline, optimize("Os"), section(".text_gspswap")))
#define GSPGLYPH_BSS __attribute__((section(".bss_gspswap_late,\"aw\",%nobits @")))
// The log formats as named arrays, not literals: a literal goes to the unit's SHF_MERGE pool (.rodata.str1.1), and ld
// merges every such pool in .late.text, so this unit's took z_writerfront.o's 3-byte "en" and moved the late code after
// it by 4-8 B (check_layout b0 vs a3, gspswap page). A named section is never merged (ctr_fpsbox.c:256's
// .rodata_fpshonest_in_text). Placed right after .text_gspswap (late_reserve.ld).
#define GSPGLYPH_RO __attribute__((section(".rodata_gspswap_in_text")))
static const char gspglyphWholeLog[] GSPGLYPH_RO = "gspglyph: table for font %d published whole (after %u partial builds)\n";
static const char gspglyphPartLog[] GSPGLYPH_RO =
    "gspglyph: EXPECTED table for font %d published without some chars (memory), retrying\n";
static const char gspglyphMissLog[] GSPGLYPH_RO = "gspglyph: UNEXPECTED %u texts left out (last 0x%03x)\n";

extern ArguiState CtrArgui_state;

GSPGLYPH_BSS static GspglyphState gspglyph;
GSPGLYPH_BSS static uint32_t gspglyphLogged;
GSPGLYPH_BSS static uint32_t gspglyphIncomplete;

static const uint8_t gspglyphMorton[8] = {0, 1, 4, 5, 16, 17, 20, 21};

// The sampler's texel, read the way fps75Texel and arguiSampleGlyph (menu closed) read it, loading the
// tile if it isn't resident. *whole goes false if a page or tile could not be had (out of memory).
GSPGLYPH_CODE static bool gspglyphSample(CtrTextureCache* cache, const DataWin* dw, int32_t fid, uint8_t ch,
                                         int32_t x, int32_t y, bool* whole) {
    const FontGlyph* gl = fid >= 0 ? dw->font.fonts[fid].glyphLUT[ch] : nullptr;
    if (gl == nullptr || dw->font.fonts[fid].tpagIndex < 0)
        return (uint32_t) (x | y) < 8u && (consoleGetDefault()->font.gfx[ch * 8u + (uint32_t) y] & (0x80u >> x)) != 0;
    uint32_t lx = (uint32_t) (x - gl->offset), ly = (uint32_t) y;
    if (lx >= gl->sourceWidth || ly >= gl->sourceHeight) return false;
    const TexturePageItem* item = &dw->tpag.items[dw->font.fonts[fid].tpagIndex];
    CtrPage* page = CtrTextures_acquire(cache, (uint32_t) item->texturePageId);
    if (page == nullptr) {
        *whole = false;
        return false;
    }
    uint32_t px = item->sourceX + gl->sourceX + lx, py = item->sourceY + gl->sourceY + ly;
    int32_t tx = (int32_t) (px >> 8), ty = (int32_t) (py >> 8);
    const CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
    if (!tile->valid) CtrTextures_ensureTiles(cache, page, tx, ty, tx, ty);
    if (!tile->valid || tile->tex.data == nullptr) {
        *whole = false;
        return false;
    }
    uint32_t idx = ((py & 0xF8u) << 8) | ((px & 0xF8u) << 3) | gspglyphMorton[px & 7u] |
                   ((uint32_t) gspglyphMorton[py & 7u] << 1);
    return (((const uint16_t*) tile->tex.data)[idx << (tile->tex.fmt == GPU_RGBA8)] & 1u) != 0;
}

// Main thread. Builds and publishes the table for this cache's data.win and font, unless the live one is already
// for them and whole. Each char goes in whole or not at all: a char whose page or tile could not be had (out of
// memory) stays out, so a text that needs it is left out of the paint (counted UNEXPECTED there), and this tries
// again at the next main iteration. Chars the live table already holds are copied, never read again.
void CtrGspglyph_build(CtrTextureCache* cache, int32_t fid);
GSPGLYPH_CODE void CtrGspglyph_build(CtrTextureCache* cache, int32_t fid) {
    if (cache == nullptr) return;
    const DataWin* dw = cache->dataWin;
    const GspglyphTable* old = gspglyphFind(&gspglyph, dw, fid);
    if (old != nullptr && gspglyphWhole(old)) return;
    GspglyphTable* t = gspglyphBegin(&gspglyph, dw, fid);
    for (uint32_t c = 0; GSPGLYPH_CHARS > c; c++) {
        if (gspglyphHas(old, (uint8_t) (GSPGLYPH_FIRST + c))) {
            for (int32_t y = 0; GSPGLYPH_ROWS > y; y++) t->rows[c][y] = old->rows[c][y];
            gspglyphSetHave(t, c);
            continue;
        }
        bool whole = true;
        for (int32_t y = 0; GSPGLYPH_ROWS > y; y++) {
            uint8_t bits = 0;
            for (int32_t x = 0; GSPGLYPH_COLUMNS > x; x++) {
                if (gspglyphSample(cache, dw, fid, (uint8_t) (GSPGLYPH_FIRST + c), x, y, &whole)) bits |= 1u << x;
            }
            t->rows[c][y] = bits;
        }
        if (whole) gspglyphSetHave(t, c);
    }
    gspglyphPublish(&gspglyph);
    if (gspglyphWhole(t)) {
        logInfo(gspglyphWholeLog, (int) fid, (unsigned) gspglyphIncomplete);
        gspglyphIncomplete = 0;
    } else if (gspglyphIncomplete++ == 0) {
        logWarn(gspglyphPartLog, (int) fid);
    }
}

// Any thread: the live table for argui's current cache and font, or null (counted UNEXPECTED by the caller's miss).
const GspglyphTable* CtrGspglyph_table(void);
GSPGLYPH_CODE const GspglyphTable* CtrGspglyph_table(void) {
    const CtrTextureCache* cache = CtrArgui_state.texCache;
    if (cache == nullptr) return nullptr;
    return gspglyphFind(&gspglyph, cache->dataWin, CtrArgui_state.assetIds[2]);
}

// Any thread, once per text left out of a paint (what: a GSPGLYPH_MISS_* code), as glyphsafe left a text out before.
void CtrGspglyph_miss(uint32_t what);
GSPGLYPH_CODE void CtrGspglyph_miss(uint32_t what) {
    gspglyphMiss(&gspglyph, what);
}

// Main thread (the console flush, every iteration): build if needed, and log new misses.
void CtrGspglyph_mainTick(void);
GSPGLYPH_CODE void CtrGspglyph_mainTick(void) {
    CtrGspglyph_build(CtrArgui_state.texCache, CtrArgui_state.assetIds[2]);
    uint32_t n = __atomic_load_n(&gspglyph.unexpected, __ATOMIC_RELAXED);
    if (n != gspglyphLogged) {
        logWarn(gspglyphMissLog, (unsigned) (n - gspglyphLogged),
                (unsigned) __atomic_load_n(&gspglyph.lastMiss, __ATOMIC_RELAXED));
        gspglyphLogged = n;
    }
}
#endif // ENABLE_WAD16
