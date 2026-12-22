// ===== Held frames: where each hitch is, in the standard bench, no special build.
//
// Presentation v1 (ctr_benchfid_rooms.inc) counts per room visit how long each shown frame stayed up. Here every flip
// that ended a hold of 3 or more vblanks in a measured window (a frame the player saw for longer than a 30 fps slot) is
// listed with the frame it came from, so that one can run that frame on Azahar (tools/analysis/azframe.py) and look
// at it. Included at the end of ctr_benchmark.c and hooked by link-time wraps (end of this file), so no existing
// function moves. The lines come at the scene's result, before its room lines (cold: nothing is written while
// measuring):
//     held_frame <id> frame=<f> room=<room> vb=<n> class=<c> ms=<t> step=<t> draw=<t> gpu=<t> gpuwait=<t>
//         tex=<t> snd=<t>                                              (benchmark.txt and [result], one line each)
//     held_frames <id> play=N entry=N hidden=N black=N cut=N                         (benchmark.txt and [result])
// At most HELD_MAX lines a scene (the first ones); cut says how many more there were (the counts include them).
//   frame   the game frame (runner->frameCount: the counter of the bench's "measured frames A-B" line, the scene
//           scripts and Azahar). The pacer flips a frame once the GPU has drawn it and its slot has come, so the late
//           flip the bench sees as frame F+2 begins is the one after frame F's (or F+1's): of the two frames before,
//           F+1 if its interval was over a slot and longer than F's, else F.
//   vb      vblanks the frame before it stayed up (3 = one 30 fps frame dropped; 8+ holds at their mean).
//   class   play: a hitch in play (what fails a scene, tools/analysis/ut_beta_board.py and dr_board.py);
//           entry: a visible hold of one of a room's first three frames (visits after the first or a restart);
//           hidden: a hold ending during the pacer's room-load span, including the flip that first shows the new room;
//             presentation leaves it out too;
//           black: the outgoing pages carrying the game sample black (8 by 8 points, every channel under 8).
//             An unresolved page or flip remains play.
//   ms      the frame's interval (its start to the next frame's start); step and draw as main.c times them; gpu the
//           GPU's time for the frame; gpuwait the main thread waiting for the GPU's frame before; tex
//           texture page load time; snd sound load time. Times in ms with one decimal (kept as floats). SD reads other than
//           texture and sound loads are not counted (spikerec builds count them).
// The cause (spikerec's rules) is worked out from these by the boards (ut_beta_board.py held_cause), to keep the
// late code small. Code and constants in .text.stallfix_late, state in .bss.stallfix_late (late_reserve.ld).
#define HELD_LATE __attribute__((noinline, noclone, optimize("Os"), section(".text.stallfix_late")))
#define HELD_CONST(name, value) static const char name[] __attribute__((section(".text.stallfix_late.constants"))) = value
#define HELD_MAX 24u
#define HELD_SLOT 33.4f // two vblanks, ms

uint64_t CtrAudioSystem_heldLoadTicks(AudioSystem* audio);

// t: ms, step, draw, gpu, gpuwait, tex, snd. frame 0: not recorded (frame 0 is never measured).
typedef struct {
    uint32_t frame;
    float t[7];
    uint8_t vb, cls, visit;
} BenchHeld;

static struct {
    BenchHeld ring[4]; // the last frames, by frame & 3
    BenchHeld list[HELD_MAX];
    uint16_t counts[4];
    uint16_t listed, cut;
    bool started, open;
    float texMs;
    uint32_t wait, snd; // tick totals, low words (a frame is far under 2^32 ticks, 16 s)
} benchHeld __attribute__((section(".bss.stallfix_late")));

HELD_CONST(heldClasses, "play\0\0\0entry\0\0hidden\0black");
HELD_CONST(heldLine, "held_frame %s frame=%lu room=%s vb=%u class=%s ms=%.1f step=%.1f draw=%.1f gpu=%.1f "
                     "gpuwait=%.1f tex=%.1f snd=%.1f\n");
HELD_CONST(heldTotal, "held_frames %s play=%u entry=%u hidden=%u black=%u cut=%u\n");

// Held-page evidence, taken before the flip that ends the hold.
extern bool CtrScreens_onBottom;
bool CtrScreens_gameBelow(void);
#ifdef ENABLE_WAD16
bool CtrMidfight_splitShown(void);
#endif

#define HELD_BLACK_CODE __attribute__((noinline, noclone, optimize("Os"), section(".text_heldblack")))
#define HELD_BLACK_BSS __attribute__((section(".bss_heldblack_late,\"aw\",%nobits @")))
uint32_t CtrBenchHeld_watch HELD_BLACK_BSS; // window generation above the low two bits; bit 0: active, bit 1: needs bottom
static uint32_t heldWindow HELD_BLACK_BSS;
static uint32_t heldTopBlackFlip HELD_BLACK_BSS;
static uint32_t heldBothBlackFlip HELD_BLACK_BSS;

