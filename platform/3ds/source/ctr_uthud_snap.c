// view_snap (uthud, made UNDERTALE's default by pixfix): at native drawing, the view's offset rounds to whole
// output pixels. Late code only (platform/3ds/late_reserve.ld): nothing here moves existing code or data.
//
// At native drawing (an application surface with shift > 0) 2^shift logical pixels share one output pixel. A view
// offset that isn't a multiple of that puts every edge on a pixel centre, and each draw then snaps one way or the
// other on its own. With the
// switch on, the projection's translation moves to a whole output pixel, so the picture moves rigidly.
// Only the render transform changes: view_xview, view_yview, cameras and instances keep their values. The snapped
// matrix is the renderer's gmlMatrices[MATRIX_PROJECTION], exposed by matrix_get(matrix_projection), and the
// internal world-view-projection uses it. UNDERTALE's 320x240 views on its 640x480 surface already move in
// whole output pixels; its 640x480 views (the battles) are the ones a 1 px offset splits.
//
// How it is reached without changing any existing function (docs/3ds-hardware.md, "Late code goes in a new file or
// at a file's end"): CtrRenderer_getDisplayCaps is wrapped (CMakeLists.txt; screens-port already wraps
// CtrRenderer_create, and a symbol has one wrapper). main.c calls CtrRenderer_getDisplayCaps right after each
// CtrRenderer_create. Once the switch is on, the renderer's vtable entries beginView, applyProjection and
// setRenderTarget point at hooks here. Each runs the original, then moves the projection's translation and hands it,
// with the current view, to the original applyProjection. That path recomputes the world-view-projection and re-runs
// setProjectionFromEngine, so the GPU and the CPU users of the projection (culling, smart grid mapping) agree. With the switch off, the vtable is never touched.
// ctr_renderer.c ends with UthudSnap_layout, the offsets of the private CtrRenderer fields read here.
//
// The switch: UNDERTALE defaults to 2. A "view_snap = N" line in settings.ini overrides it; the settings menu neither
// shows nor saves the key. 1 rounds an odd view offset down to the next lower even view (a +1 step shows the resting
// picture), 2 rounds it up (a +1 step shows the +2 picture, so a view offset of +2, 0, +1, 0 becomes a whole-pixel
// -1, 0, -1, 0 on screen), 0 is off. DELTARUNE builds leave all of this out (CMakeLists.txt wraps for UNDERTALE only)
// and ignore the key: there the snap makes walking characters and scrolling text jitter.
//
// The UNDERTALE 1.0 late reserve is tight, so this file is compiled with -Os (CMakeLists.txt) and kept small.

#include <stdint.h>
#include <stdio.h>

#include "common.h"
#include "ctr_display.h"
#include "ctr_renderer.h"
#include "log.h"
#include "matrix_math.h"
#include "renderer.h"
#include "runner.h"
#include "ctr_wrap_chain.h"
#define UTHUD_TEXT __attribute__((noinline, section(".text.late.uthud")))

#ifndef ENABLE_WAD17

#define UTHUD_SNAP_DEFAULT 2

// Offsets in CtrRenderer and CtrSurface (end of ctr_renderer.c).
enum { LAYOUT_BOUND_SURFACE, LAYOUT_SURFACES, LAYOUT_SURFACE_SIZE, LAYOUT_SURFACE_SHIFT, LAYOUT_VIEWPORT, LAYOUT_HOST_PASS };
extern const uint32_t UthudSnap_layout[6];
#define UTHUD_FIELD(base, index, type) (*(const type*) ((const char*) (base) + UthudSnap_layout[index]))

typedef struct {
    void (*beginView)(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH, int32_t portX, int32_t portY,
                      int32_t portW, int32_t portH, float viewAngle);
    void (*applyProjection)(Renderer* renderer, const Matrix4f* viewMatrix, const Matrix4f* projectionMatrix);
    bool (*setRenderTarget)(Renderer* renderer, int32_t surfaceID, bool implicitApplicationSurface);
} UthudSnapHooks;

// A float's bits (exact tests in integer code: +0 and -0 have no bits but the sign, 1.0f has one pattern).
typedef uint32_t __attribute__((may_alias)) UthudSnapBits;
#define UTHUD_ONE_BITS 0x3f800000u

