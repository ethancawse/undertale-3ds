// libctru parses the terminal stream and positions its one-based windows.
// Its PrintChar hook handles the physical bottom LCD in its native pixel size.
// Off-screen composition pages and the top text console keep the stock painter.
#ifdef ENABLE_WAD16
#include "ctr_bottomrgb8.h"
#include <citro3d.h>
#include <string.h>

void __real_gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format);
void __wrap_gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format);
PrintConsole* __real_consoleInit(gfxScreen_t screen, PrintConsole* console);
PrintConsole* CtrRgb8_initConsole(gfxScreen_t screen, PrintConsole* console);
void* CtrFpsbox_moveCopy(void* dst, const void* src, size_t bytes);
extern u8 CtrScreens_game;
bool CtrOptmenu_ownsTopPage(const void* page);

void __real_C3D_SyncDisplayTransfer(u32*, u32, u32*, u32, u32);
void __wrap_C3D_SyncDisplayTransfer(u32*, u32, u32*, u32, u32);

// A 240 x 320 LCD capture is the physical bottom screen. Its Split target
// already owns its overlay. Primary captures use the ordinary FPS painter.
BOTTOMRGB8_CODE void CtrRgb8_captureTransfer(u32* input, u32 indim, u32* output, u32 outdim, u32 flags) {
    if (CtrScreens_game == GFX_TOP && outdim == GX_BUFFER_DIM(240u, 320u))
        __real_C3D_SyncDisplayTransfer(input, indim, output, outdim, flags);
    else
        __wrap_C3D_SyncDisplayTransfer(input, indim, output, outdim, flags);
}

// Save B/G in the existing stack strip and R in the inactive top notice strip.
// A null font restores the same scan columns after VBlank.
BOTTOMRGB8_CODE void CtrRgb8_noticeStrip(u8* fb, u16* bg, u8* red, const ConsoleFont* font, const char* message) {
    unsigned end = font ? 8 + 8 * strlen(message) : 0;
    for (unsigned x = 0; x < 320; x++) {
        for (unsigned y = 0; y < 8; y++) {
            u8* p = fb + 3u * (x * 240u + 231u - y);
            unsigned i = x * 8 + y;
            if (font) {
                bg[i] = p[0] | (u16)p[1] << 8;
                red[i] = p[2];
                u8 bits = 0;
                if (x >= 8 && x < end) {
                    unsigned ch = (unsigned char)message[(x - 8) / 8];
                    bits = font->gfx[(ch - font->asciiOffset) * 8 + y];
                }
                memset(p, bits & (0x80u >> (x % 8)) ? 255 : 0, 3);
            } else {
                p[0] = (u8)bg[i];
                p[1] = (u8)(bg[i] >> 8);
                p[2] = red[i];
            }
        }
    }
}

BOTTOMRGB8_CODE void* CtrRgb8_restoreBottomMenu(void* dst, const void* src, size_t bytes) {
    // The previous top page (including its saved copy) and counter repair are packed.
    // Expand in reverse once that restore finishes. The bottom buffer has RGB8 capacity.
    CtrFpsbox_moveCopy(dst, src, bytes);
    if (bytes == 320u * 240u * sizeof(u16)) {
        for (size_t i = bytes / sizeof(u16); i != 0; --i)
            rgb8MenuPixel((u8*)dst + 3 * (i - 1), ((const u16*)dst)[i - 1]);
        // Paint the idle console under its existing flush. An actual Options source page keeps its own painter,
        // even when the Game screen setting has already changed and Options is about to move to the Bottom.
        if (!CtrOptmenu_ownsTopPage(src)) CtrArgui_paintPrepared(dst, GFX_BOTTOM, false);
        GSPGPU_FlushDataCache(dst, bytes + bytes / 2);
    }
    return dst;
}

BOTTOMRGB8_CODE void __wrap_gfxSetScreenFormat(gfxScreen_t screen, GSPGPU_FramebufferFormat format) {
    // consoleInit and both game-screen move paths request the secondary format.
    if (screen == GFX_BOTTOM && format == GSP_RGB565_OES) format = GSP_BGR8_OES;
    __real_gfxSetScreenFormat(screen, format);
}

