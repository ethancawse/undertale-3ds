#ifndef _PLAY_CHANGE_H_
#define _PLAY_CHANGE_H_
// Declared Split play changes: Split may change a fight so that it feels right. Implementation:
// play_change.c. The builder (tools/aot/playchange.py) resolves the declaration (tools/layout/play/<game>-play.json)
// against the player's own data.win into aot_play.c: for each declared fight, the code entries whose texts are chosen
// by declared thresholds (each with its length and a digest of its resident bytes), the `pushi.e` constants in them,
// and how far each constant moves in Split for the console's hinge rows.
//
// How Split runs them: at fight entry each changed entry's resident code is checked against the builder's digest and
// copied into one block this module owns; the Split constants are written into the copy, and the entry is pointed at
// the copy (CodeEntry.bytecode, the pointer every run of the entry reads: DataWin_codeBytes). PC's bytes are never
// written. Original is the entry pointing at its own bytes again. A text play never touches the game's state, only which
// text a page shows; a nudge (a room's own play, groupVar NULL) moves a placement constant in Split (playchange.py).
//
// The contract, with three outcomes.
// The caller is the renderer's split decision (on the console its adapter, at the per-Step admission decision; on
// the host, the test hook below):
// - Call CtrPlay_onBattleFrame once per game Step, before that Step, drawn or not, never while game code runs (such a
//   call changes nothing and says what the entries run).
// - playId is the play's number (the first 32 bits of the SHA-256 of its declared entry: tools/layout/compose_pack.py
//   play_number, which the pack carries), or 0 when this Step's picture is not drawn by a scene that names a play. 0
//   puts Original back at once: leaving the fight, game over, a restart, a split that stops (fails) mid-fight. A room
//   change does too, before anything else is looked at.
//   Exception: a room's own non-flight play (nudge) can change paired operations on game state. Its caller holds
//   the applied settings until room exit. It is admitted only on the first pre-Step request of the room, and a later
//   loss of renderer admission does not restore the code mid-room. A room change or reset restores it as usual.
// - A known id whose room and group are this Step's makes the copies (once; the words again only when the hinge
//   changes). Every entry must be the builder's (name, offset 0, length, the digest) and every site must hold PC's
//   words, or nothing is made: the log says which, and Split is refused (a veto) for the rest of the room. An unknown
//   id, a room or group that is not the play's, or a hinge outside the declared range vetoes too.
// - The outcome says what the changed entries run once the call returns:
//   CTR_PLAY_SPLIT     every entry runs its copy with the Split words of the hinge: the Step may be drawn Split.
//   CTR_PLAY_ORIGINAL  every entry runs PC's code: its own bytes, which this module never wrote, or a copy that holds
//                      PC's words and digests as the builder's. Show the whole room as Original (also after a veto).
//   CTR_PLAY_UNSAFE    an entry may run bytes not shown to be PC's: a copy that failed its digest and cannot be
//                      pointed back, or resident code with the builder's name and length but not its bytes (another
//                      writer, or memory damage). The caller must not run the Step: the game stops with
//                      CtrPlay_unsafeWhy() (the play's number, its room and group, and the entry) on the engine's
//                      fatal error screen. It holds until the entries are back on bytes that digest as the builder's
//                      (checked at each call).
//   An entry the table cannot find in this store (index, name or length) is a safe veto: the table does not describe
//   this data, and the game's bytes were never touched.
// - Call CtrPlay_detach before the runner and its data are freed (an in-process game change). While the copies (or an
//   unsafe finding) of one runner's data are held, a call with another runner's data changes nothing of that runner:
//   its copies get PC's words back, it keeps them, and the other runner stays Original until the first is detached or
//   called again.
//
// No game names here: they are in the generated table. Nothing runs unless a caller calls.
#include "common.h"
#include "play/flight_play.h"
#include <stdbool.h>
#include <stdint.h>

// The most changed entries one fight may have (the builder refuses more).
#define CTR_PLAY_ENTRIES_MAX 4

