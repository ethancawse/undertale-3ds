// G45 uses the shared room-entry latch. The controller has already created the
// actor and drawer when the renderer first admits the scene.
static int32_t madDummyObject(const DataWin* data, const char* name) {
    for (uint32_t i = 0; i < data->objt.count; i++) {
        const char* object = data->objt.objects[i].name;
        if (object && strcmp(name, object) == 0) return (int32_t)i;
    }
    return -1;
}

static int32_t madDummyVar(const DataWin* data, const char* name, int32_t scope) {
    for (uint32_t i = 0; i < data->vari.variableCount; ++i) {
        const Variable* v = &data->vari.variables[i];
        if (v->instanceType == scope && v->varID >= 0 && v->name && strcmp(name, v->name) == 0) return v->varID;
    }
    return -1;
}

static bool madDummyEnter(Runner* runner, CtrPlayMadDummy* dummy) {
    const DataWin* data = runner->dataWin;
    dummy->boss = madDummyObject(data, CtrPlay_madDummyNames.boss);
    dummy->missile = madDummyObject(data, CtrPlay_madDummyNames.missile);
    dummy->lip = madDummyObject(data, CtrPlay_madDummyNames.lip);
    dummy->left = madDummyObject(data, CtrPlay_madDummyNames.left);
    dummy->right = madDummyObject(data, CtrPlay_madDummyNames.right);
    dummy->juice = madDummyVar(data, "juice", INSTANCE_SELF);
    dummy->destroy = madDummyVar(data, "destroy", INSTANCE_SELF);
    if (dummy->boss < 0 || dummy->missile < 0 || dummy->lip < 0 ||
        dummy->left < 0 || dummy->right < 0) {
        declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, "the G45 actor, missile or box border");
        return false;
    }
    if (dummy->juice < 0 || dummy->destroy < 0) {
        declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, "the G45 missile fuse or explosion variable");
        return false;
    }
    dummy->selected = true;
    return true;
}

static Instance* madDummyOnly(Runner* runner, int32_t object) {
    Instance** list = runner->instancesByExactObject[object];
    return arrlen(list) == 1 && list[0]->active && !list[0]->destroyed ? list[0] : nullptr;
}

// Rocket exit speed: a rocket moves this many times as
// far per update once its mask has left the box and its direction is locked.
// The factor is 1.5.
static const double madDummyExitSpeed = 1.5;

// Longest straight chord between the lip and the expanded room edge. Sixteen
// pixels allow both endpoint masks (a rotated missile fits within 7). Allow
// 51 updates to accelerate from birth before crediting any speed above one.
// Budget stock motion: the boost is not guaranteed on every update.
static int32_t madDummyCoastFrames(Runner* runner, float roomTop, float lip) {
    double width = runner->currentRoom->width + 16.0;
    double height = lip - roomTop + 16.0;
    return 51 + (int32_t)ceil((hypot(width, height) - 51) / 6.0) + 1;
}

#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
int32_t CtrPlay_madDummyHpSlot(Runner* runner, const Instance* actor) {
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    if (!fight || fight->group != 45 ||
        strcmp(runner->dataWin->objt.objects[actor->objectIndex].name, CtrPlay_madDummyNames.boss) != 0) return -1;
    return madDummyVar(runner->dataWin, "hp", INSTANCE_SELF);
}
#endif

// The Old build routes runner.c's pre-existing collision callers in assembly.
// This additional caller needs the same PC mask at both ends of the move.
static inline InstanceBBox madDummyMissileMask(Runner* runner, Instance* missile) {
#if defined(ENABLE_WAD16)
    return Hitcheck_collisionBBox(runner, missile);
#else
    return Collision_hitBBox(runner, missile);
#endif
}

// Exit timing uses continuous support of the transformed collision rectangle.
// Dispatch still uses its native (possibly rounded and precise) hit tests.
static InstanceBBox madDummyMotionBounds(Runner* runner, Instance* inst) {
    Sprite* sprite = Collision_getSprite(runner->dataWin, inst);
    if (!sprite) return (InstanceBBox){0};
    const InstanceOBB b = Collision_instanceOBB(sprite, inst);
    const double xl = b.cs * (b.cs >= 0 ? b.lx0 : b.lx1), xr = b.cs * (b.cs >= 0 ? b.lx1 : b.lx0);
    const double xy0 = b.sn * (b.sn >= 0 ? b.ly0 : b.ly1), xy1 = b.sn * (b.sn >= 0 ? b.ly1 : b.ly0);
    const double yt = b.cs * (b.cs >= 0 ? b.ly0 : b.ly1), yb = b.cs * (b.cs >= 0 ? b.ly1 : b.ly0);
    const double yx0 = -b.sn * (b.sn >= 0 ? b.lx1 : b.lx0), yx1 = -b.sn * (b.sn >= 0 ? b.lx0 : b.lx1);
    return (InstanceBBox){.left=b.x + xl + xy0, .right=b.x + xr + xy1,
                          .top=b.y + yt + yx0, .bottom=b.y + yb + yx1, .valid=true};
}

