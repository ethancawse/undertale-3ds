// G255 Hyper Goner in Split: two hooks on what a draw call hands the renderer.
// Speed up the black box's vertical growth before Hyper
// Goner by 2.5x so that it is off both screens before the black and leaves no box
// edge in the fade back; and the white rays go on through the bottom screen (the diamond bullets do not). Picture
// only: the game's code runs as generated (its variables, its random() calls, its state are the PC game's); only the
// arguments a call hands the renderer's entry change, after the game has computed them, and one draw is added.
//
// Pure math, shared by the adapter (ctr_m0b_hgargs.inc: which instance drew, its variables, the frame's view and
// hinge) and the host test (tools/compose/hgargs_host.c, tools/compose/test_g255_hg_args.py).
//
// The box: obj_hg_wholescreen's fill (ossafe_fill_rectangle(xx, yy, xx2, yy2): draw_rectangle) and its four outline
// rectangles (draw_rectangle(xx + i, yy + i, xx2 + i, yy2 + i, 1), i = 0..3). Create sets yy and yy2 to the battle
// box's top and bottom (idealborder); each Draw moves yy up and yy2 down 10 room units until they pass -100 and 800.
// The growth is drawn k times as fast: an edge the game has at v is drawn at v0 + k (v - v0), v0 its Create value,
// read right after the instance's Create event (ctr_m0b_hgargs.inc, CtrM0b_hgCreated: the runner's create, not a
// draw, so it is the Create value whatever the draw path did with the frames before) and held for its life.
// The outline keeps its one-unit steps and the corner offset the outline builtin adds. The black fill is called
// before the game's four growth stores; use those same Draw's post-growth corners for its picture. The white fade
// fill keeps its original corners and ordering. No instance variables or outline coordinates change.
//
// The rays: obj_hg_body's draw_line_width_color(centre x, centre y, edge x, edge y, 2, white, grey), five to each
// room edge a frame, the edge end random along it. The call is drawn as the game made it; for a ray whose edge end is
// on the view's bottom edge (a downward ray) one more segment is drawn on the same line, from `width` room units under
// the view's bottom edge (inside the hinge's hidden rows) to `far`, the bottom panel's last row in Hyper Goner's
// space (the one-panel place puts PC row 240 + the hinge's rows at the bottom panel's row 0, so `far` is PC row 480
// + the hinge's rows), in the ray's edge colour at both ends. Nothing of it reaches the view, so the top panel and its
// margins show what they showed; the side rays (their continuation leaves the view's columns) and the top rays are not
// continued.
#ifndef CTR_M0B_HGARGS_H
#define CTR_M0B_HGARGS_H

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// The adapter puts these in its own section; a host test takes them as they are.
#ifndef M0B_HG_RULE
#define M0B_HG_RULE static inline
#endif

// k, the box's vertical growth factor in Split (2.5). The one number: a change is this line. The lab key
// compose_m0b_hgk = 100 k overrides it for a run (100: the game's own growth, the hook stays out); a value outside
// M0B_HG_K100_MIN..M0B_HG_K100_MAX, or not a whole decimal number, is refused (m0bHgParseK100).
#define M0B_HG_BOX_K 2.5f
#define M0B_HG_K100_MIN 100
#define M0B_HG_K100_MAX 1000

// The box's Create values: the instance they are of (inst and id together: a lab Runner_reset starts the ids again
// and may reuse the memory), none while inst is null.
typedef struct {
    const void* inst;
    int32_t id;
    float yy0, yy20;
} M0bHgBox;

// One call of the box's: yy and yy2 the instance's variables now, *y1 and *y2 the call's upper and lower y (yy and yy2
// plus what the call adds to them), moved in place from the Create values s holds.
M0B_HG_RULE void m0bHgBoxArgs(const M0bHgBox* s, float yy, float yy2, float k, float* y1, float* y2) {
    const float m = k - 1.0f;
    *y1 += m * (yy - s->yy0);
    *y2 += m * (yy2 - s->yy20);
}

