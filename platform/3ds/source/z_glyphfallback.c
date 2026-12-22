// glyphfallback (UNDERTALE): the counter's and first-boot hint's skip, a text left
// out of a paint while its font isn't loaded yet (skipped rather than crashing), is one named EXPECTED
// FALLBACK line a run (no fallback is silent); a text left out for a char whose font page can never load
// stays UNEXPECTED, a line each main iteration that left one out.
//
// With gspglyph the paint reads only the table main builds (ctr_gspglyph.h). A
// char in the table's range (0x20-0x7E) is missing from it when main's build could not read its font page or tile,
// and every text that needs it is then left out of that paint. Whether that is a wait or a loss is the texture
// cache's to say, not the char's: main reads the page's own state for the char (glyphfallbackNever).
// - Can never load: the page id is past the cache's pages, or the page failed to decode (page->failed, never
//   retried; CtrTextures_acquire returns null for both on every call), or a texel the build reads lies in a fully
//   transparent tile, which is never made resident. Also: no cache or no counter font page to ask. UNEXPECTED.
// - Otherwise the page is not loaded yet or is waiting out a memory retry (page->retryFrame), or a tile could not be
//   had for memory: the build tries again every main iteration. EXPECTED, once a run.
// No table for argui's cache and font, or a char outside the table (char 1, the heart): CtrGspglyph_miss,
// UNEXPECTED, at the same rate. glyphsafe (z_glyphsafe.c) stops at a text's first char the table lacks, so a text is
// classed by that char; a later char is classed once the first is in the table (both log lines say so).
//
// Threads: a paint (mostly on the GSP event thread, which never logs) only sets the char's bit in glyphfallbackPending
// with an atomic OR. Main takes the bits with atomic exchanges, reads the cache (main's) and logs; the once-a-run
// flag is main's alone. Main takes them after each console flush's tick (ctr_argui.c ticks before it
// paints) and once more when its exit closes the log (CtrExit_closeFilesLog, after gfxExit: no paint follows), so a
// text left out by the last paint is reported too.
// Not covered (no call reaches a wrap): glyphsafe's texCache check (z_glyphsafe.c, glyphsafeReady) skips a text
// without a count when the cache arguiPaintScreen saw is gone at the gate: in UNDERTALE only while z_menutime.c's
// glyph warm-up at the first room's start puts back the cache it found (none before argui's first prefetch). And
// gspglyph's own count (CtrGspglyph_miss's) has no tick after the last paint either: no table, or a char outside it.
//
// Reached through the linker (CMakeLists.txt: --wrap=CtrGspglyph_miss,--wrap=CtrGspglyph_mainTick,
// --wrap=CtrExit_closeFilesLog), so every caller (z_glyphsafe.c, ctr_argui.c, ctr_optmenu.c, main.c) keeps its code
// and z_gspglyph.c keeps its bytes. Late code in its own area (late_reserve.ld .late.text.utfix2) and 13 B of late
// data (.data_utfix2), so no existing symbol moves. Host test: tools/analysis/test_glyph_fallback.py.
#ifdef ENABLE_WAD16
#include <stdbool.h>
#include <stdint.h>

#include "ctr_argui_state.h"
#include "ctr_gspglyph.h"
#include "ctr_textures.h"
#include "data_win.h"
#include "log.h"

#define GLYPHFALLBACK_CODE __attribute__((noinline, optimize("Os"), section(".text_utfix2")))
#define GLYPHFALLBACK_RO __attribute__((section(".rodata_utfix2")))
#define GLYPHFALLBACK_DATA __attribute__((section(".data_utfix2")))
static const char glyphfallbackExpected[] GLYPHFALLBACK_RO =
    "glyphsafe: EXPECTED FALLBACK counter or hint text left out while its font page or tile isn't loaded yet (once a "
    "run; a text is classed by its first char the table lacks)\n";
static const char glyphfallbackNeverLog[] GLYPHFALLBACK_RO =
    "glyphsafe: UNEXPECTED counter or hint text left out: char 0x%02x's font page or tile can never load (a text is "
    "classed by its first char the table lacks)\n";
// Bit c: a text was left out for char 0x20 + c since main last took the bits (any thread, atomic OR / exchange).
static uint32_t glyphfallbackPending[3] GLYPHFALLBACK_DATA = {0, 0, 0};
// The EXPECTED FALLBACK line was logged (main only).
static bool glyphfallbackLogged GLYPHFALLBACK_DATA = false;

