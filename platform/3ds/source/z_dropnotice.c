#ifdef ENABLE_WAD16
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define DROP_CODE __attribute__((noinline, section(".text_dropin")))
#define DROP_RO __attribute__((section(".rodata_dropin")))

typedef struct {
    uint16_t mask[94][16];
} DropFont;

static const char dropMainFont[] DROP_RO = "fnt_main";
static const char dropCreditsTitle[] DROP_RO = "Missing credits";
static const char dropUnfamiliar[] DROP_RO =
    "* Modified or unrecognised data.win detected.\n"
    "* Press A to continue.";
static const char dropConfirm[] DROP_RO =
    "* Are you sure you want to continue?\n"
    "* The game may glitch or crash.\n"
    "* Back up your save first.";
static const char dropUnfamiliarFooter[] DROP_RO = "Press B to quit.";
static const char dropConfirmFooter[] DROP_RO = "Press A to continue.\nPress B to quit.";

enum { DROP_BODY_Y = 43, DROP_BODY_LAST_Y = 178, DROP_LINE_HEIGHT = 17, DROP_FOOTER_LAST_Y = 198 };

typedef enum { DROP_WAIT, DROP_FORWARD, DROP_BACK } DropAction;
enum { DROP_CONFIRM_DELAY_MS = 1000 };

static inline const char* dropWarningFooter(bool confirm, uint64_t elapsedMs) {
    return confirm && elapsedMs >= DROP_CONFIRM_DELAY_MS ? dropConfirmFooter : dropUnfamiliarFooter;
}

static DROP_CODE DropAction dropWarningAction(bool confirm, uint64_t elapsedMs, bool aDown, bool bDown,
                                             bool whiteArmed) {
    if (bDown) return DROP_BACK;
    if (aDown && (confirm ? elapsedMs >= DROP_CONFIRM_DELAY_MS : whiteArmed)) return DROP_FORWARD;
    return DROP_WAIT;
}

static DROP_CODE bool dropSameAcceptance(FILE* file, const char* identity, size_t len) {
    // Use the existing fread path so the notice adds no libc text before the late reserve.
    char bytes[128];
    while (len != 0) {
        const size_t count = len < sizeof(bytes) ? len : sizeof(bytes);
        if (fread(bytes, 1, count, file) != count || memcmp(bytes, identity, count) != 0) return false;
        identity += count;
        len -= count;
    }
    return fread(bytes, 1, 1, file) == 0 && !ferror(file);
}

#if !defined(DROPIN_LAYOUT_TEST) || defined(DROPIN_RECEIPT_TEST)
#include <sys/stat.h>
#ifdef __3DS__
#include <3ds/archive.h>
// Use the archive_dev.o already pulled in by appInit, as BxReceipt_open does.
#pragma weak archive_getmtime
#else
int archive_getmtime(const char* path, uint64_t* stamp);
#endif

typedef struct {
    uint64_t size, stamp;
} DropFileIdentity;

static const char dropFontMode[] DROP_RO = "rb";
static const char dropAcceptanceMode[] DROP_RO = "wb";
static const char dropIdentityFormat[] DROP_RO = "%llu %llu %s\n%s\n";

static DROP_CODE bool dropFileIdentity(const char* path, DropFileIdentity* identity) {
#ifdef __3DS__
    if (!archive_getmtime) return false;
#endif
    struct stat st;
    if (stat(path, &st) != 0 || st.st_size < 0) return false;
    identity->size = st.st_size;
    // libctru stat leaves st_mtime at zero on the SD archive.
    return archive_getmtime(path, &identity->stamp) == 0;
}

static DROP_CODE int dropFormatIdentity(char* buffer, size_t capacity, const DropFileIdentity* identity,
                                        const char* kind, const char* path) {
    return snprintf(buffer, capacity, dropIdentityFormat, (unsigned long long)identity->size,
                    (unsigned long long)identity->stamp, kind, path);
}

