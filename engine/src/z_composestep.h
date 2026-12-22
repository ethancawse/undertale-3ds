// The composer's place in the runner's step, in a build that has the composer compiled in (CTRPORT_M0B: test builds).
// Without it the macro is nothing and the step's code is as it was.
//
// COMPOSE_AFTER_BEGIN_STEP(runner): once a step, right after its Begin Step events and before anything else of the
// Step runs. A PRESS probe (compose/compose.h, COMPOSE_PROBE_PRESS) is the press the Step under way takes, as its
// taker's code will read it, and this is the one point where the port knows it without running that code: the game's
// input layer fills its own state in a Begin Step, and a taker reads and empties it later in the same Step.
// Compose_endFrame of the frame before this Step is decided here when the scene has such a probe.
//
// COMPOSE_INSTANCE_DESTROYED(runner, inst): in Runner_destroyInstance, once the instance is marked destroyed and
// before its Destroy event runs. A lingering copy (compose/compose.h, "A destroyed hazard's lingering copy") is taken
// here, when the instance destroys itself in its own Outside Room event: the instance is still what its default draw
// would have drawn. Asked only while the admitted scene has an object that lingers (CtrM0b_lingerOn): any other
// destroy costs one read of that flag.
//
// COMPOSE_INSTANCE_CREATED(runner, inst): in createAndInitInstance, which every create of a game object goes through
// (instance_create and its kin, instance_copy, a room's own instances), right after the instance is made and before
// any of its events. COMPOSE_INSTANCE_CHANGED(runner, inst): in instance_change, once the instance has its new
// object. The composer is asked which object the instance draws as (compose/compose.h, "Who created an instance":
// a declaration can scope a row to the instances one object creates), with the object of the instance whose code
// runs at the create, and the answer is kept in the instance (instance.h: siteAsked, siteObject, creatorObject).
// The runner's text at a create is the call and nothing else: every create calls, and the adapter (late text) does
// the rest. It asks only for an object some row of the open pack scopes by its creator, and returns at once with no
// such row. Any other create's instance draws as its own object and is not asked, but it keeps its creator all the
// same (creatorObject: COMPOSE_CREATOR_KEPT, the adapter's own rule for it), because an instance_change can make it
// one of those objects later, and the composer is then asked with the creator the instance was given at its create.
// A change of object calls while the pack has such a row (CtrM0b_createOn): the adapter asks when the instance was
// asked before or its new object is one a row scopes.
//
// COMPOSE_INSTANCE_MADE(runner, inst): in dispatchInstanceCreationEvents (instance_create and its layer form), right
// after the instance's Create event. The instance's own variables are their Create values there, whatever the draw path
// does with the frames after: G255 Hyper Goner's box keeps its Create yy and yy2 for the growth it draws in Split
// (platform/3ds/diag/ctr_m0b_hgargs.inc, CtrM0b_hgCreated). Every such create calls; the adapter
// returns after one compare for any object but the box.
//
// COMPOSE_DRAW_AT(runner, d, next) and COMPOSE_DRAW_DONE(runner): in the Draw pass's loop over the draw list (drawRoom,
// and utkDrawRoom on Old), on the line that sets the drawable's depth, before its draw and its layer's shader; and on
// the line that ends the loop, before the Draw End events. A lingering copy (compose/compose.h, "The caller's part")
// is drawn there at its depth: before the drawable `d` (the list's entry next - 1) when the copy's depth is greater,
// or equal and `d` is not a tile; and the copies left, at the pass's end. Asked only while the composed frame has a
// copy to draw (CtrM0b_lingerDue): any other drawable costs one read of that flag.
//
// COMPOSE_UNOWNED(source): the runner's call sites that draw with no instance running (the composer's
// COMPOSE_NO_OBJECT draws) name themselves before the call and COMPOSE_UNOWNED_NONE after it, on the call's own line
// (no line of runner.c moves): the room's backgrounds and foregrounds (drawGMS1Backgrounds), a run of tiles
// (drawLegacyTileRun), a particle system (Particles_drawSystem), a GMS2 room layer, the mouse cursor (Runner_drawGUI)
// and the collision-mask overlay. The adapter's no-object guard says the source of such a draw in a scene the
// builder proved has none (ctr_m0b.inc m0bNoObject). Without CTRPORT_M0B it is no
// tokens at all.
#ifndef Z_COMPOSESTEP_H
#define Z_COMPOSESTEP_H

