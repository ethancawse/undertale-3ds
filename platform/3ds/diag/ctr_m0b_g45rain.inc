// G45's laugh runs before the controller creates the final rain. Preview the
// extra sky; from the native view onward, the real tears draw and collide.
// Outbound border disposal and the pre-Blook sweep can defer their retirement.
#define G45_RAIN_CODE __attribute__((noinline, noipa))

enum { G45_RAIN_BOSS = 288, G45_RAIN_TEAR = 635, G45_RAIN_WRITER = 786,
       G45_RAIN_GLYPHS = 85, G45_RAIN_COUNT = 23 };

typedef struct {
    Random rng;
    uint32_t boss, writer;
    int32_t birth;
    float x, sky;
    unsigned left;
} G45RainCue;

static G45RainCue g45Rain;

enum { G45_RAIN_INSIDE, G45_RAIN_SIDE_EXIT, G45_RAIN_LOWER_EXIT, G45_RAIN_NO_INK };
typedef struct {
    float viewX, viewY, icx, icy;
    int32_t lift, width, bottom;
} G45RainProjection;

// The only Draw state Step may use. Published at a successful Draw close and
// consumed before the next native Step, whose callbacks still see drawFrame.
static struct {
    const Runner* runner;
    const CtrFlightEncounter* flight;
    M0bBattle battle;
    G45RainProjection projection;
    uint32_t admission, boss;
    int32_t drawFrame;
} g45RainStep;
static uint32_t g45RainDrawBoss, g45RainKeptBoss;
static float g45RainSky;
static int32_t g45RainKeptFrame;
static const Runner* g45RainOwner;
static uint32_t g45RainKept[G45_RAIN_COUNT];

static G45_RAIN_CODE void m0bG45RainReset(void) {
    CtrM0b_g45RainWatch = false;
    g45RainPending = false;
    g45RainDrawFrame = -1;
    g45Rain.birth = 0;
    g45Rain.left = 0;
}

// Stretch only the sky above translated PC row zero. The displayed tear
// rejoins its native pose before it reaches the boss, box or SOUL.
static inline float g45RainY(float y, float sky) {
    return y < sky ? sky + (y - sky) * 1.5f : y;
}

static inline const CtrFlightEncounter* g45RainFlight(const M0b* m, const Runner* runner) {
    const CtrFlightEncounter* flight = CtrPlay_flight(runner);
    return flight != nullptr && flight->fight->room == 306 && flight->fight->group == 45 &&
        flight->fight->id == m->admission.play ? flight : nullptr;
}

static G45_RAIN_CODE bool g45RainData(const DataWin* dw) {
    // Steam and GOG 1.08 have the same finale producer and writer schedule.
    return dw->gen8.gameID == 0x338ADCD9u &&
           ((dw->fileSize == 62921978u && dw->gen8.timestamp == 1510935285u) ||
            (dw->fileSize == 62951906u && dw->gen8.timestamp == 1510950063u));
}

static G45_RAIN_CODE const Instance* g45RainOnly(const Runner* runner, int32_t object) {
    Instance** live = runner->instancesByExactObject[object];
    return arrlen(live) == 1 && live[0]->active && !live[0]->destroyed ? live[0] : nullptr;
}

static G45_RAIN_CODE RValue g45RainVar(const Runner* runner, const Instance* inst, const char* name) {
    const VMContext* vm = runner->vmContext;
    ptrdiff_t idx;
    if (vm->varNameMap == nullptr) return RValue_makeUndefined();
    (void)stbds_hmget_key_ts(vm->varNameMap, sizeof(*vm->varNameMap), (void*)name,
                            sizeof(vm->varNameMap->key), &idx, STBDS_HM_STRING);
    return idx < 0 ? RValue_makeUndefined() : IntRValueHashMap_get(&inst->selfVars, vm->varNameMap[idx].value);
}

static G45_RAIN_CODE int32_t g45RainInt(const Runner* runner, const Instance* inst, const char* name) {
    RValue v = g45RainVar(runner, inst, name);
    if (v.type == RVALUE_INT32) return v.int32;
    if (v.type == RVALUE_REAL && v.real >= 0 && v.real <= 999 && v.real == (int32_t)v.real) return (int32_t)v.real;
    return -1;
}

