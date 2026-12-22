// The port's named probes: compose_port_probes.h. The finale's front row and speech rows began as asrFinalePlace
// (z_battlesplit.c) and keep its order of float operations; the scene's rows are its staging
// (the cast at PC's heights while it stands, centred once captured). This module is the rule's one source.

#include "compose_port_probes.h"

#include <math.h>
#include <string.h>

#include "compose.h"   // COMPOSE_SAMPLE_*, which compose_named.h names
#include "stb_ds.h"
#include "text_utils.h"   // TextUtils_lineStride: the font's line, as the renderer's text takes it

#ifdef CTRPORT_UT_WON_PROBE
#include <stdlib.h>
#include "ini.h"
#include "vm_fastpath.h"
#endif

#if defined(__FAST_MATH__)
#error "compose_port_probes.c needs -fno-fast-math: the finale's float forms are the split route's, bit for bit"
#endif

// Every function's section: nothing unless the build says. A console build names a late one (its CMake passes
// -DCOMPOSE_PORT_CODE=__attribute__((noinline,section(".text.compose_cold")))), so the module's text does not land in
// early .text and move the build's hot functions; the host and the recorder define nothing.
#ifndef COMPOSE_PORT_CODE
#define COMPOSE_PORT_CODE
#endif
// The caption's code and constants: a console build names its own
// appended sections (diag/ctr_m0b_port.c), so the module's frozen code, its constants and its string pool keep their
// bytes and places; elsewhere they are the module's own.
#ifndef COMPOSE_PORT_CAP
#define COMPOSE_PORT_CAP COMPOSE_PORT_CODE
#endif
#ifndef COMPOSE_PORT_CAP_RO
#define COMPOSE_PORT_CAP_RO
#endif

enum {
    FIN_CAST_FIRST = 1677, FIN_CAST_LAST = 1685,   // the cast's objects, in index order
    FIN_SKIP_A = 1681, FIN_SKIP_B = 1684,          // two in that range that are not cast
    FIN_FIRE_HIT = 1683,                           // the fire hit: never the front
    FIN_CROWD = 1667,                              // the crowd's arrival: the speech on the bottom, 25 rows up
    FIN_FLOWEY = 1673,                             // Flowey's scene: his speech on the bottom, 50 rows up
    FIN_BUBBLE = 189,                              // the speech bubble
    FIN_CAPTURED = 53,                             // the scene's rows once no cast actor stands (the captured friends)
};

// ===[ The friends finale ]===

// Cast and bubble lookups include descendants. Crowd and Flowey presence use exact active instances, like COUNT.
COMPOSE_PORT_CODE static Instance* finLive(Runner* runner, int32_t o, bool exact) {
    Instance*** buckets = exact ? runner->instancesByExactObject : runner->instancesByObject;
    if (buckets == nullptr || (uint32_t) o >= runner->dataWin->objt.count) return nullptr;
    Instance** list = buckets[o];
    for (ptrdiff_t j = 0; arrlen(list) > j; j++) {
        if (list[j]->active && !list[j]->destroyed) return list[j];
    }
    return nullptr;
}

COMPOSE_PORT_CODE void ComposeFinale_view(Runner* runner, ComposeFinaleView* view) {
    GMLCamera* camera = Runner_getCameraForView(runner, 0);
    float perPx = camera != nullptr && 0 < camera->viewWidth ? (float) camera->viewWidth / 320.0f : 2.0f;
    view->left = camera != nullptr ? camera->viewX : 0.0f;
    view->top = camera != nullptr ? camera->viewY : 0.0f;
    view->right = view->left + perPx * 320.0f;
    view->bottom = view->top + perPx * 240.0f;
}

// The drawn extent of object `o` (ComposePortSettings.extents, ascending by object), or NULL for none.
COMPOSE_PORT_CODE static const ComposeDrawnExtent* finExtent(const ComposePortSettings* settings, int32_t o) {
    if (settings == nullptr || settings->extents == nullptr) return nullptr;
    for (uint32_t i = 0; settings->extentCount > i; i++) {
        if (settings->extents[i].object == (uint32_t) o) return &settings->extents[i];
    }
    return nullptr;
}

