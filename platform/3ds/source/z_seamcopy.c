// Seam copies (UNDERTALE on the Old models only): the copies themselves. ctr_renderer.c's end says why they exist and
// draws from them; this file makes, keeps and frees them. Late code only (platform/3ds/late_reserve.ld): its sections
// are named outside .text.late.* and listed there, so nothing that existed before moves.
//
// A copy holds the texels a draw takes from up to 2 x 2 cache tiles: each tile's part, with the ring of texels around it
// that a filter may read, at the part's own place on a texture of the tile's size and format. The ring is widened to
// whole 8 x 8 blocks of the tiled texture, so each part is one GX copy: every texel copied is the tile's own,
// at its own place. A part on a tile's far side and one on the next tile's near side so sit apart on the copy (a draw
// some 16 texels narrower than a tile), and each part is drawn with the tile's own texture coordinates: every texel any
// filter reads for it, and the clamping at the texture's edges, are the tile's, so the picture is the same bit for bit.
// Copies are made when drawn, of 16-bit tiles only (SEAM_COPY_BYTES_MAX; in the two-camera builds a copy may also hold
// parts of a tile of another format, converted exactly: "Mixed copies" below), with at most SEAM_FILL_MAX bytes of blocks
// copied a frame; at most CTR_SEAM_SLOTS of them and SEAM_BYTES_MAX in all, at most SEAM_BUILDS_PER_FRAME a frame, and freed
// no sooner than two frames after they were last drawn (the GPU may still read them until then, as with
// smartCopySlot's copies): when their room is needed, when a tile they copied changed, or after SEAM_IDLE_FRAMES unused.
//
// They live at the top of VRAM, as the Old models' tiles' copies do (ctr_renderer.c, "Tiles' copies in VRAM on the Old
// models"), and take nothing from linear memory or the texture budget: in linear memory, even with its total kept
// clear of every floor, a copy's blocks came and went among what the game holds there, so a 288 KB block a screenshot
// wanted and a 424 KB one for a sound's copy were not to be had with 4.4 MB free in all, and a loan from the budget
// left fewer tiles resident than without copies, which moved when sound effects were shed. The CPU can't write VRAM on
// a console (docs/3ds-hardware.md), so a copy is filled by GX copies from the tiles (seamFill), one for each tile's
// rows of blocks. They are queued ahead of everything drawn from the copy, which all goes to the GPU later in the same
// GX queue, and a tile drawn or copied in a frame (seamBuild marks it used) stays until the frame is done. VRAM has
// room to spare in UNDERTALE (2 MB free at the least, with the tiles' copies there): what else wants it comes first.
//
// A copy saves the draws that a texture change between parts costs, so a region gets one only once it has been drawn
// SEAM_ADMIT_DRAWS times in one frame (a region drawn once a frame saves a draw or none). When the copies drawn from
// fill the room, a region drawn SEAM_RETIRE_FACTOR times as often in this frame as the least drawn copy was (in this
// frame or the one before) retires that copy: it is drawn from no more and freed two frames later, as a changed one
// is, and its region may not have a copy again for SEAM_COOLDOWN_FRAMES, so the region that outranked it gets the
// room. A bullet drawn a hundred times a frame so outranks a sprite drawn once.
//
// In the draw path's builds (CTRPORT_DRAWPATH), a region also gets a copy only once it has been asked for
// in SEAM_STEADY_FRAMES frames running, this one included (SeamAsk.runs). A part that scrolls, as the strips' mirrored
// copies do (4 texels every 2 frames), asks for a new region every frame or two: each copy would serve a frame or two
// for a GX copy and VRAM each time, and fill the room that a region drawn every frame (the afterimages') then never gets.
// A steady region gets its copy SEAM_STEADY_FRAMES - 1 frames later than it would without the rule. The ask table keeps,
// first, what was asked in this frame, then a region asked in the frame before by its run, and lets older ones go first.
//
// The copies are looked after at every frame's start (CtrSeam_beginFrame, in place of CtrTextures_beginFrame), drawn
// from or not: idle and changed ones are freed there, so a copy never outlives its use by more than SEAM_IDLE_FRAMES
// however the game goes on. They belong to one texture cache, whose tiles they copy: they are all freed before it is
// destroyed (CtrSeam_destroy, on CtrTextures_destroy's way), and a frame of another cache frees any left. A try at a
// copy takes its share of the frame's SEAM_BUILDS_PER_FRAME and SEAM_FILL_MAX before the allocation; when that fails,
// that region waits SEAM_RETRY_FRAMES and every region SEAM_FAIL_FRAMES.
//
// A room change frees them all first (CtrSeam_prefetchRoom, in place of CtrTextures_prefetchRoom), so a new room's
// surfaces find VRAM with no copies in it. And they keep clear of what else VRAM is for: none is made with less than
// SEAM_VRAM_FLOOR free after it, all are freed at a frame's start with less than SEAM_VRAM_LOW free (above what the tiles'
// copies leave free, MIRROR_RESERVE, so they go first and those copies are made as if these weren't there), and a VRAM
// texture or render target that wants room turns them all to stale ones (CtrSeam_vramWanted). None is drawn from while
// 3D is shown (seamLookup).
//
// Most draws that cross a seam never get a copy (too wide, of 32-bit tiles, or drawn once a frame), and looking each one
// up costs more than the draw can save. So a draw is looked up only when it can use the answer (ctr_seamcopy.h's
// CtrSeam_worthAsking and CtrSeam_demand): when its region was drawn before in this frame, or a copy held covers it.
// Nothing here depends on how long the game has been doing something else: the same draws get the same copies whenever
// they come. The first draw of a region in a frame costs one hash and one store; CtrSeam_drawn.seen forgets a region only
// when another takes its place, and the frame number is in the hash, so no two regions keep doing that frame after frame.
// A lookup that finds the region is waiting (or every region is) notes that there, and the frame's other draws of it go by.
// One that finds no copy can hold it notes that in CtrSeam_drawn.noFit, and its draws go by for the next
// CTR_SEAM_NOFIT_FRAMES frames, as no copy that is current covers what can't have a copy (seamFits' tests can only fail
// for a larger region, on the same tiles, if they fail for this one). What makes a region fit is a tile changing, so it is
// looked up again that soon after, whatever it has been drawn like. The frame that notes it goes on looking, so a
// region with the same key is seen in that frame, and can't be kept out for good.
#include "ctr_seamcopy.h"

