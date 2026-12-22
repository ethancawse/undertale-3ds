// asgdrops: which of G100's late attacks drop the Split box, and the
// ACT/ITEM pick. Plain sections (UNDERTALE links plain-S, which takes no named late area). asg_roll.c keeps its code,
// data and places; two calls reach this file instead of it: the adapter's named-probe sample (ctr_m0b.inc,
// COMPOSE_PORT_NAMED) and m0bAsgStep's Split update (AsgDrops_setSplit). Names that are not asg_loop_weave go on to
// asg_roll's wrapper.
#include "runner.h"
#include "asg_roll.h"
#include "compose/compose_port_probes.h"
#include "stb_ds.h"
#include <string.h>

#define ASG_DROPS_CODE __attribute__((noinline))

// An ACT/ITEM commit's pick until the handover, and the late menu's preview for the coming Step.
typedef struct {
    const Instance* actor; // the held commit's actor and id
    uint32_t actorId;
    uint8_t held;          // the held pick (asgRoll's encoding: the choose index + 1), 0 none
    uint8_t turn;          // its turn + 1, as asgRoll.turn
    uint8_t next;          // what a commit in the Step about to run takes: the stream's preview at its start, 0 none
} AsgDrops;

static AsgDrops asgDrops;
static const char weaveKey[] = "asg_loop_weave";

static ASG_DROPS_CODE GMLReal number(Instance* scope, int32_t var) {
    const RValue* slot = IntRValueHashMap_findSlot(&scope->selfVars, var);
    if (slot != nullptr) {
        if (slot->type == RVALUE_REAL) return slot->real;
        if (slot->type == RVALUE_INT32) return (GMLReal)slot->int32;
    }
    return -1;
}

static ASG_DROPS_CODE bool inBattle(const Runner* runner) {
    return runner->pendingRoom < 0 && !runner->shouldExit &&
           number(runner->vmContext->globalScopeInstance, asgRoll.groupVar) == 100;
}

// ACT (myfight 2) and ITEM (myfight 4) commit with no writer. The battle controller's Step writes the command over
// mnfight 0 on the late turns' menu (turns 20/21); it holds until the handover (myfight 0, mnfight 1), then Alarm 6 and
// mnfight 2's choose (stock host fd_g100_act/fd_g100_item: ACT +42/+44/+53 Steps, ITEM +61/+62/+71, never cancelled).
// The live actor of such a commit (committed), or of the open menu before it (!committed), else nullptr.
static ASG_DROPS_CODE Instance* commandActor(Runner* runner, bool committed) {
    Instance* globals = runner->vmContext->globalScopeInstance;
    GMLReal command = number(globals, asgRoll.commandVar);
    if ((committed ? command != 2 && command != 4 : command != 0) || number(globals, asgRoll.phaseVar) != 0 ||
        !inBattle(runner)) return nullptr;
    Instance** live = runner->instancesByExactObject[asgRoll.actorObject];
    for (ptrdiff_t i = 0; i < arrlen(live); ++i) {
        if (live[i]->active && !live[i]->destroyed) {
            GMLReal turn = number(live[i], asgRoll.turnVar);
            return turn == 20 || turn == 21 ? live[i] : nullptr;
        }
    }
    return nullptr;
}

enum { HELD_GONE, HELD_TEXT, HELD_HANDOVER };

// Where a held commit stands in the game, whatever the drawing: still the same live actor in the same G100 battle, and
// either the command's text (myfight 2/4 over mnfight 0, before Alarm 6) or its handover (myfight 0, mnfight 1, Alarm 6
// done or not). Anything else (options again, another turn, a new actor, a room change, the end) ends it.
static ASG_DROPS_CODE int heldState(Runner* runner) {
    AsgDrops* state = &asgDrops;
    Instance* actor = RUNNER_INSTANCE_BY_ID(runner, state->actorId);
    if (actor == nullptr || actor != state->actor || !actor->active || actor->destroyed || !inBattle(runner))
        return HELD_GONE;
    Instance* globals = runner->vmContext->globalScopeInstance;
    GMLReal command = number(globals, asgRoll.commandVar), phase = number(globals, asgRoll.phaseVar);
    GMLReal turn = number(actor, asgRoll.turnVar);
    if (phase == 0 && (command == 2 || command == 4) && turn == state->turn - 1) return HELD_TEXT;
    if (phase == 1 && command == 0 && (turn == state->turn - 1 || turn == state->turn)) return HELD_HANDOVER;
    return HELD_GONE;
}

