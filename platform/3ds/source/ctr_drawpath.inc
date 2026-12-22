// The draw path (CTRPORT_DRAWPATH only, included at ctr_renderer.c's end): backend 2 of
// ctr_place_piece.h, which draws every piece where its producer places it.
//
// Stage 1a, this file today: a piece is placed by the viewport's corner and the scissor, in whole pixels, on the
// panel's own target, and the game's call is then made through the renderer's ordinary entry (CTR_PLACE_EMIT). No
// vertex changes, and no projection changes for a move by whole pixels, so such a piece has the pixels it has
// unmoved ("A Split lift by the viewport's corner gives Original's pixels", docs/3ds-hardware-2.md). The part of a
// pixel a move has left is the projection's, as the existing route moves a draw (dpShift); so is the whole move of a
// piece that shows ink the PC view does not hold, which no corner can show (dpPlace). Each change of panel is
// a real bind in this stage.
// Stage 1b (default; drawpath_defer = 0 for the immediate arm of the same binary): a piece
// placed by the corner and the scissor alone binds nothing. Its batches are packets (the renderer's own shortcut
// words after the placement's viewport corner and scissor words), a draw whose pieces the producer lists at its
// bracket is one call under all of them, and the packets of the panel whose target is not bound wait in a side
// stream that goes into the command buffer after one bind ("Stage 1b" below). Every other piece is stage 1a's.
// A piece's kind has its own file (dpKinds, below), and what a kind's file may call is ctr_drawpath_emit.h.
//
// The two panels' targets are the existing Split's: the application surface's own half view (top) and the arena
// layer beside it in the same texture (bottom). The half view's 320 columns are the top panel's columns 40 to 359,
// so a top piece's panel x is 40 more than its target x. A viewport may overhang its target; the scissor never does
// (the layer's bytes follow the half view's), so it is always on while a placement is in force. The top panel's side
// columns (0-39, 360-399) are in the layer's texture past the bottom panel's 320 columns (dpWide).
//
// The existing route's own state is left alone: the surface's target field (its layer) and the scissor and viewport
// fields are never written here, and the projection only while a part-pixel move is in force. Leaving a placement
// (dpLeave) puts the projection and the bound target back to what the route believes they are, so a draw the route's
// entry makes (a clear) finds what it expects.
#include "ctr_drawpath_emit.h"
#ifdef CTRPORT_TWOCAM
#include "twocam/twocam.h" // (the cameras' fields of DpState: ctr_drawpath_twocam.inc)
#endif

// A placement as dpWhere works it out, before anything is sent: dpSet's arguments (the immediate way), and what a
// packet needs of them. No padding: two are compared a word at a time.
typedef struct {
    C3D_RenderTarget* target;
    float a[6];        // what the projection carries (dpNone: nothing, the only kind a packet takes)
    int16_t clip[4];   // the piece's, panel pixels
    int16_t ox, w, h;  // the panel as its target holds it,
    int16_t zero;
    int16_t tx, ty, gx, gy;
    uint8_t panel, k, how, side; // side: the target is not the one the renderer keeps bound (its packets are deferred)
} DpPut;
_Static_assert(sizeof(DpPut) == 56, "DpPut has no padding");

#define DP_LIST 8u            // the pieces of a listed draw at most
#define DP_LAST_WORDS 6u      // a piece's words a listed draw's placement is made of: its first four (to the clip's end) and
                              // its two moves (a listed piece is a TRANSLATE: the rest of `m` is not read, nor a fill's fields)
#if defined(CTRPORT_TWOCAM) && TWOCAM_MAX > 4
#define DP_SET ((uint32_t) TWOCAM_MAX) // (a lab -DTWOCAM_MAX cap: the cameras' set is one put a camera)
#else
#define DP_SET 4u             // the pieces one call is drawn under at most (a draw with more goes piece by piece)
#endif
#define DP_MARGIN 3u          // a put's `panel`: the top panel's side columns, on the layer's spare columns (dpWide)
#define DP_WIDE 4u            // dpWide's puts of room: a side's two (cut at a whole move's view), the other's, the main put's cut
// Fallbacks at this boundary record why a draw eligible for the listing was requested
// piece by piece instead. Each is counted on the seam log line by its stable name (drawpath-design.md lists them for
// fallscan's table); the piece path draws the same pixels, so each costs time, not the picture. DP_OFF_WHOLE counts
// the draws of moves among them (the producer asked CTR_PLACE_WHOLE's way and was answered CTR_PLACE_PIECES).
enum { DP_OFF_OPEN, DP_OFF_LONG, DP_OFF_GATED, DP_OFF_NOT_MOVE, DP_OFF_SET_FULL, DP_OFF_WHERE, DP_OFF_NOT_PLAIN, DP_OFF_MEET,
       DP_OFF_MOVED_SET, DP_OFF_WHOLE, DP_OFFS };
// dpWholeIn's answers (see there): a whole move cut at the moved view, or left whole and why.
enum { DP_IN_NONE, DP_IN_CUT, DP_IN_KEPT, DP_IN_PROJ, DP_IN_PART, DP_IN_APART, DP_IN_ALL, DP_INS };
#define DP_SIDE_WORDS 16384u  // the side stream's room (a fight of 160 deferred packets a frame filled 4,096 twice a frame)
#define DP_PACKET_WORDS 160u  // a packet at most: the viewport, the scissor, the projection's rows, the blend word, a
                              // multi-texture batch's words
#define DP_PROJS 8u           // the projections of moved puts kept at a time
#define DP_SPLICE_WORDS 64u   // the splice's own words at most
#define DP_SPLICE_SLACK 1024u // the command buffer's words kept free past the side stream's, for what is written between two
                              // batches by others (the side stream must fit whenever it is spliced in: the renderer's own
                              // reserve, CMDBUF_RESERVE_WORDS, is less than the side stream's room)
#define DP_NO_INK 0xFFFFFFFFu
enum { DP_SPLICE_END, DP_SPLICE_STATE, DP_SPLICE_SPLIT, DP_SPLICE_ROOM, DP_SPLICE_HAZARD, DP_SPLICES };
// citro3d's context flags this file sets (its internal.h's C3DiF_*; the renderer already relies on bits 0, 4 and 23).
enum { DP_WHY_NONE, DP_WHY_WORD, DP_WHY_KEYS, DP_WHY_SET, DP_WHY_MODE, DP_WHY_PROGRAM, DP_WHY_VIEW, DP_WHY_FLICKER, DP_WHY_CLEAN, DP_WHY_FLAGS,
       DP_WHY_ROOM, DP_WHY_UNIFORM, DP_WHY_UNITS, DP_WHY_SIDE, DP_WHYS };
#define DP_C3D_DRAWUSED (1u << 1)
#define DP_C3D_EFFECT (1u << 4)
#define DP_C3D_FRAMEBUF (1u << 5)
#define DP_C3D_VIEWPORT (1u << 6)
#define DP_C3D_SCISSOR (1u << 7)

struct DpState {
    // Stage 1b (settings drawpath_defer = 1). A draw whose pieces the producer gives at its bracket, all plain moves,
    // is one set: its call is made once and every batch of it is drawn under each placement of the set by a packet
    // (the words the renderer's shortcut writes, with the placement's viewport corner and scissor before them).
    // The packets of the panel whose target is not bound go to the side stream, which is spliced into the command
    // buffer after one bind of that target (dpSplice).
    bool defer;      // the setting
    bool setOn;      // `set` is in force for the pending batch (never with `placed`)
    bool setSlow;    // a batch of the set needs the immediate route
    bool setImmediate; // the set cannot use packets even when its projection rows are available
    bool inBatch;    // the batch hook is drawing a batch the immediate way (flushBatch is re-entered)
    bool listed;     // the draw between the brackets is drawn as a set: `next`
    bool stale;      // `regs` are not the set's (the set changed, or the game's viewport or scissor did)
    bool keysOk;     // `regs` hold
    bool vpOwed;     // citro3d was not let send its viewport and scissor words: they are due when a draw of its own comes
    bool inPacket;   // a packet is being written (the command buffer may be the side stream)
    bool capture;    // CtrDrawpath_viewport is asked what the game's viewport and scissor are; nothing is sent
    bool captured, capStale, capOk, capCut;
    uint8_t setN, nextN, sideN, index;
    uint8_t hows[DP_LIST]; // the listed draw's pieces: how each is placed (0: its clip holds nothing)
    CtrRect capV, capS;
    uint32_t vp[4];             // the viewport's size words for capV
    DpPut set[DP_SET], next[DP_SET];
    // The equal-draw test. The last listed draw's pieces as the producer gave them (DP_LAST_WORDS of each), kept
    // while `next` and `hows` are what they give whatever the draw's ink bounds are. A draw with the same pieces
    // while that set is still in force is listed at the compare alone (dpBeginDraw, before anything else of the
    // bracket): most draws of a fight come under the placements of the draw before them.
    uint32_t last[DP_LIST][DP_LAST_WORDS];
    uint8_t lastN;   // its pieces (0: nothing kept)
    bool lastMoves;  // they are the words of moves (CtrPlaceMove), else of pieces: the two are never compared
    int32_t lastView[2]; // a kept moved set's camera view size, which its puts' moves read (dpWhereAt); 0: not one
    // The seam: the draw between the brackets was taken whole at its first bracket (CTR_PLACE_WHOLE or _WHOLE_NONE),
    // its moves (for the draw check's piece log at its end); counts: draws taken whole (and with every put empty).
    bool whole;
    bool wholeMoved; // the draw listed at this bracket is one move by the projection (dpWhole: the moved set of one)
    const CtrPlaceMove* wholeMoves;
    uint32_t wholes, wholeNones, wholeMoveds, wholeTwos;
    bool nextSet;    // `set` is `next`: dpSetOn made or found them equal, and `next` was not written since
    const struct CtrDrawpathRows* rows; // the batch of rows CtrDrawpath_beginRows is asking for (null at every other draw)
    // Projection packets. A put whose move the projection carries (a part of a pixel, or the whole move where the
    // ink may pass the view) is a set of one like a plain put, with the move in two places, neither of them the
    // renderer's projection, which stays the game's (every vertex is made as Original makes it: the pixel grid, the
    // smoothing's pixel frame, a line's width). In the renderer's view tests: they cull against the cull view
    // (CtrRenderer.cullView), which is the game's projection times the move while the set is in force (`movedSet`,
    // `cull`) and the renderer's projection at every other time, so a draw is dropped on the CPU only when the
    // placed piece could not show it. In the packets: the rows the context would have sent for the moved
    // projection (`proj`, worked out by uploadProjection itself and kept by move while the game's projection
    // stays) are written in a packet whose stream holds other rows. Each stream knows the rows its registers hold: the command buffer's are the
    // context's whenever none of the context's four flags says they are due (a packet that writes its own rows
    // sets the flags, so citro3d's next draw sends the context's again), else the kept projection `pid` names; the
    // side stream's are `pw`, of the kept projection `pid` or the context's rows as they were when written.
    bool movedSet;   // the set in force is a moved put: the renderer's cull view is `cull`
    bool projDue;    // the game set another projection under it: `cull` follows already, the packets' rows at the next batch
    bool inWords;    // dpProjWords is asking uploadProjection (its hook leaves `cull` alone)
    bool pknown;     // the side stream: `pw` is what its registers hold,
    bool pctx;       // and they are the context's rows, which were not due then (so are they still, while none is due)
    int8_t projLoc;  // the projection's place among the uniforms
    uint8_t projN, projAt;
    uint8_t setProj[DP_SET];    // the set's puts: 0 the context's rows; else 1 + the place in `proj` of its own
    uint32_t projSerial;
    uint32_t pw[16];
    C3D_Mtx projBase;           // the game's projection the kept ones are of
    C3D_Mtx cullBase, cull;     // the moved set's: the game's projection it was made from, and its cull view (dpCullOf)
    float cullA[DP_SET][6];     // the moves (dpWhere's `a`) of its puts, in the set's order
    uint8_t cullN;              // its puts: 1 to DP_SET
    uint32_t cullAll;           // count: a set of several under a projection dpCullOf cannot bound (every quad kept)
    uint32_t culls, cullMoves, cullStale; // counts: cull views made; the game's projection changed under one; one found
                                // in force where none should be (must be 0)
    uint32_t asked; // the game's queries before a draw that the PC view would drop, kept (CtrDrawpath_asked)
    struct { uint32_t id, a[2], w[16]; } proj[DP_PROJS];
    uint32_t projSets, projMade, projPuts[2], projCtx[2]; // counts: moved sets, projections worked out, rows written by stream
    uint32_t ins[DP_INS]; // counts by dpWholeIn's answer (DP_IN_*; [DP_IN_NONE] unused): whole moves cut at the moved view, and left whole by why
    bool fastOff;    // a test (drawpath sum +8192): no draw is listed at the compare alone
    bool seamOnce;   // dpSeamOnce (off: an A/B arm, drawpath sum +32768)
    bool many;       // the draw between the brackets has more than one piece
    uint32_t seamBacks;
    uint32_t seamSeen[32];
    bool projOff;    // a test (drawpath sum +16384): a moved put is never a set (the immediate way, as before the packets' rows)
    uint32_t fasts, bound; // draws listed at the compare; listed draws whose placement the ink's bounds decide
    uint32_t fastMoveds, viewMisses; // of the first, moved sets; draws the compare passed by for the view size alone
    uint32_t regs[DP_SET][3];   // the set's viewport corner, scissor corner and scissor end words ([1] DP_NO_INK: an empty scissor)
    struct {
        bool valid;      // xy and sc are what the stream's last packet left in the registers
        bool blendValid; // the side stream: `blend` likewise. The command buffer: the GPU's blend word is citro3d's
        bool drawn;      // the side stream: a draw is in it (its first packet's blend word follows the splice's flush)
        uint32_t xy, sc[2], blend;
        uint32_t pid;    // the kept projection whose rows the stream's registers hold (0: none of them)
    } stream[2];                // 0: the command buffer (the bound target's); 1: the side stream
    // The blend word a packet writes when the stream's is not the context's, after its first texture unit's words
    // (settings drawpath_blendform): 1 the old word written again, then the new (the default); 2 the framebuffer's
    // flush, then the new; 0 the word alone (a test: the hardware's last pixel of the draw before takes it). The
    // hardware's answer (docs/3ds-hardware-2.md, the stray ember pixel): a draw's last pixel waits for the next write
    // to the framebuffer block, so the first one after a draw must not change the blend word. 1 falls to 2 where the
    // old word is not known.
    uint8_t blendForm;
    bool stateOff;              // a test (drawpath sum +4096): citro3d's due state is not sent before a batch's packets
    // The count's walk of the finished command lists (drawpath_blendcount): the blend word the lists leave, whether
    // a draw's last pixel is waiting, whether texture words came since; and since the last line: draws, blend words
    // that changed the word as the first framebuffer-block write after a draw (of them after texture words), the
    // same with the word unchanged, draws followed first by another word of the block, lists that did not parse.
    // Then: the bare ones fewer than 500 words after their draw (the pixel is also let go by time, somewhere from 48
    // to 500 words); the draws whose first write of the block changed one of 0x100, 0x102 to 0x107 (walkReg: the
    // alpha test, the stencil, the masks), and of those the ones with a changed blend word before the next draw.
    uint32_t walkBlend, walkDraws, walkBare, walkBareTex, walkOld, walkOther, walkBad;
    uint32_t walkNear, walkLead, walkMixed, walkWords, walkAt, walkReg[8];
    uint8_t walkRegOk;
    bool walkKnown, walkWait, walkTex, walkLed;
    bool blendCount;            // settings drawpath_blendcount: the count below is logged
    bool gpuBlendOk, blendWasOk, noteDraw;
    uint8_t noteBy;
    uint32_t gpuBlend;          // the blend word the command buffer's words leave in the GPU, when known,
    uint32_t blendWas;          // and before the direct writer's word noted last (dpBlendGuard takes that word out)
    uint32_t* noteBuf;          // that word's place: the buffer and the offset after it
    uint32_t noteAt;
    uint32_t noteN;             // the direct writers' blend words that end there, one straight after another
    // The direct writers' blend words straight after a draw that stayed there (CtrDrawpath_blendNote), by writer
    // (1 the renderer's blend state, 2 the game's blend set taken early), since the last line; the most in a frame;
    // those dpBlendGuard took out; the frames; and the packets' blend words by form.
    uint32_t stays[3], staysFrame, staysMost, taken, countFrames, countLive, countFrame, blendPuts[3];
    uint32_t* side;
    uint32_t sideAt;
    C3D_RenderTarget* sideTarget;
    CtrRenderer* renderer;
    uint32_t sets, sames, packets[2], keys[2], slows, splices[DP_SPLICES], lost, noInk;
    uint32_t sideSum, sideMost; // the side stream's words spliced in, and the most at one splice
    uint32_t sideFrame, sideFrameMost; // the same in this frame, and the most in one frame
    uint32_t strays; // draws through citro3d under a set that the batch hook did not make (drawn unplaced: must be 0)
    // Batches under a set drawn the immediate way, by the first cause dpCanon found (DP_WHY_*); citro3d's flags that
    // were not the clean ones, over those of cause DP_WHY_FLAGS; binds of the application image's target written
    // here in citro3d's place.
    uint32_t why[DP_WHYS], whyFlags, bindsNow;
    uint32_t sent[DP_WHYS]; // citro3d's state sent here before a batch's packets, by what was due (DP_WHY_*)
    bool live;    // a frame of this backend's is being drawn
    bool placed;  // the placement below is in force: CtrDrawpath_viewport applies it
    bool mine;    // the frame so far was drawn by this backend with no refusal: its present is the plain one
    bool only;    // the placement's scissor is its clip alone (a fill, a transform)
    bool moved;   // the projection is the game's times `a`
    bool nearest; // the placement samples nearest, and filterWas is the renderer's override to put back
    uint8_t how;  // how the piece between its call and its answer was placed (DP_HOW_*, for the draw check)
    uint8_t volume;  // the wider volume asked (settings drawpath_volume: 2 or 4 times the view; else 0),
    bool volumeAll;  // for every draw on the application image, placed or not (drawpath_volume_all),
    uint8_t k;       // the placement's (1: the view's own),
    uint8_t vol;     // and the one the viewport sent last is under (0: none)
    uint8_t moveRefusal; // preflight of the listed moves, superseded only by a successful camera pre-pass
    uint8_t refused; // the draw between the brackets is refused by a kind's `draw` entry, with this
    bool nomulti;    // a test (settings drawpath_nomulti): no multi-texture batches, in either layout
    bool movesOff;   // a test (settings drawpath_movesoff): a draw of moves is listed as the pieces they are (dpSeamTest)
    bool seamTest;   // movesOff, emptyEvery or boundsShrink
    uint32_t emptyEvery; // a test (settings drawpath_emptyevery): every listed draw whose count this divides is listed empty
    uint16_t boundsShrink; // a test (settings drawpath_boundsshrink): a draw of moves given with bounds this much smaller
#ifdef CTRPORT_DRAWCHECK
    // drawpath_boundscheck (dpBoundsCheck): on; the bracket's ink and bounds as the backend got them; counts: draws
    // checked, past their bounds, not checkable (a ring start-over, a turned view); the most past, in PC pixels.
    bool boundsCheck;
    uint8_t bInk;
    float bBounds[4];
    uint32_t bChecked, bOver, bUnchecked, bLogged;
    float bMax;
    uint32_t rowsAt; // a batch of rows' bracket: the vertex its begin record names (it is said only if taken)
#endif
    uint8_t xform;   // a test (settings drawpath_xform): every moved piece drawn through a transform (dpXform)
    bool smartWas;   // with `nearest`: Smart smoothing's state to put back (smart.active is cleared under it)
    bool cutOn;      // the placement carries the game's scissor through cutM (a transform of the game's own call),
    bool cutWant;    // and what the next dpSet is asked for (dpPlaceM sets it; dpSet takes it, every other call: off)
    float cutM[4], cutWantM[4]; // the scissor's map, target pixels: x' = m0 x + m2, y' = m1 y + m3
    bool edge;       // a test (settings drawpath_edge): the bottom panel's lifted pieces are not cut at the view's bottom edge
    bool blendOff;   // a test (settings drawpath_blendguard = 0): dpBlendGuard does nothing
    bool slow;       // a test (settings drawpath_slow = 1): every draw and blend change through citro3d
    bool replayAll;  // a test (settings drawpath_replay = 1): a draw with no extend on the application image is
                     // taken as a call that can be made once, so its later pieces are the replay kind's
    bool replayRing; // a test (settings drawpath_replay = 2, or 128 in the sum): replayAll, and the vertex ring started
                     // over before each replay (the replay kind's fixture: every replay with a range must be refused)
    bool own;        // the existing Split's targets are held for this backend's own frames (CtrDrawpath_frameStart)
    int8_t filterWas;
    uint8_t once;    // the draw between the brackets: its call can be made once,
    uint8_t emitted; // how many of its pieces the call has been made for,
    uint8_t ink;     // the sides of `bounds` that bound its ink (CtrPlaceDraw.ink),
    float bounds[4]; // in PC pixels,
    uint32_t callVertex, callBatch; // and where its last emitted call's vertices start (dpCall),
    uint32_t callRing;              // and the vertex ring's stamp then (vertexCount - vertexUsed: only a start-over changes it)
    uint8_t extend;                 // the draw's resolver extends (CtrPlaceDraw.extend)
    uint8_t onceGame;               // the game's call can be made once (CtrPlaceDraw.once; `once` also holds replayAll's)
    uint8_t open;                   // the kinds that hold something open (dpOpen: a bit a kind), whose `other` is called
    uint8_t drawKinds;              // the kinds with a `draw` or a `note` (a bit a kind), from the table at each frame's start
    uint8_t cover;                  // the placement in force is on a kind's target with DP_ON_COVERAGE (or _INK) in its flags
    bool texWas;                    // the renderer's texOnlyDraws before it (every draw under it goes through citro3d)
    bool coverKnown;                // a draw under it was sent: the GPU holds coverHw as its blend word
    uint32_t coverHw, coverWas, coverNew; // that word; the renderer's word at the last draw, and what it was drawn with
    uint32_t coverBad;              // draws under it whose blend has no rule (dpCoverageBad), since the start
    C3D_RenderTarget* target; // the placement: its panel's target,
    int16_t tx, ty;           // the move the viewport's corner makes, in target pixels,
    int16_t gx, gy;           // the picture's whole move in target pixels (the game's scissor moves by it),
    int16_t clip[4];          // the clip in target pixels, inside the target,
    float a[6];               // and what the projection carries of it, in room units (dpShift)
    C3D_Mtx base;             // the projection before that
    C3D_Mtx shifted;          // and with it: what dpShift left in the renderer
    const void* uploadFrom;   // where the last projection upload was asked from (CtrDrawpath_uploaded)
    uint32_t gridKept;        // grids worked out again under a carried move after such an upload (CtrDrawpath_gridProjection)
    uint32_t smartPart;       // smart smoothing quads mapped through the moved projection: a part-pixel move (CtrDrawpath_smartProjection)
    bool gridOwn;             // dpPlace works the grid out itself
    CtrPlaceFrame frame;
    void* blocks[DP_KINDS];
    // Counts since the last log line.
    uint32_t frames, draws, pieces, places, binds, parts, outs, turns, empties, wide, passes, left, refusals, cut;
    uint32_t clears, wides, narrow, owns, blends;
    uint32_t covered, ownDraws, ownRefused; // draws under DP_ON_COVERAGE, dpDrawOwn's quads and its refusals
    uint32_t ownParted;                    // dpDrawOwn's quads whose game projection parts from the camera's view
    // A kind's target that holds PC rows above row 0 (dpPlaceOn, top < 0): each batch is drawn twice (dpAboveBatch),
    // once as placed (the viewport's corner moved down -top rows: rows from PC row 0) and once with the projection moved
    // down -top whole rows and the viewport at the target's row 0, clipped to the target's rows [0, -top).
    bool above, aboveSwitch;      // armed; dpAboveBatch or dpPlaceOn is switching between the two
    uint8_t aboveMode, aboveOnly; // dpCover's mode and dpSet's `only` for both
    int16_t aboveTop, aboveW, aboveH, aboveClip[4], aboveClip2[4];
    C3D_RenderTarget* aboveTarget;
    float aboveA[6];              // the second's move of the projection, in room units
    C3D_Mtx aboveCull;            // the cull view holding both views (quadOutsideView)
    C3D_Mtx aboveProj;            // the game's projection the move is for (dpAboveMove; a new one moves it again)
    uint32_t aboveMiss, aboveDraws; // a second draw not made (the group kind refuses by name), batches drawn twice
    // PANEL_WIDE (dpWide): the frame placed a put on the top panel's side columns, so its present shows them; a test
    // (settings drawpath_wide = 0) refuses every such piece instead, as before. Counts since the last line: moves
    // drawn with side columns, their side puts, and frames whose present showed them (the others skip it).
    bool marginDrawn, marginOff;
    uint32_t marginPieces, marginPuts, marginFrames;
    uint32_t drawCans; // multi-piece move preflight failures, before camera clip recovery
    uint32_t alls, allsNarrow; // drawpath_volume_all: viewports sent under the wider volume, and not, since the start
    uint32_t cutEmpty;         // DP_CUT_EMPTY since the start: placed draws the game's moved scissor left no pixel of
    uint32_t cutSaid, cutSeen, cutFrames; // DP_CUT_EMPTY: the count last said in all, at the last frame's start; frames unsaid
    uint32_t hazards[DP_HAZARDS];
    uint32_t kinds[DP_KINDS]; // pieces drawn, by DP_*
    uint32_t logged;
    uint32_t refusal; // the frame's first refusal (dpRefuse; a run lost at its end: dpEndFrame), 0 none
    bool answered;    // a piece's answer carried a refusal to the producer in this frame (dpPiece)
    // The last frame presented whole (CtrDrawpath_present): its game frame (the runner's frameCount + 1; 0 none, or a
    // present since that was not this backend's) and whether that present showed the side columns.
    uint32_t shownGame;
    bool shownMargin;
    // (Last: a test's, and the fields above keep offsets one load reaches.)
    CtrPlacePiece movesList[DP_LIST]; // drawpath_movesoff: the pieces of the draw between the brackets
    uint32_t off[DP_OFFS]; // counts: draws the listing refused, by DP_OFF_* (DP_OFF_MEET: two puts on one panel whose clips intersect)
#ifdef CTRPORT_TWOCAM
    // Two cameras (ctr_drawpath_twocam.inc): the frame's cameras and their puts, the mask whose set is in force and
    // the `sets` count it was opened at, the frame's counts, and an installed custom set (H3; tcCustomN 0: none).
    // Each camera has two puts: tcPut, dpWhereAt's for a draw of no known ink (the projection carries the move where
    // the clip passes the moved view), and tcPutIn, its put for a draw whose ink ends inside the moved view (the
    // viewport's corner); tcDual: the cameras whose two differ, tcView their dpOutOf sums; tcIn: the cameras of the set
    // in force that have their tcPutIn.
    bool tcOn, tcBuilt;
    uint8_t tcMask, tcCount, tcRefused, tcCustomN, tcDual, tcIn;
    uint32_t tcSets, tcOpens;
    TwoCamCamera tcCam[TWOCAM_MAX], tcCustom[TWOCAM_MAX];
    DpPut tcPut[TWOCAM_MAX], tcPutIn[TWOCAM_MAX];
    float tcView[TWOCAM_MAX][8];
#endif
};
// In late .bss (late_reserve.ld's .bss_drawpath), not ctr_renderer.o's .bss: a path build then keeps the size and
// every offset of the release build's .bss (relrecipe's release-recipe path build, S5, refused the 4 B there).
static DpState* dpState __attribute__((section(".bss_drawpath,\"aw\",%nobits @")));

static DP_CODE DpState* dpGet(void) {
    if (dpState == nullptr) {
        dpState = (DpState*) calloc(1, sizeof(DpState));
        if (dpState != nullptr) {
            dpState->blendForm = 1;
            dpState->defer = true;
            dpState->seamOnce = true;
        }
    }
    return dpState;
}

#ifdef CTRPORT_TWOCAM
static DpState* dpTwocamFrameState(void);
static void dpTwocamRetireSet(CtrRenderer* r, DpState* d);
#endif

// How a piece was placed: not placed, the viewport's corner alone, the corner and a part of a pixel by the projection,
// the whole move by the projection, a fill's (no move), a transform by the projection,
// a target of the kind's own, the whole move cut at the moved view (dpWholeIn: the corner inside it, the projection
// outside, a set of two). With DP_HOW_WIDE: under the wider volume. With DP_HOW_SET: as one of a set (stage 1b:
// the call was made once, at the set's first piece, for all of them).
enum { DP_HOW_NONE, DP_HOW_CORNER, DP_HOW_PART, DP_HOW_WHOLE, DP_HOW_FILL, DP_HOW_M, DP_HOW_ON, DP_HOW_IN, DP_HOW_WIDE = 0x10, DP_HOW_SET = 0x20 };

static const float dpNone[6] = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };

// The game's projection times a 2D transform of the room (x' = a0 x + a2 y + a4, y' = a1 x + a3 y + a5).
static DP_CODE void dpApply(C3D_Mtx* m, const float* a) {
    bool turn = a[0] != 1.0f || a[1] != 0.0f || a[2] != 0.0f || a[3] != 1.0f;
    for (int32_t i = 0; 4 > i; i++) {
        float x = m->r[i].x, y = m->r[i].y;
        m->r[i].w += x * a[4] + y * a[5];
        if (turn) {
            m->r[i].x = x * a[0] + y * a[1];
            m->r[i].y = x * a[2] + y * a[3];
        }
    }
}

// What the projection carries of a placement: the game's projection times `a` for the draws from here on (dpNone:
// as it was). The projection itself is changed, the game's kept aside, and never taken back once the game has set
// another (the existing route's own way: CtrRenderer_bs47Shift). False: the renderer is not drawing with the game's
// projection, and a transform was asked.
// (The same bits, a word at a time: this runs for every piece, and the library's compare is a call and a byte loop.)
static inline bool dpSame(const void* p, const void* q, uint32_t words) {
    for (uint32_t i = 0; words > i; i++) {
        uint32_t x, y;
        memcpy(&x, (const char*) p + 4u * i, 4);
        memcpy(&y, (const char*) q + 4u * i, 4);
        if (x != y) return false;
    }
    return true;
}
// The game's projection sent again after a bind (the renderer's way at every bind). With stage 1b on, when the words
// are the ones the context holds and has already sent, nothing is due: the batch that follows can be a packet.
static DP_CODE void dpProjection(CtrRenderer* r, const DpState* d) {
    if (!r->gameProjection) return;
    C3D_FVec was[4];
    bool sent = d->defer;
    for (int32_t i = 0; 4 > i; i++) {
        if (C3D_FVUnifDirty[GPU_VERTEX_SHADER][r->projectionLoc + i]) sent = false;
        was[i] = C3D_FVUnif[GPU_VERTEX_SHADER][r->projectionLoc + i];
    }
    uploadProjection(r, &r->projection);
    if (!sent || !dpSame(was, &C3D_FVUnif[GPU_VERTEX_SHADER][r->projectionLoc], 16)) return;
    for (int32_t i = 0; 4 > i; i++) C3D_FVUnifDirty[GPU_VERTEX_SHADER][r->projectionLoc + i] = false;
}

static DP_CODE bool dpShift(CtrRenderer* r, DpState* d, const float* a) {
    bool was = d->moved, want = !dpSame(a, dpNone, 6);
    if (!was && !want) return true;
    bool on = was && dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u);
    if (want && (!r->inFrame || !r->gameProjection)) return false;
    if (on && dpSame(a, d->a, 6)) return true;
    d->moved = false;
    if (!on && !want) return true;
    flushBatch(r);
    if (on) r->projection = d->base;
    if (want) {
        d->base = r->projection;
        dpApply(&r->projection, a);
        d->shifted = r->projection;
        memcpy(d->a, a, sizeof(d->a));
        d->moved = true;
    }
    if (r->inFrame && r->gameProjection) uploadProjection(r, &r->projection);
    return true;
}

// The projection the pixel grid reads (updateGridMap): the game's own, also while the renderer's is the game's times a
// move dpShift put on. The grid is worked out again at every projection upload, and an upload inside a placement
// (applyAllState after a split, a renderer draw of its own projection, a viewport change) would otherwise rebuild it
// from the moved one, whose offset is not exact, and a quad Original leaves on the grid would move by those last bits
// (reproduced by a grid fixture). This is not why the shot sprite's vertices are 2^-15 off: they are with this in
// too, and the rebuild never counted; it fixes the fixture's mechanism. When the game has set a projection of its
// own since, the renderer's is the game's.
// Named and counted where it is not dpPlace's own: the case the moved projection's grid got wrong (the 1st, 2nd,
// 4th, ... with the upload's caller, an address in the build's ELF).
DP_CODE const C3D_Mtx* CtrDrawpath_gridProjection(const CtrRenderer* r) {
    DpState* d = dpState;
    if (d == nullptr || !d->moved || !dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u)) return &r->projection;
    if (d->gridOwn) return &d->base;
    uint32_t n = ++d->gridKept;
    if ((n & (n - 1u)) == 0)
        logInfo("drawpath: the pixel grid worked out again under a carried move, from the game's projection (%u so far, frame %d), "
                "after a projection upload asked from %p (expected)\n",
                (unsigned) n, r->base.runner != nullptr ? (int) r->base.runner->frameCount : -1, d->uploadFrom);
    return &d->base;
}

// Whether the renderer's projection is the game's times a move dpShift put on that ctr_renderer.c's PC raster
// (gridPcLattice) can't follow. The grid map is then the game's (CtrDrawpath_gridProjection) while the GPU draws the
// move, and the raster puts edges between the points the bound surface keeps (one per texel: 1 << shift surface
// pixels). A move of whole texels takes those points to points and the edges stay between them; a part of a texel
// (Split's 40.5 target pixels: 81 surface pixels at half resolution) or a turn moves the GPU's samples off them, and the
// draw keeps the game's edges. Whole to within 2^-10 of a surface pixel, as dpSmartView.
__attribute__((noinline, noipa, section(".text_r16rect"))) bool CtrDrawpath_offLattice(const CtrRenderer* r) {
    DpState* d = dpState;
    if (d == nullptr || !d->moved || !dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u)) return false;
    if (!dpSame(d->a, dpNone, 4)) return true;
    const C3D_Mtx* m = &d->base;
    float texel = (float) (1 << r->surfaces[r->boundSurface].shift);
    float sx = (m->r[0].x * d->a[4] + m->r[0].y * d->a[5]) * 0.5f * (float) r->viewport.w / texel;
    float sy = (m->r[1].x * d->a[4] + m->r[1].y * d->a[5]) * 0.5f * (float) r->viewport.h / texel;
    return fabsf(sx - roundf(sx)) * texel >= 0x1p-10f || fabsf(sy - roundf(sy)) * texel >= 0x1p-10f;
}

