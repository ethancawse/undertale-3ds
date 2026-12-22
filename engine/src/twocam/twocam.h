// Two-camera placement and clipping for the 3DS panels.
//
// A camera shows the game's PC image on one physical panel by a whole-pixel translation and a clip: PC pixel (x, y)
// is drawn at panel pixel (x + dx, y + dy), and only panel pixels inside clip are written. The display draws every
// draw of a frame through each camera that is on (unbinned, the GPU clips). A camera set is a general 3DS
// display interface: the composed Split battle groups build theirs from the composer's live place each frame
// (TwoCam_fromPlace), and any other consumer may
// build its own and hand it to the backend the same way.
//
// Spaces (compose.h, "Spaces"): PC image rows and columns are native pixels of the 320x240 application image. Top
// panel 400x240, the game rectangle columns [40, 360); bottom panel 320x240, columns [0, 320). The hinge's rows lie
// between the two panels in the stacked column (top row t is stacked row t, bottom row b is 240 + H + b).
//
// Files: this header, twocam.c, compose.c's Compose_cameraPlace and the console adapter
// (platform/3ds/diag/ctr_m0b_twocam.inc, platform/3ds/source/ctr_drawpath_twocam.inc) make up twocam. The
// specials code against the two hooks at the end and need no edits to these files.
#ifndef CTRPORT_TWOCAM_H
#define CTRPORT_TWOCAM_H

#include <stdbool.h>
#include <stdint.h>

#include "compose/compose.h"

#ifndef TWOCAM_MAX
#define TWOCAM_MAX 3 // cameras in one set: top and bottom, and one a special may add (a HUD pin's)
#endif
enum { TWOCAM_TOP = 0, TWOCAM_BOTTOM = 1, TWOCAM_EXTRA = 2 };
enum { TWOCAM_MASK_TOP = 1u, TWOCAM_MASK_BOTTOM = 2u, TWOCAM_MASK_EXTRA = 4u, TWOCAM_MASK_ALL = 7u };
enum { TWOCAM_PANEL_TOP = 0, TWOCAM_PANEL_BOTTOM = 1 }; // as COMPOSE_PANEL_TOP and COMPOSE_PANEL_BOTTOM
// Why CtrDrawpath_twocamUseCustom refused a custom set (CtrDrawpath_twocamCustomCause), besides a put's own
// CTR_PLACE_NO_* reason (16 and up): an earlier batch still open, the path's frame state (not a live camera frame of
// the application surface), a put in the top panel's side columns, or no camera with a pixel to draw.
enum { TWOCAM_CUSTOM_BUSY = 1, TWOCAM_CUSTOM_STATE, TWOCAM_CUSTOM_SIDE, TWOCAM_CUSTOM_EMPTY };

typedef struct {
    uint8_t on;       // 1: this camera draws this frame
    uint8_t panel;    // TWOCAM_PANEL_*
    int16_t dx, dy;   // panel = PC + (dx, dy), whole native pixels
    int16_t clip[4];  // x0, y0, x1, y1: the panel pixels it may write (x0 < x1 and y0 < y1 when on)
} TwoCamCamera;       // 14 bytes

typedef struct {
    uint8_t count;      // cameras in cam[] (2 for TwoCam_fromPlace's sets; at most TWOCAM_MAX)
    uint8_t drawHookOn; // 1: this frame's draws go to TwoCam_drawHook. Only TwoCam_frameHook sets it; every frame
                        // starts with 0, and a frame with 0 never calls the draw hook (the draw path's cost: one load
                        // and one branch a draw, no call)
    uint8_t reserved[2];
    TwoCamCamera cam[TWOCAM_MAX];
} TwoCamPair;           // 46 bytes. Two sets are the same set when their bytes are (a backend compares them whole)

