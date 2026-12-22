// G255 Hyper Goner's two draw hooks in Split (the rule and its reasons: ctr_m0b_hgargs.h).
// Included by ctr_m0b.inc; m0bViews calls m0bHgFrame at the end of a composed frame's set-up, the runner calls
// CtrM0b_hgCreated after every Create event (COMPOSE_INSTANCE_MADE, engine/src/z_composestep.h), and both lab parsers
// call m0bHgIni for the key compose_m0b_hgk. The same Create hook gives R331's white rings their frames (this file's end).
//
// One small hook keyed by object and call: on a composed frame in which obj_hg_wholescreen has a live instance, the
// frame's drawRectangle entry is m0bHgRect in front of the adapter's own; with obj_hg_body live, drawLineColor is
// m0bHgLine. Each changes its object's calls only (ctr_m0b_hgargs.h) and hands every call on to the entry it stands
// in front of, which places it as before. Any other frame (Original, an unsplit room, a frame left to the existing
// route, any other fight: the two objects live only in Hyper Goner) has neither entry, so there is nothing to switch
// off. The objects and the variables yy and yy2 are found by name in the data the game runs on, once per data.win; a
// data without them binds nothing and the hook stays out. (A held pass replays the kept calls through the entries
// under it, this hook's too; G255 has no hold.)
//
// The box's Create values: read in CtrM0b_hgCreated, right after the instance's Create
// event, from the runner's create (dispatchInstanceCreationEvents), which runs whether or not any frame is composed or
// the draw path takes it: a frame the draw path declines still runs the game's Draw, which grows yy and yy2, so a value
// read at the first intercepted rectangle can already be grown. They are kept for that instance alone (its address and
// its id: a lab Runner_reset starts the ids again) and dropped at a new data.win's bind. A box call of an instance with
// no Create values (made before the data was bound) is drawn as the game made it, said once.
#include "ctr_m0b_hgargs.h"

typedef void (*M0bHgRectFn)(Renderer*, float, float, float, float, uint32_t, float, bool);
typedef void (*M0bHgLineFn)(Renderer*, float, float, float, float, float, uint32_t, uint32_t, float);
static struct {
    const DataWin* dw;     // the data the indices below are of
    int32_t box, body;     // obj_hg_wholescreen's and obj_hg_body's object indices (-1: not in the data)
    int32_t vyy, vyy2;     // the self variables yy and yy2 (-1: not in the data; the box is not bound)
    uint16_t k100;         // compose_m0b_hgk: 100 k for a run (0: M0B_HG_BOX_K)
    bool armed;            // a frame has had an entry since the last report line
    bool unlatchedSaid;    // the line for a box call with no Create values has been said
    M0bHgBox latch;        // the live box's Create values
    M0bHgRectFn rect;      // the entries this frame's stand in front of
    M0bHgLineFn line;
    float viewBottom, far; // the ray's: the view's bottom edge and the bottom panel's last row, room units
    uint32_t moved, rays;  // box calls moved and ray segments added since the last report line
    uint32_t unlatched;    // box calls drawn unmoved for want of Create values, since the last report line
} m0bHg = { .box = -1, .body = -1, .vyy = -1, .vyy2 = -1 };

static inline float m0bHgK(void) {
    return m0bHg.k100 != 0 ? (float) m0bHg.k100 / 100.0f : M0B_HG_BOX_K;
}

// The barrier-break white rings (the rule and its reasons at this file's end): the objects, the
// room and the heart's reach, by name in the data the game runs on.
static struct {
    const DataWin* dw;
    int32_t ring, maker, room; // the ring object, Asriel's object that makes it, the room (-1: not in the data)
    float reach;               // the heart sprite's farthest point from its origin, room units (0: not in the data)
    bool said;                 // the first ring given more frames is said
    bool refused;              // a ring left at PC's lifetime for a value the rule does not expect is said
} m0bR331 = { .ring = -1, .maker = -1, .room = -1 };
static void m0bR331Born(Runner* runner, Instance* inst);