typedef struct {
    float top, bottom;
    bool composed;
} MadDummyGap;

static MadDummyGap madDummyGap(const Runner* runner, const CtrFlightEncounter* flight, float lip, float floor) {
    // G45's stream uses the layer's box_lift. Keep the nominal edges for field
    // steering and lifetime when the same latched play takes the unwrapped route.
    const float scale = flight->fight->flight->roomPerRow;
    float lift = (lip + floor) / (2 * scale) - 118.75f;
    lift = fminf(120, fmaxf(0, floorf(lift + 0.5f)));
    const float bottom = lift * scale;
    return (MadDummyGap){bottom - flight->hinge * scale, bottom, flight->transitRoute == runner->frameCount + 1};
}

// For every projectile crossing the hinge, in both directions (vertical motion
// only): while the whole drawn image is inside the physical gap
// between the screens, vertical motion runs this many times as fast. The rocket
// turns, so use the shared transit's rotation-safe extent; its Draw adds a smaller overlay.
static const double madDummyHingeK = 13.0 / 10;
static bool hingeTransitExtent(const DataWin* dw, const Instance* inst, double* top, double* bottom);

// How much farther than y0 + dy a Step that moved the origin by dy ends when its
// wholly hidden time runs madDummyHingeK as fast (play/hinge_transit.h). 0 when
// the sweep cannot reach the gap's inside or the image is unknown.
static double madDummyHiddenLead(Runner* runner, const Instance* inst, double y0, double dy, MadDummyGap gap) {
    const double y1 = y0 + dy;
    if (!gap.composed || !(gap.bottom > gap.top) || dy == 0 ||
        (dy > 0 ? y1 <= gap.top || y0 >= gap.bottom : y1 >= gap.bottom || y0 <= gap.top)) return 0;
    double top, bottom;
    if (!hingeTransitExtent(runner->dataWin, inst, &top, &bottom)) return 0;
    return CtrHinge_stepY(y0, dy, top, bottom, gap.top, gap.bottom, madDummyHingeK, CTR_HINGE_DOWN | CTR_HINGE_UP) - y1;
}

// Played point 11: 2.4 degrees per update within 72 room pixels, a smooth
// falloff to zero at 260, with no reversal or pull toward a passed target.
// `stretch` is this move's length over its native length (cotton's exit
// acceleration). The turn grows with its square root: on the moving-boss
// census that keeps the contact rate within ~2% of stock (a full stretch
// added ~14%, none lost ~9%).
static double madDummyFieldHeading(InstanceBBox target, float x, float y, double heading, double stretch) {
    if (!target.valid) return heading;
    const double dy = (target.top + target.bottom) * 0.5 - y;
    if (dy >= 0) return heading;
    const double dx = (target.left + target.right) * 0.5 - x;
    const double distance = hypot(dx, dy);
    if (distance >= 260) return heading;
    const double error = remainder(atan2(dy, dx) - heading, 2 * M_PI);
    if (fabs(error) >= M_PI / 2) return heading;
    const double t = fmin(1, (260 - distance) / (260 - 72));
    const double limit = (2.4 * M_PI / 180) * t * t * (3 - 2 * t) * sqrt(stretch);
    return heading + copysign(fmin(fabs(error), limit), error);
}

// The faces of `box` a mask is wholly beyond (bits: left, right, top, bottom); 0 while it touches.
static unsigned madDummyClearFaces(InstanceBBox m, InstanceBBox box) {
    return (unsigned)(m.right <= box.left) | (unsigned)(m.left >= box.right) << 1 |
           (unsigned)(m.bottom <= box.top) << 2 | (unsigned)(m.top >= box.bottom) << 3;
}

// The share of this update's motion (dx, dy) made after the mask `end` last left
// `box`: 0 while it touches the box. Each side it is clear of was left at most
// clear/away of the update ago, or it was clear all update.
static double madDummyExteriorShare(InstanceBBox end, InstanceBBox box, double dx, double dy) {
    const double clear[4] = {box.left - end.right, end.left - box.right, box.top - end.bottom, end.top - box.bottom};
    const double away[4] = {-dx, dx, -dy, dy};
    double share = 0;
    for (int i = 0; i < 4 && share < 1; ++i)
        if (clear[i] >= 0) share = away[i] > clear[i] ? fmax(share, clear[i] / away[i]) : 1;
    return share;
}