// One block, so each function finds it all from one address. Global, not static: uthudSnapBeginView's assembly names
// it and UthudSnap_resnap, and reads saved at 0 and original at 8. Whole words: .bss ends the data segment, which
// must end on a word.
typedef struct {
    uint32_t saved[2]; // the renderer and the return address while an original runs (uthudSnapBeginView)
    UthudSnapHooks original;
    uint32_t on; // the switch: 0 off, 2 round up, anything else round down
} UthudSnapState;
__attribute__((aligned(4), section(".bss.late.uthud"))) UthudSnapState UthudSnap_state;

static inline __attribute__((always_inline)) float uthudSnapFloor(float x) {
    int32_t i = (int32_t) x;
    return (float) ((float) i > x ? i - 1 : i);
}

// A float-to-int conversion is only defined on this interval (NaN also fails the comparisons).
static inline __attribute__((always_inline)) bool uthudSnapFitsInt(float x) {
    return x >= -0x1p31f && x < 0x1p31f;
}

// An empty asm that keeps a float where it is: -ffast-math may otherwise regroup (k * (w + n) + t) - k * w into
// k * n + t, which rounds differently. "w" is a VFP register on the console; host fixtures take any operand.
#ifdef __arm__
#define UTHUD_OPAQUE(f) __asm__("" : "+w"(f))
#else
#define UTHUD_OPAQUE(f) __asm__("" : "+g"(f))
#endif

// The snap's calculation, pure (it reads only its arguments and writes only its outputs): UthudSnap_resnap,
// Origparity_resnap and UthudSnap_viewPlace (this file's end, the place a view's next draw shows) all go through these.
//
// The application surface's shift when *target, the surface drawn to, is it (2^shift surface pixels an output pixel),
// else 0: only native drawing onto the application surface is snapped.
static inline __attribute__((always_inline)) int32_t uthudSnapShift(const Renderer* renderer, const int32_t* target) {
    if (renderer->runner == nullptr) return 0;
    int32_t bound = *target;
    if (0 > bound || bound != renderer->runner->applicationSurfaceId) return 0;
    const char* surfaces = UTHUD_FIELD(renderer, LAYOUT_SURFACES, char*);
    return UTHUD_FIELD(surfaces + (size_t) bound * UthudSnap_layout[LAYOUT_SURFACE_SIZE], LAYOUT_SURFACE_SHIFT, int32_t);
}

// Surface pixels per room pixel on one axis, signed: the projection's row times the view's column for the axis, in clip
// units, times half the viewport.
static inline __attribute__((always_inline)) float uthudSnapRate(const float* p, const float* v, const int32_t* viewport, int axis) {
    const float* row = p + axis;
    const float* own = v + 4 * axis;
    return (row[0] * own[0] + row[4] * own[1] + row[8] * own[2]) * (float) viewport[2 + axis] * 0.5f;
}

// Whether the view is scaled (Origparity_resnap): a room pixel spans neither 1 nor 2 surface pixels on an axis (to float
// rounding; a view one pixel off either, 639 or 319 across 640, is 1/641 away).
static inline __attribute__((always_inline)) bool uthudSnapScaled(const float* p, const float* v, const int32_t* viewport) {
    bool scaled = false;
    for (int axis = 0; 2 > axis; axis++) {
        float k = __builtin_fabsf(uthudSnapRate(p, v, viewport, axis));
        if (__builtin_fabsf(k - 1.0f) > 1.0f / 1024.0f && __builtin_fabsf(k - 2.0f) > 1.0f / 1024.0f) scaled = true;
    }
    return scaled;
}

// The grid a view goes onto: whole output pixels (s: 2^shift surface pixels; view_snap 2 rounds an odd view up, any
// other switch down), or a scaled view's half surface pixels, rounding as view_snap 1 does, a quarter pixel short (off).
static inline __attribute__((always_inline)) void uthudSnapGrid(uint32_t on, int32_t shift, bool scaled, float* s, float* bias, float* off) {
    if (scaled) {
        *s = 0.5f, *bias = 0.515625f, *off = -0.25f;
    } else {
        *s = (float) (1 << shift), *bias = on == 2 ? 0.484375f : 0.515625f, *off = 0.0f;
    }
}

