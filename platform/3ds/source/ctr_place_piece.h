// "Place this piece": the one interface between what decides where a game draw goes on the two panels (a producer)
// and what draws it there (a backend). Both the composer and the release emitter use it.
// Not `ctr_place.h`: that file picks linker sections.
//
// A producer says, for each game draw, an ordered list of pieces. Today there is one: the composer's adapter
// (diag/ctr_m0b.inc), whose pieces are Compose_resolve's. A backend draws each piece and nothing else:
//   backend 1  the existing Split route's plumbing only (its layer pick, its projection move on y, its row cut on
//              the arena layer, its two-blit present). It draws what that plumbing can draw exactly and REFUSES the
//              rest with a reason, which ends the interval on the existing route. Not for release.
//   backend 2  the 1.0 emitter: every piece.
// The contract is the same for both: one piece call a piece, in the producer's order, between the draw's two
// brackets; the brackets come for every game draw of a placed frame, a draw of no pieces included (a backend keeps
// the game's draw boundaries: a group run ends at a draw outside it); the frame's end comes once, after its last draw.
//
// How the geometry reaches the backend: through the renderer's own entry for the call. A piece call that answers
// CTR_PLACE_EMIT has set the placement; the producer then makes the game's call once on the renderer (the inner
// table's entry, the game's own arguments), and the backend applies the piece to what that call emits: the move,
// the clip, the alpha. So a draw of N pieces makes the game's call up to N times, and a backend that has the
// vertices of the first may answer CTR_PLACE_DONE for the later ones and place them itself. A call that can be made
// once only (a primitive's end: the vertices are consumed) says so in the draw's context.
//
// A draw whose resolver extends (engine/src/compose/compose_extend.h) says so in its context too. The producer
// makes that geometry, the same for every backend: under a piece it makes the call with other arguments than the
// game gave (a shape carried to the bottom panel's last row: the same shape under every piece), or the game's
// call and then more calls of the same entry (a part's mirrored copies: those of that piece only). So for such a
// draw a backend draws what each piece's calls emit under that piece and never answers CTR_PLACE_DONE from an
// earlier piece's vertices, and `bounds` bound nothing (`ink` is 0).
//
// Nothing here knows the composer: a producer that is not the composer (the existing route giving its own places as
// pieces: its y move as dy, its row cut as the clip) uses the same calls.
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Renderer Renderer;

// How backend 2 (the draw path) cuts a placed piece with the game's own scissor. 1: every edge of the game's scissor
// cuts (moved by the picture's move, or through a transform's map). 2: an edge of it on or past the view's own edge
// cuts nothing (past PC's edge is open, so a margin the composer placed beside the view stays); an edge strictly
// inside the view cuts as under 1. The draw check records it (ctr_drawcheck.c, its head's cutRule) and holds a
// recording to the rule it names (tools/drawcheck/dccheck.py, CUT_RULES); a drawcheck build without it does not build.
#define CTR_DRAWPATH_CUT_RULE 1

// Panels. CTR_PLACE_GROUP is no panel: the piece is drawn into the backend's group target at its PC place.
enum { CTR_PLACE_TOP = 0, CTR_PLACE_BOTTOM = 1, CTR_PLACE_GROUP = 2 };
// PANEL_WIDE: backend 2 draws a top piece's side columns (panel columns 0-39 and 360-399) for a move it carries by the
// viewport's corner (ctr_drawpath.inc's dpWide), so a producer may emit such a piece instead of refusing it (the m0b
// adapter's m0bRuleB2Top reads this word).
#define CTR_PLACE_PANEL_WIDE 1

// PANEL_WIDE: backend 2 (ctr_drawpath.inc, dpWide) draws a top move's piece whose clip reaches the panel's side columns
// (0-39 and 360-399, beside the application surface's 320): a move by whole pixels the viewport's corner carries, the
// side columns on the layer's spare columns, shown by the draw path's present. A piece it cannot draw so (a part of a
// pixel, ink past the PC view, a fill, a transform, alpha, a replay) it refuses by name. Not defined: backend 2 shows
// only the 320 columns, and the producer refuses every margin-reaching piece that may have ink there.
#define CTR_PLACE_PANEL_WIDE 1

// What the backend does with the call's geometry.
enum {
    CTR_PLACE_TRANSLATE = 0, // the call's own geometry through `m`, clipped to `clip`
    CTR_PLACE_FILL = 1,      // the fill's colour (or its one texel times the colour), the call's alpha and blend, over
                             // exactly `clip`, once; the call's geometry is not used and the producer makes no call
    CTR_PLACE_PASS = 2,      // not placed: the draw's target is not the application image; drawn as the game asked
};