// The battle box's outer faces, from the four borders' own masks (a border's
// origin is its top-left, so the right and lower anchors are inner faces).
static InstanceBBox madDummyBoxFaces(Runner* runner, Instance* lip, Instance* floor, Instance* left, Instance* right) {
    if (!lip || !floor || !left || !right || lip->y >= floor->y || left->x >= right->x) return (InstanceBBox){0};
    const InstanceBBox t = madDummyMotionBounds(runner, lip), b = madDummyMotionBounds(runner, floor);
    const InstanceBBox l = madDummyMotionBounds(runner, left), r = madDummyMotionBounds(runner, right);
    return (InstanceBBox){.left=l.left, .right=r.right, .top=t.top, .bottom=b.bottom,
                          .valid=t.valid && b.valid && l.valid && r.valid && l.left < r.right && t.top < b.bottom};
}

// The rocket's exit speed. A locked exterior move whose madDummyExitSpeed end
// misses the boss ends here instead when this end's native pair meets it
// (the 1.5 end could step past a contact the 1.25 end made).
static const double madDummyContactSpeed = 1.25;

// Where a rocket's native end (x0, y0 before the motion pass, dx, dy its motion)
// goes when the exterior share `rest` runs `speed` times as fast and the wholly
// hidden time after exit then runs madDummyHingeK as fast vertically.
static void madDummyBoostEnd(Runner* runner, const Instance* missile, double speed, double rest,
                             double dx, double dy, float y0, MadDummyGap gap, float* x, float* y) {
    const double exitY = (double)y0 + (1 - rest) * dy;
    const double lead = madDummyHiddenLead(runner, missile, exitY, speed * rest * dy, gap);
    *x = (float)(missile->x + (speed - 1) * rest * dx);
    *y = (float)(missile->y + (speed - 1) * rest * dy + lead);
}

// Whether a move from the native end (extent `end`) to (x, y) keeps both ends beyond
// one common outer face of `box`; then so does the whole move (the box is convex
// and the extent translates with the pose).
static bool madDummyKeepsFace(const Instance* missile, InstanceBBox end, InstanceBBox box, float x, float y) {
    const double extraX = (double)x - missile->x, extraY = (double)y - missile->y;
    const InstanceBBox moved = {.left=end.left + extraX, .right=end.right + extraX,
                                .top=end.top + extraY, .bottom=end.bottom + extraY};
    return (madDummyClearFaces(moved, box) & madDummyClearFaces(end, box)) != 0;
}

// Whether the boss's hit box comes within a pixel of the native end's extent swept
// to (x, y). Both boosted ends lie in that sweep (the shorter one moves less on each
// axis, the same way), so a boss beyond it meets neither and needs no pair test.
static bool madDummySweepNears(Runner* runner, const Instance* missile, InstanceBBox end, float x, float y,
                               Instance* boss) {
    const InstanceBBox target = madDummyMissileMask(runner, boss);
    const double extraX = (double)x - missile->x, extraY = (double)y - missile->y;
    return target.valid && fmax(end.right, end.right + extraX) + 1 > target.left &&
           fmin(end.left, end.left + extraX) - 1 < target.right &&
           fmax(end.bottom, end.bottom + extraY) + 1 > target.top &&
           fmin(end.top, end.top + extraY) - 1 < target.bottom;
}

// The boss's native pair with the rocket at (x, y), the dispatch test.
static bool madDummyPairAt(Runner* runner, Instance* missile, Instance* boss, float x, float y) {
    const float nativeX = missile->x, nativeY = missile->y;
    missile->x = x;
    missile->y = y;
    const bool pair = CtrPlay_cottonEligible(runner, missile, boss, 0, 0);
    missile->x = nativeX;
    missile->y = nativeY;
    return pair;
}