// The move onto the grid (uthudSnapGrid's for on, shift and scaled). Only an orthographic projection of an affine,
// unrotated view is moved: bottom rows (0, 0, 0, 1) exactly, and no x-y coupling in projection x view (column-major,
// m[column * 4 + row]). Per axis: where the room origin lands in surface pixels (pos; y down on game passes:
// setProjectionFromEngine negates Y on host passes, which already run down), and the move that puts it on the biased
// floor of the grid, less off: m in surface pixels along pos (m may be null), d in clip units. False where the view
// stands: not affine, rotated, an empty viewport (it draws nothing), a grid coordinate out of int range, or already on
// the grid to float rounding (an output pixel is 2^shift * 2 / viewport size in clip units).
// With rolled, the loop stays rolled (the empty asm hides its count, 2, from GCC, which would otherwise peel it: code
// size), and *rolled is that count for the caller's own loop.
static inline __attribute__((always_inline)) bool uthudSnapMove(const float* p, const float* v, const int32_t* viewport,
                                                                bool hostPass, uint32_t on, int32_t shift, bool scaled,
                                                                int* rolled, float* m, float* d) {
    const UthudSnapBits* pb = (const UthudSnapBits*) p;
    const UthudSnapBits* vb = (const UthudSnapBits*) v;
    if (((pb[3] | pb[7] | pb[11] | vb[3] | vb[7] | vb[11]) << 1 | (pb[15] ^ UTHUD_ONE_BITS) | (vb[15] ^ UTHUD_ONE_BITS)) != 0)
        return false;
    float s, bias, off;
    uthudSnapGrid(on, shift, scaled, &s, &bias, &off);
    bool moved = false;
    int axes = 2;
    if (rolled != nullptr) {
        __asm__("" : "+r"(axes));
        *rolled = axes;
    }
    for (int axis = 0; axes > axis; axis++) {
        const float* row = p + axis; // row[0], row[4], row[8], row[12]: the projection's row for this axis
        const float* other = v + 4 * (1 - axis); // the view's column for the other axis
        if (row[0] * other[0] + row[4] * other[1] + row[8] * other[2] != 0.0f) return false; // rotated
        float t = row[0] * v[12] + row[4] * v[13] + row[8] * v[14] + row[12];
        bool flip = axis == 1 && !hostPass;
        if (flip) t = -t;
        if (0 >= viewport[2 + axis]) return false;
        float half = (float) viewport[2 + axis] * 0.5f;
        float pos = (float) viewport[axis] + (1.0f + t) * half;
        float grid = pos / s + bias;
        if (!uthudSnapFitsInt(grid)) return false;
        float mv = uthudSnapFloor(grid) * s + off - pos;
        if (m != nullptr) m[axis] = mv;
        float e = mv / half;
        d[axis] = flip ? -e : e;
        if (__builtin_fabsf(e) >= 1e-4f) moved = true;
    }
    return moved;
}

// The grid is in camera space, not an object's world-view space. For the stock one/two-port-pixels-per-room-pixel
// grid, a whole-room move can reproduce the neighbouring view's rounded product exactly. Use the view translation
// even when an object's world matrix is set: the projection (also exposed to GML) must not depend on that matrix.
// With zero projection offset the rounded products differ by one step, so their difference is exact (including
// the cases where one is zero). With a nonzero offset, the final sum may not be representable after subtraction.
// Only try this for a unit view axis, sparse projection row, stock grid scale and whole-room projection offset.
// The other legal transforms keep the old clip-space addition. Returns the whole-room step n when it took one (the
// picture is then exactly the view whose translation is w + n), else 0 (no move, or the addition).
UTHUD_TEXT static float uthudSnapAxis(float* p, const float* v, int axis, float d, float half) {
    if (d == 0.0f) return 0.0f;
    const UthudSnapBits* pb = (const UthudSnapBits*) p;
    float k = p[5 * axis], w = v[12 + axis];
    float* t = &p[12 + axis];
    if (((pb[4 - 3 * axis] | pb[8 + axis]) << 1) == 0 &&
        __builtin_fabsf(v[5 * axis]) == 1.0f && w > -0x1p24f && w < 0x1p24f && (float) (int32_t) w == w) {
        float ak = __builtin_fabsf(k), ad = __builtin_fabsf(d);
        float scale = ak * half;
        if (scale == 1.0f || scale == 2.0f) {
            // A near-integer step is only roundoff on this grid if the projection offset is a whole room pixel.
            if (*t != 0.0f) {
                float q = *t / k;
                if (!(q > -0x1p23f && q < 0x1p23f)) goto additive;
                float offset = k * uthudSnapFloor(q + 0.5f);
                UTHUD_OPAQUE(offset);
                if (offset != *t) goto additive;
            }
            if (ad < ak / 64.0f) return 0.0f; // this axis is already on the grid
            if (__builtin_fabsf(ad - ak) < ak / 64.0f) {
                float n = (d < 0.0f) == (k < 0.0f) ? 1.0f : -1.0f;
                float x = k * w, even = k * (w + n);
                UTHUD_OPAQUE(x);
                UTHUD_OPAQUE(even);
                even += *t;
                UTHUD_OPAQUE(even);
                *t = even - x;
                return n;
            }
        }
    }
additive:
    *t += d;
    return 0.0f;
}

