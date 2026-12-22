// G255 meteor children alone. Native creation and destruction remain untouched;
// only the adapter owns these presentation poses.
#define ASR_CODE static __attribute__((noinline, noipa))

// Use ordinary sections for the UNDERTALE link.
ASR_CODE void asrComponents(float speed, float direction, float* x, float* y) {
    Instance motion;
    motion.speed = speed;
    motion.direction = direction;
    Instance_computeComponentsFromSpeed(&motion);
    *x = motion.hspeed;
    *y = motion.vspeed;
}
#include "ctr_asrstar_state.inc"

enum { ASR_METEOR = 583, ASR_BURST = 13 };
enum { ASR_BIRTH_FULL = ASR_TAKEN + 1, ASR_BAD_POSE, ASR_BAD_DRAW, ASR_AGE, ASR_REASONS };
bool CtrM0b_asrWatch;
static AsrStarState m0bAsr;
static struct {
    const Instance* outside;
    uint32_t outsideId;
    int32_t outsideStep;
    uint32_t next, end;
    int32_t opened;
    uint32_t drawn;
    uint32_t faults[ASR_REASONS];
    ComposeLingerCopy pose;
} m0bAsrPass;

static const char* const m0bAsrNames[ASR_REASONS] = {
    [ASR_OFF] = "off", [ASR_NOT_RISING] = "not rising", [ASR_TAKEN] = "taken",
    [ASR_UNSEEN] = "M0B_ASR_BIRTH_UNSEEN", [ASR_OWNER] = "M0B_ASR_WRONG_OWNER",
    [ASR_STEP] = "M0B_ASR_WRONG_STEP", [ASR_STREAM] = "M0B_ASR_NOT_STREAM", [ASR_FULL] = "M0B_ASR_COPY_FULL",
    [ASR_BIRTH_FULL] = "M0B_ASR_BIRTH_FULL", [ASR_BAD_POSE] = "M0B_ASR_BAD_POSE",
    [ASR_BAD_DRAW] = "M0B_ASR_DRAW_REFUSED", [ASR_AGE] = "M0B_ASR_AGE_LIMIT",
};

ASR_CODE void m0bAsrFault(uint32_t reason, uint32_t id, int32_t frame, bool fightEnd) {
    ++m0bAsrPass.faults[reason];
    const char* name = m0bAsrNames[reason];
    if (reason == ASR_UNSEEN && (uint32_t) frame - (uint32_t) m0bAsrPass.opened < 2u)
        name = "scope opening; M0B_ASR_BIRTH_UNSEEN";
    else if (reason == ASR_OWNER && fightEnd)
        name = "fight end; M0B_ASR_WRONG_OWNER";
    logWarn("m0b: room %d group %d: G255 Star Blazing copy refused for instance %u (game frame %d; %s)\n", ASR_ROOM,
            ASR_GROUP, (unsigned) id, (int) frame, name);
}

ASR_CODE void m0bAsrExpired(uint32_t id, int32_t frame) {
    m0bAsrFault(ASR_AGE, id, frame, false);
}

ASR_CODE void m0bAsrReport(void) {
    char refused[ASR_REASONS * 36]; // Each reason name, '=', up to ten digits, and a space.
    size_t at = 0;
    for (uint32_t reason = 0; reason < ASR_REASONS; ++reason) {
        if (reason == ASR_TAKEN || m0bAsrPass.faults[reason] == 0) continue;
        at += (size_t) snprintf(refused + at, sizeof refused - at, " %s=%u", m0bAsrNames[reason],
                                (unsigned) m0bAsrPass.faults[reason]);
    }
    logInfo("m0b: room %d group %d: G255 Star Blazing summary: taken %u, drawn %u, refused:%s\n", ASR_ROOM, ASR_GROUP,
            (unsigned) m0bAsrPass.faults[ASR_TAKEN], (unsigned) m0bAsrPass.drawn, at != 0 ? refused : " none");
}

ASR_CODE void m0bAsrScope(M0b* m, bool on) {
    if (on == CtrM0b_asrWatch) return;
    asrScope(&m0bAsr, on);
    if (!on) {
        m0bAsrReport();
        memset(&m0bAsrPass, 0, sizeof m0bAsrPass);
    } else {
        m0bAsrPass.opened = m0bGameFrame();
    }
    CtrM0b_asrWatch = on;
    if (m != nullptr) m0bHooks(m);
}

ASR_CODE bool m0bAsrSameFight(Runner* runner) {
    return runner->currentRoomIndex == ASR_ROOM && runner->pendingRoom < 0 && bsState.roomBattle &&
           asrInBattle(runner->currentRoomIndex, bsGroup10(runner), CtrBattlesplit_layout18() != CTR_BATTLE_LAYOUT_ORIGINAL);
}

