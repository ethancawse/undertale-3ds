// The composer's landed bit, one per instance (compose.h, "The top copy of a hazard").
// An instance has landed in this interval when its landedIn is the adapter's admission count
// (m0bRuleLanded). Each admission counts one more (m0bRuleAdmissionNext: never 0, the mark of an instance that never
// landed), so a new admission forgets every instance's bit at once, as the 1024-slot set it replaces was emptied. That
// set took at most 768 instances an interval (later ones never landed: their top copies waited); the bit has no such
// end. A copy of an instance (Instance_copyFields) is a new instance and does not take the bit.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "instance.h"
#include "ctr_m0b_rule.h"

extern uint64_t CtrM0b_admission;
static inline bool CtrM0b_landed(const Instance* i) { return m0bRuleLanded(i->landedIn, CtrM0b_admission); }
static inline void CtrM0b_land(Instance* i) { i->landedIn = CtrM0b_admission; }