#if defined(ENABLE_WAD16) && !defined(CTRPORT_SMART_NO_DIRECT) && !defined(CTRPORT_SEAM_OFF)
#include <math.h>
#include <string.h>

#include "ctr_memory.h"
#include "ctr_memory_lock.h"
#include "log.h"
#include "twocam_bss.h"

void __real_CtrTextures_destroy(CtrTextureCache* cache); // CtrTextures_destroy itself (it is wrapped: CMakeLists.txt)
void* CtrMemory_vramAllocTop(size_t size); // ctr_memory.c
void* CtrVramTouch_touch(void* mem, size_t bytes); // ctr_vram_touch.c: on Azahar, as every new VRAM block
bool CtrSeam_gxRoom(CtrTextureCache* cache, uint32_t count); // ctr_renderer.c's end
bool __real_C3D_TexInitWithParams(C3D_Tex* tex, C3D_TexCube* cube, C3D_TexInitParams p); // citro3d's (wrapped: CMakeLists.txt)
C3D_RenderTarget* __real_C3D_RenderTargetCreate(int width, int height, GPU_COLORBUF colorFmt, C3D_DEPTHTYPE depthFmt);

#define SEAM_BYTES_MAX (256u * 1024u) // two copies
#define SEAM_COPY_BYTES_MAX (128u * 1024u) // a 16-bit 256 x 256 tile
#define SEAM_FILL_MAX (64u * 1024u) // bytes of blocks copied from tiles a frame
#define SEAM_COOLDOWN_FRAMES 30u
#define SEAM_BUILDS_PER_FRAME 4u
#define SEAM_IDLE_FRAMES 300u
#define SEAM_VRAM_FLOOR (1024u * 1024u)
#define SEAM_VRAM_LOW (768u * 1024u) // ctr_renderer.c's MIRROR_RESERVE is 512 KB; lower than the floor, or freeing a copy could let the next one be made
#define SEAM_ADMIT_DRAWS 2u
#ifdef CTRPORT_DRAWPATH
#define SEAM_STEADY_FRAMES 3u
#endif
#define SEAM_RETIRE_FACTOR 4u
#define SEAM_ASKS 8 // regions without a copy whose draws are being counted
#define SEAM_RETRY_FRAMES 60u // a region no copy could be laid out or had for waits this long before it is tried again
#define SEAM_FAIL_FRAMES 30u // and after an allocation failed, every region waits this long
#define SEAM_TEXT __attribute__((noinline, noclone, no_reorder, section(".drawbatch_text")))
#define SEAM_RO __attribute__((section(".drawbatch_text_ro")))

typedef struct {
    const CtrPage* page;
    int32_t x0, y0, x1, y1;
    uint32_t frame, count; // drawn count times in frame `frame`
    uint32_t need; // the count at which a copy is tried in this frame
    uint32_t until; // no copy is tried before this frame
#ifdef CTRPORT_DRAWPATH
    uint32_t runs; // frames running, up to `frame`, in which it was asked (at most SEAM_STEADY_FRAMES)
#endif
} SeamAsk;

static struct {
    CtrTextureCache* cache; // the copies' owner: whose tiles they copy, whose frames look after them
    uint32_t buildFrame, buildsInFrame;
    uint32_t fillInFrame;
    uint32_t failUntil; // no copy is tried before this frame
    uint32_t bytes, peakBytes, builds, hits, freed, refused, retired, failed;
#ifdef CTRPORT_DRAWPATH
    uint32_t unsteady; // lookups that found their region not yet steady (SEAM_STEADY_FRAMES)
#endif
    const CtrPage* coolPage; // the region of the copy retired last, and the frame it may have a copy again
    int32_t coolX0, coolY0, coolX1, coolY1;
    uint32_t coolUntil;
    SeamCopy slots[CTR_SEAM_SLOTS];
    SeamAsk asks[SEAM_ASKS];
} store __attribute__((section(".bss.drawbatch_late")));

// The paid late-data reserve holds these zeroed counters so S7 stays in its last bss page.
CtrSeamDrawn CtrSeam_drawn __attribute__((section(".data.drawbatch_late"))) = {0};

static const char seamPeakFmt[] SEAM_RO = "Seam copies: %lu B held at most (%lu made, %lu freed, %lu refused, %lu retired)\n";
static const char seamBuildFmt[] SEAM_RO =
    "Seam copy %lu: page %ld texels %ld,%ld to %ld,%ld on %ldx%ld tiles, %dx%d format %d (%lu B, %lu B held)\n";
static const char seamNoneFmt[] SEAM_RO = "Seam copies: none held from frame %lu (%lu made, %lu freed, %lu refused, %lu failed)\n";

// These functions share the retained drawbatch input. Keep their source order when the camera
// variant changes the call graph. The stock copies stay emitted for the original release slots.
#define SEAM_CAMERA 0
#define SEAM_VARIANT_TEXT SEAM_TEXT __attribute__((used))
#define SEAM_RINGS SeamUniformRings
#define SEAM_CAPTURED_FORMAT k->format

