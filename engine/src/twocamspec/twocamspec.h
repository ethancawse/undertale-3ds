// Special draw placement for a two-camera Split frame.
//
// A camera shows PC's image on a panel by a whole-pixel translation and a clip (engine/src/twocam/twocam.h). What a
// camera pair cannot do by itself is place one draw differently from another: the enemy on the top panel and the box
// on the bottom one where their PC rows overlap, the HUD's rows unlifted, a hazard's top copy only once it has
// landed, a fade over both panels whole. The composer's declarations already say all of that, per scene, as
// placements (compose.h): a placement is a list of pieces, and a piece is a panel, an offset and a clip, which is a
// camera with an override. So the specials have no declaration vocabulary and no table of their own. Each frame:
//
//   TwoCamSpec_frame   reads the composed frame's own placement table (ComposeFrame.placements, pieces). Every
//                      placement a draw can get this frame (Compose_framePlaces) is a few planes: a panel, an offset
//                      and a clip each. It makes the frame's cameras from those planes (the ones most draws of the
//                      frame before had, at most TWOCAM_MAX; the incoming set splits PC's rows at the line, which is
//                      no placement's clip), and every placement's ready TwoCamDrawAnswer: which cameras draw it,
//                      and for a plane that is no camera its clip and, where it is at another place than the camera,
//                      its panel and offset. A draw whose planes are all cameras is its mask alone: a camera draw. A
//                      placement with a piece no camera can show (a group target's, a repeated or mirrored piece,
//                      more than TWOCAM_MAX places) is marked with its class: its draws go the composer's per-draw
//                      route (below), each one, and the frame stays the cameras'.
//   TwoCamSpec_draw    asks the composer which placement a draw has (Compose_specPlace: the composer's own chain
//                      walk, so the two cannot disagree) and copies that placement's answer. A site whose rows answer
//                      every draw of its key alike is asked once a frame. The draw's operands (its bounds, its
//                      instance's row) are built only for a draw whose rule reads them.
//
// The mechanisms, each a property of pieces and none of a fight:
//   - per-object panel mask: a placement's pieces are on some cameras and not on others;
//   - the HUD camera: a piece on the bottom panel at offset 0 beside a lifted arena (the every-room call_bounds row at
//     the seam picks it per draw): a camera of its own where the frame has one free, else a camera moved for that draw;
//   - the landed latch: GATED and LANDS pieces (compose.h, "The top copy of a hazard"), by the composer's own rule;
//   - a writer's panel: its call_bounds row at the line, per draw;
//   - the one-panel switch: at a one-panel place a placement's pieces are where the frame's ride put them, so a draw's
//     cameras are that frame's and never the rest frame's (the answers are built again every frame);
//   - reflect and panel_bottom: the answering row's `extend`, handed on with the answer;
//   - the view's top edge: a top-panel piece's own clip (a band piece starts at PC row 0) is its plane's, never a
//     camera's that shows the rows above PC row 0 too. A hazard's top copy that the hazard directions continue upward keeps
//     the rows its piece has, a declared margin's draw (wholly above PC row 0) gets the band's open piece (the
//     composer's margin answer), and a draw across PC row 0 keeps its ordinary placement, cut there.
//     The cameras add no clip of their own and do not open the band for a draw that crosses row 0.
//
// The per-draw route: an answer whose route byte is 1 (TWOCAMSPEC_ROUTE) is not the cameras': the adapter draws that
// one draw through Compose_resolve's pieces as today's route does, in command order with the camera draws.
// It is today's cost for that draw, so only a placement no camera set can show takes it,
// and every such draw is counted by class (TwoCamSpecFrame.routed).
//
// A draw without a placement (the composer sends it the existing way inside a camera frame) is asked with no site:
// its answer is the incoming set's cameras (TwoCam_fromPlace's, each PC row on one panel), seated on the frame's
// like any placement's planes. Never "every camera that is on": two of the frame's cameras can be planes of one panel.
//
// Everything here is presentation: it reads the frame and the draw, and writes only its own frame state and, through
// the caller's `land`, the instance's landed bit (which no game code reads). On the console it is late text's
// .text_twocamspec.
#ifndef CTRPORT_TWOCAMSPEC_H
#define CTRPORT_TWOCAMSPEC_H

