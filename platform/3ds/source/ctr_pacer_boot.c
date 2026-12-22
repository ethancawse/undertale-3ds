#include "ctr_frame_pacer.h"

// Keep renderer-time pacer wrappers and the ordering of HOME and sleep hooks.
void __attribute__((noipa, section(".text_pacerboot"))) CtrPacer_rendererInit(void) {
    CtrPacer_init();
    CtrPacer_attachAptHook();
}
