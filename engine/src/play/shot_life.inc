// Yellow shots past PC's end (hinge_transit.inc's include).
// Mettaton EX's yellow shots keep PC's speed and size where they are shown,
// cross the hinge at the projectiles' hidden speed-up (the rule's k, 13/10, only while
// wholly hidden; none at H 0) and go on up the Top, and on the Top a shot that meets an incoming projectile hits it,
// as an on-screen hit would on PC. A stream rule (CtrFlightTransit.stream and extend) is the shot's; this is when
// it lives, how it looks, how it crosses and what it meets once PC has removed it.
// - PC's end: the shot's own Step destroys it at y < 0 (its top leaves the screen's row 0), then grows it 0.2 and
//   speeds it 0.2. Here that destroy is held (CtrPlay_destroyKeeps, runner.c's call at the destroy, in place of the
//   Mad Dummy cleanup's, which it then asks) while the Step has a map and the shot's top has not left the Top's row 0
//   under it; past that row, or with no map this Step, the game removes it as it would.
// - The pose: the vspeed and image_yscale it had going into that first held Step, put back before every motion pass
//   from then on (shotLifeBefore): it neither speeds up nor grows past PC's last frame. Inside its own Step the game
//   still writes the growth; the other instances' Steps after it in that Step see it so, until the restore.
// - The crossing (shotLifeAfter): on a stream Step the hinge is room y [Top's lower edge, Bottom's row 0) under the
//   map; while the shot's drawn image (hingeTransitExtent) is wholly inside it, the motion pass's move runs k times as
//   fast, the Step's time split exactly (play/hinge_transit.h CtrHinge_stepY, as every band transit's). Only y, only
//   a move the motion pass made by the held vspeed alone; shown, it moves at PC's speed.
// - The map this Step (shotLifeMode; the Step's own route stamps and the game's state, so a Step whose Draw is skipped
//   decides as a drawn one; a Draw event, after Runner_step's frameCount++, asks the Step it draws): while one of the
//   rule's stream object's instances lives (the attack's generator) on a Step the adapter stamped landed (streamRoute:
//   the last composed frame's split at lift 0 with no ride, the box at PC's own rows on the Bottom), the Top is the
//   column above the Bottom across the hinge, Top row t at PC row t - 240 - H (the one stream). Every
//   other Step: no map.
// - What it meets: PC's live shot (y >= 0) meets what it meets on PC, untouched. A held one meets an instance only
//   through that instance's own test (its collision_rectangle, collision_gm14.c, in its Step or its Draw, as the
//   limbs' Draws test; a collision event's pair, z_hitcheck.c Hitcheck_pair and runner.c's pairs with no precise
//   test, its solid recheck too), only on a stream Step, and only with the Top copy of that instance the composed
//   frame shows (CtrPlay_topCopy, ctr_m0b.inc): an entrant's eased copy (compose.h Compose_entrantTop) at its drawn
//   y, any other instance at its own y once it has landed (the stream's pop-in), none while hidden or unlanded. The
//   test is the game's own (Colflip14_rectHitsInstance, the pair's own scan) on the drawn copy, its rows cut to the
//   Top's whole rows after the game's rounding: the shot shown on the Top. A query's rows move with the copy (the
//   query is the instance's, the shot is at its own y); a pair, whose candidates are the game's boxes, meets no moved
//   copy (no entrant has a collision event with the shot). Anything else it passes, as PC's removed shot would. The
//   instance's own code then does what it does on PC: removes the shot, pays its ratings, explodes, at its game y.
//   Nothing here makes or repeats a hit: the target decides whether to remove the shot.
// - The tail (below): where that map ends (a Step with no map, or the top past its Top's row 0) while the shot's ink
//   still shows on the Top, it rises on with combat off, drawn by its last composed placement, until its ink leaves
//   the Top's outer edge: an unspent shot clears the outer Top edge.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif

enum { HT_ENDED = 16 }; // transitFlags: past PC's end, its pose held (stretchVs, stretchYs)
enum { SHOT_LIFE_NONE, SHOT_LIFE_STREAM };

typedef struct {
    float limit;     // room y of the Top's row 0 under this Step's map
    float topBottom; // room y of the Top's lower edge (the hinge's top)
    float bottomTop; // room y of the Bottom's row 0 (the hinge's bottom)
} ShotLifeMap;

static const char slEnded[] HT_TEXT =
    "Yellow shot: G%d frame %d: shot %u past PC's end at y %.2f, held (vspeed %.2f, yscale %.2f) to the Top's row 0 at "
    "y %.2f\n";
static const char slGone[] HT_TEXT = "Yellow shot: G%d frame %d: shot %u removed at y %.2f (%s)\n";
static const char slMeets[] HT_TEXT =
    "Yellow shot: G%d frame %d: shot %u meets instance %u (object %d) on the Top, rows y %.2f to %.2f, its copy %.2f "
    "from its y\n";
