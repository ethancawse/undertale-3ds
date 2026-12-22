#define COTTON_SOUL_CONSUMED_BEFORE_EXIT "COTTON_SOUL_CONSUMED_BEFORE_EXIT"

enum CottonFlight { COTTON_NEW, COTTON_PENDING, COTTON_HIT, COTTON_MISS };

typedef struct {
    MadDummyGap gap;
    float top, bottom, right;
} MadDummyView;

static bool madDummyView(Runner* runner, const CtrPlayBattle* battle, MadDummyView* view) {
    const Instance* lip = madDummyOnly(runner, battle->dummy.lip);
    const Instance* floor = madDummyOnly(runner, battle->dummy.cottonFloor);
    if (!lip || !floor || lip->y >= floor->y) return false;
    const float scale = battle->flight.fight->flight->roomPerRow;
    // Both forecasters take this Step's route forward, then re-evaluate from
    // the live pose and new stamp on the next close check.
    const MadDummyGap gap = madDummyGap(runner, &battle->flight, lip->y, floor->y);
    *view = (MadDummyView){gap, gap.top - 240 * scale, gap.bottom + 240 * scale, runner->currentRoom->width};
    return true;
}

static bool madDummyInView(InstanceBBox mask, const MadDummyView* view) {
    return mask.valid && mask.right > 0 && mask.left < view->right &&
           mask.bottom > view->top && mask.top < view->bottom;
}

static bool cottonPreserve(Runner* runner, Instance* shot, const CtrPlayProjectile* projectile,
                           const MadDummyView* view) {
    if (runner->pendingRoom >= 0) return false;
    const InstanceBBox mask = madDummyMissileMask(runner, shot);
    if (!madDummyInView(mask, view)) return false;
    // Reaching the hinge or Top is a lifetime condition, not a damage forecast.
    // Below the hinge, upward stock motion must reach it or leave a side.
    const float vertical = projectile->cottonPulled ? projectile->cottonFieldY : shot->vspeed;
    return mask.top < view->gap.bottom ||
           (projectile->cottonOutsideBox && vertical < 0 && shot->speed > 0 &&
            shot->pathIndex < 0 && shot->gravity == 0 && shot->friction <= 0);
}

static bool cottonDeferCleanup(Runner* runner, CtrPlayBattle* battle, Instance* shot) {
    const CtrPlayProjectile* projectile = projectileFor(battle, shot);
    if (!projectile || !shot->active) return false;
    const VMContext* vm = runner->vmContext;
    if (vm->currentEventType != EVENT_STEP) return false;
    if (vm->currentEventSubtype == STEP_END) {
        if (vm->currentCodeIndex != battle->dummy.cottonEndStep || vm->currentInstance != shot) return false;
    } else if (vm->currentEventSubtype == STEP_NORMAL) {
        const CtrFlightPlan* plan = battle->flight.fight->flight;
        int32_t timer;
        if (vm->currentCodeIndex != plan->close->codeIndex || vm->currentEventObjectIndex != battle->dummy.boss ||
            !runnerGlobal(runner, plan->timerGlobal, &timer) || timer > 0) return false;
    } else {
        return false;
    }
    MadDummyView view;
    return madDummyView(runner, battle, &view) && cottonPreserve(runner, shot, projectile, &view);
}

static bool madDummyCottonEnter(Runner* runner, CtrPlayMadDummy* dummy) {
    static const char sineName[] = "siner";
    static const char stepName[] = "gml_Object_blt_parent_Step_2";
    static const char missingField[] = "the G45 boss motion clock or cotton End Step";
    const DataWin* data = runner->dataWin;
    dummy->cotton = madDummyObject(data, "blt_dummyshot");
    dummy->cottonSpawner = madDummyObject(data, "blt_dummybullet");
    dummy->cottonFloor = madDummyObject(data, "obj_dborder");
    dummy->cottonSoul = madDummyObject(data, "obj_heart");
    if (dummy->cotton < 0 || dummy->cottonSpawner < 0 ||
        dummy->cottonFloor < 0 || dummy->cottonSoul < 0) {
        declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, "the G45 cotton, launcher, lower box border or SOUL");
        return false;
    }
    dummy->siner = madDummyVar(data, sineName, INSTANCE_SELF);
    dummy->cottonEndStep = -1;
    for (uint32_t i = 0; i < data->code.count; ++i) {
        const CodeEntry* entry = &data->code.entries[i];
        if (entry->present && entry->name && strcmp(entry->name, stepName) == 0) {
            dummy->cottonEndStep = (int32_t)i;
            break;
        }
    }
    if (dummy->siner < 0 || dummy->cottonEndStep < 0) {
        declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, missingField);
        return false;
    }
    dummy->cottonReady = true;
    return true;
}

void CtrPlay_countFlightDestruction(Runner* runner, const Instance* shot) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    const CtrPlayProjectile* projectile = projectileFor(battle, shot);
    if (!projectile || !projectile->cottonEligibleInsideBox || projectile->cottonOutsideBox) return;
    const VMContext* vm = runner->vmContext;
    if (shot->objectIndex != battle->dummy.cotton ||
        vm->currentEventType != EVENT_COLLISION || vm->currentInstance != shot || !vm->otherInstance ||
        vm->otherInstance->objectIndex != battle->dummy.cottonSoul) return;
    // The native callback already chose to consume the shot. Preserve its SOUL
    // collision and account for the declined boss delivery exactly once.
    uint32_t count = ++battle->flight.cottonSoulConsumedBeforeExit;
    logInfo("Flight exception EXPECTED: " COTTON_SOUL_CONSUMED_BEFORE_EXIT
            " at frame %d instance %u (encounter count %u)\n",
            (int)runner->frameCount, (unsigned)shot->instanceId, (unsigned)count);
}

