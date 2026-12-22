// Attack gates (So Sorry, play UT.G140.gate; flight_play.h, CtrFlightGate). The VM asks main's CtrPlay_holdClose,
// unchanged, on the admitted flight's bound close branch (vm.c OP_BF, closeBranch); for a gate's plan that branch is
// the attack's start, and CtrFlight_holdClose answers it from the encounter's releaseFrame and closeExtra. The
// platform arms those two fields for each Step before it runs (CtrPlay_gateArm: held while the Split has not brought
// the enemy down, at most `most` Steps a wait; nothing else of the Step waits) and reads back after it what the Step
// did with the branch (CtrPlay_gateSettle), the only place the attack's entry phase is read or written. Everything
// here is in the gate's own late sections (.text_g140gate, .rodata_g140gate, .bss_g140gate), so no earlier code,
// record or static moves; play_change.c, the VM and the CtrFlightPlan/CtrFlightEncounter shapes are main's.
#include "play/play_change.h"

#ifdef CTRPORT_FLIGHT_PLAY
#include "instance.h"
#include "log.h"
#include "runner.h"

#ifdef __3DS__
#define GATE_CODE __attribute__((noinline, noipa, used, optimize("Os", "no-jump-tables"), section(".text_g140gate")))
#define GATE_DATA __attribute__((section(".rodata_g140gate")))
#define GATE_BSS __attribute__((section(".bss_g140gate,\"aw\",%nobits @")))
#else
#define GATE_CODE __attribute__((noinline))
#define GATE_DATA
#define GATE_BSS
#endif

// The one wait (40 B; flight_play.h). Zero at boot; it follows one encounter, and starts afresh whenever the
// encounter it armed is not the admitted one or does not carry its arm (a new encounter, at a reused address too).
static CtrFlightGateWait gateWait GATE_BSS;

static const char gateLog[] GATE_DATA =
    "G%d attack gate: held Steps %d-%d (%u), the attack starts at Step %d (%s); entry phase %s %g (was %g)\n";
static const char gateDropLog[] GATE_DATA =
    "G%d attack gate: held Steps %d-%d (%u), then Step %d did not ask the branch: the wait is dropped, phase %g kept\n";
static const char gateDown[] GATE_DATA = "the enemy down";
static const char gateLimit[] GATE_DATA = "its limit, the enemy not yet down: unexpected";
static const char gateRefused[] GATE_DATA = "the Split draw refused or gone, the enemy not down";
static const char gateUndecided[] GATE_DATA = "no frame end decided before the Step";
// By the word the release was armed on (flight_play.h, CTR_GATE_*); a table of the gate's own, so no switch table
// lands in the object's .rodata.
static const char* const gateWhy[4] GATE_DATA = {gateUndecided, gateLimit, gateDown, gateRefused};
static const char gatePut[] GATE_DATA = "put back to";
static const char gateKept[] GATE_DATA = "not put back, kept";

// The gate of the admitted flight's plan, or nullptr: only a gate's close (generator -1) is looked up, in the gate
// table (one row in UNDERTALE).
GATE_CODE CtrFlightEncounter* CtrPlay_gateEncounter(Runner* runner, const CtrFlightGate** gate) {
    CtrFlightEncounter* e = CtrPlay_flight(runner);
    const CtrFlightClose* close = e ? e->fight->flight->close : nullptr;
    if (&CtrPlay_gates == nullptr || close == nullptr || close->generator >= 0) return nullptr;
    for (uint32_t i = 0; CtrPlay_gates.count > i; i++)
        if (CtrPlay_gates.gates[i]->plan == e->fight->flight) return *gate = CtrPlay_gates.gates[i], e;
    return nullptr;
}

// The entry phase's instance: the phase object's first live instance, or nullptr.
static GATE_CODE Instance* gatePhaseOwner(Runner* runner, const CtrFlightGate* gate) {
    if (runner->instancesByObject == nullptr || 0 > gate->phaseObject) return nullptr;
    Instance** list = runner->instancesByObject[gate->phaseObject];
    for (ptrdiff_t k = 0; arrlen(list) > k; k++)
        if (!list[k]->destroyed) return list[k];
    return nullptr;
}

