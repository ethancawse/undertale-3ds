#ifndef CTR_OMEGAWORDS_H
#define CTR_OMEGAWORDS_H
#include <stdbool.h>
#include <stdint.h>

// Room coordinates extend the native 50-unit row lattice beyond the 480-unit Top.
// Each visual row has its own stream. Nominal crossing takes 88/89 ticks.
// The one 50-tick pre-help shake can extend a crossing by at most ~75 ticks,
// so four slots suffice with the shortest native interval of 45 ticks.
// After help no SOUL collects Bottom words, so a row shows only every second
// word born green (Top-like density). Its odd slots hold a row's
// 2nd, 4th... births. Every word born white keeps its whole course.
enum { OW_ROWS = 16, OW_POOL = 15, OW_ROW0 = 480, OW_SPACING = 50, OW_OVERLAP = 4 };
_Static_assert(OW_OVERLAP % 2 == 0, "slot parity is birth parity");
typedef struct {
    uint32_t born;
    uint8_t chooser, right, live, shaking; // one localization index for both texts: a word keeps it when it turns green
    float dx, dy, shake;
} OmegaWord;
typedef struct {
    uint32_t next, rng;
    uint8_t slot;
    OmegaWord word[OW_OVERLAP];
} OmegaWordRow;
typedef struct {
    uint32_t instance, tick;
    bool green, helping;
    OmegaWordRow row[OW_ROWS];
} OmegaWords;

static inline uint32_t owRandom(OmegaWordRow* row) {
    uint32_t x = row->rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return row->rng = x;
}
static inline float owNoise(OmegaWordRow* row, float extent) {
    return (float)(owRandom(row) >> 16) * (extent / 65536.0f);
}
static inline float owX(const OmegaWord* w, uint32_t tick) {
    float distance = 3.5f * (float)(tick - w->born + 1u);
    return (w->right ? 430.0f - distance : 100.0f + distance) + w->dx;
}
static inline float owY(const OmegaWord* w, unsigned row) { return (float)(OW_ROW0 + OW_SPACING * row) + w->dy; }

// Use the first all-rows visual tick (native Create has not yet fired any row
// alarm). Independent Bottom rows have no ACT replacement or collision removal.
static inline void owEnter(OmegaWords* s, uint32_t instance, uint32_t tick) {
    static const uint8_t delay[] = {20, 40, 100, 30, 50, 80, 105};
    *s = (OmegaWords){.instance = instance, .tick = tick};
    for (unsigned i = 0; i < OW_ROWS; ++i) {
        OmegaWordRow* r = &s->row[i];
        r->next = tick + delay[i % 7u];
        r->rng = ((instance ^ 0xa4d31be5u) + (i + 1u) * 0x9e3779b9u) | 1u;
    }
}

// Advance by logical ticks, not draws. helping is the master's shake phase before
// help (set by its preceding Draw); green starts when that Draw converted the
// native words. A repeat of the same logical frame must not resample either.
static inline void owTick(OmegaWords* s, uint32_t tick, bool helping, bool green) {
    if (tick <= s->tick) return;
    green |= s->green; // converted native word objects remain green for their life
    while (tick > s->tick) {
        ++s->tick;
        for (unsigned i = 0; i < OW_ROWS; ++i) {
            OmegaWordRow* r = &s->row[i];
            for (unsigned j = 0; j < OW_OVERLAP; ++j) {
                OmegaWord* w = &r->word[j];
                if (!w->live) continue;
                float x = owX(w, s->tick - 1u);
                if ((w->right && x < 120.0f) || (!w->right && x > 405.0f)) { w->live = 0; continue; }
                if (helping && !s->helping && !green) w->shaking = 1;
                if (green) w->shaking = 0;
                if (w->shaking) {
                    w->shake += 0.2f;
                    float a = owNoise(r, w->shake), b = owNoise(r, w->shake);
                    w->dx += a - b;
                    a = owNoise(r, w->shake); b = owNoise(r, w->shake);
                    w->dy += a - b;
                }
            }
            if (s->tick == r->next) {
                // A thinned birth still takes its slot and its draws: the shown words keep their stream.
                uint8_t live = !(green && (r->slot & 1u));
                OmegaWord* w = &r->word[r->slot];
                r->slot = (r->slot + 1u) % OW_OVERLAP;
                uint8_t bad = (uint8_t) (owRandom(r) % OW_POOL);
                uint8_t right = (uint8_t) (owRandom(r) & 1u);
                *w = (OmegaWord){.born = s->tick, .chooser = bad, .right = right, .live = live};
                r->next += 45u + owRandom(r) % 40u;
            }
        }
        s->helping = helping;
        s->green = green;
    }
}
#endif