static const char slSummary[] HT_TEXT =
    "Yellow shot summary: G%d room %d: %u kept past PC's end, %u removed at the Top's row 0, %u Top meetings, %u Steps "
    "faster while wholly hidden (k %d/%d, hinge %d) (game frame %d)\n";
static const char slReact[] HT_TEXT =
    "Yellow shot: G%d frame %d: instance %u (object %d), %u's reaction, drawn on the Top %.2f from its y\n";

static HT_CODE bool shotLifeAnyLive(Runner* runner, int32_t object) {
    if (object < 0 || (uint32_t)object >= runner->dataWin->objt.count) return false;
    Instance** list = runner->instancesByExactObject[object];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i)
        if (list[i]->active && !list[i]->destroyed) return true;
    return false;
}

// The map of the Step `step` (a runner frame plus one).
static HT_CODE int shotLifeMapAt(Runner* runner, CtrPlayBattle* battle, ShotLifeMap* map, int32_t step) {
    const CtrFlightEncounter* e = &battle->flight;
    const CtrFlightTransit* t = e->transit;
    if (e->transitRoute != step || runner->pendingRoom != -1) return SHOT_LIFE_NONE;
    if (t->stream <= 0 || e->streamRoute != step || !shotLifeAnyLive(runner, t->stream - 1)) return SHOT_LIFE_NONE;
    GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    if (!camera || !(camera->viewHeight > 0)) return SHOT_LIFE_NONE;
    float viewY = (float)camera->viewY, cy = (float)camera->viewHeight / 240.0f;
    map->limit = viewY - cy * (240.0f + (float)e->hinge);
    map->topBottom = viewY - cy * (float)e->hinge;
    map->bottomTop = viewY;
    return SHOT_LIFE_STREAM;
}

// A Draw, after Runner_step's frameCount++, belongs to the Step it draws.
static inline int32_t shotLifeStep(const Runner* runner) {
    return runner->frameCount + (runner->vmContext->currentEventType == EVENT_DRAW ? 0 : 1);
}

static HT_CODE int shotLifeMode(Runner* runner, CtrPlayBattle* battle, ShotLifeMap* map) {
    return shotLifeMapAt(runner, battle, map, shotLifeStep(runner));
}

static HT_CODE CtrPlayBattle* shotLifeBattle(Runner* runner) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    return battle && CtrPlay_stream(&battle->flight) ? battle : nullptr;
}

// Whether `shot` is a held one (past PC's end) of this flight's rule.
static HT_CODE bool shotLifeHeld(CtrPlayBattle* battle, const Instance* shot) {
    CtrPlayProjectile* p = shot->objectIndex == battle->flight.transit->object ? projectileFor(battle, shot) : nullptr;
    return p && (p->transitFlags & HT_ENDED);
}

// ===[ A shot's tail: on up to the Top's outer edge ]===
// From the first Step the rule above lets the shot's own PC-end removal go (no map this Step, or its top past the
// Top's row 0) while its ink still shows on the Top, the real instance lives on under its own attack with combat OFF
// for good (HT_TAIL, never cleared): every query and pair passes it, the creator's count leaves it out (HT_ENDED), and
// its pose is the held one.
// Its placement is latched once, at admission (a composed Step with no room change pending): the pieces its last Draw
// was placed by on the last composed frame, the composer's own answer (CtrPlay_tailLatch), kept to its end whatever
// the maps do later. Every draw of it is answered by that copy (compose.h "a held yellow shot's tail"; the adapter
// takes it past every kept answer), never moved here. Its map is that copy's rows under the current camera
// (CtrPlay_tailMap: shake moves the drawing as it moves the test). It ends when its current frame's ink has left the
// copy's Top row 0, or the Step is not composed, or a room change is pending; one that ends with ink showing (past
// TAIL_MOST_STEPS, or no longer rising) says so (slTailCut), never a quiet cut. No composer (no adapter linked): no tail.
enum { TAIL_MOST_STEPS = 240 };

static HT_CODE CtrPlayProjectile* shotTailOf(CtrPlayBattle* battle, const Instance* shot) {
    CtrPlayProjectile* p = shot->objectIndex == battle->flight.transit->object ? projectileFor(battle, shot) : nullptr;
    return p && (p->transitFlags & HT_TAIL) ? p : nullptr;
}

