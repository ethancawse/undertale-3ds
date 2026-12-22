// HANDPORT: hand-written game logic
// stripfront (UNDERTALE Old 3DS only): the Draw event of the strips background behind the final
// fight's first form in native code, its draw calls handed to the renderer as one table a frame. Falls back to the
// generated function for the frames below.
//
// Why: the event draws about 80 parts of one sprite a frame (two draw_sprite_part_ext calls a column, the second
// mirrored). In Split each call went through the builtin, the renderer entry and the composer one at a time, 78
// brackets a frame that re-miss some 38 KB of code on the Old 3DS (asrstrip: 20.7 ms over strips-off on o2ds).
//
// What: the event's steps in its order, each value an RValue made as the generated function (and the interpreter)
// makes it: every Add, Sub, Mul and Div through vmArithNumbers / vmDivNumbers with the instruction's result type
// behind a barrier (-ffast-math), every store through coerceIntStoreToRealInPlace with the instruction's type2 and
// storeStackValueIntoSlot (a constant's store as AOT_STORE_K makes it), every comparison through vmCmpNumbers' or
// aotCmpFastK's epsilon; the builtins other than the draw (make_color_hsv, draw_set_alpha, draw_set_color) and the
// script (ossafe_fill_rectangle) through aotCallBuiltin / aotCallScript with the same stack, arguments and ctx->ip
// as the generated code's calls; the builtin variables (view_xview[0], view_wview[0], room_width, x, image_alpha)
// through the same site functions. Original sends each draw_sprite_part_ext through the registered builtin under
// a copy of the renderer table that captures drawSpritePart (sfCap). Split can write a column's two rows directly
// when they fit in one table and clipping does not move their destinations. A translated crop still needs the
// builtin's compiled clip: under -ffast-math GCC can reassociate `width - (targetX - left)` as
// `(left + width) - targetX`, so copying that path could round differently.
// The rows go in one table to the Split adapter's entry (CTR_STRIPS_FN, weak: absent in builds without
// it) or, when it takes none, to the renderer's drawSpritePart, a row at a time in call order: the builtin's own
// call. What the front leaves out only reads: the column values the loop computes once per column instead of once
// per call (the same instructions on the same values), and the loop's draws made after its last column rather than
// between its columns (between two calls the loop writes only `i`, which no draw reads; the draws come before the
// event's write of x, as in the event).
//
// The fallback: before anything is written, a read-only pass (sfDecide) checks every variable the event reads or
// writes (each there and a number), the draw builtin in the call cache (the registered one: a shim takes the
// generated way), and that this frame is not the with-block's (ftimer + 1 == 671 runs code of another object). Any
// no calls the generated function from the start, which the front has changed nothing for. Each kind is counted and
// logged the first time it fires, as expected or unexpected, so no fallback is silent:
//   STRIP_FIRST  expected: an instance's first Draw, which creates the nine variables the event writes first
//   STRIP_WITH   expected: the with-block frame (once a fight)
//   STRIP_VARS   unexpected: a variable missing or not a number, no instance, or a builtin variable's read failing
//   STRIP_SHIM   unexpected: draw_sprite_part_ext in the call cache is not the registered builtin
//   STRIP_DEOPT  unexpected: a call or site left the stack where the generated code hands over to the interpreter;
//                the front hands over at the same address (aotDeopt), as the generated function would
// A table the adapter does not draw goes to the renderer row by row, counted by the adapter's answer (one a table; its
// class is the adapter's, from its own state at the frame: ctr_stripfront.h's CTR_STRIPS_*):
//   STRIP_ABSENT  expected: the build has no Split adapter (CTR_STRIPS_FN)
//   STRIP_UNSPLIT expected: the frame is not split (Original, a frame outside the fight, or a diagnostic frame that is not split)
//   STRIP_QUIET   expected: the rows' alpha is near 0 under the adapter's own switch (M0B_STRIP_QUIET)
//   STRIP_UNBATCHED expected: the adapter does not batch the frame by design and names why (M0B_STRIP_LEFT, M0B_STRIP_SHAPE
//                 or M0B_STRIP_CROSS: the fast entries are not drawing it, or a shape or copy the one bracket cannot carry)
//   STRIP_HOLD_RECORD expected: a frame hold records the frame (the adapter's m0bStripsHoldRecord): the hold's
//                 recorder keeps each row's call for its held passes
//   STRIP_HANDOVER expected: the adapter's own expected hand-over ended the interval (m0baHandover's expected
//                 M0B_HOLD_HANDOVER: holds off, the interval or battle over, a new admission) and none is admitted since:
//                 the existing Split route draws the rest of the fight by the adapter's choice
//   STRIP_ROUTE   unexpected: any other split frame whose part draws are not the adapter's fast entry (the existing
//                 Split route after any other end of the interval or on a frame it leaves, or a test word's entry)
//   STRIP_FELL    unexpected: the adapter refused the table for a cause it classes unexpected (M0B_STRIP_PIECES,
//                 M0B_STRIP_DRAWS, M0B_STRIP_PROOF, M0B_STRIP_VIEW or M0B_STRIP_COPIES says which)
//   STRIP_ODD     unexpected: a call no row can carry (an angle or a pivot), drawn on its own in order
// The count line (at most every 600 frames, and at each room change) has every kind's total so far: tools/analysis/
// fallback_scan.py grades it counter by counter, so a kind that fires after another's first line is graded by its own.
// The off arm (CtrStripfront_off, set by the Split adapter's console key; 0 in every other build): the generated
// function at once, counted as off.
//
// Binding: the Draw's code entry by its bytecode's length, name hash and digest (writerfront's pins); the variables
// and builtins by name from the generated function's own lists (aotTable's first entry of the Draw's name, checked
// against the data as aotMatches checks it), so the front uses the indices the generated code uses. Bound through the
// wrap chain at each room change (VM_aotSwapFront), as writerfront is.
//
// Diagnostic words (build.sh): stripfront-fallback takes the generated function after the checks (identity with
// stock, bit for bit); stripfront-count also logs each frame's fall cause that changed.

