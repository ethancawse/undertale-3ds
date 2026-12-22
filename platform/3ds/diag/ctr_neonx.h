// Neon-X / Neon-H: multi-arm Split rendering architecture (lab, -pt and release forms, plain-s).
// On by default in every two-camera Split build (CtrNeonX_mask = NX_DEFAULT_MASK). The lab and -pt forms read
// --ini/settings.ini compose_neonx=<bitmask> (0 = the cameras' stock path, 117 = Arch3b baseline); the release form
// (CTRPORT_M0B_T1) reads no lab key (ctr_m0b.inc, "Lab keys in a release"), so it runs NX_DEFAULT_MASK as built.
#ifndef CTR_NEONX_H
#define CTR_NEONX_H

#include <stdbool.h>
#include <stdint.h>

#include "renderer.h"
#include "twocam/twocam.h"

#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
#define NEONX_ACTIVE 1

enum {
    // Neon-X Arch3b bits (0..7; default Arch3b baseline = 117 = 0x75)
    NX_OBS_UNBLOCK  = 1u << 0,  // 1: allow camera route on observer scenes (Omega r294, G91, etc.)
    NX_INKFREE      = 1u << 1,  // 2: force TWOCAM_LAB_INKFREE
    NX_OBJ_PERSIST  = 1u << 2,  // 4: persistent flat objIndex -> rule table across frames
    NX_ZERO_SPECIAL = 1u << 3,  // 8: ceiling arm - ignore drawHookOn, route every draw to base cameras
    NX_DEFER_2PASS  = 1u << 4,  // 16: full-frame deferred draw buffer + separate Top / Bottom replay passes
    NX_FAST_EMIT    = 1u << 5,  // 32: tight L1I-resident direct quad emitter + per-camera frustum cull
    NX_FAST_SMART   = 1u << 6,  // 64: fine clean sprites on the fast batch as the stock smart path draws them (nxFineSprite)
    NX_STAT_LOG     = 1u << 7,  // 128: count per-draw stats during timing (keep 0 for clean timing)

    // Neon-H structural bits (8..16; 0 = exact behaviour without them, in the same package)
    NH_STRIP_BATCH  = 1u << 8,  // 256: tile-column batch reflected (ys<0) strips + defer fadeMixed strips
    NH_RULE_V2      = 1u << 9,  // 512: 2-level (topoGen site->place, geomGen placeMap[32]) cache for ALL draw ops
    NH_TPAG_PICA    = 1u << 10, // 1024: 512-slot persistent NxTpagFast (0 FDIVS, physAddr) + inline PICA200 flush
    NH_BUCKETS      = 1u << 11, // 2048: per-camera/panel uint16_t cmd index buckets (skip pre-scan & cross-panel scan)
    NH_DEFER_FADE   = 1u << 12, // 4096: defer fadeMixed draws as per-alpha-group NxCmds (no sync flush)
    NH_FAST_TEXTLN  = 1u << 13, // 8192: inline upright ASCII bitmap text & line quad emission inside NxFast
    NH_UTK_WAVER    = 1u << 14, // 16384: R19 Split waving-rows batcher (G91 melt, G47; CtrM0b_utkWaverSplit). Bit 14 was R10's NH_RUNNER_OPT, never ported
    NH_PROF         = 1u << 15, // 32768: per-subphase tick + ARM11 PMU + worst-frame & top-offender profiler
    NH_PROF_L1D     = 1u << 16, // 65536: with NH_PROF, count L1D read/write misses (11, 13) instead of inst/L1I (8, 0)

    // Neon-H structural bits (17..24; all off => exact behaviour without them, in the same package)
    NH_PICA_ALL     = 1u << 17, // 131072: 256-slot tex->phys cache -> ~99% direct 42-word PICA200 flushes + inline blend + skip sym
    NH_RULE_V3      = 1u << 18, // 262144: eager placeMap[32] + direct resId resolver cache (all call kinds, COVER, CALL_BOUNDS, INST_Y, LATCH)
    NH_DEFER_ROUTE  = 1u << 19, // 524288: defer routed sprites (0-piece drop, COMPOSE_PIECE_REPEAT -> STRIPS, plain/fractional TRANSLATE)
    NH_DEFER_GROUP  = 1u << 20, // 1048576: exact offscreen group-fade replay into g->target via NxFast + unified projection
    NH_DEFER_LINGER = 1u << 21, // 2097152: R5 defer m0bLingerSprite copies into nx->cmds[] (reuses dropped NH_GROUP_FLAT)
    NH_STRIP_V2     = 1u << 22, // 4194304: strip X+Y cull, viewport source clamp, paired mirror batch, disjoint X/Y, alphaTest>0, 1-pass reflect
    NH_NO_KICK      = 1u << 23, // 8388608: ablation - skip m0bTcKickEnd mid-frame whole-heap flush
    NH_REPLAY_V4    = 1u << 24, // 16777216: R4 singleTop/Bot custom-cam fast path + botSkip cross-panel cull + 2-stage PLD

    // Neon-H structural bits (25..28; all off => exact behaviour without them, in the same package)
    NH_BATCH_V2     = 1u << 25, // 33554432: rotated + multi-tile nxReplayPlainBatch w/ precomputed tile slices
    NH_TPAG_V2      = 1u << 26, // 67108864: CL0 cull-before-validate + per-replay validGen TPAG fast path
    NH_RULE_V3B     = 1u << 27, // 134217728: else:next in Compose_specRuleEx + covering-rect group/cache + exact strip marginY
    NH_TEXT_SNAP    = 1u << 28, // 268435456: exact 1x/line snapText grid/tie snap in nhReplayTextFast (cached in NxFontSlot)