// The tail's map this Step from its latched copy: the copy's Top row 0 (limit), the Top's lower edge (topBottom) and
// the Bottom's first row (bottomTop; INFINITY when the copy has no Bottom piece). False: the Step is not composed, a
// room change is pending, or no copy on a composed frame.
static HT_CODE bool shotTailMap(Runner* runner, CtrPlayBattle* battle, const Instance* inst, int32_t step, ShotLifeMap* map,
                                CtrTailMap* copy) {
    if (battle->flight.transitRoute != step || runner->pendingRoom != -1 || !CtrPlay_tailMap || !CtrPlay_tailMap(inst, copy))
        return false;
    map->limit = copy->top0;
    map->topBottom = copy->top1;
    map->bottomTop = copy->bottom0;
    return true;
}

// The room y of the shot's ink bottom in its current frame (the item its self-draw draws: floor(image_index) of its
// sprite's frames; the item's target rectangle is the frame's trimmed ink), scaled. The yellow shot has one frame,
// its ink rows 0..16 from its origin.
static HT_CODE bool shotInkBottom(Runner* runner, const Instance* inst, double* bottom) {
    const DataWin* dw = runner->dataWin;
    if ((uint32_t)inst->spriteIndex >= dw->sprt.count) return false;
    const Sprite* s = &dw->sprt.sprites[inst->spriteIndex];
    if (s->textureCount == 0 || !s->tpagIndices) return false;
    int32_t f = (int32_t)floor((double)inst->imageIndex);
    f %= (int32_t)s->textureCount;
    if (f < 0) f += (int32_t)s->textureCount;
    int32_t at = s->tpagIndices[f];
    if (at < 0 || (uint32_t)at >= dw->tpag.count || !dw->tpag.items[at].present) return false;
    const TexturePageItem* t = &dw->tpag.items[at];
    double a = inst->y + ((double)t->targetY - s->originY) * inst->imageYscale;
    double b = inst->y + ((double)t->targetY + t->targetHeight - s->originY) * inst->imageYscale;
    *bottom = fmax(a, b);
    return true;
}

static const char slTail[] HT_TEXT =
    "Yellow shot: G%d frame %d: shot %u tail at y %.2f (vspeed %.2f), its copy's Top row 0 at y %.2f\n";
static const char slTailCut[] HT_TEXT =
    "Yellow shot: G%d frame %d: shot %u tail FAILED: ends at y %.2f with ink at y %.2f under its copy's Top row 0 at y "
    "%.2f (vspeed %.2f, %d Steps)\n";

// shotLifeKeeps past the rule above (the shot's own Step destroy at y < 0 that it lets go): whether its tail keeps it.
static HT_CODE bool shotTailKeeps(Runner* runner, CtrPlayBattle* battle, Instance* inst, CtrPlayProjectile* p) {
    const CtrFlightEncounter* e = &battle->flight;
    bool tail = (p->transitFlags & HT_TAIL) != 0, held = (p->transitFlags & HT_ENDED) != 0;
    int32_t step = shotLifeStep(runner);
    float vs = held ? p->stretchVs : inst->vspeed;
    bool latched = tail; // the copy latched at admission, or now
    if (!tail) {
        p->tailSteps = 0;
        latched = e->transitRoute == step && runner->pendingRoom == -1 && CtrPlay_tailLatch &&
                  CtrPlay_tailLatch(runner, inst);
    }
    ShotLifeMap g;
    CtrTailMap copy;
    double ink = 0.0;
    bool shows = latched && shotTailMap(runner, battle, inst, step, &g, &copy) && shotInkBottom(runner, inst, &ink) &&
                 ink > g.limit;
    bool keep = shows && vs < 0.0f && p->tailSteps < TAIL_MOST_STEPS;
    if (keep) {
        if (!tail) {
            p->transitFlags |= HT_ENDED | HT_TAIL;
            // An out-of-range nonnegative mask means no native collision shape, without changing the drawn sprite.
            // It is terminal: this instance can never become a combat shot again.
            inst->maskIndex = INT32_MAX;
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
            if (!held) {
                p->stretchVs = inst->vspeed;
                p->stretchYs = inst->imageYscale;
            }
            logInfo(slTail, (int)e->fight->group, (int)runner->frameCount, (unsigned)inst->instanceId, (double)inst->y,
                    (double)vs, (double)g.limit);
        }
        ++p->tailSteps;
        return true;
    }
    if (latched && CtrPlay_tailDrop) CtrPlay_tailDrop(inst);
    if (shows && tail)
        logInfo(slTailCut, (int)e->fight->group, (int)runner->frameCount, (unsigned)inst->instanceId, (double)inst->y,
                ink, (double)g.limit, (double)vs, (int)p->tailSteps);
    return false;
}

// A real stream shot can still be hit, but it has already left the native firing budget and cannot be copied on exit.
HT_CODE bool CtrPlay_shotExtended(Runner* runner, const Instance* inst) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    return battle && shotLifeHeld(battle, inst);
}