// Moves the view's offset (the translation of projection x view) to whole output pixels of the application surface.
// Odd offsets all round the same way: with view_snap = 1 the bias shows the next lower even view, with 2 the next
// higher one.
void UthudSnap_resnap(Renderer* renderer);
UTHUD_TEXT void UthudSnap_resnap(Renderer* renderer) {
    if (!UthudSnap_state.on) return;
    int32_t shift = uthudSnapShift(renderer, &UTHUD_FIELD(renderer, LAYOUT_BOUND_SURFACE, int32_t));
    const int32_t* viewport = &UTHUD_FIELD(renderer, LAYOUT_VIEWPORT, int32_t); // x, y, w, h
    if (0 >= shift) return;
    bool hostPass = UTHUD_FIELD(renderer, LAYOUT_HOST_PASS, bool);
    const float* p = renderer->gmlMatrices[MATRIX_PROJECTION].m;
    const float* v = renderer->gmlMatrices[MATRIX_VIEW].m;
    float d[2];
    int axes;
    if (!uthudSnapMove(p, v, viewport, hostPass, UthudSnap_state.on, shift, false, &axes, nullptr, d)) return;
    // The bottom row is (0, 0, 0, 1), so moving the clip-space result by (dx, dy) moves the translation column only.
    // ctrApplyProjection (Renderer_applyProjection copies both matrices before it stores any) then recomputes the
    // world-view and world-view-projection, as setMatrix would, without a by-value matrix argument.
    Matrix4f* projection = &renderer->gmlMatrices[MATRIX_PROJECTION];
    for (int axis = 0; axes > axis; axis++)
        uthudSnapAxis(projection->m, v, axis, d[axis], (float) viewport[2 + axis] * 0.5f);
    UthudSnap_state.original.applyProjection(renderer, &renderer->gmlMatrices[MATRIX_VIEW], projection);
}

// beginView has ten arguments, six of them on the stack. Forwarding them in C copies each one; this keeps the stack as
// the caller left it, so the original reads them in place: the renderer and the return address wait in
// UthudSnap_state.saved (one render thread, and neither original calls a vtable entry), and the snap runs as a tail
// call. UthudSnap_applyProjection, the applyProjection hook, is a second entry that shares the tail and the literal.
// UthudSnap_setRenderTarget, the setRenderTarget hook, shares the literal: its arguments are all in registers, so it
// keeps the renderer and the return address on the stack, then swaps the original's result in for the renderer around
// the snap (8 B less than the same in C, for the UNDERTALE 1.0 reserve).
// Reached only through the vtable, so no caller is compiled against their register use (naked
// stubs).
_Static_assert(__builtin_offsetof(UthudSnapState, saved) == 0 && __builtin_offsetof(UthudSnapState, original.beginView) == 8 &&
                   __builtin_offsetof(UthudSnapState, original.applyProjection) == 12 &&
                   __builtin_offsetof(UthudSnapState, original.setRenderTarget) == 16,
               "uthudSnapBeginView's offsets");
