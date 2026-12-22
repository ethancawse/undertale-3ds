// The M0b adapter's rule (stage A0): when a game draw may be drawn by the composer's answer on the existing Split
// route. Free of the renderer and of the route's own types, so the host tests compile these functions as they are
// (tools/compose/test_m0b_rule.py); diag/ctr_m0b.inc is the only other user.
//
// The rule: a draw is composed only when the composer's one piece is the place the existing route gives the draw,
// worked out from the evidence that route uses:
//   - its class word for the draw (bsWant's: the object's class as the battle holds it now, with the lift guard's
//     promotions; top outside a Draw event; an object placed by its row already resolved by the instance's y);
//   - the bounds its wrapper passes (none for a primitive without the guard, none where the wrapper computes none,
//     the raw width and height of a surface draw), never bounds of the adapter's own;
//   - the frame's place (the band, the lift, whether the seam route moves each arena draw whole).
// Then the same call goes to the same layer with the same move: the layers hold what they hold on the existing route,
// whatever the draw's ink is. Nothing here culls or cuts: a draw the composer answers with no piece, with two, with a
// cut one or with a fill goes the existing way and is counted, and so does a draw the existing route puts on both
// layers or tests with its guard. One cut is no cut: the composer ends a lifted piece at PC's last row, where the
// existing route shows what the game drew under it, and the two are one picture for a draw whose ink ends at the
// view's bottom or above. That is the rule's one use of a draw's ink, and only of bounds the composer was told are
// actual (m0bRuleBoundsKind).
#ifndef CTR_M0B_RULE_H
#define CTR_M0B_RULE_H
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h> // malloc: m0bRuleExtents
#include <string.h> // strcmp: the probes' variables by name (m0bRuleVarKnow)

#include "compose/compose.h"
#include "compose/compose_extend.h"
#include "ctr_place_piece.h"

// The adapter gives these its own section; a host test takes them as they are.
#ifndef M0B_RULE
#define M0B_RULE static inline
#endif

// The game's capture rectangle is in 640x480 surface units. The composer checks every PC pixel it touches.
M0B_RULE bool m0bRuleCaptureBox(int32_t x, int32_t y, int32_t w, int32_t h, ComposeRect* pc) {
    if (x < 0 || x >= 640 || y < 0 || y >= 480 || w <= 0 || h <= 0 || w > 640 - x || h > 480 - y) return false;
    *pc = (ComposeRect) { (int16_t) (x / 2), (int16_t) (y / 2), (int16_t) ((x + w + 1) / 2), (int16_t) ((y + h + 1) / 2) };
    return true;
}

// The seam is at an integer PC row. Split the native request there, retaining its original last row and phase.
M0B_RULE bool m0bRuleCaptureSplit(const ComposeReadPlan* plan, int32_t y, int32_t h, int32_t* first) {
    int32_t rows = 2 * (int32_t) plan->pcRect.y1 - y;
    if (plan->pcRect.y1 != plan->second.pcRect.y0 || rows <= 0 || rows >= h) return false;
    *first = rows;
    return true;
}

// The existing route's class word (z_battlesplit.c's BS_*; the adapter asserts the values are those).
enum {
    M0B_C_TOP = 0,
    M0B_C_BOTTOM = 1,
    M0B_C_BOTH = 3,
    M0B_C_BY_CALL = 4,
    M0B_C_COVER = 5,
    M0B_C_CLASS = 7,
    M0B_C_CHECK = 8,
    M0B_C_GUARD = 0x10,
};

// The layers of a draw on the existing route.
enum { M0B_L_NONE = 0, M0B_L_TOP = 1, M0B_L_ARENA = 2, M0B_L_BOTH = 3 };

// Why a draw goes the way it goes. 0: by the composer's answer; every other: the existing way.
enum {
    M0B_WHY_COMPOSED = 0,
    M0B_WHY_CLEAR,    // a clear: both layers, the existing route's
    M0B_WHY_PASS,     // not the application image
    M0B_WHY_DETECTOR, // the existing route's detector reads this draw (bench runs)
    M0B_WHY_COVER,    // a cover class draw: the existing route's flash notes read it
    M0B_WHY_BOTH,     // the existing route draws it on both layers
    M0B_WHY_GUARD,    // it reaches the rows the lift hides: the existing route's guard must see it
    M0B_WHY_CLASS,    // a class word this rule does not know
    M0B_WHY_CULLED,   // the composer answers no piece (the existing route draws it where it does not show, or the two differ)
    M0B_WHY_WRITE,    // the composer's answer is a fill or a lost write
    M0B_WHY_PIECES,   // the composer answers more than one piece
    M0B_WHY_PIECE,    // its piece is not a plain move at full alpha on a panel
    M0B_WHY_CUT,      // its piece's clip is not the whole of what the layer shows of the draw
    M0B_WHY_PLACE,    // its piece is on the other panel, or at another offset
    M0B_WHY_KEEP,     // a test's mask
    M0B_WHYS
};

// Why a frame is left to the existing route whole (no draw of it is resolved, and the route's sprite runs stay on).
enum {
    M0B_FRAME_LAYOUT = 1,     // not layout A
    M0B_FRAME_OBJECTS = 2,    // not the data the route's seam code knows
    M0B_FRAME_TALL = 4,       // a tall group: the strip recorder's frame
    M0B_FRAME_SLIDE = 8,      // the slide between two places
    M0B_FRAME_WHOLE = 16,     // the bottom-whole place of a turn
    M0B_FRAME_ROWS = 32,      // rows kept on top by the turn's own rule
    M0B_FRAME_CAPTURE = 64,   // a lifted frame the seam route is off for (a capture's, a setting's)
    M0B_FRAME_DETECTOR = 128, // the detector is on
    M0B_FRAME_ENTRIES = 256,  // an entry of the route's draw table is not the plain one (an entry flight, a group's own)
    M0B_FRAME_GROUP = 512,    // a group with its own route rule
    M0B_FRAME_DOWN = 1024,    // the arena moved down
    M0B_FRAME_MODE = 2048,    // a scene's own placement mode (a close seam, a turn's place)
    M0B_FRAME_PLAY = 4096,    // the Step ran another play than the interval's (m0bRulePlayPending)
};
// The census's NEED kinds are layout (the pack's places are layout A's) and detector (it checks the existing draw).
#define M0B_FRAME_NEED ((uint32_t) (M0B_FRAME_LAYOUT | M0B_FRAME_DETECTOR))
// A backend that draws every piece itself leaves those frames and any play mismatch to the existing route.
#define M0B_FRAME_BACKEND2 (M0B_FRAME_NEED | M0B_FRAME_PLAY)

typedef struct {
    uint8_t layoutA, objects, tall, slide, whole, rowsKept, seam, detector, entries, group, mode;
    int16_t bottomDy;
    uint8_t play; // m0bRulePlayPending
} M0bFrameFacts;

M0B_RULE uint32_t m0bRuleFrame(const M0bFrameFacts* f) {
    uint32_t why = 0;
    if (!f->layoutA) why |= M0B_FRAME_LAYOUT;
    if (!f->objects) why |= M0B_FRAME_OBJECTS;
    if (f->tall) why |= M0B_FRAME_TALL;
    if (f->slide) why |= M0B_FRAME_SLIDE;
    if (f->whole) why |= M0B_FRAME_WHOLE;
    if (f->rowsKept) why |= M0B_FRAME_ROWS;
    if (0 > f->bottomDy && !f->seam) why |= M0B_FRAME_CAPTURE;
    if (f->detector) why |= M0B_FRAME_DETECTOR;
    if (!f->entries) why |= M0B_FRAME_ENTRIES;
    if (f->group) why |= M0B_FRAME_GROUP;
    if (f->bottomDy > 0) why |= M0B_FRAME_DOWN;
    if (f->mode) why |= M0B_FRAME_MODE;
    if (f->play) why |= M0B_FRAME_PLAY;
    return why;
}

// The existing route's frame, as its room draw's start made it (room units; the present's place in native rows).
typedef struct {
    float left, top, right, bottom; // the view as that route holds it for its own tests (its bottom made from its
                                    // width, 4 by 3); the composer's view is m0bRuleView's
    float splitY, bandY, hideY;
    int16_t band, topDy, bottomDy;
    uint8_t seam; // the seam route is on: an arena draw is moved up by the lift whole, or left where it is
    uint8_t entry; // the Bs's entry mark (spare14[1]) as that route held it for this frame: m0bRuleEntryLift
} M0bPlace;

// Whether the existing route's wrapper passes the draw's bounds on to its router: a primitive's only for the guard
// (bsPrimitiveEnd), any other call's only for a class word that reads them (BS_ROUTED). Without them the router is
// given none (left > right), whatever the draw's vertices or box are.
M0B_RULE bool m0bRulePasses(int32_t want, bool primitive) {
    return primitive ? (want & M0B_C_GUARD) != 0 : (want & (M0B_C_CLASS | M0B_C_CHECK | M0B_C_GUARD)) >= M0B_C_BOTTOM;
}

// The view a frame is composed with, as its edges (left, top, right, bottom): vx, vy, vx + vw and vy + vh, each sum in
// binary32, as the composer makes them of the probes' view (compose.h: ComposeProbes viewX, viewY, viewW, viewH; the
// frame's viewR and viewB). The height is the view's own, never the width's by a ratio, so a view that is not 4 by 3
// gives a host and a console one answer (a condition of the record format).
M0B_RULE void m0bRuleView(float vx, float vy, float vw, float vh, float* view) {
    view[0] = vx;
    view[1] = vy;
    view[2] = vx + vw;
    view[3] = vy + vh;
}

// The view the composer is given, in room units, of view 0's camera (cx, cy, cw, ch; `camera` false: there is none)
// and the room: the camera's, its position in whole units (the runner's own conversion for its beginView drops the
// fraction), or the whole room (0, 0, its width, its height) when the room's views are off or none of them is
// enabled. The runner's Draw opens the whole room then, and puts view 0's camera there only inside the Draw, after
// the composer's frame was asked: read before it, the camera is still what the draw before left (another room's on
// the room's first frame). False, and an empty view: no camera where one is needed, or a view with no size.
M0B_RULE bool m0bRuleFrameView(bool camera, bool viewsOn, uint32_t enabledViews, float cx, float cy, float cw, float ch, float roomW,
                               float roomH, float* v) {
    v[0] = v[1] = v[2] = v[3] = 0.0f;
    if (!viewsOn || enabledViews == 0) {
        cx = cy = 0.0f;
        cw = roomW;
        ch = roomH;
    } else if (!camera) {
        return false;
    }
    if (0 >= cw || 0 >= ch) return false;
    v[0] = (float) (int32_t) cx;
    v[1] = (float) (int32_t) cy;
    v[2] = cw;
    v[3] = ch;
    return true;
}

// What the composer is told of the bounds: actual only when they hold the call's ink. The existing wrapper's box
// does not when it is none, or while the game's world matrix moves the draw (`plain` false).
M0B_RULE uint32_t m0bRuleBoundsKind(uint32_t kind, const float* r, bool plain) {
    if (r[0] > r[2]) return COMPOSE_BOUNDS_UNKNOWN;
    if (!plain && kind == COMPOSE_BOUNDS_ACTUAL) return COMPOSE_BOUNDS_UNKNOWN;
    return kind;
}

// The bounds the composer is told for a call, and their kind (m0bRuleBoundsKind): the wrapper's box r (r[0] > r[2]:
// none, and `bounds` is left as it is), grown by `low` toward the origin and by `high` away from it when the box is
// the ink's. low and high are what the call's ink reaches past its box (m0bRuleRect; a line's width).
M0B_RULE uint32_t m0bRuleBounds(uint32_t kind, const float* r, bool plain, float low, float high, float* bounds) {
    kind = m0bRuleBoundsKind(kind, r, plain);
    if (kind != COMPOSE_BOUNDS_ACTUAL) low = high = 0.0f;
    if (!(r[0] > r[2])) {
        bounds[0] = r[0] - low;
        bounds[1] = r[1] - low;
        bounds[2] = r[2] + high;
        bounds[3] = r[3] + high;
    }
    return kind;
}

// A rectangle entry's call to the composer (COMPOSE_CALL_*), and what its ink reaches past its corners. Filled: a
// RECT, whose ink reaches the row and the column past its far corner (the renderer's inclusive corner). An outline:
// four lines, so a PRIMITIVE (which the composer never takes for a cover and never gives a fill: an outline around
// the view paints none of it), a pixel wider each way.
M0B_RULE uint32_t m0bRuleRect(bool outline, float* low, float* high) {
    *low = outline ? 1.0f : 0.0f;
    *high = outline ? 2.0f : 1.0f;
    return outline ? COMPOSE_CALL_PRIMITIVE : COMPOSE_CALL_RECT;
}

// A surface draw's box comes from its width and height as passed: -1 (the whole surface, which the renderer
// expands) or a turned draw makes it no bound of the ink.
M0B_RULE uint32_t m0bRuleSurfaceKind(float angle, int32_t width, int32_t height) {
    return angle == 0.0f && width > 0 && height > 0 ? COMPOSE_BOUNDS_ACTUAL : COMPOSE_BOUNDS_UNKNOWN;
}

// The layers the existing route draws on, from its class word and the bounds its wrapper passes (r[0] > r[2]: none).
// M0B_L_NONE: not worked out here (*why says); the draw goes the existing way. The tests are the route's own
// expressions (bsByCall11f, bsRouteAt, bsGuard11), term for term.
M0B_RULE uint32_t m0bRuleToday(const M0bPlace* f, int32_t want, bool primitive, const float* r, uint8_t* why) {
    int32_t c = want & M0B_C_CLASS;
    *why = M0B_WHY_COMPOSED;
    if ((want & M0B_C_CHECK) != 0) {
        *why = M0B_WHY_DETECTOR;
        return M0B_L_NONE;
    }
    if (primitive && want == M0B_C_BOTH) c = M0B_C_TOP; // a primitive is drawn once: on the top layer of two
    if (c == M0B_C_BY_CALL) {
        if (!(r[0] > r[2]) && !(r[1] >= f->splitY) && r[3] > f->bandY) {
            *why = M0B_WHY_BOTH;
            return M0B_L_BOTH;
        }
        return r[2] >= r[0] && r[1] >= f->splitY ? M0B_L_ARENA : M0B_L_TOP;
    }
    if (c == M0B_C_TOP) return M0B_L_TOP;
    if (c == M0B_C_BOTTOM) {
        if ((want & M0B_C_GUARD) != 0 &&
            !(r[0] > r[2] || r[1] >= f->hideY || f->top >= r[3] || r[0] >= f->right || f->left >= r[2])) {
            *why = M0B_WHY_GUARD;
            return M0B_L_NONE;
        }
        return M0B_L_ARENA;
    }
    if (c == M0B_C_BOTH) {
        *why = M0B_WHY_BOTH;
        return M0B_L_BOTH;
    }
    *why = c == M0B_C_COVER ? M0B_WHY_COVER : M0B_WHY_CLASS;
    return M0B_L_NONE;
}

// The panels of the composer's answer: 1 top, 2 bottom, both 3 (a group pass counts as both).
M0B_RULE uint32_t m0bRuleMask(const ComposeResolved* res) {
    uint32_t mask = 0;
    for (uint32_t k = 0; res->count > k && COMPOSE_MAX_PIECES > k; k++) {
        mask |= COMPOSE_PANELS > res->pieces[k].panel ? 1u << res->pieces[k].panel : 3u;
    }
    return mask;
}

// A draw's ink is not known: no bound of it was passed, or the bound is not its ink's.
#define M0B_NO_INK 1.0e30f

// Whether the composer's answer is the place the existing route gives the draw: `layers` one layer, an arena draw
// `moved` by the lift or not. `inkBottom`: the bottom of the bounds the composer was told are the call's ink (room
// units), or M0B_NO_INK. `viewBottom`: the bottom of the view the composer made the answer with (m0bRuleView's, of
// the view's own height: its piece's clip ends at that row's place, not at the bottom the existing route makes from
// the width, 4 by 3). M0B_WHY_COMPOSED, or why not.
//   - the top layer shows PC rows [0, band) at panel row topDy, columns 40 to 360;
//   - the arena layer shows all of itself: a draw at its PC rows, or `moved` up by the lift (bottomDy rows). A moved
//     draw shows what the game drew under PC's last row too, which the composer's piece does not (its clip ends at
//     that row's place): the same picture only when the draw's ink ends at the view's bottom or above. Under a pack's
//     bottom_edge as_is (layout revision 17 (a)) the piece runs to the panel's last row instead, as the layer does:
//     the same picture whatever the ink.
// A waiting hazard copy (COMPOSE_WRITE_GATED) is no piece of the answer, and the existing route shows none: the
// answer's one piece is judged as any other.
M0B_RULE uint32_t m0bRuleCompose(const M0bPlace* f, uint32_t layers, bool moved, const ComposeResolved* res, float inkBottom,
                                 float viewBottom) {
    // (a draw in which the composer refused a REPEAT piece, culled or not, is a lost write: COMPOSE_WRITE_REFUSED)
    if ((res->writes & COMPOSE_WRITE_REFUSED) != 0) return M0B_WHY_WRITE;
    if (res->status == COMPOSE_RESOLVED_CULLED || res->count == 0) return M0B_WHY_CULLED;
    if (res->status == COMPOSE_RESOLVED_PASS) return M0B_WHY_PASS;
    if ((res->writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_LOST)) != 0) return M0B_WHY_WRITE;
    if (res->count != 1) return M0B_WHY_PIECES;
    const ComposePiece* p = &res->pieces[0];
    // (a REPEAT piece draws its call more than once, the layer once: compose.h COMPOSE_PIECE_REPEAT)
    if (p->op != COMPOSE_OP_TRANSLATE || p->alpha != 255 || (p->flags & (COMPOSE_PIECE_GATED | COMPOSE_PIECE_REPEAT)) != 0) return M0B_WHY_PIECE;
    if (p->panel != COMPOSE_PANEL_TOP && p->panel != COMPOSE_PANEL_BOTTOM) return M0B_WHY_PIECE;
    const ComposeRect* c = &p->clipRect;
    bool top = p->panel == COMPOSE_PANEL_TOP;
    int32_t rows = top ? f->topDy : (moved ? f->bottomDy : 0); // the layer's offset for the draw
    if (layers != (top ? (uint32_t) M0B_L_TOP : (uint32_t) M0B_L_ARENA)) return M0B_WHY_PLACE;
    if (p->dx != (top ? 40.0f : 0.0f) || p->dy != (float) rows) return M0B_WHY_PLACE;
    if (top) {
        if (c->x0 != 40 || c->x1 != 360 || c->y0 != rows || c->y1 != rows + f->band) return M0B_WHY_CUT;
    } else {
        if (c->x0 > 0 || 320 > c->x1 || c->y0 > 0 || 240 + rows > c->y1) return M0B_WHY_CUT;
        if (240 > c->y1 && !(viewBottom >= inkBottom)) return M0B_WHY_CUT; // cut under PC's last row: is there ink?
    }
    return M0B_WHY_COMPOSED;
}

// The timing arm (compose_m0b = 3; never a picture's evidence): the layer and the move the composer's answer asks
// for by itself, when it is one whole piece: nothing of the existing route is asked. A lifted piece counts as whole
// (it ends at PC's last row). M0B_L_NONE with *why: the draw goes the existing way.
M0B_RULE uint32_t m0bRuleAnswer(const M0bPlace* f, const ComposeResolved* res, bool* moved, uint8_t* why) {
    uint32_t layers = M0B_L_NONE;
    *moved = false;
    if (res->count == 1) {
        layers = res->pieces[0].panel == COMPOSE_PANEL_TOP ? M0B_L_TOP : M0B_L_ARENA;
        *moved = layers == M0B_L_ARENA && res->pieces[0].dy != 0.0f;
    }
    *why = (uint8_t) m0bRuleCompose(f, layers, *moved, res, -M0B_NO_INK, 0.0f); // no ink: no view's bottom is asked
    return *why == M0B_WHY_COMPOSED ? layers : (uint32_t) M0B_L_NONE;
}

