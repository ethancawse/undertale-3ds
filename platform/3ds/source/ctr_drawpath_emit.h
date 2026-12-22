// The draw path's emission interface: everything a piece kind's file may call, and the rules it
// keeps. A contract. ctr_drawpath.inc implements it the immediate way (each change of placement is a
// flush, and each change of panel a real bind); the same entries can be implemented as packets on two streams, and a
// kind's file does not change for it. So a kind's file touches the renderer through these entries and through the
// renderer's table (ctrVtable) only, and what it must never do is listed at the end.
//
// A kind's file (ctr_drawpath_<kind>.inc, included by ctr_drawpath.inc into ctr_renderer.c) defines
//     dp<Kind>Ask    reads the piece alone, draws nothing: CTR_PLACE_DONE when the kind draws such a piece, else the
//                    kind's own refusal (ctr_place_piece.h, CTR_PLACE_NO_*)
//     dp<Kind>Piece  called only after Ask said CTR_PLACE_DONE: draws the piece and answers CTR_PLACE_DONE, or sets
//                    its placement and answers CTR_PLACE_EMIT (the producer then makes the game's call once), or
//                    answers a refusal, having drawn nothing of the piece
// and, when it keeps something over more than one piece (a group's run), the optional entries of DpKind below.
// All its functions are DP_CODE. It adds no .data and no .bss: what it keeps is in DpState, which the core owns,
// or in a block it takes through dpBlock.
#pragma once

#include "ctr_place_piece.h"

// (An entry no kind calls yet is not a warning: unused.)
#define DP_CODE __attribute__((noinline, noipa, unused, section(".text_drawpath")))

typedef struct DpState DpState; // the core's; CtrRenderer is ctr_renderer.c's, which includes this at its end

enum { DP_MOVE, DP_FILL, DP_GROUP, DP_TRANSFORM, DP_ALPHA, DP_REPLAY, DP_KINDS };
typedef struct {
    const char* name;
    uint32_t (*ask)(const CtrPlacePiece* p, uint32_t once, uint32_t emitted);
    uint32_t (*piece)(CtrRenderer* r, DpState* d, const CtrPlacePiece* p);
    // Optional (null: not wanted). `draw`: at every game draw's first bracket of a frame this backend draws, before
    // the draw's pieces, the kind's or not (a group's run ends at a draw with no group piece: at its end). It may draw (a
    // finished run's picture), and it answers CTR_PLACE_DONE or a refusal the kind's own state gives (no target, a
    // run it cannot end): the core then refuses every piece of that draw with it, nothing of the draw drawn. `end`:
    // at the frame's end, before the core takes the last placement off, and before a refusal ends the interval (a
    // run still open is shown or dropped here; no draw follows it in this frame from this backend).
    // `note` is a `draw` that cannot refuse. It answers nothing, and what it may change is a closed list, which
    // tools/analysis/test_drawpath_rows.py certifies (note-effects: any other write fails it): its own kind's block
    // (dpBlock) and what that block owns outside the core (the group's target in VRAM). Nothing else of DpState or of
    // the renderer: it refuses nothing, opens nothing, draws nothing and admits nothing. It reads of the draw `sequence`,
    // `object`, `pieces` and (only with something open) `list`, and a second call with the same draw changes nothing.
    // A kind has one or neither. A batch of rows (ctr_drawpath_rows.h) is taken only while every registered callback
    // is a note; its row 0's notes are called once it is certified and its set is in force (a batch declined before
    // that has called none), each later row's before that row's calls.
    // One draw does not reach `draw` or `note`: a repeat of the last listed draw (plain moves only, the same pieces, their set
    // still in force) while no kind holds anything open through dpOpen. The core lists it at its equal-draw test,
    // before anything else of the bracket. A kind that must see every draw holds dpOpen while it does.
    uint32_t (*draw)(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw);
    void (*note)(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw);
    void (*end)(CtrRenderer* r, DpState* d);
    // Optional. `other`: called only while the kind has said through dpOpen that it holds something open (a run), and
    // before anything else reaches a panel or the application image: before a piece of another kind is asked to draw
    // (a PASS too, before the core leaves its placement), and at the first bracket of a clear or of a draw on a
    // surface, and at the first bracket of a draw of no pieces (a group run ends at a draw outside it: compose.h
    // "Alpha"). The group kind's run is not ended by a panel's piece of another kind (the core asks dpGroupAside
    // first: such a piece is drawn as it comes, and the run ends at the game's draw boundaries). It ends what is
    // open (a run's picture drawn) and answers
    // CTR_PLACE_DONE, or a refusal, which becomes the piece's answer (nothing of the piece drawn; at a clear or a
    // surface draw, the frame's: the core refuses it there). A refusal and the frame's end still come to `end`.
    uint32_t (*other)(CtrRenderer* r, DpState* d);
} DpKind;
// What a kind holds open (`other` is called while it is): set when a run opens, cleared when it is drawn or dropped.
static DP_CODE void dpOpen(DpState* d, uint32_t kind, bool open);