COMPOSE_PORT_CODE bool ComposeFinale_rows(Runner* runner, const ComposePortSettings* settings, const ComposeFinaleView* view,
                                          ComposeFinaleRows* rows) {
    float px = (view->bottom - view->top) / 240.0f;
    if (!(px > 0.0f)) return false;
    const DataWin* data = runner->dataWin;
    bool standing = false;
    float front = view->top;
    float middle = (view->top + view->bottom) * 0.5f;
    for (int32_t o = FIN_CAST_FIRST; o <= FIN_CAST_LAST; o++) {
        if (o == FIN_SKIP_A || o == FIN_SKIP_B) continue;
        Instance* actor = finLive(runner, o, false);
        if (actor == nullptr || !actor->visible || !(actor->imageAlpha > 0.0f)) continue;
        standing = true;
        int32_t index = actor->spriteIndex;
        if (index < 0 || (uint32_t) index >= data->sprt.count) continue;
        const Sprite* sprite = &data->sprt.sprites[index];
        float x0 = actor->x - sprite->originX * actor->imageXscale;
        float x1 = x0 + sprite->width * actor->imageXscale;
        float left = fminf(x0, x1), right = fmaxf(x0, x1);
        // An actor below the row it was made on (ystart) is measured on that row: Sans leaving down through the floor
        // (controller state 77) leaves the front row where it stood and goes off the panel's bottom, as on PC.
        float y0 = fminf(actor->y, actor->ystart) - sprite->originY * actor->imageYscale;
        float y1 = y0 + sprite->height * actor->imageYscale;
        float bottom = fmaxf(y0, y1);
        // What the actor draws past its sprite's box (the declared extent): the box widened and lowered by it. The
        // extent is the actor's own object's: the runner lists an instance under its object and every ancestor
        // (Runner_addInstanceToObjectLists), so `o`, the cast object it was found under, can be its parent.
        const ComposeDrawnExtent* extent = finExtent(settings, actor->objectIndex);
        if (extent != nullptr) {
            left -= (float) extent->left;
            right += (float) extent->right;
            bottom += (float) extent->below;
        }
        if (right <= view->left || left >= view->right) continue;
        if (actor->y >= middle && o != FIN_FIRE_HIT) front = fmaxf(front, bottom);
    }
    // While any cast actor stands the cast is at PC's heights: no actor's arrival, walk or exit moves the others.
    // Once none does (Flowey's vines have taken them, controller state 88, under the white flash) it is centred.
    rows->scene = standing ? 0.0f : (float) FIN_CAPTURED;
    rows->front = (int8_t) fmaxf(-127.0f, fminf(rows->scene, floorf((view->bottom - front) / px - 2.0f)));
    Instance* bubble = finLive(runner, FIN_BUBBLE, false);
    const Sprite* bubbleSprite = nullptr;
    if (bubble != nullptr && (uint32_t) bubble->spriteIndex < data->sprt.count)
        bubbleSprite = &data->sprt.sprites[bubble->spriteIndex];
    // A bubble hanging below its speaker speaks for one of the cast above it: the captured friends defending the SOUL
    // speak on the top panel, with them, though Flowey lives.
    bool below = bubbleSprite != nullptr && bubbleSprite->name != nullptr && strcmp(bubbleSprite->name, "spr_blconbelow") == 0;
    bool crowd = finLive(runner, FIN_CROWD, true) != nullptr;
    if (crowd || (!below && finLive(runner, FIN_FLOWEY, true) != nullptr)) {
        rows->speechBottom = true;
        rows->speechRows = crowd ? -25 : -50;
        return true;
    }
    rows->speechBottom = false;
    rows->speechRows = (int8_t) rows->scene;
    if (bubble != nullptr) {
        // The bubble's box, from its sprite's origin and scale (a flipped bubble's top is its far edge): its top row
        // and its height in rows. With no sprite, its y and 45 rows.
        float top = bubble->y;
        if (bubbleSprite != nullptr) {
            float y0 = bubble->y - bubbleSprite->originY * bubble->imageYscale;
            top = fminf(y0, y0 + bubbleSprite->height * bubble->imageYscale);
        }
        float row = (top - view->top) / px;
        float height = bubbleSprite != nullptr ? bubbleSprite->height * fabsf(bubble->imageYscale) / px : 45.0f;
        // A bubble hanging below its speaker goes with the cast's plane, whatever half it is in; another in the lower
        // half goes with the front row.
        float anchor = !below && bubble->y >= middle ? rows->front : rows->scene;
        // The rows never lift the box's top above the panel's top, so no row PC shows is lifted off it (a bubble
        // whose top is above the view already is not lifted at all); -127 stays the floor.
        float lift = fmaxf(-127.0f, -fmaxf(0.0f, floorf(row)));
        rows->speechRows = (int8_t) fmaxf(lift, fminf(anchor, 238.0f - row - height));
    }
    return true;
}

// ===[ The damage number ]===

// An object's index in this data file by its name (-1 when the data has none), looked up once per data file: each
// caller keeps its own pair, both zero-initialised (.bss, not .data), so the first call sets *cached before any read.
COMPOSE_PORT_CODE static int32_t objectNamed(const DataWin* data, const char* name, const DataWin** cachedFor, int32_t* cached) {
    if (data != *cachedFor) {
        *cached = -1;
        for (uint32_t i = 0; data->objt.count > i; i++) {
            const char* own = data->objt.objects[i].name;
            if (own != nullptr && strcmp(own, name) == 0) { *cached = (int32_t) i; break; }
        }
        *cachedFor = data;
    }
    return *cached;
}

// The damage writer's object index.
COMPOSE_PORT_CODE static int32_t dmgWriter(Runner* runner) {
    static const DataWin* cachedFor;
    static int32_t cached;
    return objectNamed(runner->dataWin, "obj_dmgwriter", &cachedFor, &cached);
}