#if defined(CTRPORT_STRIPFRONT) && defined(CTRPORT_WRITERFRONT) && defined(ENABLE_WAD16)

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// RValue_toReal, RValue_toInt32 and RValue_toColour call collision_gm14.c's copies for what isn't a real, as
// z_writerfront.c does (rvalue.h, RVALUE_OTHER_EXTERN).
#define RValue_toRealOther Colflip14_toRealOther
#define RValue_toInt32Other Colflip14_toInt32Other
#define RVALUE_OTHER_EXTERN
#include "data_win.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "vm.h"
#include "vm_builtins.h"
#include "vm_fastpath.h"
#include "aot/vm_aot.h"
#include "ctr_stripfront.h"
#include "ctr_battlesplit.h"

#if defined(__3DS__)
#include "ctr_wrap_chain.h"
#define SF_CODE __attribute__((noinline, section(".text_stripfront")))
// The code that runs once per room or per fall (binding, reports): sized for space, not speed
#define SF_COLD __attribute__((noinline, cold, optimize("Os"), section(".text_stripfront")))
#define SF_RO __attribute__((aligned(4), section(".rodata_stripfront")))
#define SF_BSS __attribute__((section(".bss.stripfront_late")))
#else
#define SF_CODE __attribute__((noinline))
#define SF_COLD __attribute__((noinline, cold, optimize("Os")))
#define SF_RO
#define SF_BSS
#endif
// A GMLReal the compiler must take as unknown (the generated code's AOT_OPAQUE_REAL)
#define SF_OPQ(v) AOT_OPAQUE_REAL(v)
#define SF_T_DOUBLE 0
#define SF_T_INT16 15
_Static_assert(GML_TYPE_VARIABLE == 5 && GML_TYPE_INT16 == SF_T_INT16); // the stack types sfReal and sfInt write

typedef RValue (*SfFn)(VMContext* ctx);
bool VM_aotSwapFront(VMContext* ctx, int32_t codeIndex, SfFn fn, SfFn generated);
bool StripFront_bind(VMContext* ctx);
RValue aotx_scriptFallthroughReturnValue(VMContext* ctx);
extern __typeof__(CTR_STRIPS_FN) CTR_STRIPS_FN __attribute__((weak));

// The event's instance variables (the first nine of V_READ_N.. are those it writes before it reads them), then the
// builtin variables it reads through sites, then its functions; each name ending in NUL.
static const char sfNames[] SF_RO = "edge\0part\0w0\0h0\0col\0image\0rotspeed\0ftimer\0falpha\0"
                                    "wp\0hp\0lside\0rside\0side\0curx\0size\0color\0i\0"
                                    "view_xview\0view_wview\0room_width\0x\0image_alpha\0"
                                    "make_color_hsv\0draw_sprite_part_ext\0draw_set_alpha\0draw_set_color\0"
                                    "ossafe_fill_rectangle\0";
enum { V_EDGE, V_PART, V_W0, V_H0, V_COL, V_IMAGE, V_ROT, V_FTIMER, V_FALPHA, V_WP, V_HP, V_LSIDE, V_RSIDE, V_SIDE,
       V_CURX, V_SIZE, V_COLOR, V_I, V_N };
enum { B_XVIEW, B_WVIEW, B_RW, B_X, B_IALPHA, B_N };
enum { F_HSV, F_DRAW, F_ALPHA, F_COLOR, F_FILL, F_N };
#define SF_FIRST_MASK (((1u << V_N) - 1u) & ~((1u << V_WP) - 1u)) // the nine the first Draw creates
// The Draw: bytecode length, the name's FNV-1a (32-bit) hash, the digest's low and high words (UNDERTALE 1.08; the
// digest is aotMatches').
static const uint32_t sfPin[4] SF_RO = {1476u, 0x377B3365u, 0x6F0E4710u, 0x852E0018u};

enum { SF_FRONT, SF_OFF, SF_FIRST, SF_WITH, SF_VARS, SF_SHIM, SF_DEOPT, SF_ODD, SF_ABSENT, SF_UNSPLIT, SF_QUIET, SF_UNBATCHED, SF_HOLD,
       SF_HANDOVER, SF_ROUTE, SF_FELL, SF_ADAPTED, SF_ROWS, SF_N }; // (SF_ABSENT to SF_ADAPTED: the adapter's answers in their order)
#define SF_EXPECTED (1u << SF_FIRST | 1u << SF_WITH | 1u << SF_ABSENT | 1u << SF_UNSPLIT | 1u << SF_QUIET | 1u << SF_UNBATCHED | \
                     1u << SF_HOLD | 1u << SF_HANDOVER)
static const char* const sfCountNames[SF_N] SF_RO = {"front", "off", "STRIP_FIRST", "STRIP_WITH", "STRIP_VARS",
                                                      "STRIP_SHIM", "STRIP_DEOPT", "STRIP_ODD", "STRIP_ABSENT",
                                                      "STRIP_UNSPLIT", "STRIP_QUIET", "STRIP_UNBATCHED", "STRIP_HOLD_RECORD",
                                                      "STRIP_HANDOVER", "STRIP_ROUTE", "STRIP_FELL", "adapted", "rows"};
static const char sfFallLog[] SF_RO = "stripfront: fallback %s (%s), object %ld, frame %ld\n";
static const char sfCountLog[] SF_RO = "stripfront: room %ld frame %ld: %lu front, %lu off, %lu STRIP_FIRST, %lu STRIP_WITH, "
                                       "%lu STRIP_VARS, %lu STRIP_SHIM, %lu STRIP_DEOPT; %lu batches to the adapter, %lu rows; "
                                       "%lu STRIP_ABSENT, %lu STRIP_UNSPLIT, %lu STRIP_QUIET, %lu STRIP_UNBATCHED, %lu STRIP_HOLD_RECORD, "
                                       "%lu STRIP_HANDOVER, %lu STRIP_ROUTE, %lu STRIP_FELL, %lu STRIP_ODD\n";
static const char sfBindLog[] SF_RO = "stripfront: %ld\n";
#if defined(CTRPORT_STRIPFRONT_COUNT)
static const char sfVarLog[] SF_RO = "stripfront: STRIP_VARS detail %d (missing %08lx, not a number %08lx, site %lu)\n";
#endif