static HELD_BLACK_CODE bool heldNeedsBottom(void) {
    if (CtrScreens_gameBelow()) return true;
#ifdef ENABLE_WAD16
    if (CtrMidfight_splitShown()) return true;
#endif
    Renderer* renderer = bench.session.renderer;
    if (renderer == nullptr) return false;
    CtrDisplaySettings display = CtrRenderer_getDisplay(renderer);
    return display.bottomMode == BOTTOM_MODE_MAGNIFIER ||
           (display.dialogueBottom && CtrRenderer_dialogueShown(renderer));
}

static HELD_BLACK_CODE void heldWatch(bool newWindow) {
    if (newWindow) heldWindow += 4;
    __atomic_store_n(&CtrBenchHeld_watch, heldWindow | (heldNeedsBottom() ? 3u : 1u), __ATOMIC_RELEASE);
}

static HELD_BLACK_CODE void heldCheckClosed(bool measuring) {
    if (!measuring) __atomic_store_n(&CtrBenchHeld_watch, 0, __ATOMIC_RELEASE);
}

// libctru stores each LCD column bottom-up. Invalidate the sampled span once per column.
static HELD_BLACK_CODE bool heldGridBlack(const u8* fb, u16 columns, bool rgb565) {
    unsigned pixelBytes = rgb565 ? 2u : 3u;
    bool direct = true;
    for (unsigned x = 0; x < 8; ++x) {
        unsigned column = (2u * x + 1u) * columns / 16u;
        const u8* pixels = fb + column * 240u * pixelBytes;
        uintptr_t start = (uintptr_t)(pixels + 14u * pixelBytes) & ~(uintptr_t)31u;
        uintptr_t end = ((uintptr_t)(pixels + 225u * pixelBytes) + 31u) & ~(uintptr_t)31u;
        u32 bytes = (u32)(end - start);
        if (direct) direct = R_SUCCEEDED(svcInvalidateProcessDataCache(CUR_PROCESS_HANDLE, (u32)start, bytes));
        if (!direct && R_FAILED(GSPGPU_InvalidateDataCache((const void*)start, bytes))) return false;
        for (unsigned y = 0; y < 8; ++y) {
            unsigned row = y * 30u + 15u;
            const u8* p = pixels + (239u - row) * pixelBytes;
            if (rgb565) {
                if ((*(const u16*) p & 0xFFDFu) != 0) return false;
            } else if ((p[0] | p[1] | p[2]) >= 8) return false;
        }
    }
    return true;
}

// Called with the pacer lock held, before any new game page is queued. A single-buffered screen may already have
// been written by the incoming frame's transfer. Only an intact, selected front page can establish a black hold.
static HELD_BLACK_CODE bool heldScreenBlack(gfxScreen_t screen) {
    GSPGPU_FramebufferFormat format = gfxGetScreenFormat(screen);
    if (format != GSP_BGR8_OES && format != GSP_RGB565_OES) return false;
    u16 w = 0, h = 0;
    const u8* back = gfxGetFramebuffer(screen, GFX_LEFT, nullptr, nullptr);
    gfxSetDoubleBuffering(screen, false);
    const u8* fb = gfxGetFramebuffer(screen, GFX_LEFT, &w, &h);
    gfxSetDoubleBuffering(screen, back != fb);
    if (fb == nullptr || fb == back || w != 240 || (h != 320 && h != 400 && h != 800) ||
        gspIsPresentPending(screen)) return false;
    u32 regs[5];
    if (R_FAILED(GSPGPU_ReadHWRegs(0x400468u + screen * 0x100u, regs, sizeof(regs))) ||
        (regs[2] & 7u) != (u32) format) return false;
    u32 shown = regs[regs[4] & 1u]; // no present is pending, so the selected page is already in use
    return shown != 0 && osConvertVirtToPhys(fb) == shown && heldGridBlack(fb, h, format == GSP_RGB565_OES);
}

uint8_t CtrBenchHeld_probe(bool bottom);
HELD_BLACK_CODE uint8_t CtrBenchHeld_probe(bool bottom) {
    // Split is single-buffered below. Refuse that page before reading the top.
    if ((bottom && !heldScreenBlack(GFX_BOTTOM)) || !heldScreenBlack(GFX_TOP)) return 0;
    return bottom ? 3u : 1u;
}

