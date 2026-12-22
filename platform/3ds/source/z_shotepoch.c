// Non-public UNDERTALE capture only. The renderer's old bodies stay intact; in lab builds its capture notice asks
// CtrShotepoch_record and CtrShotepoch_settle (below).
#ifndef CTRPORT_SHOTEPOCH_HOST
#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ctr_frame_pacer.h"
#include "ctr_bottomrgb8.h"
#include "ctr_log.h"
#include "ctr_shot_name.h"
#include "log.h"
#include "runner.h"
#endif
#include "ctr_shotepoch.h"
#include "ctr_shotepoch_capture.h"
#define SE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_shotepoch")))
#define SE_CONST __attribute__((section(".rodata_shotepoch"), aligned(4)))
extern bool CtrScreens_onBottom;
extern bool CtrScreens_otherOff;
static const char topName[] SE_CONST = "top";
static const char rightName[] SE_CONST = "right";
static const char bottomName[] SE_CONST = "bottom";
static const char targetName[] SE_CONST = "target";
static const char shownName[] SE_CONST = "shown";
static const char rgb8Name[] SE_CONST = "rgb8";
static const char rgb565Name[] SE_CONST = "rgb565";
// The own field: the Bottom's ownership (sent, or CtrRenderer_shotBottom's reason: a kept pass sends no Bottom, so it
// reads unsent), unchecked for the Top, or why a target was not copied after all.
static const char sentName[] SE_CONST = "sent";
static const char uncheckedName[] SE_CONST = "unchecked";
static const char noneName[] SE_CONST = "none";
static const char sizeName[] SE_CONST = "size";
static const char oomName[] SE_CONST = "linear-oom";
// render-target-v1 excludes CPU framebuffer painters; never an LCD/painter witness.
static const char targetClass[] SE_CONST = "render-target-v1";
static const char oldTargetClass[] SE_CONST = "legacy-target-v0";
static const char oldShownClass[] SE_CONST = "legacy-shown-v0";
static const char oomRefusal[] SE_CONST =
    "[shotepoch-refused] frame %lu screen %s reason linear-oom\n";
static const char pathFormat[] SE_CONST = "%s/%s_%05d%s.bmp";
static const char lineFormat[] SE_CONST =
    "[shotepoch] frame %lu screen %s source %s class %s pub %lu seen %lu pv %u "
    "held %u pending %u vblank %lu bytes %lu free %lu/%lu gx_us %lu file %s own %s%s\n";
typedef struct {
    const char* directory;
    const char* suffix;
    uint32_t frame;
    bool legacy;
} ShotContext;

// Keep dimensions out of the address-taken u16 framebuffer outputs. Otherwise
// stores through bmp make the compiler reload them and rebuild indices per pixel.
// This is the old rotation/expansion, with O2 as in the renderer's capture loop. replicate: RGB565 to 8 bits by bit
// replication, (v<<3)|(v>>2) and (v<<2)|(v>>4), so 0xFFFF is (255,255,255) in an 8-bit viewer; displayed pairs use it.
// Without it the shift-only expansion (0xFFFF reads 248,252,248) stays, for the target classes' stored references.
static __attribute__((noinline, noipa, optimize("O2"), section(".text_shotepoch")))
void shotepochPixels(uint8_t* bmp, uint32_t rowBytes, const uint8_t* fb,
                     int32_t width, int32_t height, bool rgb565, bool replicate) {
    for (int32_t y=0; y<height; y++) {
        uint8_t* row = bmp+54+(size_t)(height-1-y)*rowBytes;
        for (int32_t x=0; x<width; x++) {
            size_t i = (size_t)x*height+(height-1-y);
            if (rgb565) {
                uint16_t p = ((const uint16_t*)fb)[i];
                uint8_t b = (uint8_t)((p&31)<<3), g = (uint8_t)(((p>>5)&63)<<2), r = (uint8_t)((p>>11)<<3);
                if (replicate) { b |= b>>5; g |= g>>6; r |= r>>5; }
                row[x*3] = b; row[x*3+1] = g; row[x*3+2] = r;
            } else {
                row[x*3] = fb[i*3]; row[x*3+1] = fb[i*3+1]; row[x*3+2] = fb[i*3+2];
            }
        }
    }
}

