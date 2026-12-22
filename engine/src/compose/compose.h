#ifndef _BS_COMPOSE_H_
#define _BS_COMPOSE_H_

// The screen composer. Implementation: compose.c.
//
// What it is: a pure function library that says where each game draw lands on the two panels. It replaces the
// run-time routing of platform/3ds/source/z_battlesplit.c. It draws nothing, owns no GPU state, reads no game state
// and allocates nothing. Host tests, the host preview and (later) the console link the same file.
//
// The three calls, in the order a caller makes them:
//   Compose_admitInterval   once per interval (a room or an encounter), before its first write: this route, or a reason
//   Compose_frame           once per frame, after its Step and before its Draw: the frame's windows, placement table,
//                           touch map, next latch
//   Compose_resolve         once per logical game draw, in Draw order: the draw's ordered pieces
//   Compose_endFrame        once per loop pass, after the coming Step's input is sampled and before that Step: whether
//                           the game is held this pass (a declared hold), and the latch for the next Compose_frame
//   Compose_groupPieces     at the end of a run of draws that went to the group target: where its picture goes
//   Compose_groupRows       at the admission: the PC rows the group target holds (above PC row 0 too)
// plus two pure helpers the present and input side call with the frame they actually showed:
//   Compose_touchToPc       a bottom-panel sample to PC image coordinates, through a given frame's map
//   Compose_readPlan        where a read of the application image finds PC's history right now: one panel's sampling
//                           map holding the whole asked rectangle, or nowhere (a fault: admission is where a read that
//                           cannot be answered is refused)
//   Compose_probeSpec       what the runtime samples for each of an interval's frame probes (Compose_probeOneLive:
//                           whether its sampler fails on a second live instance)
//
// Rules the implementation keeps (each is a test):
// - Pure and bounded. All memory is the caller's. No call keeps a pointer into game (GML) state: every input is copied
//   or read during the call only. The only pointers results hold point into the caller's own ComposeFrame.
// - Compose_resolve allocates nothing, loops over at most COMPOSE_MAX_PIECES pieces and COMPOSE_MAX_CHAIN resolvers,
//   and does only table lookups plus the comparisons its resolver kind names. Budget: a mean of 500 ARM instructions
//   or fewer per game draw in the worst phase.
// - Order. Pieces come back in emission order (copy 0 first). Within one panel a backend must keep submission order
//   (PC draw order: what the box covers stays covered). Pieces on different panels never overlap, so a backend is
//   free to order them across panels.
// - Backend-agnostic. A piece names a panel, an offset, a clip and a copy index and nothing about targets. One render
//   target holding both windows adds the window's origin to the offset; two targets bucket by panel.
// - The class state advances only through Compose_commit, once per logical draw, in Draw order. A GPU batch split, a
//   second eye or a repeated present never calls it.
// - One picture, one history. The composer never asks for a hidden unplaced copy of a draw,
//   a replay or any storage no panel shows. A scene whose declared reads cannot be answered from one sampling map is
//   refused at admission, before its first write, and the existing route keeps the whole interval.
// - Coverage and history are proved before the first write, or the interval is refused. A read is answered only when
//   one panel holds every asked pixel as PC has it: the baseline (a clear in this interval), every write since, no
//   other map's write over it, no port rectangle in it. "Nothing written" (EMPTY) is said only when that is known.
// - When probes are sampled. Compose_frame's probes are the game's state after ALL of the frame's Step events (Begin
//   Step, alarms, Step, End Step and the cleanup after them) and before its first Draw event: between Runner_step and
//   Runner_drawPre (engine/src/loop.c's frame loop, and platform/3ds/source/main.c's on the console).
//   Never the frame before's state: a value the game writes in Step of frame N
//   moves frame N's Draw. A LATCHED probe is worked out inside Compose_frame from those same samples, so it is at the
//   same point.
// - One Compose_frame a game Step, drawn or not. This is a rule the result rests on, not a precaution. A latch is an
//   edge in the game's steps, and the loops do run a Step with no Draw, two ways: the frame-skip option
//   (runner->drawSkip), and the loop's own render gate (engine/src/loop.c shouldRender, false on a Step when the
//   free camera is switched off, for one). A fact that is true for one Step must not be lost because that Step was
//   not drawn, so the sampling and this call belong with the Step, outside any "if this frame is rendered". On such a
//   Step the caller samples at the same point, calls Compose_frame, keeps frame.next as the latch and uses nothing
//   else of the answer; the next drawn frame then starts from that latch. (Admission refuses the frame-skip option as
//   a display state, COMPOSE_REFUSE_DISPLAY; the render gate is no option and nothing refuses it.) A frame drawn
//   again with no Step between (a pause) gives the same samples and the same latch back: calling again changes
//   nothing.
// - A runner restart ends the interval. The runner numbers its instances again from the start (runner.c's id
//   allocator), so an id seen before the restart can name another instance after it, and inside one interval the
//   composer could not tell them apart. The caller admits again after a restart and starts from a zeroed
//   ComposeLatch and ComposeClassState.
//
// Arithmetic: binary32, every operation rounded once, in the order written in the comments below. The file is built
// with -fno-fast-math -ffp-contract=off on every platform (the console's default is -ffast-math), so host and console
// agree bit for bit. Comparisons are on the caller's own floats, never on converted copies.
//
// COMPOSE_ABI is provisional (0.x) until the five M0a fixture families pass (architecture §6, module 2).

#include <stdbool.h>
#include <stdint.h>

#include "compose_two.h"

#define COMPOSE_ABI 0x00000005u // 0.5; a recording's header.composerAbi
                                //
// While an ABI is open (0.5 is): one more on any change to the layout of a struct of this
// header or compose_pack.h, or to what a member or a pack field means. A recorder or an adapter that copies these
// structs checks it. It stops moving when the ABI is closed. A pack carries its builder's (ComposePackHeader.schema,
// its high half), and Compose_openPack refuses a pack of any other revision: COMPOSE_REFUSE_PACK_INVALID, every scene
// on the existing route.
// ComposeFrame.readInk is an adapter-owned runtime pointer in reserved7, never packed or recorded. It does not
// change the published offsets or pack revision.
//   1              the first 0.5
//   2              ComposeFrame.touchMenu (in 72 of reserved7's bytes)
//   3              ComposePackProbe: a press probe's speedProbe, prevProbe and atLeast (the state it counts in)
//   4              ComposePackHold.expect is a node (it was a probe); COMPOSE_LATCH_LEFT. Also since 3, with no
//                  struct changed: GATED and LANDS on a fading plane's templates, a FILL template of
//                  one named panel: a pack of this builder is refused by a runtime of 3
//   5              ComposeOperands.quad (one of its reserved bytes); ComposePackResolver.texelsW and .texelsH (its
//                  reserved1). A sprite call takes a fill only through a row that names its sprite and says how.
//                  Also, the revision is in ComposePackHeader.schema
//   6              ComposePackResolver.at on a TWO_ENDPOINT row is a COMPOSE_TWO_TOP_* (it was 0): a hazard's own
//                  top piece waits as a table placement's does
//   7              ComposeLatch.overrun (two of its reserved bytes): the chains whose holds passed their limit, each
//                  kept (it was the one chain of ComposeLatch.hold, which the next hold to engage took over)
//   8              ComposePackResolver.at on a TWO_ENDPOINT row: COMPOSE_TWO_PC_ROWS, the row an effect reads
//   9              the one-panel place: ComposePackExt.sideProbe (one of its reserved bytes), COMPOSE_PHASE_ONE,
//                  _ONE_FROM and _SIDE, COMPOSE_TEMPLATE_RIDE, _TOP_ONLY, _NOT_TOP and _AFTER, ComposeLatch.side (its
//                  reserved byte)
//  10              the operators. ComposePackProbe is 44 bytes (.sample, .indexProbe, .first, .index): the sample
//                  flags are .sample for every kind (they were a NAMED probe's .anchor). Kinds COND, ROWS and PRESS
//                  (a press was a NAMED probe); INSTANCE anchors ALARM, VISIBLE, IMAGE_ALPHA and IMAGE_INDEX.
//                  ComposePackTest and ComposePackExt.testCount; ComposePackRule is 8 bytes, over tests.
//                  COMPOSE_MAX_PROBES is 64 (a game value a test names in place takes a slot), so every mask
//                  over probe slots is 64 bits: ComposeProbes.have (at 24, after a reserved word; 544 bytes),
//                  ComposeSourcePlan.probesAvailable (at 8; 24 bytes), ComposeLatch.glatch (at 64, .rise at 72; 80
//                  bytes: a latch's bit is its probe's slot) and ComposeFrame.probeHave, which is at the frame's
//                  end with .probe; every member of ComposeFrame after .next is 16 bytes on. ComposeProbeSpec
//                  is 36 bytes (.indexProbe, .index)
//  11              who created an instance, and the lingering copy. ComposePackHeader.createCount and .siteCount
//                  (its reserved word) and the ComposePackCreate rows after the directory; ComposeSite.object can
//                  be a site object (Compose_siteObject). COMPOSE_EXTEND_LINGER in ComposePackResolver.extend
//                  (Compose_caseExtend answers without it); ComposeLingerSnap, ComposeLingerCopy, ComposeLingerPool
//                  and the Compose_linger* calls. COMPOSE_ROWS_LAST: a ROWS probe that keeps its last value while
//                  a probe is missing, in ComposeLatch.rows and .rowsHeld (its reserved word at 76); a ROWS
//                  probe's run is 63 tests at most. ComposeProbes.fault (its reserved word at 20): a GLOBAL that
//                  is not sampled is no COMPOSE_FRAME_PROBE any more, a sampler that failed is ("Not there, and a
//                  fault"). COMPOSE_LIFT_ROWS
//  12              ComposeLingerCopy.resolver (two of its reserved bytes): a copy is the
//                  row's that answered its first draw, and its waiting piece waits for a landing piece the copy
//                  itself shows. Compose_endFrame: a sampler that failed and an END probe of the port's own (NAMED,
//                  COUNT) that is not sampled end a hold in force (no COMPOSE_LATCH_HELD in *next, OVERRUN with its
//                  chain) and start none; a held frame without those probes is COMPOSE_FRAME_PROBE; END latches
//                  step in a scene without holds. ComposeMemory.block is aligned to COMPOSE_BLOCK_ALIGN (8). At the
//                  one-panel place on the top panel a hazard's table piece there is COMPOSE_PIECE_LANDS, not GATED
//  13              ComposePackHeader.checksum is of the whole file, its own four bytes taken
//                  as 0: the header is under it (a count or a key that lost a bit is no other pack's). No structure,
//                  size or offset changed. (Since late in 12: Compose_openPack refuses a file with bytes
//                  no directory row owns and create rows that name another number of sites than the header's, and a
//                  row just under a half rounds down: compose.c, nearest)
//                  COMPOSE_FEATURE_TRACK, with no revision of its own (a pack without one is revision 13's byte for
//                  byte, and a composer from before it refuses a pack with one by the bit): a ROWS probe with
//                  COMPOSE_ROWS_TRACK in its `anchor` is a lift that follows its box at a rate, kept in
//                  ComposeLatch.rows. COMPOSE_COUNT_ANY in a COUNT probe's `anchor`: read as a truth only
//                  COMPOSE_FEATURE_DRAW_SITES, with no revision of its own in the same way: the ComposePackDraw rows,
//                  Compose_drawSite, Compose_drawSiteEntry and Compose_drawSiteRow, and ComposeSourcePlan.drawSites
//                  (its reserved byte: a caller that leaves it 0 is refused the scenes that need it, and no other)
//                  COMPOSE_FEATURE_SITE_SET, with no revision of its own in the same way, and with every pack that
//                  has draw rows: an object's rows are every call that can draw it (a row whose site is the object:
//                  a call no scene scopes). COMPOSE_SITE_UNKNOWN from Compose_drawSite, COMPOSE_CODE_NONE as its
//                  `code`, COMPOSE_FAULT_SITE in ComposeProbes.fault. A pack with draw rows from before the bit is
//                  refused (PACK_INVALID): its rows were only the scoped calls
//  14  (this)      the play change a scene names. ComposePackScene.play (the scene is 44 bytes): the number of the
//                  declared play change the scene's picture is made for, 0 for none. ComposeSourcePlan.play (its
//                  reserved word): the play change the caller runs in the interval. A scene is COMPOSED only where
//                  the two are one number (else COMPOSE_REFUSE_PLAY): a caller that leaves it 0 is refused the
//                  scenes with a play change, and no other. Compose_scenePlay. ComposeAdmission.play (after
//                  .detail: on ARM .interval and the members after it are 4 bytes on)
//                  Which draws a resolver row is for, written by the builder as one comparison:
//                  ComposePackResolver.key and .mask (a draw's event, call and sprite in one word) in place of
//                  .event, .call and .sprite, and .known (a bit for each bounds convention the row takes) in place
//                  of .bounds; .at and .past are bytes. The row is 32 bytes still, and every member of it but the
//                  texels is somewhere else. The rule is the one it was, but for two draws no port makes: a sprite
//                  index past 0xFFFE is no row's sprite (a row names 0 to 0xFFFE), and bounds whose kind is no
//                  COMPOSE_BOUNDS_* are known to no row (they were known to a row that takes any)
//                  When a hazard's instance has landed ("The top copy of a hazard"): with a draw that is WHOLE on a
//                  landing piece, for the instance's later draws. It was: with a draw that keeps one, for that
//                  draw too. No structure changed; ComposeResolved.landed and ComposeOperands.landed are the bit
//                  as before
//                  The tall arena's rows above the lift (the builder's pieces; no structure changed): PC rows
//                  [0, lift) of a draw are on the top panel at the band's offset, PC row y at row top_row + y, by
//                  a ROWS template whose clip ends at the lift's row. They went on up the stacked column (row
//                  240 + hinge - lift + y), under the hinge while the lift was no more than its rows. The column's
//                  piece is a TOP_ONLY template now, of the frames that ride to a one-panel place.
//                  COMPOSE_MAX_TEMPLATES is 96 (64): a scene with such a place has both
//                  A hazard's top copy in the layer space (the builder's piece again): the PC rows above the lift
//                  at the band's offset, panel rows [0, top_row + lift), where it was the arena's piece on up the
//                  stacked column. A layer arena's lift is under the hinge's rows on the consoles, so every PC row
//                  above it was behind the hinge: a hazard that rose out of the bottom panel was on no panel
//              15: a fixed place that takes the view's offset (G20's and G45's grid, G48's HUD; no structure
//                  changed): COMPOSE_TEMPLATE_PROBE_LESS (template flag 128) takes the offset's probe rows less, and
//                  an offset's probe may be a ROWS probe (one against the view: its rows are the view's, as the
//                  band's are under a close seam). A template with flag 128 is refused by 14
//                  COMPOSE_FEATURE_DRAWN_EXTENTS, with no revision of its own (a pack without one is the pack from
//                  before, byte for byte, and a composer from before it refuses a pack with one by the bit): the
//                  ComposePackExtent rows after the draw rows, Compose_drawnExtentRow and Compose_drawnExtent, and
//                  ComposeDrawnExtent ("Drawn extents")
//              16: the whole game on the bottom panel while the stylus steers.
//                  ComposeSettings.touch (appended: 40 bytes, a
//                  zeroed one is the stylus Off), COMPOSE_ORIGINAL_TOUCH, ComposeFrame.gamePanel and .reason (its
//                  reserved bytes), COMPOSE_SCENE_TOUCH_WHOLE, ComposePackExt.touchWhile (its reserved[0]) and
//                  COMPOSE_FEATURE_TOUCH_WHOLE. The scene is 44 bytes still; a pack without the form is 15's but
//                  for its revision word
// Revision 17 grows ComposeReadPlan from 28 to 56 bytes. Pack rows are unchanged.
// Revision 18 appends a mandatory LE32 capability word to the pack header, before the directory.
// Revision 19 adds per-draw entrant and reaction operands and the optional ENTRY_PROJECT table in features3.
#define COMPOSE_LAYOUT_REV 19u
// 0.5 (phases, plane alpha, holds): ComposePiece.placement is a byte and
// .alpha is new (24 bytes still); COMPOSE_PANEL_GROUP; COMPOSE_MAX_PIECES 6 and COMPOSE_MAX_PROBES 32 (ComposeProbes 280
// bytes); ComposeLatch 64 bytes (bytes 0-39 as they were); ComposeFrame keeps every member a draw reads where it was,
// with `next` and `probe` moved to its end; ComposeIntervalKey.stage; ComposeSourcePlan.fixtures and
// COMPOSE_REFUSE_PACK_FIXTURE; COMPOSE_FRAME_STAGE; four probe kinds (GLOBAL, VAR, GLATCH, SET) and the sample flags;
// Compose_endFrame, Compose_groupPieces, Compose_caseExtend; pack schema 4. A pack without phases gives the frames,
// draws and reads of 0.4.
// 0.5, the "layer" arena (the release line's seam composition, z_battlesplit.c bsSMoves): the pack's lifted layer
// arena is ONE bottom piece (PC row y at y - L on every row; 0.4 cut it at the seam in two); a draw whose bounds hold
// the whole view takes its placement's `stay` (ComposePackPlacement.stay, ComposePlacement.stay): not lifted. A
// frame has two touch maps, as the release line has (z_battletouch.c): `touch`, the box's mapping on every row (a
// defence's pen, a tap), and `touchMenu`, a menu's (the lifted rows, the rows from the seam down, no hit between).
// 0.5 differs from the release renderer: an EFFECT, an object
// that is no hazard and no actor, shows only PC rows [0, 240) of its draws on the arena's pieces, as PC's window
// does. The release line moves such a draw whole with the lifted arena, so under a lift L the PC rows [240, 240 + L)
// of it, which PC never shows, are on the bottom panel's rows [240 - L, 240) there. Here they are clipped. A hazard
// and an actor are not clipped so (a hazard's top copy has its own rule: "The top copy of a hazard"). The two
// pieces a TWO_ENDPOINT resolver makes at a draw's own offset are an effect's in the same way
// (COMPOSE_TWO_PC_ROWS): each shows PC rows [0, 240) at its offset and no others.
// Layout revision 14: no class shows PC row 240 or a row under it on the arena's pieces, in either space,
// but under a resolver whose extend has a form (COMPOSE_EXTEND_REFLECT, _PANEL_BOTTOM; LINGER is none): the builder
// cuts the pack's pieces, and resolveTwo the two pieces of a TWO_ENDPOINT resolver at their offset. An effect's own
// is the cut above PC row 0.
// 0.4: ComposeSourcePlan.baseline and COMPOSE_REFUSE_BASELINE; ComposeProbes.instance;
// ComposeLatch holds the latched instance (40 bytes, no "spent" bits: a new instance latches anew); ComposeClassState
// .filled and .cleared (280 bytes); ComposeResolved.writes; ComposePlacement.flags; ComposeResolved.maps counts only
// the pieces that survive the cull; a read plan is whole or a fault; the batch key is placement AND copy; pack schema 3.
// 0.4, further rules (no layout, size or schema changes, so still 0.4):
//   - Reads. A reader that is no declared observer is MIXED in an interval whose reads are bounded, on either route,
//     before any history is looked at; an observer index the frame does not have is MIXED always; no read is answered
//     over a FILL. Reads are bounded only on two words: the caller's readsBounded and the pack's COMPOSE_SCENE_BOUNDED
//     (the builder's scan of the scene's code for reads of the image, or a declared witness).
//   - COMPOSE_FRAME_FAULT for two translated pieces of one placement with a pixel of one panel in common, at any two
//     offsets (it was: at one offset).
//   - COMPOSE_FRAME_PROBE for a LATCHED probe whose two sources are not one instance's: one without the other, no id,
//     or two ids. A latch is per instance (each one latches its own value), not once an interval.
//   - What a caller does with a MIXED read is fixed (COMPOSE_READ_FAULT_VALUE).

// ===[ Bounds ]===
#define COMPOSE_MAX_PIECES 6       // pieces one draw can yield
#define COMPOSE_MAX_CHAIN 6        // resolvers one object can have (first match wins; 0.4: 4)
#define COMPOSE_MAX_PROBES 64      // frame probes a scene can have: the declared ones and the builder's own (a game
                                   // value a test names in place)
#define COMPOSE_MAX_CLIPS 32       // distinct clip rectangles in a frame (0.4: 16)
#define COMPOSE_MAX_PLACEMENTS 32  // table placements in a frame
#define COMPOSE_MAX_FRAME_PIECES 64
#define COMPOSE_MAX_RESOLVERS 255  // per admitted scene (the every-room row's included)
#define COMPOSE_MAX_OBSERVERS 8
#define COMPOSE_MAX_TOUCH 4        // regions of a touch map
#define COMPOSE_MAX_OBJECTS 8192   // object indices a pack can name
#define COMPOSE_MAX_GROUP 4        // composite pieces one run of the group target can have
#define COMPOSE_MAX_REACTS 4       // reaction objects of a frame with entrant rows (ComposeFrame.reactObjects)
#define COMPOSE_REACT_NO_EDGE 0xFFFFu // ComposeFrame.reactEdge[i][0] of a reaction object with no row edge
#define COMPOSE_GROUP_ABOVE_MOST 64 // PC rows above row 0 the group target can hold (Compose_groupRows): its 512x256
                                   // target and a 512x64 strip above it

// ===[ Spaces ]===
// Room space: what the game passes (instance y, a call's x and y, a call's bounds), in room units.
// PC image space: native pixels of the application image, origin at the top-left corner of the frame's view, x right
//   and y down, 320 by 240 for a 4:3 view. The frame's view (ComposeProbes.viewX, viewY, viewW, viewH) is the one this
//   Step's Draw pass renders the image under. With it:
//       cx = viewW / 320.0f      cy = viewH / 240.0f
//       pcX = (roomX - viewX) / cx      pcY = (roomY - viewY) / cy
//   A declared row r (a native row counted from the view's top) is the room line  viewY + cy * (float) r.
// Panel space: native pixels of one physical panel, origin top-left. Top 400 by 240, bottom 320 by 240. Each panel
//   has a game rectangle: columns [40,360) on the top and [0,320) on the bottom in native mono, rows [0,240).
// Stacked rows: the two panels and the hinge as one column of rows. Top panel row t is stacked row t; bottom panel
//   row b is stacked row 240 + H + b, H the hinge rows (ComposeCapabilities.hingeRows). The H rows between are not
//   shown. A placement that is "continuous" has one stacked offset and a piece on each panel it can reach. (The
//   tall arena's is in the frames that ride to a one-panel place alone, since layout revision 14: in every other
//   frame its top-panel piece is at the band's offset.)
//
// A piece places a draw by a translation: panel = pc + (dx, dy), unrounded. The backend applies its own snap after
// it (architecture §3a rule 1). No piece scales or rotates.
//
// Exact forms (binary32, one rounding per operation, left to right as written). The words line, at, past, slack,
// from, to and planes are those of the declaration format.
//   row line       L(r) = viewY + cy * (float) r
//   instance_row   then      <=>  instY >= L(at)
//   call_bounds    unknown   <=>  boundsKind == UNKNOWN or bounds[0] > bounds[2], or the resolver declares a bounds
//                                 convention and boundsKind is another
//                  then      <=>  bounds[1] >= L(at)
//                  straddle  <=>  bounds[3] > L(past)
//   cover          then      <=>  known and viewX + slack >= bounds[0] and viewY + slack >= bounds[1]
//                                 and bounds[2] + slack >= viewX + viewW and bounds[3] + slack >= viewY + viewH
//   full view      a draw whose placement has a `stay` gets the stay placement's pieces
//                            <=>  boundsKind != UNKNOWN and not (bounds[0] > bounds[2])
//                                 and viewX >= bounds[0] and viewY >= bounds[1]
//                                 and bounds[2] >= viewX + viewW and bounds[3] >= viewY + viewH
//                  (any call, any resolver; a text's FIRST_CORNER box is a point and never holds a view)
//   two_endpoint   fromY, toY: this frame's values of the two endpoint probes (room y, sampled before Draw)
//                  g = (y - viewY) / cy      a = (fromY - viewY) / cy      b = (toY - viewY) / cy
//                  not (b > a): the resolver is off this frame
//                  U0 = a + S(from)          U1 = b + S(to)       S(plane): the plane's stacked offset this frame
//                  before    <=>  not (g > a)
//                  u = g < b ? U0 + (U1 - U0) * ((g - a) / (b - a)) : U1 + (g - b)
//                  top piece dy = u - g      bottom piece dy = (u - g) - (float) (240 + H)
//   cull           ACTUAL bounds only: a piece is dropped when the placed box ((bounds - view) * (1 / c) + (dx, dy))
//                  lies wholly outside clipRect (right <= x0, left >= x1, bottom <= y0 or top >= y1); a FILL piece is
//                  never dropped. With any other bounds every declared piece is returned UNCULLED.
//                  A draw whose answering resolver extends (Compose_caseExtend is not 0) drops no piece for its box:
//                  the caller adds geometry to that call, and the composer does not know how far it reaches. The
//                  pieces the call's own box does not reach are returned UNCULLED, and the box alone still says
//                  what the draw lands on ("The top copy of a hazard": a LANDS piece it does not reach lands
//                  nothing, and a GATED piece waits as for any draw). Every answer has the pieces it had when
//                  such a draw was culled like any other, and those the box does not reach besides.