    // Neon-H structural bits (29..30 + bit 24; all off => exact behaviour without them; stays <= INT32_MAX for %d)
    NH_SPRITE_SNAP  = 1u << 29, // 536870912: exact inline gridSnapQuad (+ drawSymmetric) in all +32 fast sprite emitters
    NH_EXC_FIX      = 1u << 30, // 1073741824: fix excursion q.kind/q.ends/excHand + fast TWOCAM_RULE_EXCURSION sprite path
    NX_MASK_MAX     = 0x7FFFFFFFu,
    // The mask every build starts with: 117 (1+4+16+32+64), 256..8192, PICA_ALL, RULE_V3, DEFER_ROUTE,
    // DEFER_GROUP, STRIP_V2, BATCH_V2, TPAG_V2, RULE_V3B and TEXT_SNAP (509493109 up to here),
    // and DEFER_LINGER, NO_KICK, REPLAY_V4,
    // SPRITE_SNAP and EXC_FIX = 2147368821 (0x7FFE3F75), plus UTK_WAVER = 2147385205 (0x7FFE7F75). Off: 2
    // (ink-free), 8 (zero-special ceiling), 128 (stat log) and the profiler bits.
    NX_DEFAULT_MASK = NX_OBS_UNBLOCK | NX_OBJ_PERSIST | NX_DEFER_2PASS | NX_FAST_EMIT | NX_FAST_SMART |
                      NH_STRIP_BATCH | NH_RULE_V2 | NH_TPAG_PICA | NH_BUCKETS | NH_DEFER_FADE | NH_FAST_TEXTLN |
                      NH_UTK_WAVER | NH_PICA_ALL | NH_RULE_V3 | NH_DEFER_ROUTE | NH_DEFER_GROUP | NH_STRIP_V2 |
                      NH_BATCH_V2 | NH_TPAG_V2 | NH_RULE_V3B | NH_TEXT_SNAP |
                      NH_DEFER_LINGER | NH_NO_KICK | NH_REPLAY_V4 | NH_SPRITE_SNAP | NH_EXC_FIX,
};

enum {
    NX_MAX_CMDS       = 2048,
    NX_MAX_AUX        = 24576,
    NX_MAX_TEXT       = 8192,
    NX_MAX_EXTRA_CAMS = 128,
    NX_MAX_CUSTOM_SET = 64,
    NX_MAX_OBJS       = 2048,
    NX_MAX_SITE_SLOTS = 1024, // power of 2 direct-mapped (obj, siteKey) table for non-OBJWIDE & non-sprite rules
    NX_MAX_RULE_CUST  = 64,   // pooled custom camera sets for rule cache
    NX_TPAG_SLOTS     = 512,  // power of 2 persistent direct-mapped TPAG + PICA200 register cache
    NX_TEX_PHYS_SLOTS = 256,  // power of 2 direct-mapped C3D_Tex data -> physWord cache (NH_PICA_ALL)
    NX_FONT_SLOTS     = 8,    // tiny cache for bitmap font smart-filter decision
    NX_FAN_MAX        = 64,   // a recorded fan's most points (nxDrawTriangleFan; nhReplayTrifanShifted's copy)
    NX_BUCKETS_N      = TWOCAM_MAX + 3, // 0..TWOCAM_MAX-1 per base cam, +0=TOP all, +1=BOTTOM all, +2=GROUP target
    NX_BUCKET_GROUP   = TWOCAM_MAX + 2,
};