#ifndef CTRPORT_M0B_T1 // a lab reader: the release form reads no lab key (ctr_m0b.inc, "Lab keys in a release")
// A settings line of either lab parser: false when it is not compose_m0b_hgk; else true, with *taken false for a
// value m0bHgParseK100 refuses (the setting keeps what it had, and a named warning says so).
static M0B_CODE bool m0bHgIni(const char* line, bool* taken) {
    const char* value = m0bHgKeyValue(line);
    if (value == nullptr) return false;
    *taken = m0bHgParseK100(value, &m0bHg.k100);
    if (!*taken) {
        char shown[24];
        size_t n = strcspn(value, "\r\n");
        snprintf(shown, sizeof shown, "%.*s", (int) (n < sizeof shown - 1 ? n : sizeof shown - 1), value);
        logWarn("compose_m0b_hgk=%s is not a setting this build knows (or the value is out of range: a whole number %d..%d); "
                "the box's growth stays %.2f times\n", shown, M0B_HG_K100_MIN, M0B_HG_K100_MAX, (double) m0bHgK());
    }
    return true;
}
#endif

static M0B_CODE __attribute__((noinline, cold)) void m0bHgBind(const DataWin* dw) {
    m0bHg.dw = dw;
    m0bHg.box = m0bHg.body = m0bHg.vyy = m0bHg.vyy2 = -1;
    m0bHg.latch = (M0bHgBox) { nullptr, -1, 0.0f, 0.0f };
    if (dw == nullptr) return;
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* n = dw->objt.objects[i].name;
        if (n == nullptr) continue;
        if (strcmp(n, "obj_hg_wholescreen") == 0) m0bHg.box = (int32_t) i;
        else if (strcmp(n, "obj_hg_body") == 0) m0bHg.body = (int32_t) i;
    }
    for (uint32_t i = 0; dw->vari.variableCount > i; i++) {
        const Variable* v = &dw->vari.variables[i];
        if (v->name == nullptr || v->instanceType != INSTANCE_SELF || 0 > v->varID) continue;
        if (m0bHg.vyy < 0 && strcmp(v->name, "yy") == 0) m0bHg.vyy = v->varID;
        else if (m0bHg.vyy2 < 0 && strcmp(v->name, "yy2") == 0) m0bHg.vyy2 = v->varID;
    }
    if (m0bHg.vyy < 0 || m0bHg.vyy2 < 0) m0bHg.box = -1;
    if (0 <= m0bHg.box || 0 <= m0bHg.body)
        logInfo("m0bk: Hyper Goner hook bound: box object %d (k %.2f), rays object %d\n", (int) m0bHg.box, (double) m0bHgK(),
                (int) m0bHg.body);
}

// An instance variable as a number (a real or an int32, as the game's stores leave it); false: missing or other.
static inline bool m0bHgNum(const Instance* inst, int32_t vid, float* out) {
    const RValue* p = IntRValueHashMap_findSlot((IntRValueHashMap*) &inst->selfVars, vid);
    if (p == nullptr) return false;
    if (p->type == RVALUE_REAL) *out = (float) p->real;
    else if (p->type == RVALUE_INT32) *out = (float) p->int32;
    else return false;
    return true;
}

// After every Create event (COMPOSE_INSTANCE_MADE): a box instance's yy and yy2 are its Create values.
M0B_CODE void CtrM0b_hgCreated(Runner* runner, Instance* inst) {
    if (__builtin_expect(runner->dataWin != m0bHg.dw, 0)) m0bHgBind(runner->dataWin);
    if (__builtin_expect(runner->dataWin != m0bR331.dw, 0) || inst->objectIndex == m0bR331.ring) m0bR331Born(runner, inst);
    M0B_WORDS_BORN(runner, inst); // the Omega Book master's birth (ctr_m0b_words.inc), before G255's box return
    if (inst->objectIndex != m0bHg.box || 0 > m0bHg.box || inst->destroyed) return;
    float yy, yy2;
    if (!m0bHgNum(inst, m0bHg.vyy, &yy) || !m0bHgNum(inst, m0bHg.vyy2, &yy2)) return;
    m0bHg.latch = (M0bHgBox) { inst, (int32_t) inst->instanceId, yy, yy2 };
    logInfo("m0bk: box instance %d: Create's yy %.1f and yy2 %.1f, its growth drawn %.2f times as fast; made at game frame %d\n",
            (int) inst->instanceId, (double) yy, (double) yy2, (double) m0bHgK(), (int) runner->frameCount);
}