// A changed code entry: its index and name, its length (it starts at offset 0), and the FNV-1a 64 of its resident
// bytes as PC runs them (the operands as the VM's load leaves them).
typedef struct {
    int32_t codeIndex;
    uint32_t length;
    uint64_t digest;
    const char* name;
} CtrPlayEntry;

// One site: its entry (an index into the fight's entries), the byte offset of its `pushi.e` in the entry, the PC words
// of that instruction and of the comparison after it, PC's constant, and the geometry group whose shift it takes.
typedef struct {
    uint32_t entry;
    uint32_t offset;
    uint32_t word;
    uint32_t next;
    int32_t pc;
    int32_t group;
} CtrPlaySite;

// A geometry group's shift in pets for hinge rows H: (2 (a + b H) + d) / (2 d), round half up (never a tie: the
// builder checks every H of the range).
typedef struct {
    int32_t a, b, d;
} CtrPlayGroup;

typedef struct CtrPlayFight {
    uint32_t id;            // the play's number (compose_pack.play_number: SHA-256 of its declared entry, 32 bits)
    int32_t room;           // the fight's room index
    int32_t group;          // the value of the group variable in that room
    const char* groupVar;   // the global that holds the group
    int32_t hingeMin, hingeMax;
    int32_t step;           // the value's step a pet: the shift is step * pets
    uint32_t entryCount, siteCount, groupCount;
    const CtrPlayEntry* entries;
    const CtrPlaySite* sites;
    const CtrPlayGroup* groups;
    const CtrFlightPlan* flight;
} CtrPlayFight;

typedef struct {
    uint32_t count;
    const CtrPlayFight* fights;
} CtrPlayTable;

// aot_play.c's (tools/aot/playchange.py); a build without it has the empty table (play_change.c, CTR_PLAY_NO_TABLE).
extern const CtrPlayTable CtrPlay_table;
// All encounter admissions, including fixed starts that do not patch bytecode.
extern const CtrPlayTable CtrPlay_catalog;
// The hinge-transit rules by play number (flight_play.h; aot_play.c, or empty without a table).
extern const CtrFlightTransits CtrPlay_transits;

// The native Mad Dummy hook reads these names from aot_play.c alongside the play table.
typedef struct {
    const char *boss, *missile, *lip, *left, *right;
} CtrPlayMadDummyNames;
extern const CtrPlayMadDummyNames CtrPlay_madDummyNames;

// A flight's translated projectile that keeps its long approach and, where it first reaches the lip from above, takes
// the state its untranslated twin had there (G20's wrapping stream). Until then each Step moves it down
// approach[0]/approach[1] times its own vertical speed (a faster fall to the box; 1/1 keeps the game's).
// A row without a twin (G20's free tears) keeps approach 1/1 and instead gains accel[0]/accel[1]
// room units of extra fall speed each Step after its first until the lip, then keeps its own motion; a twin row's
// accel is 0/1. Before the lip, a row's hidden crossing (k = 1.3, vertical only; on top of the
// approach or accel) runs the share of each Step's whole move during which the tear's drawn image is wholly
// inside the hinge's band hidden[0]/hidden[1] times as fast (1/1: none); the band is the room view's rows
// [bandRow - H, bandRow), bandRow the scene's arena lift. Object indices are the build data's; aot_play.c's rows are
// appended, apart from the plans.
typedef struct {
    const CtrFlightPlan* plan;
    int32_t object, lip;
    int32_t approach[2];
    int32_t accel[2];
    bool twin;
    int32_t hidden[2];
    int32_t bandRow;
} CtrFlightReentry;
typedef struct {
    uint32_t count;
    const CtrFlightReentry* rows;
} CtrFlightReentries;
extern const CtrFlightReentries CtrPlay_reentries;