enum {
    NX_OP_NONE = 0,
    NX_OP_SPRITE,       // tpag, color, a=x, b=y, c=ox, d=oy, e=xs, f=ys, g=ang, h=alpha (NX_SPRITE_* flags)
    NX_OP_SPRITE_PART,  // tpag, color, a=x, b=y, c=xs, d=ys, e=ang, h=alpha, u0=auxOff (sx,sy,sw,sh,px,py)
    NX_OP_SPRITE_PARTC, // tpag, u0=auxOff (sx,sy,sw,sh,px,py,c1..c4 as float bits), a=x, b=y, c=xs, d=ys, e=ang, h=alpha
    NX_OP_SPRITE_POS,   // tpag, u0=auxOff (x1,y1,x2,y2,x3,y3,x4,y4), h=alpha
    NX_OP_RECT,         // color, flags=outline (1) | NX_RECT_KEEPS, a=x1, b=y1, c=x2, d=y2, h=alpha
    NX_OP_RECT_COLOR,   // flags=outline, u0=auxOff (c1..c4 bits), a=x1, b=y1, c=x2, d=y2, h=alpha
    NX_OP_FILL_PANEL,   // mask=authored panel bits (not camera indices), color, h=call alpha
    NX_OP_LINE,         // color, a=x1, b=y1, c=x2, d=y2, e=width, h=alpha
    NX_OP_LINE_COLOR,   // color=c1, tpag=(int32_t)c2, a=x1, b=y1, c=x2, d=y2, e=width, h=alpha
    NX_OP_TRIANGLE,     // flags=outline, u1=auxOff (c1..c3 bits), a=x1, b=y1, c=x2, d=y2, e=x3, f=y3, h=alpha
    NX_OP_TEXT,         // tpag=textOff, color=drawColor, u1=auxOff (font,halign,valign as int bits, drawAlpha), a=x, b=y, c=xs, d=ys, e=ang, f=lineSep;
                        // flags=n in 1..64: a line of n one-glyph strings (textOff, +2, ...), the later ones' x,y,color at aux[u1+4+3k]; NX_TEXT_BOOK below
    NX_OP_TEXT_COLOR,   // tpag=textOff, flags=isUI, u1=auxOff (font,halign,valign,c1,c2,c3,c4), a=x, b=y, c=xs, d=ys, e=ang, f=lineSep, h=alpha
    NX_OP_PLAIN_BATCH,  // tpag, color, u0=xyOff, u1=count, a=ox, b=oy, c=xs, d=ys, e=ang, h=alpha
    NX_OP_STRIPS,       // tpag, color, flags: 1=disjoint ys>0, 2=batched incl. ys<0, u0=auxOff (n*8 floats), u1=n, h=alpha
    NX_OP_TRIFAN,       // color=cc, tpag=(int32_t)ec, a=cx, b=cy, u0=auxOff (xs[n], ys[n]), u1=n, h=alpha
    NX_OP_GROUP_SHOW,   // mask=copy panel cam (0x80|custom), a=srcX0, b=srcY0, c=srcX1, d=srcY1 (PC px), h=alpha (0..1)
    NX_OP_SPRITE_SNAP,  // as NX_OP_SPRITE, flags: 1=rotated | axes << 1, u0=auxOff (the owner's x, y at the draw, ys, ang):
                        // a bone piece's draw, which bonepulse moves to each panel's grid from its owner's place (nxBoneSnapAt)
    NX_OP_PART_SNAP,    // as NX_OP_SPRITE_PART, flags: 1=rotated | axes << 1, u0=auxOff
                        // (sx,sy,sw,sh,px,py,ownerX,ownerY, inkLeft,inkTop,inkRight,inkBottom in PC pixels)
    NX_OP_RECT_SNAP,    // as NX_OP_RECT, u0=auxOff (the owner's x, y at the draw), u1=axes: a bone piece's rectangle (a
                        // bone's shaft), moved as its sprites (nxBoneSnapAt), then replayed as NX_OP_RECT
    NX_OP_TILE_RUN,     // tpag, color, u0=auxOff (u1 * 4 words: sx|sy<<16, sw|sh<<16, x, y), u1=count, h=alpha (1x upright scenery run)
    NX_OP_GLYPHS,       // u0=auxOff, u1=atlas glyph count: one Smalltext call laid out at its Draw (nhGlyphText)
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    NX_OP_NATIVE_REPEAT, // tpag, color, a=left, b=y, c=xs, d=ys, u1=span count, h=alpha
    NX_OP_VINE_EXT,      // tpag, color, a=x, b=y, c=ox, d=oy, e=ang, u0=Bottom parts (bit j, 1..k), u1=k, h=alpha
#endif
    // State ops (mask ignored, tracked lazily per pass)
    NX_OP_STATE_FIRST,
    NX_OP_BLEND_MODE = NX_OP_STATE_FIRST, // tpag=mode
    NX_OP_BLEND_EXT,                      // tpag=sfactor, color=dfactor, u0=sfactorA, u1=dfactorA
    NX_OP_BLEND_ENABLE,                   // flags=enable
    NX_OP_TEX_FILTER,                     // flags=enable
    NX_OP_ALPHA_TEST,                     // flags=enable
    NX_OP_ALPHA_REF,                      // flags=ref
    NX_OP_COLOR_WRITE,                    // flags=r|g<<1|b<<2|a<<3
    NX_OP_FOG,                            // flags=enable, color=fogColor
    NX_OP_MATRIX,                         // tpag=matrixType, u0=auxOff (16 floats)
    // Magic: Crisp's verdict (nhSharpBegin): the item's Smart verdict reads "kept sharp" from SET to the CLOSE after it.
    NX_OP_SHARP_SET,                      // tpag=item, color=verdict saved by replay, u0=back to the run's preceding SET (0 none)
    NX_OP_SHARP_CLOSE,                    // u0=commands back to the run's last SET: each SET's item gets its verdict back
};
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
// Omega's warned strike continued down the Bottom (NX_OP_VINE_EXT, a Bottom camera's copy only; ctr_m0b.inc's M0B_VINE):
// its one frame is NX_VINE_W x NX_VINE_H texels. The stock columns [0, NX_VINE_JOIN), then parts 1..k after them, k - 1
// copies of [NX_VINE_REP, NX_VINE_JOIN) and last [NX_VINE_REP, NX_VINE_W) (the last copy and the stock tip, one span),
// end to end along the strike's axis.
enum { NX_VINE_W = 511, NX_VINE_H = 33, NX_VINE_JOIN = 397, NX_VINE_REP = 341, NX_VINE_KMAX = 16 };
#endif
// NX_OP_SPRITE flags: rotated; a battle button from its Smalltext atlas; a draw BoxEdge leaves unchanged;
// or replay through the admitted sprite terminal instead of the fast quad emitter (may also be rotated).
enum { NX_SPRITE_ROTATED = 1u, NX_SPRITE_ART = 2u, NX_SPRITE_KEEP_BOXEDGE = 4u, NX_SPRITE_TERMINAL = 8u };
_Static_assert((NX_SPRITE_TERMINAL & (NX_SPRITE_ROTATED | NX_SPRITE_ART | NX_SPRITE_KEEP_BOXEDGE)) == 0u,
               "Terminal sprite flag must not overlap rotated, art or BoxEdge");
// Both copies of an admitted Magic strike carry its draw-time plain Smart verdict, not a new texture filter.
enum { NX_VINE_CRISP = 16u };
uint32_t CtrNeonX_vineStrip(struct Renderer* renderer, int32_t item, bool newFight);
// NX_OP_TEXT flags: 0 a plain string; 1..NX_TEXT_GLYPHS_MOST a writer's line of that many positioned glyphs
// (nxTextGlyph joins while the count is under it); NX_TEXT_BOOK one of Omega's authored Book words (nxTextMark), a plain
// string whose real Top cameras take the stock text layout inside the fast batch (nhReplayTextFast). Never a glyph count.
enum { NX_TEXT_GLYPHS_MOST = 64u, NX_TEXT_BOOK = 0x80u };
_Static_assert(NX_TEXT_BOOK > NX_TEXT_GLYPHS_MOST && NX_TEXT_BOOK <= 0xFFu, "Book mark must not be a glyph count");
#define NX_TEXT_GLYPH_LINE(n) ((n) > 1u && (n) <= NX_TEXT_GLYPHS_MOST)

typedef struct {
    uint8_t  op;
    uint8_t  mask;      // bitmask of pair.cam[]; if 0x80 set, uses customSet[customIdx]
    uint8_t  flags;
    uint8_t  customIdx;
    int32_t  tpag;
    uint32_t color;
    float    a, b, c, d, e;
    union { float f; uint32_t u0; };
    union { float g; uint32_t u1; };
    float    h;
} NxCmd;