// A sprite run's later draw (compose_m0b = 6, a timing arm): whether the runner's run may draw it, from how the draw
// before it went and from its own answer as m0bRuleAnswer gives it. The run draws on the layers as they stand, so a
// draw stays only when the full way would have left them as they are:
//   - an answer of one whole piece (M0B_WHY_COMPOSED) stays when the draw before it was drawn by its answer on the
//     same layer, and in a frame of the seam route with the same move (the adapter's layer switch for the two is one
//     state);
//   - any other answer goes the existing way: after a draw that went the existing way the route's own run test
//     decides (M0B_RUN_ROUTE: its class cache and its layer are that draw's), after anything else it leaves.
// `last`: M0B_L_TOP or M0B_L_ARENA, the layer the draw before was drawn on by its answer; M0B_L_NONE, it went the
// existing way; any other value (M0B_RUN_NEW: none yet this frame), not known.
enum { M0B_RUN_LEAVES = 1, M0B_RUN_STAYS = 2, M0B_RUN_ROUTE = 3 };
#define M0B_RUN_NEW 0xFFu
M0B_RULE uint32_t m0bRuleRun(uint32_t last, bool lastMoved, bool seam, uint32_t layers, bool moved, uint32_t why) {
    if (why != M0B_WHY_COMPOSED) return last == M0B_L_NONE ? M0B_RUN_ROUTE : M0B_RUN_LEAVES;
    if (layers != M0B_L_TOP && layers != M0B_L_ARENA) return M0B_RUN_LEAVES;
    if (last != layers || (seam && lastMoved != moved)) return M0B_RUN_LEAVES;
    return M0B_RUN_STAYS;
}

// Compare mode: the composer's answer against the layers and the move the existing route really used. Same only
// when the answer is that final place (m0bRuleCompose: the panel, the offsets, the whole clip). A draw the route
// put on both layers is counted apart when the composer answers both panels too (its two pieces are not compared),
// and differs otherwise.
enum { M0B_CMP_SAME = 0, M0B_CMP_DIFFER = 1, M0B_CMP_BOTH = 2 };
M0B_RULE uint32_t m0bRuleCompare(const M0bPlace* f, uint32_t today, bool moved, const ComposeResolved* res, float inkBottom,
                                 float viewBottom) {
    if (today == M0B_L_BOTH) return m0bRuleMask(res) == 3u ? M0B_CMP_BOTH : M0B_CMP_DIFFER;
    return m0bRuleCompose(f, today, moved, res, inkBottom, viewBottom) == M0B_WHY_COMPOSED ? M0B_CMP_SAME : M0B_CMP_DIFFER;
}

// A battle's admission holds while the route's own battle state does: a new one (another room or group, or the state
// made again for a layout change, whose first frame is 0) asks again. `gen` is the state's generation (ctr_m0b.inc,
// m0bSplitGen; 0 where none is given): every state made, the route's or the stand-in's, gets a number of its own, so a
// state made again is a new one even at the address of a freed one.
typedef struct {
    const void* split;
    int32_t room, group, layout;
    uint32_t gen;
} M0bBattle;

M0B_RULE bool m0bRuleSameBattle(const M0bBattle* held, const M0bBattle* now, uint32_t splitFrames) {
    return held->split == now->split && held->room == now->room && held->group == now->group && held->layout == now->layout &&
           splitFrames != 0;
}

// So does the stylus (layout revision 16): `heldTouch` is the applied stylus value the admission gave
// ComposeSettings.touch (1 not Off, 0 Off: bsTouchOn), `nowTouch` this frame's. The composer ends an interval whose
// settings' touch changes (COMPOSE_FRAME_END, "admit again before this frame's Draw"), so a change is asked about again
// before the frame's Compose_frame, never left to end the battle's interval. A change of the stylus alone is the same
// fight at the same stage (M0B_BATTLE_TOUCH). The battle state itself (m0bRuleSameBattle, which the hold asks too)
// does not hold the stylus.
enum { M0B_BATTLE_SAME = 0, M0B_BATTLE_NEW = 1, M0B_BATTLE_TOUCH = 2 };

M0B_RULE uint32_t m0bRuleBattleChange(const M0bBattle* held, const M0bBattle* now, uint32_t splitFrames, int32_t heldTouch,
                                      int32_t nowTouch) {
    if (!m0bRuleSameBattle(held, now, splitFrames)) return M0B_BATTLE_NEW;
    return heldTouch != nowTouch ? (uint32_t) M0B_BATTLE_TOUCH : (uint32_t) M0B_BATTLE_SAME;
}

// ---[ A staged scene (compose.h, COMPOSE_FRAME_STAGE) ]---
// A frame whose scene's end probe was seen, with a next stage in the pack, is answered COMPOSE_FRAME_STAGE: nothing was
// composed, and the caller admits again with the stage one more, before this frame's Draw. The adapter follows it once
// a frame (its caller asks once; a second end in the same frame is refused as any other status, M0B_FRAME_REFUSED), on
// a frame whose Step ran (a held pass draws the held Step's frame again, and an admission drops the hold), and never
// past the composer's last stage.
M0B_RULE bool m0bRuleStageFollow(uint32_t status, uint32_t stage, uint32_t heldPass) {
    return status == COMPOSE_FRAME_STAGE && heldPass == 0 && COMPOSE_MAX_STAGES > stage + 1u;
}

// The existing route's own end trigger turns the rest of its battle Original (z_battlesplit.c, battlesplit16), and
// with it went every frame of a stage the pack declares after that end. While the adapter holds an admitted interval
// of that battle at a stage after the first, the battle's frames are the draw path's unsplit frames instead
// (ctr_m0b.inc, "Unsplit frames on the draw path": backend 2 draws every piece and needs no layer of the route). Any
// other battle the route left stays Original: one with no later stage, one whose stage was refused, one whose interval
// ended.
M0B_RULE bool m0bRuleStageUnsplit(bool admitted, uint32_t stage, const M0bBattle* held, int32_t room, int32_t group) {
    return admitted && stage != 0 && held->room == room && held->group == group;
}

// Such a battle's first unsplit frame is another battle state than the route's (the stand-in's, `plain`), so
// m0bRuleBattleChange says NEW, which asks again at the first stage. It is the same fight at its stage, asked again
// for the stand-in (M0B_BATTLE_STAGE: admitted again, the stage kept, as the stylus alone is). Only that one frame:
// the route's state to the stand-in's, same room, group and layout. The two states are told apart by generation, not
// by address: the stand-in made after the route's state was freed can be given that state's address (the stage would
// then be asked again from the first).
enum { M0B_BATTLE_STAGE = 3 };
M0B_RULE uint32_t m0bRuleStageChange(uint32_t change, bool admitted, uint32_t stage, const M0bBattle* held, const M0bBattle* now,
                                     bool plain) {
    bool handed = change == M0B_BATTLE_NEW && plain && held->gen != now->gen && held->layout == now->layout &&
                  m0bRuleStageUnsplit(admitted, stage, held, now->room, now->group);
    return handed ? (uint32_t) M0B_BATTLE_STAGE : change;
}

// The baseline a stylus `while` interval needs (layout revision 16, compose.h "The stylus's whole place"):
// a TOUCH_WHOLE scene with a `while`, the stylus on, moves the game from panel to panel in the middle
// of the interval, so it is admitted on COMPOSE_BASELINE_EACH_FRAME alone. The adapter attests that only for such an
// interval, and only when the game's clear reaches the composer first in every frame:
//   - asked with nothing attested and the stylus on (`touch` 1), the admission is refused BASELINE, detail EACH_FRAME;
//   - the same admission with the stylus Off is not (with no `while` watched, the need was the `while`'s: a scene
//     whose own end probe needs EACH_FRAME needs it either way, and is not attested);
//   - `clears`: every frame of the interval clears the application image through Compose_resolve and Compose_commit
//     before any other draw or read (m0bClearsEachFrame).
// Then the adapter asks again with EACH_FRAME. Anything else keeps the first answer.
M0B_RULE bool m0bRuleEachFrame(uint32_t onRoute, uint32_t onReason, uint32_t onDetail, uint32_t offRoute, uint32_t offReason,
                               uint32_t offDetail, int32_t touch, bool clears) {
    bool on = onRoute == COMPOSE_ROUTE_EXISTING && onReason == COMPOSE_REFUSE_BASELINE && onDetail == COMPOSE_BASELINE_EACH_FRAME;
    bool off = offRoute == COMPOSE_ROUTE_EXISTING && offReason == COMPOSE_REFUSE_BASELINE && offDetail == COMPOSE_BASELINE_EACH_FRAME;
    return touch == 1 && on && !off && clears;
}

// The stylus's whole frame (layout revision 16, compose.h "The stylus's whole place"): route ORIGINAL with the game
// on the bottom panel for COMPOSE_ORIGINAL_TOUCH. The adapter draws no such frame itself: the existing route shows the
// game where the player's settings put it, and the interval ends there (the battle stays on that route).
M0B_RULE bool m0bRuleWholeFrame(uint32_t status, uint32_t route, uint32_t gamePanel, uint32_t reason) {
    return status == COMPOSE_FRAME_OK && route == COMPOSE_ROUTE_ORIGINAL && gamePanel == COMPOSE_PANEL_BOTTOM &&
           reason == COMPOSE_ORIGINAL_TOUCH;
}

// A probe's variable among the data's entries of its name IN ITS OWN SCOPE (a GLOBAL's global entries, a VAR's
// instance ones), counted by distinct id: exactly one is the variable; two with different ids is -2, which the
// sampler says as M0B_S_AMBIGUOUS, and none is -1, M0B_S_NO_VARIABLE. Both are faults. Never an entry of another
// scope: a name with entries of other scopes only is no variable. A name the data has no entry of in any scope (one
// the game makes by name as it runs) takes the VM's own id for it, `vmId`, when it has one (-1: none). This is the
// host recorder's rule (engine/src/cli/m0rec.c, resolveVariable), entry for entry.
M0B_RULE int32_t m0bRuleScoped(uint32_t distinctInScope, int32_t id, bool namedAnywhere, int32_t vmId) {
    if (distinctInScope > 1u) return -2;
    if (distinctInScope == 1u) return id >= 0 ? id : -1;
    return !namedAnywhere && vmId >= 0 ? vmId : -1;
}

// compose_m0b's value: the mode in the units (0 to `modes`), the hardware counters' event pair in the tens (0: none,
// to `pairs`). One key for both, because a console row's --ini count is capped. Any other value changes nothing.
M0B_RULE bool m0bRuleValue(int32_t value, int32_t modes, int32_t pairs, int8_t* mode, int8_t* pair) {
    if (0 > value || value % 10 > modes || value / 10 > pairs) return false;
    *mode = (int8_t) (value % 10);
    *pair = (int8_t) (value / 10);
    return true;
}

// The landed bit ("The top copy of a hazard", compose.h; ctr_m0b_landed.h): an instance's mark is the admission
// count its last landing draw was in, 0 never. It has landed in this interval when its mark is the count, and no
// instance has landed before the first admission (count 0). The count is 64 bits (at 32 an
// instance that lived through 2^32 admissions read as landed again when the count came back to its mark), so it does
// not come back to a mark in any run; its step after the last value is still 1, never 0, so a mark of 0 is never
// taken for a landing.
M0B_RULE bool m0bRuleLanded(uint64_t mark, uint64_t admission) {
    return admission != 0 && mark == admission;
}
M0B_RULE uint64_t m0bRuleAdmissionNext(uint64_t n) {
    return n + 1u != 0 ? n + 1u : 1u;
}

// The live check of a hold (ctr_m0b_hold.inc, "An attack's start"): an instance made in the Step a hold would hold,
// alive at the decision, refuses the hold. `id`: the instance's; `mark`: the id the runner was to give next at that
// Step's link (ids are given in order and never again); `counts`: its object is one the check counts (one that may
// hurt the SOUL in the interval, by the composer's answer: Compose_isHazard).
M0B_RULE bool m0bRuleMadeInStep(uint32_t id, uint32_t mark, bool live, bool counts) {
    return live && counts && id >= mark;
}

// Whether a rectangle (left, top, right, bottom) holds the view to within `slack` room units on every side.
M0B_RULE bool m0bRuleHolds(const float* box, const float* view, float slack) {
    return view[0] + slack >= box[0] && view[1] + slack >= box[1] && box[2] >= view[2] - slack && box[3] >= view[3] - slack;
}

// A sprite entry's call as the composer's quad (compose.h, ComposeOperands.quad), and the frame's own box when it is
// one. The rule is the one of the m0a record format, nine conditions, kept
// term for term: the host preview compiles this function and compares its own with it bit for bit. quad is a fact
// of the picture, not of the game function that drew it. The renderer's sprite entry draws one whole frame (the
// texture item's bounding size) as one quad in one colour about the origin the call passes, so a stretched call and
// a call by scale that reach the entry with the same numbers are one picture and get one answer. The caller says
// that the call is that entry's and that its item is not one a nine-slice sprite lists (m0bQuad); this says the
// rest: turned by exactly 0, the game's filter off, the world matrix plain, a box with area that comes near to
// holding the view. The box is the frame's (frameW by frameH texels about the origin, the clear margin of a frame
// stored trimmed included) under the call's signed scale, each pair in order, nothing added. A frame of no size or a
// scale of 0 is no quad.
// Said only where it can matter: the one reader ("A sprite as a fill") wants bounds that hold the view within its
// resolver's slack, so a box that does not come within M0B_QUAD_NEAR of holding the view is not said, and that call
// keeps the bounds of its ink (the frame's box is wider than the ink of a frame stored trimmed, and the composer
// places a draw by its bounds).
// M0B_QUAD_NEAR is the composer's bound, named here once: the most a layout's cover slack may be. compose.h names
// it COMPOSE_QUAD_NEAR from the revision whose builder refuses a cover slack above it. The copy of
// compose.h this file is built with has the name (layout revision 11).
#define M0B_QUAD_NEAR ((float) COMPOSE_QUAD_NEAR)
M0B_RULE uint32_t m0bRuleQuad(float x, float y, float originX, float originY, float xscale, float yscale, float angleDeg, bool linear,
                              bool plain, uint32_t frameW, uint32_t frameH, const float* view, float* box) {
    if (angleDeg != 0.0f || linear || !plain || frameW == 0 || frameH == 0) return 0;
    float x0 = x + (0.0f - originX) * xscale, x1 = x + ((float) frameW - originX) * xscale;
    float y0 = y + (0.0f - originY) * yscale, y1 = y + ((float) frameH - originY) * yscale;
    if (x0 > x1) {
        float t = x0;
        x0 = x1;
        x1 = t;
    }
    if (y0 > y1) {
        float t = y0;
        y0 = y1;
        y1 = t;
    }
    if (!(x1 > x0) || !(y1 > y0)) return 0;
    box[0] = x0;
    box[1] = y0;
    box[2] = x1;
    box[3] = y1;
    return m0bRuleHolds(box, view, M0B_QUAD_NEAR) ? 1 : 0;
}
// Before m0bRuleQuad, from the call alone: true only for a call that m0bRuleQuad answers 0 whatever its frame's size
// and whatever the filter and the matrix are, so the caller need not look its item up. A turned call is none. A call
// whose scale is above 0 on an axis has its box's near edge at the pivot less the origin times the scale, the frame's
// size apart; a near edge more than M0B_QUAD_NEAR past the view's own does not hold the view. A whole unit is added
// to the test, so a sum that rounds another way in the caller than in m0bRuleQuad is never taken for far.
M0B_RULE bool m0bRuleQuadFar(float x, float y, float originX, float originY, float xscale, float yscale, float angleDeg, const float* view) {
    if (angleDeg != 0.0f) return true;
    if (xscale > 0.0f && x + (0.0f - originX) * xscale > view[0] + M0B_QUAD_NEAR + 1.0f) return true;
    if (yscale > 0.0f && y + (0.0f - originY) * yscale > view[1] + M0B_QUAD_NEAR + 1.0f) return true;
    return false;
}
// A fill by the answer. The composer's fill is every game pixel of both panels, once: its two pieces are the panels'
// whole game rectangles. The existing route shows a cover that way only in a frame that is not lifted and only for a
// draw its flash code notes: its two layers take the draw, and its present paints the rest of the two panels (the top
// margins, the gap) from the note. Then the adapter emits the fill as those two layers' copies and that note.
// `covers`: the route's own cover test of the draw. `noted`: the route's flash code would note it, and the adapter
// has the fill's colour (a rectangle's own; a sprite's one texel).
// M0B_WHY_COVER: the answer is no fill, the route's cover as it was. M0B_WHY_WRITE: a fill that is not emitted.
M0B_RULE uint32_t m0bRuleFill(const M0bPlace* f, const ComposeResolved* res, bool covers, bool noted) {
    if ((res->writes & COMPOSE_WRITE_FILL) == 0) return M0B_WHY_COVER;
    if (!covers || !noted || f->seam != 0 || f->bottomDy != 0) return M0B_WHY_WRITE;
    if (res->status != COMPOSE_RESOLVED_OK || res->writes != COMPOSE_WRITE_FILL || res->count != 2) return M0B_WHY_WRITE;
    for (uint32_t k = 0; 2u > k; k++) {
        const ComposePiece* p = &res->pieces[k];
        const ComposeRect* c = &p->clipRect;
        bool top = k == 0;
        if (p->panel != (top ? COMPOSE_PANEL_TOP : COMPOSE_PANEL_BOTTOM) || p->op != COMPOSE_OP_FILL || p->alpha != 255 || p->flags != 0)
            return M0B_WHY_WRITE;
        if (p->dx != 0.0f || p->dy != 0.0f) return M0B_WHY_WRITE;
        if (c->x0 != (top ? 40 : 0) || c->y0 != 0 || c->x1 != (top ? 360 : 320) || c->y1 != 240) return M0B_WHY_WRITE;
    }
    return M0B_WHY_COMPOSED;
}

// The texel a quad puts under the view, in the frame's own texels (compose.h, "A sprite as a fill": the frame the call
// draws, the texel by the call's own signed scale). Asked at the view's middle: a fill's view lies inside one texel.
// False: the middle is outside the frame.
M0B_RULE bool m0bRuleTexel(float x, float y, float originX, float originY, float xscale, float yscale, uint32_t frameW, uint32_t frameH,
                           const float* view, int32_t* u, int32_t* v) {
    float fu = originX + ((view[0] + view[2]) * 0.5f - x) / xscale, fv = originY + ((view[1] + view[3]) * 0.5f - y) / yscale;
    if (!(fu >= 0.0f) || !(fv >= 0.0f) || !((float) frameW > fu) || !((float) frameH > fv)) return false;
    *u = (int32_t) fu;
    *v = (int32_t) fv;
    return true;
}

// compose_m0b's value with the probes arm in it: that arm (mode `plain`) takes no counters' pair, so no value can make
// it a counted run. Any other value is m0bRuleValue's.
M0B_RULE bool m0bRuleArm(int32_t value, int32_t modes, int32_t pairs, int32_t plain, int8_t* mode, int8_t* pair) {
    if (value >= 10 && value % 10 == plain) return false;
    return m0bRuleValue(value, modes, pairs, mode, pair);
}