// What an instance keeps of its creator (instance.h, creatorObject): the object of the instance whose code ran at
// the create, plus 1, or 0 when none ran (`runs` false) or it is no object index a pack can name.
#define COMPOSE_CREATOR_OBJECTS 8192 // compose/compose.h, COMPOSE_MAX_OBJECTS
#define COMPOSE_CREATOR_KEPT(runs, object) \
    ((uint16_t) ((runs) && (object) >= 0 && COMPOSE_CREATOR_OBJECTS > (object) ? (object) + 1 : 0))

// The keys a take gives the keyboard while the input is kept (COMPOSE_INPUT_KEPT), and after, until every edge the
// hold took has reached the game: the game sees exactly the edges it would have seen with the held passes as frames
// of their own, in their order, one take's edges a Step. Merging all the takes into one Step instead
// collapsed separate taps of the same key and combined edges from different takes
// in one Step, which changes the game's inputs.
// - From the first suppressed pass, every take with an edge is owed, oldest first. Both edges sampled in one
//   hardware take reach the same Step with that take's final held level.
// - After, each pass's Step gets the oldest take owed (its held keys, presses and releases as the hardware gave
//   them) and the pass's own take, when it has an edge, goes behind it. A take with no edge is no Step's: the queue
//   drains over such takes, and the game is as late as the edges it is owed and no later.
// - A paused pass (`paused`: the port's menu or a paused test, a pass that runs no Step) is given nothing new and
//   takes nothing owed: its own take, when it has an edge, goes behind the owed ones, and the next pass that runs a
//   Step gets the oldest (otherwise two paused passes could take a tap's two edges, and the Step
//   after them would see the press and the release together).
// - The queue holds more takes than one hold can owe (the composer refuses a hold of more than 255 frames:
//   tools/layout/compose_phases.py), and a new hold is refused while any are owed (ctr_m0b_hold.inc, m0bhCannot),
//   so every queued take reaches a Step of its own (a legal hold of 144 passes with 130 edges would merge three
//   into one Step with 128 takes). A take with an edge that finds it full all the same goes with the last one owed
//   (its keys held, the edges added) and counts in `merged`: a fault, which the hold's report says.
// `last`: the keys the keyboard was last given as held (sendInput's mask), the state at the first kept take.
// Outside CTRPORT_M0B nothing calls this (it is here for the host's test of it, tools/compose/m0b_rule_host.c).
#define COMPOSE_KEPT_TAKES 512u
typedef struct {
    uint32_t held, pressed, released;
    uint32_t touch; // optional defence-jump ownership for this take; the touch owner resolves it at the Step
} ComposeKeptTake;
typedef struct {
    ComposeKeptTake take[COMPOSE_KEPT_TAKES]; // the takes owed: a ring from `first`, `count` of them
    uint32_t first, count;
    uint32_t raw;    // the hardware's held keys at the last take
    uint32_t sent;   // the keys the keyboard was last given as held
    uint32_t merged; // takes that found the queue full
    bool on;         // the input is kept, or takes are owed
} ComposeKeptKeys;
static inline void Compose_oweTake(ComposeKeptKeys* s, uint32_t held, uint32_t down, uint32_t up, uint32_t touch) {
    if (s->count == COMPOSE_KEPT_TAKES) {
        ComposeKeptTake* t = &s->take[(s->first + s->count - 1u) % COMPOSE_KEPT_TAKES];
        t->touch = touch;
        t->held = held;
        t->pressed |= down;
        t->released |= up;
        s->merged++;
    } else {
        s->take[(s->first + s->count) % COMPOSE_KEPT_TAKES] = (ComposeKeptTake) {held, down, up, touch};
        s->count++;
    }
}
// `force` is a real one-shot stylus kick whose edge is separate from the physical/ordinary keys in `held`.
// A continuation tag alone owes no Step. Return the tag belonging to the consumed take (or this take if no debt).
static inline uint32_t Compose_keptKeysTagged(ComposeKeptKeys* s, bool kept, bool paused, uint32_t last,
                                              uint32_t* held, uint32_t* pressed, uint32_t* released,
                                              uint32_t touch, bool force) {
    if (!s->on) {
        if (!kept) return touch; // nothing kept, nothing owed: the take as it is
        s->on = true;
        s->first = s->count = 0;
        s->raw = s->sent = last;
    }
    uint32_t down = *pressed | (*held & ~s->raw), up = *released | (s->raw & ~*held);
    if ((down | up) != 0 || force) Compose_oweTake(s, *held, down, up, touch);
    s->raw = *held;
    *held = s->sent;
    *pressed = *released = 0;
    if (kept || paused) return 0;
    if (s->count != 0) {
        const ComposeKeptTake* t = &s->take[s->first];
        *held = s->sent = t->held;
        *pressed = t->pressed;
        *released = t->released;
        touch = t->touch;
        s->first = (s->first + 1u) % COMPOSE_KEPT_TAKES;
        s->count--;
    }
    if (s->count == 0) s->on = false;
    return touch;
}
static inline void Compose_keptKeysPaused(ComposeKeptKeys* s, bool kept, bool paused, uint32_t last, uint32_t* held, uint32_t* pressed,
                                          uint32_t* released) {
    (void) Compose_keptKeysTagged(s, kept, paused, last, held, pressed, released, 0, false);
}
// The same on a pass that runs its Step, or one inside the hold.
static inline void Compose_keptKeys(ComposeKeptKeys* s, bool kept, uint32_t last, uint32_t* held, uint32_t* pressed, uint32_t* released) {
    Compose_keptKeysPaused(s, kept, false, last, held, pressed, released);
}
#if defined(CTRPORT_M0B)
struct Runner;
void CtrM0b_afterBeginStep(struct Runner* runner);
#define COMPOSE_AFTER_BEGIN_STEP(runner) CtrM0b_afterBeginStep(runner)
struct Instance;
#if defined(__3DS__) && defined(ENABLE_WAD16) && !defined(ENABLE_WAD17) && defined(CTRPORT_DRAWPATH)
#define COMPOSE_ASR_STAR 1
enum { COMPOSE_ASR_CHILD = 581 };
extern bool CtrM0b_asrWatch;
void CtrM0b_asrOutside(struct Runner* runner, struct Instance* inst);
#endif
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_FLIGHT_PLAY)
#define COMPOSE_G45_RAIN
extern bool CtrM0b_g45RainWatch;
bool CtrM0b_deferG45Rain(struct Runner* runner, struct Instance* inst);
#endif
extern bool CtrM0b_lingerOn;
void CtrM0b_instanceDestroyed(struct Runner* runner, struct Instance* inst);
#define COMPOSE_INSTANCE_DESTROYED(runner, inst) \
    do { \
        if (CtrM0b_lingerOn) CtrM0b_instanceDestroyed((runner), (inst)); \
    } while (0)