// Normal, bright and faint text colours from libctru's 24-entry console palette.
static const u16 palette[24] __attribute__((section(".rodata_bottomrgb8"))) = {
    0,0x8000,0x0400,0x8400,0x0010,0x8010,0x0410,0xc618,
    0x8410,0xf800,0x07e0,0xffe0,0x001f,0xf81f,0x07ff,0xffff,
    0,0x4000,0x0200,0x4200,0x0008,0x4008,0x0208,0x630c
};

BOTTOMRGB8_CODE static void rgb8DrawCell(PrintConsole* c, int ch) {
    int x = (c->cursorX + c->windowX - 2) * 8;
    int y = (c->cursorY + c->windowY - 2) * 8;
    int glyph = ch - c->font.asciiOffset;
    if ((unsigned)x > 312 || (unsigned)y > 232 || (unsigned)glyph >= c->font.numChars) return;
    const u8* rows = c->font.gfx + glyph * 8;
    unsigned flags = c->flags;
    unsigned fgBank = flags & (CONSOLE_COLOR_FG_BRIGHT | CONSOLE_COLOR_BOLD) ? 8 :
                      flags & CONSOLE_COLOR_FAINT ? 16 : 0;
    u16 fg = flags & CONSOLE_FG_CUSTOM ? c->fg : palette[(c->fg & 7) + fgBank];
    u16 bg = flags & CONSOLE_BG_CUSTOM ? c->bg : palette[(c->bg & 7) + (flags & CONSOLE_COLOR_BG_BRIGHT ? 8 : 0)];
    u8 colours[2][3];
    unsigned reverse = !!(flags & CONSOLE_COLOR_REVERSE);
    rgb8MenuPixel(colours[reverse], bg);
    rgb8MenuPixel(colours[reverse ^ 1], fg);
    for (int col = 0; col < 8; ++col) {
        u8* dst = (u8*)c->frameBuffer + 3 * ((x + col) * 240 + 239 - y);
        for (int row = 0; row < 8; ++row) {
            unsigned mark = (rows[row] & (0x80u >> col)) ||
                            (row == 7 && (flags & CONSOLE_UNDERLINE)) || (row == 3 && (flags & CONSOLE_CROSSED_OUT));
            memcpy(dst - row * 3, colours[mark], 3);
        }
    }
}

BOTTOMRGB8_CODE static bool rgb8NewRow(PrintConsole* c) {
    if (++c->cursorY <= c->windowHeight) return false;
    c->cursorY = c->windowHeight;
    int left = (c->windowX - 1) * 8, top = (c->windowY - 1) * 8;
    int width = c->windowWidth * 8, height = c->windowHeight * 8;
    if (left < 0 || top < 0 || width <= 0 || height < 8 || left + width > 320 || top + height > 240) return false;
    for (int x = left; x < left + width; ++x) {
        u8* low = (u8*)c->frameBuffer + 3 * (x * 240 + 240 - top - height);
        memmove(low + 24, low, (height - 8) * 3);
    }
    int savedX = c->cursorX;
    for (c->cursorX = 1; c->cursorX <= c->windowWidth; c->cursorX++) rgb8DrawCell(c, ' ');
    c->cursorX = savedX;
    return true;
}

BOTTOMRGB8_CODE static void rgb8PutCell(PrintConsole* c, int ch) {
    if (c->cursorX > c->windowWidth) {
        c->cursorX = 1;
        if (rgb8NewRow(c)) gfxFlushBuffers();
    }
    rgb8DrawCell(c, ch);
    ++c->cursorX;
}