// The projection smart smoothing's emitters map a quad to surface pixels with (smartEmitAveraged, thinruleSharp), also
// while the renderer's is the game's times a move dpShift put on. They map the quad's corners to surface pixels, round
// there, and map the rounded edges back to drawing units. Through the moved projection the way back goes through
// surface rows a few hundred pixels away, where a float's last bit is 2^-15, so an edge Original puts at -10.5 comes
// back at -10.5 - 2^-15. An edge on a pixel centre then covers a different row (as in blt_dummyshot). A move
// of whole surface pixels (to 2^-10) changes no rounding, so there the game's own projection gives Original's
// vertices, and the moved projection on the GPU puts them where the move says. A part of a pixel is the game's
// too: the vertices stay Original's in room units and the GPU alone places them, as every other
// piece is placed; through the moved projection the emitter rounded its spans on the moved grid, so their edges in
// room units were not Original's (counted, smartPart, as it is no whole-pixel move). A turn is the moved projection's:
// the emitters take only upright quads.
// Which: &r->projection with no move or under a turn, the game's under a whole-pixel move, nullptr under a part of a
// pixel (*sx, *sy: the move in surface pixels), for which the two callers below take the game's.
static DP_CODE const C3D_Mtx* dpSmartView(const CtrRenderer* r, float* sx, float* sy) {
    DpState* d = dpState;
    if (d == nullptr || !d->moved || !dpSame(d->a, dpNone, 4)) return &r->projection;
    if (!dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u)) return &r->projection;
    const C3D_Mtx* m = &d->base;
    *sx = (m->r[0].x * d->a[4] + m->r[0].y * d->a[5]) * 0.5f * (float) r->viewport.w;
    *sy = (m->r[1].x * d->a[4] + m->r[1].y * d->a[5]) * 0.5f * (float) r->viewport.h;
    // Whole pixels to within this arithmetic's last bits (2/480 is not a binary32: a move of 196 rows is 196.00002).
    if (fabsf(*sx - roundf(*sx)) < 0x1p-10f && fabsf(*sy - roundf(*sy)) < 0x1p-10f) return m;
    return nullptr;
}

DP_CODE const C3D_Mtx* CtrDrawpath_smartProjection(const CtrRenderer* r) {
    float sx = 0.0f, sy = 0.0f;
    const C3D_Mtx* m = dpSmartView(r, &sx, &sy);
    if (m != nullptr) return m;
    uint32_t n = ++dpState->smartPart;
    if ((n & (n - 1u)) == 0)
        logInfo("drawpath: smart smoothing under a move of a part of a pixel (%.9g, %.9g surface pixels): from the "
                "game's projection, placed by the GPU (%u so far, frame %d; expected)\n", (double) sx, (double) sy, (unsigned) n,
                r->base.runner != nullptr ? (int) r->base.runner->frameCount : -1);
    return &dpState->base;
}

// The same for a copy of smartEmitAveraged's arithmetic that plans a draw ahead (asgorelong's aslPlan), uncounted: the
// projection the full path above maps through, so the plan's vertices are the full path's under every move (without
// this, Asgore's planned flames under a carried move came back 2^-15 off where the full path puts them: the drift
// guard's case). Never nullptr (aslPlan's UTA_NO(15) is not reached).
DP_CODE const C3D_Mtx* CtrDrawpath_smartPlanProjection(const CtrRenderer* r) {
    float sx, sy;
    const C3D_Mtx* m = dpSmartView(r, &sx, &sy);
    return m != nullptr ? m : &dpState->base;
}

// The game's projection while the renderer's is the game's times a carried move (or turn), for CPU arithmetic that
// maps room units to surface pixels and back and must give Original's room-space edges: z_utqa_rectOutline's snap
// among them. The GPU still draws through the moved one. Otherwise the renderer's.
DP_CODE const C3D_Mtx* CtrDrawpath_gameProjection(const CtrRenderer* r) {
    DpState* d = dpState;
    if (d == nullptr || !d->moved || !dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u)) return &r->projection;
    return &d->base;
}

// Where a projection upload was asked from, for the line above.
DP_CODE void CtrDrawpath_uploaded(const void* from) {
    if (dpState != nullptr) dpState->uploadFrom = from;
}

// ===[ Projection packets: the move of a set of one ]===

// Whether a moved put's rows are the ones uploadProjection gives under a packet's conditions (dpCanonWhy's view).
static DP_CODE bool dpProjOk(CtrRenderer* r, const DpState* d) {
    return r->inFrame && r->gameProjection && !drawingBothEyes(r) && r->edgeCut.live && r->edgeCut.ax == 1.0f && r->edgeCut.ay == 1.0f &&
           1 >= d->vol && boundWindow(r) == nullptr;
}

// The rows the context would send for the game's projection times a move: uploadProjection's own arithmetic, asked
// of it with the renderer's and the context's state put back after (nothing is sent, and nothing is left due).
static DP_CODE void dpProjWords(CtrRenderer* r, const float* a, uint32_t* out) {
    C3D_FVec* rows = &C3D_FVUnif[GPU_VERTEX_SHADER][r->projectionLoc];
    bool* due = &C3D_FVUnifDirty[GPU_VERTEX_SHADER][r->projectionLoc];
    C3D_FVec was[4];
    uint32_t dueWas;
    memcpy(was, rows, sizeof(was));
    memcpy(&dueWas, due, 4);
    C3D_Mtx game = r->projection;
    __typeof__(r->gridMap.surface) grid = r->gridMap.surface;
    dpApply(&r->projection, a);
    uploadProjection(r, &r->projection);
    memcpy(out, rows, 64);
    r->projection = game;
    r->gridMap.surface = grid;
    memcpy(rows, was, sizeof(was));
    memcpy(due, &dueWas, 4);
}

// The kept projection of the game's (the renderer's now) times a move: its place in `proj`, plus 1. A new one takes
// the ring's next place but none in `keep` (a bit a place): those hold the rows of the set's puts found before it,
// which its packets read by place (setProj), so taking one would draw that put under this one's rows (G81's blast
// row: the main put under its right side's, 40 columns left, its pixels at 351-359 lost).
// Before the last lookup at most DP_SET - 1 slots are pinned, even at the lab camera cap.
_Static_assert(DP_PROJS >= DP_SET && DP_PROJS <= 32u, "one projection slot and keep bit per distinct put");
static DP_CODE uint32_t dpProjFind(CtrRenderer* r, DpState* d, const float* a, uint32_t keep) {
    uint32_t ax, ay;
    memcpy(&ax, &a[4], 4);
    memcpy(&ay, &a[5], 4);
    if (d->projN != 0 && !dpSame(&d->projBase, &r->projection, sizeof(C3D_Mtx) / 4u)) d->projN = 0;
    for (uint32_t i = 0; d->projN > i; i++)
        if (d->proj[i].a[0] == ax && d->proj[i].a[1] == ay) return i + 1u;
    if (d->projN == 0) d->projBase = r->projection;
    uint32_t i = d->projN;
    if (DP_PROJS > i)
        d->projN++;
    else {
        do {
            i = d->projAt++ % DP_PROJS;
        } while ((keep & (1u << i)) != 0);
    }
    if (++d->projSerial == 0) d->projSerial = 1;
    d->proj[i].id = d->projSerial;
    d->proj[i].a[0] = ax;
    d->proj[i].a[1] = ay;
    d->inWords = true;
    dpProjWords(r, a, d->proj[i].w);
    d->inWords = false;
    d->projMade++;
    return i + 1u;
}

// The moved set's cull view taken off: the view tests cull against the renderer's projection again. Nothing was
// moved in the renderer and nothing sent, so there is nothing else to put back.
static DP_CODE void dpSetUnshift(CtrRenderer* r, DpState* d) {
    if (!d->movedSet) return;
    d->movedSet = d->projDue = false;
    r->cullView = &r->projection;
}

// The moved set's rows for the packets, by the game's projection as it is now: a put's own where the projection
// carries its move, the context's for a put the viewport's corner moves alone. A set whose rows cannot be worked
// out now has its batches drawn the immediate way.
static DP_CODE void dpSetRows2(CtrRenderer* r, DpState* d, bool ok) {
    // (A move's a[4] and a[5] are never -0: x - x is +0.)
    uint32_t keep = 0; // (the places this set's puts hold: dpProjFind takes none of them for a later put)
    for (uint32_t i = 0; d->cullN > i; i++) {
        const float* a = d->cullA[i];
        d->setProj[i] = ok && (a[4] != 0.0f || a[5] != 0.0f) ? (uint8_t) dpProjFind(r, d, a, keep) : 0;
        if (d->setProj[i] != 0) keep |= 1u << (d->setProj[i] - 1u);
    }
}
static DP_CODE void dpSetRows(CtrRenderer* r, DpState* d) {
    bool ok = !d->setImmediate && dpProjOk(r, d);
    d->setSlow = !ok;
    if (__builtin_expect(d->cullN > 1, 0)) dpSetRows2(r, d, ok);
    else d->setProj[0] = ok ? (uint8_t) dpProjFind(r, d, d->cullA[0], 0) : 0; // (a set of one: a move by the projection)
    d->projDue = false;
}

// The moved set's cull view, from cullBase. One put: the game's projection times its move. Several (each a move
// alone, so rows 0 and 1 of their views differ in w alone, and with row 3 free of x, y and z their w is the same):
// rows 0 and 1 scaled so the clip box holds every put's view box, axis by axis. A quad is dropped only when every
// corner is past one edge of that box, so past that edge for every put: a quad any put shows is kept. One that none
// shows but the box holds (between them) costs its vertices only: each put's own clip drops it on the GPU. (A part of
// a millionth wider, for the rounding.) A projection where that cannot be bounded keeps every quad.
// (Several: two on two panels, or a whole move cut at its view (dpWholeIn: the corner's view and the projection's)
// with another put beside it, as G255's strips, whose bottom move dpWholeIn leaves whole: three views.)
static inline __attribute__((always_inline)) void dpCullOf(DpState* d) {
    d->cull = d->cullBase;
    dpApply(&d->cull, d->cullA[0]);
    if (2 > d->cullN) return;
    float w = d->cull.r[3].w, lo[2] = { d->cull.r[0].w, d->cull.r[1].w }, hi[2] = { lo[0], lo[1] };
    bool bound = d->cullBase.r[3].x == 0.0f && d->cullBase.r[3].y == 0.0f && d->cullBase.r[3].z == 0.0f && w > 0.0f && dpSame(d->cullA[0], dpNone, 4);
    for (uint32_t k = 1; bound && d->cullN > k; k++) {
        C3D_Mtx b = d->cullBase;
        dpApply(&b, d->cullA[k]);
        bound = w == b.r[3].w && dpSame(d->cullA[k], dpNone, 4);
        for (int32_t i = 0; 2 > i; i++) {
            if (lo[i] > b.r[i].w) lo[i] = b.r[i].w;
            if (b.r[i].w > hi[i]) hi[i] = b.r[i].w;
        }
    }
    if (!bound) {
        memset(&d->cull, 0, sizeof(d->cull));
        d->cull.r[3].w = 1.0f;
        d->cullAll++;
        return;
    }
    for (int32_t i = 0; 2 > i; i++) {
        float f = w / ((w + (hi[i] - lo[i]) * 0.5f) * 1.000001f);
        d->cull.r[i].x *= f;
        d->cull.r[i].y *= f;
        d->cull.r[i].z *= f;
        d->cull.r[i].w = (lo[i] + hi[i]) * 0.5f * f;
    }
}

// The set in force is a moved one: one put, or several (dpBeginDraw's listing: on two panels, or a whole move cut at
// its view beside another), at least one of them a move by the projection. The renderer's projection stays the
// game's, so every vertex is made as Original makes it; the view tests cull against the cull view (dpCullOf), and
// each put's packets carry its own rows.
static DP_CODE void dpSetShift2(CtrRenderer* r, DpState* d) {
    bool same = d->movedSet && !d->projDue && d->cullN == d->setN && dpSame(&d->cullBase, &r->projection, sizeof(C3D_Mtx) / 4u);
    for (uint32_t i = 0; same && d->setN > i; i++) same = dpSame(&d->set[i].a[4], &d->cullA[i][4], 2);
    if (same) return;
    for (uint32_t i = 0; d->setN > i; i++) memcpy(d->cullA[i], d->set[i].a, sizeof(d->cullA[i]));
    d->cullN = d->setN;
    dpSetRows(r, d);
    d->cullBase = r->projection;
    dpCullOf(d);
    d->movedSet = true;
    r->cullView = &d->cull;
    d->culls++;
}
static DP_CODE void dpSetShift(CtrRenderer* r, DpState* d) {
    // (The pixel grid is worked out here where it is not the bound surface's, as before the cull view: the paths
    // that ask for a grid already worked out stay on. It reads the renderer's projection, the game's.)
    if (r->gridMap.surface != r->boundSurface) updateGridMap(r);
    if (__builtin_expect(d->setN > 1, 0)) {
        dpSetShift2(r, d);
        return;
    }
    if (d->movedSet && !d->projDue && d->cullN == 1 && dpSame(&d->set[0].a[4], &d->cullA[0][4], 2) && dpSame(&d->cullBase, &r->projection, sizeof(C3D_Mtx) / 4u))
        return;
    memcpy(d->cullA[0], d->set[0].a, sizeof(d->cullA[0]));
    d->cullN = 1;
    dpSetRows(r, d);
    d->cullBase = r->projection;
    d->cull = r->projection;
    dpApply(&d->cull, d->cullA[0]);
    d->movedSet = true;
    r->cullView = &d->cull;
    d->culls++;
}

// The placement taken off (ctr_drawpath_emit.h): what is batched is drawn under it, then the target the route
// believes is bound and the game's own viewport and scissor.
// The blend rule (ctr_drawpath_emit.h; docs/3ds-hardware-2.md, the stray ember pixel): no blend word straight after
// a draw, anywhere in the frame. The renderer has two writers that put one there when citro3d's state is clean:
// its own blend state (setBlendFunc) and the game's blend change taken early (the eager set, where only the blend
// word changed). At every piece, and before this backend moves the viewport, binds or flushes, a blend word at the
// command buffer's end is taken back out and citro3d is told its effect words are due (its C3DiF_Effect, which
// holds the blend word: the context already has the new value), so the same word is written with the next draw's
// state. What this does not reach (a word one of the two writers puts after a draw inside one call of the game, the
// renderer's own blend changes around a smoothed draw, and a word that another state word follows before the next
// piece) has the word the GPU held written first (setBlendFunc, which asks CtrDrawpath_blendHeld for it).
static DP_CODE void dpBlendGuard(CtrRenderer* r, DpState* d) {
    uint32_t at = r->citroBlendAt;
    if (d->blendOff || at == 0 || gpuCmdBuf == nullptr || 2 > gpuCmdBufOffset) return;
    if (gpuCmdBuf[gpuCmdBufOffset - 1] != (GPUREG_BLEND_FUNC | 0xF0000u) || gpuCmdBuf[gpuCmdBufOffset - 2] != CITRO_WORD(at)) return;
    bool noted = d->noteBuf == gpuCmdBuf && d->noteAt == gpuCmdBufOffset && d->noteN != 0 && gpuCmdBufOffset >= 2u * d->noteN;
    for (uint32_t k = 1; noted && d->noteN > k; k++)
        if (gpuCmdBuf[gpuCmdBufOffset - 2u * k - 1u] != (GPUREG_BLEND_FUNC | 0xF0000u)) noted = false;
    gpuCmdBufOffset -= noted ? 2u * d->noteN : 2u;
    if (noted) {
        d->gpuBlend = d->blendWas;
        d->gpuBlendOk = d->blendWasOk;
        if (d->noteDraw) {
            d->stays[d->noteBy]--;
            if (d->staysFrame != 0) d->staysFrame--;
            d->taken++;
        }
        d->noteBuf = nullptr;
    } else {
        d->gpuBlendOk = false;
    }
    // Under a set the next packet of the command buffer's writes the word after its texture words (dpPacket); a draw
    // through citro3d first is told there (the context update's wrap).
    if (d->setOn) d->stream[0].blendValid = false;
    else CITRO_FLAGS |= DP_C3D_EFFECT;
    d->blends++;
}

// The coverage rule's mode (DP_ON_COVERAGE, DP_ON_INK, or 0), set with nothing batched. While it is on, no draw takes
// the renderer's own shortcuts (texOnlyDraws, citroCleanValid: what the drawpath_slow arm turns off), so every draw
// and every blend change goes through citro3d, and CtrDrawpath_draw sees each draw. Off: the shortcuts as they were,
// and when the GPU holds a word the rule made, citro3d's effect is due again, so the renderer's own word is sent with
// the next draw's state (never after a draw).
static DP_CODE void dpCover(CtrRenderer* r, DpState* d, uint32_t mode) {
    if (d->cover == mode) return;
    if (d->cover == 0) d->texWas = r->texOnlyDraws;
    d->cover = (uint8_t) mode;
    if (mode != 0) {
        r->texOnlyDraws = r->citroCleanValid = false;
        return;
    }
    r->texOnlyDraws = d->texWas;
    if (d->coverKnown && r->citroBlendAt != 0 && d->coverHw != CITRO_WORD(r->citroBlendAt)) CITRO_FLAGS |= 1u << 4;
    d->coverKnown = false;
}

// R1-R3 (ctr_drawpath_emit.h, DP_ON_COVERAGE) on a GPUREG_BLEND_FUNC word: true, and the word to draw with in *out;
// false, no rule (the word is drawn as it is, and counted).
static DP_CODE bool dpCoverWord(uint32_t w, uint32_t mode, uint32_t* out) {
    uint32_t ceq = w & 7u, aeq = (w >> 8) & 7u, sc = (w >> 16) & 15u, dc = (w >> 20) & 15u, sa, da;
    *out = w;
    if (ceq != GPU_BLEND_ADD || aeq != GPU_BLEND_ADD) return false;
    bool src = sc == GPU_SRC_ALPHA || sc == GPU_ONE;
    if (src && dc == GPU_ONE_MINUS_SRC_ALPHA) {
        sa = GPU_ONE;
        da = GPU_ONE_MINUS_SRC_ALPHA;
    } else if ((src || sc == GPU_ZERO) && dc == GPU_ONE) {
        sa = GPU_ZERO;
        da = GPU_ONE;
    } else {
        return false;
    }
    if ((mode & DP_ON_INK) != 0) sc = GPU_ZERO;
    *out = (w & 0xFFFFu) | sc << 16 | dc << 20 | sa << 24 | da << 28;
    return true;
}

// drawRange's hook (ctr_renderer.c, every draw the renderer sends through citro3d): before the draw (`before`), under
// a placement with the coverage rule on the kind's target, citro3d's blend word is the rule's for the renderer's
// word, sent with this draw's state when the GPU does not hold it already; after the draw, the renderer's word is put
// back in citro3d's context (nothing is written: the GPU keeps the rule's until a draw sends another).
void CtrDrawpath_draw(CtrRenderer* r, bool before);
DP_CODE void CtrDrawpath_draw(CtrRenderer* r, bool before) {
    DpState* d = dpState;
    uint32_t at = r->citroBlendAt;
    if (d == nullptr || d->cover == 0 || !d->placed || r->boundTarget != d->target || at == 0) return;
    if (!before) {
        if (CITRO_WORD(at) == d->coverNew) CITRO_WORD(at) = d->coverWas;
        return;
    }
    uint32_t w = CITRO_WORD(at), n;
    if (!dpCoverWord(w, d->cover, &n)) d->coverBad++;
    d->covered++;
    uint32_t hw = d->coverKnown ? d->coverHw : w;
    if ((CITRO_FLAGS & (1u << 4)) == 0 && hw != n) CITRO_FLAGS |= 1u << 4;
    CITRO_WORD(at) = n;
    d->coverWas = w;
    d->coverNew = n;
    d->coverHw = n;
    d->coverKnown = true;
}

static void dpSetOff(CtrRenderer* r, DpState* d);

// The above-row pass taken off: the cull view back to the renderer's projection.
static DP_CODE void dpAboveOff(CtrRenderer* r, DpState* d) {
    d->above = false;
    if (r->cullView == &d->aboveCull) r->cullView = &r->projection;
}

// The cull view of the two draws (dpCullOf's arithmetic for two moves of one view): the game's projection, and it
// moved by `a1`. A projection where that cannot be bounded keeps every quad.
static DP_CODE void dpAboveCullOf(DpState* d, const C3D_Mtx* base, const float* a1) {
    C3D_Mtx c = *base, b = *base;
    dpApply(&b, a1);
    float w = c.r[3].w;
    if (base->r[3].x != 0.0f || base->r[3].y != 0.0f || base->r[3].z != 0.0f || !(w > 0.0f) || w != b.r[3].w) {
        memset(&c, 0, sizeof(c));
        c.r[3].w = 1.0f;
    } else {
        for (int32_t i = 0; 2 > i; i++) {
            float o0 = c.r[i].w, o1 = b.r[i].w, f = w / ((w + fabsf(o0 - o1) * 0.5f) * 1.000001f);
            c.r[i].x *= f;
            c.r[i].y *= f;
            c.r[i].z *= f;
            c.r[i].w = (o0 + o1) * 0.5f * f;
        }
    }
    d->aboveCull = c;
}

static DP_CODE void dpLeave(CtrRenderer* r, DpState* d) {
    if (d->setOn && !d->inBatch) dpSetOff(r, d);
    if (!d->placed) return;
    flushBatch(r);
    if (d->above) dpAboveOff(r, d);
    dpCover(r, d, 0);
    dpBlendGuard(r, d);
    dpShift(r, d, dpNone);
    if (d->nearest) {
        r->filterOverride = d->filterWas;
        r->smart.active = d->smartWas;
        d->nearest = false;
    }
    d->cutOn = false;
    d->placed = false;
    d->left++;
    Runner* runner = r->base.runner;
    if (!r->inFrame || runner == nullptr || r->boundTarget == nullptr || r->boundSurface != runner->applicationSurfaceId) return;
    CtrSurface* s = getSurface(r, r->boundSurface);
    if (s == nullptr || s->target == nullptr) return;
    if (r->boundTarget != s->target) {
        r->boundTarget = s->target;
        r->boundTargetDrawn = true;
        r->clearedTarget = nullptr;
        C3D_FrameDrawOn(s->target);
        d->binds++;
        applyViewport(r);
        dpProjection(r, d);
    } else {
        applyViewport(r);
    }
}

static DP_CODE uint32_t dpRefuse(CtrRenderer* r, DpState* d, uint32_t why) {
    dpLeave(r, d);
    d->mine = false;
    d->refusals++;
    if (d->refusal == 0) d->refusal = why;
    return why;
}

// applyEyeViewport's hook: with a placement in force on the bound target, the viewport's corner moved and the
// scissor cut to the piece's clip inside the game's own scissor (moved with the picture). v and s are the game's,
// in target pixels, y down. True: sent here.
//
// The game's own scissor is one the game asked for. The renderer also keeps every view's port in the same fields
// (setViewport: the scissor is the viewport), and that one is not the game's: a composer piece is the call's
// geometry cut by its clip alone, never by the PC view, and cutting to the moved port would lose what the whole-move
// way is for (an extend's copies beside the view, a lifted box's ink under the view's last row). So a scissor equal
// to the viewport, in the renderer's own fields, is left out.
//
// The wider volume (a test: settings drawpath_volume = 2 or 4). The PICA cuts at the projection's volume before the
// viewport, so a corner move alone shows nothing the PC view does not hold. With the key, a moved piece's viewport
// is that many times the view each way about the view's centre and the projection is scaled down by as much
// (CtrDrawpath_volume): every vertex lands where it landed, and the volume holds the ink beside the view, which the
// scissor then cuts to the clip. Whether the pixels are then still Original's is the hardware's to say (a power of
// two scales exactly; the sum with the larger half size has fewer bits below the point). drawpath_volume_all = 2 or 4:
// every draw on the application image is drawn that way, placed or not, so that Original with the key against
// Original without it asks that question alone.
// The game's own scissor on the application image's target (false: none, or the view's own port), in target pixels.
static DP_CODE bool dpGameScissor(const CtrRenderer* r, bool scissor, CtrRect s, CtrRect* out) {
    BsGpu* g = bsGpu;
    CtrRect game = r->scissor;
    if (g != nullptr && g->clip17) {
        // The route's band cut holds the scissor fields: the game's own are kept beside it (surface pixels).
        scissor = g->clipWasOn17;
        s = game = g->clipWas17;
        int32_t sx1 = (s.x + s.w + 1) >> 1, sy1 = (s.y + s.h + 1) >> 1;
        s.x >>= 1;
        s.y >>= 1;
        s.w = sx1 - s.x;
        s.h = sy1 - s.y;
    }
    *out = s;
    return scissor && !(game.x == r->viewport.x && game.y == r->viewport.y && game.w == r->viewport.w && game.h == r->viewport.h);
}

// The blend word the GPU holds, for setBlendFunc to repeat before a changed one: *held (citro3d's word) as it is,
// but after dpBlendGuard took a word out under a set, the word from before it. False: not known, and the setter
// writes a framebuffer flush in its place.
bool CtrDrawpath_blendHeld(uint32_t* held);
DP_CODE bool CtrDrawpath_blendHeld(uint32_t* held) {
    const DpState* d = dpState;
    if (d == nullptr || d->stream[0].blendValid) return true;
    *held = d->gpuBlend;
    return d->gpuBlendOk;
}

// The renderer's two direct writers of a blend word call this straight after the word (by: 1 its own blend state,
// 2 the game's blend set taken early; words: 2 with the held word before it, else 1). The word is the GPU's from
// here; one that follows a draw's last word is counted, and stays counted unless dpBlendGuard takes it out: with the
// backend drawing, those are the words another state word followed before the next piece; with the existing renderer
// drawing (either layout), all of them.
void CtrDrawpath_blendNote(CtrRenderer* r, uint32_t by, uint32_t words);
DP_CODE void CtrDrawpath_blendNote(CtrRenderer* r, uint32_t by, uint32_t words) {
    DpState* d = dpState;
    if (d == nullptr) return;
    d->renderer = r;
    // A word straight after the one noted last (the blend set and set back with nothing drawn between) is one run
    // with it: the guard takes the whole run out, and what was before it is the run's first word's.
    if (d->noteBuf == gpuCmdBuf && d->noteAt + 2u * words == gpuCmdBufOffset && d->noteN != 0 && 255u > d->noteN) {
        d->noteN += words;
    } else {
        d->noteN = words;
        d->blendWas = d->gpuBlend;
        d->blendWasOk = d->gpuBlendOk;
        d->noteBy = (uint8_t) by;
        // A draw's last word, as the renderer and citro3d write it: of vertices in order, of indexed ones.
        uint32_t tail = gpuCmdBufOffset > 2u * words ? gpuCmdBuf[gpuCmdBufOffset - 2u * words - 1u] : 0;
        d->noteDraw = tail == (GPUREG_VTX_FUNC | 0xF0000u) || tail == (GPUREG_PRIMITIVE_CONFIG | 0x80000u);
        if (d->noteDraw) {
            d->stays[by]++;
            d->staysFrame++;
        }
    }
    d->gpuBlend = gpuCmdBuf[gpuCmdBufOffset - 2];
    d->gpuBlendOk = true;
    d->noteBuf = gpuCmdBuf;
    d->noteAt = gpuCmdBufOffset;
}

static DP_CODE void dpCountFrame(CtrRenderer* r, DpState* d) {
    d->countFrame = (uint32_t) r->frame;
    if (d->staysFrame > d->staysMost) d->staysMost = d->staysFrame;
    d->staysFrame = 0;
    // DP_CUT_EMPTY's whole count, past its power-of-two notices: said in all when a frame adds none after
    // frames that did, or every 256 frames while they go on. The scanner (fallscan) takes the larger of the notices and this.
    if (d->cutEmpty != d->cutSaid && (d->cutEmpty == d->cutSeen || ++d->cutFrames >= 256u)) {
        logInfo("drawpath: DP_CUT_EMPTY %u in all: placed pieces whose scissor was empty, said when a frame adds none or every 256 frames (frame %d)\n",
                (unsigned) d->cutEmpty, r->base.runner != nullptr ? (int) r->base.runner->frameCount : -1);
        d->cutSaid = d->cutEmpty;
        d->cutFrames = 0;
    }
    d->cutSeen = d->cutEmpty;
    d->countFrames++;
    if (!d->blendCount || 256u > d->countFrames) return;
    logInfo("drawpath: blend words: %u frames (%u drawn by the draw path): %u of the renderer's blend state and %u of the game's blend set taken early stayed straight after a draw (%u in a frame at most), %u more were taken out by the guard; packets wrote %u alone, %u after the old word, %u after a flush\n",
            (unsigned) d->countFrames, (unsigned) d->countLive, (unsigned) d->stays[1], (unsigned) d->stays[2], (unsigned) d->staysMost, (unsigned) d->taken,
            (unsigned) d->blendPuts[0], (unsigned) d->blendPuts[1], (unsigned) d->blendPuts[2]);
    logInfo("drawpath: blend words in the command lists: %u draws; after a draw, the first framebuffer-block write was a blend word that changed the word %u times (%u of them after texture words), the same blend word again %u times, another word of the block %u times; %u lists not read\n",
            (unsigned) d->walkDraws, (unsigned) d->walkBare, (unsigned) d->walkBareTex, (unsigned) d->walkOld, (unsigned) d->walkOther, (unsigned) d->walkBad);
    logInfo("drawpath: blend words in the command lists: of the changed ones, %u came fewer than 500 words after their draw; %u draws were followed first by a changed word of 0x100 or 0x102 to 0x107, %u of them with a changed blend word before the next draw\n",
            (unsigned) d->walkNear, (unsigned) d->walkLead, (unsigned) d->walkMixed);
    d->walkDraws = d->walkBare = d->walkBareTex = d->walkOld = d->walkOther = d->walkBad = d->walkNear = d->walkLead = d->walkMixed = 0;
    d->countFrames = d->countLive = d->staysMost = d->taken = 0;
    memset(d->stays, 0, sizeof(d->stays));
    memset(d->blendPuts, 0, sizeof(d->blendPuts));
}

// A placed piece's clip (target pixels: x0, y0, x1, y1) cut by the game's own scissor s (null: none), both in the
// view v's units. A move's piece: s moved by the picture's move (gx, gy). A transform's (only, with cutOn): s through
// the transform's map m, a pixel in when its centre is, so the edges round to the nearest. An edge of s on or past
// the view's own edge cuts nothing: past PC's edge is open, so the rows and columns the composer placed beside the
// view (a margin) stay. An edge strictly inside the view cuts. A game scissor of no width or height lets nothing
// through on PC, wherever it stands (on the view's edge each of its edges would read as open): c is left empty.
// True: nothing is left (DP_CUT_EMPTY); c then has c[0] >= c[2] or c[1] >= c[3].
static DP_CODE bool dpCutClip(int32_t* c, CtrRect v, const CtrRect* s, int32_t gx, int32_t gy, bool only, bool cutOn, const float* m) {
    if (s != nullptr && (!only || cutOn)) {
        if (0 >= s->w || 0 >= s->h) {
            c[2] = c[0];
            c[3] = c[1];
            return true;
        }
        bool openL = v.x >= s->x, openT = v.y >= s->y, openR = s->x + s->w >= v.x + v.w, openB = s->y + s->h >= v.y + v.h;
        int32_t g0, h0, g1, h1;
        if (!only) {
            g0 = s->x + gx, h0 = s->y + gy, g1 = g0 + s->w, h1 = h0 + s->h;
        } else {
            float a0 = m[0] * (float) (s->x - v.x) + m[2], a1 = m[0] * (float) (s->x + s->w - v.x) + m[2];
            float b0 = m[1] * (float) (s->y - v.y) + m[3], b1 = m[1] * (float) (s->y + s->h - v.y) + m[3];
            // A mirror swaps which of the game's edges lands on which side.
            if (a0 > a1) {
                float a = a0; a0 = a1; a1 = a;
                bool o = openL; openL = openR; openR = o;
            }
            if (b0 > b1) {
                float b = b0; b0 = b1; b1 = b;
                bool o = openT; openT = openB; openB = o;
            }
            g0 = (int32_t) floorf(a0 + 0.5f), g1 = (int32_t) floorf(a1 + 0.5f);
            h0 = (int32_t) floorf(b0 + 0.5f), h1 = (int32_t) floorf(b1 + 0.5f);
        }
        if (!openL && g0 > c[0]) c[0] = g0;
        if (!openT && h0 > c[1]) c[1] = h0;
        if (!openR && c[2] > g1) c[2] = g1;
        if (!openB && c[3] > h1) c[3] = h1;
    }
    return c[0] >= c[2] || c[1] >= c[3];
}

