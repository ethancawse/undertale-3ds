// Where the battle is drawn on the bottom screen this frame, in room coordinates (battletouch design, section 2).
// battletouch defines CtrLayout_bottomView weak, for the game on the bottom screen; battlesplit's strong definition
// replaces it and must keep that case. false: the battle isn't on the bottom screen, so the stylus does nothing.
#ifndef CTR_BOTTOM_VIEW_H
#define CTR_BOTTOM_VIEW_H

#include <stdbool.h>
#ifdef ENABLE_WAD16
#include <stdint.h>
// The dedicated Bottom list, never the twin pad. Main thread, outside the gate and pacer locks.
// Zero means not exposed. A new epoch cuts a held stroke even on a same-instance reopen.
uint32_t CtrLift_shown(int32_t object, uint32_t owner, uint32_t floors, float* ox, float* oy);
void CtrLift_stage(const void* target, const void* color, int32_t object, uint32_t owner,
                   uint32_t floors, float ox, float oy);
void CtrLift_forget(void);
// The shown map without a scope (0: none). A SAVE page uses the slot with floors bit 31 set (z_saveresult.h); the
// elevator panels' floor masks use bits 0-5, and the two popups never show together.
uint32_t CtrLift_peek(int32_t* object, uint32_t* owner, uint32_t* floors, float* ox, float* oy);
void CtrLift_interrupt(void); // APT callback, never takes a lock
extern uint32_t CtrLift_interrupts; // its calls so far
#endif

typedef struct { float roomX0, roomY0, roomPerPx; } CtrBottomView;
struct Runner;
bool CtrLayout_bottomView(struct Runner* runner, CtrBottomView* out);

#endif
