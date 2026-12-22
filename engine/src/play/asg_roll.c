#include "runner.h"
#include "asg_roll.h"
#include "binary_utils.h"
#include "compose/compose_port_probes.h"
#include "reach_gate.h"
#include "stb_ds.h"

#if defined(__3DS__)
#define ASG_ROLL_CODE __attribute__((noinline, section(".text_asgroll")))
#define ASG_ROLL_RO __attribute__((section(".rodata_asgroll")))
#define ASG_ROLL_BSS __attribute__((section(".bss_asgroll,\"aw\",%nobits @")))
_Static_assert(sizeof(AsgRoll) + sizeof(BuiltinFunc) == 56, "Asgore provision BSS size");
#else
#define ASG_ROLL_CODE
#define ASG_ROLL_RO
#define ASG_ROLL_BSS
#endif

AsgRoll asgRoll ASG_ROLL_BSS;
static BuiltinFunc stockChoose ASG_ROLL_BSS;

#define COMPOSE_NAMED(name, sample) static const char probeKey_##name[] ASG_ROLL_RO = #name;
#include "compose/compose_named.h"
#undef COMPOSE_NAMED

const char* const ComposePort_namedAdmission[] ASG_ROLL_RO = {
#define COMPOSE_NAMED(name, sample) probeKey_##name,
#include "compose/compose_named.h"
#undef COMPOSE_NAMED
    nullptr,
};

#if defined(__3DS__)
// The appended admission catalog (compose_port_probes.h): the stock names, then the names that
// were added after the original table froze, as in the provider (COMPOSE_NAMED_CAPTION_ONLY). m0bNamed reads this one.
#define ASG_ROLL_CAP_RO __attribute__((section(".rodata_capanchor")))
#define COMPOSE_NAMED_CAPTION_ONLY
#define COMPOSE_NAMED(name, sample) static const char captionKey_##name[] ASG_ROLL_CAP_RO = #name;
#include "compose/compose_named.h"
#undef COMPOSE_NAMED
#undef COMPOSE_NAMED_CAPTION_ONLY
const char* const ComposePort_namedAdmissionCaption[] ASG_ROLL_CAP_RO = {
#define COMPOSE_NAMED(name, sample) probeKey_##name,
#include "compose/compose_named.h"
#undef COMPOSE_NAMED
#define COMPOSE_NAMED_CAPTION_ONLY
#define COMPOSE_NAMED(name, sample) captionKey_##name,
#include "compose/compose_named.h"
#undef COMPOSE_NAMED
#undef COMPOSE_NAMED_CAPTION_ONLY
    nullptr,
};

// The adapter's create, then the caption's create-at rows (platform/3ds/diag/ctr_m0b_cap.c), in place of the real
// call below: the same tail, the same two arguments.
void CtrM0b_capCreated(Runner* runner, Instance* inst);
#define ASG_ROLL_CREATED CtrM0b_capCreated
#else
#define ASG_ROLL_CREATED __real_CtrM0b_instanceCreated
#endif

void __real_UtFlames_registerAll(VMContext* vm);
void __real_CtrM0b_instanceCreated(Runner* runner, Instance* instance);
void __real_CtrPlay_reset(Runner* runner);
void __real_CtrPlay_enterRoom(Runner* runner);
void __real_CtrPlay_detach(Runner* runner);
bool __real_ComposePort_named(Runner* runner, const ComposePortSettings* settings, const char* name, float* value);