// The alarm exposes one glyph per Step, then the final '%' at position 86.
// The writer's Draw consumes that terminator and moves to page 9 after this
// hook. The next Step sees page 9 and creates the real rain. Only arm on the
// first glyph, and keep previewing through the terminator, not the next page.
static G45_RAIN_CODE unsigned g45RainClock(const Runner* runner, const Instance* writer) {
    if (g45RainInt(runner, writer, "halt") != 0 || g45RainInt(runner, writer, "textspeed") != 1) return 0;
    int32_t page = g45RainInt(runner, writer, "stringno"), pos = g45RainInt(runner, writer, "stringpos");
    if (page != 8 || pos < 1 || pos > G45_RAIN_GLYPHS + 1) return 0;
    if (pos == 1) {
        RValue text = g45RainVar(runner, writer, "originalstring");
        if (text.type != RVALUE_STRING || text.string == nullptr) return 0;
        const char* s = text.string;
        // Plain glyphs only: control codes would change how many Steps this
        // remainder takes. Match the schedule, not the dialogue's words.
        for (unsigned i = 0; i < G45_RAIN_GLYPHS; i++)
            if (s[i] < 'A' || s[i] > 'Z') return 0;
        if (s[G45_RAIN_GLYPHS] != '%' || s[G45_RAIN_GLYPHS + 1] != '\0') return 0;
    }
    return G45_RAIN_GLYPHS + 2u - (unsigned)pos;
}

#ifndef CTRPORT_M0B_T1
static void g45RainObserve(Runner* runner, const Instance* boss, int phase);
#endif
static G45_RAIN_CODE void m0bG45RainFrame(M0b* m, Runner* runner) {
    g45Rain.left = 0;
    g45RainDrawFrame = -1;
    if (m->frame.held || m0bhHold.heldPass) return; // Neither physics nor the live renderer advanced.
    const bool ready = m->backend == &CtrPlace_emitter && runner->viewCurrent == 0 &&
        runner->drawEnabled && !(runner->drawSkip.active && runner->drawSkip.skipSelf) &&
        runner->pendingRoom < 0 && g45RainData(runner->dataWin);
    const CtrFlightEncounter* flight = ready ? g45RainFlight(m, runner) : nullptr;
    if (flight == nullptr) return;
    const Instance* boss = g45RainOnly(runner, G45_RAIN_BOSS);
    if (boss == nullptr) return;
    const int phase = g45RainInt(runner, boss, "con2");
    if (phase < 27 || phase > 32) return;
    const CtrFlightPlan* plan = flight->fight->flight;
    g45RainSky = flight->roomTop + plan->dy; // the real tear's translated native y=0
    g45RainDrawFrame = runner->frameCount;
    g45RainDrawBoss = boss->instanceId;
#ifndef CTRPORT_M0B_T1
    g45RainObserve(runner, boss, phase);
#endif
    if (phase != 27) return;
    const Instance* writer = g45RainOnly(runner, G45_RAIN_WRITER);
    if (writer == nullptr) return;
    const unsigned left = g45RainClock(runner, writer);
    if (left == 0) return;
    int32_t birth = runner->frameCount + (int32_t)left;
    if (left == G45_RAIN_GLYPHS + 1u)
        g45Rain = (G45RainCue){ .rng = runner->random, .boss = boss->instanceId,
                              .writer = writer->instanceId, .birth = birth,
                              .x = boss->x + plan->dx, .sky = g45RainSky };
    if (g45Rain.birth != birth || g45Rain.boss != boss->instanceId || g45Rain.writer != writer->instanceId ||
        g45Rain.x != boss->x + plan->dx || g45Rain.sky != g45RainSky ||
        memcmp(&g45Rain.rng, &runner->random, sizeof(Random)) != 0) {
#ifndef CTRPORT_M0B_T1
        if (g45Rain.birth != 0)
            logInfo("g45rain: UNEXPECTED forecast diverged before birth at frame %d\n", (int)runner->frameCount);
#endif
        g45Rain.birth = 0;
        return;
    }
    g45Rain.left = left;
    CtrM0b_lingerDue = true;
}

static inline GMLReal g45RainRoll(Random* rng, GMLReal high) {
    return ((GMLReal)Random_nextUInt32(rng) / (GMLReal)BS_RAND_MAX) * high;
}

typedef struct { float x, y, h, scale; } G45RainBirth;