static SE_CODE bool saveScreen(const ShotContext* c, gfxScreen_t screen, gfx3dSide_t side,
                              C3D_RenderTarget* target, const char* name, const char* owner) {
    CtrShotepoch epoch;
    CtrShotepoch_snapshot(screen, &epoch);
    bool rgb565 = gfxGetScreenFormat(screen) == GSP_RGB565_OES;
#if defined(CTRPORT_DRAWPATH) && defined(ENABLE_WAD16)
    // A discarded GPU frame can leave cleared or partial offscreen targets.
    // The physical LCDs retained their preceding publication.
    extern bool CtrGpu_lastPassKeptScreens;
    if (CtrGpu_lastPassKeptScreens) target = NULL;
#endif
    bool own = !c->legacy && target != NULL && target->frameBuf.width == 240 &&
               (screen == GFX_BOTTOM ? target->frameBuf.height == 320 :
                (target->frameBuf.height == 400 || target->frameBuf.height == 800));
    u16 w, h;
    const uint8_t* fb = NULL;
    if (own) {
        w = target->frameBuf.width; h = target->frameBuf.height;
    } else {
        // These are the existing game-on-bottom / CPU-console paths.
        fb = CtrRgb8_peekShown(screen, side, &w, &h);
        if (fb == NULL || w != 240) return false;
    }
    size_t before = linearSpaceFree(), during = before, bytes = 0;
    uint32_t us = 0;
    uint8_t* copy = NULL;
    bool eligible = own || (c->legacy && target != NULL && !rgb565 &&
        target->frameBuf.width == w && target->frameBuf.height == h);
    if (eligible) {
        bytes = (size_t)w * h * (rgb565 ? 2u : 3u);
        copy = linearAlloc(bytes);
        if (copy != NULL) {
            during = linearSpaceFree();
            uint64_t start = svcGetSystemTick();
            GSPGPU_FlushDataCache(copy, (u32)bytes);
            CtrRgb8_captureTransfer((u32*)target->frameBuf.colorBuf, GX_BUFFER_DIM(w,h),
                (u32*)copy, GX_BUFFER_DIM(w,h),
                rgb565 ? CtrShotepoch_access.rgb565Flags : CtrShotepoch_access.rgb8Flags);
            us = (uint32_t)((svcGetSystemTick()-start)*1000000u/SYSCLOCK_ARM11);
            fb = copy;
        } else if (own) {
            CtrLog_infoFile(oomRefusal,(unsigned long)c->frame,name);
            return false;
        }
    }
    if (target != NULL && copy == NULL) owner = eligible ? oomName : rgb565 && c->legacy ? rgb565Name : sizeName;
    bool copied = copy != NULL;
    const char* kind = copied ? (own ? targetClass : oldTargetClass) : oldShownClass;
    bool console = screen == GFX_BOTTOM && (c->legacy || !copied);
    if (console) CtrLog_beginConsole();
    GSPGPU_InvalidateDataCache((void*)fb, (u32)w*h*(rgb565 ? 2u : 3u));
    uint32_t rowBytes, fileBytes;
    uint8_t* bmp = CtrShotepoch_io.bmp(h,w,&rowBytes,&fileBytes);
    shotepochPixels(bmp,rowBytes,fb,h,w,rgb565,false);
    if (console) CtrLog_endConsole();
    if (copy != NULL) linearFree(copy);
    char path[320];
    CtrShotName_format(path,sizeof(path),pathFormat,c->directory,name,(int)c->frame,c->suffix);
    bool ok = CtrShotepoch_io.write(path,bmp,fileBytes);
    free(bmp);
    if (ok) CtrLog_infoFile(lineFormat,(unsigned long)c->frame,name,copied ? targetName : shownName,kind,
        (unsigned long)epoch.publication,(unsigned long)epoch.observed,(unsigned)epoch.publicationValid,
        (unsigned)epoch.held,(unsigned)epoch.pending,(unsigned long)epoch.vblank,
        (unsigned long)(copied ? bytes : 0),(unsigned long)before,(unsigned long)during,(unsigned long)us,
        strrchr(path,'/') + 1,owner,copied ? "" : " buffering restored");
    return ok;
}

