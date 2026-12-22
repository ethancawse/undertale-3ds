#ifndef CTR_TOUCH_ORIGINAL_H
#define CTR_TOUCH_ORIGINAL_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OT_TOP,
    OT_MENU,
    OT_CURSOR,
    OT_HUD,
    OT_FIGHT,
    // Sans's escape. The fake FIGHT is a button below until the escape is dropped; the
    // open box draws on top until then. Both, and the SOUL, continue onto the lower screen while it is dropped.
    OT_ESCAPE_FIGHT,
    OT_ESCAPE_BOX,
    // The stock battle box (its four borders and the controller's black fill), on top and faded with the turn; the
    // battle entry's flying SOUL, which glides on to the lower screen's FIGHT button. After Sans's, so theirs keep
    // their values.
    OT_BOX,
    OT_ENTRY,
    // The battle's writers (the box's text and every monster's speech: one object and Draw). Never returned by
    // CtrTouchOriginal_currentDraw: there a writer is the box's text (OT_MENU) while it was made at the ideal border's
    // top-left, else OT_TOP (speech, on the top with its bubble or monster). After the others, which keep their values.
    OT_TEXT,
    OT_TRIDENT,
    OT_MERCY_SHATTER,
    OT_HELD_BEAM_DRAW,
} CtrOriginalDrawRole;

typedef struct {
    float edge[4]; // left, top, right, bottom in room coordinates
} CtrOriginalBox;

// Developer setting, consumed on load or through an --ini override.
#ifdef CTRPORT_PLAYER_SHOTS
void CtrTouchOriginal_loadOpacity(const char* path);
bool CtrTouchOriginal_overrideOpacity(const char* line);
#endif
// The lower screen's frame's ink: full at the dialogue box, half at the trackpad field, by the fade.
float CtrTouchOriginal_opacity(void), CtrTouchOriginal_fieldOpacity(void); // ghost SOUL: CTR_BATTLETOUCH_AID_ALPHA
struct Runner; int32_t CtrTouchOriginal_fieldRects(const struct Runner* runner, bool twinDrawn, int32_t (*rects)[5]);
// padexit: the light the battle's outgoing cover left on the frame fieldRects gave this present, 1 for
// none: the frame's ink and the pen SOUL's take it (the cover's own draw goes below in the game's draw order).
float CtrTouchOriginal_coverLight(void);

#ifdef __3DS__
extern const char CtrTouchOriginal_padRefusal[];
#endif

// menuBox: the stock menu phase (mnfight 0). steering: the player can steer a SOUL this frame (the one lock signal).
typedef struct {
    bool menuBox, steering, needsVramProof;
} CtrOriginalScene;

// The turn as the lower screen follows it. The picture follows the scene or turn, never the
// moment: only input follows the lock.
typedef struct {
    bool field;      // the trackpad field: from the first steerable frame to the turn's end (the menu back), or, in a
                     // scene without buttons, to the scene's end
    bool buttons;    // the stock FIGHT/ACT/ITEM/MERCY row exists (it stays below for the whole fight)
    int16_t buttonY; // the row's top, room px
} CtrOriginalTurn;

// TWIN: the menu on the lower screen. TURN: the buttons and the dialogue box below, the rest of the turn on top. FIELD:
// the buttons below the trackpad field, the battle box on top. PAD: the field alone (a scene without buttons). ENTRY:
// the battle's entry, a black lower screen the flying SOUL glides on to (CtrTouchOriginal_place). ENTRY_BOX lands
// at the flier's own target on Bottom; OPENING_TURN is TURN with the battle SOUL still in that Bottom box.
typedef enum {
    OT_LAYOUT_STOCK, OT_LAYOUT_DARK_BOTTOM, OT_LAYOUT_WHOLE_BOTTOM,
    OT_LAYOUT_TWIN, OT_LAYOUT_PAD, OT_LAYOUT_INVISIBLE_PAD, OT_LAYOUT_TURN, OT_LAYOUT_FIELD, OT_LAYOUT_ENTRY,
    OT_LAYOUT_ENTRY_BOX, OT_LAYOUT_OPENING_TURN,
    OT_LAYOUT_HELD_BEAM,
} CtrOriginalLayout;

