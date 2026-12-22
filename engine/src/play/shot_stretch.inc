// Stretch transit (hinge_transit.inc's include; play UT.G80.shotspeed): the runner side of
// play/shot_stretch.h. Which projectiles are the hinge transit's (born of a declared creator, looked up each Step, a
// copy never); so are the route, the declared state and the faults (one fault table, one summary line). What differs:
// - the velocity is not locked: the shot's own Step changes its vspeed (G80's shot: -0.2 a Step) and its size
//   before the motion pass. The motion pass must still have moved it by exactly its hspeed and vspeed (no path,
//   friction or gravity), else stock motion for the rest of its life, as a band transit's. Each shot keeps its own
//   acceleration and growth until its PC place meets his body, then holds that pose (G80 and G57 alike);
// - the hidden rows and the map are the composed Step's: the row's terms at the scene's rest, read from the interval
//   by the adapter before the Step ran (stretchRoute, ctr_m0b.inc m0bStepRoute: Compose_twoRest), and the endpoints'
//   y now (one live instance of each probe's object, after the motion pass: what the Draw samples, nothing in the
//   battle room moving them after it), with the camera's view, through compose_two.h's map: the Draw's own. The
//   play's declared state is where the scene is at rest (G80: the box form's turn counter is 1, its first turn, whose
//   phases never leave rest: tools/compose/test_g80_shot_rest.py); no Draw, latch or frame of the composer is read,
//   so a Step whose Draw is skipped moves the shot as a drawn one does.
// A composed Step without this Step's terms, or without one live instance of each endpoint, is a fault
// (CTR_TRANSIT_STRETCH) and moves nothing; a row that is off this Step (his y not above the box top) moves nothing
// and is no fault (the Draw places nothing on the stretch either).
// play_change.c inherits the target's fast-math options. The map and its Step-side inputs need the same arithmetic
// as compose.c; change the options for this include only, not the legacy band or the other plays.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC push_options
#pragma GCC optimize ("no-fast-math", "fp-contract=off")
#endif
#include "play/shot_stretch.h"

static const char htStretchWave[] HT_TEXT =
    "Hinge transit: G%d room %d frame %d: motion adjusted on %u shots in %u updates (hidden k %d/%d, hinge %d)\n";

// The one live instance of `object` (exactly it), or nullptr when there is none or more than one.
static HT_CODE Instance* shotStretchOne(Runner* runner, int32_t object) {
    if (object < 0 || (uint32_t)object >= runner->dataWin->objt.count) return nullptr;
    Instance** list = runner->instancesByExactObject[object];
    Instance* one = nullptr;
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        if (!list[i]->active || list[i]->destroyed) continue;
        if (one) return nullptr;
        one = list[i];
    }
    return one;
}

typedef struct {
    Instance* from;
    float terms[4], viewY, cy;
} ShotStretchMap;

enum { STRETCH_ON = -2, STRETCH_OFF = -1 }; // nonnegative: CTR_TRANSIT_* fault

static HT_CODE int shotStretchMap(Runner* runner, const CtrFlightEncounter* e, ShotStretchMap* map) {
    GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    if (!camera || !(camera->viewHeight > 0)) return CTR_TRANSIT_VIEW;
    if (e->stretchRoute != runner->frameCount + 1) return CTR_TRANSIT_STRETCH;
    Instance* from = shotStretchOne(runner, e->stretchFromObject);
    Instance* to = shotStretchOne(runner, e->stretchToObject);
    if (!from || !to) return CTR_TRANSIT_STRETCH;
    map->from = from;
    map->viewY = (float)camera->viewY;
    map->cy = (float)camera->viewHeight / 240.0f;
    return Compose_twoTerms(from->y, to->y, map->viewY, map->cy, e->stretchFrom, e->stretchTo, map->terms) ?
           STRETCH_ON : STRETCH_OFF;
}

// PC's contact: the shot keeps its own Step's speed-up and growth only as far as PC's own flight
// goes. Its PC place (stretchPcY: the motion pass alone, from where the play first saw it) is followed every Step;
// the first Step that place's box (the game's own Collision_computeBBox of the shot there, with its pose now) meets
// the box of the row's `from` instance (his body: where PC's shot makes contact) fixes the pose PC shows last
// (vspeed and image_yscale after that Step's own Step). Only a shot the play has moved is ever held: on a route
// where it was never moved its place is PC's and it makes that contact itself.
static HT_CODE void shotStretchContact(Runner* runner, Instance* from, CtrPlayProjectile* p, Instance* inst) {
    Instance pc = *inst;
    pc.y = p->stretchPcY;
    InstanceBBox a = Collision_computeBBox(runner, &pc), b = Collision_computeBBox(runner, from);
    if (!a.valid || !b.valid || a.left > b.right || a.right < b.left || a.top > b.bottom || a.bottom < b.top) return;
    p->stretchVs = inst->vspeed;
    p->stretchYs = inst->imageYscale;
    p->stretchState |= 2;
}

