// A batch of rows through the draw path: many part calls of one item under one bracket (the producer is
// diag/ctr_m0b_fast.inc's CtrM0b_strips, the backend side ctr_drawpath_rows.inc). A row whose box is not proved
// (`unknown`) may be in it: it is admitted when the renderer makes nothing of it, and of its copies, under every put.
#pragma once

#include "ctr_place_piece.h"
#include "ctr_stripfront.h"

typedef struct CtrDrawpathRows {
    const CtrStripPart* rows;   // the calls, in order
    const CtrStripPart* copies; // their REFLECT copies, row by row, piece by piece
    const uint8_t (*copyN)[2];  // how many each row has under each piece
    const uint8_t* unknown;     // 1: the row's box is not proved
    uint32_t n;
    int32_t tpag;
    uint32_t extend; // what a row's own bracket would carry (CtrPlaceDraw.extend)
} CtrDrawpathRows;

enum {
    // Besides CTR_PLACE_WHOLE. No kind's callback has had the draw, the draw check has no record of it, and nothing
    // is begun (no endDraw: each row then goes by itself, row 0's own bracket first):
    CTR_ROWS_NO_DRAWS = 64, // a registered draw callback could refuse
    CTR_ROWS_NO_PIECES,     // the draw path does not take the bracket whole, or a test word is on
    CTR_ROWS_NO_PROOF,      // a row or copy is not certified (or no put shows)
    // The set is in force as row 0's own bracket would list it, and row 0's callbacks have had its draw (that bracket
    // finds a repeat); the draw check has no record and nothing is begun (each row then goes by itself):
    CTR_ROWS_VIEW, // what is in force is not what was certified
};

// Strong in a draw path build (a file of the pair without its define fails the link); without one a batch is never taken.
#if defined(CTRPORT_DRAWPATH)
// The bracket of the batch: `draw` row 0's draw with its pieces as moves, extend and ink 0. Taken, row 0's callbacks
// have been run (after the batch is certified and in force), and the draw check has the bracket's begin.
uint32_t CtrDrawpath_beginRows(Renderer* renderer, const CtrPlaceDraw* draw, const CtrDrawpathRows* rows);
// Before each later row's calls: its draw callbacks, unless its own bracket would be the equal-draw test's. `draw` is
// the row's own draw (`extend` as its own bracket would carry it).
void CtrDrawpath_rowDraw(Renderer* renderer, const CtrPlaceDraw* draw);
#else
static inline uint32_t CtrDrawpath_beginRows(Renderer* renderer, const CtrPlaceDraw* draw, const CtrDrawpathRows* rows) {
    return (void) renderer, (void) draw, (void) rows, (uint32_t) CTR_ROWS_NO_PIECES;
}
static inline void CtrDrawpath_rowDraw(Renderer* renderer, const CtrPlaceDraw* draw) { (void) renderer, (void) draw; }
#endif