static DROP_CODE bool dropAccepted(const char* savePath, const char* identity, size_t len) {
    FILE* file = fopen(savePath, dropFontMode);
    if (!file) return false;
    bool same = dropSameAcceptance(file, identity, len);
    return fclose(file) == 0 && same;
}

static DROP_CODE bool dropRemember(const char* savePath, const char* identity, size_t len, const char* path,
                                  const DropFileIdentity* before) {
    DropFileIdentity after;
    if (!dropFileIdentity(path, &after) || before->size != after.size || before->stamp != after.stamp) return false;
    FILE* file = fopen(savePath, dropAcceptanceMode);
    if (!file) return false;
    bool full = fwrite(identity, 1, len, file) == len;
    return fclose(file) == 0 && full;
}
#endif

// DTST v2. The menu pack may have other fonts and trailers after this entry.
static DROP_CODE bool dropReadFont(FILE* file, DropFont* font) {
    uint32_t head[7];
    if (fread(head, 1, sizeof(head), file) != sizeof(head) || head[0] != 0x54535444 ||
        head[1] != 2 || head[6] > 6) return false;
    for (unsigned f = 0; f < head[6]; ++f) {
        uint8_t h[32];
        if (fread(h, 1, sizeof(h), file) != sizeof(h)) return false;
        unsigned rows = h[25], cell = h[26], count = h[27], pcRows = h[28];
        if (!rows || rows > 16 || !cell || cell > 16 || pcRows > 32) return false;
        size_t stride = 6 + 2 * (rows + pcRows);
        if (memcmp(h, dropMainFont, sizeof(dropMainFont)) != 0) {
            if (fseek(file, (long)(count * stride), SEEK_CUR) != 0) return false;
            continue;
        }
        if (rows != 16 || cell != 8 || h[29] != 18) return false;
        bool seen[94] = {false};
        unsigned found = 0;
        for (unsigned g = 0; g < count; ++g) {
            uint8_t record[6 + 2 * (16 + 32)];
            if (fread(record, 1, stride, file) != stride) return false;
            unsigned ch = record[0] | ((unsigned)record[1] << 8);
            if (ch < 33 || ch > 126 || record[4] != 0) continue;
            if (seen[ch - 33] || record[2] > cell || record[3] != 0) return false;
            memcpy(font->mask[ch - 33], record + 6, 2 * rows);
            seen[ch - 33] = true;
            ++found;
        }
        return found == 94;
    }
    return false;
}

// Keep a long path moving through the box even if a component fills a row.
static DROP_CODE size_t dropLine(const char* text, size_t columns) {
    size_t len = 0;
    while (len < columns && text[len] && text[len] != '\n') ++len;
    if (len < columns || !text[len] || text[len] == '\n' || text[len] == ' ') return len;
    size_t word = len;
    while (word && text[word] != ' ' && text[word] != '/') --word;
    return word ? word + (text[word] == '/') : len;
}

static DROP_CODE const char* dropCreditsPath(const char* key) {
    size_t titleLen = sizeof(dropCreditsTitle) - 1;
    if (!key || strncmp(key, dropCreditsTitle, titleLen) != 0 ||
        key[titleLen] != ':' || key[titleLen + 1] != ' ') return NULL;
    return key + titleLen + 2;
}

#ifndef DROPIN_LAYOUT_TEST
#include <3ds.h>
#include <errno.h>
#include <stdlib.h>
#include "ctr_benchromfs.h"
#include "ctr_data_version.h"
#include "ctr_drop_notice.h"
#include "ctr_file_system.h"
#include "ctr_log.h"
#include "ctr_notice.h"
#include "ctr_safe_save.h"
#include "ctr_watchdog.h"
#include "data_win.h"
#include "log.h"

