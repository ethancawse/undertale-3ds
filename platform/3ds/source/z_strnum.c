/* Decimal conversion for whole numeric arguments to the string builtin. */
#if defined(CTRPORT_STRING_NUMBER) && defined(ENABLE_WAD16) && defined(__3DS__)
#include <stdint.h>
#include <string.h>

#include "ctr_wrap_chain.h"
#include "renderer.h"
#include "runner.h"
#include "vm.h"

static BuiltinFunc strOrig __attribute__((section(".bss.strnum_slot")));
static const char stringBuiltin[] __attribute__((section(".rodata.strnum_slot"))) = "string";

#define STRNUM_BODY __attribute__((no_reorder, noinline, section(".text.strnum_body")))
static RValue strFront(VMContext* ctx, RValue* args, int32_t argc);

static STRNUM_BODY void strBind(VMContext* ctx) {
    if (strOrig == nullptr) strOrig = VM_findBuiltin(ctx, stringBuiltin);
    if (strOrig == nullptr || strOrig == strFront) return;
    for (uint32_t i = 0; ctx->funcCallCacheCount > i; i++) {
        if (ctx->funcCallCache[i].builtin == (void*) strOrig) ctx->funcCallCache[i].builtin = (void*) strFront;
    }
}

static STRNUM_BODY
RValue strFront(VMContext* ctx, RValue* args, int32_t argc) {
    if (argc >= 1 && (args[0].type == RVALUE_REAL || args[0].type == RVALUE_INT32)) {
        int32_t v = args[0].int32;
        bool whole = args[0].type == RVALUE_INT32;
        if (!whole) {
            GMLReal r = args[0].real;
            if (r >= (GMLReal) -2147483648.0 && r <= (GMLReal) 2147483647.0) {
                v = (int32_t) r;
                whole = (GMLReal) v == r;
            }
        }
        if (whole) {
            char buf[12];
            char* p = buf + sizeof buf - 1;
            *p = '\0';
            uint32_t u = 0 > v ? 0u - (uint32_t) v : (uint32_t) v;
            do {
                uint32_t q = u / 10u;
                *--p = (char) ('0' + (u - q * 10u));
                u = q;
            } while (u != 0);
            if (0 > v) *--p = '-';
            char* text = strdup(p);
            if (text != nullptr) return RValue_makeOwnedString(text);
        }
    }
    return strOrig(ctx, args, argc);
}

__attribute__((noinline, section(".text.strnum_bind")))
void CTR_PREFETCHROOM_STRNUM(Renderer* renderer) {
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    VMContext* ctx = runner != nullptr ? runner->vmContext : nullptr;
    if (ctx != nullptr && ctx->dataWin != nullptr) strBind(ctx);
    CTR_PREFETCHROOM_AFTER_STRNUM(renderer);
}

#ifdef CTRPORT_ROOM_MAP_INPUT
/* The room hook installs strFront only in cache slots that held strOrig. */
__attribute__((noinline, section(".roommap_builtin")))
bool CtrStringNumber_matches(BuiltinFunc cached, BuiltinFunc registered) {
    return registered && (cached == registered || (cached == strFront && registered == strOrig));
}
#endif
#endif
