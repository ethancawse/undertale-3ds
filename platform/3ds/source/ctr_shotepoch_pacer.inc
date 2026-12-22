// Included at the end of ctr_frame_pacer.c in non-public UNDERTALE bench/dev builds.
// Existing bottomflip counters already count both screens, including kept flips.
// Snapshot them; do not add another callback, flip, wait or publication counter.
#include "ctr_shotepoch.h"
#define SE_PACER __attribute__((noinline, noipa, optimize("Os"), section(".text_shotepoch")))

SE_PACER void CtrShotepoch_snapshot(gfxScreen_t screen, CtrShotepoch* out) {
    extern __typeof__(pace) epochPace __asm__("pace");
    *out = (CtrShotepoch){0};
    if ((unsigned)screen >= 2u) return;
    const bool lockReady = epochPace.ready;
    if (lockReady) LightLock_Lock(&epochPace.lock);
    CtrBfState* b = bfReady();
    if (b != NULL) {
        out->publication = __atomic_load_n(&b->seq[screen], __ATOMIC_ACQUIRE);
        out->observed = b->seen[screen];
        out->publicationValid = true;
    }
    out->held = epochPace.holding && (screen == GFX_TOP ? epochPace.heldTop : epochPace.heldBottom);
    out->pending = gspIsPresentPending(screen);
    out->vblank = vblankCount();
    if (lockReady) LightLock_Unlock(&epochPace.lock);
}