// 80 rows: one column's two calls each for the event's 40 columns; more columns flush the table first. The rows of
// a table share their item, colour and alpha (a call with others flushes the table first).
#define SF_TABLE 80
static CtrStripPart sfRows[SF_TABLE] SF_BSS;
static uint8_t sfSecond[SF_TABLE] SF_BSS;   // the row is a column's second (mirrored) call: its ctx->ip
static struct {
    uint32_t n;
    int32_t tpag;
    uint32_t colour;
    float alpha;
} sfTab SF_BSS;
// The builtin's call to the renderer, as the capture table's drawSpritePart got it
static struct {
    uint32_t got;
    int32_t tpag;
    uint32_t colour;
    float alpha, angle, px, py;
    CtrStripPart row;
} sfCapCall SF_BSS;
static RendererVtable sfCap SF_BSS;        // the renderer's table with drawSpritePart kept (a copy each frame)
static DataWin* sfChecked SF_BSS;          // the data.win the lookups below are for
static int32_t sfCode SF_BSS;              // the Draw's code entry, or -1: not this game's
static uint32_t sfK SF_BSS;                // the generated function's aotTable index (aotDeopt's count)
static SfFn sfGen SF_BSS;                  // the generated function: the fallback
static BuiltinFunc sfDrawFn SF_BSS;        // the registered draw_sprite_part_ext
static int32_t sfVid[V_N] SF_BSS;          // the instance variables' varIDs
static uint32_t sfVar[B_N] SF_BSS;         // the builtin variables' VARI indices
static uint32_t sfFn[F_N] SF_BSS;          // FUNC indices
static bool sfLogged SF_BSS;
static uint32_t sfCount[SF_N] SF_BSS;
static uint32_t sfCountSeen SF_BSS;        // the kinds logged once (bit per count)
static uint32_t sfCountLogged SF_BSS;      // the counts' sum at the last count line
static int32_t sfLogAt SF_BSS;             // the frame of the last count line
uint8_t CtrStripfront_off SF_BSS;          // the off arm (the Split adapter's console key sets it)

// ---[ values, as the generated code makes them ]---

static inline void sfInt(RValue* s, int32_t v, uint8_t gmlType) {
#ifdef NO_RVALUE_INT64
    s->int32 = v;
#else
    s->int64 = (int64_t) (uint32_t) v; // AOT_SET_INT: the int32 and the zeroed rest
#endif
    s->type = RVALUE_INT32;
    s->ownsReference = false;
    s->gmlStackType = gmlType;
    s->assetRefType = 0;
}
static inline void sfReal(RValue* s, GMLReal v, uint8_t gmlType) {
    s->real = v;
    s->type = RVALUE_REAL;
    s->ownsReference = false;
    s->gmlStackType = gmlType;
    s->assetRefType = 0;
}

// d = weak copy of a, then a <op> b typed as a variable (VM_ARITH_ADD / SUB / MUL). Every operand is a plain number
// (sfDecide), so the slow paths never run.
static SF_CODE void sfOp(RValue* d, const RValue* a, const RValue* b, int op) {
    RValue t;
    vmWeakCopyInto(&t, a);
    (void) vmArithNumbers(&t, b, op, GML_TYPE_VARIABLE);
    __asm__("" : "+m"(t));
    *d = t;
}

// d = a + int k (Push.i k typed int16, then Add typed as a variable: AOT_ADD_K / AOT_SUB_K)
static SF_CODE void sfOpK(RValue* d, const RValue* a, int32_t k, int op) {
    RValue kv;
    sfInt(&kv, k, SF_T_INT16);
    sfOp(d, a, &kv, op);
}

// d = a <op> the real kv (AOT_ADD_R / AOT_SUB_R: a double constant typed double)
static SF_CODE void sfOpR(RValue* d, const RValue* a, GMLReal kv, int op) {
    RValue k;
    sfReal(&k, kv, GML_TYPE_DOUBLE);
    sfOp(d, a, &k, op);
}

// d = a / b, or a / the real kv behind a barrier (AOT_DIV / AOT_DIV_R, type2 variable, not an int divide)
static SF_CODE void sfDiv(VMContext* ctx, RValue* d, const RValue* a, const RValue* b) {
    RValue t;
    vmWeakCopyInto(&t, a);
    (void) vmDivNumbers(&t, b, false, GML_TYPE_VARIABLE, ctx->currentCodeName);
    __asm__("" : "+m"(t));
    *d = t;
}

// Pop.v.v into a slot that owns nothing from a value on the stack (AOT_STORE: the int-store coercion, then the store)
static SF_CODE void sfSet(RValue* slot, RValue* v, uint8_t type2) {
    coerceIntStoreToRealInPlace(v, type2);
    storeStackValueIntoSlot(slot, v);
}

// A constant's push and its Pop.v, fused (AOT_STORE_K: the real it leaves, typed double)
static SF_CODE void sfSetK(RValue* slot, GMLReal kv) {
    if (slot->ownsReference) aotFreeCopy(slot);
    sfReal(slot, kv, GML_TYPE_DOUBLE);
}

// Cmp of a variable with a pushed constant (aotCmpFastK: the difference behind a barrier), as 1 or 0
static SF_CODE bool sfCmpK(const RValue* a, GMLReal kv, uint8_t kind) {
    return aotCmpFastK((RValue*) a, kv, kind) == 1;
}

// Call.i of FUNC fi at addr with argc arguments at S[0..argc-1] (the last argument first), as AOT_CALL_BUILTIN and
// AOT_CALL_SCRIPT make it: the stack's top and ctx->ip, the call, then AOT_CHECK. 0, or the address the generated
// code hands over to the interpreter at.
static SF_CODE uint32_t sfCall(VMContext* ctx, int32_t B, uint32_t addr, int32_t argc, uint32_t fi, bool script) {
    ctx->stack.top = B + argc;
    ctx->ip = addr + 8;
    uint32_t instr = 0xD9020000u | (uint32_t) argc;
    if (script) aotCallScript(ctx, instr, ctx->bytecodeBase + addr + 4, fi);
    else aotCallBuiltin(ctx, instr, ctx->bytecodeBase + addr + 4, fi);
    return ctx->stack.top != B + 1 ? addr + 8 : 0;
}