// ===[ Placing ]===
// A placement says where what the renderer's table draws next lands: a panel's target, a transform from PC pixels
// to that panel's pixels, and a clip in panel pixels. It stays in force until the next placement, dpLeave, or the
// frame's end; the core flushes what is batched under the one before. The answers:
enum {
    DP_PLACED = 0, // in force
    DP_EMPTY = 1,  // the clip holds no pixel of the panel's target: nothing to draw, and nothing was set
};
// or a refusal (CTR_PLACE_NO_STATE: the renderer is not drawing the application image; CTR_PLACE_NO_X, _NO_Y: a move
// the projection would carry, and the game's projection is not the one in use).
//
// dpPlace: the piece's panel and clip, the call's geometry moved by (mx, my) panel pixels (a moved piece passes
// p->m[4], p->m[5]). How the move is made is the core's choice, and a kind never depends on it:
//   - whole pixels by the viewport's corner, a part of a pixel by the projection: Original's pixels for every pixel
//     the PC view holds ("A Split lift by the viewport's corner gives Original's pixels and clips at the view's
//     edge", docs/3ds-hardware-2.md). Taken when the clip is inside the moved view, or the draw's ink is known to be;
//   - else the whole move by the projection under the target's own viewport, which also shows the ink the PC view
//     does not hold: the composer's piece is the call's geometry cut by the clip alone, never by the PC view.
// The scissor is the clip, inside the game's own scissor moved with the picture (one the game asked for: the view's
// own port, which the renderer keeps in the same fields, cuts no piece).
// dpPlace is for the game's call of the draw between the brackets: it reads that draw's ink. Geometry of the kind's
// own (a group's picture) goes under dpPlaceM, which asks nothing of the view.
static DP_CODE uint32_t dpPlace(CtrRenderer* r, DpState* d, const CtrPlacePiece* p, float mx, float my);
// dpPlaceFill: the piece's panel with no move, the target's own viewport, and the clip alone as the scissor (the
// game's scissor does not cut a fill: "over exactly clip"). What is drawn next covers the clip when its geometry does.
static DP_CODE uint32_t dpPlaceFill(CtrRenderer* r, DpState* d, const CtrPlacePiece* p);
// dpPlaceM: the call's geometry through all of `m` (ctr_place_piece.h: PC pixels to panel pixels; a scale, a shear,
// a turn), by the projection under the target's own viewport, the clip alone as the scissor. No vertex is changed
// on the CPU, so a call that flushes in its middle is still placed whole. flags: DP_M_NEAREST, every texture drawn
// under the placement is sampled nearest ("stretched art uses nearest-neighbour sampling at native resolution"):
// the renderer's override, and Smart smoothing's averaging off while the placement is in force (smart.active
// cleared, put back when it leaves), since Smart sets its own linear filter inside the game's call (DP_M_NEAREST_WHOLE
// says the core keeps both). DP_M_GAME: the geometry is the game's call's own, so the game's own scissor cuts it:
// carried through an `m` that only scales, mirrors and moves (the scissor's rectangle through m), and the piece
// refused (CTR_PLACE_NO_CLIP) when m turns or shears it. Without DP_M_GAME (a kind's own picture, already cut) the
// game's scissor is left out, and counted when it was on.
enum { DP_M_NEAREST = 1, DP_M_GAME = 2 };
#define DP_M_NEAREST_WHOLE 1
static DP_CODE uint32_t dpPlaceM(CtrRenderer* r, DpState* d, const CtrPlacePiece* p, const float m[6], uint32_t flags);

