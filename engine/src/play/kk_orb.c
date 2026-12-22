// kkorb: Knight Knight's sun or moon, chosen once at the orb's
// pick in Split. Plain sections (UNDERTALE links plain-S, which takes no named late area). asg_roll.c's wraps reach
// it (the create, the choose builtin, the lifetime), m0bAsgStep updates it before each Step, and its one named probe
// (kk_orb_sun) is answered through asg_roll.c's ComposePort_named wrap. kk_orb.h says what it keeps.
#include "runner.h"
#include "kk_orb.h"
#include "binary_utils.h"
#include "gml_array.h"
#include "stb_ds.h"
#include <string.h>

#define KK_ORB_CODE __attribute__((noinline))

KkOrb kkOrb;

// The same WAD16 sites in both retail stores (test_kk_orb checks them in the data): obj_finalknight's Alarm 6 makes
// its speech writer at one of two calls (talk 3 or not), after the turn's roll (mycommand) and with asleep settled;
// the Knight's Step makes the sky orb, whose Alarm 11 opens with type = choose(0, 1). The VM exposes return IPs.
enum { PICK_IP = 0x210, PICK_IP_TALK3 = 0x2bc, BIRTH_IP = 0x6b0, SETUP_IP = 0x18, G60 = 60, G68 = 68 };
static const char pickName[] = "gml_Object_obj_finalknight_Alarm_6";
static const char birthName[] = "gml_Object_obj_finalknight_Step_0";
static const char setupName[] = "gml_Object_obj_skyorb_Alarm_11";
static const char actorName[] = "obj_finalknight";
static const char writerName[] = "OBJ_INSTAWRITER";
static const char orbName[] = "obj_skyorb";
static const char groupName[] = "battlegroup";
static const char commandName[] = "myfight";
static const char phaseName[] = "mnfight";
static const char asleepName[] = "asleep";
static const char rollName[] = "mycommand";
static const char monsterName[] = "monster";
static const char typeName[] = "type";
static const char chooseName[] = "choose";
static const char createName[] = "instance_create";
static const char sunName[] = "kk_orb_sun";
static const char unsupported[] = "Knight Knight orb: UNEXPECTED KK_ORB_SITE: native sites do not match; stock choice\n";
static const char unpicked[] = "Knight Knight orb: UNEXPECTED KK_ORB_UNPICKED: no matching pick; the orb draws its own\n";
static const char dropped[] = "Knight Knight orb: EXPECTED KK_ORB_DROPPED: unused pick (%s)\n";
static const char pickedAgain[] = "picked again";
static const char fightLeft[] = "left fight";
static const char actorLost[] = "actor gone";
static const char turnEnded[] = "turn ended";

static KK_ORB_CODE int32_t codeId(VMContext* vm, const char* name) {
    ptrdiff_t i = shgeti(vm->codeIndexByName, name);
    return i < 0 ? -1 : vm->codeIndexByName[i].value;
}

static KK_ORB_CODE int32_t varId(VMContext* vm, const char* name) {
    ptrdiff_t i = shgeti(vm->varNameMap, name);
    return i < 0 ? -1 : vm->varNameMap[i].value;
}

static KK_ORB_CODE int32_t objectId(const DataWin* data, const char* name) {
    for (uint32_t i = 0; i < data->objt.count; ++i) {
        const GameObject* object = &data->objt.objects[i];
        if (object->present && strcmp(object->name, name) == 0) return (int32_t)i;
    }
    return -1;
}

static KK_ORB_CODE bool callIs(const DataWin* data, const uint8_t* at, uint16_t argc, const char* name) {
    uint32_t fn = BinaryUtils_readUint32Aligned(at + 4); // VM_create has already resolved the operands
    return BinaryUtils_readUint32Aligned(at) == (0xd9020000u | argc) && fn < data->func.functionCount &&
           strcmp(data->func.functions[fn].name, name) == 0;
}

