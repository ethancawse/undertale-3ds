#pragma once

// Camera-only zero-initialized state at the end of the 3DS writable segment.
#if defined(__3DS__) && defined(CTRPORT_TWOCAM)
#define TWOCAM_BSS __attribute__((section(".bss_twocam,\"aw\",%nobits @")))
#else
#define TWOCAM_BSS
#endif