// No live (active, not destroyed) instance of exactly the damage writer `o`.
COMPOSE_PORT_CODE static bool damageNumberGone(Runner* runner, int32_t o) {
    if (runner->instancesByExactObject == nullptr) return true;
    Instance** bucket = runner->instancesByExactObject[o];
    for (ptrdiff_t i = 0; arrlen(bucket) > i; i++) {
        if (bucket[i] != nullptr && bucket[i]->active && !bucket[i]->destroyed) return false;
    }
    return true;
}

// ===[ The battle entry's travelling SOUL ]===

COMPOSE_PORT_CODE static int32_t entrySoul(Runner* runner) {
    static const DataWin* cachedFor;
    static int32_t cached;
    return objectNamed(runner->dataWin, "obj_transheart", &cachedFor, &cached);
}

// Its target (mychoicex, mychoicey): false unless both are a real or a whole number (the route's bsETarget).
COMPOSE_PORT_CODE static bool soulTarget(Runner* runner, Instance* soul, float* t) {
    static const char* const vars[2] = { "mychoicex", "mychoicey" };
    VMContext* vm = runner->vmContext;
    for (uint32_t k = 0; 2 > k; k++) {
        ptrdiff_t slot = vm != nullptr ? shgeti(vm->varNameMap, (char*) vars[k]) : -1;
        if (0 > slot) return false;
        RValue v = Instance_getSelfVar(soul, vm->varNameMap[slot].value);
        if (v.type != RVALUE_REAL && v.type != RVALUE_INT32) return false;
        t[k] = v.type == RVALUE_REAL ? (float) v.real : (float) v.int32;
    }
    return true;
}

// Its share of the way, 0 at its start and 1 once snapped (speed 0), and its target's row in *ty: the route's
// bsEShare, operation for operation.
COMPOSE_PORT_CODE static float soulShare(Runner* runner, Instance* soul, float* ty) {
    float frac = 1.0f;
    *ty = soul->y;
    if (soul->speed > 0.0f) {
        float tg[2];
        if (!soulTarget(runner, soul, tg)) tg[0] = soul->xstart + 17.0f * soul->hspeed, tg[1] = soul->ystart + 17.0f * soul->vspeed;
        float ax = tg[0] - soul->xstart, ay = tg[1] - soul->ystart, rx = tg[0] - soul->x, ry = tg[1] - soul->y;
        float all = sqrtf(ax * ax + ay * ay), left = sqrtf(rx * rx + ry * ry);
        frac = left >= all ? 0.0f : 1.0f - left / all;
        *ty = tg[1];
    }
    return frac;
}

// ===[ A free-standing caption ]===
#include "writer_kern.h"

// The base writer's kerning (writer_kern.h, the bytes the Old writer front steps by): a letter, then its step + 8.
// Papyrus's (global.typer 18) moves the letter's place before it is drawn, fnt 8's and fnt 9's after its spacing.
static const char capKernPap[] COMPOSE_PORT_CAP_RO = WRITER_KERN_PAP;
static const char capKern8[] COMPOSE_PORT_CAP_RO = WRITER_KERN_8;
static const char capKern9[] COMPOSE_PORT_CAP_RO = WRITER_KERN_9;
// The page's colour escapes, and the names the caption reads (the writer's variables, the globals): constants of the
// caption's own, not the module's string pool.
static const char capColours[] COMPOSE_PORT_CAP_RO = "RGWYXBOLPp";
static const char capLanguage[] COMPOSE_PORT_CAP_RO = "language";
static const char capEn[] COMPOSE_PORT_CAP_RO = "en";
static const char capOriginal[] COMPOSE_PORT_CAP_RO = "originalstring";
static const char capVtext[] COMPOSE_PORT_CAP_RO = "vtext";
static const char capWritingx[] COMPOSE_PORT_CAP_RO = "writingx";
static const char capWritingxend[] COMPOSE_PORT_CAP_RO = "writingxend";
static const char capWritingy[] COMPOSE_PORT_CAP_RO = "writingy";
static const char capSpacing[] COMPOSE_PORT_CAP_RO = "spacing";
static const char capVspacing[] COMPOSE_PORT_CAP_RO = "vspacing";
static const char capMyfont[] COMPOSE_PORT_CAP_RO = "myfont";
static const char capVtextscale[] COMPOSE_PORT_CAP_RO = "vtextscale";
static const char capTyper[] COMPOSE_PORT_CAP_RO = "typer";

COMPOSE_PORT_CAP static double capKern(const char* t, char c) {
    for (; *t != '\0'; t += 2) {
        if (*t == c) return (double) ((int32_t) (uint8_t) t[1] - 8);
    }
    return 0.0;
}

