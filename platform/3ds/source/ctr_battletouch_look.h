// battletouch's menu look, for touchui's draw hook (runner.c's default sprite draw): the one definition of the
// query's flag values. z_battletouch.c includes this and defines both symbols (UNDERTALE
// builds). The hook reads CtrBattletouch_menuHide; only while it is nonzero does it ask CtrBattletouch_menuLook()
// about the instance being drawn (currentInstance), which returns these flags, or 0 for the game's own draw.
#ifndef CTR_BATTLETOUCH_LOOK_H
#define CTR_BATTLETOUCH_LOOK_H

#include <stdint.h>

#define BT_LOOK_HIDE 1u   // CtrBattletouch_menuLook: leave this draw out (the menu SOUL)
#define BT_LOOK_ORANGE 2u // with BT_LOOK_FRAME0: orange ink (plain frame 0, as an unchosen button)
#define BT_LOOK_FRAME0 4u // a button: draw its frame 0 (the icon) instead of the game's frame, in yellow ink
#define BT_LOOK_FRAME1 8u // a button: draw its native empty socket instead of the icon

// Touch provenance live and the setting on (z_battletouch.c's H2/D1 comment has the full rule).
extern uint8_t CtrBattletouch_menuHide;
// The look of the instance being drawn: hide, frame 0 (yellow or orange), frame 1, or 0 (native). Pure.
uint32_t CtrBattletouch_menuLook(void);

struct Instance;
struct Renderer;
extern const struct Instance* CtrBattletouch_ghostOwner;
void CtrBattletouch_ghostSprite(struct Renderer* renderer, int32_t sprite, int32_t subimg,
                              float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha);
#ifdef CTRPORT_TOUCH_TEST
#include "ctr_place.h"
#define BT_DRAW_ROUTE UT_COLD_TEXT(btdrag)
#else
#define BT_DRAW_ROUTE __attribute__((section(".text_btdrag_route")))
#endif
void CtrBattletouch_drawStockSprite(struct Renderer* renderer, int32_t sprite, int32_t subimg,
                                    float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha);
void CtrBattletouch_drawTrackpadSprite(struct Renderer* renderer, int32_t sprite, int32_t subimg,
                                      float x, float y, float xs, float ys, float angle, uint32_t colour, float alpha);

#endif
