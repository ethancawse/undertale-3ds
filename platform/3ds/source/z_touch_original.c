// The core's helpers inline into the menu route, so no out-of-line copy lands outside its sections.
#define TOUCH_INLINE __attribute__((always_inline))
#include "ctr_touch_core.h"
#include "ctr_touch_original.h"
#include "ctr_battletouch.h"
#include "runner.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef __3DS__
#define OT_CODE __attribute__((noinline, optimize("Os"), section(".text_touchorig")))
#define OT_DATA __attribute__((section(".rodata_touchorig")))
#define OT_BSS __attribute__((section(".bss_touchorig,\"aw\",%nobits @")))
// Original's twin (twintap): its own late area.
#define OT_MENU_CODE __attribute__((noinline, optimize("Os", "no-jump-tables"), section(".text_twintap")))
// The turn-phase routing and the field, in their own late area.
#define OF_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_origfield")))
// origfade: the cross-fade, the entry glide and their rows, in origfade's own part of the origfield area.
#define OD_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_origfade")))
#define OD_DATA __attribute__((section(".rodata_origfade")))
// fieldpredraw: the growing box's frame, in its own area.
#define FP_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_fieldpredraw")))
// trackpadshake: the frame follows the Top's shake, in its own area appended after fieldpredraw's (its code and
// the shake sources' names; its state in .late.bss after kick's).
#define TS_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_trackpadshake")))
#define TS_DATA __attribute__((section(".rodata_trackpadshake")))
#define TS_BSS __attribute__((section(".bss_trackpadshake,\"aw\",%nobits @")))

const char CtrTouchOriginal_padRefusal[] OT_DATA =
    "UNEXPECTED Trackpad outline unavailable: %.0f KiB of VRAM free.\n";
#else
#define OT_CODE
#define OT_DATA
#define OT_BSS
#define OT_MENU_CODE
#define OF_CODE
#define OD_CODE
#define OD_DATA
#define FP_CODE
#define TS_CODE
#define TS_DATA
#define TS_BSS
#endif

#ifdef CTRPORT_PLAYER_SHOTS
static uint8_t originalOpacity OT_BSS; // 0 uses the default, 1–101 store 0–100 percent

OT_CODE bool CtrTouchOriginal_overrideOpacity(const char* line) {
    static const char key[] OT_DATA = "touch_original_opacity";
    static const char spaces[] OT_DATA = " \t\r\n";
    line += strspn(line, spaces);
    if (strncmp(line, key, sizeof(key) - 1) != 0) return false;
    line += sizeof(key) - 1;
    line += strspn(line, spaces);
    if (*line != '=') return false;
    char* end;
    long percent = strtol(++line, &end, 10);
    if (end == line || percent < 0 || percent > 100) return false;
    end += strspn(end, spaces);
    if (*end != '\0' && *end != '#' && *end != ';') return false;
    originalOpacity = (uint8_t) (percent + 1);
    return true;
}

OT_CODE void CtrTouchOriginal_loadOpacity(const char* path) {
    static const char mode[] OT_DATA = "r";
    originalOpacity = 0;
    FILE* file = fopen(path, mode);
    if (file == nullptr) return;
    char line[256];
    while (fgets(line, sizeof(line), file) != nullptr) CtrTouchOriginal_overrideOpacity(line);
    fclose(file);
}
#endif

// The Bottom frame's opacity this present: fieldfade's CtrTouchOriginal_fieldOpacity (this file's end).
// The ghost SOUL keeps CTR_BATTLETOUCH_AID_ALPHA (z_battletouch.c).
OT_CODE float CtrTouchOriginal_opacity(void) {
#ifdef CTRPORT_PLAYER_SHOTS
    if (originalOpacity != 0) return (float) (originalOpacity - 1) / 100.0f * CtrTouchOriginal_fieldOpacity();
#endif
    return CtrTouchOriginal_fieldOpacity();
}

// The presentation of an Original fight with the stylus on. Trackpad is the only scheme,
// so the scheme picks nothing here.
// The picture follows the turn, never the moment. A fight with buttons keeps them
// below for the whole fight: the menu twin in the menu phase, then the buttons with the dialogue box (TURN) until the
// turn's first steerable frame, then the buttons with the trackpad field (FIELD) until the menu comes back. A scene
// without buttons shows the field alone (PAD) from its first steerable frame to the scene's end.
OF_CODE CtrOriginalLayout CtrTouchOriginal_layout(CtrOriginalScene scene, CtrOriginalTurn turn, int32_t stylus,
                                                  bool gameBelow, bool targetReady) {
    if (gameBelow) return stylus == CTR_BATTLETOUCH_MENUS_SOUL ? OT_LAYOUT_WHOLE_BOTTOM : OT_LAYOUT_STOCK;
    if (stylus == CTR_BATTLETOUCH_OFF) return OT_LAYOUT_STOCK;
    if (stylus == CTR_BATTLETOUCH_MENUS) return OT_LAYOUT_DARK_BOTTOM;
    if (turn.field) return !targetReady ? OT_LAYOUT_INVISIBLE_PAD : turn.buttons ? OT_LAYOUT_FIELD : OT_LAYOUT_PAD;
    if (!targetReady) return OT_LAYOUT_DARK_BOTTOM;
    if (scene.menuBox) return OT_LAYOUT_TWIN;
    return turn.buttons ? OT_LAYOUT_TURN : OT_LAYOUT_DARK_BOTTOM;
}

// The one routing decision for the lower screen's declared draws, while the twin is up (TWIN, TURN or FIELD). The
// buttons and the FIGHT bar stay below for the whole fight, so their position is consistent throughout
// (where the buttons live is set by OT_HUD's line only). The box's text is below while the
// dialogue box is; the SOUL goes with its opening box or the menu cursor, otherwise it is on top.
OF_CODE bool CtrTouchOriginal_drawsBelow(CtrOriginalDrawRole role) {
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (layout == OT_LAYOUT_HELD_BEAM) return role == OT_HUD;
    if (layout == OT_LAYOUT_OPENING_TURN) {
        if (role == OT_CURSOR) return true;
        layout = OT_LAYOUT_TURN;
    }
    if (layout != OT_LAYOUT_TWIN && layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD) return false;
    if (role == OT_HUD || role == OT_FIGHT || role == OT_MERCY_SHATTER) return true;
    if (role == OT_MENU) return layout != OT_LAYOUT_FIELD;
    return role == OT_CURSOR && layout == OT_LAYOUT_TWIN;
}

// The twin layer's test for the draw running now (useOriginalTwinLayer): its role when it goes below in this phase,
// else OT_TOP. The shipped caller keeps its `== OT_TOP` test, so its code keeps its size.
OF_CODE CtrOriginalDrawRole CtrTouchOriginal_currentBelow(const VMContext* vm) {
    CtrOriginalDrawRole role = CtrTouchOriginal_currentDraw(vm);
    return role != OT_TOP && CtrTouchOriginal_drawsBelow(role) ? role : OT_TOP;
}

// The twin layer's clear (C3D's 0xRRGGBBAA): the colour the Top's frame clears to (Runner_drawViews: the room's
// background colour while the room draws it, else black). A game that tints its buttons to show on that colour
// (Asgore's G100 flash: white room, black buttons) shows them on the Bottom as PC does
// (a black clear would hide them).
uint32_t CtrTouchOriginal_twinClear(const Runner* runner) {
    uint32_t bgr = runner->drawBackgroundColor ? runner->backgroundColor : 0u;
    return (bgr & 0xFFu) << 24 | (bgr >> 8 & 0xFFu) << 16 | (bgr >> 16 & 0xFFu) << 8 | 0xFFu;
}

// Whether a filled rectangle the game draws now also goes on the twin layer: one over the game's whole view (a flash
// or a fade: Asgore's G100 white flash, whiteout and blackout, a white or black screen fade), drawn while the buttons
// are below. On PC it covers the buttons, so the Bottom shows it over them as well, in the game's draw order.
bool CtrTouchOriginal_fillsBelow(const Runner* runner, float x0, float y0, float x1, float y1, bool outline) {
    if (outline || !CtrTouchOriginal_drawsBelow(OT_HUD)) return false;
    int32_t vi = runner->viewCurrent;
    const GMLCamera* view = runner->viewsEnabled && runner->views[vi].enabled
                                ? Runner_getCameraForView((Runner*) runner, vi) : nullptr;
    float vx = 0.0f, vy = 0.0f, vw, vh;
    if (view != nullptr) {
        vx = (float) view->viewX, vy = (float) view->viewY;
        vw = (float) view->viewWidth, vh = (float) view->viewHeight;
    } else if (runner->currentRoom != nullptr) {
        vw = (float) runner->currentRoom->width, vh = (float) runner->currentRoom->height;
    } else {
        return false;
    }
    if (vw <= 0.0f || vh <= 0.0f) return false;
    // ctrDrawRectangle extends its second corner by one before emitting the quad.
    // Use those actual edges in either order; a reversed exact-corner rect can
    // otherwise qualify despite leaving a column or row uncovered.
    x1 += 1.0f;
    y1 += 1.0f;
    float right = vx + vw, bottom = vy + vh;
    return ((x0 <= vx && x1 >= right) || (x1 <= vx && x0 >= right)) &&
           ((y0 <= vy && y1 >= bottom) || (y1 <= vy && y0 >= bottom));
}

// The stock border sprite is 5 room px thick; the top screen keeps the box's lines whole (Smart: 3 px at half size).
OF_CODE int32_t CtrTouchOriginal_stroke(float roomPerPx) {
    float px = 5.0f / roomPerPx;
    int32_t whole = (int32_t) px;
    return whole < 1 ? 1 : (float) whole < px ? whole + 1 : whole;
}

// The field: equal padding at the top, both sides and above the button row; without
// buttons, at all four sides. A button row read too high to leave a field keeps the four equal sides.
OF_CODE void CtrTouchOriginal_field(float buttonTop, int32_t* rect) {
    const int32_t pad = CTR_TOUCH_ORIGINAL_FIELD_PAD;
    int32_t bottom = 240 - pad;
    if (buttonTop >= 0.0f) {
        int32_t above = (int32_t) buttonTop - pad;
        if (above > pad * 3 && above < bottom) bottom = above;
    }
    rect[0] = pad;
    rect[1] = pad;
    rect[2] = 320 - pad;
    rect[3] = bottom;
}

// The lower screen's mapping of the room (the twin layer's, as the top screen's game view): px = (room - origin) * scale,
// the view's origin and 320 / its width (the room's without views). False: none.
static OD_CODE bool otView(const Runner* runner, float* ox, float* oy, float* scale) {
    const GMLCamera* view = runner->viewsEnabled && runner->views[0].enabled
                                ? Runner_getCameraForView((Runner*) runner, 0) : nullptr;
    *ox = view != nullptr ? (float) view->viewX : 0.0f;
    *oy = view != nullptr ? (float) view->viewY : 0.0f;
    float width = view != nullptr ? (float) view->viewWidth
                                  : runner->currentRoom != nullptr ? (float) runner->currentRoom->width : 0.0f;
    if (width <= 0.0f) return false;
    *scale = 320.0f / width;
    return true;
}

bool CtrTouchOriginal_lastBeam(const Runner* runner, float* top) {
    enum { BATTLE_ROOM = 306, LAST_BEAM = 579, OBJECTS = 1709 };
    if (runner->currentRoomIndex != BATTLE_ROOM || runner->dataWin == nullptr ||
        runner->dataWin->objt.count != OBJECTS || runner->instancesByObject == nullptr) return false;
    Instance** beams = runner->instancesByObject[LAST_BEAM];
    for (ptrdiff_t i = 0; arrlen(beams) > i; ++i) {
        const Instance* beam = beams[i];
        if (!beam->active || !beam->visible || beam->destroyed || beam->roomIndex != BATTLE_ROOM) continue;
        const GMLCamera* view = runner->viewsEnabled && runner->views[0].enabled
                                    ? Runner_getCameraForView((Runner*) runner, 0) : nullptr;
        if (view != nullptr) {
            if (view->viewWidth != 640 || view->viewHeight != 480) return false;
            *top = (float) view->viewY;
            return true;
        }
        if (runner->currentRoom == nullptr || runner->currentRoom->width != 640 || runner->currentRoom->height != 480)
            return false;
        *top = 0.0f;
        return true;
    }
    return false;
}

// trackpadgeom: the frame with the stock sides' own widths (tgLowerFrame), where origfade's otLowerFrame shows one.
static bool otLowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke);
static bool tgLowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke);
OF_CODE bool CtrTouchOriginal_lowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke) {
    return otLowerFrame(runner, twinDrawn, rect, stroke) && tgLowerFrame(runner, twinDrawn, rect, stroke);
}

// The frame the lower screen shows now, in its px (rect: x0, y0, x1, y1, end exclusive; drawn stroke px inward): the
// trackpad field, or the dialogue box (the stock border objects as drawn, mirrored at the twin's scale). False: none.
// origfade: in the turn (TURN, FIELD), while the top screen's box shows (CtrBattletouch_fade above 0), a box resizes from
// the stock text box's resting place (where the menu keeps the borders) into the field by the same amount, so the two
// cross-fade (rect[4..7]; rect[6] <= rect[4] for none); rect[0..3] stays the field (the trackpad's place). The Bottom
// draws the moving box alone (fieldpredraw, CtrTouchOriginal_lowerRects). The menu (TWIN) mirrors the borders as they
// are. twinDrawn: the twin is on the Bottom this frame; without it
// (an outline-only frame) the top screen is stock and nothing fades: a field takes the whole Bottom, and anything else
// mirrors the borders as they are. A frame that fades nothing (CtrBattletouch_noFade: the VRAM-proof groups, whose box
// stays at 255) is chosen the same way, by its layout alone.
static OD_CODE bool otLowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke) {
    int32_t* moving = rect + 4;
    moving[0] = moving[1] = moving[2] = moving[3] = 0;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (layout != OT_LAYOUT_PAD && layout != OT_LAYOUT_FIELD && layout != OT_LAYOUT_TWIN &&
        layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_OPENING_TURN)
        return false;
    float ox, oy, scale;
    if (!otView(runner, &ox, &oy, &scale)) return false;
    *stroke = CtrTouchOriginal_stroke(1.0f / scale);
    int32_t field[4];
    CtrTouchOriginal_field(turn.buttons && twinDrawn ? floorf(((float) turn.buttonY - oy) * scale) : -1.0f, field);
    // The turn's end shows the menu (TWIN) while the top box still fades out: the box shrinks back over the field too.
    bool fading = twinDrawn && !CtrBattletouch_noFade();
    uint32_t fade = layout == OT_LAYOUT_PAD || (!fading && layout == OT_LAYOUT_FIELD) ? 255u
                    : !fading                                                       ? 0u
                                                                                    : CtrBattletouch_fade();
    if (fade == 255u) {
        for (int i = 0; i < 4; ++i) rect[i] = field[i];
        return true;
    }
    CtrOriginalBox box, goal;
    if (fade == 0u) {
        if (!CtrTouchOriginal_readBorder(runner, &box, &goal)) return false;
    } else {
        // The stock text box (the borders' place in the menu, the game's border setup 0): left, top, right, bottom.
        box.edge[0] = 32.0f;
        box.edge[1] = 250.0f;
        box.edge[2] = 602.0f;
        box.edge[3] = 385.0f;
    }
    float weight = (float) fade / 255.0f;
    int32_t* out = fade == 0u ? rect : moving;
    for (int i = 0; i < 4; ++i) {
        // Each border object draws its sprite from its x (or y) on: the lines start there, as the battle box's do.
        float edge = floorf((box.edge[i] - ((i & 1) != 0 ? oy : ox)) * scale) + (i >= 2 ? (float) *stroke : 0.0f);
        out[i] = (int32_t) floorf(edge + ((float) field[i] - edge) * weight + 0.5f);
    }
    bool shown = out[2] - out[0] > 2 * *stroke && out[3] - out[1] > 2 * *stroke;
    if (fade == 0u) return shown;
    if (!shown) moving[0] = moving[2] = 0;
    for (int i = 0; i < 4; ++i) rect[i] = field[i];
    return true;
}

