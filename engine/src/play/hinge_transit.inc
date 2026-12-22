// Hinge transit (play_change.c's include): scales the vertical speed only, by k = 1.3, while
// the projectile is wholly hidden between the screens. The arithmetic is play/hinge_transit.h's; this is the runner
// side: which projectiles, which band, and when.
//
// Which: the instances of the rule's object born of a declared creator after admission (CtrPlay_trackFlight's birth
// flag; a copy or a placement is tracked for its bounds but never flagged), looked up through the runner's
// per-object list each Step. No instance pointer is kept from one Step to the next. A Step of any other fight, or of
// Original, never reaches this file (CtrPlay_flight is null there), and a flight without a rule resolves to none once.
// When: only on a Step whose route the Split adapter prepared as the composed interval before the Step ran
// (transitRoute, stamped for this very Step after the play step by ctr_m0b.inc's m0bStepRoute; a composed Step draws
// the projectile as one image across the hinge with any setting: transit_plane, tools/aot/flight_play.py) and the
// rule's declared state holds (hingeTransitGate; Omega: the master object's dcon == 0, the fight before Flowey's
// defeat, whose leaving destroys every petal in the same event). A Step on the existing route (before admission,
// after an interval is lost, after a veto) or outside the state moves nothing. A Draw that loses the interval after a
// faster Step is only known at the next Step: the faster Step stands (its collisions and outcome are not rolled back)
// and is counted as a fault (CTR_TRANSIT_DRAW_LOST), as is every other refusal. Every fault says
// M0B_FLIGHT_TRANSIT_REFUSED (the first of a kind and then every 256th, CtrFlight_logFallback), the fallback gate's
// name (tools/analysis/fallback_table.json), so a run with any fault fails its gate; the teardown summary gives every
// count.
// What moves: only the game's own motion. Before the motion pass (G45_BEFORE_MOTION, after the Step events) each
// projectile's position is noted; after it (G45_AFTER_MOTION, before Outside Room, collisions and the Draw) the pass
// must have moved it by exactly its hspeed and vspeed with no path, friction or gravity, and its velocity must be the
// one it first moved with. Anything else (a script moved it, its speed or direction changed, a path) refuses that
// projectile for the rest of its life: stock motion. Only y is written, by the Step's hidden share of its own vspeed.
// The band: the room view's panel rows [bandRow, bandRow + H) from the camera as it stands after the motion pass (the
// camera the Step's Draw uses: in room 294 nothing writes the view between the motion pass and that Draw) and the
// hinge latched at room entry (the composer's own rows: CtrBattlesplit_hingeRows, read once). Room y in the band is on
// no panel in any presentation: composed Split shows the view's rows on Top and rows from bandRow + H on Bottom; every
// other route shows the view alone. So a faster part of a Step is never drawn; a later downward view move can uncover
// a petal that went faster, showing how far it is ahead of PC: at most (1 - 1/k) times the view's downward range
// while it was hidden (about 1.73 panel px at Omega's dcon 0). Hidden means the drawn image: the circle
// about the origin through the farthest corner of the texture item's target rectangle of every frame of the sprite
// (the quad the renderer draws, ctr_renderer.c ctrDrawSprite), scaled; the same at any angle and any frame, so a
// spinning or animating sprite's band is fixed. The builder proves the projectile and its ancestors have no Draw
// event (the default draw is that quad) and that the scene draws it on the both-panel plane (tools/aot/flight_play.py
// transit_plane).
#include "play/hinge_transit.h"

#ifdef __3DS__
#define HT_CODE __attribute__((noinline, section(".text_hingetransit")))
#define HT_TEXT __attribute__((section(".rodata_hingetransit_in_text")))
#else
#define HT_CODE __attribute__((noinline))
#define HT_TEXT
#endif

// transitFlags: born of a declared creator (CtrPlay_trackFlight), its law, whether it has moved faster.
enum { HT_BORN = 1, HT_LOCKED = 2, HT_REFUSED = 4, HT_MOVED = 8, HT_TAIL = 32 };
// CtrFlightEncounter.transitState
enum { HT_UNRESOLVED = 0, HT_NONE = 1, HT_RULE = 2 };