// The Bottom, with the game on either screen: its target only when it owns the last frame's Bottom picture, by the
// release capture's own rule (CtrRenderer_shotBottom). The fallback is the software-selected page, not LCD evidence
// for the frame or for a pair.
static __attribute__((noipa, optimize("Os"), section(".text_drawsnap_off")))
bool saveBottomScreen(const ShotContext* c, void* renderer) {
    const char* why;
    C3D_RenderTarget* target = CtrRenderer_shotBottom(renderer, &why);
    return saveScreen(c, GFX_BOTTOM, GFX_LEFT, target, bottomName, why != NULL ? why : sentName);
}

// Displayed pairs (lab capture only): with a shotpair.txt in the screenshot folder, each capture
// call (one per present of an asked frame, so every pass of a held frame) saves the two pictures the LCDs show
// together instead of the targets. Latch the first valid pair of publications without a pending or held present.
// Pending can clear before the Bottom VBlank callback updates either observer. Give that callback only the unused
// part of the same PAIR_POLLS budget, never substituting a later publication. Both observations must match the
// latch before and after copying both shown pages under the console lock. The files carry the pair's sequence after the
// frame (top_00246_q000213.bmp, bottom_00246_q000213.bmp) and one [shotpair] line names both screens' epochs and page
// formats (fmt top/bottom, rgb8 or rgb565; dec rep565: bit-replicated). A refused pair saves nothing and logs
// [shotpair-refused] with its sequence. tdiff counts the pixels where a screen's render target (same size and format)
// differs from its shown page; -1: no such target (kept pass, yielded/Off bottom, the game on the bottom).
// LCD attestation: libctru's gfxSetScreenFormat and buffer index are software state until
// the next present reaches the LCD (the game-over hand-back changes the Top's format first), so the page and decoder
// libctru names can differ from what the LCD scans. Each screen's framebuffer registers are read in one
// GSPGPU_ReadHWRegs record (0x68 address A, 0x6C B, 0x70 format, 0x78 select bit 0, 0x90 stride; the Top's left eye
// at 0x400468, the Bottom at 0x400568) before the first copy and after the last. A pair is kept only if both records
// of each screen are equal and attest its copy: the selected address is the copied page's osConvertVirtToPhys, the
// format is BGR8 or RGB565 and is the page's decoder, the stride is one 240-pixel column of it, and the page is the
// native 400 (a 2D or 3D Top: libctru's mode bits 0x40/0x20; Wide sets neither) or 320 rows. Otherwise the whole pair
// is refused: lcd-read (a record failed), lcd-flip (a record changed across the copies), lcd-format, lcd-page. This
// attests which page and format the LCD selected, not which Draw wrote it or that its pixels held still.
#define PAIR_POLLS 60u
#define PAIR_POLL_NS 2000000LL
static const char pairFile[] SE_CONST = "%s/shotpair.txt";
static const char pairSuffix[] SE_CONST = "_q%06lu%s";
static const char pairLine[] SE_CONST =
    "[shotpair] v2 frame %lu seq %lu pub %lu/%lu seen %lu/%lu vblank %lu-%lu polls %u top %ux%u bottom %ux%u "
    "tdiff %ld/%ld post %lu/%lu seen %lu/%lu fmt %s/%s dec rep565\n";
static const char pairRefusal[] SE_CONST = "[shotpair-refused] frame %lu seq %lu reason %s\n";
static const char unsettledReason[] SE_CONST = "unsettled";
static const char lagReason[] SE_CONST = "observer-lag";
static const char crossedReason[] SE_CONST = "epoch-crossed";
static const char postReason[] SE_CONST = "post-observer";
static const char pageReason[] SE_CONST = "page";
static const char flipReason[] SE_CONST = "flip";
static const char writeReason[] SE_CONST = "write";
static const char lcdReadReason[] SE_CONST = "lcd-read";
static const char lcdFlipReason[] SE_CONST = "lcd-flip";
static const char lcdFormatReason[] SE_CONST = "lcd-format";
static const char lcdPageReason[] SE_CONST = "lcd-page";
typedef struct {
    uint8_t* data;
    const uint8_t* fb; // the page copied (libctru's shown buffer)
    size_t bytes;
    u16 w, h;
    bool rgb565;
} PairPage;
// One screen's framebuffer registers, 0x68-0x90 (11 words), as read in one call.
typedef struct {
    u32 r[11];
} PairLcd;

static SE_CODE bool pairLcd(gfxScreen_t screen, PairLcd* l) {
    return !R_FAILED(GSPGPU_ReadHWRegs(0x400468u + (u32)screen*0x100u, l->r, sizeof(l->r)));
}