// The zero-special set of a composed Split frame (arm 1a), from the composer's camera place this frame
// (Compose_cameraPlace). Rules:
//   - at rest (the frame does not ride), in both spaces: the line row L = the larger of the lift and the frame's line,
//     held in [0, 240), and the arena's first row A = the lift under a close seam (the composer shows the seam's gap
//     rows on both panels), else L. The top camera is the band's place (dx 40, dy bandDy) on top panel rows
//     [0, bandDy + L): every PC row above L, the rows above PC row 0 included. The bottom camera is the arena's place
//     (dx 0, dy arenaDy = -lift) on bottom panel rows [A - lift, arenaY1): PC rows [A, 240). (The tall space's
//     lift alone would put the band's rows under the lift, the enemy's, on the bottom panel over the arena; the
//     composer cuts a band draw at the line, and the arena's classes at the lift are U2's specials);
//   - riding on the stacked column (a ONE or ONE_FROM phase on the top side): the top camera is the column's place
//     (dy columnDy = 240 + hinge - lift) on the whole top game rectangle, the bottom camera the arena's on rows
//     [0, arenaY1): one continuous stacked image, the hinge's rows hidden between;
//   - at the one-panel place on the top panel: the column's camera alone; the bottom camera is off;
//   - a whole frame (place->whole: the scene's default is the identity, a battle's entry composed in its room), not
//     riding: the identity's camera alone on place->gamePanel (top: dx 40, dy 0 on the top game rectangle; bottom:
//     dx 0, dy 0 on the whole bottom panel), the other off. Never the band/arena split: the scene has no line, and
//     a moving plane's offset (the SOUL drop's) is a draw's, never the camera's.
// A camera whose clip comes to no row is off. Writes *out whole.
void TwoCam_fromPlace(const ComposeCameraPlace* place, TwoCamPair* out);

// The cameras that are on, as a TWOCAM_MASK_* word.
static inline uint8_t TwoCam_onMask(const TwoCamPair* pair) {
    uint8_t m = 0;
    for (uint32_t i = 0; pair->count > i && TWOCAM_MAX > i; i++) m |= (uint8_t) (pair->cam[i].on ? 1u << i : 0u);
    return m;
}

// ===[ Hooks for the specials (U2) ]===
// Both are weak: a build without the specials' unit has neither, and the adapter then draws every draw through every
// camera that is on. Neither may draw, change game state or keep a pointer it is given past the call.
//
// Planes beside the two cameras (the HUD's and the floor's bottom dy 0, a fill's top dy 0, an enemy's landed place, a
// ghost's, a grid's) are not cameras of their own: a draw's answer moves one of the cameras that draw it (moved, dx,
// dy, panel) and clips it (clipped, clip) for that draw alone. So a frame keeps two cameras (three with a HUD pin's),
// and a draw is drawn as many times as its answer has cameras, never once per plane of the scene (per-draw
// overrides over TWOCAM_MAX 6, the cheaper of the two on the draw path).
//
// The frame's hook: called once a composed frame, after TwoCam_fromPlace, before the frame's first draw. It may change
// the set (switch a camera off or on, move one, add TWOCAM_EXTRA and raise count): the HG one-panel switch, a HUD
// pin's camera. It sets pair->drawHookOn to 1 only for a frame with a draw-level special (the flag comes in 0).
// `place` and `frame` are the composer's for this frame (read only). It returns false for a frame the cameras cannot
// draw (the frame stays on today's per-draw route), with the class in *why (TWOCAM_REFUSE_*, never NONE); the adapter
// counts and logs every refused frame by class.
enum {
    TWOCAM_REFUSE_NONE = 0,
    TWOCAM_REFUSE_GROUP_FADE = 1,   // a group target's fading copies
    TWOCAM_REFUSE_REPEAT = 2,       // REPEAT or mirror pieces
    TWOCAM_REFUSE_TWO_ENDPOINT = 3, // a two_endpoint row is on
    TWOCAM_REFUSE_OTHER = 4,
    TWOCAM_REFUSE_CLASSES = 5,
};
bool TwoCam_frameHook(TwoCamPair* pair, const ComposeCameraPlace* place, const ComposeFrame* frame, uint8_t* why) __attribute__((weak));

// A frame's set, as every consumer starts it: TwoCam_fromPlace, drawHookOn 0, then the frame hook when one is linked.
// drawHookOn stays 1 only where a draw hook is linked too. False when the frame hook refused the frame (*why its class;
// TWOCAM_REFUSE_OTHER if the hook named none); else true and *why TWOCAM_REFUSE_NONE.
bool TwoCam_beginFrame(const ComposeCameraPlace* place, const ComposeFrame* frame, TwoCamPair* out, uint8_t* why);