void UthudSnap_applyProjection(Renderer* renderer, const Matrix4f* viewMatrix, const Matrix4f* projectionMatrix);
bool UthudSnap_setRenderTarget(Renderer* renderer, int32_t surfaceID, bool implicitApplicationSurface);
static __attribute__((naked, noinline, section(".text.late.uthud"))) void uthudSnapBeginView(
    MAYBE_UNUSED Renderer* renderer, MAYBE_UNUSED int32_t viewX, MAYBE_UNUSED int32_t viewY, MAYBE_UNUSED int32_t viewW,
    MAYBE_UNUSED int32_t viewH, MAYBE_UNUSED int32_t portX, MAYBE_UNUSED int32_t portY, MAYBE_UNUSED int32_t portW,
    MAYBE_UNUSED int32_t portH, MAYBE_UNUSED float viewAngle) {
    __asm__("ldr ip, =UthudSnap_state\n\t"
            "stmia ip, {r0, lr}\n\t"
            "ldr ip, [ip, #8]\n\t" // original.beginView
            ".Luthud_snap_call:\n\t"
            "blx ip\n\t"
            "ldr ip, =UthudSnap_state\n\t"
            "ldmia ip, {r0, lr}\n\t"
            "b Origparity_resnap\n\t" // UthudSnap_resnap, or the scaled grid (the file's end)
            ".global UthudSnap_applyProjection\n\t"
            ".type UthudSnap_applyProjection, %function\n\t"
            "UthudSnap_applyProjection:\n\t"
            "ldr ip, =UthudSnap_state\n\t"
            "stmia ip, {r0, lr}\n\t"
            "ldr ip, [ip, #12]\n\t" // original.applyProjection
            "b .Luthud_snap_call\n\t"
            ".size UthudSnap_applyProjection, . - UthudSnap_applyProjection\n\t"
            ".global UthudSnap_setRenderTarget\n\t"
            ".type UthudSnap_setRenderTarget, %function\n\t"
            "UthudSnap_setRenderTarget:\n\t"
            "push {r0, lr}\n\t" // the renderer, the return address (8 B: the stack stays 8-aligned)
            "ldr ip, =UthudSnap_state\n\t"
            "ldr ip, [ip, #16]\n\t" // original.setRenderTarget
            "blx ip\n\t"
            "ldr r1, [sp]\n\t"
            "str r0, [sp]\n\t" // its result, popped into r0 on return
            "mov r0, r1\n\t"
            "bl Origparity_resnap\n\t"
            "pop {r0, pc}\n\t"
            ".size UthudSnap_setRenderTarget, . - UthudSnap_setRenderTarget\n\t"
            ".ltorg");
}

// CtrDisplayCaps is two bools, returned in r0 (AAPCS: a composite of 4 bytes or less): passed through as a word, so
// the wrapper doesn't unpack and repack it.
uint32_t CTR_DISPLAYCAPS_AFTER_UTHUD(Renderer* renderer);
uint32_t __wrap_CtrRenderer_getDisplayCaps(Renderer* renderer);

// Whole words each, in its own read-only section (a string literal would grow .rodata).
#define UTHUD_WORDS(lit) ((sizeof(lit) + 3) & ~(size_t) 3)
#define UTHUD_SNAP_KEY " view_snap = %d"
#define UTHUD_SNAP_PATH CTRPORT_GAME_DIR "/settings.ini"
#define UTHUD_SNAP_LOG "Display: view_snap %d\n"
static const char uthudSnapKey[UTHUD_WORDS(UTHUD_SNAP_KEY)] __attribute__((aligned(4), section(".rodata.late.uthud"))) = UTHUD_SNAP_KEY;
static const char uthudSnapPath[UTHUD_WORDS(UTHUD_SNAP_PATH)] __attribute__((aligned(4), section(".rodata.late.uthud"))) = UTHUD_SNAP_PATH;
static const char uthudSnapRead[4] __attribute__((aligned(4), section(".rodata.late.uthud"))) = "r";
static const char uthudSnapLog[UTHUD_WORDS(UTHUD_SNAP_LOG)] __attribute__((aligned(4), section(".rodata.late.uthud"))) = UTHUD_SNAP_LOG;

// main.c asks for the display caps right after each CtrRenderer_create, before it draws anything, and again when the
// options menu opens or saves. Each time the switch is read again: the default (2 for UNDERTALE), then settings.ini's
// last view_snap line. 0 off, 2 round up, any other value rounds down (UthudSnap_resnap).
// The vtable entries go back in whenever they are not already the hooks: CtrRenderer_create fills ctrVtable again
// each time it runs.
UTHUD_TEXT uint32_t __wrap_CtrRenderer_getDisplayCaps(Renderer* renderer) {
    uint32_t caps = CTR_DISPLAYCAPS_AFTER_UTHUD(renderer);
    int value = UTHUD_SNAP_DEFAULT;
    FILE* f = fopen(uthudSnapPath, uthudSnapRead);
    if (f != nullptr) {
        char line[128];
        while (fgets(line, sizeof(line), f) != nullptr) sscanf(line, uthudSnapKey, &value);
        fclose(f);
    }
    UthudSnap_state.on = (uint32_t) value;
    logInfo(uthudSnapLog, value);
    RendererVtable* vtable = renderer->vtable; // ctr_renderer.c's static ctrVtable
    if (UthudSnap_state.on && vtable->beginView != uthudSnapBeginView) {
        UthudSnap_state.original.beginView = vtable->beginView;
        UthudSnap_state.original.applyProjection = vtable->applyProjection;
        UthudSnap_state.original.setRenderTarget = vtable->setRenderTarget;
        vtable->beginView = uthudSnapBeginView;
        vtable->applyProjection = UthudSnap_applyProjection;
        vtable->setRenderTarget = UthudSnap_setRenderTarget;
    }
    return caps;
}

