#pragma once

#include "renderer.h"

#if defined(ENABLE_WAD16) && defined(CTRPORT_DRAWPATH) && defined(CTRPORT_AOT) && \
    !defined(ENABLE_VM_TRACING) && !defined(CTRPORT_AOT_STRESS) && !defined(CTRPORT_RENDER_TIMING)
#define CTR_WAVER_LAB
#endif

#define CTR_WAVER_ROWS 640

typedef struct {
    float top, height, x, y;
} CtrWaverRow;

enum {
    CTR_WAVER_CONTROL,
    CTR_WAVER_BATCH,
    CTR_WAVER_SHADOW,
};

extern unsigned CtrWaver_mode;
typedef struct {
    unsigned quads, flushes;
} CtrWaverCounts;
extern CtrWaverCounts CtrWaver_counts;

struct VMContext;
void CtrWaver_registerScanline(struct VMContext* ctx);
bool CtrWaver_ini(const char* line);
void CtrWaver_fallback(unsigned reason, const Renderer* renderer);
void CtrWaver_report(const char* scope);

enum {
    CTR_WAVER_SCRIPT = 1,
    CTR_WAVER_CAPACITY,
    CTR_WAVER_LEGACY,
    CTR_WAVER_HOLD_RECORD,
    CTR_WAVER_HANDOVER,
    CTR_WAVER_ROUTE,
    CTR_WAVER_STATE,
    CTR_WAVER_PLACEMENT,
    CTR_WAVER_BACKEND,
    CTR_WAVER_MEMORY,
    CTR_WAVER_SMART_ROW,
    CTR_WAVER_BONEPULSE,
    CTR_WAVER_SURFACE,
    CTR_WAVER_LEFT,
    CTR_WAVER_QUIET,
    CTR_WAVER_BOUND_SURFACE,
    CTR_WAVER_FALLBACK_COUNT,
};

CtrWaverRow* CtrWaver_collect(const Renderer* renderer);
CtrWaverRow* CtrWaver_collectSprite(const Renderer* renderer, int32_t sprite, int32_t subimg);
void CtrWaver_draw(Renderer* renderer, int32_t sprite, int32_t subimg, float left, float width, float scale,
                   uint32_t colour, float alpha, unsigned count, const CtrWaverRow* rows);
