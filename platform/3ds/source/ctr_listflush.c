// ===[ listflush: the product form's new code, all of it (CTRPORT_LISTFLUSH builds only) ]===
// The release implementation uses the same range-flush path as the lab's bit 0 (each command
// list flushed by range as GSP takes it, the frame end's whole-heap flush gone, each new linear block flushed once, a
// linear render target flushed when made, copyShown's source invalidated) and bit 1 (the frame
// end's LCD read skipped).
//
// None of it is in place. ctr_gpu_queue.c and ctr_memory.c compile to the default's code, function for function the
// same size; only some call targets point here (their FLUSHCUT_* macros), or CMake's --wrap sends a call from another
// object here. Code changed in place moved DELTARUNE Old's hot pins (postLine, CtrLz_decompress and CtrMemory_calloc
// would start past their pinned addresses: the link stopped) and moved UNDERTALE Old's hot AOT code by the net size.
// This unit is late text on every model (ctr_place.h's named Old override), the last unit before the
// composer tail, so a listflush build moves no default address.
//
// Bit 1: releaseReady reads the LCD's buffer registers to count transfers into the shown buffer (the [pace] line's
// shown and single-buffered counts, a diagnostic: nothing drawn depends on it). At the frame end that read is the main
// thread's second GSP call, ~0.11 ms a frame on Old (o2ds p3 rows); C(a) drops it. The main thread releases only in
// C3D_FrameEnd; the vblank and queue-finish releases run in GSP event-thread callbacks (test_gpu_cache_writers.py
// holds both), so "on the main thread" is "at the frame end" here. There the read fails without an IPC and
// releaseReady counts nothing, as the lab arm's skip did. No state the pacer or presentpub keeps can stand in for the
// read: libctru's record of the shown buffer equals the back buffer only when single buffered (already counted from
// lastTo), so a check against it never sees the shown-buffer case it exists for. So the hole is said instead: a line
// every [pace] window.
#include <3ds.h>
#include <citro3d.h>
#include <stdint.h>
#include <string.h>

#include "ctr_place.h"
#include "log.h"

// ---- Bit 0: the command lists (ctr_gpu_queue.c's FLUSHCUT_PROCESS_LIST and FLUSHCUT_HEAP_FLUSH) ----

// C3D_FrameSplit's call, GX_ProcessCommandList's only one in the port: GSP flushes each list's range as it takes it.
Result __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_processCommandList(u32* buf0a, u32 buf0s, u8 flags) {
    return GX_ProcessCommandList(buf0a, buf0s, flags | GX_CMDLIST_FLUSH);
}

// C3D_FrameEnd's and CtrGpu_frameEndBehind's whole-heap flush: gone, each list is flushed by range instead.
Result __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_heapFlushGone(const void* adr, u32 size) {
    (void) adr;
    (void) size;
    return 0;
}

// CtrBlank_copyShown's copy: its source is a buffer the GPU wrote, so a clean line an earlier CPU read left there is
// invalidated first (once the heap flush is gone, nothing else drops it).
void* __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_copyShown(void* to, const void* from, size_t bytes) {
    GSPGPU_InvalidateDataCache(from, bytes);
    return memcpy(to, from, bytes);
}

// A linear render target (CtrGpu_renderTargetAnywhere, the one maker that takes linear memory) is flushed when made,
// so a dirty line can't be written back over what the GPU draws there. Its callers are in other objects (the renderer,
// the fountain), so CMake's --wrap brings them here and the maker keeps its bytes.
C3D_RenderTarget* __real_CtrGpu_renderTargetAnywhere(C3D_Tex* tex);

C3D_RenderTarget* __attribute__((noinline)) UT_COLD_TEXT(listflush) __wrap_CtrGpu_renderTargetAnywhere(C3D_Tex* tex) {
    u32 at = (u32) tex->data;
    if (at < OS_VRAM_VADDR || at >= OS_VRAM_VADDR + OS_VRAM_SIZE) GSPGPU_FlushDataCache(tex->data, tex->size);
    return __real_CtrGpu_renderTargetAnywhere(tex);
}