static inline G45RainBirth g45RainNext(Random* rng, float bossX) {
    // The Create consumes two rolls; the controller replaces its scale.
    float y = (float)(-10 - g45RainRoll(rng, 1100));
    float x = (float)((GMLReal)bossX + 10 + g45RainRoll(rng, 20));
    float h = (float)(g45RainRoll(rng, 6) - 2) * 0.25f;
    (void)Random_nextUInt32(rng);
    float scale = (float)(1 + g45RainRoll(rng, 1));
    return (G45RainBirth){ x + h, y + 6.0f, h, scale }; // after native motion on the birth Step
}

#include "collision.h"
enum { G45_RAIN_FLASH = 684, G45_RAIN_HAT = 623, G45_RAIN_SOUL = 744, G45_RAIN_LIP = 760 };
enum { G45_RAIN_PARENT = 680, G45_RAIN_LEFT = 759, G45_RAIN_RIGHT = 761, G45_RAIN_FLOOR = 762 };

static G45_RAIN_CODE float m0bG45RainNativeY(const Renderer* renderer, float y) {
    const Runner* runner = renderer->runner;
    if (y >= g45RainSky || runner->frameCount != g45RainDrawFrame || !m0bState->live ||
        m0bState->battle.room != 306 || m0bState->battle.group != 45) return y;
    const Instance* inst = runner->vmContext->currentInstance;
    // The producer is default Draw, not a camera replay or an explicit sprite call.
    // Only a tear's own native flash may share the remap; no flash is synthesized.
    if (inst == nullptr || !((inst->objectIndex == G45_RAIN_TEAR &&
        m0bRuleCreatorOf(inst->creatorObject) == G45_RAIN_BOSS) || (inst->objectIndex == G45_RAIN_FLASH &&
        m0bRuleCreatorOf(inst->creatorObject) == G45_RAIN_TEAR))) return y;
    return g45RainY(y, g45RainSky);
}

// Only the authored spatial removals may defer. The inherited SOUL hit
// remains the only owner of damage, invulnerability and consumption.
static inline int g45RainCleanup(const VMContext* vm, const Instance* inst, bool sweep) {
    if (vm->currentInstance != inst) return 0;
    const Instance* other = vm->otherInstance;
    if (sweep && other != nullptr && other->objectIndex == G45_RAIN_BOSS &&
        vm->currentEventType == EVENT_STEP && vm->currentEventObjectIndex == G45_RAIN_BOSS) return G45_RAIN_BOSS;
    if (vm->currentEventType != EVENT_COLLISION || vm->currentEventObjectIndex != G45_RAIN_PARENT ||
        other == nullptr || other->objectIndex != vm->currentEventSubtype) return 0;
    switch (vm->currentEventSubtype) {
        case G45_RAIN_LEFT: return inst->hspeed < 0.0f ? G45_RAIN_LEFT : 0;
        case G45_RAIN_RIGHT: return inst->hspeed > 0.0f ? G45_RAIN_RIGHT : 0;
        case G45_RAIN_LIP:
        case G45_RAIN_FLOOR: return inst->vspeed > 0.0f ? vm->currentEventSubtype : 0;
        default: return 0;
    }
}

static inline G45RainProjection g45RainProject(const ComposeFrame* f) {
    const ComposeRect* game = &f->window[COMPOSE_PANEL_BOTTOM].game;
    return (G45RainProjection){f->viewX, f->viewY, f->icx, f->icy, f->splitLift, game->x1 - game->x0, game->y1};
}

static inline unsigned g45RainExit(const G45RainProjection* f, const float b[4]) {
    // Crossing the box wall, the seam or PC row 240 isn't leaving the LCD.
    if ((b[2] - f->viewX) * f->icx <= 0.0f ||
        (b[0] - f->viewX) * f->icx >= (float)f->width) return G45_RAIN_SIDE_EXIT;
    if ((b[1] - f->viewY) * f->icy - (float)f->lift >= (float)f->bottom) return G45_RAIN_LOWER_EXIT;
    return G45_RAIN_INSIDE;
}

