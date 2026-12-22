// The composer's holds on the Split route (m0b; included by ctr_m0b.inc, a CTRPORT_M0B build only).
// --ini compose_m0b_hold = 1 honours a declared hold (compose.h, "The hold decision") in the modes whose every draw
// goes through the adapter's entries (m0bRuleHoldMode). Without it a hold ends the interval, as before.
//
// A held pass runs no game code. The loop's pass goes on all the same: the runner's own part of the frame is drawn
// (the clear, and whatever of the room is no instance's), the Draw events are off (from its Step link, m0bhStep, until
// its GUI link has gone by: runner->drawEnabled, which nothing but a draw reads), and the kept
// draws of the last executed frame are drawn again, each through the adapter's entry as the game's call went, so
// that each is resolved again against the composer's held frame.
//
// What is kept (m0bh*): every call of the frame's room draw to the entries below, in order, with what the adapter
// and the existing route read of the game for it (the instance whose event ran, the event, the depth) and what the
// renderer draws it with (colour, alpha, font, alignment), and the GPU state calls between them. A frame is not kept,
// and a hold at its end ends the interval with a line, when it has a draw by any other entry, a draw to a surface, a
// second view or clear, a shader, filter or world matrix that is not the frame's first, more calls than there is room
// for, or GPU state that the frame does not leave as it found it (m0bRuleKeepState).
// On a held pass the runner's own draws reach the same entries: they are not drawn where they stand but with the
// kept ones, in the order the executed frame drew them, so a held frame's picture is made by the same calls in the
// same order as the frame it holds.
//
// The probes arm (compose_m0b = 8) honours a hold too. Its frames are the existing route's, every one (the arm draws
// nothing by an answer), and so are the frames of a fight the adapter leaves to that route whole: there the kept calls
// are the route's own entries' and a held pass shows the route's last frame again, with nothing of the held frame's
// places in it. What is the same in every mode is what the loop does: no Step, the clock, the input.
//
// The clock: a held pass's time, from its start to the next pass's start (the beginFrame link, CtrM0b_passBegun), is
// left off the game's clock, and the Step after the hold runs with the delta time the held Step was to run with. A
// paused pass inside a hold (the port's menu, a notice's frames) stays on the clock, as it is outside a hold.
// Input is sampled on every pass. A test script or recording advances with each executed Step. Live takes with
// edges queue during a hold and drain in order starting on the resumed Step (Compose_keptKeys, z_inputlate.c).
// Both edges in one take reach one Step; a press and release in separate takes reach successive Steps.
// With no edge queued, the resumed Step receives the current take.
// What ends a hold before the composer does: the Split gone (Original chosen, the battle left), a held pass the
// Split did not draw, a new admission, and the performance test's picker (CtrM0b_holdYields). A frame is held only
// over its own recording (m0bh.frame), of a room that stands (a room change the frame asked for forgets it), and only
// when none of its passes outside the view drew, cleared or set GPU state.
//
// STAGE (this file's first form): a hold whose scene has no PRESS probe, decided at the Step's link. A scene with one
// is decided after the Step's Begin Step and needs the Step left there: not here, and not wanted (below).
//
// An attack's start: a fight whose enemy speaks before an attack (G255,
// G256, G80/G81, G140) holds at the Step's link after the Step that took the last line's press (P), on the scene's
// *_attack_next probe (sampled after P's draw), and not at the press. Why not inside Step P, after its Begin Step,
// where the press is seen: there the Step would have to be left half run and taken up again (runner.c's stepFrame
// has locals that live across its events), every link under it would have to know of it, and the held passes would
// redraw P-1, whose writer the press has already destroyed in the game's state. At the link after P nothing is half
// run, and the frame the held passes redraw is the game's own frame P. The probes arm's record of every such turn in
// those five fights (57 turns) has Step P destroy the writer alone: frame P draws the bubble with no
// text, as on PC, and the bubble goes with the attack's start in Step P+1. So the held passes draw that empty bubble
// with the enemy's plane (the pack's bubble_with_enemy) at its fade, and nothing is copied: the bubble fades
// to 0 with him instead of vanishing. Frame P is PC's.
// The held passes must never draw an attack's first frame. A hold is refused
// when the Step it would hold made an instance that is alive at the decision (m0bRuleMadeInStep, against the id the
// runner was to give next at that Step's link, m0bh.stepMark) and that may hurt the SOUL in this interval: the
// composer's answer for the object the instance's draws ask as (Compose_isHazard of m0bRuleSiteOf: the pack's hazard
// answers, layout revision 17 (c)), which is yes for everything the pack does not know to be none. A decoration made
// in that Step (Asgore's embers: bf_asgore's one hold was refused for one) refuses nothing and
// is said in a line of its own. The census counts the refusals (m0bhReport, "made in the held Step"). A refused hold
// is no hold: the existing route takes the frame, as for any other refusal.
// compose_m0b_holdmade = 1, a proof aid: every hold is refused so, to show the refusal's picture; = 2, the control:
// every object counts, as before the class was asked.
//
// The damage number (compose.h, PRESENTATION). A hold asked while the game's own read of the damage number's probe
// is unmet (m0bRulePresentWaits: a number still shows) takes the port's copy of it (m0bhCopyTake): each live damage
// writer, with the frames it has left (its alarm[2]), when its picture is the same on every one of them
// (m0bRuleWriterCopy: nothing moves it, its bar has drained, its text is not the random one). Then held pass k
// draws a writer's kept draws while it still has frames (m0bRuleCopyShows) and leaves them out from the pass its
// writer would be gone at, and the probe reads the copy (m0bRulePresentHeld over the most frames left); after the
// hold it keeps the copy's last value until the game's own read is that value (m0bSample, M0BH_SHOWS_KEPT). So
// the copy is the writer's own frames, the game's draws exactly, with no fade. A writer whose picture would change
// refuses the hold with its reason: taking the probe as met at once would start what waits for it early.
#include "cli/state_hash.h" // the proof aid of compose_m0b_hold = 2
#include "gettime.h"

#define M0BH_OPS 768u
#define M0BH_STATES M0BH_OPS // a state of its own for every call at most
#define M0BH_TEXT 12288u

enum {
    M0BH_SPRITE, M0BH_PART, M0BH_PART_COLOR, M0BH_POS, M0BH_RECT, M0BH_RECT_COLOR, M0BH_LINE, M0BH_LINE_COLOR, M0BH_TRIANGLE,
    M0BH_TEXT_PLAIN, M0BH_TEXT_COLOR, M0BH_TEXT_UI, M0BH_DRAWS, // the draws end here
    M0BH_BLEND_MODE = M0BH_DRAWS, M0BH_BLEND_EXT, M0BH_BLEND_ENABLE, M0BH_ALPHA_TEST, M0BH_ALPHA_REF, M0BH_COLOR_WRITE, M0BH_FOG
};
// The kinds of GPU state (m0bRuleKeepState's bits).
enum { M0BH_G_BLEND = 1, M0BH_G_BLEND_ENABLE = 2, M0BH_G_ALPHA_TEST = 4, M0BH_G_ALPHA_REF = 8, M0BH_G_COLOR_WRITE = 16, M0BH_G_FOG = 32 };
enum { M0BH_OFF, M0BH_RECORD, M0BH_HELD, M0BH_REPLAY, M0BH_WATCH };
// Why a frame's draws are not kept.
enum { M0BH_OK, M0BH_NO_ROOM, M0BH_NO_ENTRY, M0BH_NO_SURFACE, M0BH_NO_VIEW, M0BH_NO_CLEAR, M0BH_NO_SHADER, M0BH_NO_FILTER, M0BH_NO_MATRIX,
       M0BH_NO_STATE, M0BH_NO_MEMORY, M0BH_NO_LINGER, M0BH_WHYS };
static const char* const m0bhWhys[M0BH_WHYS] = {
    "kept", "more calls than there is room for", "a draw by an entry that is not kept", "a draw to a surface", "not one view",
    "not one clear before the draws", "a shader set among the draws", "a texture filter set among the draws",
    "a world matrix set among the draws", "GPU state the frame does not leave as it found it", "no memory",
    "a lingering copy drawn among the draws" };

typedef struct {
    float f[12];
    uint32_t u[4];
    int32_t i;
    uint32_t text;  // where the call's text starts in the kept bytes
    uint32_t as;    // what the adapter passed the composer for a draw of an object with draw rows (m0bDrawSite)
    uint16_t state; // M0bhState's index
    uint8_t kind, b;
} M0bhOp;
// What a call is drawn under that is no argument of it.
typedef struct {
    Instance* inst;
    int32_t eventType, eventSubtype, eventObject, depth;
    uint32_t color;
    float alpha;
    int32_t font, halign, valign;
} M0bhState;
// The port's copy of the damage number (m0bhCopyTake): the writers copied, each with its frames left, and on a held
// pass that pass's number (from 1) and the kept draws it left out.
#define M0BH_COPIES 4u
typedef struct {
    const Instance* inst[M0BH_COPIES];
    uint32_t left[M0BH_COPIES];
    uint32_t count, pass, skipped;
} M0bhCopy;
static M0B_CODE bool m0bhCopyGone(const M0bhCopy* c, const Instance* inst) {
    for (uint32_t i = 0; c->count > i; i++) {
        if (c->inst[i] == inst) return !m0bRuleCopyShows(c->left[i], c->pass);
    }
    return false;
}
typedef struct {
    M0bhOp* ops;
    M0bhState* states;
    char* text;
    uint32_t opCount, stateCount, textUsed;
    uint32_t draws, clears, views;       // the frame's kept draws, its clears and its views
    RendererVtable inner;                // the outer table under these entries: the adapter's, or the existing route's
    Renderer* renderer;                  // the renderer whose table was wrapped for this pass
    uint8_t mode, depth, why;
    bool tried, drew, readable;
    uint8_t set, drewFirst;              // GPU state kinds: set in the frame; a draw came before the kind's first set
    int32_t blendMode0, shader0;
    BlendFactors factors0;
    bool blendOn0, alphaTest0, filter0, write0[4];
    Matrix4f world0;
    uint32_t epoch;                      // the composer's frame the kept draws are of
    int32_t frame;                       // the game's frame they are of (the runner's frame count at the draw); -1: none
    uint32_t swallowed, heldClears;      // a held pass: the runner's own calls left for the kept ones; its clears
    uint32_t outside;                    // draws in the frame's passes outside the view (m0bhWatch)
    uint8_t watched;                     // those passes that were watched, a bit each (M0B_RULE_PASS_*)
    M0bhCopy copy;                       // the damage number's copy over the hold in force
    // An interval's counts.
    uint32_t keptFrames, notKept[M0BH_WHYS], said;
    uint32_t holds, heldPasses, longest, dropped, refused;
    uint32_t made;                       // of `refused`: the live check's (an instance made in the held Step)
    uint32_t skippedHeld;                // held passes frame skip left unshown (a hold's first: CtrM0b_inputKept)
    uint32_t unanswered;                 // held passes the display queue never answered (m0bhUnanswered), the run's
    uint32_t stepMark;                   // the id the runner was to give next at the last Step's link
    uint64_t shifted;                    // nanoseconds the game's clock was moved on by
} M0bh;
static M0bh m0bh;
#ifdef CTRPORT_M0B_T1 // the release form: holds honoured as built. It reads no compose_m0b_hold
#define m0bhOn ((uint8_t) 1) // line ("Lab keys in a release"); .bss 0 handed each Split fight to Original at its 1st hold
#else
static uint8_t m0bhOn;      // compose_m0b_hold: 1 honours holds, 2 also hashes the state at each held pass
#endif
static bool m0bhInStep;     // the frame's end is being decided at the Step's link
static bool m0bhPreparingInput;
static bool m0bhDrawOff, m0bhDrawWas;
static uint8_t m0bhPass;    // what this pass's draw outside the view needs (m0bRuleHoldPassNeeds), from its Step link on
static bool m0bhWatchSaid;  // a table went in front of the watch's during a pass: no pass is watched again
void __real_Utsw_stateHashEndFrame(Runner* runner); // the state hash itself (the loop's call has a link, below)
static uint64_t m0bhClock;  // the game's clock at the last Step's link, nanoseconds
static uint8_t m0bhPause;   // compose_m0b_holdpause: a test's paused passes inside each hold, from its second pass
static uint8_t m0bhPauseLeft;
static uint8_t m0bhMadeTest; // compose_m0b_holdmade: 1 every hold is refused by the live check (a proof aid); 2 the
                             // check counts every object, not the hazards alone (the control)