// A sampler's read of a game value (compose.h, "Not there, and a fault"). The names AND THE CODES are the host
// recorder's (M0REC_PROBE_*, from its record format): one contract across the recorder, the console's
// sampler and the gate, which compares a status code against the record. The console's sampler gives the same
// answer for the same game state.
enum {
    M0B_S_SAMPLED = 0,
    // Not there: the probe is not sampled and the frame is composed.
    M0B_S_NO_INSTANCE = 1,
    M0B_S_UNDEFINED = 4,
    M0B_S_NO_INDEX = 6,
    // A fault: ComposeProbes.fault, and the frame is COMPOSE_FRAME_PROBE.
    M0B_S_NO_PROVIDER = 2,
    M0B_S_NOT_NUMBER = 5,
    M0B_S_NO_VARIABLE = 7, // the data has no variable of the name in the probe's scope
    M0B_S_AMBIGUOUS = 8,   // the data has two of the name, with different ids, in the probe's scope
    M0B_S_MANY_LIVE = 9,   // layout revision 16: an INSTANCE or VAR probe read only from its object's one live instance
                           // (Compose_probeOneLive) finds more than one (ComposePort_pick's MANY_LIVE)
    // Not read in this pass: a worked-out kind, or an END probe before the Draw.
    M0B_S_NEVER = 3,
    M0B_S_COUNT = 10,
};

M0B_RULE bool m0bRuleFault(uint32_t status) {
    return status == M0B_S_NO_PROVIDER || status == M0B_S_NOT_NUMBER || status == M0B_S_NO_VARIABLE || status == M0B_S_AMBIGUOUS ||
           status == M0B_S_MANY_LIVE;
}

// The instance an INSTANCE or VAR probe reads, as the port's probe module picked it (compose_port_probes.h,
// ComposePort_pick: 0 none live, 1 one, 2 more than one while the probe is read only from one): the read's status.
// None is not there; one is read; more than one is the MANY_LIVE fault (the frame is COMPOSE_FRAME_PROBE, the
// existing route's pixels). Any other answer is no provider, a fault: never a silent default.
M0B_RULE uint32_t m0bRulePicked(uint32_t pick) {
    return pick == 1u ? (uint32_t) M0B_S_SAMPLED
           : pick == 0u ? (uint32_t) M0B_S_NO_INSTANCE
           : pick == 2u ? (uint32_t) M0B_S_MANY_LIVE : (uint32_t) M0B_S_NO_PROVIDER;
}

// The status of a variable that m0bRuleScoped did not find.
M0B_RULE uint32_t m0bRuleUnscoped(int32_t scoped) {
    return scoped == -2 ? (uint32_t) M0B_S_AMBIGUOUS : (uint32_t) M0B_S_NO_VARIABLE;
}

// Whether a probe is read in a pass. The worked-out kinds never are (the composer makes them). The pass before the
// Draw reads every other probe that is not END; the pass after it (`end`, for Compose_endFrame) reads them all, as
// they are then. A PRESS is the coming Step's input and is read in the end pass only, whatever its flags.
M0B_RULE bool m0bRuleSampledAt(uint32_t kind, uint32_t sample, bool end) {
    if (kind == COMPOSE_PROBE_LATCHED || kind == COMPOSE_PROBE_GLATCH || kind == COMPOSE_PROBE_SET || kind == COMPOSE_PROBE_COND ||
        kind == COMPOSE_PROBE_ROWS || kind == COMPOSE_PROBE_RAMP || kind >= COMPOSE_PROBE_KINDS)
        return false;
    if (kind == COMPOSE_PROBE_PRESS) return end;
    return end || (sample & COMPOSE_SAMPLE_END) == 0;
}

// Whether an interval that is drawn by its answers can have the probe at this stage: a PRESS cannot (its hold is
// decided inside the Step, which this stage does not leave); a PRESENTATION probe can when it is the one the port
// keeps a copy for (`copied`: the damage number's, damage_number_gone; ctr_m0b_hold.inc, m0bhCopyTake): the game's
// own read outside a hold, the copy's on a held pass and after it. Of the other NAMED ones only the lift. Every
// kind the game's own state gives is sampled, and the worked-out kinds are the composer's.
M0B_RULE bool m0bRuleProvided(uint32_t kind, uint32_t sample, bool lift, bool copied) {
    if (kind == COMPOSE_PROBE_PRESS || kind >= COMPOSE_PROBE_KINDS) return false;
    if ((sample & COMPOSE_SAMPLE_PRESENTATION) != 0) return kind == COMPOSE_PROBE_NAMED && copied;
    return kind != COMPOSE_PROBE_NAMED || lift;
}

// Whether a destroy is one a lingering copy is taken at (compose.h, "The caller's part"; the host recorder marks the
// same moment with LINGERSNAP): instance_destroy on the
// instance ITSELF (`self`: the running code's instance is the destroyed one, so no with block), that code its own
// Outside Room event (event Other, number 0). An instance that is not visible or has no sprite is not taken: its
// default draw shows nothing.
// `steps` (the instance's lingering row has the pack's COMPOSE_EXTEND_LINGER_STEP, "at_step": compose.c
// Compose_lingersAtStep; the landed shots): its own Step event (Step, number 0) is a take too, but
// only when the instance has left the room's top (`gone`: its y above row 0, where the landed shot's Step ends it):
// the same Step's destroy of a shot that hit a box, a bomb or him is gone as on PC. For any other row a destroy in
// the Step is no take.
#define M0B_EVENT_OTHER 7
#define M0B_OUTSIDE_ROOM 0
#define M0B_EVENT_STEP 3
#define M0B_STEP_NORMAL 0
enum { M0B_LINGER_TAKE = 0, M0B_LINGER_ELSE = 1, M0B_LINGER_UNSEEN = 2 };
M0B_RULE uint32_t m0bRuleLinger(bool self, int32_t eventType, int32_t eventNumber, bool visible, int32_t sprite, bool steps,
                                bool gone) {
    bool outside = eventType == M0B_EVENT_OTHER && eventNumber == M0B_OUTSIDE_ROOM;
    bool step = steps && gone && eventType == M0B_EVENT_STEP && eventNumber == M0B_STEP_NORMAL;
    if (!self || !(outside || step)) return M0B_LINGER_ELSE;
    return visible && sprite >= 0 ? M0B_LINGER_TAKE : M0B_LINGER_UNSEEN;
}

// A Step take's snapshot (a row's "at_step"). The snapshot is the instance after its last Step's movement (compose.h
// ComposeLingerSnap): at an Outside Room destroy that is the Step under way, but a Step event runs before the Step
// moves the instance, so at its own Step destroy x, y are where the Step before left it (x == xPrev) and the copy
// would be still (COMPOSE_LINGER_STILL: no copy at all, the first B run's 25 takes). The snapshot is made the one an
// Outside Room take would have after this Step's movement, at the last Step's speed: this Step's start at x, y, its
// movement (xPrev - xPrev2, the Step before's) added, and the Step before it as far back (2 deltas, no growth: the
// copy goes on at that speed). With fewer than 2 saves the Step before's start is unknown: 0 deltas, still.
M0B_RULE void m0bRuleLingerAtStep(ComposeLingerSnap* s, uint32_t saves) {
    float dx = s->xPrev - s->xPrev2, dy = s->yPrev - s->yPrev2;
    s->xPrev = s->x, s->yPrev = s->y;
    s->xPrev2 = s->x - dx, s->yPrev2 = s->y - dy;
    s->x += dx, s->y += dy;
    s->deltas = saves >= 2 ? 2 : 0;
}

// An Alarm take (compose.h "The caller's part"): a destroy of the instance
// ITSELF in its own Alarm 0 event above row 0 (`gone`: y < 0; the sun bullet's alarm[0], instance_destroy) is a
// take when its lingering row has the stock law of its objects (`law`: Compose_lingerLaw); the copy then goes on as the
// instance would have (no lifetime ends a riser mid-Top). An expiry in the room, another
// alarm's destroy, and any other destroy is m0bRuleLinger's (no take: only Alarm 0 is one here).
#define M0B_EVENT_ALARM 2
M0B_RULE uint32_t m0bRuleLingerAny(bool self, int32_t eventType, int32_t eventNumber, bool visible, int32_t sprite, bool steps,
                                   bool gone, bool law) {
    if (self && law && gone && eventType == M0B_EVENT_ALARM && eventNumber == 0)
        return visible && sprite >= 0 ? M0B_LINGER_TAKE : M0B_LINGER_UNSEEN;
    return m0bRuleLinger(self, eventType, eventNumber, visible, sprite, steps, gone);
}

// An Alarm take's snapshot. The alarms run before the Step event and the motion (and after the Step's start saved
// x to xprevious), so x, y are where the Step before left the instance and xPrev is x again: the Step before's start
// is the save before, xPrev2. The snapshot is that place with that Step's movement (x - xPrev2) and `deltas`
// COMPOSE_LINGER_ALARM, for Compose_lingerTakeAny, which moves the copy through the Step the alarm cut short. With
// fewer than 2 saves that start is unknown: 0 deltas, still.
M0B_RULE void m0bRuleLingerAtAlarm(ComposeLingerSnap* s, uint32_t saves) {
    s->xPrev = s->xPrev2, s->yPrev = s->yPrev2;
    s->deltas = saves >= 2 ? COMPOSE_LINGER_ALARM : 0;
}

// ===[ G95's draw-retired skull (compose.h Compose_lingerTakeRetired) ]===
// Sans's blasters, firing and backing off, move continuously onto and across the top screen. While one
// fires, its own Draw event draws the skull first (draw_sprite_ext of its own sprite, frame, place, scales,
// angle, colour and alpha: m0bRuleDrawSkull's reading, the default draw's), then toggles image_index 4 <-> 5, adds to its
// speed along its fixed direction, and once its beam has faded calls instance_destroy() on itself, all in that Draw. A
// skull so retired after the frame's Split replay drew it on Top would have gone on backing off through the rows above
// PC row 0 that only Top shows (ctr_m0b.inc's G95 draw-retired skull copy).
// Its object, the same index in both stores (the T32 far line's object too: ctr_m0b.inc's G95 blaster line).
enum { M0B_RETIRE_SKULL = 499 };
// A skull Draw's head call as the two-camera recorder took it (ctr_neonx_m0b.inc nxResolveSpriteMid: the NX_OP_SPRITE
// command it writes): its item, place, origin, scales, angle and recorded alpha.
typedef struct {
    int32_t tpag;
    float x, y, ox, oy, xs, ys, angle, alpha;
} M0bRetireCall;
// One skull's head this frame (ctr_m0b.inc m0bRetireStage, m0bRetireDestroyed, m0bRetireShown, m0bRetireFrame):
//   STAGED: received: the recorder slice and command index its call went to, its camera tag, and the instance at that
//     call (its sprite, the frame it drew, its speed before the Draw's increment);
//   MARKED: its own Draw retired it (M0B_RETIRE_TAKE) and that command, still its call, is marked for the replay;
//     the instance at the destroy is kept (its site, slot depth and order, colour, the frame it left, its components, speed and
//     direction);
//   SHOWN: the frame's own Split Top pass emitted that command inside a Top camera's clip: the copy is taken at the next
//     executed Step.
enum { M0B_HEAD_FREE, M0B_HEAD_STAGED, M0B_HEAD_MARKED, M0B_HEAD_SHOWN };
typedef struct {
    uint32_t instance, slice, cmd, color;
    int32_t frame, sprite, depth, order;
    uint16_t object;
    uint8_t state, tag;
    float image, speed;
    float imageNext, stepX, stepY, speedNext, direction;
    M0bRetireCall call;
} M0bRetireHead;
// Heads in use at once: the frame's retired skulls (MARKED, SHOWN) and the one skull whose Draw is under way (STAGED); a
// STAGED head of another skull is spent and its slot taken (ctr_m0b.inc m0bRetireStage).
enum { M0B_RETIRE_HEADS = 8 };
// A G95 skull's destroy (ctr_m0b.inc m0bRetireDestroyed), by what it is:
//   OTHER: not its own Draw's destroy of itself (`own`: the running event is the instance's own normal Draw, not under
//     another's with block). Its head goes; nothing else changes.
//   UNSEEN: invisible or no sprite: its Draw drew nothing.
//   ARRIVAL: never landed (CtrM0b_landed): it never came down onto Bottom, so it is never on Top.
//   UNMATCHED: not `matched` (this frame's head of it, both turn reads 2, the head call's sprite, place, scales, angle
//     and alpha still the instance's, no friction, gravity or path), an animated frame (image_speed), or no backing
//     off: its speed did not grow in this Draw (`before`, the head's; `after`, now). The copy's motion is the native one
//     only for a straight recoil whose speed grows by a fixed amount each Draw, from a frame the Step does not animate.
//   TAKE: everything else.
enum { M0B_RETIRE_TAKE, M0B_RETIRE_OTHER, M0B_RETIRE_UNSEEN, M0B_RETIRE_ARRIVAL, M0B_RETIRE_UNMATCHED };
M0B_RULE uint32_t m0bRuleRetire(bool own, bool matched, bool visible, int32_t sprite, bool landed, float imageSpeed, float before,
                                float after) {
    if (!own) return M0B_RETIRE_OTHER;
    if (!visible || sprite < 0) return M0B_RETIRE_UNSEEN;
    if (!landed) return M0B_RETIRE_ARRIVAL;
    if (!matched || imageSpeed != 0.0f || !(before >= 0.0f) || !(after > before)) return M0B_RETIRE_UNMATCHED;
    return M0B_RETIRE_TAKE;
}
// The frame a copy draws. A draw-retired skull's copy goes on with the skull's own Draw toggle, from the two frames the
// retiring Draw had: `drawn`, its head call's (what that Draw drew), and `image`, the one it left for the next (the Step
// not animating it: M0B_RETIRE_UNMATCHED). The next Draw draws `image` and toggles back, so the copy draws `image` at
// odd ages (Steps since the take: 1 is the first frame after it) and `drawn` at even ones (a frame the Draw leaves as
// it is has both equal). Any other copy: its image_index.
M0B_RULE float m0bRuleCopyImage(float image, float drawn, uint32_t age, bool retired) {
    return !retired || (age & 1u) != 0 ? image : drawn;
}
// A draw-retired copy's native motion (ctr_m0b.inc m0bRetireFrame), by instance: the step its next Step moves it by, the
// speed the Draw after that sets (each Draw adds `grow`), its fixed direction, and the frame its retiring Draw drew.
typedef struct {
    uint32_t instance;
    bool used;
    float stepX, stepY, speed, grow, direction, drawn;
} M0bRetireCopy;
enum { M0B_RETIRE_COPIES = 8 };

// A lingering copy's depth: that of the slot its instance was LAST drawn in, which is the picture the player last
// saw. The take is in the Step (the Outside Room pass), after which the instance has no draw: its depth field then
// is the slot's only if the Step did not change it. `slotDepth`: the runner's draw list entry for the instance, which
// keeps the depth the last Draw pass drew it at until the next pass's start. The field is used only for an instance
// with no entry (never in a pass), and counted.
M0B_RULE int32_t m0bRuleLingerDepth(bool inList, int32_t slotDepth, int32_t fieldDepth) {
    return inList ? slotDepth : fieldDepth;
}

// A lingering copy's place in the Draw pass (compose.h, "The caller's part"): at its depth, which GameMaker draws
// from the largest down; among equal depths before the live instances (and, as the runner draws a depth's tiles
// before its instances, after the tiles). Whether a copy at `copyDepth` is drawn before a drawable at `depth`.
M0B_RULE bool m0bRuleCopyFirst(int32_t copyDepth, int32_t depth, bool tile) {
    return copyDepth > depth || (copyDepth == depth && !tile);
}

// A retired skull keeps its drawable's signed native order (UNDERTALE keys descend on birth and depth change).
// `key` is the next layer-free instance's order, INT32_MAX for a layer or particle system; unused for a tile.
M0B_RULE bool m0bRuleCopyBefore(const ComposeLingerCopy* c, int32_t depth, bool tile, int32_t key) {
    if (!(c->state & COMPOSE_LINGER_RETIRED)) return m0bRuleCopyFirst(c->depth, depth, tile);
    return c->depth > depth || (c->depth == depth && !tile && key > c->retireOrder);
}
// The deeper first; at equal depth the ordinary copies first, then the retired copies by native order.
M0B_RULE bool m0bRuleCopyAhead(const ComposeLingerCopy* a, const ComposeLingerCopy* b) {
    if (a->depth != b->depth) return a->depth > b->depth;
    return (b->state & COMPOSE_LINGER_RETIRED) != 0 &&
           (!(a->state & COMPOSE_LINGER_RETIRED) || a->retireOrder < b->retireOrder);
}

// The next copy the pass draws before that drawable (`flush`: at the pass's end, any): of the copies the pass has not
// drawn (`left`, a bit a slot), the first by m0bRuleCopyAhead, and the first slot among ties. -1: none.
M0B_RULE int32_t m0bRuleCopyNext(const ComposeLingerCopy* copies, const uint32_t* left, uint32_t count, int32_t depth, bool tile,
                                 int32_t key, bool flush) {
    int32_t best = -1;
    for (uint32_t s = 0; count > s && COMPOSE_LINGER_MAX > s; s++) {
        if ((left[s / 32u] >> (s % 32u) & 1u) == 0) continue;
        if (!flush && !m0bRuleCopyBefore(&copies[s], depth, tile, key)) continue;
        if (0 > best || m0bRuleCopyAhead(&copies[s], &copies[best])) best = (int32_t) s;
    }
    return best;
}

// The copies left in the order the pass draws them: m0bRuleCopyAhead's, and among ties the
// first slot first; `order` gets their slots, and the count is returned. The invariant: the first copy left decides
// every ask. Along the order m0bRuleCopyBefore is true then false for any drawable (deeper copies, then at its depth
// the ordinary ones, then the draw-retired with ids below its own), so a copy left goes before a drawable exactly when
// the first one does, and the copy m0bRuleCopyNext(..., flush) answers is then always order's next. So an ask is one
// compare against order's next, and a draw a step along it. The adapter orders at the pass's arming and again after a
// take inside the pass (the only change a pass sees in the pool: an ordinary take can append a copy and compact the
// slots; a draw-retired take appends only; a Step's compaction and a clear fall between passes).
M0B_RULE uint32_t m0bRuleCopyOrder(const ComposeLingerCopy* copies, const uint32_t* left, uint32_t count, uint8_t* order) {
    uint32_t n = 0;
    for (uint32_t s = 0; count > s && COMPOSE_LINGER_MAX > s; s++) {
        if ((left[s / 32u] >> (s % 32u) & 1u) == 0) continue;
        // An insertion: past every copy ahead of this one or tied with it (an earlier slot), before the others.
        uint32_t at = n++;
        for (; at != 0 && m0bRuleCopyAhead(&copies[s], &copies[order[at - 1u]]); at--) order[at] = order[at - 1u];
        order[at] = (uint8_t) s;
    }
    return n;
}

// The composer excursion interface (compose.h) defines what the adapter samples
// for a tracked site, once per executed Step, from
// the generation's first submission of that Step.
// Which call can be the sample, and its two motion rows, by the site's motion kind. All need the call's ACTUAL bounds,
// before any cover override (the tight ink top is bounds[1]). INSTANCE: the instance's room y twice, from a sprite call
// of the instance's own sprite (what a tracked object draws: m0bRuleExcAdmits; a Draw Begin's rectangle is no sample).
// SPRITE and SKULL: the centre row of the owning sprite's ink twice, from a sprite call of the instance's own sprite
// (a skull's beam and any other sprite it draws are no sample: the skull decides, before either draw). LINE: the
// stroke's two ends' rows in the call's own argument order, from a line call. False: this call is no sample (the
// adapter's COMPOSE_MOTION_NO_GEOMETRY when nothing sampled the generation this Step before it).
M0B_RULE bool m0bRuleExcSample(uint32_t kind, uint32_t call, bool actual, bool ownSprite, bool line, float instY, const float* bounds,
                               const float* ends, float* motion) {
    if (!actual) return false;
    switch (kind) {
        case COMPOSE_MOTION_INSTANCE:
            if (call != COMPOSE_CALL_SPRITE || !ownSprite) return false;
            motion[0] = motion[1] = instY;
            return true;
        case COMPOSE_MOTION_SPRITE:
        case COMPOSE_MOTION_SKULL:
            if (call != COMPOSE_CALL_SPRITE || !ownSprite) return false;
            motion[0] = motion[1] = (bounds[1] + bounds[3]) * 0.5f;
            return true;
        case COMPOSE_MOTION_LINE:
            if (!line) return false;
            motion[0] = ends[0];
            motion[1] = ends[1];
            return true;
        default:
            return false;
    }
}