// ===[ soulshake: the snap stands down while the view scrolls ]===
// The snap is for shakes: a view that swings back and forth around a rest, with the content fixed in the room. A view
// that scrolls one way usually carries content with it (Photoshop Flowey's intro: the SOUL's y is set to its rest plus
// the view's, so the PC holds it still). Snapping each odd view of such a scroll moves that content by half an output
// pixel every other frame: the SOUL hopped 1 px at 15 Hz. So view 0's position is followed per
// frame (beginView), and while either axis scrolls steadily, view_snap is off for the frame: the picture is then the
// view_snap = 0 picture, which is what native drawing gives everywhere else.
//
// Steady, per axis: the view cut (a jump of more than 64 px, or a new view size), then moved, and has kept moving one
// way since, resting no more than 3 frames at a time. A reversal or a longer rest ends it until the next cut. Flowey's
// intro cuts the view 0 -> 478 and scrolls 477, 476, ... at once, and its first scroll frame is odd. A shake is not
// steady: it reverses within a frame or two, and only a shake that starts within 3 frames of a cut can show a steady
// first move (2% of laugh-shake frames in that case, simulated). Without a cut nothing is steady: the sans shaker's
// decaying shake (+-10, +-9, ... +-1, a random sign each frame) often runs 4 or more 1 px moves one way, and a rule
// counting such runs stood the snap down for its last frames (21% of shakes, simulated; seen in UT10's Sans scene).
//
// How it is reached without moving anything: the display-caps chain passes through CtrRenderer_chainCapsSoulshake
// (ctr_wrap_chain.h), which runs before uthud's own install above. On a fresh table it puts soulshakeBeginView in
// the beginView slot, so uthud saves it as original.beginView and its stub calls it. It runs the renderer's
// beginView, follows the view, and sets UthudSnap_state.on for the frame (the configured value, or 0), before the stub
// tail-calls UthudSnap_resnap. The configured value is whatever display-caps last wrote there.
#define SOULSHAKE_TEXT __attribute__((noinline, section(".text.soulshake_late")))
#define SOULSHAKE_CUT 64
#define SOULSHAKE_IDLE 3

typedef void (*SoulshakeBeginView)(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH,
                                   int32_t portX, int32_t portY, int32_t portW, int32_t portH, float viewAngle);
typedef struct {
    int32_t last, lastMove, idle, fresh;
} SoulshakeAxis;
typedef struct {
    SoulshakeBeginView real;
    SoulshakeAxis axis[2];
    int32_t viewW, viewH;
    uint32_t configured, written;
} SoulshakeState;
__attribute__((aligned(4), section(".bss.soulshake_late"))) SoulshakeState Soulshake_state;

SOULSHAKE_TEXT static bool soulshakeFollow(SoulshakeAxis* a, int32_t pos, bool reset) {
    int32_t move = pos - a->last;
    a->last = pos;
    if (reset || move > SOULSHAKE_CUT || -SOULSHAKE_CUT > move) {
        a->lastMove = a->idle = 0;
        a->fresh = 1;
        return false;
    }
    if (move == 0) {
        if (++a->idle > SOULSHAKE_IDLE) a->fresh = 0;
    } else {
        if (a->lastMove != 0 && (move ^ a->lastMove) < 0) a->fresh = 0; // a reversal
        a->lastMove = move;
        a->idle = 0;
    }
    return a->fresh && a->lastMove != 0;
}

// One beginView's follow in *s (the view's int place and size), and *on, the switch as it stands, made the switch for
// the view's draw: the configured value or 0. UthudSnap_viewPlace runs it on copies.
static inline __attribute__((always_inline)) void soulshakeStep(SoulshakeState* s, uint32_t* on, int32_t viewX,
                                                                int32_t viewY, int32_t viewW, int32_t viewH) {
    bool reset = viewW != s->viewW || viewH != s->viewH;
    s->viewW = viewW;
    s->viewH = viewH;
    // Both axes follow every frame (no short-circuit), so neither misses a move.
    bool steadyX = soulshakeFollow(&s->axis[0], viewX, reset);
    bool steadyY = soulshakeFollow(&s->axis[1], viewY, reset);
    if (*on != s->written) s->configured = *on;
    s->written = steadyX || steadyY ? 0 : s->configured;
    *on = s->written;
}