__attribute__((noinline, noipa))
void CtrM0b_asrOutside(Runner* runner, Instance* inst) {
    m0bAsrPass.outside = inst;
    if (inst != nullptr) {
        m0bAsrPass.outsideId = inst->instanceId;
        m0bAsrPass.outsideStep = runner->frameCount;
    }
}

ASR_CODE void m0bAsrBirth(Runner* runner, const Instance* inst) {
    const VMContext* vm = runner->vmContext;
    const Instance* by = vm->currentInstance;
    // The generator dispatches the meteor's User 3 from `with`. The resolved
    // event and the active instance still belong to the meteor in that case.
    if (vm->currentEventObjectIndex != ASR_METEOR || vm->currentEventType != EVENT_OTHER ||
        vm->currentEventSubtype != ASR_BURST || by == nullptr || by->objectIndex != ASR_METEOR || !m0bAsrSameFight(runner)) return;
    if (!asrBirth(&m0bAsr, inst->instanceId)) m0bAsrFault(ASR_BIRTH_FULL, inst->instanceId, runner->frameCount, false);
}

ASR_CODE void m0bAsrChanged(const Instance* inst) {
    asrForget(&m0bAsr, inst->instanceId);
}

ASR_CODE bool m0bAsrVariable(VMContext* vm, const Instance* inst, const char* name, float* out) {
    if (vm->varNameMap == nullptr) return false;
    ptrdiff_t i = shgeti(vm->varNameMap, (char*) name);
    if (i < 0) return false;
    RValue value = IntRValueHashMap_get(&inst->selfVars, vm->varNameMap[i].value);
    if (value.type != RVALUE_REAL && value.type != RVALUE_INT32) return false;
    *out = value.type == RVALUE_REAL ? (float) value.real : (float) value.int32;
    return isfinite(*out);
}

ASR_CODE uint32_t m0bAsrStream(const M0b* m) {
    const ComposeSite site = { .object = COMPOSE_ASR_CHILD, .event = COMPOSE_EVENT_DRAW, .call = COMPOSE_CALL_SPRITE, .asset = -1 };
    const ComposeOperands op = {0};
    const ComposeTarget target = { .kind = COMPOSE_TARGET_APPLICATION };
    ComposeResolved answer;
    Compose_resolve(&m->frame, &site, 0, &op, &target, &m->cls, 0, &answer);
    return Compose_answerStackedStream(&m->frame, &answer) ? answer.resolver : UINT32_MAX;
}

ASR_CODE void m0bAsrDestroy(M0b* m, Runner* runner, const Instance* inst) {
    VMContext* vm = runner->vmContext;
    const uint32_t id = inst->instanceId;
    const int32_t step = runner->frameCount;
    bool own = asrOwnDestroy((AsrDestroySite) {
        .outsideId = m0bAsrPass.outsideId, .id = id, .eventType = vm->currentEventType,
        .eventSubtype = vm->currentEventSubtype, .receipt = m0bAsrPass.outside == inst, .destroyed = inst->destroyed,
        .current = vm->currentInstance == inst, .self = m0bEventSelf(vm) == inst,
        .owner = vm->currentEventObjectIndex == COMPOSE_ASR_CHILD,
    });
    bool rising = asrRising(inst->visible, inst->spriteIndex, inst->imageAlpha, inst->vspeed, inst->y, inst->x,
                            runner->currentRoom->width);
    bool roomEnd = vm->currentEventType == EVENT_OTHER && vm->currentEventSubtype == OTHER_ROOM_END;
    if (!rising || !m0bAsrSameFight(runner)) {
        bool tracked = asrForget(&m0bAsr, id);
        if (tracked && rising && (roomEnd || runner->pendingRoom >= 0 || !bsState.roomBattle))
            m0bAsrFault(ASR_OWNER, id, step, true);
        return;
    }
    float spin = 0, hard = 0;
    bool valid = own && inst->gravity == 0 && inst->pathIndex < 0 && inst->speed > 0 && inst->friction <= 0 &&
                 m0bAsrVariable(vm, inst, "aa", &spin) && m0bAsrVariable(vm, inst, "h_mode", &hard) && (hard == 0 || hard == 1);
    bool stream = m0bRuleSiteOf(inst->siteObject, (uint32_t) inst->objectIndex) == COMPOSE_ASR_CHILD &&
                  m0bAsrStream(m) != UINT32_MAX;
    const Drawable* list = runner->cachedDrawables;
    ptrdiff_t rank = inst->drawRank;
    bool cached = rank >= 0 && rank < arrlen(list) && list[rank].type == DRAWABLE_INSTANCE && list[rank].instance == inst;
    AsrStarExit e = {
        .id = id, .step = step, .outsideStep = m0bAsrPass.outsideStep,
        .own = own, .stream = stream && valid,
        .arc = { .x = inst->x, .y = inst->y, .vy = inst->vspeed, .speed = inst->speed, .direction = inst->direction,
                 .accel = -inst->friction, .spin = spin, .hard = hard == 1, .angle = (float) inst->imageAngle,
                 .image = inst->imageIndex, .imageStep = inst->imageSpeed, .xscale = inst->imageXscale, .yscale = inst->imageYscale,
                 .alpha = inst->imageAlpha, .blend = inst->imageBlend, .sprite = inst->spriteIndex,
                 .depth = cached ? list[rank].depth : inst->depth },
    };
    uint32_t result = asrTake(&m0bAsr, &e);
    if (result == ASR_TAKEN) ++m0bAsrPass.faults[ASR_TAKEN];
    else if (result != ASR_UNSEEN || (own && stream))
        m0bAsrFault(result == ASR_STREAM && stream ? ASR_BAD_POSE : result, id, step, roomEnd);
}