// The game's own scissor over a draw's ink (m0bExcAfter). `g`, CtrRenderer_m0bScissor's: the
// scissor x, y, w, h, the viewport x, y, w, h and the target's w, h, in surface pixels; `view`, the view's edges in room
// units (m0bRuleView), which that viewport shows. The scissor is first cut to the target, as the hardware holds it: one
// of no width or height, one wholly left of column 0 or above row 0, or one at or past the target's last column or row
// lets nothing through. What is left cuts the ink where an edge stands inside the viewport; an edge on or past the
// viewport's own is open, as the draw path's (dpCutClip: past PC's edge is the margin the composer placed). `ink` (room
// units) is cut to it. False: nothing of the ink is left, so none of it is on any screen (also a viewport or view of none).
M0B_RULE bool m0bRuleScissorCut(const int32_t* g, const float* view, float* ink) {
    int64_t x0 = g[0] > 0 ? g[0] : 0, y0 = g[1] > 0 ? g[1] : 0;
    int64_t x1 = (int64_t) g[0] + g[2], y1 = (int64_t) g[1] + g[3];
    if (x1 > g[8]) x1 = g[8];
    if (y1 > g[9]) y1 = g[9];
    float w = view[2] - view[0], h = view[3] - view[1];
    if (x0 >= x1 || y0 >= y1 || 0 >= g[6] || 0 >= g[7] || !(w > 0.0f && h > 0.0f)) return false;
    float kx = w / (float) g[6], ky = h / (float) g[7];
    if (x0 > g[4] && view[0] + (float) (x0 - g[4]) * kx > ink[0]) ink[0] = view[0] + (float) (x0 - g[4]) * kx;
    if (y0 > g[5] && view[1] + (float) (y0 - g[5]) * ky > ink[1]) ink[1] = view[1] + (float) (y0 - g[5]) * ky;
    if ((int64_t) g[4] + g[6] > x1 && ink[2] > view[0] + (float) (x1 - g[4]) * kx) ink[2] = view[0] + (float) (x1 - g[4]) * kx;
    if ((int64_t) g[5] + g[7] > y1 && ink[3] > view[1] + (float) (y1 - g[5]) * ky) ink[3] = view[1] + (float) (y1 - g[5]) * ky;
    return ink[2] > ink[0] && ink[3] > ink[1];
}

// Whether a committed draw's ink meets its resolved Bottom clip on both axes: the ink in PC pixels ((room - view) / scale,
// as the pieces' own geometry, m0bPieceDraws) moved by a translated Bottom piece's offset, against that piece's clip. A
// fill or pass piece is no ink of the call's own (a cover's proxy), and a culled draw has no piece: neither overlaps.
// Nor does a clip of no columns or no rows (half-open: it lets nothing through), which the two strict comparisons alone
// would let ink across it meet; the existing route's own test gives no hit there either (CtrRenderer_row0HitsBottom).
M0B_RULE bool m0bRuleBottomInkPlaced(const ComposeResolved* res, uint32_t placed, const float* bounds,
                                    float viewX, float viewY, float cx, float cy) {
    if (!(cx > 0.0f && cy > 0.0f)) return false;
    float x0 = (bounds[0] - viewX) / cx, y0 = (bounds[1] - viewY) / cy, x1 = (bounds[2] - viewX) / cx, y1 = (bounds[3] - viewY) / cy;
    uint32_t count = res->count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res->count;
    for (uint32_t k = 0; count > k; k++) {
        if ((placed & (1u << k)) == 0) continue;
        const ComposePiece* p = &res->pieces[k];
        if (p->panel != COMPOSE_PANEL_BOTTOM || p->op != COMPOSE_OP_TRANSLATE) continue;
        const ComposeRect* c = &p->clipRect;
        if (c->x0 >= c->x1 || c->y0 >= c->y1) continue;
        if (x1 + p->dx > (float) c->x0 && (float) c->x1 > x0 + p->dx && y1 + p->dy > (float) c->y0 && (float) c->y1 > y0 + p->dy) return true;
    }
    return false;
}
M0B_RULE bool m0bRuleBottomInk(const ComposeResolved* res, const float* bounds, float viewX, float viewY, float cx, float cy) {
    return m0bRuleBottomInkPlaced(res, UINT32_MAX, bounds, viewX, viewY, cx, cy);
}

// The attack-turn boundary (z_battlesplit.c's bsPickGlobal of global.mnfight: 2 is the enemy's attack) is read before
// each executed Step's Draw. Entry clears every record. End carries samples from the preceding Step. A value the
// game does not have (-1) is no boundary the adapter knows (COMPOSE_MOTION_NO_TURN for every tracked draw).
M0B_RULE bool m0bRuleExcTurn(int32_t was, int32_t now) {
    return was != now && (was == 2 || now == 2);
}

// M1: the sample is taken once per executed Step, after the Step and
// before its Draw, for every live tracked generation, from the instance's own state and never from a draw (a Step in
// which it draws nothing would be a gap, and a gap ends an excursion). The ink an instance draws is known outside its
// draw only when it draws itself as the default draw does (Renderer_drawSelf: its sprite at its image, place, scale and
// angle): an object with a Draw event of its own or inherited draws what its code says. So a tracked site object
// composes only when its instances are one game object's (`owner`), that object has no draw rows of the pack's
// (`sited`: its draws' site is a call's, not the instance's) and no Draw event, and its motion kind has a source
// outside the draw: INSTANCE (the instance's room y) and SPRITE (the default draw's box). LINE (a stroke's ends) and
// SKULL (a skull's own sprite before its beam) are their Draw event's alone. Anything else: the adapter refuses the
// interval, by this reason (M0B_MOTION_REFUSED).
// Two exceptions, by name (`drawSelf`): an object whose Draw event the adapter knows draws, first, its own sprite exactly
// where the sweep's box says. For INSTANCE (m0bRuleDrawSelf) nothing is drawn above that box's top after it: the sweep
// samples that sprite (m0bExcSweep: the box at scale 1, angle 0), and every draw of the Step is held to it
// (m0bRuleExcOther): the sprite's own call must come first with the sample's ink top (M0B_SWEEP_DIFFERS otherwise), and
// each later call of the instance must be ACTUAL and not rise above that top (M0B_DRAW_UNPROVED otherwise). For SKULL
// (m0bRuleDrawSkull) the sprite is the default draw's (the box at the instance's own scale and angle) and is the
// sample, as the composer asks ("before either skull or beam draws"); the beam after it is resolved by its own
// geometry with the skull's excursion, wherever it reaches, so it is held only to the skull's call coming first with
// the sample's ink top. Either fault leaves that call no operand and ends the generation's history at the next sweep.
// `drawSelf`: the object is named for this kind.
enum { M0B_MOTION_OK, M0B_MOTION_NO_SOURCE, M0B_MOTION_NO_OWNER, M0B_MOTION_SITED, M0B_MOTION_OWN_DRAW, M0B_MOTION_FULL };
M0B_RULE uint32_t m0bRuleExcAdmits(uint32_t kind, bool owner, bool sited, bool drawEvent, bool drawSelf) {
    bool skull = kind == COMPOSE_MOTION_SKULL && drawEvent && drawSelf;
    if (kind != COMPOSE_MOTION_INSTANCE && kind != COMPOSE_MOTION_SPRITE && !skull) return M0B_MOTION_NO_SOURCE;
    if (!owner) return M0B_MOTION_NO_OWNER;
    if (sited) return M0B_MOTION_SITED;
    if (drawEvent && !(drawSelf && (kind == COMPOSE_MOTION_INSTANCE || skull))) return M0B_MOTION_OWN_DRAW;
    return M0B_MOTION_OK;
}

M0B_RULE bool m0bRuleNamed(const char* names, const char* name) {
    if (name == NULL) return false;
    for (const char* n = names; *n != '\0'; n += strlen(n) + 1) {
        if (strcmp(n, name) == 0) return true;
    }
    return false;
}

// The objects whose Draw event is that exception, each read from the game's own code
// (UNDERTALE 1.08 data.win; tools/compose/test_m0b_drawself.py reads it again, with the game data):
//   obj_plusbomb (G80's tracked bomb, INSTANCE; parent obj_metttestbulletparent, which has no Draw event):
//   gml_Object_obj_plusbomb_Draw_0 is draw_sprite(sprite_index, image_index, x, y), then, when side is 1 or 2, one
//   ossafe_fill_rectangle over rows y + 6 to y + 28 beside it. spr_plusbomb's frames are 24 x 30, stored whole
//   (origin 0, 0), so the sprite's box is rows y to y + 30 and the rectangle's top is under the sprite's. No code
//   writes its x, y, sprite_index or image_index between the Step and its Draw (its own Step writes x, before the
//   sweep), and its scale and angle do not matter (draw_sprite draws at 1 and 0, and so does the sweep's box).
// Any other object with a Draw event is refused as before.
#define M0B_DRAW_SELF_NAMES "obj_plusbomb\0"
M0B_RULE bool m0bRuleDrawSelf(const char* name) {
    return m0bRuleNamed(M0B_DRAW_SELF_NAMES, name);
}

// The skulls, read from the game's own code the same way (test_m0b_drawself.py):
//   obj_gasterblaster (G95's Gaster Blaster, SKULL; parent obj_sansbullet_parent, which has no Draw event):
//   gml_Object_obj_gasterblaster_Draw_0's first call, before it writes anything, is draw_sprite_ext(sprite_index,
//   image_index, x, y, image_xscale, image_yscale, image_angle, image_blend, image_alpha): the default draw's sprite
//   call. Only after it does the event move the blaster (x, y and image_angle toward idealx, idealy and idealrot;
//   image_index; speed) and draw its beam (draw_line_width strokes), so the next Step's sweep sees those writes. No
//   other Draw event and no script one can call writes a live blaster's x, y, sprite_index, image_index, scale or
//   angle, except obj_sansb_body's Draw at a blaster's make: instance_create(0, 0) or (640, 480), then its scale and
//   ideal place, before the new blaster's own Draw in that pass. The sweep has run by then, so the adapter samples such
//   a newborn at its first draw from that state (m0bExcNewborn), as a sweep after the Step would have.
#define M0B_DRAW_SKULL_NAMES "obj_gasterblaster\0"
M0B_RULE bool m0bRuleDrawSkull(const char* name) {
    return m0bRuleNamed(M0B_DRAW_SKULL_NAMES, name);
}
// Undying's spear has a kind-4 (instance y) sample. Draw submits its own rotated sprite at unit scale, then
// optionally the line whose offsets also feed the Step's collision_line. It changes no sprite geometry.
#define M0B_DRAW_SPEAR_NAMES "obj_spearbullet_follow\0"
M0B_RULE bool m0bRuleDrawSpear(const char* name) {
    return m0bRuleNamed(M0B_DRAW_SPEAR_NAMES, name);
}
enum { M0B_SELF_NONE, M0B_SELF_PLAIN, M0B_SELF_SKULL, M0B_SELF_SPEAR };
enum { M0B_LINE_PRESENT = 1, M0B_LINE_SPEAR };

// A drawSelf instance's call that is not its own sprite's (m0bExcBefore), against the Step's sample: OK when its own
// sprite was drawn this Step with the sample's top (`ownSeen`) and this call's ink is ACTUAL and not above that top;
// a skull's beam (`beam`) needs only `ownSeen`. Else the call's operand stands on nothing the sample proved: a fault
// (COMPOSE_MOTION_NO_GEOMETRY), by this reason.
enum { M0B_OTHER_OK, M0B_OTHER_BOX, M0B_OTHER_FIRST, M0B_OTHER_ABOVE, M0B_OTHER_LINE };
M0B_RULE uint32_t m0bRuleExcOther(bool actual, bool ownSeen, float top, float callTop, bool beam) {
    if (beam) return ownSeen ? M0B_OTHER_OK : M0B_OTHER_FIRST;
    if (!actual) return M0B_OTHER_BOX;
    if (!ownSeen) return M0B_OTHER_FIRST;
    if (!(callTop >= top)) return M0B_OTHER_ABOVE;
    return M0B_OTHER_OK;
}

// The sweep's sample of one live tracked instance (m0bExcSweep), from its default draw's box: `frame`, its sprite has
// a frame at its image (else the default draw draws nothing and there is no ink top); `nine`, the sprite is a nine-slice
// one drawn at a scale (no one sprite box); `actual`, `box` is that frame's ACTUAL bounds at the instance's place, scale
// and angle (m0bSpriteBox). The ink top is box[1]. INSTANCE: the instance's room y twice. SPRITE and SKULL (a named
// skull's own sprite, m0bRuleDrawSkull): the box's centre row twice (m0bRuleExcSample's rows for a sprite call of the
// instance's own sprite). Not OK: a gap of that reason.
// A lingering copy's take (CtrM0b_instanceDestroyed) of an object whose motion the interval tracks: the copy would
// carry no excursion input (the composer gives a copy none yet), so it is refused (M0B_LINGER_TRACKED).
M0B_RULE bool m0bRuleLingerTracked(bool excOn, bool tracked) {
    return excOn && tracked;
}

enum { M0B_SWEEP_OK, M0B_SWEEP_KIND, M0B_SWEEP_NO_FRAME, M0B_SWEEP_NINE, M0B_SWEEP_BOX, M0B_SWEEP_STORAGE, M0B_SWEEP_EDGE,
       M0B_SWEEP_TURN, M0B_SWEEP_REASONS };
M0B_RULE uint32_t m0bRuleExcSweep(uint32_t kind, bool frame, bool nine, bool actual, float instY, const float* box, float* top,
                                  float* motion) {
    if (kind != COMPOSE_MOTION_INSTANCE && kind != COMPOSE_MOTION_SPRITE && kind != COMPOSE_MOTION_SKULL) return M0B_SWEEP_KIND;
    if (!frame) return M0B_SWEEP_NO_FRAME;
    if (nine) return M0B_SWEEP_NINE;
    if (!actual) return M0B_SWEEP_BOX;
    *top = box[1];
    motion[0] = motion[1] = kind == COMPOSE_MOTION_INSTANCE ? instY : (box[1] + box[3]) * 0.5f;
    return M0B_SWEEP_OK;
}

// Who created an instance (compose.h): the creator Compose_siteObject is asked with is the object of the instance
// whose code runs at the create (`self` there), or COMPOSE_NO_OBJECT when none runs (a room's own instance, a
// struct's or the global scope's code). `runs`: an instance other than the new one is the running code's.
M0B_RULE uint32_t m0bRuleCreator(bool runs, int32_t object) {
    return runs && object >= 0 && COMPOSE_MAX_OBJECTS > object ? (uint32_t) object : COMPOSE_NO_OBJECT;
}

// What the instance keeps of it (creatorObject: the creator plus 1, 0 for none), and the creator an instance_change
// asks again with.
M0B_RULE uint32_t m0bRuleCreatorKept(uint32_t creator) {
    return COMPOSE_MAX_OBJECTS > creator ? creator + 1u : 0u;
}

M0B_RULE uint32_t m0bRuleCreatorOf(uint32_t kept) {
    return kept != 0 && COMPOSE_MAX_OBJECTS >= kept ? kept - 1u : COMPOSE_NO_OBJECT;
}

// Whether an instance_change asks the composer again: the instance was asked before (its answer was for the object
// it had), or its new object is one a row scopes by its creator (an instance made as any other object was not asked
// at its create; it kept its creator there).
M0B_RULE bool m0bRuleChangeAsks(bool asked, bool scoped) {
    return asked || scoped;
}

// What the instance keeps of the composer's answer (siteObject): the site object, or 0 when the answer is the
// object itself (every pair no declaration names). And the object its draws and its lingering copy pass.
M0B_RULE uint32_t m0bRuleSiteKept(uint32_t site, uint32_t object) {
    return site != object && site != 0 && COMPOSE_NO_OBJECT > site ? site : 0u;
}

M0B_RULE uint32_t m0bRuleSiteOf(uint32_t kept, uint32_t object) {
    return kept != 0 ? kept : object;
}

// A draw of an object the pack has draw rows for (compose.h, "Which call of an event drew"): which of the composer's
// three questions the adapter asks for it.
//   has      some event's code runs and the VM's state gave its call (z_composeevent.h, ComposeEvent_site)
//   call     that address is after a call instruction of the event's own bytecode (ComposeEvent_siteIsCall)
//   front    the function bound to that event's entry now is a front and not its generated one (vm.c,
//            VM_aotIsFront): native code, whose draws leave whatever address an earlier call left
// NONE: no event's code leads to the draw: Compose_drawSite with COMPOSE_CODE_NONE. CALL: the call is known:
// Compose_drawSite with the entry and the address. ENTRY: the entry is known and the call is not (a front, or an
// address after no call): Compose_drawSiteEntry with the entry alone, the same key without the address. An address
// that passes the guard under a front is an earlier call's, so `front` goes before `call`.
enum { M0B_DRAW_NONE = 0, M0B_DRAW_CALL = 1, M0B_DRAW_ENTRY = 2 };
M0B_RULE uint32_t m0bRuleDrawSite(bool has, bool call, bool front) {
    if (!has) return M0B_DRAW_NONE;
    return call && !front ? M0B_DRAW_CALL : M0B_DRAW_ENTRY;
}

// A pack's number in the log (FNV-1a, 32 bits): which pack a run opened, whatever it was opened from.
M0B_RULE uint32_t m0bRuleFnv(const uint8_t* bytes, uint32_t size) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; size > i; i++) h = (h ^ bytes[i]) * 16777619u;
    return h;
}

// The data's variables as the adapter reads them (data_win.h, Variable): `count` rows of `stride` bytes from `rows`,
// each with its name, id and scope at those offsets.
typedef struct {
    const uint8_t* rows;
    uint32_t count, stride;
    uint32_t nameAt, idAt, typeAt;
} M0bVarRows;

M0B_RULE const char* m0bRuleVarName(const M0bVarRows* r, uint32_t k) {
    return *(const char* const*) (const void*) (r->rows + (size_t) k * r->stride + r->nameAt);
}
M0B_RULE int32_t m0bRuleVarInt(const M0bVarRows* r, uint32_t k, uint32_t at) {
    return *(const int32_t*) (const void*) (r->rows + (size_t) k * r->stride + at);
}

// A name's entries in the data, in row order, by the rule every row is read with: whether any scope has one (the
// result), and of `scope`'s the count of distinct ids (an id that differs from the one before it counts again) and
// the last id, for m0bRuleScoped. A row with no name or a negative id is no entry.
M0B_RULE bool m0bRuleVarFind(const M0bVarRows* r, const char* name, int32_t scope, uint32_t* entries, int32_t* found) {
    bool named = false;
    uint32_t e = 0;
    int32_t f = -1;
    for (uint32_t k = 0; r->count > k; k++) {
        const char* n = m0bRuleVarName(r, k);
        int32_t id = m0bRuleVarInt(r, k, r->idAt);
        if (0 > id || n == NULL || strcmp(n, name) != 0) continue;
        named = true;
        if (m0bRuleVarInt(r, k, r->typeAt) != scope) continue;
        if (e == 0 || id != f) e++;
        f = id;
    }
    *entries = e;
    *found = f;
    return named;
}

