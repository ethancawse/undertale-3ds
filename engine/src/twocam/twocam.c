// Two cameras: the zero-special set of a composed Split frame (twocam.h). Pure: no state, no game data, built for the
// host tests as for the console. On the console it is in late text's .text_twocam (twocam's own section).
#include "twocam.h"
#include "twocam_bss.h"

#include <stddef.h>
#include <string.h>

#if defined(__GNUC__)
#define TWOCAM_CODE __attribute__((noinline, section(".text_twocam")))
#else
#define TWOCAM_CODE
#endif
// The weak built-lever words go with the cameras' constants (.rodata_twocam in .late.twocam, as ctr_renderer.c's strong
// TwoCam_h10Built), never the ordinary .rodata: a console CTRPORT_TWOCAM build's only (as twocam_bss.h's TWOCAM_BSS).
#if defined(__3DS__) && defined(CTRPORT_TWOCAM)
#define TWOCAM_RODATA __attribute__((weak, section(".rodata_twocam")))
#else
#define TWOCAM_RODATA __attribute__((weak))
#endif

// Zero (H2 and H3 on; hunt #9's levers off) until a compose_m0b_fastrow line says otherwise (m0bTcArm).
uint32_t TwoCam_labOff TWOCAM_BSS;
uint32_t TwoCam_labOn TWOCAM_BSS;
uint32_t TwoCam_labCount[TWOCAM_LAB_COUNTS] TWOCAM_BSS;
// No H9 lever's code (ctr_renderer.c's strong TwoCam_labBuilt replaces this where its ASG_H9 block is compiled).
const uint32_t TwoCam_labBuilt TWOCAM_RODATA = 0u;
// The upright fine draw (ctr_renderer.c's ssUpright): on (0) unless compose_twocam_h10 = 0 turns it off
// (m0bTcH10Set). No code for it here (weak 0; ctr_renderer.c's strong 1 replaces this where ssUpright is compiled).
uint8_t TwoCam_h10Off TWOCAM_BSS;
uint32_t TwoCam_h10Count[TWOCAM_H10_COUNTS] TWOCAM_BSS;
const uint8_t TwoCam_h10Built TWOCAM_RODATA = 0u;
// The two renderer levers of h11, both on (0) in every build; only a lab build's compose_twocam_h11_off line
// (diag/ctr_m0b_twocam.inc, m0bTcH11Off) turns one off for an A/B: 1 the mixed seam copies (z_seamcopy.c), 2 the
// turned sprites' in-view answer (ctr_renderer.c's utflInView). ctr_seamcopy.h reads it.
uint32_t TwoCam_h11Off TWOCAM_BSS;

#define TWOCAM_ROWS 240
#define TWOCAM_TOP_X0 40
#define TWOCAM_TOP_X1 360
#define TWOCAM_BOTTOM_X1 320

static inline int16_t twocamRow(int32_t v) {
    return (int16_t) (v < 0 ? 0 : (v > TWOCAM_ROWS ? TWOCAM_ROWS : v));
}

static void twocamSet(TwoCamCamera* c, uint8_t panel, int32_t dx, int32_t dy, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    c->panel = panel;
    c->dx = (int16_t) dx;
    c->dy = (int16_t) dy;
    c->clip[0] = (int16_t) x0;
    c->clip[1] = twocamRow(y0);
    c->clip[2] = (int16_t) x1;
    c->clip[3] = twocamRow(y1);
    c->on = c->clip[1] < c->clip[3] && c->clip[0] < c->clip[2];
}

