#ifndef CTR_FLIGHT_PLAY_H
#define CTR_FLIGHT_PLAY_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// Object indices are resolved against the player's own data. A generator's birth
// is the commit point for a deadline. Its ordinary alarms still run game code.
typedef struct {
    int32_t creator, generator, pcFrames;
    const uint16_t* extraFrames; // indexed by effective hinge minus the fight's hingeMin
} CtrFlightDeadline;

typedef struct {
    int32_t creator, object;
    bool inherit; // attached effect: creator already supplies translated coordinates
    uint16_t companion; // fixed start only: live object index + 1, moved with the new object
} CtrFlightBirth;

typedef struct {
    double attack;
    int32_t pcFrames; // zero matches any starting countdown
    const uint16_t* extraFrames;
} CtrFlightPattern;

typedef struct {
    int32_t object, generator, codeIndex, selector;
    uint32_t offset, length;
    uint64_t digest;
    const char* entry;
    uint32_t patternCount;
    const CtrFlightPattern* patterns;
} CtrFlightClose;

static inline int32_t CtrFlight_closeExtra(const CtrFlightClose* close, double attack,
                                         int32_t countdown, uint32_t hingeIndex) {
    for (uint32_t i = 0; i < close->patternCount; ++i) {
        const CtrFlightPattern* p = close->patterns + i;
        if (attack == p->attack && (!p->pcFrames || countdown == p->pcFrames))
            return p->extraFrames[hingeIndex];
    }
    return 0;
}

enum { CTR_STRETCH_HOLD_PC_POSE, CTR_STRETCH_NATIVE_POSE };

// A stream rule's reaction pair (play/shot_life.inc), and its object's row edge (compose.h ComposeFrame.reactEdge):
// the sprite of the row the child's Draw lays out from its x, `edgePitch` room units apart, to its two ends (the
// room's width `edgeWidth`), whose last tiles the composer copies outward across the Top's gutters when the row is
// moved. edgeSprite -1: no row edge.
typedef struct {
    int32_t creator, object;
    int32_t edgeSprite;
    uint16_t edgePitch, edgeWidth;
} CtrFlightReaction;

// A hinge-transit flight's rule (play/hinge_transit.inc; k = 1.3): the projectiles its births
// track (one object, born of the declared creators only; never a copy) move vertically kNum/kDen times as fast while
// their drawn image is wholly inside the hidden band, in the allowed directions (CTR_HINGE_DOWN/UP). The band is the
// room view's panel rows [bandRow, bandRow + H) (H the hinge latched at room entry, viewHeight / 240 room units a
// row); a view of another height refuses the Step. The band is read from the camera after the Step's motion pass, the
// one the Step's Draw uses. A Step moves nothing unless the declared state holds: instance variable gateVar of the
// first live instance of gateObject equals gateValue (Omega: the master object's dcon == 0). The rules
// are their own table (CtrPlay_transits, by play number), so the plan records of the other flights keep their size.
typedef struct {
    int32_t object;
    int32_t kNum, kDen;
    union {
        int32_t bandRow;
        int32_t stretchPose; // CTR_STRETCH_*; the same slot in the separate stretch rule
    };
    int32_t viewHeight;
    uint32_t directions;
    int32_t gateObject, gateValue;
    const char* gateVar;
    // A stretch transit (play/shot_stretch.inc): the scene's two_endpoint
    // row this many minus one places the projectile, and its Steps move it so that its drawn row moves as PC's
    // (play/shot_stretch.h); stretchPose selects whether to keep updating the native pose until the real hit.
    // 0: the band transit above.
    int32_t stretch;
    // Yellow shots (play/shot_life.inc): extend 1 keeps a shot past PC's end (its
    // own Step's destroy at y < 0) until its top leaves the Top's row 0, its pose held from that Step, crossing the
    // hinge k times as fast only while wholly hidden. stream (an object index plus one; 0: none): while one of its
    // instances lives (the attack's generator: the box landed on the Bottom, the Top the stream above it across the
    // hinge), such a shot meets the Top's incoming projectiles through their own tests. A rule written without them
    // (zero) is neither.
    int32_t stream;
    int32_t extend;
    // A stream rule's reaction children (play/shot_life.inc CtrPlay_reactionBirth): each (creator, object) pair's
    // object, made by that entrant's own code while its Top copy is moved, draws its Top copy at that copy's place.
    // Every other rule: none (0, NULL).
    uint32_t reactionCount;
    const CtrFlightReaction* reactions;
} CtrFlightTransit;

typedef struct {
    uint32_t play;
    const CtrFlightTransit* rule;
} CtrFlightTransitRow;

typedef struct {
    uint32_t count;
    const CtrFlightTransitRow* rows;
} CtrFlightTransits;