// ===[ A target of the kind's own (a group's) ]===
// dpPlaceOn: a target the kind made, with the game's picture at its PC place: no move, the game's projection and
// viewport as Original sends them, the scissor `clip` (PC pixels, half-open) inside the game's own scissor. What the
// renderer's table draws next lands on it as Original would draw it on the application image. The bind is the
// core's (the kind never binds: in stage 1b this is where the side stream is spliced before a foreign bind), and
// the next dpPlace or dpLeave binds a panel's target or the route's back.
//   The target is the kind's to make, once (never inside a frame once anything ships: at boot, or at the interval's
// start), of a fixed size, its VRAM counted in the kind's READY. Its frame is the half view's (the application
// target's frameBuf width and height) with rows added or taken: `rows` (top, bottom: the PC rows of the half view
// the target holds, half-open; top may be negative; null the half view's own, 0 to its height) puts PC row `top`
// at the target's row 0, by the viewport's corner and the game's scissor moved down -top rows and the clip with them.
// The viewport's and the scissor's y are measured from the frame's far row (the bound target's frameBuf height), so
// the target's height and `top` change those two words, and nothing else of Original's words depends on the target.
// The projection's volume is still the PC view (docs/3ds-hardware-2.md: the corner shows nothing the view does not
// hold), so rows outside the view hold no ink this way.
//   DP_ON_COVERAGE: while the placement is in force, every draw the renderer sends is drawn with a blend word whose
// colour half (equation and factors) is the one the renderer set, and whose alpha half stores coverage on a target
// cleared to nothing (compose.h, rev 17 as corrected; equation ADD in both halves):
//     R1  colour (SRC_ALPHA or ONE, ONE_MINUS_SRC_ALPHA)  ->  alpha (ONE, ONE_MINUS_SRC_ALPHA)
//     R2  colour (SRC_ALPHA or ONE, ONE)                  ->  alpha (ZERO, ONE)
//     R3  colour (ZERO, ONE)                              ->  alpha (ZERO, ONE)
// With its own alpha factors a straight or a Smart (premultiplied) draw would store a^2 where its alpha is a part of
// one, and an additive one coverage it does not have. A draw under any other blend (one, zero; blending off; another
// equation) is drawn with the renderer's word unchanged and counted: dpCoverageBad, a count since the program's
// start that the kind reads at a run's start and end, and the kind then does not show that run. The rewrite is at
// the one place every draw passes (the draw itself, through citro3d, while the placement is in force), so every
// writer of a blend word is covered; the renderer's blend STATE (what the game reads back) is never changed. Only
// the kind's own target is drawn so: game surfaces, the renderer's caches and the panels keep Original's words.
//   DP_ON_CLIP: the scissor is `clip` alone, not inside the game's (a clear of the kind's own box).
//   DP_ON_INK (a CTRPORT_DRAWCHECK build only): as DP_ON_COVERAGE, but the colour half's source factor is ZERO (every
// call's colour black): on a target cleared opaque white, 255 - what a run leaves is the coverage A exactly.
enum { DP_ON_COVERAGE = 1, DP_ON_CLIP = 2, DP_ON_INK = 4 };
static DP_CODE uint32_t dpPlaceOn(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, const int16_t rows[2], const int16_t clip[4],
                                  uint32_t flags);