// The frame's rectangles: its four lines, or a moving box's black interior and then its four lines.
static int32_t lowerRectsNow(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]);
static int32_t shakenRectsNow(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]);
OD_CODE int32_t CtrTouchOriginal_lowerRects(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]) {
    return shakenRectsNow(runner, twinDrawn, rects);
}
// fieldpredraw: while the box moves between the text box and the field
// (growing at a turn's start, collapsing at its end), the Bottom shows only the moving box; the field's lines show once
// it has arrived (fade 255) and the text box's once it is back (fade 0).
// The box keeps its black interior, which hides what the twin layer still draws inside it (the FIGHT target fading out).
// The rectangles are fieldfade's (the sides' own widths, held), where otLowerFrame shows a frame.
static FP_CODE int32_t lowerRectsNow(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]) {
    int32_t rect[8], stroke[4];
    if (!otLowerFrame(runner, twinDrawn, rect, stroke)) return 0;
    return CtrTouchOriginal_fieldRects(runner, twinDrawn, rects);
}

// trackpadshake: when the game view shakes, the trackpad field and the box
// moving over it move with the Top's picture, by the same amount on the same frames, then settle. Only the drawing
// moves: the pen's mapping (z_battletouch.c's pad, from the pen-down and the SOUL) never reads the field or the view.
//
// Which part of view 0's place is a shake is known from who wrote it. Every GML write of view_xview[0] or
// view_yview[0] reaches CtrTouchOriginal_viewWrite (the builtin-variable wrapper, z_gmlstubs.c, then this file's
// Trackpadshake_setVariable), with the writing instance's object. The game's shake sources (the list below, each by its
// own code: one adds about the place it found, the others set about (0, 0) and put it back) only move the shaken
// place; any other write (a pan, a cut, a reset) moves the rest with it, per axis, so an axis the shakes leave alone
// never takes the other's pan, and a pan that overwrites a shake ends it. A move by the runner itself (view_object
// following; none in a battle room) is a rest move too, at the next sample.
// The sample is the place the frame draws: trackpadshake's beginView link (the display-caps chain, after soulshake's)
// records, from the projection and view matrices the renderer has just set for view 0 (the ones uthud's view_snap then
// rounds), where the room's origin lands in the bound surface's px at the drawn place, and how far it moves per room px
// of the view's place; with the camera's place as drawn (a float: a fractional shake is not truncated) and the rest at
// that moment, the origin at the rest follows by that rate. At the present the Bottom moves by the Top's own move: the
// origin's output pixel at the drawn place less at the rest, each rounded as the Top's picture is (view_snap's biased
// floor of surface px over 2^shift when it applied this frame; otherwise the plain floor in the Bottom's px).
typedef struct {
    const Room* room;      // the room the places below belong to (a new room starts at its declared view, unshaken)
    float rest[2], seen[2]; // view 0's place without the shakes, and its place as last accounted (x, y)
    int frame;              // the sample: the runner's frame it was drawn in
    const Room* drawnRoom;
    float restDrawn[2];     // view 0's rest as the sample saw it (the field goes there)
    float placeDrawn[2], sizeDrawn[2]; // view 0's drawn camera and extent, before any panel translation
    float origin[2], originRest[2]; // the room origin in surface px at the drawn place and at the rest
    float perBottom[2];     // surface px per Bottom px (the unsnapped rounding's unit)
    int32_t shift;          // the surface's shift when view_snap can apply (else 0)
} TsState;
static TsState tsState TS_BSS;
#ifdef __3DS__
// uthud's switch as this frame's beginView left it (soulshake writes 0 there while a scroll is steady).
extern const struct {
    uint32_t saved[2];
    void* original[3];
    uint32_t on;
} tsUthud __asm__("UthudSnap_state");
static inline uint32_t tsSnapOn(void) { return tsUthud.on; }
#else
uint32_t CtrTouchOriginal_testSnap; // the host tests' stand-in for uthud's switch
static inline uint32_t tsSnapOn(void) { return CtrTouchOriginal_testSnap; }
#endif
static const char tsShakers[] TS_DATA =
    "obj_shaker\0obj_sans_shaker\0obj_vsflowey_shaker\0obj_asrielb\0obj_gunarm_firepattern\0";

TS_CODE bool CtrTouchOriginal_shakeAuthor(const char* object) {
    if (object == nullptr) return false;
    for (const char* s = tsShakers; *s != '\0'; s += strlen(s) + 1)
        if (strcmp(s, object) == 0) return true;
    return false;
}

static TS_CODE void tsRoom(const Runner* runner) {
    const Room* room = runner->currentRoom;
    if (room == tsState.room) return;
    tsState.room = room;
    bool views = room != nullptr && room->views != nullptr;
    tsState.rest[0] = tsState.seen[0] = views ? (float) room->views[0].viewX : 0.0f;
    tsState.rest[1] = tsState.seen[1] = views ? (float) room->views[0].viewY : 0.0f;
}

TS_CODE void CtrTouchOriginal_viewWrite(const Runner* runner, int axis, float place, bool shake) {
    tsRoom(runner);
    // Every write counts, the same value too: a pan that writes where a shake left the view still ends the shake.
    tsState.seen[axis] = place;
    if (!shake) tsState.rest[axis] = place;
}

TS_CODE void CtrTouchOriginal_viewDrawn(const Runner* runner, const float* origin, const float* perRoom, int32_t width,
                                        int32_t shift) {
    tsRoom(runner);
    const GMLCamera* view = Runner_getCameraForView((Runner*) runner, 0);
    if (view == nullptr || width <= 0) return;
    const float place[2] = {view->viewX, view->viewY};
    for (int i = 0; i < 2; ++i) {
        if (place[i] != tsState.seen[i]) tsState.rest[i] = tsState.seen[i] = place[i]; // moved by the runner
        tsState.restDrawn[i] = tsState.rest[i];
        tsState.placeDrawn[i] = place[i];
        tsState.origin[i] = origin[i];
        tsState.originRest[i] = origin[i] + (place[i] - tsState.rest[i]) * perRoom[i];
        tsState.perBottom[i] = fabsf(perRoom[i]) * (float) width / 320.0f;
    }
    tsState.sizeDrawn[0] = (float) width;
    tsState.sizeDrawn[1] = (float) view->viewHeight;
    tsState.shift = shift;
    tsState.frame = runner->frameCount;
    tsState.drawnRoom = runner->currentRoom;
}

// The Top's move this frame in output px (x, y), from the sample drawn this frame. False: no sample this frame (the
// frame as before). With one, the field goes at the drawn rest: a shake too small to move the Top, or a place written
// after the sample (a Draw event, shown the next frame), never leaks into it through the camera; drawn at its rest with
// the camera unchanged, the frame is exactly as before.
static TS_CODE bool tsShake(const Runner* runner, int32_t* off) {
    const TsState* t = &tsState;
    if (t->frame != runner->frameCount || t->drawnRoom != runner->currentRoom) return false;
    uint32_t snap = t->shift > 0 ? tsSnapOn() : 0;
    float bias = snap == 0 ? 0.0f : snap == 2 ? 0.484375f : 0.515625f; // UthudSnap_resnap's
    for (int i = 0; i < 2; ++i) {
        float s = snap != 0 ? (float) (1 << t->shift) : t->perBottom[i];
        if (s <= 0.0f) return false;
        off[i] = (int32_t) (floorf(t->origin[i] / s + bias) - floorf(t->originRest[i] / s + bias));
    }
    return true;
}

// The Original field inherits Top's snapped displacement. Split uses the composer's integer camera origin and
// the Bottom viewport's own 320x240 scale (not the Top snap or a change to the hinge placement).
void CtrBattleTip_shake(const Runner* runner, bool split, int32_t off[2]);
TS_CODE void CtrBattleTip_shake(const Runner* runner, bool split, int32_t off[2]) {
    if (!split) {
        if (!tsShake(runner, off)) off[0] = off[1] = 0;
        return;
    }
    const TsState* t = &tsState;
    off[0] = off[1] = 0;
    if (t->frame != runner->frameCount || t->drawnRoom != runner->currentRoom ||
        !runner->viewsEnabled || !runner->views[0].enabled) return;
    for (unsigned i = 0; i < 2; i++) {
        float extent = t->sizeDrawn[i];
        if (extent <= 0.0f) continue;
        float scale = (i == 0 ? 320.0f : 240.0f) / extent;
        float rest = -(float) (int32_t) t->restDrawn[i] * scale;
        float drawn = -(float) (int32_t) t->placeDrawn[i] * scale;
        off[i] = (int32_t) (ceilf(drawn - 0.25f) - ceilf(rest - 0.25f));
    }
}

// The frame with the shake: the field (its lines, or a box moving over it) is the frame at the rest place, moved by the
// Top's move, so its every line moves once, the field's bottom line too (that one follows the buttons, which shake as
// the game's own draws). The text box (fade 0: the borders mirrored, through the view) is the game's place already, so
// it is as it was.
static TS_CODE int32_t shakenRectsNow(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]) {
    int32_t off[2];
    if (!tsShake(runner, off)) return lowerRectsNow(runner, twinDrawn, rects);
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    bool fading = twinDrawn && !CtrBattletouch_noFade();
    // otLowerFrame's fade 0: the borders mirrored.
    if (layout != OT_LAYOUT_PAD && (fading ? CtrBattletouch_fade() == 0 : layout != OT_LAYOUT_FIELD))
        return lowerRectsNow(runner, twinDrawn, rects);
    // The frame at the rest: otLowerFrame reads view 0's camera, which is set there for this call and put back before
    // anything else runs (the present, after the frame's Draw; no game code runs between).
    GMLCamera* view = Runner_getCameraForView((Runner*) runner, 0);
    float x = view->viewX, y = view->viewY;
    view->viewX = tsState.restDrawn[0];
    view->viewY = tsState.restDrawn[1];
    int32_t n = lowerRectsNow(runner, twinDrawn, rects);
    view->viewX = x;
    view->viewY = y;
    for (int32_t i = 0; i < n; ++i)
        for (int k = 0; k < 4; ++k) rects[i][k] += off[k & 1];
    return n;
}

// View 0's sample, right after the renderer's beginView: it has bound its surface and viewport and set the projection
// and view matrices, as UthudSnap_resnap reads them for this view next. The room origin's place is worked out from
// them as resnap does (projection row x view translation, viewport, y down unless a host pass), from no truncated
// argument. view_snap applies only where resnap's does: the application surface with a shift, an affine orthographic
// projection of an unrotated view. Built on the host too, so tests drive it with a real camera and renderer fixture.
extern const uint32_t UthudSnap_layout[6]; // ctr_renderer.c's end: bound surface, surfaces, size, shift, viewport, host
#define TS_FIELD(base, index, type) (*(const type*) ((const char*) (base) + UthudSnap_layout[index]))
TS_CODE void CtrTouchOriginal_viewSample(Renderer* renderer, int32_t viewW) {
    Runner* runner = renderer->runner;
    if (runner == nullptr || runner->viewCurrent != 0) return;
    const float* p = renderer->gmlMatrices[MATRIX_PROJECTION].m;
    const float* v = renderer->gmlMatrices[MATRIX_VIEW].m;
    const int32_t* viewport = &TS_FIELD(renderer, 4, int32_t); // x, y, w, h
    bool hostPass = TS_FIELD(renderer, 5, bool);
    bool affine = p[3] == 0.0f && p[7] == 0.0f && p[11] == 0.0f && v[3] == 0.0f && v[7] == 0.0f && v[11] == 0.0f &&
                  p[15] == 1.0f && v[15] == 1.0f;
    float origin[2], perRoom[2];
    for (int axis = 0; axis < 2; ++axis) {
        const float* row = p + axis;
        const float* own = v + 4 * axis; // the view's column for this axis
        const float* other = v + 4 * (1 - axis);
        if (row[0] * other[0] + row[4] * other[1] + row[8] * other[2] != 0.0f) affine = false; // rotated
        float t = row[0] * v[12] + row[4] * v[13] + row[8] * v[14] + row[12];
        float rate = row[0] * own[0] + row[4] * own[1] + row[8] * own[2]; // clip units per room px
        float half = (float) viewport[2 + axis] * 0.5f;
        if (axis == 1 && !hostPass) t = -t, rate = -rate;
        origin[axis] = (float) viewport[axis] + (1.0f + t) * half;
        perRoom[axis] = rate * half; // the origin's move per room px the view's place moves back
    }
    int32_t bound = TS_FIELD(renderer, 0, int32_t);
    int32_t shift = 0;
    if (affine && bound >= 0 && bound == runner->applicationSurfaceId) {
        const char* surfaces = TS_FIELD(renderer, 1, char*);
        shift = TS_FIELD(surfaces + (size_t) bound * UthudSnap_layout[2], 3, int32_t);
    }
    CtrTouchOriginal_viewDrawn(runner, origin, perRoom, viewW, shift);
}

#ifdef __3DS__
// The 3DS links. A builtin-variable write: the real one, then a view 0 place write is accounted by its author.
#include "vm_builtins.h"
void __real_VMBuiltins_setVariable(VMContext* ctx, Instance* inst, int16_t id, const char* name, RValue value,
                                   int32_t index);
void Trackpadshake_setVariable(VMContext* ctx, Instance* inst, int16_t id, const char* name, RValue value,
                               int32_t index);