// The adapter supplies the encounter's active settings and whether it owns a usable lower target.
CtrOriginalLayout CtrTouchOriginal_layout(CtrOriginalScene scene, CtrOriginalTurn turn, int32_t stylus, bool gameBelow,
                                          bool targetReady);

struct Runner;
struct Renderer;
struct VMContext;
// z_battletouch.c, after each Step (CtrMidfight_afterStep): the turn now (sceneLive: a scene without buttons is still
// claimed), and the lower screen's choice, kept with the stylus's live state (BtLive). Without it no field latches and
// the layout reads STOCK: nothing is routed below.
CtrOriginalTurn CtrBattletouch_turn(struct Runner* runner, CtrOriginalScene scene, bool sceneLive);
void CtrBattletouch_setBelow(CtrOriginalLayout layout, CtrOriginalTurn turn);
CtrOriginalLayout CtrBattletouch_below(CtrOriginalTurn* turn);
// The top screen's battle box and SOUL opacity after this Step, 0 to 255 (CtrTouchOriginal_fadeStep), and whether this
// frame fades at all: the VRAM-proof groups keep the box (255) and their Bottom follows the layout alone (noFade).
void CtrBattletouch_setFade(uint8_t fade, bool noFade);
uint8_t CtrBattletouch_fade(void);
bool CtrBattletouch_noFade(void);
bool CtrBattletouch_hasLive(void); // the stylus's live state is allocated (the layouts above are kept)
// The stock battle phase (global mnfight: 0 the menu, 1 and 2 the enemy's turn, 3 the box's way back), -1 unknown.
int32_t CtrBattletouch_originalPhase(struct Runner* runner);

// origfade: one battle box. The top screen's box and SOUL fade in over the game's own resize at turn
// commit while the lower screen's text box resizes into the trackpad field, and the reverse at turn end. The next
// opacity (0 to 255) from the last one, read after each Step from the borders' own travel: no frame is added and the
// game clock is never held.
uint8_t CtrTouchOriginal_fadeStep(const struct Runner* runner, CtrOriginalLayout layout, bool steering, uint8_t previous);
// dateonset: after each Step with the Bottom not borrowed, whether the Bottom's choice is the date's
// field (PAD); its ink fades in over a battle's expansion time (z_touch_original.c, CtrTouchOriginal_fieldOpacity).
void CtrTouchOriginal_dateOnsetStep(const struct Runner* runner, bool field);
// Where the running declared draw goes and how faded (ctr_renderer.c's twin wrappers): OT_PLACE_TOP at (x, y) with
// alpha, OT_PLACE_BELOW at (belowX, belowY) on the lower screen's layer (the entry's SOUL crossing the hinge), both, or
// 0 for a draw faded out.
typedef struct {
    float x, y, alpha, belowX, belowY;
    // Nonzero only for a kept Top box: rectangle axes or the length of a border sprite (never its stroke).
    float boxScaleX, boxScaleY;
} CtrOriginalPlace;
enum { OT_PLACE_TOP = 1, OT_PLACE_BELOW = 2, OT_PLACE_STOP_RUN = 4 };
uint32_t CtrTouchOriginal_place(const struct Runner* runner, float x, float y, float alpha, CtrOriginalPlace* out);

// Asriel's Original Last Beam reuses the display's dedicated Bottom and the native app's second layer.
bool CtrTouchOriginal_lastBeam(const struct Runner* runner, float* top);
bool CtrRenderer_beginHeldBeam(struct Renderer* renderer, float top);
bool CtrRenderer_heldBeamFrame(const struct Renderer* renderer);

// The one routing decision for a declared draw: whether it goes to the lower screen now (ctr_renderer.c's twin layer),
// and the same for the draw running now.
bool CtrTouchOriginal_drawsBelow(CtrOriginalDrawRole role);
CtrOriginalDrawRole CtrTouchOriginal_currentBelow(const struct VMContext* vm);

