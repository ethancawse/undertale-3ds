// The fight sign-off recording (tools/ci/signoff.py): non-public UNDERTALE builds only,
// the builds that have z_shotepoch.c (CMakeLists.txt links StateHash_begin and StateHash_endFrame here).
//
// With signoff.txt in the game folder, a --statehash run hashes what ships instead of what the draw-hash wrapper sees:
//   - the runner state for comparison. StateHash_begin opens state_hash.log and turns on the virtual clock's per-frame
//     step, but the renderer's table it wrapped is put back at once, so every draw takes the shipping route (the
//     wrapper replaces drawSprite's entry, which sends Split's cameras to forced syncs and per-strip draws:
//     25,317 syncs in Napstablook against 1,175 without it). Direct StateHash_runDraw calls can still
//     update the draw hash and call count. They cover only part of Draw, so signoff.py ignores both columns.
//   - the two pictures the LCDs show. At each frame's state line (after its Draw, before its present) the main
//     thread waits until neither screen has a present pending or held, as the displayed pairs do (z_shotepoch.c),
//     then hashes both shown pages, and keeps the hashes only if neither screen published while it read. The pages
//     are the previous present's. No screenshot is asked, so no renderer path changes for the capture.
// signoff_pictures.log in the game folder, one line a frame (flushed every 64 frames, as state_hash.log):
//   <frame> <top hash> <bottom hash> <top publication> <bottom publication> <polls>
// a hash being 16 hex digits over the page's format, size and bytes, or "-" when the page was unavailable, unsettled
// or flipped while read. The publications and polls are emulator timing: the comparison never reads them.
// signoff.txt's "dump <frame>" lines (at most SO_DUMPS) also save that line's two hashed pages as they are in memory,
// signoff_<frame>_<top|bottom>.bin: "SOPG", width and height (u16 each, the page's own: 240 by 400 or 320), bytes
// per pixel (u8: 3 BGR8, 2 RGB565), then the page; the stills a comparison shows come from these.
#include <3ds.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli/state_hash.h"
#include "ctr_bottomrgb8.h"
#include "ctr_log.h"
#include "ctr_shotepoch.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"

#define SO_POLLS 60u
#define SO_POLL_NS 2000000LL
#define SO_DUMPS 16

typedef struct {
    const uint8_t* fb;
    uint8_t* copy; // a dump frame's page, taken under the console lock
    uint64_t hash;
    u16 w, h;
    uint8_t bpp;
    bool ok;
} SoPage;

static FILE* soOut;
static int32_t soDump[SO_DUMPS];
static int soDumps;
static u64 soHashTicks, soAllTicks; // guest time in the pictures' hash, and in the whole sign-off line
static uint32_t soFrames;

void __real_StateHash_begin(const char* path, struct Renderer* renderer);
void __wrap_StateHash_begin(const char* path, struct Renderer* renderer);
void __real_StateHash_endFrame(struct Runner* runner);
void __wrap_StateHash_endFrame(struct Runner* runner);

void __wrap_StateHash_begin(const char* path, struct Renderer* renderer) {
    RendererVtable* own = renderer->vtable;
    __real_StateHash_begin(path, renderer);
    FILE* on = fopen(CTRPORT_GAME_DIR "/signoff.txt", "rb");
    if (on == NULL) return;
    char line[64];
    int frame;
    while (fgets(line, sizeof(line), on) != NULL) {
        if (sscanf(line, "dump %d", &frame) == 1 && SO_DUMPS > soDumps) soDump[soDumps++] = frame;
    }
    fclose(on);
    renderer->vtable = own;
    soOut = fopen(CTRPORT_GAME_DIR "/signoff_pictures.log", "wb");
    if (soOut != NULL) setvbuf(soOut, NULL, _IOFBF, 16384);
    logInfo("signoff: runner state hash only for comparison (draw hash and calls: partial); shown pictures %s; "
            "%d dump frame(s)\n",
            soOut != NULL ? "hashed into signoff_pictures.log" : "NOT hashed: signoff_pictures.log would not open",
            soDumps);
}

static bool soSettled(CtrShotepoch* e) {
    CtrShotepoch_snapshot(GFX_TOP, &e[0]);
    CtrShotepoch_snapshot(GFX_BOTTOM, &e[1]);
    return e[0].publicationValid && e[1].publicationValid && !e[0].pending && !e[1].pending && !e[0].held &&
           !e[1].held;
}

