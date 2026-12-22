// Dedicated-shop spatial crop. S3 resolves the names-only room records;
// no game room indices or object routing are compiled into this consumer.
#ifndef CTR_SHOPSPLIT_H
#define CTR_SHOPSPLIT_H

#include <stdbool.h>
#include "ctr_display.h"

// S3 mode 0 remains the existing battle placement. Mode 1 crops the
// completed shop application at native row 120, keeping both halves by the
// hinge. The scene has band 120, lift 0, split true and no class entries.
enum { CTR_LAYOUT_MODE_SHOP = 1, CTR_SHOPSPLIT_BAND = 120 };

struct Renderer;
bool CtrShopsplit_admitted(struct Renderer* renderer, const CtrDisplaySettings* settings);

#ifdef CTRPORT_SHOPCENTRE
#include "ctr_bottom_view.h"

// Kept separate from the stock crop's owned and armed bits in the existing word.
enum { CTR_SHOPSPLIT_CENTRE_ARMED = 4 };

typedef struct {
    int32_t layout;
    bool gameBottom, textOther;
} CtrShopSelection;

bool CtrShopCentre_room(const struct Runner* runner);
bool CtrShopCentre_record(const struct Runner* runner);
bool CtrLayout_shopCentreSelected(const CtrDisplaySettings* display, CtrShopSelection* out);
#ifdef CTRPORT_SHOPCENTRE_TRACE
bool CtrShopCentre_traceSetting(const char* line, bool given);
#endif
extern bool CtrShopmove_topLease;
bool CtrShopmove_centre(struct Renderer* renderer, bool requested);
bool CtrShopmove_centreOnTop(void);
bool CtrShopCentre_touchView(struct Runner* runner, CtrBottomView* out, int* page);
#endif

#endif