// The twin layer's clear colour (C3D 0xRRGGBBAA): the Top's (the room's background colour while it draws one, else
// black). And whether a filled rectangle drawn now also goes on the twin layer: one over the whole view (a flash or a
// fade) while the buttons are below, as it covers them on PC.
uint32_t CtrTouchOriginal_twinClear(const struct Runner* runner);
bool CtrTouchOriginal_fillsBelow(const struct Runner* runner, float x0, float y0, float x1, float y1, bool outline);
// ctr_renderer.c's side: the twin layer's clear.
void CtrRenderer_originalTwinClear(struct Renderer* renderer);

// The trackpad field in lower-screen px: x0, y0, x1, y1 (outer edges, end exclusive). buttonTop: the button row's top
// in lower-screen px, or negative without buttons (then the padding is equal on all four sides). The padding is half the
// stock battle box's own margin (16 lower-screen px halved), so the field reaches 8 px from the
// screen's edges and from the button row.
#define CTR_TOUCH_ORIGINAL_FIELD_PAD 8
void CtrTouchOriginal_field(float buttonTop, int32_t* rect);
// The battle box's stroke as a screen shows it: the stock border sprite (5 room px) at roomPerPx room px a pixel, rounded
// up (the frame's width when no stock side can be read).
int32_t CtrTouchOriginal_stroke(float roomPerPx);
// trackpadgeom: the pixels a stock border side covers as the top screen samples it. The side
// is 5 room px from edge (the left or top one; the room's, as its sprite starts there); the screen shows room origin at
// scale px a room px, and its pixel c shows the room at origin + (c + 0.25) / scale (the application surface's pixel 2c
// at half size). Its first pixel in *first; the count (2 or 3 at half size, by where the side lies).
int32_t CtrTouchOriginal_span(float edge, float origin, float scale, int32_t* first);
// The frame the lower screen shows now (the field, or the dialogue box mirroring the stock border), in its px, as
// rect[0..3]: false for none. stroke[0..3]: its left, top, right and bottom lines' widths, drawn inward: the stock
// sides' as the top screen shows them (CtrTouchOriginal_span). rect[4..7]: while the top screen's box fades, the box
// resizing from the text box into the field, drawn over the field (rect[6] <= rect[4] for none); rect has 8 entries.
// twinDrawn: the twin is on the Bottom this frame; without it only a field shows, the whole Bottom, and nothing fades.
bool CtrTouchOriginal_lowerFrame(const struct Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke);
// The same as filled rectangles in drawing order (x0, y0, x1, y1, black: 1 black, 0 the frame's ink): the frame's four
// lines, then a moving box's black interior and its four lines. The count, 0 for none.
#define CTR_ORIGINAL_FRAME_RECTS 9
int32_t CtrTouchOriginal_lowerRects(const struct Runner* runner, bool twinDrawn, int32_t (*rects)[5]);
// trackpadgeom: while the top screen's battle box fades, a side of it is
// drawn without what a side before it (top, bottom, left, right) already covers, so no corner blends twice. The
// running draw's parts, as draw_sprite_part takes them (source texels from the item's own corner, the room place of
// the first, the signed room px per texel): the count, 0 for none left, or -1 to draw it as drawn (not a faded side, or
// one nothing before it overlaps). parts has CTR_ORIGINAL_BOX_PARTS entries: 7 bands of a side, 4 runs each at most.
typedef struct {
    float src[2], size[2], at[2], scale[2]; // x, y
} CtrOriginalBoxPart;
#define CTR_ORIGINAL_BOX_PARTS 28
int32_t CtrTouchOriginal_boxParts(const struct Runner* runner, int32_t tpag, float x, float y, float originX,
                                  float originY, float xscale, float yscale, float angle, CtrOriginalBoxPart* parts);