// The same WAD16 sites in both retail stores. The VM exposes the return IP on both call paths.
enum { HIT_IP = 0x1cc, MISS_IP = 0x40c, ROLL_IP = 0xd34, G100 = 100 };
static const char stepName[] ASG_ROLL_RO = "gml_Object_obj_asgoreb_Step_0";
static const char hitName[] ASG_ROLL_RO = "gml_Object_obj_asgoreb_Alarm_3";
static const char actorName[] ASG_ROLL_RO = "obj_asgoreb";
static const char writerName[] ASG_ROLL_RO = "obj_dmgwriter";
static const char groupName[] ASG_ROLL_RO = "battlegroup";
static const char turnName[] ASG_ROLL_RO = "turns";
static const char commandName[] ASG_ROLL_RO = "myfight";
static const char phaseName[] ASG_ROLL_RO = "mnfight";
static const char choiceName[] ASG_ROLL_RO = "ch";
static const char chooseName[] ASG_ROLL_RO = "choose";
static const char createName[] ASG_ROLL_RO = "instance_create";
static const char unsupported[] ASG_ROLL_RO = "Asgore late pick: UNEXPECTED ASG_ROLL_SITE: native sites do not match; stock choice\n";
static const char missed[] ASG_ROLL_RO = "Asgore late pick: UNEXPECTED ASG_ROLL_MISSED: native choice did not consume turn %d\n";
static const char dropped[] ASG_ROLL_RO = "Asgore late pick: EXPECTED ASG_ROLL_DROPPED: turn %d (%s)\n";
static const char splitLost[] ASG_ROLL_RO = "Split lost";
static const char restarted[] ASG_ROLL_RO = "restart";
static const char entered[] ASG_ROLL_RO = "room entry";
static const char detached[] ASG_ROLL_RO = "runner detached";
static const char fightLeft[] ASG_ROLL_RO = "left fight";
static const char actorLost[] ASG_ROLL_RO = "actor gone";
static const char turnChanged[] ASG_ROLL_RO = "turn changed";
static const char commandEnded[] ASG_ROLL_RO = "command ended";

static ASG_ROLL_CODE int32_t codeId(VMContext* vm, const char* name) {
    ptrdiff_t i = shgeti(vm->codeIndexByName, name);
    return i < 0 ? -1 : vm->codeIndexByName[i].value;
}

static ASG_ROLL_CODE int32_t varId(VMContext* vm, const char* name) {
    ptrdiff_t i = shgeti(vm->varNameMap, name);
    return i < 0 ? -1 : vm->varNameMap[i].value;
}

static ASG_ROLL_CODE bool callIs(const DataWin* data, const uint8_t* at, uint16_t argc, const char* name) {
    uint32_t fn = BinaryUtils_readUint32Aligned(at + 4); // VM_create has already resolved the operands
    return BinaryUtils_readUint32Aligned(at) == (0xd9020000u | argc) && fn < data->func.functionCount &&
           strcmp(data->func.functions[fn].name, name) == 0;
}

static ASG_ROLL_CODE bool bindSites(Runner* runner) {
    AsgRoll* state = &asgRoll;
    VMContext* vm = runner->vmContext;
    DataWin* data = runner->dataWin;
    state->stepCode = codeId(vm, stepName);
    state->hitCode = codeId(vm, hitName);
    state->groupVar = varId(vm, groupName);
    state->turnVar = varId(vm, turnName);
    state->commandVar = varId(vm, commandName);
    state->phaseVar = varId(vm, phaseName);
    if (state->stepCode < 0 || state->hitCode < 0 || state->groupVar < 0 || state->turnVar < 0 ||
        state->commandVar < 0 || state->phaseVar < 0) return false;

    state->actorObject = state->writerObject = -1;
    for (uint32_t i = 0; i < data->objt.count; ++i) {
        const GameObject* object = &data->objt.objects[i];
        if (!object->present) continue;
        if (strcmp(object->name, actorName) == 0) state->actorObject = (int32_t)i;
        else if (strcmp(object->name, writerName) == 0) state->writerObject = (int32_t)i;
        if (state->actorObject >= 0 && state->writerObject >= 0) break;
    }
    if (state->actorObject < 0 || state->writerObject < 0) return false;

    CodeEntry* stepEntry = &data->code.entries[state->stepCode];
    CodeEntry* hitEntry = &data->code.entries[state->hitCode];
    if (stepEntry->offset != 0 || stepEntry->length < ROLL_IP + 8 ||
        hitEntry->offset != 0 || hitEntry->length < HIT_IP) return false;
    const uint8_t* step = DataWin_codeBytes(data, stepEntry);
    const uint8_t* hit = DataWin_codeBytes(data, hitEntry);
    if (step == nullptr || hit == nullptr || !callIs(data, step + MISS_IP - 8, 3, createName) ||
        !callIs(data, hit + HIT_IP - 8, 3, createName)) return false;

    // Pushes are in reverse argument order. Both VM paths pass choose [0,1,2,3,4], so its index is the choice.
    const uint8_t* push = step + ROLL_IP - 48;
    for (uint32_t i = 0; i < 5; ++i, push += 8) {
        if (BinaryUtils_readUint32Aligned(push) != (0x840f0000u | (4 - i)) ||
            BinaryUtils_readUint32Aligned(push + 4) != 0x07520000u) return false;
    }
    uint32_t store = BinaryUtils_readUint32Aligned(step + ROLL_IP + 4);
    uint32_t var = store & 0x07ffffffu;
    return callIs(data, push, 5, chooseName) && BinaryUtils_readUint32Aligned(step + ROLL_IP) == 0x4555ffffu &&
           (store >> 27) == (0xa0000000u >> 27) && var < data->vari.variableCount &&
           strcmp(data->vari.variables[var].name, choiceName) == 0;
}