// An NX_OP_GLYPHS record after Smalltext_drawTexture's frame-skip test: x, y, colour bits, alpha, sx, sy, sw, sh,
// then the atlas texture's address (Smalltext owns it for the life of the program).
#define NX_PTR_FLOATS ((uint32_t) ((sizeof(void*) + sizeof(float) - 1u) / sizeof(float)))
#define NX_GLYPH_FLOATS (8u + NX_PTR_FLOATS)
// Reserve one record per input byte: both ordinary Smalltext and the HUD emit at most one atlas glyph per byte.
typedef struct NxGlyphSink {
    float*   rec;
    uint32_t n;
} NxGlyphSink;
extern NxGlyphSink* CtrNeonX_glyphSink;
// NX_OP_GLYPHS flags are the admitted corner-put mask (bit zero for a one-camera custom set).
// Whether every camera of `mask` puts a text of ink `ink` and PC-pixel bounds `b` (none: 0) by its viewport's corner
// alone, inside its target: the replay's camera put is then the stock set's, and its CPU projection and grid the
// game's. *in names the dual cameras whose corner puts its ink picked.
bool CtrNeonX_glyphPuts(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b, uint8_t* in);
// Whether one moved or clipped camera `c` (nhGlyphMoved) puts a text as above: on, a corner put inside its target.
bool CtrNeonX_glyphPutCam(Renderer* renderer, const TwoCamCamera* c, uint32_t ink, const float* b, uint8_t* in);

#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
enum { NX_STRIKE_FIRST = 3, NX_STRIKE_PERIOD = 168, NX_STRIKE_W = 30, NX_STRIKE_H = 200, NX_STRIKE_MAX_SPANS = 4 };
typedef __typeof__(((RendererVtable*) 0)->drawSpritePart) NxRepeatPart;

// One recorded command and camera bind. Each span uses the ordinary native Part raster, including fractional axes.
static inline void nxReplayNativeRepeat(Renderer* r, NxRepeatPart part, const NxCmd* cmd) {
    int row = NX_STRIKE_FIRST;
    float height = NX_STRIKE_H - NX_STRIKE_FIRST;
    for (uint32_t n = cmd->u1; n != 0; n--, row -= NX_STRIKE_PERIOD) {
        part(r, cmd->tpag, 0, NX_STRIKE_FIRST, NX_STRIKE_W, height, cmd->a, cmd->b + row * cmd->d,
             cmd->c, cmd->d, 0, 0, 0, cmd->color, cmd->h);
        height = NX_STRIKE_PERIOD;
    }
}
#endif

typedef struct {
    uint8_t first;     // index into extraCams[]
    uint8_t count;     // number of TwoCamCamera entries (1..TWOCAM_MAX)
    uint8_t panelMask; // bit 0 = has TOP, bit 1 = has BOTTOM
    uint8_t singleTop; // extraCams[] index if exactly 1 active TOP cam, 0xFF=none, 0xFE=multi
    uint8_t singleBot; // extraCams[] index if exactly 1 active BOTTOM cam, 0xFF=none, 0xFE=multi
    uint8_t pad[3];
} NxCustomSet;

typedef struct {
    int32_t      blendMode;
    BlendFactors blendFactors;
    bool         blendEnable;
    bool         texFilter;
    bool         alphaTestEnable;
    uint8_t      alphaTestRef;
    uint8_t      colorWriteMask; // bit 0=R, 1=G, 2=B, 3=A
    bool         fogEnable;
    uint8_t      pad[2];
    uint32_t     fogColor;
    Matrix4f     world;
    bool         plainWorld;
    uint8_t      pad2[3];
} NxGpuState;

BlendFactors CtrNeonX_blendModeFactors(int32_t mode);

static inline void nxBlendCommand(NxGpuState* state, const NxCmd* cmd) {
    if (cmd->op == NX_OP_BLEND_EXT) {
        state->blendMode = bm_complex;
        state->blendFactors = (BlendFactors) { cmd->tpag, (int32_t) cmd->color, (int32_t) cmd->u0, (int32_t) cmd->u1 };
    } else {
        state->blendMode = cmd->tpag;
        state->blendFactors = CtrNeonX_blendModeFactors(cmd->tpag);
    }
}

// Persistent direct-mapped TPAG + precomputed PICA200 unit-0 register state (96 B = 3x32 B ARM11 cache lines).
// CL0 (bytes 0..31): everything needed to hit-check & frustum-cull a sprite without touching CL1/CL2/tile/tex!
typedef struct __attribute__((aligned(32))) {
    // CL0 (32 B)
    int32_t  tpag;           // -1 if empty
    uint32_t validGen;       // matches nhTpagGen when tile/tex validated & touched in current replay epoch
    uint8_t  sst;
    uint8_t  symPlain;       // bit 0: confirmed SYM_STATE_PLAIN; bit 1: not a thinrule item (Thinrule's table says no)
    uint8_t  mode;           // 0=unloaded, 1=single-tile fast, 2=multi-tile, 3=empty
    uint8_t  smartOn;
    float    tgtX, tgtY, tgtW, tgtH;
    void*    tex;            // C3D_Tex*
    // CL1 (32 B)
    float    u0, v0, u1, v1;
    uint32_t border, dim, paramNear, paramLin;
    // CL2 (32 B)
    uint32_t lodParam, physWord, fmt;
    float    fineScaleX, fineScaleY; // targetW/sourceW, targetH/sourceH (precomputed once)
    void*    pg;             // CtrPage*
    void*    tile;           // CtrTile*
    void*    texData;        // validated against CtrTextures_drawTex(tile)->data (catches VRAM promotion/evict)
} NxTpagFast;