// Four interleaved FNV-1a streams over 32-bit words (a 32-bit multiply each; 64-bit FNV cost about 7 ms a frame
// when measured), folded to 64 bits and mixed; the format and size go in first, so a page of another shape
// differs.
static void soHashPage(gfxScreen_t screen, SoPage* p, bool dump) {
    p->fb = CtrRgb8_peekShown(screen, GFX_LEFT, &p->w, &p->h);
    if (p->fb == NULL || p->w == 0 || p->h == 0) return;
    p->bpp = gfxGetScreenFormat(screen) == GSP_RGB565_OES ? 2u : 3u;
    size_t bytes = (size_t) p->w * p->h * p->bpp; // 240 rows: every page is a whole number of 16-byte groups
    GSPGPU_InvalidateDataCache((void*) p->fb, (u32) bytes);
    uint32_t a = 0x811C9DC5u ^ ((uint32_t) p->w << 16 | p->h), b = 0x811C9DC5u ^ p->bpp, c = 0x9E3779B9u,
             d = 0x7F4A7C15u;
    const uint32_t* q = (const uint32_t*) (const void*) p->fb;
    for (size_t i = 0, n = bytes / 16u; n > i; i++, q += 4) {
        a = (a ^ q[0]) * 0x01000193u;
        b = (b ^ q[1]) * 0x01000193u;
        c = (c ^ q[2]) * 0x01000193u;
        d = (d ^ q[3]) * 0x01000193u;
    }
    uint64_t x = ((uint64_t) (a ^ (c << 13 | c >> 19)) << 32) | (b ^ (d << 7 | d >> 25));
    x ^= x >> 31;
    x *= 0xBF58476D1CE4E5B9ull;
    x ^= x >> 27;
    x *= 0x94D049BB133111EBull;
    x ^= x >> 31;
    p->hash = x;
    p->ok = true;
    if (dump && (p->copy = malloc(bytes)) != NULL) memcpy(p->copy, p->fb, bytes);
}

static void soWriteDump(int32_t frame, const char* name, const SoPage* p) {
    char path[96];
    snprintf(path, sizeof(path), CTRPORT_GAME_DIR "/signoff_%d_%s.bin", (int) frame, name);
    FILE* f = fopen(path, "wb");
    if (f == NULL) return;
    const uint8_t head[9] = {'S', 'O', 'P', 'G', (uint8_t) p->w, (uint8_t) (p->w >> 8), (uint8_t) p->h,
                             (uint8_t) (p->h >> 8), p->bpp};
    bool ok = fwrite(head, 1, sizeof(head), f) == sizeof(head) &&
              fwrite(p->copy, 1, (size_t) p->w * p->h * p->bpp, f) == (size_t) p->w * p->h * p->bpp;
    if (fclose(f) != 0 || !ok) remove(path);
}

void __wrap_StateHash_endFrame(struct Runner* runner) {
    __real_StateHash_endFrame(runner);
    if (soOut == NULL) return;
    int32_t frame = runner->frameCount;
    u64 start = svcGetSystemTick();
    bool dump = false;
    for (int i = 0; soDumps > i; i++) dump = dump || soDump[i] == frame;
    CtrShotepoch pre[2], post[2];
    unsigned polls = 0;
    bool settled;
    while (!(settled = soSettled(pre)) && SO_POLLS > polls) {
        svcSleepThread(SO_POLL_NS);
        polls++;
    }
    SoPage page[2];
    memset(page, 0, sizeof(page));
    if (settled) {
        u64 read = svcGetSystemTick();
        CtrLog_beginConsole(); // the consoles paint shown pages: none paints while they are read
        soHashPage(GFX_TOP, &page[0], dump);
        soHashPage(GFX_BOTTOM, &page[1], dump);
        CtrLog_endConsole();
        soHashTicks += svcGetSystemTick() - read;
        if (!soSettled(post) || post[0].publication != pre[0].publication ||
            post[1].publication != pre[1].publication)
            page[0].ok = page[1].ok = false;
    }
    char a[17] = "-", b[17] = "-";
    if (page[0].ok) snprintf(a, sizeof(a), "%016llx", (unsigned long long) page[0].hash);
    if (page[1].ok) snprintf(b, sizeof(b), "%016llx", (unsigned long long) page[1].hash);
    fprintf(soOut, "%d %s %s %lu %lu %u\n", (int) frame, a, b, (unsigned long) pre[0].publication,
            (unsigned long) pre[1].publication, polls);
    if (frame % 64 == 0) fflush(soOut);
    for (int s = 0; 2 > s; s++) {
        if (page[s].ok && page[s].copy != NULL) soWriteDump(frame, s == 0 ? "top" : "bottom", &page[s]);
        free(page[s].copy);
    }
    soAllTicks += svcGetSystemTick() - start;
    if (++soFrames % 1024 == 0)
        logInfo("signoff: %lu frames, the pictures' hash %lu us a frame, the whole line %lu us (guest)\n",
                (unsigned long) soFrames, (unsigned long) (soHashTicks / soFrames / CPU_TICKS_PER_USEC),
                (unsigned long) (soAllTicks / soFrames / CPU_TICKS_PER_USEC));
}