// trackpadshake: the field follows the Top's shake (z_touch_original.c). A GML write of view 0's
// place (axis 0 x, 1 y; place: the camera's new value), shake: its author is one of the game's shake sources
// (CtrTouchOriginal_shakeAuthor, by object name). The frame's view 0 as drawn, from the matrices its beginView set:
// origin, the room origin's place in the bound surface's px (x, y down); perRoom, its move in surface px per room px the
// view's place moves back; width, the view's width; shift, the application surface's when view_snap can apply, else 0.
bool CtrTouchOriginal_shakeAuthor(const char* object);
void CtrTouchOriginal_viewWrite(const struct Runner* runner, int axis, float place, bool shake);
void CtrTouchOriginal_viewDrawn(const struct Runner* runner, const float* origin, const float* perRoom, int32_t width,
                                int32_t shift);
// The beginView link's sample of view 0 from the renderer's matrices, surface and viewport (viewW: the view's width).
struct Renderer;
void CtrTouchOriginal_viewSample(struct Renderer* renderer, int32_t viewW);
// Bottom Trackpad preview position in screen px, based on the sample this frame's take consumed, with wall-blocked
// travel removed per axis. False unless this take steered a SOUL and the Step left it steerable.
bool CtrBattletouch_penSample(float* px, float* py);
// The SOUL (an Instance) that take steered, by identity, as the Step left it (penbind): the same instance, live, in the
// take's runner, data file and room; nullptr for none, an older take's, or one the Step destroyed or replaced.
const void* CtrBattletouch_penOwner(const struct Runner* runner);
// Whether instance (an Instance, not null) is that SOUL: rejected on the take's record, object and id first (the
// Top's per-draw test), then penOwner's.
bool CtrBattletouch_penOwnerIs(const struct Runner* runner, const void* instance);
// The top screen's last drawn draw of the steered SOUL this frame (ctr_renderer.c's record): soul the instance that
// drew, frame its runner->frameCount + 1 (0 none), the item drawn, and the draw's own scale, turn and colour (0xBBGGRR,
// the draw's modulation). The draw's alpha is not kept: the marker is drawn opaque.
typedef struct {
    const void* soul;
    uint32_t frame;
    int32_t tpag;
    float xscale, yscale, angle;
    uint32_t colour;
} CtrOriginalPenDraw;
// The SOUL under the pen on the trackpad field, for this present (ctr_renderer.c, after the field's lines): the SOUL as
// the Top drew it this frame (drawn: the record; used when it is this frame's and the steered instance's: its item,
// scale, turn and colour, whatever its sprite became after that draw), else as the live SOUL would draw now (its frame
// this Step, its own scale, turn and colour); drawn at full opacity.
// The item's corners in lower-screen px (its top left, top right, bottom right, bottom left as drawn: a flip or turn
// moves them), on whole pixels when upright or a quarter turn. The SOUL's middle (its sprite's, the item's bounding
// size) sits at the pen's pixel moved with the field's shake, pinned so all of it stays inside the field's lines.
// False: nothing to draw (no stroke, no field alone, the real SOUL below, the SOUL not visible).
// soul: the instance; drawn: the record used, nullptr for the live SOUL's; raw: corner 0 with the middle exactly on
// the pen's pixel (before whole pixels and the walls); wall: inside the lines, left, top, right, bottom (end exclusive).
typedef struct {
    int32_t tpag;
    uint32_t colour;
    float x[4], y[4];
    const void* soul;
    const CtrOriginalPenDraw* drawn;
    float raw[2];
    int32_t wall[4];
} CtrOriginalPenSoul;
bool CtrTouchOriginal_penSoul(const struct Runner* runner, bool twinDrawn, const CtrOriginalPenDraw* drawn,
                              CtrOriginalPenSoul* out);