void CtrMain_fatalScreen(const char*, ...) __attribute__((noreturn));
void CtrMain_exitAfterScreen(void) __attribute__((noreturn));
bool CtrDrop_isUnattended(void);
void __real_gfxScreenSwapBuffers(gfxScreen_t screen, bool stereo);
const char* __real_CtrNotice_first(void);
void CtrFirstboot_packRun(const DataWin* dataWin);
void CtrDrop_packRun(const DataWin* dataWin);
void CtrDrop_confirmData(const char* kind, const char* path, const char* advice);
void CtrDrop_confirmDataPaused(const char* kind, const char* path, const char* advice);
void CtrDrop_loadscreenPause(bool paused);
void CtrLoadscreen_bootNotice(bool show); // z_loadscreen.c: the load's clock skips the page; CtrDimlight_bootNotice
bool CtrPacer_screenReady(gfxScreen_t screen);
void dropBeginConsole(void) __asm__("dropNoticeBegin");
void dropEndConsole(void) __asm__("dropNoticeEnd");
const char* dropArmedFooter(const char*, u64) __asm__("dropWarningArmedFooter");
CtrDataVersionResult CtrDrop_checkVersion(const char* path, const char* game, const char* part,
                                          const char* cachePath, void (*progress)(void), bool* cached, char digest[65]);

static const char dropTitle[] DROP_RO = CTRPORT_GAME_TITLE;
static const char dropMissing[] DROP_RO = "* data.win is missing. Copy it from the PC game.";
static const char dropQuit[] DROP_RO = "Press START to quit.";
static const char dropContinue[] DROP_RO = "Press A to continue.";
static const char dropRomfs[] DROP_RO = "romfs";
static const char dropFontPath[] DROP_RO = "romfs:/fonts/undertale.dtst";
static const char dropReadError[] DROP_RO = "data.win could not be read.\nCopy data.win to the SD card again.\n%s\n";
static const char dropDismissError[] DROP_RO = "Notice: could not remember dismissal in " CTRPORT_GAME_DIR "/settings.ini\n";
static const uint32_t dropRed[] DROP_RO = {
    [GSP_RGBA8_OES] = 0xff0000ff, [GSP_BGR8_OES] = 0x00ff0000, [GSP_RGB565_OES] = 0xf800,
    [GSP_RGB5_A1_OES] = 0xf801, [GSP_RGBA4_OES] = 0xf00f,
};
static const char dropAcceptancePath[] DROP_RO = "%s.accepted";
static const char dropAcceptanceError[] DROP_RO = "Setup notice: could not remember data.win confirmation\n";
static const char dropUnattendedWarning[] DROP_RO = "Setup notice skipped on unattended run: %s\n";
static const char dropNoticeBreaks[] DROP_RO = "\r\n";
static const char dropPageError[] DROP_RO = "Setup notice: no memory for an off-screen page (%u bytes)\n";
static const char dropDisplayError[] DROP_RO = "Setup notice could not be displayed.\n%s\n%s\n%s\n";
static const char dropEmpty[] DROP_RO = "";
static const char dropAudioPackage[] DROP_RO = "Bundled audio data could not load.";
static const char dropAudioRepair[] DROP_RO =
    "Copy the app to the SD card again,\nor reinstall from a fresh download.";
static char* dropReceiptPath __attribute__((section(".bss.dropin")));

typedef struct {
    uint8_t* pixels;
    uint32_t ink;
    int width, xScale, bpp;
} DropCanvas;

// A screen's page, composed off the LCD, and what it shows (format, width, font, texts, red).
typedef struct {
    uint8_t* pixels;
    size_t size;
    uintptr_t shows[8];
} DropPage;
static DropPage dropPages[2] __attribute__((section(".bss.dropin")));

static DROP_CODE void dropPixel(const DropCanvas* canvas, int x, int y) {
    if ((unsigned)x >= (unsigned)canvas->width || (unsigned)y >= 240) return;
    uint8_t* pixel = canvas->pixels + ((x * canvas->xScale) * 240 + 239 - y) * canvas->bpp;
    for (int i = 0; i < canvas->xScale; ++i, pixel += 240 * canvas->bpp)
        memcpy(pixel, &canvas->ink, canvas->bpp);
}