static inline bool shotStretchHoldsPose(const CtrFlightTransit* t) {
    return t->stretchPose == CTR_STRETCH_HOLD_PC_POSE;
}

// Snapshot the native motion base first. Only genuinely participating Steps restore a previously held pose.
// Re-sample the map after motion before changing y, because its endpoints are sampled there by Draw.
static HT_CODE void shotStretchBefore(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    hingeTransitBefore(runner, battle, t);
    if (!shotStretchHoldsPose(t)) return;
    const CtrFlightEncounter* e = &battle->flight;
    int32_t step = runner->frameCount + 1;
    if (e->transitRoute != step || e->stretchRoute != step || runner->pendingRoom != -1 || runner->physics) return;
    bool admitted = false;
    Instance** list = runner->instancesByExactObject[t->object];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || (p->transitFlags & (HT_BORN | HT_REFUSED | HT_TAIL)) != HT_BORN || !(p->stretchState & 2)) continue;
        if (!admitted) {
            ShotStretchMap map;
            if (!hingeTransitGate(runner, t) || shotStretchMap(runner, e, &map) != STRETCH_ON) break;
            admitted = true;
        }
        if (inst->vspeed != p->stretchVs) {
            inst->vspeed = p->stretchVs;
            Instance_computeSpeedFromComponents(inst);
        }
        if (inst->imageYscale != p->stretchYs) {
            inst->imageYscale = p->stretchYs;
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        }
    }
}

static HT_CODE void shotStretchAfter(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    CtrFlightEncounter* e = &battle->flight;
    bool movedLast = e->transitMovedLast;
    e->transitMovedLast = false;
    Instance** list = runner->instancesByExactObject[t->object];
    ptrdiff_t n = arrlen(list);
    if (n == 0) {
        if (e->transitPetals) {
            logInfo(htStretchWave, (int)e->fight->group, (int)runner->currentRoomIndex, (int)runner->frameCount,
                    (unsigned)e->transitPetals, (unsigned)e->transitSteps, (int)t->kNum, (int)t->kDen, (int)e->stretchHinge);
            e->transitPetals = e->transitSteps = 0;
        }
        return;
    }
    if (runner->pendingRoom != -1 || runner->physics) return;
    int route = -1; // -1 not asked, 0 sits out, 1 on the stretch
    uint8_t stamp = (uint8_t)(runner->frameCount + 1);
    stamp = stamp ? stamp : 1;
    double k = (double)t->kNum / t->kDen;
    ShotStretchMap map;
    bool moved = false;
    bool holdPcPose = shotStretchHoldsPose(t);
    for (ptrdiff_t i = 0; i < n; ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || (p->transitFlags & (HT_BORN | HT_REFUSED | HT_TAIL)) != HT_BORN || p->transitFrame != stamp) continue;
        float hs = inst->hspeed, vs = inst->vspeed;
        if (inst->pathIndex >= 0 || inst->friction != 0.0f || inst->gravity != 0.0f) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_LAW);
            continue;
        }
        if (inst->x != (float)(p->transitX0 + hs) || inst->y != (float)(p->transitY0 + vs)) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_MOVED);
            continue;
        }
        if (holdPcPose) {
            if (!(p->stretchState & 1)) p->stretchPcY = p->transitY0, p->stretchState |= 1;
            p->stretchPcY += vs;
        }
        if (vs == 0.0f) continue;
        if (route < 0) {
            route = 0;
            if (e->transitRoute != runner->frameCount + 1) {
                ++e->transitUnrouted;
                if (movedLast) hingeTransitFault(runner, e, nullptr, nullptr, CTR_TRANSIT_DRAW_LOST);
            } else if (!hingeTransitGate(runner, t)) {
                ++e->transitGated;
            } else {
                int status = shotStretchMap(runner, e, &map);
                if (status == STRETCH_ON) route = 1;
                else if (status >= 0) hingeTransitFault(runner, e, nullptr, nullptr, status);
            }
        }
        if (route == 0) continue;
        double top, bottom;
        if (!hingeTransitExtent(runner->dataWin, inst, &top, &bottom)) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_SPRITE);
            continue;
        }
        if (holdPcPose && !(p->stretchState & 2) && (p->transitFlags & HT_MOVED)) shotStretchContact(runner, map.from, p, inst);
        float y = CtrStretch_stepY(p->transitY0, vs, map.viewY, map.cy, map.terms, e->stretchFrom, top, bottom,
                                   e->stretchHinge, k, (int)t->directions);
        if (y == inst->y) continue;
        inst->y = y;
        SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        moved = true;
        ++e->transitSteps;
        ++e->transitFaster;
        if (!(p->transitFlags & HT_MOVED)) {
            p->transitFlags |= HT_MOVED;
            ++e->transitPetals;
            ++e->transitSped;
        }
    }
    e->transitMovedLast = moved;
}

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC pop_options
#endif