// The entry phase's slot on `owner`, or nullptr: a number already there (never inserted, freed or allocated). Read
// and written in place, so no out-of-line helper or string of instance.h's leaves this section.
static inline __attribute__((always_inline)) RValue* gatePhaseSlot(Instance* owner, const CtrFlightGate* gate) {
    RValue* v = owner ? IntRValueHashMap_findSlot(&owner->selfVars, gate->phaseVar) : nullptr;
    return v != nullptr && (v->type == RVALUE_REAL || v->type == RVALUE_INT32) ? v : nullptr;
}
static inline __attribute__((always_inline)) double gatePhaseOf(const RValue* v) {
    return v->type == RVALUE_REAL ? (double) v->real : (double) v->int32;
}

// The wait of `e`: afresh unless it armed `e` and `e` still carries an arm (admission's fields say it does not).
static GATE_CODE CtrFlightGateWait* gateWaitOf(CtrFlightEncounter* e) {
    CtrFlightGateWait* w = &gateWait;
    if (w->owner != e || e->closeExtra != CTR_FLIGHT_GATE_MARK) *w = (CtrFlightGateWait) {.owner = e, .armed = INT32_MIN};
    return w;
}

GATE_CODE void CtrPlay_gateArm(Runner* runner, uint32_t word, bool due) {
    const CtrFlightGate* gate = nullptr;
    CtrFlightEncounter* e = CtrPlay_gateEncounter(runner, &gate);
    if (e == nullptr) return;
    CtrFlightGateWait* w = gateWaitOf(e);
    w->due = due;
    w->word = (uint8_t) word;
    CtrFlight_gateArm(w, e, (int32_t) runner->frameCount, !due && word == CTR_GATE_WAIT && gate->most > w->steps);
}

GATE_CODE bool CtrPlay_gateDue(const Runner* runner) {
    const CtrFlightGateWait* w = &gateWait;
    return w->due && w->armed == (int32_t) runner->frameCount && w->owner == CtrPlay_flight(runner);
}

// flatten: the hash map's slot lookup is inlined here, so no out-of-line copy of it lands in the object's .text.*.
GATE_CODE __attribute__((flatten)) void CtrPlay_gateSettle(Runner* runner) {
    CtrFlightGateWait* w = &gateWait;
    const CtrFlightGate* gate = nullptr;
    CtrFlightEncounter* e = CtrPlay_gateEncounter(runner, &gate);
    int32_t frame = (int32_t) runner->frameCount; // the Step armed for has run: armed + 1
    int seen = e != nullptr ? CtrFlight_gateSeen(w, e, frame) : CTR_GATE_FRESH; // w->owner is compared, never read
    w->due = false;
    if (e == nullptr || seen == CTR_GATE_FRESH) { // the encounter ended in the Step, or no arm of this wait was run
        *w = (CtrFlightGateWait) {.armed = INT32_MIN};
        return;
    }
    Instance* owner = gatePhaseOwner(runner, gate);
    RValue* v = gatePhaseSlot(owner, gate);
    if (seen == CTR_GATE_HELD) { // the branch was held: the attack PC would have begun in that Step
        if (w->steps++ == 0) {
            w->from = w->armed;
            w->saved = v != nullptr;
            if (v) w->phase = gatePhaseOf(v), w->phaseId = owner->instanceId;
        }
        w->last = w->armed;
        return;
    }
    if (w->steps != 0) {
        if (seen == CTR_GATE_TAKEN) { // the attack began in that Step; its Draw, the phase's first reader, is next
            bool put = w->saved && v != nullptr && owner->instanceId == w->phaseId;
            double was = v ? gatePhaseOf(v) : 0.0;
            if (put) *v = (RValue) {.type = RVALUE_REAL, .real = (GMLReal) w->phase}; // a number over a number
            const char* why = gateWhy[w->word & 3u];
            logInfo(gateLog, (int) e->fight->group, (int) w->from, (int) w->last, (unsigned) w->steps, (int) w->armed, why,
                    put ? gatePut : gateKept, put ? w->phase : was, was);
            if (w->word == CTR_GATE_WAIT) ++e->unexpectedRefusals;
        } else { // not asked: the turn moved on; nothing of the game's is written
            logInfo(gateDropLog, (int) e->fight->group, (int) w->from, (int) w->last, (unsigned) w->steps, (int) w->armed,
                    v ? gatePhaseOf(v) : 0.0);
        }
    }
    w->steps = 0;
    w->saved = false;
}
#endif