// Playtest build made for flight fights: at least one of the table's fights has a flight plan, any number of them (a
// group's, or a room's own play: Flowey's room fight, group -1); plays without one (G24 Lesser Dog's) select nothing on
// their own (the player boots such a playtest build with his own settings.ini and no launch
// arguments, and the selection does nothing per fight). main.c then selects the composed renderer on a plain
// Homebrew Launcher boot; the player's layout still decides at each fight's entry (CtrPlay_entrySettings).
// Tests: tools/aot/test_play_sole_flight.py.
static inline bool CtrPlay_hasFlight(const CtrPlayTable* table) {
    for (uint32_t i = 0; i < table->count; ++i)
        if (table->fights[i].flight != nullptr) return true;
    return false;
}

// The pure core, for the tests: everything it reads or writes of the game comes through the environment.
typedef struct {
    int32_t room;       // this Step's room index
    const void* store;  // the code store the entries belong to (the runner's DataWin)
    // The global `name` as a whole number: false when it has none, or it is not finite, integral and in int32 range.
    bool (*global)(void* ctx, const char* name, int32_t* out);
    // The address of the pointer the VM runs code entry `index` from (its bytes loaded first if they are only on
    // file), or nullptr unless the entry is there, is named `name`, starts at offset 0 and is `length` bytes long.
    const uint8_t** (*code)(void* ctx, int32_t index, const char* name, uint32_t length);
    // True while game code runs (the module then changes nothing).
    bool (*running)(void* ctx);
    void* (*alloc)(void* ctx, uint32_t size);
    void (*release)(void* ctx, void* block);
    void (*log)(void* ctx, const char* line);
    void* ctx;
} CtrPlayEnv;

typedef enum {
    CTR_PLAY_ORIGINAL = 0,
    CTR_PLAY_SPLIT = 1,
    CTR_PLAY_UNSAFE = 2,
} CtrPlayOutcome;

typedef struct {
    const void* store;         // the store the copies or the unsafe finding belong to, or nullptr when neither is held
    const CtrPlayFight* fight; // the fight whose copies the block holds
    uint8_t* block;            // the copies: entry i's at block + at[i]
    const uint8_t* own[CTR_PLAY_ENTRIES_MAX]; // entry i's own bytes, which it ran before it was pointed at its copy
    uint32_t at[CTR_PLAY_ENTRIES_MAX];
    uint32_t pointed;          // bit i: entry i was pointed at its copy and not yet pointed back
    int32_t hinge;             // the hinge whose words the copies hold, or -1 for PC's
    bool tainted;              // a copy failed its digest: never run again; dropped once no entry runs it
    const CtrPlayFight* suspect; // a fight whose entries run bytes found not to be the builder's: unsafe until they are
    int32_t room;              // the room of the last call
    bool refused;              // a veto holds until the room changes
    bool foreignSaid;          // the line for a call with another store was logged
    char why[256];             // the last unsafe finding: the fight's number and the entry
} CtrPlayState;

#define CTR_PLAY_STATE_INIT {nullptr, nullptr, nullptr, {nullptr}, {0}, 0, -1, false, nullptr, -1, false, false, {0}}

uint64_t CtrPlay_digest(const uint8_t* bytes, uint32_t length);
int32_t CtrPlay_pets(const CtrPlayGroup* group, int32_t hinge);
// A global's real value as a group: false unless it is finite, integral and in int32 range.
bool CtrPlay_wholeNumber(double d, int32_t* out);
// The Split value of a site for hinge rows H.
int32_t CtrPlay_splitValue(const CtrPlayFight* fight, const CtrPlaySite* site, int32_t hinge);
CtrPlayOutcome CtrPlay_frame(CtrPlayState* st, const CtrPlayTable* table, const CtrPlayEnv* env, uint32_t playId, int32_t hinge);
// Puts Original back at a room/store exit, irrespective of the current play.
CtrPlayOutcome CtrPlay_restore(CtrPlayState* st, const CtrPlayEnv* env);
// Before the store is freed: Original back, then the block released whatever is left (nothing runs it after this).
void CtrPlay_release(CtrPlayState* st, const CtrPlayEnv* env);