TS_CODE void Trackpadshake_setVariable(VMContext* ctx, Instance* inst, int16_t id, const char* name, RValue value,
                                       int32_t index) {
    __real_VMBuiltins_setVariable(ctx, inst, id, name, value, index);
    if ((id != BUILTIN_VAR_VIEW_XVIEW && id != BUILTIN_VAR_VIEW_YVIEW) || index != 0) return;
    Runner* runner = ctx->runner;
    const GMLCamera* view = Runner_getCameraForView(runner, 0);
    if (view == nullptr) return;
    const Instance* author = ctx->currentInstance;
    const char* object = author != nullptr && author->objectIndex >= 0 &&
                                 (uint32_t) author->objectIndex < runner->dataWin->objt.count
                             ? runner->dataWin->objt.objects[author->objectIndex].name : nullptr;
    bool y = id == BUILTIN_VAR_VIEW_YVIEW;
    CtrTouchOriginal_viewWrite(runner, y ? 1 : 0, y ? view->viewY : view->viewX, CtrTouchOriginal_shakeAuthor(object));
}

// The beginView link: the renderer's (or the next link's) beginView, then view 0's sample. Installed in the
// display-caps chain after soulshake's link (ctr_wrap_chain.h), so on a fresh table it is the innermost hook:
// uthud's stub -> soulshake's -> this -> the renderer's.
typedef void (*TsBeginView)(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH,
                            int32_t portX, int32_t portY, int32_t portW, int32_t portH, float viewAngle);
static TsBeginView tsReal TS_BSS, tsBase TS_BSS;
static TS_CODE void tsBeginView(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH,
                                int32_t portX, int32_t portY, int32_t portW, int32_t portH, float viewAngle) {
    tsReal(renderer, viewX, viewY, viewW, viewH, portX, portY, portW, portH, viewAngle);
    if (viewAngle == 0.0f) CtrTouchOriginal_viewSample(renderer, viewW);
}

uint32_t Thinart_slotCaps(Renderer* renderer);
uint32_t Trackpadshake_caps(Renderer* renderer);
TS_CODE uint32_t Trackpadshake_caps(Renderer* renderer) {
    uint32_t caps = Thinart_slotCaps(renderer);
    RendererVtable* vtable = renderer->vtable;
    // A fresh table holds the renderer's own beginView (the first one seen, or the same again after a re-create).
    if (tsBase == nullptr || vtable->beginView == tsBase) {
        tsBase = tsReal = vtable->beginView;
        vtable->beginView = tsBeginView;
    }
    return caps;
}
#endif
// The box the Top shows, owned by the live left border. The turn's reveal does not show
// a shrink from the text box on Top: from its first visible Step in the enemy's setup
// (mnfight 1, where the monsters set their box, Alarm 6) the Top shows the box at the goal the game set that Step
// (idealborder), with the sides' own scales on arrival, at any opacity, until the stock box has that very geometry
// (all four places and both widths); then the stock box. Once the attack owns the turn (mnfight 2, Alarm 5 and the
// attack's Steps), its own moves are stock from their first Step: a new goal, or stock sides moving away from the
// projected one, ends the reveal for the turn, and a turn whose box first moves in the attack has none. At the turn's
// end: the last box shown in the turn, until faded out. A gap in fade Steps (including a borrowed
// Bottom), a fresh box or a new turn cannot reuse it. The Bottom still follows the stock borders and fade.
enum { BORDER_OBJECT_COUNT = 1709, LEFT_BORDER_OBJECT = 759 };
static const Instance* borderSide(const Runner* runner, int32_t object);
static struct {
    const Runner* runner;
    CtrOriginalBox kept;
    float horizontal[2]; // last native top/bottom scales, including the bottom stroke's corner overhang
    CtrOriginalBox stock;  // the stock box last Step, for the attack's own moves
    float stockWide[2];
    uint32_t frame, owner;
    bool maps, reveals; // maps: the Top draws keptBox; reveals: the turn's reveal is still on
} keptBox;

static bool sameBox(const CtrOriginalBox* a, const CtrOriginalBox* b) {
    return a->edge[0] == b->edge[0] && a->edge[1] == b->edge[1] && a->edge[2] == b->edge[2] && a->edge[3] == b->edge[3];
}

static void keepTopBox(const Runner* runner, const CtrOriginalBox* now, const CtrOriginalBox* goal, int32_t phase,
                       bool turnEnds, uint8_t fade) {
    const Instance* left = now != nullptr && fade != 0 ? borderSide(runner, LEFT_BORDER_OBJECT) : nullptr;
    bool follows = left != nullptr && keptBox.runner == runner && keptBox.owner == left->instanceId &&
                   (uint32_t) runner->frameCount - keptBox.frame == 1u;
    if (left == nullptr || now->edge[0] >= now->edge[2] || now->edge[1] >= now->edge[3] || (turnEnds && !follows)) {
        keptBox.runner = nullptr;
        return;
    }
    if (!turnEnds) {
        float wide[2] = {borderSide(runner, LEFT_BORDER_OBJECT + 1)->imageXscale,
                         borderSide(runner, LEFT_BORDER_OBJECT + 3)->imageXscale};
        // The top and bottom sides' own Step goals (round(width / 5), the bottom one texel more for its corner).
        float size = (float) GMLReal_bankersRound((GMLReal) (goal->edge[2] - goal->edge[0]) / 5);
        bool reveals = follows ? keptBox.reveals : phase == 1 && fade != 255;
        if (reveals && follows && phase != 1) {
            // The attack's own move: a new goal, or a stock side or width going away from the reveal's.
            reveals = sameBox(goal, &keptBox.kept);
            for (int i = 0; i < 4 && reveals; ++i)
                reveals = fabsf(now->edge[i] - goal->edge[i]) <= fabsf(keptBox.stock.edge[i] - goal->edge[i]);
            for (int i = 0; i < 2 && reveals; ++i)
                reveals = fabsf(wide[i] - (size + i)) <= fabsf(keptBox.stockWide[i] - (size + i));
        }
        if (goal->edge[0] >= goal->edge[2] || goal->edge[1] >= goal->edge[3] ||
            (sameBox(now, goal) && wide[0] == size && wide[1] == size + 1.0f))
            reveals = false; // no goal to show, or the stock box has arrived: it is the box from now on
        keptBox.runner = runner;
        keptBox.owner = left->instanceId;
        keptBox.reveals = keptBox.maps = reveals;
        keptBox.kept = reveals ? *goal : *now;
        keptBox.horizontal[0] = reveals ? size : wide[0];
        keptBox.horizontal[1] = reveals ? size + 1.0f : wide[1];
        keptBox.stock = *now;
        keptBox.stockWide[0] = wide[0];
        keptBox.stockWide[1] = wide[1];
    } else {
        keptBox.reveals = false;
        keptBox.maps = fade < 255;
    }
    keptBox.frame = (uint32_t) runner->frameCount;
}

typedef struct {
    CtrOriginalBox source;
    float sx, sy;
} TopBoxMap;

static bool topBoxMap(const Runner* runner, TopBoxMap* map) {
    if (keptBox.runner != runner || keptBox.frame != (uint32_t) runner->frameCount || !keptBox.maps) return false;
    CtrOriginalBox goal;
    if (!CtrTouchOriginal_readBorder(runner, &map->source, &goal)) return false;
    const float* edge = map->source.edge;
    if (edge[0] >= edge[2] || edge[1] >= edge[3]) return false;
    map->sx = (keptBox.kept.edge[2] - keptBox.kept.edge[0]) / (edge[2] - edge[0]);
    map->sy = (keptBox.kept.edge[3] - keptBox.kept.edge[1]) / (edge[3] - edge[1]);
    return true;
}

static void mapTopBox(const TopBoxMap* map, const Instance* draw, float* x, float* y, float* sx, float* sy) {
    *x = keptBox.kept.edge[0] + (*x - map->source.edge[0]) * map->sx;
    *y = keptBox.kept.edge[1] + (*y - map->source.edge[1]) * map->sy;
    unsigned side = (unsigned) draw->objectIndex - LEFT_BORDER_OBJECT;
    if (side > 3) *sx *= map->sx;
    else if ((side & 1) != 0 && draw->imageXscale != 0.0f)
        *sx *= keptBox.horizontal[side / 2] / (float) draw->imageXscale;
    if (side > 3 || (side & 1) == 0) *sy *= map->sy;
}

// origfade: the next opacity of the top screen's battle box and SOUL (0 to 255), once per Step. It shows in the enemy's
// turn (the stock phases other than the menu, 0, and the box's way back, 3) and moves toward that only while the borders
// travel: by the share of the travel's frames the Step used (each edge moves 15 room px a Step toward the box the game
// set and snaps within 15), so it arrives with the box, never before or after. A box at rest when the turn starts keeps
// the last opacity until the borders move (the enemy's lines before its box) or the SOUL can be steered (a turn whose box
// keeps the menu's size: then a cut, as its resize has no frames). At the turn's end the phase (and the layout, to TWIN)
// goes back to the menu a Step before the game sets the menu's box, so a full box at rest away from the
// stock text box holds for that one Step, marked by 254 (one short of full, unseen); a box still at rest the Step after
// (a menu box that isn't the text box, a turn end whose box never moves back), at the text box's place, or part-faded
// shows nothing. Only the twin's layouts fade; anything else is stock (no twin: the box stays as drawn). The Top's box
// geometry while part faded: keepTopBox.
OD_CODE uint8_t CtrTouchOriginal_fadeStep(const Runner* runner, CtrOriginalLayout layout, bool steering, uint8_t previous) {
    if (layout != OT_LAYOUT_TWIN && layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD) return 0;
    int32_t phase = CtrBattletouch_originalPhase((Runner*) runner);
    bool shown = phase != 0 && phase != 3;
    int32_t frames = 0;
    bool resting = true; // the borders rest at the stock text box (the game's border setup 0)
    CtrOriginalBox now, goal;
    bool borders = CtrTouchOriginal_readBorder(runner, &now, &goal);
    if (borders) {
        static const float text[4] OD_DATA = {32.0f, 250.0f, 602.0f, 385.0f}; // in origfade's area, not .rodata
        float reach = 0.0f; // the farthest edge's way to go
        for (int i = 0; i < 4; ++i) {
            float d = fabsf(now.edge[i] - goal.edge[i]);
            if (d > reach) reach = d;
            if (now.edge[i] != text[i]) resting = false;
        }
        frames = (int32_t) (reach / 15.0f);
        if ((float) frames * 15.0f < reach) ++frames;
    }
    uint8_t fade;
    if (frames == 0) {
        fade = shown ? (previous != 0 || steering ? 255 : 0) : resting || previous != 255 ? 0 : 254;
    } else {
        // The share of the travel this Step covers, rounded.
        int32_t target = shown ? 255 : 0;
        fade = (uint8_t) ((target + (int32_t) previous * frames + (frames + 1) / 2) / (frames + 1));
    }
    keepTopBox(runner, borders ? &now : nullptr, &goal, phase, !shown, fade);
    return fade;
}

// The stock flier flashes at its overworld place and takes the same steps. Draw that flight's progress across the
// hinge: to FIGHT (20, 223 in Bottom pixels) for menu entries, or to the stock target on Bottom for the encounter
// that opens in a SOUL turn. Neither the native flight nor the real battle SOUL moves in game coordinates.
int CtrBattlesplit_hingeRows(void);
// File-scope names: a new function-local static would renumber the shipped ones (ideal.2, scriptOrder.1, starters.0).
static const char otFlierVars[2][10] OD_DATA = {"mychoicex", "mychoicey"};
// The instance's variable by ID, or null: IntRValueHashMap_get's probe in origfade's area (at -Os the header's inline
// copy is emitted out of line in the stock .text, which moves everything after it; z_battlesplit's bsPickFind alike).
static OD_CODE const RValue* otSelfVar(const IntRValueHashMap* map, int32_t key) {
    if (map->capacity == 0) return nullptr;
    uint32_t mask = map->mask, idx = ((uint32_t) key * 0x9E3779B9u) & mask;
    while (true) {
        int32_t slotKey = map->entries[idx].key;
        if (slotKey == key) return &map->entries[idx].value;
        if (slotKey == INT_RVALUE_HASHMAP_EMPTY_KEY) return nullptr;
        idx = (idx + 1) & mask;
    }
}

static OD_CODE bool otFlightTarget(VMContext* vm, const Instance* heart, float* target) {
    for (int k = 0; k < 2; ++k) {
        ptrdiff_t slot = shgeti(vm->varNameMap, (char*) otFlierVars[k]);
        const RValue* v = slot >= 0 ? otSelfVar(&heart->selfVars, vm->varNameMap[slot].value) : nullptr;
        if (v == nullptr) return false;
        if (v->type == RVALUE_REAL) target[k] = (float) v->real;
        else if (v->type == RVALUE_INT32) target[k] = (float) v->int32;
        else return false;
    }
    return true;
}

static OD_CODE uint32_t otEntryGlide(const Runner* runner, float x, float y, bool toBox, CtrOriginalPlace* out) {
    VMContext* vm = runner->vmContext;
    const Instance* heart = vm->currentInstance;
    float ox, oy, scale, target[2];
    if (!otView(runner, &ox, &oy, &scale) || !otFlightTarget(vm, heart, target)) return OT_PLACE_TOP;
    float sx = heart->xstart, sy = heart->ystart;
    // The stock flight's share done: 1 less the share of its way still to go (a straight line at one speed, so it grows
    // by one move's share a Step), 1 once snapped to its target.
    float ax = target[0] - sx, ay = target[1] - sy, rx = target[0] - (float) heart->x, ry = target[1] - (float) heart->y;
    float all = sqrtf(ax * ax + ay * ay), left = sqrtf(rx * rx + ry * ry);
    float share = left >= all ? (all > 0.0f ? 0.0f : 1.0f) : 1.0f - left / all;
    float wx = toBox ? ax : ox + 20.0f / scale - sx;
    float wy = toBox ? ay : oy + 223.0f / scale - sy;
    float rows = 240.0f + (float) CtrBattlesplit_hingeRows();
    float gap = rows / scale; // room px from a top-screen row to the same row of the lower screen
    out->x = x + (sx + share * wx - (float) heart->x);
    out->y = y + (sy + share * (wy + gap) - (float) heart->y);
    out->belowX = out->x;
    out->belowY = out->y - gap;
    // The anchor's row on the stacked screens: a sprite within 32 rows of a screen may show on it.
    float row = (out->y - oy) * scale;
    return (row < 240.0f + 32.0f ? (uint32_t) OT_PLACE_TOP : 0u) | (row > rows - 32.0f ? (uint32_t) OT_PLACE_BELOW : 0u);
}