ASR_CODE void m0bAsrFrame(M0b* m, Runner* runner) {
    bool on = asrInBattle(m->battle.room, m->battle.group, true);
    if (!on && !CtrM0b_asrWatch) return;
    m0bAsrScope(m, on);
    m0bAsrPass.next = m0bAsrPass.end = 0;
    if (on && m0bAsr.count != 0 && !m->frame.held) {
        asrAdvance(&m0bAsr, runner->frameCount, m0bAsrExpired);
        m0bAsrPass.end = m0bAsr.count;
        if (m0bAsrPass.end != 0) CtrM0b_lingerDue = true;
    }
}

ASR_CODE bool m0bAsrDue(int32_t depth, bool tile) {
    return m0bAsrPass.next < m0bAsrPass.end && m0bRuleCopyFirst(m0bAsr.arcs[m0bAsrPass.next].depth, depth, tile);
}

ASR_CODE bool m0bAsrDrawNext(M0b* m, Runner* runner, int32_t depth, bool tile, bool flush) {
    if (runner->viewCurrent != 0 || !(flush ? m0bAsrPass.next < m0bAsrPass.end : m0bAsrDue(depth, tile))) return false;
    const AsrStarArc* a = &m0bAsr.arcs[m0bAsrPass.next];
    // An arc follows ordinary copies at its depth but precedes every signed native key, including retired heads.
    if (m0bLingerDue(m, a->depth, false, INT32_MIN)) return false;
    uint32_t slot = ASR_FIRST_SLOT + m0bAsrPass.next++;
    m0bAsrPass.pose = (ComposeLingerCopy) {
        .x = a->x, .y = a->y, .image = a->image, .angle = a->angle, .xscale = a->xscale, .yscale = a->yscale,
        .alpha = a->alpha, .blend = a->blend, .sprite = a->sprite, .depth = a->depth, .instance = a->id, .object = COMPOSE_ASR_CHILD,
    };
    m0bLingerSprite(m, runner, slot);
    return true;
}

ASR_CODE bool m0bAsrResolve(M0b* m, uint32_t slot, const ComposeSite* site, const ComposeOperands* op,
                            const ComposeTarget* target, ComposeResolved* out) {
    AsrStarArc* a = &m0bAsr.arcs[slot - ASR_FIRST_SLOT];
    if (target->kind != COMPOSE_TARGET_APPLICATION || op->boundsKind != COMPOSE_BOUNDS_ACTUAL) {
        m0bAsrFault(ASR_BAD_DRAW, a->id, m0bGameFrame(), false);
        return false;
    }
    const ComposeFrame* f = &m->frame;
    if (op->bounds[2] <= f->viewX || (op->bounds[0] - f->viewX) * f->icx >= 320) {
        a->done = true;
        return false;
    }
    Compose_resolve(f, site, a->id, op, target, &m->cls, m->sequence, out);
    if (!Compose_answerStackedStream(f, out)) {
        m0bAsrFault(ASR_STREAM, a->id, m0bGameFrame(), false);
        a->done = true;
        return false;
    }
    if (asrTopOnly(out)) return true;
    if (!a->hard && a->sawTop) a->done = true;
    return false;
}

ASR_CODE void m0bAsrDrawn(uint32_t slot) {
    m0bAsr.arcs[slot - ASR_FIRST_SLOT].sawTop = true;
    ++m0bAsrPass.drawn;
}

ASR_CODE void m0bAsrRefused(uint32_t slot) {
    m0bAsrFault(ASR_BAD_DRAW, m0bAsr.arcs[slot - ASR_FIRST_SLOT].id, m0bGameFrame(), false);
}

static inline bool m0bAsrPending(void) { return m0bAsrPass.next < m0bAsrPass.end; }
ASR_CODE const ComposeLingerCopy* m0bAsrCopy(void) { return &m0bAsrPass.pose; }
#undef ASR_CODE
