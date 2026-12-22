// Outermost touch reader. The prior extension pointer remains owned by its chain.
#ifdef ENABLE_WAD16
#include <stdlib.h>
#include "ctr_touchshops_read.h"
#include "ctr_touch_ext.h"
extern bool __real_Nn_sample(const CtrTouchExtIn*, uint32_t*, uint32_t*);
extern uint32_t CtrTouchName_physical(void);
extern bool CtrBattletouch_inputDeferred(void);
extern uint32_t CtrTouchUi_step(TuState*, const TuMenu*, bool, int, int, uint32_t, uint32_t, bool);
typedef struct {
    void* inner;
    TsReader reader;
    TuState gesture;
    Runner* runner;
    Room* room;
    CtrBottomView view;
    uint32_t saveAction;
    uint16_t savePending;
    int8_t saveCursor;
    bool saveLifted, shown;
} TsLive;
#ifdef __arm__
_Static_assert(sizeof(TsLive) <= 256, "shop extension exceeds the approved heap ceiling");
#endif

// Keep a SAVE action out of the generic input queue. Carry at most one key under the still-adopted action
// contract, and do not ask the gesture to acknowledge an arrow before the take that actually sends it.
static __attribute__((noinline)) uint32_t Ts_saveStep(TsLive* live, const TuMenu* m, const CtrTouchExtIn* in,
                                                      int x, int y, bool cut) {
    if (cut || ((in->pressed | in->held) & TOUCH_KEY_ABANDON) || (live->saveLifted && in->pen)
        || (live->savePending && m->cursor != live->saveCursor)) {
        live->savePending = 0;
        live->saveLifted = false;
        Tu_reset(&live->gesture, in->pen);
        return 0;
    }
    bool deferred = CtrBattletouch_inputDeferred();
    if (live->savePending) {
        if ((live->savePending & TOUCH_KEY_ARROWS) && live->gesture.pen && !in->pen) live->saveLifted = true;
        if (deferred) return 0;
        uint32_t key = live->savePending;
        live->savePending = 0;
        if (key == TOUCH_KEY_Z) Tu_reset(&live->gesture, in->pen);
        return key;
    }
    live->saveLifted = false;
    uint32_t key = CtrTouchUi_step(&live->gesture, m, in->pen, x, y, in->pressed, in->held, false);
    if (!deferred || !key) return key;
    live->savePending = (uint16_t) key;
    live->saveCursor = m->cursor;
    return 0;
}

__attribute__((noinline, flatten, section(".text_touchshops"))) TS_ORDER
bool __wrap_Nn_sample(const CtrTouchExtIn* in, uint32_t* pulse, uint32_t* hold) {
    if (!in->state) return __real_Nn_sample(in, pulse, hold);
    TsLive* live = *in->state;
    if (!live) {
        live = calloc(1, sizeof(*live));
        // No memory: nothing below can be read, so the panel's owner is unknown. Claim it with no keys.
        if (!live) { *pulse = *hold = 0; return !in->battle && !in->reset; }
        *in->state = live;
        Tu_reset(&live->gesture, in->pen);
    }
    Runner* r = in->runner;
    TuMenu menu = {0}; CtrBottomView view = {0}; CtrSavePage save;
    uint32_t phase = live->reader.phase;
    const DataWin* data = live->reader.data;
    bool shown = !in->battle && Ts_read(r, &live->reader, &menu, &view, &save);
    uint32_t saveAction = shown ? save.actionToken : 0;
    bool cut = in->reset || live->runner != r || (r && live->room != r->currentRoom)
        || data != live->reader.data || phase != live->reader.phase || shown != live->shown
        || saveAction != live->saveAction || memcmp(&view, &live->view, sizeof(view));
    live->runner = r; live->room = r ? r->currentRoom : NULL;
    live->shown = shown; live->view = view; live->saveAction = saveAction;
    if (!saveAction) { live->savePending = 0; live->saveLifted = false; }
    CtrTouchExtIn ordinary = *in;
    ordinary.state = &live->inner;
    ordinary.reset |= shown;
    bool claimed = __real_Nn_sample(&ordinary, pulse, hold);
    cut |= CtrTouchName_physical() != 0;
    if (!shown) {
        Tu_reset(&live->gesture, in->pen);
        return claimed;
    }
    bool inside = (unsigned) in->px < 320 && (unsigned) in->py < 240;
    if (saveAction) inside &= in->px >= save.clipX0 && in->px < save.clipX1 && in->py >= save.clipY0 && in->py < save.clipY1;
    int x = inside ? (int) (view.roomX0 + ((float) in->px + .5f) * view.roomPerPx) : -32768;
    int y = inside ? (int) (view.roomY0 + ((float) in->py + .5f) * view.roomPerPx) : -32768;
    // SAVE Result uses the adopted pixel clip above. Other text uses its own room-space panel.
    if (menu.ctx == TU_TEXT && (!inside || (!saveAction && !Touch_inside(menu.box, x, y, 0)))) menu.textKey = 0;
    *hold = 0;
    // The main page's typing greeting takes a fresh tap as X, once; everything else keeps the menu path.
    *pulse = saveAction ? Ts_saveStep(live, &menu, in, x, y, cut)
        : !cut && Ts_greeting(r, &live->reader, &live->gesture, in, x, y) ? TOUCH_KEY_X
        : CtrTouchUi_step(&live->gesture, &menu, in->pen, x, y, in->pressed, in->held, cut);
    return !in->reset;
}
#endif