// The throw's native path (retail trace and Split's trident witness): from rest at -147.6 to 52.4 two Steps later.
// Before that fall the sprite and its trail stay with Asgore. At the pose and after it they match the stock room rows
// on Bottom, where MERCY already is. Translate each trail independently; neither stretch the art nor move instances.
static uint32_t otTridentPlace(const Runner* runner, float y, CtrOriginalPlace* out) {
    enum { SPEAR_OBJECT = 482, SPEAR_SPRITE = 641 };
    const float rest = -147.6f, pose = 52.4f;
    if (runner->vmContext->currentInstance->spriteIndex != SPEAR_SPRITE) return OT_PLACE_TOP;
    Instance** group = runner->instancesByObject[SPEAR_OBJECT];
    bool falling = false;
    for (ptrdiff_t i = 0; arrlen(group) > i; ++i) {
        if (!group[i]->destroyed && group[i]->active && group[i]->vspeed >= 50.0f) {
            falling = true;
            break;
        }
    }
    if (!falling) return OT_PLACE_TOP;
    // A trail left at rest may open a plain run whose later sprites need different offsets.
    if (y <= rest) return OT_PLACE_TOP | OT_PLACE_STOP_RUN;
    float x, top, scale;
    if (!otView(runner, &x, &top, &scale) || y > top + 240.0f / scale + 366.0f) return OT_PLACE_TOP;
    const float rows = 240.0f + (float) CtrBattlesplit_hingeRows();
    const float gap = rows / scale;
    const float d = y < pose ? gap * ((y - rest) / (pose - rest)) : gap;
    out->y = y + d;
    out->belowY = y + (d - gap);
    // The trident art reaches up to 366 room pixels from its pivot at the stock scale.
    const float row = (out->y - top) * scale, reach = 366.0f * scale;
    return OT_PLACE_STOP_RUN | (row < 240.0f + reach ? OT_PLACE_TOP : 0u) |
           (row > rows - reach ? OT_PLACE_BELOW : 0u);
}

static const char otGroupVar[] OD_DATA = "battlegroup";
static OD_CODE const RValue* otLiveGroup(const Runner* runner) {
    VMContext* vm = runner->vmContext;
    ptrdiff_t slot = vm != nullptr && vm->globalScopeInstance != nullptr ? shgeti(vm->varNameMap, (char*) otGroupVar) : -1;
    return slot >= 0 ? otSelfVar(&vm->globalScopeInstance->selfVars, vm->varNameMap[slot].value) : nullptr;
}

static OD_CODE bool otMockFightCursor(const Runner* runner, float y, CtrOriginalTurn turn) {
    // In Undyne's mock fight, mnfight 99 locks the menu during her speech, but FIGHT still puts the SOUL over its
    // orange sword in its Step. Carry that draw with the button, not with the fading Top battle box.
    if (y < turn.buttonY || CtrBattletouch_originalPhase((Runner*) runner) != 99) return false;
    const RValue* group = otLiveGroup(runner);
    return group != nullptr && (group->type == RVALUE_REAL ? group->real == 58 :
                                group->type == RVALUE_INT32 && group->int32 == 58);
}

// ===[ padexit: the battle's outgoing cover reaches the Bottom ]===
// UNDERTALE's outgoing fade is its fade-out object (object 150 on the 1.08 roster): a Flee once the SOUL is off the
// screen, the bosses' exits, the steered scenes' ends. It has no Draw event; its Create makes it the room's width twice
// by its height at 0, 0 at alpha 0, and only its Step changes it after (alpha by its speed; no code writes its depth,
// place, scale or visibility, nor destroys it in a Draw). So each frame it draws its own black sprite over the whole view
// at its alpha at depth -99999: after everything in the battle, the box's sides (-999) too. On PC the buttons, the
// box's text and the box go dark with the rest. While the twin shows the battle's own layer below (TWIN, TURN, FIELD),
// that same draw goes below as well, in its place in the game's draw order (originalPlaceSprite's OT_PLACE_BELOW): what
// the game drew below before it is covered, what it draws after it stays. The port's own Bottom pictures drawn at the
// present over it (the frame, the pen SOUL) take the light those draws left (otCoverSample in each fieldRects call:
// CtrTouchOriginal_coverLight). Nothing has a clock of its own: a frame without the cover (a win's cut, the turn's
// fades, the entry's faders) is not touched.
enum { OT_COVER_OBJECT = 150 };

// The draw running now is the cover's own, while the battle's layer is below: it goes below too.
static OD_CODE bool otCoverBelow(const Runner* runner, CtrOriginalDrawRole role) {
    const VMContext* vm = runner->vmContext;
    if (role != OT_TOP || vm == nullptr || vm->currentInstance == nullptr || vm->currentEventType != EVENT_DRAW ||
        vm->currentInstance->objectIndex != OT_COVER_OBJECT || runner->dataWin == nullptr ||
        runner->dataWin->objt.count != BORDER_OBJECT_COUNT)
        return false;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    return layout == OT_LAYOUT_TWIN || layout == OT_LAYOUT_TURN || layout == OT_LAYOUT_FIELD ||
           layout == OT_LAYOUT_OPENING_TURN;
}

// The light the cover's draws left this Draw (1 none, 0 covered), read at its present: the Bottom presents only a
// frame whose Draw ran (a skipped frame, or one that changes room, presents nothing; nothing runs between the Draw and
// its present), so the cover instances as they are then are the ones that Draw drew, each once: the room's live, active,
// visible ones with a sprite and some alpha, by the alpha drawn (clamped). One made during that Draw (by another
// object's Draw) starts at alpha 0 until its first Step, so it adds nothing whether or not it drew. Only while the
// Bottom shows the battle's frame (TWIN, TURN, FIELD, the opening turn, PAD); no record kept, so no frame reads another's.
// Read in each fieldRects call: the frame's, and with the pen SOUL its own (psLowerRects is CtrTouchOriginal_lowerRects),
// so twice in such a present, both inside presentOriginalFrame with only GPU calls between: the same list, the same light,
// each read a few compares per entry of object 150's list (empty unless a cover is live).
static OD_CODE float otCoverSample(const Runner* runner) {
    if (runner == nullptr || runner->dataWin == nullptr || runner->dataWin->objt.count != BORDER_OBJECT_COUNT ||
        runner->instancesByObject == nullptr)
        return 1.0f;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (layout != OT_LAYOUT_TWIN && layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD &&
        layout != OT_LAYOUT_OPENING_TURN && layout != OT_LAYOUT_PAD)
        return 1.0f;
    float light = 1.0f;
    Instance** list = runner->instancesByObject[OT_COVER_OBJECT];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        const Instance* c = list[i];
        if (c->objectIndex != OT_COVER_OBJECT || c->roomIndex != runner->currentRoomIndex || !c->visible ||
            !c->active || c->destroyed || c->spriteIndex < 0 || !(c->imageAlpha > 0.0f))
            continue;
        light *= c->imageAlpha < 1.0f ? 1.0f - (float) c->imageAlpha : 0.0f;
    }
    return light;
}

// Where the twin draws and at what opacity. The entry glides (otEntryGlide); the opening box itself fades like the
// regular turn's box, but its SOUL is drawn at full native alpha by the existing twin sprite route below.
OD_CODE uint32_t CtrTouchOriginal_place(const Runner* runner, float x, float y, float alpha, CtrOriginalPlace* out) {
    *out = (CtrOriginalPlace) {.x = x, .y = y, .alpha = alpha, .belowX = x, .belowY = y};
    CtrOriginalDrawRole role = CtrTouchOriginal_currentDraw(runner->vmContext);
    if (otCoverBelow(runner, role)) return OT_PLACE_TOP | OT_PLACE_BELOW;
    if (role == OT_TRIDENT)
        return CtrTouchOriginal_drawsBelow(OT_HUD) ? otTridentPlace(runner, y, out) : OT_PLACE_TOP;
    if (role != OT_BOX && role != OT_CURSOR && role != OT_ENTRY) return OT_PLACE_TOP;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (role == OT_ENTRY) {
        if (layout != OT_LAYOUT_ENTRY && layout != OT_LAYOUT_ENTRY_BOX) return OT_PLACE_TOP;
        return otEntryGlide(runner, x, y, layout == OT_LAYOUT_ENTRY_BOX, out);
    }
    if (layout == OT_LAYOUT_TURN && role == OT_CURSOR && otMockFightCursor(runner, y, turn)) return OT_PLACE_BELOW;
    if (layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD &&
        ((layout != OT_LAYOUT_TWIN && layout != OT_LAYOUT_OPENING_TURN) || role != OT_BOX))
        return OT_PLACE_TOP;
    uint8_t fade = CtrBattletouch_fade();
    if (fade == 0) return 0;
    out->alpha = alpha * (float) fade / 255.0f;
    TopBoxMap map;
    if (role == OT_BOX && topBoxMap(runner, &map)) {
        out->boxScaleX = out->boxScaleY = 1.0f;
        mapTopBox(&map, runner->vmContext->currentInstance, &out->x, &out->y, &out->boxScaleX, &out->boxScaleY);
    }
    return OT_PLACE_TOP;
}

OT_CODE uint32_t CtrTouchOriginal_targetTap(CtrOriginalTargetTap* tap, const CtrOriginalTarget* target,
                                            bool pen, bool penWas, int16_t x, int16_t y, uint32_t frame,
                                            int32_t maxTravel, uint32_t maxFrames) {
    if (target == nullptr) {
        tap->target.runner = nullptr;
        return 0;
    }
    if (pen && !penWas) {
        *tap = (CtrOriginalTargetTap) {.target = *target, .frame = frame, .x = x, .y = y};
        return 0;
    }
    const CtrOriginalTarget* start = &tap->target;
    if (start->runner != target->runner || start->data != target->data || start->room != target->room ||
        start->heart != target->heart || start->button != target->button ||
        abs(x - tap->x) > maxTravel || abs(y - tap->y) > maxTravel || frame - tap->frame > maxFrames) {
        tap->target.runner = nullptr;
        return 0;
    }
    if (pen) return 0;
    tap->target.runner = nullptr;
    return penWas ? TOUCH_KEY_Z : 0;
}

#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
typedef struct {
    uint16_t object;
    int16_t entry;
    uint16_t returnIp;
    uint8_t role;
} OriginalDraw;

static const OriginalDraw originalDraws[] OT_DATA = {
#include CTRPORT_TOUCH_ORIGINAL_TABLE
};
// origfade: the rows of origfield's roles (touch_original.py LATE_ROLES), in its own late area so the shipped table
// above keeps its size and everything after it its place.
#define CTRPORT_TOUCH_ORIGINAL_LATE
static const OriginalDraw originalLateDraws[] OD_DATA = {
#include CTRPORT_TOUCH_ORIGINAL_TABLE
};
#undef CTRPORT_TOUCH_ORIGINAL_LATE

// One table's role for the draw (OT_TOP for none): its rows are sorted by object.
static OD_CODE CtrOriginalDrawRole otTableRole(const OriginalDraw* rows, unsigned count, int32_t object, int32_t entry,
                                               uint32_t returnIp) {
    unsigned lo = 0, hi = count;
    while (lo < hi) {
        unsigned mid = lo + (hi - lo) / 2;
        if (rows[mid].object < object) lo = mid + 1;
        else hi = mid;
    }
    for (; lo < count && rows[lo].object == object; lo++) {
        const OriginalDraw* row = &rows[lo];
        if (row->entry == entry && (row->returnIp == 0 || row->returnIp == returnIp)) return row->role;
    }
    return OT_TOP;
}
#endif

OT_CODE bool CtrTouchOriginal_hasDrawTable(void) {
#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
    return true;
#else
    return false;
#endif
}

// Reads both tables (no object has rows in both that match one draw).
OD_CODE CtrOriginalDrawRole CtrTouchOriginal_drawRole(int32_t object, int32_t entry, uint32_t returnIp) {
#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
    CtrOriginalDrawRole role = otTableRole(originalDraws, sizeof(originalDraws) / sizeof(originalDraws[0]), object,
                                           entry, returnIp);
    if (role != OT_TOP || sizeof(originalLateDraws) == 0) return role;
    return otTableRole(originalLateDraws, sizeof(originalLateDraws) / sizeof(originalLateDraws[0]), object, entry,
                       returnIp);
#else
    (void) object;
    (void) entry;
    (void) returnIp;
    return OT_TOP;
#endif
}

// The border's ideal place (global idealborder: 0 left, 1 right, 2 top, 3 bottom), room px. False: unreadable.
static const char otIdealBorder[] OT_DATA = "idealborder";
static OT_CODE bool otIdeal(VMContext* vm, int32_t index, float* out) {
    RValue v = VM_structGetVariableByVarName(vm, vm->globalScopeInstance, otIdealBorder, index);
    if (v.type == RVALUE_REAL) *out = (float) v.real;
    else if (v.type == RVALUE_INT32) *out = (float) v.int32;
#ifndef NO_RVALUE_INT64
    else if (v.type == RVALUE_INT64) *out = (float) v.int64;
#endif
    else return false;
    return true;
}

// origpadtext: the battle's writers (OT_TEXT) are one object and Draw for the box's text and for every
// monster's speech. The box's text goes below with the box (OT_MENU); speech stays on the top with its bubble or its
// monster. The game makes every box writer at the ideal border's top-left (the text script's and the battle
// controller's sites: 295 of the 490 writer creations in the Steam and GOG data, the same in both) and every speech
// writer at its monster, its bubble or its phone (the rest), so a writer is the box's while its place at creation
// (xstart, ystart) is that corner now: not a screen line, which a low bubble crosses (Sans's in the friends scene,
// at room y 370) and a raised box crosses the other way.
static OT_CODE CtrOriginalDrawRole otWriterRole(VMContext* vm, const Instance* writer) {
    float left, top;
    return vm->globalScopeInstance != nullptr && otIdeal(vm, 0, &left) && otIdeal(vm, 2, &top) &&
                   writer->xstart == left && writer->ystart == top
               ? OT_MENU
               : OT_TOP;
}

OT_CODE CtrOriginalDrawRole CtrTouchOriginal_currentDraw(const VMContext* vm) {
    if (vm == nullptr || vm->currentInstance == nullptr || vm->currentEventType != EVENT_DRAW) return OT_TOP;
    const Instance* self = vm->currentInstance;
    // The builder requires a default-sprite row to have no Draw handlers.
    // Runner tags its current instance and event type even without running code.
    CtrOriginalDrawRole role = CtrTouchOriginal_drawRole(self->objectIndex, -1, 0);
    if (role == OT_TOP && vm->currentEventSubtype == DRAW_NORMAL && vm->currentCodeIndex >= 0) {
        role = CtrTouchOriginal_drawRole(self->objectIndex, vm->currentCodeIndex, vm->ip);
        // A whole-event declaration also covers scripts it calls. Mixed rows only
        // name direct calls, so they cannot be selected by the saved caller here.
        for (const CallFrame* frame = vm->callStack; role == OT_TOP && frame != nullptr; frame = frame->parent) {
            if (frame->savedCurrentCodeIndex < 0) break;
            role = CtrTouchOriginal_drawRole(self->objectIndex, frame->savedCurrentCodeIndex, 0);
        }
    }
    return role == OT_TEXT ? otWriterRole((VMContext*) vm, self) : role;
}

