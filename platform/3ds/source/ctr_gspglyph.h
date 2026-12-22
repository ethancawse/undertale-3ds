// gspglyph (UNDERTALE, ENABLE_WAD16): the counter's and first-boot hint's font
// as a table that main builds and every paint reads, so a paint never touches the texture cache.
//
// Why: every wrapped swap paints the counter (CtrArgui_pacerSwap > arguiPaintScreen), and most swaps run on libctru's
// GSP event thread (onQueueFinishFlips, the vblank callbacks, New's pacebot). The samplers (fps75Texel,
// arguiSampleGlyph) and the glyphsafe gate read the font's texels from the texture cache and loaded any tile that
// wasn't resident, so the GSP thread ran the cache's load and eviction code with no lock, preempting main inside it
// (57 loads in a 3,480-frame Azahar run with digit tiles evicted). Now main builds
// the table (z_gspglyph.c, at argui's prefetch and each main iteration until it is whole) and the samplers read only
// the table. Both samplers return one bit per texel (bool, the texel's alpha bit), so a table bit is exactly what the
// sampler would have returned: the same bits go through the same writers, and the pixels are the same.
//
// What it covers: the counter's font (argui assetIds[2], fnt_small, cells of 6 columns by 12 rows), chars 0x20-0x7E,
// with the console font where the font has no glyph (as both samplers). In UNDERTALE these samplers are reached only
// from arguiPaintScreen (the ELF's callers, gspswap page): the digits, "VC" and "SELECT: Options", always in the
// counter's font. tools/analysis/gspguard.py proves that closed set. The menu draws with its own sampler copy
// (ctr_optmenu.c optGlyph) and keeps its tile path.
//
// Why a reader never sees a half-built table: main builds only into the table the published index does not name, and
// makes it live with one release store of an aligned word (gspglyphPublish); a reader loads the index once (acquire)
// and reads that table. A paint does not keep a table across anything that waits: every sampler call and every
// glyphsafe check asks CtrGspglyph_table() again and reads its cells with no call in between (the paint does wait,
// in IPC and on cpuFlush's lock, and main runs meanwhile). So the table a reader holds is the one
// published when it asked, and a build that starts later goes into the other one. Two tables are enough as long as
// no reader holds a table across a wait; a change that kept one across CtrRgb8_invalidateOverlay would break this.
// Main is the only builder (argui's prefetch and its console flush), so builds never overlap.
//
// Header-only and free of 3DS headers, so the host test (tools/analysis/test_gspglyph.py) builds the same code.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define GSPGLYPH_FIRST 0x20u
#define GSPGLYPH_CHARS 95u // 0x20..0x7E
#define GSPGLYPH_COLUMNS 6
#define GSPGLYPH_ROWS 12
#define GSPGLYPH_LIVE_VALID 0x100u
// What a text left out lacked (the log's "last"): no table for argui's cache and font, or a char outside the table.
#define GSPGLYPH_MISS_TABLE 0x001u
#define GSPGLYPH_MISS_CHAR 0x100u // + the char

typedef struct {
    const void* dataWin; // key: the data.win and font the bits came from
    int32_t fid;
    uint8_t rows[GSPGLYPH_CHARS][GSPGLYPH_ROWS]; // bit x of rows[ch - 0x20][y]: the texel at column x, row y
    uint32_t have[3]; // bit (ch - 0x20): every texel of ch's cell was read (a page or tile out of memory leaves it 0)
} GspglyphTable;

typedef struct {
    GspglyphTable tables[2];
    uint32_t live;          // GSPGLYPH_LIVE_VALID | index of the published table; 0: none yet
    uint32_t building;      // main: the table being built (the one live does not name)
    uint32_t unexpected;    // texts left out: no table for this font, or a char outside it (any thread, atomic)
    uint32_t lastMiss;      // the last such text's GSPGLYPH_MISS_* code
} GspglyphState;

// Main thread: start a build into the table no paint can be reading.
static inline GspglyphTable* gspglyphBegin(GspglyphState* s, const void* dataWin, int32_t fid) {
    uint32_t live = __atomic_load_n(&s->live, __ATOMIC_RELAXED);
#ifdef GSPGLYPH_MUTANT_LIVE
    s->building = live & 1u; // mutant: builds into the published table
#else
    s->building = (live & GSPGLYPH_LIVE_VALID) ? (live & 1u) ^ 1u : 0u;
#endif
    GspglyphTable* t = &s->tables[s->building];
    t->dataWin = dataWin;
    t->fid = fid;
    for (uint32_t c = 0; GSPGLYPH_CHARS > c; c++)
        for (uint32_t y = 0; GSPGLYPH_ROWS > y; y++) t->rows[c][y] = 0;
    t->have[0] = t->have[1] = t->have[2] = 0;
#ifdef GSPGLYPH_MUTANT_EARLY
    __atomic_store_n(&s->live, GSPGLYPH_LIVE_VALID | s->building, __ATOMIC_RELEASE); // mutant: publishes too early
#endif
    return t;
}

// Main thread: make the built table live (one aligned word store).
static inline void gspglyphPublish(GspglyphState* s) {
    __atomic_store_n(&s->live, GSPGLYPH_LIVE_VALID | s->building, __ATOMIC_RELEASE);
}

// Any thread: the published table, if it was built for this data.win and font. Reads the index once.
static inline const GspglyphTable* gspglyphFind(const GspglyphState* s, const void* dataWin, int32_t fid) {
    uint32_t live = __atomic_load_n(&s->live, __ATOMIC_ACQUIRE);
    if ((live & GSPGLYPH_LIVE_VALID) == 0) return 0;
    const GspglyphTable* t = &s->tables[live & 1u];
    return t->dataWin == dataWin && t->fid == fid ? t : 0;
}

// Whether the table holds ch (every texel of the cell was read).
static inline bool gspglyphHas(const GspglyphTable* t, uint8_t ch) {
    uint32_t c = (uint32_t) (ch - GSPGLYPH_FIRST);
    return t != 0 && c < GSPGLYPH_CHARS && ((t->have[c >> 5] >> (c & 31u)) & 1u) != 0;
}

// Main thread, building: ch's cell is whole.
static inline void gspglyphSetHave(GspglyphTable* t, uint32_t c) {
    t->have[c >> 5] |= 1u << (c & 31u);
}

// Whether every char was read (a build that wasn't is tried again).
static inline bool gspglyphWhole(const GspglyphTable* t) {
    return t->have[0] == 0xFFFFFFFFu && t->have[1] == 0xFFFFFFFFu && t->have[2] == (1u << (GSPGLYPH_CHARS - 64u)) - 1u;
}

// Any thread: the sampler's bit. x, y outside the cell read 0, as the samplers' callers never ask for them.
static inline bool gspglyphTexel(const GspglyphTable* t, uint8_t ch, int32_t x, int32_t y) {
    return (uint32_t) x < GSPGLYPH_COLUMNS && (uint32_t) y < GSPGLYPH_ROWS &&
           ((t->rows[ch - GSPGLYPH_FIRST][y] >> x) & 1u) != 0;
}

// Any thread, once per text left out (what: a GSPGLYPH_MISS_* code); main logs the count (z_gspglyph.c). Paints on
// several threads count at once, so the add is atomic and loses none.
static inline void gspglyphMiss(GspglyphState* s, uint32_t what) {
    __atomic_fetch_add(&s->unexpected, 1u, __ATOMIC_RELAXED);
    __atomic_store_n(&s->lastMiss, what, __ATOMIC_RELAXED);
}