// The same, then Popz (AOT_POPZ: the result freed through a copy when it owns a reference)
static SF_CODE uint32_t sfCallZ(VMContext* ctx, int32_t B, uint32_t addr, int32_t argc, uint32_t fi, bool script) {
    uint32_t ip = sfCall(ctx, B, addr, argc, fi, script);
    RValue* r = &ctx->stack.slots[B];
    if (ip == 0 && r->ownsReference) aotFreeCopy(r);
    return ip;
}

// x or image_alpha = S[0] (AOT_SITE_POPVAR on self: aotSitePopVar with the instruction's address and type2)
static SF_CODE uint32_t sfPopBuiltin(VMContext* ctx, int32_t B, uint32_t addr, uint32_t type2, uint32_t index) {
    return aotSitePopVar(ctx, B + 1, (addr >> 2) | (type2 << 28), 0xA0000000u | index);
}

// ---[ the draws ]---

// The table's rows: to the Split adapter's entry, or each to the renderer's drawSpritePart in order (what
// Renderer_drawSpritePartExt calls for a part that is left after the clip), with ctx->ip at the row's call, the table
// counted by why the adapter did not draw it (sfDraw says each cause's first).
static SF_CODE void sfFlush(VMContext* ctx, Renderer* renderer) {
    uint32_t n = sfTab.n;
    sfTab.n = 0;
    if (n == 0) return;
    sfCount[SF_ROWS] += n;
    uint32_t got = CTR_STRIPS_ABSENT;
    if (CTR_STRIPS_FN != nullptr) got = CTR_STRIPS_FN(renderer, sfTab.tpag, sfRows, n, sfTab.colour, sfTab.alpha);
    _Static_assert((int) SF_ADAPTED - SF_ABSENT == CTR_STRIPS_TAKEN); // the answers are the counts in their order
    sfCount[SF_ABSENT + (int) got]++;
    if (got == CTR_STRIPS_TAKEN) return;
    for (uint32_t j = 0; n > j; j++) {
        const CtrStripPart* p = &sfRows[j];
        ctx->ip = sfSecond[j] ? 0x324u : 0x244u;
        renderer->vtable->drawSpritePart(renderer, sfTab.tpag, p->sx, p->sy, p->sw, p->sh, p->x, p->y, p->xs, p->ys, 0.0f, 0.0f, 0.0f,
                                         sfTab.colour, sfTab.alpha);
    }
}

// The capture table's drawSpritePart: the call the builtin makes, kept.
static SF_CODE void sfCapPart(Renderer* renderer, int32_t tpagIndex, float srcOffX, float srcOffY, float srcW, float srcH, float x, float y,
                              float xscale, float yscale, float angleDeg, float pivotX, float pivotY, uint32_t color, float alpha) {
    (void) renderer;
    sfCapCall.got = 1;
    sfCapCall.tpag = tpagIndex;
    sfCapCall.colour = color;
    sfCapCall.alpha = alpha;
    sfCapCall.angle = angleDeg;
    sfCapCall.px = pivotX;
    sfCapCall.py = pivotY;
    sfCapCall.row = (CtrStripPart) { srcOffX, srcOffY, srcW, srcH, x, y, xscale, yscale };
}

// One draw_sprite_part_ext call of the event (args as its pushes make them): the registered builtin under the capture
// table, at the call's ctx->ip, and its renderer call to the table (a call no row can carry, which the builtin never
// makes: its angle and pivot are 0, goes to the renderer in order after the rows before it).
static SF_CODE void sfPart(VMContext* ctx, Renderer* renderer, RValue* args, uint32_t second) {
    sfCapCall.got = 0;
    ctx->ip = second ? 0x324u : 0x244u;
    if (renderer == nullptr) {
        (void) sfDrawFn(ctx, args, 12); // (the builtin returns at once)
        return;
    }
    RendererVtable* real = renderer->vtable;
    renderer->vtable = &sfCap;
    (void) sfDrawFn(ctx, args, 12);
    renderer->vtable = real;
    if (sfCapCall.got == 0) return;
    float a = sfCapCall.alpha, b = sfTab.alpha;
    uint32_t ab, bb, odd;
    memcpy(&ab, &a, 4);
    memcpy(&bb, &b, 4);
    memcpy(&odd, &sfCapCall.angle, 4);
    uint32_t p1, p2;
    memcpy(&p1, &sfCapCall.px, 4);
    memcpy(&p2, &sfCapCall.py, 4);
    odd |= p1 | p2;
    if (sfTab.n != 0 && (sfTab.n == SF_TABLE || odd != 0 || sfCapCall.tpag != sfTab.tpag || sfCapCall.colour != sfTab.colour || ab != bb))
        sfFlush(ctx, renderer);
    if (odd != 0) {
        sfCount[SF_ODD]++;
        const CtrStripPart* p = &sfCapCall.row;
        ctx->ip = second ? 0x324u : 0x244u;
        real->drawSpritePart(renderer, sfCapCall.tpag, p->sx, p->sy, p->sw, p->sh, p->x, p->y, p->xs, p->ys, sfCapCall.angle, sfCapCall.px,
                             sfCapCall.py, sfCapCall.colour, sfCapCall.alpha);
        return;
    }
    if (sfTab.n == 0) {
        sfTab.tpag = sfCapCall.tpag;
        sfTab.colour = sfCapCall.colour;
        sfTab.alpha = sfCapCall.alpha;
    }
    sfRows[sfTab.n] = sfCapCall.row;
    sfSecond[sfTab.n] = (uint8_t) second;
    sfTab.n++;
}

// ---[ the event ]---

static SF_COLD void sfReport(Runner* runner) {
    uint32_t sum = 0;
    for (int k = 0; SF_ADAPTED > k; k++) sum += sfCount[k];
    if (sum == sfCountLogged) return;
    sfCountLogged = sum;
    sfLogAt = runner->frameCount;
    logInfo(sfCountLog, (long) runner->currentRoomIndex, (long) runner->frameCount, (unsigned long) sfCount[SF_FRONT],
            (unsigned long) sfCount[SF_OFF], (unsigned long) sfCount[SF_FIRST], (unsigned long) sfCount[SF_WITH],
            (unsigned long) sfCount[SF_VARS], (unsigned long) sfCount[SF_SHIM], (unsigned long) sfCount[SF_DEOPT],
            (unsigned long) sfCount[SF_ADAPTED], (unsigned long) sfCount[SF_ROWS], (unsigned long) sfCount[SF_ABSENT],
            (unsigned long) sfCount[SF_UNSPLIT], (unsigned long) sfCount[SF_QUIET], (unsigned long) sfCount[SF_UNBATCHED],
            (unsigned long) sfCount[SF_HOLD], (unsigned long) sfCount[SF_HANDOVER], (unsigned long) sfCount[SF_ROUTE],
            (unsigned long) sfCount[SF_FELL], (unsigned long) sfCount[SF_ODD]);
}