SOULSHAKE_TEXT static void soulshakeBeginView(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW,
                                              int32_t viewH, int32_t portX, int32_t portY, int32_t portW, int32_t portH,
                                              float viewAngle) {
    SoulshakeState* s = &Soulshake_state;
    s->real(renderer, viewX, viewY, viewW, viewH, portX, portY, portW, portH, viewAngle);
    soulshakeStep(s, &UthudSnap_state.on, viewX, viewY, viewW, viewH);
}

uint32_t CTR_DISPLAYCAPS_AFTER_SOULSHAKE(Renderer* renderer);
uint32_t CTR_DISPLAYCAPS_SOULSHAKE(Renderer* renderer);
SOULSHAKE_TEXT uint32_t CTR_DISPLAYCAPS_SOULSHAKE(Renderer* renderer) {
    uint32_t caps = CTR_DISPLAYCAPS_AFTER_SOULSHAKE(renderer);
    RendererVtable* vtable = renderer->vtable;
    // A fresh table holds the renderer's own beginView: neither uthud's stub nor this hook.
    if (vtable->beginView != uthudSnapBeginView && vtable->beginView != soulshakeBeginView) {
        Soulshake_state.real = vtable->beginView;
        vtable->beginView = soulshakeBeginView;
    }
    return caps;
}

// ===[ origparity: a scaled view's grid ]===
// A scaled view (neither the port's size nor half of it: a room pixel spans neither 1 nor 2 surface pixels, as in
// Sans's zoom in Snowdin and Mad Dummy's in Waterfall, 304x228 .. 160x120 on the 640x480 port) is not
// snapped to whole output pixels: a room pixel spans a fraction of one, so that snap moved the picture off the PC's
// samples (sanszoom: 12 of a zoom's 20 frames, up to 3,228 pixels). Native drawing samples it at the PC's even pixels
// (nativeOffset), and at 1.25x (a 256x192 view) every texel edge at a whole room pixel lands on a sample in one column
// (row) of five: the PC takes the texel right of (below) such an edge, Azahar's GPU the one before it (1,336 pixels).
// So the offset goes onto a grid of half surface pixels, a quarter pixel short of it: those samples sit a quarter pixel
// inside the PC's texel. The move is left or up by at most half a surface pixel (to 1/128 right or down), so each
// sample stays between the PC's two samples of its block, and moving again leaves it where it is.
//
// uthud's stub branches here in UthudSnap_resnap's place; appended, so no existing code moves. A view that isn't
// scaled goes on to UthudSnap_resnap unchanged. view_snap 0, and the frames soulshake stands it down for, leave every
// view alone, scaled or not. The checks before the grid are UthudSnap_resnap's.
#define ORIGPARITY_TEXT __attribute__((noinline, section(".text_origparity")))
void Origparity_resnap(Renderer* renderer);
ORIGPARITY_TEXT void Origparity_resnap(Renderer* renderer) {
    if (!UthudSnap_state.on) return;
    const float* p = renderer->gmlMatrices[MATRIX_PROJECTION].m;
    const float* v = renderer->gmlMatrices[MATRIX_VIEW].m;
    const int32_t* viewport = &UTHUD_FIELD(renderer, LAYOUT_VIEWPORT, int32_t); // x, y, w, h
    if (!uthudSnapScaled(p, v, viewport)) {
        UthudSnap_resnap(renderer);
        return;
    }
    if (0 >= uthudSnapShift(renderer, &UTHUD_FIELD(renderer, LAYOUT_BOUND_SURFACE, int32_t))) return;
    bool hostPass = UTHUD_FIELD(renderer, LAYOUT_HOST_PASS, bool);
    float d[2];
    if (!uthudSnapMove(p, v, viewport, hostPass, UthudSnap_state.on, 0, true, nullptr, nullptr, d)) return;
    Matrix4f* projection = &renderer->gmlMatrices[MATRIX_PROJECTION];
    projection->m[12] += d[0];
    projection->m[13] += d[1];
    UthudSnap_state.original.applyProjection(renderer, &renderer->gmlMatrices[MATRIX_VIEW], projection);
}