COMPOSE_PORT_CAP void ComposeCaption_lines(const char* s, size_t len, const ComposeCaptionPen* pen, ComposeCaptionLines* out) {
    out->known = false;
    out->first = out->last = -1;
    double myx = pen->writingx;
    int32_t line = 0;
    for (size_t i = 0; len > i; i++) {
        char ch = s[i];
        if ((uint8_t) ch >= 0x80) return;
        if (ch == '\\') {
            char c = len > i + 1 ? s[++i] : '\0';
            if (c != '\0' && strchr(capColours, c) != nullptr) continue;      // a colour
            if (c == 'E' || c == 'F' || c == 'S') {                           // a face's emotion or choice, a sound: its digit
                i++;
                continue;
            }
            if (c == 'T' || c == 'C' || c == 'M' || c == 'z' || c == '*' || c == '>') return; // half size, a choice, an icon
            continue;                                                         // any other: the one character skipped
        }
        if (ch == '&') {   // the newline script: back to the left edge, one line down
            myx = pen->writingx;
            line++;
            continue;
        }
        if (ch == '/' || ch == '%') break;   // a halt, or the page's end: nothing after it is drawn with this page
        if (ch == '^' && (len <= i + 1 || s[i + 1] != '0')) {   // a pause and its digit
            i++;
            continue;
        }
        if (ch == '^') i++;   // "^0": the caret is drawn, the 0 skipped
        // A letter: a new line first if it would start past the right edge (Cmp.v.v GT, the VM's epsilon), then its
        // place, the spacing and the kerning.
        if (myx - pen->writingxend > GML_MATH_EPSILON) {
            myx = pen->writingx;
            line++;
        }
        if (ch != ' ' && ch != '#') {   // ('#' alone is GM 1.x's newline in draw_text: no ink)
            if (out->first < 0) out->first = line;
            out->last = line;
        }
        double next = myx;
        if (pen->typer18) next += capKern(capKernPap, ch);
        next += pen->spacing;
        if (pen->font == 8) next += capKern(capKern8, ch);
        else if (pen->font == 9) next += capKern(capKern9, ch);
        myx = next;
    }
    out->known = true;
}

// A writer variable or global read as a number: false unless it is one.
COMPOSE_PORT_CAP static bool capNumber(VMContext* vm, Instance* in, const char* name, double* out) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    if (0 > slot) return false;
    RValue v = Instance_getSelfVar(in, vm->varNameMap[slot].value);
    if (v.type == RVALUE_REAL) *out = (double) v.real;
    else if (v.type == RVALUE_INT32) *out = (double) v.int32;
    else return false;
    return true;
}

COMPOSE_PORT_CAP static const char* capString(VMContext* vm, Instance* in, const char* name) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    if (0 > slot) return nullptr;
    RValue v = Instance_getSelfVar(in, vm->varNameMap[slot].value);
    return v.type == RVALUE_STRING ? v.string : nullptr;
}

// The live caption writer: the one live instance whose site object is a caption row's (the open pack's create-at rows
// with COMPOSE_CREATE_CAPTION); NULL for none, or for more than one. *rowed: the pack has a caption row at all, from the
// same walk of the rows (without one, neither caption probe is provided).
COMPOSE_PORT_CAP static Instance* captionWriter(Runner* runner, const ComposePortSettings* settings, bool* rowed) {
    *rowed = false;
#ifdef __3DS__
    (void) settings;
    const ComposeDeclaration* declaration = ComposePort_captionDeclaration();
    bool (*createAtRow)(const ComposeDeclaration*, uint32_t, ComposeCreateAt*) = Compose_createAtRow;
#else
    if (settings == nullptr) return nullptr;
    const ComposeDeclaration* declaration = settings->declaration;
    bool (*createAtRow)(const ComposeDeclaration*, uint32_t, ComposeCreateAt*) = settings->createAtRow;
#endif
    if (declaration == nullptr || createAtRow == nullptr) return nullptr;
    Instance* found = nullptr;
    ComposeCreateAt row;
    for (uint32_t r = 0; createAtRow(declaration, r, &row); r++) {
        if ((row.flags & COMPOSE_CREATE_CAPTION) == 0) continue;
        *rowed = true;
        if (runner->instancesByExactObject == nullptr || row.object >= runner->dataWin->objt.count) continue;
        Instance** bucket = runner->instancesByExactObject[row.object];
        for (ptrdiff_t i = 0; arrlen(bucket) > i; i++) {
            Instance* b = bucket[i];
            if (b == nullptr || !b->active || b->destroyed || b->siteObject != row.site) continue;
            if (found != nullptr) return nullptr;
            found = b;
        }
    }
    return found;
}

// The view a caption's block is centred in: camera 0's size, at the place of the room's own view
// 0, never camera 0's place now. A game's shake moves camera 0 around that resting place (one shaker keeps the place and
// puts it back, others shake about 0), and the game's own draw keeps that shake every frame; an
// anchor that followed the camera would take it back out. Which phase this is for is the declaration's, not this
// function's: only a caption create-at row's writer (a named call) in its scene's rows reaches here, and each such row
// must show that its phase rests at the room's view place (CAP01: its creator writes no view; CAP03: its creator
// sets a 320 x 240 view at the same place before the caption and 640 x 480 after it, so the size is the
// camera's). A full-room view at load does not prove a room never pans or zooms later (Omega's intro pans): the test
// below is a precondition, no more. It asks that the room's view 0 is on, follows no instance and covers the whole
// room; any other room has no anchor. Room.views is 8 entries whenever the payload is loaded, those past the room's
// own count zeroed (readRoomViews), so a room with no view reads view 0 as off.
COMPOSE_PORT_CAP static bool captionView(Runner* runner, ComposeFinaleView* view) {
    const Room* room = runner->currentRoom;
    GMLCamera* camera = Runner_getCameraForView(runner, 0);
    if (room == nullptr || room->views == nullptr || camera == nullptr || !(camera->viewWidth > 0)) return false;
    const RoomView* v = &room->views[0];
    if (!v->enabled || v->objectId >= 0 || v->viewX > 0 || v->viewY > 0 || (int64_t) v->viewX + v->viewWidth < (int64_t) room->width ||
        (int64_t) v->viewY + v->viewHeight < (int64_t) room->height)
        return false;
    float perPx = (float) camera->viewWidth / 320.0f;
    view->left = (float) v->viewX;
    view->top = (float) v->viewY;
    view->right = view->left + perPx * 320.0f;
    view->bottom = view->top + perPx * 240.0f;
    return true;
}