static M0B_CODE void m0bHgRect(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    const VMContext* vm = renderer->runner->vmContext;
    const Instance* inst = vm->currentInstance;
    float yy, yy2;
    if (inst != nullptr && inst->objectIndex == m0bHg.box && m0bHgNum(inst, m0bHg.vyy, &yy) && m0bHgNum(inst, m0bHg.vyy2, &yy2)) {
        if (m0bHg.latch.inst == inst && m0bHg.latch.id == (int32_t) inst->instanceId) {
            if (!outline && color == 0 && vm->currentEventType == EVENT_DRAW && vm->currentEventSubtype == DRAW_NORMAL) {
                // The only black rectangle in this Draw is the pre-growth fill. The four outline calls below it
                // see the moved corners; preview the same stores without advancing the game or delaying this draw.
                if (x1 > -100.0f) x1 -= 10.0f;
                if (yy > -100.0f) { yy -= 10.0f; y1 = yy; }
                if (x2 < 800.0f) x2 += 10.0f;
                if (yy2 < 800.0f) { yy2 += 10.0f; y2 = yy2; }
            }
            m0bHgBoxArgs(&m0bHg.latch, yy, yy2, m0bHgK(), &y1, &y2);
            m0bHg.moved++;
        } else {
            m0bHg.unlatched++;
            if (!m0bHg.unlatchedSaid) {
                m0bHg.unlatchedSaid = true;
                logInfo("m0bk: box instance %d has no Create values (made before the hook was bound): drawn at the game's growth\n",
                        (int) inst->instanceId);
            }
        }
    }
    m0bHg.rect(renderer, x1, y1, x2, y2, color, alpha, outline);
}

static M0B_CODE void m0bHgLine(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1,
                               uint32_t color2, float alpha) {
    m0bHg.line(renderer, x1, y1, x2, y2, width, color1, color2, alpha);
    const Instance* inst = renderer->runner->vmContext->currentInstance;
    float t[4];
    if (inst != nullptr && inst->objectIndex == m0bHg.body && m0bHgRayTail(x1, y1, x2, y2, width, m0bHg.viewBottom, m0bHg.far, t)) {
        m0bHg.rays++;
        m0bHg.line(renderer, t[0], t[1], t[2], t[3], width, color2, color2, alpha);
    }
}

// The end of a composed frame's set-up (m0bViews): this frame's entries, after the adapter's own are in.
static M0B_CODE void m0bHgFrame(M0b* m, RendererVtable* o, const Runner* runner) {
    if (runner->dataWin != m0bHg.dw) m0bHgBind(runner->dataWin);
    bool box = 0 <= m0bHg.box && m0bHg.k100 != 100 && m0bAnyLive(runner, (uint32_t) m0bHg.box) != 0;
    bool body = 0 <= m0bHg.body && m0bAnyLive(runner, (uint32_t) m0bHg.body) != 0;
    if (box) {
        m0bHg.rect = o->drawRectangle;
        o->drawRectangle = m0bHgRect;
    }
    if (body) {
        const ComposeFrame* fr = &m->frame;
        m0bHg.viewBottom = fr->viewY + 240.0f * fr->cy;
        m0bHg.far = fr->viewY + (480.0f + (float) fr->hingeRows) * fr->cy;
        m0bHg.line = o->drawLineColor;
        o->drawLineColor = m0bHgLine;
    }
    if (box || body) {
        m0bHg.armed = true;
    } else if (m0bHg.armed) { // Hyper Goner is over: what the hook did, once
        logInfo("m0bk: Hyper Goner hook: %u box calls moved (Create's yy %.1f, yy2 %.1f, k %.2f), %u drawn unmoved, %u ray segments "
                "added to room y %.1f; game frame %d\n", (unsigned) m0bHg.moved, (double) m0bHg.latch.yy0, (double) m0bHg.latch.yy20,
                (double) m0bHgK(), (unsigned) m0bHg.unlatched, (unsigned) m0bHg.rays, (double) m0bHg.far, (int) runner->frameCount);
        m0bHg.armed = false;
        m0bHg.moved = m0bHg.rays = m0bHg.unlatched = 0;
    }
}