// The registers the scan uses (A, B, the format's low half, which GSP writes, select bit 0, stride) are unchanged.
static SE_CODE bool pairLcdSame(const PairLcd* a, const PairLcd* b) {
    return a->r[0] == b->r[0] && a->r[1] == b->r[1] && (a->r[2] & 0xFFFFu) == (b->r[2] & 0xFFFFu) &&
           (a->r[4] & 1u) == (b->r[4] & 1u) && a->r[10] == b->r[10];
}

// NULL if the record attests the page and its decoder; else the refusal's reason.
static SE_CODE const char* pairLcdAttest(gfxScreen_t screen, const PairLcd* l, const PairPage* p) {
    u32 format = l->r[2] & 7u;
    if (format != GSP_BGR8_OES && format != GSP_RGB565_OES) return lcdFormatReason;
    if (p->rgb565 != (format == GSP_RGB565_OES) || l->r[10] != 240u*(p->rgb565 ? 2u : 3u)) return lcdFormatReason;
    if (screen == GFX_TOP ? p->h != 400u || (l->r[2] & 0x60u) == 0 : p->h != 320u) return lcdFormatReason;
    u32 shown = (l->r[4] & 1u) != 0 ? l->r[1] : l->r[0];
    return shown != 0 && shown == osConvertVirtToPhys(p->fb) ? NULL : lcdPageReason;
}

static SE_CODE bool pairReady(CtrShotepoch* e) {
    CtrShotepoch_snapshot(GFX_TOP,&e[0]);
    CtrShotepoch_snapshot(GFX_BOTTOM,&e[1]);
    return e[0].publicationValid && e[1].publicationValid && !e[0].pending && !e[1].pending &&
           !e[0].held && !e[1].held;
}

static inline bool pairObserved(const CtrShotepoch* e) {
    return e[0].observed == e[0].publication && e[1].observed == e[1].publication;
}

static SE_CODE bool pairPage(gfxScreen_t screen, PairPage* p) {
    const uint8_t* fb = CtrRgb8_peekShown(screen,GFX_LEFT,&p->w,&p->h);
    if (fb == NULL || p->w != 240) return false;
    p->fb = fb;
    p->rgb565 = gfxGetScreenFormat(screen) == GSP_RGB565_OES;
    p->bytes = (size_t)p->w*p->h*(p->rgb565 ? 2u : 3u);
    p->data = malloc(p->bytes);
    if (p->data == NULL) return false;
    GSPGPU_InvalidateDataCache((void*)fb,(u32)p->bytes);
    memcpy(p->data,fb,p->bytes);
    return true;
}

static SE_CODE long pairTargetDiff(C3D_RenderTarget* target, const PairPage* p) {
    if (target == NULL || target->frameBuf.width != p->w || target->frameBuf.height != p->h) return -1;
    uint8_t* copy = linearAlloc(p->bytes);
    if (copy == NULL) return -1;
    GSPGPU_FlushDataCache(copy,(u32)p->bytes);
    CtrRgb8_captureTransfer((u32*)target->frameBuf.colorBuf,GX_BUFFER_DIM(p->w,p->h),(u32*)copy,
        GX_BUFFER_DIM(p->w,p->h),p->rgb565 ? CtrShotepoch_access.rgb565Flags : CtrShotepoch_access.rgb8Flags);
    GSPGPU_InvalidateDataCache(copy,(u32)p->bytes);
    size_t px = p->rgb565 ? 2u : 3u;
    long diff = 0;
    for (size_t i=0; i<p->bytes; i+=px) diff += memcmp(copy+i,p->data+i,px) != 0;
    linearFree(copy);
    return diff;
}

static SE_CODE bool pairWrite(const ShotContext* c, const PairPage* p, const char* name) {
    uint32_t rowBytes, fileBytes;
    uint8_t* bmp = CtrShotepoch_io.bmp(p->h,p->w,&rowBytes,&fileBytes);
    if (bmp == NULL) return false;
    shotepochPixels(bmp,rowBytes,p->data,p->h,p->w,p->rgb565,true);
    char path[320];
    CtrShotName_format(path,sizeof(path),pathFormat,c->directory,name,(int)c->frame,c->suffix);
    bool ok = CtrShotepoch_io.write(path,bmp,fileBytes);
    free(bmp);
    return ok;
}