// What m0bRuleVarFind gives a name in each of the two scopes a probe reads ([0] the global one, [1] the instance
// one), made for a known list of names in one pass over the rows. `entries` stops at 65535 (two is already a fault).
// `builtin` is the caller's.
typedef struct {
    const char* name;
    int32_t found[2];
    uint16_t entries[2];
    int16_t builtin;
    uint8_t named;
} M0bVarKnown;

static int m0bRuleNameOrder(const void* a, const void* b) {
    return strcmp(*(const char* const*) a, *(const char* const*) b);
}

// The names sorted, each once: their count.
M0B_RULE uint32_t m0bRuleVarSort(const char** names, uint32_t count) {
    if (count == 0) return 0;
    qsort(names, count, sizeof(*names), m0bRuleNameOrder);
    uint32_t kept = 1;
    for (uint32_t i = 1; count > i; i++) {
        if (strcmp(names[i], names[kept - 1]) != 0) names[kept++] = names[i];
    }
    return kept;
}

// A name's place in its hash set (FNV-1a, 32 bits, over its bytes).
M0B_RULE uint32_t m0bRuleNameHash(const char* name) {
    uint32_t h = 2166136261u;
    for (const uint8_t* p = (const uint8_t*) name; *p != 0; p++) h = (h ^ *p) * 16777619u;
    return h;
}

// Every known name's entries (`known`: sorted, each name once, `names` of them, each row's name set and the rest
// anything), in ONE pass over the rows: each row's name is looked up in a hash set of the known names, made for the
// pass and freed after it, and a row of a known name is taken as m0bRuleVarFind takes it. False, and the rows as they
// were, when there is no room for the set or too many names for it.
M0B_RULE bool m0bRuleVarKnow(const M0bVarRows* r, M0bVarKnown* known, uint32_t names, int32_t globalScope, int32_t selfScope) {
    if (names > 0x7FFFu) return false;
    uint32_t slots = 2;
    while (names * 2u > slots) slots *= 2u;
    uint16_t* set = (uint16_t*) calloc(slots, sizeof(uint16_t)); // a name's index + 1; 0: empty
    if (set == NULL) return false;
    for (uint32_t i = 0; names > i; i++) {
        known[i].found[0] = known[i].found[1] = -1;
        known[i].entries[0] = known[i].entries[1] = 0;
        known[i].named = 0;
        uint32_t s = m0bRuleNameHash(known[i].name) & (slots - 1u);
        while (set[s] != 0) s = (s + 1u) & (slots - 1u);
        set[s] = (uint16_t) (i + 1u);
    }
    for (uint32_t k = 0; r->count > k; k++) {
        const char* n = m0bRuleVarName(r, k);
        int32_t id = m0bRuleVarInt(r, k, r->idAt);
        if (0 > id || n == NULL) continue;
        uint32_t s = m0bRuleNameHash(n) & (slots - 1u);
        M0bVarKnown* hit = NULL;
        for (; set[s] != 0; s = (s + 1u) & (slots - 1u)) {
            if (strcmp(known[set[s] - 1u].name, n) == 0) {
                hit = &known[set[s] - 1u];
                break;
            }
        }
        if (hit == NULL) continue;
        hit->named = 1;
        int32_t type = m0bRuleVarInt(r, k, r->typeAt);
        uint32_t at = type == globalScope ? 0u : type == selfScope ? 1u : 2u;
        if (at == 2u) continue;
        if ((hit->entries[at] == 0 || id != hit->found[at]) && hit->entries[at] != 0xFFFFu) hit->entries[at]++;
        hit->found[at] = id;
    }
    free(set);
    return true;
}

// A name's row in `known` (sorted, each name once), or NULL.
M0B_RULE const M0bVarKnown* m0bRuleVarAt(const M0bVarKnown* known, uint32_t names, const char* name) {
    uint32_t lo = 0, hi = names;
    while (hi > lo) {
        uint32_t mid = lo + (hi - lo) / 2u;
        int c = strcmp(known[mid].name, name);
        if (c == 0) return &known[mid];
        if (0 > c) lo = mid + 1u;
        else hi = mid;
    }
    return NULL;
}

// What the console's sampler reads on this tree, whatever is drawn: every kind there is (a PRESS by the runner's
// hook after Begin Step), and of the NAMED ones those the adapter provides (`named`). The probes arm stands in
// for the rest, and compare mode, which draws nothing by an answer, takes an interval of these.
M0B_RULE bool m0bRuleSampler(uint32_t kind, bool named) {
    return COMPOSE_PROBE_KINDS > kind && (kind != COMPOSE_PROBE_NAMED || named);
}

// A COUNT probe over its set, one object at a time: `live` is what the sampler found of that object, and the
// answer is whether the next object is still asked. A plain probe sums every object's live instances. One with
// COMPOSE_COUNT_ANY in its anchor is read by its pack only as "is any of them live" (compose_pack.h), so the
// sampler looks no further than one live instance: `live` is 1 or 0 there, the value is 1 at the first object
// that has one, and no object after it is asked.
M0B_RULE bool m0bRuleCountAny(uint32_t anchor) {
    return (anchor & COMPOSE_COUNT_ANY) != 0;
}

M0B_RULE bool m0bRuleCountNext(uint32_t anchor, uint32_t live, uint32_t* count) {
    if (!m0bRuleCountAny(anchor)) {
        *count += live;
        return true;
    }
    *count = live != 0 ? 1u : 0u;
    return live == 0;
}

// The element a GLOBAL or VAR probe reads: its own index, or the value its index probe has in this pass when that is
// a whole number from 0 up. -1: the variable is no array. -2: no element (the index probe was not sampled in this
// pass, or holds no such number), which is NO_INDEX.
M0B_RULE int32_t m0bRuleElement(uint32_t indexProbe, int32_t index, uint64_t have, const float* value) {
    if (indexProbe == COMPOSE_NO_INDEX_PROBE) return index >= 0 ? index : -1;
    if (indexProbe >= COMPOSE_MAX_PROBES || (have >> indexProbe & 1u) == 0) return -2;
    float v = value[indexProbe];
    if (!(v >= 0.0f) || v >= 2147483520.0f || (float) (int32_t) v != v) return -2;
    return (int32_t) v;
}

// What a variable holds, as far as a probe asks.
enum { M0B_V_NUMBER = 0, M0B_V_UNDEFINED = 1, M0B_V_ARRAY = 2, M0B_V_OTHER = 3 };

// A GLOBAL's or VAR's status from what the variable holds (`whole`) and, when an element of it was named and it is an
// array, what that element holds (`part`; an element the array does not have is undefined). A variable never set is
// UNDEFINED whether or not an element was named; a number where an element was named, an array where none was, and
// anything that is no number are NOT_NUMBER.
M0B_RULE uint32_t m0bRuleVarStatus(uint32_t whole, int32_t element, uint32_t part) {
    uint32_t c = whole;
    if (element >= 0 && whole != M0B_V_UNDEFINED) {
        if (whole != M0B_V_ARRAY) return M0B_S_NOT_NUMBER;
        c = part;
    }
    return c == M0B_V_NUMBER ? M0B_S_SAMPLED : c == M0B_V_UNDEFINED ? M0B_S_UNDEFINED : M0B_S_NOT_NUMBER;
}

// A read's place in the frame's probes: a sample is there with its value (and its instance's id); a fault is said
// once, by the first slot that has one; anything else leaves the slot not sampled.
M0B_RULE void m0bRuleRecord(ComposeProbes* p, uint32_t slot, uint32_t status, float value, uint32_t instance) {
    if (slot >= COMPOSE_MAX_PROBES) return;
    if (status == M0B_S_SAMPLED) {
        p->value[slot] = value;
        p->instance[slot] = instance;
        p->have |= (uint64_t) 1 << slot;
    } else if (m0bRuleFault(status) && p->fault == 0) {
        p->fault = 1u + slot;
    }
}

// ===[ A1: the composer's pieces are the placement (compose_m0b = 9) ]===
// A draw's pieces go to a backend through the place-a-piece interface (source/ctr_place_piece.h), each in order.
// Backend 1 is the existing route's plumbing and nothing more: a layer, that route's move of an arena draw up by the
// frame's lift, its row cut on the arena layer, its present. It draws a piece only when what that plumbing shows of
// the call is exactly what the piece says, and refuses any other with a reason: the interval then ends on the
// existing route. Nothing is approximated.

// A frame's start as the interface gives it to a backend (ctr_place_piece.h CtrPlaceFrame): the frame's number in its
// interval, the producer and its group answer, and the PC rows the interval's group target holds (Compose_groupRows,
// asked once at the admission: `groupRows` 0, 0 with no group plane). Every field by its name.
M0B_RULE CtrPlaceFrame m0bRuleBegin(uint32_t epoch, void* producer,
                                    uint32_t (*groupPieces)(void*, uint32_t, const int16_t*, CtrPlacePiece*, int16_t*),
                                    const int32_t groupRows[2]) {
    CtrPlaceFrame f = { .epoch = epoch, .producer = producer, .groupPieces = groupPieces, .groupRows = { groupRows[0], groupRows[1] } };
    return f;
}

// The composer's piece as the interface's. A fill's colour is the adapter's to add (the call's, or its one texel).
M0B_RULE void m0bRulePiece(const ComposePiece* p, CtrPlacePiece* out) {
    bool group = p->panel == COMPOSE_PANEL_GROUP;
    out->panel = group ? (uint8_t) CTR_PLACE_GROUP : p->panel;
    out->op = p->op == COMPOSE_OP_FILL ? (uint8_t) CTR_PLACE_FILL : p->op == COMPOSE_OP_PASS ? (uint8_t) CTR_PLACE_PASS : (uint8_t) CTR_PLACE_TRANSLATE;
    out->alpha = group ? 255 : p->alpha;
    out->group = group ? p->alpha : 0; // a GROUP piece's `alpha` is its run's channel mask
    out->flags = (uint8_t) (((p->flags & COMPOSE_PIECE_UNCULLED) != 0 ? CTR_PLACE_MUST_CLIP : 0u) |
                            ((p->flags & COMPOSE_PIECE_WIDE_ROW) != 0 ? CTR_PLACE_WIDE_ROW : 0u));
    out->fillKind = CTR_PLACE_FILL_COLOR;
    out->key[0] = p->placement;
    out->key[1] = p->copy;
    out->clip[0] = p->clipRect.x0;
    out->clip[1] = p->clipRect.y0;
    out->clip[2] = p->clipRect.x1;
    out->clip[3] = p->clipRect.y1;
    out->m[0] = 1.0f;
    out->m[1] = 0.0f;
    out->m[2] = 0.0f;
    out->m[3] = (p->flags & COMPOSE_PIECE_SEAM_MIRROR) != 0 ? -1.0f : 1.0f;
    out->m[4] = p->dx;
    out->m[5] = p->dy;
    out->fillColor = 0;
    out->fillAlpha = 0.0f;
    out->fillItem = -1;
    out->fillU = out->fillV = 0.0f;
}

// One draw of a REPEAT piece (compose.h COMPOSE_PIECE_REPEAT, Compose_repeatCopies): the call on
// the piece's panel at the piece's dx and the copy's dy, showing only its PC rows [pc0, pc1), inside the piece's clip.
// A call's PC row r lands on panel row r + dy, so at a whole-row dy those rows are the panel rows [pc0 + dy, pc1 + dy)
// and the clip, cut to them, says the copy exactly. The interface's piece is the piece's own (m0bRulePiece) with
// that clip and dy, MUST_CLIP (the clip, not the call's bounds, keeps the copies apart: they are disjoint, so the
// call still blends each pixel once) and no batch key (the copies of one piece differ in their clip and offset).
// False, and nothing to draw: a piece that is not a translated piece on a panel, a dy that is not a whole number of
// rows (its PC rows are no panel rows), or a copy that shows no row of the clip (Compose_repeatCopies lists none).
M0B_RULE bool m0bRuleRepeatCopy(const ComposePiece* p, const ComposeRepeatCopy* c, CtrPlacePiece* out) {
    m0bRulePiece(p, out);
    if ((p->flags & COMPOSE_PIECE_REPEAT) == 0 || p->op != COMPOSE_OP_TRANSLATE) return false;
    if (p->panel != COMPOSE_PANEL_TOP && p->panel != COMPOSE_PANEL_BOTTOM) return false;
    if (!(c->dy >= -4096.0f && 4096.0f >= c->dy) || c->dy != (float) (int32_t) c->dy) return false;
    int32_t dy = (int32_t) c->dy, y0 = (int32_t) c->pc0 + dy, y1 = (int32_t) c->pc1 + dy;
    if (y0 < (int32_t) out->clip[1]) y0 = out->clip[1];
    if (y1 > (int32_t) out->clip[3]) y1 = out->clip[3];
    if (y0 >= y1) return false;
    out->clip[1] = (int16_t) y0;
    out->clip[3] = (int16_t) y1;
    out->m[5] = c->dy;
    out->flags |= (uint8_t) CTR_PLACE_MUST_CLIP;
    out->key[0] = 0xFF;
    out->key[1] = 0;
    return true;
}

// Why a draw cannot be drawn copy by copy, said before its copies are asked (the adapter's m0bRepeatRefusal asks them
// after), or NULL; `at`: the piece the refusal names. First, a draw in which the composer refused a REPEAT piece
// (COMPOSE_WRITE_REFUSED: its bounds are not ACTUAL, so the rows its copies show are not known; the piece is not in the
// answer, PC's image has rows no panel shows, and the draw is CULLED when no piece is left): refused whole, whatever
// pieces it has, none included, so it is never drawn in part nor counted as placed.
// Then, for a REPEAT piece in the answer, a call that is made once (a primitive: its
// vertices reach the GPU once), a resolver that extends (its geometry is made once a piece) and a draw backend 1's route
// entry makes itself (it draws once).
M0B_RULE const char* m0bRuleRepeatWhy(const ComposeResolved* res, bool primitive, bool extends, bool routeEntry, uint32_t* at) {
    *at = 0;
    if ((res->writes & COMPOSE_WRITE_REFUSED) != 0) return "the composer refused it: the draw's bounds are not the call's";
    uint32_t count = res->count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res->count;
    for (uint32_t k = 0; count > k; k++) {
        if ((res->pieces[k].flags & COMPOSE_PIECE_REPEAT) == 0) continue;
        *at = k;
        if (primitive) return "a call made once";
        if (extends) return "a resolver that extends";
        if (routeEntry) return "the route's entry draws it";
        return NULL;
    }
    return NULL;
}

// The existing route's frame as backend 1 draws on it: the present shows the top layer's rows [0, band) at the top
// panel's rows from topDy, columns 40 to 360, and the arena layer whole on the bottom panel; an arena draw is where
// the game put it, or moved up by `lift` rows (0: the frame has no such move).
typedef struct {
    int16_t topDy, band, lift;
} M0bB1Frame;

// What backend 1 does for a piece it draws.
typedef struct {
    uint8_t layer; // M0B_L_TOP or M0B_L_ARENA; M0B_L_NONE: no layer of the route's (a PASS: as the game asked)
    uint8_t moved; // an arena draw moved up by the lift
    int16_t cut;   // the arena layer's row cut for this call (its rows from `cut` on are drawn), 0 none
} M0bB1Do;

// Whether the call has ink in the panel pixels [a, b) of one axis: 0 none, 1 some or not known to be none. `lo`
// and `hi`: the ink's bounds on that axis in panel pixels, each when `known` has its bit (1 lo, 2 hi). An empty span
// has none.
M0B_RULE uint32_t m0bRuleB1Span(uint32_t known, float lo, float hi, int32_t a, int32_t b) {
    if (a >= b) return 0;
    return ((known & 2u) != 0 && (float) a >= hi) || ((known & 1u) != 0 && lo >= (float) b) ? 0u : 1u;
}

// One axis: the plumbing shows the panel pixels [s0, s1) of the call, the piece says [c0, c1). The same picture when
// the call has no ink where the two differ. 0 the same; 1 not.
M0B_RULE uint32_t m0bRuleB1Axis(uint32_t known, float lo, float hi, int32_t s0, int32_t s1, int32_t c0, int32_t c1) {
    return m0bRuleB1Span(known, lo, hi, c0 > s0 ? s0 : c0, c0 > s0 ? c0 : s0) |
           m0bRuleB1Span(known, lo, hi, c1 > s1 ? s1 : c1, c1 > s1 ? c1 : s1);
}

// Backend 1's answer for piece `index` of a draw: CTR_PLACE_EMIT with *out, or the reason it refuses. The ink test
// is the only use of the draw's bounds, and only of the sides that bound the ink (CtrPlaceDraw.ink).
M0B_RULE uint32_t m0bRuleB1(const M0bB1Frame* f, const CtrPlaceDraw* d, uint32_t index, const CtrPlacePiece* p, M0bB1Do* out) {
    out->layer = M0B_L_NONE;
    out->moved = 0;
    out->cut = 0;
    if (d->once != 0 && index != 0) return CTR_PLACE_NO_REPLAY;
    if (p->op == CTR_PLACE_PASS) return CTR_PLACE_EMIT;
    if (p->panel == CTR_PLACE_GROUP || p->group != 0) return CTR_PLACE_NO_GROUP;
    if (p->op == CTR_PLACE_FILL) return CTR_PLACE_NO_FILL;
    if (p->op != CTR_PLACE_TRANSLATE || (p->panel != CTR_PLACE_TOP && p->panel != CTR_PLACE_BOTTOM)) return CTR_PLACE_NO_OP;
    if (p->m[0] != 1.0f || p->m[1] != 0.0f || p->m[2] != 0.0f || p->m[3] != 1.0f) return CTR_PLACE_NO_TRANSFORM;
    if (p->alpha != 255) return CTR_PLACE_NO_ALPHA;
    bool top = p->panel == CTR_PLACE_TOP;
    uint32_t kx = (d->ink & 1u) | (d->ink >> 1 & 2u), ky = (d->ink >> 1 & 1u) | (d->ink >> 2 & 2u); // lo and hi known
    float dx = p->m[4], dy = p->m[5];
    if (dx != (top ? 40.0f : 0.0f)) return CTR_PLACE_NO_X;
    // The piece's clip inside its panel: no pixel is outside.
    int32_t w = top ? 400 : 320;
    int32_t c0 = p->clip[0] > 0 ? p->clip[0] : 0, c1 = p->clip[1] > 0 ? p->clip[1] : 0;
    int32_t c2 = w > p->clip[2] ? p->clip[2] : w, c3 = 240 > p->clip[3] ? p->clip[3] : 240;
    float x0 = d->bounds[0] + dx, x1 = d->bounds[2] + dx, y0 = d->bounds[1] + dy, y1 = d->bounds[3] + dy;
    uint32_t differs;
    if (top) {
        if (dy != (float) f->topDy) return CTR_PLACE_NO_Y;
        differs = m0bRuleB1Axis(kx, x0, x1, 40, 360, c0, c2) | m0bRuleB1Axis(ky, y0, y1, f->topDy, f->topDy + f->band, c1, c3);
        out->layer = M0B_L_TOP;
    } else {
        if (dy != 0.0f && (0 >= f->lift || dy != (float) -f->lift)) return CTR_PLACE_NO_Y;
        // The piece's first row: the route's row cut when the call has, or may have, ink above it.
        int32_t cut = m0bRuleB1Span(ky, y0, y1, 0, c1) != 0 ? c1 : 0;
        differs = m0bRuleB1Axis(kx, x0, x1, 0, 320, c0, c2) | m0bRuleB1Span(ky, y0, y1, c3, 240);
        out->layer = M0B_L_ARENA;
        out->moved = dy != 0.0f;
        out->cut = (int16_t) cut;
    }
    if (differs != 0) return d->ink == 15u ? CTR_PLACE_NO_CLIP : CTR_PLACE_NO_INK;
    return CTR_PLACE_EMIT;
}

