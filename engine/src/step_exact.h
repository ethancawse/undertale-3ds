#pragma once

#include <stdbool.h>

typedef struct Instance Instance;

// Same call shape as the retained GM 1.4 motion function.
void StepExact_computeComponents(Instance* inst);
bool StepExact_enabled(void);
#ifdef CTRPORT_STEP_BENCH
extern bool StepExact_benchDisabled;
#endif

#ifdef CTRPORT_EXACT_STEP
#ifdef CTRPORT_FLIGHT_PLAY
#include "play/play_change.h"
#define STEP_COMPUTE_COMPONENTS(runner, inst) \
    (CtrPlay_flight(runner) && CtrPlay_tracksFlight((runner), (inst)) \
        ? Instance_computeComponentsFromSpeed(inst) : StepExact_computeComponents(inst))
#else
#define STEP_COMPUTE_COMPONENTS(runner, inst) StepExact_computeComponents(inst)
#endif
#else
#define STEP_COMPUTE_COMPONENTS(runner, inst) Instance_computeComponentsFromSpeed(inst)
#endif