static OT_CODE const Instance* borderSide(const Runner* runner, int32_t object) {
    Instance** list = runner->instancesByObject[object];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        const Instance* side = list[i];
        if (side->objectIndex == object && side->roomIndex == runner->currentRoomIndex && side->visible &&
            side->active && !side->destroyed && side->imageAlpha > 0.0f)
            return side;
    }
    return nullptr;
}

OT_CODE bool CtrTouchOriginal_readBorder(const Runner* runner, CtrOriginalBox* current, CtrOriginalBox* goal) {
    // Left, top, right and bottom on the verified 1.08 object roster.
    enum { OBJECT_COUNT = 1709, LEFT_BORDER = 759 };
    static const uint8_t scriptOrder[] OT_DATA = {0, 2, 1, 3};
    if (runner == nullptr || runner->dataWin == nullptr || runner->dataWin->objt.count != OBJECT_COUNT ||
        runner->instancesByObject == nullptr || runner->vmContext == nullptr) return false;
    VMContext* vm = runner->vmContext;
    if (vm->globalScopeInstance == nullptr) return false;
    for (int i = 0; i < 4; ++i) {
        const Instance* side = borderSide(runner, LEFT_BORDER + i);
        if (side == nullptr) return false;
        current->edge[i] = (i & 1) != 0 ? side->y : side->x;
        if (!otIdeal(vm, scriptOrder[i], &goal->edge[i])) return false;
    }
    return current->edge[0] <= current->edge[2] && current->edge[1] <= current->edge[3] &&
           goal->edge[0] <= goal->edge[2] && goal->edge[1] <= goal->edge[3];
}

OT_CODE bool CtrTouchOriginal_entryActive(const Runner* runner) {
    // UNDERTALE Steam and GOG 1.08. The base bucket includes descendants.
    enum { FIRST_STARTER = 143, LAST_STARTER = 146 };
    static const char starters[][18] OT_DATA = {
        "obj_battler", "obj_battlerflowey", "obj_battlerquick", "obj_battlerstory"
    };
    if (runner == nullptr || runner->dataWin == nullptr || runner->instancesByObject == nullptr ||
        runner->currentRoomIndex < 0 || runner->dataWin->objt.count <= LAST_STARTER)
        return false;

    Instance** bucket = runner->instancesByObject[FIRST_STARTER];
    for (ptrdiff_t i = 0; i < arrlen(bucket); ++i) {
        const Instance* starter = bucket[i];
        unsigned kind = (unsigned) starter->objectIndex - FIRST_STARTER;
        if (kind >= sizeof(starters) / sizeof(starters[0]) || !starter->active || starter->destroyed ||
            starter->roomIndex != runner->currentRoomIndex)
            continue;
        const char* name = runner->dataWin->objt.objects[starter->objectIndex].name;
        if (name != nullptr && strcmp(name, starters[kind]) == 0) return true;
    }
    return false;
}

static const char otBattler[] OD_DATA = "obj_battler"; // file scope: see otFlierVars
// Undyne's (47) is the one plain encounter that opens with the SOUL in the box rather than on FIGHT.
#define OT_SOUL_TURN_GROUP 47
OD_CODE CtrOriginalLayout CtrTouchOriginal_entryLayout(const Runner* runner) {
    // Only the exact battle starter goes to the battle room. Story, quick and tutorial starters stay stock.
    enum { BATTLER = 143 };
    int32_t room = runner->currentRoomIndex;
    if (strcmp(runner->dataWin->objt.objects[BATTLER].name, otBattler) != 0) return OT_LAYOUT_DARK_BOTTOM;
    // global.battlegroup, set before the starter is made; unreadable: the stock flight.
    const RValue* group = otLiveGroup(runner);
    if (group == nullptr || (group->type != RVALUE_REAL && group->type != RVALUE_INT32)) return OT_LAYOUT_DARK_BOTTOM;
    bool toBox = (group->type == RVALUE_REAL ? group->real : (double) group->int32) == OT_SOUL_TURN_GROUP;
    Instance** bucket = runner->instancesByObject[BATTLER];
    for (ptrdiff_t i = 0; i < arrlen(bucket); ++i) {
        const Instance* starter = bucket[i];
        if (starter->objectIndex == BATTLER && starter->active && !starter->destroyed && starter->roomIndex == room)
            return toBox ? OT_LAYOUT_ENTRY_BOX : OT_LAYOUT_ENTRY;
    }
    return OT_LAYOUT_DARK_BOTTOM;
}

// ===[ Original's battle menus on the twin ]===
OT_MENU_CODE bool CtrTouchOriginal_menuTaps(int32_t stylus, bool original, bool gameBelow, bool twin) {
    (void) gameBelow;
    // The twin is a tappable view of the stock menu: only Menus and SOUL draws it.
    return original && stylus == CTR_BATTLETOUCH_MENUS_SOUL && twin;
}

// ===[ Sans's menu bones and escape with the buttons on the lower screen ]===
// His bones move down low: the bone that sweeps the button row draws with the buttons
// (OT_HUD), the one in the menu box with the SOUL (OT_CURSOR), so where the player sees a bone, it hits. For his final
// kill the player drags the SOUL downwards all the way to the very bottom: the escape (the real
// FIGHT hidden, a fake one made at its place, an open box the SOUL pushes left, then down onto it) is dropped one view
// height (CtrTouchOriginal_escapeStep), and the lower screen continues the top below it. Sans's rows are the generated
// table's second part (touch_original.py's SANS_DECLARATIONS, all default sprites) in an array of their own, so the
// stock array keeps its bytes. All of it in its own last-appended late area.
#ifdef __3DS__
#define OS_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_origsans")))
#define OS_DATA __attribute__((section(".rodata_origsans_in_text")))
#else
#define OS_CODE
#define OS_DATA
#endif

#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
#define CTR_TOUCH_ORIGINAL_SANS
static const OriginalDraw sansDraws[] OS_DATA = {
#include CTRPORT_TOUCH_ORIGINAL_TABLE
};
#define SANS_END (sansDraws + sizeof(sansDraws) / sizeof(sansDraws[0]))
#endif

static OS_CODE CtrOriginalDrawRole sansRole(int32_t object) {
#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
    for (const OriginalDraw* row = sansDraws; row != SANS_END; ++row) {
        if (row->object == object) return (CtrOriginalDrawRole) row->role;
    }
#else
    (void) object;
#endif
    return OT_TOP;
}

// The first live instance of the object Sans's rows give `role`, or null.
static OS_CODE Instance* sansInstance(const Runner* runner, CtrOriginalDrawRole role) {
#ifdef CTRPORT_TOUCH_ORIGINAL_TABLE
    if (runner->instancesByObject == nullptr) return nullptr;
    for (const OriginalDraw* row = sansDraws; row != SANS_END; ++row) {
        if (row->role != role) continue;
        Instance** list = runner->instancesByObject[row->object];
        for (ptrdiff_t k = 0; k < arrlen(list); ++k) {
            if (!list[k]->destroyed && list[k]->active) return list[k];
        }
    }
#else
    (void) runner;
    (void) role;
#endif
    return nullptr;
}

// The view's height: the top screen's rows, which the lower screen continues.
static OS_CODE float escapeSpan(const Runner* runner) {
    if (runner->viewsEnabled && runner->views[0].enabled) {
        const GMLCamera* view = Runner_getCameraForView((Runner*) runner, 0);
        if (view != nullptr) return (float) view->viewHeight;
    }
    return runner->currentRoom != nullptr ? (float) runner->currentRoom->height : 0.0f;
}

OS_CODE float CtrTouchOriginal_escapeDrop(const Runner* runner) {
    const Instance* fight = sansInstance(runner, OT_ESCAPE_FIGHT);
    if (fight == nullptr) return 0.0f;
    float span = escapeSpan(runner);
    return span > 0.0f && fight->y >= span ? span : 0.0f;
}

// The moving box's rectangle on the lower screen while the escape is dropped, in its px (x0, y0, x1, y1, end
// exclusive; the twin's mapping, as CtrTouchOriginal_lowerFrame's), from its sprite as drawn; false otherwise. The
// present shows the trackpad field, then this part of the twin's own layer over it (the smaller moving box reads
// as on top of the field, its black fill hiding the field's lines; the SOUL inside it stays).
OS_CODE bool CtrTouchOriginal_escapeBox(const Runner* runner, int32_t* rect) {
    float drop = CtrTouchOriginal_escapeDrop(runner);
    const Instance* box = sansInstance(runner, OT_ESCAPE_BOX);
    if (drop <= 0.0f || box == nullptr || !box->visible || box->spriteIndex < 0 || runner->dataWin == nullptr) return false;
    const Sprite* sprite = &runner->dataWin->sprt.sprites[box->spriteIndex];
    const GMLCamera* view = runner->viewsEnabled && runner->views[0].enabled
                                ? Runner_getCameraForView((Runner*) runner, 0) : nullptr;
    float ox = view != nullptr ? (float) view->viewX : 0.0f;
    float oy = (view != nullptr ? (float) view->viewY : 0.0f) + drop;
    float width = view != nullptr ? (float) view->viewWidth
                                  : runner->currentRoom != nullptr ? (float) runner->currentRoom->width : 0.0f;
    if (width <= 0.0f) return false;
    float scale = 320.0f / width;
    float x = (float) box->x - (float) sprite->originX * (float) box->imageXscale;
    float y = (float) box->y - (float) sprite->originY * (float) box->imageYscale;
    rect[0] = (int32_t) floorf((x - ox) * scale);
    rect[1] = (int32_t) floorf((y - oy) * scale);
    rect[2] = (int32_t) ceilf((x + (float) sprite->width * (float) box->imageXscale - ox) * scale);
    rect[3] = (int32_t) ceilf((y + (float) sprite->height * (float) box->imageYscale - oy) * scale);
    if (rect[0] < 0) rect[0] = 0;
    if (rect[1] < 0) rect[1] = 0;
    if (rect[2] > 320) rect[2] = 320;
    if (rect[3] > 240) rect[3] = 240;
    return rect[2] > rect[0] && rect[3] > rect[1];
}

// File-scope, so the file's function-local statics keep their compiler numbers.
static const char osFloorName[] OS_DATA = "maxy";
static const char osConfirmName[] OS_DATA = "con";
static const char osFloorLost[] OS_DATA = "UNEXPECTED Sans escape left as it is: no numeric %s\n";

// An instance's variable by name, inline (the escape step is flattened: no out-of-line hash map read).
static inline __attribute__((always_inline)) RValue* osVar(VMContext* vm, Instance* inst, const char* name) {
    ptrdiff_t i = shgeti(vm->varNameMap, (char*) name);
    return i >= 0 ? IntRValueHashMap_findSlot(&inst->selfVars, vm->varNameMap[i].value) : nullptr;
}
static inline __attribute__((always_inline)) bool osNumber(const RValue* v, double* out) {
    if (v != nullptr && v->type == RVALUE_REAL) *out = v->real;
    else if (v != nullptr && v->type == RVALUE_INT32) *out = v->int32;
    else return false;
    return true;
}

// The drop is the game's state (where the fake FIGHT is), so nothing is kept. Each Step it follows what the renderer
// actually showed (never the requested layout alone): the twin shown on the last present,
// the escape lowered; not shown (the 3D slider up forcing a full-size frame, a refused target, the stylus off), stock;
// a skipped frame keeps what it had. Two limits: once Confirm is made (the fake FIGHT's con) nothing moves again, so
// the death sequence plays where the escape ended (later reads of the shifted rows only place the drawn SOUL, box and
// button: instance-local, gone at the room change); and the open box never goes back up (its Step moves it only
// down), so once below the stock floor the escape stays lowered, or the stock FIGHT would be out of its reach.
// Flattened: the hash map's inline read stays here, with no out-of-line copy in the object's shared text.
OS_CODE __attribute__((flatten)) void CtrTouchOriginal_escapeStep(Runner* runner) {
    Instance* fight = sansInstance(runner, OT_ESCAPE_FIGHT);
    Instance* box = sansInstance(runner, OT_ESCAPE_BOX);
    float span = escapeSpan(runner);
    VMContext* vm = runner->vmContext;
    if (fight == nullptr || box == nullptr || vm == nullptr || span <= 0.0f) return;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    bool buttonsBelow =
        turn.buttons && (layout == OT_LAYOUT_TWIN || layout == OT_LAYOUT_TURN || layout == OT_LAYOUT_FIELD);
    int shown = buttonsBelow ? CtrRenderer_originalTwinShown(runner) : 0;
    bool dropped = fight->y >= span;
    bool want = shown > 0 || (shown < 0 && dropped);
    if (want == dropped) return;
    double taken, floorNow;
    if (!osNumber(osVar(vm, fight, osConfirmName), &taken)) {
        logWarn(osFloorLost, osConfirmName);
        return;
    }
    if (taken != 0.0) return;
    RValue* lowest = osVar(vm, box, osFloorName);
    if (!osNumber(lowest, &floorNow)) {
        logWarn(osFloorLost, osFloorName);
        return;
    }
    if (!want && box->y > floorNow - span) return;
    // The box goes down only while its top is above maxy: the same floor, one view height lower (or back).
    float delta = want ? span : -span;
    if (lowest->type == RVALUE_REAL) lowest->real += delta;
    else lowest->int32 += (int32_t) delta;
    // As the game's own write of y: the collision grid learns the move.
    fight->y += delta;
    SpatialGrid_markInstanceAsDirty(runner->spatialGrid, fight);
}

OS_CODE CtrOriginalDrawRole CtrTouchOriginal_currentPlace(const Runner* runner, float* drop) {
    *drop = 0.0f;
    const VMContext* vm = runner->vmContext;
    CtrOriginalDrawRole role = CtrTouchOriginal_currentDraw(vm);
    // Sans's rows are default sprites, as the stock table's are matched first in currentDraw: the runner tags the
    // instance and the event type for that draw but leaves the subtype as it was (runner.c drawInstanceNormally).
    if (role == OT_TOP && vm != nullptr && vm->currentInstance != nullptr && vm->currentEventType == EVENT_DRAW)
        role = sansRole(vm->currentInstance->objectIndex);
    if (role == OT_TOP) return OT_TOP;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (layout == OT_LAYOUT_HELD_BEAM) return role == OT_HUD ? role : OT_TOP;
    if (layout != OT_LAYOUT_TWIN && layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD &&
        layout != OT_LAYOUT_OPENING_TURN) return OT_TOP;
    // The SOUL and the escape's box and button continue below while it is dropped.
    if (role == OT_CURSOR || role == OT_ESCAPE_FIGHT || role == OT_ESCAPE_BOX) {
        *drop = CtrTouchOriginal_escapeDrop(runner);
        if (*drop > 0.0f) return role;
    }
    if (role == OT_ESCAPE_FIGHT) role = OT_HUD; // until then a button with the others; the box stays on top
    return CtrTouchOriginal_drawsBelow(role) ? role : OT_TOP;
}