// The line of every kind below the served ones that has a count and has had no line: its first firing
static SF_COLD void sfFirsts(VMContext* ctx) {
    const Instance* inst = (const Instance*) ctx->currentInstance;
    for (int k = SF_FIRST; SF_ADAPTED > k; k++) {
        if (sfCount[k] == 0 || (sfCountSeen >> k & 1u) != 0) continue;
        sfCountSeen |= 1u << k;
        logInfo(sfFallLog, sfCountNames[k], (SF_EXPECTED >> k & 1u) != 0 ? "expected" : "unexpected",
                inst != nullptr ? (long) inst->objectIndex : -1L, (long) ctx->runner->frameCount);
    }
}

// A count, and its line the first time it fires
static SF_COLD void sfFall(VMContext* ctx, int kind) {
    sfCount[kind]++;
    sfFirsts(ctx);
}

// The read-only pass: 0 when the front takes the frame, else the count it falls to. sv gets the instance
// variables' slots; rd the pushes of view_xview[0], view_wview[0] and room_width, as the event's sites make them.
static SF_CODE int sfDecide(VMContext* ctx, Instance* inst, RValue** sv, RValue* rd) {
    if (inst == nullptr || inst->objectIndex == STRUCT_OBJECT_INDEX) return SF_VARS;
    if (ctx->funcCallCache[sfFn[F_DRAW]].builtin != (void*) sfDrawFn) return SF_SHIM;
    uint32_t missing = 0, bad = 0;
    for (int k = 0; V_N > k; k++) {
        RValue* p = IntRValueHashMap_findSlot(&inst->selfVars, sfVid[k]);
        sv[k] = p;
        if (p == nullptr) missing |= 1u << k;
        else if (!vmIsPlainNumber(p->type) || p->ownsReference) bad |= 1u << k;
    }
    if (missing == SF_FIRST_MASK && bad == 0) return SF_FIRST;
    uint32_t site = 0;
    if (missing == 0 && bad == 0) {
        // the with-block runs when ftimer, after the event's increment, is 671
        RValue t;
        sfOpK(&t, sv[V_FTIMER], 1, VM_ARITH_ADD);
        if (sfCmpK(&t, (GMLReal) 671, CMP_EQ)) return SF_WITH;
        // the builtin variables, each as its site pushes it (reads only; the stack above the top is scratch)
        Variable* V = ctx->dataWin->vari.variables;
        int32_t B = ctx->stack.top;
        RValue* S = &ctx->stack.slots[B];
        sfInt(&S[0], -1, SF_T_INT16);
        sfInt(&S[1], 0, SF_T_INT16);
        site |= aotSitePushArray(ctx, B + 2, AOT_SITE_WORD(0x88, 8, 2, 1), &V[sfVar[B_XVIEW]]);
        rd[0] = S[0];
        sfInt(&S[1], -1, SF_T_INT16);
        sfInt(&S[2], 0, SF_T_INT16);
        site |= aotSitePushArray(ctx, B + 3, AOT_SITE_WORD(0xB0, 8, 3, 2), &V[sfVar[B_WVIEW]]);
        rd[1] = S[1];
        site |= aotSiteSelfBltn(ctx, B, AOT_SITE_WORD(0x1B4, 8, 5, 6), &V[sfVar[B_RW]]);
        rd[2] = S[0];
        ctx->stack.top = B;
        // rside's Add and room_width's Div take numbers only on their fast paths
        if (site == 0 && vmIsPlainNumber(rd[0].type) && vmIsPlainNumber(rd[1].type) && vmIsPlainNumber(rd[2].type)) return 0;
    }
#if defined(CTRPORT_STRIPFRONT_COUNT)
    static uint32_t seen[4] SF_BSS;
    uint32_t key[4] = {missing, bad, site, 1};
    if (memcmp(seen, key, sizeof key) != 0) {
        memcpy(seen, key, sizeof key);
        logInfo(sfVarLog, (int) inst->objectIndex, (unsigned long) missing, (unsigned long) bad, (unsigned long) site);
    }
#endif
    return SF_VARS;
}