typedef struct {
    int16_t x0, y0, x1, y1; // half-open: x0 <= x < x1, y0 <= y < y1
} ComposeRect;

// Panels. The values equal m0rec's M0REC_PANEL_TOP and M0REC_PANEL_BOTTOM.
// COMPOSE_PANEL_GROUP is no panel: a piece with it is drawn into the group target (see "Alpha" below).
enum { COMPOSE_PANEL_TOP = 0, COMPOSE_PANEL_BOTTOM = 1, COMPOSE_PANELS = 2, COMPOSE_PANEL_GROUP = 2 };

// ===[ The piece ]===

// op: what the backend does with the call's geometry.
enum {
    COMPOSE_OP_TRANSLATE = 0, // the call's own geometry, moved by (dx, dy), clipped to clipRect
    COMPOSE_OP_FILL = 1,      // the call's colour, alpha and blend over exactly clipRect, once: the call's own geometry is
                              // not used (a game-area fade: every owned game pixel once, no sidebar pixel)
                              // From a sprite call (a flash that scales one texel over the view): the colour is
                              // the one the call gives the view's first pixel, its texel there times the call's
                              // colour. The composer gives a sprite a fill only when every pixel of the view gets
                              // that one colour ("A sprite as a fill").
                              // The alpha is the game's own for the call: clamped to [0, 1] as the game's draw
                              // clamps it (a wash whose alpha runs under 0 or over 1 is none, or whole)
    COMPOSE_OP_PASS = 2,      // not placed: the draw's target is not the application image; draw it as the game asked
                              // (panel, dx, dy and clipRect are 0 and unused)
};
// geom: what the clip means (m0rec's M0REC_GEOM_*). The backend treats both the same way; a checker does not.
enum {
    COMPOSE_GEOM_WHOLE = 0,     // the whole call is placed; clipRect is only the sink (the panel's game rectangle or a
                                // plane's rows). A selector that picks a sprite by its pivot never cuts it.
    COMPOSE_GEOM_INTERSECT = 1, // clipRect is a declared cut: this piece shows only the part of the call inside it
};
// flags
enum {
    COMPOSE_PIECE_DYNAMIC = 1, // (dx, dy) came from this draw's operands, not from the frame's table
    COMPOSE_PIECE_UNCULLED = 2, // the draw's bounds were not known to be actual: the composer did not test this piece
                                // against its clip, so the backend must clip (never cull by the PC view instead).
                                // Also a piece the box of a draw whose resolver extends does not reach ("cull"):
                                // the call's own geometry draws nothing there, what the caller adds may
    COMPOSE_PIECE_GATED = 4,    // a hazard's top-panel copy (see "The top copy of a hazard"): in a draw's answer
                                // only once the drawing instance has landed
    COMPOSE_PIECE_LANDS = 8,    // a hazard's bottom-panel copy: a draw that is whole on it (it keeps the piece, and
                                // no row of its box is above the piece's first row) has landed
};
// Both (rev 17): a top-panel piece that is its own landing piece ("The top copy of a hazard": one that pops in whole)
#define COMPOSE_PIECE_SELF (COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS)
// A piece that repeats its call (rev 19, compose_pack.h COMPOSE_TEMPLATE_REPEAT): the backend draws the copies
// Compose_repeatCopies lists, never the call once at (dx, dy). The cull kept it if any copy meets clipRect. Only a
// draw with ACTUAL bounds has one: the copies are worked out from the call's rows, so the composer refuses the piece
// to any other draw (COMPOSE_WRITE_REFUSED), and a row that extends the call never places one.
#define COMPOSE_PIECE_REPEAT 16
#define COMPOSE_PIECE_SEAM_MIRROR 32 // dy is the offset of the reflected map y' = dy - y
// A moved Top piece of a reaction's declared row edge (run time only: never a pack's): the draw of the
// row's object and sprite (ComposeFrame.reactEdge) whose Top copy entryResolve moved, each of its tiles and its end
// tiles' copies. The adapter passes it to the backend (CTR_PLACE_WIDE_ROW), which may draw such a piece's side columns
// under the projection; no other piece gets that.
#define COMPOSE_PIECE_WIDE_ROW 64

// ===[ The one-panel place (0.5) ]===
// A scene's follow can name a third place beside rest and landed: the whole PC frame on one panel at 1:1, the other
// panel left to what the declaration places there. Which panel is the chain's: a NAMED probe the port computes
// (ComposePackExt.sideProbe), read once, as the phase that says so is entered (COMPOSE_PHASE_SIDE), and kept in
// ComposeLatch.side until the machine is back at rest.
// On the bottom panel the place is the landed place and nothing else differs from a descent. On the top panel the
// frame rides: R = 240 + the hinge's rows up the stacked column, over the glide of the phase that goes there
// (COMPOSE_PHASE_ONE), and back over the glide of the one that leaves (COMPOSE_PHASE_ONE_FROM). In a frame the ride
// is r = round(R * t / glide) rows (R - that on the way back; halves up). The arena's lift is the descent's own
// plus r, so its pieces need nothing: PC row y is at bottom-panel row y - lift - r and at top-panel row
// y + 240 + hinge - lift - r (the column's piece, a TOP_ONLY template; in the frames that do not ride the arena's
// rows above the lift are a NOT_TOP one's, at the band's offset: layout revision 14, and the pack's business
// alone). A RIDE template (the HUD's) is r rows up from where it is declared. So the box and
// the HUD each go from their own start to their own end over the same frames, the box closes on the HUD exactly as
// in a descent on the bottom panel, and at the place every PC row is on the top panel at its own row.
// While the frame rides (side top, a ONE or ONE_FROM phase) a NOT_TOP template makes no piece and a TOP_ONLY one
// does; in every other frame the other way round. A frame's clips are those of its side's pieces, so a pack is held
// to COMPOSE_MAX_CLIPS a side. An AFTER template is a piece in a list after one that only one side has, or after one
// that rides where it does not (or the other way round): in a frame that rides, the arena's pieces and the HUD's
// cross the rows of the planes that stay. It shows the rows of its panel that the list's earlier whole pieces of
// this frame leave (the builder cannot cut it, the rows are the frame's), so no placement has two pieces on a
// pixel in any frame of the ride. ComposeLatch.lift is the arena's lift with the ride. The touch map of the tall
// space follows: the arena's rows end at seam - r, the HUD's are the 240 - seam rows from there.

// ===[ The top copy of a hazard ]===
// The top panel continues the battle upward only. A hazard (what can hurt the SOUL: the builder derives the class
// from the game's code, and only an explicit declaration can move an object out of it) is shown on the top
// panel only once the instance that draws it has been WHOLE on the bottom panel: a draw of it with no row of its
// box above the first row the bottom panel has for it. So (layout revision 14; until then a draw that touched the
// bottom panel had landed, and one coming down showed above the panel's first row as soon as it reached it):
//   - a hazard that comes down from above is on no panel until it reaches the bottom one, has only its rows on the
//     bottom panel while it is across that panel's first row, and has no row above it once it is in;
//   - one that starts on the bottom panel and goes up goes on up the top one, until the game ends it or it is
//     past the panel's first row (its copy is the PC rows above the lift at the band's offset, the builder's
//     piece: PC row y at top panel row top_row + y, so top_row rows above PC row 0. Layout revision 14);
//   - one that came down, whole, and is carried back up goes on up the top one too: it came up from the bottom;
//   - one whose box is never under that first row whole (made across it and going up, or across it for as long
//     as it lives) is never on the top one. What is tested is the box's first row alone: a box that runs past
//     the panel's last row is whole on it.
// One that never lands costs the backend nothing above.
// The state is one bit an instance, the caller's ("landed"): 0 when the instance is created and at a room change,
// passed in as ComposeOperands.landed with each of its draws, and set as soon as a draw's ComposeResolved.landed is
// 1 (the instance's later draws are passed it, those of the same frame too). Nothing clears it while the instance
// lives. It is presentation state: no game code reads it, and no read of the image is answered through a map a
// waiting copy writes under.
// What is whole is a DRAW's box, the composer's only view of an instance: an instance that makes several draws
// lands with the first of them that is whole on the bottom panel, though another draw of it is still across the
// first row (that one has its rows above from the next draw on).
// The pack marks the copies (GATED: a top-panel one; LANDS: a bottom-panel one), the two copies of a fading plane
// as any other piece. A placement that has none costs a draw nothing. A GATED piece that is not due is not in the
// draw's answer at all: a draw with nothing else is COMPOSE_RESOLVED_CULLED with no piece, and the backend never
// sees it. With bounds that are not ACTUAL the composer cannot tell where the draw lands: the GATED pieces follow
// ComposeOperands.landed alone and the draw sets nothing.
// The rule is one draw's, in the game's own order. A draw has its top copy when the instance's bit is set, and
// only then: a draw of the instance was whole on a landing piece in an earlier frame, or in an earlier draw of this
// one. The draw that lands the instance (ACTUAL bounds, a LANDS piece it keeps, its box's top at or under that
// piece's first row, each at the piece's own offset) answers landed == 1 and has no waiting piece itself.
// The bit is set at once and the instance's later draws of the same frame see it: a draw that touches the top panel
// alone, made after a draw of its instance that landed in this frame, has its top copy in this frame. No draw
// before that one is given a copy afterwards.
// A fading plane's copies are one GROUP piece, whose rows are the PC rows of every copy that fades. It is a landing
// piece while its first row is a landing copy's own first row; where a copy that waits shows a PC row above every
// landing copy's, nothing lands on it until the fade is over.
// Every top-panel piece of such a hazard waits, whatever resolver answers the draw: a table placement's (GATED
// templates) and the two pieces a TWO_ENDPOINT resolver makes at the draw's own offset (COMPOSE_TWO_TOP_LANDED).
// At the one-panel place on the top panel (every frame whose ride is whole: 240 + the hinge's rows) that panel has
// the whole PC frame and no row of the bottom one does. A hazard's table piece on the top panel is its landing
// piece there (COMPOSE_PIECE_LANDS in that frame's table, not GATED): a draw that keeps it has it, and has landed
// when it is whole on it.
// A piece can be both (COMPOSE_PIECE_SELF, rev 17), so that one stream works both ways: a top-panel piece
// that is its own landing piece, the template GATED and LANDS (never a group target's). Without the instance's bit
// a draw has it only when the draw is whole on it (its box's top at or under the piece's first row, the clip's top
// edge), and that draw lands the instance: the piece shows in the draw it lands, not one draw later as a plain
// GATED piece would. An instance coming in through the panel's top edge is hidden while it is across it and pops in
// whole; one made inside shows at once; one across the edge for as long as it lives never shows. Once landed it
// shows on every draw, across the edge too: going back up it slides out (the bit is never cleared). At the
// one-panel place such a piece stays so. With bounds that are not ACTUAL it follows the bit, as any GATED piece.
// In the frames of the ride itself, each way, the top copy waits as in any other frame. (The builder refuses a
// hazard's TWO_ENDPOINT row in a scene with such a place: those two pieces are from no table.)
// That is all of the caller's part: pass the bit, set it, emit each answer's pieces when the game makes the draw.
// It keeps no draw and emits none a second time, so each panel's painter order is the game's, whatever events
// (Draw Begin, Draw, Draw End) and instances the draws come from.
// The cost: an instance that makes several draws a frame and
// lands with a later one is without the top copies of its earlier draws for that one
// frame. From the next frame every draw of it has its copy (a held frame is a next frame: its draws, the last
// executed frame's, are passed the bits as they are by then).
// A hazard the game destroys above PC row 0 can keep moving there: "A destroyed hazard's lingering copy", below.

typedef struct {
    uint8_t panel;     // COMPOSE_PANEL_*
    uint8_t copy;      // 0, 1, ...: this piece's index among the placement's declared pieces, in emission order (a
                       // culled piece leaves a gap: copy 1 is always the same declared piece)
    uint8_t op;        // COMPOSE_OP_*
    uint8_t geom;      // COMPOSE_GEOM_*
    uint8_t clip;      // index into ComposeFrame.clips for a table piece. A dynamic piece uses clipRect directly.
    uint8_t flags;     // COMPOSE_PIECE_*
    uint8_t placement; // index into the frame's placement table, or COMPOSE_PLACEMENT_DYNAMIC. A placement's copies
                       // differ (panel, offset, clip), so the batch key is placement AND copy: two pieces of one
                       // frame with the same table placement and the same copy have the same panel, offset, clip,
                       // op, geom and alpha. A backend may batch on that pair and must not batch on the placement alone.
    uint8_t alpha;     // a panel piece: 255, or less on a plane that fades draw by draw: the draw's own alpha times
                       // alpha / 255. A COMPOSE_PANEL_GROUP piece: the run's channel mask (not an alpha).
    float dx, dy;      // panel = pc + (dx, dy), native pixels, unrounded
    ComposeRect clipRect; // panel pixels (or PC pixels for GROUP). Dynamic pieces may shift or crop the table clip.
} ComposePiece;        // 24 bytes
#define COMPOSE_PLACEMENT_DYNAMIC 0xFFu

// ===[ Alpha (0.5) ]===
// A declared plane can fade (a phase's alpha ramp on one of its two copies: where it rests, where it lands). The
// composer changes no game value: the fade is in the pieces.
//   a copy at 255   its pieces are ordinary pieces
//   a copy at 0     its pieces are not in the table
//   between         a `group` plane (the default): the draw's piece for the plane is ONE piece with panel
//                   COMPOSE_PANEL_GROUP: draw the call into the group target at its PC place (offset 0), clipped to
//                   clipRect (PC pixels), with the draw's own colour factors and equation and the alpha factors of
//                   coverage: (ONE, 1-SRC_ALPHA) for a normal draw (colour source SRC_ALPHA or ONE, destination
//                   1-SRC_ALPHA), (ZERO, ONE) for an additive one (destination ONE); a backend refuses a run draw
//                   with any other blend. The target starts clear and each copy is premultiplied source over, so it
//                   must hold premultiplied colour and the run's coverage: a straight draw's own alpha factors would
//                   store a² (a = 128 shows the background at 0.75, not 0.5), an additive one coverage it has not.
//                   The group target only: a game surface keeps the game's
//                   own factors (PC stores a² there too). A run is the consecutive draws that have a GROUP piece
//                   with one channel mask (`alpha`); any other draw ends it. At a run's end the backend asks
//                   Compose_groupPieces where the run's picture goes: each copy that fades, once, at that copy's
//                   alpha: overlapping parts of the enemy do not show through each other. The same draw's other
//                   pieces (other planes) are drawn as always, in order.
//                   a `per_draw` plane: an ordinary piece whose `alpha` is the copy's.
// The group target's rows (Compose_groupRows). It holds PC rows [groupTop, 240), groupTop 0 to
// -COMPOSE_GROUP_ABOVE_MOST: PC row y at target row y - groupTop. The PICA clips at the projection's volume, so a
// target that starts above PC row 0 is drawn with the view's projection moved by -groupTop whole rows: a translation
// by an integer, no rescale, so every vertex lands on the pixel it lands on at PC's place, -groupTop rows lower, and
// the target's rows [-groupTop, 240 - groupTop) are byte-equal to a target of PC's rows alone (smoothed draws too: the
// sampling does not move against the pixel grid). The caveat is the vertex's float24 (16-bit mantissa): a position
// rounds to |y| / 2^16, so a shift that carries it past a power of two (64, 128, 256) can round it one step otherwise
// (1/256 of a pixel at 256), and a vertex that close to a pixel centre's edge can cover a row it did not. If any
// draw differs there on a console, the fallback is to draw the rows
// above PC row 0 into their own strip target at its origin (512x64), so no shifted vertex is larger than an unshifted
// one, and lay the strip over the target's top. Sizes (Old VRAM, RGBA8): the 512x256 target as today (512 KiB) plus
// 512x64 for the rows above PC row 0 (128 KiB; a texture's sides are powers of two, so 304 rows are 256 + 64).
// No read of the image is answered from a piece that is not at 255 (ComposeResolved.writes has COMPOSE_WRITE_FILL).

// ===[ Admission ]===

// The route for a whole interval.
enum {
    COMPOSE_ROUTE_EXISTING = 0, // refused: keep the existing route for the whole interval; .reason says why. The
                                // composer must not be asked for frames.
    COMPOSE_ROUTE_ORIGINAL = 1, // not split: every draw at its PC place on the game's panel (one piece, the identity
                                // placement). Frames and draws may still be resolved; fixtures use it as PC's picture.
    COMPOSE_ROUTE_COMPOSED = 2, // the declared split placement
};

// Why an interval is not COMPOSED. Values are permanent; new ones are appended.
typedef enum {
    COMPOSE_OK = 0,
    COMPOSE_REFUSE_NO_PACK = 1,       // no declaration pack given
    COMPOSE_REFUSE_PACK_INVALID = 2,  // magic, schema, size, checksum or an index out of range: dropped whole
    COMPOSE_REFUSE_PACK_FEATURE = 3,  // the pack uses a feature bit this composer does not know
    COMPOSE_REFUSE_PACK_KEY = 4,      // the pack was resolved on other game data than the caller's key
    COMPOSE_REFUSE_NO_SCENE = 5,      // no scene for this room and group
    COMPOSE_REFUSE_NOT_DECLARED = 6,  // the scene is a legacy declaration only (no "compose" part)
    COMPOSE_REFUSE_MODE = 7,          // the scene asks a legacy placement mode the composer does not express
    COMPOSE_REFUSE_DISPLAY = 8,       // a display state outside native mono (wide, stereo, magnifier, frame skip, ...)
    COMPOSE_REFUSE_LAYOUT = 9,        // a layout preset the composer does not express
    COMPOSE_REFUSE_LOAN = 10,         // a panel the scene needs is lent to another holder (COMPOSED: either panel;
                                      // ORIGINAL: the game's panel). Detail: the lent panels it needs.
    COMPOSE_REFUSE_TARGETS = 11,      // a panel the scene needs has no target held
    COMPOSE_REFUSE_MEMORY = 12,       // the caller's block is too small for the interval's tables
    COMPOSE_REFUSE_PROBE = 13,        // a probe the scene reads is not available, or the probe version differs
    COMPOSE_REFUSE_OBSERVER = 14,     // a declared observer cannot be answered from its one sampling map: its
                                      // contributors are not all under it, or another draw of the scene can land on
                                      // the rows it reads under another offset (both decided when the pack was built),
                                      // or a port rectangle of the settings lies in those rows. Detail: its index.
    COMPOSE_REFUSE_SOURCE = 15,       // readers are not bounded to the declared observers, and the scene's draws are
                                      // not all under one fixed map that shows the whole PC image (detail 0) or a
                                      // port rectangle lies on that map's panel (detail 1): an unknown read could
                                      // find pixels no panel holds as PC has them. Detail 2: the scene places one
                                      // call of an event by a chain of its own and the caller does not name each
                                      // draw's site (ComposeSourcePlan.drawSites). Detail 3: the generic entry's row
                                      // (COMPOSE_PACK_ENTRY) asked for a room the pack does not list for it
                                      // (COMPOSE_FEATURE2_ENTRY_ROOMS: the builder's scan did not bound it)
    COMPOSE_REFUSE_AMBIGUOUS = 16,    // two resolvers can match one site with no declared order
    COMPOSE_REFUSE_CAPACITY = 17,     // the scene is over one of the bounds above
    COMPOSE_REFUSE_BASELINE = 18,     // the scene has readers (a declared observer, or readers that are not bounded) and
                                      // the caller does not attest what the application image holds before the first
                                      // read (ComposeSourcePlan.baseline): a read could find another interval's picture
                                      // or another route's. Detail: the COMPOSE_BASELINE_* the scene needs. With the
                                      // stylus on, a `while` interval needs EACH_FRAME, readers or not (layout 16)
    COMPOSE_REFUSE_PACK_FIXTURE = 19, // the pack was not built from a game's own data (COMPOSE_PACK_FIXTURE: a made-up
                                      // names file) and the caller does not take such packs (ComposeSourcePlan.fixtures)
    COMPOSE_REFUSE_PLAY = 20,         // the scene's picture is made for a play change the caller does not run in the
                                      // interval, or the caller runs one the scene is not made for
                                      // (ComposeSourcePlan.play is not the scene's ComposePackScene.play). Detail:
                                      // the scene's number (0: it names none)
    COMPOSE_REFUSE_MOTION = 21,       // the caller cannot attest upper-edge crossing history. Detail: first resolver
                                      // that needs it
    // ORIGINAL's reasons (not refusals: the answer is the identity placement)
    COMPOSE_ORIGINAL_SETTING = 32,    // the player's layout is Original
    COMPOSE_ORIGINAL_SCENE = 33,      // the scene is declared not split
    COMPOSE_ORIGINAL_TOUCH = 34,      // the stylus steers: the whole game is on the bottom panel ("The stylus's whole
                                      // place"; detail: COMPOSE_PANEL_BOTTOM). Before SETTING and SCENE
} ComposeReason;

// The device and display state for the interval (architecture: "display/eye capability").
typedef struct {
    uint16_t panelW[COMPOSE_PANELS], panelH[COMPOSE_PANELS]; // 400x240, 320x240
    ComposeRect game[COMPOSE_PANELS]; // each panel's game rectangle, panel pixels
    uint16_t hingeRows;               // 0..160
    uint8_t eyes;                     // 1: native mono. Anything else refuses (DISPLAY).
    uint8_t unsupported;              // nonzero: a lab-only display state is on (wide, magnifier, full-resolution
                                      // drawing, full smoothing, frame skip): refuses (DISPLAY)
} ComposeCapabilities;

// The player's choices in force. Read at admission and again each frame.
enum { COMPOSE_LAYOUT_ORIGINAL = 0, COMPOSE_LAYOUT_SPLIT_A = 1 }; // settings.ini battle_layout 0 and 1
#define COMPOSE_MAX_PORT 2
typedef struct {
    uint8_t layout;    // COMPOSE_LAYOUT_*
    uint8_t gamePanel; // COMPOSE_PANEL_*: the panel that holds the game when it is not split
    uint8_t portCount[COMPOSE_PANELS]; // port-owned rectangles inside each panel's game rectangle (the FPS counter)
    ComposeRect port[COMPOSE_PANELS][COMPOSE_MAX_PORT]; // panel pixels; copied to the frame's windows
    uint8_t touch;     // @36 (layout revision 16) 1: the stylus is not Off; 0: Off. Anything else refuses (LAYOUT)
    // reserved: 0 (anything else refuses LAYOUT at the admission)
    uint8_t reserved[3];
} ComposeSettings; // 40 bytes

// ===[ The stylus's whole place ]===
// With the stylus on (ComposeSettings.touch), a scene declared "touch_whole" (COMPOSE_SCENE_TOUCH_WHOLE: the rooms
// where the pen steers the SOUL outside a battle's own box) is the whole PC frame on the bottom panel at 1:1, in
// both layouts, by the same rule as the shop's. With the stylus Off the
// form changes nothing: every answer and every frame is the one the scene gives without it.
//   - No `while` (ComposePackExt.touchWhile COMPOSE_PACK_NONE, or no ext): the admission is ORIGINAL with
//     COMPOSE_ORIGINAL_TOUCH (detail COMPOSE_PANEL_BOTTOM), whatever the layout and gamePanel say. Its frames are
//     the identity on the bottom panel's game rectangle; the touch map is that identity.
//   - With `while` (a probe slot: its truth, sampled and not 0, as every truth): the admission is the scene's own
//     (COMPOSED, or ORIGINAL by SETTING or SCENE), and it also needs the bottom panel (loans and targets) and, on
//     any route, every probe the scene samples. A frame where the probe holds is the stylus's whole frame:
//     ComposeFrame.route ORIGINAL, .gamePanel COMPOSE_PANEL_BOTTOM, .reason COMPOSE_ORIGINAL_TOUCH, its pieces,
//     touch maps and read plan the identity on the bottom panel. Its probes are worked out as on any frame. The
//     builder keeps such a scene to one without phases, holds, a follow, observers, an end probe or a stage after 0.
//     In detail:
//       * The interval is admitted on COMPOSE_BASELINE_EACH_FRAME alone (else BASELINE, detail EACH_FRAME), whether
//         or not the scene has readers: a frame of the other panel shows that panel's pixels, and only a game that
//         clears every frame before it draws has none left there. The bottom panel's port is asked at the
//         admission as the player's panel's is (SOURCE, detail 1).
//       * A whole frame steps the scene as an ordinary one does: the resolvers' `on` (ComposeFrame.on), the rest
//         phase, lift and latches; only its picture, touch maps and read plan are the identity. A lingering copy
//         lives across it exactly as across the same frame with the stylus Off, and is not drawn there: the frame's
//         Compose_lingerDraw resolves it as that composed frame would (its `on`, line, lift and table), so a copy whose
//         resolver turns off, or that leaves, on the whole frame ends there, and one the composed frame would draw
//         stays LIVE (no expired hazard comes back on the next composed frame).
//       * ComposeClassState.clearPanels: the panels the last clear coloured. The read plan answers IDENTITY only
//         through a panel of them, so what another route's frame left is never certified.
//       * An ext marked COMPOSE_EXT_WHILE_ONLY is there for touchWhile alone: the interval steps as the scene with no
//         ext, stylus on or off.
//       * One live instance: an INSTANCE or VAR probe of a TOUCH_WHOLE scene, the stylus on, is sampled only from
//         the object's one live instance (Compose_probeOneLive has the exact rule). The release takes the first
//         active instance in bucket order and such a probe the lowest live id, which agree only when there is one. So
//         the caller's sampler fails the probe (ComposeProbes.fault = 1 + slot: the frame is COMPOSE_FRAME_PROBE, the
//         existing route's pixels) on a frame where the object has more than one live instance. room_papdate's
//         obj_dateheart has one creation site and is placed by no room.
//   - A scene with a play change takes no "touch_whole" (the builder and the opener refuse it): its change is locked
//     at the fight's entry, and a stylus toggle ends the interval and readmits it on route ORIGINAL, which runs PC's
//     play. How the stylus meets a locked play change is not settled here.
//   - The rule is the room's (the release's is by room name): every directory row of a room has the flag or none
//     does, an empty (legacy) row counting as one without it, and a scene with it is no stage.
// A change of the stylus in the interval ends it (COMPOSE_FRAME_END), as a change of the layout does.
// What "a frame that is not whole is the stylus-Off frame" covers: on a COMPOSED frame,
// the whole ComposeFrame, probeHave, probe[] and next included. On a frame of route ORIGINAL, the picture (route,
// gamePanel, reason, windows, clips, placements, pieces, maps, mapKey, alpha), touch and touchMenu, every
// Compose_resolve and Compose_readPlan answer, and the game (the composer writes none of it). probeHave, probe[] and
// the worked-probe latch fields of next (glatch, rise, rows, rowsHeld) may differ: with the stylus on the `while` is
// worked out on route ORIGINAL too, and that work is their difference.