// ---[ The appended handler (late_reserve.ld's .late.text.hgcam) ]---
// Entered from the camera adapter only (ctr_m0b_twocam.inc), so the composer's code above, its call graph and its
// order stay as they were (m0bHeatFrame still calls m0bHgFrame, and nothing here calls or names a composer function):
// - a camera frame: m0bTcHgArm runs m0bHgFrame on the camera table, then m0bHgOver: the box's rectangle entry stays
//   m0bHgRect (the 2.5x growth) with the cover's m0bHgCoverRect under it (m0bHg.rect), the sprite entry is
//   m0bHgSprite (the cover), and the line entry m0bHgFloorLine (the rays gated on the room's floor) in place of the
//   ray hook m0bHgFrame put, which it reads the same way (m0bHg.line, viewBottom, far, rays);
// - a frame the cameras refuse at its start (m0bTcFrame false, the cameras' state missing included): still a composed
//   Split frame, drawn by m0bViews' fast entries. m0bHgPreseat puts m0bHgFloorOnly as the line entry and m0bHgClear as
//   the clear entry before the fast entries and m0bHeatFrame; the fast entries set neither (ctr_m0b_fast.inc,
//   m0bFastFrame). So m0bHgFrame's ray hook stands in front of the floor's entry, which adds the tail the view's gate
//   declined; and the room draw's first call, its clear (runner.c's Runner_drawViews), comes after every entry of the
//   frame is in: m0bHgClear then puts the cover under the box's hook and in front of the fast sprite entry, as
//   m0bHgOver does on the cameras, once.
// Each hands every other call on to the entry it stands in front of. A frame with neither object live is as before.
#include "ctr_m0b_box.h" // m0bBoxCorners: the cover's sprite quad, as the renderer makes it
#if defined(__3DS__) && !defined(M0B_HG_FULL_CODE)
#define M0B_HG_FULL_CODE __attribute__((noinline, noipa, used, section(".text_hgcam")))
#define M0B_HG_FULL_BSS __attribute__((section(".bss_hgcam,\"aw\",%nobits @")))
#endif
#ifndef M0B_HG_FULL_CODE
#define M0B_HG_FULL_CODE
#define M0B_HG_FULL_BSS
#endif
typedef void (*M0bHgSpriteFn)(Renderer*, int32_t, float, float, float, float, float, float, float, uint32_t, float);
typedef void (*M0bHgClearFn)(Renderer*, uint32_t, float);
static struct {
    M0bHgRectFn rect;      // the entry m0bHgCoverRect hands the box's calls to (the one m0bHgRect stood in front of)
    M0bHgSpriteFn sprite;  // the entry m0bHgSprite stands in front of
    M0bHgLineFn next;      // the entry m0bHgFloorOnly stands in front of (a refused frame's)
    float roomFloor;       // the room's floor as a line call hands it to the renderer (m0bHgFloor)
    bool coverOn;          // this frame's box drew an opaque fill on the application surface in the pass (the cover)
    int32_t coverSlot;     // its pass slot and its rectangle as drawn
    float coverRect[4];
#ifdef CTRPORT_TWOCAM
    M0bHgClearFn clear;    // the entry m0bHgClear stands in front of (a refused frame's)
    RendererVtable* table; // that frame's table, until its first clear (m0bHgClear) puts the cover in it
#endif
} m0bHgc M0B_HG_FULL_BSS;