static uint16_t m0bhLayoutAt; // compose_m0b_layoutat = P: Original is chosen as the Options menu chooses it, once,
static bool m0bhLayoutDone;   // at the Step link after a hold's P-th held pass (a proof aid; m0bhStep)
static uint8_t m0bhClockLog; // compose_m0b_clock: the game's clock at every 30th Step's link, in the log
static uint16_t m0bhMenuTest; // compose_m0b_menutest = F: a test's script waits out the port's menu, and the keys the
                              // Steps of game frames F-1 .. F+6 see are logged (0: neither)
static bool m0bhWaits;      // a held pass's Step link has gone by and its frame's end has not (m0bhStep)

#include "ctr_m0b_arm.inc" // which frames are recorded

static M0B_CODE bool m0bhLive(const M0bh* k) {
    return k->depth == 0 && (k->mode == M0BH_RECORD || k->mode == M0BH_HELD);
}

// A call to keep: its place in the list, or nullptr (the frame is not kept; the call is drawn all the same).
static M0B_CODE M0bhOp* m0bhOp(M0bh* k, Renderer* renderer, uint32_t kind) {
    if (k->why != M0BH_OK) return nullptr;
    if (k->opCount >= M0BH_OPS) {
        k->why = M0BH_NO_ROOM;
        return nullptr;
    }
    uint32_t state = k->stateCount != 0 ? k->stateCount - 1u : 0;
    if (M0BH_DRAWS > kind) {
        if (!CtrRenderer_bsAppBound(renderer)) k->why = M0BH_NO_SURFACE;
        else if (k->views != 1 || k->clears != 1) k->why = k->views != 1 ? M0BH_NO_VIEW : M0BH_NO_CLEAR;
        else if (renderer->currentShader != k->shader0) k->why = M0BH_NO_SHADER;
        else if (renderer->texFilter != k->filter0) k->why = M0BH_NO_FILTER;
        else if (memcmp(&renderer->gmlMatrices[MATRIX_WORLD], &k->world0, sizeof(k->world0)) != 0) k->why = M0BH_NO_MATRIX;
        if (k->why != M0BH_OK) return nullptr;
        const VMContext* vm = renderer->runner->vmContext;
        M0bhState now = { vm->currentInstance, vm->currentEventType, vm->currentEventSubtype, vm->currentEventObjectIndex,
                          renderer->runner->drawDepth, renderer->drawColor, renderer->drawAlpha, renderer->drawFont,
                          renderer->drawHalign, renderer->drawValign };
        if (k->stateCount == 0 || memcmp(&k->states[state], &now, sizeof(now)) != 0) {
            if (k->stateCount >= M0BH_STATES) {
                k->why = M0BH_NO_ROOM;
                return nullptr;
            }
            state = k->stateCount++;
            k->states[state] = now;
        }
        k->draws++;
        k->drew = true;
    }
    M0bhOp* o = &k->ops[k->opCount++];
    memset(o, 0, sizeof(*o));
    o->kind = (uint8_t) kind;
    o->state = (uint16_t) state;
    return o;
}

static M0B_CODE void m0bhText(M0bh* k, M0bhOp* o, const char* text) {
    size_t n = text != nullptr ? strlen(text) + 1u : 1u;
    if (n > M0BH_TEXT - k->textUsed) {
        k->why = M0BH_NO_ROOM;
        return;
    }
    o->text = k->textUsed;
    if (text != nullptr) memcpy(k->text + k->textUsed, text, n);
    else k->text[k->textUsed] = '\0';
    k->textUsed += (uint32_t) n;
}

// A GPU state call among the draws.
static M0B_CODE M0bhOp* m0bhSet(M0bh* k, Renderer* renderer, uint32_t kind, uint32_t bit) {
    if ((k->set & bit) == 0) {
        k->set |= (uint8_t) bit;
        if (k->drew) k->drewFirst |= (uint8_t) bit;
    }
    return m0bhOp(k, renderer, kind);
}

#define M0BH_ENTER() \
    M0bh* k = &m0bh; \
    bool live_ = m0bhLive(k); \
    if (live_ && k->mode == M0BH_HELD) { \
        k->swallowed++; \
        return; \
    }
#define M0BH_PASS(call) \
    do { \
        if (k->mode == M0BH_WATCH && k->depth == 0) k->outside++; \
        k->depth++; \
        k->inner.call; \
        k->depth--; \
    } while (0)
// A draw's pass. What the adapter passes the composer for a draw of an object with draw rows is its call's (compose.h,
// "Which call of an event drew"), and a held pass runs no event's code: the answer is kept with the call.
#define M0BH_DRAW(o, call) \
    do { \
        if (k->mode == M0BH_WATCH && k->depth == 0) k->outside++; \
        m0bDrawnLast = COMPOSE_SITE_UNKNOWN; \
        k->depth++; \
        k->inner.call; \
        k->depth--; \
        if ((o) != nullptr) (o)->as = m0bDrawnLast; \
    } while (0)
#define M0BH_F(o, ...) \
    do { \
        const float f_[] = { __VA_ARGS__ }; \
        memcpy((o)->f, f_, sizeof(f_)); \
    } while (0)

static M0B_CODE void m0bhSprite(Renderer* renderer, int32_t tpagIndex, float x, float y, float originX, float originY, float xscale, float yscale,
                                float angleDeg, uint32_t color, float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_SPRITE) : nullptr;
    if (o != nullptr) {
        o->i = tpagIndex;
        o->u[0] = color;
        M0BH_F(o, x, y, originX, originY, xscale, yscale, angleDeg, alpha);
    }
    M0BH_DRAW(o, drawSprite(renderer, tpagIndex, x, y, originX, originY, xscale, yscale, angleDeg, color, alpha));
}
static M0B_CODE void m0bhPart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y,
                              float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color, float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_PART) : nullptr;
    if (o != nullptr) {
        o->i = tpagIndex;
        o->u[0] = color;
        M0BH_F(o, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, alpha);
    }
    M0BH_DRAW(o, drawSpritePart(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color, alpha));
}
static M0B_CODE void m0bhPartColor(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y,
                                   float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color1, uint32_t color2,
                                   uint32_t color3, uint32_t color4, float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_PART_COLOR) : nullptr;
    if (o != nullptr) {
        o->i = tpagIndex;
        o->u[0] = color1, o->u[1] = color2, o->u[2] = color3, o->u[3] = color4;
        M0BH_F(o, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, alpha);
    }
    M0BH_DRAW(o, drawSpritePartColor(renderer, tpagIndex, srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale, angleDeg, pivotX, pivotY, color1,
                                  color2, color3, color4, alpha));
}
static M0B_CODE void m0bhPos(Renderer* renderer, int32_t tpagIndex, float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                             float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_POS) : nullptr;
    if (o != nullptr) {
        o->i = tpagIndex;
        M0BH_F(o, x1, y1, x2, y2, x3, y3, x4, y4, alpha);
    }
    M0BH_DRAW(o, drawSpritePos(renderer, tpagIndex, x1, y1, x2, y2, x3, y3, x4, y4, alpha));
}
static M0B_CODE void m0bhRect(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color, float alpha, bool outline) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_RECT) : nullptr;
    if (o != nullptr) {
        o->u[0] = color;
        o->b = outline;
        M0BH_F(o, x1, y1, x2, y2, alpha);
    }
    M0BH_DRAW(o, drawRectangle(renderer, x1, y1, x2, y2, color, alpha, outline));
}
static M0B_CODE void m0bhRectColor(Renderer* renderer, float x1, float y1, float x2, float y2, uint32_t color1, uint32_t color2, uint32_t color3,
                                   uint32_t color4, float alpha, bool outline) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_RECT_COLOR) : nullptr;
    if (o != nullptr) {
        o->u[0] = color1, o->u[1] = color2, o->u[2] = color3, o->u[3] = color4;
        o->b = outline;
        M0BH_F(o, x1, y1, x2, y2, alpha);
    }
    M0BH_DRAW(o, drawRectangleColor(renderer, x1, y1, x2, y2, color1, color2, color3, color4, alpha, outline));
}
static M0B_CODE void m0bhLine(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color, float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_LINE) : nullptr;
    if (o != nullptr) {
        o->u[0] = color;
        M0BH_F(o, x1, y1, x2, y2, width, alpha);
    }
    M0BH_DRAW(o, drawLine(renderer, x1, y1, x2, y2, width, color, alpha));
}
static M0B_CODE void m0bhLineColor(Renderer* renderer, float x1, float y1, float x2, float y2, float width, uint32_t color1, uint32_t color2,
                                   float alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_LINE_COLOR) : nullptr;
    if (o != nullptr) {
        o->u[0] = color1, o->u[1] = color2;
        M0BH_F(o, x1, y1, x2, y2, width, alpha);
    }
    M0BH_DRAW(o, drawLineColor(renderer, x1, y1, x2, y2, width, color1, color2, alpha));
}
static M0B_CODE void m0bhTriangle(Renderer* renderer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t color1, uint32_t color2,
                                  uint32_t color3, float alpha, bool outline) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_TRIANGLE) : nullptr;
    if (o != nullptr) {
        o->u[0] = color1, o->u[1] = color2, o->u[2] = color3;
        o->b = outline;
        M0BH_F(o, x1, y1, x2, y2, x3, y3, alpha);
    }
    M0BH_DRAW(o, drawTriangle(renderer, x1, y1, x2, y2, x3, y3, color1, color2, color3, alpha, outline));
}
static M0B_CODE void m0bhTextPlain(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                                   float lineSeparation) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_TEXT_PLAIN) : nullptr;
    if (o != nullptr) {
        M0BH_F(o, x, y, xscale, yscale, angleDeg, lineSeparation);
        m0bhText(k, o, text);
    }
    M0BH_DRAW(o, drawText(renderer, text, x, y, xscale, yscale, angleDeg, lineSeparation));
}
static M0B_CODE void m0bhTextColor(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg, int32_t c1,
                                   int32_t c2, int32_t c3, int32_t c4, float alpha, float lineSeparation) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_TEXT_COLOR) : nullptr;
    if (o != nullptr) {
        o->u[0] = (uint32_t) c1, o->u[1] = (uint32_t) c2, o->u[2] = (uint32_t) c3, o->u[3] = (uint32_t) c4;
        M0BH_F(o, x, y, xscale, yscale, angleDeg, alpha, lineSeparation);
        m0bhText(k, o, text);
    }
    M0BH_DRAW(o, drawTextColor(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation));
}
static M0B_CODE void m0bhTextUI(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg, int32_t c1,
                                int32_t c2, int32_t c3, int32_t c4, float alpha, float lineSeparation) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhOp(k, renderer, M0BH_TEXT_UI) : nullptr;
    if (o != nullptr) {
        o->u[0] = (uint32_t) c1, o->u[1] = (uint32_t) c2, o->u[2] = (uint32_t) c3, o->u[3] = (uint32_t) c4;
        M0BH_F(o, x, y, xscale, yscale, angleDeg, alpha, lineSeparation);
        m0bhText(k, o, text);
    }
    M0BH_DRAW(o, drawTextUI(renderer, text, x, y, xscale, yscale, angleDeg, c1, c2, c3, c4, alpha, lineSeparation));
}