// What the runtime can supply for the interval's reads (architecture: "source_plan").
typedef struct {
    uint32_t probeVersion;    // must equal the pack's
    uint32_t play;            // the play change the caller runs while the interval is COMPOSED: the number of a
                              // declared play change (Compose_scenePlay's answer, when the caller has that one built
                              // and can run it here), or 0: PC's play. A scene is COMPOSED only when this is its own
                              // number (else COMPOSE_REFUSE_PLAY): a zeroed plan is refused every scene that names
                              // a play change, and a caller that names one is refused a scene made for PC's play
    uint64_t probesAvailable; // @8 bit i: the scene's probe i can be sampled every frame, before Draw
    uint8_t readsBounded;     // 1: the caller knows of no reader of the interval but the declared observers, each
                              // inside its declared rows. It bounds the reads only together with the pack's own word
                              // for the scene (COMPOSE_SCENE_BOUNDED: the builder's scan of the scene's code found no
                              // other read of the image, or a declared witness stands for that). 0, or a scene
                              // without that word: an unknown call site could read anything, so only a scene whose
                              // every draw is under one fixed map that shows the whole PC image (offset 0, the whole
                              // game rectangle, no port rectangle on that panel) is admitted (else SOURCE).
    uint8_t baseline;         // COMPOSE_BASELINE_*: what the application image holds when the interval starts
    uint8_t fixtures;         // 1: a pack built from a made-up names file is taken (host tests and fixtures only). A
                              // player's build leaves it 0: such a pack is refused (PACK_FIXTURE), every scene of it
    uint8_t drawSites;        // 1: every draw's ComposeSite.object is its draw site's ("Which call of an event drew").
                              // 0: the caller passes object indices as before, and a scene that places a draw site
                              // by a chain of its own is refused (SOURCE, detail 2)
    uint8_t motion;           // 1: this caller can supply the excursion contract below for this interval
} ComposeSourcePlan;
// The baseline. The panels can hold another interval's picture (another route, other maps) when an interval starts,
// and nothing the composer is given says what. A read before the interval's first clear has no answer, so:
enum {
    COMPOSE_BASELINE_UNKNOWN = 0, // nothing is attested: a scene with readers is refused (BASELINE)
    COMPOSE_BASELINE_CLEARED = 1, // the caller attests that the game clears the application image (a CALL_CLEAR draw
                                  // through Compose_resolve and Compose_commit) in this interval before any read of
                                  // it. A read that comes first all the same is answered MIXED (a fault), never EMPTY.
    COMPOSE_BASELINE_EACH_FRAME = 2, // and that it does so in every frame of the interval, before that frame's first
                                  // other draw and first read. A scene with readers that can go over to route ORIGINAL
                                  // in the middle of the interval (it has an end probe) needs this one: the split's
                                  // picture is still on the panels when the route changes, and only a clear between
                                  // makes the next read's history one route's.
};

typedef struct {
    uint8_t lent;    // bit COMPOSE_PANEL_*: the panel is lent (dialogue, flight, options, other-screen content)
    uint8_t reserved[3];
} ComposeLoans;

typedef struct {
    void* block;     // the interval's tables go here; the caller keeps it until the interval ends. Aligned to
                     // COMPOSE_BLOCK_ALIGN (the tables hold 64-bit words: 8 on ARM too, where a pointer is 4), or
                     // COMPOSE_REFUSE_MEMORY
    uint32_t size;   // COMPOSE_ADMIT_BYTES is always enough
    uint8_t targets; // bit COMPOSE_PANEL_*: that panel's target is held
    uint8_t reserved[3];
} ComposeMemory;
#define COMPOSE_ADMIT_BYTES (4096u + 2u * COMPOSE_MAX_OBJECTS)

// The game data a pack must have been resolved on (CtrPackKey's fields) and the interval asked for.
typedef struct {
    uint32_t dataSize, gameId;
    uint64_t timestamp;
    int32_t room;  // room index
    int32_t group; // battle group, or -1: the room alone, or COMPOSE_PACK_ENTRY: the generic battle entry in `room`
    uint32_t stage; // 0, or the stage a COMPOSE_FRAME_STAGE frame asked for (the room and group's next declaration)
    uint32_t reserved;
} ComposeIntervalKey;

typedef struct ComposeDeclaration ComposeDeclaration; // a validated pack (opaque)
typedef struct ComposeInterval ComposeInterval;       // an admitted interval's tables, inside ComposeMemory.block (opaque)
#define COMPOSE_BLOCK_ALIGN 8u

// Checks a pack's bytes whole (magic, schema, feature bits, sizes, checksum, every index) and gives a view of it. The
// bytes stay the caller's and must outlive the view; `store` holds the view. COMPOSE_OK, or a PACK_* reason.
#define COMPOSE_DECLARATION_BYTES 64u
ComposeReason Compose_openPack(const void* bytes, uint32_t size, void* store, uint32_t storeSize, const ComposeDeclaration** out);

// Original texture items certified opaque by the builder, with the source data.win's SHA-256.
uint32_t Compose_opaqueReadItems(const ComposeDeclaration* declaration, const char* dataDigest, const uint32_t** items);

// Which scene a pack's refusal is of (the builder's refusal names the room, the group and the
// row; the reader's says PACK_INVALID alone). After Compose_openPack refused `bytes`: the first directory row whose
// scene the composer's scene check refuses, its room, group and stage, and `groupTop`, the least PC row a GROUP copy
// of it shows (Compose_groupRows' rule; INT32_MIN where its numbers do not bound one; 0 with no such copy). False:
// no scene is refused (the header, the directory or the checksum is what was refused), and *out is dirRow UINT32_MAX.
// A diagnosis for a log line, cold: no frame calls it.
typedef struct {
    uint32_t dirRow;
    uint16_t room, group;
    uint8_t stage;
    uint8_t orphanRamps;        // RAMP probes no template's channel names: a fade that would silently not show
    uint16_t repeatIndexFaults; // templates whose period and panel translation can exceed a signed copy index
    int32_t groupTop;
} ComposePackFault;
bool Compose_packFault(const void* bytes, uint32_t size, ComposePackFault* out);

typedef struct {
    uint8_t route;                  // COMPOSE_ROUTE_*
    uint8_t reserved[3];
    ComposeReason reason;           // COMPOSE_OK when COMPOSED
    uint32_t detail;                // the reason's subject: a resolver, observer or probe index, a feature bit, else 0
    uint32_t play;                  // COMPOSED: the scene's play change, which is the caller's ComposeSourcePlan.play
                                    // (0: none). Any other route: 0, whatever the scene names (the game is PC's there)
    const ComposeInterval* interval; // nullptr when EXISTING
    uint16_t sceneRoom, sceneGroup; // the scene that answered (0xFFFF: any), for the trace
    uint16_t probeCount, observerCount;
} ComposeAdmission;

// The play change the scene that answers `key` names (ComposePackScene.play: the number of an entry of the game's
// play file; tools/layout/compose_pack.py, play_number), or 0: it names none, or the pack has no composed scene for
// the key (no pack, other game data, no row of that room, group and stage, a legacy row). The scene's picture is
// made for that play: its lifts, bands and bounds are right only while the play change runs. So a caller asks before
// it admits. It passes the number as ComposeSourcePlan.play when it can run that play change in this interval (it
// has it built for this data) and 0 when it cannot: the scene is then refused (COMPOSE_REFUSE_PLAY) and the fight is
// PC's on the existing route, the picture and the play. On any route but COMPOSED the caller runs no play change
// (ComposeAdmission.play is 0). Each stage of a room and group names its own, none inherits one: a caller that must
// know at the fight's start what the whole fight needs asks every stage (0, 1, ... below COMPOSE_MAX_STAGES).
uint32_t Compose_scenePlay(const ComposeDeclaration* declaration, const ComposeIntervalKey* key);

// Whether this exact scene key has a post-Step Split admission guard. A port can prepare the available targets
// before Step without transferring ownership, then use Compose_frame before committing the frame's route.
bool Compose_sceneGuarded(const ComposeDeclaration* declaration, const ComposeIntervalKey* key);

// The key for an encounter's entry (the battle controller live in the overworld room it was made in, up to the room change; the
// caller asks only for such an interval, never for a battle room's or a room's own). With the game on the bottom
// panel (settings->gamePanel COMPOSE_PANEL_BOTTOM: the stylus's game below) its group is always COMPOSE_PACK_ENTRY_BELOW,
// the one picture made for it (a pack without that row refuses it NO_SCENE: the notice, never a game-on-top picture).
// Else `key` as given when the pack has a row of its room, group and stage (an exact entry row, which shadows the
// generic one), then its group made COMPOSE_PACK_ENTRY when the pack has the generic entry's row
// (COMPOSE_FEATURE2_ENTRY_ROOMS). Unchanged for a group below 0 (the room alone), no pack or other game data.
// Compose_admitInterval then answers the key: a room the pack does not list for the generic rows is refused
// COMPOSE_REFUSE_SOURCE detail 3.
void Compose_entryKey(const ComposeDeclaration* declaration, const ComposeSettings* settings, ComposeIntervalKey* key);

// architecture: admit_interval(declaration, capabilities, source_plan, loans, memory) -> backend or reason.
// Never partly admits: any failed check gives EXISTING and writes nothing the caller may use.
void Compose_admitInterval(const ComposeDeclaration* declaration, const ComposeIntervalKey* key,
                           const ComposeCapabilities* capabilities, const ComposeSettings* settings,
                           const ComposeSourcePlan* sourcePlan, const ComposeLoans* loans, const ComposeMemory* memory,
                           ComposeAdmission* out);

// The admission a caption's create-at rows need ("Which call created an instance"): Compose_admitInterval, then, on
// success only, each create-at row's site object placed as its object is. A console build keeps the frozen
// Compose_admitInterval's body and adds this as its own late function, which the adapter's admissions call; a host
// build's Compose_admitInterval already places them, so there the two are one.
#ifdef __3DS__
void Compose_admitIntervalCaption(const ComposeDeclaration* declaration, const ComposeIntervalKey* key,
                                  const ComposeCapabilities* capabilities, const ComposeSettings* settings,
                                  const ComposeSourcePlan* sourcePlan, const ComposeLoans* loans,
                                  const ComposeMemory* memory, ComposeAdmission* out);
#else
#define Compose_admitIntervalCaption Compose_admitInterval
#endif

// ===[ The frame ]===

// Frame probes: facts about the game this frame that a declaration names and the runtime samples after the frame's
// Step and before its Draw (see "When probes are sampled" above). They are data: the composer never reads the game.
// A scene's probes are numbered in its declared order.
// Four kinds (Compose_probeSpec says which and what to sample):
//   NAMED     a value the port computes under that name: the port's own state, which no game variable holds (the
//             lift its follow is at, a setting, its copy of a damage number). The names are the list in
//             compose_named.h and no others; the builder refuses any other name. Must be sampled every frame: a
//             missing one gives COMPOSE_FRAME_PROBE.
//   INSTANCE  a game fact read live: one anchor of the first live instance of an object (the lowest instance id),
//             in room units, with that instance's id (ComposeProbes.instance: the game never reuses an id, so the id
//             is the instance's generation). No live instance: not sampled, and every resolver that reads it is off
//             for the frame.
//   COUNT     a game fact read live: how many instances are alive whose object is one of a set
//             (Compose_probeObjects gives the set, children already in it). Sampled every frame, as NAMED.
//   LATCHED   never sampled: Compose_frame works it out from two INSTANCE probes of one object (its previous position
//             and its speed, slots of their own that the runtime samples like any other, both from one instance) and
//             the latch. No value until the first frame the sampled instance's speed is at least the declared
//             threshold; from that frame the value is previous + (float) steps * speed (binary32, as written), held
//             unchanged for as long as that same instance (its id) is the one sampled. When it is gone or another
//             instance is sampled in its place, the value is gone with it, and the new instance latches by the same
//             rule, on its own samples: a value never outlives the instance it was taken from. The latch is per
//             instance: every instance that comes latches its own value, however many come in one interval (there is
//             no "once an interval"). The two sources are one instance's or they are nothing: both sampled with one
//             id that is not 0, or neither sampled. One without the other, an id of 0 (the runtime did not say whose
//             they are) or two ids gives COMPOSE_FRAME_PROBE; nothing is held or dropped on a guess. (The runtime
//             samples the object's first live instance only: a scene where two instances of the object overlap in
//             life, so that the second one's first fast frame goes unseen, is outside this kind.)
// and, from 0.5 (a scene with phases):
//   GLOBAL    a game global read live by name (ComposeProbeSpec.name), as a number. A global the game has not
//             written yet is not sampled (see "Not there, and a fault" below).
//   VAR       an instance variable read live by name, of the first live instance of an object (the lowest id). No
//             live instance: not sampled.
//   GLATCH    never sampled: a 0 or 1 latch the composer keeps over other probes (set on an edge, cleared on a
//             state), stepped once per executed Step in Compose_frame.
//   SET       never sampled: 1 while another probe's value is one of a list of numbers in the pack.
// and, from layout revision 10 (the operators: what a declaration can say of the game's state without a function of
// the port's for it):
//   GLOBAL, VAR  may name one element of an array (ComposeProbeSpec.index, or the element whose index the probe in
//             slot .indexProbe holds, sampled at the same point). An element the array does not have, or an index
//             that is not sampled or is no whole number from 0 up: not sampled.
//   INSTANCE  anchors beyond the positions: one alarm (ComposeProbeSpec.index says which), visible (1 or 0),
//             image_alpha, image_index.
//   PRESS     a fact about the coming Step's input: ComposeProbeSpec.object is the object whose code takes the
//             press, .press how it reads it and .key which one. Always END.
//   COND      never sampled: a test over earlier probes (compose_pack.h, ComposePackTest: a probe that is on, a
//             comparison of a probe with a number or with another probe plus a number, and NOT, ALL and ANY of
//             tests), as 1 and 0 or as two numbers of the pack.
//   GLATCH    its rules are over such tests (compose_pack.h, ComposePackRule): set, cleared or held at 0 on a test
//             that holds, that has just come to hold, or that holds after another did at the Step before, each
//             only while a gate test holds if it has one. They read any earlier probe, the worked-out ones too.
//   ROWS      never sampled: whole rows from the room row of one vertical INSTANCE probe or the middle of two (a
//             box's centre), less a number, capped at both ends, with a number for the frames a probe is missing.
//             The arena's lift can be one (so can a COND of two whole numbers).
// The worked-out kinds are worked in slot order, each from probes before it, so one reads another.
// Every probe has sample flags (ComposeProbeSpec.sample):
//   END           sampled for Compose_endFrame, not for Compose_frame: the game's state after the frame's Draw, or
//                 a fact about the coming Step's input (a PRESS). In Compose_frame it reads 0, except on a held frame, where the
//                 caller passes the samples it gave Compose_endFrame. A worked-out probe that is END (a COND, a
//                 SET, a GLATCH) is worked out by Compose_endFrame over the samples given there, every probe's;
//                 an END latch's rules step there, once per executed frame. One that is not END reads no END
//                 probe.
//   PRESENTATION  on a held frame the port feeds it from its own copy of what the game showed (a damage number),
//                 and keeps it at that value after the hold: a hold may engage while only it is unmet. The copy
//                 replays the frames the number had left exactly as the game draws them: each frame's position,
//                 sprite, colour and the writer's own alpha. The port adds no fade of its own: the game's damage
//                 number does not fade, and neither does its copy.
// Game facts (positions, room coordinates) reach the composer only this way, never as numbers in a declaration.
// Not there, and a fault (layout revision 11). Every outcome of a sampler's read of a game value is one of two
// things, and each caller's sampler maps its own reads to these (the names are the host recorder's statuses, m0rec
// format 2.4; the console's sampler gives the same answers for the same game state):
//   NOT THERE: not sampled (`have` bit 0), and the frame is composed. It is a fact of the game's state:
//     NO_INSTANCE  an INSTANCE or VAR probe with no live instance of its object;
//     UNDEFINED    the game has set no value yet: a GLOBAL before the game's first store of it (the game makes a
//                  global with that store and a save does not hold them, so a battle's own globals do not exist
//                  for its first frames, in the first fight after loading too), a VAR its instance does not have
//                  yet, an element past what its array holds;
//     NO_INDEX     an element whose index probe has no usable value (not sampled itself, or no whole number from
//                  0 up: an array read at a slot whose own source is not there yet).
//   Every reader takes such a probe as the pack says: a test of it does not hold (its NOT does), a resolver whose
//   `when` it is is off, a SET over it is not sampled either, a ROWS probe gives its `missing`, a latch's rule
//   over it does not fire. Until revision 11 a GLOBAL that was not sampled gave COMPOSE_FRAME_PROBE, which ended
//   the interval of any battle whose first frames came before the game's first store of one.
//   FAULT: the caller sets `fault`, and the frame is COMPOSE_FRAME_PROBE. The sampler or the pack is wrong, and no
//   test is taken either way on a guess:
//     NOT_NUMBER   what was read is no number: a string, a whole array where a value was named, a number where
//                  an element was named;
//     NO_VARIABLE  the game's data has no variable of that name (the builder refuses such a probe, so the pack is
//                  not this data's);
//     AMBIGUOUS    the game's data has more than one variable of that name in the probe's scope (a GLOBAL's
//                  among the globals, a VAR's among an instance's own): the sampler cannot say which is meant;
//     NO_PROVIDER  the port's own part is missing: a NAMED probe it does not provide, a PRESS whose taker's Begin
//                  Step was not seen.
//   NAMED and COUNT probes are the port's own and are always there: one that is not sampled is
//   COMPOSE_FRAME_PROBE too, with or without `fault`. An END one is sampled for every Compose_endFrame (and for
//   the held frame that gets those samples): without it that call starts no hold and ends one in force.
typedef struct {
    uint32_t version;
    float viewX, viewY, viewW, viewH; // the view this Step's Draw pass renders the application image under, room
                                      // units (the image's source rectangle): as the pass takes it, after every
                                      // Step event of the frame. A view an event moved this Step (a shake) is the
                                      // moved one; it is not the view of the Step before, nor the room's own as its
                                      // data has it (a ROWS probe's `room_view` is that one, from the pack)
    uint32_t fault;                   // @20 0, or 1 + the slot of a probe whose sampler failed (the composer tests it
                                      // against 0 only; the slot is for the caller's log), or COMPOSE_FAULT_SITE
    uint64_t have;                    // @24 bit i: value[i] was sampled this frame
    float value[COMPOSE_MAX_PROBES];  // truth: nonzero. Rows: whole native rows (a lift that is not a whole number in
                                      // [-240, 240] gives COMPOSE_FRAME_PROBE). Anchors: room units, as the game holds them.
    uint32_t instance[COMPOSE_MAX_PROBES]; // INSTANCE probes: the id of the instance value[i] was read from (0 for
                                      // the other kinds; never 0 for a sampled source of a LATCHED probe)
} ComposeProbes;

enum {
    COMPOSE_PROBE_NAMED = 0, COMPOSE_PROBE_INSTANCE = 1, COMPOSE_PROBE_COUNT = 2, COMPOSE_PROBE_LATCHED = 3,
    COMPOSE_PROBE_GLOBAL = 4, COMPOSE_PROBE_VAR = 5, COMPOSE_PROBE_GLATCH = 6, COMPOSE_PROBE_SET = 7,
    COMPOSE_PROBE_COND = 8, COMPOSE_PROBE_ROWS = 9, COMPOSE_PROBE_PRESS = 10, COMPOSE_PROBE_RAMP = 11, COMPOSE_PROBE_KINDS = 12,
};
// RAMP (compose_pack.h COMPOSE_FEATURE3_PROBE_ALPHA) is worked out by the composer, as COND and ROWS are: a port
// never samples one.
enum { COMPOSE_SAMPLE_END = 1, COMPOSE_SAMPLE_PRESENTATION = 2, COMPOSE_SAMPLE_FLAGS = 3 };
enum {
    COMPOSE_ANCHOR_X = 0, COMPOSE_ANCHOR_Y = 1, COMPOSE_ANCHOR_XSTART = 2, COMPOSE_ANCHOR_YSTART = 3,
    COMPOSE_ANCHOR_XPREVIOUS = 4, COMPOSE_ANCHOR_YPREVIOUS = 5, COMPOSE_ANCHOR_HSPEED = 6, COMPOSE_ANCHOR_VSPEED = 7,
    COMPOSE_ANCHOR_ALARM = 8,       // alarm[ComposeProbeSpec.index], as the game holds it (-1: not set)
    COMPOSE_ANCHOR_VISIBLE = 9,     // 1 or 0
    COMPOSE_ANCHOR_IMAGE_ALPHA = 10,
    COMPOSE_ANCHOR_IMAGE_INDEX = 11,
    COMPOSE_ANCHORS = 12,
};
#define COMPOSE_MAX_LATCHED 4 // LATCHED probes a scene can declare
typedef struct {
    uint8_t kind;      // COMPOSE_PROBE_*
    uint8_t anchor;    // INSTANCE: COMPOSE_ANCHOR_*
    uint16_t object;   // INSTANCE, VAR: the object index (exactly that object, not its children). COUNT: unused.
                       // NAMED with a key: the object whose code takes the press.
    char name[24];     // the declared name, NUL-terminated (port vocabulary, never game text). GLOBAL and VAR: the
                       // game's own name of the variable, as the data has it
    uint8_t sample;    // COMPOSE_SAMPLE_*
    uint8_t key;       // PRESS: what the press is (COMPOSE_KEY_NONE: no press), by .press
    uint8_t press;     // COMPOSE_PRESS_*
    uint8_t indexProbe; // GLOBAL, VAR: the slot whose value is the element's index (a sampled probe before this
                       // one, sampled at the same point), or COMPOSE_NO_INDEX_PROBE: .index says
    int32_t index;     // GLOBAL, VAR: the array element; INSTANCE with COMPOSE_ANCHOR_ALARM: which alarm.
                       // COMPOSE_NO_INDEX: the variable is no array
} ComposeProbeSpec;    // 36 bytes
#define COMPOSE_NO_INDEX (-1)
#define COMPOSE_NO_INDEX_PROBE 0xFFu
#define COMPOSE_KEY_NONE 0xFFu
enum {
    COMPOSE_PRESS_NONE = 0,
    COMPOSE_PRESS_KEY = 1,     // .key is a keyboard key, as the game's keyboard_check_pressed takes it
    COMPOSE_PRESS_CONTROL = 2, // .key is an index of the game's own control layer (UNDERTALE: control_check_pressed's
                               // argument): the probe is what that check returns in the coming Step
};
// A press may count in one state of its taker only (a writer's last page: on an earlier page the same press turns
// the page). The caller samples the press as above, whatever the state; the state is a VAR probe of the scene, sampled
// at the same point as every VAR probe is, and the composer takes the press as 0 unless that probe holds the
// declared number then. The frame's `probe` has the press as the composer took it.
// The interval's probe `slot` (0 .. ComposeAdmission.probeCount - 1). False: no such slot.
// Whether the admitted scene supplies a bottom touch plane (the default is its arena).
bool Compose_intervalHasBottomTouch(const ComposeInterval* interval);
// Read at frame admission, so unrelated bypassed draws never need a cold rules lookup.
bool Compose_intervalNativeStrike(const ComposeInterval* interval);
// Panels any declared Step reader can sample, including either state of conditional observer maps.
uint32_t Compose_stepPossiblePanels(const ComposeInterval* interval);
// Does a resolver in the interval require this named probe to be nonzero?
bool Compose_intervalWhenNamed(const ComposeInterval* interval, const char* name);
bool Compose_probeSpec(const ComposeInterval* interval, uint32_t slot, ComposeProbeSpec* out);
// A COUNT probe's object indices, ascending (*count of them), inside the pack's own bytes: an instance counts when its
// object is one of them. nullptr for any other slot.
const uint16_t* Compose_probeObjects(const ComposeInterval* interval, uint32_t slot, uint32_t* count);
// One live instance. True for a probe that its sampler reads only while its object has
// exactly one live instance: an INSTANCE or VAR probe of an interval whose scene is TOUCH_WHOLE and that was admitted
// with the stylus on (ComposeSettings.touch 1). Every caller's sampler takes such a probe by one rule
// (compose_port_probes.h ComposePort_pick is it, for the runner's instances):
//   - Count the live instances of exactly the probe's object (runner->instancesByExactObject[object]; children are
//     not counted). Live means active and not destroyed. Every entry of the bucket is counted, in any order.
//   - None: the probe is not there (NO_INSTANCE), as for any INSTANCE or VAR probe.
//   - One: the probe is read from that instance, as for any INSTANCE or VAR probe.
//   - More than one: nothing is read, and the sampler fails (ComposeProbes.fault = 1 + slot; the host recorder's
//     status MANY_LIVE). The frame is COMPOSE_FRAME_PROBE, and the caller draws the existing route's pixels, whose
//     rule (the first active, non-destroyed instance in bucket order) is then the one on the screen.
// The rule exists because the release and the composer pick differently when two instances are live. The release's
// steered-room test takes the first active instance in bucket order; an INSTANCE or VAR probe takes the lowest live
// id. With the bucket (id 20, movement 0), (id 10, movement 1), the release keeps the game on top, and a probe of
// the lowest id would make the frame whole on the bottom (reason 34).
// For any other probe, interval or the stylus Off, this is false: the kind's own rule (the lowest live id) holds, and
// a second live instance is no fault. With the stylus Off a frame is byte for byte the scene's without the key, and
// a whole frame (the only place the picks can disagree on the screen) needs the stylus on.
bool Compose_probeOneLive(const ComposeInterval* interval, uint32_t slot);