static DROP_CODE void dropLetters(const DropCanvas* canvas, const DropFont* font,
                                  int x, int y, const char* text, size_t len, int scale) {
    const ConsoleFont* fallback = font ? NULL : &consoleGetDefault()->font;
    const int advance = (font ? 9 : 8) * scale;
    for (size_t i = 0; i < len; ++i, x += advance) {
        unsigned ch = (unsigned char)text[i];
        if (ch < 33 || ch > 126) continue;
        for (int row = 0; row < (font ? 16 : 8); ++row) {
            unsigned bits = font ? font->mask[ch - 33][row] :
                fallback->gfx[(ch - fallback->asciiOffset) * 8 + row];
            for (int col = 0; col < 8; ++col) {
                if (!(bits & (font ? (1u << col) : (128u >> col)))) continue;
                for (int dy = 0; dy < scale; ++dy)
                    for (int dx = 0; dx < scale; ++dx)
                        dropPixel(canvas, x + col * scale + dx, y + row * scale + dy);
            }
        }
    }
}

static DROP_CODE int dropParagraph(const DropCanvas* canvas, const DropFont* font, const char* text,
                                   int y, int lastY) {
    const size_t columns = 288 / (font ? 9 : 8);
    while (text && *text && y <= lastY) {
        size_t len = dropLine(text, columns);
        dropLetters(canvas, font, 16, y, text, len, 1);
        y += DROP_LINE_HEIGHT;
        text += len;
        if (*text == ' ' || *text == '\n') ++text;
    }
    return y;
}

static DROP_CODE void dropPaint(const DropCanvas* canvas, size_t bytes, bool top, const DropFont* font,
                                const char* message, const char* path, const char* advice, const char* prompt) {
    memset(canvas->pixels, 0, bytes);
    if (message && top) {
        const size_t len = sizeof(dropTitle) - 1;
        const int width = (int)len * (font ? 18 : 16);
        dropLetters(canvas, font, (canvas->width - width) / 2, font ? 104 : 112, dropTitle, len, 2);
    } else if (message) {
        for (int x = 7; x < 313; ++x) {
            dropPixel(canvas, x, 25);
            dropPixel(canvas, x, 26);
            dropPixel(canvas, x, 221);
            dropPixel(canvas, x, 222);
        }
        for (int y = 25; y <= 222; ++y) {
            dropPixel(canvas, 7, y);
            dropPixel(canvas, 8, y);
            dropPixel(canvas, 311, y);
            dropPixel(canvas, 312, y);
        }
        int y = dropParagraph(canvas, font, message, DROP_BODY_Y, DROP_BODY_LAST_Y);
        y = dropParagraph(canvas, font, path, y + 8, DROP_BODY_LAST_Y);
        dropParagraph(canvas, font, advice, y + 8, DROP_BODY_LAST_Y);
        if (prompt) {
            int footerY = DROP_FOOTER_LAST_Y - (strchr(prompt, '\n') ? DROP_LINE_HEIGHT : 0);
            dropParagraph(canvas, font, prompt, footerY, DROP_FOOTER_LAST_Y);
        }
    }
}

static DROP_CODE void dropWaitVBlank(gfxScreen_t screen) {
    gspWaitForEvent(screen == GFX_TOP ? GSPGPU_EVENT_VBlank0 : GSPGPU_EVENT_VBlank1, true);
}

// Like z_scanout.c: unlike libctru's current index, these registers describe what the LCD is reading.
static DROP_CODE u32 dropScanned(gfxScreen_t screen) {
    u32 regs[5];
    if (R_FAILED(GSPGPU_ReadHWRegs(screen == GFX_TOP ? 0x400468u : 0x400568u, regs, sizeof(regs)))) return 0;
    return regs[regs[4] & 1u];
}

