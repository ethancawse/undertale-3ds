// The border run's hook in runner.c's draw loop (engine/src/z_borderrun.c says what the run is and why it is exact).
// UNDERTALE Old builds only (CMakeLists.txt defines CTRPORT_BORDERRUN for runner.c there); elsewhere the hook is empty.
#ifndef Z_BORDERRUN_H
#define Z_BORDERRUN_H

#if defined(CTRPORT_BORDERRUN)
#include <stdbool.h>

struct Runner;
struct Instance;
// A run's later walls are drawn and the loop may pass their events by.
extern bool BorderRun_skipOn;
bool BorderRun_skipInstance(struct Runner* runner, const struct Instance* inst, bool plainRun, int32_t noRunObject);
// utkDrawRoom, at an active visible instance drawn on its own (its list entry an instance, not a swarm span, not a
// layer's), where dskip's test was: dskip's star, or the run's next wall while its object is the loop's noRunObject
// and no plain run is on, is passed by as an invisible instance is (z_borderrun.c). One call in place of dskip's test.
#define BORDER_RUN_SKIP(runner, inst, run) BorderRun_skipInstance((runner), (inst), (run).on, (run).noRunObject)
#else
#define BORDER_RUN_SKIP(runner, inst, run) false
#endif

#endif
