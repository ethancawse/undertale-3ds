// The composer on the existing Split route (the M0b adapter, stage A0). Included at the end of z_battlesplit.c, and
// only in a build with CTRPORT_M0B: without that word nothing here is compiled and the build is the base's.
//
// A0: for an encounter the pack declares, the composer (engine/src/compose) answers every game draw, and a draw whose
// answer is the place the existing route gives it is drawn by that answer on the route's two layers; the route's
// present shows them. Every other draw goes the existing way, counted by its reason. The rule is diag/ctr_m0b_rule.h
// (the host tests compile it): the existing route's place for a draw is worked out from that route's own evidence
// (its class word, the bounds its wrapper passes, the frame's place), and the draw is composed only when the
// composer's one piece is that place, so the same call lands on the same layer with the same move whatever its ink.
// Nothing is culled or cut at this stage (the piece of a lifted draw ends at PC's last row: it is that place only for
// a sprite or a filled rectangle whose box ends there or above). A frame of a kind the rule does not know (a tall
// group's, a capture's, a slide's, an entry flight's: m0bRuleFrame) is left to the existing route whole.
// The arena's lift reaches the composer as the NAMED probe "lift", read from the existing route's own place for the
// frame; at A1 the composer's placement takes its place.
//
// --ini compose_m0b = N for the run, else settings.ini's line (a build with this code only):
//   0  off (the default): the existing route, untouched
//   1  compare: the existing route draws every draw. Beside it the composer answers, the rule says what compose
//      mode would do, and after the draw the layers and the move the route really used are read back: a draw the
//      rule would compose that the route placed elsewhere is "wrong", a draw whose worked-out place is not the
//      route's is a "miss" (both must stay 0), and the composer's answer is counted same or differ against the
//      route's final place. Both routers run, so a compare run is never a timing.
//   2  compose: a draw the rule passes is drawn by the composer's answer (the route's own router does not run for
//      it); the others go the existing way and are read back as in 1.
//   3  a TIMING arm, never a picture's evidence: a draw goes by the composer's answer alone, unchecked (no class
//      word, no bounds of the route's, no seam code, no read-back), when the answer is one whole piece
//      (m0bRuleAnswer); any other answer goes the existing way. For a scene whose 1 and 2 runs have passed: what
//      composing costs without the check that 2 pays for each draw.
//   4  a TIMING arm: the existing route for every draw, with the sprite runs off as in 2 and 3 and no answer asked
//      (the frame's tables are still made). What the runs being off costs by itself.
//   5  a TIMING arm: 3's decision for every draw (the same answers, the same layers, the same counts), made on the
//      short path (m0bLeanCore, in .text_m0b_lean beside the composer's hot code): only the operands the composer
//      reads are set, a sprite that is not turned is placed in line, the quad's item is looked up only for a call
//      that could hold the view (m0bRuleQuadFar), the landed set is asked only when it holds an instance and written
//      only for an instance it does not hold. What 3 costs without the work only 1 and 2 need.
//   6  a TIMING arm: 5 with the runner's sprite runs kept where the run can ask for its draw's instance (plainAt and
//      turnedFast: CtrM0b_runAt; the batch and the kept cull have no instance and stay off, so each run draw comes
//      one by one). A run's later sprite is resolved before it is drawn, from the run's kept draw, and stays in the
//      run only when the full way would leave the layers as they stand (m0bRuleRun); then it is committed and
//      counted as any draw. One that leaves is not committed and takes no sequence number: the runner draws it the
//      full way, which resolves it again.
//   7  a TIMING arm: the existing route for every draw and no answer asked, as 4, with only the runner's batches
//      off, as 6 has them: the runner gathers a batch's positions, the batch draws none, and the run's draws come
//      one by one through the route's own plainAt. What the batch being off costs by itself, so that 6 less 7 is
//      what composing on the short path costs with the runs kept (and 7 less 0 what a batch that carried its
//      instances would give back).
// In 1 to 5 the runner's sprite runs go the full way while a frame is composed (BS_M0B_RUN, BS_M0B_BATCH), so every
// draw passes the entries here; in 6 a run's draw passes CtrM0b_runAt instead. A cost is read between two modes of
// one binary (0, 4, 7, 3, 5, 6, 2), never against another build.
//
// The tens of N (compose_m0b = 10 P + mode, P 1 to 6; one key, for a row's --ini count is capped), in any mode, 0
// included: the ARM11's counters around the room draw of every Split frame (the span between CtrM0b_views and
// CtrM0b_done: the game's draw events and everything they call), one event pair for the run, with the cycle counter
// and the system tick. P: 1 instruction-cache misses and instructions, 2 data-cache read and write misses, 3 stalls
// for want of instructions and for a full store queue, 4 micro and main TLB misses, 5 data-hazard stalls and branches
// mispredicted, 6 data-cache reads and writes. A console under Luma3DS only (its svcControlPerformanceCounter, SVC
// 0x3E; the counters count everything the core runs); elsewhere the ticks alone. The frames are kept and written when
// the run's exit begins (in a run that is stopped from outside: at the first frame the Split does not draw once the
// bench is over), so no write lands in a counted frame. They go to m0bpmu.txt in the game's folder on the card, which
// the PC fetches with the run's files (a row needs --send-files), in one write, and one log line says how many bytes.
//
// The composer's contracts kept here (compose.h at COMPOSE_LAYOUT_REV 19; a pack of that builder and this code go
// together, built from one commit: a pack carries its revision, the composer opens only its own, and with a pack
// it refuses every encounter stays on the existing route. The log's "m0b: pack" line says which it was: reason 0
// is an opened pack, and a run whose pictures are to count as composed must show it):
//   - Layout revision 16, the stylus's whole place (COMPOSE_SCENE_TOUCH_WHOLE): ComposeSettings.touch and the probe
//     module's touchOn are one applied stylus value (m0bTouch, kept in m->touch), and a change of it is admitted
//     again before the frame's Compose_frame (m0bRuleBattleChange). An admission or a frame of the whole place
//     (COMPOSE_ORIGINAL_TOUCH, the game on the bottom panel) is said and left to the existing route
//     (m0bRuleWholeFrame). A stylus `while` interval is not attested EACH_FRAME at this stage (m0bClearsEachFrame). INSTANCE
//     and VAR probes take their instance from the port's module (ComposePort_pick) with Compose_probeOneLive's word:
//     a second live instance of a one-live probe's object is the MANY_LIVE fault (m0bPick). ComposeClassState's
//     clearPanels is the composer's own (the M0b struct's `cls`).
//   - The features of revision 16's packs after it (no revision bump;
//     COMPOSE_FEATURES_KNOWN 0x7FFFFFFF):
//     (a) bottom_edge as_is (COMPOSE_FEATURE_BOTTOM_AS_IS): a lifted arena piece runs to the panel's last row, which
//         is what the existing route's moved layer shows: both rules draw it whatever its ink under PC's last row.
//     (b) COMPOSE_PIECE_SELF: the composer answers it only on a draw that shows it and lands the instance there, and
//         m0bAfter sets the landed bit from that answer as for any landing piece.
//     (c) Compose_isHazard is the hold's to call (m0b's own). Objects of these kinds answer hazard too (a
//         collision test the builder cannot read, a test of the SOUL in Create, Destroy or a Collision event,
//         an object with a hazard draw site from birth); the query is the same.
//     (d) COMPOSE_TEMPLATE_PANEL_WIDE: a top piece clipped to x 0 to 400. Backend 1 shows only the game rectangle's
//         columns and refuses the piece when its call may have ink beside them (the interval ends on the existing
//         route); backend 2 clamps the clip to its 320-column target. Showing the margins is the emitter's open item.
//     (e) COMPOSE_FEATURE_COVER_READ and (f) COMPOSE_FEATURE_MOVING_READ: a declared observer's read over a cover's
//         fill, and one whose plane moves with the lift. Both are answers of Compose_readPlan (m0bCapture below);
//         their marks (fillLoose, the HOLDS and CROSSES writes) are Compose_commit's own.
//     (g) COMPOSE_FEATURE_TOP_AS_IS (always with (a)): the builder did not cut a non-hazard's pieces at PC row 0, and
//         opens the rows above it only where the same piece shows PC row 0 on the top panel in that frame.
//         It is data alone: the pieces' clips and offsets say it, and both backends place them as given.
//   - COMPOSE_FEATURE_REPEAT (revision 19, no revision bump; COMPOSE_FEATURES_KNOWN 0xFFFFFFFF), which does: a
//     REPEAT piece (COMPOSE_PIECE_REPEAT) shows its call once a copy Compose_repeatCopies lists, each at its own
//     offset through its own rows. Every piece loop draws each copy as its own interface piece (m0bPieceDraws,
//     m0bDrawPiece, m0bRuleRepeatCopy); a draw whose copies cannot each be drawn is refused before its first piece
//     (M0B_NO_REPEAT, m0bRepeatRefusal), and the existing route's layer, which draws a call once, never takes one
//     (m0bRuleCompose: M0B_WHY_PIECE).
//   - The second features word's PLANE_DX and MARGIN (m0acomp session 4, no revision bump; COMPOSE_FEATURES2_KNOWN
//     7), neither of which asks for code here. (a) A plane's whole-pixel horizontal offset (COMPOSE_SCENE_PLANE_DX)
//     is in its pieces' dx and clips (compose.c templatePlace, shiftColumns): backend 1 refuses a piece off its
//     panel's x (CTR_PLACE_NO_X), and backend 2 places it as given, m0bRuleB2Top refusing a top clip that reaches
//     the margins where the call may have ink. (b) A wholly-above ACTUAL draw the cull emptied, answered by its
//     site's band placement (COMPOSE_WRITE_MARGIN, never with COMPOSE_WRITE_REFUSED): its pieces are judged as any
//     other's; the write is for the composer's uniform answers (Compose_answerUniform), which the adapter does not
//     ask.
//   - The play change a scene names (layout revision 14: ComposePackScene.play, Compose_scenePlay; ctr_m0b_rule.h,
//     "The play change a fight's Steps run"). No Step runs a play's words unless the fight's admission has COMPOSED
//     with that play, and no frame is drawn composed unless its Step ran the interval's play. The plan's `play` is the
//     scene's number when the engine's play table knows it for this room, group and hinge (m0bPlayPlan), else 0, and
//     the composer refuses a scene made for a play it is not planned with (COMPOSE_REFUSE_PLAY, reason 20, the
//     scene's number as the detail, on the "m0b: room" line); that fight goes the existing route, PC's play. The ask
//     (m0bRulePlayAsk) is made once a Step, before the Step, at this file's Step link: the play the fight's composed
//     interval was admitted with, else 0 (before the admission, and after a refusal for any reason). The engine's
//     answer is what the Step runs (m->playRunning); an interval whose play the engine does not run (a veto) ends on
//     the existing route, and the admission's own frame (its Step came first, on PC's words) is left to it whole
//     (M0B_FRAME_PLAY). The engine runs a play only in a build with the generated play table (aot_play.c)
//     and only in compose_m0b = 9, in a Split fight of layout A: every other build and
//     mode plans 0 and asks 0, as before. On CTR_PLAY_UNSAFE the Step is not run: the game stops on the fatal error
//     screen.
//   - The pack's drawn extents (COMPOSE_FEATURE_DRAWN_EXTENTS, Compose_drawnExtentRow): listed once a pack
//     (m0bRuleExtents) and passed on every named probe with the player's settings (ComposePortSettings.extents), for
//     the finale's probes measure a cast actor by its own object's extent. A pack whose rows cannot be listed is
//     not run. A fixed place that takes the view's offset (layout revision 15: COMPOSE_TEMPLATE_PROBE_LESS, an
//     offset's ROWS probe) is the composer's own: its rows are the view's, which m0bSample gives (m0bView).
//   - A draw is resolved once and committed once, in the game's order, whatever its answer: a draw with no piece
//     and a draw at alpha 0 too, for either can land its instance. The landed bit is the instance's (landedIn, ctr_m0b_landed.h): set
//     as soon as an answer says landed and never otherwise (since layout revision 14 a hazard lands when a draw of it
//     is WHOLE on a landing piece, which only the composer can tell: a draw that has a bottom piece but is across
//     that piece's first row has not landed), passed to the instance's later draws, those of the
//     same frame too. Every bit is forgotten at every admission (the admission count moves on): a new battle state, another room or group, a layout
//     change, the first Split frame after one the Split did not draw (so a room change and a restart, which leave
//     the battle room). A battle room started again as itself with the route's state kept is not seen (the route
//     keys its state on the room's number, and the runner has no count of room starts to read).
//   - Compose_endFrame once for a composed frame, with every probe sampled again after the Draw.
//   - The sampler (m0bSample, m0bRead) reads what Compose_probeSpec says, with no function per name: an INSTANCE
//     anchor (an alarm, visible, image_alpha and image_index among them), a COUNT, a GLOBAL or a VAR by the game's
//     own name (an element of an array by its index or by an index probe's value). Each read ends in one status
//     (ctr_m0b_rule.h, M0B_S_*; compose.h, "Not there, and a fault"): not there (no instance, no value yet, no index)
//     leaves the probe unsampled; a fault (no number, no variable, no provider) sets ComposeProbes.fault. The pass
//     before the Draw leaves the END probes out; the pass for Compose_endFrame reads every probe.
//   - operands.quad is said at the renderer's sprite entry, by the record format's rule (m0bRuleQuad):
//     the entry draws one whole frame as one quad in one colour,
//     and the call is a quad when it is turned by exactly 0, the game's filter is off, the world matrix is plain and
//     the frame's box has area and comes near to holding the view. The bounds the composer gets are then the frame's
//     own box, the clear margin of a frame stored trimmed included. It is a fact of the picture: a call by scale, a
//     stretched call, an instance's own draw and a whole background reach the entry the same way and are told the
//     same way (a fill still needs a cover row that names the call's sprite, which a background's item never has).
//     A part, a general, a tiled call and every other entry are not quads. One call the entry cannot be trusted
//     with: a sprite with nine-slice on reaches it as pieces or whole, so an item that such a sprite lists is never
//     a quad (the data says which; no game call is marked). The game's filter is the one that counts: PC's picture
//     decides a fill, and the port's own smoothing of one texel's inside is that texel's colour. site.asset is the
//     sprite a texture item is a frame of, for the sprite and tiled entries (none for an item that two sprites
//     share, a background's, or one made after the map was).
//   - The view the composer gets is view 0's camera as the runner hands it to the renderer: its own width and
//     height (m0bView, m0bRuleView). The existing route's view, whose bottom is made from its width, is used only
//     where that route's own tests are repeated.
// Not at this stage: a hold (Compose_endFrame's COMPOSE_END_HOLD) ends the interval on the existing route. When holds
// are wired, the clock the game reads (current_time, get_timer, delta_time) must leave held passes out, or a hold
// changes what the game computes. A cover's fill is emitted in mode 2, and only as the existing route shows one
// (m0bFillWhy, m0bFill): the view's rectangle on both layers and the route's flash note, in the call's colour and
// alpha through the renderer's own entry; a sprite's by its texture at the centre of the one texel the view samples
// (never read on the CPU), and only when that texel is in the stored part of a frame that is stored whole. Any other
// fill (a lifted frame's, a seam's, one the route would not note) goes the existing way, counted on the fills line.
//
// The hooks, all in a CTRPORT_M0B build only: the room draw's start (CtrM0b_views, from the door's m0bDpViews after the
// frame's place is made) and its end (BS_M0B_LEFT, CtrM0b_left), a frame the Split does not draw (BS_M0B_LEAVE), the
// --ini line (BS_M0B_INI), the sprite runs (BS_M0B_RUN, BS_M0B_BATCH), and a link of the Runner_step chain
// (ctr_wrap_chain.h) for Compose_endFrame, after the Step's input is taken and before the Step; the runner's
// COMPOSE_AFTER_BEGIN_STEP (engine/src/z_composestep.h: one call after a Step's Begin Step events, where a PRESS
// probe's press is known and an end that has one is decided); and the start of
// the run's exit (the link's wrap of CtrAptTrace_stop, which main's exits call while the log is still open: an
// atexit handler runs after the log is closed, and what it writes is lost).
#include "compose/compose.h"
#include "compose/compose_pack.h"
#include "compose/compose_port_probes.h"
#include "ctr_texture_pack.h"
#include "gml_array.h"
#include "text_utils.h"
#include "vm_builtins.h"
#include "z_composeevent.h" // ComposeEvent_site: the site of the draw under way (read here through m0bSite)
#include "z_composestep.h" // the runner's calls into this file (their prototypes)

#define M0B_CODE __attribute__((noinline, section(".text_m0b")))
#define COMPOSE_READ_COVER_HELPER static M0B_CODE __attribute__((optimize("Os")))
#include "compose/compose_read_cover.h"
#undef COMPOSE_READ_COVER_HELPER
#define M0B_RULE static inline __attribute__((always_inline)) // in its callers, which are in .text_m0b
#define M0B_RULE_OUT static M0B_CODE                           // one copy its callers call (m0bRuleB2Wide)
// Code a frame runs only inside a rare interval (the kept last draw's replay, m0bRetainReplay): with the composer's
// own cold code, after the hot adapter, so the hot entries' lines stay theirs.
#define M0B_COLD __attribute__((noinline, cold, section(".text.compose_cold")))
#include "ctr_link_files.h"
#include "ctr_log.h" // the writer's drop totals and its flush, for the probes arm's last lines
#ifdef CTRPORT_M0B_T1
#ifdef CTRPORT_PLAY_TEST
#error "CTRPORT_M0B_T1 is the release form, and playtest is never a release"
#endif
// Release form (CTRPORT_RELEASE_SOURCE_URL; the release-layout reset's T1): every log line of this file and the files
// it includes is written as its code and its arguments, without its text (diag/ctr_t1_log.h; tools/compose/t1_codes.py
// decodes a log). Undefined at the file's end.
#include "ctr_t1_log.h"
#define logInfo(...) CTR_T1_LOG(CTR_T1_INFO, __VA_ARGS__)
#define logWarn(...) CTR_T1_LOG(CTR_T1_WARN, __VA_ARGS__)
#define logError(...) CTR_T1_LOG(CTR_T1_ERROR, __VA_ARGS__)
#endif
#ifdef CTRPORT_PLAY_ADMISSION
#include "play/play_change.h" // before the rules: m0bRulePlayKnown reads the engine's play table
// A lost play interval's quiet retries (m0bPlayRetry, after a fight's eighth): every line of this file, its admission's
// among them, is held back while m0bLogQuiet is set, so that the retries' log stays bounded. Undefined at the file's end.
static uint8_t m0bLogQuiet;
#ifdef CTRPORT_M0B_T1 // the release form's play table: the quiet gate goes around T1's line
#undef logInfo
#define logInfo(...) (m0bLogQuiet != 0 ? (void) 0 : CTR_T1_LOG(CTR_T1_INFO, __VA_ARGS__))
#else
#define logInfo(...) (m0bLogQuiet != 0 ? (void) 0 : logInfo(__VA_ARGS__))
#endif
#endif
#ifdef CTRPORT_PLAY_TEST
// The lab knob compose_m0b_playlose below 0 (m0bPlayIni): a retry is told the panels are lent, so it is refused.
static int32_t m0bPlayLoseAt;
static uint8_t m0bPlayRetrying;
#define M0B_PLAY_LOANS (m0bPlayRetrying != 0 && 0 > m0bPlayLoseAt ? (uint8_t) 0xFF : (uint8_t) 0)
#else
#define M0B_PLAY_LOANS ((uint8_t) 0)
#endif
void CtrBattletouch_tipPlaceCut(void);
#define M0B_TOUCH_CUT CtrBattletouch_tipPlaceCut
#include "ctr_m0b_rule.h"
#undef M0B_TOUCH_CUT
#include "aot/vm_aot.h"
#include "ctr_m0b_landed.h"
#include "ctr_m0b_box.h"
uint64_t CtrM0b_admission; // the admissions so far (ctr_m0b_landed.h); 0 before the first

#define M0B_IS(a, b) ((int32_t) (a) == (int32_t) (b))
_Static_assert(M0B_IS(M0B_C_TOP, BS_TOP) && M0B_IS(M0B_C_BOTTOM, BS_BOTTOM) && M0B_IS(M0B_C_BOTH, BS_BOTH) &&
               M0B_IS(M0B_C_BY_CALL, BS_BY_CALL) && M0B_IS(M0B_C_COVER, BS_COVER) && M0B_IS(M0B_C_CLASS, BS_CLASS) &&
               M0B_IS(M0B_C_CHECK, BS_CHECK) && M0B_IS(M0B_C_GUARD, BS_GUARD),
               "the rule's class word is the route's");
_Static_assert(M0B_IS(M0B_L_TOP, BS_TOP + 1) && M0B_IS(M0B_L_ARENA, BS_BOTTOM + 1), "a layer's number is its layer's, and one");

#define M0B_PROBE_VERSION 1u
#define M0B_TODAY 0x10u // the draw goes the existing way
#define M0B_MODES 9     // compose_m0b's last value
#define M0B_UNCHECKED 3 // the timing arm that draws by the answer alone
#define M0B_RUNS_OFF 4  // the timing arm that only turns the sprite runs off
#define M0B_LEAN 5      // the timing arm of 3's decisions on the short path
#define M0B_LEAN_RUNS 6 // that arm with the runner's sprite runs kept
#define M0B_BATCH_OFF 7 // the timing arm that only turns the runner's batches off
#define M0B_PROBES 8    // the probes arm: a coverage arm (diag/ctr_m0b_probes.inc), with no counters' pair
#define M0B_PLACED 9    // stage A1: the composer's pieces are the placement, through source/ctr_place_piece.h
// The adapter's own refusal reasons, after the interface's (CTR_PLACE_NO_*): M0B_NO_GRADIENT, a gradient part
// (drawSpritePartColor) under a resolver that reflects, whose mirrored copies m0bPartCopies cannot draw in its colours;
// M0B_NO_REPEAT, a REPEAT piece whose copies cannot each be drawn as the composer lists them (m0bRepeatRefusal).
enum { M0B_NO_GRADIENT = CTR_PLACE_REASONS, M0B_NO_REPEAT, M0B_CAPTURE_REFUSED, M0B_CAPTURE_COPY_FAILED, M0B_REASONS };
_Static_assert(M0B_CAPTURE_REFUSED - CTR_PLACE_NO_GROUP == 13, "the draw mode line's number of reasons");
#define M0B_PIECES 0x20u // the draw goes to the backend, piece by piece
// The short path's code: its own section, linked after the composer's hot code (late_reserve.ld).
#define M0B_LEAN_CODE __attribute__((noinline, section(".text_m0b_lean")))
#define M0B_LEAN_IN static inline __attribute__((always_inline))
#define M0B_LOG_MOST 48u
#define M0B_SEEN 16u
#define M0B_CASES 24u

typedef struct {
    ComposeResolved res;
    uint32_t switches; // the existing route's switch count before the draw
    uint32_t instance;
    Instance* lander;  // the instance whose landed bit the draw reads and sets (ctr_m0b_landed.h), or nullptr
    int16_t box[4];    // the bounds the existing route's wrapper passes (room units), or 1, 0, 0, 0
    int16_t instY;
    uint16_t object;
    float inkBottom;   // the bottom of the bounds the composer was told are the call's ink (room units), or M0B_NO_INK
    uint8_t edge;      // the bounds passed start at the view's left or before it (the composer's whole-view test runs)
    uint8_t call, mask; // the composer's panels: 1 top, 2 bottom, 3 both
    uint8_t why;        // M0B_WHY_*
    uint8_t layers;     // the existing route's layers as the rule works them out (M0B_L_*; 0 not worked out)
    uint8_t moved;      // an arena draw the route's seam code moves up by the lift
    uint8_t had;        // the short path: the instance's landed bit was set before the draw
    uint8_t quad;       // the short path: 1 a quad, 2 a quad whose frame's box is not the stored part's
    // Stage A1 (m0bPlaceWay).
    uint8_t ink;        // CtrPlaceDraw.ink: the sides of `pc` that bound the draw's ink
    uint8_t refuse;     // the backend's refusal of a piece of the draw (CTR_PLACE_NO_*), 0 none
    uint8_t route;      // the existing route's own state reads the draw: its entry draws it, read back
    uint8_t extend;     // the draw's resolver extends (COMPOSE_EXTEND_*, 0 none): its entry makes the geometry
    uint16_t alpha;     // the call's draw alpha as its entry gave it (m0bAlphaNow), for CtrPlaceDraw.alpha
    uint8_t spriteAlpha; // the full sprite entry can multiply its alpha before drawing each piece
    // (excFault, of the excursion contract below: here in spriteAlpha's padding. Unit 3's +4 B ComposeResolved made
    // M0bDraw 276 B with it after `exc`, and m0bRunBatch's slots (two M0bFastDraws) then sat at stack offsets no ARM
    // immediate holds: +2 instructions an access, +0.896 kI at Asriel df 4802. 272 B again here.)
    uint8_t excFault;
    int32_t coverItem;  // -1: no cover, -2: solid rectangle, otherwise a certified original TPAG item
    float pc[4];        // the bounds of the draw's ink in PC pixels (the sides `ink` names)
    float rows[2];      // the call's PC rows as the composer's cull takes them (ACTUAL bounds through the view, by
                        // icy), or every row: what Compose_repeatCopies is asked over (m0bPieceDraws)
    // The excursion contract (m0bExcBefore): the record of an own, live tracked draw (its Bottom overlap is observed
    // at m0bAfter), nullptr for any other; the fault that sent the draw the existing way (excFault above:
    // COMPOSE_MOTION_*, 0 none); and the call's tight ink, room units, before any cover override.
    struct M0bExc* exc;
    float excBox[4];
} M0bDraw;

// What a sprite entry knows of its call that its bounds do not say. The entry leaves it, m0bBefore takes it.
typedef struct {
    int32_t tpag; // the texture item, or -1: the call has none
    float originX, originY, xscale, yscale, angle;
    uint32_t color;
    float alpha;
    uint8_t whole; // 1: one whole frame as one quad in one colour (the drawSprite entry); 2: a filled rectangle;
                   // 0: a part, a general or a tiled call
} M0bSprite;
// What a text entry knows of its call, for the rows of its ink (m0bTextRows). The entry leaves it, m0bBefore takes it.
typedef struct {
    const char* text;
    float yscale, angle, separation;
} M0bText;
#define M0B_NO_SPRITE 0xFFFFu
#define M0B_TWO_SPRITES 0xFFFEu
#define M0B_TRACE_MOST 4000u
#define M0B_TRACE_SEEN 256u
// One tracked live instance generation's excursion record (compose.h's ComposeExcursion, the composer's own to read):
// the instance by its address, id and object (a change of any is a new generation), its lifetime token (0: the slot
// is free), its site's motion kind, the ink top its Step's sample took (a later submission above it is counted), and
// whether an own draw showed that sample wrong (the next Step's sweep then starts the record afresh). `self`: its
// owner's Draw event is a drawSelf one (m0bDrawSelf's M0B_SELF_*; 0: none); `own`: its own sprite was drawn this Step
// with the sample's top (set by m0bExcBefore, cleared by each sweep), which every later call of the instance needs
// (m0bRuleExcOther). `ended`: the instance destroyed itself in its own Draw event; the record serves the rest of that
// event and goes at the next sweep (m0bExcEnd).
typedef struct M0bExc {
    const Instance* inst;
    uint32_t instance, lifetime;
    int32_t object;
    uint8_t kind, bad, self, own, ended;
    float ownTop; // drawn ink top once the own draw has verified the Step sample
    float top;
    float spearX, spearY, spearDirection; // inputs to the spear's Step collision line
    ComposeExcursion rec;
} M0bExc;
#ifdef CTRPORT_TWOCAM
// TC_EXC_OPT's Step top (h18check KEEP): one Step sample's box as m0bSpriteGridBox made it on the sweep's grid, by
// record slot (M0b.excKept): its item (null: none), its inputs' bits (x, y, origin, scale, angle) and the top it gave,
// with the grid's generation (M0b.excGen). A draw of the same item with the same bits on the same grid has that top.
typedef struct {
    const TexturePageItem* item;
    float in[7];
    float top;
    uint32_t gen;
} M0bExcKept;
#endif
// The records: G60's sun attack keeps up to 82 obj_sunbullet live at once (measured on Azahar),
// past the 64 there were; G80's plane level 132 obj_mettlightning_pl (attackshift poolm,
// game frame 11073), past the 128 there were. 160 holds G80 with 28 to spare; the other tracked fights' peaks drawn at
// once are G101 101, G100 99, G60 84. 72 B a record on the console (devkitARM).
// A live instance past them is a storage gap (M0B_SWEEP_GAP reason 5, M0B_EXC_FULL), named.
// A record is found by its hint (excHint: the slot + 1, by id and kind; checked whole, so a clash only costs the
// scan), the scan only when the hint misses: once a Step and once a draw for each tracked instance.
#define M0B_EXC_MAX 160u
#define M0B_EXC_HINTS 256u
_Static_assert(M0B_EXC_MAX <= 255u && (M0B_EXC_HINTS & (M0B_EXC_HINTS - 1u)) == 0, "a hint is a slot + 1 in a byte");
#define M0B_EXC_OWNERS 16u // the game objects M1's sweep reads (m0bExcOwner): a scene with more is refused (M0B_MOTION_FULL)
#define M0B_EXC_FAULTS (COMPOSE_MOTION_STALE_SAMPLE + 1u)
#ifdef COMPOSE_LINGER_EXCURSION
enum {
    M0B_LINGER_TAKE_UNKNOWN = -COMPOSE_LINGER_EXCURSION_KIND + 1,
    M0B_LINGER_MOTION_UNKNOWN = COMPOSE_MOTION_LINGER_HELD + 1,
};
#endif
// The composer's two answers that are not faults of the contract's inputs (compose.h, rev 20): a Step gap of a
// generation (its sample is taken and read, m0bExcSampled) and a resolve that refused the excursion operand.
_Static_assert(COMPOSE_MOTION_STEP_GAP == M0B_EXC_FAULTS && COMPOSE_RESOLVED_INVALID_EXCURSION == 4, "rev 20's numbers");
#define M0B_EXC_OPERAND 0xFFu // M0bDraw.excFault: the composer refused the draw's excursion operand (M0B_EXCURSION_INVALID)
// The line entry's ends for a LINE site's sample, or M0B_LINE_SPEAR when both endpoints match Undying's spear.
typedef struct {
    float y1, y2;
    uint8_t set;
} M0bLineEnds;

struct M0bProbeLog;
typedef struct {
    uint8_t* pack;
    uint64_t declStore[COMPOSE_DECLARATION_BYTES / 8u];
    const ComposeDeclaration* decl;
    ComposeDrawnExtent* extents; // the pack's drawn extents (m0bRuleExtents), for the port's probe module (m0bRead)
    uint32_t extentCount;
    void* block;
    ComposeAdmission admission;
    ComposeSettings settings;
    ComposeLatch latch;
    // The composer's history of the application image (compose.h ComposeClassState), the composer's alone to write:
    // zeroed at each admission (no clear yet, so no panel's history known: clearPanels 0) and then changed only by
    // Compose_commit, which every resolved draw, its clears included, goes through (m0bAfter, m0bLeanDone). Layout
    // revision 16's clearPanels (the panels the last clear coloured; a read through another has no known history) is
    // kept there. readClear separately attests that this frame went through the application clear entry.
    ComposeClassState cls;
    bool readClear;
    bool readCoverLive;
    uint8_t readCoverMap;
    ComposeReadCover readCover;
    const uint32_t* coverItems;
    uint32_t coverItemCount;
    ComposeProbes probes;
    ComposeFrame frame;
    RendererVtable today; // the outer table as the existing route made it for this frame
    M0bBattle battle;     // the battle the admission was asked for
    int32_t touch;        // and its applied stylus value (m0bTouch): ComposeSettings.touch and the module's touchOn
    M0bPlace place;       // the existing route's frame
    float view[4];        // the composer's view of the frame (m0bRuleView of the probes' view)
    uint32_t landed;      // the instances landed in this interval (each counted once)
    // The lingering copies (compose.h): taken at CtrM0b_instanceDestroyed, moved on after each Compose_frame, cleared
    // at every admission and when the battle is left; drawn in the frame's Draw pass (CtrM0b_lingerDrawTo).
    ComposeLingerPool pool;
    uint32_t lingerObjects;                       // the admitted interval's objects that linger
    bool lingers;                                 // it has one and the battle is not left: copies are taken (m0bHooks)
    bool creates;                                 // the open pack scopes a row by an instance's creator (m0bSites)
#ifdef CTRPORT_ASG_ROLL
    bool kkOrbSun;                                // the live admission reads the pick, not an older always-drop pack
#endif
    uint32_t lingerAsked;                         // destroys looked at while it has one
#ifdef COMPOSE_LINGER_EXCURSION
    uint32_t lingerBy[M0B_LINGER_TAKE_UNKNOWN + 1]; // kept, each named refusal, and unknown
    uint32_t lingerMotion[M0B_LINGER_MOTION_UNKNOWN + 1];
#else
    uint32_t lingerBy[4];                         // takes by answer: a slot, NOT, STILL, FULL
#endif
    uint32_t lingerSaid;                          // "m0bl: take" lines written (the probes arm reports the count)
    uint32_t lingerElse, lingerUnseen;            // another destroy; its own Outside Room's but not visible or no sprite
    uint32_t lingerTracked;                       // takes refused: the object's motion is tracked (M0B_LINGER_TRACKED)
    uint32_t lingerOther, lingerMoved, lingerNoSlot; // not an object that lingers; slot depth not the field's; no slot
    // The copies' draws (CtrM0b_lingerDrawTo, at the runner's COMPOSE_DRAW_AT and COMPOSE_DRAW_DONE): the composed
    // frame's copies the pass has not drawn yet and those the frame has asked the composer about (a bit a slot);
    // then the counts since the last report. lingerDraws: Compose_lingerDraw asked; lingerDrawn: drawn through the
    // pieces; lingerWaits: answered false (it waits, or it is over); lingerRefused: answered true and not drawn,
    // by M0B_LR_*; lingerLate: drawn after a drawable it should have gone before (a tile run passed it);
    // lingerUnreached, lingerUnreachedFrames: copies no Draw pass reached in a composed frame, and those frames;
    // lingerOff: asked on a frame the existing route takes (a whole or refused frame), and of those answered true;
    // lingerHeld: held passes with a copy, which draw none. The first and last game frames a copy was drawn in.
    // lingerOrder: those copies left in the order the pass draws them (m0bRuleCopyOrder, lever X1), lingerOrders of
    // them, the next at lingerAt.
    uint32_t lingerLeft[COMPOSE_LINGER_MAX / 32u], lingerSeen[COMPOSE_LINGER_MAX / 32u];
    uint8_t lingerOrder[COMPOSE_LINGER_MAX], lingerOrders, lingerAt;
    bool lingerArmed;
    uint32_t lingerDraws, lingerDrawn, lingerWaits, lingerRefused[4], lingerLate, lingerUnreached, lingerUnreachedFrames;
    uint32_t lingerOff, lingerOffTrue, lingerHeld, lingerLines;
    int32_t lingerFirst, lingerLast;
    // The composer's excursion contract (compose.h, "Composer excursion interface"; m0bExc*): on while the admitted
    // interval has a tracked site (its plan attested motion = 1). A bit per tracked site object, then one record per
    // tracked live instance generation, each with its lifetime token (never 0, never reused in a run: excToken). The
    // executed Step the records are keyed by (the Step whose Draw this is; a held pass keeps it) and whether the turn
    // value could be read; global.mnfight as last read. Then the counts since the last report: faults by
    // COMPOSE_MOTION_* (a tracked draw that goes the existing way), samples, reads, reads answered active, Bottom
    // observations, turn resets, discards (destroy, object change, a reused id), Step gaps a record saw, later
    // submissions whose ink top is above the sample's (the sample was no union of them), and recorder notes.
    bool excOn, excTurnKnown;
    uint32_t excTracked[COMPOSE_MAX_OBJECTS / 32];
    M0bExc exc[M0B_EXC_MAX];
    uint8_t excHint[M0B_EXC_HINTS]; // m0bExcFind: a record's slot + 1 by its instance id and kind (0: none)
    uint32_t excToken, excStep;
    int32_t excTurn;
    uint32_t excFault[M0B_EXC_FAULTS], excSamples, excReads, excActive, excObserved, excTurns, excDiscards, excGaps, excAbove;
    uint32_t excNotes, excLines, excInvalid;
    // Draws of COMPOSE_NO_OBJECT under a COMPOSE_OBSERVER_NO_DEFAULT observer since the last report (m0bNoObject): the
    // builder proved the scene has none, so each is UNEXPECTED, and the read it reaches is refused.
    uint32_t noObjectDraws;
    int32_t excFirstActive, excLastActive;
    // M1's sweep (m0bExcSweep): the game objects whose live instances it samples (each tracked site's owner), then the
    // counts since the last report: sweeps (executed Steps), tracked live instances a sweep could not sample by their
    // M0B_SWEEP_* reason (the gaps: each should stay 0), and own draws whose tight ink top is not the Step's sample
    // (the default draw's box is the draw's own: any is a fault of the sweep's box, said and counted).
    // `excSelf`: each such owner's drawSelf kind (m0bDrawSelf's M0B_SELF_*, as m0bExcRefused admitted it; 0: none).
    int16_t excOwn[M0B_EXC_OWNERS];
    float excGrid[4]; // Step sweep's grid: units X/Y and offsets X/Y
    uint8_t excSelf[M0B_EXC_OWNERS];
    uint32_t excOwners, excSweeps, excMiss[M0B_SWEEP_REASONS], excDiffer, excMissLines;
    // The Step's sweep as its newborns need it (m0bExcNewborn): the runner's next instance id when it ran (an instance
    // with an id at or above it was made after it, in this Step's Draw), and its room row at PC row zero, which every
    // sample of the Step takes. `excBorns`: newborns sampled at their first tracked draw since the last report.
    uint32_t excBorn, excBorns;
    float excEdge;
    bool excEdgeOk;
    // Who created an instance (compose.h), from the pack's own rows at m0bSites: a bit for each object some row scopes
    // by its creator, and the pack's object indices, its site objects included. Then the counts since the last report.
    uint32_t scoped[COMPOSE_MAX_OBJECTS / 32];
    uint32_t packObjects;
    uint32_t siteAsks, siteGiven, siteChanges, siteUnasked, siteLines;
    // Which call of an event drew (compose.h), from the pack's draw rows at m0bSites: a bit for each object a row
    // names and the rows' count; the counts since the last report (draws of such objects, those a scene's row named,
    // those the object's own); the frame's draws whose site the composer does not know, and the fault they are until
    // the next admission; the draws asked by their entry alone and answered, a run (the first four are said).
    uint32_t sited[COMPOSE_MAX_OBJECTS / 32];
    uint32_t drawRows, drawAsks, drawGiven, drawPlain, drawBad, drawBlind;
    bool siteFault;
    uint32_t epoch, sequence;
    int16_t seam;
    bool packTried, asked, admitted, composed, live, pendingEnd;
    bool endWaits;    // the end's samples are taken and its decision waits for the coming Step's Begin Step (a PRESS)
#if defined(CTRPORT_STRIPFRONT)
    // The interval was ended by the adapter's own expected hand-over (m0baHandover's class) and none is admitted since
    // (m0bAdmit clears it): the strips front's split frames are then STRIP_HANDOVER, not STRIP_ROUTE (CtrM0b_strips).
    bool handedOver;
#endif
    uint64_t presses; // by slot: a PRESS probe
    // An interval's counts (logged every 256 frames, when the Split stops drawing, at a new admission and at exit).
    uint32_t frames, left, leftWhy, lastLeft;
    uint32_t draws, drawn, compared, same, differ, both, miss, wrong, logged;
    uint32_t why[M0B_WHYS];
    uint32_t pair[4][4]; // read back: draws by the existing route's layers (1 top, 2 arena, 3 both) and the composer's
    uint32_t kind[5];    // by the composer's answer: COMPOSE_RESOLVED_* (4, INVALID_EXCURSION: refused, never OK)
    uint32_t edge;       // draws whose bounds start at the view's left or before it
    uint32_t byCase[M0B_CASES + 1][4]; // by the resolver that answered (the last row: the default, or past the rows) and the composer's panels
    uint32_t seen[M0B_SEEN];
    // By texture item, the sprite it is a frame of (M0B_NO_SPRITE: none, M0B_TWO_SPRITES: more than one); made once.
    uint16_t* sprites;
    uint8_t* nine; // by texture item, a bit: a sprite with nine-slice on lists it (with `sprites`, or neither)
    uint32_t spriteItems;
    bool spritesTried;
    bool napstaBody, knownEarly; // knownEarly belongs to an uncommitted sprite map
    int32_t napstaShort[2], napstaFull[2];
    uint32_t quads, wider; // calls said to be a quad, and those of them whose frame's box is not the stored part's
    uint32_t fills[3];     // answers with a fill, by the call: a sprite, a rectangle, any other
    uint32_t filled, unfilled; // a cover's fills by the answer (compare mode: that would be), and those the existing way
    uint32_t boxColdCopy;
    int32_t boxUnknownFirst, boxColdFirst, boxColdItem;
    uint32_t boxUnknown;       // sprite boxes with a side m0bSpriteBox could not prove: the composer was told unknown
    // m0bInkBound: backend 2's ink refusals of a box that waited on a decision the draw makes itself, bounded by the
    // union of its answers; those whose bound still reaches past the columns shown (refused as before); the draws made
    // on a bound, each checked after it against its own box: inside, outside (M0B_INK_BOUND_BROKEN) or not known then;
    // and the refusals with no such bound.
    uint32_t inkBounded, inkStill, inkInside, inkOutside, inkUnchecked, inkUnbound;
    // compose_m0b_trace: the cover lines written, the repeats and the lines past the most, and the lines seen.
    uint32_t traced, traceSame, traceLost;
    uint32_t traceSeen[M0B_TRACE_SEEN];
    // The short path (compose_m0b 5 and 6). How the frame's last draw went (m0bRuleRun's `last`), and mode 6's
    // counts: a run's later sprites drawn in the run on the answer's layer, those the route's own test kept, those
    // that left before they were drawn, and those the run could not draw.
    uint8_t last, lastMoved;
    uint32_t runStayed, runRoute, runLeft, runRefused;
    // Mode 6: the runner's batches that are not drawn, and the positions it gathered for them.
    uint32_t gathers, gathered;
    // The sampler: each slot's status in the last pass (M0B_S_*), and a GLOBAL's or VAR's variable as the game's code
    // finds it by name (a builtin's id, else the data's; looked up at the admission, m0bLook, from `known`).
    // `entries`: the data's distinct ids of the name in the probe's scope; `looked`, `unnamed` and `resolved` by
    // slot: looked up at the admission, a name the data has in no scope (the VM's map is asked at the first sample),
    // and sampled once (m0bResolve).
    uint8_t status[COMPOSE_MAX_PROBES];
    int16_t builtin[COMPOSE_MAX_PROBES];
    int32_t var[COMPOSE_MAX_PROBES];
    uint16_t entries[COMPOSE_MAX_PROBES];
    uint64_t looked, unnamed;
    uint64_t resolved;
    // Every GLOBAL and VAR name the pack has, each once and sorted, with what the data's rows give it (m0bKnow, at
    // the run's first Step): null when there is no room for it, and then an admission reads every row.
    M0bVarKnown* known;
    uint32_t knownCount;
    bool knownTried;
    // The dust swarm's two objects (obj_whtpxlgrav, obj_blkpxltall) by index, in index order, -1 past the last the
    // data has: found by name with the variables' names (m0bKnow, at the run's first Step), not at an admission.
    int32_t swarm[2];
    uint64_t manySaid; // by slot: its MANY_LIVE fault has had its line this admission (m0bPick)
    // Stage A1 (compose_m0b = 9, and compare mode's count of what backend 1 would refuse): the interval's backend,
    // the current draw's context and fill, this frame's first refusal, the frame's piece list (m0bRuleList), and
    // the interval's counts.
    const CtrPlaceBackend* backend;
    CtrPlaceDraw placeDraw;
    CtrPlacePiece placeFill;
    CtrPlacePiece placeList[COMPOSE_MAX_PIECES]; // the draw's pieces as the backend gets them (CtrPlaceDraw.list)
    uint8_t refused; // CTR_PLACE_NO_*, 0 none
    // The admitted interval's resolvers that extend (compose_extend.h), a bit each, and whether any does.
    uint32_t extends[M0B_EXTEND_WORDS];
    bool extendAny;
    int32_t groupRows[2]; // the admitted interval's group target rows (Compose_groupRows; 0, 0 with no group plane)
    uint32_t list, listDraws, listPieces;
    uint32_t placedDraws, placedPieces, placedEmpty, placedRoute, placedFills, ended, chainCut; int32_t chainCutAt; // a two_endpoint chain's copies past COMPOSE_MAX_PIECES (ComposeResolved.chainCut), the game frame of the first
    uint8_t groupLast; // the draw bracketed last at the backend gave a group piece: a run of its may be open
    uint32_t refusals[M0B_REASONS - CTR_PLACE_NO_GROUP]; // draws and captures by the reason of their refusal
    uint32_t refusedSeen[M0B_SEEN], refusedLines;
    uint32_t stage;           // the scene's stage the admission asks for (the probes arm follows COMPOSE_FRAME_STAGE)
    uint32_t playRunning;     // the play change the engine runs since the last Step's ask (m0bPlayStep), 0 for PC's
#ifdef CTRPORT_PLAY_ADMISSION
    const char* flightDrawWhy;
    bool quietFlightAdmission;
    bool entryAsked;          // this admission was the fight's entry, made before its first Step (m0bPlayEntry)
#endif
    // The admitted interval's kept last draw (ctr_m0b_rule.h, m0bRuleRetain*): the row whose last draw is
    // kept and the named fill's row (COMPOSE_PACK_NONE both: the interval has none), the 52 B slot and its counts (for
    // the whole interval: m0bReport says them and never zeroes them; m0bAdmit does). Interval state, so heap, never
    // late data.
    uint8_t retainRow, retainFill;
    M0bRetainSlot retain;
    M0bRetainCount retainN;
    struct M0bProbeLog* log;  // the probes arm's
#ifdef CTRPORT_TWOCAM
    // TC_EXC_OPT's kept Step boxes (m0bExcGridKeep, m0bExcFindKeep; read by m0bTcGridTop), the sweep's box waiting for
    // its record, and the grid's generation: m0bExcGridStep steps it at the sweep's grid read, the grid's one writer.
    M0bExcKept excKept[M0B_EXC_MAX];
    M0bExcKept excPend;
    uint32_t excGen;
#endif
    ComposeReadInk readInk;
    uint8_t readCoverInkCount; // committed missing draws when the first retained cover was submitted
    // Omega's drawn shapes past the hinge (m0bOmegaFxWrap, this file's end): the frame's own line entry it wraps for
    // that frame, and the objects it continues (index + 1; 0: not looked up yet, the calloc's; -1: none). While a ray's
    // continuation is drawn (`lineOn`), `today` is the line entry m->today had (a camera frame that falls in the call:
    // legacy Split's, m0bOmegaFxFell); the existing way draws no continuation (m0bOmegaFxNone). `beamDue`: this
    // frame's draw passes draw a live beam's strip at its drawable (m0bOmegaFxBeamAt, from CtrM0b_lingerDrawTo through
    // m0bOmegaFxAt), and the runner's gathers stop at a drawable of the beam's depth (`beamDepth`, CtrM0b_lingerFirst)
    // so that drawable is asked. `actDue` and `actDepth` do the same for the knife SOUL's ACT button (`act`) and the
    // knife in its slot (`knife`'s, m0bOmegaFxSlotAt); `word` arms the Book words' frame (M0B_BOOK_ARM). Cleared per frame.
    struct {
        void (*line)(Renderer*, float, float, float, float, float, uint32_t, float);
        void (*today)(Renderer*, float, float, float, float, float, uint32_t, float);
        int32_t preview, beam, beamDepth, knife, act, actDepth, word;
        uint8_t lineOn, beamDue, fell, actDue; // fell: the camera frame gave up its entries
    } ofx;
    // G95's skull keeps a draw-retired copy in this interval (m0bRetireAdmit, this file's end): global.mnfight as the
    // last executed Step's composed frame read it (-1 unknown) and that frame's game frame, this frame's skull head
    // calls, and each copy's native motion.
    bool retireSkull;
    int32_t retireTurn, retireTurnFrame;
    M0bRetireHead retireHead[M0B_RETIRE_HEADS];
    M0bRetireCopy retireCopy[M0B_RETIRE_COPIES];
#ifdef CTRPORT_FLIGHT_PLAY
    bool entryGrid; // this Draw has certified live cuts on its ordinary view
#endif
} M0b;
#if defined(CTRPORT_TWOCAM) && !defined(M0B_TC_EXCOPT_TOP)
#define M0B_TC_EXCOPT_TOP 1 // a lab form may define it to an expression of its own; 0 is the way before
#endif
// TC_EXC_OPT's code, appended after every registered late area (late-order.json's post_camera_areas "tcexcship"); never
// cloned, so each existing call made through it passes the very arguments it passed before.
#define M0B_XS_CODE __attribute__((noinline, noclone, section(".text_tcexcship")))
#if defined(CTRPORT_TWOCAM) && M0B_TC_EXCOPT_TOP
// TC_EXC_OPT's Step top (the end of ctr_m0b_twocam.inc): three calls of the sweep made through it, each the same call
// (ctr_m0b_twocam.inc says how), so that no existing function changes size or place.
static M0B_XS_CODE uint32_t m0bExcGridKeep(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                           float originY, float xscale, float yscale, float angleDeg, const float* grid);
static M0B_XS_CODE struct M0bExc* m0bExcFindKeep(M0b* m, const Instance* inst, uint32_t kind, bool make);
static M0B_XS_CODE void m0bExcGridStep(Renderer* renderer, float* unitsX, float* unitsY, float* offX, float* offY);
#define M0B_XS_GRIDKEEP m0bExcGridKeep
#define M0B_XS_FINDKEEP m0bExcFindKeep
#define M0B_XS_GRIDSTEP m0bExcGridStep
#else
#define M0B_XS_GRIDKEEP m0bSpriteGridBox
#define M0B_XS_FINDKEEP m0bExcFind
#define M0B_XS_GRIDSTEP CtrRenderer_m0bGrid
#endif
// G95's draw-retired skull copy (this file's end; compose.h Compose_lingerTakeRetired; ctr_neonx_m0b.inc's receipt).
static bool m0bRetireAdmit(const M0b* m, Runner* runner);
static void m0bRetireClear(M0b* m);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B) // (the receipt is Neon-X's)
static void m0bRetireStage(M0b* m, const Renderer* renderer, const Instance* owner, const M0bRetireCall* call, uint32_t slice,
                           uint32_t cmd, uint8_t tag);
static void m0bRetireShown(M0b* m, uint32_t slice, uint32_t cmd);
#endif
static void m0bRetireDestroyed(M0b* m, Runner* runner, const VMContext* vm, const Instance* inst);
static void m0bRetireFrame(M0b* m, Bs* bs, Runner* runner);
static float m0bRetireDrawn(const ComposeLingerCopy* c);
// The native draw key of the drawable an ask is before (m0bRuleCopyBefore): its order, INT32_MAX for any other.
static inline int32_t m0bDrawKey(const Drawable* d) {
    return d->type == DRAWABLE_INSTANCE && d->layerOrder == 0 ? d->order : INT32_MAX;
}

static M0b* m0bState;
#ifdef CTRPORT_FLIGHT_PLAY
static inline bool m0bEntryDrawCut(const ComposeFrame* f, const Instance* inst) {
    const M0b* m = m0bState;
    return m != nullptr && f == &m->frame && m->live && m->entryGrid && CtrPlay_entryCut(inst);
}
#endif
// The entrants' motion operands (compose.h ComposeOperands.entry*): the drawing instance's ystart and
// vspeed, read only in a frame with entrant rows (ComposeFrame.entryRows); else absent, as for no instance. With them
// a reaction child's (ComposeOperands.react*, play/shot_life.inc): its maker's moved copy's dy, recorded at its birth.
#ifdef CTRPORT_FLIGHT_PLAY
// The latched yellow-shot tails (compose.h "a held yellow shot's tail"), one copy each, latched (CtrPlay_tailLatch) and
// dropped (CtrPlay_tailDrop) by play/shot_life.inc, and forgotten with the admission.
static ComposeTails m0bTails;
static uint32_t m0bTailGen; // (never reset: each latch and drop gives the table a generation no earlier one had)
#define M0B_TAIL_CODE __attribute__((noinline, cold, section(".post_hot.text.yellowshot")))
static M0B_TAIL_CODE uint8_t m0bTailSlot(const Instance* inst);
static M0B_TAIL_CODE void m0bTailFrame(ComposeFrame* f);
static M0B_TAIL_CODE void m0bTailClear(void);
#endif
static inline void m0bEntryOperands(const ComposeFrame* f, const Instance* inst, ComposeOperands* op) {
    op->entryYStart = op->entryVspeed = 0.0f;
    op->entry = 0;
    op->react = 0;
    op->reactDy = op->reactX = 0.0f;
    op->tail = 0;
#ifdef CTRPORT_FLIGHT_PLAY
    // (whatever the frame's entrant rows: a tail is no entrant, and G57 has none)
    if (__builtin_expect(f->tails != nullptr, 0) && inst != nullptr) op->tail = m0bTailSlot(inst);
#endif
    if (__builtin_expect(f->entryRows != 0, 0) && inst != nullptr) {
        op->entryYStart = inst->ystart;
        op->entryVspeed = inst->vspeed;
        op->entry = 1;
#ifdef CTRPORT_FLIGHT_PLAY
        if (m0bEntryDrawCut(f, inst)) op->entry = COMPOSE_ENTRY_OPERANDS_CUT;
        if (f->reactCount != 0 && CtrPlay_reactionDy(inst, &op->reactDy)) { op->react = 1; op->reactX = inst->x; }
#endif
    }
}
#ifdef CTRPORT_FLIGHT_PLAY
// After Compose_frame: a frame with entrant rows names the flight rule's reaction objects (compose.h reactObjects).
// And every composed frame has the latched tails, while there are any.
static inline void m0bReactObjects(ComposeFrame* f) {
    if (__builtin_expect(f->entryRows != 0, 0))
        f->reactCount = (uint8_t) CtrPlay_reactionObjects(f->reactObjects, f->reactEdge, COMPOSE_MAX_REACTS);
    if (__builtin_expect(m0bTails.count != 0, 0)) m0bTailFrame(f);
}
#else
static inline void m0bReactObjects(ComposeFrame* f) { (void) f; }
#endif
#ifdef CTRPORT_FLIGHT_PLAY
// play_change.h CtrPlay_topCopy: the Top copy of `inst` the composed frame shows (the last one made: a Step's query
// asks the picture on screen, the instance's y still the one it was drawn at; a Draw's, its own frame's). An entrant
// in scope: where Compose_resolve moves its Top copy (Compose_entrantTop). Any other instance: its own y, shown once
// it has landed (the stream's pop-in, ctr_m0b_landed.h).
M0B_CODE uint32_t CtrPlay_topCopy(const Instance* inst, float* dy) {
    const M0b* m = m0bState;
    *dy = 0.0f;
    if (m != nullptr && m->admitted && m->frame.status == COMPOSE_FRAME_OK && m->frame.entryRows) {
        float y = 0.0f;
        uint32_t object = (uint32_t) inst->objectIndex;
        bool cut = (!m->live || m->entryGrid) && CtrPlay_entryCut(inst);
        uint32_t s = Compose_entrantTop(&m->frame, object, inst->ystart, inst->vspeed, inst->y, cut, &y);
        if (s == COMPOSE_ENTRANT_MOVED) *dy = y - inst->y;
        if (s != COMPOSE_ENTRANT_NATIVE) return s == COMPOSE_ENTRANT_MOVED ? CTR_TOP_MOVED : CTR_TOP_NONE;
    }
    return CtrM0b_landed(inst) ? CTR_TOP_SHOWN : CTR_TOP_NONE;
}

#endif
// Whether the runner calls at a destroy (z_composestep.h): while the admitted interval has an object that lingers
// (m->lingers) or tracks excursions (m->excOn). Set by m0bHooks alone.
bool CtrM0b_lingerOn;
// Whether the composed frame's Draw pass has a lingering copy to draw (m0bViews sets it, CtrM0b_done clears it): the
// runner asks at each drawable of the pass (COMPOSE_DRAW_AT) and at its end (COMPOSE_DRAW_DONE).
bool CtrM0b_lingerDue;
#if defined(ENABLE_WAD16) && defined(__3DS__)
static bool m0bWordsDue, m0bWordsActive;
static int32_t m0bWordsDepth;
static void m0bWordsStep(Runner*);
static void m0bWordsCreated(Runner*, Instance*);
#define M0B_WORDS_STEP(runner) do { if (m0bWordsActive) m0bWordsStep(runner); } while (0)
#define M0B_WORDS_BORN(runner, inst) m0bWordsCreated((runner), (inst)) // the Book master's witnessed Create
#define M0B_WORDS_RESET() (m0bWordsDue = false)
#else
#define M0B_WORDS_STEP(runner) ((void) 0)
#define M0B_WORDS_BORN(runner, inst) ((void) 0)
#define M0B_WORDS_RESET() ((void) 0)
#endif
// The runner's draw of no instance under way, as its call site named it (z_composestep.h COMPOSE_UNOWNED; NONE
// between them): the source the no-object guard says (m0bNoObject).
uint8_t CtrM0b_unowned;
// Why a copy the composer answered true for is not drawn (lingerRefused): the draw goes the existing way (the
// interval has ended this frame, or the backend or the adapter refused it: m0bPlaceWay); its sprite has no frame; it
// is a nine-slice sprite drawn at a scale (its default draw is then no one sprite call); its bounds are not actual.
enum { M0B_LR_ROUTE, M0B_LR_FRAME, M0B_LR_NINE, M0B_LR_BOX };
// Whether the runner calls at a change of object (z_composestep.h): while the open pack scopes a row by an instance's
// creator (m->creates) or the admitted interval tracks excursions (m->excOn); set by m0bHooks alone. And the objects such rows scope (the state's `scoped`, CtrM0b_createObjects bits; 0 with no such row):
// a create of one of those alone is asked (CtrM0b_instanceCreated, which the runner calls at every create).
bool CtrM0b_createOn;
static uint32_t CtrM0b_createObjects;
static const uint32_t* CtrM0b_createScoped;
// The runner's two hook flags from the adapter's own state. The excursion records ride on the same two flags (not a
// third one in z_composestep.h): vm_builtins.c expands the change hook, and a new term there changes that unit's
// canonical string pool, which colexact_compile.py pins for every build that has it.
#ifdef COMPOSE_ASR_STAR
enum { ASR_FIRST_SLOT = COMPOSE_LINGER_MAX };
static void m0bAsrScope(M0b* m, bool on);
static void m0bAsrBirth(Runner* runner, const Instance* inst);
static void m0bAsrChanged(const Instance* inst);
static void m0bAsrDestroy(M0b* m, Runner* runner, const Instance* inst);
static void m0bAsrFrame(M0b* m, Runner* runner);
static bool m0bAsrPending(void);
static bool m0bAsrDue(int32_t depth, bool tile);
static bool m0bAsrDrawNext(M0b* m, Runner* runner, int32_t depth, bool tile, bool flush);
static const ComposeLingerCopy* m0bAsrCopy(void);
static bool m0bAsrResolve(M0b* m, uint32_t slot, const ComposeSite* site, const ComposeOperands* op,
                         const ComposeTarget* target, ComposeResolved* out);
static void m0bAsrDrawn(uint32_t slot);
static void m0bAsrRefused(uint32_t slot);
#endif
#ifdef COMPOSE_G45_RAIN
bool CtrM0b_g45RainWatch;
static int32_t g45RainDrawFrame = -1;
static bool g45RainPending;
static unsigned g45RainKeptCount;
static void m0bG45RainReset(void);
static void m0bG45RainDone(const M0b* m);
static void m0bG45RainStep(Runner* runner, bool runs);
static float m0bG45RainNativeY(const Renderer* renderer, float y);
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_FLIGHT_PLAY)
#define M0B_GLOVE
static bool m0bGloveWatch, m0bGloveDue;
static void m0bGloveStep(const M0b* m, const Runner* r);
static void m0bGloveDestroyed(const Runner* r, const Instance* inst);
static inline bool m0bGloveFirst(const Drawable* d);
static void m0bGloveAt(const M0b* m, Runner* r, int32_t next);
#endif
static inline void m0bHooks(const M0b* m) {
    CtrM0b_lingerOn = m->lingers || m->excOn;
#ifdef M0B_GLOVE
    CtrM0b_lingerOn |= m0bGloveWatch;
#endif
    CtrM0b_createOn = m->creates || m->excOn;
#ifdef COMPOSE_ASR_STAR
    CtrM0b_lingerOn |= CtrM0b_asrWatch;
    CtrM0b_createOn |= CtrM0b_asrWatch;
#endif
}

// The site of the draw under way (engine/src/z_composeevent.h): read from the VM's entry and call stack with the
// reader's bits of the entries that are an object's event, which are made at the first read. Reads only.
//
// A dual build (CTRPORT_M0B_DUAL; vm.c then keeps its event marker as well) also reads the site by the marker,
// counts the reads and the ones the two differ on, and says the first sixteen. A marker's site in an entry that
// is no object's event (a creation code's, a timeline moment's) is counted apart: the rule gives such a draw no
// site, and no row can name one. The battle's report gives the counts and the runs of an event's code a frame.
// The dual build reads the site at every draw the renderer is given as well (its table, further down), whether or
// not the adapter asks for it: those reads are counted apart and reported at the run's exit.
static ComposeEventReader m0bEvents;
#ifdef COMPOSE_EVENT_DUAL
enum { M0B_DUAL_READS, M0B_DUAL_BAD, M0B_DUAL_OTHER, M0B_DUAL_SITES, M0B_DUAL_COUNTS };
static uint32_t m0bDualCount[2][M0B_DUAL_COUNTS]; // [0] the adapter's reads since the last report, [1] the reads at every draw
static uint32_t m0bDualEvery;                     // 1 while a read at a renderer's draw entry is made
static uint32_t m0bDualFrames, m0bDualBase;
#endif
static M0B_CODE bool m0bSite(const VMContext* vm, ComposeEventSite* site) {
    if (__builtin_expect(m0bEvents.events == nullptr, 0)) ComposeEvent_open(&m0bEvents, vm->dataWin);
    bool has = ComposeEvent_site(&m0bEvents, vm, site);
#ifdef COMPOSE_EVENT_DUAL
    ComposeEventSite by;
    bool had = ComposeEvent_siteByMarker(vm, &by);
    uint32_t* count = m0bDualCount[m0bDualEvery];
    count[M0B_DUAL_READS]++;
    if (has) count[M0B_DUAL_SITES]++;
    if (had && !has && !ComposeEvent_isEvent(&m0bEvents, by.code)) {
        count[M0B_DUAL_OTHER]++;
    } else if (had != has || by.code != site->code || by.at != site->at || by.depth != site->depth || by.end != site->end ||
               by.bytecode != site->bytecode) {
        count[M0B_DUAL_BAD]++;
        if (16u >= m0bDualCount[0][M0B_DUAL_BAD] + m0bDualCount[1][M0B_DUAL_BAD])
            logInfo("m0bd: DUAL MISMATCH at %s read %u: the rule gives code %d at %u depth %u (%d), the marker code %d at %u depth %u (%d); "
                    "the VM's entry %d, ip %u, event %d/%d of object %d\n",
                    m0bDualEvery != 0 ? "a draw's" : "the adapter's", (unsigned) count[M0B_DUAL_READS], (int) site->code, (unsigned) site->at,
                    (unsigned) site->depth, (int) has, (int) by.code, (unsigned) by.at, (unsigned) by.depth, (int) had,
                    (int) vm->currentCodeIndex, (unsigned) vm->ip, (int) vm->currentEventType, (int) vm->currentEventSubtype,
                    (int) vm->currentEventObjectIndex);
    }
#endif
    return has;
}

#ifdef COMPOSE_EVENT_DUAL
// A frame's end in a dual build, and the battle's report.
static M0B_CODE void m0bDualFrame(void) {
    if (m0bDualFrames++ == 0) m0bDualBase = ComposeEvent_runs;
}
static M0B_CODE void m0bDualReport(void) {
    if (m0bDualFrames == 0) return;
    const uint32_t* count = m0bDualCount[0];
    logInfo("m0bd: dual: %u site reads, %u differ, %u more with a marker's site in an entry that is no object's event; "
            "%u runs of an event's code in the %u frames after the first\n",
            (unsigned) count[M0B_DUAL_READS], (unsigned) count[M0B_DUAL_BAD], (unsigned) count[M0B_DUAL_OTHER],
            (unsigned) (ComposeEvent_runs - m0bDualBase), (unsigned) (m0bDualFrames - 1u));
    memset(m0bDualCount[0], 0, sizeof(m0bDualCount[0]));
    m0bDualFrames = 0;
}

// Every draw the renderer is given, in a dual build: a table of the renderer's draw entries, put once over the
// table the renderer has at the run's first Step link, reads the site (both rules, m0bSite) and passes the draw on
// as it came. Tables put in front later (the Split's, the adapter's, a hold's) have this one under them, so it sees
// the draws that reach the renderer; a draw another table keeps for later is read where it is passed on. Whoever
// puts the renderer's first table back takes this one out: the next Step link puts it again (counted). The run's
// exit reports the reads, the ones with a site and the ones the two rules differ on.
static RendererVtable m0bDualInner, m0bDualTable;
static RendererVtable* m0bDualUnder;
static uint32_t m0bDualPuts, m0bDualSteps;
static Runner* m0bDualRunner;
static M0B_CODE void m0bDualRead(void) {
    const VMContext* vm = m0bDualRunner != nullptr ? m0bDualRunner->vmContext : nullptr;
    if (vm == nullptr) return;
    ComposeEventSite site;
    m0bDualEvery = 1;
    (void) m0bSite(vm, &site);
    m0bDualEvery = 0;
}
#define M0B_DUAL_ENTRY(name, params, args) \
    static M0B_CODE void m0bDual_##name params { \
        m0bDualRead(); \
        m0bDualInner.name args; \
    }
M0B_DUAL_ENTRY(drawSprite, (Renderer* r, int32_t t, float x, float y, float ox, float oy, float xs, float ys, float a, uint32_t c, float al),
               (r, t, x, y, ox, oy, xs, ys, a, c, al))
M0B_DUAL_ENTRY(drawSpritePart,
               (Renderer* r, int32_t t, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys, float a, float px, float py,
                uint32_t c, float al),
               (r, t, sx, sy, sw, sh, x, y, xs, ys, a, px, py, c, al))
M0B_DUAL_ENTRY(drawSpritePartColor,
               (Renderer* r, int32_t t, float sx, float sy, float sw, float sh, float x, float y, float xs, float ys, float a, float px, float py,
                uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float al),
               (r, t, sx, sy, sw, sh, x, y, xs, ys, a, px, py, c1, c2, c3, c4, al))
M0B_DUAL_ENTRY(drawSpritePos, (Renderer* r, int32_t t, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, float al),
               (r, t, x1, y1, x2, y2, x3, y3, x4, y4, al))
M0B_DUAL_ENTRY(drawRectangle, (Renderer* r, float x1, float y1, float x2, float y2, uint32_t c, float al, bool o), (r, x1, y1, x2, y2, c, al, o))
M0B_DUAL_ENTRY(drawRectangleColor,
               (Renderer* r, float x1, float y1, float x2, float y2, uint32_t c1, uint32_t c2, uint32_t c3, uint32_t c4, float al, bool o),
               (r, x1, y1, x2, y2, c1, c2, c3, c4, al, o))
M0B_DUAL_ENTRY(drawLine, (Renderer* r, float x1, float y1, float x2, float y2, float w, uint32_t c, float al), (r, x1, y1, x2, y2, w, c, al))
M0B_DUAL_ENTRY(drawLineColor, (Renderer* r, float x1, float y1, float x2, float y2, float w, uint32_t c1, uint32_t c2, float al),
               (r, x1, y1, x2, y2, w, c1, c2, al))
M0B_DUAL_ENTRY(drawTriangle,
               (Renderer* r, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c1, uint32_t c2, uint32_t c3, float al, bool o),
               (r, x1, y1, x2, y2, x3, y3, c1, c2, c3, al, o))
M0B_DUAL_ENTRY(drawTriangleFan,
               (Renderer* r, float cx, float cy, const float* xs, const float* ys, int32_t n, uint32_t c1, uint32_t c2, float al),
               (r, cx, cy, xs, ys, n, c1, c2, al))
M0B_DUAL_ENTRY(drawLines, (Renderer* r, const float* xy, int32_t n, float w, uint32_t c, float al), (r, xy, n, w, c, al))
M0B_DUAL_ENTRY(drawText, (Renderer* r, const char* s, float x, float y, float xs, float ys, float a, float sep), (r, s, x, y, xs, ys, a, sep))
M0B_DUAL_ENTRY(drawTextColor,
               (Renderer* r, const char* s, float x, float y, float xs, float ys, float a, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float al,
                float sep),
               (r, s, x, y, xs, ys, a, c1, c2, c3, c4, al, sep))
M0B_DUAL_ENTRY(drawTextUI,
               (Renderer* r, const char* s, float x, float y, float xs, float ys, float a, int32_t c1, int32_t c2, int32_t c3, int32_t c4, float al,
                float sep),
               (r, s, x, y, xs, ys, a, c1, c2, c3, c4, al, sep))
M0B_DUAL_ENTRY(primitiveBegin, (Renderer* r, int32_t kind), (r, kind))
M0B_DUAL_ENTRY(primitiveBeginTexture, (Renderer* r, int32_t kind, int32_t texture), (r, kind, texture))
M0B_DUAL_ENTRY(drawVertexBuffer, (Renderer* r, VertexBuffer* b, int32_t kind, int32_t texture, int32_t at, int32_t n), (r, b, kind, texture, at, n))
M0B_DUAL_ENTRY(drawTile, (Renderer* r, RoomTile* tile, float ox, float oy), (r, tile, ox, oy))
M0B_DUAL_ENTRY(drawSpriteTiled,
               (Renderer* r, int32_t t, float ox, float oy, float x, float y, float xs, float ys, bool tx, bool ty, float rw, float rh, uint32_t c,
                float al),
               (r, t, ox, oy, x, y, xs, ys, tx, ty, rw, rh, c, al))
#undef M0B_DUAL_ENTRY
static void m0bDualExit(void);
static M0B_CODE void m0bDualStep(Runner* runner) {
    Renderer* renderer = runner->renderer;
    m0bDualRunner = runner;
    m0bDualSteps++;
    // The counts so far, every 64 Steps: a run that is stopped from outside (the emulator's) never reaches the exit.
    if (m0bDualSteps % 64u == 0) m0bDualExit();
    if (renderer == nullptr || renderer->vtable == nullptr || renderer->vtable == &m0bDualTable) return;
    // Another table in front: this one is under it, or comes back when the table it stood on does.
    if (m0bDualUnder != nullptr && renderer->vtable != m0bDualUnder) return;
    m0bDualUnder = renderer->vtable;
    m0bDualInner = *renderer->vtable;
    m0bDualTable = m0bDualInner;
#define M0B_DUAL_PUT(name) \
    do { \
        if (m0bDualTable.name != nullptr) m0bDualTable.name = m0bDual_##name; \
    } while (0)
    M0B_DUAL_PUT(drawSprite);
    M0B_DUAL_PUT(drawSpritePart);
    M0B_DUAL_PUT(drawSpritePartColor);
    M0B_DUAL_PUT(drawSpritePos);
    M0B_DUAL_PUT(drawRectangle);
    M0B_DUAL_PUT(drawRectangleColor);
    M0B_DUAL_PUT(drawLine);
    M0B_DUAL_PUT(drawLineColor);
    M0B_DUAL_PUT(drawTriangle);
    M0B_DUAL_PUT(drawTriangleFan);
    M0B_DUAL_PUT(drawLines);
    M0B_DUAL_PUT(drawText);
    M0B_DUAL_PUT(drawTextColor);
    M0B_DUAL_PUT(drawTextUI);
    M0B_DUAL_PUT(primitiveBegin);
    M0B_DUAL_PUT(primitiveBeginTexture);
    M0B_DUAL_PUT(drawVertexBuffer);
    M0B_DUAL_PUT(drawTile);
    M0B_DUAL_PUT(drawSpriteTiled);
#undef M0B_DUAL_PUT
    renderer->vtable = &m0bDualTable;
    m0bDualPuts++;
}
static M0B_CODE void m0bDualExit(void) {
    const uint32_t* count = m0bDualCount[1];
    logInfo("m0bd: every draw: %u site reads at the renderer's draw entries in %u Steps (%u with a site), %u differ, %u more with a "
            "marker's site in an entry that is no object's event; the table was put %u times\n",
            (unsigned) count[M0B_DUAL_READS], (unsigned) m0bDualSteps, (unsigned) count[M0B_DUAL_SITES], (unsigned) count[M0B_DUAL_BAD],
            (unsigned) count[M0B_DUAL_OTHER], (unsigned) m0bDualPuts);
}
#define M0B_DUAL_FRAME() m0bDualFrame()
#define M0B_DUAL_REPORT() m0bDualReport()
#define M0B_DUAL_STEP(runner) m0bDualStep(runner)
#define M0B_DUAL_EXIT() m0bDualExit()
#else
#define M0B_DUAL_FRAME() ((void) 0)
#define M0B_DUAL_REPORT() ((void) 0)
#define M0B_DUAL_STEP(runner) ((void) 0)
#define M0B_DUAL_EXIT() ((void) 0)
#endif

// The word before a site's address, in the bytecode the VM holds for the event's entry (0 when there is none to read).
static M0B_CODE uint32_t m0bSiteWord(const ComposeEventSite* site) {
    bool word = site->code >= 0 && site->bytecode != nullptr && site->at >= 8u && site->end >= site->at && (site->at & 3u) == 0;
    return word ? BinaryUtils_readUint32Aligned(site->bytecode + site->at - 8u) : 0u;
}

// compose_m0b_site = <object>, or 65535 for every object: the site (engine/src/z_composeevent.h) of the draws of
// that object the adapter is asked about, one line for each distinct (object, code, address, depth, call), 96 lines
// a run (8 an object when every object is watched): the event's code entry and the address after the call in it,
// or -1 for none, and the object the running event is of (an inherited event's is the ancestor, a `with` block's
// the block's owner). The line ends with the object the draw passed to the composer: its own, or a draw row's site
// object; in a frame left to the existing route, what it would pass, and -1 for a site the composer does not know.
//
// With one object watched, every draw of it is said as well, as its frame's run: the frame's draws of the object in
// order, each with what the collector gave (the site's code and address, the script frames it walked, the word before
// the address) and with what the collector does not compute: the call's kind and the numbers the renderer was handed
// (`box`: a rectangle's corners, a sprite's place and scales; a draw of a composed frame gives none), the VM's own
// entry at the draw, and the place of the instance. A frame's run is said when it is not the run of the object's
// frame before, with the frames that one stood for; a run that stands is said again every 512 frames. So a draw
// that was given another call's site, or drawn elsewhere, is in a line of its own frame. A pass's run is whole at the
// next pass's Step link (a pass that drew none of the object is a run of no draws), and a held pass's run says so;
// the last run is said at the exit. 16 draws a frame are kept (the count says more), 6,000 lines a run.
static int32_t m0bWatch = -1;
#define M0B_RUN_DRAWS 16u
typedef struct {
    int32_t code, as, entry, callDepth, args, instance;
    uint32_t at, call, depth, word;
    float box[4];
    float x, y; // the instance's place
} M0bRunDraw;
typedef struct {
    int32_t frame; // the game's frame number and one more: 0 is no run open (the state starts as zeros)
    // compared from here on
    int32_t object;
    uint32_t count;
    uint8_t held; // the pass is a held one: its draws are the kept calls drawn again, and no game code ran
    M0bRunDraw draws[M0B_RUN_DRAWS];
} M0bRun;
static M0bRun m0bRunNow, m0bRunLast;
static uint32_t m0bRunStood, m0bRunLines;
static bool m0bRunHeld; // the pass under way is a held one (m0bSiteRunPass, at its Step link)
// A run's lines: a head for each instance in turn (the draws one instance made one after another), with its place,
// and a line for each draw.
static M0B_CODE void m0bSiteRunSay(const M0bRun* r, uint32_t stood, uint32_t* lines) {
    if (*lines >= 6000u) return;
    uint32_t kept = M0B_RUN_DRAWS > r->count ? r->count : M0B_RUN_DRAWS;
    if (kept == 0) {
        logInfo("m0bd: run game frame %d: object %d: no draws%s; the run before stood %u frames\n", (int) r->frame - 1, (int) r->object,
                r->held != 0 ? " (a held pass)" : "", (unsigned) stood);
        ++*lines;
        return;
    }
    for (uint32_t i = 0; kept > i; i++) {
        const M0bRunDraw* d = &r->draws[i];
        if (i == 0 || d->instance != r->draws[i - 1].instance) {
            uint32_t n = 1;
            while (kept > i + n && r->draws[i + n].instance == d->instance) n++;
            logInfo("m0bd: run game frame %d: object %d instance %d at %.2f,%.2f: %u draws%s; the run before stood %u frames\n", (int) r->frame - 1,
                    (int) r->object, (int) d->instance, (double) d->x, (double) d->y, (unsigned) n, r->held != 0 ? " (a held pass)" : "",
                    (unsigned) stood);
            ++*lines;
        }
        logInfo("m0bd: run game frame %d draw %u: call %u box %.2f,%.2f,%.2f,%.2f: site code %d at %u (the call at %u, word %08lx, %u script "
                "frames, the VM's entry %d, its call depth %d, %d script arguments); drawn as object %d\n",
                (int) r->frame - 1, (unsigned) i, (unsigned) d->call, (double) d->box[0], (double) d->box[1], (double) d->box[2],
                (double) d->box[3],
                (int) d->code, (unsigned) d->at, (unsigned) (d->at >= 8u ? d->at - 8u : 0u), (unsigned long) d->word, (unsigned) d->depth,
                (int) d->entry, (int) d->callDepth, (int) d->args, (int) d->as);
        ++*lines;
    }
    if (r->count > kept) {
        logInfo("m0bd: run game frame %d: %u more draws, not kept\n", (int) r->frame - 1, (unsigned) (r->count - kept));
        ++*lines;
    }
}
// The open run is whole: it is the standing one, or a new one, which is said.
static M0B_CODE void m0bSiteRunClose(bool always) {
    M0bRun* now = &m0bRunNow;
    if (now->frame == 0) return;
    size_t from = __builtin_offsetof(M0bRun, object);
    bool same = m0bRunLast.frame != 0 && memcmp((const char*) now + from, (const char*) &m0bRunLast + from, sizeof(*now) - from) == 0;
    if (!same || always || m0bRunStood % 512u == 0) m0bSiteRunSay(now, m0bRunStood, &m0bRunLines);
    if (!same) {
        m0bRunLast = *now;
        m0bRunStood = 0;
    }
    m0bRunStood++;
    now->frame = 0;
}
static M0B_CODE void m0bSiteRunOpen(int32_t frame, int32_t object) {
    memset(&m0bRunNow, 0, sizeof(m0bRunNow));
    m0bRunNow.frame = frame;
    m0bRunNow.object = object;
    m0bRunNow.held = m0bRunHeld;
}
// A pass's Step link (CtrM0b_step), once it is known whether the pass is a held one: the pass before it has drawn
// all it draws, and its run is whole, a run of no draws when it drew none of the object. `object`: the watched one.
// `held`: the pass under way is a held one. With no runner, the run's exit: the open run, and the standing one with
// the frames it stood for.
static M0B_CODE void m0bSiteRunPass(const Runner* runner, int32_t object, bool held) {
    if (runner == nullptr) {
        m0bSiteRunClose(true);
        if (m0bRunLast.frame != 0 && m0bRunStood > 1u) {
            logInfo("m0bd: run: the last run (game frame %d) stood %u frames at the exit\n", (int) m0bRunLast.frame - 1, (unsigned) m0bRunStood);
        }
        return;
    }
    if (m0bRunNow.frame == 0) m0bSiteRunOpen((int32_t) runner->frameCount + 1, object);
    m0bSiteRunClose(false);
    m0bRunHeld = held;
}
static M0B_CODE void m0bSiteRun(const VMContext* vm, const Instance* inst, const ComposeEventSite* site, uint32_t call, int32_t as,
                                const float* box) {
    int32_t frame = (int32_t) vm->runner->frameCount + 1;
    if (frame != m0bRunNow.frame) {
        m0bSiteRunClose(false); // a run of a pass whose Step link was not reached
        m0bSiteRunOpen(frame, inst->objectIndex);
    }
    M0bRun* now = &m0bRunNow;
    if (M0B_RUN_DRAWS > now->count) {
        M0bRunDraw* d = &now->draws[now->count];
        d->code = site->code;
        d->as = as;
        d->entry = vm->currentCodeIndex;
        d->callDepth = (int32_t) vm->callDepth;
        d->args = (int32_t) vm->scriptArgCount;
        d->instance = (int32_t) inst->instanceId;
        d->x = (float) inst->x;
        d->y = (float) inst->y;
        d->at = site->at;
        d->call = call;
        d->depth = site->depth;
        d->word = m0bSiteWord(site);
        if (box != nullptr) memcpy(d->box, box, sizeof(d->box));
    }
    now->count++;
}
static M0B_CODE void m0bSiteSay(const VMContext* vm, const Instance* inst, uint32_t call, int32_t as, const float* box) {
    static uint32_t seen[96][4];
    static uint32_t said;
    if (inst == nullptr || (m0bWatch != 65535 && inst->objectIndex != m0bWatch)) return;
    ComposeEventSite site;
    m0bSite(vm, &site);
    if (m0bWatch != 65535) m0bSiteRun(vm, inst, &site, call, as, box);
    if (said >= 96u) return;
    const uint32_t key[4] = { (uint32_t) inst->objectIndex, (uint32_t) site.code, site.at, site.depth << 8 | call };
    uint32_t own = 0;
    for (uint32_t i = 0; said > i; i++) {
        if (memcmp(seen[i], key, sizeof(key)) == 0) return;
        own += seen[i][0] == key[0];
    }
    if (m0bWatch == 65535 && own >= 8u) return;
    memcpy(seen[said++], key, sizeof(key));
    logInfo("m0bd: object %d instance %d call %u: site code %d at %u (%u script frames; the VM's entry %d, event %d/%d of object %d); "
            "the entry is %u bytes, its bytecode %s, the word before the address %08lx: %s%s; drawn as object %d\n",
            (int) inst->objectIndex, (int) inst->instanceId, (unsigned) call, (int) site.code, (unsigned) site.at, (unsigned) site.depth,
            (int) vm->currentCodeIndex, (int) vm->currentEventType, (int) vm->currentEventSubtype, (int) vm->currentEventObjectIndex,
            (unsigned) site.end, site.bytecode != nullptr ? "in memory" : "not there", (unsigned long) m0bSiteWord(&site),
            ComposeEvent_siteIsCall(&site) ? "a call" : "no call", VM_aotIsFront(vm, site.code) ? "; the entry is bound to a front" : "",
            (int) as);
}

// The object an instance's draws and its lingering copy pass to the composer (m0bRuleSiteOf): the site object kept
// at its creation, or its own. `inst` has an object index the composer takes. An instance never asked (made before
// the pack was open, or by code that does not go through the runner's create) of an object some row scopes by its
// creator is counted, and the count is reported: such a draw is placed as its object's, which may not be the row's.
static inline uint16_t m0bSiteOf(M0b* m, const Instance* inst) {
    uint32_t object = (uint32_t) inst->objectIndex;
    if (!inst->siteAsked && m->creates && (m->scoped[object / 32u] >> (object % 32u) & 1u) != 0) m->siteUnasked++;
    return (uint16_t) m0bRuleSiteOf(inst->siteObject, object);
}

// A draw of an object the pack has draw rows for: the composer's answer for its site, COMPOSE_SITE_UNKNOWN included
// (compose.h, "Which call of an event drew"; which question is asked: m0bRuleDrawSite). The key is the drawing
// instance's object and the entry of the event that is running: an inherited event's entry is the ancestor's, with
// the instance's own object. The guard on the address is a guard and not a proof (an address left by an earlier call
// of the same code passes it): what the builder does not number is the first line of defence. Reads only.
static M0B_CODE uint32_t m0bDrawSiteAsk(const M0b* m, const VMContext* vm, uint32_t object, ComposeEventSite* site, uint32_t* how) {
    bool has = m0bSite(vm, site);
    *how = m0bRuleDrawSite(has, has && ComposeEvent_siteIsCall(site), has && VM_aotIsFront(vm, site->code));
    if (*how == M0B_DRAW_CALL) return Compose_drawSite(m->decl, object, (uint32_t) site->code, site->at);
    if (*how == M0B_DRAW_ENTRY) return Compose_drawSiteEntry(m->decl, object, (uint32_t) site->code);
    return Compose_drawSite(m->decl, object, COMPOSE_CODE_NONE, 0);
}

// The same for a draw the adapter resolves: the object it passes. COMPOSE_SITE_UNKNOWN is a fault and never a
// placement: the draw passes its object for this frame, COMPOSE_FAULT_SITE goes into the probes of this frame's end
// (here, and again where the end's samples are taken: m0bSample), a line gives the tuple, and the interval ends at
// the end of the frame's draw (CtrM0b_done) and stays ended: the entry stays as it is, so every frame would be the
// fault's. An entry asked alone whose rows are all the object's own answers the object, with no fault; that is said
// (four lines a run), so a build that binds such an entry is seen.
static const char* const m0bDrawHows[3] = { "no event's code runs", "the call's address is known",
                                            "the entry keeps no instruction position (bound to a front, or the address is after no call)" };
static uint32_t m0bDrawnKept = COMPOSE_SITE_UNKNOWN; // a held pass's kept draw: what it passed when the game made it
static uint32_t m0bDrawnLast;                        // (ctr_m0b_hold.inc), and what the last such draw passed
static M0B_CODE uint32_t m0bDrawSite(M0b* m, const VMContext* vm, uint32_t object) {
    if (m0bDrawnKept != COMPOSE_SITE_UNKNOWN) return m0bDrawnKept;
    ComposeEventSite site;
    uint32_t how;
    uint32_t as = m0bDrawSiteAsk(m, vm, object, &site, &how);
    m->drawAsks++;
    if (as == COMPOSE_SITE_UNKNOWN) {
        m->siteFault = true;
        m->probes.fault = COMPOSE_FAULT_SITE;
        if (m->drawBad++ == 0)
            logInfo("m0bd: room %d group %d frame %u: FAULT: object %u draws from code %d (%u bytes) at %u; %s (the word before the "
                    "address %08lx, %u script frames, event %d/%d of object %d) and %s. Drawn as the object's\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) object, (int) site.code,
                    (unsigned) site.end, (unsigned) site.at, m0bDrawHows[how], (unsigned long) m0bSiteWord(&site), (unsigned) site.depth,
                    (int) vm->currentEventType, (int) vm->currentEventSubtype, (int) vm->currentEventObjectIndex,
                    how == M0B_DRAW_ENTRY ? "a row of the object in that entry is a scene's, or the object has rows and none in it"
                                          : "the pack's rows for the object have no such call");
        m0bDrawnLast = object;
        return object;
    }
    if (how == M0B_DRAW_ENTRY && 4u > m->drawBlind++)
        logInfo("m0bd: room %d group %d frame %u: object %u draws from code %d (%u bytes) at %u; %s (the word before the address "
                "%08lx, %u script frames, event %d/%d of object %d): its rows in that entry are all its own, the draw is the object's\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) object, (int) site.code, (unsigned) site.end,
                (unsigned) site.at, m0bDrawHows[how], (unsigned long) m0bSiteWord(&site), (unsigned) site.depth, (int) vm->currentEventType,
                (int) vm->currentEventSubtype, (int) vm->currentEventObjectIndex);
    if (as != object) m->drawGiven++;
    else m->drawPlain++;
    m0bDrawnLast = as;
    return as;
}

enum { M0B_SANS_BALLOON = 189, M0B_SANS_BODY = 518, M0B_SANS_CONTROLLER = 520, M0B_SANS_WRITER = 784 };
static uint16_t m0bSansSpeechDraw(M0b* m, const VMContext* vm, const Instance* inst, uint16_t own);

// The same creation-site key can name speech or an unrelated writer. In this scene only a Draw can distinguish
// them; a homogeneous run, which compares objects and kept sites alone, must not give either the other's answer.
static inline bool m0bSitePerDraw(const M0b* m, uint32_t own) {
    return (own == M0B_SANS_BALLOON || own == M0B_SANS_WRITER) && m->battle.group == 95 && m->battle.room == 306;
}
// The draws m0bDrawnAs asks the speech selector about. A cache learner must not answer them from the stored key;
// every other draw of those objects has the stored key's answer, and keeps the caches.
static inline bool m0bSansSpeechInst(const M0b* m, const Instance* inst) {
    uint32_t own = (uint32_t) inst->objectIndex;
    return m0bSitePerDraw(m, own) && inst->creatorObject == M0B_SANS_CONTROLLER + 1u && m0bRuleSiteOf(inst->siteObject, own) == own;
}

// The object a draw of `inst` passes to the composer: m0bSiteOf's, or for an object with draw rows its site's. (An
// object with a draw row has no row by its creator, so the index kept with its instances is its own; an object
// without a draw row never asks.) A lingering copy is the engine's own draw of a kept picture: it passes m0bSiteOf's.
static inline uint16_t m0bDrawnAs(M0b* m, const VMContext* vm, const Instance* inst) {
    uint32_t own = (uint32_t) inst->objectIndex;
    uint16_t object = m0bSiteOf(m, inst);
    if (__builtin_expect((m->sited[own / 32u] >> (own % 32u) & 1u) != 0, 0)) object = (uint16_t) m0bDrawSite(m, vm, own);
    else if (__builtin_expect(m0bSansSpeechInst(m, inst), 0))
        object = m0bSansSpeechDraw(m, vm, inst, object);
    return object;
}

// compose_m0b_site in a frame that is left to the existing route: what the draw would pass (-1: a fault). Nothing is
// counted and no interval ends.
static M0B_CODE int32_t m0bWatchAs(const VMContext* vm) {
    const M0b* m = m0bState;
    const Instance* inst = vm->currentInstance;
    if (m == nullptr || inst == nullptr || inst->objectIndex < 0 || inst->objectIndex >= COMPOSE_MAX_OBJECTS) return (int32_t) COMPOSE_NO_OBJECT;
    uint32_t object = (uint32_t) inst->objectIndex, how;
    if ((m->sited[object / 32u] >> (object % 32u) & 1u) == 0) return (int32_t) m0bRuleSiteOf(inst->siteObject, object);
    ComposeEventSite site;
    return (int32_t) m0bDrawSiteAsk(m, vm, object, &site, &how);
}
#ifdef CTRPORT_M0B_T1 // the release form (relreset step 5, rcjoin r15): it reads no composer key ("Lab keys in a release"),
#define m0bMode ((int8_t) M0B_PLACED) // so it composes placed, on backend 2 (M0B_BACKEND_BUILT), with no switch to say otherwise
#define M0B_BACKEND_BUILT 2
#else
static int8_t m0bMode;
static bool m0bGiven; // --ini set the mode: settings.ini does not
#define M0B_BACKEND_BUILT 1 // the lab and -pt forms: backend 2 when a run asks (compose_m0b_backend, drawpath)
#endif
// The probes arm in a fight this tree does not split: the runner (from the Step link, which has it) and the arm's own
// stand-in for the split's state there (m0bPlainFrame).
static Runner* m0bRunner;
// The game frame a fallback line names (no fallback is silent): the runner's frame count at the last Step
// link, -1 before the first. Each line where the existing route takes over from the composer ends with it and the
// fallback's name, "(game frame N; NAME)", so drawpath's piccmp can mark each picture's route.
static int32_t m0bGameFrame(void) {
    return m0bRunner != nullptr ? (int32_t) m0bRunner->frameCount : -1;
}

#if defined(CTRPORT_HGSKIP)
static uint8_t m0bHgSkipOn; // compose_m0b_hgskip (lab): 1 skip the covered strips; hgskipdiag: 2 count only
// The game frame whose strips hgskip last skipped (or, count only, would have), and the refusals and interval ends that
// then came in that frame: the cover may have gone the existing route (a late refusal). Kept in the
// product (no silent wrong picture): a running count, a line for each, and the summary's count.
static int32_t m0bHgsFrame = -1;
static uint32_t m0bHgsLate;
static M0B_CODE __attribute__((cold, noinline)) void m0bHgsLateSay(const char* what, const char* reason) {
    logInfo("m0bf: hgskip: game frame %d: %s (%s) after the strips were skipped (HGS_LATE_REFUSAL %u, unexpected)\n", (int) m0bGameFrame(),
            what, reason, (unsigned) ++m0bHgsLate);
}
// The pins are bound in a Step (CtrM0b_step, the first after the ini arms the lever: a load-time cost, never a Draw's;
// on Old 2DS the bind inside the first roundedge Draw cost 5.35 MI, a 5-vblank freeze). A strips call
// that finds them unbound refuses and is counted (UNEXPECTED; the harness requires 0).
static bool m0bHgsBound;
static M0B_CODE void m0bHgsBindStep(const Runner* runner); // (ctr_hgskip.inc)
#endif
#if defined(CTRPORT_HGSKIP_DIAG)
#define HGS_DIAG_ON 1
// compose_m0b_hgskip_lab (lab bits, ctr_hgskip.inc HGS_LAB_*): 1 a line for every strips call's answer; the rest are
// the fixtures' mutants, each one term of the predicate left out (they must show in the pictures).
static uint16_t m0bHgsLab;
static int32_t m0bHgsForced = -1; // (lab HGS_LAB_LATE: the skip frame whose late refusal was forced)
static M0B_CODE void m0bHgsForceLate(M0b* m); // (ctr_hgskip.inc)
#else
#define HGS_DIAG_ON 0
#endif
// A composed interval's unexpected end: the existing route draws from here. A playtest build also
// counts it in the flight encounter's summary (CtrPlay_flightIntervalEnded), and the frame's draw names it.
static M0B_CODE void m0bEndInterval(M0b* m, const char* reason) {
    if (!m->admitted) return;
#if defined(CTRPORT_HGSKIP)
    if (m0bHgsFrame == m0bGameFrame()) m0bHgsLateSay("the interval ended", reason);
#endif
#ifdef CTRPORT_PLAY_ADMISSION
    m->flightDrawWhy = reason;
    if (m0bRunner != nullptr)
        CtrPlay_flightIntervalEnded(m0bRunner, m->battle.room, m->admission.play, reason, false);
#else
    (void) reason;
#endif
    m->admitted = false;
    m->ended++;
}
static Bs* m0bPlain;
// The split states' generations (M0bBattle.gen): one counter, and the next number for
// each state made, so a state made again is a new one whatever address it is given. The stand-in's (m0bPlainBs) is
// numbered where it is made again. The route makes its state in battlesplit's frame start just before calling
// CtrM0b_frameStart (bsMake, zeroed: no frame drawn), and every frame it draws counts one, so a state there with no
// frame drawn is numbered as made (m0bRouteMade; one the route made and never drew is numbered again, and nothing was
// held of it). Never by address: the stand-in made after the route's state was freed can take its address.
static uint32_t m0bGenLast, m0bRouteGen, m0bPlainGen;
static M0B_CODE void m0bRouteMade(void) {
    if (bsState.bs != nullptr && bsState.bs->frames == 0) m0bRouteGen = ++m0bGenLast;
}
static inline __attribute__((always_inline)) uint32_t m0bSplitGen(const Bs* bs) {
    return bs == m0bPlain ? m0bPlainGen : m0bRouteGen;
}
static uint8_t m0bTrace; // compose_m0b_trace: a log line for each new kind of sprite or rectangle draw that holds the view
static M0bSprite m0bSpr = { -1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f, 0 };
static M0bText m0bTxt;
// The call's draw alpha as its entry has it, for CtrPlaceDraw.alpha: M0B_ALPHA_KNOWN | m0bRuleDrawAlpha's byte, or 0
// where the entry does not know it (the backend is told 255). Zero-initialised: no late data. Every entry that goes
// to m0bBefore sets it first, m0bBefore takes it.
static uint16_t m0bAlphaNow;
// The kept last draw (m0bRuleRetain*): the drawSprite entries' one test, set for a frame of an admitted interval with
// such a row whose slot has not retired (m0bViews); and the slot whose draw m0bBefore is asking now (m0bRetainReplay),
// in place of the running instance's. Zero-initialised: no late data.
static uint8_t m0bRetainOn;
static const M0bRetainSlot* m0bRetainNow;
// The rule's one copy (m0bRuleDrawAlpha inlined at each of the 29 entries cost about 1.4 KB of late code, and m0bdp41
// outgrew the late code reserve): the full entries' M0B_ALPHA and the fast entries (ctr_m0b_fast.inc) call it.
static M0B_LEAN_CODE uint8_t m0bAlphaByte(float a) {
    return m0bRuleDrawAlpha(a);
}
static M0B_CODE void m0bAlphaIs(float a) {
    m0bAlphaNow = (uint16_t) (M0B_ALPHA_KNOWN | m0bAlphaByte(a));
}
#define M0B_ALPHA(a) m0bAlphaIs(a)
static struct { uint8_t backend, runGuard; } m0bOptions = { M0B_BACKEND_BUILT, 1 }; // Share the late-data word. Backend 2 requests the emitter.
#define m0bBackendAsked (m0bOptions.backend)
static uint32_t m0bBackendAbsent;   // the intervals backend 2 was asked of a build that has none (M0B_BACKEND_ABSENT)
// Backend 2 asked of a build without the draw path (no emitter): said and counted once an interval, and once a battle
// for one this tree does not split, never quiet. `what` is what the build does instead.
static M0B_CODE void m0bBackendAbsentSay(int32_t room, int32_t group, const char* what) {
    m0bBackendAbsent++;
    logInfo("m0bq: room %d group %d: backend 2 is asked (compose_m0b_backend = 2) and this build has none (no draw path): %s, "
            "interval %u of the run (game frame %d; M0B_BACKEND_ABSENT)\n",
            (int) room, (int) group, what, (unsigned) m0bBackendAbsent, (int) m0bGameFrame());
}
static uint8_t m0bList; // compose_m0b_list: a line a frame with its piece list's number (modes 1 and 9)
// compose_m0b_fast (ctr_m0b_fast.inc): 1 the fast sprite and part entries where a backend draws every piece, 2 their
// shadow check; 0 the full entries. Default to the fast entries.
static uint8_t m0bFastOn = 1;
// compose_m0b_runs, compose_m0b_runlog, compose_m0b_runguard (ctr_m0b_fast.inc, "The runner's plain runs on the pieces").
static uint8_t m0bRunsOn, m0bRunLog;
// compose_m0b_fastrow plus 268435456 (lab rows only): the copies' asks walk the pool as before
// (m0bRuleCopyNext at every ask), for the console A/B in one package. 0, the default: each ask is one compare.
static uint8_t m0bAsksWalk;
#if defined(CTRPORT_STRIPFRONT) && !defined(CTRPORT_M0B_T1) // T1: no lab key read ("Lab keys in a release")
// The strips front's off arm (z_stripfront.c; weak: a build of this file without the front has no flag). The console
// row's key, compose_m0b_fastrow, plus 524288: the front on; without that bit, off.
extern uint8_t CtrStripfront_off __attribute__((weak));
static M0B_CODE void m0bStripfrontArm(int32_t p) {
    if (&CtrStripfront_off == nullptr) return;
    CtrStripfront_off = (p & 524288) == 0 ? 1 : 0; // fastrow-bits: 524288
    logInfo("stripfront: fastrow %d: the strips front %s\n", (int) p, CtrStripfront_off != 0 ? "off" : "on");
}
#define M0B_STRIPFRONT_ARM(p) m0bStripfrontArm(p)
#else
#define M0B_STRIPFRONT_ARM(p) ((void) 0)
#endif
static void m0bFastReport(const M0b* m);
static int32_t m0bRefuseAt; // compose_m0b_refuseat: the game frame of the test refusal (ctr_m0b_fast.inc), 0 none
static uint8_t m0bUncut;    // compose_m0b_uncut: 1, a fast draw's pieces are not cut to its box (a test, ctr_m0b_fast.inc)
static uint8_t m0bNoEmpty;  // compose_m0b_noempty: 1, a fast draw of no pieces is not bracketed (a test, ctr_m0b_fast.inc)
// compose_m0b_uniform (ctr_m0b_fast.inc, composer rev 18's mark; with compose_m0b_fast = 1 only): 1, a fast draw whose
// answer is marked (Compose_answerUniform) is not committed; 2, every draw is committed and the shadow check runs: a
// second class state that skips the marked draws' commits answers each fast draw again, and the frame's keep table is
// tested against the composer's promise. 0, the default: nothing.
static uint8_t m0bUniform;
static void m0bUniFrame(void);
static void m0bUniReset(void);
static void m0bUniFull(const M0b* m, const ComposeResolved* res);
// compose_m0b_quiet (Split on the pieces, mode 9): 1, a placed draw the renderer's entry would drop is
// resolved, committed, landed and counted as any other, and nothing of it reaches the backend: no bracket, no piece,
// no call, no extend copy (m0bQuiet). The test is the renderer's own (CtrRenderer_alphaNoop: makeColor's alpha 0
// under a blend that keeps the target, no shader effect), asked after the composer's answer (compose.h: a draw at
// alpha 0 is resolved and committed like any other; only its emission may be skipped). 0, the default: all placed.
static uint8_t m0bQuietOn;
typedef struct {
    uint32_t draws, pieces; // the draws not placed and the pieces they had, since the last report
    uint32_t kept;          // draws the test took that were placed all the same (a group run open, a fill, a pass, a test)
} M0bQuietCount;
static M0bQuietCount m0bQuietN;
bool CtrRenderer_alphaNoop(const Renderer* renderer, float alpha);
// The game's own scissor, its viewport and the bound target's size, in surface pixels (ctr_renderer.c's end; m0bBottomDrawn).
bool CtrRenderer_m0bScissor(const Renderer* renderer, int32_t* g);
// The group fixture (test words only, for the GROUP tests): with compose_m0b_fakegroup = P
// (1..254) and compose_m0b_fakegroup_object = N (or N,M: two objects, same mask and P), in Split on the pieces (mode 9), each draw of an instance of object N
// exactly (not a child's) whose one piece is a plane's (a TRANSLATE piece on a panel) is given a GROUP piece in its
// place: mask 1, drawn at its PC place, the call at the game's own alpha. A run is the consecutive draws given one (the
// composer's rule), and its picture goes where the replaced piece was, once, at alpha P (compose_m0b_groupfault = 1:
// 255 - P, a wrong answer the tests must catch). A replaced piece that moves by part of a pixel is refused. Each
// object's draws make their own runs; a draw of the other object straight after a run's last is in that run (the
// backend's rule: consecutive draws with one mask), and that is said once a run.
static uint8_t m0bFakeGroup, m0bGroupFault;
static int32_t m0bFakeGroupObject = -1, m0bFakeGroupObject2 = -1;
typedef struct {
    bool open;          // a run is open (its last draw is `last`)
    bool differs;       // a later draw of the run had another place than its first: said once a run
    bool foreign;       // the pack's own mask 1 was met: said once a run
    bool mixed;         // a draw of the other object joined the run: said once a run
    int32_t object;     // the run's first draw's object
    uint32_t first, last;
    CtrPlacePiece copy; // the run's answer: its first replaced piece's panel, move and clip, at alpha P
} M0bFakeGroup;
static M0bFakeGroup m0bFg;
static uint8_t m0bKeep; // a test's mask (compose_m0b_keep): in compose mode these draws go the existing way. 1 text,
                        // 2 rectangles, 4 sprites, 8 the other calls; 16 arena draws, 32 top draws; 64 fills
// The fill m0bFill emits: the call's colour and alpha, and for a sprite its item and the texel under the view (its
// place in the item's stored part). tpag -1: a rectangle.
typedef struct {
    int32_t tpag;
    float sx, sy;
    uint32_t color;
    float alpha;
} M0bFillCall;
static M0bFillCall m0bFillCall;
// The source rectangle a sprite's fill is drawn from: this much of a texel about the texel's middle, so every vertex
// samples that texel alone under either filter.
#define M0B_FILL_SPAN (1.0f / 1024.0f)

// The counters around the room draw (compose_m0b's tens, above).
__asm__(".pushsection .text_m0b,\"ax\",%progbits\n"
        ".arm\n.balign 4\n.global m0bPerfSvc\n.type m0bPerfSvc, %function\n"
        "m0bPerfSvc:\n"
        "push {r0}\nldr r0, [sp, #4]\nldr r3, [sp, #8]\nsvc 0x3e\n"
        "pop {r3}\nstm r3, {r1,r2}\nbx lr\n"
        ".size m0bPerfSvc, .-m0bPerfSvc\n"
        ".popsection\n");
Result m0bPerfSvc(u64* out, PerfCounterOperation op, u32 param1, u64 param2);

typedef struct {
    int32_t frame;
    uint32_t ticks, cycles, e0, e1;
    uint32_t draws; // the draws the composer answered in the frame (none in modes 0 and 4)
} M0bPmuRow;
enum { M0B_PMU_SETS = 6, M0B_PMU_ROWS = 2048 };
static int8_t m0bPmu;      // compose_m0b's tens: 0 off, else the event pair's number
static int8_t m0bPmuState; // 0 untried, 1 counting, 2 the ticks alone, -1 no table
static bool m0bPmuIn;
static uint32_t m0bPmuN;
static M0bPmuRow* m0bPmuRows;
static M0bPmuRow m0bPmuOpen;

static M0B_CODE uint32_t m0bPmuGet(PerfCounterRegister reg) {
    u64 value = 0;
    m0bPerfSvc(&value, PERFCOUNTEROP_GET_VALUE, reg, 0);
    return (uint32_t) value;
}

// The rows' file on the card, which the PC fetches with the run's files (--send-files). The log is no place for them:
// a dump at the run's exit is cut short when the log's stream ends first (one run kept 555 of
// its 908 rows). Made empty and noted for the PC when the counters start, on the main thread inside the run; each
// dump adds its rows.
#ifdef CTRPORT_GAME_DIR
#define M0B_PMU_FILE CTRPORT_GAME_DIR "/m0bpmu.txt"
#else
#define M0B_PMU_FILE "sdmc:/3ds/undertale-3ds/m0bpmu.txt"
#endif
static bool m0bPmuCounted; // the counters ran: kept for the rows' header past m0bPmuStop
static bool m0bPmuFiled;   // the file was made by this run

static M0B_CODE void m0bPmuFile(void) {
    FILE* f = fopen(M0B_PMU_FILE, "w");
    if (f == nullptr) {
        logInfo("m0b: pmu: no file %s: the rows will be lost\n", M0B_PMU_FILE);
        return;
    }
    fclose(f);
    m0bPmuFiled = true;
    CtrLinkFiles_note(M0B_PMU_FILE);
}

static M0B_CODE void m0bPmuDump(void) {
    static const char* const names[M0B_PMU_SETS] = { "instruction-cache misses, instructions", "data-cache read misses, write misses",
                                                     "stalls for instructions, stalls on the store queue", "micro TLB misses, main TLB misses",
                                                     "data-hazard stalls, branches mispredicted", "data-cache reads, writes" };
    if (m0bPmuRows == nullptr || m0bPmuN == 0) return;
    // One write: a header line, then a line a frame.
    uint32_t n = m0bPmuN, size = 256u + n * 96u, used = 0, wrote = 0;
    m0bPmuN = 0;
    char* text = (char*) malloc(size);
    FILE* f = text != nullptr && m0bPmuFiled ? fopen(M0B_PMU_FILE, "a") : nullptr;
    if (f != nullptr) {
        used = (uint32_t) snprintf(text, size, "m0b: pmu mode %d pair %d (a, b: %s): %u frames, %s\n", (int) m0bMode, (int) m0bPmu,
                                   names[m0bPmu - 1], (unsigned) n, m0bPmuCounted ? "counters" : "ticks alone");
        for (uint32_t k = 0; n > k && size > used + 96u; k++) {
            const M0bPmuRow* r = &m0bPmuRows[k];
            used += (uint32_t) snprintf(text + used, size - used, "m0b: pmu f=%d t=%u c=%u a=%u b=%u d=%u\n", (int) r->frame,
                                        (unsigned) r->ticks, (unsigned) r->cycles, (unsigned) r->e0, (unsigned) r->e1, (unsigned) r->draws);
        }
        wrote = (uint32_t) fwrite(text, 1, used, f);
        if (fclose(f) != 0) wrote = 0;
    }
    free(text);
    logInfo("m0b: pmu mode %d pair %d (a, b: %s): %u frames, %s; %u of %u bytes written to %s%s\n", (int) m0bMode, (int) m0bPmu,
            names[m0bPmu - 1], (unsigned) n, m0bPmuCounted ? "counters" : "ticks alone", (unsigned) wrote, (unsigned) used, M0B_PMU_FILE,
            wrote == used && used != 0 ? "" : ": THE ROWS ARE LOST");
}

// The run's exit: the counters go back to the kernel (later frames, if any, keep their ticks), and the rows are filed.
static M0B_CODE void m0bPmuStop(void) {
    u64 value = 0;
    if (m0bPmuState == 1) {
        m0bPerfSvc(&value, PERFCOUNTEROP_DISABLE, 0, 0);
        m0bPmuState = 2;
    }
    m0bPmuDump();
}

static M0B_CODE void m0bPmuStart(void) {
    static const uint8_t events[M0B_PMU_SETS][2] = {
        { PERFCOUNTEREVT_CORE_INST_CACHE_MISS, PERFCOUNTEREVT_CORE_INST_EXECUTED },
        { PERFCOUNTEREVT_CORE_DATA_CACHE_READ_MISS, PERFCOUNTEREVT_CORE_DATA_CACHE_WRITE_MISS },
        { PERFCOUNTEREVT_CORE_STALL_BY_LACK_OF_INST, PERFCOUNTEREVT_CORE_STALL_BY_LSU_FULL },
        { PERFCOUNTEREVT_CORE_DATA_MICRO_TLB_MISS, PERFCOUNTEREVT_CORE_MAIN_TLB_MISS },
        { PERFCOUNTEREVT_CORE_STALL_BY_DATA_HAZARD, PERFCOUNTEREVT_CORE_BRANCH_MISS_PREDICTED },
        { PERFCOUNTEREVT_CORE_DATA_CACHE_READ, PERFCOUNTEREVT_CORE_DATA_CACHE_WRITE },
    };
    m0bPmuState = -1;
    m0bPmuRows = (M0bPmuRow*) malloc(M0B_PMU_ROWS * sizeof(M0bPmuRow));
    if (m0bPmuRows == nullptr) return;
    m0bPmuState = 2;
    m0bPmuFile();
    u64 value = 0;
    s64 luma = 0;
    if (R_FAILED(svcGetSystemInfo(&luma, 0x10000, 0))) {
        logInfo("m0b: pmu: no Luma3DS, the ticks alone\n");
        return;
    }
    m0bPerfSvc(&value, PERFCOUNTEROP_DISABLE, 0, 0); // frees a lock a run that crashed left
    Result r = m0bPerfSvc(&value, PERFCOUNTEROP_ENABLE, 0, 0);
    if (R_FAILED(r)) {
        logInfo("m0b: pmu: the counters are refused (%08lX), the ticks alone\n", (unsigned long) r);
        return;
    }
    m0bPerfSvc(&value, PERFCOUNTEROP_SET_EVENT, PERFCOUNTERREG_CORE_COUNT_REG_0, events[m0bPmu - 1][0]);
    m0bPerfSvc(&value, PERFCOUNTEROP_SET_EVENT, PERFCOUNTERREG_CORE_COUNT_REG_1, events[m0bPmu - 1][1]);
    m0bPmuState = 1;
    m0bPmuCounted = true;
    logInfo("m0b: pmu: counters on, pair %d\n", (int) m0bPmu);
}

static M0B_CODE void m0bPmuBegin(const Runner* runner) {
    if (m0bPmuState == 0) m0bPmuStart();
    if (0 > m0bPmuState || m0bPmuN >= M0B_PMU_ROWS) return;
    M0bPmuRow* r = &m0bPmuOpen;
    r->frame = runner->frameCount;
    r->cycles = r->e0 = r->e1 = 0;
    m0bPmuIn = true;
    r->ticks = (uint32_t) svcGetSystemTick();
    if (m0bPmuState != 1) return;
    r->e0 = m0bPmuGet(PERFCOUNTERREG_CORE_COUNT_REG_0);
    r->e1 = m0bPmuGet(PERFCOUNTERREG_CORE_COUNT_REG_1);
    r->cycles = m0bPmuGet(PERFCOUNTERREG_CORE_CYCLE_COUNTER);
}

static M0B_CODE void m0bPmuEnd(uint32_t draws) {
    uint32_t cycles = 0, e0 = 0, e1 = 0;
    if (m0bPmuState == 1) {
        cycles = m0bPmuGet(PERFCOUNTERREG_CORE_CYCLE_COUNTER);
        e0 = m0bPmuGet(PERFCOUNTERREG_CORE_COUNT_REG_0);
        e1 = m0bPmuGet(PERFCOUNTERREG_CORE_COUNT_REG_1);
    }
    uint32_t ticks = (uint32_t) svcGetSystemTick();
    m0bPmuIn = false;
    M0bPmuRow* r = &m0bPmuRows[m0bPmuN++];
    r->frame = m0bPmuOpen.frame;
    r->ticks = ticks - m0bPmuOpen.ticks;
    r->cycles = cycles - m0bPmuOpen.cycles;
    r->e0 = e0 - m0bPmuOpen.e0;
    r->e1 = e1 - m0bPmuOpen.e1;
    r->draws = draws;
}

// The counts since the last report. `drawn`: draws the composer's answer drew (compose mode), or would have (compare
// mode: the rule passed them and the existing route drew them).
static void m0bpReport(M0b* m);
// A hold in force at an interval's end, and a hold's counts (ctr_m0b_hold.inc).
static void m0bhDrop(M0b* m, const char* why);
static void m0bhReport(const M0b* m);
static void m0bhForget(void);
static M0bHoldState m0bhHold;
static bool m0bhMade; // the probes arm made this frame (m0bViews): its draws are the existing route's
// Who gives a PRESENTATION probe (compose.h): the game's own read (M0BH_SHOWS_GAME); on a held pass the port's copy
// of the damage number (M0BH_SHOWS_COPY: m0bRulePresentHeld over m0bhPresentLeft, the most frames a copied writer
// had left; ctr_m0b_hold.inc, m0bhCopyTake); after the hold the copy's last value, m0bhPresentValue, until the
// game's own read is that value (M0BH_SHOWS_KEPT: m0bRulePresentKept). A new admission gives the game's again.
enum { M0BH_SHOWS_GAME, M0BH_SHOWS_COPY, M0BH_SHOWS_KEPT };
static uint8_t m0bhPresent;
static uint32_t m0bhPresentLeft;
static float m0bhPresentValue;
// The last sample's game read of a PRESENTATION probe is unmet (m0bRulePresentWaits): a hold takes the port's copy.
static bool m0bhWriterLive;
// Who created an instance: the counts at the interval's report.
static M0B_CODE void m0bSiteReport(M0b* m) {
    if (m->drawAsks != 0) {
        logInfo("m0bd: room %d group %d: %u draws of objects with draw rows: %u passed a scene's site object, %u their own object\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->drawAsks, (unsigned) m->drawGiven, (unsigned) m->drawPlain);
        m->drawAsks = m->drawGiven = m->drawPlain = 0;
    }
    if (m->siteAsks == 0 && m->siteChanges == 0 && m->siteUnasked == 0) return;
    logInfo("m0bs: room %d group %d: %u instances asked their site object at their create, %u given one, %u asked again at a change of object; "
            "%u draws by an instance never asked, of an object a row scopes by its creator%s\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->siteAsks, (unsigned) m->siteGiven, (unsigned) m->siteChanges,
            (unsigned) m->siteUnasked, m->siteUnasked != 0 ? " (PLACED AS THE OBJECT'S: not the row's layout)" : "");
    m->siteAsks = m->siteGiven = m->siteChanges = m->siteUnasked = 0;
}

#ifdef COMPOSE_LINGER_EXCURSION
static M0B_CODE uint32_t m0bLingerTakeBucket(int32_t result) {
    if (result >= 0 && result < COMPOSE_LINGER_MAX) return 0;
    if (result < 0 && result >= COMPOSE_LINGER_EXCURSION_KIND) return (uint32_t) -result;
    return M0B_LINGER_TAKE_UNKNOWN;
}

static M0B_CODE const char* m0bLingerTakeName(uint32_t bucket) {
    static const char* const names[] = {
        [-COMPOSE_LINGER_NO_EXCURSION] = "NO_EXCURSION",
        [-COMPOSE_LINGER_EXCURSION_UNSAMPLED] = "EXCURSION_UNSAMPLED",
        [-COMPOSE_LINGER_EXCURSION_GENERATION] = "EXCURSION_GENERATION",
        [-COMPOSE_LINGER_EXCURSION_STEP] = "EXCURSION_STEP",
        [-COMPOSE_LINGER_EXCURSION_KIND] = "EXCURSION_KIND",
        [M0B_LINGER_TAKE_UNKNOWN] = "UNKNOWN",
    };
    return names[bucket];
}

static M0B_CODE const char* m0bLingerMotionName(uint32_t bucket) {
    static const char* const names[] = {
        [COMPOSE_MOTION_SAMPLED] = "SAMPLED",
        [COMPOSE_MOTION_INVALID_SAMPLE] = "INVALID_SAMPLE",
        [COMPOSE_MOTION_NO_STORAGE] = "NO_STORAGE",
        [COMPOSE_MOTION_NO_STEP] = "NO_STEP",
        [COMPOSE_MOTION_NO_GENERATION] = "NO_GENERATION",
        [COMPOSE_MOTION_NO_TURN] = "NO_TURN",
        [COMPOSE_MOTION_NO_EDGE] = "NO_EDGE",
        [COMPOSE_MOTION_NO_GEOMETRY] = "NO_GEOMETRY",
        [COMPOSE_MOTION_NO_BOTTOM] = "NO_BOTTOM",
        [COMPOSE_MOTION_NO_REPLAY] = "NO_REPLAY",
        [COMPOSE_MOTION_STALE_SAMPLE] = "STALE_SAMPLE",
        [COMPOSE_MOTION_STEP_GAP] = "STEP_GAP",
        [COMPOSE_MOTION_LINGER_NOT_TRACKED] = "LINGER_NOT_TRACKED",
        [COMPOSE_MOTION_LINGER_ENDED] = "LINGER_ENDED",
        [COMPOSE_MOTION_LINGER_NO_OVERLAP] = "LINGER_NO_OVERLAP",
        [COMPOSE_MOTION_LINGER_NO_PRIMARY] = "LINGER_NO_PRIMARY",
        [COMPOSE_MOTION_LINGER_HELD] = "LINGER_HELD",
        [M0B_LINGER_MOTION_UNKNOWN] = "UNKNOWN",
    };
    return names[bucket];
}

static M0B_CODE void m0bLingerMotionNote(M0b* m, uint32_t slot, uint32_t step, uint32_t status) {
    uint32_t bucket = status < M0B_LINGER_MOTION_UNKNOWN ? status : M0B_LINGER_MOTION_UNKNOWN;
    if (m->lingerMotion[bucket]++ == 0 && status != COMPOSE_MOTION_SAMPLED)
        logInfo("m0bl: room %d group %d Step %u: slot %u motion %s (%u)\n", (int) m->battle.room,
                (int) m->battle.group, (unsigned) step, (unsigned) slot, m0bLingerMotionName(bucket), (unsigned) status);
}
#endif

// The lingering copies' counts, at the interval's report.
static M0B_CODE void m0bLingerReport(M0b* m) {
    if (m->lingerObjects == 0 && m->lingerAsked == 0) return;
    logInfo("m0bl: room %d group %d: %u objects linger; %u destroys looked at: %u another destroy, %u of an object that does not linger, %u not visible or no sprite; "
            "takes: %u kept, %u not this interval's, %u still, %u over a full pool; slot depth other than the depth field in %u, no slot in %u; "
            "pool most %u, taken %u, refused %u; %u takes of a tracked-motion object refused%s\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->lingerObjects, (unsigned) m->lingerAsked, (unsigned) m->lingerElse,
            (unsigned) m->lingerOther, (unsigned) m->lingerUnseen, (unsigned) m->lingerBy[0], (unsigned) m->lingerBy[1], (unsigned) m->lingerBy[2],
            (unsigned) m->lingerBy[3], (unsigned) m->lingerMoved, (unsigned) m->lingerNoSlot, (unsigned) m->pool.most, (unsigned) m->pool.taken,
            (unsigned) m->pool.refused, (unsigned) m->lingerTracked, m->lingerTracked != 0 ? " (M0B_LINGER_TRACKED)" : "");
    // The draws (CtrM0b_lingerDrawTo). A copy answered true and not drawn, one drawn late, one no pass reached and one
    // answered true on a frame the existing route takes are faults, and the line names them (M0B_LINGER_*).
    uint32_t refused = m->lingerRefused[0] + m->lingerRefused[1] + m->lingerRefused[2] + m->lingerRefused[3];
    logInfo("m0bl: room %d group %d: lingerDraws %u lingerDrawn %u (game frames %d to %d), %u waiting or over; %u answered and not drawn "
            "(route %u, no frame %u, nine-slice %u, bounds %u)%s; %u drawn late%s; %u copies no Draw pass reached, in %u frames%s; %u asked on "
            "a frame the existing route takes, %u answered%s; %u held passes with a copy (none drawn)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->lingerDraws, (unsigned) m->lingerDrawn, (int) m->lingerFirst,
            (int) m->lingerLast, (unsigned) m->lingerWaits, (unsigned) refused, (unsigned) m->lingerRefused[M0B_LR_ROUTE],
            (unsigned) m->lingerRefused[M0B_LR_FRAME], (unsigned) m->lingerRefused[M0B_LR_NINE], (unsigned) m->lingerRefused[M0B_LR_BOX],
            refused != 0 ? " (M0B_LINGER_REFUSED)" : "", (unsigned) m->lingerLate, m->lingerLate != 0 ? " (M0B_LINGER_LATE)" : "",
            (unsigned) m->lingerUnreached, (unsigned) m->lingerUnreachedFrames, m->lingerUnreached != 0 ? " (M0B_LINGER_UNREACHED)" : "",
            (unsigned) m->lingerOff, (unsigned) m->lingerOffTrue, m->lingerOffTrue != 0 ? " (M0B_LINGER_OFF_ROUTE)" : "", (unsigned) m->lingerHeld);
    m->lingerAsked = m->lingerElse = m->lingerUnseen = m->lingerOther = m->lingerMoved = m->lingerNoSlot = m->lingerTracked = 0;
#ifdef COMPOSE_LINGER_EXCURSION
    for (uint32_t bucket = -COMPOSE_LINGER_NO_EXCURSION; bucket <= M0B_LINGER_TAKE_UNKNOWN; bucket++) {
        if (m->lingerBy[bucket] != 0)
            logInfo("m0bl: room %d group %d: take %s count %u\n", (int) m->battle.room, (int) m->battle.group,
                    m0bLingerTakeName(bucket), (unsigned) m->lingerBy[bucket]);
    }
    for (uint32_t bucket = 0; bucket <= M0B_LINGER_MOTION_UNKNOWN; bucket++) {
        if (m->lingerMotion[bucket] != 0)
            logInfo("m0bl: room %d group %d: motion %s count %u\n", (int) m->battle.room, (int) m->battle.group,
                    m0bLingerMotionName(bucket), (unsigned) m->lingerMotion[bucket]);
    }
    memset(m->lingerMotion, 0, sizeof(m->lingerMotion));
#endif
    memset(m->lingerBy, 0, sizeof(m->lingerBy));
    m->lingerDraws = m->lingerDrawn = m->lingerWaits = m->lingerLate = m->lingerUnreached = m->lingerUnreachedFrames = 0;
    m->lingerOff = m->lingerOffTrue = m->lingerHeld = m->lingerLines = 0;
    memset(m->lingerRefused, 0, sizeof(m->lingerRefused));
    m->lingerFirst = m->lingerLast = -1;
}

// The excursion contract's counts since the last report (m0bExc*), and then zero. A fault sent a tracked draw the
// existing way; each is counted by its COMPOSE_MOTION_* reason, in the header's order from INVALID_SAMPLE.
static M0B_CODE void m0bExcReport(M0b* m) {
    if (!m->excOn) return;
    const uint32_t* f = m->excFault;
    uint32_t faults = 0;
    for (uint32_t k = 1; M0B_EXC_FAULTS > k; k++) faults += f[k];
    logInfo("m0bx: room %d group %d: %u samples, %u reads (%u active, game frames %d to %d), %u Bottom observations, %u turn resets, "
            "%u discards, %u Step gaps, %u newborns sampled at their first draw, %u submissions above their sample, %u recorder notes, "
            "%u answers that refused the excursion operand%s; %u faults (invalid %u, storage %u, step %u, generation %u, turn %u, edge %u, "
            "geometry %u, bottom %u, replay %u, stale %u)%s\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->excSamples, (unsigned) m->excReads, (unsigned) m->excActive,
            (int) m->excFirstActive, (int) m->excLastActive, (unsigned) m->excObserved, (unsigned) m->excTurns, (unsigned) m->excDiscards,
            (unsigned) m->excGaps, (unsigned) m->excBorns, (unsigned) m->excAbove, (unsigned) m->excNotes, (unsigned) m->excInvalid,
            m->excInvalid != 0 ? " (M0B_EXCURSION_INVALID)" : "", (unsigned) faults,
            (unsigned) f[COMPOSE_MOTION_INVALID_SAMPLE], (unsigned) f[COMPOSE_MOTION_NO_STORAGE], (unsigned) f[COMPOSE_MOTION_NO_STEP],
            (unsigned) f[COMPOSE_MOTION_NO_GENERATION], (unsigned) f[COMPOSE_MOTION_NO_TURN], (unsigned) f[COMPOSE_MOTION_NO_EDGE],
            (unsigned) f[COMPOSE_MOTION_NO_GEOMETRY], (unsigned) f[COMPOSE_MOTION_NO_BOTTOM], (unsigned) f[COMPOSE_MOTION_NO_REPLAY],
            (unsigned) f[COMPOSE_MOTION_STALE_SAMPLE], faults != 0 ? " (M0B_MOTION_UNAVAILABLE)" : "");
    const uint32_t* g = m->excMiss;
    uint32_t gaps = 0;
    for (uint32_t k = 1; M0B_SWEEP_REASONS > k; k++) gaps += k != M0B_SWEEP_STORAGE ? g[k] : 0;
    logInfo("m0bx: room %d group %d: the Step sweep over %u owner objects: %u Steps, %u gaps (kind %u, no frame %u, nine-slice %u, "
            "box %u, edge %u, turn %u)%s, %u with no record free%s, %u own draws whose ink top is not the sample's%s\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->excOwners, (unsigned) m->excSweeps, (unsigned) gaps,
            (unsigned) g[M0B_SWEEP_KIND], (unsigned) g[M0B_SWEEP_NO_FRAME], (unsigned) g[M0B_SWEEP_NINE], (unsigned) g[M0B_SWEEP_BOX],
            (unsigned) g[M0B_SWEEP_EDGE], (unsigned) g[M0B_SWEEP_TURN], gaps != 0 ? " (M0B_SWEEP_GAP)" : "",
            (unsigned) g[M0B_SWEEP_STORAGE], g[M0B_SWEEP_STORAGE] != 0 ? " (M0B_EXC_FULL)" : "",
            (unsigned) m->excDiffer, m->excDiffer != 0 ? " (M0B_SWEEP_DIFFERS)" : "");
    memset(m->excMiss, 0, sizeof(m->excMiss));
    m->excSweeps = m->excDiffer = 0;
    memset(m->excFault, 0, sizeof(m->excFault));
    m->excSamples = m->excReads = m->excActive = m->excObserved = m->excTurns = m->excDiscards = m->excGaps = m->excAbove = 0;
    m->excNotes = m->excInvalid = m->excBorns = 0;
    m->excFirstActive = m->excLastActive = -1;
}

static M0B_CODE void m0bCensusReport(const M0b* m);
static M0B_CODE void m0bReport(M0b* m) {
    if (!m->asked || m->frames == 0) return;
    m0bCensusReport(m);
    m0bLingerReport(m);
    m0bExcReport(m);
    m0bSiteReport(m);
    if (m0bMode == M0B_PROBES) {
        m0bpReport(m);
        m->frames = 0;
        return;
    }
    if (m->retainRow != COMPOSE_PACK_NONE) {
        const M0bRetainCount* n = &m->retainN;
        logInfo("m0bk: room %d group %d: row %u kept under the fill of row %u: %u draws kept, %u arms, %u replays (%u on held passes), "
                "%u duplicate, %u missing, %u refused, %u late, %u retired; slot phase %u%s\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->retainRow, (unsigned) m->retainFill, (unsigned) n->kept,
                (unsigned) n->armed, (unsigned) n->replays, (unsigned) n->held, (unsigned) n->duplicate, (unsigned) n->missing,
                (unsigned) n->refused, (unsigned) n->late, (unsigned) n->retired, (unsigned) m0bRuleRetainPhase(&m->retain),
                n->duplicate != 0 || n->missing != 0 || n->refused != 0 ? " (M0B_RETAIN_FAULT)" : "");
    }
    const uint32_t* w = m->why;
    logInfo("m0b: room %d group %d mode %d: %u frames (%u left to the existing route, why %u), %u draws: %u by the answer, %u the existing way; read back %u: %u misses, %u wrong, %u same, %u differ, %u both\n",
            (int) m->battle.room, (int) m->battle.group, (int) m0bMode, (unsigned) m->frames, (unsigned) m->left, (unsigned) m->leftWhy,
            (unsigned) m->draws, (unsigned) m->drawn, (unsigned) (m->draws - w[M0B_WHY_COMPOSED]), (unsigned) m->compared,
            (unsigned) m->miss, (unsigned) m->wrong, (unsigned) m->same, (unsigned) m->differ, (unsigned) m->both);
    logInfo("m0b: the existing way: clear %u pass %u detector %u cover %u both %u guard %u class %u culled %u write %u pieces %u piece %u cut %u place %u keep %u; landed %u (%u past the table)\n",
            (unsigned) w[M0B_WHY_CLEAR], (unsigned) w[M0B_WHY_PASS], (unsigned) w[M0B_WHY_DETECTOR], (unsigned) w[M0B_WHY_COVER],
            (unsigned) w[M0B_WHY_BOTH], (unsigned) w[M0B_WHY_GUARD], (unsigned) w[M0B_WHY_CLASS], (unsigned) w[M0B_WHY_CULLED],
            (unsigned) w[M0B_WHY_WRITE], (unsigned) w[M0B_WHY_PIECES], (unsigned) w[M0B_WHY_PIECE], (unsigned) w[M0B_WHY_CUT],
            (unsigned) w[M0B_WHY_PLACE], (unsigned) w[M0B_WHY_KEEP], (unsigned) m->landed, 0u);
    logInfo("m0b: layers existing/composer: top %u/%u/%u/%u arena %u/%u/%u/%u both %u/%u/%u/%u (none/top/arena/both); answers ok %u pass %u culled %u default %u invalid excursion %u; %u at the view's left\n",
            (unsigned) m->pair[1][0], (unsigned) m->pair[1][1], (unsigned) m->pair[1][2], (unsigned) m->pair[1][3], (unsigned) m->pair[2][0],
            (unsigned) m->pair[2][1], (unsigned) m->pair[2][2], (unsigned) m->pair[2][3], (unsigned) m->pair[3][0], (unsigned) m->pair[3][1],
            (unsigned) m->pair[3][2], (unsigned) m->pair[3][3], (unsigned) m->kind[0], (unsigned) m->kind[1], (unsigned) m->kind[2],
            (unsigned) m->kind[3], (unsigned) m->kind[4], (unsigned) m->edge);
    logInfo("m0b: quads %u (%u with a box that is not the stored part's); answers with a fill: sprite %u rectangle %u other %u; cover lines %u, %u repeats, %u past the most\n",
            (unsigned) m->quads, (unsigned) m->wider, (unsigned) m->fills[0], (unsigned) m->fills[1], (unsigned) m->fills[2],
            (unsigned) m->traced, (unsigned) m->traceSame, (unsigned) m->traceLost);
    logInfo("m0b: a cover's fills: %u by the answer, %u the existing way\n", (unsigned) m->filled, (unsigned) m->unfilled);
    if (m->boxUnknown != 0)
        logInfo("m0b: %u sprite boxes with a side the bounds helper could not prove: the composer was told unknown, the first at (game frame %d; M0B_BOX_UNKNOWN)\n",
                (unsigned) m->boxUnknown, (int) m->boxUnknownFirst);
    if (m->noObjectDraws != 0)
        logInfo("m0b: room %d group %d: %u UNEXPECTED no-object draws under an observer proved without the scene's default: their reads refused%s\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->noObjectDraws, " (M0B_NO_OBJECT)");
    if (m->boxColdCopy != 0)
        logInfo("m0b: %u of those boxes needed a nonresident Smart clean copy, first TPAG %d at game frame %d\n",
                (unsigned) m->boxColdCopy, (int) m->boxColdItem, (int) m->boxColdFirst);
    if ((m->inkBounded | m->inkUnbound) != 0)
        logInfo("m0bq: room %d group %d: ink bounds %u, past the columns %u, none %u; after the draw %u inside, %u outside, %u not known\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->inkBounded, (unsigned) m->inkStill, (unsigned) m->inkUnbound,
                (unsigned) m->inkInside, (unsigned) m->inkOutside, (unsigned) m->inkUnchecked);
    m->inkBounded = m->inkStill = m->inkInside = m->inkOutside = m->inkUnchecked = m->inkUnbound = 0;
    if (m0bMode == M0B_PLACED || m0bMode == 1) {
        const uint32_t* n = m->refusals;
        logInfo("m0bq: room %d group %d mode %d backend %s: %u draws %s by their %u pieces (%u of no piece), %u fills as the route notes them, %u the route's own at the pieces' place; %s (13 reasons): group %u transform %u x %u y %u clip %u ink %u alpha %u fill %u replay %u op %u state %u gradient %u repeat %u; %u intervals ended\n",
                (int) m->battle.room, (int) m->battle.group, (int) m0bMode, m->backend != nullptr ? m->backend->name : "none",
                (unsigned) m->placedDraws, m0bMode == 1 ? "it would draw" : "drawn", (unsigned) m->placedPieces, (unsigned) m->placedEmpty,
                (unsigned) (m0bMode == 1 ? m->filled : m->placedFills), (unsigned) m->placedRoute,
                m0bMode == 1 ? "draws it would refuse" : "refused", (unsigned) n[0], (unsigned) n[1], (unsigned) n[2], (unsigned) n[3],
                (unsigned) n[4], (unsigned) n[5], (unsigned) n[6], (unsigned) n[7], (unsigned) n[8], (unsigned) n[9], (unsigned) n[10], (unsigned) n[11],
                (unsigned) n[12], (unsigned) m->ended);
        if (m->frame.observerCount != 0 || n[13] != 0 || n[14] != 0)
            logInfo("m0bq: group %d captures refused: plan %u copy %u\n", (int) m->battle.group, (unsigned) n[13], (unsigned) n[14]);
        m->placedDraws = m->placedPieces = m->placedEmpty = m->placedRoute = m->placedFills = m->ended = m->refusedLines = 0;
        memset(m->refusals, 0, sizeof(m->refusals));
        memset(m->refusedSeen, 0, sizeof(m->refusedSeen)); if (m->chainCut != 0) logInfo("m0bq: room %d group %d: %u chain copies not drawn, past the %u pieces a draw has (game frame %d; M0B_CHAIN_CUT)\n", (int) m->battle.room, (int) m->battle.group, (unsigned) m->chainCut, (unsigned) COMPOSE_MAX_PIECES, (int) m->chainCutAt); m->chainCut = 0; // (one line: no line moves, CTR_T1_LOG)
        if (m0bQuietOn != 0) {
            logInfo("m0bz: room %d group %d: %u draws the renderer's entry drops not placed (%u pieces), %u placed all the same\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) m0bQuietN.draws, (unsigned) m0bQuietN.pieces,
                    (unsigned) m0bQuietN.kept);
            m0bQuietN = (M0bQuietCount) { 0, 0, 0 };
        }
        m0bFastReport(m);
    }
    if (m0bMode == M0B_BATCH_OFF)
        logInfo("m0b: the route's sprite runs: %u batches not drawn, of %u positions\n", (unsigned) m->gathers, (unsigned) m->gathered);
    if (m0bMode == M0B_LEAN_RUNS)
        logInfo("m0b: sprite runs: %u later sprites drawn in a run on the answer's layer, %u by the route's own test; %u left before the draw, %u the run could not draw; %u batches not drawn, of %u positions\n",
                (unsigned) m->runStayed, (unsigned) m->runRoute, (unsigned) m->runLeft, (unsigned) m->runRefused, (unsigned) m->gathers,
                (unsigned) m->gathered);
    m->runStayed = m->runRoute = m->runLeft = m->runRefused = m->gathers = m->gathered = 0;
    m->quads = m->wider = m->traceSame = 0;
    m->filled = m->unfilled = 0;
    m->boxUnknown = m->boxColdCopy = m->noObjectDraws = 0;
    memset(m->fills, 0, sizeof(m->fills));
    m->edge = 0;
    m->frames = m->left = m->leftWhy = m->draws = m->drawn = m->compared = m->same = m->differ = m->both = m->miss = m->wrong = m->logged = 0;
    char line[224];
    int used = 0;
    for (uint32_t k = 0; M0B_CASES >= k; k++) {
        const uint32_t* c = m->byCase[k];
        if ((c[0] | c[1] | c[2] | c[3]) == 0 || (int) sizeof(line) - 48 < used) continue;
        used += snprintf(line + used, sizeof(line) - (size_t) used, " %u:%u/%u/%u/%u", (unsigned) k, (unsigned) c[0], (unsigned) c[1],
                         (unsigned) c[2], (unsigned) c[3]);
    }
    if (0 < used) logInfo("m0b: by resolver (none/top/bottom/both):%s\n", line);
    memset(m->why, 0, sizeof(m->why));
    memset(m->byCase, 0, sizeof(m->byCase));
    memset(m->pair, 0, sizeof(m->pair));
    memset(m->kind, 0, sizeof(m->kind));
    memset(m->seen, 0, sizeof(m->seen));
}

// Set when the state could not be allocated: a flight fight then says so (M0B_FLIGHT_NO_STATE, m0bPlayStep).
static bool m0bStateLost;
static M0B_CODE M0b* m0bGet(void) {
    if (m0bState == nullptr) {
        M0b* m = (M0b*) calloc(1, sizeof(M0b));
        m0bStateLost = m == nullptr;
        if (m == nullptr) return nullptr;
        m->block = malloc(COMPOSE_ADMIT_BYTES);
        if (m->block == nullptr) {
            free(m);
            m0bStateLost = true;
            return nullptr;
        }
        m0bState = m;
    }
    return m0bState;
}

// The pairs of an object and its creator in a pack Compose_openPack took (compose_pack.h: the ComposePackCreate rows
// after the directory): the objects they scope, and whether the runner is to ask at each create.
static M0B_CODE void m0bSites(M0b* m) {
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    const ComposePackCreate* row = (const ComposePackCreate*) (const void*) (ComposePack_directory(h) + h->sceneCount);
    memset(m->scoped, 0, sizeof(m->scoped));
    for (uint32_t i = 0; h->createCount > i; i++) {
        if (COMPOSE_MAX_OBJECTS > row[i].object) m->scoped[row[i].object / 32u] |= 1u << (row[i].object % 32u);
    }
    m->packObjects = h->objectCount + h->siteCount;
    m->creates = h->createCount != 0;
    m0bHooks(m);
    CtrM0b_createScoped = m->scoped;
    CtrM0b_createObjects = m->creates ? (uint32_t) COMPOSE_MAX_OBJECTS : 0u;
    memset(m->sited, 0, sizeof(m->sited));
    m->drawRows = 0;
    ComposeDrawSite draw;
    while (Compose_drawSiteRow(m->decl, m->drawRows, &draw)) {
        if (COMPOSE_MAX_OBJECTS > draw.object) m->sited[draw.object / 32u] |= 1u << (draw.object % 32u);
        m->drawRows++;
    }
    if (m->drawRows != 0) logInfo("m0bd: the pack names %u calls of an event's code that draw\n", (unsigned) m->drawRows);
    logInfo("m0bs: the pack scopes %u pairs of an object and its creator, with %u site objects from index %u\n", (unsigned) h->createCount,
            (unsigned) h->siteCount, (unsigned) h->objectCount);
}

// The pack the builder made for this game data (romfs:/layout/undertale.cpk). None, or one the composer drops: off.
// In a lab or -pt build a pack on the card (M0B_CARD_PACK) is opened in its place: a test's pack, for a run that must
// not wait for a build. The release form (CTRPORT_M0B_T1) never looks there, so a lab pack left on a player's card
// cannot choose a release's rows. Either pack goes through the same Compose_openPack and the
// same checks, and the line below says which ran. A card that keeps such a file changes every later lab run.
#define M0B_CARD_PACK "sdmc:/3ds/undertale-3ds/m0b-test.cpk"
const char* Thinart_verifiedDataDigest(void);
static M0B_CODE void m0bOpen(M0b* m) {
    m->packTried = true;
#ifdef CTRPORT_M0B_T1 // the release form: the build's pack alone
    bool card = false;
    FILE* f = nullptr;
#else
    bool card = true;
    FILE* f = fopen(M0B_CARD_PACK, "rb");
#endif
    if (f == nullptr) {
        card = false;
        f = fopen("romfs:/layout/undertale.cpk", "rb");
    }
    if (f == nullptr) {
        logInfo("m0b: no pack\n");
        return;
    }
    long size = 0;
    if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
    if (size > 0 && (1L << 20) >= size && fseek(f, 0, SEEK_SET) == 0) m->pack = (uint8_t*) malloc((size_t) size);
    if (m->pack != nullptr && fread(m->pack, 1, (size_t) size, f) == (size_t) size) {
        ComposeReason why = Compose_openPack(m->pack, (uint32_t) size, m->declStore, sizeof(m->declStore), &m->decl);
        logInfo("m0b: pack of %ld bytes, reason %d (the composer's layout revision %u), FNV-1a %08lx, %s\n", size, (int) why,
                (unsigned) COMPOSE_LAYOUT_REV, (unsigned long) m0bRuleFnv(m->pack, (uint32_t) size),
                card ? "FROM THE CARD (" M0B_CARD_PACK "), a test's pack" : "from the build");
        if (why != COMPOSE_OK) {
            m->decl = nullptr;
        } else if (!m0bRuleExtents(m->decl, &m->extents, &m->extentCount)) {
            logInfo("m0b: no room for the pack's drawn extents, so no pack\n");
            m->decl = nullptr;
        } else {
            if (m->extentCount != 0) logInfo("m0be: the pack gives %u objects a drawn extent\n", (unsigned) m->extentCount);
            m->coverItemCount = Compose_opaqueReadItems(m->decl, Thinart_verifiedDataDigest(), &m->coverItems);
            m0bSites(m);
        }
    }
    fclose(f);
}

enum { M0B_NAPSTA_GROUP = 20, M0B_NAPSTA_OBJECT = 211, M0B_NAPSTA_SHORT = 202, M0B_NAPSTA_FULL = 203 };

// G20 Split exposes the part of the body covered by the box in Original. Pair the two retail sprite frames
// once, using the same origin and trim placement. The renderer uses the item's already-selected frame.
static M0B_CODE void m0bNapstaSprites(M0b* m, const DataWin* dw) {
    if (dw->objt.count <= M0B_NAPSTA_OBJECT || dw->sprt.count <= M0B_NAPSTA_FULL) return;
    const GameObject* obj = &dw->objt.objects[M0B_NAPSTA_OBJECT];
    const Sprite* body = &dw->sprt.sprites[M0B_NAPSTA_SHORT];
    const Sprite* full = &dw->sprt.sprites[M0B_NAPSTA_FULL];
    if (obj->name == nullptr || strcmp(obj->name, "obj_napstablook") != 0 || obj->spriteId != M0B_NAPSTA_SHORT ||
        body->name == nullptr || strcmp(body->name, "spr_napstabattle") != 0 ||
        full->name == nullptr || strcmp(full->name, "spr_napstabattle_leg") != 0 ||
        body->textureCount != 2 || full->textureCount != 2 || body->tpagIndices == nullptr || full->tpagIndices == nullptr ||
        body->originX != full->originX || body->originY != full->originY || body->nineSliceEnabled || full->nineSliceEnabled ||
        body->tpagIndices[0] == body->tpagIndices[1]) return;
    for (uint32_t f = 0; f < 2; f++) {
        int32_t a = body->tpagIndices[f], b = full->tpagIndices[f];
        if ((uint32_t) a >= m->spriteItems || (uint32_t) b >= m->spriteItems ||
            m->sprites[a] != M0B_NAPSTA_SHORT || m->sprites[b] != M0B_NAPSTA_FULL) return;
        const TexturePageItem* src = &dw->tpag.items[a];
        const TexturePageItem* dst = &dw->tpag.items[b];
        if (src->targetX != dst->targetX || src->targetY != dst->targetY || src->targetWidth != dst->targetWidth ||
            src->targetHeight + 7u != dst->targetHeight) return;
        m->napstaShort[f] = a;
        m->napstaFull[f] = b;
    }
    m->napstaBody = true;
}

M0B_RULE int32_t m0bNapstaItem(const M0b* m, int32_t object, int32_t item) {
    if (object != M0B_NAPSTA_OBJECT || !m->napstaBody || !m->admitted || !m->composed ||
        m->battle.group != M0B_NAPSTA_GROUP || m->battle.layout != CTR_BATTLE_LAYOUT_A) return item;
    if (item == m->napstaShort[0]) return m->napstaFull[0];
    if (item == m->napstaShort[1]) return m->napstaFull[1];
    return item;
}

M0B_RULE int32_t m0bNapstaDrawItem(const M0b* m, const Renderer* renderer, int32_t item) {
    if (m->battle.group != M0B_NAPSTA_GROUP || (item != m->napstaShort[0] && item != m->napstaShort[1])) return item;
    const Instance* inst = renderer->runner->vmContext->currentInstance;
    return inst != nullptr ? m0bNapstaItem(m, inst->objectIndex, item) : item;
}

// A snapshot of the live sprite and texture-item tables. An item of two sprites names neither; an item no sprite
// has (a background's, a font's) or one appended after the snapshot names none. First use commits the snapshot.
static void m0bSprites(M0b* m, const Runner* runner);
static M0B_CODE bool m0bBuildSprites(M0b* m, const DataWin* dw) {
    uint32_t n = dw->tpag.count;
    if (n == 0 || dw->sprt.count >= M0B_TWO_SPRITES)
        return false;
    uint16_t* map = (uint16_t*) malloc(n * sizeof(uint16_t));
    uint8_t* nine = (uint8_t*) calloc((n + 7u) / 8u, 1);
    if (map == nullptr || nine == nullptr) {
        free(map);
        free(nine);
        return false;
    }
    memset(map, 0xFF, n * sizeof(uint16_t));
    for (uint32_t s = 0; dw->sprt.count > s; s++) {
        const Sprite* sp = &dw->sprt.sprites[s];
        if (sp->tpagIndices == nullptr) continue;
        for (uint32_t f = 0; sp->textureCount > f; f++) {
            int32_t t = sp->tpagIndices[f];
            if (0 > t || (uint32_t) t >= n) continue;
            map[t] = map[t] == M0B_NO_SPRITE || map[t] == s ? (uint16_t) s : (uint16_t) M0B_TWO_SPRITES;
            if (sp->nineSliceEnabled) nine[t >> 3] |= (uint8_t) (1u << (t & 7));
        }
    }
    m->sprites = map;
    m->nine = nine;
    m->spriteItems = n;
    return true;
}

static M0B_CODE int32_t m0bSpriteOf(const M0b* m, int32_t tpag) {
    if (0 > tpag || m->sprites == nullptr || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES) return -1;
    return m->sprites[tpag];
}

// Whether the sprite entry's call is a quad to the composer, and the frame's box (m0bRuleQuad; the record format's
// section 6.1). The entry draws its item whole, as one quad in one colour about the origin it is given, whichever
// game call came to it. The item must be one the map covers (the data's own table, as it was when the map was made),
// and no sprite with nine-slice on may list it: such a sprite reaches the entry as one piece of nine or as the whole
// frame, and the call does not say which.
static M0B_CODE uint32_t m0bQuad(const M0b* m, const Renderer* renderer, const M0bSprite* spr, float x, float y, bool plain, const float* view,
                                 float* box) {
    const DataWin* dw = renderer->dataWin;
    if (spr->whole != 1 || 0 > spr->tpag || dw == nullptr || m->nine == nullptr || (uint32_t) spr->tpag >= m->spriteItems ||
        (uint32_t) spr->tpag >= dw->tpag.count)
        return 0;
    if ((m->nine[spr->tpag >> 3] >> (spr->tpag & 7) & 1u) != 0) return 0;
    const TexturePageItem* t = &dw->tpag.items[spr->tpag];
    return m0bRuleQuad(x, y, spr->originX, spr->originY, spr->xscale, spr->yscale, spr->angle, renderer->texFilter, plain, t->boundingWidth,
                       t->boundingHeight, view, box);
}

// The view the composer is given (vx, vy, vw, vh): the one the Draw to come opens (m0bRuleFrameView). View 0's
// camera as the runner hands it to the renderer's beginView, in whole room units (the position's fraction dropped as
// the runner's own conversion drops it), with the camera's own width and its own height; or the whole room, when its
// views are off or none is enabled (Runner_drawViews, the path with no view rendered: the camera is set to the room
// there, after this read). False, and an empty view: there is no such camera or the view is empty, and Compose_frame
// refuses the frame (COMPOSE_FRAME_VIEW). The existing route keeps its own view for its own tests (M0bPlace: the
// same camera, the bottom made from the width).
// A sprite's box for the composer (diag/ctr_m0b_box.h): it matches the renderer's corners
// bit for bit and the pixel grid's move (CtrRenderer_m0bGrid, the units and offset of the map active now). The kind the composer is
// told: COMPOSE_BOUNDS_ACTUAL, or COMPOSE_BOUNDS_UNKNOWN when a side is not proved (counted, M0B_BOX_UNKNOWN). An
// item that is not in the table: the point, as the route's bsSpritePlace has it (the renderer draws nothing for it).
void CtrRenderer_m0bGrid(Renderer* renderer, float* unitsX, float* unitsY, float* offX, float* offY);
bool CtrRenderer_m0bDrawPC(Renderer* renderer, int32_t item, const float* part, float ox, float oy, float xs, float ys, float angle, float alpha,
                           float* px, float* py, float* pc, bool* coldCopy);
// Internal reasons go only to the count for an accepted draw. The composer sees UNKNOWN.
enum { M0B_BOX_UNPROVED = 0x100, M0B_BOX_COLD_COPY };
static inline uint32_t m0bBoxKindOf(uint32_t raw) {
    return raw >= M0B_BOX_UNPROVED ? COMPOSE_BOUNDS_UNKNOWN : raw;
}
static M0B_CODE void m0bBoxNote(const Renderer* renderer, uint32_t raw, int32_t item) {
    M0b* m = m0bState;
    if (m == nullptr) return;
    int32_t frame = renderer->runner != nullptr ? (int32_t)renderer->runner->frameCount : -1;
    if (m->boxUnknown++ == 0) m->boxUnknownFirst = frame;
    if (raw == M0B_BOX_COLD_COPY && m->boxColdCopy++ == 0) {
        m->boxColdFirst = frame;
        m->boxColdItem = item;
    }
}
static inline uint32_t m0bBoxUsed(const Renderer* renderer, uint32_t raw, int32_t item) {
    if (__builtin_expect(raw >= M0B_BOX_UNPROVED, 0)) m0bBoxNote(renderer, raw, item);
    return m0bBoxKindOf(raw);
}
// A bound of the draw's pixels while DrawPC has none for a decision the draw makes itself, or (check) whether the
// draw's own box now lies inside a bound (ctr_renderer.c): backend 2's refusal path asks it (m0bInkBound,
// m0bInkChecked). `ask`: ox, oy, xs, ys, angle, alpha, px[4], py[4], as DrawPC was asked them.
uint32_t CtrRenderer_m0bDrawBound(Renderer* renderer, int32_t item, const float* part, float* ask, float* pc, bool check);
// The last sprite box m0bDrawRoom could not prove: its call, as DrawPC was asked it, for m0bInkBound. `of` numbers it;
// m0bPendLast is the last box's number if it was not proved, else 0, and m0bBefore takes it for its own draw
// (m0bPendTaken), so a box is only ever used for the draw it was made for.
typedef struct {
    uint32_t of;
    int32_t item;
    bool part;
    float at[4], ask[14]; // (CtrRenderer_m0bDrawBound's `ask`)
} M0bPend;
static M0bPend m0bPend;
static uint32_t m0bPendNext, m0bPendLast, m0bPendTaken;
static M0B_CODE uint32_t m0bDrawRoom(M0b* m, float* r, Renderer* renderer, int32_t item, const float* part,
                                     float ox, float oy, float xs, float ys, float angle, float alpha, float* px, float* py) {
    float pc[4];
    bool coldCopy;
    if (CtrRenderer_m0bDrawPC(renderer, item, part, ox, oy, xs, ys, angle, alpha, px, py, pc, &coldCopy)) {
        r[0] = m->frame.viewX + pc[0] * m->frame.cx;
        r[1] = m->frame.viewY + pc[1] * m->frame.cy;
        r[2] = m->frame.viewX + pc[2] * m->frame.cx;
        r[3] = m->frame.viewY + pc[3] * m->frame.cy;
        return COMPOSE_BOUNDS_ACTUAL;
    }
    M0bPend* p = &m0bPend;
    float* a = p->ask;
    p->item = item;
    p->part = part != nullptr;
    if (part != nullptr) memcpy(p->at, part, sizeof(p->at));
    a[0] = ox, a[1] = oy, a[2] = xs, a[3] = ys, a[4] = angle, a[5] = alpha;
    memcpy(a + 6, px, 4 * sizeof(*px));
    memcpy(a + 10, py, 4 * sizeof(*py));
    p->of = m0bPendLast = ++m0bPendNext;
    memset(r, 0, 4 * sizeof(*r));
    return coldCopy ? M0B_BOX_COLD_COPY : M0B_BOX_UNPROVED;
}
static M0B_CODE uint32_t m0bSpriteGridBox(float* r, Renderer* renderer, const TexturePageItem* t, float x, float y, float originX,
                                          float originY, float xscale, float yscale, float angleDeg, const float* grid) {
    float ux, uy, gx, gy;
    if (grid == nullptr) CtrRenderer_m0bGrid(renderer, &ux, &uy, &gx, &gy);
    else {
        ux = grid[0];
        uy = grid[1];
        gx = grid[2];
        gy = grid[3];
    }
    if (m0bBoxSprite(r, (float) t->targetX, (float) t->targetY, (float) t->targetWidth, (float) t->targetHeight, x, y, originX, originY,
                     xscale, yscale, angleDeg, ux, uy, gx, gy) == 0) {
        return COMPOSE_BOUNDS_ACTUAL;
    }
    return M0B_BOX_UNPROVED;
}
static M0B_CODE uint32_t m0bSpriteBox(float* r, Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY,
                                      float xscale, float yscale, float angleDeg, float alpha) {
    const DataWin* dw = renderer->dataWin;
    m0bPendLast = 0; // (m0bDrawRoom's refusal numbers its box)
    if (dw == nullptr || 0 > tpagIndex || dw->tpag.count <= (uint32_t) tpagIndex) {
        r[0] = r[2] = x;
        r[1] = r[3] = y;
        return COMPOSE_BOUNDS_ACTUAL;
    }
    const TexturePageItem* t = &dw->tpag.items[tpagIndex];
    M0b* m = m0bState;
    if (m != nullptr && m->composed && m0bMode == M0B_PLACED) {
        float px[4], py[4];
        m0bBoxCorners(t->targetX, t->targetY, t->targetWidth, t->targetHeight, x, y, originX, originY, xscale, yscale, angleDeg, px, py);
        return m0bDrawRoom(m, r, renderer, tpagIndex, nullptr, originX, originY, xscale, yscale, angleDeg, alpha, px, py);
    }
    return m0bSpriteGridBox(r, renderer, t, x, y, originX, originY, xscale, yscale, angleDeg, nullptr);
}
// A part's box (drawSpritePart, drawSpritePartColor): an upright part's corners as ctrDrawSpritePartColor makes them,
// widened by the grid's move (m0bBoxQuad); a turned one is told unknown as before (M0B_TURNED: it turns about its
// pivot, which this box leaves out), its box the upright corners'.
static M0B_CODE uint32_t m0bPartBox(float* r, Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH,
                                    float x, float y, float xscale, float yscale, float angleDeg, float alpha) {
    float px[4] = { x, x + srcW * xscale, x + srcW * xscale, x };
    float py[4] = { y, y, y + srcH * yscale, y + srcH * yscale };
    M0b* m = m0bState;
    m0bPendLast = 0;
    if (angleDeg == 0.0f && m != nullptr && m->composed && m0bMode == M0B_PLACED) {
        float part[4] = { srcOffX, srcOffY, srcW, srcH };
        return m0bDrawRoom(m, r, renderer, tpagIndex, part, 0.0f, 0.0f, xscale, yscale, angleDeg, alpha, px, py);
    }
    float ux = 0.0f, uy = 0.0f, gx = 0.0f, gy = 0.0f;
    if (angleDeg == 0.0f) CtrRenderer_m0bGrid(renderer, &ux, &uy, &gx, &gy);
    if (m0bBoxQuad(r, px, py, x, y, ux, uy, gx, gy) == 0 && angleDeg == 0.0f) return COMPOSE_BOUNDS_ACTUAL;
    return angleDeg == 0.0f ? M0B_BOX_UNPROVED : COMPOSE_BOUNDS_UNKNOWN;
}

static M0B_CODE bool m0bView(Runner* runner, float* v) {
    const GMLCamera* c = Runner_getCameraForView(runner, 0);
    const Room* room = runner->currentRoom;
    uint32_t enabled = 0;
    repeat(MAX_VIEWS, vi) enabled += runner->views[vi].enabled ? 1u : 0u;
    return m0bRuleFrameView(c != nullptr, runner->viewsEnabled && room != nullptr, enabled, c != nullptr ? (float) c->viewX : 0.0f,
                            c != nullptr ? (float) c->viewY : 0.0f, c != nullptr ? (float) c->viewWidth : 0.0f,
                            c != nullptr ? (float) c->viewHeight : 0.0f, room != nullptr ? (float) room->width : 0.0f,
                            room != nullptr ? (float) room->height : 0.0f, v);
}

static M0B_CODE uint32_t m0bBits(float v) {
    uint32_t u;
    memcpy(&u, &v, sizeof(u));
    return u;
}

// compose_m0b_trace: one line for each new kind of sprite or filled rectangle draw that took a fill, or whose bounds
// hold the view to within a room unit (the cover test's candidates), with the call as the entry got it (floats as
// their bits). A draw that differs from one seen only in its colour, its alpha and its frame number is a repeat.
// res: the composer's answer, or none (a frame the composer did not see; `left` says why the frame was not its).
static M0B_CODE void m0bTraceDraw(M0b* m, const Renderer* renderer, const Bs* bs, uint32_t call, const ComposeSite* site, const ComposeOperands* op,
                                  const M0bSprite* spr, const float* r, const float* view, bool plain, const ComposeResolved* res, uint32_t left) {
    bool fill = res != nullptr && (res->writes & COMPOSE_WRITE_FILL) != 0;
    if (!fill && !m0bRuleHolds(op->bounds, view, 1.0f)) return;
    uint32_t words[20] = { call, site->object, (uint32_t) site->asset, (uint32_t) spr->tpag, spr->whole, op->quad, op->boundsKind,
                           (uint32_t) fill | left << 1 | (uint32_t) plain << 16 | (uint32_t) renderer->texFilter << 17,
                           m0bBits(op->x), m0bBits(op->y), m0bBits(spr->originX), m0bBits(spr->originY), m0bBits(spr->xscale),
                           m0bBits(spr->yscale), m0bBits(spr->angle), m0bBits(op->bounds[0]), m0bBits(op->bounds[1]),
                           m0bBits(op->bounds[2]), m0bBits(op->bounds[3]), (uint32_t) bs->group };
    uint32_t hash = 2166136261u;
    for (uint32_t k = 0; 20 > k; k++) hash = (hash ^ words[k]) * 16777619u;
    hash |= 1u;
    uint32_t* seen = &m->traceSeen[(hash >> 8) % M0B_TRACE_SEEN];
    if (*seen == hash) {
        m->traceSame++;
        return;
    }
    if (m->traced >= M0B_TRACE_MOST) {
        m->traceLost++;
        return;
    }
    *seen = hash;
    m->traced++;
    logInfo("m0b: cover room %d group %d gf %d left %u call %u obj %d spr %d tpag %d whole %d quad %d kind %d linear %d plain %d fill %d res %d st %d lift %d ev %d view %08X,%08X,%08X,%08X xy %08X,%08X o %08X,%08X s %08X,%08X a %08X box %08X,%08X,%08X,%08X rt %08X,%08X,%08X,%08X iy %08X col %08X al %08X\n",
            (int) bs->room, (int) bs->group, (int) renderer->runner->frameCount, (unsigned) left, (unsigned) call,
            site->object == COMPOSE_NO_OBJECT ? -1 : (int) site->object, (int) site->asset, (int) spr->tpag, (int) spr->whole, (int) op->quad,
            (int) op->boundsKind, (int) renderer->texFilter, (int) plain, res == nullptr ? -1 : (int) fill, res == nullptr ? -1 : (int) res->resolver,
            res == nullptr ? -1 : (int) res->status, (int) -bs->place.bottomDy, (int) site->event, (unsigned) m0bBits(view[0]), (unsigned) m0bBits(view[1]), (unsigned) m0bBits(view[2]),
            (unsigned) m0bBits(view[3]), (unsigned) m0bBits(op->x), (unsigned) m0bBits(op->y), (unsigned) m0bBits(spr->originX),
            (unsigned) m0bBits(spr->originY), (unsigned) m0bBits(spr->xscale), (unsigned) m0bBits(spr->yscale), (unsigned) m0bBits(spr->angle),
            (unsigned) m0bBits(op->bounds[0]), (unsigned) m0bBits(op->bounds[1]), (unsigned) m0bBits(op->bounds[2]),
            (unsigned) m0bBits(op->bounds[3]), (unsigned) m0bBits(r[0]), (unsigned) m0bBits(r[1]), (unsigned) m0bBits(r[2]),
            (unsigned) m0bBits(r[3]), (unsigned) m0bBits(op->instY), (unsigned) spr->color, (unsigned) m0bBits(spr->alpha));
}

// The NAMED probes this adapter provides: every one of the port's (engine/src/compose/compose_named.h lists them).
// The lift is the existing route's own place for the frame; each of the others is the port's probe module's
// (engine/src/compose/compose_port_probes.c), which has a provider for every name of the list or does not build.
#ifdef CTRPORT_ASG_ROLL
#include "play/asg_roll.h"
#endif
static M0B_CODE bool m0bNamed(const char* name) {
#ifdef CTRPORT_ASG_ROLL
    const char* const* probe = ComposePort_namedAdmissionCaption;
    for (; *probe != nullptr; ++probe)
        if (strcmp(name, *probe) == 0) return true;
#else
#define COMPOSE_NAMED(probe, sample) \
    if (strcmp(name, #probe) == 0) return true;
#define COMPOSE_NAMED_STOCK_ONLY
#include "compose/compose_named.h"
#undef COMPOSE_NAMED_STOCK_ONLY
#ifdef CTRPORT_CAP_NAMED // a non-play UNDERTALE m0b recipe (CMakeLists.txt, capanchor): the caption's two as well
#define COMPOSE_NAMED_CAPTION_ONLY
#include "compose/compose_named.h"
#undef COMPOSE_NAMED_CAPTION_ONLY
#endif
#undef COMPOSE_NAMED
#endif
    return false;
}

// The NAMED probe the port's copy gives on a held pass (m0bRuleProvided): the list's PRESENTATION one, which says the
// damage number has gone (ctr_m0b_hold.inc, m0bhCopyTake copies the number's writer). The copy is the damage number's
// alone, so a second PRESENTATION probe in the list stops the build until it has a copy of its own.
#define COMPOSE_NAMED(probe, sample) +((sample) & COMPOSE_SAMPLE_PRESENTATION ? 1 : 0)
_Static_assert(0
#include "compose/compose_named.h"
                   == 1,
               "the port copies one PRESENTATION probe, the damage number's");
#undef COMPOSE_NAMED
static M0B_CODE bool m0bNamedCopied(const char* name) {
#define COMPOSE_NAMED(probe, sample) \
    if (((sample) & COMPOSE_SAMPLE_PRESENTATION) != 0 && strcmp(name, #probe) == 0) return true;
#include "compose/compose_named.h"
#undef COMPOSE_NAMED
    return false;
}

// The applied stylus value (layout revision 16): ComposeSettings.touch and ComposePortSettings.touchOn are both this
// admission's copy of it (m->touch), so the composer and the probe module never see two values. bsTouchOn is
// the battle split's own reading of the settings layer (under a bench, battle_probe bit 8).
static M0B_CODE int32_t m0bTouch(void) {
    return bsTouchOn() ? 1 : 0;
}

// Whether the adapter can honour COMPOSE_BASELINE_EACH_FRAME for a stylus `while` interval (m0bRuleEachFrame's
// `clears`): not at this stage, so it never attests it and such an interval is refused BASELINE, the battle whole on
// the existing route. The attestation says every frame of the interval clears through
// Compose_resolve and Compose_commit before any other draw, and goes on whatever the frame's answer. Two things make
// that untrue here:
//   - a whole frame (ORIGINAL, the game on the bottom panel: m0bRuleWholeFrame) ends the admission in m0bViews
//     before the frame's clear entry is in, so its clear bypasses the composer and every frame after is the fallback
//     while the composer goes on (it answers COMPOSED again once the `while` is false);
//   - Runner_drawPre (DRAW_PRE on the application surface, main.c) runs before the views hook, so a Pre Draw that
//     paints comes before the clear the composer is told is first (only Runner_drawViews' own first call is the clear).
// A stage that draws a whole frame on the bottom panel under the composer, and orders or refuses Pre Draw, can say
// true here for the modes that put their entries in.
static M0B_CODE bool m0bClearsEachFrame(const Runner* runner) {
    (void) runner;
    return false;
}

// A new battle (m0bRuleSameBattle): the interval, or none (the existing route keeps the encounter).
static void m0bpAdmit(M0b* m, const Bs* bs, const Runner* runner);
static M0B_CODE uint32_t m0bLiveCount(const Runner* runner, uint32_t object);
static void m0bKnow(M0b* m, const DataWin* dw);
static void m0bLook(M0b* m, const DataWin* dw, uint32_t slot, const ComposeProbeSpec* spec);
static M0B_CODE uint8_t m0bExcCan(Bs* bs, Runner* runner);
static M0B_CODE void m0bExcAdmit(M0b* m, Bs* bs, Runner* runner);
static M0B_CODE bool m0bExcRefused(M0b* m, Bs* bs, Runner* runner);
static M0B_CODE void m0bExcDrop(M0b* m, const Instance* inst);
static M0B_CODE void m0bExcEnd(M0b* m, const Instance* inst);
#ifdef COMPOSE_LINGER_EXCURSION
static M0B_CODE bool m0bExcOf(const M0b* m, const Instance* inst, ComposeExcursion* rec, uint32_t* lifetime);
#endif
// The recorder's note of a live admission (engine/src/cli/m0rec.h, record format 2.14 SOURCEPLAN): the
// key and source plan the admission's last Compose_admitInterval was given, once, before the interval's draws. Weak, as
// the excursion note: a build without that recorder has none, and the adapter calls nothing. Without the note the
// recorder logs M0REC_SOURCEPLAN_SOURCE_ABSENT and replay keeps reason 15. Only m0bAdmit's admission is a live one: the
// stylus `while` path's first two are trials, and CtrM0Rec_motionReady's are startup queries.
void CtrM0b_sourcePlanNote(const ComposeIntervalKey* key, const ComposeSourcePlan* plan) __attribute__((weak));
void CtrM0b_capturePlanNote(uint32_t observer, const ComposeRect* pc, const ComposeReadPlan* plan) __attribute__((weak));
int32_t CtrDrawpath_capture(Renderer* renderer, const ComposeReadPlan* plan, int32_t x, int32_t y, int32_t w, int32_t h,
                           bool removeback, bool smooth, int32_t xorig, int32_t yorig) __attribute__((weak));
// The kept Bottom panel for a Step-time read (ctr_renderer.c; m0bStepKeep below).
bool CtrDrawpath_keepBottom(Renderer* renderer, bool keep) __attribute__((weak));
bool CtrDrawpath_keptShown(Renderer* renderer) __attribute__((weak));
int32_t CtrDrawpath_captureKept(Renderer* renderer, const ComposeReadPlan* plan, int32_t x, int32_t y, int32_t w, int32_t h,
                                bool removeback, bool smooth, int32_t xorig, int32_t yorig) __attribute__((weak));
bool CtrDrawpath_coverRect(Renderer* renderer, uint32_t panel, float dx, float dy, int32_t item,
                           ComposeCoverRect* placed) __attribute__((weak));
// Where the application image's clear is attested (COMPOSE_BASELINE_CLEARED) to the composer: only where a recording
// saw Draw Pre, then Runner_drawViews' clear as its first operation, before every capture, on backend 2. G52/G78:
// Old's Pyrope traces. G56 (Muffet): in the pet scene's drawcheck recording (frames 540-1214, checked with
// verify-clear-order.py) the full clear is the first write to the arena and the app half-view
// on all 675 frames. Omega Flowey's room 294 was recorded
// with the stylus on and off, covering clear order for the whole fight through the death capture.
// G91 (the Undying transformation): verify its clear order over
// its battle-room frames, on the placed Split A backend that commits the application's clear
// before capture. G47 (Undyne): its Draw capture uses those same Split targets and
// observes that commit too (m0bCapture). Both asks share it (m0bAsk: m0bAdmit's and the arming trial's). Asked of
// the battle's identity, the frame's group and room, never of which state carries it: every frame
// runs on the draw path's stand-in (m0bPlain: m0bDpViews and the Step's m0bStepBs give it the battle room's group, or
// BS_ROOM_SCENE), and a `bs != m0bPlain` test would refuse CLEARED to every one of them. The probes
// arm's plain frames stay out through M0B_PLACED.
static M0B_CODE bool m0bClearAttested(const Bs* bs) {
    return (bs->group == 47 || bs->group == 52 || bs->group == 56 || bs->group == 78 ||
            (bs->group == 91 && bs->room == bsState.battleRoom) ||
            (bs->group == BS_ROOM_SCENE && bs->room == 294)) &&
           bs->layout == CTR_BATTLE_LAYOUT_A && m0bMode == M0B_PLACED &&
           m0bBackendAsked == 2 && &CtrDrawpath_capture != nullptr;
}
#ifdef CTRPORT_PLAY_ADMISSION
static M0B_CODE uint32_t m0bPlayPlan(M0b* m, Bs* bs, const ComposeIntervalKey* key);
#define M0B_PLAY_PLAN(m, bs, key) m0bPlayPlan(m, bs, key)
void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));
#else
#define M0B_PLAY_PLAN(m, bs, key) 0u // the build has no play table: every plan's play is 0
#endif
// The display m0bAdmit asks with: both panels the 3DS's, the game's 320 columns centred on top, the hinge's rows.
static M0B_CODE ComposeCapabilities m0bAskCaps(void) {
    ComposeCapabilities caps = { { 400, 320 }, { 240, 240 }, { { 40, 0, 360, 240 }, { 0, 0, 320, 240 } },
                                 (uint16_t) CtrBattlesplit_hingeRows(), 1, 0 };
    return caps;
}

// The settings m0bAdmit asks with: Split A, the game on top, the applied stylus value (m0bTouch).
static M0B_CODE void m0bAskSettings(ComposeSettings* settings, int32_t touch) {
    memset(settings, 0, sizeof(*settings));
    settings->layout = COMPOSE_LAYOUT_SPLIT_A;
    settings->gamePanel = COMPOSE_PANEL_TOP;
    settings->touch = (uint8_t) touch;
}

// The stylus `while` retry's inputs, for m0bAdmit's line: whether it ran, the stylus Off answer, the clears and the
// attestation.
typedef struct {
    bool retried, clears, attest;
    ComposeAdmission off;
} M0bAsk;

// The composer's answer for an interval's key with the plan m0bAdmit makes: the play, the baseline, the motion
// contract and the stylus's EACH_FRAME retry. Shared by m0bAdmit and the entry's arming trial (m0bBattleSplits),
// so both ask with the same plans. `settings` comes in made (m0bAskSettings) and is
// left as given; `memory` is where the interval is made; *plan is the plan the last ask was given.
static M0B_CODE void m0bAsk(M0b* m, Bs* bs, Runner* runner, const ComposeIntervalKey* key, const ComposeCapabilities* caps,
                            ComposeSettings* settings, int32_t touch, ComposeMemory* memory, ComposeSourcePlan* plan,
                            ComposeAdmission* out, M0bAsk* asked) {
    memset(asked, 0, sizeof(*asked));
    // drawSites: every draw the adapter resolves passes its site's object (m0bDrawnAs, in the three places a draw's
    // site is made), and the engine's own draws pass their object.
    // play: the scene's play change when the engine's table has it for this fight (m0bPlayPlan), 0 for PC's; a scene made
    // for another play, or for one the engine cannot run, is refused (REFUSE_PLAY). Its Steps run it only once composed.
    // motion: the excursion contract, kept by m0bExc* (m0bExcCan: not in the short path's timing arms, and only with
    // global.mnfight readable); without it a scene with a tracked site is refused (REFUSE_MOTION).
    uint32_t play = M0B_PLAY_PLAN(m, bs, key);
    // Runner_drawViews always clears the app image before the room views. The guarded route clears
    // its extra layer when it claims it. The pack rejects observations of the previous image.
    // The recorded scenes are m0bClearAttested's: the battle's identity, so the trial's stand-in answers as m0bAdmit's.
    bool captureBaseline = m0bClearAttested(bs);
    uint8_t baseline = Compose_sceneGuarded(m->decl, key) ? COMPOSE_BASELINE_EACH_FRAME
                       : captureBaseline                  ? COMPOSE_BASELINE_CLEARED
                                                          : COMPOSE_BASELINE_UNKNOWN;
    *plan = (ComposeSourcePlan) { .probeVersion = M0B_PROBE_VERSION, .play = play, .probesAvailable = ~(uint64_t) 0,
                                  .readsBounded = m0bRuleReadsBounded(key, settings->layout, Thinart_verifiedDataDigest), .drawSites = 1,
                                  .baseline = baseline, .motion = m0bExcCan(bs, runner) };
    ComposeLoans loans = { M0B_PLAY_LOANS, { 0, 0, 0 } }; // (lent only to a retry under compose_m0b_playlose < 0, a lab knob)
    Compose_admitIntervalCaption(m->decl, key, caps, settings, plan, &loans, memory, out);
    if (touch == 1 && out->route == COMPOSE_ROUTE_EXISTING && out->reason == COMPOSE_REFUSE_BASELINE &&
        out->detail == COMPOSE_BASELINE_EACH_FRAME) {
        // A stylus `while` interval asks for EACH_FRAME (m0bRuleEachFrame): whose need it is, by the same admission
        // with the stylus Off, and whether every frame's clear reaches the composer first.
        ComposeAdmission on = *out;
        settings->touch = 0;
        Compose_admitIntervalCaption(m->decl, key, caps, settings, plan, &loans, memory, out);
        asked->off = *out;
        settings->touch = (uint8_t) touch;
        asked->clears = m0bClearsEachFrame(runner);
        asked->attest = m0bRuleEachFrame(on.route, on.reason, on.detail, asked->off.route, asked->off.reason, asked->off.detail,
                                         touch, asked->clears);
        if (asked->attest) plan->baseline = COMPOSE_BASELINE_EACH_FRAME;
        Compose_admitIntervalCaption(m->decl, key, caps, settings, plan, &loans, memory, out);
        asked->retried = true;
    }
}

static bool m0bArmSaid; // m0bBattleSplits said this battle's refused arm (cleared by the next admission, m0bAdmit)
// compose_m0b_soullog = 1 (a lab knob): each sampled pass of an entry's interval says the
// travelling SOUL's draw row inputs (m0bSoulSay), so the composed flight's two roundings (the SOUL's own row, then
// soul_drop's whole rows) can be checked against legacy's one (bsEAt: the unrounded drop added to y) frame by frame.
static uint8_t m0bSoulLog;
static void m0bEntryKeyTut(const ComposeDeclaration* d, const ComposeSettings* s, ComposeIntervalKey* key); // (below)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
static void nxEntryNoteAdmit(const M0b* m, bool isGenericEntry);
static void nxAdmitted(void);
#endif
#if defined(CTRPORT_PLAY_TEST) && defined(CTRPORT_TWOCAM)
static void m0bPtAdmit(const Bs* bs); // the -pt default's word at each admission (below, above CtrM0b_ini)
#define M0B_PT_ADMIT(bs) m0bPtAdmit(bs)
#else
#define M0B_PT_ADMIT(bs) ((void) 0)
#endif
static M0B_CODE void m0bAdmit(M0b* m, Bs* bs, Runner* runner) {
    M0B_PT_ADMIT(bs);
    m0bhDrop(m, "a new admission");
    m0bhForget();
#if defined(CTRPORT_STRIPFRONT)
    m->handedOver = false; // (after the drop: a new admission's own hand-over is the last fight's)
#endif
    bool sayAdmission = true;
#ifdef CTRPORT_PLAY_ADMISSION
    // An unarmed Draw clears asked, so its recovery takes the ordinary
    // admission path even when the engine still holds the same encounter.
    CtrFlightEncounter* flight = CtrPlay_flight(runner);
    if (flight) sayAdmission = CtrFlight_logFallback(++flight->rendererReadmissions);
    m->quietFlightAdmission = !sayAdmission;
    m->entryAsked = false; // (m0bPlayEntry marks its own after this)
#endif
    if (sayAdmission) m0bReport(m);
    m0bhReport(m);
    m0bhPresent = M0BH_SHOWS_GAME;
    m->resolved = 0;
    m->looked = 0;
    m->unnamed = 0;
    m->manySaid = 0;
    m->asked = true;
    m->admitted = false;
#ifdef CTRPORT_ASG_ROLL
    m->kkOrbSun = false;
#endif
    m->siteFault = false;
    m->drawBad = 0;
    m->battle.split = bs;
    m->battle.room = bs->room;
    m->battle.group = bs->group;
    m->battle.layout = bs->layout;
#ifdef COMPOSE_ASR_STAR
    if (CtrM0b_asrWatch) m0bAsrScope(m, false);
#endif
    m->battle.gen = m0bSplitGen(bs);
    m->touch = m0bTouch(); // before any return: asked again on a change whatever the layout
    m->epoch = 0;
    m->lastLeft = 0;
    memset(&m->latch, 0, sizeof(m->latch));
    memset(&m->cls, 0, sizeof(m->cls));
    m0bUniReset(); // (the shadow's own class state, compose_m0b_uniform = 2)
    CtrM0b_admission = m0bRuleAdmissionNext(CtrM0b_admission); // every instance's landed bit is forgotten (ctr_m0b_landed.h)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    nxAdmitted(); // and every answer Neon-X kept under the last admission
#endif
    m->landed = 0;
    Compose_lingerClear(&m->pool);
#ifdef CTRPORT_FLIGHT_PLAY
    m0bTailClear(); // no tail outlives its admission
#endif
    m->lingers = false;
    CtrM0b_lingerDue = false;
    m->lingerObjects = 0;
    m->lingerFirst = m->lingerLast = -1;
    m->excOn = false; // and its excursion records (m0bExcAdmit, once admitted)
#ifdef COMPOSE_G45_RAIN
    m0bG45RainReset();
#endif
    m0bHooks(m);
    m->retainRow = m->retainFill = COMPOSE_PACK_NONE; // the kept last draw is the interval's (m0bRuleRetain*)
    memset(&m->retain, 0, sizeof(m->retain));
    memset(&m->retainN, 0, sizeof(m->retainN));
    memset(m->extends, 0, sizeof(m->extends));
    m->extendAny = false;
    m->groupRows[0] = m->groupRows[1] = 0;
    if (bs->layout != CTR_BATTLE_LAYOUT_A && m0bMode != M0B_PROBES) return; // the probes arm draws nothing
    CtrPackKey k = CtrPack_keyFor(runner->dataWin);
    ComposeIntervalKey key = { k.dataWinSize, k.gameId, k.timestamp, bs->room, bs->group == BS_ROOM_SCENE ? -1 : bs->group, m->stage, 0 };
    ComposeCapabilities caps = m0bAskCaps();
    m0bAskSettings(&m->settings, m->touch);
    m0bArmSaid = false; // a new battle's refused arm is said again (m0bBattleSplits)
    // An encounter's entry: asked with the generic entry's key when the pack has no exact row
    // for it (Compose_entryKey; the game's panel is the settings'). Only an ordinary entry's Bs (m0bRuleEntryKeyed):
    // never the battle room's, a room's own scene's or a moved fight's (mark 2, its battle Original).
    if (bs != m0bPlain && bs->room != bsState.battleRoom && m0bRuleEntryKeyed(bs->spare14[1]))
        m0bEntryKeyTut(m->decl, &m->settings, &key); // (Compose_entryKey's; the tutorial's entry: its source room's)
    ComposeMemory memory = { m->block, COMPOSE_ADMIT_BYTES, 3, { 0, 0, 0 } };
    ComposeSourcePlan plan;
    M0bAsk asked;
    m0bAsk(m, bs, runner, &key, &caps, &m->settings, m->touch, &memory, &plan, &m->admission, &asked);
    if (asked.retried) {
        logInfo("m0b: room %d group %d: the stylus's `while` asks each frame's clear: stylus Off route %d reason %d detail %u, "
                "clears each frame %d (mode %d, background %d): %s, route %d reason %d detail %u\n",
                (int) bs->room, (int) bs->group, (int) asked.off.route, (int) asked.off.reason, (unsigned) asked.off.detail,
                (int) asked.clears, (int) m0bMode, (int) runner->drawBackgroundColor, asked.attest ? "attested EACH_FRAME" : "not attested",
                (int) m->admission.route, (int) m->admission.reason, (unsigned) m->admission.detail);
        // The probes read from their object's one live instance, and how many there are as the interval starts.
        for (uint32_t slot = 0; m->admission.interval != nullptr && m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
            ComposeProbeSpec spec;
            memset(&spec, 0, sizeof(spec));
            if (!Compose_probeOneLive(m->admission.interval, slot) || !Compose_probeSpec(m->admission.interval, slot, &spec)) continue;
            logInfo("m0b: room %d group %d: probe %u (%s) reads one live instance of object %u: %u live now\n", (int) bs->room,
                    (int) bs->group, (unsigned) slot, spec.name, (unsigned) spec.object, (unsigned) m0bLiveCount(runner, spec.object));
        }
    }
    if (&CtrM0b_sourcePlanNote != nullptr) CtrM0b_sourcePlanNote(&key, &plan);
    bool ok = m->admission.route == COMPOSE_ROUTE_COMPOSED && m->admission.interval != nullptr;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    nxEntryNoteAdmit(m, ok && bs != m0bPlain && bs->room != bsState.battleRoom && bs->group != BS_ROOM_SCENE &&
                     m0bRuleEntryKeyed(bs->spare14[1]) && key.group == (int32_t) COMPOSE_PACK_ENTRY);
#endif
    // The stylus's whole place (reason 34, detail the bottom panel): the game is whole on the bottom. The adapter
    // draws no ORIGINAL interval, so the existing route shows the battle where the player's settings put it.
    if (m->admission.route == COMPOSE_ROUTE_ORIGINAL && m->admission.reason == COMPOSE_ORIGINAL_TOUCH)
        logInfo("m0b: room %d group %d: the stylus's whole place (reason %d, panel %u): not composed, the existing route shows it "
                "(game below %d) (game frame %d; M0B_TOUCH_WHOLE_ADMIT)\n",
                (int) bs->room, (int) bs->group, (int) m->admission.reason, (unsigned) m->admission.detail, (int) CtrScreens_gameBelow(),
                (int) m0bGameFrame());
    // The applied stylus value this admission gave the composer and the probe module, said when it is on.
    if (m->touch != 0)
        logInfo("m0b: room %d group %d: stylus on (the composer's touch %u, the probes' touchOn): route %d reason %d\n", (int) bs->room,
                (int) bs->group, (unsigned) m->settings.touch, (int) m->admission.route, (int) m->admission.reason);
    // The interval's presses (read after a Begin Step: m0bPress) and the game's damage writer (damage_number_gone).
    m->presses = 0;
    m->endWaits = false;
    // Each GLOBAL's and VAR's variable, and a control press's array (m0bPress), looked up here and not in a frame's
    // sampling: from the pack's names as the run's first Step found them (m0bKnow; made here in a run whose first
    // battle frame came before that Step).
    if (ok && !m->knownTried) m0bKnow(m, runner->dataWin);
    for (uint32_t slot = 0; ok && m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
        ComposeProbeSpec spec;
        if (!Compose_probeSpec(m->admission.interval, slot, &spec)) continue;
        if (spec.kind == COMPOSE_PROBE_PRESS) m->presses |= (uint64_t) 1 << slot;
        if (spec.kind == COMPOSE_PROBE_GLOBAL || spec.kind == COMPOSE_PROBE_VAR) m0bLook(m, runner->dataWin, slot, &spec);
        if (spec.kind == COMPOSE_PROBE_PRESS && spec.press == COMPOSE_PRESS_CONTROL && 2 >= spec.key) {
            ComposeProbeSpec layer; // m0bPress's own spec of the control layer's array
            memset(&layer, 0, sizeof(layer));
            layer.kind = COMPOSE_PROBE_GLOBAL;
            snprintf(layer.name, sizeof(layer.name), "%s", "control_pressed");
            m0bLook(m, runner->dataWin, slot, &layer);
        }
    }
    // The dust swarm (engine/src/z_utkill_swarm.c) keeps its pixels in its own records: it makes their position
    // saves itself, without the save before the last, and an instance it builds from a record is never asked its
    // site object. A scene whose rows scope one by its creator, or let it linger, stays on the existing route.
    // Its two objects were found by name at the run's first Step (m0bKnow): a look at every object's name here cost
    // two strcmp an object, about 181k instructions of the admission's frame on UNDERTALE.
    for (uint32_t s = 0; ok && m->knownTried && 2 > s && 0 <= m->swarm[s]; s++) {
        uint32_t k = (uint32_t) m->swarm[s];
        if ((m->scoped[k / 32u] >> (k % 32u) & 1u) != 0 || Compose_lingers(m->admission.interval, k)) {
            if (sayAdmission) logInfo("m0bs: room %d group %d: a row scopes %s by its creator or lets it linger, and the dust swarm keeps that object's "
                    "instances itself: the existing route\n", (int) bs->room, (int) bs->group, runner->dataWin->objt.objects[k].name);
            ok = false;
        }
    }
    // The objects (site objects too) that linger in it, none when no row does: while there is one, the runner asks at every destroy (CtrM0b_instanceDestroyed).
    bool lingerRows = ok && (Compose_intervalTracks(m->admission.interval) & COMPOSE_TRACKS_LINGER) != 0;
    for (uint32_t k = 0; lingerRows && m->packObjects > k && COMPOSE_MAX_OBJECTS > k; k++) {
        if (Compose_lingers(m->admission.interval, k)) m->lingerObjects++;
    }
    m->retireSkull = ok && m0bRetireAdmit(m, runner); // (G95: a draw-retired skull's copy is a copy as any other)
    m0bRetireClear(m);
    m->lingers = m->lingerObjects != 0 || m->retireSkull;
    m0bHooks(m);
    // The rows the group target holds, on every frame of the interval (CtrPlaceFrame.groupRows).
    if (ok && !Compose_groupRows(m->admission.interval, m->groupRows)) m->groupRows[0] = m->groupRows[1] = 0;
    // The resolvers that extend (compose_extend.h). Their geometry is made where pieces are drawn, and only the
    // modes this build knows: any other such interval stays on the existing route (m0bRuleExtendAdmits).
    for (uint32_t r = 0; ok && COMPOSE_MAX_RESOLVERS > r; r++) {
        uint32_t extend = Compose_caseExtend(m->admission.interval, r);
        if (extend == COMPOSE_EXTEND_NONE) continue;
        m0bRuleExtendMark(m->extends, r, extend);
        m->extendAny = true;
        if (!m0bRuleExtendAdmits((uint32_t) m0bMode, extend)) {
            if (sayAdmission) logInfo("m0b: room %d group %d: resolver %u extends (%u), which mode %d does not draw: the existing route (game frame %d; M0B_EXTEND_REFUSED)\n",
                    (int) bs->room, (int) bs->group, (unsigned) r, (unsigned) extend, (int) m0bMode, (int) m0bGameFrame());
            ok = false;
        }
    }
    // The row whose last draw is kept for a named fill (compose_pack.h, COMPOSE_EXTEND_RETAIN): one an interval, of the
    // one form this adapter draws; any other such interval stays on the existing route.
    for (uint32_t r = 0; ok && COMPOSE_MAX_RESOLVERS > r; r++) {
        uint32_t form = 0;
        uint32_t fill = Compose_caseRetain(m->admission.interval, r, &form);
        if (fill == COMPOSE_PACK_NONE) continue;
        if (form != COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL || m->retainRow != COMPOSE_PACK_NONE) {
            if (sayAdmission) logInfo("m0b: room %d group %d: resolver %u keeps its last draw (form %u) and this adapter draws one such row "
                                      "of form %u: the existing route (game frame %d; M0B_RETAIN_REFUSED)\n",
                                      (int) bs->room, (int) bs->group, (unsigned) r, (unsigned) form,
                                      (unsigned) COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL, (int) m0bGameFrame());
            ok = false;
            continue;
        }
        m->retainRow = (uint8_t) r;
        m->retainFill = (uint8_t) fill;
    }
    // A tracked site with no per-Step source outside its draw (M1: m0bExcRefused). The probes arm draws nothing by an
    // answer, and samples nothing of the excursions.
    if (ok && m0bMode != M0B_PROBES && m0bExcRefused(m, bs, runner)) ok = false;
    if (m0bMode == M0B_PROBES) { // every probe is sampled or stood in for, and said
        m->admitted = ok;
        m0bExcAdmit(m, bs, runner);
        m0bpAdmit(m, bs, runner);
        return;
    }
    // The probes a composed interval can have on this tree (m0bRuleProvided): everything the game's own state gives
    // and the lift by its name, and the damage number's PRESENTATION probe, which the port copies on a held pass. A
    // press is a hold's that this stage does not decide: the existing route, as for any other NAMED probe. Compare
    // mode draws nothing by an answer, so it takes
    // every interval the sampler can read (m0bRuleSampler) and ends at the first hold that is asked.
#ifdef CTRPORT_ASG_ROLL
    bool kkScene = bs->group == 60 || bs->group == 68;
#endif
    for (uint32_t slot = 0; ok && m->admission.probeCount > slot; slot++) {
        ComposeProbeSpec spec;
        memset(&spec, 0, sizeof(spec));
        if (!Compose_probeSpec(m->admission.interval, slot, &spec)) ok = false;
        // On the draw path's unsplit frames (m0bDp) there is no route, so no lift of its: a scene that reads the route's
        // NAMED lift is refused. A GLOBAL or VAR probe that is called "lift" is the game's own variable, read as any
        // other.
        else if (bs == m0bPlain && m0bMode != M0B_PROBES && spec.kind == COMPOSE_PROBE_NAMED && strcmp(spec.name, "lift") == 0) ok = false;
        else if (m0bMode == 1) ok = m0bRuleSampler(spec.kind, m0bNamed(spec.name));
        // Backend 2: as compare mode, every interval the sampler can read, ended at
        // the first hold that is not honoured. A fight whose phases wait on a hold is drawn only up to it.
        else if (m0bMode == M0B_PLACED && m0bBackendAsked == 2 && &CtrPlace_emitter != nullptr) ok = m0bRuleSampler(spec.kind, m0bNamed(spec.name));
        else ok = m0bRuleProvided(spec.kind, spec.sample, strcmp(spec.name, "lift") == 0, m0bNamedCopied(spec.name));
#ifdef CTRPORT_ASG_ROLL
        if (kkScene && ok && spec.kind == COMPOSE_PROBE_NAMED && strcmp(spec.name, "kk_orb_sun") == 0)
            m->kkOrbSun = true;
#endif
        if (!ok && sayAdmission)
            logInfo("m0b: room %d group %d: probe %u (%s, kind %d, sample %d, press %d) is not sampled at this stage: the existing "
                    "route (game frame %d; M0B_PROBE_UNSAMPLED)\n", (int) bs->room, (int) bs->group, (unsigned) slot, spec.name,
                    (int) spec.kind, (int) spec.sample, (int) spec.press, (int) m0bGameFrame());
    }
#if defined(CTRPORT_ASG_ROLL) && !defined(CTRPORT_M0B_T1)
    // (lab and playtest only: a card can bring an older G60/G68 pack; the release form opens the build's pack alone)
    if (kkScene && ok && !m->kkOrbSun && sayAdmission)
        logInfo("Knight Knight orb: EXPECTED KK_ORB_LEGACY_PACK: no sun probe; stock choice\n");
#endif
    m->admitted = ok;
#ifdef CTRPORT_PLAY_ADMISSION
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    if (ok && m->admission.play && fight && fight->flight->placementCount) {
        // Room Create has finished. Place actors before sampling their anchors
        // or running a Draw, even when the first play Step is still to come.
        CtrPlayOutcome outcome = CtrPlay_onBattleFrame(runner, m->admission.play, caps.hingeRows);
        if (outcome == CTR_PLAY_UNSAFE) CtrMain_fatalScreen("Play: %s\n", CtrPlay_unsafeWhy());
        ok = outcome == CTR_PLAY_SPLIT;
        m->admitted = ok;
        m->playRunning = ok ? m->admission.play : 0;
    }
    if (!ok || !m->admission.play)
        CtrPlay_declineFlight(runner, CTR_FLIGHT_NOT_ADMITTED);
#endif
#ifndef CTRPORT_PLAY_ADMISSION
    // A build with no play table (compiled without CTRPORT_PLAY_ADMISSION, where M0B_PLAY_PLAN is 0) is refused every scene
    // that names a play (COMPOSE_REFUSE_PLAY, detail the scene's play), and that room or fight goes the existing route:
    // a fact of this build profile, said as its own line (M0B_PLAY_TABLE_ABSENT). A playtest build never
    // says it: there a reason-20 refusal is a mismatch between the pack and the engine's table (M0B_ADMIT_EXISTING).
    bool tableAbsent = m->admission.route == COMPOSE_ROUTE_EXISTING && m->admission.reason == COMPOSE_REFUSE_PLAY &&
                       m->admission.detail != 0;
#else
    bool tableAbsent = false;
#endif
#if defined(CTRPORT_TWOCAM) && !defined(CTRPORT_M0B_T1)
    // Diagnostic rows read the physical hinge from the admission log.
    if (ok && sayAdmission)
        logInfo("m0btc: room %d group %d: hinge %d rows\n", (int) bs->room, (int) bs->group, (int) CtrBattlesplit_hingeRows());
#endif
    if (ok && sayAdmission)
        logInfo("m0b: room %d group %d: route %d reason %d detail %u, %u probes: composed\n", (int) bs->room, (int) bs->group,
                (int) m->admission.route, (int) m->admission.reason, (unsigned) m->admission.detail, (unsigned) m->admission.probeCount);
    else if (sayAdmission && tableAbsent)
        logInfo("m0b: room %d group %d: route %d reason %d: the scene names play %08x and this build has no play table: the existing "
                "route (game frame %d; M0B_PLAY_TABLE_ABSENT)\n", (int) bs->room, (int) bs->group, (int) m->admission.route,
                (int) m->admission.reason, (unsigned) m->admission.detail, (int) m0bGameFrame());
    else if (sayAdmission) { // the composer's refusal, or the adapter's (an unsampled probe, a swarm scope, an extend)
        logInfo("m0b: room %d group %d: route %d reason %d detail %u, %u probes: the existing route (game frame %d; M0B_ADMIT_EXISTING)\n",
                (int) bs->room, (int) bs->group, (int) m->admission.route, (int) m->admission.reason, (unsigned) m->admission.detail,
                (unsigned) m->admission.probeCount, (int) m0bGameFrame());
#if defined(CTRPORT_ASG_ROLL) && defined(CTRPORT_M0B_T1) && defined(__arm__) && defined(NDEBUG)
        // Keep the retail admission slot's last word inside the function, behind the cold refusal's transfer.
        __asm__ goto("b %l[admissionDone]\n\t.word 0" : : : : admissionDone);
        __builtin_unreachable();
admissionDone:
#endif
        ;
    }
    if (sayAdmission && ok && m0bMode >= M0B_UNCHECKED && m0bMode != M0B_PROBES && m0bMode != M0B_PLACED)
        logInfo("m0b: mode %d is a timing arm: its pictures are no evidence, and its time counts only against another mode of this binary\n",
                (int) m0bMode);
    m0bExcAdmit(m, bs, runner); // the tracked sites' records, when admitted
}

// A live instance, and the first one of exactly an object (the lowest id): what an INSTANCE or a VAR probe reads and
// what a COUNT probe counts, as the host recorder has them (engine/src/cli/m0rec.c: liveInstance, firstLive).
static M0B_CODE bool m0bLive(const Instance* i) {
    return i != nullptr && i->active && !i->destroyed;
}

static M0B_CODE uint32_t m0bLiveCount(const Runner* runner, uint32_t object) {
    if (object >= runner->dataWin->objt.count || runner->instancesByExactObject == nullptr) return 0;
    Instance** bucket = runner->instancesByExactObject[object];
    uint32_t count = 0;
    for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) count += m0bLive(bucket[j]) ? 1u : 0u;
    return count;
}

// Whether an object has a live instance at all: a COUNT probe that is read only as a truth (COMPOSE_COUNT_ANY)
// stops at the first one.
static M0B_CODE uint32_t m0bAnyLive(const Runner* runner, uint32_t object) {
    if (object >= runner->dataWin->objt.count || runner->instancesByExactObject == nullptr) return 0;
    Instance** bucket = runner->instancesByExactObject[object];
    for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
        if (m0bLive(bucket[j])) return 1;
    }
    return 0;
}

#include "ctr_m0b_hgargs.inc" // G255 Hyper Goner's box and rays in Split: m0bHgFrame, from m0bViews

// The instance an INSTANCE or a VAR probe reads (layout revision 16, compose.h "One live instance"): the port's probe
// module picks it, the host recorder's function too (ComposePort_pick: the live instance of exactly the object with
// the lowest id), and with Compose_probeOneLive's word for the slot (a TOUCH_WHOLE scene's probe, the stylus on) a
// second live instance is the MANY_LIVE fault, whose line says how many there are, once a slot an admission. The
// status is m0bRulePicked's; *in is the instance read, or null.
_Static_assert(COMPOSE_PORT_NO_INSTANCE == 0 && COMPOSE_PORT_ONE == 1 && COMPOSE_PORT_MANY_LIVE == 2, "m0bRulePicked's codes");
static M0B_CODE uint32_t m0bPick(M0b* m, Runner* runner, uint32_t slot, const ComposeProbeSpec* spec, Instance** in) {
    uint32_t status = m0bRulePicked((uint32_t) ComposePort_pick(runner, (int32_t) spec->object,
                                                                Compose_probeOneLive(m->admission.interval, slot), in));
    if (status == M0B_S_MANY_LIVE && (m->manySaid >> slot & 1u) == 0) {
        m->manySaid |= (uint64_t) 1 << slot;
        logInfo("m0b: room %d group %d frame %u: probe %u (%s) reads one live instance of object %u and finds %u: a fault (MANY_LIVE)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) slot, spec->name, (unsigned) spec->object,
                (unsigned) m0bLiveCount(runner, spec->object));
    }
    return status;
}

// An INSTANCE probe's anchor: a position or a speed as the instance holds it, and from layout revision 10 an alarm
// (ComposeProbeSpec.index says which), visible (1 or 0), image_alpha and image_index, as the game's code reads them.
static M0B_CODE float m0bAnchor(Runner* runner, Instance* i, const ComposeProbeSpec* spec) {
    static const int16_t ids[] = { BUILTIN_VAR_ALARM, BUILTIN_VAR_VISIBLE, BUILTIN_VAR_IMAGE_ALPHA, BUILTIN_VAR_IMAGE_INDEX };
    switch (spec->anchor) {
        case COMPOSE_ANCHOR_X: return (float) i->x;
        case COMPOSE_ANCHOR_Y: return (float) i->y;
        case COMPOSE_ANCHOR_XSTART: return (float) i->xstart;
        case COMPOSE_ANCHOR_YSTART: return (float) i->ystart;
        case COMPOSE_ANCHOR_XPREVIOUS: return (float) i->xprevious;
        case COMPOSE_ANCHOR_YPREVIOUS: return (float) i->yprevious;
        case COMPOSE_ANCHOR_HSPEED: return (float) i->hspeed;
        case COMPOSE_ANCHOR_VSPEED: return (float) i->vspeed;
        default: break;
    }
    if (spec->anchor >= COMPOSE_ANCHORS) return 0.0f;
    RValue v = VMBuiltins_getVariable(runner->vmContext, i, ids[spec->anchor - COMPOSE_ANCHOR_ALARM], nullptr,
                                      spec->anchor == COMPOSE_ANCHOR_ALARM ? spec->index : -1);
    float f = (float) RValue_toReal(v);
    RValue_free(&v);
    return f;
}

static M0B_CODE uint32_t m0bClass(const RValue* v) {
    if (v->type == RVALUE_REAL || v->type == RVALUE_INT32 || v->type == RVALUE_BOOL
#ifndef NO_RVALUE_INT64
        || v->type == RVALUE_INT64
#endif
    )
        return M0B_V_NUMBER;
    if (v->type == RVALUE_UNDEFINED) return M0B_V_UNDEFINED;
    return v->type == RVALUE_ARRAY ? M0B_V_ARRAY : M0B_V_OTHER;
}

// A GLOBAL's or a VAR's variable, as the game's code finds it by name: the builtin of that name, else the data's
// variable OF THE PROBE'S SCOPE: a GLOBAL takes the data's global entry of the name and a VAR its instance (self)
// entry. One name can have an entry in each scope with different ids (UNDERTALE has 158 such names; "talked" is
// global 243 and instance 820), so a name's first entry of any scope (what the VM's name map keeps for a name the
// data has) reads the wrong variable. No entry in the probe's scope is NO_VARIABLE and two there with different ids
// is AMBIGUOUS: both faults (m0bRuleScoped). The VM's map is asked only for a name the data has no entry of in any
// scope, which the game made by name as it ran. The host recorder's rule, entry for entry (m0bRuleVarFind).
// The data's rows are read once a run, for every name the pack has (m0bKnow); an admission takes its probes' rows
// from that (m0bLook), and a frame's sampling reads no row.
static M0B_CODE M0bVarRows m0bVarRows(const DataWin* dw) {
    M0bVarRows rows = { (const uint8_t*) (const void*) dw->vari.variables, dw->vari.variableCount, (uint32_t) sizeof(Variable),
                        (uint32_t) __builtin_offsetof(Variable, name), (uint32_t) __builtin_offsetof(Variable, varID),
                        (uint32_t) __builtin_offsetof(Variable, instanceType) };
    return rows;
}

// A slot's variable at its admission: the builtin of the name, else the data's entries of it in the probe's scope
// (m0bRuleScoped), from the run's table; a name the table does not have (no table) by every row. A name the data
// has in no scope is left to the first sample (`unnamed`), where the VM's map has the names made up to then.
static M0B_CODE void m0bLook(M0b* m, const DataWin* dw, uint32_t slot, const ComposeProbeSpec* spec) {
    uint64_t bit = (uint64_t) 1 << slot;
    m->looked |= bit;
    m->unnamed &= ~bit;
    bool global = spec->kind == COMPOSE_PROBE_GLOBAL;
    uint32_t entries = 0;
    int32_t found = -1;
    bool named = false;
    const M0bVarKnown* known = m0bRuleVarAt(m->known, m->knownCount, spec->name);
    if (known != nullptr) {
        m->builtin[slot] = known->builtin;
        entries = known->entries[global ? 0 : 1];
        found = known->found[global ? 0 : 1];
        named = known->named != 0;
    } else {
        m->builtin[slot] = VMBuiltins_resolveBuiltinVarId(spec->name);
        M0bVarRows rows = m0bVarRows(dw);
        if (m->builtin[slot] == BUILTIN_VAR_UNKNOWN)
            named = m0bRuleVarFind(&rows, spec->name, global ? INSTANCE_GLOBAL : INSTANCE_SELF, &entries, &found);
    }
    m->var[slot] = -1;
    m->entries[slot] = (uint16_t) (entries > 0xFFFFu ? 0xFFFFu : entries);
    if (m->builtin[slot] != BUILTIN_VAR_UNKNOWN) return;
    if (named) m->var[slot] = m0bRuleScoped(entries, found, true, -1);
    else m->unnamed |= bit;
}

// A slot's first sample: the VM's map for a name the data has in no scope, and a fault's line. Looked up once an
// admission.
static M0B_CODE void m0bResolve(M0b* m, Runner* runner, uint32_t slot, const ComposeProbeSpec* spec) {
    if ((m->looked >> slot & 1u) == 0) m0bLook(m, runner->dataWin, slot, spec); // a probe its admission did not look up
    m->resolved |= (uint64_t) 1 << slot;
    if (m->builtin[slot] != BUILTIN_VAR_UNKNOWN) return;
    int32_t scope = spec->kind == COMPOSE_PROBE_GLOBAL ? INSTANCE_GLOBAL : INSTANCE_SELF;
    if ((m->unnamed >> slot & 1u) != 0) {
        int32_t made = -1;
        ptrdiff_t at = shgeti(runner->vmContext->varNameMap, (char*) spec->name);
        if (at >= 0) made = runner->vmContext->varNameMap[at].value;
        m->var[slot] = m0bRuleScoped(0, -1, false, made);
    }
    if (0 > m->var[slot])
        logInfo("m0b: room %d group %d: probe %u reads %s, which has %u entries in its scope (%d): a fault\n", (int) m->battle.room,
                (int) m->battle.group, (unsigned) slot, spec->name, (unsigned) m->entries[slot], (int) scope);
}

// The variable's number, or why there is none (m0bRuleVarStatus). `element`: the array element named, or -1.
static M0B_CODE uint32_t m0bVariable(M0b* m, Runner* runner, uint32_t slot, const ComposeProbeSpec* spec, Instance* in, int32_t element,
                                     float* out) {
    if ((m->resolved >> slot & 1u) == 0) m0bResolve(m, runner, slot, spec);
    bool own = m->builtin[slot] != BUILTIN_VAR_UNKNOWN; // a builtin's answer is the caller's to free
    RValue v;
    uint32_t status;
    if (own) {
        v = VMBuiltins_getVariable(runner->vmContext, in, m->builtin[slot], spec->name, element);
        status = m0bRuleVarStatus(m0bClass(&v), -1, M0B_V_OTHER);
    } else if (m->var[slot] >= 0) {
        v = Instance_getSelfVar(in, m->var[slot]);
        uint32_t whole = m0bClass(&v);
        if (element >= 0 && whole == M0B_V_ARRAY) v = GMLArray_getOnArrayRef(&v, element);
        status = m0bRuleVarStatus(whole, element, m0bClass(&v));
    } else {
        return m0bRuleUnscoped(m->var[slot]);
    }
    if (status == M0B_S_SAMPLED) *out = (float) RValue_toReal(v);
    if (own) RValue_free(&v);
    return status;
}

// One probe's read, by what Compose_probeSpec says of it. A PRESS is not read here: it is the coming Step's input as
// its taker's code will read it, known once that Step's Begin Step has run (m0bPress).
// The NAMED ones:
//   lift                the existing route's place for the frame, made just before the frame's first pass.
//   every other         the port's one probe module's value (engine/src/compose/compose_port_probes.c,
//                       ComposePort_named): the function the host recorder samples with, so the console and the
//                       records cannot drift apart, and no rule of a named probe is written here. Its header says
//                       each one's rule. The player's settings it reads are this route's own reads of them: the
//                       stylus (bsTouchOn) and the game moved up from the bottom screen for the battle
//                       (CtrLayout_autoUp). With them go the pack's drawn extents, listed once at m0bOpen
//                       (m0bRuleExtents), by which the finale's probes measure each cast actor by its own object, and
//                       the route's lift as `lift` reads it, its seam row and its view (soul_drop's), but on the draw
//                       path's plain frames, which have no route. The damage number's probe is the game's own there;
//                       on a held frame and after it m0bSample gives the port's copy of the number instead
//                       (m0bhPresent).
static M0B_CODE uint32_t m0bRead(M0b* m, Bs* bs, Runner* runner, uint32_t slot, const ComposeProbeSpec* spec, float* v, uint32_t* inst) {
    switch (spec->kind) {
        case COMPOSE_PROBE_NAMED: {
            if (strcmp(spec->name, "lift") == 0) {
                *v = (float) -bs->place.bottomDy;
                return M0B_S_SAMPLED;
            }
            ComposePortSettings settings = { .touchOn = m->touch != 0, .movedUp = CtrLayout_autoUp(), .routeLift = bs != m0bPlain,
                                             .extents = m->extents, .extentCount = m->extentCount, .lift = -bs->place.bottomDy,
                                             .seam = CtrBattlesplit_seam(), .viewTop = bs->viewTop,
                                             .perPx = (bs->viewBottom - bs->viewTop) / 240.0f };
            return COMPOSE_PORT_NAMED(runner, &settings, spec->name, v) ? M0B_S_SAMPLED : M0B_S_NO_PROVIDER;
        }
        case COMPOSE_PROBE_INSTANCE: {
            Instance* i = nullptr;
            uint32_t picked = m0bPick(m, runner, slot, spec, &i);
            if (picked != M0B_S_SAMPLED) return picked;
            if (i == nullptr) return M0B_S_NO_PROVIDER; // ONE with no instance: the pick's own fault, never a default
            *v = m0bAnchor(runner, i, spec);
            *inst = i->instanceId;
            return M0B_S_SAMPLED;
        }
        case COMPOSE_PROBE_COUNT: {
            uint32_t count = 0, objects = 0;
            const uint16_t* set = Compose_probeObjects(m->admission.interval, slot, &objects);
            bool any = m0bRuleCountAny(spec->anchor);
            for (uint32_t k = 0; set != nullptr && objects > k; k++) {
                uint32_t live = any ? m0bAnyLive(runner, set[k]) : m0bLiveCount(runner, set[k]);
                if (!m0bRuleCountNext(spec->anchor, live, &count)) break;
            }
            *v = (float) count;
            return M0B_S_SAMPLED;
        }
        case COMPOSE_PROBE_GLOBAL:
        case COMPOSE_PROBE_VAR: {
            bool global = spec->kind == COMPOSE_PROBE_GLOBAL;
            // The name's own faults first: they are the plan's, whatever instance there is in this pass.
            if ((m->resolved >> slot & 1u) == 0) m0bResolve(m, runner, slot, spec);
            if (m->builtin[slot] == BUILTIN_VAR_UNKNOWN && 0 > m->var[slot]) return m0bRuleUnscoped(m->var[slot]);
            Instance* i = nullptr;
            if (global) i = (Instance*) runner->vmContext->globalScopeInstance;
            else {
                uint32_t picked = m0bPick(m, runner, slot, spec, &i);
                if (picked != M0B_S_SAMPLED) return picked;
            }
            if (i == nullptr) return M0B_S_NO_PROVIDER; // no global scope, or a pick that read none: a fault, never a default
            int32_t element = m0bRuleElement(spec->indexProbe, spec->index, m->probes.have, m->probes.value);
            if (element == -2) return M0B_S_NO_INDEX;
            return m0bVariable(m, runner, slot, spec, i, element, v);
        }
        default: return M0B_S_NEVER;
    }
}

// A PRESS probe's sample: the press the Step under way takes, read once that Step's Begin Step has run (runner.c's
// COMPOSE_AFTER_BEGIN_STEP, before any Step event can take or clear it), and given to the Compose_endFrame of the
// frame before that Step. This matches the host recorder's PRESS format:
// a KEY is keyboard_check_pressed(key); a CONTROL is the
// game's control layer, global.control_pressed[key] for a key of 0 to 2 and 0 for any other, with a GLOBAL probe's
// statuses. `runner` null: the Step never ran its Begin Step, and the press has no provider (a fault).
static M0B_CODE void m0bPress(M0b* m, Runner* runner) {
    for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
        if ((m->presses >> slot & 1u) == 0) continue;
        ComposeProbeSpec spec;
        float value = 0.0f;
        uint32_t status = M0B_S_NO_PROVIDER;
        if (runner != nullptr && Compose_probeSpec(m->admission.interval, slot, &spec)) {
            if (spec.press == COMPOSE_PRESS_KEY) {
                status = M0B_S_SAMPLED;
                value = RunnerKeyboard_checkPressed(runner->keyboard, spec.key) ? 1.0f : 0.0f;
            } else if (spec.press == COMPOSE_PRESS_CONTROL) {
                status = M0B_S_SAMPLED;
                Instance* global = (Instance*) runner->vmContext->globalScopeInstance;
                if (2 >= spec.key) {
                    ComposeProbeSpec layer; // the control layer's array, as a GLOBAL probe of it reads (the slot's own lookup)
                    memset(&layer, 0, sizeof(layer));
                    layer.kind = COMPOSE_PROBE_GLOBAL;
                    snprintf(layer.name, sizeof(layer.name), "%s", "control_pressed");
                    status = global == nullptr ? (uint32_t) M0B_S_NO_PROVIDER : m0bVariable(m, runner, slot, &layer, global, spec.key, &value);
                }
            }
        }
        m->status[slot] = (uint8_t) status;
        m0bRuleRecord(&m->probes, slot, status, value, 0);
    }
}

// A pass's probes: the one before the Draw (the END probes left out), or the one for Compose_endFrame (`end`: every
// probe, as it is after the Draw; a PRESS is the coming Step's and is added by m0bPress).
// The view is the camera's own (m0bView), kept as its edges for the frame's draws.
static uint32_t m0bpStandIn(M0b* m, const Runner* runner, uint32_t slot, const ComposeProbeSpec* spec, float* v);
// compose_m0b_soullog's line (m0bSoulLog): the SOUL's y and the view as their float bits, its share (bsEShare, as the
// port's soulShare), the lift, the seam and soul_drop's sampled rows. For picture tools on the host side.
static M0B_CODE void m0bSoulSay(M0b* m, Bs* bs, Runner* runner, bool end) {
    if (runner == nullptr || runner->instancesByObject == nullptr || runner->vmContext == nullptr) return;
    float rows = 0.0f;
    int32_t status = -1;
    for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
        ComposeProbeSpec spec;
        if (Compose_probeSpec(m->admission.interval, slot, &spec) && spec.kind == COMPOSE_PROBE_NAMED &&
            strcmp(spec.name, "soul_drop") == 0) {
            rows = m->probes.value[slot];
            status = m->status[slot];
        }
    }
    Instance** list = runner->instancesByObject[BS_E_SOUL];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
        Instance* heart = list[j];
        if (heart->destroyed || heart->objectIndex != BS_E_SOUL) continue;
        float ty, share = bsEShare(runner->vmContext, heart, &ty);
        float perPx = (bs->viewBottom - bs->viewTop) / 240.0f;
        logInfo("m0bsoul: frame %d end %d: y %08x viewTop %08x perPx %08x share %08x ty %08x lift %d seam %d soul_drop %d (status %d)"
                " | y %.4f row %.4f share %.6f\n", (int) m0bGameFrame(), (int) end, (unsigned) m0bBits(heart->y),
                (unsigned) m0bBits(bs->viewTop), (unsigned) m0bBits(perPx), (unsigned) m0bBits(share), (unsigned) m0bBits(ty),
                (int) -bs->place.bottomDy, (int) CtrBattlesplit_seam(), (int) rows, (int) status, (double) heart->y,
                (double) ((heart->y - bs->viewTop) / perPx), (double) share);
        return;
    }
}

static M0B_CODE void m0bSample(M0b* m, Bs* bs, Runner* runner, bool end) {
    bool shown = false, still = false, waits = false;
    ComposeProbes* p = &m->probes;
    memset(p, 0, sizeof(*p));
    p->version = M0B_PROBE_VERSION;
    float v[4];
    m0bView(runner, v);
    p->viewX = v[0];
    p->viewY = v[1];
    p->viewW = v[2];
    p->viewH = v[3];
    m0bRuleView(v[0], v[1], v[2], v[3], m->view);
    for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
        ComposeProbeSpec spec;
        float value = 0.0f;
        uint32_t instance = 0, status = M0B_S_NEVER;
        if ((m->presses >> slot & 1u) != 0) continue; // the coming Step's: m0bPress
        if (Compose_probeSpec(m->admission.interval, slot, &spec) && m0bRuleSampledAt(spec.kind, spec.sample, end)) {
            status = m0bRead(m, bs, runner, slot, &spec, &value, &instance);
            if (status == M0B_S_NO_PROVIDER && m0bMode == M0B_PROBES) status = m0bpStandIn(m, runner, slot, &spec, &value);
            waits |= m0bRulePresentWaits(spec.sample, status == M0B_S_SAMPLED, value);
            if (m0bhPresent != M0BH_SHOWS_GAME && status == M0B_S_SAMPLED && (spec.sample & COMPOSE_SAMPLE_PRESENTATION) != 0) {
                bool one = true;
                if (m0bhPresent == M0BH_SHOWS_COPY) value = m0bhPresentValue = m0bRulePresentHeld(m0bhPresentLeft, m0bhHold.passes + 1u);
                else value = m0bRulePresentKept(true, m0bhPresentValue, value, &one);
                shown = true;
                still |= one;
            }
        }
        m->status[slot] = (uint8_t) status;
        m0bRuleRecord(p, slot, status, value, instance);
    }
    if (shown && !still) m0bhPresent = M0BH_SHOWS_GAME;
    m0bhWriterLive = waits;
    if (m0bSoulLog != 0 && bs != nullptr && bs != m0bPlain) m0bSoulSay(m, bs, runner, end); // compose_m0b_soullog
    // a draw of the interval whose site the composer did not know (m0bDrawSite): no hold engages or goes on
    if (m->siteFault && p->fault == 0) p->fault = COMPOSE_FAULT_SITE;
}

// The production frame ends (m0bEndDecide; ctr_m0b_hold.inc, the held pass) carry the latch through phaselate's observer
// (m0bPhaseLateEnd, where the T1 macros end), bound by an assembler alias: each call stays one to an outside function.
uint32_t CtrM0b_phaseLateEnd(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next);
#include "ctr_m0b_probes.inc"

static bool m0bEndFor(M0b* m, Bs** split, Runner** runner);
#include "ctr_m0b_hold.inc"

// Both retail stores: the controller's Step con 2/10 calls the controller speech helper, which creates the pair before
// publishing its links. Neither create-time placement nor the writer class separates this speech from ACT.
static M0B_COLD int32_t m0bSansField(const Instance* inst, int32_t var) {
    if (var < 0) return -1;
    RValue v = IntRValueHashMap_get(&inst->selfVars, var);
    if (v.type == RVALUE_INT32) return v.int32;
    if (v.type != RVALUE_REAL) return -1;
    double real = v.real;
    if (!(real >= 0.0 && real <= INT32_MAX)) return -1;
    int32_t n = (int32_t) real;
    return real == n ? n : -1;
}

// The variables the links are read by, by their one self entry in the data (m0bRuleScoped's rule, as m0bhWriterVars
// finds the damage writer's; never the VM's name map, which keeps a name's first entry of any scope), from the run's
// table (m0bKnow names them), looked up once per data file; -1: none, -2: more than one.
enum { M0B_SANS_V_CON, M0B_SANS_V_WRITER, M0B_SANS_V_BLCON, M0B_SANS_V_PARENT, M0B_SANS_V_COUNT };
static const char* const m0bSansNames[M0B_SANS_V_COUNT] = { "con", "writer", "blcon", "parent" };
static M0B_COLD const int32_t* m0bSansVars(const M0b* m, const Runner* runner) {
    static const DataWin* cachedFor;
    static int32_t ids[M0B_SANS_V_COUNT];
    const DataWin* dw = runner->dataWin;
    if (dw == cachedFor) return ids;
    M0bVarRows rows = m0bVarRows(dw);
    for (uint32_t n = 0; M0B_SANS_V_COUNT > n; n++) {
        int32_t found = -1;
        uint32_t entries = 0;
        bool named = false;
        const M0bVarKnown* known = m0bRuleVarAt(m->known, m->knownCount, m0bSansNames[n]);
        if (known != nullptr) {
            entries = known->entries[1]; // the instance scope's
            found = known->found[1];
            named = known->named != 0;
        } else {
            named = m0bRuleVarFind(&rows, m0bSansNames[n], INSTANCE_SELF, &entries, &found);
        }
        ids[n] = m0bRuleScoped(entries, found, named, -1);
    }
    cachedFor = dw;
    return ids;
}

// hmget_ts stores the map back into its argument: it reads a local copy, so the runner's map is not written.
static M0B_COLD const Instance* m0bSansLive(const Runner* runner, int key, int32_t object) {
    __typeof__(*runner->instancesById)* byId = runner->instancesById;
    if (key < INSTANCE_ID_BASE || byId == nullptr) return nullptr;
    ptrdiff_t at;
    const Instance* inst = hmget_ts(byId, key, at);
    return m0bLive(inst) && inst->objectIndex == object && inst->instanceId == (uint32_t) key ? inst : nullptr;
}

// The balloon's own Step ends it once its parent is gone, and its Step runs before the controller's and the writer's
// (Step goes object by object, ascending). A page ending the text lets the writer's Step end the writer after the
// balloon's Step found it, while the controller's Step, before the writer's, still waits in con 3/11: the balloon then
// draws once more, empty, where it was, and the next Step ends it before the controller moves on. Only that draw has
// a balloon of these links drawing without its writer: the writer's ID names no live instance (IDs are never reused).
static M0B_COLD bool m0bSansWriterEnded(const Runner* runner, int32_t key) {
    __typeof__(*runner->instancesById)* byId = runner->instancesById;
    if (key < INSTANCE_ID_BASE || byId == nullptr) return false;
    ptrdiff_t at;
    return !m0bLive(hmget_ts(byId, key, at));
}

static M0B_COLD bool m0bSansLinked(const M0b* m, const VMContext* vm, const Instance* emit) {
    int32_t creator = m0bSansField(emit, vm->creatorVarID);
    const Instance* sans = m0bSansLive(vm->runner, creator, M0B_SANS_CONTROLLER);
    if (sans == nullptr) return false;
    const int32_t* var = m0bSansVars(m, vm->runner);
    int32_t con = m0bSansField(sans, var[M0B_SANS_V_CON]);
    if (con != 3 && con != 11) return false;
    int32_t writerID = m0bSansField(sans, var[M0B_SANS_V_WRITER]);
    int32_t balloonID = m0bSansField(sans, var[M0B_SANS_V_BLCON]);
    if (emit->instanceId != (uint32_t) (emit->objectIndex == M0B_SANS_WRITER ? writerID : balloonID)) return false;
    const Instance* balloon = m0bSansLive(vm->runner, balloonID, M0B_SANS_BALLOON);
    const Instance* writer = m0bSansLive(vm->runner, writerID, M0B_SANS_WRITER);
    if (writer == nullptr)
        return emit == balloon && balloon->creatorObject == M0B_SANS_CONTROLLER + 1u &&
               m0bSansField(balloon, var[M0B_SANS_V_PARENT]) == writerID && m0bSansWriterEnded(vm->runner, writerID);
    return balloon != nullptr && emit == (emit->objectIndex == M0B_SANS_WRITER ? writer : balloon) &&
           balloon->creatorObject == M0B_SANS_CONTROLLER + 1u && writer->creatorObject == M0B_SANS_CONTROLLER + 1u &&
           m0bSansField(emit == writer ? balloon : writer, vm->creatorVarID) == creator &&
           m0bSansField(balloon, var[M0B_SANS_V_PARENT]) == writerID;
}

// A use of the body attachment's placement, not a change to either instance's creation site or policy.
// `own`: the site m0bSiteOf kept, here the instance's own object (m0bDrawnAs asks only then).
static M0B_COLD uint16_t m0bSansSpeechDraw(M0b* m, const VMContext* vm, const Instance* inst, uint16_t own) {
    if (m0bh.mode == M0BH_REPLAY)
        return m0bDrawnKept == COMPOSE_SITE_UNKNOWN ? own : (uint16_t) m0bDrawnKept;
    if (!m->composed || m->battle.room != 306 || m->battle.group != 95 ||
        m->frame.observerCount != 0 || m->excOn || vm->currentEventType != EVENT_DRAW)
        return own;

    uint32_t answer = own;
    if (m0bSansLinked(m, vm, inst)) {
        const ComposeFrame* frame = &m->frame;
        uint32_t alias = Compose_siteObject(m->decl, own, M0B_SANS_BODY);
        if (alias != own && !Compose_lingers(frame->interval, alias) &&
            Compose_isHazard(frame->interval, own) == Compose_isHazard(frame->interval, alias)) {
            ComposeSite body = { .object = M0B_SANS_BODY, .event = COMPOSE_EVENT_DRAW, .call = COMPOSE_CALL_SPRITE, .asset = -1 };
            ComposeSite speech = { .object = (uint16_t) alias, .event = COMPOSE_EVENT_DRAW,
                                   .call = own == M0B_SANS_WRITER ? COMPOSE_CALL_TEXT : COMPOSE_CALL_SPRITE, .asset = -1 };
            uint32_t bodyFlags, speechFlags;
            uint32_t place = Compose_specPlace(frame, &speech, nullptr, &speechFlags);
            if (place < frame->placementCount && place == Compose_specPlace(frame, &body, nullptr, &bodyFlags) &&
                (speechFlags & ~(COMPOSE_PLACE_OBJWIDE | COMPOSE_PLACE_OFFERS)) == COMPOSE_PLACE_KEYWIDE) {
                const ComposePlacement* p = &frame->placements[place];
                const ComposePiece* piece = &frame->pieces[p->first];
                if (p->count == 1 && p->flags == 0 && piece->panel == COMPOSE_PANEL_TOP &&
                    piece->op == COMPOSE_OP_TRANSLATE && (piece->flags & ~COMPOSE_PIECE_UNCULLED) == 0 &&
                    piece->alpha == 255)
                    answer = alias;
            }
        }
    }
    // A held replay uses the answer of this original call, including an explicit stock answer for ACT.
    m0bDrawnLast = answer;
    return (uint16_t) answer;
}

// The pack's GLOBAL and VAR names, every scene's and stage's (a pack Compose_openPack took: compose_pack.h, the
// directory's blobs, each a ComposePackScene with its probes after it), with the control layer's array a control
// press reads (m0bPress) and the damage writer's variables (m0bhWriterVars): each name once, sorted, and what the
// data's rows give it (m0bRuleVarKnow), in one pass over the rows at the run's first Step. An admission then takes
// its probes' variables from here (m0bLook), a same-room change of group too. With compose_m0b_trace on, every name
// is also looked up by every row (m0bRuleVarFind), and the line says how many differ.
static M0B_CODE void m0bKnow(M0b* m, const DataWin* dw) {
    m->knownTried = true;
    m->swarm[0] = m->swarm[1] = -1;
    for (uint32_t k = 0; dw != nullptr && dw->objt.count > k && COMPOSE_MAX_OBJECTS > k && 0 > m->swarm[1]; k++) {
        const char* name = dw->objt.objects[k].name;
        if (name != nullptr && (strcmp(name, "obj_whtpxlgrav") == 0 || strcmp(name, "obj_blkpxltall") == 0))
            m->swarm[0 > m->swarm[0] ? 0 : 1] = (int32_t) k;
    }
    if (m->decl == nullptr || m->pack == nullptr || dw == nullptr) return;
    uint32_t t0 = (uint32_t) svcGetSystemTick();
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    const ComposePackDir* dir = ComposePack_directory(h);
    uint32_t most = M0BH_W_VARS + M0B_SANS_V_COUNT + 1u;
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        if (dir[i].size != 0) most += ((const ComposePackScene*) (const void*) (m->pack + dir[i].offset))->probeCount;
    }
    const char** names = (const char**) malloc(most * sizeof(*names));
    if (names == nullptr) {
        logInfo("m0b: no room for the pack's %u variable names: each admission reads the data's every variable\n", (unsigned) most);
        return;
    }
    uint32_t n = 0;
    names[n++] = "control_pressed";
    for (uint32_t k = 0; M0BH_W_VARS > k; k++) names[n++] = m0bhWriterNames[k];
    for (uint32_t k = 0; M0B_SANS_V_COUNT > k; k++) names[n++] = m0bSansNames[k];
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        if (dir[i].size == 0) continue;
        const ComposePackScene* s = (const ComposePackScene*) (const void*) (m->pack + dir[i].offset);
        const ComposePackProbe* p = (const ComposePackProbe*) (const void*) (s + 1);
        for (uint32_t j = 0; s->probeCount > j; j++) {
            if ((p[j].kind == COMPOSE_PROBE_GLOBAL || p[j].kind == COMPOSE_PROBE_VAR) && memchr(p[j].name, 0, sizeof(p[j].name)) != nullptr)
                names[n++] = p[j].name;
        }
    }
    uint32_t probes = n - (M0BH_W_VARS + M0B_SANS_V_COUNT + 1u);
    n = m0bRuleVarSort(names, n);
    M0bVarKnown* known = (M0bVarKnown*) malloc(n * sizeof(*known));
    for (uint32_t i = 0; known != nullptr && n > i; i++) known[i].name = names[i];
    free(names);
    M0bVarRows rows = m0bVarRows(dw);
    if (known == nullptr || !m0bRuleVarKnow(&rows, known, n, INSTANCE_GLOBAL, INSTANCE_SELF)) {
        free(known);
        logInfo("m0b: no room for the pack's %u variable names' table: each admission reads the data's every variable\n", (unsigned) n);
        return;
    }
    for (uint32_t i = 0; n > i; i++) known[i].builtin = VMBuiltins_resolveBuiltinVarId(known[i].name);
    m->known = known;
    m->knownCount = n;
    uint32_t ticks = (uint32_t) svcGetSystemTick() - t0;
    logInfo("m0b: the pack's %u GLOBAL and VAR probes name %u variables (with the control and damage writer ones), each looked up "
            "in one pass over the data's %u: %u bytes kept, %lu ticks (%lu us)\n",
            (unsigned) probes, (unsigned) n, (unsigned) rows.count, (unsigned) (n * sizeof(*known)), (unsigned long) ticks,
            (unsigned long) ((uint64_t) ticks * 1000000u / SYSCLOCK_ARM11));
    if (m0bTrace == 0) return;
    uint32_t differ = 0;
    for (uint32_t i = 0; n > i; i++) {
        for (uint32_t at = 0; 2u > at; at++) {
            uint32_t entries = 0;
            int32_t found = -1;
            bool named = m0bRuleVarFind(&rows, known[i].name, at == 0 ? INSTANCE_GLOBAL : INSTANCE_SELF, &entries, &found);
            if (named != (known[i].named != 0) || (entries > 0xFFFFu ? 0xFFFFu : entries) != known[i].entries[at] || found != known[i].found[at]) {
                differ++;
                logInfo("m0b: the table's row of %s (scope %u) differs from every row's: named %d/%d entries %u/%u id %d/%d\n", known[i].name,
                        (unsigned) at, (int) known[i].named, (int) named, (unsigned) known[i].entries[at], (unsigned) entries,
                        (int) known[i].found[at], (int) found);
            }
        }
    }
    logInfo("m0b: the table checked against every row: %u names in 2 scopes, %u differ\n", (unsigned) n, (unsigned) differ);
}

// The battle a frame's end is for, and its runner while that battle stands (the probes arm's may be a plain frame's).
static M0B_CODE bool m0bEndFor(M0b* m, Bs** split, Runner** runner) {
    Bs* bs = bsState.bs;
    Runner* r = nullptr;
    if (m0bPlain != nullptr && m->battle.split == m0bPlain) { // the probes arm's plain frames, or the draw path's (m0bDp)
        bs = m0bPlain;
        r = m0bRunner;
    } else if (bs != nullptr && bs == m->battle.split && bs->renderer != nullptr) {
        r = bs->renderer->runner;
    }
    *split = bs;
    *runner = r;
    return r != nullptr && r->dataWin != nullptr;
}

// The hold decision, over the end's samples; once for a frame the composer made. A hold is honoured when the frame's
// end is decided at the Step's link and its draws were kept (m0bhEngage, ctr_m0b_hold.inc): the pass runs no Step
// and draws the held frame. Any other hold ends the interval on the existing route, with a line.
static M0B_CODE void m0bEndDecide(M0b* m) {
    Bs* bs;
    Runner* runner;
    bool stands = m0bEndFor(m, &bs, &runner);
    m->endWaits = false;
    ComposeLatch next;
    if (m0bMode == M0B_PROBES) { // the arm's own frame end: nothing is drawn by an answer
        // A hold is said; with compose_m0b_hold it is honoured as in the other modes, and the latch stays the held one.
        if (stands && m0bpEnd(m, bs, runner, &next) == COMPOSE_END_HOLD && m0bhOn != 0 && m0bhEngage(m, runner, &next)) m->latch = next;
        return;
    }
    uint32_t hold = CtrM0b_phaseLateEnd(&m->frame, &m->probes, &next);
    m->latch = next;
    m0baDecided(m, hold, &next);
    if (bs != nullptr && bs == m->battle.split && m->composed && (bs->place.bottomDy != m->place.bottomDy || CtrBattlesplit_seam() != m->seam))
        logInfo("m0b: room %d group %d frame %u: the existing route moved the lift from %d to %d (seam %d to %d) after the frame was composed (%s) (game frame %d; M0B_LIFT_MOVED)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (int) -m->place.bottomDy, (int) -bs->place.bottomDy,
                (int) m->seam, (int) CtrBattlesplit_seam(),
                m0bRuleEntryLiftWhy(m0bRuleEntryLift(m->place.entry, -m->place.bottomDy, m->seam, bs->spare14[1], -bs->place.bottomDy, CtrBattlesplit_seam())),
                (int) m0bGameFrame());
    if (hold == COMPOSE_END_HOLD && !m0bhEngage(m, runner, &next))
        m0bEndInterval(m, "frame hold refused");
}

// The frame's end, in two places of the loop's pass. Here, the chain's link: after the coming Step's input is taken
// and before the Step, every probe is read as it is after the Draw (a hold's expect and a press's `when` are
// predicates over them), while the battle the frame was made for stands. An interval with no PRESS decides here. One
// with a PRESS waits for the Step's Begin Step (CtrM0b_afterBeginStep), where the press is known; nothing between the
// two reads or writes the frame's samples. An end still waiting at the next one, or at a leave, never saw that Begin
// Step: its presses have no provider.
static M0B_CODE void m0bEnd(void) {
    M0b* m = m0bState;
    if (m == nullptr) return;
    if (m->endWaits) {
        m0bPress(m, nullptr);
        m0bEndDecide(m);
    }
    if (!m->pendingEnd) return;
    m->pendingEnd = false;
    Bs* bs;
    Runner* runner;
    bool stands = m0bEndFor(m, &bs, &runner);
    if (stands) m0bSample(m, bs, runner, true);
    if (stands && m->presses != 0) m->endWaits = true;
    else m0bEndDecide(m);
}

#ifdef CTRPORT_PLAY_ADMISSION
_Static_assert(CTR_PLAY_SPLIT == 1 && CTR_PLAY_ORIGINAL == 0, "m0bRulePlayRuns takes SPLIT as 1");
void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));
static M0B_CODE Bs* m0bStepBs(Runner* runner); // the Step's battle state where no Bs is up (after m0bDpDoor)
static M0B_CODE bool m0bStepReady(Runner* runner, int32_t group); // this frame's Split draw before the first admission
static uint32_t m0bPlayAsked; // the last ask, outcome, phase, room and group said (a line when any changes)
// Phase is stored plus one so zero-initialisation also reports the first Step. Room and group key the line by encounter
// identity: a new fight with the same ask, outcome and phase still says its first Step.
static int32_t m0bPlaySaid, m0bPlayPhasePlusOne, m0bPlayRoom, m0bPlayGroup;
CtrFlightDecline CtrPlay_entrySettings(int32_t* hinge) {
    *hinge = CtrBattlesplit_hingeRows();
    int32_t preset = CtrBattlesplit_layout18();
    if (preset == CTR_BATTLE_LAYOUT_C) return CTR_FLIGHT_LEGACY_C;
    if (preset != CTR_BATTLE_LAYOUT_A) return CTR_FLIGHT_ORIGINAL;
    if (m0bMode != M0B_PLACED) return CTR_FLIGHT_MODE_OFF;
    // Backend 1 can only replay the legacy band and lift. A flight has a
    // separate actor plane and a top continuation through the hinge.
    if (m0bBackendAsked != 2 || &CtrPlace_emitter == nullptr) return CTR_FLIGHT_NO_BACKEND;
    return CTR_FLIGHT_ENTERS;
}
// The play an admission is planned with (ctr_m0b_rule.h, m0bRulePlayPlan): the scene's number at the admission's key
// when the engine's table knows it for this fight and hinge, else 0. Nothing is asked of the engine here.
static M0B_CODE uint32_t m0bPlayPlan(M0b* m, Bs* bs, const ComposeIntervalKey* key) {
    bool placed = m0bMode == M0B_PLACED && m->decl != nullptr;
    bool split = bs->layout == CTR_BATTLE_LAYOUT_A;
    uint32_t scene = placed && split ? Compose_scenePlay(m->decl, key) : 0;
    if (scene == 0 || !CtrPlay_flightAllowed(bs->renderer->runner, scene)) return 0; // probes have no renderer
    int32_t hinge = CtrBattlesplit_hingeRows();
    // A room's own scene (BS_ROOM_SCENE) is the table's group -1, as the composer's key has it (m0bAdmit).
    bool known = m0bRulePlayKnown(&CtrPlay_catalog, scene, bs->room, bs->group == BS_ROOM_SCENE ? -1 : bs->group, hinge);
    uint32_t play = m0bRulePlayPlan(placed, split, scene, known);
    if (scene != 0 && !m->quietFlightAdmission)
        logInfo("m0bplay: room %d group %d stage %u: the admission plans %08x (the pack's scene %08x, hinge %d: %s)\n",
                (int) bs->room, (int) bs->group, (unsigned) key->stage, (unsigned) play, (unsigned) scene, (int) hinge,
                known ? "the engine's table has it" : "not in the engine's table for this fight");
    return play;
}
// A fight's play after its composed interval is lost: the interval
// with a play ends before the fight does (M0B_FRAME_REFUSED, M0B_BACKEND_REFUSED, M0B_SITE_UNKNOWN, M0B_HOLD_DROPPED, a
// refused admission of a later stage), not by the engine's veto (M0B_PLAY_VETO). A fight keeps the setting it had at
// entry, so its play is latched (m0bRulePlayLatch: every later Step asks it), its frames go the existing route, and the
// admission is asked again at the frame's draw (m0bPlayRetry, m0bRulePlayRetry) until one composes and the composed
// picture comes back. Both are unexpected faults: each loss is named (M0B_PLAY_LOST) and each retry (M0B_PLAY_RETRY),
// the first eight of each a fight, a retry after those with every line of its admission held back (m0bLogQuiet), and
// all are counted. The fight's counts and its retries' cost are said when it ends.
typedef struct {
    M0bBattle battle;   // the fight the counts are for
    bool composed;      // the Step before ran a composed interval (and the engine did not veto it)
    uint32_t latched;   // the fight's play (m0bRulePlayLatch), 0 for PC's
    uint32_t held;      // composed Steps since the last admission that composed (m0bRulePlaySince)
    uint32_t since;     // the retries' clock: frames since the loss (m0bRulePlayRetry)
    uint32_t lost;      // composed intervals with a play lost before the fight ended
    uint32_t after;     // Steps after a loss with no composed interval (each ran the latched play, or PC's after a veto)
    uint32_t retries, regained, quiet; // admissions asked again, those that composed, those whose lines were held back
    bool retried;       // the frame before's retry composed: the next Step runs its interval, or finds it lost
    uint32_t retryLost; // retries that composed and were lost again before a Step ran them (m0bRulePlayLost)
    int32_t retryAt;    // the game frame of the last retry that composed
    uint32_t endsQuiet; // backend refusals that ended an interval with their line held back (a quiet readmission)
    uint32_t ticksMax, ticksQuietMax; // a retry's cost (svcGetSystemTick), the most, and the most of a quiet one
    uint64_t ticks;     // and all of them
    int32_t firstLost;  // the game frame of the first loss
#ifdef CTRPORT_PLAY_TEST
    uint32_t loseAt;    // compose_m0b_playlose's count of the interval's composed frames
#endif
} M0bPlayFight;
static M0bPlayFight m0bPlayFight;
#ifdef CTRPORT_PLAY_TEST
// The lab knob, a CTRPORT_PLAY_TEST build only (never a release or a default build), off (0) by default:
// compose_m0b_playlose = K above 0 ends a composed interval with a play at every K-th composed frame of the fight, as
// M0B_FRAME_REFUSED ends one, and the retries compose again; K below 0 ends it once, at the -K-th, and refuses every
// retry (the composer is told the panels are lent, COMPOSE_REFUSE_LOAN: M0B_PLAY_LOANS, at this file's head).
static M0B_CODE bool m0bPlayIni(const char* line) {
    int p;
    if (sscanf(line, " compose_m0b_playlose = %d", &p) != 1) return false;
    m0bPlayLoseAt = p;
    return true;
}
#endif
static M0B_CODE uint32_t m0bPlayUs(uint64_t ticks) {
    return (uint32_t) (ticks * 1000000u / SYSCLOCK_ARM11);
}
// A retry that composed and that no Step has run yet (`retried`) when the fight ends (the next fight's first Step, the
// leave, the run's exit): its interval still standing is ended by the fight's end, not lost, and its
// callers say so first (m0bPlayStands); one its own draw has ended is a loss, as the next Step would have found it
// (m0bRulePlayLost), at its retry's frame.
// The fight's end: its losses and retries, each count named after it (fallscan takes the count past the first lines said).
static M0B_CODE void m0bPlayFightEnd(M0bPlayFight* f) {
    if (m0bRulePlayLost(false, f->retried, false, f->latched)) {
        if (f->lost == 0) f->firstLost = f->retryAt;
        f->lost++;
        f->retryLost++;
    }
    if (f->lost != 0 || f->endsQuiet != 0)
        logInfo("m0bplay: room %d group %d: the fight ends: %u composed play intervals lost before it did%s (the first at game "
                "frame %d), %u Steps after a loss with no composed interval, the play %08x latched at the end; %u retries%s "
                "(%u composed, %u of them lost again before a Step ran them, %u with their lines held back): a retry's cost "
                "at most %lu us (%lu us held back), %lu us in all; %u interval ends with their refusal lines held back\n",
                (int) f->battle.room, (int) f->battle.group, (unsigned) f->lost, f->lost != 0 ? " (M0B_PLAY_LOST)" : "", (int) f->firstLost, (unsigned) f->after,
                (unsigned) f->latched, (unsigned) f->retries, f->retries != 0 ? " (M0B_PLAY_RETRY)" : "", (unsigned) f->regained,
                (unsigned) f->retryLost, (unsigned) f->quiet, (unsigned long) m0bPlayUs(f->ticksMax),
                (unsigned long) m0bPlayUs(f->ticksQuietMax), (unsigned long) m0bPlayUs(f->ticks), (unsigned) f->endsQuiet);
    memset(f, 0, sizeof(*f));
}
// Before the fight's end: a retry's interval that still stands (the adapter's admission composed) is not a loss.
static M0B_CODE void m0bPlayStands(M0bPlayFight* f, const M0b* m) {
    if (m != nullptr && m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED) f->retried = false;
}
#ifdef CTRPORT_PLAY_TEST
// The lab knob's end of a composed interval (compose_m0b_playlose), at the frame's draw where M0B_FRAME_REFUSED's is.
static M0B_CODE bool m0bPlayLose(M0b* m) {
    if (m0bPlayLoseAt == 0 || m->admission.play == 0) return false;
    uint32_t at = ++m0bPlayFight.loseAt;
    if (0 < m0bPlayLoseAt ? at % (uint32_t) m0bPlayLoseAt != 0 : at != (uint32_t) -m0bPlayLoseAt) return false;
    logInfo("m0bplay: room %d group %d frame %u: the lab knob compose_m0b_playlose = %d ends the interval at its draw\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (int) m0bPlayLoseAt);
    return true;
}
#endif
// The admission asked again at a lost interval's frame (m0bRulePlayRetry), before the frame's kind is decided: one that
// composes draws this frame. The admission is m0bAdmit's own, with its lines held back after the fight's eighth retry.
// A retry that composes is an admission only: the next Step runs its interval, or finds it lost (m0bRulePlayLost: the
// frame's own draw can end it, as an unprovable ghost-plane piece does).
static M0B_CODE void m0bPlayRetry(M0b* m, Bs* bs, Runner* runner) {
    M0bPlayFight* f = &m0bPlayFight;
    bool composed = m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED;
    if (f->latched == 0 || composed) return;
    uint32_t since = f->since++;
    if (!m0bRulePlayRetry(f->latched, composed, since)) return;
    bool quiet = f->retries >= 8u;
    uint32_t t0 = (uint32_t) svcGetSystemTick();
    m0bLogQuiet = quiet;
#ifdef CTRPORT_PLAY_TEST
    m0bPlayRetrying = 1;
#endif
    m0bAdmit(m, bs, runner);
#ifdef CTRPORT_PLAY_TEST
    m0bPlayRetrying = 0;
#endif
    m0bLogQuiet = 0;
    uint32_t ticks = (uint32_t) svcGetSystemTick() - t0;
    bool again = m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED;
    if (!quiet)
        logInfo("m0bplay: room %d group %d: the admission asked again %u frames after the loss, the play %08x latched: %s (route %d "
                "reason %d detail %u), %lu us (game frame %d; M0B_PLAY_RETRY)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) since, (unsigned) f->latched,
                again ? "composed at the admission (the next Step runs it or finds it lost)" : "not composed, the frame goes the existing route",
                (int) m->admission.route, (int) m->admission.reason, (unsigned) m->admission.detail,
                (unsigned long) m0bPlayUs(ticks), (int) m0bGameFrame());
    f->retries++;
    f->quiet += quiet;
    f->regained += again;
    f->retried = again;
    if (again) f->retryAt = m0bGameFrame();
    f->ticks += ticks;
    if (ticks > f->ticksMax) f->ticksMax = ticks;
    if (quiet && ticks > f->ticksQuietMax) f->ticksQuietMax = ticks;
    if (again) f->held = 0;
}
// The fight's entry admission (m0bRuleEntryAsk: a fight with play changes keeps the setting it had
// at fight entry), made before the fight's first Step, so that this Step asks the admission's play and the frame's draw
// keeps the admission (m0bRuleEntryHeld, m0bViews). Made at the draw, after a Step on PC's words, its frame was left to
// the existing route (M0B_FRAME_PLAY, at game frame 35).
static M0B_CODE void m0bPlayEntry(M0b* m, Bs* bs, Runner* runner) {
    if (!m->spritesTried) m0bSprites(m, runner);
    m->stage = 0;
    m0bAdmit(m, bs, runner);
    m->entryAsked = true;
    logInfo("m0bplay: room %d group %d: the fight's entry admitted before its first Step: %s (game frame %d; M0B_PLAY_ENTRY)\n",
            (int) bs->room, (int) bs->group,
            m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED ? "composed" : "not composed", (int) runner->frameCount);
}
// The play change this Step runs (ctr_m0b_rule.h, m0bRulePlayAsk): asked of the engine once a Step, before the Step,
// with the hinge rows the Split is drawn for: the fight's latched play, else the play its composed interval was
// admitted with, else 0.
static M0B_CODE void m0bPlayStep(Runner* runner) {
    M0b* m = m0bState;
    Bs* bs = bsState.bs;
    if (bs == nullptr && m0bMode == M0B_PLACED) bs = m0bStepBs(runner);
    else if (bs != nullptr && bs->layout == CTR_BATTLE_LAYOUT_A && bs->room == runner->currentRoomIndex && !m0bStepReady(runner, bs->group))
        bs = nullptr; // a retained Bs (R307's room scene, an entry's): the same readiness as the stand-in's
    bool split = bs != nullptr && bs->layout == CTR_BATTLE_LAYOUT_A && bs->room == runner->currentRoomIndex;
    M0bPlayFight* f = &m0bPlayFight;
    // The first Original Step still closes the previous fight and restores its code.
    if (!split && f->battle.layout == -1 && m0bPlayRoom == runner->currentRoomIndex &&
        m0bPlayGroup == (bs != nullptr ? bs->group : -1) && (m == nullptr || m->playRunning == 0) &&
        CtrPlay_originalRoomSettled(runner)) return;
    bool placed = m0bMode == M0B_PLACED && m != nullptr && m->decl != nullptr;
    M0bBattle now = { bs, split ? bs->room : -1, split ? bs->group : -1, split ? bs->layout : -1, m0bSplitGen(bs) };
    if (!split || !m0bRuleSameBattle(&f->battle, &now, bs->frames)) { // a new fight: nothing of the last one's
        m0bPlayStands(f, m);
        m0bPlayFightEnd(f);
        f->battle = now;
    }
    if (m != nullptr && m->packTried && m->decl == nullptr) CtrPlay_declineFlight(runner, CTR_FLIGHT_PACK_LOST);
    // The adapter's state could not be allocated (m0bGet): no admission can come, so say it now rather than at a birth
    // the fight may never reach.
    if (m == nullptr && m0bStateLost) CtrPlay_declineFlight(runner, CTR_FLIGHT_NO_STATE);
    int32_t hinge = CtrBattlesplit_hingeRows();
    if (placed && split && bs->frames == 0) { // a battle state not yet drawn: the fight's entry may be admitted here
        const CtrPlayFight* fight = CtrPlay_entryFight(runner);
        bool places = fight != nullptr && fight->flight->placementCount != 0;
        if (m0bRuleEntryAsk(placed, split, m0bRulePlayFight(&CtrPlay_catalog, bs->room, bs->group, hinge), places, bs->frames,
                            m0bRuleEntryHeld(m->entryAsked, &m->battle, &now, bs->frames)))
            m0bPlayEntry(m, bs, runner);
    }
    bool here = placed && split && m->asked &&
                (m0bRuleSameBattle(&m->battle, &now, bs->frames) || m0bRuleEntryHeld(m->entryAsked, &m->battle, &now, bs->frames));
    bool composed = here && m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED;
    // Lost (an interval of play 0 runs PC's words anyway): the one the Step before ran, or the frame before's retry's.
    if (m0bRulePlayLost(f->composed, f->retried, composed, f->latched)) {
        if (f->lost == 0) f->firstLost = m0bGameFrame();
        if (8u > f->lost)
            logInfo("m0bplay: room %d group %d: the composed interval with the play %08x ended before the fight did: the fight "
                    "keeps the play, its frames go the existing route until an admission composes again (game frame %d; M0B_PLAY_LOST)\n",
                    (int) now.room, (int) now.group, (unsigned) f->latched, (int) m0bGameFrame());
        f->lost++;
        f->retryLost += f->retried && !f->composed;
        f->since = m0bRulePlaySince(f->since, f->held);
        f->held = 0;
    }
    f->retried = false;
    uint32_t ask = m0bRulePlayAsk(placed, split, here, composed, composed ? m->admission.play : 0, f->latched);
    CtrPlayOutcome o = CtrPlay_onBattleFrame(runner, ask, hinge);
    if (o == CTR_PLAY_UNSAFE) {
        logInfo("m0bplay: play %08x hinge %d: UNSAFE: %s\n", (unsigned) ask, (int) hinge, CtrPlay_unsafeWhy());
        CtrMain_fatalScreen("Play: %s\n", CtrPlay_unsafeWhy());
    }
    uint32_t runs = m0bRulePlayRuns(ask, (int32_t) o);
    // The phase: 0 not a placed Split fight, 1 before its admission, 2 composed, 3 admitted but not composed.
    int32_t phase = !(placed && split) ? 0 : !here ? 1 : composed ? 2 : 3;
    int32_t room = runner->currentRoomIndex, group = bs != nullptr ? bs->group : -1;
    CtrFlightEncounter* flight = CtrPlay_flight(runner);
    if ((ask != m0bPlayAsked || (int32_t) o != m0bPlaySaid || phase + 1 != m0bPlayPhasePlusOne || room != m0bPlayRoom ||
         group != m0bPlayGroup || (flight && flight->rendererPhaseChanges == 0)) &&
        (!flight || CtrFlight_logFallback(++flight->rendererPhaseChanges)))
        logInfo("m0bplay: room %d group %d game frame %d: asked %08x (%s), hinge %d: %s, the engine runs %08x\n",
                (int) room, (int) group, (int) runner->frameCount, (unsigned) ask,
                phase == 0 ? "not a placed Split fight" : phase == 1 ? "before the admission" : phase == 2 ? "the composed interval's" : "an interval not composed",
                (int) hinge, o == CTR_PLAY_SPLIT ? "SPLIT" : "ORIGINAL", (unsigned) runs);
    m0bPlayAsked = ask;
    m0bPlaySaid = (int32_t) o;
    m0bPlayPhasePlusOne = phase + 1;
    if (f->lost != 0 && !composed) f->after++;
    f->composed = composed;
    f->held += composed;
    f->latched = placed && split ? m0bRulePlayLatch(f->latched, composed, composed ? m->admission.play : 0, runs) : 0;
    m0bPlayRoom = room;
    m0bPlayGroup = group;
    if (m != nullptr) {
        if (m0bRulePlayEnds(composed, composed ? m->admission.play : 0, runs)) {
            logInfo("m0bplay: room %d group %d: the engine runs %08x, not the interval's %08x: the interval ends, the existing route takes over (game frame %d; M0B_PLAY_VETO)\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) runs, (unsigned) m->admission.play, (int) m0bGameFrame());
            m0bEndInterval(m, "engine refused the interval's play");
            f->composed = false; // the engine's veto, not a loss
        }
        m->playRunning = runs;
    }
}
#define M0B_PLAY_STEP(runner) m0bPlayStep(runner)
#define M0B_PLAY_LEAVE() m0bPlayFightEnd(&m0bPlayFight)
#define M0B_PLAY_LATCHED() (m0bPlayFight.latched != 0) // the fight's play is latched (CtrM0b_leave keeps it over a loss)
#define M0B_PLAY_STANDS(m) m0bPlayStands(&m0bPlayFight, (m))
#define M0B_PLAY_RETRY(m, bs, runner) m0bPlayRetry(m, bs, runner)
#define M0B_PLAY_ENTRY_HELD(m, now, bs) m0bRuleEntryHeld((m)->entryAsked, &(m)->battle, (now), (bs)->frames)
#define M0B_PLAY_ENTRY_DRAWN(m) ((m)->entryAsked = false)
#else
#define M0B_PLAY_STEP(runner) ((void) 0) // the build has no play table: every plan's play is 0
#define M0B_PLAY_LEAVE() ((void) 0)
#define M0B_PLAY_LATCHED() false
#define M0B_PLAY_STANDS(m) ((void) 0)
#define M0B_PLAY_RETRY(m, bs, runner) ((void) 0)
#define M0B_PLAY_ENTRY_HELD(m, now, bs) false
#define M0B_PLAY_ENTRY_DRAWN(m) ((void) 0)
#endif
#ifdef CTRPORT_PLAY_TEST
#define M0B_PLAY_LOSE(m) m0bPlayLose(m)
#define M0B_PLAY_INI(line) m0bPlayIni(line)
#else
#define M0B_PLAY_LOSE(m) false
#define M0B_PLAY_INI(line) false
#endif
// The barrier break's Game screen Bottom move up (m0bR331Move, after the door), made before the play step that reads it.
#ifdef ENABLE_WAD16
static M0B_CODE void m0bR331Move(Runner* runner);
#define M0B_R331_MOVE(runner) m0bR331Move(runner)
#else
#define M0B_R331_MOVE(runner) ((void) 0)
#endif
static void m0bDpStep(Runner* runner); // the menu authority of an executed Step, before its collisions
#include "ctr_m0b_hphold.inc" // test_hp_hold, a playtest's (an empty file in every other build): no line here moves
#ifdef CTRPORT_ASG_ROLL
// The assembler alias keeps this from changing GCC's ordering of the retained Step bodies.
void CtrAsgRoll_step(Runner* runner); void CtrM0b_stepRoute(Runner* runner); // the second: hingetransit, file's end
#endif
bool CtrRenderer_m0bParsedSpriteTables(const Renderer* renderer);

// The early tables not kept: a slot the run made (a surface's sprite, the port's own items) was there at the Step, or
// came before the first use. The first admission makes them in its Draw and pays that time, as before the port: a
// correctness path for a run's own slots, unexpected only in a row that measures the run's first Split admission.
static M0B_CODE void m0bEarlyDropped(const DataWin* dw, const char* when) {
    logInfo("m0b: Split's early tables dropped, a sprite or texture slot the run made %s (%u texture items, %u sprites); the "
            "first admission makes them in its Draw, as before (game frame %d; M0B_TABLES_EARLY_DROPPED)\n",
            when, (unsigned) dw->tpag.count, (unsigned) dw->sprt.count, (int) m0bGameFrame());
}

// First stock use owns the live snapshot. Runtime slots only append or recycle, never shrink the counts back to
// the parsed lengths. If the tail has appeared, give the live map priority over both speculative allocations.
static M0B_CODE void m0bSprites(M0b* m, const Runner* runner) {
    const DataWin* dw = runner->dataWin;
    m->spritesTried = true;
    if (m->sprites != nullptr && !CtrRenderer_m0bParsedSpriteTables(runner->renderer)) {
        m0bEarlyDropped(dw, "came before the first use");
        free(m->sprites);
        free(m->nine);
        m->sprites = nullptr;
        m->nine = nullptr;
        m->spriteItems = 0;
        if (m->knownEarly) {
            free(m->known);
            m->known = nullptr;
            m->knownCount = 0;
            m->knownTried = false;
        }
    }
    m->knownEarly = false;
    if (m->sprites != nullptr || m0bBuildSprites(m, dw)) {
        m0bNapstaSprites(m, dw); // the sprite origins are live, even without a dynamic tail
    } else {
        logInfo("m0b: UNEXPECTED: Split's sprite table unavailable at first use (%u texture items, %u sprites); no sprite identity or nine-slice lookup "
                "(game frame %d; M0B_SPRITE_TABLE_UNAVAILABLE)\n", (unsigned) dw->tpag.count, (unsigned) dw->sprt.count, (int) m0bGameFrame());
    }
}

// One early try with Split chosen. The sprite map gets first use of memory, just as at admission when the pack
// was already open. The Step that opens the pack still initializes its own probe table in every mode.
static bool m0bBound;
static M0B_CODE void m0bBind(const Runner* runner) {
    M0b* m = m0bState;
    const DataWin* dw = runner->dataWin;
    if (m0bMode == 0 || m == nullptr || !m->packTried) return;
    if (m->decl != nullptr && (CtrBattlesplit_layout18() != CTR_BATTLE_LAYOUT_A || dw == nullptr)) return;
    m0bBound = true;
    if (m->decl == nullptr) return;
    const char* unmade = nullptr;
    if (!m->spritesTried) {
        if (!CtrRenderer_m0bParsedSpriteTables(runner->renderer)) {
            m0bEarlyDropped(dw, "was there at the Step");
            return;
        }
        if (!m0bBuildSprites(m, dw)) unmade = "the sprite map and nine-slice bits";
    }
    if (m->sprites != nullptr && !m->knownTried) {
        m0bKnow(m, dw);
        if (m->known != nullptr) m->knownEarly = !m->spritesTried;
        else {
            m->knownTried = false;
            unmade = "the probes' variables";
        }
    }
    if (unmade != nullptr)
        logInfo("m0b: UNEXPECTED: Split's tables tried at a Step, not made: %s (the data's %u texture items, %u sprites); the first admission "
                "tries again, as before (game frame %d; M0B_TABLES_EARLY_UNMADE)\n",
                unmade, (unsigned) dw->tpag.count, (unsigned) dw->sprt.count, (int) m0bGameFrame());
}
M0B_CODE void CtrM0b_step(Runner* runner) {
#ifdef CTRPORT_DRAWPATH
    m0bhUnanswered(); // the frame before's held pass, if the display queue never answered it
#endif
    m0bRunner = runner;
#if defined(CTRPORT_HGSKIP)
    if (__builtin_expect(m0bHgSkipOn != 0 && !m0bHgsBound, 0)) m0bHgsBindStep(runner);
#endif
    M0B_DUAL_STEP(runner);
    if (m0bLift != 0 || m0bMode == M0B_PROBES) m0bfStep();
    // The pack is opened at the first Step of a run that asks for the composer, not at its first battle: every
    // instance made from then on is asked its site object (CtrM0b_instanceCreated).
    if (m0bMode != 0 && (m0bState == nullptr || !m0bState->packTried)) {
        M0b* m = m0bGet();
        if (m != nullptr && !m->packTried) m0bOpen(m);
        if (m != nullptr && !m->knownTried && m->decl != nullptr) m0bKnow(m, runner->dataWin); // the probes' variables
    }
    if (!m0bBound) m0bBind(runner);
    m0bhInStep = true;
    m0bEnd();
    m0bhInStep = false;
    bool runs = m0bhStep(runner);
    if (__builtin_expect(m0bWatch >= 0 && m0bWatch != 65535, 0)) m0bSiteRunPass(runner, m0bWatch, !runs);
    if (runs) {
        M0B_R331_MOVE(runner);
        M0B_PLAY_STEP(runner); m0bDpStep(runner); // this Step's play and route, then its menu authority
    }
#ifdef COMPOSE_G45_RAIN
    if (__builtin_expect(g45RainPending || CtrM0b_g45RainWatch || g45RainKeptCount != 0, 0))
        m0bG45RainStep(runner, runs);
#endif
    if (!runs) return; // a held pass: no Step, and nothing of the chain under this link (ctr_m0b_hold.inc)
#ifdef M0B_GLOVE
    if (__builtin_expect(m0bGloveWatch, 0)) m0bGloveStep(m0bState, runner);
#endif
    M0B_WORDS_STEP(runner); // the Book clock advances only on a real Step
#ifdef CTRPORT_ASG_ROLL
    CtrM0b_stepRoute(runner);
#else
    Battletouch_step(runner);
#endif
}

// The runner's calls at a create and at an instance_change, while the pack scopes a row by an instance's creator
// (z_composestep.h; compose.h, "Who created an instance"). The creator is the object of the instance whose code runs
// at the create, as the engine's own instance_create takes it for the game's creator variable (vm->currentInstance);
// a change of object asks again with the creator the instance was given. The runner calls at every create (a call
// is all its text has); with no such row the call returns on its first test, and with one a create is asked only
// for an object such a row scopes. Any other create keeps its creator here
// (COMPOSE_CREATOR_KEPT, which is m0bRuleCreatorKept of m0bRuleCreator), so that a change into an
// object a row scopes can be asked with it.
_Static_assert(COMPOSE_CREATOR_OBJECTS == COMPOSE_MAX_OBJECTS, "z_composestep.h keeps a creator the composer can name");
static M0B_CODE void m0bSiteAsk(M0b* m, Instance* inst, uint32_t creator) {
    uint32_t object = (uint32_t) inst->objectIndex;
    uint32_t site = COMPOSE_MAX_OBJECTS > object ? Compose_siteObject(m->decl, object, creator) : object;
    inst->siteObject = (uint16_t) m0bRuleSiteKept(site, object);
    inst->creatorObject = (uint16_t) m0bRuleCreatorKept(creator);
    inst->siteAsked = 1;
    if (inst->siteObject == 0) return;
    m->siteGiven++;
    if (8u > m->siteLines) {
        m->siteLines++;
        logInfo("m0bs: instance %u of object %d, made by object %d: site object %u\n", (unsigned) inst->instanceId, (int) inst->objectIndex,
                creator == COMPOSE_NO_OBJECT ? -1 : (int) creator, (unsigned) inst->siteObject);
    }
}

M0B_CODE void CtrM0b_instanceCreated(Runner* runner, Instance* inst) {
#ifdef COMPOSE_ASR_STAR
    if (inst->objectIndex == COMPOSE_ASR_CHILD && CtrM0b_asrWatch) m0bAsrBirth(runner, inst);
#endif
    uint32_t object = (uint32_t) inst->objectIndex;
    if (object >= CtrM0b_createObjects) return; // no pack, or none of its rows scopes by a creator: every create's way out
    const VMContext* vm = runner->vmContext;
    const Instance* by = vm != nullptr ? vm->currentInstance : nullptr;
    if ((CtrM0b_createScoped[object >> 5] >> (object & 31u) & 1u) == 0) { // not asked: its creator is kept
        inst->creatorObject = COMPOSE_CREATOR_KEPT(by != nullptr && by != inst, by != nullptr ? by->objectIndex : -1);
        return;
    }
    M0b* m = m0bState;
    if (m == nullptr || m->decl == nullptr) return;
    m->siteAsks++;
    m0bSiteAsk(m, inst, m0bRuleCreator(by != nullptr && by != inst, by != nullptr ? by->objectIndex : -1));
}

M0B_CODE void CtrM0b_instanceChanged(Runner* runner, Instance* inst) {
#ifdef COMPOSE_ASR_STAR
    if (CtrM0b_asrWatch) m0bAsrChanged(inst);
#endif
    M0b* m = m0bState;
    (void) runner;
    if (m == nullptr || m->decl == nullptr || inst == nullptr) return;
    if (m->excOn) m0bExcDrop(m, inst); // a change of object is a new generation (the excursion contract)
    if (!m->creates) return;          // called for the excursion records alone
    uint32_t object = (uint32_t) inst->objectIndex;
    bool scoped = COMPOSE_MAX_OBJECTS > object && (m->scoped[object / 32u] >> (object % 32u) & 1u) != 0;
    if (!m0bRuleChangeAsks(inst->siteAsked != 0, scoped)) return; // neither its old answer nor its new object is a row's
    m->siteChanges++;
    m0bSiteAsk(m, inst, m0bRuleCreatorOf(inst->creatorObject));
}

// A take of a tracked-motion object's copy that does not happen (M0B_LINGER_TRACKED): counted, the first 8 said.
static M0B_CODE void m0bLingerTrackedSay(M0b* m, const Runner* runner, const Instance* inst, uint32_t site) {
    if (8u > m->lingerTracked++)
        logInfo("m0bl: room %d group %d: instance %u object %u: a tracked-motion object's copy is not taken "
                "(game frame %d; M0B_LINGER_TRACKED)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) inst->instanceId, (unsigned) site, (int) runner->frameCount);
}
// Lever X1: the pass's copies left in the order it draws them (m0bRuleCopyOrder), instead of a walk of the pool at
// every ask and every draw (m0bRuleCopyNext). Under the switch (m0bAsksWalk) the walks as before.
_Static_assert(COMPOSE_LINGER_MAX <= 255, "lingerOrder holds a slot and lingerOrders a count in a byte");
static M0B_CODE void m0bLingerOrder(M0b* m) {
    uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
    m->lingerOrders = (uint8_t) m0bRuleCopyOrder(m->pool.copy, m->lingerLeft, count, m->lingerOrder);
    m->lingerAt = 0;
}
// A take inside an armed pass (a Draw event that performs an Outside Room event) can append a copy and compact the
// slots: the copies left are ordered again (their bits in lingerLeft are kept by slot, as m0bRuleCopyNext reads them).
static inline void m0bLingerTaken(M0b* m) {
    if (m->lingerArmed && m0bAsksWalk == 0) m0bLingerOrder(m);
}
// Whether a copy the pass has not drawn goes before a drawable at `depth`: the deepest left decides (one compare). In
// its callers, CtrM0b_lingerDrawTo and CtrM0b_lingerFirst (.text_m0b), as m0bRuleCopyNext was.
static inline __attribute__((always_inline)) bool m0bLingerDue(const M0b* m, int32_t depth, bool tile, int32_t key) {
    if (__builtin_expect(m0bAsksWalk != 0, 0)) {
        uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
        return m0bRuleCopyNext(m->pool.copy, m->lingerLeft, count, depth, tile, key, false) >= 0;
    }
    return m->lingerOrders > m->lingerAt && m0bRuleCopyBefore(&m->pool.copy[m->lingerOrder[m->lingerAt]], depth, tile, key);
}
// The next copy the pass draws before that drawable (`flush`: at the pass's end, any), taken off the copies left; -1
// none. The slot m0bRuleCopyNext answers, by a step along the order.
static inline __attribute__((always_inline)) int32_t m0bLingerNext(M0b* m, int32_t depth, bool tile, int32_t key, bool flush) {
    int32_t s;
    if (__builtin_expect(m0bAsksWalk != 0, 0)) {
        uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
        s = m0bRuleCopyNext(m->pool.copy, m->lingerLeft, count, depth, tile, key, flush);
        if (0 > s) return -1;
    } else {
        if (!(flush ? m->lingerOrders > m->lingerAt : m0bLingerDue(m, depth, tile, key))) return -1;
        s = m->lingerOrder[m->lingerAt++];
    }
    m->lingerLeft[(uint32_t) s / 32u] &= ~(1u << ((uint32_t) s % 32u));
    return s;
}
#ifndef CTRPORT_M0B_T1 // a lab reader's helper: the release form reads no lab key ("Lab keys in a release")
// compose_m0b_fastrow's lever X1 bit (m0bAsksWalk), said at each reading so that a row's log names its arm.
static M0B_CODE void m0bAsksRow(int p, const char* from) {
    m0bAsksWalk = (p & 268435456) != 0 ? 1 : 0; // fastrow-bits: 268435456
    logInfo("m0b: fastrow %d: the copies' asks %s (%s)\n", p, m0bAsksWalk != 0 ? "walk the pool" : "in one compare", from);
}
#endif
// The runner's call at a destroy, while the admitted interval has an object that lingers (z_composestep.h): the take
// of a lingering copy, when the destroy is the instance's own in its Outside Room event (m0bRuleLinger). The snapshot
// is the instance as its default draw would draw it now, every member read from it: the position and image_angle of
// the Step before from the runner's saves beside xprevious (instance.h, Instance_savePrevious), and the depth of the
// slot it was last drawn in (m0bRuleLingerDepth), from the runner's draw list, whose entries keep the depth the last
// Draw pass drew them at until the next pass rebuilds it (drawRank is the instance's place in it at the last sort).
// Cold: nothing here runs for a scene with no such object.
_Static_assert(EVENT_OTHER == M0B_EVENT_OTHER && OTHER_OUTSIDE_ROOM == M0B_OUTSIDE_ROOM, "m0bRuleLinger's event numbers");
_Static_assert(EVENT_STEP == M0B_EVENT_STEP && STEP_NORMAL == M0B_STEP_NORMAL, "m0bRuleLinger's Step numbers");
// The instance whose event is running: under a `with` block in the event's code the runner's current instance is the
// block's, and the env stack's bottom frame keeps the one that ran before the first block
// (another object's Step `with (shot) instance_destroy()` is no destroy in the shot's own Step). A
// runner-dispatched event starts with an empty stack; an event nested inside another code's `with` (a Create from
// instance_create) answers that code's instance, so a destroy there is no instance's own.
static inline __attribute__((always_inline)) const Instance* m0bEventSelf(const VMContext* vm) {
    const Instance* self = vm->currentInstance;
    for (const EnvFrame* e = vm->envStack; e != nullptr; e = e->parent) self = e->savedInstance;
    return self;
}
#define M0B_LINGER_CODE __attribute__((noinline, section(".text_r16linger")))
static M0B_LINGER_CODE uint32_t m0bLingerEvent(const VMContext* vm, const Instance* inst, const ComposeInterval* interval) {
    // A Step destroy is a take only for an object whose lingering row says so (the pack's COMPOSE_EXTEND_LINGER_STEP,
    // "at_step": the landed shots), and an Alarm destroy only for one whose row has the stock law
    // (COMPOSE_EXTEND_LINGER_LAW: the sun bullets), each asked only then and with no count
    // (m0bRuleSiteOf, not m0bSiteOf).
    int32_t type = vm != nullptr ? vm->currentEventType : -1;
    bool known = inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    uint32_t site = known ? m0bRuleSiteOf(inst->siteObject, (uint32_t) inst->objectIndex) : 0u;
    bool steps = known && type == M0B_EVENT_STEP && Compose_lingersAtStep(interval, site);
    bool law = known && type == M0B_EVENT_ALARM && Compose_lingerLaw(interval, site);
    return m0bRuleLingerAny(vm != nullptr && vm->currentInstance == inst && m0bEventSelf(vm) == inst, type,
                            vm != nullptr ? vm->currentEventSubtype : -1, inst->visible, inst->spriteIndex, steps,
                            inst->y < 0, law);
}
_Static_assert(EVENT_ALARM == M0B_EVENT_ALARM, "m0bRuleLingerAny's Alarm number");

static M0B_LINGER_CODE void m0bLingerStepSnap(const VMContext* vm, ComposeLingerSnap* snap, const Instance* inst) {
    if (vm->currentEventType == M0B_EVENT_STEP) m0bRuleLingerAtStep(snap, inst->prevSaves);
    else if (vm->currentEventType == M0B_EVENT_ALARM) m0bRuleLingerAtAlarm(snap, inst->prevSaves);
}
#undef M0B_LINGER_CODE
M0B_CODE void CtrM0b_instanceDestroyed(Runner* runner, Instance* inst) {
    M0b* m = m0bState;
#ifdef COMPOSE_ASR_STAR
    if (inst->objectIndex == COMPOSE_ASR_CHILD && CtrM0b_asrWatch) m0bAsrDestroy(m, runner, inst);
#endif
#ifdef COMPOSE_LINGER_EXCURSION
    // The live record, before it goes: a copy of a tracked-motion object takes it over (Compose_lingerTakeExcursion).
    ComposeExcursion rec;
    uint32_t lifetime = 0;
    bool kept = m != nullptr && m->excOn && inst != nullptr && m0bExcOf(m, inst, &rec, &lifetime);
#endif
    if (m != nullptr && m->excOn && inst != nullptr) {
        // Its generation ends (the excursion contract): at once, or, from its own Draw event, once that event is done.
        const VMContext* by = runner != nullptr ? runner->vmContext : nullptr;
        if (by != nullptr && by->currentInstance == inst && by->currentEventType == EVENT_DRAW) m0bExcEnd(m, inst);
        else m0bExcDrop(m, inst);
    }
#ifdef M0B_GLOVE
    if (__builtin_expect(m0bGloveWatch, 0)) m0bGloveDestroyed(runner, inst);
#endif
    if (m == nullptr || !m->lingers) return; // an excursion or Omega may have armed the hook instead
    if (m == nullptr || !m->admitted || m->admission.interval == nullptr || runner == nullptr || inst == nullptr) return;
    const VMContext* vm = runner->vmContext;
#ifdef CTRPORT_PLAY_ADMISSION
    // The engine has already extended this shot. Its final removal must not start G80's old at_step copy.
    if (vm != nullptr && vm->currentEventType == EVENT_STEP && CtrPlay_flight(runner) && CtrPlay_shotExtended(runner, inst)) return;
#endif
    if (m->retireSkull && inst->objectIndex == M0B_RETIRE_SKULL) { m0bRetireDestroyed(m, runner, vm, inst); return; } // (G95's skull)
    m->lingerAsked++;
    uint32_t which = m0bLingerEvent(vm, inst, m->admission.interval);
    if (which == M0B_LINGER_ELSE) {
        m->lingerElse++;
        return;
    }
    bool known = inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    uint32_t site = known ? m0bSiteOf(m, inst) : COMPOSE_NO_OBJECT; // as its draws passed it
    if (!known || !Compose_lingers(m->admission.interval, site)) {
        m->lingerOther++;
        return;
    }
    if (which == M0B_LINGER_UNSEEN) {
        m->lingerUnseen++;
        return;
    }
    // A copy of a tracked-motion object (Compose_motionKind): with a composer that hands a copy the excursion record of
    // the instance it was (COMPOSE_LINGER_EXCURSION: the copy then samples it on each executed Step it is drawn in), the
    // take carries the record, and a take the composer refuses for want of one is M0B_LINGER_TRACKED. Without it the
    // copy would carry no excursion input, so the take is refused, counted and said (the instance leaves the picture as
    // the existing route has it).
    bool tracked = m0bRuleLingerTracked(m->excOn, COMPOSE_MAX_OBJECTS > site && (m->excTracked[site / 32u] >> (site % 32u) & 1u) != 0);
#ifndef COMPOSE_LINGER_EXCURSION
    if (tracked) {
        m0bLingerTrackedSay(m, runner, inst, site);
        return;
    }
#endif
    const Drawable* list = runner->cachedDrawables;
    ptrdiff_t count = arrlen(list), at = inst->drawRank;
    if (!(at >= 0 && count > at && list[at].type == DRAWABLE_INSTANCE && list[at].instance == inst)) {
        for (at = 0; count > at; at++) {
            if (list[at].type == DRAWABLE_INSTANCE && list[at].instance == inst) break;
        }
    }
    bool inList = count > at;
    ComposeLingerSnap snap;
    memset(&snap, 0, sizeof(snap));
    snap.x = inst->x;
    snap.y = inst->y;
    snap.xPrev = inst->xprevious;
    snap.yPrev = inst->yprevious;
    snap.xPrev2 = inst->xprevious2;
    snap.yPrev2 = inst->yprevious2;
    snap.image = inst->imageIndex;
    snap.imageStep = inst->imageSpeed;
    snap.angle = (float) inst->imageAngle;
    snap.anglePrev = inst->anglePrevious;
    snap.xscale = inst->imageXscale;
    snap.yscale = inst->imageYscale;
    snap.alpha = inst->imageAlpha;
    snap.blend = inst->imageBlend;
    snap.sprite = inst->spriteIndex;
    snap.depth = m0bRuleLingerDepth(inList, inList ? list[at].depth : 0, inst->depth);
    snap.instance = inst->instanceId;
    snap.object = (uint16_t) site;
    snap.landed = CtrM0b_landed(inst) ? 1 : 0;
    snap.deltas = inst->prevSaves;
    // (a take in its own Step, a row's "at_step": the snapshot after this Step's movement, as an Outside Room take has it)
    m0bLingerStepSnap(vm, &snap, inst);
    if (!inList) m->lingerNoSlot++;
    else if (snap.depth != inst->depth) m->lingerMoved++;
#ifdef COMPOSE_LINGER_EXCURSION
    // Outside Room runs inside Runner_step, before frameCount advances to the identity used by Draw.
    uint32_t step = (uint32_t) runner->frameCount + 1u;
    int32_t slot = tracked ? Compose_lingerTakeExcursion(&m->pool, m->admission.interval, &snap, kept ? &rec : nullptr, lifetime, step)
                           : Compose_lingerTakeAny(&m->pool, m->admission.interval, &snap);
    if (slot == COMPOSE_LINGER_NO_EXCURSION) m0bLingerTrackedSay(m, runner, inst, site);
    uint32_t by = m0bLingerTakeBucket(slot);
    if (by >= -COMPOSE_LINGER_NO_EXCURSION && m->lingerBy[by] == 0)
        logInfo("m0bl: room %d group %d Step %u: instance %u object %u take %s (%d)\n", (int) m->battle.room,
                (int) m->battle.group, (unsigned) step, (unsigned) snap.instance, (unsigned) snap.object,
                m0bLingerTakeName(by), (int) slot);
#else
    int32_t slot = Compose_lingerTakeAny(&m->pool, m->admission.interval, &snap); // (an Alarm snapshot too: risercut)
    uint32_t by = slot >= 0 ? 0u : slot == COMPOSE_LINGER_NOT ? 1u : slot == COMPOSE_LINGER_STILL ? 2u : 3u;
#endif
    // A take inside a pass (a Draw event that performs an Outside Room event) can move slots: the pass's copies left
    // are ordered again (lever X1).
    m0bLingerTaken(m);
    // (the probes arm, whose log is its result, says every take: a host record of the same run can be laid beside it)
    bool said = (m0bMode == M0B_PROBES ? 600u : 8u) > m->lingerBy[0] + m->lingerBy[2] + m->lingerBy[3] || snap.depth != inst->depth;
    if (said) m->lingerSaid++;
    if (said)
        logInfo("m0bl: take room %d group %d game frame %d: instance %u object %u answer %d: at %.3f,%.3f before %.3f,%.3f and %.3f,%.3f (%u saves) image %.3f by %.3f "
                "angle %.3f from %.3f scale %.3f,%.3f alpha %.3f blend %06x sprite %d depth %d (the field %d, %s) landed %u\n",
                (int) m->battle.room, (int) m->battle.group, (int) runner->frameCount, (unsigned) snap.instance, (unsigned) snap.object, (int) slot,
                (double) snap.x, (double) snap.y, (double) snap.xPrev, (double) snap.yPrev, (double) snap.xPrev2, (double) snap.yPrev2,
                (unsigned) snap.deltas, (double) snap.image, (double) snap.imageStep, (double) snap.angle, (double) snap.anglePrev,
                (double) snap.xscale, (double) snap.yscale, (double) snap.alpha, (unsigned) snap.blend, (int) snap.sprite, (int) snap.depth,
                (int) inst->depth, inList ? "its slot" : "no slot", (unsigned) snap.landed);
    if (m->lingerBy[by]++ == 0 && by == 3u)
        logInfo("m0bl: room %d group %d: the copies' pool is full (%u): instance %u of object %u is not taken (game frame %d; M0B_LINGER_FULL)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->pool.count, (unsigned) snap.instance, (unsigned) snap.object,
                (int) runner->frameCount);
}

// runner.c's COMPOSE_AFTER_BEGIN_STEP: the Step under way has run its Begin Step events and nothing else of the Step.
M0B_CODE void CtrM0b_afterBeginStep(Runner* runner) {
    M0b* m = m0bState;
    if (m == nullptr || !m->endWaits) return;
    m0bPress(m, runner);
    m0bEndDecide(m);
}

#ifdef CTRPORT_TWOCAM
// Two cameras (ctr_m0b_twocam.inc): compose_twocam (1 on; 2 on without L6's strips run, the lab's off arm), the entries.
#ifdef CTRPORT_M0B_T1 // the release form: the cameras on as built, as its mode is placed on backend
// 2 (m0bMode, M0B_BACKEND_BUILT). It reads no compose_twocam line, from settings.ini or --ini ("Lab keys in a release"),
// so no line turns them off: every Split frame m0bViews composes placed on the emitter asks m0bTcFrame, whose own
// refusals (declared observers, no camera place, the frame hook, no camera) leave that frame the composer's, counted.
// Original, and a frame the draw path's door does not take, never reach m0bViews. The lab setters below have no
// reader in this form (M0B_TC_LAB: unused here, so the compiler drops them, quietly).
#define m0bTcOn ((uint8_t) 1)
#define M0B_TC_LAB __attribute__((unused))
#else
static uint8_t m0bTcOn; // lab and -pt: off until a compose_twocam line, or the -pt default (m0bPtBoot), turns it on
#define M0B_TC_LAB
#endif
// The cameras' state (ctr_m0b_twocam.inc's M0bTc, about 5.5 KB of heap) is allocated by the first frame that asks for
// it, and calloc can refuse it when the heap is short. m0bTcFrame then leaves that frame the composer's, with its
// entries as they are (nothing of the cameras put), and the next frame that asks allocates again: a short heap costs
// the cameras those frames, never the battle. Each such frame is counted a battle (m0bTcNoStateFrame) and said by
// m0bTcSay's M0B_TWOCAM_FALL line as fall M0B_TC_FALL_NO_STATE, class unexpected, with the battle's count: the first
// four a battle, as every fall, then at each power of two, so a heap that stays short is never said every frame.
// The cameras' writable state is twocam_bss.h's TWOCAM_BSS (.bss_twocam, NOBITS like every other camera input; in
// .late.bss) and their code .text_twocam, never the composer's .bss or late text; a host build's state
// keeps no section, and so does a host test's copy of these lines.
#include "twocam_bss.h"
#define M0B_TC_BSS TWOCAM_BSS
#if defined(__arm__)
#define M0B_TC_STATE_CODE __attribute__((noinline, section(".text_twocam")))
#else
#define M0B_TC_STATE_CODE
#endif
static struct { int16_t room, group; uint32_t frames; } m0bTcNoState M0B_TC_BSS;
static M0B_TC_STATE_CODE uint32_t m0bTcNoStateFrame(const M0b* m) {
    if (m0bTcNoState.room != (int16_t) m->battle.room || m0bTcNoState.group != (int16_t) m->battle.group) {
        m0bTcNoState.room = (int16_t) m->battle.room;
        m0bTcNoState.group = (int16_t) m->battle.group;
        m0bTcNoState.frames = 0;
    }
    return ++m0bTcNoState.frames;
}
static inline bool m0bTcNoStateSays(uint32_t frames) {
    return 4u >= frames || (frames & (frames - 1u)) == 0u;
}
// compose_twocam_quick (its own key, as no compose_m0b_fastrow bit was free):
// 1, or the key absent, the put fix's quick ink on (ctr_twocam_quick.h); 0 DrawPC for every ink (the
// lab's exact arm, the same package). Any other value is refused: UNEXPECTED here, and the launch line says the build
// refused it; never read as on. Kept as its off state so absent is on (.bss, as the lab form's m0bTcOn).
static uint8_t m0bTcQuickOff;
// Every compose_twocam or compose_twocam_quick line says both, so each run's log shows which arm ran.
static M0B_CODE void m0bTcSaid(void) {
    logInfo("m0btc: compose_twocam = %d, compose_twocam_quick = %d\n", (int) m0bTcOn, m0bTcQuickOff == 0 ? 1 : 0);
}
static M0B_CODE M0B_TC_LAB bool m0bTcQuickSet(int p) {
    if (p != 0 && p != 1) {
        logInfo("m0btc: UNEXPECTED compose_twocam_quick = %d is not 0 or 1: refused (compose_twocam_quick stays %d)\n", p,
                m0bTcQuickOff == 0 ? 1 : 0);
        return false;
    }
    m0bTcQuickOff = (uint8_t) (p == 0);
    m0bTcSaid();
    return true;
}
#ifdef CTR_TC_MEASURE
// compose_twocam_ksample = 1 (measurement builds only, CTR_TC_MEASURE: twocam with drawbasepmu):
// each camera frame hashes the frame's camera set and samples the command ring's and the linear heap's margins
// (m0bTcKickFrame). Off by default; picture proofs turn it on in both arms, timing rows leave it off in both.
static uint8_t m0bTcSample;
// compose_twocam_kflush (a lab key, measurement builds only): 0 K's hand-over flushes the whole heap
// (as K ships), 1 narrow (ctr_gpu_twocam.inc's lab block); any other value refused, and said.
void CtrGpu_twocamKickFlush(int p);
#endif
#if defined(CTRPORT_QUICK_REPEAT) && !defined(CTRPORT_M0B_T1)
// Lab comparison: zero keeps the same identity run and cursor, but uses partEmit on every visible slot.
bool CtrQuick_seatOff TWOCAM_BSS;
static M0B_CODE bool m0bTcSeatSet(int p) {
    if (p != 0 && p != 1) {
        logInfo("m0btc: UNEXPECTED compose_twocam_seat = %d: expected 0 or 1\n", p);
        return false;
    }
    CtrQuick_seatOff = p == 0;
    logInfo("m0btc: compose_twocam_seat = %d\n", p);
    return true;
}
#endif
// compose_m0b_fastrow plus 65536: L6b, the strips' inlined emitter (ctr_drawpath_twocam.inc, M0B_TC_STRIP_ARM); plus
// 8192 with it: L6b's check (CTR_TC_L6B_CHECK: each strip its own call, L6b's quads compared). Without 65536: L6. Then
static uint8_t m0bTcL6b; // hunt #4's off bits (m0bTcArm: 16384 H3 off, 32768 H2 and H3 off; twocam.h TWOCAM_LAB_*)
#define M0B_TC_ARM(p) m0bTcArm(p)
static bool m0bTcIsLive(void);
static bool m0bTcFrame(M0b* m, Bs* bs, RendererVtable* o);
static void m0bTcDone(M0b* m);
static void m0bTcReport(void), m0bTcArm(int p) M0B_TC_LAB;
static M0B_TC_LAB bool m0bTcH9Set(int p);  // compose_twocam_h9, hunt #9's levers (ctr_m0b_twocam.inc)
static M0B_TC_LAB bool m0bTcH10Set(int p); // compose_twocam_h10 (ctr_m0b_twocam.inc)
static M0B_TC_LAB bool m0bTcH11Off(int p), m0bTcInkFreeSet(int p); // (compose_twocam_inkfree: ctr_m0b_twocam.inc)
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
static M0B_TC_LAB bool nxIniSet(int p); static M0B_TC_LAB bool nxEntrySet(int p); // compose_neonx / compose_neonx_entry (ctr_neonx_m0b.inc)
static void nxEndFrame(void); static bool nxReadbackSkipHeatHandback(void); // (the readback selection's heat answer)
static __attribute__((unused)) bool nxIsDeferring(void);
static bool nxTryDeferLinger(Renderer* renderer, M0b* m, const M0bDraw* d, int32_t tpag,
                             float x, float y, float ox, float oy, const ComposeLingerCopy* c);
static void nhComposeFrameCached(M0b* m, uint32_t epoch);
static uint64_t nhM0bTicks[6] __attribute__((section(".bss.neonx")));
extern uint32_t CtrNeonX_mask;
#ifndef CTRPORT_M0B_T1
static M0B_TC_LAB bool nxStrikeIniSet(int p);
static bool nxOmegaRepeatSet(int p);
static bool nxMagicKeepSet(int p);
// vine_extend (lab and -pt forms): 0 leaves Omega's warned strike stock (this file's M0B_VINE walks and asks nothing).
static uint8_t m0bVineOff;
static M0B_TC_LAB bool m0bVineSet(int p) {
    if (p != 0 && p != 1) return false;
    m0bVineOff = (uint8_t) (p == 0);
    logInfo("vine: vine_extend = %d: %s\n", p, p != 0 ? "the warned strike continued down the Bottom" : "the stock strike");
    return true;
}
#endif
#endif
static int32_t m0bTcRunAt(Renderer* renderer, float x, float y, float angleDeg, int32_t turned);
static int32_t m0bTcBatch(Renderer* renderer, const float* xy, int32_t n);
static bool m0bTcExcTake(ComposeOperands* op, M0bDraw* d);
// A lingering copy in a live camera frame (m0bLingerSprite): the adapter's own draw, as a route draw (the cameras' set
// off, numbered after the frame's draws so far, its pieces through the backend's brackets); END keeps the number.
static bool m0bTcLingerBegin(M0b* m, Renderer* r);
static void m0bTcLingerEnd(M0b* m);
#define M0B_TC_LINGER_BEGIN(m, r) const bool tcLinger_ = m0bTcLingerBegin((m), (r))
#define M0B_TC_LINGER_END(m) (tcLinger_ ? m0bTcLingerEnd(m) : (void) 0)
// A live camera frame's entries are m->today itself (m0bTcFrame puts its table there, legacy Split's kept in the
// cameras' state as t->legacy and put back at m0bTcFall and m0bTcDone): M0B_T reads one table as the legacy route
// does, and no draw of a camera frame reaches legacy Split's routing.
void CtrM0b_twocamBenchEnd(void); // ctr_benchmark.h's BENCH_BEGIN_CONSOLE (the bench's end inside a battle)
// The specials' lab cap (twocamspec.h; the ini line compose_twocam_cap): 0 the specials off, 3..TWOCAM_MAX
// the cameras a frame's planes may take. One package prices the three.
void TwoCamSpec_cap(int32_t cap);
#ifndef CTRPORT_M0B_T1 // (the lab and -pt forms' line of it, and the cap in force: ctr_m0b_twocam.inc, after its setters)
static void m0bTcCapSet(int p);
static int32_t m0bTcCapNow(void);
#endif
#define M0B_TWOCAM_ON (m0bTcOn != 0)
#ifdef CTRPORT_PLAY_TEST
// The -pt default (the table is ctr_m0b_ptdefault.h). A playtest build whose --ini lines and settings.ini
// choose no route (CtrM0b_ptChooses: no compose_m0b_fastrow or compose_twocam line, and no compose_m0b line beyond the
// flight boot's own compose_m0b=9) draws Split through the cameras. m0bPtBoot (the
// first CtrM0b_frameStart: main has applied the --ini lines, and it reads settings.ini through bsReadSettings first)
// applies the table's word as a settings.ini line (compose_m0b 9, backend 2, the levers' bits) and compose_twocam 1,
// with the specials' cap as the lines left it (3 with none; its line says the cap in force, m0bTcCapNow). m0bPtAdmit
// applies the battle group's word at each admission. Any given line wins, and then the default is off for the whole run.
#include "ctr_m0b_ptdefault.h"
static uint8_t m0bPtGiven, m0bPtOn, m0bPtDecided; // a line chose the route; the default is in force; m0bPtBoot ran
static int32_t m0bPtRow;            // the word in force
static M0B_CODE void m0bPtSeen(const char* line) {
    if (m0bPtOn == 0 && CtrM0b_ptChooses(line, CtrPlay_hasFlight(&CtrPlay_catalog))) m0bPtGiven = 1;
}
static M0B_CODE void m0bPtApply(int32_t row) {
    char line[40];
    int8_t probe = 0;
    snprintf(line, sizeof(line), M0B_PT_FASTROW_LINE, (int) row);
    m0bPtRow = row;
    BS_M0B_FILE(&probe, line); // as bsReadFile hands a settings.ini line on: the adapter, then the draw path's link
}
static M0B_CODE void m0bPtBoot(void) {
    m0bPtDecided = 1;
    bsReadSettings(); // (z_battlesplit.c; once: a later call returns at once)
    if (m0bPtGiven != 0) {
        logInfo("m0b: -pt default off: an --ini or settings.ini line chose the route\n");
        return;
    }
    m0bPtOn = 1;
    m0bTcOn = 1;
    m0bPtApply(CtrM0b_ptFastrow(-1));
    logInfo("m0b: -pt default (compiled on): compose_m0b = 9, compose_m0b_backend = 2," M0B_PT_FASTROW_LINE " (%d in "
            "G255), compose_twocam = 1, compose_twocam_cap = %d\n", (int) m0bPtRow, M0B_PT_FASTROW_G255, (int) m0bTcCapNow());
    m0bTcSaid();
}
static M0B_CODE void m0bPtAdmit(const Bs* bs) {
    if (m0bPtOn == 0) return;
    int32_t row = CtrM0b_ptFastrow(bs->group);
    if (row == m0bPtRow) return;
    m0bPtApply(row);
    logInfo("m0b: -pt default: room %d group %d:" M0B_PT_FASTROW_LINE "\n", (int) bs->room, (int) bs->group, (int) row);
}
#define M0B_PT_SEEN(line) m0bPtSeen(line)
#define M0B_PT_BOOT() (m0bPtDecided == 0 ? m0bPtBoot() : (void) 0)
#else
#define M0B_PT_SEEN(line) ((void) 0)
#define M0B_PT_BOOT() ((void) 0)
#endif
#else
#define M0B_TWOCAM_ON 0
#define M0B_TC_ARM(p) ((void) 0)
#define M0B_TC_LINGER_BEGIN(m, r) ((void) 0)
#define M0B_TC_LINGER_END(m) ((void) 0)
#define M0B_PT_SEEN(line) ((void) 0)
#define M0B_PT_BOOT() ((void) 0)
#endif
// Omega's Book words to the stock text layout on their real Top cameras: Neon-X's recorder arms and marks them
// (ctr_neonx_m0b.inc, nxTextMark); a build without it has nothing to arm.
#if !(defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B))
#define M0B_BOOK_ARM(object) ((void) 0)
#define M0B_BOOK_RESET() ((void) 0)
#endif
#include "../source/ctr_waverbatch_3ds.h"
#ifdef CTRPORT_SHOPCENTRE_TRACE
#include "../source/ctr_shopsplit.h"
#endif

#ifndef CTRPORT_M0B_T1 // the lab and -pt forms' readers; the release form's are below ("Lab keys in a release")
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
static M0B_TC_LAB bool nxAsrIniSet(int p); // compose_asriel_spike (ctr_neonx_m0b.inc): read by the lab and -pt forms alone
static M0B_TC_LAB bool nxReadbackIniSet(int p); // compose_neonx_readback (ctr_neonx_m0b.inc): the readback selection
static M0B_TC_LAB bool nxSrIniSet(int p); // compose_screenread (ctr_neonx_m0b.inc): screenread's text, on or controls
static M0B_TC_LAB void nxAsrOrigReport(void); // the Original batch's lab counts (ctr_neonx_m0b.inc)
#endif
#ifdef CTR_DRAWBASE_PMU_INI
bool DrawBase_ini(const char* line); // drawbasepmu's counted events (diag/ctr_drawbase_pmu.c; asrkick's L1D rows)
#endif
M0B_CODE bool CtrM0b_ini(const char* line) {
#ifdef CTR_DRAWBASE_PMU_INI
    if (DrawBase_ini(line)) return true;
#endif
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (CtrShopCentre_traceSetting(line, true)) return true;
#endif
#ifdef CTR_WAVER_LAB
    if (CtrWaver_ini(line)) return true;
#endif
    int p;
    M0B_PT_SEEN(line);
    if (sscanf(line, " compose_m0b_keep = %d", &p) == 1) {
        m0bKeep = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_trace = %d", &p) == 1) {
        m0bTrace = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_backend = %d", &p) == 1) {
        m0bBackendAsked = (uint8_t) p;
        return true;
    }
#ifdef CTRPORT_TWOCAM
#if defined(CTRPORT_QUICK_REPEAT) && !defined(CTRPORT_M0B_T1)
    if (sscanf(line, " compose_twocam_seat = %d", &p) == 1) return m0bTcSeatSet(p);
#endif
    if (sscanf(line, " compose_twocam_quick = %d", &p) == 1) return m0bTcQuickSet(p);
    if (sscanf(line, " compose_twocam = %d", &p) == 1) {
        m0bTcOn = p == 1 || p == 2 ? (uint8_t) p : 0;
        m0bTcSaid();
        return true;
    }
    if (sscanf(line, " compose_twocam_h9 = %d", &p) == 1) return m0bTcH9Set(p);
    if (sscanf(line, " compose_twocam_h10 = %d", &p) == 1) return m0bTcH10Set(p);
    if (sscanf(line, " compose_twocam_inkfree = %d", &p) == 1) return m0bTcInkFreeSet(p);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B) && !defined(CTRPORT_M0B_T1)
    if (sscanf(line, " compose_neonx = %d", &p) == 1) return nxIniSet(p);
    if (sscanf(line, " compose_asriel_spike = %d", &p) == 1) return nxAsrIniSet(p);
    if (sscanf(line, " compose_neonx_entry = %d", &p) == 1) return nxEntrySet(p);
    if (sscanf(line, " compose_neonx_readback = %d", &p) == 1) return nxReadbackIniSet(p);
    if (sscanf(line, " compose_screenread = %d", &p) == 1) return nxSrIniSet(p);
    if (sscanf(line, " compose_bolt_native = %d", &p) == 1) return nxStrikeIniSet(p);
    if (sscanf(line, " omega_repeat_record = %d", &p) == 1) return nxOmegaRepeatSet(p);
    if (sscanf(line, " vine_extend = %d", &p) == 1) return m0bVineSet(p);
    if (sscanf(line, " magic_keep = %d", &p) == 1) return nxMagicKeepSet(p);
#endif
    if (sscanf(line, " compose_twocam_cap = %d", &p) == 1) {
        m0bTcCapSet(p);
        return true;
    }
    if (sscanf(line, " compose_twocam_h11_off = %d", &p) == 1) return m0bTcH11Off(p);
#ifdef CTR_TC_MEASURE
    if (sscanf(line, " compose_twocam_ksample = %d", &p) == 1) {
        m0bTcSample = (uint8_t) (p == 1);
        return true;
    }
    if (sscanf(line, " compose_twocam_kflush = %d", &p) == 1) {
        CtrGpu_twocamKickFlush(p);
        return true;
    }
#endif
#ifdef CTRPORT_ASG_ROLL // compose_asgember: D1 on (1, as built) or off (0), lab only (source/z_asgembertc.c)
    bool CtrAsgEmber_labSet(int p);
    if (sscanf(line, " compose_asgember = %d", &p) == 1) return CtrAsgEmber_labSet(p);
#endif
#endif
    int q = -1;
    int got = sscanf(line, " compose_m0b_fakegroup_object = %d , %d", &p, &q);
    if (got >= 1) {
        m0bFakeGroupObject = p;
        m0bFakeGroupObject2 = got == 2 ? q : -1;
        return true;
    }
    if (sscanf(line, " compose_m0b_fakegroup = %d", &p) == 1) {
        m0bFakeGroup = p >= 1 && 254 >= p ? (uint8_t) p : 0;
        if (m0bFakeGroup == 0) logInfo("m0b: compose_m0b_fakegroup = %d is not 1 to 254: the fixture is off\n", p);
        return true;
    }
    if (sscanf(line, " compose_m0b_groupfault = %d", &p) == 1) {
        m0bGroupFault = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_list = %d", &p) == 1) {
        m0bList = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_fast = %d", &p) == 1) {
        m0bFastOn = p == 1 || p == 2 ? (uint8_t) p : 0;
        return true;
    }
    if (sscanf(line, " compose_m0b_refuseat = %d", &p) == 1) {
        m0bRefuseAt = p;
        return true;
    }
    if (sscanf(line, " compose_m0b_uncut = %d", &p) == 1) {
        m0bUncut = p == 1;
        return true;
    }
#if defined(CTRPORT_HGSKIP)
    if (sscanf(line, " compose_m0b_hgskip = %d", &p) == 1) {
        m0bHgSkipOn = p == 1 || (HGS_DIAG_ON && p == 2) ? (uint8_t) p : 0;
        return true;
    }
#endif
#if defined(CTRPORT_HGSKIP_DIAG)
    if (sscanf(line, " compose_m0b_hgskip_lab = %d", &p) == 1) {
        m0bHgsLab = (uint16_t) (p & 0xFFFF);
        return true;
    }
#endif
    if (sscanf(line, " compose_m0b_noempty = %d", &p) == 1) {
        m0bNoEmpty = p == 1;
        return true;
    }
    if (sscanf(line, " compose_m0b_uniform = %d", &p) == 1) {
        m0bUniform = p == 1 || p == 2 ? (uint8_t) p : 0;
        return true;
    }
    if (sscanf(line, " compose_m0b_quiet = %d", &p) == 1) {
        m0bQuietOn = p == 1;
        return true;
    }
    if (sscanf(line, " compose_m0b_runs = %d", &p) == 1) {
        m0bRunsOn = p == 1 || p == 2 ? (uint8_t) p : 0;
        return true;
    }
    if (sscanf(line, " compose_m0b_runlog = %d", &p) == 1) {
        m0bRunLog = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_runguard = %d", &p) == 1) {
        m0bOptions.runGuard = (uint8_t) p;
        return true;
    }
    // One key for a console row's test arm (a row has 16 settings): the pieces through backend 2 with the counters'
    // pair 1 (compose_m0b = 19, compose_m0b_backend = 2), and compose_m0b_fast = the value. Plus 16: the draw path's
    // stage 1b first (its own key, drawpath = 257, in a tree whose emitter has that stage). Plus 32: the marked
    // draws' commits skipped (compose_m0b_uniform = 1). Plus 64: the draws the renderer's entry would drop are not
    // placed (compose_m0b_quiet = 1). Plus 128: no counters of this file's own (compose_m0b = 9, not 19), for a row
    // that another record measures (drawbase's PMU programs the same two counters, the other way round). Plus 4096: the
    // runner's plain runs answered (compose_m0b_runs = 1). Bit map: 1-15 the fast mode, 16 drawpath, 32 uniform, 64 quiet,
    // 128 no counters; 256/512/1024/2048 roundedge work (parts skipped, first piece only, its data-side PMU
    // pair); 4096 runs; 131072 holds (compose_m0b_hold = 1) and 262144 with it every frame recorded (compose_m0b_holdarm =
    // 0): ctr_m0b_arm.inc's m0baRow; 268435456 the copies' asks walk the pool (m0bAsksWalk).
    if (sscanf(line, " compose_m0b_fastrow = %d", &p) == 1) { // fastrow-bits: 1 2 4 8 16 32 64 128 4096
#ifdef CTRPORT_DRAWPATH
        if ((p & 16) != 0) CtrDrawpath_ini(" drawpath = 257");
#endif
        m0bUniform = (p & 32) != 0 ? 1 : 0;
        m0bQuietOn = (p & 64) != 0 ? 1 : 0;
        m0bRunsOn = (p & 4096) != 0 ? 1 : 0;
        m0bAsksRow(p, "--ini");
        m0baRow(p);
        M0B_STRIPFRONT_ARM(p), M0B_TC_ARM(p);
        bool counters = (p & 128) == 0;
        p &= 15;
        m0bFastOn = p == 1 || p == 2 ? (uint8_t) p : 0;
        CtrM0b_ini(" compose_m0b_backend = 2");
        return CtrM0b_ini(counters ? " compose_m0b = 19" : " compose_m0b = 9");
    }
    if (sscanf(line, " compose_m0b_lift = %d", &p) == 1) {
        m0bLift = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_soullog = %d", &p) == 1) {
        m0bSoulLog = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_site = %d", &p) == 1) {
        m0bWatch = p;
        return true;
    }
    if (sscanf(line, " compose_m0b_hold = %d", &p) == 1) {
        m0bhOn = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_holdpause = %d", &p) == 1) {
        m0bhPause = (uint8_t) p;
        return true;
    }
    if (m0baIni(line)) return true;
    if (M0B_PLAY_INI(line)) return true; // the lab knob compose_m0b_playlose (a playtest build)
    if (sscanf(line, " compose_m0b_clock = %d", &p) == 1) {
        m0bhClockLog = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_holdmade = %d", &p) == 1) {
        m0bhMadeTest = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_sounds = %d", &p) == 1) {
        m0bhSounds = (uint8_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b_layoutat = %d", &p) == 1) {
        m0bhLayoutAt = (uint16_t) p;
        return true;
    }
    bool hgk;
    if (m0bHgIni(line, &hgk)) return hgk; // a refused value: the remote's own "not a setting this build knows" line too
    if (sscanf(line, " compose_m0b_menutest = %d", &p) == 1) {
        m0bhMenuTest = (uint16_t) p;
        return true;
    }
    if (sscanf(line, " compose_m0b = %d", &p) != 1 || !m0bRuleArm(p, M0B_MODES, M0B_PMU_SETS, M0B_PROBES, &m0bMode, &m0bPmu)) return false;
    m0bGiven = true;
    return true;
}

// settings.ini's line, for a run with no --ini (the .3dsx from the card, the emulator).
M0B_CODE void CtrM0b_file(const char* line) {
#ifdef CTR_DRAWBASE_PMU_INI
    if (DrawBase_ini(line)) return;
#endif
#ifdef CTRPORT_SHOPCENTRE_TRACE
    if (CtrShopCentre_traceSetting(line, false)) return;
#endif
#ifdef CTR_WAVER_LAB
    if (CtrWaver_ini(line)) return;
#endif
    int p;
    M0B_PT_SEEN(line);
    if (sscanf(line, " compose_m0b_keep = %d", &p) == 1) m0bKeep = (uint8_t) p;
    if (sscanf(line, " compose_m0b_trace = %d", &p) == 1) m0bTrace = (uint8_t) p;
    if (sscanf(line, " compose_m0b_backend = %d", &p) == 1) m0bBackendAsked = (uint8_t) p;
#ifdef CTRPORT_TWOCAM
#if defined(CTRPORT_QUICK_REPEAT) && !defined(CTRPORT_M0B_T1)
    if (sscanf(line, " compose_twocam_seat = %d", &p) == 1) (void) m0bTcSeatSet(p);
#endif
    if (sscanf(line, " compose_twocam_quick = %d", &p) == 1) (void) m0bTcQuickSet(p);
    if (sscanf(line, " compose_twocam = %d", &p) == 1) m0bTcOn = p == 1 || p == 2 ? (uint8_t) p : 0;
    if (sscanf(line, " compose_twocam_h9 = %d", &p) == 1) (void) m0bTcH9Set(p);
    if (sscanf(line, " compose_twocam_h10 = %d", &p) == 1) (void) m0bTcH10Set(p);
    if (sscanf(line, " compose_twocam_inkfree = %d", &p) == 1) (void) m0bTcInkFreeSet(p);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B) && !defined(CTRPORT_M0B_T1)
    if (sscanf(line, " compose_neonx = %d", &p) == 1) (void) nxIniSet(p);
    if (sscanf(line, " compose_asriel_spike = %d", &p) == 1) (void) nxAsrIniSet(p);
    if (sscanf(line, " compose_neonx_entry = %d", &p) == 1) (void) nxEntrySet(p);
    if (sscanf(line, " compose_neonx_readback = %d", &p) == 1) (void) nxReadbackIniSet(p);
    if (sscanf(line, " compose_screenread = %d", &p) == 1) (void) nxSrIniSet(p);
    if (sscanf(line, " compose_bolt_native = %d", &p) == 1) (void) nxStrikeIniSet(p);
    if (sscanf(line, " omega_repeat_record = %d", &p) == 1) (void) nxOmegaRepeatSet(p);
    if (sscanf(line, " vine_extend = %d", &p) == 1) (void) m0bVineSet(p);
    if (sscanf(line, " magic_keep = %d", &p) == 1) (void) nxMagicKeepSet(p);
#endif
    if (sscanf(line, " compose_twocam_cap = %d", &p) == 1) m0bTcCapSet(p);
    if (sscanf(line, " compose_twocam_h11_off = %d", &p) == 1) (void) m0bTcH11Off(p);
#ifdef CTR_TC_MEASURE
    if (sscanf(line, " compose_twocam_ksample = %d", &p) == 1) m0bTcSample = (uint8_t) (p == 1);
    if (sscanf(line, " compose_twocam_kflush = %d", &p) == 1) CtrGpu_twocamKickFlush(p);
#endif
#ifdef CTRPORT_ASG_ROLL // compose_asgember (source/z_asgembertc.c)
    bool CtrAsgEmber_labSet(int p);
    if (sscanf(line, " compose_asgember = %d", &p) == 1) (void) CtrAsgEmber_labSet(p);
#endif
#endif
    int q = -1;
    int got = sscanf(line, " compose_m0b_fakegroup_object = %d , %d", &p, &q);
    if (got >= 1) {
        m0bFakeGroupObject = p;
        m0bFakeGroupObject2 = got == 2 ? q : -1;
    }
    if (sscanf(line, " compose_m0b_fakegroup = %d", &p) == 1) {
        m0bFakeGroup = p >= 1 && 254 >= p ? (uint8_t) p : 0;
        if (m0bFakeGroup == 0) logInfo("m0b: compose_m0b_fakegroup = %d is not 1 to 254: the fixture is off\n", p);
    }
    if (sscanf(line, " compose_m0b_groupfault = %d", &p) == 1) m0bGroupFault = (uint8_t) p;
    if (sscanf(line, " compose_m0b_list = %d", &p) == 1) m0bList = (uint8_t) p;
    if (sscanf(line, " compose_m0b_fast = %d", &p) == 1) m0bFastOn = p == 1 || p == 2 ? (uint8_t) p : 0;
    if (sscanf(line, " compose_m0b_refuseat = %d", &p) == 1) m0bRefuseAt = p;
    if (sscanf(line, " compose_m0b_uncut = %d", &p) == 1) m0bUncut = p == 1;
    if (sscanf(line, " compose_m0b_noempty = %d", &p) == 1) m0bNoEmpty = p == 1;
#if defined(CTRPORT_HGSKIP)
    if (sscanf(line, " compose_m0b_hgskip = %d", &p) == 1) m0bHgSkipOn = p == 1 || (HGS_DIAG_ON && p == 2) ? (uint8_t) p : 0;
#endif
#if defined(CTRPORT_HGSKIP_DIAG)
    if (sscanf(line, " compose_m0b_hgskip_lab = %d", &p) == 1) m0bHgsLab = (uint16_t) (p & 0xFFFF);
#endif
    if (sscanf(line, " compose_m0b_uniform = %d", &p) == 1) m0bUniform = p == 1 || p == 2 ? (uint8_t) p : 0;
    if (sscanf(line, " compose_m0b_quiet = %d", &p) == 1) m0bQuietOn = p == 1;
    if (sscanf(line, " compose_m0b_runs = %d", &p) == 1) m0bRunsOn = p == 1 || p == 2 ? (uint8_t) p : 0;
    if (sscanf(line, " compose_m0b_runlog = %d", &p) == 1) m0bRunLog = (uint8_t) p;
    if (sscanf(line, " compose_m0b_runguard = %d", &p) == 1) m0bOptions.runGuard = (uint8_t) p;
    // The console row's one key, for a card or emulator run of the same arm: its three settings.
    if (sscanf(line, " compose_m0b_fastrow = %d", &p) == 1) { // fastrow-bits: 1 2 4 8 16 32 64 128 4096
        bool own = !m0bGiven; // (asked before the draw path's key, which sets the mode as --ini does)
#ifdef CTRPORT_DRAWPATH
        if ((p & 16) != 0) CtrDrawpath_ini(" drawpath = 257");
#endif
        m0bUniform = (p & 32) != 0 ? 1 : 0;
        m0bQuietOn = (p & 64) != 0 ? 1 : 0;
        m0bRunsOn = (p & 4096) != 0 ? 1 : 0;
        m0bAsksRow(p, "settings.ini");
        m0baRow(p);
        M0B_STRIPFRONT_ARM(p), M0B_TC_ARM(p);
        bool counters = (p & 128) == 0;
        p &= 15;
        m0bFastOn = p == 1 || p == 2 ? (uint8_t) p : 0;
        m0bBackendAsked = 2;
        if (own) m0bRuleArm(counters ? 19 : 9, M0B_MODES, M0B_PMU_SETS, M0B_PROBES, &m0bMode, &m0bPmu);
    }
    if (sscanf(line, " compose_m0b_lift = %d", &p) == 1) m0bLift = (uint8_t) p;
    if (sscanf(line, " compose_m0b_soullog = %d", &p) == 1) m0bSoulLog = (uint8_t) p;
    if (sscanf(line, " compose_m0b_site = %d", &p) == 1) m0bWatch = p;
    if (sscanf(line, " compose_m0b_hold = %d", &p) == 1) m0bhOn = (uint8_t) p;
    if (sscanf(line, " compose_m0b_holdpause = %d", &p) == 1) m0bhPause = (uint8_t) p;
    m0baIni(line);
    (void) M0B_PLAY_INI(line);
    if (sscanf(line, " compose_m0b_clock = %d", &p) == 1) m0bhClockLog = (uint8_t) p;
    if (sscanf(line, " compose_m0b_holdmade = %d", &p) == 1) m0bhMadeTest = (uint8_t) p;
    if (sscanf(line, " compose_m0b_sounds = %d", &p) == 1) m0bhSounds = (uint8_t) p;
    if (sscanf(line, " compose_m0b_layoutat = %d", &p) == 1) m0bhLayoutAt = (uint16_t) p;
    bool hgk;
    if (m0bHgIni(line, &hgk)) return;
    if (sscanf(line, " compose_m0b_menutest = %d", &p) == 1) m0bhMenuTest = (uint16_t) p;
    if (!m0bGiven && sscanf(line, " compose_m0b = %d", &p) == 1) m0bRuleArm(p, M0B_MODES, M0B_PMU_SETS, M0B_PROBES, &m0bMode, &m0bPmu);
#ifdef CTRPORT_TWOCAM
    // (here, after the line's compose_twocam is read above: m0bTcSaid names the value in force)
    if (sscanf(line, " compose_twocam = %d", &p) == 1) m0bTcSaid();
#endif
}
#else
// ===[ Lab keys in a release ]===
// The release form (CTRPORT_M0B_T1: CMake's for z_battlesplit.c in an UNDERTALE m0b build with a release URL) reads
// none of the composer's keys, from settings.ini or from --ini (ctr_battlesplit.h sends a release's lines here alone,
// the draw path's keys included). Every key of the composer's, compose_* and drawpath / drawpath_* (today's lab keys
// and every key added later, the two-camera keys among them), is never parsed: it keeps its default as built, and a
// line naming one is said once a boot:
//   m0b: EXPECTED <key> ignored in a release (<settings.ini or --ini>: a lab key or value)
// That includes compose_m0b and compose_m0b_backend: a
// release composes placed on backend 2 as built (m0bMode, M0B_BACKEND_BUILT), so settings.ini has no renderer switch.
// A settings.ini line longer than bsReadFile's buffer is never read, neither as its head nor as its rest: a composer
// key's head is said ('... (settings.ini: a line longer than the reader's buffer)'). The contract for a key that
// arrives later: in a release it is ignored, so its default (its .bss 0 or its initialiser) must be the state a
// release ships. The lab and -pt forms read every key as before (above).
// The keys said so far this boot, by name (each NUL-terminated, one after the other): each key's line once, a key being
// its exact name. When a new key no longer fits, one line says the list is full and how many keys it holds; every later
// new key is still ignored (never parsed), and that line stands for them.
static char m0bLabSaid[1536];
static uint16_t m0bLabUsed, m0bLabKeys;
static bool m0bLabFull;

// A line in a release: true when it names a key of the composer's (ignored and said), false when it is not the
// composer's. `from`: the line's source; `whole`: false for the head of a line longer than the reader's buffer, whose
// key is said all the same.
static M0B_CODE bool m0bReleaseLine(const char* line, const char* from, bool whole) {
    while (*line == ' ' || *line == '\t') line++;
    const char* key = line;
    while ((*line >= 'a' && *line <= 'z') || (*line >= 'A' && *line <= 'Z') || (*line >= '0' && *line <= '9') || *line == '_') line++;
    size_t n = (size_t) (line - key);
    while (*line == ' ' || *line == '\t') line++;
    if ((whole && *line != '=') || 8 > n) return false;
    if (memcmp(key, "compose_", 8) != 0 && (memcmp(key, "drawpath", 8) != 0 || (n > 8 && key[8] != '_'))) return false;
    for (size_t at = 0; m0bLabUsed > at; at += strlen(&m0bLabSaid[at]) + 1) {
        if (strlen(&m0bLabSaid[at]) == n && memcmp(&m0bLabSaid[at], key, n) == 0) return true;
    }
    if (n + 1 > sizeof m0bLabSaid - m0bLabUsed) {
        if (!m0bLabFull) {
            m0bLabFull = true;
            logInfo("m0b: %s lab keys past these %u are ignored in a release without a line each (%s: the list is full)\n",
                    "EXPECTED", (unsigned) m0bLabKeys, from);
        }
        return true;
    }
    memcpy(&m0bLabSaid[m0bLabUsed], key, n);
    m0bLabSaid[m0bLabUsed + n] = '\0';
    m0bLabUsed = (uint16_t) (m0bLabUsed + n + 1);
    m0bLabKeys++;
    char name[48];
    snprintf(name, sizeof name, "%.*s", (int) n, key);
    logInfo("m0b: %s %s ignored in a release (%s: %s)\n", "EXPECTED", name, from,
            whole ? "a lab key or value" : "a line longer than the reader's buffer");
    return true;
}

M0B_CODE bool CtrM0b_ini(const char* line) {
    return m0bReleaseLine(line, "--ini", true);
}

// settings.ini's line, for a run with no --ini (the .3dsx from the card, the emulator), as bsReadFile's fgets gives it
// in its buffer of `size` bytes (ctr_battlesplit.h's BS_M0B_FILE): a chunk of size - 1 bytes that does not end the line
// is a long line's head, and every chunk after it up to the one that ends the line is its rest. Neither is read as a
// line: the head's composer key is said, the rest is skipped. (A last line of exactly size - 1 bytes with no line end
// is taken for a head too; the next read of the file starts afresh, CtrM0b_fileBegin.)
static bool m0bFileRest;
void CtrM0b_fileLine(const char* line, size_t size);
M0B_CODE void CtrM0b_fileLine(const char* line, size_t size) {
    size_t n = strlen(line);
    bool rest = m0bFileRest, head = CtrSettings_chunkContinues(line, n, size);
    m0bFileRest = head;
    if (!rest) (void) m0bReleaseLine(line, "settings.ini", !head);
}

// bsReadFile's open of the file (ctr_battlesplit.h's BS_M0B_FILE_BEGIN): its first chunk is never a rest.
void CtrM0b_fileBegin(void);
M0B_CODE void CtrM0b_fileBegin(void) {
    m0bFileRest = false;
}
#endif

// While a composed frame's room draw runs, the runner's sprite runs go the full way, one draw at a time. In mode 6
// too for the kept cull, which has no instance to ask with; its plainAt and turnedFast draws are answered before
// this is asked (CtrM0b_runAt). Not in mode 7, whose runs are the route's but for the batch.
M0B_CODE bool CtrM0b_runOff(void) {
    return m0bState != nullptr && m0bState->live && m0bMode != M0B_BATCH_OFF;
}

// The runner's batches (BS_M0B_BATCH0, BS_M0B_BATCH): off in every mode while such a frame's room draw runs. A
// batch carries positions and no instance, and an answer needs the instance.
M0B_CODE bool CtrM0b_batchOff(void) {
    return m0bState != nullptr && m0bState->live;
}

static void m0bPlaceDone(M0b* m, Renderer* renderer);
static void m0bLingerDone(M0b* m);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_DRAWPATH) && defined(CTRPORT_TWOCAM)
#define M0B_EYES 1
static bool m0bEyesDue; static void m0bOmegaEyesAt(Runner*, int32_t); static void m0bOmegaEyesEndPass(void);
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
static void m0bHuffClear(void);
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
// Omega's warned strike continued down the Bottom (this file's Omega block, below the TV's eyes).
#define M0B_VINE 1
static bool m0bVineDue;      // this pass asks at the strikes' drawables (a strike with k > 0)
static int32_t m0bVineDepth, m0bVineObject; // its object's depth (a warned strike's) and index: gathers stop at its own
static void m0bVineAt(Runner* runner, int32_t next);
static void m0bVineShut(void);
static void m0bVineEndPass(void);
#endif
M0B_CODE void CtrM0b_done(void) {
#ifdef M0B_EYES
    if (m0bEyesDue) m0bOmegaEyesEndPass(); // before any deferred draw or hold is closed
#endif
#ifdef M0B_VINE
    if (m0bVineDue) m0bVineEndPass();
#endif
    M0b* done = m0bState;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    uint64_t nhDt0 = __builtin_expect((CtrNeonX_mask & (1u << 15)) != 0u, 0) ? svcGetSystemTick() : 0;
#endif
    if (CtrM0b_lingerDue) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
        m0bHuffClear();
#endif
        if (done != nullptr && done->live && done->composed) m0bLingerDone(done);
    }
    CtrM0b_lingerDue = false;
    if (done != nullptr && done->live && done->composed && (m0bMode == M0B_PLACED || m0bMode == 1)) {
        const Bs* bs = bsState.bs;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        nxEndFrame();
#endif
        if (__builtin_expect(m0bRetainOn != 0, 0)) m0bRuleRetainPassEnd(&done->retain, &done->retainN, done->epoch); // a missing replay
        m0bPlaceDone(done, bs != nullptr ? bs->renderer : nullptr);
    }
    if (done != nullptr && done->drawBad != 0) {
#ifdef CTRPORT_PLAY_ADMISSION
        if (!done->quietFlightAdmission)
#endif
        logInfo("m0bd: room %d group %d frame %u: %u draws of the frame had a site the composer does not know: the interval ends, the "
                "existing route takes over (game frame %d; M0B_SITE_UNKNOWN)\n",
                (int) done->battle.room, (int) done->battle.group, (unsigned) done->epoch, (unsigned) done->drawBad, (int) m0bGameFrame());
        done->drawBad = 0;
        m0bEndInterval(done, "unknown draw site");
    }
#ifdef CTRPORT_TWOCAM
    if (done != nullptr) m0bTcDone(done); // (the frame's draw count, before the hold reads it)
#endif
    if (done != nullptr) m0bhDone(done);
    M0B_DUAL_FRAME();
#ifdef COMPOSE_G45_RAIN
    if (__builtin_expect(g45RainDrawFrame >= 0, 0)) m0bG45RainDone(done);
#endif
    if (m0bState != nullptr) m0bState->live = false;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (__builtin_expect(nhDt0 != 0, 0)) nhM0bTicks[5] += svcGetSystemTick() - nhDt0;
#endif
    if (m0bPmuIn) m0bPmuEnd(m0bState != nullptr && m0bState->composed ? m0bState->sequence : 0);
}

// A frame the Split does not draw (the battle is over, or its screens are the player's again): the open interval's
// frame end and its counts, and the next split frame asks for its admission again.
static bool m0bPlainFrame(void);
static bool m0bDpViews(void), m0bDpLost(const M0b* m);
static void m0bGuardRoom(const Runner* runner);

// The Step's read of the application image on a frame of the draw path's: a
// copy of the renderer's table with only createSpriteFromSurface replaced (m0bStepCapture), in front from
// CtrM0b_frameBegun until the room draw starts (CtrM0b_leave) or, if no room draw came, the next frame's start; `begun`:
// the draw path began the frame (CtrDrawpath_frameBegun). Nothing else of the table differs, and a front put over it
// later passes through it while `on` is off.
static struct {
    bool on;
    bool begun;
    Renderer* renderer;
    RendererVtable* below;
    RendererVtable table;
    uint32_t answered, refused;
} m0bStep;
static M0B_CODE void m0bStepOff(void) {
    if (!m0bStep.on) return;
    m0bStep.on = false;
    if (m0bStep.renderer != nullptr && m0bStep.renderer->vtable == &m0bStep.table) m0bStep.renderer->vtable = m0bStep.below;
}

// The Bottom panel the last shown frame left, kept for the next frame's Step (fallback (ii), form A): only in a scene whose
// declaration has a Step-time observer (COMPOSE_OBSERVER_STEP, compose_pack.h). While such a scene is admitted (`made`),
// the renderer keeps the Bottom layer on two buffers and each draw-path begin swaps them before its clear
// (CtrDrawpath_keepBottom); at the present of a frame the draw path showed whole with the composer's pieces
// (CtrM0b_present), when that observer reads through the Bottom panel (Compose_stepPanels), the buffer the layer is on is
// kept (CtrDrawpath_keptShown). `gen` is the battle state it was kept in (m->battle.gen), `age` the frames begun since
// (CtrM0b_frameStart; M0B_STEPKEEP_NONE: nothing kept): it answers only the very next frame's Step (age 1), in the same
// state; a present that keeps nothing leaves it to age past 1. `kept` counts the panels kept in the run; once the scene
// is no longer admitted, the run's totals (kept, the Step's answers and refusals, m0bStep) are said if they changed (`said`).
#define M0B_STEPKEEP_NONE UINT8_MAX
static struct {
    bool made;
    uint8_t age;
    uint32_t gen;
    uint32_t kept;
    uint32_t said[3];
} m0bStepKeep = { .age = M0B_STEPKEEP_NONE };
#if defined(ENABLE_WAD16) && defined(__3DS__)
static bool m0bBottomObserverAtStep(const ComposeFrame*, uint32_t);
#define M0B_STEP_OBSERVER m0bBottomObserverAtStep
#else
#define M0B_STEP_OBSERVER Compose_observerAtStep
#endif
static M0B_CODE bool m0bStepDeclared(const ComposeFrame* frame) {
    for (uint32_t i = 0; frame->observerCount > i; i++) {
        if (M0B_STEP_OBSERVER(frame, i)) return true;
    }
    return false;
}
// At a frame's start (present false): the two buffers kept while the scene is admitted, or given back once it is not. At
// the present (shown: drawn whole with the composer's pieces): the Bottom panel kept for the next Step.
static M0B_CODE void m0bKeepAt(Renderer* renderer, bool present, bool shown) {
    const M0b* m = m0bState;
    bool declared = m != nullptr && m->admitted && m->composed && m0bStepDeclared(&m->frame);
    if (&CtrDrawpath_keepBottom == nullptr || &CtrDrawpath_keptShown == nullptr || renderer == nullptr) return;
    if (!declared) {
        if (m0bStepKeep.made) CtrDrawpath_keepBottom(renderer, false);
        m0bStepKeep.made = false;
        m0bStepKeep.age = M0B_STEPKEEP_NONE;
        uint32_t now[3] = { m0bStepKeep.kept, m0bStep.answered, m0bStep.refused };
        if (memcmp(now, m0bStepKeep.said, sizeof(now)) != 0) {
            memcpy(m0bStepKeep.said, now, sizeof(now));
            logInfo("m0b: kept Bottom panel in the run: %u panels kept, %u Step-time reads answered, %u refused (game frame %d)\n",
                    (unsigned) now[0], (unsigned) now[1], (unsigned) now[2], (int) m0bGameFrame());
        }
        return;
    }
    if (!present) {
        m0bStepKeep.made = CtrDrawpath_keepBottom(renderer, true);
        return;
    }
    if (!shown || !(Compose_stepPanels(&m->frame) & (1u << CTR_PLACE_BOTTOM)) || !CtrDrawpath_keptShown(renderer)) return;
    m0bStepKeep.age = 0;
    m0bStepKeep.gen = m->battle.gen;
    m0bStepKeep.kept++;
}
static bool m0bStopping; // the entry or run ends: the leave must not open another Draw
M0B_CODE void CtrM0b_leave(void) {
    m0bStepOff(); // the room draw starts: the frame's reads are the room draw's own (m0bCapture)
    M0b* m = m0bState;
    // A run that is stopped from outside (the emulator's) never reaches the exit: its counter rows, once its bench is
    // over and its counted frames have stopped (m0bRulePmuDumpAtLeave; never once a frame).
    static uint32_t pmuAtLastLeave;
    if (m0bRulePmuDumpAtLeave(m0bPmuN, pmuAtLastLeave, CtrBench_running())) m0bPmuDump();
    pmuAtLastLeave = m0bPmuN;
    if (m0bLift != 0 || m0bMode == M0B_PROBES) m0bfReport();
    if (m0bMode == M0B_PROBES && m0bPlainFrame()) return;
    if (!m0bStopping && m0bDpViews()) return;
#ifdef COMPOSE_ASR_STAR
    if (CtrM0b_asrWatch) m0bAsrScope(m, false);
#endif
    if (m == nullptr || !m->asked) { if (m0bStopping || (M0B_PLAY_LATCHED() && !m0bDpLost(m))) M0B_PLAY_LEAVE(); return; }
    M0B_PLAY_STANDS(m); // a retry's interval its draw left standing: the leave's ends below are not its loss
    m0bEnd();
    m0bhDrop(m, "the battle is left");
    m0bReport(m);
    if (m0bStopping || !M0B_PLAY_LATCHED() || !m0bDpLost(m)) M0B_PLAY_LEAVE(); // kept only over a target loss
#ifdef CTRPORT_TWOCAM
    m0bTcReport(); // the cameras' counts (after the play leave: test_m0b_play reads m0bReport and the leave together)
#endif
    m0bhReport(m);
    M0B_DUAL_REPORT();
    m->asked = false;
    m->admitted = false;
    m->live = false;
    m->lingers = false; // the battle is left (a room change, a restart): no copy outlives it
    CtrM0b_lingerDue = false;
    Compose_lingerClear(&m->pool);
#ifdef CTRPORT_FLIGHT_PLAY
    m0bTailClear(); // nor any tail
#endif
    m->excOn = false; // and no excursion record (the next admission zeroes them)
#ifdef COMPOSE_G45_RAIN
    m0bG45RainReset();
#endif
    m0bHooks(m);
}

// The run's exit (__wrap_CtrAptTrace_stop) can interrupt a frame of the draw path's door. Unlike at a room entry,
// there is no following present to close that frame: the stop releases its draw table and frame here. The leave then
// reports the battle without opening another frame.
static void m0bDpStop(void);

// The start of the run's exit, while the log is open: the open interval's frame end and counts, and the counters' rows.
// On the main thread only: _exit calls this too (z_trace_wake.c), and a forced leave can come from another thread
// while the main one is inside a frame. After main's exit both calls find nothing left to do.
void __real_CtrAptTrace_stop(void);
void __wrap_CtrAptTrace_stop(void);
M0B_CODE void __wrap_CtrAptTrace_stop(void) {
    if (threadGetCurrent() == nullptr) {
        m0bDpStop();
        m0bStopping = true;
        if (m0bWatch >= 0 && m0bWatch != 65535) m0bSiteRunPass(nullptr, m0bWatch, false);
#ifdef COMPOSE_ASR_STAR
        if (CtrM0b_asrWatch) m0bAsrScope(m0bState, false);
#endif
        CtrM0b_leave();
        m0bStopping = false;
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B) && !defined(CTRPORT_M0B_T1)
        nxAsrOrigReport();
#endif
#if defined(CTRPORT_QUICK_REPEAT) && !defined(CTRPORT_M0B_T1)
        void CtrQuick_spanReport(void);
        CtrQuick_spanReport();
#endif
        m0bGuardRoom(nullptr);
#ifdef CTR_WAVER_LAB
        CtrWaver_report("run");
#endif
#ifdef CTRPORT_PLAY_ADMISSION
        CtrPlay_reportFlight(m0bRunner);
#endif
        M0B_DUAL_EXIT();
        m0bPmuStop();
    }
    __real_CtrAptTrace_stop();
}

// The layer for a composed draw, through the existing route's own switch. In a frame of its seam route the draw's
// move is that route's projection move, made as its own bracket makes it (bsSRoute): taken back, the switch, applied.
static M0B_CODE void m0bLayer(Renderer* renderer, int32_t layer, bool moved) {
    Bs* bs = bsState.bs;
    if (!bs->seamActive) {
        bsplitSwitch(bs, renderer, layer);
        return;
    }
    BsS* s = (BsS*) (void*) (bs + 1);
    CtrRenderer_bs47Shift(renderer, 0.0f, s->keep);
    s->inst = bs->lastInst;
    s->object = bs->lastObject;
    s->move = moved ? 1 : 0;
    s->depth++;
    bsplitSwitch(bs, renderer, layer);
    s->depth--;
    bsSApply(renderer, bs, s);
}

static M0B_CODE int16_t m0bShort(float v) {
    return (int16_t) (v > 32000.0f ? 32000.0f : (-32000.0f > v ? -32000.0f : v));
}

// ===[ Stage A1 (compose_m0b = 9): the composer's pieces are the placement ]===
// Each game draw's pieces go, in order, to a backend through the place-a-piece interface (source/ctr_place_piece.h):
// the draw's context at its first bracket, a call a piece, its last bracket; a frame's start and its end. The backend
// here is backend 1: the existing route's plumbing and nothing more (m0bRuleB1, ctr_m0b_rule.h). It keeps that
// route's frame whole (its place, its present, its layers), so three kinds of draw stay that route's own:
//   - a clear, and a draw to a surface (the one PASS piece: drawn as the game asked);
//   - a draw that route's own state reads (its guard's, a cover's flash note): its entry draws it, and what it did
//     is read back against the pieces (m0bAfter). Not the same place: a refusal;
//   - a cover's fill the adapter emits as that route notes it (stage A0's m0bFill).
// Every other draw is its pieces: the backend draws each or refuses, and a draw of no piece is drawn nowhere. A
// refusal ends the interval on the existing route (the frame's later draws go its way at once), with a line and a
// count by reason. Compare mode (compose_m0b = 1) asks the same questions of every draw and draws nothing by them:
// its count is what backend 1 would refuse, draw by draw, with no interval ended.
static const char* const m0bRefusalNames[M0B_REASONS - CTR_PLACE_NO_GROUP] = { "group", "transform", "x",     "y",  "clip", "ink",
                                                                               "alpha", "fill",      "replay", "op", "state", "gradient",
                                                                               "repeat", "capture", "capture-copy" };

typedef struct {
    M0bB1Frame frame;
    CtrPlaceDraw draw;
    uint32_t index; // the next piece's number in its draw
    int16_t cut;    // the arena layer's row cut that is on, 0 none
} M0bB1;
static M0bB1 m0bB1;

static M0B_CODE void m0bB1BeginFrame(Renderer* renderer, const CtrPlaceFrame* frame) {
    (void) renderer;
    (void) frame;
    const M0bPlace* f = &m0bState->place; // the existing route's frame, as its room draw's start made it
    m0bB1.frame.topDy = f->topDy;
    m0bB1.frame.band = f->band;
    m0bB1.frame.lift = f->seam != 0 ? (int16_t) -f->bottomDy : 0;
    m0bB1.cut = 0;
}
static M0B_CODE uint32_t m0bB1BeginDraw(Renderer* renderer, const CtrPlaceDraw* draw) {
    (void) renderer;
    m0bB1.draw = *draw;
    m0bB1.index = 0;
    return CTR_PLACE_PIECES; // (never a draw whole: each piece is asked)
}
static M0B_CODE void m0bB1Cut(Renderer* renderer, int32_t cut) {
    if (cut == m0bB1.cut) return;
    if (m0bB1.cut != 0) bsRClip17_0(renderer, 0); // the renderer keeps the first cut: off before another
    if (cut != 0) bsRClip17_0(renderer, cut);
    m0bB1.cut = (int16_t) cut;
}
static M0B_CODE uint32_t m0bB1Piece(Renderer* renderer, const CtrPlacePiece* piece) {
    M0bB1Do todo;
    uint32_t answer = m0bRuleB1(&m0bB1.frame, &m0bB1.draw, m0bB1.index++, piece, &todo);
    if (answer != CTR_PLACE_EMIT || todo.layer == M0B_L_NONE) return answer;
    m0bB1Cut(renderer, 0); // a cut is the arena layer's, set once that layer is bound
    m0bLayer(renderer, todo.layer == M0B_L_TOP ? BS_TOP : BS_BOTTOM, todo.moved != 0);
    m0bB1Cut(renderer, todo.cut);
    return CTR_PLACE_EMIT;
}
static M0B_CODE void m0bB1EndDraw(Renderer* renderer) {
    m0bB1Cut(renderer, 0);
}
static M0B_CODE void m0bB1EndFrame(Renderer* renderer) {
    m0bB1Cut(renderer, 0);
}
static const CtrPlaceBackend m0bBackend1 = { "1 (the existing route's plumbing)", m0bB1BeginFrame, m0bB1BeginDraw, m0bB1Piece, m0bB1EndDraw,
                                             m0bB1EndFrame };

// ===[ Touch on the shown frame (the rule is ctr_m0b_rule.h's m0bRuleTouch*) ]===
// The maps of the composed frame on the screens, for the stylus: z_battlesplit.c's CtrLayout_bottomView and
// CtrLayout_bottomSeam ask CtrM0b_touchView and CtrM0b_touchSeam before they answer from the route's place. Kept at the
// room draw's end (m0bTouchDone, from CtrM0b_left on each of its paths, before the stand-in Bs is released), shown at
// the present (from CtrM0b_present, then CtrM0b_touchPresent). Only a successful present publishes the maps.
// What the stylus does while the options menu is up: main.c gives the game no input then and battletouch lets every
// press go (its `enabled` is false); the paused presents draw no room, so the maps of the frame on the screens stay,
// and the first pen after the menu closes maps through them.
static M0bTouch m0bTouchShown;
// Display ownership is independent of the touch map (Omega has none).
static bool m0bFpsBottomShown;
M0B_CODE bool CtrM0b_fpsBottomShown(void) { return m0bFpsBottomShown; }
static M0B_CODE void m0bTouchDone(const M0b* m) {
    bool composed = m != nullptr && m->live && m->composed && m0bMode == M0B_PLACED && m->backend != nullptr && m->backend != &m0bBackend1;
    m0bRuleTouchDrawn(&m0bTouchShown, composed ? &m->frame : nullptr, composed);
}
M0B_CODE void CtrM0b_touchPresent(Renderer* renderer) {
    bool skipped = renderer != nullptr && CtrRenderer_frameSkipped(renderer);
    if (!skipped && (m0bTouchShown.whole || m0bTouchShown.drawn != M0B_TOUCH_NONE))
        m0bFpsBottomShown = m0bTouchShown.whole;
    if (bsState.bs != nullptr)
        bsQuickPresentedE(renderer, skipped, m0bTouchShown.whole, m0bState != nullptr ? m0bState->battle.room : -1,
                          m0bState != nullptr && m0bState->place.entry != 0);
    bool split = (bsState.armed && bsState.bs != nullptr) || m0bTouchShown.whole ||
                 ((skipped || m0bTouchShown.drawn == M0B_TOUCH_NONE) && m0bTouchShown.shown != 0);
    m0bRuleTouchPresent(&m0bTouchShown, split, skipped);
}
M0B_CODE void CtrM0b_presented(bool whole) {
    m0bTouchShown.whole = whole;
}
M0B_CODE bool CtrM0b_touchShown(void) {
    return m0bTouchShown.shown != 0;
}
M0B_CODE bool CtrM0b_touchView(float perPx, float* roomX0, float* roomY0) {
    return m0bRuleTouchView(&m0bTouchShown, perPx, roomX0, roomY0);
}
M0B_CODE int32_t CtrM0b_touchSeam(int32_t* seamY, int32_t* lift) {
    int32_t seam = 0, rows = 0, k = m0bRuleTouchSeam(&m0bTouchShown, &seam, &rows);
    if (k > 0 && seamY != nullptr) *seamY = seam;
    if (k > 0 && lift != nullptr) *lift = rows;
    return k;
}

// The backend of an interval: backend 1, or with compose_m0b_backend = 2 the emitter's when the build has one.
static M0B_CODE const CtrPlaceBackend* m0bBackendPick(void) {
    if (m0bBackendAsked == 2 && &CtrPlace_emitter != nullptr) return &CtrPlace_emitter;
    return &m0bBackend1;
}

// The census of backend 2 (compose_m0b = 1 with compose_m0b_backend = 2, a drawpath build): compare mode asks the draw
// path what it would do with every piece (CtrDrawpath_ask: nothing is drawn, the existing route draws every frame),
// and no frame is left out for its kind. Counted since the last report: the frames of a kind backend 2 leaves to the
// existing route (M0B_FRAME_NEED: the kinds' bits together), the frames of a kind that is the existing route's own
// fact alone (asked about all the same, as backend 2 draws them), the frames and draws with a refused piece, the draws by call, the
// pieces by the draw path's kind (its DP_*; the last: a pass or no kind), drawn and refused, and what a later stage
// has to answer for: the draws of a call that can be made once with more than one piece, the draws whose resolver
// extends, the top pieces whose clip holds columns beside the game's 320, and the pieces moved by part of a pixel
// (the projection's part of a move).
uint32_t CtrDrawpath_ask(const CtrPlaceDraw* draw, const CtrPlacePiece* piece, uint32_t emitted, uint32_t* kind) __attribute__((weak));
const char* CtrDrawpath_kindName(uint32_t kind) __attribute__((weak));
#define M0B_CENSUS_CALLS 8u
#define M0B_CENSUS_KINDS 7u
typedef struct {
    uint32_t frames, kindFrames, kinds, refusedFrames, refusedDraws, once, extend, wide, part, oldFrames, oldKinds;
    uint32_t calls[M0B_CENSUS_CALLS];
    uint32_t pieces[M0B_CENSUS_KINDS][2];
    bool frameRefused;
} M0bCensus;
static M0bCensus m0bCensus;
static M0B_CODE bool m0bCensusOn(void) {
    return m0bBackendAsked == 2 && &CtrPlace_emitter != nullptr && CtrDrawpath_ask != nullptr && CtrDrawpath_kindName != nullptr;
}
static M0B_CODE void m0bCensusReport(const M0b* m) {
    M0bCensus* n = &m0bCensus;
    if (m0bMode != 1 || !m0bCensusOn() || n->frames == 0) return;
    logInfo("m0bq: census room %d group %d backend 2: %u frames (%u of a kind left to the existing route, kinds %u), %u frames and %u draws with a refused piece; calls: sprite %u text %u rect %u primitive %u tiled %u surface %u clear %u other %u; once with more pieces %u, extends %u, top clips past the 320 columns %u, moves by part of a pixel %u; old-route facts (not refusing): %u frames, kinds %u\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) n->frames, (unsigned) n->kindFrames, (unsigned) n->kinds,
            (unsigned) n->refusedFrames, (unsigned) n->refusedDraws, (unsigned) n->calls[0], (unsigned) n->calls[1], (unsigned) n->calls[2],
            (unsigned) n->calls[3], (unsigned) n->calls[4], (unsigned) n->calls[5], (unsigned) n->calls[6], (unsigned) n->calls[7],
            (unsigned) n->once, (unsigned) n->extend, (unsigned) n->wide, (unsigned) n->part, (unsigned) n->oldFrames, (unsigned) n->oldKinds);
    char line[256];
    int used = 0;
    for (uint32_t k = 0; M0B_CENSUS_KINDS > k && (int) sizeof(line) - 40 > used; k++)
        used += snprintf(line + used, sizeof(line) - (size_t) used, " %s %u/%u", CtrDrawpath_kindName(k), (unsigned) n->pieces[k][0],
                         (unsigned) n->pieces[k][1]);
    logInfo("m0bq: census room %d group %d pieces by kind (it would draw/refuse):%s\n", (int) m->battle.room, (int) m->battle.group, line);
    memset(n, 0, sizeof(*n));
}

// A finished group run's pieces, for a backend that draws groups (CtrPlaceFrame.groupPieces): the composer's.
// Every group run's end (m0bGroupPieces, the pack's runs and the fixture's): a line for the call, then one a copy
// (a picture check reads them): the run's first and last sequences, the fixture's object (-1:
// the pack's run), the mask and the bounds the backend passed; each copy's panel, whole-pixel move, clip (panel
// pixels), alpha and the call's source (PC pixels).
typedef struct {
    bool open;
    uint32_t mask, first, last;
} M0bGroupRun;
static M0bGroupRun m0bGr; // the run the pieces handed to the backend make (m0bPlacePiece)
static M0B_CODE void m0bGroupSay(const M0b* m, uint32_t first, uint32_t last, int32_t object, uint32_t mask, const int16_t bounds[4],
                                 const CtrPlacePiece* out, uint32_t n, const int16_t source[4]) {
    logInfo("m0bg: frame %u: run %u-%u object %d mask %u box %d,%d-%d,%d: %u copies\n", (unsigned) m->epoch, (unsigned) first,
            (unsigned) last, (int) object, (unsigned) mask, (int) bounds[0], (int) bounds[1], (int) bounds[2], (int) bounds[3], (unsigned) n);
    for (uint32_t k = 0; n > k; k++) {
        const CtrPlacePiece* c = &out[k];
        bool part = c->m[4] != (float) (int32_t) c->m[4] || c->m[5] != (float) (int32_t) c->m[5]; // dx, dy below are cut to whole
        logInfo("m0bg: frame %u: run %u copy %u: panel %u dx %d dy %d clip %d,%d-%d,%d alpha %u source %d,%d-%d,%d%s\n", (unsigned) m->epoch,
                (unsigned) first, (unsigned) k, (unsigned) c->panel, (int) c->m[4], (int) c->m[5], (int) c->clip[0], (int) c->clip[1],
                (int) c->clip[2], (int) c->clip[3], (unsigned) c->alpha, (int) source[0], (int) source[1], (int) source[2], (int) source[3],
                part ? " part" : "");
    }
}

// The group fixture's answer for its run (mask 1): one copy, the run's first replaced piece's panel, whole-pixel move
// and clip, at alpha P; its source the run's bounds within that clip taken back to PC pixels. A line a call.
static M0B_CODE uint32_t m0bFgPieces(const M0b* m, const int16_t bounds[4], CtrPlacePiece* out, int16_t source[4]) {
    M0bFakeGroup* g = &m0bFg;
    if (!g->open) {
        logInfo("m0bg: frame %u: a mask 1 run's end with no run of the fixture's: nothing shown\n", (unsigned) m->epoch);
        source[0] = source[1] = source[2] = source[3] = 0;
        return 0;
    }
    const CtrPlacePiece* c = &g->copy;
    int32_t dx = (int32_t) c->m[4], dy = (int32_t) c->m[5];
    int32_t s0 = c->clip[0] - dx, s1 = c->clip[1] - dy, s2 = c->clip[2] - dx, s3 = c->clip[3] - dy;
    source[0] = (int16_t) (bounds[0] > s0 ? bounds[0] : s0);
    source[1] = (int16_t) (bounds[1] > s1 ? bounds[1] : s1);
    source[2] = (int16_t) (s2 > bounds[2] ? bounds[2] : s2);
    source[3] = (int16_t) (s3 > bounds[3] ? bounds[3] : s3);
    if (source[0] > source[2]) source[2] = source[0];
    if (source[1] > source[3]) source[3] = source[1];
    out[0] = *c;
    m0bGroupSay(m, g->first, g->last, g->object, 1u, bounds, out, 1u, source);
    g->open = false;
    m0bGr.open = false;
    return 1;
}

// A draw's piece as the group fixture gives it (m0bPlacePiece): 0 as it is, 1 replaced by the fixture's GROUP piece,
// or CTR_PLACE_NO_GROUP (the replaced piece moves by part of a pixel: refused).
static M0B_CODE uint32_t m0bFgPiece(const M0b* m, const Renderer* renderer, const M0bDraw* d, uint32_t index, CtrPlacePiece* p) {
    M0bFakeGroup* g = &m0bFg;
    if (p->panel == CTR_PLACE_GROUP && p->group == 1u && !g->foreign) {
        g->foreign = true;
        logInfo("m0bg: frame %u sequence %u: the pack's own group mask 1 while the fixture answers mask 1\n", (unsigned) m->epoch,
                (unsigned) d->res.sequence);
    }
    const Instance* inst = renderer->runner->vmContext->currentInstance;
    if (inst == nullptr || (inst->objectIndex != m0bFakeGroupObject && (0 > m0bFakeGroupObject2 || inst->objectIndex != m0bFakeGroupObject2)) ||
        d->res.count != 1u || index != 0 || p->op != CTR_PLACE_TRANSLATE || p->panel > CTR_PLACE_BOTTOM)
        return 0;
    uint32_t seq = d->res.sequence;
    bool run = g->open && seq == g->last + 1u;
    if (p->m[4] != (float) (int32_t) p->m[4] || p->m[5] != (float) (int32_t) p->m[5]) {
        logInfo("m0bg: frame %u run %u: the replaced piece moves by part of a pixel (dx %d.%02d dy %d.%02d): refused\n", (unsigned) m->epoch,
                (unsigned) (run ? g->first : seq), (int) p->m[4], (int) (fabsf(p->m[4] - (float) (int32_t) p->m[4]) * 100.0f), (int) p->m[5],
                (int) (fabsf(p->m[5] - (float) (int32_t) p->m[5]) * 100.0f));
        return CTR_PLACE_NO_GROUP;
    }
    if (!run) {
        g->open = true;
        g->differs = g->foreign = g->mixed = false;
        g->object = inst->objectIndex;
        g->first = seq;
        g->copy = *p;
        g->copy.alpha = m0bGroupFault != 0 ? (uint8_t) (255u - m0bFakeGroup) : m0bFakeGroup;
        g->copy.group = 0;
        g->copy.flags &= (uint8_t) ~CTR_PLACE_ALPHA_CALL;
    } else if (inst->objectIndex != g->object && !g->mixed) {
        g->mixed = true;
        logInfo("m0bg: frame %u run %u: draw %u of object %d follows the run's object %d: one run (one mask), the run's answer is the first's\n",
                (unsigned) m->epoch, (unsigned) g->first, (unsigned) seq, (int) inst->objectIndex, (int) g->object);
    } else if (!g->differs && (p->panel != g->copy.panel || p->m[4] != g->copy.m[4] || p->m[5] != g->copy.m[5] ||
                               memcmp(p->clip, g->copy.clip, sizeof(p->clip)) != 0)) {
        g->differs = true;
        logInfo("m0bg: frame %u run %u: draw %u is placed otherwise than the run's first: the run's answer is the first's\n",
                (unsigned) m->epoch, (unsigned) g->first, (unsigned) seq);
    }
    g->last = seq;
    int32_t dx = (int32_t) p->m[4], dy = (int32_t) p->m[5];
    p->panel = CTR_PLACE_GROUP;
    p->group = 1;
    p->alpha = 255;
    p->flags &= (uint8_t) ~CTR_PLACE_ALPHA_CALL;
    p->clip[0] = (int16_t) (p->clip[0] - dx);
    p->clip[1] = (int16_t) (p->clip[1] - dy);
    p->clip[2] = (int16_t) (p->clip[2] - dx);
    p->clip[3] = (int16_t) (p->clip[3] - dy);
    p->m[4] = p->m[5] = 0.0f;
    return 1;
}

static M0B_CODE uint32_t m0bGroupPieces(void* producer, uint32_t mask, const int16_t bounds[4], CtrPlacePiece* out, int16_t source[4]) {
    M0b* m = (M0b*) producer;
    if (m0bFakeGroup != 0 && mask == 1u) return m0bFgPieces(m, bounds, out, source);
    ComposeRect box = { bounds[0], bounds[1], bounds[2], bounds[3] }, from = { 0, 0, 0, 0 };
    ComposePiece pieces[COMPOSE_MAX_GROUP];
    uint32_t n = Compose_groupPieces(&m->frame, mask, &box, pieces, &from);
    if (n > COMPOSE_MAX_GROUP) n = COMPOSE_MAX_GROUP;
    for (uint32_t k = 0; n > k; k++) m0bRulePiece(&pieces[k], &out[k]);
    source[0] = from.x0;
    source[1] = from.y0;
    source[2] = from.x1;
    source[3] = from.y1;
    bool run = m0bGr.open && m0bGr.mask == mask;
    m0bGroupSay(m, run ? m0bGr.first : 0u, run ? m0bGr.last : 0u, -1, mask, bounds, out, n, source);
    m0bGr.open = false;
    return n;
}

// A refusal: its count, and its line (compare mode: a line for each new kind, to a most).
static void m0bCaptureFallback(uint32_t reason, int32_t frame);

static M0B_CODE void m0bRefuse(M0b* m, const Renderer* renderer, const M0bDraw* d, uint32_t reason, uint32_t index) {
    if (CTR_PLACE_NO_GROUP > reason || reason >= M0B_REASONS) reason = CTR_PLACE_NO_OP;
    m->refusals[reason - CTR_PLACE_NO_GROUP]++;
    if (d == nullptr) m0bCaptureFallback(reason, (int32_t) renderer->runner->frameCount);
    bool placed = m0bMode == M0B_PLACED;
    if (placed) {
        if (m->refused != 0) return;
        m->refused = (uint8_t) reason;
#if defined(CTRPORT_HGSKIP)
        if (m0bHgsFrame == m0bGameFrame()) m0bHgsLateSay("a draw was refused", m0bRefusalNames[reason - CTR_PLACE_NO_GROUP]);
#endif
#ifdef CTRPORT_DRAWPATH
        m0bhRejectDisplay(m, d != nullptr ? d->res.sequence : m->sequence, m0bRefusalNames[reason - CTR_PLACE_NO_GROUP]);
#endif
#ifdef CTRPORT_PLAY_ADMISSION
        const CtrFlightEncounter* flight = CtrPlay_flight(renderer->runner);
        if (m->quietFlightAdmission && flight && !CtrFlight_logFallback(flight->unexpectedEnds + 1)) return;
#endif
    } else if (d != nullptr) {
        uint32_t key = ((uint32_t) d->object << 16 | (uint32_t) d->call << 8 | reason) + 1u;
        for (uint32_t k = 0; M0B_SEEN > k; k++) {
            if (m->refusedSeen[k] == key) return;
        }
        if (m->refusedLines >= M0B_SEEN) return;
        m->refusedSeen[m->refusedLines++] = key;
    }
    if (d == nullptr) return; // A capture has no draw piece to report.
    const DataWin* dw = renderer->dataWin;
    const char* name = dw != nullptr && dw->objt.count > d->object ? dw->objt.objects[d->object].name : nullptr;
    static const ComposePiece emptyPiece;
    bool missing = index >= d->res.count || index >= COMPOSE_MAX_PIECES;
    const ComposePiece* p = missing ? &emptyPiece : &d->res.pieces[index];
    logInfo("m0bq: %s room %d group %d frame %u (game frame %d) draw %u: %s call %d, piece %u of %u: %s (panel %d op %d alpha %d at %d.%02d,%d.%02d clip %d,%d-%d,%d; ink %u box %d,%d-%d,%d; band %d top %d lift %d)\n",
            placed ? "refused" : "would refuse", (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch,
            (int) renderer->runner->frameCount, (unsigned) d->res.sequence, name != nullptr ? name : bsUnnamed, (int) d->call, (unsigned) index,
            (unsigned) d->res.count, m0bRefusalNames[reason - CTR_PLACE_NO_GROUP], (int) p->panel - missing,
            (int) p->op - missing, (int) p->alpha - missing, (int) p->dx,
            (int) (fabsf(p->dx - (float) (int) p->dx) * 100.0f), (int) p->dy,
            (int) (fabsf(p->dy - (float) (int) p->dy) * 100.0f), (int) p->clipRect.x0,
            (int) p->clipRect.y0, (int) p->clipRect.x1, (int) p->clipRect.y1,
            (unsigned) d->ink, (int) m0bShort(d->pc[0]), (int) m0bShort(d->pc[1]), (int) m0bShort(d->pc[2]), (int) m0bShort(d->pc[3]),
            (int) m->place.band, (int) m->place.topDy, m->place.seam != 0 ? (int) -m->place.bottomDy : 0);
}

// A refusal the adapter makes itself, before the backend is asked of any piece: a gradient part (drawSpritePartColor,
// m0bGradient) under a resolver that reflects. Its entry draws the call's own part under each piece, but the mirrored
// copies such a piece shows outside the PC view are m0bPartCopies', which draws one colour, so the picture would lose
// the copies' gradient. M0B_NO_GRADIENT, or 0; the first of a log period says its line.
static uint8_t m0bGradient; // m0bDrawSpritePartColor's draw is being made
static M0B_CODE uint32_t m0bOwnRefusal(M0b* m, const Renderer* renderer, M0bDraw* d) {
    if (d->extend != COMPOSE_EXTEND_REFLECT || m0bGradient == 0) return 0;
    if (m->refusals[M0B_NO_GRADIENT - CTR_PLACE_NO_GROUP] == 0)
        logInfo("m0bq: room %d group %d frame %u: a gradient part under a reflecting resolver: its copies are one colour, refused (game frame %d; M0B_REFLECT_GRADIENT)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (int) m0bGameFrame());
    d->refuse = M0B_NO_GRADIENT;
    m0bRefuse(m, renderer, d, M0B_NO_GRADIENT, 0);
    return M0B_NO_GRADIENT;
}

// The draws one piece of a draw's answer makes: 1 for a piece that does not repeat; for a REPEAT
// piece (compose.h COMPOSE_PIECE_REPEAT) every copy Compose_repeatCopies lists over the call's PC rows, into m0bRep,
// which holds that piece's copies until the next piece's are asked. Each is drawn as m0bDrawPiece makes it.
static ComposeRepeatCopy m0bRep[COMPOSE_REPEAT_MOST];
_Static_assert(COMPOSE_MAX_PIECES * COMPOSE_REPEAT_MOST < 256, "a draw's piece calls are a CtrPlaceDraw.pieces byte");
static M0B_CODE uint32_t m0bPieceDraws(const M0b* m, const M0bDraw* d, uint32_t k) {
    const ComposePiece* p = &d->res.pieces[k];
    if ((p->flags & COMPOSE_PIECE_REPEAT) == 0) return 1;
    uint32_t n = Compose_repeatCopies(&m->frame, p, d->rows, m0bRep);
    return n > COMPOSE_REPEAT_MOST ? COMPOSE_REPEAT_MOST : n;
}
// Piece k as the interface's piece, with a fill's colour (the call's, or its one texel).
static M0B_CODE void m0bAsPiece(const M0b* m, const M0bDraw* d, uint32_t k, CtrPlacePiece* p) {
    m0bRulePiece(&d->res.pieces[k], p);
    if (p->op == CTR_PLACE_FILL) {
        p->fillKind = m->placeFill.fillKind;
        p->fillColor = m->placeFill.fillColor;
        p->fillAlpha = m->placeFill.fillAlpha;
        p->fillItem = m->placeFill.fillItem;
        p->fillU = m->placeFill.fillU;
        p->fillV = m->placeFill.fillV;
    }
}
// Draw j of piece k as the interface's piece: the piece (m0bAsPiece), or a REPEAT piece's copy j (m0bRuleRepeatCopy,
// after m0bPieceDraws for k; a REPEAT piece is a translated one, never a fill).
static M0B_CODE void m0bDrawPiece(const M0b* m, const M0bDraw* d, uint32_t k, uint32_t j, CtrPlacePiece* p) {
    const ComposePiece* c = &d->res.pieces[k];
    if ((c->flags & COMPOSE_PIECE_REPEAT) != 0) {
        (void) m0bRuleRepeatCopy(c, &m0bRep[j], p); // m0bRepeatRefusal has seen each copy draw
    } else {
        m0bAsPiece(m, d, k, p);
    }
    if (d->spriteAlpha && p->op == CTR_PLACE_TRANSLATE && p->panel <= CTR_PLACE_BOTTOM && p->m[3] == 1.0f && p->alpha != 255)
        p->flags |= CTR_PLACE_ALPHA_CALL;
}

// The renderer rounds the adjusted call once, after the original float and the piece byte are combined.
M0B_LEAN_IN float m0bSpritePieceAlpha(float alpha, uint32_t pieceAlpha) {
    if (pieceAlpha == 255 || !(alpha > 0.0f)) return alpha;
    return (float) ((alpha >= 1.0f ? 1.0 : (double) alpha) * pieceAlpha / 255.0);
}
// The draw made on a bound (m0bInkBound), for m0bInkChecked after it: its box's number and the bound (DrawPC's PC pixels).
static uint32_t m0bInkCheck;
static float m0bInkUnion[4];
// Backend 2's ink refusal (m0bRuleB2Top's CTR_PLACE_NO_INK) of a sprite whose box m0bDrawRoom could not prove because a
// decision the draw makes itself was still to come (a bound on this refusal path only). The union
// of its boxes under every answer of those decisions (CtrRenderer_m0bDrawBound, which reads the renderer's state and
// decides nothing) is the draw's ink (c->bounds, ink 15) for the pieces' test again (m0bPlaceWay); if they pass, also
// for the backend, and m0bInkChecked checks the draw's own box against it after the draw. The composer was told the
// box is unknown and that stands. False: no bound (NO_INK stands, the ink unknown).
static M0B_CODE bool m0bInkBound(M0b* m, const Renderer* renderer, const M0bSprite* spr, const M0bDraw* d, CtrPlaceDraw* c) {
    M0bPend* p = &m0bPend;
    if (m0bPendTaken == 0 || p->of != m0bPendTaken || p->item != spr->tpag || d->ink != 0 || d->extend != 0) return false;
    if (CtrRenderer_m0bDrawBound((Renderer*) renderer, p->item, p->part ? p->at : nullptr, p->ask, c->bounds, false) != 0) {
        c->ink = 15;
        return true;
    }
    m->inkUnbound++;
    memset(c->bounds, 0, sizeof(c->bounds));
    return false;
}
// After a draw made on a bound: its own box, now that the draw has made its decisions (DrawPC), must lie inside the
// bound (CtrRenderer_m0bDrawBound's check: 1 inside). Outside (2) is a fault of the bound (M0B_INK_BOUND_BROKEN),
// counted, never a fallback; a box DrawPC still cannot prove (0: the draw found no clean copy to take) is counted as
// not known. The first of either says its line.
static M0B_CODE void m0bInkChecked(const Renderer* renderer, M0b* m, const M0bDraw* d, uint32_t how) {
    M0bPend* p = &m0bPend;
    uint32_t of = m0bInkCheck;
    m0bInkCheck = 0;
    if (how != M0B_PIECES || d->refuse != 0) return; // not drawn on the bound
    uint32_t got = p->of == of ? CtrRenderer_m0bDrawBound((Renderer*) renderer, p->item, p->part ? p->at : nullptr, p->ask, m0bInkUnion, true) : 0;
    if (got == 1) {
        m->inkInside++;
        return;
    }
    if ((got == 2 ? m->inkOutside++ : m->inkUnchecked++) != 0) return;
    if (got == 2)
        logInfo("m0bq: draw %u, drawn on its ink bound: its box after the draw is not inside it (game frame %d; M0B_INK_BOUND_BROKEN)\n",
                (unsigned) d->res.sequence, (int) renderer->runner->frameCount);
    else
        logInfo("m0bq: (game frame %d) draw %u, drawn on its ink bound: its box after the draw is not known\n",
                (int) renderer->runner->frameCount, (unsigned) d->res.sequence);
}
// A draw with a REPEAT piece is drawn copy by copy, or refused whole before its first piece (M0B_NO_REPEAT, counted;
// the first of a log period says its line, M0B_REPEAT_REFUSED): a draw in which the composer refused a REPEAT piece
// (COMPOSE_WRITE_REFUSED, even with no piece left: never drawn in part, never counted as placed), a call that can be
// made once, a resolver that extends, and a draw backend 1's route entry makes itself (m0bRuleRepeatWhy); then a piece
// Compose_repeatCopies lists no copy of (the cull that kept it says one shows) and a copy m0bRuleRepeatCopy cannot say
// (not at a whole row, not a translated panel piece). A refusal here is the draw's `own`: the census counts it as a
// refused draw, and neither backend is given a piece of it (m0bPlaceWay).
static M0B_CODE uint32_t m0bRepeatRefusal(M0b* m, const Renderer* renderer, M0bDraw* d, bool primitive) {
    const ComposeResolved* res = &d->res;
    uint32_t count = res->count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res->count, at = 0;
    bool entry = d->why == M0B_WHY_GUARD || d->why == M0B_WHY_COVER || d->why == M0B_WHY_DETECTOR || d->why == M0B_WHY_CLASS;
    const char* why = m0bRuleRepeatWhy(res, primitive, d->extend != 0, entry && m->backend == &m0bBackend1, &at);
    for (uint32_t k = 0; count > k && why == nullptr; k++) {
        if ((res->pieces[k].flags & COMPOSE_PIECE_REPEAT) == 0) continue;
        at = k;
        uint32_t n = m0bPieceDraws(m, d, k);
        if (n == 0) why = "no copy listed";
        for (uint32_t j = 0; n > j && why == nullptr; j++) {
            CtrPlacePiece p;
            if (!m0bRuleRepeatCopy(&res->pieces[k], &m0bRep[j], &p)) why = "a copy off whole rows";
        }
    }
    if (why == nullptr) return 0;
    if (m->refusals[M0B_NO_REPEAT - CTR_PLACE_NO_GROUP] == 0)
        logInfo("m0bq: room %d group %d frame %u: a repeating piece (%s): its copies are not drawn, refused (game frame %d; M0B_REPEAT_REFUSED)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, why, (int) m0bGameFrame());
    d->refuse = M0B_NO_REPEAT;
    m0bRefuse(m, renderer, d, M0B_NO_REPEAT, at);
    return M0B_NO_REPEAT;
}

// The rows of a text call's ink, as the renderer's own string test bounds them (m0bRuleTextRows; ctr_renderer.c,
// drawTextImpl: the same font, lines and stride).
static M0B_CODE bool m0bTextRows(const Renderer* renderer, const M0bText* t, float y, float slack, float* top, float* bottom) {
    const DataWin* dw = renderer->dataWin;
    int32_t index = renderer->drawFont;
    if (t->text == nullptr || dw == nullptr || 0 > index || dw->font.count <= (uint32_t) index) return false;
    Font* font = &dw->font.fonts[index];
    int32_t length = (int32_t) strlen(t->text);
    if (length == 0) return false;
    float stride = 0.0f > t->separation ? TextUtils_lineStride(font) : t->separation / (font->scaleY != 0.0f ? font->scaleY : 1.0f);
    return m0bRuleTextRows(y, TextUtils_countLines(t->text, length), stride, (float) font->ascenderOffset, (float) font->maxGlyphHeight,
                           renderer->drawValign, t->yscale * font->scaleY, font->isSpriteFont, t->angle, slack, top, bottom);
}

// The way of one draw in stage A1 (the head of this section), after m0bBefore has the composer's answer and stage
// A0's reading of the existing route (d->why, d->layers): M0B_TODAY, M0B_L_BOTH (the fill m0bFill emits), or
// M0B_PIECES with the draw's context kept for its first bracket. `outside`: a clear, or a draw to a surface.
static M0B_CODE uint32_t m0bPlaceWay(M0b* m, const Renderer* renderer, M0bDraw* d, const ComposeOperands* op, const M0bSprite* spr,
                                     const M0bText* txt, bool outside, bool plain, bool primitive, uint32_t inkKind, const float* inkBox) {
    const ComposeResolved* res = &d->res;
    const ComposeFrame* fr = &m->frame;
    d->ink = 0;
    d->refuse = 0;
    d->route = 0;
    d->extend = 0;
    d->spriteAlpha = spr->whole == 1;
    d->pc[0] = d->pc[1] = d->pc[2] = d->pc[3] = 0.0f;
    if (outside) {
        // The existing entry makes this draw (a clear, a draw on a surface). A backend with a state of its own is
        // told first, by the draw's two brackets with no piece between: it leaves the renderer as that entry expects.
        if (m->backend != nullptr && m->backend != &m0bBackend1 && m->refused == 0) {
            CtrPlaceDraw* c = &m->placeDraw;
            memset(c, 0, sizeof(*c));
            c->sequence = res->sequence;
            c->object = 0xFFFFu;
            c->call = d->call;
            c->target = d->call == COMPOSE_CALL_CLEAR ? 0 : 1;
            c->alpha = m0bRuleDrawAlphaOf(d->alpha); // (a clear's entry gives none: 255)
            m->backend->beginDraw((Renderer*) renderer, c);
            m->backend->endDraw((Renderer*) renderer);
        }
        // The census's calls count a clear too: every clear is made here, so without this its column is always 0.
        // A draw on a surface is no draw of the application image's, and is not counted.
        if (m0bMode == 1 && m0bCensusOn() && d->call == COMPOSE_CALL_CLEAR) m0bCensus.calls[COMPOSE_CALL_CLEAR]++;
        return M0B_TODAY;
    }
    uint32_t count = res->count > COMPOSE_MAX_PIECES ? COMPOSE_MAX_PIECES : res->count;
    for (uint32_t k = 0; count > k; k++) m->list = m0bRuleList(m->list, &res->pieces[k]);
    m->listDraws++;
    m->listPieces += count;
    if (m->refused != 0) return M0B_TODAY; // the interval has ended: the existing route's frame from here on
    // The call's PC rows as the cull takes them (compose_cull.h Compose_repeatKept), for a REPEAT piece's copies;
    // every row when its bounds are not known (Compose_repeatDraws keeps to the rows a copy can show).
    d->rows[0] = -1.0e30f;
    d->rows[1] = 1.0e30f;
    if (op->boundsKind == COMPOSE_BOUNDS_ACTUAL) {
        d->rows[0] = (op->bounds[1] - fr->viewY) * fr->icy;
        d->rows[1] = (op->bounds[3] - fr->viewY) * fr->icy;
    }
    // The draw's ink, for the backend: the stored item's drawn bounds, including on a frame cover, or a text's rows.
    if (inkKind == COMPOSE_BOUNDS_ACTUAL) {
        d->ink = 15;
        d->pc[0] = (inkBox[0] - fr->viewX) / fr->cx;
        d->pc[1] = (inkBox[1] - fr->viewY) / fr->cy;
        d->pc[2] = (inkBox[2] - fr->viewX) / fr->cx;
        d->pc[3] = (inkBox[3] - fr->viewY) / fr->cy;
    } else if (d->call == COMPOSE_CALL_TEXT && plain) {
        float top = 0.0f, bottom = 0.0f;
        if (m0bTextRows(renderer, txt, op->y, 2.0f * fr->cy, &top, &bottom)) {
            d->ink = 2 | 8;
            d->pc[1] = (top - fr->viewY) / fr->cy;
            d->pc[3] = (bottom - fr->viewY) / fr->cy;
        }
    }
    // A resolver that extends: the entry makes the geometry under each piece (m0bTriangleMoved, m0bPartCopies), so
    // the bounds the composer was told bound nothing of what the backend is given.
    if (m->extendAny && m0bRuleExtends(m->extends, res->resolver)) {
        d->extend = (uint8_t) Compose_caseExtend(m->admission.interval, res->resolver);
        d->ink = 0;
    }
    if (((res->writes & COMPOSE_WRITE_CROSSES) || fr->observersRuntime) &&
        d->call == COMPOSE_CALL_TEXT && d->ink == (2 | 8))
        Compose_observeInkRows(fr, &d->res, d->pc[1], d->pc[3]);
    uint32_t own = m0bOwnRefusal(m, renderer, d);
    if (own == 0) own = m0bRepeatRefusal(m, renderer, d, primitive);
    CtrPlaceDraw* c = &m->placeDraw;
    c->sequence = res->sequence;
    c->instance = d->instance;
    c->object = d->object;
    c->call = d->call;
    c->target = 0;
    uint32_t draws = count;
    for (uint32_t k = 0; own == 0 && count > k; k++) draws += m0bPieceDraws(m, d, k) - 1u; // (COMPOSE_MAX_PIECES x COMPOSE_REPEAT_MOST < 256)
    c->pieces = (uint8_t) draws;
    c->ink = d->ink;
    c->once = primitive ? 1 : 0;
    c->moves = nullptr; // (the full entries give no moves: their pieces come one a call)
    c->extend = d->extend;
    c->alpha = m0bRuleDrawAlphaOf(d->alpha);
    memcpy(c->bounds, d->pc, sizeof(c->bounds));
    // A fill's colour, for the pieces that are one: the call's, and a sprite's texel under the view (its place in
    // the item's stored part; outside it the texel is clear and the fill paints nothing).
    m->placeFill.fillKind = CTR_PLACE_FILL_COLOR;
    m->placeFill.fillColor = spr->color;
    m->placeFill.fillAlpha = spr->alpha > 1.0f ? 1.0f : (0.0f > spr->alpha ? 0.0f : spr->alpha);
    m->placeFill.fillItem = -1;
    m->placeFill.fillU = m->placeFill.fillV = 0.0f;
    if ((res->writes & COMPOSE_WRITE_FILL) != 0 && d->call == COMPOSE_CALL_SPRITE && spr->tpag >= 0 && renderer->dataWin != nullptr &&
        renderer->dataWin->tpag.count > (uint32_t) spr->tpag) {
        const TexturePageItem* t = &renderer->dataWin->tpag.items[spr->tpag];
        int32_t u = 0, v = 0;
        m->placeFill.fillKind = CTR_PLACE_FILL_TEXEL;
        m->placeFill.fillItem = spr->tpag;
        if (m0bRuleTexel(op->x, op->y, spr->originX, spr->originY, spr->xscale, spr->yscale, t->boundingWidth, t->boundingHeight, m->view, &u, &v)) {
            m->placeFill.fillU = (float) (u - (int32_t) t->targetX);
            m->placeFill.fillV = (float) (v - (int32_t) t->targetY);
        } else {
            m->placeFill.fillU = m->placeFill.fillV = -1.0f;
        }
    }
    // The draw's pieces at its bracket (CtrPlaceDraw.list), for a backend that draws one call under several of them.
    // Not a draw with a REPEAT piece: it is drawn copy by copy (m0bDrawPiece), c->pieces counts the copies, and a list
    // of its pieces would give the backend a piece in place of each copy, past the list's end.
    // The backend then takes each copy as its piece call gives it.
    // The fake GROUP fixture rewrites the piece after the bracket.
    c->list = nullptr;
    uint32_t repeat = 0;
    for (uint32_t k = 0; count > k; k++) repeat |= res->pieces[k].flags & COMPOSE_PIECE_REPEAT;
    if (repeat == 0 && m0bMode == M0B_PLACED && m->backend != nullptr && m->backend != &m0bBackend1 && m0bFakeGroup == 0) {
        for (uint32_t k = 0; count > k; k++) m0bDrawPiece(m, d, k, 0, &m->placeList[k]);
        c->list = m->placeList;
    }
    if (m0bMode == 1 && m0bCensusOn()) {
        // Compare mode's count for backend 2: each piece asked of it, nothing drawn (the existing route draws the
        // frame). A draw counts once, under its first refused piece's reason; every piece counts under its kind.
        M0bCensus* n = &m0bCensus;
        uint32_t emitted = 0, first = own; // the adapter's own refusal is the draw's first
        n->calls[M0B_CENSUS_CALLS > d->call ? d->call : M0B_CENSUS_CALLS - 1u]++;
        if (c->once != 0 && count > 1u) n->once++;
        if (d->extend != 0) n->extend++;
        for (uint32_t k = 0; count > k; k++) {
            uint32_t draws = own != 0 ? 1u : m0bPieceDraws(m, d, k); // (refused by the adapter: once a piece)
            for (uint32_t j = 0; draws > j; j++) {
                CtrPlacePiece p;
                uint32_t kind = M0B_CENSUS_KINDS - 1u;
                if (own != 0) {
                    m0bAsPiece(m, d, k, &p);
                } else {
                    m0bDrawPiece(m, d, k, j, &p);
                }
                uint32_t got = CtrDrawpath_ask(c, &p, emitted, &kind);
                if (CTR_PLACE_NO_GROUP > got) {
                    uint32_t top = m0bRuleB2Top(c, &p); // the adapter's own refusal, before the draw path is asked (below)
                    if (top != CTR_PLACE_EMIT) got = top;
                }
                if (kind >= M0B_CENSUS_KINDS) kind = M0B_CENSUS_KINDS - 1u;
                n->pieces[kind][got >= CTR_PLACE_NO_GROUP ? 1 : 0]++;
                if (p.panel == CTR_PLACE_TOP && (40 > p.clip[0] || p.clip[2] > 360)) n->wide++;
                if (p.op == CTR_PLACE_TRANSLATE && ((float) (int32_t) p.m[4] != p.m[4] || (float) (int32_t) p.m[5] != p.m[5])) n->part++;
                if (got >= CTR_PLACE_NO_GROUP) {
                    if (first == 0) {
                        first = got;
                        d->refuse = (uint8_t) got;
                        m0bRefuse(m, renderer, d, got, k);
                    }
                } else if (p.op == CTR_PLACE_TRANSLATE) {
                    emitted++;
                }
            }
        }
        if (first == 0) {
            m->placedDraws++;
            m->placedPieces += count; if (res->dynamic && res->chainCut != 0) m->chainCutAt = m->chainCut != 0 ? m->chainCutAt : renderer->runner->frameCount, m->chainCut += res->chainCut;
            if (count == 0) m->placedEmpty++;
        } else {
            n->refusedDraws++;
            if (!n->frameRefused) n->refusedFrames++;
            n->frameRefused = true;
        }
        return M0B_TODAY;
    }
    if (m->backend != &m0bBackend1) { // another backend draws every piece, and says what it does not
        if (own != 0) return M0B_TODAY;
        // but a top piece whose clip reaches past the columns it shows, where the call may have ink: refused here,
        // before the draw begins (m0bRuleB2Top on each draw of each piece, before any is drawn), so no picture loses
        // those pixels silently. An ink refusal of a box that waits on the draw's own decision asks every piece again
        // on the bound of its answers (m0bInkBound), once; refused again, NO_INK stands (M0B_INK_BOUND_PAST, counted).
        uint32_t at = 0, got;
        bool bound = false;
    again:
        got = CTR_PLACE_EMIT;
        for (uint32_t k = 0; count > k && got == CTR_PLACE_EMIT; k++) {
            for (uint32_t j = 0, draws = m0bPieceDraws(m, d, k); draws > j && got == CTR_PLACE_EMIT; j++) {
                CtrPlacePiece p;
                m0bDrawPiece(m, d, k, j, &p);
                got = m0bRuleB2Top(c, &p);
                at = k;
            }
        }
        if (got == CTR_PLACE_NO_INK && !bound && (bound = m0bInkBound(m, renderer, spr, d, c))) goto again;
        if (bound && got != CTR_PLACE_EMIT) { // the bound still reaches past the columns shown
            m->inkStill++;
            c->ink = 0;
            memset(c->bounds, 0, sizeof(c->bounds));
            got = CTR_PLACE_NO_INK;
        } else if (bound) {
            d->ink = 15;
            memcpy(d->pc, c->bounds, sizeof(d->pc)); // (DrawPC's own PC pixels: a proved box's come through room units, within an ulp)
            memcpy(m0bInkUnion, c->bounds, sizeof(m0bInkUnion));
            m0bInkCheck = m0bPendTaken;
            if (8u > m->inkBounded++)
                logInfo("m0bq: room %d group %d: draw %u item %d: ink bound %d,%d-%d,%d (game frame %d; M0B_INK_BOUND)\n", (int) m->battle.room,
                        (int) m->battle.group, (unsigned) d->res.sequence, (int) spr->tpag, (int) m0bShort(c->bounds[0]),
                        (int) m0bShort(c->bounds[1]), (int) m0bShort(c->bounds[2]), (int) m0bShort(c->bounds[3]),
                        (int) renderer->runner->frameCount);
        }
        if (got != CTR_PLACE_EMIT) {
            d->refuse = (uint8_t) got;
            m0bRefuse(m, renderer, d, got, at);
            return M0B_TODAY;
        }
        m->placedDraws++;
        m->placedPieces += count; if (res->dynamic && res->chainCut != 0) m->chainCutAt = m->chainCut != 0 ? m->chainCutAt : renderer->runner->frameCount, m->chainCut += res->chainCut;
        return M0B_PIECES;
    }
    if (d->why == M0B_WHY_COMPOSED && d->layers == M0B_L_BOTH) return M0B_L_BOTH;
    M0bB1Frame f = { m->place.topDy, m->place.band, m->place.seam != 0 ? (int16_t) -m->place.bottomDy : 0 };
    if (d->why == M0B_WHY_GUARD || d->why == M0B_WHY_COVER || d->why == M0B_WHY_DETECTOR || d->why == M0B_WHY_CLASS) {
        // The route's entry draws it, and what it drew is read back against the pieces (m0bAfter): one layer with its
        // move (1), or, with no lift, both layers when the answer is one piece a panel and each is what a plain draw
        // on that panel's layer shows, unmoved and uncut (2).
        d->route = 1;
        if (count == 2 && f.lift == 0 && m->place.bottomDy == 0 && res->pieces[0].panel != res->pieces[1].panel) {
            d->route = 2;
            for (uint32_t k = 0; count > k; k++) {
                CtrPlacePiece p;
                M0bB1Do todo;
                m0bRulePiece(&res->pieces[k], &p);
                if (m0bRuleB1(&f, c, 0, &p, &todo) != CTR_PLACE_EMIT || todo.moved != 0 || todo.cut != 0) d->route = 1;
            }
        }
        return M0B_TODAY;
    }
    if (own != 0) return M0B_TODAY;
    // Backend 1's answer for each piece, asked before the first is drawn: a draw is drawn whole or not at all. (Each
    // draw of a REPEAT piece is one piece to the backend: `at` numbers them as it sees them.)
    for (uint32_t k = 0, at = 0; count > k; k++) {
        for (uint32_t j = 0, draws = m0bPieceDraws(m, d, k); draws > j; j++, at++) {
            CtrPlacePiece p;
            M0bB1Do todo;
            m0bDrawPiece(m, d, k, j, &p);
            uint32_t got = m0bRuleB1(&f, c, at, &p, &todo);
            if (got >= CTR_PLACE_NO_GROUP) {
                d->refuse = (uint8_t) got;
                m0bRefuse(m, renderer, d, got, k);
                return M0B_TODAY;
            }
        }
    }
    m->placedDraws++;
    m->placedPieces += count; if (res->dynamic && res->chainCut != 0) m->chainCutAt = m->chainCut != 0 ? m->chainCutAt : renderer->runner->frameCount, m->chainCut += res->chainCut;
    if (count == 0) m->placedEmpty++;
    return M0B_PIECES;
}

// A draw's brackets and pieces. m0bPlacePiece returns zero when the entry makes no call. Otherwise it returns
// the call's piece multiplier byte plus one, so even a zero-alpha piece can request an emitted call.
static M0B_CODE void m0bPlaceBegin(Renderer* renderer) {
    M0b* m = m0bState;
    m->groupLast = 0;
    m->backend->beginDraw(renderer, &m->placeDraw);
}
static M0B_CODE uint32_t m0bPlacePiece(Renderer* renderer, M0bDraw* d, uint32_t index, uint32_t copy) {
    M0b* m = m0bState;
    CtrPlacePiece p;
    m0bDrawPiece(m, d, index, copy, &p);
    if (m0bFakeGroup != 0 && m0bFgPiece(m, renderer, d, index, &p) == CTR_PLACE_NO_GROUP) {
        d->refuse = CTR_PLACE_NO_GROUP;
        m0bRefuse(m, renderer, d, CTR_PLACE_NO_GROUP, index);
        return 0;
    }
    if (p.panel == CTR_PLACE_GROUP) { // the run it makes, for its end's line (m0bGroupSay)
        uint32_t seq = d->res.sequence;
        m->groupLast = 1;
        if (m0bGr.open && m0bGr.mask == p.group && (seq == m0bGr.last || seq == m0bGr.last + 1u)) {
            m0bGr.last = seq;
        } else {
            m0bGr = (M0bGroupRun) { true, p.group, seq, seq };
        }
    }
    uint32_t got = m->backend->piece(renderer, &p);
    if (got == CTR_PLACE_EMIT) return (p.flags & CTR_PLACE_ALPHA_CALL) != 0 ? (uint32_t) p.alpha + 1u : 256u;
    if (got >= CTR_PLACE_NO_GROUP) { // refused with the draw begun: its earlier pieces stay drawn
        d->refuse = (uint8_t) got;
        m0bRefuse(m, renderer, d, got, index);
    }
    return 0;
}
static M0B_CODE void m0bPlaceEnd(Renderer* renderer) {
    m0bState->backend->endDraw(renderer);
}

// Only pieces actually emitted on the observer's map can erase a placement mismatch.
static M0B_CODE __attribute__((optimize("Os"))) void m0bCoverPiece(Renderer* renderer, M0b* m, const M0bDraw* draw,
                                                                  const float box[4]) {
    const ComposeFrame* frame = &m->frame;
    uint32_t map = m->readCoverMap, panel = frame->mapPanel[map];
    float dx = (float) (frame->mapDx[map] + frame->window[panel].game.x0), dy = frame->mapDy[map];
    ComposeCoverRect placed;
    if (CtrDrawpath_coverRect(renderer, panel, dx, dy, draw->coverItem, &placed)) {
        // The logical draw's source box precedes native projection and snapping. Filled rectangles include the far pixel.
        float far = draw->call == COMPOSE_CALL_RECT ? 1.0f : 0.0f;
        ComposeCoverRect source = {(box[0] - frame->viewX) / frame->cx, (box[1] - frame->viewY) / frame->cy,
                                   (box[2] + far - frame->viewX) / frame->cx, (box[3] + far - frame->viewY) / frame->cy};
        if (m->readCover.count == 0) m->readCoverInkCount = m->readInk.count;
        Compose_coverAdd(&m->readCover, source, placed, dx, dy, 255, true, true, true);
    }
}

static inline __attribute__((always_inline)) void m0bResetReadCover(ComposeReadCover* cover) {
    cover->count = 0;
    cover->mismatch = cover->unknown = cover->overflow = false;
}

static __attribute__((noinline)) void m0bReadCoverStart(M0b* m) {
    m->readCoverLive = true;
    m->readCoverMap = (uint8_t) __builtin_ctz(m->frame.observerMap[0]);
    m0bResetReadCover(&m->readCover);
    m->readInk.owner = &m->cls;
    m->readInk.count = 0;
    m->frame.readInk = &m->readInk;
}

__attribute__((optimize("Os")))
static M0B_CODE int32_t m0bCoverNote(M0b* m, const M0bDraw* draw, const M0bSprite* spr, uint32_t way) {
    if (draw->res.observerMissing || draw->res.observerUnknown) {
        Compose_coverMismatch(&m->readCover, draw->res.observerUnknown != 0);
        return -1;
    }
    if (way != M0B_PIECES || !m->readCover.mismatch || m->readCover.unknown || m->readCover.overflow ||
        draw->ink != 15 || draw->extend || draw->res.dynamic || draw->res.observerCrossing || spr->alpha < 1.0f)
        return -1;
    if (draw->call == COMPOSE_CALL_RECT && spr->whole == 2) return -2;
    if (draw->call != COMPOSE_CALL_SPRITE || spr->whole != 1 || spr->angle != 0.0f || spr->tpag < 0) return -1;
    for (uint32_t i = 0; i < m->coverItemCount; i++)
        if (m->coverItems[i] == (uint32_t) spr->tpag) return spr->tpag;
    return -1;
}

// A backend's refusal ends the interval (m0aread2's shared form; on the joined line through m0bEndInterval, which a
// playtest build counts, and a quiet flight admission counts without the line).
static M0B_CODE void m0bPlaceRefused(M0b* m, const char* reason) {
#ifdef CTRPORT_PLAY_ADMISSION
    if (m->quietFlightAdmission) m0bPlayFight.endsQuiet++;
    else
#endif
    logInfo("m0bq: room %d group %d frame %u: backend %s refused a piece (%s): the interval ends, the existing route takes over (game frame %d; M0B_BACKEND_REFUSED)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, m->backend->name, reason, (int) m0bGameFrame());
    m0bEndInterval(m, reason);
}

// The frame's end of drawing: the backend's, the piece list's line (compose_m0b_list = 1), and a refusal's end of the interval.
static M0B_CODE void m0bPlaceDone(M0b* m, Renderer* renderer) {
    if (m0bMode == M0B_PLACED && m->backend != nullptr && renderer != nullptr) m->backend->endFrame(renderer);
    if (m0bList != 0) {
        logInfo("m0bq: list room %d group %d frame %u (game frame %d): %u draws, %u pieces, %08x%s\n", (int) m->battle.room,
                (int) m->battle.group, (unsigned) m->epoch, renderer != nullptr ? (int) renderer->runner->frameCount : -1,
                (unsigned) m->listDraws, (unsigned) m->listPieces, (unsigned) m->list, m0bhHold.heldPass != 0 ? " (a held pass)" : "");
    }
    if (m0bMode == M0B_PLACED && m->refused != 0) m0bPlaceRefused(m, m0bRefusalNames[m->refused - CTR_PLACE_NO_GROUP]);
}

// One game draw, before it is drawn: the composer's answer and the way the draw goes (M0B_TODAY: the existing way;
// else the layer the composer's answer and the existing route agree on, M0B_L_TOP or M0B_L_ARENA).
// r: the bounds as the existing route's wrapper computes them. For the composer they are grown by `near` (left and
// top) and `far` (right and bottom) to hold the call's ink (a rectangle's far pixel, a line's width), and they are
// not actual at all while the game's world matrix moves the draw.
// A cover class draw whose answer has a fill: whether the adapter emits it (m0bRuleFill), and the fill kept for
// m0bFill. The cover test is the route's own (bsRouteAt), on the bounds its wrapper passes. Noted: as the route's
// flash code notes a draw (bsFlRect: a filled rectangle; bsFlSprite: a sprite at 10000 times its size or more), with
// room for the note. A sprite's fill is drawn from the one texel the call puts under the view: a quad's only, whose
// item is stored at its own size, and a texel that is stored (one in a trimmed frame's clear margin is not drawn by
// this code: the existing way).
static M0B_CODE uint32_t m0bFillWhy(M0b* m, const Renderer* renderer, const Bs* bs, uint32_t call, const M0bSprite* spr, uint32_t quad,
                                    const float* rt, const float* view, float x, float y, const ComposeResolved* res) {
    if ((res->writes & COMPOSE_WRITE_FILL) == 0) return M0B_WHY_COVER;
    bool covers = rt[2] >= rt[0] && bs->viewLeft + 1.0f >= rt[0] && bs->viewTop + 1.0f >= rt[1] && rt[2] + 1.0f >= bs->viewRight &&
                  rt[3] + 1.0f >= bs->viewBottom;
    bool noted = // the target is the application's image: the caller asked
                 ((call == COMPOSE_CALL_RECT && spr->whole == 2) ||
                  (call == COMPOSE_CALL_SPRITE && quad != 0 && spr->xscale >= 10000.0f));
    M0bFillCall f = { -1, 0.0f, 0.0f, spr->color, spr->alpha };
    if (noted && call == COMPOSE_CALL_SPRITE) {
        const TexturePageItem* t = &renderer->dataWin->tpag.items[spr->tpag]; // a quad's item is one of the table's (m0bQuad)
        int32_t u = 0, v = 0;
        noted = t->sourceWidth == t->targetWidth && t->sourceHeight == t->targetHeight &&
                m0bRuleTexel(x, y, spr->originX, spr->originY, spr->xscale, spr->yscale, t->boundingWidth, t->boundingHeight, view, &u, &v) &&
                u >= (int32_t) t->targetX && (int32_t) t->targetX + (int32_t) t->sourceWidth > u && v >= (int32_t) t->targetY &&
                (int32_t) t->targetY + (int32_t) t->sourceHeight > v;
        f.tpag = spr->tpag;
        f.sx = (float) (u - (int32_t) t->targetX);
        f.sy = (float) (v - (int32_t) t->targetY);
    }
    uint32_t why = m0bRuleFill(&m->place, res, covers, noted);
    if (why == M0B_WHY_COMPOSED && (m0bKeep & 64u) != 0) why = M0B_WHY_KEEP;
    if (why == M0B_WHY_COMPOSED) {
        m0bFillCall = f;
        m->filled++;
    } else {
        m->unfilled++;
    }
    return why;
}

// A lingering copy's draw (m0bLingerSprite): the copy and its slot while m0bBefore answers it, else nullptr. Its site
// is the copy's object in a Draw event, its instance the copy's, its landed bit the copy's own, and its answer
// Compose_lingerDraw's in place of Compose_resolve's: M0B_NOTHING when that is false (nothing drawn or committed).
static const ComposeLingerCopy* m0bLingerNow;
static uint32_t m0bLingerSlot;
#define M0B_NOTHING 0x40u
static void m0bLingerRefuse(M0b* m, const Runner* runner, uint32_t slot, uint32_t why, const char* what);
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
// lever1 stars (diag/ctr_lever1_stars.inc, m0bL1sOld): the copy's answer, resolved once by the copies' driver (its
// sequence taken), which m0bBefore takes in place of resolving the copy again; else nullptr.
static const ComposeResolved* m0bL1sHad;
#endif

// ===[ The composer's excursion contract (compose.h, "Composer excursion interface") ]===
// The inputs of the margin rule's upper-edge permission, for the sites the admitted interval tracks
// (Compose_motionKind): one zero-started ComposeExcursion per tracked live instance generation (M0bExc), zeroed at
// admission and on attack entry. At attack end (global.mnfight leaves 2: m0bRuleExcTurn), a consecutive sample can
// continue an open arc or establish an outward crossing from Bottom. Records are dropped at a destroy, an object
// change or a reused address or id (a new lifetime token). Each executed Step samples every live
// tracked generation once, after the Step and before its Draw, from the instance's own state and not from any draw
// (m0bExcSweep; Compose_excursionStep with the room row at PC row zero, the
// default draw's tight ink top and the motion rows of m0bRuleExcSweep), so a Step in which it draws nothing is no gap.
// An interval with a tracked site the sweep cannot read is refused (m0bRuleExcAdmits, M0B_MOTION_REFUSED). Each tracked
// resolve only reads its bit for that Step (Compose_excursionRead) into ComposeOperands.excursion, a held pass for the
// Step it holds. After an own draw commits, ink that meets its resolved Bottom clip is observed
// (Compose_excursionObserveBottom). Any input missing is a fault by its COMPOSE_MOTION_* reason: counted, named
// (M0B_MOTION_UNAVAILABLE), and the draw goes the existing way. Nothing here runs for an interval with no tracked site.
// The recorder's read of a tracked draw's operand (record format 2.13: kind 0x0073 EXCURSION, written
// before the tracked draw it names, with the recorder's own op sequence). Weak: a build without that recorder has none,
// and the adapter calls nothing. Called once per own tracked submission, before its resolve, and never on a held pass
// (the recorder's held passes reuse the op's record).
#ifdef CTRPORT_M0REC
typedef M0RecExcursion CtrM0bExcursionNote;
#else
typedef struct {
    uint32_t step;       // the executed Step whose Draw this is (runner->frameCount)
    int32_t room, group; // the admitted interval's
    uint32_t stage;      // the scene's stage the admission asked for
    uint32_t instance;   // the live instance's id
    uint32_t generation; // its record's lifetime token (nonzero); 0 when there is no record (then active is 2)
    uint16_t object;     // the effective resolver object (the draw's site object)
    uint8_t motionKind;  // Compose_motionKind: 1 sprite, 2 line, 3 skull, 4 instance
    uint8_t active;      // 0 or 1: the operand the resolve is given; 2 (M0REC_EXCURSION_SOURCE_ABSENT): a fault, no operand
} CtrM0bExcursionNote;
#endif
void CtrM0b_excursionNote(const CtrM0bExcursionNote* note) __attribute__((weak));
#define M0B_EXC_ABSENT 2u // M0REC_EXCURSION_SOURCE_ABSENT
static M0bLineEnds m0bLine; // the line entry's ends for this call, taken by m0bBefore

// Whether the live adapter can keep the contract for an interval: every input but the turn is its own, and the turn is
// global.mnfight, which must be readable. The short path's timing arms (5 and 6) pass no operand: they do not attest it.
static M0B_CODE uint8_t m0bExcCan(Bs* bs, Runner* runner) {
    if (m0bMode == M0B_LEAN || m0bMode == M0B_LEAN_RUNS) return 0;
    return bsPickGlobal(bs, runner, 1) >= 0 ? 1 : 0;
}

// The one game object whose instances draw as a site object: the site itself when it is a game object (an instance
// whose site no create row changed), else the create rows' object for it (compose_pack.h: every row that names a site
// names the same object). -1: none (a draw row's site, which a call and not an instance has).
static M0B_CODE int32_t m0bExcOwner(const M0b* m, uint32_t site) {
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    if (h->objectCount > site) return (int32_t) site;
    const ComposePackCreate* row = (const ComposePackCreate*) (const void*) (ComposePack_directory(h) + h->sceneCount);
    for (uint32_t i = 0; h->createCount > i; i++) {
        if (row[i].site == site) return (int32_t) row[i].object;
    }
    return -1;
}

// Whether a game object has a Draw event, its own or inherited (runner.c's findEventCodeIdAndOwner look-up): with one,
// the runner runs its code in place of the default draw (drawInstanceNormally).
static M0B_CODE bool m0bHasDraw(Runner* runner, int32_t object) {
    int32_t slot = EventSlotMap_lookup(&runner->eventSlotMap, EVENT_DRAW, DRAW_NORMAL);
    int32_t owner = -1;
    return slot >= 0 && ResolvedEventTable_lookup(&runner->eventTable, object, slot, &owner) >= 0;
}

// The drawSelf owners (m0bRuleExcAdmits' exceptions), by the kind their Draw event is read for. M0B_SELF_PLAIN: G80's
// obj_plusbomb (INSTANCE, m0bRuleDrawSelf; draw_sprite, at scale 1 and angle 0), in every m0b build (m0bg80 gated it on
// the recorder word until verified with New 3DS G80 recordings in Azahar. That check passed,
// so this arm no longer needs the recorder word.
// M0B_SELF_SKULL: G95's obj_gasterblaster (SKULL, m0bRuleDrawSkull; draw_sprite_ext at the instance's own scale and
// angle, the default draw's box). M0B_SELF_SPEAR: G92's spear (INSTANCE, m0bRuleDrawSpear; draw_sprite_ext at unit
// scale and the instance angle). Each needs the object to have a Draw event and to be named for the kind (M0B_SELF_*,
// ctr_m0b_rule.h).
static M0B_CODE uint8_t m0bDrawSelf(Runner* runner, int32_t own, uint32_t kind) {
    const char* name = runner->dataWin->objt.objects[own].name;
    if (kind == COMPOSE_MOTION_INSTANCE && m0bRuleDrawSelf(name)) return m0bHasDraw(runner, own) ? M0B_SELF_PLAIN : M0B_SELF_NONE;
    if (kind == COMPOSE_MOTION_INSTANCE && m0bRuleDrawSpear(name)) return m0bHasDraw(runner, own) ? M0B_SELF_SPEAR : M0B_SELF_NONE;
    if (kind == COMPOSE_MOTION_SKULL && m0bRuleDrawSkull(name)) return m0bHasDraw(runner, own) ? M0B_SELF_SKULL : M0B_SELF_NONE;
    return M0B_SELF_NONE;
}

// One tracked site object's answer (m0bRuleExcAdmits), and its owner object (-1: none).
static M0B_CODE uint32_t m0bExcAttest(const M0b* m, Runner* runner, uint32_t site, uint32_t kind, int32_t* own) {
    *own = m0bExcOwner(m, site);
    bool owner = *own >= 0 && runner->dataWin->objt.count > (uint32_t) *own;
    bool sited = owner && (m->sited[*own / 32] >> (*own % 32) & 1u) != 0;
    bool draw = owner && m0bHasDraw(runner, *own);
    return m0bRuleExcAdmits(kind, owner, sited, draw, draw && m0bDrawSelf(runner, *own, kind) != 0);
}

// At an admission the composer took: whether a tracked site has no per-Step source the sweep can read
// (m0bRuleExcAdmits). Each such site is said by its object, kind and reason; the interval goes the existing way.
static M0B_CODE bool m0bExcRefused(M0b* m, Bs* bs, Runner* runner) {
    static const char* const why[] = { "", "no per-Step source outside its draw (LINE or SKULL)", "no one game object draws it",
                                       "its object's draws are sited by call", "its object has a Draw event of its own or inherited",
                                       "more owner objects than the sweep keeps" };
    int32_t owners[M0B_EXC_OWNERS];
    uint32_t count = 0;
    bool refused = false;
    for (uint32_t o = 0, tracked = Compose_intervalTracks(m->admission.interval) & COMPOSE_TRACKS_MOTION; tracked != 0 && COMPOSE_MAX_OBJECTS > o; o++) {
        uint32_t k = Compose_motionKind(m->admission.interval, o);
        if (k == COMPOSE_MOTION_NONE) continue;
        int32_t own;
        uint32_t r = m0bExcAttest(m, runner, o, k, &own);
        bool owner = own >= 0 && runner->dataWin->objt.count > (uint32_t) own;
        bool listed = false;
        for (uint32_t i = 0; count > i; i++) listed |= owners[i] == own;
        if (r == M0B_MOTION_OK && !listed) {
            if (M0B_EXC_OWNERS > count) owners[count++] = own;
            else r = M0B_MOTION_FULL;
        }
        if (r == M0B_MOTION_OK) continue;
        refused = true;
        logInfo("m0bx: room %d group %d: tracked site object %u (%s) of motion kind %u: %s: the existing route (game frame %d; "
                "M0B_MOTION_REFUSED)\n",
                (int) bs->room, (int) bs->group, (unsigned) o, owner ? runner->dataWin->objt.objects[own].name : "?", (unsigned) k, why[r],
                (int) m0bGameFrame());
    }
    return refused;
}

#ifdef CTRPORT_M0REC
// The recorder's readiness (engine/src/cli/m0rec.h): asked once with the session's
// runner, before RUNINPUT and the first Step. True only when every tracked resolver of the pack this adapter composes
// with is attested by it (m0bExcAttest, as an admission asks, with the owners an interval keeps), and the arm keeps the
// excursion contract (m0bExcCan's: not the short path's timing arms, not the probes arm, not off). Each scene is
// tried with a synthetic source plan (its own play change, each frame's clear, motion); it never becomes the live interval.
// A scene that comes back ORIGINAL composes no draw, and one refused is unattested. Each thing that is not attested is
// said by name; the answer is latched (a later call returns it, said nothing more).
static M0B_CODE void m0bReadyNo(const char* why, int32_t room, int32_t group, uint32_t stage, int32_t object, const char* name,
                                uint32_t detail) {
    logInfo("m0bx: the recorder's motion source is not attested: %s (room %d group %d stage %u object %d (%s), %u) (game frame %d; "
            "M0B_MOTION_UNATTESTED)\n",
            why, (int) room, (int) group, (unsigned) stage, (int) object, name != nullptr ? name : "-", (unsigned) detail,
            (int) m0bGameFrame());
}
static int8_t m0bReady = -1; // CtrM0Rec_motionReady's latched answer (-1: not asked)
M0B_CODE bool CtrM0Rec_motionReady(const struct Runner* runner) {
    if (m0bReady >= 0) return m0bReady != 0;
    m0bReady = 0;
    M0b* m = runner != nullptr ? m0bGet() : nullptr;
    if (runner == nullptr || runner->dataWin == nullptr) {
        m0bReadyNo("no runner", -1, -1, 0, -1, nullptr, 0);
        return false;
    }
    if (m == nullptr) {
        m0bReadyNo("no memory for the adapter", -1, -1, 0, -1, nullptr, 0);
        return false;
    }
    if (m0bMode == 0 || m0bMode == M0B_LEAN || m0bMode == M0B_LEAN_RUNS || m0bMode == M0B_PROBES) {
        m0bReadyNo("the arm does not keep the excursion contract (compose_m0b)", -1, -1, 0, -1, nullptr, (uint32_t) m0bMode);
        return false;
    }
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr || m->pack == nullptr) {
        m0bReadyNo("no pack", -1, -1, 0, -1, nullptr, 0);
        return false;
    }
    if (m->admitted) {
        m0bReadyNo("asked during an admission", -1, -1, 0, -1, nullptr, 0);
        return false;
    }
    Runner* r = (Runner*) runner; // read alone: the event table and the objects' names
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    const ComposePackDir* dir = ComposePack_directory(h);
    CtrPackKey k = CtrPack_keyFor(r->dataWin);
    ComposeCapabilities caps = { { 400, 320 }, { 240, 240 }, { { 40, 0, 360, 240 }, { 0, 0, 320, 240 } },
                                 (uint16_t) CtrBattlesplit_hingeRows(), 1, 0 };
    ComposeSettings settings;
    memset(&settings, 0, sizeof(settings));
    settings.layout = COMPOSE_LAYOUT_SPLIT_A;
    settings.gamePanel = COMPOSE_PANEL_TOP;
    uint32_t scenes = 0, tracked = 0, unattested = 0;
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        if (dir[i].size == 0) continue;
        const ComposePackScene* sc = (const ComposePackScene*) (const void*) (m->pack + dir[i].offset);
        int32_t room = (int32_t) sc->room, group = sc->group == COMPOSE_PACK_ANY ? -1 : (int32_t) sc->group;
        ComposeIntervalKey key = { k.dataWinSize, k.gameId, k.timestamp, room, group, sc->stage, 0 };
        ComposeSourcePlan plan = { .probeVersion = M0B_PROBE_VERSION, .play = sc->play, .probesAvailable = ~(uint64_t) 0,
                                   .readsBounded = 1, .drawSites = 1, .baseline = COMPOSE_BASELINE_EACH_FRAME, .motion = 1 };
        ComposeLoans loans = { 0, { 0, 0, 0 } };
        ComposeMemory memory = { m->block, COMPOSE_ADMIT_BYTES, 3, { 0, 0, 0 } };
        ComposeAdmission a;
        memset(&a, 0, sizeof(a));
        Compose_admitIntervalCaption(m->decl, &key, &caps, &settings, &plan, &loans, &memory, &a);
        scenes++;
        if (a.route == COMPOSE_ROUTE_ORIGINAL) continue;
        if (a.route != COMPOSE_ROUTE_COMPOSED || a.interval == nullptr) {
            unattested++;
            m0bReadyNo("the scene is refused, so its resolvers are not seen", room, group, sc->stage, -1, nullptr, (uint32_t) a.reason);
            continue;
        }
        int32_t owners[M0B_EXC_OWNERS];
        uint32_t count = 0;
        for (uint32_t o = 0; COMPOSE_MAX_OBJECTS > o; o++) {
            uint32_t kind = Compose_motionKind(a.interval, o);
            if (kind == COMPOSE_MOTION_NONE) continue;
            tracked++;
            int32_t own;
            uint32_t why = m0bExcAttest(m, r, o, kind, &own);
            bool listed = false;
            for (uint32_t j = 0; count > j; j++) listed |= owners[j] == own;
            if (why == M0B_MOTION_OK && !listed) {
                if (M0B_EXC_OWNERS > count) owners[count++] = own;
                else why = M0B_MOTION_FULL;
            }
            if (why == M0B_MOTION_OK) continue;
            unattested++;
            bool named = own >= 0 && r->dataWin->objt.count > (uint32_t) own;
            m0bReadyNo("a tracked resolver this adapter does not attest (m0bRuleExcAdmits' reason)", room, group, sc->stage, (int32_t) o,
                       named ? r->dataWin->objt.objects[own].name : nullptr, why);
        }
    }
    m0bReady = unattested == 0 ? 1 : 0;
    logInfo("m0bx: the recorder's motion source: %s (%u scenes, %u tracked resolvers, %u not attested)\n",
            m0bReady != 0 ? "attested" : "NOT attested", (unsigned) scenes, (unsigned) tracked, (unsigned) unattested);
    return m0bReady != 0;
}
#endif

// At an admission: each tracked site object's bit and owner, the records zeroed, the turn as it stands.
static M0B_CODE void m0bExcAdmit(M0b* m, Bs* bs, Runner* runner) {
    memset(m->excTracked, 0, sizeof(m->excTracked));
    memset(m->exc, 0, sizeof(m->exc));
    memset(m->excHint, 0, sizeof(m->excHint));
    m->excOn = false;
    m0bHooks(m);
    m->excFirstActive = m->excLastActive = -1;
    m->excBorn = UINT32_MAX; // no sweep yet: no instance is this Step's newborn
    if (!m->admitted || m->admission.interval == nullptr) return;
    uint32_t kinds[COMPOSE_MOTION_INSTANCE + 1u] = { 0 };
    m->excOwners = 0;
    for (uint32_t o = 0, tracked = Compose_intervalTracks(m->admission.interval) & COMPOSE_TRACKS_MOTION; tracked != 0 && COMPOSE_MAX_OBJECTS > o; o++) {
        uint32_t k = Compose_motionKind(m->admission.interval, o);
        if (k == COMPOSE_MOTION_NONE) continue;
        m->excTracked[o / 32u] |= 1u << (o % 32u);
        kinds[k > COMPOSE_MOTION_INSTANCE ? 0 : k]++;
        int32_t own = m0bExcOwner(m, o);
        bool listed = false;
        for (uint32_t i = 0; m->excOwners > i; i++) listed |= m->excOwn[i] == own;
        if (own >= 0 && runner->dataWin->objt.count > (uint32_t) own && !listed && M0B_EXC_OWNERS > m->excOwners) {
            m->excSelf[m->excOwners] = m0bDrawSelf(runner, own, k);
            m->excOwn[m->excOwners++] = (int16_t) own;
        }
    }
    m->excOn = kinds[0] + kinds[1] + kinds[2] + kinds[3] + kinds[4] != 0;
    m0bHooks(m);
    m->excTurn = bsPickGlobal(bs, runner, 1);
    m->excTurnKnown = m->excTurn >= 0;
    m->excStep = (uint32_t) runner->frameCount;
    if (m->excOn)
        logInfo("m0bx: room %d group %d: %u tracked site objects (sprite %u, line %u, skull %u, instance %u, unknown kind %u); "
                "global.mnfight %d\n",
                (int) bs->room, (int) bs->group, (unsigned) (kinds[0] + kinds[1] + kinds[2] + kinds[3] + kinds[4]), (unsigned) kinds[1],
                (unsigned) kinds[2], (unsigned) kinds[3], (unsigned) kinds[4], (unsigned) kinds[0], (int) m->excTurn);
}

// At an executed Step's composed Draw (never a held pass): the Step the records are keyed by, and the turn boundary.
static M0B_CODE void m0bExcFrame(M0b* m, Bs* bs, Runner* runner) {
    m->excStep = (uint32_t) runner->frameCount;
    int32_t mn = bsPickGlobal(bs, runner, 1);
    m->excTurnKnown = mn >= 0;
    if (!m->excTurnKnown) return;
    if (m0bRuleExcTurn(m->excTurn, mn)) {
#ifdef COMPOSE_LINGER_EXCURSION
        Compose_lingerEndTurn(&m->pool);
#endif
        // The sweep retires ended records and invalidates bad samples before using them.
        for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
            M0bExc* e = &m->exc[s];
            uint8_t active;
            if (mn != 2 &&
                Compose_excursionRead(&e->rec, e->lifetime, m->excStep - 1u, &active) == COMPOSE_MOTION_SAMPLED)
                continue;
            memset(&e->rec, 0, sizeof(e->rec));
            e->top = 0.0f;
        }
        m->excTurns++;
    }
    m->excTurn = mn;
}

static M0B_CODE M0bExc* m0bExcFind(M0b* m, const Instance* inst, uint32_t kind, bool make);
// A Step sweep's sample, by the composer's answer (Compose_excursionStep). SAMPLED and STEP_GAP are both taken: the
// sample's top is kept for the own draw's check (m0bExcBefore), and Read answers from it. STEP_GAP (layout rev 20) is a
// Step of this generation that had no sample (`gap` Steps since its last): the composer keeps an excursion already
// active while the ink stays above the edge and lets no crossing arm across the gap. Every source this adapter tracks
// is swept from its Step (m0bExcRefused refuses one that draws itself), so a gap is a Step the sweep missed: counted
// and named (M0B_STEP_GAP, the first ones said). Any other answer is a fault, counted by its reason.
static M0B_CODE void m0bExcSampled(M0b* m, M0bExc* e, uint32_t status, float top, uint32_t gap, uint32_t instance, int32_t object,
                                   uint32_t kind) {
    if (status == COMPOSE_MOTION_STEP_GAP && 8u > m->excGaps++)
        logInfo("m0bx: room %d group %d: instance %u of object %d (kind %u) has no sample of the Step before (%u Steps): the "
                "composer keeps an active excursion only while its ink stays above (game frame %d; M0B_STEP_GAP)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) instance, (int) object, (unsigned) kind, (unsigned) gap,
                (int) m0bGameFrame());
    if (status == COMPOSE_MOTION_SAMPLED || status == COMPOSE_MOTION_STEP_GAP) {
        m->excSamples++;
        e->top = top;
    } else {
        m->excFault[M0B_EXC_FAULTS > status ? status : 0]++;
    }
}
// M1's sample of one live tracked instance, from its own state (m0bRuleExcSweep), visible or not and drawn or not, with
// the Step's room row and grid as the sweep took them; `i`, its owner object's place in m->excOwn. One it cannot sample
// is a gap, counted by its reason (M0B_SWEEP_GAP, the first ones said): its draws this Step find no sample
// (STALE_SAMPLE) and go the existing way.
static M0B_CODE void m0bExcSample(M0b* m, const DataWin* dw, const Instance* inst, uint32_t i) {
    int32_t own = m->excOwn[i];
    uint32_t site = m0bRuleSiteOf(inst->siteObject, (uint32_t) own);
    if (COMPOSE_MAX_OBJECTS <= site || (m->excTracked[site / 32u] >> (site % 32u) & 1u) == 0) return;
    uint32_t kind = Compose_motionKind(m->admission.interval, site);
    int32_t sprite = inst->spriteIndex;
    int32_t tpag = sprite >= 0 && dw->sprt.count > (uint32_t) sprite ? Renderer_resolveTPAGIndex((DataWin*) dw, sprite, (int32_t) inst->imageIndex) : -1;
    bool frame = tpag >= 0 && dw->tpag.count > (uint32_t) tpag;
    // The bomb and spear draw at unit scale. The bomb draws unrotated, while the spear and skull use the instance's angle.
    uint8_t self = m->excSelf[i];
    bool plain = self == M0B_SELF_PLAIN;
    bool unit = plain || self == M0B_SELF_SPEAR;
    float xs = unit ? 1.0f : (float) inst->imageXscale, ys = unit ? 1.0f : (float) inst->imageYscale;
    float angle = plain ? 0.0f : (float) inst->imageAngle;
    bool nine = frame && dw->sprt.sprites[sprite].nineSliceEnabled && (xs != 1.0f || ys != 1.0f);
    float box[4] = { 1.0f, 0.0f, 0.0f, 0.0f }, top = 0.0f, motion[2] = { 0.0f, 0.0f };
    bool actual = false;
    if (frame && !nine) {
        const Sprite* s = &dw->sprt.sprites[sprite];
        // On the Step's grid (m->excGrid), so no renderer is asked.
        actual = M0B_XS_GRIDKEEP(box, nullptr, &dw->tpag.items[tpag], (float) inst->x, (float) inst->y, (float) s->originX,
                                   (float) s->originY, xs, ys, angle, m->excGrid) == COMPOSE_BOUNDS_ACTUAL;
    }
    uint32_t why = m0bRuleExcSweep(kind, frame, nine, actual, (float) inst->y, box, &top, motion);
    M0bExc* e = nullptr;
    if (why == M0B_SWEEP_OK && !m->excEdgeOk) why = M0B_SWEEP_EDGE;
    if (why == M0B_SWEEP_OK && !m->excTurnKnown) why = M0B_SWEEP_TURN;
    if (why == M0B_SWEEP_OK && (e = M0B_XS_FINDKEEP(m, inst, kind, true)) == nullptr) why = M0B_SWEEP_STORAGE;
    if (why == M0B_SWEEP_OK) {
        if (e->bad != 0) memset(&e->rec, 0, sizeof(e->rec)); // the last sample was no draw's: no crossing from it
        e->bad = 0;
        uint32_t last = e->rec.step;
        e->self = self;
        e->own = 0; // this Step's own sprite is still to be drawn (m0bExcBefore)
        if (self == M0B_SELF_SPEAR) {
            e->spearX = inst->x;
            e->spearY = inst->y;
            e->spearDirection = inst->direction;
        }
        uint32_t status = Compose_excursionStep(&e->rec, e->lifetime, m->excStep, m->excEdge, top, motion[0], motion[1]);
        m0bExcSampled(m, e, status, top, m->excStep - last, inst->instanceId, own, kind);
        return;
    }
    if (why == M0B_SWEEP_STORAGE) {
        // Every record is in use (M0B_EXC_MAX): counted apart from the gaps, said the first time a report.
        if (m->excMiss[why]++ == 0)
            logInfo("m0bx: room %d group %d: the excursion records are full (%u): instance %u of object %d (kind %u) has none "
                    "(game frame %d; M0B_EXC_FULL)\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) M0B_EXC_MAX, (unsigned) inst->instanceId, (int) own,
                    (unsigned) kind, (int) m0bGameFrame());
        return;
    }
    m->excMiss[why]++;
    if (8u > m->excMissLines++)
        logInfo("m0bx: room %d group %d: the Step sweep cannot sample instance %u of object %d (site %u, kind %u): reason %u "
                "(game frame %d; M0B_SWEEP_GAP)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) inst->instanceId, (int) own, (unsigned) site, (unsigned) kind,
                (unsigned) why, (int) m0bGameFrame());
}

// M1: once per executed Step, after the Step and before its Draw (m0bViews, never a held pass, before any frame is
// left to the existing route): every live instance of the owner objects whose site is tracked is sampled
// (m0bExcSample). The runner's next instance id is kept: whatever is made after this, in the Step's Draw, is a newborn
// its first tracked draw samples (m0bExcNewborn).
static M0B_CODE void m0bExcSweep(M0b* m, Runner* runner, Renderer* renderer) {
    float v[4];
    m->excEdgeOk = m0bView(runner, v) && isfinite(v[1]);
    m->excEdge = m->excEdgeOk ? v[1] : 0.0f;
    float* grid = m->excGrid;
    M0B_XS_GRIDSTEP(renderer, &grid[0], &grid[1], &grid[2], &grid[3]);
    m->excSweeps++;
    m->excBorn = runner->nextInstanceId;
    // The records of generations that destroyed themselves in their own Draw (m0bExcEnd): that Draw is over.
    for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
        M0bExc* e = &m->exc[s];
        if (e->lifetime == 0 || e->ended == 0) continue;
        memset(e, 0, sizeof(*e));
        m->excDiscards++;
    }
    for (uint32_t i = 0; m->excOwners > i && runner->instancesByExactObject != nullptr; i++) {
        Instance** bucket = runner->instancesByExactObject[m->excOwn[i]];
        for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
            if (m0bLive(bucket[j])) m0bExcSample(m, runner->dataWin, bucket[j], i);
        }
    }
}

// The generation's record: the instance's own (its address, id and object, for this motion kind), else a free slot
// with a new lifetime token when `make`. A record of the same address or id under another object, or of a reused
// address or id, is another generation's: dropped.
static M0B_CODE M0bExc* m0bExcFind(M0b* m, const Instance* inst, uint32_t kind, bool make) {
    uint8_t* hint = &m->excHint[((uint32_t) inst->instanceId ^ kind << 6) & (M0B_EXC_HINTS - 1u)];
    M0bExc* slot = *hint != 0 ? &m->exc[*hint - 1u] : nullptr;
    // The hinted record, when it is this generation's for this kind (a record the scan would return: it discarded
    // any other generation of the address or id when it was made, and a later one made there discarded it).
    if (slot != nullptr && slot->lifetime != 0 && slot->inst == inst && slot->instance == inst->instanceId &&
        slot->object == inst->objectIndex && slot->kind == kind)
        return slot;
    slot = nullptr;
    for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
        M0bExc* e = &m->exc[s];
        if (e->lifetime != 0 && (e->inst == inst || e->instance == inst->instanceId)) {
            bool same = e->inst == inst && e->instance == inst->instanceId && e->object == inst->objectIndex;
            if (same && e->kind == kind) {
                *hint = (uint8_t) (s + 1u);
                return e;
            }
            if (same) continue; // the instance's record for another motion source
            memset(e, 0, sizeof(*e));
            m->excDiscards++;
        }
        if (e->lifetime == 0 && slot == nullptr) slot = e;
    }
    if (!make || slot == nullptr) return nullptr;
    *hint = (uint8_t) (slot - m->exc + 1);
    if (++m->excToken == 0) m->excToken = 1;
    memset(slot, 0, sizeof(*slot));
    slot->inst = inst;
    slot->instance = inst->instanceId;
    slot->object = inst->objectIndex;
    slot->lifetime = m->excToken;
    slot->kind = (uint8_t) kind;
    return slot;
}

// A destroy or an object change (z_composestep.h, while m->excOn): the instance's records go.
static M0B_CODE void m0bExcDrop(M0b* m, const Instance* inst) {
    for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
        M0bExc* e = &m->exc[s];
        if (e->lifetime == 0 || (e->inst != inst && e->instance != inst->instanceId)) continue;
        memset(e, 0, sizeof(*e));
        m->excDiscards++;
    }
}

// A destroy from the instance's own Draw event. obj_gasterblaster_Draw_0 calls instance_destroy() once its beam has
// faded, then draws the beam's three draw_line_width strokes: GameMaker runs the rest of the event, so the generation
// still draws in this pass, after its own sprite, on the Step's sample that sprite proved (m0bRuleExcOther). Its records
// stay for those calls, marked ended, and the next sweep drops them (m0bExcSweep). A held pass or a later view finds
// the same record, as it would have before the destroy.
static M0B_CODE void m0bExcEnd(M0b* m, const Instance* inst) {
    for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
        M0bExc* e = &m->exc[s];
        if (e->lifetime == 0 || (e->inst != inst && e->instance != inst->instanceId)) continue;
        e->ended = 1;
    }
}

// A tracked instance that has no record at its draw, when it was made after this Step's sweep (its id at or above
// m->excBorn: ids come from the runner's monotonic nextInstanceId, as runner.c's alarmBirthCutoff takes them), so in
// this Step's Draw, before its own draw. G95's blasters: obj_sansb_body's Draw makes each with instance_create(0, 0) or
// (640, 480), then sets its scale 2 and its ideal place and angle; obj_gasterblaster's Create sets neither place, sprite
// nor angle, and its Draw's first call draws the sprite where it was made (gml_Object_obj_gasterblaster_Draw_0) before
// it moves. Between the make and that draw only its Create event and its creator's writes run, so its state now is
// what a sweep after the Step would have read: it is sampled now as the sweep samples (m0bExcSample, with the Step's
// row and grid). Only on the first view of an executed Step (the caller's `held` is false). Null: no newborn (the sweep
// had it, a gap or a dropped record), or one the sample could not take (a gap, said by its reason).
static M0B_CODE M0bExc* m0bExcNewborn(M0b* m, const Instance* inst, uint32_t kind) {
    if (m->excBorn > inst->instanceId || m0bRunner == nullptr) return nullptr;
    for (uint32_t i = 0; m->excOwners > i; i++) {
        if (m->excOwn[i] != inst->objectIndex) continue;
        m0bExcSample(m, m0bRunner->dataWin, inst, i);
        M0bExc* e = m0bExcFind(m, inst, kind, false);
        if (e != nullptr) m->excBorns++; // one a sample refused is tried again at its next call: counted once, when taken
        return e;
    }
    return nullptr;
}
#ifdef COMPOSE_LINGER_EXCURSION
// The generation's live record (any motion source: its sites share one per source, and a copy draws as one sprite),
// for the copy's take (CtrM0b_instanceDestroyed). False: none, or one this Step's own draw found wrong (e->bad: the
// sweep resets it at the next Step). Whether it reads SAMPLED is the composer's to say (Compose_lingerTakeExcursion:
// the record's fields are private to it).
static M0B_CODE bool m0bExcOf(const M0b* m, const Instance* inst, ComposeExcursion* rec, uint32_t* lifetime) {
    for (uint32_t s = 0; M0B_EXC_MAX > s; s++) {
        const M0bExc* e = &m->exc[s];
        if (e->lifetime == 0 || e->inst != inst || e->instance != inst->instanceId || e->object != inst->objectIndex) continue;
        if (e->bad != 0) continue;
        *rec = e->rec;
        *lifetime = e->lifetime;
        return true;
    }
    return false;
}
#endif

// Whether the recorder's note of a tracked draw carries the Step's sample. In the recorder build,
// only once CtrM0Rec_motionReady attested the pack (m0bReady 1): else the recorder runs with
// compose.motion = 0 and takes a note with an active bit as a key mismatch, so every note is source-absent with
// generation 0. The draw's own operand, and the adapter's admission and sample, are the same either way.
#ifdef CTRPORT_M0REC
#define M0B_NOTE_SAMPLED(fault) ((fault) == COMPOSE_MOTION_SAMPLED && m0bReady == 1)
#else
#define M0B_NOTE_SAMPLED(fault) ((fault) == COMPOSE_MOTION_SAMPLED)
#endif

// A tracked draw's operand, before its resolve (m0bBefore): the Step's sample read, on every pass. `actual`, op->bounds:
// the call's tight ink before any cover override. A fault leaves op->excursion 0, sets d->excFault, and m0bBefore sends
// the draw the existing way. `secondView`: a pass of a view other than view 0 (the composer's) draws the call again, so,
// like a held pass, it only reads: no e->bad, no note, no observation.
static M0B_CODE void m0bExcBefore(M0b* m, const Instance* inst, uint32_t call, uint32_t object, ComposeOperands* op, bool ownSprite,
                                  const float* checkTop, M0bLineEnds ends, bool secondView, M0bDraw* d) {
    bool held = m0bhHold.heldPass != 0 || secondView; // read only
    uint32_t kind = Compose_motionKind(m->admission.interval, object);
    bool actual = op->boundsKind == COMPOSE_BOUNDS_ACTUAL;
    const float endY[2] = { ends.y1, ends.y2 };
    float motion[2] = { 0.0f, 0.0f };
    // Whether this call is the generation's own draw (the one whose ink the sweep's sample stands for): its Bottom
    // overlap is observed after it commits. The sample is from the sweep, or taken from a newborn's state at its
    // first draw using the sweep's grid and edge. The submitted bounds only verify that sample.
    bool own = m0bRuleExcSample(kind, call, actual, ownSprite, ends.set != 0, op->instY, op->bounds, endY, motion);
    uint32_t fault = COMPOSE_MOTION_SAMPLED;
    M0bExc* e = nullptr;
    if (inst == nullptr) fault = COMPOSE_MOTION_NO_GENERATION;
    else if (!m->excTurnKnown) fault = COMPOSE_MOTION_NO_TURN;
    else if ((e = m0bExcFind(m, inst, kind, false)) == nullptr && (held || (e = m0bExcNewborn(m, inst, kind)) == nullptr))
        fault = COMPOSE_MOTION_STALE_SAMPLE; // the sweep sampled none, and it is no newborn of this Step's Draw
    if (fault == COMPOSE_MOTION_SAMPLED && own && e->rec.sampled && e->rec.step == m->excStep) {
        if (checkTop != nullptr && e->top > *checkTop) m->excAbove++;
        if (checkTop == nullptr || e->top != *checkTop) {
            // The default draw's box is not the draw's own (the sprite inputs moved between them: a Draw Begin of
            // its own, say): the sample attests nothing of this draw, and neither it nor the next Step's crossing may
            // stand on it (on a held or second pass too, which draws the same call again).
            m->excDiffer++;
            fault = COMPOSE_MOTION_NO_GEOMETRY;
            if (!held) e->bad = 1;
            if (8u > m->excMissLines++)
                logInfo("m0bx: room %d group %d: instance %u object %u: own draw's motion top %.3f, the Step sweep's %.3f (game frame %d; "
                        "M0B_SWEEP_DIFFERS)\n",
                        (int) m->battle.room, (int) m->battle.group, (unsigned) inst->instanceId, (unsigned) object,
                        (double) (checkTop != nullptr ? *checkTop : NAN),
                        (double) e->top, (int) m0bGameFrame());
        } else if (!held) {
            e->own = 1; // a drawSelf instance's later calls stand on this one (m0bRuleExcOther)
            e->ownTop = op->bounds[1];
        }
    } else if (fault == COMPOSE_MOTION_SAMPLED && !own && e->self != 0) {
        bool spear = e->self == M0B_SELF_SPEAR;
        // The spear's line can reach above its sprite. Require the line entry's endpoint check before it may use
        // the same Step operand. Like a skull beam, it needs the sprite's own draw first in this generation.
        uint32_t other;
        if (spear && (call != COMPOSE_CALL_PRIMITIVE || ends.set != M0B_LINE_SPEAR)) other = M0B_OTHER_LINE;
        else if (spear && !actual) other = M0B_OTHER_BOX;
        else other = m0bRuleExcOther(actual, e->own != 0 && e->rec.sampled && e->rec.step == m->excStep,
                                    e->ownTop, op->bounds[1], e->self == M0B_SELF_SKULL || spear);
        if (other != M0B_OTHER_OK) {
            m->excDiffer++;
            fault = COMPOSE_MOTION_NO_GEOMETRY;
            if (!held) e->bad = 1;
            if (8u > m->excMissLines++)
                logInfo("m0bx: room %d group %d: instance %u object %u call %u: its Draw event's call is not the Step sweep's sprite's (reason %u, "
                        "ink top %.3f, the sweep's %.3f) (game frame %d; M0B_DRAW_UNPROVED)\n",
                        (int) m->battle.room, (int) m->battle.group, (unsigned) inst->instanceId, (unsigned) object, (unsigned) call,
                        (unsigned) other, (double) op->bounds[1], (double) e->ownTop, (int) m0bGameFrame());
        }
    }
    uint8_t active = 0;
    if (fault == COMPOSE_MOTION_SAMPLED) fault = Compose_excursionRead(&e->rec, e->lifetime, m->excStep, &active);
    if (!held && &CtrM0b_excursionNote != nullptr) {
        CtrM0bExcursionNote note = { m->excStep, m->battle.room, m->battle.group, m->stage, inst != nullptr ? inst->instanceId : 0,
                                     e != nullptr && M0B_NOTE_SAMPLED(fault) ? e->lifetime : 0, (uint16_t) object, (uint8_t) kind,
                                     M0B_NOTE_SAMPLED(fault) ? active : (uint8_t) M0B_EXC_ABSENT };
        CtrM0b_excursionNote(&note);
        m->excNotes++;
    }
    if (fault != COMPOSE_MOTION_SAMPLED) {
        m->excFault[M0B_EXC_FAULTS > fault ? fault : 0]++;
        d->excFault = (uint8_t) fault;
        if (8u > m->excLines++)
            logInfo("m0bx: room %d group %d: object %u instance %u kind %u call %u%s: motion fault %u, the draw goes the existing way "
                    "(game frame %d; M0B_MOTION_UNAVAILABLE)\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) object, inst != nullptr ? (unsigned) inst->instanceId : 0u,
                    (unsigned) kind, (unsigned) call, held ? " (a held or second view's pass)" : "", (unsigned) fault, (int) m0bGameFrame());
        return;
    }
    op->excursion = active;
    m->excReads++;
    if (active != 0) {
        m->excActive++;
        if (0 > m->excFirstActive) m->excFirstActive = (int32_t) m->excStep;
        m->excLastActive = (int32_t) m->excStep;
    }
    if (!held && own) {
        d->exc = e;
        memcpy(d->excBox, op->bounds, sizeof(d->excBox));
    }
}

// Tight ink on the first view, after the game's own alpha and scissor, against the Bottom clips of the placed pieces.
static M0B_CODE bool m0bBottomInk(const Renderer* renderer, const M0b* m, const M0bDraw* d, uint32_t placed, const float* box) {
    if (renderer->runner->viewCurrent != 0) return false;
    if (m0bRuleDrawAlphaOf(d->alpha) == 0 && CtrRenderer_alphaNoop(renderer, 0.0f)) return false;
    float ink[4];
    int32_t g[10];
    memcpy(ink, box, sizeof(ink));
    if (CtrRenderer_m0bScissor(renderer, g) && !m0bRuleScissorCut(g, m->view, ink)) return false;
    return m0bRuleBottomInkPlaced(&d->res, placed, ink, m->frame.viewX, m->frame.viewY, m->frame.cx, m->frame.cy);
}
// The excursion observation still requires a whole draw.
#define M0B_BOTTOM M0B_RULE_OUT
M0B_BOTTOM bool m0bBottomDrawn(const Renderer* renderer, const M0b* m, const M0bDraw* d, uint32_t how, const float* box) {
    if (!(how == M0B_PIECES ? d->refuse == 0 : how == M0B_L_TOP || how == M0B_L_ARENA)) return false;
    return m0bBottomInk(renderer, m, d, UINT32_MAX, box);
}

#ifdef COMPOSE_LINGER_EXCURSION
static M0B_CODE void m0bLingerObserve(M0b* m, uint32_t slot) {
    uint32_t status = Compose_lingerObserveBottom(&m->pool, slot, &m->frame, m->excStep);
    m0bLingerMotionNote(m, slot, m->excStep, status);
    if (status == COMPOSE_MOTION_SAMPLED) m->excObserved++;
}

static M0B_CODE bool m0bLingerResolve(M0b* m, uint32_t slot, const float bounds[4], bool primary, ComposeResolved* out) {
    if (!Compose_lingerTracksExcursion(&m->pool, slot))
        return Compose_lingerDraw(&m->pool, slot, &m->frame, bounds, &m->cls, m->sequence, out);
    uint32_t status;
    bool draw = Compose_lingerDrawExcursion(&m->pool, slot, &m->frame, bounds, &m->cls, m->sequence, m->excStep, primary, &status, out);
    m0bLingerMotionNote(m, slot, m->excStep, status);
    // The composer can cull a primary draw and keep the copy waiting. That draw has no Bottom ink to commit.
    if (!draw && primary && !m->frame.held && (status == COMPOSE_MOTION_SAMPLED || status == COMPOSE_MOTION_STEP_GAP) &&
        Compose_lingerTracksExcursion(&m->pool, slot))
        m0bLingerObserve(m, slot);
    return draw;
}
#else
#define m0bLingerResolve(m, slot, bounds, primary, out) Compose_lingerDraw(&(m)->pool, slot, &(m)->frame, bounds, &(m)->cls, (m)->sequence, out)
#endif

// After an own tracked draw commits (m0bAfter): its Bottom overlap, observed for the next Step (m0bBottomDrawn).
static M0B_CODE void m0bExcAfter(const Renderer* renderer, M0b* m, M0bDraw* d, uint32_t how) {
    M0bExc* e = d->exc;
    d->exc = nullptr;
    if (!m0bBottomDrawn(renderer, m, d, how, d->excBox)) return;
    uint32_t status = Compose_excursionObserveBottom(&e->rec, e->lifetime, m->excStep);
    if (status == COMPOSE_MOTION_SAMPLED) m->excObserved++;
    else m->excFault[M0B_EXC_FAULTS > status ? status : 0]++;
}
// The fast entries' shadow check (ctr_m0b_fast.inc, compose_m0b_fast = 2): a full entry is drawing a draw the short
// forms were asked first, and here is what it tells the composer and the backend, to compare.
static bool m0bFastArmed;
static void m0bFastCheckAsk(const M0b* m, const ComposeSite* site, uint32_t instance, const Instance* lander, const ComposeOperands* op,
                            const ComposeTarget* target);
static void m0bFastCheckDraw(const M0b* m, const M0bDraw* d, uint32_t way);
#if defined(ENABLE_WAD16) && defined(CTRPORT_DRAWPATH) && defined(CTRPORT_TWOCAM)
static uint32_t m0bPlaceWayWithRepeat(M0b* m, const Renderer* renderer, M0bDraw* d, const ComposeOperands* op, const M0bSprite* spr,
                                      const M0bText* txt, bool outside, bool plain, bool primitive, uint32_t inkKind, const float* inkBox);
bool CtrRenderer_m0bRepeatBoxes(Renderer* renderer, int32_t item, float* ask, float boxes[2][4]);
#else
#define m0bPlaceWayWithRepeat m0bPlaceWay
#endif

static M0B_CODE uint32_t m0bBefore(Renderer* renderer, uint32_t call, uint32_t boundsKind, const float* r, float x, float y, float near,
                                   float far, bool primitive, M0bDraw* d, const float* routeBox, uint32_t routeKind) {
    M0b* m = m0bState;
    Bs* bs = bsState.bs;
    VMContext* vm = renderer->runner->vmContext;
    const ComposeLingerCopy* copy = m0bLingerNow;
    Instance* inst = copy != nullptr ? nullptr : vm->currentInstance;
    bool clear = call == COMPOSE_CALL_CLEAR;
    M0bSprite spr = m0bSpr; // the sprite entry's note for this call, taken
    memset(&m0bSpr, 0, sizeof(m0bSpr));
    m0bSpr.tpag = -1;
    M0bText txt = m0bTxt; // and the text entry's
    m0bTxt.text = nullptr;
    M0bLineEnds ends = m0bLine; // and the line entry's
    m0bLine.set = 0;
    m0bPendTaken = m0bPendLast; // and its sprite box's number, if m0bDrawRoom could not prove it (m0bInkBound)
    m0bPendLast = 0;
    d->alpha = m0bAlphaNow; // and the call's alpha
    m0bAlphaNow = 0;
    d->exc = nullptr;
    d->excFault = 0;
    // The existing route's class word for the draw, asked first as its wrappers ask it (with its marks and its
    // cache). Its clear asks for none.
    int32_t want = clear || m0bMode == M0B_UNCHECKED ? BS_TOP : bsWant(bs, renderer->runner);
    ComposeSite site;
    ComposeOperands op;
    ComposeTarget target = { CtrRenderer_bsAppBound(renderer) ? COMPOSE_TARGET_APPLICATION : COMPOSE_TARGET_SURFACE, { 0, 0, 0 }, 0 };
    bool known = inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    site.object = known ? m0bDrawnAs(m, vm, inst) : COMPOSE_NO_OBJECT;
    if (__builtin_expect(m0bWatch >= 0, 0)) m0bSiteSay(vm, inst, call, site.object, nullptr);
    int32_t sub = vm->currentEventSubtype;
    site.event = vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                 : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW);
    site.call = (uint8_t) call;
    site.asset = m0bSpriteOf(m, spr.tpag);
    memset(&op, 0, sizeof(op));
    op.instY = known ? (float) inst->y : 0.0f; m0bEntryOperands(&m->frame, known && copy == nullptr ? inst : nullptr, &op);
    if (copy != nullptr) {
        site.object = copy->object;
        site.event = COMPOSE_EVENT_DRAW;
        op.instY = copy->y;
    } else if (__builtin_expect(m0bRetainNow != nullptr, 0)) {
        // The kept last draw's replay (m0bRetainReplay): asked as its own object, never as the fill's (whose instance
        // is running, and whose object the replay leaves in d->object; the replay sets no current instance, so `known`
        // is false and the draw's instance is 0).
        m0bRuleRetainSite(m0bRetainNow, d->object, &site, &op);
    }
    op.x = x;
    op.y = y;
    const float* w = renderer->gmlMatrices[MATRIX_WORLD].m;
    bool plain = w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f;
    op.boundsKind = (uint8_t) m0bRuleBounds(boundsKind, r, plain, near, far, op.bounds);
    // The one use of a draw's ink (m0bRuleCompose): a sprite's or a filled rectangle's box, when it is the ink's.
    d->inkBottom = (call == COMPOSE_CALL_SPRITE || call == COMPOSE_CALL_RECT) &&
                   m0bRuleBoundsKind(routeKind, routeBox, plain) == COMPOSE_BOUNDS_ACTUAL ? routeBox[3] + far : M0B_NO_INK;
    // A whole frame drawn straight that comes near to holding the view: a quad, and its bounds, actual, exactly the
    // frame's own box (m0bQuad; section 6.1, condition 9). The ink's bottom above stays the stored part's, which is
    // what the existing route places the draw by.
    // The excursion operand of a tracked site's own draw (m0bExcBefore), from the call's tight ink, before the cover's
    // frame box below can widen it. A lingering copy is answered by Compose_lingerDraw and takes none; with a composer
    // that hands a copy the record, its tight ink is kept for its Bottom observation (m0bLingerSprite).
#ifdef COMPOSE_LINGER_EXCURSION
    if (__builtin_expect(copy != nullptr, 0)) memcpy(d->excBox, op.bounds, sizeof(d->excBox));
#endif
    if (__builtin_expect(m->excOn, 0) && copy == nullptr && known && COMPOSE_MAX_OBJECTS > site.object &&
        (m->excTracked[site.object / 32u] >> (site.object % 32u) & 1u) != 0) {
        bool ownSprite = site.asset >= 0 && site.asset == inst->spriteIndex;
        const float* checkTop = &op.bounds[1];
        float gridBox[4];
        if (m0bMode == M0B_PLACED && ownSprite && spr.whole == 1 && op.boundsKind == COMPOSE_BOUNDS_ACTUAL) {
            // Compare the submitted sprite on the same grid as the Step sample. Keep H06's rendered ink in op.
            const DataWin* dw = renderer->dataWin;
            checkTop = nullptr;
            if (dw != nullptr && (uint32_t) spr.tpag < dw->tpag.count &&
                m0bSpriteGridBox(gridBox, renderer, &dw->tpag.items[spr.tpag], x, y, spr.originX, spr.originY,
                                 spr.xscale, spr.yscale, spr.angle, m->excGrid) == COMPOSE_BOUNDS_ACTUAL)
                checkTop = &gridBox[1];
        }
#ifdef CTRPORT_TWOCAM
        // (a camera entry that read this draw's excursion and sent it the full way hands that read over: once a draw)
        if (!m0bTcExcTake(&op, d))
#endif
            m0bExcBefore(m, inst, call, site.object, &op, ownSprite, checkTop, ends, renderer->runner->viewCurrent != 0, d);
    }
    const float* view = m->view;
    float frameBox[4];
    if (m0bQuad(m, renderer, &spr, x, y, plain, view, frameBox) != 0) {
        op.quad = 1;
        op.boundsKind = COMPOSE_BOUNDS_ACTUAL;
        m->quads++;
        if (frameBox[0] != op.bounds[0] || frameBox[1] != op.bounds[1] || frameBox[2] != op.bounds[2] || frameBox[3] != op.bounds[3]) m->wider++;
        memcpy(op.bounds, frameBox, sizeof(frameBox));
    }
    d->edge = m->place.left >= op.bounds[0];
    d->instance = known ? inst->instanceId : 0;
    d->lander = known ? inst : nullptr;
    op.landed = d->lander != nullptr && CtrM0b_landed(d->lander) ? 1 : 0;
    if (__builtin_expect(copy != nullptr, 0)) {
        // The copy's answer: its sprite's ACTUAL bounds, or none if its geometry is unavailable.
        static const float none[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        bool actual = op.boundsKind == COMPOSE_BOUNDS_ACTUAL;
        d->instance = copy->instance;
#ifdef COMPOSE_ASR_STAR
        if (m0bLingerSlot >= ASR_FIRST_SLOT) {
            if (!m0bAsrResolve(m, m0bLingerSlot, &site, &op, &target, &d->res)) return M0B_NOTHING;
            ++m->sequence;
        } else
#endif
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
        if (m0bL1sHad != nullptr) {
            d->res = *m0bL1sHad;
            if (m0bL1sHad->pieces == m0bL1sHad->own) d->res.pieces = d->res.own;
        } else
#endif
        {
            if (!m0bLingerResolve(m, m0bLingerSlot, actual ? op.bounds : none, renderer->runner->viewCurrent == 0, &d->res)) {
                if (!actual) m0bLingerRefuse(m, renderer->runner, m0bLingerSlot, M0B_LR_BOX, "its box is not proved");
                else m->lingerWaits++;
                return M0B_NOTHING;
            }
            m->sequence++; // as compose_host's ldraw: a copy takes a sequence when it shows
        }
    } else {
        if (__builtin_expect(m0bFastArmed, 0)) m0bFastCheckAsk(m, &site, d->instance, d->lander, &op, &target);
        Compose_resolve(&m->frame, &site, d->instance, &op, &target, &m->cls, m->sequence++, &d->res);
        // A resolve that refused the draw's excursion operand (rev 20: above 1; m0bExcBefore gives only Read's 0 or 1):
        // never an answer to draw by. Named, counted, and the draw goes the existing way, as a motion fault's does.
        if (__builtin_expect(d->res.status == COMPOSE_RESOLVED_INVALID_EXCURSION, 0)) {
            d->excFault = M0B_EXC_OPERAND;
            if (m->excInvalid++ == 0)
                logInfo("m0bx: room %d group %d: object %u: the composer refused the excursion operand %u, the draw goes the existing "
                        "way (game frame %d; M0B_EXCURSION_INVALID)\n",
                        (int) m->battle.room, (int) m->battle.group, (unsigned) site.object, (unsigned) op.excursion, (int) m0bGameFrame());
        }
    }
    d->mask = (uint8_t) m0bRuleMask(&d->res);
    if ((d->res.writes & COMPOSE_WRITE_FILL) != 0) m->fills[call == COMPOSE_CALL_SPRITE ? 0 : call == COMPOSE_CALL_RECT ? 1 : 2]++;
    if (m0bTrace != 0 && (call == COMPOSE_CALL_SPRITE || call == COMPOSE_CALL_RECT) && target.kind == COMPOSE_TARGET_APPLICATION)
        m0bTraceDraw(m, renderer, bs, call, &site, &op, &spr, r, view, plain, &d->res, 0);
    if (m0bMode == M0B_UNCHECKED) {
        bool moved = false;
        d->layers = clear ? M0B_L_NONE : (uint8_t) m0bRuleAnswer(&m->place, &d->res, &moved, &d->why);
        if (clear) d->why = M0B_WHY_CLEAR;
        d->moved = moved;
        return d->why == M0B_WHY_COMPOSED && d->excFault == 0 ? d->layers : M0B_TODAY;
    }
    d->switches = bs->switches;
    for (int32_t k = 0; 4 > k; k++) d->box[k] = m0bShort(routeBox[k]);
    d->instY = m0bShort(op.instY);
    d->object = site.object;
    d->call = (uint8_t) call;
    d->layers = M0B_L_NONE;
    d->moved = 0;
    uint8_t why = M0B_WHY_CLEAR;
    if (!clear) {
        why = M0B_WHY_PASS;
        if (target.kind == COMPOSE_TARGET_APPLICATION) {
            // The bounds the existing route's wrapper passes on: a primitive's only for the guard, any other
            // call's only for a class that reads them (BS_ROUTED).
            static const float none[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
            const float* rt = m0bRulePasses(want, primitive) ? routeBox : none;
            d->layers = (uint8_t) m0bRuleToday(&m->place, want, primitive, rt, &why);
            if (d->layers == M0B_L_TOP || d->layers == M0B_L_ARENA) {
                // The move the route's seam code notes for the draw (bsSRoute), whatever its layer.
                if (m->place.seam != 0) d->moved = bsSMoves(bs, want, rt);
                why = (uint8_t) m0bRuleCompose(&m->place, d->layers, d->moved != 0, &d->res, d->inkBottom, m->view[3]);
            }
            // A cover whose answer is a fill: by the answer when the fill is what the route shows (m0bFillWhy).
            if (why == M0B_WHY_COVER) {
                why = (uint8_t) m0bFillWhy(m, renderer, bs, call, &spr, op.quad, rt, view, x, y, &d->res);
                if (why == M0B_WHY_COMPOSED) d->layers = M0B_L_BOTH;
            }
            if (why == M0B_WHY_COMPOSED && m0bKeep != 0 && m0bMode != M0B_PLACED) {
                uint32_t bit = call == COMPOSE_CALL_TEXT ? 1u : call == COMPOSE_CALL_RECT ? 2u : call == COMPOSE_CALL_SPRITE ? 4u : 8u;
                bit |= d->layers == M0B_L_ARENA ? 16u : 32u;
                if ((m0bKeep & bit) != 0) why = M0B_WHY_KEEP;
            }
        }
    }
    d->why = why;
    d->coverItem = -1;
    if (__builtin_expect(d->excFault != 0, 0)) {
        if (m->readCoverLive) Compose_coverMismatch(&m->readCover, true);
        return M0B_TODAY; // its motion input is missing (M0B_MOTION_UNAVAILABLE)
    }
    if (m0bMode == M0B_PLACED || m0bMode == 1) {
        uint32_t way = m0bPlaceWayWithRepeat(m, renderer, d, &op, &spr, &txt, clear || target.kind != COMPOSE_TARGET_APPLICATION, plain, primitive,
                                            spr.whole == 1 ? m0bRuleBoundsKind(boundsKind, r, plain) : op.boundsKind,
                                            spr.whole == 1 ? r : op.bounds);
        if (m->readCoverLive && !clear && target.kind == COMPOSE_TARGET_APPLICATION)
            d->coverItem = m0bCoverNote(m, d, &spr, way);
        if (__builtin_expect(m0bFastArmed, 0)) m0bFastCheckDraw(m, d, way);
        return m0bMode == M0B_PLACED ? way : M0B_TODAY;
    }
    return m0bMode == 2 && why == M0B_WHY_COMPOSED ? d->layers : M0B_TODAY;
}

// The no-object guard's say (compose.c observeResolve): a draw of no instance in an
// interval with an observer the builder proved without the scene's default (COMPOSE_OBSERVER_NO_DEFAULT), because the
// data shows the scene makes none. The composer refused those observers' reads until the next clear; this counts it
// (UNEXPECTED, at the interval's report) and names the draw's source (the runner's COMPOSE_UNOWNED site), once each.
static const char* const m0bUnownedNames[COMPOSE_UNOWNED_SOURCES] = {
    "code with no instance running", "drawGMS1Backgrounds (backgrounds)", "drawGMS1Backgrounds (foregrounds)",
    "drawLegacyTileRun (tiles)", "Particles_drawSystem", "a GMS2 room layer", "Runner_drawGUI (cursor)",
    "DebugOverlay_drawCollisionMasks",
};
static M0B_COLD void m0bNoObject(M0b* m, const M0bDraw* d) {
    static uint32_t said;
    uint32_t source = CtrM0b_unowned < COMPOSE_UNOWNED_SOURCES ? CtrM0b_unowned : COMPOSE_UNOWNED_NONE;
    m->noObjectDraws++;
    if (said & (1u << source)) return;
    said |= 1u << source;
    logInfo("m0b: room %d: UNEXPECTED no-object draw, source %s (call %u; observers 0x%02x refuse their read until the next clear) (game frame %d; M0B_NO_OBJECT)\n",
            (int) m->battle.room, m0bUnownedNames[source], (unsigned) d->call,
            (unsigned) (d->res.observerUnknown & ~m->frame.observersRuntime), (int) m0bGameFrame());
}
#define M0B_NO_OBJECT_GUARD(m, d) \
    do { \
        if (__builtin_expect(((d)->res.observerUnknown & ~(m)->frame.observersRuntime) != 0, 0)) m0bNoObject((m), (d)); \
    } while (0)

// After the draw: the composer's history, the instance's landed bit (compose.h, "The top copy of a hazard": set as soon
// as the answer says the draw landed it, for its later draws of this frame too), the counts, and for a draw
// that went the existing way the layers and the
// move that route really used, read back (it ends on the top layer after a draw on both, two switches or more, else
// on the draw's one layer; its seam code's move is the draw's).
static M0B_CODE void m0bAfter(Renderer* renderer, M0bDraw* d, uint32_t how) {
    M0b* m = m0bState;
    Bs* bs = bsState.bs;
    Compose_commit(&m->cls, &m->frame, &d->res);
    M0B_NO_OBJECT_GUARD(m, d);
    if (__builtin_expect(d->exc != nullptr, 0)) m0bExcAfter(renderer, m, d, how); // an own tracked draw's Bottom overlap, for the next Step
    if (__builtin_expect(m0bInkCheck != 0, 0)) m0bInkChecked(renderer, m, d, how); // a draw made on its ink bound, checked
    if (__builtin_expect(m0bUniform == 2, 0)) m0bUniFull(m, &d->res); // the shadow's class state (ctr_m0b_fast.inc)
    if (d->res.landed != 0 && d->lander != nullptr && !CtrM0b_landed(d->lander)) {
        CtrM0b_land(d->lander);
        m->landed++;
    }
    m->draws++;
    if (m0bMode == M0B_UNCHECKED) { // the timing arm: the two counts its report needs, and no read-back
        m->why[d->why]++;
        if (d->why == M0B_WHY_COMPOSED) m->drawn++;
        return;
    }
    m->kind[d->res.status > COMPOSE_RESOLVED_INVALID_EXCURSION ? COMPOSE_RESOLVED_INVALID_EXCURSION : d->res.status]++;
    m->edge += d->edge;
    m->byCase[M0B_CASES > d->res.resolver ? d->res.resolver : M0B_CASES][d->mask & 3u]++;
    m->why[d->why]++;
    if (d->why == M0B_WHY_COMPOSED) m->drawn++;
    if (how == M0B_L_BOTH && m0bMode == M0B_PLACED) m->placedFills++;
    if (how != M0B_TODAY || d->why == M0B_WHY_CLEAR || d->why == M0B_WHY_PASS) return;
    if (bs == m0bPlain) return; // an unsplit frame (m0bDp): no route beside it to read back
    uint32_t delta = bs->switches - d->switches;
    uint32_t today = bs->layer == BS_BOTTOM ? 2u : (delta >= 2u ? 3u : 1u);
    bool moved = today == 2u && bs->seamActive && ((const BsS*) (const void*) (bs + 1))->move != 0;
    m->compared++;
    m->pair[today][d->mask & 3u]++;
    const char* what = nullptr;
    // A draw the rule worked out for one layer must be on it, with its move (a both draw the route may cut to one copy).
    if ((d->layers == M0B_L_TOP || d->layers == M0B_L_ARENA) && (d->layers != today || (today == 2u && (d->moved != 0) != moved))) {
        m->miss++;
        what = "miss";
        if (d->why == M0B_WHY_COMPOSED) {
            m->wrong++;
            what = "wrong";
        }
    }
    // A fill the rule would emit: the route must have drawn it on both layers.
    if (d->layers == M0B_L_BOTH && d->why == M0B_WHY_COMPOSED) {
        m->miss++;
        m->wrong++;
        what = "wrong";
    }
    uint32_t cmp = m0bRuleCompare(&m->place, today, moved, &d->res, d->inkBottom, m->view[3]);
    // Stage A1: a draw the existing route's own state reads was drawn by its entry. The pieces' place, or a refusal.
    // Motion fallback bypasses m0bPlaceWay, so there is no placement route to read back.
    if ((m0bMode == M0B_PLACED || m0bMode == 1) && d->excFault == 0 && d->route != 0) {
        if (cmp == M0B_CMP_SAME || (cmp == M0B_CMP_BOTH && d->route == 2)) m->placedRoute++;
        else m0bRefuse(m, renderer, d, CTR_PLACE_NO_STATE, 0);
    }
    if (cmp == M0B_CMP_BOTH) {
        m->both++;
    } else if (cmp == M0B_CMP_SAME) {
        m->same++;
    } else {
        m->differ++;
        if (what == nullptr) what = "differ";
    }
    if (what == nullptr) return;
    uint32_t key = (uint32_t) d->object << 16 | (uint32_t) d->call << 12 | (uint32_t) d->why << 8 | today << 4 | d->mask;
    if (what[0] == 'd') {
        for (uint32_t k = 0; M0B_SEEN > k; k++) {
            if (m->seen[k] == key + 1u) return;
        }
    }
    if (m->logged >= M0B_LOG_MOST) return;
    m->seen[m->logged % M0B_SEEN] = key + 1u;
    m->logged++;
    DataWin* dw = renderer->dataWin;
    const char* name = dw != nullptr && dw->objt.count > d->object ? dw->objt.objects[d->object].name : nullptr;
    const ComposePiece* p = d->res.count != 0 ? &d->res.pieces[0] : nullptr;
    logInfo("m0b: %s room %d group %d frame %u draw %u: %s call %d: existing %u%s, worked out %u%s, composer %u (why %d status %d resolver %d writes %d, %d pieces: panel %d at %d,%d clip %d,%d-%d,%d flags %d) box %d,%d-%d,%d y %d; band %d top %d arena %d\n",
            what, (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) d->res.sequence,
            name != nullptr ? name : bsUnnamed, (int) d->call, (unsigned) today, moved ? " moved" : "", (unsigned) d->layers,
            d->moved != 0 ? " moved" : "", (unsigned) d->mask, (int) d->why, (int) d->res.status, (int) d->res.resolver, (int) d->res.writes,
            (int) d->res.count, p != nullptr ? (int) p->panel : -1, p != nullptr ? (int) p->dx : 0, p != nullptr ? (int) p->dy : 0,
            p != nullptr ? (int) p->clipRect.x0 : 0, p != nullptr ? (int) p->clipRect.y0 : 0, p != nullptr ? (int) p->clipRect.x1 : 0,
            p != nullptr ? (int) p->clipRect.y1 : 0, p != nullptr ? (int) p->flags : 0, (int) d->box[0], (int) d->box[1], (int) d->box[2],
            (int) d->box[3], (int) d->instY, (int) m->place.band, (int) m->place.topDy, (int) m->place.bottomDy);
}

// ===[ The short path (compose_m0b 5 and 6: timing arms) ]===
// Mode 3's decision for a draw, with nothing a compare or a compose run needs: no class word of the route's, no
// read-back, no trace, no test's mask. What the composer is told is what m0bBefore tells it, field for field (the
// site, the operands, the target, the instance, the sequence), so its answers are mode 3's and so are the counts.

// One draw's answer and the way it goes (M0B_TODAY, M0B_L_TOP or M0B_L_ARENA), as m0bBefore's in mode 3. The
// sequence number is the next one and is not taken here: the caller takes it when the draw is committed.
M0B_LEAN_IN uint32_t m0bLeanCore(M0b* m, Renderer* renderer, uint32_t call, uint32_t boundsKind, const float* r, float x, float y, float near,
                                 float far, const M0bSprite* spr, M0bDraw* d) {
    const VMContext* vm = renderer->runner->vmContext;
    const Instance* inst = vm->currentInstance;
    bool clear = call == COMPOSE_CALL_CLEAR;
    ComposeSite site;
    ComposeOperands op;
    ComposeTarget target;
    target.kind = CtrRenderer_bsAppBound(renderer) ? COMPOSE_TARGET_APPLICATION : COMPOSE_TARGET_SURFACE;
    target.reserved[0] = target.reserved[1] = target.reserved[2] = 0;
    target.generation = 0;
    bool known = inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex;
    site.object = known ? m0bDrawnAs(m, vm, inst) : COMPOSE_NO_OBJECT;
    if (__builtin_expect(m0bWatch >= 0, 0)) m0bSiteSay(vm, inst, call, site.object, nullptr);
    int32_t sub = vm->currentEventSubtype;
    site.event = vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                 : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW);
    site.call = (uint8_t) call;
    // m0bSpriteOf's answer.
    int32_t tpag = spr->tpag;
    site.asset = 0 > tpag || m->sprites == nullptr || (uint32_t) tpag >= m->spriteItems || m->sprites[tpag] >= M0B_TWO_SPRITES ? -1
                                                                                                                         : m->sprites[tpag];
    op.instY = known ? (float) inst->y : 0.0f; m0bEntryOperands(&m->frame, known ? inst : nullptr, &op);
    op.x = x;
    op.y = y;
    op.bounds[0] = op.bounds[1] = op.bounds[2] = op.bounds[3] = 0.0f;
    op.quad = 0;
    op.excursion = 0; // no tracked site: an admitted interval has none without the motion contract (ComposeSourcePlan.motion 0)
    const float* w = renderer->gmlMatrices[MATRIX_WORLD].m;
    bool plain = w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f;
    op.boundsKind = (uint8_t) m0bRuleBounds(boundsKind, r, plain, near, far, op.bounds);
    d->quad = 0;
    if (spr->whole == 1 && !m0bRuleQuadFar(x, y, spr->originX, spr->originY, spr->xscale, spr->yscale, spr->angle, m->view)) {
        float frameBox[4];
        if (m0bQuad(m, renderer, spr, x, y, plain, m->view, frameBox) != 0) {
            op.quad = 1;
            op.boundsKind = COMPOSE_BOUNDS_ACTUAL;
            d->quad = frameBox[0] != op.bounds[0] || frameBox[1] != op.bounds[1] || frameBox[2] != op.bounds[2] || frameBox[3] != op.bounds[3]
                          ? 2 : 1;
            memcpy(op.bounds, frameBox, sizeof(frameBox));
        }
    }
    d->instance = known ? inst->instanceId : 0;
    d->lander = known ? (Instance*) inst : nullptr; // the bit is the one write: the short path reads the instance as const
    d->had = d->lander != nullptr && CtrM0b_landed(d->lander) ? 1 : 0;
    op.landed = d->had;
    d->call = (uint8_t) call;
    Compose_resolve(&m->frame, &site, d->instance, &op, &target, &m->cls, m->sequence, &d->res);
    bool moved = false;
    d->layers = clear ? M0B_L_NONE : (uint8_t) m0bRuleAnswer(&m->place, &d->res, &moved, &d->why);
    if (clear) d->why = M0B_WHY_CLEAR;
    d->moved = moved;
    return d->why == M0B_WHY_COMPOSED ? d->layers : M0B_TODAY;
}

// After the draw, as m0bAfter's in mode 3: the composer's history, the instance's landed bit, the counts (with
// m0bBefore's, which a draw that leaves a run must not count twice), and how the draw went, for a run's next one.
M0B_LEAN_IN void m0bLeanDone(M0b* m, const M0bDraw* d) {
    m->sequence++;
    Compose_commit(&m->cls, &m->frame, &d->res);
    M0B_NO_OBJECT_GUARD(m, d);
    if (d->had == 0 && d->res.landed != 0 && d->lander != nullptr) {
        CtrM0b_land(d->lander);
        m->landed++;
    }
    m->draws++;
    m->why[d->why]++;
    if (d->why == M0B_WHY_COMPOSED) m->drawn++;
    if (d->quad != 0) {
        m->quads++;
        if (d->quad == 2) m->wider++;
    }
    if ((d->res.writes & COMPOSE_WRITE_FILL) != 0) m->fills[d->call == COMPOSE_CALL_SPRITE ? 0 : d->call == COMPOSE_CALL_RECT ? 1 : 2]++;
    m->last = d->why == M0B_WHY_COMPOSED ? d->layers : (uint8_t) M0B_L_NONE;
    m->lastMoved = d->moved;
}

// Every entry's two halves in modes 5 and 6 (m0bGoBefore, m0bGoAfter). The sprite entries' note is taken as m0bBefore
// takes it: read, and left saying no sprite.
static M0B_LEAN_CODE uint32_t m0bLeanBefore(Renderer* renderer, uint32_t call, uint32_t boundsKind, const float* r, float x, float y, float near,
                                            float far, bool primitive, M0bDraw* d, const float* routeBox, uint32_t routeKind) {
    (void) primitive;
    (void) routeBox;
    (void) routeKind;
    uint32_t how = m0bLeanCore(m0bState, renderer, call, boundsKind, r, x, y, near, far, &m0bSpr, d);
    m0bSpr.tpag = -1;
    m0bSpr.whole = 0;
    return how;
}

static M0B_LEAN_CODE void m0bLeanAfter(Renderer* renderer, M0bDraw* d, uint32_t how) {
    (void) renderer;
    (void) how;
    m0bLeanDone(m0bState, d);
}

// The layer for a draw by its answer: m0bLayer's, asked only when the layers are not already as the draw needs them
// (outside a frame of the seam route the switch does nothing for the layer that is bound).
M0B_LEAN_IN void m0bLeanLayer(Renderer* renderer, uint32_t how, bool moved) {
    const Bs* bs = bsState.bs;
    int32_t layer = how == M0B_L_TOP ? BS_TOP : BS_BOTTOM;
    if (bs->seamActive || bs->layer != layer) m0bLayer(renderer, layer, moved);
}

// The sprite entry in modes 5 and 6: m0bDrawSprite's draw, its call's facts kept in registers.
static M0B_LEAN_CODE void m0bLeanSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                        float yscale, float angleDeg, uint32_t color, float alpha) {
    M0b* m = m0bState;
    tpagIndex = m0bNapstaDrawItem(m, renderer, tpagIndex);
    const M0bSprite spr = { tpagIndex, originX, originY, xscale, yscale, angleDeg, color, alpha, 1 };
    float r[4];
    uint32_t kind = m0bBoxUsed(renderer, m0bSpriteBox(r, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, alpha), tpagIndex);
    M0bDraw d;
    uint32_t how = m0bLeanCore(m, renderer, COMPOSE_CALL_SPRITE, kind, r, x, y, 0.0f, 0.0f, &spr, &d);
    if (how == M0B_TODAY) {
        m->today.drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
    } else {
        m0bLeanLayer(renderer, how, d.moved != 0);
        bsState.bs->inner->drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
    }
    m0bLeanDone(m, &d);
}

#if defined(UTK_PLAIN_RUNS)
// Mode 6: a run's later sprite at (x, y), before the run draws it (the wrappers of the runner's CtrUtk_plainAt and
// CtrUtk_turnedFast ask first: BS_M0B_RUN_AT). 0: not this code's (no composed frame's room draw, or another mode):
// the wrapper goes on as it did. 1: the draw leaves the run, nothing done and nothing committed: the runner draws it
// the full way. 2: the run drew it, and it is committed and counted.
// The draw is the sprite entry's with the run's kept draw (the first draw of the run, which went the full way just
// before: its item, origin, scale, and its angle unless the run is a turned one) at the instance the runner has put
// in the context, as the full way has it (drawInstanceNormally's context for a default draw).
static M0B_LEAN_CODE int32_t m0bRunAt(Renderer* renderer, float x, float y, int32_t turned);
#if defined(M0B_TC_FRONT)
// The cameras' release form (z_battlesplit.c's M0B_TC_FRONT): the runner's single run draws come to the cameras' own
// entries first (their callers select them: ctr_magic_legacy.inc, and on the Old ctr_fbrtall.c for the plain one),
// which make the cameras' ask CtrM0b_runAt makes below in other builds, then call the split's wrapper by its own name.
// In this form the rest of CtrM0b_runAt is 0 (m0bMode placed, the runs off), so the wrapper goes on as that ask's 0
// let it. Defined here, beside the ask they take over, as the camera area's code (.text_twocam).
M0B_TC_STATE_CODE bool CtrTcRun_plainAt(Renderer* renderer, float x, float y) {
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) {
        int32_t k = m0bTcRunAt(renderer, x, y, 0.0f, 0);
        if (k != 0) return k == 2;
    }
    return __wrap_CtrUtk_plainAt(renderer, x, y);
}
M0B_TC_STATE_CODE bool CtrTcRun_turnedFast(Renderer* renderer, float x, float y, float angleDeg) {
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) {
        int32_t k = m0bTcRunAt(renderer, x, y, angleDeg, 1);
        if (k != 0) return k == 2;
    }
    return __wrap_CtrUtk_turnedFast(renderer, x, y, angleDeg);
}
#endif
M0B_LEAN_CODE int32_t CtrM0b_runAt(Renderer* renderer, float x, float y, float angleDeg, int32_t turned) {
#if defined(CTRPORT_TWOCAM) && !defined(M0B_TC_FRONT) // (in M0B_TC_FRONT's form the cameras' run front asks first)
    if (__builtin_expect(m0bTcOn != 0, 0) && m0bTcIsLive()) return m0bTcRunAt(renderer, x, y, angleDeg, turned);
#endif
    M0b* m = m0bState;
    if (m0bMode == M0B_PLACED) return m0bRunAt(renderer, x, y, turned); // the pieces' frame (ctr_m0b_fast.inc, compose_m0b_runs)
    if (m0bMode != M0B_LEAN_RUNS || m == nullptr || !m->live || !m->composed) return 0;
    Bs* bs = bsState.bs;
    // Not the table this frame's entries are in: the full way, whatever it is.
    if (bs == nullptr || renderer == nullptr || renderer != bs->renderer || !BS_FRONT_IS(renderer, &bs->outer)) return 1;
    float f[5];
    int32_t tpagIndex = CtrUtk_bsRunDraw11f(f);
    if (m0bNapstaDrawItem(m, renderer, tpagIndex) != tpagIndex) return 1;
    float angle = turned != 0 ? angleDeg : f[4];
    const M0bSprite spr = { tpagIndex, f[0], f[1], f[2], f[3], angle, 0, 0.0f, 1 };
    float r[4];
    uint32_t raw = m0bSpriteBox(r, renderer, tpagIndex, x, y, f[0], f[1], f[2], f[3], angle, 0.0f);
    uint32_t kind = m0bBoxKindOf(raw);
    M0bDraw d;
    uint32_t how = m0bLeanCore(m, renderer, COMPOSE_CALL_SPRITE, kind, r, x, y, 0.0f, 0.0f, &spr, &d);
    uint32_t run = m0bRuleRun(m->last, m->lastMoved != 0, bs->seamActive, how == M0B_TODAY ? (uint32_t) M0B_L_NONE : how, d.moved != 0, d.why);
    bool route = run == M0B_RUN_ROUTE;
    if (route) {
        // The route's own test, as its wrapper makes it: the run's object is the class cache's (the draw before went
        // the existing way and set it).
        Bs* watch = bsRunWatch11f(renderer);
        run = watch != nullptr && bsRunLeaves11f(watch, x, y, angleDeg, turned != 0) ? M0B_RUN_LEAVES : M0B_RUN_STAYS;
    }
    if (run != M0B_RUN_STAYS) {
        m->runLeft++;
        return 1;
    }
    bool drawn = turned != 0 ? __real_CtrUtk_turnedFast(renderer, x, y, angleDeg) : __real_CtrUtk_plainAt(renderer, x, y);
    if (!drawn) {
        m->runRefused++;
        return 1;
    }
    m0bBoxUsed(renderer, raw, tpagIndex);
    m0bLeanDone(m, &d); // how it went is how the draw before it went: the layers are as they stood
    if (route) m->runRoute++;
    else m->runStayed++;
    return 2;
}
#else
M0B_LEAN_CODE int32_t CtrM0b_runAt(Renderer* renderer, float x, float y, float angleDeg, int32_t turned) {
    (void) renderer, (void) x, (void) y, (void) angleDeg, (void) turned;
    return 0;
}
#endif

// Modes 6 and 7: the runner has gathered n positions for a batch (the wrapper of CtrUtk_plainBatch asks first:
// BS_M0B_GATHER). The batch is not drawn while a frame is composed (BS_M0B_BATCH0, BS_M0B_BATCH: it carries no
// instance to ask with), so the runner draws its first position through CtrUtk_plainAt and gathers again from the
// next: what that costs is the runner's, and it is counted here so a reading of mode 6 can set it apart (mode 7
// pays it on the existing route).
M0B_LEAN_CODE void CtrM0b_gather(int32_t n) {
    M0b* m = m0bState;
    if ((m0bMode != M0B_LEAN_RUNS && m0bMode != M0B_BATCH_OFF) || m == nullptr || !m->live || !m->composed || 0 >= n) return;
    m->gathers++;
    m->gathered += (uint32_t) n;
}

// The two halves every entry below calls: m0bBefore and m0bAfter, or in modes 5 and 6 the short path's (m0bViews
// sets them with the frame's entries).
static uint32_t (*m0bGoBefore)(Renderer* renderer, uint32_t call, uint32_t boundsKind, const float* r, float x, float y, float near, float far,
                               bool primitive, M0bDraw* d, const float* routeBox, uint32_t routeKind) = m0bBefore;
static void (*m0bGoAfter)(Renderer* renderer, M0bDraw* d, uint32_t how) = m0bAfter;

// A fill by the answer (m0bRuleFill; a frame that is not lifted): its piece on each panel is that panel's layer here.
// On each layer the view's rectangle is drawn, never the call's own geometry: a rectangle's colour, or a sprite's item
// from a source rectangle of M0B_FILL_SPAN about the middle of the texel the call puts under the view. Then the top
// layer again, as the route leaves it after a draw on both. (The legacy present's margin note, bsFlNote, went with
// that present: retiredel.)
static M0B_CODE void m0bFill(Renderer* renderer) {
    const M0bFillCall* f = &m0bFillCall;
    const float* v = m0bState->view;
    for (int32_t k = 0; 2 > k; k++) {
        m0bLayer(renderer, k == 0 ? BS_TOP : BS_BOTTOM, false);
        if (0 > f->tpag) {
            BS_IN->drawRectangle(renderer, v[0], v[1], v[2], v[3], f->color, f->alpha, false);
        } else {
            BS_IN->drawSpritePart(renderer, f->tpag, f->sx + 0.5f - M0B_FILL_SPAN * 0.5f, f->sy + 0.5f - M0B_FILL_SPAN * 0.5f, M0B_FILL_SPAN,
                                  M0B_FILL_SPAN, v[0], v[1], (v[2] - v[0]) / M0B_FILL_SPAN, (v[3] - v[1]) / M0B_FILL_SPAN,
                                  0.0f, 0.0f, 0.0f, f->color, f->alpha);
        }
    }
    m0bLayer(renderer, BS_TOP, false);
}

// compose_m0b_quiet = 1: whether a placed draw (its answer in, nothing of it yet at the backend) is left out of the
// backend. The renderer's entry would drop its call, and each extend copy's (made at the call's alpha), as Original's
// does: CtrRenderer_alphaNoop, e5x's own test. The answer must hold nothing the backend draws of its own or keeps
// across draws: no fill, no pass, no group piece, and no group run open from the draw before (a run ends at a draw
// outside it, ctr_place_piece.h), nor a test that changes the pieces (the uncut list, the group fixture). The draw is
// committed and landed after, as every draw is. The first look at the alpha is a bound wider than the test's (makeColor
// gives 0 only below 0.5 / 255), so the renderer is asked only near 0, and a constant 1 asks nothing.
// `fast`: a fast entry's ask. An answer the fast entries leave to the full entry (m0bFastDrawOf: a fill, a piece not a
// moved copy on a panel, too many pieces) is not counted there: the full entry asks again and counts it once.
static M0B_CODE bool m0bQuietAsk(const Renderer* renderer, const ComposeResolved* res, float alpha, bool fast) {
    if (!CtrRenderer_alphaNoop(renderer, alpha)) return false;
    uint32_t shape = res->count > COMPOSE_MAX_PIECES || (res->writes & COMPOSE_WRITE_FILL) != 0;
    for (uint32_t k = 0; shape == 0 && res->count > k; k++) shape |= (uint32_t) res->pieces[k].op | ((uint32_t) res->pieces[k].panel & ~1u);
    if (shape != 0 && fast) return false; // (COMPOSE_OP_TRANSLATE is 0, the panels are 0 and 1)
    uint32_t odd = shape | (res->status == COMPOSE_RESOLVED_PASS || m0bState->groupLast != 0 || m0bUncut != 0 || m0bFakeGroup != 0);
    if (odd != 0) {
        if (8u > m0bQuietN.kept) { // which draws, and why: the first 8 a report
            const VMContext* vm = renderer->runner->vmContext;
            const Instance* inst = vm->currentInstance;
            const DataWin* dw = renderer->dataWin;
            int32_t obj = inst != nullptr ? inst->objectIndex : -1;
            const char* name = dw != nullptr && obj >= 0 && dw->objt.count > (uint32_t) obj ? dw->objt.objects[obj].name : nullptr;
            uint32_t why = (res->count > COMPOSE_MAX_PIECES ? 1u : 0u) | ((res->writes & COMPOSE_WRITE_FILL) != 0 ? 2u : 0u) |
                           (res->status == COMPOSE_RESOLVED_PASS ? 4u : 0u) | (m0bState->groupLast != 0 ? 8u : 0u) |
                           (m0bUncut != 0 || m0bFakeGroup != 0 ? 16u : 0u);
            uint32_t ops = 0, panels = 0;
            for (uint32_t k = 0; COMPOSE_MAX_PIECES > k && res->count > k; k++) {
                ops |= 1u << (res->pieces[k].op & 7u);
                panels |= 1u << (res->pieces[k].panel & 7u);
            }
            logInfo("m0bz: placed all the same: object %d (%s) game frame %d, sequence %u, resolver %u, status %u, %u pieces "
                    "(ops %02x, panels %02x), why %02x (1 pieces over, 2 fill, 4 pass, 8 a group run open, 16 a test)\n",
                    (int) obj, name != nullptr ? name : "?", (int) renderer->runner->frameCount, (unsigned) res->sequence,
                    (unsigned) res->resolver, (unsigned) res->status, (unsigned) res->count, (unsigned) ops, (unsigned) panels,
                    (unsigned) why);
        }
        m0bQuietN.kept++;
        return false;
    }
    m0bQuietN.draws++;
    m0bQuietN.pieces += res->count;
    return true;
}
static inline __attribute__((always_inline)) bool m0bQuiet(const Renderer* renderer, const ComposeResolved* res, float alpha, bool fast) {
    return __builtin_expect(m0bQuietOn != 0 && !(alpha >= 0.0625f), 0) && m0bQuietAsk(renderer, res, alpha, fast);
}

// One game draw. PLACE fills r_ as the existing wrappers do; TODAY is the existing route's entry, CALL the renderer's.
// POST: what the existing route's entry does after its draw that a composed draw must do too. PIECE: what is drawn
// under a piece the backend takes (d_ the draw, k_ the piece): CALL, but for an entry whose call a resolver's extend
// changes (compose_extend.h).
// QUIET: the call's alpha, for m0bQuiet (1.0f where an entry has none to give). HOOK (M0B_DRAW_ROUTE_H; (void) 0 in
// every other entry): run with the answer in (how_, d_), before anything of the draw is drawn: the rectangle entry's
// replay of a kept last draw under its fill (m0bRetainReplay).
// M0B_T is m->today in every build: a live camera frame's table is put there (m0bTcFrame) and legacy Split's put back
// at its fall or end (m0bTcFall, m0bTcDone), so the entries read one table as they did before the cameras.
#define M0B_T (m0bState->today)
#define M0B_DRAW_X(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL) \
    M0B_DRAW_XQ(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, CALL, 1.0f)
#define M0B_DRAW_XP(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE) \
    M0B_DRAW_XQ(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, 1.0f)
#define M0B_DRAW_XQ(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, QUIET) \
    M0B_DRAW_ROUTE(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, QUIET, r_, BOUNDS)
#define M0B_DRAW_ROUTE(POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, QUIET, ROUTE, ROUTE_KIND) \
    M0B_DRAW_ROUTE_H((void) 0, POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, QUIET, ROUTE, ROUTE_KIND)
#define M0B_DRAW_ROUTE_H(HOOK, POST, NEAR, FAR, CALLKIND, BOUNDS, PLACE, PX, PY, TODAY, CALL, PIECE, QUIET, ROUTE, ROUTE_KIND) \
    do {                                                                                                  \
        float r_[4] = { 1.0f, 0.0f, 0.0f, 0.0f };                                                         \
        PLACE;                                                                                            \
        M0bDraw d_;                                                                                       \
        uint32_t placed_ __attribute__((unused)) = 0;                                                     \
        uint32_t how_ = m0bGoBefore(renderer, (CALLKIND), (BOUNDS), r_, (PX), (PY), (NEAR), (FAR), false, &d_, ROUTE, ROUTE_KIND); \
        HOOK;                                                                                             \
        if (how_ == M0B_TODAY) {                                                                          \
            TODAY;                                                                                        \
        } else if (how_ == M0B_L_BOTH) {                                                                  \
            m0bFill(renderer);                                                                            \
        } else if (how_ == M0B_PIECES) {                                                                  \
            if (!m0bQuiet(renderer, &d_.res, (QUIET), false)) {                                           \
                m0bPlaceBegin(renderer);                                                                  \
                for (uint32_t k_ = 0; d_.res.count > k_ && COMPOSE_MAX_PIECES > k_ && d_.refuse == 0; k_++) { \
                    for (uint32_t j_ = 0, n_ = m0bPieceDraws(m0bState, &d_, k_); n_ > j_ && d_.refuse == 0; j_++) { \
                        uint32_t piece_ = m0bPlacePiece(renderer, &d_, k_, j_);                            \
                        if (piece_ != 0) {                                                               \
                            PIECE;                                                                        \
                            if (((CALLKIND) == COMPOSE_CALL_SPRITE || (CALLKIND) == COMPOSE_CALL_RECT) &&     \
                                m0bState->readCoverLive && d_.coverItem != -1)                            \
                                m0bCoverPiece(renderer, m0bState, &d_, ROUTE);                            \
                        }                                                                                 \
                        if (d_.refuse == 0) placed_ |= 1u << k_;                                           \
                    }                                                                                     \
                }                                                                                         \
                m0bPlaceEnd(renderer);                                                                    \
            }                                                                                             \
            POST;                                                                                         \
        } else {                                                                                          \
            m0bLayer(renderer, how_ == M0B_L_TOP ? BS_TOP : BS_BOTTOM, d_.moved != 0);                    \
            CALL;                                                                                         \
            POST;                                                                                         \
        }                                                                                                 \
        m0bGoAfter(renderer, &d_, how_);                                                                  \
    } while (0)
#define M0B_DRAW(...) M0B_DRAW_X((void) 0, 0.0f, 0.0f, __VA_ARGS__)
#define M0B_ACTUAL COMPOSE_BOUNDS_ACTUAL
#define M0B_TURNED(angle) ((angle) == 0.0f ? COMPOSE_BOUNDS_ACTUAL : COMPOSE_BOUNDS_UNKNOWN)
// A surface draw's box is its width and height as passed: -1 (the whole surface) is no bound of its ink.
#define M0B_SURFACE(angle, w, h) m0bRuleSurfaceKind((angle), (w), (h))
// A line's ink reaches its width past its ends' box, and a row or column more where the renderer snaps it.
#define M0B_LINE(width) ((width) > 0.0f ? (width) + 2.0f : 2.0f)

// A resolver's extend (compose_extend.h), for the two calls it changes. The composer placed the call; here is the
// geometry, made before a backend sees it, so every backend draws the same (ctr_place_piece.h). Only where pieces
// are drawn: m0bAdmit keeps an interval with such a resolver on the existing route in every other mode.
#if defined(CTRPORT_DRAWCHECK)
// The recorder's EXTD record (ctr_drawcheck.c): each ask of the extend rule, with what it gave.
void CtrDrawcheck_extend(uint32_t mode, uint32_t piece, const ComposePiece* pieces, uint32_t count, float viewY, float cy, const float* in,
                         uint32_t nIn, const float* out, uint32_t nOut);
#define M0B_DC_EXTEND(...) CtrDrawcheck_extend(__VA_ARGS__)
#else
#define M0B_DC_EXTEND(...) ((void) 0)
#endif
// A filled triangle the view's bottom edge cut: the triangle carried to the bottom panel's last row, under every
// piece the same one.
static M0B_CODE void m0bTriangleMoved(Renderer* renderer, const M0bDraw* d, float x1, float y1, float x2, float y2, float x3, float y3,
                                      uint32_t color1, uint32_t color2, uint32_t color3, float alpha, bool outline) {
    const M0b* m = m0bState;
    float xy[6] = { x1, y1, x2, y2, x3, y3 };
#if defined(CTRPORT_DRAWCHECK)
    const float given[6] = { x1, y1, x2, y2, x3, y3 };
    bool moved = m0bRuleExtendTriangle(d->extend, outline, d->res.pieces, d->res.count, m->frame.viewY, m->frame.cy, xy);
    if (!outline) // the composer extends filled shapes only (an outline is three lines)
        M0B_DC_EXTEND(d->extend, 0xFFFFFFFFu, d->res.pieces, d->res.count, m->frame.viewY, m->frame.cy, given, 6u, xy, moved ? 6u : 0u);
#else
    m0bRuleExtendTriangle(d->extend, outline, d->res.pieces, d->res.count, m->frame.viewY, m->frame.cy, xy);
#endif
    BS_IN->drawTriangle(renderer, xy[0], xy[1], xy[2], xy[3], xy[4], xy[5], color1, color2, color3, alpha, outline);
}
// A part drawn upright: after the call's own part, the mirrored copies this piece shows outside the PC view.
static M0B_CODE void m0bPartCopies(Renderer* renderer, const M0bDraw* d, uint32_t index, int32_t tpagIndex, float srcOffX, float srcOffY,
                                   float srcW, float srcH, float x, float y, float xscale, float yscale, float angleDeg, uint32_t color,
                                   float alpha) {
    const M0b* m = m0bState;
    ComposeExtendPart part = { srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale }, copy[COMPOSE_EXTEND_REFLECT_MAX];
#if defined(CTRPORT_DRAWCHECK)
    const float given[9] = { srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg }; // the part and its angle (the rule's)
#endif
    if (index >= d->res.count || index >= COMPOSE_MAX_PIECES) {
        M0B_DC_EXTEND(d->extend, index, d->res.pieces, d->res.count, m->frame.viewY, m->frame.cy, given, 9u, nullptr, 0u); // no copy made
        return;
    }
    uint32_t n = m0bRuleExtendPart(d->extend, angleDeg, &part, &d->res.pieces[index], m->frame.viewY, m->frame.cy, copy);
    M0B_DC_EXTEND(d->extend, index, d->res.pieces, d->res.count, m->frame.viewY, m->frame.cy, given, 9u, n != 0 ? &copy[0].sx : nullptr, 8u * n);
    for (uint32_t i = 0; n > i; i++) {
        const ComposeExtendPart* c = &copy[i];
        BS_IN->drawSpritePart(renderer, tpagIndex, c->sx, c->sy, c->sw, c->sh, c->x, c->y, c->xs, c->ys, 0.0f, 0.0f, 0.0f, color, alpha);
    }
}

// ---[ The kept last draw (ctr_m0b_rule.h, m0bRuleRetain*; compose_pack.h, COMPOSE_EXTEND_RETAIN) ]---
// A drawSprite entry's draw while the interval's slot can still keep (m0bRetainOn): kept (m0bRuleRetainKeep) when it
// is a game instance's own draw, answered by the kept row, and placed whole on Top: some pieces, every one on the Top
// panel and each one placed (`placed`: their bits, 0 for a draw the backend did not take whole). The arguments are the
// call's own, as the replay gives them back to the same entry's draw.
static M0B_COLD void m0bRetainSprite(const Renderer* renderer, const ComposeResolved* res, uint32_t placed, uint32_t object,
                                     uint32_t instance, int32_t tpag, float x, float y, float originX, float originY, float xscale,
                                     float yscale, float angle, uint32_t color, float alpha) {
    M0b* m = m0bState;
    uint32_t n = res->count;
    if (res->resolver != m->retainRow || m->refused != 0 || instance == 0 || n == 0 || n > COMPOSE_MAX_PIECES || placed != (1u << n) - 1u)
        return;
    for (uint32_t k = 0; n > k; k++) {
        if (res->pieces[k].panel != COMPOSE_PANEL_TOP) return;
    }
    const M0bRetainSlot draw = { tpag, x, y, originX, originY, xscale, yscale, angle, color, alpha, 0, 0, 0 };
    m0bRuleRetainKeep(&m->retain, &m->retainN, (uint32_t) renderer->runner->frameCount, m0bhHold.heldPass != 0, instance, res->resolver,
                      object, &draw);
}

// The rectangle entry's hook (M0B_DRAW_ROUTE_H), the named fill's answer in and nothing of it drawn yet: on the Steps
// the slot is armed for (m0bRuleRetainFill), the kept draw drawn once now, under the fill, with its own row's answer:
// asked as its own object with no instance (m0bBefore's m0bRetainNow branch), its pieces through the same backend
// bracket a drawSprite entry makes, and committed (one draw of the composer's, no engine call: m0bAfter's per-call
// counts are not touched). Its sequence is the fill's; the fill takes the next. m0bPlaceWay's scratch (the bracket,
// the fill colour, the piece list, the fill call) is the fill's again after it. A replay the row did not answer, or
// whose pieces the backend did not take whole, is refused, counted, and the slot retires.
static M0B_COLD void m0bRetainReplay(Renderer* renderer, M0bDraw* fill, uint32_t how, float alpha) {
    M0b* m = m0bState;
    if (how != M0B_PIECES || fill->res.resolver != m->retainFill || (fill->res.writes & COMPOSE_WRITE_FILL) == 0) return;
    Runner* runner = renderer->runner;
    M0bRetainSlot* s = &m->retain;
    bool gone = false;
    if (m0bRuleRetainPhase(s) == M0B_RETAIN_KEPT) { // (read without touching the map's lookup cache: hmget_ts)
        ptrdiff_t at;
        int key = (int) s->instance; // (stb_ds takes the key's address in this build: an lvalue)
        const Instance* inst = runner->instancesById != nullptr ? hmget_ts(runner->instancesById, key, at) : nullptr;
        gone = !m0bLive(inst);
    }
    if (!m0bRuleRetainFill(s, &m->retainN, (uint32_t) runner->frameCount, m0bhHold.heldPass != 0, gone, alpha >= 1.0f, m->epoch)) return;
    const CtrPlaceDraw placeDraw = m->placeDraw;
    const CtrPlacePiece placeFill = m->placeFill;
    CtrPlacePiece placeList[COMPOSE_MAX_PIECES];
    memcpy(placeList, m->placeList, sizeof(placeList));
    const M0bFillCall fillCall = m0bFillCall;
    uint32_t sequence = fill->res.sequence;
    m->sequence = sequence;
    VMContext* vm = runner->vmContext;
    Instance* was = vm->currentInstance;
    vm->currentInstance = nullptr;
    float x = s->x, y = s->y, r[4] = { 1.0f, 0.0f, 0.0f, 0.0f }, routeBox[4];
    M0B_ALPHA(s->alpha);
    m0bSpr = (M0bSprite) { s->tpag, s->originX, s->originY, s->xscale, s->yscale, s->angle, s->color, s->alpha, 1 };
    bsSpritePlace(routeBox, renderer, s->tpag, x, y, s->originX, s->originY, s->xscale, s->yscale, s->angle);
    uint32_t kind = m0bBoxUsed(renderer, m0bSpriteBox(r, renderer, s->tpag, x, y, s->originX, s->originY, s->xscale, s->yscale, s->angle, s->alpha),
                               s->tpag);
    M0bDraw d;
    d.object = fill->object; // (the running instance's object, which the replay is not asked as: m0bRuleRetainSite)
    m0bRetainNow = s;
    uint32_t got = m0bBefore(renderer, COMPOSE_CALL_SPRITE, kind, r, x, y, 0.0f, 0.0f, false, &d, routeBox, M0B_ACTUAL);
    m0bRetainNow = nullptr;
    bool drawn = false;
    if (got == M0B_PIECES && d.res.resolver == m->retainRow) {
        m0bPlaceBegin(renderer);
        for (uint32_t k = 0; d.res.count > k && COMPOSE_MAX_PIECES > k && d.refuse == 0; k++) {
            for (uint32_t j = 0, n = m0bPieceDraws(m, &d, k); n > j && d.refuse == 0; j++) {
                uint32_t piece = m0bPlacePiece(renderer, &d, k, j);
                if (piece != 0)
                    BS_IN->drawSprite(renderer, s->tpag, x, y, s->originX, s->originY, s->xscale, s->yscale, s->angle, s->color,
                                      m0bSpritePieceAlpha(s->alpha, piece - 1u));
            }
        }
        m0bPlaceEnd(renderer);
        drawn = d.refuse == 0;
    }
    if (drawn) {
        Compose_commit(&m->cls, &m->frame, &d.res);
    } else {
        m0bRuleRetainRefused(s, &m->retainN);
        logInfo("m0bk: room %d group %d: the kept draw of row %u was not drawn as the row's (way %u, resolver %u, refusal %u): "
                "the slot retires, the fill draws without it (game frame %d; M0B_RETAIN_UNDRAWN)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->retainRow, (unsigned) got, (unsigned) d.res.resolver,
                (unsigned) d.refuse, (int) runner->frameCount);
    }
    vm->currentInstance = was;
    m->placeDraw = placeDraw;
    m->placeFill = placeFill;
    memcpy(m->placeList, placeList, sizeof(placeList));
    m0bFillCall = fillCall;
    fill->res.sequence = sequence + 1u;
    m->placeDraw.sequence = sequence + 1u;
    m->sequence = sequence + 2u;
}

void CtrRenderer_drawPartsNearest(Renderer* renderer, const RendererVtable* inner, int32_t item, const ComposeExtendPart* parts,
                                   uint32_t count, uint32_t color, float alpha);

// The whole-sprite extension replaces this one draw, not the sprite asset or any other draw of it.
static M0B_COLD void m0bMirrorSprite(Renderer* renderer, int32_t item, float x, float y, float ox, float oy,
                                     float xs, float ys, float angle, uint32_t color, float alpha) {
    const TexturePageItem* t = &renderer->dataWin->tpag.items[item];
    const ComposeFrame* f = &m0bState->frame;
    // The flash is upright after its half-turn: the right half of the source is the left half on screen.
    if (angle == 180.0f) xs = -xs, ys = -ys;
    const float sw = (float) t->sourceWidth, sh = (float) t->sourceHeight;
    const float origin = (ox - (float) t->targetX) * sw / (float) t->targetWidth;
    const ComposeExtendPart full = {0, 0, sw, sh, x, y + ((float) t->targetY - oy) * ys,
                                    xs * (float) t->targetWidth / sw, ys * (float) t->targetHeight / sh};
    ComposeExtendPart halves[2];
    ComposeExtend_mirrorLeft(&full, origin, x, f->viewX, f->cx, halves);
    CtrRenderer_drawPartsNearest(renderer, BS_IN, item, halves, 2, color, alpha);
}

static M0B_CODE void m0bDrawSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                   float yscale, float angleDeg, uint32_t color, float alpha) {
    tpagIndex = m0bNapstaDrawItem(m0bState, renderer, tpagIndex);
    M0B_ALPHA(alpha);
    m0bSpr = (M0bSprite) { tpagIndex, originX, originY, xscale, yscale, angleDeg, color, alpha, 1 };
    float routeBox[4];
    bsSpritePlace(routeBox, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg);
    M0B_DRAW_ROUTE((__builtin_expect(m0bRetainOn != 0, 0)
                        ? m0bRetainSprite(renderer, &d_.res, how_ == M0B_PIECES && d_.refuse == 0 ? placed_ : 0u, d_.object, d_.instance,
                                          tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha)
                        : (void) 0),
                0.0f, 0.0f, COMPOSE_CALL_SPRITE, m0bBoxKind,
                uint32_t m0bBoxKind = m0bBoxUsed(renderer, m0bSpriteBox(r_, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, alpha), tpagIndex), x, y,
                M0B_T.drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha),
                BS_IN->drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha),
                (d_.extend == COMPOSE_EXTEND_MIRROR_LEFT && (angleDeg == 0.0f || angleDeg == 180.0f)
                    ? m0bMirrorSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color,
                                      m0bSpritePieceAlpha(alpha, piece_ - 1u))
                    : BS_IN->drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color,
                                        m0bSpritePieceAlpha(alpha, piece_ - 1u))), alpha, routeBox, M0B_ACTUAL);
}
static M0B_CODE void m0bDrawSpritePart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x,
                                       float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color,
                                       float alpha) {
    M0B_ALPHA(alpha);
    m0bSpr.tpag = tpagIndex;
    float routeBox[4];
    bsBox(routeBox, x, y, x + srcW * xscale, y + srcH * yscale);
    M0B_DRAW_ROUTE((void) 0, 0.0f, 0.0f, COMPOSE_CALL_SPRITE, m0bBoxKind,
                uint32_t m0bBoxKind = m0bBoxUsed(renderer, m0bPartBox(r_, renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, alpha), tpagIndex), x, y,
                M0B_T.drawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha),
                BS_IN->drawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha),
                (BS_IN->drawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha),
                 d_.extend != COMPOSE_EXTEND_NONE
                     ? m0bPartCopies(renderer, &d_, k_, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, color, alpha)
                     : (void) 0),
                alpha, routeBox, M0B_TURNED(angleDeg));
}
static M0B_CODE void m0bDrawSpritePartColor(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH,
                                            float x, float y, float xscale, float yscale, float angleDeg, float pivotX, float pivotY,
                                            uint32_t color1, uint32_t color2, uint32_t color3, uint32_t color4, float alpha) {
    M0B_ALPHA(alpha); // (one alpha for the four corners' colours: the largest of the four is it)
    m0bSpr.tpag = tpagIndex;
    m0bGradient = 1;
    float routeBox[4];
    bsBox(routeBox, x, y, x + srcW * xscale, y + srcH * yscale);
    M0B_DRAW_ROUTE((void) 0, 0.0f, 0.0f, COMPOSE_CALL_SPRITE, m0bBoxKind,
                uint32_t m0bBoxKind = m0bBoxUsed(renderer, m0bPartBox(r_, renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, alpha), tpagIndex), x, y,
                M0B_T.drawSpritePartColor(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY,
                                          color1, color2, color3, color4, alpha),
                BS_IN->drawSpritePartColor(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY,
                                           color1, color2, color3, color4, alpha),
                BS_IN->drawSpritePartColor(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY,
                                           color1, color2, color3, color4, alpha),
                alpha, routeBox, M0B_TURNED(angleDeg));
    m0bGradient = 0;
}
static M0B_CODE void m0bDrawSpritePos(Renderer* renderer, int32_t tpagIndex, float x1, float y1, float x2, float y2, float x3, float y3,
                                      float x4, float y4, float alpha) {
    M0B_ALPHA(alpha);
    m0bSpr.tpag = tpagIndex;
    M0B_DRAW(COMPOSE_CALL_SPRITE, M0B_ACTUAL, bsQuadPlace(r_, x1, y1, x2, y2, x3, y3, x4, y4), x1, y1,
             M0B_T.drawSpritePos(renderer, tpagIndex, x1, y1, x2, y2, x3, y3, x4, y4, alpha),
             BS_IN->drawSpritePos(renderer, tpagIndex, x1, y1, x2, y2, x3, y3, x4, y4, alpha));
}
// A rectangle to the composer (m0bRuleRect): filled, a RECT whose ink reaches the row and the column past its far
// corner; an outline, four lines: a primitive, a pixel wider each way.
static M0B_CODE void m0bDrawRectangle(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    M0B_ALPHA(alpha);
    if (!outline) m0bSpr = (M0bSprite) { -1, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, color, alpha, 2 }; // a filled rectangle's colour, for its fill
    float near, far;
    uint32_t kind = m0bRuleRect(outline, &near, &far);
    M0B_DRAW_ROUTE_H(__builtin_expect(m0bRetainOn != 0, 0) ? m0bRetainReplay(renderer, &d_, how_, alpha) : (void) 0,
                     (void) 0, near, far, kind, M0B_ACTUAL, BS_BOX(x1, y1, x2, y2), x1, y1,
                     M0B_T.drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline),
                     BS_IN->drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline),
                     BS_IN->drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline), alpha, r_, M0B_ACTUAL);
}
static M0B_CODE void m0bDrawRectangleColor(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color1, uint32_t color2,
                                           uint32_t color3, uint32_t color4, float alpha, bool outline) {
    M0B_ALPHA(alpha);
    float near, far;
    uint32_t kind = m0bRuleRect(outline, &near, &far);
    M0B_DRAW_X((void) 0, near, far, kind, M0B_ACTUAL,
               BS_BOX(x1, y1, x2, y2), x1, y1, M0B_T.drawRectangleColor(renderer, x1, y1, x2, y2, color1, color2, color3, color4, alpha, outline),
               BS_IN->drawRectangleColor(renderer, x1, y1, x2, y2, color1, color2, color3, color4, alpha, outline));
}
// Check the endpoints against the same lengthdir values and native cast/offset order as the game's draw_line.
// This only attests geometry. The motion operand still comes from the generation's Step sample.
static M0B_CODE __attribute__((optimize("no-fast-math", "fp-contract=off"))) bool m0bSpearLineMatches(
    const M0bExc* e, float offset, float x1, float y1, float x2, float y2) {
    GMLReal x = e->spearX, y = e->spearY;
    GMLReal dx = aotMathLengthdirX(25, e->spearDirection), dy = aotMathLengthdirY(25, e->spearDirection);
    return x1 == (float) (x - dx / 2) + offset && y1 == (float) (y - dy / 2) + offset &&
           x2 == (float) ((GMLReal) x + dx) + offset && y2 == (float) ((GMLReal) y + dy) + offset;
}

// A line's box is its ends', as the existing wrapper's; for the composer it is grown by the line's width each way.
static M0B_CODE void m0bDrawLine(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    m0bLine = (M0bLineEnds) { y1, y2, M0B_LINE_PRESENT };
    M0b* m = m0bState;
    if (m != nullptr && m->excOn && width == 1.0f) {
        const Runner* runner = renderer->runner;
        const Instance* inst = runner->vmContext->currentInstance;
        uint32_t object = inst != nullptr ? (uint32_t) inst->objectIndex : COMPOSE_MAX_OBJECTS;
        if (object < COMPOSE_MAX_OBJECTS && (m->excTracked[object / 32u] >> (object % 32u) & 1u) != 0) {
            const M0bExc* e = m0bExcFind(m, inst, COMPOSE_MOTION_INSTANCE, false);
            if (e != nullptr && e->self == M0B_SELF_SPEAR &&
                m0bSpearLineMatches(e, runner->applyOffsetForPrimitives ? 1.0f : 0.0f, x1, y1, x2, y2))
                m0bLine.set = M0B_LINE_SPEAR;
        }
    }
    M0B_DRAW_X((void) 0, M0B_LINE(width), M0B_LINE(width), COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, BS_BOX(x1, y1, x2, y2), x1, y1,
               M0B_T.drawLine(renderer, x1, y1, x2, y2, width, color, alpha), BS_IN->drawLine(renderer, x1, y1, x2, y2, width, color, alpha));
}
static M0B_CODE void m0bDrawTriangle(Renderer* renderer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t color1,
                                     uint32_t color2, uint32_t color3, float alpha, bool outline) {
    M0B_ALPHA(alpha);
    M0B_DRAW_XP((void) 0, outline ? 1.0f : 0.0f, outline ? 2.0f : 1.0f, COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL,
                bsQuadPlace(r_, x1, y1, x2, y2, x3, y3, x3, y3), x1, y1,
                M0B_T.drawTriangle(renderer, x1, y1, x2, y2, x3, y3, color1, color2, color3, alpha, outline),
                BS_IN->drawTriangle(renderer, x1, y1, x2, y2, x3, y3, color1, color2, color3, alpha, outline),
                (d_.extend != COMPOSE_EXTEND_NONE
                     ? m0bTriangleMoved(renderer, &d_, x1, y1, x2, y2, x3, y3, color1, color2, color3, alpha, outline)
                     : BS_IN->drawTriangle(renderer, x1, y1, x2, y2, x3, y3, color1, color2, color3, alpha, outline)));
}
static M0B_CODE void m0bDrawTriangleFan(Renderer* renderer, float cx, float cy, const float* xs, const float* ys, int32_t pointCount,
                                        uint32_t centerColor, uint32_t edgeColor, float alpha) {
    M0B_ALPHA(alpha);
    M0B_DRAW_X((void) 0, 0.0f, 1.0f, COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, (bsPointsPlace(r_, xs, ys, pointCount, 1), bsGrow(r_, cx, cy)), cx, cy,
               M0B_T.drawTriangleFan(renderer, cx, cy, xs, ys, pointCount, centerColor, edgeColor, alpha),
               BS_IN->drawTriangleFan(renderer, cx, cy, xs, ys, pointCount, centerColor, edgeColor, alpha));
}
static M0B_CODE void m0bDrawLines(Renderer* renderer, const float* xy, int32_t count, float width, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    M0B_DRAW_X((void) 0, M0B_LINE(width), M0B_LINE(width), COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, bsPointsPlace(r_, xy, xy + 1, count, 2), r_[0],
               r_[1], M0B_T.drawLines(renderer, xy, count, width, color, alpha), BS_IN->drawLines(renderer, xy, count, width, color, alpha));
}
static M0B_CODE void m0bDrawLineColor(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1, uint32_t color2,
                                      float alpha) {
    M0B_ALPHA(alpha);
    m0bLine = (M0bLineEnds) { y1, y2, M0B_LINE_PRESENT };
    M0B_DRAW_X((void) 0, M0B_LINE(width), M0B_LINE(width), COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, BS_BOX(x1, y1, x2, y2), x1, y1,
               M0B_T.drawLineColor(renderer, x1, y1, x2, y2, width, color1, color2, alpha),
               BS_IN->drawLineColor(renderer, x1, y1, x2, y2, width, color1, color2, alpha));
}
// A text call: its corner only. The existing route's entry counts the box's lines after its draw (bsPickText).
static M0B_CODE void m0bDrawText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                 float lineSeparation) {
    if (bsTapBoxText(renderer, text, y)) return;
    M0B_ALPHA(renderer->drawAlpha); // the renderer's text entry draws at the draw alpha
    m0bTxt = (M0bText) { text, yscale, angleDeg, lineSeparation };
    M0B_DRAW_X(bsPickText(y), 0.0f, 0.0f, COMPOSE_CALL_TEXT, COMPOSE_BOUNDS_FIRST_CORNER, BS_BOX(x, y, x, y), x, y,
               M0B_T.drawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation),
               BS_IN->drawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation));
}
static M0B_CODE void m0bDrawTextColor(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                      int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float lineSeparation) {
    M0B_ALPHA(alpha);
    m0bTxt = (M0bText) { text, yscale, angleDeg, lineSeparation };
    M0B_DRAW_X(bsPickText(y), 0.0f, 0.0f, COMPOSE_CALL_TEXT, COMPOSE_BOUNDS_FIRST_CORNER, BS_BOX(x, y, x, y), x, y,
               M0B_T.drawTextColor(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation),
               BS_IN->drawTextColor(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation));
}
static M0B_CODE void m0bDrawTextUI(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                   int32_t c1, int32_t c2, int32_t c3, int32_t c4, float alpha, float lineSeparation) {
    M0B_ALPHA(alpha);
    M0B_DRAW_X(bsPickText(y), 0.0f, 0.0f, COMPOSE_CALL_TEXT, COMPOSE_BOUNDS_FIRST_CORNER, BS_BOX(x, y, x, y), x, y,
               M0B_T.drawTextUI(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation),
               BS_IN->drawTextUI(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation));
}
// A primitive's vertices reach the GPU once, at its end: the existing route draws it on one layer (the top one of
// two) and passes its vertices' box only to the guard (m0bBefore's `primitive`).
static M0B_CODE void m0bPrimitiveEnd(Renderer* renderer) {
    m0bAlphaNow = 0; // not known: each vertex has its own alpha (drawVertex), and this file sees none of them
    Bs* bs = bsState.bs;
    float r_[4] = { bs->prim[0], bs->prim[1], bs->prim[2], bs->prim[3] };
    M0bDraw d_;
    uint32_t how_ = m0bGoBefore(renderer, COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, r_, r_[0], r_[1], 1.0f, 1.0f, true, &d_, r_, M0B_ACTUAL);
    if (how_ == M0B_TODAY) {
        M0B_T.primitiveEnd(renderer);
    } else if (how_ == M0B_PIECES) { // its vertices reach the GPU once: a second piece is refused before the first
        m0bPlaceBegin(renderer);
        for (uint32_t k_ = 0; d_.res.count > k_ && COMPOSE_MAX_PIECES > k_ && d_.refuse == 0; k_++) {
            if (m0bPlacePiece(renderer, &d_, k_, 0)) BS_IN->primitiveEnd(renderer); // a primitive repeats nothing (m0bRepeatRefusal)
        }
        m0bPlaceEnd(renderer);
    } else {
        m0bLayer(renderer, how_ == M0B_L_TOP ? BS_TOP : BS_BOTTOM, d_.moved != 0);
        BS_IN->primitiveEnd(renderer);
    }
    m0bGoAfter(renderer, &d_, how_);
}
static M0B_CODE void m0bDrawVertexBuffer(Renderer* renderer, VertexBuffer* buffer, int32_t primitive, int32_t texture, int32_t offset,
                                         int32_t count) {
    m0bAlphaNow = 0; // not known: the buffer's vertices carry their own colours
    M0B_DRAW_X((void) 0, 1.0f, 1.0f, COMPOSE_CALL_PRIMITIVE, M0B_ACTUAL, bsBufferPlace(r_, buffer, offset, count), r_[0], r_[1],
               M0B_T.drawVertexBuffer(renderer, buffer, primitive, texture, offset, count),
               BS_IN->drawVertexBuffer(renderer, buffer, primitive, texture, offset, count));
}
#if defined(ENABLE_WAD16) && defined(__3DS__)
static void m0bOmegaClear(Renderer*, M0bDraw*, uint32_t);
#endif
// The ordinary clear writes the application image; Omega additionally colours the Bottom continuation.
static inline __attribute__((always_inline)) void m0bClear(Renderer* renderer, uint32_t color, float alpha, bool omega) {
    m0bAlphaNow = 0; // a clear writes its colour and alpha over the target, whatever the alpha: 255
    const float none[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    M0bDraw d_;
    uint32_t how_ = m0bGoBefore(renderer, COMPOSE_CALL_CLEAR, COMPOSE_BOUNDS_UNKNOWN, none, 0.0f, 0.0f, 0.0f, 0.0f, false, &d_, none, COMPOSE_BOUNDS_UNKNOWN);
    M0B_T.clearScreen(renderer, color, alpha);
#if defined(ENABLE_WAD16) && defined(__3DS__)
    if (omega && d_.res.clears && (color & 0xFFFFFFu) != 0 && alpha == 1.0f)
        m0bOmegaClear(renderer, &d_, color);
#else
    (void) omega;
#endif
    m0bGoAfter(renderer, &d_, how_);
    if (d_.res.clears && d_.res.status != COMPOSE_RESOLVED_PASS && m0bState->cls.clearPanels == 3) {
        m0bState->readClear = true;
        if (m0bState->readCoverLive) m0bResetReadCover(&m0bState->readCover);
    }
}

static M0B_CODE void m0bClearScreen(Renderer* renderer, uint32_t color, float alpha) {
    m0bClear(renderer, color, alpha, false);
}

__attribute__((optimize("Os")))
static M0B_CODE bool m0bCoverRead(const M0b* m, ComposeCoverPixels pc, const ComposeRect* sample) {
    return Compose_coverBoth(&m->readCover, pc, (ComposeCoverPixels) {sample->x0, sample->y0, sample->x1, sample->y1});
}

// The old envelope is the first proof. Only a complete history for the current all-panel clear can refine it.
static __attribute__((noinline)) bool m0bCoverInk(const M0b* m, const ComposeClassState* history,
                                                 ComposeCoverPixels missing) {
    const ComposeReadCover* cover = &m->readCover;
    if (Compose_coverMissing(cover, missing)) return true;
    const ComposeReadInk* ink = m->frame.readInk;
    if (!ink || ink->owner != history || !ink->count || ink->count > COMPOSE_READ_INK_MAX ||
        !m->readClear || history->clearPanels != 3 || history->stale || history->mapKey != m->frame.mapKey ||
        m->frame.observerMap[0] != (1u << m->readCoverMap)) return false;
    if (m->readCoverInkCount != ink->count) return false;
    for (uint32_t i = 0; i < ink->count; i++) {
        const ComposeRect* r = &ink->rect[i];
        ComposeCoverPixels clipped = {r->x0 > missing.x0 ? r->x0 : missing.x0,
                                      r->y0 > missing.y0 ? r->y0 : missing.y0,
                                      r->x1 < missing.x1 ? r->x1 : missing.x1,
                                      r->y1 < missing.y1 ? r->y1 : missing.y1};
        if (clipped.x0 < clipped.x1 && clipped.y0 < clipped.y1 && !Compose_coverMissing(cover, clipped))
            return false;
    }
    return true;
}
// The missing-ink check: a read whose own pixels meet missing contributor ink is still
// answered when the opaque covers drawn after the last missing draw hold every pixel that ink can have on the read
// (Compose_missingRect), on the read's own map and native grid (Compose_coverMissing). The covers are m0bCoverNote's:
// ACTUAL bounds, alpha 1, normal blend, a solid rectangle or a sprite item the pack proved opaque, placed whole on that
// map (CtrDrawpath_coverRect). nullptr: held, the read is answered. Otherwise the reason it is refused, by name.
__attribute__((optimize("Os")))
static M0B_CODE const char* m0bCoverMissing(const M0b* m, const ComposeClassState* history, const ComposeRect* pc, ComposeRect* ink) {
    const ComposeReadCover* cover = &m->readCover;
    bool known = Compose_missingRect(history, 0, pc, ink);
    if (!m->readCoverLive) return "no cover rule (no opaque sprites declared, or not the emitter)";
    if (!known || cover->unknown) return "ink of unknown rows";
    if (!cover->mismatch) return "no missing draw seen";
    if (cover->overflow) return "more covers than kept";
    if (cover->count == 0) return "no opaque cover on the read's map since the last missing draw";
    float dy = m->frame.mapDy[m->readCoverMap]; // (the sample grid is the map's own only under a whole offset)
    if (dy != (float) (int32_t) dy) return "the map's offset is not whole";
    if (ink->x0 >= ink->x1 || ink->y0 >= ink->y1) return "the ink's columns are off the read";
    ComposeCoverPixels px = {(uint16_t) ink->x0, (uint16_t) ink->y0, (uint16_t) ink->x1, (uint16_t) ink->y1};
    return m0bCoverInk(m, history, px) ? nullptr : "a missing pixel no later cover holds";
}

__attribute__((optimize("Os")))
static M0B_CODE int32_t m0bCapture(Renderer* renderer, int32_t surface, int32_t x, int32_t y, int32_t w, int32_t h,
                                   bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    M0b* m = m0bState;
    const Runner* runner = renderer->runner;
    if (!m->live || !m->composed || surface != runner->applicationSurfaceId)
        return M0B_T.createSpriteFromSurface(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);

    bool prove = m->refused == 0;
    ComposeRect pc = { 0 }, ink = { 0 };
    const char* uncovered = "not the read cover's observer"; // (a CONTRIBUTOR refusal the covers were not asked about)
    uint32_t observer = COMPOSE_OBSERVER_UNDECLARED;
    ComposeReadPlan plan = { .status = COMPOSE_READ_MIXED, .why = COMPOSE_WHY_RECT };
    int32_t sprite = -1;
    bool attempted = false;
    if (m0bRuleCaptureBox(x, y, w, h, &pc)) {
        const Instance* inst = runner->vmContext->currentInstance;
        uint32_t reader = inst != nullptr ? (uint32_t) inst->objectIndex : COMPOSE_NO_OBJECT;
        observer = Compose_findObserver(&m->frame, reader, &pc);
        if (prove) {
            const ComposeClassState* history = &m->cls;
            ComposeClassState covered;
            // A cover drawn after the last missing draw holds the whole read: no missing ink is under it, whatever its
            // rows (the composer's own judgement first: rows the read does not meet need no cover). Else the covers
            // must hold the pixels the missing ink can have on the read (unit 3).
            if (observer == 0 && Compose_contributorMissing(history, 0, &pc)) {
                uncovered = m->readCoverLive && m0bCoverRead(m, (ComposeCoverPixels) {x, y, x + w, y + h}, &pc)
                                ? nullptr : m0bCoverMissing(m, history, &pc, &ink);
                if (uncovered == nullptr) {
                    covered = *history;
                    covered.contributorMissing &= (uint8_t) ~1u;
                    covered.missingLive &= (uint8_t) ~1u;
                    history = &covered;
                    // (lab: every read a cover admits, with the pixels it held, so an answer is never silent)
                    logInfo("m0bq: capture covered: %s at PC %d,%d-%d,%d held by %u covers on map %u (game frame %d)\n",
                            ink.x1 > ink.x0 ? "missing ink" : "the whole read", (int) (ink.x1 > ink.x0 ? ink.x0 : pc.x0),
                            (int) (ink.x1 > ink.x0 ? ink.y0 : pc.y0), (int) (ink.x1 > ink.x0 ? ink.x1 : pc.x1),
                            (int) (ink.x1 > ink.x0 ? ink.y1 : pc.y1), (unsigned) m->readCover.count,
                            (unsigned) m->readCoverMap, (int) m0bGameFrame());
                }
            }
            Compose_readPlan(&m->frame, history, observer, &pc, &plan);
            if (plan.status != COMPOSE_READ_MIXED && !m->readClear) {
                plan.status = COMPOSE_READ_MIXED;
                plan.why = COMPOSE_WHY_BASELINE;
            }
        }
        // The current target is already drawn in composed coordinates, including after a proof refusal.
        // Even then the observer's maps describe where to copy, without attesting the sampled pixels.
        ComposeReadPlan mapped;
        const ComposeReadPlan* copy = &plan;
        if (plan.status != COMPOSE_READ_SINGLE && plan.status != COMPOSE_READ_STITCHED)
            copy = Compose_readMapped(&m->frame, observer, &pc, &mapped) ? &mapped : nullptr;
        if (&CtrDrawpath_capture != nullptr && m->backend == &CtrPlace_emitter && copy != nullptr) {
            attempted = true;
            sprite = CtrDrawpath_capture(renderer, copy, x, y, w, h, removeback, smooth, xorig, yorig);
        }
    }
    bool refusedPlan = plan.status != COMPOSE_READ_SINGLE && plan.status != COMPOSE_READ_STITCHED;
    if (prove && refusedPlan) logInfo("m0bq: capture plan %u reason %u\n", (unsigned) plan.status, (unsigned) plan.why);
    // (the why of this refusal; its count, graded UNEXPECTED outside the pyrope heat edge, is M0B_CAPTURE_REFUSED's)
    if (prove && refusedPlan && plan.why == COMPOSE_WHY_CONTRIBUTOR)
        logInfo("m0bq: capture refusal: missing ink at PC %d,%d-%d,%d is not covered: %s (game frame %d)\n",
                (int) ink.x0, (int) ink.y0, (int) ink.x1, (int) ink.y1, uncovered, (int) m0bGameFrame());
    if (!prove) logInfo("m0bq: capture proof skipped after refusal (game frame %d)\n", (int) m0bGameFrame());
    if ((prove && refusedPlan) || !attempted) m0bRefuse(m, renderer, nullptr, M0B_CAPTURE_REFUSED, 0);
    if (sprite < 0) {
        if (attempted) m0bRefuse(m, renderer, nullptr, M0B_CAPTURE_COPY_FAILED, 0);
        if (plan.status != COMPOSE_READ_MIXED) plan.why = COMPOSE_WHY_MAP;
        plan.status = COMPOSE_READ_MIXED;
    }
    if (prove && &CtrM0b_capturePlanNote != nullptr) CtrM0b_capturePlanNote(observer, &pc, &plan);
    return sprite;
}

// Install Heat over this frame's existing capture entry. The unmodified entry
// still owns unrelated reads and the mapped answer after a refusal.
void CtrDrawpath_heatFrame(Renderer* renderer, RendererVtable* outer, const RendererVtable* original) __attribute__((weak));
int32_t CtrDrawpath_heatCapture(Renderer* renderer, int32_t x, int32_t y, int32_t w, int32_t h,
                               bool removeback, bool smooth, int32_t xorig, int32_t yorig, const char** reason) __attribute__((weak));

#define M0B_HEAT_CODE __attribute__((noinline, noipa, section(".text_heat")))
static uint32_t m0bHeatBattle __attribute__((section(".bss_heat,\"aw\",%nobits @")));
static uint32_t m0bHeatReasons __attribute__((section(".bss_heat,\"aw\",%nobits @")));
static const char m0bHeatNoClear[] __attribute__((section(".rodata_heat"))) = "application clear not attested";

// Keep this deduplicated refusal visible during quiet retries. The release
// kinds have a file-scope name to preserve the frozen local constant numbering.
#pragma push_macro("logInfo")
#undef logInfo
#ifdef CTRPORT_M0B_T1
static const char m0bHeatKinds[] __attribute__((section(".rodata_heat"))) = "si";
#define logInfo(format, reason, frame) \
    ctrT1Say(CTR_T1_INFO, "T1 " __FILE_NAME__, __LINE__, m0bHeatKinds, ctrT1S(reason), ctrT1I(frame))
#else
#define logInfo(format, reason, frame) do { \
    static const char message[] __attribute__((section(".rodata_heat"))) = format; \
    (logInfo)(message, reason, frame); \
} while (0)
#endif
static M0B_HEAT_CODE void m0bHeatRefuse(uint32_t battle, uint32_t reasonBit, const char* reason) {
    if (m0bHeatBattle != battle) {
        m0bHeatBattle = battle;
        m0bHeatReasons = 0;
    }
    if ((m0bHeatReasons & reasonBit) != 0) return;
    m0bHeatReasons |= reasonBit;
    logInfo("m0bq: UNEXPECTED Heat source unavailable: %s (game frame %d; M0B_HEAT_SOURCE_REFUSED)\n", reason, (int) m0bGameFrame());
}
#pragma pop_macro("logInfo")

static M0B_HEAT_CODE int32_t m0bHeatRead(Renderer* renderer, int32_t surface, int32_t x, int32_t y, int32_t w, int32_t h,
                                        bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    M0b* m = m0bState;
    const Runner* runner = renderer->runner;
    ComposeRect pc;
    if (m->live && m->composed && m->refused == 0 && surface == runner->applicationSurfaceId &&
        m0bRuleCaptureBox(x, y, w, h, &pc)) {
        const Instance* inst = runner->vmContext->currentInstance;
        uint32_t reader = inst != nullptr ? (uint32_t) inst->objectIndex : COMPOSE_NO_OBJECT;
        if (Compose_findObserver(&m->frame, reader, &pc) == 0) {
            if (!m->readClear) {
                m0bHeatRefuse(m->battle.gen, 1u << 31, m0bHeatNoClear);
            } else {
                const char* reason;
                int32_t sprite = CtrDrawpath_heatCapture(renderer, x, y, w, h, removeback, smooth, xorig, yorig, &reason);
                if (sprite >= 0) {
                    if (&CtrM0b_capturePlanNote != nullptr) {
                        ComposeReadPlan plan = {.status = COMPOSE_READ_SINGLE, .declared = 1, .pcRect = pc, .panelRect = pc};
                        CtrM0b_capturePlanNote(0, &pc, &plan);
                    }
                    return sprite;
                }
                // Negative return values identify one refusal each. Bit 31 is reserved for the adapter's clear gate.
                m0bHeatRefuse(m->battle.gen, 1u << (-sprite - 1), reason);
            }
        }
    }
    return m0bCapture(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
}

static void m0bHeatFrame(M0b* m, RendererVtable* o, const Runner* runner);
#undef M0B_HEAT_CODE

#if defined(ENABLE_WAD16) && defined(__3DS__)
static void m0bOmegaFrame(M0b*, RendererVtable*, const Runner*); static void m0bOmegaFxFrame(M0b*, RendererVtable*, const Runner*);
static void m0bOmegaFxWrap(M0b*, RendererVtable*, const Runner*); static void m0bOmegaFxAt(M0b*, Runner*, int32_t);
static void m0bWordsFrame(M0b*, const Runner*); static void m0bWordsAt(M0b*, Runner*, int32_t);
#define M0B_HEAT_FRAME m0bOmegaFxFrame
#define M0B_CAM_FRAME(m, o, runner) do { m0bOmegaFxWrap(m, o, runner); m0bWordsFrame(m, runner); } while (0)
#else
#define M0B_HEAT_FRAME m0bHeatFrame
#define M0B_CAM_FRAME(m, o, runner) ((void) 0)
#endif

// The Step's createSpriteFromSurface on a frame of the draw path's (m0bStep), begun or not. On PC a read of
// application_surface at Step time finds the image the last Draw left. Here the frame's begin has cleared the Bottom layer
// already, so a read the scene declares at Step time (COMPOSE_OBSERVER_STEP) is answered from the Bottom panel the last
// present kept (m0bStepKeep): a frame the draw path began, the interval admitted and composed, a panel kept at the
// present of the frame just before this one (age 1) in this battle state (gen), that frame not refused and its clear
// seen (m0bViews resets those at the next room draw), the reader and rectangle that declared observer's, and its plan
// one panel's (SINGLE) on the Bottom panel. Any other read of the image is the plain copy as before; with the stylus on
// that copy misses the bottom layer, so every such read, whatever gate it failed, says M0B_STEP_CAPTURE_REFUSED (on a
// frame whose half view changed in beginFrame too, M0B_UNSPLIT_HALF_VIEW).
__attribute__((optimize("Os")))
static M0B_CODE int32_t m0bStepCapture(Renderer* renderer, int32_t surface, int32_t x, int32_t y, int32_t w, int32_t h,
                                       bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    M0b* m = m0bState;
    const Runner* runner = renderer->runner;
    RendererVtable* below = m0bStep.below;
    if (!m0bStep.on || surface != runner->applicationSurfaceId)
        return below->createSpriteFromSurface(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
    ComposeRect pc = { 0 };
    uint32_t observer = COMPOSE_OBSERVER_UNDECLARED;
    ComposeReadPlan plan = { .status = COMPOSE_READ_MIXED, .why = COMPOSE_WHY_RECT };
    int32_t sprite = -1;
    bool kept = m != nullptr && m0bStep.begun && m->admitted && m->composed && m0bStepKeep.age == 1 && m0bStepKeep.gen == m->battle.gen;
    if (kept && m->refused == 0 && m->readClear && m0bRuleCaptureBox(x, y, w, h, &pc)) {
        const Instance* inst = runner->vmContext->currentInstance;
        uint32_t reader = inst != nullptr ? (uint32_t) inst->objectIndex : COMPOSE_NO_OBJECT;
        observer = Compose_findObserver(&m->frame, reader, &pc);
        if (observer != COMPOSE_OBSERVER_UNDECLARED && Compose_observerAtStep(&m->frame, observer)) {
            Compose_readPlan(&m->frame, &m->cls, observer, &pc, &plan);
            if (plan.status == COMPOSE_READ_SINGLE)
                sprite = CtrDrawpath_captureKept(renderer, &plan, x, y, w, h, removeback, smooth, xorig, yorig);
        }
    }
    if (sprite >= 0) {
        m0bStep.answered++;
        logInfo("m0b: room %d group %d: Step-time read %u of the application image answered from the kept Bottom panel (observer %u, panel %u, game frame %d)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m0bStep.answered, (unsigned) observer, (unsigned) plan.panel,
                (int) m0bGameFrame());
        return sprite;
    }
    if (m0bTouch() != 0) {
        uint32_t n = ++m0bStep.refused;
        if (__builtin_popcount(n) == 1)
            logInfo("m0b: room %d group %d: UNEXPECTED Step-time read of the application image refused (observer %u, plan %u why %u; %u in the run): "
                    "the plain copy, which does not hold the bottom layer (game frame %d; M0B_STEP_CAPTURE_REFUSED)\n",
                    m != nullptr ? (int) m->battle.room : -1, m != nullptr ? (int) m->battle.group : -1, (unsigned) observer,
                    (unsigned) plan.status, (unsigned) plan.why, (unsigned) n,
                    (int) m0bGameFrame());
    }
    return below->createSpriteFromSurface(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
}
#if defined(ENABLE_WAD16) && defined(__3DS__)
static int32_t m0bOmegaStepCapture(Renderer*, int32_t, int32_t, int32_t, int32_t, int32_t, bool, bool, int32_t, int32_t);
#define M0B_STEP_CAPTURE m0bOmegaStepCapture
#else
#define M0B_STEP_CAPTURE m0bStepCapture
#endif
// After the real beginFrame of a frame of the draw path's (CtrM0b_frameBegun; begun: the draw path began it), placed
// builds only.
static M0B_CODE void m0bStepOn(Renderer* renderer, bool begun) {
    m0bStepOff();
    m0bStep.begun = begun;
    if (m0bMode != M0B_PLACED || &CtrDrawpath_captureKept == nullptr || renderer->vtable == nullptr ||
        renderer->vtable->createSpriteFromSurface == nullptr)
        return;
    m0bStep.renderer = renderer;
    m0bStep.below = renderer->vtable;
    m0bStep.table = *renderer->vtable;
    m0bStep.table.createSpriteFromSurface = M0B_STEP_CAPTURE;
    m0bStep.on = true;
    renderer->vtable = &m0bStep.table;
}
static M0B_CODE void m0bDrawTile(Renderer* renderer, RoomTile* tile, float offsetX, float offsetY) {
    m0bAlphaNow = 0; // not known: the 3DS renderer has no tile entry (this one is installed only over one that does), and
                     // how such an entry draws the tile's alpha is not this file's to say
    M0B_DRAW(COMPOSE_CALL_SPRITE, M0B_ACTUAL,
             BS_BOX((float) tile->x + offsetX, (float) tile->y + offsetY, (float) tile->x + offsetX + (float) tile->width * tile->scaleX,
                    (float) tile->y + offsetY + (float) tile->height * tile->scaleY),
             (float) tile->x + offsetX, (float) tile->y + offsetY, M0B_T.drawTile(renderer, tile, offsetX, offsetY),
             BS_IN->drawTile(renderer, tile, offsetX, offsetY));
}
static M0B_CODE void m0bDrawSpriteTiled(Renderer* renderer, int32_t tpagIndex, float originX, float originY, float x, float y, float xscale,
                                        float yscale, bool tileX, bool tileY, float roomW, float roomH, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    m0bSpr.tpag = tpagIndex;
    M0B_DRAW(COMPOSE_CALL_TILED, COMPOSE_BOUNDS_TILED_PROXY, BS_BOX(0.0f, 0.0f, roomW, roomH), x, y,
             M0B_T.drawSpriteTiled(renderer, tpagIndex, originX, originY, x, y, xscale, yscale, tileX, tileY, roomW, roomH, color, alpha),
             BS_IN->drawSpriteTiled(renderer, tpagIndex, originX, originY, x, y, xscale, yscale, tileX, tileY, roomW, roomH, color, alpha));
}
// A surface draw's box is the existing wrapper's, from the width and height as passed; -1 (the whole surface) makes
// it no bound of the ink, and the composer is told so (M0B_SURFACE).
static M0B_CODE void m0bDrawSurface(Renderer* renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth, int32_t srcHeight,
                                    float x, float y, float xscale, float yscale, float angleDeg, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    M0B_DRAW(COMPOSE_CALL_SURFACE, M0B_SURFACE(angleDeg, srcWidth, srcHeight),
             BS_BOX(x, y, x + (float) srcWidth * xscale, y + (float) srcHeight * yscale), x, y,
             M0B_T.drawSurface(renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color, alpha),
             BS_IN->drawSurface(renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color, alpha));
}
static M0B_CODE void m0bDrawSurfaceColor(Renderer* renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth,
                                         int32_t srcHeight, float x, float y, float xscale, float yscale, float angleDeg, uint32_t color1,
                                         uint32_t color2, uint32_t color3, uint32_t color4, float alpha) {
    M0B_ALPHA(alpha);
    M0B_DRAW(COMPOSE_CALL_SURFACE, M0B_SURFACE(angleDeg, srcWidth, srcHeight),
             BS_BOX(x, y, x + (float) srcWidth * xscale, y + (float) srcHeight * yscale), x, y,
             M0B_T.drawSurfaceColor(renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color1, color2,
                                    color3, color4, alpha),
             BS_IN->drawSurfaceColor(renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color1, color2,
                                     color3, color4, alpha));
}
static M0B_CODE void m0bDrawSurfaceTiled(Renderer* renderer, int32_t surfaceID, float x, float y, float xscale, float yscale, float roomW,
                                         float roomH, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    M0B_DRAW(COMPOSE_CALL_TILED, COMPOSE_BOUNDS_TILED_PROXY, BS_BOX(0.0f, 0.0f, roomW, roomH), x, y,
             M0B_T.drawSurfaceTiled(renderer, surfaceID, x, y, xscale, yscale, roomW, roomH, color, alpha),
             BS_IN->drawSurfaceTiled(renderer, surfaceID, x, y, xscale, yscale, roomW, roomH, color, alpha));
}
static M0B_CODE void m0bDrawTiledPart(Renderer* renderer, int32_t tpagIndex, int32_t srcX, int32_t srcY, int32_t srcW, int32_t srcH, float dstX,
                                      float dstY, float dstW, float dstH, uint32_t color, float alpha) {
    M0B_ALPHA(alpha);
    m0bSpr.tpag = tpagIndex;
    M0B_DRAW(COMPOSE_CALL_TILED, M0B_ACTUAL, BS_BOX(dstX, dstY, dstX + dstW, dstY + dstH), dstX, dstY,
             M0B_T.drawTiledPart(renderer, tpagIndex, srcX, srcY, srcW, srcH, dstX, dstY, dstW, dstH, color, alpha),
             BS_IN->drawTiledPart(renderer, tpagIndex, srcX, srcY, srcW, srcH, dstX, dstY, dstW, dstH, color, alpha));
}

// ===[ A destroyed hazard's lingering copy, drawn (compose.h, "The caller's part") ]===
// The copy's default draw: its sprite's frame at its place, with its scale, angle, colour and alpha, as
// Renderer_drawSelf makes an instance's (the frame by image_index, its fraction dropped toward zero, wrapped; the
// sprite's origin), through the
// sprite entry's own bounds (m0bSpriteBox) and m0bBefore, which asks Compose_lingerDraw for it. Drawn only through the
// pieces (compose_m0b = 9): an answer the existing way would draw is not drawn, and is counted (M0B_LR_ROUTE). No
// instance is the running code's for it (the route's class word and the renderer's per-object looks are an
// instance's), and the runner's depth is the copy's while it draws. A frame that draws a copy is not kept for a hold
// (M0BH_NO_LINGER: the kept calls are the game's, and a copy is none).
static M0B_CODE int32_t m0bLingerItem(const DataWin* dw, const ComposeLingerCopy* c, uint32_t* why) {
    *why = M0B_LR_FRAME;
    if (dw == nullptr) return -1;
    // The copy's steps add to its image without a bound, and a float an int32_t cannot hold has no frame: M0B_LR_FRAME.
    // (By the bits, not a number included: this file is built with finite math.)
    uint32_t bits = m0bBits(c->image);
    if ((bits & 0x7FFFFFFFu) >= 0x4F000000u && bits != 0xCF000000u) return -1;
    int32_t tpag = Renderer_resolveTPAGIndex((DataWin*) dw, c->sprite, (int32_t) m0bRuleCopyImage(c->image, m0bRetireDrawn(c), c->age, (c->state & COMPOSE_LINGER_RETIRED) != 0));
    if (0 > tpag || dw->tpag.count <= (uint32_t) tpag) return -1;
    const Sprite* s = &dw->sprt.sprites[c->sprite];
    *why = s->nineSliceEnabled && (c->xscale != 1.0f || c->yscale != 1.0f) ? M0B_LR_NINE : 0u;
    return tpag;
}
// A copy not drawn (M0B_LR_*): counted by its reason, and the first 8 of each reason a report said on their frame.
static M0B_CODE void m0bLingerRefuse(M0b* m, const Runner* runner, uint32_t slot, uint32_t why, const char* what) {
    if (m->lingerRefused[why]++ >= 8u) return;
    logInfo("m0bl: room %d group %d: slot %u instance %u not drawn: %s (game frame %d; M0B_LINGER_REFUSED)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) slot, (unsigned) m->pool.copy[slot].instance, what,
            (int) runner->frameCount);
}
static M0B_CODE void m0bLingerSprite(M0b* m, Runner* runner, uint32_t slot) {
    Renderer* renderer = runner->renderer;
#ifdef COMPOSE_ASR_STAR
    bool star = slot >= ASR_FIRST_SLOT;
    const ComposeLingerCopy* c = star ? m0bAsrCopy() : &m->pool.copy[slot];
    if (!star)
#else
    const ComposeLingerCopy* c = &m->pool.copy[slot];
#endif
    {
        m->lingerSeen[slot / 32u] |= 1u << (slot % 32u);
        m->lingerDraws++;
    }
    uint32_t why = 0;
    int32_t tpag = m0bLingerItem(renderer->dataWin, c, &why);
    if (why != 0) {
#ifdef COMPOSE_ASR_STAR
        if (star) {
            m0bAsrRefused(slot);
            return;
        }
#endif
        // No one sprite call can draw it. Submit missing bounds and count the refusal.
        static const float none[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        ComposeResolved res;
        (void) m0bLingerResolve(m, slot, none, renderer->runner->viewCurrent == 0, &res);
        m0bLingerRefuse(m, runner, slot, why, why == M0B_LR_NINE ? "a scaled nine-slice sprite" : "its sprite has no such frame");
        return;
    }
    const Sprite* s = &renderer->dataWin->sprt.sprites[c->sprite];
    tpag = m0bNapstaItem(m, c->object, tpag);
    float x = c->x, y = c->y, ox = (float) s->originX, oy = (float) s->originY;
    VMContext* vm = runner->vmContext;
    Instance* was = vm->currentInstance;
    int32_t depth = runner->drawDepth;
    vm->currentInstance = nullptr;
    runner->drawDepth = c->depth;
    float r[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    M0B_ALPHA(c->alpha);
    m0bSpr = (M0bSprite) { tpag, ox, oy, c->xscale, c->yscale, c->angle, c->blend, c->alpha, 1 };
    uint32_t kind = m0bBoxUsed(renderer, m0bSpriteBox(r, renderer, tpag, x, y, ox, oy, c->xscale, c->yscale, c->angle, c->alpha), tpag);
    M0bDraw d;
    M0B_TC_LINGER_BEGIN(m, renderer);
    m0bLingerNow = c;
    m0bLingerSlot = slot;
    uint32_t how = m0bBefore(renderer, COMPOSE_CALL_SPRITE, kind, r, x, y, 0.0f, 0.0f, false, &d, r, kind);
    m0bLingerNow = nullptr;
    if (how == M0B_PIECES) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        if (!nxTryDeferLinger(renderer, m, &d, tpag, x, y, ox, oy, c))
#endif
        {
            m0bPlaceBegin(renderer);
            for (uint32_t k = 0; d.res.count > k && COMPOSE_MAX_PIECES > k && d.refuse == 0; k++) {
                for (uint32_t j = 0, n = m0bPieceDraws(m, &d, k); n > j && d.refuse == 0; j++) {
                    uint32_t piece = m0bPlacePiece(renderer, &d, k, j);
                    if (piece != 0)
                        BS_IN->drawSprite(renderer, tpag, x, y, ox, oy, c->xscale, c->yscale, c->angle, c->blend,
                                          m0bSpritePieceAlpha(c->alpha, piece - 1u));
                }
            }
            m0bPlaceEnd(renderer);
        }
    }
    if (how == M0B_PIECES && d.refuse == 0) { // every piece is the backend's (drawn, or its own: CTR_PLACE_DONE)
#ifdef COMPOSE_ASR_STAR
        if (star) {
            m0bAsrDrawn(slot);
            if (m0bh.mode == M0BH_RECORD && m0bh.why == M0BH_OK) m0bh.why = M0BH_NO_LINGER;
        } else
#endif
        {
        m0bAfter(renderer, &d, how);
#ifdef COMPOSE_LINGER_EXCURSION
        if (renderer->runner->viewCurrent == 0 && !m->frame.held && Compose_lingerTracksExcursion(&m->pool, slot)) {
            // The composer has the piece clips. Only attest overlap when the committed ink also passes the renderer's
            // alpha and scissor checks. The next Step clears any unobserved result.
            if (m0bBottomDrawn(renderer, m, &d, how, d.excBox)) m0bLingerObserve(m, slot);
            else m0bLingerMotionNote(m, slot, m->excStep, COMPOSE_MOTION_LINGER_NO_OVERLAP);
        }
#endif
        m->lingerDrawn++;
        int32_t frame = runner->frameCount;
        if (0 > m->lingerFirst) m->lingerFirst = frame;
        m->lingerLast = frame;
        if (m0bh.mode == M0BH_RECORD && m0bh.why == M0BH_OK) m0bh.why = M0BH_NO_LINGER;
        if (8u > m->lingerLines++)
            logInfo("m0bl: draw room %d group %d game frame %d: slot %u instance %u at %.3f,%.3f depth %d: %u pieces, resolver %u, first on panel %d\n",
                    (int) m->battle.room, (int) m->battle.group, (int) frame, (unsigned) slot, (unsigned) c->instance, (double) x, (double) y,
                    (int) c->depth, (unsigned) d.res.count, (unsigned) d.res.resolver, d.res.count != 0 ? (int) d.res.pieces[0].panel : -1);
        }
    } else if (how != M0B_NOTHING) {
#ifdef COMPOSE_ASR_STAR
        if (star) m0bAsrRefused(slot);
        else
#endif
        // Answered, and the existing way would draw it or the backend refused a piece: not drawn whole, not committed.
        m0bLingerRefuse(m, runner, slot, M0B_LR_ROUTE, how == M0B_PIECES ? "the backend refused a piece" :
                        m->refused != 0 ? "the interval has ended this frame" : "the draw would go the existing way");
    }
    M0B_TC_LINGER_END(m);
    runner->drawDepth = depth;
    vm->currentInstance = was;
}

#ifdef COMPOSE_ASR_STAR
#include "ctr_asrstarship.inc"
#endif

// The runner's COMPOSE_DRAW_AT (next: the list's index after the drawable at `depth`) and COMPOSE_DRAW_DONE (next -1:
// the pass's end, where every copy left is drawn). The pass's copies are those live at its first ask, in slot order.
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
// lever1 stars (diag/ctr_lever1_stars.inc, after ctr_m0b_fast.inc): the copies due at an ask, by panel buckets.
static bool m0bL1sDraw(M0b* m, Runner* runner, int32_t depth, bool tile, int32_t next, bool flush);
#endif
#ifdef COMPOSE_G45_RAIN
static void m0bG45RainFrame(M0b* m, Runner* runner);
static bool m0bG45RainBefore(const Runner* runner, int32_t depth, bool tile);
static void m0bG45RainAt(M0b* m, Runner* runner, int32_t depth, bool tile, bool flush);
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
// The exact old slots at the declared G95 escape birth. Store keys and IDs, not list indices: the birth can
// insert and reallocate entries before the room loop resumes. There is no depth-only or end-of-pass replay.
enum { G95_HUFF_SIDES = 4 };
typedef struct {
    int32_t depth, order, elementOrder, object;
    uint32_t layerOrder, instance;
} M0bHuffKey; // all keys are DRAWABLE_INSTANCE
static struct {
    const Runner* runner;
    int32_t room, frame;
    unsigned next;
    M0bHuffKey sides[G95_HUFF_SIDES];
} m0bHuff;

static void m0bHuffClear(void) { m0bHuff.runner = nullptr; }

static bool m0bHuffPending(const M0b* m, const Runner* runner) {
    return m0bHuff.runner == runner && m0bHuff.next < G95_HUFF_SIDES &&
           m->battle.group == 95 && runner->viewCurrent == 0 && runner->currentRoomIndex == m0bHuff.room &&
           runner->frameCount == m0bHuff.frame;
}

__attribute__((noipa)) void CtrM0b_armG95Huff(Runner* runner, const Instance* creator) {
    const M0b* m = m0bState;
    const VMContext* vm = runner->vmContext;
    if (m == nullptr || !m->live || !m->composed || m->refused || m->frame.held || m->battle.group != 95 ||
        runner->currentRoomIndex != m->battle.room || runner->renderer == nullptr || runner->viewCurrent != 0 ||
        !runner->drawEnabled || runner->drawDepth == DRAW_DEPTH_NONE || vm->currentEventType != EVENT_DRAW ||
        vm->currentEventSubtype != DRAW_NORMAL || vm->currentEventObjectIndex != creator->objectIndex) return;
    if (m0bHuff.runner == runner && m0bHuff.frame == runner->frameCount && m0bHuff.room == runner->currentRoomIndex) return;

    static const char* const huffSides[G95_HUFF_SIDES] = {"obj_lborder", "obj_uborder", "obj_rborder", "obj_dborder"};
    const Drawable* list = runner->cachedDrawables;
    M0bHuffKey sides[G95_HUFF_SIDES];
    unsigned count = 0, seen = 0;
    for (ptrdiff_t i = 0, n = arrlen(list); i < n; ++i) {
        const Drawable* d = &list[i];
        if (d->type != DRAWABLE_INSTANCE || d->layerOrder != 0 || d->depth >= runner->drawDepth) continue;
        const Instance* s = d->instance;
        if (!s->active || s->destroyed || s->visible || s->spriteIndex < 0 || s->objectIndex != d->objectIndex) continue;
        const char* name = runner->dataWin->objt.objects[s->objectIndex].name;
        for (unsigned k = 0; k < G95_HUFF_SIDES; ++k) {
            if (strcmp(name, huffSides[k]) != 0) continue;
            if (seen & (1u << k)) return; // exactly one of each side, or this is not the declared handoff
            seen |= 1u << k;
            sides[count++] = (M0bHuffKey){d->depth, d->order, d->elementOrder, d->objectIndex, d->layerOrder, s->instanceId};
            break;
        }
    }
    if (count != G95_HUFF_SIDES) return;
    memcpy(m0bHuff.sides, sides, sizeof(sides));
    m0bHuff.runner = runner;
    m0bHuff.room = runner->currentRoomIndex;
    m0bHuff.frame = runner->frameCount;
    m0bHuff.next = 0;
    CtrM0b_lingerDue = true;
}

static __attribute__((noinline)) void m0bHuffAt(const M0b* m, Runner* runner, int32_t next) {
    if (next < 0) {
        m0bHuffClear();
        return;
    }
    if (!m0bHuffPending(m, runner) || m->refused) return;
    const Drawable* d = &runner->cachedDrawables[next - 1];
    const M0bHuffKey* key = &m0bHuff.sides[m0bHuff.next];
    if (d->depth != key->depth || d->type != DRAWABLE_INSTANCE || d->order != key->order ||
        d->layerOrder != key->layerOrder || d->elementOrder != key->elementOrder || d->objectIndex != key->object) return;
    Instance* s = d->instance;
    if (s->instanceId != key->instance || s->objectIndex != key->object || !s->active || s->destroyed) return;
    ++m0bHuff.next;
    if (!s->visible) Runner_drawG95HuffSide(runner, s);
}
#endif
M0B_CODE void CtrM0b_lingerDrawTo(Runner* runner, int32_t depth, bool tile, int32_t next) {
    M0b* m = m0bState;
    if (m == nullptr || !m->live || !m->composed || runner == nullptr || runner->renderer == nullptr) {
#ifdef M0B_EYES
        if (m0bEyesDue) m0bOmegaEyesEndPass();
#endif
#ifdef M0B_VINE
        if (m0bVineDue) m0bVineEndPass();
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
        m0bHuffClear();
#endif
        CtrM0b_lingerDue = false;
        return;
    }
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
    // This is only the already gated copy path. All ordinary G95 draws bypass it before the birth.
    if (m0bHuff.runner != nullptr) m0bHuffAt(m, runner, next);
#endif
#ifdef COMPOSE_G45_RAIN
    if (m->battle.group == 45) m0bG45RainAt(m, runner, depth, tile, next < 0);
#endif
    uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
    if (!m->lingerArmed) {
        memset(m->lingerLeft, 0, sizeof(m->lingerLeft));
        for (uint32_t s = 0; count > s; s++) {
            if (m->pool.copy[s].state & COMPOSE_LINGER_LIVE) m->lingerLeft[s / 32u] |= 1u << (s % 32u);
        }
        m->lingerArmed = true;
        if (m0bAsksWalk == 0) m0bLingerOrder(m);
    }
    bool flush = 0 > next;
    const int32_t key = flush ? INT32_MAX : m0bDrawKey(&runner->cachedDrawables[next - 1]); // (the drawable the ask is before)
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
#ifdef COMPOSE_ASR_STAR
    if (!m0bAsrPending())
#endif
    // In the function's own text, not a macro: the host tests that copy this function compile it without lever1.
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (!nxIsDeferring() && m0bL1sDraw(m, runner, depth, tile, next, flush)) {
#else
    if (m0bL1sDraw(m, runner, depth, tile, next, flush)) {
#endif
        if (flush) m->lingerArmed = false;
#ifdef M0B_GLOVE
        if (__builtin_expect(m0bGloveDue, 0)) m0bGloveAt(m, runner, next);
#endif
#ifdef M0B_VINE
        if (m0bVineDue) m0bVineShut(); // (before the eyes' ask: one window open at a time, each shut on top)
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__)
        if (m->ofx.beamDue != 0 || m->ofx.actDue != 0) m0bOmegaFxAt(m, runner, next); // (after the copies due here, as below)
        if (m0bWordsDue) m0bWordsAt(m, runner, next);
#ifdef M0B_EYES
        if (m0bEyesDue) m0bOmegaEyesAt(runner, next);
#endif
#ifdef M0B_VINE
        if (m0bVineDue) m0bVineAt(runner, next); // (last: the window it opens is the strike's own draw's)
#endif
#endif
        return;
    }
#endif
    // Lever X1: an ask that draws nothing (most of them: 253-296 a frame against 27-58 copies at Asriel's turn 12,
    // t12plan and t12x1) is one compare with the deepest copy left, and each draw a step along the order the arming
    // made (m0bLingerNext; m0bRuleCopyOrder has the invariant). The switch walks the pool at each, as before.
    for (;;) {
#ifdef COMPOSE_ASR_STAR
        if (m0bAsrPending() && m0bAsrDrawNext(m, runner, depth, tile, flush)) continue;
#endif
        int32_t s = m0bLingerNext(m, depth, tile, key, flush);
        if (s < 0) break;
        // Late: the drawable before this one (at the pass's end, the list's last) went before the copy should have: a
        // run of drawables with no ask between. The runs ask (COMPOSE_TILE_AT) or stop (COMPOSE_COPY_CUTS).
        int32_t before = flush ? (int32_t) arrlen(runner->cachedDrawables) - 1 : next - 2;
        if (before >= 0 && arrlen(runner->cachedDrawables) > before) {
            const Drawable* p = &runner->cachedDrawables[before];
            if (m0bRuleCopyBefore(&m->pool.copy[s], p->depth, p->type == DRAWABLE_TILE, m0bDrawKey(p)) && 8u > m->lingerLate++)
                logInfo("m0bl: room %d group %d: slot %d at depth %d is drawn after a drawable of depth %d (game frame %d; M0B_LINGER_LATE)\n",
                        (int) m->battle.room, (int) m->battle.group, (int) s, (int) m->pool.copy[s].depth, (int) p->depth,
                        (int) runner->frameCount);
        }
        m0bLingerSprite(m, runner, (uint32_t) s);
    }
#ifdef M0B_GLOVE
    if (__builtin_expect(m0bGloveDue, 0)) m0bGloveAt(m, runner, next);
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__)
    // Omega's beam strip and the knife slot, at the beam's or the ACT button's own drawable: after every drawable before
    // it and every copy due there, just before that drawable's own draw.
    if (m->ofx.beamDue != 0 || m->ofx.actDue != 0) m0bOmegaFxAt(m, runner, next);
#endif
#ifdef M0B_VINE
    if (m0bVineDue) m0bVineShut(); // (before the eyes' ask: one window open at a time, each shut on top)
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__)
    if (m0bWordsDue) m0bWordsAt(m, runner, next);
#ifdef M0B_EYES
    if (m0bEyesDue) m0bOmegaEyesAt(runner, next); // (after the TV's draw: the window shut)
#endif
#ifdef M0B_VINE
    if (m0bVineDue) m0bVineAt(runner, next); // (last: the window it opens is the strike's own draw's)
#endif
#endif
    if (flush) m->lingerArmed = false; // the next pass asks afresh
}

// Whether a copy the pass has not drawn goes before this drawable (the runner's batches and runs ask).
M0B_CODE bool CtrM0b_lingerFirst(const Runner* runner, const Drawable* d) {
    const M0b* m = m0bState;
    if (m == nullptr || !m->live || !m->composed || runner == nullptr) return false;
    int32_t depth = d->depth;
    bool tile = d->type == DRAWABLE_TILE;
#ifdef M0B_GLOVE
    if (__builtin_expect(m0bGloveDue, 0) && m0bGloveFirst(d)) return true;
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_FLIGHT_PLAY)
    // Only while armed: don't let a batch jump across a hidden slot. DrawTo receives the full key at each
    // ordinary boundary, so equal-depth neighbours still draw on their own side of each huff sprite.
    if (!tile && m0bHuffPending(m, runner) && depth <= m0bHuff.sides[m0bHuff.next].depth) return true;
#endif
#if defined(ENABLE_WAD16) && defined(__3DS__)
    // Omega's beam strip and knife slot (m0bOmegaFxAt): a gather stops at a drawable of the beam's or the ACT button's
    // depth, which the loop then asks.
    if (m->ofx.beamDue != 0 && !tile && depth == m->ofx.beamDepth) return true;
    if (m->ofx.actDue != 0 && !tile && depth == m->ofx.actDepth) return true;
    if (m0bWordsDue && !tile && depth == m0bWordsDepth) return true;
#ifdef COMPOSE_G45_RAIN
    if (m->battle.group == 45 && m0bG45RainBefore(runner, depth, tile)) return true;
#endif
#endif
#ifdef M0B_VINE
    if (m0bVineDue && d->type == DRAWABLE_INSTANCE && d->objectIndex == m0bVineObject) return true; // (m0bVineAt asks)
#endif
#ifdef COMPOSE_ASR_STAR
    if (runner->viewCurrent == 0 && CtrM0b_asrWatch && m0bAsrDue(depth, tile)) return true;
#endif
    return m->lingerArmed && m0bLingerDue(m, depth, tile, m0bDrawKey(d));
}

// A frame the existing route takes (a whole frame, a refused one): each copy is asked all the same, as the composer's
// life of it needs (compose.h: the call advances it), with its bounds; nothing is drawn. True there is a fault.
static M0B_CODE void m0bLingerOff(M0b* m, Renderer* renderer) {
    if (!m->lingers || renderer == nullptr) return;
    uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count;
    for (uint32_t s = 0; count > s; s++) {
        const ComposeLingerCopy* c = &m->pool.copy[s];
        if (!(c->state & COMPOSE_LINGER_LIVE)) continue;
        static const float none[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        float r[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
        uint32_t why = 0;
        int32_t tpag = m0bLingerItem(renderer->dataWin, c, &why);
        bool actual = false;
        if (why == 0) {
            const Sprite* sp = &renderer->dataWin->sprt.sprites[c->sprite];
            actual = m0bSpriteBox(r, renderer, tpag, c->x, c->y, (float) sp->originX, (float) sp->originY, c->xscale, c->yscale, c->angle, c->alpha) ==
                     COMPOSE_BOUNDS_ACTUAL;
        }
        ComposeResolved res;
        m->lingerOff++;
        if (m0bLingerResolve(m, s, actual ? r : none, true, &res) && 8u > m->lingerOffTrue++)
            logInfo("m0bl: room %d group %d: slot %u is answered on a frame the existing route takes (game frame %d; M0B_LINGER_OFF_ROUTE)\n",
                    (int) m->battle.room, (int) m->battle.group, (unsigned) s, (int) m0bGameFrame());
    }
}

// The frame's end: copies live in a composed frame that no Draw pass asked about (the runner's loop never reached
// them), counted and the first frames named.
static M0B_CODE void m0bLingerDone(M0b* m) {
    if (!m->lingers || !m->composed || m0bhHold.heldPass != 0) return;
    uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count, missed = 0;
    for (uint32_t s = 0; count > s; s++) {
        if ((m->pool.copy[s].state & COMPOSE_LINGER_LIVE) && (m->lingerSeen[s / 32u] >> (s % 32u) & 1u) == 0) missed++;
    }
    if (missed == 0) return;
    m->lingerUnreached += missed;
    if (m->lingerUnreachedFrames++ < 4u)
        logInfo("m0bl: room %d group %d frame %u: %u live copies no Draw pass reached (game frame %d; M0B_LINGER_UNREACHED)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) missed, (int) m0bGameFrame());
}

// The room draw's start on a split frame: the interval for the battle, the frame's kind, the composer's frame, and
// this frame's entries in front of the existing route's (which stay as `today`).
#include "ctr_m0b_fast.inc"
#ifdef CTRPORT_TWOCAM
#include "ctr_m0b_twocam.inc"

// UT.G95.blaster (both stores): bind only its declared primitive placement, once per frame. The
// gated Top is the continuation of Bottom, not the portrait band. Neither camera changes its clip.
enum { M0B_SANS_BLASTER = 499 };
static M0B_CODE bool m0bSansLineFrame(const M0b* m) {
    if (m0bMode != M0B_PLACED || m->battle.group != 95 || m->battle.room != 306) return false;
    const ComposeSite site = { .object = M0B_SANS_BLASTER, .event = COMPOSE_EVENT_DRAW, .call = COMPOSE_CALL_PRIMITIVE, .asset = -1 };
    const ComposeFrame* f = &m->frame;
    uint32_t flags;
    uint32_t place = Compose_specPlace(f, &site, nullptr, &flags);
    if (place == COMPOSE_ANSWER_NONE || (flags & COMPOSE_PLACE_DEFAULT)) return false;
    const ComposePlacement* p = &f->placements[place];
    for (unsigned i = 0; i < p->count; ++i) {
        const ComposePiece* q = &f->pieces[p->first + i];
        if (q->panel == COMPOSE_PANEL_TOP && (q->flags & COMPOSE_PIECE_GATED) && q->dy == 240 + f->hingeRows - f->splitLift)
            return true;
    }
    return false;
}

// Draw issues lines only while firing. All three start at the shaken mouth (35 * scale from
// the skull); the shaft ends at 1000, the two caps run BACK to 25 and 30 * scale. Use the
// submitted vector, not the moving skull's pose. Nothing feeds back to the collision calls.
static M0B_CODE void m0bSansLine(Renderer* r, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    const VMContext* vm = r->runner->vmContext;
    const Instance* inst = vm->currentInstance;
    M0bTc* t = m0bTc;
    if (inst != nullptr && inst->objectIndex == M0B_SANS_BLASTER && vm->currentEventType == EVENT_DRAW &&
        vm->currentEventSubtype == DRAW_NORMAL && CtrM0b_landed(inst) && CtrRenderer_bsAppBound(r)) {
        float dx = x2 - x1, dy = y2 - y1, len2 = dx * dx + dy * dy;
        float shaft = 1000.0f - 35.0f * (float) inst->imageXscale;
        if (fabsf(len2 - shaft * shaft) < 1.0f) {
            const ComposeFrame* f = &m0bState->frame;
            float top = f->viewY - (240 + f->hingeRows - f->splitLift) * f->cy;
            float bottom = f->viewB + f->splitLift * f->cy;
            // Only a tip meeting the column can need more ink. Allow for oblique corners and
            // the emitter's thin-line snap (up to three texels wide); never revive a departed ray.
            float pad = width > 3 * f->cy ? width * 0.5f : 1.5f * f->cy;
            if (x2 > f->viewX - pad && x2 < f->viewR + pad && y2 > top - pad && y2 < bottom + pad) {
                // Project the last corner along the shaft. Double its length (twice if necessary:
                // the stacked diagonal can exceed one shaft), keeping the normal and mouth fixed.
                float rx = (dx > 0 ? f->viewR : f->viewX) - x2, ry = (dy > 0 ? bottom : top) - y2;
                float ahead = dx * rx + dy * ry;
                if (ahead > 0) {
                    float factor = ahead < len2 ? 2.0f : 4.0f;
                    x2 = x1 + dx * factor;
                    y2 = y1 + dy * factor;
                }
            }
        }
    }
    // The camera table saved in today includes Neon-X when recording. A camera decline enters
    // the full table with inFull set; a frame fall restores that same table with live cleared.
    if (t != nullptr && t->live && !t->inFull) m0bState->today.drawLine(r, x1, y1, x2, y2, width, color, alpha);
    else m0bDrawLine(r, x1, y1, x2, y2, width, color, alpha);
}
#endif
#if defined(CTRPORT_LEVER1) && !defined(CTRPORT_M0B_T1) // lever1 stars: lab and -pt only (rcjoin r15)
#define LEVER1_STARS_M0B
#include "ctr_lever1_stars.inc"
#undef LEVER1_STARS_M0B
#endif
#ifdef CTR_WAVER_LAB
#include "ctr_m0b_waver.inc"
#endif

enum { M0BG_NONE, M0BG_SAMPLE, M0BG_ORDINARY, M0BG_TOUCH, M0BG_COMPOSED, M0BG_FALLBACK };
enum { M0BG_ROOM_CHANGE, M0BG_GROUP_CHANGE, M0BG_RELEASE, M0BG_TOUCH_FIRST, M0BG_NO_PAIR,
       M0BG_CLAIM, M0BG_PRESENT, M0BG_ALLOC, M0BG_REFUSAL, M0BG_PAIR_REFUSED, M0BG_FALL_COUNT };
enum { M0BGS_UNCHECKED, M0BGS_ABSENT, M0BGS_DECLARED, M0BGS_NO_PAIR };
#define M0BG_BSS __attribute__((section(".bss_probeadmit,\"aw\",%nobits @")))
static uint8_t m0bGuardRoute M0BG_BSS;
static struct {
    const DataWin* data;
    int32_t room, group;
    uint8_t roomScene, groupScene;
    uint32_t fallbacks[M0BG_FALL_COUNT];
} m0bGuardCache M0BG_BSS;
#undef M0BG_BSS

static M0B_CODE void m0bGuardRoom(const Runner* runner) {
    const DataWin* data = runner != nullptr ? runner->dataWin : nullptr;
    int32_t room = runner != nullptr ? runner->currentRoomIndex : -1;
    if (m0bGuardCache.data == data && m0bGuardCache.room == room) return;
    uint32_t expected = 0, unexpected = 0;
    for (int i = 0; i < M0BG_CLAIM; i++) expected += m0bGuardCache.fallbacks[i];
    for (int i = M0BG_CLAIM; i < M0BG_FALL_COUNT; i++) unexpected += m0bGuardCache.fallbacks[i];
    if (expected != 0 || unexpected != 0)
        logInfo("m0bq: room %d: guard fallback totals %u expected, %u unexpected\n", (int) m0bGuardCache.room,
                (unsigned) expected, (unsigned) unexpected);
    memset(&m0bGuardCache, 0, sizeof(m0bGuardCache));
    m0bGuardCache.data = data;
    m0bGuardCache.room = room;
}

static M0B_CODE void m0bGuardFallback(const Runner* runner, uint8_t reason, const char* why) {
    if (m0bGuardCache.fallbacks[reason]++ != 0) return;
    int room = (int) m0bGuardCache.room, frame = runner != nullptr ? (int) runner->frameCount : -1;
    if (reason < M0BG_CLAIM)
        logInfo("m0bq: room %d: EXPECTED guard fallback: %s (game frame %d; M0B_GUARD_EXPECTED)\n", room, why, frame);
    else
        logInfo("m0bq: room %d: UNEXPECTED guard fallback: %s (game frame %d; M0B_GUARD_UNEXPECTED)\n", room, why, frame);
}

M0B_CODE bool CtrM0b_guardOwnsBottom(void) {
    return m0bGuardRoute == M0BG_COMPOSED || m0bGuardRoute == M0BG_TOUCH;
}

static M0B_CODE void m0bCaptureFallback(uint32_t reason, int32_t frame) {
    m0bFell(reason == M0B_CAPTURE_COPY_FAILED ? M0B_FALL_CAPTURE_COPY_FAILED : M0B_FALL_CAPTURE_REFUSED, frame);
}

// On the whole legacy frame, witness the actual reader, rectangle and result for the refusal grade.
static M0B_CODE int32_t m0bHeatCapture(Renderer* renderer, int32_t surface, int32_t x, int32_t y, int32_t w, int32_t h,
                                       bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    int32_t sprite = CtrBattlesplit_sprite15(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
    const Runner* runner = renderer->runner;
    const Instance* reader = runner->vmContext->currentInstance;
    if (surface == runner->applicationSurfaceId && reader != nullptr && reader->objectIndex == bsState.bs->heat15 - 1 &&
        x == 47 && y == 250 && w == 540 && h == 135) {
        if (sprite < 0) m0bRefuse(m0bState, renderer, nullptr, M0B_CAPTURE_COPY_FAILED, 0);
        else logInfo("m0bq: capture legacy heat-edge 1 at game frame %d\n", (int) runner->frameCount);
    }
    return sprite;
}

// This narrow Heat box in G52 and G78 starts at an odd PC column. The translated sample's first native centre, 23.5,
// lies left of the submitted border at 23.75. The legacy route must own the whole draw before anything is placed.
__attribute__((optimize("Os")))
static M0B_CODE bool m0bHeatHandback(M0b* m, Bs* bs, Runner* runner) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (nxReadbackSkipHeatHandback()) return false; // (the readback route reads this box from Slice 2)
#endif
    if ((bs->group != 52 && bs->group != 78) || bs->room != 306 ||
        bs->layout != CTR_BATTLE_LAYOUT_A || m0bMode != M0B_PLACED ||
        !m->coverItemCount || bs->outer.createSpriteFromSurface != CtrBattlesplit_sprite15) return false;
    const Instance* left = bsLive(runner, bsState.border[0]);
    if (left == nullptr || left->x != 47.0f) return false;
    const Instance* top = bsLive(runner, bsState.border[1]);
    const Instance* right = bsLive(runner, bsState.border[2]);
    const Instance* bottom = bsLive(runner, bsState.border[3]);
    if (top == nullptr || right == nullptr || bottom == nullptr ||
        top->y != 250.0f || right->x != 587.0f || bottom->y != 385.0f) return false;
    uint32_t reader = Compose_runtimeReader(&m->frame);
    if (reader == COMPOSE_NO_OBJECT || reader != (uint32_t) (bs->heat15 - 1) || !m0bAnyLive(runner, reader) ||
        m0bBackendPick() != &CtrPlace_emitter) return false;
    ComposeReadPlan plan;
    const ComposeRect pc = {23, 125, 294, 193};
    if (!Compose_readMapped(&m->frame, 0, &pc, &plan) || plan.panel != CTR_PLACE_BOTTOM ||
        plan.dx != 0.0f || plan.dy != -40.0f) return false;

    m->backend = &CtrPlace_emitter;
    m->refused = 0;
    m0bRefuse(m, bs->renderer, nullptr, M0B_CAPTURE_REFUSED, 0);
    m0bPlaceRefused(m, "capture-edge");
    bs->outer.createSpriteFromSurface = m0bHeatCapture;
    return true;
}

// A staged scene's next stage (compose.h, COMPOSE_FRAME_STAGE; m0bRuleStageFollow) in a mode that draws, as the probes
// arm has always followed it (m0bpFrame): admitted before this frame's Draw, from the zeroed latch every admission
// starts with, and this frame is its first, made as m0bViews makes any (the excursion records' Step, the samples, the
// frame). One line says the ask, whatever its answer (m0bAdmit says that). False: the stage is not admitted, and the
// existing route draws the frame. Before this, mode 9 took the status for a refusal (M0B_FRAME_REFUSED) and no later
// stage was ever drawn (G100's friends finale).
static M0B_CODE bool m0bStageFollow(M0b* m, Bs* bs, Runner* runner) {
    logInfo("m0b: room %d group %d frame %u: the scene's stage %u ended at its end probe and the pack has stage %u: asked "
            "before this frame's Draw (game frame %d; M0B_STAGE_FOLLOW)\n",
            (int) bs->room, (int) bs->group, (unsigned) m->epoch, (unsigned) m->stage, (unsigned) m->stage + 1u, (int) m0bGameFrame());
    m->stage++;
    m0bAdmit(m, bs, runner);
    if (!m->admitted) {
#ifdef CTRPORT_PLAY_TEST
        m->flightDrawWhy = "renderer admission refused";
#endif
        return false;
    }
    m->frames++;
    if (m->excOn) {
        m0bExcFrame(m, bs, runner);
        m0bExcSweep(m, runner, bs->renderer);
    }
    m0bSample(m, bs, runner, false);
    Compose_frame(m->admission.interval, &m->settings, &m->probes, &m->latch, ++m->epoch, &m->frame); m0bReactObjects(&m->frame);
    return true;
}

// The three facts Mettaton EX's Split file (z_bsmex.c) made: its slide up after his heart turns (CtrBsmex_slide), his
// whole place (turn14 BS_MEX_WHOLE) and the moved line (CtrBsmex_rowsKept). retiredel removed z_bsmex.c with the legacy
// frame that called it (bsClearLayerF; since then nothing set its latch, so all three already read 0), so each is a
// constant: no frame is a slide step, a whole place or a moved line. The fields stay; backend 2's need never read them
// (M0B_FRAME_NEED: the layout and the detector), so its answer is unchanged (test_m0b_rule.py, Finding8Frame).
#define M0B_FACT_SLIDE false
#define M0B_FACT_WHOLE false
#define M0B_FACT_ROWS_KEPT false

#ifdef CTRPORT_FLIGHT_PLAY
// Runner_drawViews's ordinary single view. Sample at the seal, independently of the previous Draw;
// check again at Draw, where the composer's integer view must match the runner's.
static M0B_CODE const GMLCamera* m0bEntryCamera(Runner* runner) {
    if (!runner->viewsEnabled || !runner->views[0].enabled || runner->views[0].surfaceId != -1 ||
        runner->widescreenExtraWidth != 0 || runner->widescreenExtraHeight != 0 || runner->freeCamZoom != 1.0f ||
        runner->freeCamPanX != 0.0f || runner->freeCamPanY != 0.0f) return nullptr;
    for (uint32_t i = 1; i < MAX_VIEWS; ++i) if (runner->views[i].enabled) return nullptr;
    const GMLCamera* c = Runner_getCameraForView(runner, 0);
    if (c == nullptr || c->viewAngle != 0.0f || c->viewHeight != 480 ||
        !(c->viewY >= -16777216.0f && c->viewY <= 16777216.0f)) return nullptr;
    return c;
}

static M0B_CODE bool m0bEntryGrid(const M0b* m, Runner* runner) {
    if (m->battle.group != 81 || !m->frame.entryRows || m->frame.cy != 2.0f || !CtrPlay_hasEntryCuts()) return false;
    const GMLCamera* c = m0bEntryCamera(runner);
    return c != nullptr && (float) (int32_t) c->viewY == m->frame.viewY;
}

// openingDecide checked this Step's transit and landed stream stamps. Only admission, not the last
// rendered frame's origin, epoch, scope or held bit, supplies the tables and the latched hinge.
M0B_CODE uint32_t CtrPlay_entryPlan(Runner* runner, int32_t object, float yStart, float vspeed, ComposeEntrantPlan* plan) {
    const M0b* m = m0bState;
    if (m == nullptr || runner != m0bRunner || m->live || !m->admitted || m->battle.group != 81 ||
        m->battle.room != runner->currentRoomIndex || m->admission.route != COMPOSE_ROUTE_COMPOSED || object < 0)
        return CTR_ENTRY_NO_FRAME;
    const GMLCamera* c = m0bEntryCamera(runner);
    if (!c) return CTR_ENTRY_NO_FRAME;
    return Compose_entrantPlan(m->admission.interval, c->viewY, (uint32_t) object, yStart, vspeed, plan);
}
#endif

static M0B_CODE void m0bViews(Bs* bs, Runner* runner) {
    bool guarded = m0bGuardRoute == M0BG_SAMPLE;
    if (m0bPmu != 0) {
        // The frame's set-up below is the adapter's cost too: the counted span starts before it, in every mode.
        m0bPmuBegin(runner);
    }
    m0bRetainOn = 0; // set at the end for a composed frame whose slot can still keep or replay (m0bRuleRetain*)
    // The lift log, in mode 0 too (the existing route's lift needs no composer), and the frame's kind for the probes arm.
    if (m0bLift != 0 || m0bMode == M0B_PROBES) m0bfFrame(bs, runner);
    if (m0bMode == 0 || runner->dataWin == nullptr) return;
    M0b* m = m0bGet();
    if (m == nullptr) return;
    m0bEnd(); // a frame whose Step link did not run
#ifdef CTRPORT_PLAY_ADMISSION
    m->flightDrawWhy = nullptr;
    m->quietFlightAdmission = false;
#endif
    m->live = false;
    m->composed = false;
#ifdef CTRPORT_FLIGHT_PLAY
    m->entryGrid = false;
#endif
    m->readClear = false;
    m->readCoverLive = false;
    CtrM0b_lingerDue = false; m->ofx.beamDue = m->ofx.actDue = m->ofx.fell = 0; M0B_BOOK_RESET();
#ifdef M0B_GLOVE
    m0bGloveDue = false;
#endif
    M0B_WORDS_RESET();
#ifdef M0B_EYES
    if (m0bEyesDue) m0bOmegaEyesEndPass();
#endif
#ifdef M0B_VINE
    if (m0bVineDue) m0bVineEndPass();
#endif
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr) return;
    if (!m->spritesTried) m0bSprites(m, runner);
    M0bBattle now = { bs, bs->room, bs->group, bs->layout, m0bSplitGen(bs) };
    bool sayAdmission = true;
    uint32_t change = m->asked ? m0bRuleBattleChange(&m->battle, &now, bs->frames, m->touch, m0bTouch()) : (uint32_t) M0B_BATTLE_NEW;
    // A staged scene the route's end trigger left: the stand-in's first frame is the same fight, asked again at its stage.
    if (m->asked) change = m0bRuleStageChange(change, m->admitted, m->stage, &m->battle, &now, bs == m0bPlain);
    // The fight's entry, admitted before this frame's Step (m0bPlayEntry): its battle state is not yet drawn, and kept.
    bool entry = change == M0B_BATTLE_NEW && M0B_PLAY_ENTRY_HELD(m, &now, bs);
    M0B_PLAY_ENTRY_DRAWN(m);
    if (change != M0B_BATTLE_SAME) {
        if (change == M0B_BATTLE_NEW) m->stage = 0; // the stylus alone: the same fight, at its stage
        if (!entry) m0bAdmit(m, bs, runner);
        // Backend 2 asked of a build without the draw path: mode 9 draws by backend 1, and compare mode takes no census.
        // At the ask, whatever becomes of it: a fight whose every frame is left to the existing route says it too.
        //
        if (__builtin_expect(m0bBackendAsked == 2, 0) && &CtrPlace_emitter == nullptr && (m0bMode == M0B_PLACED || m0bMode == 1))
            m0bBackendAbsentSay(bs->room, bs->group, m0bMode == M0B_PLACED ? "backend 1 is mode 9's" : "no census is taken");
    } else {
        M0B_PLAY_RETRY(m, bs, runner); // a lost play interval's admission, asked again (m0bPlayRetry)
    }
#ifdef CTRPORT_PLAY_ADMISSION
    sayAdmission = !m->quietFlightAdmission;
    if (!m->admitted) m->flightDrawWhy = "renderer admission refused";
#endif
    if (!m->admitted) return;
    if (m0bMode == M0B_PROBES) { // sampled, composed and said; the existing route draws the frame
        m->frames++;
        m->pendingEnd = m0bpFrame(m, bs, runner);
        m0bhMade = m->pendingEnd;
        if (m0bhHold.heldPass != 0) m->pendingEnd = false; // a held frame's end is decided at its draw's end (m0bhDone)
        return;
    }
    if (m->frames >= 256u) m0bReport(m); // the counts so far, and a new list of differences
    m->frames++;
    // The executed Step the excursion records are keyed by, the turn boundary, and M1's sample of every live tracked
    // generation: before the frame can be left to the existing route, so that no Step of the interval is a gap (a held
    // pass keeps the Step it holds and samples nothing). A camera frame too: its draw hook reads the excursion
    // (ctr_m0b_twocam.inc).
    if (m->excOn && m0bhHold.heldPass == 0) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        uint64_t nhEt0 = __builtin_expect((CtrNeonX_mask & (1u << 15)) != 0u, 0) ? svcGetSystemTick() : 0;
#endif
        m0bExcFrame(m, bs, runner);
        m0bExcSweep(m, runner, bs->renderer);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        if (__builtin_expect(nhEt0 != 0, 0)) nhM0bTicks[0] += svcGetSystemTick() - nhEt0;
#endif
    }
    // The frame's kind, from the existing route's own state for it (its clear has just made the frame's place).
    const BsS* s = (const BsS*) (const void*) (bs + 1);
    M0bFrameFacts facts;
    facts.layoutA = bs->layout == CTR_BATTLE_LAYOUT_A;
    facts.objects = bs->count == BS_F_OBJECTS;
    facts.tall = bsTallOf(bs) != nullptr;
    facts.slide = M0B_FACT_SLIDE;
    facts.whole = M0B_FACT_WHOLE;
    facts.rowsKept = M0B_FACT_ROWS_KEPT;
    facts.seam = bs->seamActive && facts.layoutA && facts.objects && !facts.tall && s->lift == -bs->place.bottomDy;
    facts.detector = bs->probe;
    facts.entries = false; // retiredel: no route table any more; the door's Bs carries the renderer's (outer == inner)
    facts.group = bs->group == BS_MUFFET;
    facts.mode = bs->mode14 != 0;
    facts.bottomDy = bs->place.bottomDy;
    facts.play = m0bRulePlayPending(m->admission.play, m->playRunning);
    uint32_t left = guarded ? 0 : m0bRuleFrame(&facts);
    if (m0bMode == 1 && m0bCensusOn()) { // the census of backend 2: every frame is asked about, the kinds counted
        m0bCensus.frames++;
        m0bCensus.frameRefused = false;
        if ((left & M0B_FRAME_NEED) != 0) m0bCensus.kindFrames++;
        m0bCensus.kinds |= left & M0B_FRAME_NEED;
        if ((left & ~M0B_FRAME_NEED) != 0) m0bCensus.oldFrames++;
        m0bCensus.oldKinds |= left & ~M0B_FRAME_NEED;
        left = 0;
    }
    uint32_t backendKind = 0;
    if (left != 0 && m0bMode == M0B_PLACED && m0bBackendPick() != &m0bBackend1) {
        // Backend 2 draws the pieces itself, but still needs the Step to have run the admitted play.
        backendKind = left & ~M0B_FRAME_BACKEND2;
        left &= M0B_FRAME_BACKEND2;
    }
    if (left != 0) {
#ifdef CTRPORT_PLAY_ADMISSION
        m->flightDrawWhy = "renderer frame requirements refused";
#endif
        if (left != m->lastLeft)
            logInfo("m0b: room %d group %d game frame %d: left to the existing route, why %u (game frame %d; M0B_ROUTE_HANDOVER)\n",
                    (int) bs->room, (int) bs->group, (int) runner->frameCount, (unsigned) left, (int) runner->frameCount);
        m->lastLeft = left;
        m->left++;
        m->leftWhy |= left;
    } else {
        m->lastLeft = 0;
    }
    // A frame the existing route draws is still a Step of the interval. A scene whose hazards linger has its frame made
    // all the same, so that its copies move on, end and land as on a frame of the composer's, and a frame that ends
    // the interval ends it (compose.h: every frame of the interval). Nothing of it is drawn.
    if (left != 0 && (!m->lingers || m0bhHold.heldPass != 0)) return;
    // A held frame is made from the probes its end was decided over (compose.h, "The hold decision"), and its own end
    // is decided at the end of its draw (m0bhNext).
    // A PRESENTATION probe (compose.h; record format §2) is the one that moves in a hold: held pass k is composed with
    // the copy's value for pass k, the value its own END takes (m0bSample), as the preview's held(passes) gives it
    // before it composes. The other probes stay the held Step's END samples.
    if (m0bhHold.heldPass == 0) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        uint64_t nhSt0 = __builtin_expect((CtrNeonX_mask & (1u << 15)) != 0u, 0) ? svcGetSystemTick() : 0;
#endif
        m0bSample(m, bs, runner, false);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        if (__builtin_expect(nhSt0 != 0, 0)) nhM0bTicks[1] += svcGetSystemTick() - nhSt0;
#endif
    } else if (m0bhPresent == M0BH_SHOWS_COPY) {
        for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
            ComposeProbeSpec spec;
            if (m->status[slot] == M0B_S_SAMPLED && Compose_probeSpec(m->admission.interval, slot, &spec) &&
                (spec.sample & COMPOSE_SAMPLE_PRESENTATION) != 0)
                m->probes.value[slot] = m0bRulePresentHeld(m0bhPresentLeft, m0bhHold.passes + 1u);
        }
    }
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    {
        uint64_t nhCt0 = __builtin_expect((CtrNeonX_mask & (1u << 15)) != 0u, 0) ? svcGetSystemTick() : 0;
        nhComposeFrameCached(m, ++m->epoch); m0bReactObjects(&m->frame);
        if (__builtin_expect(nhCt0 != 0, 0)) nhM0bTicks[2] += svcGetSystemTick() - nhCt0;
    }
#else
    Compose_frame(m->admission.interval, &m->settings, &m->probes, &m->latch, ++m->epoch, &m->frame); m0bReactObjects(&m->frame);
#endif
    // The scene's next stage: asked now, and this frame is its first (never twice a frame: a second end is refused below).
    if (m0bRuleStageFollow(m->frame.status, m->stage, m0bhHold.heldPass) && !m0bStageFollow(m, bs, runner)) return;
#ifdef CTRPORT_PLAY_TEST
    sayAdmission = !m->quietFlightAdmission; // (a followed stage's admission is its own)
#endif
    if (guarded && m->frame.status == COMPOSE_FRAME_OK && m->frame.route != COMPOSE_ROUTE_COMPOSED) {
        m0bGuardRoute = M0BG_ORDINARY; m0bR331Over(runner); // (the barrier break's Game screen Bottom move ends here)
        if (m0bRuleWholeFrame(m->frame.status, m->frame.route, m->frame.gamePanel, m->frame.reason)) {
            if (CtrDrawpath_guardClaim(bs->renderer)) m0bGuardRoute = M0BG_TOUCH;
            else {
                m0bGuardRoute = M0BG_FALLBACK;
                m0bGuardFallback(runner, M0BG_CLAIM, "could not claim the bottom for touch_whole");
            }
        }
        return; // leave the stateless interval available for the next sample
    }
    if (m->retireSkull) m0bRetireFrame(m, bs, runner);
    if (m->lingers) Compose_lingerStep(&m->pool, &m->frame);
    m0bUniFrame(); // the keep table is the frame's (compose.h: empty it at every Compose_frame call)
    if (m0bRuleWholeFrame(m->frame.status, m->frame.route, m->frame.gamePanel, m->frame.reason)) {
        if (sayAdmission) logInfo("m0b: room %d group %d frame %u: the stylus's whole frame (reason %u, panel %u): the existing route takes over (game below %d) (game frame %d; M0B_TOUCH_WHOLE_FRAME)\n",
                (int) bs->room, (int) bs->group, (unsigned) m->epoch, (unsigned) m->frame.reason, (unsigned) m->frame.gamePanel,
                (int) CtrScreens_gameBelow(), (int) m0bGameFrame());
        m0bLingerOff(m, bs->renderer);
        m->admitted = false;
        return;
    }
    if (m->frame.status != COMPOSE_FRAME_OK || m->frame.route != COMPOSE_ROUTE_COMPOSED) {
        if (sayAdmission) logInfo("m0b: room %d group %d frame %u: status %u route %d: the existing route takes over (game frame %d; M0B_FRAME_REFUSED)\n",
                (int) bs->room, (int) bs->group, (unsigned) m->epoch, (unsigned) m->frame.status, (int) m->frame.route, (int) m0bGameFrame());
        m0bLingerOff(m, bs->renderer);
        m0bEndInterval(m, "composer refused the frame");
        return;
    }
    if (M0B_PLAY_LOSE(m)) { // the lab knob compose_m0b_playlose: the interval ends here, as a refused frame's does
        m0bLingerOff(m, bs->renderer);
        m->admitted = false;
        return;
    }
    if (left != 0) { // the existing route's frame
        m0bLingerOff(m, bs->renderer);
        return;
    }
    if (guarded && !CtrDrawpath_guardClaim(bs->renderer)) {
        m0bGuardRoute = M0BG_FALLBACK;
        m0bGuardFallback(runner, M0BG_CLAIM, "could not claim the bottom after beginFrame");
        return;
    }
    if (guarded) m0bGuardRoute = M0BG_COMPOSED;
    if (m0bHeatHandback(m, bs, runner)) return;
    int16_t seam = (int16_t) CtrBattlesplit_seam();
    M0bPlace* f = &m->place;
    if ((sayAdmission && m->epoch == 1) || seam != m->seam || f->band != bs->place.bandRows || f->topDy != bs->place.topDy ||
        f->bottomDy != bs->place.bottomDy || f->seam != facts.seam)
        logInfo("m0b: place room %d group %d frame %u (game frame %d): band %d top %d arena %d seam %d moved %d\n", (int) bs->room,
                (int) bs->group, (unsigned) m->epoch, (int) runner->frameCount, (int) bs->place.bandRows, (int) bs->place.topDy,
                (int) bs->place.bottomDy, (int) seam, (int) facts.seam);
    f->left = bs->viewLeft;
    f->top = bs->viewTop;
    f->right = bs->viewRight;
    f->bottom = bs->viewBottom;
    f->splitY = bs->splitY;
    f->bandY = bs->bandY;
    f->hideY = bs->hideY;
    f->band = bs->place.bandRows;
    f->topDy = bs->place.topDy;
    f->bottomDy = bs->place.bottomDy;
    f->seam = facts.seam;
    f->entry = bs->spare14[1];
    m->seam = seam;
    m->sequence = 0;
    m->last = M0B_RUN_NEW;
    m->lastMoved = 0;
    m->composed = true;
    m->pendingEnd = m0bhHold.heldPass == 0;
    m->live = true;
    m->refused = 0;
    // The lingering copies this frame's Draw pass draws (CtrM0b_lingerDrawTo): through the pieces only, and never on
    // a held pass, which draws the kept frame's calls (a frame with a copy drawn is not kept: M0BH_NO_LINGER).
    memset(m->lingerSeen, 0, sizeof(m->lingerSeen));
    m->lingerArmed = false;
    if (m->lingers && m->pool.count != 0) {
        if (m0bhHold.heldPass != 0) m->lingerHeld++;
        else CtrM0b_lingerDue = m0bMode == M0B_PLACED;
    }
#ifdef COMPOSE_ASR_STAR
    if (m0bMode == M0B_PLACED) m0bAsrFrame(m, runner);
#endif
    m0bFg.open = false; // the group fixture's runs are a frame's
    m0bGr.open = false;
    m->list = M0B_LIST_START;
    m->listDraws = m->listPieces = 0;
    if (m0bMode == M0B_PLACED) {
#ifdef CTRPORT_FLIGHT_PLAY
        m->entryGrid = m0bEntryGrid(m, runner);
#endif
        if (m->epoch == 1 || m->backend == nullptr) {
            m->backend = m0bBackendPick();
            if (sayAdmission) logInfo("m0bq: room %d group %d: the pieces are the placement, drawn by backend %s\n", (int) bs->room, (int) bs->group,
                    m->backend->name);
        }
        CtrPlaceFrame begin = m0bRuleBegin(m->epoch, m, m0bGroupPieces, m->groupRows);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        uint64_t nhBt0 = __builtin_expect((CtrNeonX_mask & (1u << 15)) != 0u, 0) ? svcGetSystemTick() : 0;
#endif
        m->backend->beginFrame(bs->renderer, &begin);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
        if (__builtin_expect(nhBt0 != 0, 0)) nhM0bTicks[3] += svcGetSystemTick() - nhBt0;
#endif
        if (m->coverItemCount && m->backend == &CtrPlace_emitter && &CtrDrawpath_coverRect != nullptr) {
            uint32_t reader = Compose_runtimeReader(&m->frame);
            if (reader != COMPOSE_NO_OBJECT && m0bAnyLive(runner, reader) != 0) {
                m0bReadCoverStart(m);
            }
        }
        static uint32_t taken;
        if (backendKind != 0 && backendKind != taken) {
            logInfo("m0bq: room %d group %d game frame %d: a frame of kind %u, drawn from the pieces by backend %s\n", (int) bs->room,
                    (int) bs->group, (int) runner->frameCount, (unsigned) backendKind, m->backend->name);
            taken = backendKind;
        }
    } else {
        m->backend = &m0bBackend1; // compare mode's count is backend 1's
    }
#ifdef COMPOSE_G45_RAIN
    if (m0bMode == M0B_PLACED && m->battle.room == 306 && m->battle.group == 45)
        m0bG45RainFrame(m, runner);
#endif
    if (m0bMode == M0B_RUNS_OFF) return; // the timing arm of the existing route with its runs off: its own entries
    if (m0bMode == M0B_BATCH_OFF) return; // and the one with only its batches off
    bool lean = m0bMode == M0B_LEAN || m0bMode == M0B_LEAN_RUNS;
    m0bGoBefore = lean ? m0bLeanBefore : m0bBefore;
    m0bGoAfter = lean ? m0bLeanAfter : m0bAfter;
    RendererVtable* o = &bs->outer;
    m->today = *o;
    o->drawSprite = m0bDrawSprite;
    if (lean) o->drawSprite = m0bLeanSprite;
    o->drawSpritePart = m0bDrawSpritePart;
    o->drawSpritePartColor = m0bDrawSpritePartColor;
    o->drawSpritePos = m0bDrawSpritePos;
    o->drawRectangle = m0bDrawRectangle;
    o->drawRectangleColor = m0bDrawRectangleColor;
    o->drawLine = m0bDrawLine;
    o->drawTriangle = m0bDrawTriangle;
    if (o->drawTriangleFan != nullptr) o->drawTriangleFan = m0bDrawTriangleFan;
    if (o->drawLines != nullptr) o->drawLines = m0bDrawLines;
    o->drawLineColor = m0bDrawLineColor;
    o->drawText = m0bDrawText;
    o->drawTextColor = m0bDrawTextColor;
    o->drawTextUI = m0bDrawTextUI;
    o->primitiveEnd = m0bPrimitiveEnd;
    o->drawVertexBuffer = m0bDrawVertexBuffer;
    o->clearScreen = m0bClearScreen;
    if (m0bMode == M0B_PLACED && o->createSpriteFromSurface != nullptr) o->createSpriteFromSurface = m0bCapture;
    if (o->drawTile != nullptr) o->drawTile = m0bDrawTile;
    if (o->drawSpriteTiled != nullptr) o->drawSpriteTiled = m0bDrawSpriteTiled;
    o->drawSurface = m0bDrawSurface;
    o->drawSurfaceColor = m0bDrawSurfaceColor;
    if (o->drawSurfaceTiled != nullptr) o->drawSurfaceTiled = m0bDrawSurfaceTiled;
    if (o->drawTiledPart != nullptr) o->drawTiledPart = m0bDrawTiledPart;
#ifdef CTRPORT_TWOCAM
    bool sansLine = m0bSansLineFrame(m);
    if (sansLine) o->drawLine = m0bSansLine;
    if (m0bTcOn != 0 && m0bMode == M0B_PLACED && m->backend == &CtrPlace_emitter && m0bTcFrame(m, bs, o)) {
        if (sansLine) o->drawLine = m0bSansLine;
        // (a camera frame's kept last draw is m0bTcFrame's: it sets m0bRetainOn and puts the keep's and the replay's
        // draws through the full entries, m0bTcRetainSprite/Rect; its lingering copies are drawn as above, each the
        // adapter's own draw: m0bTcLingerBegin). Last, Omega's drawn shapes past the hinge on the cameras' entries.
        M0B_CAM_FRAME(m, o, runner);
        return;
    }
#endif
    m0bFastFrame(m, o, runner); // after the full entries: the fast ones, or their shadow check (compose_m0b_fast)
    // The kept last draw's entries' one test (m0bRetainSprite, m0bRetainReplay): this frame's, set after the frame's
    // entries are all in, for an interval with a kept row whose slot has not retired.
    m0bRetainOn = m->retainRow != COMPOSE_PACK_NONE && m0bMode == M0B_PLACED && m0bRuleRetainPhase(&m->retain) != M0B_RETAIN_RETIRED;
    if (m0bMode == M0B_PLACED) M0B_HEAT_FRAME(m, o, runner); // last: in front of every entry above
}

static __attribute__((noinline, section(".text_heat"))) void m0bHeatFrame(M0b* m, RendererVtable* o, const Runner* runner) {
    m0bHgFrame(m, o, runner);
    if (!m->readCoverLive || m->battle.room != 306 || (m->battle.group != 52 && m->battle.group != 78) ||
        m->backend != &CtrPlace_emitter || o->createSpriteFromSurface != m0bCapture ||
        &CtrDrawpath_heatFrame == nullptr || &CtrDrawpath_heatCapture == nullptr) return;
    const Bs* bs = m->battle.split;
    CtrDrawpath_heatFrame(bs->renderer, o, bs->inner);
    o->createSpriteFromSurface = m0bHeatRead;
}

// compose_m0b_trace in a frame the composer does not see (a group with no scene, an interval that was refused, a
// frame left to the existing route): the sprite entry's cover lines all the same, with no answer, and then the
// existing route's entry as it was.
static M0B_CODE void m0bTapSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                  float yscale, float angleDeg, uint32_t color, float alpha) {
    M0b* m = m0bState;
    const Bs* bs = bsState.bs;
    const VMContext* vm = renderer->runner->vmContext;
    const Instance* inst = vm->currentInstance;
    int32_t sub = vm->currentEventSubtype;
    const M0bSprite spr = { tpagIndex, originX, originY, xscale, yscale, angleDeg, color, alpha, 1 };
    ComposeSite site;
    ComposeOperands op;
    float r[4];
    uint32_t kind = m0bBoxKindOf(m0bSpriteBox(r, renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, alpha));
    const float* w = renderer->gmlMatrices[MATRIX_WORLD].m;
    bool plain = w[0] == 1.0f && w[1] == 0.0f && w[4] == 0.0f && w[5] == 1.0f && w[12] == 0.0f && w[13] == 0.0f;
    site.object = m != nullptr && inst != nullptr && inst->objectIndex >= 0 && COMPOSE_MAX_OBJECTS > inst->objectIndex ? m0bDrawnAs(m, vm, inst) : COMPOSE_NO_OBJECT;
    if (__builtin_expect(m0bWatch >= 0, 0)) m0bSiteSay(vm, inst, COMPOSE_CALL_SPRITE, site.object, nullptr);
    site.event = vm->currentEventType != EVENT_DRAW ? COMPOSE_EVENT_OTHER
                 : (sub == 64 || sub == 74 || sub == 75 ? COMPOSE_EVENT_DRAW_GUI : COMPOSE_EVENT_DRAW);
    site.call = COMPOSE_CALL_SPRITE;
    site.asset = m0bSpriteOf(m, tpagIndex);
    memset(&op, 0, sizeof(op));
    op.instY = inst != nullptr ? (float) inst->y : 0.0f; m0bEntryOperands(&m->frame, inst, &op);
    op.x = x;
    op.y = y;
    op.boundsKind = (uint8_t) m0bRuleBounds(angleDeg == 0.0f ? kind : COMPOSE_BOUNDS_UNKNOWN, r, plain, 0.0f, 0.0f, op.bounds);
    float v[4], view[4], frameBox[4];
    m0bView(renderer->runner, v); // no frame of the composer's: the view it would have been given
    m0bRuleView(v[0], v[1], v[2], v[3], view);
    if (m0bQuad(m, renderer, &spr, x, y, plain, view, frameBox) != 0) {
        op.quad = 1;
        op.boundsKind = COMPOSE_BOUNDS_ACTUAL;
        memcpy(op.bounds, frameBox, sizeof(frameBox));
    }
    if (CtrRenderer_bsAppBound(renderer)) m0bTraceDraw(m, renderer, bs, COMPOSE_CALL_SPRITE, &site, &op, &spr, r, view, plain, nullptr,
                                                         1u + (m->admitted ? m->lastLeft : 0x100000u));
    M0B_T.drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}

// The stand-in for the split's state in a fight this tree does not split: zeroes (what reads a Bs finds no route
// there), made again for a new room, group or layout. Null: no memory.
static M0B_CODE Bs* m0bPlainBs(const Runner* runner, int32_t group, int32_t layout) {
    if (m0bPlain == nullptr) m0bPlain = (Bs*) calloc(1, 0x2080); // bsMake's size
    Bs* bs = m0bPlain;
    if (bs == nullptr) return nullptr;
    if (bs->frames == 0 || bs->room != runner->currentRoomIndex || bs->group != group || bs->layout != layout) {
        memset(bs, 0, sizeof(*bs));
        bs->room = runner->currentRoomIndex;
        bs->group = group;
        bs->layout = layout;
        m0bPlainGen = ++m0bGenLast; // made again
    }
    return bs;
}

// The probes arm in a fight this tree does not split (its group has no scene table here, so the battle plays on the
// game's own screen): the same two sample points on the game's own frames. This one is the unsplit path's hook
// (BS_M0B_LEAVE), which comes before the room draw as BS_M0B_VIEWS does on a split frame; the frame's end is the Step
// link's, as ever. There is no route beside the composer in such a fight: "route" and "turn" read 0 and mean nothing,
// and the scene line says layout 0. True: the frame was the arm's.
static M0B_CODE bool m0bPlainFrame(void) {
    Runner* runner = m0bRunner;
    if (m0bStopping || runner == nullptr || runner->dataWin == nullptr || 0 > bsState.battleRoom || runner->currentRoomIndex != bsState.battleRoom) return false;
    int32_t group = bsGroup10(runner);
    if (0 > group) return false;
    M0b* m = m0bGet();
    if (m == nullptr) return false;
    m0bEnd(); // a frame whose Step link did not run
    m->live = false;
    m->composed = false;
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr) return false;
    Bs* bs = m0bPlainBs(runner, group, CTR_BATTLE_LAYOUT_ORIGINAL);
    if (bs == nullptr) return false;
    M0bBattle now = { bs, bs->room, bs->group, bs->layout, m0bSplitGen(bs) };
    uint32_t change = m->asked ? m0bRuleBattleChange(&m->battle, &now, bs->frames, m->touch, m0bTouch()) : (uint32_t) M0B_BATTLE_NEW;
    if (change != M0B_BATTLE_SAME) {
        if (change == M0B_BATTLE_NEW) m->stage = 0; // the stylus alone: the same fight, at its stage
        m0bAdmit(m, bs, runner);
        logInfo("m0bp: room %d group %d is not split on this tree: sampled on the game's own frames, with no route to compare\n", (int) bs->room,
                (int) bs->group);
    }
    bs->frames++;
    if (!m->admitted) return true;
    m->frames++;
    m->pendingEnd = m0bpFrame(m, bs, runner);
    return true;
}

// compose_m0b_site in a frame that is not the composer's (a fight whose every frame is left to the existing route
// would give no line otherwise): the site lines of its sprite and filled or outlined rectangle draws, and then the
// existing route's entries as they were.
static M0B_CODE void m0bWatchSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale,
                                    float yscale, float angleDeg, uint32_t color, float alpha) {
    const VMContext* vm = renderer->runner->vmContext;
    const float box[4] = { x, y, xscale, yscale };
    m0bSiteSay(vm, vm->currentInstance, COMPOSE_CALL_SPRITE, m0bWatchAs(vm), box);
    M0B_T.drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha);
}
static M0B_CODE void m0bWatchRectangle(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    const VMContext* vm = renderer->runner->vmContext;
    const float box[4] = { x1, y1, x2, y2 };
    m0bSiteSay(vm, vm->currentInstance, COMPOSE_CALL_RECT, m0bWatchAs(vm), box);
    M0B_T.drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline);
}

// The room draw's start on a split frame (m0bViews), and with compose_m0b_trace or compose_m0b_site the tap of a frame
// that is not the composer's. While a tapped frame's room draw runs the runner's sprite runs go the full way too
// (CtrM0b_runOff).
static M0B_CODE void m0bViewsTap(void* split, Runner* runner) {
    Bs* bs = (Bs*) split;
    bool guarded = m0bGuardRoute == M0BG_SAMPLE;
    m0bViews(bs, runner);
    if (guarded) return;
    M0b* m = m0bState;
    bool watch = m0bWatch >= 0;
    if ((m0bTrace == 0 && !watch) || m0bMode == 0 || m0bMode == M0B_RUNS_OFF || m0bMode == M0B_BATCH_OFF || m == nullptr || m->composed ||
        runner->dataWin == nullptr)
        return;
    if (!m->spritesTried) m0bSprites(m, runner);
    m->today = bs->outer;
    bs->outer.drawSprite = m0bTrace != 0 ? m0bTapSprite : m0bWatchSprite;
    if (watch) bs->outer.drawRectangle = m0bWatchRectangle;
    m->live = true;
}

// The same, and then a hold's entries over whatever the frame has (ctr_m0b_hold.inc).
M0B_CODE void CtrM0b_views(void* split, Runner* runner) {
    bool guarded = m0bGuardRoute == M0BG_SAMPLE;
    m0bViewsTap(split, runner);
    if (!guarded) m0bhViews((Bs*) split);
}

// ===[ Unsplit frames on the draw path ]===
// Backend 2 draws every piece and needs none of the route's layers, so with compose_m0b = 9 and compose_m0b_backend =
// 2 a battle this tree does not split (no scene table here: G255, G256) is admitted on the game's own frames, by the
// same admission (the pack's scene, the probes, the play), with no route beside it. Its targets are the draw path's:
// CtrDrawpath_frameStart before the real beginFrame (on, each such frame; off once, at the first frame that is not
// one), CtrDrawpath_frameBegun after it, CtrDrawpath_present in place of the route's present. The frame's state is
// the stand-in's (m0bPlainBs, layout Split A, no place: the pieces hold every place), put in bsState.bs while the
// room draws so the adapter's entries find it, its outer table the renderer's own: a draw the adapter leaves goes the
// game's own way, on the top. With compose_m0b = 1 (the census of backend 2) the same frames are counted, nothing is
// drawn, and the draw path makes no target.
// Not such a frame: the game below (stylus), another layout.
// The group is read twice: here for the targets (before the Step), and again at the Draw (m0bDpViews), which composes
// under the group the Step left. A battle whose admission was refused or whose interval ended (`done`) is Original
// for the rest of it, but its frames are still such frames, made and counted at the start as any other: a Step in the
// same room can name a new group (G255 to G256), and that group's first Draw is its own, composed under its own
// admission (with no targets on a done battle's frame, the new group would come one frame late). The cost, in a
// placed build only: the draw path's targets are held through the refused
// rest of the battle, so its bottom screen is not the player's until the room is left (the census makes no targets).
// Every battle with Split chosen is such a frame (no route splits one). So is an encounter's entry in a room
// that is not split (its battler alive, the group's scene asked): its frames are the door's under the encounter's group,
// on the entry's own Bs (z_battlesplit.c, CtrBattlesplit_entryW1: state only, its place and lift, which soul_drop
// reads), never the stand-in; the battle room's frames are the stand-in's.
typedef struct {
    Renderer* renderer;
    bool asked;   // CtrDrawpath_frameStart said on since its last off
    bool on;      // this frame: its targets are made (frameStart true)
    bool frame;   // this frame is one (begun, or the census's)
    bool drawing; // the room draw is between m0bDpViews and CtrM0b_left
    bool guarded; // a room guard's preparation; no bottom claim yet
    bool guardShown; // the last presented frame owned the bottom through the guard
    bool drawn;   // a composed frame of backend 2: its present is the draw path's
    bool done;    // the battle's admission was refused or its interval ended: no more frames of it, while the
                  // applied stylus is the one it was refused with (doneTouch): a change of it is asked again
    int8_t doneTouch;
    bool said;    // the battle's first line
    bool taken;   // a frame of the battle was composed and drawn by backend 2
    bool untaken; // M0B_UNSPLIT_UNTAKEN was said for the battle
    int16_t room, group;
    int16_t stood; // the battle group + 1 whose composed interval stood at the last executed Step (m0bDpStep), 0 none
    bool roomLeft, ended; // M0B_UNSPLIT_ROOM_LEFT was said; the entry it was made in ended (CtrPlay_entryEnding)
    bool guardReady; // this frame: the guard's preparation made its targets (CtrDrawpath_guardPrepare), a bottom it can
                     // claim after the Step; never the last present's (guardShown) nor another room's
    uint32_t frames, faults, notBegun, noTargets;
    Bs* kept; // this frame's room draw runs on the entry's Bs (m0bEntryBs), put back in bsState.bs at its end
} M0bDp;
static M0bDp m0bDp;

// Whether this frame's draw path targets are made and begun for `group` in the runner's room (CtrDrawpath_frameStart
// said on, CtrDrawpath_frameBegun kept the half view), and the battle is not a refused or ended one (`done`): what a
// hold on the stand-in needs before its pass may be suppressed (ctr_m0b_hold.inc, m0bhPassRefusal; asked at the
// Step's link, which comes after the frame's start and before its present). It only reads. The census of backend 2
// (compose_m0b = 1) has such frames but makes no target, so it is never ready.
M0B_CODE bool CtrM0b_pathPassReady(const Runner* runner, int32_t group) {
    const M0bDp* p = &m0bDp;
    return runner != nullptr && p->on && p->frame && !p->done && p->renderer == runner->renderer &&
           p->room == runner->currentRoomIndex && p->group == group;
}

// Whether this frame's room draw lost its draw-path targets in the continuing battle `m` holds (CtrM0b_leave, the only
// case where the fight's latched play outlives a leave that is not the entry's or the run's end): the door took the
// frame (asked) for that battle's room and group on the Step's runner and its renderer, in this entry, not as a guard, of
// a battle neither refused nor ended (done), with no room change asked, and its targets were not made
// (CtrDrawpath_frameStart) or not begun (CtrDrawpath_frameBegun). Every other unadmitted Draw (a composer refusal with
// ready targets, a guard, another door, room, group or renderer, a cold entry) is no loss: its play ends as before.
static M0B_CODE bool m0bDpLost(const M0b* m) {
    const M0bDp* p = &m0bDp;
    const Runner* runner = m0bRunner;
    return m != nullptr && runner != nullptr && p->renderer != nullptr && runner->renderer == p->renderer && p->asked &&
           !p->guarded && !p->frame && !p->done && !p->ended && 0 > runner->pendingRoom &&
           p->room == runner->currentRoomIndex && m->battle.room == p->room && m->battle.group == p->group;
}

// Whether a composed Split interval of battle `group` stands now in the runner's room:
// admitted in placed mode on the composed route with its interval, the battle's own runner
// and room, the effective layout Split A (compare/probes can admit intervals they do not draw), and this frame's
// draw-path targets made and begun (a frame drawn Original stands for nothing). It only reads.
static M0B_CODE bool m0bDpStands(Runner* runner, int32_t group) {
    M0b* m = m0bState;
    Bs* bs;
    Runner* r;
    return m0bMode == M0B_PLACED && m != nullptr && runner != nullptr && m->admitted &&
           m->admission.route == COMPOSE_ROUTE_COMPOSED && m->admission.interval != nullptr && m0bEndFor(m, &bs, &r) && r == runner &&
           m->battle.room == runner->currentRoomIndex && m->battle.group == group &&
           CtrBattlesplit_layout18() == CTR_BATTLE_LAYOUT_A && CtrM0b_pathPassReady(runner, group);
}

// The executed Step's menu authority, at its link (CtrM0b_step), after the play step and before the Step's collisions:
// the group whose interval stands then. A held pass runs no Step and keeps the last one's.
static M0B_CODE void m0bDpStep(Runner* runner) {
    const M0b* m = m0bState;
    int32_t group = m != nullptr ? m->battle.group : -1;
    m0bDp.stood = (int16_t) (0 <= group && m0bDpStands(runner, group) ? group + 1 : 0);
}

// The menu's SOUL (z_battletouch.c, "The menu's SOUL: the outgoing attack's leftovers"): the interval of battle `group`
// stands now (m0bDpStands) and it stood at the last executed Step. Asked at a hit (a collision event's user event, in
// that Step) and at the SOUL's Draw: an interval a Draw ended, or a battle a Step left, answers false at once, and a
// Draw's fresh admission (a cold entry, the first good frame after a loss, a group the Step did not stand for) never
// hides the SOUL from a hazard its Step let hit. It only reads.
M0B_CODE bool CtrM0b_splitStands(Runner* runner, int32_t group) {
    return 0 <= group && m0bDp.stood == group + 1 && m0bDpStands(runner, group);
}

// Whether the bottom screen shows the game this frame through the composer, with no route Split (CtrMidfight_splitShown
// is the route's): a frame of the draw path's own, its targets made and begun, of a battle not refused or ended, or a
// guarded frame whose guard can own the bottom this frame. savewarn asks it (z_savewarn.c SW_SPLIT_SHOWN): a failed
// save then pauses for its warning as in the route's Split, and never lends a bottom the composer draws.
// Asked after the frame's start and before its present, as pathPassReady is.
// The guard's answer is this frame's alone: before the Draw decides (savewarn's asks, main.c's
// frame start and yield: the route still M0BG_NONE), whether its preparation made its targets this frame (guardReady,
// cleared at every frame start, so neither the last present's claim, guardShown, nor another room's carries over); after
// it, the present's own question (CtrM0b_guardOwnsBottom). A guard that then cannot claim says so (M0BG_CLAIM).
M0B_CODE bool CtrM0b_bottomShown(void) {
    const M0bDp* p = &m0bDp;
    if (!p->frame) return false;
    if (p->on && !p->done) return true;
    return p->guarded && p->guardReady && (m0bGuardRoute == M0BG_NONE || CtrM0b_guardOwnsBottom());
}

// The end of a battle's unsplit frames, with the counts of the frames whose first-only lines (M0B_UNSPLIT_NO_TARGETS,
// M0B_UNSPLIT_HALF_VIEW) said only the first: each such frame went to the existing route, and none goes unseen.
// Said where the counts end: the battle left, a new battle in the room, or a group the Step named after
// another.
static M0B_CODE void m0bDpEnd(const M0bDp* p, const char* why) {
    logInfo("m0bq: room %d group %d: the draw path's unsplit frames end after %u (%u faults, %u with no targets, %u whose half view "
            "changed in beginFrame): %s (game frame %d; M0B_UNSPLIT_END)\n",
            (int) p->room, (int) p->group, (unsigned) p->frames, (unsigned) p->faults, (unsigned) p->noTargets, (unsigned) p->notBegun, why,
            (int) m0bGameFrame());
}
static M0B_CODE bool m0bDpCounted(const M0bDp* p) {
    return p->frames != 0 || p->faults != 0 || p->noTargets != 0 || p->notBegun != 0;
}

static M0B_CODE bool m0bDpArm(void) {
    if (m0bMode == 1) return m0bCensusOn();
    return m0bMode == M0B_PLACED && m0bBackendAsked == 2 && &CtrPlace_emitter != nullptr && CtrDrawpath_frameStart != nullptr &&
           CtrDrawpath_frameBegun != nullptr && CtrDrawpath_present != nullptr;
}

// The composer's reason for the room and group from the pack's directory alone, as Compose_admitInterval's first tests
// give it (stage 0's row): no pack (COMPOSE_REFUSE_NO_PACK), no scene (NO_SCENE), a legacy row with no "compose" part
// (NOT_DECLARED), a scene declared not split (COMPOSE_ORIGINAL_SCENE: its "split" false), or a split one (COMPOSE_OK).
// Group -1 is the room alone: a room-only scene's row (group COMPOSE_PACK_ANY), as the composer's key reads it (exact:
// a numeric group never finds a room-only row).
static M0B_CODE uint32_t m0bPackReason(const M0b* m, int32_t room, int32_t group) {
    if (m->decl == nullptr || m->pack == nullptr) return COMPOSE_REFUSE_NO_PACK;
    if (0 > room || -1 > group || room >= (int32_t) COMPOSE_PACK_ANY || group >= (int32_t) COMPOSE_PACK_ANY) return COMPOSE_REFUSE_NO_SCENE;
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    const ComposePackDir* dir = ComposePack_directory(h);
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        if (dir[i].room != (uint16_t) room || dir[i].group != (uint16_t) group) continue; // (uint16_t) -1: COMPOSE_PACK_ANY
        if (dir[i].size == 0) return COMPOSE_REFUSE_NOT_DECLARED;
        const ComposePackScene* s = (const ComposePackScene*) (const void*) (m->pack + dir[i].offset);
        return (s->flags & COMPOSE_SCENE_SPLIT) != 0 ? COMPOSE_OK : COMPOSE_ORIGINAL_SCENE;
    }
    return COMPOSE_REFUSE_NO_SCENE;
}

// The entry's arming trial's inputs (m0bBattleSplits): everything m0bAsk's answer for (battle room, group, stage 0)
// reads that can change in a run. The kept answer is used only while every one is the same (compared bytewise: the
// key is cleared whole before it is filled, padding included).
typedef struct {
    const ComposeDeclaration* decl;
    int32_t room, group, touch, hinge, mode, backend;
    uint32_t dataWinSize, gameId, timestamp;
    uint8_t motion;
#ifdef CTRPORT_PLAY_ADMISSION
    const void* fight; // the entry's flight fight and whether its flight may enter (m0bPlayPlan reads them)
    bool flightSplit;
#endif
} M0bArmKey;

// Whether an encounter's entry is armed (z_battlesplit.c's begin chain makes its Bs): only when its battle would
// compose. That is m0bAdmit's own ask (m0bAsk, the same
// display, settings, plan and stylus retry) of (battle room, group) at stage 0, made here as a trial on a stand-in
// as the battle room's (the draw path's m0bPlain), never the pack's split flag alone: before G91's clear was attested
// (m0bClearAttested) its scene was declared split and the battle's plan refused it (BASELINE, detail
// CLEARED), and an entry armed for it flew the SOUL to a split the battle never showed. The answer
// is kept for its inputs (M0bArmKey) and asked again on any change of them; a refusal only while its m0bArmSaid stands:
// m0bArmsTut, the one caller, drops it once the next admission (m0bAdmit) cleared that, and no memory keeps nothing.
// One answer for both trials (the tutorial's too). A refused arm is said once a battle (m0bArmSaid): class expected when
// the pack declares the battle's scene not split (COMPOSE_ORIGINAL_SCENE, as M0B_UNSPLIT_UNTAKEN grades it), unexpected
// otherwise. What the trial can't ask is the battle's live state after the composer's answer (the adapter's interval
// checks, the play's run, the excursion source): a refusal there is the battle's own line, M0B_ADMIT_EXISTING.
static M0bArmKey m0bArmLast; static bool m0bArmKnown, m0bArmAnswer; // the trials' one kept answer
static M0B_CODE bool m0bBattleSplits(Renderer* renderer, int32_t group) {
    static Bs* standIn; // (its kept answer: m0bArmLast, m0bArmKnown, m0bArmAnswer)
    M0b* m = m0bGet();
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (m == nullptr || runner == nullptr || runner->dataWin == nullptr || 0 > group) return false;
    if (!m->packTried) m0bOpen(m);
    if (m->decl == nullptr) return false;
    if (standIn == nullptr) standIn = (Bs*) calloc(1, sizeof(Bs));
    if (standIn == nullptr) return false;
    if (standIn->room != bsState.battleRoom || standIn->group != group) {
        memset(standIn, 0, sizeof(*standIn)); // (its global look-ups, bsPickGlobal's, are made again)
        standIn->room = bsState.battleRoom;
        standIn->group = group;
        standIn->layout = CTR_BATTLE_LAYOUT_A;
    }
    standIn->renderer = renderer;
    CtrPackKey k = CtrPack_keyFor(runner->dataWin);
    M0bArmKey now;
    memset(&now, 0, sizeof(now));
    now.decl = m->decl;
    now.room = bsState.battleRoom;
    now.group = group;
    now.touch = m0bTouch();
    now.hinge = CtrBattlesplit_hingeRows();
    now.mode = m0bMode;
    now.backend = m0bBackendAsked;
    now.dataWinSize = k.dataWinSize;
    now.gameId = k.gameId;
    now.timestamp = k.timestamp;
    now.motion = m0bExcCan(standIn, runner);
#ifdef CTRPORT_PLAY_ADMISSION
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    now.fight = fight;
    now.flightSplit = fight == nullptr || CtrPlay_flightAllowed(runner, fight->id);
#endif
    if (m0bArmKnown && memcmp(&now, &m0bArmLast, sizeof(now)) == 0) return m0bArmAnswer;
    ComposeIntervalKey key = { k.dataWinSize, k.gameId, k.timestamp, bsState.battleRoom, group, 0, 0 };
    ComposeCapabilities caps = m0bAskCaps();
    ComposeSettings settings;
    m0bAskSettings(&settings, now.touch);
    // Its own block: an admitted interval (an entry's, or a room's) keeps m->block.
    void* block = malloc(COMPOSE_ADMIT_BYTES);
    ComposeMemory memory = { block, COMPOSE_ADMIT_BYTES, 3, { 0, 0, 0 } };
    ComposeSourcePlan plan;
    ComposeAdmission trial;
    memset(&trial, 0, sizeof(trial));
    M0bAsk asked;
#ifdef CTRPORT_PLAY_ADMISSION
    bool quiet = m->quietFlightAdmission;
    m->quietFlightAdmission = true; // (its m0bplay line is the battle's to say)
#endif
    if (block != nullptr) m0bAsk(m, standIn, runner, &key, &caps, &settings, now.touch, &memory, &plan, &trial, &asked);
#ifdef CTRPORT_PLAY_ADMISSION
    m->quietFlightAdmission = quiet;
#endif
    free(block);
    bool composed = block != nullptr && trial.route == COMPOSE_ROUTE_COMPOSED && trial.interval != nullptr;
    if (block != nullptr) { // (no memory: nothing kept, asked again next frame)
        memcpy(&m0bArmLast, &now, sizeof(now));
        m0bArmKnown = true;
        m0bArmAnswer = composed;
    }
    if (!composed && !m0bArmSaid) {
        m0bArmSaid = true;
        bool declared = m0bPackReason(m, bsState.battleRoom, group) == COMPOSE_ORIGINAL_SCENE;
        logInfo("m0bq: room %d group %d: the entry is not armed, its battle (room %d) would not compose: route %d reason %d "
                "detail %u%s, class %s: the entry is Original as its battle is (game frame %d; M0B_ENTRY_UNARMED)\n",
                (int) runner->currentRoomIndex, (int) group, (int) bsState.battleRoom, block != nullptr ? (int) trial.route : -1,
                block != nullptr ? (int) trial.reason : -1, block != nullptr ? (unsigned) trial.detail : 0u,
                block != nullptr ? "" : " (no memory for the trial)", declared ? "expected" : "unexpected", (int) m0bGameFrame());
    }
    return composed;
}

// Share the room-only cache between the draw-path door and its fallback report. Inline both checks so the
// first emitted reference is in m0bUnsplitSay, keeping the original onlyRoom1 and only slots in ordinary BSS.
static inline __attribute__((always_inline)) uint32_t m0bRoomReason(int32_t room) {
    static int32_t onlyRoom1;
    static uint8_t only;
    if (room < 0) return COMPOSE_REFUSE_NO_SCENE;
    if (onlyRoom1 != room + 1) {
        onlyRoom1 = room + 1;
        M0b* m = m0bGet();
        if (m != nullptr && !m->packTried) m0bOpen(m);
        only = m != nullptr ? m0bPackReason(m, room, -1) : COMPOSE_REFUSE_NO_PACK;
    }
    return only;
}

// The room's kept Bs, null for none. That is an encounter's entry (CtrBattlesplit_entryW1's Bs in this room, marked in
// spare14[1]: 1 the entry, BS_SF_MARK with its lift while soulfly holds it), or a room's own Split scene's Bs
// (bsMakeE in a room with a room scene, group BS_ROOM_SCENE: never marked; the first Flowey's, room 307).
// Without the room scene's, bsState.bs is up and is no entry, so m0bDpViews would leave every R307 frame
// Original. The legacy route drew its armed Bs there, with this same place (bsPlace10: band 130, top 55). Not mark
// 2, a moved fight's entry (the stylus takes an Original or unadmitted battle to the bottom screen at the room
// change): its battle is Original, so its entry is too (m0bRuleEntryKeyed, the admission's own test).
static inline __attribute__((always_inline)) Bs* m0bEntryBs(int32_t room) {
    Bs* bs = bsState.bs;
    return bs != nullptr && bs->room == room && (m0bRuleEntryKeyed(bs->spare14[1]) || bs->group == BS_ROOM_SCENE) ? bs : nullptr;
}

// The door's own layout answer: the draw path armed, Split A applied, the game on top. Every other preset (Original,
// the legacy C, Top screen) is drawn Original. z_battlesplit.c's SOUL retarget (soulland) asks this same answer.
static inline __attribute__((always_inline)) bool m0bDpLayoutA(void) {
    return m0bDpArm() && CtrBattlesplit_layout18() == CTR_BATTLE_LAYOUT_A && !CtrScreens_gameBelow();
}

// The draw path owns the untaken report for the battles, entries and room-only Split scenes its door takes.
static inline __attribute__((always_inline)) bool m0bDpDoor(const Renderer* renderer, const Runner* runner) {
    const BsState* st = &bsState;
    if (!m0bDpLayoutA() || runner == nullptr || runner->renderer != renderer || runner->dataWin == nullptr) return false;
    int32_t room = runner->currentRoomIndex;
    if (room == st->battleRoom) return st->roomBattle;
    return m0bEntryBs(room) != nullptr || m0bRoomReason(room) == COMPOSE_OK;
}

// The barrier break's Game screen Bottom form (with the Game screen on Bottom the Split picture
// is inverted, the white rings carrying on onto the Top; the goodbye's dialogue keeps the Text setting). The room's own
// frames stay the ordinary game-below ones (the guard, m0bGuardScene, never composes with the game below); only the
// break moves the game up for Split. m0bR331Born asks here when a ring of the break is born: Battle layout Split, the
// game below by the player's Game screen, the door able to take the room once moved (the
// draw path armed, the room's Split scene in the pack) and no box open start the move. A closed box keeps its parked
// top loan until the room ends (ctr_dlgtop_lease.inc dlgtopPrepare), which layout's move up refuses; an open box
// (CtrUndlg_boxOpen, the predicate the lease's own box queries share) keeps the top, the Text setting, and a later ring
// asks again. The ask (z_battlesplit.c bsBelowBreakAsk) is moved on at the next Step's start, before its play step
// (m0bR331Move): a closed box's parked loan goes back as a yield returns it (CtrDlgtop_yield) and bsTouchRoom18 moves
// the game up as for a battle, both at once, so the frame the ask came in is drawn as before (the top still the loan's
// black, not the Text screen for one frame) and the next Step's battle state (m0bStepBs) already sees
// the door take the room; its first frame is the composer's, never an ordinary frame with the game's picture on the
// Top and nothing below (a move in the next frame's room block would come one Draw before the admission). During
// that move every ring of the break is the form's. The guard's first ordinary frame after it (the scene's compose_while
// false: the break and its tail are over, a black frame) ends the ask (m0bR331Over), and the next Step's start moves the
// game back below. The following Step, once the physical setup is below, finishes the temporary return. Only the
// dialogue owner can restore a loan, and its usual boundaries (including opening Options) may have canceled it even
// though the game still needs its move down. A refused move restores any returned loan immediately; a later ring can
// ask again. UNDERTALE only.
#ifdef ENABLE_WAD16
bool CtrDlgtop_topBusy(Renderer* renderer);
bool CtrDlgtop_suspend(Renderer* renderer);
void CtrDlgtop_finishMove(Renderer* renderer, bool restore);
bool CtrUndlg_boxOpen(const Renderer* r);
static enum R331MovePhase { R331_IDLE, R331_UP, R331_DOWN, R331_RESTORE } m0bR331Phase;
#endif
static M0B_CODE bool m0bR331Lift(const Runner* runner) {
#ifdef ENABLE_WAD16
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_A) return false;
    if (bsBelowBreak && CtrLayout_autoUp()) return true;
    if (!CtrScreens_gameBelow() || !m0bDpArm() || m0bRoomReason(runner->currentRoomIndex) != COMPOSE_OK) return false;
    Renderer* renderer = runner->renderer;
    if (!bsBelowBreak && CtrDlgtop_topBusy(renderer) && CtrUndlg_boxOpen(renderer)) return false;
    bsBelowBreakAsk(true);
    return true;
#else
    (void) runner;
    return false;
#endif
}
static M0B_CODE void m0bR331Over(const Runner* runner) {
#ifdef ENABLE_WAD16
    if (bsBelowBreak && runner->currentRoomIndex == m0bR331.room && CtrLayout_autoUp()) {
        bsBelowBreakAsk(false);
        m0bR331Phase = R331_DOWN;
    }
#else
    (void) runner;
#endif
}
#ifdef ENABLE_WAD16
static M0B_CODE void m0bR331Move(Runner* runner) {
    if (m0bR331Phase == R331_IDLE && !bsBelowBreak) return;
    int32_t room = runner->currentRoomIndex;
    Renderer* renderer = runner->renderer;
    bool restore = false;
    if (room == m0bR331.room && room == bsState.lastRoom) {
        bool split = CtrBattlesplit_setting() == CTR_BATTLE_LAYOUT_A;
        bool up = CtrLayout_autoUp();
        switch (m0bR331Phase) {
        case R331_UP:
            if (bsBelowBreak && up && split) return;
            if (up) bsTouchRoom18(runner, room); // layout or request canceled, not the break's ordinary end
            break;
        case R331_DOWN:
            if (!bsBelowBreak && up) {
                bsTouchRoom18(runner, room);
                if (split) {
                    m0bR331Phase = R331_RESTORE;
                    return;
                }
            }
            break;
        case R331_RESTORE:
            restore = !bsBelowBreak && !up && split;
            break;
        case R331_IDLE:
            if (!split || (!up && !CtrScreens_gameBelow())) break;
            if (!up) {
                if (CtrDlgtop_topBusy(renderer) &&
                    (CtrUndlg_boxOpen(renderer) || !CtrDlgtop_suspend(renderer))) break;
                bsTouchRoom18(runner, room);
                up = CtrLayout_autoUp();
            }
            if (up) {
                m0bR331Phase = R331_UP;
                return;
            }
            restore = true; // refused: no placement change, so a loan we returned goes straight back
            break;
        }
    }
    CtrDlgtop_finishMove(renderer, restore);
    bsBelowBreakAsk(false);
    m0bR331Phase = R331_IDLE;
}
#endif

#ifdef CTRPORT_PLAY_ADMISSION
// The Step's battle state where no Bs is up. The legacy route made the battle room's Bs before
// the Step (bsMake). Now a frame the draw path's door takes is drawn on its stand-in (m0bDpViews: m0bPlainBs, layout A),
// so m0bPlayStep asks about that same state: the battle room's group, or a room-only Split scene (BS_ROOM_SCENE). Null
// where the door does not take the room, and the Step says "not a placed Split fight" as before. m0bPlainBs writes only
// the state it returns (m0bPlain, allocated once by its first call, and m0bPlainGen): nothing else. Made each Step, not
// cached: m0bPlainBs compares room, group and layout, and zeroes the 0x2080 B state only while it has drawn no frame
// (as the Draw's own call does). The answer is said once per room entry, and again if it changes in the room; a room the
// door does not take is said only for the battle room.
static uint32_t m0bStepSaid; // (room + 1) * 4 + 1 taken, 2 refused targets, 0 not taken, of the last answer said
static M0B_CODE Bs* m0bStepBs(Runner* runner) {
    Renderer* renderer = runner->renderer;
    int32_t room = runner->currentRoomIndex;
    int32_t group = -1;
    Bs* bs = nullptr;
    // The first play admission asks this frame's Split draw too (m0bStepReady); a refusal is said there.
    bool refused = false;
    if (renderer != nullptr && m0bDpDoor(renderer, runner)) {
        group = room == bsState.battleRoom ? bsGroup10(runner) : BS_ROOM_SCENE;
        refused = (group == BS_ROOM_SCENE || group >= 0) && !m0bStepReady(runner, group);
        if (!refused && (group == BS_ROOM_SCENE || group >= 0)) bs = m0bPlainBs(runner, group, CTR_BATTLE_LAYOUT_A);
        if (bs != nullptr) bs->renderer = renderer;
    }
    uint32_t said = (uint32_t) (room + 1) * 4u + (bs != nullptr ? 1u : refused ? 2u : 0u);
    if (said != m0bStepSaid) {
        m0bStepSaid = said;
        if (bs != nullptr)
            logInfo("m0bplay: room %d group %d game frame %d: the Step's battle state is the draw path's stand-in\n", (int) room,
                    (int) group, (int) runner->frameCount);
        else if (!refused && room == bsState.battleRoom) // a refusal: m0bStepReady said why
            logInfo("m0bplay: room %d game frame %d: the Step's battle state: none, the draw path does not take the room\n",
                    (int) room, (int) runner->frameCount);
    }
    return bs;
}

// Before a fight's first play admission: whether this frame's Split draw is ready for the
// Step's battle state in the runner's room and `group`. Play admission changes gameplay, so it is asked at the Step. The
// frame's start made and began this frame's targets before the Step (CtrM0b_frameStart and CtrM0b_frameBegun run in the
// chain's beginFrame; Runner_step comes after it, the room change after the frame's end), so the Step reads what that
// start made (m0bDp): the draw path's targets made and begun for this room and group, of a battle not refused (`done`);
// for a guarded scene, its preparation's targets (guardReady) with the renderer allowing them, as its claim asks. Nothing
// is prepared or allocated here, so the Step owns no target: the frame's start keeps and gives them back as ever
// (CtrDrawpath_frameStart: off once the door leaves, or the renderer refusing them, frame_skip 2 for one). Asked of both
// forms, the door's stand-in (m0bStepBs) and a retained Bs (R307's room scene, an entry's), and only where an admission
// can change gameplay: a placed fight the engine's table has a play for, before its flight is admitted or its play
// latched, its flight not declined. Not ready: the Step has no Split state, and the flight is declined
// (M0B_FLIGHT_NO_TARGETS: expected when the renderer refuses the targets by the display settings, unexpected when they
// were not made or not begun). The Step's line is said once a room and cause.
static uint32_t m0bStepReadySaid; // (room + 1) * 8 + cause of the last refusal said
static M0B_CODE bool m0bStepReady(Runner* runner, int32_t group) {
    int32_t room = runner->currentRoomIndex;
    const M0bPlayFight* f = &m0bPlayFight;
    const CtrPlayFight* entry = CtrPlay_entryFight(runner); // declined: the entry's own play no longer allowed
    if (m0bMode != M0B_PLACED || CtrPlay_flight(runner) != nullptr ||
        (entry != nullptr && !CtrPlay_flightAllowed(runner, entry->id)) ||
        (f->latched != 0 && f->battle.room == room && f->battle.group == group) ||
        !m0bRulePlayFight(&CtrPlay_catalog, room, group, CtrBattlesplit_hingeRows())) return true;
    const M0bDp* p = &m0bDp;
    Renderer* renderer = runner->renderer;
    bool allowed = renderer != nullptr && CtrRenderer_bsAllowed(renderer);
    bool here = p->frame && p->renderer == renderer && p->room == room;
    if (here && (p->guarded ? p->guardReady && allowed : p->on && !p->done && p->group == group)) return true;
    uint32_t cause = !allowed ? 1u : p->renderer != renderer || p->room != room ? 2u : p->guarded ? 3u : !p->on ? 4u : !p->frame ? 5u :
                     p->group != group ? 6u : 7u;
    static const char* const why[8] = {
        "", "the renderer refuses the Split targets by its display settings (CtrRenderer_bsAllowed)",
        "the frame's start made no draw path frame for this room", "the guarded scene's preparation made no targets",
        "the frame's start made no targets (CtrDrawpath_frameStart)", "the targets were not begun (CtrDrawpath_frameBegun)",
        "the frame's start made the targets for another group", "the battle's Draw was refused"};
    CtrPlay_declineFlight(runner, allowed ? CTR_FLIGHT_NO_TARGETS : CTR_FLIGHT_TARGETS_REFUSED);
    uint32_t said = (uint32_t) (room + 1) * 8u + cause;
    if (said != m0bStepReadySaid) {
        m0bStepReadySaid = said;
        logInfo("m0bplay: room %d group %d game frame %d: the Step's battle state: none, this frame's Split draw is not ready "
                "before the fight's first play admission: %s\n", (int) room, (int) group, (int) runner->frameCount, why[cause]);
    }
    return false;
}
#endif

// A battle Split is chosen for that nothing takes (every fallback that fires is visible and classed
// expected or unexpected): one line a battle, counted, said after the frame's start (the door,
// CtrRenderer_chainBeginFrameBattlesplit, where m0bDpArm decides) and never at it. Expected only where the pack declares
// the battle's scene not split (route 1 reason 33: its "split" false); every other such battle is missing on the path.
// `why` is what did not take it; route and reason are the composer's answer, or the one its directory gives.
static uint32_t m0bUntaken, m0bUntakenOdd; // the battles said, and the unexpected ones among them
static M0B_CODE void m0bUntakenSay(int32_t room, int32_t group, const char* why, uint32_t route, uint32_t reason) {
    bool expected = route == COMPOSE_ROUTE_ORIGINAL && reason == COMPOSE_ORIGINAL_SCENE;
    m0bUntaken++;
    m0bUntakenOdd += expected ? 0u : 1u;
    logInfo("m0bq: room %d group %d: Split is chosen and nothing takes this battle (%s; route %u reason %u): Original is shown, "
            "class %s; battle %u of the run, %u unexpected (game frame %d; M0B_UNSPLIT_UNTAKEN)\n",
            (int) room, (int) group, why, (unsigned) route, (unsigned) reason, expected ? "expected" : "unexpected",
            (unsigned) m0bUntaken, (unsigned) m0bUntakenOdd, (int) m0bGameFrame());
}

static uint32_t m0bUnsplitB1; // the battles M0B_SCENE_UNSPLIT_BACKEND_ONE said
static bool m0bUnsplitDue;    // CtrM0b_frameStart left this frame to m0bUnsplitSay, at its end (CtrM0b_present)
static int32_t m0bUnsplitSaidRoom1; // last reported room + 1; reset even when Split owns the next room
// A battle this tree does not split, in Split preset A with the game on top, whose frames the draw path does not take
// (m0bDpArm false): Split is asked and Original is shown, so it is said once a battle, at the frame's end.
// A battle is the battle room's frames of one group, or a visit to a room the pack gives a room-only scene (group
// COMPOSE_PACK_ANY; the by-design Original rooms, route 1 reason 33), whose key is the room alone (group -1):
// that room is not the battle room, and its group global is no key of it. A frame the route splits is the route's.
// Backend 2 asked of a build without the draw path: M0B_BACKEND_ABSENT. Backend 1 (mode 9) with a split scene the pack
// declares for the battle (G255, G256, the Lost Souls 87-90, Sans 95): M0B_SCENE_UNSPLIT_BACKEND_ONE, as backend 1
// draws only the route's split frames. Any other battle of mode 9 (no composer scene, a legacy row, a scene declared
// not split, backend 2 with the draw path's frame entries missing, no memory for the adapter): M0B_UNSPLIT_UNTAKEN.
// Compare mode (1, its census off) draws nothing by an answer, so no battle of it is taken.
static M0B_CODE void m0bUnsplitSay(Renderer* renderer) {
    // The battle last said, each as its index + 1 (0: none), so the pair is zero-initialised: no late data (the m0b
    // build's late data reserve, platform/3ds/late_reserve.ld, had 8 B left). A room-only battle's group is -1 (0).
    static int32_t saidGroup1;
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    const BsState* st = &bsState;
    // Any Split preset counts as chosen (an --ini battle_layout=2, preset C, is accepted and composes
    // nothing; a saved 2 loads as A). The game below asks no Split in the battle room (Original below); at an
    // encounter's entry it is: the entry's lift was once drawn there, which nothing draws now (a known loss,
    // ENTRY_BELOW).
    bool below = CtrScreens_gameBelow();
    bool chosen = runner != nullptr && runner->dataWin != nullptr && CtrBattlesplit_layout18() != CTR_BATTLE_LAYOUT_ORIGINAL;
    int32_t room = chosen ? runner->currentRoomIndex : -1;
    bool battle = chosen && !below && st->roomBattle && room == st->battleRoom;
    // An encounter's entry (its battler alive, latched by CtrBattlesplit_entryW1) or a room's own Split scene in a room
    // the door does not take: Original, said once (retiredel: the legacy entry split is gone).
    bool entry = chosen && !battle && st->roomBattle && room != st->battleRoom;
    // The Step changed the room after battlesplit's latch (bsState describes the frame's first room until the next begin
    // frame, z_battlesplit.c chainBeginFrameBattlesplit), so the door's decision was the previous room's: the next
    // frame's door decides afresh, and a battle nothing takes there is said then (floweysplit, frame 158: room 5 -> 307).
    if (chosen && room != st->lastRoom) return;
    // entryall (b4): an entry the arming trial refused (m0bBattleSplits: its battle would not compose) is said by that
    // trial's M0B_ENTRY_UNARMED line, in its battle's class. Its room is not a battle of its own, and its generic entry
    // scene exists, so no "no entry scene" line follows it.
    if (entry && m0bArmSaid) return;
    uint32_t roomReason = chosen && !below && !battle && m0bMode == M0B_PLACED ? m0bRoomReason(room) : COMPOSE_REFUSE_NO_SCENE;
    if (!battle && !entry && (roomReason == COMPOSE_REFUSE_NO_PACK || roomReason == COMPOSE_REFUSE_NO_SCENE)) {
        m0bUnsplitSaidRoom1 = saidGroup1 = 0;
        return;
    }
    int32_t g = -1;
    if (battle) { // the battle room's group
        int32_t f = bsGroup10(runner);
        if (0 > f) return;
        g = f;
    }
    if (m0bUnsplitSaidRoom1 == room + 1 && saidGroup1 == g + 1) return;
    m0bUnsplitSaidRoom1 = room + 1;
    saidGroup1 = g + 1;
    if (m0bBackendAsked == 2 && &CtrPlace_emitter == nullptr) {
        m0bBackendAbsentSay(room, g, "the unsplit battle stays Original");
        return;
    }
    // Accepted settings the composer does not take, each said with its class (no fallback is silent).
    if (below) {
        m0bUntakenSay(room, g, "the game is on the bottom screen and no entry scene draws the lift there (entryall D6-a)",
                      COMPOSE_ROUTE_EXISTING, COMPOSE_REFUSE_LAYOUT);
        return;
    }
    if (CtrBattlesplit_layout18() != CTR_BATTLE_LAYOUT_A) {
        m0bUntakenSay(room, g, "a Split preset other than A is chosen and the draw path composes preset A only",
                      COMPOSE_ROUTE_EXISTING, COMPOSE_REFUSE_LAYOUT);
        return;
    }
    if (m0bMode == 0) {
        m0bUntakenSay(room, g, "the composer is off (compose_m0b 0)", COMPOSE_ROUTE_EXISTING, COMPOSE_REFUSE_MODE);
        return;
    }
    if (m0bMode != M0B_PLACED) return; // (compare mode)
    // The frame that enters the battle room starts outside it, so its end is due here. A battle the door takes from the
    // next frame is the draw path's to say (joinproof g95-missing: said here at frame 1103 and by m0bDpUntaken at 1104),
    // but only when the draw path will ask: with no state or no pack m0bViews returns before m0bAdmit, so it is said here
    // (SansjoinRev H1).
    M0b* m = m0bGet();
    if (m != nullptr && !m->packTried) m0bOpen(m);
    if (m != nullptr && m->decl != nullptr && m0bDpDoor(renderer, runner)) return;
    if (m == nullptr) {
        m0bUntakenSay(room, g, "no memory for the adapter's state", COMPOSE_ROUTE_EXISTING, COMPOSE_REFUSE_MEMORY);
        return;
    }
    uint32_t reason = battle ? m0bPackReason(m, room, g) : roomReason;
    if (m0bBackendAsked == 2) {
        const char* why = !m0bDpArm() ? "backend 2 is asked and the draw path's frame entries are missing"
                          : reason == COMPOSE_ORIGINAL_SCENE ? "the pack declares this scene Original"
                          : reason == COMPOSE_REFUSE_NO_PACK ? "the draw path has no pack (none, or one the composer refused)"
                          : entry ? "the encounter's entry room has no entry scene"
                          : "there is no battle frame for the draw path in this room";
        m0bUntakenSay(room, g, why,
                      reason == COMPOSE_OK ? COMPOSE_ROUTE_COMPOSED : reason == COMPOSE_ORIGINAL_SCENE ? COMPOSE_ROUTE_ORIGINAL : COMPOSE_ROUTE_EXISTING, reason);
        return;
    }
    if (reason != COMPOSE_OK) {
        m0bUntakenSay(room, g, "backend 1, by the pack's directory",
                      reason == COMPOSE_ORIGINAL_SCENE ? COMPOSE_ROUTE_ORIGINAL : COMPOSE_ROUTE_EXISTING, reason);
        return;
    }
    m0bUnsplitB1++;
    logInfo("m0bq: room %d group %d: the pack has a composer scene for this battle, which this tree does not split: backend 1 "
            "draws only the route's split frames, so Split shows Original; battle %u of the run "
            "(game frame %d; M0B_SCENE_UNSPLIT_BACKEND_ONE)\n",
            (int) room, (int) g, (unsigned) m0bUnsplitB1, (int) m0bGameFrame());
}

static M0B_CODE uint8_t m0bGuardScene(Runner* runner, int32_t group) {
    if (!m0bDpArm() || m0bMode != M0B_PLACED || CtrDrawpath_guardPrepare == nullptr || CtrDrawpath_guardClaim == nullptr ||
        CtrDrawpath_guardPresent == nullptr || CtrDrawpath_guardOrdinary == nullptr || runner == nullptr || runner->dataWin == nullptr ||
        CtrScreens_gameBelow()) return M0BGS_ABSENT;
    int32_t layout = CtrBattlesplit_layout18();
    bool split = layout == CTR_BATTLE_LAYOUT_A;
    if (!split && (layout != CTR_BATTLE_LAYOUT_ORIGINAL || !CtrLayout_splitPairRefused())) return M0BGS_ABSENT;
    bool roomOnly = group == BS_ROOM_SCENE;
    uint8_t* scene = roomOnly ? &m0bGuardCache.roomScene : &m0bGuardCache.groupScene;
    if (!roomOnly && m0bGuardCache.group != group) {
        m0bGuardCache.group = group;
        *scene = M0BGS_UNCHECKED;
    }
    if (*scene == M0BGS_UNCHECKED) {
        M0b* m = m0bGet();
        if (m == nullptr) return M0BGS_ABSENT;
        if (!m->packTried) m0bOpen(m);
        CtrPackKey k = CtrPack_keyFor(runner->dataWin);
        ComposeIntervalKey key = {k.dataWinSize, k.gameId, k.timestamp, runner->currentRoomIndex,
                                  roomOnly ? -1 : group, 0, 0};
        *scene = Compose_sceneGuarded(m->decl, &key) ? M0BGS_DECLARED : M0BGS_ABSENT;
    }
    if (*scene == M0BGS_DECLARED && !CtrLayout_targetsHeld()) {
        if (CtrLayout_splitPairRefused())
            m0bGuardFallback(runner, M0BG_PAIR_REFUSED, "Split pair allocation failed");
        else
            m0bGuardFallback(runner, M0BG_NO_PAIR, "no held target pair");
        return M0BGS_NO_PAIR;
    }
    return *scene;
}

// This frame, before the real beginFrame: whether it is one, and the draw path's targets on or off.
M0B_CODE void CtrM0b_frameStart(Renderer* renderer) {
    m0bStepOff(); // a frame whose room draw never came (CtrM0b_leave takes it off at the room draw)
    if (m0bStepKeep.age != M0B_STEPKEEP_NONE) m0bStepKeep.age++; // the kept Bottom panel answers this frame's Step only (age 1)
    m0bKeepAt(renderer, false, false);                // and its texture goes once the scene is not admitted
    M0bDp* p = &m0bDp;
    p->guarded = p->guardReady = p->on = p->frame = p->drawn = false;
    m0bGuardRoute = M0BG_NONE;
    M0B_PT_BOOT(); // the -pt default, at the first frame
    if (m0bMode == 0) { // the composer is off: a battle with Split chosen is said at the frame's end (m0bUnsplitSay)
        m0bUnsplitDue = true;
        return;
    }
    m0bRouteMade();
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    m0bGuardRoom(runner);
    int32_t room = runner != nullptr ? runner->currentRoomIndex : -1;
    if (room + 1 != m0bUnsplitSaidRoom1) m0bUnsplitSaidRoom1 = 0;
    bool want = false;
    const BsState* st = &bsState;
    int32_t group = -1;
    if (m0bDpDoor(renderer, runner)) {
        const Bs* entry = room != st->battleRoom ? m0bEntryBs(room) : nullptr;
        group = room == st->battleRoom ? bsGroup10(runner) : entry != nullptr ? entry->group : BS_ROOM_SCENE;
        want = group == BS_ROOM_SCENE || group >= 0;
        // The door takes it, but the draw path asks only with the adapter's state and a pack (m0bViews returns before
        // m0bAdmit otherwise): until both are there m0bUnsplitSay decides at the frame's end, and says the battle the
        // draw path will not. The frame that entered the room is left to this one's door.
        const M0b* ms = m0bState;
        if ((ms == nullptr || ms->decl == nullptr) && (m0bMode == M0B_PLACED || (m0bMode == 1 && m0bBackendAsked == 2)))
            m0bUnsplitDue = true;
    } else if (m0bMode == M0B_PLACED || (m0bMode == 1 && m0bBackendAsked == 2)) {
        m0bUnsplitDue = true; // the same frames where the draw path cannot take them: said at the frame's end, once a battle
    }
    uint8_t guardScene = group >= 0 ? m0bGuardScene(runner, group) : M0BGS_ABSENT;
    int32_t guardedGroup = group;
    if (guardScene == M0BGS_ABSENT) {
        guardedGroup = BS_ROOM_SCENE;
        guardScene = m0bGuardScene(runner, guardedGroup);
    }
    bool guard = guardScene == M0BGS_DECLARED;
    if (guardScene != M0BGS_ABSENT) {
        want = m0bUnsplitDue = false;
        if (!guard) m0bGuardRoute = M0BG_FALLBACK;
    }
#ifdef COMPOSE_ASR_STAR
    if (CtrM0b_asrWatch && !asrInBattle(room, group, want)) m0bAsrScope(m0bState, false);
#endif
    if (want && (p->room != room || p->group != group || p->ended)) {
        if (p->room >= 0 && m0bDpCounted(p)) m0bDpEnd(p, "a new battle in the room");
        bool asked = p->asked;
        memset(p, 0, sizeof(*p)); // a new battle: its own counts and lines
        p->asked = asked;
        p->room = (int16_t) room;
        p->group = (int16_t) group;
    }
    if (want && p->done && p->doneTouch != m0bTouch()) p->done = false; // the stylus changed: admitted again at the Draw
    if (!want) {
        if (p->asked) {
            p->asked = false;
            CtrDrawpath_frameStart(renderer, false);
            m0bDpEnd(p, "the bottom screen is the player's again");
        }
        // A room the draw path's door took stays its own until the room changes (a refused room-only scene stays
        // refused); a guarded frame outside the battle room is admitted afresh each frame, as before the room-only door.
        if (p->room != room || (guard && room != st->battleRoom)) p->room = p->group = -1, p->done = false;
        bool ready = CtrDrawpath_guardPrepare != nullptr && CtrDrawpath_guardPrepare(renderer, guard, false);
        if (guard) {
            p->guarded = p->frame = true;
            p->guardReady = ready; // this frame's preparation, whatever the last present claimed (CtrM0b_bottomShown)
            p->renderer = renderer;
            p->room = (int16_t) runner->currentRoomIndex;
            p->group = (int16_t) guardedGroup;
        }
        return;
    }
    if (CtrDrawpath_guardPrepare != nullptr) CtrDrawpath_guardPrepare(renderer, false, false);
    p->renderer = renderer;
    if (m0bMode == 1) { // the census: nothing drawn, no target
        p->frame = true;
        return;
    }
    p->on = CtrDrawpath_frameStart(renderer, true);
    p->asked = true;
    if (!p->on && p->noTargets++ == 0)
        logInfo("m0bq: room %d group %d game frame %d: the draw path makes no targets for an unsplit frame (CtrDrawpath_frameStart): "
                "the frame is Original (game frame %d; M0B_UNSPLIT_NO_TARGETS)\n", (int) p->room, (int) p->group, (int) runner->frameCount,
                (int) runner->frameCount);
}

// After the real beginFrame.
M0B_CODE void CtrM0b_frameBegun(Renderer* renderer) {
    M0bDp* p = &m0bDp;
    if (!p->on) return;
    p->frame = CtrDrawpath_frameBegun(renderer);
    m0bStepOn(renderer, p->frame); // a frame the draw path did not begin too: its Step-time read is refused, and said
    if (!p->frame && p->notBegun++ == 0)
        logInfo("m0bq: room %d group %d game frame %d: the half view changed in beginFrame (CtrDrawpath_frameBegun): the frame is Original (game frame %d; M0B_UNSPLIT_HALF_VIEW)\n",
                (int) p->room, (int) p->group, renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1,
                renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1);
}

// A Draw the door's frame declines before the composer is asked: said once a battle as an untaken one.
static M0B_CODE void m0bDpDeclined(M0bDp* p, const char* why, uint32_t reason) {
    if (p->taken || p->untaken || m0bMode != M0B_PLACED) return;
    p->untaken = true;
    m0bUntakenSay(p->room, p->group == BS_ROOM_SCENE ? -1 : p->group, why, COMPOSE_ROUTE_EXISTING, reason);
}

// The room draw's start on such a frame (from CtrM0b_leave, the unsplit path's hook): the stand-in's view as the
// split's (__wrap_Runner_drawViews), in bsState.bs, and the views' entry; on an entry's frame, the entry's own Bs with
// its view made the same way and its place as the entry set it. True: the room draw is the adapter's.
static M0B_CODE bool m0bDpViews(void) {
    M0bDp* p = &m0bDp;
    Renderer* renderer = p->renderer;
    p->kept = nullptr;
    if (!p->frame || renderer == nullptr || renderer->vtable == nullptr) return false;
    Runner* runner = renderer->runner;
    if (runner == nullptr || runner->dataWin == nullptr) return false;
    Bs* kept = m0bEntryBs(runner->currentRoomIndex);
    // The installed state is checked after the room: a Step out of an admitted entry or room-scene room leaves that
    // room's Bs up, which is no kept state of the new room, and that frame is the room-left notice's.
    // The group at the Draw, not the one at the frame's start: a Step that names a new group (G255 to G256 in the same
    // room) has its own Draw composed under the new group, as the recorder has it (the same-room handoff: the
    // outgoing group's END and PRESS were taken at the Step link, under its admission). A
    // group that is not such a frame's is Original here (the targets made at the start present it as Original), and
    // the next frame's start sees it as it is. A group the Step left is a new battle: its own counts and its own
    // refusal latch.
    if (p->guarded && (runner->pendingRoom >= 0 || runner->currentRoomIndex != p->room)) {
        m0bGuardFallback(runner, M0BG_ROOM_CHANGE, "the room changed before Draw");
        m0bGuardRoute = M0BG_FALLBACK;
        return false;
    }
    int32_t room = runner->currentRoomIndex;
    if (room != p->room) {
        if (!p->roomLeft && m0bMode == M0B_PLACED) {
            p->roomLeft = true;
            // The next room can own Split in the composer pack. The old targets cannot serve its Draw and its own
            // are not made yet, so a declared Split destination is unexpected.
            int32_t group = bsGroup10(runner);
            bool split;
            if (room != bsState.battleRoom) {
                split = group == BS_ROOM_SCENE || m0bRoomReason(room) == COMPOSE_OK;
            } else {
                M0b* m = m0bGet();
                if (m != nullptr && !m->packTried) m0bOpen(m);
                split = m != nullptr && m0bPackReason(m, room, group) == COMPOSE_OK;
            }
            logInfo("m0bq: room %d group %d: the Step entered room %d after the draw path made targets: "
                    "Original is shown, class %s (game frame %d; M0B_UNSPLIT_ROOM_LEFT)\n", (int) p->room,
                    p->group == BS_ROOM_SCENE ? -1 : (int) p->group, (int) room, split ? "unexpected" : "expected",
                    (int) runner->frameCount);
        }
        return false;
    }
    if (bsState.bs != kept) { // another Split state is up in the door's room (a moved fight's entry): not this door's
        m0bDpDeclined(p, "another Split state is installed in the room", COMPOSE_REFUSE_LOAN);
        return false;
    }
    int32_t group = p->group == BS_ROOM_SCENE ? BS_ROOM_SCENE : bsGroup10(runner);
    if (group != p->group) {
        if (p->guarded) {
            uint8_t scene = m0bGuardScene(runner, group);
            if (scene != M0BGS_DECLARED) {
                if (scene == M0BGS_ABSENT) m0bGuardFallback(runner, M0BG_GROUP_CHANGE, "the new group has no guarded admission");
                m0bGuardRoute = M0BG_FALLBACK;
                return false;
            }
        } else if (0 > group) return false;
        logInfo("m0bq: room %d game frame %d: the Step named group %d after group %d: this Draw is the new group's\n", (int) p->room,
                (int) runner->frameCount, (int) group, (int) p->group);
        if (m0bDpCounted(p)) m0bDpEnd(p, "the Step named another group");
        p->group = (int16_t) group;
        p->done = p->said = p->taken = p->untaken = p->roomLeft = false;
        p->frames = p->faults = p->notBegun = p->noTargets = 0;
    } else if (p->done) {
        return false; // the rest of a refused or ended battle: Original (its targets present it so)
    }
    Bs* bs = kept != nullptr ? kept : m0bPlainBs(runner, p->group, CTR_BATTLE_LAYOUT_A);
    if (bs == nullptr) {
        if (p->guarded) {
            m0bGuardRoute = M0BG_FALLBACK;
            m0bGuardFallback(runner, M0BG_ALLOC, "could not allocate the Draw state");
        } else {
            m0bDpDeclined(p, "no memory for the Draw's stand-in state", COMPOSE_REFUSE_MEMORY);
        }
        return false;
    }
    p->kept = kept;
    bs->renderer = renderer;
    // The renderer's table, or the one under the recorder (z_battlesplit.c, CTRPORT_M0REC); what the adapter leaves goes
    // the game's own way.
    bs->inner = BS_BELOW(renderer);
    bs->outer = *bs->inner;
    if (kept == nullptr) {
        bs->place.bandRows = 240; // no place: the pieces hold it (the draw path presents each panel unmoved)
        bs->place.topDy = bs->place.bottomDy = 0;
    }
    // The frame's view, as the legacy route's drawViews made it for its split (the entry's: the band and lift its place
    // holds; the stand-in's: band 240, no lift).
    bs->lastInst = nullptr;
    bs->lastObject = -1;
    bs->layer = BS_TOP;
    bs->switches = 0;
    GMLCamera* camera = Runner_getCameraForView(runner, 0);
    float perPx = camera != nullptr && 0 < camera->viewWidth ? (float) camera->viewWidth / 320.0f : 2.0f;
    bs->viewLeft = camera != nullptr ? camera->viewX : 0.0f;
    bs->viewTop = camera != nullptr ? camera->viewY : 0.0f;
    bs->viewRight = bs->viewLeft + perPx * 320.0f;
    bs->viewBottom = bs->viewTop + perPx * 240.0f;
    bs->splitY = bs->viewTop + perPx * (float) BS_BAND_STANDARD;
    bs->bandY = bs->viewTop + perPx * (float) bs->place.bandRows;
    bs->hideY = bs->viewTop + (bs->layout == CTR_BATTLE_LAYOUT_A && 0 > bs->place.bottomDy ? perPx * (float) -bs->place.bottomDy : 0.0f);
    if (!p->guarded && !p->said) {
        p->said = true;
        const char* by = m0bMode == 1 ? "are counted by the census of" : "are drawn from the pieces by";
        logInfo("m0bq: room %d group %d game frame %d: not split on this tree: the game's own frames %s backend 2, with no route beside it\n",
                (int) bs->room, (int) bs->group, (int) runner->frameCount, by);
    }
    bsState.bs = bs;
    BS_FRONT(renderer, &bs->outer);
    // Keep the original view call chain. A separate call to m0bViews changes GCC's emission order for this object's BSS.
    if (p->guarded) m0bGuardRoute = M0BG_SAMPLE;
    CtrM0b_views(bs, runner);
    p->drawing = true;
    if (p->guarded && m0bGuardRoute != M0BG_COMPOSED) {
        if (m0bGuardRoute == M0BG_SAMPLE) {
            m0bGuardRoute = M0BG_FALLBACK;
            m0bGuardFallback(runner, M0BG_REFUSAL, "composer refused the admission or frame");
        }
        BS_BACK(renderer, &bs->outer, bs->inner);
        bsState.bs = p->kept;
        bs->frames++;
        return true; // preserve the guard's admission while the unwrapped draw runs
    }
    return true;
}

// A battle the draw path's door took whose admission is refused (or whose interval ended) before backend 2 drew a
// frame of it: nothing takes it, said once a battle (M0B_UNSPLIT_UNTAKEN), after its M0B_ADMIT_EXISTING line. A
// refusal after a drawn frame is the interval's end, which has its own lines; the census (mode 1) takes no battle.
static M0B_CODE void m0bDpUntaken(M0bDp* p, const M0b* m) {
    if (p->taken || p->untaken || m0bMode != M0B_PLACED) return;
    p->untaken = true;
    m0bUntakenSay(p->room, p->group == BS_ROOM_SCENE ? -1 : p->group,
                  m->admission.route == COMPOSE_ROUTE_COMPOSED ? "the adapter's refusal of a composed interval, or its end"
                                                                : "the composer's answer, on the draw path",
                  m->admission.route, m->admission.reason);
}

// The room draw's end on such a frame: the frame's end of drawing, the renderer's table and bsState.bs as they were.
M0B_CODE void CtrM0b_left(void) {
    M0bDp* p = &m0bDp;
    if (!p->drawing) {
        m0bTouchDone(nullptr);
        return;
    }
    p->drawing = false;
    if (p->guarded && m0bGuardRoute != M0BG_COMPOSED) {
        m0bTouchDone(nullptr);
        CtrM0b_done(); // include the unwrapped Draw in the PMU row and dual frame count
        return;
    }
    Bs* bs = bsState.bs;
    M0b* m = m0bState;
    if (bs == nullptr) {
        m0bTouchDone(nullptr);
        return;
    }
    BS_BACK(bs->renderer, &bs->outer, bs->inner);
    p->drawn = m != nullptr && m->live && m->composed && m0bMode == M0B_PLACED && m->backend != nullptr && m->backend != &m0bBackend1;
    p->taken = p->taken || p->drawn;
    m0bTouchDone(m);
    CtrM0b_done();
    bsState.bs = p->kept;
    bs->frames++;
    p->frames++;
    // Refused, or its interval ended: Original from the next frame, while the group is this one. Only a verdict on
    // the battle drawn here counts: the state of one before it (another group's) does not end this one.
    if (!p->guarded && m != nullptr && m->asked && !m->admitted && m->battle.room == p->room && m->battle.group == p->group) {
        p->done = true;
        p->doneTouch = (int8_t) m0bTouch(); // the applied stylus it was refused with (m->touch: no input runs since the Draw)
        m0bDpUntaken(p, m);
    }
}

// The run's exit inside a frame the door began (__wrap_CtrAptTrace_stop, an error screen's: in the frame's Step, inside
// the views' entry, during its room draw). No room draw, end or present of the frame comes after it, so the frame ends
// here and the exit's leave finds no frame to open (m0bDpViews). Only the door's own table comes off, through the
// recorder's underlay while it records (BS_FRONT_IS, BS_BACK: never a table put in front of it), and bsState.bs is the
// entry's own Bs again, or none, as at CtrM0b_left. No Draw's end is taken (CtrM0b_done): the frame was never drawn
// whole. A stop that comes again, or one between frames (main's exit), finds no frame and reads nothing.
static M0B_CODE void m0bDpStop(void) {
    M0bDp* p = &m0bDp;
    if (!p->frame && !p->drawing) return;
    bool drawing = p->drawing;
    p->frame = p->drawing = false;
    Bs* bs = bsState.bs;
    bool up = bs != nullptr && bs->renderer != nullptr && BS_FRONT_IS(bs->renderer, &bs->outer);
    if (up) BS_BACK(bs->renderer, &bs->outer, bs->inner);
    if (up || drawing) bsState.bs = p->kept;
}
#ifdef CTRPORT_PLAY_ADMISSION
// The engine's entry boundary (play_change.h): retire the adapter's battle after its flight ends. Main changes
// rooms after Draw and before endFrame; that skipped present must still consume the draw path's completed frame.
// Leave without opening another Draw, then let the next entry make its own stand-in and door record.
M0B_CODE void CtrPlay_entryEnding(Runner* runner) {
    (void) runner;
    m0bStopping = true;
    CtrM0b_leave();
    m0bStopping = false;
    if (m0bPlain != nullptr) m0bPlain->frames = 0;
    m0bDp.ended = true;
}
#endif

#ifdef CTRPORT_PLAY_ADMISSION
// After the room draw (__wrap_Runner_drawViews): an admitted flight's frame that backend 2 did not draw whole is a
// fallback (Original on the screens), said by the play change's counter.
static M0B_CODE void m0bFlightDrawDone(Runner* runner) {
    if (CtrPlay_flight(runner) == nullptr || m0bDp.drawn) return;
    const M0b* m = m0bState;
    const char* why = m != nullptr && m->flightDrawWhy != nullptr ? m->flightDrawWhy : "compositor unavailable";
    CtrPlay_flightDrawFallback(runner, "room draw", why, false);
}
#endif

// In place of the route's present on such a frame (inside the frame). A frame backend 2 drew whole is the draw path's
// to present; any other is presented as Original, and a composed one that is not drawn whole is a fault.
M0B_CODE void CtrM0b_present(Renderer* renderer) {
    M0bDp* p = &m0bDp;
    if (m0bUnsplitDue) {
        m0bUnsplitDue = false;
        m0bUnsplitSay(renderer);
    }
    Runner* runner = renderer->runner;
    bool claimed = false;
    if (p->guarded && CtrM0b_guardOwnsBottom()) {
        bool touchWhole = m0bGuardRoute == M0BG_TOUCH;
        claimed = (touchWhole || p->drawn) && CtrDrawpath_guardPresent(renderer, touchWhole);
        if (!claimed) m0bGuardFallback(runner, M0BG_PRESENT, "the admitted Draw could not present the bottom");
        else if (touchWhole) m0bGuardFallback(runner, M0BG_TOUCH_FIRST, "touch_whole has precedence");
    }
    if (p->guardShown != claimed) {
        logInfo("m0bq: room %d game frame %d: guard %s the bottom\n",
                renderer->runner != nullptr ? (int) renderer->runner->currentRoomIndex : -1,
                renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1,
                claimed ? "claimed" : "released");
        if (!claimed && m0bGuardRoute != M0BG_FALLBACK && (!p->guarded || m0bGuardRoute == M0BG_ORDINARY))
            m0bGuardFallback(runner, M0BG_RELEASE, "the guard released the bottom");
        p->guardShown = claimed;
    }
    if (CtrDrawpath_guardOrdinary != nullptr && !claimed) CtrDrawpath_guardOrdinary(renderer);
    if (p->guarded) {
        CtrM0b_presented(claimed && p->drawn);
        p->frame = false;
        return;
    }
    if (!p->frame || m0bMode != M0B_PLACED) return;
    p->frame = false;
    bool whole = CtrDrawpath_present(renderer);
    m0bKeepAt(renderer, true, whole && p->drawn); // before the next frame's begin clears the layer
    CtrM0b_presented(whole && p->drawn);
    if (!whole && p->drawn) {
        p->faults++;
        logInfo("m0bq: room %d group %d game frame %d: an unsplit frame backend 2 did not draw whole: presented as Original (fault %u) (game frame %d; M0B_UNSPLIT_NOT_WHOLE)\n",
                (int) p->room, (int) p->group, renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1, (unsigned) p->faults,
                renderer->runner != nullptr ? (int) renderer->runner->frameCount : -1);
    }
}
#if defined(ENABLE_WAD16) && defined(__3DS__)
// floweyentry's M0B_ENTRY_UNARMED (z_battlesplit.c's m0bArmsTut, once a run: it latches m0bArmSaid first), said
// inside T1's walk so a release build writes its code and arguments, never the text. Its code is the tutorial's late
// code, and in the release form its kinds string is the tutorial's late constant (not this file's .rodata, whose
// layout is pinned). The one report is never quieted (m0bLogQuiet), as z_battlesplit.c's own call was not: here
// logInfo is T1's call without the quiet gate, or the platform's own; both restored after the function.
#define M0B_TUT_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_floweyentry"))) // (BS_TUT_CODE's)
#pragma push_macro("logInfo")
#undef logInfo
#ifdef CTRPORT_M0B_T1
#define logInfo(format, ...) ctrT1Say(CTR_T1_INFO, "T1 " __FILE_NAME__, __LINE__, ({ static const char ctrT1Kinds_[] __attribute__((section(".rodata_floweyentry_in_text"))) = { __VA_OPT__(CTR_T1_ARGS(CTR_T1_KIND, __VA_ARGS__)) 0 }; ctrT1Kinds_; }) __VA_OPT__(CTR_T1_ARGS(CTR_T1_VALUE, __VA_ARGS__)))
#endif
static M0B_TUT_CODE
void m0bTutSay(int32_t room, int32_t group, int32_t dest, int32_t route, int32_t reason, uint32_t detail,
               const char* why, const char* cls) {
    logInfo("m0bq: room %d group %d: the entry is not armed, its battle (room %d) would not compose: route %d reason %d "
            "detail %u%s, class %s: the entry is Original as its battle is (game frame %d; M0B_ENTRY_UNARMED)\n",
            (int) room, (int) group, (int) dest, (int) route, (int) reason, (unsigned) detail, why, cls,
            (int) m0bGameFrame());
}
#undef logInfo
#pragma pop_macro("logInfo")
#undef M0B_TUT_CODE
#endif
// phaselate: a composed phase's deadline that came inside its chain (COMPOSE_LATCH_LATE, compose.h) is said on
// the console, unexpected, once an episode: at the frame end whose latch has it where the latch that frame was made from
// has not (the bit holds until the machine is unarmed at rest; a later episode says its own line). A FIGHT turn
// with no flash of the swipe generator's own, alone, lit before the attack: fight_flash_missed takes the box back up
// with the body whole on Top, no cut. Only a frame end carries a latch (m->latch = next), so a frame that is never ended
// (a stage's last, a whole or refused frame) says nothing, and a followed stage's first frame, made from the zero latch
// its admission left, says its own. The hold arm's trials and the probes arm keep Compose_endFrame. The normal path
// reads the bit before and after; the game frame and the line come only with the edge. Its code and constants are its
// own (.text_phaselate, .rodata_phaselate; T1's kinds and file string too), no statics: `m` is the frame's container.
// Here, before the T1 macros end, its line is a T1 call.
#define M0B_PL_RO __attribute__((section(".rodata_phaselate")))
int32_t m0bPlGameFrame(void) __asm__("m0bGameFrame"); // (an existing static by its assembler name: no new edge)
#ifdef CTR_T1_LOG_H
static const char m0bPlT1File[] M0B_PL_RO = "T1 " __FILE_NAME__;
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO M0B_PL_RO
#define CTR_T1_FILE m0bPlT1File
#endif
static __attribute__((used, noipa, section(".text_phaselate")))
uint32_t m0bPhaseLateEnd(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next) {
    const M0b* m = (const M0b*) (const void*) ((const char*) frame - offsetof(M0b, frame));
    bool was = (m->latch.flags & COMPOSE_LATCH_LATE) != 0;
    uint32_t hold = Compose_endFrame(frame, probes, next);
    if (!was && (next->flags & COMPOSE_LATCH_LATE) != 0)
        logWarn("FALLBACK M0B_PHASE_LATE first at frame %d (room %d group %d, unexpected: phase %u's deadline came inside "
                "its chain: its way back, not its look)\n", (int) m0bPlGameFrame(), (int) m->battle.room,
                (int) m->battle.group, (unsigned) next->phase);
    return hold;
}
__asm__(".set CtrM0b_phaseLateEnd, m0bPhaseLateEnd");
#ifdef CTR_T1_LOG_H
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO
#define CTR_T1_FILE ("T1 " __FILE_NAME__)
#endif
#undef M0B_PL_RO
#ifdef CTRPORT_M0B_T1
#undef logInfo // (T1's, at this file's head: z_battlesplit.c's lines after its include keep their text)
#undef logWarn
#undef logError
#endif
#ifdef CTRPORT_PLAY_ADMISSION
#undef logInfo // (m0bLogQuiet's, at this file's head)
#endif

#if defined(ENABLE_WAD16) && defined(CTRPORT_DRAWPATH) && defined(CTRPORT_TWOCAM)
#include "compose/compose_cull.h"

// Only accept pieces for which the enclosure and either actual box can use the same integral viewport move.
// Don't let a whole-view projection, side-column handling, or a piece at the visible edge choose from the enclosure.
static __attribute__((noipa, section(".text_omegafall"))) bool m0bRepeatCorner(const CtrPlacePiece* p, const float* ink, const float boxes[2][4]) {
    int32_t ox = p->panel == CTR_PLACE_TOP ? 40 : 0;
    if (p->op != CTR_PLACE_TRANSLATE || p->panel > CTR_PLACE_BOTTOM || p->group || p->alpha != 255 ||
        p->m[0] != 1.0f || p->m[1] != 0.0f || p->m[2] != 0.0f || p->m[3] != 1.0f ||
        p->clip[0] < ox || p->clip[2] > ox + 320 || p->clip[1] < 0 || p->clip[3] > 240) return false;
    for (uint32_t i = 0; i < 2; ++i) {
        float shift = p->m[4 + i];
        if (!(shift >= -4096.0f && shift <= 4096.0f) || shift != (float)(int32_t)shift) return false;
        float lo = (float)p->clip[i], hi = (float)p->clip[i + 2];
        float vhi = shift + (i == 0 ? 320.0f : 240.0f);
        if ((shift > lo && !(ink[i] + shift >= shift)) || (hi > vhi && !(vhi >= ink[i + 2] + shift))) return false;
        if (lo < shift) lo = shift;
        if (hi > vhi) hi = vhi;
        for (uint32_t j = 0; j < 2; ++j) {
            float left = boxes[j][i] + shift, right = boxes[j][i + 2] + shift;
            if (!((right < hi ? right : hi) - (left > lo ? left : lo) > 1.0f)) return false;
        }
    }
    return true;
}

static __attribute__((noipa, section(".text_omegafall"))) bool m0bRepeatPlan(
    M0b* m, Renderer* renderer, M0bDraw* d, const ComposeOperands* op, const M0bSprite* spr, float bounds[4], float ink[4]) {
    // An early cold-function reference would reorder these existing .bss locals under ARM section anchors.
    // Use their assembler names here so only the existing replay code determines their placement.
#if defined(__arm__)
    extern __typeof__(m0bRetainNow) repeatRetainNow __asm__("m0bRetainNow");
    extern __typeof__(m0bLingerNow) repeatLingerNow __asm__("m0bLingerNow");
#else
    const __typeof__(m0bRetainNow) repeatRetainNow = m0bRetainNow;
    const __typeof__(m0bLingerNow) repeatLingerNow = m0bLingerNow;
#endif
    M0bPend* p = &m0bPend;
    const ComposeFrame* f = &m->frame;
    const VMContext* vm = renderer->runner->vmContext;
    int32_t sub = vm->currentEventSubtype;
    if (m0bMode != M0B_PLACED || m->backend != &CtrPlace_emitter || m->refused || m->readCoverLive ||
        repeatRetainNow != nullptr || repeatLingerNow != nullptr || m0bFastArmed || m0bFakeGroup || d->exc ||
        vm->currentEventType != EVENT_DRAW || sub == 64 || sub == 74 || sub == 75 || d->call != COMPOSE_CALL_SPRITE ||
        spr->whole != 1 || m0bPendTaken == 0 || p->of != m0bPendTaken || p->item != spr->tpag || p->part ||
        !(f->cx > 0.0f && f->cy > 0.0f && f->icy > 0.0f)) return false;
    float pc[2][4], room[2][4], enclosure[4];
    if (!CtrRenderer_m0bRepeatBoxes(renderer, p->item, p->ask, pc)) return false;
    for (uint32_t i = 0; i < 4; ++i) {
        float view = (i & 1u) ? f->viewY : f->viewX, scale = (i & 1u) ? f->cy : f->cx;
        for (uint32_t j = 0; j < 2; ++j) room[j][i] = view + pc[j][i] * scale;
        ink[i] = ((i < 2) == (room[0][i] <= room[1][i])) ? room[0][i] : room[1][i];
        enclosure[i] = (ink[i] - view) / scale;
        // m0bPlaceWay converts its ink input back to PC pixels; reject an enclosure rounded inward.
        for (uint32_t j = 0; j < 2; ++j)
            if (i < 2 ? enclosure[i] > pc[j][i] : enclosure[i] < pc[j][i]) return false;
    }
    ComposeSite site = { .object = d->object, .event = COMPOSE_EVENT_DRAW, .call = COMPOSE_CALL_SPRITE,
                         .asset = m0bSpriteOf(m, spr->tpag) };
    ComposeTarget target = { COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0 };
    ComposeResolved agree = { .writes = d->res.writes, .sequence = d->res.sequence };
    if (!Compose_repeatAgreement(f, &site, d->instance, op, &target, &m->cls, room[0], room[1], &agree)) return false;
    // Only this resolver can replace the ink geometry; an unrelated extend in the interval doesn't affect it.
    if (m->extendAny && m0bRuleExtends(m->extends, agree.resolver)) return false;
    const float rows[2] = { (room[0][1] - f->viewY) * f->icy, (room[0][3] - f->viewY) * f->icy };
    for (uint32_t k = 0; k < agree.count; ++k) {
        const ComposePiece* piece = &agree.pieces[k];
        CtrPlacePiece p;
        if ((piece->flags & COMPOSE_PIECE_REPEAT) == 0) {
            m0bRulePiece(piece, &p);
            if (!m0bRepeatCorner(&p, enclosure, pc)) return false;
            continue;
        }
        ComposeRepeatCopy copies[COMPOSE_REPEAT_MOST];
        uint32_t n = Compose_repeatCopies(f, piece, rows, copies);
        for (uint32_t j = 0; j < n; ++j)
            if (!m0bRuleRepeatCopy(piece, &copies[j], &p) || !m0bRepeatCorner(&p, enclosure, pc)) return false;
    }
    memcpy(bounds, room[0], sizeof(room[0]));
    d->res = agree;
    if (agree.pieces == agree.own) d->res.pieces = d->res.own;
    d->mask = (uint8_t)m0bRuleMask(&d->res);
    d->why = (uint8_t)m0bRuleCompose(&m->place, d->layers, d->moved != 0, &d->res, d->inkBottom, m->view[3]);
    return true;
}

static __attribute__((noinline, section(".text_omegafall"))) uint32_t m0bPlaceWayWithRepeat(
    M0b* m, const Renderer* renderer, M0bDraw* d, const ComposeOperands* op, const M0bSprite* spr,
    const M0bText* txt, bool outside, bool plain, bool primitive, uint32_t inkKind, const float* inkBox) {
    if (__builtin_expect(d->res.writes == (COMPOSE_WRITE_REFUSED | COMPOSE_WRITE_LOST | COMPOSE_WRITE_REPEATS), 0) &&
        !outside && plain && !primitive && inkKind == COMPOSE_BOUNDS_UNKNOWN) {
        ComposeOperands repeat = *op;
        float ink[4];
        if (m0bRepeatPlan(m, (Renderer*)renderer, d, op, spr, repeat.bounds, ink)) {
            // Only m0bPlaceWay sees these rows: it enumerates the agreed copies and uses the enclosure for backend
            // placement. The composer operand and the renderer's real ink were never replaced.
            repeat.boundsKind = COMPOSE_BOUNDS_ACTUAL;
            uint32_t way = m0bPlaceWay(m, renderer, d, &repeat, spr, txt, outside, plain, primitive, COMPOSE_BOUNDS_ACTUAL, ink);
            if (way == M0B_PIECES) {
                memcpy(m0bInkUnion, d->pc, sizeof(m0bInkUnion));
                m0bInkCheck = m0bPendTaken;
                m->inkBounded++;
            }
            return way;
        }
    }
    return m0bPlaceWay(m, renderer, d, op, spr, txt, outside, plain, primitive, inkKind, inkBox);
}
#endif

#ifdef CTRPORT_SHOPCENTRE
// shoptaken: the centred shop presented this frame's Split (CtrShopCentre_endTaken, ctr_shopcentre.inc, between
// its own end and the chain's), so the room's legacy scene is taken and this frame end's unsplit report, set due at the
// frame's start, is not due. Its once-a-room memory is left alone: a later frame the shop does not present still says.
__attribute__((noinline, noipa, section(".text_shoptaken"))) void CtrM0b_splitTaken(void) {
    m0bUnsplitDue = false;
}
#endif

#ifdef CTRPORT_ASG_ROLL
static __attribute__((used, noipa, section(".text_asgroll"))) void m0bAsgStep(Runner* runner) {
    // The existing Step has resolved the real Split state, including a stand-in before the first Draw.
    const M0bBattle* battle = &m0bPlayFight.battle;
    const M0bDp* p = &m0bDp;
    bool placed = m0bMode == M0B_PLACED && battle->layout == CTR_BATTLE_LAYOUT_A &&
                  battle->room == bsState.battleRoom && battle->room == runner->currentRoomIndex &&
                  p->on && p->frame && !p->done && p->renderer == runner->renderer &&
                  p->room == battle->room && p->group == battle->group;
    bool g100 = placed && battle->group == 100;
    if (g100 || (asgRoll.owner == runner && asgRoll.enabled))
        AsgDrops_setSplit(runner, g100 && m0bBattleSplits(runner->renderer, battle->group));
    // Retire the previous Step's pick even when no Draw ran between them.
    if (asgRoll.owner == runner && asgRoll.turn != 0) AsgRoll_afterStep(runner);
    // Unlike the entry trial, the live admission knows whether the scene can use the sun choice it asks us to make.
    bool kk = (battle->group == 60 || battle->group == 68) && m0bPlayFight.composed && m0bState->kkOrbSun;
    KkOrb_step(runner, kk);
    Battletouch_step(runner);
}
__asm__(".set CtrAsgRoll_step, m0bAsgStep");
#endif
#include "ctr_m0b_gate.inc" // So Sorry's attack gate word, in its own late section: last, so no line here moves

#if defined(ENABLE_WAD16) && defined(__3DS__)
// Runner_drawViews clears the application image with the room's opaque background before any actor draw. The
// draw path's Bottom clear is black, not that colour. For Omega's single image, emit the same colour into the
// composed clear's Bottom rectangle before its first actor. A refused emission uses the normal draw fallback.
static __attribute__((noinline, noipa, section(".text_omegatop")))
void m0bOmegaClear(Renderer* renderer, M0bDraw* draw, uint32_t color) {
    M0b* m = m0bState;
    const Room* room = renderer->runner->currentRoom;
    if (m0bMode != M0B_PLACED || m == nullptr || m->backend != &CtrPlace_emitter || m->refused ||
        !m->composed || m->frame.route != COMPOSE_ROUTE_COMPOSED || draw->res.status == COMPOSE_RESOLVED_PASS ||
        room == nullptr || room->name == nullptr || strcmp(room->name, bsOmRooms) != 0) return;
    for (uint32_t k = 0; draw->res.count > k; ++k) {
        if (draw->res.pieces[k].panel != CTR_PLACE_BOTTOM) continue;
        CtrPlaceDraw c = { .sequence = draw->res.sequence, .object = draw->object, .call = COMPOSE_CALL_RECT,
                           .pieces = 1, .once = 1, .alpha = 255 };
        CtrPlacePiece p;
        m0bRulePiece(&draw->res.pieces[k], &p);
        p.op = CTR_PLACE_FILL;
        p.fillColor = color & 0xFFFFFFu;
        p.fillAlpha = 1.0f;
        m->backend->beginDraw(renderer, &c);
        uint32_t got = m->backend->piece(renderer, &p);
        m->backend->endDraw(renderer);
        if (got != CTR_PLACE_DONE) {
            draw->refuse = got >= CTR_PLACE_NO_GROUP ? (uint8_t) got : CTR_PLACE_NO_OP;
            m0bRefuse(m, renderer, draw, draw->refuse, k);
        }
        return;
    }
}

#define OM_CODE __attribute__((noinline, optimize("Os"), section(".text_omegatop")))
static OM_CODE bool m0bBottomObserverAtStep(const ComposeFrame* frame, uint32_t i) {
    return Compose_observerAtStep(frame, i) &&
           (Compose_stepPossiblePanels(frame->interval) & (1u << CTR_PLACE_BOTTOM)) != 0;
}

static OM_CODE int32_t m0bOmegaStepCapture(Renderer* renderer, int32_t surface, int32_t x, int32_t y, int32_t w,
                                          int32_t h, bool removeback, bool smooth, int32_t xorig, int32_t yorig) {
    // Begin leaves the application image intact. The native copy reads those pixels, not a kept Bottom layer.
    const M0b* m = m0bState;
    if (m != nullptr && m->admitted && m->composed && m->battle.room == renderer->runner->currentRoomIndex &&
        Compose_stepPossiblePanels(m->frame.interval) == (1u << CTR_PLACE_TOP))
        return m0bStep.below->createSpriteFromSurface(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
    return m0bStepCapture(renderer, surface, x, y, w, h, removeback, smooth, xorig, yorig);
}

static OM_CODE void m0bOmegaClearScreen(Renderer* renderer, uint32_t color, float alpha) {
    m0bClear(renderer, color, alpha, true);
}

static OM_CODE void m0bOmegaFrame(M0b* m, RendererVtable* o, const Runner* runner) {
    m0bHeatFrame(m, o, runner);
    if (CtrOmega_topLease && m->battle.room == 294 && m->backend == &CtrPlace_emitter)
        o->clearScreen = m0bOmegaClearScreen;
}
#undef OM_CODE
#endif

// ---[ capanchor: the adapter's answers for the caption's create-at rows (ctr_m0b_cap.c) ]-----------------------------
// Appended after the file's last T1 log use, each in .text_capanchor and noipa as shoptaken's and asgroll's are, so no
// line, function or datum above moves. The two queries keep and write nothing: the declaration is the adapter's own
// (m0bOpen's, set once a pack: Compose_openPack's success and m0bRuleExtents's, else nullptr), and the site is
// m0bSite's, with its reader. CtrM0b_capTagged is the one write.
#include "ctr_m0b_cap.h"
__attribute__((noinline, noipa, section(".text_capanchor"))) const ComposeDeclaration* ComposePort_captionDeclaration(void) {
    const M0b* m = m0bState;
    return m != nullptr ? m->decl : nullptr;
}
__attribute__((noinline, noipa, section(".text_capanchor"))) bool CtrM0b_capSite(const VMContext* vm, ComposeEventSite* site) {
    return m0bSite(vm, site);
}
// An instance a create-at row has just tagged: the adapter is to hear every later instance_change, which asks it again by
// its creator alone (CtrM0b_instanceChanged: a changed instance is never the call's birth). In a pack with no creator
// pair m0bSites left `creates` off, so the runner never calls that hook. Turned on in the accepted state the hook reads
// (m->creates, which m0bHooks alone turns into CtrM0b_createOn), once a pack: every later m0bHooks keeps it, `scoped`
// stays the pairs' (an untagged create still asks nothing), and excursions read createOn as before.
__attribute__((noinline, noipa, section(".text_capanchor"))) void CtrM0b_capTagged(void) {
    M0b* m = m0bState;
    if (m == nullptr || m->decl == nullptr || m->creates) return;
    m->creates = true;
    m0bHooks(m);
}

#ifdef CTRPORT_ASG_ROLL
// hingetransit: CtrM0b_step's call after the play step, by the
// CtrM0b_stepRoute alias in place of CtrAsgRoll_step (a same-line edit, so no line, function or symbol above moves:
// CtrAsgRoll_step stays m0bAsgStep's alias): the Step's route stamped (CtrFlightEncounter.transitRoute,
// engine/src/play/hinge_transit.inc), then m0bAsgStep by its assembler name. The route is the Step's runner frame plus
// one, positive when the play step just left this Step on the composed interval (m0bPlayFight.composed, written only
// by m0bPlayStep's full path; a Step its early return ends has it false, the last full path having seen no Split). A
// held pass returns before both calls, so its stale stamp names an earlier frame. The adapter defines CTRPORT_ASG_ROLL
// with CTRPORT_PLAY_ADMISSION.
void htAsgStep(Runner* runner) __asm__("m0bAsgStep");
// stretch transit (play/shot_stretch.inc): on a composed Step of a fight whose rule is a stretch, its
// two_endpoint row's terms at the scene's rest from the admitted interval (Compose_twoRest: the pack, the scene's rest
// lift and the interval's hinge; no frame, latch or Draw) and the endpoint probes' objects, stamped for this Step. Any
// other Step leaves stretchRoute 0, and the play's Step moves nothing on a composed Step without it (a fault).
static __attribute__((noipa, section(".text_hingetransit"))) void m0bStretchTerms(Runner* runner, CtrFlightEncounter* flight) {
    flight->stretchRoute = 0;
    const CtrFlightTransit* t = flight->transit;
    const M0b* m = m0bState;
    if (!m0bPlayFight.composed || t == nullptr || t->stretch <= 0 || m == nullptr || m->admission.interval == nullptr) return;
    const ComposeInterval* iv = m->admission.interval;
    ComposeTwoRest rest;
    ComposeProbeSpec from, to;
    if (!Compose_twoRest(iv, (uint32_t)(t->stretch - 1), &rest) || !Compose_probeSpec(iv, rest.fromProbe, &from) ||
        !Compose_probeSpec(iv, rest.toProbe, &to) || from.kind != COMPOSE_PROBE_INSTANCE || to.kind != COMPOSE_PROBE_INSTANCE ||
        from.anchor != COMPOSE_ANCHOR_Y || to.anchor != COMPOSE_ANCHOR_Y)
        return;
    flight->stretchFrom = rest.sFrom;
    flight->stretchTo = rest.sTo;
    flight->stretchFromObject = from.object;
    flight->stretchToObject = to.object;
    flight->stretchHinge = rest.hinge;
    flight->stretchRoute = runner->frameCount + 1;
}
// yellow shots (play/shot_life.inc): streamRoute stamps this Step when the last composed frame's
// split is landed (lift 0, no ride: the box at PC's own rows on the Bottom, the Top the stream above it).
static __attribute__((used, noipa, section(".text_hingetransit"))) void m0bStepRoute(Runner* runner) {
    CtrFlightEncounter* flight = CtrPlay_flight(runner);
    if (flight) {
        flight->transitRoute = (m0bPlayFight.composed ? 1 : -1) * (runner->frameCount + 1);
        m0bStretchTerms(runner, flight);
        const M0b* m = m0bState;
        bool landed = m0bPlayFight.composed && m != nullptr && m->frame.status == COMPOSE_FRAME_OK &&
                      m->frame.route == COMPOSE_ROUTE_COMPOSED && m->frame.splitLift == 0 && m->frame.splitRide == 0;
        flight->streamRoute = landed ? runner->frameCount + 1 : 0;
    }
    htAsgStep(runner);
}
__asm__(".set CtrM0b_stepRoute, m0bStepRoute");
#endif

// ---[ Omega's warning rays and mouth beam go on past the hinge ]---------------------------------------------------
// The yellow, orange and red lines span the whole length of the screen. Beam and warning lines are drawn shapes, not
// lifetimes, so their extension changes only the draws.
// In 3DS Mode the Bottom continues Top's one game view past the hinge, so these two drawn shapes, which reach
// past the view's last row on PC, go on there. Look only: nothing is written but the draws, nothing collides, no
// instance lives longer. Appended after the file's last T1 log use, in the adapter's own text (.text_m0b, static and
// Os); m0bViews' last call (M0B_HEAT_FRAME, after Omega's own frame call, unchanged) or a camera frame's
// (M0B_CAM_FRAME) reaches it. For a frame Omega's Top lease composes:
//   - the vine preview's warning rays (obj_gigavine_preview_Draw_0: two draw_line_width, 600 room px from the preview
//     toward the SOUL), through the frame's line entry, which it wraps: the game's ray is drawn as the game draws it
//     (its operands, order and colour: Top's rows of it are the game's, bit for bit), then, for a ray whose far end is
//     past the view's last row, its continuation from that end along the same line to OFX_ROWS, the same width and
//     colour, which shows on the Bottom, cut by the panel's sides and last row as any draw;
//   - the mouth beam (obj_mouthbeam, no Draw event: its default upright draw of spr_mouthbeam, lower edge in the
//     hinge's rows): at the beam's own drawable in the draw pass, just before its draw, the frame's last texel row as a
//     part from the sprite's lower edge to OFX_ROWS, stretched, as a taller sprite of the same profile would show (none
//     when turned or flipped, ending inside the view, or already that long); placed by the item's target box as the
//     stock sprite is, sampled from its source. The frame's sprite entry stays the frame's own;
//   - the knife SOUL's lattice: the Bottom continuation draws a knife in the slot the ACT button takes on Top (a
//     drawn copy with no hitbox; Top is unchanged). At the ACT button's own drawable, it draws one knife in the
//     button's lattice point one wrap down (m0bOmegaFxSlotAt).
// All are drawn through the entries the frame installed (a Neon-X camera frame's recorded ones included), in the game's
// draw order: no draw of its own outside that order and nothing to flush.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#define OFX_CODE __attribute__((noinline, optimize("Os"), section(".text_m0b")))
#define OFX_ROWS 640.0f // PC rows from the view's top line: past every bottom panel row (240 + the most hinge, 160, + 240)

// The names, and an object's index + 1 by its name (-1: none), compared here byte by byte (no new library call
// in this object).
static const char m0bOmegaFxPreview[] = "obj_gigavine_preview";
static const char m0bOmegaFxBeam[] = "obj_mouthbeam";
static const char m0bOmegaFxKnife[] = "obj_6knife";
static const char m0bOmegaFxAct[] = "obj_6knife_act"; static const char m0bOmegaFxWord[] = "obj_6book_wordbullet";
static OFX_CODE int32_t m0bOmegaFxObject(const DataWin* dw, const char* name) {
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* s = dw->objt.objects[i].name;
        uint32_t k = 0;
        while (s != nullptr && s[k] == name[k] && name[k] != '\0') k++;
        if (s != nullptr && s[k] == name[k]) return (int32_t) i + 1;
    }
    return -1;
}

// Whether this draw is the object's own and still the composer's on the application image: a frame whose route has
// refused a draw (the existing route's from there on) or a draw to a surface gets the game's operands unchanged.
static OFX_CODE bool m0bOmegaFxIs(Renderer* renderer, int32_t object) {
    const Instance* inst = renderer->runner->vmContext->currentInstance;
    return object > 0 && inst != nullptr && inst->objectIndex == object - 1 && m0bState->refused == 0 && !m0bState->ofx.fell &&
           CtrRenderer_bsAppBound(renderer);
}

// The existing route's line entry while a ray's continuation is drawn: the continuation is the composer's alone, so
// one its route refuses (M0B_TODAY) or a camera frame falls in (m0bOmegaFxFell) draws nothing there.
static OFX_CODE void m0bOmegaFxNone(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    (void) renderer, (void) x1, (void) y1, (void) x2, (void) y2, (void) width, (void) color, (void) alpha;
}

static OFX_CODE void m0bOmegaFxLine(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    M0b* m = m0bState;
    // The game's ray first, its own draw unchanged. Then, for a ray that ends past the view's last row (not one that
    // ends inside it or rises) while the frame is still the composer's (that draw refused nothing), the continuation:
    // one more line of the same width and colour from the game's end, along the same line, to OFX_ROWS. It starts at
    // the very point the game's line ends, so the two quads share their end: a line's end corners are its end plus and
    // minus an offset that, on the half-resolution application image, is a whole texel square to the line's main axis
    // whatever its length (utLineOffset), the same for both. For a line no wider than one texel in the square native
    // view, even the largest diagonal snaps to one texel (sqrt(2) < 1.484375); the fallback half width (at least one
    // native texel total) is no larger either. Its continuation cannot reach Top when y2 is past the view, so do not
    // leave a gap even at hinge zero. For wider or non-square views, keep a conservative guard from Top's last
    // sample. Its route refusing the continuation, or a camera frame that falls in it, gets nothing drawn the
    // existing way (m0bOmegaFxNone); afterwards the entry the call found is put back only where the shim still is: a
    // table the call changed keeps its own.
    m->ofx.line(renderer, x1, y1, x2, y2, width, color, alpha);
    float cy = m->frame.cy, last = m->frame.viewY + 240.0f * cy, far = m->frame.viewY + OFX_ROWS * cy;
    if (!m0bOmegaFxIs(renderer, m->ofx.preview) || !(y2 > last) || !(y2 > y1) || !(far > y2)) return;
    float aw = 0.0f > width ? -width : width;
    float reach = aw <= cy && cy == m->frame.cx && cy >= 2.0f ? 0.5f * cy : aw > 2.0f * cy ? aw : 2.0f * cy;
    float top = last - 0.5f * cy + reach;
    float sx = x2, sy = y2;
    if (top > y2) sx = x2 + (x2 - x1) * ((top - y2) / (y2 - y1)), sy = top;
    float x3 = x2 + (x2 - x1) * ((far - y2) / (y2 - y1));
    if (!(x3 - x3 == 0.0f) || !(sx - sx == 0.0f) || !(far > sy)) return;
    m->ofx.today = m->today.drawLine;
    m->today.drawLine = m0bOmegaFxNone;
    m->ofx.lineOn = 1;
    m->ofx.line(renderer, sx, sy, x3, far, width, color, alpha);
    m->ofx.lineOn = 0;
    if (m->today.drawLine == m0bOmegaFxNone) m->today.drawLine = m->ofx.today;
}

// A camera frame that falls inside a continuation's call (m0bTcFall has given Neon-X's recorded work back, nxRelinquish,
// and put legacy Split's table in m->today): for the rest of the call that table's line entry draws nothing, as the
// existing route draws no continuation.
static OFX_CODE __attribute__((unused)) void m0bOmegaFxFell(M0b* m) { // (called only where the camera adapter is built)
    m->ofx.fell = 1;
#ifdef M0B_GLOVE
    m0bGloveDue = false;
#endif
    if (m->ofx.lineOn == 0) return;
    m->ofx.today = m->today.drawLine;
    m->today.drawLine = m0bOmegaFxNone;
}

// The beam's strip: under a draw of the beam's sprite with these operands (its default draw's, m0bOmegaFxBeamAt), the
// frame's last texel row as a part from the sprite's lower edge to OFX_ROWS, stretched, through the frame's own part
// entry (the composer's, or a camera frame's: recorded in the game's draw order like any draw). None when turned or
// flipped, ending inside the view, already that long, or not the composer's (m0bOmegaFxIs).
static OFX_CODE void m0bOmegaFxStrip(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                     float angle, uint32_t color, float alpha) {
    M0b* m = m0bState;
    if (!m0bOmegaFxIs(renderer, m->ofx.beam) || angle != 0.0f || !(ys > 0.0f) || !(xs > 0.0f)) return;
    const DataWin* dw = renderer->dataWin;
    if (0 > tpag || (uint32_t) tpag >= dw->tpag.count) return;
    const TexturePageItem* t = &dw->tpag.items[tpag];
    // Placed by the item's target box (the stock sprite's quad: targetX/Y and targetWidth/Height from the origin),
    // sampled from its source texels: the strip is the source's last row, as wide as the target.
    float sw = (float) t->sourceWidth, sh = (float) t->sourceHeight, tw = (float) t->targetWidth, th = (float) t->targetHeight;
    float lower = y + ((float) t->targetY + th - oy) * ys, left = x + ((float) t->targetX - ox) * xs;
    float last = m->frame.viewY + 240.0f * m->frame.cy, far = m->frame.viewY + OFX_ROWS * m->frame.cy;
    if (!(sw > 0.0f) || !(sh >= 1.0f) || !(tw > 0.0f) || !(lower >= last) || !(far > lower) || !(left - left == 0.0f)) return;
    renderer->vtable->drawSpritePart(renderer, tpag, 0.0f, sh - 1.0f, sw, 1.0f, left, lower, xs * (tw / sw), far - lower, 0.0f,
                                     0.0f, 0.0f, color, alpha);
}

// The drawable next - 1 (next -1: the pass's end: nothing) as an instance of `object` (index + 1) that the loop draws
// itself: an active, visible instance, not a layer's, and not while frame skip leaves such draws out. Else none.
static OFX_CODE Instance* m0bOmegaFxDrawn(Runner* runner, int32_t next, int32_t object) {
    if (0 >= next || next > (int32_t) arrlen(runner->cachedDrawables) || !runner->drawEnabled ||
        (runner->drawSkip.active && runner->drawSkip.skipSelf))
        return nullptr;
    const Drawable* d = &runner->cachedDrawables[next - 1];
    if (d->type != DRAWABLE_INSTANCE || d->layerOrder != 0) return nullptr;
    Instance* inst = d->instance;
    return inst != nullptr && inst->objectIndex == object - 1 && inst->active && inst->visible ? inst : nullptr;
}

// CtrM0b_lingerDrawTo's ask before the drawable next - 1, after the copies due there (m0bOmegaFxAt). A beam's
// drawable that the loop draws itself (m0bOmegaFxDrawn; obj_mouthbeam has no Draw event, so it is drawn as itself) gets
// its strip here, with the operands its default draw gives (Renderer_drawSelf, Renderer_drawSpriteExt; not a
// nine-slice draw), in the context that draw has (the beam as the instance in its Draw event; the runner's draw depth is
// the drawable's already: the loops set it before COMPOSE_DRAW_AT, and a copy's draw puts it back, m0bLingerSprite):
// the strip is the last draw before the beam's own. The frame's sprite entry is left alone, so the cameras' batch and
// run entries keep their fast way for every sprite (nxTryBatch, nxTryRunAt). The runner's gathers (plain and turned
// batches, runs, border runs) stop only at a drawable of the beam's depth (CtrM0b_lingerFirst): a beam they would have
// taken heads a gather of its own and is asked; the drawables at other depths gather as before. Omega has one beam at
// a time (the PC track: 163 frames, never two), at depth -2 throughout.
static OFX_CODE void m0bOmegaFxBeamAt(M0b* m, Runner* runner, int32_t next) {
    Instance* inst = m0bOmegaFxDrawn(runner, next, m->ofx.beam);
    if (inst == nullptr) return;
    Renderer* renderer = runner->renderer;
    DataWin* dw = renderer->dataWin;
    int32_t tpag = Renderer_resolveTPAGIndex(dw, inst->spriteIndex, (int32_t) inst->imageIndex);
    if (0 > tpag) return;
    const Sprite* sp = &dw->sprt.sprites[inst->spriteIndex];
    float xs = (float) inst->imageXscale, ys = (float) inst->imageYscale;
    if (sp->nineSliceEnabled && (xs != 1.0f || ys != 1.0f)) return;
    VMContext* ctx = runner->vmContext;
    Instance* was = ctx->currentInstance;
    int32_t wasType = ctx->currentEventType;
    ctx->currentInstance = inst, ctx->currentEventType = EVENT_DRAW;
    m0bOmegaFxStrip(renderer, tpag, (float) inst->x, (float) inst->y, (float) sp->originX, (float) sp->originY, xs, ys,
                    (float) inst->imageAngle, inst->imageBlend, (float) inst->imageAlpha);
    ctx->currentInstance = was, ctx->currentEventType = wasType;
}

// The room rows (about the pivot) a part [lx, rx) x [ly, ry) of the frame spans once turned (sine s, cosine c).
static OFX_CODE void m0bOmegaFxRows(float s, float c, float lx, float ly, float rx, float ry, float* top, float* bottom) {
    *top = (0.0f > s ? s * rx : s * lx) + (0.0f > c ? c * ry : c * ly);
    *bottom = (0.0f > s ? s * lx : s * rx) + (0.0f > c ? c * ly : c * ry);
}

// The knife in the ACT button's slot, at the button's own drawable (obj_6knife_act, depth -15, is drawn
// after every knife, depth -14, so this is the knives' last draw and the button's own Draw follows). The lattice:
// the button's Create event lays 7 x 6 knives at whole sprite widths around the button (relx, rely) and its collision
// with a knife destroys the one on the button's own point, which the button holds; each Step every knife takes the
// button's place plus its own offset and the button's angle, and wraps 6 sprite widths up or down (the knife's Step;
// in the shake after the help call, plus its own random jitter). UT.ROOM.floweyx.knives draws each knife where it is
// and, down once (compose_cull.h Compose_repeatDraws: its rows in PC rows [240 - 330, 480 + hinge - 330)), 6 sprite
// widths (660 room px, 330 PC rows) lower, the lattice one wrap down. The destroyed knife's cell has neither (a
// whole knife missing through the turns and the vertical travel); on Top the button covers it.
// This draws what that row would show of a knife there, on the Bottom only: its cell's place (CtrPlay_lifeVacancy,
// the live peers' wrapped lattice, without shake) with its rows past the hinge, and its down-once copy there.
// The draw is a live knife's (its sprite, frame, angle, colour and alpha, at scale 1). Drawn as the button's (the
// button as the instance in its Draw event) and so placed by the
// view's row (UT.ROOM.floweyx.view), with no texel above PC row 240: Top keeps PC's picture, the Bottom shows the knife
// as it shows its neighbours. A knife cut at row 240 would be a row of its own, which the death capture's proof refuses
// (UT.ROOM.floweyx.death reads Top through every draw's own view map); the copy's rows are always past row 240 (the
// lattice keeps its knives above room y -60, past the copy's first source row, -180). A place across row 240 (while the
// button flies in from above the view the cell's row wraps to the room's last rows) is drawn in parts of its frame
// (drawSpritePart, turned about the same origin, so the texels land where the whole draw puts them), each part only
// once wholly past row 240. A part no taller on screen than the hinge (the
// Bottom's first row is PC row 240 + hinge) that is not drawn ends inside the hinge, so the Bottom shows every row of
// the knife it shows of its neighbours (the Old 2DS's 25 rows: up to 5 parts for some 47 frames; every other model's
// hinge holds the whole knife: no parts). At most 16 parts: on a hinge_rows setting of 12 or less a part not drawn can
// still hold a point the Bottom samples, so that part alone is cut finer: each piece of it is drawn when no Top sample
// is in it, dropped when no shown Bottom one is, else halved (at a whole texel when one is inside it). A row is sampled
// a quarter of the way down it (native drawing: nativeOffset's half surface pixel, the first of each 2x2 block, not
// the row's centre), so samples are a row (cy) apart across row 240, and a piece no wider than a texel either way (a
// diagonal of 1.42 room units < cy 2) is always one or the other. Look only: no instance, nothing collides, nothing
// written but the draw. None without the one vacancy recorded at this button's collision, and none when the knife is
// not the plain one (the heals' bandages after the help call: that frame on, the knives home on the SOUL and the
// lattice is gone; the cell's band-aid is the play side's own instance) or scaled.
static OFX_CODE void m0bOmegaFxSlotAt(M0b* m, Runner* runner, int32_t next) {
    Instance* act = m0bOmegaFxDrawn(runner, next, m->ofx.act);
    if (act == nullptr) return;
    Instance** knives = runner->instancesByExactObject[m->ofx.knife - 1];
    const Instance* k = nullptr;
    for (ptrdiff_t i = 0; k == nullptr && arrlen(knives) > i; i++)
        if (knives[i]->active && knives[i]->visible && !knives[i]->destroyed) k = knives[i];
    DataWin* dw = runner->dataWin;
    int32_t own = dw->objt.objects[m->ofx.knife - 1].spriteId;
    if (k == nullptr || k->spriteIndex != own || k->imageXscale != 1.0f || k->imageYscale != 1.0f) return;
    const Sprite* sp = &dw->sprt.sprites[own];
    float w = (float) sp->width, ox = (float) sp->originX, oy = (float) sp->originY, place[2];
#ifdef CTRPORT_FLIGHT_PLAY // (the play side records the vacancy: a build without it has no Split play change)
    if (!CtrPlay_lifeVacancy(runner, act, place)) return;
#else
    return;
#endif
    float x = place[0], y = place[1], rep = 6.0f * w;
    Renderer* renderer = runner->renderer;
    int32_t tpag = Renderer_resolveTPAGIndex(dw, k->spriteIndex, (int32_t) k->imageIndex);
    if (0 > tpag) return;
    // The quad as the renderer makes it: the frame's drawn rectangle about the origin, turned by the angle (a local
    // point (p, q) lands on room row y + s p + c q). Its top row; the rows it spans.
    const TexturePageItem* t = &dw->tpag.items[tpag];
    float x0 = (float) t->targetX - ox, y0 = (float) t->targetY - oy, tw = (float) t->targetWidth, th = (float) t->targetHeight;
    float turn = -(float) k->imageAngle * ((float) M_PI / 180.0f), s = sinf(turn), c = cosf(turn);
    float as = 0.0f > s ? -s : s, ac = 0.0f > c ? -c : c;
    float top = y + (0.0f > s ? s * (x0 + tw) : s * x0) + (0.0f > c ? c * (y0 + th) : c * y0), bottom = top + tw * as + th * ac;
    float line = m->frame.viewY + 240.0f * m->frame.cy, band = (float) CtrBattlesplit_hingeRows() * m->frame.cy;
    // Its rows past the hinge where it is, and its down-once copy (source rows [line - rep, line + band + 240 cy - rep),
    // half-open, as the knives row's) where that shows past the hinge.
    float from = line - rep, to = line + band + 240.0f * m->frame.cy - rep;
    bool base = bottom > line + band;
    bool copy = (top > from ? top : from) < (bottom < to ? bottom : to) && bottom + rep > line + band;
    if (!base && !copy) return; // nothing the Bottom shows
    VMContext* ctx = runner->vmContext;
    Instance* was = ctx->currentInstance;
    int32_t wasType = ctx->currentEventType;
    ctx->currentInstance = act, ctx->currentEventType = EVENT_DRAW;
    float angle = (float) k->imageAngle, alpha = (float) k->imageAlpha;
    bool asked = m0bOmegaFxIs(renderer, m->ofx.act);
    if (asked && base && top >= line) {
        renderer->vtable->drawSprite(renderer, tpag, x, y, ox, oy, 1.0f, 1.0f, angle, k->imageBlend, alpha);
    } else if (asked && base) {
        // The fewest parts (nx across, ny down, at most 16) each spanning fewer rows than the hinge.
        int32_t nx = 4, ny = 4;
        for (int32_t j = 1; 4 >= j; j++) {
            float room = band - th * ac / (float) j;
            int32_t i = 16.0f * room > tw * as ? (int32_t) (tw * as / room) + 1 : 17;
            if (nx * ny > i * j) nx = i, ny = j;
        }
        float sw = (float) t->sourceWidth, sh = (float) t->sourceHeight, kx = tw / sw, ky = th / sh;
        // The last Top sample above row 240 and the first one the Bottom shows past the hinge.
        float last = line - 0.75f * m->frame.cy, shown = line + band + 0.25f * m->frame.cy;
        // A depth-first stack of pieces: each halving takes one and leaves two, so it holds one more than the halvings
        // on one path. Only a side whose turned span is the longer is halved, and a piece that holds both samples spans
        // cy (2) or more, so no side under a texel is halved: under 8 times across (110) and 7 down (42), 16 at most.
        float cut[32][4];
        for (int32_t j = 0; ny > j; j++) {
            float q0 = sh * (float) j / (float) ny, q1 = sh * (float) (j + 1) / (float) ny;
            for (int32_t i = 0; nx > i; i++) {
                float p0 = sw * (float) i / (float) nx, p1 = sw * (float) (i + 1) / (float) nx;
                float lx = x0 + p0 * kx, ly = y0 + q0 * ky, rx = x0 + p1 * kx, ry = y0 + q1 * ky, pt, pb;
                m0bOmegaFxRows(s, c, lx, ly, rx, ry, &pt, &pb);
                if (line > y + pt) {
                    if (shown > y + pb) continue; // ends inside the hinge
                    int32_t n = 1;
                    cut[0][0] = p0, cut[0][1] = q0, cut[0][2] = p1, cut[0][3] = q1;
                    while (n != 0) {
                        n--;
                        float a0 = cut[n][0], b0 = cut[n][1], a1 = cut[n][2], b1 = cut[n][3];
                        m0bOmegaFxRows(s, c, x0 + a0 * kx, y0 + b0 * ky, x0 + a1 * kx, y0 + b1 * ky, &pt, &pb);
                        if (y + pt > last) {
                            renderer->vtable->drawSpritePart(renderer, tpag, a0, b0, a1 - a0, b1 - b0, x + x0 + a0 * kx,
                                                             y + y0 + b0 * ky, kx, ky, angle, x, y, k->imageBlend, alpha);
                            continue;
                        }
                        if (shown > y + pb) continue;
                        bool across = (a1 - a0) * kx * as >= (b1 - b0) * ky * ac;
                        float lo = across ? a0 : b0, hi = across ? a1 : b1, half = 0.5f * (lo + hi), at = floorf(half);
                        if (!(at > lo)) at = half;
                        cut[n][across ? 2 : 3] = at;
                        cut[n + 1][0] = across ? at : a0, cut[n + 1][1] = across ? b0 : at, cut[n + 1][2] = a1, cut[n + 1][3] = b1;
                        n += 2;
                    }
                    continue;
                }
                renderer->vtable->drawSpritePart(renderer, tpag, p0, q0, p1 - p0, q1 - q0, x + lx, y + ly, kx, ky, angle, x, y,
                                                 k->imageBlend, alpha);
            }
        }
    }
    if (asked && copy) renderer->vtable->drawSprite(renderer, tpag, x, y + rep, ox, oy, 1.0f, 1.0f, angle, k->imageBlend, alpha);
    ctx->currentInstance = was, ctx->currentEventType = wasType;
}

// CtrM0b_lingerDrawTo's ask (next -1: the pass's end: nothing): the beam's strip and the knife slot, each at its own
// object's drawable.
static OFX_CODE void m0bOmegaFxAt(M0b* m, Runner* runner, int32_t next) {
    if (m->ofx.beamDue != 0) m0bOmegaFxBeamAt(m, runner, next);
    if (m->ofx.actDue != 0) m0bOmegaFxSlotAt(m, runner, next);
}

// Whether the knife lattice is the one the slot's knife takes (the button's Create event lays it at the button's
// sprite_width, the knife's Step wraps it at the knife's): both objects named, with sprites of the data as wide.
static OFX_CODE bool m0bOmegaFxLattice(const DataWin* dw, int32_t knife, int32_t act) {
    if (0 >= knife || 0 >= act) return false;
    int32_t a = dw->objt.objects[knife - 1].spriteId, b = dw->objt.objects[act - 1].spriteId;
    return a >= 0 && b >= 0 && dw->sprt.count > (uint32_t) a && dw->sprt.count > (uint32_t) b &&
           dw->sprt.sprites[a].width > 0 && dw->sprt.sprites[a].width == dw->sprt.sprites[b].width;
}

#include "ctr_m0b_words.inc"
#ifdef M0B_GLOVE
#include "ctr_m0b_glove.inc"
#endif

#ifdef M0B_EYES
// ---[ Omega's TV face E4: both green eye marks on Top ]--------------------------------------------------------------
// Both authored green marks stay visible inside the eyes' red/green cells on Split's native Top under Smart,
// the art, its place and timing, and every other sample unchanged. In TV mode 22 obj_floweyx_tv draws, after its backing
// and bezel, one draw_sprite_ext of spr_tv_floweyx_laugh_piss, subimage global.faceemotion, at x + 25 + random(2),
// y + 65 + random(2), 1.3 x 1. Frame 4 (E4) holds each eye's 7 x 5 cell (sprite texels [30, 37) x [20, 25) and
// [51, 58) x [23, 28)): a green ring with a bar in its middle row, red between. Native Top keeps every other surface row
// at its middle, so a cell shows its rows 0, 2 and 4 or its rows 1 and 3, and rows 1 and 3 are green only at their
// ends, which the 1.3 x stretch can miss: no green, or a dot or two. The cells are 3 rows apart, so one eye always
// shows its odd rows (the left on one frame, the right on the next).
// The face's own draw goes to the frame's sprite entry unchanged and is followed by four more through the frame's own
// part entry (so they go wherever the frame's draws go, in the game's order): each
// cell's rows 1 and 3, columns 1 to 5, shown from the row above, at the place the face's draw puts those texels (its
// target box, as m0bOmegaFxStrip places the beam's). A row of one texel lies between two of Top's sampled rows or on
// one: where the cell shows its even rows these two draw nothing; where it shows its odd ones they show the ring's top
// and the bar there. Columns 0 and 6 are green in every row, so they stay the face's own, and the parts' sides lie a
// whole texel inside the cell: the red around it, the outlines and the rest of the face never take a part's texel.
// Only where the renderer keeps exactly those native points (CtrRenderer_omegaEyesNative: Smart, the item coarse and
// unphased, nearest on the PC's place, rows halved and one surface row each) under plain alpha blending as the game set
// it; elsewhere a row of one texel would show. The face's test (m0bOmegaFxIs) also leaves a refused or fallen frame and
// another target alone. Every emitter centres the face's rows and the parts' alike (gridPcCentre, Neon-X's
// nhGridPcAxisWhole and nhGridPcAxisPart: one phase of the top edge), so the parts' rows are the face's.
// Scope: a frame Omega's Top lease composes (m0bOmegaFxWrap's guard, an executed frame) with the TV in mode 22 (the
// ending's: the TV stands through the whole fight, and the asks cost a call a drawable) arms the pass's asks
// (CtrM0b_lingerDue, m0bEyesDue; m0bViews clears both at every pass). At the TV's own drawable (m0bOmegaFxDrawn) the
// ask opens a window: the frame's sprite entry is m0bOmegaEyesDraw until the TV's draw of the face, the next ask, the
// pass's end or the next pass. Only the TV's draws can reach it; the face is told by its item and the TV as the
// instance whose event runs. A held pass is not armed: it draws the kept calls, the four parts among them (m0bhPart
// keeps them as it keeps the face). Names are resolved once per data; the face only from the frame both retail
// editions have (90 x 94, a 78 x 85 crop at (8, 3)).
static const char m0bOmegaEyesSprite[] = "spr_tv_floweyx_laugh_piss";
static const char m0bOmegaEyesTv[] = "obj_floweyx_tv";
bool CtrRenderer_omegaEyesNative(Renderer* renderer, int32_t item); // ctr_renderer.c
typedef __typeof__(((RendererVtable*) 0)->drawSprite) M0bEyesSpriteFn;
static struct {
    const DataWin* dw;     // the data the names were resolved in
    int32_t tv, mode;      // obj_floweyx_tv's index + 1 (0 or -1: none) and its tvmode's variable id (-1: none)
    int32_t item;          // E4's TPAG index (-1: none)
    int16_t cell[2][2];    // each eye cell's first texel, from the item's first (as m0bOmegaFxStrip's part)
    RendererVtable* vt;    // an open window: the table whose sprite entry is m0bOmegaEyesDraw (nullptr: none)
    M0bEyesSpriteFn own;   // the entry it took the place of
    const Instance* inst;  // the TV whose drawable opened it
} m0bEyes;

static OFX_CODE void m0bOmegaEyesResolve(const Runner* runner) {
    const DataWin* dw = runner->dataWin;
    m0bEyes.dw = dw;
    m0bEyes.tv = m0bOmegaFxObject(dw, m0bOmegaEyesTv);
    m0bEyes.mode = m0bWordsVar(runner->vmContext, "tvmode");
    m0bEyes.item = -1;
    for (uint32_t i = 0; dw->sprt.count > i; i++) {
        const Sprite* s = &dw->sprt.sprites[i];
        const char* n = s->name;
        uint32_t k = 0;
        while (n != nullptr && n[k] == m0bOmegaEyesSprite[k] && m0bOmegaEyesSprite[k] != '\0') k++;
        if (n == nullptr || n[k] != m0bOmegaEyesSprite[k]) continue;
        if (s->width != 90 || s->height != 94 || 4 >= s->textureCount || s->tpagIndices == nullptr) return;
        int32_t item = s->tpagIndices[4];
        if (0 > item || dw->tpag.count <= (uint32_t) item) return;
        const TexturePageItem* t = &dw->tpag.items[item];
        if (t->sourceWidth != 78 || t->sourceHeight != 85 || t->targetWidth != 78 || t->targetHeight != 85 || t->targetX != 8 ||
            t->targetY != 3)
            return;
        m0bEyes.cell[0][0] = 30 - 8, m0bEyes.cell[0][1] = 20 - 3;
        m0bEyes.cell[1][0] = 51 - 8, m0bEyes.cell[1][1] = 23 - 3;
        m0bEyes.item = item;
        return;
    }
}

static void m0bOmegaEyesDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
// The window shut: its table's sprite entry its own again (unless something else has taken the entry since).
static OFX_CODE void m0bOmegaEyesShut(void) {
    if (m0bEyes.vt != nullptr && m0bEyes.vt->drawSprite == m0bOmegaEyesDraw) m0bEyes.vt->drawSprite = m0bEyes.own;
    m0bEyes.vt = nullptr;
}

static OFX_CODE void m0bOmegaEyesEndPass(void) {
    m0bOmegaEyesShut();
    m0bEyesDue = false;
}

// m0bOmegaFxWrap's executed frame: the pass asks while the TV is in mode 22.
static OFX_CODE void m0bOmegaEyesFrame(const Runner* runner) {
    m0bOmegaEyesShut();
    if (m0bEyes.dw != runner->dataWin) m0bOmegaEyesResolve(runner);
    if (0 >= m0bEyes.tv || 0 > m0bEyes.mode || 0 > m0bEyes.item) return;
    Instance** tvs = runner->instancesByExactObject[m0bEyes.tv - 1];
    if (arrlen(tvs) == 0 || RValue_toReal(Instance_getSelfVar(tvs[0], m0bEyes.mode)) != 22.0) return;
    m0bEyesDue = true; // (until the next frame's m0bViews: a frame not armed asks nothing)
    CtrM0b_lingerDue = true;
}

// CtrM0b_lingerDrawTo's ask before the drawable next - 1 (next -1: the pass's end) of an armed frame: a window the TV's
// draw left open (it drew no face) shuts, and the TV's own drawable opens one.
static OFX_CODE void m0bOmegaEyesAt(Runner* runner, int32_t next) {
    m0bOmegaEyesShut();
    const Instance* inst = m0bOmegaFxDrawn(runner, next, m0bEyes.tv);
    RendererVtable* vt = runner->renderer->vtable;
    if (inst == nullptr || vt->drawSprite == m0bOmegaEyesDraw) return; // (a table copied with the entry in: never its own)
    m0bEyes.vt = vt, m0bEyes.own = vt->drawSprite, m0bEyes.inst = inst;
    vt->drawSprite = m0bOmegaEyesDraw;
}

// The frame's sprite entry while the window is open: every draw as its own entry makes it, the window shut meanwhile
// (a draw the entry makes reaches the entry itself, never this), and open again after any draw but the TV's face; after
// the face, the four parts through the frame's part entry. Opaque texels replace what is under them only under plain
// alpha blending, which the frame's own getters say as the game set it (Neon-X's shadow getters while it records).
static OFX_CODE void m0bOmegaEyesDraw(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                      float angle, uint32_t color, float alpha) {
    RendererVtable* vt = m0bEyes.vt;
    M0bEyesSpriteFn own = m0bEyes.own;
    bool face = tpag == m0bEyes.item && renderer->runner->vmContext->currentInstance == m0bEyes.inst;
    m0bOmegaEyesShut();
    own(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha);
    if (!face) {
        if (vt != nullptr && vt->drawSprite == own) m0bEyes.vt = vt, vt->drawSprite = m0bOmegaEyesDraw;
        return;
    }
    const RendererVtable* v = renderer->vtable;
    if (angle != 0.0f || ys != 1.0f || !(xs > 0.0f) || !(alpha >= 1.0f) || !m0bOmegaFxIs(renderer, m0bEyes.tv) ||
        v->gpuGetBlendEnable == nullptr || v->gpuGetBlendMode == nullptr || !v->gpuGetBlendEnable(renderer) ||
        v->gpuGetBlendMode(renderer) != bm_normal || !CtrRenderer_omegaEyesNative(renderer, tpag))
        return;
    const TexturePageItem* t = &renderer->dataWin->tpag.items[tpag];
    float left = x + ((float) t->targetX - ox) * xs, top = y + ((float) t->targetY - oy) * ys;
    for (uint32_t k = 0; 2 > k; k++) {
        float cx = (float) m0bEyes.cell[k][0] + 1.0f;
        for (float cy = (float) m0bEyes.cell[k][1] + 1.0f; (float) m0bEyes.cell[k][1] + 4.0f > cy; cy += 2.0f)
            renderer->vtable->drawSpritePart(renderer, tpag, cx, cy - 1.0f, 5.0f, 1.0f, left + cx * xs, top + cy * ys, xs, ys, 0.0f,
                                             0.0f, 0.0f, color, alpha);
    }
}
#endif
#ifdef M0B_VINE

// ---[ The warned strike continued down the Bottom ]------------------------------------------------------------------
// Split only: the textured strike that follows a warning's coloured cue runs on through the Bottom instead of ending
// in the hinge or at the panel's top. Nothing of the game changes: no instance, collision, cue or lifetime; only the
// strike's own draw, in its own place in the draw order, with its own angle, rows, blend and alpha.
//   - which: every strike drawn as itself: a warning's preview makes one at its object's own depth, and the finale's
//     hits 30 at once at another (the burst). Its frame: 511 x 33 texels, one subimage (else nothing here).
//   - picture: stock columns [0, 397), k - 1 copies of [341, 397) (the join 396 | 341 is the art's closest), then
//     [341, 511): the last copy and the stock tip as one span. Laid end to end along the strike's axis, each part a
//     drawSpritePart turned about the stock pivot; k 0 is the stock call itself. A part with no row on the Bottom panel
//     is not drawn.
//   - exclusion: Top always draws the stock strike, so what the Bottom's picture moves is the hand: the frame's texels
//     from column 449 (a dark red column, then the orange hand). A strike is continued only when no Top sample can take
//     any of the hand's colour, filtered (m0bVineHandTop), by a room unit, in any view Omega reaches (its rest, (0, 0),
//     and every shake's VINE_SHAKE about it; never less than the view it is decided in), decided once, at the first frame
//     of its drawable unscaled run (a strike hidden or scaled again, as a restored save's, holds no slot: decided afresh).
//     Each draw checks its own frame's view again: a hand Top could sample there (a view past that reach) draws the stock
//     call instead (one hand, never one on Top and a second down the Bottom). The wrist before it (437 to 448, the shaft
//     darkening into the hand) is not held: for strikes within about a degree of that bound, Top's stock picture shows a
//     few of its texels in its last rows while the view is shaken down, and the Bottom's picture carries the wrist down
//     with the hand.
//   - clock: a warned strike: k 0 through the growth (scaled frames stay stock), then k = min(kneed, n + 1) from its con
//     and alarm[4]; a burst strike (born whole: no growth) kneed from its first frame. kneed: the fewest copies that put
//     the whole tip past the panel's last row or the side it leaves by in every view of that reach, at most NX_VINE_KMAX.
//   - draw: the Neon-X sprite entries' (nxDrawVine: the stock sprite on Top, one NX_OP_VINE_EXT on the Bottom); any other
//     entry, and any draw nxDrawVine declines, is the stock call itself.
// The asks are the pass's (CtrM0b_lingerDrawTo, armed for a frame with a strike to take); the gathers stop at each
// strike's drawable then. vine_extend = 0 (an --ini or settings.ini line; lab and -pt forms only) leaves the stock strike.
#define VINE_SLOTS 48  // drawable strikes followed at once (20 to 22 warned at the peak, a burst's 30); past it, stock
// Omega's camera shakes by up to 10 pixels for the master and 6 for the TV, measured from the resting view
// (0, 0) that the intro sets and the end of each shake restores.
#define VINE_SHAKE 10.0f
typedef __typeof__(((RendererVtable*) 0)->drawSprite) M0bVineSpriteFn;
typedef struct {
    uint32_t id;                      // instanceId; 0: free
    int32_t seen;                     // the executed frame it was last walked in
    uint8_t decided, eligible, kneed, k; // k: this frame's
    float angle, c, s;                // the angle decided at, its cosine and sine
} M0bVineSlot;
static struct {
    const M0bVineSlot* of; // the open window's strike's slot
#ifndef CTRPORT_M0B_T1
    uint8_t strip;        // CtrNeonX_vineStrip's last answer, for the lab's log
#endif
    const DataWin* dw;    // the data the names were resolved in
    uint32_t gen;         // the Split scene's generation; instance IDs may be reused in a new run
    int32_t strike, item, con; // the strike's object index + 1 (-1 none), its frame's TPAG item (-1 none), con's id
    M0bVineSlot slot[VINE_SLOTS];
    RendererVtable* vt;   // an open window: the table whose sprite entry is m0bVineDraw (nullptr: none)
    M0bVineSpriteFn own;  // the entry it took the place of
    const Instance* inst; // the strike whose drawable opened it
} m0bVine;

// The strike's object (named as the preview is, without the preview's last word: no new name in this file), its own
// depth, its one frame's item when that is the art the spans were read from, and con's variable.
static OFX_CODE void m0bVineResolve(const Runner* runner) {
    const DataWin* dw = runner->dataWin;
    m0bVine.dw = dw, m0bVine.strike = -1, m0bVine.item = -1, m0bVineDepth = INT32_MIN, m0bVineObject = -1;
    m0bVine.con = m0bWordsVar(runner->vmContext, "con");
    const uint32_t n = (uint32_t) (sizeof m0bOmegaFxPreview - sizeof "_preview");
    _Static_assert(sizeof m0bOmegaFxPreview > sizeof "_preview", "the preview's name ends in its last word");
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* s = dw->objt.objects[i].name;
        uint32_t k = 0;
        while (s != nullptr && n > k && s[k] == m0bOmegaFxPreview[k]) k++;
        if (s == nullptr || k != n || s[n] != '\0') continue;
        m0bVine.strike = (int32_t) i + 1, m0bVineObject = (int32_t) i;
        m0bVineDepth = dw->objt.objects[i].depth;
        int32_t spr = dw->objt.objects[i].spriteId;
        if (0 > spr || dw->sprt.count <= (uint32_t) spr) return;
        const Sprite* sp = &dw->sprt.sprites[spr];
        if (sp->textureCount != 1 || sp->tpagIndices == nullptr) return;
        int32_t item = sp->tpagIndices[0];
        if (0 > item || dw->tpag.count <= (uint32_t) item) return;
        const TexturePageItem* t = &dw->tpag.items[item];
        if (t->sourceWidth == NX_VINE_W && t->sourceHeight == NX_VINE_H && t->targetWidth == NX_VINE_W &&
            t->targetHeight == NX_VINE_H)
            m0bVine.item = item;
        return;
    }
}

static OFX_CODE M0bVineSlot* m0bVineFind(uint32_t id) {
    for (uint32_t i = 0; VINE_SLOTS > i; i++)
        if (m0bVine.slot[i].id == id) return &m0bVine.slot[i];
    return nullptr;
}

// The room rectangle (x0, y0, x1, y1) of the local rectangle [lx0, lx1) x [ly0, ly1) turned (sine s, cosine c) about
// (x, y) as the renderer turns a sprite's quad: room x = x + c lx - s ly, room y = y + s lx + c ly. The strike goes down
// the view (s > 0), so c's sign alone names the corners.
static OFX_CODE void m0bVineBox(float x, float y, float s, float c, float lx0, float lx1, float ly0, float ly1, float* b) {
    const bool right = c >= 0.0f;
    b[0] = x + c * (right ? lx0 : lx1) - s * ly1, b[2] = x + c * (right ? lx1 : lx0) - s * ly0;
    b[1] = y + s * lx0 + c * (right ? ly0 : ly1), b[3] = y + s * lx1 + c * (right ? ly1 : ly0);
}

// The Bottom panel's room rectangle (the view's columns, the rows past the hinge) and Top's last sampled room row
// (each native row is sampled a quarter of the way down it, as m0bOmegaFxSlotAt's `last`) for the view at (vx, vy).
static OFX_CODE void m0bVinePanel(const M0b* m, float vx, float vy, float* bottom, float* topLast) {
    float cy = m->frame.cy, line = vy + 240.0f * cy, band = (float) CtrBattlesplit_hingeRows() * cy;
    bottom[0] = vx, bottom[2] = vx + 320.0f * m->frame.cx;
    bottom[1] = line + band, bottom[3] = line + band + 240.0f * cy;
    *topLast = line - 0.75f * cy;
}

// The topmost room row a bilinear sample can take any of the hand's colour at, for a strike going down the view (s > 0)
// turned (sine s, cosine c) about room row y, its frame's texel (u, v) at local (a0 + u, ly0 + v). The hand's opaque
// texels (every column from 449; one frame in the Steam and the GOG data alike), each grown by the texel a sample
// reaches either way and kept to the quad, lie within u >= 448.5, u + v >= 452, u - v >= 427, 0 <= v <= 33: the
// nearest of its corners (448.5, 3.5), (452, 0), (448.5, 21.5), (460, 33) to Top.
static OFX_CODE float m0bVineHandTop(float y, float s, float c, float a0, float ly0) {
    float a = fabsf(c), t = fminf(s, a);
    return y + s * a0 + c * ly0 + 448.5f * (s - t) + (c >= 0.0f ? 452.0f * t : 427.0f * t - 33.0f * (a - t));
}

// A strike's exclusion and kneed, once, at its first unscaled frame: the views Omega reaches (VINE_SHAKE about its rest)
// and the one this frame shows, the farthest down for Top's last sample and the Bottom's last row, either way across.
static OFX_CODE void m0bVineDecide(const M0b* m, const DataWin* dw, const Instance* inst, M0bVineSlot* sl) {
    sl->decided = 1, sl->eligible = 0, sl->kneed = 0;
    const TexturePageItem* t = &dw->tpag.items[m0bVine.item];
    const Sprite* sp = &dw->sprt.sprites[dw->objt.objects[m0bVine.strike - 1].spriteId];
    float turn = -(float) inst->imageAngle * ((float) M_PI / 180.0f), s = sinf(turn), c = cosf(turn);
    float a0 = (float) t->targetX - (float) sp->originX, ly0 = (float) t->targetY - (float) sp->originY;
    float ly1 = ly0 + (float) NX_VINE_H, hi[4], lo[4], topLast, unused; // (hi: the view farthest down and right)
    m0bVinePanel(m, fmaxf(m->frame.viewX, VINE_SHAKE), fmaxf(m->frame.viewY, VINE_SHAKE), hi, &topLast);
    m0bVinePanel(m, fminf(m->frame.viewX, -VINE_SHAKE), m->frame.viewY, lo, &unused);
    sl->angle = (float) inst->imageAngle, sl->c = c, sl->s = s;
    if (!(s > 0.0f)) return; // (not going down the view: no continuation)
    if (!(m0bVineHandTop(inst->y, s, c, a0, ly0) > topLast + 1.0f)) return;
    sl->eligible = 1;
    // The least k whose tip, the columns past the last join, starts past the panel's last row or the side it leaves by.
    float far = (hi[3] - inst->y - c * (c >= 0.0f ? ly0 : ly1)) / s;
    if (c > 0.0f) far = fminf(far, (hi[2] - inst->x + s * ly1) / c);
    else if (0.0f > c) far = fminf(far, (inst->x - s * ly0 - lo[0]) / -c);
    float k = ceilf((far - a0 - (float) NX_VINE_JOIN) * (1.0f / (float) (NX_VINE_JOIN - NX_VINE_REP)));
    sl->kneed = (uint8_t) fminf(fmaxf(k, 1.0f), (float) NX_VINE_KMAX);
}

// This frame's k for a strike past its clamp (its con and alarm[4]); 0 before it.
static OFX_CODE uint8_t m0bVineClock(Instance* inst, uint8_t kneed) {
    if (0 > m0bVine.con) return 0;
    int32_t con = (int32_t) RValue_toReal(Instance_getSelfVar(inst, m0bVine.con)), alarm = inst->alarm[4], n;
    if (con == 5) return kneed;
    if (con == 2) n = 10 - alarm;
    else if (con == 3) n = 10; // (Alarm 4's con, which the same Step's Step event turns to 4)
    else if (con == 4) n = 13 - alarm;
    else return 0;
    if (0 > n) n = 0;
    return n + 1 < (int32_t) kneed ? (uint8_t) (n + 1) : kneed;
}

// A strike this frame can draw continued: active, not destroyed, visible and unscaled, at any depth (the burst's too).
static OFX_CODE bool m0bVineDrawable(const Instance* inst) {
    return inst->active && !inst->destroyed && inst->visible && inst->imageXscale == 1.0f &&
           inst->imageYscale == 1.0f;
}

// m0bOmegaFxWrap's executed frame: the drawable strikes' slots and k, and the pass's asks when one has k > 0. A slot is
// kept while its strike stays drawable; the others are freed before a new strike takes one.
static OFX_CODE void m0bVineFrame(M0b* m, const Runner* runner) {
#ifndef CTRPORT_M0B_T1
    if (m0bVineOff != 0) return;
#endif
    bool newData = m0bVine.dw != runner->dataWin;
    if (newData) m0bVineResolve(runner);
    const bool newFight = m0bVine.gen != m->battle.gen;
    if (newData || newFight) {
        memset(m0bVine.slot, 0, sizeof m0bVine.slot);
        m0bVine.gen = m->battle.gen;
    }
    if (0 >= m0bVine.strike || 0 > m0bVine.item) return;
    int32_t frame = (int32_t) runner->frameCount;
    uint32_t strip = CtrNeonX_vineStrip(runner->renderer, m0bVine.item, newFight);
#ifndef CTRPORT_M0B_T1
    if (strip != m0bVine.strip) {
        m0bVine.strip = (uint8_t) strip;
        CtrLog_infoFile("vine: frame %d: the strike's texture %s\n", (int) frame,
                        strip == 2u ? "copied to VRAM" : strip == 1u ? "made in main memory" : "given back");
    }
#else
    (void) strip;
#endif
    bool due = false;
    Instance** ss = runner->instancesByExactObject[m0bVine.strike - 1];
    for (ptrdiff_t i = 0; arrlen(ss) > i; i++) {
        if (!m0bVineDrawable(ss[i])) continue;
        M0bVineSlot* sl = m0bVineFind(ss[i]->instanceId);
        if (sl != nullptr) sl->seen = frame;
    }
    for (uint32_t i = 0; VINE_SLOTS > i; i++)
        if (m0bVine.slot[i].id != 0 && m0bVine.slot[i].seen != frame) m0bVine.slot[i].id = 0;
    for (ptrdiff_t i = 0; arrlen(ss) > i; i++) {
        Instance* inst = ss[i];
        if (!m0bVineDrawable(inst)) continue;
        M0bVineSlot* sl = m0bVineFind(inst->instanceId);
        if (sl == nullptr) {
            sl = m0bVineFind(0);
            if (sl == nullptr) continue; // (more drawable strikes than slots: the stock strike)
            memset(sl, 0, sizeof *sl);
            sl->id = inst->instanceId, sl->seen = frame;
        }
        sl->k = 0;
        if (sl->decided == 0) m0bVineDecide(m, runner->dataWin, inst, sl);
        if (sl->eligible == 0) continue;
        sl->k = inst->depth == m0bVineDepth ? m0bVineClock(inst, sl->kneed) : sl->kneed; // (a burst strike: whole at once)
        if (sl->k != 0) due = true;
    }
    if (due) {
        m0bVineDue = true; // (until the next frame's m0bViews: m0bVineEndPass)
        CtrM0b_lingerDue = true;
    }
}

// The window shut: its table's sprite entry its own again (unless something else has taken it since).
static void m0bVineDraw(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
static OFX_CODE void m0bVineShut(void) {
    if (m0bVine.vt != nullptr && m0bVine.vt->drawSprite == m0bVineDraw) m0bVine.vt->drawSprite = m0bVine.own;
    m0bVine.vt = nullptr;
}

// The strike's continued picture for its own draw's operands; false (nothing drawn) where the stock call draws instead:
// not the composer's draw (m0bOmegaFxIs), a scaled frame, an entry not Neon-X's sprite entry, a hand this
// frame's Top could sample, or a draw nxDrawVine declines.
static OFX_CODE bool m0bVineParts(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                  float angle, uint32_t color, float alpha) {
    const RendererVtable* vt = renderer->vtable;
    if (!m0bOmegaFxIs(renderer, m0bVine.strike) || xs != 1.0f || ys != 1.0f ||
        (vt->drawSprite != nxDrawSprite && vt->drawSprite != nxDrawSpritePlain))
        return false;
    const TexturePageItem* t = &renderer->dataWin->tpag.items[tpag];
    const M0bVineSlot* of = m0bVine.of;
    const bool same = of->angle == angle;
    float turn = -angle * ((float) M_PI / 180.0f), s = same ? of->s : sinf(turn), c = same ? of->c : cosf(turn);
    float a0 = (float) t->targetX - ox, ly0 = (float) t->targetY - oy, ly1 = ly0 + (float) NX_VINE_H;
    float panel[4], topLast, b[4];
    m0bVinePanel(m0bState, m0bState->frame.viewX, m0bState->frame.viewY, panel, &topLast);
    if (!(s > 0.0f) || !(m0bVineHandTop(y, s, c, a0, ly0) > topLast + 1.0f)) return false;
    m0bVineBox(x, y, s, c, a0, a0 + (float) (NX_VINE_W + (int32_t) of->k * (NX_VINE_JOIN - NX_VINE_REP)), ly0, ly1, b);
    return nxDrawVine(renderer, tpag, x, y, ox, oy, angle, c, s, color, alpha, of->k, b, vt->drawSprite == nxDrawSprite);
}

// The frame's sprite entry while the window is open: every draw as its own entry makes it, the window shut meanwhile,
// and open again after any draw but the strike's; the strike's own is its continued picture (or the stock call).
static OFX_CODE void m0bVineDraw(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                 float angle, uint32_t color, float alpha) {
    RendererVtable* vt = m0bVine.vt;
    M0bVineSpriteFn own = m0bVine.own;
    bool mine = tpag == m0bVine.item && renderer->runner->vmContext->currentInstance == m0bVine.inst;
    m0bVineShut();
    if (mine && m0bVineParts(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha)) return;
    own(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha);
    if (!mine && vt != nullptr && vt->drawSprite == own) m0bVine.vt = vt, vt->drawSprite = m0bVineDraw;
}

// CtrM0b_lingerDrawTo's ask before the drawable next - 1 (next -1: the pass's end): a window the strike's draw left
// open shuts, and a warned strike with k > 0 that the loop draws itself opens one for its own draw.
static OFX_CODE void m0bVineAt(Runner* runner, int32_t next) {
    m0bVineShut();
    Instance* inst = m0bOmegaFxDrawn(runner, next, m0bVine.strike);
    if (inst == nullptr || 0 > m0bVine.item) return;
    const M0bVineSlot* sl = m0bVineFind(inst->instanceId);
    RendererVtable* vt = runner->renderer->vtable;
    if (sl == nullptr || sl->k == 0 || vt->drawSprite == m0bVineDraw) return;
    m0bVine.vt = vt, m0bVine.own = vt->drawSprite, m0bVine.inst = inst, m0bVine.of = sl;
    vt->drawSprite = m0bVineDraw;
}

// m0bViews, each frame before its asks, and the pass's end: the window and the asks off.
static OFX_CODE void m0bVineEndPass(void) {
    m0bVineShut();
    m0bVineDue = false;
}
#undef VINE_SHAKE
#undef VINE_SLOTS
#endif

// The wrap, on whichever entries the frame installed: the composer's (m0bOmegaFxFrame, after Omega's own frame call)
// or the cameras' (M0B_CAM_FRAME: Neon-X's default route takes Omega's observer frames onto the cameras, and m0bViews
// returns before M0B_HEAT_FRAME; Omega's own frame call stays the composer's). Only the line entry is wrapped; a frame
// (not a held pass, which draws the kept frame's calls) with a live beam asks the draw pass for its strip, and one with
// a live ACT button and knives for the knife in the button's slot.
static OFX_CODE void m0bOmegaFxWrap(M0b* m, RendererVtable* o, const Runner* runner) {
    if (!CtrOmega_topLease || m->battle.room != 294 || m->backend != &CtrPlace_emitter || m->refused || !m->composed ||
        m->frame.route != COMPOSE_ROUTE_COMPOSED || o->drawLine == m0bOmegaFxLine || runner->instancesByExactObject == nullptr)
        return; // (the guard: a table this frame has wrapped already)
    if (m->ofx.preview == 0) {
        m->ofx.preview = m0bOmegaFxObject(runner->dataWin, m0bOmegaFxPreview);
        m->ofx.beam = m0bOmegaFxObject(runner->dataWin, m0bOmegaFxBeam);
        m->ofx.knife = m0bOmegaFxObject(runner->dataWin, m0bOmegaFxKnife);
        int32_t act = m0bOmegaFxObject(runner->dataWin, m0bOmegaFxAct);
        m->ofx.act = m0bOmegaFxLattice(runner->dataWin, m->ofx.knife, act) ? act : -1;
        m->ofx.word = m0bOmegaFxObject(runner->dataWin, m0bOmegaFxWord);
    }
    m->ofx.line = o->drawLine;
    o->drawLine = m0bOmegaFxLine;
    if (m0bhHold.heldPass != 0 || m0bMode != M0B_PLACED) return;
#ifdef M0B_EYES
    m0bOmegaEyesFrame(runner);
#endif
#ifdef M0B_GLOVE
    m0bGloveFrame(m, runner);
#endif
#ifdef M0B_VINE
    m0bVineFrame(m, runner);
#endif
    Instance*** by = runner->instancesByExactObject;
    if (m->ofx.beam > 0 && arrlen(by[m->ofx.beam - 1]) > 0) {
        m->ofx.beamDue = 1;
        m->ofx.beamDepth = by[m->ofx.beam - 1][0]->depth;
        CtrM0b_lingerDue = true;
    }
    if (m->ofx.act > 0 && arrlen(by[m->ofx.act - 1]) > 0 && arrlen(by[m->ofx.knife - 1]) > 0) {
        m->ofx.actDue = 1;
        m->ofx.actDepth = by[m->ofx.act - 1][0]->depth;
        CtrM0b_lingerDue = true;
    }
    if (m->ofx.word > 0 && arrlen(by[m->ofx.word - 1]) > 0) M0B_BOOK_ARM(m->ofx.word);
}

static OFX_CODE void m0bOmegaFxFrame(M0b* m, RendererVtable* o, const Runner* runner) {
    m0bOmegaFrame(m, o, runner);
    m0bOmegaFxWrap(m, o, runner);
    m0bWordsFrame(m, runner);
}
#undef OFX_ROWS
#undef OFX_CODE
#endif

#ifdef M0B_SWIPE
#include "ctr_m0b_swipe.inc"
#endif

#ifdef COMPOSE_G45_RAIN
#include "ctr_m0b_g45rain.inc"
#endif

#ifdef CTRPORT_DRAWPATH
M0B_CODE bool CtrM0b_battleLightEnabled(void) {
    return m0bMode == M0B_PLACED && m0bDpArm() && CtrBattlesplit_layout18() == CTR_BATTLE_LAYOUT_A;
}
#endif

// ===[ G95's draw-retired skull copy (compose.h Compose_lingerTakeRetired; ctr_m0b_rule.h m0bRuleRetire) ]===
// Sans's blasters, firing and backing off, move continuously onto and across the top
// screen.
// A skull's own Draw destroys it once its beam has faded, wherever its recoil has carried it. When the frame's
// own Split replay really drew that Draw's head call on Top, the skull's copy goes on from there, from the next Step,
// through the rows above PC row 0 that only Top shows, while the attack turn (global.mnfight 2) lasts:
//   - receipt (m0bRetireStage, from Neon-X's resolve: ctr_neonx_m0b.inc nxResolveSpriteMid): the skull's own Draw's
//     first sprite call, its own sprite frame at its origin, recorded as the recorder slice's next command, landed, in
//     turn 2, in view 0 of an executed Step;
//   - take (m0bRetireDestroyed, the destroy hook): its own Draw destroyed it in turn 2 with the pose that call drew
//     (m0bRuleRetire), and the recorder's command is still that call: the recorder marks it for the replay
//     (nxRetireMark). Nothing is kept yet;
//   - confirmation (m0bRetireShown, from the replay: CtrNeonX_retireShown): the Split Top pass's own painter emitted that
//     command with a positive area inside a Top camera's clip;
//   - the copy (m0bRetireFrame, at the next executed Step's frame, before Compose_lingerStep): only of a confirmed head of
//     the game frame just before. Each Step moves it by the native motion; it ends at its first frame with no stacked
//     Top piece (Compose_lingerDraw) or at the first executed frame not in turn 2.
// Any other head is dropped at the next executed frame, and the skull ends as on PC. A draw the recorder does not record
// (a sync: the cameras' own entries, the per-draw route) has no receipt, so no copy.
// Admitted with a G95 interval (room 306, group 95) the composer places, when object M0B_RETIRE_SKULL is the named skull
// with a Draw event of its own, whose first call is the default draw's sprite call (m0bDrawSelf's SKULL).
static M0B_COLD bool m0bRetireAdmit(const M0b* m, Runner* runner) {
    if (m0bMode != M0B_PLACED || m->battle.room != 306 || m->battle.group != 95 || runner == nullptr || runner->dataWin == nullptr ||
        M0B_RETIRE_SKULL >= runner->dataWin->objt.count)
        return false;
    return m0bDrawSelf(runner, M0B_RETIRE_SKULL, COMPOSE_MOTION_SKULL) == M0B_SELF_SKULL;
}

#include "step_exact.h"
// No turn read, no head, no motion kept (each admission; the pool is cleared with it).
static M0B_COLD void m0bRetireClear(M0b* m) {
    m->retireTurn = -1;
    m->retireTurnFrame = -1;
    memset(m->retireHead, 0, sizeof(m->retireHead));
    memset(m->retireCopy, 0, sizeof(m->retireCopy));
}

#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
// The receipt: a sprite call the recorder is about to write as command `cmd` of slice `slice` under camera tag `tag`
// (ctr_neonx_m0b.inc nxResolveSpriteMid, in a G95 interval). A head only for a skull's own normal Draw, in view 0 of
// this executed Step's composed frame, in turn 2, landed, drawing its own sprite's frame at its origin at some alpha,
// and only its first such call this frame; else nothing (every other draw). Another skull's STAGED head is spent: its
// own Draw, the only one that can retire it, ended without doing so, so its slot is taken. (The final attack's ring
// draws far more live skulls a frame than there are heads; a skull drawn after the first heads' worth would get none
// and end as on PC, before clearing Top.)
static M0B_COLD void m0bRetireStage(M0b* m, const Renderer* renderer, const Instance* owner, const M0bRetireCall* call, uint32_t slice,
                                    uint32_t cmd, uint8_t tag) {
    const Runner* runner = renderer->runner;
    const VMContext* vm = runner != nullptr ? runner->vmContext : nullptr;
    const DataWin* dw = renderer->dataWin;
    if (owner->objectIndex != M0B_RETIRE_SKULL || vm == nullptr || vm->currentInstance != owner || m0bEventSelf(vm) != owner ||
        vm->currentEventType != EVENT_DRAW || vm->currentEventSubtype != DRAW_NORMAL || runner->viewCurrent != 0 || !m->live ||
        !m->composed || m->frame.held || m0bhHold.heldPass != 0 || m->retireTurn != 2 || m->retireTurnFrame != runner->frameCount ||
        !CtrM0b_landed(owner) || !(call->alpha > 0.0f) || dw == nullptr || 0 > owner->spriteIndex ||
        (uint32_t) owner->spriteIndex >= dw->sprt.count)
        return;
    const Sprite* s = &dw->sprt.sprites[owner->spriteIndex];
    if (call->tpag != Renderer_resolveTPAGIndex((DataWin*) dw, owner->spriteIndex, (int32_t) owner->imageIndex) ||
        call->ox != (float) s->originX || call->oy != (float) s->originY)
        return;
    M0bRetireHead* at = nullptr;
    for (uint32_t k = 0; M0B_RETIRE_HEADS > k; k++) {
        M0bRetireHead* h = &m->retireHead[k];
        if (h->state != M0B_HEAD_FREE && h->instance == owner->instanceId) return; // (its first call is its head)
        if ((h->state == M0B_HEAD_FREE || h->state == M0B_HEAD_STAGED) && at == nullptr) at = h;
    }
    if (at == nullptr) return;
    *at = (M0bRetireHead) { .instance = owner->instanceId, .slice = slice, .cmd = cmd, .frame = runner->frameCount,
                            .sprite = owner->spriteIndex, .state = M0B_HEAD_STAGED, .tag = tag, .image = owner->imageIndex,
                            .speed = owner->speed, .call = *call };
}

// The replay's confirmation (ctr_neonx_m0b.inc CtrNeonX_retireShown): command `cmd` of slice `slice`, a taken head's,
// was drawn on a Top camera.
static M0B_COLD void m0bRetireShown(M0b* m, uint32_t slice, uint32_t cmd) {
    for (uint32_t k = 0; M0B_RETIRE_HEADS > k; k++) {
        M0bRetireHead* h = &m->retireHead[k];
        if (h->state == M0B_HEAD_MARKED && h->slice == slice && h->cmd == cmd) h->state = M0B_HEAD_SHOWN;
    }
}
#else
// Without Neon-X no head is received (m0bRetireStage's one caller is its recorder), so none is marked.
static M0B_COLD bool nxRetireMark(uint32_t slice, uint32_t index, uint8_t tag, const M0bRetireCall* call, uint32_t color) {
    (void) slice, (void) index, (void) tag, (void) call, (void) color;
    return false;
}
#endif

// The destroy hook for a G95 skull: its head is taken (MARKED, the recorder's command marked for the replay)
// when its own Draw destroyed it in turn 2 with the pose the head call drew, landed, visible, with no animated frame,
// friction, gravity or path, its speed grown (m0bRuleRetire's TAKE) and the command still that call (nxRetireMark).
// Its motion and image from now are kept on the head. Any other destroy of it frees its head. No other copy or head changes.
static M0B_COLD void m0bRetireDestroyed(M0b* m, Runner* runner, const VMContext* vm, const Instance* inst) {
    M0bRetireHead* h = nullptr;
    for (uint32_t k = 0; M0B_RETIRE_HEADS > k && h == nullptr; k++) {
        M0bRetireHead* e = &m->retireHead[k];
        if (e->state == M0B_HEAD_STAGED && e->instance == inst->instanceId && e->frame == runner->frameCount) h = e;
    }
    if (h == nullptr) return;
    bool own = vm != nullptr && vm->currentInstance == inst && m0bEventSelf(vm) == inst && vm->currentEventType == EVENT_DRAW &&
               vm->currentEventSubtype == DRAW_NORMAL;
    const M0bRetireCall* c = &h->call;
    bool matched = m->retireTurn == 2 && bsState.bs != nullptr && bsPickGlobal(bsState.bs, runner, 1) == 2 && h->sprite == inst->spriteIndex &&
                   c->x == inst->x && c->y == inst->y && c->xs == inst->imageXscale && c->ys == inst->imageYscale &&
                   c->angle == (float) inst->imageAngle && c->alpha == inst->imageAlpha && inst->friction == 0.0f &&
                   inst->gravity == 0.0f && 0 > inst->pathIndex;
    if (m0bRuleRetire(own, matched, inst->visible, inst->spriteIndex, CtrM0b_landed(inst), inst->imageSpeed, h->speed, inst->speed) !=
            M0B_RETIRE_TAKE ||
        !nxRetireMark(h->slice, h->cmd, h->tag, c, inst->imageBlend)) {
        memset(h, 0, sizeof(*h));
        return;
    }
    // The depth of the slot it was drawn in (m0bRuleLingerDepth, as a lingering copy's), and its site.
    const Drawable* list = runner->cachedDrawables;
    ptrdiff_t count = arrlen(list), at = inst->drawRank;
    if (!(at >= 0 && count > at && list[at].type == DRAWABLE_INSTANCE && list[at].instance == inst)) {
        for (at = 0; count > at; at++) {
            if (list[at].type == DRAWABLE_INSTANCE && list[at].instance == inst) break;
        }
    }
    h->depth = m0bRuleLingerDepth(count > at, count > at ? list[at].depth : 0, inst->depth);
    h->order = count > at ? list[at].order : UTORDER_KEY(inst);
    h->object = (uint16_t) m0bSiteOf(m, inst);
    h->color = inst->imageBlend;
    h->imageNext = inst->imageIndex;
    h->stepX = inst->hspeed, h->stepY = inst->vspeed;
    h->speedNext = inst->speed;
    h->direction = inst->direction;
    h->state = M0B_HEAD_MARKED;
}

// A confirmed head's copy, where the skull was destroyed, with the look its head call drew and the frame its Draw left:
// one an instance. Its native motion is kept by instance: the first Step moves it by the instance's own hspeed and
// vspeed, each Draw after adds the speed its retiring Draw added.
static M0B_COLD void m0bRetireTake(M0b* m, const M0bRetireHead* h) {
    M0bRetireCopy* e = nullptr;
    for (uint32_t k = 0; M0B_RETIRE_COPIES > k; k++) {
        if (m->retireCopy[k].used && m->retireCopy[k].instance == h->instance) return;
        if (!m->retireCopy[k].used && e == nullptr) e = &m->retireCopy[k];
    }
    if (e == nullptr) return;
    ComposeLingerSnap snap;
    memset(&snap, 0, sizeof(snap));
    snap.x = h->call.x, snap.y = h->call.y;
    snap.image = h->imageNext;
    snap.angle = h->call.angle;
    snap.xscale = h->call.xs, snap.yscale = h->call.ys, snap.alpha = h->call.alpha;
    snap.blend = h->color;
    snap.sprite = h->sprite;
    snap.depth = h->depth;
    snap.instance = h->instance;
    snap.object = h->object;
    snap.landed = 1;
    int32_t slot = Compose_lingerTakeRetired(&m->pool, &m->frame, &snap);
    if (slot < 0) return;
    m->pool.copy[slot].retireOrder = h->order;
    float grow = h->speedNext - h->speed;
    *e = (M0bRetireCopy) { .instance = h->instance, .used = true, .stepX = h->stepX, .stepY = h->stepY, .speed = h->speedNext + grow,
                           .grow = grow, .direction = h->direction, .drawn = h->image };
}

// An executed Step's composed frame, before its Compose_lingerStep (a held frame runs no Step: nothing). global.mnfight
// other than 2 (or unknown) ends every draw-retired copy, motion and head. In turn 2, each head confirmed in the game
// frame just before is taken, and every head is then dropped; each live copy gets its Step's native motion, and the
// Draw after it its added speed (STEP_COMPUTE_COMPONENTS, the runner's own components from speed and direction).
static M0B_COLD void m0bRetireFrame(M0b* m, Bs* bs, Runner* runner) {
    if (m->frame.held) return;
    int32_t mn = bsPickGlobal(bs, runner, 1);
    m->retireTurn = mn;
    m->retireTurnFrame = runner->frameCount;
    if (mn != 2) {
        Compose_lingerEndRetired(&m->pool);
        memset(m->retireHead, 0, sizeof(m->retireHead));
        memset(m->retireCopy, 0, sizeof(m->retireCopy));
        return;
    }
    for (uint32_t k = 0; M0B_RETIRE_HEADS > k; k++) {
        if (m->retireHead[k].state == M0B_HEAD_SHOWN && m->retireHead[k].frame + 1 == runner->frameCount) m0bRetireTake(m, &m->retireHead[k]);
    }
    memset(m->retireHead, 0, sizeof(m->retireHead));
    uint32_t count = m->pool.count > COMPOSE_LINGER_MAX ? COMPOSE_LINGER_MAX : m->pool.count, seen = 0;
    for (uint32_t s = 0; count > s; s++) {
        const ComposeLingerCopy* c = &m->pool.copy[s];
        if ((c->state & (COMPOSE_LINGER_LIVE | COMPOSE_LINGER_RETIRED)) != (COMPOSE_LINGER_LIVE | COMPOSE_LINGER_RETIRED)) continue;
        for (uint32_t k = 0; M0B_RETIRE_COPIES > k; k++) {
            M0bRetireCopy* e = &m->retireCopy[k];
            if (!e->used || e->instance != c->instance) continue;
            Compose_lingerRetiredStep(&m->pool, s, e->stepX, e->stepY);
            Instance t;
            memset(&t, 0, sizeof(t));
            t.objectIndex = M0B_RETIRE_SKULL;
            t.instanceId = e->instance;
            t.speed = e->speed;
            t.direction = e->direction;
            STEP_COMPUTE_COMPONENTS(runner, &t);
            e->stepX = t.hspeed, e->stepY = t.vspeed;
            e->speed += e->grow;
            seen |= 1u << k;
            break;
        }
    }
    for (uint32_t k = 0; M0B_RETIRE_COPIES > k; k++) {
        if (!(seen >> k & 1u)) m->retireCopy[k].used = false;
    }
}

// The frame a draw-retired copy's retiring Draw drew (m0bRuleCopyImage), else its own image_index.
static M0B_COLD float m0bRetireDrawn(const ComposeLingerCopy* c) {
    const M0b* m = m0bState;
    if (m != nullptr && (c->state & COMPOSE_LINGER_RETIRED)) {
        for (uint32_t k = 0; M0B_RETIRE_COPIES > k; k++) {
            if (m->retireCopy[k].used && m->retireCopy[k].instance == c->instance) return m->retireCopy[k].drawn;
        }
    }
    return c->image;
}

#ifdef CTRPORT_FLIGHT_PLAY
// ===[ A held yellow shot's tail at its latched placement ]===
// (compose.h "a held yellow shot's tail"; play_change.h CtrPlay_tailLatch.) The play's tail is a real instance of the
// flight's declared transit object; its draws are the composer's, through m0bEntryOperands' tail operand, on every
// path that asks Compose_resolve. Here: the latch, the drop, and the copy's rows for the play's end.

// 1 + the slot of `inst`'s copy, 0 for none: the operand a tail's draws carry (ComposeOperands.tail).
static M0B_TAIL_CODE uint8_t m0bTailSlot(const Instance* inst) {
    for (uint32_t i = 0; m0bTails.count > i; i++)
        if (m0bTails.copy[i].count != 0 && m0bTails.copy[i].instance == (uint32_t) inst->instanceId) return (uint8_t) (i + 1u);
    return 0;
}

static M0B_TAIL_CODE void m0bTailFrame(ComposeFrame* f) {
    if (f->route == COMPOSE_ROUTE_COMPOSED && f->status == COMPOSE_FRAME_OK) f->tails = &m0bTails;
}

static M0B_TAIL_CODE void m0bTailClear(void) {
    memset(&m0bTails, 0, sizeof(m0bTails));
}

// `inst`'s default draw as the last composed frame's Draw made it: its own sprite frame at its own x and y (a Step
// before any motion: where that Draw had it), its site object (an object with draw rows or a per-draw site: none),
// and the operands the draw path gives (its proved box, its landing bit). Reads only (the box's note is put back).
static M0B_TAIL_CODE bool m0bTailAsk(Runner* runner, const Instance* inst, ComposeSite* site, ComposeOperands* op) {
    M0b* m = m0bState;
    const DataWin* dw = runner != nullptr ? runner->dataWin : nullptr;
    if (m == nullptr || !m->admitted || m->frame.status != COMPOSE_FRAME_OK || m->frame.route != COMPOSE_ROUTE_COMPOSED ||
        dw == nullptr || runner->renderer == nullptr)
        return false;
    uint32_t own = (uint32_t) inst->objectIndex;
    if (own >= COMPOSE_MAX_OBJECTS || (m->sited[own / 32u] >> (own % 32u) & 1u) != 0 || m0bSansSpeechInst(m, inst)) return false;
    if (0 > inst->spriteIndex || (uint32_t) inst->spriteIndex >= dw->sprt.count) return false;
    const Sprite* s = &dw->sprt.sprites[inst->spriteIndex];
    if (s->textureCount == 0 || s->tpagIndices == nullptr) return false;
    int32_t f = (int32_t) inst->imageIndex % (int32_t) s->textureCount;
    if (0 > f) f += (int32_t) s->textureCount;
    int32_t tpag = s->tpagIndices[f];
    site->object = (uint16_t) m0bRuleSiteOf(inst->siteObject, own);
    site->event = COMPOSE_EVENT_DRAW;
    site->call = COMPOSE_CALL_SPRITE;
    site->asset = m0bSpriteOf(m, tpag);
    memset(op, 0, sizeof(*op));
    op->instY = (float) inst->y;
    op->x = (float) inst->x;
    op->y = (float) inst->y;
    float r[4];
    uint32_t pend = m0bPendLast;
    uint32_t kind = m0bBoxKindOf(m0bSpriteBox(r, runner->renderer, tpag, (float) inst->x, (float) inst->y, (float) s->originX,
                                              (float) s->originY, (float) inst->imageXscale, (float) inst->imageYscale,
                                              (float) inst->imageAngle, (float) inst->imageAlpha));
    m0bPendLast = pend;
    op->boundsKind = (uint8_t) m0bRuleBounds(kind, r, true, 0.0f, 0.0f, op->bounds);
    op->landed = CtrM0b_landed(inst) ? 1 : 0;
    return true;
}

M0B_TAIL_CODE bool CtrPlay_tailLatch(Runner* runner, const Instance* inst) {
    M0b* m = m0bState;
    ComposeSite site;
    ComposeOperands op;
    ComposePiece pieces[COMPOSE_MAX_PIECES];
    uint16_t resolver = 0xFFFFu;
    uint32_t n = 0, slot = COMPOSE_TAILS_MAX, tops = 0;
    if (m0bTailAsk(runner, inst, &site, &op)) n = Compose_tailPieces(&m->frame, &site, &op, &m->cls, pieces, &resolver);
    for (uint32_t i = 0; n > i; i++) tops += pieces[i].panel == COMPOSE_PANEL_TOP;
    if (!tops || m0bTailSlot(inst) != 0) return false;
    for (uint32_t i = 0; COMPOSE_TAILS_MAX > i && slot == COMPOSE_TAILS_MAX; i++)
        if (m0bTails.copy[i].count == 0) slot = i;
    if (slot == COMPOSE_TAILS_MAX) {
        CtrLog_infoFile("M0B_SHOT_TAIL_FULL: room %d frame %d: no tail slot for shot %u\n", (int)runner->currentRoomIndex,
                        (int)runner->frameCount, (unsigned)inst->instanceId);
        return false;
    }
    ComposeTailCopy* c = &m0bTails.copy[slot];
    memset(c, 0, sizeof(*c));
    c->instance = (uint32_t) inst->instanceId;
    c->object = site.object;
    c->resolver = resolver;
    memcpy(c->pieces, pieces, n * sizeof(pieces[0]));
    c->count = (uint8_t) n;
    if (m0bTails.count <= slot) m0bTails.count = slot + 1u;
    m0bTails.gen = ++m0bTailGen;
    m->frame.tails = &m0bTails; // (the frame the Step reads; the next composed one gets it in m0bReactObjects)
    return true;
}

M0B_TAIL_CODE void CtrPlay_tailDrop(const Instance* inst) {
    uint8_t slot = m0bTailSlot(inst);
    if (slot == 0) return;
    memset(&m0bTails.copy[slot - 1u], 0, sizeof(m0bTails.copy[0]));
    while (m0bTails.count != 0 && m0bTails.copy[m0bTails.count - 1u].count == 0) m0bTails.count--;
    m0bTails.gen = ++m0bTailGen;
    M0b* m = m0bState;
    if (m != nullptr && m0bTails.count == 0) m->frame.tails = nullptr;
}

// The rows a copy's pieces show in room units under the frame's view: Top [top0, top1), Bottom from bottom0.
static M0B_TAIL_CODE bool m0bTailRows(const ComposeFrame* f, const ComposePiece* p, uint32_t n, CtrTailMap* map) {
    map->top0 = INFINITY, map->top1 = -INFINITY, map->bottom0 = INFINITY;
    bool top = false;
    for (uint32_t i = 0; n > i; i++) {
        float y0 = f->viewY + ((float) p[i].clipRect.y0 - p[i].dy) * f->cy;
        float y1 = f->viewY + ((float) p[i].clipRect.y1 - p[i].dy) * f->cy;
        if (p[i].panel == COMPOSE_PANEL_TOP) {
            top = true;
            if (map->top0 > y0) map->top0 = y0;
            if (y1 > map->top1) map->top1 = y1;
        } else if (map->bottom0 > y0) {
            map->bottom0 = y0;
        }
    }
    return top;
}

M0B_TAIL_CODE bool CtrPlay_tailMap(const Instance* inst, CtrTailMap* map) {
    const M0b* m = m0bState;
    uint8_t slot = m0bTailSlot(inst);
    if (m == nullptr || slot == 0 || !m->admitted || m->frame.status != COMPOSE_FRAME_OK || m->frame.route != COMPOSE_ROUTE_COMPOSED)
        return false;
    const ComposeTailCopy* c = &m0bTails.copy[slot - 1u];
    return m0bTailRows(&m->frame, c->pieces, c->count, map);
}
#endif