static bool cottonTouchesBox(InstanceBBox mask, InstanceBBox box) {
    return mask.right > box.left && mask.left < box.right && mask.bottom > box.top && mask.top < box.bottom;
}

typedef struct {
    int32_t fight, timer;
    double phase, siner;
} MadDummyClock;

static bool madDummyClock(Runner* runner, const CtrPlayBattle* battle, Instance* boss, MadDummyClock* clock) {
    const CtrFlightPlan* plan = battle->flight.fight->flight;
    *clock = (MadDummyClock){.phase = RValue_toReal(Instance_getSelfVar(boss, plan->close->selector))};
    static const char fightName[] = "mnfight";
    if (!runnerGlobal(runner, fightName, &clock->fight) || !runnerGlobal(runner, plan->timerGlobal, &clock->timer))
        return false;
    const double phase = clock->phase;
    const bool missile = phase == 14 || phase == 15 || phase == 16 || phase == 17 || phase == 17.5;
    if (phase != 3 && phase != 5 && !missile) return phase >= 0 && phase < 3;
    clock->siner = RValue_toReal(Instance_getSelfVar(boss, battle->dummy.siner));
    return isfinite(clock->siner);
}

static void madDummyAdvance(MadDummyClock* clock, Instance* boss) {
    if (clock->fight == 2) --clock->timer;
    if (clock->phase == 3) {
        ++clock->siner;
        boss->x = boss->xstart + 90 * sin(clock->siner / 20);
        boss->y -= 2 * sin(clock->siner / 5);
    } else if (clock->phase == 5) {
        const double advance = clock->fight == 2 ? clock->timer / 500.0 - 0.16 : 0;
        clock->siner += clock->fight < 2 ? 0.25 : (advance < 0.02 ? 0 : advance);
        boss->x = boss->xstart + 200 * sin(clock->siner / 4);
        boss->y = boss->ystart + 50 * sin(clock->siner / 2);
    } else if (clock->phase >= 14) {
        clock->siner += 0.2;
        boss->x = boss->xstart + 60 * sin(clock->siner / 2);
        boss->y -= 8 * sin(clock->siner * 2);
    }
}

static bool cottonOutsideRoom(const Runner* runner, InstanceBBox mask, float top) {
    return mask.right < 0 || mask.left > runner->currentRoom->width ||
           mask.bottom < top || mask.top > runner->currentRoom->height;
}

// The speed native friction leaves for this update's move.
static float madDummyFrictionSpeed(const Instance* pose) {
    if (pose->friction == 0.0f || pose->speed == 0) return pose->speed;
    const float speed = pose->speed > 0 ? pose->speed - pose->friction : pose->speed + pose->friction;
    return (pose->speed > 0 && speed < 0) || (pose->speed < 0 && speed > 0) ? 0 : speed;
}

static void madDummyApplyFriction(Instance* pose) {
    if (pose->friction != 0.0f) {
        pose->speed = madDummyFrictionSpeed(pose);
        Instance_computeComponentsFromSpeed(pose);
    }
}

// Cotton uses default, unrotated Draw. The frame rectangles can be asymmetric
// about the pivot; a rotation-safe circle would disable k entirely on Old 2DS.
static bool cottonDrawExtent(const DataWin* dw, const Instance* shot, float y0, float y1, MadDummyGap gap,
                             double* top, double* bottom) {
    if ((uint32_t)shot->spriteIndex >= dw->sprt.count) return false;
    const Sprite* s = &dw->sprt.sprites[shot->spriteIndex];
    if (!s->textureCount || !s->tpagIndices) return false;
    const double scale = shot->imageYscale, origin = s->originY;
    const double a = -origin * scale, b = (s->height - origin) * scale;
    if (fmaxf(y0, y1) + fmax(a, b) <= gap.top || fminf(y0, y1) + fmin(a, b) >= gap.bottom) return false;
    int32_t first = INT32_MAX, last = 0;
    for (uint32_t i = 0; i < s->textureCount; ++i) {
        const int32_t at = s->tpagIndices[i];
        if ((uint32_t)at >= dw->tpag.count) return false;
        const TexturePageItem* frame = &dw->tpag.items[at];
        if (!frame->present || !frame->targetHeight) return false;
        if (frame->targetY < first) first = frame->targetY;
        const int32_t end = frame->targetY + frame->targetHeight;
        if (end > last) last = end;
    }
    const double from = (first - origin) * scale, to = (last - origin) * scale;
    *top = fmin(from, to);
    *bottom = fmax(from, to);
    return true;
}