// Each part of a copy with its ring, widened to whole 8 x 8 blocks, on its tile (inclusive): column m's texels lx[m][0]
// to lx[m][1], row l's ly[l][0] to ly[l][1].
typedef struct {
    int32_t lx[2][2], ly[2][2];
    uint32_t fill; // bytes of blocks copied
} SeamUniformRings;

#define SEAM_VALIDATE
#include "z_seamcopy_variant.inc"
#undef SEAM_VALIDATE

// Draws from copy c in this frame, and in the frame before it.
static inline __attribute__((always_inline)) uint32_t seamDrawsNow(const SeamCopy* c, uint32_t frame) {
    return c->hitsFrame == frame ? c->hitsNow : 0u;
}
static inline __attribute__((always_inline)) uint32_t seamDrawsLast(const SeamCopy* c, uint32_t frame) {
    return c->hitsFrame == frame ? c->hitsLast : c->hitsFrame + 1u == frame ? c->hitsNow : 0u;
}

// The count of page texels [x0, x1) x [y0, y1): how many times they have been drawn in this frame without a copy, this
// draw included.
static SeamAsk* SEAM_TEXT seamAsk(const CtrPage* page, uint32_t frame, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    SeamAsk* o = &store.asks[0];
    uint32_t least = 0xffffffffu;
    for (int32_t i = 0; SEAM_ASKS > i; i++) {
        SeamAsk* a = &store.asks[i];
        uint32_t n = a->page != nullptr && a->frame == frame ? a->count : 0u;
        if (a->page == page && a->x0 == x0 && a->y0 == y0 && a->x1 == x1 && a->y1 == y1) {
#ifdef CTRPORT_DRAWPATH
            if (a->frame != frame) a->runs = a->frame + 1u != frame ? 1u : SEAM_STEADY_FRAMES > a->runs ? a->runs + 1u : a->runs;
#endif
            if (a->frame != frame) a->need = SEAM_ADMIT_DRAWS;
            a->frame = frame;
            a->count = n + 1u;
            return a;
        }
#ifdef CTRPORT_DRAWPATH
        // The entry to give up: one not asked in this frame or the one before, then one asked in the frame before (the
        // shortest run first), then one asked in this frame (the least drawn first).
        n = a->page == nullptr ? 0u : a->frame == frame ? SEAM_STEADY_FRAMES + 1u + a->count : a->frame + 1u == frame ? a->runs : 0u;
#endif
        if (least > n) least = n, o = a;
    }
    o->page = page;
    o->x0 = x0, o->y0 = y0, o->x1 = x1, o->y1 = y1;
    o->frame = frame;
    o->count = 1u;
    o->need = SEAM_ADMIT_DRAWS;
    o->until = frame;
#ifdef CTRPORT_DRAWPATH
    o->runs = 1u;
#endif
    return o;
}

static inline __attribute__((always_inline)) uint32_t seamBpp(uint8_t format) {
    return format == CTR_TILE_RGBA8 ? 4u : format == CTR_TILE_RGB8 ? 3u : 2u;
}

#ifdef CTRPORT_TWOCAM
typedef struct {
    int32_t lx[2][2], ly[2][2];
    uint32_t fill;
    SeamTileFormats formats;
    void* staging;
} SeamRings;
SeamTileFormats CtrSeam_formats[CTR_SEAM_SLOTS] TWOCAM_BSS __attribute__((no_reorder));
static bool seamSlotMixed[CTR_SEAM_SLOTS] TWOCAM_BSS; // set with the captured format row at publication