// After the motion pass (x0, y0 before it), carry a rocket on. One the exit speed
// applies to (`boost`: it has been in a valid `box` and this motion's direction was
// locked) moves madDummyExitSpeed times its own motion for the share of this update
// made outside the box. Then the wholly hidden time of the motion after exit (all
// of it without `boost`) runs madDummyHingeK as fast vertically, so both stack only
// there (1.95). A rocket touching the box is never wholly hidden (the box lies below
// the gap), so the pre-exit share gets neither. Speed, heading, fuse and Step are
// untouched, so nothing compounds. Keep the native end when the boss's native pair
// already meets it there. Otherwise, of the exit-boosted end and the shorter
// madDummyContactSpeed end (same exterior share and hidden law), each counts only
// when the move to it keeps both ends beyond one common outer face (legal): the
// legal full end whose native pair meets the boss, else the legal shorter end whose
// pair meets it, else the legal full end, else the native end. Heading and velocity
// are untouched, so this is never a new pull toward the boss, only the shorter end
// T34 itself would have reached. In-box motion is untouched, and native collision
// dispatch is still the only writer of damage. An empty or uncomposed gap gives no k.
static bool madDummyExitBoost(Runner* runner, Instance* missile, InstanceBBox box, bool boost, Instance* boss,
                              float x0, float y0, MadDummyGap gap) {
    const double dx = (double)missile->x - x0, dy = (double)missile->y - y0;
    if (dx == 0 && dy == 0) return false;
    InstanceBBox end = {0};
    double rest = 1, speed = 1; // the share of the update after exit, and its speed
    if (boost) {
        end = madDummyMotionBounds(runner, missile);
        if (!end.valid) return false;
        rest = madDummyExteriorShare(end, box, dx, dy);
        if (!(rest > 0)) return false;
        speed = madDummyExitSpeed;
    }
    float x, y;
    madDummyBoostEnd(runner, missile, speed, rest, dx, dy, y0, gap, &x, &y);
    if ((x == missile->x && y == missile->y) || (boss && CtrPlay_cottonEligible(runner, missile, boss, 0, 0)))
        return false;
    if (boost) {
        const bool legal = madDummyKeepsFace(missile, end, box, x, y);
        // The shorter end moves less than the full one on each axis, the same way (k
        // grows with the move), so a boss beyond a pixel of the full sweep meets neither.
        if (boss && madDummySweepNears(runner, missile, end, x, y, boss) &&
            !(legal && madDummyPairAt(runner, missile, boss, x, y))) {
            float shortX, shortY;
            madDummyBoostEnd(runner, missile, madDummyContactSpeed, rest, dx, dy, y0, gap, &shortX, &shortY);
            if (madDummyKeepsFace(missile, end, box, shortX, shortY) &&
                madDummyPairAt(runner, missile, boss, shortX, shortY)) {
                missile->x = shortX;
                missile->y = shortY;
                return true;
            }
        }
        if (!legal) return false;
    }
    missile->x = x;
    missile->y = y;
    return true;
}

static bool madDummyMissileCrossingGap(Runner* runner, Instance* missile, MadDummyGap gap) {
    if (!(gap.bottom > gap.top) || missile->vspeed == 0) return false;
    const InstanceBBox mask = madDummyMissileMask(runner, missile);
    return mask.valid && mask.top + fminf(0, missile->vspeed) < gap.bottom &&
           mask.bottom + fmaxf(0, missile->vspeed) > gap.top;
}