// Vertical k follows the whole drawn sprite, in either direction. Rising x
// follows the origin's physical seam only. Time in their overlap is spent at k,
// not at native speed; the art can also stay hidden after the origin emerges.
static void cottonGapStep(Runner* runner, const Instance* shot, float x0, float y0, float* x, float* y, MadDummyGap gap) {
    const double dy = (double)*y - y0;
    if (!gap.composed || !(gap.bottom > gap.top) || dy == 0) return;
    double y1 = *y, lo = 0, hi = 0, hidden = 0; // lo and hi are read only when hidden > 0
    if (cottonDrawExtent(runner->dataWin, shot, y0, *y, gap, &lo, &hi)) {
        lo = gap.top - lo;
        hi = gap.bottom - hi;
        hidden = CtrHinge_hiddenTime(y0, dy, madDummyHingeK, lo, hi);
        y1 += dy * (madDummyHingeK - 1) * hidden;
        *y = (float)y1;
    }
    if (dy >= 0 || x0 == *x) return;
    if (y0 <= gap.bottom && y1 >= gap.top) {
        *x = x0;
        return;
    }
    const double entry = fmin(y0, gap.bottom), exit = fmax(y1, gap.top);
    if (entry <= exit) return;
    const double fast = hidden > 0 ? fmax(0, fmin(entry, hi) - fmax(exit, lo)) : 0;
    const double held = (entry - exit - fast * (1 - 1 / madDummyHingeK)) / -dy;
    *x = (float)(x0 + ((double)*x - x0) * (1 - held));
}

// Advance a copy through native friction and motion. Cotton has no normal Step handler.
static bool cottonProjectMotion(Instance* pose) {
    if (pose->pathIndex >= 0 || pose->gravity != 0) return false;
    madDummyApplyFriction(pose);
    pose->x += pose->hspeed;
    pose->y += pose->vspeed;
    return true;
}

enum { COTTON_BOSS_PREFIX = 64 };
// Positions only: two paths share the main thread's 32 KB stack inside the VM's close
// branch. The boss box stays a call; the same step's eligibility test needs that box anyway.
typedef struct {
    float x, y; // The rounded coordinates stored by madDummyAdvance.
} CottonBossSample;

typedef struct {
    unsigned filled;
    bool frozen;
    MadDummyClock end;
    CottonBossSample samples[COTTON_BOSS_PREFIX];
} CottonBossPath;

// Only Phase 5 uses this prefix: the clock changes no other boss fields.
// Each clock has its own samples. Beyond the prefix, resume from its exact
// clock once, then keep advancing this trial's local clock and boss.
static inline void cottonBossAt(CottonBossPath* path, unsigned step, bool release,
                                MadDummyClock* clock, Instance* boss) {
    const unsigned index = path->frozen ? 0 : step;
    CottonBossSample* sample = index < COTTON_BOSS_PREFIX ? &path->samples[index] : nullptr;
    if (index < path->filled) {
        boss->x = sample->x;
        boss->y = sample->y;
        return;
    }
    if (index && index <= COTTON_BOSS_PREFIX) *clock = path->end;
    if (release) clock->fight = step ? 0 : 3;
    madDummyAdvance(clock, boss);
    if (sample) {
        sample->x = boss->x;
        sample->y = boss->y;
        path->end = *clock;
        ++path->filled;
    }
}

// CtrPlay_cottonEligible(runner, pose, boss, 0, 0) for a trial's own projected poses: the same native
// precise test on the same boxes, without copying either pose, a zero unlift, or a second shot box
// lookup (mask is the shot's box from madDummyMissileMask, the lookup eligibility uses).
static inline __attribute__((always_inline)) bool cottonTrialPair(Runner* runner, Instance* pose, Instance* boss,
                                                                  InstanceBBox mask) {
    if (!pose->active || pose->destroyed || !boss->active || boss->destroyed) return false;
    const InstanceBBox target = madDummyMissileMask(runner, boss);
    if (!mask.valid || !target.valid) return false;
#if defined(ENABLE_WAD16)
    return Hitcheck_instancesOverlapPrecise(runner, pose, boss, mask, target);
#else
    return Collision_hitPair(runner, pose, boss, mask, target);
#endif
}

// Cottons accelerate faster after they leave the box so that they hit the dummy faster, throughout the Split fight.
// Outside the box a cotton gains speed this many times as
// fast as its native friction gives, counted from the update it left the box, as the rocket exit speed starts at the
// box (madDummyExitSpeed). Native speed, heading and friction stay as the runner has them, so nothing compounds and
// the stock eligibility model never sees it; the move just runs (cottonExitAccel - 1) x (speed - its speed at exit)
// farther along its own heading. The hinge's x hold and hidden 13/10 vertical law then apply to the longer move, and
// the field's turn grows with the move (madDummyFieldHeading's stretch) so the contact rate stays stock's: hits come
// sooner, not more or fewer. Contact is still only native collision with the drawn shot.
static const double cottonExitAccel = 2.5;

// How many times its native length a move at `speed` runs once the shot left the box at `exitSpeed`.
static inline double cottonExitStretch(float speed, float exitSpeed) {
    const double extra = (cottonExitAccel - 1) * ((double)speed - exitSpeed);
    return extra > 0 && speed > 0 ? 1 + extra / speed : 1;
}