static DP_CODE uint32_t dpCoverageBad(const DpState* d);
// Whether the blend the renderer holds now (the game's, for the call to come) has a rule: a kind asks before it
// places a piece under DP_ON_COVERAGE, and refuses the piece when it has none, so that nothing of it is drawn (a
// blend changed inside the call is still counted by dpCoverageBad).
static DP_CODE bool dpCoverable(const CtrRenderer* r);
// dpLeave takes the placement off: what is batched is drawn, the projection and the bound target are the ones the
// existing route believes in, the game's viewport and scissor are back.
static DP_CODE void dpLeave(CtrRenderer* r, DpState* d);
// The frame as the producer gave it at its start: `groupPieces` is where a finished run's picture goes. Its caller
// passes a box that holds ALL the run's pixels (a text's ink or font box, never the call's corner).
static DP_CODE const CtrPlaceFrame* dpFrame(const DpState* d);
// A picture the kind holds (its target's texture) is placed by dpPlaceM for the answer piece (DP_M_NEAREST: its
// texels are the pixels), then drawn by dpDrawOwn; the run's box on the kind's target is then cleared by dpClearOwn.
// dpDrawOwn: src is a PC rectangle (x0, y0, x1, y1, half-open, PC pixels: the producer's `source`), drawn once under
// the placement in force as one quad at PC pixels src, its texels those of tex the target's rows `rows` hold there
// (as dpPlaceOn: PC row top is the texture's row 0, so PC row y is texel row y - top; null: top 0, the half view's
// rows), its colour q in all four channels, under premultiplied source over
// (ONE, ONE_MINUS_SRC_ALPHA). The core tells DP_HAZARD_READ first, draws what is batched under its own state, sets
// the blend through the renderer's blend state (its word goes with the quad's draw, never after a draw), draws the
// quad through citro3d, and puts the game's blend state back the same way; the texture unit it bound is re-sent by
// the renderer's next batch. CTR_PLACE_DONE, or CTR_PLACE_NO_GROUP when the renderer's state is one the quad cannot
// be drawn plainly under (a shader, fog, a palette, an alpha test, a colour mask; nothing is drawn then).
static DP_CODE uint32_t dpDrawOwn(CtrRenderer* r, DpState* d, const C3D_Tex* tex, const int16_t rows[2], const int16_t src[4], uint8_t q);
// dpClearOwn: the box (PC pixels, half-open) of the kind's own target (its rows `rows`, as dpPlaceOn) set to `color` (the game's 0xBBGGRR) and
// `alpha` (0 to 1; a run's target: 0 and 0, nothing): placed as dpPlaceOn with DP_ON_CLIP, then one rectangle past
// the box under blending off, drawn as dpDrawOwn draws (DP_HAZARD_TEXELS first, what is batched drawn first, the
// blend through the renderer's blend state and back). The placement stays on the target. CTR_PLACE_DONE, or
// dpPlaceOn's or dpDrawOwn's refusal (nothing drawn).
static DP_CODE uint32_t dpClearOwn(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, const int16_t rows[2], const int16_t box[4],
                                   uint32_t color, float alpha);

// ===[ The draw check's pictures (a CTRPORT_DRAWCHECK build only) ]===
// dpCheckWanted: the draw check asks for pictures in this frame: its drawcheck.txt "dump a b" names the producer's frame numbers
// (CtrPlaceFrame.epoch, m0b's "frame N"), which tell a held pass from the next (the game's frame does not), and the
// dumps and the "dpgroup:" lines carry the same number.
// dpCheckDump: rect (half-open, the target's own pixels, made whole 8 x 8 tiles outward and cut to w x h) of target
// read back as it is after everything drawn so far: the placement is left, the frame split (as splitFrame does, with
// room for the copy: DP_HAZARD_SPLIT), the copy queued (CtrDrawcheck_dump: written out on a later frame), the
// renderer's state applied again. The header's kind, run, copy and panel are the caller's (drawgroup_check.py).
// dpCheckControl: what the draw check's group arm asks the group target to hold (0 the run's layer; 3 BLACK: the
// calls with Original's words on opaque black; 4 INK: the calls under DP_ON_INK on opaque white).
#ifdef CTRPORT_DRAWCHECK
static DP_CODE bool dpCheckWanted(const DpState* d);
static DP_CODE void dpCheckDump(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, uint32_t kind, uint32_t run, uint32_t copy, uint32_t panel,
                                const int16_t rect[4], int16_t w, int16_t h);
static DP_CODE uint32_t dpCheckControl(void);
#endif