#ifdef ENABLE_WAD16
#ifdef __3DS__
#define SP_CODE __attribute__((noinline, noipa, flatten, optimize("Os"), section(".text_soulpick")))
#define SP_DATA __attribute__((section(".rodata_soulpick_in_text")))
#else
#define SP_CODE
#define SP_DATA
#endif
static const char spContactName[] SP_DATA = "on";

SP_CODE const Instance* CtrTouchOriginal_escapeFight(const Runner* runner) {
    Instance* fight = sansInstance(runner, OT_ESCAPE_FIGHT);
    VMContext* vm = runner->vmContext;
    if (fight == nullptr || vm == nullptr) return nullptr;
    // Normal Step clears on after reading it, then Collision sets it for the next Step. Read that latch, not
    // image_index: the old glow can still be visible after the SOUL has left the button.
    double contact, confirmed;
    if (!osNumber(osVar(vm, fight, spContactName), &contact) || contact != 1.0) return nullptr;
    return osNumber(osVar(vm, fight, osConfirmName), &confirmed) && confirmed == 0.0 ? fight : nullptr;
}
#endif

// ===[ trackpadgeom: a faded battle box shows one even opacity ]===
// The stock box is four stretched border sprites, 5 room px across. The left and right sides run from the top side's
// top down to the bottom side's top, so each lies under the top side at its upper corner; while the box resizes, the
// top and bottom sides also reach past the right side or stop short of it (their widths step by 6 texels). At full
// opacity that shows nothing. At origfade's partial opacity the overlap blends twice (Top: the top-left 3x3 at 223
// against the sides' 164 over black). While the box fades, each side is drawn without what a side before it in the
// order top, bottom, left, right covers. Its parts are draw_sprite_part draws of the same sprite at the same scale, so
// every pixel kept samples the texel it sampled, and parts that meet share their edge (the same float), so the
// rasterizer covers each pixel once. A side nothing before it overlaps keeps its own draw, and so does every side at
// full opacity: the box is then as before, byte for byte. No blend, alpha or other draw changes.
#ifdef __3DS__
#define TG_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_trackpadgeom")))
#define TG_DATA __attribute__((section(".rodata_trackpadgeom")))
#else
#define TG_CODE
#define TG_DATA
#endif

// The order the sides keep what they cover (left, top, right, bottom): top, bottom, left, right.
static const uint8_t tgRank[4] TG_DATA = {2, 0, 3, 1};

// A side's room rectangle (x0, y0, x1, y1, increasing) as the default draw places the item at (x, y): its corners as
// ctrDrawSprite works them out (local * scale + place), so an edge two sides share is the same float in both.
static TG_CODE bool tgSide(const DataWin* dw, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                           float* r) {
    if (tpag < 0 || (uint32_t) tpag >= dw->tpag.count) return false;
    const TexturePageItem* t = &dw->tpag.items[tpag];
    float lx0 = (float) t->targetX - ox, ly0 = (float) t->targetY - oy;
    float ax = lx0 * xs + x, bx = (lx0 + (float) t->targetWidth) * xs + x;
    float ay = ly0 * ys + y, by = (ly0 + (float) t->targetHeight) * ys + y;
    r[0] = ax < bx ? ax : bx;
    r[2] = ax < bx ? bx : ax;
    r[1] = ay < by ? ay : by;
    r[3] = ay < by ? by : ay;
    return r[0] < r[2] && r[1] < r[3];
}

// Side i's rectangle as its instance draws this frame (its default draw: unrotated, its sprite's frame at its place).
static TG_CODE bool tgDrawnSide(const Runner* runner, int32_t i, const TopBoxMap* map, float* r) {
    const Instance* side = borderSide(runner, LEFT_BORDER_OBJECT + i);
    if (side == nullptr || side->imageAngle != 0.0) return false;
    DataWin* dw = runner->dataWin;
    int32_t tpag = Renderer_resolveTPAGIndex(dw, side->spriteIndex, (int32_t) side->imageIndex);
    if (tpag < 0) return false;
    const Sprite* sprite = &dw->sprt.sprites[side->spriteIndex];
    float x = side->x, y = side->y, sx = side->imageXscale, sy = side->imageYscale;
    if (map != nullptr) mapTopBox(map, side, &x, &y, &sx, &sy);
    return tgSide(dw, tpag, x, y, (float) sprite->originX, (float) sprite->originY, sx, sy, r);
}

// Rectangle b less the rectangles over[0..n) (each overlapping it): disjoint rectangles in out, banded down b at every
// edge of over, each band's runs between over, a run continuing the one above it with the same ends merged into it.
static TG_CODE int32_t tgCut(const float* b, const float (*over)[4], int32_t n, float (*out)[4]) {
    float rows[8];
    int32_t bands = 0, count = 0;
    rows[bands++] = b[1];
    rows[bands++] = b[3];
    for (int32_t k = 0; k < n; ++k)
        for (int32_t e = 1; e <= 3; e += 2)
            if (over[k][e] > b[1] && over[k][e] < b[3]) rows[bands++] = over[k][e];
    for (int32_t i = 1; i < bands; ++i)
        for (int32_t j = i; j > 0 && rows[j - 1] > rows[j]; --j) {
            float t = rows[j];
            rows[j] = rows[j - 1];
            rows[j - 1] = t;
        }
    for (int32_t r = 0; r + 1 < bands; ++r) {
        float top = rows[r], bottom = rows[r + 1];
        if (!(top < bottom)) continue;
        float from = b[0];
        while (from < b[2]) {
            // The run from `from` to the nearest start of an over covering this band, then past that over.
            float to = b[2], past = b[2];
            for (int32_t k = 0; k < n; ++k) {
                const float* o = over[k];
                if (o[1] > top || o[3] < bottom || o[2] <= from) continue;
                float start = o[0] > from ? o[0] : from;
                if (start < to || (start == to && o[2] > past)) to = start, past = o[2];
            }
            if (from < to) {
                int32_t m = 0;
                while (m < count && !(out[m][0] == from && out[m][2] == to && out[m][3] == top)) ++m;
                if (m == count) {
                    out[count][0] = from;
                    out[count][1] = top;
                    out[count][2] = to;
                    ++count;
                }
                out[m][3] = bottom;
            }
            from = past;
        }
    }
    return count;
}

// Room rectangle q of the side drawn as item t at (x, y) (its rectangle side) as a draw_sprite_part: per axis the
// source texels it shows (an edge of the side keeps its own texel, 0 or the item's size; a cut, the texel there) and
// the room place of the first of them.
static TG_CODE void tgPart(const TexturePageItem* t, float x, float y, float ox, float oy, float xs, float ys,
                           const float* side, const float* q, CtrOriginalBoxPart* p) {
    for (int32_t a = 0; a < 2; ++a) {
        float place = a ? y : x, scale = a ? ys : xs, local = a ? (float) t->targetY - oy : (float) t->targetX - ox;
        float texels = (float) (a ? t->sourceHeight : t->sourceWidth);
        float drawn = (float) (a ? t->targetHeight : t->targetWidth);
        float rate = scale * drawn / texels; // room px per source texel, signed
        float lo = q[a], hi = q[a + 2];
        float sLo = lo == side[a] ? (rate > 0.0f ? 0.0f : texels) : ((lo - place) / scale - local) * texels / drawn;
        float sHi = hi == side[a + 2] ? (rate > 0.0f ? texels : 0.0f) : ((hi - place) / scale - local) * texels / drawn;
        p->src[a] = sLo < sHi ? sLo : sHi;
        p->size[a] = sLo < sHi ? sHi - sLo : sLo - sHi;
        p->at[a] = rate > 0.0f ? lo : hi;
        p->scale[a] = rate;
    }
}

TG_CODE int32_t CtrTouchOriginal_boxParts(const Runner* runner, int32_t tpag, float x, float y, float originX,
                                          float originY, float xscale, float yscale, float angle,
                                          CtrOriginalBoxPart* parts) {
    const VMContext* vm = runner->vmContext;
    DataWin* dw = runner->dataWin;
    if (angle != 0.0f || vm == nullptr || vm->currentInstance == nullptr || dw == nullptr ||
        dw->objt.count != BORDER_OBJECT_COUNT || runner->instancesByObject == nullptr)
        return -1;
    int32_t self = vm->currentInstance->objectIndex - LEFT_BORDER_OBJECT;
    if (self < 0 || self > 3 || CtrTouchOriginal_currentDraw(vm) != OT_BOX) return -1;
    // CtrTouchOriginal_place's fade of the box: the twin's layouts, part way.
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    uint8_t fade = CtrBattletouch_fade();
    if ((layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_FIELD && layout != OT_LAYOUT_TWIN) || fade == 0 || fade == 255)
        return -1;
    float side[4], over[3][4], kept[CTR_ORIGINAL_BOX_PARTS][4];
    if (!tgSide(dw, tpag, x, y, originX, originY, xscale, yscale, side)) return -1;
    TopBoxMap map;
    bool mapped = topBoxMap(runner, &map);
    int32_t n = 0;
    for (int32_t i = 0; i < 4; ++i) {
        float* o = over[n];
        if (tgRank[i] < tgRank[self] && tgDrawnSide(runner, i, mapped ? &map : nullptr, o) &&
            o[0] < side[2] && o[2] > side[0] && o[1] < side[3] && o[3] > side[1])
            ++n;
    }
    if (n == 0) return -1;
    int32_t count = tgCut(side, (const float (*)[4]) over, n, kept);
    const TexturePageItem* t = &dw->tpag.items[tpag];
    for (int32_t k = 0; k < count; ++k) tgPart(t, x, y, originX, originY, xscale, yscale, side, kept[k], &parts[k]);
    return count;
}

// ===[ trackpadgeom: the Bottom's frame at the stock sides' own widths and half the padding ]===
// The Top shows each stock side, 5 room px across at half size, 2 or 3 px wide by where it lies (the Froggit fight's box:
// left, right and bottom 2, top 3; the menu's text box: left, top and right 3, bottom 2). The Bottom drew every line
// 3 px. Now each line takes the width the Top shows for its side: the dialogue box mirrors each side's own pixels;
// the field (half the padding: CTR_TOUCH_ORIGINAL_FIELD_PAD) takes the widths of the sides as they are; the box moving
// between them, the text box's widths blended into those by the fade, as its place is. Without stock sides to read,
// the field keeps the old width all round (CtrTouchOriginal_stroke).
static const float tgTextBox[4] TG_DATA = {32.0f, 250.0f, 602.0f, 385.0f}; // the stock text box: left, top, right, bottom
// The file's existing functions, by their assembler names: new code that names them adds call edges, and GCC then
// reorders the old late areas (it moved CtrTouchOriginal_lowerRects in .text_origfade).
#ifdef __3DS__
bool tgView(const Runner* runner, float* ox, float* oy, float* scale) __asm__("otView");
void tgField(float buttonTop, int32_t* rect) __asm__("CtrTouchOriginal_field");
int32_t tgStroke(float roomPerPx) __asm__("CtrTouchOriginal_stroke");
bool tgReadBorder(const Runner* runner, CtrOriginalBox* current, CtrOriginalBox* goal) __asm__("CtrTouchOriginal_readBorder");
extern const TsState tgTs __asm__("tsState"); // trackpadshake's sample, by its assembler name (no new reference edge)
#else
#define tgView otView
#define tgField CtrTouchOriginal_field
#define tgStroke CtrTouchOriginal_stroke
#define tgReadBorder CtrTouchOriginal_readBorder
#define tgTs tsState
#endif

// The view place the Top drew this frame (room px, x and y), for the stock sides' pixels: trackpadshake's beginView
// sample (CtrTouchOriginal_viewDrawn) gives the room origin's surface px as drawn and at the rest; the drawn place is
// the rest moved by their difference, and where view_snap applied (as tsShake reads it) the Top's origin sits on its
// biased-floor output px, so the place moves by that rounding too. Only this frame's sample of this room's view 0
// counts; without one (no views, no sample yet, a new frame or room) the camera's place as before. scale: Bottom px
// per room px; the sample's surface px per room px is perBottom * scale.
static TG_CODE void tgDrawnPlace(const Runner* runner, float scale, float* place) {
    const TsState* t = &tgTs;
    if (!runner->viewsEnabled || !runner->views[0].enabled || t->frame != runner->frameCount ||
        t->drawnRoom != runner->currentRoom)
        return;
    uint32_t snap = t->shift > 0 ? tsSnapOn() : 0;
    float bias = snap == 0 ? 0.0f : snap == 2 ? 0.484375f : 0.515625f;
    for (int i = 0; i < 2; ++i) {
        float perRoom = t->perBottom[i] * scale;
        if (perRoom <= 0.0f) return;
    }
    for (int i = 0; i < 2; ++i) {
        float perRoom = t->perBottom[i] * scale, drawn = t->origin[i];
        if (snap != 0) {
            float s = (float) (1 << t->shift);
            drawn = s * floorf(t->origin[i] / s + bias);
        }
        place[i] = t->restDrawn[i] + (t->originRest[i] - drawn) / perRoom;
    }
}

TG_CODE int32_t CtrTouchOriginal_span(float edge, float origin, float scale, int32_t* first) {
    int32_t lo = (int32_t) ceilf((edge - origin) * scale - 0.25f);
    int32_t hi = (int32_t) ceilf((edge + 5.0f - origin) * scale - 0.25f);
    *first = lo;
    return hi - lo;
}