static inline void retire(AsgRoll* state, const char* reason) {
    if (state->pick && !state->used && reason != nullptr) logWarn(dropped, state->turn, reason);
    state->turn = 0;
    state->pick = 0;
    state->used = false;
}

static ASG_ROLL_CODE void disable(Runner* runner, const char* reason) {
    if (asgRoll.owner != runner) return;
    retire(&asgRoll, reason);
    asgRoll.enabled = false;
}

ASG_ROLL_CODE void __wrap_CtrPlay_reset(Runner* runner) {
    disable(runner, restarted);
    KkOrb_clear(runner, restarted);
    __real_CtrPlay_reset(runner);
}

ASG_ROLL_CODE void __wrap_CtrPlay_enterRoom(Runner* runner) {
    disable(runner, entered);
    KkOrb_clear(runner, entered);
    __real_CtrPlay_enterRoom(runner);
}

ASG_ROLL_CODE void __wrap_CtrPlay_detach(Runner* runner) {
    if (asgRoll.owner == runner) {
        retire(&asgRoll, detached);
        asgRoll = (AsgRoll){0};
    }
    if (kkOrb.owner == runner) {
        KkOrb_clear(runner, detached);
        kkOrb = (KkOrb){0};
    }
    __real_CtrPlay_detach(runner);
}

ASG_ROLL_CODE void AsgRoll_setSplit(Runner* runner, bool enabled) {
    if (!enabled) {
        disable(runner, splitLost);
        return;
    }
    AsgRoll* state = &asgRoll;
    if (state->owner != runner) *state = (AsgRoll){.owner = runner};
    if (!state->checked) {
        state->checked = true;
        state->supported = bindSites(runner);
        if (!state->supported) logWarn(unsupported);
    }
    state->enabled = state->supported;
}

static ASG_ROLL_CODE GMLReal number(Instance* scope, int32_t var) {
    const RValue* slot = IntRValueHashMap_findSlot(&scope->selfVars, var);
    if (slot != nullptr) {
        if (slot->type == RVALUE_REAL) return slot->real;
        if (slot->type == RVALUE_INT32) return (GMLReal)slot->int32;
    }
    return -1;
}

static ASG_ROLL_CODE bool inBattle(const Runner* runner) {
    return runner->pendingRoom < 0 && !runner->shouldExit &&
           number(runner->vmContext->globalScopeInstance, asgRoll.groupVar) == G100;
}

static ASG_ROLL_CODE void writerBorn(Runner* runner) {
    AsgRoll* state = &asgRoll;
    VMContext* vm = runner->vmContext;
    // Only the surviving HIT branch and the genuine MISS branch create here. The HIT that ends the fight has
    // a different writer site, and other commands never reach either site.
    if (!(vm->currentCodeIndex == state->hitCode && vm->ip == HIT_IP) &&
        !(vm->currentCodeIndex == state->stepCode && vm->ip == MISS_IP)) return;
    Instance* actor = vm->currentInstance;
    if (actor == nullptr || actor->objectIndex != state->actorObject || !actor->active || actor->destroyed ||
        !inBattle(runner) || number(vm->globalScopeInstance, state->commandVar) != 1 ||
        number(vm->globalScopeInstance, state->phaseVar) != 0) return;
    GMLReal turn = number(actor, state->turnVar);
    if (turn != 20 && turn != 21) return; // Alarm 6 advances the counter at the shrink
    if (state->turn == turn + 1 && state->actor == actor && state->actorId == actor->instanceId) return;

    // Preview one bounded roll without moving the live stream. At the native call, choose still advances it once,
    // in order with the intervening ember draws. A turn that never reaches that call does not cost a draw.
    Random preview = runner->random;
    state->pick = (uint8_t)(Random_nextUInt32(&preview) % 5 + 1);
    state->turn = (uint8_t)turn + 1;
    state->actor = actor;
    state->actorId = actor->instanceId;
    state->used = false;
}