// Only the declared creators' own normal Step queries of the exact shot type are firing gates. A held shot remains
// a normal instance for target code, scripted destruction and all other queries. A shot not yet at its own PC
// destroy still counts, even if motion in the previous Step took it across room y = 0.
HT_CODE int32_t CtrPlay_shotBirthCount(Runner* runner, int32_t object) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    if (!battle || object != battle->flight.transit->object) return -1;
    const VMContext* vm = runner->vmContext;
    const Instance* self = vm->currentInstance;
    if (!self || vm->currentEventType != EVENT_STEP || vm->currentEventSubtype != STEP_NORMAL ||
        vm->currentEventObjectIndex != self->objectIndex) return -1;
    const CtrFlightPlan* plan = battle->flight.fight->flight;
    for (uint32_t b = 0; b < plan->birthCount; ++b) {
        if (plan->births[b].creator != self->objectIndex || plan->births[b].object != object) continue;
        Instance** list = runner->instancesByObject[object];
        int32_t count = 0;
        for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
            const Instance* inst = list[i];
            if (!inst->active) continue;
            if (!shotLifeHeld(battle, inst)) ++count;
        }
        return count;
    }
    return -1;
}

// runner.c Runner_destroyInstance: whether to hold this removal: only the shot's own instance_destroy() in its own
// Step (not a with-block of a target's), past PC's end, with a map whose Top it has not left.
static HT_CODE bool shotLifeKeeps(Runner* runner, Instance* inst) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    if (!battle || inst->objectIndex != battle->flight.transit->object || !(inst->y < 0.0f)) return false;
    const VMContext* vm = runner->vmContext;
    if (vm->currentInstance != inst || vm->currentEventType != EVENT_STEP || vm->currentEventSubtype != STEP_NORMAL ||
        vm->currentEventObjectIndex != inst->objectIndex)
        return false;
    CtrPlayProjectile* p = projectileFor(battle, inst);
    if (!p || (p->transitFlags & (HT_BORN | HT_REFUSED)) != HT_BORN) return false;
    CtrFlightEncounter* e = &battle->flight;
    ShotLifeMap map;
    int mode = shotLifeMode(runner, battle, &map);
    if ((p->transitFlags & HT_TAIL) || mode == SHOT_LIFE_NONE || inst->y < map.limit) {
        if (shotTailKeeps(runner, battle, inst, p)) return true;
        if (p->transitFlags & HT_ENDED) {
            e->lifeGone += mode != SHOT_LIFE_NONE;
            logInfo(slGone, (int)e->fight->group, (int)runner->frameCount, (unsigned)inst->instanceId, (double)inst->y,
                    mode == SHOT_LIFE_NONE ? "no map this Step" : "past the Top's row 0");
        }
        return false;
    }
    if (!(p->transitFlags & HT_ENDED)) {
        p->transitFlags |= HT_ENDED;
        p->stretchVs = inst->vspeed;
        p->stretchYs = inst->imageYscale;
        ++e->lifeEnded;
        logInfo(slEnded, (int)e->fight->group, (int)runner->frameCount, (unsigned)inst->instanceId, (double)inst->y,
                (double)p->stretchVs, (double)p->stretchYs, (double)map.limit);
    }
    return true;
}

// Omit the fast opening prefix on Top. The generator is born in Step G, sets Alarm 0
// to one and creates its opening rows in G+1. Only that Step can seal; even a refusal consumes the opportunity.
// Remember every script birth before Create; the speed is written later. A destroyed sibling still counts.
#include "compose/compose.h"
static HT_CODE void openingBirth(Runner* runner, CtrPlayBattle* battle, const Instance* inst) {
    CtrOpening* o = &battle->opening;
    if (battle->flight.transit->stream <= 0) return; // an extended rule with no stream (G57) has no generator
    const int32_t generator = battle->flight.transit->stream - 1;
    if (inst->objectIndex == generator) {
        o->maker = inst;
        o->due = shotLifeStep(runner) + 1;
        arrsetlen(o->births, 0);
    } else if (o->maker && shotLifeStep(runner) == o->due) {
        const VMContext* vm = runner->vmContext;
        bool own = vm->currentInstance == o->maker && vm->currentEventObjectIndex == generator &&
                   vm->currentEventType == EVENT_ALARM && vm->currentEventSubtype == 0;
        arrput(o->births, ((CtrOpeningBirth){.inst = inst, .object = inst->objectIndex, .own = own}));
    }
}

static HT_CODE void openingForget(CtrOpening* o, const Instance* inst) {
    if (o->maker == inst) {
        o->maker = nullptr;
        arrsetlen(o->births, 0);
    }
    for (size_t i = 0; i < arrlenu(o->births); ++i) {
        CtrOpeningBirth* b = &o->births[i];
        if (b->inst != inst) continue;
        b->start = inst->ystart;
        b->speed = inst->vspeed;
        b->inst = nullptr;
        break;
    }
    for (size_t i = 0; i < arrlenu(o->cuts); ++i) {
        if (o->cuts[i] != inst) continue;
        arrdelswap(o->cuts, i);
        break;
    }
}