void CtrBenchHeld_publish(uint32_t flip, uint8_t proof);
HELD_BLACK_CODE void CtrBenchHeld_publish(uint32_t flip, uint8_t proof) {
    if (proof & 2u) __atomic_store_n(&heldBothBlackFlip, flip, __ATOMIC_RELEASE);
    if (proof & 1u) __atomic_store_n(&heldTopBlackFlip, flip, __ATOMIC_RELEASE);
}

void CtrBenchHeld_capture(uint32_t flip, bool bottom);
HELD_BLACK_CODE void CtrBenchHeld_capture(uint32_t flip, bool bottom) {
    CtrBenchHeld_publish(flip, CtrBenchHeld_probe(bottom));
}

static HELD_BLACK_CODE bool heldBlack(uint32_t flip) {
    // Bottom-only holds remain in play until validated against real bottom-game pages.
    if (flip == 0 || CtrScreens_onBottom || __atomic_load_n(&heldTopBlackFlip, __ATOMIC_ACQUIRE) != flip) return false;
    return !heldNeedsBottom() || __atomic_load_n(&heldBothBlackFlip, __ATOMIC_ACQUIRE) == flip;
}
#ifndef CTRPORT_PACER_OBSERVE
static void bfHeldReport(const char* id);
void CtrBenchHeld_captureTiming(uint32_t window, uint64_t ticks[3]);
static const char heldPolicy[] __attribute__((section(".text_heldblack.constants"))) =
    "held_policy %s split_black=unconfirmed split_black_counts_as=play (single-buffered bottom)\n";
static const char heldCaptureStats[] __attribute__((section(".text_heldblack.constants"))) =
    "held_capture %s samples=%llu total_ticks=%llu max_ticks=%llu\n";

static HELD_BLACK_CODE void heldStopAndReport(const char* id) {
    heldCheckClosed(false);
    uint64_t ticks[3];
    CtrBenchHeld_captureTiming(heldWindow, ticks);
    char row[256];
    snprintf(row, sizeof(row), roomsPathFormat, bench.session.gameDir, roomsFileName);
    FILE* f = fopen(row, roomsFileMode);
    emit(f, heldPolicy, id);
    emit(f, heldCaptureStats, id, (unsigned long long)ticks[0], (unsigned long long)ticks[1],
         (unsigned long long)ticks[2]);
    if (f != nullptr) fclose(f);
    bfHeldReport(id);
}
#endif
#undef HELD_BLACK_BSS
#undef HELD_BLACK_CODE

// One held flip of vb vblanks seen as frame now begins; hidden: the hold presentation v1 leaves out.
static inline __attribute__((always_inline)) void heldAdd(uint32_t now, uint32_t vb, const CtrBenchFlip* hidden, uint32_t flip) {
    uint32_t visit = benchRooms.count - 1, first = (uint32_t) benchRooms.visits[visit].firstFrame;
    const BenchHeld* f2 = &benchHeld.ring[(now - 2) & 3];
    const BenchHeld* f1 = &benchHeld.ring[(now - 1) & 3];
    uint32_t want = now - 2;
    uint8_t cls = 0;
    if (hidden) {
        want = hidden->loadFrame - !hidden->arrival;
        cls = 2;
    } else {
        if (f1->frame == now - 1 && f1->t[0] > HELD_SLOT + 0.5f && (f2->frame != now - 2 || f1->t[0] > f2->t[0])) want = now - 1;
        if (visit > 0 && want >= first && first + 3 > want) cls = 1;
        else if (heldBlack(flip)) cls = 3;
    }
    benchHeld.counts[cls]++;
    if (benchHeld.listed >= HELD_MAX) {
        benchHeld.cut++;
        return;
    }
    BenchHeld* r = &benchHeld.list[benchHeld.listed++];
    *r = benchHeld.ring[want & 3];
    if (r->frame != want) {
        memset(r, 0, sizeof(*r));
        r->frame = want;
    }
    r->vb = vb > 255 ? 255 : (uint8_t) vb;
    r->cls = cls;
    r->visit = (uint8_t) (want >= first || visit == 0 ? visit : visit - 1);
}

