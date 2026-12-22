#ifndef ASG_ROLL_H
#define ASG_ROLL_H

#include <stdbool.h>
#include <stdint.h>

#include "kk_orb.h" // the play recipe's other early choice, updated by the same Step hook (m0bAsgStep)

struct Runner;
struct VMContext;
struct Instance;

// One provision for the live fight, separate from the game's own choice variable.
typedef struct {
    const struct Runner* owner;
    const struct Instance* actor;
    uint32_t actorId;
    int32_t stepCode, hitCode, actorObject, writerObject;
    int32_t groupVar, turnVar, commandVar, phaseVar;
    uint8_t turn, pick; // turn 0: none; pick stores the argument index + 1
    bool used, checked, supported, enabled;
} AsgRoll;

extern AsgRoll asgRoll; // only the 3DS battle adapter owns a provision

void AsgRoll_setSplit(struct Runner* runner, bool enabled);
void AsgRoll_afterStep(struct Runner* runner);
// asgdrops (asg_drops.c, plain sections): m0bAsgStep's Split update, through AsgRoll_setSplit, then the
// ACT/ITEM pick at the Step's start.
void AsgDrops_setSplit(struct Runner* runner, bool enabled);
// Cold link wraps, kept outside the existing VM and play bodies.
void __wrap_UtFlames_registerAll(struct VMContext* vm);
void __wrap_CtrM0b_instanceCreated(struct Runner* runner, struct Instance* instance);
void __wrap_CtrPlay_reset(struct Runner* runner);
void __wrap_CtrPlay_enterRoom(struct Runner* runner);
void __wrap_CtrPlay_detach(struct Runner* runner);

#endif