static void madDummyMissile(Runner* runner, CtrPlayBattle* battle, enum MadDummyMissilePhase phase) {
    Instance** missiles = runner->instancesByExactObject[battle->dummy.missile];
    if (!arrlen(missiles)) return;
    Instance* border = madDummyOnly(runner, battle->dummy.lip);
    Instance* floor = madDummyOnly(runner, battle->dummy.cottonFloor);
    Instance* left = madDummyOnly(runner, battle->dummy.left);
    Instance* right = madDummyOnly(runner, battle->dummy.right);
    const bool boxReady = border && left && right && left->x < right->x;
    const bool gapReady = border && floor && border->y < floor->y;
    const bool checkMasks = phase != G45_BEFORE_STEP || battle->dummy.borderRefused;
    const InstanceBBox box = checkMasks && boxReady && gapReady ?
        madDummyBoxFaces(runner, border, floor, left, right) : (InstanceBBox){0};
    if (checkMasks || !boxReady || !gapReady) {
        if (!box.valid && !battle->dummy.borderRefused)
            refuseFlightRule(runner, "missile flight requires one live upper, lower, left and right box border with a mask");
        battle->dummy.borderRefused = !box.valid;
    }
    Instance* fieldBoss = phase == G45_AFTER_MOTION && gapReady ? madDummyOnly(runner, battle->dummy.boss) : nullptr;
    const MadDummyGap gap = gapReady ? madDummyGap(runner, &battle->flight, border->y, floor->y) : (MadDummyGap){0};
    for (ptrdiff_t i = 0; i < arrlen(missiles); ++i) {
        Instance* m = missiles[i];
        if (!m->active || m->destroyed) continue;
        CtrPlayProjectile* projectile = projectileFor(battle, m);
        if (!projectile) continue;
        if (RValue_toReal(Instance_getSelfVar(m, battle->dummy.destroy)) != 0) continue;
        if (phase == G45_BEFORE_STEP) {
            // Defer only fuse expiry during the crossing, including for a
            // missile whose lip crossing was outside the coast columns.
            if (RValue_toReal(Instance_getSelfVar(m, battle->dummy.juice)) == -60 &&
                (runner->frameCount < projectile->madDummyCoastUntil ||
                 madDummyMissileCrossingGap(runner, m, gap)))
                Instance_setSelfVar(m, battle->dummy.juice, RValue_makeReal(-59));
        } else if (projectile->madDummyCoastUntil) {
            if (phase == G45_BEFORE_MOTION) {
                // PC's Step has updated acceleration, fuel and appearance.
                // A turn it requested can no longer change the flight vector.
                if (m->direction != projectile->madDummyExitDirection) {
                    m->direction = projectile->madDummyExitDirection;
                    Instance_computeComponentsFromSpeed(m);
                }
                m->imageAngle = projectile->madDummyExitDirection;
            }
        } else if (phase == G45_BEFORE_MOTION) {
            InstanceBBox mask = madDummyMissileMask(runner, m);
            projectile->madDummyAtLip = boxReady && mask.valid && mask.bottom > border->y;
        } else if (phase == G45_AFTER_MOTION && projectile->madDummyAtLip && m->y < m->yprevious &&
                   boxReady && m->x >= left->x && m->x <= right->x) {
            InstanceBBox mask = madDummyMissileMask(runner, m);
            if (mask.valid && mask.bottom <= border->y) {
                projectile->madDummyCoastUntil = runner->frameCount + madDummyCoastFrames(runner, battle->flight.roomTop, border->y) + 1;
                projectile->madDummyExitDirection = m->direction;
                m->imageAngle = m->direction;
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
                logInfo("G45 missile %u cleared lip at %d: %.2f %.2f heading %.2f, coast until %d\n",
                    (unsigned)m->instanceId, (int)runner->frameCount, (double)m->x, (double)m->y,
                    (double)m->direction, (int)projectile->madDummyCoastUntil);
#endif
            }
        }
        if (phase == G45_BEFORE_MOTION) {
            if (box.valid && !projectile->madDummyBoxed) {
                const InstanceBBox start = madDummyMotionBounds(runner, m);
                projectile->madDummyBoxed = start.valid && !madDummyClearFaces(start, box);
            }
            projectile->transitX0 = m->x;
            projectile->transitY0 = m->y;
        }
        // Only motion on a locked heading takes the exit speed.
        // PC's Step turns toward the SOUL only while juice > 0, then counts it down,
        // so juice <= 0 here means this motion is on its final heading (the 1 -> 0
        // Step's included). The coast locks too: a lip latch above, made from this
        // motion's own heading, covers this exterior share. A Top latch below comes
        // after this call, so its first locked motion is the next one. Nothing
        // earlier is caught up.
        const bool boost = phase == G45_AFTER_MOTION && box.valid && projectile->madDummyBoxed &&
            (projectile->madDummyCoastUntil || RValue_toReal(Instance_getSelfVar(m, battle->dummy.juice)) <= 0);
        if (phase == G45_AFTER_MOTION && (boost || gap.composed) &&
            madDummyExitBoost(runner, m, box, boost, fieldBoss, projectile->transitX0, projectile->transitY0, gap)) {
            // Only an exit boost holds the close (madDummyMissileInFlight); the
            // hidden-time k alone does not.
            projectile->madDummyDisplaced |= boost;
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, m);
        }
        if (!fieldBoss || m->vspeed >= 0) continue;
        const InstanceBBox mask = madDummyMissileMask(runner, m);
        if (!mask.valid || mask.bottom > gap.top) continue;
        if (!projectile->madDummyCoastUntil) {
            // A side exit can reach Top without earning a coast fuse extension.
            projectile->madDummyCoastUntil = runner->frameCount;
            projectile->madDummyExitDirection = m->direction;
        }
        const double heading = -projectile->madDummyExitDirection * M_PI / 180;
        const double turned = madDummyFieldHeading(madDummyMissileMask(runner, fieldBoss), m->x, m->y, heading, 1);
        // Keep this Step's motion and image. The next motion uses the new vector.
        projectile->madDummyExitDirection = -turned * 180 / M_PI;
    }
}
