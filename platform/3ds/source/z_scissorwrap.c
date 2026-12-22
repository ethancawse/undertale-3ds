// scissorwrap: an empty scissor lets no pixel through, wherever it stands.
//
//
// citro3d's C3D_SetScissor takes the right and bottom edges exclusive and writes left, top, right - 1 and bottom - 1,
// unchecked, into the 10-bit start and end fields of GPUREG_SCISSORTEST_POS1/POS2 (citro3d 1.7.1 base.c: the low halves
// left & 0xFFFF and (right - 1) & 0xFFFF, the high halves top << 16 and (bottom - 1) << 16). An empty interval can
// therefore read as a whole axis: one of no width on column 0 (right 0) ends at 1023, and one at 1024 (left = right =
// 1024) starts at 0 and ends at 1023; rows likewise (top/bottom, PICA rows, which applyEyeViewport counts from the
// target's far end). applyEyeViewport sends such intervals: it clamps a cut wholly off the target's left or below its
// last row to start 0, end 0. A game's viewport or a recorded surface's replay can put a cut there.
//
// C3D_SetScissor is link-wrapped (CMakeLists.txt), so every existing function keeps its code; only call targets
// change. A normal-mode scissor with nothing in it (right <= left or bottom <= top: both ends are exclusive) is sent as
// left 1, top 1, right 1, bottom 1: start 1, end 0 in both fields, an interval no pixel is in. Empty scissors that
// already admitted nothing (start x0, end x0 - 1) are sent in that same form, so their words change and their pixels
// (none) do not. In a non-empty scissor, exclusive ends through 1024 have the same register words as before. Beyond
// that point, intersect with the bound framebuffer before citro3d packs the ends. No caller sends GPU_SCISSOR_INVERT.
// Host fixture: tools/analysis/test_scissorwrap.py.
#include <stdbool.h>
#include <stdint.h>
#include <citro3d.h>

#define SCISSORWRAP_CODE __attribute__((noinline, section(".text_scissorwrap")))

void __real_C3D_SetScissor(GPU_SCISSORMODE mode, u32 left, u32 top, u32 right, u32 bottom);
void CtrStockScissor_submit(GPU_SCISSORMODE mode, u32 left, u32 top, u32 right, u32 bottom);

#ifdef CTRPORT_SCISSOR_CENSUS
// TEST ONLY (build.sh scissorcensus; never a release): how often the repair runs, and where. "[scissorwrap] census on"
// at the first scissor sent, so a log without repair lines is known to come from a census build; then each repair is
// named at the 1st, 2nd, 4th, 8th, ... (its count, the rectangle asked for and the caller), and the calls sent so
// far at each power of two from 1,024 on, for the cost (one compare and branch more per call).
void logInfo(const char* format, ...);

static uint32_t censusCalls, censusRepairs;

SCISSORWRAP_CODE static void scissorCensus(bool repair, GPU_SCISSORMODE mode, u32 left, u32 top, u32 right, u32 bottom,
                                           const void* caller) {
    censusCalls++;
    if (censusCalls == 1) logInfo("[scissorwrap] census on\n");
    if (censusCalls >= 1024 && (censusCalls & (censusCalls - 1)) == 0)
        logInfo("[scissorwrap] calls %lu repairs %lu\n", (unsigned long) censusCalls, (unsigned long) censusRepairs);
    if (!repair) return;
    censusRepairs++;
    if ((censusRepairs & (censusRepairs - 1)) == 0)
        logInfo("[scissorwrap] empty scissor repaired %lu: mode %d left %lu top %lu right %lu bottom %lu caller %p (calls %lu)\n",
                (unsigned long) censusRepairs, (int) mode, (unsigned long) left, (unsigned long) top, (unsigned long) right,
                (unsigned long) bottom, caller, (unsigned long) censusCalls);
}
#endif

// True when a normal-mode scissor has no pixel in it.
#define SCISSORWRAP_EMPTY(mode, left, top, right, bottom) \
    ((mode) == GPU_SCISSOR_NORMAL && ((right) <= (left) || (bottom) <= (top)))

SCISSORWRAP_CODE void __wrap_C3D_SetScissor(GPU_SCISSORMODE mode, u32 left, u32 top, u32 right, u32 bottom) {
#ifdef CTRPORT_SCISSOR_CENSUS
    scissorCensus(SCISSORWRAP_EMPTY(mode, left, top, right, bottom), mode, left, top, right, bottom,
                  __builtin_return_address(0));
#endif
    if (SCISSORWRAP_EMPTY(mode, left, top, right, bottom)) left = top = right = bottom = 1;
    CtrStockScissor_submit(mode, left, top, right, bottom);
}

// This replaces the existing wrapper's final call. Keep the viewport body
// and the wrapper's slot intact. Only an unencodable end needs the getter,
// which also marks citro3d's current framebuffer state dirty.
__attribute__((noinline, noipa, section(".text_stockscissor")))
void CtrStockScissor_submit(GPU_SCISSORMODE mode, u32 left, u32 top, u32 right, u32 bottom) {
    const u32 picaEnd = 1024;
    if (mode == GPU_SCISSOR_NORMAL && (right > picaEnd || bottom > picaEnd)) {
        const C3D_FrameBuf* target = C3D_GetFrameBuf();
        u32 width = target != NULL && target->width < picaEnd ? target->width : picaEnd;
        u32 height = target != NULL && target->height < picaEnd ? target->height : picaEnd;
        if (right > width) right = width;
        if (bottom > height) bottom = height;
        if (SCISSORWRAP_EMPTY(mode, left, top, right, bottom)) left = top = right = bottom = 1;
    }
    __real_C3D_SetScissor(mode, left, top, right, bottom);
}