// ===[ A piece of a call that can be made once (a replay) ]===
// The core notes, each time a piece answers CTR_PLACE_EMIT, where the call's vertices start; after the producer's
// call they are the batch's vertices from there on. dpAgain draws those same vertices once more under the placement
// that is in force now (set by dpPlace, dpPlaceFill or dpPlaceM since the call), with the state the call drew them
// under: CTR_PLACE_DONE, or CTR_PLACE_NO_REPLAY when it cannot (the call drew in more than one batch, or drew with
// more than a batch's own state). Stage 1a: its body is the replay kind's file's (the batch drawn, then the same
// range drawn again). Stage 1b: one more packet for the same vertex range, the core's.
static DP_CODE uint32_t dpAgain(CtrRenderer* r, DpState* d);
// Where the draw's last emitted call starts: the vertex number and the batch's first vertex when the piece answered
// CTR_PLACE_EMIT (both 0xFFFFFFFF: no call of this draw was emitted).
static DP_CODE void dpCall(const DpState* d, uint32_t* vertex, uint32_t* batch);

// ===[ Counting, and memory ]===
// A piece that draws nothing (its fill's texel is clear): counted, for the log.
static DP_CODE void dpNothing(DpState* d);
// A zeroed block the kind keeps for the life of the program, by kind: taken once (the test build: at first use; before
// anything ships: at boot, from a fixed size). Null: no memory, and the kind refuses.
static DP_CODE void* dpBlock(DpState* d, uint32_t kind, uint32_t bytes);

// ===[ What a deferred packet must not outlive (stage 1b's splice points) ]===
// In stage 1b a packet on the side stream holds a texture's address and a vertex range until the stream is spliced.
// So a kind's file tells the core BEFORE it does any of these itself (what it does through the renderer's table or
// through bindTarget after dpLeave is already told):
enum {
    DP_HAZARD_TEXELS = 0,   // a write to texture memory: an upload, a cache load or eviction, a glyph or text-cache
                            // update, a copy or a clear or a fill of a texture-backed target
    DP_HAZARD_FREE = 1,     // a texture's free
    DP_HAZARD_BIND = 2,     // a target bind that is not a placement's
    DP_HAZARD_SPLIT = 3,    // a frame split, or a call for command room
    DP_HAZARD_VERTICES = 4, // the vertex buffer recycled or rewound
    DP_HAZARD_READ = 5,     // a batch or a read that samples a panel's target, or a target of the kind's own
    DP_HAZARD_ADDRESS = 6,  // a texture's address changed (mirrors released)
    DP_HAZARDS = 7,
};
// Stage 1a: counted (the log says how many met a placement in force). Stage 1b: the side stream is spliced first.
static DP_CODE void dpHazard(CtrRenderer* r, DpState* d, uint32_t hazard);

// ===[ What a kind's file never does ]===
// - The blend rule. It never writes a blend word itself (no C3D_AlphaBlend, no applyBlend) and never asks for one
//   at a move or at a change of panel or target. A blend it needs is set through the renderer's own blend state,
//   as the game's is, and reaches the GPU with the next draw's state; the game's blend comes back the same way, with
//   the game's next draw. No blend word goes straight after a draw, anywhere in the frame, flush or no flush around
//   it (the stray ember pixel, docs/3ds-hardware-2.md: the draw's last pixel is blended with the new word). So the
//   last word a kind leaves behind a draw, and the last word of a packet, is never a blend word; a change of blend
//   travels with the next draw's state. The core's entries above write a viewport, a scissor, a projection and a
//   bind, never a blend word, and the core takes back a blend word the renderer left at the buffer's end before
//   each piece (dpBlendGuard).
// - It never binds a target (a panel's or its own), never calls C3D_FrameDrawOn, and never sets a viewport, a
//   scissor or a projection but through the entries above. It never sets up or restores a clip for one sprite: a clip is a
//   placement's, shared by every draw under it.
// - It never reads or changes a vertex already in the batch (a call can flush in its middle), and never keeps a
//   pointer into the vertex buffer or a texture's address over a draw.
// - It never draws a piece partly: an answer of 16 and up means nothing of the piece was drawn.
// - It never samples a panel's target, and never reads a texel on the CPU.
