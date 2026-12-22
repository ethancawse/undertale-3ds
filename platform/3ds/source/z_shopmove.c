// Whole dedicated shops on the touch LCD. No split, crop, replay or game mutation.
#if defined(ENABLE_WAD16) && defined(__3DS__)
#include "common.h"
#include "renderer.h"
#include "runner.h"
#include "ctr_layout.h"
#include "ctr_shopsplit.h"
#include "ctr_battletouch.h"
#include "ctr_menu.h"
#define SM_CODE __attribute__((noinline, optimize("Os"), section(".text_shopmove")))
#ifdef CTRPORT_SHOPCENTRE
// These two byte owners and the aligned bookkeeping fields share the stock input.
#define SM_BSS __attribute__((no_reorder, section(".bss.shopmove_late")))
bool CtrShopmove_active SM_BSS;
uint8_t CtrShopmove_effective SM_BSS;
#else
#define SM_BSS __attribute__((section(".bss.shopmove_late")))
uint8_t CtrShopmove_effective SM_BSS;
bool CtrShopmove_active SM_BSS;
#endif
extern uint8_t CtrScreens_game;
static Renderer* smOwner SM_BSS;
static DataWin* smData SM_BSS;
static int32_t smRoom SM_BSS;
#ifdef CTRPORT_SHOPCENTRE
#define SC_CODE __attribute__((noinline, noipa, section(".text_shopcentre")))
#define SC_BSS __attribute__((no_reorder, section(".bss_shopcentre,\"aw\",%nobits @")))
static uint8_t smResolvedGame SC_BSS;
static bool centreRequested SC_BSS;
bool CtrShopmove_topLease SC_BSS;
#endif
bool __real_CtrScreens_gameBelow(void);
bool CtrLayout_shopLease(Renderer*);
void CtrLayout_shopDisplay(Renderer*);
void __real_CtrLayout_chain18(Renderer*);
void __real_CtrDlgtop_begin(Renderer*);
bool __real_CtrLayout_otherText(void);
CtrMenuAction __real_CtrOptbattle_keysOriginal(CtrMenu*, u32);
bool CtrShopmove_below(void);
CtrMenuAction __wrap_CtrOptbattle_keysOriginal(CtrMenu*, u32);
void __wrap_CtrLayout_chain18(Renderer*);
void __wrap_CtrDlgtop_begin(Renderer*);
bool __wrap_CtrLayout_otherText(void);
#ifdef CTRPORT_M0B
bool CtrBattlesplit_omegaTop(const Runner* runner);
void CtrBattlesplit_omegaRelease(Renderer* renderer);
void CtrLayout_omegaDisplay(Renderer* renderer, bool lease);
void CtrRenderer_bsSetUp18(Renderer* renderer);
bool CtrLayout_omegaMoveRefused(void);
#define SM_OMEGA __attribute__((noinline, optimize("Os"), section(".text_omegatop")))
#define SM_OMEGA_BSS __attribute__((no_reorder, section(".bss_omegatop,\"aw\",%nobits @")))
bool CtrOmega_topLease SM_OMEGA_BSS;
static uint8_t smOmegaGame SM_OMEGA_BSS;
static bool smOmegaBelow(void);
static void smOmegaChain(Renderer*);
#define SM_FRAME_CHAIN smOmegaChain
#define SM_BELOW smOmegaBelow
#define SM_GAME smOmegaGame
#else
#define SM_FRAME_CHAIN __real_CtrLayout_chain18
#ifdef CTRPORT_SHOPCENTRE
#define SM_BELOW smShopBelow
#define SM_GAME smResolvedGame
#else
#define SM_BELOW __real_CtrScreens_gameBelow
#define SM_GAME CtrScreens_game
#endif
#endif

#ifdef CTRPORT_SHOPCENTRE
// Replace the old below call and the Game-byte load together. The stock whole-shop
// branch still bypasses the call; the lease never changes the saved Game setting.
static SC_CODE bool smShopBelow(void) {
    if (CtrShopmove_topLease) {
        smResolvedGame = CTR_LAYOUT_GAME_TOP;
        return false;
    }
    bool below = __real_CtrScreens_gameBelow();
    smResolvedGame = CtrScreens_game;
    return below;
}
#endif

SM_CODE bool CtrShopmove_below(void) {
    bool below = CtrShopmove_active || SM_BELOW();
    CtrShopmove_effective = CtrShopmove_active ? CTR_LAYOUT_GAME_BOTTOM : SM_GAME;
    return below;
}
bool __wrap_CtrScreens_gameBelow(void) __attribute__((alias("CtrShopmove_below")));