// The room's bottom edge as a draw call hands it to the renderer: the room's height, plus the one unit the runner
// adds to a primitive's coordinates when the data asks for it (applyOffsetForPrimitives, vm_builtins.c). The rays'
// floor.
static inline float m0bHgFloor(const Runner* runner) {
    return (float) runner->currentRoom->height + (runner->applyOffsetForPrimitives ? 1.0f : 0.0f);
}

// Under m0bHgRect: the call as m0bHgRect moved it, handed on; then an opaque fill of the box's own, in the room's Draw
// pass, on the application surface, is the cover's (ctr_m0b_hgargs.h).
static M0B_HG_FULL_CODE void m0bHgCoverRect(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha,
                                            bool outline) {
    m0bHgc.rect(renderer, x1, y1, x2, y2, color, alpha, outline);
    const Runner* runner = renderer->runner;
    const VMContext* vm = runner->vmContext;
    const Instance* inst = vm->currentInstance;
    const bool box = inst != nullptr && inst->objectIndex == m0bHg.box;
    if (box && !outline && alpha >= 1.0f && runner->drawDepth != DRAW_DEPTH_NONE && vm->currentEventType == EVENT_DRAW &&
        vm->currentEventSubtype == DRAW_NORMAL && renderer->blendFactors.src == bm_src_alpha &&
        renderer->blendFactors.dst == bm_inv_src_alpha && renderer->blendFactors.srcAlpha == bm_src_alpha &&
        renderer->blendFactors.dstAlpha == bm_inv_src_alpha && CtrRenderer_bsAppBound(renderer)) {
        m0bHgc.coverOn = true, m0bHgc.coverSlot = runner->drawDepth;
        m0bHgc.coverRect[0] = x1, m0bHgc.coverRect[1] = y1, m0bHgc.coverRect[2] = x2, m0bHgc.coverRect[3] = y2;
    }
}

// The cover's draw (ctr_m0b_hgargs.h): an instance's own sprite from a pass slot at or in front of the fill's, the
// instance now behind it, on the application surface, inside the fill.
static M0B_HG_FULL_CODE bool m0bHgCovered(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                          float angle) {
    const Runner* runner = renderer->runner;
    const VMContext* vm = runner->vmContext;
    const Instance* inst = vm->currentInstance;
    const DataWin* dw = renderer->dataWin;
    if (inst == nullptr || vm->envStack != nullptr || !m0bHgStale(runner->drawDepth, inst->depth, m0bHgc.coverSlot) ||
        !CtrRenderer_bsAppBound(renderer) || dw == nullptr || 0 > tpag || dw->tpag.count <= (uint32_t) tpag)
        return false;
    const TexturePageItem* t = &dw->tpag.items[tpag];
    float px[4], py[4];
    m0bBoxCorners(t->targetX, t->targetY, t->targetWidth, t->targetHeight, x, y, ox, oy, xs, ys, angle, px, py);
    return m0bHgHidden(m0bHgc.coverRect, px, py);
}

// A sprite drawn after the box's opaque fill in this frame's pass: left out when the fill would have covered it with
// the instance in its new slot (ctr_m0b_hgargs.h); else handed on as it is.
static M0B_HG_FULL_CODE void m0bHgSprite(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy, float xs, float ys,
                                         float angle, uint32_t color, float alpha) {
    if (__builtin_expect(m0bHgc.coverOn, 0) && m0bHgCovered(renderer, tpag, x, y, ox, oy, xs, ys, angle)) return;
    m0bHgc.sprite(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha);
}

// A camera frame's ray hook (in place of m0bHgFrame's, ctr_m0b_hgargs.h's m0bHgFloorTail): the game's line, then a
// downward ray's added segment gated on the room's floor, both through m0bHg.line.
static M0B_HG_FULL_CODE void m0bHgFloorLine(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1,
                                            uint32_t color2, float alpha) {
    m0bHg.line(renderer, x1, y1, x2, y2, width, color1, color2, alpha);
    const Instance* inst = renderer->runner->vmContext->currentInstance;
    float t[4];
    if (inst != nullptr && inst->objectIndex == m0bHg.body &&
        m0bHgFloorTail(x1, y1, x2, y2, width, m0bHgc.roomFloor, m0bHg.viewBottom, m0bHg.far, t)) {
        m0bHg.rays++;
        m0bHg.line(renderer, t[0], t[1], t[2], t[3], width, color2, color2, alpha);
    }
}

