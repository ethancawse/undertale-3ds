// Keep the renderer source locations in the ordinary and helper passes.
// ===[ Self-test: render targets in linear memory ]===
//
// --selftest fcram_target (ctr_launch_args.h). Every render target here has
// been in VRAM, as citro3d refuses any other (C3D_RenderTargetCreateFromTex),
// and a surface VRAM has no room for is spilled through a VRAM scratch or
// recorded and replayed. Whether the PICA200 can draw into linear memory
// (FCRAM) at all, and at what cost, had not been tried on a console. This
// draws the same things through the renderer's vtable into surfaces whose
// textures are in VRAM and surfaces whose textures are in linear memory
// (CtrGpu_renderTargetAnywhere), reads both back two ways (the GX texture
// copy surface_getpixel uses, and a display transfer) and compares the bytes;
// then it times passes into each kind. Each step is logged, and the log
// written out, before the GPU runs it: a GPU that doesn't finish within
// PROBE_WAIT_NS is reported and the program stopped (svcBreak, which lab mode
// reports). Azahar doesn't model where memory is, so only a console's answer
// counts.

#define PROBE_TAG "selftest fcram_target"
#define PROBE_WAIT_NS 3000000000LL
#define PROBE_REPEATS 5
#define PROBE_FILL_QUADS 16
#define PROBE_SAMPLE_QUADS 8
#define PROBE_CLEARS 8
#define PROBE_W 200 // the correctness tests' surfaces: not a power of two, so the textures store fewer rows
#define PROBE_H 120
#define PROBE_SRC 64
#define PROBE_BIG 512
#define PROBE_TRANSFER_FLAGS                                                                                                             \
    (GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | \
     GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

enum { PROBE_VRAM, PROBE_FCRAM, PROBE_KINDS };
static const char* const probeKindName[PROBE_KINDS] = { "VRAM", "FCRAM" };

typedef struct {
    CtrRenderer* r;
    RendererVtable* vt;
    int32_t passed, failed, skipped;
} CtrProbe;

// Runs what has been recorded so far on the GPU and waits for it, at most
// PROBE_WAIT_NS. Returns the GPU's time for it (ms, from the queue's start
// to its finish callback; the GPU was idle before).
static float probeRun(CtrProbe* p, const char* what) {
    CtrRenderer* r = p->r;
    flushBatch(r);
    CtrSuspendedFrame f;
    endFrameEarly(r, &f);
    if (!gxCmdQueueWait(nullptr, PROBE_WAIT_NS)) {
        logError(PROBE_TAG ": HANG: the GPU did not finish %s within %d ms; stopping\n", what, (int) (PROBE_WAIT_NS / 1000000));
        CtrLog_flush();
        svcBreak(USERBREAK_PANIC);
    }
    CtrGpu_waitIdle();
    float ms = C3D_GetDrawingTime();
    resumeFrame(r, &f);
    return ms;
}

// Logs a step, and writes the log out, before the GPU runs it.
#define probeStep(...)                       \
    do {                                     \
        logInfo(PROBE_TAG ": " __VA_ARGS__); \
        CtrLog_flush();                      \
    } while (0)

// A w x h surface in VRAM or linear memory, made as initSurfaceTexture makes
// one that fits in VRAM (initVramTarget), or -1 without room.
static int32_t probeSurface(CtrProbe* p, int32_t w, int32_t h, int kind) {
    CtrRenderer* r = p->r;
    int32_t id = allocSurfaceSlot(r, false);
    CtrSurface* s = &r->surfaces[id];
    memset(s, 0, sizeof(*s));
    int32_t texW = nextPow2(w), texH = nextPow2(h), rows = surfaceRows(h, texH);
    if (kind == PROBE_VRAM) {
        if (!initVramTarget(r, &s->tex, &s->target, texW, texH, rows)) return -1;
    } else {
        if (!initSurfaceTex(&s->tex, texW, texH, rows, false)) return -1;
        s->target = CtrGpu_renderTargetAnywhere(&s->tex);
        if (s->target == nullptr) {
            C3D_TexDelete(&s->tex);
            return -1;
        }
        s->target->frameBuf.height = (u16) rows;
    }
    s->used = true;
    s->width = w;
    s->height = h;
    s->needsClear = true;
    s->boundFrame = r->frame;
    s->version = ++r->contentSerial;
    s->touchedFrame = r->frame;
    return id;
}

// Gives back the surfaces' memory now (surfaceFree defers it to the next frame).
static void probeFree(CtrProbe* p, int32_t* ids, int32_t count) {
    CtrRenderer* r = p->r;
    for (int32_t i = 0; count > i; i++) {
        if (0 <= ids[i]) p->vt->surfaceFree(&r->base, ids[i]);
        ids[i] = -1;
    }
    flushBatch(r);
    CtrSuspendedFrame f;
    endFrameEarly(r, &f);
    CtrGpu_waitIdle();
    processDeferredFrees(r);
    resumeFrame(r, &f);
}

static uint32_t probeHash(const void* data, size_t bytes) {
    const uint8_t* b = data;
    uint32_t h = 2166136261u;
    for (size_t i = 0; bytes > i; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

// A surface read back: `copy` as surfaceGetPixels gives it (a GX texture
// copy; RGBA rows, bottom row first), `transfer` its whole stored texture
// through a display transfer (tiled to linear; texels R << 24 | G << 16 |
// B << 8 | A).
typedef struct {
    uint8_t* copy;
    uint32_t* transfer;
    size_t copyBytes, transferBytes;
    int32_t w, h, texW;
} CtrProbeRead;

static void probeReadFree(CtrProbeRead* rd) {
    free(rd->copy);
    if (rd->transfer != nullptr) linearFree(rd->transfer);
    memset(rd, 0, sizeof(*rd));
}

static bool probeRead(CtrProbe* p, int32_t id, CtrProbeRead* rd) {
    CtrRenderer* r = p->r;
    CtrSurface* s = getSurface(r, id);
    memset(rd, 0, sizeof(*rd));
    rd->w = s->width;
    rd->h = s->height;
    rd->texW = s->tex.width;
    rd->copyBytes = (size_t) s->width * (size_t) s->height * 4;
    rd->transferBytes = s->tex.size;
    rd->copy = malloc(rd->copyBytes);
    rd->transfer = linearAlloc(rd->transferBytes);
    if (rd->copy == nullptr || rd->transfer == nullptr || !p->vt->surfaceGetPixels(&r->base, id, rd->copy)) {
        probeReadFree(rd);
        return false;
    }
    // What the transfer leaves alone shows as 0xA5.
    memset(rd->transfer, 0xA5, rd->transferBytes);
    flushDataCache(r, rd->transfer, (uint32_t) rd->transferBytes);
    flushBatch(r);
    CtrSuspendedFrame f;
    endFrameEarly(r, &f);
    CtrGpu_waitIdle();
    u32 dim = GX_BUFFER_DIM((u32) s->tex.width, (u32) textureRows(&s->tex));
    C3D_SyncDisplayTransfer((u32*) s->tex.data, dim, rd->transfer, dim, PROBE_TRANSFER_FLAGS);
    resumeFrame(r, &f);
    GSPGPU_InvalidateDataCache(rd->transfer, rd->transferBytes);
    return true;
}

// Bytes that differ, and the first (or -1).
static size_t probeDiff(const void* a, const void* b, size_t bytes, ptrdiff_t* first) {
    const uint8_t *x = a, *y = b;
    size_t n = 0;
    *first = -1;
    for (size_t i = 0; bytes > i; i++) {
        if (x[i] == y[i]) continue;
        if (n++ == 0) *first = (ptrdiff_t) i;
    }
    return n;
}

// How the transfer's rows relate to the copy's: 1 if transfer row y is copy
// row h - 1 - y (both top-down in memory), 2 if it is copy row y, 0 neither.
static int probeRowOrder(const CtrProbeRead* rd) {
    for (int order = 1; 2 >= order; order++) {
        bool same = true;
        for (int32_t y = 0; rd->h > y && same; y++) {
            int32_t row = order == 1 ? rd->h - 1 - y : y;
            for (int32_t x = 0; rd->w > x && same; x++) {
                uint32_t v = __builtin_bswap32(rd->transfer[(size_t) y * (size_t) rd->texW + (size_t) x]);
                same = memcmp(&v, rd->copy + ((size_t) row * (size_t) rd->w + (size_t) x) * 4, 4) == 0;
            }
        }
        if (same) return order;
    }
    return 0;
}

// Compares the VRAM surface's read-backs with the FCRAM one's, logs it, and
// counts it passed or failed. expect, when not nullptr, is the RGBA every
// pixel must hold.
static void probeCompare(CtrProbe* p, const char* test, int32_t vramId, int32_t fcramId, const uint8_t* expect) {
    CtrProbeRead rd[PROBE_KINDS];
    if (!probeRead(p, vramId, &rd[PROBE_VRAM])) {
        logWarn(PROBE_TAG ": SKIP %s: could not read the VRAM surface back\n", test);
        p->skipped++;
        return;
    }
    if (!probeRead(p, fcramId, &rd[PROBE_FCRAM])) {
        probeReadFree(&rd[PROBE_VRAM]);
        logWarn(PROBE_TAG ": SKIP %s: could not read the FCRAM surface back\n", test);
        p->skipped++;
        return;
    }
    ptrdiff_t firstCopy, firstTransfer;
    size_t copyDiff = probeDiff(rd[0].copy, rd[1].copy, rd[0].copyBytes, &firstCopy);
    size_t transferDiff = probeDiff(rd[0].transfer, rd[1].transfer, rd[0].transferBytes, &firstTransfer);
    size_t wrong[PROBE_KINDS] = { 0, 0 };
    for (int k = 0; PROBE_KINDS > k && expect != nullptr; k++) {
        for (size_t i = 0; rd[k].copyBytes > i; i += 4) wrong[k] += memcmp(rd[k].copy + i, expect, 4) != 0;
    }
    int order = probeRowOrder(&rd[PROBE_VRAM]);
    bool ok = copyDiff == 0 && transferDiff == 0 && wrong[0] == 0 && wrong[1] == 0 && order != 0;
    const uint8_t* c0 = rd[0].copy;
    const uint8_t* c1 = rd[1].copy;
    char expected[64] = "";
    if (expect != nullptr) {
        snprintf(expected, sizeof(expected), "; pixels not %02x%02x%02x%02x: VRAM %u, FCRAM %u", expect[0], expect[1], expect[2], expect[3],
                 (unsigned) wrong[0], (unsigned) wrong[1]);
    }
    logInfo(PROBE_TAG ": %s %s: copy %u of %u bytes differ (first %d), transfer %u of %u differ (first %d); hashes copy %08lx/%08lx "
                      "transfer %08lx/%08lx; VRAM transfer rows %s; pixel 0 %02x%02x%02x%02x/%02x%02x%02x%02x%s\n",
            ok ? "PASS" : "FAIL", test, (unsigned) copyDiff, (unsigned) rd[0].copyBytes, (int) firstCopy, (unsigned) transferDiff,
            (unsigned) rd[0].transferBytes, (int) firstTransfer, (unsigned long) probeHash(rd[0].copy, rd[0].copyBytes),
            (unsigned long) probeHash(rd[1].copy, rd[1].copyBytes), (unsigned long) probeHash(rd[0].transfer, rd[0].transferBytes),
            (unsigned long) probeHash(rd[1].transfer, rd[1].transferBytes), order == 1 ? "flipped" : order == 2 ? "as the copy" : "MATCH NEITHER",
            c0[0], c0[1], c0[2], c0[3], c1[0], c1[1], c1[2], c1[3], expected);
    if (copyDiff > 0) {
        size_t px = (size_t) firstCopy / 4;
        const uint8_t* a = rd[0].copy + px * 4;
        const uint8_t* b = rd[1].copy + px * 4;
        logInfo(PROBE_TAG ": %s first differing pixel x %d, y %d (from the top): VRAM %02x%02x%02x%02x, FCRAM %02x%02x%02x%02x\n", test,
                (int) (px % (size_t) rd[0].w), (int) (rd[0].h - 1 - (int32_t) (px / (size_t) rd[0].w)), a[0], a[1], a[2], a[3], b[0], b[1], b[2],
                b[3]);
    }
    if (ok) p->passed++;
    else p->failed++;
    probeReadFree(&rd[0]);
    probeReadFree(&rd[1]);
}

// RGBA rows, bottom row first (surfaceSetPixels), of a pattern with every
// channel changing.
// Fills an FCRAM surface's texture with 0x5C bytes from the CPU, so that what
// a test leaves undrawn there shows, rather than reading as the zeroes of
// fresh memory or as what the last test left.
static void probeGarbage(CtrProbe* p, int32_t id) {
    CtrSurface* s = getSurface(p->r, id);
    if (s == nullptr || s->tex.data == nullptr) return;
    memset(s->tex.data, 0x5C, s->tex.size);
    flushDataCache(p->r, s->tex.data, s->tex.size);
}

static uint8_t* probePattern(int32_t w, int32_t h, uint32_t seed) {
    uint8_t* rgba = malloc((size_t) w * (size_t) h * 4);
    if (rgba == nullptr) return nullptr;
    uint32_t x = seed;
    for (int32_t y = 0; h > y; y++) {
        for (int32_t i = 0; w > i; i++) {
            uint8_t* px = rgba + ((size_t) y * (size_t) w + (size_t) i) * 4;
            x = x * 1664525u + 1013904223u;
            px[0] = (uint8_t) (i * 4);
            px[1] = (uint8_t) (y * 4);
            px[2] = (uint8_t) (x >> 24);
            px[3] = (uint8_t) (96 + ((i ^ y) & 127));
        }
    }
    return rgba;
}

enum { PROBE_CLEAR, PROBE_NORMAL, PROBE_ADD, PROBE_SUBTRACT, PROBE_SAMPLE_VRAM, PROBE_SAMPLE_FCRAM, PROBE_SAMPLE_DRAWN, PROBE_TESTS };
static const char* const probeTestName[PROBE_TESTS] = {
    "clear to 12345678 (a quad)",
    "normal blend (gradient quads, alpha 0.5 and 0.75)",
    "additive blend",
    "subtract blend",
    "textured quads sampling a VRAM surface (filtered, scaled, rotated; and 1:1)",
    "textured quads sampling an FCRAM surface (same draws)",
    "textured quads sampling the subtract test's surface of the same kind",
};

// Draws test t onto `target`, a surface of kind k; src are the uploaded
// sources (VRAM, FCRAM), drawn the subtract test's surfaces of kind k.
static void probeDraw(CtrProbe* p, int t, int32_t target, const int32_t* src, int32_t drawn) {
    Renderer* rb = &p->r->base;
    RendererVtable* vt = p->vt;
    vt->setRenderTarget(rb, target, false);
    vt->gpuSetBlendMode(rb, bm_normal);
    switch (t) {
        case PROBE_CLEAR:
            vt->clearScreen(rb, 0x563412, 120.0f / 255.0f);
            break;
        case PROBE_NORMAL:
        case PROBE_ADD:
        case PROBE_SUBTRACT: {
            static const uint32_t clears[3] = { 0x403020, 0x404040, 0xC0C0C0 };
            static const float clearAlpha[3] = { 1.0f, 1.0f, 0.9f };
            static const int32_t modes[3] = { bm_normal, bm_add, bm_subtract };
            int i = t - PROBE_NORMAL;
            vt->clearScreen(rb, clears[i], clearAlpha[i]);
            vt->gpuSetBlendMode(rb, modes[i]);
            vt->drawRectangleColor(rb, 10, 10, 150, 100, 0x0000FF, 0x00FF00, 0xFF0000, 0xFFFFFF, 0.5f, false);
            vt->drawRectangle(rb, 60, 40, 190, 115, 0x80FF40, 0.75f, false);
            vt->drawRectangleColor(rb, 0, 70, 199, 119, 0x102030, 0x605040, 0x0080FF, 0xFF8000, 1.0f, false);
            vt->gpuSetBlendMode(rb, bm_normal);
            break;
        }
        default: {
            int32_t from = t == PROBE_SAMPLE_VRAM ? src[PROBE_VRAM] : t == PROBE_SAMPLE_FCRAM ? src[PROBE_FCRAM] : drawn;
            int32_t w = t == PROBE_SAMPLE_DRAWN ? PROBE_W : PROBE_SRC, h = t == PROBE_SAMPLE_DRAWN ? PROBE_H : PROBE_SRC;
            vt->clearScreen(rb, 0x000000, 0.0f);
            vt->gpuSetTexFilter(rb, true);
            vt->drawSurface(rb, from, 0, 0, w, h, 20.0f, 10.0f, 1.5f, 1.5f, 15.0f, 0xFFFFFF, 0.8f);
            vt->gpuSetTexFilter(rb, false);
            vt->drawSurface(rb, from, 0, 0, w, h, 120.0f, 40.0f, 1.0f, 1.0f, 0.0f, 0xFFC080, 1.0f);
            break;
        }
    }
}

static void probeCorrectness(CtrProbe* p) {
    Renderer* rb = &p->r->base;
    int32_t ids[6] = { -1, -1, -1, -1, -1, -1 };
    int32_t* targets = &ids[0];   // the tests' targets, by kind
    int32_t* samplers = &ids[2];  // the sampling tests' targets, by kind
    int32_t* sources = &ids[4];   // uploaded sources, by kind
    for (int k = 0; PROBE_KINDS > k; k++) {
        targets[k] = probeSurface(p, PROBE_W, PROBE_H, k);
        samplers[k] = probeSurface(p, PROBE_W, PROBE_H, k);
        sources[k] = probeSurface(p, PROBE_SRC, PROBE_SRC, k);
    }
    for (int i = 0; 6 > i; i++) {
        if (0 > ids[i]) {
            logWarn(PROBE_TAG ": SKIP the correctness tests: no memory for their surfaces (%.0f KB VRAM free)\n", (double) vramSpaceFree() / 1024.0);
            p->skipped += PROBE_TESTS;
            probeFree(p, ids, 6);
            return;
        }
    }
    uint8_t* pattern = probePattern(PROBE_SRC, PROBE_SRC, 12345u);
    bool uploaded = pattern != nullptr;
    for (int k = 0; PROBE_KINDS > k && uploaded; k++) uploaded = p->vt->surfaceSetPixels(rb, sources[k], pattern);
    free(pattern);
    probeStep("upload the sampled surfaces (GX texture copy into VRAM and FCRAM)\n");
    probeRun(p, "the upload");
    if (uploaded) probeCompare(p, "upload (surface_set_pixels, then read back)", sources[PROBE_VRAM], sources[PROBE_FCRAM], nullptr);
    for (int t = 0; PROBE_TESTS > t; t++) {
        bool sampling = t >= PROBE_SAMPLE_VRAM;
        if (sampling && !uploaded && t != PROBE_SAMPLE_DRAWN) {
            logWarn(PROBE_TAG ": SKIP %s: the sources weren't uploaded\n", probeTestName[t]);
            p->skipped++;
            continue;
        }
        const int32_t* onto = sampling ? samplers : targets;
        for (int k = 0; PROBE_KINDS > k; k++) {
            probeStep("draw %s into %s\n", probeTestName[t], probeKindName[k]);
            if (k == PROBE_FCRAM) probeGarbage(p, onto[k]);
            probeDraw(p, t, onto[k], sources, targets[k]);
            char what[96];
            snprintf(what, sizeof(what), "test %d into %s", t, probeKindName[k]);
            probeRun(p, what);
        }
        static const uint8_t cleared[4] = { 0x12, 0x34, 0x56, 0x78 };
        probeCompare(p, probeTestName[t], onto[PROBE_VRAM], onto[PROBE_FCRAM], t == PROBE_CLEAR ? cleared : nullptr);
    }
    // Sampled, not drawn to: still as uploaded (the upload's hashes).
    if (uploaded) probeCompare(p, "the uploaded surfaces after the sampling tests", sources[PROBE_VRAM], sources[PROBE_FCRAM], nullptr);
    probeFree(p, ids, 6);
}

// The renderer's own whole-target clear, C3D_RenderTargetClear, which the GPU
// runs as a memory fill: into a VRAM target and into an FCRAM one filled with
// 0x5C bytes first. All of VRAM is hashed before and after the FCRAM fill, to
// see whether it lands somewhere else in VRAM. Last, in case reading VRAM from
// the CPU faults.
static void probeMemoryFill(CtrProbe* p) {
    CtrRenderer* r = p->r;
    Renderer* rb = &r->base;
    int32_t ids[PROBE_KINDS];
    for (int k = 0; PROBE_KINDS > k; k++) ids[k] = probeSurface(p, PROBE_W, PROBE_H, k);
    if (0 > ids[0] || 0 > ids[1]) {
        logWarn(PROBE_TAG ": SKIP the memory fill test: no memory for its surfaces\n");
        p->skipped++;
        probeFree(p, ids, PROBE_KINDS);
        return;
    }
    r->quadClears = false;
    probeGarbage(p, ids[PROBE_FCRAM]);
    probeStep("memory fill into FCRAM; hashing VRAM around it\n");
    probeRun(p, "the work before the fill");
    uint32_t before = probeHash((const void*) OS_VRAM_VADDR, OS_VRAM_SIZE);
    p->vt->setRenderTarget(rb, ids[PROBE_FCRAM], false);
    p->vt->clearScreen(rb, 0x563412, 120.0f / 255.0f);
    float fcramMs = probeRun(p, "the memory fill into FCRAM");
    uint32_t after = probeHash((const void*) OS_VRAM_VADDR, OS_VRAM_SIZE);
    probeStep("memory fill into VRAM\n");
    p->vt->setRenderTarget(rb, ids[PROBE_VRAM], false);
    p->vt->clearScreen(rb, 0x563412, 120.0f / 255.0f);
    float vramMs = probeRun(p, "the memory fill into VRAM");
    logInfo(PROBE_TAG ": memory fill into FCRAM: VRAM hash %08lx before, %08lx after (%s); GPU %.2f ms, into VRAM %.2f ms\n", (unsigned long) before,
            (unsigned long) after, before == after ? "unchanged" : "CHANGED", (double) fcramMs, (double) vramMs);
    static const uint8_t cleared[4] = { 0x12, 0x34, 0x56, 0x78 };
    probeCompare(p, "clear to 12345678 (memory fill, C3D_RenderTargetClear)", ids[PROBE_VRAM], ids[PROBE_FCRAM], cleared);
    probeFree(p, ids, PROBE_KINDS);
}

static int probeCompareFloats(const void* a, const void* b) {
    float x = *(const float*) a, y = *(const float*) b;
    return x < y ? -1 : x > y ? 1 : 0;
}

// Min and median (ms) of PROBE_REPEATS times.
static void probeStats(float* ms, float* min, float* median) {
    qsort(ms, PROBE_REPEATS, sizeof(float), probeCompareFloats);
    *min = ms[0];
    *median = ms[PROBE_REPEATS / 2];
}

static void probeLogTimes(const char* label, float (*ms)[PROBE_REPEATS], double megapixels) {
    float min[PROBE_KINDS], median[PROBE_KINDS];
    for (int k = 0; PROBE_KINDS > k; k++) probeStats(ms[k], &min[k], &median[k]);
    logInfo(PROBE_TAG ": time %s: VRAM %.2f ms (median %.2f), FCRAM %.2f ms (median %.2f); FCRAM/VRAM %.2fx; %.1f / %.1f Mpixel/s (min of %d)\n",
            label, (double) min[0], (double) median[0], (double) min[1], (double) median[1], min[0] > 0.0f ? (double) (min[1] / min[0]) : 0.0,
            min[0] > 0.0f ? megapixels / (double) min[0] * 1000.0 : 0.0, min[1] > 0.0f ? megapixels / (double) min[1] * 1000.0 : 0.0,
            PROBE_REPEATS);
}

static void probeTimings(CtrProbe* p) {
    Renderer* rb = &p->r->base;
    RendererVtable* vt = p->vt;
    double fillMpx = (double) PROBE_FILL_QUADS * PROBE_BIG * PROBE_BIG / 1e6;
    double sampleMpx = (double) PROBE_SAMPLE_QUADS * PROBE_BIG * PROBE_BIG / 1e6;

    // Fill: full-target quads, blended (read, blend, write) and opaque.
    int32_t ids[4] = { -1, -1, -1, -1 };
    int32_t* targets = &ids[0];
    int32_t* sources = &ids[2];
    for (int k = 0; PROBE_KINDS > k; k++) targets[k] = probeSurface(p, PROBE_BIG, PROBE_BIG, k);
    if (0 > targets[0] || 0 > targets[1]) {
        logWarn(PROBE_TAG ": SKIP the fill and sampling times: no memory for two 512x512 targets (%.0f KB VRAM free)\n",
                (double) vramSpaceFree() / 1024.0);
        p->skipped += 3;
        probeFree(p, ids, 4);
    } else {
        for (int k = 0; PROBE_KINDS > k; k++) {
            probeStep("time: clear the 512x512 %s target\n", probeKindName[k]);
            vt->setRenderTarget(rb, targets[k], false);
            vt->clearScreen(rb, 0x000000, 1.0f);
            probeRun(p, "a 512x512 clear");
        }
        for (int blended = 1; blended >= 0; blended--) {
            float ms[PROBE_KINDS][PROBE_REPEATS];
            probeStep("time: %d %s full-target quads into 512x512 targets\n", PROBE_FILL_QUADS, blended ? "blended" : "opaque");
            for (int rep = 0; PROBE_REPEATS > rep; rep++) {
                for (int k = 0; PROBE_KINDS > k; k++) {
                    vt->setRenderTarget(rb, targets[k], false);
                    vt->gpuSetBlendEnable(rb, blended != 0);
                    for (int q = 0; PROBE_FILL_QUADS > q; q++) {
                        vt->drawRectangle(rb, 0, 0, PROBE_BIG - 1, PROBE_BIG - 1, 0x102030u * (uint32_t) (q + 1), 0.5f, false);
                    }
                    vt->gpuSetBlendEnable(rb, true);
                    ms[k][rep] = probeRun(p, "the fill pass");
                }
            }
            char label[96];
            snprintf(label, sizeof(label), "fill, %d %s 512x512 quads", PROBE_FILL_QUADS, blended ? "blended (alpha 0.5)" : "opaque, blending off");
            probeLogTimes(label, ms, fillMpx);
        }

        // Sampling: a 512x512 texture from VRAM or FCRAM, 1:1, blending off,
        // into each kind of target.
        uint8_t* pattern = probePattern(PROBE_BIG, PROBE_BIG, 777u);
        bool uploaded = pattern != nullptr;
        for (int k = 0; PROBE_KINDS > k && uploaded; k++) {
            sources[k] = probeSurface(p, PROBE_BIG, PROBE_BIG, k);
            uploaded = 0 <= sources[k] && vt->surfaceSetPixels(rb, sources[k], pattern);
        }
        free(pattern);
        if (!uploaded) {
            logWarn(PROBE_TAG ": SKIP the sampling times: no memory for 512x512 sources (%.0f KB VRAM free)\n", (double) vramSpaceFree() / 1024.0);
            p->skipped++;
        } else {
            for (int k = 0; PROBE_KINDS > k; k++) {
                float ms[PROBE_KINDS][PROBE_REPEATS];
                probeStep("time: sample 512x512 sources into the %s target\n", probeKindName[k]);
                for (int rep = 0; PROBE_REPEATS > rep; rep++) {
                    for (int j = 0; PROBE_KINDS > j; j++) {
                        vt->setRenderTarget(rb, targets[k], false);
                        vt->gpuSetBlendEnable(rb, false);
                        for (int q = 0; PROBE_SAMPLE_QUADS > q; q++) {
                            vt->drawSurface(rb, sources[j], 0, 0, PROBE_BIG, PROBE_BIG, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 0xFFFFFF, 1.0f);
                        }
                        vt->gpuSetBlendEnable(rb, true);
                        ms[j][rep] = probeRun(p, "the sampling pass");
                    }
                }
                char label[96];
                snprintf(label, sizeof(label), "sampling, %d 512x512 quads 1:1 from a VRAM / FCRAM texture into a %s target", PROBE_SAMPLE_QUADS,
                         probeKindName[k]);
                probeLogTimes(label, ms, sampleMpx);
            }
        }
        probeFree(p, ids, 4);
    }

}

// Opaque quads 0..quadW wide, all rows high, drawn PROBE_CLEARS times in a
// viewport viewW wide onto surface id, as the quad clear (clearBoundTarget)
// and materializeRecorded draw: both set a viewport as wide as the texture.
static void probeWideQuads(CtrProbe* p, int32_t id, int32_t viewW, int32_t quadW, CtrColor color) {
    CtrRenderer* r = p->r;
    p->vt->setRenderTarget(&r->base, id, false);
    if (r->boundTarget == nullptr) return;
    float rows = (float) r->boundTarget->frameBuf.height;
    flushBatch(r);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    ownViewport(r, 0, 0, (u32) viewW, (u32) rows);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    C3D_Mtx m;
    pixelProjection(&m, (float) viewW, rows);
    uploadProjection(r, &m);
    bool plain = beginPlainTexEnv(r);
    r->blendOverridden = true;
    for (int c = 0; PROBE_CLEARS > c; c++) emitRect(r, 0.0f, 0.0f, (float) quadW, rows, color);
    flushBatch(r);
    r->blendOverridden = false;
    endPlainTexEnv(r, plain);
    applyBlend(r);
    applyAlphaTest(r);
    applyViewport(r);
    uploadProjection(r, &r->projection);
}

// The a55cb80 probe on the o3DS and o2DS: a quad with an edge at x 1024 is
// dropped whole, one to 1016 is drawn. Which quads near the 1024th column or
// row are: on a 1024x256 and a 256x1024 VRAM surface, an opaque quad over
// [x0, x1) x [y0, y1) in target pixels (in a viewport the texture's size),
// or the game's draw_rectangle (inclusive corners, so to x2 + 1). How many of
// the pixels it covers it reached.
static void probeEdges(CtrProbe* p) {
    CtrRenderer* r = p->r;
    Renderer* rb = &r->base;
    int32_t ids[2] = { probeSurface(p, 1024, 256, PROBE_VRAM), probeSurface(p, 256, 1024, PROBE_VRAM) };
    if (0 > ids[0] || 0 > ids[1]) {
        logWarn(PROBE_TAG ": SKIP the edge tests: no VRAM for a 1024x256 and a 256x1024 surface\n");
        p->skipped++;
        probeFree(p, ids, 2);
        return;
    }
    // how: 0 a quad with the viewport over the whole texture; 1 the game's
    // draw_rectangle(x0, y0, x1 - 1, y1 - 1), whose viewport applyEyeViewport
    // ends at window x 1023 (gpuEdgeViewport); 2 a quad with that viewport
    // and the projection scaled to match (edgeRemap). With 1 and 2, column
    // 1023 of the 1024x256 surface isn't drawn, and isn't counted as covered.
    // No case may start a quad inside row 0 of the 256x1024 surface: y
    // 0.0625..1024 hung the Old 3DS and Old 2DS (fcram6). A risky case
    // needs a launch of its own, so a hang loses only it.
    static const struct {
        int target; // 0: 1024x256, 1: 256x1024
        int how;
        float x0, y0, x1, y1;
        const char* what;
    } cases[] = {
        { 0, 0, 0, 0, 1024, 256, "x 0..1024" },
        { 0, 0, 0, 0, 1023, 256, "x 0..1023" },
        { 0, 0, 0, 0, 1016, 256, "x 0..1016" },
        { 0, 0, 512, 0, 1024, 256, "x 512..1024" },
        { 0, 0, 1023, 0, 1024, 256, "x 1023..1024 (one column)" },
        { 0, 0, 0, 0, 1023.9375f, 256, "x 0..1023.9375 (1/16 short of 1024)" },
        { 0, 0, 0, 0, 1023.5f, 256, "x 0..1023.5 (half a column short)" },
        { 0, 0, 1016, 0, 1023.9375f, 256, "x 1016..1023.9375" },
        { 0, 0, 0, 0, 1100, 256, "x 0..1100 (clipped by the GPU at 1024)" },
        { 0, 0, 1000, 0, 1100, 256, "x 1000..1100 (clipped at 1024)" },
        { 0, 0, 0, 0, 1024, 100, "x 0..1024, y 0..100" },
        { 0, 2, 0, 0, 1100, 256, "x 0..1100, viewport ended at 1023" },
        { 0, 2, 1000, 0, 1100, 256, "x 1000..1100, viewport ended at 1023" },
        { 0, 1, 0, 0, 1024, 256, "game draw_rectangle(0, 0, 1023, 255), viewport ended at 1023" },
        { 0, 1, 900, 0, 1100, 256, "game draw_rectangle(900, 0, 1099, 255) (across the edge), viewport ended at 1023" },
        { 1, 0, 0, 0, 256, 1024, "y 0..1024" },
        { 1, 0, 0, 0, 256, 1016, "y 0..1016" },
        { 1, 0, 0, 0, 256, 1023.9375f, "y 0..1023.9375" },
        { 1, 0, 0, 0, 256, 1100, "y 0..1100 (clipped by the GPU at 1024)" },
        { 1, 1, 0, 0, 256, 1024, "game draw_rectangle(0, 0, 255, 1023)" },
    };
    const CtrColor color = { 0x12, 0x34, 0x56, 0xFF };
    const uint8_t expect[4] = { 0x12, 0x34, 0x56, 0xFF };
    uint8_t* px = malloc(1024u * 256u * 4u);
    for (size_t c = 0; px != nullptr && sizeof(cases) / sizeof(cases[0]) > c; c++) {
        int32_t id = ids[cases[c].target];
        CtrSurface* s = getSurface(r, id);
        int32_t w = s->width, h = s->height;
        // From a memory fill of 0x5C bytes.
        r->quadClears = false;
        p->vt->setRenderTarget(rb, id, false);
        p->vt->clearScreen(rb, 0x5C5C5C, (float) 0x5C / 255.0f);
        r->quadClears = true;
        probeRun(p, "the 0x5C fill");
        probeStep("edge: %s\n", cases[c].what);
        if (cases[c].how == 1) {
            p->vt->setRenderTarget(rb, id, false);
            p->vt->gpuSetBlendEnable(rb, false);
            p->vt->drawRectangle(rb, cases[c].x0, cases[c].y0, cases[c].x1 - 1.0f, cases[c].y1 - 1.0f, 0x563412, 1.0f, false);
            p->vt->gpuSetBlendEnable(rb, true);
        } else {
            p->vt->setRenderTarget(rb, id, false);
            float rows = (float) r->boundTarget->frameBuf.height;
            flushBatch(r);
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
            C3D_AlphaTest(false, GPU_ALWAYS, 0);
            CtrRect v = { 0, 0, s->tex.width, (int32_t) rows };
            float ax = 1.0f, ay = 1.0f;
            if (cases[c].how == 2) gpuEdgeViewport(&v, &ax, &ay);
            ownViewport(r, (u32) v.x, (u32) v.y, (u32) v.w, (u32) v.h);
            C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
            C3D_Mtx m;
            pixelProjection(&m, (float) s->tex.width, rows);
            if (ax != 1.0f || ay != 1.0f) edgeRemap(&m, ax, ay);
            uploadProjection(r, &m);
            bool plain = beginPlainTexEnv(r);
            r->blendOverridden = true;
            emitRect(r, cases[c].x0, cases[c].y0, cases[c].x1, cases[c].y1, color);
            flushBatch(r);
            r->blendOverridden = false;
            endPlainTexEnv(r, plain);
            applyBlend(r);
            applyAlphaTest(r);
            applyViewport(r);
            uploadProjection(r, &r->projection);
        }
        float ms = probeRun(p, cases[c].what);
        uint32_t reached = 0;
        if (p->vt->surfaceGetPixels(rb, id, px)) {
            for (size_t i = 0; (size_t) w * (size_t) h * 4u > i; i += 4) reached += memcmp(px + i, expect, 4) == 0;
        }
        float cx0 = maxF(cases[c].x0, 0.0f), cx1 = minF(cases[c].x1, (float) w);
        float cy0 = maxF(cases[c].y0, 0.0f), cy1 = minF(cases[c].y1, (float) h);
        if (cases[c].how != 0 && cases[c].target == 0) cx1 = minF(cx1, 1023.0f);
        // Pixels whose centres are inside (one on the right or bottom edge counts here).
        float cols = floorf(cx1 - 0.5f) - ceilf(cx0 - 0.5f) + 1.0f, lines = floorf(cy1 - 0.5f) - ceilf(cy0 - 0.5f) + 1.0f;
        uint32_t covered = (uint32_t) (cols * lines);
        logInfo(PROBE_TAG ": edge %s on %dx%d: reached %u of %u pixels; GPU %.2f ms\n", cases[c].what, (int) w, (int) h, (unsigned) reached,
                (unsigned) covered, (double) ms);
    }
    free(px);
    probeFree(p, ids, 2);
}

// 640x480 surfaces (1024x488 stored texels): the 75f2d29 probe's quad clears
// of them drew nothing on the o2DS, in VRAM or FCRAM, where 512x512 ones
// drew. Each way of drawing over the 640 columns, onto targets filled with
// 0x5C bytes first (VRAM by a memory fill, FCRAM by the CPU): how many of
// the 307,200 pixels it reached, and its GPU time.
static void probeWide(CtrProbe* p) {
    CtrRenderer* r = p->r;
    Renderer* rb = &r->base;
    int32_t ids[PROBE_KINDS];
    for (int k = 0; PROBE_KINDS > k; k++) ids[k] = probeSurface(p, 640, 480, k);
    if (0 > ids[0] || 0 > ids[1]) {
        logWarn(PROBE_TAG ": SKIP the 640x480 tests: no memory for two 640x480 targets (%.0f KB VRAM free)\n", (double) vramSpaceFree() / 1024.0);
        p->skipped++;
        probeFree(p, ids, PROBE_KINDS);
        return;
    }
    static const struct {
        int32_t viewW, quadW;
        const char* what;
    } ways[] = {
        { 1024, 1024, "viewport 1024 wide, quad to x 1024 (the quad clear)" },
        { 1024, 1016, "viewport 1024 wide, quad to x 1016" },
        { 1024, 640, "viewport 1024 wide, quad to x 640 (as materializeRecorded)" },
        { 1016, 1016, "viewport 1016 wide, quad to x 1016" },
        { 640, 640, "viewport 640 wide, quad to x 640" },
        { 512, 512, "viewport 512 wide, quad to x 512 (reaches 512 columns)" },
    };
    const CtrColor color = { 0x12, 0x34, 0x56, 0xFF };
    const uint8_t expect[4] = { 0x12, 0x34, 0x56, 0xFF };
    for (size_t w = 0; sizeof(ways) / sizeof(ways[0]) > w; w++) {
        uint32_t reached[PROBE_KINDS] = { 0, 0 };
        float ms[PROBE_KINDS] = { 0.0f, 0.0f };
        for (int k = 0; PROBE_KINDS > k; k++) {
            if (k == PROBE_FCRAM) {
                probeGarbage(p, ids[k]);
            } else {
                r->quadClears = false;
                p->vt->setRenderTarget(rb, ids[k], false);
                p->vt->clearScreen(rb, 0x5C5C5C, (float) 0x5C / 255.0f);
                r->quadClears = true;
            }
            probeRun(p, "the 0x5C fill");
            probeStep("640x480 %s: %s\n", probeKindName[k], ways[w].what);
            probeWideQuads(p, ids[k], ways[w].viewW, ways[w].quadW, color);
            ms[k] = probeRun(p, ways[w].what);
            uint8_t* px = malloc(640u * 480u * 4u);
            if (px != nullptr && p->vt->surfaceGetPixels(rb, ids[k], px)) {
                for (size_t i = 0; 640u * 480u * 4u > i; i += 4) reached[k] += memcmp(px + i, expect, 4) == 0;
            }
            free(px);
        }
        logInfo(PROBE_TAG ": 640x480, %s, %d quads: reached VRAM %u, FCRAM %u of 307200 pixels; GPU VRAM %.2f ms, FCRAM %.2f ms\n", ways[w].what,
                PROBE_CLEARS, (unsigned) reached[PROBE_VRAM], (unsigned) reached[PROBE_FCRAM], (double) ms[PROBE_VRAM], (double) ms[PROBE_FCRAM]);
    }
    probeFree(p, ids, PROBE_KINDS);
}

// --selftest mirror_cancel: a tile's copy in VRAM given up before the GPU
// was handed its fill leaves no live copy into the freed VRAM (dropMirror),
// and nothing lands there once the frame has run. A tile drawn in the frame
// keeps its fill, which does land: the control that the check can see one.
#define MIRROR_TEST_TAG "selftest mirror_cancel"
#define MIRROR_TEST_SIDE 64
#define MIRROR_TEST_PATTERN 0xA5u

static uint32_t mirrorTestCount(const void* vram, uint32_t size, uint8_t value) {
    uint8_t* back = linearAlloc(size);
    if (back == nullptr) return UINT32_MAX;
    C3D_SyncTextureCopy((u32*) vram, 0, (u32*) back, 0, size, GX_TRANSFER_RAW_COPY(1));
    GSPGPU_InvalidateDataCache(back, size);
    uint32_t n = 0;
    for (uint32_t i = 0; size > i; i++) n += back[i] == value;
    linearFree(back);
    return n;
}

static void selfTestMirrorCancel(CtrRenderer* r) {
    CtrTextureCache* cache = &r->textures;
    int passed = 0, failed = 0;
#define MIRROR_CHECK(cond, ...)                                     \
    do {                                                            \
        bool ok_ = (cond);                                          \
        char msg_[160];                                             \
        snprintf(msg_, sizeof(msg_), __VA_ARGS__);                  \
        if (ok_) passed++;                                          \
        else failed++;                                              \
        logInfo(MIRROR_TEST_TAG ": %s: %s", ok_ ? "pass" : "FAIL", msg_); \
    } while (0)
    CtrTile tiles[2];
    void* vram[2] = { nullptr, nullptr };
    memset(tiles, 0, sizeof(tiles));
    bool ready = true;
    for (int i = 0; 2 > i && ready; i++) {
        ready = C3D_TexInit(&tiles[i].tex, MIRROR_TEST_SIDE, MIRROR_TEST_SIDE, GPU_RGBA8);
        if (!ready) break;
        memset(tiles[i].tex.data, MIRROR_TEST_PATTERN, tiles[i].tex.size);
        GSPGPU_FlushDataCache(tiles[i].tex.data, tiles[i].tex.size);
        tiles[i].valid = true;
    }
    CtrRenderer_beginFrame(&r->base);
    // Tile 0 was drawn in the last frame only; tile 1 in this one too.
    tiles[0].lastUsedFrame = cache->frame - 1;
    tiles[1].lastUsedFrame = cache->frame;
    uint32_t size = tiles[0].tex.size;
    for (int i = 0; 2 > i && ready; i++) {
        vram[i] = CtrMemory_vramAllocNow(size);
        ready = vram[i] != nullptr && CtrTextures_addMirror(cache, &tiles[i], vram[i]);
        if (!ready) break;
        // Zero first, then the fill a mirror gets in mirrorHotTiles.
        reserveGxCommands(r, 2);
        GX_MemoryFill((u32*) vram[i], 0, (u32*) ((uint8_t*) vram[i] + size), GX_FILL_32BIT_DEPTH | GX_FILL_TRIGGER, nullptr, 0, nullptr, 0);
        GX_TextureCopy((u32*) tiles[i].tex.data, 0, (u32*) vram[i], 0, size, GX_TRANSFER_RAW_COPY(1));
        CtrTextures_noteMirrorCopy(&tiles[i], CtrGpu_lastQueued());
    }
    if (!ready) {
        logWarn(MIRROR_TEST_TAG ": skipped, no memory or mirror slot for the test tiles\n");
    } else {
        MIRROR_CHECK(CtrGpu_queuedCopyInto(vram[0], size) && CtrGpu_queuedCopyInto(vram[1], size), "both fills are queued before the drop\n");
        uint32_t freed = CtrTextures_releaseMirrors(cache, false);
        MIRROR_CHECK(tiles[0].mirror == nullptr && tiles[1].mirror != nullptr, "the undrawn tile's copy is given up, the drawn one's kept (%u bytes freed)\n",
                     (unsigned) freed);
        MIRROR_CHECK(!CtrGpu_queuedCopyInto(vram[0], size), "no live queued copy into the freed copy's VRAM\n");
        MIRROR_CHECK(CtrGpu_queuedCopyInto(vram[1], size), "the kept copy's fill is still queued\n");
        // Tile 1's copy goes once the frame has been handed to the GPU, as
        // releaseMirrors with inUse does it.
    }
    flushBatch(r);
    CtrSuspendedFrame f;
    endFrameEarly(r, &f);
    CtrGpu_waitIdle();
    r->inFrame = false;
    if (ready) {
        // Nothing has allocated VRAM since: what is there is what the frame left.
        uint32_t zero0 = mirrorTestCount(vram[0], size, 0), pattern1 = mirrorTestCount(vram[1], size, MIRROR_TEST_PATTERN);
        MIRROR_CHECK(zero0 == size, "the freed copy's VRAM kept its fill of 0: %u of %u bytes\n", (unsigned) zero0, (unsigned) size);
        MIRROR_CHECK(pattern1 == size, "control: the kept copy's fill landed: %u of %u bytes\n", (unsigned) pattern1, (unsigned) size);
        CtrTextures_releaseMirrors(cache, true);
    }
    for (int i = 0; 2 > i; i++) {
        if (tiles[i].tex.data != nullptr) C3D_TexDelete(&tiles[i].tex);
    }
    logInfo(MIRROR_TEST_TAG ": done: %d passed, %d failed\n", passed, failed);
#undef MIRROR_CHECK
}

static bool selfTestFcram(Renderer* renderer, const char* name) {
    if (strcmp(name, "fcram_target") != 0) {
        logWarn("Renderer: no self-test '%s'\n", name);
        return false;
    }
    CtrRenderer* r = (CtrRenderer*) renderer;
    CtrProbe p = { .r = r, .vt = renderer->vtable };
    bool filter = renderer->texFilter;
    logInfo(PROBE_TAG ": start, %.0f KB VRAM free, %.1f MB linear free\n", (double) vramSpaceFree() / 1024.0,
            (double) linearSpaceFree() / (1024.0 * 1024.0));
    uint64_t start = svcGetSystemTick();
    CtrRenderer_beginFrame(renderer);
    // The 75f2d29 probe on hardware: memory fills never reach FCRAM. Both
    // kinds of target are cleared with a quad, but in probeMemoryFill.
    r->quadClears = true;
    probeCorrectness(&p);
    probeTimings(&p);
    probeWide(&p);
    probeEdges(&p);
    probeMemoryFill(&p);
    r->quadClears = false;
    renderer->vtable->gpuSetBlendMode(renderer, bm_normal);
    renderer->vtable->gpuSetBlendEnable(renderer, true);
    renderer->vtable->gpuSetTexFilter(renderer, filter);
    // The frame ends unshown: nothing was drawn for the screens.
    flushBatch(r);
    CtrSuspendedFrame f;
    endFrameEarly(r, &f);
    CtrGpu_waitIdle();
    r->inFrame = false;
    logInfo(PROBE_TAG ": done in %.0f ms: %d passed, %d failed, %d skipped\n",
            (double) (svcGetSystemTick() - start) / (double) (SYSCLOCK_ARM11 / 1000), (int) p.passed, (int) p.failed, (int) p.skipped);
    CtrLog_flush();
    return true;
}