SM_CODE bool __wrap_CtrLayout_otherText(void) {
    return !CtrShopmove_active && __real_CtrLayout_otherText();
}

// The sole old physical raw-byte guards (menu placement/yield) read effective.
// Refresh after an ordinary Game-row key, before optLive runs. P remains raw
// CtrScreens_game, so row labels, edits and serialization never see the override.
SM_CODE CtrMenuAction __wrap_CtrOptbattle_keysOriginal(CtrMenu* menu, u32 down) {
    CtrMenuAction action = __real_CtrOptbattle_keysOriginal(menu, down);
    CtrShopmove_below();
    return action;
}

SM_CODE void __wrap_CtrLayout_chain18(Renderer* renderer) {
    Runner* r = renderer != nullptr ? renderer->runner : nullptr;
    if (CtrShopmove_active && (smOwner != renderer || r == nullptr || smData != r->dataWin || smRoom != r->currentRoomIndex)) {
        CtrShopmove_active = false;
        CtrShopmove_below();
        if (renderer != nullptr) CtrLayout_shopDisplay(renderer);
    }
    SM_FRAME_CHAIN(renderer);
}

// The old battle owner has now returned its temporary screen. Latch the room, still outside the GPU frame and before
// its first Draw. A shop no longer takes the pair for the stylus (presets: the shop follows Dialogue, and
// the stylus only adds touch to what is already on Bottom), so CtrShopmove_active stays false here and
// the Game screen in effect is the player's.
__attribute__((noinline, noipa, optimize("Os"), section(".text_presets")))
void __wrap_CtrDlgtop_begin(Renderer* renderer) {
    Runner* r = renderer != nullptr ? renderer->runner : nullptr;
    DataWin* data = r != nullptr ? r->dataWin : nullptr;
    int32_t room = r != nullptr ? r->currentRoomIndex : -1;
    if (smOwner != renderer || smData != data || smRoom != room) {
        smOwner = renderer;
        smData = data;
        smRoom = room;
        CtrShopmove_active = false;
        CtrShopmove_below();
    }
    __real_CtrDlgtop_begin(renderer);
}

#ifdef CTRPORT_SHOPCENTRE
SC_CODE bool CtrShopmove_centreOnTop(void) {
    return CtrShopmove_topLease;
}

SC_CODE bool CtrShopmove_centre(Renderer* renderer, bool requested) {
    if (!requested && !centreRequested) return false;
    const bool wasTop = CtrShopmove_topLease;
    const bool wasWhole = CtrShopmove_active;
    centreRequested = requested;
    CtrShopmove_topLease = requested && CtrLayout_shopLease(renderer);
    if (requested) CtrShopmove_active = false;
    else smOwner = nullptr; // the ordinary whole-shop lease can be taken again
    if (wasTop != CtrShopmove_topLease || wasWhole != CtrShopmove_active) {
        CtrShopmove_below();
        CtrLayout_shopDisplay(renderer);
    }
    return CtrShopmove_topLease;
}
#endif
#ifdef CTRPORT_M0B
// Substitute only the below call and Game-byte operand of the stock resolver. No preference write.
static SM_OMEGA bool smOmegaBelow(void) {
    if (CtrOmega_topLease) {
        const bool below = CtrLayout_omegaMoveRefused();
        smOmegaGame = below ? CTR_LAYOUT_GAME_BOTTOM : CTR_LAYOUT_GAME_TOP;
        return below;
    }
#ifdef CTRPORT_SHOPCENTRE
    bool below = smShopBelow();
    smOmegaGame = smResolvedGame;
#else
    bool below = __real_CtrScreens_gameBelow();
    smOmegaGame = CtrScreens_game;
#endif
    return below;
}

static SM_OMEGA void smOmegaChain(Renderer* renderer) {
    Runner* r = renderer != nullptr ? renderer->runner : nullptr;
    const bool lease = r != nullptr && r->renderer == renderer && CtrBattlesplit_omegaTop(r);
    if (CtrOmega_topLease != lease) {
        if (lease) CtrBattlesplit_omegaRelease(renderer);
        CtrOmega_topLease = lease;
        CtrShopmove_below();
        if (renderer != nullptr) {
            CtrLayout_omegaDisplay(renderer, lease);
            CtrRenderer_bsSetUp18(renderer); // the draw path's early prepare needs the new scanout and held pair
        }
    }
    __real_CtrLayout_chain18(renderer);
}
#endif
#endif