// A call's draw alpha for the backend (CtrPlaceDraw.alpha): the alpha byte the renderer's makeColor makes of it
// (ctr_renderer.c: 0 at or under 0, 255 at or over 1, else alpha x 255 rounded), and 255 for one that is no number,
// where makeColor's byte is not defined: nothing then says the call draws nothing (fail closed). The test for that is
// by the bits, so no float option can take it away.
M0B_RULE uint8_t m0bRuleDrawAlpha(float alpha) {
    union {
        float f;
        uint32_t u;
    } b = { alpha };
    if ((b.u & 0x7FFFFFFFu) > 0x7F800000u) return 255u;
    if (0.0f >= alpha) return 0u;
    if (alpha >= 1.0f) return 255u;
    return (uint8_t) (alpha * 255.0f + 0.5f);
}
// The largest of a call's `count` corner alphas, each as m0bRuleDrawAlpha has it: 0 only when every corner's is 0, and
// 255 for a call with none given.
M0B_RULE uint8_t m0bRuleDrawAlphaMost(const float* alpha, uint32_t count) {
    if (count == 0) return 255u;
    uint8_t most = 0;
    for (uint32_t k = 0; count > k; k++) {
        uint8_t a = m0bRuleDrawAlpha(alpha[k]);
        if (a > most) most = a;
    }
    return most;
}
// The producer's word for the alpha it has for a draw (zero-initialised: 0 is "not known"): 0x100 | the byte.
#define M0B_ALPHA_KNOWN 0x100u
M0B_RULE uint8_t m0bRuleDrawAlphaOf(uint32_t word) {
    return (word & M0B_ALPHA_KNOWN) != 0 ? (uint8_t) word : 255u;
}

#ifdef CTR_PLACE_PANEL_WIDE
// A rule kept out of its callers' lines, one copy they call: the adapter gives it its own section; a host test takes it
// as it is.
#ifndef M0B_RULE_OUT
#define M0B_RULE_OUT static __attribute__((noinline))
#endif
// PANEL_WIDE (ctr_place_piece.h, the seam's word; dpWide in ctr_drawpath.inc):
// the draw path draws a top piece's side columns too (on the layer's spare columns, shown by its present)
// for a move it carries by the viewport's corner: whole pixels, the identity, alpha 255 (dpKind's DP_MOVE), a draw made
// more than once (a once draw's later pieces are replays, whose target holds no side columns; m0bRuleB2Top cannot see
// the piece's index, so every piece of a once draw is left out), and no side of the clip past the moved PC view
// [mx, mx + 320) x [my, my + 240) where the ink is not known to end inside it (dpWhereAt's dpOutOf: the PC view holds
// nothing more to show there). The clip's rows as dpWhereAt reads them, inside the panel's 240. True: the piece is
// drawn whole. Out of line: the five callers' copies cost 1,800 B of late text inlined.
// A piece of the declared reaction row (CTR_PLACE_WIDE_ROW: the moved blast row, its end tiles' copies too) is
// drawn whole at alpha 255 of a draw made more than once whatever its move: dpWide draws its side columns under the
// projection, and the backend answers its capacity, target and projection before the draw's first piece (dpDrawCan).
M0B_RULE_OUT bool m0bRuleB2Wide(const CtrPlaceDraw* d, const CtrPlacePiece* p, int32_t c0, int32_t c2) {
    float mx = p->m[4], my = p->m[5];
    if (p->alpha != 255 || d->once != 0) return false;
    if ((p->flags & CTR_PLACE_WIDE_ROW) != 0) return true;
    if ((float) (int32_t) mx != mx || (float) (int32_t) my != my) return false;
    uint32_t k = d->ink;
    int32_t c1 = p->clip[1] > 0 ? p->clip[1] : 0, c3 = 240 > p->clip[3] ? p->clip[3] : 240;
    bool out = ((float) c0 < mx && !((k & 1u) != 0 && d->bounds[0] + mx >= mx)) ||
               ((float) c1 < my && !((k & 2u) != 0 && d->bounds[1] + my >= my)) ||
               ((float) c2 > mx + 320.0f && !((k & 4u) != 0 && mx + 320.0f >= d->bounds[2] + mx)) ||
               ((float) c3 > my + 240.0f && !((k & 8u) != 0 && my + 240.0f >= d->bounds[3] + my));
    return !out;
}
#endif

// Backend 2's top panel at this stage (the draw path): the application surface, 320 columns placed at
// panel column 40, so of a top piece's clip only the panel columns [40, 360) are shown. A piece whose clip reaches past
// them (COMPOSE_TEMPLATE_PANEL_WIDE: x 0 to 400) where the call has, or may have, ink would
// lose those pixels, and the draw path clamps it without a refusal. The adapter refuses it before the draw begins, as
// backend 1 does (m0bRuleB1): NO_CLIP when the draw's ink is bounded on every side, NO_INK otherwise (the
// adapter's half; drawing those columns is the draw path's). The ink's columns are the draw's
// bounds moved by the piece when the piece only moves the call; under any other transform, or a fill, they are not
// known. CTR_PLACE_EMIT: the piece loses nothing. Under CTR_PLACE_PANEL_WIDE a piece the draw path draws whole, its
// side columns too (m0bRuleB2Wide), is emitted.
M0B_RULE uint32_t m0bRuleB2Top(const CtrPlaceDraw* d, const CtrPlacePiece* p) {
    if (p->op == CTR_PLACE_PASS || p->panel != CTR_PLACE_TOP) return CTR_PLACE_EMIT;
    int32_t c0 = p->clip[0] > 0 ? p->clip[0] : 0, c2 = 400 > p->clip[2] ? p->clip[2] : 400;
    if (c0 >= 40 && 360 >= c2) return CTR_PLACE_EMIT;
    bool moves = p->op == CTR_PLACE_TRANSLATE && p->m[0] == 1.0f && p->m[1] == 0.0f && p->m[2] == 0.0f && p->m[3] == 1.0f;
    uint32_t kx = moves ? (d->ink & 1u) | (d->ink >> 1 & 2u) : 0u;
    float x0 = d->bounds[0] + p->m[4], x1 = d->bounds[2] + p->m[4];
    if ((m0bRuleB1Span(kx, x0, x1, c0, 40) | m0bRuleB1Span(kx, x0, x1, 360, c2)) == 0) return CTR_PLACE_EMIT;
#ifdef CTR_PLACE_PANEL_WIDE
    if (moves && m0bRuleB2Wide(d, p, c0, c2)) return CTR_PLACE_EMIT;
#endif
    return moves && d->ink == 15u ? CTR_PLACE_NO_CLIP : CTR_PLACE_NO_INK;
}

// A frame's piece list as one number, for a compare of two lists that must be equal (a console's against a host
// preview's of the same record): FNV-1a 32 over, for each piece in order, its panel, op and alpha (a byte each), its
// dx and dy (binary32, low byte first) and its clip's x0, y0, x1, y1 (16 bits each, low byte first). Start from
// M0B_LIST_START.
#define M0B_LIST_START 2166136261u
M0B_RULE uint32_t m0bRuleListByte(uint32_t h, uint32_t byte) {
    return (h ^ (byte & 0xFFu)) * 16777619u;
}
M0B_RULE uint32_t m0bRuleListWord(uint32_t h, uint32_t word, uint32_t bytes) {
    for (uint32_t k = 0; bytes > k; k++) h = m0bRuleListByte(h, word >> (8u * k));
    return h;
}
M0B_RULE uint32_t m0bRuleList(uint32_t h, const ComposePiece* p) {
    union {
        float f;
        uint32_t u;
    } x, y;
    x.f = p->dx;
    y.f = p->dy;
    h = m0bRuleListByte(h, p->panel);
    h = m0bRuleListByte(h, p->op);
    h = m0bRuleListByte(h, p->alpha);
    h = m0bRuleListWord(h, x.u, 4);
    h = m0bRuleListWord(h, y.u, 4);
    h = m0bRuleListWord(h, (uint16_t) p->clipRect.x0, 2);
    h = m0bRuleListWord(h, (uint16_t) p->clipRect.y0, 2);
    h = m0bRuleListWord(h, (uint16_t) p->clipRect.x1, 2);
    return m0bRuleListWord(h, (uint16_t) p->clipRect.y1, 2);
}

// A text call's first and last ink rows (room units), as the renderer's own string test bounds them (drawTextImpl's
// box, which it drops a whole string by): the lines' tops from the alignment's offset less the font's ascender offset,
// a stride apart, and the tallest glyph under the last; `slack` more each way, for the renderer's move of a line onto
// its pixel grid after that test (a surface pixel at most: the caller gives two native pixels). For a font that is
// not a sprite's, a text that is not turned, and a scale over 0 (the call's times the font's): false otherwise, and
// nothing is known.
M0B_RULE bool m0bRuleTextRows(float y, int32_t lines, float stride, float ascender, float tallest, int32_t valign, float scale, bool spriteFont,
                              float angle, float slack, float* top, float* bottom) {
    if (spriteFont || angle != 0.0f || !(scale > 0.0f) || 1 > lines) return false;
    float total = (float) lines * stride;
    float first = (valign == 1 ? -total / 2.0f : valign == 2 ? -total : 0.0f) - ascender;
    float last = first + (float) (lines - 1) * stride;
    *top = y + (first > last ? last : first) * scale - slack;
    *bottom = y + ((first > last ? first : last) + tallest) * scale + slack;
    return true;
}

// ---[ A resolver's extend (engine/src/compose/compose_extend.h) ]---
// The composer places an extending call (its pieces) and leaves the geometry to its caller. The adapter makes it
// before a piece's call reaches a backend, so every backend draws the same. The arithmetic is compose_extend.c's
// (its own flags); these say only which call takes which mode.

// The interval's resolvers that extend, a bit each: made at admission, asked at every placed draw.
#define M0B_EXTEND_WORDS ((COMPOSE_MAX_RESOLVERS + 31u) / 32u)
M0B_RULE void m0bRuleExtendMark(uint32_t* mask, uint32_t resolver, uint32_t extend) {
    if (extend != COMPOSE_EXTEND_NONE && COMPOSE_MAX_RESOLVERS > resolver) mask[resolver >> 5] |= 1u << (resolver & 31u);
}
M0B_RULE bool m0bRuleExtends(const uint32_t* mask, uint32_t resolver) {
    return COMPOSE_MAX_RESOLVERS > resolver && (mask[resolver >> 5] >> (resolver & 31u) & 1u) != 0;
}

// Whether an interval whose resolver asks for `extend` is drawn by the composer's answers in `mode`
// (compose_m0b): only where pieces are drawn (9), and only a mode this build makes geometry for. Compare mode (1)
// and the probes arm (8) draw nothing by an answer and take any.
M0B_RULE bool m0bRuleExtendAdmits(uint32_t mode, uint32_t extend) {
    if (extend == COMPOSE_EXTEND_NONE || mode == 1u || mode == 8u) return true;
    return mode == 9u && ComposeExtend_known(extend);
}

// A triangle call (x then y, three vertices, in `xy`) of a draw that extends by `mode`: the triangle to draw in its
// place, under every piece the same. True when it moved. A filled one only: an outline is three lines.
M0B_RULE bool m0bRuleExtendTriangle(uint32_t mode, bool outline, const ComposePiece* pieces, uint32_t count, float viewY, float cy,
                                    float* xy) {
    if (mode != COMPOSE_EXTEND_PANEL_BOTTOM || outline) return false;
    ComposeExtendView view = { viewY, cy };
    float target = 0.0f, out[6];
    if (count > COMPOSE_MAX_PIECES) count = COMPOSE_MAX_PIECES;
    if (!ComposeExtend_bottomTarget(pieces, count, &view, &target) || !ComposeExtend_panelBottom(xy, 3, &view, target, out)) return false;
    for (uint32_t i = 0; 6u > i; i++) xy[i] = out[i];
    return true;
}

// A sprite-part call of a draw that extends by `mode`: the copies one piece shows as well as the call's own part,
// to `out` (COMPOSE_EXTEND_REFLECT_MAX of them). None for a turned part.
M0B_RULE uint32_t m0bRuleExtendPart(uint32_t mode, float angle, const ComposeExtendPart* part, const ComposePiece* piece, float viewY,
                                    float cy, ComposeExtendPart* out) {
    if (mode != COMPOSE_EXTEND_REFLECT || angle != 0.0f) return 0;
    ComposeExtendView view = { viewY, cy };
    return ComposeExtend_reflect(part, piece, &view, out);
}

// ===[ Holds (compose_m0b_hold = 1) ]===
// A declared hold (compose.h, "The hold decision"): Compose_endFrame says COMPOSE_END_HOLD and the pass runs no game
// code: no Step, no Draw event, no alarm, no use of input. The loop's pass still runs (the picture is presented and
// the sound goes on), and the frame it shows is the kept draws of the last executed frame, resolved again against
// the composer's held frame. What the loop needs to know of a pass is here, so that the host tests ask the same
// rule the console runs.
//   held      a hold is in force: the pass that comes runs no Step. Set where the frame's end is decided: for an
//             executed frame before the coming pass takes input; for a held frame at the
//             end of its draw (no game code ran in between, and the samples are the same there).
//   heldPass  this pass ran no Step: its Draw events do not run, the input's edges are not cleared, the state hash
//             and the test's frame end do not count it.
//   resume    a hold has ended and the Step that comes is the one it was engaged before. It runs with the clock and
//             the delta time it was to run with (m0bRuleHoldStep). Its script or recording supplies this Step's
//             own entry. For live input it takes the oldest owed edge, or this pass's keys when none is owed.
//   linked    the pass under way has reached its Step link. A pass that never does is a paused one (the port's menu,
//             a test's screen, a notice's frames): the loop leaves it before the link, and it is no pass of the hold.
typedef struct {
    uint8_t held, heldPass, resume, linked;
    uint32_t passes; // the held passes of the hold in force, or of the last one
    uint64_t begun;  // the clock at the start of the pass under way (m0bRuleHoldBegin); 0: none yet
    uint64_t heldNs; // the time of the hold's held passes: each one's from its start to the start of the pass after it
    double delta;    // the runner's delta time at the engaging link: the held Step's
} M0bHoldState;

// The game's clock (current_time and get_timer count from the runner's start time) does not count a hold's held
// passes, and counts everything else as it does outside a hold: a pause that falls inside the hold (the port's menu,
// a notice) is on the clock, as it is at any other time. Every pass's time is measured at one point, its start: right
// after its frame wait, before any of it runs (the loop's beginFrame link, which a notice's frames go through too).
// A pass's time is from its start to the next one's, and it is the hold's when the pass reached its Step link as a
// held one. So the Step after a hold reads the clock as a run without the held passes reads it at the same Step.
M0B_RULE void m0bRuleHoldBegin(M0bHoldState* h, uint64_t now) {
    if (h->linked != 0 && h->heldPass != 0 && h->begun != 0 && now > h->begun) h->heldNs += now - h->begun;
    h->begun = now;
    h->linked = 0;
}

// Decide before providers take input. Only a pass that actually reaches its Step link can charge time to the hold.
M0B_RULE void m0bRuleHoldEngage(M0bHoldState* h, double delta) {
    h->held = 1;
    h->resume = 0;
    h->passes = 0;
    h->heldNs = 0;
    h->delta = delta;
}

// The Step's link of a pass: whether the Step runs. When the Step after a hold runs, *start (the runner's start time) moves
// on by the held passes' time, and *delta (the runner's delta time, which the loop made from this pass's start and
// the last one's) is the held Step's again.
M0B_RULE bool m0bRuleHoldStep(M0bHoldState* h, uint64_t* start, double* delta) {
    h->linked = 1;
    if (h->held != 0) {
        h->heldPass = 1;
        return false;
    }
    h->heldPass = 0;
    if (h->resume != 0) {
        h->resume = 0;
        *start += h->heldNs;
        *delta = h->delta;
    }
    return true;
}

// A held frame's end. `hold`: Compose_endFrame's word for it and nothing ended the interval meanwhile.
M0B_RULE void m0bRuleHoldNext(M0bHoldState* h, bool hold) {
    if (h->held == 0) return;
    h->passes++;
    if (!hold) {
        h->held = 0;
        h->resume = 1;
    }
}

// Every executing Step consumes its own deterministic input entry, including the first Step after a hold.
M0B_RULE bool m0bRuleHoldInputKept(const M0bHoldState* h) {
    return h->held != 0;
}

// The modes that honour a hold: compare mode and the placed one, whose every draw goes through the adapter's entries
// in a frame the composer makes, and the probes arm, whose every frame is drawn by the existing route (a held pass
// there shows the route's own last frame again: the Step, the clock and the input are held as in the other two).
M0B_RULE bool m0bRuleHoldMode(uint32_t mode, uint32_t placed, uint32_t probes) {
    return mode == 1u || mode == placed || mode == probes;
}

// The passes of a frame's draw outside the view (Pre, Post, GUI), a bit each, and whether a hold may follow the
// frame: 0 yes; 1 no, a pass was not watched; 2 no, game code drew in one (its draws are not kept, and a held pass
// runs no Draw event, so they would be missing from the held picture).
#define M0B_RULE_PASS_PRE 1u
#define M0B_RULE_PASS_POST 2u
#define M0B_RULE_PASS_GUI 4u
M0B_RULE uint32_t m0bRuleHoldOutside(uint32_t watched, uint32_t draws) {
    if (watched != (M0B_RULE_PASS_PRE | M0B_RULE_PASS_POST | M0B_RULE_PASS_GUI)) return 1u;
    return draws != 0 ? 2u : 0;
}

// What a pass's draw outside the view needs, said at the pass's Step link (0: its three links go straight on).
// HELD: the pass is a held one, and its Draw events stay off until its GUI link has gone by. WATCH: its three
// passes are watched. Only a frame the composer makes can end in a hold, and it makes one in a split frame
// (`split`: the Split is armed for the pass, as the room draw will find it) and, in the probes arm, in a frame of
// the battle room that is not split; so with holds honoured (`on`) and the watch's table never yet found under
// another (`broken`), those are the frames watched. A frame that is not watched has no pass watched
// (m0bRuleHoldOutside: no hold follows it).
// The keep check's words a hit cannot carry from the draw that filled the entry (compose_m0b_uniform = 2, the shadow;
// they change with the draw's box and operands), by the host oracle's rules:
// landed is the operands' bit; with pieces left the status is OK, or DEFAULT under the default resolver; with none,
// CULLED, the placement's writes, and its maps where the box meets PC's image ([0, 320) x [0, 240) in PC pixels, as
// culledWhole works the box out), else none. 512: the status or the landed bit differs; 1024: a CULLED answer's
// writes or maps do. `res` is Compose_resolve's answer for the draw, `pl` the keep entry's placement.
#define M0B_RULE_KEEP_WORDS 512u
#define M0B_RULE_KEEP_CULLED 1024u
M0B_RULE uint32_t m0bRuleKeepWords(const ComposeFrame* fr, const ComposeOperands* op, const ComposePlacement* pl, const ComposeResolved* res) {
    uint32_t bad = 0;
    uint8_t want = res->count != 0 ? (res->resolver == 0xFFFFu ? COMPOSE_RESOLVED_DEFAULT : COMPOSE_RESOLVED_OK) : COMPOSE_RESOLVED_CULLED;
    if (res->landed != op->landed || res->status != want) bad |= M0B_RULE_KEEP_WORDS;
    if (res->count == 0) {
        const float* o = op->bounds;
        float l = (o[0] - fr->viewX) * fr->icx, t = (o[1] - fr->viewY) * fr->icy;
        float r = (o[2] - fr->viewX) * fr->icx, b = (o[3] - fr->viewY) * fr->icy;
        bool meets = r > 0.0f && l < 320.0f && b > 0.0f && t < 240.0f;
        if (res->writes != pl->flags || res->maps != (meets ? pl->maps : 0u)) bad |= M0B_RULE_KEEP_CULLED;
    }
    return bad;
}