static M0B_CODE void m0bhBlendMode(Renderer* renderer, int32_t mode) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_BLEND_MODE, M0BH_G_BLEND) : nullptr;
    if (o != nullptr) o->i = mode;
    M0BH_PASS(gpuSetBlendMode(renderer, mode));
}
static M0B_CODE void m0bhBlendExt(Renderer* renderer, int32_t sfactor, int32_t dfactor, int32_t sfactorAlpha, int32_t dfactorAlpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_BLEND_EXT, M0BH_G_BLEND) : nullptr;
    if (o != nullptr) o->u[0] = (uint32_t) sfactor, o->u[1] = (uint32_t) dfactor, o->u[2] = (uint32_t) sfactorAlpha, o->u[3] = (uint32_t) dfactorAlpha;
    M0BH_PASS(gpuSetBlendModeExt(renderer, sfactor, dfactor, sfactorAlpha, dfactorAlpha));
}
static M0B_CODE void m0bhBlendEnable(Renderer* renderer, bool enable) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_BLEND_ENABLE, M0BH_G_BLEND_ENABLE) : nullptr;
    if (o != nullptr) o->b = enable;
    M0BH_PASS(gpuSetBlendEnable(renderer, enable));
}
static M0B_CODE void m0bhAlphaTest(Renderer* renderer, bool enable) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_ALPHA_TEST, M0BH_G_ALPHA_TEST) : nullptr;
    if (o != nullptr) o->b = enable;
    M0BH_PASS(gpuSetAlphaTestEnable(renderer, enable));
}
static M0B_CODE void m0bhAlphaRef(Renderer* renderer, uint8_t ref) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_ALPHA_REF, M0BH_G_ALPHA_REF) : nullptr;
    if (o != nullptr) o->b = ref;
    M0BH_PASS(gpuSetAlphaTestRef(renderer, ref));
}
static M0B_CODE void m0bhColorWrite(Renderer* renderer, bool red, bool green, bool blue, bool alpha) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_COLOR_WRITE, M0BH_G_COLOR_WRITE) : nullptr;
    if (o != nullptr) o->u[0] = red, o->u[1] = green, o->u[2] = blue, o->u[3] = alpha;
    M0BH_PASS(gpuSetColorWriteEnable(renderer, red, green, blue, alpha));
}
static M0B_CODE void m0bhFog(Renderer* renderer, bool enable, uint32_t color) {
    M0BH_ENTER();
    M0bhOp* o = live_ ? m0bhSet(k, renderer, M0BH_FOG, M0BH_G_FOG) : nullptr;
    if (o != nullptr) {
        o->b = enable;
        o->u[0] = color;
    }
    M0BH_PASS(gpuSetFog(renderer, enable, color));
}

// The frame's clear is the runner's and is drawn where it stands, on a held pass too: the existing route makes the
// frame's place at it. It comes once, before every draw.
static M0B_CODE void m0bhClear(Renderer* renderer, uint32_t color, float alpha) {
    M0bh* k = &m0bh;
    if (m0bhLive(k)) {
        if (k->mode == M0BH_HELD) k->heldClears++;
        else if (k->opCount != 0 && k->why == M0BH_OK) k->why = M0BH_NO_CLEAR;
        else k->clears++;
    }
    M0BH_PASS(clearScreen(renderer, color, alpha)); // in a watched pass it counts as a draw (M0BH_PASS)
}
static M0B_CODE void m0bhBeginView(Renderer* renderer, int32_t viewX, int32_t viewY, int32_t viewW, int32_t viewH, int32_t portX, int32_t portY,
                                   int32_t portW, int32_t portH, float viewAngle) {
    M0bh* k = &m0bh;
    if (m0bhLive(k)) k->views++;
    k->inner.beginView(renderer, viewX, viewY, viewW, viewH, portX, portY, portW, portH, viewAngle);
}

// A held pass's draws: the kept calls, each under what it was drawn under, through the entries under these.
static M0B_CODE void m0bhReplay(M0bh* k, Renderer* renderer) {
    Runner* runner = renderer->runner;
    VMContext* vm = runner->vmContext;
    const M0bhState was = { vm->currentInstance, vm->currentEventType, vm->currentEventSubtype, vm->currentEventObjectIndex, runner->drawDepth,
                            renderer->drawColor, renderer->drawAlpha, renderer->drawFont, renderer->drawHalign, renderer->drawValign };
    const RendererVtable* v = &k->inner;
    uint32_t at = M0BH_STATES;
    k->mode = M0BH_REPLAY;
    for (uint32_t n = 0; k->opCount > n; n++) {
        const M0bhOp* o = &k->ops[n];
        const float* f = o->f;
        const uint32_t* u = o->u;
        const char* text = k->text + o->text;
        // a copied damage writer's draw, from the pass its writer is gone at (m0bhCopyGone): left out
        if (M0BH_DRAWS > o->kind && m0bhCopyGone(&k->copy, k->states[o->state].inst)) {
            k->copy.skipped++;
            continue;
        }
        if (M0BH_DRAWS > o->kind && o->state != at) {
            const M0bhState* s = &k->states[at = o->state];
            vm->currentInstance = s->inst;
            vm->currentEventType = s->eventType;
            vm->currentEventSubtype = s->eventSubtype;
            vm->currentEventObjectIndex = s->eventObject;
            runner->drawDepth = s->depth;
            renderer->drawColor = s->color;
            renderer->drawAlpha = s->alpha;
            renderer->drawFont = s->font;
            renderer->drawHalign = s->halign;
            renderer->drawValign = s->valign;
        }
        m0bDrawnKept = o->as;
        switch (o->kind) {
            case M0BH_SPRITE: v->drawSprite(renderer, o->i, f[0], f[1], f[2], f[3], f[4], f[5], f[6], u[0], f[7]); break;
            case M0BH_PART:
                v->drawSpritePart(renderer, o->i, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], u[0], f[11]);
                break;
            case M0BH_PART_COLOR:
                v->drawSpritePartColor(renderer, o->i, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], u[0], u[1], u[2], u[3],
                                       f[11]);
                break;
            case M0BH_POS: v->drawSpritePos(renderer, o->i, f[0], f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8]); break;
            case M0BH_RECT: v->drawRectangle(renderer, f[0], f[1], f[2], f[3], u[0], f[4], o->b != 0); break;
            case M0BH_RECT_COLOR: v->drawRectangleColor(renderer, f[0], f[1], f[2], f[3], u[0], u[1], u[2], u[3], f[4], o->b != 0); break;
            case M0BH_LINE: v->drawLine(renderer, f[0], f[1], f[2], f[3], f[4], u[0], f[5]); break;
            case M0BH_LINE_COLOR: v->drawLineColor(renderer, f[0], f[1], f[2], f[3], f[4], u[0], u[1], f[5]); break;
            case M0BH_TRIANGLE: v->drawTriangle(renderer, f[0], f[1], f[2], f[3], f[4], f[5], u[0], u[1], u[2], f[6], o->b != 0); break;
            case M0BH_TEXT_PLAIN: v->drawText(renderer, text, f[0], f[1], f[2], f[3], f[4], f[5]); break;
            case M0BH_TEXT_COLOR:
                v->drawTextColor(renderer, text, f[0], f[1], f[2], f[3], f[4], (int32_t) u[0], (int32_t) u[1], (int32_t) u[2], (int32_t) u[3], f[5],
                                 f[6]);
                break;
            case M0BH_TEXT_UI:
                v->drawTextUI(renderer, text, f[0], f[1], f[2], f[3], f[4], (int32_t) u[0], (int32_t) u[1], (int32_t) u[2], (int32_t) u[3], f[5],
                              f[6]);
                break;
            case M0BH_BLEND_MODE: v->gpuSetBlendMode(renderer, o->i); break;
            case M0BH_BLEND_EXT: v->gpuSetBlendModeExt(renderer, (int32_t) u[0], (int32_t) u[1], (int32_t) u[2], (int32_t) u[3]); break;
            case M0BH_BLEND_ENABLE: v->gpuSetBlendEnable(renderer, o->b != 0); break;
            case M0BH_ALPHA_TEST: v->gpuSetAlphaTestEnable(renderer, o->b != 0); break;
            case M0BH_ALPHA_REF: v->gpuSetAlphaTestRef(renderer, o->b); break;
            case M0BH_COLOR_WRITE: v->gpuSetColorWriteEnable(renderer, u[0] != 0, u[1] != 0, u[2] != 0, u[3] != 0); break;
            case M0BH_FOG: v->gpuSetFog(renderer, o->b != 0, u[0]); break;
            default: break;
        }
    }
    k->mode = M0BH_HELD;
    m0bDrawnKept = COMPOSE_SITE_UNKNOWN;
    vm->currentInstance = was.inst;
    vm->currentEventType = was.eventType;
    vm->currentEventSubtype = was.eventSubtype;
    vm->currentEventObjectIndex = was.eventObject;
    runner->drawDepth = was.depth;
    renderer->drawColor = was.color;
    renderer->drawAlpha = was.alpha;
    renderer->drawFont = was.font;
    renderer->drawHalign = was.halign;
    renderer->drawValign = was.valign;
}

// The view's end: a held pass draws the kept calls here, after the runner's own part of the room.
static M0B_CODE void m0bhEndView(Renderer* renderer) {
    M0bh* k = &m0bh;
    if (k->mode == M0BH_HELD && k->depth == 0) m0bhReplay(k, renderer);
    k->inner.endView(renderer);
}

// A draw by an entry whose calls are not kept: the frame is not kept. (A held pass runs no game code; whatever of
// the room the runner draws through one of these is drawn where it stands.)
#define M0BH_OTHER(name, params, args) \
    static M0B_CODE void m0bhNo_##name params { \
        M0bh* k = &m0bh; \
        if (k->mode == M0BH_RECORD && k->depth == 0 && k->why == M0BH_OK) k->why = M0BH_NO_ENTRY; \
        if (k->mode == M0BH_WATCH && k->depth == 0) k->outside++; \
        k->inner.name args; \
    }
M0BH_OTHER(drawTriangleFan, (Renderer* renderer, float cx, float cy, const float* xs, const float* ys, int32_t pointCount, uint32_t centerColor,
                             uint32_t edgeColor, float alpha), (renderer, cx, cy, xs, ys, pointCount, centerColor, edgeColor, alpha))
M0BH_OTHER(drawLines, (Renderer* renderer, const float* xy, int32_t count, float width, uint32_t color, float alpha),
           (renderer, xy, count, width, color, alpha))
M0BH_OTHER(primitiveBegin, (Renderer* renderer, int32_t primitiveType), (renderer, primitiveType))
M0BH_OTHER(primitiveBeginTexture, (Renderer* renderer, int32_t primitiveType, int32_t texture), (renderer, primitiveType, texture))
M0BH_OTHER(drawVertexBuffer, (Renderer* renderer, VertexBuffer* buffer, int32_t primitive, int32_t texture, int32_t offset, int32_t count),
           (renderer, buffer, primitive, texture, offset, count))
M0BH_OTHER(drawTile, (Renderer* renderer, RoomTile* tile, float offsetX, float offsetY), (renderer, tile, offsetX, offsetY))
M0BH_OTHER(drawSpriteTiled, (Renderer* renderer, int32_t tpagIndex, float originX, float originY, float x, float y, float xscale, float yscale,
                             bool tileX, bool tileY, float roomW, float roomH, uint32_t color, float alpha),
           (renderer, tpagIndex, originX, originY, x, y, xscale, yscale, tileX, tileY, roomW, roomH, color, alpha))
M0BH_OTHER(drawSurface, (Renderer* renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth, int32_t srcHeight, float x,
                         float y, float xscale, float yscale, float angleDeg, uint32_t color, float alpha),
           (renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color, alpha))
