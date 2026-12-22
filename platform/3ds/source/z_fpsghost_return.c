// UNDERTALE: clear the borrowed bottom LCD once when Off takes it back.
#include <3ds.h>
#include <string.h>
#include "ctr_bottomrgb8.h"
#include "ctr_bottom_view.h"

extern uint8_t CtrScreens_game;
void CtrLog_beginConsole(void);
void CtrLog_endConsole(void);
u8* CtrBlank_settledShown(gfxScreen_t, gfx3dSide_t, u16*, u16*);
void CtrBlank_consolesSingle(gfxScreen_t, bool);

__attribute__((noinline, noipa, optimize("Os"), section(".text_fpsghost_return")))
void CtrFpsghost_reclaimOtherOff(void) {
    // Both the setting and the active flip schedule must put the game on top.
    if (CtrScreens_game != GFX_TOP) return;
    unsigned bpp = CtrRgb8_consoleBpp(GFX_BOTTOM);
    if (!bpp) return;
#ifdef ENABLE_WAD16
    CtrLift_forget();
#endif
    CtrLog_beginConsole();
    u16 w = 0, h = 0;
    u8* shown = CtrBlank_settledShown(GFX_BOTTOM, GFX_LEFT, &w, &h);
    CtrBlank_consolesSingle(GFX_BOTTOM, false);
    if (shown != NULL) {
        u32 bytes = (u32)w * h * bpp;
        unsigned draw = CtrArgui_preparedFlags(GFX_BOTTOM, false);
        if (draw) {
            // Clear the large area first, while the old overlay remains intact.
            // The panel is column-major (bottom row first). Reserve only the
            // largest digit and hint crops until the last cache writes, then
            // repaint before the original flush. No flip or refresh wait.
            unsigned columns = draw & 1u ? 78u : 35u;
            unsigned low = draw & 1u ? 12u * bpp : 0u;
            unsigned high = draw & 2u ? 38u * bpp : 0u;
            unsigned pitch = w * bpp;
            memset(shown + columns * pitch, 0, bytes - columns * pitch);
            for (unsigned x = 0; x < columns; ++x)
                memset(shown + x * pitch + low, 0, pitch - low - high);
            for (unsigned x = 0; x < columns; ++x) {
                if (low) memset(shown + x * pitch, 0, low);
                if (high) memset(shown + (x + 1u) * pitch - high, 0, high);
            }
            CtrArgui_paintPrepared(shown, GFX_BOTTOM, bpp == 2);
        } else memset(shown, 0, bytes);
        GSPGPU_FlushDataCache(shown, bytes);
    }
    CtrLog_endConsole();
}