// ===[ Mixed copies (the two-camera builds) ]===
// The pack gives each tile the narrowest format that holds its texels exactly (ctr_texture_pack.c), so a sprite can
// sit across tiles of different formats: Glyde's shot (page 23 texels 2034,1526 to 2046,1538) crosses the
// y = 1536 seam from an RGBA5551 tile into an RGBA8 one. Such a region had no copy (seamLayout wanted one format, seamFits
// 16-bit tiles), so each of its draws took two textures and nearly a draw call a part: 10 held frames in attack 3 on
// the Old 2DS, at 3.11 ms of Draw per frame.
//
// A mixed copy takes its first 16-bit tile's format (no copy without one: as before, a copy is 16 bits a texel and
// SEAM_COPY_BYTES_MAX, so it costs no more VRAM than any copy). A part from a tile of another format is converted
// into it, and only if every texel a draw from the copy can read of that part reads back exactly: seamTexel(copy
// format, seamNarrow(copy format, texel)) == seamTexel(tile format, texel), the GPU's reading of each (5- and 6-bit
// channels widened by repeating their top bits), all four channels, alpha 0 texels included (a filter reads their
// colour). So a draw from the copy reads the same RGBA from every texel as from its tile, under either filter, and the
// picture is the same. The texels a draw can read are the part's ring as seamLayout makes it before widening it to
// whole blocks (seamLosslessRing), as for every copy: a draw is from copy k only when CtrSeam_lookup found its texels,
// rounded out, inside k's (the smart path's quads lie in the region it looked up; L6b's draw asks as
// seamEmitRegionAsked does; lever1's steady draws repeat the parts of the one that looked up), and each part is drawn
// on its tile's own texture coordinates, so the GPU reads, with the tile's clamp at its edges, the texels within one
// of the part's under either filter while its coordinates are within half a texel of exact (in a multi-texture batch,
// nearest only, the part's own unit reads those coordinates and the other units their border). The texels of the
// ring's blocks beyond it are copied too, narrowed, and never read, as the VRAM between a copy's parts is never
// written or read. A part that isn't exact refuses the copy, logged UNEXPECTED with the first such texel
// (seamLossFmt), and the region goes on as before: tried again after SEAM_RETRY_FRAMES like any region that has no
// copy. The CPU can't write VRAM, so the converted parts go through linear memory and GX copies from there: one
// staging buffer of SEAM_STAGE_MAX bytes, had at the first mixed copy and kept until CtrSeam_destroy, so a mixed copy
// never holds more linear memory than that, however many are made. A frame's mixed copies stage one after another in
// it; at the next frame's start (CtrSeam_beginFrame, after this frame's GX copies went to the GPU) it is sealed with
// the GPU's completion count at which they are done (CtrGpu_completionDue), and nothing stages again until the GPU
// has passed that count or is idle (seamStageRoom). So the bytes staged whose GX copies may still run are at most
// SEAM_STAGE_MAX, and so is the linear memory. A mixed copy is checked cheapest first, before its VRAM or linear memory
// is asked (seamMixedCheck): room in the buffer, then the texel proof, which is charged to the frame's builds and fill
// before it runs, as the copy itself would be, so refused proofs can't read more texels in a frame than the frame's
// copies may copy. Every way a mixed copy can't be had is the stock way, logged (first 8, then every 256th): the frame's
// builds or fill spent (seamCapFmt, EXPECTED: tried again the next frame, or after SEAM_RETRY_FRAMES if it could never
// fit), the staging buffer still in use or too small (seamRoomFmt, EXPECTED: the next frame, or after SEAM_RETRY_FRAMES
// for more than SEAM_STAGE_MAX), a converted texel not exact (seamLossFmt, UNEXPECTED, above) and no linear memory for
// the buffer (seamStageFmt, UNEXPECTED: its VRAM freed, seamFailed's waits, as for no VRAM). Either way the region's
// draws go on from its tiles as without the copy. Lab A/B: compose_twocam_h11_off's bit 1 (CTR_SEAM_MIXED_ON).
#define SEAM_MIX_TEXT __attribute__((noinline, noclone, section(".text_twocam")))
#define SEAM_MIX_RO __attribute__((section(".rodata_twocam")))
// The ring proof in its own late area after the camera's (.late.text.seamhalo): the camera
// area's inputs keep their places, seamLossless included, which no call reaches.
#define SEAM_HALO_TEXT __attribute__((noinline, noclone, section(".text_seamhalo")))
#define SEAM_STAGE_MAX (16u * 1024u) // the staging buffer: 128 blocks of 16-bit texels (Glyde's copy stages 2)

bool CtrGpu_busy(void); // ctr_gpu_queue.c
uint32_t CtrGpu_completions(void);
uint32_t CtrGpu_completionDue(void);

static const char seamLossFmt[] SEAM_MIX_RO =
    "Seam copy refused UNEXPECTED: page %ld texels %ld,%ld to %ld,%ld: texel %ld,%ld of format %d is not exact in format %d "
    "(%lu so refused)\n";
static const char seamCapFmt[] SEAM_MIX_RO =
    "Seam copy deferred EXPECTED: page %ld texels %ld,%ld to %ld,%ld: a mixed copy (%lu B of blocks, %lu B staged) with this frame's "
    "%lu builds and %lu B of SEAM_FILL_MAX taken (%lu so deferred): drawn from its tiles\n";
static const char seamStageFmt[] SEAM_MIX_RO =
    "Seam copy failed UNEXPECTED: page %ld texels %ld,%ld to %ld,%ld: no linear memory for the staging buffer's %lu B "
    "(%lu B of converted parts, %lu so failed): drawn from its tiles\n";
static const char seamRoomFmt[] SEAM_MIX_RO =
    "Seam copy deferred EXPECTED: page %ld texels %ld,%ld to %ld,%ld: a mixed copy's %lu B of converted parts with %lu B of "
    "SEAM_STAGE_MAX staged and not yet run (%lu so deferred): drawn from its tiles\n";
static uint32_t seamLossy TWOCAM_BSS; // mixed copies refused as not exact
static uint32_t seamCapped TWOCAM_BSS; // mixed copies deferred: the frame's spent
static uint32_t seamNoStage TWOCAM_BSS; // mixed copies failed: no linear memory
static uint32_t seamRoomed TWOCAM_BSS; // mixed copies deferred: staging in use
static struct {
    uint8_t* buf; // SEAM_STAGE_MAX bytes of linear memory, or none yet
    uint32_t used; // bytes staged since the GPU was last done with it
    uint32_t due; // once sealed: the completion count at which their GX copies are done
    bool sealed; // `used` has gone to the GPU (the frame after it was staged)
} seamStaging TWOCAM_BSS;

static inline __attribute__((always_inline)) uint32_t seamWiden5(uint32_t v) {
    return v << 3 | v >> 2;
}
static inline __attribute__((always_inline)) uint32_t seamWiden6(uint32_t v) {
    return v << 2 | v >> 4;
}

// A 16-bit texel v of format f (RGB565 or RGBA5551) as the GPU reads it: R << 24 | G << 16 | B << 8 | A, 8 bits each.
static inline __attribute__((always_inline)) uint32_t seamTexel16(uint8_t f, uint32_t v) {
    if (f == CTR_TILE_RGB565) return seamWiden5(v >> 11) << 24 | seamWiden6(v >> 5 & 63u) << 16 | seamWiden5(v & 31u) << 8 | 0xFFu;
    return seamWiden5(v >> 11) << 24 | seamWiden5(v >> 6 & 31u) << 16 | seamWiden5(v >> 1 & 31u) << 8 | ((v & 1u) != 0u ? 0xFFu : 0u);
}