static DROP_CODE bool dropWaitDisplay(gfxScreen_t screen, u32 want) {
    // Drain any held/submitted flip and, when requested, wait for the physical LCD to show the new page.
    for (unsigned i = 0; ; ++i) {
        if (CtrPacer_screenReady(screen) && (!want || dropScanned(screen) == want)) return true;
        if (i == 3) return false;
        dropWaitVBlank(screen);
    }
}

// The console's single buffer may be on the LCD. Never clear it and draw glyphs in place. Preserve the hidden
// boot-log page: compose into scratch and copy the whole image at that screen's vblank. A proven spare paints directly.
static DROP_CODE u32 dropShowScreen(gfxScreen_t screen, bool stereo, const DropFont* font, const char* message,
                                    const char* path, const char* advice, const char* prompt, bool red) {
    if (!dropWaitDisplay(screen, 0)) return 0;
    u16 rows, columns;
    uint8_t* target = gfxGetFramebuffer(screen, GFX_LEFT, &rows, &columns);
    uint8_t* right = stereo ? gfxGetFramebuffer(screen, GFX_RIGHT, NULL, NULL) : NULL;
    GSPGPU_FramebufferFormat format = gfxGetScreenFormat(screen);
    if (!target || (stereo && !right) || rows != 240 || (columns != 320 && columns != 400 && columns != 800) ||
        (unsigned)format >= sizeof(dropRed) / sizeof(dropRed[0])) return 0;
    u32 physical = osConvertVirtToPhys(target);
    u32 scanned = dropScanned(screen);
    if (!physical || !scanned) return 0;
    int bpp = format == GSP_RGBA8_OES ? 4 : format == GSP_BGR8_OES ? 3 : 2;
    size_t bytes = (size_t)rows * columns * bpp;
    DropCanvas canvas = {target, red ? dropRed[format] : UINT32_MAX,
                         columns == 800 ? 400 : columns, columns == 800 ? 2 : 1, bpp};
    if (physical == scanned) {
        DropPage* page = &dropPages[screen == GFX_TOP ? 0 : 1];
        if (page->size != bytes) {
            free(page->pixels);
            page->pixels = malloc(bytes);
            page->size = page->pixels ? bytes : 0;
            if (!page->pixels) {
                logWarn(dropPageError, (unsigned)bytes);
                return 0;
            }
            memset(page->shows, 0, sizeof(page->shows));
        }
        const uintptr_t shows[8] = {(uintptr_t)format + 1, columns, (uintptr_t)font, (uintptr_t)message,
                                    (uintptr_t)path, (uintptr_t)advice, (uintptr_t)prompt, red};
        if (memcmp(page->shows, shows, sizeof(shows)) != 0) {
            canvas.pixels = page->pixels;
            dropPaint(&canvas, bytes, screen == GFX_TOP, font, message, path, advice, prompt);
            memcpy(page->shows, shows, sizeof(shows));
        }
        dropWaitVBlank(screen);
        memcpy(target, page->pixels, bytes);
        if (stereo) memcpy(right, page->pixels, bytes);
    } else {
        dropPaint(&canvas, bytes, screen == GFX_TOP, font, message, path, advice, prompt);
        if (stereo) {
            // The image is the same for both eyes; the left spare holds the completed page.
            memcpy(right, target, bytes);
        }
    }
    if (R_FAILED(GSPGPU_FlushDataCache(target, bytes)) ||
        (stereo && R_FAILED(GSPGPU_FlushDataCache(right, bytes)))) return 0;
    __real_gfxScreenSwapBuffers(screen, stereo);
    return physical;
}

static DROP_CODE void dropReleasePages(void) {
    for (size_t i = 0; i < sizeof(dropPages) / sizeof(dropPages[0]); ++i) {
        free(dropPages[i].pixels);
        memset(&dropPages[i], 0, sizeof(dropPages[i]));
    }
}