#include <stdbool.h>
#include <stdint.h>

#include "compose/compose.h"
#include "twocam/twocam.h"

// The composer's two answers the specials read are compose.h's: Compose_framePlaces and Compose_specPlace
// ("The placements a two-camera display's specials read").

// ===[ The frame ]===

// Why a draw is not the cameras' but the composer's per-draw route's. Classes 1-7 are a placement's this frame (its
// pieces'); DYNAMIC, REFUSED and BARE are a draw's.
enum {
    TWOCAMSPEC_ROUTE_CAMERAS = 0,
    TWOCAMSPEC_ROUTE_GROUP = 1,    // a group target's piece (a plane that fades as one picture)
    TWOCAMSPEC_ROUTE_REPEAT = 2,   // a piece that repeats its call (rev 19)
    TWOCAMSPEC_ROUTE_MIRROR = 3,   // a seam mirror piece
    TWOCAMSPEC_ROUTE_FRACTION = 4, // a piece at an offset that is not whole pixels
    TWOCAMSPEC_ROUTE_WIDE = 5,     // more places than TWOCAMSPEC_PLACE_PLANES
    TWOCAMSPEC_ROUTE_PASS = 6,     // a table piece that is not a translation or a fill
    TWOCAMSPEC_ROUTE_DYNAMIC = 7,  // a two-endpoint row's draw past its `from`: pieces at the draw's own offset
    TWOCAMSPEC_ROUTE_REFUSED = 8,  // a draw the composer refuses (an excursion operand over 1): its answer is the composer's
    TWOCAMSPEC_ROUTE_BARE = 9,     // a rule reads the draw's operands and the adapter has none for it (site->operands false)
    TWOCAMSPEC_ROUTES = 10,
};

// One placement's answer.
typedef struct {
    TwoCamDrawAnswer answer; // as the draw hook gives it (extend left NONE: the draw's row says)
    uint8_t gated;   // bit per camera: it waits for the instance's landed bit (COMPOSE_PIECE_GATED)
    uint8_t lands;   // bit per camera: a draw whole on it lands its instance (COMPOSE_PIECE_LANDS)
    uint8_t route;   // TWOCAMSPEC_ROUTE_*: not CAMERAS: its draws go the per-draw route (answer: mask 0, route 1)
    uint8_t count;   // cameras used
} TwoCamSpecAnswer;  // 56 bytes (TWOCAM_MAX 3)

// A placement's planes at most (TWOCAM_MAX as shipped). A lab build with more cameras (-DTWOCAM_MAX, twocam.h) keeps
// it, so a placement's answer is the same at every cap and no draw's mask has more than three cameras.
#define TWOCAMSPEC_PLACE_PLANES 3

#define TWOCAMSPEC_MEMO 64 // a frame's remembered site answers (direct mapped)

// What turned the draw hook on (TwoCamSpecFrame.hookWhy), for the cost report.
enum {
    TWOCAMSPEC_HOOK_MASK = 1,    // a reachable placement is not on every camera that is on (band against arena, the HUD)
    TWOCAMSPEC_HOOK_CLIP = 2,    // ... has a clip of its own on a camera
    TWOCAMSPEC_HOOK_MOVED = 4,   // ... is at another place than its camera
    TWOCAMSPEC_HOOK_LATCH = 8,   // ... has a GATED or LANDS piece
    TWOCAMSPEC_HOOK_FADE = 16,   // ... fades draw by draw
    TWOCAMSPEC_HOOK_FILL = 32,   // ... is a fill
    TWOCAMSPEC_HOOK_EXTEND = 64, // a row that extends its calls is on
    TWOCAMSPEC_HOOK_ROUTE = 128, // ... goes the per-draw route, or a two-endpoint row is on
    TWOCAMSPEC_HOOK_TODAY = 256, // a draw without a placement is not every camera that is on, as it is
};

