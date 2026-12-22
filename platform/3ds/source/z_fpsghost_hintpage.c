// The queue selects the hint page with its gate locked and the last
// held/pending flip drained. Keep that page through the real swap.
#if defined(ENABLE_WAD16) || defined(FPSGHOST_HINTPAGE_HOST)
#ifndef FPSGHOST_HINTPAGE_HOST
#include <3ds.h>
#include "ctr_frame_pacer.h"
#include "ctr_argui_paint.h"
#define HP_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_fpsghost_hintpage")))
#else
#define HP_CODE
#endif

extern bool CtrTap_hintBottom(void);
extern u32 CtrBattletouch_bindHintBottom(bool gated);
extern u8 CtrScreens_pacerGame;
void CtrScreens_pacerWaitShown(gfxScreen_t, bool);
u8* CtrBlank_settledShown(gfxScreen_t, gfx3dSide_t, u16*, u16*);
void CtrTap_realSwap(gfxScreen_t, bool) __asm__("__real_gfxScreenSwapBuffers");
#ifndef FPSGHOST_HINTPAGE_HOST
// An underscore section name needs explicit NOBITS, as the port's other late state does (z_battletouch.c's BT_BSSM).
static u8* hpPage __attribute__((section(".bss_fpsghost_hintpage,\"aw\",%nobits @")));
#else
static u8* hpPage __attribute__((section(".bss_fpsghost_hintpage")));
#endif

// Frame submission and destination selection run under the queue gate. The reservation keeps its own serial
// through a deferred selection and through a held flip. A new submission must not stamp a retained old page.
static u32 hpFrame, hpSerial;
static bool hpSelected;
static bool hpTipPainted;

void CtrBattletouch_finishTipBottom(u8* page);
void CtrTap_markTipBottom(void);
// The queue writes the stamp under the GX gate. Release it to the immediate or deferred pacer flip that owns hpPage.
HP_CODE void CtrTap_markTipBottom(void) { __atomic_store_n(&hpTipPainted, true, __ATOMIC_RELEASE); }

HP_CODE void CtrTap_bindHintBottom(bool gated) { hpFrame = CtrBattletouch_bindHintBottom(gated); }

static inline void hpReserve(u8* page) {
    __atomic_store_n(&hpSelected, false, __ATOMIC_RELAXED);
    __atomic_store_n(&hpSerial, hpFrame, __ATOMIC_RELAXED);
    __atomic_store_n(&hpPage, page, __ATOMIC_RELEASE);
}

#ifdef CTRPORT_PRESENTPUB
// After the top, dlgblank can release early only to a *different*
// physical page. Restore the original buffering on any failed probe.
// Each read takes the pacer's lock, as its own buffering changes do.
bool CtrTap_reserveHint(u32 front);
bool CtrTap_reserveHint(u32 front) {
    if (__atomic_load_n(&hpPage, __ATOMIC_ACQUIRE)) return false;
    u8* was = CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT);
    u8* single = CtrPacer_shownFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL); // leaves it double buffered
    u8* page = CtrPacer_backFramebuffer(GFX_BOTTOM, GFX_LEFT);
    u32 spare = page ? osConvertVirtToPhys(page) : 0;
    if (!single || single != was || osConvertVirtToPhys(single) != front || !spare || spare == front) {
        gfxSetDoubleBuffering(GFX_BOTTOM, was != single);
        return false;
    }
    hpReserve(page);
    return true;
}

// presentpub gave up on a hint swap (its flip still held or pending past 80 ms): no later transfer takes the reserved
// page, and a held swap, when it goes, presents the single page again (CtrTap_finalSwap sees no page of its own). Both
// steps under the flip lock: a vblank's release between them would swap double buffered onto the dropped page.
void CtrTap_dropHint(void);
void CtrTap_dropHint(void) {
    CtrPacer_presentpubFlips(true);
    __atomic_store_n(&hpSerial, 0, __ATOMIC_RELAXED);
    __atomic_store_n(&hpTipPainted, false, __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&hpPage, NULL, __ATOMIC_ACQ_REL) && CtrScreens_pacerGame == GFX_TOP && !CTR_PP_OWNS())
        gfxSetDoubleBuffering(GFX_BOTTOM, false);
    CtrPacer_presentpubFlips(false);
}
#endif