// flags
enum {
    CTR_PLACE_MUST_CLIP = 1, // the producer did not test the draw against `clip` (its bounds were not known to hold
                             // the ink): the backend clips, and never culls by the PC view in its place
    CTR_PLACE_ALPHA_CALL = 2, // a TRANSLATE panel piece with alpha < 255: the producer makes its call (and an extend's
                              // calls) with the call's float alpha a as a' = a when !(a > 0); p / 255 when a >= 1; else
                              // (float) ((double) a * p / 255.0), p the piece's alpha. The backend places the piece and
                              // draws the call as made. A backend refuses an alpha < 255 without it (CTR_PLACE_NO_ALPHA).
    CTR_PLACE_WIDE_ROW = 4,  // a moved Top piece of the scene's declared reaction row (the composer's
                             // COMPOSE_PIECE_WIDE_ROW, run time only: G81's blast row and its end tiles' copies). Under
                             // CTR_PLACE_PANEL_WIDE its side columns may be drawn under the projection (a part of a
                             // pixel, or ink past the moved view); every other piece keeps the corner's side columns.
};

// How a FILL's colour is given.
enum {
    CTR_PLACE_FILL_COLOR = 0, // fillColor, fillAlpha
    CTR_PLACE_FILL_TEXEL = 1, // the texel (fillU, fillV) of texture item fillItem's stored part, times fillColor and
                              // fillAlpha: sampled by the GPU, never read on the CPU
};

// One piece. `m` is a general 2D transform from PC pixels (the game's view at native size) to the panel's pixels,
// unrounded: panel x = m[0] * x + m[2] * y + m[4], panel y = m[1] * x + m[3] * y + m[5]. A piece that only moves
// the draw is 1, 0, 0, 1, dx, dy; every piece of today's producers is. The room is there because a fight may
// declare a stretch, a scale or a turn: a backend that only moves refuses
// another transform, it does not misdraw it.
typedef struct {
    uint8_t panel;    // CTR_PLACE_TOP, _BOTTOM or _GROUP
    uint8_t op;       // CTR_PLACE_TRANSLATE, _FILL or _PASS
    uint8_t alpha;    // a panel piece: the draw's own alpha times alpha / 255 (255: as the game drew it); the product
                      // is the producer's to put in the call (CTR_PLACE_ALPHA_CALL)
    uint8_t group;    // a GROUP piece: its run's channel mask (a run is the consecutive draws with one mask); else 0
    uint8_t flags;    // CTR_PLACE_MUST_CLIP, CTR_PLACE_ALPHA_CALL
    uint8_t fillKind; // a FILL: CTR_PLACE_FILL_*
    uint8_t key[2];   // a batch key: two pieces of one frame with equal keys have every field here equal (the
                      // composer's placement and copy). key[0] 0xFF: none, never batch on it.
    int16_t clip[4];  // x0, y0, x1, y1, half-open, panel pixels (a GROUP piece: PC pixels)
    float m[6];
    uint32_t fillColor; // a FILL's colour (the game's 0xBBGGRR)
    float fillAlpha;    // and its alpha, clamped to [0, 1] as the game's draw clamps it
    int32_t fillItem;   // CTR_PLACE_FILL_TEXEL
    float fillU, fillV;
} CtrPlacePiece;      // 60 bytes

// A piece that only moves the draw, as the producer keeps it (the composer's own layout, field for field: a producer
// that is the composer passes its pieces as they are and asserts the layout in its own file). As a CtrPlacePiece it
// is: panel; op TRANSLATE; alpha 255; group 0; flags CTR_PLACE_MUST_CLIP where CTR_PLACE_MOVE_UNCULLED; key
// { placement, copy }; clip; m = 1, 0, 0, 1, dx, dy.
enum {
    CTR_PLACE_MOVE_DYNAMIC = 1,  // (dx, dy) are this draw's own: the pair (placement, copy) fixes nothing else either
    CTR_PLACE_MOVE_UNCULLED = 2, // CTR_PLACE_MUST_CLIP
    CTR_PLACE_MOVE_WIDE_ROW = 64, // CTR_PLACE_WIDE_ROW (the composer's COMPOSE_PIECE_WIDE_ROW)
};
#define CTR_PLACE_MOVE_NO_KEY 0xFFu // placement: none (never cached on)
typedef struct {
    uint8_t panel;     // CTR_PLACE_TOP or _BOTTOM
    uint8_t copy;      // the key's second half
    uint8_t op;        // CTR_PLACE_TRANSLATE
    uint8_t geom;      // the producer's own (not read)
    uint8_t clipIndex; // the producer's own (not read)
    uint8_t flags;     // CTR_PLACE_MOVE_* (other bits the producer's own)
    uint8_t placement; // the key's first half: two moves of one frame with equal (placement, copy), placement not
                       // CTR_PLACE_MOVE_NO_KEY and neither DYNAMIC, have panel, dx, dy and clip equal
    uint8_t alpha;     // 255
    float dx, dy;      // panel = pc + (dx, dy), panel pixels, unrounded
    int16_t clip[4];   // x0, y0, x1, y1, half-open, panel pixels
} CtrPlaceMove;        // 24 bytes