// A refused frame's line entry, under m0bHgFrame's ray hook (m0bHg.line): every call handed on to the entry it stands
// in front of; for a call of the rays' object whose added segment the hook's view gate declines (m0bHgRayTail's gate,
// written out here so the composer's inline rule keeps its only caller: the shaken view's Draws) and the room's floor
// admits (m0bHgFloorTail), that segment as well. The hook's own segment passes its gate, so it is handed on alone: one
// segment a ray at most. Nothing is added unless the hook stands in front of this entry this frame (m0bHg.line), so a
// frame with no rays' object is the entry's alone.
static M0B_HG_FULL_CODE void m0bHgFloorOnly(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1,
                                            uint32_t color2, float alpha) {
    m0bHgc.next(renderer, x1, y1, x2, y2, width, color1, color2, alpha);
    const Runner* runner = renderer->runner;
    const Instance* inst = runner->vmContext->currentInstance;
    const float vb = m0bHg.viewBottom, far = m0bHg.far;
    float t[4];
    if (inst != nullptr && inst->objectIndex == m0bHg.body && m0bHg.line == m0bHgFloorOnly &&
        !(y2 >= vb && y2 > y1 && far > vb + width) &&
        m0bHgFloorTail(x1, y1, x2, y2, width, m0bHgFloor(runner), m0bHg.viewBottom, m0bHg.far, t)) {
        m0bHg.rays++;
        m0bHgc.next(renderer, t[0], t[1], t[2], t[3], width, color2, color2, alpha);
    }
}

// A camera frame, after m0bHgFrame ran on its table: `rect` and `line` the rectangle and line entries before it. Where
// it put its box hook, the cover goes under it and in front of the sprite entry; where it put its ray hook, the floor's
// takes its place.
static M0B_HG_FULL_CODE void m0bHgOver(RendererVtable* o, M0bHgRectFn rect, M0bHgLineFn line, const Runner* runner) {
    m0bHgc.coverOn = false;
    if (o->drawRectangle != rect) {
        m0bHgc.rect = m0bHg.rect, m0bHg.rect = m0bHgCoverRect;
        m0bHgc.sprite = o->drawSprite;
        o->drawSprite = m0bHgSprite;
    }
    if (o->drawLineColor != line) {
        m0bHgc.roomFloor = m0bHgFloor(runner);
        o->drawLineColor = m0bHgFloorLine;
    }
}

#ifdef CTRPORT_TWOCAM
// A refused frame's clear entry (m0bHgPreseat): the room draw's first call, after m0bViews' fast entries and
// m0bHeatFrame's m0bHgFrame are in. Where m0bHgFrame put its box hook this frame (m0bHg.rect, emptied at the refusal),
// the cover goes under it and in front of the sprite entry, once: a later clear in the frame (a surface's) finds the
// table taken. Every clear is handed on.
static M0B_HG_FULL_CODE void m0bHgClear(Renderer* renderer, uint32_t color, float alpha) {
    RendererVtable* o = m0bHgc.table;
    m0bHgc.table = nullptr;
    if (o != nullptr && m0bHg.rect != nullptr) {
        m0bHgc.rect = m0bHg.rect, m0bHg.rect = m0bHgCoverRect;
        m0bHgc.sprite = o->drawSprite;
        o->drawSprite = m0bHgSprite;
    }
    m0bHgc.clear(renderer, color, alpha);
}
#endif

