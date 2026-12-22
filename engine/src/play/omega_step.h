// omegastep: Omega Flowey's knife SOUL Step, native (play/omega_step.c says what and why). UNDERTALE builds with the
// play word (CTRPORT_OMEGASTEP); the omega_step setting (ctr_display.c, default 1) turns it on or off.
#ifndef CTR_OMEGA_STEP_H
#define CTR_OMEGA_STEP_H

#ifdef CTRPORT_OMEGASTEP
#include <stdbool.h>
#include <stdint.h>

struct Runner;
struct Instance;
struct VMContext;

// The knife Step's code entry while the levers are on (bound and omega_step = 1), else -1: runner.c's event runs
// compare their code entry with it before anything else.
extern int32_t OmegaStep_code;

// Load time (main.c, right after VM_findSurfaceReaders, before the bytecode can move to the SD cache), every data.win:
// clears the last binding and attempts to bind this VM's program. Activation waits for the effective setting.
void OmegaStep_load(struct VMContext* vm);
// The boot setting (settings.ini, then --ini). Off leaves every knife to stock; only an on request can be refused.
void OmegaStep_setOn(bool on);

// Start a new room visit's route receipts, including when the room index has not changed.
void OmegaStep_enterRoom(const struct Runner* runner);

// runner.c's event run, for list[at] when its code entry is OmegaStep_code: how many of list's instances from `at` on
// were taken natively (the runner skips them), 0 to run list[at]'s stock event. *runEnd: the run's end as last found,
// 0 at the start of each snapshot.
int32_t OmegaStep_take(struct Runner* runner, struct VMContext* vm, struct Instance** list, int32_t at, int32_t count,
                       int32_t eventType, int32_t eventSubtype, int32_t ownerObjectIndex, int32_t* runEnd);

// Split's band-aids (play_change.c): optionally grow for the first green Step's distance key after the copies finish.
void OmegaStep_presize(struct Runner* runner, struct Instance* inst);
// main.c, after the frame's Draw GUI: Split's band-aid births (they would otherwise wait for the next Step's start).
void OmegaStep_afterDraw(struct Runner* runner);
#endif

#endif