static const char htRefused[] HT_TEXT =
    "Hinge transit fault: G%d room %d instance %u (object %d) kind %d, count %u: stock motion from here (game frame %d; "
    "M0B_FLIGHT_TRANSIT_REFUSED)\n";
static const char htWave[] HT_TEXT =
    "Hinge transit: G%d room %d frame %d: %u projectiles moved faster while wholly hidden, %u Steps (k %d/%d, "
    "hinge %d)\n";
static const char htSummary[] HT_TEXT =
    "Hinge transit summary: G%d room %d: unexpected %u (moved %u, turned %u, law %u, sprite %u, view %u, draw lost %u); "
    "sat out %u Steps (existing route %u, state %u); %u projectiles moved faster in %u Steps (game frame "
    "%d)\n";
static const char htStretchSummary[] HT_TEXT =
    "Hinge transit summary: G%d room %d: unexpected %u (moved %u, law %u, sprite %u, view %u, draw lost %u, "
    "stretch %u); sat out %u Steps (existing route %u, state %u); motion adjusted on %u shots in %u updates "
    "(game frame %d)\n";

// The rule's declared state this Step (play_change.c: the instance variable by name).
static HT_CODE bool hingeTransitGate(Runner* runner, const CtrFlightTransit* t);

// A fault of kind `fault` (CTR_TRANSIT_*): a projectile's (p and inst) keeps stock motion for the rest of its life; a
// Step's (no projectile) moves nothing that Step.
static HT_CODE void hingeTransitFault(Runner* runner, CtrFlightEncounter* e, CtrPlayProjectile* p, const Instance* inst,
                                      int fault) {
    if (p) p->transitFlags |= HT_REFUSED;
    uint32_t count = ++e->transitFault[fault];
    if (CtrFlight_logFallback(count))
        logInfo(htRefused, (int)e->fight->group, (int)runner->currentRoomIndex, inst ? (unsigned)inst->instanceId : 0u,
                inst ? (int)inst->objectIndex : -1, fault, (unsigned)count, (int)runner->frameCount);
}

// The drawn image's extent about the origin along y, the same at every angle and frame (the header above): false
// when the sprite or one of its frames' texture items is not there.
static HT_CODE bool hingeTransitExtent(const DataWin* dw, const Instance* inst, double* top, double* bottom) {
    if ((uint32_t)inst->spriteIndex >= dw->sprt.count) return false;
    const Sprite* s = &dw->sprt.sprites[inst->spriteIndex];
    if (s->textureCount == 0 || !s->tpagIndices) return false;
    double r = 0.0;
    for (uint32_t f = 0; f < s->textureCount; ++f) {
        int32_t at = s->tpagIndices[f];
        if (at < 0 || (uint32_t)at >= dw->tpag.count || !dw->tpag.items[at].present) return false;
        const TexturePageItem* t = &dw->tpag.items[at];
        double ft, fb;
        // the target rectangle as box margins (right and bottom inclusive)
        if (t->targetWidth == 0 || t->targetHeight == 0 ||
            !CtrHinge_extentY(t->targetX, t->targetX + t->targetWidth - 1.0, t->targetY, t->targetY + t->targetHeight - 1.0,
                              s->originX, s->originY, inst->imageXscale, inst->imageYscale, &ft, &fb))
            return false;
        if (fb > r) r = fb;
    }
    *top = -r;
    *bottom = r;
    return true;
}

static HT_CODE void hingeTransitBefore(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    Instance** list = runner->instancesByExactObject[t->object];
    uint8_t stamp = (uint8_t)(runner->frameCount + 1);
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || (p->transitFlags & (HT_BORN | HT_REFUSED)) != HT_BORN) continue;
        p->transitX0 = inst->x;
        p->transitY0 = inst->y;
        p->transitFrame = stamp ? stamp : 1; // never 0: a zeroed record does not match
    }
}