// Texel i (in a block's Z order) of the 8 x 8 block at b of a tile of format f, as seamTexel16. RGBA8 is stored as that
// word, RGB8 as the bytes B, G, R (ctr_texture_pack.c's convertTile).
static inline __attribute__((always_inline)) uint32_t seamTexel(uint8_t f, const uint8_t* b, uint32_t i) {
    if (f == CTR_TILE_RGBA8) return ((const uint32_t*) b)[i];
    if (f == CTR_TILE_RGB8) return (uint32_t) b[i * 3u + 2u] << 24 | (uint32_t) b[i * 3u + 1u] << 16 | (uint32_t) b[i * 3u] << 8 | 0xFFu;
    return seamTexel16(f, ((const uint16_t*) b)[i]);
}

// c (seamTexel's form) in 16-bit format f (RGB565 or RGBA5551): each channel's top bits.
static inline __attribute__((always_inline)) uint16_t seamNarrow(uint8_t f, uint32_t c) {
    if (f == CTR_TILE_RGB565) return (uint16_t) ((c >> 27) << 11 | (c >> 18 & 63u) << 5 | (c >> 11 & 31u));
    return (uint16_t) ((c >> 27) << 11 | (c >> 19 & 31u) << 6 | (c >> 11 & 31u) << 1 | (c & 0xFFu) >> 7);
}

// Whether every texel of k's converted parts (g's blocks of each tile whose format isn't the copy's) reads back exactly
// in the copy's format. On the first that doesn't, (*bx, *by) is its page texel and *bf its tile's format. Kept, called
// by nothing, so that the camera area's code keeps its places (check_layout); the proof is seamLosslessRing's. No call
// orders it now, so no_reorder keeps it where its call put it: GCC emits no_reorder functions first, in source order,
// and this one is the first of .text_twocam.
static bool SEAM_MIX_TEXT __attribute__((used, no_reorder)) seamLossless(const SeamCopy* k, const SeamRings* g, int32_t* bx, int32_t* by, uint8_t* bf) {
    int32_t tileW = k->page->tileW, tileH = k->page->tileH, blocksW = tileW >> 3;
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            uint8_t f = g->formats[l][m];
            if (k->data[l][m] == nullptr || f == k->format) continue;
            uint32_t block = 64u * seamBpp(f);
            for (int32_t v = g->ly[l][0] >> 3; g->ly[l][1] >> 3 >= v; v++) {
                for (int32_t u = g->lx[m][0] >> 3; g->lx[m][1] >> 3 >= u; u++) {
                    const uint8_t* b = (const uint8_t*) k->data[l][m] + ((uint32_t) v * (uint32_t) blocksW + (uint32_t) u) * block;
                    for (uint32_t i = 0; 64u > i; i++) {
                        uint32_t c = seamTexel(f, b, i);
                        if (seamTexel16(k->format, seamNarrow(k->format, c)) == c) continue;
                        // The Z order's bits: x0 y0 x1 y1 x2 y2 (ctr_texture_pack.c's mortonOffset).
                        *bx = (k->tx0 + m) * tileW + u * 8 + (int32_t) ((i & 1u) | (i >> 1 & 2u) | (i >> 2 & 4u));
                        *by = (k->ty0 + l) * tileH + v * 8 + (int32_t) ((i >> 1 & 1u) | (i >> 2 & 2u) | (i >> 3 & 4u));
                        *bf = f;
                        return false;
                    }
                }
            }
        }
    }
    return true;
}

// Whether every texel a draw from k can read of its converted parts (those of tiles whose format isn't the copy's)
// reads back exactly in the copy's format: each part's ring as seamLayout makes it before widening it to blocks, the
// part with the texel before it and the one after it where the tile has them ("Mixed copies" says why no draw reads
// further). On the first that doesn't, row by row, (*bx, *by) is its page texel and *bf its tile's format.
static bool SEAM_HALO_TEXT seamLosslessRing(const SeamCopy* k, const SeamRings* g, int32_t* bx, int32_t* by, uint8_t* bf) {
    int32_t tileW = k->page->tileW, tileH = k->page->tileH, blocksW = tileW >> 3;
    for (int32_t l = 0; k->nty > l; l++) {
        int32_t sy = (k->ty0 + l) * tileH, ya = k->y0 > sy ? k->y0 - sy : 0, yb = k->y1 < sy + tileH ? k->y1 - sy : tileH;
        int32_t y0 = 0 < ya ? ya - 1 : 0, y1 = tileH > yb ? yb : tileH - 1;
        for (int32_t m = 0; k->ntx > m; m++) {
            uint8_t f = g->formats[l][m];
            if (k->data[l][m] == nullptr || f == k->format) continue;
            int32_t sx = (k->tx0 + m) * tileW, xa = k->x0 > sx ? k->x0 - sx : 0, xb = k->x1 < sx + tileW ? k->x1 - sx : tileW;
            int32_t x0 = 0 < xa ? xa - 1 : 0, x1 = tileW > xb ? xb : tileW - 1;
            uint32_t block = 64u * seamBpp(f);
            for (int32_t y = y0; y1 >= y; y++) {
                for (int32_t x = x0; x1 >= x; x++) {
                    const uint8_t* b = (const uint8_t*) k->data[l][m] + ((uint32_t) (y >> 3) * (uint32_t) blocksW + (uint32_t) (x >> 3)) * block;
                    // The Z order's bits: x0 y0 x1 y1 x2 y2 (ctr_texture_pack.c's mortonOffset).
                    uint32_t i = (uint32_t) ((x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3);
                    uint32_t c = seamTexel(f, b, i);
                    if (seamTexel16(k->format, seamNarrow(k->format, c)) == c) continue;
                    *bx = sx + x;
                    *by = sy + y;
                    *bf = f;
                    return false;
                }
            }
        }
    }
    return true;
}

// The bytes of k's converted parts' blocks, 128 a block (seamStage's staging); 0 when it converts none (not mixed).
static uint32_t SEAM_MIX_TEXT seamStageBytes(const SeamCopy* k, const SeamRings* g) {
    uint32_t bytes = 0;
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            if (k->data[l][m] == nullptr || g->formats[l][m] == k->format) continue;
            bytes += (uint32_t) (((g->lx[m][1] >> 3) - (g->lx[m][0] >> 3) + 1) * ((g->ly[l][1] >> 3) - (g->ly[l][0] >> 3) + 1)) * 128u;
        }
    }
    return bytes;
}