// One game draw's context, at its first bracket. The geometry, the material and the target themselves are the
// renderer's when the producer makes the call (see the top): this says what the backend cannot see there.
typedef struct {
    uint32_t sequence; // the draw's number in its frame, in the game's order, from 0
    uint32_t instance; // the drawing instance's id, 0 none
    uint16_t object;   // its object index, 0xFFFF none
    uint8_t call;      // the kind of call: 0 sprite, 1 text, 2 filled rectangle, 3 primitive, 4 tiled, 5 surface,
                       // 6 clear (the composer's COMPOSE_CALL_*)
    uint8_t target;    // 0: the application image. 1: a surface (the draw's one piece is a PASS)
    uint8_t pieces;    // the piece calls that follow (0: the draw shows nowhere; it is still bracketed)
    uint8_t ink;       // the sides of `bounds` that bound every pixel the call draws (each may be wide): 1 left,
                       // 2 top, 4 right, 8 bottom; 15 the whole box, 0 nothing is known
    uint8_t once;      // 1: the game's call can be made once only
    uint8_t extend;    // the draw's resolver extends (the composer's COMPOSE_EXTEND_*; 0 none): see the top
    uint8_t alpha;     // the call's draw alpha as the renderer's makeColor rounds it (0 to 255), the largest over its
                       // corners; 255 when the producer does not know it (a primitive's or a vertex buffer's vertices
                       // carry their own, a clear). Only the call's: the texels' own alpha and the blend are not in it,
                       // so 0 says the call draws nothing only under a blend that keeps the target where the source's
                       // alpha is 0 (the renderer's CtrRenderer_alphaNoop asks that too)
    float bounds[4];   // left, top, right, bottom in PC pixels: the sides `ink` names
    const CtrPlacePiece* list; // the `pieces` pieces the calls that follow will give, in their order, when the
                       // producer has them all at the bracket (else null). The piece calls come all the same. A
                       // backend that knows the whole list may draw one call of the game under several pieces: it
                       // answers CTR_PLACE_EMIT for the first and CTR_PLACE_DONE for the rest (never for a draw
                       // whose resolver extends, or a piece whose call differs: see the top)
    const CtrPlaceMove* moves; // the same pieces as moves, when every one is a plain move (TRANSLATE, a panel, alpha
                       // 255, m a move) and the draw neither extends nor is on a surface; else null. Valid until the
                       // draw's end bracket. A backend may then take the draw whole at its first bracket (beginDraw)
} CtrPlaceDraw;

// A frame, at its start. A backend that draws groups asks the producer where a finished run's picture goes: `mask`
// the run's channel mask, `bounds` the PC pixels the run drew to (any rectangle that holds them). The answer is up
// to CTR_PLACE_MAX_GROUP pieces (panel, m, clip, alpha: the target's `source` pixels drawn there once,
// premultiplied source over) and the count (0: nothing of the run is shown). The backend ends a run at a change of
// the mask, at a draw with no GROUP piece (its first bracket), and at the frame's end.
// The group target's rows: `groupRows` the PC rows of the half view it holds, top (may be negative: rows above the
// view, which a lifted or moved draw reaches) and bottom, half-open; {0, 0} is the half view's own rows. It is the
// fight's most, the same in every frame of the fight (the producer's admission sets it), so the target is sized once,
// at the fight's first group frame. A frame that asks for more rows than the target was made with has its group
// pieces refused (the backend's DP_GROUP_ROWS_GROWN). `source` is a PC rectangle (Compose_groupPieces'): its PC row
// y is the target's row y - top, and a source reaching above the view has rows below 0.
#define CTR_PLACE_MAX_GROUP 4
typedef struct {
    uint32_t epoch;    // the frame's number in its interval, from 1
    void* producer;
    uint32_t (*groupPieces)(void* producer, uint32_t mask, const int16_t bounds[4], CtrPlacePiece* out, int16_t source[4]);
    // The PC rows the interval's group target holds, [groupRows[0], groupRows[1]) (the composer's Compose_groupRows,
    // asked at the admission; the same on every frame of the interval). groupRows[0] is 0 or above PC row 0 (down to
    // -COMPOSE_GROUP_ABOVE_MOST) and groupRows[1] 240; 0, 0 for an interval with no group plane, which a backend
    // reads as the half view's own rows. A backend that draws groups sizes its target from them and draws the rows
    // above PC row 0 with the view's projection moved up by -groupRows[0] whole rows (compose.h, "Alpha"). int32
    // matches the producer's type; the group backend reads these into its own int16 rows.
    int32_t groupRows[2];
} CtrPlaceFrame;

