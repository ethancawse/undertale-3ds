#ifndef CTR_QUICK_H
#define CTR_QUICK_H

#include "runner.h"

// The identity run's saved context is shared with the renderer's private joined entry.
typedef struct {
    uint8_t on, mask, place, creates, siteAsked;
    uint16_t siteObject, creatorObject;
    int32_t evType, evSub, own;
    uint32_t stores, gen, n;
    const VMContext* vm;
} M0bTcIdRun;

static inline __attribute__((always_inline)) bool m0bTcIdSame(const M0bTcIdRun* w, const bool* creates) {
    const VMContext* vm = w->vm;
    const Instance* inst = vm->currentInstance;
    if (vm->currentEventType != w->evType || vm->currentEventSubtype != w->evSub || (uint8_t) *creates != w->creates ||
        (inst == nullptr ? w->own != -1
                         : inst->objectIndex != w->own || inst->siteObject != w->siteObject || inst->siteAsked != w->siteAsked ||
                               inst->creatorObject != w->creatorObject))
        return false;
    return true;
}

// The numeric entry owns the first effect and all VM writeback. A tail can only advance
// the cursor to the LAST issued call; the next call always belongs to the producer.
struct PreparedPart {
    int32_t tpag;
    float left, top, width, height, offset_x, offset_y;
    bool shift_x, shift_y;
};
typedef struct {
    unsigned groups, rows, ip;
    GMLReal dx, dy;
} CtrQuickGrid;
typedef struct {
    GMLReal x, y;
    unsigned group, row;
} CtrQuickCursor;
typedef void (*CtrQuickFn)(VMContext*, Renderer*, const struct PreparedPart*, const CtrQuickGrid*, CtrQuickCursor*);

// Borrow the live fields for one certified frame; never cache the inner table's entry or the camera's set.
// All fields use their existing storage, including effects which another draw can observe before a fold.
typedef __typeof__(((RendererVtable*) 0)->drawSpritePart) CtrQuickPart;
typedef struct {
    const RendererVtable* front;
    RendererVtable* const* inner;
    CtrQuickPart eager;
    M0bTcIdRun* run;
    const bool* creates;
    const uint32_t *stores, *gen;
    const uint8_t *inFull, *camMask;
    uint32_t *seq, *camRun;
    uint16_t* seenAdd;
    uint8_t* seenDirty;
} CtrQuickAccess;

// A borrowed frame, not a cache. Only the producer can resume after the last issued cell.
extern CtrQuickFn CtrQuick_repeat;
extern CtrQuickAccess CtrQuick_access;
extern CtrQuickFn const CtrQuick_backend;
bool CtrQuick_scope(VMContext* ctx, Renderer* renderer, uint32_t* sprites, uint32_t* items);

// Without a loan (CtrQuick_repeat null: Original, and Split's frames the cameras do not hold), the renderer's span of a
// whole grid (ctr_waverbatch.inc quickSpan), or nullptr in a build without it. It draws every cell, groups in order and
// the rows of each in order, the part p at (xs[g], ys[j]), or nothing (a nonzero answer), deciding before any effect.
#define CTR_QUICK_SPAN_MAX 32u // cells in a grid it takes (UNDERTALE's lava grid is 4 x 8)
typedef unsigned (*CtrQuickSpanFn)(Renderer*, const struct PreparedPart* p, const float* xs, unsigned groups, const float* ys,
                                   unsigned rows, float alpha);
