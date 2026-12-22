#ifndef KK_ORB_H
#define KK_ORB_H

#include <stdbool.h>
#include <stdint.h>

#include "rvalue.h"

struct Runner;
struct VMContext;
struct Instance;

// kkorb: Knight Knight's sky orb turn in Split.
// The game draws sun or moon with choose(0, 1) in the sky orb's Alarm 11, after the pick (Alarm 6) where Split's box
// must already know: the sun turn keeps the box centred, the moon turn drops it at the pick. With Split on, that one
// draw is made at the pick instead and kept for this Knight Knight's turn; the orb's Alarm 11 takes it in place of its
// own draw, once. No other draw, peek or rewind of the stream; Original keeps its stock choose where it is.
typedef struct {
    const struct Runner* owner;
    const struct Instance* actor; // the Knight Knight whose Alarm 6 picked, and its id
    const struct Instance* orb;   // its Step's sky orb (kept through setup, which destroys it)
    uint32_t actorId, orbId;
    int32_t group, pickCode, birthCode, setupCode, actorObject, writerObject, orbObject;
    int32_t groupVar, commandVar, phaseVar, asleepVar, rollVar, monsterVar;
    uint8_t pick; // the choose index + 1: 1 the moon (type 0), 2 the sun (type 1); 0 none
    bool used, checked, supported, enabled;
} KkOrb;

extern KkOrb kkOrb;

// m0bAsgStep, before each Step: new picks need the live G60/G68 Split interval that reads them; a made pick is kept
// until its turn, its fight or its runner ends, even if that interval is lost in between.
void KkOrb_step(struct Runner* runner, bool split);
// asg_roll.c's create wrap: Alarm 6's writer starts the pick, and the Knight's Step binds it to the orb it creates.
void KkOrb_created(struct Runner* runner, struct Instance* instance);
// asg_roll.c's choose: true, with the kept choice in *out, for the orb's Alarm 11 choose when a pick is kept.
bool KkOrb_choose(struct VMContext* vm, RValue* args, int32_t argc, RValue* out);
// The named probe kk_orb_sun (compose_named.h): true, with *value, for that name.
bool KkOrb_named(struct Runner* runner, const char* name, float* value);
// asg_roll.c's lifetime wraps (restart, room entry, detach): any pick is dropped.
void KkOrb_clear(struct Runner* runner, const char* reason);

#endif