// An arena's lift is whole rows from 0 to COMPOSE_LIFT_ROWS, and in the "tall" space from -COMPOSE_LIFT_ROWS: the
// scene's own number, its probe's value in every frame, a phase's landed lift and the lift the phases come to. A
// frame whose lift is outside that is not placed (COMPOSE_FRAME_PROBE for a probe's value, COMPOSE_FRAME_FAULT past
// the phases); the builder refuses a declaration whose lift can leave it (compose_pack.LIFT_ROWS is this number).
// In range, a frame's pieces take a lift of no more than 240 - top_row (unless a close seam decides the lift): the
// rows above the lift are on the top panel at the band's place, PC row y at row top_row + y, and the panel has that
// many under it. A probe's or a phase's lift past it is held there for the frame (its pieces, its touch map and
// ComposeLatch.lift); the phases go on from their own. The builder refuses a constant lift past it (without that,
// PC rows [240 - top_row, lift) would be on no panel).
#define COMPOSE_LIFT_ROWS 240

// What carries from one frame to the next. The caller stores it and hands it back; it never edits it. Start an
// interval with all bytes zero.
typedef struct {
    uint32_t epoch;     // the frame that wrote it
    int16_t lift;       // the arena's lift in force (native rows, in the range COMPOSE_LIFT_ROWS says)
    uint8_t ended;      // the scene's end probe has been seen: ORIGINAL for the rest of the interval
    uint8_t held;       // bit k: the scene's LATCHED probe k has its value
    float value[COMPOSE_MAX_LATCHED]; // those values
    uint32_t instance[COMPOSE_MAX_LATCHED]; // and the id of the instance each was taken from
    // 0.5: the phase machine (all zero: at rest, the rest copy whole, no landed copy)
    int32_t lift256;    // @40 the arena's lift in 1/256 row (`lift` is this, in the whole rows the pieces use)
    int32_t start256;   // @44 the lift the timed phase in force began from
    int32_t edgePrev256; // @48 the edge probe's row the frame before, 1/256 row
    uint8_t phase;      // @52 the pack's phase index (0: rest)
    uint8_t t;          // @53 frames in it, this one counted (saturating)
    uint8_t flags;      // @54 COMPOSE_LATCH_*
    uint8_t holdT;      // @55 passes the hold in force has held
    uint8_t reserved[2]; // @56 [0]: COMPOSE_LATCH_MEMORY_* (0 in older latches); [1]: 0. (The latches' bits before
                         //     layout revision 10.)
    uint8_t fade[2];    // @58 255 less the rest copy's alpha; the landed copy's alpha
    uint8_t hold;       // @60 HELD or EXPECT: the pack's hold index
    uint8_t side;       // @61 1: the one-panel place of the chain that runs is the top panel's (0: the bottom's, or
                        //     no chain that goes there runs)
    uint16_t overrun;   // @62 OVERRUN: bit per phase (ComposePackHold.phases) of every chain a hold of which passed
                        //     its limit, or never began under a START hold, since the machine was last unarmed at rest
    uint64_t glatch;    // @64 bit per probe slot: a GLATCH probe's latch
    uint32_t rise;      // @72 bit per EDGE or RISE rule: what its test was at the Step before
    int16_t rows;       // @76 the scene's COMPOSE_ROWS_LAST probe: the rows it last came to with every probe sampled
                        //     (a track's: the lift it is at)
    uint8_t rowsHeld;   // @78 1: `rows` has a value
    uint8_t reserved2;  // @79 0
} ComposeLatch;         // 80 bytes
enum {
    COMPOSE_LATCH_HELD = 1,    // the game is held: the next Compose_frame is a held frame (no Step ran before it)
    COMPOSE_LATCH_LATE = 2,    // a phase's deadline (done_before) came true inside its chain: a fault of the
                               // declaration or of a missing hold; a record, a test and a gate fail on it
    COMPOSE_LATCH_RESUMED = 4, // a hold has ended since the machine was last unarmed at rest (`hold_resumed`)
    COMPOSE_LATCH_OVERRUN = 8, // a hold passed its limit and the game was resumed with the chain unfinished: as LATE.
                               // While it is set no hold that covers a phase of that hold's engages, and no start
                               // is left to one (`overrun` has the phases of each such chain; a hold of another
                               // chain does its work): the stall is one limit a chain an arming, never one before
                               // every Step. Cleared with `overrun`, as LATE, MISSED and RESUMED are, when the
                               // machine is unarmed at rest.
    COMPOSE_LATCH_MISSED = 16, // a press hold's `expect` was not met after the Step the press went to: the game did
                               // not take the press the hold was engaged on: as LATE
    COMPOSE_LATCH_SPENT = 32,  // a chain has started since the rest phase was last unarmed (one chain an arming).
                               // Unarmed: rest's `until` off on a frame at rest, or on a frame of the chain itself
                               // (COMPOSE_LATCH_MEMORY_UNARMED): an arming that drops and comes back while the
                               // chain runs is a new one and has its own chain, unless the chain then leaves a
                               // wait under it (the chain is that arming's); one held through it has none.
    COMPOSE_LATCH_EXPECT = 64, // the next executed frame is P, the one whose Step the press of hold `hold` went
                               // to: its Compose_endFrame checks the hold's `expect` (ComposePackHold)
    COMPOSE_LATCH_LEFT = 128,  // this frame left a chain's start to a START hold whose trigger it saw (the hold
                               // engages at its end, and the chain begins on the first held frame); a start is
                               // left once
};
// ComposeLatch.reserved[0] (byte 56), the machine's memory beside `flags`, which is full. It is part of
// layout revision 12: no struct, offset or pack changed, and 0, what every latch had there before, is "nothing
// remembered", so a latch and a record of the revision from before read as they did. A recorder carries the byte.
// UNARMED: rest's `until` was off on a frame of the chain that runs or has just come back to rest (the frame that
// comes back counted), and the chain has left no wait with `until` on since. Rest does not step on those frames,
// so it did not see it. A wait left with rest's `until` on (by the wait's own `until` or by a start `during` it)
// clears the bit: only a wait moves on the game's say, so the chain has gone on under the arming that is on now
// and is that arming's one chain (a chain that stayed landed through a turn's end and the next commit, and then
// served that commit's turn, comes back to rest SPENT). A timed phase clears nothing. The flags of the turn
// before stay through such a chain as they always did. Rest's next step, the bit set, clears SPENT,
// RESUMED, LATE, OVERRUN, MISSED and `overrun` as its own unarm does, clears this bit, and then reads `until`: on
// again, it is a new arming. (Before it an arming that dropped inside a chain and was back on by rest's first step
// kept SPENT and the fault flags of the turn before, and the whole next turn had no chain.)
// Compose_endFrame of the frame that came back to rest finds the bit set and those flags still in the latch (rest has
// not stepped). Where it asks whether a hold's chain would begin, it reads the latch as that step will leave it: a
// new arming's hold engages on that frame as a first arming's does. It changes nothing in the latch for it.
#define COMPOSE_LATCH_MEMORY_UNARMED 1

typedef struct {
    uint8_t active;     // the game draws on this panel this frame
    uint8_t portCount;
    uint8_t reserved[2];
    ComposeRect game;   // the panel's game rectangle: what a FILL covers, what a clear may clear
    ComposeRect port[COMPOSE_MAX_PORT]; // port-owned rectangles inside it: no piece, FILL included, may change their
                                        // pixels (the backend masks them, or draws the port's overlay after the game's
                                        // last write of the frame)
} ComposeWindow;

// A bottom-panel sample back to the PC image. A sample inside no region hits nothing (the hinge side of a lift, a
// lent panel). Regions do not overlap.
typedef struct {
    ComposeRect panel; // bottom-panel pixels
    float dx, dy;      // pc = panel - (dx, dy)
} ComposeTouchRegion;
typedef struct {
    uint32_t id;       // the epoch of the frame that composed it: present publishes it with the image it shows
    uint32_t count;
    ComposeTouchRegion region[COMPOSE_MAX_TOUCH];
} ComposeTouchMap;

enum {
    COMPOSE_FRAME_OK = 0,
    COMPOSE_FRAME_END = 1,     // the interval is over (the player's settings no longer match the admission): nothing
                               // was composed; admit again before this frame's Draw. The scene's end probe does not
                               // end the interval: from that frame on its frames are OK with route ORIGINAL.
    COMPOSE_FRAME_PROBE = 2,   // a NAMED or COUNT probe was not sampled, the sampler failed (ComposeProbes.fault), a
                               // lift is no whole row of its range, or a LATCHED probe's two sources are not one
                               // instance's (one without the other, no id, two ids): nothing was composed and
                               // frame.next holds nothing; the caller ends the interval on the existing route before
                               // this frame's first write. (A game fact that is not there is not this: see "Not
                               // there, and a fault".)
                               // OPEN for 1.0: once the existing route is gone, an interval that ends here (or as
                               // VIEW, FAULT, a refused admission) has no route to end on. What the caller shows
                               // then is not decided; the expected answer is the Original layout (route ORIGINAL,
                               // nothing composed) until the battle ends. Nothing in this file promises it yet.
    COMPOSE_FRAME_VIEW = 3,    // the view is empty or not finite: as PROBE
    COMPOSE_FRAME_FAULT = 4,   // a table bound was passed (which a checked pack cannot do), or two translated pieces
                               // of one placement have a pixel of one panel in common this frame, at any two offsets
                               // (one call would blend that pixel twice; the builder refuses the placements whose
                               // rows it knows, this is for the rows a probe moves): as PROBE
    COMPOSE_FRAME_STAGE = 5,   // the scene's end probe was seen and the room and group have a next stage: nothing
                               // was composed; admit again with ComposeIntervalKey.stage one more, before this
                               // frame's Draw, and start from a zeroed latch
};
#define COMPOSE_END_HOLD 1u

// One table placement: the pieces a draw of that placement yields, before any cull.
typedef struct {
    uint8_t first, count; // pieces[first .. first + count)
    uint8_t flags;        // COMPOSE_WRITE_* of a draw that gets this placement
    uint8_t stay;         // 0, or the placement a full-view draw gets in this one's place ("Exact forms")
    uint32_t maps;        // bit per sampling map this placement writes, for Compose_readPlan. A sampling map is a
                          // panel, an offset and the panel rectangle it shows: two clips are two maps.
} ComposePlacement;

// The frame. Public so the recorder and the preview can print it. Compose_frame writes it; the adapter can attach ink history.
typedef struct {
    uint32_t status;                 // COMPOSE_FRAME_*
    uint32_t epoch;
    uint8_t route;                   // the interval's, or ORIGINAL once the latch has ended
    uint8_t hingeRows;
    uint8_t clipCount, placementCount, pieceCount;
    uint8_t observerCount;
    uint8_t gamePanel;               // the panel a piece of the game's own place (the identity) goes to this frame:
                                     // the interval's, or COMPOSE_PANEL_BOTTOM in a stylus's whole frame (layout 16)
    uint8_t reason;                  // COMPOSE_ORIGINAL_TOUCH in a frame that is the stylus's whole place, else 0
    uint32_t mapKey;                 // changes when any sampling map of the frame's table (panel, offset, rectangle)
                                     // differs from the frame before (a lift moved), or an observer whose plane
                                     // follows a probe reads through the other plane: contents written under an
                                     // older key are no single map's
    uint32_t observerMap[COMPOSE_MAX_OBSERVERS]; // per declared observer: its one sampling map's bit this frame
    ComposeWindow window[COMPOSE_PANELS];
    ComposeTouchMap touchMenu;       // the map of a pen on a menu (the caller knows which pen it has: the game's
                                     // own menu state). The lifted layer arena: its lifted rows down to seam - lift,
                                     // the HUD's rows from the seam down in place, no hit between. Else `touch`
    union {
        uint32_t reserved7[14];     // keep the draw fields where they were (0.4 kept its 16 clips here)
        struct ComposeReadInk* readInk; // optional, installed for this frame's opaque read-cover proof
    };
    ComposePlacement placements[COMPOSE_MAX_PLACEMENTS];
    ComposePiece pieces[COMPOSE_MAX_FRAME_PIECES];
    ComposeTouchMap touch;           // bottom panel; count 0 when the bottom is not the game's this frame. The
                                     // map of a pen that plays: a defence's (it steers the SOUL) and a tap's
    // A frame with entryRows: the objects whose instances an entrant makes as its reaction to a held yellow shot's
    // Top contact (the caller's, set after Compose_frame from its flight table; play/shot_life.inc). Their draws are
    // answered per draw, as an entrant's are, and a child born while its maker's Top copy was moved draws its Top
    // copy by ComposeOperands.reactDy. reactCount 0: none. They were reserved, 0
    uint16_t reactObjects[COMPOSE_MAX_REACTS];
    // Each reaction object's row edge, filled with it: the sprite (COMPOSE_REACT_NO_EDGE: none) of the row its Draw
    // lays out [1] room units apart from its x to the room's two ends ([2] the room's width), whose last tiles the
    // moved Top copy continues outward across the panel's clip (compose.c reactEdgeSide). They were reserved, 0
    uint16_t reactEdge[COMPOSE_MAX_REACTS][3];
    union {
        uint32_t reserved4[2];       // 0 (0.4 kept `next` here; the members a draw reads stay where they were)
        // The caller's latched yellow-shot tails (ComposeTails, below), installed after Compose_frame (which leaves it
        // NULL); a draw whose operands name one (ComposeOperands.tail) is answered by it
        const struct ComposeTails* tails;
    };
    uint16_t observerRows[COMPOSE_MAX_OBSERVERS][2]; // per declared observer: the PC rows [[0], [1]) it may read
    float viewX, viewY, cx, cy;      // the view and its room units per native pixel (see "Spaces")
    const ComposeInterval* interval;
    uint16_t pieceRepeat[COMPOSE_MAX_FRAME_PIECES]; // each table piece's repeat word (0: none; rev 19): its period P,
                                     // with COMPOSE_REPEAT_ONCE_WORD for the "down once" mode. Compose_repeatCopies reads it
    uint8_t observersRuntime;        // bit per lift-only observer that checks its named contributors per draw
    uint8_t panels;                  // bit per panel this frame may draw or clear (entryall D6-a): 3 a composed
                                     // frame's, 1 << gamePanel an ORIGINAL frame's and a COMPOSE_PACK_ENTRY_BELOW
                                     // scene's (the other panel is the port's: its consoles, or its backlight off).
                                     // It was reserved, 0
    uint8_t entryRows;               // 1: a composed frame of an interval with entrant rows (COMPOSE_FEATURE3_ENTRY_PROJECT)
                                     // at lift 0: every draw's caller fills ComposeOperands.entry*. It was reserved, 0
    uint8_t reactCount;              // reactObjects' count (0 to COMPOSE_MAX_REACTS). It was reserved, 0
    // Private to compose.c from here on.
    float line[COMPOSE_MAX_RESOLVERS + 1][2]; // each resolver's thresholds as room lines for this view
    uint8_t on[COMPOSE_MAX_RESOLVERS + 1];    // each resolver: its phase and its probes allow it this frame (bit 0);
                                              // COMPOSE_ON_UNIFORM: its answer is the frame's ("A row's answer for the
                                              // frame"; [COMPOSE_MAX_RESOLVERS]: the scene's default's)
    float two[8][4];                 // each two_endpoint resolver's a, b, U0, U1
    float icx, icy, viewR, viewB;    // 1 / cx, 1 / cy (the cull only), the view's right and bottom edges
    ComposePiece pass;               // the one piece of a draw that is not to the application image
    uint8_t mapCount;                // the frame's sampling maps: bit i of a `maps` word is map i
    uint8_t mapPanel[32];
    float mapDy[32];
    ComposeRect mapRect[32];         // the panel pixels map i shows
    uint8_t pieceMap[COMPOSE_MAX_FRAME_PIECES]; // each table piece's map (COMPOSE_NO_MAP: a FILL piece, a piece under
                                     // full alpha, a GROUP piece)
    uint8_t pieceChannel[COMPOSE_MAX_FRAME_PIECES]; // each table piece's alpha channel (0: none; COMPOSE_CHANNEL_PROBE:
                                     // a RAMP probe's, whose alpha is the piece's own and not in `alpha`)
    uint64_t nodes;                  // the scene's predicate nodes this frame, after the phase step
    int32_t splitLift, splitRide;    // the split's pieces this frame: the lift and the ride they are made at (a whole
                                     // frame of a split interval too: a lingering copy's life)
    uint8_t splitTop, splitPlace;    // ... it rides (the TOP_ONLY templates), it is at the one-panel place
    uint8_t stepped;                 // 1: the split's state stepped this frame (its frames, and its whole frames)
    uint8_t observersMoving;         // bit per declared observer whose plane moves with the lift this interval
                                     // (COMPOSE_FEATURE_MOVING_READ; layout revision 17 (f): it was reserved, 0)
    // Public again (0.5).
    ComposeLatch next;               // what Compose_endFrame finishes; the caller publishes its answer as the latch
    uint8_t phase, phaseT;           // the phase in force and its frame (1, 2, ...); 0, 0 at rest
    uint8_t alpha[2];                // the rest copy's alpha and the landed copy's
    uint8_t held;                    // 1: a held frame (the latch came in HELD)
    uint8_t groupCount;              // the composite pieces of this frame's group runs
    uint8_t groupChannel[COMPOSE_MAX_GROUP]; // each one's channel bit (1: rest, 2: landed)
    int16_t groupTop;                // the interval's Compose_groupRows top (0 without a group plane; was reserved, 0)
    ComposePiece group[COMPOSE_MAX_GROUP]; // where a run of the group target goes: one piece a fading copy, alpha its
                                     // copy's, clipRect its plane's rows on that panel
    ComposeRect clips[COMPOSE_MAX_CLIPS]; // the frame's clip rectangles (0 and 1: each panel's whole game rectangle)
    float probe[COMPOSE_MAX_PROBES]; // every probe's value this frame, the worked-out kinds included
    uint64_t probeHave;              // bit i: probe[i] has a value this frame
    int16_t mapDx[32];               // native pixels relative to the panel's game rectangle
} ComposeFrame;
#define COMPOSE_NO_MAP 0xFFu

// architecture: compose_frame(settings, probes, latch, epoch) -> windows, resolvers, next latch.
// Writes *out whole. The same inputs give the same bytes.
// With phases (0.5): the phase machine steps once per call, held frame or not: the first frame of a timed phase is
// the frame its start holds (t = 1 of its length). On a held frame (latch->flags has COMPOSE_LATCH_HELD) no Step ran:
// the caller passes the probes it gave Compose_endFrame, the game's own latches do not step, and the frame's draws
// are the kept ones of the last executed frame, resolved again against this frame.
// A Split scene with "compose_while": {"while": <probe>} returns OK/EXISTING while its post-Step sample
// is zero or absent. The port uses its ordinary drawing, presentation and touch path for that frame. On
// a nonzero sample, the frame is composed, with an applicable touch_whole still taking precedence. The
// interval stays valid across either edge. A fault is still a refusal, and settings and room changes still
// require readmission. Original ignores the guard and uses its normal game panel.
void Compose_frame(const ComposeInterval* interval, const ComposeSettings* settings, const ComposeProbes* probes,
                   const ComposeLatch* latch, uint32_t epoch, ComposeFrame* out);

// The hold decision, once per loop pass: after the frame's Draw and after the coming Step's input is sampled, before
// that Step. `frame`: the last Compose_frame's answer. `probes`: every probe sampled at this point (the game's state
// after Draw; the END probes, a press among them; the PRESENTATION probes as the port's copies have them). Writes
// *next whole: frame->next, finished. COMPOSE_END_HOLD: no game code runs this pass (no Step, no Draw event, no
// alarm, no input use; the sampled input is kept for the Step that follows the hold); the caller calls Compose_frame
// with *next and these probes and replays the kept draws. 0: the Step runs, with *next as the latch.
// A frame that is not OK or not composed: 0, and *next is frame->next. A scene without holds: 0, and its END probes
// are worked out and its END latches step as in any other (once per executed frame: the caller calls this every
// pass, holds or none).
// A sampler that failed (probes->fault is not 0), and an END probe that is NAMED or COUNT and not sampled (the
// port's own: always there): 0, no END latch steps, no hold engages and none goes on. In each of these cases a
// hold that was in force ends here: *next has no COMPOSE_LATCH_HELD, so the Step the caller runs now is followed by
// an executed frame, and it has COMPOSE_LATCH_OVERRUN with the hold's chain, as a hold that passed its limit has.
// The game's clock on a held pass is the runner's and the caller's to keep: the composer has no
// clock. A hold stops the game, so the time the game can read (current_time, get_timer, delta_time, anything else
// counted from the wall clock) must not count a held pass: the Step after a hold reads what it would have read with
// no hold. A caller that only skips the Step lets a hold of 20 passes add about 667 ms to the game's next read.
uint32_t Compose_endFrame(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next);

// The PC rows the group target holds for this interval, [rows[0], rows[1]): rows[0] is 0 or above it, down to
// -COMPOSE_GROUP_ABOVE_MOST, and rows[1] is 240. A group plane's copy can show PC rows above row 0 (the every-room
// row's "as_is" at the top opens its top piece: Asgore's spear swipe fading in at PC row -13, G101), and a draw that
// goes to the target while the copy fades keeps those rows, as the draw that does not fade shows them. The top is the
// least PC row any copy of the scene's group plane can show at any lift, hinge or ride, worked out from the pack's
// templates at the admission; a scene whose plane can show a row above -COMPOSE_GROUP_ABOVE_MOST, or one its numbers
// do not bound, is malformed: the builder never writes one (compose_pack.py group_top), and the composer drops it as
// it drops any scene its checks fail (COMPOSE_REFUSE_PACK_INVALID). Returns false (rows 0, 0) for an interval without
// a group plane. ComposeFrame.groupTop is rows[0] on every frame of the interval.
// The backend sizes the target from it at the admission and draws the target's rows above PC row 0 with the view's
// projection moved up by -rows[0] whole rows (a translation, no scale: see compose.h "Alpha").
bool Compose_groupRows(const ComposeInterval* interval, int32_t rows[2]);

// One draw of a REPEAT piece's call (rev 19): draw the call on the piece's panel at (piece dx, dy), showing only its
// PC rows [pc0, pc1), clipped to the piece's clipRect. k: 0 the call at the piece's own offset, -1, -2, ... the copies
// above it (rows [-P, 0) of the call), 1, 2, ... those under it (rows [240, 240 + P)). A "down once" piece
// (compose_pack.h COMPOSE_TEMPLATE_REPEAT_ONCE) lists k 0, rows [240, COMPOSE_REPEAT_OPEN) at its offset, and k 1, rows
// [240 - P, 480 + H - P) at its offset + P, H the frame's hinge rows (ComposeFrame.hingeRows).
typedef struct {
    float dy;
    int16_t pc0, pc1;
    int16_t k;
    int16_t reserved; // 0
} ComposeRepeatCopy;
#define COMPOSE_REPEAT_MOST 34 // copies one piece can list: 240 / COMPOSE_REPEAT_LEAST + 2 a side's partial ones + the base
#define COMPOSE_REPEAT_ONCE_WORD 0x8000u // ComposeFrame.pieceRepeat: the piece's period is the "down once" mode's
#define COMPOSE_REPEAT_OPEN 32767 // a "down once" base's last PC row: none (pc1)