extern bool CtrM0b_lingerDue;
void CtrM0b_lingerDrawTo(struct Runner* runner, int32_t depth, bool tile, int32_t next);
#define COMPOSE_DRAW_AT(runner, d, next) \
    do { \
        if (CtrM0b_lingerDue) CtrM0b_lingerDrawTo((runner), (d)->depth, (d)->type == DRAWABLE_TILE, (int32_t) (next)); \
    } while (0)
#define COMPOSE_DRAW_DONE(runner) \
    do { \
        if (CtrM0b_lingerDue) CtrM0b_lingerDrawTo((runner), 0, false, -1); \
    } while (0)
// A tile run's next tile, before the runner's draw depth becomes its: only a new depth can make a copy due.
#define COMPOSE_TILE_AT(runner, d, next) \
    do { \
        if (CtrM0b_lingerDue && (runner)->drawDepth != (d)->depth) CtrM0b_lingerDrawTo((runner), (d)->depth, true, (int32_t) (next)); \
    } while (0)
// A batch or a run of sprite draws, when a copy goes before the drawable d: a gather stops there (a break of its loop),
// and the run is over before the copy draws (its kept renderer state is not the copy's). No tokens without CTRPORT_M0B.
struct Drawable;
bool CtrM0b_lingerFirst(const struct Runner* runner, const struct Drawable* d);
#define COMPOSE_COPY_FIRST(runner, d) (CtrM0b_lingerDue && CtrM0b_lingerFirst((runner), (d)))
#define COMPOSE_COPY_CUTS(runner, d) { if (COMPOSE_COPY_FIRST((runner), (d))) break; }
#define COMPOSE_COPY_ENDS(runner, d, on) { if (COMPOSE_COPY_FIRST((runner), (d))) (on) = false; }
extern bool CtrM0b_createOn;
void CtrM0b_instanceCreated(struct Runner* runner, struct Instance* inst);
void CtrM0b_instanceChanged(struct Runner* runner, struct Instance* inst);
#define COMPOSE_INSTANCE_CREATED(runner, inst) CtrM0b_instanceCreated((runner), (inst))
void CtrM0b_hgCreated(struct Runner* runner, struct Instance* inst);
#define COMPOSE_INSTANCE_MADE(runner, inst) CtrM0b_hgCreated((runner), (inst))
// runner.c's utkRunBatch names the drawables of the batch it gives the renderer (their indices in cachedDrawables),
// for the call only, so the adapter can answer each position for its own instance (ctr_m0b_fast.inc, CtrM0b_batch).
// The swarm's batches leave it null.
extern const int32_t* CtrUtk_batchAt;
#define COMPOSE_BATCH_AT(at) (CtrUtk_batchAt = (at))
// The console recorder (lab, cli/m0rec.c) records every change of object (format 2.17 instanceChange), whatever the
// adapter asks, and then asks the adapter as below, in one call of its own: vm_builtins.c's code keeps a single call
// here, as two calls reorder its string pool away from the canonical one (tools/buildcache/colexact_compile.py). No
// other build gains a call.
#if defined(CTRPORT_M0REC)
void M0Rec_instanceChangedAll(struct Runner* runner, struct Instance* inst);
#define COMPOSE_INSTANCE_CHANGED(runner, inst) M0Rec_instanceChangedAll((runner), (inst))
#endif
#ifndef COMPOSE_INSTANCE_CHANGED
#define COMPOSE_INSTANCE_CHANGED(runner, inst) \
    do { \
        if (CtrM0b_createOn) CtrM0b_instanceChanged((runner), (inst)); \
    } while (0)