static SF_CODE RValue sfDraw(VMContext* ctx) {
    if (CtrStripfront_off) {
        sfCount[SF_OFF]++;
        return sfGen(ctx);
    }
    Instance* inst = (Instance*) ctx->currentInstance;
    RValue* sv[V_N];
    RValue rd[3];
    int why = sfDecide(ctx, inst, sv, rd);
#if defined(CTRPORT_STRIPFRONT_FALLBACK)
    if (why == 0) {
        sfCount[SF_FRONT]++;
        return sfGen(ctx);
    }
#endif
    if (why != 0) {
        sfFall(ctx, why);
        return sfGen(ctx);
    }
    sfCount[SF_FRONT]++;
    Runner* runner = ctx->runner;
    const int32_t B = ctx->stack.top;
    RValue* S = &ctx->stack.slots[B];
    __asm__("" : "+r"(S));
    uint32_t ip = 0;
    RValue t;

    // the defaults of edge and part
    if (sfCmpK(sv[V_EDGE], (GMLReal) 0, CMP_EQ)) sfSetK(sv[V_EDGE], (GMLReal) aotBitsDouble(0x3FB999999999999AULL));
    if (sfCmpK(sv[V_PART], (GMLReal) 0, CMP_EQ)) sfSetK(sv[V_PART], (GMLReal) 1);
    // wp, hp, lside, rside, side, curx, size
    sfDiv(ctx, &t, sv[V_W0], sv[V_PART]);
    sfSet(sv[V_WP], &t, GML_TYPE_VARIABLE);
    sfDiv(ctx, &t, sv[V_H0], sv[V_PART]);
    sfSet(sv[V_HP], &t, GML_TYPE_VARIABLE);
    t = rd[0];
    sfSet(sv[V_LSIDE], &t, GML_TYPE_VARIABLE);
    t = rd[0];
    (void) vmArithNumbers(&t, &rd[1], VM_ARITH_ADD, GML_TYPE_VARIABLE);
    __asm__("" : "+m"(t));
    sfSet(sv[V_RSIDE], &t, GML_TYPE_VARIABLE);
    sfSetK(sv[V_SIDE], (GMLReal) 0);
    sfSetK(sv[V_CURX], (GMLReal) 0);
    sfSetK(sv[V_SIZE], (GMLReal) 1);
    // the hue step: col + 1, color = make_color_hsv(col, 233, 200), col back to 0 past 254
    sfOpK(&t, sv[V_COL], 1, VM_ARITH_ADD);
    sfSet(sv[V_COL], &t, GML_TYPE_VARIABLE);
    sfInt(&S[0], 200, GML_TYPE_VARIABLE);
    sfInt(&S[1], 233, GML_TYPE_VARIABLE);
    vmWeakCopyInto(&S[2], sv[V_COL]);
    if ((ip = sfCall(ctx, B, 0x118, 3, sfFn[F_HSV], false)) != 0) goto deopt;
    sfSet(sv[V_COLOR], &S[0], GML_TYPE_VARIABLE);
    if (sfCmpK(sv[V_COL], (GMLReal) 254, CMP_GT)) sfSetK(sv[V_COL], (GMLReal) 0);
    sfSetK(sv[V_I], (GMLReal) 0);

    // the columns
    {
        Renderer* renderer = runner->renderer;
        // the calls' arguments no column changes, as their pushes make them: image, image_index, top 0, height 999,
        // color, image_alpha (the columns' writes are to i alone)
        RValue args[12];
        vmWeakCopyInto(&args[0], sv[V_IMAGE]);
        sfReal(&args[1], (GMLReal) inst->imageIndex, GML_TYPE_VARIABLE);
        sfInt(&args[3], 0, GML_TYPE_VARIABLE);
        sfInt(&args[5], 999, GML_TYPE_VARIABLE);
        vmWeakCopyInto(&args[10], sv[V_COLOR]);
        sfReal(&args[11], (GMLReal) inst->imageAlpha, GML_TYPE_VARIABLE);
        if (renderer != nullptr) {
            sfCap = *renderer->vtable;
            sfCap.drawSpritePart = sfCapPart;
        }
        sfTab.n = 0;
        // the values the column's calls share: wp, x, room_width / 2 (each a real: wp from its Div, x an instance
        // field, the Div's result)
        GMLReal wp = sv[V_WP]->real, x = (GMLReal) inst->x, two = 2, six = 6, zero = 0;
        SF_OPQ(wp);
        SF_OPQ(x);
        SF_OPQ(two);
        SF_OPQ(six);
        SF_OPQ(zero);
        RValue half;
        sfReal(&half, two, GML_TYPE_DOUBLE);
        sfDiv(ctx, &t, &rd[2], &half);
        GMLReal rw2 = t.real;
        SF_OPQ(rw2);
        // At most two rows per column, including the ones captured through sfPart. Only bypass
        // sfPart's capacity check when the entire loop fits without an intermediate flush.
        const TexturePageItem* item = nullptr;
        if (renderer != nullptr && CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL) {
            GMLReal limit = RValue_toReal(*sv[V_PART]);
            if (limit >= 1 && limit <= SF_TABLE / 2 && (GMLReal) (int) limit == limit) {
                int32_t sub = RValue_toInt32(args[1]);
                if (sub < 0) sub = (int32_t) inst->imageIndex;
                int32_t ti = Renderer_resolveTPAGIndex(renderer->dataWin, RValue_toInt32(args[0]), sub);
                if (ti >= 0) {
                    item = &renderer->dataWin->tpag.items[ti];
                    sfTab.tpag = ti;
                    sfTab.colour = RValue_toColour(args[10]);
                    sfTab.alpha = (float) RValue_toReal(args[11]);
                }
            }
        }
        // while i < part (i is a real: stored 0 above, then i + 1)
        while (vmCmpNumbers(sv[V_I], sv[V_PART], CMP_LT) == 1) {
            GMLReal i = sv[V_I]->real;
            SF_OPQ(i);
            GMLReal m = wp * i; // the column's left edge in the source and its width
            SF_OPQ(m);
            GMLReal h = m / two;
            SF_OPQ(h);
            GMLReal y = zero - h;
            SF_OPQ(y);
            GMLReal left = m + x;
            SF_OPQ(left);
            GMLReal x1 = rw2 + m;
            SF_OPQ(x1);
            x1 = x1 - six;
            SF_OPQ(x1);
            GMLReal x2 = rw2 - m;
            SF_OPQ(x2);
            x2 = x2 + six;
            SF_OPQ(x2);
            GMLReal ni = -i;
            SF_OPQ(ni);
            if (item != nullptr && item->targetY == 0 && (float) left >= item->targetX) {
                // Renderer_drawSpritePartExt's untranslated clip, the same for the mirrored call. GCC may make either
                // copy's limit (sourceWidth + targetX) - left: the same float, since left - targetX and sourceWidth +
                // targetX are exact (whole 16-bit fields, left < 2^24).
                float sx = (float) left - item->targetX;
                float sw = (float) m;
                if (sw > item->sourceWidth - sx) sw = item->sourceWidth - sx;
                float sh = item->sourceHeight < 999 ? (float) item->sourceHeight : 999.0f;
                ctx->ip = 0x324u;
                if (sw > 0 && sh > 0) {
                    uint32_t j = sfTab.n;
                    sfRows[j] = (CtrStripPart) { sx, 0, sw, sh, (float) x1, (float) y, (float) i, (float) i };
                    sfRows[j + 1] = (CtrStripPart) { sx, 0, sw, sh, (float) x2, (float) y, (float) ni, (float) i };
                    sfSecond[j] = 0;
                    sfSecond[j + 1] = 1;
                    sfTab.n = j + 2;
                }
            } else {
                sfReal(&args[2], left, GML_TYPE_VARIABLE);
                sfReal(&args[4], m, GML_TYPE_VARIABLE);
                sfReal(&args[6], x1, GML_TYPE_VARIABLE);
                sfReal(&args[7], y, GML_TYPE_VARIABLE);
                sfReal(&args[8], i, GML_TYPE_VARIABLE);
                sfReal(&args[9], i, GML_TYPE_VARIABLE);
                sfPart(ctx, renderer, args, 0);
                sfReal(&args[6], x2, GML_TYPE_VARIABLE);
                sfReal(&args[8], ni, GML_TYPE_VARIABLE);
                sfPart(ctx, renderer, args, 1);
            }
            sfOpK(&t, sv[V_I], 1, VM_ARITH_ADD);
            sfSet(sv[V_I], &t, GML_TYPE_VARIABLE);
        }
        if (renderer != nullptr) sfFlush(ctx, renderer);
        uint32_t fell = 0;
        for (int k = SF_ODD; SF_ADAPTED > k; k++) fell |= (uint32_t) (sfCount[k] != 0) << k;
        if ((fell & ~sfCountSeen) != 0) sfFirsts(ctx);
    }

    // the scroll: x += rotspeed, wrapped into 0..800
    sfReal(&S[0], (GMLReal) inst->x, GML_TYPE_VARIABLE);
    vmWeakCopyInto(&S[1], sv[V_ROT]);
    (void) vmArithNumbers(&S[0], &S[1], VM_ARITH_ADD, GML_TYPE_VARIABLE);
    __asm__("" : "+m"(S[0]));
    if ((ip = sfPopBuiltin(ctx, B, 0x358, GML_TYPE_VARIABLE, sfVar[B_X])) != 0) goto deopt;
    sfReal(&t, (GMLReal) inst->x, GML_TYPE_VARIABLE);
    if (sfCmpK(&t, (GMLReal) 800, CMP_GT)) {
        sfReal(&S[0], (GMLReal) inst->x, GML_TYPE_VARIABLE);
        sfOpK(&S[0], &S[0], 800, VM_ARITH_SUB);
        if ((ip = sfPopBuiltin(ctx, B, 0x384, GML_TYPE_VARIABLE, sfVar[B_X])) != 0) goto deopt;
    }
    sfReal(&t, (GMLReal) inst->x, GML_TYPE_VARIABLE);
    if (sfCmpK(&t, (GMLReal) 0, CMP_LT)) {
        sfReal(&S[0], (GMLReal) inst->x, GML_TYPE_VARIABLE);
        sfOpK(&S[0], &S[0], 800, VM_ARITH_ADD);
        if ((ip = sfPopBuiltin(ctx, B, 0x3B0, GML_TYPE_VARIABLE, sfVar[B_X])) != 0) goto deopt;
    }
    ctx->stack.top = B;
    sfOpK(&t, sv[V_FTIMER], 1, VM_ARITH_ADD);
    sfSet(sv[V_FTIMER], &t, GML_TYPE_VARIABLE);

    // the flash: falpha up over ftimer 631-670, down (image_alpha 0.5) over 671-684, a white fill each such frame
    for (int up = 1; up >= 0; up--) {
        bool on = up ? sfCmpK(sv[V_FTIMER], (GMLReal) 630, CMP_GT) && sfCmpK(sv[V_FTIMER], (GMLReal) 671, CMP_LT)
                     : sfCmpK(sv[V_FTIMER], (GMLReal) 671, CMP_GTE) && sfCmpK(sv[V_FTIMER], (GMLReal) 685, CMP_LT);
        if (!on) continue;
        const uint32_t at = up ? 0x428u : 0x4E4u; // draw_set_alpha's call; the rest follow it as in the bytecode
        if (!up) {
            sfReal(&S[0], (GMLReal) aotBitsDouble(0x3FE0000000000000ULL), SF_T_DOUBLE);
            if ((ip = sfPopBuiltin(ctx, B, 0x4B4, SF_T_DOUBLE, sfVar[B_IALPHA])) != 0) goto deopt;
        }
        if (up) sfOpR(&t, sv[V_FALPHA], (GMLReal) aotBitsDouble(0x3F9999999999999AULL), VM_ARITH_ADD);
        else sfOpR(&t, sv[V_FALPHA], (GMLReal) aotBitsDouble(0x3FB999999999999AULL), VM_ARITH_SUB);
        sfSet(sv[V_FALPHA], &t, GML_TYPE_VARIABLE);
        vmWeakCopyInto(&S[0], sv[V_FALPHA]);
        if ((ip = sfCallZ(ctx, B, at, 1, sfFn[F_ALPHA], false)) != 0) goto deopt;
        sfInt(&S[0], 16777215, GML_TYPE_VARIABLE);
        if ((ip = sfCallZ(ctx, B, at + 0x18, 1, sfFn[F_COLOR], false)) != 0) goto deopt;
        sfInt(&S[0], 999, GML_TYPE_VARIABLE);
        sfInt(&S[1], 999, GML_TYPE_VARIABLE);
        sfInt(&S[2], -10, GML_TYPE_VARIABLE);
        sfInt(&S[3], -10, GML_TYPE_VARIABLE);
        if ((ip = sfCallZ(ctx, B, at + 0x44, 4, sfFn[F_FILL], true)) != 0) goto deopt;
        // a script may insert variables (it moves slots only then): look the event's two up again
        sv[V_FTIMER] = IntRValueHashMap_findSlot(&inst->selfVars, sfVid[V_FTIMER]);
        sv[V_FALPHA] = IntRValueHashMap_findSlot(&inst->selfVars, sfVid[V_FALPHA]);
        if (sv[V_FTIMER] == nullptr || sv[V_FALPHA] == nullptr) {
            // the event's next reads of them would go the interpreter's way: hand over after the script's Popz
            ip = at + 0x50;
            ctx->stack.top = B;
            goto deopt;
        }
    }

    // draw_set_alpha(1)
    sfInt(&S[0], 1, GML_TYPE_VARIABLE);
    if ((ip = sfCallZ(ctx, B, 0x5B8, 1, sfFn[F_ALPHA], false)) != 0) goto deopt;
    ctx->stack.top = B;
    if (runner->frameCount - sfLogAt >= 600) sfReport(runner);
    return aotx_scriptFallthroughReturnValue(ctx);
deopt:
    sfFall(ctx, SF_DEOPT);
    return aotDeopt(ctx, sfK, ip);
}