extern CtrQuickSpanFn const CtrQuick_span;
// The span's lab and -pt counts (none in the release form), said at the run's exit (CtrQuick_spanReport).
enum {
    CTR_QUICK_SPAN_TAKE,     // grids drawn as a span
    CTR_QUICK_SPAN_CELLS,    // their cells
    CTR_QUICK_SPAN_PRODUCER, // EXPECTED: the producer declined (ctr_quick_numeric.h's checks; the typed region drew it)
    CTR_QUICK_SPAN_GUARD,    // EXPECTED: the live entry or renderer state is not the span's (CtrWaver_emitGuard)
    CTR_QUICK_SPAN_SMART,    // EXPECTED: an item Smart smoothing may average goes through the part entry
    CTR_QUICK_SPAN_COUNTS
};
#ifndef CTRPORT_M0B_T1
extern uint32_t CtrQuick_spanCounts[CTR_QUICK_SPAN_COUNTS];
void CtrQuick_spanReport(void);
#define CTR_QUICK_SPAN_NOTE(k) ((void) ++CtrQuick_spanCounts[k])
#else
#define CTR_QUICK_SPAN_NOTE(k) ((void) 0)
#endif

// What the producer (ctr_quick_numeric.h), the tail and its seat (ctr_drawpath_twocam.inc) did, by class; said and
// zeroed by the battle's report (ctr_neonx_m0b.inc nxReport, "neonx-quick:"). Takes and cells first, then each decline.
// EXPECTED declines change nothing drawn: the typed region, or the producer after the last issued cell, draws the rest
// through the identity part entry as before. UNEXPECTED ones break what the identity frame's certification promised.
// Counted in the lab and -pt forms alone (CTRPORT_M0B_T1 is the release form: no counts, no line).
enum {
    CTR_QUICK_NUM_TAKE,     // the producer took the grid (its first cell drawn)
    CTR_QUICK_TAIL_TAKE,    // the tail advanced past the first cell, including a culled slot
    CTR_QUICK_TAIL_CELLS,   // cells the tail issued (also in neonx-identity's repeat count)
    CTR_QUICK_SEAT_TAKE,    // the tail's seat opened
    CTR_QUICK_SEAT_CELLS,   // of the tail's cells, those issued seated
    CTR_QUICK_DECLINES,     // (the first decline class)
    CTR_QUICK_NUM_CLIP = CTR_QUICK_DECLINES, // EXPECTED: no valid page item, or an empty source clip
    CTR_QUICK_NUM_SHUT,     // EXPECTED: the loan ended in the first cell's draw (a camera fall, which says its own)
    CTR_QUICK_TAIL_NORUN,   // EXPECTED: the first cell opened no identity run (a cache miss, the ordinary answer)
    CTR_QUICK_TAIL_LOAN,    // EXPECTED: the loan changed under the tail (a flush, set or state change)
    CTR_QUICK_TAIL_ALPHA,   // EXPECTED: an alpha outside (0, 1] or quantized to zero
    CTR_QUICK_TAIL_L6B,     // EXPECTED: dpL6bRun refused the cell before the cursor advanced
    CTR_QUICK_SEAT_NO,      // EXPECTED: the seat refused an ordinary cell (the cell is drawn ordinarily)
    CTR_QUICK_UNEXPECTED,   // (the first UNEXPECTED class)
    CTR_QUICK_NUM_STATE = CTR_QUICK_UNEXPECTED, // no instance, a struct, an exception pending or another builtin
    CTR_QUICK_NUM_OPERAND,  // an operand not the verified real shape, or an image index out of range
    CTR_QUICK_NUM_SCOPE,    // not the live renderer, runner and data (CtrQuick_scope)
    CTR_QUICK_NUM_SPRITE,   // a sprite past the original ones, another width variable or a width out of range
    CTR_QUICK_NUM_RANGE,    // a position or row past FLT_MAX / 2
    CTR_QUICK_NUM_LIVE,     // the renderer, data or exception state changed under the producer
    CTR_QUICK_TAIL_ENTRY,   // the inner part entry neither the plain one nor Bonepulse's, or a Bonepulse object
    CTR_QUICK_TAIL_LIVE,    // the renderer or data replaced by a cell the tail issued
    CTR_QUICK_COUNTS
};
#ifndef CTRPORT_M0B_T1
extern uint32_t CtrQuick_counts[CTR_QUICK_COUNTS];
#define CTR_QUICK_NOTE(k) ((void) ++CtrQuick_counts[k])
#else
#define CTR_QUICK_NOTE(k) ((void) 0)
#endif
#endif