static DROP_CODE bool dropPresent(const DropFont* font, const char* message, const char* path,
                                  const char* advice, const char* prompt, bool red) {
    u32 top = dropShowScreen(GFX_TOP, gfxIs3D(), font, message, path, advice, prompt, red);
    if (!top) return false;
    u32 bottom = dropShowScreen(GFX_BOTTOM, false, font, message, path, advice, prompt, red);
    // Do not start a page's timer or accept input until BOTH pages have actually reached the LCD.
    bool topShown = dropWaitDisplay(GFX_TOP, top);
    return bottom && dropWaitDisplay(GFX_BOTTOM, bottom) && topShown;
}

static DROP_CODE void dropDisplayFailed(const char* message, const char* path, const char* advice) {
    CtrMain_fatalScreen(dropDisplayError, message, path ? path : dropEmpty, advice ? advice : dropEmpty);
}

static DROP_CODE DropFont* dropOpenFont(void) {
    DropFont* font = NULL;
    if (R_SUCCEEDED(CtrRomfs_init(dropRomfs))) {
        FILE* file = fopen(dropFontPath, dropFontMode);
        if (file) {
            font = malloc(sizeof(*font));
            if (font && !dropReadFont(file, font)) {
                free(font);
                font = NULL;
            }
            fclose(file);
        }
    }
    return font;
}

static DROP_CODE bool dropShow(const char* message, const char* path, const char* advice,
                              const char* prompt, u32 button, bool unattended) {
    DropFont* font = dropOpenFont();
    bool pressed = false, displayed = true;
    u64 shownAt = 0;
    dropBeginConsole();
    while (aptMainLoop()) {
        CtrWatchdog_mark(dropTitle);
        displayed = dropPresent(font, message, path, advice, prompt, false);
        if (!displayed) break;
        if (!shownAt) shownAt = osGetTime();
        hidScanInput();
        pressed = (hidKeysDown() & button) != 0;
        if (pressed || (unattended && osGetTime() - shownAt > 10000)) break;
    }
    if (pressed && button == KEY_A) {
        displayed = dropPresent(NULL, NULL, NULL, NULL, NULL, false) &&
                    dropPresent(NULL, NULL, NULL, NULL, NULL, false);
    }
    dropReleasePages();
    dropEndConsole();
    free(font);
    if (!displayed) dropDisplayFailed(message, path, advice);
    return pressed;
}

static DROP_CODE bool dropShowUnfamiliar(void) {
    DropFont* font = dropOpenFont();
    bool confirm = false, accepted = false, whiteArmed = false, displayed = true;
    u64 shownAt = 0;
    dropBeginConsole();
    while (aptMainLoop()) {
        CtrWatchdog_mark(dropTitle);
        const u64 elapsed = shownAt ? osGetTime() - shownAt : 0;
        displayed = dropPresent(font, confirm ? dropConfirm : dropUnfamiliar, NULL, NULL,
                                dropArmedFooter(confirm ? dropConfirmFooter : dropUnfamiliarFooter, elapsed), confirm);
        if (!displayed) break;
        if (!shownAt) shownAt = osGetTime();
        hidScanInput();
        const u32 down = hidKeysDown();
        DropAction action = dropWarningAction(confirm, elapsed, down & KEY_A, down & KEY_B, whiteArmed);
        // A held before the white page cannot count as a new press.
        if (!confirm && !whiteArmed) whiteArmed = !(hidKeysHeld() & KEY_A);
        if (action == DROP_BACK) break;
        if (action == DROP_FORWARD) {
            if (confirm) {
                accepted = true;
                break;
            }
            confirm = true;
            shownAt = 0;
        }
    }
    if (accepted) {
        displayed = dropPresent(NULL, NULL, NULL, NULL, NULL, false) &&
                    dropPresent(NULL, NULL, NULL, NULL, NULL, false);
    }
    dropReleasePages();
    dropEndConsole();
    free(font);
    if (!displayed) dropDisplayFailed(confirm ? dropConfirm : dropUnfamiliar, NULL, NULL);
    return accepted;
}