// A frame the cameras refused at its start, before m0bViews' fast entries and m0bHeatFrame: the floor's line entry
// and, in a two-camera build, the cover's clear entry. m0bHg.line and m0bHg.rect are emptied, so only this frame's
// m0bHgFrame, standing its hooks in front of the entries, can fill them: a frame with the rays' object gone leaves the
// line empty (the entry adds nothing), one with the box gone or unhooked leaves the rectangle empty (no cover).
static M0B_HG_FULL_CODE void m0bHgPreseat(RendererVtable* o) {
    m0bHgc.coverOn = false;
#ifdef CTRPORT_TWOCAM
    m0bHg.rect = nullptr;
    m0bHgc.table = o;
    m0bHgc.clear = o->clearScreen;
    o->clearScreen = m0bHgClear;
#endif
    m0bHg.line = nullptr;
    m0bHgc.next = o->drawLineColor;
    o->drawLineColor = m0bHgFloorOnly;
}

// ===[ R331: the barrier break's white rings reach the Bottom's far edge ]===
// In Split the white monster SOULs that spiral out of Asriel at the barrier break go on across the seam
// onto the Bottom; the six coloured SOULs stay on Top as on PC. With PC's lifetime the white rings would stop at a
// point short of the far edge, and the Bottom would never fill to the end. Why: each white ring is an
// instance of the ring object that the room's Asriel makes in his Alarm 5, every 6 frames, at (x + 3, y + 10). Its
// Create gives it r 2, rspeed 2 and alarm[5] 130; its Draw draws its 10 hearts (the 8 x 8 heart sprite, origin
// 0, 0) at r and then grows r by rspeed, and its Alarm 5 destroys it. So PC's ring dies at r 260, past every corner of
// PC's 320 x 240 view (at most about 213 from its centre), off screen. The Split Bottom shows the view's next 240 rows,
// whose far corners are about 420 from the centre: there the ring vanished mid-panel, and the panel's far half never had
// one. The rule: in a composed R331 interval (the Split route; Original never has one), a ring born of Asriel's Alarm 5
// whose Create left PC's 130 gets the frames its r needs to pass the Bottom's farthest corner by the heart's reach.
// Nothing else changes: its path, speed, alpha, spacing, Draw and the rings made are PC's; the Top's picture is PC's
// (the ring is off the view before PC's death); the scene ends as PC's (its end destroys every ring and stops Alarm
// 5); no random number is drawn; nothing outside the room reads a ring. The coloured ring (made by Asriel's Step, then
// spec 1) is not touched. A ring born otherwise keeps PC's lifetime; an eligible one with another Create value, view
// height or no heart reach in the data keeps it too, said once with the values (M0B_BARRIER_RING).
static M0B_CODE __attribute__((cold)) void m0bR331Bind(const DataWin* dw) {
    m0bR331.dw = dw;
    m0bR331.ring = m0bR331.maker = m0bR331.room = -1;
    m0bR331.reach = 0.0f;
    if (dw == nullptr) return;
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* n = dw->objt.objects[i].name;
        if (n == nullptr) continue;
        if (strcmp(n, "obj_mhd") == 0) m0bR331.ring = (int32_t) i;
        else if (strcmp(n, "obj_asriel_overworldanim") == 0) m0bR331.maker = (int32_t) i;
    }
    for (uint32_t i = 0; dw->room.count > i; i++) {
        const char* n = dw->room.rooms[i].name;
        if (n != nullptr && strcmp(n, "room_goodbyeasriel") == 0) m0bR331.room = (int32_t) i;
    }
    for (uint32_t i = 0; dw->sprt.count > i; i++) {
        const Sprite* s = &dw->sprt.sprites[i];
        if (s->name == nullptr || strcmp(s->name, "spr_monsterheart_place") != 0) continue;
        float w = (float) s->width - (float) s->originX, h = (float) s->height - (float) s->originY;
        float l = (float) s->originX, t = (float) s->originY;
        float dx = w > l ? w : l, dy = h > t ? h : t;
        m0bR331.reach = sqrtf(dx * dx + dy * dy);
    }
    if (0 > m0bR331.maker || 0 > m0bR331.room) m0bR331.ring = -1; // identity only: a missing reach is refused per ring
}