TWOCAM_CODE void TwoCam_fromPlace(const ComposeCameraPlace* place, TwoCamPair* out) {
    memset(out, 0, sizeof *out);
    out->count = 2;
    TwoCamCamera* top = &out->cam[TWOCAM_TOP];
    TwoCamCamera* bottom = &out->cam[TWOCAM_BOTTOM];
    if (place->rides) {
        // The stacked column: one image over both panels, the hinge's rows between them.
        twocamSet(top, TWOCAM_PANEL_TOP, TWOCAM_TOP_X0, place->columnDy, TWOCAM_TOP_X0, 0, TWOCAM_TOP_X1, TWOCAM_ROWS);
        if (place->onePanel) {
            bottom->panel = TWOCAM_PANEL_BOTTOM;
            return; // the whole PC frame is on the top panel
        }
        twocamSet(bottom, TWOCAM_PANEL_BOTTOM, 0, place->arenaDy, 0, place->arenaY0, TWOCAM_BOTTOM_X1, place->arenaY1);
        return;
    }
    if (place->whole) {
        // The identity on the game's panel: the whole PC image, the other panel's camera off.
        if (place->gamePanel == TWOCAM_PANEL_TOP) {
            twocamSet(top, TWOCAM_PANEL_TOP, TWOCAM_TOP_X0, 0, TWOCAM_TOP_X0, 0, TWOCAM_TOP_X1, TWOCAM_ROWS);
            bottom->panel = TWOCAM_PANEL_BOTTOM;
        } else {
            top->panel = TWOCAM_PANEL_TOP;
            twocamSet(bottom, TWOCAM_PANEL_BOTTOM, 0, 0, 0, 0, TWOCAM_BOTTOM_X1, TWOCAM_ROWS);
        }
        return;
    }
    int32_t line = twocamRow(place->line > place->lift ? place->line : place->lift);
    int32_t first = place->closeSeam ? place->lift : line; // the arena's first PC row on the bottom panel
    twocamSet(top, TWOCAM_PANEL_TOP, TWOCAM_TOP_X0, place->bandDy, TWOCAM_TOP_X0, 0, TWOCAM_TOP_X1, place->bandDy + line);
    int32_t y0 = first + place->arenaDy;
    if (y0 < place->arenaY0) y0 = place->arenaY0;
    twocamSet(bottom, TWOCAM_PANEL_BOTTOM, 0, place->arenaDy, 0, y0, TWOCAM_BOTTOM_X1, place->arenaY1);
}

TWOCAM_CODE bool TwoCam_beginFrame(const ComposeCameraPlace* place, const ComposeFrame* frame, TwoCamPair* out, uint8_t* why) {
    TwoCam_fromPlace(place, out);
    out->drawHookOn = 0;
    *why = TWOCAM_REFUSE_NONE;
    if (TwoCam_frameHook != NULL && !TwoCam_frameHook(out, place, frame, why)) {
        if (*why == TWOCAM_REFUSE_NONE || *why >= TWOCAM_REFUSE_CLASSES) *why = TWOCAM_REFUSE_OTHER;
        out->drawHookOn = 0;
        return false;
    }
    *why = TWOCAM_REFUSE_NONE;
    if (out->count > TWOCAM_MAX) out->count = TWOCAM_MAX;
    if (TwoCam_drawHook == NULL) out->drawHookOn = 0;
    out->drawHookOn = out->drawHookOn != 0;
    return true;
}

TWOCAM_CODE const TwoCamDrawAnswer* TwoCam_askDraw(const TwoCamPair* pair, TwoCamSiteFn site, void* ctx, TwoCamDrawAnswer* answer) {
    TwoCamDrawSite s;
    memset(&s, 0, sizeof s);
    s.site.object = COMPOSE_NO_OBJECT;
    s.site.asset = -1;
    s.tpag = -1;
    site(ctx, &s);
    memset(answer, 0, sizeof *answer);
    answer->mask = TwoCam_onMask(pair);
    memset(answer->alpha, 255, sizeof answer->alpha); // extend: COMPOSE_EXTEND_NONE (0)
    answer->reserved2[1] = 0xFFu; // (no placement until the hook names one)
    TwoCam_drawHook(pair, &s, answer);
    return answer;
}