// Whether `bytes` more can be staged now: the buffer is free again once the GPU is done with what was sealed in it.
static bool SEAM_MIX_TEXT seamStageRoom(uint32_t bytes) {
    if (seamStaging.sealed && (!CtrGpu_busy() || 0 <= (int32_t) (CtrGpu_completions() - seamStaging.due))) {
        seamStaging.used = 0;
        seamStaging.sealed = false;
    }
    return !seamStaging.sealed && SEAM_STAGE_MAX - seamStaging.used >= bytes;
}

// At a frame's start, after the frame before went to the GPU: what it staged is done at the count now due.
static void SEAM_MIX_TEXT seamStageSeal(void) {
    if (seamStaging.used == 0 || seamStaging.sealed) return;
    seamStaging.due = CtrGpu_completionDue();
    seamStaging.sealed = true;
}

// k's converted parts (bytes: seamStageBytes) in the staging buffer after what this frame staged, part after part in
// seamFill's order, each its blocks row by row as seamFill's GX copies read them, then flushed; g->staging is where
// they start. False, with nothing written, when the buffer can't be had or they don't fit (seamStageRoom). Nothing
// to convert: nothing staged.
static bool SEAM_MIX_TEXT seamStage(const SeamCopy* k, SeamRings* g, uint32_t bytes) {
    int32_t blocksW = k->page->tileW >> 3;
    g->staging = nullptr;
    if (bytes == 0) return true;
    if (!seamStageRoom(bytes)) return false;
    // Keep the locked allocation and audio retry, but skip heap relief: it can evict the captured donors.
    if (seamStaging.buf == nullptr) seamStaging.buf = CtrMemory_linearAllocOnce(SEAM_STAGE_MAX);
    if (seamStaging.buf == nullptr) return false;
    uint16_t* out = (uint16_t*) (seamStaging.buf + seamStaging.used);
    g->staging = out;
    for (int32_t l = 0; k->nty > l; l++) {
        for (int32_t m = 0; k->ntx > m; m++) {
            uint8_t f = g->formats[l][m];
            if (k->data[l][m] == nullptr || f == k->format) continue;
            uint32_t block = 64u * seamBpp(f);
            for (int32_t v = g->ly[l][0] >> 3; g->ly[l][1] >> 3 >= v; v++) {
                for (int32_t u = g->lx[m][0] >> 3; g->lx[m][1] >> 3 >= u; u++) {
                    const uint8_t* b = (const uint8_t*) k->data[l][m] + ((uint32_t) v * (uint32_t) blocksW + (uint32_t) u) * block;
                    for (uint32_t i = 0; 64u > i; i++) *out++ = seamNarrow(k->format, seamTexel(f, b, i));
                }
            }
        }
    }
    GSPGPU_FlushDataCache(g->staging, bytes);
    seamStaging.used += bytes;
    return true;
}

// The buffer goes with the copies' owner (CtrSeam_destroy); linearFree holds it until the GPU is done.
static void SEAM_MIX_TEXT seamStageDrop(void) {
    if (seamStaging.buf != nullptr) linearFree(seamStaging.buf);
    memset(&seamStaging, 0, sizeof(seamStaging));
}

// A mixed copy's checks, cheapest first: room in the staging buffer, then the proof, charged to the frame's builds and
// fill as the copy would be (seamBuild's seamMayBuild found they fit) before it reads a texel. SEAM_MIXED_OK, or why
// not: SEAM_MIXED_ROOM (nothing read or charged) or SEAM_MIXED_LOSSY with the first texel that isn't exact.
enum { SEAM_MIXED_OK, SEAM_MIXED_ROOM, SEAM_MIXED_LOSSY };
static int SEAM_MIX_TEXT seamMixedCheck(const SeamCopy* k, const SeamRings* g, uint32_t staged, int32_t* bx, int32_t* by, uint8_t* bf) {
    if (!seamStageRoom(staged)) return SEAM_MIXED_ROOM;
    store.buildsInFrame++;
    store.fillInFrame += g->fill;
    return seamLosslessRing(k, g, bx, by, bf) ? SEAM_MIXED_OK : SEAM_MIXED_LOSSY;
}
#endif

// k's page, texels, tiles, format and tile texels for a copy of page texels [x0, x1) x [y0, y1), and its parts' rings:
// false when no copy can hold them.

// Whether this frame may make another copy, copying fill bytes of blocks.

// VRAM for a copy could not be had: its region waits, and every region a while.

// A new copy of page texels [x0, x1) x [y0, y1), counted by `ask`, or nullptr if it can't be had.

// The least whole number at or above f.
static inline __attribute__((always_inline)) int32_t seamCeil(float f) {
    int32_t i = (int32_t) f;
    return (float) i < f ? i + 1 : i;
}