// The draws a COMPOSE_PIECE_REPEAT piece of `frame`'s answer makes of a call whose PC rows are [callRows[0],
// callRows[1]) (its bounds through the frame's view: the cull's rows): each one that shows a row inside the piece's
// clipRect, the base first, then upwards, then downwards. Writes them to out[COMPOSE_REPEAT_MOST] and returns the
// count (0: none shows; a piece without the flag: 0). The copies are disjoint, so the call blends each pixel once.
uint32_t Compose_repeatCopies(const ComposeFrame* frame, const ComposePiece* piece, const float callRows[2],
                              ComposeRepeatCopy* out);

// A run of the group target ends: where its picture goes. `mask`: the run's channel mask (its pieces' `alpha`).
// `bounds`: PC pixels the run drew to (any rectangle that holds them). Writes up to COMPOSE_MAX_GROUP pieces to
// `out` (panel, offset, clip, alpha: draw the target's `source` pixels there once, premultiplied source over) and
// the PC rectangle of the target they come from to *source. Returns the count (0: nothing of the run is shown).
uint32_t Compose_groupPieces(const ComposeFrame* frame, uint32_t mask, const ComposeRect* bounds, ComposePiece* out,
                             ComposeRect* source);

// What a resolver asks the backend to add to a call's own geometry (the pack's COMPOSE_EXTEND_*; 0: nothing). The
// composer places the call; the added geometry is the backend's (compose_extend.h makes it), and a draw such a
// resolver answers keeps every piece of its placement for it ("cull").
uint32_t Compose_caseExtend(const ComposeInterval* interval, uint32_t resolver);

// Whether a resolver's last draw is kept for a named fill (the pack's COMPOSE_EXTEND_RETAIN, compose_pack.h): the
// fill's resolver index, its form in *form (COMPOSE_RETAIN_*; form may be NULL), or COMPOSE_PACK_NONE for a row
// that keeps nothing. The keeping and the second draw are the caller's; the composer answers both draws as the row's.
uint32_t Compose_caseRetain(const ComposeInterval* interval, uint32_t resolver, uint32_t* form);

// A two_endpoint row's terms at the scene's rest, for a Step (Split play, play/shot_stretch.h): what Compose_frame
// gives that row on a frame whose lift is the scene's rest lift and that does not ride, made from the interval alone
// (no frame, no latch, no Draw). `two` is the row's index among the scene's two_endpoint rows (declaration order).
// The caller works a, b, U0, U1 out with Compose_twoTerms from the two endpoint probes' values it samples itself
// (fromProbe, toProbe: Compose_probeSpec), so a Step and its Draw use one map. False: no such row, or its offsets are
// not the pack's alone at rest (a lift probe, a live lift row, an endpoint plane with a probe term). Whether the
// frame is at rest is the caller's to know (its own gate); this says only what rest is.
typedef struct {
    float sFrom, sTo;                // S(from), S(to): each plane's stacked offset (compose_two.h)
    uint8_t resolver, fromProbe, toProbe, hinge;
} ComposeTwoRest;
bool Compose_twoRest(const ComposeInterval* interval, uint32_t two, ComposeTwoRest* out);

// ===[ One draw ]===

enum { COMPOSE_EVENT_DRAW = 0, COMPOSE_EVENT_DRAW_GUI = 1, COMPOSE_EVENT_OTHER = 2 };
enum {
    COMPOSE_CALL_SPRITE = 0, COMPOSE_CALL_TEXT = 1, COMPOSE_CALL_RECT = 2, COMPOSE_CALL_PRIMITIVE = 3,
    COMPOSE_CALL_TILED = 4, COMPOSE_CALL_SURFACE = 5, COMPOSE_CALL_CLEAR = 6,
};
// COMPOSE_CALL_RECT is a FILLED rectangle (or one the game fills with a gradient). A rectangle's outline
// (draw_rectangle with outline true, or four lines) is COMPOSE_CALL_PRIMITIVE: its bounds can enclose the view and
// its pixels are four lines. A cover test (the cover kind) is passed by a call whose bounds enclose the view and
// whose pixels fill its bounds: never a PRIMITIVE or a TEXT, whatever the resolver's placements. Where the covering
// placement is a fill, only a RECT passes, and a SPRITE under "A sprite as a fill"; a TILED or a
// SURFACE call takes the resolver's other placement. A draw the game makes at alpha 0 is resolved and
// committed like any other (it sets the instance's landed bit, "The top copy of a hazard"); only its emission may
// be skipped.
// A line (draw_line and its width and colour forms, a run of lines) is COMPOSE_CALL_PRIMITIVE too. The composer
// neither classes a call nor bounds it: a resolver that places lines by their rows (call_bounds) works only when the
// caller passes ACTUAL bounds, and a line's are its end points' box grown by its width on every side (a wide line's
// ink reaches half its width past both ends' rows). With UNKNOWN bounds the resolver's `unknown` place is taken.
// Who draws and what. Indices are the data's (the pack was resolved on the same data).
typedef struct {
    uint16_t object;   // the drawing instance's object index, or its site object ("Who created an instance");
                       // COMPOSE_NO_OBJECT outside any instance's event
    uint8_t event;     // COMPOSE_EVENT_*
    uint8_t call;      // COMPOSE_CALL_*
    int32_t asset;     // the sprite index for SPRITE and TILED, else -1. A row names a sprite from 0 to 0xFFFE: a
                       // draw of any other index is a draw of no row's sprite
} ComposeSite;
#define COMPOSE_NO_OBJECT 0xFFFFu

// What the bounds a caller passes mean. A declaration names the convention it expects per resolver; the composer
// culls only on ACTUAL bounds.
enum {
    COMPOSE_BOUNDS_UNKNOWN = 0,      // none (the legacy "left > right")
    COMPOSE_BOUNDS_ACTUAL = 1,       // an axis-aligned box that contains every pixel the call can write, after its own
                                     // origin, scale and rotation (conservative is fine; too small is a bug)
    COMPOSE_BOUNDS_FIRST_CORNER = 2, // a text call: the first line's corner only (bounds[0..1]; [2..3] repeat it)
    COMPOSE_BOUNDS_TILED_PROXY = 3,  // a tiled draw: the room or view it tiles over, not the ink
};
// The draw's own operands, sampled at this submission (so a write earlier in the same Draw event is seen).
typedef struct {
    float instY;       // the drawing instance's y now, room units (0 with COMPOSE_NO_OBJECT)
    float x, y;        // the call's position argument (a sprite's pivot, a text's corner), room units
    float bounds[4];   // left, top, right, bottom, room units, as boundsKind says
    uint8_t boundsKind; // COMPOSE_BOUNDS_*. Any other value: the bounds are known to no row, as with UNKNOWN
    uint8_t landed;     // 1: the drawing instance has been whole on the bottom panel (its own bit: "The top copy
                        // of a hazard"); 0 with COMPOSE_NO_OBJECT
    uint8_t quad;       // 1: what reaches the renderer's entry is one texture page item, whole, in one colour and
                        // alpha, at angle exactly 0 (any scale, mirrored or not), with the texture filter off
                        // (point sampling) and a plain world matrix; and the item's bounding box, at the call's
                        // origin (0,0 for a stretched call) and scale, has area and holds the view within
                        // COMPOSE_QUAD_NEAR. The pixels decide it, not which game function drew: a stretched call
                        // and a whole background count; a nine-slice sprite does not. `bounds` is exactly that box
                        // (the clear margin of an item stored trimmed included), nothing added. 0: anything else,
                        // or a caller that does not say ("A sprite as a fill" is all that reads it)
    uint8_t excursion;  // 0 or 1 from Compose_excursionRead, or its attested replay value. 0 for untracked draws.
    // An entrant's motion as created (compose_pack.h COMPOSE_FEATURE3_ENTRY_PROJECT): the drawing instance's ystart
    // and vspeed now, filled (entry 1) by every caller of a frame with entryRows. 0 (absent: no instance, a caller
    // or capture before them) is never read as motion: an entrant's Top copy is refused (COMPOSE_WRITE_REFUSED).
    // COMPOSE_ENTRY_OPERANDS_CUT suppresses the scoped approach and any trailing Top ink at its rejoin.
    float entryYStart, entryVspeed;
    uint8_t entry;
    // A reaction child's (ComposeFrame.reactObjects, filled with entry*): react 1 when its maker's Top copy was moved
    // at its birth, reactDy the room units from its game y to that copy's (constant for its life). 0: drawn as itself.
    uint8_t react;
    // 1 + the slot of this instance's latched tail in frame->tails (0: none), filled by the caller for an admitted tail
    // of the declared transit object only (ComposeTails, below)
    uint8_t tail;
    uint8_t entryReserved; // 0
    float reactDy;
    float reactX;   // the reaction instance's x, for the native tile ordinals of a declared row edge
} ComposeOperands;
enum { COMPOSE_ENTRY_OPERANDS_CUT = 2 };

// The caller owns one bounded record for each tracked live instance generation. Zero the records at interval/stage
// admission (including already-live instances) and at attack entry. At attack end, keep valid samples of the same
// generation from the immediately preceding Step so the next sample can continue or open an excursion. Zero the
// remaining records. Discard a generation's record at destruction, replacement, object change or instance-ID reset.
// Assign a new lifetime token on reuse. Treat the record's fields as private to the functions below.
typedef struct {
    uint32_t lifetime, step;
    float edge, top, motion0, motion1;
    uint8_t sampled, seenBottom, active;
} ComposeExcursion;

enum {
    COMPOSE_MOTION_NONE, COMPOSE_MOTION_SPRITE, COMPOSE_MOTION_LINE, COMPOSE_MOTION_SKULL, COMPOSE_MOTION_INSTANCE
};
// Which geometry establishes this site's excursion. NONE needs no record. Look up the same effective
// site object that the resolver uses. Sites on one live instance with the same motion source share a record.
uint32_t Compose_motionKind(const ComposeInterval* interval, uint32_t siteObject);
// Which per-object answers an interval can give at all, from its own resolver rows (every chain's ids are among them):
// COMPOSE_TRACKS_MOTION when a row names a motion source (Compose_motionKind answers only from such a row),
// COMPOSE_TRACKS_LINGER when a row lingers (Compose_lingers). A clear bit means that function answers NONE (false) for
// every object of this interval, so a caller's sweep over the objects asking it has nothing to find. 0 for NULL or a
// route other than COMPOSED (where both answer NONE). One walk of the rows; nothing is kept.
enum { COMPOSE_TRACKS_MOTION = 1u, COMPOSE_TRACKS_LINGER = 2u };
uint32_t Compose_intervalTracks(const ComposeInterval* interval);

// Runtime motion diagnostics. The caller names and counts each diagnostic in its interval/replay output,
// with scene/stage, generation, executed Step and motion kind when known. Missing producer inputs use the
// corresponding NO_* reason. Except for STEP_GAP, on fault the caller invalidates the sample and fails the operation.
// A missing operand cannot be supplied as an inactive bit. At admission, leave ComposeSourcePlan.motion at 0
// if the interval's live or replay producer cannot fulfill the contract (COMPOSE_REFUSE_MOTION).
enum {
    COMPOSE_MOTION_SAMPLED = 0,
    COMPOSE_MOTION_INVALID_SAMPLE,  // at least one supplied room coordinate was nonfinite
    COMPOSE_MOTION_NO_STORAGE,      // no record slot for a tracked generation, or no room for the read answer
    COMPOSE_MOTION_NO_STEP,         // executed Step identity or required Step observation unavailable
    COMPOSE_MOTION_NO_GENERATION,   // live instance generation unavailable
    COMPOSE_MOTION_NO_TURN,         // authoritative attack-turn boundary unavailable
    COMPOSE_MOTION_NO_EDGE,         // room row at PC row zero unavailable
    COMPOSE_MOTION_NO_GEOMETRY,     // tight owner bounds or the declared motion coordinates unavailable
    COMPOSE_MOTION_NO_BOTTOM,       // actual overlap of the committed owner ink with Bottom cannot be determined
    COMPOSE_MOTION_NO_REPLAY,       // a recorded tracked draw lacks a versioned, matching excursion operand
    COMPOSE_MOTION_STALE_SAMPLE,   // a read or overlap has no sample for its exact generation and Step
    COMPOSE_MOTION_STEP_GAP,       // missing intervening Steps in this lifetime, current sample is readable
#ifdef COMPOSE_LINGER_EXCURSION
    COMPOSE_MOTION_LINGER_NOT_TRACKED, // slot is absent or holds an ordinary copy
    COMPOSE_MOTION_LINGER_ENDED,      // the copy has retired and its slot awaits compaction
    COMPOSE_MOTION_LINGER_NO_OVERLAP, // live copy's primary draw left no Bottom ink in its clip
    COMPOSE_MOTION_LINGER_NO_PRIMARY, // no unconsumed primary draw is available to observe
    COMPOSE_MOTION_LINGER_HELD,       // held passes cannot establish an observation
#endif
};

// Sample once per executed game Step for each live tracked generation, before its first tracked resolve.
// Sweep INSTANCE and SPRITE with default Draw from Step. For LINE, SKULL, and INSTANCE or SPRITE with
// an own or inherited custom Draw, sample from the owning Draw when it produces ink. Skipped Draws can
// cause STEP_GAP for these sources. For a Step-swept source STEP_GAP indicates a missed adapter sample
// and its count is expected to be zero. Held and secondary passes never sample.
// Supply room units. edge is the room row at PC row zero and top is the tight attack bounds' minimum ink row
// before any cover override. For INSTANCE, use instance room Y for both motion rows. For SPRITE use the
// tight union of the owning site's ink and the owning sprite's room-space draw anchor Y twice. A changing
// ink centre due to rotation, scale or artwork alone is insufficient for motion. For LINE use the combined stroke bounds
// and both ordered outer-stroke endpoint rows. For SKULL use the skull's bounds and centre Y twice,
// before either skull or beam draws. Use their own geometry for resolving and clipping each submission.
// After observed Bottom overlap, an outward crossing by the attack's own motion can arm permission. The
// active bit survives the return until the ink is wholly back inside (top >= edge). A repeat of the same
// lifetime and Step with finite inputs does not change state. A new generation or a Step gap cannot
// establish a crossing. STEP_GAP retains an already active excursion while top < edge and records the
// new sample for Read and ObserveBottom. Count STEP_GAP, then use the current answer through Read.
// INVALID_SAMPLE clears the record. Report unavailable executed Step identity or observation as NO_STEP.
uint32_t Compose_excursionStep(ComposeExcursion* state, uint32_t lifetime, uint32_t step, float edge,
                               float top, float motion0, float motion1);
// Read before each tracked resolve, including secondary Top or held passes, keyed by the Step whose draw
// is reused. Supply a nonnull active output. On SAMPLED, copy *active into ComposeOperands.excursion.
// On fault, the output is untouched. A null output returns NO_STORAGE.
// Replay with a versioned bit bound to the exact generation and executed Step can supply it directly.
uint32_t Compose_excursionRead(const ComposeExcursion* state, uint32_t lifetime, uint32_t step, uint8_t* active);
// After committing a live owning draw, call only when its tight ink actually overlaps its resolved Bottom
// clip on both axes. Candidate pieces, a cover proxy, a dependent beam and secondary or held passes do not
// establish overlap. This only affects later executed Steps. A completed own draw with no overlap is valid.
uint32_t Compose_excursionObserveBottom(ComposeExcursion* state, uint32_t lifetime, uint32_t step);

// The most a cover resolver's slack can be, room units (the builder refuses a larger one): a call whose bounds do
// not hold the view within this passes no cover test, so a caller may leave its `quad` 0 without looking.
#define COMPOSE_QUAD_NEAR 16

// A sprite as a fill. A fill gives up the call's geometry and paints one colour, so a sprite call may take one only
// when every pixel of the view gets the same texel from it. PC's picture decides that, not the declaration's word:
// a cover that goes to a fill gives it to a sprite call only when all of these hold.
//   - The row names the sprite (COMPOSE_RESOLVER_SPRITE) and its texelsW is not 0. The builder made the row from
//     the game's own texels. A row names a sprite, never a frame of it: the frame drawn is the call's.
//   - The call is a quad (ComposeOperands.quad): one whole item, angle 0, one colour, point sampled, as the
//     renderer's entry sees it. The composer sees a box and a pivot, and those cannot tell a turned sprite from a
//     straight one; and a filtered texel's edge is blended with its neighbour on the page, so the caller says which
//     filter the call is drawn with.
//   - Its bounds hold the view (the cover test, with the resolver's slack).
//   - Either the sprite's every frame is one colour, each frame its own (COMPOSE_TEXELS_ANY: a white or a black
//     pixel scaled up, a pixel whose frames go from white to grey), or the view lies inside one texel's rectangle:
//     the bounds cut into texelsW by texelsH equal cells, and the cell under the view's first corner holds the
//     whole view, with no slack (a small picture drawn tens of thousands of times its size, whose first texel is
//     the whole screen). The cells are the same for a mirrored call; which texel a cell is, is not.
// Any other sprite call takes the resolver's other placement, as an ordinary sprite draw.
// The emitter's part (the backend's): it never reads a texel on the CPU and never submits the call's own quad
// (millions of pixels wide, past the GPU's range). It draws the fill's rectangle with the call's texture, colour,
// alpha and blend, every vertex's texture coordinate at the centre of the texel the call puts under the view's
// first pixel: the frame the call draws, the texel by the call's own signed scale (a mirrored call's is counted from
// the far edge). A texel's centre is that texel alone under point and under linear sampling, in the format the
// sprite is stored in, so the colour is the one an ordinary draw of it shows. A texel in a trimmed frame's clear
// margin is clear: nothing is drawn.

// The bound target. Only draws to the application image are placed; anything else passes through unplaced, once.
enum { COMPOSE_TARGET_APPLICATION = 0, COMPOSE_TARGET_SURFACE = 1 };
typedef struct {
    uint8_t kind;        // COMPOSE_TARGET_*
    uint8_t reserved[3];
    uint32_t generation; // the target's generation, for the trace (m0rec's surf gen)
} ComposeTarget;

// The ordered class state: what earlier draws of this frame and interval have changed for later ones. One per
// interval, the caller's. Reset (all zero) at admission and at an actual class rebuild.
typedef struct {
    uint32_t epoch;      // the frame of the last commit
    uint32_t sequence;   // the last committed draw's sequence in that frame
    uint32_t mapsUsed;   // sampling maps written to the application image since its last clear (bit per frame map)
    uint32_t mapKey;     // the frame's mapKey those bits belong to
    uint8_t dynamicUsed; // a draw-dependent offset has written since that clear
    uint8_t stale;       // contents from before a mapKey change are still there (no clear since), or a draw that no
                         // panel shows has been made (COMPOSE_WRITE_LOST)
    uint8_t mixed;       // bit per declared observer: one of its contributors wrote under another map than its own
    uint8_t wrote;       // bit per declared observer: one of its contributors has written since that clear
    uint8_t filled;      // a FILL that is not a clear has written since that clear (every map holds it)
    uint8_t cleared;     // a clear has been committed in this interval: the baseline is known
    uint8_t clearPanels; // bit per panel the last clear coloured (its pieces' panels: both on the split's route, the
                         // game's panel on ORIGINAL's). A read through a panel the clear did not colour has no known
                         // history there: a stylus's whole frame moves the game to the other panel (layout revision
                         // 16; it was reserved, 0)
    uint8_t fillLoose;   // 1: a FILL without COMPOSE_WRITE_HOLDS has written since that clear. A declared observer is
                         // read over fills only while it is 0 (layout revision 17 (e); it was reserved, 0)
    uint8_t cls[COMPOSE_MAX_RESOLVERS]; // per resolver: its guard bits (0 until a guard kind is declared)
    uint8_t contributorMissing; // bit per runtime observer: a contributor's ink rows are not known (its bounds, a
                         // draw-dependent offset, a refused write): the whole declared range may be missing
    uint8_t missingLive; // bit per runtime observer: since that clear a contributor's ink with known rows is missing
                         // from its map, and missingRows says where (the clear zeroes this one byte: a memset of the
                         // rows there changed Compose_commit's per-draw code, through what the call clobbers)
    uint8_t missingRows[COMPOSE_MAX_OBSERVERS][2]; // under missingLive's bit: PC rows [[0], [1]) holding every such
                         // ink row (the ink's ACTUAL rows, whole, merged into one span). A read is refused for them only
                         // when its own rows meet them
    uint16_t missingCols[COMPOSE_MAX_OBSERVERS][2]; // with missingRows: PC columns [[0], [1]) holding every such ink
                         // column (ACTUAL columns, whole; [0, 320) when a draw's columns are not known), merged the same
                         // way. Only a cover of the missing pixels asks them (Compose_missingRect)
} ComposeClassState;     // 332 bytes

// Bounded associated ink for runtime observer zero, the adapter's opaque-cover reader. For one class history only.
// The composer starts this list over on the first known contribution after a clear. A count past the cap is unusable.
enum { COMPOSE_READ_INK_MAX = 24 };
typedef struct ComposeReadInk {
    const ComposeClassState* owner;
    ComposeRect rect[COMPOSE_READ_INK_MAX];
    uint8_t count;
} ComposeReadInk;

// A draw's source requirement. OBSERVED: the draw is a contributor to a declared observation (`observers` says which).
// The backend must have written its piece, under the piece's own map and in command order, before the next read of
// the application image is answered: no deferral or reordering across a read. It never means a second copy.
enum { COMPOSE_SOURCE_NONE = 0, COMPOSE_SOURCE_OBSERVED = 1 };

enum {
    COMPOSE_RESOLVED_OK = 0,
    COMPOSE_RESOLVED_PASS = 1,    // not the application image: one PASS piece
    COMPOSE_RESOLVED_CULLED = 2,  // no pieces: actual bounds proved the placed draw is outside every clip it could reach
                                  // (or, the writes say which, every piece it had waits for its instance to land or was
                                  // refused: COMPOSE_WRITE_REFUSED)
    COMPOSE_RESOLVED_DEFAULT = 3, // no resolver matched the site: the scene's default placement was used
    COMPOSE_RESOLVED_INVALID_EXCURSION = 4, // a composed draw supplied an excursion operand above 1
};
// What a draw leaves in the application image's history besides its translated pieces.
enum {
    COMPOSE_WRITE_FILL = 1, // a FILL piece (every owned game pixel, under every map alike); a clear is not counted here
    COMPOSE_WRITE_LOST = 2, // the draw's placement has no piece this frame (its clips are empty): PC's image has the
                            // draw and no panel does, so nothing can be read back until the next clear
    COMPOSE_WRITE_GATED = 4, // the draw's placement has a GATED piece this frame (for the caller's information:
                             // nothing to do)
    COMPOSE_WRITE_HOLDS = 8, // with COMPOSE_WRITE_FILL: a cover row's fill (COMPOSE_KIND_COVER's `then`) whose ACTUAL
                             // bounds hold the whole view, with no slack. PC's call covered every pixel of the view,
                             // and the fill is the call's own colour, alpha and blend over every owned pixel, so a
                             // declared observer's map holds PC's pixels under it (layout revision 17 (e))
    COMPOSE_WRITE_CROSSES = 16, // the draw is no contributor of an observer whose plane moves with the lift
                             // (COMPOSE_FEATURE_MOVING_READ), and a piece of it lies on that observer's read rows of its
                             // panel at another offset: its placed box (the whole clip without ACTUAL bounds) meets
                             // them. That observer's history is mixed until the next clear (layout revision 17 (f)). It
                             // names the draw that faulted a later read
    COMPOSE_WRITE_REPEATS = 32, // the draw's placement has a REPEAT piece this frame (for the caller's information:
                                // nothing to do)
    COMPOSE_WRITE_MARGIN = 128, // a wholly-above draw rescued by its site's band placement
    COMPOSE_WRITE_REFUSED = 64, // invalid excursion operand, or a draw's REPEAT pieces were refused (
                                // a gate fails such a draw as REPEAT_UNTRUSTED_BOUNDS): its bounds were not ACTUAL, so
                                // the rows its copies show are not known. They are not in the answer; its other pieces
                                // are. PC's image has rows of the call that no panel does, so COMPOSE_WRITE_LOST is set
                                // with it (nothing can be read back until the next clear), and the draw is CULLED when
                                // no piece is left
};
typedef struct {
    const ComposePiece* pieces; // count of them, emission order: into the frame's table, or `own` below
    uint8_t count;
    uint8_t status;             // COMPOSE_RESOLVED_*
    uint16_t resolver;          // the resolver that answered (the pack's case index, m0rec's caseId); 0xFFFF: default
    uint8_t classBefore, classAfter; // that resolver's class bits before and after this draw
    uint8_t dynamic;            // 1: a draw-dependent offset
    uint8_t clears;             // 1: the call clears the application image (CALL_CLEAR): mapsUsed starts over
    uint8_t source;             // COMPOSE_SOURCE_*: the source requirement of this draw
    uint8_t observers;          // bit per declared observer this draw contributes to
    uint8_t writes;             // COMPOSE_WRITE_*
    uint8_t landed;             // 1: the instance has landed (as operands said, or this draw is whole on a LANDS
                                // piece): the caller sets the instance's bit. 0: leave the bit as it is
    uint32_t maps;              // the sampling maps this draw's pixels are under: its surviving pieces' maps. A draw
                                // culled whole names every map of its placement instead: it is outside each of their
                                // rectangles, and through any other map it must not be taken for absent.
    uint32_t sequence;          // as passed
    ComposePiece own[COMPOSE_MAX_PIECES]; // storage for pieces made for this draw; not written (so not meaningful)
                                          // unless `pieces` points here
    uint8_t observerMissing, observerCrossing, observerWritten, observerUnknown; // per-observer results for the runtime proof;
                                // observerUnknown also has the bit of each COMPOSE_OBSERVER_NO_DEFAULT observer for a
                                // draw of COMPOSE_NO_OBJECT on the composed route (its read refuses until the next clear,
                                // and the caller says it: the no-object guard)
    uint8_t missingRows[2];     // with an observerMissing bit that observerUnknown lacks: the PC rows [[0], [1]) of the
                                // draw's ink (its ACTUAL rows, whole), the only rows its pixels can be missing from.
                                // Written with the four above by the runtime proof alone; not meaningful otherwise
    uint16_t missingCols[2];    // with missingRows: the ink's PC columns [[0], [1]) (ACTUAL, whole), or [0, 320) when
                                // its columns are not known (a text told by its rows)
    uint8_t chainCut;           // a two_endpoint row's chain (resolveTwo, a `dynamic` answer): how many of its copies the
                                // COMPOSE_MAX_PIECES a draw has could not hold, so are not drawn (255: that many or more).
                                // The caller logs them: no silent cap. 0 in every other answer Compose_resolve and
                                // Compose_lingerDraw give (a lingering copy's `dynamic` one included)
} ComposeResolved;