COMPOSE_PORT_CAP bool ComposeCaption_rows(Runner* runner, const ComposePortSettings* settings, int32_t* rows, bool* rowed) {
    Instance* w = captionWriter(runner, settings, rowed);
    VMContext* vm = runner->vmContext;
    if (w == nullptr || vm == nullptr || vm->globalScopeInstance == nullptr) return false;
    Instance* g = (Instance*) vm->globalScopeInstance;
    const char* language = capString(vm, g, capLanguage);
    const char* page = capString(vm, w, capOriginal);
    double vtext, wy, vspacing, font, vscale, typer;
    ComposeCaptionPen pen;
    if (language == nullptr || strcmp(language, capEn) != 0 || page == nullptr || !capNumber(vm, w, capVtext, &vtext) || vtext != 0.0 ||
        !capNumber(vm, w, capWritingx, &pen.writingx) || !capNumber(vm, w, capWritingxend, &pen.writingxend) ||
        !capNumber(vm, w, capWritingy, &wy) || !capNumber(vm, w, capSpacing, &pen.spacing) ||
        !capNumber(vm, w, capVspacing, &vspacing) || !capNumber(vm, w, capMyfont, &font) ||
        !capNumber(vm, w, capVtextscale, &vscale) || !capNumber(vm, g, capTyper, &typer))
        return false;
    if (!(font >= 0.0) || font >= (double) runner->dataWin->font.count || font != floor(font)) return false;
    pen.font = (int32_t) font;
    pen.typer18 = typer == 18.0;
    ComposeCaptionLines lines;
    ComposeCaption_lines(page, strlen(page), &pen, &lines);
    if (!lines.known || 0 > lines.first) return false;
    ComposeFinaleView view;
    if (!captionView(runner, &view)) return false;
    float px = (view.bottom - view.top) / 240.0f;
    if (!(px > 0.0f)) return false;
    // The block: the first inked line's cell top to the last one's cell bottom, a cell the font's line (its tallest
    // glyph, TextUtils_lineStride) at the writer's vertical scale, lines vspacing apart; centred on the panel's row 120.
    float cell = TextUtils_lineStride(&runner->dataWin->font.fonts[pen.font]) * (float) fabs(vscale);
    float top = ((float) (wy + lines.first * vspacing) - view.top) / px;
    float bottom = ((float) (wy + lines.last * vspacing) + cell - view.top) / px;
    float want = 120.0f - (top + bottom) * 0.5f;
    // Round half up, exactly (soulRows' form), into whole rows a plane can take.
    float whole = floorf(want);
    whole = want - whole >= 0.5f ? whole + 1.0f : whole;
    if (!(whole >= -240.0f && whole <= 240.0f)) return false;
    *rows = (int32_t) whole;
    return true;
}


// ===[ By name: compose_named.h's list, one provider each ]===

typedef bool (*Provider)(Runner* runner, const ComposePortSettings* settings, float* value);

// lift is the port's box follow (its rate and the attack's cap): the adapter's, not the runner's.
COMPOSE_PORT_CODE static bool provide_lift(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) runner; (void) settings; (void) value;
    return false;
}

COMPOSE_PORT_CODE static bool provide_damage_number_gone(Runner* runner, const ComposePortSettings* settings,
                                                         float* value) {
    (void) settings;
    int32_t o = dmgWriter(runner);
    if (o < 0) return false;   // the data names no damage writer: no value, as the console's adapter has none
    *value = damageNumberGone(runner, o) ? 1.0f : 0.0f;
    return true;
}

// Older Bottom-steered declarations use this probe for their placement resolver.
const char ComposePort_touchProbe[] = "hg_on_bottom";

COMPOSE_PORT_CODE static bool provide_hg_on_bottom(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) runner;
    if (settings == nullptr) return false;
    *value = settings->touchOn || settings->movedUp ? 1.0f : 0.0f;
    return true;
}