M0BH_OTHER(drawSurfaceColor, (Renderer* renderer, int32_t surfaceID, int32_t srcLeft, int32_t srcTop, int32_t srcWidth, int32_t srcHeight,
                              float x, float y, float xscale, float yscale, float angleDeg, uint32_t color1, uint32_t color2, uint32_t color3,
                              uint32_t color4, float alpha),
           (renderer, surfaceID, srcLeft, srcTop, srcWidth, srcHeight, x, y, xscale, yscale, angleDeg, color1, color2, color3, color4, alpha))
M0BH_OTHER(drawSurfaceTiled, (Renderer* renderer, int32_t surfaceID, float x, float y, float xscale, float yscale, float roomW, float roomH,
                              uint32_t color, float alpha), (renderer, surfaceID, x, y, xscale, yscale, roomW, roomH, color, alpha))
M0BH_OTHER(drawTiledPart, (Renderer* renderer, int32_t tpagIndex, int32_t srcX, int32_t srcY, int32_t srcW, int32_t srcH, float dstX, float dstY,
                           float dstW, float dstH, uint32_t color, float alpha),
           (renderer, tpagIndex, srcX, srcY, srcW, srcH, dstX, dstY, dstW, dstH, color, alpha))
// Calls that change the picture or the GPU state a kept call is drawn under, and that no entry keeps: a copy between
// surfaces (it can write the application surface itself), the texture filter, a shader and its uniforms, a texture
// stage and a matrix. In an executed frame's room draw the frame is not kept; in a pass outside the view each counts
// as a draw there, so the frame is not held (a held pass replays the kept calls under the state the pass leaves).
M0BH_OTHER(surfaceCopy, (Renderer* renderer, int32_t destSurfaceID, int32_t destX, int32_t destY, int32_t srcSurfaceID, int32_t srcX, int32_t srcY,
                         int32_t srcW, int32_t srcH, bool part),
           (renderer, destSurfaceID, destX, destY, srcSurfaceID, srcX, srcY, srcW, srcH, part))
M0BH_OTHER(gpuSetTexFilter, (Renderer* renderer, bool enable), (renderer, enable))
M0BH_OTHER(gpuSetShader, (Renderer* renderer, int32_t shaderIndex), (renderer, shaderIndex))
M0BH_OTHER(gpuResetShader, (Renderer* renderer), (renderer))
M0BH_OTHER(shaderSetUniformF, (Renderer* renderer, int32_t handle, int32_t count, float value1, float value2, float value3, float value4),
           (renderer, handle, count, value1, value2, value3, value4))
M0BH_OTHER(shaderSetUniformFArray, (Renderer* renderer, int32_t handle, float* values, uint32_t count), (renderer, handle, values, count))
M0BH_OTHER(shaderSetUniformI, (Renderer* renderer, int32_t handle, int32_t count, int32_t value1, int32_t value2, int32_t value3, int32_t value4),
           (renderer, handle, count, value1, value2, value3, value4))
M0BH_OTHER(textureSetStage, (Renderer* renderer, int32_t slot, uint32_t texID), (renderer, slot, texID))
M0BH_OTHER(setMatrix, (Renderer* renderer, int32_t matrixType, Matrix4f matrix), (renderer, matrixType, matrix))
#define M0BH_OTHER_PUT(o, name) \
    do { \
        if ((o)->name != nullptr) (o)->name = m0bhNo_##name; \
    } while (0)

// These entries in front of a table: the table as it stands is the one under them.
static M0B_CODE void m0bhPut(M0bh* k, RendererVtable* o) {
    k->inner = *o;
    o->drawSprite = m0bhSprite;
    o->drawSpritePart = m0bhPart;
    o->drawSpritePartColor = m0bhPartColor;
    o->drawSpritePos = m0bhPos;
    o->drawRectangle = m0bhRect;
    o->drawRectangleColor = m0bhRectColor;
    o->drawLine = m0bhLine;
    o->drawLineColor = m0bhLineColor;
    o->drawTriangle = m0bhTriangle;
    o->drawText = m0bhTextPlain;
    o->drawTextColor = m0bhTextColor;
    o->drawTextUI = m0bhTextUI;
    o->gpuSetBlendMode = m0bhBlendMode;
    o->gpuSetBlendModeExt = m0bhBlendExt;
    o->gpuSetBlendEnable = m0bhBlendEnable;
    o->gpuSetAlphaTestEnable = m0bhAlphaTest;
    o->gpuSetAlphaTestRef = m0bhAlphaRef;
    o->gpuSetColorWriteEnable = m0bhColorWrite;
    if (o->gpuSetFog != nullptr) o->gpuSetFog = m0bhFog;
    M0BH_OTHER_PUT(o, drawTriangleFan);
    M0BH_OTHER_PUT(o, drawLines);
    M0BH_OTHER_PUT(o, primitiveBegin);
    M0BH_OTHER_PUT(o, primitiveBeginTexture);
    M0BH_OTHER_PUT(o, drawVertexBuffer);
    M0BH_OTHER_PUT(o, drawTile);
    M0BH_OTHER_PUT(o, drawSpriteTiled);
    M0BH_OTHER_PUT(o, drawSurface);
    M0BH_OTHER_PUT(o, drawSurfaceColor);
    M0BH_OTHER_PUT(o, drawSurfaceTiled);
    M0BH_OTHER_PUT(o, drawTiledPart);
    M0BH_OTHER_PUT(o, surfaceCopy);
    M0BH_OTHER_PUT(o, gpuSetTexFilter);
    M0BH_OTHER_PUT(o, gpuSetShader);
    M0BH_OTHER_PUT(o, gpuResetShader);
    M0BH_OTHER_PUT(o, shaderSetUniformF);
    M0BH_OTHER_PUT(o, shaderSetUniformFArray);
    M0BH_OTHER_PUT(o, shaderSetUniformI);
    M0BH_OTHER_PUT(o, textureSetStage);
    M0BH_OTHER_PUT(o, setMatrix);
    o->clearScreen = m0bhClear;
    o->beginView = m0bhBeginView;
    o->endView = m0bhEndView;
}

// These entries in front of the outer table as it stands (the adapter's entries, or the existing route's alone in a
// held pass whose interval has ended). RECORD: a frame whose draws are kept. HELD: a held pass.
static M0B_CODE void m0bhInstall(Renderer* renderer, RendererVtable* o, uint32_t mode, uint32_t epoch) {
    M0bh* k = &m0bh;
    if (!k->tried) {
        k->tried = true;
        k->ops = (M0bhOp*) malloc(M0BH_OPS * sizeof(M0bhOp));
        k->states = (M0bhState*) malloc(M0BH_STATES * sizeof(M0bhState));
        k->text = (char*) malloc(M0BH_TEXT);
        if (k->ops == nullptr || k->states == nullptr || k->text == nullptr) {
            free(k->ops);
            free(k->states);
            free(k->text);
            k->ops = nullptr;
            logInfo("m0bh: no memory for a frame's kept draws: no hold is honoured\n");
        }
    }
    k->mode = M0BH_OFF;
    k->depth = 0;
    if (k->ops == nullptr) {
        k->why = M0BH_NO_MEMORY;
        return;
    }
    if (mode == M0BH_HELD && k->frame == -1) return; // the kept frame is no frame's (m0bhForget): nothing is drawn again
    if (mode == M0BH_RECORD) {
        k->opCount = k->stateCount = k->textUsed = 0;
        k->draws = k->clears = k->views = 0;
        k->why = M0BH_OK;
        k->drew = false;
        k->set = k->drewFirst = 0;
        k->epoch = epoch;
        k->frame = renderer->runner->frameCount;
        k->shader0 = renderer->currentShader;
        k->filter0 = renderer->texFilter;
        k->world0 = renderer->gmlMatrices[MATRIX_WORLD];
        k->readable = o->gpuGetBlendMode != nullptr && o->gpuGetBlendFactors != nullptr && o->gpuGetBlendEnable != nullptr &&
                      o->gpuGetAlphaTestEnable != nullptr && o->gpuGetColorWriteEnable != nullptr;
        if (k->readable) {
            k->blendMode0 = o->gpuGetBlendMode(renderer);
            k->factors0 = o->gpuGetBlendFactors(renderer);
            k->blendOn0 = o->gpuGetBlendEnable(renderer);
            k->alphaTest0 = o->gpuGetAlphaTestEnable(renderer);
            o->gpuGetColorWriteEnable(renderer, &k->write0[0], &k->write0[1], &k->write0[2], &k->write0[3]);
        }
    } else {
        k->swallowed = k->heldClears = 0;
        k->copy.pass = m0bhHold.passes + 1u;
        k->copy.skipped = 0;
    }
    m0bhPut(k, o);
    k->renderer = renderer;
    k->mode = (uint8_t) mode;
}

// The end of an executed frame's room draw: whether its draws are kept. `calls`: the calls the adapter was asked
// about in the frame (its draws and its clear), which are the kept ones when no other entry drew.
static M0B_CODE void m0bhClose(M0b* m, Renderer* renderer, uint32_t calls) {
    M0bh* k = &m0bh;
    if (k->mode != M0BH_RECORD) return;
    k->mode = M0BH_OFF;
    if (k->why == M0BH_OK && k->views != 1) k->why = M0BH_NO_VIEW;
    if (k->why == M0BH_OK && k->clears != 1) k->why = M0BH_NO_CLEAR;
    if (k->why == M0BH_OK && calls != k->draws + k->clears) k->why = M0BH_NO_ENTRY;
    if (k->why == M0BH_OK && (k->set & k->drewFirst) != 0) {
        uint32_t same = 0;
        const RendererVtable* v = &k->inner;
        if (k->readable && renderer != nullptr) {
            BlendFactors factors = v->gpuGetBlendFactors(renderer);
            bool write[4];
            v->gpuGetColorWriteEnable(renderer, &write[0], &write[1], &write[2], &write[3]);
            if (v->gpuGetBlendMode(renderer) == k->blendMode0 && memcmp(&factors, &k->factors0, sizeof(factors)) == 0) same |= M0BH_G_BLEND;
            if (v->gpuGetBlendEnable(renderer) == k->blendOn0) same |= M0BH_G_BLEND_ENABLE;
            if (v->gpuGetAlphaTestEnable(renderer) == k->alphaTest0) same |= M0BH_G_ALPHA_TEST;
            if (memcmp(write, k->write0, sizeof(write)) == 0) same |= M0BH_G_COLOR_WRITE;
        }
        if (m0bRuleKeepState(k->set, k->drewFirst, same) != 0) k->why = M0BH_NO_STATE;
    }
    if (k->why == M0BH_OK) {
        k->keptFrames++;
        return;
    }
    k->notKept[k->why]++;
    if ((k->said >> k->why & 1u) == 0) {
        k->said |= 1u << k->why;
        logInfo("m0bh: room %d group %d frame %u: the frame's draws are not kept (%s; %u calls, %u kept draws, %u clears, %u views, state "
                "set %02x before-set %02x): a hold at such a frame's end ends the interval\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, m0bhWhys[k->why], (unsigned) calls, (unsigned) k->draws,
                (unsigned) k->clears, (unsigned) k->views, (unsigned) k->set, (unsigned) k->drewFirst);
    }
}