bool CtrDrawpath_viewport(CtrRenderer* r, CtrRect v, bool scissor, CtrRect s);
DP_CODE bool CtrDrawpath_viewport(CtrRenderer* r, CtrRect v, bool scissor, CtrRect s) {
    DpState* d = dpState;
    if (d == nullptr) return false;
    d->renderer = r;
    if (d->countFrame != (uint32_t) r->frame && !d->capture) dpCountFrame(r, d);
    // The draw check's test: the batcher's own switch (the flicker probe's bit alone: no read-back comes with it).
    if (d->nomulti) r->flicker.flags |= FLICKER_NOMULTI;
    // The blend rule's whole arm: the renderer's shortcuts off (the state it starts in when citro3d's layout does not
    // check out), so no draw and no blend word is written past citro3d, and none straight after a draw.
    if (d->slow) r->texOnlyDraws = r->citroCleanValid = false;
    if (d->capture) {
        d->capV = v;
        d->capCut = dpGameScissor(r, scissor, s, &d->capS);
        d->captured = true;
        return true;
    }
    d->capStale = true; // the game's viewport or scissor may have changed: a set's words are worked out again
    uint32_t volWas = r->edgeCut.live ? d->vol : 0;
    d->vol = 0;
    bool app = r->base.runner != nullptr && r->boundSurface == r->base.runner->applicationSurfaceId && !drawingBothEyes(r);
    bool placed = app && d->placed && r->boundTarget == d->target;
    bool all = app && !placed && d->volumeAll && d->volume > 1 && boundWindow(r) == nullptr;
    if (!placed && !all) {
        // The projection uploaded last was for a wider volume: the game's own again.
        if (volWas > 1 && r->inFrame) uploadProjection(r, r->gameProjection ? &r->projection : &r->uploadedOwn);
        return false;
    }
    int32_t targetH = r->boundTarget->frameBuf.height;
    int32_t x0, y0, x1, y1, tx = 0, ty = 0;
    uint32_t k = d->volume;
    if (placed) {
        bool cut = dpGameScissor(r, scissor, s, &s);
        int32_t c[4] = { d->clip[0], d->clip[1], d->clip[2], d->clip[3] };
        if (dpCutClip(c, v, cut ? &s : nullptr, d->gx, d->gy, d->only, d->cutOn, d->cutM)) {
            // DP_CUT_EMPTY: the GPU would draw nothing of this piece. Counted and named, never a silent zero-size scissor.
            uint32_t n = ++d->cutEmpty;
            if ((n & (n - 1u)) == 0)
                logInfo("drawpath: DP_CUT_EMPTY %u: a placed piece's scissor is empty: clip %d,%d-%d,%d, the game's scissor %d,%d %dx%d in the view %d,%d %dx%d, moved %d,%d (only %d, transform %d) -> %d,%d-%d,%d (frame %d)\n",
                        (unsigned) n, (int) d->clip[0], (int) d->clip[1], (int) d->clip[2], (int) d->clip[3], (int) s.x, (int) s.y, (int) s.w, (int) s.h,
                        (int) v.x, (int) v.y, (int) v.w, (int) v.h, (int) d->gx, (int) d->gy, (int) d->only, (int) d->cutOn, (int) c[0], (int) c[1],
                        (int) c[2], (int) c[3], r->base.runner != nullptr ? (int) r->base.runner->frameCount : -1);
            // Sent as a scissor no pixel passes: citro3d writes right - 1 and bottom - 1, so one collapsed at column 0
            // or at the target's last row would wrap to 1023 and pass the whole width or height.
            c[0] = c[1] = c[2] = c[3] = 1;
        }
        x0 = c[0], y0 = c[1], x1 = c[2], y1 = c[3];
        tx = d->tx;
        ty = d->ty;
        k = d->k;
    } else {
        // The whole-frame test: the game's own viewport and scissor. The view cuts what the volume no longer does.
        x0 = v.x, y0 = v.y, x1 = v.x + v.w, y1 = v.y + v.h;
        if (scissor) {
            if (s.x > x0) x0 = s.x;
            if (s.y > y0) y0 = s.y;
            if (x1 > s.x + s.w) x1 = s.x + s.w;
            if (y1 > s.y + s.h) y1 = s.y + s.h;
        }
        if (0 > x0) x0 = 0;
        if (0 > y0) y0 = 0;
        if (x1 > (int32_t) r->boundTarget->frameBuf.width) x1 = (int32_t) r->boundTarget->frameBuf.width;
        if (y1 > targetH) y1 = targetH;
    }
    if (x0 > x1) x1 = x0;
    if (y0 > y1) y1 = y0;
    // The corner is a signed 10-bit value in the register: a negative one is sent as its low 10 bits.
    int32_t vx = v.x + tx, vy = targetH - (v.y + ty) - v.h, vw = 1 > v.w ? 1 : v.w, vh = 1 > v.h ? 1 : v.h;
    if (k > 1) {
        int32_t ex = (int32_t) (k - 1) * v.w, ey = (int32_t) (k - 1) * v.h;
        int32_t wx = vx - ex / 2, wy = vy - ey / 2;
        if (v.w > 0 && v.h > 0 && (ex & 1) == 0 && (ey & 1) == 0 && wx >= -512 && wy >= -512 && GPU_EDGE - 1 > wx + v.w * (int32_t) k &&
            GPU_EDGE - 1 > wy + v.h * (int32_t) k) {
            vx = wx;
            vy = wy;
            vw = v.w * (int32_t) k;
            vh = v.h * (int32_t) k;
            d->vol = (uint8_t) k;
            d->wides++;
            if (!placed) d->alls++;
        } else {
            d->narrow++; // the registers do not hold it: the view's own volume, and the ink beside the view is lost
            if (!placed) d->allsNarrow++;
        }
        if (!placed && ((d->alls + d->allsNarrow) & 0x3FFFu) == 1u)
            logInfo("drawpath: every draw's volume: %u viewports sent under %u times the view, %u under the view's own (frame %d)\n",
                    (unsigned) d->alls, (unsigned) k, (unsigned) d->allsNarrow, r->base.runner != nullptr ? (int) r->base.runner->frameCount : -1);
    }
    C3D_SetViewport((u32) vx & 0x3FFu, (u32) vy & 0x3FFu, (u32) vw, (u32) vh);
    bool was = r->edgeCut.live && (r->edgeCut.ax != 1.0f || r->edgeCut.ay != 1.0f);
    r->edgeCut.live = true;
    r->edgeCut.ax = 1.0f;
    r->edgeCut.ay = 1.0f;
    if ((was || volWas != d->vol) && r->inFrame) uploadProjection(r, r->gameProjection ? &r->projection : &r->uploadedOwn);
    C3D_SetScissor(GPU_SCISSOR_NORMAL, (u32) x0, (u32) (targetH - y1), (u32) x1, (u32) (targetH - y0));
    return true;
}

// The renderer's own cull (quadOutsideView) is against the game's projection, not against the wider volume: a quad
// wholly outside the PC view is still dropped before the vertex buffer under this test. It is not hooked: the
// compile's routes need that function's out-of-line part as it is (tools/analysis/utwindow_compile.py).

// uploadProjection's hook, on the matrix as it is sent: under a viewport this file sent for a wider volume (not a
// draw's own viewport, which says so: edgeCut.live), clip x and y are scaled down by the volume's factor.
static DP_CODE void dpAboveFollow(CtrRenderer* r, DpState* d);
void CtrDrawpath_volume(const CtrRenderer* r, C3D_Mtx* out);
DP_CODE void CtrDrawpath_volume(const CtrRenderer* r, C3D_Mtx* out) {
    DpState* d = dpState;
    // The game's projection is another one under a moved set (a projection set inside the piece's own call): the
    // cull view is that one times the move from here, and the packets' rows are worked out at the next batch (the
    // batch pending under the projection before was drawn before it changed: setProjectionFromEngine's flush).
    if (d != nullptr && d->movedSet && !d->inWords && r->gameProjection && !dpSame(&d->cullBase, &r->projection, sizeof(C3D_Mtx) / 4u)) {
        d->cullBase = r->projection;
        dpCullOf(d);
        d->projDue = true;
        d->cullMoves++;
    }
    // The same for the above-row pair (dpPlaceOn), outside its own switching: its move follows the game's new
    // projection (the batch under the old one was drawn before it changed). A kind's own projection (dpDrawOwn,
    // dpClearOwn) is not the game's: the pair is left to their own placement.
    if (d != nullptr && d->above && !d->aboveSwitch && !d->inBatch && r->gameProjection) dpAboveFollow((CtrRenderer*) r, d);
    if (d == nullptr || 2 > d->vol || !r->edgeCut.live) return;
    float q = 1.0f / (float) d->vol;
    for (int32_t i = 0; 2 > i; i++) {
        out->r[i].x *= q;
        out->r[i].y *= q;
        out->r[i].z *= q;
        out->r[i].w *= q;
    }
}

