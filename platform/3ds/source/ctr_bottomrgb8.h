#pragma once

// The options console composes a packed 320 x 240 page in the spare buffer.
// Its destination on the physical bottom LCD can be BGR8.
#include <3ds.h>
#include <stddef.h>

#include "ctr_argui_paint.h"

unsigned CtrRgb8_consoleBpp(gfxScreen_t screen);
bool CtrRgb8_consolePaints(const PrintConsole* console);
void* CtrRgb8_restoreBottomMenu(void* dst, const void* src, size_t bytes);
// The counter's and hint's paint (ctr_optmenu.c), each with the paint's own context (ctr_argui_paint.h, fix A'').
void CtrRgb8_paintGlyphBlock(const ArguiPaint* p, size_t first, u16 colour);
void CtrRgb8_captureTransfer(u32* input, u32 indim, u32* output, u32 outdim, u32 flags);
static inline void* rgb8BottomColumnOffset(void* fb, size_t pixels) {
    return (u8*)fb + 3 * pixels;
}
u32 CtrRgb8_invalidateOverlay(ArguiPaint* p, const void* fb, gfxScreen_t screen);
void* CtrRgb8_overlayBuffer(ArguiPaint* p, void* fb, gfxScreen_t screen, unsigned draw, bool secondary);
u8* CtrRgb8_noticeRed(void);
void CtrRgb8_noticeStrip(u8* fb, u16* bg, u8* red, const ConsoleFont* font, const char* message);
void* CtrRgb8_copyMenu(void* shown, const void* spare, size_t bytes);
bool CtrRgb8_menuOwnsPage(const void* shown, const void* spare);
void CtrOptmenu_prepareTop(void* top, const void* shown, const void* spare);
Result CtrRgb8_flushMenu(const void* shown, u32 bytes);
enum { CTR_STATS_LIVE_ROW = 28 };
void CtrStats_flushFrame(PrintConsole* stats, double stepMs, double drawMs);
Result CtrRgb8_flushPrinted(const void* fb, u32 packedBytes);
bool CtrRgb8_isTextPage(const void* fb);
void* CtrRgb8_clearBootSpare(void* fb, int value, size_t packedBytes);
Result CtrRgb8_flushBootSpare(const void* fb, u32 packedBytes);
bool CtrRgb8_isBottomPage(const void* fb);
const u8* CtrRgb8_previewCorrections(const u16* preview, unsigned* count);
u8* CtrRgb8_peekShown(gfxScreen_t screen, gfx3dSide_t side, u16* width, u16* height);

#define BOTTOMRGB8_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_bottomrgb8")))

static inline __attribute__((always_inline)) void rgb8MenuPixel(u8* dst, u16 word) {
    unsigned b = word & 31, g = word >> 5 & 63, r = word >> 11;
    dst[0] = (u8)(b << 3 | b >> 2);
    dst[1] = (u8)(g << 2 | g >> 4);
    dst[2] = (u8)(r << 3 | r >> 2);
}

// Both passes place the native and enlarged previews inside the same 140 x 99
// box. The caption starts at y=192, below the last possible preview row, 187.
static inline __attribute__((always_inline)) u32 rgb8PreviewScale(u32 w, u32 h) {
    u32 k = 1;
    while (k < 4 && w * (k + 1) <= 140 && h + 6 + h * (k + 1) <= 99) k++;
    return k;
}

static inline __attribute__((always_inline)) int rgb8PreviewTop(u32 h, u32 k) {
    u32 total = k > 1 ? h + 6 + k * h : h;
    return 89 + (int)(99 - total) / 2;
}
