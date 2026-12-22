// greenswipe (green SOUL on the Trackpad, Split and Original): the shield faces the
// direction of the latest quick pen stroke. Pure logic, no libctru, engine or game reads: z_battletouch.c reads the pen,
// the buttons' arrows and the game's shield facing each frame, and this decides which arrows the game sees. A host test
// compiles this file as it is.
//
// The rule:
// 1. The SOUL stays in the centre, as on PC: nothing here moves it (the game's green SOUL never moves on its own arrows,
//    and z_battletouch.c points the core's follow at the SOUL itself, so the core holds no arrow).
// 2. The shield faces the latest quick stroke's direction: four sectors split on the diagonals. Next to the facing,
//    the facing's sector is wider by a margin on each side (TouchGreenTune.slope), so a stroke near 45 degrees doesn't
//    flicker between two sectors.
// 3. A stroke is measured from an anchor that trails the pen while it keeps going the facing's way, so it sits where
//    the pen last turned around, and a reversal turns the shield after reach px.
// 4. A turn needs reach px within window frames: the anchor is never older than window frames, so a resting or slowly
//    drifting pen never turns the shield. A sample that jumps more than TOUCH_GREEN_STILL px waits a frame unless the
//    pen was already moving its way (TOUCH_GREEN_MOVING px or more on the sample before, in the jump's sector): the
//    resistive panel's last sample as the pen lifts can jump. If the pen lifts before that frame, the waiting sample
//    never counts: a held pen's last jump and a flick from rest give the same samples, so only a
//    flick already under way turns the shield on its last sample, whatever vblanks the frame took.
// 5. The pen works anywhere on the touch screen. A lift keeps the facing (the game keeps it while no arrow is held);
//    a new pen-down is a new anchor, nothing more. The D-pad still works and the last input wins: a button arrow's
//    press drops the stroke in progress and the game follows the button; a stroke's turn after it hides the buttons'
//    held arrows from the game until they are let go. Every button edge the game would get without green still
//    reaches it, a press and release between two takes included, either way round; only held
//    arrows a stroke overrides are hidden.
// 6. A green turn starts at the game's own facing. A pen already down when the SOUL turns green starts a new stroke
//    where it is (one pen-down for the whole fight), so a held pen never turns the shield by itself
//    (when green turns red under the pen, z_battletouch.c hands it to the red SOUL's follow, re-anchored on the SOUL).
// The turn itself is one arrow held for one frame: the game reads its arrows every Begin Step (the timer object's
// keyboard_check) and the shield's Draw turns to the last of right, left, up, down held, and keeps its facing while
// none is.
#ifndef CTR_TOUCH_GREEN_H
#define CTR_TOUCH_GREEN_H

#include <stdbool.h>
#include <stdint.h>

#include "ctr_touch_core.h"

#define TOUCH_GREEN_RING 16 // used samples kept: window frames back, and this one (window <= 15)
#define TOUCH_GREEN_SWALLOW 2 // bottom px: a move this long that the margin keeps on the facing is logged
#define TOUCH_GREEN_STILL 8 // bottom px, either axis: a jump past this waits a frame (unless the pen was moving its way)
#define TOUCH_GREEN_MOVING 3 // bottom px, either axis: the sample before's move that makes a jump part of a stroke

typedef struct {
    uint8_t reach;  // R: bottom-screen px from the anchor that turn the shield
    uint8_t window; // the stroke's time limit, frames (1..TOUCH_GREEN_RING - 1): the anchor's oldest age
    float slope;    // tan(45 degrees + the margin): the facing's sector edge next to it, as |minor| > |major| * slope
} TouchGreenTune;

typedef struct {
    bool active;     // a green defence under the Trackpad this frame
    bool pen;        // the pen is down this frame
    int16_t x, y;    // its newest sample, bottom-screen px (while down)
    uint32_t facing; // the game's shield facing as its arrow (TOUCH_KEY_*), 0 when unknown
    bool paused;     // the game takes no input this frame (a menu, the gallery's panel): green goes on, nothing
                     // turns, and a stroke under way starts over once the game is back
} TouchGreenIn;

typedef struct {
    int16_t rx[3], ry[3];                                 // the stroke's last raw samples, [0] the newest
    int16_t ux[TOUCH_GREEN_RING], uy[TOUCH_GREEN_RING];   // the samples used, one a frame
    int16_t ax, ay;                                       // the anchor
    uint8_t rn, un, head, age;                            // raw and used counts, the newest used slot, anchor age
    bool active, pen;                                     // last frame's
    uint32_t facing;                                      // the facing the stroke is judged against (the game's)
    uint32_t mask;                                        // the buttons' arrows hidden from the game (a newer stroke)
    uint32_t out;                                         // the arrows the game saw held last frame
    // The look's vector (the ghost on the circle; the green SOUL stays at the angle of the last valid pen
    // stroke): the vector from its anchor of the last sample the shield accepted, one
    // that reached reach px and turned the shield or kept it in its own plain sector (a move the margin swallowed
    // doesn't count). Sub-reach jitter and button taps never move it. 0, 0 (the look shows the shield's facing) from
    // a pen-down, and when the facing changes by anything but the pen (the buttons, the game).
    int16_t gx, gy;
    // A move the margin kept on the facing this frame (at least TOUCH_GREEN_SWALLOW px, whose plain sector is another):
    // that sector, else 0. For the log only (it shows whether the margin ate a swipe).
    uint32_t swallow;
} TouchGreen;

