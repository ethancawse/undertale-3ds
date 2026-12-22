// Popup menus extend the shared sample hook; battletouch remains the pen owner.
#ifdef ENABLE_WAD16
#include <stdlib.h>
#define TM_READ_FN static __attribute__((noinline, flatten, section(".aacout.text.touchmenus")))
#define TM_READ_RO __attribute__((section(".aacout.rodata.touchmenus")))
#include "ctr_touchmenus_read.h"
#include "ctr_touch_ext.h"

#define TM_CODE __attribute__((noinline, flatten, section(".aacout.text.touchmenus")))

// The assembler alias in z_touchui.c names its existing scheduler body.
extern uint32_t CtrTouchUi_step(TuState*, const TuMenu*, bool, int, int, uint32_t, uint32_t, bool);
extern bool __real_CtrTouchExt_sample(const CtrTouchExtIn*, uint32_t*, uint32_t*);

typedef struct {
    TmReader reader;
    TuState gesture;
    Runner* runner;
    Room* room;
    Renderer* renderer;
    CtrBottomView view;
    TmLift lift;
    bool shown, reset;
} TmLive;
static TmLive* tmLive __attribute__((section(".bss.touchmenus_late")));

// An ambiguous instance list blocks picking, but does not close an open owner.
static TM_CODE bool Tm_openFloor(Runner* runner, const TmReader* state, int family, uint32_t id) {
    if (!state->named || runner->instancesByObject == NULL || Tm_exists(runner, state->object[TM_BATTLE])) return false;
    Instance** list = runner->instancesByObject[state->object[family]];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* p = list[i];
        if (p->instanceId == id && !p->destroyed && p->active && p->visible
            && Tm_value(p, state->variable[TM_CON]) == 2) return true;
    }
    return false;
}

TM_CODE bool __wrap_CtrTouchExt_sample(const CtrTouchExtIn* in, uint32_t* pulse, uint32_t* hold) {
    Runner* runner = in->runner;
    TmLive* live = tmLive;
    TuMenu menu = {0};
    CtrBottomView view = {0};
    bool eligible = !in->battle && runner != NULL && runner->dataWin != NULL;
    if (eligible && live == NULL && !in->reset) {
        live = calloc(1, sizeof(*live));
        if (live != NULL) { tmLive = live; Tu_reset(&live->gesture, in->pen); }
    }
    bool cut = in->reset;
    bool shown = false, occupied = false;
    if (live != NULL) {
        Room* room = runner != NULL ? runner->currentRoom : NULL;
        Renderer* renderer = runner != NULL ? runner->renderer : NULL;
        bool session = live->runner != runner || live->room != room || live->renderer != renderer
            || (eligible && live->reader.data != runner->dataWin);
        TmLift lift = {0};
        shown = eligible && Tm_read(runner, &live->reader, &menu, &view, &occupied, &lift);
        bool lost = false;
        if (live->lift.selected) {
            int k = live->lift.selected - 1;
            uint32_t before = live->lift.open[k];
            if (!lift.open[k] && !session && eligible
                && Tm_openFloor(runner, &live->reader, TM_ELEVATOR + k, before)) {
                lift.open[k] = before;
                occupied |= !Tm_exists(runner, live->reader.object[TM_WRITER]);
            }
            lost = session || before != lift.open[k];
            if (!lost && !lift.selected) lift.selected = live->lift.selected;
        }
        // Keep a native session even if the first query is not yet possible.
        if (!lift.selected && (!!lift.open[0] != !!lift.open[1])) lift.selected = lift.open[0] ? 1 : 2;
        // A reset edge revokes a floor list only while one is open. The lift slot is shared, and the other user, the
        // SAVE page, has its own revocations (ctr_savepage.h): its prompt opening raises this reset (the overworld
        // reader reserves it), and a forget there dropped the prompt's own first page.
        if (lost || (in->reset && !live->reset && (lift.open[0] || lift.open[1]))) {
            CtrLift_forget();
            // The earlier query from this sample is no longer usable. A
            // still-open list can arm again when the producer shows it.
            if (lift.epoch) { shown = false; lift.epoch = lift.floors = 0; }
        }
        cut |= session || shown != live->shown || lift.epoch != live->lift.epoch
            || ((lift.epoch || live->lift.epoch) && lift.selected != live->lift.selected)
            || lift.floors != live->lift.floors || view.roomX0 != live->view.roomX0
            || view.roomY0 != live->view.roomY0 || view.roomPerPx != live->view.roomPerPx;
        live->runner = runner;
        live->room = room;
        live->renderer = renderer;
        live->shown = shown;
        live->reset = in->reset;
        live->view = view;
        live->lift = lift;
    }
    // Always call the original once: it clears audio provenance and owns its
    // heap extension. A live menu disarms background dialogue input.
    CtrTouchExtIn ordinary = *in;
    ordinary.reset |= occupied;
    bool claimed = __real_CtrTouchExt_sample(&ordinary, pulse, hold);
    if (!shown) {
        if (live != NULL) Tu_reset(&live->gesture, in->pen);
        if (ordinary.reset) { *pulse = *hold = 0; return occupied && !in->reset; }
        // No memory to read a popup: keep the dialogue's own keys, but never let a tap become ordinary Confirm.
        return claimed || (eligible && live == NULL);
    }
    int x = (int) (view.roomX0 + ((float) in->px + 0.5f) * view.roomPerPx);
    int y = (int) (view.roomY0 + ((float) in->py + 0.5f) * view.roomPerPx);
    if (in->px < 0 || in->px >= 320 || in->py < 0 || in->py >= 240) x = y = -32768;
    *hold = 0;
    *pulse = CtrTouchUi_step(&live->gesture, &menu, in->pen, x, y, in->pressed, in->held, cut);
    // These four native handlers have no move-sound call. Their confirmation
    // sounds and all cursor/history writes run through ordinary game input.
    return !in->reset;
}
#endif

// AAC continuations preserve the helpers' original local ELF identities.
// Only these three new branch words occupy the newly appended input.
#ifdef ENABLE_WAD16
#ifdef __3DS__
__asm__(".pushsection .aacout.text.touchoverworld,\"ax\",%progbits\n"
        ".balign 4\n"
        ".global To_only\n.type To_only,%function\nTo_only:\nb Tm_only\n.size To_only,.-To_only\n"
        ".global To_exists\n.type To_exists,%function\nTo_exists:\nb Tm_exists\n.size To_exists,.-To_exists\n"
        ".global To_view\n.type To_view,%function\nTo_view:\nb Tm_view\n.size To_view,.-To_view\n"
        ".popsection\n");
#endif
#endif