// architecture: resolve_submission(site, instance_generation, live_operands, target_generation, class_state)
//   -> ordered pieces / source requirements / next_class_state.
// `instance` identifies the drawing instance (id and generation) for the trace; siblings of one object share class
// state. `sequence` is the draw's number in the frame (0, 1, 2, ...). Reads *state, never writes it. The source
// requirement of a read is Compose_readPlan's answer at the same point of the order.
void Compose_resolve(const ComposeFrame* frame, const ComposeSite* site, uint32_t instance, const ComposeOperands* operands,
                     const ComposeTarget* target, const ComposeClassState* state, uint32_t sequence, ComposeResolved* out);

// Refine the observer proof before commit when the caller can bound all emitted ink by [top, bottom) in PC rows.
// Placement still uses its own operand. The source proof assumes all PC columns, and crossing checks the clip.
void Compose_observeInkRows(const ComposeFrame* frame, ComposeResolved* resolved, float top, float bottom);

// Commits one resolved draw to the class state. The caller calls it exactly once per logical draw, in Draw order,
// after the draw is accepted for emission, and never for a batch split, a second eye or a repeated present. (One
// exception: a draw whose answer is marked may go uncommitted, "A row's answer for the frame" below.)
// For a known missing runtime contribution, this also appends to frame->readInk when it owns this class history.
void Compose_commit(ComposeClassState* state, const ComposeFrame* frame, const ComposeResolved* resolved);

// ===[ A row's answer for the frame ]===
// Some rows answer every draw they answer in a frame the same way, whatever its operands. A caller may keep what it
// worked out from one such answer (its own rule work) for the frame's later draws of the same object and key, and
// may skip those draws' commits. Compose_frame marks the rows. The composer keeps nothing itself: no answer changes,
// no pack byte changes, and no struct, size or offset changes (the mark is a bit of the frame's private `on`), so this
// has no layout revision.
//
// The mark. Compose_frame marks a row (COMPOSE_ON_UNIFORM in on[row]) when all of these hold:
//   - the frame is OK and on the split's route (COMPOSE_ROUTE_COMPOSED);
//   - the interval was admitted bounded (ComposeSourcePlan.readsBounded on a COMPOSE_SCENE_BOUNDED scene) and its
//     scene declares no observer. Then no read is answered from the class state: Compose_readPlan stops every read
//     before it looks at the state;
//   - the row is on this frame, its kind is FIXED or PIECES (its placement is place[0], whatever the operands), and
//     it extends nothing (`extend` 0: the plain cull);
//   - that placement is one of the frame's, with no `stay` (a draw's own full-view test picks the other placement),
//     no FILL piece, no GATED or LANDS piece (so no draw lands an instance on it), and no REPEAT piece (its draws
//     with other bounds than ACTUAL are refused it, COMPOSE_WRITE_REFUSED: a keeper's answer would not be).
//   The scene's default placement is marked the same way (in on[COMPOSE_MAX_RESOLVERS]: no row has that index) for a
//   draw no row answers, when the scene's default has no observer. No other row is ever marked: TWO_ENDPOINT, COVER,
//   INSTANCE_ROW and CALL_BOUNDS rows are tested against each draw's operands.
//
// Compose_answerUniform(frame, resolved): after Compose_resolve, whether the row that answered the draw (or the
//   default) is marked. It is about four instructions, inline. It is false for a clear, for a PASS draw, and for
//   every draw of an ORIGINAL or stopped frame.
// Compose_keepable(frame, site, resolved), cold: Compose_answerUniform holds, and no row of the object's chain before
//   the answering one is on this frame with the draw's key (Compose_siteKey). Such a row is tested against each
//   draw's operands: it fell through for this draw, and it could answer another draw of the same key. For the
//   default answer, no row of the chain may be on with the key. Call it only when the caller's cache misses.
// Compose_answerPlace(frame, resolved), cold: the placement p of a marked answer (Compose_answerUniform true), and
//   COMPOSE_ANSWER_NONE for any other. Its pieces before the cull are frame->pieces[pl.first .. pl.first + pl.count)
//   with pl = frame->placements[p], each with its map in frame->pieceMap, and its maps and writes are pl.maps and
//   pl.flags (a placement with no piece answers CULLED, writes LOST). These tables are fixed for the frame, so
//   (frame, p) names the answer's list until the next Compose_frame call; p means nothing in another frame. (Out of line: a row's placement is in the interval's tables, which this
//   header does not show. Call it on a miss, with Compose_keepable, and keep p in the cache's entry.)
//
// What a true Compose_keepable promises, for every later draw D of the same frame (no Compose_frame call between)
// with the same site object, the same Compose_siteKey and an APPLICATION target:
//   - Compose_resolve answers D with the same resolver (out->resolver) and the same classBefore and classAfter (the
//     two are equal: a FIXED or PIECES row keeps its class). D has observers 0, source NONE and dynamic 0;
//   - before the cull, D has the same placement: status OK (DEFAULT for the default), that placement's table pieces,
//     its maps and its writes (none of FILL, GATED, HOLDS or CROSSES). A placement with no piece this frame (a fixed
//     "none", or clips the frame leaves empty) can be kept too. Its answer is exactly: status CULLED, count 0, writes
//     COMPOSE_WRITE_LOST alone (not the placement's flags), maps the placement's, landed 0, and no cull runs. A
//     keeper that makes it must make that answer (compose_cull.h's recipe does); keeping is the caller's choice, and
//     a keeper may leave these draws to Compose_resolve (as in test_m0b_keep);
//   - Compose_answerUniform and Compose_keepable are true for D too.
//   (A clear is never D: its key holds CALL_CLEAR, and no clear is marked.)
// What it does not promise: the cull. Each draw's cull is its own. It runs when D's bounds are ACTUAL, with
//   !(bounds[0] > bounds[2]), and the placement has a piece: D's pieces are cut by D's own bounds, and out->pieces is
//   out->own, with fewer pieces or as many. When some piece is left, D's maps are the maps of the pieces left. When none
//   is, status is CULLED and the writes stay the placement's (LOST is a placement with no piece's alone); the maps stay
//   the placement's while the box meets PC's image ([0, 320) x [0, 240) in view pixels), and are 0 when it does not.
//   Without the cull, D's maps are the placement's. Only `landed` is the cull's and still promised: with no LANDS
//   piece, D's landed is D's operands->landed when the cull runs, and 0 when it does not (bounds not ACTUAL, or a
//   placement with no piece), so no marked draw lands an instance. The code is the contract, on the empty and the
//   wholly culled draw too: the cull every draw has. So a kept draw is still
//   answered draw by draw: by Compose_resolve, or by the caller itself as compose_cull.h says (the fields from the kept
//   answer and p, then Compose_cullBody: the composer's own cull, compiled into the caller; tools/compose/compose_host.c
//   holds the two answers equal on every kept draw, and each marked answer equal to one it works out on its own). A key
//   hit spares the caller's own work done from the answer's resolver, status and placement, and that work must not read
//   what the cull gives.
//
// Committing. Under the mark, nothing reads the class state in the interval except Compose_resolve's cls[resolver],
//   and a draw answered by a marked row leaves its cls[resolver] as it was. So the caller may skip Compose_commit
//   for any draw where Compose_answerUniform is true (the draw need not be one of the cache's). Every other draw is
//   committed as always, in order. A skipped draw's maps and LOST would only feed reads, and there are none; the
//   state is zeroed at the next admission.
//
// The cache lives for one frame. Empty it at every Compose_frame call, held frames included: the marks are made
//   again each frame from that frame's probes and phase. Never key it on the epoch: a port can give two frames the
//   same epoch. Key it on (site object, Compose_siteKey), or on the finer site fields (event, call, asset) as they are.
//   Draws whose sprites are past 0xFFFF share a key, and their answers are the same, because no row names them.
//
// The rows with lines (v3; no row is marked for it yet). An INSTANCE_ROW or CALL_BOUNDS row answers one of its places
//   by the side of its lines the draw is on. Compose_rowLine(frame, resolver) gives the row's two lines in this frame,
//   in room units: [0] is the `at` line, [1] the `past` line (for those two kinds only). A v3 mark would cover such a
//   row when every place it can answer is a marked placement as above. The cache key then adds the draw's side:
//   for INSTANCE_ROW, instY >= line[0]; for CALL_BOUNDS, whether the row knows the draw's bounds kind, then
//   bounds[1] >= line[0], then, with COMPOSE_RESOLVER_STRADDLE, bounds[3] > line[1] (the order chainPlace tests
//   them in, compose.c). Knowing the bounds kind is the row's own word (ComposePackResolver.known), so a v3 step adds
//   an accessor for it along with the mark.
#define COMPOSE_ON_UNIFORM 2u // in ComposeFrame.on: the row's answer is the frame's (bit 0: the row is on)

// The draw's key for its rows (ComposePackResolver.key and mask): event | call << 8 | sprite << 16. A sprite past
// 0xFFFF is no row's (~0).
static inline uint32_t Compose_siteKey(const ComposeSite* site) {
    uint32_t asset = (uint32_t) site->asset;
    if (asset >> 16) asset = ~0u;
    return (uint32_t) site->event | (uint32_t) site->call << 8 | asset << 16;
}

static inline bool Compose_answerUniform(const ComposeFrame* frame, const ComposeResolved* resolved) {
    return !resolved->clears && !(resolved->writes & COMPOSE_WRITE_MARGIN) && resolved->status != COMPOSE_RESOLVED_PASS &&
           (frame->on[resolved->resolver & 0xFFu] & COMPOSE_ON_UNIFORM) != 0; // (0xFFFF, the default: on[255])
}

bool Compose_keepable(const ComposeFrame* frame, const ComposeSite* site, const ComposeResolved* resolved);

#define COMPOSE_ANSWER_NONE 0xFFFFFFFFu
uint32_t Compose_answerPlace(const ComposeFrame* frame, const ComposeResolved* resolved);

// A plain CALL_BOUNDS answer whose every branch uses the whole stacked-column Top template.
// Identifies the declaration even when the current ink lies wholly in the hinge.
bool Compose_answerStackedStream(const ComposeFrame* frame, const ComposeResolved* resolved);

static inline const float* Compose_rowLine(const ComposeFrame* frame, uint32_t resolver) {
    return frame->line[resolver & 0xFFu];
}

// ===[ Who created an instance (layout revision 11) ]===
// A declaration can scope a resolver to the instances one object creates ("created_by": two attacks that throw the
// same bullet object, placed differently). The pack gives each such pair a site object: an index from the pack's
// objectCount up, the same in every scene. The caller's part, for a pack whose createCount is not 0:
//   - when the game creates an instance (instance_create and its kin, instance_copy, a room's own instances), ask
//     Compose_siteObject(declaration, the new instance's object index, the object index of the instance whose code
//     made the call: `self` at the call, COMPOSE_NO_OBJECT when no instance runs) and keep the answer with the
//     instance (16 bits). It is the object index itself for every pair no declaration names;
//   - ask again, with the creator it was given, when the instance changes object (instance_change);
//   - pass the kept index as ComposeSite.object with each of the instance's draws.
// Nothing else changes: a probe, a count and an observer name objects as the data does. A draw costs nothing more
// (the chain lookup is the same line). The builder checks a declared creator against the game's code: an event of
// that object, or a script it calls, creates the object outside any `with` block.
// Returns `object` when the pair has no site object (and when `declaration` is NULL).
uint32_t Compose_siteObject(const ComposeDeclaration* declaration, uint32_t object, uint32_t creator);

// ===[ Which call of an event drew (COMPOSE_FEATURE_DRAW_SITES; layout revision 13) ]===
// A declaration can scope a resolver to one call in an object's Draw event ("site": an event that draws the same
// sprite, or a rectangle, in two places the split places differently). The pack gives each such call a site object of
// its own, as it gives one to a created_by pair, and a row (object, code, at) that names the call.
// A draw's site, for a pack with such rows:
//   - It is the call, in the code of the event that is running, that leads to the draw:
//       code  the index of that event's entry in the data's CODE list
//       at    the offset, in bytes from the start of that entry's own bytecode, of the instruction after the call:
//             the interpreter's instruction position while the call runs (a call is 8 bytes)
//     When no script has been entered since the event's code began, that is the call that draws. Otherwise it is the
//     event's call that entered the first script (that script frame's saved entry and return position): a draw a
//     script makes, at any depth, is that one call's. (So a
//     function that is a script in one build and native code in another has one site in both.)
//   - An event that an event runs (event_inherited, event_perform, event_user and their kin) is an event of its own:
//     its draws are its own code's calls, never a call of the event that ran it.
//     A recursive run of the same event (event_perform of the Draw event from inside it) is that event's code
//     again: a draw the declared call leads to there is the declared call's.
//   - The object is the drawing instance's own (the instance that is `self` where the draw is made). An instance
//     that runs a parent's event has the parent's code entry and its own object: a row for a child names the child.
//   - A draw no event's code leads to has no site: the default draw of an instance without a Draw event, and every
//     draw the engine makes of itself (a background, a tile, a lingering copy). Its `code` is COMPOSE_CODE_NONE.
// The rows are a closed set (COMPOSE_FEATURE_SITE_SET). For an object with rows, the pack lists every call that can
// lead to a draw of an instance of it: in every event of the object and of its parents (a replaced event of a
// parent runs through event_inherited), each call of a draw function, and each call of a script that can draw as
// the instance. A call no scene scopes is a row whose site is the object: the object's own chain, as before, and
// known. The builder refuses a "site" on an object when a draw of it could come from anywhere else (a draw inside
// a `with` block that can hold it, anywhere in the game; an event run on another object's instance; code that is no
// object's event and draws; an instance that can be changed into it; an event bound to native code that draws).
// So for an object with rows a call that is no row, and a draw with no site, cannot happen in this data and this
// build: Compose_drawSite answers COMPOSE_SITE_UNKNOWN, and the caller's collector, the pack or the build is wrong.
// The caller's part:
//   - for EVERY draw of an instance, pass Compose_drawSite(declaration, the drawing instance's object index, code,
//     at) as ComposeSite.object, with COMPOSE_CODE_NONE (and at 0) for a draw without a site. It is the object
//     index itself for an object without rows, and for a row no scene scopes. (An object with a draw row has no
//     created_by pair, so the index kept with its instances is its own. A caller may skip the call for an object
//     that has no row: Compose_drawSiteRow lists them.)
//   - COMPOSE_SITE_UNKNOWN is a fault, never a placement. The caller sets ComposeProbes.fault to
//     COMPOSE_FAULT_SITE in the probes it gives this frame's Compose_endFrame and the next Compose_frame: no hold
//     engages or goes on, and the next frame is COMPOSE_FRAME_PROBE, as for a sampler that failed. It logs the
//     tuple (object, code, at). The draw itself is passed with the object's own index; a caller that can still
//     drop the frame's picture shows the frame before it again. (Passing COMPOSE_SITE_UNKNOWN on as an object is
//     outside the contract: it is no object, and Compose_resolve gives such a site the scene's default placement.)
//     What this finds: a call or an origin the rows do not have. What it cannot find: a wrong tuple that is
//     another row of the same object. A record of the draws with their sites, compared with PC's, finds that.
//   - an entry a build runs as native code (a body bound while the game runs, a wrapper of the build's own
//     table) keeps no instruction position, and so does one whose position is after no call. A draw made while
//     such an entry is the running event's has an entry and no call: the caller passes
//     Compose_drawSiteEntry(declaration, the drawing instance's object index, code) instead, the same key without
//     `at`. For an object with rows there are three answers:
//       - a row of the object in that entry is a scene's (site != object): COMPOSE_SITE_UNKNOWN. Which call drew
//         is not known and the placement differs by the call. The fault, as above; the caller logs the object and
//         the entry, and ends its interval at the frame's end (the entry stays as it is: every frame would be
//         the fault's).
//       - the object's rows in that entry are all its own (site == object): the object's index, and no fault.
//         Every call of the entry has that answer. The caller logs it. (What this gives up: under such an entry
//         a call that is no row is not found.)
//       - the object has rows and none in that entry: COMPOSE_SITE_UNKNOWN, the fault as above. In the builder's
//         reading no call of that entry draws the object.
//     An object without rows is its own index, as from Compose_drawSite.
//   - say so at admission: ComposeSourcePlan.drawSites = 1. It is an attestation, like readsBounded: every draw of
//     the interval passes its site by the rule above. A caller that knows by then that it cannot follow a scoped
//     row's code call by call (its build runs that entry as native code that keeps no instruction position)
//     leaves the word 0: Compose_drawSiteRow lists the rows for that check, once a pack. With 0 a scene that
//     places a draw site by a chain of its own is refused (SOURCE, detail 2): its picture would be the object's
//     other draws' everywhere. One that finds out while the game runs has Compose_drawSiteEntry's fault.
// A draw costs nothing more in Compose_resolve (the chain lookup is the same line). The builder's part
// (tools/layout/compose_code.py, call_sites and site_set): the declared call is in the Draw event's own entry and
// outside every `with` block; it names a draw function, or a script that draws and whose code runs nothing but
// scripts it names (no event, no create or destroy, no script by number, no `with` block); and no entry of the
// object's that draws is one the generator binds to native code, by any of its forms and for either console (what a
// build binds while the game runs is the caller's Compose_drawSiteEntry).
#define COMPOSE_SITE_UNKNOWN 0xFFFFFFFFu // Compose_drawSite: the object has draw rows and this is none of them
#define COMPOSE_CODE_NONE 0xFFFFFFFFu    // Compose_drawSite's `code` for a draw no event's code leads to
#define COMPOSE_FAULT_SITE 0x80000000u   // ComposeProbes.fault: a draw's site was COMPOSE_SITE_UNKNOWN
typedef struct {
    uint32_t code, at;
    uint16_t object, site; // site == object: a call no scene scopes
} ComposeDrawSite;
// The site object of a scoped row; `object` for a row no scene scopes, for an object without rows and when
// `declaration` is NULL; COMPOSE_SITE_UNKNOWN for an object with rows when (code, at) is none of them.
uint32_t Compose_drawSite(const ComposeDeclaration* declaration, uint32_t object, uint32_t code, uint32_t at);
// For a draw whose running entry `code` keeps no instruction position: `object` when the object's rows in that entry
// are all rows no scene scopes, for an object without rows and when `declaration` is NULL; COMPOSE_SITE_UNKNOWN when
// one of them is a scene's, and for an object with rows that has none in that entry.
uint32_t Compose_drawSiteEntry(const ComposeDeclaration* declaration, uint32_t object, uint32_t code);
// The pack's draw rows, from index 0: false past the last (and when `declaration` is NULL), `out` untouched.
bool Compose_drawSiteRow(const ComposeDeclaration* declaration, uint32_t index, ComposeDrawSite* out);

// ===[ Which call created an instance (COMPOSE_PACK_CREATE_AT; no revision of its own) ]===
// A declaration can scope a resolver to the instances one call creates ("created_at": a writer an object makes in one
// place of its code, where the same object makes other writers of the same object elsewhere, as for the
// free-standing captions). It is "Who created an instance" by the call: the pack gives each such call a site object
// (after the created_by pairs' ones, before the draw rows') and a row (object, code, at). The builder checks the call:
// an instance_create of the row's object itself (a constant), in an object's event's own code. The caller's part, for
// a pack with such rows:
// at the create, ask Compose_siteObjectAt with the creator as for Compose_siteObject and the running event's own call
// (z_composeevent.h, ComposeEvent_site: code entry and the address after the call; COMPOSE_CODE_NONE when there is no
// site, the address is no call's, or the entry is bound to native code that keeps no address), and keep the answer
// as Compose_siteObject's. A create from inside a script reads as the event's call that entered the script, which is
// no instance_create, so it is never such a row's. An instance_change asks again by its creator alone: a changed
// instance is no longer the call's object, and an object change is never a call's birth (the console adapter hears
// every change once a pack's row has tagged an instance; the host recorder drops the tag at any change). A pack
// without the bit is byte for byte as before, and a composer before it refuses a pack with one.
#define COMPOSE_CREATE_CAPTION 1u // ComposeCreateAt.flags: a free-standing caption's writer (compose_port_probes.h)
typedef struct {
    uint32_t code, at;
    uint16_t object, site;
    uint16_t flags;
    uint16_t reserved;
} ComposeCreateAt;
// The site object of the create-at row (object, code, at), or else Compose_siteObject(declaration, object, creator).
uint32_t Compose_siteObjectAt(const ComposeDeclaration* declaration, uint32_t object, uint32_t creator, uint32_t code,
                              uint32_t at);
// The pack's create-at rows, from index 0: false past the last (and when `declaration` is NULL), `out` untouched.
bool Compose_createAtRow(const ComposeDeclaration* declaration, uint32_t index, ComposeCreateAt* out);
// Whether some create-at row is of `object` (false when `declaration` is NULL): the creates a caller asks at.
bool Compose_createAtObject(const ComposeDeclaration* declaration, uint32_t object);

// ===[ Drawn extents (COMPOSE_FEATURE_DRAWN_EXTENTS; no revision of its own) ]===
// An object whose Draw event draws past its own sprite's box (more sprites at offsets from it): how far, in room
// units, from the declarations' "drawn_extents" on a resolver of the object. The composer places nothing by them. They
// are the port's: its finale rule (compose_port_probes.c, fin_front and fin_speech_rows) measures the front row
// by each actor's sprite box widened so, left and right, and lowered by `below` (ComposePortSettings.extents). The
// caller lists the rows once a pack (Compose_drawnExtentRow) and passes them to the probe module; the recorder takes
// the same rows from the pack it records for. A pack without the bit has no rows, and is byte for byte as before; a
// composer from before the bit refuses a pack with one (COMPOSE_REFUSE_PACK_FEATURE).
typedef struct {
    uint32_t object;
    uint16_t left, right, below; // room units past the sprite's box: its left edge, its right edge, its bottom edge
    uint16_t reserved;           // 0
} ComposeDrawnExtent; // 12 bytes
// The pack's extent rows, ascending by object, from index 0: false past the last (and when `declaration` or `out` is
// NULL), `out` untouched.
bool Compose_drawnExtentRow(const ComposeDeclaration* declaration, uint32_t index, ComposeDrawnExtent* out);
// The row of `object`: false when it has none.
bool Compose_drawnExtent(const ComposeDeclaration* declaration, uint32_t object, ComposeDrawnExtent* out);