// The draw path's own test keys, from an --ini line or settings.ini (ctr_battlesplit.h). True: the line was one.
//   drawpath = a sum             this backend draws (see below). 1 alone; or 2 or 4: under the wider volume of that
//                                factor; plus 8: drawpath_edge = 1; plus 16: drawpath_blendguard = 0; plus 32:
//                                drawpath_slow = 1 (one key holds a console row's test arm: a row has 16 settings)
//                                plus 64 or 128: drawpath_replay = 1 or 2; plus 256: drawpath_defer = 1 (stage 1b);
//                                plus 512: a packet's changed blend word alone, plus 1024: after a framebuffer flush
//                                (drawpath_blendform = 0, 2; the default 1 writes the old word again first); plus
//                                2048: drawpath_blendcount = 1; plus 4096: citro3d's due state is not sent before a
//                                batch's packets (an A/B arm); plus 8192: no draw is listed at the equal-draw test
//                                (an A/B arm: every listed draw's placements are worked out); plus 16384: a put
//                                the projection moves is never a set of one (an A/B arm: the immediate way);
//                                plus 32768: each call of a draw whose call is made for several pieces counts
//                                as a use of each region it draws for the seam copies' admission (an A/B arm:
//                                without it the draw is one use, dpSeamOnce)
//   drawpath_defer = 1           stage 1b: a draw's pieces as one set, the unbound panel's packets deferred
//   drawpath_wide = 0            a test (PANEL_WIDE's A/B arm): a top piece whose clip reaches the panel's side
//                                columns is refused, as before dpWide drew them
//   drawpath_blendform = 0 to 2  the form of a packet's changed blend word (see DpState.blendForm)
//   drawpath_blendcount = 1      a measurement: the command lists walked, blend words after a draw counted on the log
//   drawpath_volume = 2 or 4     the wider volume (CtrDrawpath_viewport)
//   drawpath_volume_all = 2 or 4 the same for every draw on the application image, placed or not
//   drawpath_edge = 1            a test: a bottom piece that is lifted and whose clip ends at the lifted view's
//                                bottom edge has its clip taken to the panel's last row (the composer's coming
//                                answer for the bottom edge kept as it is), so the ink below the PC view is asked for
//   drawpath_blendguard = 0      a test: the blend rule's guard off (dpBlendGuard), for a console pair on one binary
//   drawpath_slow = 1            a test: every draw and every blend change through citro3d, in Original too: no
//                                blend word is written straight after a draw anywhere (the blend rule's whole arm)
//   drawpath_replay = 1          a test for the replay kind (plus 64 in the sum): a draw with no extend on the
//                                application image is taken as a call that can be made once
//   drawpath_nomulti = 1         a test for the draw check: no multi-texture batches (Original and Split alike),
//                                so a draw's words do not depend on which draws share its batch
//   drawpath_movesoff = 1        a test for the seam (the audit's E5): a draw of moves is listed as the pieces they
//                                are, and the producer asked for its pieces one by one, as before the seam
//   drawpath_emptyevery = M      a test for the seam: every listed draw whose count (the draws on the log line's count) M
//                                divides is listed with every put empty (no call), moves and pieces alike; with
//                                drawpath_movesoff, the two runs make the same calls and the same pictures
//   drawpath_boundsshrink = K    a test for the bounds rule (ctr_place_piece.h): a draw of moves reaches the backend
//                                with its bounds K pixels smaller on the sides its ink names
//   drawpath_boundscheck = 1     a test for the bounds rule, in a draw check build: each draw taken whole has its
//                                call's vertices checked against the bounds the backend got (dpBoundsCheck); with
//                                drawpath_boundsshrink the log must name draws past their bounds, without it none
//   drawpath_xform = 1 to 5      a test for the transform kind: every piece the move kind would draw (a panel's,
//                                moved only, alpha 255, of a draw the composer does not extend) is drawn through a
//                                transform about its clip's centre instead (dpXform): 1 twice the size, 2 a quarter
//                                turn, 3 mirrored left to right, 4 a shear with a scale (no axis kept), 5 half the size
bool CtrDrawpath_ini(const char* line);
DP_CODE bool CtrDrawpath_ini(const char* line) {
    int p;
    // (The equal-draw test reads no setting: what it kept was listed under the settings as they were.)
    if (dpState != nullptr) dpState->lastN = 0;
    if (sscanf(line, " drawpath = %d", &p) == 1) {
        // One key for a console row's 16: the composer drawing (compose_m0b = 9) through this backend
        // (compose_m0b_backend = 2), by the composer's own entry for a line.
        bool CtrM0b_ini(const char* line);
        if (p != 0) {
            CtrM0b_ini(" compose_m0b = 9");
            CtrM0b_ini(" compose_m0b_backend = 2");
        }
        DpState* d = dpGet();
        if (d != nullptr) {
            if ((p & 7) == 2 || (p & 7) == 4) d->volume = (uint8_t) (p & 7);
            d->edge = (p & 8) != 0;
            d->blendOff = (p & 16) != 0;
            d->slow = (p & 32) != 0;
            d->replayAll = (p & (64 | 128)) != 0;
            d->replayRing = (p & 128) != 0;
            d->defer = (p & 256) != 0;
            d->blendForm = ((p >> 9) & 3) == 1 ? 0 : ((p >> 9) & 3) == 2 ? 2 : 1; // +512: alone (a test); +1024: after a flush
            d->blendCount = (p & 2048) != 0;
            d->stateOff = (p & 4096) != 0;
            d->fastOff = (p & 8192) != 0;
            if (d->fastOff) logInfo("drawpath: no draw is listed at the equal-draw test (a test)\n");
            d->seamOnce = (p & 32768) == 0;
            if (!d->seamOnce) logInfo("drawpath: each call of a draw counts as a use for the seam copies (a test)\n");
            d->projOff = (p & 16384) != 0;
            if (d->projOff) logInfo("drawpath: a put the projection moves is never a set (a test)\n");
            if (d->blendForm != 1) logInfo("drawpath: a packet's blend word %s (a test)\n", d->blendForm == 0 ? "alone" : "after the framebuffer's flush");
            if (d->defer) logInfo("drawpath: a draw's pieces as one set, the unbound panel's packets deferred (stage 1b)\n");
            logInfo("drawpath: on, the volume %u times the view, lifted bottom pieces %s at the view's bottom edge, the blend word's guard %s, draws %s\n",
                    d->volume > 1 ? (unsigned) d->volume : 1u, d->edge ? "not cut" : "cut", d->blendOff ? "off" : "on",
                    d->slow ? "through citro3d" : "as the renderer writes them");
            if (d->replayAll) logInfo("drawpath: every plain draw's later pieces through the replay kind (a test)\n");
        }
        return true;
    }
    if (sscanf(line, " drawpath_edge = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->edge = p != 0;
        logInfo("drawpath: lifted bottom pieces %s at the view's bottom edge (a test)\n", p != 0 ? "not cut" : "cut");
        return true;
    }
    if (sscanf(line, " drawpath_blendguard = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->blendOff = p == 0;
        logInfo("drawpath: the blend word's guard %s (a test)\n", p == 0 ? "off" : "on");
        return true;
    }
    if (sscanf(line, " drawpath_slow = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->slow = p != 0;
        logInfo("drawpath: draws and blend changes %s (a test)\n", p != 0 ? "through citro3d" : "as the renderer writes them");
        return true;
    }
    if (sscanf(line, " drawpath_replay = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) {
            d->replayAll = p != 0;
            d->replayRing = p == 2;
        }
        logInfo("drawpath: every plain draw's later pieces %s (a test)\n", p != 0 ? "through the replay kind" : "as the composer asks");
        return true;
    }
    if (sscanf(line, " drawpath_defer = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->defer = p != 0;
        logInfo("drawpath: a draw's pieces %s (stage 1b)\n", p != 0 ? "as one set, the unbound panel's packets deferred" : "one at a time, the immediate way");
        return true;
    }
    if (sscanf(line, " drawpath_wide = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->marginOff = p == 0;
        logInfo("drawpath: the top panel's side columns %s (PANEL_WIDE)\n", p != 0 ? "drawn for a move's piece" : "refused (a test)");
        return true;
    }
    if (sscanf(line, " drawpath_blendform = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->blendForm = p == 0 || p == 2 ? (uint8_t) p : 1;
        logInfo("drawpath: a packet's blend word %s (a test)\n", p == 1 ? "after the old word written again" : p == 2 ? "after the framebuffer's flush" : "alone");
        return true;
    }
    if (sscanf(line, " drawpath_blendcount = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->blendCount = p != 0;
        logInfo("drawpath: the direct blend words straight after a draw are %s (a measurement)\n", p != 0 ? "counted on the log" : "not logged");
        return true;
    }
    if (sscanf(line, " drawpath_xform = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->xform = p >= 0 && 5 >= p ? (uint8_t) p : 0;
        logInfo("drawpath: moved pieces drawn through transform %d (a test; 0: as the composer asks)\n", d != nullptr ? (int) d->xform : 0);
        return true;
    }
    if (sscanf(line, " drawpath_movesoff = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->movesOff = p != 0, d->seamTest = d->movesOff || d->emptyEvery != 0 || d->boundsShrink != 0;
        logInfo("drawpath: draws of moves %s (a test)\n", p != 0 ? "listed as their pieces, asked piece by piece" : "taken whole");
        return true;
    }
    if (sscanf(line, " drawpath_emptyevery = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->emptyEvery = p > 0 ? (uint32_t) p : 0, d->seamTest = d->movesOff || d->emptyEvery != 0 || d->boundsShrink != 0;
        logInfo("drawpath: every %d-th listed draw listed empty (a test; 0: none)\n", p > 0 ? p : 0);
        return true;
    }
    if (sscanf(line, " drawpath_boundsshrink = %d", &p) == 1) {
        DpState* d = dpGet();
        p = p > 0 ? (p > 1000 ? 1000 : p) : 0;
        if (d != nullptr) d->boundsShrink = (uint16_t) p, d->seamTest = d->movesOff || d->emptyEvery != 0 || d->boundsShrink != 0;
        logInfo("drawpath: draws of moves given with bounds %d pixels smaller on their ink's sides (a test)\n", p);
        return true;
    }
    if (sscanf(line, " drawpath_boundscheck = %d", &p) == 1) {
#ifdef CTRPORT_DRAWCHECK
        DpState* d = dpGet();
        if (d != nullptr) d->boundsCheck = p != 0;
        logInfo("drawpath: bounds check %s (a test)\n", p != 0 ? "on: each draw taken whole, its vertices against its bounds" : "off");
#else
        logInfo("drawpath: bounds check asked; a draw check build's only (the word drawcheck): off\n");
#endif
        return true;
    }
    if (sscanf(line, " drawpath_nomulti = %d", &p) == 1) {
        DpState* d = dpGet();
        if (d != nullptr) d->nomulti = p != 0;
        logInfo("drawpath: multi-texture batches %s (a test)\n", p != 0 ? "off" : "on");
        return true;
    }
    bool all = sscanf(line, " drawpath_volume_all = %d", &p) == 1;
    if (!all && sscanf(line, " drawpath_volume = %d", &p) != 1) return false;
    DpState* d = dpGet();
    if (d == nullptr) return true;
    d->volume = p == 2 || p == 4 ? (uint8_t) p : 0;
    d->volumeAll = all && d->volume != 0;
    logInfo("drawpath: the wider volume: %u times the view%s (a test)\n", (unsigned) d->volume, d->volumeAll ? ", for every draw on the application image" : "");
    return true;
}

// A piece's kind. Each kind is one file with one entry pair, so that a kind can be built without touching another's:
//   DP_MOVE       this file: the call's geometry moved, by whole pixels or by a part of one
//   DP_FILL       ctr_drawpath_fill.inc: a fill's colour, or its one texel, over exactly the clip
//   DP_GROUP      ctr_drawpath_group.inc: a piece drawn into a group target, and the run's picture placed
//   DP_TRANSFORM  ctr_drawpath_transform.inc: `m` scales, shears or turns
//   DP_ALPHA      ctr_drawpath_alpha.inc: an alpha under 255
//   DP_REPLAY     ctr_drawpath_replay.inc: a later piece of a call that can be made once
// A piece of more than one kind is the first of them in the order dpKind tests (group, fill, transform, alpha,
// replay): that kind's file answers for the whole piece. What a kind's file may call, and its rules:
// ctr_drawpath_emit.h.
static DP_CODE uint32_t dpKind(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    if (p->panel == CTR_PLACE_GROUP) return DP_GROUP;
    if (p->op == CTR_PLACE_FILL) return DP_FILL;
    if (p->m[0] != 1.0f || p->m[1] != 0.0f || p->m[2] != 0.0f || p->m[3] != 1.0f) return DP_TRANSFORM;
    if (p->alpha != 255) return DP_ALPHA;
    if (once != 0 && emitted != 0) return DP_REPLAY;
    return DP_MOVE;
}

// The piece's panel as the two targets hold it: the half view's size, and its first column on the panel. 0, or
// CTR_PLACE_NO_STATE (the renderer is not drawing the application image).
static DP_CODE uint32_t dpPanelAt(const CtrRenderer* r, uint32_t panel, int32_t* ox, int32_t* w, int32_t* h) {
    BsGpu* g = bsGpu;
    CtrSurface* s = bsApp((CtrRenderer*) r);
    Runner* runner = r->base.runner;
    if (g == nullptr || g->target == nullptr || g->appTarget == nullptr || s == nullptr || runner == nullptr || !r->inFrame ||
        r->boundSurface != runner->applicationSurfaceId || drawingBothEyes((CtrRenderer*) r) || panel > CTR_PLACE_BOTTOM)
        return CTR_PLACE_NO_STATE;
    *w = s->width >> 1;
    *h = s->height >> 1;
    *ox = panel == CTR_PLACE_TOP ? (r->topW - *w) >> 1 : 0;
    return 0;
}
static inline uint32_t dpPanel(const CtrRenderer* r, const CtrPlacePiece* p, int32_t* ox, int32_t* w, int32_t* h) {
    return dpPanelAt(r, p->panel, ox, w, h);
}

// A placement set: the target (`panel` 0 or 1: that panel's; 2: `own`, a kind's; DP_MARGIN: the layer, dpWide) and
// the clip, the viewport's corner
// moved by (tx, ty) target pixels, the game's scissor by (gx, gy) (only: the clip alone), the projection times `a`,
// nearest sampling or the game's, the volume k times the view.
static DP_CODE uint32_t dpSet(CtrRenderer* r, DpState* d, uint32_t panel, C3D_RenderTarget* own, const int16_t* clip, int32_t ox, int32_t w,
                              int32_t h, int32_t tx, int32_t ty, int32_t gx, int32_t gy, const float* a, bool only, bool nearest, uint32_t k) {
    if (d->setOn && !d->inBatch) dpSetOff(r, d);
    if (d->above && !d->aboveSwitch) {
        flushBatch(r); // what is batched, under both of the kind's draws
        dpAboveOff(r, d);
    }
    int32_t x0 = clip[0] - ox, y0 = clip[1], x1 = clip[2] - ox, y1 = clip[3];
    if (0 > x0 || x1 > w || 0 > y0 || y1 > h) {
        // PANEL_WIDE: a top clip past the game's 320 columns reaches the panel's side columns, which the application
        // target does not hold (bsPresent shows its 320 at panel columns 40-359). A move's piece has them drawn by
        // puts of their own (dpWide), each inside its target. Any other piece's (a fill, a transform, a kind's) would
        // be cut here, losing any ink there: it is refused, and the producer ends the interval (the existing route
        // draws it, as it does with the path off).
        if (panel == CTR_PLACE_TOP && (0 > x0 || x1 > w)) {
            if (d->wide++ == 0)
                logInfo("drawpath: a top piece's clip reaches the panel's side columns: clip %d,%d-%d,%d (target %dx%d from column %d); refused, the existing route draws the interval\n",
                        (int) clip[0], (int) clip[1], (int) clip[2], (int) clip[3], (int) w, (int) h, (int) ox);
            return CTR_PLACE_NO_CLIP;
        }
        // Rows past a panel, or a kind's target's own edges: pixels no panel shows.
        if (d->wide++ == 0)
            logInfo("drawpath: a piece's clip leaves its target: panel %d clip %d,%d-%d,%d (target %dx%d from column %d); those pixels are not shown\n",
                    (int) panel, (int) clip[0], (int) clip[1], (int) clip[2], (int) clip[3], (int) w, (int) h, (int) ox);
        if (0 > x0) x0 = 0;
        if (0 > y0) y0 = 0;
        if (x1 > w) x1 = w;
        if (y1 > h) y1 = h;
    }
    if (x0 >= x1 || y0 >= y1) {
        d->empties++;
        return DP_EMPTY;
    }
    BsGpu* g = bsGpu;
    C3D_RenderTarget* want = panel == CTR_PLACE_BOTTOM || panel == DP_MARGIN ? g->target : panel == CTR_PLACE_TOP ? g->appTarget : own;
    dpBlendGuard(r, d); // at every piece: the game's blend change since the last draw (nothing of this piece is batched yet)
    bool cut = d->cutWant;
    d->cutWant = false;
    bool cutSame = d->cutOn == cut && (!cut || dpSame(d->cutM, d->cutWantM, 4));
    if (!d->placed || d->target != want || r->boundTarget != want || d->tx != tx || d->ty != ty || d->gx != gx || d->gy != gy || d->only != only ||
        d->nearest != nearest || d->k != k || d->clip[0] != x0 || d->clip[1] != y0 || d->clip[2] != x1 || d->clip[3] != y1 || !cutSame) {
        flushBatch(r);
        dpCover(r, d, 0);
        dpBlendGuard(r, d);
        d->cutOn = cut;
        if (cut) memcpy(d->cutM, d->cutWantM, sizeof(d->cutM));
        d->placed = true;
        d->target = want;
        d->tx = (int16_t) tx;
        d->ty = (int16_t) ty;
        d->gx = (int16_t) gx;
        d->gy = (int16_t) gy;
        d->only = only;
        d->k = (uint8_t) k;
        d->clip[0] = (int16_t) x0;
        d->clip[1] = (int16_t) y0;
        d->clip[2] = (int16_t) x1;
        d->clip[3] = (int16_t) y1;
        d->places++;
        if (d->nearest != nearest) {
            // Nearest whole: Smart smoothing sets its own linear filter inside the game's call (a fine draw), so its
            // averaging is off while the placement is in force.
            if (nearest) {
                d->filterWas = r->filterOverride;
                r->filterOverride = FILTER_NEAREST;
                d->smartWas = r->smart.active;
                r->smart.active = false;
            } else {
                r->filterOverride = d->filterWas;
                r->smart.active = d->smartWas;
            }
            d->nearest = nearest;
        }
        if (r->boundTarget != want) {
            r->boundTarget = want;
            r->boundTargetDrawn = true;
            r->clearedTarget = nullptr;
            C3D_FrameDrawOn(want);
            d->binds++;
            applyViewport(r);
            dpProjection(r, d);
        } else {
            applyViewport(r);
        }
    }
    if (!dpShift(r, d, a)) return a[4] != 0.0f ? CTR_PLACE_NO_X : CTR_PLACE_NO_Y;
    if (d->moved) {
        // The pixel grid (updateGridMap) moves the game's vertices by what the projection says of the surface's
        // pixels: under a transform it would snap to the transformed picture's (and not at all where m turns or
        // mirrors), so the vertices would not be Original's. It reads the game's projection, as Original's does.
        // Every placement the projection carries, a plain move too: the moved projection's own offset is not exact
        // (a move of 57 rows leaves the grid 0.00001 of a pixel off, and the vertices a last bit off Original's),
        // and a move of half a pixel would have the grid take the half back. updateGridMap reads the game's own
        // through CtrDrawpath_gridProjection, so a later upload inside the placement keeps it too.
        d->gridOwn = true;
        updateGridMap(r);
        d->gridOwn = false;
    }
    return DP_PLACED;
}

// ctr_drawpath_emit.h. The move's whole pixels are the viewport's corner and what is left of it, a part of a pixel,
// is the projection's, which draws the game's picture as the game would at that part of a pixel. The PICA cuts at
// the projection's volume before the viewport, so a corner move shows nothing the PC view does not hold: when the
// clip reaches past the moved view on a side where the draw's ink is not known to end inside it, the projection
// carries the whole move under the target's own viewport (the existing route's way of a lift).
// Whether a side of the clip the target holds (cv[0] to cv[3]) is past the moved view (cv[4] to cv[7]) where the
// draw's ink (`ink`, `bounds`, moved by mx, my) is not known to end inside it: then the projection carries the move.
static inline bool dpOutOf(uint32_t ink, const float* bounds, const float* cv, float mx, float my) {
    return (cv[4] > cv[0] && !((ink & 1) != 0 && bounds[0] + mx >= cv[4])) || (cv[5] > cv[1] && !((ink & 2) != 0 && bounds[1] + my >= cv[5])) ||
           (cv[2] > cv[6] && !((ink & 4) != 0 && cv[6] >= bounds[2] + mx)) || (cv[3] > cv[7] && !((ink & 8) != 0 && cv[7] >= bounds[3] + my));
}
// The equal-draw test's view size: true when the kept set reads no camera, or the camera's view is the kept size.
static inline bool dpViewKept(const CtrRenderer* r, DpState* d) {
    if (d->lastView[0] == 0) return true;
    GMLCamera* camera = Runner_getCameraForView(r->base.runner, 0);
    if (camera != nullptr && camera->viewWidth == d->lastView[0] && camera->viewHeight == d->lastView[1]) return true;
    d->viewMisses++;
    return false;
}

// dpWhere of a panel and a clip (a move's, or a piece's).
static DP_CODE uint32_t dpWhereAt(const CtrRenderer* r, const DpState* d, uint32_t panel, const int16_t* clip, float mx, float my, DpPut* o) {
    int32_t ox, w, h;
    uint32_t got = dpPanelAt(r, panel, &ox, &w, &h);
    if (got != 0) return got;
    float wx = floorf(mx), wy = floorf(my);
    // The clip the panel shows (the top panel: its side columns too, dpWide), and the moved viewport, both in panel
    // pixels.
    int32_t lo = panel == CTR_PLACE_TOP ? 0 : ox, hi = panel == CTR_PLACE_TOP ? w + 2 * ox : ox + w;
    float c[8];
    c[0] = (float) (clip[0] > lo ? clip[0] : lo), c[1] = (float) (clip[1] > 0 ? clip[1] : 0);
    c[2] = (float) (hi > clip[2] ? clip[2] : hi), c[3] = (float) (h > clip[3] ? clip[3] : h);
    // What the volume holds beside the moved view, each way (the wider volume: a test, CtrDrawpath_viewport).
    uint32_t k = d->volume > 1 ? d->volume : 1;
    float ex = (float) ((int32_t) (k - 1) * w / 2), ey = (float) ((int32_t) (k - 1) * h / 2);
    c[4] = wx - ex, c[5] = wy - ey, c[6] = wx + (float) w + ex, c[7] = wy + (float) h + ey;
    bool out = dpOutOf(d->ink, d->bounds, c, mx, my);
    if (out) k = 1;
    int32_t gx = (int32_t) wx - ox, gy = (int32_t) wy, tx = gx, ty = gy;
    float a[6] = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
    if (out || wx != mx || wy != my) {
        GMLCamera* camera = Runner_getCameraForView(r->base.runner, 0);
        if (camera == nullptr || 0 >= camera->viewWidth || 0 >= camera->viewHeight) return wx != mx || (out && mx != (float) ox) ? CTR_PLACE_NO_X : CTR_PLACE_NO_Y;
        if (out) {
            a[4] = (mx - (float) ox) * (float) camera->viewWidth / (float) w;
            a[5] = my * (float) camera->viewHeight / (float) h;
            tx = ty = 0;
        } else {
            a[4] = (mx - wx) * (float) camera->viewWidth / (float) w;
            a[5] = (my - wy) * (float) camera->viewHeight / (float) h;
        }
    }
    o->zero = 0; // (every other field is set below: DpPut has no padding, and two are compared whole)
    o->target = panel == CTR_PLACE_BOTTOM ? bsGpu->target : bsGpu->appTarget;
    o->side = panel == CTR_PLACE_BOTTOM;
    memcpy(o->a, a, sizeof(o->a));
    memcpy(o->clip, clip, sizeof(o->clip));
    o->ox = (int16_t) ox;
    o->w = (int16_t) w;
    o->h = (int16_t) h;
    o->tx = (int16_t) tx;
    o->ty = (int16_t) ty;
    o->gx = (int16_t) gx;
    o->gy = (int16_t) gy;
    o->panel = (uint8_t) panel;
    o->k = (uint8_t) k;
    o->how = (uint8_t) ((out ? DP_HOW_WHOLE : wx != mx || wy != my ? DP_HOW_PART : DP_HOW_CORNER) | (k > 1 ? DP_HOW_WIDE : 0));
    return 0;
}
#if defined(CTRPORT_LEVER1)
// lever1 (CTRPORT_LEVER1 builds only, read-only): whether dpWhereAt would move a draw of one move by the
// projection (DP_HOW_WHOLE: its ink not known to end inside the moved viewport) rather than by the viewport's corner,
// were it the bracket's draw: dpWhereAt's own sums, on the draw's ink and bounds (dpBeginDraw copies those to d->ink and
// d->bounds) and the move mv it will be drawn under. mv is given apart: a run's answered draw has no moves until it is
// bracketed (m0bFastBracket sets them from the composer's pieces). True where dpWhereAt gives no put (no panel, or no
// camera for a part-pixel or outside move) or the draw is not one move. diag/ctr_lever1.inc keeps each of a turned
// run's brackets to positions this answers alike, so the bracket's set is the one each of its stars gets alone.
// open: the position opens a group, and the moved view is worked out from mv (the panel's place, the clip, the volume's
// margin, the part-pixel flag, the camera) and kept. Else the position joins the open group, whose move is the head's
// (m0bRunJoinsDraw: the composer's pieces bit for bit, and so mv's panel, move and clip), within one runner batch
// (one frame: the volume and the camera as the head's), so the kept view is reused and only the position's box is new.
static struct {
    bool panel, part, camera; // dpPanelAt gave the panel; a part-pixel move; a camera with a view
    float c[8];
} dpOutView __attribute__((section(".bss_lever1,\"aw\",%nobits @")));
bool CtrDrawpath_outOf(const Renderer* renderer, const CtrPlaceDraw* draw, const CtrPlaceMove* mv, bool open);
DP_CODE bool CtrDrawpath_outOf(const Renderer* renderer, const CtrPlaceDraw* draw, const CtrPlaceMove* mv, bool open) {
    const DpState* d = dpState;
    if (d == nullptr || !d->live || mv == nullptr || draw->pieces != 1) return true;
    if (open) {
        int32_t ox, w, h;
        dpOutView.panel = dpPanelAt((const CtrRenderer*) renderer, mv->panel, &ox, &w, &h) == 0;
        if (!dpOutView.panel) return true;
        // dpWhereAt's sums, as they stand there.
        const int16_t* clip = mv->clip;
        float* c = dpOutView.c;
        float wx = floorf(mv->dx), wy = floorf(mv->dy);
        // The clip the panel shows, as dpWhereAt reads it: the top panel's side columns too.
        int32_t lo = mv->panel == CTR_PLACE_TOP ? 0 : ox, hi = mv->panel == CTR_PLACE_TOP ? w + 2 * ox : ox + w;
        c[0] = (float) (clip[0] > lo ? clip[0] : lo), c[1] = (float) (clip[1] > 0 ? clip[1] : 0);
        c[2] = (float) (hi > clip[2] ? clip[2] : hi), c[3] = (float) (h > clip[3] ? clip[3] : h);
        uint32_t k = d->volume > 1 ? d->volume : 1;
        float ex = (float) ((int32_t) (k - 1) * w / 2), ey = (float) ((int32_t) (k - 1) * h / 2);
        c[4] = wx - ex, c[5] = wy - ey, c[6] = wx + (float) w + ex, c[7] = wy + (float) h + ey;
        dpOutView.part = wx != mv->dx || wy != mv->dy;
        GMLCamera* camera = Runner_getCameraForView(renderer->runner, 0);
        dpOutView.camera = camera != nullptr && camera->viewWidth > 0 && camera->viewHeight > 0;
    }
    if (!dpOutView.panel) return true;
    // dpWhereAt asks the camera for an outside or part-pixel move, and gives no put without one.
    return dpOutOf(draw->ink, draw->bounds, dpOutView.c, mv->dx, mv->dy) || (dpOutView.part && !dpOutView.camera);
}
#endif
static inline uint32_t dpWhere(const CtrRenderer* r, const DpState* d, const CtrPlacePiece* p, float mx, float my, DpPut* o) {
    return dpWhereAt(r, d, p->panel, p->clip, mx, my, o);
}
static DP_CODE uint32_t dpPutSet(CtrRenderer* r, DpState* d, const DpPut* o) {
    uint32_t got = dpSet(r, d, o->panel, nullptr, o->clip, o->ox, o->w, o->h, o->tx, o->ty, o->gx, o->gy, o->a, false, false, o->k);
    if (got == DP_PLACED) {
        d->how = o->how;
        if ((o->how & 0xFu) == DP_HOW_WHOLE) d->outs++;
        else if ((o->how & 0xFu) == DP_HOW_PART) d->parts++;
    }
    return got;
}
static DP_CODE uint32_t dpPlace(CtrRenderer* r, DpState* d, const CtrPlacePiece* p, float mx, float my) {
    DpPut o;
    uint32_t got = dpWhere(r, d, p, mx, my, &o);
    return got != 0 ? got : dpPutSet(r, d, &o);
}

// PANEL_WIDE (drawpath-design.md): a top put whose clip reaches the panel's side columns, which the
// application target does not hold (bsPresent shows its 320 columns at panel columns 40 to 359). The side columns are
// drawn on the layer (the bottom panel's target), in the columns of its texture past the bottom panel's 320, which
// nothing else draws and bsClearLayer clears black with the rest at the frame's start: the top panel's backdrop.
// Panel columns [0, ox) are the layer's [w, w + ox), panel columns [ox + w, 2 ox + w) its own, and
// CtrDrawpath_present shows both at their panel columns (dpMarginPresent). Each side is a put of its own, the clip
// that side's part, so the call's batches are drawn under each (a set, made once): the same vertices through the
// same pipeline. o: the put dpWhere made, left with the part of its clip the application target holds (perhaps
// none); m: the side puts, *n of them.
// A piece that is not the declared reaction row's (`row` false: no CTR_PLACE_WIDE_ROW) has dpWideCorner's answer:
// side puts by the viewport's corner only, and a side its ink may reach (the bound on that
// side alone) refused under any other move. The row's pieces (`row`) are answered as follows. How a side put moves
// the call, by the main put's:
// - by the viewport's corner (DP_HOW_CORNER), and with a part of a pixel by the projection (DP_HOW_PART): the same
//   move, the corner by whole pixels onto the layer's columns. Its projection is the main put's, word for word, so
//   each vertex lands where the main put's does moved by whole pixels (a corner move, as the corner sides are): the
//   seams at panel columns 40 and 360 are a direct draw's of the whole row (dpWhere's `out` is false: the PC view
//   holds every pixel shown);
// - by the projection whole (DP_HOW_WHOLE, dpWhere's `out`: ink the PC view does not hold, such as a
//   blast row at 40,260.40 or 40,265): the main put's volume is the panel's
//   columns 40-359, so a side cannot be under it. Each side's volume is the layer's w columns that end where the side
//   ends (left: layer [ox, w + ox), right: [2 ox, w + 2 ox)), and its projection carries what is left of the move,
//   so PC column p lands on layer column mx + p - q->ox, panel column mx + p, as under the main put. Its rows are the
//   main put's. The x offset differs from the main put's by whole pixels, which the binary32 matrix and the GPU's
//   floats round apart (the existing projection move's rounding, dpWholeIn): a vertex within that rounding of a pixel
//   centre may fall to the other side of it in the side's columns. A move by whole pixels is cut at the moved view
//   as dpWholeIn cuts the main put (callers: dpSidesCan, the listing): a side's part inside the moved view is the
//   corner's (a put that moves by the viewport's corner alone, the PC pixels Original shows there), the rest the
//   projection's; a side whose part outside the view is not one rectangle stays whole under the projection, as
//   dpWholeIn's DP_IN_KEPT leaves the main put (not counted: dpWide is asked by the pre-passes too).
// A side the draw's ink does not reach (an x bound known and, moved by mx, past the side: the ink ends before the
// side starts, or starts after it ends; the adapter's own span test, m0bRuleB1Span, so a piece the adapter admits for
// its ink is never refused here) needs no put, whatever the placement: its part of the clip is cut, which loses no ink.
// 0, or a refusal (the producer ends the interval), for a side the ink may reach: the wider volume (a test); a layer
// too narrow or too short for the side columns; drawpath_wide = 0 (a test). m0bRuleB2Wide (diag/ctr_m0b_rule.h) does
// not ask these, the backend's own: it answers them for a draw's pieces before its first (dpDrawCan), so none ends a
// draw part drawn.
// m: DP_WIDE puts of room (the side puts, at most three, and the caller's cut of the main put).
// dpSide: whether a put reaches the top panel's side columns (dpWide has work), read where each put is made, so the
// pieces inside the application target's 320 columns (nearly all) make no call.
static inline bool dpSide(const DpPut* o) {
    return o->panel == CTR_PLACE_TOP && (o->ox > o->clip[0] || o->clip[2] > o->ox + o->w);
}
// Every piece but the reaction row's: the same move by the viewport's corner, the pixels a move by whole
// pixels gives. A side the draw's ink does not reach (its x bound on that side known and, moved by mx, past the
// side) needs no put; a side the ink may reach under a move the projection carries (a part of a pixel, or ink the
// corner cannot show: each put would need its own projection, and ink past the PC view is not the corner's) is
// refused, as are the wider volume (a test), a layer too narrow or too short for the side columns and
// drawpath_wide = 0 (a test).
static DP_CODE uint32_t dpWideCorner(const DpState* d, DpPut* o, float mx, DpPut* m, uint32_t* n) {
    int32_t lo = o->ox, hi = o->ox + o->w;
    BsGpu* g = bsGpu;
    int32_t at = o->w, end = o->w + 2 * o->ox; // the left side's first column on the layer; the panel's width
    int32_t c[2][2] = { { o->clip[0] > 0 ? o->clip[0] : 0, lo > o->clip[2] ? o->clip[2] : lo },
                        { o->clip[0] > hi ? o->clip[0] : hi, end > o->clip[2] ? o->clip[2] : end } };
    bool ink[2] = { c[0][0] < c[0][1] && !((d->ink & 1u) != 0 && d->bounds[0] + mx >= (float) c[0][1]),
                    c[1][0] < c[1][1] && !((d->ink & 4u) != 0 && (float) c[1][0] >= d->bounds[2] + mx) };
    if ((ink[0] || ink[1]) &&
        (d->marginOff || (o->how & 0xFu) != DP_HOW_CORNER || o->k != 1 || g == nullptr || g->target == nullptr ||
         end > (int32_t) g->target->frameBuf.width || o->h > (int32_t) g->target->frameBuf.height))
        return CTR_PLACE_NO_CLIP;
    for (uint32_t i = 0; 2 > i; i++) {
        if (!ink[i]) continue;
        DpPut* q = &m[(*n)++];
        *q = *o;
        q->target = g->target;
        q->side = 1;
        q->panel = DP_MARGIN;
        q->ox = (int16_t) (i == 0 ? -at : 0);
        q->w = (int16_t) end;
        q->clip[0] = (int16_t) c[i][0];
        q->clip[2] = (int16_t) c[i][1];
        q->tx = q->gx = (int16_t) (o->gx + o->ox - q->ox);
    }
    o->clip[0] = (int16_t) (o->clip[0] > lo ? o->clip[0] : lo);
    o->clip[2] = (int16_t) (hi > o->clip[2] ? o->clip[2] : hi);
    if (o->clip[0] > o->clip[2]) o->clip[2] = o->clip[0];
    return 0;
}
static DP_CODE uint32_t dpWide(const CtrRenderer* r, const DpState* d, DpPut* o, float mx, float my, bool row, DpPut* m, uint32_t* n) {
    *n = 0;
    if (!dpSide(o)) return 0;
    if (!row) return dpWideCorner(d, o, mx, m, n);
    int32_t lo = o->ox, hi = o->ox + o->w;
    BsGpu* g = bsGpu;
    int32_t at = o->w, end = o->w + 2 * o->ox; // the left side's first column on the layer; the panel's width
    int32_t c[2][2] = { { o->clip[0] > 0 ? o->clip[0] : 0, lo > o->clip[2] ? o->clip[2] : lo },
                        { o->clip[0] > hi ? o->clip[0] : hi, end > o->clip[2] ? o->clip[2] : end } };
    // (Both of the ink's x bounds, as m0bRuleB1Span reads them: a side the ink ends before, or starts after.)
    float x0 = d->bounds[0] + mx, x1 = d->bounds[2] + mx;
    bool kl = (d->ink & 1u) != 0, kr = (d->ink & 4u) != 0;
    bool ink[2] = { c[0][0] < c[0][1] && !(kl && x0 >= (float) c[0][1]) && !(kr && (float) c[0][0] >= x1),
                    c[1][0] < c[1][1] && !(kl && x0 >= (float) c[1][1]) && !(kr && (float) c[1][0] >= x1) };
    // A whole move by the projection: each side under its own volume (above). (dpWhere read the camera for this put,
    // and gives no WHOLE put without one.)
    uint32_t how = o->how & 0xFu;
    bool own = how == DP_HOW_WHOLE;
    GMLCamera* camera = own ? Runner_getCameraForView(r->base.runner, 0) : nullptr;
    if ((ink[0] || ink[1]) &&
        (d->marginOff || (how != DP_HOW_CORNER && how != DP_HOW_PART && !own) || (own && (camera == nullptr || 0 >= camera->viewWidth)) || o->k != 1 ||
         g == nullptr || g->target == nullptr || end > (int32_t) g->target->frameBuf.width || o->h > (int32_t) g->target->frameBuf.height))
        return CTR_PLACE_NO_CLIP;
    // A whole move by whole pixels: the moved view (wx, wy) and the rows the panel shows, as dpWholeIn reads them.
    int32_t wx = o->gx + o->ox, wy = o->gy;
    bool cuts = own && (float) wx == mx && (float) wy == my;
    int32_t y0 = o->clip[1] > 0 ? o->clip[1] : 0, y1 = o->h > o->clip[3] ? o->clip[3] : o->h;
    int32_t v1 = y0 > wy ? y0 : wy, v3 = wy + o->h > y1 ? y1 : wy + o->h; // the rows inside the view
    for (uint32_t i = 0; 2 > i; i++) {
        if (!ink[i]) continue;
        int32_t s0 = c[i][0], s2 = c[i][1];
        int32_t v0 = s0 > wx ? s0 : wx, v2 = wx + o->w > s2 ? s2 : wx + o->w; // the columns inside the view
        bool inView = cuts && v0 < v2 && v1 < v3;
        int32_t e[4] = { s0, o->clip[1], s2, o->clip[3] }; // the projection's part
        if (inView) {
            bool xIn = v0 == s0 && v2 == s2, yIn = v1 == y0 && v3 == y1;
            if (xIn && yIn) {
                e[1] = e[3] = y0; // (all of it inside the view: no projection's part)
            } else if (xIn && !(v1 > y0 && y1 > v3)) {
                e[1] = y0, e[3] = y1;
                if (v1 > y0) e[3] = v1;
                else e[1] = v3;
            } else if (yIn && !(v0 > s0 && s2 > v2)) {
                e[1] = y0, e[3] = y1;
                if (v0 > s0) e[2] = v0;
                else e[0] = v2;
            } else {
                inView = false; // (the part outside is two rectangles or more: the side whole, as dpWholeIn's DP_IN_KEPT)
            }
        }
        bool proj = e[0] < e[2] && e[1] < e[3];
        if (*n + (uint32_t) inView + (uint32_t) proj > DP_WIDE - 1u) return CTR_PLACE_NO_CLIP; // (room for the caller's cut)
        for (uint32_t k = 0; 2 > k; k++) {
            if (k == 0 ? !proj : !inView) continue;
            DpPut* q = &m[(*n)++];
            *q = *o;
            q->target = g->target;
            q->side = 1;
            q->panel = DP_MARGIN;
            q->ox = (int16_t) (i == 0 ? -at : 0);
            q->w = (int16_t) end;
            q->clip[0] = (int16_t) s0;
            q->clip[2] = (int16_t) s2;
            q->tx = q->gx = (int16_t) (wx - q->ox);
            if (k == 1) {
                // The corner's part (dpWholeIn's `o`): no projection move, the viewport's corner at the moved view.
                memcpy(q->a, dpNone, sizeof(q->a));
                q->ty = q->gy;
                q->how = (uint8_t) DP_HOW_CORNER;
                q->clip[0] = (int16_t) v0, q->clip[1] = (int16_t) v1, q->clip[2] = (int16_t) v2, q->clip[3] = (int16_t) v3;
            } else if (own) {
                // The volume: the layer's w columns that end where the side ends. The projection: the rest of the move,
                // as dpWhereAt's (mx - ox) for the main put, here with the side's corner (q->ox + tx, in panel columns).
                q->tx = (int16_t) ((i == 0 ? lo : end) - q->ox - o->w);
                q->a[4] = (mx - (float) (q->ox + q->tx)) * (float) camera->viewWidth / (float) o->w;
                q->clip[0] = (int16_t) e[0], q->clip[1] = (int16_t) e[1], q->clip[2] = (int16_t) e[2], q->clip[3] = (int16_t) e[3];
            }
        }
    }
    // A right-only clip with no ink still needs an empty *in-target* main clip: dpSet checks sides before empties.
    o->clip[0] = (int16_t) (o->clip[0] < lo ? lo : o->clip[0] > hi ? hi : o->clip[0]);
    o->clip[2] = (int16_t) (o->clip[2] > hi ? hi : o->clip[2] < o->clip[0] ? o->clip[0] : o->clip[2]);
    return 0;
}

// A whole-pixel move the projection carries whole (DP_HOW_WHOLE, dpWhere's `out`: ink the
// corner cannot show) drawn as a set of two puts, cut at the moved view: its clip's part inside the view by the
// viewport's corner, the part outside by the projection as before. The corner is Original's pixels exactly; the
// projection is not, anywhere: its move is an offset in clip space (the move over half the view, 58/120 for the
// lift) that binary32 and the PICA's floats round, where the corner moves by whole rows, so a vertex within that
// rounding of the rasteriser's sample grid lands on the other side (Asriel turn 12 on NVIDIA: one colour step on 1-6
// star pixels per frame; on a console 1-3 % of smoothed pixels,
// 3ds-hardware-2.md). Outside the view only the projection shows the ink, and Original shows none there. The two
// clips are disjoint, so the puts write disjoint pixels and their order shows nowhere (dpBeginDraw's DP_OFF_MEET
// rule). The cull view of the set holds both views, and those of any other put of a listed draw (dpCullOf: moves
// alone, under a projection whose row 3 is free of x, y and z, as UNDERTALE's always is).
// DP_IN_CUT: `o` is the corner's put, `q` the projection's. DP_IN_ALL: `o` is the corner's put, whole, and `q` unset.
// Else `o` is left as it was and `q` unset, and the answer says why (counted by the callers, d->ins,
// said by the interval's log):
// - DP_IN_ALL (`all`: the reaction row's pieces, CTR_PLACE_WIDE_ROW, and a set with side puts): the clip the panel
//   shows inside the view, which dpWhere's `out` does not answer WHOLE for, reached when dpWide has left `o` the
//   application target's part and its side puts take the rest;
// - DP_IN_NONE: not a case (not a whole move; or, without `all`, the clip the panel shows inside the view: `o` stays
//   the projection's whole);
// - DP_IN_PART, DP_IN_APART (expected): a part of a pixel in the move (the projection carries it whichever way, as
//   a DP_HOW_PART does), or nothing of the clip inside the moved view (only the projection shows it, and Original
//   nothing there): nothing to cut;
// - DP_IN_KEPT, DP_IN_PROJ (not expected: the projection's pixels inside the view are not Original's): the part
//   outside is not one rectangle (two puts cannot cut it), or a projection dpCullOf cannot bound (row 3 not free
//   of x, y and z, or w not positive).
// (Geometry first: a clip apart from the view is answered before the projection is read.)
static DP_CODE uint32_t dpWholeIn(const CtrRenderer* r, DpPut* o, DpPut* q, float mx, float my, bool all) {
    if ((o->how & 0xFu) != DP_HOW_WHOLE) return DP_IN_NONE;
    int32_t wx = o->gx + o->ox, wy = o->gy;
    if ((float) wx != mx || (float) wy != my) return DP_IN_PART;
    // The clip the panel shows (as dpWhereAt and dpPutInside), the moved view, and their meet.
    int32_t lo = o->panel == CTR_PLACE_TOP ? 0 : o->ox, hi = o->panel == CTR_PLACE_TOP ? o->w + 2 * o->ox : o->ox + o->w;
    int32_t c0 = o->clip[0] > lo ? o->clip[0] : lo, c1 = o->clip[1] > 0 ? o->clip[1] : 0;
    int32_t c2 = hi > o->clip[2] ? o->clip[2] : hi, c3 = o->h > o->clip[3] ? o->clip[3] : o->h;
    int32_t v0 = wx, v1 = wy, v2 = wx + o->w, v3 = wy + o->h;
    int32_t i0 = c0 > v0 ? c0 : v0, i1 = c1 > v1 ? c1 : v1, i2 = v2 > c2 ? c2 : v2, i3 = v3 > c3 ? c3 : v3;
    if (i0 >= i2 || i1 >= i3) return DP_IN_APART;
    int32_t e0 = c0, e1 = c1, e2 = c2, e3 = c3; // the part outside
    bool xIn = c0 >= v0 && v2 >= c2, yIn = c1 >= v1 && v3 >= c3;
    if (xIn && yIn) {
        if (!all) return DP_IN_NONE;
        memcpy(o->a, dpNone, sizeof(o->a));
        o->tx = o->gx;
        o->ty = o->gy;
        o->how = (uint8_t) DP_HOW_CORNER;
        return DP_IN_ALL;
    }
    const C3D_Mtx* pj = &r->projection;
    if (pj->r[3].x != 0.0f || pj->r[3].y != 0.0f || pj->r[3].z != 0.0f || !(pj->r[3].w > 0.0f)) return DP_IN_PROJ;
    if (xIn) {
        if (v1 > c1 && c3 > v3) return DP_IN_KEPT;
        if (v1 > c1) e3 = v1;
        else e1 = v3;
    } else if (yIn) {
        if (v0 > c0 && c2 > v2) return DP_IN_KEPT;
        if (v0 > c0) e2 = v0;
        else e0 = v2;
    } else
        return DP_IN_KEPT;
    *q = *o;
    q->clip[0] = (int16_t) e0, q->clip[1] = (int16_t) e1, q->clip[2] = (int16_t) e2, q->clip[3] = (int16_t) e3;
    o->clip[0] = (int16_t) i0, o->clip[1] = (int16_t) i1, o->clip[2] = (int16_t) i2, o->clip[3] = (int16_t) i3;
    memcpy(o->a, dpNone, sizeof(o->a));
    o->tx = o->gx;
    o->ty = o->gy;
    o->how = (uint8_t) DP_HOW_CORNER;
    return DP_IN_CUT;
}

// A move's piece with side puts (dpWide's m, *mn of them) as one set: the main put of a whole move by whole pixels
// cut at the moved view (dpWholeIn: its projection's part appended to m, or the main put the corner's whole), and
// what the set needs: DP_SET puts at most, and the game's projection when a put the projection moves has pixels (as
// dpSet's dpShift for a put alone). 0 (*cut: dpWholeIn's answer; *puts: the puts with pixels) or the refusal, with
// nothing put in force or counted: dpPlaceSides, the camera route's pre-pass and dpDrawCan ask it alike. (Only the
// reaction row's whole moves have side puts with a WHOLE main put: dpWideCorner refuses every other's, and a corner's
// main put is no whole move, so dpWholeIn's DP_IN_ALL is the row's alone.)
static DP_CODE uint32_t dpSidesCan(const CtrRenderer* r, DpPut* o, DpPut* m, uint32_t* mn, float mx, float my, uint32_t* cut, uint32_t* puts) {
    *cut = dpWholeIn(r, o, &m[*mn], mx, my, true);
    if (*cut == DP_IN_CUT) (*mn)++;
    uint32_t n = 0;
    const float* a = nullptr; // a moved put's
    if (o->clip[0] < o->clip[2] && o->clip[1] < o->clip[3]) {
        n++;
        if (!dpSame(&o->a[4], &dpNone[4], 2)) a = o->a;
    }
    for (uint32_t i = 0; *mn > i; i++) {
        if (m[i].clip[1] >= m[i].clip[3]) continue;
        n++;
        if (a == nullptr && !dpSame(&m[i].a[4], &dpNone[4], 2)) a = m[i].a;
    }
    *puts = n;
    if (n > DP_SET) return CTR_PLACE_NO_CLIP;
    if (a != nullptr && (!r->inFrame || !r->gameProjection)) return a[4] != 0.0f ? CTR_PLACE_NO_X : CTR_PLACE_NO_Y;
    return 0;
}

static DP_CODE uint32_t dpPlaceFill(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    int32_t ox, w, h;
    uint32_t got = dpPanel(r, p, &ox, &w, &h);
    if (got != 0) return got;
    got = dpSet(r, d, p->panel, nullptr, p->clip, ox, w, h, 0, 0, 0, 0, dpNone, true, false, 1);
    if (got == DP_PLACED) d->how = DP_HOW_FILL;
    return got;
}

static DP_CODE uint32_t dpPlaceM(CtrRenderer* r, DpState* d, const CtrPlacePiece* p, const float m[6], uint32_t flags) {
    int32_t ox, w, h;
    uint32_t got = dpPanel(r, p, &ox, &w, &h);
    if (got != 0) return got;
    // The PC pixel of a room point R is the game's projection's: pc = L R + g, from its rows 0 and 1 (clip space to
    // the w x h frame, y down; the renderer's half-pixel offset comes after, on both sides alike). The game's
    // projection, not the camera's view: the two part when the game moves its view inside the frame (a shake), and
    // a draw need not be under the view at all. The room's transform that lands R where `m` puts its PC pixel on the
    // target: room' = A R + t, with A = L^-1 M L and t = L^-1 (M g + (m4 - ox, m5) - g). dpApply takes A by columns.
    if (!r->inFrame || !r->gameProjection) return CTR_PLACE_NO_TRANSFORM;
    const C3D_Mtx* gp = d->moved && dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u) ? &d->base : &r->projection;
    float hw = 0.5f * (float) w, hh = 0.5f * (float) h;
    float l00 = hw * gp->r[0].x, l01 = hw * gp->r[0].y, l10 = -hh * gp->r[1].x, l11 = -hh * gp->r[1].y;
    float g0 = hw * (gp->r[0].w + 1.0f), g1 = hh * (1.0f - gp->r[1].w);
    float ld = l00 * l11 - l01 * l10;
    if (!(fabsf(ld) >= 1.0e-12f)) return CTR_PLACE_NO_TRANSFORM;
    float i00 = l11 / ld, i01 = -l01 / ld, i10 = -l10 / ld, i11 = l00 / ld;
    // M L, then L^-1 (M L); M = (m0 m2; m1 m3) (ctr_place_piece.h: x' = m0 x + m2 y + m4).
    float k00 = m[0] * l00 + m[2] * l10, k01 = m[0] * l01 + m[2] * l11;
    float k10 = m[1] * l00 + m[3] * l10, k11 = m[1] * l01 + m[3] * l11;
    float u0 = m[0] * g0 + m[2] * g1 + m[4] - (float) ox - g0, u1 = m[1] * g0 + m[3] * g1 + m[5] - g1;
    float a[6];
    a[0] = i00 * k00 + i01 * k10;
    a[1] = i10 * k00 + i11 * k10;
    a[2] = i00 * k01 + i01 * k11;
    a[3] = i10 * k01 + i11 * k11;
    a[4] = i00 * u0 + i01 * u1;
    a[5] = i10 * u0 + i11 * u1;
    // The game's own scissor (not the view's port, which the same fields hold for every view; under the route's band
    // cut, the one kept beside it).
    BsGpu* g = bsGpu;
    bool gameOn = g != nullptr && g->clip17 ? g->clipWasOn17 : r->scissorEnabled;
    CtrRect game = g != nullptr && g->clip17 ? g->clipWas17 : r->scissor;
    bool cut = gameOn && (game.x != r->viewport.x || game.y != r->viewport.y || game.w != r->viewport.w || game.h != r->viewport.h);
    if ((flags & DP_M_GAME) != 0) {
        // The game's call's own geometry: its scissor is carried through m when m keeps the axes; a turn or a shear
        // would turn the scissor's rectangle, which the GPU's cannot be.
        if (cut && (m[1] != 0.0f || m[2] != 0.0f)) return CTR_PLACE_NO_CLIP;
        d->cutWant = true;
        d->cutWantM[0] = m[0];
        d->cutWantM[1] = m[3];
        d->cutWantM[2] = m[4] - (float) ox;
        d->cutWantM[3] = m[5];
    }
    got = dpSet(r, d, p->panel, nullptr, p->clip, ox, w, h, 0, 0, 0, 0, a, true, (flags & DP_M_NEAREST) != 0, 1);
    d->cutWant = false;
    if (got == DP_PLACED) {
        d->how = DP_HOW_M;
        d->turns++;
        if (cut) d->cut++;
    }
    return got;
}

// The room point the game's projection puts at PC pixel (px, py) of the w x h frame: R = L^-1 (pc - g), the inverse of
// dpPlaceM's pc = L R + g, from the same projection (the game's, not the camera's view: the two part when the game
// moves its view inside the frame, and dpPlaceM's move is the projection's). False if the projection has no inverse.
static DP_CODE bool dpRoomOf(const C3D_Mtx* gp, int32_t w, int32_t h, float px, float py, float* rx, float* ry) {
    float hw = 0.5f * (float) w, hh = 0.5f * (float) h;
    float l00 = hw * gp->r[0].x, l01 = hw * gp->r[0].y, l10 = -hh * gp->r[1].x, l11 = -hh * gp->r[1].y;
    float g0 = hw * (gp->r[0].w + 1.0f), g1 = hh * (1.0f - gp->r[1].w);
    float ld = l00 * l11 - l01 * l10;
    if (!(fabsf(ld) >= 1.0e-12f)) return false;
    float u = px - g0, v = py - g1;
    *rx = (l11 * u - l01 * v) / ld;
    *ry = (l00 * v - l10 * u) / ld;
    return true;
}

// A kind's target's rows (ctr_drawpath_emit.h, dpPlaceOn): the PC row at its row 0 and how many rows it holds, from
// `rows` (top, bottom) or the half view's own (`half` rows from 0).
static inline void dpRowsOf(const int16_t rows[2], int32_t half, int32_t* top, int32_t* h) {
    *top = rows != nullptr ? rows[0] : 0;
    *h = rows != nullptr ? rows[1] - rows[0] : half;
}

// The game's projection under a placement: the renderer's, or the one a moved placement moved (dpShift keeps it).
static inline const C3D_Mtx* dpGameProjection(const CtrRenderer* r, const DpState* d) {
    return d->moved && dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u) ? &d->base : &r->projection;
}

// The above-row pair's move for the game's projection gp (dpPlaceOn): -top PC rows in room units, by the game's
// projection (as dpPlaceM and dpDrawOwn: the camera's view can part from it), so the rows land on whole pixels; its
// cull view the hull of the two. False: no move (no game projection, or one dpRoomOf cannot read), nothing changed.
static DP_CODE bool dpAboveMove(CtrRenderer* r, DpState* d, const C3D_Mtx* gp, int32_t top) {
    CtrSurface* s = bsApp(r);
    float x0, y0, x1, y1;
    if (s == nullptr || !r->gameProjection || !dpRoomOf(gp, s->width >> 1, s->height >> 1, 0.0f, 0.0f, &x0, &y0) ||
        !dpRoomOf(gp, s->width >> 1, s->height >> 1, 0.0f, (float) -top, &x1, &y1))
        return false;
    const float a[6] = { 1.0f, 0.0f, 0.0f, 1.0f, x1 - x0, y1 - y0 };
    memcpy(d->aboveA, a, sizeof(d->aboveA));
    d->aboveProj = *gp;
    dpAboveCullOf(d, gp, a);
    r->cullView = &d->aboveCull;
    return true;
}

// A projection set under the armed pair (the game's, inside a call: the batch before it was drawn under the old one,
// setProjectionFromEngine's flush): the move follows it. One it cannot follow takes the pair off, counted (the group
// kind refuses the run by name).
static DP_CODE void dpAboveFollow(CtrRenderer* r, DpState* d) {
    const C3D_Mtx* gp = dpGameProjection(r, d);
    if (dpSame(&d->aboveProj, gp, sizeof(C3D_Mtx) / 4u)) return;
    if (!dpAboveMove(r, d, gp, d->aboveTop)) {
        d->aboveMiss++;
        dpAboveOff(r, d);
    }
}

// ctr_drawpath_emit.h: the kind's own target, the game's picture at its PC place (no move), the clip in PC pixels
// inside the game's own scissor. The target's frame is the half view's, its rows `rows` (PC row top at its row 0: the
// viewport's corner, the game's scissor and the clip moved down -top rows; the volume the view's own).
static DP_CODE uint32_t dpPlaceOn(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, const int16_t rows[2], const int16_t clip[4],
                                  uint32_t flags) {
    CtrSurface* s = bsApp(r);
    Runner* runner = r->base.runner;
    if (target == nullptr || bsGpu == nullptr || s == nullptr || runner == nullptr || !r->inFrame || r->boundSurface != runner->applicationSurfaceId ||
        drawingBothEyes(r))
        return CTR_PLACE_NO_STATE;
    uint32_t mode = flags & (DP_ON_COVERAGE | DP_ON_INK);
#ifndef CTRPORT_DRAWCHECK
    if ((flags & DP_ON_INK) != 0) return CTR_PLACE_NO_GROUP; // the layer's control: the draw check's builds only
#endif
    if (mode != 0 && r->citroBlendAt == 0) return CTR_PLACE_NO_GROUP; // citro3d's blend word not found: no rule can be kept
    int32_t top, h;
    dpRowsOf(rows, s->height >> 1, &top, &h);
    const int16_t c[4] = { clip[0], (int16_t) (clip[1] - top), clip[2], (int16_t) (clip[3] - top) }; // in the target's rows
    bool only = (flags & DP_ON_CLIP) != 0;
    // Rows above PC row 0 (target rows [0, -top)) that the clip reaches: the volume is the PC view's, so they are drawn
    // by a second draw of each batch with the projection moved down -top whole rows (dpAboveBatch). The same pair
    // again, under the same game projection, keeps what is batched (no flush between a run's draws); another
    // projection is another move.
    bool want = top < 0 && -top > c[1];
    const C3D_Mtx* gp = dpGameProjection(r, d);
    bool same = want && d->above && d->aboveTarget == target && d->aboveTop == top && d->aboveMode == mode && d->aboveOnly == only &&
                dpSame(d->aboveClip, c, 2) && d->aboveW == (s->width >> 1) && d->aboveH == h && dpSame(&d->aboveProj, gp, sizeof(C3D_Mtx) / 4u);
    d->aboveSwitch = same;
    uint32_t got = dpSet(r, d, CTR_PLACE_GROUP, target, c, 0, s->width >> 1, h, 0, -top, 0, -top, dpNone, only, false, 1);
    d->aboveSwitch = false;
    if (got == DP_PLACED) {
        if (d->cover != mode) {
            flushBatch(r);
            dpCover(r, d, mode);
        }
        d->how = DP_HOW_ON;
        d->owns++;
        if (want && !same) {
            // (dpSet may have moved the projection: the game's is read again.)
            gp = dpGameProjection(r, d);
            if (!dpAboveMove(r, d, gp, top)) {
                d->aboveMiss++; // the group kind refuses the run by name (DP_GROUP_ABOVE_MISSED)
            } else {
                d->above = true;
                d->aboveTarget = target;
                d->aboveTop = (int16_t) top;
                d->aboveMode = (uint8_t) mode;
                d->aboveOnly = only;
                d->aboveW = (int16_t) (s->width >> 1);
                d->aboveH = (int16_t) h;
                memcpy(d->aboveClip, c, sizeof(d->aboveClip));
                d->aboveClip2[0] = c[0], d->aboveClip2[1] = c[1], d->aboveClip2[2] = c[2];
                d->aboveClip2[3] = (int16_t) (c[3] < -top ? c[3] : -top);
            }
        }
    }
    return got;
}

static DP_CODE uint32_t dpCoverageBad(const DpState* d) {
    return d->coverBad;
}

static DP_CODE bool dpCoverable(const CtrRenderer* r) {
    uint32_t out;
    return r->citroBlendAt != 0 && dpCoverWord(CITRO_WORD(r->citroBlendAt), DP_ON_COVERAGE, &out);
}

static DP_CODE void dpOpen(DpState* d, uint32_t kind, bool open) {
    if (kind >= DP_KINDS) return;
    if (open) d->open |= (uint8_t) (1u << kind);
    else d->open &= (uint8_t) ~(1u << kind);
}

// The renderer's state is one a kind's own quad or rectangle draws plainly under (texture times colour, the plain
// combiner, every channel written, no shader, no fog, no alpha test, nothing recorded): else logged once, false.
static DP_CODE bool dpPlain(CtrRenderer* r, DpState* d) {
    Renderer* renderer = &r->base;
    uint32_t z = r->shaderFx | r->palKind | r->fogEnable | r->alphaTestEnable | r->shoujoBands | r->colorMask | r->palSurfPass | r->crtPass |
                 r->shrink.batchMode | r->layer.mode | r->towerStrips | r->opAlphaCut | r->fxSuspended | r->plainTexEnv | r->depth.active |
                 r->stereoActive | r->batchPlainOnly;
    uint32_t write = r->colorWrite[0] & r->colorWrite[1] & r->colorWrite[2] & r->colorWrite[3];
    if (z == 0 && write && 0 > renderer->currentShader && r->smart.copy == nullptr && recordingSurface(r) == nullptr && r->citroBlendAt != 0) return true;
    if (d->ownRefused++ == 0)
        logInfo("drawpath: a kind's own draw not made: the renderer's state is not plain (%u, writes %u, shader %d)\n", (unsigned) z,
                (unsigned) write, (int) renderer->currentShader);
    return false;
}

static DP_CODE uint32_t dpDrawOwn(CtrRenderer* r, DpState* d, const C3D_Tex* tex, const int16_t rows[2], const int16_t src[4], uint8_t q) {
    Renderer* renderer = &r->base;
    CtrSurface* s = bsApp(r);
    if (!d->placed || tex == nullptr || s == nullptr) return CTR_PLACE_NO_STATE;
    if (q == 0 || src[0] >= src[2] || src[1] >= src[3]) return CTR_PLACE_DONE;
    // `src` is the PC rectangle of the target (Compose_groupPieces' source): PC row y is the target's row y - top.
    // The texels sampled are the rows the texture stores (a kind's target stores only its frame's rows of a
    // power-of-two texture, row 0 at memory row 0: the rest is not its memory), and its columns.
    int32_t top = rows != nullptr ? rows[0] : 0, t0 = src[1] - top, t1 = src[3] - top;
    if (src[0] < 0 || t0 < 0 || src[2] > (int16_t) tex->width || (uint32_t) t1 * 4u * (uint32_t) tex->width > tex->size)
        return CTR_PLACE_NO_GROUP;
    // The quad's corners in room units, from the projection the game drew the target's pixels under (the one the
    // placement moved: dpPlaceM's gp), so each target pixel lands where the placement's move puts that PC pixel.
    if (!r->inFrame || !r->gameProjection) return CTR_PLACE_NO_TRANSFORM;
    const C3D_Mtx* gp = d->moved && dpSame(&d->shifted, &r->projection, sizeof(C3D_Mtx) / 4u) ? &d->base : &r->projection;
    int32_t fw = s->width >> 1, fh = s->height >> 1;
    // Each corner of its own (a turned view's projection turns the quad with it), at its PC pixel.
    float px[4], py[4];
    const float cxs[4] = { (float) src[0], (float) src[2], (float) src[2], (float) src[0] };
    const float cys[4] = { (float) src[1], (float) src[1], (float) src[3], (float) src[3] };
    for (int32_t i = 0; 4 > i; i++)
        if (!dpRoomOf(gp, fw, fh, cxs[i], cys[i], &px[i], &py[i])) return CTR_PLACE_NO_TRANSFORM;
#ifdef CTRPORT_DRAWCHECK
    {
        // How far the camera's view parts from the projection, in PC
        // pixels at the quad's corner: the cause of a copy landing off its place, named in the log.
        GMLCamera* camera = renderer->runner != nullptr ? Runner_getCameraForView(renderer->runner, 0) : nullptr;
        if (camera != nullptr && camera->viewWidth > 0 && camera->viewHeight > 0) {
            float vx = camera->viewX + (float) camera->viewWidth / (float) fw * (float) src[0];
            float vy = camera->viewY + (float) camera->viewHeight / (float) fh * (float) src[1];
            float ex = (vx - px[0]) * (float) fw / (float) camera->viewWidth, ey = (vy - py[0]) * (float) fh / (float) camera->viewHeight;
            if ((fabsf(ex) > 1.0e-3f || fabsf(ey) > 1.0e-3f) && d->ownParted++ < 64)
                logInfo("dpown: frame %u: the camera's view parts from the game's projection by %.3f,%.3f PC px (view %.3f,%.3f)\n",
                        (unsigned) d->frame.epoch, (double) ex, (double) ey, (double) camera->viewX, (double) camera->viewY);
        }
    }
#endif
    if (!dpPlain(r, d)) return CTR_PLACE_NO_GROUP;
    flushBatch(r);
    dpHazard(r, d, DP_HAZARD_READ);
    // Through citro3d from here (before the blend is set: with citro3d's state clean, the renderer's own blend writer
    // would put the word straight after the last draw), so no shortcut keeps the quad's texture or blend.
    bool texWas = r->texOnlyDraws;
    r->texOnlyDraws = r->citroCleanValid = false;
    bool enable = r->blendEnable;
    int32_t mode = r->blendMode;
    BlendFactors f = renderer->blendFactors;
    ctrVtable.gpuSetBlendEnable(renderer, true);
    ctrVtable.gpuSetBlendModeExt(renderer, bm_one, bm_inv_src_alpha, bm_one, bm_inv_src_alpha);
    CtrColor c = { q, q, q, q };
    CtrColor cs[4] = { c, c, c, c };
    float tw = (float) tex->width, th = (float) tex->height;
    emitQuad(r, (C3D_Tex*) tex, px, py, (float) src[0] / tw, (float) t0 / th, (float) src[2] / tw, (float) t1 / th, cs);
    flushBatch(r);
    r->texOnlyDraws = texWas;
    if (mode == bm_complex) ctrVtable.gpuSetBlendModeExt(renderer, f.src, f.dst, f.srcAlpha, f.dstAlpha);
    else ctrVtable.gpuSetBlendMode(renderer, mode);
    ctrVtable.gpuSetBlendEnable(renderer, enable);
    if (memcmp(&f, &renderer->blendFactors, sizeof(f)) != 0 && d->ownRefused++ == 0)
        logInfo("drawpath: a kind's picture left the game's blend factors other than they were (mode %d)\n", (int) mode);
    d->ownDraws++;
    return CTR_PLACE_DONE;
}

static DP_CODE uint32_t dpClearOwn(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, const int16_t rows[2], const int16_t box[4],
                                   uint32_t color, float alpha) {
    Renderer* renderer = &r->base;
    if (box[0] >= box[2] || box[1] >= box[3]) return CTR_PLACE_DONE;
    uint32_t got = dpPlaceOn(r, d, target, rows, box, DP_ON_CLIP);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    if (got != DP_PLACED) return got;
    GMLCamera* camera = renderer->runner != nullptr ? Runner_getCameraForView(renderer->runner, 0) : nullptr;
    if (camera == nullptr || 0 >= camera->viewWidth || 0 >= camera->viewHeight) return CTR_PLACE_NO_STATE;
    if (!dpPlain(r, d)) return CTR_PLACE_NO_GROUP;
    flushBatch(r);
    dpHazard(r, d, DP_HAZARD_TEXELS);
    bool texWas = r->texOnlyDraws;
    r->texOnlyDraws = r->citroCleanValid = false; // as dpDrawOwn: through citro3d, the blend word with the draw
    bool enable = r->blendEnable;
    ctrVtable.gpuSetBlendEnable(renderer, false); // (one, zero): the rectangle's colour and alpha replace the texels
    // Past the box on every side in the view's units (the scissor is the box): the view and as much again around it.
    float vw = (float) camera->viewWidth, vh = (float) camera->viewHeight;
    ctrVtable.drawRectangle(renderer, camera->viewX - vw, camera->viewY - vh, camera->viewX + 2.0f * vw, camera->viewY + 2.0f * vh, color, alpha,
                            false);
    flushBatch(r);
    r->texOnlyDraws = texWas;
    ctrVtable.gpuSetBlendEnable(renderer, enable);
    d->ownDraws++;
    return CTR_PLACE_DONE;
}

#ifdef CTRPORT_DRAWCHECK
// The draw check's entries (diag/ctr_drawcheck.c). Weak: a build of a draw check without them links, and takes none.
void CtrDrawcheck_dump(C3D_RenderTarget* target, uint32_t kind, uint32_t frame, uint32_t run, uint32_t copy, uint32_t panel, int16_t x0, int16_t y0,
                       uint16_t w, uint16_t h) __attribute__((weak));
bool CtrDrawcheck_dumpWanted(uint32_t frame) __attribute__((weak));
uint32_t CtrDrawcheck_groupControl(void) __attribute__((weak));

static DP_CODE bool dpCheckWanted(const DpState* d) {
    return CtrDrawcheck_dump != nullptr && CtrDrawcheck_dumpWanted != nullptr && d->live && CtrDrawcheck_dumpWanted(d->frame.epoch);
}

static DP_CODE void dpCheckDump(CtrRenderer* r, DpState* d, C3D_RenderTarget* target, uint32_t kind, uint32_t run, uint32_t copy, uint32_t panel,
                                const int16_t rect[4], int16_t w, int16_t h) {
    if (!dpCheckWanted(d) || target == nullptr || !r->inFrame) return;
    int32_t x0 = rect[0] & ~7, y0 = rect[1] & ~7, x1 = (rect[2] + 7) & ~7, y1 = (rect[3] + 7) & ~7;
    if (0 > x0) x0 = 0;
    if (0 > y0) y0 = 0;
    if (x1 > (w & ~7)) x1 = w & ~7;
    if (y1 > (h & ~7)) y1 = h & ~7;
    if (x0 >= x1 || y0 >= y1) return;
    dpHazard(r, d, DP_HAZARD_SPLIT);
    dpLeave(r, d);
    flushBatch(r);
    flushVertexCache(r);
    reserveGxCommands(r, 2); // the split's list and the copy
    C3D_FrameSplit(0);
    r->frameStats.splits++;
    r->boundTargetDrawn = false;
    r->drawnSinceSplit = false;
    for (uint32_t i = 0; r->surfaceCount > i; i++) r->surfaces[i].drawnSinceSplit = false;
    CtrDrawcheck_dump(target, kind, d->frame.epoch, run, copy, panel, (int16_t) x0, (int16_t) y0, (uint16_t) (x1 - x0),
                      (uint16_t) (y1 - y0));
    applyAllState(r);
}

static DP_CODE uint32_t dpCheckControl(void) {
    uint32_t c = CtrDrawcheck_groupControl != nullptr ? CtrDrawcheck_groupControl() : 0;
    return c == 3 || c == 4 ? c : 0;
}
#endif

static DP_CODE const CtrPlaceFrame* dpFrame(const DpState* d) {
    return &d->frame;
}

static DP_CODE void dpCall(const DpState* d, uint32_t* vertex, uint32_t* batch) {
    *vertex = d->callVertex;
    *batch = d->callBatch;
}

static DP_CODE void dpNothing(DpState* d) {
    d->empties++;
}

static DP_CODE void* dpBlock(DpState* d, uint32_t kind, uint32_t bytes) {
    if (kind >= DP_KINDS) return nullptr;
    if (d->blocks[kind] == nullptr) d->blocks[kind] = calloc(1, bytes);
    return d->blocks[kind];
}

static void dpSplice(CtrRenderer* r, DpState* d, uint32_t why);
static DP_CODE void dpHazard(CtrRenderer* r, DpState* d, uint32_t hazard) {
    if (DP_HAZARDS > hazard && (d->placed || d->setOn || d->sideAt != 0)) d->hazards[hazard]++;
    dpSplice(r, d, DP_SPLICE_HAZARD);
}

// ===[ Stage 1b: sets, packets, the side stream ]===

// The side stream into the command buffer: the framebuffer's flush and the side target's bind as citro3d writes
// them, then the stream's words. Nothing of citro3d's context is changed: it is told that its framebuffer, viewport,
// scissor, effect words and texture unit 0 are due, so the next draw through it puts back what it holds (and every
// draw is through it until then: the renderer's shortcut needs the context clean). Called before anything a deferred
// packet must not outlive: any state the context sends (the update's wrap), a command list's end (the split's
// wrap), a kind's hazard, the frame's end of drawing.
void C3Di_FrameBufBind(C3D_FrameBuf* fb);
static DP_CODE void dpSplice(CtrRenderer* r, DpState* d, uint32_t why) {
    uint32_t n = d->sideAt;
    if (n == 0) return;
    d->sideAt = 0;
    bool blended = d->stream[1].blendValid;
    d->stream[1].valid = d->stream[1].blendValid = d->stream[1].drawn = false;
    bool pknown = d->pknown, pctx = d->pctx;
    uint32_t pid = d->stream[1].pid;
    d->pknown = d->pctx = false;
    d->stream[1].pid = 0;
    if (gpuCmdBuf == nullptr || gpuCmdBufOffset + n + DP_SPLICE_WORDS > gpuCmdBufSize || d->sideTarget == nullptr) {
        if (d->lost++ == 0) logInfo("drawpath: no room for the side stream's %u words: they are lost (the frame is wrong)\n", (unsigned) n);
        d->mine = false;
        return;
    }
    d->splices[DP_SPLICES > why ? why : 0]++;
    d->sideSum += n;
    d->sideFrame += n;
    if (n > d->sideMost) d->sideMost = n;
    uint32_t* c = &gpuCmdBuf[gpuCmdBufOffset];
    c[0] = 1;
    c[1] = GPUREG_FRAMEBUFFER_FLUSH | 0xF0000u;
    c[2] = 1;
    c[3] = GPUREG_EARLYDEPTH_CLEAR | 0xF0000u;
    gpuCmdBufOffset += 4;
    C3Di_FrameBufBind(&d->sideTarget->frameBuf);
    memcpy(&gpuCmdBuf[gpuCmdBufOffset], d->side, 4u * n);
    gpuCmdBufOffset += n;
    if (blended) {
        d->gpuBlend = d->stream[1].blend;
        d->gpuBlendOk = true;
    }
    d->sideTarget->used = true;
    CITRO_FLAGS |= DP_C3D_DRAWUSED | DP_C3D_FRAMEBUF | DP_C3D_VIEWPORT | DP_C3D_SCISSOR | DP_C3D_EFFECT | CITRO_FLAG_TEX0;
    d->stream[0].valid = false;
    d->stream[0].blendValid = true;
    if (pknown) {
        // The projection's registers hold the side stream's last rows: the context's own are due again, unless
        // those are what the stream wrote and none has been due since.
        bool* due = &C3D_FVUnifDirty[GPU_VERTEX_SHADER][d->projLoc];
        uint32_t dueNow;
        memcpy(&dueNow, due, 4);
        if (pid != 0 || !pctx || dueNow != 0) {
            memset(due, 1, 4);
            d->stream[0].pid = pid;
        }
    }
    if (r != nullptr) {
        r->citroCleanValid = false;
        r->boundTargetDrawn = true;
        r->drawnSinceSplit = true;
    }
}

// The count's walk of a finished command list (a measurement: drawpath_blendcount). Every blend word that reaches the
// GPU is in these words, whoever wrote it. A draw's last pixel waits for the next write to the framebuffer block
// (registers 0x100 to 0x130; the hardware's answer, docs/3ds-hardware-2.md): counted are the draws whose first such
// write is a blend word that changes the word.
static DP_CODE void dpWalk(DpState* d, const uint32_t* c, uint32_t n) {
    uint32_t i = 0;
    while (n >= i + 2u) {
        uint32_t head = c[i + 1], id = head & 0xFFFFu, more = (head >> 20) & 0x7FFu;
        uint32_t words = 2u + more + (more & 1u);
        if (i + words > n) {
            d->walkBad++;
            return;
        }
        for (uint32_t k = 0; more >= k; k++) {
            uint32_t reg = (head >> 31) != 0 ? id + k : id, v = k == 0 ? c[i] : c[i + 1u + k];
            if ((reg == (uint32_t) GPUREG_DRAWARRAYS || reg == (uint32_t) GPUREG_DRAWELEMENTS) && v != 0) {
                d->walkWait = true;
                d->walkTex = d->walkLed = false;
                d->walkAt = d->walkWords + i;
                d->walkDraws++;
            } else if (reg == (uint32_t) GPUREG_BLEND_FUNC) {
                bool same = d->walkKnown && d->walkBlend == v && ((head >> 16) & 0xFu) == 0xFu;
                if (d->walkWait) {
                    if (same) d->walkOld++;
                    else {
                        d->walkBare++;
                        if (d->walkTex) d->walkBareTex++;
                        if (500u > d->walkWords + i - d->walkAt) d->walkNear++;
                    }
                } else if (d->walkLed && !same) {
                    d->walkMixed++;
                    d->walkLed = false;
                }
                d->walkWait = false;
                d->walkBlend = v;
                d->walkKnown = ((head >> 16) & 0xFu) == 0xFu;
            } else if (reg >= 0x100u && 0x130u >= reg) {
                bool changed = false;
                if (0x108u > reg) {
                    uint32_t at = reg - 0x100u, m = (head >> 16) & 0xFu;
                    uint32_t bytes = ((m & 1u) != 0 ? 0xFFu : 0u) | ((m & 2u) != 0 ? 0xFF00u : 0u) | ((m & 4u) != 0 ? 0xFF0000u : 0u) | ((m & 8u) != 0 ? 0xFF000000u : 0u);
                    changed = (d->walkRegOk & (1u << at)) != 0 && ((d->walkReg[at] ^ v) & bytes) != 0;
                    d->walkReg[at] = (d->walkReg[at] & ~bytes) | (v & bytes);
                    d->walkRegOk = (uint8_t) (d->walkRegOk | (1u << at));
                }
                if (d->walkWait) {
                    d->walkOther++;
                    d->walkLed = changed;
                    if (changed) d->walkLead++;
                }
                d->walkWait = false;
            } else if (reg >= 0x80u && 0x100u > reg) {
                d->walkTex = true;
            }
        }
        i += words;
    }
    d->walkWords += n;
}

// citro3d's context update (every draw through it) and its end of a command list, wrapped at the link.
void __real_C3Di_UpdateContext(void);
void __wrap_C3Di_UpdateContext(void);
DP_CODE void __wrap_C3Di_UpdateContext(void) {
    DpState* d = dpState;
    bool effect = false;
    if (d != nullptr) {
        if (d->inPacket) {
            // A packet's writer went through citro3d: its words are in the wrong stream.
            if (d->lost++ == 0) logInfo("drawpath: a packet was drawn through citro3d (the frame is wrong)\n");
            d->mine = false;
        } else {
            if (d->setOn && !d->inBatch) d->strays++;
            if (d->sideAt != 0) dpSplice(d->renderer, d, DP_SPLICE_STATE);
            if (!d->stream[0].blendValid) {
                CITRO_FLAGS |= DP_C3D_EFFECT;
                d->stream[0].blendValid = true;
            }
            // The command buffer's packets left their own viewport and scissor in the registers: citro3d's again.
            if (d->stream[0].valid || d->vpOwed) CITRO_FLAGS |= DP_C3D_VIEWPORT | DP_C3D_SCISSOR;
            d->stream[0].valid = d->vpOwed = false;
            d->stream[0].pid = 0; // (the update sends every row that is due: the registers hold the context's after it)
            effect = (CITRO_FLAGS & DP_C3D_EFFECT) != 0 && d->renderer != nullptr && d->renderer->citroBlendAt != 0;
        }
    }
    __real_C3Di_UpdateContext();
    if (effect) {
        const CtrRenderer* r = d->renderer;
        d->gpuBlend = CITRO_WORD(r->citroBlendAt);
        d->gpuBlendOk = true;
    }
}
bool __real_C3Di_SplitFrame(u32** buf, u32* size);
bool __wrap_C3Di_SplitFrame(u32** buf, u32* size);
DP_CODE bool __wrap_C3Di_SplitFrame(u32** buf, u32* size) {
    DpState* d = dpState;
    if (d != nullptr && d->sideAt != 0 && !d->inPacket) dpSplice(d->renderer, d, DP_SPLICE_SPLIT);
    if (d != nullptr) d->noteBuf = nullptr; // a noted blend word's place is this list's
    if (d != nullptr && d->blendCount && gpuCmdBuf != nullptr && !d->inPacket) dpWalk(d, gpuCmdBuf, gpuCmdBufOffset);
    return __real_C3Di_SplitFrame(buf, size);
}

// The set's words: the game's viewport and scissor on the bound target as applyEyeViewport works them out (asked
// through its hook, nothing sent), then each placement's corner and scissor as CtrDrawpath_viewport sends them.
static DP_CODE void dpKeys(CtrRenderer* r, DpState* d) {
    d->keysOk = false;
    d->stale = false;
    BsGpu* g = bsGpu;
    if (g == nullptr || r->boundTarget == nullptr || r->boundTarget != g->appTarget) return;
    if (d->capStale) {
        d->captured = false;
        d->capture = true;
        applyViewport(r);
        d->capture = false;
        if (!d->captured) return;
        d->capStale = false;
        d->capOk = d->capV.w > 0 && d->capV.h > 0;
        if (d->capOk) {
            d->vp[0] = f32tof24((float) d->capV.w / 2.0f);
            d->vp[1] = f32tof31(2.0f / (float) d->capV.w) << 1;
            d->vp[2] = f32tof24((float) d->capV.h / 2.0f);
            d->vp[3] = f32tof31(2.0f / (float) d->capV.h) << 1;
        }
        d->stream[0].valid = d->stream[1].valid = false;
    }
    if (!d->capOk) return;
    for (uint32_t i = 0; d->setN > i; i++) {
        const DpPut* p = &d->set[i];
        int32_t th = p->target->frameBuf.height;
        int32_t x0 = p->clip[0] - p->ox, y0 = p->clip[1], x1 = p->clip[2] - p->ox, y1 = p->clip[3];
        if (0 > x0) x0 = 0;
        if (0 > y0) y0 = 0;
        if (x1 > p->w) x1 = p->w;
        if (y1 > p->h) y1 = p->h;
        if (d->capCut) {
            int32_t gx0 = d->capS.x + p->gx, gy0 = d->capS.y + p->gy, gx1 = gx0 + d->capS.w, gy1 = gy0 + d->capS.h;
            if (gx0 > x0) x0 = gx0;
            if (gy0 > y0) y0 = gy0;
            if (x1 > gx1) x1 = gx1;
            if (y1 > gy1) y1 = gy1;
        }
        int32_t vx = d->capV.x + p->tx, vy = th - (d->capV.y + p->ty) - d->capV.h;
        d->regs[i][0] = ((uint32_t) vy & 0x3FFu) << 16 | ((uint32_t) vx & 0x3FFu);
        if (x0 >= x1 || y0 >= y1) {
            d->regs[i][1] = DP_NO_INK;
            continue;
        }
        d->regs[i][1] = (uint32_t) (th - y1) << 16 | (uint32_t) x0;
        d->regs[i][2] = (uint32_t) (th - y0 - 1) << 16 | (uint32_t) (x1 - 1);
    }
    d->keysOk = true;
}

// A batch the packets can draw: what flushBatch would give drawWithTexture or drawMultiBatch, with the shortcut of
// either open (nothing but textures changed since the last draw through citro3d), under the game's projection as
// the application image's viewport has it.
static DP_CODE uint32_t dpCanonWhy(CtrRenderer* r, DpState* d) {
    if (d->slow || r->citroBlendAt == 0) return DP_WHY_WORD;
    if (!d->keysOk) return DP_WHY_KEYS;
    if (d->setSlow) return DP_WHY_SET;
    if (r->shrink.batchMode != 0 || r->layer.mode == LAYER_OBJECTS || r->layer.mode == LAYER_TILES || r->layer.mode == LAYER_MASKED || r->shoujoBands ||
        r->colorMask || r->palSurfPass || r->crtPass != 0 || r->batchTexB != nullptr || r->shaderFx != SHADER_FX_NONE)
        return DP_WHY_MODE;
    // prophecyBatches, which flushBatch asks next, is not asked of a frame that is this backend's so far: with no
    // shader effect on (above) its answer is no, and the rest of its call is the existing route's record of the batch
    // for the rows above its band (CtrRenderer_bs22Record: a look at each vertex of the batch). A present with such
    // rows draws the records; this backend's has none (CtrDrawpath_present: the band is the whole screen). It is
    // asked while the existing route's draw above the view is on, whose state the call keeps, and in a frame a
    // refusal has ended (the existing present then follows).
    if ((bsNapSave != nullptr || !d->mine) && prophecyBatches(r)) return DP_WHY_MODE;
    if (r->batchPlainOnly && r->batchProgram != r->program) return DP_WHY_PROGRAM;
    if (!r->gameProjection || drawingBothEyes(r) || !r->edgeCut.live || r->edgeCut.ax != 1.0f || r->edgeCut.ay != 1.0f || d->vol > 1) return DP_WHY_VIEW;
    if ((r->flicker.flags & FLICKER_SLOW) != 0) return DP_WHY_FLICKER;
    if (!r->citroCleanValid) return DP_WHY_CLEAN;
    // (citro3d's viewport and scissor may be due: a packet writes its own, and the batch hook takes the two flags.)
    if ((CITRO_FLAGS & ~(DP_C3D_VIEWPORT | DP_C3D_SCISSOR)) != r->citroCleanFlags) {
        d->whyFlags |= (CITRO_FLAGS & ~(DP_C3D_VIEWPORT | DP_C3D_SCISSOR)) ^ r->citroCleanFlags;
        return DP_WHY_FLAGS;
    }
    if (gpuCmdBuf == nullptr || (r->batchQuads && !r->quadIndexOk) || gpuCmdBufOffset + DP_SET * DP_PACKET_WORDS > gpuCmdBufSize) return DP_WHY_ROOM;
    // (The projection's rows may be due: a packet writes the rows it is drawn under, dpPacket.)
    // A multi-texture batch leaves units 1 and 2 parked for the batches after it: in the side stream that would
    // come after the command buffer's later packets, which already count on it.
    if (r->batchTexCount > 1 && d->sideN != 0 &&
        ((r->flicker.flags & FLICKER_UNITSOFF) != 0 || CITRO_TEX(1) != &r->unitOff || CITRO_TEX(2) != &r->unitOff))
        return DP_WHY_UNITS;
    return DP_WHY_NONE;
}
// citro3d's state is due at a batch under a set (the renderer's whole state at the frame's start and after a command
// list's end, a changed TexEnv, the projection): sent here as citro3d's draw would send it, by its own update (the
// wrap: the side stream first), so the batch can still be a packet under every placement. The draws the packets make
// are citro3d's to know of at the next bind (its flush before it).
static DP_CODE bool dpCanon(CtrRenderer* r, DpState* d) {
    uint32_t why = dpCanonWhy(r, d);
    if ((why == DP_WHY_CLEAN || why == DP_WHY_FLAGS || why == DP_WHY_UNIFORM) && r->texOnlyDraws && !d->stateOff) {
        d->inBatch = true;
        __wrap_C3Di_UpdateContext();
        d->inBatch = false;
        CITRO_FLAGS |= DP_C3D_DRAWUSED;
        r->citroCleanFlags = CITRO_FLAGS;
        r->citroCleanValid = true;
        d->sent[why]++;
        why = dpCanonWhy(r, d);
    }
    d->why[why]++;
    return why == DP_WHY_NONE;
}

// citro3d's bind of the application image's target, still due at a batch under a set (a placement left on the other
// panel, a batch drawn the immediate way there): written here as its update would write it, so the batch can be a
// packet. The viewport and scissor stay citro3d's to send: the packets write their own.
static DP_CODE void dpBindNow(CtrRenderer* r, DpState* d) {
    BsGpu* g = bsGpu;
    uint32_t flags = CITRO_FLAGS;
    if ((flags & DP_C3D_FRAMEBUF) == 0 || g == nullptr || r->boundTarget == nullptr || r->boundTarget != g->appTarget || gpuCmdBuf == nullptr ||
        gpuCmdBufOffset + DP_SPLICE_WORDS > gpuCmdBufSize)
        return;
    if ((flags & DP_C3D_DRAWUSED) != 0) {
        uint32_t* c = &gpuCmdBuf[gpuCmdBufOffset];
        c[0] = 1;
        c[1] = GPUREG_FRAMEBUFFER_FLUSH | 0xF0000u;
        c[2] = 1;
        c[3] = GPUREG_EARLYDEPTH_CLEAR | 0xF0000u;
        gpuCmdBufOffset += 4;
    }
    C3Di_FrameBufBind(&r->boundTarget->frameBuf);
    CITRO_FLAGS = (flags & ~DP_C3D_FRAMEBUF) | DP_C3D_DRAWUSED;
    d->bindsNow++;
}

// A packet's state words written straight into the command buffer: the words libctru's
// GPUCMD_Add writes for the same call, without its call and its memcpy (libctru.a, disassembled: the first
// parameter, the header with the count less one in bits 20-27, the other parameters, then a zero when the count less
// one is odd, so the next command starts on 8 bytes). Where they would not fit, or no buffer is set, GPUCMD_Add itself
// is called, so the room check and its panic stay libctru's. count: 1 to 16 (one GPUCMD_Add chunk).
// (tools/analysis/test_drawpath_cmdwords.py checks the words against libctru's for every packet's state.)
static inline __attribute__((always_inline)) void dpCmd(uint32_t header, const uint32_t* p, uint32_t count) {
    uint32_t at = gpuCmdBufOffset, odd = (count - 1u) & 1u;
    uint32_t* c = gpuCmdBuf;
    if (__builtin_expect(c == nullptr || at + 1u + count + odd > gpuCmdBufSize, 0)) {
        GPUCMD_Add(header, p, count);
        return;
    }
    c += at;
    c[0] = p[0];
    c[1] = header | (count - 1u) << 20;
#pragma GCC unroll 16
    for (uint32_t k = 1; k < count; k++) c[k + 1] = p[k];
    if (odd != 0) c[count + 1] = 0;
    gpuCmdBufOffset = at + 1u + count + odd;
}
static inline __attribute__((always_inline)) void dpCmd1(uint32_t header, uint32_t v) {
    dpCmd(header, &v, 1);
}

// A packet's projection: the rows written when the stream's registers hold others, the put's own or the context's
// (as citro3d writes the four of them when they are due). dueNow: the context's four flags, as one word. Returns
// the flags as the packet leaves them: all due where the command buffer's registers are left holding a put's own
// (citro3d's next draw then sends the context's), none where they hold the context's; the side stream's packets
// change nothing of them.
static DP_CODE uint32_t dpPacketRows(CtrRenderer* r, DpState* d, uint32_t i, uint32_t side, uint32_t dueNow) {
    const uint32_t* rows = (const uint32_t*) (const void*) &C3D_FVUnif[GPU_VERTEX_SHADER][r->projectionLoc];
    const uint32_t* w = nullptr;
    uint32_t pj = d->setProj[i];
    if (pj != 0) {
        uint32_t id = d->proj[pj - 1u].id;
        if (d->stream[side].pid != id) {
            w = d->proj[pj - 1u].w;
            d->stream[side].pid = id;
            if (side != 0) d->pctx = false;
            d->projPuts[side]++;
        }
    } else if (side == 0) {
        // (Due: the registers hold a put's own, or the context's rows changed.)
        w = rows;
        d->stream[0].pid = 0;
        d->pctx = false; // (the side stream's may be the rows before these)
        d->projCtx[0]++;
    } else {
        if (!d->pknown || !dpSame(d->pw, rows, 16)) {
            w = rows;
            d->projCtx[1]++;
        }
        d->stream[1].pid = 0;
        d->pctx = dueNow == 0;
    }
    if (w != nullptr) {
        dpCmd1(GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_CONFIG), 0x80000000u | (uint32_t) r->projectionLoc);
        dpCmd(GPUCMD_HEADER(0, 0xF, GPUREG_VSH_FLOATUNIFORM_DATA), w, 16);
        if (side != 0) {
            memcpy(d->pw, w, sizeof(d->pw));
            d->pknown = true;
        }
    }
    return side != 0 ? dueNow : pj != 0 ? 0x01010101u : 0u;
}

// One packet: the pending batch under placement i of the set. Its words are the stream's: the viewport (whole when
// the stream's registers are not known) and the scissor when they differ from the stream's last, then the batch as
// the renderer's shortcut writes it, with the blend word, when the stream's is not the context's, put in after
// the first texture unit's words: never straight after a draw, and never a packet's last word.
static DP_CODE void dpPacket(CtrRenderer* r, DpState* d, uint32_t i, uint32_t count) {
    const DpPut* p = &d->set[i];
    const uint32_t* regs = d->regs[i];
    if (regs[1] == DP_NO_INK) {
        d->noInk++;
        return;
    }
    uint32_t side = p->side;
    uint32_t* buf = gpuCmdBuf;
    uint32_t size = gpuCmdBufSize, at = gpuCmdBufOffset;
    if (side != 0) {
        gpuCmdBuf = d->side;
        gpuCmdBufSize = DP_SIDE_WORDS;
        gpuCmdBufOffset = d->sideAt;
    }
    bool known = d->stream[side].valid;
    if (!known) dpCmd(GPUCMD_HEADER(1, 0xF, GPUREG_VIEWPORT_WIDTH), d->vp, 4);
    if (!known || d->stream[side].xy != regs[0]) dpCmd1(GPUCMD_HEADER(0, 0xF, GPUREG_VIEWPORT_XY), regs[0]);
    if (!known || d->stream[side].sc[0] != regs[1] || d->stream[side].sc[1] != regs[2]) {
        uint32_t sc[3] = { GPU_SCISSOR_NORMAL, regs[1], regs[2] };
        dpCmd(GPUCMD_HEADER(1, 0xF, GPUREG_SCISSORTEST_MODE), sc, 3);
        d->keys[side]++;
    } else if (!known || d->stream[side].xy != regs[0]) {
        d->keys[side]++;
    }
    d->stream[side].valid = true;
    d->stream[side].xy = regs[0];
    d->stream[side].sc[0] = regs[1];
    d->stream[side].sc[1] = regs[2];
    // The projection's rows (dpPacketRows), unless the put is drawn under the context's, none of those is due and the
    // stream holds them. The renderer's two shortcuts, which write the batch below, go through citro3d instead when
    // a row is due: none is while they run, and they are due again after.
    _Static_assert(sizeof(C3D_FVUnifDirty[0][0]) == 1, "a uniform's dirty flag is a byte");
    bool* due = &C3D_FVUnifDirty[GPU_VERTEX_SHADER][r->projectionLoc];
    uint32_t dueAfter;
    memcpy(&dueAfter, due, 4);
    if ((d->setProj[i] | dueAfter) != 0 || (side != 0 && !d->pctx)) {
        dueAfter = dpPacketRows(r, d, i, side, dueAfter);
        memset(due, 0, 4);
    }
    uint32_t body = gpuCmdBufOffset, unit;
    if (r->batchTexCount > 1) {
        drawMultiBatch(r, count);
        unit = 8;
    } else {
        bool linear = r->filterOverride != 0 ? r->filterOverride == FILTER_LINEAR : r->base.texFilter;
        GPU_TEXTURE_FILTER_PARAM filter = (linear && r->batchTex != &r->white) ? GPU_LINEAR : GPU_NEAREST;
        C3D_TexSetFilter(r->batchTex, filter, filter);
        drawWithTexture(r, r->batchTex, r->batchStart, count);
        unit = 12;
    }
    if (dueAfter != 0) memcpy(due, &dueAfter, 4);
    uint32_t word = CITRO_WORD(r->citroBlendAt);
    bool blend = side != 0 ? !d->stream[1].blendValid || d->stream[1].blend != word : !d->stream[0].blendValid;
    // (The command buffer's word taken out by the guard, with the GPU left holding the same word: nothing to write.)
    if (blend && side == 0 && d->gpuBlendOk && d->gpuBlend == word) {
        d->stream[0].blendValid = true;
        blend = false;
    }
    if (blend && gpuCmdBufOffset >= body + unit) {
        // (The side stream's first packet follows the splice's own flush: its word needs nothing before it.)
        bool after = side == 0 || d->stream[1].drawn;
        bool oldOk = side != 0 ? d->stream[1].blendValid : d->gpuBlendOk;
        uint32_t old = side != 0 ? d->stream[1].blend : d->gpuBlend;
        uint32_t w[4], k = 0, form = after ? d->blendForm : 0;
        if (form == 1 && !oldOk) form = 2;
        if (form == 1) {
            w[k++] = old;
            w[k++] = GPUREG_BLEND_FUNC | 0xF0000u;
        } else if (form == 2) {
            w[k++] = 1;
            w[k++] = GPUREG_FRAMEBUFFER_FLUSH | 0xF0000u;
        }
        w[k++] = word;
        w[k++] = GPUREG_BLEND_FUNC | 0xF0000u;
        uint32_t* c = &gpuCmdBuf[body + unit];
        memmove(c + k, c, 4u * (gpuCmdBufOffset - body - unit));
        memcpy(c, w, 4u * k);
        gpuCmdBufOffset += k;
        d->blendPuts[form]++;
        d->stream[side].blendValid = true;
        d->stream[side].blend = word;
        if (side == 0) {
            d->gpuBlend = word;
            d->gpuBlendOk = true;
        }
    }
    d->stream[side].drawn = true;
    d->packets[side]++;
    if (side != 0) {
        d->sideAt = gpuCmdBufOffset;
        gpuCmdBuf = buf;
        gpuCmdBufSize = size;
        gpuCmdBufOffset = at;
    }
}

// A batch the packets cannot draw, under a set: the immediate way, once under each placement (flushBatch is
// re-entered for each; the first draw through citro3d splices the side stream before it, by the update's wrap).
static DP_CODE void dpBatchSlow(CtrRenderer* r, DpState* d) {
    uint32_t start = r->batchStart, texCount = r->batchTexCount;
    C3D_Tex* texes[3] = { r->batchTexes[0], r->batchTexes[1], r->batchTexes[2] };
    bool multiOk = r->batchMultiOk, plainOnly = r->batchPlainOnly, quads = r->batchQuads, quadsAuto = r->batchQuadsAuto;
    d->slows++;
    // (A moved set: the batch's vertices are made, under the game's projection; the immediate way moves the
    // renderer's projection itself for the draw and sends it through the context.)
    bool shift = d->movedSet;
    dpSetUnshift(r, d);
    d->inBatch = true;
    // The other panel's placements first, the bound target's last: leaving the last then binds nothing, and citro3d's
    // state is clean for the next batch's packets (two targets: the order between them shows nowhere).
    for (uint32_t pass = 0; 2 * d->setN > pass; pass++) {
        uint32_t i = pass % d->setN;
        if ((d->set[i].side != 0) != (d->setN > pass)) continue;
        r->batchStart = r->vertexCount; // nothing is pending while the placement changes
        uint32_t got = dpPutSet(r, d, &d->set[i]);
        r->batchStart = start;
        r->batchTexes[0] = texes[0];
        r->batchTexes[1] = texes[1];
        r->batchTexes[2] = texes[2];
        r->batchTexCount = texCount;
        r->batchMultiOk = multiOk;
        r->batchPlainOnly = plainOnly;
        r->batchQuads = quads;
        r->batchQuadsAuto = quadsAuto;
        if (got == DP_PLACED) flushBatch(r);
    }
    r->batchStart = r->vertexCount;
    dpLeave(r, d);
    d->inBatch = false;
    // The outer flushBatch ends the batch: as it found it.
    r->batchStart = start;
    r->batchTexes[0] = texes[0];
    r->batchTexes[1] = texes[1];
    r->batchTexes[2] = texes[2];
    r->batchTexCount = texCount;
    r->batchQuads = quads;
    r->batchQuadsAuto = quadsAuto;
    d->stream[0].valid = false;
    if (shift) dpSetShift(r, d);
}

// flushBatch's hook, before it draws the pending batch of `count` vertices. True: drawn here, under each placement
// of the set in force.
// A kind's target armed for rows above PC row 0 (dpPlaceOn): the batch drawn as placed, then again with the
// projection moved down -top rows into the target's rows [0, -top), then the placement put back (dpBatchSlow's way:
// flushBatch re-entered with the batch's fields kept). A second draw not made is counted (aboveMiss): the group kind
// refuses the run by name.
static DP_CODE bool dpAboveBatch(CtrRenderer* r, DpState* d) {
    if (r->boundTarget != d->aboveTarget || r->cullView != &d->aboveCull) {
        d->aboveMiss++;
        dpAboveOff(r, d);
        return false;
    }
    uint32_t start = r->batchStart, texCount = r->batchTexCount;
    C3D_Tex* texes[3] = { r->batchTexes[0], r->batchTexes[1], r->batchTexes[2] };
    bool multiOk = r->batchMultiOk, plainOnly = r->batchPlainOnly, quads = r->batchQuads, quadsAuto = r->batchQuadsAuto;
    int32_t top = d->aboveTop;
    d->inBatch = true;
    d->aboveSwitch = true;
    flushBatch(r); // as placed: rows from PC row 0
    for (uint32_t pass = 0; 2 > pass; pass++) {
        r->batchStart = r->vertexCount; // nothing is pending while the placement changes
        uint32_t got = pass == 0 ? dpSet(r, d, CTR_PLACE_GROUP, d->aboveTarget, d->aboveClip2, 0, d->aboveW, d->aboveH, 0, 0, 0, -top, d->aboveA,
                                         d->aboveOnly != 0, false, 1)
                                 : dpSet(r, d, CTR_PLACE_GROUP, d->aboveTarget, d->aboveClip, 0, d->aboveW, d->aboveH, 0, -top, 0, -top, dpNone,
                                         d->aboveOnly != 0, false, 1);
        if (got == DP_PLACED) dpCover(r, d, d->aboveMode);
        else d->aboveMiss++;
        if (pass == 0 && got == DP_PLACED) {
            r->batchStart = start;
            r->batchTexes[0] = texes[0];
            r->batchTexes[1] = texes[1];
            r->batchTexes[2] = texes[2];
            r->batchTexCount = texCount;
            r->batchMultiOk = multiOk;
            r->batchPlainOnly = plainOnly;
            r->batchQuads = quads;
            r->batchQuadsAuto = quadsAuto;
            flushBatch(r); // the rows above PC row 0
        }
    }
    r->cullView = &d->aboveCull;
    d->aboveSwitch = false;
    d->inBatch = false;
    // The outer flushBatch ends the batch: as it found it.
    r->batchStart = start;
    r->batchTexes[0] = texes[0];
    r->batchTexes[1] = texes[1];
    r->batchTexes[2] = texes[2];
    r->batchTexCount = texCount;
    r->batchMultiOk = multiOk;
    r->batchPlainOnly = plainOnly;
    r->batchQuads = quads;
    r->batchQuadsAuto = quadsAuto;
    d->stream[0].valid = false; // (as dpBatchSlow: the projection went through the context)
    d->aboveDraws++;
    return true;
}

bool CtrDrawpath_batch(CtrRenderer* r, uint32_t count);
DP_CODE bool CtrDrawpath_batch(CtrRenderer* r, uint32_t count) {
    DpState* d = dpState;
    if (d != nullptr && d->above && !d->inBatch) return dpAboveBatch(r, d);
    if (d == nullptr || !d->setOn || d->inBatch) return false;
    dpBlendGuard(r, d);
    // A batch that samples the texture the deferred panel's pixels are in (the application image drawn as a
    // picture): the side stream first, so the batch reads what the immediate way would have left there.
    if (d->sideAt != 0 && d->sideTarget != nullptr) {
        uintptr_t at = (uintptr_t) d->sideTarget->frameBuf.colorBuf;
        for (uint32_t k = 0; (r->batchTexCount > 1 ? r->batchTexCount : 1u) > k; k++) {
            const C3D_Tex* t = r->batchTexCount > 1 ? r->batchTexes[k] : r->batchTex;
            if (t != nullptr && at - (uintptr_t) t->data < t->size) {
                dpHazard(r, d, DP_HAZARD_READ);
                break;
            }
        }
    }
    if (d->stale || d->capStale) dpKeys(r, d);
    dpBindNow(r, d);
    if (d->projDue && d->movedSet) dpSetRows(r, d);
    bool canon = dpCanon(r, d);
    if (canon && d->sideN != 0 &&
        (d->sideAt + d->sideN * DP_PACKET_WORDS > DP_SIDE_WORDS || gpuCmdBufOffset + d->sideAt + (d->setN + 1u) * DP_PACKET_WORDS + DP_SPLICE_WORDS + DP_SPLICE_SLACK > gpuCmdBufSize)) {
        dpSplice(r, d, DP_SPLICE_ROOM); // and citro3d's context is no longer clean: this batch the immediate way
        d->why[DP_WHY_SIDE]++;
        canon = false;
    }
    if (!canon) {
        dpBatchSlow(r, d);
        return true;
    }
    if (CITRO_FLAGS != r->citroCleanFlags) {
        CITRO_FLAGS = r->citroCleanFlags;
        d->vpOwed = true;
        d->stream[0].valid = false;
    }
    d->inPacket = true;
    for (uint32_t i = 0; d->setN > i; i++) dpPacket(r, d, i, count);
    d->inPacket = false;
    return true;
}

// The listed draw's set (`next`) in force for what is batched from here on: the pending batch is drawn first when
// its set is another.
static DP_CODE void dpSetOn(CtrRenderer* r, DpState* d) {
    if (d->setOn && (d->nextSet || (d->setN == d->nextN && dpSame(d->set, d->next, d->nextN * (uint32_t) sizeof(DpPut) / 4u)))) {
        d->nextSet = true;
        d->sames++;
        return;
    }
    if (d->setOn) flushBatch(r);
    else {
        dpLeave(r, d);
        flushBatch(r);
    }
#ifdef CTRPORT_TWOCAM
    dpTwocamRetireSet(r, d);
#else
    dpSetUnshift(r, d);
#endif
    memcpy(d->set, d->next, d->nextN * sizeof(DpPut));
    memset(d->setProj, 0, sizeof(d->setProj));
    d->setN = d->nextN;
    d->sideN = 0;
    d->setSlow = d->setImmediate = false; // (every put of `next` passed dpPutPlain, or dpSetShift follows)
    for (uint32_t i = 0; d->setN > i; i++) {
        if (d->set[i].side != 0) d->sideN++;
        if (d->set[i].panel == DP_MARGIN) {
            d->marginDrawn = true; // (the present shows the side columns: dpMarginPresent)
            d->marginPuts++;
        }
    }
    d->setOn = true;
    d->nextSet = true;
    d->stale = true;
    d->sets++;
}

// The set taken off: what is batched is drawn under it, then citro3d is told what the packets left of its own in
// the command buffer's registers (the viewport and scissor, a blend word still due).
static DP_CODE void dpSetOff(CtrRenderer* r, DpState* d) {
    if (!d->setOn) return;
    flushBatch(r);
#ifdef CTRPORT_TWOCAM
    dpTwocamRetireSet(r, d);
#else
    dpSetUnshift(r, d);
#endif
    d->setOn = false;
    if (!d->stream[0].blendValid) {
        CITRO_FLAGS |= DP_C3D_EFFECT;
        d->stream[0].blendValid = true;
    }
    if (d->stream[0].valid || d->vpOwed) {
        d->stream[0].valid = d->vpOwed = false;
        CITRO_FLAGS |= DP_C3D_VIEWPORT | DP_C3D_SCISSOR;
    }
}

// A put the packets can draw: the view's own volume, and a clip its target holds.
static DP_CODE bool dpPutPacket(const DpPut* o) {
    return o->k == 1 && o->clip[0] - o->ox >= 0 && o->w >= o->clip[2] - o->ox && o->clip[1] >= 0 && o->h >= o->clip[3];
}
// A put the packets can draw in a set of several: the viewport's corner and the scissor are all of it. (A move the
// projection carries is not: the renderer's own cull is against the projection, so the call has to be made under a
// moved set's cull view, dpSetShift: alone it is a set of one, dpPlaceMove; with its side puts, dpPlaceSides.)
// (dpWhere's and dpWide's puts only: of their `a`, the two moves alone are ever not dpNone's.)
static DP_CODE bool dpPutPlain(const DpPut* o) {
    return dpSame(&o->a[4], &dpNone[4], 2) && dpPutPacket(o);
}

// dpWide's puts in force for a move's piece: one set (its call made once, every batch drawn under each put), as
// stage 1b's packets when they can draw it (stage 1b on: each put inside its target, the moved set's rows worked
// out), else the immediate way (dpBatchSlow: each put bound and drawn in turn, its projection moved by dpSet).
// A set with a put the projection moves is a moved set (dpSetShift: the renderer's cull against every put's view, the
// packets' rows each put's own), and needs the game's projection, as dpSet's dpShift does for a put alone: without it
// the piece is refused before anything is in force (no put of the piece's is drawn), as is a set past DP_SET puts
// (dpSidesCan, which also cuts a whole move by whole pixels at the moved view).
static DP_CODE uint32_t dpPlaceSides(CtrRenderer* r, DpState* d, DpPut* o, DpPut* m, uint32_t mn, float mx, float my) {
    uint32_t how = o->how, cut, n, got = dpSidesCan(r, o, m, &mn, mx, my, &cut, &n);
    if (got != 0) return got;
    if (n == 0) {
        d->empties++;
        return DP_EMPTY;
    }
    bool moved = false, packets = true;
    n = 0;
    if (o->clip[0] < o->clip[2] && o->clip[1] < o->clip[3]) d->next[n++] = *o;
    for (uint32_t i = 0; mn > i; i++)
        if (m[i].clip[1] < m[i].clip[3]) d->next[n++] = m[i];
    for (uint32_t i = 0; n > i; i++) {
        moved |= !dpSame(&d->next[i].a[4], &dpNone[4], 2);
        packets &= dpPutPacket(&d->next[i]);
    }
    d->lastN = 0;
    d->nextSet = false;
    d->nextN = (uint8_t) n;
    d->ins[cut]++;
    dpSetOn(r, d);
    // (A set of corner puts, every piece's but the reaction row's moves, takes the packets.)
    d->setImmediate = !d->defer || d->side == nullptr || d->edge || d->volume != 0 || (moved && (d->projOff || !packets));
    if (moved) {
        dpSetShift(r, d);
        d->projSets++;
        if ((how & 0xFu) == DP_HOW_WHOLE) d->outs++;
        else d->parts++;
    }
    // (The packets: each put inside its target, and a moved set's rows the context can make, as dpPlaceMove asks of a
    // put alone.)
    if (d->setImmediate || (moved && !dpProjOk(r, d))) d->setSlow = true;
    d->marginPieces++;
    d->how = (uint8_t) ((cut == DP_IN_CUT ? DP_HOW_IN : how) | DP_HOW_SET);
    return DP_PLACED;
}

// DP_MOVE's placement: with stage 1b on, a put the packets can draw is a set of one (its batches are packets, the
// unbound panel's deferred), a move the projection carries with it (dpSetShift); anything else the immediate way.
static DP_CODE uint32_t dpPlaceMove(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    DpPut o, m[DP_WIDE];
    uint32_t got = dpWhere(r, d, p, p->m[4], p->m[5], &o), n = 0;
    if (got != 0) return got;
    bool row = (p->flags & CTR_PLACE_WIDE_ROW) != 0;
    if (dpSide(&o) && dpWide(r, d, &o, p->m[4], p->m[5], row, m, &n) != 0) {
        // Refused here, not left to dpSet: a tree whose dpSet cuts a wide clip without a word would lose the ink.
        if (d->wide++ == 0)
            logInfo("drawpath: PANEL_WIDE: a top move's clip reaches the panel's side columns, which are not drawn: clip %d,%d-%d,%d, placed %u (1 the viewport's corner: drawn), volume %u, the test's off %d; refused, the existing route draws the interval\n",
                    (int) p->clip[0], (int) p->clip[1], (int) p->clip[2], (int) p->clip[3], (unsigned) (o.how & 0xFu), (unsigned) o.k,
                    (int) d->marginOff);
        return CTR_PLACE_NO_CLIP;
    }
    if (n != 0) return dpPlaceSides(r, d, &o, m, n, p->m[4], p->m[5]);
    if (!d->defer || d->side == nullptr || d->edge || d->volume != 0 || !dpPutPacket(&o)) return dpPutSet(r, d, &o);
    bool moved = !dpSame(&o.a[4], &dpNone[4], 2);
    if (moved && (d->projOff || !dpProjOk(r, d))) return dpPutSet(r, d, &o);
    if (o.clip[0] >= o.clip[2] || o.clip[1] >= o.clip[3]) {
        d->empties++;
        return DP_EMPTY;
    }
    bool whole = (o.how & 0xFu) == DP_HOW_WHOLE;
    uint32_t cut = whole ? dpWholeIn(r, &o, &m[0], p->m[4], p->m[5], row) : DP_IN_NONE;
    if (cut == DP_IN_ALL) moved = false; // (the row's corner whole: its side columns past the ink, dpWide)
    d->lastN = 0;
    d->nextSet = false;
    d->next[0] = o;
    d->nextN = 1;
    if (cut == DP_IN_CUT) {
        d->next[1] = m[0];
        d->nextN = 2;
    }
    d->ins[cut]++;
    dpSetOn(r, d);
    if (moved) {
        dpSetShift(r, d);
        d->projSets++;
        if (whole) d->outs++;
        else d->parts++;
    }
    d->how = (uint8_t) ((cut == DP_IN_CUT ? DP_HOW_IN : o.how) | DP_HOW_SET);
    return DP_PLACED;
}

// DP_MOVE: the call's own geometry, moved and cut to the clip.
static DP_CODE uint32_t dpMoveAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    (void) p;
    (void) once;
    (void) emitted;
    return CTR_PLACE_DONE;
}
static DP_CODE uint32_t dpMovePiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    uint32_t got = dpPlaceMove(r, d, p);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    return got == DP_PLACED ? CTR_PLACE_EMIT : got;
}

#include "ctr_drawpath_fill.inc"
#include "ctr_drawpath_group.inc"
#include "ctr_drawpath_transform.inc"
#include "ctr_drawpath_alpha.inc"
#define DP_REPLAY_CORE 1
#include "ctr_drawpath_replay.inc"

static const DpKind dpKinds[DP_KINDS] = {
    { "move", dpMoveAsk, dpMovePiece, nullptr, nullptr, nullptr, nullptr },
    { "fill", dpFillAsk, dpFillPiece, nullptr, nullptr, nullptr, nullptr },
    { "group", dpGroupAsk, dpGroupPiece, nullptr, dpGroupDraw, dpGroupEnd, dpGroupOther },
    { "transform", dpTransformAsk, dpTransformPiece, nullptr, nullptr, nullptr, nullptr },
    { "alpha", dpAlphaAsk, dpAlphaPiece, nullptr, nullptr, nullptr, nullptr },
    { "replay", dpReplayAsk, dpReplayPiece, nullptr, nullptr, dpReplayEnd, nullptr },
};

// Each open kind's `other` but `kind`'s own (DpKind.other): CTR_PLACE_DONE, or the first refusal.
static DP_CODE uint32_t dpOthers(CtrRenderer* r, DpState* d, uint32_t kind) {
    uint32_t open = d->open & ~(DP_KINDS > kind ? 1u << kind : 0u);
    for (uint32_t k = 0; open != 0 && DP_KINDS > k; k++) {
        if ((open >> k & 1u) == 0 || dpKinds[k].other == nullptr) continue;
        uint32_t got = dpKinds[k].other(r, d);
        if (got >= CTR_PLACE_NO_GROUP) return got;
    }
    return CTR_PLACE_DONE;
}

// What a piece asks of the backend, with nothing read of the renderer and nothing drawn: CTR_PLACE_DONE when it is
// drawn, else the refusal. emitted: how many earlier pieces of the draw the game's call was made for.
static DP_CODE uint32_t dpAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted, uint32_t* kind) {
    *kind = DP_KINDS;
    if (p->op == CTR_PLACE_PASS) return CTR_PLACE_DONE;
    if (p->panel > CTR_PLACE_GROUP || p->op > CTR_PLACE_FILL) return CTR_PLACE_NO_OP;
    *kind = dpKind(p, once, emitted);
    return dpKinds[*kind].ask(p, once, emitted);
}

// The same question for a producer's count of what the backend draws (the adapter's compare mode): nothing is drawn.
// kind: the piece's DP_* (DP_KINDS: a pass, or no kind), for the count.
uint32_t CtrDrawpath_ask(const CtrPlaceDraw* draw, const CtrPlacePiece* piece, uint32_t emitted, uint32_t* kind);
DP_CODE uint32_t CtrDrawpath_ask(const CtrPlaceDraw* draw, const CtrPlacePiece* piece, uint32_t emitted, uint32_t* kind) {
    return dpAsk(piece, draw->once, emitted, kind);
}
// The same on the live way: a refusal the group or alpha kind's ask gives is said by its name (the kind's file:
// dpGroupAskFell, dpAlphaAskFell), once a room visit and counted. The other kinds' refusals are said by the
// producer's line alone (none of them is in fallscan's table).
static DP_CODE uint32_t dpAskLive(CtrRenderer* r, DpState* d, const CtrPlacePiece* p, uint32_t* kind) {
    uint32_t got = dpAsk(p, d->once, d->emitted, kind);
    if (got == CTR_PLACE_DONE) return got;
    if (*kind == DP_GROUP) dpGroupAskFell(r, d, got);
    else if (*kind == DP_ALPHA) dpAlphaAskFell(r, d, got);
    return got;
}
const char* CtrDrawpath_kindName(uint32_t kind);
DP_CODE const char* CtrDrawpath_kindName(uint32_t kind) {
    return DP_KINDS > kind ? dpKinds[kind].name : "pass";
}

static DP_CODE void dpBeginFrame(Renderer* renderer, const CtrPlaceFrame* frame) {
    (void) renderer;
#ifdef CTRPORT_TWOCAM
    DpState* d = dpTwocamFrameState();
#else
    DpState* d = dpGet();
#endif
    if (d == nullptr) return;
    // An interval's first frame (epoch 1, or one below the last): the kinds' counts left from the interval before
    // are said now, if no refused frame's end said them (CtrDrawpath_intervalEnd is the producer's way).
    if (frame->epoch == 1 || d->frame.epoch > frame->epoch) {
        dpGroupCounts(d);
        dpAlphaCounts(d);
    }
    d->frame = *frame;
    d->live = true;
    d->placed = false;
    d->mine = true;
    d->refusal = 0;
    d->answered = false;
    d->marginDrawn = false;
    d->drawKinds = 0;
    for (uint32_t k = 0; DP_KINDS > k; k++)
        if (dpKinds[k].draw != nullptr || dpKinds[k].note != nullptr) d->drawKinds |= (uint8_t) (1u << k);
    d->rows = nullptr;
    d->frames++;
    d->countLive++;
    d->renderer = (CtrRenderer*) renderer;
    d->setOn = d->inBatch = d->listed = d->whole = false;
    d->above = d->aboveSwitch = false; // (dpEndFrame's dpLeave took it off; a frame starts with none)
    d->capStale = true;
    d->stream[0].valid = d->stream[1].valid = d->stream[1].blendValid = d->stream[1].drawn = false;
    d->stream[0].blendValid = true;
    d->stream[0].pid = d->stream[1].pid = 0;
    d->pknown = d->pctx = d->movedSet = d->projDue = d->inWords = false;
    ((CtrRenderer*) renderer)->cullView = &((CtrRenderer*) renderer)->projection;
    d->projN = d->projAt = 0;
    d->projLoc = ((CtrRenderer*) renderer)->projectionLoc;
    d->sideAt = 0;
    d->sideTarget = bsGpu != nullptr ? bsGpu->target : nullptr;
    if (d->defer && d->side == nullptr) d->side = (uint32_t*) malloc(4u * DP_SIDE_WORDS);
}

// The draw check's piece log (a build with its word too, diag/ctr_drawcheck.c): each piece as the
// producer gave it, the answer, the kind (DP_KINDS: a pass, or no kind) and where the next vertex goes; and a draw's
// two brackets.
#ifdef CTRPORT_DRAWCHECK
void CtrDrawcheck_beginDraw(const CtrPlaceDraw* draw, const void* vtx);
void CtrDrawcheck_piece(const CtrPlacePiece* p, uint32_t got, uint32_t kind, const void* vtx);
void CtrDrawcheck_endDraw(const void* vtx);
// The kind's word carries how the piece was placed in its bits 8 to 15 (DP_HOW_*).
#define DP_CHECK_PIECE(r, p, got, kind) CtrDrawcheck_piece(p, got, (kind) | (uint32_t) dpState->how << 8, &(r)->vertices[(r)->vertexCount])
// (With the bounds check's record of the bracket's ink and bounds: the equal-draw test keeps the last draw's.)
#define DP_CHECK_BEGIN_AT(r, draw, at)                                                              \
    do {                                                                                            \
        dpState->bInk = (draw)->ink;                                                                \
        memcpy(dpState->bBounds, (draw)->bounds, sizeof(dpState->bBounds));                         \
        CtrDrawcheck_beginDraw(draw, &(r)->vertices[at]);                                           \
    } while (0)
#define DP_CHECK_BEGIN(r, draw) DP_CHECK_BEGIN_AT(r, draw, (r)->vertexCount)
#define DP_CHECK_END(r) CtrDrawcheck_endDraw(&(r)->vertices[(r)->vertexCount])
#else
#define DP_CHECK_PIECE(r, p, got, kind) ((void) 0)
#define DP_CHECK_BEGIN_AT(r, draw, at) ((void) 0)
#define DP_CHECK_BEGIN(r, draw) ((void) 0)
#define DP_CHECK_END(r) ((void) 0)
#endif

// A draw the producer's own entry makes (a clear, a draw on a surface) is made with no placement in force.
// The equal-draw test's words of a piece: its first four and its two moves.
_Static_assert(__builtin_offsetof(CtrPlacePiece, m) == 16 && sizeof(((CtrPlacePiece*) 0)->m[0]) == 4, "a piece's clip ends at its 16th byte");
_Static_assert(__builtin_offsetof(CtrPlacePiece, m[4]) == 32 && __builtin_offsetof(CtrPlacePiece, m[5]) == 36, "a piece's two moves");
static inline void dpLastWords(const CtrPlacePiece* p, uint32_t* w) {
    memcpy(w, p, 16);
    memcpy(w + 4, &p->m[4], 8);
}

// Whether the `n` pieces at `p` are the kept ones, word for word (no branch a word: the answer is nearly always yes).
static inline uint32_t dpWordAt(const CtrPlacePiece* p, uint32_t byte) {
    uint32_t w;
    memcpy(&w, (const uint8_t*) p + byte, 4);
    return w;
}
_Static_assert(DP_LAST_WORDS == 6u, "dpLastSame names each of dpLastWords' six");
// The linear part m[0..3] is not kept: a kept piece was listed, so it was a plain move (dpKind's DP_MOVE: 1, 0, 0, 1
// as floats). The piece asked must be the identity too, word for word (a -0.0 there misses the compare and is listed
// in full: never wrong). Without this a piece that differs only in its linear part (a transform) would be listed
// under the kept set of moves.
static inline bool dpLastSame(const CtrPlacePiece* p, const uint32_t (*last)[DP_LAST_WORDS], uint32_t n) {
    uint32_t differ = 0;
    for (uint32_t i = 0; n > i; i++) {
        const CtrPlacePiece* q = &p[i];
        const uint32_t* l = last[i];
        differ |= (dpWordAt(q, 0) ^ l[0]) | (dpWordAt(q, 4) ^ l[1]) | (dpWordAt(q, 8) ^ l[2]) | (dpWordAt(q, 12) ^ l[3]) |
                  (dpWordAt(q, 16) ^ 0x3F800000u) | dpWordAt(q, 20) | dpWordAt(q, 24) | (dpWordAt(q, 28) ^ 0x3F800000u) |
                  (dpWordAt(q, 32) ^ l[4]) | (dpWordAt(q, 36) ^ l[5]);
    }
    return differ == 0;
}

// A listed put whose placement the draw's ink bounds had no say in: the clip its target holds is inside the moved
// view on every side (dpWhere's `out` could not be true of it, whatever the ink).
static inline bool dpPutInside(const DpPut* o) {
    int32_t wx = o->gx + o->ox, wy = o->gy;
    int32_t lo = o->panel == CTR_PLACE_TOP ? 0 : o->ox, hi = o->panel == CTR_PLACE_TOP ? o->w + 2 * o->ox : o->ox + o->w; // (as dpWhereAt)
    int32_t c0 = o->clip[0] > lo ? o->clip[0] : lo, c1 = o->clip[1] > 0 ? o->clip[1] : 0;
    int32_t c2 = hi > o->clip[2] ? o->clip[2] : hi, c3 = o->h > o->clip[3] ? o->clip[3] : o->h;
    return !(wx > c0 || wy > c1 || c2 > wx + o->w || c3 > wy + o->h);
}

// The equal-draw test of moves: a move is the kept words whole.
_Static_assert(sizeof(CtrPlaceMove) == 4u * DP_LAST_WORDS, "a move is DP_LAST_WORDS words");
_Static_assert(__builtin_offsetof(CtrPlaceMove, dx) == 8 && __builtin_offsetof(CtrPlaceMove, clip) == 16, "a move's dx, dy and clip");
static inline bool dpMovesSame(const CtrPlaceMove* p, const uint32_t (*last)[DP_LAST_WORDS], uint32_t n) {
    uint32_t differ = 0;
    for (uint32_t i = 0; n > i; i++) {
        uint32_t w[DP_LAST_WORDS];
        memcpy(w, &p[i], sizeof(w));
        const uint32_t* l = last[i];
        differ |= (w[0] ^ l[0]) | (w[1] ^ l[1]) | (w[2] ^ l[2]) | (w[3] ^ l[3]) | (w[4] ^ l[4]) | (w[5] ^ l[5]);
    }
    return differ == 0;
}

// A move as the piece the producer would have given (m0bRulePiece's fields), for the draw check's piece log and
// drawpath_movesoff.
static __attribute__((noinline, cold, section(".text_drawpath"))) void dpMoveAsPiece(const CtrPlaceMove* q, CtrPlacePiece* p) {
    memset(p, 0, sizeof(*p));
    p->panel = q->panel;
    p->op = CTR_PLACE_TRANSLATE;
    p->alpha = q->alpha;
    p->flags = (uint8_t) (((q->flags & CTR_PLACE_MOVE_UNCULLED) != 0 ? CTR_PLACE_MUST_CLIP : 0u) |
                          ((q->flags & CTR_PLACE_MOVE_WIDE_ROW) != 0 ? CTR_PLACE_WIDE_ROW : 0u));
    p->fillKind = CTR_PLACE_FILL_COLOR;
    p->key[0] = q->placement;
    p->key[1] = q->copy;
    memcpy(p->clip, q->clip, sizeof(p->clip));
    p->m[0] = p->m[3] = 1.0f;
    p->m[4] = q->dx;
    p->m[5] = q->dy;
    p->fillItem = -1;
}

#ifdef CTRPORT_DRAWCHECK
// The draw check's record of a whole bracket's first piece, as the listed branch's first piece answers (dpWhole).
static DP_CODE void dpWholeCheck(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw, uint32_t got) {
    CtrPlacePiece p;
    dpMoveAsPiece(&draw->moves[0], &p);
    d->how = d->hows[0];
    DP_CHECK_PIECE(r, &p, got == CTR_PLACE_WHOLE ? (uint32_t) CTR_PLACE_EMIT : (uint32_t) CTR_PLACE_DONE, DP_MOVE);
}
#endif

// The seam's tests. drawpath_emptyevery: whether this draw is listed empty. drawpath_movesoff: the draw as the
// producer gave it before the seam, its moves as a list of pieces.
static __attribute__((noinline, noipa, cold, section(".text_drawpath"))) const CtrPlaceDraw* dpSeamTest(DpState* d, const CtrPlaceDraw* draw, CtrPlaceDraw* asked, bool* emptied) {
    *emptied = d->emptyEvery != 0 && d->draws % d->emptyEvery == 0;
    const CtrPlaceDraw* given = draw;
    if (d->boundsShrink != 0 && draw->moves != nullptr && draw->ink != 0) {
        // drawpath_boundsshrink: bounds smaller than the call's ink (the bounds rule broken on purpose).
        *asked = *draw;
        given = asked;
        float k = (float) d->boundsShrink;
        if ((draw->ink & 1) != 0) asked->bounds[0] += k;
        if ((draw->ink & 2) != 0) asked->bounds[1] += k;
        if ((draw->ink & 4) != 0) asked->bounds[2] -= k;
        if ((draw->ink & 8) != 0) asked->bounds[3] -= k;
    }
    if (!d->movesOff || draw->moves == nullptr || draw->pieces > DP_LIST) return given;
    if (given == draw) *asked = *draw;
    for (uint32_t i = 0; draw->pieces > i; i++) dpMoveAsPiece(&draw->moves[i], &d->movesList[i]);
    asked->list = d->movesList;
    asked->moves = nullptr;
    return asked;
}

// A listed draw of moves, taken whole at its first bracket: what dpPiece's listed branch does for each of its
// pieces. CTR_PLACE_WHOLE: the set is in force and the producer makes the call once, as the listed branch's first
// piece answers EMIT. _WHOLE_NONE: every put is empty, and no call is made, as the listed branch answers DONE for
// every piece: the game's call is made exactly as often as under the piece calls (the audit's E5).
static DP_CODE uint32_t dpWhole(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) {
    uint32_t n = draw->pieces, got = CTR_PLACE_WHOLE_NONE;
    d->whole = true;
    d->wholeMoves = draw->moves;
    d->wholes++;
    d->pieces += n;
    d->kinds[DP_MOVE] += n;
    for (uint32_t i = 0; n > i; i++)
        if (d->hows[i] == 0) d->empties++;
    d->index = (uint8_t) n;
    if (d->nextN != 0) {
        if (d->setOn && d->nextSet) d->sames++; // (dpSetOn's own first answer, without the call)
        else dpSetOn(r, d);
        if (d->wholeMoved) {
            // (dpPlaceMove's: the cull view and the packets' rows. Never a fast draw: nextSet is false.)
            dpSetShift(r, d);
            d->projSets++;
            for (uint32_t i = 0; d->setN > i; i++) {
                uint32_t how = d->set[i].how & 0xFu;
                if (how == DP_HOW_WHOLE) d->outs++;
                else if (how == DP_HOW_PART) d->parts++;
            }
            d->wholeMoveds++;
            if (d->setN > 1) d->wholeTwos++;
        }
        got = CTR_PLACE_WHOLE;
        d->emitted++;
        d->callVertex = r->vertexCount;
        d->callBatch = r->batchStart;
        d->callRing = r->vertexCount - r->vertexUsed;
    } else
        d->wholeNones++;
#ifdef CTRPORT_DRAWCHECK
    if (__builtin_expect(d->rows == nullptr, 1)) dpWholeCheck(r, d, draw, got); // (a batch's: CtrDrawpath_beginRows, if taken)
#endif
    d->how = d->hows[n - 1]; // (as the listed branch leaves it: its last piece's)
    return got;
}

// Whether the draw is a repeat of the last listed one (dpBeginDraw's equal-draw test, below).
static inline __attribute__((always_inline)) bool dpRepeat(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw, bool emptied) {
    const CtrPlaceMove* moves = draw->moves;
    return d->lastN != 0 && d->lastN == draw->pieces && d->setOn && d->nextSet && d->open == 0 && !emptied &&
           (moves != nullptr ? d->lastMoves : !d->lastMoves && draw->list != nullptr) && draw->target == 0 && draw->call != 6 && draw->extend == 0 &&
           (moves != nullptr ? dpMovesSame(moves, d->last, draw->pieces) : dpLastSame(draw->list, d->last, draw->pieces)) && r->inFrame &&
           r->base.runner != nullptr && r->boundSurface == r->base.runner->applicationSurfaceId && !r->depth.active && bsApp(r) != nullptr && dpViewKept(r, d);
}
// The draw check's begin record of a bracket. A batch of rows' is said only when the batch is taken
// (CtrDrawpath_beginRows): an abandoned one leaves no record. It names the vertex of this point all the same.
static inline __attribute__((always_inline)) void dpCheckBegin(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) {
#ifdef CTRPORT_DRAWCHECK
    if (__builtin_expect(d->rows != nullptr, 0)) {
        d->rowsAt = r->vertexCount;
        return;
    }
#else
    (void) r, (void) d, (void) draw; // (no draw check: nothing to record)
#endif
    DP_CHECK_BEGIN(r, draw);
}
// Every registered kind's callback of a draw, in the kinds' order.
static inline __attribute__((always_inline)) void dpDrawCalls(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) {
    for (uint32_t kinds = d->drawKinds; kinds != 0; kinds &= kinds - 1u) {
        const DpKind* k = &dpKinds[__builtin_ctz(kinds)];
        if (k->note != nullptr) {
            k->note(r, d, draw);
            continue;
        }
        uint32_t got = k->draw(r, d, draw);
        if (got >= CTR_PLACE_NO_GROUP && d->refused == 0) d->refused = (uint8_t) got;
    }
}
static bool dpRowsSure(CtrRenderer* r, DpState* d, uint32_t n, bool moved); // ctr_drawpath_rows.inc

// The piece path's answer for a move's piece (dpPlaceMove's refusals: dpWhere's, dpWide's, dpSidesCan's, and dpSet's
// dpShift for a moved put alone), asked with nothing put in force or counted. `row`: the piece is the reaction row's
// (CTR_PLACE_WIDE_ROW).
static DP_CODE uint32_t dpMoveCan(CtrRenderer* r, DpState* d, uint32_t panel, const int16_t* clip, float mx, float my, bool row) {
    DpPut o, m[DP_WIDE];
    uint32_t n = 0, cut, puts, got = dpWhereAt(r, d, panel, clip, mx, my, &o);
    if (got != 0) return got;
    if (dpSide(&o) && (got = dpWide(r, d, &o, mx, my, row, m, &n)) != 0) return got;
    if (n != 0) return dpSidesCan(r, &o, m, &n, mx, my, &cut, &puts);
    // dpSet's first refusal, before its emptiness test: a Top put past its target's columns (dpPlaceMove sends one to
    // dpSet, never to the packets: dpPutPacket), an empty one too (a side column alone that dpWide's corner rule left
    // the main put, [361,361) at dx 40).
    if (o.panel == CTR_PLACE_TOP && (0 > o.clip[0] - o.ox || o.clip[2] - o.ox > o.w)) return CTR_PLACE_NO_CLIP;
    // dpSet clips to the target before asking dpShift. Empty puts never need the game's projection.
    if (!r->gameProjection && o.clip[0] < o.clip[2] && o.clip[1] < o.clip[3] && o.clip[2] > o.ox && o.clip[0] < o.ox + o.w &&
        o.clip[3] > 0 && o.clip[1] < o.h && !dpSame(&o.a[4], &dpNone[4], 2))
        return o.a[4] != 0.0f ? CTR_PLACE_NO_X : CTR_PLACE_NO_Y;
    return 0;
}
// A draw of several pieces asked piece by piece (not listed): each of its moves asked before the first piece, so that
// a refusal comes at the first piece, with no piece of the draw drawn or counted, not after some are (G81's blast
// row: one native draw gives the reaction's Top piece, its copies a pitch outward and its Bottom piece).
// The answers that can differ between a draw's moves are the camera's, the game's
// projection's, the application image's (dpPanelAt: one for both panels) and the side columns' (dpWide, dpSidesCan):
// with the first three there, only a move whose top clip reaches the side columns is asked. 0, or the first refusal.
// Not asked: a piece of another kind (a fill, a transform, an alpha, a replay, a group), whose answers are its kind's,
// and what a kind held open answers at a piece (dpOthers).
static DP_CODE uint32_t dpDrawCan(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) {
    int32_t ox = 0, w = 0, h = 0;
    bool every = !r->gameProjection || r->base.runner == nullptr || dpPanelAt(r, CTR_PLACE_TOP, &ox, &w, &h) != 0;
    if (!every) {
        GMLCamera* camera = Runner_getCameraForView(r->base.runner, 0);
        every = camera == nullptr || 0 >= camera->viewWidth || 0 >= camera->viewHeight;
    }
    for (uint32_t i = 0; draw->pieces > i; i++) {
        uint32_t panel;
        const int16_t* clip;
        float mx, my;
        bool row;
        if (draw->moves != nullptr) {
            const CtrPlaceMove* q = &draw->moves[i];
            if (q->op != CTR_PLACE_TRANSLATE || q->alpha != 255 || (d->once != 0 && i != 0)) continue;
            panel = q->panel, clip = q->clip, mx = q->dx, my = q->dy, row = (q->flags & CTR_PLACE_MOVE_WIDE_ROW) != 0;
        } else {
            const CtrPlacePiece* p = &draw->list[i];
            // (A once draw's later pieces are replays: the earlier ones made the call.)
            if (p->op != CTR_PLACE_TRANSLATE || dpKind(p, d->once, i) != DP_MOVE) continue;
            panel = p->panel, clip = p->clip, mx = p->m[4], my = p->m[5], row = (p->flags & CTR_PLACE_WIDE_ROW) != 0;
        }
        if (!every && panel <= CTR_PLACE_BOTTOM && !(panel == CTR_PLACE_TOP && (ox > clip[0] || clip[2] > ox + w))) continue;
        uint32_t got = dpMoveCan(r, d, panel, clip, mx, my, row);
        if (got == 0) continue;
        if (d->drawCans++ == 0)
            logInfo("drawpath: preflight of %u pieces: piece %u (panel %u, clip %d,%d-%d,%d, move %.2f,%.2f) answered %u; refused before drawing unless the camera pre-pass resolves it\n",
                    (unsigned) draw->pieces, (unsigned) i, (unsigned) panel, (int) clip[0], (int) clip[1], (int) clip[2], (int) clip[3], (double) mx,
                    (double) my, (unsigned) got);
        return got;
    }
    return 0;
}

static DP_CODE uint32_t dpBeginDraw(Renderer* renderer, const CtrPlaceDraw* draw) {
    DpState* d = dpState;
    if (d == nullptr || !d->live) return CTR_PLACE_PIECES;
    d->draws++;
    d->whole = d->wholeMoved = false;
    d->moveRefusal = 0;
    CtrPlaceDraw asked;
    bool emptied = false;
    if (__builtin_expect(d->seamTest, 0)) draw = dpSeamTest(d, draw, &asked, &emptied);
    const CtrPlaceMove* moves = draw->moves;
    // The equal-draw test, first: a draw of the application image with the pieces of the last listed draw, whose set
    // is still in force (so no draw placed another way came between: dpSet and dpLeave take a set off), nothing held
    // open by a kind, and the renderer still drawing the application image as dpPanel asks (a surface's state can
    // change inside a frame). It is listed here: `next`, `nextN` and `hows` are that draw's. The settings a listing
    // asks are as they were (CtrDrawpath_ini drops what is kept), and no kind's `draw` is called (DpKind: it is for
    // a kind that holds something open, or for a draw that is not a repeat).
    if (dpRepeat((CtrRenderer*) renderer, d, draw, emptied)) {
        // What the bracket sets of a draw, as far as a listed draw's pieces and its call read it.
        d->extend = 0;
        d->emitted = 0;
        d->refused = 0;
        d->callVertex = d->callBatch = 0xFFFFFFFFu;
        d->index = 0;
        d->listed = true;
        d->fasts++;
        if (d->lastView[0] != 0) d->fastMoveds++;
        dpCheckBegin((CtrRenderer*) renderer, d, draw);
        return moves != nullptr ? dpWhole((CtrRenderer*) renderer, d, draw) : (uint32_t) CTR_PLACE_PIECES;
    }
    d->once = draw->once || (d->replayAll && draw->extend == 0 && draw->target == 0);
    d->onceGame = draw->once;
    d->many = draw->pieces > 1;
    d->extend = draw->extend;
    d->emitted = 0;
    d->ink = draw->ink;
    memcpy(d->bounds, draw->bounds, sizeof(d->bounds));
    d->callVertex = d->callBatch = 0xFFFFFFFFu;
    d->refused = 0;
    if (draw->call == 6) d->clears++;
    dpDrawCalls((CtrRenderer*) renderer, d, draw);
    if (draw->target != 0 || draw->call == 6 || draw->pieces == 0) {
        // The draw is made by the producer's own entry, with no piece (a clear, a draw on a surface), or it has no
        // piece at all: what a kind holds open is ended first (a group run ends at a draw outside it: compose.h). Its
        // refusal is the frame's (the draw itself is made as the game asked), and no piece's answer carries it to the
        // producer (CtrDrawpath_frameRefusal).
        if (d->open != 0 && d->refused == 0) {
            uint32_t got = dpOthers((CtrRenderer*) renderer, d, DP_KINDS);
            if (got >= CTR_PLACE_NO_GROUP) {
                for (uint32_t k = 0; DP_KINDS > k; k++)
                    if (dpKinds[k].end != nullptr) dpKinds[k].end((CtrRenderer*) renderer, d);
                d->refused = (uint8_t) dpRefuse((CtrRenderer*) renderer, d, got);
            }
        }
        if (draw->target != 0 || draw->call == 6) dpLeave((CtrRenderer*) renderer, d);
    }
    // Stage 1b: the draw's pieces are known here and each is a plain move: one set, the call made once.
    d->listed = false;
    d->index = 0;
    // (Not while a kind holds something open: its `other` is called piece by piece.)
    // (A draw with a target, a clear or an extension is the producer's own entry, not a listing refused.)
    const bool asks = (moves != nullptr || draw->list != nullptr) && draw->pieces != 0 && draw->target == 0 && draw->call != 6 && draw->extend == 0;
    if (asks && d->defer && d->side != nullptr && d->open == 0 && DP_LIST >= draw->pieces && d->refused == 0 && !d->replayAll && !d->edge &&
        d->volume == 0 && d->xform == 0) {
        // (Not the draw the equal-draw test took above: what is kept is dropped until this draw's is.)
        uint32_t n = 0, off = DP_OFFS;
        bool ok = true, inside = true, moved = false, cuts = false;
        uint32_t ans = 0; // dpWholeIn's answers in the draw, a bit each (counted once a draw when it is listed)
        d->lastN = 0;
        d->nextSet = false;
        // A move (the seam: CtrPlaceDraw.moves) or a piece, one loop: a put each. (A put cache keyed by the producer's
        // placement and copy was built and measured: a hit cost about what dpWhere does, and its code
        // raised Asgore 2424's misses. Not kept.)
        for (uint32_t i = 0; ok && draw->pieces > i; i++) {
            uint32_t panel;
            const int16_t* clip;
            float mx, my;
            bool row; // (the reaction row's piece, CTR_PLACE_WIDE_ROW: dpWide and dpWholeIn)
            d->hows[i] = 0;
            if (moves != nullptr) {
                const CtrPlaceMove* q = &moves[i];
                panel = q->panel, clip = q->clip, mx = q->dx, my = q->dy, row = (q->flags & CTR_PLACE_MOVE_WIDE_ROW) != 0;
                ok = q->op == CTR_PLACE_TRANSLATE && q->alpha == 255; // (dpKind's DP_MOVE: a move's matrix is the identity)
            } else {
                const CtrPlacePiece* p = &draw->list[i];
                panel = p->panel, clip = p->clip, mx = p->m[4], my = p->m[5], row = (p->flags & CTR_PLACE_WIDE_ROW) != 0;
                ok = p->op == CTR_PLACE_TRANSLATE && dpKind(p, 0, 0) == DP_MOVE;
            }
            if (!ok || panel > CTR_PLACE_BOTTOM || n >= DP_SET) {
                off = ok && panel <= CTR_PLACE_BOTTOM ? DP_OFF_SET_FULL : DP_OFF_NOT_MOVE;
                ok = false;
                break;
            }
            DpPut* o = &d->next[n];
            DpPut m[DP_WIDE];
            uint32_t mn = 0;
            if (dpWhereAt((CtrRenderer*) renderer, d, panel, clip, mx, my, o) != 0) {
                off = DP_OFF_WHERE;
                ok = false;
                break;
            }
            // (dpPutInside reads the clip the panel shows: before dpWide leaves the application target's part.)
            bool in = dpPutInside(o);
            // The sides the clip reaches (dpWide's c[]): one the draw's ink keeps it from putting is the ink's say.
            bool side = dpSide(o);
            uint32_t reach = !side ? 0u : (o->ox > o->clip[0] && o->clip[2] > 0 ? 1u : 0u) | (o->clip[2] > o->ox + o->w && o->w + 2 * o->ox > o->clip[0] ? 2u : 0u);
            if (side && dpWide((CtrRenderer*) renderer, d, o, mx, my, row, m, &mn) != 0) {
                off = DP_OFF_NOT_PLAIN; // (a clip past its target: the piece path refuses it and says so)
                ok = false;
                break;
            }
            // A whole move by the projection cut at the moved view (dpWholeIn): its second put, the projection's, is
            // the one the projection moves. In a draw of two moves the set is three or four puts, of as many views,
            // which dpCullOf's box holds (G255's strips: row 0's top move cut, its bottom one apart from the view).
            bool whole = (o->how & 0xFu) == DP_HOW_WHOLE;
            uint32_t cut = DP_IN_NONE;
            DpPut* x = o;
            if (whole) {
                // (After dpWide's side puts, whose parts inside the view dpWide cut alike: dpSidesCan's order.)
                cut = dpWholeIn((CtrRenderer*) renderer, o, &m[mn], mx, my, row);
                if (cut == DP_IN_CUT) x = &m[mn++], cuts = true;
                ans |= 1u << cut;
            }
            if (!dpPutPlain(x)) {
                // A move by the projection that the packets can draw, in a draw of one or two moves: the moved set,
                // taken whole (dpWhole; the conditions after the loop). Anything else: a clip past its target, or a
                // draw of more moves. (drawpath_emptyevery never empties one: under drawpath_movesoff the same draw
                // is asked piece by piece.)
                if (moves == nullptr || draw->pieces > 2 || emptied || !dpPutPacket(x) || d->projOff || (draw->pieces > 1 && !dpSame(x->a, dpNone, 4)) ||
                    (x != o && !dpPutPacket(o))) {
                    off = DP_OFF_NOT_PLAIN;
                    ok = false; // (the immediate way says so on the log)
                    break;
                }
                if (x->clip[0] < x->clip[2] && x->clip[1] < x->clip[3]) moved = true;
            }
            // Whether the draw's ink bounds had a say in the put (dpWhere's `out`: a side of the clip past the moved
            // view, which only the bounds can excuse). Not for a move the projection carries whole: cut at the moved
            // view (dpWholeIn), its puts are the corner's pixels inside the view and the projection's outside, right
            // for any ink, as a later draw of the same moves under them is (the equal-draw test). One left whole
            // because its part outside is not one rectangle, or under a projection dpCullOf cannot bound, is not: the
            // projection's pixels inside the view are not the corner's (dpwhole), so its draw is not kept. (A part of a
            // pixel is the projection's either way; a clip apart from the view shows the projection's alone.) Nor is
            // one with a side the clip reaches and dpWide put nothing of, its ink past the side: a later draw of the
            // same moves with ink there would find no put for it (below); nor one whose side dpWide left whole under
            // the projection inside the moved view (its DP_IN_KEPT, below).
            if (!in && !(whole && cut != DP_IN_KEPT && cut != DP_IN_PROJ)) inside = false;
            int32_t wx = o->gx + o->ox, wy = o->gy; // (the moved view, for a whole move by whole pixels)
            // Empty main clips leave their slot for the first margin put. Keep the original view for later puts.
            int32_t vx = wx + o->w, vy = wy + o->h;
            bool pixels = whole && (float) wx == mx && (float) wy == my;
            // (Empty clips are not put, as dpSet draws nothing of them. dpWide's side puts follow the piece's own.)
            bool any = o->clip[0] < o->clip[2] && o->clip[1] < o->clip[3];
            if (any) n++;
            for (uint32_t j = 0; mn > j; j++) {
                if (m[j].panel == DP_MARGIN) reach &= m[j].ox < 0 ? ~1u : ~2u;
                if (m[j].clip[1] >= m[j].clip[3]) continue;
                if (n >= DP_SET) {
                    off = DP_OFF_SET_FULL;
                    ok = false;
                    break;
                }
                // A side put the projection moves: as the piece's own above (the moved set, a draw of one or two
                // moves, the packets'), and it makes the set a moved one even when the piece's own put is empty.
                if (m[j].panel == DP_MARGIN && !dpPutPlain(&m[j])) {
                    if (moves == nullptr || draw->pieces > 2 || emptied || !dpPutPacket(&m[j]) || d->projOff ||
                        (draw->pieces > 1 && !dpSame(m[j].a, dpNone, 4))) {
                        off = DP_OFF_NOT_PLAIN;
                        ok = false;
                        break;
                    }
                    moved = true;
                    if (pixels && vx > m[j].clip[0] && m[j].clip[2] > wx && vy > m[j].clip[1] && m[j].clip[3] > wy) inside = false;
                }
                d->next[n++] = m[j];
                any = true;
            }
            if (reach != 0) inside = false;
            if (any) d->hows[i] = (uint8_t) ((cut == DP_IN_CUT ? DP_HOW_IN : o->how) | DP_HOW_SET);
        }
        // One set draws every batch under it once per put, put by put; the piece path draws each call under each
        // piece in turn. The two leave the same last writer only where no two puts' writes meet, so two puts on one
        // panel whose clips intersect are asked piece by piece (with offsets 0 and +1 on one panel, the set leaves
        // the first draw's pixel where the piece path leaves the second's). Disjoint clips write disjoint pixels.
        // (`next` holds non-empty clips only; a put's writes are inside its clip.)
        for (uint32_t i = 0; ok && n > i; i++)
            for (uint32_t j = i + 1; n > j; j++) {
                const DpPut *a = &d->next[i], *b = &d->next[j];
                if (a->panel == b->panel && (a->clip[2] < b->clip[2] ? a->clip[2] : b->clip[2]) > (a->clip[0] > b->clip[0] ? a->clip[0] : b->clip[0]) &&
                    (a->clip[3] < b->clip[3] ? a->clip[3] : b->clip[3]) > (a->clip[1] > b->clip[1] ? a->clip[1] : b->clip[1])) {
                    off = DP_OFF_MEET;
                    ok = false;
                    break;
                }
            }
        if (ok && moved) {
            // The moved set: the projection can carry a move now, and its puts are on two panels, or include a whole
            // move cut at its view (in either case the order between their packets shows nowhere: DP_OFF_MEET above),
            // under a projection dpCullOf can bound.
            const C3D_Mtx* pj = &((CtrRenderer*) renderer)->projection;
            ok = dpProjOk((CtrRenderer*) renderer, d) &&
                 (2 > n || ((d->next[0].panel != d->next[1].panel || cuts) && pj->r[3].x == 0.0f && pj->r[3].y == 0.0f && pj->r[3].z == 0.0f && pj->r[3].w > 0.0f));
            d->wholeMoved = ok;
            if (!ok) off = DP_OFF_MOVED_SET;
        }
        if (!ok) {
            d->off[off]++;
            if (moves != nullptr) d->off[DP_OFF_WHOLE]++;
        }
        // (A batch of rows is certified under the puts before any is in force, or it is not listed.)
        if (ok && __builtin_expect(d->rows != nullptr, 0)) ok = dpRowsSure((CtrRenderer*) renderer, d, n, moved);
        if (ok && emptied) {
            // (drawpath_emptyevery: every put of the draw empty, and nothing kept for the equal-draw test.)
            memset(d->hows, 0, sizeof(d->hows));
            n = 0;
        }
        if (ok) {
            d->listed = true;
            for (uint32_t i = DP_IN_CUT; ans >> i != 0; i++) d->ins[i] += ans >> i & 1u;
            d->nextN = (uint8_t) n;
            if (!inside) d->bound++;
            else if (!d->fastOff && !emptied) {
                if (moves != nullptr) memcpy(d->last, moves, draw->pieces * sizeof(CtrPlaceMove));
                else
                    for (uint32_t i = 0; draw->pieces > i; i++) dpLastWords(&draw->list[i], d->last[i]);
                d->lastN = draw->pieces;
                d->lastMoves = moves != nullptr;
                d->lastView[0] = d->lastView[1] = 0;
                if (d->wholeMoved) {
                    // (dpWhereAt read a camera for each moved put: it is there.)
                    GMLCamera* camera = Runner_getCameraForView(((CtrRenderer*) renderer)->base.runner, 0);
                    d->lastView[0] = camera->viewWidth;
                    d->lastView[1] = camera->viewHeight;
                }
            }
        }
    } else if (asks) {
        d->off[d->open != 0 ? DP_OFF_OPEN : draw->pieces > DP_LIST ? DP_OFF_LONG : DP_OFF_GATED]++;
        if (moves != nullptr) d->off[DP_OFF_WHOLE]++;
    }
    if (__builtin_expect(d->rows != nullptr, 0) && !d->listed) return CTR_PLACE_PIECES; // (nothing is begun)
    // For a draw asked piece by piece, preflight the moves before dpPiece emits the first one.
    // Keep this separate from a kind's refusal. The cameras may still cut a refusing clip and recheck the
    // resulting pieces before dpPiece; only their successful pre-pass can supersede this answer.
    if (asks && !d->listed && draw->pieces > 1 && d->refused == 0 && d->xform == 0)
        d->moveRefusal = (uint8_t) dpDrawCan((CtrRenderer*) renderer, d, draw);
    dpCheckBegin((CtrRenderer*) renderer, d, draw);
    return d->listed && moves != nullptr ? dpWhole((CtrRenderer*) renderer, d, draw) : (uint32_t) CTR_PLACE_PIECES;
}

// drawpath_xform's transform (a test): a piece of the move kind's, its m taken through L about its clip's centre c
// (panel pixels): m' = c + L (m - c). True: `out` holds it.
static DP_CODE bool dpXform(const DpState* d, const CtrPlacePiece* p, CtrPlacePiece* out) {
    static const float L[5][4] = {
        { 2.0f, 0.0f, 0.0f, 2.0f },   // twice the size
        { 0.0f, 1.0f, -1.0f, 0.0f },  // a quarter turn (x' = -y, y' = x about the centre)
        { -1.0f, 0.0f, 0.0f, 1.0f },  // mirrored left to right
        { 1.25f, 0.0f, 0.5f, 1.25f }, // a shear with a scale: no axis kept
        { 0.5f, 0.0f, 0.0f, 0.5f },   // half the size
    };
    if (d->xform == 0 || d->xform > 5 || p->op != CTR_PLACE_TRANSLATE || p->panel > CTR_PLACE_BOTTOM || p->alpha != 255 || d->extend != 0 ||
        p->m[0] != 1.0f || p->m[1] != 0.0f || p->m[2] != 0.0f || p->m[3] != 1.0f || (d->once != 0 && d->emitted != 0))
        return false;
    const float* l = L[d->xform - 1];
    float cx = 0.5f * (float) (p->clip[0] + p->clip[2]), cy = 0.5f * (float) (p->clip[1] + p->clip[3]);
    *out = *p;
    // L as m's words: x' = l0 x + l2 y, y' = l1 x + l3 y (m's own linear part is the identity).
    out->m[0] = l[0];
    out->m[1] = l[1];
    out->m[2] = l[2];
    out->m[3] = l[3];
    float tx = p->m[4] - cx, ty = p->m[5] - cy;
    out->m[4] = cx + l[0] * tx + l[2] * ty;
    out->m[5] = cy + l[1] * tx + l[3] * ty;
    return true;
}

// The seam copies admit a region the frame draws twice (z_seamcopy.c), and a draw whose call is made once for each
// of its pieces draws its regions that many times: under this backend one game draw is one use of each region. The
// regions the frame has seen are noted before the first call of a draw of several pieces and put back before each
// later call of the same draw, so every call of one draw meets what its first met. The texture cache itself is not
// changed. (Group 255's sweep: 1,622 copies made without this, 52 with it; the pictures are the same.)
#ifdef SEAM_COPY
_Static_assert(sizeof(((DpState*) 0)->seamSeen) == sizeof(CtrSeam_drawn.seen), "the seen regions' table");
static DP_CODE void dpSeamOnce(DpState* d) {
    if (d->emitted == 0) {
        memcpy(d->seamSeen, CtrSeam_drawn.seen, sizeof(d->seamSeen));
    } else {
        memcpy(CtrSeam_drawn.seen, d->seamSeen, sizeof(d->seamSeen));
        d->seamBacks++;
    }
}
#endif

static DP_CODE uint32_t dpPiece(Renderer* renderer, const CtrPlacePiece* p) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    DpState* d = dpState;
    if (d == nullptr || !d->live) return CTR_PLACE_NO_STATE;
    d->pieces++;
    if (d->listed) {
        // A piece of a set: the first makes the call under all of them. (No test's change of the piece applies: a
        // draw is not listed under one.)
        uint32_t i = d->index++, got = CTR_PLACE_DONE;
        d->how = DP_LIST > i ? d->hows[i] : 0;
        d->kinds[DP_MOVE]++;
        if (d->how == 0) d->empties++;
        if (i == 0 && d->nextN != 0) {
            if (d->setOn && d->nextSet) d->sames++; // (dpSetOn's own first answer, without the call)
            else dpSetOn(r, d);
            got = CTR_PLACE_EMIT;
            d->emitted++;
            d->callVertex = r->vertexCount;
            d->callBatch = r->batchStart;
            d->callRing = r->vertexCount - r->vertexUsed;
#ifdef CTRPORT_M0B
            dpCoverVertex = UINT32_MAX;
#endif
        }
        DP_CHECK_PIECE(r, p, got, DP_MOVE);
        return got;
    }
    if (d->moveRefusal != 0) d->refused = d->moveRefusal;
    uint32_t kind = DP_KINDS, got = CTR_PLACE_EMIT;
    d->how = DP_HOW_NONE;
    CtrPlacePiece edged;
    if (d->edge && p->panel == CTR_PLACE_BOTTOM && p->op == CTR_PLACE_TRANSLATE && 0.0f > p->m[5] && TOP_SCREEN_H > p->clip[3] &&
        (float) p->clip[3] == (float) TOP_SCREEN_H + p->m[5]) {
        edged = *p;
        edged.clip[3] = TOP_SCREEN_H;
        p = &edged;
    }
    CtrPlacePiece turned;
    if (d->xform != 0 && dpXform(d, p, &turned)) p = &turned;
    uint32_t other = CTR_PLACE_DONE;
    if (d->refused == 0 && p->op == CTR_PLACE_PASS) {
        if (d->open != 0) other = dpOthers(r, d, DP_KINDS);
        if (other == CTR_PLACE_DONE) {
            dpLeave(r, d);
            d->passes++;
        }
    }
    if (d->refused != 0 || p->op != CTR_PLACE_PASS || other != CTR_PLACE_DONE) {
        got = other != CTR_PLACE_DONE ? other : d->refused != 0 ? d->refused : dpAskLive(r, d, p, &kind);
        // What a kind holds open ends before another kind's piece, but a group run's: a panel's piece of its draws is
        // drawn as it comes (dpGroupAside; the run ends at the game's draw boundaries).
        if (got == CTR_PLACE_DONE && d->open != 0 && !(kind != DP_GROUP && d->open == 1u << DP_GROUP && dpGroupAside(d, p)))
            got = dpOthers(r, d, kind);
        if (got == CTR_PLACE_DONE) got = dpKinds[kind].piece(r, d, p);
        if (got >= CTR_PLACE_NO_GROUP) {
            // The interval ends here: what a kind still holds (a run) is its to show or drop first.
            for (uint32_t k = 0; DP_KINDS > k; k++)
                if (dpKinds[k].end != nullptr) dpKinds[k].end(r, d);
            got = dpRefuse(r, d, got);
            d->answered = true;
        } else {
            d->kinds[kind]++;
            if (got == CTR_PLACE_EMIT) {
#ifdef SEAM_COPY
                if (d->seamOnce && d->many) dpSeamOnce(d);
#endif
                d->emitted++;
                d->callVertex = r->vertexCount;
                d->callBatch = r->batchStart;
                d->callRing = r->vertexCount - r->vertexUsed;
#ifdef CTRPORT_M0B
                dpCoverVertex = UINT32_MAX;
#endif
            }
        }
    }
    DP_CHECK_PIECE(r, p, got, kind);
    return got;
}

#ifdef CTRPORT_DRAWCHECK
// drawpath_boundscheck: the draw taken whole at this bracket, its call's vertices (the game's projection: world units,
// the view's camera to PC pixels, as dpWhereAt reads it) against the bounds the backend got, on the sides its ink
// names. Half a pixel is allowed: ink past that can light a pixel centre the bounds said it would not.
static __attribute__((noinline, cold)) void dpBoundsCheck(CtrRenderer* r, DpState* d) {
    if (d->callVertex == 0xFFFFFFFFu || (d->bInk & 0xFu) == 0) return; // (no call made, or no side the bounds decide)
    GMLCamera* camera = r->base.runner != nullptr ? Runner_getCameraForView(r->base.runner, 0) : nullptr;
    int32_t ox, w, h;
    if (d->callRing != r->vertexCount - r->vertexUsed || d->callVertex > r->vertexCount || camera == nullptr || 0 >= camera->viewWidth ||
        0 >= camera->viewHeight || camera->viewAngle != 0.0f || dpPanelAt(r, CTR_PLACE_TOP, &ox, &w, &h) != 0) {
        d->bUnchecked++;
        return;
    }
    float sx = (float) w / (float) camera->viewWidth, sy = (float) h / (float) camera->viewHeight, over = 0.0f;
    uint32_t ink = d->bInk;
    for (uint32_t v = d->callVertex; r->vertexCount > v; v++) {
        const CtrVertex* q = &r->vertices[v];
        float px = (q->x - camera->viewX) * sx, py = (q->y - camera->viewY) * sy;
        if ((ink & 1) != 0 && d->bBounds[0] - px > over) over = d->bBounds[0] - px;
        if ((ink & 2) != 0 && d->bBounds[1] - py > over) over = d->bBounds[1] - py;
        if ((ink & 4) != 0 && px - d->bBounds[2] > over) over = px - d->bBounds[2];
        if ((ink & 8) != 0 && py - d->bBounds[3] > over) over = py - d->bBounds[3];
    }
    d->bChecked++;
    if (over > d->bMax) d->bMax = over;
    if (over > 0.5f) d->bOver++;
    if (over > 0.5f && d->bLogged++ < 16)
        logInfo("drawpath: bounds: draw %u (ink %u, %u vertices%s) reaches %.2f px past its bounds (%.1f %.1f %.1f %.1f)\n",
                (unsigned) d->draws, (unsigned) ink, (unsigned) (r->vertexCount - d->callVertex),
                d->wholeMoved ? ", a move by the projection" : "", (double) over, (double) d->bBounds[0], (double) d->bBounds[1],
                (double) d->bBounds[2], (double) d->bBounds[3]);
}
#endif

#if defined(CTRPORT_STRIPFRONT)
#include "ctr_drawpath_rows.inc"
#else
static bool dpRowsSure(CtrRenderer* r, DpState* d, uint32_t n, bool moved) { return (void) r, (void) d, (void) n, (void) moved, false; }
#endif

static DP_CODE void dpEndDraw(Renderer* renderer) {
    DpState* d = dpState;
    if (d == nullptr || !d->live) return;
    // A group run open past a draw with no GROUP piece of its mask ends here, after that draw's pieces (none of them
    // meets the run's copies: dpGroupShow's order test). Its refusal is the frame's: no piece's answer carries it.
    if ((d->open >> DP_GROUP & 1u) != 0 && d->refused == 0) {
        uint32_t got = dpGroupDrawEnd((CtrRenderer*) renderer, d);
        if (got >= CTR_PLACE_NO_GROUP) {
            for (uint32_t k = 0; DP_KINDS > k; k++)
                if (dpKinds[k].end != nullptr) dpKinds[k].end((CtrRenderer*) renderer, d);
            dpRefuse((CtrRenderer*) renderer, d, got);
        }
    }
#ifdef CTRPORT_DRAWCHECK
    if (d->whole) {
        if (d->boundsCheck) dpBoundsCheck((CtrRenderer*) renderer, d);
        // (The listed branch logs a set's later pieces after the call: here, after it too.)
        for (uint32_t i = 1; d->index > i; i++) {
            CtrPlacePiece p;
            dpMoveAsPiece(&d->wholeMoves[i], &p);
            d->how = d->hows[i];
            DP_CHECK_PIECE((CtrRenderer*) renderer, &p, CTR_PLACE_DONE, DP_MOVE);
        }
        d->whole = false;
    }
#endif
    DP_CHECK_END((CtrRenderer*) renderer);
}

static DP_CODE void dpEndFrame(Renderer* renderer) {
    DpState* d = dpState;
    if (d == nullptr || !d->live) return;
    bool whole = d->mine;
    for (uint32_t k = 0; DP_KINDS > k; k++)
        if (dpKinds[k].end != nullptr) dpKinds[k].end((CtrRenderer*) renderer, d);
    // A kind that could not end what it held (a group run not shown: DP_GROUP_RUN_LOST_AT_END) took the frame from
    // this backend (`mine` off): a refusal, the frame's, which the producer reads (CtrDrawpath_frameRefusal).
    uint32_t lost = dpGroupLostTake(d);
    if (whole && !d->mine) {
        d->refusals++;
        if (d->refusal == 0) d->refusal = lost != 0 ? lost : (uint32_t) CTR_PLACE_NO_GROUP;
    }
    dpLeave((CtrRenderer*) renderer, d);
    // (Leaving takes a moved set's cull view off. One still in force here would cull the frames that follow by it.)
    if (((CtrRenderer*) renderer)->cullView != &((CtrRenderer*) renderer)->projection) {
        ((CtrRenderer*) renderer)->cullView = &((CtrRenderer*) renderer)->projection;
        d->movedSet = false;
        d->cullStale++;
    }
    dpSplice((CtrRenderer*) renderer, d, DP_SPLICE_END);
    if (d->sideFrame > d->sideFrameMost) d->sideFrameMost = d->sideFrame;
    d->sideFrame = 0;
    d->live = false;
    if (4 > d->logged || d->frames >= 256u) {
        d->logged++;
        if (d->defer) {
            logInfo("drawpath: sets: %u frames: %u sets put in force, %u draws under the set before them, %u packets in the command buffer (%u with their own viewport or scissor words), %u in the side stream (%u), %u batches the immediate way, %u pieces with an empty scissor; splices: %u at the frame's end, %u before a draw through citro3d, %u before a command list's end, %u for room, %u at a hazard; %u side streams lost, %u draws through citro3d under a set\n",
                    (unsigned) d->frames, (unsigned) d->sets, (unsigned) d->sames, (unsigned) d->packets[0], (unsigned) d->keys[0], (unsigned) d->packets[1],
                    (unsigned) d->keys[1], (unsigned) d->slows, (unsigned) d->noInk, (unsigned) d->splices[DP_SPLICE_END], (unsigned) d->splices[DP_SPLICE_STATE],
                    (unsigned) d->splices[DP_SPLICE_SPLIT], (unsigned) d->splices[DP_SPLICE_ROOM], (unsigned) d->splices[DP_SPLICE_HAZARD], (unsigned) d->lost, (unsigned) d->strays);
            logInfo("drawpath: sets: the side stream: %u words spliced in, %u at most at one splice (room %u), %u at most in one frame\n",
                    (unsigned) d->sideSum, (unsigned) d->sideMost, (unsigned) DP_SIDE_WORDS, (unsigned) d->sideFrameMost);
            d->sideSum = d->sideMost = d->sideFrameMost = 0;
            const uint32_t* w = d->why;
            logInfo("drawpath: sets: the immediate way by cause: %u the slow word or no blend word, %u no keys, %u a set the packets cannot draw, %u a mode of the renderer's, %u the program, %u the projection or the view, %u the flicker word, %u citro3d's state not clean, %u its flags (%x over them), %u no room or no indices, %u the projection due, %u texture units, %u the side stream full; %u packets' batches; %u binds written here\n",
                    (unsigned) w[DP_WHY_WORD], (unsigned) w[DP_WHY_KEYS], (unsigned) w[DP_WHY_SET], (unsigned) w[DP_WHY_MODE], (unsigned) w[DP_WHY_PROGRAM],
                    (unsigned) w[DP_WHY_VIEW], (unsigned) w[DP_WHY_FLICKER], (unsigned) w[DP_WHY_CLEAN], (unsigned) w[DP_WHY_FLAGS], (unsigned) d->whyFlags,
                    (unsigned) w[DP_WHY_ROOM], (unsigned) w[DP_WHY_UNIFORM], (unsigned) w[DP_WHY_UNITS], (unsigned) w[DP_WHY_SIDE], (unsigned) w[DP_WHY_NONE],
                    (unsigned) d->bindsNow);
            logInfo("drawpath: sets: citro3d's state sent here before a batch's packets: %u its state not clean, %u its flags, %u the projection due\n",
                    (unsigned) d->sent[DP_WHY_CLEAN], (unsigned) d->sent[DP_WHY_FLAGS], (unsigned) d->sent[DP_WHY_UNIFORM]);
            memset(d->sent, 0, sizeof(d->sent));
            memset(d->why, 0, sizeof(d->why));
            d->whyFlags = d->bindsNow = 0;
            logInfo("drawpath: equal draws: %u listed at the compare with the draw before (%u moved sets; %u passed by for the camera's view size), %u listed draws whose placement the ink's bounds decide\n",
                    (unsigned) d->fasts, (unsigned) d->fastMoveds, (unsigned) d->viewMisses, (unsigned) d->bound);
            d->fasts = d->bound = d->fastMoveds = d->viewMisses = 0;
            const uint32_t* f = d->off;
            logInfo("drawpath: seam: %u draws of moves taken whole at their bracket (%u of them with every put empty, %u a moved set, %u of those of two puts; %u sets of two every quad kept); asked piece by piece: DP_LISTING_KIND_OPEN %u, DP_LISTING_OVER_LIST %u, DP_LISTING_GATED %u, DP_LISTING_NOT_A_MOVE %u, DP_LISTING_SET_FULL %u, DP_LISTING_WHERE_REFUSED %u, DP_LISTING_NOT_PLAIN %u, DP_LISTING_PUTS_MEET %u, DP_MOVED_SET_REFUSED %u; of them draws of moves, DP_WHOLE_REFUSED %u\n",
                    (unsigned) d->wholes, (unsigned) d->wholeNones, (unsigned) d->wholeMoveds, (unsigned) d->wholeTwos, (unsigned) d->cullAll,
                    (unsigned) f[DP_OFF_OPEN], (unsigned) f[DP_OFF_LONG], (unsigned) f[DP_OFF_GATED], (unsigned) f[DP_OFF_NOT_MOVE], (unsigned) f[DP_OFF_SET_FULL],
                    (unsigned) f[DP_OFF_WHERE], (unsigned) f[DP_OFF_NOT_PLAIN], (unsigned) f[DP_OFF_MEET], (unsigned) f[DP_OFF_MOVED_SET], (unsigned) f[DP_OFF_WHOLE]);
            d->wholes = d->wholeNones = d->wholeMoveds = d->wholeTwos = d->cullAll = 0;
            memset(d->off, 0, sizeof(d->off));
#ifdef CTRPORT_DRAWCHECK
            if (d->boundsCheck) {
                logInfo("drawpath: bounds check: %u draws taken whole checked, %u past their bounds (more than half a pixel), %u not checkable; the most past %.2f px\n",
                        (unsigned) d->bChecked, (unsigned) d->bOver, (unsigned) d->bUnchecked, (double) d->bMax);
                d->bChecked = d->bOver = d->bUnchecked = 0;
                d->bMax = 0.0f;
            }
#endif
            logInfo("drawpath: projections: %u moved puts as sets of one, %u projections worked out, their rows written %u times in the command buffer and %u in the side stream, the context's rows %u and %u\n",
                    (unsigned) d->projSets, (unsigned) d->projMade, (unsigned) d->projPuts[0], (unsigned) d->projPuts[1], (unsigned) d->projCtx[0],
                    (unsigned) d->projCtx[1]);
            d->projSets = d->projMade = d->projPuts[0] = d->projPuts[1] = d->projCtx[0] = d->projCtx[1] = 0;
            logInfo("drawpath: whole moves cut at the moved view: %u (the corner inside it, the projection outside); left whole: %u a part of a pixel, %u apart from the view (expected), DP_WHOLE_KEPT %u (the part outside not one rectangle), DP_WHOLE_PROJ %u (a projection the cull view cannot bound); %u the corner's whole (side puts the rest)\n",
                    (unsigned) d->ins[DP_IN_CUT], (unsigned) d->ins[DP_IN_PART], (unsigned) d->ins[DP_IN_APART], (unsigned) d->ins[DP_IN_KEPT],
                    (unsigned) d->ins[DP_IN_PROJ], (unsigned) d->ins[DP_IN_ALL]);
            memset(d->ins, 0, sizeof(d->ins));
            logInfo("drawpath: cull view: %u made for a moved set (the renderer's projection left the game's), %u followed a projection set under one, %u still in force at a frame's end\n",
                    (unsigned) d->culls, (unsigned) d->cullMoves, (unsigned) d->cullStale);
            d->culls = d->cullMoves = 0;
            logInfo("drawpath: seam copies: %u later calls of a draw met what its first met\n", (unsigned) d->seamBacks);
            d->seamBacks = 0;
            d->sets = d->sames = d->packets[0] = d->packets[1] = d->keys[0] = d->keys[1] = d->slows = d->noInk = 0;
            memset(d->splices, 0, sizeof(d->splices));
        }
        logInfo("drawpath: %u of the game's queries before a draw kept that the PC view would drop\n", (unsigned) d->asked);
        d->asked = 0;
        uint32_t hazards = 0;
        for (uint32_t k = 0; DP_HAZARDS > k; k++) hazards += d->hazards[k];
        logInfo("drawpath: %u frames: %u draws, %u pieces (move %u fill %u group %u transform %u alpha %u replay %u), %u placements set, %u binds, %u part-pixel moves, %u moved by the projection (ink past the view), %u transforms (%u under the game's scissor), %u left, %u empty, %u passed, %u clips past a target, %u hazards under a placement, %u refused; %u clears, %u on a kind's target, %u viewports under the wider volume (%u not), %u blend words left to the next draw\n",
                (unsigned) d->frames, (unsigned) d->draws, (unsigned) d->pieces, (unsigned) d->kinds[DP_MOVE], (unsigned) d->kinds[DP_FILL],
                (unsigned) d->kinds[DP_GROUP], (unsigned) d->kinds[DP_TRANSFORM], (unsigned) d->kinds[DP_ALPHA], (unsigned) d->kinds[DP_REPLAY],
                (unsigned) d->places, (unsigned) d->binds, (unsigned) d->parts, (unsigned) d->outs, (unsigned) d->turns, (unsigned) d->cut,
                (unsigned) d->left, (unsigned) d->empties, (unsigned) d->passes, (unsigned) d->wide, (unsigned) hazards, (unsigned) d->refusals,
                (unsigned) d->clears, (unsigned) d->owns, (unsigned) d->wides, (unsigned) d->narrow, (unsigned) d->blends);
        d->frames = d->draws = d->pieces = d->places = d->binds = d->parts = d->outs = d->turns = d->cut = d->left = d->empties = d->passes = d->refusals = d->clears = d->owns = d->wides = d->narrow = d->blends = 0;
        memset(d->kinds, 0, sizeof(d->kinds));
        memset(d->hazards, 0, sizeof(d->hazards));
        d->wide = d->wide != 0 ? 1 : 0; // its line is said once
        if (d->marginPuts != 0 || d->marginFrames != 0) {
            logInfo("drawpath: PANEL_WIDE: %u side-column puts put in force (%u moves asked piece by piece), %u frames showed the top panel's side columns; every other frame skips their present\n",
                    (unsigned) d->marginPuts, (unsigned) d->marginPieces, (unsigned) d->marginFrames);
            d->marginPuts = d->marginPieces = d->marginFrames = 0;
        }
        dpGroupCounts(d); // the kinds' fallbacks by name, each time they fired over these frames (when any did)
        dpAlphaCounts(d);
    } else if (!d->mine) {
        // A refused frame ends the interval (the producer's rule): the kinds' counts are said now, not left to a
        // summary that may never come.
        dpGroupCounts(d);
        dpAlphaCounts(d);
    }
}

// The refusal of the frame this backend drew last that no piece's answer carried, 0 none: a group run that could
// not be shown at the bracket of a draw with no piece (a clear, a draw on a surface, a draw of no pieces), at the end
// of a draw outside it, or at the frame's end. Such a frame is not this backend's whole (CtrDrawpath_present says
// false); the producer reads this after endFrame and ends the interval as it does at a piece's refusal.
uint32_t CtrDrawpath_frameRefusal(void);
DP_CODE uint32_t CtrDrawpath_frameRefusal(void) {
    return dpState != nullptr && !dpState->answered ? dpState->refusal : 0;
}

// The producer's interval ended (outside a frame): the kinds' counts not yet said are said now.
void CtrDrawpath_intervalEnd(void);
DP_CODE void CtrDrawpath_intervalEnd(void) {
    if (dpState == nullptr) return;
    dpGroupCounts(dpState);
    dpAlphaCounts(dpState);
}

// The present of a frame this backend drew whole: each panel's target on its screen, row for row, nothing moved
// (the pieces are already where the screens show them). False: the frame was not, and the caller presents as today.
extern bool CtrGpu_heldPassGuarded, CtrGpu_heldPanelsReady, CtrGpu_heldBottomLent;
extern uint8_t CtrGpu_heldLender;
// z_savewarn.c (UNDERTALE): who main's yield lent the bottom screen to this frame; weak, so a game without it links.
uint8_t CtrSavewarn_borrow(void) __attribute__((weak));
void CtrGpu_armHeldPass(void);
void CtrDrawpath_guardHeldPass(void);
DP_CODE void CtrDrawpath_guardHeldPass(void) {
    CtrGpu_armHeldPass(); // tagged with this GPU frame: a guard that reaches another frame's end is dropped and said
}

// PANEL_WIDE's present (dpWide): the layer's columns that hold the top panel's side columns, shown at their panel
// columns by bsPresent's own blit, on each top target bsPresent drew. Only in a frame that put a side column: in any
// other the layer's columns there are its clear, black, as the top target's side columns are, so skipping the blit
// is exact.
static DP_CODE void dpMarginPresent(CtrRenderer* r, DpState* d) {
    BsGpu* g = bsGpu;
    CtrSurface* s = bsApp(r);
    if (g == nullptr || g->target == nullptr || s == nullptr) return;
    int32_t w = s->width / 2, h = s->height / 2, ox = (r->topW - w) >> 1;
    float left[4] = { 0.0f, 0.0f, (float) ox, (float) h }, right[4] = { (float) (ox + w), 0.0f, (float) ox, (float) h };
    for (uint32_t eye = 0; 2 > eye; eye++) {
        C3D_RenderTarget* t = eye == 0 ? r->topTarget : r->stereoActive ? r->topRightTarget : nullptr;
        if (t == nullptr) continue;
        bindTarget(r, t, -1);
        blitApp(r, &g->tex, (float) w, 0.0f, (float) ox, (float) h, 0.0f, 0.0f, left, false);
        blitApp(r, &g->tex, (float) (w + ox), 0.0f, (float) ox, (float) h, 0.0f, 0.0f, right, false);
    }
    d->marginFrames++;
}

#ifdef ENABLE_WAD16
#include "ctr_argui_state.h"
#include "ctr_argui_paint.h"
#include "ctr_gspglyph.h"
const GspglyphTable* CtrGspglyph_table(void);
void CtrGspglyph_miss(uint32_t what);
static void dpPresentOverlay(CtrRenderer* r);
#endif

bool CtrDrawpath_present(Renderer* renderer);
DP_CODE bool CtrDrawpath_present(Renderer* renderer) {
    DpState* d = dpState;
    if (d == nullptr) return false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    bool before = r->skipPresent || r->skip.active;
    // A paused present (the options menu, a test's screen: main.c presents the same game frame again, with no Step,
    // Draw or frame of this backend's) after one presented whole: the panels still hold that frame's pieces where the
    // screens show them, so it is presented again the same way. The caller's present would move them by the route's
    // band and lift (bs->place) a second time (Mad Dummy's top 115 rows lower at the command, 140 in
    // an attack). Any other frame without its own pieces is the caller's, as before.
    uint32_t game = renderer->runner != nullptr ? (uint32_t) renderer->runner->frameCount + 1u : 0u;
    bool again = !d->mine && !d->live && !before && game != 0 && d->shownGame == game;
    if (!again && !d->mine) return false;
    if (again) d->marginDrawn = d->shownMargin;
    d->mine = false; if (!again) CTR_PP_DRAWN(); // presentpub (ctr_gpu_queue.h): the draw verdict, a frame this backend drew (not one shown again)
    d->shownGame = game;
    d->shownMargin = d->marginDrawn;
    bool commit = !again && CtrGpu_heldPassGuarded && !before; // (a held pass is a drawn frame's)
    CtrRenderer_bsPresent(renderer, 240, 0, 0);
    // (Only a present that drew: CtrRenderer_bsPresent's checks set skipPresent then, as its flash and cover do.)
    if (d->marginDrawn && !before && r->skipPresent) dpMarginPresent(r, d);
#ifdef ENABLE_WAD16
    if (!before && r->skipPresent && !r->bottomYielded && r->bottomTarget != nullptr) {
#if defined(CTRPORT_M0B)
        if (r->dpLight == DP_LIGHT_DEFER && r->bottomTarget->used) {
            r->dlg.shown = true; // bsBegun's claim, now that the Bottom is the panel's
            r->magnifier.blankSent = 2;
            if (!again) r->dpBattleCandidate = true; // the queue still decides whether this new Bottom publishes
        }
#endif
        dpPresentOverlay(r);
    }
#endif
    d->marginDrawn = false;
    // A held pass is whole when every screen the game has this pass got its panel: the top always, and the bottom
    // unless main has lent it. A lent bottom is not the game's screen: its target is linked to no LCD
    // (configureScreens), and an executed frame presents the top panel alone then too (CtrRenderer_bsPresent). The
    // queue checks the LCDs against this (gpuFinishHeldPass) and names the lender, main's yield's (savewarn's borrow):
    // only the performance test's status while it sets up or settles runs the game under a lend; the options menu and
    // a failed save's warning pause it and give the screen back with a settle frame first (z_savewarn.c), held passes
    // included. Without this, a hold under the test's set-up was handed over.
    if (commit && r->skipPresent && (r->bottomYielded || r->bottomTarget != nullptr) &&
        (!r->stereoActive || (r->topRightTarget != nullptr && r->topRightTarget->used))) {
        CtrGpu_heldPanelsReady = true;
        CtrGpu_heldBottomLent = r->bottomYielded;
        CtrGpu_heldLender = r->bottomYielded && CtrSavewarn_borrow != nullptr ? CtrSavewarn_borrow() : 0;
    }
    return true;
}

// A frame of this backend's that the existing route does not split (a producer that admits a fight the route has no
// table for). The two panels' targets and the bottom screen are still the existing Split's, made by its own calls
// and in its order, as the shop's split makes them (CtrShopsplit's chain):
// - frameStart before the real beginFrame, outside a frame: with `on` on every such frame (true: the targets are
//   made), and with `on` false on the first frame that is not one (the bottom screen goes back to the player's).
//   Never on a frame the route splits itself: the route then owns the same state.
// - frameBegun after the real beginFrame, when frameStart said true: the bottom screen is this frame's, and the
//   bottom panel's target is black. False: the half view changed in beginFrame, and the frame is the game's own
//   (Original); nothing is to be given to the backend in it.
// - CtrDrawpath_present at the frame's end, where the route's present would run: false when a piece was refused in
//   the frame, and the caller then presents as Original does (the frame's picture is then wrong: a counted fault).
// What a frame needs beyond these is in its pieces: no band, lift or seam is passed.
#if defined(ENABLE_WAD16)
int32_t CtrBattlesplit_prepareBsr(Renderer* renderer, bool on);
bool CtrBattlesplit_begunBsr(Renderer* renderer);
bool CtrDrawpath_frameStart(Renderer* renderer, bool on);
bool CtrDrawpath_frameBegun(Renderer* renderer);
DP_CODE bool CtrDrawpath_frameStart(Renderer* renderer, bool on) {
    DpState* d = dpGet();
    if (d == nullptr) return false;
    if (on && !CtrRenderer_bsAllowed(renderer)) on = false;
    if (!on) {
        if (d->own) CtrRenderer_bsLeave8(renderer, false);
        d->own = false;
        return false;
    }
    d->own = true; // a part-made set is still given back
#if defined(CTRPORT_M0B)
    ((CtrRenderer*) renderer)->dpLight = DP_LIGHT_DEFER;
#endif
    return CtrBattlesplit_prepareBsr(renderer, true) > 0;
}

static void dpKeepSwap(CtrRenderer* r); // the Bottom layer's second buffer, for a Step-time read (ctr_renderer.c)
DP_CODE bool CtrDrawpath_frameBegun(Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
#if defined(CTRPORT_M0B)
    bool shown = r->dlg.shown; // bsBegun's speculative claim is not a shown panel, a shown dialogue or a blank sent
    uint8_t blank = r->magnifier.blankSent;
#endif
    if (!CtrBattlesplit_begunBsr(renderer)) return false;
#if defined(CTRPORT_M0B)
    r->dlg.shown = shown;
    r->magnifier.blankSent = blank;
#endif
    dpKeepSwap(r); // before the clear: the buffer the frame before drew is kept as it left it
    CtrRenderer_bsClearLayer(renderer);
    return true;
}
#endif

#if defined(ENABLE_WAD16) && defined(CTRPORT_M0B)
// Guarded room scenes reserve the existing arena before the frame opens. Ownership starts only after
// Step and ends at the next ordinary frame. The panel is the layout's held target, even in Other Off.
static bool dpGuardPrepared __attribute__((section(".bss_probeadmit,\"aw\",%nobits @")));
static bool dpGuardShown __attribute__((section(".bss_probeadmit,\"aw\",%nobits @")));
static C3D_RenderTarget* dpGuardLoan __attribute__((section(".bss_probeadmit,\"aw\",%nobits @")));
DP_CODE bool CtrDrawpath_guardPrepare(Renderer* renderer, bool eligible, bool legacy) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (legacy) {
        dpGuardPrepared = dpGuardShown = false; // native Split already took the arena
        dpGuardLoan = nullptr;
        return false;
    }
    if (!dpGuardShown && dpGuardLoan != nullptr) {
        // The preceding frame sent the blank panel. Detach its output on this frame's side of the GPU boundary.
        if (r->bottomTarget == nullptr && r->topTarget != dpGuardLoan)
            C3D_RenderTargetSetOutput(nullptr, GFX_BOTTOM, GFX_LEFT, BOTTOM_TRANSFER_FLAGS);
        dpGuardLoan = nullptr;
    }
    if (dpGuardPrepared && bsGpu != nullptr && !eligible) {
        bsDropLayer(r, bsGpu);
        free(bsGpu);
        bsGpu = nullptr;
        dpGuardPrepared = false;
    }
    if (!eligible) return false;
    bool ready = bsPrepare(renderer, true, false) > 0;
    dpGuardPrepared = bsGpu != nullptr;
    return ready;
}

DP_CODE bool CtrDrawpath_guardClaim(Renderer* renderer) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    BsGpu* g = bsGpu;
    CtrSurface* app = bsApp(r);
    if (!r->inFrame || r->skip.active || r->bottomYielded || !CtrRenderer_bsAllowed(renderer) ||
        g == nullptr || g->target == nullptr || app == nullptr ||
        app->tex.data != g->appData || app->target != g->appTarget) return false;
    if (r->bottomTarget == nullptr) {
        C3D_RenderTarget* held = CtrLayout_lendBottom(TOP_SCREEN_H, BOTTOM_SCREEN_W, GPU_RB_RGBA8, -1);
        if (held == nullptr) return false;
        C3D_RenderTargetSetOutput(held, GFX_BOTTOM, GFX_LEFT, BOTTOM_TRANSFER_FLAGS);
        r->bottomTarget = held;
        g->ownBottom = held;
        dpGuardLoan = held;
    }
    if (!CtrRenderer_bsBegun(renderer)) return false;
    r->dlg.holdFrames = 0;
    r->dlg.armed = false;
    CtrRenderer_bsClearLayer(renderer);
    dpGuardShown = true;
    return true;
}

DP_CODE bool CtrDrawpath_guardPresent(Renderer* renderer, bool touchWhole) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (!r->inFrame || r->skipPresent || r->skip.active || r->bottomYielded || r->bottomTarget == nullptr) return false;
    if (!touchWhole) return CtrDrawpath_present(renderer) && r->skipPresent;
    CtrSurface* app = bsApp(r);
    if (app == nullptr) return false;
    flushBatch(r);
    // BeginFrame cleared both eyes. Submit them too, so a preceding top picture never lingers.
    bindTarget(r, r->topTarget, -1);
    if (r->stereoActive) bindTarget(r, r->topRightTarget, -1);
    C3D_RenderTargetClear(r->bottomTarget, C3D_CLEAR_ALL, 0x000000FF, 0);
    bindTarget(r, r->bottomTarget, -1);
    float w = (float) app->width * 0.5f, h = (float) app->height * 0.5f;
    float dst[4] = {floorf(((float) BOTTOM_SCREEN_W - w) * 0.5f),
                    floorf(((float) BOTTOM_SCREEN_H - h) * 0.5f), w, h};
    blitApp(r, surfaceTexture(r, r->base.runner->applicationSurfaceId), 0.0f, 0.0f, w, h, 0.0f, 0.0f, dst, false);
    dpPresentOverlay(r);
    r->skipPresent = true;
    return true;
}