static inline __attribute__((always_inline)) bool rgb8IsShownConsole(const PrintConsole* c) {
    return CtrRgb8_consoleBpp(GFX_BOTTOM) == 3u &&
           (const void*)c->frameBuffer == CtrRgb8_peekShown(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
}

BOTTOMRGB8_CODE static bool rgb8Print(void* context, int ch) {
    PrintConsole* c = context;
    if (!rgb8IsShownConsole(c)) return false;
    switch (ch) {
        case 0: break;
        case '\n': rgb8NewRow(c); // fall through
        case '\r': c->cursorX = 1; gfxFlushBuffers(); break;
        case '\b':
            if (--c->cursorX < 1) {
                if (c->cursorY > 1) { --c->cursorY; c->cursorX = c->windowWidth; }
                else c->cursorX = 1;
            }
            rgb8DrawCell(c, ' ');
            break;
        case '\t':
            if (c->tabSize > 0) {
                int spaces = c->tabSize - (c->cursorX - 1) % c->tabSize;
                while (spaces-- > 0) rgb8PutCell(c, ' ');
            }
            break;
        default: rgb8PutCell(c, ch); break;
    }
    return true;
}

BOTTOMRGB8_CODE bool CtrRgb8_consolePaints(const PrintConsole* console) {
    return console->PrintChar == rgb8Print && rgb8IsShownConsole(console);
}

BOTTOMRGB8_CODE PrintConsole* CtrRgb8_initConsole(gfxScreen_t screen, PrintConsole* console) {
    PrintConsole* c = __real_consoleInit(screen, console);
    if (c != NULL) {
        c->PrintChar = rgb8Print;
        // consoleInit cleared this page using its packed 16-bit painter.
        if (screen == GFX_BOTTOM && c->frameBuffer != NULL) {
            memset(c->frameBuffer, 0, 320u * 240u * 3u);
            GSPGPU_FlushDataCache(c->frameBuffer, 320u * 240u * 3u);
        }
    }
    return c;
}

#define STATS_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_statsline")))
static const char frameTimesTemplate[] __attribute__((section(".rodata_statsline"))) =
    "Step 000.0  Draw 000.0  GPU 000.0 ms";

static STATS_CODE void statsTime(char* field, double ms) {
    // A saturated field still has the same decimal and column positions.
    unsigned tenths = ms >= 999.9 ? 9999u : (unsigned)(ms * 10.0 + 0.5);
    field[4] = '0' + tenths % 10u;
    tenths /= 10u;
    field[2] = '0' + tenths % 10u;
    field[1] = tenths >= 10u ? '0' + tenths / 10u % 10u : ' ';
    field[0] = tenths >= 100u ? '0' + tenths / 100u : ' ';
}

static STATS_CODE void drawFrameTimes(PrintConsole* console, double stepMs, double drawMs) {
    extern bool CtrScreens_consolesOnTop;
    unsigned bpp = CtrRgb8_consoleBpp(CtrScreens_consolesOnTop ? GFX_TOP : GFX_BOTTOM);
    if (!bpp || console->frameBuffer == NULL) return;
    char line[sizeof(frameTimesTemplate)];
    const char* initial = frameTimesTemplate;
    // Keep the template in its appended section instead of GCC's early mergeable strings.
    __asm__("" : "+r"(initial));
    memcpy(line, initial, sizeof(line));
    statsTime(line + 5, stepMs);
    statsTime(line + 17, drawMs);
    // The GPU can overlap the next CPU frame. This is the most recent
    // completed GPU queue's drawing time, as used by the frame pacer.
    statsTime(line + 28, C3D_GetDrawingTime());
    const ConsoleFont* font = &console->font;
    u8* cell = (u8*)console->frameBuffer + (239u - CTR_STATS_LIVE_ROW * 8u) * bpp;
    for (unsigned i = 0; i < sizeof(line) - 1; ++i) {
        const u8* glyph = font->gfx + ((u8)line[i] - font->asciiOffset) * 8u;
        for (unsigned mask = 0x80; mask != 0; mask >>= 1) {
            if (bpp == 3) {
                for (unsigned y = 0; y < 8; ++y) {
                    u8 colour = glyph[y] & mask ? 255 : 0;
                    u8* pixel = cell - y * 3;
                    pixel[0] = pixel[1] = pixel[2] = colour;
                }
            } else {
                for (unsigned y = 0; y < 8; ++y) {
                    ((u16*)cell)[-(int)y] = glyph[y] & mask ? 0xffff : 0;
                }
            }
            cell += 240u * bpp;
        }
    }
}

STATS_CODE void CtrStats_flushFrame(PrintConsole* stats, double stepMs, double drawMs) {
    bool CtrLog_panelTaken(void);
    // Not on a page the game's picture has taken this frame (statslog: ctr_log.c's panel).
    if (stats != NULL && !CtrLog_panelTaken()) drawFrameTimes(stats, stepMs, drawMs);
    extern Result CtrScreens_flushConsoleScreen(const void* bottom, u32 bytes);
    u8* fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    CtrScreens_flushConsoleScreen(fb, GSP_SCREEN_WIDTH * GSP_SCREEN_HEIGHT_BOTTOM * 2u);
}
#endif