// The 1.08 roster's object count, and the purple SOUL's object (its own draw_sprite: unscaled, upright, white).
enum { CTR_PEN_OBJECTS = 1709, CTR_PEN_PURPLE = 364 };
// instance's (an Instance) texture item this frame (its sprite at image_index, wrapped), -1 for none.
int32_t CtrTouchOriginal_penItem(const struct Runner* runner, const void* instance);
// box (x0, y0, x1, y1, end exclusive) moved by whole pixels to lie inside m's walls; false when it can't.
bool CtrTouchOriginal_penPin(const CtrOriginalPenSoul* m, int32_t* box);
// The top screen's draw of the steered SOUL as it is made (ctr_renderer.c keeps this frame's last for the marker), while
// CtrRenderer_penArmed (the last present showed the trackpad field; the trackpad's ghosts clear it around their own
// draws, z_battletouch.c). The renderer's sprite entry (e5xDrawSprite) runs the draw (draw, its body) inside
// CtrRenderer_penSoulDraw, which keeps it once the body emitted vertices. z_smalltext.c's Crisp soul, which blits its
// atlas entry instead, takes CtrRenderer_penUsed before the blit and passes it to CtrRenderer_penSoulCrisp after it, with
// its draw's colour and the entry (atlas texture, texel rectangle u, v, w, h, colour mixed, 0xBBGGRR). smartSpriteFine's
// accept (and Asgore's copies') marks the draw being made averaged, from copy (its clean copy) when not null. The
// instance drawing is the runner's current.
extern bool CtrRenderer_penArmed;
void CtrRenderer_penSoulDraw(struct Renderer* renderer, int32_t tpag, float x, float y, float originX, float originY,
                             float xscale, float yscale, float angle, uint32_t colour, float alpha,
                             void (*draw)(struct Renderer*, int32_t, float, float, float, float, float, float, float,
                                          uint32_t, float));
uint32_t CtrRenderer_penUsed(struct Renderer* renderer);
void CtrRenderer_penSoulCrisp(struct Renderer* renderer, int32_t tpag, float x, float y, float originX, float originY,
                              uint32_t colour, const void* atlas, int32_t u, int32_t v, int32_t w, int32_t h,
                              uint32_t mixed, uint32_t used);
void CtrRenderer_penSoulFine(struct Renderer* renderer, int32_t tpag, const void* copy);
// The top screen's own draw of the SOUL placed on the marker (z_touch_original.c): x, y the Top's corners of the item
// in top-screen px, in m's order; box (in: the pixels that draw covers on the Top, x0, y0, x1, y1 end exclusive) moved by
// whole pixels so corner 0 lands on m's raw corner 0 (to the nearest pixel), then inside m's walls. False when the
// Top's quad is not m's shape (another scale, turn or flip: over 1/64 px apart) or the box is wider or taller than
// the inside. Only whole-pixel moves: each pixel keeps what the Top's samples gave it.
bool CtrTouchOriginal_penFit(const CtrOriginalPenSoul* m, const float* x, const float* y, int32_t* box);
// Full smoothing's picture of a turned SOUL (z_touch_original.c): the item's texels (w x h, RGBA8 packed R << 24 |
// G << 16 | B << 8 | A, each opaque or transparent) drawn at full size with nearest sampling, the item's corners at
// sx, sy in application-surface px (in the order above), each top-screen pixel then the average of its 2x2 block's
// four pixel centres (presentFull's shrink) over transparency, premultiplied, rounded half up. out: the box's pixels
// (row-major, CTR_PEN_RASTER a row, packed as the texels); box: the top-screen pixels the quad covers, x0, y0, x1, y1
// end exclusive. False when a texel is partly transparent, the item is larger than CTR_PEN_RASTER texels a side or
// the box than CTR_PEN_RASTER px. ties: samples within 1/16 and 1/256 texel of a texel's edge (the GPU's fixed point
// can fall either side), and channels whose four-sample sum is not a multiple of 4 (rounding differs between models)
// or exactly halfway (2 mod 4).
#define CTR_PEN_RASTER 16
typedef struct {
    uint32_t near16, near256, inexact, halfway;
} CtrOriginalPenTies;
bool CtrTouchOriginal_penRaster(const uint32_t* texels, int32_t w, int32_t h, const float* sx, const float* sy,
                                int32_t* box, uint32_t* out, CtrOriginalPenTies* ties);
// Whether the Top's quad (application-surface px, sx, sy as above) has every corner on an even surface pixel, within
// 1/64 px (a quarter turn's float error): there Full's 2x2 shrink of an axis-aligned item averages whole 2x2 texel
// blocks, which the averaged draw at whole top-screen pixels shows as it is. Off it (an odd surface px on either axis)
// each top-screen pixel straddles two texel blocks.
bool CtrTouchOriginal_penAligned(const float* sx, const float* sy);