static G45_RAIN_CODE unsigned g45RainInkExit(const G45RainProjection* frame, const Runner* runner, const Instance* inst) {
    // Use the complete visible quad, not the smaller collision mask.
    int32_t tpag = Renderer_resolveTPAGIndex(runner->dataWin, inst->spriteIndex, (int32_t)inst->imageIndex);
    if (tpag < 0) return G45_RAIN_NO_INK;
    const Sprite* s = &runner->dataWin->sprt.sprites[inst->spriteIndex];
    const TexturePageItem* t = &runner->dataWin->tpag.items[tpag];
    float x[4], y[4];
    m0bBoxCorners(t->targetX, t->targetY, t->targetWidth, t->targetHeight, inst->x, inst->y,
                  s->originX, s->originY, inst->imageXscale, inst->imageYscale, (float)inst->imageAngle, x, y);
    const float b[4] = { fminf(fminf(x[0], x[1]), fminf(x[2], x[3])), fminf(fminf(y[0], y[1]), fminf(y[2], y[3])),
                         fmaxf(fmaxf(x[0], x[1]), fmaxf(x[2], x[3])), fmaxf(fmaxf(y[0], y[1]), fmaxf(y[2], y[3])) };
    return g45RainExit(frame, b);
}

static inline bool g45RainPastBoss(InstanceBBox tear, InstanceBBox boss) {
    return tear.valid && boss.valid && tear.top >= boss.bottom;
}

G45_RAIN_CODE bool CtrM0b_deferG45Rain(Runner* runner, Instance* inst) {
    if (inst->objectIndex != G45_RAIN_TEAR || runner != g45RainStep.runner || runner->currentRoomIndex != g45RainStep.battle.room ||
        runner->frameCount != g45RainStep.drawFrame || runner->pendingRoom >= 0 ||
        m0bRuleCreatorOf(inst->creatorObject) != G45_RAIN_BOSS || !inst->visible || inst->imageAlpha != 1.0f ||
        inst->vspeed != 6.0f || inst->gravity != 0.0f || inst->friction != 0.0f || inst->pathIndex >= 0) return false;
    const VMContext* vm = runner->vmContext;
    Instance* other = vm->otherInstance;
    const bool sweep = vm->currentEventType == EVENT_STEP && other != nullptr &&
        other->objectIndex == G45_RAIN_BOSS && other->instanceId == g45RainStep.boss && g45RainInt(runner, other, "con2") == 31;
#ifndef CTRPORT_M0B_T1
    if (vm->currentInstance == inst && vm->currentEventType == EVENT_COLLISION &&
        vm->currentEventObjectIndex == G45_RAIN_PARENT && vm->currentEventSubtype == G45_RAIN_SOUL &&
        other != nullptr && other->objectIndex == G45_RAIN_SOUL) {
        // This native callback reaches Destroy only after spending the hit's HP.
        logInfo("g45rain: contact f=%d id=%u hp=%d x=%.6f y=%.6f soul_x=%.6f soul_y=%.6f\n",
                (int)(runner->frameCount + 1), (unsigned)inst->instanceId,
                g45RainInt(runner, vm->globalScopeInstance, "hp"),
                (double)inst->x, (double)inst->y, (double)other->x, (double)other->y);
    }
#endif
    const int reason = g45RainCleanup(vm, inst, sweep);
    if (reason == 0 || g45RainInkExit(&g45RainStep.projection, runner, inst) != G45_RAIN_INSIDE) return false;
    if (sweep) {
        // The boss now moves sideways. A tear that hasn't passed his mask
        // cannot be kept as another opportunity to trigger his hit event.
        const InstanceBBox boss = Colexact_sharedBBox(runner, other);
        const InstanceBBox tear = Colexact_sharedBBox(runner, inst);
        if (!g45RainPastBoss(tear, boss)) return false;
    }
    g45RainOwner = runner;
    g45RainKeptBoss = g45RainStep.boss;
    g45RainKeptFrame = runner->frameCount;
    for (unsigned i = 0; i < g45RainKeptCount; ++i)
        if (g45RainKept[i] == inst->instanceId) return true;
    if (g45RainKeptCount == G45_RAIN_COUNT) return false;
    g45RainKept[g45RainKeptCount++] = inst->instanceId;
#ifndef CTRPORT_M0B_T1
    logInfo("g45rain: keep f=%d id=%u reason=%d x=%.6f y=%.6f dx=%.6f dy=%.6f\n",
            (int)(runner->frameCount + 1), (unsigned)inst->instanceId, reason,
            (double)inst->x, (double)inst->y, (double)inst->hspeed, (double)inst->vspeed);
#endif
    return true;
}