#define M0B_RULE_OUTSIDE_WATCH 1u
#define M0B_RULE_OUTSIDE_HELD 2u
M0B_RULE uint32_t m0bRuleHoldPassNeeds(bool held, bool on, bool broken, bool split, bool probesArm, bool battleRoom) {
    if (held) return M0B_RULE_OUTSIDE_HELD;
    return on && !broken && (split || (probesArm && battleRoom)) ? M0B_RULE_OUTSIDE_WATCH : 0;
}

// The GPU state a frame's kept draws start from. A kept frame is drawn again from the state its last draw left, so a
// kind of state (a bit each) is a reason not to keep the frame when the frame set it (`set`), a draw came before its
// first set (`drewFirst`), and it is not known to end the frame as it began it (`same`: read at both ends and equal).
// The kinds that say no; 0: the frame's draws can be drawn again.
M0B_RULE uint32_t m0bRuleKeepState(uint32_t set, uint32_t drewFirst, uint32_t same) {
    return set & drewFirst & ~same;
}

// The rule the port's copy of a damage number follows (the recorder's replay assumes it: m0a-record-format.md,
// section 2, PRESENTATION). The copy lasts as many frames as the game's writer had left after the engaging Step n
// (`left`: the writer is gone at Step n + left), so on held pass k (from 1) the probe reads what the game would give
// at Step n + k. No writer at the engage is 0 frames left: the probe reads met from the first held pass.
M0B_RULE float m0bRulePresentHeld(uint32_t left, uint32_t k) {
    return k >= left ? 1.0f : 0.0f;
}
// Whether a writer's kept draws are drawn on held pass k (from 1): the game's frame n + k still has the writer, which
// destroys itself in the alarm phase of Step n + left, before that Step's Draw.
M0B_RULE bool m0bRuleCopyShows(uint32_t left, uint32_t k) {
    return left > k;
}

// The damage writer (UNDERTALE's obj_dmgwriter, no parent; its Create, Alarm 0, Alarm 2 and Draw 0 are all it has):
// its state at the hold's engage, as the copy needs it. Its Draw is a function of x, y, ystart, dmg, apparenthp,
// stretchwidth, stretchfactor, drawbar, special and the target's max HP, and moves y to ystart when y is below it.
// Its Alarm 0 (every 2 frames) moves apparenthp toward actualhp - dmg by dmg / 15, to 0 at the least unless
// negative; its Alarm 2 destroys it. So the frames it has left are exactly the kept frame's draws again when
//   - nothing moves it: no hspeed, vspeed, gravity or friction, no path, and y not below ystart (the game's y grows
//     downward: y > ystart is below it);
//   - its Alarm 0 leaves apparenthp as it is (the bar has drained), worked as the game works it (its compares take
//     GML's epsilon, `eps`), and
//   - special is 0: special 1 draws a text chosen at random on every Draw (choose(), the game's RNG), which no copy
//     can show without drawing the game's RNG;
// and it has an end: alarm[2] (`end`) counts down from the next Step's alarm phase, so it is gone at Step n + end.
// No other code of the game reaches a writer after its end is set in the fights that declare the probe (UNDERTALE
// Asgore: obj_asgoreb's Step sets alarm[2] to 15 at hurtanim 2, the last write; checked in its code), and the
// record's verify checks the copy's pictures against the original's (m0a-record-format.md, HELD CULL).
typedef struct {
    float hspeed, vspeed, gravity, friction, y, ystart;
    int32_t path, end;
    double apparent, actual, dmg;
    bool negative, special; // negative != 0, special != 0
} M0bWriter;
enum { M0B_COPY_OK, M0B_COPY_MOVES, M0B_COPY_DRAINS, M0B_COPY_RANDOM, M0B_COPY_NO_END, M0B_COPY_WHYS };
// GML's compare of two numbers: equal within eps, else by their difference (vm.c, its CMP).
M0B_RULE int m0bRuleGmlCompare(double a, double b, double eps) {
    double d = a - b;
    return d <= eps && d >= -eps ? 0 : d < 0.0 ? -1 : 1;
}
// apparenthp after one more Alarm 0.
M0B_RULE double m0bRuleWriterDrain(const M0bWriter* w, double eps) {
    double target = w->actual - w->dmg;
    double next = m0bRuleGmlCompare(w->apparent, target, eps) > 0 ? w->apparent - w->dmg / 15.0 : target;
    if (!w->negative && 0 > m0bRuleGmlCompare(next, 0.0, eps)) next = 0.0;
    return next;
}
M0B_RULE uint32_t m0bRuleWriterCopy(const M0bWriter* w, double eps) {
    if (w->hspeed != 0.0f || w->vspeed != 0.0f || w->gravity != 0.0f || w->friction != 0.0f || w->path >= 0 || w->y > w->ystart)
        return M0B_COPY_MOVES;
    if (m0bRuleWriterDrain(w, eps) != w->apparent) return M0B_COPY_DRAINS;
    if (w->special) return M0B_COPY_RANDOM;
    if (1 > w->end) return M0B_COPY_NO_END;
    return M0B_COPY_OK;
}
// After the hold: the copy's last value (`value`, the last held pass's) stands in until the game's own read is that
// value; then the game's own. A new admission ends it (kept = false). *still: it still stands in after this read.
M0B_RULE float m0bRulePresentKept(bool kept, float value, float own, bool* still) {
    *still = kept && own != value;
    return *still ? value : own;
}

// Whether a probe, as the game's own read gives it, says a damage number shows: a PRESENTATION probe the game has not
// met (its writer is live). A hold that engages then is honoured only with the port's copy of the number
// (ctr_m0b_hold.inc, m0bhCopyTake; m0bRuleWriterCopy), from which the probe is sampled pass by pass; taking the probe
// as met at once would start what waits for it (a FIGHT turn's move) early.
M0B_RULE bool m0bRulePresentWaits(uint32_t sample, bool sampled, float own) {
    return (sample & COMPOSE_SAMPLE_PRESENTATION) != 0 && sampled && own != 1.0f;
}

// The pack's drawn extents (compose.h, "Drawn extents"; COMPOSE_FEATURE_DRAWN_EXTENTS), listed once a pack for the
// port's probe module, which takes them with the player's settings (ComposePortSettings.extents: ascending by object,
// as Compose_drawnExtentRow gives them): a block of their own in *rows, NULL for a pack with none, and their count.
// False only when the block cannot be had. The caller then runs no pack: without the rows the finale's probes measure
// a cast actor by its sprite's box alone, and a scene whose actor draws below it would sit rows lower (an actor that
// draws 10 room units below its box: the scene's 20 rows for its 15).
M0B_RULE bool m0bRuleExtents(const ComposeDeclaration* decl, ComposeDrawnExtent** rows, uint32_t* count) {
    ComposeDrawnExtent row;
    uint32_t n = 0;
    while (Compose_drawnExtentRow(decl, n, &row)) n++;
    *rows = NULL;
    *count = 0;
    if (n == 0) return true;
    ComposeDrawnExtent* list = (ComposeDrawnExtent*) malloc(n * sizeof *list);
    if (list == NULL) return false;
    for (uint32_t i = 0; n > i; i++) (void) Compose_drawnExtentRow(decl, i, &list[i]);
    *rows = list;
    *count = n;
    return true;
}


// The play change a fight's Steps run (engine/src/play/play_change.h; the Split may change how a fight plays),
// as the adapter asks the engine for it before each Step (m0bPlayStep, ctr_m0b.inc; a CTRPORT_PLAY_TEST
// build only). The order: no Step runs a play's words unless the fight's admission has COMPOSED with that play, and no
// frame is drawn by a composed interval unless its Step ran the interval's play.
// - The admission plans the play the engine's table has for this fight (m0bRulePlayPlan): the number the pack's scene
//   names, when the table the engine runs from knows it for this room, group and hinge; else 0, and the composer
//   refuses a scene made for a play (COMPOSE_REFUSE_PLAY). Until then every Step runs PC's words.
// - Each Step asks the number the fight's composed interval was admitted with, else 0 (m0bRulePlayAsk): a refused
//   admission, for any reason, leaves every Step on PC's words. The engine's answer is what the Step runs
//   (m0bRulePlayRuns); if it does not run the interval's play (a veto), the interval ends (m0bRulePlayEnds).
// - A fight keeps the setting it had at entry: once the engine has
//   run a composed interval's play, the play is the fight's (m0bRulePlayLatch). Every later Step of the fight asks it,
//   the interval lost or not, until the engine stops running it or the fight ends. A lost interval's frames go the
//   existing route, and the admission is asked again (m0bRulePlayRetry) so that the composed picture comes back.
// - A frame whose Step ran another play than its interval's (an admission made at the draw, its Step first) is left
//   to the existing route whole (m0bRulePlayPending, M0B_FRAME_PLAY). A fight's entry is admitted before its first
//   Step (m0bRuleEntryAsk), so its first frame is not such a frame.

// m0bRulePlayAsk: the number a Step asks for. 0 (PC's play, Original at once) unless the composer places the frame
// (compose_m0b = 9) in a Split fight of layout A: then the fight's latched play, else, while its admission stands
// (`admittedHere`) and is composed, the play that interval was admitted with.
M0B_RULE uint32_t m0bRulePlayAsk(bool placed, bool split, bool admittedHere, bool composed, uint32_t admittedPlay,
                                 uint32_t latched) {
    if (!(placed && split)) return 0;
    return latched != 0 ? latched : admittedHere && composed ? admittedPlay : 0;
}

// m0bRulePlayLatch: the fight's play after a Step's answer. Unlatched, it becomes the play the engine ran for a
// composed interval admitted with it; latched, it stays while the engine runs it, and goes once the engine does not
// (its veto: PC's words from then on).
M0B_RULE uint32_t m0bRulePlayLatch(uint32_t latched, bool composed, uint32_t admittedPlay, uint32_t running) {
    if (latched != 0) return running == latched ? latched : 0;
    return composed && admittedPlay != 0 && running == admittedPlay ? running : 0;
}

// The admission's retries after a loss: every frame for the first M0B_PLAY_RETRY_BURST frames after
// it, then every M0B_PLAY_RETRY_EVERY frames for the rest of the fight, never stopping. A frame that retries may add at
// most 0.1 ms on the worst Old console. A burst of 30 (one second) would need a retry under that. A retry
// measured 3.78 ms (Old 2DS) and 3.76 ms (Old 3DS XL) at most, and about 0.7 ms for a refused
// retry, so the burst is 0: the first frame after the loss, then every 30th.
#define M0B_PLAY_RETRY_BURST 0u
#define M0B_PLAY_RETRY_EVERY 30u
#if M0B_PLAY_RETRY_BURST // (a burst of 0 is no test: `0u > since` is GCC's -Wtype-limits warning)
#define M0B_PLAY_RETRY_IN_BURST(since) (M0B_PLAY_RETRY_BURST > (since))
#else
#define M0B_PLAY_RETRY_IN_BURST(since) false
#endif

// m0bRulePlayRetry: whether this frame asks the admission again: the fight runs a latched play and no composed interval,
// `since` frames after the loss (0 the first frame after it).
M0B_RULE bool m0bRulePlayRetry(uint32_t latched, bool composed, uint32_t since) {
    return latched != 0 && !composed && (M0B_PLAY_RETRY_IN_BURST(since) || since % M0B_PLAY_RETRY_EVERY == 0);
}

// m0bRulePlaySince: the retries' clock at a loss. A new burst only for an interval that stood M0B_PLAY_RETRY_EVERY
// composed Steps (`held`); one lost sooner keeps the clock (an interval that composes and is lost again every frame
// would otherwise retry every frame for the whole fight).
M0B_RULE uint32_t m0bRulePlaySince(uint32_t since, uint32_t held) {
    return held >= M0B_PLAY_RETRY_EVERY ? 0u : since;
}

// m0bRulePlayLost: whether a Step finds the fight's composed interval lost: the Step before ran one (`ranComposed`), or
// the frame before's retry composed one (`retried`) whose own draw can end it before any Step runs it, and none
// stands now while the fight's play is latched. So a retry is a loss
// again, named and counted, unless a Step runs its interval.
M0B_RULE bool m0bRulePlayLost(bool ranComposed, bool retried, bool composed, uint32_t latched) {
    return (ranComposed || retried) && !composed && latched != 0;
}

// m0bRulePlayPlan: the play an admission is planned with (ComposeSourcePlan.play): the scene's number when the frame is
// placed (compose_m0b = 9) in a Split fight of layout A and the engine's table knows that play for the fight
// (m0bRulePlayKnown), else 0.
M0B_RULE uint32_t m0bRulePlayPlan(bool placed, bool split, uint32_t scenePlay, bool known) {
    return placed && split && known ? scenePlay : 0;
}

// m0bRulePlayPending: a frame of an admitted interval whose Step did not run the interval's play.
M0B_RULE bool m0bRulePlayPending(uint32_t admittedPlay, uint32_t running) {
    return admittedPlay != running;
}

// The fight-entry admission: a fight with play changes keeps the setting it had at fight entry.
// The admission was asked at the room draw's start, after the fight's first Step had already run on PC's words (asked
// "before the admission"), so the admission's own frame was left to the existing route (M0B_FRAME_PLAY; G20 at game
// frame 35). A placed Split fight the engine's table has a play for (m0bRulePlayFight) is now admitted at its first Step,
// before the ask (m0bPlayEntry, ctr_m0b.inc): that Step asks the admission's play, and the frame's draw keeps that
// admission. The route's battle state is new until its first frame is drawn (splitFrames 0, m0bRuleSameBattle), so the
// entry admission holds for its own battle state while that is still 0 frames old (m0bRuleEntryHeld); any later state
// made again at frame 0 (a layout change) asks again as before. A flight that places actors (G24, G45: its admission
// moves them, m0bAdmit) keeps its admission at the draw, so they still move after the first Step and before the first
// Draw, and its admission frame already runs the play (m0bAdmit sets playRunning).
// m0bRuleEntryAsk: the fight's first Step admits now: placed, split, a play in the table, no actors placed by the
// admission, the state 0 frames old, and no entry admission of this state yet.
M0B_RULE bool m0bRuleEntryAsk(bool placed, bool split, bool tableHasFight, bool placesActors, uint32_t splitFrames, bool held) {
    return placed && split && tableHasFight && !placesActors && splitFrames == 0 && !held;
}
// m0bRuleEntryHeld: the admission made at the fight's first Step (`entryAsked`) still holds: the same battle state, not
// yet drawn.
M0B_RULE bool m0bRuleEntryHeld(bool entryAsked, const M0bBattle* held, const M0bBattle* now, uint32_t splitFrames) {
    return entryAsked && splitFrames == 0 && m0bRuleSameBattle(held, now, 1u);
}

#ifdef _PLAY_CHANGE_H_
// m0bRulePlayFight: the table has a play for this room, group and hinge (any id): the fight has play changes. As
// play_change.c's flightHere, a room's own play (groupVar NULL: room_floweybattle) is its room's under any group the
// route gives the room's scene (BS_ROOM_SCENE).
M0B_RULE bool m0bRulePlayFight(const CtrPlayTable* table, int32_t room, int32_t group, int32_t hinge) {
    for (uint32_t i = 0; table != nullptr && table->count > i; i++) {
        const CtrPlayFight* f = &table->fights[i];
        if (f->room == room && (f->groupVar == nullptr || f->group == group) && hinge >= f->hingeMin && f->hingeMax >= hinge)
            return true;
    }
    return false;
}
#endif

#ifdef _PLAY_CHANGE_H_
// m0bRulePlayKnown: the table has play `id` for this room, group and hinge: play_change.c's own lookup in
// CtrPlay_frame (the id, the fight's room and group, the hinge range) before it makes any copy, with nothing changed.
// The engine checks again, and more (each entry's bytes), when the first Step asks; a veto there ends the interval.
M0B_RULE bool m0bRulePlayKnown(const CtrPlayTable* table, uint32_t id, int32_t room, int32_t group, int32_t hinge) {
    if (id == 0 || table == nullptr) return false;
    const CtrPlayFight* f = nullptr;
    for (uint32_t i = 0; table->count > i; i++) {
        if (table->fights[i].id == id) f = &table->fights[i];
    }
    return f != nullptr && f->room == room && f->group == group && hinge >= f->hingeMin && f->hingeMax >= hinge;
}
#endif

// m0bRulePlayRuns: the play the engine runs once it has answered an ask: the number asked when it says SPLIT
// (CTR_PLAY_SPLIT, 1), else none (ORIGINAL: PC's code; a veto, an unknown number, a hinge out of range).
M0B_RULE uint32_t m0bRulePlayRuns(uint32_t asked, int32_t outcome) {
    return asked != 0 && outcome == 1 ? asked : 0;
}

// m0bRulePlayEnds: a composed interval whose play the engine does not run (any more) ends on the existing route: its
// pictures are made for the play it was admitted with.
M0B_RULE bool m0bRulePlayEnds(bool composed, uint32_t admittedPlay, uint32_t running) {
    return composed && admittedPlay != running;
}

// m0bRulePmuDumpAtLeave: whether the leave hook (CtrM0b_leave) files the counters' rows now. The hook runs on every
// frame the Split does not draw, and on the draw path's unsplit fights it is that fight's own hook on every frame, each
// with a counted row: filing whenever rows wait wrote the card once a frame there (G095 at 1-4 fps on Old consoles).
// So the rows are filed once the counted frames have stopped (no row added since the leave before),
// never while a bench runs (its exit files them), never empty. Rows that are full stop growing, so they are filed then.
M0B_RULE bool m0bRulePmuDumpAtLeave(uint32_t rows, uint32_t rowsAtLastLeave, bool benchRunning) {
    return rows != 0 && rows == rowsAtLastLeave && !benchRunning;
}

// ---[ A last draw kept under a named fill (compose_pack.h, COMPOSE_EXTEND_RETAIN) ]---
// A row whose form is COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL (G94: NEO's empty defeat balloon, obj_blconwideslave, under
// UT.G94.body's whiteout: the box fades with him and does not appear again afterwards). The game
// destroys the balloon on the Step its whiteout starts; Split draws the balloon's last draw again, once, just before
// the fill's own draw, on each Step after that until the fill is opaque or COMPOSE_RETAIN_STEPS executed Steps have
// gone by. The whiteout over it is the game's own fill, so the balloon fades with the body; then it is gone for good.
// Presentation only: nothing here is read by the game, its writer, its instances or its state hashes.
//
// The slot (52 B, in the interval's state, M0b.retain): the drawSprite entry's arguments for the row's last primary
// draw that the backend placed (the 40 B draw tuple), the executed Step it was drawn on (or, armed, the Step it armed
// on), the instance that drew it, and a state word: the phase in bits 0-7, the row that answered in bits 8-15, the
// object it was drawn as in bits 16-31.
typedef struct {
    int32_t tpag;
    float x, y, originX, originY, xscale, yscale, angle;
    uint32_t color;
    float alpha;
    uint32_t step;
    uint32_t instance;
    uint32_t state;
} M0bRetainSlot;
_Static_assert(sizeof(M0bRetainSlot) == 52, "the kept draw's slot is 52 bytes");
enum { M0B_RETAIN_EMPTY = 0, M0B_RETAIN_KEPT = 1, M0B_RETAIN_ARMED = 2, M0B_RETAIN_RETIRED = 3 };
// Its counts (beside the slot, in the same state): draws kept, arms, replays (on a held pass, the same picture again:
// `held` of them), fills reached a second time in one pass (a duplicate: no second replay), passes of an armed slot
// with no replay (missing), replays the composer or the backend did not place as the row's (refused), retirements,
// and native draws of the row once the slot was armed (late: the slot retires, the game's own draw shows it).
// `pass` and `passReplayed`: the composed pass (M0b.epoch) the last replay was made in.
typedef struct {
    uint32_t kept, armed, replays, held, duplicate, missing, refused, retired, late;
    uint32_t pass;
    uint8_t passReplayed;
} M0bRetainCount;