// Carry `pose`, the end of this update's move from (x0, y0) (start mask `start`), on along that move by the exit
// acceleration's extra distance. `exitSpeed` is the shot's speed on the update it left the box. When `target`, the
// boss's mask (valid only above the hinge, where the field turns the shot), comes within reach of the native move
// and the boss's native pair already meets the native end, that end stays: the extra never carries a shot past a
// contact its own move makes. The pair is the one the caller's contact test uses (lean: cottonTrialPair).
static inline void cottonExitMotion(Runner* runner, Instance* pose, float exitSpeed, float x0, float y0,
                                    InstanceBBox start, InstanceBBox target, Instance* boss, bool lean) {
    const double stretch = cottonExitStretch(pose->speed, exitSpeed);
    const double dx = (double)pose->x - x0, dy = (double)pose->y - y0;
    if (!(stretch > 1) || (dx == 0 && dy == 0)) return;
    // The native end's box is its start box moved by (dx, dy), give or take a pixel of rounding.
    if (target.valid && start.valid && start.right + dx + 2 > target.left && start.left + dx - 2 < target.right &&
        start.bottom + dy + 2 > target.top && start.top + dy - 2 < target.bottom &&
        (lean ? cottonTrialPair(runner, pose, boss, madDummyMissileMask(runner, pose))
              : CtrPlay_cottonEligible(runner, pose, boss, 0, 0))) return;
    pose->x = (float)(x0 + stretch * dx);
    pose->y = (float)(y0 + stretch * dy);
}

// Specialize the same motion and collision loop for stock, prefix and lean trials. A lean trial
// (phase-five Close and live Motion audit) tests contact with cottonTrialPair, checks each box
// against the view once and skips boss advances that cannot move the boss: its answer and every
// contact test's inputs are the stock trial's.
static inline __attribute__((always_inline)) bool cottonCanReachImpl(Runner* runner, const Instance* shot,
        const CtrPlayProjectile* projectile, Instance boss, MadDummyClock clock, const MadDummyView* view,
        bool release, CottonBossPath* path, bool lean) {
    Instance pose = *shot;
    if (projectile->cottonPulled) {
        pose.hspeed = pose.speed * projectile->cottonFieldX;
        pose.vspeed = pose.speed * projectile->cottonFieldY;
        pose.direction = atan2(-projectile->cottonFieldY, projectile->cottonFieldX) * 180 / M_PI;
    }
    if (!(pose.vspeed < 0) || !isfinite(pose.speed)) return false;
    // A lean trial is phase five. A nominal clock that adds nothing to siner now never will: fight
    // 2's timer only falls, and fight 3 or later adds zero. The pose comes from siner and the start
    // alone, so every advance after the first rewrites the same x and y. A release trial moves at
    // fight 0 after its first advance.
    const bool still = lean && !release && (clock.fight >= 3 || (clock.fight == 2 && clock.timer <= 1));
    // Phase 5 holds its clock on the close update, then resumes during the menu.
    unsigned step = 0;
    if (path) {
        cottonBossAt(path, step, release, &clock, &boss);
    } else {
        if (release) clock.fight = 3;
        madDummyAdvance(&clock, &boss);
    }
    InstanceBBox mask = madDummyMissileMask(runner, &pose);
    if (lean && !madDummyInView(mask, view)) return false;
    // Only shots outside the box are forecast; one that was in the box takes the exit acceleration on every move.
    const bool exited = projectile->madDummyBoxed;
    while (lean || madDummyInView(mask, view)) {
        const InstanceBBox start = mask;
        const bool field = start.bottom <= view->gap.top;
        const InstanceBBox target = field ? madDummyMissileMask(runner, &boss) : (InstanceBBox){0};
        if (field) {
            const double heading = atan2(pose.vspeed, pose.hspeed);
            const double stretch = exited ? cottonExitStretch(madDummyFrictionSpeed(&pose), projectile->cottonExitSpeed) : 1;
            pose.direction = -madDummyFieldHeading(target, pose.x, pose.y, heading, stretch) * 180 / M_PI;
            // Friction recomputes both components before moving the pose.
            if (pose.friction == 0) Instance_computeComponentsFromSpeed(&pose);
        }
        const float x = pose.x, y = pose.y;
        if (!cottonProjectMotion(&pose) || !(pose.y < y)) break;
        if (exited) cottonExitMotion(runner, &pose, projectile->cottonExitSpeed, x, y, start, target, &boss, lean);
        cottonGapStep(runner, &pose, x, y, &pose.x, &pose.y, view->gap);
        mask = madDummyMissileMask(runner, &pose);
        // The box has left the view. The stock trial's one more boss advance is local and unread.
        if (lean && !madDummyInView(mask, view)) break;
        if (mask.top < view->gap.top && (lean || madDummyInView(mask, view)) &&
            (lean ? cottonTrialPair(runner, &pose, &boss, mask)
                  : CtrPlay_cottonEligible(runner, &pose, &boss, 0, 0))) return true;
        if (path) {
            if (!path->frozen) cottonBossAt(path, ++step, release, &clock, &boss);
        } else if (!still) {
            if (release) clock.fight = 0;
            madDummyAdvance(&clock, &boss);
        }
    }
    return false;
}

static __attribute__((noinline)) bool cottonLeanCanReach(Runner* runner, const Instance* shot,
        const CtrPlayProjectile* projectile, Instance boss, MadDummyClock clock, const MadDummyView* view,
        bool release) {
    return cottonCanReachImpl(runner, shot, projectile, boss, clock, view, release, nullptr, true);
}

static bool cottonCanReach(Runner* runner, const Instance* shot, const CtrPlayProjectile* projectile,
                           Instance boss, MadDummyClock clock, const MadDummyView* view, bool release, bool lean) {
    if (lean) return cottonLeanCanReach(runner, shot, projectile, boss, clock, view, release);
    return cottonCanReachImpl(runner, shot, projectile, boss, clock, view, release, nullptr, false);
}