// The frame just ended goes in the timing ring. The presentation read supplies the visible histogram and the same
// exact hidden intervals it excluded, so held totals and per-visit presentation cannot disagree about the load.
static void HELD_LATE heldRead(const CtrBenchFlipRead* read, uint32_t before, const uint32_t* d, uint32_t longSum,
                               uint32_t visible, bool capture) {
    if (benchfidShown.newWindow) {
        memset(&benchHeld, 0, sizeof(benchHeld));
        benchHeld.open = true;
        heldWatch(true);
        return;
    }
    // benchshownRoomsCollect's condition (benchRoomsCollect counts work after it: one read a frame).
    if (!benchHeld.open || !benchRooms.active || benchRooms.count == 0 || bench.measureFrames <= (int32_t) benchRooms.work)
        return;
    heldWatch(false);
    Runner* runner = bench.session.runner;
    uint32_t now = (uint32_t) runner->frameCount;
    CtrRenderStats rs = CtrRenderer_getStats(bench.session.renderer);
    uint32_t wait = (uint32_t) CtrGpu_waitTotalTicks();
    uint32_t snd = runner->audioSystem != nullptr ? (uint32_t) CtrAudioSystem_heldLoadTicks(runner->audioSystem) : 0;
    BenchHeld* f = &benchHeld.ring[(now - 1) & 3];
    memset(f, 0, sizeof(*f));
    if (benchHeld.started) {
        f->frame = now - 1;
        f->t[0] = (float) runner->deltaTime * 0.001f;
        f->t[1] = (float) (bench.stepSum - benchRooms.previousStep);
        f->t[2] = (float) (bench.drawSum - benchRooms.previousDraw);
        // The GPU's last finished frame is the one before.
        benchHeld.ring[(now - 2) & 3].t[3] = rs.gpuMs;
        f->t[4] = (float) (wait - benchHeld.wait) * (float) (1.0 / CPU_TICKS_PER_MSEC);
        f->t[5] = rs.textureLoadMs - benchHeld.texMs;
        // The audio system's window total starts again each stats window.
        f->t[6] = (float) (snd >= benchHeld.snd ? snd - benchHeld.snd : snd) * (float) (1.0 / CPU_TICKS_PER_MSEC);
    }
    benchHeld.started = true;
    benchHeld.wait = wait;
    benchHeld.snd = snd;
    benchHeld.texMs = rs.textureLoadMs;
    if (capture) return;
    uint32_t end = read->totals.flips, flips = end - before;
    uint32_t n = flips < CTR_BENCH_FLIPS ? flips : CTR_BENCH_FLIPS;
    for (uint32_t i = n; i > 0; i--) {
        uint32_t serial = end - i + 1;
        const CtrBenchFlip* hidden = &read->recent[serial % CTR_BENCH_FLIPS];
        if (hidden->serial == serial && hidden->loadFrame != 0 && hidden->vblanks >= 3)
            heldAdd(now, hidden->vblanks, hidden, serial);
    }
    if (visible == 0) return;
    uint32_t flip = flips == 1 ? end : 0;
    for (int32_t i = CTR_FLIP_BUCKETS - 1; i >= 2; i--)
        for (uint32_t j = 0; j < d[i]; j++)
            heldAdd(now, i == CTR_FLIP_BUCKETS - 1 ? longSum / d[i] : (uint32_t) i + 1, nullptr, flip);
}

// At the scene's result (computeResult, cold), appended to benchmark.txt as the room lines are.
static inline __attribute__((always_inline)) void heldReport(const char* id) {
    char row[256];
    snprintf(row, sizeof(row), roomsPathFormat, bench.session.gameDir, roomsFileName);
    FILE* f = fopen(row, roomsFileMode);
    for (uint32_t i = 0; i < benchHeld.listed; i++) {
        const BenchHeld* r = &benchHeld.list[i];
        emit(f, heldLine, id, (unsigned long) r->frame, benchRooms.visits[r->visit].room, r->vb, heldClasses + 7 * r->cls,
             (double) r->t[0], (double) r->t[1], (double) r->t[2], (double) r->t[3], (double) r->t[4],
             (double) r->t[5], (double) r->t[6]);
    }
    emit(f, heldTotal, id, benchHeld.counts[0], benchHeld.counts[1], benchHeld.counts[2], benchHeld.counts[3],
         benchHeld.cut);
    if (f != nullptr) fclose(f);
    benchHeld.open = false;
}

#ifndef CTRPORT_PACER_OBSERVE

// benchfix: the report is bfHeldReport (ctr_benchmark.c, after this file), which first
// completes the window's last read (the gpu and gpuwait benchfix fills in), then runs heldReport. The
// held lines' window boundary (bfHeldBoundary) runs first.
static void bfHeldBoundary(void);
void __real_CtrPacer_logLevels(const char* id, const CtrLevelTotals* start, double seconds);
void __wrap_CtrPacer_logLevels(const char* id, const CtrLevelTotals* start, double seconds);
__attribute__((noinline, no_reorder, optimize("Os"), section(".text.stallfix_late"))) void __wrap_CtrPacer_logLevels(const char* id,
        const CtrLevelTotals* start, double seconds) {
    __real_CtrPacer_logLevels(id, start, seconds);
    if (benchHeld.open && benchRooms.active && !sweep.on) {
        bfHeldBoundary(); // a window that closes in the call after its first read
        heldStopAndReport(id);
    }
}
#endif

#undef HELD_LATE
#undef HELD_CONST
#undef HELD_MAX
#undef HELD_SLOT