// Index 0 is the opening's first motion. With no shot at the seal, the first possible fire is index 1.
// A fresh shot starts at y >= 249. After 14 motions it rose 242.2; its first possible hold is Step 16,
// querying the copy of index 15. By then even the highest point of the target's test must be below Top.
static HT_CODE bool openingSafe(const ComposeEntrantPlan* p, float v) {
    int k = p->crossing;
    bool a = p->mode == COMPOSE_PLAN_MODE_A;
    if (k < 1 || k > 14 || k != p->rejoin || p->rawViewY < -2.0f) return false;
    // A uses the pivot for its rejoin. The canopy above it fits wholly in the hinge when y reaches
    // Bottom (origin 23, one more unit for snapping). Its shot test starts below the pivot, not at the canopy.
    if (a && 2 * p->hingeRows < 24) return false;
    float y = p->firstSight;
    for (int i = 1; i < k; ++i) y += v;
    if (!a && !(y < p->reach && y < (p->firstSight - 0.01f) + k * v)) return false;
    y += v;
    if (!a && !(y >= p->reach && y >= p->hingeTop && y + p->inkBottom <= -2.0f &&
                ((-2.0f - p->inkBottom) - p->firstSight) / v >= k)) return false;
    // Step 16 tests pose 15, Step 17 tests pose 16. The instant of the query, not the instant the
    // pose was drawn, bounds the shot clip. G81 shake can rise by 8 per 16 Steps; snap odd views up.
    // A tests from y+2. Its pivot too must clear the second edge by Draw 17. Subsequent falls outrun
    // further rises; A slows only far below Bottom's first row.
    for (int i = k; i < 15; ++i) y += v;
    float edge = 2.0f * ceilf((p->rawViewY + 8.0f) * 0.5f) - 2.0f * p->hingeRows;
    return y >= edge && (y + v) + (a ? 2.0f : 0.0f) >= edge + 8.0f &&
           (y + v) + v >= edge + 8.0f && v >= 0.5f;
}

static HT_CODE void openingDecide(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    CtrOpening* o = &battle->opening;
    const CtrFlightEncounter* e = &battle->flight;
    if (t->stream <= 0 || runner->pendingRoom != -1 || runner->physics || e->transitRoute != o->due ||
        e->streamRoute != o->due || !o->maker->active || o->maker->destroyed) return;
    Instance** list = runner->instancesByExactObject[t->stream - 1];
    const Instance* live = nullptr;
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        if (!list[i]->active || list[i]->destroyed) continue;
        if (live) return;
        live = list[i];
    }
    if (live != o->maker) return;
    // Descendant-inclusive. A held, carried or even deactivated shot can still meet a later copy.
    list = runner->instancesByObject[t->object];
    // A tail can meet nothing, so it is not here: the seal decides as it would without it.
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) if (!list[i]->destroyed && !shotTailOf(battle, list[i])) return;

    // A row is one exact start height across the Alarm, not a run in creation order. Its first member
    // holds the least approach time and the conjunction of all its eased members' safety decisions.
    uint32_t n = 0;
    float stop = INFINITY;
    for (size_t i = 0; i < arrlenu(o->births); ++i) {
        CtrOpeningBirth* b = &o->births[i];
        const Instance* m = b->inst;
        float start = m ? m->ystart : b->start, speed = m ? m->vspeed : b->speed;
        ComposeEntrantPlan p;
        uint32_t kind = CtrPlay_entryPlan(runner, b->object, start, speed, &p);
        if (kind == COMPOSE_PLAN_NONE) continue;
        if (!b->own || kind == CTR_ENTRY_NO_FRAME || kind == COMPOSE_PLAN_UNKNOWN || p.hingeRows != e->hinge) return;
        if (m && (!m->active || m->destroyed || m->objectIndex != b->object || m->y != m->ystart ||
                  m->gravity != 0 || m->friction != 0 || m->pathIndex >= 0)) return;
        if (kind == COMPOSE_PLAN_NATIVE) continue;
        uint32_t row = 0;
        while (row < n && o->births[row].start != start) ++row;
        o->births[n++] = (CtrOpeningBirth){.inst = m, .start = start, .row = row, .approach = p.approach, .safe = true};
        CtrOpeningBirth* first = &o->births[row];
        if (p.approach < first->approach) first->approach = p.approach;
        if (kind != COMPOSE_PLAN_FAST || !openingSafe(&p, speed)) first->safe = false;
        if (!first->safe && first->approach < stop) stop = first->approach;
    }
    // Never leapfrog a kept row, even on a tie. No marks are published before the complete cohort is known.
    for (uint32_t i = 0; i < n; ++i) {
        const CtrOpeningBirth* b = &o->births[i];
        if (b->inst && o->births[b->row].approach < stop) arrput(o->cuts, b->inst);
    }
}

