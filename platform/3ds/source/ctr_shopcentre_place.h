#ifndef CTR_SHOPCENTRE_PLACE_H
#define CTR_SHOPCENTRE_PLACE_H

#include <stdbool.h>

typedef struct {
    int x0, y0, x1, y1;
} CtrShopRect;

typedef struct {
    CtrShopRect source;
    int dx, dy;
} CtrShopCamera;

typedef struct {
    CtrShopCamera top, bottom;
} CtrShopPlacement;

enum ShopDraw {
    SHOP_DRAW_ART, SHOP_DRAW_WINDOW, SHOP_DRAW_MAIN, SHOP_DRAW_BUY, SHOP_DRAW_BUY_CONFIRM,
    SHOP_DRAW_BUY_INFO, SHOP_DRAW_SELL, SHOP_DRAW_SELL_CONFIRM, SHOP_DRAW_TALK, SHOP_DRAW_STATUS,
    SHOP_DRAW_DIALOGUE, SHOP_DRAW_FADE, SHOP_DRAW_UNKNOWN
};

static inline bool CtrShopCentre_fullCover(float x0, float y0, float x1, float y1) {
    return x0 <= 0 && y0 <= 0 && x1 >= 320 && y1 >= 240;
}

static inline bool CtrShopCentre_selected(bool gameBottom, bool textOther) {
    return !gameBottom && textOther;
}

static inline int CtrShopCentre_page(unsigned drawn) {
    if (drawn & (1u << SHOP_DRAW_BUY_CONFIRM)) return 2;
    if (drawn & (1u << SHOP_DRAW_BUY)) return 1;
    if (drawn & (1u << SHOP_DRAW_SELL_CONFIRM)) return 6;
    if (drawn & (1u << SHOP_DRAW_SELL)) return 5;
    if (drawn & (1u << SHOP_DRAW_TALK)) return 3;
    // A shopkeeper's greeting can accompany the main choices.
    if (drawn & (1u << SHOP_DRAW_MAIN)) return 0;
    if (drawn & (1u << SHOP_DRAW_DIALOGUE)) return 4;
    return -1;
}

// The panel starts at 120 and rises by the game's own increments. Repeatedly
// moving between Exit and an item can reach 38 (English) or 35 (Japanese).
// Centre the complete range so the game can animate within a stationary UI.
static inline CtrShopPlacement CtrShopCentre_place(unsigned drawn, bool japanese) {
    const unsigned buyDraws = (1u << SHOP_DRAW_BUY) | (1u << SHOP_DRAW_BUY_CONFIRM) | (1u << SHOP_DRAW_BUY_INFO);
    bool buy = (drawn & buyDraws) != 0;
    int y0 = buy ? (japanese ? 35 : 38) : 120;
    return (CtrShopPlacement) {
        .top = {{0, 0, 320, 120}, 40, 60},
        .bottom = {{0, y0, 320, 240}, 0, -(y0 + 1) / 2},
    };
}

#endif