// ===[ A destroyed hazard's lingering copy (layout revision 11) ]===
// PC destroys a bullet once it has left the room. On a top panel that shows rows above PC row 0 that is a bullet
// vanishing in the middle of the screen. A resolver that says "linger": "to_panel_edge" lets it go on: when the game
// destroys such an instance in its own Outside Room event, the caller hands the composer what the instance was
// (ComposeLingerSnap), and from then on draws the copy the composer keeps, where the instance would have drawn, until
// the composer says it is over. It is presentation only: no game code runs for a copy, nothing reads one, and it
// collides with nothing.
// What a copy shows: its pieces are those the same draw of a live instance would get this frame (the same resolver
// chain, at the copy's place), each cut to the rows above PC row 0 at the piece's own offset. So inside PC's 240 rows
// the picture is PC's (the bullet is gone there, as it is in the game), on either panel, and a copy never reaches a
// pixel the game's own image has. A piece of a copy is the draw's own (COMPOSE_PIECE_DYNAMIC, placement
// COMPOSE_PLACEMENT_DYNAMIC): its clipRect is not the table piece's, as a TWO_ENDPOINT piece's is not.
// A row that says "linger": "past_row_240" (COMPOSE_EXTEND_LINGER_BELOW; for So Sorry's papers, which the
// game destroys as they leave PC row 240 while the lifted box shows rows past it) is the one exception: its copy is
// drawn whole, uncut, through the bottom panel's pieces of that answer while its picture reaches past PC row 240
// (the frame of the take shows it exactly where the last live draw would have been: no gap, no cut, no second
// picture), never on the top panel, and it is over once no row of it is on that panel (or at its first draw if its
// picture does not reach past PC row 240; it never waits).
// How a copy moves (the DECLARED approximation; the game has no such frames to compare with): from the instance's
// last three positions, with constant acceleration. step = p - previous; grow = step - (previous - the one before
// that), or 0 for an instance that lived one Step; each Step after: step += grow, p += step. A bullet under the
// game's built-in speed, friction and gravity on a straight path moves exactly so. image_index goes on by
// image_speed (the caller wraps it as the game does), image_angle by its last Step's change; the sprite, scale,
// colour and alpha stay as they were. A turning path (a `direction` that changes) is continued as a parabola: say
// so in the declaration, or do not let it linger. A row with the stock law of its objects
// (COMPOSE_EXTEND_LINGER_LAW, "linger_law", which the builder reads from the objects' own code) moves its copies as the
// game moves the instance, in the game's order: each Step its Step event turns `direction` by the law's turn and adds
// the law's growth to both scales, then the built-in motion adds the law's speed to the (positive) speed and moves
// the copy by speed along direction. The copy holds the last Step's movement, rotated and lengthened so, and its
// speed in growX (growY 0); image_index and image_angle go on as above.
// When a copy is over: when it has shown and has no piece left (it left the panel's edge, or the columns PC shows);
// when another resolver answers for it than the one that answered its first draw, a row that lingers too, or none
// does; when the route is not COMPOSED or the frame is refused; and, before it has shown at all (it waits under PC
// row 0 or in the hinge), when it does not rise, is outside PC's columns, is a waiting copy of an instance that never
// landed, or has waited COMPOSE_LINGER_WAIT Steps. The row's `when` and phases say which draws it takes, the copy's
// first draw among them (a copy whose first draw its row is off for is no copy), not how long a copy goes on: on the
// copy's later frames its row is on for it, so a copy taken in an attack's phases goes on to the panel's edge after
// them (the landed-shot ghost); an earlier row of the chain that answers still ends it.
// A hazard's copy ("The top copy of a hazard") keeps the bit its instance had, and the rule is the copy's own: its
// waiting piece is there with the bit alone, and the copy lands, for its later Steps, when it is whole on a landing
// piece of which the COPY shows a row (rows above PC row 0). A landing piece whose rows are all PC's is no piece of
// the copy and lands nothing, though a live draw with the same bounds would land on it.
// The caller's part (all of it cold; a draw of a live instance costs nothing more):
//   - per instance of an object for which Compose_lingers is true, the position and the image_angle of the Step
//     before the last: beside xprevious and yprevious, written where the runner copies x to xprevious (12 bytes an
//     instance, the runner's: Instance.xprevious2, yprevious2, anglePrevious, and prevSaves, the count of such saves
//     the instance has had, at most 2, which is the snapshot's `deltas`);
//   - the snapshot is the instance as its default draw would draw it in the frame of the take, every member read
//     from the instance then and none made up: a copy that took a scale of 1, white, an alpha of 1 or a depth of 0
//     for a bullet that had another would change its look, or its place among the draws, in the frame it starts
//     to linger. The composer keeps them as given and hands them back in the copy;
//   - the snapshot's `depth` is the depth of the slot the instance was last drawn in: its slot in the last Draw
//     pass before the take, the picture the player last saw of it. (The take is in the Step phase, so the instance
//     has no slot in the take frame's own pass.) That pass says it, not the instance's `depth` at the take: a
//     depth a Step event or the Outside Room event itself wrote since that pass is not the copy's. What slot a
//     pass gave an instance is the engine's draw order's to say (PC, GameMaker 1.x: the slots are those of the
//     pass's start, and a depth change moves an instance in the next frame). An instance no pass has drawn has
//     only its `depth` at the take. The composer derives no depth: it keeps this one;
//   - Compose_lingerClear at every admission, room change and restart of the game;
//   - Compose_lingerTake when instance_destroy runs on the instance ITSELF inside its own Outside Room event (event
//     Other, number 0), and never else: a bullet a hit, a lifetime, a turn's end or another object destroys is gone
//     as on PC. The builder has checked that each such object has that event and no Draw event of its own (the copy
//     is the default draw: one sprite call), so nothing else is asked at the destroy. An instance whose `visible`
//     is 0, or that has no sprite, is not taken: its default draw shows nothing. One more take, the pack's word: an
//     object whose lingering row is "at_step" (COMPOSE_EXTEND_LINGER_STEP, Compose_lingersAtStep; for landed
//     shots) is also taken at its own Step destroy above row 0, with the snapshot the port makes
//     after that Step's movement (ctr_m0b_rule.h m0bRuleLingerAtStep: a Step event runs before the Step moves it).
//     And an object whose lingering row has the stock law (Compose_lingerLaw) is also taken when it destroys itself
//     in its own Alarm 0 event above row 0 (y < 0; its lifetime: no lifetime ends a riser
//     mid-Top): the alarms run after the Step's start saved x to xprevious and before
//     the Step event and the motion, so the instance is where the Step before left it and xprevious is x. The
//     snapshot (ctr_m0b_rule.h m0bRuleLingerAtAlarm) is that place with the Step before's movement (xPrev the save
//     before, xprevious2) and `deltas` COMPOSE_LINGER_ALARM, handed to Compose_lingerTakeAny (Compose_lingerTake
//     takes no such snapshot); the composer moves the copy by the law through the Step the alarm cut short, so its
//     first frame shows it where the live instance would be, and from there it is a copy as any other (it waits
//     behind the hinge while it rises). An expiry in the room (y >= 0, which PC shows vanish) or in another alarm is
//     no take;
//   - Compose_lingerStep after every Compose_frame of the interval;
//   - in the frame's Draw, for each slot under pool->count, at the copy's depth, which is the snapshot's and does
//     not change while the copy lives (among equal depths: before the live instances, in slot order): the sprite's
//     ACTUAL bounds at the copy's place, Compose_lingerDraw, and when it is
//     true the draw of copy.sprite's frame at (x, y) with its scale, angle, colour and alpha through the answer's
//     pieces, and Compose_commit, as for any draw. When it is false nothing is drawn or committed. This is every
//     frame of the interval, a whole frame (touch_whole) included: there it answers false and draws nothing, but it
//     is the call that advances the copy's life as the composed frame would (H4), so a caller that skips it on a
//     frame whose route is not COMPOSED keeps an expired copy alive.
// The pool is the caller's, COMPOSE_LINGER_MAX copies (sizeof(ComposeLingerPool) bytes; all zero is empty). A take
// that finds it full is refused (the bullet vanishes as on PC) and counted in pool->refused. No game value is kept.
#define COMPOSE_LINGER_MAX 128
#define COMPOSE_LINGER_WAIT 240
enum { COMPOSE_LINGER_LIVE = 1, COMPOSE_LINGER_FRESH = 2, COMPOSE_LINGER_SHOWN = 4 };
// Define COMPOSE_LINGER_EXCURSION=1 for both the composer and its callers to opt in.
#ifdef COMPOSE_LINGER_EXCURSION
enum { COMPOSE_LINGER_TRACKED = 8 };
#define COMPOSE_LINGER_NO_EXCURSION (-4) // no live record supplied
enum {
    COMPOSE_LINGER_EXCURSION_UNSAMPLED = -5,
    COMPOSE_LINGER_EXCURSION_GENERATION = -6,
    COMPOSE_LINGER_EXCURSION_STEP = -7,    // sample is later than the take
    COMPOSE_LINGER_EXCURSION_KIND = -8,    // source other than Sprite or Instance
};
#endif
// What a take can answer besides a slot.
enum {
    COMPOSE_LINGER_NOT = -1,   // no resolver of the object's chain lingers in this interval (or the route is ORIGINAL)
    COMPOSE_LINGER_STILL = -2, // it did not move in its last Step, or a value is no number
    COMPOSE_LINGER_FULL = -3,  // the pool is full
};
typedef struct {
    float x, y;            // room units, after the last Step's movement
    float xPrev, yPrev;    // at that Step's start (xprevious, yprevious)
    float xPrev2, yPrev2;  // at the start of the Step before it
    float image, imageStep; // image_index, image_speed
    float angle, anglePrev; // image_angle now and at the last Step's start
    float xscale, yscale, alpha;
    uint32_t blend;        // image_blend
    int32_t sprite;        // sprite_index
    int32_t depth;         // of the slot the instance was last drawn in ("The caller's part")
    uint32_t instance;     // the instance's id, for the trace
    uint16_t object;       // its site object, as its draws passed it
    uint8_t landed;        // its landed bit ("The top copy of a hazard")
    uint8_t deltas;        // how many of the two steps before are real: 2, or 1 for an instance in its first Step
                           // after the one that created it (xPrev2, yPrev2 are not read), or 0 for one destroyed in
                           // the Step that created it (no step before is real: it is not taken)
} ComposeLingerSnap;       // 72 bytes
typedef struct {
    float x, y;            // room units: where the copy is in this frame
    float stepX, stepY;    // its last Step's movement
    float growX, growY;    // what each Step adds to that
    float image, imageStep;
    float angle;
    union {
        float angleStep;
        int32_t retireOrder; // the native drawable order of a draw-retired copy, which never turns
    };
    float xscale, yscale, alpha;
    uint32_t blend;
    int32_t sprite;
    int32_t depth;
    uint32_t instance;
    uint16_t object;
    uint8_t landed;
    uint8_t state;         // COMPOSE_LINGER_*: 0 is a free slot
    uint8_t age;           // Steps since the take (saturating)
    uint8_t law;           // 0 until its first move; then 1 + the index of its row's law in the interval's numbers
                           // (COMPOSE_EXTEND_LINGER_LAW), or 0xFF: its row has none
    uint16_t resolver;     // the row that answered its first draw (0xFFFF before it): the copy is that row's
#ifdef COMPOSE_LINGER_EXCURSION
    ComposeExcursion excursion;
    uint32_t takenStep;   // the executed Step of destruction, independent of the inherited sample's Step
#endif
} ComposeLingerCopy;       // 76 bytes, or 108 with COMPOSE_LINGER_EXCURSION
typedef struct {
    uint16_t count;        // slots in use: copy[0 .. count), in take order (an ended copy's slot is freed at the
                           // next Compose_lingerStep, and the later ones move down)
    uint16_t most;         // the largest `count` since the last clear
    uint32_t taken, refused; // takes accepted, and takes refused over a full pool, since the last clear
    uint32_t reserved;
    ComposeLingerCopy copy[COMPOSE_LINGER_MAX];
} ComposeLingerPool;       // 9,744 bytes, or 13,840 with COMPOSE_LINGER_EXCURSION
// Whether an instance that draws as `siteObject` can keep a copy in this interval.
bool Compose_lingers(const ComposeInterval* interval, uint32_t siteObject);
// Whether such an instance's copy is also taken at its own Step destroy (a lingering row with
// COMPOSE_EXTEND_LINGER_STEP, "at_step").
bool Compose_lingersAtStep(const ComposeInterval* interval, uint32_t siteObject);
// Whether such an instance's lingering row moves its copies by the stock law of its objects (COMPOSE_EXTEND_LINGER_LAW):
// its copy is also taken at its own Alarm destroy ("The caller's part").
bool Compose_lingerLaw(const ComposeInterval* interval, uint32_t siteObject);
// A snapshot's `deltas` for a take at the instance's own Alarm destroy ("The caller's part").
#define COMPOSE_LINGER_ALARM 3u
// Whether an instance that draws as `siteObject` may hurt the SOUL in this interval (layout revision 17 (c), for
// m0b's hold: a press Step that created one is no turn to hold). False only where the pack says the object is known
// not to: the scene's code can make it live, and the builder finds it can hurt the SOUL by no reading (not of the
// bullet rule's class: the ledger, its own collision tests, a bullet parent's family, the scene's hazards.add; not
// declared "hazard"; not one whose tests it cannot read). True, fail-closed, for everything else: an interval that
// is not COMPOSED, a pack without the answers (COMPOSE_FEATURE_HAZARD_ANSWERS), an index past the pack's objects and
// site objects, an object the scene's code cannot reach. A site object the scene scopes answers for itself, any
// other as its object. A declared "actor" that the builder finds can hurt the SOUL answers true.
bool Compose_isHazard(const ComposeInterval* interval, uint32_t siteObject);
void Compose_lingerClear(ComposeLingerPool* pool);
// The copy's slot, or a COMPOSE_LINGER_* reason (negative): nothing was kept.
int32_t Compose_lingerTake(ComposeLingerPool* pool, const ComposeInterval* interval, const ComposeLingerSnap* snap);
// ---[ A draw-retired copy (runtime only: no pack word, no feature bit) ]---
// A blaster backing off moves continuously onto and across the top screen. The game destroys
// such a skull in its own Draw event, after that event drew it, while its recoil can still carry it through the rows
// above PC row 0 that only Top shows. The caller (the adapter: ctr_m0b.inc m0bRetireFrame) hands the composer that
// instance's snapshot (where it was destroyed, the look that Draw drew it with, the frame it left for the next) at the
// first executed Step after the frame whose Split replay drew it on Top, before that frame's Compose_lingerStep, and
// the copy:
//   - is appended without compaction (a full pool is COMPOSE_LINGER_FULL and moves no slot); not on a held frame;
//   - is pinned to the row that answers its first draw: a later frame answered by any other row ends it. The row needs
//     no "linger" word; no other row and no other copy changes. Each draw shows only its gated pieces on the stacked
//     Top column (dy 240 + hinge - lift): the rows above PC row 0 that only Top shows;
//   - has no motion of its own: at each Step that runs (its take's included), it moves by the step its caller gave it
//     for that Step (Compose_lingerRetiredStep: the native motion the instance would have had), and ages;
//   - has shown (COMPOSE_LINGER_SHOWN from its take): it never waits, and ends at the first frame with no piece.
// Its image_index is the caller's to draw (the composer keeps it as for any copy; the adapter applies the object's own
// frame toggle by `age`, the Steps since the take).
enum { COMPOSE_LINGER_RETIRED = 0x80 };
int32_t Compose_lingerTakeRetired(ComposeLingerPool* pool, const ComposeFrame* frame, const ComposeLingerSnap* snap);
// The movement of a live draw-retired copy at the next Step that runs (before that frame's Compose_lingerStep).
void Compose_lingerRetiredStep(ComposeLingerPool* pool, uint32_t slot, float stepX, float stepY);
// Every draw-retired copy is over (the caller's: the attack turn they belong to has ended); no other copy changes.
// Their slots are free from the next Compose_lingerStep.
void Compose_lingerEndRetired(ComposeLingerPool* pool);
// The take for any snapshot of "The caller's part": an Alarm one (`deltas` COMPOSE_LINGER_ALARM) is a copy only of an
// object with the law (else COMPOSE_LINGER_NOT), moved through the Step its alarm cut short; any other is
// Compose_lingerTake.
int32_t Compose_lingerTakeAny(ComposeLingerPool* pool, const ComposeInterval* interval, const ComposeLingerSnap* snap);
// Moves every copy one Step on, except on a held frame and except a copy taken in the Step this frame shows.
void Compose_lingerStep(ComposeLingerPool* pool, const ComposeFrame* frame);
// The copy's draw this frame. `bounds`: its sprite's ACTUAL bounds at the copy's place. True: *out is its answer, to
// emit and commit. False: nothing of it this frame (it waits, or it is over and its slot is free from the next Step).
bool Compose_lingerDraw(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame, const float bounds[4],
                        const ComposeClassState* state, uint32_t sequence, ComposeResolved* out);
#ifdef COMPOSE_LINGER_EXCURSION
// For a tracked object, inherit its sampled live record at destruction. An older sample is allowed. Missing,
// unsampled, wrong-generation, future-Step and unsupported motion inputs have distinct COMPOSE_LINGER_* reasons.
// An untracked object uses the ordinary take. The ordinary take supplies no record.
int32_t Compose_lingerTakeExcursion(ComposeLingerPool* pool, const ComposeInterval* interval, const ComposeLingerSnap* snap,
                                   const ComposeExcursion* record, uint32_t lifetime, uint32_t executedStep);
// Query the current live slot after any take or Step that can compact the pool.
bool Compose_lingerTracksExcursion(const ComposeLingerPool* pool, uint32_t slot);
// Draw a tracked copy. Supply the executed Step of this draw, or the Step reused by a held or secondary pass.
// Only the first primary draw for that Step samples and advances the copy's draw state. A held frame always reuses.
// The status output is required. SAMPLED and STEP_GAP both have readable samples. Other motion statuses fail the draw.
bool Compose_lingerDrawExcursion(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame, const float bounds[4],
                                 const ComposeClassState* state, uint32_t sequence, uint32_t executedStep,
                                 bool primarySample, uint32_t* status, ComposeResolved* out);
// Call after committing any emitted primary draw and before any repeated or secondary draw of the copy.
// Returns SAMPLED for Bottom ink, or LINGER_NO_OVERLAP if none reached Bottom, including a culled primary that
// leaves the copy live. Either consumes the draw. A held frame, missing primary draw or wrong Step cannot establish overlap.
uint32_t Compose_lingerObserveBottom(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame, uint32_t executedStep);
// Retire tracked copies at the same attack-turn boundary as the live records. Ordinary copies keep their lifetime.
void Compose_lingerEndTurn(ComposeLingerPool* pool);
#endif

// ===[ Reads and touch ]===

enum {
    COMPOSE_READ_SINGLE = 0,   // every write since the last clear is under one sampling map and that map holds the
                               // whole asked rectangle: read through it
    COMPOSE_READ_EMPTY = 1,    // a clear has been committed and nothing has been written since: the clear's own
                               // contents (no panel need be read; panel, dx, dy and the rectangles are 0)
    COMPOSE_READ_MIXED = 2,    // no panel holds the asked rectangle as PC has it: more than one map, a draw-dependent
                               // offset, contents from before a map moved, a draw no panel shows, no clear yet in
                               // this interval, a rectangle (or part of one) the map does not show or a declared
                               // observer's rows do not include, a port rectangle inside it, a FILL since the clear
                               // (it coloured every owned pixel, where PC's call coloured what it covered), a reader
                               // that is no declared observer in an interval whose reads are bounded, or an observer
                               // index the frame does not have. A fault, not a route:
                               // admission refuses the scenes that can get here inside what the caller attested.
                               // What every caller does with it, the console included (it is the same on each, so a
                               // fault is the same picture and the same game state everywhere):
                               //   1. reports it: the frame, the reader, the asked rectangle. A record, a test, a
                               //      tour and a gate each fail on one; a console logs it, once an interval at least.
                               //   2. answers the read with COMPOSE_READ_FAULT_VALUE for every asked pixel and reads
                               //      no panel.
                               // It never replays a draw, reads a hidden copy (architecture §3a rule 2), takes a
                               // part of the rectangle for the whole or answers from whatever a panel happens to
                               // hold: a guess that is right on one frame is the bug that is not found.
    COMPOSE_READ_IDENTITY = 3, // route ORIGINAL, and every write since the last clear was made on it: the game's panel
                               // holds the PC image as it is
    COMPOSE_READ_STITCHED = 4, // a declared read with two proved maps, in PC row order
};
// Why a read was not answered (ComposeReadPlan.why, layout revision 17 (f); it was reserved, 0): every fault names
// its reason. 0 with every answer (SINGLE, EMPTY, IDENTITY).
enum {
    COMPOSE_WHY_NONE = 0,
    COMPOSE_WHY_READER = 1,   // no frame, a reader that matches nothing, or an undeclared one where reads are bounded
    COMPOSE_WHY_RECT = 2,     // the rectangle is no rectangle of the PC image, or outside the observer's declared rows
    COMPOSE_WHY_BASELINE = 3, // no clear yet in the interval, or the clear did not colour the panel read
    COMPOSE_WHY_MOVED = 4,    // the history was written under maps this frame's table does not have (a lift moved)
    COMPOSE_WHY_HISTORY = 5,  // a declared observer's history is mixed: a contributor under another map, or (a plane
                              // that moves) a draw with COMPOSE_WRITE_CROSSES, which the trace names
    COMPOSE_WHY_DYNAMIC = 6,  // a draw-dependent offset, or a draw no panel shows, or (ORIGINAL) a split write since
                              // the clear
    COMPOSE_WHY_FILL = 7,     // a FILL since the clear that is not a cover's holding the whole view
    COMPOSE_WHY_CONTRIBUTOR = 9, // a runtime observer's contributor ink is missing from its map on the rows read (or
                                 // its rows are not known: then on any rows)
    COMPOSE_WHY_MAP = 8,      // no map answers: the observer's is gated this frame, writes are under several maps,
                              // or the map does not show the whole rectangle
};
typedef struct {
    uint8_t panel;
    float dx, dy;
    ComposeRect panelRect, pcRect;
} ComposeReadSpan;
typedef struct {
    uint8_t status;    // COMPOSE_READ_*
    uint8_t panel;     // SINGLE and IDENTITY: where the history is
    uint8_t declared;  // 1: `observer` is one the scene declares
    uint8_t why;       // COMPOSE_WHY_*: why a MIXED read was not answered
    float dx, dy;      // SINGLE and IDENTITY: panel = pc + (dx, dy)
    ComposeRect panelRect; // SINGLE and IDENTITY: the asked PC rectangle on that panel, all of it
    ComposeRect pcRect;    // SINGLE and IDENTITY: the asked rectangle
    // STITCHED: the fields above describe the first span. The second span begins at its exclusive PC bottom.
    ComposeReadSpan second;
} ComposeReadPlan;
_Static_assert(sizeof(ComposeReadPlan) == 56, "ComposeReadPlan layout revision 17");
#define COMPOSE_OBSERVER_UNDECLARED 0xFFFFu
// Finds the unique observer for this reader object and PC rectangle in the current frame.
// A paired declaration is matched as one envelope and returns its first slot. An invalid rectangle, no matching
// declaration, or multiple matches returns COMPOSE_OBSERVER_UNDECLARED.
uint32_t Compose_findObserver(const ComposeFrame* frame, uint32_t reader, const ComposeRect* pc);

// The panels the scene's Step-time observers (COMPOSE_OBSERVER_STEP: the reader's capture runs outside the room draw,
// so on PC it finds the image the last Draw left) read through in this frame: bit 1 << panel for each such observer
// whose read has one sampling map now. 0: none, or a frame that is not composed. The port keeps the last image of
// those panels for the next Step (platform/3ds/diag/ctr_m0b.inc, m0bStepKeep).
uint32_t Compose_stepPanels(const ComposeFrame* frame);
// Whether `observer` is one of the frame's Step-time observers (COMPOSE_OBSERVER_STEP).
bool Compose_observerAtStep(const ComposeFrame* frame, uint32_t observer);

// The sole runtime observer's reader, or COMPOSE_NO_OBJECT if the frame has no such observer/map.
uint32_t Compose_runtimeReader(const ComposeFrame* frame);

// Whether a runtime observer's read of `pc` (PC pixels, inside its declared rows) meets contributor ink its map did
// not get since the clear: ink of unknown rows (contributorMissing) meets every read, known ink only a read whose own
// rows meet ComposeClassState.missingRows (under missingLive). An index past COMPOSE_MAX_OBSERVERS meets every read.
bool Compose_contributorMissing(const ComposeClassState* state, uint32_t observer, const ComposeRect* pc);
// The PC pixels of a read of `pc` that can hold such missing ink: `pc` cut to the merged rows and columns of the
// observer's known missing ink (empty when they do not meet). False, *out untouched, when ink of unknown rows makes
// every pixel a candidate (contributorMissing), or no known ink is missing.
bool Compose_missingRect(const ComposeClassState* state, uint32_t observer, const ComposeRect* pc, ComposeRect* out);