HT_CODE bool CtrPlay_hasEntryCuts(void) {
    const CtrPlayBattle* battle = (const CtrPlayBattle*)ctrPlayFlight;
    return battle && arrlenu(battle->opening.cuts) != 0;
}

HT_CODE bool CtrPlay_entryCut(const Instance* inst) {
    const CtrPlayBattle* battle = (const CtrPlayBattle*)ctrPlayFlight;
    if (!battle) return false;
    const CtrOpening* o = &battle->opening;
    for (size_t i = 0; i < arrlenu(o->cuts); ++i) if (o->cuts[i] == inst) return true;
    return false;
}

// Before the motion pass (after every Step event): each held shot's pose back to the one it held, and where it starts.
static HT_CODE void shotLifeBefore(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    CtrOpening* o = &battle->opening;
    if (o->maker && runner->frameCount + 1 >= o->due) {
        if (runner->frameCount + 1 == o->due && arrlenu(o->births)) openingDecide(runner, battle, t);
        o->maker = nullptr;
        arrsetlen(o->births, 0);
    }
    Instance** list = runner->instancesByExactObject[t->object];
    uint8_t stamp = (uint8_t)(runner->frameCount + 1);
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || !(p->transitFlags & HT_ENDED)) continue;
        if (inst->vspeed != p->stretchVs) {
            inst->vspeed = p->stretchVs;
            Instance_computeSpeedFromComponents(inst);
        }
        if (inst->imageYscale != p->stretchYs) {
            inst->imageYscale = p->stretchYs;
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        }
        p->transitY0 = inst->y;
        p->transitFrame = stamp ? stamp : 1; // never 0: a zeroed record does not match
    }
}

// After the motion pass: a held shot the pass moved by its held vspeed alone, on a stream Step, crosses the hinge's
// wholly hidden part k times as fast (the header above).
static HT_CODE void shotLifeAfter(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    Instance** list = runner->instancesByExactObject[t->object];
    ptrdiff_t n = arrlen(list);
    if (n == 0 || runner->physics || battle->flight.hinge == 0) return;
    uint8_t stamp = (uint8_t)(runner->frameCount + 1);
    stamp = stamp ? stamp : 1;
    ShotLifeMap stream, tailMap;
    int have = -1; // resolve the stream map once, at the first held shot (-1 not asked, 0 none, 1 the map)
    const double k = (double)t->kNum / t->kDen;
    for (ptrdiff_t i = 0; i < n; ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || !(p->transitFlags & HT_ENDED) || p->transitFrame != stamp) continue;
        const ShotLifeMap* use = &stream;
        if (p->transitFlags & HT_TAIL) {
            // A tail crosses the hinge of its latched copy, the rows between its Top and Bottom pieces; a copy with no
            // Bottom piece (the stretch's band) has none.
            CtrTailMap copy;
            if (!shotTailMap(runner, battle, inst, runner->frameCount + 1, &tailMap, &copy) ||
                !(tailMap.bottomTop < INFINITY) || !(tailMap.topBottom < tailMap.bottomTop)) continue;
            use = &tailMap;
        } else {
            if (have < 0)
                have = shotLifeMapAt(runner, battle, &stream, runner->frameCount + 1) == SHOT_LIFE_STREAM &&
                       stream.topBottom < stream.bottomTop;
            if (!have) continue;
        }
        const ShotLifeMap map = *use;
        float vs = inst->vspeed;
        if (inst->pathIndex >= 0 || inst->gravity != 0.0f || inst->friction != 0.0f) {
            hingeTransitFault(runner, &battle->flight, p, inst, CTR_TRANSIT_LAW);
            continue;
        }
        if (vs != p->stretchVs || inst->y != (float)(p->transitY0 + vs)) {
            hingeTransitFault(runner, &battle->flight, p, inst, CTR_TRANSIT_MOVED);
            continue;
        }
        if (vs >= 0.0f) continue;
        double top, bottom;
        if (!hingeTransitExtent(runner->dataWin, inst, &top, &bottom)) {
            hingeTransitFault(runner, &battle->flight, p, inst, CTR_TRANSIT_SPRITE);
            continue;
        }
        float y = (float)CtrHinge_stepY(p->transitY0, vs, top, bottom, map.topBottom, map.bottomTop, k, (int)t->directions);
        if (y == inst->y) continue;
        inst->y = y;
        SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        ++battle->flight.lifeFaster;
    }
}