// nhReplayTextFast's plain-text decision, reset on every camera/state change and pass start (nhResetFontCache).
typedef struct {
    int32_t  fontIdx;
    uint32_t sxBits, syBits; // the nominal font scale
    uint32_t uxBits, vyBits; // the stock transform's actual one-texel extent
    uint8_t  snapText;       // 0=none, 1=lineDelta, 2=gridDeltaOn, 3=glyphTieDelta
    uint8_t  fineMode;       // 0=normal nearest, 1=clean premult fine, 2=clean straight fine
} NxFontSlot;

typedef struct {
    uint64_t tPrep;
    uint64_t tFastSpr;
    uint64_t tFastRect;
    uint64_t tFastPart;
    uint64_t tFastBatch;
    uint64_t tFastStrip;
    uint64_t tFastText;
    uint64_t tFastLine;
    uint64_t tFlush;
    uint64_t tBindCam;
    uint64_t tSlowSpr;
    uint64_t tSlowText;
    uint64_t tSlowOther;
    uint32_t cFlushPica;
    uint32_t cFlushSlow;
    uint32_t cBindHit;
    uint32_t cBindSet;
    uint32_t cTpagHit;
    uint32_t cTpagMiss;
    uint32_t cTextFast;
    uint32_t cTextSlow;
    uint32_t cLineFast;
    uint32_t cLineSlow;
    uint32_t cSlowOp[20];
} NxReplayProf;

// Why a fine clean (or, with NH_ASR_FINE_BLACKEN, ITEM_BLACKEN) draw under NX_FAST_SMART still takes the stock path
// (NxStats.fineWhy). All expected: each is a state the stock path draws itself.
enum {
    NX_FINE_GROUP = 1, // group-fade target: another projection and blend
    NX_FINE_SHAPE,     // not upright at one texel a surface pixel (rotated, scaled): stock's shifted linear quad
    NX_FINE_TILES,     // texels across tiles, or a seam copy
    NX_FINE_OTHER,     // a pattern surface, the pen SOUL's record, the ink box, the blend; ITEM_BLACKEN also another
                       // target than the application surface at native scale, or a texel side stock calls coarse
    NX_FINE_OP,        // a plain batch, sprite part or strips op holding a fine draw
    NX_FINE_ROOM,      // no room for the whole sprite in the open batch: the stock path's asgRoom makes it
    NX_FINE_COPY,      // ITEM_BLACKEN: no resident copy yet (first draw, or its slot given away): smartCleanCopy makes it
    NX_FINE_WHY_N,
};

typedef struct {
    uint32_t mask;
    uint32_t frames;
    uint32_t replays;
    uint32_t replayRefused; // slices CtrNeonX_replay refused before drawing any of them (UNEXPECTED: see replayReady)
    uint32_t syncFlushes;
    uint32_t cmdsTotal;
    uint32_t cmdsMax;
    uint32_t fastSprites;
    uint32_t fastTiles;
    uint32_t culledSprites;
    uint32_t fastRects;
    uint32_t fastParts;
    uint32_t fastBatches;
    uint32_t fastBatchQuads;
    uint32_t fastFlushes;
    uint32_t fallSmart;
    uint32_t fallFine;
    uint32_t fallSym;
    uint32_t fallTile;
    uint32_t fallState;
    uint32_t ruleHits;
    uint32_t ruleMisses;
    uint32_t ruleRebuilds;
    uint32_t repeatCopies;
    uint32_t coverFills;
    uint32_t obsFrames;   // observer frames the gate gave the cameras (nxTakesObservers)
    uint32_t customCmds;
    uint32_t syncWhy[16]; // NX_WHY_*: 0=cap 1=route 2=extend 3=fade 4=exc 5=surf/rt 6=prim/fan 7=tiled/misc, 8.. the admission's
    uint32_t syncDetail[8][8]; // the admission's classes (NX_WHY_CAMHOOK..) by detail, and by slot (S, P, PC, POS,
    uint32_t syncSlot[8][6];   // other, strip run): nxSync, said by nxReportSyncs
    uint32_t syncDrained[8];   // of those, the syncs that drained recorded work (the mid-frame replays they cost)
    uint32_t declined[2]; // frames left to the cameras' stock path (NX_DECLINE_*: retained row, game over's room)
    uint32_t relinquished; // camera falls in a recorded frame (nxRelinquish)
    uint32_t topoRebuilds;
    uint32_t placeHits;
    uint32_t fadeSplit;
    uint32_t fineFast;                 // fine sprites drawn on the fast batch (nxFineSprite, nhFineBlackenSprite)
    uint32_t fineBlack;                // of those, ITEM_BLACKEN sprites drawn from their copies (nhFineBlackenSprite)
    uint32_t fineWhy[NX_FINE_WHY_N];   // fine clean draws left to the stock path, by NX_FINE_* reason
#ifndef CTRPORT_M0B_T1
    uint32_t glyphTexts;               // Smalltext text calls laid out at their Draw and recorded as glyphs (NX_OP_GLYPHS)
    uint32_t glyphLost;                // of those, camera draws whose admitted put was refused at the replay (UNEXPECTED: nxGlyphPut)
#endif
} NxStats;

// A slice's admitted renderer entries (nxAdmit, step 4), which its slow ops call; null: the table's own.
typedef struct {
    __typeof__(((RendererVtable*) 0)->drawSprite) s;
    __typeof__(((RendererVtable*) 0)->drawSpritePart) p;
    __typeof__(((RendererVtable*) 0)->drawSpritePartColor) pc;
    __typeof__(((RendererVtable*) 0)->drawSpritePos) pos;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    NxRepeatPart nativeRepeat; // independent of p: this continuation must not drain ordinary Part work
#endif
} NxTerm;