// otLowerFrame's frame (same layouts, field, fade and moving box), with each line's own width in stroke[0..3].
static TG_CODE bool tgLowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke) {
    int32_t* moving = rect + 4;
    moving[0] = moving[1] = moving[2] = moving[3] = 0;
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if (layout != OT_LAYOUT_PAD && layout != OT_LAYOUT_FIELD && layout != OT_LAYOUT_TWIN &&
        layout != OT_LAYOUT_TURN && layout != OT_LAYOUT_OPENING_TURN)
        return false;
    float ox, oy, scale;
    if (!tgView(runner, &ox, &oy, &scale)) return false;
    int32_t field[4];
    tgField(turn.buttons && twinDrawn ? floorf(((float) turn.buttonY - oy) * scale) : -1.0f, field);
    bool fading = twinDrawn && !CtrBattletouch_noFade();
    uint32_t fade = layout == OT_LAYOUT_PAD || (!fading && layout == OT_LAYOUT_FIELD) ? 255u
                    : !fading                                                       ? 0u
                                                                                    : CtrBattletouch_fade();
    // The stock sides as the Top shows them now: each one's first pixel and width. The mirrored text box (fade 0) takes
    // them through the view the Top drew (tgDrawnPlace: its snapped place, the shake's too), as its pixels are the
    // Top's; the field and the moving box keep the camera's (trackpadshake moves them by the Top's move).
    CtrOriginalBox now, goal;
    bool sides = tgReadBorder(runner, &now, &goal);
    float place[2] = {ox, oy};
    if (fade == 0u) tgDrawnPlace(runner, scale, place);
    int32_t first[4], width[4];
    for (int i = 0; i < 4; ++i)
        width[i] = sides ? CtrTouchOriginal_span(now.edge[i], place[i & 1], scale, &first[i])
                         : tgStroke(1.0f / scale);
    if (fade == 255u || (fade == 0u && !sides)) {
        for (int i = 0; i < 4; ++i) rect[i] = field[i], stroke[i] = width[i];
        return fade == 255u;
    }
    if (fade == 0u) {
        // The borders mirrored as the Top shows them: each side's own pixels.
        for (int i = 0; i < 4; ++i) rect[i] = first[i] + (i >= 2 ? width[i] : 0), stroke[i] = width[i];
        return rect[2] - rect[0] > stroke[0] + stroke[2] && rect[3] - rect[1] > stroke[1] + stroke[3];
    }
    // A box from the stock text box (its sides' pixels and widths) to the field (the sides' widths now), by the fade.
    float weight = (float) fade / 255.0f;
    for (int i = 0; i < 4; ++i) {
        int32_t at, w = CtrTouchOriginal_span(tgTextBox[i], (i & 1) != 0 ? oy : ox, scale, &at);
        float edge = (float) (at + (i >= 2 ? w : 0));
        moving[i] = (int32_t) floorf(edge + ((float) field[i] - edge) * weight + 0.5f);
        stroke[i] = (int32_t) floorf((float) w + (float) (width[i] - w) * weight + 0.5f);
    }
    if (moving[2] - moving[0] <= stroke[0] + stroke[2] || moving[3] - moving[1] <= stroke[1] + stroke[3])
        moving[0] = moving[2] = 0;
    for (int i = 0; i < 4; ++i) rect[i] = field[i];
    return true;
}

// One frame's four lines as filled rectangles (x0, y0, x1, y1, black), each line's own width (left, top, right, bottom)
// inward: the top and bottom lines whole, the sides between.
static TG_CODE int32_t tgLines(const int32_t* q, const int32_t* s, int32_t (*out)[5]) {
    const int32_t lines[4][4] = {{q[0], q[1], q[2], q[1] + s[1]}, {q[0], q[3] - s[3], q[2], q[3]},
                                 {q[0], q[1] + s[1], q[0] + s[0], q[3] - s[3]},
                                 {q[2] - s[2], q[1] + s[1], q[2], q[3] - s[3]}};
    for (int i = 0; i < 4; ++i) {
        for (int k = 0; k < 4; ++k) out[i][k] = lines[i][k];
        out[i][4] = 0;
    }
    return 4;
}

#ifdef __3DS__
// The twin layer's sprite path (ctr_renderer.c's originalTwinSprite asks here first): a faded side's parts on the
// running table's draw_sprite_part (the top screen's, as the side itself goes: a box draw is never sent below), true;
// false for every other draw, which the slot then sends to its old body (CtrRenderer_originalTwinSpriteAt), so the
// slot keeps its call edge and its file's functions keep their order (layout.md: removing a call edge reorders).
bool CtrTouchOriginal_twinParts(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float sx,
                                float sy, float angle, uint32_t color, float alpha);
TG_CODE bool CtrTouchOriginal_twinParts(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float sx,
                                        float sy, float angle, uint32_t color, float alpha) {
    CtrOriginalBoxPart parts[CTR_ORIGINAL_BOX_PARTS];
    int32_t n = CtrTouchOriginal_boxParts(renderer->runner, tpag, x, y, ox, oy, sx, sy, angle, parts);
    if (n < 0) return false;
    for (const CtrOriginalBoxPart* p = parts; p < parts + n; ++p)
        renderer->vtable->drawSpritePart(renderer, tpag, p->src[0], p->src[1], p->size[0], p->size[1], p->at[0],
                                         p->at[1], p->scale[0], p->scale[1], 0.0f, p->at[0], p->at[1], color, alpha);
    return true;
}
#endif

// ===[ fieldfade: the trackpad field holds its lines and fades to half ]===
// The bottom battle box does not twitch. It fades to 50 percent opacity when the battle box expands to trackpad mode,
// and back to full opacity when it moves back and shows the dialogue.
// Twitch: trackpadgeom gives each field line the width the Top shows for its stock side (2 or 3 px by where the side
// lies), read from the side's live place, and blends the moving box's lines from the text box's widths toward those.
// A box that moves while the field is up (Papyrus's last attack follows the SOUL in 5 room px steps), or the borders'
// own 15 px Steps while the box grows and shrinks, flip a line between 2 and 3 px. Now the field's end of the move has
// one set of widths: those of the box the game set (idealborder), taken on the first frame that leaves the dialogue
// box (the expansion's first, or the field's when it cuts in) and held through the expansion, the field and the return.
// The moving box blends the text box's (fixed) widths toward them by the fade; no frame reads the live sides. The hold
// ends on a confirmed exit: a dialogue-box frame (fade 0), a present that shows no frame, or a runner frame with no
// present of this frame at all (a gap over one frame: a scene or fight that ended unseen; also a skipped present, which
// frame skip off never makes). A box at rest shows the widths it showed before; the field's place
// and its shake (trackpadshake) are as before.
// Fade: the Bottom frame's ink is 1 - fade / 510 of full: the dialogue box (fade 0) full, the field (255) half, the
// moving box between by the turn's own fade, out and back. The ink stays opaque (its level over the black Bottom), so
// no part blends with another: no corner shows twice.
#ifdef __3DS__
#define FF_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_fieldfade")))
#define FF_BSS __attribute__((section(".bss_fieldfade,\"aw\",%nobits @")))
int32_t ffSpan(float edge, float origin, float scale, int32_t* first) __asm__("CtrTouchOriginal_span");
int32_t ffLines(const int32_t* q, const int32_t* s, int32_t (*out)[5]) __asm__("tgLines");
extern const float ffTextBox[4] __asm__("tgTextBox");
#else
#define FF_CODE
#define FF_BSS
#define ffSpan CtrTouchOriginal_span
#define ffLines tgLines
#define ffTextBox tgTextBox
#endif
typedef struct {
    int32_t frame;    // the runner frame a frame other than the dialogue box was last drawn in
    uint8_t fade;     // the frame this present draws: 0 the dialogue box, 255 the field, between the moving box
    uint8_t held;     // width holds the field's lines (left, top, right, bottom)
    uint8_t width[4];
    uint8_t dim;      // dateonset: 255 less the field's onset level this present (0: none, or arrived)
    float shade;      // padexit: the share of the frame the outgoing cover darkened (1 - otCoverSample)
} FfState;
static FfState ffState FF_BSS;

// ===[ dateonset: Papyrus's date fades its field in ]===
// The full screen box fades in on the Bottom instead of appearing at once, with the same fade duration as a battle's
// change from the battle box to the big trackpad box.
// The date shows the field alone (PAD: no buttons) from the date heart's first steerable Step to the room's end; it cut
// in at the ghost's level. Now its ink rises a share a Step, from the first Step that shows it (about 1/N of the level)
// to the ghost's CTR_BATTLETOUCH_AID_ALPHA on the N-th, at the field's full place from the first: the shares a battle's
// fade takes over N Steps of resize. N is a battle's own expansion time (CtrTouchOriginal_fadeStep: each edge 15 room
// px a Step, snapping within 15) for the game's standard box, the Ruins' (the game's border setup 3), from the stock
// text box: its sides travel 205 room px, 14 Steps (467 ms at 30 Steps a second, the battle room's and the date's
// speed). The battle fades, which follow each fight's own box, are unchanged. Stepped where the turn's fade is, after
// each Step whose Bottom is not borrowed (CtrMidfight_afterStep: the Options menu pauses the game and the Bottom's
// choice stands), once a Step (a repeat in the same frame takes nothing), so a held, skipped or paused present never
// moves it, and the heart's later locks keep the field as it is. A Step that chooses no date field (another layout:
// the stylus off, the game below; another room or runner) ends it: the next one fades in.
static const float doStandardBox[4] = {237.0f, 250.0f, 397.0f, 385.0f}; // left, top, right, bottom
static struct {
    const Runner* runner;
    const Room* room;
    uint32_t frame; // the runner frame last stepped
    uint8_t step;   // the Steps this field has shown, up to doSteps() (0: none)
    uint8_t dim;    // 255 less the field's share of the ghost's level (0: no onset under way, or arrived)
} doOnset;

static uint8_t doSteps(void) {
    float travel = 0.0f;
    for (int i = 0; i < 4; ++i) {
        float d = fabsf(doStandardBox[i] - ffTextBox[i]);
        if (d > travel) travel = d;
    }
    return (uint8_t) ceilf(travel / 15.0f);
}

void CtrTouchOriginal_dateOnsetStep(const Runner* runner, bool field) {
    uint32_t frame = (uint32_t) runner->frameCount;
    bool same = doOnset.runner == runner && doOnset.room == runner->currentRoom;
    if (same && doOnset.frame == frame) return;
    doOnset.runner = runner;
    doOnset.room = runner->currentRoom;
    doOnset.frame = frame;
    if (!field) {
        doOnset.step = doOnset.dim = 0;
        return;
    }
    if (!same || doOnset.step == 0) doOnset.step = 0, doOnset.dim = 255;
    uint8_t steps = doSteps();
    if (doOnset.step >= steps) return;
    // fadeStep's share of what is left, the Steps after this one left to go: the battle's own values, Step by Step.
    int32_t left = steps - ++doOnset.step, level = 255 - doOnset.dim;
    doOnset.dim = (uint8_t) (255 - (255 + level * left + (left + 1) / 2) / (left + 1));
}

// fieldpredraw's rectangles (the moving box alone, its black interior then its lines), with the field's held widths;
// records the present's fade for CtrTouchOriginal_fieldOpacity.
FF_CODE int32_t CtrTouchOriginal_fieldRects(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]) {
    int32_t rect[8], stroke[4];
    FfState* s = &ffState;
    float ox, oy, scale;
    s->shade = 1.0f - otCoverSample(runner);
    if (!tgLowerFrame(runner, twinDrawn, rect, stroke) || !tgView(runner, &ox, &oy, &scale)) {
        s->held = 0;
        return 0;
    }
    // tgLowerFrame's fade.
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    bool fading = twinDrawn && !CtrBattletouch_noFade();
    uint8_t fade = layout == OT_LAYOUT_PAD || (!fading && layout == OT_LAYOUT_FIELD) ? 255 : !fading ? 0
                                                                                      : CtrBattletouch_fade();
    s->fade = fade;
    s->dim = layout == OT_LAYOUT_PAD ? doOnset.dim : 0;
    if (fade == 0) {
        s->held = 0;
    } else {
        if (s->held == 0 || (uint32_t) (runner->frameCount - s->frame) > 1u) {
            // The sides the game set, as the Top will show them at rest (tgLowerFrame's camera place).
            CtrOriginalBox now, goal;
            bool sides = tgReadBorder(runner, &now, &goal);
            for (int i = 0; i < 4; ++i) {
                int32_t first;
                s->width[i] = (uint8_t) (sides ? ffSpan(goal.edge[i], (i & 1) != 0 ? oy : ox, scale, &first)
                                               : tgStroke(1.0f / scale));
            }
            s->held = 1;
        }
        s->frame = runner->frameCount;
        // The text box's widths (tgLowerFrame's) blended toward the held ones by the fade: the held ones at 255.
        float weight = (float) fade / 255.0f;
        for (int i = 0; i < 4; ++i) {
            int32_t at, w = ffSpan(ffTextBox[i], (i & 1) != 0 ? oy : ox, scale, &at);
            stroke[i] = (int32_t) floorf((float) w + (float) (s->width[i] - w) * weight + 0.5f);
        }
    }
    const int32_t* moving = rect + 4;
    if (moving[2] <= moving[0]) return ffLines(rect, stroke, rects);
    for (int k = 0; k < 4; ++k) rects[0][k] = moving[k];
    rects[0][4] = 1;
    return 1 + ffLines(moving, stroke, rects + 1);
}

// The Bottom frame's opacity for the rectangles CtrTouchOriginal_fieldRects gave this present. ghostopt: the battle
// box outline is as faint as the ghost soul, so the two stay consistent. The field (fade 255) is at the
// ghost's CTR_BATTLETOUCH_AID_ALPHA (1/3), the dialogue box (0) full, the moving box between by the fade.
// dateonset: the date's field by its onset's share. padexit: times the light the outgoing cover left on the box (its
// black is black, so the moving box's interior stays).
FF_CODE float CtrTouchOriginal_fieldOpacity(void) {
    float level = 1.0f - (float) ffState.fade * ((1.0f - CTR_BATTLETOUCH_AID_ALPHA) / 255.0f);
    return (ffState.dim == 0 ? level : level * (float) (255 - ffState.dim) / 255.0f) * (1.0f - ffState.shade);
}

// padexit: the light the cover left on the frame CtrTouchOriginal_fieldRects gave this present (the pen SOUL's too),
// independent of the date's onset (which dims the frame only).
FF_CODE float CtrTouchOriginal_coverLight(void) {
    return 1.0f - ffState.shade;
}

// ===[ trackpadpensoul: the SOUL under the pen on the trackpad field ]===
// In Original Trackpad mode, the Bottom draws the pen SOUL while a stroke can steer. Its motion excludes the pen
// travel blocked by the Top box, independently on each axis. The picture still fits within the Bottom field's lines,
// tracks its shake, uses the live SOUL's own sprite and frame, and disappears on lift or when steering locks.
//
// Draw only, at the present (ctr_renderer.c's presentOriginalFrame, right after the field's lines). The pen is the sample
// this frame's take consumed, while its stroke steers (CtrBattletouch_penSample: the take before the Step, so the frame
// of the pen-down shows it, every held frame shows it once, and the frame of the lift does not). The lock is the Top's:
// the take steered the SOUL (the core's kind, or turned gravity's law) and the Step left it steerable (the after-Step
// scene's steering, as the Top's ghost). Input, the game, the hint and the Top picture are untouched.
#define PS_CODE __attribute__((noinline, noipa, used, optimize("Os"), section(".text.pensoul")))
enum { PS_OBJECTS = CTR_PEN_OBJECTS, PS_PURPLE = CTR_PEN_PURPLE };
#ifdef __3DS__
// The file's existing functions by their assembler names (no new call edge in the file's call graph, as tg* above).
int32_t psLowerRects(const Runner* runner, bool twinDrawn, int32_t (*rects)[5]) __asm__("CtrTouchOriginal_lowerRects");
bool psLowerFrame(const Runner* runner, bool twinDrawn, int32_t* rect, int32_t* stroke) __asm__("CtrTouchOriginal_lowerFrame");
float psEscapeDrop(const Runner* runner) __asm__("CtrTouchOriginal_escapeDrop");
#else
#define psLowerRects CtrTouchOriginal_lowerRects
#define psLowerFrame CtrTouchOriginal_lowerFrame
#define psEscapeDrop CtrTouchOriginal_escapeDrop
// Host builds of this file without the stylus's (most of its fixtures): no stroke.
__attribute__((weak)) bool CtrBattletouch_penSample(float* px, float* py);
__attribute__((weak)) bool CtrBattletouch_originalTrackpad(void);
__attribute__((weak)) const void* CtrBattletouch_penOwner(const Runner* runner);
#endif