// Why a draw's operands were built (TwoCamSpecFrame.operands[]), for the cost report.
enum {
    TWOCAMSPEC_OPERANDS_ROW = 0,    // a row of the draw's key reads them (instance_row, call_bounds, cover, an excursion)
    TWOCAMSPEC_OPERANDS_STAY = 1,   // the placement has a stay twin
    TWOCAMSPEC_OPERANDS_MARGIN = 2, // the margin question (TWOCAMSPEC_MARGIN_REACH)
    TWOCAMSPEC_OPERANDS_LATCH = 3,  // a hazard's draw whose instance has not landed
    TWOCAMSPEC_OPERANDS_WHYS = 4,
};

typedef struct {
    const ComposeFrame* frame; // the frame the answers are of (the caller's, alive until its next TwoCamSpec_frame)
    uint32_t reach;     // Compose_framePlaces: the placements with an answer
    uint32_t marginAsk; // bit per placement that shows a draw wholly above PC row 0 otherwise than the band's does
    uint32_t routes;    // bit per TWOCAMSPEC_ROUTE_* class a reachable placement has this frame (DYNAMIC: a two-endpoint row is on)
    uint8_t ok;         // 1: a composed Split frame with a placement table: the cameras draw it
    uint8_t drawHookOn; // 1: some draw of the frame needs TwoCamSpec_draw
    uint8_t margin;     // 1: the scene has declared margins
    uint8_t planes;     // the cameras that are planes of the frame's placements (0: the incoming set stayed)
    uint8_t cap;        // the cameras the frame's planes may take: 3..TWOCAM_MAX (0, as it starts: 3). Kept across frames
    uint16_t hookWhy;   // TWOCAMSPEC_HOOK_*
    uint8_t tablePlaces; // the table `seen` counts: its placements
    float marginY;      // a draw whose position is above this room line is asked with its bounds (a margin's draw)
    const void* table;  // ... and its scene's interval
    uint32_t epoch;     // ... and the last camera frame's ComposeFrame.epoch (the frame before is the one with the epoch before)
    uint32_t offView;   // the table's placements that had a plane the PC view never reaches, the frame before (tcsCameras)
    TwoCamPair base;    // the set as it came in (TwoCam_fromPlace's)
    TwoCamDrawAnswer today; // a draw without a placement: base's cameras on this frame's set
    uint16_t seen[COMPOSE_MAX_PLACEMENTS]; // draws answered with each placement so far (read and cleared by the next frame)
    TwoCamSpecAnswer answer[COMPOSE_MAX_PLACEMENTS];
    struct {
        uint32_t key;    // Compose_siteKey
        uint16_t object; // COMPOSE_NO_OBJECT with flags 0xFFFF: empty
        uint16_t flags;  // Compose_specPlace's, the extend included
        uint32_t place;
    } memo[TWOCAMSPEC_MEMO];
    // counters of this frame's draws (the caller's log and the cost report read them)
    uint32_t draws, memoHits, placeAsks, operands[TWOCAMSPEC_OPERANDS_WHYS], landings, margins;
    uint32_t todays; // draws asked without a site (not in draws)
    uint32_t routed[TWOCAMSPEC_ROUTES]; // draws sent the per-draw route, by class ([0] unused)
} TwoCamSpecFrame;

// The frame's answers. `pair`: the zero-special set (TwoCam_fromPlace) of this frame. It gets its cameras from the
// frame's planes (or stays as it came), drawHookOn, and count 3 when a third camera is one (EXTRA is off when only a
// placement's override needs it). False: no composed Split frame (nothing of *s but ok is meaningful, and the caller
// draws it the existing way).
bool TwoCamSpec_frame(TwoCamSpecFrame* s, TwoCamPair* pair, const ComposeFrame* frame);

// One draw's answer, into *answer (as the adapter preset it). A draw of a frame TwoCamSpec_frame refused is not asked.
// `site` NULL: a draw without a placement (above).
void TwoCamSpec_draw(TwoCamSpecFrame* s, const TwoCamPair* pair, const TwoCamDrawSite* site, TwoCamDrawAnswer* answer);