static HT_CODE void hingeTransitAfter(Runner* runner, CtrPlayBattle* battle, const CtrFlightTransit* t) {
    CtrFlightEncounter* e = &battle->flight;
    bool movedLast = e->transitMovedLast;
    e->transitMovedLast = false;
    Instance** list = runner->instancesByExactObject[t->object];
    ptrdiff_t n = arrlen(list);
    if (n == 0) {
        if (e->transitPetals) { // the wave is over: one line for it
            logInfo(htWave, (int)e->fight->group, (int)runner->currentRoomIndex, (int)runner->frameCount,
                    (unsigned)e->transitPetals, (unsigned)e->transitSteps, (int)t->kNum, (int)t->kDen, (int)e->hinge);
            e->transitPetals = e->transitSteps = 0;
        }
        return;
    }
    if (runner->pendingRoom != -1 || runner->physics) return; // the motion pass did not run as one add a Step
    // The route this Step runs, as prepared before it: asked once, at the first projectile that would cross the band.
    int route = -1; // -1 not asked, 0 sits out, 1 composed across the hinge
    uint8_t stamp = (uint8_t)(runner->frameCount + 1);
    stamp = stamp ? stamp : 1;
    double k = (double)t->kNum / t->kDen, b0 = 0, b1 = 0;
    const DataWin* dw = runner->dataWin;
    bool moved = false;
    for (ptrdiff_t i = 0; i < n; ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        CtrPlayProjectile* p = projectileFor(battle, inst);
        if (!p || (p->transitFlags & (HT_BORN | HT_REFUSED)) != HT_BORN || p->transitFrame != stamp) continue;
        float hs = inst->hspeed, vs = inst->vspeed;
        if (inst->pathIndex >= 0 || inst->friction != 0.0f || inst->gravity != 0.0f) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_LAW);
            continue;
        }
        if (inst->x != (float)(p->transitX0 + hs) || inst->y != (float)(p->transitY0 + vs)) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_MOVED);
            continue;
        }
        if (hs == 0.0f && vs == 0.0f) continue;
        if (!(p->transitFlags & HT_LOCKED)) {
            p->transitFlags |= HT_LOCKED;
            p->transitVx = hs;
            p->transitVy = vs;
        } else if (p->transitVx != hs || p->transitVy != vs) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_TURNED);
            continue;
        }
        if (vs == 0.0f || !((vs > 0.0f ? CTR_HINGE_DOWN : CTR_HINGE_UP) & t->directions)) continue;
        if (route < 0) {
            route = 0;
            bool composed = e->transitRoute == runner->frameCount + 1;
            if (!composed) {
                ++e->transitUnrouted;
                if (movedLast) hingeTransitFault(runner, e, nullptr, nullptr, CTR_TRANSIT_DRAW_LOST);
            } else if (!hingeTransitGate(runner, t)) {
                ++e->transitGated;
            } else {
                GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
                if (!camera || camera->viewHeight != t->viewHeight) {
                    hingeTransitFault(runner, e, nullptr, nullptr, CTR_TRANSIT_VIEW);
                } else {
                    double perRow = camera->viewHeight / 240.0;
                    b0 = camera->viewY + t->bandRow * perRow;
                    b1 = b0 + e->hinge * perRow;
                    route = 1;
                }
            }
        }
        if (route == 0) break; // nothing moves this Step
        // A Step whose sweep cannot reach the band's inside moves natively: no extent needed.
        double y0 = p->transitY0, y1 = y0 + vs;
        if ((vs > 0.0f ? y1 <= b0 || y0 >= b1 : y1 >= b1 || y0 <= b0) || b1 <= b0) continue;
        double top, bottom;
        if (!hingeTransitExtent(dw, inst, &top, &bottom)) {
            hingeTransitFault(runner, e, p, inst, CTR_TRANSIT_SPRITE);
            continue;
        }
        float y = (float)CtrHinge_stepY(y0, vs, top, bottom, b0, b1, k, (int)t->directions);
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