#ifdef CTRPORT_FLIGHT_PLAY
// ===[ viewplace: where a view's next draw shows the room (UNDERTALE Split play) ]===
// The hidden crossing (engine/src/play/play_change.c's reentryHidden, z_composestep.h) asks at Step which room rows
// view 0's picture will show: its camera as view_snap draws it. That is the beginView Runner_drawViews makes for view 0
// with the camera as it stands (no widescreen, no free camera: the view's int place and size, its port through
// scaleViewPort at the display scale the next Runner_beginFrame computes, the camera's matrices, which ctrBeginView
// applies on the application surface, game pass) through the calculation above: soulshake's switch for that call
// (followed on a copy of its state), the grid Origparity_resnap or UthudSnap_resnap takes, and whether uthudSnapAxis
// moves an axis (on a copy of the projection). The display scale is Runner_computeViewDisplayScale over the views as
// they stand at the frame size the last Runner_beginFrame took (renderGameW/H): main.c passes it the same appW/appH
// every frame and the console's ensureApplicationSurface keeps it, so a port written this Step counts as it will draw.
// Pure: nothing is written but place. False where that draw isn't known here: views off, view 0 disabled, no camera,
// drawn to a surface, widescreen or the free camera, no application surface, no frame begun yet, no renderer. place:
// room x, y, the camera's moved by the snap's move (exact on the stock grid: a whole room pixel).
// In the hinge-transit rule's late area (late_reserve.ld): only Split play builds have it.
bool UthudSnap_viewPlace(Runner* runner, float place[2]);
__attribute__((noinline, section(".text_hingetransit"))) bool UthudSnap_viewPlace(Runner* runner, float place[2]) {
    Renderer* renderer = runner->renderer;
    const RuntimeView* view = &runner->views[0];
    GMLCamera* camera = runner->viewsEnabled && view->enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    float zoom = runner->freeCamZoom;
    if (renderer == nullptr || camera == nullptr || view->surfaceId != -1 || runner->widescreenExtraWidth != 0 ||
        runner->widescreenExtraHeight != 0 || !(0.0f >= zoom || zoom == 1.0f) || runner->freeCamPanX != 0.0f ||
        runner->freeCamPanY != 0.0f || 0 > runner->applicationSurfaceId || runner->renderGameW == 0 ||
        runner->renderGameH == 0)
        return false;
    place[0] = camera->viewX, place[1] = camera->viewY;
    uint32_t on = UthudSnap_state.on;
    if (Soulshake_state.real != nullptr) {
        SoulshakeState s = Soulshake_state;
        soulshakeStep(&s, &on, (int32_t) camera->viewX, (int32_t) camera->viewY, camera->viewWidth, camera->viewHeight);
    }
    if (!on) return true;
    float scaleX, scaleY;
    Runner_computeViewDisplayScale(runner, (int32_t) runner->renderGameW, (int32_t) runner->renderGameH, &scaleX, &scaleY);
    const int32_t port[4] = {
        scaleViewPort(view->portX, scaleX), scaleViewPort(view->portY, scaleY),
        scaleViewPort(view->portWidth, scaleX), scaleViewPort(view->portHeight, scaleY),
    };
    const float* p = camera->projectionMatrix.m;
    const float* v = camera->viewMatrix.m;
    bool scaled = uthudSnapScaled(p, v, port);
    int32_t shift = uthudSnapShift(renderer, &runner->applicationSurfaceId);
    if (0 >= shift) return true;
    float m[2], d[2];
    int axes;
    if (!uthudSnapMove(p, v, port, false, on, shift, scaled, &axes, m, d)) return true;
    Matrix4f moved = camera->projectionMatrix;
    for (int axis = 0; axes > axis; axis++) {
        // UthudSnap_resnap's move, on the copy: a whole-room step shows the view whose translation is w + n. A scaled
        // view's room pixel is no stock grid's, so there it is Origparity_resnap's addition of d.
        float n = uthudSnapAxis(moved.m, v, axis, d[axis], (float) port[2 + axis] * 0.5f);
        if (n != 0.0f) {
            place[axis] -= n * v[5 * axis];
            continue;
        }
        if (moved.m[12 + axis] == p[12 + axis]) continue; // already on the grid
        // The addition: m runs along pos (y down: a game pass), the rate along the room's axis.
        float rate = uthudSnapRate(p, v, port, axis);
        place[axis] -= m[axis] / (axis == 1 ? -rate : rate);
    }
    return true;
}
#endif

#endif // ENABLE_WAD17