static bool SEAM_TEXT seamMayBuild(uint32_t frame, uint32_t fill) {
    if (store.buildFrame != frame) {
        store.buildFrame = frame;
        store.buildsInFrame = 0;
        store.fillInFrame = 0;
    }
    return SEAM_BUILDS_PER_FRAME > store.buildsInFrame && SEAM_FILL_MAX >= store.fillInFrame + fill;
}

static void SEAM_TEXT seamFailed(SeamAsk* ask, uint32_t frame) {
    ask->until = frame + SEAM_RETRY_FRAMES;
    store.failUntil = frame + SEAM_FAIL_FRAMES;
    store.failed++;
}

#define SEAM_PLAN
#include "z_seamcopy_variant.inc"
#undef SEAM_PLAN

static void SEAM_TEXT seamFree(SeamCopy* k) {
    C3D_TexDelete(&k->tex);
    store.bytes -= k->bytes;
    CtrSeam_drawn.held = store.bytes;
    store.freed++;
    k->page = nullptr;
}

// Frees every copy, and forgets what was counted and timed: those frames are the owner's, and the next owner counts its
// own.
static void SEAM_TEXT seamDrain(void) {
    for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
        SeamCopy* c = &store.slots[i];
        if (c->page == nullptr) continue;
        C3D_TexDelete(&c->tex);
        store.bytes -= c->bytes;
        store.freed++;
        c->page = nullptr;
    }
    memset(store.asks, 0, sizeof(store.asks));
    memset(CtrSeam_drawn.seen, 0, sizeof(CtrSeam_drawn.seen));
    memset(CtrSeam_drawn.noFit, 0, sizeof(CtrSeam_drawn.noFit));
    CtrSeam_drawn.seenNow = nullptr;
    CtrSeam_drawn.held = 0;
    store.coolPage = nullptr;
    store.coolUntil = 0;
    store.failUntil = 0;
    store.buildFrame = 0;
    store.buildsInFrame = 0;
    store.fillInFrame = 0;
    store.cache = nullptr;
}

#define SEAM_CONSTRUCT
#include "z_seamcopy_variant.inc"
#undef SEAM_CONSTRUCT

#ifdef CTRPORT_TWOCAM
// Keep the retained lookup's call slots while the camera versions are emitted at the end of this unit.
extern bool seamCurrentSlot(const SeamCopy* k) __asm__("seamCurrentCamera");
extern bool seamFitsSlot(const CtrPage* page, int32_t x0, int32_t y0, int32_t x1, int32_t y1) __asm__("seamFitsCamera");
extern SeamCopy* seamBuildSlot(CtrTextureCache* cache, CtrPage* page, uint32_t frame, int32_t x0, int32_t y0,
                              int32_t x1, int32_t y1, SeamAsk* ask) __asm__("seamBuildCamera");
#else
#define seamCurrentSlot seamCurrent
#define seamFitsSlot seamFits
#define seamBuildSlot seamBuild
#endif

SeamCopy* SEAM_TEXT CtrSeam_lookup(CtrTextureCache* cache, CtrPage* page, uint32_t frame, float fx0, float fy0, float fx1, float fy1) {
    uint32_t* seen = CtrSeam_drawn.seenNow;
    CtrSeam_drawn.seenNow = nullptr;
    if (cache != store.cache || page == nullptr || page < cache->pages || page >= cache->pages + cache->pageCount ||
        !page->layoutKnown || (page->tilesX == 1 && page->tilesY == 1))
        return nullptr;
    // The texels rounded out (truncating is flooring here, and a texel bound is past the page's edge when its ceiling is).
    if (0.0f > fx0 || 0.0f > fy0 || fx1 > (float) page->width || fy1 > (float) page->height) return nullptr;
    int32_t x0 = (int32_t) fx0, y0 = (int32_t) fy0, x1 = seamCeil(fx1), y1 = seamCeil(fy1);
    if (x0 >= x1 || y0 >= y1) return nullptr;
    SeamCopy* c = nullptr;
    for (int32_t i = 0; CTR_SEAM_SLOTS > i && c == nullptr; i++) {
        SeamCopy* s = &store.slots[i];
        if (s->page != page || s->stale || x0 < s->x0 || y0 < s->y0 || x1 > s->x1 || y1 > s->y1) continue;
        if (!seamCurrentSlot(s)) {
            s->stale = true;
            continue;
        }
        c = s;
    }
    if (c == nullptr) {
        if (!seamFitsSlot(page, x0, y0, x1, y1)) {
            if (seen != nullptr) {
                uint32_t key = CtrSeam_drawn.keyNow;
                uint32_t i = (key * 0x9e3779b1u) >> CTR_SEAM_NOFIT_SHIFT;
                CtrSeam_drawn.noFit[i].key = key;
                CtrSeam_drawn.noFit[i].frame = frame;
            }
            return nullptr;
        }
        SeamAsk* ask = seamAsk(page, frame, x0, y0, x1, y1);
        // CtrSeam_demand let the draw before it go uncounted.
        if (seen != nullptr && ask->count == 1u) ask->count = 2u;
        if ((int32_t) (ask->until - frame) > 0 || (int32_t) (store.failUntil - frame) > 0) {
            // Nothing changes that in this frame.
            if (seen != nullptr) *seen ^= 1u;
            return nullptr;
        }
#ifdef CTRPORT_DRAWPATH
        if (SEAM_STEADY_FRAMES > ask->runs) {
            // Not asked for in enough frames running yet: nothing changes that in this frame.
            if (seen != nullptr) *seen ^= 1u;
            store.unsteady++;
            return nullptr;
        }
#endif
        return ask->need > ask->count ? nullptr : seamBuildSlot(cache, page, frame, x0, y0, x1, y1, ask);
    }
    c->usedFrame = frame;
    if (c->hitsFrame != frame) {
        c->hitsLast = c->hitsFrame + 1u == frame ? c->hitsNow : 0u;
        c->hitsNow = 0;
        c->hitsFrame = frame;
    }
    c->hitsNow++;
    store.hits++;
    return c;
}

