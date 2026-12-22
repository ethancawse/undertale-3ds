// Wide (800 px) and 3D are not offered in 1.0: the code is kept, but their buffers are removed. Their source
// stays, built only with CMake's CTRPORT_WIDE3D, which is OFF in every recipe. With it off this file is linked into
// UNDERTALE, Old and New, and nothing that exists changes its code: only call targets change (CMakeLists.txt's
// wide3doff block), and this is late code in its own appended area.
//
// 1. CtrWide3doff_caps: what this version offers, neither wide nor 3D, on every model. z_memreclaim.c's
//    gfxInitDefault wrap asks it in place of CtrDisplay_queryCaps, so the top screen's two buffers are made 400x240
//    (288,000 B each in place of 576,000 B: 562.5 KiB of linear memory) on every console. Everything else keeps the
//    hardware's caps: the renderer's own clamp and configure, and the backlight (CtrScreens_backlightShared tells the
//    original 2DS, the one model whose two screens share a backlight, by caps.wide).
// 2. CtrWide3doff_setDisplay: the last link before the real CtrRenderer_setDisplay, the one place the renderer's
//    display settings are set (z_inputlate.c's and z_layout.c's calls of it come here by CMake's rename). With the
//    halved buffers, wide or 3D would draw past them, so a request for either is refused here whatever path made it:
//    the renderer gets Standard and Normal, and the log says so once until a request without them comes. The release
//    never asks: z_cut10.c makes the defaults and --ini lines Standard and Normal, ctr_optmenu.c's optClamp loads a
//    saved Wide, HD or Depth as them (with its "removed settings" line and the file rewritten), and the menu has no
//    row for either.
// To offer either again: build with CTRPORT_WIDE3D=ON (full buffers on the models that have the mode, no link here),
// relax z_cut10.c's and optClamp's clamps and give ctr_optmenu.c its rows back.
#include <stdbool.h>
#include <stdint.h>

#include "ctr_display.h"
#include "log.h"

typedef struct Renderer Renderer;

#if defined(__3DS__)
#define W3_TEXT __attribute__((noinline, section(".text_wide3doff")))
#define W3_CONST __attribute__((aligned(4), section(".rodata_wide3doff")))
// NOBITS, as z_memreclaim.c's late statics: a plain section(".bss_x") is PROGBITS, which makes .late.bss file-backed.
#define W3_BSS __attribute__((section(".bss_wide3doff,\"aw\",%nobits @")))
#else
#define W3_TEXT
#define W3_CONST
#define W3_BSS
#endif

static W3_BSS bool w3Refused; // the last request asked for wide or 3D (and was logged)

static const char w3RefusedLog[] W3_CONST =
    "Display: wide or 3D asked (top_mode %d, stereo_mode %d), not in this version: Standard and Normal shown\n";

W3_TEXT CtrDisplayCaps CtrWide3doff_caps(void) {
    return (CtrDisplayCaps) { false, false };
}

void __real_CtrRenderer_setDisplay(Renderer* renderer, const CtrDisplaySettings* settings);
void CtrWide3doff_setDisplay(Renderer* renderer, const CtrDisplaySettings* settings);
W3_TEXT void CtrWide3doff_setDisplay(Renderer* renderer, const CtrDisplaySettings* settings) {
    if (__builtin_expect(settings->topMode == TOP_MODE_STANDARD && settings->stereoMode == STEREO_NORMAL, 1)) {
        w3Refused = false;
        __real_CtrRenderer_setDisplay(renderer, settings);
        return;
    }
    if (!w3Refused) {
        w3Refused = true;
        logWarn(w3RefusedLog, (int) settings->topMode, (int) settings->stereoMode);
    }
    CtrDisplaySettings narrowed = *settings;
    narrowed.topMode = TOP_MODE_STANDARD;
    narrowed.stereoMode = STEREO_NORMAL;
    __real_CtrRenderer_setDisplay(renderer, &narrowed);
}