// The player drags the SOUL downwards all the way to the very bottom of the lower screen:
// Sans's escape with the buttons below. Called after each Step (CtrMidfight_afterStep's slot): while the renderer showed
// the twin with the buttons on the last present (CtrRenderer_originalTwinShown), a fake FIGHT not yet dropped moves one
// view height lower and the open box's floor (its maxy) with it; not shown, both go back while the box can still reach
// the stock FIGHT; never after Confirm. The SOUL then pushes the box from the top all the way down to the button on the
// lower screen, which the lower screen shows where the stock FIGHT is: the same contact, Confirm and outcome.
void CtrTouchOriginal_escapeStep(struct Runner* runner);
// The renderer's own answer for the last present (ctr_renderer.c): 1 the twin was shown, 0 not, -1 that frame was
// skipped unshown. The one "twin actually drawn" signal for layout code; never a second eligibility check.
int CtrRenderer_originalTwinShown(const struct Runner* runner);
// The room px the lower screen continues the top at while the escape is dropped (the view's height), else 0. A fake FIGHT
// at or below that row is a dropped one: the game makes it at the stock FIGHT, inside the view.
float CtrTouchOriginal_escapeDrop(const struct Runner* runner);
struct Instance;
// The live fake FIGHT during native contact, if it has not already been confirmed.
const struct Instance* CtrTouchOriginal_escapeFight(const struct Runner* runner);
// While the escape is dropped: the moving box's rectangle on the lower screen (its px, end exclusive), for the present
// to draw it over the trackpad field; false otherwise.
bool CtrTouchOriginal_escapeBox(const struct Runner* runner, int32_t* rect);
// The twin layer's sprite path: the role of the sprite draw running now when it goes below, else OT_TOP (the table's
// rows, then Sans's). *drop > 0: drawn on the top as stock and again on the lower screen, *drop room px higher.
CtrOriginalDrawRole CtrTouchOriginal_currentPlace(const struct Runner* runner, float* drop);

// All three fields describe a normal Draw. A default sprite has entry -1.
// An explicit site uses the byte offset immediately after its draw call.
bool CtrTouchOriginal_hasDrawTable(void);
CtrOriginalDrawRole CtrTouchOriginal_drawRole(int32_t object, int32_t entry, uint32_t returnIp);

struct Runner;
struct VMContext;
CtrOriginalScene CtrBattletouch_originalScene(struct Runner* runner, bool entering);
bool CtrBattletouch_originalTrackpad(void);
CtrOriginalDrawRole CtrTouchOriginal_currentDraw(const struct VMContext* vm);
bool CtrTouchOriginal_readBorder(const struct Runner* runner, CtrOriginalBox* current, CtrOriginalBox* goal);

typedef struct {
    const struct Runner* runner;
    const void* data;
    int32_t room, heart, button;
} CtrOriginalTarget;

typedef struct {
    CtrOriginalTarget target;
    uint32_t frame;
    int16_t x, y;
} CtrOriginalTargetTap;

// The native target is live and lit in this sample. A null target disarms a
// pending tap. The input layer still handles all steering during the stroke.
uint32_t CtrTouchOriginal_targetTap(CtrOriginalTargetTap* tap, const CtrOriginalTarget* target,
                                    bool pen, bool penWas, int16_t x, int16_t y, uint32_t frame,
                                    int32_t maxTravel, uint32_t maxFrames);

// Read after Step so a starter made in this frame owns its first Draw.
bool CtrTouchOriginal_entryActive(const struct Runner* runner);
// With a live starter: the plain battle starter's destination (FIGHT or the opening SOUL box), else dark Bottom.
CtrOriginalLayout CtrTouchOriginal_entryLayout(const struct Runner* runner);

// ===[ Original's battle menus on the twin ]===
// Whether the twin takes this frame's battle menu taps: Original with the game on Top and Menus and SOUL,
// while the menu draws on the lower screen.
bool CtrTouchOriginal_menuTaps(int32_t stylus, bool original, bool gameBelow, bool twin);

#endif