static G45_RAIN_CODE void m0bG45RainReap(Runner* runner, bool watch) {
    if (g45RainOwner != runner || runner->currentRoomIndex != 306 || runner->pendingRoom >= 0 ||
        runner->frameCount < g45RainKeptFrame) {
        g45RainKeptCount = 0;
        return;
    }
    const Instance* boss = g45RainOnly(runner, G45_RAIN_BOSS);
    if (boss == nullptr || boss->instanceId != g45RainKeptBoss) {
        g45RainKeptCount = 0;
        return;
    }
    unsigned kept = 0;
    for (unsigned i = 0; i < g45RainKeptCount; ++i) {
        const int id = (int)g45RainKept[i];
        ptrdiff_t at;
        Instance* tear = hmget_ts(runner->instancesById, id, at);
        if (!m0bLive(tear) || tear->objectIndex != G45_RAIN_TEAR || m0bRuleCreatorOf(tear->creatorObject) != G45_RAIN_BOSS)
            continue; // A consumed ID or a different object never inherits the retained tear.
        const unsigned exit = watch ? g45RainInkExit(&g45RainStep.projection, runner, tear) : G45_RAIN_INSIDE;
        if (watch && exit == G45_RAIN_INSIDE) g45RainKept[kept++] = id;
        else {
#ifndef CTRPORT_M0B_T1
            logInfo("g45rain: exit f=%d id=%u edge=%u x=%.6f y=%.6f lift=%d\n", (int)runner->frameCount,
                    (unsigned)id, exit, (double)tear->x, (double)tear->y, (int)g45RainStep.projection.lift);
#endif
            Runner_destroyInstance(runner, tear, true);
        }
    }
    g45RainKeptCount = kept;
}

static G45_RAIN_CODE void m0bG45RainDone(const M0b* m) {
    const Runner* runner = m0bRunner;
    const int32_t drawFrame = g45RainDrawFrame;
    g45RainDrawFrame = -1;
    CtrM0b_g45RainWatch = false; // The preceding native Step is over; the pending Draw owns no callbacks.
    const CtrFlightEncounter* flight = runner && m ? g45RainFlight(m, runner) : nullptr;
    g45RainPending = flight != nullptr && runner->frameCount == drawFrame && runner->pendingRoom < 0 &&
        m->live && m->composed && m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED &&
        m0bMode == M0B_PLACED && m->battle.room == runner->currentRoomIndex && m->battle.group == 45;
    if (!g45RainPending) return;
    g45RainStep.flight = flight;
    g45RainStep.runner = runner;
    g45RainStep.battle = m->battle;
    g45RainStep.projection = g45RainProject(&m->frame);
    g45RainStep.admission = CtrM0b_admission;
    g45RainStep.boss = g45RainDrawBoss;
    g45RainStep.drawFrame = drawFrame;
}

static G45_RAIN_CODE void m0bG45RainStep(Runner* runner, bool runs) {
    const bool pending = g45RainPending;
    g45RainPending = false;
    CtrM0b_g45RainWatch = false;
    if (!runs) return;

    const M0b* m = m0bState;
    const M0bBattle* now = &m0bPlayFight.battle; // The latch's gen can predate the first Draw.
    const M0bBattle* drawn = &g45RainStep.battle;
    bool watch = pending && runner == g45RainStep.runner && runner->frameCount == g45RainStep.drawFrame &&
        runner->currentRoomIndex == drawn->room && runner->pendingRoom < 0 && runner->drawEnabled &&
        !(runner->drawSkip.active && runner->drawSkip.skipSelf) && m0bMode == M0B_PLACED && m0bPlayFight.composed &&
        m->admitted && m->admission.route == COMPOSE_ROUTE_COMPOSED && CtrM0b_admission == g45RainStep.admission &&
        now->split == drawn->split && m0bSplitGen(now->split) == drawn->gen && now->room == drawn->room &&
        now->group == drawn->group && now->layout == drawn->layout && runner->renderer != nullptr &&
        CtrRenderer_bsAllowed(runner->renderer) && g45RainFlight(m, runner) == g45RainStep.flight;
    if (watch) {
        const Instance* boss = g45RainOnly(runner, G45_RAIN_BOSS);
        watch = boss != nullptr && boss->instanceId == g45RainStep.boss;
    }
    if (g45RainKeptCount != 0) m0bG45RainReap(runner, watch);
    CtrM0b_g45RainWatch = watch;
}