// The state of the linked hooks (TwoCam_frameHook and TwoCam_drawHook are this unit's): the last frame's, for the
// adapter's log and counters.
const TwoCamSpecFrame* TwoCamSpec_last(void);

// A lab build's cap on the linked hooks (the ini line compose_twocam_cap; it prices cap 3 against cap 5 and the
// specials off from one package). 3..TWOCAM_MAX: the cameras a frame's planes may take (below 3 as 3, above
// TWOCAM_MAX as TWOCAM_MAX). 0: the specials are off: the frame hook leaves the zero-special set as it came and the
// draw hook off, which is a build without this unit (every draw through every camera that is on). Never called: 3.
void TwoCamSpec_cap(int32_t cap);

// A reaction child's ask answered from the frame's facts, for the linked hooks' frame (exfuse5198; Neon-X's nxReactAsk
// under NH_R11_REACT): the answer TwoCam_askDraw would give the draw, without asking. TwoCamSpec_reactPlace: 0 with the
// key's fact (Compose_reactPlace's, kept for the frame), else nonzero (ask). TwoCamSpec_reactAsk: the outcome for the
// draw's operands (an ask ahead of the draw), 0 to ask. TwoCamSpec_reactCommit: the ask's counters and *answer, as
// TwoCam_askDraw and TwoCamSpec_draw make them for that outcome.
enum { TWOCAMSPEC_REACT_TABLE_ROUTE = 1, TWOCAMSPEC_REACT_DYNAMIC, TWOCAMSPEC_REACT_ANSWER };
uint32_t TwoCamSpec_reactPlace(const ComposeFrame* frame, const ComposeSite* site, uint32_t* fact);
uint32_t TwoCamSpec_reactAsk(const ComposeFrame* frame, const TwoCamDrawSite* site, uint32_t fact);
void TwoCamSpec_reactCommit(const TwoCamPair* pair, uint32_t fact, uint32_t outcome, TwoCamDrawAnswer* answer);
#ifdef CTRPORT_TARGET_O3DS
// The identity entry (Old's builds). The adapter asks it for the next frame hook only
// (TwoCamSpec_identity(true) right before TwoCam_beginFrame: the hook takes the ask whatever it does), for a frame its
// own scope selects (ctr_neonx_m0b.inc nxIdAsk). Taken when the frame is the composer's whole frame (place->whole, not
// riding: TwoCam_fromPlace's one camera at its panel's identity), the scene has no observers, group, entrant or
// reaction rows or native strike, and tcsCameras' nominated set holds that camera: the nominated set is then limited to
// it BEFORE any answer is seated (tcsSeat), so each other plane a placement has (the entry SOUL's moving top and bottom
// pieces) is that placement's own override (moved and clipped, on a slot that is off), through the unchanged draw hook
// and its seen counts. tcsCameras still runs whole, so the prior weights (seen) and the off-view history are kept, and
// the next frame nominates from them as it would have. Every placement keeps the panel, offset, clip, alpha and fill of
// each of its planes, so what reads those places alone (the margin question, the landing test, extend) is as it was.
// Refused, the frame is the specials' own, unchanged. TwoCamSpec_identityTaken: the last frame hook's frame was taken.
void TwoCamSpec_identity(bool ask);
// Prepare at most once, after camera certification. A failed preparation keeps the nominated frame.
void TwoCamSpec_identityWhen(bool (*ready)(void));
bool TwoCamSpec_identityTaken(void);
#endif

// The margin question: a draw wholly above PC row 0 of an object with a margin offer may have the band's answer. Only
// draws of a placement in marginAsk are asked it (with their bounds). Of those, a draw that is no sprite call only
// when its position is within this many native rows under the view's top (its position is in or at the edge of its
// box); a sprite call always (its origin can lie far outside its ink).
#define TWOCAMSPEC_MARGIN_REACH 64

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(TwoCamSpecAnswer) == sizeof(TwoCamDrawAnswer) + 4, "TwoCamSpecAnswer layout");
_Static_assert(TWOCAMSPEC_PLACE_PLANES <= TWOCAM_MAX, "a placement's planes are cameras");
#endif

#endif // CTRPORT_TWOCAMSPEC_H