M0B_RULE uint32_t m0bRuleRetainPhase(const M0bRetainSlot* s) { return s->state & 0xFFu; }
M0B_RULE uint32_t m0bRuleRetainRow(const M0bRetainSlot* s) { return s->state >> 8 & 0xFFu; }
M0B_RULE uint32_t m0bRuleRetainObject(const M0bRetainSlot* s) { return s->state >> 16; }
M0B_RULE void m0bRuleRetainSet(M0bRetainSlot* s, uint32_t phase) { s->state = (s->state & ~0xFFu) | phase; }

// A primary draw of the row (the game's own call, never a replay) that the backend placed whole on Top: kept, with its
// Step, unless the slot has armed (the game draws the row again: that draw shows it, and the slot retires for the rest
// of the interval) or retired (never armed again). A held pass keeps nothing: it is the same Step's picture again.
M0B_RULE void m0bRuleRetainKeep(M0bRetainSlot* s, M0bRetainCount* n, uint32_t step, bool held, uint32_t instance, uint32_t row,
                                uint32_t object, const M0bRetainSlot* draw) {
    uint32_t phase = m0bRuleRetainPhase(s);
    if (held || phase == M0B_RETAIN_RETIRED) return;
    if (phase == M0B_RETAIN_ARMED) {
        n->late++;
        n->retired++;
        m0bRuleRetainSet(s, M0B_RETAIN_RETIRED);
        return;
    }
    *s = *draw;
    s->step = step;
    s->instance = instance;
    s->state = M0B_RETAIN_KEPT | (row & 0xFFu) << 8 | object << 16;
    n->kept++;
}

// The named fill's draw, answered as the fill (its resolver row, a fill write), before any of it is drawn: whether to
// draw the kept draw now (true), under it. `gone`: the kept draw's instance no longer exists (its draws have stopped);
// `opaque`: the fill's alpha is 1. The slot arms only on the executed Step right after its draw's and only once the
// instance is gone; it is drawn on that Step and on each later one until the fill is opaque or COMPOSE_RETAIN_STEPS
// executed Steps from the arm, then retires and never arms again. A held pass draws it again if armed, and ages nothing.
// A second fill in one pass draws nothing more (a duplicate).
M0B_RULE bool m0bRuleRetainFill(M0bRetainSlot* s, M0bRetainCount* n, uint32_t step, bool held, bool gone, bool opaque, uint32_t pass) {
    uint32_t phase = m0bRuleRetainPhase(s);
    if (phase == M0B_RETAIN_KEPT) {
        if (held || !gone || step != s->step + 1u) return false;
        n->armed++;
        s->step = step;
        phase = M0B_RETAIN_ARMED;
        m0bRuleRetainSet(s, phase);
    }
    if (phase != M0B_RETAIN_ARMED) return false;
    if (n->passReplayed != 0 && n->pass == pass) {
        n->duplicate++;
        return false;
    }
    if (opaque || (!held && step - s->step >= COMPOSE_RETAIN_STEPS)) {
        n->retired++;
        m0bRuleRetainSet(s, M0B_RETAIN_RETIRED);
        return false;
    }
    n->pass = pass;
    n->passReplayed = 1;
    n->replays++;
    if (held) n->held++;
    return true;
}

// The replay's draw was not placed as the row's (another row answered, the backend refused a piece, or it went the
// existing way): counted, and the slot retires (a picture that cannot be the row's is never tried again).
M0B_RULE void m0bRuleRetainRefused(M0bRetainSlot* s, M0bRetainCount* n) {
    n->refused++;
    n->retired++;
    m0bRuleRetainSet(s, M0B_RETAIN_RETIRED);
}

// A composed pass's end: an armed slot that drew nothing in it (its fill never came) is a missing replay.
M0B_RULE void m0bRuleRetainPassEnd(const M0bRetainSlot* s, M0bRetainCount* n, uint32_t pass) {
    if (m0bRuleRetainPhase(s) == M0B_RETAIN_ARMED && !(n->passReplayed != 0 && n->pass == pass)) n->missing++;
}

// Whom the replay is asked as: the kept draw's own object and place, never the fill's (the instance whose event is
// running when the fill is drawn). `running`: that instance's object, which the replay does not take. No instance
// draws a replay: it is asked as instance 0, which is how its draw is told from the game's in the backend's records.
M0B_RULE void m0bRuleRetainSite(const M0bRetainSlot* s, uint32_t running, ComposeSite* site, ComposeOperands* op) {
    (void) running;
    site->object = (uint16_t) m0bRuleRetainObject(s);
    site->event = COMPOSE_EVENT_DRAW;
    op->instY = s->y;
}

// ===[ Touch on the shown frame ]===
// While a frame the draw path presented whole from the composer's pieces is on the screens, the stylus maps the pen
// through that frame's touch maps (ComposeFrame.touch, .touchMenu; Compose_touchToPc), not through the existing
// route's place: z_battlesplit.c's CtrLayout_bottomView and CtrLayout_bottomSeam ask the adapter first
// (BS_M0B_TOUCH_VIEW, BS_M0B_TOUCH_SEAM), and battletouch reads those two as before. The route's place follows the old
// rule (the box's top at bottom row 2) while a declaration's lift centres the box: 83 rows apart in Mad Dummy's menus,
// 70 in his defence.
// Which frame: the pen is sampled before the Step, and the player touches the picture on the screens, which is the
// last frame PRESENTED, not the one a Draw is building. So a room draw's maps are kept at the draw's end
// (m0bRuleTouchDrawn, into the buffer not shown) and become the shown ones at that frame's present
// (m0bRuleTouchPresent); a reader inside a Draw still gets the frame on the screens. Through the band's move at a
// command's commit and at its return (4 frames, each with its own lift) every pen sample maps through the lift of the
// frame then on the screens, frame by frame, and a frame of the move the route draws itself answers by the route's
// place, which is that frame's.
//   - A present after a room draw: that draw's frame is shown if it was composed, drawn by backend 2 and presented
//     whole by the draw path; any other (a hand-back to the route, a refused piece, backend 1, which draws only the
//     route's own places, a frame the composer refused) shows the route's place, and the route answers.
//   - A present with no room draw (the options menu, a test's screen: main.c presents the same game frame again) and
//     one the frame skip leaves out change nothing: the picture on the screens is still the one before.
//   - A frame that is not split shows no composed frame.
// Hand-back frames, backend 1 and Original keep the route's answers exactly as before.
typedef struct {
    ComposeTouchMap map[2][2]; // [buffer][0: the touch map (a defence's pen, a tap), 1: the menu's]
    uint8_t shown;             // the buffer shown, plus one; 0: no composed frame is shown (the route answers)
    uint8_t drawn;             // the room draw since the last present: M0B_TOUCH_*
    bool whole;                // the draw path presented the frame whole (CtrM0b_present's answer)
} M0bTouch;
enum { M0B_TOUCH_NONE, M0B_TOUCH_ROUTE, M0B_TOUCH_COMPOSED };

// m0bRuleTouchDrawn: a room draw's end. `composed`: the frame was composed and its pieces drawn by backend 2. A frame
// whose touch map is empty (the bottom is not the game's) is not kept: the route answers for it.
M0B_RULE void m0bRuleTouchDrawn(M0bTouch* t, const ComposeFrame* f, bool composed) {
    t->drawn = M0B_TOUCH_ROUTE;
    if (!composed || f->touch.count == 0) return;
    uint32_t b = t->shown == 1u ? 1u : 0u;
    t->map[b][0] = f->touch;
    t->map[b][1] = f->touchMenu;
    t->drawn = M0B_TOUCH_COMPOSED;
}

// m0bRuleTouchPresent: a present, after the route's or the draw path's. `split`: the frame is split (bsState.armed);
// `skipped`: the frame skip leaves its picture out.
M0B_RULE void m0bRuleTouchPresent(M0bTouch* t, bool split, bool skipped) {
    uint8_t shown = t->shown;
    if (!split) shown = 0;
    else if (t->drawn != M0B_TOUCH_NONE && !skipped)
        shown = t->drawn == M0B_TOUCH_COMPOSED && t->whole ? (uint8_t) ((shown == 1u ? 1u : 0u) + 1u) : (uint8_t) 0;
#ifdef M0B_TOUCH_CUT
    // The composed place changes owner only when entering or leaving, not when the two shown map buffers rotate.
    if ((shown == 0u) != (t->shown == 0u)) M0B_TOUCH_CUT();
#endif
    t->shown = shown;
    t->drawn = M0B_TOUCH_NONE;
    t->whole = false;
}

// m0bRuleTouchView: the bottom view's room corner on the shown composed frame: the offset its touch map gives the first
// pixel of its first region (the arena's rows: the box and the SOUL), at perPx room units a pixel, added to the view's
// own corner. False, nothing written: no composed frame is shown.
M0B_RULE bool m0bRuleTouchView(const M0bTouch* t, float perPx, float* roomX0, float* roomY0) {
    if (t->shown == 0) return false;
    const ComposeTouchMap* m = &t->map[t->shown - 1u][0];
    int32_t x = m->region[0].panel.x0, y = m->region[0].panel.y0;
    float pcX, pcY;
    if (!Compose_touchToPc(m, x, y, &pcX, &pcY)) return false;
    *roomX0 += perPx * (pcX - (float) x);
    *roomY0 += perPx * (pcY - (float) y);
    return true;
}

// m0bRuleTouchSeam: battletouch's two pieces (CtrLayout_bottomSeam) on the shown composed frame. -1: none is shown
// (the route answers). 0: one piece (the menu's map is one region, or its lower region sits as the upper one does).
// 1: two: *seamY the first row of the menu map's lower region (the HUD's rows), *lift the rows such that battletouch's
// sum for a menu pen at or below the seam, the view's corner (m0bRuleTouchView) plus py - *lift pixels, is that
// region's PC row, and the *lift rows above the seam hit nothing (the menu map's gap: its lifted rows end at
// seam - lift).
M0B_RULE int32_t m0bRuleTouchSeam(const M0bTouch* t, int32_t* seamY, int32_t* lift) {
    if (t->shown == 0) return -1;
    const ComposeTouchMap* touch = &t->map[t->shown - 1u][0];
    const ComposeTouchMap* menu = &t->map[t->shown - 1u][1];
    if (2u > menu->count) return 0;
    const ComposeTouchRegion* up = &touch->region[0];
    const ComposeTouchRegion* low = &menu->region[menu->count - 1u];
    float pcX, upY, lowY;
    if (!Compose_touchToPc(touch, up->panel.x0, up->panel.y0, &pcX, &upY) ||
        !Compose_touchToPc(menu, low->panel.x0, low->panel.y0, &pcX, &lowY))
        return 0;
    int32_t rows = (int32_t) (upY - (float) up->panel.y0) - (int32_t) (lowY - (float) low->panel.y0);
    if (0 >= rows) return 0;
    *seamY = low->panel.y0;
    *lift = rows;
    return 1;
}

// The lift a battle entry's SOUL flies with while soulfly's fix A holds it (z_battlesplit.c CtrBattlesplit_entrySF,
// BS_SF_MARK): the Bs's entry mark is this bit and the lift. The other marks: 0 no entry, 1 an ordinary entry, 2 a moved
// fight's (its battle Original on the bottom, no lift).
#define M0B_ENTRY_SF_MARK 0x80u
enum { M0B_ENTRY_LIFT_OTHER, M0B_ENTRY_LIFT_SEAM, M0B_ENTRY_LIFT_HANDOVER };

// m0bRuleEntryLift: why the existing route's lift moved between a composed frame and its end's decision
// (M0B_LIFT_MOVED), from the Bs's entry mark, lift (-bottomDy) and seam at the two points. Two moves are an ordinary
// entry's own, made by the next frame's begin chain before the decision, and change no composed pixel: the composed
// SOUL takes the rule's lift (soul_drop), never the route's, and nothing else of an entry is lifted.
// - SEAM: the SOUL's first frame. Its Step makes the SOUL (obj_battler's Alarm_4), so fix A finds it at the next
//   begin, landing at or under the seam, and flies it with no lift: mark 1, lift L, a seam -> mark | L, 0, seam 0.
// - HANDOVER: the room change. The hand-over to the battle room puts the kept lift back: mark | L, 0, seam 0 -> mark 0,
//   lift L.
// Anything else is OTHER: the route and the composed frame may disagree on the picture.
M0B_RULE uint32_t m0bRuleEntryLift(uint8_t mark, int32_t lift, int32_t seam, uint8_t nowMark, int32_t nowLift,
                                   int32_t nowSeam) {
    if (mark == 1 && 0 < lift && (int32_t) M0B_ENTRY_SF_MARK > lift && seam != 0 &&
        nowMark == (uint8_t) (M0B_ENTRY_SF_MARK | (uint32_t) lift) && nowLift == 0 && nowSeam == 0)
        return M0B_ENTRY_LIFT_SEAM;
    if ((mark & M0B_ENTRY_SF_MARK) != 0 && lift == 0 && seam == 0 && nowMark == 0 &&
        nowLift == (int32_t) (mark & (M0B_ENTRY_SF_MARK - 1u)) && nowLift != 0)
        return M0B_ENTRY_LIFT_HANDOVER;
    return M0B_ENTRY_LIFT_OTHER;
}

// m0bRuleEntryLiftWhy: the M0B_LIFT_MOVED line's why for m0bRuleEntryLift's answer. The fallback table grades the
// first two expected (tools/analysis/fallback_table.json); keep the words in step with it.
M0B_RULE const char* m0bRuleEntryLiftWhy(uint32_t why) {
    return why == M0B_ENTRY_LIFT_SEAM       ? "the entry's SOUL reached the seam"
           : why == M0B_ENTRY_LIFT_HANDOVER ? "the entry's hand-over to its battle room"
                                            : "not the entry's flight";
}

// m0bRuleEntryKeyed: whether an admission asks with the generic entry's key (Compose_entryKey) for a Bs of this entry
// mark: an ordinary entry alone, 1 or M0B_ENTRY_SF_MARK with its lift. Never 0
// (no entry) nor 2, a moved fight's: its battle is Original on the bottom (touchorig's), so its entry is too.
M0B_RULE uint32_t m0bRuleEntryKeyed(uint8_t mark) {
    return mark == 1u || (mark & M0B_ENTRY_SF_MARK) != 0u;
}

M0B_RULE bool m0bRuleSwipeOwnDraw(uint32_t instance, uint32_t moving, int32_t object, int32_t marker,
                                  int32_t sprite, int32_t smear, bool draw,
                                  float xs, float ys, float angle, float alpha) {
    return instance == moving && object == marker && sprite == smear && draw &&
           xs == 1.0f && ys == 1.0f && angle == 0.0f && alpha > 0.0f;
}

// The boss advances the travelling slash 24 room units per Draw, including its birth Draw. Only the later
// seven ages need a new placement; the first is still wholly on Top at the native position.
M0B_RULE int32_t m0bRuleSwipeAge(double separation) {
    if (!(separation >= 48.0 && separation <= 192.0)) return 0;
    int32_t step = (int32_t) (separation / 24.0);
    return separation == 24.0 * step ? step - 1 : 0;
}

M0B_RULE CtrPlacePiece m0bRuleSwipePanel(uint8_t panel, int32_t dy, uint8_t alpha) {
    int32_t x = panel == CTR_PLACE_TOP ? 40 : 0;
    return (CtrPlacePiece) {
        .panel = panel, .op = CTR_PLACE_TRANSLATE, .alpha = alpha,
        .flags = CTR_PLACE_MUST_CLIP | (alpha < 255 ? CTR_PLACE_ALPHA_CALL : 0), .key = { CTR_PLACE_MOVE_NO_KEY, 0 },
        .clip = { x, 0, x + 320, 240 }, .m = { 1, 0, 0, 1, x, dy },
    };
}

// Use one stack path. Both LCD clips keep the same source phase.
M0B_RULE uint32_t m0bRuleSwipePath(float inkTop, float inkBottom, int32_t topMove, int32_t bottomOrigin,
                                 uint8_t alpha, CtrPlacePiece out[2]) {
    int32_t bottomMove = topMove - bottomOrigin;
    uint32_t n = 0;
    if (inkTop + topMove < 240.0f && inkBottom + topMove > 0.0f)
        out[n++] = m0bRuleSwipePanel(CTR_PLACE_TOP, topMove, alpha);
    if (inkTop + bottomMove < 240.0f && inkBottom + bottomMove > 0.0f)
        out[n++] = m0bRuleSwipePanel(CTR_PLACE_BOTTOM, bottomMove, alpha);
    return n;
}

M0B_RULE uint32_t m0bRuleSwipePieces(int32_t age, int32_t hinge, int32_t bandDy,
                                    float inkTop, float inkBottom, CtrPlacePiece out[6]) {
    int32_t bottomOrigin = 240 + hinge;
    uint8_t fade = age == 1 || age == 7 ? 64 : 128;
    // The native mover is already advancing 12 rows/Draw; the stationary draw stays stock.
    // Split's two faint arcs are born, faded and lived like each other (ages 1–7), each one more speed step ahead of
    // the mover per elapsed Draw from its Top birth: the echo +12 (24 rows/Draw), the fourth arc +24 (36 rows/Draw).
    // Back to front: fourth arc, echo, native mover. No faint arc spawns at the Bottom LCD's edge.
    uint32_t n = m0bRuleSwipePath(inkTop, inkBottom, bandDy + 24 * age, bottomOrigin, fade, out);
    n += m0bRuleSwipePath(inkTop, inkBottom, bandDy + 12 * age, bottomOrigin, fade, out + n);
    return n + m0bRuleSwipePath(inkTop, inkBottom, bandDy, bottomOrigin, 255, out + n);
}

// The lab entry's covered-read proof (compose_native_timing.COVERED_READ_DATA) belongs to two exact files, not
// every file that matches the pack's coarse key. Read the existing boot result only for this admission. The two
// digests are the shared table's Steam and GOG UNDERTALE rows (data_versions.inc), selected as z_gogut.c does: no copy.
M0B_RULE bool m0bRuleReadsBounded(const ComposeIntervalKey* key, uint8_t layout, const char* (*verifiedDigest)(void)) {
    if (layout != COMPOSE_LAYOUT_SPLIT_A || key->room != 141 || key->group != 48) return true;
#define DATA_VERSIONS_UT_STEAM_ONLY
#define DATA_VERSION(game, part, size, digest) static const char steam[] = digest;
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_UT_STEAM_ONLY
#define DATA_VERSIONS_GOG_ONLY
#define DATA_VERSION(game, part, size, digest) static const char gog[] = digest;
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_GOG_ONLY
    if (key->gameId != 864738521u) return false;
    const char* audited;
    if (key->dataSize == 62921978u && key->timestamp == 1510935285u)
        audited = steam;
    else if (key->dataSize == 62951906u && key->timestamp == 1510950063u)
        audited = gog;
    else return false;
    const char* loaded = verifiedDigest();
    return loaded != NULL && strcmp(loaded, audited) == 0;
}

#endif