// Pair mode: a shotpair.txt in the screenshot folder, looked for once, at the first capture.
static int8_t pairOn = -1;

static SE_CODE bool pairMode(const char* directory) {
    if (pairOn < 0) {
        char path[320];
        snprintf(path,sizeof(path),pairFile,directory);
        FILE* f = fopen(path,"rb");
        pairOn = f != NULL;
        if (f != NULL) fclose(f);
    }
    return pairOn;
}

static SE_CODE bool savePair(const ShotContext* c, uint32_t seq, C3D_RenderTarget* top, C3D_RenderTarget* bottom) {
    CtrShotepoch pre[2], post[2];
    unsigned polls = 0;
    while (!pairReady(pre)) {
        if (polls == PAIR_POLLS) {
            logInfo(pairRefusal,(unsigned long)c->frame,(unsigned long)seq,unsettledReason);
            return false;
        }
        svcSleepThread(PAIR_POLL_NS);
        polls++;
    }
    const uint32_t topPub = pre[0].publication, bottomPub = pre[1].publication;
    while (!pairObserved(pre)) {
        if (polls == PAIR_POLLS) {
            logInfo(pairRefusal,(unsigned long)c->frame,(unsigned long)seq,lagReason);
            return false;
        }
        svcSleepThread(PAIR_POLL_NS);
        polls++;
        if (!pairReady(pre) || pre[0].publication != topPub || pre[1].publication != bottomPub) {
            logInfo(pairRefusal,(unsigned long)c->frame,(unsigned long)seq,crossedReason);
            return false;
        }
    }
    PairPage page[2] = {{0},{0}};
    PairLcd lcd[2][2]; // [before the copies, after them][screen]
    memset(lcd,0,sizeof(lcd));
    CtrLog_beginConsole();
    bool before = pairLcd(GFX_TOP,&lcd[0][0]) && pairLcd(GFX_BOTTOM,&lcd[0][1]);
    bool got = before && pairPage(GFX_TOP,&page[0]) && pairPage(GFX_BOTTOM,&page[1]);
    bool after = got && pairLcd(GFX_TOP,&lcd[1][0]) && pairLcd(GFX_BOTTOM,&lcd[1][1]);
    CtrLog_endConsole();
    bool same = pairReady(post) && post[0].publication == topPub && post[1].publication == bottomPub;
    const char* reason = !before ? lcdReadReason : !got ? pageReason : !after ? lcdReadReason : !same ? flipReason :
        !pairObserved(post) ? postReason :
        !pairLcdSame(&lcd[0][0],&lcd[1][0]) || !pairLcdSame(&lcd[0][1],&lcd[1][1]) ? lcdFlipReason : NULL;
    if (reason == NULL) reason = pairLcdAttest(GFX_TOP,&lcd[0][0],&page[0]);
    if (reason == NULL) reason = pairLcdAttest(GFX_BOTTOM,&lcd[0][1],&page[1]);
    long diff[2] = {-1,-1};
    if (reason == NULL) {
        diff[0] = pairTargetDiff(top,&page[0]);
        diff[1] = pairTargetDiff(bottom,&page[1]);
        if (!pairWrite(c,&page[0],topName) || !pairWrite(c,&page[1],bottomName)) reason = writeReason;
    }
    free(page[0].data);
    free(page[1].data);
    if (reason != NULL) {
        logInfo(pairRefusal,(unsigned long)c->frame,(unsigned long)seq,reason);
        return false;
    }
    logInfo(pairLine,(unsigned long)c->frame,(unsigned long)seq,(unsigned long)pre[0].publication,
        (unsigned long)pre[1].publication,(unsigned long)pre[0].observed,(unsigned long)pre[1].observed,
        (unsigned long)pre[0].vblank,(unsigned long)post[0].vblank,polls,(unsigned)page[0].h,(unsigned)page[0].w,
        (unsigned)page[1].h,(unsigned)page[1].w,diff[0],diff[1],
        (unsigned long)post[0].publication,(unsigned long)post[1].publication,
        (unsigned long)post[0].observed,(unsigned long)post[1].observed,
        page[0].rgb565 ? rgb565Name : rgb8Name,page[1].rgb565 ? rgb565Name : rgb8Name);
    return true;
}