static __attribute__((noinline)) bool cottonPathCanReach(Runner* runner, const Instance* shot,
        const CtrPlayProjectile* projectile, Instance boss, MadDummyClock clock, const MadDummyView* view,
        bool release, CottonBossPath* path) {
    return cottonCanReachImpl(runner, shot, projectile, boss, clock, view, release, path, false);
}

static const CtrPlayProjectile* cottonLiveOutside(CtrPlayBattle* battle, const Instance* shot) {
    if (!shot->active || shot->destroyed) return nullptr;
    const CtrPlayProjectile* projectile = projectileFor(battle, shot);
    return projectile && projectile->cottonOutsideBox ? projectile : nullptr;
}

// Keep the prefix storage off the stock path. Only the winning birth ID
// survives this query, and only as search order for another live retest.
static __attribute__((noinline)) bool cottonScanPaths(Runner* runner, CtrPlayBattle* battle, Instance** shots,
        ptrdiff_t first, ptrdiff_t count, const Instance* boss, MadDummyClock clock, const MadDummyView* view) {
    CottonBossPath nominal, resumed;
    nominal.filled = resumed.filled = 0;
    // The fight-2 clock at timer <= 1 advances by zero after the first decrement and stays clamped.
    nominal.frozen = clock.fight == 2 && clock.timer <= 1;
    resumed.frozen = false;
    const uint32_t winner = battle->dummy.cottonHoldFrame >= 0 ? battle->dummy.cottonWinner : 0;
    ptrdiff_t hint = -1;
    if (winner) {
        for (ptrdiff_t i = first; i < count; ++i) {
            if (shots[i]->instanceId != winner) continue;
            if (cottonLiveOutside(battle, shots[i])) hint = i;
            break;
        }
    }
    // On a hint miss, visit the remainder in native order, without retrying it.
    for (ptrdiff_t i = hint >= 0 ? first - 1 : first; i < count; ++i) {
        if (i == hint) continue;
        const Instance* shot = shots[i < first ? hint : i];
        const CtrPlayProjectile* projectile = cottonLiveOutside(battle, shot);
        if (!projectile) continue;
        if (cottonPathCanReach(runner, shot, projectile, *boss, clock, view, false, &nominal) ||
            (clock.fight == 2 && cottonPathCanReach(runner, shot, projectile, *boss, clock, view, true, &resumed))) {
            battle->dummy.cottonWinner = shot->instanceId;
            return true;
        }
    }
    battle->dummy.cottonWinner = 0;
    return false;
}

enum CottonForecast { COTTON_CLOSE, COTTON_FINISH, COTTON_MOTION_AUDIT };

static bool madDummyFieldCanReach(Runner* runner, CtrPlayBattle* battle, Instance* boss, enum CottonForecast forecast) {
    Instance** shots = runner->instancesByExactObject[battle->dummy.cotton];
    const ptrdiff_t count = arrlen(shots);
    if (!count) return false;
    MadDummyView view;
    if (!madDummyView(runner, battle, &view)) return false;
    MadDummyClock clock;
    bool clockRead = false, lean = false;
    for (ptrdiff_t i = 0; i < count; ++i) {
        const Instance* shot = shots[i];
        const CtrPlayProjectile* projectile = cottonLiveOutside(battle, shot);
        if (!projectile) continue;
        if (!clockRead) {
            if (!madDummyClock(runner, battle, boss, &clock)) return false;
            if (forecast != COTTON_CLOSE && clock.phase == 5 && clock.fight == 3) clock.fight = 0;
            if (forecast != COTTON_MOTION_AUDIT && battle->flight.hinge == 25 && clock.phase == 5 &&
                (clock.fight == 0 || clock.fight == 2))
                return cottonScanPaths(runner, battle, shots, i, count, boss, clock, &view);
            lean = clock.phase == 5 && forecast != COTTON_FINISH;
            clockRead = true;
        }
        if (cottonCanReach(runner, shot, projectile, *boss, clock, &view, false, lean) ||
            (clock.phase == 5 && clock.fight == 2 &&
             cottonCanReach(runner, shot, projectile, *boss, clock, &view, true, lean))) return true;
    }
    return false;
}

static bool missileCanReach(Runner* runner, Instance shot, const CtrPlayProjectile* projectile,
                            Instance boss, MadDummyClock clock, const MadDummyView* view, InstanceBBox box,
                            int32_t juice, bool bossStepped) {
    const int32_t frame = runner->frameCount;
    const int32_t coast = projectile->madDummyCoastUntil;
    InstanceBBox mask = madDummyMissileMask(runner, &shot);
    if (juice < -60 || !madDummyInView(mask, view)) return false;
    shot.direction = projectile->madDummyExitDirection;
    Instance_computeComponentsFromSpeed(&shot);
    for (int32_t n = 0; juice > -60 || frame + n < coast; ++n) {
        // The preceding live after-motion hook already chose the first vector.
        if (n > 0 && mask.bottom <= view->gap.top && shot.vspeed < 0) {
            const double heading = -shot.direction * M_PI / 180;
            shot.direction = -madDummyFieldHeading(madDummyMissileMask(runner, &boss), shot.x, shot.y, heading, 1) * 180 / M_PI;
            Instance_computeComponentsFromSpeed(&shot);
        }
        if (juice > -60) --juice;
        if (shot.speed > 6) shot.friction = 0;
        if (juice < 60) shot.imageIndex = juice < 0 ? 3 : juice < 30 ? 2 : 1;
        shot.imageAngle = shot.direction;
        const float x = shot.x, y = shot.y;
        if (!cottonProjectMotion(&shot)) return false;
        if (!bossStepped || n > 0) madDummyAdvance(&clock, &boss);
        // Only coasting rockets are forecast, so the live lock (madDummyMissile)
        // admits each of these motions: pass the same flag it would.
        madDummyExitBoost(runner, &shot, box, box.valid && projectile->madDummyBoxed, &boss, x, y, view->gap);
        mask = madDummyMissileMask(runner, &shot);
        if (!madDummyInView(mask, view)) return false;
        if (mask.top < view->gap.top && CtrPlay_cottonEligible(runner, &shot, &boss, 0, 0)) return true;
    }
    return false;
}