// The Top copy of `other` a held shot can meet this Step (the header's "What it meets"): false, none (no stream, or
// hidden, or unlanded). Else *dy, the copy's y less other's, and the Top's whole rows lo..hi of room y.
static HT_CODE bool shotLifeTop(Runner* runner, CtrPlayBattle* battle, const Instance* other, double* lo, double* hi,
                                float* dy) {
    ShotLifeMap map;
    *dy = 0.0f;
    if (!other->active || other->destroyed || shotLifeMode(runner, battle, &map) != SHOT_LIFE_STREAM || !CtrPlay_topCopy ||
        CtrPlay_topCopy(other, dy) == CTR_TOP_NONE)
        return false;
    *lo = ceilf(map.limit);
    *hi = ceilf(map.topBottom) - 1.0;
    return *lo <= *hi;
}

// collision_gm14.c collision_rectangle(_list), `self` asking candidate `inst` over the rows [*y1, *y2]: -1, not a held
// shot (tested as on PC); 0, they pass; 1, test it on the rows *y1..*y2 now hold: self's rows moved with its Top copy,
// cut to the Top's whole rows. A list's candidates are its grid's, found by the game's rows: a moved copy is passed
// there (no entrant's code asks a list). A tail passes every query.
HT_CODE int32_t CtrPlay_shotRect(Runner* runner, Instance* self, Instance* inst, double* y1, double* y2, bool list) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    if (!battle || !shotLifeHeld(battle, inst)) return -1;
    double lo, hi;
    float dy;
    if (inst->destroyed || !inst->active || !self || self->objectIndex == inst->objectIndex || shotTailOf(battle, inst) ||
        !shotLifeTop(runner, battle, self, &lo, &hi, &dy) ||
        (list && dy != 0.0f))
        return 0;
    double a = *y1 + dy, b = *y2 + dy;
    *y1 = a > lo ? a : lo;
    *y2 = b < hi ? b : hi;
    return *y1 <= *y2;
}

// Report the first meeting of each pair this Step. The caller still returns each query's true hit result.
HT_CODE void CtrPlay_shotMet(Runner* runner, Instance* self, Instance* inst, double y1, double y2) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    if (!battle || !self) return;
    CtrFlightEncounter* e = &battle->flight;
    uint32_t step = (uint32_t)shotLifeStep(runner);
    if (e->lifeMetStep != step) {
        e->lifeMetStep = step;
        arrsetlen(e->lifeMetPairs, 0);
    }
    uint64_t pair = ((uint64_t)inst->instanceId << 32) | self->instanceId;
    for (size_t i = arrlenu(e->lifeMetPairs); i > 0; --i)
        if (e->lifeMetPairs[i - 1] == pair) return;
    arrput(e->lifeMetPairs, pair);
    ++e->lifeMeets;
    float dy = 0.0f;
    if (CtrPlay_topCopy) CtrPlay_topCopy(self, &dy);
    logInfo(slMeets, (int)battle->flight.fight->group, (int)runner->frameCount, (unsigned)inst->instanceId,
            (unsigned)self->instanceId, (int)self->objectIndex, y1, y2, (double)dy);
}

// A collision event's pair once its boxes overlap (z_hitcheck.c Hitcheck_pair; runner.c's pairs with no precise
// test through CtrPlay_shotBoxesApart): -1, no held shot in it (as on PC); 0, they pass (a tail always); 1, its test
// may use only the whole rows lo..hi of room y.
HT_CODE int32_t CtrPlay_shotPairRows(Instance* a, Instance* b, double* lo, double* hi) {
    Runner* runner = (Runner*)ctrPlayFlightRunner;
    CtrPlayBattle* battle = runner ? shotLifeBattle(runner) : nullptr;
    if (!battle) return -1;
    int32_t object = battle->flight.transit->object;
    bool isShotA = a->objectIndex == object, isShotB = b->objectIndex == object;
    if (isShotA == isShotB) return isShotA && (shotTailOf(battle, a) || shotTailOf(battle, b)) ? 0 : -1;
    Instance *shot = isShotA ? a : b, *other = shot == a ? b : a;
    if (!shotLifeHeld(battle, shot)) return -1;
    if (!shot->active || shot->destroyed || shotTailOf(battle, shot)) return 0;
    float dy;
    return shotLifeTop(runner, battle, other, lo, hi, &dy) && dy == 0.0f;
}

// runner.c's collision pass, a pair whose boxes overlap and that has no precise test (its first test and its solid
// recheck): whether it is to pass. The boxes' common rows cut to CtrPlay_shotPairRows's.
HT_CODE bool CtrPlay_shotBoxesApart(Instance* a, Instance* b, double aTop, double aBottom, double bTop, double bBottom) {
    double lo, hi;
    int32_t rows = CtrPlay_shotPairRows(a, b, &lo, &hi);
    if (rows <= 0) return rows == 0;
    double top = aTop > bTop ? aTop : bTop, bottom = aBottom < bBottom ? aBottom : bBottom;
    if (top < lo) top = lo;
    if (bottom > hi + 1.0) bottom = hi + 1.0;
    return !(top < bottom);
}