// The runner's: the core with the runner's room, globals and bytecode, and the generated table.
struct Runner;
CtrPlayOutcome CtrPlay_onBattleFrame(struct Runner* runner, uint32_t playId, int32_t hinge);
#ifdef CTRPORT_FLIGHT_PLAY
#include "real_type.h"
void CtrPlay_enterRoom(struct Runner* runner);
void CtrPlay_reset(struct Runner* runner);
// The entry boundary, at CtrPlay_reset's end (every room entry, a room's restart too, and the runner's reset): after
// the engine's flight ends (its summary said, no flight left to count the adapter's interval ends, as when the adapter
// left at the next room's Draw), the composer's adapter (ctr_m0b.inc; absent without it) ends the battle the entry
// held, so the next entry starts cold: no admission, latched play, refusal or decline of the last one is taken for it.
void CtrPlay_entryEnding(struct Runner* runner) __attribute__((weak));

// Published only once an encounter has been admitted. The runner identity also guards engine hooks on other runners.
extern CtrFlightEncounter* ctrPlayFlight;
extern const struct Runner* ctrPlayFlightRunner; // an eligible entry or an admitted flight
static inline CtrFlightEncounter* CtrPlay_flight(const struct Runner* runner) {
    CtrFlightEncounter* flight = ctrPlayFlight;
    return flight && ctrPlayFlightRunner == runner ? flight : nullptr;
}
const CtrPlayFight* CtrPlay_entryFight(const struct Runner* runner);
bool CtrPlay_flightAllowed(const struct Runner* runner, uint32_t play);
bool CtrPlay_originalRoomSettled(const struct Runner* runner);
// Attack gates (play_gate.c; flight_play.h, CtrFlightGate): aot_play.c's table, absent from a build without one.
extern const CtrFlightGateTable CtrPlay_gates __attribute__((weak));
// The admitted encounter whose plan is a gate's, with its gate in *gate; nullptr for every other plan or none.
CtrFlightEncounter* CtrPlay_gateEncounter(struct Runner* runner, const CtrFlightGate** gate);
// The platform's calls around a Step of a gate's encounter (the frame's runner->frameCount, before the Step):
// CtrPlay_gateArm arms the coming Step from its word (flight_play.h, CTR_GATE_*): `due` arms it to be taken, a decision
// still to come before any of its events (the frame's end decided after its Begin Step), which CtrPlay_gateArm with
// due false then replaces; CtrPlay_gateDue says one is awaited. CtrPlay_gateSettle, after the Step and before its
// Draw, reads back what the Step did with the branch and only then saves or puts back the attack's entry phase.
void CtrPlay_gateArm(struct Runner* runner, uint32_t word, bool due);
bool CtrPlay_gateDue(const struct Runner* runner);
void CtrPlay_gateSettle(struct Runner* runner);

enum MadDummyMissilePhase { G45_BEFORE_STEP, G45_BEFORE_MOTION, G45_AFTER_MOTION };
void CtrPlay_madDummyMotion(struct Runner* runner, enum MadDummyMissilePhase phase);
// The motion phases' call (runner.c, G45_BEFORE_MOTION and G45_AFTER_MOTION): a hinge transit's phase for a flight
// with no Mad Dummy, else CtrPlay_madDummyMotion (play_change.c, play/hinge_transit.inc's late area).
void CtrPlay_flightMotion(struct Runner* runner, enum MadDummyMissilePhase phase);
void CtrPlay_madDummyCottonFinishStep(struct Runner* runner);
struct Instance;
struct Renderer;
// Pure queries for the admitted camera sprite client (never modify live alpha or the encounter map).
bool CtrFieldTear_camfight(struct Renderer* renderer);
bool CtrFieldTear_camclaim(struct Renderer* renderer, const struct Instance* owner, int32_t tpag,
                           float xs, float ys, float ang, float alpha);