static bool madDummyMissileInFlight(Runner* runner, CtrPlayBattle* battle, Instance* boss, bool bossStepped) {
    Instance** shots = runner->instancesByExactObject[battle->dummy.missile];
    if (!arrlen(shots)) return false;
    MadDummyView view;
    MadDummyClock clock;
    if (!madDummyView(runner, battle, &view) || !madDummyClock(runner, battle, boss, &clock)) return false;
    const InstanceBBox box = madDummyBoxFaces(runner, madDummyOnly(runner, battle->dummy.lip),
        madDummyOnly(runner, battle->dummy.cottonFloor), madDummyOnly(runner, battle->dummy.left),
        madDummyOnly(runner, battle->dummy.right));
    for (ptrdiff_t i = 0; i < arrlen(shots); ++i) {
        Instance* shot = shots[i];
        if (!shot->active || shot->destroyed) continue;
        const CtrPlayProjectile* projectile = projectileFor(battle, shot);
        if (!projectile || RValue_toReal(Instance_getSelfVar(shot, battle->dummy.destroy)) != 0) continue;
        // A rocket the exit boost has moved keeps the turn open until it hits,
        // explodes or leaves the view, so the close never cuts a displaced flight.
        if (projectile->madDummyDisplaced && madDummyInView(madDummyMissileMask(runner, shot), &view)) return true;
        if (!projectile->madDummyCoastUntil) continue;
        const int32_t juice = (int32_t)RValue_toReal(Instance_getSelfVar(shot, battle->dummy.juice));
        if (missileCanReach(runner, *shot, projectile, *boss, clock, &view, box, juice, bossStepped)) return true;
    }
    return false;
}

static __attribute__((noinline)) bool madDummyCottonInFlight(CtrPlayBattle* battle, Instance** shots) {
    for (ptrdiff_t i = 0; i < arrlen(shots); ++i) {
        const Instance* shot = shots[i];
        if (!shot->active || shot->destroyed) continue;
        const CtrPlayProjectile* projectile = projectileFor(battle, shot);
        if (projectile && projectile->cottonFlight == COTTON_HIT) return true;
    }
    return false;
}

static bool madDummyFinalSpeech(Runner* runner, CtrPlayBattle* battle, Instance* boss) {
    // The finale also lets stock-eligible cotton drain before speech.
    bool hold = madDummyCottonInFlight(battle, runner->instancesByExactObject[battle->dummy.cotton]) ||
                madDummyMissileInFlight(runner, battle, boss, true);
    if (hold && !battle->dummy.finalSpeechHeld) {
        // Stop both firing and re-arming the launchers during the hold.
        Instance** launchers = runner->instancesByExactObject[battle->dummy.cottonSpawner];
        for (ptrdiff_t i = 0; i < arrlen(launchers); ++i) {
            Instance* launcher = launchers[i];
            launcher->alarm[4] = -1;
            launcher->alarm[7] = -1;
            launcher->activeAlarmMask &= ~((1u << 4) | (1u << 7));
        }
        static const char held[] = "G45 final speech hold at %d\n";
        logInfo(held, (int)runner->frameCount);
    }
    if (battle->dummy.finalSpeechHeld) {
        // Keep the normal turn close from taking over during this hold.
        const CtrFlightPlan* plan = battle->flight.fight->flight;
        RValue* timer = varOf(runner, runner->vmContext->globalScopeInstance, plan->timerGlobal);
        if (timer && timer->type == RVALUE_REAL) timer->real = 29;
        if (timer && timer->type == RVALUE_INT32) timer->int32 = 29;
        static const char released[] = "G45 final speech released at %d\n";
        if (!hold) logInfo(released, (int)runner->frameCount);
    }
    battle->dummy.finalSpeechHeld = hold;
    return hold;
}

static bool madDummyCottonClosingCandidates(Runner* runner, CtrPlayBattle* battle, Instance** shots, const Instance* boss) {
    if (runner->physics) return false;
    Instance target = *boss;
    if (!cottonProjectMotion(&target)) return false;
    const CtrFlightEncounter* e = &battle->flight;
    bool late = false;
    for (ptrdiff_t i = 0; i < arrlen(shots); ++i) {
        Instance* shot = shots[i];
        if (!shot->active || shot->destroyed) continue;
        CtrPlayProjectile* projectile = projectileFor(battle, shot);
        if (!projectile || (projectile->cottonFlight != COTTON_NEW && projectile->cottonFlight != COTTON_PENDING)) continue;
        Instance pose = *shot;
        if (projectile->cottonFlight == COTTON_PENDING) {
            pose.x = projectile->cottonStockX;
            pose.y = projectile->cottonStockY;
        }
        projectile->cottonCloseCandidate = cottonProjectMotion(&pose) &&
            !cottonOutsideRoom(runner, madDummyMissileMask(runner, &pose), 0) &&
            CtrPlay_cottonEligible(runner, &pose, &target, e->fight->flight->dx, e->roomTop);
        late |= projectile->cottonCloseCandidate;
    }
    return late;
}