#include "play/shot_stretch.inc"
#include "play/shot_life.inc"

// CtrPlay_madDummyMotion's call for a flight with no Mad Dummy: resolve the flight's rule once (none: never called
// again), then the rule's two phases.
static HT_CODE void hingeTransitMotion(Runner* runner, CtrPlayBattle* battle, enum MadDummyMissilePhase phase) {
    CtrFlightEncounter* e = &battle->flight;
    if (e->transitState == HT_UNRESOLVED) {
        e->transitState = HT_NONE;
        for (uint32_t i = 0; i < CtrPlay_transits.count; ++i) {
            const CtrFlightTransit* t = CtrPlay_transits.rows[i].rule;
            if (CtrPlay_transits.rows[i].play == e->fight->id && (uint32_t)t->object < runner->dataWin->objt.count &&
                (uint32_t)t->gateObject < runner->dataWin->objt.count) {
                e->transit = t;
                e->transitState = HT_RULE;
                break;
            }
        }
        if (e->transitState != HT_RULE) return;
    }
    const CtrFlightTransit* t = e->transit;
    // A stream rule (no stretch, play/shot_life.inc) has no band of its own: its kept shots' pose and hinge crossing.
    if (phase == G45_BEFORE_MOTION) {
        if (t->stretch) shotStretchBefore(runner, battle, t);
        else if (!t->stream) hingeTransitBefore(runner, battle, t);
        if (t->extend) shotLifeBefore(runner, battle, t);
    } else if (phase == G45_AFTER_MOTION) {
        if (t->stretch) shotStretchAfter(runner, battle, t);
        else if (!t->stream) hingeTransitAfter(runner, battle, t);
        if (t->extend) shotLifeAfter(runner, battle, t);
    }
}

// CtrPlay_reportFlightFallbacks' line for a flight with a rule, at teardown, whether or not any wave moved: the faults
// by kind (each kind's first already said M0B_FLIGHT_TRANSIT_REFUSED), then the Steps the rule sat out by design
// (the existing route, outside the declared state), which are not faults.
static HT_CODE void hingeTransitReport(Runner* runner, const CtrFlightEncounter* e) {
    const uint32_t* f = e->transitFault;
    uint32_t faults = 0;
    for (int i = 0; i < CTR_TRANSIT_FAULTS; ++i) faults += f[i];
    if (e->transit->extend) shotLifeReport(runner, e);
    if (e->transit->stretch) {
        logInfo(htStretchSummary, (int)e->fight->group, (int)e->fight->room, (unsigned)faults, (unsigned)f[CTR_TRANSIT_MOVED],
                (unsigned)f[CTR_TRANSIT_LAW], (unsigned)f[CTR_TRANSIT_SPRITE], (unsigned)f[CTR_TRANSIT_VIEW],
                (unsigned)f[CTR_TRANSIT_DRAW_LOST], (unsigned)f[CTR_TRANSIT_STRETCH], (unsigned)(e->transitUnrouted + e->transitGated),
                (unsigned)e->transitUnrouted, (unsigned)e->transitGated, (unsigned)e->transitSped, (unsigned)e->transitFaster,
                (int)runner->frameCount);
        return;
    }
    logInfo(htSummary, (int)e->fight->group, (int)e->fight->room, (unsigned)faults, (unsigned)f[CTR_TRANSIT_MOVED],
            (unsigned)f[CTR_TRANSIT_TURNED], (unsigned)f[CTR_TRANSIT_LAW], (unsigned)f[CTR_TRANSIT_SPRITE],
            (unsigned)f[CTR_TRANSIT_VIEW], (unsigned)f[CTR_TRANSIT_DRAW_LOST],
            (unsigned)(e->transitUnrouted + e->transitGated),
            (unsigned)e->transitUnrouted, (unsigned)e->transitGated, (unsigned)e->transitSped, (unsigned)e->transitFaster,
            (int)runner->frameCount);
}