// A MIXED read's answer, per pixel: colour 0, alpha 0 (what a surface holds before anything is drawn on it). It is a
// fault's fixed answer, not PC's pixel; EMPTY is the clear's own value, which the caller knows from the clear.
#define COMPOSE_READ_FAULT_VALUE 0x00000000u
// The plan for a read of the application image at this point of the order (after the last committed draw).
// `observer`: the scene's observer index, or COMPOSE_OBSERVER_UNDECLARED. `pc`: the rectangle asked for, PC pixels.
// Before the interval's first committed clear every read is MIXED: what the panels hold is not known.
// A reader that matches nothing is settled first, before any history: an `observer` that is neither
// COMPOSE_OBSERVER_UNDECLARED nor an index of the frame's observers is MIXED always, and UNDECLARED is MIXED on
// either route in an interval whose reads are bounded (it was admitted on the word that no such reader comes, and
// nothing was proved about the pixels nobody was to read).
// A declared observer, asked inside its declared rows: EMPTY while no contributor of its has written since the clear
// (the reader gets the clear's value); then SINGLE through its own map while only its contributors' own-map writes
// are in its history. The declaration says which draws contribute and the pack builder has proved that no other draw
// of the scene can land on those rows of that panel under another offset, and that no draw of the scene can get a
// FILL but a cover row's (a scene where one can is refused at admission, COMPOSE_REFUSE_OBSERVER); the composer checks
// the maps the contributors got, not which pixels they touched. A map that moved elsewhere in the frame's table does
// not touch that history.
// A declared observer whose plane moves with the lift (COMPOSE_FEATURE_MOVING_READ) has no such proof: its read is
// through this frame's map, and it is checked as the frame is drawn, not proved. A contributor's map on the other
// panel is irrelevant when its whole PC source is outside the observer's declared rows. Besides its contributors' maps, a
// draw that is no contributor of it and lies on its read rows of its panel at another offset (COMPOSE_WRITE_CROSSES)
// mixes its history, and so does a lift that moved with no clear since: MIXED until the next clear. So an admitted
// scene can fault there at run time; its records are its proof. Over a fill since the clear it is answered only while every such fill was a cover's that
// held the whole view (COMPOSE_WRITE_HOLDS; COMPOSE_FEATURE_COVER_READ): then SINGLE through its own map, a
// contributor's write or none (the clear's value under the fill is not EMPTY's). Any other fill: MIXED.
// An observer whose contributors are checked per draw (COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS) is judged against the
// rows it actually reads, not its declared range: a contributor's ink its map did not
// get refuses a read (MIXED, CONTRIBUTOR) only when the read's rows meet that ink's rows since the clear
// (Compose_contributorMissing). Ink whose rows are not known refuses every read, and a read outside the declared rows
// is refused as before (RECT). A draw after the read is not in it: the read is answered at its point of the order.
// The composer does not judge covers: a caller that proves a later opaque draw covers every pixel Compose_missingRect
// names, on the read's own map, may ask again with that observer's missing bits cleared.
// Undeclared, in an interval whose reads are not bounded (every draw under the one whole map): EMPTY while nothing at
// all has been written since the clear; SINGLE only when every write since the clear is under one map of this
// frame's table and that map shows the whole asked rectangle.
// On route ORIGINAL (the layout, the scene, or the scene's end probe): IDENTITY while every write since the last
// clear was made on that route; a history written under the split's maps is MIXED until the next clear.
// No other read is answered over a FILL since the clear.
// It never answers SINGLE or IDENTITY for a history it saw mixed, and never EMPTY for one it has not seen cleared.
void Compose_readPlan(const ComposeFrame* frame, const ComposeClassState* state, uint32_t observer, const ComposeRect* pc,
                      ComposeReadPlan* out);
// Copy coordinates for a declared observer's current maps, independent of write history. Returns SINGLE or
// STITCHED for the copy geometry without attesting the pixels. On failure *out is untouched.
bool Compose_readMapped(const ComposeFrame* frame, uint32_t observer, const ComposeRect* pc, ComposeReadPlan* out);

// A bottom-panel sample through the map of the frame that is on the screen (not the newest composed one). False:
// the sample is in no region. The caller keeps the map it published with the shown image and passes that one.
bool Compose_touchToPc(const ComposeTouchMap* shown, int32_t panelX, int32_t panelY, float* pcX, float* pcY);

// ===[ The frame's camera place ]===
// The numbers a two-camera display needs to follow the split's place, read back from a composed frame. The composer
// itself never calls this. It changes nothing: no member of the frame, of the pack, of any answer. It answers from
// the frame's own interval and from the probes the frame kept (probe, probeHave, viewY, cy), with the code that built
// the frame's pieces, so a camera cannot disagree with what the composer places:
//   - the band's place on the top panel: PC row y at top panel row y + bandDy, panel rows [bandY0, bandY1). It is
//     the builder's band plane (compose_pack.py _planes): dy top_row and rows [top_row, top_row + band); under a
//     close seam it follows the lift, dy 240 - b and rows [240 - b, 240), b the frame's line (the seam probe's row,
//     held in [min, max]);
//   - the arena's place on the bottom panel: PC row y at bottom panel row y + arenaDy (-lift, the ride included),
//     panel rows [arenaY0, arenaY1) = [0, 240 - lift) held in [0, 240): the arena ends at PC row 240
//     in both spaces;
//   - the stacked column's offset (a frame that rides to the one-panel place on the top panel): PC row y at top panel
//     row y + columnDy, columnDy = 240 + hinge - lift (compose.h, "The one-panel place");
//   - the frame's line (the row "line" means: the live row of a close seam or a live line, else the scene's) and
//     seam (the HUD's first row), PC rows;
//   - whole: the scene's default is the game's own place (placement 0, the identity `pc`: a battle's entry composed
//     in the room it starts in), so the frame's whole PC image is on gamePanel at the identity and no row is split;
//     gamePanel is the frame's (the interval's, or the bottom panel in a stylus's whole frame).
// False, with *out zeroed, for a frame that has no split place: no interval, a status other than OK, the ORIGINAL
// route, or a scene that is not split.
enum { COMPOSE_CAMERA_LAYER = 0, COMPOSE_CAMERA_TALL = 1 };
typedef struct {
    uint8_t space;      // COMPOSE_CAMERA_LAYER or COMPOSE_CAMERA_TALL (the scene's arena space)
    uint8_t rides;      // 1: the frame rides on the stacked column (splitTop: a ONE or ONE_FROM phase, side top)
    uint8_t onePanel;   // 1: the frame is at the one-panel place on the top panel (splitTop and splitPlace)
    uint8_t closeSeam;  // 1: the band follows the lift (the scene's close_seam)
    uint8_t hinge;      // the hinge's rows (the frame's hingeRows: the console model's, or settings.ini's)
    uint8_t whole;      // 1: the frame is the identity's on gamePanel (the scene's default is placement 0, `pc`)
    uint8_t gamePanel;  // the frame's gamePanel (COMPOSE_PANEL_TOP or COMPOSE_PANEL_BOTTOM)
    uint8_t reserved;
    int16_t topRow;     // the scene's top_row (a close seam's: 240 - its max)
    int16_t band;       // the band's PC rows this frame: [0, band)
    int16_t bandDy, bandY0, bandY1;
    int16_t lift, ride; // the arena's lift (the ride included) and the ride, as splitLift and splitRide
    int16_t arenaDy, arenaY0, arenaY1;
    int16_t columnDy;
    int16_t line, seam;
} ComposeCameraPlace; // 34 bytes
bool Compose_cameraPlace(const ComposeFrame* frame, ComposeCameraPlace* out);

// A draw's placement in a composed frame, for a two-camera display's specials (read only, never
// called by the composer, compiled where Compose_cameraPlace is): the index into frame->placements that
// Compose_resolve gives the draw before its cull (its object's chain walked as chainPlace walks it, the scene's default
// when no row answers, a stay placement's twin when the draw holds the whole view), or COMPOSE_ANSWER_NONE for a draw
// whose pieces are its own (a two_endpoint row's, an excursion that is no 0 or 1, a margin scene's draw whose ACTUAL
// bounds lie wholly above the view: the margin's offer may answer it) and for a frame that is not composed.
// A clear is placement 1 (each owned game rectangle once). The draw's cull, extend and observers are not applied: its
// pieces are the placement's, cut as Compose_resolve cuts them.
// *objectWide: true when every draw of the site's object this frame but a clear (always placement 1) has this
// placement whatever its key and operands: every row of the chain that is on this frame is a keyless FIXED or PIECES
// row that is no excursion row, the placement has no stay and the scene no margin. A caller may keep the answer per
// object for the frame (never across frames).
uint32_t Compose_drawPlace(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, bool* objectWide);

// ===[ The placements a two-camera display's specials read ]===
// Read only, never called by the composer, compiled where Compose_cameraPlace is (late text's .text_twocamspec on the
// console): engine/src/twocamspec/twocamspec.c turns a frame's placements into camera answers with them.
//
// Compose_framePlaces: bit per table placement a draw can be answered this frame: the scene's default, every place of
//   every row that is on (frame->on) and of its excursion twin, each one's stay twin, and the band's placement in a
//   scene with declared margins. *flags gets COMPOSE_PLACES_*, and in bits 8-15 that band placement
//   (COMPOSE_PLACES_MARGIN_PLACE; 0 in a scene without margins).
// Compose_specPlace: the table placement Compose_resolve gives this draw before its cull (the chain walked as
//   chainPlace walks it, the default, the stay twin), or COMPOSE_ANSWER_NONE. *flags gets COMPOSE_PLACE_*, and in bits
//   8-15 the answering row's extend (its COMPOSE_EXTEND_GEOMETRY bits).
//   operands == NULL: the answer when no row the draw's key reaches reads an operand, with COMPOSE_PLACE_KEYWIDE: it
//   is the answer of every draw of this site object and Compose_siteKey this frame (but COMPOSE_PLACE_STAY: the
//   placement has a stay twin, which a draw that holds the whole view takes: ask again with its operands; and but
//   COMPOSE_PLACE_OFFERS: a draw of it wholly above the view may have the margin's answer: likewise). Else
//   COMPOSE_ANSWER_NONE and COMPOSE_PLACE_NEEDS.
//   With operands: COMPOSE_PLACE_MARGIN when the draw's ACTUAL bounds lie wholly above the view, its own placement
//   leaves it no piece and its site's margin offer answers it (compose.c, marginDraw): the placement returned is the
//   band's. COMPOSE_PLACE_DYNAMIC (COMPOSE_ANSWER_NONE): a two-endpoint row's own pieces.
//   A clear is placement 1.
// Compose_specRule: the one row that answers every draw of this site object and key this
//   frame by an operand a caller can test itself, as two placements and a line: an INSTANCE_ROW row (place[0] for an
//   instance row at or under line0, else place[1]) or a CALL_BOUNDS row that takes ACTUAL bounds (place[0] for a box
//   whose top is at or under line0, place[1] for one that is not and, on a `straddle` row, whose bottom is not
//   under line1; a straddle row's third answer and the answer of bounds that are not ACTUAL are not given: ask
//   Compose_specPlace). An EXCURSION rule (EXC_LEAN): the first matching row is an excursion row whose closed row
//   and open twin (excursionPair) each answer one placement whatever the row reads (FIXED or PIECES; INSTANCE_ROW,
//   CALL_BOUNDS and a straddle with every place the same) and extend nothing: place[0] is the closed row's (the
//   excursion not active), place[1] the open row's (active), so the Step sample's active bit alone picks the branch,
//   and `stay` has bit k when place[k] has a stay twin (a draw that holds the whole view takes the twin: the caller
//   proves it does not, else asks Compose_specPlace). False when the draw's first matching row is of another kind, an
//   excursion row whose placement depends on more than its active bit, or one that extends its calls, when a place is
//   the scene's default and a later row could answer instead, or when a place of an INSTANCE_ROW or CALL_BOUNDS rule
//   has a stay twin. `offers` is COMPOSE_PLACE_OFFERS's fact: a draw wholly above the view may have the margin's answer.
enum {
    COMPOSE_PLACES_TWO_ENDPOINT_ON = 1, // a TWO_ENDPOINT row is on, or the frame has entryRows: such draws have pieces of
                                        // their own, of no table placement
    COMPOSE_PLACES_MARGIN = 2,          // the scene has declared margins (COMPOSE_SCENE_MARGIN)
    COMPOSE_PLACES_EXTEND = 4,          // a row that is on extends its calls (Compose_caseExtend is not NONE)
};
#define COMPOSE_PLACES_MARGIN_PLACE(flags) (((flags) >> 8) & 0xFFu)
enum {
    COMPOSE_PLACE_KEYWIDE = 1,
    COMPOSE_PLACE_NEEDS = 2,
    COMPOSE_PLACE_MARGIN = 4,
    COMPOSE_PLACE_DEFAULT = 8,
    COMPOSE_PLACE_STAY = 16,
    COMPOSE_PLACE_DYNAMIC = 32,
    COMPOSE_PLACE_OFFERS = 64, // (operands == NULL) the scene declares margins and the object's chain has a margin offer
    COMPOSE_PLACE_OBJWIDE = 128, // (operands == NULL) no row that was on and tested on the way to the answer reads the
                                 // key's asset: the answer is that of every draw of this site object, event and call
};
#define COMPOSE_PLACE_EXTEND(flags) (((flags) >> 8) & 0xFFu)
typedef struct {
    uint8_t kind;     // COMPOSE_SPEC_RULE_*
    uint8_t callWide; // 1: no row that was on and tested on the way reads the key's asset (COMPOSE_PLACE_OBJWIDE's fact)
    uint8_t straddle; // 1: a CALL_BOUNDS row with COMPOSE_RESOLVER_STRADDLE (line1 is read)
    uint8_t offers;   // 1: the scene declares margins and the object's chain has a margin offer
    uint8_t place[2]; // table placements, the default already in place of none
    uint8_t stay;     // EXCURSION: bit k, place[k] has a stay twin (0 for the other kinds, which refuse one)
    uint8_t pad;
    float line0, line1; // the row's lines this frame (ComposeFrame.line)
} ComposeSpecRule;
enum { COMPOSE_SPEC_RULE_INSTANCE_ROW = 1, COMPOSE_SPEC_RULE_CALL_BOUNDS = 2, COMPOSE_SPEC_RULE_EXCURSION = 3 };
uint32_t Compose_framePlaces(const ComposeFrame* frame, uint32_t* flags);
uint32_t Compose_specPlace(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, uint32_t* flags);
bool Compose_specRule(const ComposeFrame* frame, const ComposeSite* site, ComposeSpecRule* out);

// Extended read-only rule query for Neon-H NH_RULE_V3 (covers FIXED/default, INSTANCE_ROW, CALL_BOUNDS with all 4
// branches incl. unknown & straddle, and COVER; returns resId so caller reads frame->line[resId][0..1] live).
typedef struct {
    uint16_t resId;        // index into frame->line[resId][0..1] (0xFFFF if FIXED/default)
    uint8_t  kind;         // COMPOSE_SPEC_RULE_* (NATIVE_STRIKE keeps the fixed Bottom placement)
    uint8_t  callWide;     // 1 if no tested row on the chain reads the key's asset
    uint8_t  straddle;     // CALL_BOUNDS: COMPOSE_RESOLVER_STRADDLE
    uint8_t  offers;       // scene declares margins and chain has a margin offer
    uint8_t  stay;         // bit k: place[k] has a stay twin
    uint8_t  known;        // r->known bitmask
    uint8_t  coverFill;    // COVER: 1 if place[0] is COMPOSE_OP_FILL; bit 1: else:next used
    uint8_t  place[4];     // resolved table placements (< frame->placementCount, or 0xFF for next)
    uint8_t  nextKind;     // chained else:next resolver kind (0 if none, 1=INST_ROW, 2=CALL_BOUNDS)
    uint16_t nextResId;    // chained resolver line index (0xFFFF if none)
    uint8_t  nextFlags;    // bit 0: straddle, bits 1..4: known, bit 5: any branch stay
    uint8_t  nextPlace[4]; // chained resolver placements (0xFF if miss)
    uint8_t  pad[3];
} ComposeSpecRuleEx;
enum { COMPOSE_SPEC_RULE_COVER = 4, COMPOSE_SPEC_RULE_FIXED = 5, COMPOSE_SPEC_RULE_NATIVE_STRIKE = 6 };
bool Compose_specRuleEx(const ComposeFrame* frame, const ComposeSite* site, ComposeSpecRuleEx* out);
uint32_t Compose_marginBandPlace(const ComposeFrame* frame);
// A reaction child's draw answered from the frame's facts (exfuse5198; compiled where Compose_specPlace is): the
// placement Compose_specPlace's operand ask walks to (Compose_reactPlace: the placement | COMPOSE_REACT_* flags, or
// COMPOSE_ANSWER_NONE), and for that fact and the draw's operands what the ask answers (Compose_reactKeeps: 0 ask it,
// 1 the placement as it is, 2 the composer's own per draw, COMPOSE_PLACE_DYNAMIC). Read only.
enum { COMPOSE_REACT_MOVES = 0x100u, COMPOSE_REACT_OFFERS = 0x400u };
uint32_t Compose_reactPlace(const ComposeFrame* frame, const ComposeSite* site);
uint32_t Compose_reactKeeps(const ComposeFrame* frame, uint32_t fact, const ComposeOperands* operands);

// Whether resolver row `resolver` is in the chain of site object `siteObject` (read only, compiled
// where Compose_cameraPlace is): the rows Compose_resolve can answer the object's draws with, whatever this frame's
// probes, keys and operands, so false means no draw of the object can be that row's. False for a frame that is not
// composed. A camera frame sends such a draw to the composer's per-draw entry when the row needs it there (the kept
// last draw, COMPOSE_EXTEND_RETAIN: its keep and its fill's replay are the per-draw entries').
bool Compose_objectHasRow(const ComposeFrame* frame, uint32_t siteObject, uint32_t resolver);

// An entrant's Top copy (COMPOSE_FEATURE3_ENTRY_PROJECT): where Compose_resolve draws the Top copy of
// object's draws this frame for the instance's game y `y` (its ystart and vspeed as ComposeOperands.entry* take them).
// COMPOSE_ENTRANT_MOVED: at *top; COMPOSE_ENTRANT_HIDDEN: none; COMPOSE_ENTRANT_NATIVE: the game's own (not an entrant
// in scope this frame, a frame without entrant rows, or rejoined). Read only; a held yellow shot meets the copy shown.
// `cut` omits the certified Top approach and trailing ink only, as COMPOSE_ENTRY_OPERANDS_CUT does for Draw.
enum { COMPOSE_ENTRANT_NATIVE = 0, COMPOSE_ENTRANT_HIDDEN = 1, COMPOSE_ENTRANT_MOVED = 2 };
uint32_t Compose_entrantTop(const ComposeFrame* frame, uint32_t object, float yStart, float vspeed, float y,
                            bool cut, float* top);

// The stock ease on an admitted interval, before any per-instance cut. The Step supplies its ordinary 480-high
// view's raw y (finite and in int32 range). No previous Draw or scope sample is required.
// NONE: no row in the interval. UNKNOWN: a declared row whose motion is not yet known
// (including speed zero before Create), nonfinite or unrepresentable. NATIVE: valid motion but no stock ease.
// FAST means the stock approach is shorter than its declared window (A: <; A3: <=); REGULAR takes the normal curve.
enum { COMPOSE_PLAN_NONE = 0, COMPOSE_PLAN_NATIVE = 1, COMPOSE_PLAN_FAST = 2, COMPOSE_PLAN_REGULAR = 3,
       COMPOSE_PLAN_UNKNOWN = 4 };
enum { COMPOSE_PLAN_MODE_A = 1, COMPOSE_PLAN_MODE_A3 = 2 };
typedef struct ComposeEntrantPlan {
    float firstSight;          // ystart + vspeed: the game's y when first drawn
    float approach;            // Steps from first sight to the stock rejoin (FAST and REGULAR)
    float rejoinY;             // the game's y at R (A3: first sight + rejoin * vspeed; A: the hinge's top)
    float hingeTop, bottomTop; // the Top's lower edge and Bottom row 0 in room units (bottomTop is viewY)
    float inkBottom;           // A3 only: offset from y to the end of the image
    int32_t steps;             // the row's declared easing window
    int32_t rejoin;            // stock R, from first sight (A3: min(first Bottom ink - 1, crossing))
    int32_t crossing;          // first possible shot reach, independent of Bottom ink (A: same as rejoin)
    uint8_t mode;              // COMPOSE_PLAN_MODE_A or COMPOSE_PLAN_MODE_A3
    int32_t hingeRows;         // the admitted interval's hinge in panel rows
    float reach;               // first shot reach in room y for A3 (not used by A)
    float rawViewY;            // before the runner's view truncation
} ComposeEntrantPlan;
uint32_t Compose_entrantPlan(const ComposeInterval* interval, float rawViewY, uint32_t object, float yStart, float vspeed,
                             ComposeEntrantPlan* plan);

// The entrants' scopes in force (COMPOSE_FEATURE3_ENTRY_PROJECT): bit s for each scope probe s whose
// entrant row the composer reads this frame (an object's first row, as Compose_resolve finds it) and finds sampled and
// nonzero, so that its object's draws are answered per draw (Compose_specPlace: DYNAMIC or NEEDS; Compose_specRule:
// none). 0 in a frame without entrant rows. With the frame's reaction objects (reactObjects, the caller's) it is the
// whole of what makes a draw's answer the composer's own per draw: a caller that keeps rules learned while an object's
// draws were the table's compares the two from frame to frame. Read only; compiled where Compose_specPlace is.
uint64_t Compose_entryScopes(const ComposeFrame* frame);

// ===[ A held yellow shot's tail at its latched placement ]===
// A tail is a real shot past PC's end that play/shot_life.inc keeps alive (combat off) until its ink leaves the Top.
// Its picture keeps the place the player last saw it at: at its admission the caller asks Compose_tailPieces for the
// pieces its last draw's answer placed it by (the same chain walk Compose_resolve takes on the same frame, operands
// and class state, before any cull and with its landing bit taken as set), and keeps them as the tail's copy. From
// then on each draw of that instance with ComposeOperands.tail names the copy, and Compose_resolve answers it with
// those pieces (dynamic, cut by the draw's own bounds, a GATED piece still waiting for the instance's bit), whatever
// the rows answer the object's live draws: a later phase, lift or resolver (such as the box return) moves
// the live shots and not the tail. Each piece's offset is relative to the view, so a shake moves it as it moves the
// frame. The answer's resolver, class bits, observers and source stay the chain's own (the draw's place in the order,
// its class history and its observers are the instance's), its maps none (its pixels are no map's). A tail operand
// with no matching copy (an empty slot, another object, or no table) is answered by no piece: never the live place.
// The caller names the slot by the drawing instance (ComposeTailCopy.instance); the composer's test of the operand is
// in resolveOn's cold tail, so the per-draw hot code grows by that test alone (test_abi5).
#define COMPOSE_TAILS_MAX 16
typedef struct {
    uint32_t instance;       // the instance's id (the caller's key for ComposeOperands.tail)
    uint16_t object;         // its site object
    uint8_t count;           // pieces (1 .. COMPOSE_MAX_PIECES); 0: a free slot
    uint8_t reserved;        // 0
    uint16_t resolver;       // the row whose answer it latched (0xFFFF: the scene's default)
    uint16_t reserved2;      // 0
    ComposePiece pieces[COMPOSE_MAX_PIECES];
} ComposeTailCopy;
typedef struct ComposeTails {
    uint32_t count;          // slots in use or freed: copy[0 .. count)
    uint32_t gen;            // one more at each latch and drop (a kept answer's caller compares it, as the frame's rows)
    ComposeTailCopy copy[COMPOSE_TAILS_MAX];
} ComposeTails;
// The pieces a draw of `site` with `operands` was placed by on `frame` with class state `state`, before its cull and
// whatever its landing bit, into out[] (dynamic pieces with their clips), and the answering row in *resolver: their
// count, or 0 when there is no such placement to keep (not a composed frame, a draw the composer passes or clears, no
// piece, a row that extends the call's geometry, a REPEAT, GROUP or non-translating piece, or a two-endpoint row that
// answers otherwise with no bounds than with the draw's own). Read only.
uint32_t Compose_tailPieces(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands,
                            const ComposeClassState* state, ComposePiece out[COMPOSE_MAX_PIECES], uint16_t* resolver);
// While a frame has tails, every draw of a tail's site object is the composer's per draw, as an entrant's in its scope:
// Compose_specPlace says NEEDS with no operands and DYNAMIC for a tail's operands, Compose_specRule has no rule for the
// object, and Compose_framePlaces says COMPOSE_PLACES_TWO_ENDPOINT_ON, so the live route (Neon-X, the cameras' spec)
// asks the composer for each one, a tail's answered by Compose_resolve and a live shot's by its rows as before.

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(ComposeRect) == 8, "ComposeRect layout");
_Static_assert(sizeof(ComposeCameraPlace) == 34, "ComposeCameraPlace layout");
_Static_assert(sizeof(ComposePiece) == 24, "ComposePiece layout");
_Static_assert(sizeof(ComposeLatch) == 80, "ComposeLatch layout");
_Static_assert(sizeof(ComposeSourcePlan) == 24, "ComposeSourcePlan layout");
_Static_assert(sizeof(ComposeProbes) == 544, "ComposeProbes layout");
_Static_assert(sizeof(ComposeIntervalKey) == 32, "ComposeIntervalKey layout");
_Static_assert(sizeof(ComposeProbeSpec) == 36, "ComposeProbeSpec layout");
_Static_assert(sizeof(ComposeClassState) == 332, "ComposeClassState layout");
_Static_assert(sizeof(ComposePlacement) == 8, "ComposePlacement layout");
_Static_assert(sizeof(ComposeTouchMap) == 72, "ComposeTouchMap layout");
_Static_assert(sizeof(ComposeSettings) == 40, "ComposeSettings layout");
#endif

#endif /* _BS_COMPOSE_H_ */
