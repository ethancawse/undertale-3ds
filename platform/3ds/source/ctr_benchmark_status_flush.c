#include <3ds/gfx.h>
#include <3ds/svc.h>
#include <stdatomic.h>

#include "ctr_log.h"

void __real_gfxFlushBuffers(void);
void __wrap_gfxFlushBuffers(void);
void CtrBench_selectStatusConsole(PrintConsole* console);
void CtrBench_endStatusConsole(void);

static _Atomic(void*) statusPaintOwner __attribute__((section(".bss_benchpanel,\"aw\",%nobits @")));

__attribute__((section(".text_benchpanel")))
void __wrap_gfxFlushBuffers(void) {
    void* owner = atomic_load_explicit(&statusPaintOwner, memory_order_relaxed);
    if (owner == NULL || owner != getThreadLocalStorage()) __real_gfxFlushBuffers();
}

__attribute__((section(".text_benchpanel")))
void CtrBench_selectStatusConsole(PrintConsole* console) {
    consoleSelect(console);
    atomic_store_explicit(&statusPaintOwner, getThreadLocalStorage(), memory_order_relaxed);
}

__attribute__((section(".text_benchpanel")))
void CtrBench_endStatusConsole(void) {
    atomic_store_explicit(&statusPaintOwner, NULL, memory_order_relaxed);
    // Both console painters request a full framebuffer flush at newlines.
    // Publish the status paint once, including its last row, before unlocking.
    __real_gfxFlushBuffers();
    CtrLog_endConsole();
}
