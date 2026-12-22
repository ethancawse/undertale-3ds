#ifndef CTR_GPU_TWOCAM_H
#define CTR_GPU_TWOCAM_H
// K (CTRPORT_TWOCAM with the strip run, CTRPORT_STRIPFRONT, only): the frame's lists so far to the
// GPU mid-frame, after the two-camera strip run (ctr_gpu_twocam.inc, CtrDrawpath_twocamKick, the adapter's m0bTcKick).
#include <stdint.h>

// An ask's outcome: 0 handed over, else why not (each counted and logged by name, CtrGpu_twocamKickReport).
enum {
    CTR_GPU_TC_UNASKED = 1, // a strip run that asks for none (under 16 strips, or alpha 0)
    CTR_GPU_TC_SURFACE,     // the draw path is not on the application image in a live frame (or drawing both eyes)
    CTR_GPU_TC_NOT_IN_FRAME,
    CTR_GPU_TC_AGAIN,       // this frame was handed over already
    CTR_GPU_TC_OUT,         // a hand-over is still on the GPU
    CTR_GPU_TC_BEHIND,      // a frame waits behind the GPU's
    CTR_GPU_TC_EMPTY,       // no GX entry to hand over, or more than a view holds, or some already run
    CTR_GPU_TC_SIDE,        // the side stream was lost at the splice (the bottom's packets would be missing)
    CTR_GPU_TC_MEMORY,      // K's state could not be allocated (with no state at all, counted apart: the report's own line)
    CTR_GPU_TC_ROOM,        // the command buffer can't take K's words and the renderer's reserve past them (asked once the
                            // run's batch is drawn, before the set is closed: nothing closed)
    CTR_GPU_TC_ROOM_DRAWN,  // the same, asked again before the split (none expected: the close wrote a command word)
    CTR_GPU_TC_GX,          // the GX queue would run mid-frame for the list's entry (reserveGxCommands)
    CTR_GPU_TC_FLUSH,       // the whole-heap flush failed (GSPGPU_FlushDataCache): nothing handed over
    CTR_GPU_TC_HELD,        // a batch still pending or held after the run's batch was drawn (a later flush would draw it)
    CTR_GPU_TC_MADE_ROOM,   // drawing the run's batch made the renderer's room (a wrap or an early run): nothing more
    CTR_GPU_TC_WHYS
};

// Where CtrDrawpath_twocamKick is (the ring's measurement files a wrap or an early run by it, ctr_gpu_twocam.inc): not
// in it; drawing the run's batch, the renderer's own way, before anything of K's is asked; in the ask (none expected).
enum { CTR_GPU_TC_PHASE_NONE, CTR_GPU_TC_PHASE_FLUSH, CTR_GPU_TC_PHASE_ASK };
extern uint8_t CtrGpu_twocamKickPhase;

uint32_t CtrGpu_twocamKickCheck(void);
uint32_t CtrGpu_twocamKick(uint32_t frame);
void CtrGpu_twocamKickCount(uint32_t frame, uint32_t why);
void CtrGpu_twocamKickReport(void);
#ifdef CTR_TC_MEASURE
// Measurement builds only (twocam with drawbasepmu): a camera frame's margins, with compose_twocam_ksample = 1.
void CtrGpu_twocamMargins(uint32_t frame);
// The lab: K's whole call on the main thread (the adapter's), and compose_twocam_kflush.
void CtrGpu_twocamKickCall(uint32_t frame, uint64_t ticks);
void CtrGpu_twocamKickFlush(int p);
#endif

#endif