// The value of a `compose_m0b_hgk` line: `value` the text after '=' up to the end of the line. True and *k100 set:
// one whole decimal token (spaces around it, a line end after it) in M0B_HG_K100_MIN..M0B_HG_K100_MAX. False: anything
// else (empty, a sign out of range, digits with more after them, an overflow); *k100 is left as it was.
M0B_HG_RULE bool m0bHgParseK100(const char* value, uint16_t* k100) {
    while (*value == ' ' || *value == '\t') value++;
    if (*value < '0' || *value > '9') return false;
    errno = 0;
    char* end = nullptr;
    const long v = strtol(value, &end, 10);
    if (errno != 0 || end == value) return false;
    while (*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n') end++;
    if (*end != '\0' || M0B_HG_K100_MIN > v || v > M0B_HG_K100_MAX) return false;
    *k100 = (uint16_t) v;
    return true;
}

// A settings line `line` is the key `compose_m0b_hgk` (spaces around it, then '='): its value's text, else null.
M0B_HG_RULE const char* m0bHgKeyValue(const char* line) {
    static const char key[] = "compose_m0b_hgk";
    while (*line == ' ' || *line == '\t') line++;
    if (strncmp(line, key, sizeof key - 1) != 0) return nullptr;
    line += sizeof key - 1;
    while (*line == ' ' || *line == '\t') line++;
    return *line == '=' ? line + 1 : nullptr;
}

// One ray, (x1, y1) its centre end and (x2, y2) its edge end: the segment that continues it, out[0..3] = (x, y) where
// it starts and ends; false: none (not a downward ray to the view's bottom edge, or nothing left before `far`).
M0B_HG_RULE bool m0bHgRayTail(float x1, float y1, float x2, float y2, float width, float viewBottom, float far, float out[4]) {
    if (!(y2 >= viewBottom) || !(y2 > y1)) return false;
    const float y0 = viewBottom + width;
    if (!(far > y0)) return false;
    const float s = (x2 - x1) / (y2 - y1);
    out[0] = x1 + (y0 - y1) * s;
    out[1] = y0;
    out[2] = x1 + (far - y1) * s;
    out[3] = far;
    return true;
}

// The rays as drawn (ctr_m0b_hgargs.inc's m0bHgFloorLine and m0bHgFloorOnly): the same segment,
// gated on the room's floor instead of the view's bottom edge. Hyper Goner's view shakes 2 units down on two Draws every
// 30, and its rays still end on the room's floor: gated on the view's edge, those Draws'
// bottom panels had no rays. `roomFloor` is the room's bottom edge as the call hands it to the renderer; `viewBottom`
// and `far` are the frame's view's, so the segment still starts under and ends at the shaken view's rows.
// (m0bHgRayTail above stays the composer's own m0bHgLine's gate; m0bHgFloorOnly adds a segment only where it declines.)
M0B_HG_RULE bool m0bHgFloorTail(float x1, float y1, float x2, float y2, float width, float roomFloor, float viewBottom, float far,
                                float out[4]) {
    if (!(y2 >= roomFloor) || !(y2 > y1)) return false;
    const float y0 = viewBottom + width;
    if (!(far > y0)) return false;
    const float s = (x2 - x1) / (y2 - y1);
    out[0] = x1 + (y0 - y1) * s;
    out[1] = y0;
    out[2] = x1 + (far - y1) * s;
    out[3] = far;
    return true;
}

// The cover, which keeps the heart from showing for about a frame on the white screen, uncovered by the white effect
// (fixed in Split only: PC shows it too). At Hyper Goner's end Asriel's body's Draw sets the box to its fading white,
// the SOUL's alpha to 1 and the SOUL's depth from -10001 to 0. GameMaker 1.4 walks a Draw pass in the order it began
// with (runner.c, pcorder), so on that Draw the SOUL is still drawn in its old slot, after the box's opaque white fill
// (at alpha 1), and shows pure red on the white; from the next Draw it is under the fading white. Original keeps that.
// In Split such a draw is left out: the picture the pass gives with the instance in its new slot, behind the box, where
// the fill is drawn over it. Left out only when that picture is sure without knowing what else the pass draws:
// - the fill: the box's own opaque one (alpha 1, the normal blend, a fill and not an outline), in the room's Draw pass
//   (a Draw event's normal subtype from a pass slot), on the application surface;
// - the draw: a sprite from a pass slot at or in front of the fill's (drawn after it) by an instance whose depth now
//   puts it behind that slot (m0bHgStale), the instance's own draw (not inside a `with`), on the application surface
//   too, and inside the fill (m0bHgHidden), so the fill would have covered every pixel of it. Every other draw is
//   drawn as the game made it; none is added.
// A draw from the Draw pass's slot `slot` (the runner's drawDepth; DRAW_DEPTH_NONE, INT32_MIN, outside the pass) by an
// instance at depth `depth` now, after the box's opaque fill drawn from the slot `cover`: true when the slot is at or
// in front of the box's (drawn after it) and the depth behind it (the instance's depth changed during this pass).
M0B_HG_RULE bool m0bHgStale(int32_t slot, int32_t depth, int32_t cover) {
    return slot != INT32_MIN && cover >= slot && depth > cover;
}

// A sprite's quad, its corners (px[k], py[k]) as the renderer makes them (ctr_m0b_box.h, m0bBoxCorners), inside the
// opaque fill `fill` (x1, y1, x2, y2 as the call drew it, either way round) by M0B_HG_COVER_INSET on every side. The
// inset holds the renderer's pixel-grid moves of an upright quad (ctr_m0b_box.h: up to 3 surface pixels, 6 room units
// at Hyper Goner's 2 room units a pixel) for the sprite and the fill alike. A NaN corner is not inside.
#define M0B_HG_COVER_INSET 8.0f
M0B_HG_RULE bool m0bHgHidden(const float fill[4], const float px[4], const float py[4]) {
    const float l = (fill[0] < fill[2] ? fill[0] : fill[2]) + M0B_HG_COVER_INSET;
    const float r = (fill[0] < fill[2] ? fill[2] : fill[0]) - M0B_HG_COVER_INSET;
    const float t = (fill[1] < fill[3] ? fill[1] : fill[3]) + M0B_HG_COVER_INSET;
    const float b = (fill[1] < fill[3] ? fill[3] : fill[1]) - M0B_HG_COVER_INSET;
    for (int k = 0; 4 > k; k++)
        if (!(px[k] >= l && r >= px[k] && py[k] >= t && b >= py[k])) return false;
    return true;
}

#endif
