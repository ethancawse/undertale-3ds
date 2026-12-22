// argui's paint context (UNDERTALE, ENABLE_WAD16): what one paint of the
// first-boot hint and the FPS counter sets up for its callees, on the painting thread's own stack.
//
// Why: the swap's paint (CtrArgui_pacerSwap > arguiPaintScreen) runs on libctru's GSP event thread for most swaps, and
// on main for its console flush, its display transfers and the swaps main makes itself. The GSP thread preempts main,
// and it also waits mid-paint: GSPGPU_InvalidateDataCache and the flush are svcSendSyncRequest to the GSP sysmodule,
// and CtrBottomPaint_cpuFlush takes a LightLock. Main runs during those waits.
// Two more threads can paint: pacestress.txt's simThread (a "gpu" line; ctr_gpu_queue.c), which preempts
// main as the GSP thread does, and any thread that ends in the fatal exit (__wrap_abort > outOfMemoryScreen >
// exitAfterScreen > leaveWideMode > the swap), on any core. So no paint state is shared: arguiPaintScreen declares
// its own ArguiPaint and passes it down by pointer, and a paint that waits anywhere leaves every other paint alone.
//
// What a paint reads from other threads is theirs and only read here: argui's settings, digits, cache and font id
// (CtrArgui_state.cfg, fpsBuf, texCache, assetIds, gameplayEntered, menuIsOpen), the menu's placement and spare page
// (ctr_optmenu.c's opt), the screens' state and the glyph table main publishes (ctr_gspglyph.h). Main's own paint state
// in CtrArgui_state (fb, sx, sy, adv, rgb565, overlayFormat) is no longer written by any UNDERTALE paint, and neither
// are menuIsOpen, fps_counter (cfg[0]) and the menu's opt.spareBase. A paint writes four shared things, each with
// atomic steps that no other paint's write can undo:
// - the first-boot hint's fade count, CtrArgui_state.hintFrames: an atomic add (ctr_argui.c);
// - each screen's last digit rectangle, fps75Rect (one aligned word): exchanged for this paint's before the erase,
//   then, if another paint stored its own meanwhile, widened to cover both, so every digit drawn stays inside the
//   rectangle the next paint erases (ctr_optmenu.c);
// - the idle hint's buffer and screen, CtrArgui_state.fpsVb and idleHintScreen: one atomic store each (z_selectland.c);
// - the UNEXPECTED count of texts left out: an atomic add, once a text (ctr_gspglyph.h).
//
// Header-only and free of 3DS headers, so the host tests (tools/analysis/test_gspswaprev.py) build the real paint.
#pragma once
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

typedef struct ArguiPaint {
    void* fb;              // the buffer drawn; CtrMenuborder_fps moves it to the menu's corner for the digits
    const uint16_t* page;  // the digits' backdrop, the menu's spare page moved with fb; set by CtrMenuborder_fps
    uint32_t miss;         // a char the table could not answer in this text (ctr_gspglyph.h's codes), counted once
    uint8_t sx;            // the glyph cell's scale, x and y
    uint8_t sy;
    uint8_t adv;           // columns from one char to the next
    bool rgb565;           // the other screen's paint, not the game's
    uint8_t overlayFormat; // OVERLAY_PACKED, OVERLAY_SHORT (ctr_optmenu.c)
    uint8_t rectMax;       // CtrMenuborder_fps: a kept rectangle whose right edge is past this is forgotten; 0: none
    uint8_t physicalScreen; // prepared handback: physical LCD + 1, 0 for the ordinary role-based paint
    uint8_t carryScale;    // eligible Bottom game page: save its underlay at this FPS scale
} ArguiPaint;

// A secondary LCD page prepared by a manual handback, or by the compositor.
// Bit 0: SELECT hint; bit 1: FPS digits. The prepared CPU page is already
// cleared and in cache; its owner flushes and publishes it once after painting.
unsigned CtrArgui_preparedFlags(unsigned screen, bool gameContent);
void CtrArgui_paintPrepared(void* fb, unsigned screen, bool packed);
// A carried gameplay page, already in BGR8 and prepared for a normal-width LCD.
void CtrArgui_paintCarried(void* fb, unsigned screen);
// A screen without the game blacked (both pages, clearBpp bytes a pixel), its selected counter kept lit on the
// shown page. True only if the shown page was flushed; the spare is cleared and flushed independently.
bool CtrArgui_clearPrepared(unsigned screen, unsigned clearBpp);

// The Bottom gameplay counter is CPU-painted onto a transferred page. The
// Top carry uses its saved underlay, not the physical Bottom counter pixels.
void CtrFpscarry_remember(const void* page, unsigned scale);
void CtrFpscarry_invalidate(const void* page);
void CtrFpscarry_reset(void);
void CtrFpscarry_mirror(void* dst, const void* src, size_t bytes);
void* CtrFpscarry_gameCopy(void* dst, const void* src, size_t bytes);