bool CtrPlay_madDummyDeferCleanup(struct Runner* runner, struct Instance* shot);
// The rule is resolved at the first motion pass. No other flight needs stream collision or reaction work.
static inline bool CtrPlay_stream(const CtrFlightEncounter* flight) {
    return flight && flight->transit && flight->transit->extend;
}
// Mettaton's yellow shots past PC's end (play/shot_life.inc): runner.c Runner_destroyInstance's
// first hold (a kept shot, then Mad Dummy cleanup); a collision_rectangle's candidate (collision_gm14.c:
// CtrPlay_shotRect's rows, then CtrPlay_shotMet after a held shot's hit); a collision event's pair (z_hitcheck.c
// Hitcheck_pair: CtrPlay_shotPairRows; runner.c's pairs with no precise test: CtrPlay_shotBoxesApart).
bool CtrPlay_destroyKeeps(struct Runner* runner, struct Instance* inst);
int32_t CtrPlay_shotRect(struct Runner* runner, struct Instance* self, struct Instance* inst, double* y1, double* y2,
                         bool list);
void CtrPlay_shotMet(struct Runner* runner, struct Instance* self, struct Instance* inst, double y1, double y2);
int32_t CtrPlay_shotPairRows(struct Instance* a, struct Instance* b, double* lo, double* hi);
bool CtrPlay_shotBoxesApart(struct Instance* a, struct Instance* b, double aTop, double aBottom, double bTop,
                            double bBottom);
// A yellow shot's tail's placement, the composer's (ctr_m0b.inc, compose.h "a held yellow shot's tail"; absent without
// the composer). CtrPlay_tailLatch keeps the pieces the instance's last Draw was placed by
// on the last composed frame (Compose_tailPieces) as its tail's copy, which its draws are answered by from then on:
// false when there is none to keep, it has no Top piece, or the table is full (then no tail). CtrPlay_tailDrop frees it.
// CtrPlay_tailMap: the copy in room units under the last composed frame's view: the Top's first and last+1 shown rows
// over its Top pieces (top0, top1), the Bottom's first shown row over its Bottom pieces (bottom0, INFINITY: none);
// false with no copy or no Top piece.
typedef struct {
    float top0, top1, bottom0;
} CtrTailMap;
bool CtrPlay_tailLatch(struct Runner* runner, const struct Instance* inst) __attribute__((weak));
void CtrPlay_tailDrop(const struct Instance* inst) __attribute__((weak));
bool CtrPlay_tailMap(const struct Instance* inst, CtrTailMap* map) __attribute__((weak));
// The Top copy of an instance the composed frame shows (ctr_m0b.inc; absent without the composer): CTR_TOP_NONE (no
// copy a shot can meet: an entrant hidden, an instance not landed), CTR_TOP_SHOWN (at its own y) or CTR_TOP_MOVED (an
// entrant's eased copy, *dy from its y).
enum { CTR_TOP_NONE = 0, CTR_TOP_SHOWN = 1, CTR_TOP_MOVED = 2 };
uint32_t CtrPlay_topCopy(const struct Instance* inst, float* dy) __attribute__((weak));
// An opening row is decided before its first motion, from this Step's camera and admitted interval. Each
// Draw and shot query applies the decision under its own scope, including after an omitted Draw.
struct ComposeEntrantPlan;
enum { CTR_ENTRY_NO_FRAME = 0xFF };
uint32_t CtrPlay_entryPlan(struct Runner* runner, int32_t object, float yStart, float vspeed,
                           struct ComposeEntrantPlan* plan) __attribute__((weak));