// One draw, as the adapter hands it to the draw hook. Its operands and its instance's landed bit are asked for, not
// handed over: only a rule that needs them calls the three functions, so a draw whose answer is its object's pays for
// none of it.
typedef struct TwoCamDrawSite TwoCamDrawSite;
struct TwoCamDrawSite {
    ComposeSite site;         // as the composer's: object (or COMPOSE_NO_OBJECT), event, call (COMPOSE_CALL_*), asset
    const void* instance;     // the drawing instance (Instance*), or NULL
    int32_t tpag;             // a sprite or part draw's texture page item, else -1
    float x, y;               // the call's position, room units (the first corner of a shape or a rectangle)
    void* ctx;                // the adapter's, for the three below
    // The draw's ComposeOperands as Compose_resolve would be given them (instY, x, y, bounds and kind, quad, landed,
    // excursion). False, *out untouched: the adapter has none for this draw (answer as for UNKNOWN bounds).
    bool (*operands)(const TwoCamDrawSite* site, ComposeOperands* out);
    uint8_t (*landed)(const TwoCamDrawSite* site); // the instance's landed bit ("The top copy of a hazard"); 0 without one
    void (*land)(const TwoCamDrawSite* site);      // set it (a draw that was whole on a landing piece)
    // 1: the adapter asks ahead of the draw (a run's batch or position, S1 "one count a draw"): answer as for any
    // other ask, but count nothing. The adapter credits the answer's placement (reserved2[1]) through TwoCam_seenHook
    // once for each position it then draws under the cameras; a position handed back goes the full way and is
    // counted by its own ask (ahead 0).
    uint8_t ahead;
};

// The draw hook's answer. The adapter sets mask to the cameras that are on, clipped, moved and fill to 0, extend to
// COMPOSE_EXTEND_NONE and alpha to 255 before the call. A camera past pair->count never draws: a special that answers
// TWOCAM_MASK_EXTRA raises count to 3 in its frame hook first (cam[2] may stay off; moved and clipped then give it
// its place for the draw).
typedef struct {
    uint8_t mask;             // TWOCAM_MASK_*: the cameras that draw it (0: no camera draws it)
    uint8_t clipped;          // bit per camera: clip[i] replaces camera i's clip for this draw alone
    uint8_t moved;            // bit per camera: dx[i], dy[i] and panel[i] replace camera i's for this draw alone
    uint8_t fill;             // bit per camera: camera i draws a COMPOSE_OP_FILL of its clip (the override when clipped)
                              // in the call's colour, not the translated draw (a cover row's fill)
    int16_t clip[TWOCAM_MAX][4];
    int16_t dx[TWOCAM_MAX], dy[TWOCAM_MAX];
    uint8_t panel[TWOCAM_MAX];  // TWOCAM_PANEL_*
    uint8_t extend[TWOCAM_MAX]; // COMPOSE_EXTEND_NONE, _REFLECT or _PANEL_BOTTOM: camera i draws the piece extended so
    uint8_t alpha[TWOCAM_MAX];  // 255, or less on a fading plane: the draw's own alpha times alpha / 255
    uint8_t route;            // 1: this draw is not the cameras' (mask is not read): the adapter draws it through the
                              // composer's own pieces (Compose_resolve), in command order with the camera draws
    uint8_t reserved2[2];     // [0]: TWOCAM_KEEP_* (0 = never cache); [1]: placement id (0..31) of a counted answer,
                              // 0xFF none (TwoCam_askDraw presets 0xFF; the hook writes it on every return)
} TwoCamDrawAnswer;           // 52 bytes

