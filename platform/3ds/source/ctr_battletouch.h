// battletouch's setting for other code (battlesplit shows Original battles on the bottom screen while it is on).
// CtrBattletouch_mode is declared weak: where z_battletouch.c is empty (DELTARUNE) it is absent and
// CtrBattletouch_modeNow() reads Off.
#ifndef CTR_BATTLETOUCH_H
#define CTR_BATTLETOUCH_H

#include <stdbool.h>
#include <stdint.h>

enum { CTR_BATTLETOUCH_OFF = 0, CTR_BATTLETOUCH_MENUS = 1, CTR_BATTLETOUCH_MENUS_SOUL = 2 };

// Shared opacity for the SOUL preview and Original's second battle box.
#define CTR_BATTLETOUCH_AID_ALPHA (1.0f / 3.0f)

// The stylus setting in effect this frame: the options menu's, else --ini's, else settings.ini's (none: Off).
__attribute__((weak)) int32_t CtrBattletouch_mode(void);

static inline int32_t CtrBattletouch_modeNow(void) {
    return CtrBattletouch_mode != 0 ? CtrBattletouch_mode() : CTR_BATTLETOUCH_OFF;
}

struct Runner;
struct Renderer;
// Start and end the battle menu's transition Draw window.
void CtrBattletouch_tapDrawBegin(struct Runner* runner);
void CtrBattletouch_tapDrawEnd(struct Runner* runner);
// The command box's text routes (Split's box, Original's twin layer) and the auxiliary Bottom's transfer boundary.
extern bool CtrBattletouch_tapBoxMask;
bool CtrBattletouch_tapMaskWriter(struct Runner* runner);
enum { BT_TAP_SHOW, BT_TAP_HOLD, BT_TAP_KEEP_LIFT };
void CtrRenderer_tapHold(struct Renderer* renderer, uint32_t mode);
void CtrRenderer_tapWatchBottom(struct Renderer* renderer);

#endif
