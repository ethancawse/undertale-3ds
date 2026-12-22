#ifndef CTR_MADDUMMY_COTTON_H
#define CTR_MADDUMMY_COTTON_H

#include "collision.h"

// Eligibility uses the stock pose of this birth and the current boss pose
// with the encounter lift removed. Leave both live instances and their
// collision-grid entries alone. Use the same mask test as collision dispatch.
static inline __attribute__((always_inline)) bool CtrPlay_cottonEligible(Runner* runner, const Instance* stockShot,
                                         const Instance* boss, float bossDx, float bossDy) {
    if (!stockShot->active || stockShot->destroyed || !boss->active || boss->destroyed) return false;
    Instance shot = *stockShot;
    Instance unlifted = *boss;
    unlifted.x -= bossDx;
    unlifted.y -= bossDy;
#if defined(ENABLE_WAD16)
    InstanceBBox a = Hitcheck_collisionBBox(runner, &shot);
    InstanceBBox b = Hitcheck_collisionBBox(runner, &unlifted);
    return a.valid && b.valid && Hitcheck_instancesOverlapPrecise(runner, &shot, &unlifted, a, b);
#else
    InstanceBBox a = Collision_hitBBox(runner, &shot);
    InstanceBBox b = Collision_hitBBox(runner, &unlifted);
    return a.valid && b.valid && Collision_hitPair(runner, &shot, &unlifted, a, b);
#endif
}

#endif
