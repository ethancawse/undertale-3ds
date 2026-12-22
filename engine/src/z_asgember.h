// asgember (UNDERTALE, the Split display's battle group 100 embers): the settled look's release form, with no keys.
// The look: a continuous stream through both screens, a straight-line fade whose visible end sits about 42 % up
// the Top on every hinge, every ember drawn at 75 %, no Top glow, at PC's size. The stream is also
// thinner than a plain continuous one, with every ember at PC's size and on PC's Create,
// Step and random numbers: an ember born off the room's columns is retired at birth, a new ember's upward gravity is at
// least 0.045, and the fade never lets an ember stay brighter than its age (0.0065 less a Step from 0.90). Original
// keeps PC's embers exactly. These helpers need nothing but <stdbool.h> and <stdint.h>, so the host test compiles them
// alone (tools/analysis/test_asgember.py).
//
// Units: room units (UNDERTALE's battle room is 640 x 480: 2 per PC row and column). PC's ember object is made 10 below
// the room's height with alpha 0.90; its Step takes 0.01 and destroys it below 0.01, and it never calls random. Its x
// moves by hspeed (gravity points straight up or down) plus sin(siner / gg) * rr a Step.
#ifndef Z_ASGEMBER_H
#define Z_ASGEMBER_H

#include <stdbool.h>
#include <stdint.h>

// Each ember is drawn at 75 % of its alpha, scaled in float before the renderer rounds alpha * 255 to a byte (the lab's
// AsgFade_drawnAlpha(a, 75): 75 / 100.0f is 0.75f exactly). Only the draw: image_alpha, the Step and the lifetime are
// the fade's.
#define ASG_EMBER_ALPHA 0.75f
// How far the wobble can carry an ember's x either way over any run of Steps: |sum of sin(k / gg)| is at most
// 1 / sin(1 / (2 gg)), with |rr| <= 0.25 and gg < 6 (PC's Create: rr = random(0.5) - 0.25, gg = 2 + random(4)).
#define ASG_EMBER_WOBBLE 3.01f
// The largest image_xscale an ember reaches: its size starts under 1.2 and moves 0.03 a Step toward a goal under 1.6,
// stopping within 0.1 of it.
#define ASG_EMBER_SCALE 1.73f

// D1's on state for a Draw or a Step: the selector's (asgRoll.enabled). The lab and -pt forms (no CTRPORT_M0B_T1) also
// read compose_asgember (CtrAsgEmber_lab, source/z_asgembertc.c): 0 sends every Split G100 ember the stock way (no
// fade, no column, no 75 %), the runtime switch for D1-only rows of one binary. The release form
// reads no key and keeps asgRoll.enabled alone.
#ifdef CTRPORT_M0B_T1
#define ASG_EMBER_ON() (asgRoll.enabled)
#else
extern uint8_t CtrAsgEmber_lab;
#define ASG_EMBER_ON() (asgRoll.enabled && CtrAsgEmber_lab)
#endif

// The fade's zero row, as a room y: Top panel row z(H) = 109 - 2 (H - 25) / 25 shows PC row z - (240 + H) (the
// column's Top: panel row r shows PC row r - 240 - H). At H 25 it is the lab's compose_asgfade 1091 exactly; on every
// hinge 0-160 the ember drawn at 0.05 (at 75 %) is at Top row 138.7, about 42 % up the Top.
static inline float AsgEmber_fadeTop(float h, int32_t hinge) {
    float z = 109.0f - 2.0f * (float) (hinge - 25) / 25.0f;
    return (z - (float) (240 + hinge)) * h / 240.0f;
}

// The fade's value at room y in a room h high: 0.90 f, f the share of the rise from y to the zero row still ahead (1 at
// the spawn, h + 10).
static inline float AsgEmber_fadeValue(float y, float h, int32_t hinge) {
    float top = AsgEmber_fadeTop(h, hinge), f = (y - top) / (h + 10.0f - top);
    f = f > 1.0f ? 1.0f : f < 0.0f ? 0.0f : f;
    return 0.90f * f;
}

// The alpha written before the ember's Step for a value v: 0.01 + v. The ember's own Step takes its 0.01, so it is
// drawn at v (then at 75 %). Where v would draw as alpha byte 0 the write is 0.01, so its own Step destroys it (the
// native destroy, in the native Step order).
static inline float AsgEmber_alphaWrite(float v) {
    return v < 0.5f / 255.0f ? 0.01f : 0.01f + v;
}

// Look A's write: the row's value alone.
static inline float AsgEmber_fadeWrite(float y, float h, int32_t hinge) {
    return AsgEmber_alphaWrite(AsgEmber_fadeValue(y, h, hinge));
}

// m11's write: the row's value or the ember's age, whichever is lower. The age is 0.90 for an ember born since the last
// write, else ASG_EMBER_AGE_STEP under the alpha its own Step left (the value it is drawn at).
#define ASG_EMBER_AGE_STEP 0.0065f
static inline float AsgEmber_agedWrite(float y, float h, int32_t hinge, bool born, float alpha) {
    float v = AsgEmber_fadeValue(y, h, hinge), age = born ? 0.90f : alpha - ASG_EMBER_AGE_STEP;
    return AsgEmber_alphaWrite(age < v ? age : v);
}

// Whether an ember at room x, moving hspeed a Step, its ink at most `reach` either side of x, can never again put ink
// on columns [0, w): both pieces of the column show PC columns 0-319 only. Such an ember is written 0.01 too.
static inline bool AsgEmber_goneSideways(float x, float hspeed, float reach, float w) {
    return (x + reach + ASG_EMBER_WOBBLE < 0.0f && hspeed <= 0.0f) || (x - reach - ASG_EMBER_WOBBLE >= w && hspeed >= 0.0f);
}

// m11's birth: an ember born at room x outside the room's columns [0, w] is written 0.01 (its own first Step destroys
// it); one that is kept and whose gravity points down (270, as PC makes them, a negative gravity rising) has that gravity
// at most ASG_EMBER_GRAVITY_MAX, so it rises at least that fast.
#define ASG_EMBER_GRAVITY_MAX (-0.045f)
static inline bool AsgEmber_bornOff(float x, float w) {
    return x < 0.0f || x > w;
}

#endif