// The Asriel port's lab counts (the lab and -pt forms' NX_STAT_LOG report; a release counts none). The ITEM_BLACKEN
// sprites are NxStats' fineBlack and fineWhy[NX_FINE_COPY].
typedef struct {
    uint32_t multiSpr;
    uint32_t multiBat;
    uint32_t multiQuads;
    uint32_t multiAvg;
    uint32_t lineRecHit;
    uint32_t lineFastHit;
    uint32_t fineHotSpr;
    uint32_t fineHot1Q;
    uint32_t fineHotBat;
    uint32_t fineHotPart;
    uint32_t fineHotThin;
    uint32_t fineTxtHit;
    uint32_t fineTxtGlyphs;
    uint32_t txtRefSmall;
    uint32_t txtRefSprFont;
    uint32_t txtRefOther;
    uint32_t fineInlineHit;
    uint32_t fineInlineScaled;
    uint32_t fineInlineRot;
    uint32_t picaBindSync;
    uint32_t r8TermHit;
    uint32_t r8BindClip;
#ifndef CTRPORT_M0B_T1
    uint32_t r9BlkFast;
    uint32_t r9MultiHit;
    uint32_t r9MultiFill;
#endif
} NxAsrStats;

// The Asriel port's parts and two fine hot paths.
// All are on as built, and a release reads no key; the lab and test builds'
// compose_asriel_spike = N keeps the bits of N on and turns the others off (0: the stock paths, every part off).
// CtrAsr_spikeOff holds the bits that are off.
enum {
    NH_ASR_SPLIT_MULTI  = 1u << 0, // Split: multi-tile rotated/averaged fine sprites & batches in NxFast (G255 T5/10/12)
    NH_ASR_ORIG_BATCH   = 1u << 1, // Original: same-object default-draw fine batch emitter (G255 T12)
    NH_ASR_FINE_BLACKEN = 1u << 2, // Split: fine ITEM_BLACKEN sprites from their resident copies (G256 T1, G140, G100)
    NH_ASR_FAST_LINE    = 1u << 3, // Split: inline NX_OP_LINE record fast-path + replay dispatch (G256 T1). The record
                                   // path takes only placements whose lookup has no side effect (nxDrawLine); off, the
                                   // ordinary recorder records them, and the slow-op dispatch's inherited
                                   // nhReplayLineFast still emits every recorded line.
    NH_R3_FINE_HOT      = 1u << 8, // Split: R3 fine single-tile sprites, batches and parts on one hot path (divides as
                                   // multiplies where the camera's scale is a power of two), thinruleSharp's rows from
                                   // the page tile (G100, G81, G255, G256, G307)
    NH_R3_FINE_TEXT     = 1u << 9, // Split: R3 fine (premultiplied or straight), aligned and multi-line ASCII bitmap
                                   // text on the fast batch (G100, G81, G255, G256, G307)
    NH_R8_FINE_INL      = 1u << 10, // Split: R8 inline 1:1, scaled and rotated fine sprites ahead of R3's dispatch
                                    // (nhReplayFineSprite), only with NH_R3_FINE_HOT and its normal admissions
    NH_R8_REC_FAST      = 1u << 11, // Split: R8 recorder caches, nxAdmitS's per-item hook verdict and terminal verdict
                                    // (written by nxAdmitS only), and the Asgore ember's colour tag
    NH_R8_PICA_BIND     = 1u << 12, // Split: R8 camera bind, direct PICA200 framebuffer/viewport/scissor sync, lazy
                                    // font/line reload and clip-only rebinds
    NH_R9_FINE_BLK_MULTI = 1u << 15, // Split: hot resident blackened copies and reusable turned fine seam parts (Old)
    NH_R11_REACT        = 1u << 4, // Split: a reaction child's draws (G81 Mettaton EX's blast) answered from the frame's
                                   // kept facts without the cameras' ask, and its routed repeat copies joined into the
                                   // strip before them (nxReactAsk, nxStripJoinAt; exfuse5198)
    NH_ASR_ALL          = NH_ASR_SPLIT_MULTI | NH_ASR_ORIG_BATCH | NH_ASR_FINE_BLACKEN | NH_ASR_FAST_LINE |
                          NH_R3_FINE_HOT | NH_R3_FINE_TEXT | NH_R8_FINE_INL | NH_R8_REC_FAST | NH_R8_PICA_BIND |
                          NH_R9_FINE_BLK_MULTI | NH_R11_REACT,
};

typedef struct {
    float    x, y, xs, ys, angle, alpha;
    uint32_t color;
} NhOrigItem;

typedef struct {
    const TwoCamPair*   pair;
    NxCmd*              cmds;    // SHARP_SET uses its color word to save this pass's live verdict
    uint32_t            cmdN;
    const float*        aux;
    const char*         text;
    const TwoCamCamera* extraCams;
    const NxCustomSet*  customSets;
    const NxGpuState*   initState;
    const NxGpuState*   endState;
    int32_t             endFont, endHalign, endValign;
    uint32_t            endDrawColor;
    float               endDrawAlpha;
    float               viewX, viewY, viewW, viewH;
    float               cx, cy, icx, icy;
    uint32_t            flags; // compose_neonx bitmask
    uint32_t            endStateDirty;
    uint8_t             fillPanels; // panel bits of whole-panel commands in this slice
    uint8_t             hasCustom;
    uint8_t             hasGroup;
    uint8_t             extraCamN;
    uint8_t             useBuckets;
    uint8_t             hasOpaqueCover;
    uint8_t             glyphBaseIn; // base cameras an admitted glyph needs even if their whole put cannot be prepared
    int16_t             groupBox[4];  // PC pixel bounds [x0, y0, x1, y1] drawn into g->target
    int16_t             groupRows[2]; // PC rows [top, bottom] requested by interval
    const uint16_t*     buckets[NX_BUCKETS_N];
    uint32_t            bucketN[NX_BUCKETS_N];
    NxTpagFast*         tpagFast;
    NxFontSlot*         fontCache;
    NxStats*            stats;
    NxReplayProf*       prof;
    NxTerm              term;
    const uint32_t*     pixgridRuns; // 23 packed battle-background grid runs from pixgrid_runs.inc (or nullptr)
    uint32_t            asrMask;     // the Asriel port's parts that are on (NH_ASR_*; NH_ASR_ALL as built)
    NxAsrStats*         asrStats;    // lab counts, or nullptr (a release counts none)
    const uint8_t* logicalSkip; // Fork A's logical pass alone ((NX_MAX_CMDS+7)/8 bits, bit i: skip cmds[i]); else nullptr
    const uint16_t* retire;     // G95's marked skull heads (ctr_neonx_m0b.inc nxRetireMark): retireN ordinary commands of the
    uint32_t        retireN;    // slice, ascending; the Split Top pass reports each it draws on Top (CtrNeonX_retireShown)
} NxReplayArgs;