static bool madDummyCottonStillCanReach(Runner* runner, CtrPlayBattle* battle) {
    Instance* boss = madDummyOnly(runner, battle->dummy.boss);
    return boss && madDummyFieldCanReach(runner, battle, boss, COTTON_FINISH);
}

void CtrPlay_madDummyCottonFinishStep(Runner* runner) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle || !battle->dummy.cottonTurn || battle->dummy.cottonHoldFrame < 0) return;
    if (madDummyCottonStillCanReach(runner, battle)) return;
    // A late hit can advance phase and bypass the next close predicate.
    // The box hold does not own the remaining projectiles' lifetime.
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
    int end = runner->frameCount + 1;
    logInfo("G45 cotton close attack %.0f hinge %d start %d end %d extra %d\n",
            battle->dummy.cottonAttack, (int)battle->flight.hinge, (int)battle->dummy.cottonHoldFrame,
            end, (int)(end - battle->dummy.cottonHoldFrame));
#endif
    battle->dummy.cottonHoldFrame = -1;
    battle->dummy.cottonWinner = 0;
}

static void madDummyCottonBeginHold(Runner* runner, CtrPlayBattle* battle) {
    if (battle->dummy.cottonHoldFrame >= 0) return;
    battle->dummy.cottonHoldFrame = runner->frameCount;
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
    logInfo("G45 cotton hold attack %.0f hinge %d start %d\n",
            battle->dummy.cottonAttack, (int)battle->flight.hinge, (int)runner->frameCount);
#endif
    // Stop births at the close. An existing shot can survive even if it
    // cannot hit the boss; a miss must not disappear in transit.
    Instance** spawners = runner->instancesByExactObject[battle->dummy.cottonSpawner];
    for (ptrdiff_t i = 0; i < arrlen(spawners); ++i) {
        Instance* spawner = spawners[i];
        if (spawner->active && !spawner->destroyed) Runner_destroyInstance(runner, spawner, true);
    }
    Instance** shots = runner->instancesByExactObject[battle->dummy.cotton];
    MadDummyView view;
    const bool haveView = madDummyView(runner, battle, &view);
    for (ptrdiff_t i = 0; i < arrlen(shots); ++i) {
        Instance* shot = shots[i];
        if (!shot->active || shot->destroyed) continue;
        const CtrPlayProjectile* projectile = projectileFor(battle, shot);
        if (projectile && projectile->cottonFlight != COTTON_HIT && !projectile->cottonCloseCandidate &&
            (!haveView || !cottonPreserve(runner, shot, projectile, &view)))
            Runner_destroyInstance(runner, shot, true);
    }
}

static bool madDummyCottonHold(Runner* runner, CtrPlayBattle* battle, Instance* boss) {
    Instance** shots = runner->instancesByExactObject[battle->dummy.cotton];
    // The native close publishes phase 3 during normal Step. Forecast its
    // final motion before that write. Confirm each forecast on the live pass.
    bool candidate = false;
    if (battle->dummy.cottonHoldFrame < 0) {
        // The generator resets the hold stamp; Finish cannot run before Close.
        // Clear here even if a last-stock-update candidate bypasses the forecast.
        if (battle->flight.hinge == 25) battle->dummy.cottonWinner = 0;
        candidate = madDummyCottonClosingCandidates(runner, battle, shots, boss);
    }
    if (candidate || madDummyFieldCanReach(runner, battle, boss, COTTON_CLOSE)) {
        madDummyCottonBeginHold(runner, battle);
        return true;
    }
    battle->dummy.cottonClosing = true;
    return false;
}

// Preserve stock speed before native collision and Draw. The hinge line
// bounds the field even when the space between screens is zero.
static inline bool cottonFieldMotion(Instance* shot, CtrPlayProjectile* projectile, InstanceBBox start,
                                     InstanceBBox target, float gapTop, double stretch, float* x, float* y) {
    if (!start.valid || !target.valid || shot->vspeed >= 0 || shot->speed <= 0 || start.bottom > gapTop) return false;
    const double heading = projectile->cottonPulled ? atan2(projectile->cottonFieldY, projectile->cottonFieldX)
                                                     : atan2(shot->vspeed, shot->hspeed);
    const double turned = madDummyFieldHeading(target, shot->xprevious, shot->yprevious, heading, stretch);
    if (!projectile->cottonPulled && turned == heading) return false;
    projectile->cottonFieldX = cos(turned);
    projectile->cottonFieldY = sin(turned);
    projectile->cottonPulled = true;
    *x = shot->xprevious + projectile->cottonFieldX * shot->speed;
    *y = shot->yprevious + projectile->cottonFieldY * shot->speed;
    return turned != heading;
}