// A piece call's answer.
enum {
    CTR_PLACE_DONE = 0, // nothing more for this piece: the backend drew it itself (a FILL), or holds it
    CTR_PLACE_EMIT = 1, // the placement is set: the producer makes the game's call once, now
    // 16 and up: refused, with the reason. The backend drew nothing of the piece; the producer ends the interval
    // (the pieces of the frame so far stay drawn) and counts the reason.
    CTR_PLACE_NO_GROUP = 16,     // a group piece, and the backend has no group target
    CTR_PLACE_NO_TRANSFORM = 17, // `m` scales, shears or turns
    CTR_PLACE_NO_X = 18,         // a move on x that is not the panel's own
    CTR_PLACE_NO_Y = 19,         // a move on y the backend's frame does not have (another lift, another band)
    CTR_PLACE_NO_CLIP = 20,      // a clip the backend cannot cut to, with ink known to be outside it
    CTR_PLACE_NO_INK = 21,       // such a clip, and nothing says where the call's ink ends
    CTR_PLACE_NO_ALPHA = 22,     // an alpha under 255
    CTR_PLACE_NO_FILL = 23,      // a fill the backend cannot paint over exactly its clip
    CTR_PLACE_NO_REPLAY = 24,    // a second piece of a call that can be made once
    CTR_PLACE_NO_OP = 25,        // an op or a panel it does not know
    CTR_PLACE_NO_STATE = 26,     // the backend's own frame state would change under this draw (backend 1: the
                                 // existing route's guard)
    CTR_PLACE_REASONS = 27,
};

// The first bracket's answer.
enum {
    CTR_PLACE_PIECES = 0,     // the piece calls follow, one a piece, as at the top
    CTR_PLACE_WHOLE = 1,      // only with `moves`: the backend has placed every piece; the producer makes the game's
                              // call once, now, makes no piece call, and ends the draw. Never for a draw with two
                              // pieces on one panel whose clips intersect (a backend that draws a batch of several
                              // draws put by put would change which draw writes a pixel last: those are PIECES)
    CTR_PLACE_WHOLE_NONE = 2, // only with `moves`: the backend has every piece, and none shows (every clip is
                              // empty where its panel is held): no call, no piece call; the draw is ended
};

// A prepared batch (the draw path's entry for a caller that draws many quads under one placement: the producer's
// run batches, a native route of a scene's own). The caller brackets the batch as one draw with `moves`:
// - beginDraw with call 0, target 0, extend 0, `pieces` the puts (one per panel at most) and `moves` them. The draw
//   path takes a draw whole when every put only moves the viewport's corner, or when it is one put, or two on two
//   panels, of any move the packets can draw (a move by part of a pixel, or ink past the moved view, which the
//   projection carries: the renderer's own cull then keeps a quad either put shows, and each panel's clip drops
//   what that panel does not show). Two moved puts on one panel, or more than two, are asked piece by piece, and
//   so is any draw with two puts on one panel whose clips intersect, moved or not (the set draws every batch once
//   per put, put by put, and the order of two draws' pixels where those puts meet would not be the game's).
// - WHOLE: make every quad of the batch now, through the renderer's own draw entries, under the game's projection
//   (the placement moves only the cull view and the packets: the vertices are made as Original makes them); its
//   batching makes a packet per texture run. Then endDraw. WHOLE_NONE: nothing shows; endDraw.
// - PIECES: make the piece calls as at the top (a piece's answer EMIT: make the batch then; DONE: nothing). A
//   refusal: the caller's own fallback (the batch the full way), and the interval ends as for any refusal.
// - The bounds rule: `bounds` MUST hold every pixel the batch draws on each side `ink` names (the union over the
//   batch, in PC pixels before the move), or `ink` MUST be 0. The draw path decides from them whether a put's ink
//   passes the moved view: bounds smaller than the ink lose the ink past the viewport's edge. ink = 0 is always
//   correct (every put whose clip passes the view is then carried by the projection). In a draw check build,
//   drawpath_boundscheck = 1 checks every draw taken whole against this rule (ctr_drawpath.inc, dpBoundsCheck).

typedef struct {
    const char* name;
    void (*beginFrame)(Renderer* renderer, const CtrPlaceFrame* frame);
    uint32_t (*beginDraw)(Renderer* renderer, const CtrPlaceDraw* draw); // CTR_PLACE_PIECES, _WHOLE or _WHOLE_NONE
    uint32_t (*piece)(Renderer* renderer, const CtrPlacePiece* piece);
    void (*endDraw)(Renderer* renderer);
    void (*endFrame)(Renderer* renderer);
} CtrPlaceBackend;

// Backend 2's table, in a build that has the emitter: a weak reference, null in any other. A producer picks its
// backend once an interval.
extern const CtrPlaceBackend CtrPlace_emitter __attribute__((weak));