// The transit counters' faults (unexpected: the run's fallback gate fails on any) and Steps the rule sat out by design.
enum {
    CTR_TRANSIT_MOVED,     // moved by more than its own speed in the Step (a script, a sprite message)
    CTR_TRANSIT_TURNED,    // its velocity changed after it first moved
    CTR_TRANSIT_LAW,       // a path, friction or gravity
    CTR_TRANSIT_SPRITE,    // no drawn extent (no sprite, a frame without its texture item)
    CTR_TRANSIT_VIEW,      // the room view is not the declared height
    CTR_TRANSIT_DRAW_LOST, // a Step moved faster on the composed route, and the next Step's route was not composed
    CTR_TRANSIT_STRETCH,   // a composed Step of a stretch transit without the row's rest terms or one of each endpoint
    CTR_TRANSIT_FAULTS
};

typedef struct {
    const char* timerGlobal;
    float dx, baseRows, roomPerRow; // dx in room units, baseRows in panel rows
    uint32_t deadlineCount, birthCount;
    const CtrFlightDeadline* deadlines;
    const CtrFlightBirth* births;
    uint32_t placementCount;
    const int32_t* placement; // existing single instances moved before the first composed Draw
    const CtrFlightClose* close;
    float dy; // a fixed-shift flight's (Flowey's room fight): every birth lands this many room units lower, any hinge
} CtrFlightPlan;

typedef struct {
    const struct CtrPlayFight* fight;
    int32_t hinge;
    float roomTop;
    uint32_t actorFloorEntry; // code index plus one while the translated Draw copy is active
    const uint8_t* closeBranch;
    int32_t releaseFrame;
    int32_t closeExtra;
    const CtrFlightDeadline* lastDeadline;
    uint32_t lastCreator;
    int32_t lastBirthFrame;
    uint32_t unexpectedRefusals;
    uint32_t expectedDraws, unexpectedDraws;
    uint32_t expectedEnds, unexpectedEnds, interpretedDraws;
    uint32_t cottonSoulConsumedBeforeExit;
    uint32_t rendererReadmissions, rendererPhaseChanges;
    // hinge transit (play/hinge_transit.inc): this Step's route as the Split adapter prepared it before the Step ran
    // (ctr_m0b.inc m0bPlayStep: the Step's runner frame plus one, positive for the composed interval, negative for the
    // existing route: before admission, an interval lost, a veto; any other value is not this Step's), the rule
    // (resolved once: state 0 not yet, 1 none, 2 this one), whether the Step before moved a projectile faster, the
    // wave's and the encounter's counts, faults and Steps sat out by design. A flight without a rule whose plan has a
    // re-entry hidden crossing (play_change.c reentryHidden) uses the route, the faults, the sped and faster counts and
    // the Steps sat out on the existing route for it.
    int32_t transitRoute;
    const CtrFlightTransit* transit;
    uint8_t transitState;
    bool transitMovedLast;
    uint32_t transitPetals, transitSteps;
    uint32_t transitSped, transitFaster;
    uint32_t transitFault[CTR_TRANSIT_FAULTS];
    uint32_t transitUnrouted, transitGated;
    // stretch transit (play/shot_stretch.inc): the row's terms at rest for this Step as the Split adapter read them
    // from the interval before the Step ran (ctr_m0b.inc m0bStepRoute, Compose_twoRest; stretchRoute is the Step's
    // runner frame plus one when they are this Step's, else 0), and the endpoints' objects (the row's probes)
    int32_t stretchRoute;
    float stretchFrom, stretchTo;
    int32_t stretchFromObject, stretchToObject, stretchHinge;
    // yellow shots (play/shot_life.inc): the Step's runner frame plus one when the adapter found the last composed
    // frame's split landed (lift 0, no ride: ctr_m0b.inc m0bStepRoute), else 0; the shots kept past PC's end, those
    // removed at the Top's row 0, the Top meetings reported, and the Steps a kept shot moved faster while wholly
    // hidden. The current Step's (shot, asker) pairs deduplicate reports without suppressing target queries.
    int32_t streamRoute;
    uint32_t lifeEnded, lifeGone, lifeMeets, lifeFaster;
    uint32_t lifeMetStep;
    uint64_t* lifeMetPairs;
} CtrFlightEncounter;

// Counts advance on every occurrence. In long refusal streaks, print one
// progress line every 256 occurrences and leave the final total to the summary.
static inline bool CtrFlight_logFallback(uint32_t count) {
    return count == 1 || (count != 0 && (count & 255u) == 0);
}

static inline bool CtrFlight_usesActorFloor(const CtrFlightEncounter* e, int32_t codeIndex) {
    return e != NULL && codeIndex >= 0 && e->actorFloorEntry == (uint32_t)codeIndex + 1;
}

// Repeated children of the same instance in a single Step see the already
// extended clock. Every other birth must see the declared PC start value.
static inline bool CtrFlight_setDeadline(CtrFlightEncounter* e, const CtrFlightDeadline* d,
                                        uint32_t creator, int32_t frame, int32_t value, int32_t extended) {
    if (value != d->pcFrames &&
        !(value == extended && e->lastDeadline == d && e->lastCreator == creator && e->lastBirthFrame == frame))
        return false;
    e->lastDeadline = d;
    e->lastCreator = creator;
    e->lastBirthFrame = frame;
    return true;
}

