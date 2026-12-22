// ===[ Neon-X / Neon-H: 2-Pass L1I-resident replay & direct PICA200 quad emitter ]===
// Included at the very end of platform/3ds/source/ctr_renderer.c via CTRPORT_NEONX_HELPER.
// STRICT vine_extract rules: NO string literals, NO const array initializers, NO jump tables;
// every function in .text.hot.neonx or .text.neonx_cold, every static in .bss.neonx.
#include "../diag/ctr_neonx.h"

#if NEONX_ACTIVE

#define NX_HOT  __attribute__((noinline, section(".text.hot.neonx")))
#define NX_COLD __attribute__((noinline, section(".text.neonx_cold"))) // (not .text.cold.*: late_order.py's closed list)
#define NX_INL  static inline __attribute__((always_inline))

// On as built (NX_DEFAULT_MASK); the lab and -pt forms' compose_neonx line replaces it (nxIniSet), the release form
// never does. Initialised, so .data, not .bss.
uint32_t CtrNeonX_mask __attribute__((section(".data.neonx"))) = NX_DEFAULT_MASK;
CtrOmegaBasis CtrOmega_basis __attribute__((section(".bss.neonx")));
uint64_t CtrNeonX_profPreNs __attribute__((section(".bss.neonx"))) = 0;
uint64_t CtrNeonX_profPostNs __attribute__((section(".bss.neonx"))) = 0;
uint64_t CtrNeonX_profGuiNs __attribute__((section(".bss.neonx"))) = 0;

// 64-entry direct-mapped (angleBits -> cos, sin) LUT for rotated sprites.
typedef struct {
    uint32_t bits;
    float    cs;
    float    sn;
} NxSinCosSlot;

static NxSinCosSlot nxScLut[64] __attribute__((section(".bss.neonx")));
static uint32_t nxLastAngBits __attribute__((section(".bss.neonx")));
static float nxLastCs __attribute__((section(".bss.neonx")));
static float nxLastSn __attribute__((section(".bss.neonx")));

// Cached PICA200 unit-0 register words for r->white (recomputed only if white.data moves).
static const void* nhWhiteData __attribute__((section(".bss.neonx")));
static uint32_t nhWhiteBorder __attribute__((section(".bss.neonx")));
static uint32_t nhWhiteDim __attribute__((section(".bss.neonx")));
static uint32_t nhWhiteParam __attribute__((section(".bss.neonx")));
static uint32_t nhWhiteLod __attribute__((section(".bss.neonx")));
static uint32_t nhWhitePhys __attribute__((section(".bss.neonx")));
static uint32_t nhWhiteFmt __attribute__((section(".bss.neonx")));

// 256-slot direct-mapped C3D_Tex data -> (physAddr >> 3) cache (NH_PICA_ALL, 2 KB in .bss.neonx).
typedef struct {
    const void* data;
    uint32_t    phys;
} NhTexPhysSlot;
static NhTexPhysSlot nhTexPhys[NX_TEX_PHYS_SLOTS] __attribute__((section(".bss.neonx")));
// The copies slot (smart.copies) an item's resident blackened copy was last drawn from (nhFineBlackenSprite), by item.
// Only a hint: the slot is checked to hold that item before it is used, and missed hints scan the slots as stock does.
static uint8_t nhFineCopySlot[NX_TPAG_SLOTS] __attribute__((section(".bss.neonx")));
static uint32_t nhTpagGen __attribute__((section(".bss.neonx")));
static const DataWin* nhThinDw __attribute__((section(".bss.neonx")));
static const Sprite* nhThinSpr __attribute__((section(".bss.neonx")));
static int32_t nhThinItem __attribute__((section(".bss.neonx")));
static NxTermFastSlot nhTermOk[64] __attribute__((section(".bss.neonx")));
static NxTermFastCtx nhTermFastCtx __attribute__((section(".bss.neonx")));
#if defined(ENABLE_WAD16) && !defined(CTRPORT_SMART_NO_DIRECT) && !defined(CTRPORT_SEAM_OFF)
typedef struct {
    CtrPage*  page;
    uint32_t  sx0b, sy0b, sx1b, sy1b, frame;
    SeamCopy* k;
} NhSeamCache;
static NhSeamCache nhSeamLast __attribute__((section(".bss.neonx")));
#endif
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
typedef void (*NhScDraw)(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern RendererVtable*       CtrSc_stPrev;
extern NhScDraw              CtrSc_boxedgeSaved;
extern const RendererVtable* CtrSc_pixgridInner;
extern void CtrSc_stDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern void CtrSc_boxedgeDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern void CtrSc_pixgridDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern void CtrSmartcompact_drawSprite(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
extern int32_t  CtrSc_pixgridSlot[3];
extern int32_t  CtrSc_stKr;
extern bool     CtrSc_stSoulOn;
extern uint8_t* CtrSc_stSoulMap;
extern uint32_t CtrSc_stSoulMapCount;
extern int32_t  CtrSc_stCardTpag[2];
#include "ctr_crispart.h"
// z_smalltext.c: the atlas quad for a battle button, and the stock draw for passes that cannot take it fast.
C3D_Tex* Smalltext_artQuad(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                           float yscale, float angleDeg, uint32_t color, float* q, uint32_t* tint);
bool Smalltext_artDraw(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                       float yscale, float angleDeg, uint32_t color, float alpha);
extern bool     CtrSmoothWriter_textEntry(Renderer* renderer, int32_t font, bool* hash) __attribute__((weak));
#endif

// Neon-X's Smalltext glyphs (NX_OP_GLYPHS): Smalltext_drawTexture records here while the recorder has Smalltext lay
// out a text call at its Draw, after the emitter's frame-skip test, into the room allocated by nhGlyphText.
NxGlyphSink* CtrNeonX_glyphSink __attribute__((section(".bss.neonx")));
NxGlyphSink CtrNeonX_glyphDrop __attribute__((section(".bss.neonx"))); // no room: a layout whose glyphs are dropped
NX_COLD void CtrNeonX_glyphTex(C3D_Tex* tex, float sx, float sy, float sw, float sh, float x, float y, uint32_t color, float alpha) {
    NxGlyphSink* s = CtrNeonX_glyphSink;
    if (s->rec == nullptr) return;
    float* g = &s->rec[s->n++ * NX_GLYPH_FLOATS];
    g[0] = x;
    g[1] = y;
    memcpy(&g[2], &color, sizeof color);
    g[3] = alpha;
    g[4] = sx;
    g[5] = sy;
    g[6] = sw;
    g[7] = sh;
    memcpy(&g[8], &tex, sizeof tex);
}

static NX_COLD uint32_t nhWrapTpagGen(NxTpagFast* tab) {
    if (tab != nullptr) {
        for (uint32_t i = 0; i < NX_TPAG_SLOTS; i++) tab[i].validGen = 0u;
    }
    nhTpagGen = 1u;
    return 1u;
}

NX_INL uint32_t nhNextTpagGen(NxTpagFast* tab) {
    uint32_t g = ++nhTpagGen;
    return __builtin_expect(g != 0u, 1) ? g : nhWrapTpagGen(tab);
}

NX_INL uint32_t nhLookupTexPhys(const void* data) {
    uintptr_t p = (uintptr_t) data;
    uint32_t idx = (uint32_t) ((p >> 7) ^ (p >> 15)) & (NX_TEX_PHYS_SLOTS - 1u);
    NhTexPhysSlot* s = &nhTexPhys[idx];
    if (__builtin_expect(s->data == data, 1)) return s->phys;
    uint32_t pw = osConvertVirtToPhys((void*) data) >> 3;
    s->data = data;
    s->phys = pw;
    return pw;
}

NX_INL void nhSetFastBlend(CtrRenderer* r, uint8_t premult, uint8_t covMode) {
    setBlendFunc(r, GPU_BLEND_ADD, GPU_BLEND_ADD, premult ? GPU_ONE : GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA,
                 covMode ? GPU_ONE : GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

NX_INL float nxMinF(float a, float b) { return a < b ? a : b; }
NX_INL float nxMaxF(float a, float b) { return a > b ? a : b; }
NX_INL uint8_t nxMul255(uint8_t x, uint8_t a) {
    uint32_t t = (uint32_t) x * (uint32_t) a + 128u;
    return (uint8_t) ((t + (t >> 8)) >> 8);
}
// The colour the stock draw entries hand on: their alpha goes through ctr_renderer.c's alpha-byte stub (abqCore), whose
// q = (trunc(alpha * 255) + 0.25) / 255 makes makeColor's rounding give the game's byte trunc(alpha * 255) (under the
// stub's 0.55 clamp too). The stock fill emitter below instead consumes the original call alpha. nhMakeRgba and
// nhPremultRgba are nxMakeColor and nxPremult as one packed word (the same truncation and nxMul255 rounding).
NX_INL uint32_t nhMakeRgba(uint32_t bgr, float alpha) {
    if (__builtin_expect(alpha >= 1.0f, 1)) return bgr | 0xFF000000u;
    if (__builtin_expect(0.0f >= alpha, 0)) return bgr & 0x00FFFFFFu;
    return (bgr & 0x00FFFFFFu) | ((uint32_t) (uint8_t) (alpha * 255.0f) << 24);
}
NX_INL uint32_t nhPremultRgba(uint32_t rgba) {
    uint32_t a = rgba >> 24;
    if (__builtin_expect(a == 255u, 1)) return rgba;
    uint32_t r = nxMul255((uint8_t) (rgba & 0xFFu), (uint8_t) a);
    uint32_t g = nxMul255((uint8_t) ((rgba >> 8) & 0xFFu), (uint8_t) a);
    uint32_t b = nxMul255((uint8_t) ((rgba >> 16) & 0xFFu), (uint8_t) a);
    return r | (g << 8) | (b << 16) | (a << 24);
}
NX_INL CtrColor nxMakeColor(uint32_t bgr, float alpha) {
    CtrColor c;
    c.r = (uint8_t) BGR_R(bgr);
    c.g = (uint8_t) BGR_G(bgr);
    c.b = (uint8_t) BGR_B(bgr);
    if (0.0f >= alpha) c.a = 0;
    else if (alpha >= 1.0f) c.a = 255;
    else c.a = (uint8_t) (alpha * 255.0f);
    return c;
}
NX_INL CtrColor nxPremult(CtrColor col) {
    if (__builtin_expect(col.a != 255u, 0)) {
        col.r = nxMul255(col.r, col.a);
        col.g = nxMul255(col.g, col.a);
        col.b = nxMul255(col.b, col.a);
    }
    return col;
}
NX_INL uint8_t nhMul510(uint8_t x, uint8_t a) {
    uint32_t t = ((uint32_t) x * (uint32_t) a + 255u) >> 1;
    return (uint8_t) ((t + 1u + (t >> 8)) >> 8);
}
NX_INL uint8_t nhMul1020(uint8_t x, uint8_t a) {
    uint32_t t = ((uint32_t) x * (uint32_t) a + 510u) >> 2;
    return (uint8_t) ((t + 1u + (t >> 8)) >> 8);
}
NX_INL float nhU32ToF(uint32_t u) {
    float f;
    memcpy(&f, &u, 4);
    return f;
}
NX_INL int32_t nhFloorI(float v) {
    if (__builtin_expect(v > -1.0e6f && v < 1.0e6f, 1)) {
        int32_t t = (int32_t) v;
        return (float) t > v ? t - 1 : t;
    }
    return (int32_t) floorf(v);
}
NX_INL CtrColor nhHalfColorExact(CtrColor col, float f, bool straight) {
    float ca = (float) col.a;
    float a0 = ca * (1.0f - f), a1 = ca * f;
    CtrColor out;
    out.a = (uint8_t) ((a0 + a1) * 0.5f + 0.5f);
    if (straight) {
        out.r = col.r; out.g = col.g; out.b = col.b;
        return out;
    }
    float inv255 = 1.0f / 255.0f;
    float m0 = a0 * inv255, m1 = a1 * inv255;
    out.r = (uint8_t) (((float) col.r * m0 + (float) col.r * m1) * 0.5f + 0.5f);
    out.g = (uint8_t) (((float) col.g * m0 + (float) col.g * m1) * 0.5f + 0.5f);
    out.b = (uint8_t) (((float) col.b * m0 + (float) col.b * m1) * 0.5f + 0.5f);
    return out;
}
static NX_COLD CtrColor nhFullCornerColor(CtrColor col, float fx, float fy, float w, bool straight) {
    float gx = 1.0f - fx, gy = 1.0f - fy;
    float k[4];
    k[0] = gx * gy; k[1] = fx * gy; k[2] = fx * fy; k[3] = gx * fy;
    float rr = 0.0f, gg = 0.0f, bb = 0.0f, aa = 0.0f;
    float ca = (float) col.a, cr = (float) col.r, cg = (float) col.g, cb = (float) col.b;
    float inv255 = 1.0f / 255.0f;
    for (int32_t i = 0; i < 4; i++) {
        float a = ca * k[i];
        float m = straight ? k[i] : a * inv255;
        rr += cr * m; gg += cg * m; bb += cb * m; aa += a;
    }
    float s = straight ? 1.0f : w;
    CtrColor out;
    out.r = (uint8_t) (rr * s + 0.5f);
    out.g = (uint8_t) (gg * s + 0.5f);
    out.b = (uint8_t) (bb * s + 0.5f);
    out.a = (uint8_t) (aa * w + 0.5f);
    return out;
}
NX_INL void nxQuadPos(const float* px, const float* py, float s, float t, float* ox, float* oy) {
    float tx = px[0] + (px[1] - px[0]) * s, ty = py[0] + (py[1] - py[0]) * s;
    float bx = px[3] + (px[2] - px[3]) * s, by = py[3] + (py[2] - py[3]) * s;
    *ox = tx + (bx - tx) * t;
    *oy = ty + (by - ty) * t;
}

NX_INL uint32_t nxFloatBits(float x) {
    uint32_t u;
    memcpy(&u, &x, 4);
    return u;
}

NX_INL int32_t nxBitsI32(float x) {
    int32_t i;
    memcpy(&i, &x, 4);
    return i;
}

static NX_COLD void nxSinCosSlow(float angleDeg, uint32_t bits, NxSinCosSlot* s, float* outCs, float* outSn) {
    float rad = -angleDeg * (3.14159265358979323846f / 180.0f);
    float c = cosf(rad);
    float sn = sinf(rad);
    s->bits = bits;
    s->cs = c;
    s->sn = sn;
    nxLastAngBits = bits;
    *outCs = nxLastCs = c;
    *outSn = nxLastSn = sn;
}

NX_INL void nxSinCos(float angleDeg, float* outCs, float* outSn) {
    uint32_t bits = nxFloatBits(angleDeg);
    if (__builtin_expect(bits == nxLastAngBits && bits != 0u, 1)) {
        *outCs = nxLastCs;
        *outSn = nxLastSn;
        return;
    }
    uint32_t h = (bits ^ (bits >> 11) ^ (bits >> 22)) & 63u;
    NxSinCosSlot* s = &nxScLut[h];
    if (__builtin_expect(s->bits == bits && bits != 0u, 1)) {
        nxLastAngBits = bits;
        *outCs = nxLastCs = s->cs;
        *outSn = nxLastSn = s->sn;
        return;
    }
    nxSinCosSlow(angleDeg, bits, s, outCs, outSn);
}

bool CtrNeonX_isPlainMatrix(const float* m);
NX_COLD bool CtrNeonX_isPlainMatrix(const float* m) {
    return m[0] == 1.0f && m[1] == 0.0f && m[4] == 0.0f && m[5] == 1.0f && m[12] == 0.0f && m[13] == 0.0f;
}

#ifdef CTRPORT_RENDER_TIMING
// A timing build (build.sh's profile) has no plain runs (runner.h, UTK_PLAIN_RUNS), so ctr_renderer.c leaves their
// record out. Nothing arms one: this one stays off (state 0), which every read below takes as "no run".
static struct {
    uint8_t state;
    int32_t tpagIndex;
    float x, y, originX, originY, xscale, yscale, angleDeg, alpha;
    uint32_t color, used;
    bool steady;
} utkRun __attribute__((section(".bss.neonx")));
#endif
// The run's draw for its later positions (nxTryBatch, nxTryRunAt): the draw the runner's question after the armed draw
// proved, every field from that one record. On UNDERTALE Old a fine run is proved by firebreak (ctr_renderer.c's
// __wrap_CtrUtk_plainReady: fbr.on, cleared again by the next arm) from its own record, and utkill's record is then
// not this run's: an armed draw that Neon-X passes on through nxDrawSprite's sync branch never reaches
// CtrNeonX_latchUtkRun, so utkill's still holds an earlier run's draw (G80, metshots: a shot drawn as a 20x20 item at
// scale 1). So the fine run's record while it is on, as the split's own run routes take it (CtrUtk_bsRunDraw11f ->
// CtrFbr_runDraw, CtrFbr_plainAt); utkill's otherwise, and in every build without the fine path.
void CtrNeonX_getRunDraw(int32_t* tpag, float* f5, uint32_t* color, float* alpha);
NX_HOT void CtrNeonX_getRunDraw(int32_t* tpag, float* f5, uint32_t* color, float* alpha) {
#if defined(FBR_TEXT) && ASG_FORCE_SPLIT == 0
    if (fbr.on) {
        *tpag = fbr.tpagIndex;
        f5[0] = fbr.originX;
        f5[1] = fbr.originY;
        f5[2] = fbr.xscale;
        f5[3] = fbr.yscale;
        f5[4] = fbr.angleDeg;
        *color = fbr.color;
        *alpha = fbr.alpha;
        return;
    }
#endif
    *tpag = utkRun.tpagIndex;
    f5[0] = utkRun.originX;
    f5[1] = utkRun.originY;
    f5[2] = utkRun.xscale;
    f5[3] = utkRun.yscale;
    f5[4] = utkRun.angleDeg;
    *color = utkRun.color;
    *alpha = utkRun.alpha;
}

void CtrNeonX_latchUtkRun(const Renderer* renderer, int32_t tpag, float x, float y,
                          float ox, float oy, float xs, float ys, float ang,
                          uint32_t color, float alpha, bool ok);
NX_HOT void CtrNeonX_latchUtkRun(const Renderer* renderer, int32_t tpag, float x, float y,
                                 float ox, float oy, float xs, float ys, float ang,
                                 uint32_t color, float alpha, bool ok) {
    if (__builtin_expect(utkRun.state == 0, 1)) return;
    if (ok && utkRun.state == 1) {
        utkRun.state = 2;
        utkRun.tpagIndex = tpag;
        utkRun.x = x;
        utkRun.y = y;
        utkRun.originX = ox;
        utkRun.originY = oy;
        utkRun.xscale = xs;
        utkRun.yscale = ys;
        utkRun.angleDeg = ang;
        utkRun.color = color;
        utkRun.alpha = alpha;
        utkRun.steady = false;
        utkRun.used = ((const CtrRenderer*) renderer)->vertexUsed;
    } else {
        utkRun.state = 3;
    }
}

void CtrNeonX_clearUtkRun(void);
NX_HOT void CtrNeonX_clearUtkRun(void) {
    if (__builtin_expect(utkRun.state != 0, 0)) utkRun.state = 3;
}

const uint8_t* CtrNeonX_utkStatePtr(void);
NX_COLD const uint8_t* CtrNeonX_utkStatePtr(void) {
    return &utkRun.state;
}

// Reuse the stock switch, but keep GCC from moving its answers into unretained .rodata in the helper pass.
__attribute__((optimize("no-tree-switch-conversion")))
NX_COLD BlendFactors CtrNeonX_blendModeFactors(int32_t mode) {
    int32_t src, dst;
    blendModeFactors(mode, &src, &dst);
    return (BlendFactors) { src, dst, src, dst };
}

NX_COLD bool CtrNeonX_panelClip(const Renderer* renderer, uint32_t panel, int16_t clip[4]) {
    int32_t x, w, h;
    if (dpPanelAt((const CtrRenderer*) renderer, panel, &x, &w, &h) != 0 || w <= 0 || h <= 0 ||
        w > INT16_MAX || h > INT16_MAX || x < INT16_MIN || x > INT16_MAX - w) return false;
    clip[0] = (int16_t) x; clip[1] = 0;
    clip[2] = (int16_t) (x + w); clip[3] = (int16_t) h;
    return true;
}

void CtrNeonX_captureState(Renderer* renderer, NxGpuState* out);
NX_COLD void CtrNeonX_captureState(Renderer* renderer, NxGpuState* out) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    out->blendMode = r->blendMode;
    out->blendFactors = r->base.blendFactors;
    out->blendEnable = r->blendEnable;
    out->texFilter = r->base.texFilter;
    out->alphaTestEnable = r->alphaTestEnable;
    out->alphaTestRef = r->alphaTestRef;
    out->colorWriteMask = (uint8_t) ((r->colorWrite[0] ? 1u : 0u) | (r->colorWrite[1] ? 2u : 0u) |
                                     (r->colorWrite[2] ? 4u : 0u) | (r->colorWrite[3] ? 8u : 0u));
    out->fogEnable = r->fogEnable;
    memset(out->pad, 0, sizeof(out->pad));
    out->fogColor = r->fogColor;
    out->world = r->base.gmlMatrices[MATRIX_WORLD];
    out->plainWorld = CtrNeonX_isPlainMatrix(out->world.m);
    memset(out->pad2, 0, sizeof(out->pad2));
}

NX_COLD void CtrNeonX_applyState(Renderer* renderer, RendererVtable* inner, NxGpuState* cur, const NxGpuState* want) {
    if (cur->blendEnable != want->blendEnable) {
        inner->gpuSetBlendEnable(renderer, want->blendEnable);
        cur->blendEnable = want->blendEnable;
    }
    if (cur->blendMode != want->blendMode ||
        (want->blendMode == bm_complex && memcmp(&cur->blendFactors, &want->blendFactors, sizeof(BlendFactors)) != 0)) {
        if (want->blendMode == bm_complex) {
            inner->gpuSetBlendModeExt(renderer, want->blendFactors.src, want->blendFactors.dst,
                                      want->blendFactors.srcAlpha, want->blendFactors.dstAlpha);
        } else {
            inner->gpuSetBlendMode(renderer, want->blendMode);
        }
        cur->blendMode = want->blendMode;
        cur->blendFactors = want->blendFactors;
    }
    if (cur->texFilter != want->texFilter) {
        inner->gpuSetTexFilter(renderer, want->texFilter);
        cur->texFilter = want->texFilter;
    }
    if (cur->alphaTestEnable != want->alphaTestEnable) {
        inner->gpuSetAlphaTestEnable(renderer, want->alphaTestEnable);
        cur->alphaTestEnable = want->alphaTestEnable;
    }
    if (cur->alphaTestRef != want->alphaTestRef) {
        inner->gpuSetAlphaTestRef(renderer, want->alphaTestRef);
        cur->alphaTestRef = want->alphaTestRef;
    }
    if (cur->colorWriteMask != want->colorWriteMask) {
        inner->gpuSetColorWriteEnable(renderer, (want->colorWriteMask & 1u) != 0, (want->colorWriteMask & 2u) != 0,
                                      (want->colorWriteMask & 4u) != 0, (want->colorWriteMask & 8u) != 0);
        cur->colorWriteMask = want->colorWriteMask;
    }
    if (cur->fogEnable != want->fogEnable || (want->fogEnable && cur->fogColor != want->fogColor)) {
        if (inner->gpuSetFog != nullptr) inner->gpuSetFog(renderer, want->fogEnable, want->fogColor);
        cur->fogEnable = want->fogEnable;
        cur->fogColor = want->fogColor;
    }
    if (cur->plainWorld != want->plainWorld || (!want->plainWorld && memcmp(cur->world.m, want->world.m, 64) != 0)) {
        inner->setMatrix(renderer, MATRIX_WORLD, want->world);
        cur->world = want->world;
        cur->plainWorld = want->plainWorld;
    }
}

typedef struct {
    C3D_Tex*      curTex;
    uint8_t       curLin;     // 0=nearest, 1=linear, 2=unset
    uint8_t       curPremult; // 0=normal/game, 1=ASG_PREMULT
    uint8_t       open;
    uint8_t       countStats;
    uint8_t       usePica;    // NH_TPAG_PICA enabled
    uint8_t       picaAll;    // NH_PICA_ALL enabled (cache physWord for ALL C3D_Tex*)
    uint8_t       hasPica;    // curBorder..curFmt valid for curTex
    uint8_t       covMode;    // 1 when drawing into group target (alpha src=ONE, dst=1-srcA)
    uint8_t       picaBind;   // NH_R8_PICA_BIND enabled
    bool          alphaTest;  // temporary strip coverage test, not the game's state
    uintptr_t     openKey;    // nhTexKey(curTex, curLin, curPremult) when open==1 && curTex!=nullptr, else 0
    uint32_t      curBorder, curDim, curParam, curLod, curPhys, curFmt;
    NxStats*      stats;
    NxReplayProf* prof;
    NxAsrStats*   asrStats;
} NxFast;

static NX_COLD void nhRefreshWhite(const CtrRenderer* r) {
    C3D_Tex tmp = r->white;
    C3D_TexSetFilter(&tmp, GPU_NEAREST, GPU_NEAREST);
    nhWhiteData = r->white.data;
    nhWhiteBorder = tmp.border;
    nhWhiteDim = tmp.dim;
    nhWhiteParam = tmp.param;
    nhWhiteLod = tmp.lodParam;
    nhWhitePhys = osConvertVirtToPhys(r->white.data) >> 3;
    nhWhiteFmt = (uint32_t) tmp.fmt;
}

// Recovery leaves the pending fast vertices in place. Resume can restore the
// game's blend/test, so reapply the state those vertices were written under.
static NX_COLD void nhFastRestore(CtrRenderer* r, NxFast* fx) {
    if (fx->curPremult || fx->covMode)
        nhSetFastBlend(r, fx->curPremult, fx->covMode);
    if (fx->alphaTest) C3D_AlphaTest(true, GPU_GREATER, 0);
}

// The strips' own coverage test on or off, with nothing batched. As with a changed blend word (setBlendFunc), an Old
// model's last drawn pixel can wait for the next fragment-operation word and is tested by what that word sets, so the
// test in force is written first. Off is the game's own word: Neon-X draws strips only while the game's test is off.
// While citro3d has effect words to send, the GPU can hold another test than either: a framebuffer flush instead.
static NX_COLD void nxStripTest(CtrRenderer* r, NxFast* fx, bool on) {
    if (gpuCmdBuf != nullptr && gpuCmdBufSize >= gpuCmdBufOffset + 2u + DP_TC_SPLIT_WORDS) {
        bool due = (CITRO_FLAGS & DP_C3D_EFFECT) != 0u;
        uint32_t held = (uint32_t) GPU_GREATER << 4 | (on ? (uint32_t) r->alphaTestRef << 8 : 1u);
        gpuCmdBuf[gpuCmdBufOffset++] = due ? 1u : held;
        gpuCmdBuf[gpuCmdBufOffset++] = (due ? GPUREG_FRAMEBUFFER_FLUSH : GPUREG_FRAGOP_ALPHA_TEST) | 0xF0000u;
    }
    C3D_AlphaTest(on, GPU_GREATER, on ? 0 : r->alphaTestRef);
    fx->alphaTest = on;
}

static NX_COLD void nhFastCommandRoom(CtrRenderer* r, NxFast* fx) {
    runFrameSoFar(r);
    nhFastRestore(r, fx);
}

static NX_COLD void nxFastFlushSlow(CtrRenderer* r, NxFast* fx, uint32_t first, uint32_t count) {
    GPU_TEXTURE_FILTER_PARAM f = (fx->curLin != 0 && fx->curTex != &r->white) ? GPU_LINEAR : GPU_NEAREST;
    C3D_TexSetFilter(fx->curTex, f, f);
    r->batchTex = fx->curTex;
    r->batchTexes[0] = fx->curTex;
    r->batchTexCount = 1;
    r->batchQuads = true;
    r->batchQuadsAuto = true;
    r->batchPlainOnly = false;
    drawWithTexture(r, fx->curTex, first, count);
    if (__builtin_expect(fx->prof != nullptr, 0)) fx->prof->cFlushSlow++;
}

// Direct PICA200 framebuffer/viewport/scissor/projection sync (NH_R8_PICA_BIND): kept strictly NX_COLD so it adds
// zero bytes to .text.neonx.hot while keeping the first draw after dpPutSet on the 42-word direct PICA path.
static NX_COLD bool nhPicaSyncState(CtrRenderer* r, NxFast* fx, uint32_t curFlags, uint32_t cleanFlags,
                                    uint32_t diffFlags, int32_t ploc, bool projDirty) {
    if (__builtin_expect((curFlags & ~(DP_C3D_FRAMEBUF | DP_C3D_VIEWPORT | DP_C3D_SCISSOR)) != cleanFlags, 0)) {
        return false;
    }
    const DpState* ds = dpState;
    if (__builtin_expect(ds != nullptr && (ds->inPacket || ds->setOn || ds->sideAt != 0u ||
                                           !ds->stream[0].blendValid || ds->stream[0].valid ||
                                           ds->vpOwed || ds->stream[0].pid != 0u), 0)) {
        return false;
    }
    if (__builtin_expect((diffFlags & DP_C3D_SCISSOR) != 0u && CITRO_WORD(0x1FC) > 3u, 0)) {
        return false;
    }
    if (__builtin_expect((diffFlags & DP_C3D_FRAMEBUF) != 0u && r->boundTarget == nullptr, 0)) {
        return false;
    }
    if (__builtin_expect(gpuCmdBufSize < gpuCmdBufOffset + 80u + TEX_ONLY_DRAW_WORDS, 0)) {
        return false;
    }
    if ((diffFlags & DP_C3D_FRAMEBUF) != 0u) {
        if ((curFlags & DP_C3D_DRAWUSED) != 0u) {
            uint32_t* c = &gpuCmdBuf[gpuCmdBufOffset];
            c[0] = 1u;
            c[1] = GPUREG_FRAMEBUFFER_FLUSH | 0xF0000u;
            c[2] = 1u;
            c[3] = GPUREG_EARLYDEPTH_CLEAR | 0xF0000u;
            gpuCmdBufOffset += 4u;
        }
        C3Di_FrameBufBind((C3D_FrameBuf*) (void*) (__C3D_Context + 0x1D8));
    }
    uint32_t* c = &gpuCmdBuf[gpuCmdBufOffset];
    if ((diffFlags & DP_C3D_VIEWPORT) != 0u) {
        const uint32_t* vp = (const uint32_t*) (const void*) (__C3D_Context + 0x1E8);
        c[0] = vp[0];
        c[1] = GPUCMD_HEADER(1, 0xF, GPUREG_VIEWPORT_WIDTH) | (3u << 20);
        c[2] = vp[1];
        c[3] = vp[2];
        c[4] = vp[3];
        c[5] = 0u;
        c[6] = vp[4];
        c[7] = GPUCMD_HEADER(0, 0xF, GPUREG_VIEWPORT_XY);
        c += 8;
    }
    if ((diffFlags & DP_C3D_SCISSOR) != 0u) {
        const uint32_t* sc = (const uint32_t*) (const void*) (__C3D_Context + 0x1FC);
        c[0] = sc[0];
        c[1] = GPUCMD_HEADER(1, 0xF, GPUREG_SCISSORTEST_MODE) | (2u << 20);
        c[2] = sc[1];
        c[3] = sc[2];
        c += 4;
    }
    if (projDirty) {
        const uint32_t* rows = (const uint32_t*) (const void*) &C3D_FVUnif[GPU_VERTEX_SHADER][ploc];
        c[0] = 0x80000000u | (uint32_t) ploc;
        c[1] = GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_CONFIG);
        c[2] = rows[0];
        c[3] = GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_DATA) | (15u << 20);
        for (uint32_t ui = 0u; ui < 15u; ui++) c[4u + ui] = rows[1u + ui];
        c[19] = 0u;
        c += 20;
        C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc] = false;
        C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 1] = false;
        C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 2] = false;
        C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 3] = false;
    }
    gpuCmdBufOffset = (uint32_t) (c - gpuCmdBuf);
    CITRO_FLAGS = cleanFlags;
    if (__builtin_expect(fx->asrStats != nullptr, 0)) fx->asrStats->picaBindSync++;
    return true;
}

static NX_HOT void nxFastFlush(CtrRenderer* r, NxFast* fx) {
    uint32_t count = r->vertexCount - r->batchStart;
    if (count != 0 && fx->curTex != nullptr) {
        if (__builtin_expect(gpuCmdBuf != nullptr && r->inFrame &&
                             gpuCmdBufOffset + CMDBUF_RESERVE_WORDS > gpuCmdBufSize, 0))
            nhFastCommandRoom(r, fx);
        uint64_t t0 = __builtin_expect(fx->prof != nullptr, 0) ? svcGetSystemTick() : 0;
        uint32_t first = r->batchStart;
        bool picaOk = false;
        if ((fx->usePica || fx->picaAll) && fx->hasPica &&
            !(r->flicker.flags & FLICKER_SLOW) && r->citroCleanValid &&
            gpuCmdBuf != nullptr && r->quadIndexOk) {
            uint32_t curFlags = CITRO_FLAGS;
            uint32_t cleanFlags = r->citroCleanFlags;
            uint32_t diffFlags = curFlags ^ cleanFlags;
            int32_t ploc = r->projectionLoc;
            bool projDirty = ((uint32_t) C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc] |
                              (uint32_t) C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 1] |
                              (uint32_t) C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 2] |
                              (uint32_t) C3D_FVUnifDirty[GPU_VERTEX_SHADER][ploc + 3]) != 0u;
            bool ready = (diffFlags == 0u && !projDirty && gpuCmdBufSize >= gpuCmdBufOffset + TEX_ONLY_DRAW_WORDS);
            if (__builtin_expect(!ready && fx->picaBind != 0u, 0)) {
                ready = nhPicaSyncState(r, fx, curFlags, cleanFlags, diffFlags, ploc, projDirty);
            }
            if (__builtin_expect(ready, 1)) {
                // Direct PICA200 unit-0 + indexed quad draw packet (matches drawWithTexture + putDrawQuads exactly).
                // Zero calls to C3D_TexSetFilter, drawWithTexture, osConvertVirtToPhys, or putDrawQuads!
                uint32_t* c = &gpuCmdBuf[gpuCmdBufOffset];
                fx->curTex->param = fx->curParam;
                c[0]  = fx->curBorder;
                c[1]  = GPUREG_TEXUNIT0_BORDER_COLOR | 0xF0000u | (4u << 20) | 0x80000000u;
                c[2]  = fx->curDim;
                c[3]  = fx->curParam;
                c[4]  = fx->curLod;
                c[5]  = fx->curPhys;
                c[6]  = fx->curFmt;
                c[7]  = GPUREG_TEXUNIT0_TYPE | 0xF0000u;
                c[8]  = CITRO_WORD(0x110) | (-(uint32_t) (CITRO_TEX(1) != nullptr) & 7u);
                c[9]  = GPUREG_TEXUNIT_CONFIG | 0xB0000u;
                c[10] = BIT(16);
                c[11] = GPUREG_TEXUNIT_CONFIG | 0x40000u;
                c[12] = GPU_GEOMETRY_PRIM;
                c[13] = GPUREG_PRIMITIVE_CONFIG | 0x20000u;
                c[14] = 1u;
                c[15] = GPUREG_RESTART_PRIMITIVE | 0xF0000u;
                c[16] = (r->quadIndexOffset + (first >> 2) * 12u) | 0x80000000u;
                c[17] = GPUREG_INDEXBUFFER_CONFIG | 0xF0000u;
                c[18] = (count >> 2) * 6u;
                c[19] = GPUREG_NUMVERTICES | 0xF0000u;
                c[20] = 0u;
                c[21] = GPUREG_VERTEX_OFFSET | 0xF0000u;
                c[22] = 0x100u;
                c[23] = GPUREG_GEOSTAGE_CONFIG | 0x20000u;
                c[24] = 0x100u;
                c[25] = GPUREG_GEOSTAGE_CONFIG2 | 0x20000u;
                c[26] = 0u;
                c[27] = GPUREG_START_DRAW_FUNC0 | 0x10000u;
                c[28] = 1u;
                c[29] = GPUREG_DRAWELEMENTS | 0xF0000u;
                c[30] = 1u;
                c[31] = GPUREG_START_DRAW_FUNC0 | 0x10000u;
                c[32] = 0u;
                c[33] = GPUREG_GEOSTAGE_CONFIG | 0x20000u;
                c[34] = 0u;
                c[35] = GPUREG_GEOSTAGE_CONFIG2 | 0x20000u;
                c[36] = 1u;
                c[37] = GPUREG_VTX_FUNC | 0xF0000u;
                c[38] = 0u;
                c[39] = GPUREG_PRIMITIVE_CONFIG | 0x80000u;
                c[40] = 0u;
                c[41] = GPUREG_PRIMITIVE_CONFIG | 0x80000u;
                gpuCmdBufOffset += 42u;
                picaOk = true;
                if (__builtin_expect(fx->prof != nullptr, 0)) fx->prof->cFlushPica++;
            }
        }
        if (__builtin_expect(!picaOk, 0)) {
            nxFastFlushSlow(r, fx, first, count);
        }
        r->boundTargetDrawn = true;
        r->drawnSinceSplit = true;
        r->frameStats.drawCalls++;
        if (fx->countStats) fx->stats->fastFlushes++;
        if (__builtin_expect(fx->prof != nullptr, 0)) fx->prof->tFlush += svcGetSystemTick() - t0;
    }
    r->batchStart = r->vertexCount;
    fx->curTex = nullptr;
    fx->curLin = 2;
    fx->hasPica = 0;
    fx->openKey = 0u;
}

static NX_COLD void nxFastEndSlow(CtrRenderer* r, NxFast* fx) {
    nxFastFlush(r, fx);
    r->batchTex = nullptr;
    r->batchTexes[0] = nullptr;
    r->batchTexCount = 1;
    r->batchMultiOk = true;
    r->batchPlainOnly = false;
    r->batchQuads = r->batchQuadsAuto = false;
    if (fx->curPremult || fx->covMode) {
        nhSetFastBlend(r, 0u, 0u);
        fx->curPremult = 0;
    }
    fx->open = 0;
    fx->openKey = 0u;
}

NX_INL void nxFastEnd(CtrRenderer* r, NxFast* fx) {
    if (__builtin_expect(fx->open != 0, 0)) nxFastEndSlow(r, fx);
}

static NX_COLD void nxFastOpenCold(CtrRenderer* r, NxFast* fx, uint8_t premult) {
    if (r->addHold.mode != ADD_HOLD_OFF || r->vertexCount != r->batchStart) flushBatch(r);
    fx->curTex = nullptr;
    fx->curLin = 2;
    fx->curPremult = 0;
    fx->hasPica = 0;
    fx->open = 1;
    fx->openKey = 0u;
    if (__builtin_expect(fx->covMode != 0, 0)) {
        nhSetFastBlend(r, premult, 1u);
        fx->curPremult = premult;
    }
}

static NX_COLD void nxFastSetupTexCold(CtrRenderer* r, NxFast* fx, C3D_Tex* tex, uint8_t effLin) {
    if (tex == &r->white && fx->usePica != 0) {
        if (__builtin_expect(nhWhiteData != tex->data, 0)) nhRefreshWhite(r);
        fx->curBorder = nhWhiteBorder;
        fx->curDim = nhWhiteDim;
        fx->curParam = nhWhiteParam;
        fx->curLod = nhWhiteLod;
        fx->curPhys = nhWhitePhys;
        fx->curFmt = nhWhiteFmt;
        fx->hasPica = 1;
    } else if (fx->picaAll != 0 && tex->data != nullptr) {
        GPU_TEXTURE_FILTER_PARAM f = (effLin != 0 && tex != &r->white) ? GPU_LINEAR : GPU_NEAREST;
        C3D_Tex tmp = *tex;
        C3D_TexSetFilter(&tmp, f, f);
        fx->curBorder = tmp.border;
        fx->curDim = tmp.dim;
        fx->curParam = tmp.param;
        fx->curLod = tmp.lodParam;
        fx->curPhys = nhLookupTexPhys(tex->data);
        fx->curFmt = (uint32_t) tmp.fmt;
        fx->hasPica = 1;
    } else {
        fx->hasPica = 0;
    }
}

_Static_assert(_Alignof(C3D_Tex) >= 4, "Neon-X batch keys reserve the texture pointer's low two bits");

NX_INL uintptr_t nhTexKey(const C3D_Tex* tex, uint8_t effLin, uint8_t premult) {
    return (uintptr_t) tex | (uintptr_t) effLin | ((uintptr_t) premult << 1);
}

static NX_HOT CtrVertex* nxFastAllocSlow(CtrRenderer* r, NxFast* fx, C3D_Tex* tex, uint8_t effLin,
                                         uint8_t premult, const NxTpagFast* tf) {
    if (__builtin_expect(!fx->open, 0)) nxFastOpenCold(r, fx, premult);
    if (fx->curTex != nullptr && r->vertexCount > r->batchStart) nxFastFlush(r, fx);
    if (__builtin_expect(r->vertexCount + 8u > r->vertexLimit, 0)) {
        makeVertexRoom(r, 8u);
        r->batchStart = r->vertexCount;
        fx->curTex = nullptr;
        fx->hasPica = 0;
        fx->openKey = 0u;
        nhFastRestore(r, fx);
    }
    if (__builtin_expect(gpuCmdBuf == nullptr || !r->inFrame, 0)) return nullptr;
    if (__builtin_expect(gpuCmdBufOffset + CMDBUF_RESERVE_WORDS > gpuCmdBufSize, 0))
        nhFastCommandRoom(r, fx);
    if (__builtin_expect(fx->curPremult != premult, 0)) {
        nhSetFastBlend(r, premult, fx->covMode);
        fx->curPremult = premult;
    }
    uint32_t pad = (4u - (r->vertexCount & 3u)) & 3u;
    r->vertexCount += pad;
    r->vertexUsed += pad;
    r->batchStart = r->vertexCount;
    fx->curTex = tex;
    fx->curLin = effLin;
    fx->openKey = nhTexKey(tex, effLin, premult);
    if (__builtin_expect(tf != nullptr, 1)) {
        fx->curBorder = tf->border;
        fx->curDim = tf->dim;
        fx->curParam = effLin ? tf->paramLin : tf->paramNear;
        fx->curLod = tf->lodParam;
        fx->curPhys = tf->physWord;
        fx->curFmt = tf->fmt;
        fx->hasPica = 1;
    } else {
        nxFastSetupTexCold(r, fx, tex, effLin);
    }
    CtrVertex* v = &r->vertices[r->vertexCount];
    r->vertexCount += 4u;
    r->vertexUsed += 4u;
    return v;
}

NX_INL CtrVertex* nxFastAllocQuad(CtrRenderer* r, NxFast* fx, C3D_Tex* tex, uint8_t lin, uint8_t premult) {
    uint8_t effLin = (tex == &r->white) ? 0u : lin;
    if (__builtin_expect(fx->openKey != nhTexKey(tex, effLin, premult) || r->vertexCount + 4u > r->vertexLimit, 0)) {
        return nxFastAllocSlow(r, fx, tex, effLin, premult, nullptr);
    }
    CtrVertex* v = &r->vertices[r->vertexCount];
    r->vertexCount += 4u;
    r->vertexUsed += 4u;
    return v;
}

static NX_COLD CtrVertex* nhFastAllocQuadCold(CtrRenderer* r, NxFast* fx, C3D_Tex* tex, uint8_t lin, uint8_t premult) {
    return nxFastAllocQuad(r, fx, tex, lin, premult);
}

NX_INL CtrVertex* nhFastAllocTpag(CtrRenderer* r, NxFast* fx, const NxTpagFast* tf, uint8_t lin, uint8_t premult) {
    C3D_Tex* tex = (C3D_Tex*) tf->tex;
    if (__builtin_expect(fx->openKey != nhTexKey(tex, lin, premult) || r->vertexCount + 4u > r->vertexLimit, 0)) {
        return nxFastAllocSlow(r, fx, tex, lin, premult, tf);
    }
    CtrVertex* v = &r->vertices[r->vertexCount];
    r->vertexCount += 4u;
    r->vertexUsed += 4u;
    return v;
}

NX_INL CtrVertex* nhFastAllocWhite(CtrRenderer* r, NxFast* fx) {
    C3D_Tex* tex = &r->white;
    if (__builtin_expect(fx->openKey != (uintptr_t) tex || r->vertexCount + 4u > r->vertexLimit, 0)) {
        return nxFastAllocSlow(r, fx, tex, 0u, 0u, nullptr);
    }
    CtrVertex* v = &r->vertices[r->vertexCount];
    r->vertexCount += 4u;
    r->vertexUsed += 4u;
    return v;
}

NX_INL void nxWriteQuad(CtrVertex* v, const float* px, const float* py, float u0, float v0, float u1, float v1, CtrColor c) {
    uint32_t rgba;
    memcpy(&rgba, &c, 4);
    v[0].x = px[0]; v[0].y = py[0]; v[0].z = 0.0f; v[0].u = u0; v[0].v = v0; memcpy(&v[0].r, &rgba, 4);
    v[1].x = px[1]; v[1].y = py[1]; v[1].z = 0.0f; v[1].u = u1; v[1].v = v0; memcpy(&v[1].r, &rgba, 4);
    v[2].x = px[2]; v[2].y = py[2]; v[2].z = 0.0f; v[2].u = u1; v[2].v = v1; memcpy(&v[2].r, &rgba, 4);
    v[3].x = px[3]; v[3].y = py[3]; v[3].z = 0.0f; v[3].u = u0; v[3].v = v1; memcpy(&v[3].r, &rgba, 4);
}

NX_INL void nhWriteRectRgba(CtrVertex* v, float x0, float y0, float x1, float y1,
                            float u0, float v0, float u1, float v1, uint32_t rgba) {
    v[0].x = x0; v[0].y = y0; v[0].z = 0.0f; v[0].u = u0; v[0].v = v0; memcpy(&v[0].r, &rgba, 4);
    v[1].x = x1; v[1].y = y0; v[1].z = 0.0f; v[1].u = u1; v[1].v = v0; memcpy(&v[1].r, &rgba, 4);
    v[2].x = x1; v[2].y = y1; v[2].z = 0.0f; v[2].u = u1; v[2].v = v1; memcpy(&v[2].r, &rgba, 4);
    v[3].x = x0; v[3].y = y1; v[3].z = 0.0f; v[3].u = u0; v[3].v = v1; memcpy(&v[3].r, &rgba, 4);
}

NX_INL void nxWriteRect(CtrVertex* v, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, CtrColor c) {
    uint32_t rgba;
    memcpy(&rgba, &c, 4);
    nhWriteRectRgba(v, x0, y0, x1, y1, u0, v0, u1, v1, rgba);
}

NX_INL bool nxStateFastOk(CtrRenderer* r, const NxGpuState* st) {
    return st->plainWorld && st->blendEnable &&
           (st->blendMode == bm_normal || st->blendMode == bm_add) &&
           !st->alphaTestEnable && !st->fogEnable && st->colorWriteMask == 0xFu &&
           !r->blendOverridden && r->base.currentShader < 0 && r->shaderFx == SHADER_FX_NONE &&
           r->palKind == PAL_NONE && r->filterOverride == 0 && r->opAlphaCut == 0 &&
           r->shrink.batchMode == 0 && !r->colorMask && !r->palSurfPass && r->crtPass == 0 &&
           r->batchTexB == nullptr && !(r->gameProjection && r->depth.active && r->base.runner != nullptr && r->boundSurface == r->base.runner->applicationSurfaceId) &&
           r->quadIndices != nullptr && r->quadIndexOk;
}

NX_INL bool nhClipRectUV(float* x0, float* y0, float* x1, float* y1,
                         float* u0, float* v0, float* u1, float* v1,
                         float cx0, float cy0, float cx1, float cy1) {
    float lx = *x0, rx = *x1, lu = *u0, ru = *u1;
    if (lx <= rx) {
        if (rx <= cx0 || lx >= cx1) return false;
        if (__builtin_expect(lx < cx0 || rx > cx1, 0)) {
            float du = (ru - lu) / (rx - lx);
            if (lx < cx0) { lu += (cx0 - lx) * du; lx = cx0; }
            if (rx > cx1) { ru -= (rx - cx1) * du; rx = cx1; }
        }
    } else {
        if (lx <= cx0 || rx >= cx1) return false;
        if (__builtin_expect(rx < cx0 || lx > cx1, 0)) {
            float du = (lu - ru) / (lx - rx);
            if (rx < cx0) { ru += (cx0 - rx) * du; rx = cx0; }
            if (lx > cx1) { lu -= (lx - cx1) * du; lx = cx1; }
        }
    }
    float ty = *y0, by = *y1, tv = *v0, bv = *v1;
    if (ty <= by) {
        if (by <= cy0 || ty >= cy1) return false;
        if (__builtin_expect(ty < cy0 || by > cy1, 0)) {
            float dv = (bv - tv) / (by - ty);
            if (ty < cy0) { tv += (cy0 - ty) * dv; ty = cy0; }
            if (by > cy1) { bv -= (by - cy1) * dv; by = cy1; }
        }
    } else {
        if (ty <= cy0 || by >= cy1) return false;
        if (__builtin_expect(by < cy0 || ty > cy1, 0)) {
            float dv = (tv - bv) / (ty - by);
            if (by < cy0) { bv += (cy0 - by) * dv; by = cy0; }
            if (ty > cy1) { tv -= (ty - cy1) * dv; ty = cy1; }
        }
    }
    *x0 = lx; *x1 = rx; *u0 = lu; *u1 = ru;
    *y0 = ty; *y1 = by; *v0 = tv; *v1 = bv;
    return true;
}

typedef struct {
    DpPut put;
    float cv[8], dx, dy; // dpTwocamView's sums, in PC pixels, and the camera's move
} NhPutIn;
enum { NH_PUTIN_MAX = TWOCAM_MAX + NX_MAX_EXTRA_CAMS };
_Static_assert(NH_PUTIN_MAX < 0xFFu, "putInIdx holds every camera");
static NhPutIn nhPutInPool[NH_PUTIN_MAX] __attribute__((section(".bss.neonx")));
static uint8_t nhPutInN __attribute__((section(".bss.neonx")));

typedef struct {
    DpPut put;
    float minX, minY, maxX, maxY;
    float offX, offY;
    float pClipX0, pClipY0, pClipX1, pClipY1;
    uint8_t panel; // 0=TOP, 1=BOTTOM
    uint8_t ok;
    uint8_t wide;
    uint8_t putInIdx; // 0xFF = none, else index into nhPutInPool[]
} NxCamPrep;

static NX_COLD void nxPrepCam(const CtrRenderer* r, DpState* d, const TwoCamCamera* c,
                              float viewX, float viewY, float cx, float cy, bool canCull,
                              bool wantPutIn, NxCamPrep* out) {
    out->ok = 0;
    out->wide = 0;
    out->putInIdx = 0xFFu;
    out->panel = c->panel == TWOCAM_PANEL_BOTTOM ? 1u : 0u;
    if (!c->on) return;
    uint32_t panel = out->panel ? CTR_PLACE_BOTTOM : CTR_PLACE_TOP;
    memset(&out->put, 0, sizeof(out->put));
    uint8_t savedInk = d->ink;
    d->ink = 0;
    uint32_t got = dpWhereAt(r, d, panel, c->clip, (float) c->dx, (float) c->dy, &out->put);
    d->ink = savedInk;
    if (got != 0) {
        // A committed corner glyph can still bind without this whole put (nxGlyphPut). Its clip still orders the pass.
        memcpy(out->put.clip, c->clip, sizeof(c->clip));
        out->minX = out->minY = -1.0e30f;
        out->maxX = out->maxY =  1.0e30f;
        return;
    }
    if (out->put.clip[0] < out->put.ox || out->put.clip[2] > out->put.ox + out->put.w) {
        out->wide = 1;
        if (out->put.clip[0] < out->put.ox) out->put.clip[0] = out->put.ox;
        if (out->put.clip[2] > out->put.ox + out->put.w) out->put.clip[2] = (int16_t) (out->put.ox + out->put.w);
        if (out->put.clip[0] >= out->put.clip[2]) return;
    }
    if (out->put.clip[1] >= out->put.clip[3]) return;
    if (canCull) {
        float pcX0 = (float) (out->put.clip[0] - c->dx);
        float pcX1 = (float) (out->put.clip[2] - c->dx);
        float pcY0 = (float) (out->put.clip[1] - c->dy);
        float pcY1 = (float) (out->put.clip[3] - c->dy);
        out->minX = viewX + (pcX0 - 3.0f) * cx;
        out->maxX = viewX + (pcX1 + 3.0f) * cx;
        out->minY = viewY + (pcY0 - 3.0f) * cy;
        out->maxY = viewY + (pcY1 + 3.0f) * cy;
        out->offX = (float) (c->dx - out->put.ox) * cx;
        out->offY = (float) c->dy * cy;
        out->pClipX0 = viewX + (float) (out->put.clip[0] - out->put.ox) * cx;
        out->pClipX1 = viewX + (float) (out->put.clip[2] - out->put.ox) * cx;
        out->pClipY0 = viewY + (float) out->put.clip[1] * cy;
        out->pClipY1 = viewY + (float) out->put.clip[3] * cy;
        // Each prepared camera has room for its stock alternate put. With integer moves and
        // a panel already accepted above, dpTwocamPut(in) cannot refuse (dpWhereAt).
        if (wantPutIn) {
            NhPutIn* pi = &nhPutInPool[nhPutInN];
            if (dpTwocamView(r, d, c, pi->cv) && dpTwocamDualAt(c, pi->cv)) {
                (void) dpTwocamPut(r, d, c, true, &pi->put);
                pi->put.clip[0] = out->put.clip[0];
                pi->put.clip[2] = out->put.clip[2];
                pi->dx = (float) c->dx;
                pi->dy = (float) c->dy;
                out->putInIdx = nhPutInN++;
            }
        }
    } else {
        out->minX = out->minY = -1.0e30f;
        out->maxX = out->maxY =  1.0e30f;
        out->offX = out->offY = 0.0f;
        out->pClipX0 = out->pClipY0 = -1.0e30f;
        out->pClipX1 = out->pClipY1 =  1.0e30f;
    }
    out->ok = 1;
}

NX_INL bool nxGlyphCorner(const NxCmd* cmd, uint32_t ci) {
    return cmd->op == NX_OP_GLYPHS && (cmd->flags & (1u << ci)) != 0;
}

// The command already chose the corner put. Unlike an ink estimate at replay, that choice does not depend on
// live view metadata or on whether the ordinary whole put can be made. Only glyphs need to rebuild it here.
// Null cannot happen in a slice that draws: a corner put (whole pixels, ink inside the view) is refused only by
// dpPanelAt, on state CtrNeonX_replayReady has checked. Lab builds count a broken invariant (glyphLost).
static NX_COLD const DpPut* nxGlyphPut(CtrRenderer* r, DpState* d, const NxReplayArgs* args, const NxCamPrep* cp,
                                     const NxCmd* cmd, bool fixedCam, DpPut* corner, int32_t* cid) {
    bool custom = *cid >= 0x100;
    uint32_t ci = custom ? (uint32_t) *cid - 0x100u : (uint32_t) *cid;
    if (fixedCam || !nxGlyphCorner(cmd, custom ? 0u : ci)) return &cp->put;
    *cid |= 0x1000;
    if (cp->putInIdx != 0xFFu) return &nhPutInPool[cp->putInIdx].put;
    const TwoCamCamera* c = custom ? &args->extraCams[ci] : &args->pair->cam[ci];
    return dpTwocamPut(r, d, c, true, corner) == 0 ? corner : nullptr;
}

// Primitive ink: the same box and growth as m0bTcPlace/m0bTcBounds, the same PC division
// as m0bTcInkOf, and dpOutOf itself. Do not substitute rendered geometry for the stock ink.
static NX_COLD const DpPut* nhPrimitivePutIn(const NxCamPrep* cp, const NxReplayArgs* args,
                                           const NxCmd* cmd, int32_t* cid) {
    float b[4] = { cmd->a < cmd->c ? cmd->a : cmd->c, cmd->b < cmd->d ? cmd->b : cmd->d,
                   cmd->a < cmd->c ? cmd->c : cmd->a, cmd->b < cmd->d ? cmd->d : cmd->b };
    float low, high;
    if (cmd->op == NX_OP_LINE || cmd->op == NX_OP_LINE_COLOR) {
        low = high = cmd->e > 0.0f ? cmd->e + 2.0f : 2.0f; // M0B_LINE(width)
    } else {
        (void) m0bRuleRect((cmd->flags & 1u) != 0u, &low, &high);
        if (cmd->op == NX_OP_TRIANGLE) {
            if (cmd->e < b[0]) b[0] = cmd->e;
            if (cmd->f < b[1]) b[1] = cmd->f;
            if (cmd->e > b[2]) b[2] = cmd->e;
            if (cmd->f > b[3]) b[3] = cmd->f;
        }
    }
    float pc[4] = { (b[0] - low - args->viewX) / args->cx, (b[1] - low - args->viewY) / args->cy,
                    (b[2] + high - args->viewX) / args->cx, (b[3] + high - args->viewY) / args->cy };
    const NhPutIn* pi = &nhPutInPool[cp->putInIdx];
    if (!dpOutOf(15u, pc, pi->cv, pi->dx, pi->dy)) {
        *cid |= 0x1000;
        return &pi->put;
    }
    return &cp->put;
}

NX_INL const DpPut* nhPickPutIn(const NxCamPrep* cp, const NxReplayArgs* args,
                               const NxCmd* cmd, int32_t* cid) {
    return __builtin_expect(cp->putInIdx != 0xFFu, 0) ? nhPrimitivePutIn(cp, args, cmd, cid) : &cp->put;
}

// The part's native ink was proved and divided at record time, with the original draw's state.
// Select the same alternate put as the camera path, before calculating the owner delta on it.
static NX_COLD const DpPut* nhPartSnapPutIn(const NxCamPrep* cp, const float* ink, int32_t* cid) {
    if (cp->putInIdx != 0xFFu) {
        const NhPutIn* pi = &nhPutInPool[cp->putInIdx];
        if (!dpOutOf(15u, ink, pi->cv, pi->dx, pi->dy)) {
            *cid |= 0x1000;
            return &pi->put;
        }
    }
    return &cp->put;
}

NX_INL void nxTouchTile(CtrRenderer* r, CtrTile* tile, uint32_t frame) {
    if (__builtin_expect(tile->lastUsedFrame != frame, 0)) {
        if (tile->lastUsedFrame + 1u == frame && tile->mirror == nullptr && r->textures.hotCount < CTR_HOT_MAX) {
            r->textures.hot[r->textures.hotCount++] = tile;
        }
        tile->lastUsedFrame = frame;
    }
}

static NX_COLD bool nxEmitMultiTiles(CtrRenderer* r, NxFast* fx, CtrPage* page,
                                     int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1,
                                     float sx0, float sy0, float sx1, float sy1,
                                     bool upright, const float* px, const float* py,
                                     float x0, float y0, float x1, float y1,
                                     uint8_t wantLin, uint8_t wantPremult, CtrColor col,
                                     float cMinX, float cMinY, float cMaxX, float cMaxY) {
    int32_t nTiles = (tx1 - tx0 + 1) * (ty1 - ty0 + 1);
    if (nTiles > 6) return false;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        for (int32_t tx = tx0; tx <= tx1; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (__builtin_expect(!tile->valid && tile->format != CTR_TILE_EMPTY, 0)) return false;
        }
    }
    float sw = sx1 - sx0, sh = sy1 - sy0;
    if (sw <= 0.0f || sh <= 0.0f) return true;
    int32_t tw = page->tileW, th = page->tileH;
    float ftw = (float) tw, fth = (float) th;
    float invW = 1.0f / ftw, invH = 1.0f / fth;
    float invSw = 1.0f / sw, invSh = 1.0f / sh;
    float dx = x1 - x0, dy = y1 - y0;
    uint32_t frame = r->textures.frame;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        float oy = (float) (ty * th);
        float cy0 = oy > sy0 ? oy : sy0;
        float cy1 = (oy + fth) < sy1 ? (oy + fth) : sy1;
        float t0 = (cy0 - sy0) * invSh, t1 = (cy1 - sy0) * invSh;
        float tv0 = (cy0 - oy) * invH, tv1 = (cy1 - oy) * invH;
        for (int32_t tx = tx0; tx <= tx1; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) continue;
            float ox = (float) (tx * tw);
            float cx0 = ox > sx0 ? ox : sx0;
            float cx1 = (ox + ftw) < sx1 ? (ox + ftw) : sx1;
            float s0 = (cx0 - sx0) * invSw, s1 = (cx1 - sx0) * invSw;
            float tu0 = (cx0 - ox) * invW, tu1 = (cx1 - ox) * invW;
            if (upright) {
                float qx0 = x0 + dx * s0, qx1 = x0 + dx * s1;
                float qy0 = y0 + dy * t0, qy1 = y0 + dy * t1;
                float mnX = qx0 < qx1 ? qx0 : qx1, mxX = qx0 < qx1 ? qx1 : qx0;
                float mnY = qy0 < qy1 ? qy0 : qy1, mxY = qy0 < qy1 ? qy1 : qy0;
                if (mxY <= cMinY || mnY >= cMaxY || mxX <= cMinX || mnX >= cMaxX) continue;
                nxTouchTile(r, tile, frame);
                CtrVertex* v = nxFastAllocQuad(r, fx, CtrTextures_drawTex(tile), wantLin, wantPremult);
                if (__builtin_expect(v == nullptr, 0)) return false;
                nxWriteRect(v, qx0, qy0, qx1, qy1, tu0, tv0, tu1, tv1, col);
            } else {
                float qx[4], qy[4];
                nxQuadPos(px, py, s0, t0, &qx[0], &qy[0]);
                nxQuadPos(px, py, s1, t0, &qx[1], &qy[1]);
                nxQuadPos(px, py, s1, t1, &qx[2], &qy[2]);
                nxQuadPos(px, py, s0, t1, &qx[3], &qy[3]);
                float mnY = nxMinF(nxMinF(qy[0], qy[1]), nxMinF(qy[2], qy[3]));
                float mxY = nxMaxF(nxMaxF(qy[0], qy[1]), nxMaxF(qy[2], qy[3]));
                if (mxY <= cMinY || mnY >= cMaxY) continue;
                nxTouchTile(r, tile, frame);
                CtrVertex* v = nxFastAllocQuad(r, fx, CtrTextures_drawTex(tile), wantLin, wantPremult);
                if (__builtin_expect(v == nullptr, 0)) return false;
                nxWriteQuad(v, qx, qy, tu0, tv0, tu1, tv1, col);
            }
            if (fx->countStats) fx->stats->fastTiles++;
        }
    }
    return true;
}

static NX_COLD bool nxEmitTilesOutlined(CtrRenderer* r, NxFast* fx, CtrPage* page,
                                        float sx0, float sy0, float sx1, float sy1,
                                        bool upright, const float* px, const float* py,
                                        float x0, float y0, float x1, float y1,
                                        uint8_t wantLin, uint8_t wantPremult, CtrColor col,
                                        float cMinX, float cMinY, float cMaxX, float cMaxY) {
    if (__builtin_expect(!page->layoutKnown || page->tiles == nullptr, 0)) return false;
    uint32_t frame = r->textures.frame;
    page->lastUsedFrame = frame;
    int32_t tw = page->tileW, th = page->tileH;
    float invW = 1.0f / (float) tw, invH = 1.0f / (float) th;
    int32_t tx0 = 0, tx1 = 0, ty0 = 0, ty1 = 0;
    if (page->tilesX > 1 || page->tilesY > 1) {
        tx0 = (int32_t) (sx0 * invW);
        tx1 = (int32_t) ((sx1 - 0.001f) * invW);
        ty0 = (int32_t) (sy0 * invH);
        ty1 = (int32_t) ((sy1 - 0.001f) * invH);
        if (tx0 < 0) tx0 = 0;
        if (ty0 < 0) ty0 = 0;
        if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
        if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
        if (__builtin_expect(tx0 > tx1 || ty0 > ty1, 0)) return true;
    }
    if (__builtin_expect(tx0 == tx1 && ty0 == ty1, 1)) {
        CtrTile* tile = &page->tiles[ty0 * page->tilesX + tx0];
        if (__builtin_expect(!tile->valid, 0)) return tile->format == CTR_TILE_EMPTY;
        nxTouchTile(r, tile, frame);
        float ox = (float) (tx0 * tw), oy = (float) (ty0 * th);
        CtrVertex* v = nxFastAllocQuad(r, fx, CtrTextures_drawTex(tile), wantLin, wantPremult);
        if (__builtin_expect(v == nullptr, 0)) return false;
        if (upright) nxWriteRect(v, x0, y0, x1, y1, (sx0 - ox) * invW, (sy0 - oy) * invH, (sx1 - ox) * invW, (sy1 - oy) * invH, col);
        else nxWriteQuad(v, px, py, (sx0 - ox) * invW, (sy0 - oy) * invH, (sx1 - ox) * invW, (sy1 - oy) * invH, col);
        if (fx->countStats) fx->stats->fastTiles++;
        return true;
    }
    return nxEmitMultiTiles(r, fx, page, tx0, ty0, tx1, ty1, sx0, sy0, sx1, sy1,
                            upright, px, py, x0, y0, x1, y1, wantLin, wantPremult, col,
                            cMinX, cMinY, cMaxX, cMaxY);
}

// A replay pass's kind, fixed by its caller: the cameras' panels (SPLIT), a group target's run (GROUP) or Fork A's
// logical prefix on Slice 2 (LOGICAL, CtrNeonX_replayLogical). GROUP and LOGICAL draw one fixed target.
enum { NX_PASS_SPLIT = 0u, NX_PASS_GROUP = 1u, NX_PASS_LOGICAL = 2u };

typedef struct {
    DpState*               d;
    RendererVtable*        inner;
    const TexturePageItem* tpags;
    NxGpuState*            curSt;
    NxGpuState*            wantSt;
    int32_t       curCamId;
    DpPut         curPut;
    float         cMinX, cMinY, cMaxX, cMaxY;
    uint8_t       panel;
    bool          stateDirty;
    bool          fastOk;
    bool          fineStateOk;
    bool          useFast;
    bool          fastSmart;
    bool          fastSmartAll;
    bool          fineBlack;    // NH_ASR_FINE_BLACKEN: fine ITEM_BLACKEN sprites from their resident copies (nhFineBlackenSprite)
    bool          spriteSnap;
    bool          replayV4;
    bool          useTpagPica;
    bool          picaAll;
    bool          fastTextLn;
    bool          stripBatch2;
    bool          stripV2;
    bool          batchV2;
    bool          tpagV2;
    bool          textSnap;
    bool          isGroup;
    bool          fixedCam;     // one fixed target, no camera puts (a GROUP or LOGICAL pass)
    bool          surfOk;
    bool          symCheck;
    bool          cnt;
    bool          gridOn;
    bool          gridPick;
    bool          gridLattice;
    bool          gmX;
    bool          gmY;
    bool          fontDirty;
    bool          lineDirty;
    uint32_t      tpagGen;
    float         grpShiftY;
    float         gmKx, gmOx, gmInvKx;
    float         gmKy, gmOy, gmInvKy;
    bool          lnHalf, lnProjOk, lnAlignOk;
    float         lnT, lnKx, lnKy, lnHx, lnHy;
    float         lnScaleX, lnScaleY, lnOrigX, lnOrigY;
    bool          smOk, smNative, smVert, smPow2X, smPow2Y, smUnit;
    float         smKx, smKy, smOx, smOy, smInvKx, smInvKy;
    NxFontSlot*   fontCache;
    float         botMinX, botMinY, botMaxX, botMaxY;
    uint32_t*     botSkip;
    NxReplayProf* prof;
    uint32_t      asrMask;
    NxAsrStats*   asrStats;
} NxPassCtx;

static NX_COLD void nhEnsureGridMap(CtrRenderer* r);

static NX_COLD void nhLoadPassLine(const CtrRenderer* r, NxPassCtx* pc) {
    pc->lnHalf = false;
    pc->lnProjOk = false;
    pc->lnAlignOk = false;
    if (r->boundTarget == nullptr || r->boundSurface < 0 || (uint32_t) r->boundSurface >= r->surfaceCount) return;
    const CtrSurface* s = &r->surfaces[r->boundSurface];
    if (!s->used || s->shift <= 0) return;
    pc->lnHalf = true;
    pc->lnT = (float) (1 << s->shift);
    const C3D_Mtx* m = &r->projection;
    if (!r->gameProjection || m->r[0].y != 0.0f || m->r[1].x != 0.0f ||
        m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f) return;
    union { uint32_t i; float f; } inv = { .i = (uint32_t) (127 - s->shift) << 23 };
    float kx = fabsf(m->r[0].x * 0.5f * (float) r->viewport.w) * inv.f;
    float ky = fabsf(m->r[1].y * 0.5f * (float) r->viewport.h) * inv.f;
    if (!(kx > 0.0f && ky > 0.0f)) return;
    pc->lnProjOk = true;
    pc->lnKx = kx; pc->lnKy = ky;
    pc->lnHx = 0.5f / kx; pc->lnHy = 0.5f / ky;
#ifdef ENABLE_WAD16
    if (s->shift == 1 && !s->windowed && !((s->width | s->height) & 1) &&
        r->viewport.x == 0 && r->viewport.y == 0 && r->viewport.w == s->width && r->viewport.h == s->height &&
        r->base.runner != nullptr &&
        (s->nativeScale || r->boundSurface == r->base.runner->applicationSurfaceId)) {
        pc->lnAlignOk = true;
        pc->lnScaleX = copysignf(2.0f * kx, m->r[0].x);
        pc->lnScaleY = copysignf(2.0f * ky, -m->r[1].y);
        float hw = 0.5f * (float) s->width, hh = 0.5f * (float) s->height;
        // Match z_utpolish_lineHalf's exact vmla.f32 (hw + w*hw) & vsub+vmul ((1-w)*hh) rounding!
        // Fixes 1-ULP reassociation flip on vertical box borders (e.g. ut_mettex top_475 x=53, 43 px).
        volatile float prodX = m->r[0].w * hw;
        volatile float wy = 1.0f - m->r[1].w;
        pc->lnOrigX = hw + prodX;
        pc->lnOrigY = wy * hh;
    }
#endif
}

// NH_R8_PICA_BIND loads the line state at its first use after a bind instead of at the bind. An op that can move what
// it reads (a state or slow op: projection, viewport, bound surface) first loads it as the bind saw it, so a line draws
// as it does with the bit off.
NX_INL void nhLineAsBound(const CtrRenderer* r, NxPassCtx* pc) {
    if (__builtin_expect(pc->lineDirty, 0)) {
        nhLoadPassLine(r, pc);
        pc->lineDirty = false;
    }
}

static NX_COLD void nhLoadPassSmart(const CtrRenderer* r, NxPassCtx* pc) {
    pc->smOk = false;
    pc->smNative = false;
    pc->smVert = r->smart.vertical;
    pc->smPow2X = false;
    pc->smPow2Y = false;
    pc->smUnit = false;
    pc->smKx = pc->smKy = pc->smOx = pc->smOy = pc->smInvKx = pc->smInvKy = 0.0f;
    if (!r->gameProjection || !r->smart.active) return;
    const C3D_Mtx* m = CTR_SMART_PLAN_VIEW(r);
    if (m->r[0].y != 0.0f || m->r[1].x != 0.0f || m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f) return;
    float kx = m->r[0].x * 0.5f * (float) r->viewport.w;
    float ky = -m->r[1].y * 0.5f * (float) r->viewport.h;
    if (kx == 0.0f || ky == 0.0f) return;
    pc->smKx = kx;
    pc->smKy = ky;
    pc->smOx = (m->r[0].w + 1.0f) * 0.5f * (float) r->viewport.w + (float) r->viewport.x;
    pc->smOy = (1.0f - m->r[1].w) * 0.5f * (float) r->viewport.h + (float) r->viewport.y;
    if ((pc->asrMask & NH_R8_PICA_BIND) != 0u) {
        pc->smInvKx = (pc->gmX && kx == pc->gmKx) ? pc->gmInvKx : (1.0f / kx);
        pc->smInvKy = (pc->gmY && ky == pc->gmKy) ? pc->gmInvKy : (1.0f / ky);
    } else {
        pc->smInvKx = 1.0f / kx;
        pc->smInvKy = 1.0f / ky;
    }
    pc->smPow2X = (nxFloatBits(kx) & 0x7FFFFFu) == 0u;
    pc->smPow2Y = (nxFloatBits(ky) & 0x7FFFFFu) == 0u;
    pc->smNative = (0 <= r->boundSurface && r->surfaces[r->boundSurface].shift > 0);
    pc->smOk = true;
    pc->smUnit = pc->smNative && kx == 1.0f && ky == 1.0f &&
                 pc->gridOn && pc->gmX && pc->gmY &&
                 pc->gmKx == 1.0f && pc->gmKy == 1.0f &&
                 pc->gmOx == pc->smOx && pc->gmOy == pc->smOy &&
                 fabsf(pc->smOx) < 4096.0f && fabsf(pc->smOy) < 4096.0f &&
                 pc->smOx == (float) (int32_t) pc->smOx && pc->smOy == (float) (int32_t) pc->smOy;
}

NX_INL void nhLoadPassGrid(const CtrRenderer* r, NxPassCtx* pc) {
    bool on = (r->gridHold == 0 && r->gridMap.on);
    pc->gridOn = on;
    if (on) {
        pc->gridPick = r->grid.pick;
#ifdef ENABLE_WAD16
        pc->gridLattice = (r->grid.pick && !r->smart.emitting && gridPcLattice(r));
#else
        pc->gridLattice = false;
#endif
        pc->gmX = r->gridMap.x;
        pc->gmY = r->gridMap.y;
        pc->gmKx = r->gridMap.kx; pc->gmOx = r->gridMap.ox; pc->gmInvKx = r->gridMap.invKx;
        pc->gmKy = r->gridMap.ky; pc->gmOy = r->gridMap.oy; pc->gmInvKy = r->gridMap.invKy;
    } else {
        pc->gridPick = false;
        pc->gridLattice = false;
        pc->gmX = pc->gmY = false;
    }
}

NX_INL float nhGridExcess(float s) {
    int32_t first = 16384 - (int32_t) (16384.5f - s);
    return s - (float) (first & ~1);
}

NX_INL bool nhGridDoubled(float quad, float src) {
    float q = fabsf(quad);
    if (GRID_SIZE_SLACK > fabsf(q - src)) return ((int32_t) src & 1) == 0;
    return GRID_SIZE_SLACK > fabsf(q - 2.0f * src) || GRID_SIZE_SLACK > fabsf(q - 4.0f * src);
}

// Zero-FDIV exact equivalent of gridPcCentre (ctr_renderer.c:4694) for whole-TPAG integer source rects.
NX_INL float nhGridPcAxisWhole(float a, float b, float src, float scaleEst) {
    float t = fabsf(b - a);
    if (__builtin_expect(!(scaleEst >= 0.5f && scaleEst < 16384.0f), 0)) return 0.0f;
    int32_t k = (int32_t) (scaleEst + 0.5f);
    if (k < 1 || !(GRID_SIZE_SLACK > fabsf(t - (float) k * src))) return 0.0f;
    float p = (k & 1) != 0 ? 1.0f : 2.0f;
    float mul = (k & 1) != 0 ? 1.0f : 0.5f;
    float lo = a < b ? a : b;
    float x = (0.5f - lo) * mul;
    return (x - (float) ((int32_t) (x + 16384.0f) - 16384)) * p - 0.5f * p;
}

// Exact equivalent of gridPcCentre for draw_sprite_part / strip rects (source edges may be fractional).
NX_INL float nhGridPcAxisPart(float a, float b, float s0, float s1) {
    float src = fabsf(s1 - s0), t = fabsf(b - a);
    if (s0 != (float) (int32_t) s0 || s1 != (float) (int32_t) s1 || !(src >= 1.0f)) return 0.0f;
    int32_t k = (int32_t) (t / src + 0.5f);
    if (k < 1 || !(GRID_SIZE_SLACK > fabsf(t - (float) k * src))) return 0.0f;
    float p = (k & 1) != 0 ? 1.0f : 2.0f;
    float mul = (k & 1) != 0 ? 1.0f : 0.5f;
    float lo = a < b ? a : b;
    float x = (0.5f - lo) * mul;
    return (x - (float) ((int32_t) (x + 16384.0f) - 16384)) * p - 0.5f * p;
}

static NX_COLD void nhSnapSpriteEven(const NxPassCtx* pc, float sw, float sh,
                                     float* x0, float* y0, float* x1, float* y1) {
    float fx0 = *x0, fy0 = *y0, fx1 = *x1, fy1 = *y1;
    float dx = pc->gmX ? -nhGridExcess(pc->gmKx * fx0 + pc->gmOx) * pc->gmInvKx : 0.0f;
    float dy = pc->gmY ? -nhGridExcess(pc->gmKy * fy0 + pc->gmOy) * pc->gmInvKy : 0.0f;
    if (((nxFloatBits(dx) | nxFloatBits(dy)) << 1) != 0u &&
        (!pc->gmX || nhGridDoubled((fx1 - fx0) * pc->gmKx, sw)) &&
        (!pc->gmY || nhGridDoubled((fy1 - fy0) * pc->gmKy, sh))) {
        *x0 = fx0 + dx; *x1 = fx1 + dx;
        *y0 = fy0 + dy; *y1 = fy1 + dy;
    }
}

NX_INL void nhSnapSpriteEvenHot(const NxPassCtx* pc, float sw, float sh,
                                float* x0, float* y0, float* x1, float* y1) {
    float fx0 = *x0, fy0 = *y0, fx1 = *x1, fy1 = *y1;
    float dx = pc->gmX ? -nhGridExcess(pc->gmKx * fx0 + pc->gmOx) * pc->gmInvKx : 0.0f;
    float dy = pc->gmY ? -nhGridExcess(pc->gmKy * fy0 + pc->gmOy) * pc->gmInvKy : 0.0f;
    if (((nxFloatBits(dx) | nxFloatBits(dy)) << 1) != 0u &&
        (!pc->gmX || nhGridDoubled((fx1 - fx0) * pc->gmKx, sw)) &&
        (!pc->gmY || nhGridDoubled((fy1 - fy0) * pc->gmKy, sh))) {
        *x0 = fx0 + dx; *x1 = fx1 + dx;
        *y0 = fy0 + dy; *y1 = fy1 + dy;
    }
}

// Exact inline gridSnapQuad for whole upright sprites (single noinline NX_HOT copy saves ~7 KB L1I!).
static NX_COLD void nhSnapSpriteRect(const NxPassCtx* pc, const TexturePageItem* tpags, int32_t ti,
                                     const NxTpagFast* tf, float xs, float ys,
                                     float* x0, float* y0, float* x1, float* y1, bool isFine);
static NX_COLD void nhSnapPartDelta(const NxPassCtx* pc, float x0, float y0, float x1, float y1,
                                    float s0x, float s0y, float s1x, float s1y, bool isFine,
                                    float* outDx, float* outDy);

// Inline fast path for whole upright sprites when gridPick && !isFine && source==target (zero ABI stack spill!).
NX_INL void nhSnapSpriteFast(const NxPassCtx* pc, const TexturePageItem* tpags, int32_t ti,
                             const NxTpagFast* tf, float xs, float ys,
                             float* x0, float* y0, float* x1, float* y1, bool isFine) {
    if (__builtin_expect(pc->gridPick && !isFine && (tf->smartOn & 2u) != 0u, 1)) {
        float fx0 = *x0, fy0 = *y0, fx1 = *x1, fy1 = *y1;
        float sw = tf->tgtW, sh = tf->tgtH;
        float dx = (pc->gmX && sw >= 1.0f)
                   ? nhGridPcAxisWhole(pc->gmKx * fx0 + pc->gmOx, pc->gmKx * fx1 + pc->gmOx, sw, fabsf(xs) * pc->gmKx) * pc->gmInvKx
                   : 0.0f;
        float dy = (pc->gmY && sh >= 1.0f)
                   ? nhGridPcAxisWhole(pc->gmKy * fy0 + pc->gmOy, pc->gmKy * fy1 + pc->gmOy, sh, fabsf(ys) * pc->gmKy) * pc->gmInvKy
                   : 0.0f;
        if (((nxFloatBits(dx) | nxFloatBits(dy)) << 1) != 0u) {
            *x0 = fx0 + dx; *x1 = fx1 + dx;
            *y0 = fy0 + dy; *y1 = fy1 + dy;
        }
        return;
    }
    nhSnapSpriteRect(pc, tpags, ti, tf, xs, ys, x0, y0, x1, y1, isFine);
}

// Zero-FDIV inline part/strip snap delta (uses known xs/ys scaleEst instead of t/src division & cold jump!).
NX_INL void nhSnapPartDeltaFast(const NxPassCtx* pc, float x0, float y0, float x1, float y1,
                                float s0x, float s0y, float sw, float sh, float xs, float ys,
                                bool isFine, float* outDx, float* outDy) {
    if (__builtin_expect(pc->gridPick && !isFine, 1)) {
        float dx = 0.0f, dy = 0.0f;
        if (pc->gmX && sw >= 1.0f && s0x == (float) (int32_t) s0x && sw == (float) (int32_t) sw) {
            dx = nhGridPcAxisWhole(pc->gmKx * x0 + pc->gmOx, pc->gmKx * x1 + pc->gmOx, sw, fabsf(xs) * pc->gmKx) * pc->gmInvKx;
        }
        if (pc->gmY && sh >= 1.0f && s0y == (float) (int32_t) s0y && sh == (float) (int32_t) sh) {
            dy = nhGridPcAxisWhole(pc->gmKy * y0 + pc->gmOy, pc->gmKy * y1 + pc->gmOy, sh, fabsf(ys) * pc->gmKy) * pc->gmInvKy;
        }
        *outDx = dx; *outDy = dy;
        return;
    }
    nhSnapPartDelta(pc, x0, y0, x1, y1, s0x, s0y, s0x + sw, s0y + sh, isFine, outDx, outDy);
}

static NX_COLD void nhSnapSpriteRect(const NxPassCtx* pc, const TexturePageItem* tpags, int32_t ti,
                                    const NxTpagFast* tf, float xs, float ys,
                                    float* x0, float* y0, float* x1, float* y1, bool isFine) {
    bool same = (tf->smartOn & 2u) != 0u;
    float sw = same ? tf->tgtW : (float) tpags[ti].sourceWidth;
    float sh = same ? tf->tgtH : (float) tpags[ti].sourceHeight;
    if (__builtin_expect(pc->gridPick && !isFine, 1)) {
        float fx0 = *x0, fy0 = *y0, fx1 = *x1, fy1 = *y1;
        float fsx = same ? 1.0f : tf->fineScaleX;
        float fsy = same ? 1.0f : tf->fineScaleY;
        float dx = (pc->gmX && sw >= 1.0f)
                   ? nhGridPcAxisWhole(pc->gmKx * fx0 + pc->gmOx, pc->gmKx * fx1 + pc->gmOx, sw, fabsf(xs) * fsx * pc->gmKx) * pc->gmInvKx
                   : 0.0f;
        float dy = (pc->gmY && sh >= 1.0f)
                   ? nhGridPcAxisWhole(pc->gmKy * fy0 + pc->gmOy, pc->gmKy * fy1 + pc->gmOy, sh, fabsf(ys) * fsy * pc->gmKy) * pc->gmInvKy
                   : 0.0f;
        if (((nxFloatBits(dx) | nxFloatBits(dy)) << 1) != 0u) {
            *x0 = fx0 + dx; *x1 = fx1 + dx;
            *y0 = fy0 + dy; *y1 = fy1 + dy;
        }
    } else {
        nhSnapSpriteEven(pc, sw, sh, x0, y0, x1, y1);
    }
}

// Precomputed per-axis run state for upright NX_OP_PLAIN_BATCH (exact GridPcRun outside loop).
typedef struct {
    bool  active;
    bool  evenMode;
    float src, kSrc, mul, p;
    float scaleEst;
} NhGridAxisRun;

NX_INL void nhGridRunInit(NhGridAxisRun* gr, bool axisOn, bool pcMode, float nomT, float src, float scaleEst) {
    gr->active = false;
    gr->evenMode = !pcMode;
    gr->src = src;
    gr->kSrc = -1.0f;
    gr->mul = 1.0f;
    gr->p = 1.0f;
    gr->scaleEst = scaleEst;
    if (!axisOn || !(src >= 1.0f)) return;
    if (pcMode) {
        if (scaleEst >= 0.5f && scaleEst < 16384.0f) {
            int32_t k = (int32_t) (scaleEst + 0.5f);
            if (k >= 1 && fabsf(nomT - (float) k * src) < 0.0625f) {
                gr->kSrc = (float) k * src;
                gr->mul = (k & 1) != 0 ? 1.0f : 0.5f;
                gr->p = (k & 1) != 0 ? 1.0f : 2.0f;
                gr->active = true;
            }
        }
    } else {
        gr->active = nhGridDoubled(nomT, src);
    }
}

NX_INL float nhGridRunDelta(const NhGridAxisRun* gr, float a, float b, float invK) {
    if (!gr->active) return 0.0f;
    float t = fabsf(b - a);
    if (GRID_SIZE_SLACK > fabsf(t - gr->kSrc)) {
        float lo = a < b ? a : b;
        float x = (0.5f - lo) * gr->mul;
        return ((x - (float) ((int32_t) (x + 16384.0f) - 16384)) * gr->p - 0.5f * gr->p) * invK;
    }
    return nhGridPcAxisWhole(a, b, gr->src, gr->scaleEst) * invK;
}

// Exact gridSnapQuad delta for upright draw_sprite_part / strips (cold: called from part/strip paths).
static NX_COLD void nhSnapPartDelta(const NxPassCtx* pc, float x0, float y0, float x1, float y1,
                                    float s0x, float s0y, float s1x, float s1y, bool isFine,
                                    float* outDx, float* outDy) {
    float dx = 0.0f, dy = 0.0f;
    if (pc->gridPick && !isFine) {
        if (pc->gmX) dx = nhGridPcAxisPart(pc->gmKx * x0 + pc->gmOx, pc->gmKx * x1 + pc->gmOx, s0x, s1x) * pc->gmInvKx;
        if (pc->gmY) dy = nhGridPcAxisPart(pc->gmKy * y0 + pc->gmOy, pc->gmKy * y1 + pc->gmOy, s0y, s1y) * pc->gmInvKy;
    } else {
        float tx = pc->gmX ? -nhGridExcess(pc->gmKx * x0 + pc->gmOx) * pc->gmInvKx : 0.0f;
        float ty = pc->gmY ? -nhGridExcess(pc->gmKy * y0 + pc->gmOy) * pc->gmInvKy : 0.0f;
        if (((nxFloatBits(tx) | nxFloatBits(ty)) << 1) != 0u &&
            (!pc->gmX || nhGridDoubled((x1 - x0) * pc->gmKx, s1x - s0x)) &&
            (!pc->gmY || nhGridDoubled((y1 - y0) * pc->gmKy, s1y - s0y))) {
            dx = tx; dy = ty;
        }
    }
    *outDx = dx; *outDy = dy;
}

NX_INL void nhSnapPartRect(const NxPassCtx* pc, float* x0, float* y0, float* x1, float* y1,
                           float s0x, float s0y, float s1x, float s1y, bool isFine) {
    float dx, dy;
    nhSnapPartDelta(pc, *x0, *y0, *x1, *y1, s0x, s0y, s1x, s1y, isFine, &dx, &dy);
    if (((nxFloatBits(dx) | nxFloatBits(dy)) << 1) != 0u) {
        *x0 += dx; *x1 += dx;
        *y0 += dy; *y1 += dy;
    }
}

// Fast-path drawSymmetric emission declared after nxBindCamState below.

static NX_COLD void nhResetFontCache(NxPassCtx* pc) {
    if (pc->fontCache != nullptr)
        for (uint32_t i = 0; i < NX_FONT_SLOTS; i++) pc->fontCache[i].fontIdx = -1;
}

NX_INL uint32_t nhRd32(const void* p, unsigned off) {
    uint32_t v;
    memcpy(&v, (const uint8_t*) p + off, 4u);
    return v;
}

// Compare two 56-byte DpPut structs in one word-wise pass (zero libc memcmp calls):
// returns 2 if identical, 1 if only clip[4] (bytes 28..35) differs, 0 if non-clip differs.
_Static_assert(__builtin_offsetof(DpPut, clip) == 28u, "Neon-X DpPut clip comparison");

NX_INL int nhPutCmpFast(const DpPut* a, const DpPut* b) {
    for (unsigned off = 0u; off < 28u; off += 4u)
        if (nhRd32(a, off) != nhRd32(b, off)) return 0;
    for (unsigned off = 36u; off < 56u; off += 4u)
        if (nhRd32(a, off) != nhRd32(b, off)) return 0;
    return (nhRd32(a, 28u) == nhRd32(b, 28u) && nhRd32(a, 32u) == nhRd32(b, 32u)) ? 2 : 1;
}

static NX_COLD void nhBindCamReloadCold(CtrRenderer* r, NxPassCtx* pc, bool lazy) {
    if (lazy) {
        pc->fontDirty = true;
        pc->lineDirty = pc->fastTextLn;
    } else {
        nhResetFontCache(pc);
        pc->fontDirty = false;
        if (pc->fastTextLn) nhLoadPassLine(r, pc);
        pc->lineDirty = false;
    }
    if (pc->spriteSnap || (pc->asrMask & (NH_R3_FINE_HOT | NH_R3_FINE_TEXT | NH_R9_FINE_BLK_MULTI)) != 0u) {
        nhEnsureGridMap(r);
        nhLoadPassGrid(r, pc);
    }
    if ((pc->asrMask & (NH_R3_FINE_HOT | NH_R3_FINE_TEXT | NH_R9_FINE_BLK_MULTI)) != 0u) {
        nhLoadPassSmart(r, pc);
    }
}

static NX_HOT bool nxBindCamStatePut(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                     NxFast* fx, NxPassCtx* pc, const NxCamPrep* cp,
                                     const DpPut* put, int32_t cid) {
    if (__builtin_expect(pc->stateDirty, 0)) {
        nxFastEnd(r, fx);
        CtrNeonX_applyState(&r->base, inner, pc->curSt, pc->wantSt);
        pc->stateDirty = false;
    }
    if (__builtin_expect(pc->fixedCam, 0)) return true;
    if (__builtin_expect(pc->curCamId != cid, 0)) {
        int putEq = (pc->curCamId >= 0) ? nhPutCmpFast(&pc->curPut, put) : 0;
        if (putEq == 2) {
            pc->curCamId = cid;
            pc->cMinX = cp->minX; pc->cMinY = cp->minY; pc->cMaxX = cp->maxX; pc->cMaxY = cp->maxY;
            if (__builtin_expect(pc->prof != nullptr, 0)) pc->prof->cBindHit++;
            return true;
        }
        uint64_t t0 = __builtin_expect(pc->prof != nullptr, 0) ? svcGetSystemTick() : 0;
        bool lazy = (pc->asrMask & NH_R8_PICA_BIND) != 0u;
        bool clipOnly = (putEq == 1 && lazy);
        nxFastEnd(r, fx);
        uint32_t got = dpPutSet(r, d, put);
        if (__builtin_expect(pc->prof != nullptr, 0)) {
            pc->prof->tBindCam += svcGetSystemTick() - t0;
            pc->prof->cBindSet++;
        }
        if (got != DP_PLACED) {
            // dpSet can move the target or viewport before dpShift refuses the projection.
            pc->curCamId = -1;
            pc->lineDirty = false;
            return false;
        }
        if (clipOnly) {
            if (pc->asrStats != nullptr) pc->asrStats->r8BindClip++;
        } else {
            nhBindCamReloadCold(r, pc, lazy);
        }
        pc->curCamId = cid;
        pc->curPut = *put;
        pc->cMinX = cp->minX; pc->cMinY = cp->minY; pc->cMaxX = cp->maxX; pc->cMaxY = cp->maxY;
    }
    return true;
}

NX_INL void nhUpdateFineState(CtrRenderer* r, NxPassCtx* pc) {
    const NxGpuState* ws = pc->wantSt;
    pc->fineStateOk = !pc->isGroup && ws->blendEnable &&
                      ws->blendFactors.src == bm_src_alpha &&
                      ws->blendFactors.dst == bm_inv_src_alpha &&
                      !ws->fogEnable &&
                      r->shaderFx == SHADER_FX_NONE &&
                      r->palKind == PAL_NONE;
}

NX_INL bool nxBindCamStatePutFast(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                  NxFast* fx, NxPassCtx* pc, const NxCamPrep* cp,
                                  const DpPut* put, int32_t cid) {
    if (__builtin_expect(!pc->stateDirty && (pc->isGroup || pc->curCamId == cid), 1)) return true;
    return nxBindCamStatePut(r, d, inner, fx, pc, cp, put, cid);
}

NX_INL bool nxBindCamState(CtrRenderer* r, DpState* d, RendererVtable* inner,
                           NxFast* fx, NxPassCtx* pc, const NxCamPrep* cp, int32_t cid) {
    if (__builtin_expect(!pc->stateDirty && (pc->isGroup || pc->curCamId == cid), 1)) return true;
    return nxBindCamStatePut(r, d, inner, fx, pc, cp, &cp->put, cid);
}

// Fast-path drawSymmetric emission (ctr_renderer.c:11638) so symmetric sprites stay on the fast path.
// Returns: 1 = emitted sym quad, 0 = sym not applicable (draw normal), -1 = fallback to inner->drawSprite.
static NX_COLD int nhTryEmitSymSprite(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                      NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                      const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp,
                                      uint16_t symSt, float x0, float y0, float x1, float y1,
                                      uint32_t color, float alpha) {
    if (r->magnifier.active || r->symTex == nullptr) return -1;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return 1;
    if (!pc->gridOn || !pc->gmX) return 0;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    float w = (x1 - x0) * pc->gmKx;
    if (fabsf(fabsf(w) - sw) > 0.001f) return 0;
    nhSnapSpriteEven(pc, sw, sh, &x0, &y0, &x1, &y1);
    float left = x0 < x1 ? x0 : x1;
    float sdx = -nhGridExcess(pc->gmKx * left + pc->gmOx) * pc->gmInvKx;
    x0 += sdx; x1 += sdx;
    C3D_Tex* copy = &r->symTex[symSt - 2u];
    CtrVertex* v = nxFastAllocQuad(r, fx, copy, 0u, 0u);
    if (__builtin_expect(v == nullptr, 0)) return -1;
    float u1 = (float) (tp->sourceWidth / 2) / (float) copy->width;
    float v1 = sh / (float) copy->height;
    nxWriteRect(v, x0, y0, x1, y1, 0.0f, 0.0f, u1, v1, nxMakeColor(color, alpha));
    if (pc->cnt) { args->stats->fastTiles++; args->stats->fastSprites++; }
    return 1;
}

#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
static NX_COLD bool nhNeedsSmalltextSprite(int32_t ti) {
    uint32_t t1 = (uint32_t) ti + 1u;
    if (t1 == (uint32_t) CtrSc_stKr || t1 == (uint32_t) CtrSc_stCardTpag[0] || t1 == (uint32_t) CtrSc_stCardTpag[1] ||
        CtrSc_stArtHas(ti)) {
        return true;
    }
    return CtrSc_stSoulOn && CtrSc_stSoulMap != nullptr && (uint32_t) ti < CtrSc_stSoulMapCount && CtrSc_stSoulMap[ti] != 0u;
}

static NX_COLD bool nhPixgridShows(float s) {
    int32_t first = 16384 - (int32_t) (16384.5f - s);
    return (first & 1) == 0 || fabsf(s - (float) first) > 0.25f;
}

// Inline ctr_pixgrid.c (battle-background grid frames 0 & 1) emission inside NxFast (zero slow-path fallback!).
// Returns: 1 = emitted, 0 = !keep (draw normal), -1 = tile/vertex fail (fallback to slow_op).
static NX_COLD int nhEmitPixgrid(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc, const NxReplayArgs* args,
                                 const TexturePageItem* tpags, int32_t ti, const NxTpagFast* tf,
                                 float x, float y, float ox, float oy, float xs, float ys,
                                 uint32_t color, float alpha, uint8_t wantLin, uint8_t wantPremult,
                                 float gyShift) {
    bool keep = (xs == 1.0f && ys == 1.0f && (color & 0xFFFFFFu) == 0xFFFFFFu && alpha >= 1.0f &&
                 wantLin == 0u && wantPremult == 0u && (tf->sst & ITEM_FINE) == 0u &&
                 pc->wantSt->blendMode == bm_normal && pc->gridOn && pc->gridPick &&
                 pc->gmX && pc->gmY && fabsf(pc->gmKx - 1.0f) <= 0.0001f && fabsf(pc->gmKy - 1.0f) <= 0.0001f);
    if (!keep) return 0;
    const uint32_t* runs = args->pixgridRuns;
    if (runs == nullptr) return -1;
    const TexturePageItem* tp = &tpags[ti];
    CtrPage* pg = (CtrPage*) tf->pg;
    if (!pg->layoutKnown || pg->tiles == nullptr) return -1;
    int32_t frame = (tf->smartOn & 0x04u) != 0u ? 0 : 1;
    CtrColor col = nxMakeColor(color, alpha);
    float dummy[4];
    dummy[0] = dummy[1] = dummy[2] = dummy[3] = 0.0f;
    float s0x = (float) tp->sourceX, s0y = (float) tp->sourceY;
    float s1x = s0x + (float) tp->sourceWidth, s1y = s0y + (float) tp->sourceHeight;
    float left = x + (float) tp->targetX - ox;
    float top = y + (float) tp->targetY - oy + gyShift;
    float wFull = (float) tp->targetWidth, hFull = (float) tp->targetHeight;
    float cMinX = pc->cMinX, cMinY = pc->cMinY + gyShift, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY + gyShift;
    if (frame == 0) {
        for (int32_t k = 0; k < 2; k++) {
            float ax0 = left - (k == 0 ? 1.0f : 0.0f), ay0 = top - (k != 0 ? 1.0f : 0.0f);
            float ax1 = ax0 + wFull, ay1 = ay0 + hFull;
            nhSnapSpriteRect(pc, tpags, ti, tf, 1.0f, 1.0f, &ax0, &ay0, &ax1, &ay1, false);
            if (!nxEmitTilesOutlined(r, fx, pg, s0x, s0y, s1x, s1y, true, dummy, dummy,
                                     ax0, ay0, ax1, ay1, 0u, 0u, col, cMinX, cMinY, cMaxX, cMaxY)) return -1;
        }
    }
    float mx0 = left, my0 = top, mx1 = left + wFull, my1 = top + hFull;
    nhSnapSpriteRect(pc, tpags, ti, tf, 1.0f, 1.0f, &mx0, &my0, &mx1, &my1, false);
    if (!nxEmitTilesOutlined(r, fx, pg, s0x, s0y, s1x, s1y, true, dummy, dummy,
                             mx0, my0, mx1, my1, 0u, 0u, col, cMinX, cMinY, cMaxX, cMaxY)) return -1;
    int32_t endI = frame != 0 ? 23 : 1;
    for (int32_t i = frame; i < endI; i++) {
        uint32_t run = runs[i];
        float rx = (float) (run & 1023u);
        float ry = (float) ((run >> 10) & 255u);
        float length = (float) (((run >> 18) & 255u) + 1u);
        bool row = (run >> 26) != 0u;
        float rw = row ? length : 1.0f, rh = row ? 1.0f : length;
        for (int32_t k = frame != 0 ? 0 : 2; k < 3; k++) {
            float cx = left + rx - (k != 1 ? 1.0f : 0.0f);
            float cy = top + ry - (k != 0 ? 1.0f : 0.0f);
            if ((!row || k != 1) && !nhPixgridShows(pc->gmKx * cx + pc->gmOx)) continue;
            if ((row || k != 0) && !nhPixgridShows(pc->gmKy * cy + pc->gmOy)) continue;
            float qx0 = cx, qy0 = cy, qx1 = cx + rw, qy1 = cy + rh;
            float ps0x = s0x + rx, ps0y = s0y + ry, ps1x = ps0x + rw, ps1y = ps0y + rh;
            nhSnapPartRect(pc, &qx0, &qy0, &qx1, &qy1, ps0x, ps0y, ps1x, ps1y, false);
            if (!nxEmitTilesOutlined(r, fx, pg, ps0x, ps0y, ps1x, ps1y, true, dummy, dummy,
                                     qx0, qy0, qx1, qy1, 0u, 0u, col, cMinX, cMinY, cMaxX, cMaxY)) return -1;
        }
    }
    if (pc->cnt) args->stats->fastSprites++;
    return 1;
}
#endif

// Exact inline ctr_boxedge.c thin-bar adjustment for stretched opaque upright sprites (|xs|>2.5 || |ys|>2.5).
static NX_COLD void nhApplyBoxedge(const CtrRenderer* r, const TexturePageItem* tp,
                                   float ox, float oy, float* xs, float* ys,
                                   float* x0, float* y0, float* x1, float* y1) {
    (void) ox; (void) oy;
    int32_t id = r->boundSurface;
    if (r->boundTarget == nullptr || id < 0 || (uint32_t) id >= r->surfaceCount) return;
    const CtrSurface* s = &r->surfaces[id];
    int32_t shift = s->shift;
    const C3D_Mtx* m = &r->projection;
    if (!s->used || shift <= 0 || shift > 4 || !r->gameProjection ||
        m->r[0].y != 0.0f || m->r[1].x != 0.0f || m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f ||
        tp->targetWidth == 0 || tp->targetHeight == 0 || tp->sourceWidth == 0 || tp->sourceHeight == 0) return;
    float kx = m->r[0].x * 0.5f * (float) r->viewport.w;
    float ky = -m->r[1].y * 0.5f * (float) r->viewport.h;
    if (!(kx > 0.0f && ky > 0.0f)) return;
    float t = (float) (1 << shift);
    float ex = fabsf((*x1 - *x0) * kx / t);
    float ey = fabsf((*y1 - *y0) * ky / t);
    bool vert = ex > ey;
    float across = vert ? ey : ex, along = vert ? ex : ey;
    float scaleAlong = fabsf(vert ? *xs : *ys);
    int32_t srcAcross = vert ? tp->sourceHeight : tp->sourceWidth;
    if (1.0f > across || across >= 3.5f || 8.0f > along || 4.0f * across > along || 2.5f >= scaleAlong) return;
    if (srcAcross > 1 && across >= 0.99f * (float) srcAcross) return;
    float grow = (float) (int32_t) (across + 0.5f + 1.0f / 64.0f) - across;
    if (1.0f / 64.0f > grow && grow > -1.0f / 64.0f) return;
    float gx = grow * t / kx, gy = grow * t / ky;
    if (*x1 >= *x0) *x1 += gx; else *x0 += gx;
    if (*y1 >= *y0) *y1 += gy; else *y0 += gy;
    *xs = (*x1 - *x0) / (float) tp->targetWidth;
    *ys = (*y1 - *y0) / (float) tp->targetHeight;
}

// Whether the replay fits a sprite as boxedge would: its own test, never for a draw the admission proved boxedge leaves
// as it came (NX_SPRITE_KEEP_BOXEDGE). A proved no-op must not go through this approximation: subtracting the
// world-space endpoints can round differently from the stock fitter's local endpoints, even with the same projection.
NX_INL bool nhReplayWantsBoxedge(const NxCmd* cmd, bool spriteSnap, float xs, float ys, float alpha, int32_t blendMode,
                                 uint8_t smartOn) {
    return spriteSnap && (fabsf(xs) > 2.5f || fabsf(ys) > 2.5f) && alpha >= 1.0f && blendMode == bm_normal &&
           (smartOn & 0x20u) == 0u && (cmd->flags & NX_SPRITE_KEEP_BOXEDGE) == 0u;
}

NX_COLD bool CtrNeonX_hasVerdicts(const Renderer* renderer) {
    return ((const CtrRenderer*) renderer)->smart.itemState != nullptr;
}
NX_COLD bool CtrNeonX_isSharp(const Renderer* renderer, int32_t item) {
    return ((const CtrRenderer*) renderer)->smart.itemState[item] == NX_VERDICT_SHARP;
}

NX_INL void nhSetReplayVerdict(CtrRenderer* r, NxTpagFast* tab, NxTpagFast* local, int32_t item, uint8_t verdict) {
    r->smart.itemState[item] = verdict;
    if (!r->smart.active) return;
    if (local->tpag == item) local->sst = verdict;
    if (tab != nullptr) {
        NxTpagFast* tf = &tab[(uint32_t) item & (NX_TPAG_SLOTS - 1u)];
        if (tf->tpag == item) tf->sst = verdict;
    }
}

// Save the live value, not the recorder's: an earlier replayed Smooth sprite can have just classified the item.
// CPU state alone: the quads already written keep theirs, so no batch ends here.
static NX_COLD void nhReplayVerdict(CtrRenderer* r, NxCmd* cmd, NxTpagFast* tab, NxTpagFast* local) {
    _Static_assert(NX_VERDICT_SHARP == ITEM_KNOWN, "a sharp verdict is ITEM_KNOWN alone");
    if (cmd->op == NX_OP_SHARP_SET) {
        cmd->color = r->smart.itemState[cmd->tpag];
        nhSetReplayVerdict(r, tab, local, cmd->tpag, NX_VERDICT_SHARP);
        return;
    }
    for (uint32_t back = cmd->u0; back != 0u; back = cmd->u0) {
        cmd -= back;
        nhSetReplayVerdict(r, tab, local, cmd->tpag, (uint8_t) cmd->color);
    }
}

static NX_COLD void nxReplayStateOp(CtrRenderer* r, RendererVtable* inner, NxFast* fx,
                                    NxPassCtx* pc, NxCmd* cmd, const float* aux, NxTpagFast* tab, NxTpagFast* local) {
    if (cmd->op >= NX_OP_SHARP_SET) {
        nhReplayVerdict(r, cmd, tab, local);
        return;
    }
    NxGpuState* wantSt = pc->wantSt;
    nhLineAsBound(r, pc);
    switch (cmd->op) {
        case NX_OP_BLEND_MODE:
        case NX_OP_BLEND_EXT:
            nxBlendCommand(wantSt, cmd);
            break;
        case NX_OP_BLEND_ENABLE: wantSt->blendEnable = cmd->flags != 0; break;
        case NX_OP_TEX_FILTER:   wantSt->texFilter = cmd->flags != 0; break;
        case NX_OP_ALPHA_TEST:   wantSt->alphaTestEnable = cmd->flags != 0; break;
        case NX_OP_ALPHA_REF:    wantSt->alphaTestRef = cmd->flags; break;
        case NX_OP_COLOR_WRITE:  wantSt->colorWriteMask = cmd->flags; break;
        case NX_OP_FOG:
            wantSt->fogEnable = cmd->flags != 0;
            wantSt->fogColor = cmd->color;
            break;
        case NX_OP_MATRIX:
            if (cmd->tpag == MATRIX_WORLD) {
                memcpy(wantSt->world.m, &aux[cmd->u0], 64);
                wantSt->plainWorld = CtrNeonX_isPlainMatrix(wantSt->world.m);
            } else {
                nxFastEnd(r, fx);
                Matrix4f mm;
                memcpy(mm.m, &aux[cmd->u0], 64);
                inner->setMatrix(&r->base, cmd->tpag, mm);
            }
            break;
        default: break;
    }
    pc->stateDirty = true;
    if ((pc->asrMask & NH_R8_PICA_BIND) != 0u) {
        pc->fontDirty = true;
    } else {
        nhResetFontCache(pc);
        pc->fontDirty = false;
    }
    pc->fastOk = pc->useFast && pc->surfOk && nxStateFastOk(r, wantSt);
    nhUpdateFineState(r, pc);
}

static NX_COLD void nxReplayPanelFill(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                      NxFast* fx, NxPassCtx* pc, uint32_t panel, const NxCmd* cmd) {
    nxFastEnd(r, fx);
    if (pc->stateDirty) {
        CtrNeonX_applyState(&r->base, inner, pc->curSt, pc->wantSt);
        pc->stateDirty = false;
    }
    CtrPlacePiece p = { .op = CTR_PLACE_FILL, .panel = (uint8_t) panel, .alpha = 255u,
                       .fillKind = CTR_PLACE_FILL_COLOR, .fillColor = cmd->color, .fillAlpha = cmd->h };
    // The recorder admitted this App panel; a panel lost by replay time is dropped here uncounted, as the slice is.
    // This clip is exactly {0,0,w,h} after dpSet subtracts ox, and dpPlaceFill uses dpNone (no shift to refuse).
    if (CtrNeonX_panelClip(&r->base, panel, p.clip)) (void) dpFillPiece(r, d, &p);
    pc->curCamId = -1;
    nhResetFontCache(pc);
    pc->fontDirty = false;
}

static NX_COLD bool nhCheckInkCold(const CtrRenderer* r, const TexturePageItem* tp, int32_t ti) {
    if (r->smart.itemInk == nullptr || tp->sourceWidth == 0 || tp->sourceHeight == 0) return false;
    const uint8_t* ink = r->smart.itemInk[ti];
    return ink != nullptr &&
           (uint32_t) ink[0] < (uint32_t) ink[2] && (uint32_t) ink[0] < (uint32_t) tp->sourceWidth &&
           (uint32_t) ink[1] < (uint32_t) ink[3] && (uint32_t) ink[1] < (uint32_t) tp->sourceHeight;
}

// Populate persistent 512-slot NxTpagFast entry (runs once per unique tpag per load/promotion; cold!).
static NX_COLD bool nhPopulateTpag(CtrRenderer* r, const TexturePageItem* tpags, uint32_t pageCount,
                                   bool smartOn, const uint8_t* smartState, int32_t ti, NxTpagFast* tf) {
    const TexturePageItem* tp = &tpags[ti];
    if (__builtin_expect((uint32_t) tp->texturePageId >= pageCount, 0)) { tf->tpag = -1; return false; }
    CtrPage* pg = &r->textures.pages[tp->texturePageId];
    tf->tpag = ti;
    tf->pg = pg;
    tf->tile = nullptr;
    tf->tex = nullptr;
    tf->texData = nullptr;
    uint8_t sflags = (uint8_t) ((smartOn ? 1u : 0u) |
                                ((tp->sourceWidth == tp->targetWidth && tp->sourceHeight == tp->targetHeight) ? 2u : 0u) |
                                (((tp->sourceWidth | tp->sourceHeight) & 1) == 0 ? 0x80u : 0u));
    if (smartOn && nhCheckInkCold(r, tp, ti)) sflags |= 0x40u;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    if (ti == CtrSc_pixgridSlot[(ti & 8) >> 2]) {
        sflags |= (ti == CtrSc_pixgridSlot[1]) ? 0x04u : 0x08u;
    }
    {
        uint32_t t1 = (uint32_t) ti + 1u;
        if (t1 == (uint32_t) CtrSc_stKr || t1 == (uint32_t) CtrSc_stCardTpag[0] || t1 == (uint32_t) CtrSc_stCardTpag[1] ||
            CtrSc_stArtHas(ti) ||
            (CtrSc_stSoulMap != nullptr && (uint32_t) ti < CtrSc_stSoulMapCount && CtrSc_stSoulMap[ti] != 0u)) {
            sflags |= 0x10u;
        }
    }
    {
        DataWin* dw = r->base.dataWin;
        if (dw != nullptr && (nhThinDw != dw || nhThinSpr != dw->sprt.sprites)) {
            nhThinDw = dw;
            nhThinSpr = dw->sprt.sprites;
            nhThinItem = -1;
            for (uint32_t si = 0; si < dw->sprt.parsedCount; si++) {
                const Sprite* sp = &dw->sprt.sprites[si];
                if (!sp->present || sp->width != 5 || sp->height != 5 || sp->textureCount != 1 ||
                    sp->name == nullptr || sp->tpagIndices == nullptr) continue;
                uint32_t h = 2166136261u, len = 0u;
                for (const unsigned char* p = (const unsigned char*) sp->name; *p != 0; p++) {
                    h = (h ^ *p) * 16777619u;
                    len++;
                }
                if (len == 10u && h == 0xbf686d03u) { nhThinItem = sp->tpagIndices[0]; break; }
            }
        }
        if (ti >= 0 && ti == nhThinItem) sflags |= 0x20u;
    }
#endif
    tf->smartOn = sflags;
    tf->sst = smartOn ? (smartState != nullptr ? smartState[ti] : 0u) : 0x80u;
    uint8_t spFlags = (r->symState != nullptr && r->symState[ti] == SYM_STATE_PLAIN) ? 1u : 0u;
    {
        const uint32_t* tbits = Thinrule_table.bits;
        if (tbits == nullptr) {
            if (Thinrule_table.count == 0u) spFlags |= 2u;
        } else {
            uint32_t tbit = thinruleHash((uint32_t) tp->sourceX, (uint32_t) tp->sourceY);
            if (((tbits[tbit >> 5] >> (tbit & 31u)) & 1u) == 0u) spFlags |= 2u;
        }
    }
    tf->symPlain = spFlags;
    tf->tgtX = (float) tp->targetX;
    tf->tgtY = (float) tp->targetY;
    tf->tgtW = (float) tp->targetWidth;
    tf->tgtH = (float) tp->targetHeight;
    tf->fineScaleX = (tp->sourceWidth == tp->targetWidth || tp->sourceWidth == 0)
                     ? 1.0f : tf->tgtW / (float) tp->sourceWidth;
    tf->fineScaleY = (tp->sourceHeight == tp->targetHeight || tp->sourceHeight == 0)
                     ? 1.0f : tf->tgtH / (float) tp->sourceHeight;
    tf->mode = 0;
    tf->validGen = 0u;
    if (__builtin_expect(!pg->layoutKnown || pg->tiles == nullptr, 0)) return true;
    uint32_t frame = r->textures.frame;
    pg->lastUsedFrame = frame;
    int32_t tw = pg->tileW, th = pg->tileH;
    float invW = 1.0f / (float) tw, invH = 1.0f / (float) th;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY;
    float sx1 = sx0 + (float) tp->sourceWidth, sy1 = sy0 + (float) tp->sourceHeight;
    int32_t tx0 = 0, tx1 = 0, ty0 = 0, ty1 = 0;
    if (pg->tilesX > 1 || pg->tilesY > 1) {
        tx0 = (int32_t) (sx0 * invW);
        tx1 = (int32_t) ((sx1 - 0.001f) * invW);
        ty0 = (int32_t) (sy0 * invH);
        ty1 = (int32_t) ((sy1 - 0.001f) * invH);
        if (tx0 < 0) tx0 = 0;
        if (ty0 < 0) ty0 = 0;
        if (tx1 >= pg->tilesX) tx1 = pg->tilesX - 1;
        if (ty1 >= pg->tilesY) ty1 = pg->tilesY - 1;
        if (tx0 > tx1 || ty0 > ty1) { tf->mode = 3; return true; }
    }
    if (tx0 == tx1 && ty0 == ty1) {
        CtrTile* tile = &pg->tiles[ty0 * pg->tilesX + tx0];
        if (!tile->valid) {
            tf->mode = (tile->format == CTR_TILE_EMPTY) ? 3u : 0u;
            if (tf->mode == 3u) tf->validGen = nhTpagGen;
            return true;
        }
        nxTouchTile(r, tile, frame);
        C3D_Tex* tex = CtrTextures_drawTex(tile);
        C3D_Tex tmp = *tex;
        C3D_TexSetFilter(&tmp, GPU_NEAREST, GPU_NEAREST);
        tf->paramNear = tmp.param;
        C3D_TexSetFilter(&tmp, GPU_LINEAR, GPU_LINEAR);
        tf->paramLin = tmp.param;
        tf->border = tex->border;
        tf->dim = tex->dim;
        tf->lodParam = tex->lodParam;
        tf->physWord = osConvertVirtToPhys(tex->data) >> 3;
        tf->fmt = (uint32_t) tex->fmt;
        tf->tile = tile;
        tf->tex = tex;
        tf->texData = tex->data;
        tf->validGen = nhTpagGen;
        float ox = (float) (tx0 * tw), oy = (float) (ty0 * th);
        tf->u0 = (sx0 - ox) * invW; tf->v0 = (sy0 - oy) * invH;
        tf->u1 = (sx1 - ox) * invW; tf->v1 = (sy1 - oy) * invH;
        tf->mode = 1;
    } else {
        tf->mode = 2;
        tf->validGen = nhTpagGen;
    }
    return true;
}

// Re-validate a persistent NxTpagFast slot once per replay epoch (zero pointer chases on repeat hits!).
static NX_COLD bool nhValidateTpag(CtrRenderer* r, const TexturePageItem* tpags, uint32_t pageCount,
                                  bool smartOn, const uint8_t* smartState, int32_t ti,
                                  NxTpagFast* tf, uint32_t curGen, NxReplayProf* prof) {
    // Refresh the live Smart verdict once per replay epoch so applied smoothing changes take effect.
    uint8_t curSst = smartOn ? (smartState != nullptr ? smartState[ti] : 0u) : 0x80u;
    if (smartOn) {
        tf->sst = curSst;
        if (curSst != 0u && (tf->smartOn & 0x40u) == 0u && nhCheckInkCold(r, &tpags[ti], ti)) {
            tf->smartOn |= 0x40u;
        }
    }
    if (__builtin_expect(tf->mode == 1u, 1)) {
        CtrTile* tile = (CtrTile*) tf->tile;
        C3D_Tex* tex = tile->valid ? CtrTextures_drawTex(tile) : nullptr;
        if (__builtin_expect(tex == (C3D_Tex*) tf->tex && tex->data == tf->texData &&
                             tex->dim == tf->dim && (uint32_t) tex->fmt == tf->fmt &&
                             (!smartOn || curSst != 0u), 1)) {
            uint32_t frame = r->textures.frame;
            ((CtrPage*) tf->pg)->lastUsedFrame = frame;
            nxTouchTile(r, tile, frame);
            tf->validGen = curGen;
            return true;
        }
    } else if (tf->mode == 2u || tf->mode == 3u) {
        if (__builtin_expect(!smartOn || curSst != 0u, 1)) {
            tf->validGen = curGen;
            return true;
        }
    }
    if (__builtin_expect(prof != nullptr, 0)) prof->cTpagMiss++;
    return nhPopulateTpag(r, tpags, pageCount, smartOn, smartState, ti, tf);
}

static NX_COLD NxTpagFast* nhGetTpag(CtrRenderer* r, const TexturePageItem* tpags, uint32_t pageCount,
                             bool smartOn, const uint8_t* smartState, int32_t ti,
                             NxTpagFast* table, NxTpagFast* local1, bool useTable,
                             uint32_t curGen, NxReplayProf* prof) {
    if (useTable && table != nullptr) {
        NxTpagFast* tf = &table[(uint32_t) ti & (NX_TPAG_SLOTS - 1u)];
        if (__builtin_expect(tf->tpag == ti && (tf->smartOn & 1u) == (smartOn ? 1u : 0u), 1)) {
            if (__builtin_expect(tf->validGen == curGen, 1)) {
                if (__builtin_expect(prof != nullptr, 0)) prof->cTpagHit++;
                return tf;
            }
            if (__builtin_expect(prof != nullptr, 0)) prof->cTpagHit++;
            return nhValidateTpag(r, tpags, pageCount, smartOn, smartState, ti, tf, curGen, prof) ? tf : nullptr;
        }
        if (__builtin_expect(prof != nullptr, 0)) prof->cTpagMiss++;
        return nhPopulateTpag(r, tpags, pageCount, smartOn, smartState, ti, tf) ? tf : nullptr;
    }
    if (__builtin_expect(local1->tpag == ti, 1)) {
        if (__builtin_expect(prof != nullptr, 0)) prof->cTpagHit++;
        return local1;
    }
    if (__builtin_expect(prof != nullptr, 0)) prof->cTpagMiss++;
    return nhPopulateTpag(r, tpags, pageCount, smartOn, smartState, ti, local1) ? local1 : nullptr;
}

static NX_COLD bool nxFineBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                const NxTpagFast* tf, const TexturePageItem* tp);
static NX_COLD bool nhFineRotBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                   const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                   const NxTpagFast* tf, const TexturePageItem* tp);
static NX_COLD bool nhFineUprightMultiBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                            const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                            const NxTpagFast* tf, const TexturePageItem* tp);
static NX_HOT uint8_t nhFineEmitSingleTileHot(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                              C3D_Tex* tex, const NxTpagFast* tf,
                                              float tileOx, float tileOy, float invTw, float invTh,
                                              float sx0, float sy0, float sx1, float sy1,
                                              float x0, float y0, float x1, float y1,
                                              CtrColor col, bool straight, uint32_t* outQuads);
static NX_HOT int nhFineSpriteHot(CtrRenderer* r, NxFast* fx, NxPassCtx* pc, const NxTpagFast* tf,
                                      const NxCamPrep* cp, int32_t cid, CtrColor col,
                                      float x0, float y0, float x1, float y1);
static NX_HOT int nhFineRotSpriteHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                         const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti,
                                         const NxTpagFast* tf, const float* px, const float* py, CtrColor col);
static NX_HOT bool nhFineBatchHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                  const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                  const NxTpagFast* tf, const TexturePageItem* tp);
static NX_COLD bool nhFinePartHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                  const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid,
                                  const TexturePageItem* tp, int32_t ti, float rx0, float ry0, float sw, float sh,
                                  float x0, float y0, float x1, float y1, uint32_t color, float alpha);
typedef struct {
    C3D_Tex* tex;
    float    u0, v0, u1, v1;
    float    ox[4], oy[4];
    float    loX, hiX, loY, hiY;
} NhBatchSlice;

static NX_COLD bool nhReplayMultiBatch(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                       NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                       const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                       const TexturePageItem* tp, CtrPage* page, bool rotated,
                                       const float* ox4, const float* oy4,
                                       float dx0, float dy0, float dx1, float dy1,
                                       float loX, float hiX, float loY, float hiY,
                                       uint8_t wantLin, uint8_t wantPremult, CtrColor col) {
    if (__builtin_expect(!page->layoutKnown || page->tiles == nullptr, 0)) return false;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (sw <= 0.0f || sh <= 0.0f) return true;
    float sx1 = sx0 + sw, sy1 = sy0 + sh;
    int32_t tw = page->tileW, th = page->tileH;
    float ftw = (float) tw, fth = (float) th;
    float invW = 1.0f / ftw, invH = 1.0f / fth;
    int32_t tx0 = (int32_t) (sx0 * invW), tx1 = (int32_t) ((sx1 - 0.001f) * invW);
    int32_t ty0 = (int32_t) (sy0 * invH), ty1 = (int32_t) ((sy1 - 0.001f) * invH);
    if (tx0 < 0) tx0 = 0;
    if (ty0 < 0) ty0 = 0;
    if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
    if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
    if (tx0 > tx1 || ty0 > ty1) return true;
    if ((tx1 - tx0 + 1) * (ty1 - ty0 + 1) > 6) return false;
    NhBatchSlice slices[6];
    uint32_t sn = 0u;
    float invSw = 1.0f / sw, invSh = 1.0f / sh;
    float rx = dx1 - dx0, ry = dy1 - dy0;
    uint32_t frame = r->textures.frame;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        for (int32_t tx = tx0; tx <= tx1; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (__builtin_expect(!tile->valid && tile->format != CTR_TILE_EMPTY, 0)) return false;
        }
    }
    page->lastUsedFrame = frame;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        float toy = (float) (ty * th);
        float cy0 = toy > sy0 ? toy : sy0;
        float cy1 = (toy + fth) < sy1 ? (toy + fth) : sy1;
        float t0 = (cy0 - sy0) * invSh, t1 = (cy1 - sy0) * invSh;
        float tv0 = (cy0 - toy) * invH, tv1 = (cy1 - toy) * invH;
        for (int32_t tx = tx0; tx <= tx1; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) continue;
            nxTouchTile(r, tile, frame);
            float tox = (float) (tx * tw);
            float cx0 = tox > sx0 ? tox : sx0;
            float cx1 = (tox + ftw) < sx1 ? (tox + ftw) : sx1;
            float s0 = (cx0 - sx0) * invSw, s1 = (cx1 - sx0) * invSw;
            NhBatchSlice* sl = &slices[sn++];
            sl->tex = CtrTextures_drawTex(tile);
            sl->u0 = (cx0 - tox) * invW; sl->u1 = (cx1 - tox) * invW;
            sl->v0 = tv0; sl->v1 = tv1;
            if (!rotated) {
                float qx0 = dx0 + rx * s0, qx1 = dx0 + rx * s1;
                float qy0 = dy0 + ry * t0, qy1 = dy0 + ry * t1;
                sl->ox[0] = qx0; sl->ox[1] = qx1; sl->oy[0] = qy0 + gy; sl->oy[1] = qy1 + gy;
                sl->loX = qx0 < qx1 ? qx0 : qx1; sl->hiX = qx0 < qx1 ? qx1 : qx0;
                sl->loY = qy0 < qy1 ? qy0 : qy1; sl->hiY = qy0 < qy1 ? qy1 : qy0;
            } else {
                nxQuadPos(ox4, oy4, s0, t0, &sl->ox[0], &sl->oy[0]);
                nxQuadPos(ox4, oy4, s1, t0, &sl->ox[1], &sl->oy[1]);
                nxQuadPos(ox4, oy4, s1, t1, &sl->ox[2], &sl->oy[2]);
                nxQuadPos(ox4, oy4, s0, t1, &sl->ox[3], &sl->oy[3]);
                sl->loX = nxMinF(nxMinF(sl->ox[0], sl->ox[1]), nxMinF(sl->ox[2], sl->ox[3]));
                sl->hiX = nxMaxF(nxMaxF(sl->ox[0], sl->ox[1]), nxMaxF(sl->ox[2], sl->ox[3]));
                sl->loY = nxMinF(nxMinF(sl->oy[0], sl->oy[1]), nxMinF(sl->oy[2], sl->oy[3]));
                sl->hiY = nxMaxF(nxMaxF(sl->oy[0], sl->oy[1]), nxMaxF(sl->oy[2], sl->oy[3]));
                sl->oy[0] += gy; sl->oy[1] += gy; sl->oy[2] += gy; sl->oy[3] += gy;
            }
        }
    }
    if (sn == 0u) return true;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    const float* xy = &args->aux[cmd->u0];
    uint32_t n = cmd->u1, emitted = 0u;
    float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
    bool doSnap = (!rotated && pc->spriteSnap && pc->gridOn);
    bool pcMode = pc->gridPick && (wantPremult == 0u);
    NhGridAxisRun grX, grY;
    if (doSnap) {
        float fsx = (tp->sourceWidth == tp->targetWidth || tp->sourceWidth == 0) ? 1.0f : (float) tp->targetWidth / sw;
        float fsy = (tp->sourceHeight == tp->targetHeight || tp->sourceHeight == 0) ? 1.0f : (float) tp->targetHeight / sh;
        nhGridRunInit(&grX, pc->gmX, pcMode, fabsf(rx * pc->gmKx), sw, fabsf(cmd->c) * fsx * pc->gmKx);
        nhGridRunInit(&grY, pc->gmY, pcMode, fabsf(ry * pc->gmKy), sh, fabsf(cmd->d) * fsy * pc->gmKy);
        if (!grX.active && !grY.active) doSnap = false;
    }
    for (uint32_t bi = 0; bi < n; bi++) {
        float bx = xy[2 * bi], by = xy[2 * bi + 1];
        if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        float sdx = 0.0f, sdy = 0.0f;
        if (doSnap) {
            float fx0 = bx + dx0, fy0 = by + dy0 + gy;
            if (pcMode) {
                sdx = nhGridRunDelta(&grX, pc->gmKx * fx0 + pc->gmOx, pc->gmKx * (bx + dx1) + pc->gmOx, pc->gmInvKx);
                sdy = nhGridRunDelta(&grY, pc->gmKy * fy0 + pc->gmOy, pc->gmKy * (by + dy1 + gy) + pc->gmOy, pc->gmInvKy);
            } else if ((!pc->gmX || grX.active) && (!pc->gmY || grY.active)) {
                sdx = pc->gmX ? -nhGridExcess(pc->gmKx * fx0 + pc->gmOx) * pc->gmInvKx : 0.0f;
                sdy = pc->gmY ? -nhGridExcess(pc->gmKy * fy0 + pc->gmOy) * pc->gmInvKy : 0.0f;
            }
        }
        for (uint32_t k = 0; k < sn; k++) {
            const NhBatchSlice* sl = &slices[k];
            if (by + sl->hiY <= cMinY || by + sl->loY >= cMaxY || bx + sl->hiX <= cMinX || bx + sl->loX >= cMaxX) continue;
            CtrVertex* v = nxFastAllocQuad(r, fx, sl->tex, wantLin, wantPremult);
            if (__builtin_expect(v == nullptr, 0)) goto done_mb;
            if (!rotated) {
                nxWriteRect(v, bx + sl->ox[0] + sdx, by + sl->oy[0] + sdy, bx + sl->ox[1] + sdx, by + sl->oy[1] + sdy,
                            sl->u0, sl->v0, sl->u1, sl->v1, col);
            } else {
                float px[4], py[4];
                px[0] = bx + sl->ox[0]; py[0] = by + sl->oy[0];
                px[1] = bx + sl->ox[1]; py[1] = by + sl->oy[1];
                px[2] = bx + sl->ox[2]; py[2] = by + sl->oy[2];
                px[3] = bx + sl->ox[3]; py[3] = by + sl->oy[3];
                nxWriteQuad(v, px, py, sl->u0, sl->v0, sl->u1, sl->v1, col);
            }
            emitted++;
        }
    }
done_mb:
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
    return true;
}

static NX_COLD bool nxReplayPlainBatch(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                      NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                      const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    bool rotated = (cmd->e != 0.0f);
    if (rotated && !pc->batchV2) return false;
    if (cmd->h <= 0.0f || cmd->u1 == 0) return true;
    int32_t ti = cmd->tpag;
    DataWin* dw = r->base.dataWin;
    if (dw == nullptr || dw->tpag.items == nullptr) return false;
    if ((uint32_t) ti >= r->originalTpagCount) return false;
    NxTpagFast local1;
    local1.tpag = -1;
    NxTpagFast* tf = nhGetTpag(r, dw->tpag.items, r->textures.pageCount, r->smart.active, r->smart.itemState,
                               ti, args->tpagFast, &local1, pc->useTpagPica, pc->tpagGen, pc->prof);
    if (tf == nullptr || tf->tgtW == 0.0f || tf->tgtH == 0.0f) return false;
    if (tf->mode == 3u) return true;
    if (tf->mode != 1u && (!pc->batchV2 || tf->mode != 2u)) return false;
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t wantPremult = 0u;
    bool fine = false;
    if (r->smart.active) {
        if (tf->sst == 0) { tf->tpag = -1; return false; }
        if ((tf->sst & ITEM_FINE) != 0) {
            float scx = fabsf(cmd->c) * tf->fineScaleX * args->icx;
            float scy = fabsf(cmd->d) * tf->fineScaleY * args->icy;
            if (scx < SMART_FINE_SIDE || scy < SMART_FINE_SIDE) {
                if (pc->wantSt->blendMode == bm_normal) {
                    if (pc->fastSmart && (tf->sst & ITEM_CLEAN) != 0) fine = true;
                    else if (!pc->fastSmartAll) { if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++; return false; }
                    else { wantLin = 1u; wantPremult = 1u; }
                } else if (!rotated && pc->symCheck && wantLin == 0 && (tf->symPlain & 1u) == 0u) {
                    if (r->symState != nullptr && r->symState[ti] == SYM_STATE_PLAIN) tf->symPlain |= 1u;
                    else return false;
                }
            }
        } else if (!rotated && pc->symCheck && wantLin == 0 && (tf->symPlain & 1u) == 0u) {
            if (r->symState != nullptr && r->symState[ti] == SYM_STATE_PLAIN) tf->symPlain |= 1u;
            else return false;
        }
    }
    if (__builtin_expect(fine, 0)) {
        // nxFineBatch places upright sprites; a turned batch's fine item goes to the slow op unless NH_ASR_SPLIT_MULTI.
        if (rotated) {
            if ((pc->asrMask & NH_ASR_SPLIT_MULTI) != 0u) {
                return nhFineRotBatch(r, d, inner, fx, pc, args, cp, cid, cmd, tf, &dw->tpag.items[ti]);
            }
            if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++;
            return false;
        }
        if ((pc->asrMask & NH_R3_FINE_HOT) != 0u && tf->mode == 1u) {
            return nhFineBatchHot(r, d, inner, fx, pc, args, cp, cid, cmd, tf, &dw->tpag.items[ti]);
        }
        if ((pc->asrMask & NH_ASR_SPLIT_MULTI) != 0u && tf->mode == 2u) {
            return nhFineUprightMultiBatch(r, d, inner, fx, pc, args, cp, cid, cmd, tf, &dw->tpag.items[ti]);
        }
        return nxFineBatch(r, d, inner, fx, pc, args, cp, cid, cmd, tf, &dw->tpag.items[ti]);
    }
    if (!r->smart.active && !rotated && pc->symCheck && wantLin == 0 && (tf->symPlain & 1u) == 0u) {
        if (r->symState != nullptr && r->symState[ti] == SYM_STATE_PLAIN) tf->symPlain |= 1u;
        else return false;
    }
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    if (wantPremult) col = nxPremult(col);
    float dx0 = 0.0f, dy0 = 0.0f, dx1 = 0.0f, dy1 = 0.0f;
    float ox4[4], oy4[4];
    float loX, hiX, loY, hiY;
    if (!rotated) {
        float lx0 = tf->tgtX - cmd->a, ly0 = tf->tgtY - cmd->b;
        dx0 = lx0 * cmd->c;
        dy0 = ly0 * cmd->d;
        dx1 = (lx0 + tf->tgtW) * cmd->c;
        dy1 = (ly0 + tf->tgtH) * cmd->d;
        loX = dx0 < dx1 ? dx0 : dx1; hiX = dx0 < dx1 ? dx1 : dx0;
        loY = dy0 < dy1 ? dy0 : dy1; hiY = dy0 < dy1 ? dy1 : dy0;
        ox4[0] = ox4[1] = ox4[2] = ox4[3] = 0.0f;
        oy4[0] = oy4[1] = oy4[2] = oy4[3] = 0.0f;
    } else {
        float lx0 = tf->tgtX - cmd->a, ly0 = tf->tgtY - cmd->b;
        float lx1 = lx0 + tf->tgtW, ly1 = ly0 + tf->tgtH;
        float cs, sn;
        nxSinCos(cmd->e, &cs, &sn);
        float m0 = cs * cmd->c, m1 = sn * cmd->c, m4 = -sn * cmd->d, m5 = cs * cmd->d;
        float x0m0 = lx0 * m0, x1m0 = lx1 * m0, x0m1 = lx0 * m1, x1m1 = lx1 * m1;
        float y0m4 = ly0 * m4, y1m4 = ly1 * m4, y0m5 = ly0 * m5, y1m5 = ly1 * m5;
        ox4[0] = x0m0 + y0m4; oy4[0] = x0m1 + y0m5;
        ox4[1] = x1m0 + y0m4; oy4[1] = x1m1 + y0m5;
        ox4[2] = x1m0 + y1m4; oy4[2] = x1m1 + y1m5;
        ox4[3] = x0m0 + y1m4; oy4[3] = x0m1 + y1m5;
        loX = nxMinF(nxMinF(ox4[0], ox4[1]), nxMinF(ox4[2], ox4[3]));
        hiX = nxMaxF(nxMaxF(ox4[0], ox4[1]), nxMaxF(ox4[2], ox4[3]));
        loY = nxMinF(nxMinF(oy4[0], oy4[1]), nxMinF(oy4[2], oy4[3]));
        hiY = nxMaxF(nxMaxF(oy4[0], oy4[1]), nxMaxF(oy4[2], oy4[3]));
    }
    if (tf->mode == 2u) {
        return nhReplayMultiBatch(r, d, inner, fx, pc, args, cp, cid, cmd,
                                  &dw->tpag.items[ti], (CtrPage*) tf->pg, rotated,
                                  ox4, oy4, dx0, dy0, dx1, dy1, loX, hiX, loY, hiY,
                                  wantLin, wantPremult, col);
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    const float* xy = &args->aux[cmd->u0];
    uint32_t n = cmd->u1, emitted = 0;
    float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
    float u0 = tf->u0, v0 = tf->v0, u1 = tf->u1, v1 = tf->v1;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    if (!rotated) {
        float ry0 = dy0 + gy, ry1 = dy1 + gy;
        bool doSnap = (pc->spriteSnap && pc->gridOn);
        bool pcMode = pc->gridPick && (wantPremult == 0u);
        NhGridAxisRun grX, grY;
        if (doSnap) {
            bool same = (tf->smartOn & 2u) != 0u;
            float sw = same ? tf->tgtW : (float) dw->tpag.items[ti].sourceWidth;
            float sh = same ? tf->tgtH : (float) dw->tpag.items[ti].sourceHeight;
            float fsx = same ? 1.0f : tf->fineScaleX;
            float fsy = same ? 1.0f : tf->fineScaleY;
            nhGridRunInit(&grX, pc->gmX, pcMode, fabsf((dx1 - dx0) * pc->gmKx), sw, fabsf(cmd->c) * fsx * pc->gmKx);
            nhGridRunInit(&grY, pc->gmY, pcMode, fabsf((dy1 - dy0) * pc->gmKy), sh, fabsf(cmd->d) * fsy * pc->gmKy);
            if (!grX.active && !grY.active) doSnap = false;
        }
        for (uint32_t bi = 0; bi < n; bi++) {
            float bx = xy[2 * bi], by = xy[2 * bi + 1];
            if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
                if (pc->cnt) args->stats->culledSprites++;
                continue;
            }
            CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, wantLin, wantPremult)
                                           : nxFastAllocQuad(r, fx, (C3D_Tex*) tf->tex, wantLin, wantPremult);
            if (__builtin_expect(v == nullptr, 0)) break;
            float fx0 = bx + dx0, fx1 = bx + dx1, fy0 = by + ry0, fy1 = by + ry1;
            if (doSnap) {
                float sdx = 0.0f, sdy = 0.0f;
                if (pcMode) {
                    sdx = nhGridRunDelta(&grX, pc->gmKx * fx0 + pc->gmOx, pc->gmKx * fx1 + pc->gmOx, pc->gmInvKx);
                    sdy = nhGridRunDelta(&grY, pc->gmKy * fy0 + pc->gmOy, pc->gmKy * fy1 + pc->gmOy, pc->gmInvKy);
                } else if ((!pc->gmX || grX.active) && (!pc->gmY || grY.active)) {
                    sdx = pc->gmX ? -nhGridExcess(pc->gmKx * fx0 + pc->gmOx) * pc->gmInvKx : 0.0f;
                    sdy = pc->gmY ? -nhGridExcess(pc->gmKy * fy0 + pc->gmOy) * pc->gmInvKy : 0.0f;
                }
                fx0 += sdx; fx1 += sdx; fy0 += sdy; fy1 += sdy;
            }
            nxWriteRect(v, fx0, fy0, fx1, fy1, u0, v0, u1, v1, col);
            emitted++;
        }
    } else {
        float roy0 = oy4[0] + gy, roy1 = oy4[1] + gy, roy2 = oy4[2] + gy, roy3 = oy4[3] + gy;
        for (uint32_t bi = 0; bi < n; bi++) {
            float bx = xy[2 * bi], by = xy[2 * bi + 1];
            if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
                if (pc->cnt) args->stats->culledSprites++;
                continue;
            }
            CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, wantLin, wantPremult)
                                           : nxFastAllocQuad(r, fx, (C3D_Tex*) tf->tex, wantLin, wantPremult);
            if (__builtin_expect(v == nullptr, 0)) break;
            float px[4], py[4];
            px[0] = bx + ox4[0]; py[0] = by + roy0;
            px[1] = bx + ox4[1]; py[1] = by + roy1;
            px[2] = bx + ox4[2]; py[2] = by + roy2;
            px[3] = bx + ox4[3]; py[3] = by + roy3;
            nxWriteQuad(v, px, py, u0, v0, u1, v1, col);
            emitted++;
        }
    }
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
    return true;
}

static NX_COLD bool nxReplaySpritePart(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                       NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                       const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    if (cmd->e != 0.0f) return false;
    if (cmd->h <= 0.0f) return true;
    int32_t ti = cmd->tpag;
    const float* pa = &args->aux[cmd->u0];
    float sw = pa[2], sh = pa[3];
    DataWin* dw = r->base.dataWin;
    if (sw <= 0.0f || sh <= 0.0f || (uint32_t) ti >= r->originalTpagCount || dw == nullptr || dw->tpag.items == nullptr) return false;
    const TexturePageItem* tp = &dw->tpag.items[ti];
    if ((uint32_t) tp->texturePageId >= r->textures.pageCount) return false;
    // ctrDrawSpritePart receives srcOffX/srcOffY already relative to tp->sourceX/sourceY (pivotX/Y only when angle!=0).
    float rx0 = pa[0], ry0 = pa[1];
    float x0 = cmd->a;
    float x1 = x0 + sw * cmd->c;
    float y0 = cmd->b;
    float y1 = y0 + sh * cmd->d;
    float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
    if (mxY <= cp->minY || mnY >= cp->maxY) { if (pc->cnt) args->stats->culledSprites++; return true; }
    float mnX = x0 < x1 ? x0 : x1, mxX = x0 < x1 ? x1 : x0;
    if (mxX <= cp->minX || mnX >= cp->maxX) { if (pc->cnt) args->stats->culledSprites++; return true; }
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t wantPremult = 0u;
    if (r->smart.active) {
        uint8_t sst = r->smart.itemState != nullptr ? r->smart.itemState[ti] : 0x80u;
        if (sst == 0) return false;
        if ((sst & ITEM_FINE) != 0 && pc->wantSt->blendMode == bm_normal &&
            (fabsf(cmd->c) * args->icx < SMART_FINE_SIDE || fabsf(cmd->d) * args->icy < SMART_FINE_SIDE)) {
            if ((pc->asrMask & NH_R3_FINE_HOT) != 0u && pc->fastSmart && (sst & ITEM_CLEAN) != 0u) {
                return nhFinePartHot(r, d, inner, fx, pc, args, cp, cid, tp, ti, rx0, ry0, sw, sh, x0, y0, x1, y1, cmd->color, cmd->h);
            }
            if (!pc->fastSmartAll) { if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++; return false; }
            wantLin = 1u; wantPremult = 1u;
        }
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    y0 += gy; y1 += gy;
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    if (wantPremult) col = nxPremult(col);
    float dummy[4];
    dummy[0] = dummy[1] = dummy[2] = dummy[3] = 0.0f;
    float s0x = (float) tp->sourceX + rx0, s0y = (float) tp->sourceY + ry0;
    float s1x = s0x + sw, s1y = s0y + sh;
    if (pc->spriteSnap && pc->gridOn) {
        nhSnapPartRect(pc, &x0, &y0, &x1, &y1, s0x, s0y, s1x, s1y, wantPremult != 0u);
    }
    if (!nxEmitTilesOutlined(r, fx, &r->textures.pages[tp->texturePageId], s0x, s0y, s1x, s1y,
                             true, dummy, dummy, x0, y0, x1, y1, wantLin, wantPremult, col,
                             pc->cMinX, pc->cMinY + gy, pc->cMaxX, pc->cMaxY + gy)) {
        return false;
    }
    if (pc->cnt) args->stats->fastParts++;
    return true;
}
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)

// ---[ Omega's warned strike continued down the Bottom (NX_OP_VINE_EXT, ctr_m0b.inc's M0B_VINE) ]---------------------
// The command is a Bottom camera's copy alone (nxDrawVine records the stock sprite for the Top's, and neither for a fixed
// target). Its slow form (below, nxReplayVineSlow) is the parts as the strike's own part entry draws them: stock columns
// [0, NX_VINE_JOIN), then parts 1 to k (j < k a copy of [NX_VINE_REP, NX_VINE_JOIN), j = k [NX_VINE_REP, NX_VINE_W)),
// each a drawSpritePart at (x + lx, y + ly0) turned about (x, y).
// The fast form (nxReplayVineExt) draws the same picture from one texture, the strip: the frame's columns from
// NX_STRIP_FROM to NX_VINE_JOIN, NX_STRIP_REPS copies, then the last copy with the tip, texel for texel in the tiles' own
// format. Its middle repeats every NX_STRIP_PERIOD columns, so any length is the strip's start, whole periods of it and
// its end: two quads for Omega's strikes, all in one batch, where the parts are two a copy over two tiles. It is taken
// only when the strip is there and holds every column the camera shows; the slow form draws the whole command otherwise.
enum { NX_STRIP_W = 512, NX_STRIP_H = 64, NX_STRIP_FROM = 224, NX_STRIP_REPS = 3, NX_STRIP_TOP = 1,
       NX_STRIP_SHAFT = 285, NX_STRIP_HAND = 449, // the shaft's columns: their ink's rows are fewer than the frame's
       NX_STRIP_PERIOD = NX_VINE_JOIN - NX_VINE_REP, NX_STRIP_J = NX_VINE_JOIN - NX_STRIP_FROM };
_Static_assert(NX_STRIP_J + NX_STRIP_REPS * NX_STRIP_PERIOD + NX_VINE_W - NX_VINE_REP < NX_STRIP_W, "the strip fits its texture");
typedef struct {
    C3D_Tex tex, vram;  // main memory's, and its copy in VRAM (the GPU's reads of the first cost a burst's frame its time)
    const DataWin* dw;  // the data and frame it was read from
    int32_t ti;
    uint32_t apt;       // CtrLift_interrupts at the copy
    uint8_t made;       // 0 not tried in this room, 1 there, 2 refused
    uint8_t copied;     // 0 no copy, 1 there, 2 no VRAM to be had in this room
    uint8_t row0, row1; // the shaft's inked rows, and one more each way for a filtered sample
} NxVineStrip;
static NxVineStrip nxVineStrip __attribute__((section(".bss.neonx")));

static NX_COLD uint32_t nxStripTexel(int32_t w, int32_t x, int32_t y) { // (8 x 8 blocks along a Z curve, rows top down)
    uint32_t mx = (uint32_t) x & 7u, my = (uint32_t) y & 7u;
    return ((uint32_t) (y >> 3) * ((uint32_t) w >> 3) + (uint32_t) (x >> 3)) * 64u +
           ((mx & 1u) | ((my & 1u) << 1) | ((mx & 2u) << 1) | ((my & 2u) << 2) | ((mx & 4u) << 2) | ((my & 4u) << 3));
}

// Another room (CtrRenderer_prefetchRoom, between frames, on both models: this file's own pass keeps no caller outside
// its sections), or other data: both memories given back (their frees wait for the GPU), the next ask makes it afresh.
NX_COLD void CtrNeonX_vineDrop(void) {
    NxVineStrip* s = &nxVineStrip;
    if (s->vram.data != nullptr) vramFree(s->vram.data);
    if (s->tex.data != nullptr) linearFree(s->tex.data);
    memset(s, 0, sizeof *s);
}

static NX_COLD bool nxVineStripMake(const CtrPage* page, const TexturePageItem* tp) {
    NxVineStrip* s = &nxVineStrip;
    const int32_t ty = tp->sourceY / page->tileH, row = tp->sourceY - ty * page->tileH;
    const CtrTile* first = &page->tiles[ty * page->tilesX + (tp->sourceX + NX_STRIP_FROM) / page->tileW];
    if (row < NX_STRIP_TOP || row + NX_VINE_H + NX_STRIP_TOP > page->tileH) return false;
    const uint32_t bpp = CtrPack_texelBytes((CtrTileFormat) first->format);
    if (bpp != 2u && bpp != 4u) return false;
    for (int32_t tx = (tp->sourceX + NX_STRIP_FROM) / page->tileW; tx <= (tp->sourceX + NX_VINE_W - 1) / page->tileW; tx++) {
        const CtrTile* t = &page->tiles[ty * page->tilesX + tx];
        if (t->format != first->format || t->tex.data == nullptr) return false;
    }
    if (!C3D_TexInit(&s->tex, NX_STRIP_W, NX_STRIP_H, first->tex.fmt)) {
        s->tex.data = nullptr;
        return false;
    }
    memset(s->tex.data, 0, NX_STRIP_W * NX_STRIP_H * bpp);
    const int32_t tipAt = NX_STRIP_J + NX_STRIP_REPS * NX_STRIP_PERIOD;
    int32_t ink0 = NX_VINE_H, ink1 = -1;
    for (int32_t u = 0; u < tipAt + NX_VINE_W - NX_VINE_REP; u++) {
        const int32_t col = u < NX_STRIP_J ? NX_STRIP_FROM + u
                            : u < tipAt ? NX_VINE_REP + (u - NX_STRIP_J) % NX_STRIP_PERIOD : NX_VINE_REP + u - tipAt;
        const int32_t px = tp->sourceX + col, tx = px / page->tileW;
        const void* from = page->tiles[ty * page->tilesX + tx].tex.data;
        for (int32_t v = 0; v < NX_VINE_H + 2 * NX_STRIP_TOP; v++) {
            const uint32_t a = nxStripTexel(page->tileW, px - tx * page->tileW, row + v - NX_STRIP_TOP), b = nxStripTexel(NX_STRIP_W, u, v);
            bool ink;
            if (bpp == 2u) ink = ((((uint16_t*) s->tex.data)[b] = ((const uint16_t*) from)[a]) & 1u) != 0u;
            else ink = ((((uint32_t*) s->tex.data)[b] = ((const uint32_t*) from)[a]) & 0xFFu) != 0u;
            if (ink && col >= NX_STRIP_SHAFT && col < NX_STRIP_HAND && v >= NX_STRIP_TOP && v < NX_STRIP_TOP + NX_VINE_H) {
                if (v - NX_STRIP_TOP < ink0) ink0 = v - NX_STRIP_TOP;
                if (v - NX_STRIP_TOP > ink1) ink1 = v - NX_STRIP_TOP;
            }
        }
    }
    C3D_TexFlush(&s->tex);
    s->row0 = (uint8_t) (ink0 > 1 ? ink0 - 1 : 0), s->row1 = (uint8_t) (ink1 + 2 < NX_VINE_H ? ink1 + 2 : NX_VINE_H);
    return true;
}

// The strip for a fight's frame (ctr_m0b.inc's m0bVineFrame asks each frame from the first, long before a strike):
// made once the frame's tiles are in memory, and copied to VRAM by the GPU the frame after (a CPU write there faults on a
// console), again after a suspend or sleep. A new fight (the same room entered again, which is no room change) tries again
// what memory refused the last. 0 not there, 1 in main memory alone, 2 its copy there too.
NX_COLD uint32_t CtrNeonX_vineStrip(Renderer* renderer, int32_t item, bool newFight) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    const DataWin* dw = renderer->dataWin;
    NxVineStrip* s = &nxVineStrip;
    if (s->made != 0u && (s->dw != dw || s->ti != item || (newFight && s->made == 2u))) CtrNeonX_vineDrop();
    if (newFight && s->copied == 2u) s->copied = 0u;
    if (s->made == 1u) {
        if (s->copied == 1u && s->apt != CtrLift_interrupts) s->copied = 0u;
        if (s->copied == 0u && r->inFrame) {
            if (s->vram.data == nullptr) {
                s->vram = s->tex;
                s->vram.data = CtrMemory_vramAllocNow(s->tex.size);
            }
            s->copied = s->vram.data != nullptr ? 1u : 2u;
            if (s->copied == 1u) {
                s->apt = CtrLift_interrupts;
                reserveGxCommands(r, 1);
                GX_TextureCopy((u32*) s->tex.data, 0, (u32*) s->vram.data, 0, s->tex.size, GX_TRANSFER_RAW_COPY(1));
            }
        }
        return s->copied == 1u ? 2u : 1u;
    }
    if (s->made != 0u || (uint32_t) item >= r->originalTpagCount) return 0u;
    const TexturePageItem* tp = &dw->tpag.items[item];
    if ((uint32_t) tp->texturePageId >= r->textures.pageCount) return 0u;
    const CtrPage* page = &r->textures.pages[tp->texturePageId];
    if (!page->layoutKnown || page->tiles == nullptr) return 0u;
    const int32_t ty = tp->sourceY / page->tileH;
    for (int32_t tx = (tp->sourceX + NX_STRIP_FROM) / page->tileW; tx <= (tp->sourceX + NX_VINE_W - 1) / page->tileW; tx++)
        if (!page->tiles[ty * page->tilesX + tx].valid) return 0u;
    s->dw = dw, s->ti = item;
    s->made = nxVineStripMake(page, tp) ? 1u : 2u;
    return s->made == 1u ? 1u : 0u;
}

// The Bottom's columns of the continued strike, laid end to end from the first that reaches the camera's rectangle to
// the last. false (nothing emitted): a view that shows columns before the strip's first.
static NX_COLD bool nxVineStripDraw(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc, const NxCmd* cmd, float a0, float ly0,
                                    CtrColor col, uint8_t lin) {
    const float x = cmd->a, y = cmd->b, cosA = cmd->f, sinA = cmd->g;
    float dy1 = ly0 + (float) NX_VINE_H;
    const float invS = 1.0f / sinA;
    const float hi = cosA >= 0.0f ? cosA * dy1 : cosA * ly0, lo = cosA >= 0.0f ? cosA * ly0 : cosA * dy1;
    const float end = (float) (NX_VINE_W + (int32_t) cmd->customIdx * NX_STRIP_PERIOD);
    float from = (pc->cMinY - y - hi) * invS - a0 - 1.0f, to = (pc->cMaxY - y - lo) * invS - a0 + 1.0f;
    if (from < 0.0f) from = 0.0f;
    if (to > end) to = end;
    if (from >= to) return true;
    if (from < (float) (NX_STRIP_FROM + 1)) return false;
    // Only the shaft shows (a strike past its growth has its hand past the panel): its inked rows, no empty fill.
    uint32_t row0 = 0u, row1 = NX_VINE_H;
    if (from >= (float) NX_STRIP_SHAFT && to <= end - (float) (NX_VINE_W - NX_STRIP_HAND)) {
        row0 = nxVineStrip.row0, row1 = nxVineStrip.row1;
        dy1 = ly0 + (float) row1, ly0 += (float) row0;
    }
    C3D_Tex* tex = nxVineStrip.copied == 1u && nxVineStrip.apt == CtrLift_interrupts ? &nxVineStrip.vram : &nxVineStrip.tex;
    uint32_t rgba;
    memcpy(&rgba, &col, 4);
    const float tv0 = (float) (NX_STRIP_TOP + row0) * (1.0f / (float) NX_STRIP_H), tv1 = (float) (NX_STRIP_TOP + row1) * (1.0f / (float) NX_STRIP_H);
    const float ax = x - sinA * ly0, ay = y + cosA * ly0, bx = x - sinA * dy1, by = y + cosA * dy1;
    const float tail = end - (float) (NX_STRIP_J + NX_STRIP_REPS * NX_STRIP_PERIOD + NX_VINE_W - NX_VINE_REP); // (the strip's end)
    for (float l = from; l < to;) {
        // Column u = l - shift: the strip's end, else its start, else whole periods along it.
        float shift, last;
        if (l >= (float) NX_VINE_REP && l - tail >= (float) (NX_STRIP_J - NX_STRIP_PERIOD)) shift = tail, last = to;
        else {
            shift = (float) NX_STRIP_FROM;
            if (l >= (float) NX_VINE_JOIN)
                shift += (float) ((int32_t) ((l - (float) NX_VINE_REP) * (1.0f / (float) NX_STRIP_PERIOD)) * NX_STRIP_PERIOD);
            last = shift + (float) (NX_STRIP_J + (NX_STRIP_REPS + 1) * NX_STRIP_PERIOD);
            if (last > end - (float) (NX_VINE_W - NX_VINE_JOIN)) last = end - (float) (NX_VINE_W - NX_VINE_JOIN); // (the tip's own)
            if (last > to) last = to;
        }
        const float d0 = a0 + l, d1 = a0 + last;
        const float cx0 = cosA * d0, cx1 = cosA * d1, sy0 = sinA * d0, sy1 = sinA * d1;
        const float u0 = (l - shift) * (1.0f / (float) NX_STRIP_W), u1 = (last - shift) * (1.0f / (float) NX_STRIP_W);
        CtrVertex* q = nxFastAllocQuad(r, fx, tex, lin, 0u);
        if (__builtin_expect(q == nullptr, 0)) return true;
        q[0].x = ax + cx0; q[0].y = ay + sy0; q[0].z = 0.0f; q[0].u = u0; q[0].v = tv0; memcpy(&q[0].r, &rgba, 4);
        q[1].x = ax + cx1; q[1].y = ay + sy1; q[1].z = 0.0f; q[1].u = u1; q[1].v = tv0; memcpy(&q[1].r, &rgba, 4);
        q[2].x = bx + cx1; q[2].y = by + sy1; q[2].z = 0.0f; q[2].u = u1; q[2].v = tv1; memcpy(&q[2].r, &rgba, 4);
        q[3].x = bx + cx0; q[3].y = by + sy0; q[3].z = 0.0f; q[3].u = u0; q[3].v = tv1; memcpy(&q[3].r, &rgba, 4);
        if (fx->countStats) fx->stats->fastTiles++;
        l = last;
    }
    return true;
}

static NX_COLD bool nxReplayVineExt(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                    NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                    const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    if (cmd->h <= 0.0f) return true;
    const NxVineStrip* s = &nxVineStrip;
    const DataWin* dw = r->base.dataWin;
    const uint32_t k = cmd->customIdx;
    if (s->made != 1u || s->dw != dw || s->ti != cmd->tpag || k == 0u || k > NX_VINE_KMAX || !(cmd->g > 0.0f) ||
        gpuCmdBuf == nullptr || !r->inFrame)
        return false;
    if (r->smart.active && (cmd->flags & NX_VINE_CRISP) == 0u) {
        uint8_t sst = r->smart.itemState != nullptr ? r->smart.itemState[s->ti] : 0u;
        if (sst == 0u || (sst & ITEM_FINE) != 0u) return false;
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    const TexturePageItem* tp = &dw->tpag.items[s->ti];
    if (!nxVineStripDraw(r, fx, pc, cmd, (float) tp->targetX - cmd->c, (float) tp->targetY - cmd->d,
                         nxMakeColor(cmd->color, cmd->h), pc->wantSt->texFilter ? 1u : 0u))
        return false;
    if (pc->cnt) args->stats->fastParts++;
    return true;
}

// Replay runs without a live Draw owner. Use the same temporary item verdict as the live Magic wrapper, so the
// stock draw still honors the pass's own filter and no later draw inherits this strike's verdict.
NX_INL uint8_t* nxVineVerdict(Renderer* rb, const NxCmd* cmd, uint8_t* saved) {
    if ((cmd->flags & NX_VINE_CRISP) == 0u) return nullptr;
    CtrRenderer* r = (CtrRenderer*) rb;
    uint8_t* verdicts = r->smart.itemState;
    if (verdicts == nullptr) verdicts = Krsharp_verdicts(rb);
    if (verdicts == nullptr) return nullptr;
    uint8_t* verdict = &verdicts[cmd->tpag];
    *saved = *verdict;
    *verdict = ITEM_KNOWN;
    return verdict;
}

static NX_COLD void nxReplayVineTop(Renderer* rb, RendererVtable* inner, const NxCmd* cmd, float gy) {
    uint8_t saved;
    uint8_t* verdict = nxVineVerdict(rb, cmd, &saved);
    inner->drawSprite(rb, cmd->tpag, cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, cmd->f, cmd->g, cmd->color, cmd->h);
    if (verdict != nullptr) *verdict = saved;
}

// The command's slow form (the pass's camera bound by nxReplaySlowOp): each part through the renderer's part entry.
static NX_COLD void nxReplayVineSlow(Renderer* rb, RendererVtable* inner, const NxCmd* cmd) {
    uint8_t saved;
    uint8_t* verdict = nxVineVerdict(rb, cmd, &saved);
    const TexturePageItem* tp = &rb->dataWin->tpag.items[cmd->tpag];
    float a0 = (float) tp->targetX - cmd->c, ly0 = (float) tp->targetY - cmd->d;
    float px = cmd->a, py = cmd->b;
    inner->drawSpritePart(rb, cmd->tpag, 0.0f, 0.0f, (float) NX_VINE_JOIN, (float) NX_VINE_H,
                          px + a0, py + ly0, 1.0f, 1.0f, cmd->e, px, py, cmd->color, cmd->h);
    uint32_t k = cmd->customIdx;
    for (uint32_t j = 1u; j <= k; j++) {
        float lx = a0 + (float) (NX_VINE_JOIN + (int32_t) (j - 1u) * (NX_VINE_JOIN - NX_VINE_REP));
        float w = (float) (j == k ? NX_VINE_W - NX_VINE_REP : NX_VINE_JOIN - NX_VINE_REP);
        inner->drawSpritePart(rb, cmd->tpag, (float) NX_VINE_REP, 0.0f, w, (float) NX_VINE_H,
                              px + lx, py + ly0, 1.0f, 1.0f, cmd->e, px, py, cmd->color, cmd->h);
    }
    if (verdict != nullptr) *verdict = saved;
}
#endif

// Fast ordered replay of a contiguous 1x upright scenery tile run (NX_OP_TILE_RUN) through the active panel camera.
// Binds camera/state, resolves TPAG/page/smart/grid once per run, and preserves exact recorded tile draw order.
static NX_COLD bool nhReplayTileRun(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                    NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                    const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    uint32_t tn = cmd->u1;
    if (cmd->h <= 0.0f || tn == 0u) return true;
    int32_t ti = cmd->tpag;
    DataWin* dw = r->base.dataWin;
    if ((uint32_t) ti >= r->originalTpagCount || dw == nullptr || dw->tpag.items == nullptr) return false;
    const TexturePageItem* tp = &dw->tpag.items[ti];
    if ((uint32_t) tp->texturePageId >= r->textures.pageCount) return false;
    CtrPage* pg = &r->textures.pages[tp->texturePageId];
    if (!pg->layoutKnown || pg->tiles == nullptr) return false;
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t wantPremult = 0u;
    if (r->smart.active) {
        uint8_t sst = r->smart.itemState != nullptr ? r->smart.itemState[ti] : 0x80u;
        if (sst == 0u) return false;
        if ((sst & ITEM_FINE) != 0u && pc->wantSt->blendMode == bm_normal &&
            (args->icx < SMART_FINE_SIDE || args->icy < SMART_FINE_SIDE)) {
            if (!pc->fastSmartAll) { if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++; return false; }
            wantLin = 1u; wantPremult = 1u;
        }
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    if (wantPremult) col = nxPremult(col);
    uint32_t frame = r->textures.frame;
    pg->lastUsedFrame = frame;
    int32_t tw = pg->tileW, th = pg->tileH;
    int32_t tilesX = pg->tilesX, tilesY = pg->tilesY;
    bool pow2 = (tw > 0 && th > 0 && (tw & (tw - 1)) == 0 && (th & (th - 1)) == 0);
    int32_t shiftW = pow2 ? __builtin_ctz((uint32_t) tw) : 0;
    int32_t shiftH = pow2 ? __builtin_ctz((uint32_t) th) : 0;
    float invW = 1.0f / (float) tw, invH = 1.0f / (float) th;
    int32_t srcX0 = (int32_t) tp->sourceX, srcY0 = (int32_t) tp->sourceY;
    float cMinX = cp->minX, cMaxX = cp->maxX, cMinY = cp->minY, cMaxY = cp->maxY;
    float pMinX = pc->cMinX, pMaxX = pc->cMaxX, pMinY = pc->cMinY + gy, pMaxY = pc->cMaxY + gy;
    bool doSnap = pc->spriteSnap && pc->gridOn;
    float kx = pc->gmKx, oxG = pc->gmOx, ikx = pc->gmInvKx;
    float ky = pc->gmKy, oyG = pc->gmOy, iky = pc->gmInvKy;
    bool snapFast = doSnap && pc->gridPick && wantPremult == 0u && kx > 0.0f && ky > 0.0f;
    int32_t kGridX = (snapFast && pc->gmX && kx >= 0.5f && kx < 16384.0f) ? (int32_t) (kx + 0.5f) : 0;
    int32_t kGridY = (snapFast && pc->gmY && ky >= 0.5f && ky < 16384.0f) ? (int32_t) (ky + 0.5f) : 0;
    float fkX = (float) kGridX, pX = (kGridX & 1) != 0 ? 1.0f : 2.0f, mulX = (kGridX & 1) != 0 ? 1.0f : 0.5f;
    float fkY = (float) kGridY, pY = (kGridY & 1) != 0 ? 1.0f : 2.0f, mulY = (kGridY & 1) != 0 ? 1.0f : 0.5f;

    const float* rec = &args->aux[cmd->u0];
    CtrTile* lastTile = nullptr;
    C3D_Tex* lastTex = nullptr;
    uint32_t drawn = 0u, tiles = 0u, culled = 0u;
    float dummy[4];
    dummy[0] = dummy[1] = dummy[2] = dummy[3] = 0.0f;

    for (uint32_t i = 0u; i < tn; i++, rec += 4u) {
        uint32_t p0 = nxFloatBits(rec[0]), p1 = nxFloatBits(rec[1]);
        int32_t rx0 = (int32_t) (p0 & 0xFFFFu), ry0 = (int32_t) (p0 >> 16);
        int32_t sw = (int32_t) (p1 & 0xFFFFu), sh = (int32_t) (p1 >> 16);
        float fsw = (float) sw, fsh = (float) sh;
        float x0 = rec[2], y0 = rec[3];
        float x1 = x0 + fsw, y1 = y0 + fsh;
        if (y1 <= cMinY || y0 >= cMaxY || x1 <= cMinX || x0 >= cMaxX) { culled++; continue; }
        y0 += gy; y1 += gy;
        int32_t is0x = srcX0 + rx0, is0y = srcY0 + ry0;
        int32_t is1x = is0x + sw, is1y = is0y + sh;
        if (snapFast) {
            if (kGridX >= 1) {
                float a = kx * x0 + oxG, b = kx * x1 + oxG;
                if (GRID_SIZE_SLACK > fabsf((b - a) - fkX * fsw)) {
                    float gx = (0.5f - a) * mulX;
                    float sdx = ((gx - (float) ((int32_t) (gx + 16384.0f) - 16384)) * pX - 0.5f * pX) * ikx;
                    x0 += sdx; x1 += sdx;
                }
            }
            if (kGridY >= 1) {
                float a = ky * y0 + oyG, b = ky * y1 + oyG;
                if (GRID_SIZE_SLACK > fabsf((b - a) - fkY * fsh)) {
                    float gy0 = (0.5f - a) * mulY;
                    float sdy = ((gy0 - (float) ((int32_t) (gy0 + 16384.0f) - 16384)) * pY - 0.5f * pY) * iky;
                    y0 += sdy; y1 += sdy;
                }
            }
        } else if (doSnap) {
            nhSnapPartRect(pc, &x0, &y0, &x1, &y1, (float) is0x, (float) is0y, (float) is1x, (float) is1y, wantPremult != 0u);
        }
        int32_t tx0 = 0, tx1 = 0, ty0 = 0, ty1 = 0;
        if (tilesX > 1 || tilesY > 1) {
            if (pow2) {
                tx0 = is0x >> shiftW; tx1 = (is1x - 1) >> shiftW;
                ty0 = is0y >> shiftH; ty1 = (is1y - 1) >> shiftH;
            } else {
                tx0 = (int32_t) ((float) is0x * invW); tx1 = (int32_t) (((float) is1x - 0.001f) * invW);
                ty0 = (int32_t) ((float) is0y * invH); ty1 = (int32_t) (((float) is1y - 0.001f) * invH);
            }
            if (tx0 < 0) tx0 = 0;
            if (ty0 < 0) ty0 = 0;
            if (tx1 >= tilesX) tx1 = tilesX - 1;
            if (ty1 >= tilesY) ty1 = tilesY - 1;
            if (__builtin_expect(tx0 > tx1 || ty0 > ty1, 0)) continue;
        }
        if (__builtin_expect(tx0 == tx1 && ty0 == ty1, 1)) {
            CtrTile* tile = &pg->tiles[ty0 * tilesX + tx0];
            if (__builtin_expect(!tile->valid, 0)) {
                if (tile->format == CTR_TILE_EMPTY) { drawn++; continue; }
                nxFastEnd(r, fx);
                lastTile = nullptr;
                inner->drawSpritePart(&r->base, ti, (float) rx0, (float) ry0, fsw, fsh, rec[2], rec[3] + gy,
                                      1.0f, 1.0f, 0.0f, 0.0f, 0.0f, cmd->color, cmd->h);
                continue;
            }
            CtrVertex* v;
            if (__builtin_expect(tile == lastTile && fx->open && fx->curTex == lastTex &&
                                 fx->curLin == wantLin && fx->curPremult == wantPremult &&
                                 r->vertexCount + 4u <= r->vertexLimit, 1)) {
                v = &r->vertices[r->vertexCount];
                r->vertexCount += 4u;
                r->vertexUsed += 4u;
            } else {
                nxTouchTile(r, tile, frame);
                C3D_Tex* tex = CtrTextures_drawTex(tile);
                v = nxFastAllocQuad(r, fx, tex, wantLin, wantPremult);
                if (__builtin_expect(v == nullptr, 0)) {
                    nxFastEnd(r, fx);
                    lastTile = nullptr;
                    inner->drawSpritePart(&r->base, ti, (float) rx0, (float) ry0, fsw, fsh, rec[2], rec[3] + gy,
                                          1.0f, 1.0f, 0.0f, 0.0f, 0.0f, cmd->color, cmd->h);
                    continue;
                }
                lastTile = tile;
                lastTex = tex;
            }
            float ox = (float) (tx0 * tw), oy = (float) (ty0 * th);
            nxWriteRect(v, x0, y0, x1, y1,
                        ((float) is0x - ox) * invW, ((float) is0y - oy) * invH,
                        ((float) is1x - ox) * invW, ((float) is1y - oy) * invH, col);
            tiles++;
            drawn++;
        } else {
            lastTile = nullptr;
            if (!nxEmitMultiTiles(r, fx, pg, tx0, ty0, tx1, ty1,
                                  (float) is0x, (float) is0y, (float) is1x, (float) is1y,
                                  true, dummy, dummy, x0, y0, x1, y1, wantLin, wantPremult, col,
                                  pMinX, pMinY, pMaxX, pMaxY)) {
                nxFastEnd(r, fx);
                inner->drawSpritePart(&r->base, ti, (float) rx0, (float) ry0, fsw, fsh, rec[2], rec[3] + gy,
                                      1.0f, 1.0f, 0.0f, 0.0f, 0.0f, cmd->color, cmd->h);
            } else {
                drawn++;
            }
        }
    }
    if (pc->cnt) {
        args->stats->fastParts += drawn;
        args->stats->fastTiles += tiles;
        args->stats->culledSprites += culled;
    }
    return true;
}

NX_INL float nxGridPcBoundary(float p) {
    float y = (p - 0.5f) * 0.5f;
    int32_t n = (int32_t) y;
    n += (float) n < y ? 1 : 0;
    return 2.0f * (float) n - 0.5f;
}

// Fork A's NX_STRIPS_SURFACE rows: strips of a sprite a Slice-2 read captured this frame (a surface sprite past the
// original texture pages), drawn from the capture's surface while it is still the version the record saw. Its own
// function, so that the strips replay of an ordinary frame keeps no part of it.
static NX_COLD bool nxReplaySurfaceStrips(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                          NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                          const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    float alpha = cmd->h;
    uint32_t sn = cmd->u1;
    int32_t ti = cmd->tpag;
    DataWin* dw = r->base.dataWin;
    if (dw == nullptr || dw->tpag.items == nullptr) return false;
    if (cmd->flags != NX_STRIPS_SURFACE || (uint32_t) ti >= dw->tpag.count ||
        dw->tpag.items[ti].texturePageId >= -1) return false;
    if (r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->palNextB != nullptr ||
        r->smart.emitting || r->magnifier.active || recordingSurface(r) != nullptr ||
        (r->boundSurface >= 0 && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version))
        return false;
    int32_t expectSid = -1;
    uint32_t expectVer = 0u;
    memcpy(&expectSid, &cmd->a, sizeof(int32_t));
    memcpy(&expectVer, &cmd->b, sizeof(uint32_t));
    int32_t slot = -2 - dw->tpag.items[ti].texturePageId;
    if (slot < 0 || slot >= arrlen(r->surfaceSprites) || r->surfaceSprites[slot] == nullptr) return false;
    int32_t sid = r->surfaceSprites[slot]->surfaceId;
    if (sid < 0 || (uint32_t) sid >= r->surfaceCount || sid != expectSid) return false;
    const CtrSurface* sf = &r->surfaces[sid];
    if (!sf->used || sf->recorded || sf->windowed || sf->skipRec != nullptr || sf->lazy != nullptr ||
        sf->parked != nullptr || sf->spilled || sf->version != expectVer)
        return false;
    float gyShift = pc->isGroup ? pc->grpShiftY : 0.0f;
    const float* ssp = &args->aux[cmd->u0];
    bool anyVis = false;
    for (uint32_t si = 0; si < sn; si++) {
        const float* q = &ssp[si * 8u];
        if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
        float qx0 = q[4], qx1 = q[4] + q[2] * q[6];
        float qy0 = q[5] + gyShift, qy1 = qy0 + q[3] * q[7];
        float mnY = qy0 < qy1 ? qy0 : qy1, mxY = qy0 < qy1 ? qy1 : qy0;
        float mnX = qx0 < qx1 ? qx0 : qx1, mxX = qx0 < qx1 ? qx1 : qx0;
        if (mxY > cp->minY && mnY < cp->maxY && mxX > cp->minX && mnX < cp->maxX) {
            anyVis = true;
            break;
        }
    }
    if (!anyVis) {
        if (pc->cnt) args->stats->culledSprites += sn;
        return true;
    }
    // acquireTpagPage -> surfaceSpritePage -> surfaceTexture may split the frame; close NxFast first.
    nxFastEnd(r, fx);
    TexturePageItem* tpMut = nullptr;
    CtrPage* spg = acquireTpagPage(r, ti, &tpMut);
    if (spg == nullptr || tpMut == nullptr || spg->tilesX != 1 || spg->tilesY != 1 ||
        !spg->tiles[0].valid || recordedPageSurface(r, spg) != nullptr) return false;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    CtrColor scol = nxMakeColor(cmd->color, alpha);
    if (scol.a == 0 && transparentDrawIsNoop(r)) return true;
    CtrColor scs[4];
    scs[0] = scs[1] = scs[2] = scs[3] = scol;
    C3D_Tex* stex = CtrTextures_drawTex(&spg->tiles[0]);
    float invW = 1.0f / (float) spg->tileW;
    float invH = 1.0f / (float) spg->tileH;
    uint8_t sLin = pc->wantSt->texFilter ? 1u : 0u;
    float sSrcX = (float) tpMut->sourceX, sSrcY = (float) tpMut->sourceY;
    const bool doGrid = (r->gridHold == 0 && gridActive(r));
    const bool doPcRaster = doGrid && sLin == 0u && gridPcPlace(r) && gridPcLattice(r);
    for (uint32_t si = 0; si < sn; si++) {
        const float* q = &ssp[si * 8u];
        if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
        float qx0 = q[4], qx1 = q[4] + q[2] * q[6];
        float qy0 = q[5] + gyShift, qy1 = qy0 + q[3] * q[7];
        float mnY = qy0 < qy1 ? qy0 : qy1, mxY = qy0 < qy1 ? qy1 : qy0;
        float mnX = qx0 < qx1 ? qx0 : qx1, mxX = qx0 < qx1 ? qx1 : qx0;
        if (mxY <= pc->cMinY || mnY >= pc->cMaxY || mxX <= pc->cMinX || mnX >= pc->cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        float s0x = sSrcX + q[0], s0y = sSrcY + q[1];
        float s1x = s0x + q[2], s1y = s0y + q[3];
        float x0 = qx0, x1 = qx1, y0 = qy0, y1 = qy1;
        if (doGrid) {
            float px[4], py[4], gx[4], gy[4];
            px[0] = px[3] = x0; px[1] = px[2] = x1;
            py[0] = py[1] = y0; py[2] = py[3] = y1;
            if (gridSnapQuad(r, px, py, s0x, s0y, s1x, s1y, gx, gy)) {
                x0 = gx[0]; x1 = gx[1]; y0 = gy[0]; y1 = gy[2];
            }
        }
        float u0 = s0x * invW, u1 = s1x * invW;
        float v0 = s0y * invH, v1 = s1y * invH;
#ifdef ENABLE_WAD16
        if (doPcRaster) {
            float px[4], py[4];
            px[0] = px[3] = x0; px[1] = px[2] = x1;
            py[0] = py[1] = y0; py[2] = py[3] = y1;
            GridPcRaster grid;
            if (gridPcRasterBegin(r, &grid, px, py, s0x, s0y, s1x, s1y, scs)) {
                if (grid.x.on) {
                    float ea = nxGridPcBoundary(grid.x.pa), eb = nxGridPcBoundary(grid.x.pb);
                    float a = (ea - grid.x.o) * grid.x.invK, b = (eb - grid.x.o) * grid.x.invK;
                    if (a == b) continue;
                    x0 = a; x1 = b;
                    u0 = (grid.x.ua + (ea - grid.x.pa) * grid.x.perPixel) * invW;
                    u1 = (grid.x.ua + (eb - grid.x.pa) * grid.x.perPixel) * invW;
                }
                if (grid.y.on) {
                    float ea = nxGridPcBoundary(grid.y.pa), eb = nxGridPcBoundary(grid.y.pb);
                    float a = (ea - grid.y.o) * grid.y.invK, b = (eb - grid.y.o) * grid.y.invK;
                    if (a == b) continue;
                    y0 = a; y1 = b;
                    v0 = (grid.y.ua + (ea - grid.y.pa) * grid.y.perPixel) * invH;
                    v1 = (grid.y.ua + (eb - grid.y.pa) * grid.y.perPixel) * invH;
                }
            }
        }
#endif
        CtrVertex* v = nxFastAllocQuad(r, fx, stex, sLin, 0u);
        if (__builtin_expect(v == nullptr, 0)) {
            nxFastEnd(r, fx);
            inner->drawSpritePart(&r->base, ti, q[0], q[1], q[2], q[3], q[4], q[5] + gyShift, q[6], q[7], 0.0f, 0.0f, 0.0f, cmd->color, alpha);
            pc->tpagGen = nhNextTpagGen(args->tpagFast);
            continue;
        }
        nxWriteRect(v, x0, y0, x1, y1, u0, v0, u1, v1, scol);
        if (pc->cnt) { args->stats->fastTiles++; args->stats->fastParts++; }
    }
    return true;
}

static NX_COLD bool nxReplayStrips(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                   NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                   const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    float alpha = cmd->h;
    uint32_t sn = cmd->u1;
    if (alpha <= 0.0f || sn == 0) return true;
    int32_t ti = cmd->tpag;
    DataWin* dw = r->base.dataWin;
    if (__builtin_expect((uint32_t) ti >= r->originalTpagCount, 0))
        return nxReplaySurfaceStrips(r, d, inner, fx, pc, args, cp, cid, cmd);
    if (dw == nullptr || dw->tpag.items == nullptr) return false;
    const TexturePageItem* tp = &dw->tpag.items[ti];
    uint8_t sst = (r->smart.active && r->smart.itemState != nullptr) ? r->smart.itemState[ti] : 0x80u;
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t wantPremult = 0u;
    const float* sp = &args->aux[cmd->u0];
    if ((uint32_t) tp->texturePageId >= r->textures.pageCount || tp->sourceWidth != tp->targetWidth ||
        tp->sourceHeight != tp->targetHeight) return false;
    if (r->smart.active) {
        if (sst == 0) return false;
        if ((sst & ITEM_FINE) != 0 && pc->wantSt->blendMode == bm_normal) {
            bool anyFine = false;
            for (uint32_t si = 0; si < sn; si++) {
                const float* q = &sp[si * 8u];
                if (fabsf(q[6]) * args->icx < SMART_FINE_SIDE || fabsf(q[7]) * args->icy < SMART_FINE_SIDE) {
                    anyFine = true;
                    break;
                }
            }
            if (anyFine) {
                if (!pc->fastSmartAll) { if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++; return false; }
                wantLin = 1u; wantPremult = 1u;
            }
        }
    }
    CtrPage* pg = &r->textures.pages[tp->texturePageId];
    if (!pg->layoutKnown || pg->tiles == nullptr) return false;
    // An internal slow strip must not bypass the group coverage wrapper.
    if (pc->isGroup) {
        if (!pc->stripV2) return false;
        for (int32_t i = 0; i < pg->tilesX * pg->tilesY; i++)
            if (!pg->tiles[i].valid && pg->tiles[i].format != CTR_TILE_EMPTY) return false;
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    bool didAlphaTest = false;
    if (pc->stripV2 && alpha >= 1.0f && wantPremult == 0u && pc->wantSt->blendMode == bm_normal && !pc->isGroup) {
        if (fx->open) nxFastFlush(r, fx);
        else flushBatch(r);
        nxStripTest(r, fx, true);
        didAlphaTest = true;
    }
    CtrColor col = nxMakeColor(cmd->color, alpha);
    if (wantPremult) col = nxPremult(col);
    float srcX0 = (float) tp->sourceX, srcY0 = (float) tp->sourceY;
    uint32_t frame = r->textures.frame;
    pg->lastUsedFrame = frame;

    // Tile-column batched replay (q[0..3] are ctrDrawSpritePart srcOffX/Y/W/H relative to sourceX/Y):
    //   flags & 1: monotonic disjoint ys > 0 strips (base Asriel wavy bg & REPEAT copies)
    //   flags & 2: NH_STRIP_BATCH reflected strips (handles mirrored ys < 0 too! Cuts ~52 draw calls -> ~6!)
    bool allowBatch = !pc->isGroup &&
                      (((cmd->flags & 1u) != 0) || (pc->stripBatch2 && (cmd->flags & 2u) != 0));
    // The record's flags describe the unsnapped copies. Tile-major traversal
    // is only equivalent if the actual destination rectangles cannot overlap.
    if (allowBatch && (pg->tilesX > 1 || pg->tilesY > 1)) {
        float lo = 1.0e30f, hi = -1.0e30f;
        for (uint32_t si = 0; si < sn; si++) {
            const float* q = &sp[si * 8u];
            if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
            float y0 = q[5], y1 = y0 + q[3] * q[7];
            if (pc->spriteSnap && pc->gridOn) {
                float dx, dy;
                nhSnapPartDeltaFast(pc, q[4], y0, q[4] + q[2] * q[6], y1,
                                    srcX0 + q[0], srcY0 + q[1], q[2], q[3], q[6], q[7],
                                    wantPremult != 0u, &dx, &dy);
                y0 += dy; y1 += dy;
            }
            float mn = nxMinF(y0, y1), mx = nxMaxF(y0, y1);
            if (mn < hi && mx > lo) { allowBatch = false; break; }
            lo = nxMinF(lo, mn); hi = nxMaxF(hi, mx);
        }
    }
    if (allowBatch && (pg->tilesX > 1 || pg->tilesY > 1) &&
        gpuCmdBuf != nullptr && gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + 512u <= gpuCmdBufSize) {
        int32_t tw = pg->tileW, th = pg->tileH;
        float ftw = (float) tw, fth = (float) th;
        float invW = 1.0f / ftw, invH = 1.0f / fth;
        uint32_t firstVis = sn, lastVis = 0;
        float minPx = 1.0e30f, maxPx = -1.0e30f, minPy = 1.0e30f, maxPy = -1.0e30f;
        for (uint32_t si = 0; si < sn; si++) {
            const float* q = &sp[si * 8u];
            if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
            float y0 = q[5], y1 = q[5] + q[3] * q[7];
            float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
            if (mxY <= pc->cMinY || mnY >= pc->cMaxY) continue;
            if (firstVis == sn) firstVis = si;
            lastVis = si;
            float px0 = srcX0 + q[0], px1 = px0 + q[2];
            float py0 = srcY0 + q[1], py1 = py0 + q[3];
            if (px0 < minPx) minPx = px0;
            if (px1 > maxPx) maxPx = px1;
            if (py0 < minPy) minPy = py0;
            if (py1 > maxPy) maxPy = py1;
        }
        if (firstVis == sn) {
            if (pc->cnt) args->stats->culledSprites += sn;
            if (didAlphaTest) nxStripTest(r, fx, false);
            return true;
        }
        int32_t btx0 = (int32_t) (minPx * invW), btx1 = (int32_t) ((maxPx - 0.001f) * invW);
        int32_t bty0 = (int32_t) (minPy * invH), bty1 = (int32_t) ((maxPy - 0.001f) * invH);
        if (btx0 < 0) btx0 = 0;
        if (bty0 < 0) bty0 = 0;
        if (btx1 >= pg->tilesX) btx1 = pg->tilesX - 1;
        if (bty1 >= pg->tilesY) bty1 = pg->tilesY - 1;
        bool tilesReady = (btx0 <= btx1 && bty0 <= bty1);
        for (int32_t ty = bty0; ty <= bty1 && tilesReady; ty++) {
            for (int32_t tx = btx0; tx <= btx1; tx++) {
                const CtrTile* tile = &pg->tiles[ty * pg->tilesX + tx];
                if (!tile->valid && tile->format != CTR_TILE_EMPTY) { tilesReady = false; break; }
            }
        }
        if (tilesReady) {
            uint32_t visSpan = lastVis - firstVis + 1u;
            if (pc->cnt) args->stats->culledSprites += (sn - visSpan);
            bool doSnap = pc->spriteSnap && pc->gridOn;
            float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
            for (int32_t ty = bty0; ty <= bty1; ty++) {
                float oy = (float) (ty * th), oy1 = oy + fth;
                for (int32_t tx = btx0; tx <= btx1; tx++) {
                    CtrTile* tile = &pg->tiles[ty * pg->tilesX + tx];
                    if (!tile->valid) continue;
                    float ox = (float) (tx * tw), ox1 = ox + ftw;
                    C3D_Tex* tex = CtrTextures_drawTex(tile);
                    bool touched = false;
                    for (uint32_t si = firstVis; si <= lastVis; si++) {
                        const float* q = &sp[si * 8u];
                        if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
                        float psy0 = srcY0 + q[1], psy1 = psy0 + q[3];
                        if (psy1 <= oy || psy0 >= oy1) continue;
                        float psx0 = srcX0 + q[0], psx1 = psx0 + q[2];
                        if (psx1 <= ox || psx0 >= ox1) continue;
                        float y0 = q[5], y1 = y0 + q[3] * q[7];
                        float sMnY = y0 < y1 ? y0 : y1, sMxY = y0 < y1 ? y1 : y0;
                        if (sMxY <= cMinY || sMnY >= cMaxY) continue;
                        float txc0 = psx0 > ox ? psx0 : ox, txc1 = psx1 < ox1 ? psx1 : ox1;
                        float tyc0 = psy0 > oy ? psy0 : oy, tyc1 = psy1 < oy1 ? psy1 : oy1;
                        float qx0 = q[4] + (txc0 - psx0) * q[6];
                        float qx1 = q[4] + (txc1 - psx0) * q[6];
                        float qy0 = y0 + (tyc0 - psy0) * q[7];
                        float qy1 = y0 + (tyc1 - psy0) * q[7];
                        if (doSnap) {
                            float sdx, sdy;
                            float wx0 = q[4], wx1 = wx0 + q[2] * q[6];
                            nhSnapPartDeltaFast(pc, wx0, y0, wx1, y1, psx0, psy0, q[2], q[3], q[6], q[7], wantPremult != 0u, &sdx, &sdy);
                            qx0 += sdx; qx1 += sdx; qy0 += sdy; qy1 += sdy;
                        }
                        float mnX = qx0 < qx1 ? qx0 : qx1, mxX = qx0 < qx1 ? qx1 : qx0;
                        if (mxX <= cMinX || mnX >= cMaxX) continue;
                        float mnY = qy0 < qy1 ? qy0 : qy1, mxY = qy0 < qy1 ? qy1 : qy0;
                        if (mxY <= cMinY || mnY >= cMaxY) continue;
                        CtrVertex* v;
                        if (__builtin_expect(touched && r->vertexCount + 4u <= r->vertexLimit, 1)) {
                            v = &r->vertices[r->vertexCount];
                            r->vertexCount += 4u;
                            r->vertexUsed += 4u;
                        } else {
                            if (!touched) { nxTouchTile(r, tile, frame); touched = true; }
                            v = nxFastAllocQuad(r, fx, tex, wantLin, wantPremult);
                            if (__builtin_expect(v == nullptr, 0)) {
                                if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
                                return false;
                            }
                        }
                        nxWriteRect(v, qx0, qy0, qx1, qy1,
                                    (txc0 - ox) * invW, (tyc0 - oy) * invH,
                                    (txc1 - ox) * invW, (tyc1 - oy) * invH, col);
                        if (pc->cnt) args->stats->fastTiles++;
                    }
                }
            }
            if (pc->cnt) args->stats->fastParts += visSpan;
            if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
            return true;
        }
    }

    if (pc->stripV2) {
        int32_t tw = pg->tileW, th = pg->tileH;
        float ftw = (float) tw, fth = (float) th;
        float invW = 1.0f / ftw, invH = 1.0f / fth;
        float gyShift = pc->isGroup ? pc->grpShiftY : 0.0f;
        float cMinX = pc->cMinX, cMinY = pc->cMinY + gyShift, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY + gyShift;
        uint32_t drawn = 0;
        for (uint32_t si = 0; si < sn; si++) {
            const float* q = &sp[si * 8u];
            float y0 = q[5] + gyShift, y1 = y0 + q[3] * q[7];
            float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
            if (mxY <= cMinY || mnY >= cMaxY) { if (pc->cnt) args->stats->culledSprites++; continue; }
            float x0 = q[4], x1 = q[4] + q[2] * q[6];
            float mnX = x0 < x1 ? x0 : x1, mxX = x0 < x1 ? x1 : x0;
            if (mxX <= cMinX || mnX >= cMaxX) { if (pc->cnt) args->stats->culledSprites++; continue; }
            if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
            float s0x = srcX0 + q[0], s0y = srcY0 + q[1];
            float s1x = s0x + q[2], s1y = s0y + q[3];
            float qx0 = x0, qx1 = x1;
            float qy0 = y0, qy1 = y1;
            float sdy0 = 0.0f;
            if (pc->spriteSnap && pc->gridOn) {
                float sdx0;
                nhSnapPartDeltaFast(pc, qx0, qy0, qx1, qy1, s0x, s0y, q[2], q[3], q[6], q[7], wantPremult != 0u, &sdx0, &sdy0);
                qx0 += sdx0; qx1 += sdx0; qy0 += sdy0; qy1 += sdy0;
            }
            if (!nhClipRectUV(&qx0, &qy0, &qx1, &qy1, &s0x, &s0y, &s1x, &s1y, cMinX, cMinY, cMaxX, cMaxY)) {
                if (pc->cnt) args->stats->culledSprites++;
                continue;
            }
            // Pair disjoint-X mirrored twin (q[si+1]) sharing source rect on the same bound tile (halves draw calls, 0-diff!).
            bool pairOk = false;
            float pqx0 = 0.0f, pqy0 = 0.0f, pqx1 = 0.0f, pqy1 = 0.0f;
            float ps0x = 0.0f, ps0y = 0.0f, ps1x = 0.0f, ps1y = 0.0f;
            if (si + 1u < sn) {
                const float* q2 = &sp[(si + 1u) * 8u];
                if (q2[0] == q[0] && q2[1] == q[1] && q2[2] == q[2] && q2[3] == q[3] && q2[5] == q[5] && q2[7] == q[7]) {
                    float aL = qx0 < qx1 ? qx0 : qx1, aR = qx0 < qx1 ? qx1 : qx0;
                    float b0 = q2[4], b1 = q2[4] + q2[2] * q2[6];
                    float by0 = y0, by1 = y1;
                    float ts0x = srcX0 + q[0], ts0y = srcY0 + q[1];
                    float ts1x = ts0x + q[2], ts1y = ts0y + q[3];
                    if (pc->spriteSnap && pc->gridOn) {
                        if (__builtin_expect(pc->gridPick && wantPremult == 0u, 1)) {
                            float bdx = (pc->gmX && q[2] >= 1.0f && ts0x == (float) (int32_t) ts0x && q[2] == (float) (int32_t) q[2])
                                        ? nhGridPcAxisWhole(pc->gmKx * b0 + pc->gmOx, pc->gmKx * b1 + pc->gmOx, q[2], fabsf(q2[6]) * pc->gmKx) * pc->gmInvKx
                                        : 0.0f;
                            b0 += bdx; b1 += bdx; by0 += sdy0; by1 += sdy0;
                        } else {
                            nhSnapPartRect(pc, &b0, &by0, &b1, &by1, ts0x, ts0y, ts1x, ts1y, wantPremult != 0u);
                        }
                    }
                    float bL = b0 < b1 ? b0 : b1, bR = b0 < b1 ? b1 : b0;
                    if (aR <= bL || bR <= aL) {
                        pqx0 = b0; pqx1 = b1; pqy0 = by0; pqy1 = by1;
                        ps0x = ts0x; ps0y = ts0y; ps1x = ts1x; ps1y = ts1y;
                        if (nhClipRectUV(&pqx0, &pqy0, &pqx1, &pqy1, &ps0x, &ps0y, &ps1x, &ps1y, cMinX, cMinY, cMaxX, cMaxY)) {
                            pairOk = true;
                        } else {
                            if (pc->cnt) args->stats->culledSprites++;
                        }
                        si++;
                    }
                }
            }
            float loSx = pairOk ? nxMinF(s0x, ps0x) : s0x, hiSx = pairOk ? nxMaxF(s1x, ps1x) : s1x;
            float loSy = pairOk ? nxMinF(s0y, ps0y) : s0y, hiSy = pairOk ? nxMaxF(s1y, ps1y) : s1y;
            int32_t tx0 = (int32_t) (loSx * invW), tx1 = (int32_t) ((hiSx - 0.001f) * invW);
            int32_t ty0 = (int32_t) (loSy * invH), ty1 = (int32_t) ((hiSy - 0.001f) * invH);
            if (tx0 < 0) tx0 = 0;
            if (ty0 < 0) ty0 = 0;
            if (tx1 >= pg->tilesX) tx1 = pg->tilesX - 1;
            if (ty1 >= pg->tilesY) ty1 = pg->tilesY - 1;
            float sw1 = s1x - s0x, sh1 = s1y - s0y;
            float dx1 = qx1 - qx0, dy1 = qy1 - qy0;
            float invSw1 = sw1 > 0.0f ? 1.0f / sw1 : 0.0f, invSh1 = sh1 > 0.0f ? 1.0f / sh1 : 0.0f;
            float sw2 = ps1x - ps0x, sh2 = ps1y - ps0y;
            float dx2 = pqx1 - pqx0, dy2 = pqy1 - pqy0;
            float invSw2 = (pairOk && sw2 > 0.0f) ? 1.0f / sw2 : 0.0f;
            float invSh2 = (pairOk && sh2 > 0.0f) ? 1.0f / sh2 : 0.0f;
            bool tilesOk = true;
            for (int32_t ty = ty0; ty <= ty1 && tilesOk; ty++) {
                for (int32_t tx = tx0; tx <= tx1; tx++) {
                    CtrTile* tile = &pg->tiles[ty * pg->tilesX + tx];
                    if (!tile->valid && tile->format != CTR_TILE_EMPTY) { tilesOk = false; break; }
                }
            }
            if (!tilesOk) {
                nxFastEnd(r, fx);
                if (didAlphaTest) { nxStripTest(r, fx, false); didAlphaTest = false; }
                inner->drawSpritePart(&r->base, ti, q[0], q[1], q[2], q[3], q[4], q[5] + gyShift, q[6], q[7], 0.0f, 0.0f, 0.0f, cmd->color, alpha);
                if (pairOk) {
                    const float* q2 = &sp[si * 8u];
                    inner->drawSpritePart(&r->base, ti, q2[0], q2[1], q2[2], q2[3], q2[4], q2[5] + gyShift, q2[6], q2[7], 0.0f, 0.0f, 0.0f, cmd->color, alpha);
                }
                pc->tpagGen = nhNextTpagGen(args->tpagFast);
                continue;
            }
            for (int32_t ty = ty0; ty <= ty1; ty++) {
                float oy = (float) (ty * th), oy1 = oy + fth;
                for (int32_t tx = tx0; tx <= tx1; tx++) {
                    CtrTile* tile = &pg->tiles[ty * pg->tilesX + tx];
                    if (!tile->valid) continue;
                    float ox = (float) (tx * tw), ox1 = ox + ftw;
                    C3D_Tex* tex = CtrTextures_drawTex(tile);
                    bool tTouched = false;
                    float aX0 = ox > s0x ? ox : s0x, aX1 = ox1 < s1x ? ox1 : s1x;
                    float aY0 = oy > s0y ? oy : s0y, aY1 = oy1 < s1y ? oy1 : s1y;
                    if (aX0 < aX1 && aY0 < aY1) {
                        nxTouchTile(r, tile, frame); tTouched = true;
                        CtrVertex* v = nxFastAllocQuad(r, fx, tex, wantLin, wantPremult);
                        if (__builtin_expect(v == nullptr, 0)) {
                            if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
                            return false;
                        }
                        float fx0 = qx0 + dx1 * ((aX0 - s0x) * invSw1), fx1 = qx0 + dx1 * ((aX1 - s0x) * invSw1);
                        float fy0 = qy0 + dy1 * ((aY0 - s0y) * invSh1), fy1 = qy0 + dy1 * ((aY1 - s0y) * invSh1);
                        nxWriteRect(v, fx0, fy0, fx1, fy1, (aX0 - ox) * invW, (aY0 - oy) * invH,
                                    (aX1 - ox) * invW, (aY1 - oy) * invH, col);
                        if (pc->cnt) args->stats->fastTiles++;
                    }
                    if (pairOk) {
                        float bX0 = ox > ps0x ? ox : ps0x, bX1 = ox1 < ps1x ? ox1 : ps1x;
                        float bY0 = oy > ps0y ? oy : ps0y, bY1 = oy1 < ps1y ? oy1 : ps1y;
                        if (bX0 < bX1 && bY0 < bY1) {
                            if (!tTouched) nxTouchTile(r, tile, frame);
                            CtrVertex* v = nxFastAllocQuad(r, fx, tex, wantLin, wantPremult);
                            if (__builtin_expect(v == nullptr, 0)) {
                                if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
                                return false;
                            }
                            float fx0 = pqx0 + dx2 * ((bX0 - ps0x) * invSw2), fx1 = pqx0 + dx2 * ((bX1 - ps0x) * invSw2);
                            float fy0 = pqy0 + dy2 * ((bY0 - ps0y) * invSh2), fy1 = pqy0 + dy2 * ((bY1 - ps0y) * invSh2);
                            nxWriteRect(v, fx0, fy0, fx1, fy1, (bX0 - ox) * invW, (bY0 - oy) * invH,
                                        (bX1 - ox) * invW, (bY1 - oy) * invH, col);
                            if (pc->cnt) args->stats->fastTiles++;
                        }
                    }
                }
            }
            drawn += pairOk ? 2u : 1u;
        }
        if (pc->cnt) args->stats->fastParts += drawn;
        if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
        return true;
    }

    float dummy[4];
    dummy[0] = dummy[1] = dummy[2] = dummy[3] = 0.0f;
    for (uint32_t si = 0; si < sn; si++) {
        const float* q = &sp[si * 8u];
        float y0 = q[5], y1 = q[5] + q[3] * q[7];
        float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
        if (mxY <= pc->cMinY || mnY >= pc->cMaxY) { if (pc->cnt) args->stats->culledSprites++; continue; }
        if (q[2] <= 0.0f || q[3] <= 0.0f) continue;
        float qx0 = q[4], qx1 = q[4] + q[2] * q[6];
        float qy0 = q[5], qy1 = q[5] + q[3] * q[7];
        float s0x = srcX0 + q[0], s0y = srcY0 + q[1];
        float s1x = s0x + q[2], s1y = s0y + q[3];
        if (pc->spriteSnap && pc->gridOn) {
            float sdx, sdy;
            nhSnapPartDeltaFast(pc, qx0, qy0, qx1, qy1, s0x, s0y, q[2], q[3], q[6], q[7], wantPremult != 0u, &sdx, &sdy);
            qx0 += sdx; qx1 += sdx; qy0 += sdy; qy1 += sdy;
        }
        if (!nxEmitTilesOutlined(r, fx, pg, s0x, s0y, s1x, s1y,
                                 true, dummy, dummy, qx0, qy0, qx1, qy1, wantLin, wantPremult, col,
                                 pc->cMinX, pc->cMinY, pc->cMaxX, pc->cMaxY)) {
            nxFastEnd(r, fx);
            inner->drawSpritePart(&r->base, ti, q[0], q[1], q[2], q[3], q[4], q[5], q[6], q[7], 0.0f, 0.0f, 0.0f, cmd->color, alpha);
            pc->tpagGen = nhNextTpagGen(args->tpagFast);
        } else if (pc->cnt) {
            args->stats->fastParts++;
        }
    }
    if (didAlphaTest) { nxFastFlush(r, fx); nxStripTest(r, fx, false); }
    return true;
}

#ifdef ENABLE_WAD16
// Out-of-line double-precision axis-aligned line snap (keeps nhReplayLineFast slim inside L1I!).
static NX_COLD bool nhLineSpanCold(const NxPassCtx* pc, float dx, float dy, float width,
                                   float* x1, float* y1, float* x2, float* y2, float* ox, float* oy) {
    float aw = fabsf(width);
    if (dy == 0.0f && pc->lnScaleY != 0.0f) {
        return utLineSpan(pc->lnScaleY, pc->lnOrigY, pc->lnHy, aw * pc->lnKy, y1, y2, oy);
    }
    if (dx == 0.0f && pc->lnScaleX != 0.0f) {
        return utLineSpan(pc->lnScaleX, pc->lnOrigX, pc->lnHx, aw * pc->lnKx, x1, x2, ox);
    }
    return true;
}
#endif

// Fast inline line emitter (NH_FAST_TEXTLN): exact z_utpolish_lineHalf using cached per-cam NxPassCtx factors!
static NX_HOT bool nhReplayLineFast(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                    NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args, const NxCamPrep* cp,
                                    int32_t cid, const NxCmd* cmd) {
    if (cmd->h <= 0.0f) return true;
    float x1 = cmd->a, y1 = cmd->b, x2 = cmd->c, y2 = cmd->d;
    float dx = x2 - x1, dy = y2 - y1;
    float len2 = dx * dx + dy * dy;
    if (1e-8f > len2) return true;
    float width = cmd->e;
    float aw = fabsf(width);
    float cw = aw * 0.5f + 8.0f;
    float mnY = (y1 < y2 ? y1 : y2) - cw, mxY = (y1 < y2 ? y2 : y1) + cw;
    if (mxY <= cp->minY || mnY >= cp->maxY) return true;
    float mnX = (x1 < x2 ? x1 : x2) - cw, mxX = (x1 < x2 ? x2 : x1) + cw;
    if (mxX <= cp->minX || mnX >= cp->maxX) return true;
    int32_t bindCid = cid;
    const DpPut* bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
    if (!nxBindCamStatePutFast(r, d, inner, fx, pc, cp, bindPut, bindCid)) return true;
    nhLineAsBound(r, pc);
    float syOff = pc->isGroup ? pc->grpShiftY : 0.0f;
    y1 += syOff; y2 += syOff;
    float ox, oy;
    if (__builtin_expect(pc->lnHalf, 1)) {
        float halfW = pc->lnT > aw ? pc->lnT * (0.0f > width ? -0.5f : 0.5f) : width * 0.5f;
        bool whole = false;
        if (__builtin_expect(pc->lnProjOk, 1)) {
            float ax = fabsf(dx), ay = fabsf(dy);
            bool flat = ax * pc->lnKx >= ay * pc->lnKy;
            float dist = flat ? ax : ay;
            float w = aw * (flat ? pc->lnKy : pc->lnKx);
            float dd = dist * dist, cc = w * w * len2;
            float n = 2.203369140625f * dd > cc ? 1.0f : 6.172119140625f * dd > cc ? 2.0f : 12.140869140625f * dd > cc ? 3.0f : 0.0f;
            if (n > 0.0f) {
                float h = n * (flat ? pc->lnHy : pc->lnHx);
                ox = flat ? 0.0f : copysignf(h, -dy * halfW);
                oy = flat ? copysignf(h, dx * halfW) : 0.0f;
                whole = true;
            }
        }
        if (!whole) {
            float invL = halfW / sqrtf(len2);
            ox = -dy * invL;
            oy = dx * invL;
        }
#ifdef ENABLE_WAD16
        else if (__builtin_expect(pc->lnAlignOk && (dy == 0.0f || dx == 0.0f), 0)) {
            if (!nhLineSpanCold(pc, dx, dy, width, &x1, &y1, &x2, &y2, &ox, &oy)) return true;
        }
#endif
    } else {
        float invL = (width * 0.5f) / sqrtf(len2);
        ox = -dy * invL;
        oy = dx * invL;
    }
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    CtrVertex* v = nhFastAllocWhite(r, fx);
    if (__builtin_expect(v == nullptr, 0)) return false;
    float px[4], py[4];
    px[0] = x1 + ox; py[0] = y1 + oy;
    px[1] = x1 - ox; py[1] = y1 - oy;
    px[2] = x2 - ox; py[2] = y2 - oy;
    px[3] = x2 + ox; py[3] = y2 + oy;
    nxWriteQuad(v, px, py, 0.5f, 0.5f, 0.5f, 0.5f, col);
    if (__builtin_expect(pc->prof != nullptr, 0)) pc->prof->cLineFast++;
    return true;
}

static NX_COLD void nhEnsureGridMap(CtrRenderer* r) {
    r->gridMap.surface = r->boundSurface;
    r->gridMap.on = r->gridMap.x = r->gridMap.y = false;
    r->gridMap.kx = r->gridMap.ox = r->gridMap.invKx = 0.0f;
    r->gridMap.ky = r->gridMap.oy = r->gridMap.invKy = 0.0f;
    if (!(r->grid.x || r->grid.y) || !r->gameProjection || r->base.runner == nullptr ||
        r->boundSurface != r->base.runner->applicationSurfaceId) return;
    const C3D_Mtx* m = &r->projection;
#ifdef CTRPORT_DRAWPATH
    { const C3D_Mtx* CtrDrawpath_gridProjection(const CtrRenderer*); m = CtrDrawpath_gridProjection(r); }
#endif
    if (m->r[0].y != 0.0f || m->r[1].x != 0.0f || m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f) return;
    float kx = m->r[0].x * 0.5f * (float) r->viewport.w;
    float ky = -m->r[1].y * 0.5f * (float) r->viewport.h;
    if (r->grid.x && kx > 0.0f) {
        r->gridMap.kx = kx;
        r->gridMap.ox = (m->r[0].w + 1.0f) * 0.5f * (float) r->viewport.w + (float) r->viewport.x;
        r->gridMap.invKx = 1.0f / kx;
        r->gridMap.on = r->gridMap.x = true;
    }
    if (r->grid.y && ky > 0.0f) {
        r->gridMap.ky = ky;
        r->gridMap.oy = (1.0f - m->r[1].w) * 0.5f * (float) r->viewport.h + (float) r->viewport.y;
        r->gridMap.invKy = 1.0f / ky;
        r->gridMap.on = r->gridMap.y = true;
    }
}

static NX_COLD void nhTextLineSnap(CtrRenderer* r, uint8_t snapText, float px0, float py0, float* dx, float* dy) {
    if (snapText == 3u) {
        const C3D_Mtx* m = &r->projection;
        float hw = 0.5f * (float) r->viewport.w, hh = 0.5f * (float) r->viewport.h;
        float kx = m->r[0].x * hw, ky = -m->r[1].y * hh;
        float sx = kx * px0 + (m->r[0].w + 1.0f) * hw;
        float sy = ky * py0 + (1.0f - m->r[1].w) * hh;
        *dx = (floorf(sx + 0.5f) - sx) / kx;
        *dy = (floorf(sy + 0.5f) - sy) / ky;
    } else if (snapText == 1u) {
        // CtrNeonX_replay always runs inside a live composed Split Draw (composed == true),
        // so CtrTextpc_lineDelta's textPcOriginalDraw is always false -> exact textLegacyEvenExcess!
        // (Fixes r->base.vtable == inner fooling CtrTextpc_lineDelta AND drops a noipa call per line.)
        float gx = r->gridMap.kx * px0 + r->gridMap.ox;
        float gy = r->gridMap.ky * py0 + r->gridMap.oy;
        int32_t fx = 16384 - (int32_t) (16384.5f - gx);
        int32_t fy = 16384 - (int32_t) (16384.5f - gy);
        *dx = -(gx - (float) (fx & ~1)) * r->gridMap.invKx;
        *dy = -(gy - (float) (fy & ~1)) * r->gridMap.invKy;
    } else {
        float gx = r->gridMap.kx * px0 + r->gridMap.ox;
        float gy = r->gridMap.ky * py0 + r->gridMap.oy;
        int32_t fx = 16384 - (int32_t) (16384.5f - gx);
        int32_t fy = 16384 - (int32_t) (16384.5f - gy);
        *dx = -(gx - (float) (fx + (fx & 1))) * r->gridMap.invKx;
        *dy = -(gy - (float) (fy + (fy & 1))) * r->gridMap.invKy;
    }
}

static NX_COLD float nhTextLineWidthCold(const Font* font, const char* s, uint32_t lineLen) {
    float lw = 0.0f;
    for (uint32_t i = 0u; i < lineLen; i++) {
        FontGlyph* g = font->glyphLUT[(uint8_t) s[i]];
        if (g == nullptr) continue;
        lw += (float) g->shift;
        if (i + 1u < lineLen && g->kerningCount != 0)
            lw += TextUtils_getKerningOffset(g, (uint8_t) s[i + 1u]);
    }
    return lw;
}

static NX_COLD bool nhTextScaledHasThinruleCold(const Font* font, uint32_t pageId, int32_t fSrcX, int32_t fSrcY,
                                                const char* s, uint32_t len) {
    const uint32_t* tbits = Thinrule_table.bits;
    if (tbits == nullptr || Thinrule_table.count == 0u || pageId > 255u) return false;
    const ThinruleEntry* ents = Thinrule_table.entries;
    for (uint32_t k = 0u; k < len; k++) {
        uint8_t ch = (uint8_t) s[k];
        if (ch <= 0x20u) continue;
        FontGlyph* g = font->glyphLUT[ch];
        if (g == nullptr || g->sourceWidth == 0 || g->sourceHeight == 0) continue;
        uint32_t gx = (uint32_t) (fSrcX + g->sourceX);
        uint32_t gy = (uint32_t) (fSrcY + g->sourceY);
        if (gx >= 4096u || gy >= 4096u) continue;
        uint32_t bit = thinruleHash(gx, gy);
        if ((tbits[bit >> 5] >> (bit & 31) & 1u) == 0u) continue;
        uint32_t key = (pageId << 24) | (gy << 12) | gx;
        uint32_t lo = 0u, hi = Thinrule_table.count;
        while (hi > lo) {
            uint32_t mid = (lo + hi) >> 1;
            if (key > ents[mid].key) lo = mid + 1u;
            else hi = mid;
        }
        if (lo < Thinrule_table.count && ents[lo].key == key &&
            ents[lo].w == g->sourceWidth && ents[lo].h == g->sourceHeight) {
            return true;
        }
    }
    return false;
}

static NX_COLD bool nhTextEmitScaledCold(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                         C3D_Tex* tex, float gxA, float gyA, float gxB, float gyB,
                                         float u0, float v0, float u1, float v1,
                                         bool fineStraight, CtrColor finePremCol) {
    if (0 <= r->boundSurface && pc->gridOn) {
        float sdx = pc->smVert ? 0.0f : -0.5f * pc->gmInvKx;
        float sdy = pc->gmY ? -0.5f * pc->gmInvKy : 0.0f;
        gxA += sdx; gxB += sdx; gyA += sdy; gyB += sdy;
    }
    CtrVertex* v = nhFastAllocQuadCold(r, fx, tex, 1u, fineStraight ? 0u : 1u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    nxWriteRect(v, gxA, gyA, gxB, gyB, u0, v0, u1, v1, finePremCol);
    if (fx->countStats) fx->stats->fastTiles++;
    return true;
}

// Cold NxFontSlot miss resolver (split out of nhReplayTextFast to save ~2 KB of L1I!).
static NX_COLD bool nhFontSlotMiss(CtrRenderer* r, const NxPassCtx* pc, NxFontSlot* fs,
                                   int32_t fontIdx, float sx, float sy, float ux, float vy,
                                   bool onApp) {
    const C3D_Mtx* p = &r->projection;
    const struct CtrFontReach* reach =
        ((uint32_t) fontIdx < r->fontReachCount && r->fontReach != nullptr) ? &r->fontReach[fontIdx] : nullptr;
    uint8_t fineMode = 0u;
    if (r->smart.active && onApp && smartPerDrawState(r)) {
        float side = smartTexelSide(r, ux, 0.0f, 0.0f, vy);
        if (side < SMART_FINE_SIDE) {
            bool isFine = (side * 2.0f < SMART_FINE_SIDE);
            if (!isFine) {
                if (reach == nullptr || reach->smart == 0) return false;
                isFine = (reach->smart == SMART_FINE);
            }
            if (isFine) {
                if ((pc->asrMask & NH_R3_FINE_TEXT) == 0u || pc->isGroup) return false;
                if (reach == nullptr || reach->clean == 0u) return false;
                if (reach->clean == 1u) fineMode = 1u;
                else if (reach->clean == 4u) fineMode = 2u;
                // else reach->clean == 2u || 3u: smartTextFine returns false -> regular nearest fast path!
            }
        }
    }
    uint8_t stp = 0u;
    if (pc->textSnap) {
        if (r->gridMap.on) {
            float glyphPx = fabsf(sx * p->r[0].x) * 0.5f * (float) r->viewport.w;
            float pairs = roundf(glyphPx * 0.5f);
            if (pairs >= 1.0f && fabsf(glyphPx - 2.0f * pairs) < 0.01f) {
                stp = 1u;
            } else if (fabsf(glyphPx - 1.0f) < 0.01f) {
                if (reach == nullptr || !reach->ready) return false;
                if (reach->evenSteps) stp = 1u;
            }
        }
#ifdef ENABLE_WAD16
        if (stp == 0u && fineMode == 0u && r->boundSurface >= 0 && r->boundTarget != nullptr &&
            !(r->filterOverride != 0 ? r->filterOverride == FILTER_LINEAR : r->base.texFilter) && !r->smart.emitting) {
            const CtrSurface* bs = &r->surfaces[r->boundSurface];
            if (bs->shift == 1 && !bs->windowed && (bs->nativeScale || onApp) &&
                r->viewport.x == 0 && r->viewport.y == 0 && r->viewport.w == bs->width && r->viewport.h == bs->height &&
                r->gameProjection && p->r[0].y == 0.0f && p->r[1].x == 0.0f &&
                p->r[3].x == 0.0f && p->r[3].y == 0.0f && p->r[3].w == 1.0f) {
                float gsX = fabsf(p->r[0].x * (0.5f * (float) bs->width) * sx);
                float gsY = fabsf(p->r[1].y * (0.5f * (float) bs->height) * sy);
                if (gsX >= 1.0f && gsY >= 1.0f && gsX < 8388608.0f && gsY < 8388608.0f &&
                    gsX == (float) (int32_t) gsX && gsY == (float) (int32_t) gsY) {
                    stp = 3u;
                }
            }
        }
#endif
    }
    // This cache is invalidated on a camera/state change; its remaining
    // inputs are the nominal font scale and the stock transform's actual
    // one-texel extent. Preserve both (floating point cancellation at x/y).
    fs->fontIdx = fontIdx;
    fs->sxBits = nxFloatBits(sx); fs->syBits = nxFloatBits(sy);
    fs->uxBits = nxFloatBits(ux); fs->vyBits = nxFloatBits(vy);
    fs->snapText = stp;
    fs->fineMode = fineMode;
    return true;
}

#if defined(ENABLE_WAD16) && !defined(CTRPORT_RENDER_TIMING)
// One of Omega's authored Book words (NX_TEXT_BOOK, nxTextMark) on a real Top camera of a Split pass (not fixedCam, group
// or logical). nhReplayTextFast keeps the word in its batch (its bind, tile runs and quads) but lays it out as
// drawTextImpl does, in place of the fast emitter's two departures from it. (1) The line rule: textSnapKind's kind, then
// glyphTieEligible's 3, as drawTextImpl takes them, never the font slot's (whose even-pixel rule has no whole-Y test and
// moved a word's line; the slot cache is left as it is). (2) The texels: textCentreEmit's centring per glyph
// (textCentreShift on the glyph's own surface edges, kept only where textSameTiles keeps its tile), its corners and
// texture coordinates by utxEmitPageRegion's in-tile sums (utxQuadPosition, utxKeep). The same stock functions in the
// same order, so the quads are the stock layout's. A glyph whose page rect ends on its tile's far edge or starts on the
// page's first column or row refuses the whole command before any glyph is written (nhBookEdge: textSameTiles keeps a
// shift there that leaves the tile, which utxEmitPageRegion then hands to emitPageTiles' clip); the stock op draws it.
NX_INL bool nhBookTop(const NxPassCtx* pc, const NxCamPrep* cp, const NxCmd* cmd) {
    if (__builtin_expect(cmd->op != NX_OP_TEXT || cmd->flags != NX_TEXT_BOOK, 1)) return false;
    return !(pc->fixedCam || pc->isGroup || pc->panel != 0u || cp->panel != 0u);
}

typedef struct {
    float kx, ox, ky, oy, vx0, vx1, vy0, vy1; // textCentreEmit's surface map and viewport, the bound camera's
    uint32_t keyA, keyB, keyT, keyH;          // the last glyph's vertical inputs (textCentreShift is pure)
    float dv;
    bool centre, dvHave;
} NhBookLine;

NX_INL bool nhBookEdge(int32_t gx0, int32_t gy0, int32_t gx1, int32_t gy1, int32_t tw, int32_t th) {
    return gx0 == 0 || gy0 == 0 || ((gx1 + 1) & (tw - 1)) == 0 || ((gy1 + 1) & (th - 1)) == 0;
}

// The stock line rule and centring for this command on the bound camera (after nxBindCamState, as drawTextImpl runs
// after the slow op's bind). False (the fast emitter as before) for fine text, which the stock draws through Smart.
static NX_COLD bool nhBookExactLine(CtrRenderer* r, NhBookLine* bl, int32_t fontIdx, Font* font, const NxCmd* cmd,
                                    float sx, float sy, uint8_t fineMode, uint8_t* snapText) {
    if (fineMode != 0u) return false;
    bool was = textCentreOn;
    int32_t kind = textSnapKind(r, fontIdx, font, cmd->c, cmd->d, cmd->e);
    bool on = textCentreOn;
    textCentreOn = was;
    if (kind == 0 && cmd->e == 0.0f && glyphTieEligible(r, sx, sy)) kind = 3;
    if ((kind == 1 || kind == 2) && r->gridMap.surface != r->boundSurface) nhEnsureGridMap(r);
    *snapText = (uint8_t) kind;
    bl->centre = on && !r->smart.emitting && !(r->filterOverride != 0 ? r->filterOverride == FILTER_LINEAR : r->base.texFilter);
    bl->dvHave = false;
    if (bl->centre) {
        const C3D_Mtx* m = &r->projection;
        float hw = 0.5f * (float) r->viewport.w, hh = 0.5f * (float) r->viewport.h;
        float vx = (float) r->viewport.x, vy = (float) r->viewport.y;
        bl->kx = m->r[0].x * hw, bl->ox = (m->r[0].w + 1.0f) * hw + vx;
        bl->ky = -m->r[1].y * hh, bl->oy = (1.0f - m->r[1].w) * hh + vy;
        bl->vx0 = vx, bl->vx1 = vx + (float) r->viewport.w;
        bl->vy0 = vy, bl->vy1 = vy + (float) r->viewport.h;
    }
    return true;
}

// One glyph: page rect [gx0, +w) x [gy0, +h) on the tile at (ox, oy), quad corners (xa, ya)..(xb, yb) after the line's
// snap. textCentreEmit's shift, then utxEmitPageRegion's sums, into the fast batch.
static NX_COLD bool nhBookExactGlyph(CtrRenderer* r, NxFast* fx, NhBookLine* bl, C3D_Tex* tex, uint8_t lin,
                                     int32_t gx0, int32_t gy0, const FontGlyph* g, float xa, float ya, float xb,
                                     float yb, float ox, float oy, int32_t tw, int32_t th, float invW, float invH,
                                     CtrColor col) {
    float sx0 = (float) gx0, sy0 = (float) gy0;
    float sx1 = sx0 + (float) g->sourceWidth, sy1 = sy0 + (float) g->sourceHeight;
    if (bl->centre) {
        float du = textCentreShift(bl->kx * xa + bl->ox, bl->kx * xb + bl->ox, sx0, sx1, bl->vx0, bl->vx1);
        float dv;
        if (bl->dvHave && bl->keyA == nxFloatBits(ya) && bl->keyB == nxFloatBits(yb) && bl->keyT == nxFloatBits(sy0) &&
            bl->keyH == nxFloatBits(sy1)) {
            dv = bl->dv;
        } else {
            dv = textCentreShift(bl->ky * ya + bl->oy, bl->ky * yb + bl->oy, sy0, sy1, bl->vy0, bl->vy1);
            bl->keyA = nxFloatBits(ya), bl->keyB = nxFloatBits(yb), bl->keyT = nxFloatBits(sy0), bl->keyH = nxFloatBits(sy1);
            bl->dv = dv, bl->dvHave = true;
        }
        if (textSameTiles(sx0, sx1, sx0 + du, sx1 + du, (float) tw) &&
            textSameTiles(sy0, sy1, sy0 + dv, sy1 + dv, (float) th)) {
            sx0 = utxKeep(sx0 + du);
            sx1 = utxKeep(sx1 + du);
            sy0 = utxKeep(sy0 + dv);
            sy1 = utxKeep(sy1 + dv);
        }
    }
    // Round the shifted extents before the UV sums, as stock does across its call boundary.
    float w = utxKeep(sx1 - sx0), h = utxKeep(sy1 - sy0);
    float bx = utxKeep(sx0 - ox), by = utxKeep(sy0 - oy);
    float px[4] = { xa, xb, xb, xa }, py[4] = { ya, ya, yb, yb }, qx[4], qy[4];
    float s0 = utxKeep(0.0f), s1 = utxKeep(1.0f);
    utxQuadPosition(px, py, s0, s0, &qx[0], &qy[0]);
    utxQuadPosition(px, py, s1, s0, &qx[1], &qy[1]);
    utxQuadPosition(px, py, s1, s1, &qx[2], &qy[2]);
    utxQuadPosition(px, py, s0, s1, &qx[3], &qy[3]);
    CtrVertex* v = nxFastAllocQuad(r, fx, tex, lin, 0u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    nxWriteQuad(v, qx, qy, bx * invW, by * invH, (bx + w) * invW, (by + h) * invH, col);
    return true;
}
// nhReplayTextFast's hooks, each on the line it joins: the command's admission, its whole-command edge refusal (in the
// glyph check, before the bind), its line rule (after the font slot), and each glyph's quad.
#define NH_BX_DECL(pc, cp, cmd) bool bookExact = nhBookTop(pc, cp, cmd); NhBookLine bl;
#define NH_BX_EDGE(gx0, gy0, gx1, gy1, tw, th) \
    if (__builtin_expect(bookExact, 0) && nhBookEdge(gx0, gy0, gx1, gy1, tw, th)) return false;
#define NH_BX_LINE(r, fontIdx, font, cmd, sx, sy) /* (fineText: the stock's per-glyph layout, NH_R3_FINE_TEXT as built) */ \
    if (__builtin_expect(bookExact, 0)) \
        bookExact = fineText && nhBookExactLine(r, &bl, fontIdx, font, cmd, sx, sy, fineMode, &snapText);
#define NH_BX_GLYPH(args) if (__builtin_expect(bookExact, 0)) { if (!nhBookExactGlyph args) return false; } else
#else // (a render timing build has no stock centring: the fast emitter as it was)
#define NH_BX_DECL(pc, cp, cmd)
#define NH_BX_EDGE(gx0, gy0, gx1, gy1, tw, th)
#define NH_BX_LINE(r, fontIdx, font, cmd, sx, sy)
#define NH_BX_GLYPH(args)
#endif
// Fast inline plain ASCII bitmap text emitter (NH_FAST_TEXTLN + NH_R3_FINE_TEXT):
// coalesces dialogue writer 1-char calls, HUD strings, aligned & multi-line fine text into a SINGLE GPU batch!
static NX_HOT bool nhReplayTextFast(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                    NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                    const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    bool fineText = (pc->asrMask & NH_R3_FINE_TEXT) != 0u; NH_BX_DECL(pc, cp, cmd)
    if (cmd->e != 0.0f || r->trackText) {
        if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
        return false;
    }
    const float* pa = &args->aux[cmd->u1];
    int32_t fontIdx = nxBitsI32(pa[0]);
    int32_t halign = nxBitsI32(pa[1]);
    int32_t valign = nxBitsI32(pa[2]);
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17) && defined(CTRPORT_TEXTSHIP)
    // Smalltext owns live cross-call carry and HUD shake slots. A replay of
    // only its geometry cannot substitute for executing the draw.
    bool hash = false;
    if (CtrSmoothWriter_textEntry != nullptr &&
        (!CtrSmoothWriter_textEntry(&r->base, fontIdx, &hash) || hash)) {
        if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefSmall++;
        return false;
    }
#endif
    if (!fineText && (halign != 0 || valign != 0)) return false;
    uint32_t color;
    float alpha;
    if (cmd->op == NX_OP_TEXT) {
        color = cmd->color;
        alpha = pa[3];
    } else {
        if (cmd->flags != 0) { if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++; return false; } // isUI
        int32_t c1 = nxBitsI32(pa[3]);
        if (c1 != nxBitsI32(pa[4]) || c1 != nxBitsI32(pa[5]) || c1 != nxBitsI32(pa[6])) {
            if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
            return false;
        }
        color = (uint32_t) c1;
        alpha = cmd->h;
    }
    if (alpha <= 0.0f) return true;
    DataWin* dw = r->base.dataWin;
    if (dw == nullptr || (uint32_t) fontIdx >= dw->font.count) return false;
    Font* font = &dw->font.fonts[fontIdx];
    if (font->isSpriteFont) {
        if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefSprFont++;
        return false;
    }
    if (font->tpagIndex < 0 || (uint32_t) font->tpagIndex >= r->originalTpagCount) return false;
    const TexturePageItem* ftp = &dw->tpag.items[font->tpagIndex];
    if ((uint32_t) ftp->texturePageId >= r->textures.pageCount) return false;
    CtrPage* fpg = &r->textures.pages[ftp->texturePageId];
    if (!fpg->layoutKnown || fpg->tiles == nullptr) return false;
    const char* s = &args->text[cmd->tpag];
    if (s[0] == '\0') return true;
    float sx = cmd->c * font->scaleX;
    float sy = cmd->d * font->scaleY;
    if (sx == 0.0f || sy == 0.0f) return true;
    int32_t tw = fpg->tileW, th = fpg->tileH;
    if (tw <= 0 || th <= 0 || (tw & (tw - 1)) != 0 || (th & (th - 1)) != 0) return false;
    uint32_t shX = (uint32_t) __builtin_ctz((uint32_t) tw);
    uint32_t shY = (uint32_t) __builtin_ctz((uint32_t) th);
    float invW = nhU32ToF((127u - shX) << 23);
    float invH = nhU32ToF((127u - shY) << 23);
    int32_t fSrcX = ftp->sourceX, fSrcY = ftp->sourceY;
    uint32_t len = 0u, lineCount = 1u, visGlyphs = 0u, maxSrcH = 0u;
    uint32_t tileRuns = 0u;
    int32_t prevTile = -1;
    uint32_t maxLen = fineText ? 512u : 128u;
    for (; s[len] != '\0'; len++) {
        uint8_t ch = (uint8_t) s[len];
        if (len >= maxLen || ch >= 0x7Fu) {
            if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
            return false;
        }
        if (ch == '\n' || ch == '\r') {
            if (!fineText) return false;
            lineCount++;
            uint8_t nxt = (uint8_t) s[len + 1u];
            if ((nxt == '\n' || nxt == '\r') && nxt != ch) len++;
            continue;
        }
        if (ch < 0x20u || (!fineText && ch == '#')) {
            if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
            return false;
        }
        if (ch == ' ') continue;
        FontGlyph* g = font->glyphLUT[ch];
        if (g == nullptr) {
            if (!fineText) return false;
            continue;
        }
        if (!fineText && g->kerningCount != 0) return false;
        if (g->sourceWidth == 0 || g->sourceHeight == 0) continue;
        if (g->sourceHeight > maxSrcH) maxSrcH = g->sourceHeight;
        int32_t gx0 = fSrcX + g->sourceX, gy0 = fSrcY + g->sourceY;
        int32_t gx1 = gx0 + g->sourceWidth - 1, gy1 = gy0 + g->sourceHeight - 1;
        if (gx0 < 0 || gy0 < 0) return false;
        int32_t tx0 = gx0 >> shX, ty0 = gy0 >> shY;
        if (tx0 != (gx1 >> shX) || ty0 != (gy1 >> shY) || tx0 >= fpg->tilesX || ty0 >= fpg->tilesY) return false;
        NH_BX_EDGE(gx0, gy0, gx1, gy1, tw, th)
        int32_t tileIdx = ty0 * fpg->tilesX + tx0;
        CtrTile* tl = &fpg->tiles[tileIdx];
        if (!tl->valid && tl->format != CTR_TILE_EMPTY) return false;
        if (tl->valid && tileIdx != prevTile) {
            prevTile = tileIdx;
            tileRuns++;
        }
        visGlyphs++;
    }
    if (visGlyphs == 0u) return true;
    float lineStride = (0.0f > cmd->f) ? TextUtils_lineStride(font) : (cmd->f / (font->scaleY != 0.0f ? font->scaleY : 1.0f));
    float valignOffset = 0.0f;
    if (valign == 1) valignOffset = -((float) lineCount * lineStride) * 0.5f;
    else if (valign == 2) valignOffset = -((float) lineCount * lineStride);
    float topLY = valignOffset - (float) font->ascenderOffset;
    float botLY = topLY + (float) (lineCount - 1u) * lineStride;
    float loLY = topLY < botLY ? topLY : botLY;
    float hiLY = (topLY > botLY ? topLY : botLY) + (float) maxSrcH;
    float wy0 = cmd->b + loLY * sy, wy1 = cmd->b + hiLY * sy;
    float lMnY = wy0 < wy1 ? wy0 : wy1, lMxY = wy0 < wy1 ? wy1 : wy0;
    float legacyY = cmd->b - (float) font->ascenderOffset * sy;
    if (!fineText) {
        float h = (float) (font->maxGlyphHeight > 0 ? font->maxGlyphHeight : 32u) * sy;
        lMnY = h >= 0.0f ? legacyY : legacyY + h;
        lMxY = h >= 0.0f ? legacyY + h : legacyY;
    }
    if (lMxY <= cp->minY || lMnY >= cp->maxY) return true;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    if (__builtin_expect(pc->fontDirty, 0)) {
        nhResetFontCache(pc);
        pc->fontDirty = false;
    }
    if (pc->textSnap && r->gridMap.surface != r->boundSurface) nhEnsureGridMap(r);
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t snapText = 0u;
    uint8_t fineMode = 0u;
    bool onApp = (r->base.runner != nullptr && r->boundSurface == r->base.runner->applicationSurfaceId);
    if (pc->fontCache != nullptr && (r->smart.active || pc->textSnap)) {
        float ux = sx, vy = sy;
        if (r->smart.active && onApp) {
            float x = cmd->a, y = cmd->b + (pc->isGroup ? pc->grpShiftY : 0.0f);
            ux = (x + sx) - x;
            vy = (y + sy) - y;
        }
        uint32_t sxb = nxFloatBits(sx), syb = nxFloatBits(sy), uxb = nxFloatBits(ux), vyb = nxFloatBits(vy);
        uint32_t h = ((uint32_t) fontIdx * 31u ^ (sxb >> 16) ^ (syb >> 16) ^
                      (uxb >> 16) ^ (vyb >> 16)) & (NX_FONT_SLOTS - 1u);
        NxFontSlot* fs = &pc->fontCache[h];
        if (__builtin_expect(fs->fontIdx != fontIdx || fs->sxBits != sxb || fs->syBits != syb ||
                             fs->uxBits != uxb || fs->vyBits != vyb, 0)) {
            if (!nhFontSlotMiss(r, pc, fs, fontIdx, sx, sy, ux, vy, onApp)) {
                if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
                return false;
            }
        }
        snapText = fs->snapText;
        fineMode = fs->fineMode;
    } else if (r->smart.active) {
        return false;
    }
    // Stock Smart uses the glyph's alpha with straight colour when fog replaces RGB.
    NH_BX_LINE(r, fontIdx, font, cmd, sx, sy) bool fineStraight = fineMode == 2u || r->fogEnable;
    if (fineMode != 0u) {
        if (pc->isGroup || !pc->smOk || r->smart.copy != nullptr || recordingSurface(r) != nullptr ||
            (0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version)) {
            if (pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
            return false;
        }
#ifdef ENABLE_WAD16
        if (snapText == 0u && fntmainSnap(r, fontIdx, font, s, sx, sy, cmd->e)) snapText = 1u;
#endif
        // If fine text is scaled away from 1:1, verify no glyph corner hits Thinrule_table before emitting anything.
        if (__builtin_expect(fabsf(fabsf(sx * pc->smKx) - 1.0f) > 0.01f || fabsf(fabsf(sy * pc->smKy) - 1.0f) > 0.01f, 0)) {
            if (nhTextScaledHasThinruleCold(font, (uint32_t) ftp->texturePageId, fSrcX, fSrcY, s, len)) return false;
        }
    }
    // A refusal retries the whole command, not just the remaining glyphs. Reserve both rings before glyph one.
    // Each glyph emits at most nine quads (fine) or one (ordinary). Only the first can need vertex alignment;
    // the allocator can ask for eight slots on the last texture change even if it only writes four. As with
    // ASG_ROOM_WORDS, 512 words cover one texture batch; the base allowance includes any pending stock draw.
    uint32_t needV = 4u + visGlyphs * (fineMode != 0u ? 36u : 4u);
    uint32_t needWords = CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS + 512u * tileRuns;
    if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + needV > r->vertexLimit ||
        gpuCmdBufOffset + needWords > gpuCmdBufSize) {
        if (fineText && pc->asrStats != nullptr) pc->asrStats->txtRefOther++;
        return false;
    }
    CtrColor col = nxMakeColor(color, alpha);
    CtrColor finePremCol = (fineMode != 0u && !fineStraight) ? nxPremult(col) : col;
    uint32_t frame = r->textures.frame;
    fpg->lastUsedFrame = frame;
    int32_t lastIdx = -1;
    C3D_Tex* lastTex = nullptr;
    float lastOx = 0.0f, lastOy = 0.0f;
    float cMinX = pc->cMinX, cMaxX = pc->cMaxX;
    float oyOff = pc->isGroup ? pc->grpShiftY : 0.0f;
    float cMinY = pc->cMinY + oyOff, cMaxY = pc->cMaxY + oyOff;
    float baseX = cmd->a, baseY = cmd->b + oyOff;
    float cursorY = topLY;
    uint32_t lineStart = 0u;
    for (uint32_t li = 0u; li < lineCount; li++) {
        uint32_t lineEnd = lineStart;
        while (lineEnd < len && s[lineEnd] != '\n' && s[lineEnd] != '\r') lineEnd++;
        uint32_t lineLen = lineEnd - lineStart;
        float cursorX = fineText ? 0.0f : baseX;
        if (__builtin_expect(halign != 0 && lineLen != 0u, 0)) {
            float lw = nhTextLineWidthCold(font, &s[lineStart], lineLen);
            if (halign == 1) cursorX = -lw * 0.5f;
            else if (halign == 2) cursorX = -lw;
        }
        float snapX = 0.0f, snapY = 0.0f;
        bool lineSnapped = (snapText == 0u);
        for (uint32_t i = 0u; i < lineLen; i++) {
            uint8_t ch = (uint8_t) s[lineStart + i];
            FontGlyph* g = font->glyphLUT[ch];
            if (g == nullptr) continue;
            bool drew = (ch == ' ');
            if (!drew && g->sourceWidth != 0 && g->sourceHeight != 0) {
                drew = true;
                float x0, x1, y0, y1;
                if (fineText) {
                    float lx0 = cursorX + (float) g->offset;
                    x0 = baseX + lx0 * sx;
                    x1 = baseX + (lx0 + (float) g->sourceWidth) * sx;
                    y0 = baseY + cursorY * sy;
                    y1 = baseY + (cursorY + (float) g->sourceHeight) * sy;
                } else {
                    x0 = cursorX + (float) g->offset * sx;
                    x1 = x0 + (float) g->sourceWidth * sx;
                    y0 = legacyY + oyOff;
                    y1 = y0 + (float) g->sourceHeight * sy;
                }
                if (__builtin_expect(!lineSnapped, 0)) {
                    nhTextLineSnap(r, snapText, x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1, &snapX, &snapY);
                    lineSnapped = true;
                }
                float gxA = x0 + snapX, gxB = x1 + snapX;
                float gyA = y0 + snapY, gyB = y1 + snapY;
                float mnX = gxA < gxB ? gxA : gxB, mxX = gxA < gxB ? gxB : gxA;
                float mnY = gyA < gyB ? gyA : gyB, mxY = gyA < gyB ? gyB : gyA;
                if (mxX > cMinX && mnX < cMaxX && (!fineText || (mxY > cMinY && mnY < cMaxY))) {
                    int32_t gx0 = fSrcX + g->sourceX, gy0 = fSrcY + g->sourceY;
                    int32_t tx = gx0 >> shX, ty = gy0 >> shY;
                    int32_t tidx = ty * fpg->tilesX + tx;
                    if (tidx != lastIdx) {
                        CtrTile* tl = &fpg->tiles[tidx];
                        if (tl->valid) {
                            nxTouchTile(r, tl, frame);
                            lastTex = CtrTextures_drawTex(tl);
                        } else {
                            lastTex = nullptr;
                        }
                        lastIdx = tidx;
                        lastOx = (float) (tx * tw);
                        lastOy = (float) (ty * th);
                    }
                    if (lastTex != nullptr) {
                        if (fineMode != 0u) {
                            uint8_t fwhy = nhFineEmitSingleTileHot(
                                r, fx, pc, lastTex, nullptr, lastOx, lastOy, invW, invH,
                                (float) gx0, (float) gy0,
                                (float) (gx0 + g->sourceWidth), (float) (gy0 + g->sourceHeight),
                                gxA, gyA, gxB, gyB, col, fineStraight, nullptr);
                            if (__builtin_expect(fwhy == NX_FINE_SHAPE, 0)) {
                                float u0 = ((float) gx0 - lastOx) * invW;
                                float v0 = ((float) gy0 - lastOy) * invH;
                                if (!nhTextEmitScaledCold(r, fx, pc, lastTex, gxA, gyA, gxB, gyB,
                                                          u0, v0, u0 + (float) g->sourceWidth * invW,
                                                          v0 + (float) g->sourceHeight * invH,
                                                          fineStraight, finePremCol))
                                    return false;
                            } else if (__builtin_expect(fwhy != 0u, 0)) {
                                return false;
                            }
                        } else NH_BX_GLYPH((r, fx, &bl, lastTex, wantLin, gx0, gy0, g, gxA, gyA, gxB, gyB, lastOx, lastOy, tw, th, invW, invH, col)) {
                            float u0 = ((float) gx0 - lastOx) * invW;
                            float v0 = ((float) gy0 - lastOy) * invH;
                            float u1 = u0 + (float) g->sourceWidth * invW;
                            float v1 = v0 + (float) g->sourceHeight * invH;
                            CtrVertex* v = nxFastAllocQuad(r, fx, lastTex, wantLin, 0u);
                            if (__builtin_expect(v == nullptr, 0)) return false;
                            nxWriteRect(v, gxA, gyA, gxB, gyB, u0, v0, u1, v1, col);
                        }
                    }
                }
            }
            if (fineText) {
                cursorX += (float) g->shift;
                if (__builtin_expect(drew && i + 1u < lineLen && g->kerningCount != 0, 0))
                    cursorX += TextUtils_getKerningOffset(g, (uint8_t) s[lineStart + i + 1u]);
            } else {
                cursorX += (float) g->shift * sx;
            }
        }
        cursorY += lineStride;
        lineStart = lineEnd;
        if (lineStart < len) {
            char c0 = s[lineStart++];
            if (lineStart < len && (s[lineStart] == '\n' || s[lineStart] == '\r') && s[lineStart] != c0) lineStart++;
        }
    }
    if (__builtin_expect(pc->prof != nullptr, 0)) pc->prof->cTextFast++;
    if (pc->asrStats != nullptr && fineMode != 0u) {
        pc->asrStats->fineTxtHit++;
        pc->asrStats->fineTxtGlyphs += visGlyphs;
    }
    return true;
}

static void nxBoneSnapAt(CtrRenderer* r, float ix, float iy, uint32_t axes, float* dx, float* dy);

// Fast batched triangle-fan emitter inside NxFast (&r->white): frustum-culls + packs 2 fan triangles per quad!
// quadIndices pattern is {0, 1, 2, 0, 2, 3}, so (hub, rim[i], rim[i+1], rim[i+2]) matches ctrDrawTriangleFan bit-for-bit!
static NX_COLD bool nhReplayTrifanFast(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                       NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                       const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    uint32_t n = cmd->u1;
    if (n < 2u || cmd->h <= 0.0f) return true;
    const float* xs = &args->aux[cmd->u0];
    const float* ys = xs + n;
    float cx = cmd->a, cy = cmd->b;
    float loX = cx, hiX = cx, loY = cy, hiY = cy;
    for (uint32_t i = 0; i < n; i++) {
        float vx = xs[i], vy = ys[i];
        if (vx < loX) loX = vx;
        if (vx > hiX) hiX = vx;
        if (vy < loY) loY = vy;
        if (vy > hiY) hiY = vy;
    }
    if (hiY <= cp->minY || loY >= cp->maxY || hiX <= cp->minX || loX >= cp->maxX) return true;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    CtrColor cc = nxMakeColor(cmd->color, cmd->h);
    CtrColor ec = nxMakeColor((uint32_t) cmd->tpag, cmd->h);
    uint32_t cRgba, eRgba;
    memcpy(&cRgba, &cc, 4);
    memcpy(&eRgba, &ec, 4);
    float z = r->vertexZ;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    float hy = cy + gy;
    uint32_t tris = n - 1u;
    for (uint32_t i = 0; i < tris; i += 2u) {
        CtrVertex* v = nhFastAllocWhite(r, fx);
        if (__builtin_expect(v == nullptr, 0)) return false;
        uint32_t i2 = (i + 2u < n) ? (i + 2u) : (i + 1u);
        v[0].x = cx;       v[0].y = hy;           v[0].z = z; v[0].u = 0.5f; v[0].v = 0.5f; memcpy(&v[0].r, &cRgba, 4);
        v[1].x = xs[i];    v[1].y = ys[i] + gy;   v[1].z = z; v[1].u = 0.5f; v[1].v = 0.5f; memcpy(&v[1].r, &eRgba, 4);
        v[2].x = xs[i+1u]; v[2].y = ys[i+1u] + gy; v[2].z = z; v[2].u = 0.5f; v[2].v = 0.5f; memcpy(&v[2].r, &eRgba, 4);
        v[3].x = xs[i2];   v[3].y = ys[i2] + gy;  v[3].z = z; v[3].u = 0.5f; v[3].v = 0.5f; memcpy(&v[3].r, &eRgba, 4);
    }
    return true;
}

NX_INL void omegaDrawSprite(Renderer* rb, RendererVtable* inner, const NxCmd* cmd, float y) {
    CtrOmega_basis.enabled = true;
    inner->drawSprite(rb, cmd->tpag, cmd->a, y, cmd->c, cmd->d, cmd->e, cmd->f, cmd->g, cmd->color, cmd->h);
    CtrOmega_basis.enabled = false;
}

// A fan of a group run's second slice (gy: its rows above PC row 0) through the renderer's own fan, moved down gy room
// units, its hub and every rim point, as nhReplayTrifanFast emits it. The ys move in a copy: the recorded points are
// the run's other copies' too. Out of line, so that only this call holds the copy on its stack.
static NX_COLD void nhReplayTrifanShifted(Renderer* rb, RendererVtable* inner, const NxCmd* cmd, const float* aux, float gy) {
    float ys[NX_FAN_MAX];
    const float* from = &aux[cmd->u0 + cmd->u1];
    for (uint32_t k = 0; k < cmd->u1; k++) ys[k] = from[k] + gy;
    inner->drawTriangleFan(rb, cmd->a, cmd->b + gy, &aux[cmd->u0], ys, (int32_t) cmd->u1, cmd->color, (uint32_t) cmd->tpag, cmd->h);
}

static NX_COLD void nxReplaySlowOp(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                   NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                   const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    uint8_t op = cmd->op;
    nhLineAsBound(r, pc);
    NxReplayProf* prof = pc->prof;
    if (op == NX_OP_GROUP_SHOW) {
        nxFastEnd(r, fx);
        if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return;
        DpGroup* grp = (DpGroup*) d->blocks[DP_GROUP];
        if (grp != nullptr && grp->target != nullptr) {
            int16_t src[4];
            src[0] = (int16_t) cmd->a; src[1] = (int16_t) cmd->b;
            src[2] = (int16_t) cmd->c; src[3] = (int16_t) cmd->d;
            uint8_t q = (uint8_t) (cmd->color & 0xFFu);
            (void) dpDrawOwn(r, d, &grp->tex, grp->rows, src, q);
            r->citroCleanValid = false;
        }
        return;
    }
    if (pc->fastOk) {
        if (op == NX_OP_PLAIN_BATCH) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nxReplayPlainBatch(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastBatch += svcGetSystemTick() - t0;
            if (ok) return;
        } else if (op == NX_OP_TILE_RUN) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nhReplayTileRun(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastPart += svcGetSystemTick() - t0;
            if (ok) return;
        } else if (op == NX_OP_SPRITE_PART) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nxReplaySpritePart(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastPart += svcGetSystemTick() - t0;
            if (ok) return;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
        } else if (op == NX_OP_VINE_EXT) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nxReplayVineExt(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastPart += svcGetSystemTick() - t0;
            if (ok) return;
#endif
        } else if (op == NX_OP_STRIPS) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nxReplayStrips(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastStrip += svcGetSystemTick() - t0;
            if (ok) return;
        } else if (pc->fastTextLn && op == NX_OP_LINE) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nhReplayLineFast(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastLine += svcGetSystemTick() - t0;
            if (ok) return;
            if (prof) prof->cLineSlow++;
        } else if (pc->fastTextLn && (op == NX_OP_TEXT || op == NX_OP_TEXT_COLOR)) {
            uint64_t t0 = prof ? svcGetSystemTick() : 0;
            bool ok = nhReplayTextFast(r, d, inner, fx, pc, args, cp, cid, cmd);
            if (prof) prof->tFastText += svcGetSystemTick() - t0;
            if (ok) return;
            if (prof) prof->cTextSlow++;
        } else if (op == NX_OP_TRIFAN) {
            if (nhReplayTrifanFast(r, d, inner, fx, pc, args, cp, cid, cmd)) return;
        } else if (op == NX_OP_TRIANGLE && cmd->flags == 0) {
            // Filled triangle as degenerate quad (v0, v1, v2, v2) inside NxFast white batch (kills G256 2,376 slow tris!).
            if (cmd->h <= 0.0f) return;
            float x0 = cmd->a, y0 = cmd->b, x1 = cmd->c, y1 = cmd->d, x2 = cmd->e, y2 = cmd->f;
            float mnX = nxMinF(nxMinF(x0, x1), x2), mxX = nxMaxF(nxMaxF(x0, x1), x2);
            float mnY = nxMinF(nxMinF(y0, y1), y2), mxY = nxMaxF(nxMaxF(y0, y1), y2);
            if (mxY <= cp->minY || mnY >= cp->maxY || mxX <= cp->minX || mnX >= cp->maxX) return;
            int32_t bindCid = cid;
            const DpPut* bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
            if (!nxBindCamStatePut(r, d, inner, fx, pc, cp, bindPut, bindCid)) return;
            CtrVertex* v = nhFastAllocWhite(r, fx);
            if (v != nullptr) {
                const float* pa = &args->aux[cmd->u1];
                CtrColor c0 = nxMakeColor(nxFloatBits(pa[0]), cmd->h);
                CtrColor c1 = nxMakeColor(nxFloatBits(pa[1]), cmd->h);
                CtrColor c2 = nxMakeColor(nxFloatBits(pa[2]), cmd->h);
                uint32_t r0, r1, r2;
                memcpy(&r0, &c0, 4); memcpy(&r1, &c1, 4); memcpy(&r2, &c2, 4);
                float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
                float z = r->vertexZ;
                v[0].x = x0; v[0].y = y0 + gy; v[0].z = z; v[0].u = 0.5f; v[0].v = 0.5f; memcpy(&v[0].r, &r0, 4);
                v[1].x = x1; v[1].y = y1 + gy; v[1].z = z; v[1].u = 0.5f; v[1].v = 0.5f; memcpy(&v[1].r, &r1, 4);
                v[2].x = x2; v[2].y = y2 + gy; v[2].z = z; v[2].u = 0.5f; v[2].v = 0.5f; memcpy(&v[2].r, &r2, 4);
                v[3] = v[2];
                return;
            }
        }
    }
    int32_t bindCid = cid;
    const DpPut* bindPut = &cp->put;
    if (pc->wantSt->plainWorld) {
        if (op == NX_OP_PART_SNAP) {
            bindPut = nhPartSnapPutIn(cp, &args->aux[cmd->u0 + 8], &bindCid);
        } else if (op == NX_OP_LINE || op == NX_OP_LINE_COLOR) {
            float pad = fabsf(cmd->e) * 0.5f + 2.0f;
            float mnY = (cmd->b < cmd->d ? cmd->b : cmd->d) - pad;
            float mxY = (cmd->b < cmd->d ? cmd->d : cmd->b) + pad;
            if (mxY <= cp->minY || mnY >= cp->maxY) return;
            float mnX = (cmd->a < cmd->c ? cmd->a : cmd->c) - pad;
            float mxX = (cmd->a < cmd->c ? cmd->c : cmd->a) + pad;
            if (mxX <= cp->minX || mnX >= cp->maxX) return;
            bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
        } else if (op == NX_OP_RECT || op == NX_OP_RECT_COLOR || op == NX_OP_RECT_SNAP) { // (a snap's move: under a pixel)
            float mnY = (cmd->b < cmd->d ? cmd->b : cmd->d) - 2.0f;
            float mxY = (cmd->b < cmd->d ? cmd->d : cmd->b) + 3.0f;
            if (mxY <= cp->minY || mnY >= cp->maxY) return;
            float mnX = (cmd->a < cmd->c ? cmd->a : cmd->c) - 2.0f;
            float mxX = (cmd->a < cmd->c ? cmd->c : cmd->a) + 3.0f;
            if (mxX <= cp->minX || mnX >= cp->maxX) return;
            bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
        } else if (op == NX_OP_TRIANGLE) {
            float mnY = nxMinF(nxMinF(cmd->b, cmd->d), cmd->f) - 2.0f;
            float mxY = nxMaxF(nxMaxF(cmd->b, cmd->d), cmd->f) + 2.0f;
            if (mxY <= cp->minY || mnY >= cp->maxY) return;
            float mnX = nxMinF(nxMinF(cmd->a, cmd->c), cmd->e) - 2.0f;
            float mxX = nxMaxF(nxMaxF(cmd->a, cmd->c), cmd->e) + 2.0f;
            if (mxX <= cp->minX || mnX >= cp->maxX) return;
            bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
        }
    }
    DpPut glyphPut;
    if (op == NX_OP_GLYPHS) {
        bindPut = nxGlyphPut(r, d, args, cp, cmd, pc->fixedCam, &glyphPut, &bindCid);
        if (bindPut == nullptr) {
#ifndef CTRPORT_M0B_T1
            if (args->stats != nullptr) args->stats->glyphLost++;
#endif
            return;
        }
    }
    if (pc->cnt && op == NX_OP_SPRITE && !pc->fastOk) args->stats->fallState++;
    nxFastEnd(r, fx);
    if (!nxBindCamStatePut(r, d, inner, fx, pc, cp, bindPut, bindCid)) return;
    uint64_t ts = prof ? svcGetSystemTick() : 0;
    if (prof && op < 20u) prof->cSlowOp[op]++;
    Renderer* rb = &r->base;
    const float* aux = args->aux;
    const char* text = args->text;
    uint8_t prevCov = d->cover;
    bool covSet = false;
    if (__builtin_expect(pc->isGroup && prevCov == 0u, 0)) {
        d->texWas = r->texOnlyDraws;
        d->cover = (uint8_t) DP_ON_COVERAGE;
        r->texOnlyDraws = r->citroCleanValid = false;
        covSet = true;
    }
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    // A bone piece's rectangle: bonepulse's entry, admitted under, sees no owner here and adds nothing, so the replay
    // moves it from its owner's place on this target, then draws it as the plain rectangle it is.
    NxCmd snapped;
    if (__builtin_expect(op == NX_OP_RECT_SNAP, 0)) {
        float dx, dy;
        nxBoneSnapAt(r, aux[cmd->u0], aux[cmd->u0 + 1], cmd->u1, &dx, &dy);
        snapped = *cmd;
        snapped.op = op = NX_OP_RECT;
        snapped.a += dx; snapped.c += dx;
        snapped.b += dy; snapped.d += dy;
        cmd = &snapped;
    }
    if (__builtin_expect(op == NX_OP_TILE_RUN, 0)) {
        const float* rec = &aux[cmd->u0];
        uint32_t tn = cmd->u1;
        for (uint32_t ti = 0u; ti < tn; ti++, rec += 4u) {
            uint32_t p0 = nxFloatBits(rec[0]), p1 = nxFloatBits(rec[1]);
            inner->drawSpritePart(rb, cmd->tpag, (float) (p0 & 0xFFFFu), (float) (p0 >> 16),
                                  (float) (p1 & 0xFFFFu), (float) (p1 >> 16),
                                  rec[2], rec[3] + gy, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, cmd->color, cmd->h);
        }
    } else switch (op) {
        case NX_OP_SPRITE:
            if (cmd->flags & NX_SPRITE_TERMINAL) {
                omegaDrawSprite(rb, inner, cmd, cmd->b + gy);
                break;
            }
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
            if (cmd->flags & NX_VINE_CRISP) {
                nxReplayVineTop(rb, inner, cmd, gy);
                break;
            }
            // The replay table has the admitted terminal, with smalltext peeled off. Restore its atlas intercept
            // explicitly for this command; only a declined view goes on to the terminal.
            if (cmd->flags == NX_SPRITE_ART &&
                Smalltext_artDraw(rb, cmd->tpag, cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, cmd->f, cmd->g, cmd->color, cmd->h))
                break;
#endif
            inner->drawSprite(rb, cmd->tpag, cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, cmd->f, cmd->g, cmd->color, cmd->h);
            break;
        case NX_OP_SPRITE_SNAP: { // (bonepulse's entry, admitted under, sees no owner here and adds nothing)
            const float* pa = &aux[cmd->u0];
            float dx, dy;
            nxBoneSnapAt(r, pa[0], pa[1], (uint32_t) cmd->flags >> 1, &dx, &dy);
            inner->drawSprite(rb, cmd->tpag, cmd->a + dx, cmd->b + gy + dy, cmd->c, cmd->d, cmd->e, pa[2], pa[3], cmd->color, cmd->h);
            break;
        }
        case NX_OP_PART_SNAP: { // (R18: bonepulse's drawSpritePart entry, admitted under, sees no owner here and adds nothing)
            const float* pa = &aux[cmd->u0];
            float dx, dy;
            nxBoneSnapAt(r, pa[6], pa[7], (uint32_t) cmd->flags >> 1, &dx, &dy);
            inner->drawSpritePart(rb, cmd->tpag, pa[0], pa[1], pa[2], pa[3], cmd->a + dx, cmd->b + gy + dy,
                                  cmd->c, cmd->d, cmd->e, pa[4], pa[5], cmd->color, cmd->h);
            break;
        }
        case NX_OP_SPRITE_PART: {
            const float* pa = &aux[cmd->u0];
            inner->drawSpritePart(rb, cmd->tpag, pa[0], pa[1], pa[2], pa[3], cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, pa[4], pa[5], cmd->color, cmd->h);
            break;
        }
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
        case NX_OP_NATIVE_REPEAT:
            nxReplayNativeRepeat(rb, args->term.nativeRepeat, cmd);
            break;
        case NX_OP_VINE_EXT:
            nxReplayVineSlow(rb, inner, cmd);
            break;
#endif
        case NX_OP_SPRITE_PARTC: {
            const float* pa = &aux[cmd->u0];
            inner->drawSpritePartColor(rb, cmd->tpag, pa[0], pa[1], pa[2], pa[3], cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, pa[4], pa[5],
                                       nxFloatBits(pa[6]), nxFloatBits(pa[7]), nxFloatBits(pa[8]), nxFloatBits(pa[9]), cmd->h);
            break;
        }
        case NX_OP_SPRITE_POS: {
            const float* pa = &aux[cmd->u0];
            inner->drawSpritePos(rb, cmd->tpag, pa[0], pa[1] + gy, pa[2], pa[3] + gy, pa[4], pa[5] + gy, pa[6], pa[7] + gy, cmd->h);
            break;
        }
        case NX_OP_RECT: {
#ifndef ENABLE_WAD17
            // Replay has no current instance. Use the Draw's thinart answer only for this outline, then restore it.
            const int8_t was = thinartReplay;
            if (cmd->flags != 0) thinartReplay = (cmd->flags & NX_RECT_KEEPS) != 0 ? 1 : -1;
            inner->drawRectangle(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy, cmd->color, cmd->h, cmd->flags != 0);
            thinartReplay = was;
#else
            inner->drawRectangle(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy, cmd->color, cmd->h, cmd->flags != 0);
#endif
            break;
        }
        case NX_OP_RECT_COLOR: {
            const float* pa = &aux[cmd->u0];
            inner->drawRectangleColor(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy,
                                      nxFloatBits(pa[0]), nxFloatBits(pa[1]), nxFloatBits(pa[2]), nxFloatBits(pa[3]), cmd->h, cmd->flags != 0);
            break;
        }
        case NX_OP_LINE:
        case NX_OP_LINE_COLOR: {
            // The camera already tested this line. While dpShift carries its move, visibleWorldRect still
            // describes the unmoved game view. Give just this terminal call its no-cull answer.
            bool placed = !pc->fixedCam && pc->wantSt->plainWorld && d->moved &&
                          dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u);
            bool valid = r->visible.valid, result = r->visible.result;
            if (placed) {
                r->visible.valid = true;
                r->visible.result = false;
            }
            if (op == NX_OP_LINE)
                inner->drawLine(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy, cmd->e, cmd->color, cmd->h);
            else
                inner->drawLineColor(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy, cmd->e, cmd->color, (uint32_t) cmd->tpag, cmd->h);
            if (placed) {
                r->visible.valid = valid;
                r->visible.result = result;
            }
            break;
        }
        case NX_OP_TRIANGLE: {
            const float* pa = &aux[cmd->u1];
            inner->drawTriangle(rb, cmd->a, cmd->b + gy, cmd->c, cmd->d + gy, cmd->e, cmd->f + gy,
                                nxFloatBits(pa[0]), nxFloatBits(pa[1]), nxFloatBits(pa[2]), cmd->h, cmd->flags != 0);
            break;
        }
        case NX_OP_TEXT: {
            const float* pa = &aux[cmd->u1];
            rb->drawFont = nxBitsI32(pa[0]);
            rb->drawHalign = nxBitsI32(pa[1]);
            rb->drawValign = nxBitsI32(pa[2]);
            rb->drawColor = cmd->color;
            rb->drawAlpha = pa[3];
            inner->drawText(rb, &text[cmd->tpag], cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, cmd->f);
            break;
        }
        case NX_OP_TEXT_COLOR: {
            const float* pa = &aux[cmd->u1];
            rb->drawFont = nxBitsI32(pa[0]);
            rb->drawHalign = nxBitsI32(pa[1]);
            rb->drawValign = nxBitsI32(pa[2]);
            int32_t c1 = nxBitsI32(pa[3]), c2 = nxBitsI32(pa[4]), c3 = nxBitsI32(pa[5]), c4 = nxBitsI32(pa[6]);
            if (cmd->flags != 0) inner->drawTextUI(rb, &text[cmd->tpag], cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, c1, c2, c3, c4, cmd->h, cmd->f);
            else inner->drawTextColor(rb, &text[cmd->tpag], cmd->a, cmd->b + gy, cmd->c, cmd->d, cmd->e, c1, c2, c3, c4, cmd->h, cmd->f);
            break;
        }
        case NX_OP_GLYPHS: { // (Smalltext's finished emitter calls, its layout done once at the Draw: nhGlyphText)
            const float* g = &aux[cmd->u0];
            for (uint32_t gi = 0; gi < cmd->u1; gi++, g += NX_GLYPH_FLOATS) {
                C3D_Tex* tex;
                memcpy(&tex, &g[8], sizeof tex);
                smalltextGlyph(r, tex, g[4], g[5], g[6], g[7], g[0], g[1], nxFloatBits(g[2]), g[3]);
            }
            break;
        }
        case NX_OP_PLAIN_BATCH: {
            const float* xy = &aux[cmd->u0];
            uint32_t n = cmd->u1;
            for (uint32_t bi = 0; bi < n; bi++) {
                inner->drawSprite(rb, cmd->tpag, xy[2 * bi], xy[2 * bi + 1] + gy, cmd->a, cmd->b, cmd->c, cmd->d, cmd->e, cmd->color, cmd->h);
            }
            break;
        }
        case NX_OP_STRIPS: {
            const float* sp = &aux[cmd->u0];
            uint32_t sn = cmd->u1;
            for (uint32_t si = 0; si < sn; si++) {
                const float* q = &sp[si * 8u];
                float y0 = q[5], y1 = q[5] + q[3] * q[7];
                float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
                if (mxY <= pc->cMinY || mnY >= pc->cMaxY) continue;
                inner->drawSpritePart(rb, cmd->tpag, q[0], q[1], q[2], q[3], q[4], q[5] + gy, q[6], q[7], 0.0f, 0.0f, 0.0f, cmd->color, cmd->h);
            }
            break;
        }
        case NX_OP_TRIFAN:
            if (inner->drawTriangleFan == nullptr) break;
            if (__builtin_expect(gy != 0.0f, 0)) nhReplayTrifanShifted(rb, inner, cmd, aux, gy);
            else inner->drawTriangleFan(rb, cmd->a, cmd->b, &aux[cmd->u0], &aux[cmd->u0 + cmd->u1],
                                        (int32_t) cmd->u1, cmd->color, (uint32_t) cmd->tpag, cmd->h);
            break;
        default: break;
    }
    pc->tpagGen = nhNextTpagGen(args->tpagFast);
    if ((pc->asrMask & NH_R8_PICA_BIND) != 0u) {
        pc->fontDirty = true;
    } else {
        nhResetFontCache(pc);
        pc->fontDirty = false;
    }
    if (__builtin_expect(covSet, 0)) {
        flushBatch(r);
        d->cover = 0u;
        r->texOnlyDraws = d->texWas;
        if (d->coverKnown && r->citroBlendAt != 0 && d->coverHw != CITRO_WORD(r->citroBlendAt)) CITRO_FLAGS |= 1u << 4;
        d->coverKnown = false;
    }
    if (prof) {
        uint64_t dt = svcGetSystemTick() - ts;
        if (op == NX_OP_SPRITE || op == NX_OP_SPRITE_PART || op == NX_OP_TILE_RUN || op == NX_OP_SPRITE_SNAP || op == NX_OP_PART_SNAP ||
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
            op == NX_OP_NATIVE_REPEAT || op == NX_OP_VINE_EXT ||
#endif
            op == NX_OP_PLAIN_BATCH || op == NX_OP_STRIPS) prof->tSlowSpr += dt;
        else if (op == NX_OP_TEXT || op == NX_OP_TEXT_COLOR || op == NX_OP_GLYPHS) prof->tSlowText += dt;
        else prof->tSlowOther += dt;
    }
}

static NX_COLD uint32_t nxCollectCams(const NxReplayArgs* args, uint32_t panel, uint8_t cmask,
                                     const NxCamPrep* baseCams, uint32_t baseCount,
                                     const NxCamPrep* extraPreps, const NxCmd* cmd,
                                     int32_t* camIds, const NxCamPrep** camPtrs) {
    uint32_t nCams = 0;
    if ((cmd->mask & 0x80u) == 0) {
        for (uint32_t m = cmask; m != 0; m &= m - 1u) {
            uint32_t ci = (uint32_t) __builtin_ctz(m);
            if (ci < baseCount && (baseCams[ci].ok || nxGlyphCorner(cmd, ci))) {
                camIds[nCams] = (int32_t) ci;
                camPtrs[nCams] = &baseCams[ci];
                nCams++;
            }
        }
    } else {
        const NxCustomSet* cs = &args->customSets[cmd->customIdx];
        for (uint32_t k = 0; k < cs->count; k++) {
            const NxCamPrep* ep = &extraPreps[cs->first + k];
            if (ep->panel == panel && (ep->ok || nxGlyphCorner(cmd, 0u))) {
                camIds[nCams] = 0x100 + (int32_t) (cs->first + k);
                camPtrs[nCams] = ep;
                nCams++;
            }
        }
    }
    return nCams;
}

// nativeCornerColor (ctr_renderer.c) premultiplied (straight false), the same float arithmetic: its own definition
// is only reachable from the code layout's assembler copy, not by C name from here.
NX_INL CtrColor nxCornerColor(const CtrColor* c, float fx, float fy, float w) {
    float k[4];
    k[0] = (1.0f - fx) * (1.0f - fy);
    k[1] = fx * (1.0f - fy);
    k[2] = fx * fy;
    k[3] = (1.0f - fx) * fy;
    float rr = 0.0f, gg = 0.0f, bb = 0.0f, aa = 0.0f;
    for (int32_t i = 0; 4 > i; i++) {
        float a = (float) c[i].a * k[i];
        float m = a / 255.0f;
        rr += (float) c[i].r * m;
        gg += (float) c[i].g * m;
        bb += (float) c[i].b * m;
        aa += a;
    }
    return (CtrColor) { (uint8_t) (rr * w + 0.5f), (uint8_t) (gg * w + 0.5f), (uint8_t) (bb * w + 0.5f), (uint8_t) (aa * w + 0.5f) };
}

// smartEmitAveraged's quads for a fine sprite on the quad px/py, onto the fast batch (finesmart): its spans
// (ctr_smart_region_axes.inc, the stock arithmetic on the bound camera's view: each pixel samples where its block's
// texels meet, without nativeOffset's half pixel, an odd edge's pixel at its texel's centre at half weight), colours
// (nxCornerColor, premultiplied: fog goes to the stock path) and quads on the item's tile (smartAxisTile, the direct
// path's sides), linear under the premultiplied blend smartLinearBegin sets. The same quads on the same texture with
// the same filter and blend: the GPU draws what the stock path draws, whatever its filter weights. False, having
// emitted nothing, where the stock path does something else; *why says what.
static NX_COLD bool nxFineAveraged(CtrRenderer* r, NxFast* fx, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                                   const float* px, const float* py, CtrColor col, uint8_t* why) {
    *why = NX_FINE_SHAPE;
#include "ctr_smart_region_axes.inc"
    // smartTileBegin's tile, without its load (which could drop a tile the open batch draws from): a tile not loaded
    // yet goes to the slow op, which loads it.
    *why = NX_FINE_TILES;
    if (page->tiles == nullptr || recordingSurface(r) != nullptr || r->smart.copy != nullptr) return false;
    SmartTile tile;
    tile.tileW = (float) page->tileW;
    tile.tileH = (float) page->tileH;
    tile.whole = page->tilesX == 1 && page->tilesY == 1;
    tile.tx = tile.ty = 0;
    if (!tile.whole) {
        float minX = nxMinF(tx0, tx1), maxX = nxMaxF(tx0, tx1), minY = nxMinF(ty0, ty1), maxY = nxMaxF(ty0, ty1);
        tile.tx = (int32_t) (minX / tile.tileW);
        tile.ty = (int32_t) (minY / tile.tileH);
        if (tile.tx != (int32_t) ((maxX - 0.001f) / tile.tileW) || tile.ty != (int32_t) ((maxY - 0.001f) / tile.tileH) || 0 > tile.tx ||
            0 > tile.ty || tile.tx >= page->tilesX || tile.ty >= page->tilesY)
            return false;
    }
    tile.tile = &page->tiles[tile.ty * page->tilesX + tile.tx];
    if (!tile.tile->valid) return false;
    uint32_t frame = r->textures.frame;
    page->lastUsedFrame = frame;
    nxTouchTile(r, tile.tile, frame);
    tile.tex = CtrTextures_drawTex(tile.tile);
    for (int32_t i = 0; nx > i; i++) smartAxisTile(&xa[i], tile.whole, tile.tileW, tile.tx);
    for (int32_t j = 0; ny > j; j++) smartAxisTile(&ya[j], tile.whole, tile.tileH, tile.ty);
    CtrColor cs[4];
    cs[0] = cs[1] = cs[2] = cs[3] = col;
    uint32_t quads = 0;
    for (int32_t j = 0; ny > j; j++) {
        const SmartAxis* ay = &ya[j];
        if (!ay->on) continue;
        float qy0 = tile.whole ? ay->q0 : ay->q0 + (ay->q1 - ay->q0) * ay->s[0];
        float qy1 = tile.whole ? ay->q1 : ay->q0 + (ay->q1 - ay->q0) * ay->s[1];
        for (int32_t i = 0; nx > i; i++) {
            const SmartAxis* ax = &xa[i];
            if (!ax->on) continue;
            float qx0 = tile.whole ? ax->q0 : ax->q0 + (ax->q1 - ax->q0) * ax->s[0];
            float qx1 = tile.whole ? ax->q1 : ax->q0 + (ax->q1 - ax->q0) * ax->s[1];
            CtrColor c = nxCornerColor(cs, ax->f, ay->f, ax->weight * ay->weight);
            // nxFineSprite's room check holds the open batch room for every quad after the first.
            CtrVertex* v = nxFastAllocQuad(r, fx, tile.tex, 1u, 1u);
            if (__builtin_expect(v == nullptr, 0)) {
                *why = NX_FINE_ROOM; // the first quad: nothing drawn, the slow op draws it
                return false;
            }
            nxWriteRect(v, qx0, qy0, qx1, qy1, ax->uv[0], ay->uv[0], ax->uv[1], ay->uv[1], c);
            quads++;
        }
    }
    if (fx->countStats) fx->stats->fastTiles += quads;
    return true;
}

// emitPageRegionVisible's Smart fallback for a fine draw smartEmitAveraged doesn't average (turned, not one texel a
// surface pixel, another view): thinruleAveraged's whole-rows table first (an upright draw whose source corner has
// its bit goes to the stock path, which looks it up), else the quad as asked, half a surface pixel up and left on the
// grid (smartShiftQuad), premultiplied ((c * a + 127) / 255, as nxPremult rounds), linear, from its one tile.
static NX_COLD bool nxFineTurned(CtrRenderer* r, NxFast* fx, const NxTpagFast* tf, float sx0, float sy0, const float* px,
                                 const float* py, CtrColor col) {
    if (px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3]) {
        const uint32_t* bits = Thinrule_table.bits;
        uint32_t bit = thinruleHash((uint32_t) (int32_t) sx0, (uint32_t) (int32_t) sy0);
        if (bits != nullptr && (bits[bit >> 5] >> (bit & 31) & 1u) != 0) return false;
    }
    if (tf->mode != 1u || r->smart.copy != nullptr || recordingSurface(r) != nullptr) return false;
    float gx[4], gy[4];
    if (0 <= r->boundSurface && gridActive(r)) {
        smartShiftQuad(r, px, py, gx, gy);
        px = gx;
        py = gy;
    }
    CtrVertex* v = nxFastAllocQuad(r, fx, (C3D_Tex*) tf->tex, 1u, 1u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    nxWriteQuad(v, px, py, tf->u0, tf->v0, tf->u1, tf->v1, nxPremult(col));
    if (fx->countStats) fx->stats->fastTiles++;
    return true;
}

// A fine clean sprite (nxCheckSmartFineFast 2) on the quad px/py as ctrDrawSprite draws it under Smart smoothing:
// smartSpriteFine's checks the fast classification doesn't make (smartPerDrawState on the replayed state, the ink
// box, the pen SOUL's record; fog makes smartLinearBegin keep straight colours, so the stock path takes it), the
// camera bound as the slow op binds it, the grid move emitPageRegionVisible makes while smart.emitting, then
// nxFineAveraged, or nxFineTurned where the stock path doesn't average. 0 when drawn (or nothing to draw), else the
// NX_FINE_* reason the slow op draws it.
// Room first, as the stock path makes it (asgBegin's asgRoom) before a fine sprite's first quad: vertices for its
// most quads (3 x 3 spans, after up to 3 of padding) and asgRoom's command words. Without it the batch's allocator
// could make vertex or command room in the middle of the sprite, failing a later quad after earlier ones were drawn
// (or splitting the frame, which puts the game's blend back under premultiplied quads). A sprite without that room
// goes to the slow op, whose asgRoom makes it the stock way; with it, every quad after the first joins the open batch.
#define NX_FINE_ROOM_VERTICES (3u + 4u * 9u)
NX_INL bool nhFineHasRoom(const CtrRenderer* r, uint32_t vertices) {
    return r->inFrame && gpuCmdBuf != nullptr && r->vertexCount + vertices <= r->vertexLimit &&
           gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS <= gpuCmdBufSize;
}
static NX_COLD uint8_t nxFineSprite(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                    const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti, const NxTpagFast* tf,
                                    const float* px, const float* py, CtrColor col) {
    if (pc->isGroup) return NX_FINE_GROUP;
    const NxGpuState* ws = pc->wantSt;
    if (!ws->blendEnable || ws->blendFactors.src != bm_src_alpha || ws->blendFactors.dst != bm_inv_src_alpha || ws->fogEnable ||
        r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.straight)
        return NX_FINE_OTHER;
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    const uint8_t* ink = r->smart.itemInk != nullptr ? r->smart.itemInk[ti] : nullptr;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (nxPenArmed || ink == nullptr || nxMaxF((float) ink[0], 0.0f) >= nxMinF((float) ink[2], sw) ||
        nxMaxF((float) ink[1], 0.0f) >= nxMinF((float) ink[3], sh))
        return NX_FINE_OTHER;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return 0;
    if (0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) return NX_FINE_OTHER;
    if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + NX_FINE_ROOM_VERTICES > r->vertexLimit ||
        gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize)
        return NX_FINE_ROOM;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
    float gx[4], gy[4];
    r->smart.emitting = true;
    if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) {
        px = gx;
        py = gy;
    }
    r->smart.emitting = false;
    uint8_t why;
    if (nxFineAveraged(r, fx, (CtrPage*) tf->pg, sx0, sy0, sx1, sy1, px, py, col, &why)) return 0;
    if (why == NX_FINE_SHAPE && nxFineTurned(r, fx, tf, sx0, sy0, px, py, col)) return 0;
    return why;
}

// Look up the live slot, without protecting it from eviction until the fast path actually emits a draw. Stock makes
// copies; a miss, including a stale hint after slot reuse or renderer restart, leaves creation to stock.
static NX_COLD struct SmartCopy* nhFindSmartCopy(CtrRenderer* r, int32_t ti) {
    int32_t n = r->smart.copyCount;
    if (n <= 0 || ti < 0) return nullptr;
    uint32_t h = (uint32_t) ti & (NX_TPAG_SLOTS - 1u);
    uint32_t hint = nhFineCopySlot[h];
    if (__builtin_expect(hint < (uint32_t) n && r->smart.copies[hint].tpag == ti, 1)) return &r->smart.copies[hint];
    for (int32_t i = 0; i < n; i++) {
        if (r->smart.copies[i].tpag == ti) return &r->smart.copies[i];
    }
    return nullptr;
}

// smartEmitAveraged's quads for a fine sprite drawn from its copy (r->smart.copy set: every span through
// smartCopyQuad, the copy's own texels at their place in the copy, whatever its tile flags), onto the fast batch: the
// spans and colours of nxFineAveraged (ctr_smart_region_axes.inc, nxCornerColor premultiplied), linear and
// premultiplied. False, having emitted nothing, where the stock path does something else; *why says what.
static NX_COLD bool nhFineBlackenAveraged(CtrRenderer* r, NxFast* fx, const struct SmartCopy* copy,
                                          float sx0, float sy0, float sx1, float sy1,
                                          const float* px, const float* py, CtrColor col, uint8_t* why) {
    *why = NX_FINE_SHAPE;
#include "ctr_smart_region_axes.inc"
    CtrColor cs[4];
    cs[0] = cs[1] = cs[2] = cs[3] = col;
    float tw = (float) copy->tex.width, th = (float) copy->tex.height;
    float cx0 = (float) copy->x, cy0 = (float) copy->y;
    uint32_t quads = 0;
    for (int32_t j = 0; ny > j; j++) {
        const SmartAxis* ay = &ya[j];
        float v0 = (ay->t0 - cy0) / th, v1 = (ay->t1 - cy0) / th;
        for (int32_t i = 0; nx > i; i++) {
            const SmartAxis* ax = &xa[i];
            CtrColor c = nxCornerColor(cs, ax->f, ay->f, ax->weight * ay->weight);
            // nhFineBlackenSprite's room check holds the open batch room for every quad after the first.
            CtrVertex* v = nxFastAllocQuad(r, fx, (C3D_Tex*) &copy->tex, 1u, 1u);
            if (__builtin_expect(v == nullptr, 0)) {
                *why = NX_FINE_ROOM; // the first quad: nothing drawn, the slow op draws it
                return false;
            }
            nxWriteRect(v, ax->q0, ay->q0, ax->q1, ay->q1, (ax->t0 - cx0) / tw, v0, (ax->t1 - cx0) / tw, v1, c);
            quads++;
        }
    }
    if (fx->countStats) fx->stats->fastTiles += quads;
    return true;
}

// thinruleSharp for a fine sprite drawn from one texture (thinruleAveraged's whole rows, before the blur): from its
// copy (thinruleEmit's smartCopyQuad), or (NH_R3_FINE_HOT) from the page tile holding its whole source (emitPageTiles'
// one tile). thinruleSharp's tests in its order on the values it reads (the item's page by its index, which is the
// page the stock draw passes), its pinned pixels (thinruleAxis), then its quads sharp and nearest from tex, whose
// texel (0, 0) is source (cx0, cy0) and whose size is tw x th, premultiplied ((c * a + 127) / 255, as nxPremult
// rounds). A draw of one colour, so thinruleSharp's split always applies to a listed row. 0 where thinruleSharp doesn't
// take the draw (the blur follows), 1 drawn, -1 no room for all its quads in the open batch (nothing drawn: the slow op
// draws it).
static NX_COLD int nhFineThinruleTex(CtrRenderer* r, NxFast* fx, C3D_Tex* tex, float cx0, float cy0, float tw, float th,
                                     uint32_t pageId, float sx0, float sy0, float sx1, float sy1, const float* px,
                                     const float* py, CtrColor col) {
    const uint32_t* bits = Thinrule_table.bits;
    if (bits == nullptr) return 0;
    uint32_t bit = thinruleHash((uint32_t) (int32_t) sx0, (uint32_t) (int32_t) sy0);
    if ((bits[bit >> 5] >> (bit & 31) & 1u) == 0) return 0;
    if (Thinrule_table.count == 0 || 0 > r->boundSurface || r->base.runner == nullptr) return 0;
    const CtrSurface* app = &r->surfaces[r->boundSurface];
    if (app->shift != 1 || !(app->nativeScale || r->boundSurface == r->base.runner->applicationSurfaceId)) return 0;
    if (pageId >= r->textures.pageCount) return 0;
    const C3D_Mtx* m = CTR_SMART_VIEW(r);
    if (!r->gameProjection || m->r[0].y != 0.0f || m->r[1].x != 0.0f || m->r[3].x != 0.0f || m->r[3].y != 0.0f || m->r[3].w != 1.0f)
        return 0;
    if (px[0] != px[3] || px[1] != px[2] || py[0] != py[1] || py[2] != py[3]) return 0;
    float fw = sx1 - sx0, fh = sy1 - sy0;
    if (!(sx0 >= 0.0f && sy0 >= 0.0f && 4096.0f > sx0 && 4096.0f > sy0 && fw >= 1.0f && fh >= 1.0f && 256.0f > fw && 256.0f > fh))
        return 0;
    int32_t x0 = (int32_t) sx0, y0 = (int32_t) sy0, w = (int32_t) fw, h = (int32_t) fh;
    if ((float) x0 != sx0 || (float) y0 != sy0 || (float) w != fw || (float) h != fh) return 0;
    float kx = m->r[0].x * 0.5f * (float) r->viewport.w, ky = -m->r[1].y * 0.5f * (float) r->viewport.h;
    if (kx == 0.0f || ky == 0.0f) return 0;
    float sideX = fabsf(kx * (px[1] - px[0])) * 0.5f / fw, sideY = fabsf(ky * (py[2] - py[0])) * 0.5f / fh;
    if (!(sideX >= THINRULE_MIN_SIDE && sideY >= THINRULE_MIN_SIDE && 0.99f > nxMinF(sideX, sideY) &&
          THINRULE_MAX_SIDE >= nxMaxF(sideX, sideY)))
        return 0;
    if (pageId > 255) return 0;
    const ThinruleEntry* e = thinruleFind(pageId << 24 | (uint32_t) y0 << 12 | (uint32_t) x0);
    if (e == nullptr || e->w != w || e->h != h) return 0;
    float ox = (m->r[0].w + 1.0f) * 0.5f * (float) r->viewport.w + (float) r->viewport.x;
    float oy = (1.0f - m->r[1].w) * 0.5f * (float) r->viewport.h + (float) r->viewport.y;
    CtrColor prem = nxPremult(col);
    ThinruleAxis ax, ay;
    int32_t forced = 0;
    if (e->off != THINRULE_NONE) {
        const uint8_t* b = Thinrule_table.bytes + e->off;
        forced = thinruleAxis(b + 2 + b[0], b[1], px[0], px[1], kx, ox, sx0, w, &ax);
        forced += thinruleAxis(b + 2, b[0], py[0], py[2], ky, oy, sy0, h, &ay);
    }
    if (forced == 0) {
        CtrVertex* v = nxFastAllocQuad(r, fx, tex, 0u, 1u);
        if (__builtin_expect(v == nullptr, 0)) return -1;
        nxWriteQuad(v, px, py, (sx0 - cx0) / tw, (sy0 - cy0) / th, (sx1 - cx0) / tw, (sy1 - cy0) / th, prem);
        if (fx->countStats) fx->stats->fastTiles++;
        return 1;
    }
    // Room for every quad (after up to 3 of padding) before the first: the open batch then takes each one.
    uint32_t nq = (uint32_t) ax.n * (uint32_t) ay.n;
    if (r->vertexCount + 4u * nq + 3u > r->vertexLimit) return -1;
    for (int32_t j = 0; ay.n > j; j++) {
        float v0 = (ay.t0[j] - cy0) / th, v1 = (ay.t1[j] - cy0) / th;
        for (int32_t i = 0; ax.n > i; i++) {
            CtrVertex* v = nxFastAllocQuad(r, fx, tex, 0u, 1u);
            if (__builtin_expect(v == nullptr, 0)) return -1; // the first quad only (the room above)
            nxWriteRect(v, ax.q0[i], ay.q0[j], ax.q1[i], ay.q1[j], (ax.t0[i] - cx0) / tw, v0, (ax.t1[i] - cx0) / tw, v1, prem);
        }
    }
    if (fx->countStats) fx->stats->fastTiles += nq;
    return 1;
}

static NX_COLD int nhFineBlackenThinrule(CtrRenderer* r, NxFast* fx, const struct SmartCopy* copy, uint32_t pageId,
                                         float sx0, float sy0, float sx1, float sy1, const float* px, const float* py,
                                         CtrColor col) {
    return nhFineThinruleTex(r, fx, (C3D_Tex*) &copy->tex, (float) copy->x, (float) copy->y, (float) copy->tex.width,
                             (float) copy->tex.height, pageId, sx0, sy0, sx1, sy1, px, py, col);
}

// emitPageRegionVisible's Smart fallback for a fine sprite drawn from its copy that it neither averages nor draws
// sharp (turned, not one texel a surface pixel, unlisted): the quad as asked, half a surface pixel up and left on the
// grid (smartShiftQuad), premultiplied, linear, from the copy (smartCopyQuad). False, nothing drawn, without room.
static NX_COLD bool nhFineBlackenTurned(CtrRenderer* r, NxFast* fx, const struct SmartCopy* copy,
                                        float sx0, float sy0, float sx1, float sy1,
                                        const float* px, const float* py, CtrColor col) {
    float gx[4], gy[4];
    if (0 <= r->boundSurface && gridActive(r)) {
        smartShiftQuad(r, px, py, gx, gy);
        px = gx;
        py = gy;
    }
    float tw = (float) copy->tex.width, th = (float) copy->tex.height;
    float cx0 = (float) copy->x, cy0 = (float) copy->y;
    CtrVertex* v = nxFastAllocQuad(r, fx, (C3D_Tex*) &copy->tex, 1u, 1u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    nxWriteQuad(v, px, py, (sx0 - cx0) / tw, (sy0 - cy0) / th, (sx1 - cx0) / tw, (sy1 - cy0) / th, nxPremult(col));
    if (fx->countStats) fx->stats->fastTiles++;
    return true;
}

// A fine sprite of an ITEM_BLACKEN item (nxCheckSmartFineFast 3: fine, and clean once its transparent texels are black)
// on the quad px/py, as ctrDrawSprite draws it under Smart smoothing from the item's copy (smartSpriteFine's
// smartCleanCopy, then emitPageRegionVisible with smart.copy set), onto the fast batch from the copy stock made and
// keeps resident (NH_ASR_FINE_BLACKEN). nxFineSprite's checks in its order
// (group fade, blend, the pen SOUL's record, the ink box), then the copy, looked up before anything is bound: an item
// stock has no copy of (its first draw, or its copy's slot given to another item) goes to the slow op with nothing
// done (NX_FINE_COPY), whose smartCleanCopy makes it, and its later draws find it. Then the camera bound as the slow op
// binds it; the application surface at native scale only, not recorded or kept in a pattern; smartSpriteFine's texel
// side on the quad as asked (a draw stock calls coarse goes to stock); room, as nxFineSprite; the grid move; then the
// stock emitter's order: averaged (nhFineBlackenAveraged), else thinruleSharp's whole rows (nhFineBlackenThinrule),
// else the shifted linear quad (nhFineBlackenTurned). 0 when emitted, -1 when the camera has no placement, or the
// positive NX_FINE_* reason the slow op draws it.
static NX_COLD int nhFineBlackenSprite(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                       const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti,
                                       const float* px, const float* py, CtrColor col) {
    if (pc->isGroup) return NX_FINE_GROUP;
    const NxGpuState* ws = pc->wantSt;
    // At zero quantized alpha, leave the terminal's early-out and cache behavior to the terminal.
    if (col.a == 0 || !ws->blendEnable || ws->blendFactors.src != bm_src_alpha || ws->blendFactors.dst != bm_inv_src_alpha ||
        ws->fogEnable || r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.straight)
        return NX_FINE_OTHER;
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    const uint8_t* ink = r->smart.itemInk != nullptr ? r->smart.itemInk[ti] : nullptr;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (nxPenArmed || ink == nullptr || nxMaxF((float) ink[0], 0.0f) >= nxMinF((float) ink[2], sw) ||
        nxMaxF((float) ink[1], 0.0f) >= nxMinF((float) ink[3], sh))
        return NX_FINE_OTHER;
    struct SmartCopy* copy = nhFindSmartCopy(r, ti);
    if (copy == nullptr) return NX_FINE_COPY;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return -1;
    if (0 > r->boundSurface || r->base.runner == nullptr || r->boundSurface != r->base.runner->applicationSurfaceId ||
        r->surfaces[r->boundSurface].shift == 0 || recordingSurface(r) != nullptr || r->smart.copy != nullptr ||
        r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version)
        return NX_FINE_OTHER;
    if (smartTexelSide(r, (px[1] - px[0]) / sw, (py[1] - py[0]) / sw, (px[3] - px[0]) / sh, (py[3] - py[0]) / sh) >= SMART_FINE_SIDE)
        return NX_FINE_OTHER;
    if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + NX_FINE_ROOM_VERTICES > r->vertexLimit ||
        gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize)
        return NX_FINE_ROOM;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
    float gx[4], gy[4];
    r->smart.emitting = true;
    if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) {
        px = gx;
        py = gy;
    }
    r->smart.emitting = false;
    // R9 keeps the actual grid move (including snapItem and the PC phase). A turned quad cannot average or take
    // thinrule rows. For even native spans both fringes have exact half weights; leave asymmetric spans to stock.
    uint32_t cw = copy->tex.width, ch = copy->tex.height;
    bool fast = (pc->asrMask & NH_R9_FINE_BLK_MULTI) != 0u && cw && ch && !(cw & (cw - 1u)) && !(ch & (ch - 1u));
    uint8_t why = 0u;
    if (fast && (px[0] != px[3] || px[1] != px[2] || py[0] != py[1] || py[2] != py[3])) {
        if (!nhFineBlackenTurned(r, fx, copy, sx0, sy0, sx1, sy1, px, py, col)) return NX_FINE_ROOM;
    } else {
        if (fast && pc->smOk && pc->smNative && pc->smPow2X && pc->smPow2Y &&
            ((tp->sourceWidth | tp->sourceHeight) & 1) == 0) {
            // No TPAG binding: this is the live copy's texture, origin and size, never its page tile's.
            float invTw = nhU32ToF((127u - (uint32_t) __builtin_ctz(cw)) << 23);
            float invTh = nhU32ToF((127u - (uint32_t) __builtin_ctz(ch)) << 23);
            why = nhFineEmitSingleTileHot(r, fx, pc, &copy->tex, nullptr, (float) copy->x, (float) copy->y,
                                          invTw, invTh, sx0, sy0, sx1, sy1,
                                          px[0], py[0], px[1], py[2], col, false, nullptr);
        } else {
            fast = false;
            if (nhFineBlackenAveraged(r, fx, copy, sx0, sy0, sx1, sy1, px, py, col, &why)) why = 0u;
        }
        if (why != 0u) {
            if (why != NX_FINE_SHAPE) return why;
            fast = false;
            int sharp = nhFineBlackenThinrule(r, fx, copy, (uint32_t) tp->texturePageId, sx0, sy0, sx1, sy1, px, py, col);
            if (sharp < 0 || (sharp == 0 && !nhFineBlackenTurned(r, fx, copy, sx0, sy0, sx1, sy1, px, py, col)))
                return NX_FINE_ROOM;
        }
    }
#ifndef CTRPORT_M0B_T1
    if (fast && pc->asrStats != nullptr) pc->asrStats->r9BlkFast++;
#endif
    copy->usedFrame = r->frame;
    nhFineCopySlot[(uint32_t) ti & (NX_TPAG_SLOTS - 1u)] = (uint8_t) (copy - r->smart.copies);
    return 0;
}

static NX_HOT int nhFineCleanMultiSprite(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                         const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti,
                                         const NxTpagFast* tf, const float* px, const float* py, CtrColor col);

// A fine sprite under NX_FAST_SMART (nxCheckSmartFineFast's sf: 2 clean, 3 ITEM_BLACKEN): from its blackened copy
// (nhFineBlackenSprite), from its one tile on R3's hot path (nhFineRotSpriteHot, NH_R3_FINE_HOT on a single-tile
// item), across the page's tiles (nhFineCleanMultiSprite, NH_ASR_SPLIT_MULTI on a multi-tile item), else nxFineSprite.
// True when drawn or the camera has no placement for it (culled); false sends it to the slow op.
NX_INL bool nhReplayFineSprite(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti, const NxTpagFast* tf,
                                const float* px, const float* py, CtrColor col, int sf) {
    int why = sf == 3 ? nhFineBlackenSprite(r, d, inner, fx, pc, cp, cid, tp, ti, px, py, col)
            : (pc->asrMask & NH_R3_FINE_HOT) != 0u && tf->mode == 1u
                ? nhFineRotSpriteHot(r, d, inner, fx, pc, cp, cid, tp, ti, tf, px, py, col)
            : (pc->asrMask & NH_ASR_SPLIT_MULTI) != 0u && tf->mode == 2u
                ? nhFineCleanMultiSprite(r, d, inner, fx, pc, cp, cid, tp, ti, tf, px, py, col)
                : nxFineSprite(r, d, inner, fx, pc, cp, cid, tp, ti, tf, px, py, col);
    if (pc->cnt) {
        NxStats* st = fx->stats;
        if (why < 0) st->culledSprites++;
        else if (why == 0) { st->fastSprites++; st->fineFast++; st->fineBlack += sf == 3; }
        else st->fineWhy[why]++;
    }
    return why <= 0;
}

// A plain batch (NX_OP_PLAIN_BATCH: one upright item at the aux list's positions) of a fine clean item: each sprite
// through nxFineSprite, culled against the batch's own camera (bound first, as nxReplayPlainBatch binds it). False (the
// slow op draws the batch) while nothing is drawn; a sprite nxFineSprite refuses after that is drawn by the stock path,
// in order, and so is every sprite after it.
static NX_COLD bool nxFineBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                const NxTpagFast* tf, const TexturePageItem* tp) {
    if (pc->isGroup) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_GROUP]++;
        return false;
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    float dx0 = (tf->tgtX - cmd->a) * cmd->c, dy0 = (tf->tgtY - cmd->b) * cmd->d;
    float dx1 = dx0 + tf->tgtW * cmd->c, dy1 = dy0 + tf->tgtH * cmd->d;
    float loX = nxMinF(dx0, dx1), hiX = nxMaxF(dx0, dx1), loY = nxMinF(dy0, dy1), hiY = nxMaxF(dy0, dy1);
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    const float* xy = &args->aux[cmd->u0];
    uint32_t emitted = 0;
    for (uint32_t bi = 0; bi < cmd->u1; bi++) {
        float bx = xy[2 * bi], by = xy[2 * bi + 1];
        if (by + hiY <= pc->cMinY || by + loY >= pc->cMaxY || bx + hiX <= pc->cMinX || bx + loX >= pc->cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        float qx[4], qy[4];
        qx[0] = qx[3] = bx + dx0;
        qx[1] = qx[2] = bx + dx1;
        qy[0] = qy[1] = by + dy0;
        qy[2] = qy[3] = by + dy1;
        uint8_t why = nxFineSprite(r, d, inner, fx, pc, cp, cid, tp, cmd->tpag, tf, qx, qy, col);
        if (pc->cnt) {
            if (why == 0) args->stats->fineFast++;
            else args->stats->fineWhy[why]++;
        }
        if (why != 0) {
            if (emitted == 0) return false;
            // The slow op's own draws (nxReplaySlowOp's NX_OP_PLAIN_BATCH), from this sprite on.
            nxFastEnd(r, fx);
            for (; bi < cmd->u1; bi++)
                inner->drawSprite(&r->base, cmd->tpag, xy[2 * bi], xy[2 * bi + 1], cmd->a, cmd->b, cmd->c, cmd->d, cmd->e,
                                  cmd->color, cmd->h);
            pc->tpagGen = nhNextTpagGen(args->tpagFast);
            break;
        }
        emitted++;
    }
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
    return true;
}

// ===[ Asriel Multi-Lever Spike: Lever 0 (Split Multi-Tile Fine + Rotated Fine Batch) & Lever 2 (ITEM_BLACKEN) ]===
#if defined(ENABLE_WAD16) && !defined(CTRPORT_SMART_NO_DIRECT) && !defined(CTRPORT_SEAM_OFF)
static NX_COLD SeamCopy* nhSeamLookupSlow(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                                          uint32_t x0b, uint32_t y0b, uint32_t x1b, uint32_t y1b, bool multiDraw) {
    uint32_t key = (uint32_t) (uintptr_t) page ^ x0b ^ (y0b >> 15 | y0b << 17) ^ (x1b >> 7 | x1b << 25) ^ (y1b >> 23 | y1b << 9);
    bool worth = CtrSeam_worthAsking(r->frame, key);
    if (!worth && multiDraw) worth = CtrSeam_worthAsking(r->frame, key);
    if (!worth || CtrSeam_knownNoFit(r->frame) || !CtrSeam_demand((int32_t) sx0, (int32_t) sy0)) return nullptr;
    // Enter the stock lookup in .drawbatch_text: the Neon-X extraction keeps the call, not a private note.
    SeamCopy* k = seamLookup(r, page, sx0, sy0, sx1, sy1);
    if (k != nullptr) {
        nhSeamLast.page = page;
        nhSeamLast.sx0b = x0b; nhSeamLast.sy0b = y0b;
        nhSeamLast.sx1b = x1b; nhSeamLast.sy1b = y1b;
        nhSeamLast.frame = r->frame;
        nhSeamLast.k = k;
    }
    return k;
}

NX_INL SeamCopy* nhSeamLookup(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1, bool multiDraw) {
    if (!r->inFrame || r->topRightTarget != nullptr || r->palKind != PAL_NONE || r->smart.copy != nullptr ||
        r->shaderFx != SHADER_FX_NONE || r->palNextB != nullptr || recordingSurface(r) != nullptr)
        return nullptr;
    if (!page->layoutKnown || (page->tilesX == 1 && page->tilesY == 1)) return nullptr;
    uint32_t x0b = nxFloatBits(sx0), y0b = nxFloatBits(sy0), x1b = nxFloatBits(sx1), y1b = nxFloatBits(sy1);
    if (__builtin_expect(!multiDraw && nhSeamLast.frame == r->frame && nhSeamLast.page == page &&
                         nhSeamLast.sx0b == x0b && nhSeamLast.sy0b == y0b &&
                         nhSeamLast.sx1b == x1b && nhSeamLast.sy1b == y1b &&
                         nhSeamLast.k != nullptr && !nhSeamLast.k->stale && nhSeamLast.k->page == page, 1)) {
        if (nhSeamLast.k->hitsFrame == r->frame) nhSeamLast.k->hitsNow++;
        return nhSeamLast.k;
    }
    return nhSeamLookupSlow(r, page, sx0, sy0, sx1, sy1, x0b, y0b, x1b, y1b, multiDraw);
}

NX_INL C3D_Tex* nhSeamTileTex(const SeamCopy* k, int32_t tx, int32_t ty, CtrTile* tile) {
    if (k != nullptr && !k->stale) {
        int32_t m = tx - k->tx0, l = ty - k->ty0;
        if (0 <= m && k->ntx > m && 0 <= l && k->nty > l && k->data[l][m] == tile->tex.data &&
            tile->format == CTR_SEAM_TILE_FORMAT(k, CtrSeam_formats[k->slot], l, m)) {
            return (C3D_Tex*) &k->tex;
        }
    }
    return CtrTextures_drawTex(tile);
}
#else
typedef struct { uint32_t hitsFrame, hitsNow; } SeamCopy;
NX_INL SeamCopy* nhSeamLookup(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1, bool multiDraw) {
    (void) r; (void) page; (void) sx0; (void) sy0; (void) sx1; (void) sy1; (void) multiDraw;
    return nullptr;
}
NX_INL C3D_Tex* nhSeamTileTex(const SeamCopy* k, int32_t tx, int32_t ty, CtrTile* tile) {
    (void) k; (void) tx; (void) ty;
    return CtrTextures_drawTex(tile);
}
// The fast paths still pin their VFP transform order in a build without seam copies.
#define SEAM_PIN(x) __asm__ volatile("" : "+t"(x))
#endif

typedef struct {
    C3D_Tex* tex;
    float s[4], uv[4];
} NhOrigSlice;

typedef struct {
    float x0, y0, w, h, minX, minY, maxX, maxY, tw, th;
#ifdef SEAM_COPY
    float rw, rh, rtw, rth;
    bool seam;
#endif
} NhFineTileRegion;

NX_INL NhFineTileRegion nhFineTileRegion(const SeamCopy* k, float x0, float y0, float x1, float y1, float tw, float th) {
    NhFineTileRegion g = {.x0 = x0, .y0 = y0, .w = x1 - x0, .h = y1 - y0,
                          .minX = nxMinF(x0, x1), .minY = nxMinF(y0, y1), .maxX = nxMaxF(x0, x1), .maxY = nxMaxF(y0, y1),
                          .tw = tw, .th = th};
#ifdef SEAM_COPY
    if ((g.seam = k != nullptr)) {
        g.rw = 1.0f / g.w; g.rh = 1.0f / g.h; g.rtw = 1.0f / tw; g.rth = 1.0f / th;
        SEAM_PIN(g.rw); SEAM_PIN(g.rh); SEAM_PIN(g.rtw); SEAM_PIN(g.rth);
    }
#else
    (void) k;
#endif
    return g;
}

NX_INL bool nhFineTilePart(const NhFineTileRegion* g, int32_t tx, int32_t ty, float* s, float* uv) {
#ifdef SEAM_COPY
    if (g->seam) {
        float ox = (float) tx * g->tw, oy = (float) ty * g->th;
        float cx0 = nxMaxF(ox, g->minX), cx1 = nxMinF(ox + g->tw, g->maxX);
        float cy0 = nxMaxF(oy, g->minY), cy1 = nxMinF(oy + g->th, g->maxY);
        if (cx0 >= cx1 || cy0 >= cy1) return false;
        float s0 = (cx0 - g->x0) * g->rw, s2 = (cx1 - g->x0) * g->rw;
        float s1 = (cy0 - g->y0) * g->rh, s3 = (cy1 - g->y0) * g->rh;
        SEAM_PIN(s0); SEAM_PIN(s1); SEAM_PIN(s2); SEAM_PIN(s3);
        float dx = g->x0 - ox, dy = g->y0 - oy;
        SEAM_PIN(dx); SEAM_PIN(dy);
        float p0 = g->w * s0, p2 = g->w * s2, p1 = g->h * s1, p3 = g->h * s3;
        SEAM_PIN(p0); SEAM_PIN(p1); SEAM_PIN(p2); SEAM_PIN(p3);
        float a0 = dx + p0, a2 = dx + p2, a1 = dy + p1, a3 = dy + p3;
        SEAM_PIN(a0); SEAM_PIN(a1); SEAM_PIN(a2); SEAM_PIN(a3);
        s[0] = s0; s[1] = s1; s[2] = s2; s[3] = s3;
        uv[0] = a0 * g->rtw; uv[1] = a1 * g->rth; uv[2] = a2 * g->rtw; uv[3] = a3 * g->rth;
        return true;
    }
#endif
    // This is emitPageTiles, not seamTiles: New has no copies, and Old gets here on a miss.
    return regionTilePart(g->x0, g->y0, g->w, g->h, g->minX, g->minY, g->maxX, g->maxY, g->tw, g->th, tx, ty, s, uv);
}

NX_INL void nhFineTileQuad(const SeamCopy* k, const float* px, const float* py, const float* s, float* qx, float* qy) {
#ifdef SEAM_COPY
    if (k != nullptr) {
        seamPosition(px, py, s[0], s[1], &qx[0], &qy[0]);
        seamPosition(px, py, s[2], s[1], &qx[1], &qy[1]);
        seamPosition(px, py, s[2], s[3], &qx[2], &qy[2]);
        seamPosition(px, py, s[0], s[3], &qx[3], &qy[3]);
        return;
    }
#else
    (void) k;
#endif
    quadPosition(px, py, s[0], s[1], &qx[0], &qy[0]);
    quadPosition(px, py, s[2], s[1], &qx[1], &qy[1]);
    quadPosition(px, py, s[2], s[3], &qx[2], &qy[2]);
    quadPosition(px, py, s[0], s[3], &qx[3], &qy[3]);
}

// The live sampling decision and tile lifetime are identical for cached and freshly cut parts.
NX_INL bool nhFineWriteTile(CtrRenderer* r, NxFast* fx, const SeamCopy* k, CtrTile* tile, int32_t tx, int32_t ty,
                             const float* qx, const float* qy, const float* uv, CtrColor prem, bool doCull,
                             float cMinX, float cMinY, float cMaxX, float cMaxY, uint32_t* quads) {
    if (doCull) {
        float mnY = nxMinF(nxMinF(qy[0], qy[1]), nxMinF(qy[2], qy[3]));
        float mxY = nxMaxF(nxMaxF(qy[0], qy[1]), nxMaxF(qy[2], qy[3]));
        float mnX = nxMinF(nxMinF(qx[0], qx[1]), nxMinF(qx[2], qx[3]));
        float mxX = nxMaxF(nxMaxF(qx[0], qx[1]), nxMaxF(qx[2], qx[3]));
        if (mxY <= cMinY || mnY >= cMaxY || mxX <= cMinX || mnX >= cMaxX) return true;
    }
    nxTouchTile(r, tile, r->textures.frame);
    C3D_Tex* tex = nhSeamTileTex(k, tx, ty, tile);
    CtrVertex* v = nxFastAllocQuad(r, fx, tex, 1u, 1u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    nxWriteQuad(v, qx, qy, uv[0], uv[1], uv[2], uv[3], prem);
    (*quads)++;
    return true;
}

// Emit multi-tile fine quads onto NxFast (1u linear, 1u premult).
// Caller has already verified all tiles in [tx0..tx1] x [ty0..ty1] are valid/empty and vertex room is available.
static NX_HOT bool nhEmitFineMultiTiles(CtrRenderer* r, NxFast* fx, CtrPage* page, const SeamCopy* k,
                                        float sx0, float sy0, float sx1, float sy1,
                                        const float* px, const float* py, CtrColor prem,
                                        bool doCull, float cMinX, float cMinY, float cMaxX, float cMaxY,
                                        uint32_t* outQuads) {
    float tileW = (float) page->tileW, tileH = (float) page->tileH;
    float w = sx1 - sx0, h = sy1 - sy0;
    if (w == 0.0f || h == 0.0f) return true;
    float minX = sx0 < sx1 ? sx0 : sx1, maxX = sx0 < sx1 ? sx1 : sx0;
    float minY = sy0 < sy1 ? sy0 : sy1, maxY = sy0 < sy1 ? sy1 : sy0;
    int32_t tx0 = (int32_t) (minX / tileW), tx1 = (int32_t) ((maxX - 0.001f) / tileW);
    int32_t ty0 = (int32_t) (minY / tileH), ty1 = (int32_t) ((maxY - 0.001f) / tileH);
    if (0 > tx0) tx0 = 0;
    if (0 > ty0) ty0 = 0;
    if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
    if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
    if (tx0 > tx1 || ty0 > ty1) return true;
    NhFineTileRegion g = nhFineTileRegion(k, sx0, sy0, sx1, sy1, tileW, tileH);
    uint32_t frame = r->textures.frame;
    page->lastUsedFrame = frame;
    uint32_t quads = 0u;
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) continue;
            float s[4], uv[4], qx[4], qy[4];
            if (!nhFineTilePart(&g, tx, ty, s, uv)) continue;
            nhFineTileQuad(k, px, py, s, qx, qy);
            if (!nhFineWriteTile(r, fx, k, tile, tx, ty, qx, qy, uv, prem, doCull, cMinX, cMinY, cMaxX, cMaxY, &quads))
                return false;
        }
    }
    if (fx->countStats) fx->stats->fastTiles += quads;
    if (outQuads != nullptr) *outQuads += quads;
    return true;
}

// Multi-tile upright 1:1 averaged fine draw (mirrors smartEmitAveraged + seamEmitPageTiles atomically).
static NX_COLD bool nhFineAveragedMulti(CtrRenderer* r, NxFast* fx, CtrPage* page, const SeamCopy* kHint,
                                        float sx0, float sy0, float sx1, float sy1,
                                        const float* px, const float* py, CtrColor col, uint8_t* why,
                                        uint32_t* outQuads) {
    *why = NX_FINE_SHAPE;
#include "ctr_smart_region_axes.inc"
    *why = NX_FINE_TILES;
    if (!page->layoutKnown || page->tiles == nullptr || recordingSurface(r) != nullptr || r->smart.copy != nullptr) return false;
    float tileW = (float) page->tileW, tileH = (float) page->tileH;
    float ux0 = xa[0].t0, ux1 = xa[0].t1, uy0 = ya[0].t0, uy1 = ya[0].t1;
    for (int32_t i = 1; nx > i; i++) {
        if (xa[i].t0 < ux0) ux0 = xa[i].t0;
        if (xa[i].t1 > ux1) ux1 = xa[i].t1;
    }
    for (int32_t j = 1; ny > j; j++) {
        if (ya[j].t0 < uy0) uy0 = ya[j].t0;
        if (ya[j].t1 > uy1) uy1 = ya[j].t1;
    }
    float mnX = nxMinF(ux0, ux1), mxX = nxMaxF(ux0, ux1), mnY = nxMinF(uy0, uy1), mxY = nxMaxF(uy0, uy1);
    int32_t btx0 = (int32_t) (mnX / tileW), btx1 = (int32_t) ((mxX - 0.001f) / tileW);
    int32_t bty0 = (int32_t) (mnY / tileH), bty1 = (int32_t) ((mxY - 0.001f) / tileH);
    if (0 > btx0) btx0 = 0;
    if (0 > bty0) bty0 = 0;
    if (btx1 >= page->tilesX) btx1 = page->tilesX - 1;
    if (bty1 >= page->tilesY) bty1 = page->tilesY - 1;
    if (btx0 > btx1 || bty0 > bty1) return true;
    int32_t ntx = btx1 - btx0 + 1, nty = bty1 - bty0 + 1;
    if (ntx * nty > 6) return false;
    for (int32_t ty = bty0; bty1 >= ty; ty++) {
        for (int32_t tx = btx0; btx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (__builtin_expect(!tile->valid && tile->format != CTR_TILE_EMPTY, 0)) return false;
        }
    }
    uint32_t maxQuads = (uint32_t) (nx + ntx - 1) * (uint32_t) (ny + nty - 1);
    if (r->vertexCount + 3u + 4u * maxQuads > r->vertexLimit) {
        *why = NX_FINE_ROOM;
        return false;
    }
    const SeamCopy* k = kHint != nullptr ? kHint : nhSeamLookup(r, page, mnX, mnY, mxX, mxY, false);
    CtrColor cs[4];
    cs[0] = cs[1] = cs[2] = cs[3] = col;
    for (int32_t j = 0; ny > j; j++) {
        const SmartAxis* ay = &ya[j];
        for (int32_t i = 0; nx > i; i++) {
            const SmartAxis* ax = &xa[i];
            CtrColor cc = nxCornerColor(cs, ax->f, ay->f, ax->weight * ay->weight);
            if (cc.a == 0u) continue;
            float qx[4], qy[4];
            qx[0] = qx[3] = ax->q0; qx[1] = qx[2] = ax->q1;
            qy[0] = qy[1] = ay->q0; qy[2] = qy[3] = ay->q1;
            if (!nhEmitFineMultiTiles(r, fx, page, k, ax->t0, ay->t0, ax->t1, ay->t1,
                                      qx, qy, cc, false, 0.0f, 0.0f, 0.0f, 0.0f, outQuads)) {
                *why = NX_FINE_ROOM;
                return false;
            }
        }
    }
    return true;
}

#ifdef SEAM_COPY
// R9: cache only the page-space seam arithmetic, never a texture, copy, tile, validity, camera or transformed corner.
// A replacement page with the same key has the same cuts. Each draw still preflights the *current* tiles and asks
// nhSeamLookup; without a live seam copy even the UV arithmetic must revert to regionTilePart.
typedef struct {
    int32_t tpag, pageId, tw, th, tilesX, tilesY;
    uint16_t sx, sy, sw, sh;
    int32_t tx0, ty0, tx1, ty1;
    uint32_t parts;
    struct { float s[4], uv[4]; } part[6];
} NhMultiCacheSlot;
static NhMultiCacheSlot nhMultiCache[16] __attribute__((section(".bss.neonx")));
_Static_assert(sizeof(nhMultiCache) == 3904 && __alignof__(nhMultiCache) <= 32, "Old fine seam list budget");

static NX_COLD void nhFillMultiCache(NhMultiCacheSlot* mc, const TexturePageItem* tp, int32_t ti,
                                     const CtrPage* page, const SeamCopy* k, int32_t tx0, int32_t ty0, int32_t tx1, int32_t ty1) {
    mc->tpag = ti; mc->pageId = tp->texturePageId;
    mc->sx = tp->sourceX; mc->sy = tp->sourceY; mc->sw = tp->sourceWidth; mc->sh = tp->sourceHeight;
    mc->tw = page->tileW; mc->th = page->tileH; mc->tilesX = page->tilesX; mc->tilesY = page->tilesY;
    mc->tx0 = tx0; mc->ty0 = ty0; mc->tx1 = tx1; mc->ty1 = ty1;
    NhFineTileRegion g = nhFineTileRegion(k, mc->sx, mc->sy, mc->sx + mc->sw, mc->sy + mc->sh, mc->tw, mc->th);
    uint32_t parts = 0u, i = 0u;
    for (int32_t ty = ty0; ty <= ty1; ty++) {
        for (int32_t tx = tx0; tx <= tx1; tx++, i++) {
            if (nhFineTilePart(&g, tx, ty, mc->part[i].s, mc->part[i].uv)) parts |= 1u << i;
        }
    }
    mc->parts = parts;
}

// Two seamPosition calls with a common s. Keep each of the original rounding boundaries.
NX_INL void nhSeamEdgePair(const float* px, const float* py, float s, float t0, float t1,
                           float* ox0, float* oy0, float* ox1, float* oy1) {
    float a = (px[1] - px[0]) * s, b = (py[1] - py[0]) * s, c = (px[2] - px[3]) * s, d = (py[2] - py[3]) * s;
    SEAM_PIN(a); SEAM_PIN(b); SEAM_PIN(c); SEAM_PIN(d);
    float topX = px[0] + a, topY = py[0] + b, botX = px[3] + c, botY = py[3] + d;
    SEAM_PIN(topX); SEAM_PIN(topY); SEAM_PIN(botX); SEAM_PIN(botY);
    float e0 = (botX - topX) * t0, f0 = (botY - topY) * t0;
    SEAM_PIN(e0); SEAM_PIN(f0);
    *ox0 = topX + e0; *oy0 = topY + f0;
    float e1 = (botX - topX) * t1, f1 = (botY - topY) * t1;
    SEAM_PIN(e1); SEAM_PIN(f1);
    *ox1 = topX + e1; *oy1 = topY + f1;
}
#endif

// Split Lever 0: multi-tile clean fine sprite (rotated/scaled or upright 1:1) on NxFast + SeamCopy. 0 when emitted,
// -1 when the camera has no placement, or the positive NX_FINE_* reason the slow op draws it.
static NX_HOT int nhFineCleanMultiSprite(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                         const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti,
                                         const NxTpagFast* tf, const float* px, const float* py, CtrColor col) {
    if (pc->isGroup) return NX_FINE_GROUP;
    const NxGpuState* ws = pc->wantSt;
    if (!ws->blendEnable || ws->blendFactors.src != bm_src_alpha || ws->blendFactors.dst != bm_inv_src_alpha || ws->fogEnable ||
        r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.straight)
        return NX_FINE_OTHER;
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    const uint8_t* ink = r->smart.itemInk != nullptr ? r->smart.itemInk[ti] : nullptr;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (nxPenArmed || ink == nullptr || nxMaxF((float) ink[0], 0.0f) >= nxMinF((float) ink[2], sw) ||
        nxMaxF((float) ink[1], 0.0f) >= nxMinF((float) ink[3], sh))
        return NX_FINE_OTHER;
    CtrPage* page = (CtrPage*) tf->pg;
    if (page == nullptr || !page->layoutKnown || page->tiles == nullptr) return NX_FINE_TILES;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return -1;
    if (0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) return NX_FINE_OTHER;
    if (r->smart.copy != nullptr || recordingSurface(r) != nullptr) return NX_FINE_OTHER;
    {
        const C3D_Mtx* pr = &r->projection;
        float skx = 0.5f * (float) r->viewport.w * r->smart.scaleX;
        float sky = 0.5f * (float) r->viewport.h * r->smart.scaleY;
        float ux = px[1] - px[0], uy = py[1] - py[0];
        float vx = px[3] - px[0], vy = py[3] - py[0];
        float sux = (pr->r[0].x * ux + pr->r[0].y * uy) * skx;
        float suy = (pr->r[1].x * ux + pr->r[1].y * uy) * sky;
        float svx = (pr->r[0].x * vx + pr->r[0].y * vy) * skx;
        float svy = (pr->r[1].x * vx + pr->r[1].y * vy) * sky;
        float limX = SMART_FINE_SIDE * sw, limY = SMART_FINE_SIDE * sh;
        if (sux * sux + suy * suy >= limX * limX && svx * svx + svy * svy >= limY * limY) return NX_FINE_OTHER;
    }
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
    int32_t tx0, ty0, tx1, ty1;
#ifdef SEAM_COPY
    NhMultiCacheSlot* mc = (pc->asrMask & NH_R9_FINE_BLK_MULTI) ? &nhMultiCache[(uint32_t) ti & 15u] : nullptr;
    bool hit = mc != nullptr && mc->parts && mc->tpag == ti && mc->pageId == tp->texturePageId &&
               mc->sx == tp->sourceX && mc->sy == tp->sourceY && mc->sw == tp->sourceWidth && mc->sh == tp->sourceHeight &&
               mc->tw == page->tileW && mc->th == page->tileH && mc->tilesX == page->tilesX && mc->tilesY == page->tilesY;
    if (hit) {
        tx0 = mc->tx0; ty0 = mc->ty0; tx1 = mc->tx1; ty1 = mc->ty1;
    } else
#endif
    {
        float tileW = (float) page->tileW, tileH = (float) page->tileH;
        tx0 = (int32_t) (sx0 / tileW); tx1 = (int32_t) ((sx1 - 0.001f) / tileW);
        ty0 = (int32_t) (sy0 / tileH); ty1 = (int32_t) ((sy1 - 0.001f) / tileH);
        if (0 > tx0) tx0 = 0;
        if (0 > ty0) ty0 = 0;
        if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
        if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
        if (tx0 > tx1 || ty0 > ty1) return 0;
    }
    int32_t nTiles = (tx1 - tx0 + 1) * (ty1 - ty0 + 1);
    if (nTiles > 6) return NX_FINE_TILES;
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (__builtin_expect(!tile->valid && tile->format != CTR_TILE_EMPTY, 0)) return NX_FINE_TILES;
        }
    }
    bool upright = (px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3]);
    uint32_t needV = upright ? 68u : (3u + 4u * (uint32_t) nTiles);
    if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + needV > r->vertexLimit ||
        gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize)
        return NX_FINE_ROOM;
    if (col.a == 0u) return 0;
    uint32_t q = 0u;
    float gx[4], gy[4];
    if (upright) {
        r->smart.emitting = true;
        if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) {
            px = gx; py = gy;
        }
        r->smart.emitting = false;
        uint8_t why;
        if (nhFineAveragedMulti(r, fx, page, nullptr, sx0, sy0, sx1, sy1, px, py, col, &why, &q)) {
            if (pc->asrStats != nullptr) { pc->asrStats->multiAvg++; pc->asrStats->multiQuads += q; }
            return 0;
        }
        if (why != NX_FINE_SHAPE) return why;
        const uint32_t* bits = Thinrule_table.bits;
        uint32_t bit = thinruleHash((uint32_t) (int32_t) sx0, (uint32_t) (int32_t) sy0);
        if (bits != nullptr && (bits[bit >> 5] >> (bit & 31) & 1u) != 0) return NX_FINE_SHAPE;
    }
    if (0 <= r->boundSurface && gridActive(r)) {
        smartShiftQuad(r, px, py, gx, gy);
        px = gx; py = gy;
    }
    const SeamCopy* k = nhSeamLookup(r, page, sx0, sy0, sx1, sy1, false);
#ifdef SEAM_COPY
    if (mc != nullptr && !upright && k != nullptr && !k->stale) {
        if (!hit) nhFillMultiCache(mc, tp, ti, page, k, tx0, ty0, tx1, ty1);
        page->lastUsedFrame = r->textures.frame;
        CtrColor prem = nxPremult(col);
        uint32_t i = 0u;
        for (int32_t ty = ty0; ty <= ty1; ty++) {
            for (int32_t tx = tx0; tx <= tx1; tx++, i++) {
                CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
                if (!tile->valid || !(mc->parts & (1u << i))) continue;
                const float* s = mc->part[i].s;
                float qx[4], qy[4];
                nhSeamEdgePair(px, py, s[0], s[1], s[3], &qx[0], &qy[0], &qx[3], &qy[3]);
                nhSeamEdgePair(px, py, s[2], s[1], s[3], &qx[1], &qy[1], &qx[2], &qy[2]);
                if (!nhFineWriteTile(r, fx, k, tile, tx, ty, qx, qy, mc->part[i].uv, prem, true,
                                     pc->cMinX, pc->cMinY, pc->cMaxX, pc->cMaxY, &q)) return NX_FINE_ROOM;
            }
        }
        if (fx->countStats) fx->stats->fastTiles += q;
#ifndef CTRPORT_M0B_T1
        if (pc->asrStats != nullptr) {
            if (hit) pc->asrStats->r9MultiHit++;
            else pc->asrStats->r9MultiFill++;
        }
#endif
    } else
#endif
    if (!nhEmitFineMultiTiles(r, fx, page, k, sx0, sy0, sx1, sy1, px, py, nxPremult(col),
                              true, pc->cMinX, pc->cMinY, pc->cMaxX, pc->cMaxY, &q))
        return NX_FINE_ROOM;
    if (pc->asrStats != nullptr) { pc->asrStats->multiSpr++; pc->asrStats->multiQuads += q; }
    return 0;
}

// Split Lever 0: rotated fine clean NX_OP_PLAIN_BATCH (1-tile or multi-tile + SeamCopy), setup ONCE per batch.
static NX_COLD bool nhFineRotBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                   const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                   const NxTpagFast* tf, const TexturePageItem* tp) {
    if (pc->isGroup) { if (pc->cnt) args->stats->fineWhy[NX_FINE_GROUP]++; return false; }
    const NxGpuState* ws = pc->wantSt;
    if (!ws->blendEnable || ws->blendFactors.src != bm_src_alpha || ws->blendFactors.dst != bm_inv_src_alpha || ws->fogEnable ||
        r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE || r->smart.straight) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
        return false;
    }
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    const uint8_t* ink = r->smart.itemInk != nullptr ? r->smart.itemInk[cmd->tpag] : nullptr;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (nxPenArmed || ink == nullptr || nxMaxF((float) ink[0], 0.0f) >= nxMinF((float) ink[2], sw) ||
        nxMaxF((float) ink[1], 0.0f) >= nxMinF((float) ink[3], sh)) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
        return false;
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    if ((0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) ||
        r->smart.copy != nullptr || recordingSurface(r) != nullptr) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
        return false;
    }
    float lx0 = tf->tgtX - cmd->a, ly0 = tf->tgtY - cmd->b;
    float lx1 = lx0 + tf->tgtW, ly1 = ly0 + tf->tgtH;
    float cs, sn;
    nxSinCos(cmd->e, &cs, &sn);
    float m0 = cs * cmd->c, m1 = sn * cmd->c, m4 = -sn * cmd->d, m5 = cs * cmd->d;
    float x0m0 = lx0 * m0, x1m0 = lx1 * m0, x0m1 = lx0 * m1, x1m1 = lx1 * m1;
    float y0m4 = ly0 * m4, y1m4 = ly1 * m4, y0m5 = ly0 * m5, y1m5 = ly1 * m5;
    float ox4[4], oy4[4];
    ox4[0] = x0m0 + y0m4; oy4[0] = x0m1 + y0m5;
    ox4[1] = x1m0 + y0m4; oy4[1] = x1m1 + y0m5;
    ox4[2] = x1m0 + y1m4; oy4[2] = x1m1 + y1m5;
    ox4[3] = x0m0 + y1m4; oy4[3] = x0m1 + y1m5;
    SEAM_PIN(ox4[0]); SEAM_PIN(ox4[1]); SEAM_PIN(ox4[2]); SEAM_PIN(ox4[3]);
    SEAM_PIN(oy4[0]); SEAM_PIN(oy4[1]); SEAM_PIN(oy4[2]); SEAM_PIN(oy4[3]);
    if (ox4[0] == ox4[3] && ox4[1] == ox4[2] && oy4[0] == oy4[1] && oy4[2] == oy4[3]) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OP]++;
        return false;
    }
    {
        const C3D_Mtx* pr = &r->projection;
        float skx = 0.5f * (float) r->viewport.w * r->smart.scaleX;
        float sky = 0.5f * (float) r->viewport.h * r->smart.scaleY;
        float ux = ox4[1] - ox4[0], uy = oy4[1] - oy4[0];
        float vx = ox4[3] - ox4[0], vy = oy4[3] - oy4[0];
        float sux = (pr->r[0].x * ux + pr->r[0].y * uy) * skx;
        float suy = (pr->r[1].x * ux + pr->r[1].y * uy) * sky;
        float svx = (pr->r[0].x * vx + pr->r[0].y * vy) * skx;
        float svy = (pr->r[1].x * vx + pr->r[1].y * vy) * sky;
        float limX = SMART_FINE_SIDE * sw, limY = SMART_FINE_SIDE * sh;
        if (sux * sux + suy * suy >= limX * limX && svx * svx + svy * svy >= limY * limY) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
            return false;
        }
    }
    float loX = nxMinF(nxMinF(ox4[0], ox4[1]), nxMinF(ox4[2], ox4[3]));
    float hiX = nxMaxF(nxMaxF(ox4[0], ox4[1]), nxMaxF(ox4[2], ox4[3]));
    float loY = nxMinF(nxMinF(oy4[0], oy4[1]), nxMinF(oy4[2], oy4[3]));
    float hiY = nxMaxF(nxMaxF(oy4[0], oy4[1]), nxMaxF(oy4[2], oy4[3]));
    bool doShift = (0 <= r->boundSurface && gridActive(r));
    float sdx = doShift ? (r->smart.vertical ? 0.0f : -0.5f * r->gridMap.invKx) : 0.0f;
    float sdy = doShift ? (r->gridMap.y ? -0.5f * r->gridMap.invKy : 0.0f) : 0.0f;
    NhOrigSlice slices[6];
    uint32_t snCnt = 0u;
    SeamCopy* k = nullptr;
    if (tf->mode == 1u) {
        slices[0].tex = (C3D_Tex*) tf->tex;
        slices[0].uv[0] = tf->u0; slices[0].uv[1] = tf->v0;
        slices[0].uv[2] = tf->u1; slices[0].uv[3] = tf->v1;
        snCnt = 1u;
    } else if (tf->mode == 2u) {
        CtrPage* page = (CtrPage*) tf->pg;
        if (page == nullptr || !page->layoutKnown || page->tiles == nullptr) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_TILES]++;
            return false;
        }
        float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
        float tileW = (float) page->tileW, tileH = (float) page->tileH;
        int32_t tx0 = (int32_t) (sx0 / tileW), tx1 = (int32_t) ((sx1 - 0.001f) / tileW);
        int32_t ty0 = (int32_t) (sy0 / tileH), ty1 = (int32_t) ((sy1 - 0.001f) / tileH);
        if (0 > tx0) tx0 = 0;
        if (0 > ty0) ty0 = 0;
        if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
        if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
        if (tx0 > tx1 || ty0 > ty1) return true;
        if ((tx1 - tx0 + 1) * (ty1 - ty0 + 1) > 6) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_TILES]++;
            return false;
        }
        for (int32_t ty = ty0; ty1 >= ty; ty++) {
            for (int32_t tx = tx0; tx1 >= tx; tx++) {
                CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
                if (__builtin_expect(!tile->valid && tile->format != CTR_TILE_EMPTY, 0)) {
                    if (pc->cnt) args->stats->fineWhy[NX_FINE_TILES]++;
                    return false;
                }
            }
        }
        uint32_t frame = r->textures.frame;
        page->lastUsedFrame = frame;
        k = nhSeamLookup(r, page, sx0, sy0, sx1, sy1, cmd->u1 >= 2u);
        NhFineTileRegion g = nhFineTileRegion(k, sx0, sy0, sx1, sy1, tileW, tileH);
        for (int32_t ty = ty0; ty1 >= ty; ty++) {
            for (int32_t tx = tx0; tx1 >= tx; tx++) {
                CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
                if (!tile->valid) continue;
                NhOrigSlice* sl = &slices[snCnt];
                if (!nhFineTilePart(&g, tx, ty, sl->s, sl->uv)) continue;
                nxTouchTile(r, tile, frame);
                sl->tex = nhSeamTileTex(k, tx, ty, tile);
                snCnt++;
            }
        }
    } else {
        return false;
    }
    if (snCnt == 0u) return true;
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    if (col.a == 0u) return true;
    CtrColor prem = nxPremult(col);
    const float* xy = &args->aux[cmd->u0];
    uint32_t n = cmd->u1, emitted = 0u, emittedQuads = 0u;
    uint32_t needV = 3u + 4u * snCnt;
    float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
    for (uint32_t bi = 0; bi < n; bi++) {
        float bx = xy[2 * bi], by = xy[2 * bi + 1];
        if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + needV > r->vertexLimit ||
            gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_ROOM]++;
            if (emitted == 0u) return false;
            nxFastEnd(r, fx);
            for (; bi < n; bi++)
                inner->drawSprite(&r->base, cmd->tpag, xy[2 * bi], xy[2 * bi + 1], cmd->a, cmd->b, cmd->c, cmd->d, cmd->e,
                                  cmd->color, cmd->h);
            pc->tpagGen = nhNextTpagGen(args->tpagFast);
            break;
        }
        float bx0 = bx + y0m4, bx1 = bx + y1m4;
        float by0 = by + y0m5, by1 = by + y1m5;
        SEAM_PIN(bx0); SEAM_PIN(bx1); SEAM_PIN(by0); SEAM_PIN(by1);
        float px[4], py[4];
        px[0] = bx0 + x0m0; py[0] = by0 + x0m1;
        px[1] = bx0 + x1m0; py[1] = by0 + x1m1;
        px[2] = bx1 + x1m0; py[2] = by1 + x1m1;
        px[3] = bx1 + x0m0; py[3] = by1 + x0m1;
        SEAM_PIN(px[0]); SEAM_PIN(px[1]); SEAM_PIN(px[2]); SEAM_PIN(px[3]);
        SEAM_PIN(py[0]); SEAM_PIN(py[1]); SEAM_PIN(py[2]); SEAM_PIN(py[3]);
        if (doShift) {
            px[0] += sdx; px[1] += sdx; px[2] += sdx; px[3] += sdx;
            py[0] += sdy; py[1] += sdy; py[2] += sdy; py[3] += sdy;
        }
        if (tf->mode == 1u) {
            CtrVertex* v = nxFastAllocQuad(r, fx, slices[0].tex, 1u, 1u);
            if (__builtin_expect(v == nullptr, 0)) break;
            nxWriteQuad(v, px, py, slices[0].uv[0], slices[0].uv[1], slices[0].uv[2], slices[0].uv[3], prem);
            emittedQuads++;
        } else {
            for (uint32_t si = 0; si < snCnt; si++) {
                const NhOrigSlice* sl = &slices[si];
                float qx[4], qy[4];
                nhFineTileQuad(k, px, py, sl->s, qx, qy);
                float mnY = nxMinF(nxMinF(qy[0], qy[1]), nxMinF(qy[2], qy[3]));
                float mxY = nxMaxF(nxMaxF(qy[0], qy[1]), nxMaxF(qy[2], qy[3]));
                float mnX = nxMinF(nxMinF(qx[0], qx[1]), nxMinF(qx[2], qx[3]));
                float mxX = nxMaxF(nxMaxF(qx[0], qx[1]), nxMaxF(qx[2], qx[3]));
                if (mxY <= cMinY || mnY >= cMaxY || mxX <= cMinX || mnX >= cMaxX) continue;
                CtrVertex* v = nxFastAllocQuad(r, fx, sl->tex, 1u, 1u);
                if (__builtin_expect(v == nullptr, 0)) break;
                nxWriteQuad(v, qx, qy, sl->uv[0], sl->uv[1], sl->uv[2], sl->uv[3], prem);
                emittedQuads++;
            }
        }
        emitted++;
    }
    if (k != nullptr && k->hitsFrame == r->frame && emitted > 1u) k->hitsNow += emitted - 1u;
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; args->stats->fineFast += emitted; args->stats->fastTiles += emittedQuads; }
    if (pc->asrStats != nullptr && emitted > 0u) { pc->asrStats->multiBat++; pc->asrStats->multiQuads += emittedQuads; }
    return true;
}

static NX_COLD bool nhFineUprightMultiBatch(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                            const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                            const NxTpagFast* tf, const TexturePageItem* tp) {
    if (pc->isGroup) { if (pc->cnt) args->stats->fineWhy[NX_FINE_GROUP]++; return false; }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    float dx0 = (tf->tgtX - cmd->a) * cmd->c, dy0 = (tf->tgtY - cmd->b) * cmd->d;
    float dx1 = dx0 + tf->tgtW * cmd->c, dy1 = dy0 + tf->tgtH * cmd->d;
    float loX = nxMinF(dx0, dx1), hiX = nxMaxF(dx0, dx1), loY = nxMinF(dy0, dy1), hiY = nxMaxF(dy0, dy1);
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    const float* xy = &args->aux[cmd->u0];
    uint32_t emitted = 0u;
    for (uint32_t bi = 0; bi < cmd->u1; bi++) {
        float bx = xy[2 * bi], by = xy[2 * bi + 1];
        if (by + hiY <= pc->cMinY || by + loY >= pc->cMaxY || bx + hiX <= pc->cMinX || bx + loX >= pc->cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        float qx[4], qy[4];
        qx[0] = qx[3] = bx + dx0; qx[1] = qx[2] = bx + dx1;
        qy[0] = qy[1] = by + dy0; qy[2] = qy[3] = by + dy1;
        int why = nhFineCleanMultiSprite(r, d, inner, fx, pc, cp, cid, tp, cmd->tpag, tf, qx, qy, col);
        if (why < 0) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        if (pc->cnt) {
            if (why == 0) args->stats->fineFast++;
            else args->stats->fineWhy[why]++;
        }
        if (why != 0) {
            if (emitted == 0u) return false;
            nxFastEnd(r, fx);
            for (; bi < cmd->u1; bi++)
                inner->drawSprite(&r->base, cmd->tpag, xy[2 * bi], xy[2 * bi + 1], cmd->a, cmd->b, cmd->c, cmd->d, cmd->e,
                                  cmd->color, cmd->h);
            pc->tpagGen = nhNextTpagGen(args->tpagFast);
            break;
        }
        emitted++;
    }
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
    if (pc->asrStats != nullptr && emitted > 0u) pc->asrStats->multiBat++;
    return true;
}

// ===[ NH_R3_FINE_HOT: L1I-resident zero-FDIV fine single-tile sprite/batch/part/text emitter ]===
typedef struct {
    float   q0, q1, u0, u1, f;
    uint8_t half; // 0 => weight=1.0f, 1 => weight=0.5f
} NhFineSpan;

NX_INL void nhSpanFill(NhFineSpan* sp, float s0, float s1, float t0, float t1, uint8_t half, float fVal,
                       float back, float o, float k, float invK, bool pow2K, float tileO, float invTile) {
    float q0 = pow2K ? (s0 - back - o) * invK : (s0 - back - o) / k;
    float q1 = pow2K ? (s1 - back - o) * invK : (s1 - back - o) / k;
    if (t0 > t1) {
        sp->q0 = q1; sp->q1 = q0;
        sp->u0 = (t1 - tileO) * invTile; sp->u1 = (t0 - tileO) * invTile;
    } else {
        sp->q0 = q0; sp->q1 = q1;
        sp->u0 = (t0 - tileO) * invTile; sp->u1 = (t1 - tileO) * invTile;
    }
    sp->f = fVal;
    sp->half = half;
}

static NX_COLD uint8_t nhEmitFullSpansCold(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                           C3D_Tex* tex, const NxTpagFast* tf,
                                           float tileOx, float tileOy, float invTw, float invTh,
                                           int32_t ax0, int32_t ax1, float tx0, float tx1, bool flipX,
                                           int32_t ay0, int32_t ay1, float ty0, float ty1, bool flipY,
                                           CtrColor col, bool straight, uint32_t* outQuads) {
    NhFineSpan xs[3], ys[3];
    int32_t nx = 0, ny = 0;
    float lenX = (float) (ax1 - ax0), lenY = (float) (ay1 - ay0);
    float dirX = tx1 > tx0 ? 1.0f : -1.0f, dirY = ty1 > ty0 ? 1.0f : -1.0f;
    if (pc->smVert) {
        nhSpanFill(&xs[nx++], (float) ax0, (float) ax1, tx0, tx1, 0u, 0.5f,
                   0.0f, pc->smOx, pc->smKx, pc->smInvKx, pc->smPow2X, tileOx, invTw);
    } else {
        if ((ax0 & 1) != 0) {
            float s0 = (float) (ax0 - 1), s1 = (float) ax0;
            float f = ((s0 + s1) * 0.5f - (float) ax0) / lenX;
            if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
            nhSpanFill(&xs[nx++], s0, s1, tx0, tx0 + dirX, 1u, flipX ? 1.0f - f : f,
                       0.0f, pc->smOx, pc->smKx, pc->smInvKx, pc->smPow2X, tileOx, invTw);
        }
        if (ax1 - 1 > ax0) {
            float s0 = (float) ax0, s1 = (float) (ax1 - 1);
            float f = ((s0 + s1) * 0.5f - (float) ax0) / lenX;
            if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
            nhSpanFill(&xs[nx++], s0, s1, tx0 + 0.5f * dirX, tx1 - 0.5f * dirX, 0u, flipX ? 1.0f - f : f,
                       0.0f, pc->smOx, pc->smKx, pc->smInvKx, pc->smPow2X, tileOx, invTw);
        }
        {
            float s0 = (float) (ax1 - 1), s1 = (float) ax1;
            float f = ((s0 + s1) * 0.5f - (float) ax0) / lenX;
            if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
            nhSpanFill(&xs[nx++], s0, s1, tx1 - dirX, tx1, 1u, flipX ? 1.0f - f : f,
                       0.0f, pc->smOx, pc->smKx, pc->smInvKx, pc->smPow2X, tileOx, invTw);
        }
    }
    if ((ay0 & 1) != 0) {
        float s0 = (float) (ay0 - 1), s1 = (float) ay0;
        float f = ((s0 + s1) * 0.5f - (float) ay0) / lenY;
        if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
        nhSpanFill(&ys[ny++], s0, s1, ty0, ty0 + dirY, 1u, flipY ? 1.0f - f : f,
                   0.0f, pc->smOy, pc->smKy, pc->smInvKy, pc->smPow2Y, tileOy, invTh);
    }
    if (ay1 - 1 > ay0) {
        float s0 = (float) ay0, s1 = (float) (ay1 - 1);
        float f = ((s0 + s1) * 0.5f - (float) ay0) / lenY;
        if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
        nhSpanFill(&ys[ny++], s0, s1, ty0 + 0.5f * dirY, ty1 - 0.5f * dirY, 0u, flipY ? 1.0f - f : f,
                   0.0f, pc->smOy, pc->smKy, pc->smInvKy, pc->smPow2Y, tileOy, invTh);
    }
    {
        float s0 = (float) (ay1 - 1), s1 = (float) ay1;
        float f = ((s0 + s1) * 0.5f - (float) ay0) / lenY;
        if (f < 0.0f) f = 0.0f; else if (f > 1.0f) f = 1.0f;
        nhSpanFill(&ys[ny++], s0, s1, ty1 - dirY, ty1, 1u, flipY ? 1.0f - f : f,
                   0.0f, pc->smOy, pc->smKy, pc->smInvKy, pc->smPow2Y, tileOy, invTh);
    }
    uint8_t wantPremult = straight ? 0u : 1u;
    uint32_t quads = 0u;
    for (int32_t j = 0; j < ny; j++) {
        const NhFineSpan* sy = &ys[j];
        for (int32_t i = 0; i < nx; i++) {
            const NhFineSpan* sx = &xs[i];
            float w = (sx->half && sy->half) ? 0.25f : (sx->half || sy->half) ? 0.5f : 1.0f;
            CtrColor cc = nhFullCornerColor(col, sx->f, sy->f, w, straight);
            CtrVertex* v = (tf != nullptr && pc->useTpagPica)
                           ? nhFastAllocTpag(r, fx, tf, 1u, wantPremult)
                           : nxFastAllocQuad(r, fx, tex, 1u, wantPremult);
            if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
            nxWriteRect(v, sx->q0, sy->q0, sx->q1, sy->q1, sx->u0, sy->u0, sx->u1, sy->u1, cc);
            quads++;
        }
    }
    if (fx->countStats) fx->stats->fastTiles += quads;
    if (outQuads != nullptr) *outQuads = quads;
    return 0u;
}

static NX_COLD void nhGridSnapSmartCold(CtrRenderer* r, float sx0, float sy0, float sx1, float sy1,
                                        float* x0, float* y0, float* x1, float* y1) {
    float qx[4], qy[4], gx[4], gy[4];
    qx[0] = qx[3] = *x0; qx[1] = qx[2] = *x1;
    qy[0] = qy[1] = *y0; qy[2] = qy[3] = *y1;
    r->smart.emitting = true;
    if (gridSnapQuad(r, qx, qy, sx0, sy0, sx1, sy1, gx, gy)) {
        *x0 = gx[0]; *x1 = gx[1]; *y0 = gy[0]; *y1 = gy[2];
    }
    r->smart.emitting = false;
}

static NX_COLD uint8_t nhFineShapeFallbackCold(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                               C3D_Tex* tex, const NxTpagFast* tf,
                                               float tileOx, float tileOy, float tw, float th,
                                               float invTw, float invTh, uint32_t pageId,
                                               float sx0, float sy0, float sx1, float sy1,
                                               float x0, float y0, float x1, float y1,
                                               CtrColor col, bool* outThin) {
    if (outThin != nullptr) *outThin = false;
    const uint32_t* bits = Thinrule_table.bits;
    if (bits != nullptr) {
        uint32_t bit = thinruleHash((uint32_t) (int32_t) sx0, (uint32_t) (int32_t) sy0);
        if ((bits[bit >> 5] >> (bit & 31) & 1u) != 0u) {
            float qx[4], qy[4];
            qx[0] = qx[3] = x0; qx[1] = qx[2] = x1;
            qy[0] = qy[1] = y0; qy[2] = qy[3] = y1;
            int tr = nhFineThinruleTex(r, fx, tex, tileOx, tileOy, tw, th, pageId, sx0, sy0, sx1, sy1, qx, qy, col);
            if (tr > 0) {
                if (outThin != nullptr) *outThin = true;
                return 0u;
            }
            if (tr < 0) return NX_FINE_ROOM;
        }
    }
    if (0 <= r->boundSurface && pc->gridOn) {
        float sdx = pc->smVert ? 0.0f : -0.5f * pc->gmInvKx;
        float sdy = pc->gmY ? -0.5f * pc->gmInvKy : 0.0f;
        x0 += sdx; x1 += sdx; y0 += sdy; y1 += sdy;
    }
    CtrVertex* v = (tf != nullptr && pc->useTpagPica)
                   ? nhFastAllocTpag(r, fx, tf, 1u, 1u)
                   : nhFastAllocQuadCold(r, fx, tex, 1u, 1u);
    if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
    if (tf != nullptr) {
        nxWriteRect(v, x0, y0, x1, y1, tf->u0, tf->v0, tf->u1, tf->v1, nxPremult(col));
    } else {
        nxWriteRect(v, x0, y0, x1, y1, (sx0 - tileOx) * invTw, (sy0 - tileOy) * invTh,
                    (sx1 - tileOx) * invTw, (sy1 - tileOy) * invTh, nxPremult(col));
    }
    if (fx->countStats) fx->stats->fastTiles++;
    return 0u;
}

static NX_HOT int32_t nhBuildNativeAxis(NhFineSpan* out, int32_t a0, int32_t a1, float t0, float t1,
                                        bool flip, bool otherOdd, float o, float k, float invK, bool pow2K,
                                        float tileO, float invTile) {
    int32_t n = 0;
    float dir = t1 > t0 ? 1.0f : -1.0f;
    int32_t m0 = a0, m1 = a1;
    float u0 = t0, u1 = t1;
    if ((a0 & 1) != 0) {
        NhFineSpan* sp = &out[n++];
        sp->q0 = (float) (a0 - 1); sp->q1 = (float) (a0 + 1);
        sp->u0 = t0; sp->u1 = t0 + dir;
        sp->f = flip ? 1.0f : 0.0f; sp->half = 1u;
        m0 = a0 + 1; u0 = t0 + dir;
    }
    if ((a1 & 1) != 0 && a1 - 1 >= m0) {
        NhFineSpan* sp = &out[n++];
        sp->q0 = (float) (a1 - 1); sp->q1 = (float) (a1 + 1);
        sp->u0 = t1 - dir; sp->u1 = t1;
        sp->f = flip ? 0.0f : 1.0f; sp->half = 1u;
        m1 = a1 - 1; u1 = t1 - dir;
    }
    if (m1 > m0) {
        float fm = 0.5f;
        if (otherOdd && ((a0 ^ a1) & 1) != 0) {
            fm = ((float) (m0 + m1) * 0.5f - (float) a0) / (float) (a1 - a0);
            if (fm < 0.0f) fm = 0.0f; else if (fm > 1.0f) fm = 1.0f;
            if (flip) fm = 1.0f - fm;
        }
        NhFineSpan* sp = &out[n++];
        sp->q0 = (float) m0; sp->q1 = (float) m1;
        sp->u0 = u0; sp->u1 = u1;
        sp->f = fm; sp->half = 0u;
    }
    for (int32_t i = 0; i < n; i++) {
        NhFineSpan* sp = &out[i];
        float q0 = pow2K ? (sp->q0 - 0.5f - o) * invK : (sp->q0 - 0.5f - o) / k;
        float q1 = pow2K ? (sp->q1 - 0.5f - o) * invK : (sp->q1 - 0.5f - o) / k;
        float st0 = sp->u0, st1 = sp->u1;
        if (st0 > st1) {
            sp->q0 = q1; sp->q1 = q0;
            sp->u0 = (st1 - tileO) * invTile; sp->u1 = (st0 - tileO) * invTile;
        } else {
            sp->q0 = q0; sp->q1 = q1;
            sp->u0 = (st0 - tileO) * invTile; sp->u1 = (st1 - tileO) * invTile;
        }
    }
    return n;
}

static NX_HOT uint8_t nhFineEmitSpansHot(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                         C3D_Tex* tex, const NxTpagFast* tf,
                                         float tileOx, float tileOy, float invTw, float invTh,
                                         int32_t ax0, int32_t ax1, float tx0, float tx1, bool flipX,
                                         int32_t ay0, int32_t ay1, float ty0, float ty1, bool flipY,
                                         CtrColor col, bool straight, uint32_t* outQuads) {
    NhFineSpan xs[3], ys[3];
    bool oddX = ((ax0 | ax1) & 1) != 0, oddY = ((ay0 | ay1) & 1) != 0;
    int32_t nx = nhBuildNativeAxis(xs, ax0, ax1, tx0, tx1, flipX, oddY,
                                   pc->smOx, pc->smKx, pc->smInvKx, pc->smPow2X, tileOx, invTw);
    int32_t ny = nhBuildNativeAxis(ys, ay0, ay1, ty0, ty1, flipY, oddX,
                                   pc->smOy, pc->smKy, pc->smInvKy, pc->smPow2Y, tileOy, invTh);
    CtrColor c1 = straight ? col : nxPremult(col);
    CtrColor c05, c025;
    if (straight) {
        c05.r = col.r; c05.g = col.g; c05.b = col.b; c05.a = (uint8_t) ((col.a + 1u) >> 1);
        c025.r = col.r; c025.g = col.g; c025.b = col.b; c025.a = (uint8_t) ((col.a + 2u) >> 2);
    } else {
        c05.r = nhMul510(col.r, col.a); c05.g = nhMul510(col.g, col.a);
        c05.b = nhMul510(col.b, col.a); c05.a = (uint8_t) ((col.a + 1u) >> 1);
        c025.r = nhMul1020(col.r, col.a); c025.g = nhMul1020(col.g, col.a);
        c025.b = nhMul1020(col.b, col.a); c025.a = (uint8_t) ((col.a + 2u) >> 2);
    }
    uint8_t wantPremult = straight ? 0u : 1u;
    uint32_t quads = 0u;
    for (int32_t j = 0; j < ny; j++) {
        const NhFineSpan* sy = &ys[j];
        for (int32_t i = 0; i < nx; i++) {
            const NhFineSpan* sx = &xs[i];
            CtrColor cc;
            if (!sx->half && !sy->half) {
                cc = c1;
            } else if (sx->half && sy->half) {
                cc = c025;
            } else {
                float of = sx->half ? sy->f : sx->f;
                cc = (of == 0.5f) ? c05 : nhHalfColorExact(col, of, straight);
            }
            CtrVertex* v = (tf != nullptr && pc->useTpagPica)
                           ? nhFastAllocTpag(r, fx, tf, 1u, wantPremult)
                           : nxFastAllocQuad(r, fx, tex, 1u, wantPremult);
            if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
            nxWriteRect(v, sx->q0, sy->q0, sx->q1, sy->q1, sx->u0, sy->u0, sx->u1, sy->u1, cc);
            quads++;
        }
    }
    if (fx->countStats) fx->stats->fastTiles += quads;
    if (outQuads != nullptr) *outQuads = quads;
    return 0u;
}

static NX_HOT uint8_t nhFineEmitSingleTileHot(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                              C3D_Tex* tex, const NxTpagFast* tf,
                                              float tileOx, float tileOy, float invTw, float invTh,
                                              float sx0, float sy0, float sx1, float sy1,
                                              float x0, float y0, float x1, float y1,
                                              CtrColor col, bool straight, uint32_t* outQuads) {
    if (__builtin_expect(!pc->smOk, 0)) return NX_FINE_SHAPE;
    float px0 = pc->smKx * x0 + pc->smOx, px1 = pc->smKx * x1 + pc->smOx;
    float py0 = pc->smKy * y0 + pc->smOy, py1 = pc->smKy * y1 + pc->smOy;
    float tx0 = sx0, tx1 = sx1, ty0 = sy0, ty1 = sy1;
    if (px0 > px1) { float t = px0; px0 = px1; px1 = t; t = tx0; tx0 = tx1; tx1 = t; }
    if (py0 > py1) { float t = py0; py0 = py1; py1 = t; t = ty0; ty0 = ty1; ty1 = t; }
    if (__builtin_expect(fabsf((px1 - px0) - fabsf(tx1 - tx0)) > 0.01f ||
                         fabsf((py1 - py0) - fabsf(ty1 - ty0)) > 0.01f, 0))
        return NX_FINE_SHAPE;
    int32_t ax0 = nhFloorI(px0 + 0.5f), ay0 = nhFloorI(py0 + 0.5f);
    int32_t ax1 = ax0 + nhFloorI(px1 - px0 + 0.5f), ay1 = ay0 + nhFloorI(py1 - py0 + 0.5f);
    if (__builtin_expect(ax1 <= ax0 || ay1 <= ay0, 0)) return NX_FINE_SHAPE;
    if (__builtin_expect(!pc->smNative, 0)) {
        return nhEmitFullSpansCold(r, fx, pc, tex, tf, tileOx, tileOy, invTw, invTh,
                                   ax0, ax1, tx0, tx1, x0 > x1, ay0, ay1, ty0, ty1, y0 > y1,
                                   col, straight, outQuads);
    }
    if (__builtin_expect(((ax0 | ax1 | ay0 | ay1) & 1) == 0, 1)) {
        float qx0 = pc->smPow2X ? ((float) ax0 - 0.5f - pc->smOx) * pc->smInvKx : ((float) ax0 - 0.5f - pc->smOx) / pc->smKx;
        float qx1 = pc->smPow2X ? ((float) ax1 - 0.5f - pc->smOx) * pc->smInvKx : ((float) ax1 - 0.5f - pc->smOx) / pc->smKx;
        float qy0 = pc->smPow2Y ? ((float) ay0 - 0.5f - pc->smOy) * pc->smInvKy : ((float) ay0 - 0.5f - pc->smOy) / pc->smKy;
        float qy1 = pc->smPow2Y ? ((float) ay1 - 0.5f - pc->smOy) * pc->smInvKy : ((float) ay1 - 0.5f - pc->smOy) / pc->smKy;
        float u0, u1, v0, v1;
        if (tx0 > tx1) {
            float t = qx0; qx0 = qx1; qx1 = t;
            u0 = (tx1 - tileOx) * invTw; u1 = (tx0 - tileOx) * invTw;
        } else {
            u0 = (tx0 - tileOx) * invTw; u1 = (tx1 - tileOx) * invTw;
        }
        if (ty0 > ty1) {
            float t = qy0; qy0 = qy1; qy1 = t;
            v0 = (ty1 - tileOy) * invTh; v1 = (ty0 - tileOy) * invTh;
        } else {
            v0 = (ty0 - tileOy) * invTh; v1 = (ty1 - tileOy) * invTh;
        }
        uint8_t wantPremult = straight ? 0u : 1u;
        CtrColor c1 = straight ? col : nxPremult(col);
        CtrVertex* v = (tf != nullptr && pc->useTpagPica)
                       ? nhFastAllocTpag(r, fx, tf, 1u, wantPremult)
                       : nxFastAllocQuad(r, fx, tex, 1u, wantPremult);
        if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
        nxWriteRect(v, qx0, qy0, qx1, qy1, u0, v0, u1, v1, c1);
        if (fx->countStats) fx->stats->fastTiles++;
        if (outQuads != nullptr) *outQuads = 1u;
        return 0u;
    }
    return nhFineEmitSpansHot(r, fx, pc, tex, tf, tileOx, tileOy, invTw, invTh,
                              ax0, ax1, tx0, tx1, x0 > x1, ay0, ay1, ty0, ty1, y0 > y1,
                              col, straight, outQuads);
}

static NX_HOT int nhFineSpriteHot(CtrRenderer* r, NxFast* fx, NxPassCtx* pc, const NxTpagFast* tf,
                                      const NxCamPrep* cp, int32_t cid, CtrColor col,
                                      float x0, float y0, float x1, float y1) {
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    if (__builtin_expect(!pc->fineStateOk || r->smart.straight || nxPenArmed, 0))
        return pc->isGroup ? NX_FINE_GROUP : NX_FINE_OTHER;
    int32_t ti = tf->tpag;
    const TexturePageItem* tp = &pc->tpags[ti];
    if (__builtin_expect((tf->smartOn & 0x40u) == 0u, 0)) {
        if (!nhCheckInkCold(r, tp, ti)) return NX_FINE_OTHER;
    }
    if (!nxBindCamState(r, pc->d, pc->inner, fx, pc, cp, cid)) return -1;
    if (__builtin_expect((0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) ||
                         r->smart.copy != nullptr || recordingSurface(r) != nullptr, 0))
        return NX_FINE_OTHER;
    if (__builtin_expect(!nhFineHasRoom(r, NX_FINE_ROOM_VERTICES), 0)) return NX_FINE_ROOM;
    CtrTile* tile = (CtrTile*) tf->tile;
    if (__builtin_expect(tile == nullptr || !tile->valid, 0)) return NX_FINE_TILES;
    uint32_t frame = r->textures.frame;
    if (__builtin_expect(tile->lastUsedFrame != frame, 0)) {
        ((CtrPage*) tf->pg)->lastUsedFrame = frame;
        nxTouchTile(r, tile, frame);
    }
    if (__builtin_expect(pc->smUnit && r->snapItem.tpag < 0 && (tf->smartOn & 0x82u) == 0x82u &&
                         fabsf((x1 - x0) - tf->tgtW) <= 0.001f && fabsf((y1 - y0) - tf->tgtH) <= 0.001f, 1)) {
        float smOx = pc->smOx, smOy = pc->smOy;
        int32_t ax0 = (16384 - (int32_t) (16384.5f - (x0 + smOx))) & ~1;
        int32_t ay0 = (16384 - (int32_t) (16384.5f - (y0 + smOy))) & ~1;
        float qx0 = (float) ax0 - 0.5f - smOx;
        float qy0 = (float) ay0 - 0.5f - smOy;
        CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, 1u, 1u)
                                       : nhFastAllocQuadCold(r, fx, (C3D_Tex*) tf->tex, 1u, 1u);
        if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
        nxWriteRect(v, qx0, qy0, qx0 + tf->tgtW, qy0 + tf->tgtH, tf->u0, tf->v0, tf->u1, tf->v1, nxPremult(col));
        if (fx->countStats) fx->stats->fastTiles++;
        if (__builtin_expect(pc->asrStats != nullptr, 0)) { pc->asrStats->fineHotSpr++; pc->asrStats->fineHot1Q++; }
        return 0u;
    }
    CtrPage* pg = (CtrPage*) tf->pg;
    int32_t tw = pg->tileW, th = pg->tileH;
    if (__builtin_expect(tw <= 0 || th <= 0 || (tw & (tw - 1)) != 0 || (th & (th - 1)) != 0, 0)) return NX_FINE_TILES;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
    if (pc->gridOn) {
        if (__builtin_expect(r->snapItem.tpag >= 0, 0)) {
            nhGridSnapSmartCold(r, sx0, sy0, sx1, sy1, &x0, &y0, &x1, &y1);
        } else {
            nhSnapSpriteEvenHot(pc, sw, sh, &x0, &y0, &x1, &y1);
        }
    }
    uint32_t shX = (uint32_t) __builtin_ctz((uint32_t) tw);
    uint32_t shY = (uint32_t) __builtin_ctz((uint32_t) th);
    float tileOx = (float) ((int32_t) tp->sourceX & ~(tw - 1));
    float tileOy = (float) ((int32_t) tp->sourceY & ~(th - 1));
    float invTw = nhU32ToF((127u - shX) << 23);
    float invTh = nhU32ToF((127u - shY) << 23);
    uint32_t q = 0u;
    uint8_t why = nhFineEmitSingleTileHot(r, fx, pc, (C3D_Tex*) tf->tex, tf, tileOx, tileOy, invTw, invTh,
                                          sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, false, &q);
    if (__builtin_expect(why == 0u, 1)) {
        if (__builtin_expect(pc->asrStats != nullptr, 0)) {
            pc->asrStats->fineHotSpr++;
            if (q == 1u) pc->asrStats->fineHot1Q++;
        }
        return 0u;
    }
    if (why == NX_FINE_SHAPE) {
        bool isThin = false;
        why = nhFineShapeFallbackCold(r, fx, pc, (C3D_Tex*) tf->tex, tf, tileOx, tileOy,
                                      (float) tw, (float) th, invTw, invTh, (uint32_t) tp->texturePageId,
                                      sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, &isThin);
        if (why == 0u && __builtin_expect(pc->asrStats != nullptr, 0)) {
            if (isThin) pc->asrStats->fineHotThin++;
            else { pc->asrStats->fineHotSpr++; pc->asrStats->fineHot1Q++; }
        }
    }
    return why;
}

static NX_HOT int nhFineRotSpriteHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                         const NxCamPrep* cp, int32_t cid, const TexturePageItem* tp, int32_t ti,
                                         const NxTpagFast* tf, const float* px, const float* py, CtrColor col) {
    if (px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3]) {
        return nhFineSpriteHot(r, fx, pc, tf, cp, cid, col, px[0], py[0], px[1], py[2]);
    }
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    if (__builtin_expect(!pc->fineStateOk || r->smart.straight || nxPenArmed, 0))
        return pc->isGroup ? NX_FINE_GROUP : NX_FINE_OTHER;
    if (__builtin_expect((tf->smartOn & 0x40u) == 0u, 0)) {
        if (!nhCheckInkCold(r, tp, ti)) return NX_FINE_OTHER;
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return -1;
    if (__builtin_expect((0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) ||
                         r->smart.copy != nullptr || recordingSurface(r) != nullptr, 0))
        return NX_FINE_OTHER;
    if (__builtin_expect(!nhFineHasRoom(r, 7u), 0)) return NX_FINE_ROOM;
    CtrTile* tile = (CtrTile*) tf->tile;
    if (__builtin_expect(tile == nullptr || !tile->valid, 0)) return NX_FINE_TILES;
    uint32_t frame = r->textures.frame;
    if (__builtin_expect(tile->lastUsedFrame != frame, 0)) {
        ((CtrPage*) tf->pg)->lastUsedFrame = frame;
        nxTouchTile(r, tile, frame);
    }
    float gx[4], gy[4];
    if (0 <= r->boundSurface && pc->gridOn) {
        float sdx = pc->smVert ? 0.0f : -0.5f * pc->gmInvKx;
        float sdy = pc->gmY ? -0.5f * pc->gmInvKy : 0.0f;
        gx[0] = px[0] + sdx; gx[1] = px[1] + sdx; gx[2] = px[2] + sdx; gx[3] = px[3] + sdx;
        gy[0] = py[0] + sdy; gy[1] = py[1] + sdy; gy[2] = py[2] + sdy; gy[3] = py[3] + sdy;
        px = gx; py = gy;
    }
    CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, 1u, 1u)
                                   : nhFastAllocQuadCold(r, fx, (C3D_Tex*) tf->tex, 1u, 1u);
    if (__builtin_expect(v == nullptr, 0)) return NX_FINE_ROOM;
    nxWriteQuad(v, px, py, tf->u0, tf->v0, tf->u1, tf->v1, nxPremult(col));
    if (fx->countStats) fx->stats->fastTiles++;
    if (__builtin_expect(pc->asrStats != nullptr, 0)) { pc->asrStats->fineHotSpr++; pc->asrStats->fineHot1Q++; }
    return 0u;
}

static NX_COLD void nhFineBatchSlowTailCold(CtrRenderer* r, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                            const NxReplayArgs* args, const NxCmd* cmd,
                                            const float* xy, uint32_t bi, uint32_t n) {
    nxFastEnd(r, fx);
    for (; bi < n; bi++) {
        inner->drawSprite(&r->base, cmd->tpag, xy[2u * bi], xy[2u * bi + 1u], cmd->a, cmd->b, cmd->c, cmd->d, cmd->e,
                          cmd->color, cmd->h);
    }
    pc->tpagGen = nhNextTpagGen(args->tpagFast);
}

static NX_HOT bool nhFineBatchGenHot(CtrRenderer* r, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                     const NxReplayArgs* args, const NxCmd* cmd,
                                     const NxTpagFast* tf, const TexturePageItem* tp,
                                     float dx0, float dy0, float dx1, float dy1,
                                     float loX, float hiX, float loY, float hiY, CtrColor col) {
    CtrPage* pg = (CtrPage*) tf->pg;
    int32_t tw = pg->tileW, th = pg->tileH;
    if (__builtin_expect(tw <= 0 || th <= 0 || (tw & (tw - 1)) != 0 || (th & (th - 1)) != 0, 0)) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_TILES]++;
        return false;
    }
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY, sx1 = sx0 + sw, sy1 = sy0 + sh;
    uint32_t shX = (uint32_t) __builtin_ctz((uint32_t) tw);
    uint32_t shY = (uint32_t) __builtin_ctz((uint32_t) th);
    float tileOx = (float) ((int32_t) tp->sourceX & ~(tw - 1));
    float tileOy = (float) ((int32_t) tp->sourceY & ~(th - 1));
    float invTw = nhU32ToF((127u - shX) << 23);
    float invTh = nhU32ToF((127u - shY) << 23);
    bool canSnapEven = pc->gridOn && r->snapItem.tpag < 0 &&
                       (!pc->gmX || nhGridDoubled((dx1 - dx0) * pc->gmKx, sw)) &&
                       (!pc->gmY || nhGridDoubled((dy1 - dy0) * pc->gmKy, sh));
    bool needSlowSnap = pc->gridOn && r->snapItem.tpag >= 0;
    const float* xy = &args->aux[cmd->u0];
    uint32_t n = cmd->u1, emitted = 0u, oneQ = 0u;
    float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
    for (uint32_t bi = 0u; bi < n; bi++) {
        float bx = xy[2u * bi], by = xy[2u * bi + 1u];
        if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
            if (pc->cnt) args->stats->culledSprites++;
            continue;
        }
        if (__builtin_expect(!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + NX_FINE_ROOM_VERTICES > r->vertexLimit ||
                             gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize, 0)) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_ROOM]++;
            if (emitted == 0u) return false;
            nhFineBatchSlowTailCold(r, inner, fx, pc, args, cmd, xy, bi, n);
            break;
        }
        float x0 = bx + dx0, x1 = bx + dx1, y0 = by + dy0, y1 = by + dy1;
        if (canSnapEven) {
            float sdx = pc->gmX ? -nhGridExcess(pc->gmKx * x0 + pc->gmOx) * pc->gmInvKx : 0.0f;
            float sdy = pc->gmY ? -nhGridExcess(pc->gmKy * y0 + pc->gmOy) * pc->gmInvKy : 0.0f;
            x0 += sdx; x1 += sdx; y0 += sdy; y1 += sdy;
        } else if (__builtin_expect(needSlowSnap, 0)) {
            nhGridSnapSmartCold(r, sx0, sy0, sx1, sy1, &x0, &y0, &x1, &y1);
        }
        uint32_t q = 0u;
        uint8_t why = nhFineEmitSingleTileHot(r, fx, pc, (C3D_Tex*) tf->tex, tf, tileOx, tileOy, invTw, invTh,
                                              sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, false, &q);
        if (__builtin_expect(why == NX_FINE_SHAPE, 0)) {
            bool isThin = false;
            why = nhFineShapeFallbackCold(r, fx, pc, (C3D_Tex*) tf->tex, tf, tileOx, tileOy,
                                          (float) tw, (float) th, invTw, invTh, (uint32_t) tp->texturePageId,
                                          sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, &isThin);
            if (why == 0u && !isThin) q = 1u;
        }
        if (__builtin_expect(why != 0u, 0)) {
            if (pc->cnt) args->stats->fineWhy[why]++;
            if (emitted == 0u) return false;
            nhFineBatchSlowTailCold(r, inner, fx, pc, args, cmd, xy, bi, n);
            break;
        }
        if (pc->cnt) args->stats->fineFast++;
        if (q == 1u) oneQ++;
        emitted++;
    }
    if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
    if (__builtin_expect(pc->asrStats != nullptr && emitted > 0u, 0)) {
        pc->asrStats->fineHotBat += emitted;
        pc->asrStats->fineHot1Q += oneQ;
    }
    return true;
}

static NX_HOT bool nhFineBatchHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                  const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                  const NxTpagFast* tf, const TexturePageItem* tp) {
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    if (__builtin_expect(!pc->fineStateOk || r->smart.straight || nxPenArmed, 0)) {
        if (pc->cnt) args->stats->fineWhy[pc->isGroup ? NX_FINE_GROUP : NX_FINE_OTHER]++;
        return false;
    }
    if (__builtin_expect((tf->smartOn & 0x40u) == 0u, 0)) {
        if (!nhCheckInkCold(r, tp, cmd->tpag)) {
            if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
            return false;
        }
    }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    if (__builtin_expect((0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) ||
                         r->smart.copy != nullptr || recordingSurface(r) != nullptr, 0)) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
        return false;
    }
    CtrTile* tile = (CtrTile*) tf->tile;
    if (__builtin_expect(tile == nullptr || !tile->valid, 0)) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_TILES]++;
        return false;
    }
    uint32_t frame = r->textures.frame;
    if (__builtin_expect(tile->lastUsedFrame != frame, 0)) {
        ((CtrPage*) tf->pg)->lastUsedFrame = frame;
        nxTouchTile(r, tile, frame);
    }
    float dx0 = (tf->tgtX - cmd->a) * cmd->c, dy0 = (tf->tgtY - cmd->b) * cmd->d;
    float dx1 = dx0 + tf->tgtW * cmd->c, dy1 = dy0 + tf->tgtH * cmd->d;
    float loX = nxMinF(dx0, dx1), hiX = nxMaxF(dx0, dx1), loY = nxMinF(dy0, dy1), hiY = nxMaxF(dy0, dy1);
    if (__builtin_expect(pc->smUnit && r->snapItem.tpag < 0 && (tf->smartOn & 0x82u) == 0x82u &&
                         fabsf((dx1 - dx0) - tf->tgtW) <= 0.001f && fabsf((dy1 - dy0) - tf->tgtH) <= 0.001f, 1)) {
        uint32_t premRgba = nhPremultRgba(nhMakeRgba(cmd->color, cmd->h));
        const float* xy = &args->aux[cmd->u0];
        uint32_t n = cmd->u1, emitted = 0u;
        float cMinX = pc->cMinX, cMinY = pc->cMinY, cMaxX = pc->cMaxX, cMaxY = pc->cMaxY;
        float smOx = pc->smOx, smOy = pc->smOy;
        float twF = tf->tgtW, thF = tf->tgtH;
        float u0 = tf->u0, v0 = tf->v0, u1 = tf->u1, v1 = tf->v1;
        for (uint32_t bi = 0u; bi < n; bi++) {
            float bx = xy[2u * bi], by = xy[2u * bi + 1u];
            if (by + hiY <= cMinY || by + loY >= cMaxY || bx + hiX <= cMinX || bx + loX >= cMaxX) {
                if (pc->cnt) args->stats->culledSprites++;
                continue;
            }
            if (__builtin_expect(!r->inFrame || gpuCmdBuf == nullptr ||
                                 r->vertexCount + NX_FINE_ROOM_VERTICES > r->vertexLimit ||
                                 gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize, 0)) {
                goto batch_room;
            }
            int32_t ax0 = (16384 - (int32_t) (16384.5f - ((bx + dx0) + smOx))) & ~1;
            int32_t ay0 = (16384 - (int32_t) (16384.5f - ((by + dy0) + smOy))) & ~1;
            float qx0 = (float) ax0 - 0.5f - smOx;
            float qy0 = (float) ay0 - 0.5f - smOy;
            CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, 1u, 1u)
                                           : nhFastAllocQuadCold(r, fx, (C3D_Tex*) tf->tex, 1u, 1u);
            if (__builtin_expect(v == nullptr, 0)) {
            batch_room:
                if (pc->cnt) args->stats->fineWhy[NX_FINE_ROOM]++;
                if (emitted == 0u) return false;
                nhFineBatchSlowTailCold(r, inner, fx, pc, args, cmd, xy, bi, n);
                break;
            }
            nhWriteRectRgba(v, qx0, qy0, qx0 + twF, qy0 + thF, u0, v0, u1, v1, premRgba);
            if (fx->countStats) fx->stats->fastTiles++;
            if (pc->cnt) args->stats->fineFast++;
            emitted++;
        }
        if (pc->cnt) { args->stats->fastBatches++; args->stats->fastBatchQuads += emitted; }
        if (__builtin_expect(pc->asrStats != nullptr && emitted > 0u, 0)) {
            pc->asrStats->fineHotBat += emitted;
            pc->asrStats->fineHot1Q += emitted;
        }
        return true;
    }
    return nhFineBatchGenHot(r, inner, fx, pc, args, cmd, tf, tp, dx0, dy0, dx1, dy1, loX, hiX, loY, hiY,
                             nxMakeColor(cmd->color, cmd->h));
}

static NX_COLD bool nhFinePartHot(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                  const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid,
                                  const TexturePageItem* tp, int32_t ti, float rx0, float ry0, float sw, float sh,
                                  float x0, float y0, float x1, float y1, uint32_t color, float alpha) {
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    if (!pc->fineStateOk || r->smart.straight || nxPenArmed) {
        if (pc->cnt) args->stats->fineWhy[pc->isGroup ? NX_FINE_GROUP : NX_FINE_OTHER]++;
        return false;
    }
    const uint8_t* ink = r->smart.itemInk != nullptr ? r->smart.itemInk[ti] : nullptr;
    if (ink == nullptr || nxMaxF((float) ink[0], rx0) >= nxMinF((float) ink[2], rx0 + sw) ||
        nxMaxF((float) ink[1], ry0) >= nxMinF((float) ink[3], ry0 + sh)) {
        if (pc->cnt) args->stats->fineWhy[NX_FINE_OTHER]++;
        return false;
    }
    CtrPage* pg = &r->textures.pages[tp->texturePageId];
    if (!pg->layoutKnown || pg->tiles == nullptr) return false;
    int32_t tw = pg->tileW, th = pg->tileH;
    if (tw <= 0 || th <= 0 || (tw & (tw - 1)) != 0 || (th & (th - 1)) != 0) return false;
    uint32_t shX = (uint32_t) __builtin_ctz((uint32_t) tw);
    uint32_t shY = (uint32_t) __builtin_ctz((uint32_t) th);
    float invTw = nhU32ToF((127u - shX) << 23);
    float invTh = nhU32ToF((127u - shY) << 23);
    float sx0 = (float) tp->sourceX + rx0, sy0 = (float) tp->sourceY + ry0;
    float sx1 = sx0 + sw, sy1 = sy0 + sh;
    int32_t tx0 = (int32_t) (sx0 * invTw), tx1 = (int32_t) ((sx1 - 0.001f) * invTw);
    int32_t ty0 = (int32_t) (sy0 * invTh), ty1 = (int32_t) ((sy1 - 0.001f) * invTh);
    if (tx0 < 0 || ty0 < 0 || tx0 != tx1 || ty0 != ty1 || tx0 >= pg->tilesX || ty0 >= pg->tilesY) return false;
    CtrTile* tile = &pg->tiles[ty0 * pg->tilesX + tx0];
    if (!tile->valid) return tile->format == CTR_TILE_EMPTY;
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    if ((0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version == r->surfaces[r->boundSurface].version) ||
        r->smart.copy != nullptr || recordingSurface(r) != nullptr) return false;
    if (!r->inFrame || gpuCmdBuf == nullptr || r->vertexCount + NX_FINE_ROOM_VERTICES > r->vertexLimit ||
        gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize) return false;
    uint32_t frame = r->textures.frame;
    if (tile->lastUsedFrame != frame) { pg->lastUsedFrame = frame; nxTouchTile(r, tile, frame); }
    C3D_Tex* tex = CtrTextures_drawTex(tile);
    float tileOx = (float) (tx0 * tw), tileOy = (float) (ty0 * th);
    if (pc->gridOn) {
        if (r->snapItem.tpag >= 0) {
            nhGridSnapSmartCold(r, sx0, sy0, sx1, sy1, &x0, &y0, &x1, &y1);
        } else {
            nhSnapSpriteEvenHot(pc, sw, sh, &x0, &y0, &x1, &y1);
        }
    }
    CtrColor col = nxMakeColor(color, alpha);
    uint32_t q = 0u;
    uint8_t why = nhFineEmitSingleTileHot(r, fx, pc, tex, nullptr, tileOx, tileOy, invTw, invTh,
                                          sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, false, &q);
    if (why == 0u) {
        if (pc->cnt) { args->stats->fastParts++; args->stats->fineFast++; }
        if (pc->asrStats != nullptr) { pc->asrStats->fineHotPart++; if (q == 1u) pc->asrStats->fineHot1Q++; }
        return true;
    }
    if (why == NX_FINE_SHAPE) {
        bool isThin = false;
        why = nhFineShapeFallbackCold(r, fx, pc, tex, nullptr, tileOx, tileOy,
                                      (float) tw, (float) th, invTw, invTh, (uint32_t) tp->texturePageId,
                                      sx0, sy0, sx1, sy1, x0, y0, x1, y1, col, &isThin);
        if (why == 0u) {
            if (pc->cnt) { args->stats->fastParts++; args->stats->fineFast++; }
            if (pc->asrStats != nullptr) {
                if (isThin) pc->asrStats->fineHotThin++;
                else { pc->asrStats->fineHotPart++; pc->asrStats->fineHot1Q++; }
            }
            return true;
        }
    }
    if (pc->cnt) args->stats->fineWhy[why]++;
    return false;
}

// Returns: 0 = plain, 1 = linear+premult (NH_FAST_SMART_A, lab ablation), 2 = as the stock smart path draws it
// (NX_FAST_SMART, clean items: nxFineSprite), 3 = as the stock smart path draws it from the item's blackened copy
// (NX_FAST_SMART with NH_ASR_FINE_BLACKEN, ITEM_BLACKEN items: nhFineBlackenSprite), -1 = fallback to inner->drawSprite
// (ZERO FDIVS!).
NX_INL int nxCheckSmartFineFast(const NxTpagFast* tf, const NxPassCtx* pc, const NxReplayArgs* args,
                                float xs, float ys) {
    float scx = fabsf(xs) * tf->fineScaleX * args->icx;
    float scy = fabsf(ys) * tf->fineScaleY * args->icy;
    if (scx < SMART_FINE_SIDE || scy < SMART_FINE_SIDE) {
        if (pc->wantSt->blendMode != bm_normal) return 0;
        if (pc->fastSmart) {
            if ((tf->sst & ITEM_CLEAN) != 0) return 2;
            if (pc->fineBlack && (tf->sst & ITEM_BLACKEN) != 0) return 3;
        }
        if (!pc->fastSmartAll) {
            if (pc->cnt) args->stats->fallFine++;
            return -1;
        }
        return 1;
    }
    return 0;
}

static NX_COLD bool nhReplayRotMulti(CtrRenderer* r, NxFast* fx, const NxPassCtx* pc,
                                     const NxReplayArgs* args, const TexturePageItem* tpags,
                                     int32_t ti, NxTpagFast* tf, const float* px, const float* py,
                                     uint8_t wantLin, uint8_t wantPremult, CtrColor col) {
    const TexturePageItem* tp = &tpags[ti];
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    if (nxEmitTilesOutlined(r, fx, (CtrPage*) tf->pg, (float) tp->sourceX, (float) tp->sourceY,
                            (float) (tp->sourceX + tp->sourceWidth), (float) (tp->sourceY + tp->sourceHeight),
                            false, px, py, 0.0f, 0.0f, 0.0f, 0.0f, wantLin, wantPremult, col,
                            pc->cMinX, pc->cMinY + gy, pc->cMaxX, pc->cMaxY + gy)) {
        if (pc->cnt) args->stats->fastSprites++;
        return true;
    }
    tf->tpag = -1;
    if (pc->cnt) args->stats->fallTile++;
    return false;
}

static NX_COLD int nhReplaySprSpecial(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                      NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                      const NxCamPrep* cp, int32_t cid, const TexturePageItem* tpags,
                                      int32_t ti, NxTpagFast* tf, const NxCmd* cmd,
                                      float xs, float ys, float x0, float y0, float x1, float y1,
                                      float alpha, uint8_t wantLin, uint8_t wantPremult) {
    (void) xs; (void) ys; (void) cmd;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    if (pc->spriteSnap && (tf->smartOn & 0x1Cu) != 0u) {
        if ((tf->smartOn & 0x10u) != 0u && nhNeedsSmalltextSprite(ti)) return -1;
        if ((tf->smartOn & 0x0Cu) != 0u) {
            if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return 1;
            float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
            int pgr = nhEmitPixgrid(r, fx, pc, args, tpags, ti, tf, cmd->a, cmd->b, cmd->c, cmd->d,
                                    xs, ys, cmd->color, alpha, wantLin, wantPremult, gy);
            if (pgr != 0) return pgr;
        }
    }
#endif
    if (pc->symCheck && wantLin == 0 && wantPremult == 0 && (tf->symPlain & 1u) == 0u) {
        uint16_t sstSym = r->symState != nullptr ? r->symState[ti] : 0u;
        if (sstSym == SYM_STATE_PLAIN) {
            tf->symPlain |= 1u;
        } else if (!pc->spriteSnap) {
            if (pc->cnt) args->stats->fallSym++;
            return -1;
        } else if (nxBindCamState(r, d, inner, fx, pc, cp, cid)) {
            float symSw = (tf->smartOn & 2u) != 0u ? tf->tgtW : (float) tpags[ti].sourceWidth;
            if (pc->gridOn && pc->gridPick && pc->gmX &&
                fabsf(fabsf((x1 - x0) * pc->gmKx) - symSw) <= 0.001f) {
                if (sstSym >= 2u) {
                    float ry0 = y0, ry1 = y1;
                    if (pc->isGroup && pc->grpShiftY != 0.0f) { ry0 += pc->grpShiftY; ry1 += pc->grpShiftY; }
                    int sr = nhTryEmitSymSprite(r, d, inner, fx, pc, args, cp, cid, &tpags[ti], sstSym,
                                                x0, ry0, x1, ry1, cmd->color, alpha);
                    if (sr > 0) return 1;
                    if (sr < 0) { if (pc->cnt) args->stats->fallSym++; return -1; }
                } else {
                    if (pc->cnt) args->stats->fallSym++;
                    return -1;
                }
            }
        } else {
            return 1;
        }
    }
    return 0;
}

static NX_COLD bool nhReplaySprMulti(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                     NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                     const NxCamPrep* cp, int32_t cid, const TexturePageItem* tpags,
                                     int32_t ti, NxTpagFast* tf, const NxCmd* cmd,
                                     float xs, float ys, float x0, float y0, float x1, float y1,
                                     float alpha, uint8_t wantLin, uint8_t wantPremult) {
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    // On the PC's lattice a nearest multi-tile draw at a scale off whole texels puts each tile seam where the PC's
    // raster does (g20origRegionTiles' parts, an edge at gridPcBoundary), which this emitter's interpolated seam does
    // not: G47's spr_target at xscale 0.82 sampled crop 247 for the PC's 246 at the 512-px seam (x=147). Declined
    // before any tile, so the slow op draws it per draw (ctrDrawSprite -> emitPageRegionVisible -> g20origRegionTiles).
    if (pc->gridLattice && wantLin == 0u &&
        (xs != (float) (int32_t) xs || ys != (float) (int32_t) ys)) return false;
    float gy = pc->isGroup ? pc->grpShiftY : 0.0f;
    float my0 = y0 + gy, my1 = y1 + gy;
    if (nhReplayWantsBoxedge(cmd, pc->spriteSnap, xs, ys, alpha, pc->wantSt->blendMode, tf->smartOn))
        nhApplyBoxedge(r, &tpags[ti], cmd->c, cmd->d, &xs, &ys, &x0, &my0, &x1, &my1);
    if (pc->spriteSnap && pc->gridOn) {
        nhSnapSpriteRect(pc, tpags, ti, tf, xs, ys, &x0, &my0, &x1, &my1, wantPremult != 0u);
    }
    CtrColor col = nxMakeColor(cmd->color, alpha);
    if (wantPremult) col = nxPremult(col);
    const TexturePageItem* tp = &tpags[ti];
    float dummy[4];
    dummy[0] = dummy[1] = dummy[2] = dummy[3] = 0.0f;
    if (nxEmitTilesOutlined(r, fx, (CtrPage*) tf->pg, (float) tp->sourceX, (float) tp->sourceY,
                            (float) (tp->sourceX + tp->sourceWidth), (float) (tp->sourceY + tp->sourceHeight),
                            true, dummy, dummy, x0, my0, x1, my1, wantLin, wantPremult, col,
                            pc->cMinX, pc->cMinY + gy, pc->cMaxX, pc->cMaxY + gy)) {
        if (pc->cnt) args->stats->fastSprites++;
        return true;
    }
    tf->tpag = -1;
    return false;
}

// R8 specializes the R3 emitter, not its admission. TPAG V2 has already validated and touched this replay epoch's
// single tile. Check live pen/snap and ring room before the allocator can open, flush, or wrap the batch.
NX_INL bool nhFineInlineReady(CtrRenderer* r, const NxPassCtx* pc, const NxTpagFast* tf,
                              int32_t cid, uint32_t vertices) {
    const uint32_t mask = NH_R3_FINE_HOT | NH_R8_FINE_INL;
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    return (pc->asrMask & mask) == mask && pc->tpagV2 && tf->mode == 1u && (tf->smartOn & 0x40u) != 0u &&
           !pc->stateDirty && pc->curCamId == cid && pc->fineStateOk && pc->smUnit &&
           !r->smart.straight && !nxPenArmed && r->snapItem.tpag < 0 && r->smart.copy == nullptr &&
           0 <= r->boundSurface && r->surfaces[r->boundSurface].pattern.version != r->surfaces[r->boundSurface].version &&
           nhFineHasRoom(r, vertices) && recordingSurface(r) == nullptr;
}

NX_INL uint8_t nhFineInlineRect(CtrRenderer* r, const NxPassCtx* pc, const NxTpagFast* tf, int32_t cid,
                                float* x0, float* y0, float* x1, float* y1) {
    if (!nhFineInlineReady(r, pc, tf, cid, NX_FINE_ROOM_VERTICES) || (tf->smartOn & 2u) == 0u) return 0u;
    float w = *x1 - *x0, h = *y1 - *y0, ox = pc->smOx, oy = pc->smOy;
    if ((tf->smartOn & 0x80u) != 0u && fabsf(w - tf->tgtW) <= 0.001f && fabsf(h - tf->tgtH) <= 0.001f) {
        int32_t ax0 = (16384 - (int32_t) (16384.5f - (*x0 + ox))) & ~1;
        int32_t ay0 = (16384 - (int32_t) (16384.5f - (*y0 + oy))) & ~1;
        *x0 = (float) ax0 - 0.5f - ox;
        *y0 = (float) ay0 - 0.5f - oy;
        *x1 = *x0 + tf->tgtW;
        *y1 = *y0 + tf->tgtH;
        return 1u;
    }
    if ((tf->symPlain & 2u) == 0u) return 0u;
    const CtrPage* pg = (const CtrPage*) tf->pg;
    int32_t tw = pg->tileW, th = pg->tileH;
    if (tw <= 0 || th <= 0 || (tw & (tw - 1)) != 0 || (th & (th - 1)) != 0) return 0u;
    // R3's half-texel fallback is exact only when its grid snap won't apply and its shape test refuses. Test the
    // rounded edges R3 uses (including the Smart offset), not an interval around the nominal scale.
    if (nhGridDoubled(w, tf->tgtW) && nhGridDoubled(h, tf->tgtH)) return 0u;
    if (!(fabsf(fabsf((*x1 + ox) - (*x0 + ox)) - tf->tgtW) > 0.01f ||
          fabsf(fabsf((*y1 + oy) - (*y0 + oy)) - tf->tgtH) > 0.01f)) return 0u;
    float dx = pc->smVert ? 0.0f : -0.5f * pc->gmInvKx, dy = -0.5f * pc->gmInvKy;
    *x0 += dx; *x1 += dx; *y0 += dy; *y1 += dy;
    return 2u;
}

NX_INL bool nhFineInlineRot(CtrRenderer* r, const NxPassCtx* pc, const NxTpagFast* tf, int32_t cid, float* px, float* py) {
    if (!nhFineInlineReady(r, pc, tf, cid, 7u) ||
        (px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3])) return false;
    float dx = pc->smVert ? 0.0f : -0.5f * pc->gmInvKx, dy = -0.5f * pc->gmInvKy;
    for (uint32_t i = 0u; i < 4u; i++) { px[i] += dx; py[i] += dy; }
    return true;
}

static NX_HOT bool nxReplayRotSprite(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                     NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                     const NxCamPrep* cp, int32_t cid, const NxCmd* cmd,
                                     uint32_t cmdIdx, const TexturePageItem* tpags, NxTpagFast* tf) {
    float lx0 = tf->tgtX - cmd->c, ly0 = tf->tgtY - cmd->d;
    float lx1 = lx0 + tf->tgtW, ly1 = ly0 + tf->tgtH;
    float xs = cmd->e, ys = cmd->f;
    float cs, sn;
    nxSinCos(cmd->g, &cs, &sn);
    float m0 = cs * xs, m1 = sn * xs, m4 = -sn * ys, m5 = cs * ys;
    float bx = cmd->a, by = cmd->b;
    float x0m0 = lx0 * m0, x1m0 = lx1 * m0, x0m1 = lx0 * m1, x1m1 = lx1 * m1;
    float y0m4 = ly0 * m4, y1m4 = ly1 * m4, y0m5 = ly0 * m5, y1m5 = ly1 * m5;
    float px[4], py[4];
    px[0] = bx + x0m0 + y0m4; py[0] = by + x0m1 + y0m5;
    px[1] = bx + x1m0 + y0m4; py[1] = by + x1m1 + y0m5;
    px[2] = bx + x1m0 + y1m4; py[2] = by + x1m1 + y1m5;
    px[3] = bx + x0m0 + y1m4; py[3] = by + x0m1 + y1m5;
    float mnY = nxMinF(nxMinF(py[0], py[1]), nxMinF(py[2], py[3]));
    float mxY = nxMaxF(nxMaxF(py[0], py[1]), nxMaxF(py[2], py[3]));
    float mnX = nxMinF(nxMinF(px[0], px[1]), nxMinF(px[2], px[3]));
    float mxX = nxMaxF(nxMaxF(px[0], px[1]), nxMaxF(px[2], px[3]));
    if (__builtin_expect(pc->panel == 0u && pc->botSkip != nullptr, 0)) {
        if (mxY <= pc->botMinY || mnY >= pc->botMaxY || mxX <= pc->botMinX || mnX >= pc->botMaxX) {
            pc->botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
        }
    }
    if (mxY <= cp->minY || mnY >= cp->maxY || mxX <= cp->minX || mnX >= cp->maxX) {
        if (pc->cnt) args->stats->culledSprites++;
        return true;
    }
    if (__builtin_expect(pc->tpagV2 && tf->validGen != pc->tpagGen, 0)) {
        if (!nhValidateTpag(r, tpags, r->textures.pageCount, r->smart.active, r->smart.itemState,
                            cmd->tpag, tf, pc->tpagGen, pc->prof)) return false;
    }
    uint8_t wantLin = pc->wantSt->texFilter ? 1u : 0u;
    uint8_t wantPremult = 0u;
    bool fineRotInl = false;
    if (r->smart.active) {
        if (__builtin_expect(tf->sst == 0, 0)) { tf->tpag = -1; if (pc->cnt) args->stats->fallSmart++; return false; }
        if ((tf->sst & ITEM_FINE) != 0) {
            int sf = nxCheckSmartFineFast(tf, pc, args, xs, ys);
            if (sf < 0) return false;
            if (sf > 1) {
                if (__builtin_expect(sf == 2 && nhFineInlineRot(r, pc, tf, cid, px, py), 1)) {
                    wantLin = 1u; wantPremult = 1u; fineRotInl = true;
                    goto emit_rot_quad;
                }
                CtrColor col = nxMakeColor(cmd->color, cmd->h);
                const float* fpx = px;
                const float* fpy = py;
                float mpx[4], mpy[4];
                if (sf == 2 && (pc->asrMask & NH_ASR_SPLIT_MULTI) != 0u && tf->mode == 2u) {
                    // the multi-tile route places as ctrDrawSprite's VFP order does (the row offsets added first)
                    float bx0 = bx + y0m4, bx1 = bx + y1m4;
                    float by0 = by + y0m5, by1 = by + y1m5;
                    SEAM_PIN(bx0); SEAM_PIN(bx1); SEAM_PIN(by0); SEAM_PIN(by1);
                    mpx[0] = bx0 + x0m0; mpy[0] = by0 + x0m1;
                    mpx[1] = bx0 + x1m0; mpy[1] = by0 + x1m1;
                    mpx[2] = bx1 + x1m0; mpy[2] = by1 + x1m1;
                    mpx[3] = bx1 + x0m0; mpy[3] = by1 + x0m1;
                    fpx = mpx; fpy = mpy;
                }
                return nhReplayFineSprite(r, d, inner, fx, pc, cp, cid, &tpags[cmd->tpag], cmd->tpag, tf, fpx, fpy, col, sf);
            }
            if (sf > 0) { wantLin = 1u; wantPremult = 1u; }
        }
    }
    if (tf->mode == 3u) { if (pc->cnt) args->stats->fastSprites++; return true; }
    if (tf->mode == 0u) { tf->tpag = -1; if (pc->cnt) args->stats->fallTile++; return false; }
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    if (__builtin_expect(pc->isGroup && pc->grpShiftY != 0.0f, 0)) {
        float sy = pc->grpShiftY;
        py[0] += sy; py[1] += sy; py[2] += sy; py[3] += sy;
    }
    if (__builtin_expect(pc->spriteSnap && pc->gridOn &&
                         nxFloatBits(px[0]) == nxFloatBits(px[3]) && nxFloatBits(py[0]) == nxFloatBits(py[1]), 0)) {
        float sx0 = px[0], sy0 = py[0], sx1 = px[1], sy1 = py[2];
        nhSnapSpriteRect(pc, tpags, cmd->tpag, tf, xs, ys, &sx0, &sy0, &sx1, &sy1, wantPremult != 0u);
        px[0] = px[3] = sx0; px[1] = px[2] = sx1;
        py[0] = py[1] = sy0; py[2] = py[3] = sy1;
    }
emit_rot_quad:;
    CtrColor col = nxMakeColor(cmd->color, cmd->h);
    if (wantPremult) col = nxPremult(col);
    if (tf->mode == 1u) {
        CtrVertex* v = pc->useTpagPica ? nhFastAllocTpag(r, fx, tf, wantLin, wantPremult)
                                       : nhFastAllocQuadCold(r, fx, (C3D_Tex*) tf->tex, wantLin, wantPremult);
        if (__builtin_expect(v == nullptr, 0)) return false;
        nxWriteQuad(v, px, py, tf->u0, tf->v0, tf->u1, tf->v1, col);
        if (pc->cnt) {
            args->stats->fastTiles++; args->stats->fastSprites++;
            if (fineRotInl) args->stats->fineFast++;
        }
        if (__builtin_expect(fineRotInl && pc->asrStats != nullptr, 0)) {
            pc->asrStats->fineHotSpr++;
            pc->asrStats->fineHot1Q++;
            pc->asrStats->fineInlineRot++;
        }
        return true;
    }
    return nhReplayRotMulti(r, fx, pc, args, tpags, cmd->tpag, tf, px, py, wantLin, wantPremult, col);
}

#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
// A battle button smalltext draws from its atlas (NX_SPRITE_ART, nxAdmitS), under this camera's put: the quad
// Smalltext_artDraw would draw there (Smalltext_artQuad), as Smalltext_drawTexture draws it (two drawing units a
// texel, the even grid move, makeColor's rounded alpha), in the pass's batch with the stock state's filter. False
// for the slow op, which re-enters Smalltext_artDraw: a group or logical pass, frame skip, or a view the atlas
// does not take (smalltext then hands the draw on to the terminal).
static NX_COLD bool nhReplayArt(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                const NxReplayArgs* args, const NxCamPrep* cp, int32_t cid, const NxCmd* cmd) {
    if (pc->fixedCam || r->skip.active) return false; // (fixedCam: a group or logical pass)
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return true;
    float q[6];
    uint32_t tint;
    C3D_Tex* tex = Smalltext_artQuad(&r->base, cmd->tpag, cmd->a, cmd->b, cmd->c, cmd->d, cmd->e, cmd->f, cmd->g, cmd->color, q, &tint);
    if (tex == nullptr) return false;
    float sw = q[2], sh = q[3];
    float px[4] = { q[4], q[4] + 2.0f * sw, q[4] + 2.0f * sw, q[4] };
    float py[4] = { q[5], q[5], q[5] + 2.0f * sh, q[5] + 2.0f * sh };
    float gx[4], gy[4];
    if (gridSnapKept(r, px, py, sw, sh, gx, gy)) {
        memcpy(px, gx, sizeof(px));
        memcpy(py, gy, sizeof(py));
    }
    CtrVertex* v = nxFastAllocQuad(r, fx, tex, pc->wantSt->texFilter ? 1u : 0u, 0u);
    if (__builtin_expect(v == nullptr, 0)) return false;
    float tw = (float) tex->width, th = (float) tex->height;
    nxWriteQuad(v, px, py, q[0] / tw, q[1] / th, (q[0] + sw) / tw, (q[1] + sh) / th, makeColor(tint, cmd->h));
    if (pc->cnt) args->stats->fastSprites++;
    return true;
}
#endif

#ifdef ENABLE_WAD16
static NX_HOT float nhSnapGridEdge(float k, float o, float invK, float a) {
    return gridPcFillEdge(k, o, invK, a);
}
#endif

static NX_HOT bool nxReplayRectFast(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                    NxFast* fx, NxPassCtx* pc, const NxReplayArgs* args,
                                    const NxCamPrep* cp, int32_t cid, const NxCmd* cmd, uint32_t cmdIdx) {
    if (cmd->h <= 0.0f) {
        if (pc->panel == 0u && pc->botSkip != nullptr) pc->botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
        return true;
    }
    float x0 = cmd->a, y0 = cmd->b, x1 = cmd->c + 1.0f, y1 = cmd->d + 1.0f;
    float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
    float mnX = x0 < x1 ? x0 : x1, mxX = x0 < x1 ? x1 : x0;
    if (__builtin_expect(pc->panel == 0u && pc->botSkip != nullptr, 0)) {
        if (mxY <= pc->botMinY || mnY >= pc->botMaxY || mxX <= pc->botMinX || mnX >= pc->botMaxX) {
            pc->botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
        }
    }
    if (mxY <= cp->minY || mnY >= cp->maxY || mxX <= cp->minX || mnX >= cp->maxX) return true;
    int32_t bindCid = cid;
    const DpPut* bindPut = nhPickPutIn(cp, args, cmd, &bindCid);
    if (!nxBindCamStatePutFast(r, d, inner, fx, pc, cp, bindPut, bindCid)) return true;
    float syOff = pc->isGroup ? pc->grpShiftY : 0.0f;
    float ry0 = y0 + syOff, ry1 = y1 + syOff;
#ifdef ENABLE_WAD16
    if (pc->spriteSnap && pc->gridLattice) {
        if (pc->gmX) {
            x0 = nhSnapGridEdge(pc->gmKx, pc->gmOx, pc->gmInvKx, x0);
            x1 = nhSnapGridEdge(pc->gmKx, pc->gmOx, pc->gmInvKx, x1);
        }
        if (pc->gmY) {
            ry0 = nhSnapGridEdge(pc->gmKy, pc->gmOy, pc->gmInvKy, ry0);
            ry1 = nhSnapGridEdge(pc->gmKy, pc->gmOy, pc->gmInvKy, ry1);
        }
    }
#endif
    CtrVertex* v = nhFastAllocWhite(r, fx);
    if (v == nullptr) return false;
    nxWriteRect(v, x0, ry0, x1, ry1, 0.5f, 0.5f, 0.5f, 0.5f, nxMakeColor(cmd->color, cmd->h));
    if (pc->cnt) args->stats->fastRects++;
    return true;
}

// Drop the left padding only where the fill, view and clip all start at the room's left edge. The caller keeps the
// world stable and every put at its corner. Prove the same unturned native 1:1 map for the cull box, GPU and PC grid.
// At x=0 the grid's k=2, o=0 moves the fill edge to x=-0.25 (gridPcFillEdge); nativeOffset then puts it on the
// viewport's left edge, or 0.25 pixel in without the grid. Both hold the first centre at 0.5. The other three
// edges still have the stock 3-pixel pad, allowing for snapping (less than one pixel), nativeOffset and rounding.
// Bound the terms before cancellation: |vertex| <= 16384 at a scale of at most 1/120, clip-space translation < 10.
// Even truncating to float24 at each operand, product and sum stays within 0.01 NDC (< 1.6 native pixels), well
// inside that pad. The relaxed edge uses only x=0 or -0.25 and operands of magnitude at most one.
static NX_COLD bool nhRectPaintsClip(const CtrRenderer* r, const NxReplayArgs* args, const NxCamPrep* cp,
                                    float lx, float ly, float hx, float hy) {
    float vy = args->viewY;
    if (lx != 0.0f || args->viewX != 0.0f || args->cx != 1.0f || args->cy != 1.0f ||
        !(vy >= 0.0f && vy <= 1024.0f) || vy != (float) (int32_t) vy ||
        cp->put.clip[0] != cp->put.tx + cp->put.ox ||
        !(hx >= cp->maxX && ly <= cp->minY && hy >= cp->maxY && hx <= 16384.0f && ly >= -16384.0f && hy <= 16384.0f))
        return false;
    const CtrSurface* app = bsApp((CtrRenderer*) r);
    const DpState* d = dpState;
    CtrRect scissor;
    if (app == nullptr || app->width != 640 || app->height != 480 || r->boundSurface != r->base.runner->applicationSurfaceId ||
        r->viewport.x != 0 || r->viewport.y != 0 || r->viewport.w != 640 || r->viewport.h != 480 ||
        dpGameScissor(r, r->scissorEnabled, r->scissor, &scissor) || d->moved || d->vol > 1u ||
        (r->edgeCut.live && (r->edgeCut.ax != 1.0f || r->edgeCut.ay != 1.0f))) return false;
    const C3D_Mtx* game = &r->projection;
    return r->gameProjection && r->m0bEngineProjectionKnown && m0bSameProjection(game, &r->m0bEngineProjection) &&
           game->r[0].x == 1.0f / 160.0f && game->r[0].y == 0.0f && game->r[0].z == 0.0f && game->r[0].w == -1.0f &&
           game->r[1].x == 0.0f && game->r[1].y == -1.0f / 120.0f && game->r[1].z == 0.0f &&
           game->r[1].w == (vy + 120.0f) * (1.0f / 120.0f) &&
           game->r[3].x == 0.0f && game->r[3].y == 0.0f && game->r[3].z == 0.0f && game->r[3].w == 1.0f;
}

// Ultra-slim L1I-resident replay loop: only upright 1-tile cached-TPAG NX_OP_SPRITE stays inline!
// Exact backward occlusion finder (called ONLY when args->hasOpaqueCover != 0, zero cost on normal frames!).
// Returns loop index of the latest opaque normal-blend full-cover FILL_PANEL/RECT whose camera clip contains
// the union clip of all earlier draws on `panel`. Skips occluded CPU replay & GPU fillrate
// (e.g. Asriel t14 Hyper Goner 82 background strips under its whole-screen opaque black fill!).
static NX_COLD uint32_t nhFindOpaqueCover(const CtrRenderer* r, const NxReplayArgs* args, uint32_t panel,
                                          const NxCamPrep* baseCams, uint32_t baseCount, uint8_t panelCamMask,
                                          const NxCamPrep* extraPreps, const uint16_t* bucket, uint32_t loopN) {
    const NxCmd* cmds = args->cmds;
    NxGpuState sim = *args->initState;
    const uint8_t panelBit = (uint8_t) (1u << panel);
    int16_t clip[4];
    bool fillOk = CtrNeonX_panelClip(&r->base, panel, clip);
    bool haveUnion = false;
    int32_t uX0 = 10000, uY0 = 10000, uX1 = -10000, uY1 = -10000;
    uint32_t best = 0u;
    // A rectangle that holds its camera's clip but not the view 3 pixels past it (a view at a room's edge) covers only
    // when every draw before it is a plain draw whose skipped replay changes nothing but pixels, through cameras with
    // no alternate put (whose put may show other rows: nxPrepCam) put at their corner, the slice has no G95 marks
    // (receipts read), and the world matrix stays the one in force now up to the cover: the cover is measured through
    // the projection as it stands, and the camera bind the skipped draws would have made loads its grid under it.
    bool plainBefore = args->retireN == 0u && memcmp(args->initState->world.m, r->base.gmlMatrices[MATRIX_WORLD].m, 64) == 0;
    for (uint32_t li = 0; li < loopN; li++) {
        uint32_t ci = bucket != nullptr ? (uint32_t) bucket[li] : li;
        const NxCmd* c = &cmds[ci];
        uint8_t op = c->op;
        if (op >= NX_OP_STATE_FIRST) {
            if (op == NX_OP_BLEND_MODE || op == NX_OP_BLEND_EXT) nxBlendCommand(&sim, c);
            else if (op == NX_OP_BLEND_ENABLE) { sim.blendEnable = c->flags != 0; }
            else if (op == NX_OP_ALPHA_TEST) { sim.alphaTestEnable = c->flags != 0; }
            else if (op == NX_OP_COLOR_WRITE) { sim.colorWriteMask = c->flags; }
            else if (op == NX_OP_FOG) { sim.fogEnable = c->flags != 0; }
            else if (op == NX_OP_MATRIX) {
                if (c->tpag != MATRIX_WORLD) return best;
                sim.plainWorld = CtrNeonX_isPlainMatrix(&args->aux[c->u0]);
                if (memcmp(&args->aux[c->u0], args->initState->world.m, 64) != 0) plainBefore = false;
            }
            continue;
        }
        // Unlike the preceding pure geometry, text can affect later text
        // placement even where every pixel it emits is overwritten.
        if (op == NX_OP_TEXT || op == NX_OP_TEXT_COLOR) return best;
        if (!(op == NX_OP_TRIFAN || op == NX_OP_TILE_RUN || op == NX_OP_RECT || op == NX_OP_FILL_PANEL ||
              op == NX_OP_SPRITE_PART || op == NX_OP_PLAIN_BATCH ||
              (op == NX_OP_SPRITE && (c->flags & NX_SPRITE_TERMINAL) == 0u))) plainBefore = false;
        uint8_t cm = c->mask;
        bool stateOpaque = sim.plainWorld && sim.blendEnable && sim.blendMode == bm_normal &&
                           !sim.fogEnable && !sim.alphaTestEnable && sim.colorWriteMask == 0x0Fu;
        if (op == NX_OP_FILL_PANEL) {
            if ((cm & panelBit) == 0u) continue;
            if (!fillOk) return best;
            const int32_t fc0 = clip[0], fc1 = clip[1], fc2 = clip[2], fc3 = clip[3];
            if (haveUnion && c->h >= 1.0f && stateOpaque &&
                fc0 <= uX0 && fc1 <= uY0 && fc2 >= uX1 && fc3 >= uY1) {
                best = li;
            }
            if (!haveUnion) { uX0 = fc0; uY0 = fc1; uX1 = fc2; uY1 = fc3; haveUnion = true; }
            else {
                if (fc0 < uX0) uX0 = fc0;
                if (fc1 < uY0) uY0 = fc1;
                if (fc2 > uX1) uX1 = fc2;
                if (fc3 > uY1) uY1 = fc3;
            }
            continue;
        }
        const NxCamPrep* covCp = nullptr;
        uint32_t covCnt = 0u;
        if ((cm & 0x80u) == 0u) {
            uint8_t hit = cm & panelCamMask;
            if (hit == 0u) continue;
            for (uint32_t k = 0; k < baseCount; k++) {
                if ((hit >> k & 1u) == 0u) continue;
                const NxCamPrep* cp = &baseCams[k];
                if (!cp->ok) return best;
                if (cp->putInIdx != 0xFFu || cp->put.how != DP_HOW_CORNER) plainBefore = false;
                covCp = cp; covCnt++;
                int32_t x0 = cp->put.clip[0], y0 = cp->put.clip[1], x1 = cp->put.clip[2], y1 = cp->put.clip[3];
                if (!haveUnion) { uX0 = x0; uY0 = y0; uX1 = x1; uY1 = y1; haveUnion = true; }
                else {
                    if (x0 < uX0) uX0 = x0;
                    if (y0 < uY0) uY0 = y0;
                    if (x1 > uX1) uX1 = x1;
                    if (y1 > uY1) uY1 = y1;
                }
            }
        } else {
            const NxCustomSet* cs = &args->customSets[c->customIdx];
            bool any = false;
            for (uint32_t k = 0; k < cs->count; k++) {
                uint32_t ei = (uint32_t) cs->first + k;
                if (ei >= args->extraCamN) return best;
                const NxCamPrep* cp = &extraPreps[ei];
                if (cp->panel != panel) continue;
                if (!cp->ok) return best;
                if (cp->putInIdx != 0xFFu || cp->put.how != DP_HOW_CORNER) plainBefore = false;
                any = true; covCp = cp; covCnt++;
                int32_t x0 = cp->put.clip[0], y0 = cp->put.clip[1], x1 = cp->put.clip[2], y1 = cp->put.clip[3];
                if (!haveUnion) { uX0 = x0; uY0 = y0; uX1 = x1; uY1 = y1; haveUnion = true; }
                else {
                    if (x0 < uX0) uX0 = x0;
                    if (y0 < uY0) uY0 = y0;
                    if (x1 > uX1) uX1 = x1;
                    if (y1 > uY1) uY1 = y1;
                }
            }
            if (!any) continue;
        }
        if (haveUnion && op == NX_OP_RECT && c->flags == 0u && covCnt == 1u && covCp != nullptr &&
            c->h >= 1.0f && stateOpaque &&
            covCp->put.clip[0] <= uX0 && covCp->put.clip[1] <= uY0 &&
            covCp->put.clip[2] >= uX1 && covCp->put.clip[3] >= uY1) {
            float rx0 = c->a, ry0 = c->b, rx1 = c->c + 1.0f, ry1 = c->d + 1.0f;
            float lx = rx0 < rx1 ? rx0 : rx1, hx = rx0 < rx1 ? rx1 : rx0;
            float ly = ry0 < ry1 ? ry0 : ry1, hy = ry0 < ry1 ? ry1 : ry0;
            if (lx <= covCp->minX && hx >= covCp->maxX && ly <= covCp->minY && hy >= covCp->maxY) {
                best = li;
            } else if (plainBefore && nhRectPaintsClip(r, args, covCp, lx, ly, hx, hy)) {
                best = li;
            }
        }
    }
    return best;
}

static NX_COLD void nhInitPassCtx(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                  const NxReplayArgs* args, uint32_t panel,
                                  const NxCamPrep* baseCams, NxGpuState* curSt, NxGpuState* wantSt,
                                  uint8_t kind, float grpShiftY, uint32_t* botSkip, const float* botBounds,
                                  NxPassCtx* pc, NxFast* fx) {
    const uint32_t flags = args->flags;
    const bool useFast = (flags & NX_FAST_EMIT) != 0;
    const bool cnt = (flags & NX_STAT_LOG) != 0;
    const bool useTpagPica = (flags & NH_TPAG_PICA) != 0 && args->tpagFast != nullptr;
    const bool picaAll = (flags & NH_PICA_ALL) != 0;
    const bool spriteSnap = (flags & NH_SPRITE_SNAP) != 0;
    const bool symCheck = (!picaAll || spriteSnap) && r->grid.pick && r->gridHold == 0;
    Renderer* rb = &r->base;
    int32_t appId = rb->runner != nullptr ? rb->runner->applicationSurfaceId : -1;
    bool surfOk = appId >= 0 && (uint32_t) appId < r->surfaceCount &&
                  !r->spillLoadPending && r->surfaces[appId].skipRec == nullptr && r->surfaces[appId].lazy == nullptr;
    *wantSt = *args->initState;
    pc->d = d;
    pc->inner = inner;
    pc->tpags = rb->dataWin != nullptr ? rb->dataWin->tpag.items : nullptr;
    pc->curSt = curSt;
    pc->wantSt = wantSt;
    const bool isGroup = kind == NX_PASS_GROUP;
    const bool fixedTarget = kind != NX_PASS_SPLIT;
    pc->curCamId = fixedTarget ? 0 : -1;
    pc->cMinX = fixedTarget ? baseCams[0].minX : -1.0e30f;
    pc->cMinY = fixedTarget ? baseCams[0].minY : -1.0e30f;
    pc->cMaxX = fixedTarget ? baseCams[0].maxX :  1.0e30f;
    pc->cMaxY = fixedTarget ? baseCams[0].maxY :  1.0e30f;
    pc->panel = (uint8_t) panel;
    pc->stateDirty = (memcmp(curSt, wantSt, sizeof(NxGpuState)) != 0);
    pc->useFast = useFast;
    pc->fastSmart = (flags & NX_FAST_SMART) != 0;
    pc->fastSmartAll = false; // bit 14 is NH_UTK_WAVER now (CtrM0b_utkWaverSplit)
    pc->fineBlack = (args->asrMask & NH_ASR_FINE_BLACKEN) != 0u;
    pc->spriteSnap = spriteSnap;
    pc->replayV4 = (flags & NH_REPLAY_V4) != 0;
    pc->isGroup = isGroup;
    pc->fixedCam = fixedTarget;
    pc->grpShiftY = grpShiftY;
    pc->gridOn = false; pc->gridPick = false; pc->gridLattice = false; pc->gmX = false; pc->gmY = false;
    pc->gmKx = pc->gmOx = pc->gmInvKx = pc->gmKy = pc->gmOy = pc->gmInvKy = 0.0f;
    pc->lnHalf = false; pc->lnProjOk = false; pc->lnAlignOk = false;
    pc->lnT = pc->lnKx = pc->lnKy = pc->lnHx = pc->lnHy = 0.0f;
    pc->lnScaleX = pc->lnScaleY = pc->lnOrigX = pc->lnOrigY = 0.0f;
    pc->smOk = false; pc->smNative = false; pc->smVert = false; pc->smPow2X = false; pc->smPow2Y = false; pc->smUnit = false;
    pc->smKx = pc->smKy = pc->smOx = pc->smOy = pc->smInvKx = pc->smInvKy = 0.0f;
    pc->fontCache = args->fontCache;
    pc->asrMask = args->asrMask; // (before the loads below: nhLoadPassSmart reads NH_R8_PICA_BIND)
    pc->asrStats = args->asrStats;
    pc->fastTextLn = (flags & NH_FAST_TEXTLN) != 0;
    if ((args->asrMask & NH_R8_PICA_BIND) != 0u) {
        pc->fontDirty = true;
        pc->lineDirty = fixedTarget && pc->fastTextLn;
    } else {
        nhResetFontCache(pc);
        pc->fontDirty = false;
        pc->lineDirty = false;
    }
    if (fixedTarget && (spriteSnap || (args->asrMask & (NH_R3_FINE_HOT | NH_R3_FINE_TEXT | NH_R9_FINE_BLK_MULTI)) != 0u)) {
        nhEnsureGridMap(r);
        nhLoadPassGrid(r, pc);
    }
    if (fixedTarget && (args->asrMask & (NH_R3_FINE_HOT | NH_R3_FINE_TEXT | NH_R9_FINE_BLK_MULTI)) != 0u) {
        nhLoadPassSmart(r, pc);
    }
    pc->useTpagPica = useTpagPica;
    pc->picaAll = picaAll;
    if (fixedTarget && pc->fastTextLn && !pc->lineDirty) {
        nhLoadPassLine(r, pc);
    }
    pc->stripBatch2 = (flags & NH_STRIP_BATCH) != 0;
    pc->stripV2 = (flags & NH_STRIP_V2) != 0;
    pc->batchV2 = (flags & NH_BATCH_V2) != 0;
    pc->tpagV2 = useTpagPica && (flags & NH_TPAG_V2) != 0;
    pc->textSnap = (flags & NH_TEXT_SNAP) != 0;
    pc->botSkip = (!fixedTarget && pc->replayV4) ? botSkip : nullptr;
    if (botBounds != nullptr) {
        pc->botMinX = botBounds[0]; pc->botMinY = botBounds[1];
        pc->botMaxX = botBounds[2]; pc->botMaxY = botBounds[3];
    } else {
        pc->botMinX = pc->botMinY = -1.0e30f;
        pc->botMaxX = pc->botMaxY =  1.0e30f;
    }
    pc->tpagGen = nhTpagGen != 0u ? nhTpagGen : nhNextTpagGen(args->tpagFast);
    pc->surfOk = surfOk;
    pc->symCheck = symCheck;
    pc->cnt = cnt;
    pc->prof = args->prof;
    pc->fastOk = useFast && surfOk && nxStateFastOk(r, wantSt);
    nhUpdateFineState(r, pc);

    fx->curTex = nullptr; fx->curLin = 2; fx->curPremult = 0; fx->open = 0;
    fx->countStats = (uint8_t) cnt; fx->usePica = useTpagPica ? 1u : 0u; fx->picaAll = picaAll ? 1u : 0u;
    fx->picaBind = (args->asrMask & NH_R8_PICA_BIND) != 0u ? 1u : 0u;
    fx->hasPica = 0; fx->covMode = isGroup ? 1u : 0u;
    fx->openKey = 0u;
    fx->alphaTest = false;
    fx->stats = args->stats; fx->prof = args->prof; fx->asrStats = args->asrStats;
}

// A writer's line of positioned glyphs (NX_OP_TEXT with flags = its glyph count, nxTextGlyph): each glyph drawn as its
// own command would be, the first at the command's place, each later one at its x, y and colour (aux[u1 + 4], three a
// glyph), every camera for a glyph before the next glyph, as the glyphs' own commands go when cameras overlap a panel.
static NX_COLD void nxReplayGlyphs(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx, NxPassCtx* pc,
                                   const NxReplayArgs* args, const NxCamPrep* const* camPtrs, const int32_t* camIds,
                                   uint32_t nCams, const NxCmd* cmd) {
    NxCmd glyph = *cmd;
    glyph.flags = 0;
    const float* xyColor = &args->aux[cmd->u1 + 4u];
    for (uint32_t i = 0; i < cmd->flags; i++) {
        if (i != 0u) {
            glyph.a = xyColor[0];
            glyph.b = xyColor[1];
            memcpy(&glyph.color, &xyColor[2], sizeof(glyph.color));
            xyColor += 3;
        }
        for (uint32_t ck = 0; ck < nCams; ck++) nxReplaySlowOp(r, d, inner, fx, pc, args, camPtrs[ck], camIds[ck], &glyph);
        glyph.tpag += 2;
    }
}

// Terminal commands in an unprofiled Split pass need neither primitive dispatch nor group coverage.
// Keep the slow path's line snapshot, bind, stock draw and cache invalidations.
static NX_HOT void omegaReplay(CtrRenderer* r, DpState* d, RendererVtable* inner, NxFast* fx,
                               NxPassCtx* pc, const NxReplayArgs* args, const NxCamPrep* cp,
                               int32_t cid, const NxCmd* cmd) {
    nhLineAsBound(r, pc);
    nxFastEnd(r, fx);
    if (!nxBindCamState(r, d, inner, fx, pc, cp, cid)) return;
    omegaDrawSprite(&r->base, inner, cmd, cmd->b + 0.0f);
    pc->tpagGen = nhNextTpagGen(args->tpagFast);
    pc->fontDirty = true;
}

// ===[ G95's retiring skull heads, confirmed by the receipt of their own replay on the Split Top pass ]===
// The recorder's marks (args->retire: ctr_neonx_m0b.inc nxRetireMark): ordinary NX_OP_SPRITE commands of the slice, each
// the head call of a G95 skull its own Draw then retired, replayed as every NX_OP_SPRITE is. nxReplayPass runs a Split
// Top pass that holds any in ranges: each marked position alone, through the pass's one loop body. Every other pass,
// and every pass of a slice with no mark, is the one range it always was. Nothing in between looks: the marked range's
// two boundaries read the batch's existing state (nhRetireBegin, nhRetireEnd), and a mark is confirmed
// (CtrNeonX_retireShown) only when those two readings name the slots the command's own painter filled, as the GPU will
// draw them, and one of those drawn triangles, under the camera bound for it, shows on Top (nhRetireEnd).
typedef struct {
    uint32_t n, pos[NX_RETIRE_MAX], idx[NX_RETIRE_MAX]; // the marks' positions in the pass's list (ascending), commands
} NhRetireWatch;
typedef struct {
    float x[4], y[4], clip[4];           // the bound affine projection and its clip, in target pixels
} NhRetireView;
typedef struct {
    uint32_t idx;                       // the command, by its index in the slice
    int32_t  cid;                       // its one Top camera this pass: a base id, or 0x100 + a custom set's single Top; else -1
    uint32_t c, u, b, lim, start, high; // vertexCount, vertexUsed, batchStart, vertexLimit, frameVertexStart, the ring's high end
    bool     fastOpen, held;            // a fast batch open with its texture; an additive hold
    const NxFast* fx;                   // the pass's, for the start-over's reading (CtrNeonX_retireRestart)
    const NxPassCtx* pc;
    uint8_t  restart;                   // NH_RESTART_*: what a start-over inside the range left
    uint32_t restartU;                  // vertexUsed at that start-over
    NhRetireView restartView;
} NhRetireReceipt;
enum { NH_RESTART_NONE, NH_RESTART_DECLINED, NH_RESTART_SHOWN };
// The receipt of the marked command under way (nhRetireBegin to nhRetireEnd), else nullptr.
static NhRetireReceipt* nhRetireLive __attribute__((section(".bss.neonx")));

// The marks this pass draws, by their positions in its list (a bucket holds its commands in recording order).
static NX_COLD void nhRetireMarks(const NxReplayArgs* args, const uint16_t* bucket, uint32_t loopN, NhRetireWatch* w) {
    w->n = 0u;
    for (uint32_t k = 0; args->retireN > k && NX_RETIRE_MAX > k; k++) {
        uint32_t idx = args->retire[k], pos = idx;
        if (bucket != nullptr) {
            uint32_t lo = 0u, hi = loopN;
            while (lo < hi) {
                uint32_t mid = (lo + hi) >> 1;
                if ((uint32_t) bucket[mid] < idx) lo = mid + 1u;
                else hi = mid;
            }
            if (lo >= loopN || (uint32_t) bucket[lo] != idx) continue;
            pos = lo;
        } else if (pos >= loopN) {
            continue;
        }
        uint32_t at = w->n;
        while (at > 0u && w->pos[at - 1u] > pos) at--;
        if (at > 0u && w->pos[at - 1u] == pos) continue;
        for (uint32_t j = w->n; j > at; j--) {
            w->pos[j] = w->pos[j - 1u];
            w->idx[j] = w->idx[j - 1u];
        }
        w->pos[at] = pos;
        w->idx[at] = idx;
        w->n++;
    }
}

// Just before marked command idx (cmd), alone in its range: the one Top camera the pass gives it (as the loop body
// chooses: a single base camera, or a custom set's single Top; several, or none, confirm nothing), and the batch as it is.
static NX_COLD void nhRetireBegin(const CtrRenderer* r, const NxFast* fx, const NxPassCtx* pc, const NxReplayArgs* args,
                                  const NxCmd* cmd, uint32_t idx, uint8_t panelCamMask, const NxCamPrep* baseCams,
                                  const NxCamPrep* extraPreps, NhRetireReceipt* rc) {
    rc->idx = idx;
    rc->cid = -1;
    uint8_t m = cmd->mask;
    if (cmd->op != NX_OP_SPRITE) {
    } else if ((m & 0x80u) == 0u) {
        m &= panelCamMask;
        if (m != 0u && (m & (m - 1u)) == 0u && baseCams[__builtin_ctz(m)].ok) rc->cid = (int32_t) __builtin_ctz(m);
    } else if (pc->replayV4) {
        const NxCustomSet* cs = &args->customSets[cmd->customIdx];
        if ((cs->panelMask & 1u) != 0u && cs->singleTop < 0xFEu && extraPreps[cs->singleTop].ok) rc->cid = 0x100 + (int32_t) cs->singleTop;
    }
    rc->c = r->vertexCount;
    rc->u = r->vertexUsed;
    rc->b = r->batchStart;
    rc->lim = r->vertexLimit;
    rc->start = r->frameVertexStart;
#ifdef CTR_VERTEX_RING_LIMIT
    rc->high = r->ring.span[r->ring.slot].highEnd;
#else
    rc->high = 0u;
#endif
    rc->fastOpen = fx->open != 0u && fx->curTex != nullptr;
    rc->held = r->addHold.mode != ADD_HOLD_OFF;
    rc->fx = fx, rc->pc = pc;
    rc->restart = NH_RESTART_NONE;
    nhRetireLive = rc->cid >= 0 ? rc : nullptr;
}

// A convex polygon (px, py: its n corners in order, 3 or 4) and the rectangle rc (x0, y0, x1, y1) share a positive area:
// no separating axis among the rectangle's two and the polygon's edge normals, each projection overlapping by a positive
// length (a touching edge or corner is none). False for a polygon that is not convex or has no area.
static NX_COLD bool nhRetireOverlap(const float* px, const float* py, uint32_t n, const float* rc) {
    if (!(rc[0] < rc[2] && rc[1] < rc[3])) return false;
    float turn = 0.0f;
    for (uint32_t k = 0; n > k; k++) {
        uint32_t k1 = (k + 1u) % n, k2 = (k + 2u) % n;
        float c = (px[k1] - px[k]) * (py[k2] - py[k1]) - (py[k1] - py[k]) * (px[k2] - px[k1]);
        if (!(c > 0.0f || c < 0.0f)) return false;
        if (k == 0u) turn = c;
        else if ((c > 0.0f) != (turn > 0.0f)) return false;
    }
    for (uint32_t a = 0; n + 2u > a; a++) {
        float nx = a == 0u ? 1.0f : 0.0f, ny = a == 1u ? 1.0f : 0.0f;
        if (a >= 2u) {
            uint32_t k = a - 2u, k1 = (k + 1u) % n;
            nx = py[k1] - py[k];
            ny = px[k] - px[k1];
        }
        float qmin = px[0] * nx + py[0] * ny, qmax = qmin;
        for (uint32_t k = 1; n > k; k++) {
            float t = px[k] * nx + py[k] * ny;
            qmin = nxMinF(qmin, t);
            qmax = nxMaxF(qmax, t);
        }
        float rmin = rc[0] * nx + rc[1] * ny, rmax = rmin;
        for (uint32_t k = 1; 4u > k; k++) {
            float t = rc[(k & 1u) != 0u ? 2u : 0u] * nx + rc[k >= 2u ? 3u : 1u] * ny;
            rmin = nxMinF(rmin, t);
            rmax = nxMaxF(rmax, t);
        }
        if (!(nxMinF(qmax, rmax) - nxMaxF(qmin, rmin) > 0.0f)) return false;
    }
    return true;
}

// The slots of one stretch [x, end) of a receipt, filled from an empty batch at x: k array pieces (6 slots each, drawn as
// two triangles: reserveBatch without quad indices, or its piece that had no room for a quad's alignment) and then,
// with quad indices, an indexed batch's alignment pad (never written, never read) and m quads (4 slots each, drawn as
// the triangles 0 1 2 and 0 2 3 of quadIndices). Every allocator in the replay fills its slots so (nxFastAllocSlow,
// reserveBatch): once a quad is placed the cursor stays aligned and every later piece is a quad, and an array piece
// starts a batch only where a quad's pad would not fit (arrOpen: the first one, at 1 mod 4 with 6 slots of room, or
// any without quad indices). last: the stretch ends the receipt with the batch b1 still open (quads: its format) or
// drained (b1 == end). Returns the k that fit, a bit each (k is at most NH_RETIRE_SLOTS / 6).
static NX_COLD uint32_t nhRetireStretch(uint32_t x, uint32_t end, bool idxOk, bool arrOpen, bool last, uint32_t b1, bool quads) {
    uint32_t fits = 0u;
    for (uint32_t k = 0u; end >= x + 6u * k && (k == 0u || arrOpen); k++) {
        uint32_t y = x + 6u * k, rem = end - y, p = (4u - (y & 3u)) & 3u, m = 0u;
        if (!idxOk) {
            if (rem != 0u) continue;
        } else if (rem != 0u) {
            if (p + 4u > rem || ((rem - p) & 3u) != 0u) continue;
            m = (rem - p) >> 2;
        }
        if (last && b1 != end) {
            if (m != 0u) {
                if (!quads || y + p > b1 || b1 >= end || ((b1 - y - p) & 3u) != 0u) continue;
            } else if (k != 0u) {
                if (quads || x > b1 || b1 >= end || (b1 - x) % 6u != 0u) continue;
            } else {
                continue;
            }
        }
        fits |= 1u << k;
    }
    return fits;
}

// How many of the texture coordinates two slots share (0, 1 or 2).
static NX_COLD uint32_t nhRetireShared(const CtrVertex* a, const CtrVertex* b) {
    return (uint32_t) (a->u == b->u) + (uint32_t) (a->v == b->v);
}

// A stretch's one reading (fits: nhRetireStretch's), its k in *k. Numbers alone leave two only where an array piece may
// open the stretch: at x = 1 mod 4 (arrOpen with quad indices) an array piece at x and then its pad of 1 before quads,
// and a pad of 3 at x before quads only, fill the same slots (the tight room extended or asked ahead: asgRoom). Slots
// x+3..x+5 are written either way: the array's second triangle q0 q2 q3, or the first quad's q0 q1 q2. Every stock
// painter writes a piece's corners q0..q3 round its source rectangle (q0 q1 and q2 q3 share one texture coordinate, q1 q2
// and q3 q0 the other; emitQuad and the seam writer v0 v0 v1 v1, emitSurfaceTexQuad the axes swapped), so its two
// diagonal corners share none: x+3 and x+4 for an array, x+3 and x+5 for a quad, and the other two pairs one each. A
// piece with an empty source side (u0 == u1 or v0 == v1) has no such pair: no reading. Any other ambiguity: none.
static NX_COLD bool nhRetireReading(const CtrRenderer* r, uint32_t x, uint32_t fits, uint32_t* k) {
    if ((fits & 1u) != 0u && (fits & (fits - 1u)) != 0u) {
        const CtrVertex* q = &r->vertices[x + 3u];
        const uint32_t ab = nhRetireShared(&q[0], &q[1]), bc = nhRetireShared(&q[1], &q[2]), ac = nhRetireShared(&q[0], &q[2]);
        if (ab == 0u && bc == 1u && ac == 1u) fits &= ~1u;     // an array piece at x
        else if (ac == 0u && ab == 1u && bc == 1u) fits = 1u;  // quads after a pad of 3
        else return false;
    }
    if (fits == 0u || (fits & (fits - 1u)) != 0u) return false;
    *k = (uint32_t) __builtin_ctz(fits);
    return true;
}

// One triangle painted into the bound Top target. Measure the emitted vertices, including any stock or Fine adjustment.
static NX_COLD bool nhRetireTri(const CtrRenderer* r, const NhRetireView* view, uint32_t a, uint32_t b, uint32_t c) {
    const uint32_t s[3] = { a, b, c };
    float px[3], py[3];
    for (uint32_t k = 0; 3u > k; k++) {
        const CtrVertex* v = &r->vertices[s[k]];
        px[k] = view->x[0] * v->x + view->x[1] * v->y + view->x[2] * v->z + view->x[3];
        py[k] = view->y[0] * v->x + view->y[1] * v->y + view->y[2] * v->z + view->y[3];
    }
    return nhRetireOverlap(px, py, 3u, view->clip);
}

// Whether a triangle of a stretch's pieces (nhRetireStretch's k array pieces, then its quads) shows.
static NX_COLD bool nhRetireShows(const CtrRenderer* r, const NhRetireView* view, uint32_t x, uint32_t end, uint32_t k, bool idxOk) {
    for (uint32_t j = 0; k > j; j++) {
        uint32_t s = x + 6u * j;
        if (nhRetireTri(r, view, s, s + 1u, s + 2u) || nhRetireTri(r, view, s + 3u, s + 4u, s + 5u)) return true;
    }
    if (!idxOk) return false;
    uint32_t y = x + 6u * k;
    for (uint32_t q = y + ((4u - (y & 3u)) & 3u); end >= q + 4u; q += 4u) {
        if (nhRetireTri(r, view, q, q + 1u, q + 2u) || nhRetireTri(r, view, q, q + 2u, q + 3u)) return true;
    }
    return false;
}

enum { NH_RETIRE_SLOTS = 64u, NH_RETIRE_LEAST_ROOM = 6u }; // the most slots read; the least room a sprite's painter asks for

// The marked command's single Top put must still be bound. Reuse the draw path's scissor cut and the submitted
// projection rows, not the compose view used for conservative replay culling. The uniform already includes the
// placement transform, native pixel offset and reciprocal projection scale for a widened viewport. The viewport
// conversion matches applyEyeViewport on the unwindowed application target. Do not attest perspective or depth cuts.
static NX_COLD bool nhRetireBoundView(const CtrRenderer* r, const NxPassCtx* pc, int32_t cid, NhRetireView* view) {
    const DpState* d = pc->d;
    if (cid < 0 || pc->curCamId != cid || pc->fixedCam || pc->panel != 0u || pc->curPut.panel != CTR_PLACE_TOP ||
        !r->gameProjection || !d->placed || d->target != r->boundTarget || r->boundSurface != r->base.runner->applicationSurfaceId)
        return false;
    const CtrSurface* app = &r->surfaces[r->boundSurface];
    if (app->windowed) return false;
    const int32_t shift = app->shift, round = (1 << shift) - 1;
    CtrRect v = r->viewport, s = r->scissor;
    if (shift != 0) {
        v = (CtrRect) { v.x >> shift, v.y >> shift, (v.w + round) >> shift, (v.h + round) >> shift };
        int32_t sx1 = (s.x + s.w + round) >> shift, sy1 = (s.y + s.h + round) >> shift;
        s.x >>= shift, s.y >>= shift;
        s.w = sx1 - s.x, s.h = sy1 - s.y;
    }
    int32_t clip[4] = { d->clip[0], d->clip[1], d->clip[2], d->clip[3] };
    bool cut = dpGameScissor(r, r->scissorEnabled, s, &s);
    if (v.w <= 0 || v.h <= 0 || dpCutClip(clip, v, cut ? &s : nullptr, d->gx, d->gy, d->only, d->cutOn, d->cutM)) return false;

    const C3D_FVec* m = &C3D_FVUnif[GPU_VERTEX_SHADER][r->projectionLoc];
    const float w = m[3].w;
    if (m[3].x != 0.0f || m[3].y != 0.0f || m[3].z != 0.0f || !(w > 0.0f) ||
        m[2].x != 0.0f || m[2].y != 0.0f || m[2].z != 0.0f || !(m[2].w >= -w && m[2].w <= 0.0f))
        return false;
    const float hw = 0.5f * (float) v.w, hh = 0.5f * (float) v.h;
    const float cx = (float) (v.x + d->tx) + hw, cy = (float) (v.y + d->ty) + hh;
    const float volume = d->vol > 1u ? (float) d->vol : 1.0f;
    const float wx = hw * volume, wy = hh * volume, sx = wx / w, sy = -wy / w;
    *view = (NhRetireView) {
        .x = { sx * m[0].x, sx * m[0].y, sx * m[0].z, cx + sx * m[0].w },
        .y = { sy * m[1].x, sy * m[1].y, sy * m[1].z, cy + sy * m[1].w },
        .clip = { nxMaxF((float) clip[0], cx - wx), nxMaxF((float) clip[1], cy - wy),
                  nxMinF((float) clip[2], cx + wx), nxMinF((float) clip[3], cy + wy) },
    };
    return true;
}

// A start-over of the ring (ctr_vertex_ring.inc vertexRingRestart, from makeVertexRoom or asgRoomSlow once
// runFrameSoFar has had the GPU draw the frame so far, before the cursor goes back to 0 and the next piece's slots
// overwrite the ring's start). While a marked command's range is under way (nhRetireLive), after its own wrap (none
// before the range, the ring's high end set since, frameVertexStart kept, every slot taken since counted: [c, high)
// before the wrap and [0, cR) after it, each piece written whole before the next asked for room), the command's slots so
// far are read as nhRetireEnd reads them, under the camera bound now; whether a triangle of them shows, and the clip,
// are kept for nhRetireEnd, which alone confirms; slots that do not read so, and any later start-over, decline. A
// start-over with no wrap of the range's own before it is a restart nhRetireEnd reads itself (nothing kept here).
NX_COLD void CtrNeonX_retireRestart(const Renderer* renderer) {
    NhRetireReceipt* rc = nhRetireLive;
    if (rc == nullptr) return;
#ifdef CTR_VERTEX_RING_LIMIT
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    const uint32_t high = r->ring.span[r->ring.slot].highEnd;
    if (rc->restart != NH_RESTART_NONE) { // a later start-over: what the first one read is gone
        rc->restart = NH_RESTART_DECLINED;
        return;
    }
    if (rc->high != 0u || high == 0u) return; // no wrap of the range's own before it
    rc->restart = NH_RESTART_DECLINED;
    rc->restartU = r->vertexUsed;
    const bool fast = rc->fx->open != 0u, idxOk = r->quadIndexOk && r->quadIndices != nullptr;
    const uint32_t x0 = rc->c, cR = r->vertexCount, used = r->vertexUsed - rc->u;
    if (high < x0 || r->frameVertexStart != rc->start || used != (high - x0) + cR || used > NH_RETIRE_SLOTS || rc->held ||
        r->addHold.mode != ADD_HOLD_OFF || (fast ? !idxOk : !(rc->b == x0 || rc->fastOpen)))
        return;
    NhRetireView view;
    const bool arrOpen = !idxOk || (!fast && (x0 & 3u) == 1u && rc->lim - x0 <= 6u);
    uint32_t k0 = 0u, k1 = 0u;
    if (!nhRetireBoundView(r, rc->pc, rc->cid, &view) ||
        !nhRetireReading(r, x0, nhRetireStretch(x0, high, idxOk, !fast && arrOpen, false, 0u, false), &k0) ||
        !nhRetireReading(r, 0u, nhRetireStretch(0u, cR, idxOk, !fast && !idxOk, false, 0u, false), &k1))
        return;
    if (nhRetireShows(r, &view, x0, high, k0, idxOk) || nhRetireShows(r, &view, 0u, cR, k1, idxOk)) {
        rc->restart = NH_RESTART_SHOWN;
        rc->restartView = view;
    }
#else
    (void) renderer;
#endif
}

// Just after marked command rc->idx, alone in its range: its receipt. The camera bound now (the pass's curCamId and
// curPut) must be the command's one Top camera (rc->cid; the stock alternate's cid | 0x1000 is not), under its main
// put, on panel 0. The painter: Fast when the fast batch is open (the slow op drains it before the stock one paints;
// no producer reopens it after), else the stock one, from a batch with nothing pending (empty, or a fast batch the slow
// op drains). No hold before; after, none, or the stock painter's own last batch held by the Smart writer's run
// (asgEnd: no page, no repeated passes counted, its last held batch ending at the cursor), which the next flush draws
// once, as a pending batch is. vertexUsed counts every slot taken, pads too; vertexCount - vertexUsed changes only when
// the ring starts over (makeVertexRoom, asgRoomSlow; CtrRenderer_bs22Ring), which leaves the cursor at 0: the slots
// surely this command's are [c, c1) when it is unchanged, else [0, c1). A triangle shows when, in the camera's panel
// pixels, it shares a positive area with the bound scissor and projection volume. The last piece is the witness first:
// its slots end at c1 whatever room was made before it (a pad only comes before a piece), as a quad (4 slots, drawn
// 0 1 2 and 0 2 3) or an array (6, drawn 0 1 2 and 3 4 5): a fast batch's a quad, a held or open batch's as its format
// says, else an array without quad indices and a quad with them (an array's last four, q2 q0 q2 q3, read as a quad's
// two triangles hold q2 twice each: no area, never a confirmation; its own triangles are then left to the reading below).
// Failing it, every earlier slot is read only when it has one reading: the ring started over at most once, after
// [c, e0) (e0 = c + used - c1), as a wrap (the ring's high end, unset before, is e0 now, frameVertexStart kept) or a
// restart no wrap can have come before (the high end set before, or frameVertexStart below any room asked) that wrote
// nothing over [c, e0), and each stretch's slots one reading (nhRetireReading). The one start-over pair a range can
// hold, its own wrap and then a restart (a wrap needs the high end unset, a restart leaves it so with frameVertexStart
// 0, past which no wrap fits), overwrites what came before the restart: that was read at the restart
// (CtrNeonX_retireRestart), under this clip, and only [0, c1) is read here, every slot since the restart counted.
static NX_COLD void nhRetireEnd(const CtrRenderer* r, const NxFast* fx, const NxPassCtx* pc, const NhRetireReceipt* rc) {
    nhRetireLive = nullptr;
    const uint32_t c1 = r->vertexCount, b1 = r->batchStart, used = r->vertexUsed - rc->u, x0 = rc->c;
    if (used == 0u || used > NH_RETIRE_SLOTS || rc->held) return;
    const bool fast = fx->open != 0u, idxOk = r->quadIndexOk && r->quadIndices != nullptr;
    if (fast ? !idxOk : !(rc->b == x0 || rc->fastOpen)) return;
    const CtrAddHold* h = &r->addHold;
    const CtrHeldBatch* own = nullptr;
    if (h->mode != ADD_HOLD_OFF) {
        if (fast || h->mode != ADD_HOLD_HELD || h->page != nullptr || h->passes != 0u || h->count == 0u || b1 != c1) return;
        own = &h->batches[h->count - 1u];
        if (own->start + own->count != c1) return;
    }
    const bool over = c1 - r->vertexUsed != x0 - rc->u;
    if (over ? c1 > used : c1 - x0 != used) return;
    NhRetireView view;
    if (!nhRetireBoundView(r, pc, rc->cid, &view)) return;
    const uint32_t mine = over ? c1 : used;
    if (mine >= 4u) {
        const bool quad = fast || (own != nullptr ? own->quads : b1 != c1 ? r->batchQuads : idxOk);
        if (quad ? nhRetireTri(r, &view, c1 - 4u, c1 - 3u, c1 - 2u) || nhRetireTri(r, &view, c1 - 4u, c1 - 2u, c1 - 1u)
                 : mine >= 6u && (nhRetireTri(r, &view, c1 - 6u, c1 - 5u, c1 - 4u) || nhRetireTri(r, &view, c1 - 3u, c1 - 2u, c1 - 1u))) {
            CtrNeonX_retireShown(rc->idx);
            return;
        }
    }
    uint32_t e0 = c1;
    bool before = false; // what came before a restart after its own wrap showed (CtrNeonX_retireRestart)
    if (over) {
#ifdef CTR_VERTEX_RING_LIMIT
        const uint32_t high = r->ring.span[r->ring.slot].highEnd, start = r->frameVertexStart;
        if (rc->restart != NH_RESTART_NONE) {
            if (rc->restart != NH_RESTART_SHOWN || high != 0u || start != 0u || r->vertexUsed - rc->restartU != c1 ||
                memcmp(&view, &rc->restartView, sizeof view) != 0)
                return;
            before = true, e0 = x0;
        } else {
            e0 = x0 + (used - c1);
            const bool wrap = rc->high == 0u && high == e0 && start == rc->start;
            const bool restart = high == 0u && start == 0u && (rc->high != 0u || rc->start < NH_RETIRE_LEAST_ROOM) && x0 >= c1;
            if (!wrap && !restart) return;
        }
#else
        return;
#endif
    }
    const bool arrOpen = !idxOk || (!fast && (x0 & 3u) == 1u && rc->lim - x0 <= 6u);
    uint32_t k0 = 0u, k1 = 0u;
    if (fast) {
        if (!nhRetireReading(r, x0, nhRetireStretch(x0, e0, true, false, false, 0u, true), &k0)) return;
        if (over && !nhRetireReading(r, 0u, nhRetireStretch(0u, c1, true, false, false, 0u, true), &k1)) return;
        if (fx->curTex != nullptr ? b1 >= c1 || ((c1 - b1) & 3u) != 0u : b1 != c1) return;
    } else if (!over) {
        if (!nhRetireReading(r, x0, nhRetireStretch(x0, c1, idxOk, arrOpen, true, b1, r->batchQuads), &k0)) return;
    } else {
        if (!nhRetireReading(r, x0, nhRetireStretch(x0, e0, idxOk, arrOpen, false, 0u, false), &k0)) return;
        if (!nhRetireReading(r, 0u, nhRetireStretch(0u, c1, idxOk, !idxOk, true, b1, r->batchQuads), &k1)) return;
    }
    if (before || nhRetireShows(r, &view, x0, e0, k0, idxOk) || (over && nhRetireShows(r, &view, 0u, c1, k1, idxOk)))
        CtrNeonX_retireShown(rc->idx);
}
static NX_HOT void nxReplayPass(CtrRenderer* r, DpState* d, RendererVtable* inner,
                                const NxReplayArgs* args, uint32_t panel,
                                const NxCamPrep* baseCams, uint32_t baseCount, uint8_t panelCamMask,
                                const NxCamPrep* extraPreps, NxGpuState* curSt,
                                const uint16_t* bucket, uint32_t bucketN,
                                bool canCull, uint8_t kind,
                                float grpShiftY, uint32_t* botSkip, const float* botBounds) {
    NxCmd* cmds = args->cmds;
    const uint32_t loopN = bucket != nullptr ? bucketN : args->cmdN;
    if (loopN == 0) return;

    NxGpuState wantSt;
    NxPassCtx pc;
    NxFast fx;
    nhInitPassCtx(r, d, inner, args, panel, baseCams, curSt, &wantSt, kind, grpShiftY, botSkip, botBounds, &pc, &fx);
    const bool isGroup = kind == NX_PASS_GROUP;

    const bool cnt = pc.cnt;
    const bool useTpagPica = pc.useTpagPica;
    const bool picaAll = pc.picaAll;
    const bool spriteSnap = pc.spriteSnap;
    const bool symCheck = pc.symCheck;
    const bool tpagV2 = pc.tpagV2;
    const bool replayV4 = pc.replayV4;
    const bool markBot = (panel == 0u && pc.botSkip != nullptr);
    const bool testBot = (panel == 1u && pc.botSkip != nullptr);
    const uint8_t panelBit = (uint8_t) (1u << panel);
    NxStats* st = args->stats;
    NxReplayProf* prof = args->prof;

    DataWin* dw = r->base.dataWin;
    const TexturePageItem* tpags = dw != nullptr ? dw->tpag.items : nullptr;
    const uint32_t origTpag = r->originalTpagCount;
    const uint32_t pageCount = r->textures.pageCount;
    const bool smartOn = r->smart.active;
    const uint8_t* smartState = r->smart.itemState;
    const uint8_t smartBit = smartOn ? 1u : 0u;
    NxTpagFast local1;
    local1.tpag = -1;
    NxTpagFast* tpagTab = args->tpagFast;

    uint32_t occStart = 0u;
    if (__builtin_expect(replayV4 && kind == NX_PASS_SPLIT && canCull && pc.fastOk && !r->depth.active &&
                         !r->trackText && args->hasOpaqueCover != 0u && loopN >= 4u, 0)) {
        occStart = nhFindOpaqueCover(r, args, panel, baseCams, baseCount, panelCamMask, extraPreps, bucket, loopN);
    }

    // (G95's retiring skull heads: a Split Top pass with marks runs in ranges, each mark's alone, its receipt read around it)
    NhRetireWatch rw;
    NhRetireReceipt rr;
    rw.n = 0u;
    if (__builtin_expect(args->retireN != 0u, 0) && kind == NX_PASS_SPLIT && panel == 0u) nhRetireMarks(args, bucket, loopN, &rw);
    uint32_t li = 0u;
    for (uint32_t seg = 0u;; seg++) {
    const uint32_t segEnd = (seg >> 1) < rw.n ? rw.pos[seg >> 1] + (seg & 1u) : loopN;
    if (__builtin_expect((seg & 1u) != 0u, 0))
        nhRetireBegin(r, &fx, &pc, args, &cmds[rw.idx[seg >> 1]], rw.idx[seg >> 1], panelCamMask, baseCams, extraPreps, &rr);
    for (; li < segEnd; li++) {
        uint32_t cmdIdx = bucket != nullptr ? (uint32_t) bucket[li] : li;
        if (__builtin_expect(li < occStart, 0)) {
            NxCmd* sc = &cmds[cmdIdx];
            if (sc->op >= NX_OP_STATE_FIRST) {
                nxReplayStateOp(r, inner, &fx, &pc, sc, args->aux, tpagTab, &local1);
            }
            continue;
        }
        if (testBot && ((botSkip[cmdIdx >> 5] >> (cmdIdx & 31u)) & 1u) != 0u) {
            if (cnt) st->culledSprites++;
            continue;
        }
        if (__builtin_expect(li + 2u < loopN, 1)) {
            uint32_t ci2 = bucket != nullptr ? (uint32_t) bucket[li + 2u] : (li + 2u);
            if (!testBot || ((botSkip[ci2 >> 5] >> (ci2 & 31u)) & 1u) == 0u) {
                const char* p2 = (const char*) &cmds[ci2];
                __builtin_prefetch(p2, 0, 0);
                if (replayV4) __builtin_prefetch(p2 + 32, 0, 0);
            }
        }
        if (replayV4 && tpagV2 && __builtin_expect(li + 1u < loopN, 1)) {
            uint32_t ci1 = bucket != nullptr ? (uint32_t) bucket[li + 1u] : (li + 1u);
            if (!testBot || ((botSkip[ci1 >> 5] >> (ci1 & 31u)) & 1u) == 0u) {
                const NxCmd* nc1 = &cmds[ci1];
                if (__builtin_expect(nc1->op == NX_OP_SPRITE, 1)) {
                    __builtin_prefetch(&tpagTab[(uint32_t) nc1->tpag & (NX_TPAG_SLOTS - 1u)], 0, 1);
                }
            }
        }
        NxCmd* cmd = &cmds[cmdIdx];
        uint8_t op = cmd->op;

        if (__builtin_expect(op >= NX_OP_STATE_FIRST, 0)) {
            nxReplayStateOp(r, inner, &fx, &pc, cmd, args->aux, tpagTab, &local1);
            continue;
        }

        if (__builtin_expect(op == NX_OP_FILL_PANEL, 0)) {
            // (a panel fill is the cameras' alone: the logical prefix is the application image, which has no panels)
            if (kind == NX_PASS_SPLIT && (cmd->mask & panelBit) != 0u) nxReplayPanelFill(r, d, inner, &fx, &pc, panel, cmd);
            continue;
        }

        uint8_t cmask = cmd->mask;
        uint8_t custom = cmask & 0x80u; // (a custom camera set: a fixed target's pass takes its one camera)
        if (__builtin_expect(kind != NX_PASS_SPLIT, 0)) {
            if (kind == NX_PASS_GROUP) {
                if (cmask != 0x40u) continue;
            } else {
                const uint8_t* skip = args->logicalSkip; // (a Split-only copy: nxMarkLogicalSkip)
                if (skip != nullptr && ((skip[cmdIdx >> 3] >> (cmdIdx & 7u)) & 1u) != 0u) continue;
                if (op == NX_OP_GROUP_SHOW) continue;
                custom = 0u;
            }
            cmask = 1u;
        } else if (__builtin_expect(custom == 0u, 1)) {
            cmask &= panelCamMask;
            if (cmask == 0) continue;
        } else {
            if ((args->customSets[cmd->customIdx].panelMask & panelBit) == 0) continue;
        }

        int32_t camIds[TWOCAM_MAX];
        const NxCamPrep* camPtrs[TWOCAM_MAX];
        uint32_t nCams;
        if (__builtin_expect(custom == 0u && (cmask & (cmask - 1u)) == 0, 1)) {
            uint32_t ci = (uint32_t) __builtin_ctz(cmask);
            if (!baseCams[ci].ok && !nxGlyphCorner(cmd, ci)) continue;
            camIds[0] = (int32_t) ci;
            camPtrs[0] = &baseCams[ci];
            nCams = 1;
        } else if (replayV4 && custom != 0u) {
            const NxCustomSet* cs = &args->customSets[cmd->customIdx];
            uint8_t sc = panel != 0u ? cs->singleBot : cs->singleTop;
            if (__builtin_expect(sc < 0xFEu, 1)) {
                if (!extraPreps[sc].ok && !nxGlyphCorner(cmd, 0u)) continue;
                camIds[0] = 0x100 + (int32_t) sc;
                camPtrs[0] = &extraPreps[sc];
                nCams = 1;
            } else if (sc == 0xFFu) {
                continue;
            } else {
                nCams = nxCollectCams(args, panel, cmask, baseCams, baseCount, extraPreps, cmd, camIds, camPtrs);
                if (nCams == 0) continue;
            }
        } else {
            nCams = nxCollectCams(args, panel, cmask, baseCams, baseCount, extraPreps, cmd, camIds, camPtrs);
            if (nCams == 0) continue;
        }
        if (__builtin_expect(op == NX_OP_TEXT && NX_TEXT_GLYPH_LINE(cmd->flags), 0)) {
            nxReplayGlyphs(r, d, inner, &fx, &pc, args, camPtrs, camIds, nCams, cmd);
            local1.tpag = -1;
            continue;
        }

        for (uint32_t ck = 0; ck < nCams; ck++) {
            const NxCamPrep* cp = camPtrs[ck];
            int32_t cid = camIds[ck];

            if (__builtin_expect(op == NX_OP_SPRITE && pc.fastOk, 1)) {
                if (__builtin_expect((cmd->flags & (NX_SPRITE_TERMINAL | NX_VINE_CRISP)) != 0u, 0)) goto slow_op;
                uint64_t ts = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
                float alpha = cmd->h;
                if (__builtin_expect(alpha <= 0.0f, 0)) {
                    if (markBot) botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
                    continue;
                }
                int32_t ti = cmd->tpag;
                if (__builtin_expect((uint32_t) ti >= origTpag || tpags == nullptr, 0)) goto slow_op;
                NxTpagFast* tf;
                if (__builtin_expect(tpagV2, 1)) {
                    tf = &tpagTab[(uint32_t) ti & (NX_TPAG_SLOTS - 1u)];
                    if (__builtin_expect(tf->tpag != ti || (tf->smartOn & 1u) != smartBit, 0)) {
                        if (__builtin_expect(prof != nullptr, 0)) prof->cTpagMiss++;
                        if (!nhPopulateTpag(r, tpags, pageCount, smartOn, smartState, ti, tf)) goto slow_op;
                    } else if (__builtin_expect(prof != nullptr, 0)) {
                        prof->cTpagHit++;
                    }
                } else {
                    tf = nhGetTpag(r, tpags, pageCount, smartOn, smartState, ti, tpagTab, &local1, useTpagPica, pc.tpagGen, prof);
                    if (__builtin_expect(tf == nullptr, 0)) goto slow_op;
                }
                float xs = cmd->e, ys = cmd->f;
                if (__builtin_expect(tf->tgtW == 0.0f || tf->tgtH == 0.0f || xs == 0.0f || ys == 0.0f, 0)) {
                    if (markBot) botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
                    continue;
                }
                if (__builtin_expect((cmd->flags & (NX_SPRITE_ROTATED | NX_SPRITE_ART)) != 0u, 0)) {
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
                    bool ok = cmd->flags == NX_SPRITE_ART ? nhReplayArt(r, d, inner, &fx, &pc, args, cp, cid, cmd)
                                                          : nxReplayRotSprite(r, d, inner, &fx, &pc, args, cp, cid, cmd, cmdIdx, tpags, tf);
#else
                    bool ok = nxReplayRotSprite(r, d, inner, &fx, &pc, args, cp, cid, cmd, cmdIdx, tpags, tf);
#endif
                    if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                    if (ok) continue;
                    goto slow_op;
                }
                float lx0 = tf->tgtX - cmd->c, ly0 = tf->tgtY - cmd->d;
                float x0 = cmd->a + lx0 * xs, x1 = cmd->a + (lx0 + tf->tgtW) * xs;
                float y0 = cmd->b + ly0 * ys, y1 = cmd->b + (ly0 + tf->tgtH) * ys;
                float mnY = y0 < y1 ? y0 : y1, mxY = y0 < y1 ? y1 : y0;
                float mnX = x0 < x1 ? x0 : x1, mxX = x0 < x1 ? x1 : x0;
                if (markBot && ck == 0u &&
                    (mxY <= pc.botMinY || mnY >= pc.botMaxY || mxX <= pc.botMinX || mnX >= pc.botMaxX)) {
                    botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
                }
                if (mxY <= cp->minY || mnY >= cp->maxY || mxX <= cp->minX || mnX >= cp->maxX) {
                    if (cnt) st->culledSprites++;
                    if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                    continue;
                }
                if (__builtin_expect(tpagV2 && tf->validGen != pc.tpagGen, 0)) {
                    if (!nhValidateTpag(r, tpags, pageCount, smartOn, smartState, ti, tf, pc.tpagGen, prof)) goto slow_op;
                }

                uint8_t wantLin = wantSt.texFilter ? 1u : 0u;
                uint8_t wantPremult = 0u;
                uint8_t fineInl = 0u;
                float ry0 = y0, ry1 = y1;
                if (smartOn) {
                    if (__builtin_expect(tf->sst == 0, 0)) { tf->tpag = -1; if (cnt) st->fallSmart++; goto slow_op; }
                    if (__builtin_expect((tf->sst & ITEM_FINE) != 0, 0)) {
                        int sf = nxCheckSmartFineFast(tf, &pc, args, xs, ys);
                        if (sf < 0) goto slow_op;
                        if (sf > 1) {
                            if (sf == 2) {
                                fineInl = nhFineInlineRect(r, &pc, tf, cid, &x0, &ry0, &x1, &ry1);
                                if (__builtin_expect(fineInl != 0u, 1)) {
                                    wantLin = 1u; wantPremult = 1u;
                                    goto emit_rect;
                                }
                            }
                            float qx[4], qy[4];
                            qx[0] = qx[3] = x0;
                            qx[1] = qx[2] = x1;
                            qy[0] = qy[1] = y0;
                            qy[2] = qy[3] = y1;
                            CtrColor col = nxMakeColor(cmd->color, alpha);
                            bool ok = nhReplayFineSprite(r, d, inner, &fx, &pc, cp, cid, &tpags[ti], ti, tf, qx, qy, col, sf);
                            if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                            if (ok) continue;
                            goto slow_op;
                        }
                        if (sf > 0) { wantLin = 1u; wantPremult = 1u; }
                    }
                }
                if (__builtin_expect(
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
                        (spriteSnap && (tf->smartOn & 0x1Cu) != 0u) ||
#endif
                        (symCheck && wantLin == 0 && wantPremult == 0 && (tf->symPlain & 1u) == 0u), 0)) {
                    int sp = nhReplaySprSpecial(r, d, inner, &fx, &pc, args, cp, cid, tpags, ti, tf, cmd,
                                                xs, ys, x0, y0, x1, y1, alpha, wantLin, wantPremult);
                    if (sp > 0) {
                        if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                        continue;
                    }
                    if (sp < 0) goto slow_op;
                }
                if (__builtin_expect(tf->mode == 1u, 1)) {
                    if (!nxBindCamState(r, d, inner, &fx, &pc, cp, cid)) {
                        if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                        continue;
                    }
                    if (__builtin_expect(isGroup && grpShiftY != 0.0f, 0)) { ry0 += grpShiftY; ry1 += grpShiftY; }
                    if (__builtin_expect(nhReplayWantsBoxedge(cmd, spriteSnap, xs, ys, alpha, wantSt.blendMode, tf->smartOn), 0))
                        nhApplyBoxedge(r, &tpags[ti], cmd->c, cmd->d, &xs, &ys, &x0, &ry0, &x1, &ry1);
                    if (spriteSnap && pc.gridOn) {
                        nhSnapSpriteFast(&pc, tpags, ti, tf, xs, ys, &x0, &ry0, &x1, &ry1, wantPremult != 0u);
                    }
                emit_rect:;
                    uint32_t rgba = nhMakeRgba(cmd->color, alpha);
                    if (__builtin_expect(wantPremult != 0, 0)) rgba = nhPremultRgba(rgba);
                    CtrVertex* v = useTpagPica ? nhFastAllocTpag(r, &fx, tf, wantLin, wantPremult)
                                               : nhFastAllocQuadCold(r, &fx, (C3D_Tex*) tf->tex, wantLin, wantPremult);
                    if (__builtin_expect(v != nullptr, 1)) {
                        nhWriteRectRgba(v, x0, ry0, x1, ry1, tf->u0, tf->v0, tf->u1, tf->v1, rgba);
                        if (cnt) {
                            st->fastTiles++; st->fastSprites++;
                            if (fineInl != 0u) st->fineFast++;
                        }
                        if (__builtin_expect(fineInl != 0u && pc.asrStats != nullptr, 0)) {
                            pc.asrStats->fineHotSpr++;
                            pc.asrStats->fineHot1Q++;
                            if (fineInl == 1u) pc.asrStats->fineInlineHit++;
                            else pc.asrStats->fineInlineScaled++;
                        }
                        if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                        continue;
                    }
                } else if (tf->mode == 3u) {
                    if (markBot) botSkip[cmdIdx >> 5] |= 1u << (cmdIdx & 31u);
                    if (cnt) st->fastSprites++;
                    if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                    continue;
                } else if (tf->mode == 2u) {
                    if (nhReplaySprMulti(r, d, inner, &fx, &pc, args, cp, cid, tpags, ti, tf, cmd,
                                         xs, ys, x0, y0, x1, y1, alpha, wantLin, wantPremult)) {
                        if (__builtin_expect(prof != nullptr, 0)) prof->tFastSpr += svcGetSystemTick() - ts;
                        continue;
                    }
                } else {
                    tf->tpag = -1;
                }
                if (cnt) st->fallTile++;
            } else if (op == NX_OP_RECT && cmd->flags == 0 && pc.fastOk) {
                uint64_t ts = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
                bool ok = nxReplayRectFast(r, d, inner, &fx, &pc, args, cp, cid, cmd, cmdIdx);
                if (__builtin_expect(prof != nullptr, 0)) prof->tFastRect += svcGetSystemTick() - ts;
                if (ok) continue;
            } else if (op == NX_OP_LINE && pc.fastOk && pc.fastTextLn && (pc.asrMask & NH_ASR_FAST_LINE) != 0u) {
                uint64_t ts = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
                bool ok = nhReplayLineFast(r, d, inner, &fx, &pc, args, cp, cid, cmd);
                if (__builtin_expect(prof != nullptr, 0)) prof->tFastLine += svcGetSystemTick() - ts;
                if (ok) {
                    if (pc.asrStats != nullptr) pc.asrStats->lineFastHit++;
                    continue;
                }
                if (__builtin_expect(prof != nullptr, 0)) prof->cLineSlow++;
            }

        slow_op:
            // Only the Omega recorder sets TERMINAL, so no additional command flags are needed for R2.
            if (__builtin_expect(op == NX_OP_SPRITE && (cmd->flags & NX_SPRITE_TERMINAL) != 0u, 0) &&
                kind == NX_PASS_SPLIT && pc.fastOk && pc.prof == nullptr && (pc.asrMask & NH_R8_PICA_BIND))
                omegaReplay(r, d, inner, &fx, &pc, args, cp, cid, cmd);
            else
                nxReplaySlowOp(r, d, inner, &fx, &pc, args, cp, cid, cmd);
            local1.tpag = -1;
            if (!picaAll && useTpagPica && (op == NX_OP_SPRITE || op == NX_OP_SPRITE_SNAP || op == NX_OP_PART_SNAP) && (uint32_t) cmd->tpag < origTpag) {
                tpagTab[(uint32_t) cmd->tpag & (NX_TPAG_SLOTS - 1u)].tpag = -1;
            }
        }
    }
    if (__builtin_expect((seg & 1u) != 0u, 0)) nhRetireEnd(r, &fx, &pc, &rr);
    if ((seg >> 1) >= rw.n) break;
    }
    nxFastEnd(r, &fx);
    flushBatch(r);
}

// The stock camera set's state test (dpTwocamOpen, ctr_drawpath_twocam.inc), and bsApp backed by the memory and target
// the frame's split was prepared beside (CtrRenderer_bsBegun's test: a surface given new storage under the same id is
// not the prepared target): dpSet's only other refusals under it are a top clip past the target's columns (nxPrepCam
// clamps every put to them) and an empty clip, which draws nothing either way. dpShift cannot refuse under it. It also
// holds dpPanelAt's every test for both panels, and with the application image at least two pixels each way, each
// panel's half view (a fill panel's whole clip) is at least a pixel each way: a committed panel fill cannot find its
// panel missing, and a camera's integer put (every recorded camera's) cannot be refused.
bool CtrNeonX_replayReady(const Renderer* renderer);
NX_COLD bool CtrNeonX_replayReady(const Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    const DpState* d = dpState;
    const BsGpu* g = bsGpu;
    const Runner* runner = renderer->runner;
    if (d == nullptr || !d->live || !d->tcOn || d->side == nullptr || g == nullptr || g->appTarget == nullptr ||
        g->target == nullptr || !r->inFrame || !r->gameProjection || runner == nullptr ||
        r->boundSurface != runner->applicationSurfaceId || drawingBothEyes(r)) return false;
    const CtrSurface* s = bsApp(r);
    return s != nullptr && s->tex.data == g->appData && s->target == g->appTarget && s->width >= 2 && s->height >= 2;
}

// A stock group has pixels on its own target but owes its copies to the panels. Only stock draw brackets can close
// it at the right boundary. The recorder must not take even a panel draw until stock has shown the group.
NX_COLD bool CtrNeonX_recordReady(const Renderer* renderer) {
    return CtrNeonX_replayReady(renderer) && (dpState->open & (1u << DP_GROUP)) == 0;
}

// NX_OP_GLYPHS's cameras (nhGlyphText, asked before any credit): each camera of `mask` on, its put for the text's ink
// the viewport's corner alone (DP_HOW_CORNER: the projection, viewport and pixel grid stay the game's under it) with
// its clip inside its target (no side column, nothing nxPrepCam clamps). A dual camera's put is the one the ink picks,
// as the stock set's (dpTwocamInOf); a text its moved view does not hold is refused. The replay binds that put
// (the base or admitted corner put), so a record drawn through an emitter's body is the stock call's.
NX_COLD bool CtrNeonX_glyphPuts(Renderer* renderer, uint8_t mask, uint32_t ink, const float* b, uint8_t* in) {
    const DpState* d = dpState;
    // A preceding immediate piece can still own the CPU projection. Stock replaces it before layout;
    // the recorder lays out before binding any put. Packet-only moved sets do not change it.
    if (mask == 0 || !CtrNeonX_recordReady(renderer) || d->open != 0 || d->moved) return false;
    int32_t dual = CtrDrawpath_twocamDual(renderer);
    if (dual < 0) return false;
    uint8_t two = (uint8_t) (dual & mask);
    if (dpTwocamInOf(d, two, ink, b) != two) return false;
    *in = two;
    for (uint32_t m = mask; m != 0; m &= m - 1u) {
        uint32_t i = (uint32_t) __builtin_ctz(m);
        if (i >= d->tcCount || !d->tcCam[i].on) return false;
        const DpPut* p = (two >> i & 1u) != 0u ? &d->tcPutIn[i] : &d->tcPut[i];
        if (p->how != DP_HOW_CORNER || p->clip[0] < p->ox || p->clip[0] >= p->clip[2] || p->clip[2] > p->ox + p->w ||
            p->clip[1] < 0 || p->clip[1] >= p->clip[3] || p->clip[3] > p->h)
            return false;
    }
    return true;
}

// NX_OP_GLYPHS under one moved or clipped camera of a custom set (nhGlyphMoved), with CtrNeonX_glyphPuts's conditions
// on the put the replay binds for it (nxPrepCam's, or its alternate for ink inside a dual camera's moved view).
NX_COLD bool CtrNeonX_glyphPutCam(Renderer* renderer, const TwoCamCamera* c, uint32_t ink, const float* b, uint8_t* in) {
    DpState* d = dpState;
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    if (!c->on || !CtrNeonX_recordReady(renderer) || d->open != 0 || d->moved) return false;
    float v[8];
    bool two = !DP_TC_INKFREE && dpTwocamView(r, d, c, v) && dpTwocamDualAt(c, v);
    if (two && (ink == 0u || dpOutOf(ink, b, v, (float) c->dx, (float) c->dy))) return false;
    *in = two ? 1u : 0u;
    DpPut p;
    memset(&p, 0, sizeof(p));
    uint32_t got = dpTwocamPut(r, d, c, two, &p);
    return got == 0 && p.how == DP_HOW_CORNER && p.clip[0] >= p.ox && p.clip[0] < p.clip[2] && p.clip[2] <= p.ox + p.w &&
           p.clip[1] >= 0 && p.clip[1] < p.clip[3] && p.clip[3] <= p.h;
}

// Out of the cameras' drawing, as a replay starts: the put set off, the placement left, the batch sent, the side stream
// spliced, so that a draw through citro3d on another target comes after everything drawn before it.
static NX_COLD void nxDpEnter(CtrRenderer* r, DpState* d) {
    if (d->setOn) dpSetOff(r, d);
    dpLeave(r, d);
    flushBatch(r);
    if (d->sideAt != 0) dpSplice(r, d, DP_SPLICE_STATE);
}

// Back on the application target, as a replay ends: the placement left, the batch sent, and the target, its viewport
// and the game's projection bound again where a draw left another bound.
static NX_COLD void nxDpBack(CtrRenderer* r, DpState* d, const BsGpu* g) {
    dpLeave(r, d);
    flushBatch(r);
    if (r->boundTarget != g->appTarget) {
        r->boundTarget = g->appTarget;
        r->boundTargetDrawn = true;
        r->clearedTarget = nullptr;
        C3D_FrameDrawOn(g->appTarget);
        applyEyeViewport(r, false);
        dpProjection(r, d);
    }
}

// A group run's one preparation (ctr_neonx_m0b.inc's nhBeginOrExtendGroup, at a run's opening: after any drain the
// opening makes, before the draw is credited or committed): true when the group target is held clean for the run until
// its slice replays. The replay's own conditions: the target (made here, at most once a game frame, never by the
// replay; it lives until the program ends) at the half view's size, with no run of the cameras' own open in it; the
// camera's view (a clear's); a projection dpRoomOf can read; a plain renderer (dpPlain, said once when not), which each
// copy and its show need (the copies' state is the recorded plain state over the same unrecorded modes, which only
// synchronous calls change, each a drain). A target not clean (made, or a run's clear not made: fresh) is cleared whole
// here by stock's dpGroupClear, and is clean only when that clear is made; the binding the clear touched is put back.
// Nothing else draws in the target before the slice replays: every other draw path is a drain first.
bool CtrNeonX_groupPrepare(Renderer* renderer);
NX_COLD bool CtrNeonX_groupPrepare(Renderer* renderer) {
    static int32_t triedFrame __attribute__((section(".data.neonx"))) = -1; // the helper pass keeps only .*.neonx
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (!CtrNeonX_replayReady(renderer)) return false;
    DpGroup* grp = dpGroupGet(d);
    if (grp == nullptr) return false;
    if (grp->target == nullptr && triedFrame != renderer->runner->frameCount) {
        triedFrame = renderer->runner->frameCount;
        dpGroupMake(r, d, grp); // (its log says made or not)
    }
    const CtrSurface* s = bsApp(r);
    GMLCamera* camera = Runner_getCameraForView(renderer->runner, 0);
    float rx, ry;
    if (grp->target == nullptr || grp->open || grp->w != (s->width >> 1) || grp->h != (s->height >> 1) || camera == nullptr ||
        camera->viewWidth <= 0 || camera->viewHeight <= 0 ||
        !dpRoomOf(dpGameProjection(r, d), s->width >> 1, s->height >> 1, 0.0f, 0.0f, &rx, &ry) || !dpPlain(r, d))
        return false;
    if (!grp->fresh) return true;
    const int16_t whole[4] = { 0, grp->rows[0], grp->w, grp->rows[1] };
    nxDpEnter(r, d);
    uint32_t got = dpGroupClear(r, d, grp, whole);
    r->citroCleanValid = false;
    nxDpBack(r, d, bsGpu);
    if (got != CTR_PLACE_DONE) return false;
    grp->fresh = false;
    return true;
}

// The target a slice's group run draws in (*out; nullptr when the slice has none), held clean since the run's opening
// (CtrNeonX_groupPrepare). False: the slice has a run whose target is not so, refused before the first emission.
static NX_COLD bool nxReplayGroupOf(DpState* d, const NxReplayArgs* args, DpGroup** out) {
    *out = nullptr;
    if (args->hasGroup == 0 || (args->flags & NH_DEFER_GROUP) == 0) return true;
    DpGroup* grp = dpGroupGet(d);
    if (grp == nullptr || grp->target == nullptr || grp->fresh) return false;
    *out = grp;
    return true;
}

// The run's pixels cleared once its copies are shown, by stock's dpGroupClear: a clear not made (the state the slice
// ended in is not plain) leaves the target to be cleared whole before the next run (fresh, its reason said once).
static NX_COLD void nxReplayGroupTail(CtrRenderer* r, DpState* d, DpGroup* grp, const int16_t box[4]) {
    (void) dpGroupClear(r, d, grp, box);
    r->citroCleanValid = false;
}

typedef struct {
    RendererVtable* table;
    const Renderer* owner;
} NxReplayDraw;

NX_INL NxReplayDraw nxReplayDrawBegin(Renderer* renderer, RendererVtable* inner) {
    NxReplayDraw saved = { renderer->vtable, ctrBsReplayDraw };
    ctrBsReplayDraw = renderer;
    renderer->vtable = inner;
    return saved;
}

NX_INL void nxReplayDrawEnd(Renderer* renderer, NxReplayDraw saved) {
    renderer->vtable = saved.table;
    ctrBsReplayDraw = saved.owner;
}

bool CtrNeonX_replay(Renderer* renderer, RendererVtable* inner, const NxReplayArgs* args);
NX_COLD bool CtrNeonX_replay(Renderer* renderer, RendererVtable* inner, const NxReplayArgs* args) {
    if (args->cmdN == 0) return true;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    BsGpu* g = bsGpu;
    // Before the first emission: none of the slice is drawn and the renderer is left as it is; the recorder reads its
    // state back (unreachable while every record waits for CtrNeonX_replayReady, every change to it is a drain, and a
    // group run's target is held clean from its opening, CtrNeonX_groupPrepare).
    DpGroup* grp;
    if (!CtrNeonX_replayReady(renderer) || !nxReplayGroupOf(d, args, &grp)) return false;
    NxReplayProf* prof = args->prof;
    uint64_t tp0 = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;

    NxReplayDraw savedDraw = nxReplayDrawBegin(renderer, inner);
    VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
    Instance* savedInst = vm != nullptr ? vm->currentInstance : nullptr;
    if (vm != nullptr) vm->currentInstance = nullptr;
    // The slice's admitted entries (ctr_neonx_m0b.inc's nxAdmit): a slow op calls the renderer entry each draw was
    // admitted under, never whatever the table under the cameras holds by now. renderer->vtable stays the inner table.
    RendererVtable term = *inner;
    if (args->term.s != nullptr) term.drawSprite = args->term.s;
    if (args->term.p != nullptr) term.drawSpritePart = args->term.p;
    if (args->term.pc != nullptr) term.drawSpritePartColor = args->term.pc;
    if (args->term.pos != nullptr) term.drawSpritePos = args->term.pos;
    inner = &term;

    nxDpEnter(r, d);
    ctrTcSetIn = 0;
    (void) nhNextTpagGen(args->tpagFast);

    GMLCamera* camera = renderer->runner != nullptr ? Runner_getCameraForView(renderer->runner, 0) : nullptr;
    bool canCull = r->gameProjection && camera != nullptr && camera->viewAngle == 0.0f && args->cx > 0.0f && args->cy > 0.0f;

    bool doPutIn = !DP_TC_INKFREE;
    nhPutInN = 0u;
    NxCamPrep baseCams[TWOCAM_MAX];
    uint32_t baseCount = args->pair->count > TWOCAM_MAX ? TWOCAM_MAX : args->pair->count;
    uint8_t topMask = 0, botMask = 0;
    for (uint32_t i = 0; i < baseCount; i++) {
        nxPrepCam(r, d, &args->pair->cam[i], args->viewX, args->viewY, args->cx, args->cy, canCull, doPutIn, &baseCams[i]);
        if (baseCams[i].ok || (args->glyphBaseIn & (1u << i)) != 0) {
            if (baseCams[i].panel == 0) topMask |= (uint8_t) (1u << i);
            else botMask |= (uint8_t) (1u << i);
        }
    }

    NxCamPrep extraPreps[NX_MAX_EXTRA_CAMS];
    uint32_t extraN = 0;
    uint8_t fillPanels = args->fillPanels;
    uint32_t cmdN = args->cmdN;
    if (args->useBuckets) {
        extraN = args->extraCamN;
    } else {
        for (uint32_t i = 0; i < cmdN; i++) {
            if (__builtin_expect(args->cmds[i].op == NX_OP_FILL_PANEL, 0)) fillPanels |= args->cmds[i].mask;
            if ((args->cmds[i].mask & 0x80u) != 0) {
                const NxCustomSet* cs = &args->customSets[args->cmds[i].customIdx];
                uint32_t end = (uint32_t) cs->first + (uint32_t) cs->count;
                if (end > extraN) extraN = end;
            }
        }
    }
    if (extraN > NX_MAX_EXTRA_CAMS) extraN = NX_MAX_EXTRA_CAMS;
    for (uint32_t k = 0; k < extraN; k++) {
        nxPrepCam(r, d, &args->extraCams[k], args->viewX, args->viewY, args->cx, args->cy, canCull, doPutIn, &extraPreps[k]);
    }

    NxGpuState curSt;
    CtrNeonX_captureState(renderer, &curSt);
    if (__builtin_expect(prof != nullptr, 0)) prof->tPrep += svcGetSystemTick() - tp0;

    DpGroup* grpDrawn = nullptr;
    int16_t grpClrBox[4];
    grpClrBox[0] = grpClrBox[1] = grpClrBox[2] = grpClrBox[3] = 0;
    if (__builtin_expect(grp != nullptr, 0)) {
        {
            int16_t bx0 = args->groupBox[0], by0 = args->groupBox[1];
            int16_t bx1 = args->groupBox[2], by1 = args->groupBox[3];
            if (bx0 < 0) bx0 = 0;
            if (bx1 > grp->w) bx1 = grp->w;
            if (by0 < grp->rows[0]) by0 = grp->rows[0];
            if (by1 > grp->rows[1]) by1 = grp->rows[1];
            if (bx0 < bx1 && by0 < by1) {
                const uint16_t* gbk = args->useBuckets ? args->buckets[NX_BUCKET_GROUP] : nullptr;
                uint32_t gbn = args->useBuckets ? args->bucketN[NX_BUCKET_GROUP] : 0u;
                // Slice 1: PC rows [max(0, by0), by1) (main view, zero dpAboveBatch double draw!)
                if (by1 > 0) {
                    int16_t c1[4];
                    c1[0] = bx0; c1[1] = by0 > 0 ? by0 : 0; c1[2] = bx1; c1[3] = by1;
                    if (dpPlaceOn(r, d, grp->target, grp->rows, c1, 0u) == DP_PLACED) {
                        d->above = false;
                        NxCamPrep gc;
                        memset(&gc, 0, sizeof(gc));
                        gc.putInIdx = 0xFFu;
                        gc.ok = 1;
                        gc.minX = args->viewX + (float) (c1[0] - 3) * args->cx;
                        gc.maxX = args->viewX + (float) (c1[2] + 3) * args->cx;
                        gc.minY = args->viewY + (float) (c1[1] - 3) * args->cy;
                        gc.maxY = args->viewY + (float) (c1[3] + 3) * args->cy;
                        nxReplayPass(r, d, inner, args, 0u, &gc, 1u, 1u, extraPreps, &curSt, gbk, gbn, false, NX_PASS_GROUP, 0.0f, nullptr, nullptr);
                    }
                }
                // Slice 2: PC rows [by0, 0) ONLY if groupBox reaches above PC row 0 (shift y down by -grp->rows[0]*cy!)
                if (by0 < 0 && grp->rows[0] < 0) {
                    int16_t top = grp->rows[0];
                    int16_t r2[2];
                    r2[0] = 0; r2[1] = (int16_t) (grp->rows[1] - top);
                    int16_t c2[4];
                    c2[0] = bx0; c2[1] = (int16_t) (by0 - top); c2[2] = bx1; c2[3] = (int16_t) (-top);
                    if (dpPlaceOn(r, d, grp->target, r2, c2, 0u) == DP_PLACED) {
                        d->above = false;
                        NxCamPrep gc;
                        memset(&gc, 0, sizeof(gc));
                        gc.putInIdx = 0xFFu;
                        gc.ok = 1;
                        gc.minX = args->viewX + (float) (bx0 - 3) * args->cx;
                        gc.maxX = args->viewX + (float) (bx1 + 3) * args->cx;
                        gc.minY = args->viewY + (float) (by0 - 3) * args->cy;
                        gc.maxY = args->viewY + 3.0f * args->cy;
                        nxReplayPass(r, d, inner, args, 0u, &gc, 1u, 1u, extraPreps, &curSt, gbk, gbn, false, NX_PASS_GROUP, (float) (-top) * args->cy, nullptr, nullptr);
                    }
                }
                grpDrawn = grp;
                grpClrBox[0] = bx0; grpClrBox[1] = by0; grpClrBox[2] = bx1; grpClrBox[3] = by1;
                r->citroCleanValid = false;
            }
        }
    }

    uint32_t botSkipBuf[(NX_MAX_CMDS + 31u) / 32u];
    float botBounds[4];
    uint32_t* botSkipPtr = nullptr;
    if ((args->flags & NH_REPLAY_V4) != 0 && canCull && (topMask != 0 || extraN != 0) && (botMask != 0 || extraN != 0)) {
        float bMinX = 1.0e30f, bMinY = 1.0e30f, bMaxX = -1.0e30f, bMaxY = -1.0e30f;
        bool anyBot = false;
        for (uint32_t i = 0; i < baseCount; i++) {
            if (baseCams[i].ok && baseCams[i].panel == 1u) {
                if (baseCams[i].minX < bMinX) bMinX = baseCams[i].minX;
                if (baseCams[i].minY < bMinY) bMinY = baseCams[i].minY;
                if (baseCams[i].maxX > bMaxX) bMaxX = baseCams[i].maxX;
                if (baseCams[i].maxY > bMaxY) bMaxY = baseCams[i].maxY;
                anyBot = true;
            }
        }
        for (uint32_t k = 0; k < extraN; k++) {
            if (extraPreps[k].ok && extraPreps[k].panel == 1u) {
                if (extraPreps[k].minX < bMinX) bMinX = extraPreps[k].minX;
                if (extraPreps[k].minY < bMinY) bMinY = extraPreps[k].minY;
                if (extraPreps[k].maxX > bMaxX) bMaxX = extraPreps[k].maxX;
                if (extraPreps[k].maxY > bMaxY) bMaxY = extraPreps[k].maxY;
                anyBot = true;
            }
        }
        if (anyBot) {
            botBounds[0] = bMinX; botBounds[1] = bMinY; botBounds[2] = bMaxX; botBounds[3] = bMaxY;
            memset(botSkipBuf, 0, ((cmdN + 31u) >> 5) * sizeof(uint32_t));
            botSkipPtr = botSkipBuf;
        }
    }

    // Helper: check whether all base cameras in `pmask` have pairwise disjoint clips.
    // When disjoint (e.g. the battle room's Bottom Arena + HUD) and no custom cams, replay one camera
    // per pass so dpPutSet runs once per camera (zero mid-pass Arena<->HUD ping-pong flushes!).
    for (uint32_t pan = 0; pan < 2u; pan++) {
        uint8_t pmask = pan == 0u ? topMask : botMask;
        bool panelFill = (fillPanels & (1u << pan)) != 0;
        if (pmask == 0 && extraN == 0 && !panelFill) continue;
        bool splitCams = (fillPanels == 0 && extraN == 0 && pmask != 0 && (pmask & (pmask - 1u)) != 0);
        if (splitCams) {
            for (uint32_t i = 0; i < baseCount && splitCams; i++) {
                if ((pmask >> i & 1u) == 0) continue;
                const int16_t* a = baseCams[i].put.clip;
                for (uint32_t j = i + 1; j < baseCount; j++) {
                    if ((pmask >> j & 1u) == 0) continue;
                    const int16_t* b = baseCams[j].put.clip;
                    if (a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3]) { splitCams = false; break; }
                }
            }
        }
        if (splitCams) {
            for (uint32_t m = pmask; m != 0; m &= m - 1u) {
                uint32_t ci = (uint32_t) __builtin_ctz(m);
                const uint16_t* bk = args->useBuckets ? args->buckets[ci] : nullptr;
                uint32_t bn = args->useBuckets ? args->bucketN[ci] : 0u;
                nxReplayPass(r, d, inner, args, pan, baseCams, baseCount, (uint8_t) (1u << ci), extraPreps, &curSt, bk, bn, canCull, NX_PASS_SPLIT, 0.0f, botSkipPtr, botSkipPtr != nullptr ? botBounds : nullptr);
            }
        } else {
            uint32_t pb = TWOCAM_MAX + pan;
            const uint16_t* bk = args->useBuckets ? args->buckets[pb] : nullptr;
            uint32_t bn = args->useBuckets ? args->bucketN[pb] : 0u;
            nxReplayPass(r, d, inner, args, pan, baseCams, baseCount, pmask, extraPreps, &curSt, bk, bn, canCull, NX_PASS_SPLIT, 0.0f, botSkipPtr, botSkipPtr != nullptr ? botBounds : nullptr);
        }
    }

    if (__builtin_expect(grpDrawn != nullptr, 0)) nxReplayGroupTail(r, d, grpDrawn, grpClrBox);

    uint64_t tp1 = __builtin_expect(prof != nullptr, 0) ? svcGetSystemTick() : 0;
    nxDpBack(r, d, g);
    if (memcmp(&curSt, args->endState, sizeof(NxGpuState)) != 0) {
        CtrNeonX_applyState(renderer, inner, &curSt, args->endState);
    }
    renderer->drawFont = args->endFont;
    renderer->drawHalign = args->endHalign;
    renderer->drawValign = args->endValign;
    renderer->drawColor = args->endDrawColor;
    renderer->drawAlpha = args->endDrawAlpha;

    int32_t appId = renderer->runner != nullptr ? renderer->runner->applicationSurfaceId : -1;
    if (appId >= 0 && (uint32_t) appId < r->surfaceCount) {
        r->surfaces[appId].drawnSinceSplit = true;
        r->surfaces[appId].version = ++r->contentSerial;
    }

    if (vm != nullptr) vm->currentInstance = savedInst;
    nxReplayDrawEnd(renderer, savedDraw);
    if (args->stats != nullptr) {
        args->stats->replays++;
        args->stats->cmdsTotal += cmdN;
        if (cmdN > args->stats->cmdsMax) args->stats->cmdsMax = cmdN;
    }
    if (__builtin_expect(prof != nullptr, 0)) prof->tPrep += svcGetSystemTick() - tp1;
    return true;
}

// ---[ The admission's renderer half (ctr_neonx_m0b.inc's nxAdmit, step 4) ]---
// Whether `entry` is this renderer's own entry for `slot` (the normal and frame-skip forms, and bonepulse's while
// bonegate has them on: ctr_bonegate.inc's four), and if so whether that entry would act on something a replay cannot
// give it, read at the call: the trackpad pen's record, the dialogue recording, bonepulse's listed objects, game over's
// SOUL note (goDrawSprite, through the sprite target CtrGameover_fuseSprite) or Magic's and Arrow's item and verdict
// (CtrMagic_tagReplayItem, their own test). Any of them keeps the draw the cameras' own, through their entry.
extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
// Whole sprites use Arrow's terminal; parts and four-corner calls use Magic's unwrapped verdict test alone.
int32_t __wrap_CtrMagic_tagReplayItem(struct Renderer* renderer, int32_t item);
int32_t __real_CtrMagic_tagReplayItem(struct Renderer* renderer, int32_t item);
static struct {
    const DataWin* dw;
    int32_t heart, fake, gameover;
} nxNames __attribute__((section(".bss.neonx")));
// The names, in Neon-X's own read-only section (the late unit owns its constants: vine_extract.py's neonx sections).
static const char nxNameStr[3][14] __attribute__((section(".rodata.neonx"))) = { "obj_heart", "obj_fakeheart", "room_gameover" };

static NX_COLD void nxBindNames(const DataWin* dw) {
    nxNames.dw = dw;
    nxNames.heart = nxNames.fake = nxNames.gameover = -1;
    for (uint32_t o = 0; dw != nullptr && dw->objt.count > o; o++) {
        const char* name = dw->objt.objects[o].name;
        if (name == nullptr) continue;
        if (strcmp(name, nxNameStr[0]) == 0) nxNames.heart = (int32_t) o;
        else if (strcmp(name, nxNameStr[1]) == 0) nxNames.fake = (int32_t) o;
    }
    for (uint32_t i = 0; dw != nullptr && dw->room.count > i; i++) {
        const char* name = dw->room.rooms[i].name;
        if (name != nullptr && strcmp(name, nxNameStr[2]) == 0) nxNames.gameover = (int32_t) i;
    }
}

// The fine runs' watch (firebreak, the code above: UNDERTALE Old, release and lab alike): fbrWatch stands in the
// renderer's own sprite slot while a run's first draw is armed, keeps that draw's arguments and passes it on unchanged
// to the entry it saved. Admission walks past it to that entry (nxAdmitS): a recorded draw never reaches it, so the
// run's proof (CtrUtk_plainReady: exactly one draw seen) fails and the runner draws the run's draws the full way, each
// recorded, which is the picture a proven fine run makes by construction.
typedef void (*NxFbrSprite)(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
#if defined(UTK_PLAIN_RUNS) && defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && ASG_FORCE_SPLIT == 0
const void* const CtrNeonX_fbrWatch __attribute__((section(".rodata.neonx"))) = (const void*) fbrWatchAt;
NxFbrSprite const* const CtrNeonX_fbrSaved __attribute__((section(".rodata.neonx"))) = &CtrFbr_runState.saved;
#else
const void* const CtrNeonX_fbrWatch __attribute__((section(".rodata.neonx"))) = nullptr;
NxFbrSprite const* const CtrNeonX_fbrSaved __attribute__((section(".rodata.neonx"))) = nullptr;
#endif

// The border's part entries (fbrPart, fbrPartE: the part slot holds one only while the border script runs, the code
// above) draw what the entry each stands in for draws (bpDrawSpritePart, e5xDrawSpritePart) and change what it would
// change: their contract, checked part by part in the UTA_SHADOW build. Admission walks past one to that entry
// (nxAdmitSlot), which the slot holds again once the script returns, and the slice replays the draw under it.
#if defined(UTK_PLAIN_RUNS) && defined(ENABLE_WAD16) && defined(CTRPORT_TARGET_O3DS) && ASG_FORCE_SPLIT == 0 && defined(CTRPORT_AOT)
const void* const CtrNeonX_fbrParts[2][2] __attribute__((section(".rodata.neonx"))) = {
    { (const void*) fbrPartAt, (const void*) fbrBpPart }, { (const void*) fbrPartEAt, (const void*) fbrE5xPart } };
#else
const void* const CtrNeonX_fbrParts[2][2] __attribute__((section(".rodata.neonx"))) = { { nullptr, nullptr }, { nullptr, nullptr } };
#endif

// A bone piece's place (bonepulse's object list, bonePieceDx): -1 not one, -2 the list not looked up yet.
static NX_COLD int32_t nxBonePiece(const Instance* owner) {
    if (bonePieceObj[0] == -2) return -2;
    for (int32_t i = 0; BONEPULSE_OBJECTS > i; i++) {
        if (owner->objectIndex == bonePieceObj[i]) return i;
    }
    return -1;
}

// The axes bonepulse moves a bone piece's draws in (bonePieceAxes: 1 x, 2 y), 0 for any other owner.
NX_COLD uint32_t CtrNeonX_boneAxes(const Instance* owner) {
    int32_t i = owner != nullptr && owner->objectIndex >= 0 ? nxBonePiece(owner) : -1;
    return i >= 0 ? bonePieceAxes[i] : 0u;
}

// bonePieceDx's move for a recorded bone piece's draw, on the target bound now (each panel's at replay), from its
// owner's place at the draw: the same tests and arithmetic (gridActive, gridExcess) on the same grid map, the owner's
// read never made again. updateGridMap by its assembler name, as Pixgrid_refs names it: no new call in GCC's graph.
void nxUpdateGridMapAt(CtrRenderer* r) __asm__("updateGridMap");
static NX_COLD void nxBoneSnapAt(CtrRenderer* r, float ix, float iy, uint32_t axes, float* dx, float* dy) {
    *dx = 0.0f;
    *dy = 0.0f;
    if (r->gridHold != 0) return;
    if (r->gridMap.surface != r->boundSurface) nxUpdateGridMapAt(r);
    if (!r->gridMap.on) return;
    if ((axes & 2u) != 0 && r->gridMap.y) {
        float s = r->gridMap.ky * iy + r->gridMap.oy;
        int32_t first = 16384 - (int32_t) (16384.5f - s);
        *dy = -(s - (float) (first & ~1)) * r->gridMap.invKy;
    }
    if ((axes & 1u) == 0 || !r->gridMap.x) return;
    float s = r->gridMap.kx * ix + r->gridMap.ox;
    int32_t first = 16384 - (int32_t) (16384.5f - s);
    *dx = -(s - (float) (first & ~1)) * r->gridMap.invKx;
}

// The axes bonepulse moves a rectangle or line drawn now in (ctr_neonx.h): its entry is the renderer's (bonepulse's, in
// its normal or frame-skip form) and the owner a listed bone piece in its Draw event, bonePieceDx's test.
NX_COLD uint32_t CtrNeonX_boneGeom(Renderer* renderer, const void* entry, const Instance* owner) {
    if (entry != (const void*) BP_DRAWRECTANGLE && entry != (const void*) BP_SKIP_DRAWRECTANGLE &&
        entry != (const void*) BP_DRAWLINE && entry != (const void*) BP_SKIP_DRAWLINE &&
        entry != (const void*) BP_DRAWLINECOLOR && entry != (const void*) BP_SKIP_DRAWLINECOLOR) return 0u;
    const VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
    if (owner == nullptr || owner->objectIndex < 0 || vm == nullptr || vm->currentEventType != EVENT_DRAW) return 0u;
    int32_t i = nxBonePiece(owner);
    return i == -2 ? (uint32_t) NX_BONE_UNLISTED : i >= 0 ? bonePieceAxes[i] : 0u;
}

// The SOUL's draws go through the game-over unit's sprite entry (ctr_gameoverscreen.inc, goDrawSprite): moved in game
// over (the cameras' own: NX_TERM_HEART), else drawn as they came with a latch the caller takes ahead (NX_TERM_HEART_SEEN).
// A bone piece's draw through bonepulse's entry moves only in its owner's Draw event (bonePieceDx): a sprite or a part
// there is recorded with its owner's place (NX_TERM_BONE_SNAP; NX_OP_SPRITE_SNAP, NX_OP_PART_SNAP), a part-colour stays
// the cameras' own; outside the Draw event bonepulse passes the draw on unmoved.
bool CtrGameover_soulMoves(void);
NX_HOT uint32_t CtrNeonX_terminal(Renderer* renderer, uint32_t slot, const void* entry, const Instance* owner, int32_t item) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    bool bone, heart = false, snap = false;
    if (slot == NX_SLOT_S) {
        bone = entry == (const void*) BP_DRAWSPRITE || entry == (const void*) BP_SKIP_DRAWSPRITE;
        if (!bone && entry != (const void*) e5xDrawSprite && entry != (const void*) ABQ(skipDrawSprite)) return NX_TERM_UNKNOWN;
    } else if (slot == NX_SLOT_P) {
        bone = entry == (const void*) BP_DRAWSPRITEPART || entry == (const void*) BP_SKIP_DRAWSPRITEPART;
        if (!bone && entry != (const void*) e5xDrawSpritePart && entry != (const void*) ABQ(skipDrawSpritePart)) return NX_TERM_UNKNOWN;
    } else if (slot == NX_SLOT_PC) {
        bone = entry == (const void*) BP_DRAWSPRITEPARTCOLOR || entry == (const void*) BP_SKIP_DRAWSPRITEPARTCOLOR;
        if (!bone && entry != (const void*) e5xDrawSpritePartColor && entry != (const void*) ABQ(skipDrawSpritePartColor))
            return NX_TERM_UNKNOWN;
    } else {
        bone = false;
        if (entry != (const void*) e5xDrawSpritePos && entry != (const void*) ABQ(skipDrawSpritePos)) return NX_TERM_UNKNOWN;
    }
    if (nxPenArmed) return NX_TERM_PEN;
    if (r->dlg.armed) return NX_TERM_DLG;
    VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
    if (owner != nullptr) {
        int32_t obj = owner->objectIndex;
        if (bone && obj >= 0 && vm != nullptr && vm->currentEventType == EVENT_DRAW) {
            int32_t piece = nxBonePiece(owner);
            // (-2: its first draw looks up.) A piece's sprite (S) or part (P: R18, NX_OP_PART_SNAP) snaps from its
            // owner's place; any other call of a piece is refused.
            if (piece == -2 || (piece >= 0 && slot != NX_SLOT_S && slot != NX_SLOT_P)) return NX_TERM_BONE;
            snap = piece >= 0;
        }
        if (slot == NX_SLOT_S) {
            if (nxNames.dw != renderer->dataWin) nxBindNames(renderer->dataWin);
            if (obj >= 0 && (obj == nxNames.heart || obj == nxNames.fake)) {
                if (CtrGameover_soulMoves()) return NX_TERM_HEART;
                heart = true;
            }
        }
    }
    // Magic's own test reads the drawing instance: give it the draw's owner (a batch's first position) for the call.
    Instance* was = vm != nullptr ? vm->currentInstance : nullptr;
    if (vm != nullptr) vm->currentInstance = (Instance*) owner;
    int32_t tagged = slot == NX_SLOT_S ? __wrap_CtrMagic_tagReplayItem(renderer, item)
                                      : __real_CtrMagic_tagReplayItem(renderer, item);
    if (vm != nullptr) vm->currentInstance = was;
    if (tagged != item) { // (a SOUL and the four-point and four-colour calls stay the cameras')
        if ((uint32_t) tagged < NX_MAGIC_ITEM_BIT && (uint32_t) tagged >= r->originalTpagCount && slot == NX_SLOT_S && !heart && !snap)
            return NX_TERM_MAGIC_ART;
        if (tagged != (item | NX_MAGIC_ITEM_BIT) || heart || slot > NX_SLOT_P) return NX_TERM_MAGIC;
        return snap ? NX_TERM_MAGIC_SNAP : NX_TERM_MAGIC_KEEP;
    }
    if (heart) return NX_TERM_HEART_SEEN;
    if (snap) return NX_TERM_BONE_SNAP;
    return NX_TERM_OK;
}

const NxTermFastCtx* CtrNeonX_termFastCtx(const Renderer* renderer);
NX_COLD const NxTermFastCtx* CtrNeonX_termFastCtx(const Renderer* renderer) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    nhTermFastCtx.framePtr = &r->frame;
    nhTermFastCtx.boundSurfPtr = &r->boundSurface;
    nhTermFastCtx.penArmedPtr = &nxPenArmed;
    nhTermFastCtx.dlgArmedPtr = &r->dlg.armed;
    nhTermFastCtx.inFramePtr = &r->inFrame;
    nhTermFastCtx.slots = nhTermOk;
    return &nhTermFastCtx;
}

// Whether a frame in this room may record: never game over's room (its Split Draw goes through goDrawSprite whole).
NX_COLD bool CtrNeonX_roomAdmits(const Renderer* renderer) {
    if (renderer->runner == nullptr) return false;
    if (nxNames.dw != renderer->dataWin) nxBindNames(renderer->dataWin);
    return renderer->runner->currentRoomIndex != nxNames.gameover;
}

// ===[ Split waving-rows surface-sprite batcher (G91's melt, G47; Neon-H R19) ]===
// STRICT vine_extract rules: NO string literals, NO const array initializers, NO jump tables;
// all code in .text.neonx_cold, all statics in .bss.neonx.
typedef struct {
    float x0, y0, x1, y1, u0, v0, u1, v1;
} NhWaverQuad;
static NhWaverQuad nhWaverSpan[256] __attribute__((section(".bss.neonx")));

NX_COLD bool CtrNeonX_utkWaverPrep(Renderer* renderer, const void* innerPart, const Instance* owner, int32_t tpagIndex) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (r == nullptr || renderer->dataWin == nullptr || renderer->runner == nullptr) return false;
    if (tpagIndex < (int32_t) r->originalTpagCount || (uint32_t) tpagIndex >= renderer->dataWin->tpag.count) return false;
    if (innerPart != (const void*) e5xDrawSpritePart && innerPart != (const void*) BP_DRAWSPRITEPART) return false;
    if (CtrNeonX_terminal(renderer, NX_SLOT_P, innerPart, owner, tpagIndex) != NX_TERM_OK) return false;
    if (!r->inFrame || r->boundTarget == nullptr ||
        (r->shaderFx != SHADER_FX_NONE && !r->fxSuspended) ||
        r->palKind != PAL_NONE || r->palNextB != nullptr ||
        r->smart.emitting || r->magnifier.active || recordingSurface(r) != nullptr ||
        r->addHold.mode == ADD_HOLD_EMITTING || r->spillLoadPending || drawingBothEyes(r))
        return false;
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (shopTracing()) return false;
#endif
    if (r->boundSurface < 0 || (uint32_t) r->boundSurface >= r->surfaceCount) return false;
    const CtrSurface* bound = &r->surfaces[r->boundSurface];
    if (bound->skipRec != nullptr || bound->lazy != nullptr) return false;
    const TexturePageItem* tpag = &renderer->dataWin->tpag.items[tpagIndex];
    if (tpag->texturePageId >= 0) return false;
    int32_t slot = -2 - tpag->texturePageId;
    if (slot < 0 || slot >= arrlen(r->surfaceSprites) || r->surfaceSprites[slot] == nullptr) return false;
    int32_t sid = r->surfaceSprites[slot]->surfaceId;
    if (sid < 0 || (uint32_t) sid >= r->surfaceCount) return false;
    const CtrSurface* sf = &r->surfaces[sid];
    if (!sf->used || sf->recorded || sf->windowed || sf->skipRec != nullptr || sf->lazy != nullptr ||
        sf->parked != nullptr || sf->spilled)
        return false;
    return true;
}

static NX_COLD void nhWaverFlush(CtrRenderer* r, C3D_Tex* tex, uint32_t spanN, bool multiSafe, CtrColor c) {
    if (spanN == 0) return;
    CtrVertex* v = reserveBatch(r, tex, spanN * 6u, multiSafe, spanN);
    if (v == nullptr) return;
    if (r->boundSurface >= 0 && spanN > 1u) {
        r->contentSerial += spanN - 1u;
        r->surfaces[r->boundSurface].version = r->contentSerial;
    }
    const float z = r->vertexZ;
    const bool quads = r->batchQuads;
    for (uint32_t i = 0; i < spanN; i++) {
        const NhWaverQuad* q = &nhWaverSpan[i];
        setVertex(&v[0], q->x0, q->y0, z, q->u0, q->v0, c);
        setVertex(&v[1], q->x1, q->y0, z, q->u1, q->v0, c);
        setVertex(&v[2], q->x1, q->y1, z, q->u1, q->v1, c);
        if (quads) {
            setVertex(&v[3], q->x0, q->y1, z, q->u0, q->v1, c);
            v += 4;
        } else {
            setVertex(&v[3], q->x0, q->y0, z, q->u0, q->v0, c);
            setVertex(&v[4], q->x1, q->y1, z, q->u1, q->v1, c);
            setVertex(&v[5], q->x0, q->y1, z, q->u0, q->v1, c);
            v += 6;
        }
    }
}

NX_COLD void CtrNeonX_utkWaverEmit(Renderer* renderer, int32_t tpagIndex, const NxWaverRow* rows, uint32_t count,
                                   uint32_t colour, float alpha) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    RENDER_TIMED(r, TIME_DRAW);
    CtrColor c = makeColor(colour, alpha);
    // Match e5xDrawSpritePart pre-ABQ skip, then ABQ alpha byte truncation on (0, 1).
    if (c.a == 0 && e5xNoop(renderer)) return;
    if (alpha > 0.0f && alpha < 1.0f) c.a = (uint8_t) (alpha * 255.0f);
    TexturePageItem* rowTpag = nullptr;
    CtrPage* page = acquireTpagPage(r, tpagIndex, &rowTpag);
    if (page == nullptr) return;
    if (c.a == 0 && transparentDrawIsNoop(r)) return;
    CtrColor cs[4];
    cs[0] = cs[1] = cs[2] = cs[3] = c;
    if (page->tilesX != 1 || page->tilesY != 1 || page->tiles == nullptr || !page->tiles[0].valid ||
        recordedPageSurface(r, page) != nullptr) {
        for (uint32_t k = 0; k < count; k++) {
            const NxWaverRow* row = &rows[k];
            float px[4], py[4];
            px[0] = px[3] = row->x; px[1] = px[2] = row->x + row->sw;
            py[0] = py[1] = row->y; py[2] = py[3] = row->y + row->sh;
            float sx0 = (float) rowTpag->sourceX + row->sx;
            float sy0 = (float) rowTpag->sourceY + row->sy;
            emitPageRegion(r, page, sx0, sy0, sx0 + row->sw, sy0 + row->sh, px, py, cs);
        }
        return;
    }
    C3D_Tex* tex = &page->tiles[0].tex;
    const float tileW = (float) page->tileW;
    const float tileH = (float) page->tileH;
    const float invH = 1.0f / tileH;
    const float srcX = (float) rowTpag->sourceX;
    const float srcY = (float) rowTpag->sourceY;
    const bool doGrid = (r->gridHold == 0 && gridActive(r));
    const bool linear = r->filterOverride != 0 ? r->filterOverride == FILTER_LINEAR : r->base.texFilter;
    const bool doPcRaster = doGrid && !linear && gridPcPlace(r) && gridPcLattice(r);
    const bool doCull = r->gameProjection;
    const C3D_Mtx* cm = CTR_CULL_VIEW(r);
    const bool orthoCull = doCull && cm->r[0].y == 0.0f && cm->r[1].x == 0.0f &&
                           cm->r[3].x == 0.0f && cm->r[3].y == 0.0f && cm->r[3].w > 0.0f;
    const float m00 = cm->r[0].x, m03 = cm->r[0].w;
    const float m11 = cm->r[1].y, m13 = cm->r[1].w;
    const float mw = cm->r[3].w, nmw = -mw;
    uint32_t spanN = 0;
    bool spanMulti = false;
    float lastSx = -1.0f, lastSw = -1.0f, cachedU0 = 0.0f, cachedU1 = 0.0f;
    for (uint32_t k = 0; k < count; k++) {
        const NxWaverRow* row = &rows[k];
        float x0 = row->x, y0 = row->y;
        float x1 = x0 + row->sw, y1 = y0 + row->sh;
        if (orthoCull) {
            float cx0 = m00 * x0 + m03, cx1 = m00 * x1 + m03;
            if ((nmw > cx0 && nmw > cx1) || (cx0 > mw && cx1 > mw)) continue;
            float cy0 = m11 * y0 + m13, cy1 = m11 * y1 + m13;
            if ((nmw > cy0 && nmw > cy1) || (cy0 > mw && cy1 > mw)) continue;
        } else if (doCull) {
            float px[4], py[4];
            px[0] = px[3] = x0; px[1] = px[2] = x1;
            py[0] = py[1] = y0; py[2] = py[3] = y1;
            if (quadOutsideView(r, px, py)) continue;
        }
        float sx0 = srcX + row->sx;
        float sy0 = srcY + row->sy;
        float sx1 = sx0 + row->sw;
        float sy1 = sy0 + row->sh;
        if (doGrid) {
            float px[4], py[4], gx[4], gy[4];
            px[0] = px[3] = x0; px[1] = px[2] = x1;
            py[0] = py[1] = y0; py[2] = py[3] = y1;
            if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) {
                x0 = gx[0]; x1 = gx[1]; y0 = gy[0]; y1 = gy[2];
            }
        }
        float u0, u1;
        if (row->sx == lastSx && row->sw == lastSw) {
            u0 = cachedU0; u1 = cachedU1;
        } else {
            lastSx = row->sx; lastSw = row->sw;
            u0 = cachedU0 = sx0 / tileW;
            u1 = cachedU1 = sx1 / tileW;
        }
        float v0 = sy0 * invH;
        float v1 = sy1 * invH;
        if (doPcRaster) {
            float px[4], py[4];
            px[0] = px[3] = x0; px[1] = px[2] = x1;
            py[0] = py[1] = y0; py[2] = py[3] = y1;
            GridPcRaster g;
            if (gridPcRasterBegin(r, &g, px, py, sx0, sy0, sx1, sy1, cs)) {
                if (g.x.on) {
                    float ea = gridPcBoundary(g.x.pa), eb = gridPcBoundary(g.x.pb);
                    float a = (ea - g.x.o) * g.x.invK, b = (eb - g.x.o) * g.x.invK;
                    if (a == b) continue;
                    x0 = a; x1 = b;
                    u0 = (g.x.ua + (ea - g.x.pa) * g.x.perPixel) / tileW;
                    u1 = (g.x.ua + (eb - g.x.pa) * g.x.perPixel) / tileW;
                }
                if (g.y.on) {
                    float ea = gridPcBoundary(g.y.pa), eb = gridPcBoundary(g.y.pb);
                    float a = (ea - g.y.o) * g.y.invK, b = (eb - g.y.o) * g.y.invK;
                    if (a == b) continue;
                    y0 = a; y1 = b;
                    v0 = (g.y.ua + (ea - g.y.pa) * g.y.perPixel) * invH;
                    v1 = (g.y.ua + (eb - g.y.pa) * g.y.perPixel) * invH;
                }
            }
        }
        bool multiSafe = v0 >= MULTI_MIN_V && v1 >= MULTI_MIN_V && 1.0f >= v0 && 1.0f >= v1;
        if (spanN != 0 && (spanMulti != multiSafe || spanN >= 256u)) {
            nhWaverFlush(r, tex, spanN, spanMulti, c);
            spanN = 0;
        }
        spanMulti = multiSafe;
        NhWaverQuad* q = &nhWaverSpan[spanN++];
        q->x0 = x0; q->y0 = y0; q->x1 = x1; q->y1 = y1;
        q->u0 = u0; q->v0 = v0; q->u1 = u1; q->v1 = v1;
    }
    nhWaverFlush(r, tex, spanN, spanMulti, c);
}

// ===[ Asriel port, part 1: Original's default-draw fine batch (NH_ASR_ORIG_BATCH; runner.c's nhOrigBatchRun) ]===
// A run of one object's instances with no Draw event, each drawn as Renderer_drawSelf would draw it, straight to the
// application surface from the item's page tiles (and its SeamCopy) in one NxFast setup. Only where the stock path
// would draw each through e5xDrawSprite's fine clean branch: nhOrigStateOk is that branch's admission.
#ifndef CTRPORT_M0B_T1
#define NH_ORIG_COUNT(i, n) (CtrAsr_origStats[i] += (n))
#else
#define NH_ORIG_COUNT(i, n) ((void) 0)
#endif
static NX_COLD bool nhOrigStateOk(const CtrRenderer* r, int32_t tpagIndex) {
    if (!r->inFrame || !r->gameProjection || r->topRightTarget != nullptr || r->boundTarget == nullptr ||
        r->base.runner == nullptr || r->base.dataWin == nullptr || r->base.dataWin->tpag.items == nullptr ||
        gpuCmdBuf == nullptr)
        return false;
    int32_t appId = r->base.runner->applicationSurfaceId;
    if (r->boundSurface != appId || appId < 0 || (uint32_t) appId >= r->surfaceCount) return false;
    const CtrSurface* surf = &r->surfaces[appId];
    if (surf->shift <= 0 || r->spillLoadPending || surf->lazy != nullptr || surf->skipRec != nullptr ||
        surf->pattern.version == surf->version || recordingSurface((CtrRenderer*) r) != nullptr)
        return false;
    if (!r->blendEnable || r->blendMode != bm_normal || r->blendOverridden ||
        r->base.blendFactors.src != bm_src_alpha || r->base.blendFactors.dst != bm_inv_src_alpha ||
        r->base.blendFactors.srcAlpha != bm_src_alpha || r->base.blendFactors.dstAlpha != bm_inv_src_alpha ||
        r->alphaTestEnable || r->fogEnable ||
        !r->colorWrite[0] || !r->colorWrite[1] || !r->colorWrite[2] || !r->colorWrite[3] ||
        r->base.currentShader >= 0 || r->shaderFx != SHADER_FX_NONE || r->palKind != PAL_NONE ||
        r->filterOverride != 0 || r->opAlphaCut != 0 || r->shrink.batchMode != 0 || r->colorMask ||
        r->palSurfPass || r->crtPass != 0 || r->towerStrips || r->plainTexEnv || r->batchTexB != nullptr ||
        r->depth.active || r->vertexZ != 0.0f || r->quadIndices == nullptr || !r->quadIndexOk ||
        r->layer.mode == LAYER_OBJECTS || r->layer.mode == LAYER_TILES || r->layer.mode == LAYER_MASKED ||
        r->shoujoBands || !CtrNeonX_isPlainMatrix(r->base.gmlMatrices[MATRIX_WORLD].m))
        return false;
    extern bool nxPenArmed __asm__("CtrRenderer_penArmed");
    if (!r->smart.active || r->smart.straight || r->smart.copy != nullptr || nxPenArmed || r->dlg.armed) return false;
    if ((uint32_t) tpagIndex >= r->originalTpagCount || r->smart.itemState == nullptr || r->smart.itemInk == nullptr)
        return false;
    if ((r->smart.itemState[tpagIndex] & (ITEM_FINE | ITEM_CLEAN)) != (ITEM_FINE | ITEM_CLEAN)) return false;
    const TexturePageItem* tp = &r->base.dataWin->tpag.items[tpagIndex];
    if ((uint32_t) tp->texturePageId >= r->textures.pageCount || tp->sourceWidth == 0 || tp->sourceHeight == 0 ||
        tp->targetWidth == 0 || tp->targetHeight == 0)
        return false;
    const uint8_t* ink = r->smart.itemInk[tpagIndex];
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    if (ink == nullptr || nxMaxF((float) ink[0], 0.0f) >= nxMinF((float) ink[2], sw) ||
        nxMaxF((float) ink[1], 0.0f) >= nxMinF((float) ink[3], sh))
        return false;
    return true;
}

// Whether runner.c's run may batch this object's draws: the draw entry under any smartcompact, boxedge or pixgrid
// wrapper is the stock e5xDrawSprite (or the base path's), the terminal admits the draw and nhOrigStateOk holds. A
// state-hash wrapper on the entry falls through to the run's stock draws.
NX_COLD bool CtrAsrOrig_canRun(Renderer* renderer, const Instance* owner, int32_t tpagIndex) {
    if (renderer == nullptr || renderer->vtable == nullptr) return false;
    const void* entry = (const void*) renderer->vtable->drawSprite;
#if defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
    if (entry == (const void*) CtrSmartcompact_drawSprite || entry == (const void*) CtrSc_stDraw) {
        uint32_t t1 = (uint32_t) tpagIndex + 1u;
        if (CtrSc_stPrev == nullptr ||
            t1 == (uint32_t) CtrSc_stKr || t1 == (uint32_t) CtrSc_stCardTpag[0] || t1 == (uint32_t) CtrSc_stCardTpag[1] ||
            CtrSc_stArtHas(tpagIndex) ||
            (CtrSc_stSoulOn && CtrSc_stSoulMapCount > (uint32_t) tpagIndex && CtrSc_stSoulMap[tpagIndex] != 0))
            return false;
        entry = (const void*) CtrSc_stPrev->drawSprite;
    }
    if (entry == (const void*) CtrSc_boxedgeDraw) {
        if (CtrSc_boxedgeSaved == nullptr) return false;
        entry = (const void*) CtrSc_boxedgeSaved;
    }
    if (entry == (const void*) CtrSc_pixgridDraw) {
        if (CtrSc_pixgridInner == nullptr || tpagIndex == CtrSc_pixgridSlot[(tpagIndex & 8) >> 2]) return false;
        entry = (const void*) CtrSc_pixgridInner->drawSprite;
    }
#endif
    if (entry != (const void*) e5xDrawSprite && entry != (const void*) BP_DRAWSPRITE) return false;
    if (CtrNeonX_terminal(renderer, NX_SLOT_S, entry, owner, tpagIndex) != NX_TERM_OK) return false;
    return nhOrigStateOk((const CtrRenderer*) renderer, tpagIndex);
}

static NX_COLD uint32_t nhOrigPrepare(CtrRenderer* r, CtrPage* page, float sx0, float sy0, float sx1, float sy1,
                                      int32_t count, NhOrigSlice* slices, SeamCopy** outCopy, int32_t* outTiles) {
    if (!page->layoutKnown || page->tiles == nullptr) return 0u;
    float tileW = (float) page->tileW, tileH = (float) page->tileH;
    float w = sx1 - sx0, h = sy1 - sy0;
    if (w <= 0.0f || h <= 0.0f) return 0u;
    int32_t tx0 = (int32_t) (sx0 / tileW), tx1 = (int32_t) ((sx1 - 0.001f) / tileW);
    int32_t ty0 = (int32_t) (sy0 / tileH), ty1 = (int32_t) ((sy1 - 0.001f) / tileH);
    if (0 > tx0) tx0 = 0;
    if (0 > ty0) ty0 = 0;
    if (tx1 >= page->tilesX) tx1 = page->tilesX - 1;
    if (ty1 >= page->tilesY) ty1 = page->tilesY - 1;
    if (tx0 > tx1 || ty0 > ty1) return 0u;
    int32_t nTiles = (tx1 - tx0 + 1) * (ty1 - ty0 + 1);
    if (nTiles > 6) return 0u;
    if (r->addHold.mode != ADD_HOLD_OFF || r->vertexCount != r->batchStart) flushBatch(r);
    CtrTextures_ensureTiles(&r->textures, page, tx0, ty0, tx1, ty1);
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid && tile->format != CTR_TILE_EMPTY) return 0u;
        }
    }
    uint32_t frame = r->textures.frame;
    page->lastUsedFrame = frame;
    SeamCopy* k = nTiles > 1 ? nhSeamLookup(r, page, sx0, sy0, sx1, sy1, count >= 2) : nullptr;
    *outCopy = k;
    *outTiles = nTiles;
    if (page->tilesX == 1 && page->tilesY == 1) {
        CtrTile* tile = &page->tiles[0];
        if (!tile->valid) return 0u;
        nxTouchTile(r, tile, frame);
        slices[0].tex = CtrTextures_drawTex(tile);
        slices[0].uv[0] = sx0 / tileW; slices[0].uv[1] = sy0 / tileH;
        slices[0].uv[2] = sx1 / tileW; slices[0].uv[3] = sy1 / tileH;
        return 1u;
    }
    NhFineTileRegion g = nhFineTileRegion(k, sx0, sy0, sx1, sy1, tileW, tileH);
    uint32_t sn = 0u;
    for (int32_t ty = ty0; ty1 >= ty; ty++) {
        for (int32_t tx = tx0; tx1 >= tx; tx++) {
            CtrTile* tile = &page->tiles[ty * page->tilesX + tx];
            if (!tile->valid) continue;
            NhOrigSlice* sl = &slices[sn];
            if (!nhFineTilePart(&g, tx, ty, sl->s, sl->uv)) continue;
            nxTouchTile(r, tile, frame);
            sl->tex = nhSeamTileTex(k, tx, ty, tile);
            sn++;
        }
    }
    return sn;
}

NX_INL bool nhOrigOutsideView(const C3D_Mtx* m, const float* px, const float* py) {
    uint32_t left = 0, right = 0, top = 0, bottom = 0;
    for (int32_t i = 0; 4 > i; i++) {
        float x = m->r[0].x * px[i] + m->r[0].y * py[i] + m->r[0].w;
        float y = m->r[1].x * px[i] + m->r[1].y * py[i] + m->r[1].w;
        float w = m->r[3].x * px[i] + m->r[3].y * py[i] + m->r[3].w;
        if (0.0f >= w) return false;
        left += -w > x;
        right += x > w;
        top += -w > y;
        bottom += y > w;
    }
    return left == 4 || right == 4 || top == 4 || bottom == 4;
}

// Draws the run's first items as the stock path would draw each; returns how many it drew (0: none, the run draws
// them all its own way). It stops at the first item the stock path would draw otherwise (scale past 2.5, a sprite
// past the fine side, no room), which the run then draws the stock way.
NX_HOT int32_t CtrAsrOrig_drawBatch(Renderer* renderer, int32_t tpagIndex, float originX, float originY,
                                    const NhOrigItem* items, int32_t count) {
    if (renderer == nullptr || count <= 0) return 0;
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (!nhOrigStateOk(r, tpagIndex)) {
        NH_ORIG_COUNT(4, 1u);
        return 0;
    }
    const TexturePageItem* tp = &r->base.dataWin->tpag.items[tpagIndex];
    CtrPage* page = &r->textures.pages[tp->texturePageId];
    float sx0 = (float) tp->sourceX, sy0 = (float) tp->sourceY;
    float sw = (float) tp->sourceWidth, sh = (float) tp->sourceHeight;
    float sx1 = sx0 + sw, sy1 = sy0 + sh;
    NhOrigSlice slices[6];
    SeamCopy* k = nullptr;
    int32_t nTiles = 0;
    uint32_t sn = nhOrigPrepare(r, page, sx0, sy0, sx1, sy1, count, slices, &k, &nTiles);
    if (sn == 0u) {
        NH_ORIG_COUNT(4, 1u);
        return 0;
    }
    float lx0 = (float) tp->targetX - originX, ly0 = (float) tp->targetY - originY;
    float lx1 = lx0 + (float) tp->targetWidth, ly1 = ly0 + (float) tp->targetHeight;
    const C3D_Mtx* pr = &r->projection;
    const C3D_Mtx* cullM = CTR_CULL_VIEW(r);
    float skx = 0.5f * (float) r->viewport.w * r->smart.scaleX;
    float sky = 0.5f * (float) r->viewport.h * r->smart.scaleY;
    float limX2 = (SMART_FINE_SIDE * sw) * (SMART_FINE_SIDE * sw);
    float limY2 = (SMART_FINE_SIDE * sh) * (SMART_FINE_SIDE * sh);
    bool doShift = (0 <= r->boundSurface && gridActive(r));
    float sdx = doShift ? (r->smart.vertical ? 0.0f : -0.5f * r->gridMap.invKx) : 0.0f;
    float sdy = doShift ? (r->gridMap.y ? -0.5f * r->gridMap.invKy : 0.0f) : 0.0f;

    NxFast fx;
    memset(&fx, 0, sizeof(fx));
    fx.curLin = 2;
    fx.usePica = 1;
    fx.picaAll = 1;

    int32_t drawn = 0;
    uint32_t avgCnt = 0u, turnCnt = 0u;
    for (int32_t bi = 0; bi < count; bi++) {
        const NhOrigItem* it = &items[bi];
        if (fabsf(it->xs) > 2.5f || fabsf(it->ys) > 2.5f) break;
        if (it->alpha <= 0.0f || it->xs == 0.0f || it->ys == 0.0f) {
            drawn = bi + 1;
            continue;
        }
        CtrColor col = nxMakeColor(it->color, it->alpha);
        if (col.a == 0u) {
            drawn = bi + 1;
            continue;
        }
        float px[4], py[4];
        bool angZero = (nxFloatBits(it->angle) << 1) == 0u;
        if (angZero) {
            float x0 = lx0 * it->xs, x1 = lx1 * it->xs;
            float y0 = ly0 * it->ys, y1 = ly1 * it->ys;
            SEAM_PIN(x0); SEAM_PIN(x1); SEAM_PIN(y0); SEAM_PIN(y1);
            px[0] = px[3] = x0 + it->x; px[1] = px[2] = x1 + it->x;
            py[0] = py[1] = y0 + it->y; py[2] = py[3] = y1 + it->y;
        } else {
            float cs, snA;
            nxSinCos(it->angle, &cs, &snA);
            float m0 = cs * it->xs, m1 = snA * it->xs, m4 = -snA * it->ys, m5 = cs * it->ys;
            float x0m0 = lx0 * m0, x1m0 = lx1 * m0, x0m1 = lx0 * m1, x1m1 = lx1 * m1;
            float y0m4 = ly0 * m4, y1m4 = ly1 * m4, y0m5 = ly0 * m5, y1m5 = ly1 * m5;
            float bx0 = it->x + y0m4, bx1 = it->x + y1m4;
            float by0 = it->y + y0m5, by1 = it->y + y1m5;
            SEAM_PIN(bx0); SEAM_PIN(bx1); SEAM_PIN(by0); SEAM_PIN(by1);
            px[0] = bx0 + x0m0; py[0] = by0 + x0m1;
            px[1] = bx0 + x1m0; py[1] = by0 + x1m1;
            px[2] = bx1 + x1m0; py[2] = by1 + x1m1;
            px[3] = bx1 + x0m0; py[3] = by1 + x0m1;
        }
        float ux = px[1] - px[0], uy = py[1] - py[0];
        float vx = px[3] - px[0], vy = py[3] - py[0];
        float sux = (pr->r[0].x * ux + pr->r[0].y * uy) * skx;
        float suy = (pr->r[1].x * ux + pr->r[1].y * uy) * sky;
        float svx = (pr->r[0].x * vx + pr->r[0].y * vy) * skx;
        float svy = (pr->r[1].x * vx + pr->r[1].y * vy) * sky;
        if (sux * sux + suy * suy >= limX2 && svx * svx + svy * svy >= limY2) break;
        bool upright = (px[0] == px[3] && px[1] == px[2] && py[0] == py[1] && py[2] == py[3]);
        uint32_t needV = upright ? 68u : (3u + 4u * sn);
        if (r->vertexCount + needV > r->vertexLimit ||
            gpuCmdBufOffset + CMDBUF_RESERVE_WORDS + ASG_ROOM_WORDS > gpuCmdBufSize)
            break;
        if (upright) {
            float gx[4], gy[4];
            const float* qpx = px;
            const float* qpy = py;
            r->smart.emitting = true;
            if (gridSnapQuad(r, px, py, sx0, sy0, sx1, sy1, gx, gy)) {
                qpx = gx; qpy = gy;
            }
            r->smart.emitting = false;
            uint8_t why;
            bool ok = nTiles == 1 ? nxFineAveraged(r, &fx, page, sx0, sy0, sx1, sy1, qpx, qpy, col, &why)
                                  : nhFineAveragedMulti(r, &fx, page, k, sx0, sy0, sx1, sy1, qpx, qpy, col, &why, nullptr);
            if (ok) {
                avgCnt++;
                drawn = bi + 1;
                continue;
            }
            if (why != NX_FINE_SHAPE) break;
            const uint32_t* bits = Thinrule_table.bits;
            uint32_t bit = thinruleHash((uint32_t) (int32_t) sx0, (uint32_t) (int32_t) sy0);
            if (bits != nullptr && (bits[bit >> 5] >> (bit & 31) & 1u) != 0) break;
            if (qpx != px) {
                memcpy(px, gx, sizeof(px));
                memcpy(py, gy, sizeof(py));
            }
        }
        if (doShift) {
            px[0] += sdx; px[1] += sdx; px[2] += sdx; px[3] += sdx;
            py[0] += sdy; py[1] += sdy; py[2] += sdy; py[3] += sdy;
        }
        CtrColor prem = nxPremult(col);
        if (page->tilesX == 1 && page->tilesY == 1) {
            if (!nhOrigOutsideView(cullM, px, py)) {
                CtrVertex* v = nxFastAllocQuad(r, &fx, slices[0].tex, 1u, 1u);
                if (__builtin_expect(v == nullptr, 0)) break;
                nxWriteQuad(v, px, py, slices[0].uv[0], slices[0].uv[1], slices[0].uv[2], slices[0].uv[3], prem);
            }
        } else {
            bool roomOk = true;
            for (uint32_t si = 0; si < sn; si++) {
                const NhOrigSlice* sl = &slices[si];
                float qx[4], qy[4];
                nhFineTileQuad(k, px, py, sl->s, qx, qy);
                if (nhOrigOutsideView(cullM, qx, qy)) continue;
                CtrVertex* v = nxFastAllocQuad(r, &fx, sl->tex, 1u, 1u);
                if (__builtin_expect(v == nullptr, 0)) { roomOk = false; break; }
                nxWriteQuad(v, qx, qy, sl->uv[0], sl->uv[1], sl->uv[2], sl->uv[3], prem);
            }
            if (!roomOk) break;
        }
        turnCnt++;
        drawn = bi + 1;
    }
    nxFastEnd(r, &fx);
    if (drawn > 0) {
        r->clearedTarget = nullptr;
        if (k != nullptr && k->hitsFrame == r->frame && drawn > 1) k->hitsNow += (uint32_t) (drawn - 1);
        NH_ORIG_COUNT(0, 1u);
        NH_ORIG_COUNT(1, (uint32_t) drawn);
        NH_ORIG_COUNT(2, avgCnt);
        NH_ORIG_COUNT(3, turnCnt);
    }
    if (drawn < count) NH_ORIG_COUNT(4, 1u);
    (void) avgCnt; (void) turnCnt;
    return drawn;
}

// ===[ Fork A: VRAM Slice-2 Logical Prefix Readback Service ]===
// STRICT vine_extract rules: NO string literals, NO const array initializers, NO jump tables;
// all functions in .text.neonx_cold, all statics in .bss.neonx.
NX_INL bool nxRangesOverlap(const void* ptr, size_t len, uintptr_t lo, uintptr_t hi) {
    if (ptr == nullptr || len == 0u) return false;
    uintptr_t a = (uintptr_t) ptr;
    uintptr_t b = a + len;
    return a < hi && b > lo;
}

static NX_COLD uint32_t nxSlice2Validate(CtrRenderer* r, C3D_RenderTarget* outTarget, void** outData) {
    if (r == nullptr || !r->inFrame || r->depth.active || r->shaderFx != SHADER_FX_NONE) return NX_REPLAY_UNREADY;
    const DpState* d = dpState;
    const BsGpu* g = bsGpu;
    if (d == nullptr || !d->live || !d->mine || d->inBatch || d->open != 0u ||
        g == nullptr || g->appTarget == nullptr || g->target == nullptr)
        return NX_REPLAY_UNREADY;
    const Runner* runner = r->base.runner;
    if (runner == nullptr) return NX_REPLAY_UNREADY;
    int32_t appId = runner->applicationSurfaceId;
    if (appId < 0 || (uint32_t) appId >= r->surfaceCount) return NX_REPLAY_UNREADY;
    CtrSurface* s = bsApp(r);
    if (s == nullptr || s != &r->surfaces[appId]) return NX_REPLAY_TARGET;

    void* app = s->tex.data;
    uintptr_t base = (uintptr_t) app;
    uintptr_t vramEnd = OS_VRAM_VADDR + OS_VRAM_SIZE;
    if (base < OS_VRAM_VADDR || base >= vramEnd || (base & 0x7fu) != 0u ||
        app != r->appView.tex.data || app != g->appData ||
        s->target == nullptr || s->target != g->appTarget || s->shift != 1)
        return NX_REPLAY_TARGET;

    size_t backing = r->appView.tex.size;
    size_t slice = s->tex.size;
    if (backing > vramEnd - base || backing > vramGetSize(app) || slice == 0u || slice > backing)
        return NX_REPLAY_TARGET;
    size_t stride = (slice + 0xfffu) & ~0xfffu;
    if (2u * stride > backing - slice) return NX_REPLAY_TARGET;

    const C3D_FrameBuf* original = &s->target->frameBuf;
    const C3D_FrameBuf* split = &g->target->frameBuf;
    unsigned width = s->tex.width, height = s->tex.height, rows = original->height;
    if (s->tex.fmt != GPU_RGBA8 || C3D_TexGetType(&s->tex) != GPU_TEX_2D || width < 8u || width > 1024u ||
        (width & (width - 1u)) != 0u || height < 8u || height > 1024u || (height & (height - 1u)) != 0u ||
        rows == 0u || (rows & 7u) != 0u || rows > height ||
        original->colorBuf != app || original->depthBuf != nullptr || original->block32 ||
        original->width != width || original->colorFmt != GPU_RB_RGBA8 || slice != (size_t) width * (size_t) rows * 4u ||
        g->tex.size != slice || g->tex.data != (void*) (base + stride) || split->colorBuf != g->tex.data ||
        split->width != width || split->height != rows || split->colorFmt != GPU_RB_RGBA8 ||
        split->depthBuf != nullptr || split->block32)
        return NX_REPLAY_TARGET;

    // Runtime ownership exclusion scan across [s2Lo, s2Hi): prove no other subsystem owns Slice 2.
    uintptr_t s2Lo = base + 2u * stride;
    uintptr_t s2Hi = s2Lo + slice;
    if (originalLoan.linked || (originalLoanTarget != nullptr && originalLoanTarget->linked)) return NX_REPLAY_OWNED;
    if (originalLoanTarget != nullptr &&
        nxRangesOverlap(originalLoanTarget->frameBuf.colorBuf, 320u * 240u * 4u, s2Lo, s2Hi))
        return NX_REPLAY_OWNED;
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(NDEBUG) && !defined(CTRPORT_RENDER_TIMING)
    if (bs22.stash != nullptr &&
        nxRangesOverlap(bs22.stashTex.data, bs22.stashTex.size, s2Lo, s2Hi))
        return NX_REPLAY_OWNED;
#endif
#if defined(CTRPORT_DRAWPATH) && defined(ENABLE_WAD16)
    if (heatRead != nullptr && heatRead->outer != nullptr) return NX_REPLAY_OWNED;
#endif
    for (uint32_t i = 0; i < r->surfaceCount; i++) {
        if ((int32_t) i == appId) continue;
        const CtrSurface* o = &r->surfaces[i];
        if (!o->used) continue;
        if (nxRangesOverlap(o->tex.data, o->tex.size, s2Lo, s2Hi)) return NX_REPLAY_OWNED;
        if (o->target != nullptr &&
            nxRangesOverlap(o->target->frameBuf.colorBuf,
                            (size_t) o->target->frameBuf.width * (size_t) o->target->frameBuf.height * 4u, s2Lo, s2Hi))
            return NX_REPLAY_OWNED;
    }
    const DpGroup* grp = (const DpGroup*) d->blocks[DP_GROUP];
    if (grp != nullptr && grp->target != nullptr) {
        if (nxRangesOverlap(grp->tex.data, grp->tex.size, s2Lo, s2Hi) ||
            nxRangesOverlap(grp->target->frameBuf.colorBuf,
                            (size_t) grp->target->frameBuf.width * (size_t) grp->target->frameBuf.height * 4u, s2Lo, s2Hi))
            return NX_REPLAY_OWNED;
    }
    for (int32_t k = 0; k < arrlen(r->scratches); k++) {
        const CtrScratch* sc = &r->scratches[k];
        if (sc->target == nullptr) continue;
        if (nxRangesOverlap(sc->tex.data, sc->tex.size, s2Lo, s2Hi) ||
            nxRangesOverlap(sc->target->frameBuf.colorBuf,
                            (size_t) sc->target->frameBuf.width * (size_t) sc->target->frameBuf.height * 4u, s2Lo, s2Hi))
            return NX_REPLAY_OWNED;
    }
    for (int32_t k = 0; k < r->smart.copyCount; k++) {
        if (r->smart.copies[k].tpag >= 0 &&
            nxRangesOverlap(r->smart.copies[k].tex.data, r->smart.copies[k].tex.size, s2Lo, s2Hi))
            return NX_REPLAY_OWNED;
    }
    if ((r->topTarget != nullptr &&
         nxRangesOverlap(r->topTarget->frameBuf.colorBuf,
                         (size_t) r->topTarget->frameBuf.width * (size_t) r->topTarget->frameBuf.height * 4u, s2Lo, s2Hi)) ||
        (r->topRightTarget != nullptr &&
         nxRangesOverlap(r->topRightTarget->frameBuf.colorBuf,
                         (size_t) r->topRightTarget->frameBuf.width * (size_t) r->topRightTarget->frameBuf.height * 4u, s2Lo, s2Hi)) ||
        (r->bottomTarget != nullptr &&
         nxRangesOverlap(r->bottomTarget->frameBuf.colorBuf,
                         (size_t) r->bottomTarget->frameBuf.width * (size_t) r->bottomTarget->frameBuf.height * 4u, s2Lo, s2Hi)))
        return NX_REPLAY_OWNED;

    if (outTarget != nullptr) {
        memset(outTarget, 0, sizeof(*outTarget));
        C3D_Tex source = s->tex;
        source.data = (void*) s2Lo;
        C3D_FrameBufTex(&outTarget->frameBuf, &source, GPU_TEXFACE_2D, 0);
        outTarget->frameBuf.height = original->height;
    }
    if (outData != nullptr) *outData = (void*) s2Lo;
    return NX_REPLAY_OK;
}

NX_COLD uint32_t CtrNeonX_logicalTargetReady(Renderer* renderer) {
    return nxSlice2Validate((CtrRenderer*) renderer, nullptr, nullptr);
}

NX_COLD uint32_t CtrNeonX_replayLogical(Renderer* renderer, RendererVtable* inner, const NxReplayArgs* args,
                                        const NxLogicalArgs* largs) {
    if (renderer == nullptr || inner == nullptr || args == nullptr || largs == nullptr) return NX_REPLAY_UNREADY;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    C3D_RenderTarget s2Target;
    uint32_t ok = nxSlice2Validate(r, &s2Target, nullptr);
    if (ok != NX_REPLAY_OK) return ok;
    if (r->boundSurface != renderer->runner->applicationSurfaceId) return NX_REPLAY_TARGET;
    if (!largs->materialized && !largs->clearValid) return NX_REPLAY_UNREADY;
    if (largs->materialized && args->cmdN == 0u) return NX_REPLAY_OK;

    NxReplayDraw savedDraw = nxReplayDrawBegin(renderer, inner);
    VMContext* vm = renderer->runner != nullptr ? renderer->runner->vmContext : nullptr;
    Instance* savedInst = vm != nullptr ? vm->currentInstance : nullptr;
    if (vm != nullptr) vm->currentInstance = nullptr;
    RendererVtable term = *inner;
    if (args->term.s != nullptr) term.drawSprite = args->term.s;
    if (args->term.p != nullptr) term.drawSpritePart = args->term.p;
    if (args->term.pc != nullptr) term.drawSpritePartColor = args->term.pc;
    if (args->term.pos != nullptr) term.drawSpritePos = args->term.pos;
    inner = &term;

    if (d->setOn) dpSetOff(r, d);
    dpLeave(r, d);
    flushBatch(r);
    if (d->sideAt != 0) dpSplice(r, d, DP_SPLICE_STATE);
    ctrTcSetIn = 0;

    C3D_RenderTarget* prevTarget = r->boundTarget;
    C3D_RenderTarget* prevCleared = r->clearedTarget;
    bool prevDrawn = r->boundTargetDrawn;
    bool prevQuadClears = r->quadClears;
    int32_t prevFont = renderer->drawFont, prevHalign = renderer->drawHalign, prevValign = renderer->drawValign;
    uint32_t prevDrawColor = renderer->drawColor;
    float prevDrawAlpha = renderer->drawAlpha;

    if (!C3D_FrameDrawOn(&s2Target)) {
        if (vm != nullptr) vm->currentInstance = savedInst;
        nxReplayDrawEnd(renderer, savedDraw);
        return NX_REPLAY_TARGET;
    }
    r->boundTarget = &s2Target;
    r->boundTargetDrawn = largs->materialized != 0u;
    r->clearedTarget = nullptr;
    r->quadClears = true;
    r->citroCleanValid = false;
    r->gridMap.surface = -1;
    applyViewport(r);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    if (r->gameProjection) uploadProjection(r, &r->projection);

    if (!largs->materialized) {
        clearBoundTarget(r, makeColor(largs->clearColor, largs->clearAlpha),
                         s2Target.frameBuf.width, s2Target.frameBuf.height);
        r->boundTargetDrawn = true;
    }

    NxGpuState curSt;
    CtrNeonX_captureState(renderer, &curSt);
    if (args->cmdN != 0u) {
        (void) nhNextTpagGen(args->tpagFast);
        GMLCamera* camera = renderer->runner != nullptr ? Runner_getCameraForView(renderer->runner, 0) : nullptr;
        bool canCull = r->gameProjection && camera != nullptr && camera->viewAngle == 0.0f &&
                       args->cx > 0.0f && args->cy > 0.0f;
        NxCamPrep logCam;
        memset(&logCam, 0, sizeof(logCam));
        logCam.ok = 1;
        logCam.panel = 0;
        logCam.putInIdx = 0xFFu;
        if (canCull) {
            logCam.minX = args->viewX - 3.0f * args->cx;
            logCam.maxX = args->viewX + args->viewW + 3.0f * args->cx;
            logCam.minY = args->viewY - 3.0f * args->cy;
            logCam.maxY = args->viewY + args->viewH + 3.0f * args->cy;
            logCam.pClipX0 = args->viewX;
            logCam.pClipY0 = args->viewY;
            logCam.pClipX1 = args->viewX + args->viewW;
            logCam.pClipY1 = args->viewY + args->viewH;
        } else {
            logCam.minX = logCam.minY = logCam.pClipX0 = logCam.pClipY0 = -1.0e30f;
            logCam.maxX = logCam.maxY = logCam.pClipX1 = logCam.pClipY1 =  1.0e30f;
        }
        // (the skip bits are args->logicalSkip: the caller's logical args copy alone carries them)
        nxReplayPass(r, d, inner, args, 0u, &logCam, 1u, 1u, nullptr, &curSt, nullptr, 0u,
                     canCull, NX_PASS_LOGICAL, 0.0f, nullptr, nullptr);
    }

    flushBatch(r);
    {
        int32_t appId = renderer->runner->applicationSurfaceId;
        if (appId >= 0 && (uint32_t) appId < r->surfaceCount) r->surfaces[appId].drawnSinceSplit = true;
    }
    r->boundTarget = prevTarget;
    r->boundTargetDrawn = prevDrawn;
    r->clearedTarget = prevCleared;
    r->quadClears = prevQuadClears;
    r->citroCleanValid = false;
    r->gridMap.surface = -1;
    if (prevTarget != nullptr) {
        C3D_FrameDrawOn(prevTarget);
        applyViewport(r);
        dpProjection(r, d);
    }
    if (memcmp(&curSt, args->endState, sizeof(NxGpuState)) != 0) {
        CtrNeonX_applyState(renderer, inner, &curSt, args->endState);
    }
    renderer->drawFont = prevFont;
    renderer->drawHalign = prevHalign;
    renderer->drawValign = prevValign;
    renderer->drawColor = prevDrawColor;
    renderer->drawAlpha = prevDrawAlpha;
    if (vm != nullptr) vm->currentInstance = savedInst;
    nxReplayDrawEnd(renderer, savedDraw);
    return NX_REPLAY_OK;
}

typedef struct {
    C3D_RenderTarget  s2Target;
    C3D_RenderTarget* prevTarget;
    C3D_RenderTarget* prevCleared;
    NxReplayDraw      prevDraw;
    bool              prevDrawn;
    bool              prevQuadClears;
} NxMirrorInternal;
_Static_assert(sizeof(NxMirrorInternal) <= sizeof(NxLogicalMirrorSave), "NxLogicalMirrorSave holds NxMirrorInternal");

NX_COLD bool CtrNeonX_logicalMirrorBegin(Renderer* renderer, RendererVtable* inner, bool needClear, uint32_t clearColor,
                                         float clearAlpha, NxLogicalMirrorSave* save, uint32_t* outWhy) {
    if (outWhy != nullptr) *outWhy = NX_REPLAY_UNREADY;
    if (renderer == nullptr || inner == nullptr || save == nullptr) return false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    NxMirrorInternal* sv = (NxMirrorInternal*) save;
    uint32_t ok = nxSlice2Validate(r, &sv->s2Target, nullptr);
    if (ok != NX_REPLAY_OK) {
        if (outWhy != nullptr) *outWhy = ok;
        return false;
    }
    if (r->boundSurface != renderer->runner->applicationSurfaceId) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_TARGET;
        return false;
    }
    if (d->setOn) dpSetOff(r, d);
    dpLeave(r, d);
    flushBatch(r);
    if (d->sideAt != 0) dpSplice(r, d, DP_SPLICE_STATE);
    ctrTcSetIn = 0;

    sv->prevTarget = r->boundTarget;
    sv->prevCleared = r->clearedTarget;
    sv->prevDrawn = r->boundTargetDrawn;
    sv->prevQuadClears = r->quadClears;

    if (!C3D_FrameDrawOn(&sv->s2Target)) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_TARGET;
        return false;
    }
    r->boundTarget = &sv->s2Target;
    r->boundTargetDrawn = !needClear;
    r->clearedTarget = nullptr;
    r->quadClears = true;
    r->citroCleanValid = false;
    r->gridMap.surface = -1;
    applyViewport(r);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    if (r->gameProjection) uploadProjection(r, &r->projection);
    if (needClear) {
        clearBoundTarget(r, makeColor(clearColor, clearAlpha),
                         sv->s2Target.frameBuf.width, sv->s2Target.frameBuf.height);
        r->boundTargetDrawn = true;
    }
    sv->prevDraw = nxReplayDrawBegin(renderer, inner);
    if (outWhy != nullptr) *outWhy = NX_REPLAY_OK;
    return true;
}

NX_COLD void CtrNeonX_logicalMirrorEnd(Renderer* renderer, const NxLogicalMirrorSave* save) {
    if (renderer == nullptr || save == nullptr) return;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    const NxMirrorInternal* sv = (const NxMirrorInternal*) save;
    flushBatch(r);
    if (renderer->runner != nullptr) {
        int32_t appId = renderer->runner->applicationSurfaceId;
        if (appId >= 0 && (uint32_t) appId < r->surfaceCount) r->surfaces[appId].drawnSinceSplit = true;
    }
    r->boundTarget = sv->prevTarget;
    r->boundTargetDrawn = sv->prevDrawn;
    r->clearedTarget = sv->prevCleared;
    r->quadClears = sv->prevQuadClears;
    r->citroCleanValid = false;
    r->gridMap.surface = -1;
    nxReplayDrawEnd(renderer, sv->prevDraw);
    if (sv->prevTarget != nullptr) {
        C3D_FrameDrawOn(sv->prevTarget);
        applyViewport(r);
        dpProjection(r, d);
    }
}

NX_COLD int32_t CtrNeonX_logicalCopySprite(Renderer* renderer, int32_t x, int32_t y, int32_t w, int32_t h,
                                           bool removeback, bool smooth, int32_t xorig, int32_t yorig,
                                           NxCapturedSprite* outCap, uint32_t* outWhy) {
    if (outWhy != nullptr) *outWhy = NX_REPLAY_UNREADY;
    if (renderer == nullptr || w <= 0 || h <= 0) return -1;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    void* s2Data = nullptr;
    uint32_t ok = nxSlice2Validate(r, nullptr, &s2Data);
    if (ok != NX_REPLAY_OK) {
        if (outWhy != nullptr) *outWhy = ok;
        return -1;
    }
    if (d->setOn) dpSetOff(r, d);
    dpLeave(r, d);
    flushBatch(r);
    int32_t appId = renderer->runner->applicationSurfaceId;
    if (r->surfaces[appId].recorded || r->surfaces[appId].needsClear) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_TARGET;
        return -1;
    }
    int32_t appW = r->surfaces[appId].width;
    int32_t appH = r->surfaces[appId].height;
    bool overlap = (x < appW && y < appH && x + w > 0 && y + h > 0);
    uint32_t serialBefore = r->contentSerial;
    // Alias tex.data ONLY (never s->target), mark drawnSinceSplit so PICA200 flushes Slice 2 before sampling,
    // then re-index r->surfaces[appId] after allocation.
    if (r->boundSurface == appId) r->boundTargetDrawn = true;
    r->surfaces[appId].drawnSinceSplit = true;
    r->surfaces[appId].tex.data = s2Data;
    int32_t sprite = ctrCreateSpriteFromSurface(renderer, appId, x, y, w, h, removeback, smooth, xorig, yorig);
    r->surfaces[appId].tex.data = bsGpu->appData;
    if (sprite < 0) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_COPY_UNPROVED;
        return -1;
    }
    // Prove ctrSurfaceCopy actually rendered into the private surface (nonnegative ID alone is not copy proof;
    // bindSurface clears copyId (+1 serial) and emitSurfaceTexQuad draws the copy (+1 serial)).
    DataWin* dw = renderer->dataWin;
    bool proved = false;
    int32_t tpag = -1, sid = -1;
    uint32_t ver = 0u;
    uint32_t minVer = serialBefore + (overlap ? 2u : 1u);
    if (dw != nullptr && (uint32_t) sprite < dw->sprt.count && dw->sprt.sprites[sprite].textureCount > 0 &&
        dw->sprt.sprites[sprite].tpagIndices != nullptr) {
        tpag = dw->sprt.sprites[sprite].tpagIndices[0];
        if (tpag >= 0 && (uint32_t) tpag < dw->tpag.count && dw->tpag.items[tpag].texturePageId <= -2) {
            int32_t slot = -2 - dw->tpag.items[tpag].texturePageId;
            if (slot >= 0 && slot < arrlen(r->surfaceSprites) && r->surfaceSprites[slot] != nullptr) {
                sid = r->surfaceSprites[slot]->surfaceId;
                if (sid >= 0 && (uint32_t) sid < r->surfaceCount) {
                    const CtrSurface* sf = &r->surfaces[sid];
                    if (sf->used && !sf->recorded && !sf->needsClear && sf->version >= minVer &&
                        sf->version <= r->contentSerial) {
                        ver = sf->version;
                        proved = true;
                    }
                }
            }
        }
    }
    if (!proved) {
        ctrDeleteSprite(renderer, sprite);
        if (outWhy != nullptr) *outWhy = NX_REPLAY_COPY_UNPROVED;
        return -1;
    }
    if (outCap != nullptr) {
        outCap->spriteId = sprite;
        outCap->tpag = tpag;
        outCap->surfaceId = sid;
        outCap->version = ver;
    }
    if (outWhy != nullptr) *outWhy = NX_REPLAY_OK;
    return sprite;
}

NX_COLD bool CtrNeonX_logicalSurfaceCopy(Renderer* renderer, int32_t dst, int32_t dx, int32_t dy,
                                         int32_t sx, int32_t sy, int32_t sw, int32_t sh, bool part, uint32_t* outWhy) {
    if (outWhy != nullptr) *outWhy = NX_REPLAY_UNREADY;
    if (renderer == nullptr) return false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    void* s2Data = nullptr;
    uint32_t ok = nxSlice2Validate(r, nullptr, &s2Data);
    if (ok != NX_REPLAY_OK) {
        if (outWhy != nullptr) *outWhy = ok;
        return false;
    }
    if (d->setOn) dpSetOff(r, d);
    dpLeave(r, d);
    flushBatch(r);
    int32_t appId = renderer->runner->applicationSurfaceId;
    if (dst < 0 || (uint32_t) dst >= r->surfaceCount || dst == appId || !r->surfaces[dst].used ||
        r->surfaces[appId].recorded || r->surfaces[appId].needsClear) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_TARGET;
        return false;
    }
    bool dstWasNeedsClear = r->surfaces[dst].needsClear;
    int32_t effW = part ? sw : r->surfaces[appId].width;
    int32_t effH = part ? sh : r->surfaces[appId].height;
    bool overlap = (effW > 0 && effH > 0 && dx < r->surfaces[dst].width && dy < r->surfaces[dst].height &&
                    dx + effW > 0 && dy + effH > 0);
    uint32_t serialBefore = r->contentSerial;
    uint32_t minVer = serialBefore + ((dstWasNeedsClear && overlap) ? 2u : 1u);
    if (r->boundSurface == appId) r->boundTargetDrawn = true;
    r->surfaces[appId].drawnSinceSplit = true;
    r->surfaces[appId].tex.data = s2Data;
    ctrSurfaceCopy(renderer, dst, dx, dy, appId, sx, sy, sw, sh, part);
    r->surfaces[appId].tex.data = bsGpu->appData;
    if (!r->surfaces[dst].used || r->surfaces[dst].recorded || r->surfaces[dst].needsClear ||
        r->surfaces[dst].version < minVer || r->surfaces[dst].version > r->contentSerial) {
        if (outWhy != nullptr) *outWhy = NX_REPLAY_COPY_UNPROVED;
        return false;
    }
    if (outWhy != nullptr) *outWhy = NX_REPLAY_OK;
    return true;
}

// ---[ boxedge's no-ops: whether boxedge leaves a sprite as it came, on every panel ]---
// nxAdmitS (ctr_neonx_m0b.inc) refuses a sprite boxedge's own test takes, which drains the frame's recorded work,
// unless the stock fitter leaves it as it came. Admitted no-ops skip both the slow hook and the fast replay fit.
// CtrM0b_boxedgeCouldFit needs the real origins and scales: subtracting separately rounded local endpoints does
// not cancel an origin exactly. It also reads the bound surface and shift, viewport size and the projection's
// rows 0 and 1 (x, y) and row 3 (x, y, w). The stock and replay translations preserve these inputs:
// - view, target and projection changes drain first; nxAdmitS also refuses if a recorded world change is pending.
//   neither the draw path nor the replay writes the viewport or the bound surface, and the application image's
//   shift is the recorder's own premise (every recorded draw's pixel grid reads it at the replay);
// - the application image bound, a target bound and the game's projection in force, or this proves nothing;
// - a placement in force (dpShift) moved the renderer's projection: its entries the fit reads must be the game's
//   (dpGameProjection). A camera's put (dpWhereAt: every camera, custom set and replay) is a move, never a turn: it
//   adds to the w column alone (dpApply), and to row 3's w nothing (the fit needs row 3's x and y 0), so the fit gives
//   one answer on every panel. A turned placement left in force differs here, and proves nothing.
bool CtrM0b_boxedgeCouldFit(Renderer* renderer, int32_t item, float ox, float oy, float xs, float ys); // (ctr_boxedge.c)
bool CtrNeonX_boxedgeLeaves(Renderer* renderer, int32_t item, float ox, float oy, float xs, float ys);
NX_COLD bool CtrNeonX_boxedgeLeaves(Renderer* renderer, int32_t item, float ox, float oy, float xs, float ys) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    const DpState* d = dpState;
    if (d == nullptr || r->boundTarget == nullptr || !r->gameProjection || renderer->runner == nullptr ||
        r->boundSurface != renderer->runner->applicationSurfaceId)
        return false;
    const C3D_Mtx* g = dpGameProjection(r, d);
    const C3D_Mtx* m = &r->projection;
    if (g != m && (g->r[0].x != m->r[0].x || g->r[0].y != m->r[0].y || g->r[1].x != m->r[1].x || g->r[1].y != m->r[1].y ||
                   g->r[3].x != m->r[3].x || g->r[3].y != m->r[3].y || g->r[3].w != m->r[3].w))
        return false;
    return !CtrM0b_boxedgeCouldFit(renderer, item, ox, oy, xs, ys);
}

#endif // NEONX_ACTIVE