#endif
enum {
    COMPOSE_UNOWNED_NONE, COMPOSE_UNOWNED_BACKGROUNDS, COMPOSE_UNOWNED_FOREGROUNDS, COMPOSE_UNOWNED_TILES, COMPOSE_UNOWNED_PARTICLES,
    COMPOSE_UNOWNED_LAYER, COMPOSE_UNOWNED_CURSOR, COMPOSE_UNOWNED_MASKS, COMPOSE_UNOWNED_SOURCES
};
extern uint8_t CtrM0b_unowned;
#define COMPOSE_UNOWNED(source) CtrM0b_unowned = (uint8_t) (source);
// A declared hold (platform/3ds/diag/ctr_m0b_hold.inc; compose/compose.h, "The hold decision"): what the platform's
// loop and input code ask about its pass. (What the loop does once a Step and its Draw are done, and its draw of a
// held pass, go through the adapter's links: main.c asks nothing.)
//   COMPOSE_PASS_BEGUN   at the start of every pass of the loop and of every frame of a notice, right after its frame
//                        wait: the one point a pass's time is measured at. A held pass's time is not on the game's
//                        clock; a paused pass's (the port's menu, a notice) is, as it is outside a hold.
//   COMPOSE_HELD_TICK    once at the start of a pass whose input is kept, before the loop knows whether the pass is
//                        a paused one. True: a test asks for this pass to be a paused one.
//   COMPOSE_INPUT_KEPT   this pass suppresses Step. Skip its script tick and playback entry, and queue live edges.
//                        The first executing Step consumes its own entry or the oldest live edge (Compose_keptKeys).
//   COMPOSE_HOLD_YIELDS(open)  the performance test's picker is up (`open`): it owns the passes and the input, and a
//                        hold in force is over. Returns `open`.
//   COMPOSE_PLAYBACK_KEPT(frame)     in the recording's frame call: return while the input is kept, and the frame's
//                        number less the frames that were.
//   COMPOSE_MENU_FREEZE  a test's aid (compose_m0b_menutest): a test's script does not tick in a pass the port's
//                        menu pauses, so the game gets the script's keys at the same game frames with the menu and
//                        without. False in every run that does not ask.
void CtrM0b_passBegun(void);
bool CtrM0b_heldTick(void);
bool CtrM0b_holdYields(bool open);
bool CtrM0b_inputKept(void);
void CtrM0b_beforeInput(struct Runner* runner);
bool CtrM0b_menuFreeze(void);
#define COMPOSE_INPUT_KEPT() CtrM0b_inputKept()
#define COMPOSE_HELD_TICK() CtrM0b_heldTick()
#define COMPOSE_PASS_BEGUN() CtrM0b_passBegun()
#define COMPOSE_HOLD_YIELDS(open) CtrM0b_holdYields(open)
#define COMPOSE_MENU_FREEZE() CtrM0b_menuFreeze()
#define COMPOSE_PLAYBACK_KEPT(frame) \
    do { \
        static int composeKeptFrames_; \
        if ((frame) == 0) composeKeptFrames_ = 0; \
        if (CtrM0b_inputKept()) { \
            composeKeptFrames_++; \
            return; \
        } \
        (frame) -= composeKeptFrames_; \
    } while (0)