bool CtrPlay_hasEntryCuts(void);
bool CtrPlay_entryCut(const struct Instance* inst);
// A reaction child (play/shot_life.inc): runner.c's script birth records a declared reaction object's dy from its
// maker's moved Top copy; the drawer (ctr_m0b.inc) asks a child's dy and the rule's reaction objects with their row
// edges (edge[n]: sprite or 0xFFFF, pitch, room width).
void CtrPlay_reactionBirth(struct Runner* runner, const struct Instance* inst);
bool CtrPlay_reactionDy(const struct Instance* inst, float* dy);
uint32_t CtrPlay_reactionObjects(uint16_t* out, uint16_t (*edge)[3], uint32_t most);
// A held shot is past the PC firing budget; the creator's own shot query gets its native count. -1 means stock.
int32_t CtrPlay_shotBirthCount(struct Runner* runner, int32_t object);
// A held shot ends as an instance, never as a renderer-only lingering copy.
bool CtrPlay_shotExtended(struct Runner* runner, const struct Instance* inst);
void CtrPlay_trackFlight(struct Runner* runner, const struct Instance* instance);
// A declared creator's birth (runner.c): CtrPlay_trackFlight, then flagged born for a hinge transit.
void CtrPlay_trackBirth(struct Runner* runner, const struct Instance* instance);
void CtrPlay_forgetFlight(struct Runner* runner, const struct Instance* instance);
void CtrPlay_countFlightDestruction(struct Runner* runner, const struct Instance* instance);
void CtrPlay_copyFlight(struct Runner* runner, const struct Instance* source, const struct Instance* copy);
bool CtrPlay_tracksFlight(const struct Runner* runner, const struct Instance* instance);
float CtrPlay_roomTop(const struct Runner* runner, const struct Instance* instance);
// The admitted G45 knife's object and its Bottom panel edge, or -1 with no such flight. Test only that knife's
// lower exit against its drawn quad. Keep the native lower test when there is no sprite frame to draw.
int32_t CtrPlay_knifeExit(struct Runner* runner, float* bottom);
bool CtrPlay_knifeBelow(struct Runner* runner, const struct Instance* knife, float bottom, bool nativeBelow);
// Omega's lifetimes in Split (play/omega_life.h; play_change.c): the runner whose admitted flight is the table's room,
// latched at admission, else null. runner.c and vm_builtins.c call the rest only for that runner: Outside Room's lower
// bound for an object (PC's receipts for its bucket taken first), the collision pass's self snapshot without the
// instances PC removed or hid, whether to hold an instance's own Step removal, a user event about to run.
extern const struct Runner* ctrPlayLifeRunner;
int32_t CtrPlay_lifeOutside(struct Runner* runner, int32_t object, struct Instance** bucket, int32_t count,
                            int32_t roomWidth, int32_t roomHeight);