// At the start of a G100 Step with Split on, after asg_roll's own update: a held commit at its handover is (again)
// asg_roll's pick, kept here too until the choose (a Step whose frame gate fails makes asg_roll drop its copy; the
// choose and mnfight 2 are one Step of the actor's, so a later Step's start already sees the choose done and ends the
// hold). Otherwise, while the late menu is open, the coming Step's preview. Gameplay alone decides all of it: no read,
// Draw or frame skip moves it, and the live stream is only copied.
static ASG_DROPS_CODE void stepStart(Runner* runner) {
    AsgDrops* state = &asgDrops;
    if (state->held) {
        if (heldState(runner) == HELD_HANDOVER && !asgRoll.pick) {
            asgRoll.pick = state->held;
            asgRoll.turn = state->turn;
            asgRoll.actor = state->actor;
            asgRoll.actorId = state->actorId;
            asgRoll.used = false;
        }
        return;
    }
    if (commandActor(runner, false) == nullptr) return;
    Random preview = runner->random;
    state->next = (uint8_t)(Random_nextUInt32(&preview) % 5 + 1);
}

// m0bAsgStep's Split update. asg_roll's own lifetime wraps (reset, room entry, detach) clear asgRoll, not asgDrops, and
// asg_roll drops Split, with its pick, on any Step its frame gate fails (a target not taken for one Step included). So
// the selection a Draw has shown is owned here, judged by the game and not by that bit, from the commit to the choose:
// a new owner (or a detached, cleared record) starts empty; a commit the game has ended is dropped unused, Split on or
// off; a commit made in the Step just run takes the preview from that Step's start, Split on or off; and a hold in its
// text or handover waits while Split is off and is handed to asg_roll only with Split on, so a choose with Split off
// stays stock. A preview is taken only on a Split Step.
ASG_DROPS_CODE void AsgDrops_setSplit(Runner* runner, bool enabled) {
    AsgDrops* state = &asgDrops;
    bool owned = asgRoll.owner == runner;
    AsgRoll_setSplit(runner, enabled);
    if (!owned || (state->held && heldState(runner) == HELD_GONE)) *state = (AsgDrops){0};
    Instance* actor = !state->held && state->next ? commandActor(runner, true) : nullptr;
    if (actor != nullptr)
        *state = (AsgDrops){.actor = actor, .actorId = actor->instanceId, .held = state->next,
                            .turn = (uint8_t)number(actor, asgRoll.turnVar) + 1};
    state->next = 0;
    if (asgRoll.owner == runner && asgRoll.enabled) stepStart(runner);
}

ASG_DROPS_CODE bool AsgDrops_named(Runner* runner, const ComposePortSettings* settings, const char* name,
                                  float* value) {
    if (strcmp(name, weaveKey) != 0) return ComposePort_named(runner, settings, name, value);
    // The native choice is pick - 1 (choose(0, 1, 2, 3, 4)): 0 the fire ring, 1 the firestorm, 2 the hands, 3 the
    // weaving sine fire, 4 the weaving helix (test_asg_roll checks each branch's generator in the retail bytecode).
    // Only the firestorm and the weaving fire drop the box, whatever the command
    // (an ACT ring stays centred too). Read only: asg_roll's pick, else a held ACT/ITEM commit's, else
    // in the commit's own frame the preview the next Step's start holds.
    uint8_t pick = 0;
    if (asgRoll.owner == runner && asgRoll.enabled) {
        pick = asgRoll.pick ? asgRoll.pick : asgDrops.held;
        if (!pick && asgDrops.next && commandActor(runner, true) != nullptr) pick = asgDrops.next;
    }
    *value = pick == 2 || pick >= 4 ? 1.0f : 0.0f;
    return true;
}