// ---[ binding ]---

// The lookups, once per data.win: 0 when all match, else the step that didn't (for the log).
static SF_COLD int32_t sfCheck(DataWin* dw) {
    int32_t found = -1;
    for (uint32_t i = 0; dw->code.count > i; i++) {
        CodeEntry* code = &dw->code.entries[i];
        if (code->length != sfPin[0] || code->offset > code->length || code->name == nullptr) continue;
        uint32_t nh = 0x811C9DC5u;
        for (const char* c = code->name; *c != '\0'; c++) nh = (nh ^ (uint8_t) *c) * 0x01000193u;
        const uint8_t* bytes = nh == sfPin[1] ? DataWin_codeBytes(dw, code) : nullptr;
        if (bytes == nullptr) continue;
        uint64_t h = 0xCBF29CE484222325ull;
        for (uint32_t j = code->offset; code->length > j; j++) h = (h ^ bytes[j]) * 0x100000001B3ull;
        if (h != (((uint64_t) sfPin[3] << 32) | sfPin[2])) continue;
        if (found >= 0) return 2;
        found = (int32_t) i;
    }
    if (0 > found) return 1;
    // the generated function: aotBind's first entry of this name, which must match as aotMatches checks it
    CodeEntry* code = &dw->code.entries[found];
    const AotEntry* en = nullptr;
    for (uint32_t e = 0; aotTable.entryCount > e; e++) {
        const AotEntry* c = &aotTable.entries[e];
        if (c->fn == nullptr || strcmp(c->codeName, code->name) != 0) continue;
        if (c->offset != code->offset || c->blobLength != code->length || c->end != code->length
            || c->digest != (((uint64_t) sfPin[3] << 32) | sfPin[2]))
            return 3;
        for (uint32_t i = 0; c->varCount > i; i++) {
            const AotVarRef* r = &c->vars[i];
            Variable* v = r->index < dw->vari.variableCount ? &dw->vari.variables[r->index] : nullptr;
            if (v == nullptr || v->varID != r->varID || v->instanceType != r->instanceType || v->name == nullptr
                || strcmp(v->name, r->name) != 0)
                return 4;
        }
        for (uint32_t i = 0; c->funcCount > i; i++) {
            const AotFuncRef* r = &c->funcs[i];
            if (r->index >= dw->func.functionCount || dw->func.functions[r->index].name == nullptr
                || strcmp(dw->func.functions[r->index].name, r->name) != 0)
                return 5;
        }
        en = c;
        sfK = e;
        break;
    }
    if (en == nullptr) return 6;
    // the event's variables and functions in the generated function's lists: one entry each, on self
    const char* name = sfNames;
    __asm__("" : "+r"(name));
    for (int k = 0; V_N + B_N + F_N > k; k++, name += strlen(name) + 1) {
        int32_t at = -1;
        if (k >= V_N + B_N) {
            for (uint32_t i = 0; en->funcCount > i; i++) {
                if (strcmp(en->funcs[i].name, name) != 0) continue;
                if (at >= 0 && (uint32_t) at != en->funcs[i].index) return 7;
                at = (int32_t) en->funcs[i].index;
            }
            if (0 > at) return 8;
            sfFn[k - V_N - B_N] = (uint32_t) at;
            continue;
        }
        int32_t id = 0;
        for (uint32_t i = 0; en->varCount > i; i++) {
            const AotVarRef* r = &en->vars[i];
            if (r->instanceType != INSTANCE_SELF || strcmp(r->name, name) != 0) continue;
            if (at >= 0 && (uint32_t) at != r->index) return 9;
            at = (int32_t) r->index;
            id = r->varID;
        }
        if (0 > at) return 10;
        // an instance variable has an id; a builtin one is VARIABLE_BUILTIN
        if (k < V_N ? 0 > id : id != VARIABLE_BUILTIN) return 11;
        if (k < V_N) sfVid[k] = id;
        else sfVar[k - V_N] = (uint32_t) at;
    }
    sfGen = en->fn;
    sfCode = found;
    return 0;
}