static inline TOUCH_INLINE bool TouchGreen_far(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t d) {
    int32_t dx = x0 - x1, dy = y0 - y1;
    return dx > d || -d > dx || dy > d || -d > dy;
}

// The stroke's sector as an arrow (0 for no movement). facing widens its own sector by the margin.
static inline TOUCH_INLINE uint32_t TouchGreen_sector(int32_t dx, int32_t dy, uint32_t facing, float slope) {
    int32_t ax = 0 > dx ? -dx : dx, ay = 0 > dy ? -dy : dy;
    if (ax == 0 && ay == 0) return 0;
    bool across;
    if ((facing == TOUCH_KEY_LEFT && 0 > dx) || (facing == TOUCH_KEY_RIGHT && dx > 0))
        across = !((float) ay > (float) ax * slope);
    else if ((facing == TOUCH_KEY_UP && 0 > dy) || (facing == TOUCH_KEY_DOWN && dy > 0))
        across = (float) ax > (float) ay * slope;
    else
        across = ax > ay;
    return across ? (0 > dx ? TOUCH_KEY_LEFT : TOUCH_KEY_RIGHT) : (0 > dy ? TOUCH_KEY_UP : TOUCH_KEY_DOWN);
}

// Sample i's move from sample i + 1 toward the arrow along (TOUCH_KEY_LEFT, RIGHT, UP or DOWN), in px.
static inline TOUCH_INLINE int32_t TouchGreen_rise(const int16_t* x, const int16_t* y, int32_t i, uint32_t along) {
    int32_t dx = x[i] - x[i + 1], dy = y[i] - y[i + 1];
    return along == TOUCH_KEY_LEFT ? -dx : along == TOUCH_KEY_RIGHT ? dx : along == TOUCH_KEY_UP ? -dy : dy;
}

// Rule 4's wait, on the pen's last raw samples ([0] the newest; n since the pen-down, at most 3): the newest jumped more
// than TOUCH_GREEN_STILL px from the one before, and that one did not already move TOUCH_GREEN_MOVING px or more its
// way. Its way: with along 0, the jump's own plain sector (the shield's turn, any direction); else along's arrow (the
// blue SOUL's flick, z_battletouch.c's bjSettle: the sample before already rose against gravity, so steering across
// never admits a lift's jump). The caller uses the one before this frame; a lift before the next drops it.
static inline TOUCH_INLINE bool TouchGreen_waits(const int16_t* x, const int16_t* y, uint32_t n, uint32_t along) {
    bool moving;
    if (along == 0)
        moving = n == 3 && TouchGreen_far(x[1], y[1], x[2], y[2], TOUCH_GREEN_MOVING - 1)
                 && TouchGreen_sector(x[1] - x[2], y[1] - y[2], 0, 0.0f)
                        == TouchGreen_sector(x[0] - x[1], y[0] - y[1], 0, 0.0f);
    else
        moving = n == 3 && TouchGreen_rise(x, y, 1, along) >= TOUCH_GREEN_MOVING;
    return n >= 2 && TouchGreen_far(x[0], y[0], x[1], y[1], TOUCH_GREEN_STILL) && !moving;
}

// A new stroke from (x, y). The look stays (a button's press restarts the stroke but accepts no pen stroke).
static inline TOUCH_INLINE void TouchGreen_start(TouchGreen* g, int16_t x, int16_t y) {
    g->rx[0] = x, g->ry[0] = y;
    g->rn = 1;
    g->head = 0;
    g->ux[0] = x, g->uy[0] = y;
    g->un = 1;
    g->ax = x, g->ay = y;
    g->age = 0;
}

