// Where a text line drawn in 2x pixels starts on the even pixel grid, by the Draw that owns it.
// Pure: z_battlesplit.c's CtrTextpc_lineDelta (.text_textpc) and tools/drawcheck/test_textpc.c include it. Always
// inlined, so no copy lands in z_battlesplit.o's other late text.
//
// s is the line's first glyph edge in surface pixels (gridMap's kx * x + ox), within the grid's +-16384 domain.
// textLegacyEvenExcess is gridExcess (ctr_renderer.c), written out here so new code inlines no existing static: the
// first pixel whose centre s covers taken as ceil(s - 0.5) through a 16384 bias in binary32, then the even one at or
// before it. The PC fills a textured edge at s from floor(s + 0.5). The two differ at s = k + 0.5 exactly (the
// centred credit names: 57.5 starts at 56 here, at 58 on the PC), and also next to it, where the biased binary32 sum
// rounds: 57.500003814697266 (nextafterf(57.5f, +inf)) gives 16327.0 in 16384.5f - s, so 57 then 56, where the PC's
// floor gives 58. textPcEvenExcess adds 0.5 in double and floors by truncation and a step down for negatives: for
// |s| < 2^24 (the grid's +-16384 and far past it) the sum is exact and fits int32_t, so the floor is exact. No libm call.
#include <stdbool.h>
#include <stdint.h>

static inline __attribute__((always_inline)) float textLegacyEvenExcess(float s) {
    int32_t first = 16384 - (int32_t) (16384.5f - s);
    return s - (float) (first & ~1);
}

static inline __attribute__((always_inline)) float textPcEvenExcess(float s) {
    double d = (double) s + 0.5;
    int32_t first = (int32_t) d; // toward zero
    if ((double) first > d) first--;
    return s - (float) (first & ~1); // two's complement: & ~1 is the even integer at or below, negatives too
}

// Whether the Draw drawing this line is Original's: no composed Split Draw is under way (composedDraw: the composer's
// table, with its own text entries, is in front of the renderer's at this line) and no Split shop is armed this frame
// (shopArmed: CtrShopsplit_armedNow, the state word's owner's answer for its recipe). Read at each line from the state
// of that moment, so text the Split Draw draws into a surface is Split too, and an Original frame, the Original twin
// route, a prepared-but-declined or fallen-back composer Draw (its table taken back) and every frame after a Split one
// are Original with no state kept here.
static inline __attribute__((always_inline)) bool textPcOriginalDraw(bool composedDraw, bool shopArmed) {
    return !composedDraw && !shopArmed;
}

static inline __attribute__((always_inline)) float textLineExcess(float s, bool original) {
    return original ? textPcEvenExcess(s) : textLegacyEvenExcess(s);
}