void CtrPlay_lifeFilter(struct Runner* runner, int32_t object, struct Instance** list, int32_t count);
bool CtrPlay_lifeKeeps(struct Runner* runner, struct Instance* instance);
void CtrPlay_lifeUser(struct Runner* runner, struct Instance* instance, int32_t subevent);
// Knife-phase centre slot before any repeat/camera placement. No drawable or collision actor exists for it yet.
bool CtrPlay_lifeVacancy(const struct Runner* runner, const struct Instance* act, float place[2]);
// Install the help Draw's prepared green births before animation and normal Step, outside all game/Draw walks.
void CtrPlay_lifeBeforeStep(struct Runner* runner);
#ifdef CTRPORT_OMEGASTEP
// The same births right after the help frame's Draw GUI (omegastep on: play/omega_step.c's OmegaStep_afterDraw).
void CtrPlay_lifeAfterDraw(struct Runner* runner);
#endif
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
int32_t CtrPlay_madDummyHpSlot(struct Runner* runner, const struct Instance* actor);
#endif
// Why an encounter keeps PC gameplay. CtrPlay_declineFlight logs the first one of a fight as one line ending
// "(game frame N; M0B_FLIGHT_*)", the fallback census's form (tools/compose/test_m0b_names.py classifies each name),
// and counts it in the encounter's summary (CtrPlay_reportFlightFallbacks) as expected or unexpected.
typedef enum {
    CTR_FLIGHT_ENTERS = 0,           // no decline: the entry preset permits scene admission
    CTR_FLIGHT_LEGACY_C,             // layout preset C, whose legacy Split is gone (retiredel): unexpected
    CTR_FLIGHT_ORIGINAL,             // the Original layout: expected
    CTR_FLIGHT_MODE_OFF,             // compose_m0b is not 9 (a lab run's own setting)
    CTR_FLIGHT_NO_BACKEND,           // backend 2 not asked, or not in this build
    CTR_FLIGHT_NOT_ADMITTED,         // the encounter's scene did not admit its declared play: unexpected
    CTR_FLIGHT_PACK_LOST,            // the composed layout pack could not be read: unexpected
    CTR_FLIGHT_NO_STATE,             // the adapter's state could not be allocated: unexpected
    CTR_FLIGHT_EARLY_GENERATOR,      // a damaging generator born before the scene's admission: unexpected
    CTR_FLIGHT_EARLY_PROJECTILE,     // a flight projectile born before the scene's admission: unexpected
    CTR_FLIGHT_EARLY_CLOSE_GENERATOR, // the close's trigger generator born before the scene's admission: unexpected
    CTR_FLIGHT_NO_CENTRE,            // G20 declared without its visible-art centre (dx 0): expected
    CTR_FLIGHT_CLOSE_MISMATCH,       // the close predicate's bytes are not the declared game event: unexpected
    CTR_FLIGHT_FLOOR_REFUSED,        // the actor floor copy refused at admission: unexpected
    CTR_FLIGHT_PLACEMENT,            // an admission placement without exactly one live instance: unexpected
    CTR_FLIGHT_DATA_ABSENT           // an object or variable the declaration needs is absent from the game data: unexpected
#ifdef CTRPORT_FLIGHT_PLAY // a flight build's (play or playtest, release included: m0bStepReady); without one, as it was
    , CTR_FLIGHT_TARGETS_REFUSED     // before the first admission, the display settings refuse the Split targets: expected
    , CTR_FLIGHT_NO_TARGETS          // before the first admission, the frame's Split targets were not made or begun: unexpected
#endif
} CtrFlightDecline;
// CTR_FLIGHT_ENTERS when the entry preset permits scene admission, otherwise
// why the encounter keeps PC gameplay. The platform supplies the effective hinge too.
CtrFlightDecline CtrPlay_entrySettings(int32_t* hinge);
void CtrPlay_declineFlight(struct Runner* runner, CtrFlightDecline why);
// The play latch lasts until room exit. A zero request means the drawing
// interval is unavailable. A different nonzero request must still be checked.
uint32_t CtrPlay_flightRequest(const struct Runner* runner, uint32_t requested);
void CtrPlay_flightDrawFallback(struct Runner* runner, const char* route, const char* reason, bool expected);
void CtrPlay_flightIntervalEnded(struct Runner* runner, int32_t room, uint32_t play, const char* reason, bool expected);
void CtrPlay_reportFlightFallbacks(struct Runner* runner);
// The adapter's and endFlight's teardown call: CtrPlay_reportFlightFallbacks, then a hinge transit's summary once.
void CtrPlay_reportFlight(struct Runner* runner);
// Both branch sites are in the digest-checked G45 controller Step.
enum { CTR_G45_ORDINARY_CLOSE = 19644, CTR_G45_FINAL_SPEECH = 23200 };
bool CtrPlay_holdClose(struct Runner* runner, struct Instance* actor);
bool CtrPlay_holdFlightBranch(struct Runner* runner, const uint8_t* branch);
// Called on script births before allocation or Create. Returns whether the new
// instance uses the encounter's expanded Outside Room bounds.
bool CtrPlay_beforeCreate(struct Runner* runner, int32_t object, GMLReal* x, GMLReal* y);
#endif
// The last unsafe finding, for the fatal error screen (empty when there is none).
const char* CtrPlay_unsafeWhy(void);
void CtrPlay_detach(struct Runner* runner);

#ifdef CTRPORT_PLAY_TEST
// Test builds only (the host's play gate; never a player build): stands in for the composer's verdict. Each Step it
// passes the id of the play declared for the runner's room and group when $CTRPORT_PLAY_SPLIT is 1, with the hinge
// rows of $CTRPORT_PLAY_HINGE, and 0 from Step $CTRPORT_PLAY_DROP_FRAME on (simulate losing the compositor). False on
// CTR_PLAY_UNSAFE: the caller must not run the Step (loop.c stops the game with the finding).
bool CtrPlay_hostFrame(struct Runner* runner);
#endif

#endif