// The draw-admission contract (ctr_neonx_m0b.inc, nxAdmit). The slots a terminal entry is asked
// for, and what CtrNeonX_terminal answers: 0 the renderer's own entry, nothing in it that a replay cannot reproduce;
// else why the draw stays the cameras' own (NX_TERM_UNKNOWN: not the renderer's entry for the slot).
enum { NX_SLOT_S, NX_SLOT_P, NX_SLOT_PC, NX_SLOT_POS, NX_SLOTS };
// NX_TERM_HEART_SEEN: a SOUL's draw outside game over, admitted; its caller takes goDrawSprite's latch ahead, once
// (CtrGameover_soulSeen, ctr_gameoverscreen.inc), with the owner, place and alpha the draw is made with.
// NX_TERM_BONE_SNAP: a bone piece's sprite or part in its Draw event (bonepulse's object list): the caller records it
// with its owner's place and axes (CtrNeonX_boneAxes) and the replay moves it as bonepulse would (NX_OP_SPRITE_SNAP,
// NX_OP_PART_SNAP).
// NX_TERM_MAGIC_KEEP, _SNAP: a Magic sprite or part (Magic: Crisp) whose one difference is its item's verdict, else
// NX_TERM_OK's or NX_TERM_BONE_SNAP's: recorded between a verdict's SET and CLOSE (nhSharpBegin), or refused as MAGIC.
// NX_TERM_MAGIC_ART: a shield arrow Magic: Crisp draws from its own atlas (CtrArrow_drawSprite), else NX_TERM_OK's:
// recorded as the atlas's item, the same target rectangle (nhArtBegin), or refused as MAGIC.
enum { NX_TERM_OK, NX_TERM_UNKNOWN, NX_TERM_PEN, NX_TERM_DLG, NX_TERM_BONE, NX_TERM_HEART, NX_TERM_MAGIC, NX_TERM_HEART_SEEN,
       NX_TERM_BONE_SNAP, NX_TERM_MAGIC_KEEP, NX_TERM_MAGIC_SNAP, NX_TERM_MAGIC_ART };
enum { NX_MAGIC_ITEM_BIT = 1 << 30 }; // (CTR_MAGIC_REPLAY_CRISP, ctr_magic.h: the item itself, kept sharp)
enum { NX_VERDICT_SHARP = 0x80u };
bool CtrNeonX_hasVerdicts(const Renderer* renderer);
bool CtrNeonX_isSharp(const Renderer* renderer, int32_t item); // the item's own verdict (hasVerdicts)
void CtrGameover_soulSeen(Renderer* renderer, const Instance* owner, float x, float y, float alpha);

// An outline NX_OP_RECT's flags bit: preserve the Draw's thinart answer after deferred replay clears currentInstance.
enum { NX_RECT_KEEPS = 2u };
enum { NX_RETIRE_MAX = 8u }; // a slice's marked G95 skull heads (NxReplayArgs.retire): one per adapter head (M0B_RETIRE_HEADS)
bool CtrThinart_keepsSamples(const Renderer* renderer);

// Defined in ctr_neonx_render.inc (included at end of ctr_renderer.c)
void CtrNeonX_captureState(Renderer* renderer, NxGpuState* out);
void CtrNeonX_applyState(Renderer* renderer, RendererVtable* inner, NxGpuState* cur, const NxGpuState* want);
bool CtrNeonX_panelClip(const Renderer* renderer, uint32_t panel, int16_t clip[4]);
// The replay: true once every command went to the renderer; false only from its check before the first one (nothing
// drawn, the renderer left as it was: the recorder reads its state back), which CtrNeonX_replayReady and
// CtrNeonX_groupPrepare make unreachable.
bool CtrNeonX_replay(Renderer* renderer, RendererVtable* inner, const NxReplayArgs* args);
// A marked command (NxReplayArgs.retire) of the slice under replay drawn on Top: a triangle of the slots the Split Top
// pass's own painter filled for it shares a positive area with its camera's clip (ctr_neonx_render.inc nhRetireEnd).
// ctr_neonx_m0b.inc.
void CtrNeonX_retireShown(uint32_t index);
// The ring's start-over (ctr_vertex_ring.inc vertexRingRestart), before its cursor reset: a marked command under way
// reads its own slots so far (ctr_neonx_render.inc).
void CtrNeonX_retireRestart(const Renderer* renderer);
// What each replay camera put needs: the stock camera set's test (dpTwocamOpen's) on the prepared application target.
bool CtrNeonX_replayReady(const Renderer* renderer);
// Admission additionally waits for a pending stock group to close through the stock draw path.
bool CtrNeonX_recordReady(const Renderer* renderer);
// A group run's one preparation, at its opening (after any drain the opening makes, before the draw is credited or
// committed): the target made, plain to draw and show in, and cleared whole when not clean (the binding it touched put
// back). True: held clean for the run until its slice replays.
bool CtrNeonX_groupPrepare(Renderer* renderer);
void CtrNeonX_getRunDraw(int32_t* tpag, float* f5, uint32_t* color, float* alpha);
void CtrNeonX_latchUtkRun(const Renderer* renderer, int32_t tpag, float x, float y,
                          float ox, float oy, float xs, float ys, float ang,
                          uint32_t color, float alpha, bool ok);