DP_CODE void CtrDrawpath_guardOrdinary(Renderer* renderer) {
    if (!dpGuardShown) return;
    dpGuardShown = false;
    CtrRenderer* r = (CtrRenderer*) renderer;
    bool playerBottom = r->display.dialogueBottom || r->display.bottomMode == BOTTOM_MODE_MAGNIFIER;
    if (dpGuardLoan != nullptr && (r->topTarget == dpGuardLoan || (r->bottomTarget == dpGuardLoan && playerBottom))) {
        // Screen setup can assign the held target to a player role while the guard is active.
        if (bsGpu != nullptr && bsGpu->ownBottom == dpGuardLoan) bsGpu->ownBottom = nullptr;
        dpGuardLoan = nullptr;
    }
    // For a player-owned target, the normal present can replace the picture with a dialogue or
    // run its own dialogue release. A temporary target needs an explicit clear before returning it.
    if (r->bottomTarget != nullptr && !r->bottomYielded && r->bottomTarget == dpGuardLoan) {
        // Release a renderer loan with the same blank and backlight sequence as dialogue.
        r->dlg.shown = false;
        r->magnifier.active = false;
        r->magnifier.blankSent = 0;
        C3D_RenderTargetClear(r->bottomTarget, C3D_CLEAR_ALL, 0x000000FF, 0);
        if (__builtin_expect(r->display.bottomMode == BOTTOM_MODE_OFF || r->display.bottomMode == BOTTOM_MODE_CONSOLE, 1))
            bindTarget(r, r->bottomTarget, -1);
        applyBottomBacklight(r);
    } else if (r->bottomTarget == nullptr || r->bottomYielded) {
        r->dlg.shown = false;
        applyBottomBacklight(r);
    }
    if (dpGuardLoan != nullptr) {
        if (r->bottomTarget == dpGuardLoan) r->bottomTarget = nullptr;
        if (bsGpu != nullptr && bsGpu->ownBottom == dpGuardLoan) bsGpu->ownBottom = nullptr;
        // Keep the output until endFrame sends the blank. Prepare detaches it before the next frame.
    }
}
#endif

