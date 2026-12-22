// UNDERTALE's white frame is 6 PC pixels / 3 native pixels (menuborder PC captures). Keep the outer 320 x 240
// rectangle, and add its third pixel inward. All framed pages share this copy, including Controls and Legal;
// Credits uses a bare page. As in credclip, the first pixel identifies a framed page. Paint the spare page too,
// so the live counter restores the thicker frame from the same backdrop. No new state or earlier code growth.
// Separate TU: a local callee changes GCC's order of the original optmenu bodies (docs/3ds-hardware.md).
#include <stdint.h>
#include <string.h>

#if defined(ENABLE_WAD16)
#define MENUBORDER_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_menuborder")))
void* CtrMenuborder_copy(void* to, const void* from, size_t bytes);
MENUBORDER_CODE void* CtrMenuborder_copy(void* to, const void* from, size_t bytes) {
    uint16_t* fb = (uint16_t*) from; // optCopyShown's writable spare page; its memcpy ABI is retained
    if (bytes == 320u * 240u * sizeof(*fb) && fb[0] == 0xFFFFu) {
        for (uint32_t x = 2; x < 318; x++) {
            fb[x * 240u + 2u] = fb[x * 240u + 237u] = 0xFFFFu;
        }
        for (uint32_t y = 3; y < 237; y++) {
            fb[2u * 240u + y] = fb[317u * 240u + y] = 0xFFFFu;
        }
    }
    return memcpy(to, from, bytes);
}

#include "ctr_bottomrgb8.h"
extern uint8_t CtrScreens_pacerGame;
extern bool CtrScreens_consolesOnTop;

BOTTOMRGB8_CODE unsigned CtrRgb8_consoleBpp(gfxScreen_t screen) {
    if (screen == CtrScreens_pacerGame) return 0;
    GSPGPU_FramebufferFormat fmt = gfxGetScreenFormat(screen);
    if (fmt == GSP_RGB565_OES) return 2;
    return screen == GFX_BOTTOM && fmt == GSP_BGR8_OES ? 3 : 0;
}

BOTTOMRGB8_CODE Result CtrRgb8_flushMenu(const void* shown, u32 bytes) {
    if (bytes == 320u * 240u * sizeof(u16) && !CtrScreens_consolesOnTop && gfxGetScreenFormat(GFX_BOTTOM) == GSP_BGR8_OES)
        bytes += bytes / 2;
    return GSPGPU_FlushDataCache(shown, bytes);
}

// Only called for an LCD spare. The boot text composed in it stays packed.
static inline u32 bootSpareBytes(u32 packedBytes) {
    if (packedBytes == 320u * 240u * 2u && gfxGetScreenFormat(GFX_BOTTOM) == GSP_BGR8_OES)
        return packedBytes + packedBytes / 2;
    return packedBytes;
}

BOTTOMRGB8_CODE void* CtrRgb8_clearBootSpare(void* fb, int value, size_t packedBytes) {
    return memset(fb, value, bootSpareBytes(packedBytes));
}

BOTTOMRGB8_CODE Result CtrRgb8_flushBootSpare(const void* fb, u32 packedBytes) {
    extern Result CtrBottomPaint_cpuFlush(const void*, u32);
    return CtrBottomPaint_cpuFlush(fb, bootSpareBytes(packedBytes));
}

BOTTOMRGB8_CODE Result CtrRgb8_flushPrinted(const void* fb, u32 packedBytes) {
    extern void* const CtrBottomPaint_logState[5];
    RecursiveLock* lock = CtrBottomPaint_logState[2];
    RecursiveLock_Lock(lock);
    Result result = 0;
    if (CtrRgb8_isBottomPage(fb)) {
        result = CtrRgb8_flushBootSpare(fb, packedBytes);
    } else if (CtrRgb8_isTextPage(fb)) {
        extern Result CtrBottomPaint_cpuFlush(const void*, u32);
        result = CtrBottomPaint_cpuFlush(fb, packedBytes);
    }
    RecursiveLock_Unlock(lock);
    return result;
}

#include "ctr_menu.h"

__attribute__((noipa, optimize("Os")))
void CtrOptmenu_frame565(uint16_t* fb) {
    memset(fb, 0xff, 2u * 240u * sizeof(*fb));
    memset(fb + 2u * 240u, 0, 316u * 240u * sizeof(*fb));
    memset(fb + 318u * 240u, 0xff, 2u * 240u * sizeof(*fb));
    // The backing is column-major. Fill the two inner edges and the help divider.
    for (uint16_t* p = fb + 2u * 240u, *end = fb + 318u * 240u; p != end; p += 240u) {
        p[0] = p[1] = p[238] = p[239] = 0xffffu;
        p[25] = 0xffffu;
    }
}
#endif