void CtrNeonX_clearUtkRun(void);
const uint8_t* CtrNeonX_utkStatePtr(void);
bool CtrNeonX_isPlainMatrix(const float* m);
uint32_t CtrNeonX_terminal(Renderer* renderer, uint32_t slot, const void* entry, const Instance* owner, int32_t item);
// NH_R8_REC_FAST's terminal slots: the recorder (nxAdmitS, Split only) writes one after CtrNeonX_terminal says OK,
// MAGIC_KEEP or MAGIC_SNAP for a sprite in its owner's Draw event and reads it on a repeat; Original never touches them.
// The renderer gives the slots and the live state they are checked against.
typedef struct {
    const void* entry;
    uint32_t    frame;
    uint32_t    surfRoom;
    int32_t     obj;
    int32_t     item;
    uint32_t    term;
} NxTermFastSlot;
typedef struct {
    const uint32_t*       framePtr;
    const int32_t*        boundSurfPtr;
    const bool*           penArmedPtr;
    const bool*           dlgArmedPtr;
    const bool*           inFramePtr;
    NxTermFastSlot*       slots;
} NxTermFastCtx;
const NxTermFastCtx* CtrNeonX_termFastCtx(const Renderer* renderer);
bool CtrNeonX_roomAdmits(const Renderer* renderer);
uint32_t CtrNeonX_boneAxes(const Instance* owner);
// The axes bonepulse moves a rectangle or line drawn now in (bonePieceDx): a listed bone piece's draw in its Draw event
// through bonepulse's entry (entry: the renderer's own for the call); 0 for any other draw; NX_BONE_UNLISTED while the
// list is not looked up yet (bonepulse looks it up at its first draw, which the cameras then make).
uint32_t CtrNeonX_boneGeom(Renderer* renderer, const void* entry, const Instance* owner);
enum { NX_BONE_UNLISTED = 0xFFu };

enum {
    NX_STRIPS_SURFACE = 3u, // NX_OP_STRIPS flags: dynamic surface-sprite rows (a=surfaceId, b=surfaceVersion)
    NX_STRIPS_REACT = 4u, // recorder only: a REPEAT strip whose copies all have the same scale
};

// Strict replay/readback transaction codes (Fork A logical Slice-2 readback).
enum {
    NX_REPLAY_OK            = 0u,
    NX_REPLAY_UNREADY       = 1u,
    NX_REPLAY_TARGET        = 2u,
    NX_REPLAY_PUT           = 3u,
    NX_REPLAY_OWNED         = 4u,
    NX_REPLAY_COPY_UNPROVED = 5u,
    NX_REPLAY_FORCED        = 6u,
};

typedef struct {
    uint8_t        materialized; // 0 = lazy-clear Slice 2 first; 1 = Slice 2 already holds prior prefix
    uint8_t        clearValid;
    uint8_t        pad[2];
    uint32_t       clearColor;
    float          clearAlpha;
} NxLogicalArgs;

typedef struct {
    int32_t  spriteId;
    int32_t  tpag;
    int32_t  surfaceId;
    uint32_t version;
} NxCapturedSprite;

typedef struct {
    uint64_t opaque[24]; // opaque saved renderer state for CtrNeonX_logicalMirrorBegin/End
} NxLogicalMirrorSave;

// Split waving-rows surface-sprite batcher (G91's melt, G47; Neon-H R19; mask bit NH_UTK_WAVER).
typedef struct {
    float sx, sy, sw, sh, x, y;
} NxWaverRow;
bool CtrNeonX_utkWaverPrep(Renderer* renderer, const void* innerPart, const Instance* owner, int32_t tpagIndex);
void CtrNeonX_utkWaverEmit(Renderer* renderer, int32_t tpagIndex, const NxWaverRow* rows, uint32_t count,
                           uint32_t colour, float alpha);

// Fork A: VRAM Slice-2 logical-prefix readback service (ctr_neonx_render.inc).
uint32_t CtrNeonX_logicalTargetReady(Renderer* renderer);
uint32_t CtrNeonX_replayLogical(Renderer* renderer, RendererVtable* inner, const NxReplayArgs* args,
                                const NxLogicalArgs* largs);
bool CtrNeonX_logicalMirrorBegin(Renderer* renderer, RendererVtable* inner, bool needClear, uint32_t clearColor,
                                 float clearAlpha, NxLogicalMirrorSave* save, uint32_t* outWhy);
void CtrNeonX_logicalMirrorEnd(Renderer* renderer, const NxLogicalMirrorSave* save);
int32_t CtrNeonX_logicalCopySprite(Renderer* renderer, int32_t x, int32_t y, int32_t w, int32_t h,
                                   bool removeback, bool smooth, int32_t xorig, int32_t yorig,
                                   NxCapturedSprite* outCap, uint32_t* outWhy);
bool CtrNeonX_logicalSurfaceCopy(Renderer* renderer, int32_t dst, int32_t dx, int32_t dy,
                                 int32_t sx, int32_t sy, int32_t sw, int32_t sh, bool part, uint32_t* outWhy);

// Shared global masks (parsed in ctr_m0b.inc)
extern uint32_t CtrNeonX_mask;
extern uint32_t CtrAsr_spikeOff;     // the Asriel port's parts turned off (NH_ASR_*): 0 as built (ctr_neonx_m0b.inc)
#ifndef CTRPORT_M0B_T1
extern uint32_t CtrAsr_origStats[5]; // lab counts: [0]=batches [1]=sprites [2]=averaged [3]=turned [4]=refused
#endif

bool CtrAsrOrig_canRun(Renderer* renderer, const Instance* owner, int32_t tpagIndex);
int32_t CtrAsrOrig_drawBatch(Renderer* renderer, int32_t tpagIndex, float originX, float originY,
                             const NhOrigItem* items, int32_t count);

#else
#define NEONX_ACTIVE 0
#endif

#endif // CTR_NEONX_H