// Checks (once per data.win) and binds the front over the Draw's generated function (or its entry not looked up yet);
// whether the front is bound.
SF_COLD bool StripFront_bind(VMContext* ctx) {
    if (ctx == nullptr || ctx->dataWin == nullptr) return false;
    DataWin* dw = ctx->dataWin;
    int32_t step = 0;
    if (sfChecked != dw) {
        sfChecked = dw;
        sfCode = -1;
        sfGen = nullptr;
        sfLogged = false;
        step = sfCheck(dw);
        if (step != 0) sfCode = -1;
    }
    bool bound = sfCode >= 0 && IS_WAD16_OR_HIGHER(ctx) && ctx->funcCallCacheCount == dw->func.functionCount;
    for (int k = 0; bound && F_N > k; k++) bound = ctx->funcCallCacheCount > sfFn[k];
    // the registered draw_sprite_part_ext: what the front's draws stand for (sfDecide compares the cache with it)
    sfDrawFn = bound ? VM_findBuiltin(ctx, "draw_sprite_part_ext") : nullptr;
    bound = bound && sfDrawFn != nullptr && VM_aotSwapFront(ctx, sfCode, sfDraw, sfGen);
    if ((bound && !sfLogged) || step != 0) {
        sfLogged = true;
        logInfo(sfBindLog, (long) (bound ? sfCode : -step));
    }
    return bound;
}

#if defined(__3DS__)
// The prefetchRoom chain's link after bulletsplit's: binds the front after each room change, then the next link.
SF_COLD void CTR_PREFETCHROOM_STRIPFRONT(Renderer* renderer) {
    Runner* runner = renderer != nullptr ? renderer->runner : nullptr;
    if (runner != nullptr && runner->vmContext != nullptr) (void) StripFront_bind(runner->vmContext);
    if (runner != nullptr) sfReport(runner);
    CTR_PREFETCHROOM_AFTER_STRIPFRONT(renderer);
}
#endif

#endif