DROP_CODE void CtrDrop_missing(const char* format, const char* path) {
    struct stat st;
    // main's existence check also returns false on I/O failure.
    if (stat(path, &st) == 0 || errno != ENOENT) CtrMain_fatalScreen(dropReadError, path);
    CtrWatchdog_stop();
    CtrLog_setConsoleEnabled(false);
    logError(format, path);
    CtrLog_flush();
    dropShow(dropMissing, path, NULL, dropQuit, KEY_START, CtrDrop_isUnattended());
    CtrMain_exitAfterScreen();
}

DROP_CODE void CtrDrop_badAudioPackage(const char* path) {
    CtrDrop_loadscreenPause(true);
    CtrWatchdog_stop();
    CtrLog_setConsoleEnabled(false);
    logError("%s %s\n%s\n", dropAudioPackage, path, dropAudioRepair);
    CtrLog_flush();
    dropShow(dropAudioPackage, path, dropAudioRepair, dropQuit, KEY_START, CtrDrop_isUnattended());
    CtrMain_exitAfterScreen();
}

static DROP_CODE void dropPendingCredits(void) {
    const char* path = dropCreditsPath(__real_CtrNotice_first());
    if (path) {
        const bool unattended = CtrDrop_isUnattended();
        if (!unattended && !dropShow(dropCreditsTitle, path, CtrNotice_advice(), dropContinue, KEY_A, false))
            CtrMain_exitAfterScreen();
        if (!CtrNotice_dismiss(!unattended)) logWarn(dropDismissError);
    }
}

static const char* const dropSaveTitle[2] = {"Save backup restored", "Damaged save"};
static const char* const dropSaveAdvice[2] = {
    "Your save was damaged or missing, so its backup was used. Your most recent SAVE may be lost.",
    "There is no good backup, so it may not load. If you have a copy on your PC, copy it here again.",
};
static const char dropSaveSlow[] DROP_RO =
    "Files: UNEXPECTED: the saves were not read within 3 s, so this start did not check them for damage\n";
enum { DROP_SAVE_POLL_MS = 10, DROP_SAVE_POLLS = 300 };

// Called before the game's first read of a save. A restored backup is told once: the next start finds a whole file. A
// damaged save with no backup is told at each start until it is saved over or replaced.
DROP_CODE void CtrDrop_checkSaves(FileSystem* saves) {
    bool read = CtrFileSystem_savesRead(saves);
    if (!read) {
        // A slow card. HOME, sleep and Close still work here, and a card that never answers only costs the check: a
        // SAVE still keeps the backup of a damaged file.
        CtrDrop_loadscreenPause(true);
        for (int i = 0; !read && i < DROP_SAVE_POLLS; ++i) {
            if (!aptMainLoop()) CtrMain_exitAfterScreen();
            CtrWatchdog_mark(dropTitle);
            svcSleepThread(DROP_SAVE_POLL_MS * 1000000ll);
            read = CtrFileSystem_savesRead(saves);
        }
        CtrDrop_loadscreenPause(false);
    }
    if (read) CtrFileSystem_checkSaves(saves);
    else logWarn(dropSaveSlow);
    for (int kind = 0; kind < 2; ++kind) {
        const unsigned files = CtrSafeSave_notice[kind];
        CtrSafeSave_notice[kind] = 0;
        if (!files) continue;
        if (CtrDrop_isUnattended()) {
            logWarn(dropUnattendedWarning, dropSaveTitle[kind]);
            continue;
        }
        char path[128] = CTRPORT_GAME_DIR "/saves/";
        const char* separator = "";
        for (int i = 0; i < CTR_SAVE_FILES; ++i) {
            if (!(files & (1u << i))) continue;
            size_t length = strlen(path);
            snprintf(path + length, sizeof(path) - length, "%s%s", separator, CtrSafeSave_names[i]);
            separator = ", ";
        }
        CtrDrop_loadscreenPause(true);
        // Without its device, one file's path fits a row.
        if (!dropShow(dropSaveTitle[kind], strchr(path, '/'), dropSaveAdvice[kind], dropContinue, KEY_A, false))
            CtrMain_exitAfterScreen();
        CtrDrop_loadscreenPause(false);
    }
}