// The stylus waits while the input is kept and the held Step already has a key pressed (a confirm the pen gave, or a
// button's): the pen's next move belongs to the Step after it, which sees the menu that Step leaves. Without the wait
// a cursor the pen moves in the hold would be the one the held Step's confirm reads. It waits too while a hold's key
// edges are still owed (CtrM0b_keysOwed, z_inputlate.c: Compose_keptKeys's queue), for the same reason: a confirm
// taken in the hold reaches its Step after the hold, and the pen's move then would come before it.
static inline bool Compose_anyPressed(const bool* pressed, int count) {
    for (int k = 0; count > k; k++) {
        if (pressed[k]) return true;
    }
    return false;
}
bool CtrM0b_keysOwed(void);
uint32_t CtrM0b_keysMerged(void);
#define COMPOSE_TOUCH_WAITS(kb) \
    ((kb) != nullptr && \
     ((CtrM0b_inputKept() && Compose_anyPressed((kb)->keyPressed, (int) (sizeof((kb)->keyPressed) / sizeof((kb)->keyPressed[0])))) || \
      CtrM0b_keysOwed()))
// The touch guards' own form: without CTRPORT_M0B it is no tokens at all, since even "|| false" moves GCC's block
// layout in Battletouch_take2 and the release build must not change.
#define COMPOSE_OR_TOUCH_WAITS(kb) || COMPOSE_TOUCH_WAITS(kb)
#else
#define COMPOSE_AFTER_BEGIN_STEP(runner) ((void) 0)
#define COMPOSE_INSTANCE_DESTROYED(runner, inst) ((void) 0)
#define COMPOSE_DRAW_AT(runner, d, next) ((void) 0)
#define COMPOSE_DRAW_DONE(runner) ((void) 0)
#define COMPOSE_TILE_AT(runner, d, next) ((void) 0)
#define COMPOSE_COPY_CUTS(runner, d)
#define COMPOSE_COPY_ENDS(runner, d, on)
#define COMPOSE_INSTANCE_CREATED(runner, inst) ((void) 0)
#if defined(ENABLE_M0REC)
// The host recorder (cli/m0rec.c) records every change of object (format 2.17 instanceChange) and drops a create-at
// row's site object it kept in the instance from its create: a change is never the call's birth (as the console
// adapter asks again by the creator alone).
void M0Rec_instanceChanged(struct Instance* inst);
#define COMPOSE_INSTANCE_CHANGED(runner, inst) M0Rec_instanceChanged(inst)
#else
#define COMPOSE_INSTANCE_CHANGED(runner, inst) ((void) 0)
#endif
#define COMPOSE_INPUT_KEPT() false
#define COMPOSE_INSTANCE_MADE(runner, inst) ((void) 0)
#define COMPOSE_HELD_TICK() false
#define COMPOSE_PASS_BEGUN() ((void) 0)
#define COMPOSE_HOLD_YIELDS(open) false
#define COMPOSE_MENU_FREEZE() false
#define COMPOSE_PLAYBACK_KEPT(frame) ((void) 0)
#define COMPOSE_TOUCH_WAITS(kb) false
#define COMPOSE_OR_TOUCH_WAITS(kb)
#define COMPOSE_BATCH_AT(at) ((void) 0)
#define COMPOSE_UNOWNED(source)
#endif

#if defined(CTRPORT_M0B)
// One ordinary armed default draw. Only its fast sprite entry can report a composer cull.
enum { M0B_PROBE_IDLE, M0B_PROBE_ARMED, M0B_PROBE_CULLED };
extern uint8_t CtrM0b_armProbe;
void CtrM0b_deferArm(int32_t frame);
#endif

#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_M0B) && defined(CTRPORT_FLIGHT_PLAY)
// The declared G95 escape birth arms the existing Draw-copy boundary, not the instances' visibility.
void CtrM0b_armG95Huff(struct Runner* runner, const struct Instance* creator);
void Runner_drawG95HuffSide(struct Runner* runner, struct Instance* side);
// view_snap's place for view 0 (ctr_uthud_snap.c): the room x and y this frame's draw will show at the view's corner,
// from the camera as it stands (the hidden crossing's band, play_change.c); false when that isn't known at Step.
bool UthudSnap_viewPlace(struct Runner* runner, float place[2]);
#endif

// runner.c's utswDrawSpan names the one instance its swarm batch draws (each position one of its pixels) for the
// call only, so the two-camera adapter can ask the draw hook for the batch's positions without a slow path
// (ctr_m0b_twocam.inc, m0bTcBatch). A CTRPORT_TWOCAM build only: elsewhere the swarm's batches name nothing.
#if defined(CTRPORT_TWOCAM)
extern const struct Instance* CtrUtk_batchInst;
#define TWOCAM_BATCH_INST(inst) (CtrUtk_batchInst = (inst))
#else
#define TWOCAM_BATCH_INST(inst) ((void) 0)
#endif

#endif
