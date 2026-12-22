// The strips front's row (z_stripfront.c) and its hand-over to the Split route's adapter (diag/ctr_m0b_fast.inc,
// CtrM0b_strips). A row is one draw_sprite_part_ext call of the strips as the builtin's call to the
// renderer's drawSpritePart makes it (after Renderer_drawSpritePartExt's clip): its arguments in that order (the
// item, colour and alpha are the table's, the angle and pivot 0). The layout is compose_extend.h's
// ComposeExtendPart, field for field (the adapter asserts it).
#pragma once

#include <stdint.h>

typedef struct {
    float sx, sy, sw, sh; // the source rectangle (left, top, width, height) after the clip
    float x, y, xs, ys;   // the position and the scales
} CtrStripPart;

struct Renderer;
// The adapter's entry for a table of rows (weak in z_stripfront.c: absent in builds without the adapter): taken when
// it drew all n rows, in order, as the renderer's drawSpritePart would have drawn each; every other answer drew
// nothing (the front then calls drawSpritePart for each row itself, counted by the answer).
// Each answer's class is the adapter's, from its state at the frame (z_stripfront.c counts and logs them by these names).
enum {
    CTR_STRIPS_ABSENT,      // the front's own: there is no adapter (expected)
    CTR_STRIPS_UNSPLIT,     // the frame is not split: the game's own draws (expected)
    CTR_STRIPS_QUIET,       // refused as M0B_STRIP_QUIET: each row's entry drops it (expected)
    CTR_STRIPS_UNBATCHED,   // refused as M0B_STRIP_LEFT, _SHAPE or _CROSS: a frame the batch does not carry by design (expected)
    CTR_STRIPS_HOLD_RECORD, // a frame hold records the frame: its recorder is over the fast part entry (expected)
    CTR_STRIPS_HANDOVER,    // the adapter's own expected hand-over (m0baHandover) ended the interval: the existing route's (expected)
    CTR_STRIPS_ROUTE,       // any other split frame the adapter's fast part entry does not draw (unexpected)
    CTR_STRIPS_FELL,        // refused: the adapter has counted why (M0B_STRIP_PIECES, _DRAWS, _PROOF, _VIEW, _COPIES; unexpected)
    CTR_STRIPS_TAKEN
};
// The entry a front calls (weak) is CTR_STRIPS_FN. Without the cameras it is the adapter's body, CtrM0b_strips. A
// two-camera build (CTRPORT_TWOCAM) declares only the cameras' dispatch, CtrM0b_twocamStrips (diag/ctr_m0b_twocam.inc:
// a live camera frame is the cameras', every other call the body, its answer as it is): the body keeps its stock name,
// bytes and slot there but no header declares it, so a front cannot pass the cameras by (an undeclared call does not
// compile).
#if defined(CTRPORT_TWOCAM)
uint32_t CtrM0b_twocamStrips(struct Renderer* renderer, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha);
#define CTR_STRIPS_FN CtrM0b_twocamStrips
#else
uint32_t CtrM0b_strips(struct Renderer* renderer, int32_t tpag, const CtrStripPart* parts, uint32_t n, uint32_t color, float alpha);
#define CTR_STRIPS_FN CtrM0b_strips
#endif