// obj_battler's first frames come before it makes the SOUL (Azahar, Napstablook's entry: 9 frames). The flight has
// not started then: share 0, rows 0, and no SOUL draw for it to move. A NAMED probe is always there (compose.h, "Not
// there, and a fault"), so it answers that 0 rather than no value. A data with no obj_transheart is not the game's: none.
// soul_drop's rows are its share of 240 - L (the game on top: down across the hinge), soul_rise's its share of L, up
// (the game below: the route's part C), as minus the rows.
COMPOSE_PORT_CODE static bool soulRows(Runner* runner, const ComposePortSettings* settings, bool rise, float* value) {
    if (settings == nullptr || !settings->routeLift) return false;   // the lift is the route's: none without one
    int32_t o = entrySoul(runner);
    if (o < 0) return false;
    Instance* soul = nullptr;
    if (ComposePort_pick(runner, o, false, &soul) != COMPOSE_PORT_ONE) {
        *value = 0.0f;
        return true;
    }
    // The lift is the rule's (bsEAt, and bsDrawViewsC): none for a target row at or under the
    // seam, else the route's. Not the place's alone: soulfly zeroes it at the frame's begin, before the Step that
    // makes the SOUL, so on the SOUL's first frame the place still holds the entry's band lift.
    float ty, share = soulShare(runner, soul, &ty);
    bool under = settings->seam != 0 && 0.0f < settings->perPx && (ty - settings->viewTop) / settings->perPx >= (float) settings->seam;
    int32_t lift = under ? 0 : settings->lift;
    // Round half up, exactly: floorf(drop + 0.5f) would round 0.49999997 up. (0.0f - 0 is +0: no -0 for a rise of 0.)
    float drop = share * (float) (rise ? lift : 240 - lift);
    float rows = floorf(drop);
    rows = drop - rows >= 0.5f ? rows + 1.0f : rows;
    *value = rise ? 0.0f - rows : rows;
    return true;
}

COMPOSE_PORT_CODE static bool provide_soul_drop(Runner* runner, const ComposePortSettings* settings, float* value) {
    return soulRows(runner, settings, false, value);
}

COMPOSE_PORT_CODE static bool provide_soul_rise(Runner* runner, const ComposePortSettings* settings, float* value) {
    return soulRows(runner, settings, true, value);
}

COMPOSE_PORT_CODE static bool finale(Runner* runner, const ComposePortSettings* settings, ComposeFinaleRows* rows) {
    ComposeFinaleView view;
    ComposeFinale_view(runner, &view);
    return ComposeFinale_rows(runner, settings, &view, rows);
}

// The probe is whole rows (the composer places in whole rows and refuses any other value): the scene's rows, 0 or
// FIN_CAPTURED, as the (int8_t) cast the speech rows take.
COMPOSE_PORT_CODE static bool provide_fin_scene(Runner* runner, const ComposePortSettings* settings, float* value) {
    ComposeFinaleRows rows;
    if (!finale(runner, settings, &rows)) return false;
    *value = (float) (int8_t) rows.scene;
    return true;
}

COMPOSE_PORT_CODE static bool provide_fin_front(Runner* runner, const ComposePortSettings* settings, float* value) {
    ComposeFinaleRows rows;
    if (!finale(runner, settings, &rows)) return false;
    *value = (float) rows.front;
    return true;
}

COMPOSE_PORT_CODE static bool provide_fin_speech_rows(Runner* runner, const ComposePortSettings* settings,
                                                      float* value) {
    ComposeFinaleRows rows;
    if (!finale(runner, settings, &rows)) return false;
    *value = (float) rows.speechRows;
    return true;
}

// Only a pack with a caption's create-at row provides these: with no declaration, no row reader or no
// caption row, there is nothing they could be of, and a 0 would read as "no caption": not provided (the port's
// NO_PROVIDER). A recorder refuses a plan that names them without such a pack before it records (m0rec.c
// loadPackExtents). With such a row they are always there: no caption to anchor is caption_on 0 and caption_rows 0,
// and the row that waits for caption_on lets the writer's other rows place it.
COMPOSE_PORT_CAP static bool provide_caption_on(Runner* runner, const ComposePortSettings* settings, float* value) {
    int32_t rows;
    bool rowed, on = ComposeCaption_rows(runner, settings, &rows, &rowed);
    if (!rowed) return false;
    *value = on ? 1.0f : 0.0f;
    return true;
}

COMPOSE_PORT_CAP static bool provide_caption_rows(Runner* runner, const ComposePortSettings* settings, float* value) {
    int32_t rows = 0;
    bool rowed, on = ComposeCaption_rows(runner, settings, &rows, &rowed);
    if (!rowed) return false;
    *value = on ? (float) rows : 0.0f;
    return true;
}

// The player's Game screen as the scene sees it: 1 when the game was moved up from the bottom screen
// for this scene, as hg_on_bottom's second half reads it, else 0.
COMPOSE_PORT_CAP static bool provide_game_below(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) runner;
    if (settings == nullptr) return false;
    *value = settings->movedUp ? 1.0f : 0.0f;
    return true;
}