// runner.c Runner_destroyInstance's first play hold (before Omega's hold): a yellow shot
// past PC's end, then the Mad Dummy cleanup's own answer.
HT_CODE bool CtrPlay_destroyKeeps(Runner* runner, Instance* inst) {
    return shotLifeKeeps(runner, inst) || CtrPlay_madDummyDeferCleanup(runner, inst);
}

static HT_CODE void shotLifeReport(Runner* runner, const CtrFlightEncounter* e) {
    logInfo(slSummary, (int)e->fight->group, (int)e->fight->room, (unsigned)e->lifeEnded, (unsigned)e->lifeGone,
            (unsigned)e->lifeMeets, (unsigned)e->lifeFaster, (int)e->transit->kNum, (int)e->transit->kDen,
            (int)e->hinge, (int)runner->frameCount);
}

// A reaction child (no teleport: a visible Top contact's reaction starts at the point of
// impact that is drawn): an instance of a declared reaction object (CtrFlightTransit.reactions: the box's and the
// fodder's broken pieces, the plus bomb's explosion) made by its declared maker's own code while that maker's Top copy
// is moved (an entrant's eased copy, CtrPlay_topCopy) draws its Top copy that far from its own y, the maker's dy of
// that Step, for its whole life (ctr_m0b.inc m0bEntryOperands, compose.c entryState). The bomb's explosion, made 6
// Steps after the hit, takes the bomb's copy of that Step. Its birth, clock, motion, damage and RNG stay the game's,
// and so does its Bottom: only the Top copy moves. Any other birth, and a child of a copy that is not moved, is drawn
// as itself.
HT_CODE void CtrPlay_reactionBirth(Runner* runner, const Instance* inst) {
    CtrPlayBattle* battle = shotLifeBattle(runner);
    if (!battle || !CtrPlay_topCopy) return;
    if (battle->flight.fight->group == 81 && CtrPlay_entryPlan) openingBirth(runner, battle, inst);
    const Instance* maker = runner->vmContext->currentInstance;
    if (!maker) return;
    const CtrFlightTransit* t = battle->flight.transit;
    for (uint32_t i = 0; i < t->reactionCount; ++i) {
        if (t->reactions[i].creator != maker->objectIndex || t->reactions[i].object != inst->objectIndex) continue;
        float dy = 0.0f;
        if (CtrPlay_topCopy(maker, &dy) != CTR_TOP_MOVED) return;
        hmput(battle->reactions, inst->instanceId, dy);
        logInfo(slReact, (int)battle->flight.fight->group, (int)runner->frameCount, (unsigned)inst->instanceId,
                (int)inst->objectIndex, (unsigned)maker->instanceId, (double)dy);
        return;
    }
}

// The drawer's asks (ctr_m0b.inc): a reaction child's Top copy dy, and the rule's reaction objects (each once) with
// each one's row edge (edge[n]: its sprite, 0xFFFF for none, its pitch and the room's width; compose.h reactEdge).
HT_CODE bool CtrPlay_reactionDy(const Instance* inst, float* dy) {
    CtrPlayBattle* battle = (CtrPlayBattle*)ctrPlayFlight;
    const CtrPlayReaction* r = battle && battle->reactions ? hmgetp_null(battle->reactions, inst->instanceId) : nullptr;
    if (!r) return false;
    *dy = r->value;
    return true;
}

HT_CODE uint32_t CtrPlay_reactionObjects(uint16_t* out, uint16_t (*edge)[3], uint32_t most) {
    CtrPlayBattle* battle = (CtrPlayBattle*)ctrPlayFlight;
    if (!battle || battle->flight.transitState != HT_RULE || !battle->flight.transit) return 0;
    const CtrFlightTransit* t = battle->flight.transit;
    uint32_t n = 0;
    for (uint32_t i = 0; i < t->reactionCount; ++i) {
        const CtrFlightReaction* r = &t->reactions[i];
        uint16_t object = (uint16_t)r->object;
        bool seen = false;
        for (uint32_t k = 0; k < n; ++k) seen |= out[k] == object;
        if (seen || n >= most) continue;
        out[n] = object;
        edge[n][0] = r->edgeSprite < 0 ? 0xFFFFu : (uint16_t)r->edgeSprite; // (flight_play.py: an edge's object has one pair)
        edge[n][1] = r->edgePitch;
        edge[n][2] = r->edgeWidth;
        n++;
    }
    return n;
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