// Fast-path levers: on by default in a twocam build; a compose_m0b_fastrow bit turns one off for A/B
// (lab registry tools/analysis/fastrow_bits.json). H3 without H2 is not a shipping configuration (its fills run with no
// single-draw reuse), so H2's off bit turns H3 off too.
//   H2: the per-frame site -> placement -> mask table in m0bTcLean (skips the M0bTcDraw clear and askDraw)
//   H3: the batch/RunAt fast cache and moved/clipped custom sets
enum {
    TWOCAM_LAB_H3_OFF = 16384u,
    TWOCAM_LAB_H2_OFF = 32768u, // and H3
};
// More levers, GATE40 and ASGKEEP: off in a twocam build until the lab
// key compose_twocam_h9 turns one on (1 GATE40, 2 ASGKEEP; ctr_m0b_twocam.inc m0bTcH9Set), so a row's two arms are one
// package. The values below are TwoCam_labOn's own bits, not a key's (no fastrow bit switches them).
//   GATE40:  In a camera frame on Old, the fine sprites' gate (utaTakes, ctr_renderer.c) opens after a frame of
//            40 held calls instead of 80 (dpTwocamGate40, ctr_drawpath_twocam.inc). The gate never changes a pixel.
//   ASGKEEP: A held run of fine draws stays open across a change of the cameras' set that a run's batch asks
//            (the runner names one for the call): the held batches are drawn under the outgoing set as before, then
//            the run is open again with no vertices (dpTwocamKeepOpen). A single draw's change keeps nothing.
enum {
    TWOCAM_LAB_H9_GATE40 = 2048u,
    TWOCAM_LAB_H9_ASGKEEP = 8388608u,
};
// The ink-free arm (the lab key compose_twocam_inkfree, ctr_m0b_twocam.inc
// m0bTcInkFreeSet): one more of TwoCam_labOn's bits, off until the key asks. No camera is dual (the draw path's
// dpTwocamBuild and CtrDrawpath_twocamCustomIn), so every draw takes its camera's put of unknown ink and no draw's ink
// is asked. It can move a pixel by a last bit at corners and under the projection's put, so it is a Split look
// question: lab and -pt builds only, and the release form's test of it is the constant 0 (ctr_drawpath_twocam.inc).
enum { TWOCAM_LAB_INKFREE = 4096u };
// What the hunt #9 levers did since the last m0btc-h9 line (TwoCam_labCount; the adapter's report reads and zeroes).
enum {
    TWOCAM_LAB_COUNT_GATE40,   // frames the gate opened that the 80-call gate would have left closed
    TWOCAM_LAB_COUNT_KEEP_ASK, // sets replaced during a run's batch call (CtrUtk_batchAt/Inst), lever on, a set in force
    TWOCAM_LAB_COUNT_KEPT,     // of those, runs left open
    TWOCAM_LAB_COUNT_REHELD,   // a run's empty batch held again after a sprite that drew nothing (asgEnd)
    TWOCAM_LAB_COUNTS
};
enum {
    TWOCAM_KEEP_NONE = 0u,
    TWOCAM_KEEP_SITE = 1u,
    TWOCAM_KEEP_LANDED = 2u,
    TWOCAM_KEEP_OBJWIDE = 4u,
    TWOCAM_KEEP_REFLECT = 8u,
    TWOCAM_KEEP_UNLANDED = 16u,
    TWOCAM_KEEP_MARGIN = 32u, // the answer holds only while the draw's top is below the view's top + 2.5 rows (margin guard)
    // (always with MARGIN) the placement has a stay twin, which a draw whose box holds the whole view takes: the answer
    // holds only for a draw whose box does not (the adapter proves its top below the view's top, as the margin's row)
    TWOCAM_KEEP_STAY = 64u,
};
// TwoCam_ruleHook's rule. EXCURSION (H19 EXC_LEAN, Compose_specRule's): branch 0 is the draw whose Step sample is not
// active, branch 1 the active one; each answers its placement whatever the draw's row or box. Its draws are a tracked
// object's, whose operand only the adapter's own sprite draw of the current Step sample can prove (ctr_m0b_twocam.inc
// m0bTcLeanExc); `stay` and `wait` then name what the adapter proves of the draw first, and marginMask is both
// branches in a scene with declared margins (a draw wholly above the view may have the band's answer).
enum { TWOCAM_RULE_INSTANCE_ROW = 1, TWOCAM_RULE_CALL_BOUNDS = 2, TWOCAM_RULE_EXCURSION = 3 };
typedef struct {
    uint8_t kind;     // TWOCAM_RULE_*
    uint8_t callWide; // 1: asset-independent for (object, event, call)
    uint8_t straddle; // CALL_BOUNDS: straddle branch active
    uint8_t marginMask; // bit b: branch b's answer holds only under the margin guard (top below viewY + 2.5 rows)
    uint8_t stay;     // EXCURSION: bit b, branch b's placement has a stay twin (its answer holds for a draw that does not
                      // hold the whole view)
    uint8_t wait;     // EXCURSION: bit b, branch b's placement waits on the instance's landing (its answer holds for a
                      // landed instance)
    uint8_t pad[2];
    uint8_t mask[4];  // plain camera mask per branch; only [0] (at/below line0) and [1] (above) are filled (Compose_specRule)
    uint8_t place[4]; // placement id (0..31) per branch, as mask
    float line0;
    float line1;
} TwoCamFastRule;
typedef struct {
    uint8_t ok;
    uint8_t landedMask;   // plain landed camera mask (0 if landed is pieced/custom)
    uint8_t unlandedMask; // plain unlanded camera mask (non-zero when ok == 1)
    uint8_t pad;
    int32_t minLandRow;   // min(clip[1] - dy) across LANDS cameras (1000000 if no LANDS camera)
} TwoCamLatchInfo;
extern uint32_t TwoCam_labOff; // the levers' off bits in force (TWOCAM_LAB_*_OFF; 0: H2 and H3 on)
extern uint32_t TwoCam_labOn;  // the levers' on bits in force (TWOCAM_LAB_H9_*; 0: none)
// The H9 bits this build has code for (ctr_renderer.c's ASG_H9 block; twocam.c's weak 0 where it is compiled out: New
// and probe builds lack the gate; timing, forced-split and release-form builds both). The adapter's lines name a bit
// in TwoCam_labOn that is not here "(compiled out)".
extern const uint32_t TwoCam_labBuilt;
extern uint32_t TwoCam_labCount[TWOCAM_LAB_COUNTS];
// The scalar fine draw (ctr_renderer.c's ssUpright): on in a
// two-camera build. The ini key compose_twocam_h10 = 0 turns it off (TwoCam_h10Off 1) to compare both ways in one
// package; 1 turns it on again. TwoCam_h10Built is 1 where the build has its code (ctr_renderer.c), else twocam.c's 0.
extern uint8_t TwoCam_h10Off;
extern const uint8_t TwoCam_h10Built;
// The counts since the last m0btc-h10 line (TwoCam_h10Count; the adapter's report reads and zeroes): ssUpright's
// answers by answer + 1 (the old path, the full way, drawn or out of view), then its key table's asks and fills.
enum {
    TWOCAM_H10_OLD,
    TWOCAM_H10_FULL,
    TWOCAM_H10_DRAWN,
    TWOCAM_H10_KEY_ASKS,
    TWOCAM_H10_KEY_FILLS,
    TWOCAM_H10_COUNTS
};
extern uint32_t TwoCam_h10Count[TWOCAM_H10_COUNTS];
extern uint32_t TwoCam_h11Off; // the h11 levers' off bits (1 mixed seam copies, 2 turned in-view; 0: both on)
void TwoCam_seenHook(const uint16_t add[COMPOSE_MAX_PLACEMENTS]) __attribute__((weak));
bool TwoCam_ruleHook(const TwoCamPair* pair, const ComposeSite* site, TwoCamFastRule* out) __attribute__((weak));
bool TwoCam_latchHook(const TwoCamPair* pair, uint32_t place, TwoCamLatchInfo* out) __attribute__((weak));