// The finale's speech panel: 1 while the speech is on the bottom panel (the crowd's
// arrival, or Flowey's own lines), else 0. The captured friends' lines while Flowey lives are on the top panel.
COMPOSE_PORT_CAP static bool provide_fin_speech_bottom(Runner* runner, const ComposePortSettings* settings, float* value) {
    ComposeFinaleRows rows;
    if (!finale(runner, settings, &rows)) return false;
    *value = rows.speechBottom ? 1.0f : 0.0f;
    return true;
}

#ifdef CTRPORT_UT_WON_PROBE
static const char wonFile[] COMPOSE_PORT_CAP_RO = "undertale.ini";
static const char wonSection[] COMPOSE_PORT_CAP_RO = "General";
static const char wonName[] COMPOSE_PORT_CAP_RO = "Won";

// The con-38 Draw decides and renders the first sprout in one event. Predict its ini_open using only the file
// it would find open or the closed cache (vm_builtins.c; z_inisafe.c invalidates the cache on file changes).
// Unknown means no permission to move the sprout: never open the file here or populate the game's cache.
COMPOSE_PORT_CAP static bool provide_won_clear(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) settings;
    const IniFile* ini = nullptr;
    if (runner->currentIni != nullptr && runner->currentIniPath != nullptr && strcmp(runner->currentIniPath, wonFile) == 0)
        ini = runner->currentIni;
    else if (runner->cachedIni != nullptr && runner->cachedIniPath != nullptr &&
             strcmp(runner->cachedIniPath, wonFile) == 0)
        ini = runner->cachedIni;
    if (ini == nullptr) {
        *value = 0.0f;
    } else {
        const char* text = Ini_getString(ini, wonSection, wonName);
        GMLReal won = text != nullptr ? (GMLReal) atof(text) : (GMLReal) 0;
        *value = vmCmpOrder(won) > 0 ? 0.0f : 1.0f;
    }
    return true;
}

// Knight Knight's orb this turn (kk_orb.c): this answer is the build's without the early choice, a
// no-play recipe's, where the game draws sun or moon at the orb's own setup. 0 (no sun known at the pick): the box
// drops on every orb turn as before. The play recipe's kkorb answers first, with the choice made at the pick.
COMPOSE_PORT_CAP static bool provide_kk_orb_sun(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) runner, (void) settings;
    *value = 0.0f;
    return true;
}
#endif

#if !defined(__3DS__) || defined(ENABLE_WAD16)
COMPOSE_PORT_CAP static bool provide_fin_toriel_rows(Runner* runner, const ComposePortSettings* settings, float* value) {
    enum { PAPYRUS = FIN_CAST_FIRST, TORIEL = FIN_CAST_LAST };
    Instance* toriel;
    Instance* papyrus;
    if (ComposePort_pick(runner, TORIEL, false, &toriel) != COMPOSE_PORT_ONE ||
        ComposePort_pick(runner, PAPYRUS, false, &papyrus) != COMPOSE_PORT_ONE || papyrus->y <= toriel->ystart) {
        // Outside the finale fit's [-127, 53] rows. The walk resolver leaves these frames on the ordinary cast planes.
        *value = -128.0f;
        return true;
    }
    ComposeFinaleRows rows;
    if (!finale(runner, settings, &rows)) return false;
    float start = (float) (int8_t) rows.scene;
    float end = (float) rows.front;
    float share = (float) (toriel->y - toriel->ystart) / (float) (papyrus->y - toriel->ystart);
    float dy = start + (end - start) * fminf(1.0f, fmaxf(0.0f, share));
    float whole = floorf(dy);
    *value = dy - whole >= 0.5f ? whole + 1.0f : whole;
    return true;
}
#endif

// The G95 body Draw takes this target before changing the box. Its own y still holds the preceding Draw's home
// when the frame is sampled. Use the target, not the actor's y, the interpolating real box, the arena lift or the
// shaken view. The 480-unit room view projects two units per native row. Leave the per-pose coordinates untouched.
COMPOSE_PORT_CAP static bool provide_sans_home_rows(Runner* runner, const ComposePortSettings* settings, float* value) {
    (void) settings;
    VMContext* vm = runner->vmContext;
    Instance* globals = vm->globalScopeInstance;
    ptrdiff_t at = shgeti(vm->varNameMap, "idealborder");
    if (at < 0 || globals == nullptr) return false;
    RValue* box = IntRValueHashMap_findSlot(&globals->selfVars, vm->varNameMap[at].value);
    if (box == nullptr || box->type != RVALUE_ARRAY) return false;
    RValue top = GMLArray_getOnArrayRef(box, 2);
    double y;
    if (top.type == RVALUE_REAL) y = (double) top.real;
    else if (top.type == RVALUE_INT32) y = (double) top.int32;
    else return false;
    if (!isfinite(y)) return false;
    *value = (float) -floor((y - 130.0) * 0.5 + 0.5);
    return true;
}

typedef struct {
    const char* name;
    uint8_t sample;
    Provider provide;
} NamedProvider;

// The stock table (on 3DS, the frozen release's eight; compose_named.h leaves out the appended names).
#define COMPOSE_NAMED(name, sample) {#name, sample, provide_##name},
static const NamedProvider providers[] __attribute__((used)) = {
#define COMPOSE_NAMED_STOCK_ONLY
#include "compose_named.h"
#undef COMPOSE_NAMED_STOCK_ONLY
};
#undef COMPOSE_NAMED

