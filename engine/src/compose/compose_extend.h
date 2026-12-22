// The geometry a resolver's `extend` asks for (compose_pack.h's COMPOSE_EXTEND_*; Compose_caseExtend says which a
// resolver has). The composer places a call (its pieces: panel, offset, clip) and never changes its geometry; a call
// whose resolver extends is drawn with the geometry made here, by every caller the same way: the console's adapter
// before it hands the call to a backend, and the host driver's query (engine/src/compose/compose_extend_host.h) for a preview.
//
// Pure arithmetic on the caller's values: no composer state, no allocation, no library call. Build it as compose.c is
// built (-fno-fast-math -ffp-contract=off): binary32, one rounding per operation, left to right as written, so a
// host's answer is the console's.
//
// Spaces. A call's lengths are in one unit, the caller's: room units on the console, PC pixels in a preview. The view
// says how that unit meets the PC rows: the PC row line r is  top + perPixel * (float) r  (compose.h's row line, with
// the frame's viewY and cy; a preview in PC pixels passes 0 and 1). The PC view is the rows [0, COMPOSE_EXTEND_VIEW).
// A piece shows the PC rows [clipRect.y0 - dy, clipRect.y1 - dy) of its call.
//
// COMPOSE_EXTEND_PANEL_BOTTOM (a filled shape the PC view's bottom edge cut, carried on to the bottom panel's last
// row). The shape's apex is its vertex with the least y. When EVERY other vertex is at the view's bottom edge or past
// it, each of them is moved along its own line from the apex, by the one factor that puts the lowest vertex on the
// target line:
//     s = (target - yApex) / (yLow - yApex)        x' = xApex + (x - xApex) * s        y' = yApex + (y - yApex) * s
// and a vertex on the lowest line gets y' = target itself. The edges from the apex are the same lines as before, and
// every other edge was at the view's bottom edge or past it and still is, so no row the PC view shows changes its
// coverage (however the shape's triangles are made of its vertices); each vertex keeps its colour, so a shape coloured
// by vertex runs the same colours from the apex to the new base (the bottom panel continues the beam).
// The moved shape REPLACES the call's own (the same vertex count), and every piece of the draw clips the same moved
// shape. The target is the line after the last PC row a bottom-panel piece of the draw shows
// (ComposeExtend_bottomTarget). The shape is left as it is when a vertex other than the apex is above the view's
// bottom edge (the shape ends there and nothing was cut; or one edge of it ends inside the view, which PC shows whole:
// moved, the shape would cover rows of the view the call's own does not), when two vertices share the least y (no
// apex), when it reaches the target already, or when a value is not finite.
//
// COMPOSE_EXTEND_REFLECT (a part of a texture drawn upright, repeated above and below the PC view, every other copy
// mirrored). The part covers the rows [y, y + h), h = sh * ys. Copy k, for k from COMPOSE_EXTEND_REFLECT_FIRST to
// COMPOSE_EXTEND_REFLECT_LAST without 0, covers [y + k h, y + (k + 1) h): an even k as the part itself, an odd k
// mirrored top to bottom (drawn from its lower edge with the scale -ys), so each copy meets its neighbour on the
// same texel row. A copy is drawn only on rows outside the PC view that the piece shows, cut there by moving its
// source rows (the texels stay the part's own, sampled nearest: nothing is scaled). The copies are ADDED to the call's
// own part, which no copy overlaps (copy 0 is the call). A part that is turned, flipped top to bottom or empty (no
// rows, or no columns: a source width of 0 or under) gets no copy, and so does one with a number that is not finite,
// its own or its far corner's or the view's or a copy's; its columns are never cut here (the piece's clip does that).
//
// What the adapter does with these numbers (neither case below has been drawn on a console).
// Every value made here is a binary32 with one rounding an operation, so a number that is whole in exact arithmetic
// can come out a float step to either side of it.
//   - PANEL_BOTTOM. A moved vertex is where its line from the apex meets the target, rounded: the x' of a vertex
//     whose exact place is 244 can be 243.99994. The adapter hands the moved vertices on as the floats they are,
//     through the transform and the conversion the call's own vertices go through. Where a backend wants a whole or
//     a fixed-point number, the vertex is rounded to nearest in the backend's own sub-pixel unit, never floored or
//     truncated to a pixel (a floor would draw that edge a pixel off). A moved vertex can be far outside every
//     panel (a shape that is nearly level: over a hundred million units): the adapter clips to the piece's
//     rectangle, or leaves it to the backend's scissor, before any conversion to a narrower type.
//   - REFLECT. Copy k's rows are from line k to line k + 1, line k being y + k h, one sum (layout revision 14; until
//     then the line two neighbours meet on was worked out twice, by two sums, and with a fraction, a ys of 1.1, the
//     two could be a float step apart). The line two neighbouring copies meet on is one number. The adapter draws
//     each copy by its own numbers through the conversion the call's own part goes through (round to nearest in the
//     backend's sub-pixel unit), and the backend's edge rule gives each row to one copy: the line is one edge. It
//     never tests a pixel's centre against the float lines itself and never floors a copy's edge to a row.
// A preview that fills pixels from these floats itself keeps the same rules.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "compose.h"
#include "compose_pack.h"

