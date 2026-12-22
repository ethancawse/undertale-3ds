// The native SAVE prompt's page as the Bottom LCD shows it (UNDERTALE). The renderer is the provider; the SAVE touch
// reader (ctr_touchshops_read.h) is the only consumer. The provider stages a page only from one native normal Draw of
// the overworld controller under (interact, menuno) = (5, 4) whose visible label ink reached the Bottom picture: both
// Choice labels in their native order, or the Result label alone (a neutral Result, whose label is not drawn, never
// adopts). The page adopts only after its Bottom transfer completed and the LCD scanned it out (the lift's scanout
// receipt, ctr_gpu_queue.c), and it is revoked by a native close, a room change or restart, a replaced or failed
// Bottom picture, a display, screen, yield, exit or APT change.
#ifndef CTR_SAVEPAGE_H
#define CTR_SAVEPAGE_H

#include <stdbool.h>
#include <stdint.h>
#include "ctr_bottom_view.h"

enum { CTR_SAVEPAGE_CHOICES = 1, CTR_SAVEPAGE_RESULT = 2 };

typedef struct {
    uint32_t owner;       // instanceId of the unique live, visible overworld controller that drew the page
    uint32_t actionToken; // nonzero, never reused: constant while this page stays adopted, new after any revocation
    uint8_t phase;        // CTR_SAVEPAGE_CHOICES or CTR_SAVEPAGE_RESULT, as adopted on the LCD
    uint8_t japanese;     // the labels used the Japanese font
    int8_t cursor;        // live global.menucoord[4]: 0 or 1 with CHOICES, 2 with RESULT
    CtrBottomView view;   // Bottom pixel -> live view 0 room coordinates (room = roomX0 + px * roomPerPx)
    int16_t clipX0, clipY0, clipX1, clipY1; // half-open Bottom pixel rectangle the page covers
} CtrSavePage;

struct Runner;
// Main thread, outside the gate and pacer locks. True only for an adopted page whose runner, owner (unique, live,
// visible), native (5, 4), cursor class, language, route (game on the Bottom, or the Other screen's popup) and live view
// 0 still match. No side effect on the consumer.
bool CtrSavePage_adopted(struct Runner* runner, CtrSavePage* out);

struct Renderer;
// Old's box cache: a retained prefix cannot lend missing SAVE label backing or prove an elevator's visible list.
bool CtrSavePage_keepBox(const struct Renderer* renderer, uint32_t prefix, int32_t appW, int32_t appH);

#endif