ASG_ROLL_CODE void __wrap_CtrM0b_instanceCreated(Runner* runner, Instance* instance) {
    if (asgRoll.enabled && asgRoll.owner == runner && instance->objectIndex == asgRoll.writerObject)
        writerBorn(runner);
    KkOrb_created(runner, instance);
    ASG_ROLL_CREATED(runner, instance);
}

static ASG_ROLL_CODE RValue choose(VMContext* vm, RValue* args, int32_t argc) {
    AsgRoll* state = &asgRoll;
    Runner* runner = vm->runner;
    Instance* actor = vm->currentInstance;
    RValue kept;
    if (KkOrb_choose(vm, args, argc, &kept)) return kept; // Knight Knight's orb: the pick's choice (kk_orb.c)
    if (!state->pick || state->used || state->owner != runner || argc != 5 || vm->ip != ROLL_IP ||
        vm->currentCodeIndex != state->stepCode || actor != state->actor || actor->instanceId != state->actorId ||
        actor->objectIndex != state->actorObject || actor->destroyed || !actor->active || !inBattle(runner) ||
        number(actor, state->turnVar) != state->turn || number(vm->globalScopeInstance, state->phaseVar) != 2 ||
        number(vm->globalScopeInstance, state->commandVar) != 0)
        return stockChoose(vm, args, argc);
    state->used = true;
    // A one-element slice still runs the stock builtin's one RNG draw and ownership transfer. Its only possible
    // result is the provisioned argument, with no advance, rewind or extra draw of the live stream here.
    return stockChoose(vm, args + (state->pick - 1), 1);
}

ASG_ROLL_CODE void __wrap_UtFlames_registerAll(VMContext* vm) {
    // Boot-time retarget, before VM_create resolves the FUNC cache used by both the interpreter and AOT.
    __real_UtFlames_registerAll(vm);
    ptrdiff_t i = shgeti(vm->builtinMap, chooseName);
    if (i < 0 || vm->builtinMap[i].value == choose) return;
    stockChoose = vm->builtinMap[i].value;
    vm->builtinMap[i].value = choose;
}

ASG_ROLL_CODE bool __wrap_ComposePort_named(Runner* runner, const ComposePortSettings* settings, const char* name,
                                          float* value) {
    if (KkOrb_named(runner, name, value)) return true;
    if (strcmp(name, probeKey_asg_loop_weave) != 0) return __real_ComposePort_named(runner, settings, name, value);
    *value = asgRoll.owner == runner && asgRoll.pick >= 4 ? 1.0f : 0.0f;
    return true;
}

ASG_ROLL_CODE void AsgRoll_afterStep(Runner* runner) {
    AsgRoll* state = &asgRoll;
    if (state->owner != runner || !state->pick) return;
    if (!inBattle(runner)) {
        retire(state, fightLeft);
        return;
    }
    Instance* actor = RUNNER_INSTANCE_BY_ID(runner, state->actorId);
    if (actor != state->actor || !actor->active || actor->destroyed || actor->objectIndex != state->actorObject) {
        retire(state, actorLost);
        return;
    }
    GMLReal turn = number(actor, state->turnVar);
    if (turn != state->turn && turn != state->turn - 1) {
        retire(state, turnChanged);
        return;
    }
    Instance* globals = runner->vmContext->globalScopeInstance;
    GMLReal phase = number(globals, state->phaseVar), command = number(globals, state->commandVar);
    if ((phase == 0 && command == 1) || (phase == 1 && command == 0) ||
        (phase == 2 && command == 0 && state->used)) return;
    if (phase == 2 && command == 0 && !state->used) {
        logWarn(missed, state->turn);
        retire(state, nullptr);
    } else retire(state, commandEnded);
}