const CtrPlaceBackend CtrPlace_emitter = { "2 (the draw path)", dpBeginFrame, dpBeginDraw, dpPiece, dpEndDraw, dpEndFrame };
#ifdef CTRPORT_TWOCAM
#include "ctr_drawpath_twocam.inc"
#endif

// ctrRectOutsideView's answer (the game's query before a draw: draw_circle, the room loop's text test rdOutside), given
// the PC view's (`out`). The query comes before the draw's placement. While this backend draws a frame to the
// application image, a piece can show room area past the PC view (a move the projection carries, dpWhereAt's `out`:
// "ink past the view"; the top panel's side columns, dpWide), and which piece will show this draw is not known yet:
// nothing is dropped here, and each piece's own view tests decide under its placement. Otherwise the PC view's answer
// stands (no placement shows anything past it). Counted: the queries the PC view would have dropped.
bool CtrDrawpath_asked(const CtrRenderer* r, bool out);
DP_CODE bool CtrDrawpath_asked(const CtrRenderer* r, bool out) {
    DpState* d = dpState;
    if (!out || d == nullptr || !d->live || r->base.runner == nullptr || r->boundSurface != r->base.runner->applicationSurfaceId) return out;
    d->asked++;
    return false;
}


#ifdef ENABLE_WAD16
// The composer publishes its Bottom transfer before the CPU swap painter.
// Draw the selected counter into that very target instead. Exact glyph cells
// from the CPU font: a tight black backdrop and white horizontal runs.
static DP_CODE void dpPresentOverlay(CtrRenderer* r) {
    if (!(CtrArgui_preparedFlags(GFX_BOTTOM, true) & 2u)) return;
    const GspglyphTable* table = CtrGspglyph_table();
    const ArguiState* argui = &CtrArgui_state;
    uint16_t rows[12] = {0};
    unsigned left = 11, right = 0, top = 12, bottom = 0;
    for (unsigned i = 0; i < 2; ++i) {
        uint8_t ch = (uint8_t) argui->fpsBuf[i];
        if (!gspglyphHas(table, ch)) {
            CtrGspglyph_miss(table == nullptr ? GSPGLYPH_MISS_TABLE : GSPGLYPH_MISS_CHAR + ch);
            return;
        }
        for (unsigned j = 0; j < 12; ++j) rows[j] |= (uint16_t) table->rows[ch-GSPGLYPH_FIRST][j] << (5*i);
    }
    for (unsigned j = 0; j < 12; ++j) if (rows[j]) {
        unsigned l = __builtin_ctz((unsigned) rows[j]), b = 32u - __builtin_clz((unsigned) rows[j]);
        if (l < left) left = l;
        if (b > right) right = b;
        if (j < top) top = j;
        bottom = j + 1;
    }
    if (!right) return;
    unsigned scale = argui->cfg[1] + 1u;
    bindOriginalTarget(r, r->bottomTarget);
    copyState(r);
    screenProjection(r);
    emitRect(r, 2+left*scale, 2+top*scale, 2+right*scale, 2+bottom*scale, (CtrColor){0,0,0,255});
    for (unsigned j = 0; j < 12; ++j) {
        unsigned bits = rows[j];
        while (bits) {
            unsigned x = __builtin_ctz(bits), end = x + 1;
            while (bits & (1u << end)) ++end;
            bits &= ~((1u << end)-1u);
            emitRect(r, 2+x*scale, 2+j*scale, 2+end*scale, 2+(j+1)*scale, (CtrColor){255,255,255,255});
        }
    }
    flushBatch(r);
}
#endif
// Whether CtrDrawpath_smartProjection would return without counting smartPart (no move, a turn, or a move of whole
// pixels). L2's gate (ctr_renderer.c's helper-only CtrSmartgate_thinruleAveraged) refuses a turned quad itself only
// then, so the count is as before. noipa (DP_CODE): the gate's call assumes the full AAPCS clobbers.
DP_CODE bool CtrDrawpath_smartQuiet(const CtrRenderer* r) {
    float sx = 0.0f, sy = 0.0f;
    return dpSmartView(r, &sx, &sy) != nullptr;
}