// An interval's counts, and the next one's start.
static M0B_CODE void m0bhReport(const M0b* m) {
    M0bh* k = &m0bh;
    m0baReport(m);
    if (m0bhOn == 0 || (k->keptFrames == 0 && k->holds == 0 && k->refused == 0)) return;
    if (k->made != 0)
        logInfo("m0bh: room %d group %d: %u of the holds not honoured were refused by the live check (an instance made in the held Step)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) k->made);
    if (k->skippedHeld != 0)
        logInfo("m0bh: room %d group %d: %u held passes were not shown (frame skip: a hold's first pass is decided before it engages)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) k->skippedHeld);
    uint32_t unkept = 0;
    for (uint32_t w = 1; M0BH_WHYS > w; w++) unkept += k->notKept[w];
    logInfo("m0bh: room %d group %d: %u holds (%u held passes, the longest %u; %u dropped), %u asked and not honoured; the game's clock moved "
            "on by %llu ms; frames kept %u, not kept %u (room %u, entry %u, surface %u, view %u, clear %u, shader %u, filter %u, matrix %u, "
            "state %u, linger %u)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) k->holds, (unsigned) k->heldPasses, (unsigned) k->longest,
            (unsigned) k->dropped, (unsigned) k->refused, (unsigned long long) (k->shifted / 1000000u), (unsigned) k->keptFrames, (unsigned) unkept,
            (unsigned) k->notKept[M0BH_NO_ROOM], (unsigned) k->notKept[M0BH_NO_ENTRY], (unsigned) k->notKept[M0BH_NO_SURFACE],
            (unsigned) k->notKept[M0BH_NO_VIEW], (unsigned) k->notKept[M0BH_NO_CLEAR], (unsigned) k->notKept[M0BH_NO_SHADER],
            (unsigned) k->notKept[M0BH_NO_FILTER], (unsigned) k->notKept[M0BH_NO_MATRIX], (unsigned) k->notKept[M0BH_NO_STATE],
            (unsigned) k->notKept[M0BH_NO_LINGER]);
    uint32_t merged = CtrM0b_keysMerged();
    if (merged != 0)
        logInfo("m0bh: room %d group %d: %u key takes in the run found the owed queue full and went with the take before (a fault: "
                "their edges reached no Step of their own), by the interval's report (game frame %d; M0B_KEYS_MERGED)\n", (int) m->battle.room,
                (int) m->battle.group, (unsigned) merged, (int) m0bGameFrame());
    k->keptFrames = k->said = 0;
    memset(k->notKept, 0, sizeof(k->notKept));
    k->holds = k->heldPasses = k->longest = k->dropped = k->refused = k->made = 0;
    k->skippedHeld = 0;
    k->shifted = 0;
}

// The kept frame is no frame's: a new admission's frames count from zero again, and none of them was recorded yet.
static M0B_CODE void m0bhForget(void) {
    m0bh.frame = -1;
}

#ifdef CTRPORT_DRAWPATH
// Set only after the Step was suppressed. The submission of this GPU frame
// consumes the guard, even if the adapter or the presenter never ran.
extern void CtrDrawpath_guardHeldPass(void) __attribute__((weak));
static M0b* m0bhDisplay;
static bool m0bhRejected, m0bhDrawComplete, m0bhDisplaySkipped;
static int32_t m0bhDisplayFrame;

static M0B_CODE void m0bhRejectDisplay(M0b* m, uint32_t draw, const char* why) {
    if (m0bhDisplay == nullptr || m0bhDisplay != m || m0bhRejected) return;
    m0bhRejected = true;
    char detail[160];
    snprintf(detail, sizeof(detail), "draw %u: %s", (unsigned) draw, why);
    m0baFell(m, M0BA_F_DISCARDED, m0bhDisplayFrame, false, detail);
    logInfo("m0bh: game frame %d epoch %u: discard held pass at %s\n",
            (int) m0bhDisplayFrame, (unsigned) m->epoch, detail);
}
#endif

// A hold that is in force ends from outside the composer (the interval ends, the battle is left): the Step that
// comes is the held one, with its input and its clock, and the interval is over.
static M0B_CODE void m0bhDrop(M0b* m, const char* why) {
    if (m0bhHold.held == 0) return;
#ifdef CTRPORT_DRAWPATH
    m0bhRejectDisplay(m, m->sequence, why);
#endif
    m0bRuleHoldNext(&m0bhHold, false);
    m0bhWaits = false;
    m0bhPresent = M0BH_SHOWS_GAME;
    m0bh.dropped++;
    m0bEndInterval(m, why);
    logInfo("m0bh: room %d group %d frame %u: the hold is dropped after %u held passes (%s): the existing route takes over (game frame %d; M0B_HOLD_DROPPED)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) m0bhHold.passes, why, (int) m0bGameFrame());
    m0baHandover(m, why);
}

#ifdef CTRPORT_DRAWPATH
// The display queue calls this once at submission of a guarded pass. A lost
// final packet or an incomplete pair cannot authorize a screen transfer.
bool CtrM0b_publishHeldPass(bool panelsReady);
M0B_CODE bool CtrM0b_publishHeldPass(bool panelsReady) {
    M0b* m = m0bhDisplay;
    if (m == nullptr) return false;
    if (!m0bhDrawComplete || (!panelsReady && !m0bhDisplaySkipped) || m0bhRejected) {
        const char* why = !m0bhDrawComplete ? "the held draw did not finish" : "the path did not present both panels";
        m0bhRejectDisplay(m, m->sequence, why);
        if (m0bhDrawComplete && m->admitted) {
            // Draw end already counted the elapsed pass. Resume the held Step
            // with its queued input, without advancing the pass count again.
            m0bhHold.held = 0;
            m0bhHold.resume = 1;
            m0bhPresent = M0BH_SHOWS_GAME;
            m0bh.dropped++;
            m0bEndInterval(m, why);
            m0baHandover(m, why);
        } else if (m0bhHold.held != 0) m0bhDrop(m, why);
    } else if (!m0bhDisplaySkipped) {
        m0bh.heldPasses++;
    }
    m0bhDisplay = nullptr;
    return !m0bhRejected && !m0bhDisplaySkipped;
}

// A held pass the display queue never answered: its guard reached another GPU frame's end and was dropped there, the
// pass published as any frame, unchecked (ctr_gpu_queue.c, DP_HELD_GUARD_STALE; CtrM0b_publishHeldPass is not called).
// The next Step's link (CtrM0b_step, before anything of that Step can refuse a draw) finds the display still set: it
// is cleared (a later refusal must not discard a frame that is over), counted with the held passes, said, and a hold
// in force ends, as on the queue's other unexpected answers.
static M0B_CODE void m0bhUnanswered(void) {
    M0b* m = m0bhDisplay;
    if (m == nullptr) return;
    m0bhDisplay = nullptr;
    m0bh.heldPasses++;
    m0bh.unanswered++;
    logInfo("m0bh: room %d group %d: the held pass of game frame %d was published without the display queue's answer (%u so far); "
            "a hold in force ends (game frame %d; M0B_HOLD_UNANSWERED)\n", (int) m->battle.room, (int) m->battle.group,
            (int) m0bhDisplayFrame, (unsigned) m0bh.unanswered, (int) m0bGameFrame());
    m0bhDrop(m, "the display queue did not answer a held pass");
}
#endif

// The damage writer's object index in this data file, by its name (-1: none), looked up once per data file, as the
// port's probe module finds it for damage_number_gone (compose_port_probes.c, dmgWriter).
static M0B_CODE int32_t m0bhWriterObject(const Runner* runner) {
    static const DataWin* cachedFor;
    static int32_t cached;
    const DataWin* data = runner->dataWin;
    if (data != cachedFor) {
        cached = -1;
        for (uint32_t i = 0; data->objt.count > i; i++) {
            const char* name = data->objt.objects[i].name;
            if (name != nullptr && strcmp(name, "obj_dmgwriter") == 0) {
                cached = (int32_t) i;
                break;
            }
        }
        cachedFor = data;
    }
    return cached;
}

// The writer's own variables the copy reads, by their one self entry in the data (m0bRuleScoped's rule, as a VAR probe
// finds its variable), looked up once per data file; -1: none, -2: more than one. Their rows are the run's table's
// (m0bKnow, at its first Step), so the first hold that takes a copy reads no row; with no table, every row.
enum { M0BH_W_APPARENT, M0BH_W_ACTUAL, M0BH_W_DMG, M0BH_W_NEGATIVE, M0BH_W_SPECIAL, M0BH_W_VARS };
static const char* const m0bhWriterNames[M0BH_W_VARS] = { "apparenthp", "actualhp", "dmg", "negative", "special" };
static M0B_CODE const int32_t* m0bhWriterVars(const Runner* runner) {
    static const DataWin* cachedFor;
    static int32_t ids[M0BH_W_VARS];
    const DataWin* dw = runner->dataWin;
    if (dw == cachedFor) return ids;
    M0bVarRows rows = m0bVarRows(dw);
    for (uint32_t n = 0; M0BH_W_VARS > n; n++) {
        int32_t found = -1, made = -1;
        uint32_t entries = 0;
        bool named = false;
        const M0bVarKnown* known = m0bState != nullptr ? m0bRuleVarAt(m0bState->known, m0bState->knownCount, m0bhWriterNames[n]) : nullptr;
        if (known != nullptr) {
            entries = known->entries[1]; // the instance scope's
            found = known->found[1];
            named = known->named != 0;
        } else {
            named = m0bRuleVarFind(&rows, m0bhWriterNames[n], INSTANCE_SELF, &entries, &found);
        }
        if (!named) {
            ptrdiff_t at = shgeti(runner->vmContext->varNameMap, (char*) m0bhWriterNames[n]);
            if (at >= 0) made = runner->vmContext->varNameMap[at].value;
        }
        ids[n] = m0bRuleScoped(entries, found, named, made);
    }
    cachedFor = dw;
    return ids;
}

// The port's copy of the damage number over a hold that engages while one shows (a PRESENTATION probe the game has
// not met, m0bhWriterLive): each live writer's state, which m0bRuleWriterCopy must find still, and its frames left
// (alarm[2], set by the fight when the hit lands). Fills k->copy and *left (the most frames any writer has left);
// nullptr when the copy is made, else why not. With no writer showing the copy is empty and the hold is the one it was.
static M0B_CODE const char* m0bhCopyTake(M0bh* k, const Runner* runner, uint32_t* left) {
    static const char* const whys[M0B_COPY_WHYS] = {
        nullptr,
        "a damage number shows that moves (its bounce, or a path)",
        "a damage number shows whose bar still drains",
        "a damage number shows the random text (special), which its Draw picks with the game's RNG",
        "a damage number shows that has no end set (alarm[2])",
    };
    memset(&k->copy, 0, sizeof(k->copy));
    *left = 0;
    if (!m0bhWriterLive) return nullptr;
    int32_t o = m0bhWriterObject(runner);
    if (0 > o || runner->instancesByExactObject == nullptr) return "a PRESENTATION probe is unmet but the data has no damage writer";
    const int32_t* var = m0bhWriterVars(runner);
    for (uint32_t n = 0; M0BH_W_VARS > n; n++) {
        if (0 > var[n]) return "a damage number shows whose variables are not each one self entry in the data";
    }
    Instance** bucket = runner->instancesByExactObject[o];
    for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
        Instance* in = bucket[j];
        if (!m0bLive(in)) continue;
        if (k->copy.count >= M0BH_COPIES) return "more damage numbers show than the copy keeps";
        double val[M0BH_W_VARS];
        for (uint32_t n = 0; M0BH_W_VARS > n; n++) {
            RValue v = Instance_getSelfVar(in, var[n]);
            if (m0bClass(&v) != M0B_V_NUMBER) return "a damage number shows with a variable that is not a number";
            val[n] = (double) RValue_toReal(v);
        }
        M0bWriter w = { in->hspeed, in->vspeed, in->gravity, in->friction, in->y, in->ystart, in->pathIndex, in->alarm[2],
                        val[M0BH_W_APPARENT], val[M0BH_W_ACTUAL], val[M0BH_W_DMG], val[M0BH_W_NEGATIVE] != 0.0, val[M0BH_W_SPECIAL] != 0.0 };
        uint32_t why = m0bRuleWriterCopy(&w, GML_MATH_EPSILON);
        if (why != M0B_COPY_OK) return whys[why < M0B_COPY_WHYS ? why : M0B_COPY_MOVES];
        k->copy.inst[k->copy.count] = in;
        k->copy.left[k->copy.count] = (uint32_t) w.end;
        if ((uint32_t) w.end > *left) *left = (uint32_t) w.end;
        k->copy.count++;
    }
    if (k->copy.count == 0) return "a PRESENTATION probe is unmet but no damage writer is live";
    return nullptr;
}

// The live check ("An attack's start", above): an instance the Step a hold would hold made, alive now, of an object
// that may hurt the SOUL in this interval (of any object with compose_m0b_holdmade = 2); nullptr: none. `spared`,
// `first`: how many of those it passed are of objects the composer knows cannot, and the first of them.
static const char m0bhMadeWhy[] = "the held Step made an instance (the live check: an attack's first frame is never held)";
static M0B_CODE const Instance* m0bhMadeInStep(const M0b* m, const Runner* runner, uint32_t* spared, const Instance** first) {
    *spared = 0;
    *first = nullptr;
    for (ptrdiff_t j = arrlen(runner->instances) - 1; j >= 0; j--) {
        const Instance* i = runner->instances[j];
        if (!m0bRuleMadeInStep(i->instanceId, m0bh.stepMark, m0bLive(i), true)) continue;
        bool counts = m0bhMadeTest == 2 || Compose_isHazard(m->admission.interval, m0bRuleSiteOf(i->siteObject, (uint32_t) i->objectIndex));
        if (m0bRuleMadeInStep(i->instanceId, m0bh.stepMark, true, counts)) return i;
        if ((*spared)++ == 0) *first = i;
    }
    return nullptr;
}
static M0B_CODE const char* m0bhObjectName(const Runner* runner, const Instance* inst) {
    const DataWin* dw = runner->dataWin;
    uint32_t o = (uint32_t) inst->objectIndex;
    return o < dw->objt.count && dw->objt.objects[o].name != nullptr ? dw->objt.objects[o].name : "?";
}

// The adapter owns target acquisition: the draw path's frame (CtrM0b_pathPassReady) is the one readiness, for the
// stand-in and for a room's kept Bs (an entry's room scene) alike: the door draws both, and its frame's room and
// group are the kept Bs's own (the legacy route's armed bit has no writer).
extern bool CtrM0b_pathPassReady(const Runner* runner, int32_t group) __attribute__((weak));
static M0B_CODE const char* m0bhPassRefusal(M0b* m, Runner* runner) {
    if (m == nullptr || !m->admitted || runner == nullptr || runner->currentRoomIndex != m->battle.room)
        return "this room has no current admission";
    Bs* bs;
    Runner* at;
    if (!m0bEndFor(m, &bs, &at) || at != runner || bsGroup10(runner) != m->battle.group ||
        m0bRuleBattleChange(&m->battle, &(M0bBattle) { bs, bs->room, bs->group, bs->layout, m0bSplitGen(bs) }, bs->frames,
                            m->touch, m0bTouch()) != M0B_BATTLE_SAME)
        return "the battle's admission changed";
    if (bs == m0bPlain && m0bMode == M0B_PROBES && m->battle.layout == CTR_BATTLE_LAYOUT_ORIGINAL) return nullptr;
    if (m->battle.layout != CTR_BATTLE_LAYOUT_A || bsLayoutE() != CTR_BATTLE_LAYOUT_A) return "the Split is gone";
#ifdef CTRPORT_DRAWPATH
    if (m0bMode == M0B_PLACED && m0bBackendAsked == 2 && CtrDrawpath_guardHeldPass == nullptr)
        return "the draw path cannot discard a refused held pass";
#endif
    if (CtrM0b_pathPassReady == nullptr) return "the draw path has no target readiness provider";
    return CtrM0b_pathPassReady(runner, m->battle.group) ? nullptr : "the draw path targets are unavailable";
}

// Why a hold that is asked at an executed frame's end is not honoured; nullptr: it is.
static M0B_CODE const char* m0bhCannot(M0b* m, Runner* runner) {
    const M0bh* k = &m0bh;
    if (m0bhOn == 0) return "compose_m0b_hold is off";
    if (!m->admitted) return "the interval has ended";
    if (!m0bRuleHoldMode((uint32_t) m0bMode, M0B_PLACED, M0B_PROBES)) return "this mode honours no hold";
    if (m->presses != 0) return "the scene has a PRESS probe: its hold is decided inside the Step, which this stage does not leave";
    if (!m0bhPreparingInput || m0bhInStep || runner == nullptr) return "the hold was not decided before the pass took input";
    if (runner->pendingRoom != -1) return "a room change is pending";
    const char* refusal = m0bhPassRefusal(m, runner);
    if (refusal != nullptr) return refusal;
    // Each queued hardware take reaches one Step (Compose_keptKeys): one hold's takes are fewer than the queue
    // holds, two holds' could be more, so a hold waits until the last one's have all reached the game.
    if (CtrM0b_keysOwed()) return "key edges a hold took are still owed to the game";
    // Draw events outside the view (Pre, Post, the GUI ones): their draws are not the room draw's and are not kept,
    // and a held pass runs none of them. The frame's three passes were watched (m0bhWatch): a frame where game
    // code drew in one is not held, and neither is one with a pass that went unwatched.
    uint32_t outside = m0bRuleHoldOutside(k->watched, k->outside);
    if (outside == 1u) return "a pass outside the view was not watched in the frame";
    if (outside != 0) return "a Draw event outside the view drew in the frame";
    if (m0baUnarmed(m)) return m0baWhy;
    if (k->ops == nullptr || k->epoch != m->epoch || k->frame != runner->frameCount) return "the frame's draws were not recorded";
    if (k->why != M0BH_OK) return m0bhWhys[k->why];
    if (m0bhMadeTest == 1) return m0bhMadeWhy;
    uint32_t spared;
    const Instance* first;
    const Instance* made = m0bhMadeInStep(m, runner, &spared, &first);
    if (made != nullptr) {
        logInfo("m0bh: game frame %d: instance %u of %s was made in the Step the hold would hold (the next id at its link %u)\n",
                (int) runner->frameCount, (unsigned) made->instanceId, m0bhObjectName(runner, made), (unsigned) m0bh.stepMark);
        return m0bhMadeWhy;
    }
    if (spared != 0)
        logInfo("m0bh: game frame %d: %u instances made in the Step the hold would hold cannot hurt the SOUL (the composer's answer; the "
                "first: instance %u of %s): they refuse no hold\n",
                (int) runner->frameCount, (unsigned) spared, (unsigned) first->instanceId, m0bhObjectName(runner, first));
    return nullptr;
}

// Compose_endFrame said a hold at an executed frame's end. True: it is in force from this pass on.
static M0B_CODE bool m0bhEngage(M0b* m, Runner* runner, const ComposeLatch* next) {
    M0bh* k = &m0bh;
    const char* no = m0bhCannot(m, runner);
    uint32_t left = 0;
    if (no == nullptr) no = m0bhCopyTake(k, runner, &left);
    if (no != nullptr) {
        k->refused++;
        if (no == m0bhMadeWhy) k->made++;
        logInfo("m0b: room %d group %d frame %u: a hold is asked; not honoured (%s), %s (game frame %d; M0B_HOLD_HANDOVER)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, no,
                m0bMode == M0B_PROBES ? "the arm goes on" : "the existing route takes over", (int) m0bGameFrame());
        if (m0bMode != M0B_PROBES) m0baHandover(m, no);
        return false;
    }
    if (k->copy.count != 0) {
        m0bhPresent = M0BH_SHOWS_COPY;
        m0bhPresentLeft = left;
        m0bhPresentValue = 0.0f;
        logInfo("m0bh: room %d group %d frame %u: the hold copies %u damage numbers (the first instance %u, %u frames left at the most)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) k->copy.count,
                (unsigned) k->copy.inst[0]->instanceId, (unsigned) left);
    }
    m0bRuleHoldEngage(&m0bhHold, runner->deltaTime);
    m0bhPauseLeft = m0bhPause;
    k->holds++;
    logInfo("m0bh: room %d group %d frame %u (game frame %d): hold %u engages (phase %u t %u, latch flags %02x); %u calls kept (%u draws); "
            "the game's clock at the last Step %llu ms\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (int) runner->frameCount, (unsigned) next->hold,
            (unsigned) next->phase, (unsigned) next->t, (unsigned) next->flags, (unsigned) k->opCount, (unsigned) k->draws,
            (unsigned long long) (m0bhClock / 1000000u));
    return true;
}

// A held frame's end, at the end of its draw: the samples as they are now (no game code has run since the hold
// engaged; the port's own probes are read again) and the composer's word for the pass that comes.
static M0B_CODE void m0bhNext(M0b* m) {
    M0bh* k = &m0bh;
    Bs* bs;
    Runner* runner;
    bool stands = m0bEndFor(m, &bs, &runner);
    m0bhWaits = false;
    bool arm = m0bMode == M0B_PROBES; // its frame is made at the room draw's start and drawn by the existing route
    if (!stands || !m->admitted || !(arm ? m0bhMade : m->composed)) {
        m0bhDrop(m, "the held frame was not composed");
        return;
    }
    // A held pass frame skip left unshown: a pass's skip is set before its beginFrame, ahead of its Step link, so
    // only a hold's first pass can be (CtrM0b_inputKept is not yet true for it).
    bool skipped = runner->renderer != nullptr && CtrRenderer_frameSkipped(runner->renderer);
    if (skipped) k->skippedHeld++;
    uint32_t kept = k->draws - k->copy.skipped + k->heldClears; // a gone writer's draws were left out (m0bhCopyGone)
    if (!arm && m->sequence != kept) {
        logInfo("m0bh: room %d group %d frame %u: the held frame drew %u calls and %u are kept (%u of the runner's own left for them)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) m->sequence, (unsigned) kept,
                (unsigned) k->swallowed);
        m0bhDrop(m, "the held frame's draws are not the kept ones");
        return;
    }
    m0bSample(m, bs, runner, true);
    // compose_m0b_hold = 2, a proof aid: the state hash at each held pass's end too (main takes none on a held pass).
    // Its lines repeat the engaging Step's while nothing of the game's state moves: frame number, alarms, variables.
    if (m0bhOn == 2) __real_Utsw_stateHashEndFrame(runner);
    ComposeLatch next;
    uint32_t hold = CtrM0b_phaseLateEnd(&m->frame, &m->probes, &next);
    m->latch = next;
    m0bRuleHoldNext(&m0bhHold, hold == COMPOSE_END_HOLD);
#ifdef CTRPORT_DRAWPATH
    if (m0bhDisplay == m) m0bhDrawComplete = true;
    else
#endif
    if (!skipped) k->heldPasses++;
    if (hold == COMPOSE_END_HOLD) return;
    // the game runs again from the engaging frame's state: the copy's value is kept until its own read gives it
    if (m0bhPresent == M0BH_SHOWS_COPY) m0bhPresent = M0BH_SHOWS_KEPT;
    if (m0bhHold.passes > k->longest) k->longest = m0bhHold.passes;
    logInfo("m0bh: room %d group %d frame %u (game frame %d): the hold ends after %u held passes (phase %u t %u, latch flags %02x, overrun "
            "%04x); %u of the runner's own calls a pass were left for the kept ones\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (int) runner->frameCount, (unsigned) m0bhHold.passes,
            (unsigned) next.phase, (unsigned) next.t, (unsigned) next.flags, (unsigned) next.overrun, (unsigned) k->swallowed);
}

// compose_m0b_menutest, a proof aid: the keys a Step is about to see (held, newly pressed, let go), for the frames
// around the one a test opens the port's menu at. A run with the menu and one without log the same lines when the
// menu passes no key of its own to the game.
static M0B_CODE void m0bhSayKeys(Runner* runner) {
    const RunnerKeyboardState* kb = runner->keyboard;
    int at = (int) runner->frameCount - (int) m0bhMenuTest;
    if (kb == nullptr || -1 > at || at > 6) return;
    char text[160];
    size_t n = 0;
    text[0] = '\0';
    for (int32_t key = 0; GML_KEY_COUNT > key && sizeof(text) - 24 > n; key++) {
        if (!kb->keyDown[key] && !kb->keyPressed[key] && !kb->keyReleased[key]) continue;
        n += (size_t) snprintf(text + n, sizeof(text) - n, " %d:%s%s%s", (int) key, kb->keyDown[key] ? "d" : "", kb->keyPressed[key] ? "p" : "",
                               kb->keyReleased[key] ? "r" : "");
    }
    logInfo("m0bh: game frame %d: the keys at the Step's link (d held, p pressed, r let go):%s\n", (int) runner->frameCount, n != 0 ? text : " none");
}
M0B_CODE bool CtrM0b_menuFreeze(void) {
    return m0bhMenuTest != 0;
}

// compose_m0b_clock, a proof aid: what the game's clock reads at the link of every 30th Step, with holds honoured or not.
static M0B_CODE bool m0bhSayClock(Runner* runner) {
    if (m0bhMenuTest != 0) m0bhSayKeys(runner);
    if (m0bhClockLog == 0 || runner->frameCount % 30 != 0) return true;
    uint64_t clock = nowNanos() - runner->gameStartTime;
    logInfo("m0bh: game frame %d: the game's clock is %llu.%03u ms at the Step's link\n", (int) runner->frameCount,
            (unsigned long long) (clock / 1000000u), (unsigned) (clock / 1000u % 1000u));
    return true;
}

// A held pass's Draw events on again: at the pass's GUI link, the last of its draw, and at the next Step link for a
// pass whose draw never came that far.
static M0B_CODE void m0bhDrawBack(Runner* runner) {
    if (!m0bhDrawOff) return;
    m0bhDrawOff = false;
    runner->drawEnabled = m0bhDrawWas;
}

// The Step's link of a pass (CtrM0b_step): whether the Step runs. A pass that is not held has had its frame's end
// decided just before (m0bEnd), and a hold that engaged there holds this pass.
// compose_m0b_sounds = 1 traces music during holds: every sound the game starts is
// logged with its game frame, whether a hold is in force, and the position of each looped sound still playing then.
// Runs with holds and without show where each sound starts against the music: a hold keeps the game's frames, not
// the music's. The audio system's table is a copy with playSound in front, put in at a Step link; nothing else changes.
static uint8_t m0bhSounds;
static AudioSystemVtable m0bhSoundTable;
static AudioSystemVtable* m0bhSoundWas;
static const Runner* m0bhSoundRunner;
#define M0BH_LOOPS 8
static int32_t m0bhLoops[M0BH_LOOPS]; // instances of looped sounds started since the table went in; 0: none
static M0B_CODE int32_t m0bhPlaySound(AudioSystem* audio, int32_t soundIndex, int32_t priority, bool loop) {
    int32_t id = m0bhSoundWas->playSound(audio, soundIndex, priority, loop);
    const Runner* runner = m0bhSoundRunner;
    const Sond* sond = &runner->dataWin->sond;
    const char* name = soundIndex >= 0 && (uint32_t) soundIndex < sond->count && sond->sounds[soundIndex].name != nullptr
                       ? sond->sounds[soundIndex].name : "?";
    char line[320];
    int n = snprintf(line, sizeof(line), "m0bh: sound at game frame %d%s: %d %s%s, instance %d; loops:", (int) runner->frameCount,
                     m0bRuleHoldInputKept(&m0bhHold) ? " (held)" : "", (int) soundIndex, name, loop ? " looped" : "", (int) id);
    for (uint32_t j = 0; M0BH_LOOPS > j; j++) {
        if (m0bhLoops[j] == 0) continue;
        if (m0bhLoops[j] == id || !m0bhSoundWas->isPlaying(audio, m0bhLoops[j])) {
            m0bhLoops[j] = 0;
            continue;
        }
        if ((int) sizeof(line) - 40 > n)
            n += snprintf(line + n, sizeof(line) - (size_t) n, " %d at %.4f s", (int) m0bhLoops[j],
                          (double) m0bhSoundWas->getTrackPosition(audio, m0bhLoops[j]));
    }
    logInfo("%s\n", line);
    for (uint32_t j = 0; loop && id > 0 && M0BH_LOOPS > j; j++) {
        if (m0bhLoops[j] != 0) continue;
        m0bhLoops[j] = id;
        break;
    }
    return id;
}
// Put in once for an audio system. Other layers wrap the table after this one (the audio handles, the SFX worker),
// keeping it as their inner table: a second copy here would take theirs as its inner, and each would call the other.
static const AudioSystem* m0bhSoundAudio;
static M0B_CODE void m0bhSoundsOn(const Runner* runner) {
    AudioSystem* audio = runner->audioSystem;
    m0bhSoundRunner = runner;
    if (audio == nullptr || audio->vtable == nullptr || audio == m0bhSoundAudio) return;
    m0bhSoundAudio = audio;
    m0bhSoundWas = audio->vtable;
    m0bhSoundTable = *audio->vtable;
    m0bhSoundTable.playSound = m0bhPlaySound;
    audio->vtable = &m0bhSoundTable;
    logInfo("m0bh: every sound start is logged (compose_m0b_sounds)\n");
}

static M0B_CODE void m0bEnd(void);
bool CtrBench_pickerOpen(void);
M0B_CODE void CtrM0b_beforeInput(Runner* runner) {
    M0b* m = m0bState;
    if (m == nullptr || runner == nullptr || (!m0bhHold.held && (m0bhOn == 0 || !m->pendingEnd))) return;
    if (CtrBench_pickerOpen()) return; // the input wrapper yields an existing hold to the picker
    if (m0bhHold.held != 0) {
        const char* refusal = m0bhPassRefusal(m, runner);
        if (refusal != nullptr) m0bhDrop(m, refusal);
        else if (m0bhWaits) m0bhDrop(m, "a held pass was not drawn");
    } else if (runner == m0bRunner && m->admitted && m->presses == 0) {
        m0bhPreparingInput = true;
        m0bEnd();
        m0bhPreparingInput = false;
    }
}

static M0B_CODE bool m0bhStep(Runner* runner) {
    // The frame before this pass has had its end decided (m0bEnd, just before): its passes' counts are over, and a
    // pass that is not watched leaves none. (A PRESS scene's end is decided inside the Step and honours no hold in
    // this stage; the stage that does keeps these until then.)
    m0bhDrawBack(runner);
    m0bhPass = 0;
    m0bh.watched = 0;
    m0bh.outside = 0;
    m0bh.stepMark = runner->nextInstanceId; // the live check's mark: the Step that may run next makes ids from here
    if (m0bhSounds != 0) m0bhSoundsOn(runner);
    if (m0bhOn == 0 && !m0bhHold.held && !m0bhHold.resume) return m0bhSayClock(runner);
    const char* refusal = m0bhPassRefusal(m0bState, runner);
    bool resumed = m0bhHold.resume != 0 && m0bhHold.held == 0;
    // compose_m0b_layoutat = P, a proof aid for the hold's known path (needs the settings layer's pending star): the
    // two calls the Options menu's Battles row makes when Original is chosen, once, at the link after a hold's P-th
    // held pass, as if the menu had closed just before this pass. The hold is then dropped; the log says where and why.
    if (m0bhLayoutAt != 0 && !m0bhLayoutDone && m0bhHold.held != 0 && m0bhHold.passes == m0bhLayoutAt) {
        m0bhLayoutDone = true;
        logInfo("m0bh: game frame %d: after %u held passes the layout is set to Original as the Options menu sets it (compose_m0b_layoutat)\n",
                (int) runner->frameCount, (unsigned) m0bhHold.passes);
        CtrBattlesplit_setSetting(CTR_BATTLE_LAYOUT_ORIGINAL);
        CtrLayout_pick18(runner->renderer);
    }
    uint64_t start = runner->gameStartTime;
    bool runs = m0bRuleHoldStep(&m0bhHold, &start, &runner->deltaTime);
    // What the pass's draw outside the view needs: the three links test this byte and nothing else.
    bool admitted = refusal == nullptr;
    m0bhPass = (uint8_t) m0bRuleHoldPassNeeds(!runs, m0bhOn != 0, m0bhWatchSaid, admitted && m0bState->battle.layout == CTR_BATTLE_LAYOUT_A,
                                              m0bMode == M0B_PROBES, admitted);
    if (!runs) { // a held pass runs no Draw event (and no instance draws itself)
        m0bhWaits = true;
#ifdef CTRPORT_DRAWPATH
        if (m0bMode == M0B_PLACED && m0bBackendAsked == 2) {
            m0bhDisplay = m0bState;
            m0bhDisplayFrame = runner->frameCount;
            m0bhDisplaySkipped = CtrRenderer_frameSkipped(runner->renderer);
            m0bhRejected = m0bhDrawComplete = false;
            CtrDrawpath_guardHeldPass();
        }
#endif
        if (refusal != nullptr && m0bState != nullptr) m0bhDrop(m0bState, refusal);
        m0bhDrawOff = true;
        m0bhDrawWas = runner->drawEnabled;
        runner->drawEnabled = false;
        return false;
    }
    uint64_t now = nowNanos();
    if (resumed) {
        uint64_t moved = start - runner->gameStartTime;
        m0bh.shifted += moved;
        logInfo("m0bh: game frame %d: the Step after the hold runs %u held passes late; the game's clock was %llu.%03u ms at the Step before "
                "the hold and is %llu.%03u ms now (moved on by %llu.%03u ms, the held passes' time; delta time %.3f ms, the held Step's)\n",
                (int) runner->frameCount, (unsigned) m0bhHold.passes, (unsigned long long) (m0bhClock / 1000000u),
                (unsigned) (m0bhClock / 1000u % 1000u), (unsigned long long) ((now - start) / 1000000u), (unsigned) ((now - start) / 1000u % 1000u),
                (unsigned long long) (moved / 1000000u), (unsigned) (moved / 1000u % 1000u), runner->deltaTime / 1000.0);
        runner->gameStartTime = start;
    }
    m0bhClock = now - runner->gameStartTime;
    return m0bhSayClock(runner);
}

// The room draw's start, after the adapter's own (CtrM0b_views): these entries over whatever the frame has. A held
// pass runs no Draw event, so its kept draws are drawn whether its frame is the composer's or not: through the
// adapter's entries when it is, and through the existing route's own when the interval has ended, which ends the hold.
static M0B_CODE void m0bhViews(Bs* bs) {
    M0b* m = m0bState;
    // The composer made this frame: the adapter's entries draw it, or in the probes arm the existing route's.
    bool made = m != nullptr && (m0bMode == M0B_PROBES ? m0bhMade : m->live && m->composed);
    if (m0bhHold.heldPass != 0) {
        if (m != nullptr && m0bhHold.held != 0 && !made) m0bhDrop(m, "the held frame is not the composer's");
        // A recording a new admission forgot (m0bhForget) is drawn by no pass: its draws are another interval's.
        if (m0bh.frame != -1) m0bhInstall(bs->renderer, &bs->outer, M0BH_HELD, m != nullptr ? m->epoch : 0);
        return;
    }
    if (m0bhOn != 0 && made && m0bRuleHoldMode((uint32_t) m0bMode, M0B_PLACED, M0B_PROBES) && m0baArm(m))
        m0bhInstall(bs->renderer, &bs->outer, M0BH_RECORD, m->epoch);
}

// The room draw's end (CtrM0b_done): an executed frame's kept draws are closed, and a held frame's end is decided.
static M0B_CODE void m0bhDone(M0b* m) {
    M0bh* k = &m0bh;
    if (k->mode == M0BH_OFF) return;
    // The calls the adapter was asked about; the probes arm is asked about none, and its frame's calls are the kept
    // ones when no other entry drew (the entries that are not kept say so themselves in every mode).
    uint32_t calls = m0bMode == M0B_PROBES ? k->draws + k->clears : m->composed ? m->sequence : 0;
    if (k->mode == M0BH_RECORD) m0bhClose(m, k->renderer, calls);
    else if (m0bhHold.held != 0) m0bhNext(m);
    k->mode = M0BH_OFF;
    m0bhMade = false;
}

// What the loop does once a Step and its Draw are done waits for the pass that runs the Step: the keyboard's frame
// (the edges the held Step is to see stay), the state hash and a test's frame end. main.c calls each as it always
// did, and the calls come through these links (CMakeLists.txt, the CTRPORT_M0B block). The first runs on every
// pass of the loop; the other two only in a run that hashes its state or runs a test.
void __real_RunnerKeyboard_beginFrame(RunnerKeyboardState* kb);
void __wrap_RunnerKeyboard_beginFrame(RunnerKeyboardState* kb);
void __wrap_Utsw_stateHashEndFrame(Runner* runner);
void __real_CtrBench_endFrameTimed(double stepMs, double drawMs, bool skipped);
void __wrap_CtrBench_endFrameTimed(double stepMs, double drawMs, bool skipped);
M0B_CODE void __wrap_RunnerKeyboard_beginFrame(RunnerKeyboardState* kb) {
    if (__builtin_expect(m0bhHold.heldPass != 0, 0)) return;
    __real_RunnerKeyboard_beginFrame(kb);
}
M0B_CODE void __wrap_Utsw_stateHashEndFrame(Runner* runner) {
    if (m0bhHold.heldPass != 0) return;
    __real_Utsw_stateHashEndFrame(runner);
}
M0B_CODE void __wrap_CtrBench_endFrameTimed(double stepMs, double drawMs, bool skipped) {
    if (m0bhHold.heldPass != 0) return;
    __real_CtrBench_endFrameTimed(stepMs, drawMs, skipped);
}
// The start of every pass of the loop, and of every frame of a notice, right after its frame wait (z_inputlate.c, the
// beginFrame link): the one point a pass's time is measured at (m0bRuleHoldBegin).
M0B_CODE void CtrM0b_passBegun(void) {
    m0bRuleHoldBegin(&m0bhHold, nowNanos());
}

// The loop's questions (engine/src/z_composestep.h).
// The start of a pass whose input is kept (z_inputlate.c, the test's frame begin, which every pass of the loop
// calls once before it knows whether it is a paused one). True: compose_m0b_holdpause asks for a paused pass here.
M0B_CODE bool CtrM0b_heldTick(void) {
    if (m0bhHold.passes == 0 || m0bhHold.held == 0 || m0bhPauseLeft == 0) return false;
    if (m0bhPauseLeft == m0bhPause) logInfo("m0bh: a test pauses the loop for %u passes after held pass %u\n", (unsigned) m0bhPause,
                                            (unsigned) m0bhHold.passes);
    m0bhPauseLeft--;
    return true;
}
// The performance test's picker is up (z_inputlate.c, the test's frame begin): it owns the loop's passes (they are
// paused ones) and the player's input, so a hold in force is over, and the test's frame begin is the picker's from
// here on. A dev build's: a build for players has no row that opens the picker (CTRPORT_PUBLIC_MENU).
M0B_CODE bool CtrM0b_holdYields(bool open) {
    if (!open || m0bhHold.held == 0) return open;
    if (m0bState != nullptr) m0bhDrop(m0bState, "the performance test's picker is up");
    else m0bRuleHoldNext(&m0bhHold, false);
    return true;
}
M0B_CODE bool CtrM0b_inputKept(void) {
    return m0bRuleHoldInputKept(&m0bhHold);
}
// Frame skip never leaves a held pass unshown. main.c sets each pass's skip before the pass's
// beginFrame: Auto's and the fixed levels' through the most frames in a row (0: none), 2:1's through its next frame.
// While the input is kept they are given no skip. A held pass runs no Step, so a skip would keep no game time, and
// its picture (the fade) would not be shown; under 2:1 every pass of a hold has its frame's parity, so a hold at an
// odd frame would show none of its passes. A hold's first pass is set before its Step link engages the hold, so it
// goes as the frame before it does (m0bhReport counts those). The Step after the hold is shown as well.
void __real_CtrRenderer_setFrameSkip(Renderer* renderer, int32_t maxInRow);
void __real_CtrRenderer_setHalfRate(Renderer* renderer, bool on, bool skipNext);
M0B_CODE void __wrap_CtrRenderer_setFrameSkip(Renderer* renderer, int32_t maxInRow) {
    __real_CtrRenderer_setFrameSkip(renderer, (m0bhHold.held || m0bhHold.resume) ? 0 : maxInRow);
}
M0B_CODE void __wrap_CtrRenderer_setHalfRate(Renderer* renderer, bool on, bool skipNext) {
    __real_CtrRenderer_setHalfRate(renderer, on, skipNext && !(m0bhHold.held || m0bhHold.resume));
}

// The passes of the loop's draw that are outside the view: Runner_drawPre, Runner_drawPost and Runner_drawGUI, where
// the Draw events of those kinds run (and nothing else of the game's). Each is called through its link here (the
// chain of z_utorder.c's wrappers; CMakeLists.txt, the CTRPORT_M0B block). A link tests one byte the pass's Step link
// set (m0bhPass) and goes straight on; the rest is behind it, in a pass that needs it. In a frame whose end can ask
// a hold (m0bRuleHoldPassNeeds) a copy of the renderer's table with these entries in front stands for the pass:
// every draw in it is counted, every clear and every GPU state call (a held pass draws the kept calls and leaves
// the state as the replay leaves it, so a frame whose pass outside the view sets state or clears is not held). The
// frame's counts start at its Step link. A held pass runs no Draw event and is not watched; its GUI
// link, the last of the loop's draw, turns the Draw events on again.
void __real_Runner_drawPre(Runner* runner, int32_t windowW, int32_t windowH);
void __real_Runner_drawPost(Runner* runner, int32_t windowW, int32_t windowH);
void __real_Runner_drawGUI(Runner* runner, int32_t windowW, int32_t windowH, int32_t targetW, int32_t targetH);
void CtrM0b_drawPre(Runner* runner, int32_t windowW, int32_t windowH);
void CtrM0b_drawPost(Runner* runner, int32_t windowW, int32_t windowH);
void CtrM0b_drawGUI(Runner* runner, int32_t windowW, int32_t windowH, int32_t targetW, int32_t targetH);
static RendererVtable m0bhWatchTable;
#ifdef CTRPORT_M0REC
static RendererVtable* m0bhWatchAbove;
#endif
static M0B_CODE RendererVtable* m0bhWatch(Runner* runner, uint32_t pass) {
    M0bh* k = &m0bh;
    if ((m0bhPass & M0B_RULE_OUTSIDE_WATCH) == 0 || m0bhWatchSaid || k->mode != M0BH_OFF) return nullptr;
    Renderer* renderer = runner != nullptr ? runner->renderer : nullptr;
    if (renderer == nullptr || renderer->vtable == nullptr) return nullptr;
    if (pass == M0B_RULE_PASS_PRE) k->outside = k->watched = 0;
    RendererVtable* was = BS_BELOW(renderer);
#ifdef CTRPORT_M0REC
    m0bhWatchAbove = renderer->vtable;
#endif
    m0bhWatchTable = *was;
    m0bhPut(k, &m0bhWatchTable);
    k->depth = 0;
    k->mode = M0BH_WATCH;
    k->watched |= (uint8_t) pass;
    BS_FRONT(renderer, &m0bhWatchTable);
    return was;
}
static M0B_CODE void m0bhWatched(Runner* runner, RendererVtable* was, uint32_t pass) {
    M0bh* k = &m0bh;
    if (was == nullptr) return;
    k->mode = M0BH_OFF;
    Renderer* renderer = runner->renderer;
    bool installed = BS_FRONT_IS(renderer, &m0bhWatchTable);
#ifdef CTRPORT_M0REC
    if (M0Rec_active())
        installed = installed && renderer->vtable == m0bhWatchAbove && BS_BELOW(renderer) == &m0bhWatchTable;
#endif
    if (installed) {
        BS_BACK(renderer, &m0bhWatchTable, was);
        return;
    }
    // Another table went in front during the pass and has this one under it. This one becomes a plain copy of the
    // table it stood for and stays that; no pass is watched again, so no hold is honoured from here on.
    m0bhWatchTable = *was;
    k->watched &= (uint8_t) ~pass;
    m0bhWatchSaid = true;
    logInfo("m0bh: a renderer table was put in front during a pass outside the view: no hold is honoured after it\n");
}
static M0B_CODE void m0bhPre(Runner* runner, int32_t windowW, int32_t windowH) {
    RendererVtable* was = m0bhWatch(runner, M0B_RULE_PASS_PRE);
    __real_Runner_drawPre(runner, windowW, windowH);
    m0bhWatched(runner, was, M0B_RULE_PASS_PRE);
}
static M0B_CODE void m0bhPost(Runner* runner, int32_t windowW, int32_t windowH) {
    RendererVtable* was = m0bhWatch(runner, M0B_RULE_PASS_POST);
    __real_Runner_drawPost(runner, windowW, windowH);
    m0bhWatched(runner, was, M0B_RULE_PASS_POST);
}
// The last of the loop's draw. A room change the frame asked for (in its Step or in a Draw event) is made after it,
// at the frame's end: the frame's kept draws are of a room that will not stand at the next Step's link, whatever
// room comes (the same one again too), and no hold is honoured over them.
static M0B_CODE void m0bhRoomGoes(const Runner* runner) {
    if (runner->pendingRoom != -1) m0bh.frame = -1;
}
static M0B_CODE void m0bhGUI(Runner* runner, int32_t windowW, int32_t windowH, int32_t targetW, int32_t targetH) {
    RendererVtable* was = m0bhWatch(runner, M0B_RULE_PASS_GUI);
    __real_Runner_drawGUI(runner, windowW, windowH, targetW, targetH);
    m0bhWatched(runner, was, M0B_RULE_PASS_GUI);
    m0bhRoomGoes(runner);
    m0bhDrawBack(runner);
}
M0B_CODE void CtrM0b_drawPre(Runner* runner, int32_t windowW, int32_t windowH) {
    if (__builtin_expect(m0bhPass != 0, 0)) m0bhPre(runner, windowW, windowH);
    else __real_Runner_drawPre(runner, windowW, windowH);
}
M0B_CODE void CtrM0b_drawPost(Runner* runner, int32_t windowW, int32_t windowH) {
    if (__builtin_expect(m0bhPass != 0, 0)) m0bhPost(runner, windowW, windowH);
    else __real_Runner_drawPost(runner, windowW, windowH);
}
M0B_CODE void CtrM0b_drawGUI(Runner* runner, int32_t windowW, int32_t windowH, int32_t targetW, int32_t targetH) {
    if (__builtin_expect(m0bhPass != 0, 0)) m0bhGUI(runner, windowW, windowH, targetW, targetH);
    else __real_Runner_drawGUI(runner, windowW, windowH, targetW, targetH);
}
#ifdef CTRPORT_PLAY_TEST // playtest builds only (its one caller is main.c's CTRPORT_PLAY_TEST_BOOT line; never a release)
// compose_m0b_hold in force, for main.c's flight playtest line (said after the launch's --ini).
uint8_t CtrM0b_holdsOn(void);
M0B_CODE uint8_t CtrM0b_holdsOn(void) {
    return m0bhOn;
}
#endif