SE_CODE bool CtrShotepoch_screens(void* renderer) {
    static uint32_t seq;
    const uint8_t* r = renderer;
    const CtrShotepochAccess* a = &CtrShotepoch_access;
    Runner* runner = *(Runner* const*)(r+a->runner);
    ShotContext c = {(const char*)r+a->directory,(const char*)r+a->suffix,
                     (uint32_t)runner->frameCount,CtrScreens_onBottom};
    C3D_RenderTarget* top = *(C3D_RenderTarget* const*)(r+a->top);
    if (pairMode(c.directory)) {
        char suffix[32];
        snprintf(suffix,sizeof(suffix),pairSuffix,(unsigned long)++seq,c.suffix);
        c.suffix = suffix;
        bool kept = c.legacy;
#if defined(CTRPORT_DRAWPATH) && defined(ENABLE_WAD16)
        extern bool CtrGpu_lastPassKeptScreens;
        kept = kept || CtrGpu_lastPassKeptScreens;
#endif
        return savePair(&c,seq,kept ? NULL : top,kept || CtrScreens_otherOff || *(const bool*)(r+a->yielded) ? NULL :
            *(C3D_RenderTarget* const*)(r+a->bottom));
    }
    if (!c.legacy) {
        bool ok = saveScreen(&c,GFX_TOP,GFX_LEFT,top,topName,uncheckedName);
        if (*(const bool*)(r+a->stereo)) ok = saveScreen(&c,GFX_TOP,GFX_RIGHT,
            *(C3D_RenderTarget* const*)(r+a->right),rightName,uncheckedName) && ok;
        return saveBottomScreen(&c,renderer) && ok;
    }
    bool ok = saveBottomScreen(&c,renderer);
    CtrLog_beginConsole();
    ok = saveScreen(&c,GFX_TOP,GFX_LEFT,NULL,topName,noneName) && ok;
    gfxSetDoubleBuffering(GFX_TOP,false);
    CtrLog_endConsole();
    return ok;
}

// The capture notice. The renderer's frame start (CtrRenderer_beginFrame) shows "Screenshot saved"
// for a second after a saved capture and clears it after a failed one. Shown, it is painted in every frame's wait, lit
// with the game on the Bottom, keeps the backlights on and makes each frame timing-affected: an automatic capture in
// pair mode would change the very presents the next pairs record. So in pair mode an automatic capture leaves the
// notice as it was; the frame start itself is unchanged. saveScreenshot's entry notes the deadline and the dirty flag
// and marks the display dirty, so the frame start's one setup call (CtrGameover_configure, which every routed frame
// body reaches after a failed capture and, with the display dirty, after a saved one) comes and puts both back before
// anything reads them. A capture the player asked for (L+SELECT, shots builds), alone or merged with an automatic one
// in either order, every capture outside pair mode and the surface-only save keep the notice as before, and what each
// capture saved or refused is logged as before.
static struct { bool pending, dirty; uint64_t until; } quiet; // a quiet capture's deadline and dirty flag

// saveScreenshot's entry for a screens capture, before anything can fail. An automatic pair is quiet.
SE_CODE void CtrShotepoch_record(void* renderer, bool playerNotice) {
    uint8_t* r = renderer;
    const CtrShotepochAccess* a = &CtrShotepoch_access;
    if (playerNotice || !pairMode((const char*)r+a->directory)) return;
    quiet.pending = true;
    memcpy(&quiet.until,r+a->notice,sizeof(quiet.until));
    quiet.dirty = *(const bool*)(r+a->dirty);
    *(bool*)(r+a->dirty) = true;
}

// CtrGameover_configure's first step. A quiet capture's deadline goes back, or 0 when it is due now (the frame start's
// own expiry, which the capture's deadline hid this frame), and the dirty flag goes back. True: nothing changed, so
// the setup ends there. False: the setup goes on as before (game over held, a real change, the notice due).
SE_CODE bool CtrShotepoch_settle(void* renderer) {
    if (!quiet.pending) return false;
    quiet.pending = false;
    uint8_t* r = renderer;
    const CtrShotepochAccess* a = &CtrShotepoch_access;
    uint64_t until = quiet.until != 0 && osGetTime() >= quiet.until ? 0 : quiet.until;
    memcpy(r+a->notice,&until,sizeof(until));
    *(bool*)(r+a->dirty) = quiet.dirty;
    return !quiet.dirty && until == quiet.until;
}