#ifndef CTRPORT_M0B_T1
static G45_RAIN_CODE void g45RainObserve(Runner* runner, const Instance* boss, int phase) {
    static uint32_t owner;
    static int lastPhase = -1, lastHP = -1;
    static unsigned originCount;
    static uint32_t ids[G45_RAIN_COUNT], alive;
    if (owner != boss->instanceId || phase == 27) {
        owner = boss->instanceId;
        originCount = 0;
        alive = 0;
    }
    const Instance* lip = g45RainOnly(runner, G45_RAIN_LIP);
    const Instance* soul = g45RainOnly(runner, G45_RAIN_SOUL);
    const Instance* hat = g45RainOnly(runner, G45_RAIN_HAT);
    int hp = g45RainInt(runner, runner->vmContext->globalScopeInstance, "hp");
    uint32_t kept = 0;
    unsigned count = 0;
    const bool birth = phase == 28 && originCount == 0;
    Random forecast = g45Rain.rng;
    Instance** live = runner->instancesByExactObject[G45_RAIN_TEAR];
    for (ptrdiff_t i = 0; i < arrlen(live); ++i) {
        Instance* tear = live[i];
        if (!m0bLive(tear)) continue;
        ++count;
        InstanceBBox bounds = Colexact_sharedBBox(runner, tear);
        if (birth && originCount < G45_RAIN_COUNT) {
            const G45RainBirth predicted = g45RainNext(&forecast, g45Rain.x);
            if (g45Rain.birth != runner->frameCount || fabsf(predicted.x - tear->x) > 0.001f ||
                fabsf(predicted.y + g45Rain.sky - tear->y) > 0.001f || predicted.scale != tear->imageYscale)
                logInfo("g45rain: live birth differs from forecast f=%d n=%u\n", (int)runner->frameCount, originCount);
            ids[originCount] = tear->instanceId;
            logInfo("g45rain: birth f=%d n=%u id=%u x=%.9f y=%.9f dy=%.3f ink=%.9f mask=%d\n",
                    (int)runner->frameCount, originCount++, (unsigned)tear->instanceId,
                    (double)tear->x, (double)tear->y, (double)tear->vspeed, (double)bounds.bottom, (int)bounds.valid);
        }
        for (unsigned j = 0; j < originCount; ++j)
            if (ids[j] == tear->instanceId) { kept |= UINT32_C(1) << j; break; }
        if (tear->yprevious < g45RainSky && tear->y >= g45RainSky)
            logInfo("g45rain: joined f=%d id=%u y=%.9f\n", (int)runner->frameCount,
                    (unsigned)tear->instanceId, (double)tear->y);
        if (lip && bounds.valid && bounds.bottom >= lip->y &&
            bounds.bottom - tear->y + tear->yprevious < lip->y)
            logInfo("g45rain: lip f=%d id=%u x=%.9f y=%.9f mask_bottom=%.9f\n", (int)runner->frameCount,
                    (unsigned)tear->instanceId, (double)tear->x, (double)tear->y, (double)bounds.bottom);
    }
    if (lastPhase != phase || lastHP != hp || kept != alive) {
        logInfo("g45rain: state f=%d phase=%d hp=%d count=%u retired=%06x boss_y=%.3f lip_y=%.3f soul_y=%.3f hat=%d\n",
                (int)runner->frameCount, phase, hp, count, (unsigned)(alive & ~kept), (double)boss->y,
                lip ? (double)lip->y : -1.0, soul ? (double)soul->y : -1.0, hat != nullptr);
        lastPhase = phase;
        lastHP = hp;
        alive = kept;
    }
}
#endif

static G45_RAIN_CODE bool m0bG45RainBefore(const Runner* runner, int32_t depth, bool tile) {
    if (g45Rain.left == 0 || g45Rain.birth != runner->frameCount + (int32_t)g45Rain.left) return false;
    return m0bRuleCopyFirst(runner->dataWin->objt.objects[G45_RAIN_TEAR].depth, depth, tile);
}