static KK_ORB_CODE bool bindSites(Runner* runner) {
    KkOrb* state = &kkOrb;
    VMContext* vm = runner->vmContext;
    DataWin* data = runner->dataWin;
    state->pickCode = codeId(vm, pickName);
    state->birthCode = codeId(vm, birthName);
    state->setupCode = codeId(vm, setupName);
    state->groupVar = varId(vm, groupName);
    state->commandVar = varId(vm, commandName);
    state->phaseVar = varId(vm, phaseName);
    state->asleepVar = varId(vm, asleepName);
    state->rollVar = varId(vm, rollName);
    state->monsterVar = varId(vm, monsterName);
    state->actorObject = objectId(data, actorName);
    state->writerObject = objectId(data, writerName);
    state->orbObject = objectId(data, orbName);
    if (state->pickCode < 0 || state->birthCode < 0 || state->setupCode < 0 || state->groupVar < 0 || state->commandVar < 0 ||
        state->phaseVar < 0 || state->asleepVar < 0 || state->rollVar < 0 || state->monsterVar < 0 ||
        state->actorObject < 0 || state->writerObject < 0 || state->orbObject < 0) return false;

    CodeEntry* pickEntry = &data->code.entries[state->pickCode];
    CodeEntry* birthEntry = &data->code.entries[state->birthCode];
    CodeEntry* setupEntry = &data->code.entries[state->setupCode];
    if (pickEntry->offset != 0 || pickEntry->length < PICK_IP_TALK3 || birthEntry->offset != 0 || birthEntry->length < BIRTH_IP ||
        setupEntry->offset != 0 || setupEntry->length < SETUP_IP + 8) return false;
    const uint8_t* pick = DataWin_codeBytes(data, pickEntry);
    const uint8_t* birth = DataWin_codeBytes(data, birthEntry);
    const uint8_t* setup = DataWin_codeBytes(data, setupEntry);
    if (pick == nullptr || birth == nullptr || setup == nullptr || !callIs(data, pick + PICK_IP - 8, 3, createName) ||
        !callIs(data, pick + PICK_IP_TALK3 - 8, 3, createName) || !callIs(data, birth + BIRTH_IP - 8, 3, createName)) return false;

    // Pushes are in reverse argument order: 1, then 0, so choose's arguments are [0, 1] and its index is the type.
    static const uint32_t pushes[] = {0x840f0001u, 0x07520000u, 0x840f0000u, 0x07520000u};
    for (uint32_t i = 0; i < 4; ++i)
        if (BinaryUtils_readUint32Aligned(setup + 4 * i) != pushes[i]) return false;
    uint32_t store = BinaryUtils_readUint32Aligned(setup + SETUP_IP + 4);
    uint32_t var = store & 0x07ffffffu;
    return callIs(data, setup + SETUP_IP - 8, 2, chooseName) && BinaryUtils_readUint32Aligned(setup + SETUP_IP) == 0x4555ffffu &&
           (store >> 27) == (0xa0000000u >> 27) && var < data->vari.variableCount &&
           strcmp(data->vari.variables[var].name, typeName) == 0;
}

static KK_ORB_CODE bool real(const RValue* slot, GMLReal* out) {
    if (slot == nullptr) return false;
    if (slot->type == RVALUE_REAL) *out = slot->real;
    else if (slot->type == RVALUE_INT32) *out = (GMLReal)slot->int32;
    else return false;
    return true;
}

static KK_ORB_CODE GMLReal number(Instance* scope, int32_t var) {
    GMLReal value;
    return real(IntRValueHashMap_findSlot(&scope->selfVars, var), &value) ? value : -1;
}

// The game's monster sum: global.monster[0] + [1] + [2]. False when one is not a number.
static KK_ORB_CODE bool monsters(Instance* globals, GMLReal* sum) {
    RValue* array = IntRValueHashMap_findSlot(&globals->selfVars, kkOrb.monsterVar);
    *sum = 0;
    for (int32_t i = 0; i < 3; ++i) {
        RValue cell = GMLArray_getOnArrayRef(array, i);
        GMLReal v;
        if (!real(&cell, &v)) return false;
        *sum += v;
    }
    return true;
}

static KK_ORB_CODE int32_t battleGroup(Runner* runner) {
    if (runner->pendingRoom >= 0 || runner->shouldExit) return 0;
    GMLReal group = number(runner->vmContext->globalScopeInstance, kkOrb.groupVar);
    return group == G60 || group == G68 ? (int32_t)group : 0;
}

static KK_ORB_CODE bool actorLive(Runner* runner) {
    const Instance* actor = RUNNER_INSTANCE_BY_ID(runner, kkOrb.actorId);
    return actor != nullptr && actor == kkOrb.actor && actor->active && !actor->destroyed && actor->objectIndex == kkOrb.actorObject;
}

static KK_ORB_CODE void retire(KkOrb* state, const char* reason) {
    if (state->pick && !state->used && reason != nullptr) logWarn(dropped, reason);
    state->pick = 0;
    state->used = false;
    state->actor = nullptr;
    state->actorId = 0;
    state->orb = nullptr;
    state->orbId = 0;
}

KK_ORB_CODE void KkOrb_clear(Runner* runner, const char* reason) {
    if (kkOrb.owner != runner) return;
    retire(&kkOrb, reason);
    kkOrb.enabled = false;
}