// Retarget the existing version check without changing its arguments. Unknown data reaches confirmData
// synchronously after the version check, unless a corrective stop exits first.
DROP_CODE CtrDataVersionResult CtrDrop_checkVersion(const char* path, const char* game, const char* part,
                                                    const char* cachePath, void (*progress)(void), bool* cached,
                                                    char digest[65]) {
    CtrDataVersionResult result = CtrDataVersion_check(path, game, part, cachePath, progress, cached, digest);
    free(dropReceiptPath);
    dropReceiptPath = result == CTR_DATA_UNKNOWN ? strdup(cachePath) : NULL;
    return result;
}

// A second confirmation is required for readable unfamiliar
// files. Unreadable and exact opposite-store copies take their earlier stops.
DROP_CODE void CtrDrop_confirmData(const char* kind, const char* path, const char* advice) {
    (void)advice;
    char* receipt = dropReceiptPath;
    dropReceiptPath = NULL;
    if (CtrDrop_isUnattended()) {
        free(receipt);
        logWarn(dropUnattendedWarning, kind);
        dropPendingCredits();
        return;
    }

    char savePath[1040], identity[1280];
    DropFileIdentity before;
    int length = 0;
    if (receipt && dropFileIdentity(path, &before) && !strpbrk(path, dropNoticeBreaks)) {
        int nameLength = snprintf(savePath, sizeof(savePath), dropAcceptancePath, receipt);
        if (nameLength > 0 && (size_t)nameLength < sizeof(savePath))
            length = dropFormatIdentity(identity, sizeof(identity), &before, kind, path);
    }
    free(receipt);
    const bool canRemember = length > 0 && (size_t)length < sizeof(identity);
    if (!canRemember || !dropAccepted(savePath, identity, length)) {
        if (!dropShowUnfamiliar()) CtrMain_exitAfterScreen();
        if (!canRemember || !dropRemember(savePath, identity, length, path, &before)) logWarn(dropAcceptanceError);
    }
    // The preflight can also have posted a credits notice. Handle it in the
    // themed renderer before main's generic unknown-data queue drain.
    dropPendingCredits();
}

// Called after data preflight and bytecode validation. The loading screen is
// already paused here, including when the texture cache is complete.
DROP_CODE void CtrDrop_packRun(const DataWin* dataWin) {
    dropPendingCredits();
    CtrFirstboot_packRun(dataWin);
}

__attribute__((noinline, used, section(".text_uifix4"))) static void dropNoticeBegin(void) {
    CtrLoadscreen_bootNotice(true);
    CtrLog_beginConsole();
}

__attribute__((noinline, used, section(".text_uifix4"))) static void dropNoticeEnd(void) {
    CtrLog_endConsole();
    CtrLoadscreen_bootNotice(false);
}

__attribute__((noinline, section(".text_uifix4")))
void CtrDrop_confirmDataPaused(const char* kind, const char* path, const char* advice) {
    CtrDrop_loadscreenPause(true);
    // If a page requests shutdown, keep the loader paused through graphics teardown.
    CtrDrop_confirmData(kind, path, advice);
    CtrDrop_loadscreenPause(false);
}

__attribute__((noinline, used, section(".text_uifix4")))
static const char* dropWarningArmedFooter(const char* footer, u64 elapsed) {
    return dropWarningFooter(footer == dropConfirmFooter, elapsed);
}
#endif
#endif