// Called only when the game's complete close condition evaluated true. On
// release the ordinary event takes its branch, consuming this attack's hold.
static inline bool CtrFlight_holdClose(int32_t* release, int32_t frame, int32_t extra) {
    if (*release < 0) *release = frame + extra;
    if (frame < *release) return true;
    *release = -1;
    return false;
}

// An attack gate (So Sorry, play UT.G140.gate: his attack starts only once he is wholly on the
// bottom panel). Its play's plan is main's CtrFlightPlan whose close is the gate's branch (generator -1, no patterns:
// bound by bindClose, never a generator's). The VM asks main's CtrPlay_holdClose at that branch, unchanged; the gate
// drives it by data: before the branch's Step, the platform arms the encounter's releaseFrame and closeExtra (the
// timed close's own fields, which no birth of a gate's plan writes) from its decision for that Step (play_gate.c,
// CtrPlay_gateArm), so CtrFlight_holdClose holds the branch on that Step only while the Split has not brought him down,
// for at most `most` Steps a wait; every other part of every Step runs as on PC. `phaseObject`.`phaseVar` (a self
// varID) is the attack's entry phase (his body's siner, written by nothing but its Create and Draw): read back after
// a wait's first held Step and put back after the Step whose branch was taken, before that Step's Draw, the attack's
// first read of it; never written on a Step whose branch was not asked. The records live in the gate's own late
// section; CtrFlightPlan and CtrFlightEncounter keep their shapes.
typedef struct {
    const CtrFlightPlan* plan;
    const char* latch; // the compose scene's latch probe that says this turn brings him down
    uint32_t most;
    int32_t phaseObject, phaseVar;
} CtrFlightGate;
typedef struct {
    uint32_t count;
    const CtrFlightGate* const* gates;
} CtrFlightGateTable;

// The platform's word for a gate's coming Step: WAIT (the Split draw of this frame stands for the fight and has not
// brought him down on a turn that does), DOWN (he is down, or the turn does not bring him down), REFUSED (no Split
// draw of this frame for the fight: the interval is gone or not admitted, the draw is not ready, or the frame's end
// holds). UNDECIDED: the provisional arm's, before the frame's end is decided.
enum { CTR_GATE_UNDECIDED, CTR_GATE_WAIT, CTR_GATE_DOWN, CTR_GATE_REFUSED };

// closeExtra of an armed gate encounter. Admission leaves it 0 (and releaseFrame -1), so an encounter the wait did not
// arm, a new one at a reused address included, never reads as armed.
#define CTR_FLIGHT_GATE_MARK 1

// One wait (the gate's whole mutable state, 40 B on ARM): the encounter it armed, the Steps held, the first and the
// last held Step, the Step armed for, how (hold; due: provisional, a decision awaited), the word, and the entry phase
// of instance `phaseId`.
typedef struct {
    const CtrFlightEncounter* owner;
    uint32_t steps;
    int32_t from, last, armed;
    uint32_t phaseId;
    bool saved, hold, due;
    uint8_t word;
    double phase;
} CtrFlightGateWait;

// What the Step armed for did with the branch, read back from CtrFlight_holdClose's writes: a hold armed as
// (-1, MARK) is HELD once the branch was asked on it (releaseFrame armed + 1), a release armed as (armed, MARK) is
// TAKEN (-1); either left as armed is UNASKED. FRESH: no arm of this wait for the Step before `frame` on this
// encounter (a new encounter, at a reused address too, whose fields are admission's; a Step with no arm).
enum { CTR_GATE_FRESH, CTR_GATE_HELD, CTR_GATE_TAKEN, CTR_GATE_UNASKED };
static inline int CtrFlight_gateSeen(const CtrFlightGateWait* w, const CtrFlightEncounter* e, int32_t frame) {
    if (w->owner != e || e->closeExtra != CTR_FLIGHT_GATE_MARK || w->armed != frame - 1) return CTR_GATE_FRESH;
    if (w->hold) return e->releaseFrame == frame ? CTR_GATE_HELD : CTR_GATE_UNASKED;
    return e->releaseFrame < 0 ? CTR_GATE_TAKEN : CTR_GATE_UNASKED;
}

// Arms the Step of `frame`: held if its branch is asked (CtrFlight_holdClose sets releaseFrame to frame + 1), else
// taken; an arm never reaches the next Step, whose own arm replaces it.
static inline void CtrFlight_gateArm(CtrFlightGateWait* w, CtrFlightEncounter* e, int32_t frame, bool hold) {
    w->owner = e;
    w->armed = frame;
    w->hold = hold;
    e->releaseFrame = hold ? -1 : frame;
    e->closeExtra = CTR_FLIGHT_GATE_MARK;
}

#endif