// The draw hook: called for each draw of a composed frame before it is drawn (for a run's batch, once a position, in
// order; positions with equal answers stay one batch). Leave *answer as given to draw it through every camera.
void TwoCam_drawHook(const TwoCamPair* pair, const TwoCamDrawSite* site, TwoCamDrawAnswer* answer) __attribute__((weak));

// The draw path's question for one draw: NULL (draw it through every camera that is on) unless this frame's
// drawHookOn is set; then the draw hook's answer in *answer. `site` fills the draw's TwoCamDrawSite from `ctx` and is
// called only then, so a frame without a draw-level special builds no site and makes no call.
typedef void (*TwoCamSiteFn)(void* ctx, TwoCamDrawSite* site);
const TwoCamDrawAnswer* TwoCam_askDraw(const TwoCamPair* pair, TwoCamSiteFn site, void* ctx, TwoCamDrawAnswer* answer);
static inline __attribute__((always_inline)) const TwoCamDrawAnswer* TwoCam_drawAnswer(const TwoCamPair* pair, TwoCamSiteFn site,
                                                                                       void* ctx, TwoCamDrawAnswer* answer) {
    if (__builtin_expect(pair->drawHookOn == 0, 1)) return (const TwoCamDrawAnswer*) 0;
    return TwoCam_askDraw(pair, site, ctx, answer);
}

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(TwoCamCamera) == 14, "TwoCamCamera layout");
_Static_assert(sizeof(TwoCamPair) == 4 + 14 * TWOCAM_MAX, "TwoCamPair layout"); // (46 at TWOCAM_MAX 3; a lab -D cap up to 8)
_Static_assert(sizeof(TwoCamDrawAnswer) == ((7 + 15 * TWOCAM_MAX + 1) & ~1), "TwoCamDrawAnswer layout"); // (52 at 3)
_Static_assert(TWOCAM_MAX >= 3 && TWOCAM_MAX <= 8, "TWOCAM_MAX: TOP, BOTTOM and EXTRA, a camera a bit of a uint8_t mask");
#endif

#endif // CTRPORT_TWOCAM_H
