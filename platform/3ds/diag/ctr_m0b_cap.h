// The caption's create-at rows on the console: compose.h, "Which call created an instance".
//
// The frozen adapter (ctr_m0b.inc, z_battlesplit.o) keeps its bytes: it scopes the creator pairs and asks at their
// creates as the release did. A pack's create-at rows are asked by ctr_m0b_cap.c (its own object, late text), reached
// after the adapter's own create, with that create's runner and instance, through the recipe's one create wrap:
// Asgore's (engine/src/play/asg_roll.c) in a play recipe, ctr_m0b_cap.c's own in an UNDERTALE m0b recipe without
// play. It reads the adapter's answers below, appended at ctr_m0b.inc's end, and keeps nothing.
#pragma once

#include <stdbool.h>

#include "compose/compose.h"
#include "instance.h"
#include "runner.h"
#include "vm.h"
#include "z_composeevent.h"

// ctr_m0b.inc: the site of the call under way, as the adapter reads a draw's (m0bSite, with the adapter's reader).
bool CtrM0b_capSite(const VMContext* vm, ComposeEventSite* site);
// ctr_m0b.inc: an instance has a create-at row's site object: the adapter's instance_change hook is on from now on.
void CtrM0b_capTagged(void);

// ctr_m0b_cap.c: the adapter's create (the real CtrM0b_instanceCreated), then the pack's create-at rows.
void CtrM0b_capCreated(Runner* runner, Instance* inst);