#ifdef __3DS__
// The appended probes (COMPOSE_NAMED_CAPTION_ONLY), in their own sections: asked only for a name the stock table
// does not have, never after a stock provider answers false.
#define COMPOSE_NAMED_CAPTION_ONLY
#define COMPOSE_NAMED(name, sample) static const char captionKey_##name[] COMPOSE_PORT_CAP_RO = #name;
#include "compose_named.h"
#undef COMPOSE_NAMED
#define COMPOSE_NAMED(name, sample) {captionKey_##name, sample, provide_##name},
static const NamedProvider captionProviders[] COMPOSE_PORT_CAP_RO = {
#include "compose_named.h"
};
#undef COMPOSE_NAMED
#undef COMPOSE_NAMED_CAPTION_ONLY

COMPOSE_PORT_CAP __attribute__((used, noipa)) static bool ComposePort_namedExtra(Runner* runner, const ComposePortSettings* settings,
                                                                               const char* name, float* value) {
    for (size_t i = 0; sizeof(captionProviders) / sizeof(captionProviders[0]) > i; i++) {
        if (strcmp(captionProviders[i].name, name) == 0) return captionProviders[i].provide(runner, settings, value);
    }
    return false;   // a name compose_named.h does not list
}
#endif

#if defined(__3DS__) && defined(__arm__) && defined(NDEBUG)
// The release's ComposePort_named in its frozen place and size (128 B): the stock table's walk, as the C below, then
// the caption's for a name the table does not have. No stack arguments; each provider is entered as the C entered it
// (bx to the table's pointer, the four arguments as they came but the name).
_Static_assert(sizeof(providers) == 96 && sizeof(NamedProvider) == 12 && offsetof(NamedProvider, provide) == 8,
               "ComposePort_named's slot walks eight 12-byte rows, the provider at +8");
#define CAP_UNUSED __attribute__((unused))
COMPOSE_PORT_CODE __attribute__((naked)) bool ComposePort_named(CAP_UNUSED Runner* runner, CAP_UNUSED const ComposePortSettings* settings,
                                                               CAP_UNUSED const char* name, CAP_UNUSED float* value) {
    __asm__("push {r4, r5, r6, r7, r8, r9, r10, lr}\n\t"
            "mov r4, r0\n\t"
            "mov r5, r1\n\t"
            "mov r6, r2\n\t"
            "mov r7, r3\n\t"
            "ldr r8, 4f\n\t"
            "add r9, r8, #96\n"
            "1:\tldr r0, [r8]\n\t"
            "mov r1, r6\n\t"
            "bl strcmp\n\t"
            "cmp r0, #0\n\t"
            "beq 2f\n\t"
            "add r8, r8, #12\n\t"
            "cmp r8, r9\n\t"
            "bne 1b\n\t"
            "mov r0, r4\n\t"
            "mov r1, r5\n\t"
            "mov r2, r6\n\t"
            "mov r3, r7\n\t"
            "pop {r4, r5, r6, r7, r8, r9, r10, lr}\n\t"
            "b ComposePort_namedExtra\n"
            "2:\tldr ip, [r8, #8]\n\t"
            "mov r0, r4\n\t"
            "mov r1, r5\n\t"
            "mov r2, r7\n\t"
            "pop {r4, r5, r6, r7, r8, r9, r10, lr}\n\t"
            "bx ip\n"
            "4:\t.word providers");
}
#else
COMPOSE_PORT_CODE bool ComposePort_named(Runner* runner, const ComposePortSettings* settings, const char* name,
                                         float* value) {
    for (size_t i = 0; sizeof(providers) / sizeof(providers[0]) > i; i++) {
        if (strcmp(providers[i].name, name) == 0) return providers[i].provide(runner, settings, value);
    }
#ifdef __3DS__
    return ComposePort_namedExtra(runner, settings, name, value);
#else
    return false;   // a name compose_named.h does not list
#endif
}
#endif

// ===[ The instance a probe reads ]===

COMPOSE_PORT_CODE ComposePortPick ComposePort_pick(Runner* runner, int32_t object, bool oneLive, Instance** in) {
    *in = nullptr;
    if (0 > object || (uint32_t) object >= runner->dataWin->objt.count || runner->instancesByExactObject == nullptr)
        return COMPOSE_PORT_NO_INSTANCE;
    Instance** bucket = runner->instancesByExactObject[object];
    Instance* lowest = nullptr;
    uint32_t live = 0;
    for (ptrdiff_t i = 0; arrlen(bucket) > i; i++) {
        Instance* b = bucket[i];
        if (b == nullptr || !b->active || b->destroyed) continue;
        live++;
        if (lowest == nullptr || lowest->instanceId > b->instanceId) lowest = b;
    }
    if (live == 0) return COMPOSE_PORT_NO_INSTANCE;
    if (oneLive && live > 1) return COMPOSE_PORT_MANY_LIVE;
    *in = lowest;
    return COMPOSE_PORT_ONE;
}
