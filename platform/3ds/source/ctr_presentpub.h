// presentpub (CTRPORT_PRESENTPUB): composed Split and Original Trackpad can write Bottom into libctru's spare page
// and publish through the stock swaps, each LCD on its own. Trackpad retains the stock route while its tip is up.
//
// With the game on top the bottom is single buffered, so its transfer writes the page the LCD scans and dlgblank
// (ctr_gpu_queue.c, CtrBlank_bottomReady) holds it for the bottom's blank. On Old 2DS that hold caused the holds in
// turn 4 of the Asriel fight: the frame after waited behind it. Writing the bottom into the spare page instead clears
// them, but admitting the bottom ahead of the top in one GX batch costs the top its early completion (on legacy 214
// new holds). Here:
// - C3D_FrameEnd binds the Split draw verdict or the admitted Trackpad target with its Top transfer to a GX generation
//   under the gate, after the frame before has finished. Later draws cannot change it while its transfers are held.
// - The owner takes the spare at a composed generation's held bottom transfer, once the bottom has no GX write and no
//   present on its way, and gives the buffering it found back once a generation that is not composed (or a known
//   borrower) has drained, on the queue's own events (the vblank callbacks): no wait on the game's thread.
// - An owned bottom transfer whose target is the unselected page waits until the frame's top transfer is done, then
//   the top's swap is asked and the bottom goes (top first). Its own swap is asked right behind the top's, as its
//   transfer starts, so a frame whose top finishes just before a vblank shows its bottom at that vblank too, not one
//   later (a bottom judder). The swap latches at the bottom's next vblank at the soonest and the transfer (at most
//   1.6 ms) then ends inside its blank (the picture starts 3.3 ms after it). Not between the top's vblank callback and
//   the bottom's (the top's swap waits for its next vblank, so the bottom would show first), nor while the GPU still
//   has the frame's draws (the transfer would start later). An unverified LCD address keeps a composed transfer
//   queued (never written blind). Anything else takes dlgblank's stock answer.
// - With the stylus hint up on the bottom the composed route lets the bottom go (ctr_gpu_queue.c
//   ppComposedNow): the spare is given back once drained and the bottom takes the hold for the blank, a steady bottom
//   where the stock route puts it. The spare's gate there (the hint page's swap after the transfer and its paint)
//   lands it on the top's vblank or one later: a bottom judder with the hint armed.
// - HOME and sleep give the page back before the renderer can reconfigure either page; resume is unowned.
// - After the Split exit (or ahead of the renderer's Off clear, or at the session's end) the composed generation
//   submitted last is the last: the page is given back once its bottom is written and its flip shown, with or without
//   a successor, on the queue's events. The Off clear and the session's end wait for that.
// - Publication is the stock pacer's per-LCD swaps; a frame without a bottom transfer swaps nothing.
// The decisions are pure here, for the host fixtures (tools/analysis/test_presentpub.py); ctr_gpu_queue.c and
// ctr_frame_pacer.c call them under their locks (the GX gate, then pace.lock). Before this header: libctru's
// gfxGetFramebuffer and gfxSetDoubleBuffering, or the fixture's.
#ifndef CTR_PRESENTPUB_H
#define CTR_PRESENTPUB_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool owns;           // the bottom is double buffered for the composed route
    bool previousDouble; // the buffering found when it was taken, given back at the exit
    uint16_t acquires, releases, drops, refusals;
} CtrPpOwner;

// The held bottom transfer's answer: dlgblank's own, hold it, let it through after the top.
enum { CTR_PP_STOCK, CTR_PP_WAIT, CTR_PP_GO };

// ctrPpApply's outcome.
enum {
    CTR_PP_KEPT,        // the owner was already as asked
    CTR_PP_NOT_DRAINED, // a bottom write or present is on its way: asked again at the next event (a deferral)
    CTR_PP_TAKEN,       // the spare taken
    CTR_PP_GIVEN,       // the buffering found given back
    CTR_PP_MOVED,       // given back with the game off the top: the mover set the buffering, ownership only dropped
    CTR_PP_CHANGED,     // given back with the buffering already changed by another writer: left as that writer set it
    CTR_PP_REFUSED,     // no second page (missing or the same buffer): the mode as found
};

// The real fallbacks, each a stable FALLBACK line at its first firing and a count (ctr_gpu_queue.c). A deferral (not
// drained, the top still on its way) is none of these.
enum {
    CTR_PP_F_NO_SPARE,      // unexpected: ctrPpApply refused (no boot page or an aliased spare)
    CTR_PP_F_LCD_UNKNOWN,   // unexpected: the LCD's address unread; the composed transfer stays queued
    CTR_PP_F_MODE_CHANGED,  // unexpected: the bottom's buffering changed under the owner during a composed interval
    CTR_PP_F_EXIT_MODE,     // expected: the route's exit (bsLeave8) set the buffering before the give-back
    CTR_PP_F_BORROWED,      // expected: a known borrower (the menu, a test's page, the save-failure page) took it
    CTR_PP_F_GAME_MOVED,    // expected: the game moved off the top; the mover set the buffering
    CTR_PP_F_LIFECYCLE,     // unexpected: HOME or sleep came with the bottom's flip still on its way; given back anyway
    CTR_PP_F_UNDRAINED,     // unexpected: the Off clear or the session's end came with the flip on its way; given back
    CTR_PP_FALLBACKS
};
#define CTR_PP_EXPECTED_FALLBACKS ((1u << CTR_PP_F_EXIT_MODE) | (1u << CTR_PP_F_BORROWED) | (1u << CTR_PP_F_GAME_MOVED))

