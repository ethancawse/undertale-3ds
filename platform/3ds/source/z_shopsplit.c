// Dedicated-shop S3 consumer. A missing or rejected table stays Original.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "renderer.h"
#include "runner.h"
#include "ctr_layout.h"
#include "ctr_shopsplit.h"

#ifdef CTRPORT_SHOPCENTRE
#define SC_CODE __attribute__((noinline, noipa, section(".text_shopcentre")))

SC_CODE bool CtrShopCentre_record(const Runner* runner) {
    const CtrLayoutScene* scene = CtrLayout_scene(runner->dataWin, runner->currentRoomIndex, -1);
    return scene != nullptr && scene->room == runner->currentRoomIndex && scene->group == CTR_LAYOUT_ANY &&
           scene->mode == CTR_LAYOUT_MODE_SHOP && scene->flags == 0 && scene->band == CTR_SHOPSPLIT_BAND &&
           scene->lift == 0 && scene->count == 0;
}
#endif

// Separate object: ctr_renderer.o's old .bss wildcard must not take this early.
// Bit 0: GPU preparation requested (including partial failure); bit 1: armed.
uint32_t ctrShopsplitState __attribute__((section(".bss.late.shopsplit")));

__attribute__((noinline, noipa, section(".text.late.shopsplit")))
bool CtrShopsplit_admitted(Renderer* renderer, const CtrDisplaySettings* settings) {
    if (renderer == nullptr || renderer->runner == nullptr || settings == nullptr) return false;
    CtrLayoutPlaces places;
    CtrLayout_places(settings, &places);
    if (places.game != CTR_LAYOUT_GAME_TOP || places.text != CTR_LAYOUT_OTHER) return false;
    Runner* runner = renderer->runner;
    const CtrLayoutScene* scene = CtrLayout_scene(runner->dataWin, runner->currentRoomIndex, -1);
    return scene != nullptr && scene->mode == CTR_LAYOUT_MODE_SHOP && scene->flags == CTR_LAYOUT_SCENE_SPLIT &&
           scene->band == CTR_SHOPSPLIT_BAND && scene->lift == 0 && scene->count == 0;
}
#endif

// An armed shop keeps the writer's stock line start (CtrTextpc_lineDelta).
// The stock crop and the centred owner set separate bits and clear them at end of Draw.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#if defined(CTRPORT_SHOPCENTRE) && defined(__arm__)
_Static_assert((2u | CTR_SHOPSPLIT_CENTRE_ARMED) == 6, "armed mask must match the ARM slot");
__attribute__((naked, noipa, section(".text_textpc"))) bool CtrShopsplit_armedNow(void) {
    // Both armed bits are in the low byte. ANDS handles zero, and MOVNE
    // canonicalizes true in the ABI return register without growing the slot.
    __asm__("ldr r3, 1f\n\tldrb r0, [r3]\n\tands r0, r0, #6\n\tmovne r0, #1\n\tbx lr\n"
            "1: .word ctrShopsplitState");
}
#else
__attribute__((noinline, noipa, section(".text_textpc"))) bool CtrShopsplit_armedNow(void) {
#ifdef CTRPORT_SHOPCENTRE
    return (ctrShopsplitState & (2u | CTR_SHOPSPLIT_CENTRE_ARMED)) != 0;
#else
    return (ctrShopsplitState & 2u) != 0;
#endif
}
#endif
#endif