#define COMPOSE_EXTEND_VIEW 240          // the PC view's rows
#define COMPOSE_EXTEND_POINTS 4          // the most vertices of a PANEL_BOTTOM shape (a line 2, a triangle 3)
#define COMPOSE_EXTEND_REFLECT_FIRST (-3)
#define COMPOSE_EXTEND_REFLECT_LAST 5
#define COMPOSE_EXTEND_REFLECT_MAX 16    // the most copies one piece can show (8 copies, each above and below)

// How the caller's unit meets the PC rows.
typedef struct {
    float top;      // the PC view's first row line (the frame's viewY; 0 in PC pixels)
    float perPixel; // the caller's units to a PC pixel (the frame's cy; 1 in PC pixels)
} ComposeExtendView;

// A part of a texture as a sprite-part call draws it: the source rectangle (texels of the call's frame), where its
// first corner goes, and the scales. A negative scale draws the other way from (x, y).
typedef struct {
    float sx, sy, sw, sh;
    float x, y;
    float xs, ys;
} ComposeExtendPart;

// Whether `mode` (a resolver's extend without its linger bit, as Compose_caseExtend gives it) is one this file makes
// geometry for. COMPOSE_EXTEND_NONE is not: the call's own geometry is drawn.
bool ComposeExtend_known(uint32_t mode);

// The PC row line `row` in the caller's unit.
float ComposeExtend_line(const ComposeExtendView* view, float row);

// PANEL_BOTTOM's target line for a draw: the line after the last PC row any of its pieces shows on the bottom panel
// (a TRANSLATE piece with rows to show). False when the draw has no such piece: its shapes are left as they are.
bool ComposeExtend_bottomTarget(const ComposePiece* pieces, uint32_t count, const ComposeExtendView* view, float* target);

// PANEL_BOTTOM. `xy`: the shape's `points` vertices, x then y each (2 to COMPOSE_EXTEND_POINTS). Writes the shape to
// draw to `out` (the same vertices in the same order: moved, or as they were) and returns whether it moved any.
bool ComposeExtend_panelBottom(const float* xy, uint32_t points, const ComposeExtendView* view, float target, float* out);

// REFLECT. The copies of `part` one piece shows, to `out` (COMPOSE_EXTEND_REFLECT_MAX of them); returns their count.
// A copy has the part's columns (sx, sw, x, xs unchanged) and its own rows (sy, sh, y, ys; ys below 0: mirrored).
uint32_t ComposeExtend_reflect(const ComposeExtendPart* part, const ComposePiece* piece, const ComposeExtendView* view,
                               ComposeExtendPart* out);

// MIRROR_LEFT replaces an upright sprite by its displayed left half and its horizontal reflection. `origin` is the
// source column at the draw's pivot. Native draws sample the first room pixel's centre, half a room unit into each
// native column. The seam is halfway between the sample in the pivot's column and the preceding sample. Both halves
// keep their y placement and scale. `left` is the view origin, `px` its room units per native pixel.
void ComposeExtend_mirrorLeft(const ComposeExtendPart* part, float origin, float pivot, float left, float px,
                              ComposeExtendPart out[2]);

#ifdef CTRPORT_TWOCAM
// REFLECT view windows shared across a strip run. Prepare once per camera.
typedef struct {
    float window[2][2];
    float first, last;
    uint32_t open;
} ComposeExtendReflectPrep;

bool ComposeExtend_reflectPrep(const ComposePiece* piece, const ComposeExtendView* view, ComposeExtendReflectPrep* prep);
uint32_t ComposeExtend_reflectFast(const ComposeExtendPart* part, const ComposeExtendReflectPrep* prep, ComposeExtendPart* out);
#endif