KK_ORB_CODE void KkOrb_step(Runner* runner, bool split) {
    KkOrb* state = &kkOrb;
    if (split) {
        if (state->owner != runner) *state = (KkOrb){.owner = runner};
        if (!state->checked) {
            state->checked = true;
            state->supported = bindSites(runner);
            if (!state->supported) logWarn(unsupported);
        }
        state->enabled = state->supported;
    } else if (state->owner == runner) {
        state->enabled = false; // no new pick; one kept goes on to its turn's orb (a Step the frame gate missed)
    }
    if (state->owner != runner || !state->pick) return;
    // The pick lives from its Alarm 6 (mnfight 1) to its turn's end: the attack's end (mnfight 3) or the options.
    if (battleGroup(runner) != state->group) {
        retire(state, fightLeft);
        return;
    }
    if (!actorLive(runner)) {
        retire(state, actorLost);
        return;
    }
    Instance* globals = runner->vmContext->globalScopeInstance;
    GMLReal phase = number(globals, state->phaseVar);
    if (phase == 3 || (phase == 0 && number(globals, state->commandVar) == 0)) retire(state, turnEnded);
}

KK_ORB_CODE void KkOrb_created(Runner* runner, Instance* instance) {
    KkOrb* state = &kkOrb;
    if (state->owner != runner || (!state->enabled && !state->pick)) return;
    VMContext* vm = runner->vmContext;
    if (instance->objectIndex == state->orbObject) {
        // This is the newborn, before it is registered or runs Create. The parent is still the Step's self.
        if (state->pick && state->orb == nullptr && vm->currentInstance == state->actor &&
            vm->currentCodeIndex == state->birthCode && vm->ip == BIRTH_IP && battleGroup(runner) == state->group &&
            number(vm->globalScopeInstance, state->phaseVar) == 2 && actorLive(runner)) {
            state->orb = instance;
            state->orbId = instance->instanceId;
        }
        return;
    }
    if (!state->enabled || instance->objectIndex != state->writerObject ||
        vm->currentCodeIndex != state->pickCode || (vm->ip != PICK_IP && vm->ip != PICK_IP_TALK3)) return;
    Instance* actor = vm->currentInstance;
    if (actor == nullptr || actor->objectIndex != state->actorObject || !actor->active || actor->destroyed) return;
    int32_t group = battleGroup(runner);
    if (group == 0) return;
    // The attack's own branch (obj_finalknight's Step at mnfight 2): no attack asleep, the hammer when the roll is
    // over 75 and Knight Knight is the one monster left (pop, the monster sum), else the sky orb. Only the orb draws.
    GMLReal sum;
    if (number(actor, state->asleepVar) != 0 || !monsters(vm->globalScopeInstance, &sum) ||
        (number(actor, state->rollVar) > 75 && sum == 1)) return;
    retire(state, pickedAgain);
    // choose(0, 1)'s one draw (vm_builtins.c, builtin_choose: Random_nextUInt32 of the live stream, modulo its count)
    state->pick = (uint8_t)(Random_nextUInt32(&runner->random) % 2 + 1);
    state->actor = actor;
    state->actorId = actor->instanceId;
    state->group = group;
}

KK_ORB_CODE bool KkOrb_choose(VMContext* vm, RValue* args, int32_t argc, RValue* out) {
    KkOrb* state = &kkOrb;
    if (!state->supported || state->owner != vm->runner || vm->currentCodeIndex != state->setupCode || vm->ip != SETUP_IP)
        return false;
    Instance* orb = vm->currentInstance;
    if (!state->pick || state->used || argc != 2 || orb == nullptr || orb != state->orb || orb->instanceId != state->orbId ||
        !orb->active || orb->destroyed || orb->objectIndex != state->orbObject || battleGroup(vm->runner) != state->group ||
        number(vm->globalScopeInstance, state->phaseVar) != 2 || !actorLive(vm->runner)) {
        if (state->enabled) logWarn(unpicked); // only an exact consumer takes the kept index
        return false;
    }
    state->used = true;
    // The kept index takes the stock builtin's place: its argument, owned as the builtin hands it over, no draw.
    uint32_t index = state->pick - 1u;
    *out = args[index];
    args[index].ownsReference = false;
    return true;
}

KK_ORB_CODE bool KkOrb_named(Runner* runner, const char* name, float* value) {
    if (strcmp(name, sunName) != 0) return false;
    *value = kkOrb.owner == runner && kkOrb.pick == 2 ? 1.0f : 0.0f;
    return true;
}