static G45_RAIN_CODE void g45RainPaintSky(M0b* m, Runner* runner, const M0bSprite* sprite, int32_t asset,
                                         float x, float y, bool* opened, bool* camera) {
    Renderer* r = runner->renderer;
    const int32_t tpag = sprite->tpag;
    const float ox = sprite->originX, oy = sprite->originY, xs = sprite->xscale, ys = sprite->yscale, angle = sprite->angle;
    ComposeOperands op = { .instY = y, .x = x, .y = y };
    op.boundsKind = (uint8_t)m0bBoxUsed(r, m0bSpriteBox(op.bounds, r, tpag, x, y, ox, oy, xs, ys, angle, 1.0f), tpag);
    if (op.boundsKind != COMPOSE_BOUNDS_ACTUAL) return;
    const ComposeSite site = { G45_RAIN_TEAR, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, asset };
    const ComposeTarget target = { COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0 };
    M0bDraw d = { .object = G45_RAIN_TEAR, .call = COMPOSE_CALL_SPRITE, .alpha = M0B_ALPHA_KNOWN | 255,
                  .why = M0B_WHY_COMPOSED, .coverItem = -1 };
    Compose_resolve(&m->frame, &site, 0, &op, &target, &m->cls, m->sequence, &d.res);
    if (d.res.count != 1 || d.res.pieces[0].panel != COMPOSE_PANEL_TOP) return;
#ifdef CTRPORT_TWOCAM
    if (!*opened) { *camera = m0bTcLingerBegin(m, r); *opened = true; }
    d.res.sequence = m->sequence;
#else
    (void)opened; (void)camera;
#endif
    if (m0bPlaceWay(m, r, &d, &op, sprite, nullptr, false, true, false, op.boundsKind, op.bounds) != M0B_PIECES)
        return;
    d.mask = (uint8_t)m0bRuleMask(&d.res);
    m->sequence++;
#if defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    const ComposeLingerCopy copy = { .xscale = xs, .yscale = ys, .angle = angle, .alpha = 1.0f, .blend = sprite->color };
    if (!nxTryDeferLinger(r, m, &d, tpag, x, y, ox, oy, &copy))
#endif
    {
        m0bPlaceBegin(r);
        for (uint32_t k = 0; k < d.res.count && d.refuse == 0; ++k) {
            uint32_t piece = m0bPlacePiece(r, &d, k, 0);
            if (piece != 0)
                BS_IN->drawSprite(r, tpag, x, y, ox, oy, xs, ys, angle, sprite->color, m0bSpritePieceAlpha(1.0f, piece - 1u));
        }
        m0bPlaceEnd(r);
    }
    if (d.refuse != 0) return;
    m0bAfter(r, &d, M0B_PIECES);
    if (m0bh.mode == M0BH_RECORD && m0bh.why == M0BH_OK) m0bh.why = M0BH_NO_LINGER;
}

static G45_RAIN_CODE void m0bG45RainAt(M0b* m, Runner* runner, int32_t depth, bool tile, bool flush) {
    const GameObject* tear = &runner->dataWin->objt.objects[G45_RAIN_TEAR];
    if (!m0bG45RainBefore(runner, depth, tile) && !flush) return;
    unsigned left = g45Rain.birth == runner->frameCount + (int32_t)g45Rain.left ? g45Rain.left : 0;
    g45Rain.left = 0;
    if (left == 0) return;
    Renderer* r = runner->renderer;
    const float* w = r->gmlMatrices[MATRIX_WORLD].m;
    if (m->refused || !CtrRenderer_bsAppBound(r) || w[0] != 1.0f || w[1] != 0.0f || w[4] != 0.0f ||
        w[5] != 1.0f || w[12] != 0.0f || w[13] != 0.0f) return;
    int32_t asset = tear->spriteId;
    const int32_t saved = runner->drawDepth;
    runner->drawDepth = tear->depth;
    bool opened = false, camera = false;
    int32_t tpag = Renderer_resolveTPAGIndex(runner->dataWin, asset, 0);
    if (tpag >= 0) {
        const Sprite* sp = &runner->dataWin->sprt.sprites[asset];
        Random rng = g45Rain.rng;
        for (unsigned i = 0; i < G45_RAIN_COUNT; i++) {
            const G45RainBirth birth = g45RainNext(&rng, g45Rain.x);
            const float x = birth.x - (float)left * birth.h;
            const float y = g45RainY(birth.y - (float)left * 6.0f + g45RainSky, g45RainSky);
            const M0bSprite sprite = { tpag, (float)sp->originX, (float)sp->originY, birth.scale, birth.scale,
                                        0.0f, 0xffffffu, 1.0f, 1 };
            g45RainPaintSky(m, runner, &sprite, asset, x, y, &opened, &camera);
        }
    }
#ifdef CTRPORT_TWOCAM
    if (camera) m0bTcLingerEnd(m);
#endif
    runner->drawDepth = saved;
}

#undef G45_RAIN_CODE