// ---- Bit 0: each new linear block flushed once (ctr_memory.c's FLUSHCUT_LINEAR_ALLOC and FLUSHCUT_LINEAR_MEM_ALIGN) ----
// With the whole-heap flush gone, a line some earlier owner of the block left dirty could be written back over what
// the GPU (a transfer, a fill, a render target) or a decoder later writes there. svcFlushProcessDataCache where the
// kernel grants it (ctr_renderer.c's kernelFlushAllowed: not a 3dsx, or Luma, which answers system info 0x10000), else
// GSP. The allocators call these under the linear lock, so the cached answer needs no other guard.
// In late .bss (late_reserve.ld), so ordinary .bss keeps the default's addresses.
static int8_t listflushKernel __attribute__((section(".bss_listflush,\"aw\",%nobits @"))); // 0 not asked, 1 SVC, -1 GSP

static __attribute__((noinline, noipa)) UT_COLD_TEXT(listflush) void listflushNewLinear(const void* p, size_t size) {
    if (p == NULL || size == 0) return;
    if (listflushKernel == 0) {
        s64 luma = 0;
        listflushKernel = !envIsHomebrew() || R_SUCCEEDED(svcGetSystemInfo(&luma, 0x10000, 0)) ? 1 : -1;
    }
    if (listflushKernel > 0 && R_SUCCEEDED(svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32) p, (u32) size))) return;
    listflushKernel = -1;
    GSPGPU_FlushDataCache(p, (u32) size);
}

void* __real_linearAlloc(size_t size);
void* __real_linearMemAlign(size_t size, size_t alignment);

void* __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_linearAlloc(size_t size) {
    void* p = __real_linearAlloc(size);
    listflushNewLinear(p, size);
    return p;
}

void* __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_linearMemAlign(size_t size, size_t alignment) {
    void* p = __real_linearMemAlign(size, alignment);
    listflushNewLinear(p, size);
    return p;
}

// ---- Bit 1: the frame end's LCD read (ctr_gpu_queue.c's FLUSHCUT_LCD_READ) ----

// libctru's ThreadVars at the start of each thread's local storage: the magic, then the thread (NULL on the main
// thread). diag/ctr_flushcut.c tells the threads apart the same way.
#define LISTFLUSH_THREADVARS_MAGIC 0x21545624u
#define LISTFLUSH_UNREAD MAKERESULT(RL_USAGE, RS_NOTSUPPORTED, RM_APPLICATION, RD_NOT_IMPLEMENTED)

Result __attribute__((noinline)) UT_COLD_TEXT(listflush) CtrListflush_screenRegs(u32 regAddr, u32* data, u8 size) {
    const uint32_t* vars = (const uint32_t*) getThreadLocalStorage();
    if (((vars[0] ^ LISTFLUSH_THREADVARS_MAGIC) | vars[1]) == 0) return LISTFLUSH_UNREAD;
    return GSPGPU_ReadHWRegs(regAddr, data, size);
}

// CtrPacer_logStats calls CtrGpu_logShownWrites just before its [pace] line (CMake's --wrap in the listflush block).
static const char listflushUnchecked[] UT_COLD_TEXT_CONST(listflush) =
    "listflush: frame-end releases unchecked; [pace] counts the vblank and queue-finish ones\n";

void __real_CtrGpu_logShownWrites(void);

void __attribute__((noinline)) UT_COLD_TEXT(listflush) __wrap_CtrGpu_logShownWrites(void) {
    logInfo(listflushUnchecked);
    __real_CtrGpu_logShownWrites();
}

// ---- The Wide exit ----
// leaveWideMode (ctr_renderer.c) waits for the GPU, leaves Wide, takes the top framebuffer and packs its even columns
// into its first half with the CPU. Without the frame-end heap flush, a clean line an earlier CPU read left over that
// buffer can still be cached after the GPU's last transfer rewrote RAM, and the pack would read it. leaveWideMode keeps
// its bytes, so the fix sits on its call target: its gfxSetWide(false), the call just before it takes the framebuffer
// and reads it, comes here (CMake's --wrap in the listflush block). Leaving Wide invalidates the 800 columns the pack
// reads, at the pointer leaveWideMode gets next (the same back buffer). Entering Wide, or Standard while Standard,
// passes straight through.
void __real_gfxSetWide(bool enable);

void __attribute__((noinline)) UT_COLD_TEXT(listflush) __wrap_gfxSetWide(bool enable) {
    bool leaving = !enable && gfxIsWide();
    __real_gfxSetWide(enable);
    if (!leaving) return;
    u8* fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
    u32 column = GSP_SCREEN_WIDTH * gspGetBytesPerPixel(gfxGetScreenFormat(GFX_TOP));
    GSPGPU_InvalidateDataCache(fb, 2u * GSP_SCREEN_HEIGHT_TOP * column);
}
