// The port's named probes in a CTRPORT_M0B build: the one module the host recorder samples with too
// (engine/src/compose/compose_port_probes.c, taken as it is), built here as a unit of its own. Its
// code goes to the composer's cold section, which the link places in late text (late_reserve.ld, the m0b lines): in
// early .text it would move every hot function of the build. Its float flags are the composer's (CMakeLists.txt, the
// CTRPORT_M0B block: no fast-math, no contraction; the module refuses fast-math itself).
#define COMPOSE_PORT_CODE __attribute__((noinline, section(".text.compose_cold")))
// The caption's (capanchor): its own appended sections after the frozen release's late text
// (late_reserve.ld, .late.text.capanchor), so nothing of the module above moves.
#define COMPOSE_PORT_CAP __attribute__((noinline, section(".text_capanchor")))
#define COMPOSE_PORT_CAP_RO __attribute__((section(".rodata_capanchor")))
#include "compose/compose_port_probes.c"