static __attribute__((noinline)) void madDummyCotton(Runner* runner, CtrPlayBattle* battle) {
    static const char firstPull[] = "G45 field point 11 first cotton pull: frame %d instance %u hinge %d\n";
    static const char lateArrival[] = "displayed cotton could hit after the field close";
    const bool closing = battle->dummy.cottonClosing;
    battle->dummy.cottonClosing = false;
    if (closing) battle->dummy.cottonTurn = false;
    if (runner->pendingRoom >= 0) return;
    Instance** shots = runner->instancesByExactObject[battle->dummy.cotton];
    if (!arrlen(shots)) return;
    Instance* boss = madDummyOnly(runner, battle->dummy.boss);
    const Instance* top = madDummyOnly(runner, battle->dummy.lip);
    const Instance* left = madDummyOnly(runner, battle->dummy.left);
    const Instance* right = madDummyOnly(runner, battle->dummy.right);
    const Instance* floor = madDummyOnly(runner, battle->dummy.cottonFloor);
    bool ready = boss && top && left && right && floor && left->x < right->x && top->y < floor->y;
    if (!ready && !battle->dummy.cottonBoxRefused)
        refuseFlightRule(runner, "cotton flight requires the boss and four live box borders");
    battle->dummy.cottonBoxRefused = !ready;
    if (!ready) return;
    InstanceBBox box = {.left=left->x, .right=right->x, .top=top->y, .bottom=floor->y, .valid=true};
    InstanceBBox bossMask = madDummyMissileMask(runner, boss);
    const CtrFlightEncounter* e = &battle->flight;
    const MadDummyGap gap = madDummyGap(runner, e, top->y, floor->y);
    for (ptrdiff_t i = 0; i < arrlen(shots); ++i) {
        Instance* shot = shots[i];
        if (!shot->active || shot->destroyed) continue;
        CtrPlayProjectile* projectile = projectileFor(battle, shot);
        if (!projectile) continue;
        Instance pose = *shot;
        if (projectile->cottonFlight == COTTON_NEW) {
            projectile->cottonStockX = shot->x;
            projectile->cottonStockY = shot->y;
            projectile->cottonFlight = COTTON_PENDING;
        } else if (projectile->cottonFlight == COTTON_PENDING) {
            // The runner still computes stock speed, heading and components.
            // Its motion pass already applied this update's float friction.
            projectile->cottonStockX += shot->hspeed;
            projectile->cottonStockY += shot->vspeed;
        }
        if (projectile->cottonFlight == COTTON_PENDING) {
            pose.x = projectile->cottonStockX;
            pose.y = projectile->cottonStockY;
            InstanceBBox stockMask = madDummyMissileMask(runner, &pose);
            if (cottonOutsideRoom(runner, stockMask, 0)) {
                projectile->cottonFlight = COTTON_MISS;
            } else if (CtrPlay_cottonEligible(runner, &pose, boss, e->fight->flight->dx, e->roomTop)) {
                projectile->cottonFlight = COTTON_HIT;
                projectile->cottonEligibleInsideBox = cottonTouchesBox(stockMask, box);
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
                logInfo("G45 cotton eligible at %d instance %u inside %d\n",
                        (int)runner->frameCount, (unsigned)shot->instanceId, projectile->cottonEligibleInsideBox);
#endif
            }
        }
        if (projectile->cottonCloseCandidate) {
            projectile->cottonCloseCandidate = false;
            if (projectile->cottonFlight != COTTON_HIT) {
                refuseFlightRule(runner, "last-update cotton forecast differs from live motion");
            }
        }
        pose.x = shot->x;
        pose.y = shot->y;
        InstanceBBox start = {0};
        if (projectile->cottonOutsideBox) {
            pose.x = shot->xprevious;
            pose.y = shot->yprevious;
            start = madDummyMissileMask(runner, &pose);
            pose.x = shot->x;
            pose.y = shot->y;
            if (!cottonTouchesBox(start, box)) {
                const double stretch = projectile->madDummyBoxed ? cottonExitStretch(shot->speed, projectile->cottonExitSpeed) : 1;
                if (cottonFieldMotion(shot, projectile, start, bossMask, gap.top, stretch, &pose.x, &pose.y) &&
                    !battle->dummy.cottonPullReported) {
                    battle->dummy.cottonPullReported = true;
                    logInfo(firstPull,
                            (int)runner->frameCount, (unsigned)shot->instanceId, (int)e->hinge);
                }
                if (projectile->madDummyBoxed)
                    cottonExitMotion(runner, &pose, projectile->cottonExitSpeed, shot->xprevious, shot->yprevious, start,
                                     start.bottom <= gap.top ? bossMask : (InstanceBBox){0}, boss, false);
            }
        }
        cottonGapStep(runner, shot, shot->xprevious, shot->yprevious, &pose.x, &pose.y, gap);
        InstanceBBox actual = madDummyMissileMask(runner, &pose);
        if (pose.x != shot->x || pose.y != shot->y) {
            shot->x = pose.x;
            shot->y = pose.y;
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, shot);
        }
        const bool outside = actual.valid && !cottonTouchesBox(actual, box);
        // A shot born outside takes no exit acceleration until it has been in the box. Each exit restarts the count
        // from that update's speed, so nothing earlier is caught up.
        if (actual.valid && !outside) projectile->madDummyBoxed = true;
        else if (outside && !projectile->cottonOutsideBox && projectile->madDummyBoxed)
            projectile->cottonExitSpeed = shot->speed;
        projectile->cottonOutsideBox = outside;
    }
    if (closing && madDummyFieldCanReach(runner, battle, boss, COTTON_MOTION_AUDIT))
        refuseFlightRule(runner, lateArrival);
}