// The held bottom transfer's answer. composed: its generation is the composed route's and no borrower has the bottom;
// read: the LCD's select register was read (both addresses known); owns: the spare is taken; spare: the target is
// the page the LCD is not scanning; topHeld: the frame's top transfer is still held back; topRunning: it was let
// through and the GX queue has not finished it. An unverified address keeps a composed transfer queued: dlgblank's
// stock answer would send it to the single page wherever the scan is.
static inline int ctrPpBottomGate(bool composed, bool read, bool owns, bool spare, bool topHeld, bool topRunning) {
    if (!composed) return CTR_PP_STOCK;
    if (!read) return CTR_PP_WAIT;
    if (!owns || !spare) return CTR_PP_STOCK;
    return topHeld || topRunning ? CTR_PP_WAIT : CTR_PP_GO;
}

// The bottom's swap asked with the top's, at its GO (ctr_gpu_queue.c CtrGpu_presentpubPublish): topSwapDue, the top's
// swap is still to be asked (top first); safeTransfer, a one-off transfer runs; gpuIdle, the frame's draws are done
// (the transfer starts as it is let through); afterTopVblank, the top's vblank callback has run and the bottom's not
// yet (or the two counts disagree): the top's swap now waits for its next vblank, the bottom's would not. The stylus
// hint page's destination takes its own page and swap first (z_fpsghost_hintpage.c), so it never reaches the publish.
static inline bool ctrPpWithTop(bool topSwapDue, bool safeTransfer, bool gpuIdle, bool afterTopVblank) {
    return !topSwapDue && !safeTransfer && gpuIdle && !afterTopVblank;
}

// No bottom GX write on its way: none admitted whose swap is still to come (a held one's page is chosen when it is
// let through), and no one-off transfer running.
static inline bool ctrPpGateDrained(bool needSwapBottom, bool bottomHeld, bool safeTransfer) {
    return (!needSwapBottom || bottomHeld) && !safeTransfer;
}

// No bottom present on its way: none held by the pacer, none GSP has not shown yet.
static inline bool ctrPpFlipsDrained(bool heldFlip, bool presentPending) {
    return !heldFlip && !presentPending;
}

// The generation's decision, bound at C3D_FrameEnd under the GX gate: drawn, the draw path drew the frame whole (its
// verdict, after the Step and the Draw); transfers, the frame has a screen transfer (a held generation). A frame
// without one (a split end, a skipped frame, CtrGpu_frameEndBehind's) holds nothing, so it keeps the decision before
// it: its own split ends never give the page back, and it never changes a generation still held.
static inline uint8_t ctrPpBind(uint8_t before, uint8_t drawn, bool transfers) {
    return transfers ? drawn : before;
}

// Takes or gives back the spare when `drained` (CTR_PP_ outcome). A screen without a second page is refused, its
// mode as found. With the game moved off the top (gameTop false) the mover set the buffering, so giving back only
// drops the ownership; the same when another writer already made the bottom single: its choice stands.
static inline int ctrPpApply(CtrPpOwner* o, bool want, bool drained, bool gameTop) {
    if (want == o->owns) return CTR_PP_KEPT;
    if (!drained) return CTR_PP_NOT_DRAINED;
    if (!want) {
        o->owns = false;
        if (!gameTop) {
            o->drops++;
            return CTR_PP_MOVED;
        }
        const uint8_t* back = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
        gfxSetDoubleBuffering(GFX_BOTTOM, false);
        const uint8_t* front = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
        if (back == front) {
            o->drops++;
            return CTR_PP_CHANGED;
        }
        gfxSetDoubleBuffering(GFX_BOTTOM, o->previousDouble);
        o->releases++;
        return CTR_PP_GIVEN;
    }
    const uint8_t* before = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    const uint8_t* shown = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    o->previousDouble = before != shown;
    gfxSetDoubleBuffering(GFX_BOTTOM, true);
    const uint8_t* spare = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    if (shown == NULL || spare == NULL || shown == spare) {
        gfxSetDoubleBuffering(GFX_BOTTOM, o->previousDouble);
        o->refusals++;
        return CTR_PP_REFUSED;
    }
    o->owns = true;
    o->acquires++;
    return CTR_PP_TAKEN;
}

#endif