void __real_CtrGspglyph_miss(uint32_t what);
void __wrap_CtrGspglyph_miss(uint32_t what);
void __real_CtrGspglyph_mainTick(void);
void __wrap_CtrGspglyph_mainTick(void);
void __real_CtrExit_closeFilesLog(void);
void __wrap_CtrExit_closeFilesLog(void);

// Any thread, once per text left out (what: a GSPGLYPH_MISS_* code).
GLYPHFALLBACK_CODE void __wrap_CtrGspglyph_miss(uint32_t what) {
    uint32_t c = what - (GSPGLYPH_MISS_CHAR + GSPGLYPH_FIRST);
    if (c < GSPGLYPH_CHARS) {
        __atomic_fetch_or(&glyphfallbackPending[c >> 5], 1u << (c & 31u), __ATOMIC_RELAXED);
        return;
    }
    __real_CtrGspglyph_miss(what);
}

// Main: whether char 0x20 + c of the counter's font can never be read, by the cache's page state. The texels are
// the ones the build reads (z_gspglyph.c's gspglyphSample): columns 0-5 less the glyph's offset, rows 0-11, within
// the glyph, in tiles of 256.
GLYPHFALLBACK_CODE static bool glyphfallbackNever(const CtrTextureCache* cache, uint32_t c) {
    int32_t fid = CtrArgui_state.assetIds[2];
    if (cache == nullptr || fid < 0) return true;
    const Font* f = &cache->dataWin->font.fonts[fid];
    const FontGlyph* gl = f->glyphLUT[GSPGLYPH_FIRST + c];
    if (gl == nullptr || f->tpagIndex < 0) return true;
    const TexturePageItem* item = &cache->dataWin->tpag.items[f->tpagIndex];
    uint32_t id = (uint32_t) item->texturePageId;
    if (id >= cache->pageCount) return true;
    const CtrPage* page = &cache->pages[id];
    if (page->failed) return true;
    if (!page->layoutKnown || !page->formatsKnown) return false;
    for (uint32_t y = 0; GSPGLYPH_ROWS > y && gl->sourceHeight > y; y++) {
        for (int32_t x = 0; GSPGLYPH_COLUMNS > x; x++) {
            uint32_t lx = (uint32_t) (x - gl->offset);
            if (lx >= gl->sourceWidth) continue;
            uint32_t px = item->sourceX + gl->sourceX + lx, py = item->sourceY + gl->sourceY + y;
            const CtrTile* tile = &page->tiles[(int32_t) (py >> 8) * page->tilesX + (int32_t) (px >> 8)];
            if (!tile->valid && tile->format == CTR_TILE_EMPTY) return true;
        }
    }
    return false;
}

// Main: takes the chars left out since the last call and logs them, UNEXPECTED (the first such char) each call that
// has one, EXPECTED FALLBACK once a run.
GLYPHFALLBACK_CODE static void glyphfallbackReport(void) {
    const CtrTextureCache* cache = CtrArgui_state.texCache;
    uint32_t never = 0;
    for (uint32_t w = 0; 3u > w; w++) {
        for (uint32_t bits = __atomic_exchange_n(&glyphfallbackPending[w], 0u, __ATOMIC_RELAXED); bits != 0;
             bits &= bits - 1u) {
            uint32_t c = (w << 5) + (uint32_t) __builtin_ctz(bits);
            if (glyphfallbackNever(cache, c)) {
                if (never == 0) never = GSPGLYPH_FIRST + c;
            } else if (!glyphfallbackLogged) {
                glyphfallbackLogged = true;
                logWarn(glyphfallbackExpected);
            }
        }
    }
    if (never != 0) logWarn(glyphfallbackNeverLog, (unsigned) never);
}

// Main (argui's console flush, every iteration): gspglyph's build and count, then this file's report.
GLYPHFALLBACK_CODE void __wrap_CtrGspglyph_mainTick(void) {
    __real_CtrGspglyph_mainTick();
    glyphfallbackReport();
}

// Main's exit, after gfxExit (no paint follows), before the log closes. Exit-trail lab builds chain it after
// z_exittrail.c's wrap of the same name (CMakeLists.txt).
GLYPHFALLBACK_CODE void __wrap_CtrExit_closeFilesLog(void) {
    glyphfallbackReport();
    __real_CtrExit_closeFilesLog();
}
#endif // ENABLE_WAD16