static PS_CODE bool psStroke(float* pen) {
#ifndef __3DS__
    if (CtrBattletouch_penSample == nullptr || CtrBattletouch_originalTrackpad == nullptr) return false;
#endif
    return CtrBattletouch_originalTrackpad() && CtrBattletouch_penSample(&pen[0], &pen[1]);
}

// The SOUL the trackpad steers: this frame's take's own, by identity after the Step (z_battletouch.c's
// CtrBattletouch_penOwner): the purple or red heart, a steered scene's, Omega's or a choice screen's, the green SOUL.
static PS_CODE const Instance* psSoul(const Runner* runner, bool* purple) {
#ifndef __3DS__
    if (CtrBattletouch_penOwner == nullptr) return nullptr;
#endif
    const Instance* soul = (const Instance*) CtrBattletouch_penOwner(runner);
    *purple = soul != nullptr && soul->objectIndex == PS_PURPLE;
    return soul;
}

PS_CODE bool CtrTouchOriginal_penSoul(const Runner* runner, bool twinDrawn, const CtrOriginalPenDraw* drawn,
                                      CtrOriginalPenSoul* out) {
    float pen[2];
    if (runner == nullptr || runner->dataWin == nullptr || runner->dataWin->objt.count != PS_OBJECTS ||
        runner->instancesByObject == nullptr || !psStroke(pen))
        return false;
    // The Bottom showing the field, as this present draws it: the field's lines alone (4 rectangles), or a box moving
    // over it that lies on the field's own place (its fill and 4 lines; at the fade's last steps it has arrived before
    // the fade reads 255). Not the text box (fade 0), nor a box elsewhere; and the real SOUL not continuing on the
    // Bottom (the escape's drop).
    CtrOriginalTurn turn;
    CtrOriginalLayout layout = CtrBattletouch_below(&turn);
    if ((layout != OT_LAYOUT_PAD && layout != OT_LAYOUT_FIELD) || psEscapeDrop(runner) > 0.0f) return false;
    int32_t q[CTR_ORIGINAL_FRAME_RECTS][5], field[4];
    int32_t n = psLowerRects(runner, twinDrawn, q);
    const int32_t(*lines)[5] = q;
    if (n == 5) {
        int32_t frame[8], stroke[4];
        if (!psLowerFrame(runner, twinDrawn, frame, stroke)) return false;
        for (int i = 0; i < 4; ++i)
            if (frame[4 + i] != frame[i]) return false;
        lines = q + 1;
    } else if (n != 4) {
        return false;
    }
    // The shake: the drawn lines' corner from the field's. Inside the lines (tgLines: top, bottom, left, right): left,
    // top, right, bottom, end exclusive.
    tgField(-1.0f, field);
    const float off[2] = {(float) (lines[0][0] - field[0]), (float) (lines[0][1] - field[1])};
    const float wall[4] = {(float) lines[2][2], (float) lines[0][3], (float) lines[3][0], (float) lines[1][1]};
    bool purple = false;
    const Instance* soul = psSoul(runner, &purple);
    DataWin* dw = runner->dataWin;
    if (soul == nullptr || !soul->visible) return false;
    // The Top's own draw of it this frame, when recorded: what the Top shows, even after the SOUL's sprite or frame
    // changed (Sans f450: drawn red, its sprite blue by the present). A record of another frame or instance is none.
    const CtrOriginalPenDraw* d =
        drawn->frame == (uint32_t) runner->frameCount + 1u && drawn->soul == soul ? drawn : nullptr;
    int32_t tpag = d != nullptr ? d->tpag : CtrTouchOriginal_penItem(runner, soul);
    float ox, oy, scale;
    if (tpag < 0 || !tgView(runner, &ox, &oy, &scale)) return false;
    const TexturePageItem* t = &dw->tpag.items[tpag];
    // Else its own draw now: the purple SOUL's draw_sprite (unscaled, upright, white), the heart's default draw. Either
    // at full opacity.
    float xs = d != nullptr ? d->xscale : purple ? 1.0f : soul->imageXscale;
    float ys = d != nullptr ? d->yscale : purple ? 1.0f : soul->imageYscale;
    float angle = fmodf(d != nullptr ? d->angle : purple ? 0.0f : (float) soul->imageAngle, 360.0f);
    if (angle < 0.0f) angle += 360.0f;
    out->tpag = tpag;
    out->colour = d != nullptr ? d->colour : purple ? 0xFFFFFFu : soul->imageBlend;
    out->soul = soul;
    out->drawn = d;
    for (int i = 0; i < 4; ++i) out->wall[i] = (int32_t) wall[i];
    // The renderer's turn (setDrawTransform: -angle in radians), exact at the quarter turns.
    float c = 1.0f, s = 0.0f;
    if (angle == 90.0f) c = 0.0f, s = -1.0f;
    else if (angle == 180.0f) c = -1.0f;
    else if (angle == 270.0f) c = 0.0f, s = 1.0f;
    else if (angle != 0.0f) c = cosf(-angle * 0.017453292f), s = sinf(-angle * 0.017453292f);
    // The item's x and y axes in lower-screen px (the Bottom shows the room at scale px a room px), and its corners put
    // so the SOUL's middle (the pad's: the sprite's centre, the item's bounding box's; the origin cancels out) lands on
    // the middle of the projected pen pixel, moved with the field.
    const float ax = c * xs * scale, ay = s * xs * scale, bx = -s * ys * scale, by = c * ys * scale;
    const float mx = (float) t->boundingWidth * 0.5f, my = (float) t->boundingHeight * 0.5f;
    const float at[2] = {pen[0] + 0.5f + off[0] - (ax * mx + bx * my),
                         pen[1] + 0.5f + off[1] - (ay * mx + by * my)};
    const float u0 = (float) t->targetX, v0 = (float) t->targetY;
    const float lu[4] = {u0, u0 + (float) t->targetWidth, u0 + (float) t->targetWidth, u0};
    const float lv[4] = {v0, v0, v0 + (float) t->targetHeight, v0 + (float) t->targetHeight};
    float lo[2] = {1e9f, 1e9f}, hi[2] = {-1e9f, -1e9f};
    for (int k = 0; k < 4; ++k) {
        out->x[k] = at[0] + ax * lu[k] + bx * lv[k];
        out->y[k] = at[1] + ay * lu[k] + by * lv[k];
        lo[0] = fminf(lo[0], out->x[k]), hi[0] = fmaxf(hi[0], out->x[k]);
        lo[1] = fminf(lo[1], out->y[k]), hi[1] = fmaxf(hi[1], out->y[k]);
    }
    // Onto whole pixels (its nearest), then against the walls: all of it inside the lines. A SOUL wider or taller than
    // the inside is not drawn.
    float move[2];
    for (int i = 0; i < 2; ++i) {
        float size = hi[i] - lo[i];
        if (size > wall[i + 2] - wall[i]) return false;
        float place = fmaxf(wall[i], fminf(floorf(lo[i] + 0.5f), floorf(wall[i + 2] - size)));
        move[i] = place - lo[i];
    }
    out->raw[0] = out->x[0], out->raw[1] = out->y[0];
    for (int k = 0; k < 4; ++k) out->x[k] += move[0], out->y[k] += move[1];
    return true;
}

// The frame's item, wrapped as renderer.h's Renderer_resolveTPAGIndex does; written out here because at -Os GCC keeps
// that static inline out of line, in a default text section ahead of the fixed areas (P1: +96 B for all after).
PS_CODE int32_t CtrTouchOriginal_penItem(const Runner* runner, const void* instance) {
    const Instance* soul = instance;
    const DataWin* dw = runner->dataWin;
    if (soul->spriteIndex < 0 || (uint32_t) soul->spriteIndex >= dw->sprt.count) return -1;
    const Sprite* sp = &dw->sprt.sprites[soul->spriteIndex];
    if (sp->textureCount == 0) return -1;
    int32_t frame = (int32_t) soul->imageIndex % (int32_t) sp->textureCount;
    if (frame < 0) frame += (int32_t) sp->textureCount;
    int32_t tpag = sp->tpagIndices[frame];
    return tpag < 0 || (uint32_t) tpag >= dw->tpag.count ? -1 : tpag;
}

PS_CODE bool CtrTouchOriginal_penPin(const CtrOriginalPenSoul* m, int32_t* box) {
    for (int i = 0; i < 2; ++i) {
        int32_t move = 0;
        if (box[i + 2] - box[i] > m->wall[i + 2] - m->wall[i]) return false;
        if (box[i] < m->wall[i]) move = m->wall[i] - box[i];
        if (box[i + 2] > m->wall[i + 2]) move = m->wall[i + 2] - box[i + 2];
        box[i] += move, box[i + 2] += move;
    }
    return true;
}

PS_CODE bool CtrTouchOriginal_penFit(const CtrOriginalPenSoul* m, const float* x, const float* y, int32_t* box) {
    for (int k = 1; k < 4; ++k)
        if (fabsf((x[k] - x[0]) - (m->x[k] - m->x[0])) > 1.0f / 64.0f ||
            fabsf((y[k] - y[0]) - (m->y[k] - m->y[0])) > 1.0f / 64.0f)
            return false;
    const float corner[2] = {x[0], y[0]};
    for (int i = 0; i < 2; ++i) {
        int32_t move = (int32_t) floorf(m->raw[i] - corner[i] + 0.5f);
        box[i] += move, box[i + 2] += move;
    }
    return CtrTouchOriginal_penPin(m, box);
}

// Each sample's texture point (u, v): the inverse of the quad's two edges from corner 0 (corner 1 is u = w, corner 3
// is v = h), half-open on both. The pixels are written at their place in the box of every pixel with a sample point
// in the quad's bounds, then moved up and left onto the box of those with one inside it (the pixels a turned quad's
// corners leave empty drop out).
PS_CODE bool CtrTouchOriginal_penRaster(const uint32_t* texels, int32_t w, int32_t h, const float* sx, const float* sy,
                                        int32_t* box, uint32_t* out, CtrOriginalPenTies* ties) {
    if (w < 1 || h < 1 || w > CTR_PEN_RASTER || h > CTR_PEN_RASTER) return false;
    for (int32_t i = 0; i < w * h; ++i)
        if ((texels[i] & 255u) != 0 && (texels[i] & 255u) != 255u) return false;
    const float ex = sx[1] - sx[0], ey = sy[1] - sy[0], fx = sx[3] - sx[0], fy = sy[3] - sy[0];
    const float det = ex * fy - ey * fx;
    if (det == 0.0f) return false;
    float lo[2] = {sx[0], sy[0]}, hi[2] = {sx[0], sy[0]};
    for (int k = 1; k < 4; ++k) {
        lo[0] = fminf(lo[0], sx[k]), hi[0] = fmaxf(hi[0], sx[k]);
        lo[1] = fminf(lo[1], sy[k]), hi[1] = fmaxf(hi[1], sy[k]);
    }
    // Pixel p's sample points are 2p + 0.5 and 2p + 1.5: the first pixel with one at or past lo, the last with one
    // before hi.
    int32_t b[4];
    for (int i = 0; i < 2; ++i) {
        b[i] = (int32_t) ceilf((lo[i] - 1.5f) * 0.5f);
        b[i + 2] = (int32_t) ceilf((hi[i] - 0.5f) * 0.5f);
    }
    if (b[2] - b[0] > CTR_PEN_RASTER || b[3] - b[1] > CTR_PEN_RASTER) return false;
    int32_t used[4] = {b[2], b[3], b[0], b[1]};
    for (int32_t py = b[1]; py < b[3]; ++py) {
        for (int32_t px = b[0]; px < b[2]; ++px) {
            uint32_t sum[4] = {0, 0, 0, 0};
            bool any = false;
            for (int s = 0; s < 4; ++s) {
                const float qx = (float) (2 * px + (s & 1)) + 0.5f - sx[0];
                const float qy = (float) (2 * py + (s >> 1)) + 0.5f - sy[0];
                const float u = (qx * fy - qy * fx) / det * (float) w, v = (ex * qy - ey * qx) / det * (float) h;
                if (u > -1.0f && u < (float) w + 1.0f && v > -1.0f && v < (float) h + 1.0f) {
                    const float edge = fminf(fabsf(u - floorf(u + 0.5f)), fabsf(v - floorf(v + 0.5f)));
                    ties->near16 += edge < 1.0f / 16.0f;
                    ties->near256 += edge < 1.0f / 256.0f;
                }
                if (!(u >= 0.0f && u < (float) w && v >= 0.0f && v < (float) h)) continue;
                any = true;
                const uint32_t t = texels[(int32_t) v * w + (int32_t) u];
                if ((t & 255u) == 0) continue;
                for (int c = 0; c < 4; ++c) sum[c] += t >> (24 - 8 * c) & 255u;
            }
            uint32_t v = 0;
            for (int c = 0; c < 4; ++c) {
                ties->inexact += (sum[c] & 3u) != 0;
                ties->halfway += (sum[c] & 3u) == 2;
                v |= ((sum[c] + 2u) >> 2) << (24 - 8 * c);
            }
            out[(py - b[1]) * CTR_PEN_RASTER + (px - b[0])] = v;
            if (!any) continue;
            used[0] = px < used[0] ? px : used[0], used[1] = py < used[1] ? py : used[1];
            used[2] = px + 1 > used[2] ? px + 1 : used[2], used[3] = py + 1 > used[3] ? py + 1 : used[3];
        }
    }
    if (used[2] <= used[0]) return false;
    for (int32_t py = used[1]; py < used[3]; ++py)
        for (int32_t px = used[0]; px < used[2]; ++px)
            out[(py - used[1]) * CTR_PEN_RASTER + (px - used[0])] = out[(py - b[1]) * CTR_PEN_RASTER + (px - b[0])];
    for (int i = 0; i < 4; ++i) box[i] = used[i];
    return true;
}

PS_CODE bool CtrTouchOriginal_penAligned(const float* sx, const float* sy) {
    for (int k = 0; k < 4; ++k) {
        const float c[2] = {sx[k], sy[k]};
        for (int i = 0; i < 2; ++i)
            if (fabsf(c[i] - 2.0f * floorf(c[i] * 0.5f + 0.5f)) > 1.0f / 64.0f) return false;
    }
    return true;
}