// After a ring's Create (CtrM0b_hgCreated): one born of Asriel's Alarm 5 in its room, with the game's picture on Top in a
// composed R331 interval in Split layout A, or in the break's Game screen Bottom form (m0bR331Lift), gets its frames.
// The Game screen Bottom form (r331invert: the picture inverted) is the break's alone: the first such ring
// asks z_battlesplit.c to move the game up for Split (bsBelowBreak), and the composer's first ordinary frame after the
// break ends that move (m0bR331Over). Both are in ctr_m0b.inc, after the door, whose answers they read.
static M0B_CODE bool m0bR331Lift(const Runner* runner);
static M0B_CODE void m0bR331Over(const Runner* runner);
static M0B_CODE void m0bR331Born(Runner* runner, Instance* inst) {
    if (runner->dataWin != m0bR331.dw) m0bR331Bind(runner->dataWin);
    if (inst->objectIndex != m0bR331.ring || 0 > m0bR331.ring || inst->destroyed) return;
    const VMContext* vm = runner->vmContext;
    const M0b* m = m0bState;
    if (vm == nullptr || vm->currentEventType != EVENT_ALARM || vm->currentEventSubtype != 5 ||
        vm->currentEventObjectIndex != m0bR331.maker || runner->currentRoomIndex != m0bR331.room) return;
    bool below = m0bR331Lift(runner);
    if (!below && (m == nullptr || !m->admitted || m->admission.route != COMPOSE_ROUTE_COMPOSED || m->battle.room != m0bR331.room ||
                   m->battle.layout != CTR_BATTLE_LAYOUT_A)) return;
    const GMLCamera* cam = Runner_getCameraForView(runner, 0);
    if (inst->alarm[5] != 130 || cam == nullptr || cam->viewHeight != 240 || !(m0bR331.reach > 0.0f)) {
        if (!m0bR331.refused) {
            m0bR331.refused = true;
            logInfo("m0bk: room %d: a white ring (instance %u) keeps PC's lifetime: alarm %d, view height %d, heart reach %d, "
                    "not the rule's 130, 240 and a reach (game frame %d; M0B_BARRIER_RING)\n", (int) runner->currentRoomIndex,
                    (unsigned) inst->instanceId, (int) inst->alarm[5], cam != nullptr ? (int) cam->viewHeight : -1, (int) m0bR331.reach, (int) runner->frameCount);
        }
        return;
    }
    // The non-game panel's far corners: with the game's picture on Top the Bottom shows the view's next rows (the scene's
    // lift, 240), its corners one view lower. In the Game screen Bottom form the scene shows PC's view on the Bottom and
    // the view's previous 240 rows in the Top's game rectangle (undertale-rooms.json UT.R331.below.rings: plane "above",
    // dy 240, the rectangle's 320 columns, which the wash's fill covers too), so the corners are that rectangle's top
    // ones, one view higher. The heart at r is wholly past the panel once r - reach is past the farthest corner. The line
    // below names the Bottom, so it is said with the game's picture on Top only (a Top line would be a new T1 code); the
    // Game screen Bottom form's lifetime is the host test's (test_g255_hg_args.py) and its pictures'.
    float left = cam->viewX, right = cam->viewX + (float) cam->viewWidth;
    float dx = fmaxf(inst->x - left, right - inst->x);
    float dy = below ? inst->y - (cam->viewY - (float) cam->viewHeight) : cam->viewY + 2.0f * (float) cam->viewHeight - inst->y;
    float need = sqrtf(dx * dx + dy * dy) + m0bR331.reach;
    int32_t extra = need > 260.0f ? (int32_t) ceilf((need - 260.0f) / 2.0f) + 1 : 0;
    inst->alarm[5] += extra;
    if (!m0bR331.said && !below) {
        m0bR331.said = true;
        logInfo("m0bk: room %d: the white rings pass the Bottom's far edge: ring instance %u lives %d frames (PC 130); game "
                "frame %d\n", (int) runner->currentRoomIndex, (unsigned) inst->instanceId, (int) inst->alarm[5],
                (int) runner->frameCount);
    }
}