// One used sample of a stroke: the anchor's age and window, then the sector test. Returns the arrow it turns to, or 0.
static inline TOUCH_INLINE uint32_t TouchGreen_judge(TouchGreen* g, const TouchGreenTune* t, int16_t x, int16_t y,
                                                     uint32_t keys) {
    uint32_t turn = 0;
    g->head = (uint8_t) ((g->head + 1) % TOUCH_GREEN_RING);
    g->ux[g->head] = x, g->uy[g->head] = y;
    if (255 > g->un) g->un++;
    if (255 > g->age) g->age++;
    if (g->age > t->window) {
        // Too slow: the anchor is the sample window frames back.
        uint8_t back = (uint8_t) ((g->head + TOUCH_GREEN_RING - t->window) % TOUCH_GREEN_RING);
        g->ax = g->ux[back], g->ay = g->uy[back];
        g->age = t->window;
    }
    int32_t dx = x - g->ax, dy = y - g->ay;
    bool counts = dx * dx + dy * dy >= (int32_t) t->reach * t->reach;
    uint32_t sector = TouchGreen_sector(dx, dy, g->facing, t->slope);
    uint32_t plain = TouchGreen_sector(dx, dy, 0, t->slope);
    // A stroke that counts and that the shield accepts (a turn, or a block in its own plain sector): the look follows.
    if (sector != 0 && counts && (sector != g->facing || plain == sector)) g->gx = (int16_t) dx, g->gy = (int16_t) dy;
    if (sector != 0 && sector == g->facing) {
        if (plain != sector && dx * dx + dy * dy >= TOUCH_GREEN_SWALLOW * TOUCH_GREEN_SWALLOW) g->swallow = plain;
        g->ax = x, g->ay = y, g->age = 0; // still going the facing's way: the anchor trails the pen
    } else if (sector != 0 && counts) {
        turn = sector;
        g->facing = sector;
        g->ax = x, g->ay = y, g->age = 0;
        g->mask = keys & ~sector; // the stroke is newer than every arrow the buttons hold
    }
    return turn;
}

// One frame. e: the merged keys the game gets this frame (the buttons' and the stylus's); its arrows are rewritten
// while green is active and on the frame it ends. Returns the arrow a stroke turned to this frame, or 0.
static inline TOUCH_INLINE uint32_t TouchGreen_step(TouchGreen* g, const TouchGreenTune* t, const TouchGreenIn* in,
                                                    TouchEdges* e) {
    const uint32_t arrows = TOUCH_KEY_ARROWS;
    uint32_t keys = e->held & arrows, pressed = e->pressed & arrows, turn = 0, held;
    g->swallow = 0;
    if (!in->active) {
        bool was = g->active;
        g->active = false;
        g->mask = g->facing = 0;
        g->pen = in->pen;
        if (!was) {
            g->out = keys;
            return 0;
        }
        held = keys; // the turn's end: the arrows as the keys hold them, edges against what the game saw
    } else {
        if (!g->active) {
            g->active = true;
            g->mask = 0;
            g->pen = false; // a pen held into the turn: a new stroke from where it is (below)
        }
        if (in->facing != 0) {
            if (g->facing != 0 && in->facing != g->facing) g->gx = g->gy = 0; // not the pen's turn: the look resets
            g->facing = in->facing;
        }
        if (!in->paused) g->mask &= keys;
        if (pressed != 0 && !in->paused) {
            // The buttons are the latest input: the game follows them, and the stroke so far is dropped.
            g->mask = 0;
            if (in->pen && g->pen) TouchGreen_start(g, in->x, in->y);
        }
        if (in->pen && !in->paused) {
            if (!g->pen) {
                TouchGreen_start(g, in->x, in->y);
                g->gx = g->gy = 0; // a pen-down: the look shows the facing until a stroke counts
            } else {
                g->rx[2] = g->rx[1], g->ry[2] = g->ry[1];
                g->rx[1] = g->rx[0], g->ry[1] = g->ry[0];
                g->rx[0] = in->x, g->ry[0] = in->y;
                if (3 > g->rn) g->rn++;
                // A jump waits a frame unless the sample before already moved its way (rule 4); a lift drops it.
                bool wait = TouchGreen_waits(g->rx, g->ry, g->rn, 0);
                turn = TouchGreen_judge(g, t, wait ? g->rx[1] : g->rx[0], wait ? g->ry[1] : g->ry[0], keys);
            }
        }
        g->pen = in->pen && !in->paused;
        held = (keys & ~g->mask) | turn;
    }
    // Held levels as decided. The buttons' own edges pass through, a press and release between two takes included:
    // a press the game doesn't already see held and no newer stroke hides, a release of an arrow the game saw held
    // (or saw pressed with it) and doesn't see held now, and both for an arrow released and pressed again inside the
    // take while the game sees it held throughout.
    uint32_t again = pressed & e->released & g->out & held;
    uint32_t pass = (pressed & ~g->mask & ~(g->out & held)) | again;
    uint32_t gone = (e->released & arrows & (g->out | pressed) & ~held) | again;
    e->held = (e->held & ~arrows) | held;
    e->pressed = (e->pressed & ~arrows) | pass | (held & ~g->out);
    e->released = (e->released & ~arrows) | gone | (g->out & ~held);
    g->out = held;
    return turn;
}

#endif