bool SEAM_TEXT CtrSeam_covered(int32_t x, int32_t y) {
    for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
        const SeamCopy* s = &store.slots[i];
        if (s->page != nullptr && x >= s->x0 && y >= s->y0 && x < s->x1 && y < s->y1) return true;
    }
    return false;
}

#define SEAM_FRAME
#include "z_seamcopy_variant.inc"
#undef SEAM_FRAME

#undef SEAM_CAPTURED_FORMAT
#undef SEAM_RINGS
#undef SEAM_VARIANT_TEXT
#undef SEAM_CAMERA

#ifdef CTRPORT_DRAWPATH
static const char seamSteadyFmt[] SEAM_RO = "Seam copies at the room's end: %lu made, %lu lookups not yet steady, %lu refused\n";
#endif

void SEAM_TEXT CtrSeam_prefetchRoom(CtrTextureCache* cache, Runner* runner) {
#ifdef CTRPORT_DRAWPATH
    logInfo(seamSteadyFmt, (unsigned long) store.builds, (unsigned long) store.unsteady, (unsigned long) store.refused);
#endif
    if (store.cache == cache && store.bytes != 0) {
        seamDrain();
        store.cache = cache;
        logInfo(seamNoneFmt, (unsigned long) cache->frame, (unsigned long) store.builds, (unsigned long) store.freed, (unsigned long) store.refused,
                (unsigned long) store.failed);
    }
    CtrTextures_prefetchRoom(cache, runner);
}

#ifdef CTRPORT_TWOCAM
extern void seamDestroyCache(CtrTextureCache* cache) __asm__("seamDestroyCamera");
#else
#define seamDestroyCache __real_CtrTextures_destroy
#endif

void SEAM_TEXT CtrSeam_destroy(CtrTextureCache* cache) {
    if (store.cache == cache) seamDrain();
    seamDestroyCache(cache);
}

void SEAM_TEXT CtrSeam_vramWanted(void) {
    for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) store.slots[i].stale = true;
}

bool SEAM_TEXT CtrSeam_texInit(C3D_Tex* tex, C3D_TexCube* cube, C3D_TexInitParams p) {
    bool made = __real_C3D_TexInitWithParams(tex, cube, p);
    if (!made && p.onVram) CtrSeam_vramWanted();
    return made;
}

C3D_RenderTarget* SEAM_TEXT CtrSeam_renderTarget(int width, int height, GPU_COLORBUF colorFmt, C3D_DEPTHTYPE depthFmt) {
    CtrSeam_vramWanted();
    return __real_C3D_RenderTargetCreate(width, height, colorFmt, depthFmt);
}

uint32_t SEAM_TEXT CtrSeam_peakBytes(void) {
    return store.peakBytes;
}
#endif

// layout (z_layout.c, dsplan R10): every copy freed at once, when the options menu's layout change needs both screen
// targets and they don't fit: the copies are a cache, given up before the change can fail. The caller has waited for
// the GPU. Appended, in layout's late section; nothing above calls it.
#if defined(ENABLE_WAD16) && !defined(CTRPORT_SMART_NO_DIRECT) && !defined(CTRPORT_SEAM_OFF)
__attribute__((noinline, noclone, section(".text_layout"))) uint32_t CtrSeam_dropAll(void) {
    uint32_t bytes = store.bytes;
    for (int32_t i = 0; CTR_SEAM_SLOTS > i; i++) {
        if (store.slots[i].page != nullptr) seamFree(&store.slots[i]);
    }
    return bytes - store.bytes;
}
#endif

#if defined(ENABLE_WAD16) && !defined(CTRPORT_SMART_NO_DIRECT) && !defined(CTRPORT_SEAM_OFF) && defined(CTRPORT_TWOCAM)
// The camera constructor owns all publications in this build, even when mixed copies are disabled.
#define SEAM_CAMERA 1
#define SEAM_VARIANT_TEXT SEAM_MIX_TEXT __attribute__((used))
#define SEAM_RINGS SeamRings
#define SEAM_CAPTURED_FORMAT CTR_SEAM_TILE_FORMAT(k, formats, l, m)
#define seamCurrent seamCurrentMixed
#define seamFits seamFitsCamera
#define seamLayout seamLayoutCamera
#define seamFill seamFillCamera
#define seamBuild seamBuildCamera
#define CtrSeam_beginFrame CtrSeam_beginFrameCamera
#include "z_seamcopy_variant.inc"
#undef CtrSeam_beginFrame
#undef seamBuild
#undef seamFill
#undef seamLayout
#undef seamFits
#undef seamCurrent
#undef SEAM_CAPTURED_FORMAT
#undef SEAM_RINGS
#undef SEAM_VARIANT_TEXT
#undef SEAM_CAMERA

extern bool seamCheckMixed(const SeamCopy* k) __asm__("seamCurrentMixed");

static bool SEAM_MIX_TEXT __attribute__((used)) seamCurrentCamera(const SeamCopy* k) {
    if (seamSlotMixed[k->slot]) return seamCheckMixed(k);
    return seamCurrent(k);
}

static void SEAM_MIX_TEXT __attribute__((used)) seamDestroyCamera(CtrTextureCache* cache) {
    seamStageDrop();
    __real_CtrTextures_destroy(cache);
}
#endif