HP_CODE u8* CtrTap_destination(gfxScreen_t screen, gfx3dSide_t side) {
    if (screen != GFX_BOTTOM) return CTR_PP_DEST(screen, side);
    // A successful reservation and this lookup are in the same releaseReady.
    // The hint itself may have gone away in between; the destination may not.
    u8* page = __atomic_load_n(&hpPage, __ATOMIC_ACQUIRE);
    if (!page && CtrTap_hintBottom()) {
        gfxSetDoubleBuffering(screen, true);
        page = CtrPacer_backFramebuffer(screen, side);
        hpReserve(page);
    }
    if (page) {
        __atomic_store_n(&hpSelected, true, __ATOMIC_RELEASE);
    } else {
        page = CTR_PP_DEST(screen, side); // presentpub: the bottom's swap asked with the top's (ctr_frame_pacer.h)
    }
    CtrFpscarry_invalidate(page);
    return page;
}

// Retain the actual transfer destination, including while the pacer holds it.
HP_CODE u8* CtrTap_paintFramebuffer(gfxScreen_t screen, gfx3dSide_t side) {
    // The hint may have appeared after destination selection. Defer its first
    // paint rather than falling back to the shown single-buffer page.
    if (screen == GFX_BOTTOM) return __atomic_load_n(&hpPage, __ATOMIC_ACQUIRE);
    return CtrPacer_backFramebuffer(screen, side);
}

// The queue-finish painter takes this once, not at a later vblank or on an unrelated swap. No page fallback.
HP_CODE u8* CtrTap_takeHintBottom(u32* serial) {
    if (!__atomic_load_n(&hpSelected, __ATOMIC_ACQUIRE)) return NULL;
    *serial = __atomic_exchange_n(&hpSerial, 0, __ATOMIC_ACQ_REL);
    return *serial == 0u ? NULL : __atomic_load_n(&hpPage, __ATOMIC_ACQUIRE);
}

// Options may borrow the spare only after a held AND pending flip has drained.
// Retarget OPT_SHOWN, before either page is chosen; optPlace itself is unchanged.
HP_CODE u8* CtrTap_optionsShown(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height) {
    for (;;) {
        if (screen == GFX_BOTTOM)
            while (!CtrPacer_screenReady(screen) || !CTR_PP_LEND()) CtrScreens_pacerWaitShown(screen, true); // presentpub lends first
        u8* page = CtrBlank_settledShown(screen, side, width, height);
        // blankSettle can finish an in-flight transfer into a HELD flip.
        // Drain that too, then reselect; never loan a provisional page.
        if (screen != GFX_BOTTOM || CtrPacer_screenReady(screen)) return page;
    }
}

// Reached at the real swap, NOT the queue-finish request that the pacer may hold.
HP_CODE void CtrTap_finalSwap(gfxScreen_t screen, bool stereo) {
    u8* page = screen == GFX_BOTTOM ? __atomic_load_n(&hpPage, __ATOMIC_ACQUIRE) : NULL;
    bool ours = page != NULL;
    if (ours) {
        if (__atomic_exchange_n(&hpTipPainted, false, __ATOMIC_ACQUIRE)) CtrBattletouch_finishTipBottom(page);
        gfxSetDoubleBuffering(screen, true);
    }
    CtrTap_realSwap(screen, stereo);
    if (ours) {
        __atomic_store_n(&hpSerial, 0, __ATOMIC_RELAXED);
        __atomic_store_n(&hpPage, NULL, __ATOMIC_RELEASE);
        // libctru's software front is now the submitted page. CPU-only writers
        // address it; screenReady holds the next transfer until it is displayed.
        if (CtrScreens_pacerGame == GFX_TOP && !CTR_PP_OWNS()) gfxSetDoubleBuffering(screen, false);
    }
}
#endif
