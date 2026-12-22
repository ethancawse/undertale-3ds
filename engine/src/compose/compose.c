// The screen composer. The interface and its rules: compose.h.
// The pack it reads: compose_pack.h (written by tools/layout/build_scenes.py --compose-out).
//
// Build with -fno-fast-math -ffp-contract=off (the console's default is -ffast-math): the forms in compose.h are
// exact, one rounding per operation.
//
// Code placement (architecture addendum "Composer hot-path budget"): Compose_resolve and Compose_commit and what they
// call for the common kinds are COMPOSE_HOT, one contiguous section of at most 2 KiB; everything else (the pack check,
// admission, the frame, the two-endpoint kind, reads, touch) is COMPOSE_COLD.
#include "compose.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "compose_pack.h"
#include "compose_cull.h"
#include "compose_two.h"

#define BIT64(i) (1ull << (i)) // a probe slot's bit

#if defined(__FAST_MATH__)
#error "compose.c needs -fno-fast-math -ffp-contract=off: its float forms are exact"
#endif

#if defined(__GNUC__)
#define COMPOSE_HOT __attribute__((section(".text.compose_hot")))
#define COMPOSE_COLD __attribute__((noinline, section(".text.compose_cold")))
// Once a pack or once a scene (the pack's check and admission): cold, and compiled for size. They are a third of
// the composer's code and run once; the frame and the draw keep the file's own level.
#if defined(__clang__)
#define COMPOSE_ONCE COMPOSE_COLD
#else
#define COMPOSE_ONCE __attribute__((noinline, section(".text.compose_cold"), optimize("Os")))
#endif
#define COMPOSE_UNLIKELY(x) __builtin_expect(!!(x), 0)
// One body two callers share, compiled into each as if written there (the hot one keeps its code).
#define COMPOSE_SHARED __attribute__((always_inline)) static inline
#else
#define COMPOSE_HOT
#define COMPOSE_COLD
#define COMPOSE_ONCE
#define COMPOSE_UNLIKELY(x) (x)
#define COMPOSE_SHARED static inline
#endif

// The create-at rows (capanchor), appended after the frozen release: a 3DS build puts their code in its own
// late section (late_reserve.ld, .late.text.capanchor), and no table of theirs in the composer's .rodata.
#if defined(__3DS__) && defined(__GNUC__) && !defined(__clang__)
#define COMPOSE_CAP __attribute__((noinline, section(".text_capanchor"), optimize("no-jump-tables", "no-tree-switch-conversion")))
#define COMPOSE_CAP_ONCE __attribute__((noinline, section(".text_capanchor"), optimize("Os", "no-jump-tables", "no-tree-switch-conversion")))
#else
#define COMPOSE_CAP COMPOSE_COLD
#define COMPOSE_CAP_ONCE COMPOSE_ONCE
#endif

#if defined(__3DS__) && defined(__GNUC__) && !defined(__clang__)
// The copy's alternate chain walk must not put a second dispatch table in the composer's frozen .rodata.
#define COMPOSE_LINGER_CODE __attribute__((noinline, section(".text_r16linger"), optimize("no-jump-tables", "no-tree-switch-conversion")))
#define COMPOSE_LINGER_ONCE COMPOSE_LINGER_CODE
#else
#define COMPOSE_LINGER_CODE COMPOSE_COLD
#define COMPOSE_LINGER_ONCE COMPOSE_ONCE
#endif

#define ROWS 240 // a panel's rows, and the PC image's

struct ComposeDeclaration {
    const uint8_t* bytes;
    uint32_t size;
    uint32_t opaqueCount;
    const uint32_t* opaqueItems;
    const uint32_t* entryRooms; // COMPOSE_FEATURE2_ENTRY_ROOMS's words, or NULL: the pack has no generic entry
    const ComposePackCreateAt* createAt; // COMPOSE_PACK_CREATE_AT's rows, createAtCount of them (NULL, 0: none)
    uint32_t createAtCount;
    uint32_t entryCount;
    const ComposePackEntry* entries; // borrowed from the pack, or NULL
    const ComposePackScene* strike; // the validated scene with the native strike pair, or NULL
};
_Static_assert(sizeof(ComposePackEntry) == 24, "ComposePackEntry layout");
_Static_assert(sizeof(struct ComposeDeclaration) <= COMPOSE_DECLARATION_BYTES, "ComposeDeclaration over its store");

#define INTERVAL_MAGIC 0x56494344u // "DCIV"
struct ComposeInterval {
    uint32_t magic;
    const ComposePackScene* scene;
    const ComposePackProbe* probes;
    const ComposePackRow* rows;
    const ComposePackTemplate* templates;
    const ComposePackPlacement* placements;
    const ComposePackResolver* resolvers;
    const ComposePackObserver* observers;
    const uint16_t* chains;
    const uint16_t* sets;
    const ComposePackExt* ext; // NULL: a scene without phases (0.4's frames)
    const ComposePackPhase* phases;
    const ComposePackNode* nodes;
    const ComposePackRule* rules;
    const ComposePackHold* holds;
    const float* numbers;
    const ComposePackTest* tests;
    ComposeCapabilities caps;
    uint32_t probeVersion;
    uint64_t namedProbes; // bit per probe that is sampled every frame or the frame is refused: NAMED and COUNT (the
                          // port always has those); not the END ones. A GLOBAL is not one: the game may not have
                          // written it yet.
    uint64_t endProbes;   // bit per END probe: sampled for, or worked out by, Compose_endFrame
    uint64_t endNamed;    // bit per END probe that is NAMED or COUNT: sampled at every Compose_endFrame, or no hold
    uint64_t presentProbes; // bit per PRESENTATION probe
    uint64_t gatedProbes; // bit per PRESS probe that counts in one state of its taker only
    uint64_t workedProbes; // bit per GLATCH, SET, COND or ROWS probe
    uint32_t objectCount;
    uint8_t route, layout, gamePanel; // gamePanel: where the identity goes (COMPOSE_PANEL_BOTTOM under TOUCH)
    uint8_t askedPanel, touch;        // the settings' gamePanel and touch at the admission: a change ends the interval
    bool wholeAlways;                // with touch on, the whole frame inside the admitted route
    uint8_t guard;                    // the Split admission probe, or COMPOSE_PACK_NONE
    uint8_t watch;                    // the stylus's `while` probe (touch on), or COMPOSE_PACK_NONE
    uint8_t bounded; // the admission's readsBounded, where the pack's scene allows one (COMPOSE_SCENE_BOUNDED)
    uint8_t nextStage; // the room and group have a stage after this one
    uint8_t observersWhen; // bit per observer whose plane follows a probe (COMPOSE_OBSERVER_WHEN)
    uint8_t observersNoDefault; // bit per observer proved without the scene's default (COMPOSE_OBSERVER_NO_DEFAULT)
    uint8_t gameOnly;  // the scene is the game panel's alone (COMPOSE_PACK_ENTRY_BELOW's): ComposeFrame.panels
    uint8_t nativeStrike;
    int16_t groupTop;   // Compose_groupRows' top: 0, or the least PC row a copy of the group plane can show
    uint8_t bottomAsIs; // the pack's COMPOSE_FEATURE_BOTTOM_AS_IS: resolveTwo ends no piece at PC row 240 but an effect's
    uint8_t entryCount; // at most COMPOSE_ENTRY_ROWS_MOST
    const uint32_t* known; // the pack's known objects (COMPOSE_FEATURE_HAZARD_ANSWERS), where `safe` is not NULL
    const uint32_t* safe;  // the scene's set of the hazard answers, by rank in `known`, or NULL: every object a hazard
    const int16_t* planeDx; // per template, NULL when every offset is zero
    const ComposePackObserverWhen* whens; // per observer, NULL when none follows a probe
    const ComposePackEntry* entries; // the scene's entrant rows (by object), or NULL
    uint16_t dense[]; // per object: its chain's index + 1, or 0
};
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(COMPOSE_BLOCK_ALIGN >= _Alignof(struct ComposeInterval), "ComposeMemory.block alignment");
#endif

// ===[ The pack ]===

static uint32_t fnv1a(uint32_t h, const uint8_t* p, uint32_t n) {
    for (uint32_t i = 0; n > i; i++) h = (h ^ p[i]) * 16777619u;
    return h;
}

// A pack's checksum: FNV-1a of the whole file, with the checksum's own four bytes taken as 0. The header is under it
// (layout revision 13): a count or a key that lost a bit on the card is no other pack's.
COMPOSE_COLD static uint32_t packSum(const uint8_t* p, uint32_t size) {
    uint32_t at = (uint32_t) offsetof(ComposePackHeader, checksum), end = at + (uint32_t) sizeof(uint32_t);
    uint32_t h = fnv1a(2166136261u, p, at);
    for (uint32_t i = at; end > i; i++) h *= 16777619u; // (h ^ 0) * the prime, for each of its four bytes
    return fnv1a(h, p + end, size - end);
}

static uint32_t pad4(uint32_t n) { return (n + 3u) & ~3u; }

// The arrays of a scene blob, in file order. False: the counts do not fit `size`.
typedef struct {
    const ComposePackProbe* probes;
    const ComposePackRow* rows;
    const ComposePackTemplate* templates;
    const ComposePackPlacement* placements;
    const ComposePackResolver* resolvers;
    const ComposePackObserver* observers;
    const uint16_t* chains;
    const uint16_t* sets;
    const ComposePackObject* objects;
    const ComposePackExt* ext;
    const ComposePackPhase* phases;
    const ComposePackNode* nodes;
    const ComposePackRule* rules;
    const ComposePackHold* holds;
    const float* numbers;
    const ComposePackTest* tests;
    const int16_t* planeDx;
    const ComposePackObserverWhen* whens; // NULL: no observer follows a probe
} SceneArrays;

// The tables' places are worked out as numbers and held against `size` first: a table's pointer is formed only once
// every table is known to lie inside the blob (a pointer past the blob is not C's to form, whatever is done with
// it). `size` is at least the scene header's. On false, `a` is not written.
COMPOSE_ONCE static bool sceneArrays(const ComposePackScene* s, uint32_t size, SceneArrays* a) {
    const uint8_t* base = (const uint8_t*) s;
    uint32_t probes = sizeof(ComposePackScene);
    uint32_t rows = probes + (uint32_t) s->probeCount * (uint32_t) sizeof(ComposePackProbe);
    uint32_t templates = rows + (uint32_t) s->rowCount * (uint32_t) sizeof(ComposePackRow);
    uint32_t placements = templates + (uint32_t) s->templateCount * (uint32_t) sizeof(ComposePackTemplate);
    uint32_t resolvers = placements + (uint32_t) s->placementCount * (uint32_t) sizeof(ComposePackPlacement);
    uint32_t observers = resolvers + (uint32_t) s->resolverCount * (uint32_t) sizeof(ComposePackResolver);
    uint32_t chains = observers + (uint32_t) s->observerCount * (uint32_t) sizeof(ComposePackObserver);
    uint32_t sets = chains + pad4((uint32_t) s->chainCount * 2u);
    uint32_t objects = sets + pad4((uint32_t) s->setCount * 2u);
    uint32_t need = objects + (uint32_t) s->objCount * (uint32_t) sizeof(ComposePackObject);
    uint32_t dx = need;
    if (s->flags & COMPOSE_SCENE_PLANE_DX) need += pad4(2u * s->templateCount);
    // An observer whose plane follows a probe has its row of `whens` after them (one row per observer then). Its
    // flags are read only once the observers are known to be inside the blob.
    uint32_t whens = need;
    bool following = false;
    if (chains <= size) {
        const ComposePackObserver* o = (const ComposePackObserver*) (base + observers);
        for (uint32_t i = 0; s->observerCount > i; i++) following |= (o[i].flags & COMPOSE_OBSERVER_WHEN) != 0;
    }
    if (following) need += (uint32_t) s->observerCount * (uint32_t) sizeof(ComposePackObserverWhen);
    uint32_t phases = 0, nodes = 0, rules = 0, holds = 0, numbers = 0, tests = 0;
    const ComposePackExt* e = NULL;
    if (s->ext == 0) {
        if (need != size) return false;
    } else {
        // The ext block follows the arrays at once; its own counts are read only when it is inside the blob.
        if (s->ext != need || need > size || size - need < sizeof(ComposePackExt)) return false;
        e = (const ComposePackExt*) (base + need);
        phases = need + (uint32_t) sizeof *e;
        nodes = phases + (uint32_t) e->phaseCount * (uint32_t) sizeof(ComposePackPhase);
        rules = nodes + (uint32_t) e->nodeCount * (uint32_t) sizeof(ComposePackNode);
        holds = rules + (uint32_t) e->ruleCount * (uint32_t) sizeof(ComposePackRule);
        numbers = holds + (uint32_t) e->holdCount * (uint32_t) sizeof(ComposePackHold);
        tests = numbers + (uint32_t) e->numberCount * (uint32_t) sizeof(float);
        if (tests + (uint32_t) e->testCount * (uint32_t) sizeof(ComposePackTest) != size) return false;
    }
    a->probes = (const ComposePackProbe*) (base + probes);
    a->rows = (const ComposePackRow*) (base + rows);
    a->templates = (const ComposePackTemplate*) (base + templates);
    a->placements = (const ComposePackPlacement*) (base + placements);
    a->resolvers = (const ComposePackResolver*) (base + resolvers);
    a->observers = (const ComposePackObserver*) (base + observers);
    a->chains = (const uint16_t*) (base + chains);
    a->sets = (const uint16_t*) (base + sets);
    a->planeDx = s->flags & COMPOSE_SCENE_PLANE_DX ? (const int16_t*) (base + dx) : NULL;
    a->whens = following ? (const ComposePackObserverWhen*) (base + whens) : NULL;
    a->objects = (const ComposePackObject*) (base + objects);
    a->ext = e;
    a->phases = e != NULL ? (const ComposePackPhase*) (base + phases) : NULL;
    a->nodes = e != NULL ? (const ComposePackNode*) (base + nodes) : NULL;
    a->rules = e != NULL ? (const ComposePackRule*) (base + rules) : NULL;
    a->holds = e != NULL ? (const ComposePackHold*) (base + holds) : NULL;
    a->numbers = e != NULL ? (const float*) (base + numbers) : NULL;
    a->tests = e != NULL ? (const ComposePackTest*) (base + tests) : NULL;
    return true;
}

static bool probeOk(const ComposePackScene* s, uint8_t probe) { return probe == COMPOSE_PACK_NONE || s->probeCount > probe; }
static bool placeOk(const ComposePackScene* s, uint8_t place) { return place == COMPOSE_PACK_NONE || s->placementCount > place; }

// A template that is one translated piece on a named panel.
static bool plainTemplate(const ComposePackScene* s, const ComposePackTemplate* t, uint8_t index) {
    return s->templateCount > index && t[index].op == COMPOSE_OP_TRANSLATE && COMPOSE_PANELS > t[index].panel;
}

// A PC row no copy of the group plane shows a row above, in any frame (Compose_groupRows), or INT32_MIN where its
// numbers do not bound it. A copy shows PC rows from max(its clip's first panel row, its cut's first row + dy) - dy
// (templatePlace), so the greatest of: its cut0 where that is a number; 0 less its offset where the offset has no
// lift term and no probe (the clip's first row is the game rectangle's, 0 or under it, or its rows'); its rows' y0
// less its offset where the rows move with the lift as the offset does, and with the probe as it does (ROWS_PROBE:
// templatePlace adds the same probe rows to both, taken less or not, so they cancel at every value; review
// m0acomprevgt H1). INT32_MIN for an offset the hinge or the ride moves, or a probe its rows do not follow.
// compose_pack.py's group_top is the same rule.
COMPOSE_COLD static int32_t groupPieceTop(const ComposePackTemplate* t) {
    int32_t top = INT32_MIN;
    if ((t->flags & COMPOSE_TEMPLATE_CUT) && t->cut0Row == COMPOSE_PACK_NONE && t->cut0 != COMPOSE_CUT_OPEN_LOW) top = t->cut0;
    if (t->dyHinge == 0 && !(t->flags & COMPOSE_TEMPLATE_RIDE)) {
        bool still = t->dyProbe == COMPOSE_PACK_NONE && !(t->flags & (COMPOSE_TEMPLATE_ROWS_PROBE | COMPOSE_TEMPLATE_PROBE_LESS));
        bool follows = still || (t->dyProbe != COMPOSE_PACK_NONE && (t->flags & COMPOSE_TEMPLATE_ROWS_PROBE));
        if (still && t->dyLift == 0 && -(int32_t) t->dy0 > top) top = -(int32_t) t->dy0;
        if (follows && (t->flags & COMPOSE_TEMPLATE_ROWS) && t->y0Lift == t->dyLift && t->y0 - t->dy0 > top) top = t->y0 - t->dy0;
    }
    return top;
}

// The ROWS probe of a view term (an offset's, taken less: layout revision 15). templatePlace works its rows out from
// its row itself (viewRows), so it is that row and nothing else: one probe's row (no centre of two), against the view
// of the frame with no top of its own, no track, no veto (no tests at all), no rows kept, and its `less` a whole
// number and a half, k + 0.5, |k| within 32768 (its rows are then floor(c) - k: compose_pack.py, _view_dy).
COMPOSE_COLD static bool viewTermProbe(const ComposePackProbe* p, const float* numbers) {
    const float* n = &numbers[p->latched];
    if (p->steps != COMPOSE_ROWS_VIEW || p->speedProbe != COMPOSE_PACK_NONE || p->anchor != 0 || n[1] != 0.0f) return false;
    if (!(n[0] >= -32768.0f && n[0] <= 32768.0f)) return false;
    // less is n + 0.5: twice it is a whole odd number. 2 * n[0] is exact and within 2^16, so the int conversion is
    // too. (n[0] - 0.5f is not: -0.5 + 2^-25 rounds to -1, a whole number.)
    float t = 2.0f * n[0];
    int32_t i = (int32_t) t;
    return (float) i == t && (i & 1) != 0;
}

// One usable as an endpoint, an observer's map or the touch plane: there in every frame, and it does not ride. A view
// term's piece (COMPOSE_TEMPLATE_PROBE_LESS, layout revision 15) is one: templatePlace works its offset out in every
// frame, as it does a probe's. An observer asks more of its map than this (no probe at all: Compose_openPack).
COMPOSE_COLD static bool fixedTemplate(const ComposePackScene* s, const ComposePackTemplate* t, uint8_t index) {
    return plainTemplate(s, t, index) && !(t[index].flags & ~(uint32_t) (COMPOSE_TEMPLATE_ROWS | COMPOSE_TEMPLATE_ROWS_PROBE |
                                                                         COMPOSE_TEMPLATE_CUT | COMPOSE_TEMPLATE_PROBE_LESS));
}

// A probe whose value is a room row: an instance's y (now, at its start or the step before) or a latched y.
// A number a rows probe gives as its value, or works in: a whole row. (One with a fraction would be one value on the
// frame it is worked out on and another from the latch's int16, and a rate cast to whole rows would not be the rate.)
// Whether it has a fraction is all this asks: how far a row may be is each number's own bound to say, and a float
// of 2^23 or more has none.
COMPOSE_ONCE static bool wholeRow(float v) {
    return !(v > -8388608.0f && v < 8388608.0f) || (float) (int32_t) v == v;
}

COMPOSE_ONCE static bool verticalProbe(const ComposePackScene* s, const ComposePackProbe* p, uint8_t index) {
    if (index >= s->probeCount) return false;
    if (p[index].kind == COMPOSE_PROBE_LATCHED) return p[index].anchor == COMPOSE_ANCHOR_Y;
    return p[index].kind == COMPOSE_PROBE_INSTANCE &&
           (p[index].anchor == COMPOSE_ANCHOR_Y || p[index].anchor == COMPOSE_ANCHOR_YSTART || p[index].anchor == COMPOSE_ANCHOR_YPREVIOUS);
}

// A chain at `at`: its header and ids inside the array, ids in range.
COMPOSE_ONCE static bool chainOk(const ComposePackScene* s, const uint16_t* chains, uint32_t at) {
    if (at >= s->chainCount) return false;
    uint32_t count = chains[at] >> 8;
    if (count > COMPOSE_MAX_CHAIN || at + 1u + count > s->chainCount) return false;
    if (s->flags & COMPOSE_SCENE_MARGIN) {
        if (at < 3u) return false;
        uint32_t rows = (1u << count) - 1u, selectors = rows | (1u << count);
        if ((chains[at - 2u] & ~(selectors | rows << 8)) || (chains[at - 1u] & ~selectors)) return false;
    }
    for (uint32_t i = 0; count > i; i++) {
        if (chains[at + 1u + i] >= s->resolverCount) return false;
    }
    return true;
}

static bool nodeOk(const ComposePackExt* e, uint8_t node) { return node == COMPOSE_PACK_NONE || e->nodeCount > node; }

// The schema 4 block: phases, predicate nodes, latch rules, holds, numbers. Every index in range; the machine it
// describes cannot loop inside a frame without the frame's own bound, or step outside a table.
COMPOSE_ONCE static bool extOk(const ComposePackScene* s, const SceneArrays* a) {
    const ComposePackExt* e = a->ext;
    if (1 > e->phaseCount || e->phaseCount > COMPOSE_MAX_PHASES || e->nodeCount > COMPOSE_MAX_NODES || e->ruleCount > COMPOSE_MAX_RULES ||
        e->holdCount > COMPOSE_MAX_HOLDS || e->numberCount > COMPOSE_MAX_NUMBERS || (e->whileOnly & ~COMPOSE_EXT_WHILE_ONLY) != 0)
        return false;
    // A block that is there for the `while` alone is the empty block but for it: nothing in it is read, so nothing
    // in it may say more.
    if (e->whileOnly) {
        static const ComposePackPhase rest = {COMPOSE_PHASE_REST, 0, 0, 0, COMPOSE_PACK_NONE, 0, COMPOSE_PACK_NONE,
                                              COMPOSE_PACK_NONE, COMPOSE_PACK_NONE, 0, {{0, 0, 0}, {0, 0, 0}}};
        if (!(s->flags & COMPOSE_SCENE_TOUCH_WHOLE) || e->touchWhile == COMPOSE_PACK_NONE || e->phaseCount != 1 ||
            e->nodeCount != 0 || e->ruleCount != 0 || e->holdCount != 0 || e->numberCount != 0 || e->testCount != 0 ||
            e->lineRow != COMPOSE_PACK_NONE || e->liftRow != COMPOSE_PACK_NONE || e->liftGap != 0 ||
            e->edgeProbe != COMPOSE_PACK_NONE || e->groupPlacement != COMPOSE_PACK_NONE || e->landedLift != 0 ||
            e->sideProbe != COMPOSE_PACK_NONE || memcmp(&a->phases[0], &rest, sizeof rest) != 0)
            return false;
    }
    // The stylus's `while` (layout revision 16): a frame probe of the scene that is worked out on every route (no
    // END sample, no latched kind), in a scene with nothing a frame of the other route would leave behind: no
    // phase but rest, no hold, no one-panel place, no group plane, no edge, no observer, no play change, no end
    // probe and no stage after 0 ("The stylus's whole place").
    if (!(s->flags & COMPOSE_SCENE_TOUCH_WHOLE)) {
        if (e->touchWhile != 0) return false;
    } else if (e->touchWhile != COMPOSE_PACK_NONE) {
        const ComposePackProbe* w = e->touchWhile < s->probeCount ? &a->probes[e->touchWhile] : NULL;
        if (w == NULL || w->kind == COMPOSE_PROBE_PRESS || e->phaseCount != 1 || e->holdCount != 0 ||
            e->sideProbe != COMPOSE_PACK_NONE || e->groupPlacement != COMPOSE_PACK_NONE || e->edgeProbe != COMPOSE_PACK_NONE ||
            s->observerCount != 0 || s->play != 0 || s->endProbe != COMPOSE_PACK_NONE || s->stage != 0)
            return false;
        for (uint32_t i = 0; s->probeCount > i; i++) {
            if ((a->probes[i].sample & COMPOSE_SAMPLE_END) || a->probes[i].kind == COMPOSE_PROBE_LATCHED) return false;
        }
    }
    // The one-panel place is the tall space's: its side is a number the port computes, sampled with the frame.
    bool sided = e->sideProbe != COMPOSE_PACK_NONE;
    if (sided && (!(s->flags & COMPOSE_SCENE_TALL) || e->sideProbe >= s->probeCount || a->probes[e->sideProbe].kind != COMPOSE_PROBE_NAMED ||
                  a->probes[e->sideProbe].sample != 0))
        return false;
    if ((e->lineRow != COMPOSE_PACK_NONE && e->lineRow >= s->rowCount) || (e->liftRow != COMPOSE_PACK_NONE && e->liftRow >= s->rowCount) ||
        (e->liftRow != COMPOSE_PACK_NONE && s->liftProbe != COMPOSE_PACK_NONE))
        return false;
    if (e->edgeProbe != COMPOSE_PACK_NONE && !verticalProbe(s, a->probes, e->edgeProbe)) return false;
    if (e->landedLift > COMPOSE_LIFT_ROWS || e->landedLift < ((s->flags & COMPOSE_SCENE_TALL) ? -COMPOSE_LIFT_ROWS : 0)) return false;
    if (e->groupPlacement != COMPOSE_PACK_NONE) {
        if (e->groupPlacement >= s->placementCount || a->placements[e->groupPlacement].count > COMPOSE_MAX_GROUP) return false;
        const ComposePackPlacement* g = &a->placements[e->groupPlacement];
        if ((uint32_t) g->first + g->count > s->templateCount) return false;
        for (uint32_t k = 0; g->count > k; k++) {
            if (!plainTemplate(s, a->templates, (uint8_t) (g->first + k))) return false;
            if (-COMPOSE_GROUP_ABOVE_MOST > groupPieceTop(&a->templates[g->first + k])) return false;
        }
    }
    for (uint32_t i = 0; e->nodeCount > i; i++) {
        const ComposePackNode* n = &a->nodes[i];
        if (n->op >= COMPOSE_NODE_OPS || n->reserved != 0) return false;
        if (n->op == COMPOSE_NODE_PROBE && n->a >= s->probeCount) return false;
        if (n->op == COMPOSE_NODE_NOT && n->a >= i) return false;
        if ((n->op == COMPOSE_NODE_ALL || n->op == COMPOSE_NODE_ANY) && (n->a >= i || n->b >= i)) return false;
        if (n->op == COMPOSE_NODE_PHASE && (((uint32_t) n->a | (uint32_t) n->b << 8) >> e->phaseCount) != 0) return false;
    }
    for (uint32_t i = 0; e->phaseCount > i; i++) {
        const ComposePackPhase* p = &a->phases[i];
        if (p->kind >= COMPOSE_PHASE_KINDS || (p->kind == COMPOSE_PHASE_REST) != (i == 0) || (p->flags & ~31u) || p->reserved != 0) return false;
        // The one-panel place: a scene that has one; the arena is at its landed lift there; a phase that goes there
        // or leaves has a glide to ride over, and a wait is there or is not.
        uint32_t one = p->flags & (COMPOSE_PHASE_ONE | COMPOSE_PHASE_ONE_FROM);
        bool moves = one == COMPOSE_PHASE_ONE || one == COMPOSE_PHASE_ONE_FROM;
        if ((p->flags & (COMPOSE_PHASE_ONE | COMPOSE_PHASE_ONE_FROM | COMPOSE_PHASE_SIDE)) && !sided) return false;
        if ((p->flags & COMPOSE_PHASE_ONE) && !(p->flags & COMPOSE_PHASE_LANDED)) return false;
        if (moves && (p->kind != COMPOSE_PHASE_TIMED || p->glide == 0)) return false;
        if (one != 0 && (p->flags & COMPOSE_PHASE_EDGE)) return false;
        if (!nodeOk(e, p->start) || !nodeOk(e, p->until) || !nodeOk(e, p->late)) return false;
        if (p->next != COMPOSE_PACK_NONE && (p->next >= e->phaseCount || p->next == 0)) return false;
        // A start is tested where the machine waits: at rest or in a wait.
        if (p->from >= e->phaseCount || a->phases[p->from].kind == COMPOSE_PHASE_TIMED) return false;
        if (i == 0 && (p->start != COMPOSE_PACK_NONE || p->flags != 0)) return false;
        if (p->kind == COMPOSE_PHASE_WAIT && p->until == COMPOSE_PACK_NONE) return false;
        bool ramped = p->ramp[0][2] != 0 || p->ramp[1][2] != 0;
        if (p->kind == COMPOSE_PHASE_TIMED) {
            if (1 > p->frames || p->frames > ROWS || p->glide > p->frames || p->ramp[0][2] > p->frames || p->ramp[1][2] > p->frames) return false;
            if ((p->flags & COMPOSE_PHASE_EDGE) && (p->glide == 0 || e->edgeProbe == COMPOSE_PACK_NONE)) return false;
        } else if (p->frames != 0 || p->glide != 0 || ramped || (p->flags & COMPOSE_PHASE_EDGE)) {
            return false;
        }
    }
    for (uint32_t i = 0; e->holdCount > i; i++) {
        const ComposePackHold* h = &a->holds[i];
        uint32_t engage = h->flags & (COMPOSE_HOLD_START | COMPOSE_HOLD_UNFINISHED);
        if (h->trigger >= e->nodeCount || !nodeOk(e, h->when) || (h->flags & ~7u) || engage == 0 ||
            engage == (COMPOSE_HOLD_START | COMPOSE_HOLD_UNFINISHED) || ((h->flags & COMPOSE_HOLD_PRESS) && !(h->flags & COMPOSE_HOLD_START)))
            return false;
        if (h->first >= e->phaseCount || a->phases[h->first].kind != COMPOSE_PHASE_TIMED || !(h->phases & (1u << h->first)) ||
            ((uint32_t) h->phases >> e->phaseCount) != 0 || 1 > h->limit)
            return false;
        for (uint32_t k = 0; e->phaseCount > k; k++) {
            if ((h->phases & (1u << k)) && a->phases[k].kind != COMPOSE_PHASE_TIMED) return false; // a hold never waits on the game
        }
        if (!nodeOk(e, h->expect) || (h->expect != COMPOSE_PACK_NONE && !(h->flags & COMPOSE_HOLD_PRESS))) return false;
    }
    for (uint32_t i = 0; e->numberCount > i; i++) {
        if (!(a->numbers[i] == a->numbers[i])) return false;
    }
    return true;
}

// What a worked-out probe may read: a probe in a slot before it (one pass over the slots has it ready). One that is
// not END reads no END probe (it is worked out before they are sampled); none reads a PRESENTATION probe (a hold's
// test takes those as met, and a value worked out over one would not follow).
COMPOSE_ONCE static bool readOk(const SceneArrays* a, uint32_t owner, uint32_t probe) {
    if (probe >= owner) return false;
    uint8_t sample = a->probes[probe].sample;
    return !(sample & COMPOSE_SAMPLE_PRESENTATION) && ((a->probes[owner].sample & COMPOSE_SAMPLE_END) || !(sample & COMPOSE_SAMPLE_END));
}

// A worked-out probe's run of tests: each reads probes the owner may read, and tests before itself in the run.
COMPOSE_ONCE static bool runOk(const SceneArrays* a, uint32_t owner, uint32_t first, uint32_t count) {
    for (uint32_t k = 0; count > k; k++) {
        const ComposePackTest* t = &a->tests[first + k];
        if (t->op >= COMPOSE_TEST_OPS || t->reserved != 0 || !(t->k == t->k)) return false;
        if (t->op >= COMPOSE_TEST_NOT) {
            if (t->a >= k || (t->op == COMPOSE_TEST_NOT ? t->b != COMPOSE_PACK_NONE : t->b >= k)) return false;
            continue;
        }
        if (!readOk(a, owner, t->a)) return false;
        if (t->op == COMPOSE_TEST_ON ? t->b != COMPOSE_PACK_NONE : (t->b != COMPOSE_PACK_NONE && !readOk(a, owner, t->b))) return false;
    }
    return true;
}

// A latch's rules, over its run of `run` tests. `edges`: the EDGE and RISE rules before these, each with its bit of
// ComposeLatch.rise in rule order.
COMPOSE_COLD static bool rulesOk(const ComposePackRule* r, uint32_t count, uint32_t run, uint32_t* edges) {
    for (uint32_t k = 0; count > k; k++, r++) {
        if (r->action >= COMPOSE_RULE_ACTIONS || r->trigger >= COMPOSE_RULE_TRIGGERS || r->on >= run || r->reserved[0] != 0 || r->reserved[1] != 0)
            return false;
        if (r->gate != COMPOSE_PACK_NONE && r->gate >= run) return false;
        if (r->trigger == COMPOSE_RULE_RISE ? r->was >= run : r->was != COMPOSE_PACK_NONE) return false;
        if (r->trigger == COMPOSE_RULE_LEVEL) {
            if (r->rise != 0) return false;
        } else if (*edges >= COMPOSE_MAX_EDGES || r->rise != (*edges)++) {
            return false;
        }
    }
    return true;
}

// A row's key and masks (ComposePackResolver.key): each mask whole or absent, the call's and the sprite's as the
// flags say; no key bit outside them; each value they name one a draw can have; and the bounds the row takes, one
// convention's or every one's.
static inline bool keyOk(const ComposePackResolver* r) {
    uint32_t event = r->mask & COMPOSE_KEY_EVENT;
    uint32_t mask = event | ((r->flags & COMPOSE_RESOLVER_CALL) ? COMPOSE_KEY_CALL : 0u) | ((r->flags & COMPOSE_RESOLVER_SPRITE) ? COMPOSE_KEY_SPRITE : 0u);
    if (r->mask != mask || (event != 0 && event != COMPOSE_KEY_EVENT) || (r->key & ~mask)) return false;
    if ((r->key & COMPOSE_KEY_EVENT) > COMPOSE_EVENT_OTHER || (r->key >> 8 & 0xFFu) > COMPOSE_CALL_CLEAR) return false;
    if ((mask & COMPOSE_KEY_SPRITE) && r->key >> 16 == COMPOSE_KEY_NO_SPRITE) return false;
    return r->known == COMPOSE_KNOWN_ANY || r->known == 1u << COMPOSE_BOUNDS_ACTUAL || r->known == 1u << COMPOSE_BOUNDS_FIRST_CORNER ||
           r->known == 1u << COMPOSE_BOUNDS_TILED_PROXY;
}

// The two rows share the selection predicate, class, line, observers and geometry extension.
// Only the four placements differ. No indirect walk is allowed.
static bool excursionPair(const ComposePackResolver* r, const ComposePackResolver* open) {
    if (r->fromTemplate < COMPOSE_MOTION_SPRITE || r->fromTemplate > COMPOSE_MOTION_INSTANCE || r->toTemplate) return false;
    for (uint32_t i = 0; i < 4; ++i)
        if ((r->place[i] == COMPOSE_PACK_NONE) != (open->place[i] == COMPOSE_PACK_NONE)) return false;
    ComposePackResolver expected = *r;
    memcpy(expected.place, open->place, sizeof expected.place);
    expected.fromProbe = expected.toProbe = expected.fromTemplate = expected.toTemplate = 0;
    bool extension = r->extend == COMPOSE_EXTEND_NONE;
#ifdef COMPOSE_LINGER_EXCURSION
    extension |= r->extend == COMPOSE_EXTEND_LINGER &&
                 (r->fromTemplate == COMPOSE_MOTION_SPRITE || r->fromTemplate == COMPOSE_MOTION_INSTANCE);
#endif
    return r->kind != COMPOSE_KIND_TWO_ENDPOINT && extension && !memcmp(&expected, open, sizeof expected);
}

// Every count, index and enum of one scene blob. A blob that passes cannot make the frame or a draw step outside its
// tables or over the bounds in compose.h.
// Whether q, a piece before an AFTER piece t in its placement, can take rows of t's clip in a frame of one side
// (other: the flag of the other side's templates): translated, of the side, on t's panel or the game's (addPiece).
static inline bool takesRows(const ComposePackTemplate* q, const ComposePackTemplate* t, uint32_t other) {
    return !(q->flags & other) && q->op == COMPOSE_OP_TRANSLATE && (q->panel == t->panel || q->panel == COMPOSE_TEMPLATE_GAME);
}

// Whether two AFTER pieces, index k of the templates at a and index j of those at b, have one clip in every frame of
// a side: the same template but for op, geom and channel, and the same pieces before each that can take its rows.
COMPOSE_ONCE static bool sameAfter(const ComposePackTemplate* a, uint32_t k, const ComposePackTemplate* b, uint32_t j, uint32_t other, const SceneArrays* all) {
    if (all->planeDx && all->planeDx[a + k - all->templates] != all->planeDx[b + j - all->templates]) return false;
    ComposePackTemplate x = a[k], y = b[j];
    x.op = y.op = x.geom = y.geom = x.channel = y.channel = 0;
    if (memcmp(&x, &y, sizeof x) != 0) return false;
    for (uint32_t m = 0, n = 0;; m++, n++) {
        while (k > m && !takesRows(&a[m], &a[k], other)) m++;
        while (j > n && !takesRows(&b[n], &b[j], other)) n++;
        if (m == k || n == j) return m == k && n == j;
        if (all->planeDx && all->planeDx[a + m - all->templates] != all->planeDx[b + n - all->templates]) return false;
        if (memcmp(&a[m], &b[n], sizeof a[m]) != 0) return false;
    }
}

// compose_pack.template(panel, op=op) with every other argument its default: the whole call at offset 0 on that
// panel, no cut, no clip rows, no probe, no channel.
COMPOSE_ONCE static bool canonical(const ComposePackTemplate* t, uint8_t panel, uint8_t op) {
    return t->panel == panel && t->op == op && t->geom == COMPOSE_GEOM_WHOLE && t->flags == 0 && t->dy0 == 0 && t->dyLift == 0 &&
           t->dyHinge == 0 && t->dyProbe == COMPOSE_PACK_NONE && t->cut0Row == COMPOSE_PACK_NONE && t->cut1Row == COMPOSE_PACK_NONE &&
           t->channel == 0 && t->y0 == 0 && t->y1 == 0 && t->y0Lift == 0 && t->y1Lift == 0 && t->cut0 == 0 && t->cut1 == 0 &&
           t->flags2 == 0;
}

// A REPEAT piece's reach (compose_pack.h, COMPOSE_REPEAT_INDEX_MOST): the most rows its offset on its panel can be from
// zero over every lift and hinge. templatePlace uses direct panel coordinates on both panels.
COMPOSE_ONCE static int32_t repeatReach(const ComposePackTemplate* t, const ComposePackExt* e) {
    bool rides = e && e->sideProbe != COMPOSE_PACK_NONE && !(t->flags & COMPOSE_TEMPLATE_NOT_TOP);
    int32_t reach = 0;
    for (int32_t i = 0; i <= 1; i++) {
        int32_t hinge = i * (int32_t) COMPOSE_REPEAT_HINGE_MOST;
        int32_t base = t->dy0 + t->dyHinge * hinge;
        int32_t atTop = base + (rides ? t->dyLift * (ROWS + hinge) : 0);
        if (abs(base) > reach) reach = abs(base);
        if (abs(atTop) > reach) reach = abs(atTop);
    }
    return reach + abs(t->dyLift) * COMPOSE_LIFT_ROWS;
}

// A group run is stored in PC coordinates and projected with the named plane. A draw
// may narrow the plane's rows or PC cut, but its surviving pixels need that same map.
COMPOSE_ONCE static bool groupDestination(const SceneArrays* a, uint32_t index) {
    if (!a->ext || a->ext->groupPlacement == COMPOSE_PACK_NONE) return false;
    const ComposePackPlacement* g = &a->placements[a->ext->groupPlacement];
    const ComposePackTemplate* t = &a->templates[index];
    for (uint32_t k = g->first; k < (uint32_t) g->first + g->count; k++) {
        const ComposePackTemplate* d = &a->templates[k];
        if (((t->channel ^ d->channel) & (COMPOSE_CHANNEL_MASK | COMPOSE_CHANNEL_GROUP)) ||
            t->panel != d->panel || (a->planeDx && a->planeDx[index] != a->planeDx[k]) ||
            t->dy0 != d->dy0 || t->dyLift != d->dyLift || t->dyHinge != d->dyHinge || t->dyProbe != d->dyProbe ||
            ((t->flags ^ d->flags) & (COMPOSE_TEMPLATE_PROBE_LESS | COMPOSE_TEMPLATE_RIDE)) ||
            (d->flags & ~t->flags & (COMPOSE_TEMPLATE_TOP_ONLY | COMPOSE_TEMPLATE_NOT_TOP))) continue;
        if ((d->flags & COMPOSE_TEMPLATE_ROWS) &&
            (!(t->flags & COMPOSE_TEMPLATE_ROWS) || ((t->flags ^ d->flags) & COMPOSE_TEMPLATE_ROWS_PROBE) ||
             t->y0Lift != d->y0Lift || t->y1Lift != d->y1Lift || t->y0 < d->y0 || t->y1 > d->y1)) continue;
        if (d->flags & COMPOSE_TEMPLATE_CUT) {
            if (!(t->flags & COMPOSE_TEMPLATE_CUT)) continue;
            // All live cuts are in [0, ROWS]. Different live rows need no assumed ordering.
            if (d->cut0Row != COMPOSE_PACK_NONE ? d->cut0Row != t->cut0Row :
                d->cut0 > (t->cut0Row == COMPOSE_PACK_NONE ? t->cut0 : 0)) continue;
            if (d->cut1Row != COMPOSE_PACK_NONE ? d->cut1Row != t->cut1Row :
                d->cut1 < (t->cut1Row == COMPOSE_PACK_NONE ? t->cut1 : ROWS)) continue;
            if ((d->flags2 & COMPOSE_TEMPLATE_OPEN_LIVE) && !(t->flags2 & COMPOSE_TEMPLATE_OPEN_LIVE)) continue;
        }
        return true;
    }
    return false;
}

// Whether a placement of the scene (or its stay placement) has a REPEAT template. A lingering copy is drawn from its
// row's answer with no placement of the frame's table, so it has no period to repeat by (Compose_repeatPeriod): the
// builder never writes a lingering row that places one, and the composer opens no pack with one.
// The placements are already bounded by the scene's templates (sceneOk's placement loop).
COMPOSE_ONCE static bool placesRepeat(const ComposePackPlacement* placements, const ComposePackTemplate* templates, uint8_t place) {
    if (place == COMPOSE_PACK_NONE) return false;
    for (uint32_t pass = 0; 2 > pass; pass++) {
        const ComposePackPlacement* p = &placements[place];
        for (uint32_t k = 0; p->count > k; k++) {
            if (templates[p->first + k].flags2 & COMPOSE_TEMPLATE_REPEAT) return true;
        }
        if (p->stay == 0) break;
        place = p->stay;
    }
    return false;
}

// The ordinary route owns any frame where the guard is false. No state from composed frames may be
// needed to resume after such a frame, and no play or output history may leak across the route change.
COMPOSE_ONCE static bool guardOk(const ComposePackScene* s, const SceneArrays* a) {
    const ComposePackExt* e = a->ext;
    if (!(s->flags & COMPOSE_SCENE_SPLIT) || s->mode || s->observerCount || s->play ||
        s->endProbe != COMPOSE_PACK_NONE || s->stage) return false;
    if (e != NULL && (e->phaseCount != 1 || e->holdCount || e->ruleCount || e->sideProbe != COMPOSE_PACK_NONE ||
                      e->groupPlacement != COMPOSE_PACK_NONE || e->edgeProbe != COMPOSE_PACK_NONE)) return false;
    for (uint32_t i = 0; i < s->probeCount; ++i) {
        const ComposePackProbe* p = &a->probes[i];
        if ((p->sample & (COMPOSE_SAMPLE_END | COMPOSE_SAMPLE_PRESENTATION)) ||
            p->kind == COMPOSE_PROBE_LATCHED || p->kind == COMPOSE_PROBE_GLATCH ||
            (p->kind == COMPOSE_PROBE_ROWS && (p->steps & COMPOSE_ROWS_LAST))) return false;
    }
    for (uint32_t i = 0; i < s->resolverCount; ++i) {
        if (a->resolvers[i].extend & COMPOSE_EXTEND_LINGER) return false;
    }
    return true;
}

COMPOSE_ONCE static bool sceneOk(const ComposePackHeader* h, const ComposePackDir* d, const ComposePackScene* s, bool* strike) {
    *strike = false;
    SceneArrays a;
    if (d->size < sizeof(ComposePackScene) || s->room != d->room || s->group != d->group) return false;
    if (s->probeCount > COMPOSE_MAX_PROBES || s->observerCount > COMPOSE_MAX_OBSERVERS ||
        s->templateCount > COMPOSE_MAX_TEMPLATES || s->placementCount > COMPOSE_MAX_PLACEMENTS || 2 > s->placementCount ||
        s->twoCount > COMPOSE_MAX_TWO || s->resolverCount > COMPOSE_MAX_RESOLVERS || s->objCount > h->objectCount + h->siteCount ||
        s->rowCount > COMPOSE_MAX_ROWS)
        return false;
    if (!sceneArrays(s, d->size, &a) || (s->flags & ~COMPOSE_SCENE_FLAGS)) return false;
    if (s->stage >= COMPOSE_MAX_STAGES || (a.ext != NULL && !extOk(s, &a))) return false;
    // A play change is a Split fight's: a split scene's (one group's, or a room's own scene: a room that is its one
    // fight, room_floweybattle), and never the number that is no value.
    if (s->play != 0 && (s->play == COMPOSE_PLAY_NO_VALUE || !(s->flags & COMPOSE_SCENE_SPLIT))) return false;
    // And none with the stylus's whole place: a stylus toggle would end the interval and readmit the fight on route
    // ORIGINAL, which runs PC's play, so a play change locked at the fight's entry would be turned off. There is no
    // rule for how the stylus meets a locked play change, so the two do not meet.
    if (s->play != 0 && (s->flags & COMPOSE_SCENE_TOUCH_WHOLE)) return false;
    uint32_t numbers = a.ext != NULL ? a.ext->numberCount : 0u;
    if (!probeOk(s, s->liftProbe) || !probeOk(s, s->endProbe) || s->defaultPlacement >= s->placementCount) return false;
    if (0 > s->seam || s->seam > ROWS || s->lift < -COMPOSE_LIFT_ROWS || s->lift > COMPOSE_LIFT_ROWS) return false;
    if (1 > s->band || s->band > ROWS || 0 > s->topRow || s->topRow > ROWS) return false;
    if ((s->flags & COMPOSE_SCENE_CONFLICT) && s->conflict >= s->observerCount) return false;
    uint8_t guard = COMPOSE_PACK_NONE;
    uint32_t latched = 0;
    uint32_t tests = a.ext != NULL ? a.ext->testCount : 0u, rules = a.ext != NULL ? a.ext->ruleCount : 0u;
    uint32_t testAt = 0, ruleAt = 0, edges = 0; // the runs and the rules are in slot order, each probe's own together
    uint32_t lasts = 0; // the ROWS probes that keep their last value: the latch holds one
    // The features the blob uses, by the builder's own rules for the mask (a resolver's kind is checked where it is
    // read): each must be in the header's, or a composer from before the feature would have opened the pack.
    uint32_t used2 = a.planeDx != NULL ? COMPOSE_FEATURE2_PLANE_DX : 0u; // the second features word's (the header flags word's high half)
    uint32_t used3 = 0, ramps = 0, rampsNamed = 0; // the third word's (ComposePack_features3); the RAMP probes, and those a template names
    if (s->flags & COMPOSE_SCENE_MARGIN) {
        if (!s->chainCount || a.chains[0] >= s->placementCount || !(h->features & COMPOSE_FEATURE_TOP_AS_IS)) return false;
        used2 |= COMPOSE_FEATURE2_MARGIN;
    }
    uint32_t used = (s->observerCount != 0 ? COMPOSE_FEATURE_OBSERVERS : 0u) | ((s->flags & COMPOSE_SCENE_TALL) ? COMPOSE_FEATURE_TALL : 0u) |
                    (s->rowCount != 0 ? COMPOSE_FEATURE_LIVE_ROWS : 0u) | (s->stage != 0 ? COMPOSE_FEATURE_STAGES : 0u) |
                    ((s->flags & COMPOSE_SCENE_TOUCH_WHOLE) ? COMPOSE_FEATURE_TOUCH_WHOLE : 0u);
    if (a.ext != NULL)
        used |= COMPOSE_FEATURE_PHASES | (a.ext->groupPlacement != COMPOSE_PACK_NONE ? COMPOSE_FEATURE_GROUP : 0u) |
                (a.ext->holdCount != 0 ? COMPOSE_FEATURE_HOLDS : 0u) |
                (a.ext->lineRow != COMPOSE_PACK_NONE || a.ext->liftRow != COMPOSE_PACK_NONE ? COMPOSE_FEATURE_LIVE_LINE : 0u);
    for (uint32_t i = 0; s->probeCount > i; i++) {
        const ComposePackProbe* p = &a.probes[i];
        if (p->kind >= COMPOSE_PROBE_KINDS || p->name[sizeof(p->name) - 1] != 0) return false;
        used |= p->kind == COMPOSE_PROBE_INSTANCE ? COMPOSE_FEATURE_INSTANCE_PROBES
              : p->kind == COMPOSE_PROBE_COUNT ? COMPOSE_FEATURE_COUNT_PROBES
              : p->kind == COMPOSE_PROBE_LATCHED ? COMPOSE_FEATURE_LATCHED_PROBES
              : p->kind > COMPOSE_PROBE_LATCHED ? COMPOSE_FEATURE_VALUE_PROBES : 0u;
        if (p->kind == COMPOSE_PROBE_ROWS && (p->anchor & COMPOSE_ROWS_TRACK)) used |= COMPOSE_FEATURE_TRACK;
        if (p->kind > COMPOSE_PROBE_LATCHED && a.ext == NULL) return false;
        bool end = (p->sample & COMPOSE_SAMPLE_END) != 0;
        if (p->sample & COMPOSE_PACK_PROBE_COMPOSE_WHILE) {
            if (guard != COMPOSE_PACK_NONE || p->sample != COMPOSE_PACK_PROBE_COMPOSE_WHILE) return false;
            guard = (uint8_t) i;
            used2 |= COMPOSE_FEATURE2_COMPOSE_WHILE;
        }
        if ((p->sample & ~(COMPOSE_SAMPLE_FLAGS | COMPOSE_PACK_PROBE_COMPOSE_WHILE)) || ((p->sample & COMPOSE_SAMPLE_PRESENTATION) && p->kind != COMPOSE_PROBE_NAMED)) return false;
        // What the frame's rows are made of is worked out with the frame.
        if (end && (p->kind == COMPOSE_PROBE_LATCHED || p->kind == COMPOSE_PROBE_ROWS)) return false;
        if (p->kind == COMPOSE_PROBE_NAMED && (p->latched != 0 || p->speedProbe != 0)) return false; // 0.5 before revision 10: a press
        if (p->kind == COMPOSE_PROBE_PRESS) {
            if (!end || 1 > p->latched || p->latched > COMPOSE_PRESS_CONTROL || p->object >= h->objectCount) return false;
            // One that counts in one state of its taker: the state is a VAR probe of that object, before it.
            if (p->speedProbe != 0 &&
                (p->speedProbe != 1 || p->prevProbe >= i || a.probes[p->prevProbe].kind != COMPOSE_PROBE_VAR ||
                 a.probes[p->prevProbe].object != p->object || !(p->atLeast == p->atLeast)))
                return false;
        }
        if (p->kind == COMPOSE_PROBE_VAR && p->object >= h->objectCount) return false;
        if (p->kind == COMPOSE_PROBE_GLOBAL || p->kind == COMPOSE_PROBE_VAR) {
            // One element: the pack's index, or the one an earlier sampled probe holds, sampled at the same point.
            if (COMPOSE_INDEX_NONE > p->index) return false;
            if (p->indexProbe != COMPOSE_PACK_NONE) {
                if (p->index != COMPOSE_INDEX_NONE || p->indexProbe >= i) return false;
                const ComposePackProbe* at = &a.probes[p->indexProbe];
                if ((at->kind != COMPOSE_PROBE_GLOBAL && at->kind != COMPOSE_PROBE_VAR && at->kind != COMPOSE_PROBE_INSTANCE &&
                     at->kind != COMPOSE_PROBE_COUNT) ||
                    ((at->sample & COMPOSE_SAMPLE_END) != 0) != end)
                    return false;
            }
        }
        if (p->kind == COMPOSE_PROBE_GLATCH) {
            if (p->first != testAt || p->steps > COMPOSE_MAX_RUN || p->steps > tests - testAt || p->prevProbe != ruleAt ||
                p->speedProbe > rules - ruleAt || !runOk(&a, i, testAt, p->steps) || !rulesOk(&a.rules[ruleAt], p->speedProbe, p->steps, &edges))
                return false;
            testAt += p->steps, ruleAt += p->speedProbe;
        }
        if (p->kind == COMPOSE_PROBE_COND) {
            if (p->first != testAt || 1 > p->steps || p->steps > COMPOSE_MAX_RUN || p->steps > tests - testAt || !runOk(&a, i, testAt, p->steps) ||
                (p->latched != COMPOSE_PACK_NONE && (uint32_t) p->latched + 2u > numbers))
                return false;
            testAt += p->steps;
        }
        if (p->kind == COMPOSE_PROBE_RAMP) {
            // (compose_pack.h, RAMP) The empty run's fields, a source before it with the frame, two numbers that differ
            // and are a finite way apart (so each is finite); at most COMPOSE_CHANNEL_RAMPS, the ones a channel can name.
            if (p->first != testAt || p->steps != 0 || p->speedProbe != 0 || p->anchor != 0 || p->sample != 0 ||
                p->indexProbe != COMPOSE_PACK_NONE || p->index != COMPOSE_INDEX_NONE || p->atLeast != 0.0f ||
                !readOk(&a, i, p->prevProbe) || (uint32_t) p->latched + 2u > numbers || ramps >= COMPOSE_CHANNEL_RAMPS)
                return false;
            const float* n = &a.numbers[p->latched];
            float way = n[1] - n[0];
            if (way - way != 0.0f || n[0] == n[1]) return false;
            ramps++;
            used3 |= COMPOSE_FEATURE3_PROBE_ALPHA;
        }
        if (p->kind == COMPOSE_PROBE_ROWS) {
            uint32_t run = p->steps & COMPOSE_ROWS_RUN;
            if ((p->steps & COMPOSE_ROWS_LAST) && lasts++ != 0) return false;
            if (p->first != testAt || run > COMPOSE_MAX_RUN || run > tests - testAt || !runOk(&a, i, testAt, run) ||
                (uint32_t) p->latched + COMPOSE_ROWS_NUMBERS > numbers || !verticalProbe(s, a.probes, p->prevProbe) || !readOk(&a, i, p->prevProbe) ||
                (p->speedProbe != COMPOSE_PACK_NONE && (!verticalProbe(s, a.probes, p->speedProbe) || !readOk(&a, i, p->speedProbe))))
                return false;
            // The numbers its rounding is between: an int32 holds every row it can come to.
            const float* n = &a.numbers[p->latched];
            if (!(n[2] >= -32768.0f && n[2] <= n[4] && n[4] <= 32768.0f)) return false;
            // The rows it is without its rounding: `under`, `most`, `missing` and its veto's.
            if (!(wholeRow(n[3]) && wholeRow(n[4]) && wholeRow(n[5]) && wholeRow(n[6]))) return false;
            // One that keeps its rows keeps them in the latch's int16: each row it can come to is one that holds
            // (`under`, `least` to `most`, its veto's; `missing` is never kept).
            if ((p->steps & COMPOSE_ROWS_LAST) && !(n[3] >= -32768.0f && n[3] <= 32767.0f && n[4] <= 32767.0f && n[6] >= -32768.0f && n[6] <= 32767.0f)) return false;
            if (p->anchor & ~COMPOSE_ROWS_TRACK) return false;
            if (p->anchor & COMPOSE_ROWS_TRACK) {
                // A track: it is the scene's probe that keeps its rows; its four numbers are there, each test it
                // names is one of its run, and every row it can come to is one the latch's int16 holds (it moves
                // between the lift it is at and a row one of these numbers names).
                static const uint8_t rowAt[] = {2, 3, 4, 5, 6, 9, 10};
                uint32_t named = (uint32_t) p->index;
                if (!(p->steps & COMPOSE_ROWS_LAST) || (uint32_t) p->latched + COMPOSE_ROWS_NUMBERS + COMPOSE_TRACK_NUMBERS > numbers ||
                    (p->indexProbe != COMPOSE_PACK_NONE && p->indexProbe >= run))
                    return false;
                for (uint32_t k = 0; 4 > k; k++) {
                    uint32_t t = named >> (8 * k) & 255u;
                    if (t != COMPOSE_PACK_NONE && t >= run) return false;
                }
                for (uint32_t k = 0; sizeof rowAt > k; k++) {
                    if (!(n[rowAt[k]] >= (float) -COMPOSE_TRACK_ROWS && n[rowAt[k]] <= (float) COMPOSE_TRACK_ROWS)) return false;
                }
                if (!(n[7] >= 0.0f && n[7] <= (float) COMPOSE_TRACK_ROWS && n[8] >= 0.0f && n[8] <= (float) COMPOSE_TRACK_ROWS)) return false;
                // Its Step works in whole rows: the two rates, the cap and the snap.
                if (!(wholeRow(n[7]) && wholeRow(n[8]) && wholeRow(n[9]) && wholeRow(n[10]))) return false;
            }
            testAt += run;
        }
        if (p->kind == COMPOSE_PROBE_SET && (!readOk(&a, i, p->prevProbe) || (uint32_t) p->steps + p->latched > numbers)) return false;
        if (p->kind == COMPOSE_PROBE_INSTANCE) {
            if (p->anchor >= COMPOSE_ANCHORS || p->object >= h->objectCount) return false;
            if (p->anchor == COMPOSE_ANCHOR_ALARM && (0 > p->index || p->index > 11)) return false;
        }
        if (p->kind == COMPOSE_PROBE_LATCHED) {
            // Its two sources come before it, so one pass over the slots has them ready.
            if (p->latched != latched++ || latched > COMPOSE_MAX_LATCHED || !readOk(&a, i, p->prevProbe) || !readOk(&a, i, p->speedProbe) ||
                a.probes[p->prevProbe].kind != COMPOSE_PROBE_INSTANCE || a.probes[p->speedProbe].kind != COMPOSE_PROBE_INSTANCE ||
                a.probes[p->prevProbe].object != a.probes[p->speedProbe].object || !(p->atLeast > 0.0f && p->atLeast <= 65536.0f))
                return false;
        }
        if (p->kind == COMPOSE_PROBE_COUNT) {
            if (p->anchor > COMPOSE_COUNT_ANY) return false;
            if (p->object >= s->setCount || (uint32_t) p->object + 1u + a.sets[p->object] > s->setCount) return false;
            const uint16_t* set = &a.sets[p->object + 1u];
            for (uint32_t k = 0; a.sets[p->object] > k; k++) {
                if (set[k] >= h->objectCount || (k > 0 && set[k - 1] >= set[k])) return false;
            }
        }
    }
    if (testAt != tests || ruleAt != rules) return false; // a test or a rule that is no probe's
    // A lift is whole rows: the port's own, or worked out from the box (ROWS) or a state of the game (COND). The end
    // probe is a truth of the frame (a count too: an end trigger's live instances). Neither is END.
    if (s->liftProbe != COMPOSE_PACK_NONE) {
        uint8_t kind = a.probes[s->liftProbe].kind;
        if ((kind != COMPOSE_PROBE_NAMED && kind != COMPOSE_PROBE_ROWS && kind != COMPOSE_PROBE_COND) || a.probes[s->liftProbe].sample != 0) return false;
    }
    if (s->endProbe != COMPOSE_PACK_NONE) {
        uint8_t kind = a.probes[s->endProbe].kind;
        if (kind == COMPOSE_PROBE_INSTANCE || kind == COMPOSE_PROBE_VAR || kind == COMPOSE_PROBE_ROWS || kind == COMPOSE_PROBE_PRESS ||
            kind == COMPOSE_PROBE_RAMP || a.probes[s->endProbe].sample != 0)
            return false;
    }
    for (uint32_t i = 0; s->rowCount > i; i++) {
        for (uint32_t k = 0; 3 > k; k++) {
            uint8_t probe = a.rows[i].probe[k];
            if (probe != COMPOSE_PACK_NONE && !verticalProbe(s, a.probes, probe)) return false;
        }
        if (0 > a.rows[i].base || a.rows[i].base > ROWS || a.rows[i].least > ROWS) return false;
    }
    uint32_t cuts = 0, cutsTop = 0; // the clips of a frame: one that does not ride, one that does
    for (uint32_t i = 0; s->templateCount > i; i++) {
        const ComposePackTemplate* t = &a.templates[i];
        int32_t dx = a.planeDx != NULL ? a.planeDx[i] : 0;
        if (dx && (t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS)) return false;
        // (a probe channel's alpha is its RAMP probe's, not a plane's: COMPOSE_FEATURE3_PROBE_ALPHA, below)
        if ((t->channel & 3u) && (t->channel & COMPOSE_CHANNEL_MASK) != COMPOSE_CHANNEL_PROBE) used |= COMPOSE_FEATURE_ALPHA;
        if ((t->cut0Row != COMPOSE_PACK_NONE && t->cut0Row >= s->rowCount) || (t->cut1Row != COMPOSE_PACK_NONE && t->cut1Row >= s->rowCount))
            return false;
        if (t->panel >= COMPOSE_PANELS && t->panel != COMPOSE_TEMPLATE_EACH && t->panel != COMPOSE_TEMPLATE_GAME) return false;
        if (t->op > COMPOSE_OP_FILL || t->geom > COMPOSE_GEOM_INTERSECT || !probeOk(s, t->dyProbe)) return false;
        // A fill is of each panel or of one named panel; nothing else is of each.
        if (t->op == COMPOSE_OP_FILL ? t->panel == COMPOSE_TEMPLATE_GAME : t->panel == COMPOSE_TEMPLATE_EACH) return false;
        // The one-panel place's flags: on a translated piece of a named panel; a side's piece is of one side.
        uint32_t side = t->flags & (COMPOSE_TEMPLATE_TOP_ONLY | COMPOSE_TEMPLATE_NOT_TOP);
        if ((t->flags & ~255u) || side == (COMPOSE_TEMPLATE_TOP_ONLY | COMPOSE_TEMPLATE_NOT_TOP)) return false;
        if (((t->flags & (COMPOSE_TEMPLATE_RIDE | COMPOSE_TEMPLATE_AFTER)) || side != 0) && (t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS))
            return false;
        if (((t->flags & COMPOSE_TEMPLATE_RIDE) || side != 0) && (a.ext == NULL || a.ext->sideProbe == COMPOSE_PACK_NONE)) return false;
        // The panel's whole width: a translated piece of a named panel, no AFTER piece, none of the group target's.
        if (t->flags2 & COMPOSE_TEMPLATE_REPEAT) {
            // A repeat (rev 19): a translated piece of a named panel at a fixed place and rows, no probe, no channel,
            // its period from COMPOSE_REPEAT_LEAST; never with PANEL_WIDE. (The builder writes no other: repeat_ok.)
            // The "down once" mode (COMPOSE_TEMPLATE_REPEAT_ONCE) takes the period's ninth bit, on the bottom panel.
            used |= COMPOSE_FEATURE_REPEAT;
            bool once = (t->flags2 & COMPOSE_TEMPLATE_REPEAT_ONCE) != 0;
            if (once) used2 |= COMPOSE_FEATURE2_REPEAT_ONCE;
            uint32_t mode = (t->flags2 & 0xFFu) & ~(once ? COMPOSE_TEMPLATE_REPEAT_ONCE | COMPOSE_TEMPLATE_REPEAT_P8 : 0u);
            if (mode != COMPOSE_TEMPLATE_REPEAT || COMPOSE_REPEAT_PERIOD(t->flags2) < COMPOSE_REPEAT_LEAST ||
                (once && t->panel != COMPOSE_PANEL_BOTTOM) ||
                t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS || t->channel != 0 ||
                t->dyProbe != COMPOSE_PACK_NONE ||
                (t->flags & (COMPOSE_TEMPLATE_CUT | COMPOSE_TEMPLATE_AFTER | COMPOSE_TEMPLATE_RIDE | COMPOSE_TEMPLATE_ROWS_PROBE |
                             COMPOSE_TEMPLATE_PROBE_LESS)))
                return false;
            // Its copies' index fits a signed byte (compose_pack.h): the builder's offsets never pass it (repeat_reach).
            if (repeatReach(t, a.ext) + ROWS > COMPOSE_REPEAT_INDEX_MOST * (int32_t) COMPOSE_REPEAT_PERIOD(t->flags2)) return false;
        } else if (t->flags2 == COMPOSE_TEMPLATE_OPEN_LIVE) {
            // Opened above PC row 0 under a live cut (compose_pack.h): a translated top piece with rows, cut at a row.
            used2 |= COMPOSE_FEATURE2_OPEN_LIVE;
            if (t->op != COMPOSE_OP_TRANSLATE || t->panel != COMPOSE_PANEL_TOP || !(t->flags & COMPOSE_TEMPLATE_ROWS) ||
                !(t->flags & COMPOSE_TEMPLATE_CUT) || t->cut1Row == COMPOSE_PACK_NONE)
                return false;
        } else if (t->flags2 == COMPOSE_TEMPLATE_SEAM_MIRROR) {
            // Either panel (r331invert): the Bottom's copy when the game's picture is on Top, the Top's when the room's
            // Game screen Bottom form shows PC's view on the Bottom (y' = 240 - y on both: a reflection at the hinge).
            used2 |= COMPOSE_FEATURE2_SEAM_MIRROR;
            if (guard == COMPOSE_PACK_NONE || s->band != ROWS || s->topRow != 0 || s->seam != ROWS ||
                t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS || t->geom != COMPOSE_GEOM_WHOLE ||
                t->flags || t->channel || dx || t->dy0 != ROWS || t->dyLift || t->dyHinge || t->dyProbe != COMPOSE_PACK_NONE)
                return false;
        } else if (t->flags2 != 0) {
            used |= COMPOSE_FEATURE_PANEL_WIDE;
            if (t->flags2 != COMPOSE_TEMPLATE_PANEL_WIDE || t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS ||
                (t->flags & COMPOSE_TEMPLATE_AFTER) || (t->channel & COMPOSE_CHANNEL_GROUP))
                return false;
        }
        // An offset's probe is whole rows with the frame: a named one, or a ROWS one (its value is whole rows between
        // its least and most; probeRows checks them). PROBE_LESS takes them less, and only with a probe; a ROWS one is
        // only ever taken less (the view term: the builder writes no other form, so a pack with one is no builder's).
        if (t->dyProbe != COMPOSE_PACK_NONE && ((a.probes[t->dyProbe].kind != COMPOSE_PROBE_NAMED && a.probes[t->dyProbe].kind != COMPOSE_PROBE_ROWS) ||
                                                a.probes[t->dyProbe].sample != 0))
            return false;
        if ((t->flags & COMPOSE_TEMPLATE_PROBE_LESS) && t->dyProbe == COMPOSE_PACK_NONE) return false;
        if (t->dyProbe != COMPOSE_PACK_NONE && a.probes[t->dyProbe].kind == COMPOSE_PROBE_ROWS &&
            (!(t->flags & COMPOSE_TEMPLATE_PROBE_LESS) || !viewTermProbe(&a.probes[t->dyProbe], a.numbers)))
            return false;
        // A channel is a copy of the fading plane: a scene with phases, one translated piece on a named panel. The
        // probe channel (COMPOSE_FEATURE3_PROBE_ALPHA) is one of the scene's RAMP probes instead, and no copy's.
        if ((t->channel & COMPOSE_CHANNEL_MASK) == COMPOSE_CHANNEL_PROBE) {
            if ((t->channel & (COMPOSE_CHANNEL_GROUP | COMPOSE_CHANNEL_GATED | COMPOSE_CHANNEL_LANDS)) ||
                COMPOSE_CHANNEL_RAMP(t->channel) >= ramps || t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS)
                return false;
            rampsNamed |= 1u << COMPOSE_CHANNEL_RAMP(t->channel);
        } else if ((t->channel & ~31u) || ((t->channel & COMPOSE_CHANNEL_GROUP) && !(t->channel & COMPOSE_CHANNEL_MASK)) ||
                   ((t->channel & 7u) != 0 && a.ext == NULL) || (t->channel != 0 && (t->op != COMPOSE_OP_TRANSLATE || t->panel >= COMPOSE_PANELS))) {
            return false;
        }
        // Any copy on a GROUP channel goes to the group target while it fades (templatePiece), whichever placement
        // holds it: each is held to the target's rows, as the group plane's own are.
        if ((t->channel & COMPOSE_CHANNEL_GROUP) && -COMPOSE_GROUP_ABOVE_MOST > groupPieceTop(t)) return false;
        if ((t->channel & COMPOSE_CHANNEL_GROUP) && !groupDestination(&a, i)) return false;
        // A hazard's copies: the waiting one on the top panel, the landing one on the bottom (a copy of the fading
        // plane too: a hazard on it waits as any other). Both: a top piece that is its own landing piece (rev 17),
        // never one of the group target's (its rows there are PC's, not the panel's).
        uint32_t gate = t->channel & (COMPOSE_CHANNEL_GATED | COMPOSE_CHANNEL_LANDS);
        if (gate != 0 && (gate == (COMPOSE_CHANNEL_GATED | COMPOSE_CHANNEL_LANDS) ? t->panel != COMPOSE_PANEL_TOP || (t->channel & COMPOSE_CHANNEL_GROUP) :
                          t->panel != ((gate & COMPOSE_CHANNEL_GATED) ? COMPOSE_PANEL_TOP : COMPOSE_PANEL_BOTTOM)))
            return false;
        if (t->flags & COMPOSE_TEMPLATE_CUT) {
            if (t->cut0Row == COMPOSE_PACK_NONE && t->cut0 != COMPOSE_CUT_OPEN_LOW && (0 > t->cut0 || t->cut0 > ROWS)) return false;
            if (t->cut1Row == COMPOSE_PACK_NONE && t->cut1 != COMPOSE_CUT_OPEN_HIGH && (0 > t->cut1 || t->cut1 > ROWS)) return false;
        }
        // A frame's clips are kept once each (clipFor): two templates that differ only in what is drawn through the
        // clip (op, geom, channel) have one, and a fill on both panels has one on each (the panels' game rectangles
        // differ). An AFTER piece's clip is counted with its placement, below.
        if (((t->flags & (COMPOSE_TEMPLATE_ROWS | COMPOSE_TEMPLATE_CUT)) || t->flags2 != 0 || dx) && !(t->flags & COMPOSE_TEMPLATE_AFTER)) {
            bool first = true;
            for (uint32_t j = 0; first && i > j; j++) {
                ComposePackTemplate x = *t, y = a.templates[j];
                x.op = y.op = x.geom = y.geom = x.channel = y.channel = 0;
                first = (a.planeDx != NULL && dx != a.planeDx[j]) || memcmp(&x, &y, sizeof x) != 0;
            }
            uint32_t each = t->panel == COMPOSE_TEMPLATE_EACH ? COMPOSE_PANELS : 1u;
            if (first && !(t->flags & COMPOSE_TEMPLATE_TOP_ONLY)) cuts += each;
            if (first && !(t->flags & COMPOSE_TEMPLATE_NOT_TOP)) cutsTop += each;
        }
    }
    // A ramp no template names is a fade that would silently not show (Compose_packFault counts them: orphanRamps).
    if (rampsNamed != (1u << ramps) - 1u) return false;
    // Placement 0 is the identity and 1 the fill: the composer uses both without a declaration naming them.
    uint32_t pieces = 0;
    for (uint32_t i = 0; s->placementCount > i; i++) {
        const ComposePackPlacement* p = &a.placements[i];
        if ((uint32_t) p->first + p->count > s->templateCount) return false;
        // A stay placement is another one of the table, and the last word: it has no stay of its own.
        if (p->stay != 0 && (2u > i || 2u > p->stay || p->stay >= s->placementCount || p->stay == i || a.placements[p->stay].stay != 0))
            return false;
        uint32_t n = 0, top = 0; // the pieces of a frame: one that does not ride, one that does
        for (uint32_t k = 0; p->count > k; k++) {
            const ComposePackTemplate* t = &a.templates[p->first + k];
            if (!(t->flags & COMPOSE_TEMPLATE_TOP_ONLY)) n += t->panel == COMPOSE_TEMPLATE_EACH ? COMPOSE_PANELS : 1u;
            if (!(t->flags & COMPOSE_TEMPLATE_NOT_TOP)) top += t->panel == COMPOSE_TEMPLATE_EACH ? COMPOSE_PANELS : 1u;
            // One call, one blend a pixel: a fill is a placement by itself, and no piece is named twice.
            if (t->op == COMPOSE_OP_FILL && p->count != 1) return false;
            // The landing copies come before the waiting ones: one pass over a draw's pieces decides.
            if (k > 0 && (t->channel & COMPOSE_CHANNEL_LANDS) && (t[-1].channel & COMPOSE_CHANNEL_GATED)) return false;
            for (uint32_t j = 0; k > j; j++) {
                if ((a.planeDx == NULL || a.planeDx[p->first + k] == a.planeDx[p->first + j]) && memcmp(t, &a.templates[p->first + j], sizeof *t) == 0) return false;
            }
            // An AFTER piece's clip is the rows its placement's earlier pieces of the frame leave it (addPiece): a
            // clip of its own, unless an AFTER piece before it has the same one in every frame of the side
            // (sameAfter). compose_pack.Scene.frame_clips counts the same.
            if (t->flags & COMPOSE_TEMPLATE_AFTER) {
                for (uint32_t s2 = 0; 2u > s2; s2++) {
                    uint32_t other = s2 != 0 ? COMPOSE_TEMPLATE_NOT_TOP : COMPOSE_TEMPLATE_TOP_ONLY;
                    if (t->flags & other) continue;
                    bool first = true;
                    for (uint32_t i2 = 0; first && i >= i2; i2++) {
                        const ComposePackPlacement* q = &a.placements[i2];
                        for (uint32_t j = 0; first && (i2 == i ? k : q->count) > j; j++) {
                            first = !((a.templates[q->first + j].flags & COMPOSE_TEMPLATE_AFTER) &&
                                      sameAfter(&a.templates[p->first], k, &a.templates[q->first], j, other, &a));
                        }
                    }
                    if (first) *(s2 != 0 ? &cutsTop : &cuts) += t->panel == COMPOSE_TEMPLATE_EACH ? COMPOSE_PANELS : 1u;
                }
            }
        }
        if (top > n) n = top;
        if (n > COMPOSE_MAX_PIECES) return false;
        pieces += n;
    }
    if (pieces > COMPOSE_MAX_FRAME_PIECES) return false;
    if (cuts > COMPOSE_MAX_CLIPS - COMPOSE_PANELS || cutsTop > COMPOSE_MAX_CLIPS - COMPOSE_PANELS) return false;
    // Placements 0 and 1 are the identity and the fill, as the builder makes them (compose_pack.Scene: 'pc' and
    // 'fill'): every field of each template, and no stay. Route ORIGINAL draws through them alone, and its reads
    // (IDENTITY at offset 0), its touch map (one region at offset 0) and the stylus's whole place take the identity
    // to be PC's image as it is: a count, a panel and an op are not that.
    if (a.placements[0].count != 1 || a.placements[0].stay != 0 || !canonical(&a.templates[a.placements[0].first], COMPOSE_TEMPLATE_GAME, COMPOSE_OP_TRANSLATE))
        return false;
    if (a.placements[1].count != 1 || a.placements[1].stay != 0 || !canonical(&a.templates[a.placements[1].first], COMPOSE_TEMPLATE_EACH, COMPOSE_OP_FILL))
        return false;
    uint32_t twos = 0;
    uint16_t strikeRows[2];
    uint32_t strikes = 0;
    for (uint32_t i = 0; s->resolverCount > i; i++) {
        const ComposePackResolver* r = &a.resolvers[i];
        if (r->fromProbe == COMPOSE_PACK_NONE) {
            if (r->toProbe >= s->resolverCount || !excursionPair(r, &a.resolvers[r->toProbe])) return false;
            used2 |= COMPOSE_FEATURE2_EXCURSION;
        } else if (r->fromProbe >= 128) return false;
        if (r->kind >= COMPOSE_KINDS || !(h->features & (1u << r->kind)) || (r->flags & ~COMPOSE_RESOLVER_FLAGS)) return false;
        if (r->flags & COMPOSE_RESOLVER_CALL) used |= COMPOSE_FEATURE_CALL;
        if ((r->flags & COMPOSE_RESOLVER_STRADDLE) && r->kind != COMPOSE_KIND_CALL_BOUNDS) return false;
        if (!keyOk(r)) return false;
        if ((r->flags & (COMPOSE_RESOLVER_WHEN | COMPOSE_RESOLVER_WHEN_NOT)) && s->probeCount <= r->whenProbe) return false;
        if ((r->flags & COMPOSE_RESOLVER_NODE) &&
            (a.ext == NULL || a.ext->nodeCount <= r->whenProbe || (r->flags & (COMPOSE_RESOLVER_WHEN | COMPOSE_RESOLVER_WHEN_NOT))))
            return false;
        if ((r->flags & (COMPOSE_RESOLVER_AT_LINE | COMPOSE_RESOLVER_PAST_LINE)) && (a.ext == NULL || a.ext->lineRow == COMPOSE_PACK_NONE)) return false;
        uint32_t geometry = r->extend & COMPOSE_EXTEND_GEOMETRY;
        if (geometry >= COMPOSE_EXTENDS) return false;
        if (geometry == COMPOSE_EXTEND_MIRROR_LEFT &&
            (r->extend != geometry || r->kind != COMPOSE_KIND_FIXED || !(r->flags & COMPOSE_RESOLVER_CALL) ||
             (r->key & COMPOSE_KEY_CALL) != (COMPOSE_CALL_SPRITE << 8))) return false;
        if ((r->extend & COMPOSE_EXTEND_LINGER) && r->kind == COMPOSE_KIND_TWO_ENDPOINT) return false; // a copy's pieces are a table's
        // A row whose last draw is kept for a named fill (compose_pack.h, COMPOSE_EXTEND_RETAIN): a FIXED row that extends
        // nothing else, a known form, and a fill that is another row of the scene: a COVER whose `then` is the fill
        // placement and that is neither kept nor extended itself.
        if (r->extend & COMPOSE_EXTEND_RETAIN) {
            if (r->extend != COMPOSE_EXTEND_RETAIN || r->kind != COMPOSE_KIND_FIXED || r->fromProbe != COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL ||
                r->toProbe >= s->resolverCount || r->toProbe == i || r->fromTemplate != 0 || r->toTemplate != 0)
                return false;
            const ComposePackResolver* fill = &a.resolvers[r->toProbe];
            if (fill->kind != COMPOSE_KIND_COVER || fill->extend != COMPOSE_EXTEND_NONE || fill->place[0] >= s->placementCount ||
                a.placements[fill->place[0]].count == 0 || a.templates[a.placements[fill->place[0]].first].op != COMPOSE_OP_FILL)
                return false;
        }
        for (uint32_t k = 0; 4 > k; k++) {
            if (!placeOk(s, r->place[k])) return false;
        }
        if (r->kind == COMPOSE_KIND_FIXED && r->two != COMPOSE_FIXED_PLAIN) {
            const uint32_t sprite = r->fromTemplate | (uint32_t) r->toTemplate << 8;
            if (r->two != COMPOSE_FIXED_NATIVE_STRIKE || s->group != 255u || s->stage || s->observerCount ||
                !(s->flags & COMPOSE_SCENE_SPLIT) || strikes == 2u ||
                r->extend || r->key || r->mask || r->flags || r->whenProbe || r->known != (1u << COMPOSE_BOUNDS_ACTUAL) ||
                r->place[0] == COMPOSE_PACK_NONE || r->place[1] != COMPOSE_PACK_NONE || r->place[2] != COMPOSE_PACK_NONE ||
                r->place[3] != COMPOSE_PACK_NONE || r->fromProbe || r->toProbe || r->at || r->past || r->slack != 0.0f ||
                sprite == COMPOSE_KEY_NO_SPRITE || sprite >= h->spriteCount) return false;
            const ComposePackPlacement* p = &a.placements[r->place[0]];
            bool bottom = false;
            for (uint32_t k = 0; k < p->count; k++) {
                const ComposePackTemplate* t = &a.templates[p->first + k];
                if (t->op != COMPOSE_OP_TRANSLATE) return false;
                bottom |= t->panel == COMPOSE_PANEL_BOTTOM;
            }
            if (!bottom || p->stay) return false;
            if (strikes != 0) {
                const ComposePackResolver* other = &a.resolvers[strikeRows[0]];
                if (r->fromTemplate != other->fromTemplate || r->toTemplate != other->toTemplate) return false;
            }
            strikeRows[strikes++] = (uint16_t) i;
        }
        for (uint32_t k = 0; 4 > k; k++) {
            if ((r->extend & COMPOSE_EXTEND_LINGER) && placesRepeat(a.placements, a.templates, r->place[k])) return false;
        }
        // Nor one under a row that extends the call: the geometry the backend adds has rows the call's box does not give,
        // and a REPEAT piece's copies are worked out from the box (refuseRepeat).
        for (uint32_t k = 0; 4 > k; k++) {
            if ((r->extend & COMPOSE_EXTEND_GEOMETRY) && placesRepeat(a.placements, a.templates, r->place[k])) return false;
        }
        if (r->at > ROWS || r->past > ROWS) return false;
        if (r->kind == COMPOSE_KIND_COVER && !(r->slack >= 0.0f && r->slack <= 65536.0f)) return false;
        if (r->kind == COMPOSE_KIND_COVER && s->observerCount != 0 && r->place[0] != COMPOSE_PACK_NONE &&
            a.placements[r->place[0]].count != 0 && a.templates[a.placements[r->place[0]].first].op == COMPOSE_OP_FILL)
            used |= COMPOSE_FEATURE_COVER_READ;
        // How a sprite takes a fill: only on a cover that names its sprite, and both numbers or neither. (A two_endpoint
        // chain's piece and spread are its own, below.)
        bool chained = r->kind == COMPOSE_KIND_TWO_ENDPOINT && r->past != 0;
        if ((r->texelsW != 0 || r->texelsH != 0) && !chained &&
            (r->kind != COMPOSE_KIND_COVER || !(r->flags & COMPOSE_RESOLVER_SPRITE) || r->texelsW == 0 || r->texelsH == 0 ||
             (r->texelsW == COMPOSE_TEXELS_ANY) != (r->texelsH == COMPOSE_TEXELS_ANY)))
            return false;
        if (r->kind == COMPOSE_KIND_TWO_ENDPOINT) {
            // `past` is the row's chain (resolveTwo), 0 for none, else 2 to ROWS draws as the builder writes it, with its
            // piece's length. The builder refuses a chain on a hazard's row by its class (compose_pack.py,
            // refuse_hazard_row); the row says no class, but a landed top piece is a hazard's alone.
            if (r->at > COMPOSE_TWO_PC_ROWS || (chained && (r->past < 2 || r->past > ROWS || r->at == COMPOSE_TWO_TOP_LANDED ||
                                                            r->texelsW == 0 || r->texelsW > ROWS || r->texelsH > ROWS)))
                return false;
            if (r->two != twos++ || !verticalProbe(s, a.probes, r->fromProbe) || !verticalProbe(s, a.probes, r->toProbe)) return false;
            if (!fixedTemplate(s, a.templates, r->fromTemplate) || !fixedTemplate(s, a.templates, r->toTemplate)) return false;
            if (a.planeDx && a.planeDx[r->fromTemplate] != a.planeDx[r->toTemplate]) return false;
        }
    }
    if (twos != s->twoCount) return false;
    uint32_t runtimeObservers = 0;
    for (uint32_t i = 0; s->observerCount > i; i++) {
        const ComposePackObserver* o = &a.observers[i];
        if (o->reader >= h->objectCount || !fixedTemplate(s, a.templates, o->template) ||
            (o->flags & ~(COMPOSE_OBSERVER_FIRST | COMPOSE_OBSERVER_SECOND |
                          COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS | COMPOSE_OBSERVER_WHEN | COMPOSE_OBSERVER_NO_DEFAULT | COMPOSE_OBSERVER_STEP)) ||
            ((o->flags & (COMPOSE_OBSERVER_FIRST | COMPOSE_OBSERVER_SECOND)) &&
             o->flags != COMPOSE_OBSERVER_FIRST && o->flags != COMPOSE_OBSERVER_SECOND) ||
            ((o->flags & COMPOSE_OBSERVER_NO_DEFAULT) && !(o->flags & COMPOSE_OBSERVER_WHEN))) return false;
        // Its map never moves: no probe in its offset or its rows, no hinge term, no cut. Or it moves with the lift
        // alone, its PC rows fixed (COMPOSE_FEATURE_MOVING_READ): its rows' lift terms are its offset's, and a cut
        // (PC rows: the piece its contributors get, an arena piece cut at PC row 240) by numbers, so at every lift it
        // shows the same rows of the PC image. That plane is lift-only; under a constant lift (a number, no probe) it
        // never moves, and its contributors can still be checked draw by draw.
        const ComposePackTemplate* t = &a.templates[o->template];
        if (o->flags == COMPOSE_OBSERVER_FIRST) {
            if (i + 1 == s->observerCount || t->panel != COMPOSE_PANEL_TOP || o->row1 != s->band ||
                a.observers[i + 1].flags != COMPOSE_OBSERVER_SECOND ||
                a.observers[i + 1].reader != o->reader || a.observers[i + 1].row0 != o->row1) return false;
            used2 |= COMPOSE_FEATURE2_TWO_MAP_READ;
        }
        if (o->flags == COMPOSE_OBSERVER_SECOND &&
            (i == 0 || a.observers[i - 1].flags != COMPOSE_OBSERVER_FIRST || t->panel != COMPOSE_PANEL_BOTTOM)) return false;
        bool moves = s->liftProbe != COMPOSE_PACK_NONE && (t->dyLift != 0 || t->y0Lift != 0 || t->y1Lift != 0);
        int32_t rowsLift = (t->flags & COMPOSE_TEMPLATE_ROWS) ? t->dyLift : 0;
        bool liftOnly = t->dyLift != 0 && t->y0Lift == rowsLift && t->y1Lift == rowsLift;
        if (t->dyProbe != COMPOSE_PACK_NONE || t->dyHinge != 0 || (t->flags & COMPOSE_TEMPLATE_ROWS_PROBE)) return false;
        if ((t->flags & COMPOSE_TEMPLATE_CUT) && (!moves || t->cut0Row != COMPOSE_PACK_NONE || t->cut1Row != COMPOSE_PACK_NONE)) return false;
        if (moves) {
            used |= COMPOSE_FEATURE_MOVING_READ;
            if (!liftOnly || o->flags == COMPOSE_OBSERVER_FIRST) return false;
        }
        if (o->flags & COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS) {
            if (!liftOnly || (s->defaultObservers & (1u << i))) return false;
            runtimeObservers |= 1u << i;
            used2 |= COMPOSE_FEATURE2_RUNTIME_CONTRIBUTORS;
        }
        if (0 > o->row0 || o->row0 >= o->row1 || o->row1 > ROWS) return false;
        // Its rows are rows its map shows: panel rows at the scene's lift, or for a plane that moves, PC rows.
        int32_t dy = t->dy0 + t->dyLift * s->lift, y0 = 0, y1 = ROWS;
        if (moves) {
            if ((t->flags & COMPOSE_TEMPLATE_ROWS) && t->y0 - t->dy0 > y0) y0 = t->y0 - t->dy0;
            if ((t->flags & COMPOSE_TEMPLATE_ROWS) && t->y1 - t->dy0 < y1) y1 = t->y1 - t->dy0;
            if ((t->flags & COMPOSE_TEMPLATE_CUT) && t->cut0 != COMPOSE_CUT_OPEN_LOW && t->cut0 > y0) y0 = t->cut0;
            if ((t->flags & COMPOSE_TEMPLATE_CUT) && t->cut1 != COMPOSE_CUT_OPEN_HIGH && t->cut1 < y1) y1 = t->cut1;
            dy = 0;
        } else if (t->flags & COMPOSE_TEMPLATE_ROWS) {
            if (t->y0 + t->y0Lift * s->lift > y0) y0 = t->y0 + t->y0Lift * s->lift;
            if (t->y1 + t->y1Lift * s->lift < y1) y1 = t->y1 + t->y1Lift * s->lift;
        }
        if (o->row0 + dy < y0 || o->row1 + dy > y1) return false;
        if (o->flags & COMPOSE_OBSERVER_WHEN) {
            // Its plane while a probe holds (compose_pack.h, ComposePackObserverWhen): a NAMED probe the port samples
            // every frame, and a second piece at a fixed offset that shows the same rows. The observer's own is fixed.
            const ComposePackObserverWhen* w = &a.whens[i];
            if (moves || (o->flags & COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS) || w->probe >= s->probeCount ||
                a.probes[w->probe].kind != COMPOSE_PROBE_NAMED || a.probes[w->probe].sample != 0 || w->reserved != 0 ||
                !fixedTemplate(s, a.templates, w->template)) return false;
            const ComposePackTemplate* u = &a.templates[w->template];
            if (u->dyProbe != COMPOSE_PACK_NONE || u->dyHinge != 0 || (u->flags & (COMPOSE_TEMPLATE_ROWS_PROBE | COMPOSE_TEMPLATE_CUT)) ||
                (s->liftProbe != COMPOSE_PACK_NONE && (u->dyLift != 0 || u->y0Lift != 0 || u->y1Lift != 0))) return false;
            int32_t udy = u->dy0 + u->dyLift * s->lift, u0 = 0, u1 = ROWS;
            if ((u->flags & COMPOSE_TEMPLATE_ROWS) && u->y0 + u->y0Lift * s->lift > u0) u0 = u->y0 + u->y0Lift * s->lift;
            if ((u->flags & COMPOSE_TEMPLATE_ROWS) && u->y1 + u->y1Lift * s->lift < u1) u1 = u->y1 + u->y1Lift * s->lift;
            if (o->row0 + udy < u0 || o->row1 + udy > u1) return false;
            used2 |= COMPOSE_FEATURE2_OBSERVER_WHEN;
        } else if (a.whens != NULL &&
                   (a.whens[i].probe != COMPOSE_PACK_NONE || a.whens[i].template != COMPOSE_PACK_NONE || a.whens[i].reserved != 0)) {
            return false;
        }
    }
    if (used2 & COMPOSE_FEATURE2_TWO_MAP_READ) {
        for (uint32_t i = 0; i < s->observerCount; i++) {
            const ComposePackObserver* o = &a.observers[i];
            if (o->flags != COMPOSE_OBSERVER_FIRST) continue;
            for (uint32_t j = 0; j < s->observerCount; j++) {
                const ComposePackObserver* other = &a.observers[j];
                if (i == j || other->reader != o->reader || other->flags == COMPOSE_OBSERVER_SECOND) continue;
                uint32_t last = j + (other->flags == COMPOSE_OBSERVER_FIRST);
                if (o->row0 < a.observers[last].row1 && other->row0 < a.observers[i + 1].row1) return false;
            }
        }
    }
    if (s->touch != COMPOSE_PACK_NONE && s->touch != COMPOSE_TOUCH_OFF &&
        (!fixedTemplate(s, a.templates, s->touch) || a.templates[s->touch].panel != COMPOSE_PANEL_BOTTOM))
        return false;
    uint32_t contributors = 0;
    uint32_t strikeOwner = 0;
    for (uint32_t i = 0; s->objCount > i; i++) {
        if (a.objects[i].object >= h->objectCount + h->siteCount || (i > 0 && a.objects[i - 1].object >= a.objects[i].object)) return false;
        if (!chainOk(s, a.chains, a.objects[i].chain)) return false;
        contributors |= a.chains[a.objects[i].chain] & 0xFFu;
        if (strikes) {
            const uint16_t* c = a.chains + a.objects[i].chain;
            for (uint32_t k = 1; k <= (c[0] >> 8); k++) {
                if (c[k] != strikeRows[0] && (strikes != 2u || c[k] != strikeRows[1])) continue;
                const ComposePackPlacement* p = &a.placements[a.resolvers[c[k]].place[0]];
                if (++strikeOwner != 1u || k != 1u || p->count != 1u || a.objects[i].object >= h->objectCount) return false;
            }
        }
    }
    const uint32_t features3 = ComposePack_features3(h);
    if (strikes && (strikes != 2u || strikeOwner != 1u || !(features3 & COMPOSE_FEATURE3_NATIVE_STRIKE)))
        return false;
    *strike = strikes != 0;
    if (runtimeObservers) {
        if (runtimeObservers & ~contributors) return false;
        for (uint32_t i = 0; s->resolverCount > i; i++)
            if (a.resolvers[i].extend) return false;
    }
    if (s->flags & COMPOSE_SCENE_MARGIN) {
        const ComposePackPlacement* p = &a.placements[a.chains[0]];
        const ComposePackTemplate* t = &a.templates[p->first];
        if (p->count != 1 || p->stay || t->panel != COMPOSE_PANEL_TOP || t->op != COMPOSE_OP_TRANSLATE ||
            t->flags != COMPOSE_TEMPLATE_ROWS || t->channel || t->flags2 || t->dyHinge || t->dyProbe != COMPOSE_PACK_NONE ||
            t->y0 || t->y0Lift || (a.planeDx && a.planeDx[p->first])) return false;
    }
    if (guard != COMPOSE_PACK_NONE && !guardOk(s, &a)) return false;
    if (used2 & COMPOSE_FEATURE2_SEAM_MIRROR) {
        for (uint32_t i = 0; i < s->resolverCount; ++i)
            if (a.resolvers[i].extend) return false;
    }
    if ((used2 << COMPOSE_FEATURES2_SHIFT) & ~h->flags) return false;
    if (used3 & ~features3) return false;
    return (used & ~h->features) == 0;
}

// The lingering rows' check and a copy's move (risercut: the stock law), at the file's end.
COMPOSE_COLD static int32_t riserSceneLaw(const ComposePackHeader* h, const ComposePackScene* s, const SceneArrays* a);
COMPOSE_COLD static void riserStep(ComposeLingerCopy* c, const ComposeInterval* interval);

// Check the scene's arrays before examining its lingering rows. Return -1 for an invalid scene, 0 for no law,
// or 1 for a law on an object chain. Report the independently validated strike capability as well.
COMPOSE_LINGER_ONCE static int32_t sceneLingerLaw(const ComposePackHeader* h, const ComposePackDir* d, const ComposePackScene* s,
                                                bool* strike) {
    if (!sceneOk(h, d, s, strike)) return -1;
    SceneArrays a;
    if (!sceneArrays(s, d->size, &a)) return -1;
    return riserSceneLaw(h, s, &a);
}

// How many of the draw rows have a site object of their own (a call some scene scopes).
COMPOSE_COLD static uint32_t scopedDraws(const ComposePackDraw* draw, uint32_t count) {
    uint32_t n = 0;
    for (uint32_t i = 0; count > i; i++) n += draw[i].site != draw[i].object;
    return n;
}

COMPOSE_ONCE bool Compose_packFault(const void* bytes, uint32_t size, ComposePackFault* out) {
    memset(out, 0, sizeof *out);
    out->dirRow = UINT32_MAX;
    const ComposePackHeader* h = (const ComposePackHeader*) bytes;
    if (bytes == NULL || ((uintptr_t) bytes & 7u) != 0 || size < COMPOSE_PACK_HEADER_BYTES || h->size != size ||
        h->magic != COMPOSE_PACK_MAGIC || h->schema != COMPOSE_PACK_WORD ||
        h->sceneCount > (size - COMPOSE_PACK_HEADER_BYTES) / sizeof(ComposePackDir))
        return false;
    const ComposePackDir* dir = ComposePack_directory(h);
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        const ComposePackDir* d = &dir[i];
        // (the bounds Compose_openPack checks before it reads a blob: a row past them is no scene to name)
        if (((d->size | d->offset) & 3u) || d->size < sizeof(ComposePackScene) ||
            d->offset > size || d->size > size - d->offset) continue;
        const ComposePackScene* scene = (const ComposePackScene*) ((const uint8_t*) bytes + d->offset);
        bool strike;
        if (sceneLingerLaw(h, d, scene, &strike) >= 0) continue;
        out->dirRow = i;
        out->room = d->room;
        out->group = d->group;
        out->stage = scene->stage;
        SceneArrays a;
        if (sceneArrays(scene, d->size, &a)) {
            uint32_t ramps = 0, named = 0;
            for (uint32_t k = 0; scene->probeCount > k; k++) ramps += a.probes[k].kind == COMPOSE_PROBE_RAMP;
            for (uint32_t k = 0; scene->templateCount > k; k++) {
                const ComposePackTemplate* t = &a.templates[k];
                if ((t->channel & COMPOSE_CHANNEL_MASK) == COMPOSE_CHANNEL_PROBE) named |= 1u << COMPOSE_CHANNEL_RAMP(t->channel);
                if ((t->flags2 & COMPOSE_TEMPLATE_REPEAT) &&
                    repeatReach(t, a.ext) + ROWS > COMPOSE_REPEAT_INDEX_MOST * (int32_t) COMPOSE_REPEAT_PERIOD(t->flags2))
                    out->repeatIndexFaults++;
                bool plane = a.ext != NULL && a.ext->groupPlacement != COMPOSE_PACK_NONE && a.ext->groupPlacement < scene->placementCount &&
                             k >= a.placements[a.ext->groupPlacement].first &&
                             k < (uint32_t) a.placements[a.ext->groupPlacement].first + a.placements[a.ext->groupPlacement].count;
                if (!(t->channel & COMPOSE_CHANNEL_GROUP) && !plane) continue;
                int32_t top = groupPieceTop(t);
                if (out->groupTop > top) out->groupTop = top;
            }
            for (uint32_t k = 0; ramps > k && COMPOSE_CHANNEL_RAMPS > k; k++) out->orphanRamps += !(named >> k & 1u);
        }
        return true;
    }
    return false;
}

COMPOSE_CAP_ONCE ComposeReason Compose_openPack(const void* bytes, uint32_t size, void* store, uint32_t storeSize,
                                                const ComposeDeclaration** out) {
    if (out != NULL) *out = NULL;
    if (bytes == NULL || size == 0) return COMPOSE_REFUSE_NO_PACK;
    if (out == NULL || store == NULL || storeSize < sizeof(ComposeDeclaration) || ((uintptr_t) store & (sizeof(void*) - 1u)) != 0)
        return COMPOSE_REFUSE_PACK_INVALID;
    const ComposePackHeader* h = (const ComposePackHeader*) bytes;
    if (((uintptr_t) bytes & 7u) != 0 || size < COMPOSE_PACK_HEADER_BYTES || h->magic != COMPOSE_PACK_MAGIC ||
        h->schema != COMPOSE_PACK_WORD ||
        h->size != size || (size & 3u) != 0 || (h->flags & ~(COMPOSE_PACK_FLAGS_KNOWN | COMPOSE_FEATURES2_MASK)) != 0)
        return COMPOSE_REFUSE_PACK_INVALID;
    if (h->checksum != packSum((const uint8_t*) bytes, size)) return COMPOSE_REFUSE_PACK_INVALID;
    if (h->objectCount > COMPOSE_MAX_OBJECTS || h->siteCount > COMPOSE_MAX_OBJECTS - h->objectCount || h->roomCount > COMPOSE_PACK_ANY ||
        h->sceneCount > (size - COMPOSE_PACK_HEADER_BYTES) / sizeof(ComposePackDir))
        return COMPOSE_REFUSE_PACK_INVALID;
    const ComposePackDir* dir = ComposePack_directory(h);
    uint32_t bodyAt = COMPOSE_PACK_HEADER_BYTES + h->sceneCount * (uint32_t) sizeof *dir;
    // The create rows: sorted, each pair once; a site object is past the data's objects and is one object's.
    if (h->createCount > (size - bodyAt) / sizeof(ComposePackCreate)) return COMPOSE_REFUSE_PACK_INVALID;
    const ComposePackCreate* create = (const ComposePackCreate*) ((const uint8_t*) bytes + bodyAt);
    bodyAt += h->createCount * (uint32_t) sizeof *create;
    // The draw rows (a pack with the bit): a count that is not 0, and the rows. Their site objects are the last.
    uint32_t draws = 0;
    const ComposePackDraw* draw = NULL;
    if (h->features & COMPOSE_FEATURE_DRAW_SITES) {
        if (size - bodyAt < 4u) return COMPOSE_REFUSE_PACK_INVALID;
        draws = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 4u;
        if (draws == 0 || draws > (size - bodyAt) / sizeof(ComposePackDraw)) return COMPOSE_REFUSE_PACK_INVALID;
        draw = (const ComposePackDraw*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += draws * (uint32_t) sizeof *draw;
    }
    // The extent rows (a pack with the bit): a count that is not 0, and the rows, one an object, ascending, each
    // number within the declared bound (compose_pack.py, EXTENT_MOST).
    if (h->features & COMPOSE_FEATURE_DRAWN_EXTENTS) {
        if (size - bodyAt < 4u) return COMPOSE_REFUSE_PACK_INVALID;
        uint32_t extents = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 4u;
        if (extents == 0 || extents > (size - bodyAt) / sizeof(ComposePackExtent)) return COMPOSE_REFUSE_PACK_INVALID;
        const ComposePackExtent* e = (const ComposePackExtent*) ((const uint8_t*) bytes + bodyAt);
        for (uint32_t i = 0; extents > i; i++) {
            if (e[i].object >= h->objectCount || (i > 0 && e[i - 1].object >= e[i].object)) return COMPOSE_REFUSE_PACK_INVALID;
            if (e[i].left > COMPOSE_EXTENT_MOST || e[i].right > COMPOSE_EXTENT_MOST || e[i].below > COMPOSE_EXTENT_MOST)
                return COMPOSE_REFUSE_PACK_INVALID;
        }
        bodyAt += extents * (uint32_t) sizeof *e;
    }
    // The hazard answers (a pack with the bit): a set count, the known objects (none past the objects, one at
    // least), a set a directory row (NONE for a row without a blob), and the sets (none past the known objects).
    if (h->features & COMPOSE_FEATURE_HAZARD_ANSWERS) {
        uint32_t objects = h->objectCount + h->siteCount, words = COMPOSE_HAZARD_WORDS(objects), known = 0;
        uint32_t index = (h->sceneCount + 1u) / 2u; // the setOf words, the pad included
        if (objects == 0 || size - bodyAt < 4u) return COMPOSE_REFUSE_PACK_INVALID;
        uint32_t sets = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 4u;
        if (sets == 0 || sets >= COMPOSE_HAZARD_NONE || words + index > (size - bodyAt) / 4u) return COMPOSE_REFUSE_PACK_INVALID;
        const uint32_t* bits = (const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        if ((objects & 31u) != 0 && (bits[words - 1u] >> (objects & 31u)) != 0) return COMPOSE_REFUSE_PACK_INVALID;
        for (uint32_t k = 0; words > k; k++) known += (uint32_t) __builtin_popcount(bits[k]);
        const uint16_t* setOf = (const uint16_t*) (bits + words);
        if (known == 0 || ((h->sceneCount & 1u) != 0 && setOf[h->sceneCount] != 0)) return COMPOSE_REFUSE_PACK_INVALID;
        for (uint32_t i = 0; h->sceneCount > i; i++) {
            if (setOf[i] != COMPOSE_HAZARD_NONE && (setOf[i] >= sets || dir[i].size == 0)) return COMPOSE_REFUSE_PACK_INVALID;
        }
        bodyAt += (words + index) * 4u;
        uint32_t rank = COMPOSE_HAZARD_WORDS(known);
        if (sets > (size - bodyAt) / 4u / rank) return COMPOSE_REFUSE_PACK_INVALID;
        const uint32_t* set = (const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        for (uint32_t i = 0; (known & 31u) != 0 && sets > i; i++) {
            if ((set[i * rank + rank - 1u] >> (known & 31u)) != 0) return COMPOSE_REFUSE_PACK_INVALID;
        }
        // Each distinct set once, in the order the rows first have it (compose_pack.h): a row's set is at most the
        // next new one, every set is some row's, none is empty or another's, and every known object is in one
        // (an equivalent table with a set twice is refused).
        uint32_t next = 0;
        for (uint32_t i = 0; h->sceneCount > i; i++) {
            if (setOf[i] == COMPOSE_HAZARD_NONE) continue;
            if (setOf[i] > next) return COMPOSE_REFUSE_PACK_INVALID;
            if (setOf[i] == next) next++;
        }
        if (next != sets) return COMPOSE_REFUSE_PACK_INVALID;
        for (uint32_t i = 0; sets > i; i++) {
            uint32_t any = 0;
            for (uint32_t k = 0; rank > k; k++) any |= set[i * rank + k];
            if (any == 0) return COMPOSE_REFUSE_PACK_INVALID;
            for (uint32_t j = 0; i > j; j++) {
                if (memcmp(&set[i * rank], &set[j * rank], rank * 4u) == 0) return COMPOSE_REFUSE_PACK_INVALID;
            }
        }
        for (uint32_t k = 0; rank > k; k++) {
            uint32_t all = 0, want = (k + 1u < rank || (known & 31u) == 0) ? ~0u : (1u << (known & 31u)) - 1u;
            for (uint32_t i = 0; sets > i; i++) all |= set[i * rank + k];
            if (all != want) return COMPOSE_REFUSE_PACK_INVALID;
        }
        bodyAt += sets * rank * 4u;
    }
    uint32_t opaqueCount = 0;
    const uint32_t* opaqueItems = NULL;
    if (h->flags & (COMPOSE_FEATURE2_OPAQUE_READ_TEXELS << COMPOSE_FEATURES2_SHIFT)) {
        if (!(h->flags & (COMPOSE_FEATURE2_RUNTIME_CONTRIBUTORS << COMPOSE_FEATURES2_SHIFT)) || size - bodyAt < 36u)
            return COMPOSE_REFUSE_PACK_INVALID;
        opaqueCount = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 36u;
        if (opaqueCount == 0 || opaqueCount > COMPOSE_PACK_OPAQUE_ITEM_MAX || opaqueCount > (size - bodyAt) / 4u)
            return COMPOSE_REFUSE_PACK_INVALID;
        opaqueItems = (const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        for (uint32_t i = 0; i < opaqueCount; i++) {
            if (opaqueItems[i] > 0xFFFFu || (i > 0 && opaqueItems[i - 1] >= opaqueItems[i])) return COMPOSE_REFUSE_PACK_INVALID;
        }
        bodyAt += opaqueCount * 4u;
    }
    // The generic entry's rooms (a pack with the bit): a bit a room, one at least, none past the rooms.
    const uint32_t* entryRooms = NULL;
    if (h->flags & (COMPOSE_FEATURE2_ENTRY_ROOMS << COMPOSE_FEATURES2_SHIFT)) {
        uint32_t words = COMPOSE_HAZARD_WORDS(h->roomCount), any = 0;
        if (h->roomCount == 0 || words > (size - bodyAt) / 4u) return COMPOSE_REFUSE_PACK_INVALID;
        entryRooms = (const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        for (uint32_t i = 0; words > i; i++) any |= entryRooms[i];
        if (any == 0 || ((h->roomCount & 31u) != 0 && (entryRooms[words - 1u] >> (h->roomCount & 31u)) != 0))
            return COMPOSE_REFUSE_PACK_INVALID;
        bodyAt += words * 4u;
    }
    // The create-at rows (a pack with the bit): a count that is not 0, and the rows (checked with the sites below).
    uint32_t ats = 0;
    const ComposePackCreateAt* createAt = NULL;
    if (h->flags & COMPOSE_PACK_CREATE_AT) {
        if (size - bodyAt < 4u) return COMPOSE_REFUSE_PACK_INVALID;
        ats = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 4u;
        if (ats == 0 || ats > (size - bodyAt) / sizeof(ComposePackCreateAt)) return COMPOSE_REFUSE_PACK_INVALID;
        createAt = (const ComposePackCreateAt*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += ats * (uint32_t) sizeof *createAt;
    }
    // The entrants' rows (a pack with the bit; compose_pack.h ComposePackEntry): ascending, none twice, each number
    // what its field allows. Each names a scene of the pack, and a probe of each of its stages (checked below).
    const uint32_t features3 = ComposePack_features3(h);
    const ComposePackEntry* entries = NULL;
    uint32_t entryCount = 0;
    if (features3 & COMPOSE_FEATURE3_ENTRY_PROJECT) {
        if (size - bodyAt < 4u) return COMPOSE_REFUSE_PACK_INVALID;
        entryCount = *(const uint32_t*) ((const uint8_t*) bytes + bodyAt);
        bodyAt += 4u;
        if (entryCount == 0 || entryCount > COMPOSE_ENTRY_ROWS_MOST || entryCount > (size - bodyAt) / sizeof(ComposePackEntry))
            return COMPOSE_REFUSE_PACK_INVALID;
        entries = (const ComposePackEntry*) ((const uint8_t*) bytes + bodyAt);
        for (uint32_t i = 0; entryCount > i; i++) {
            const ComposePackEntry* e = &entries[i];
            bool a3 = e->mode == COMPOSE_ENTRY_A3;
            if ((!a3 && e->mode != COMPOSE_ENTRY_A) || e->object >= h->objectCount || e->room >= h->roomCount ||
                e->exit > (a3 ? COMPOSE_ENTRY_EXIT_HALF : 0u) || e->steps < 2u || e->steps > 250u || e->reserved != 0 ||
                !(e->exitDy > -1024.0f && e->exitDy < 1024.0f) ||
                !(a3 ? e->ink > 0.0f && e->ink < 1024.0f && e->reach > -4096.0f && e->reach < 4096.0f : e->ink == 0.0f && e->reach == 0.0f))
                return COMPOSE_REFUSE_PACK_INVALID;
            if (i > 0) {
                const ComposePackEntry* p = &entries[i - 1];
                uint64_t was = (uint64_t) p->room << 32 | (uint64_t) p->group << 16 | p->object;
                if (was >= ((uint64_t) e->room << 32 | (uint64_t) e->group << 16 | e->object)) return COMPOSE_REFUSE_PACK_INVALID;
            }
        }
        bodyAt += entryCount * (uint32_t) sizeof *entries;
    }
    // The rows of a call some scene scopes have a site object each; a row whose site is its object is a call the
    // object's draws can come from that no scene scopes. Draw rows are a closed set or there are none: the two bits
    // go together (a pack with rows that are not every call would give a call it does not list the object's chain).
    if (((h->features & COMPOSE_FEATURE_DRAW_SITES) != 0) != ((h->features & COMPOSE_FEATURE_SITE_SET) != 0)) return COMPOSE_REFUSE_PACK_INVALID;
    uint32_t scoped = scopedDraws(draw, draws);
    if (scoped > h->siteCount || ats > h->siteCount - scoped) return COMPOSE_REFUSE_PACK_INVALID;
    uint32_t createSites = h->siteCount - scoped - ats;
    if ((h->createCount == 0) != (createSites == 0)) return COMPOSE_REFUSE_PACK_INVALID;
    uint32_t sites = 0; // the site objects the rows name
    for (uint32_t i = 0; h->createCount > i; i++) {
        const ComposePackCreate* k = &create[i];
        if (k->object >= h->objectCount || k->creator >= h->objectCount || k->site < h->objectCount ||
            k->site - h->objectCount >= createSites || k->reserved != 0)
            return COMPOSE_REFUSE_PACK_INVALID;
        if (i > 0 && (k[-1].object > k->object || (k[-1].object == k->object && k[-1].creator >= k->creator))) return COMPOSE_REFUSE_PACK_INVALID;
        bool named = false;
        for (uint32_t j = 0; i > j; j++) {
            if (create[j].site != k->site) continue;
            if (create[j].object != k->object) return COMPOSE_REFUSE_PACK_INVALID;
            named = true;
        }
        if (!named) sites++;
    }
    // Every site object of the header's count is some row's: a count over the rows' would have a scene's memory
    // counted for objects nothing can be.
    if (sites != createSites) return COMPOSE_REFUSE_PACK_INVALID;
    // The draw rows: sorted, each call once; a scoped row's site object is its own, and its object has no create row
    // (one index kept with an instance cannot say both who created it and which call draws). No row's code is the
    // word a caller passes for a draw no code leads to.
    for (uint32_t i = 0, next = h->objectCount + createSites + ats; draws > i; i++) {
        const ComposePackDraw* k = &draw[i];
        if (k->object >= h->objectCount || (k->at & 3u) != 0 || k->code == COMPOSE_CODE_NONE) return COMPOSE_REFUSE_PACK_INVALID;
        if (k->site != k->object && k->site != next++) return COMPOSE_REFUSE_PACK_INVALID;
        if (i > 0 && (k[-1].object > k->object ||
                      (k[-1].object == k->object && (k[-1].code > k->code || (k[-1].code == k->code && k[-1].at >= k->at)))))
            return COMPOSE_REFUSE_PACK_INVALID;
        for (uint32_t j = 0; h->createCount > j; j++) {
            if (create[j].object == k->object) return COMPOSE_REFUSE_PACK_INVALID;
        }
    }
    // The create-at rows: sorted, each call once, a call's address after an instruction; each row's site object its
    // own, after the create rows' and before the draw rows' scoped ones (which stay the last); no object of a draw row
    // (one index kept with an instance).
    for (uint32_t i = 0, next = h->objectCount + createSites; ats > i; i++) {
        const ComposePackCreateAt* k = &createAt[i];
        if (k->object >= h->objectCount || (k->at & 3u) != 0 || k->at == 0 || k->code == COMPOSE_CODE_NONE ||
            k->site != next++ || (k->flags & ~COMPOSE_CREATE_AT_CAPTION) != 0 || k->reserved != 0)
            return COMPOSE_REFUSE_PACK_INVALID;
        // (object, code, at) strictly ascending: each call once
        if (i > 0 && !(k->object > k[-1].object ||
                       (k->object == k[-1].object && (k->code > k[-1].code || (k->code == k[-1].code && k->at > k[-1].at)))))
            return COMPOSE_REFUSE_PACK_INVALID;
        for (uint32_t j = 0; draws > j; j++) {
            if (draw[j].object == k->object) return COMPOSE_REFUSE_PACK_INVALID;
        }
    }
    // The blobs follow the create rows one after another, in the directory's order, to the file's end: the directory,
    // the create rows and the blobs are the whole file. (A directory count that lost rows leaves bytes no row names.)
    // The stylus's rule is the room's (layout revision 16): every key of a room, a row with no blob included, has the
    // form or none does, and a room that has it has one stage a key (a stage's end would hand a whole frame to a
    // scene the stylus does not place; the builder refuses both).
    // The generic entry's rows are (any room, ENTRY) and (any room, ENTRY_BELOW), one stage each; the rooms' words are
    // there exactly when one has a blob (a row the rooms are missing for would answer every room). ENTRY_BELOW's blob
    // goes with its own bit, and every template of it is on the bottom panel (the game's, below: the top is the port's).
    uint32_t stage = 0, blobAt = bodyAt, roomWhole = 0;
    bool entryBlob = false, belowBlob = false, lawBlob = false;
    uint32_t firstEntry = 0, nextEntry = 0;
    const ComposePackScene* strikeScene = NULL;
    for (uint32_t i = 0; h->sceneCount > i; i++) {
        const ComposePackDir* d = &dir[i];
        if (d->room != COMPOSE_PACK_ANY && d->room >= h->roomCount) return COMPOSE_REFUSE_PACK_INVALID;
        bool below = d->group == COMPOSE_PACK_ENTRY_BELOW;
        if (d->group == COMPOSE_PACK_ENTRY || below) {
            if (d->room != COMPOSE_PACK_ANY || (i > 0 && dir[i - 1].room == d->room && dir[i - 1].group == d->group))
                return COMPOSE_REFUSE_PACK_INVALID;
            entryBlob |= d->size != 0;
            if (below) belowBlob = d->size != 0;
        }
        uint32_t whole = d->size >= sizeof(ComposePackScene) && d->size <= size && d->offset <= size - d->size &&
                         (((const uint8_t*) bytes)[d->offset + offsetof(ComposePackScene, flags)] & COMPOSE_SCENE_TOUCH_WHOLE) ? 1u : 0u;
        if (i > 0 && dir[i - 1].room == d->room) {
            if (whole != roomWhole || (whole && dir[i - 1].group == d->group)) return COMPOSE_REFUSE_PACK_INVALID;
        } else {
            roomWhole = whole;
        }
        // Rows ascend by (room, group); a room and group's stages are rows in a run, each a blob, in stage order.
        if (i > 0 && dir[i - 1].room == d->room && dir[i - 1].group == d->group) {
            if (d->size == 0 || dir[i - 1].size == 0) return COMPOSE_REFUSE_PACK_INVALID;
            stage++;
        } else {
            if (i > 0 && (dir[i - 1].room > d->room || (dir[i - 1].room == d->room && dir[i - 1].group > d->group)))
                return COMPOSE_REFUSE_PACK_INVALID;
            stage = 0;
        }
        if (d->size == 0) {
            if (d->offset != 0) return COMPOSE_REFUSE_PACK_INVALID;
            continue;
        }
        if ((d->size & 3u) != 0 || d->offset != blobAt || d->size > size - blobAt) return COMPOSE_REFUSE_PACK_INVALID;
        blobAt += d->size;
        const ComposePackScene* scene = (const ComposePackScene*) ((const uint8_t*) bytes + d->offset);
        bool strike;
        int32_t law = sceneLingerLaw(h, d, scene, &strike);
        if (law < 0 || scene->stage != stage) return COMPOSE_REFUSE_PACK_INVALID;
        // Both tables ascend by (room, group). Consume a run once, checking its slots in every stage. A key
        // with no body never advances nextEntry, so the final count also rejects orphan and empty scenes.
        if (stage == 0) firstEntry = nextEntry;
        nextEntry = firstEntry;
        while (nextEntry < entryCount && entries[nextEntry].room == d->room && entries[nextEntry].group == d->group) {
            if (entries[nextEntry].scope >= scene->probeCount) return COMPOSE_REFUSE_PACK_INVALID;
            nextEntry++;
        }
        lawBlob |= law != 0;
        if (strike) {
            if (strikeScene != NULL) return COMPOSE_REFUSE_PACK_INVALID;
            strikeScene = scene;
        }
        if (below) { // (sceneOk has every template's panel one of the two, EACH or GAME)
            SceneArrays a;
            sceneArrays(scene, d->size, &a);
            for (uint32_t k = 0; scene->templateCount > k; k++)
                if (a.templates[k].panel == COMPOSE_PANEL_TOP) return COMPOSE_REFUSE_PACK_INVALID;
        }
    }
    if (blobAt != size || nextEntry != entryCount || entryBlob != (entryRooms != NULL) ||
        belowBlob != ((h->flags & (COMPOSE_FEATURE2_ENTRY_BELOW << COMPOSE_FEATURES2_SHIFT)) != 0) ||
        lawBlob != ((h->flags & (COMPOSE_FEATURE2_LINGER_LAW << COMPOSE_FEATURES2_SHIFT)) != 0) ||
        (strikeScene != NULL) != ((features3 & COMPOSE_FEATURE3_NATIVE_STRIKE) != 0))
        return COMPOSE_REFUSE_PACK_INVALID;
    // Unsupported capabilities are distinct from damage only after the entire known layout has been checked.
    if (h->features & ~COMPOSE_FEATURES_KNOWN) return COMPOSE_REFUSE_PACK_FEATURE;
    if (h->flags & COMPOSE_FEATURES2_MASK & ~(COMPOSE_FEATURES2_KNOWN << COMPOSE_FEATURES2_SHIFT)) return COMPOSE_REFUSE_PACK_FEATURE;
    if (features3 & ~COMPOSE_FEATURES3_KNOWN) return COMPOSE_REFUSE_PACK_FEATURE;
    ComposeDeclaration* decl = (ComposeDeclaration*) store;
    decl->bytes = (const uint8_t*) bytes;
    decl->size = size;
    decl->opaqueCount = opaqueCount;
    decl->opaqueItems = opaqueItems;
    decl->entryRooms = entryRooms;
    decl->createAt = createAt;
    decl->createAtCount = ats;
    decl->entries = entries;
    decl->entryCount = entryCount;
    decl->strike = strikeScene;
    *out = decl;
    return COMPOSE_OK;
}

COMPOSE_COLD uint32_t Compose_opaqueReadItems(const ComposeDeclaration* declaration, const char* dataDigest, const uint32_t** items) {
    *items = NULL;
    if (declaration == NULL || declaration->opaqueCount == 0 || dataDigest == NULL || strlen(dataDigest) != 64) return 0;
    const uint8_t* sha = (const uint8_t*) declaration->opaqueItems - 32;
    const char* hex = "0123456789abcdef";
    for (uint32_t i = 0; i < 32; i++)
        if (dataDigest[2u * i] != hex[sha[i] >> 4] || dataDigest[2u * i + 1u] != hex[sha[i] & 15u]) return 0;
    *items = declaration->opaqueItems;
    return declaration->opaqueCount;
}

static const ComposePackCreate* createRows(const ComposePackHeader* h) {
    return (const ComposePackCreate*) (ComposePack_directory(h) + h->sceneCount);
}

COMPOSE_COLD uint32_t Compose_siteObject(const ComposeDeclaration* declaration, uint32_t object, uint32_t creator) {
    if (declaration == NULL) return object;
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    const ComposePackCreate* create = createRows(h);
    uint32_t lo = 0, hi = h->createCount;
    if (object > 0xFFFFu || creator > 0xFFFFu) return object;
    uint32_t want = object << 16 | creator;
    while (hi > lo) {
        uint32_t mid = (lo + hi) / 2u;
        uint32_t at = (uint32_t) create[mid].object << 16 | create[mid].creator;
        if (at == want) return create[mid].site;
        if (at < want) lo = mid + 1u;
        else hi = mid;
    }
    return object;
}

COMPOSE_CAP uint32_t Compose_siteObjectAt(const ComposeDeclaration* declaration, uint32_t object, uint32_t creator, uint32_t code,
                                           uint32_t at) {
    if (declaration == NULL) return object;
    for (uint32_t i = 0; code != COMPOSE_CODE_NONE && declaration->createAtCount > i; i++) {
        const ComposePackCreateAt* k = &declaration->createAt[i];
        if (k->object == object && k->code == code && k->at == at) return k->site;
    }
    return Compose_siteObject(declaration, object, creator);
}

_Static_assert(COMPOSE_CREATE_CAPTION == COMPOSE_CREATE_AT_CAPTION, "compose.h's caption flag is the pack's");
COMPOSE_CAP bool Compose_createAtRow(const ComposeDeclaration* declaration, uint32_t index, ComposeCreateAt* out) {
    if (declaration == NULL || out == NULL || index >= declaration->createAtCount) return false;
    const ComposePackCreateAt* k = &declaration->createAt[index];
    *out = (ComposeCreateAt) {.code = k->code, .at = k->at, .object = k->object, .site = k->site, .flags = k->flags};
    return true;
}

COMPOSE_CAP bool Compose_createAtObject(const ComposeDeclaration* declaration, uint32_t object) {
    for (uint32_t i = 0; declaration != NULL && declaration->createAtCount > i; i++)
        if (declaration->createAt[i].object == object) return true;
    return false;
}

// The draw rows of a pack the check took: after the create rows, a count and the rows.
static const ComposePackDraw* drawRows(const ComposePackHeader* h, uint32_t* count) {
    const uint8_t* at = (const uint8_t*) (createRows(h) + h->createCount);
    *count = (h->features & COMPOSE_FEATURE_DRAW_SITES) ? *(const uint32_t*) at : 0u;
    return (const ComposePackDraw*) (at + 4);
}

// The extent rows: after the draw rows (and their count) where the pack has them. A pack without the bit has none:
// NULL and a count of 0 (no pointer past the rows the pack has).
COMPOSE_COLD static const ComposePackExtent* extentRows(const ComposePackHeader* h, uint32_t* count) {
    *count = 0u;
    if (!(h->features & COMPOSE_FEATURE_DRAWN_EXTENTS)) return NULL;
    uint32_t draws;
    const ComposePackDraw* draw = drawRows(h, &draws);
    const uint8_t* at = (h->features & COMPOSE_FEATURE_DRAW_SITES) ? (const uint8_t*) (draw + draws)
                                                                     : (const uint8_t*) (createRows(h) + h->createCount);
    *count = *(const uint32_t*) at;
    return (const ComposePackExtent*) (at + 4);
}

// The hazard answers of directory row `row` (a pack the check took): after the extent rows, or where they would be.
// The row's set, and *known the pack's known objects; NULL in a pack without the bit and for a row whose set is NONE.
COMPOSE_COLD static const uint32_t* hazardAnswers(const ComposePackHeader* h, uint32_t row, const uint32_t** known) {
    *known = NULL;
    if (!(h->features & COMPOSE_FEATURE_HAZARD_ANSWERS)) return NULL;
    uint32_t n;
    const ComposePackExtent* e = extentRows(h, &n);
    const uint8_t* at;
    if (e != NULL) {
        at = (const uint8_t*) (e + n);
    } else {
        const ComposePackDraw* draw = drawRows(h, &n);
        at = (h->features & COMPOSE_FEATURE_DRAW_SITES) ? (const uint8_t*) (draw + n) : (const uint8_t*) (createRows(h) + h->createCount);
    }
    uint32_t words = COMPOSE_HAZARD_WORDS(h->objectCount + h->siteCount), count = 0;
    const uint32_t* bits = (const uint32_t*) (at + 4);
    const uint16_t* setOf = (const uint16_t*) (bits + words);
    if (setOf[row] == COMPOSE_HAZARD_NONE) return NULL;
    for (uint32_t k = 0; words > k; k++) count += (uint32_t) __builtin_popcount(bits[k]);
    *known = bits;
    return bits + words + (h->sceneCount + 1u) / 2u + setOf[row] * COMPOSE_HAZARD_WORDS(count);
}

COMPOSE_COLD bool Compose_drawnExtentRow(const ComposeDeclaration* declaration, uint32_t index, ComposeDrawnExtent* out) {
    if (declaration == NULL || out == NULL) return false;
    uint32_t count;
    const ComposePackExtent* e = extentRows((const ComposePackHeader*) declaration->bytes, &count);
    if (index >= count) return false;
    out->object = e[index].object;
    out->left = e[index].left;
    out->right = e[index].right;
    out->below = e[index].below;
    out->reserved = 0;
    return true;
}

COMPOSE_COLD bool Compose_drawnExtent(const ComposeDeclaration* declaration, uint32_t object, ComposeDrawnExtent* out) {
    if (declaration == NULL || out == NULL) return false;
    uint32_t lo = 0, hi;
    const ComposePackExtent* e = extentRows((const ComposePackHeader*) declaration->bytes, &hi);
    while (hi > lo) {
        uint32_t mid = lo + (hi - lo) / 2u;
        if (e[mid].object == object) return Compose_drawnExtentRow(declaration, mid, out);
        if (e[mid].object < object) lo = mid + 1u;
        else hi = mid;
    }
    return false;
}

COMPOSE_COLD uint32_t Compose_drawSite(const ComposeDeclaration* declaration, uint32_t object, uint32_t code, uint32_t at) {
    if (declaration == NULL) return object;
    uint32_t lo = 0, hi;
    const ComposePackDraw* draw = drawRows((const ComposePackHeader*) declaration->bytes, &hi);
    while (hi > lo) {
        uint32_t mid = (lo + hi) / 2u;
        const ComposePackDraw* k = &draw[mid];
        if (k->object == object && k->code == code && k->at == at) return k->site;
        if (k->object < object || (k->object == object && (k->code < code || (k->code == code && k->at < at)))) lo = mid + 1u;
        else hi = mid;
    }
    // No row. `lo` is where one would be, among the object's rows if it has any: an object with rows has every
    // call that can draw it there, so this call (or this origin: a draw no code leads to) is none of its draws.
    uint32_t count;
    (void) drawRows((const ComposePackHeader*) declaration->bytes, &count);
    if ((count > lo && draw[lo].object == object) || (lo > 0 && draw[lo - 1u].object == object)) return COMPOSE_SITE_UNKNOWN;
    return object;
}

COMPOSE_COLD uint32_t Compose_drawSiteEntry(const ComposeDeclaration* declaration, uint32_t object, uint32_t code) {
    if (declaration == NULL) return object;
    uint32_t count, lo = 0, hi;
    const ComposePackDraw* draw = drawRows((const ComposePackHeader*) declaration->bytes, &count);
    for (hi = count; hi > lo;) {
        uint32_t mid = (lo + hi) / 2u;
        if (draw[mid].object < object || (draw[mid].object == object && draw[mid].code < code)) lo = mid + 1u;
        else hi = mid;
    }
    // `lo` is the object's first row of this entry, or where it would be. Any call of the entry may be the one that
    // drew: the answer is the object only when every one of them answers that.
    uint32_t at = lo;
    for (; count > at && draw[at].object == object && draw[at].code == code; at++) {
        if (draw[at].site != object) return COMPOSE_SITE_UNKNOWN;
    }
    if (at > lo) return object;
    // No row of this entry: for an object with rows, no call of the entry draws it.
    if ((lo > 0 && draw[lo - 1u].object == object) || (count > lo && draw[lo].object == object)) return COMPOSE_SITE_UNKNOWN;
    return object;
}

COMPOSE_COLD bool Compose_drawSiteRow(const ComposeDeclaration* declaration, uint32_t index, ComposeDrawSite* out) {
    if (declaration == NULL || out == NULL) return false;
    uint32_t count;
    const ComposePackDraw* draw = drawRows((const ComposePackHeader*) declaration->bytes, &count);
    if (index >= count) return false;
    out->code = draw[index].code;
    out->at = draw[index].at;
    out->object = draw[index].object;
    out->site = draw[index].site;
    return true;
}

// ===[ Admission ]===

static bool rectInside(const ComposeRect* r, int32_t w, int32_t h) {
    return 0 <= r->x0 && r->x0 < r->x1 && r->x1 <= w && 0 <= r->y0 && r->y0 < r->y1 && r->y1 <= h;
}

COMPOSE_COLD static bool portInRows(const ComposeSettings* settings, uint32_t panel, int32_t y0, int32_t y1) {
    for (uint32_t k = 0; settings->portCount[panel] > k && COMPOSE_MAX_PORT > k; k++) {
        const ComposeRect* r = &settings->port[panel][k];
        if (r->x0 < r->x1 && r->y0 < r->y1 && r->y0 < y1 && r->y1 > y0) return true;
    }
    return false;
}

// The first reader of the scene that a port rectangle of `settings` spoils: an observer's index (its rows on its
// map's panel hold port pixels, through its own plane or the one it reads through while its probe holds),
// COMPOSE_OBSERVER_UNDECLARED (readers are not bounded and the one panel that holds the PC image has a port
// rectangle), or -1 for none. `composed`: the split's maps; else the identity on the game's panel.
COMPOSE_COLD static int32_t portSpoils(const ComposePackScene* s, const ComposePackTemplate* templates, const ComposePackPlacement* placements,
                                       const ComposePackObserver* observers, const ComposePackObserverWhen* whens,
                                       const ComposeSettings* settings, bool composed, bool bounded, uint8_t gamePanel) {
    for (uint32_t i = 0; s->observerCount > i; i++) {
        for (uint32_t k = 0; ((observers[i].flags & COMPOSE_OBSERVER_WHEN) ? 2u : 1u) > k; k++) {
            const ComposePackTemplate* t = &templates[k ? whens[i].template : observers[i].template];
            int32_t dy = composed ? t->dy0 + t->dyLift * s->lift : 0;
            if (portInRows(settings, composed ? t->panel : gamePanel, observers[i].row0 + dy, observers[i].row1 + dy)) return (int32_t) i;
        }
    }
    if (!bounded) {
        uint8_t panel = composed ? templates[placements[s->defaultPlacement].first].panel : COMPOSE_TEMPLATE_GAME;
        if (portInRows(settings, COMPOSE_PANELS > panel ? panel : gamePanel, 0, ROWS)) return (int32_t) COMPOSE_OBSERVER_UNDECLARED;
    }
    return -1;
}

// The directory row that answers a room, a group and a stage, or NULL. The rows of one room and group are its
// stages, in the file's order. *next: there is a stage after it. A key of group COMPOSE_PACK_ENTRY is answered by the
// generic entry's row (any room, ENTRY), whatever its room: whether the room is one of the row's is the admission's
// question (entryRoom).
COMPOSE_ONCE static const ComposePackDir* sceneRow(const ComposePackHeader* h, const ComposeIntervalKey* key, bool* next) {
    const ComposePackDir* dir = ComposePack_directory(h);
    const ComposePackDir* found = NULL;
    *next = false;
    // room and group as uint16_t: -1 is "any"; one past 65534 has no scene (as CtrLayout_scene).
    if ((uint32_t) key->room + 1u > COMPOSE_PACK_ANY || (uint32_t) key->group + 1u > COMPOSE_PACK_ANY) return NULL;
    bool generic = key->group == (int32_t) COMPOSE_PACK_ENTRY || key->group == (int32_t) COMPOSE_PACK_ENTRY_BELOW;
    uint16_t room = generic ? (uint16_t) COMPOSE_PACK_ANY : (uint16_t) key->room;
    for (uint32_t i = 0, stage = 0; h->sceneCount > i; i++) {
        if (dir[i].room == room && dir[i].group == (uint16_t) key->group) {
            if (stage == key->stage) found = &dir[i];
            if (stage == key->stage + 1u) *next = true;
            stage++;
        }
    }
    return found;
}

// Whether the generic entry's row may answer `room`: the pack lists it (COMPOSE_FEATURE2_ENTRY_ROOMS).
COMPOSE_ONCE static bool entryRoom(const ComposeDeclaration* declaration, int32_t room) {
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    return declaration->entryRooms != NULL && room >= 0 && (uint32_t) room < h->roomCount &&
           ((declaration->entryRooms[(uint32_t) room >> 5] >> ((uint32_t) room & 31u)) & 1u) != 0;
}

COMPOSE_SHARED bool packKeyOk(const ComposePackHeader* h, const ComposeIntervalKey* key) {
    return h->dataSize == key->dataSize && h->gameId == key->gameId && h->timestamp == key->timestamp;
}

// The key an encounter's entry asks with. With the game on the bottom panel
// (settings->gamePanel): always (room, COMPOSE_PACK_ENTRY_BELOW), the one picture made for it (the exact rows are
// game-on-top pictures; a pack without that row refuses the key NO_SCENE, never another picture). Else its own when
// the pack has a row for it (the exact (room, group) row shadows the generic one), then (room, COMPOSE_PACK_ENTRY)
// when the pack has the generic row.
COMPOSE_ONCE void Compose_entryKey(const ComposeDeclaration* declaration, const ComposeSettings* settings, ComposeIntervalKey* key) {
    if (declaration == NULL || key->group < 0) return;
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    if (!packKeyOk(h, key)) return;
    if (settings->gamePanel == COMPOSE_PANEL_BOTTOM) {
        key->group = (int32_t) COMPOSE_PACK_ENTRY_BELOW;
        return;
    }
    bool next;
    if (declaration->entryRooms == NULL || sceneRow(h, key, &next) != NULL) return;
    key->group = (int32_t) COMPOSE_PACK_ENTRY;
}

COMPOSE_ONCE uint32_t Compose_scenePlay(const ComposeDeclaration* declaration, const ComposeIntervalKey* key) {
    if (declaration == NULL) return 0;
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    bool next;
    const ComposePackDir* found = packKeyOk(h, key) ? sceneRow(h, key, &next) : NULL;
    if (found == NULL || found->size == 0) return 0;
    return ((const ComposePackScene*) (declaration->bytes + found->offset))->play;
}

COMPOSE_ONCE static uint8_t guardSlot(const ComposePackScene* s, const ComposePackProbe* probes) {
    for (uint32_t i = 0; i < s->probeCount; ++i)
        if (probes[i].sample & COMPOSE_PACK_PROBE_COMPOSE_WHILE) return (uint8_t) i;
    return COMPOSE_PACK_NONE;
}

COMPOSE_ONCE bool Compose_sceneGuarded(const ComposeDeclaration* declaration, const ComposeIntervalKey* key) {
    if (declaration == NULL) return false;
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    if (!(h->flags & (COMPOSE_FEATURE2_COMPOSE_WHILE << COMPOSE_FEATURES2_SHIFT)) || !packKeyOk(h, key)) return false;
    bool next;
    const ComposePackDir* found = sceneRow(h, key, &next);
    if (found == NULL || found->size == 0) return false;
    const ComposePackScene* s = (const ComposePackScene*) (declaration->bytes + found->offset);
    return guardSlot(s, (const ComposePackProbe*) (s + 1)) != COMPOSE_PACK_NONE;
}

static void refuse(ComposeAdmission* out, ComposeReason reason, uint32_t detail) {
    out->route = COMPOSE_ROUTE_EXISTING;
    out->reason = reason;
    out->detail = detail;
    out->interval = NULL;
}

COMPOSE_ONCE void Compose_admitInterval(const ComposeDeclaration* declaration, const ComposeIntervalKey* key,
                                        const ComposeCapabilities* capabilities, const ComposeSettings* settings,
                                        const ComposeSourcePlan* sourcePlan, const ComposeLoans* loans, const ComposeMemory* memory,
                                        ComposeAdmission* out) {
    memset(out, 0, sizeof *out);
    out->sceneRoom = out->sceneGroup = COMPOSE_PACK_ANY;
    if (declaration == NULL) {
        refuse(out, COMPOSE_REFUSE_NO_PACK, 0);
        return;
    }
    const ComposePackHeader* h = (const ComposePackHeader*) declaration->bytes;
    if (!packKeyOk(h, key)) {
        refuse(out, COMPOSE_REFUSE_PACK_KEY, 0);
        return;
    }
    // A pack made from a made-up names file is a test's: a caller that did not ask for one never gets a scene of it.
    if ((h->flags & COMPOSE_PACK_FIXTURE) && sourcePlan->fixtures != 1) {
        refuse(out, COMPOSE_REFUSE_PACK_FIXTURE, 0);
        return;
    }
    const ComposeCapabilities* c = capabilities;
    if (c->eyes != 1 || c->unsupported != 0 || c->hingeRows > COMPOSE_REPEAT_HINGE_MOST || c->panelW[COMPOSE_PANEL_TOP] != 400 ||
        c->panelW[COMPOSE_PANEL_BOTTOM] != 320 || c->panelH[COMPOSE_PANEL_TOP] != ROWS || c->panelH[COMPOSE_PANEL_BOTTOM] != ROWS ||
        !rectInside(&c->game[COMPOSE_PANEL_TOP], 400, ROWS) || !rectInside(&c->game[COMPOSE_PANEL_BOTTOM], 320, ROWS) ||
        c->game[COMPOSE_PANEL_TOP].x1 - c->game[COMPOSE_PANEL_TOP].x0 != 320 ||
        c->game[COMPOSE_PANEL_BOTTOM].x1 - c->game[COMPOSE_PANEL_BOTTOM].x0 != 320 ||
        c->game[COMPOSE_PANEL_TOP].y1 - c->game[COMPOSE_PANEL_TOP].y0 != ROWS ||
        c->game[COMPOSE_PANEL_BOTTOM].y1 - c->game[COMPOSE_PANEL_BOTTOM].y0 != ROWS) {
        refuse(out, COMPOSE_REFUSE_DISPLAY, 0);
        return;
    }
    bool nextStage;
    const ComposePackDir* found = sceneRow(h, key, &nextStage);
    if (found == NULL) {
        refuse(out, COMPOSE_REFUSE_NO_SCENE, 0);
        return;
    }
    out->sceneRoom = found->room;
    out->sceneGroup = found->group;
    if (found->size == 0) {
        refuse(out, COMPOSE_REFUSE_NOT_DECLARED, 0);
        return;
    }
    // The generic entry in a room the builder did not bound: its scan of that room found a read of the image (or the
    // data's code makes no battle controller there), so nothing says the room's readers see PC's pixels.
    bool gameOnly = found->group == COMPOSE_PACK_ENTRY_BELOW;
    if ((found->group == COMPOSE_PACK_ENTRY || gameOnly) && !entryRoom(declaration, key->room)) {
        refuse(out, COMPOSE_REFUSE_SOURCE, 3);
        return;
    }
    const ComposePackScene* s = (const ComposePackScene*) (declaration->bytes + found->offset);
    SceneArrays a;
    sceneArrays(s, found->size, &a);
    if (s->mode != 0) {
        refuse(out, COMPOSE_REFUSE_MODE, s->mode);
        return;
    }
    if (settings->layout > COMPOSE_LAYOUT_SPLIT_A || settings->gamePanel >= COMPOSE_PANELS || settings->touch > 1 ||
        (gameOnly && settings->gamePanel != COMPOSE_PANEL_BOTTOM) ||
        (settings->reserved[0] | settings->reserved[1] | settings->reserved[2]) != 0 ||
        settings->portCount[COMPOSE_PANEL_TOP] > COMPOSE_MAX_PORT || settings->portCount[COMPOSE_PANEL_BOTTOM] > COMPOSE_MAX_PORT) {
        refuse(out, COMPOSE_REFUSE_LAYOUT, settings->layout);
        return;
    }
    uint8_t route = COMPOSE_ROUTE_COMPOSED;
    ComposeReason reason = COMPOSE_OK;
    if (settings->layout == COMPOSE_LAYOUT_ORIGINAL) {
        route = COMPOSE_ROUTE_ORIGINAL, reason = COMPOSE_ORIGINAL_SETTING;
    } else if (!(s->flags & COMPOSE_SCENE_SPLIT)) {
        route = COMPOSE_ROUTE_ORIGINAL, reason = COMPOSE_ORIGINAL_SCENE;
    }
    // The stylus's whole place: with no `while`, every frame of the interval (before SETTING and SCENE); with one,
    // the frames where it holds, on the route the scene has without the stylus.
    uint8_t panel = settings->gamePanel, watch = COMPOSE_PACK_NONE;
    uint8_t slot = guardSlot(s, a.probes);
    bool conditional = slot != COMPOSE_PACK_NONE;
    uint8_t guard = route == COMPOSE_ROUTE_COMPOSED ? slot : COMPOSE_PACK_NONE;
    bool wholePossible = settings->touch != 0 && (s->flags & COMPOSE_SCENE_TOUCH_WHOLE) &&
                         (!conditional || guard != COMPOSE_PACK_NONE);
    if (wholePossible) {
        watch = a.ext != NULL ? a.ext->touchWhile : COMPOSE_PACK_NONE;
        if (watch == COMPOSE_PACK_NONE && !conditional)
            route = COMPOSE_ROUTE_ORIGINAL, reason = COMPOSE_ORIGINAL_TOUCH, panel = COMPOSE_PANEL_BOTTOM;
    }
    // A block that is there for the `while` alone is no block to the interval: the scene steps as one without it,
    // stylus on or off (the slot is `watch`'s).
    if (a.ext != NULL && a.ext->whileOnly) a.ext = NULL, a.phases = NULL, a.nodes = NULL, a.rules = NULL, a.holds = NULL, a.numbers = NULL, a.tests = NULL;
    uint64_t named = 0, ends = 0, endNamed = 0, presents = 0, worked = 0, gated = 0, latches = 0;
    for (uint32_t i = 0; s->probeCount > i; i++) {
        uint8_t kind = a.probes[i].kind, sample = a.probes[i].sample;
        bool own = kind == COMPOSE_PROBE_NAMED || kind == COMPOSE_PROBE_COUNT; // the port's: always there
        if (sample & COMPOSE_SAMPLE_END) ends |= BIT64(i);
        if (own) *((sample & COMPOSE_SAMPLE_END) ? &endNamed : &named) |= BIT64(i);
        if (sample & COMPOSE_SAMPLE_PRESENTATION) presents |= BIT64(i);
        if (kind == COMPOSE_PROBE_PRESS && a.probes[i].speedProbe != 0) gated |= BIT64(i);
        if (kind == COMPOSE_PROBE_LATCHED) latches |= BIT64(i);
        if (kind == COMPOSE_PROBE_GLATCH || kind == COMPOSE_PROBE_SET || kind == COMPOSE_PROBE_COND || kind == COMPOSE_PROBE_ROWS ||
            kind == COMPOSE_PROBE_RAMP)
            worked |= BIT64(i);
    }
    // A composed interval owns both panels, but for the game panel's own form (ENTRY_BELOW): the other is the port's.
    uint8_t need = route == COMPOSE_ROUTE_COMPOSED && !gameOnly ? 3u : (uint8_t) (1u << panel);
    if (watch != COMPOSE_PACK_NONE) need |= (uint8_t) (1u << COMPOSE_PANEL_BOTTOM);
    if (loans->lent & need) { // ORIGINAL too: the game's own panel must be the game's
        refuse(out, COMPOSE_REFUSE_LOAN, loans->lent & need);
        return;
    }
    // Reads are bounded to the declared observers only on both words: the caller's, and the builder's that the
    // scene's own code reaches no other read (a pack without that word is a scene anyone may read).
    bool composed = route == COMPOSE_ROUTE_COMPOSED;
    bool bounded = sourcePlan->readsBounded != 0 && (s->flags & COMPOSE_SCENE_BOUNDED) != 0;
    if (composed || watch != COMPOSE_PACK_NONE) {
        // (a `while` is worked out on every route: the probes it is worked from are sampled on every route)
        if (sourcePlan->probeVersion != h->probeVersion) {
            refuse(out, COMPOSE_REFUSE_PROBE, 0xFFFFFFFFu);
            return;
        }
        for (uint32_t i = 0; s->probeCount > i; i++) {
            if (!((worked | latches) & BIT64(i)) && !(sourcePlan->probesAvailable & BIT64(i))) {
                refuse(out, COMPOSE_REFUSE_PROBE, i);
                return;
            }
        }
    }
    if (composed) {
        if (s->flags & COMPOSE_SCENE_CONFLICT) {
            refuse(out, COMPOSE_REFUSE_OBSERVER, s->conflict);
            return;
        }
        if (!bounded && !(s->flags & COMPOSE_SCENE_UNIFORM)) {
            refuse(out, COMPOSE_REFUSE_SOURCE, 0);
            return;
        }
        // A scene that places a draw site by a chain of its own (the draw rows' site objects are the last indices,
        // and the scene's objects ascend): a caller that does not name each draw's site would draw every call of
        // the event as the object's other draws are placed.
        uint32_t drawCount;
        const ComposePackDraw* drawn = drawRows(h, &drawCount);
        drawCount = scopedDraws(drawn, drawCount);
        if (!sourcePlan->drawSites && drawCount != 0 && s->objCount != 0 &&
            a.objects[s->objCount - 1u].object >= h->objectCount + h->siteCount - drawCount) {
            refuse(out, COMPOSE_REFUSE_SOURCE, 2);
            return;
        }
        if (sourcePlan->motion != 1) {
            for (uint32_t i = 0; i < s->resolverCount; ++i) {
                if (a.resolvers[i].fromProbe == COMPOSE_PACK_NONE) {
                    refuse(out, COMPOSE_REFUSE_MOTION, i);
                    return;
                }
            }
        }
        // The scene's picture is made for its play change: it is the scene's only while the caller runs that one,
        // and a scene made for PC's play is not one's whose caller runs another.
        if (s->play != sourcePlan->play) {
            refuse(out, COMPOSE_REFUSE_PLAY, s->play);
            return;
        }
    }
    // Readers: the pixels they read must be the game's alone, and what the image held before the first read known.
    int32_t spoiled = portSpoils(s, a.templates, a.placements, a.observers, a.whens, settings, composed, bounded, panel);
    // A `while` interval has its whole frames too, the identity on the bottom panel: a port rectangle there would end
    // the first of them (Compose_frame's check), and the next admission would see only the other route again.
    //
    if (spoiled < 0 && wholePossible && (composed || watch != COMPOSE_PACK_NONE))
        spoiled = portSpoils(s, a.templates, a.placements, a.observers, a.whens, settings, false, bounded, COMPOSE_PANEL_BOTTOM);
    if (spoiled >= 0) {
        if (spoiled == (int32_t) COMPOSE_OBSERVER_UNDECLARED) refuse(out, COMPOSE_REFUSE_SOURCE, 1);
        else refuse(out, COMPOSE_REFUSE_OBSERVER, (uint32_t) spoiled);
        return;
    }
    bool switches = watch != COMPOSE_PACK_NONE || guard != COMPOSE_PACK_NONE;
    if (s->observerCount != 0 || !bounded || switches) {
        // A scene that can hand over to Original in the middle (its end probe) leaves the split's picture on the
        // panels: only a clear at the start of every frame makes the next read's history known. A `while` interval
        // moves the game from panel to panel in the middle, read or not: the panel it comes to holds what it held
        // when the game left it, and PC's image holds what the game drew since. Only a clear at the start of every
        // frame makes the two the same, so the picture needs it too, with no reader at all.
        uint32_t level = (composed && s->endProbe != COMPOSE_PACK_NONE) || switches ? COMPOSE_BASELINE_EACH_FRAME
                                                                                                    : COMPOSE_BASELINE_CLEARED;
        if (sourcePlan->baseline < level || sourcePlan->baseline > COMPOSE_BASELINE_EACH_FRAME) {
            refuse(out, COMPOSE_REFUSE_BASELINE, level);
            return;
        }
    }
    if ((memory->targets & need) != need) {
        refuse(out, COMPOSE_REFUSE_TARGETS, (uint32_t) (need & ~memory->targets));
        return;
    }
    uint32_t bytes = (uint32_t) sizeof(ComposeInterval) + (h->objectCount + h->siteCount) * 2u;
    if (memory->block == NULL || memory->size < bytes || ((uintptr_t) memory->block & (COMPOSE_BLOCK_ALIGN - 1u)) != 0) {
        refuse(out, COMPOSE_REFUSE_MEMORY, bytes);
        return;
    }
    ComposeInterval* iv = (ComposeInterval*) memory->block;
    memset(iv, 0, bytes);
    iv->magic = INTERVAL_MAGIC;
    iv->scene = s;
    iv->probes = a.probes;
    iv->rows = a.rows;
    iv->templates = a.templates;
    iv->planeDx = a.planeDx;
    iv->placements = a.placements;
    iv->resolvers = a.resolvers;
    iv->observers = a.observers;
    iv->whens = a.whens;
    for (uint32_t i = 0; s->observerCount > i; i++) {
        if (a.observers[i].flags & COMPOSE_OBSERVER_WHEN) iv->observersWhen |= (uint8_t) (1u << i);
        if (a.observers[i].flags & COMPOSE_OBSERVER_NO_DEFAULT) iv->observersNoDefault |= (uint8_t) (1u << i);
    }
    iv->chains = a.chains;
    iv->sets = a.sets;
    iv->ext = a.ext;
    iv->phases = a.phases;
    iv->nodes = a.nodes;
    iv->rules = a.rules;
    iv->holds = a.holds;
    iv->numbers = a.numbers;
    iv->tests = a.tests;
    iv->caps = *c;
    iv->probeVersion = h->probeVersion;
    iv->namedProbes = named;
    iv->endProbes = ends;
    iv->endNamed = endNamed;
    iv->presentProbes = presents;
    iv->gatedProbes = gated;
    iv->workedProbes = worked;
    iv->nextStage = nextStage;
    iv->bottomAsIs = (h->features & COMPOSE_FEATURE_BOTTOM_AS_IS) != 0;
    iv->groupTop = 0;
    if (a.ext != NULL && a.ext->groupPlacement != COMPOSE_PACK_NONE) {
        // The group plane's copies, and every other copy on a GROUP channel: each fades into the target
        // (templatePiece). (sceneOk has checked each one's top: a number, -COMPOSE_GROUP_ABOVE_MOST or under it.)
        const ComposePackPlacement* g = &a.placements[a.ext->groupPlacement];
        for (uint32_t k = 0; s->templateCount > k; k++) {
            const ComposePackTemplate* t = &a.templates[k];
            if (!(t->channel & COMPOSE_CHANNEL_GROUP) && (k < g->first || k >= (uint32_t) g->first + g->count)) continue;
            int32_t top = groupPieceTop(t);
            if (iv->groupTop > top) iv->groupTop = (int16_t) top;
        }
    }
    iv->safe = hazardAnswers(h, (uint32_t) (found - ComposePack_directory(h)), &iv->known);
    iv->nativeStrike = declaration->strike == s;
    // Only the contiguous run for this scene participates in its draws.
    for (uint32_t i = 0; i < declaration->entryCount; i++) {
        const ComposePackEntry* e = &declaration->entries[i];
        if (e->room != found->room || e->group != found->group) continue;
        iv->entries = e;
        do {
            iv->entryCount++;
            i++;
        } while (i < declaration->entryCount && declaration->entries[i].room == e->room && declaration->entries[i].group == e->group);
        break;
    }
    iv->objectCount = h->objectCount + h->siteCount;
    iv->route = route;
    iv->layout = settings->layout;
    iv->gamePanel = panel;
    iv->gameOnly = gameOnly;
    iv->askedPanel = settings->gamePanel;
    iv->touch = settings->touch;
    iv->watch = watch;
    iv->guard = guard;
    iv->wholeAlways = wholePossible && watch == COMPOSE_PACK_NONE;
    iv->bounded = bounded;
    for (uint32_t i = 0; s->objCount > i; i++) iv->dense[a.objects[i].object] = (uint16_t) (a.objects[i].chain + 1u);
    // A site object the scene does not list has its object's chain (the builder lists one whose chain differs, and
    // such a chain is never empty: it holds every row of the object's own).
    const ComposePackCreate* create = createRows(h);
    for (uint32_t i = 0; h->createCount > i; i++) {
        if (iv->dense[create[i].site] == 0) iv->dense[create[i].site] = iv->dense[create[i].object];
    }
    // And a draw site the scene does not list: the call is placed as the object's other draws are.
    uint32_t drawCount;
    const ComposePackDraw* draw = drawRows(h, &drawCount);
    for (uint32_t i = 0; drawCount > i; i++) {
        if (iv->dense[draw[i].site] == 0) iv->dense[draw[i].site] = iv->dense[draw[i].object];
    }
#ifndef __3DS__
    // And a call that creates the scene does not list: its instances are placed as the object's others are (on the
    // console, Compose_admitIntervalCaption does it after this frozen body: the last write to the chains either way).
    for (uint32_t i = 0; declaration->createAtCount > i; i++) {
        const ComposePackCreateAt* k = &declaration->createAt[i];
        if (iv->dense[k->site] == 0) iv->dense[k->site] = iv->dense[k->object];
    }
#endif
    out->route = route;
    out->reason = reason;
    out->detail = reason == COMPOSE_ORIGINAL_TOUCH ? COMPOSE_PANEL_BOTTOM : 0u;
    out->play = composed ? s->play : 0u;
    out->interval = iv;
    out->probeCount = s->probeCount;
    out->observerCount = s->observerCount;
}

#ifdef __3DS__
// The admission with the create-at rows (compose.h): the frozen Compose_admitInterval, then, when it
// admitted (an interval is only given at its end, after its chains), a call that creates the scene does not list: its
// instances are placed as the object's others are. A refusal, or no declaration, is the frozen body's answer alone.
COMPOSE_CAP void Compose_admitIntervalCaption(const ComposeDeclaration* declaration, const ComposeIntervalKey* key,
                                              const ComposeCapabilities* capabilities, const ComposeSettings* settings,
                                              const ComposeSourcePlan* sourcePlan, const ComposeLoans* loans,
                                              const ComposeMemory* memory, ComposeAdmission* out) {
    Compose_admitInterval(declaration, key, capabilities, settings, sourcePlan, loans, memory, out);
    ComposeInterval* iv = (ComposeInterval*) out->interval;
    if (iv == NULL) return;
    for (uint32_t i = 0; declaration->createAtCount > i; i++) {
        const ComposePackCreateAt* k = &declaration->createAt[i];
        if (iv->dense[k->site] == 0) iv->dense[k->site] = iv->dense[k->object];
    }
}
#endif

COMPOSE_ONCE bool Compose_intervalHasBottomTouch(const ComposeInterval* interval) {
    // Pack validation requires every explicit touch plane to be a bottom template.
    return interval != NULL && interval->scene->touch != COMPOSE_TOUCH_OFF;
}

COMPOSE_ONCE bool Compose_intervalNativeStrike(const ComposeInterval* interval) {
    return interval != NULL && interval->nativeStrike != 0;
}

COMPOSE_ONCE bool Compose_intervalWhenNamed(const ComposeInterval* interval, const char* name) {
    if (interval == NULL || name == NULL) return false;
    const ComposePackScene* s = interval->scene;
    for (uint32_t i = 0; s->resolverCount > i; i++) {
        const ComposePackResolver* r = &interval->resolvers[i];
        if (!(r->flags & COMPOSE_RESOLVER_WHEN) || r->whenProbe >= s->probeCount) continue;
        const ComposePackProbe* p = &interval->probes[r->whenProbe];
        if (p->kind == COMPOSE_PROBE_NAMED && strncmp(p->name, name, sizeof p->name) == 0) return true;
    }
    return false;
}

COMPOSE_COLD bool Compose_probeSpec(const ComposeInterval* interval, uint32_t slot, ComposeProbeSpec* out) {
    if (interval == NULL || slot >= interval->scene->probeCount) return false;
    const ComposePackProbe* p = &interval->probes[slot];
    out->kind = p->kind;
    out->anchor = p->anchor;
    out->object = p->object;
    memcpy(out->name, p->name, sizeof out->name);
    out->sample = p->sample & COMPOSE_SAMPLE_FLAGS;
    out->press = p->kind == COMPOSE_PROBE_PRESS ? p->latched : COMPOSE_PRESS_NONE;
    out->key = out->press != COMPOSE_PRESS_NONE ? p->steps : COMPOSE_KEY_NONE;
    bool element = p->kind == COMPOSE_PROBE_GLOBAL || p->kind == COMPOSE_PROBE_VAR;
    out->indexProbe = element ? p->indexProbe : COMPOSE_NO_INDEX_PROBE;
    out->index = element || (p->kind == COMPOSE_PROBE_INSTANCE && p->anchor == COMPOSE_ANCHOR_ALARM) ? p->index : COMPOSE_NO_INDEX;
    return true;
}

COMPOSE_COLD bool Compose_probeOneLive(const ComposeInterval* interval, uint32_t slot) {
    if (interval == NULL || slot >= interval->scene->probeCount) return false;
    uint8_t kind = interval->probes[slot].kind;
    return (kind == COMPOSE_PROBE_INSTANCE || kind == COMPOSE_PROBE_VAR) && interval->touch != 0 &&
           (interval->scene->flags & COMPOSE_SCENE_TOUCH_WHOLE) != 0;
}

COMPOSE_COLD uint32_t Compose_caseExtend(const ComposeInterval* interval, uint32_t resolver) {
    if (interval == NULL || resolver >= interval->scene->resolverCount) return COMPOSE_EXTEND_NONE;
    return interval->resolvers[resolver].extend & COMPOSE_EXTEND_GEOMETRY;
}

COMPOSE_COLD uint32_t Compose_caseRetain(const ComposeInterval* interval, uint32_t resolver, uint32_t* form) {
    if (interval == NULL || resolver >= interval->scene->resolverCount) return COMPOSE_PACK_NONE;
    const ComposePackResolver* r = &interval->resolvers[resolver];
    if (!(r->extend & COMPOSE_EXTEND_RETAIN)) return COMPOSE_PACK_NONE;
    if (form != NULL) *form = r->fromProbe; // (the pack's check: COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL)
    return r->toProbe;
}

COMPOSE_COLD const uint16_t* Compose_probeObjects(const ComposeInterval* interval, uint32_t slot, uint32_t* count) {
    *count = 0;
    if (interval == NULL || slot >= interval->scene->probeCount || interval->probes[slot].kind != COMPOSE_PROBE_COUNT) return NULL;
    const uint16_t* set = &interval->sets[interval->probes[slot].object];
    *count = set[0];
    return set + 1;
}

// ===[ The frame ]===

// A probe's value as whole rows in [-limit, limit]. False: not sampled, or not such a number.
static bool probeRows(const ComposeProbes* probes, uint8_t slot, int32_t limit, int32_t* rows) {
    if (!(probes->have & BIT64(slot))) return false;
    float v = probes->value[slot];
    if (!(v >= (float) -limit && v <= (float) limit)) return false;
    int32_t r = (int32_t) v;
    if ((float) r != v) return false;
    *rows = r;
    return true;
}

typedef struct {
    ComposeFrame* f;
    const ComposeInterval* iv;
    const ComposeProbes* probes;
    int32_t lift, hinge;
    bool fault, probeFault;
    int32_t group; // the placement being built: its GROUP piece's index, or -1
    int32_t ride;  // the rows the frame has ridden toward the top panel (compose.h, "The one-panel place")
    bool top;      // it rides: the TOP_ONLY templates are there and the NOT_TOP ones are not
    bool place;    // it is at the place on the top panel: that panel has the whole PC frame
} FrameBuild;

// Two rectangles are the same four numbers: compared as two words, with no call (a frame looks a rectangle up in
// its clips and its maps for every piece, and a call of memcmp for 8 bytes costs more than the compare).
_Static_assert(sizeof(ComposeRect) == 8, "a rectangle is two words");
typedef struct {
    uint32_t w[2];
} RectWords;
static inline RectWords rectWords(const ComposeRect* r) {
    RectWords v;
    memcpy(&v, r, sizeof v);
    return v;
}
static inline bool rectIs(const ComposeRect* r, RectWords want) {
    RectWords v = rectWords(r);
    return v.w[0] == want.w[0] && v.w[1] == want.w[1];
}

COMPOSE_COLD static uint8_t clipFor(FrameBuild* b, const ComposeRect* r) {
    ComposeFrame* f = b->f;
    RectWords want = rectWords(r);
    for (uint32_t i = 0; f->clipCount > i; i++) {
        if (rectIs(&f->clips[i], want)) return (uint8_t) i;
    }
    if (f->clipCount >= COMPOSE_MAX_CLIPS) {
        b->fault = true;
        return 0;
    }
    f->clips[f->clipCount] = *r;
    return f->clipCount++;
}

// The index of sampling map (panel, dy, clip). A map is what one piece shows: another clip is another map, so no
// read is answered from rows a piece does not hold.
COMPOSE_COLD static uint32_t mapFor(FrameBuild* b, uint8_t panel, int16_t dx, float dy, const ComposeRect* clip) {
    ComposeFrame* f = b->f;
    uint32_t i = 0;
    RectWords want = rectWords(clip);
    for (; f->mapCount > i; i++) {
        if (f->mapPanel[i] == panel && f->mapDx[i] == dx && f->mapDy[i] == dy && rectIs(&f->mapRect[i], want)) return i;
    }
    if (f->mapCount >= COMPOSE_MAX_MAPS) {
        b->fault = true;
        return 0;
    }
    f->mapPanel[i] = panel;
    f->mapDx[i] = dx;
    f->mapDy[i] = dy;
    f->mapRect[i] = *clip;
    f->mapCount++;
    return i;
}

static void clipRows(ComposeRect* clip, int32_t y0, int32_t y1) {
    if (y0 > clip->y0) clip->y0 = (int16_t) (y0 > clip->y1 ? clip->y1 : y0);
    if (y1 < clip->y1) clip->y1 = (int16_t) (y1 < clip->y0 ? clip->y0 : y1);
}

// A frame row: the least of its number and each sampled probe's row, floor((value - viewY) / cy), never under 0.
COMPOSE_COLD static int32_t frameRow(const FrameBuild* b, uint8_t index) {
    const ComposePackRow* row = &b->iv->rows[index];
    int32_t least = row->base;
    for (uint32_t k = 0; 3 > k; k++) {
        uint8_t probe = row->probe[k];
        if (probe == COMPOSE_PACK_NONE || !(b->probes->have & BIT64(probe))) continue;
        float q = (b->probes->value[probe] - b->probes->viewY) / b->f->cy;
        if (!(q < (float) least)) continue; // also a value that is not a number
        int32_t r = q > 0.0f ? (int32_t) q : 0; // q >= 0 here: the cast is the floor
        if (r < least) least = r;
    }
    return least < (int32_t) row->least ? (int32_t) row->least : least;
}

// A view term's rows (a template's ROWS probe, taken less: viewTermProbe). The promise is the band's: the probe's
// room row at panel row C (the template's dy0) whatever the view, so its rows are floor(c) - k, c = (row - viewY) /
// cy and `less` k + 0.5, worked out as that and not as the probe's own value, nearest(c - k - 0.5) (a lift's, a
// track's: those stay as they are). That one rounds as a float first (c just under a whole row, 1 - 2^-24, comes to
// a half less k and then up a row) and tests `least` before the rounding (c a whole row at the least, its raw value
// half a row under it, is `under`). As the probe's: `under` under `least`, `most` over it, `missing` with no row
// sampled. False as probeRows: not whole rows in [-limit, limit] (the validator's numbers keep them there).
COMPOSE_COLD static bool viewRows(const FrameBuild* b, const ComposePackProbe* q, int32_t limit, int32_t* rows) {
    const float* n = &b->iv->numbers[q->latched]; // less, top, least, under, most, missing, veto
    const ComposeProbes* p = b->probes;
    int32_t r;
    if (!(p->have & BIT64(q->prevProbe))) {
        r = (int32_t) n[5];
    } else {
        float c = (p->value[q->prevProbe] - p->viewY) / b->f->cy;
        if (!(c >= -65536.0f)) { // far under the least (|k| and the least within 32768), or no number
            r = (int32_t) n[3];
        } else if (c >= 65536.0f) {
            r = (int32_t) n[4];
        } else {
            int32_t i = (int32_t) c;
            if ((float) i > c) i--; // the floor
            i -= (int32_t) (n[0] - 0.5f);
            r = (float) i < n[2] ? (int32_t) n[3] : ((float) i > n[4] ? (int32_t) n[4] : i);
        }
    }
    if (r < -limit || r > limit) return false;
    *rows = r;
    return true;
}

static inline int16_t planeDx(const ComposeInterval* iv, const ComposePackTemplate* t) {
    return iv->planeDx ? iv->planeDx[t - iv->templates] : 0;
}

// Translate the game rectangle, then intersect with the physical panel before narrowing.
static inline bool shiftColumns(ComposeRect* clip, int32_t dx, int32_t width) {
    int32_t x0 = clip->x0 + dx, x1 = clip->x1 + dx;
    if (x0 >= width || x1 <= 0) return false;
    clip->x0 = (int16_t) (x0 > 0 ? x0 : 0);
    clip->x1 = (int16_t) (x1 < width ? x1 : width);
    return true;
}

// A template's panel row offset at this lift, hinge and ride, before any probe term: templatePlace's, and
// Compose_twoRest's at the scene's rest.
static inline int32_t templateRows(const ComposePackTemplate* t, int32_t lift, int32_t hinge, int32_t ride) {
    int32_t d = t->dy0 + t->dyLift * lift + t->dyHinge * hinge;
    return (t->flags & COMPOSE_TEMPLATE_RIDE) ? d - ride : d;
}

// S(plane) of a two_endpoint row (compose_two.h): the plane's panel row offset dy on the stacked column.
static inline float stackedOffset(const ComposePackTemplate* t, float dy, int32_t hinge) {
    float stacked = (float) (ROWS + hinge);
    return t->panel == COMPOSE_PANEL_BOTTOM ? stacked + dy : dy;
}

// A template's offset and clip on `panel` this frame. False: the clip is empty (the piece shows nothing).
COMPOSE_COLD static bool templatePlace(FrameBuild* b, const ComposePackTemplate* t, uint8_t panel, float* dy, ComposeRect* clip) {
    int32_t d = templateRows(t, b->lift, b->hinge, b->ride), moved = 0;
    if (t->dyProbe != COMPOSE_PACK_NONE) {
        const ComposePackProbe* q = &b->iv->probes[t->dyProbe];
        if (!(q->kind == COMPOSE_PROBE_ROWS ? viewRows(b, q, 2 * ROWS, &moved) : probeRows(b->probes, t->dyProbe, 2 * ROWS, &moved))) {
            b->probeFault = true;
            return false;
        }
        if (t->flags & COMPOSE_TEMPLATE_PROBE_LESS) moved = -moved;
        d += moved;
    }
    *dy = (float) d;
    *clip = b->iv->caps.game[panel];
    if (t->flags2 & COMPOSE_TEMPLATE_PANEL_WIDE) {
        clip->x0 = 0;
        clip->x1 = panel == COMPOSE_PANEL_TOP ? 400 : 320;
    } else if (!shiftColumns(clip, planeDx(b->iv, t), b->iv->caps.panelW[panel])) {
        return false;
    }
    if (t->flags & COMPOSE_TEMPLATE_ROWS) {
        int32_t y0 = t->y0 + t->y0Lift * b->lift, y1 = t->y1 + t->y1Lift * b->lift;
        if (t->flags & COMPOSE_TEMPLATE_ROWS_PROBE) y0 += moved, y1 += moved;
        clipRows(clip, y0, y1);
    }
    if (t->flags & COMPOSE_TEMPLATE_CUT) {
        int32_t c0 = t->cut0Row != COMPOSE_PACK_NONE ? frameRow(b, t->cut0Row) : t->cut0;
        int32_t c1 = t->cut1Row != COMPOSE_PACK_NONE ? frameRow(b, t->cut1Row) : t->cut1;
        clipRows(clip, c0 + d, c1 + d);
        // Opened above PC row 0 under a live cut: nothing where the cut leaves it no PC row from 0 on (compose_pack.h).
        if ((t->flags2 & COMPOSE_TEMPLATE_OPEN_LIVE) && 0 >= c1) return false;
    }
    return clip->y0 < clip->y1;
}

// What one template gives on one panel this frame: the one rule of the frame's table (addPiece) and of a lingering
// copy's answer on a whole frame (splitResolve), so the two cannot build a placement differently.
// `shown`: the panel's window is active on the frame being built (the
// split's frame has both). `placed`, `count`: the placement's pieces so far (an AFTER template takes the rows they
// leave it); `group`: the placement's GROUP piece so far, or NULL. Returns PIECE_NONE (no piece), PIECE_MERGED (a
// fading copy joined `group`), or the new piece's kind, *p written but for `clip` (the frame's clip index) and
// `placement` (the table's index), which are the caller's.
enum { PIECE_NONE, PIECE_MERGED, PIECE_GROUP, PIECE_FADE, PIECE_FILL, PIECE_MAP };

static int32_t nearest(float v); // (the phases', below)

// A COMPOSE_CHANNEL_PROBE piece's alpha this frame (compose_pack.h): its RAMP probe's value as a byte; 255 without
// one (a sample that is missing never hides a draw: the piece is as the row's without the alpha).
COMPOSE_COLD static uint32_t rampAlpha(const FrameBuild* b, uint32_t k) {
    const ComposeInterval* iv = b->iv;
    for (uint32_t i = 0; iv->scene->probeCount > i; i++) {
        if (iv->probes[i].kind != COMPOSE_PROBE_RAMP || k-- != 0) continue;
        return (b->probes->have & BIT64(i)) ? (uint32_t) nearest(b->probes->value[i] * 255.0f) : 255u;
    }
    return 255u; // (sceneOk: k names one of the scene's RAMP probes)
}

COMPOSE_COLD static uint32_t templatePiece(FrameBuild* b, const ComposePackTemplate* t, uint8_t panel, uint8_t copy, bool shown,
                                           const ComposePiece* placed, uint32_t count, ComposePiece* group, ComposePiece* p) {
    const ComposeFrame* f = b->f;
    float dy;
    ComposeRect clip;
    // A channel's piece takes its copy's alpha: at 0 it is not there; between, a group plane's draw goes to the
    // group target once (one GROUP piece a placement, whatever copies fade) and a per-draw plane's piece is scaled.
    // A probe channel's piece takes its RAMP probe's, scaled the per-draw way; its channel bits above the mask name
    // the probe, so it has no group target and no hazard copy (`bits`).
    uint32_t channel = t->channel & COMPOSE_CHANNEL_MASK, bits = t->channel;
    uint32_t alpha = 255u;
    if (channel == COMPOSE_CHANNEL_PROBE) alpha = rampAlpha(b, COMPOSE_CHANNEL_RAMP(t->channel)), channel = 0, bits = 0;
    else if (channel != 0) alpha = f->alpha[channel - 1u];
    if (!shown || alpha == 0 || !templatePlace(b, t, panel, &dy, &clip)) return PIECE_NONE;
    // The game panel's own form (ENTRY_BELOW): no piece on the other panel, the port's (the fill's EACH half there).
    if (b->iv->gameOnly && panel != f->gamePanel) return PIECE_NONE;
    if (t->flags & COMPOSE_TEMPLATE_AFTER) {
        // The rows of its panel that the placement's earlier pieces of this frame leave it: one that holds its
        // first rows takes them from the top, one that holds its last rows from the bottom. (One in the middle
        // takes nothing: the two then have rows in common, and the frame is refused as any such pair is. One that
        // fades holds no row against it, as in that check.)
        for (uint32_t k = 0; count > k; k++) {
            const ComposePiece* q = &placed[k];
            if (q->panel != panel || q->op != COMPOSE_OP_TRANSLATE || q->alpha != 255) continue;
            if (q->clipRect.y0 <= clip.y0) clipRows(&clip, q->clipRect.y1, ROWS);
            else if (q->clipRect.y1 >= clip.y1) clipRows(&clip, 0, q->clipRect.y0);
        }
        if (clip.y0 >= clip.y1) return PIECE_NONE;
    }
    bool fadesGroup = alpha != 255u && (bits & COMPOSE_CHANNEL_GROUP) != 0;
    // A hazard's copies. At the one-panel place on the top panel that panel is the battle's: a hazard's piece there
    // is no continuation of a bottom one (no bottom row has the frame), it is where the instance lands.
    uint32_t gate = bits & (COMPOSE_CHANNEL_GATED | COMPOSE_CHANNEL_LANDS);
    if (b->place && gate == COMPOSE_CHANNEL_GATED) gate = COMPOSE_CHANNEL_LANDS; // (one that is its own landing piece stays so)
    int32_t pc0 = clip.y0 - (int32_t) dy, pc1 = clip.y1 - (int32_t) dy; // the PC rows the piece shows
    if (fadesGroup) {
        // The rows the group target holds (Compose_groupRows): a copy's rows above PC row 0 are in it.
        if (b->iv->groupTop > pc0) pc0 = b->iv->groupTop;
        if (pc1 > ROWS) pc1 = ROWS;
        if (pc0 >= pc1) return PIECE_NONE;
        if (group != NULL) {
            ComposePiece* g = group;
            g->alpha |= (uint8_t) (1u << (channel - 1u));
            // One piece for every copy that fades: it waits only while each one does. A draw lands when it is whole
            // on a landing piece, under its first row, and this piece's first row is the first of all the copies':
            // it is a landing piece while that row is a landing copy's own first row (a copy that waits and shows a
            // PC row above every landing copy's leaves it none: nothing lands on it until the fade is over).
            if (!(gate & COMPOSE_CHANNEL_GATED)) g->flags &= (uint8_t) ~COMPOSE_PIECE_GATED;
            if (pc0 < g->clipRect.y0) g->flags &= (uint8_t) ~COMPOSE_PIECE_LANDS;
            if (pc0 <= g->clipRect.y0) g->flags |= (uint8_t) ((gate & COMPOSE_CHANNEL_LANDS) >> 1);
            if (pc0 < g->clipRect.y0) g->clipRect.y0 = (int16_t) pc0;
            if (pc1 > g->clipRect.y1) g->clipRect.y1 = (int16_t) pc1;
            return PIECE_MERGED;
        }
    }
    memset(p, 0, sizeof *p);
    p->panel = panel;
    p->copy = copy;
    p->op = t->op;
    p->geom = t->geom;
    p->flags = (uint8_t) (COMPOSE_PIECE_UNCULLED | gate >> 1);
    if (t->flags2 == COMPOSE_TEMPLATE_SEAM_MIRROR) p->flags |= COMPOSE_PIECE_SEAM_MIRROR;
    p->placement = COMPOSE_PLACEMENT_DYNAMIC;
    p->alpha = (uint8_t) alpha;
    p->clipRect = clip;
    if (fadesGroup) {
        p->panel = COMPOSE_PANEL_GROUP;
        p->alpha = (uint8_t) (1u << (channel - 1u));
        p->dx = p->dy = 0.0f; // the group target holds PC pixels
        p->clipRect = (ComposeRect) {0, (int16_t) pc0, 320, (int16_t) pc1};
        return PIECE_GROUP;
    }
    if (alpha == 255u && t->op == COMPOSE_OP_FILL) {
        p->dx = p->dy = 0.0f; // a fill covers its clip: the same under every map
        return PIECE_FILL;
    }
    p->dx = (float) (b->iv->caps.game[panel].x0 + planeDx(b->iv, t));
    p->dy = dy;
    return alpha != 255u ? PIECE_FADE : PIECE_MAP;
}

COMPOSE_COLD static void addPiece(FrameBuild* b, ComposePlacement* pl, uint8_t placement, const ComposePackTemplate* t, uint8_t panel, uint8_t copy) {
    ComposeFrame* f = b->f;
    ComposePiece piece;
    uint32_t kind = templatePiece(b, t, panel, copy, f->window[panel].active, &f->pieces[pl->first], pl->count,
                                  b->group >= 0 ? &f->pieces[b->group] : NULL, &piece);
    if (kind == PIECE_NONE || kind == PIECE_MERGED) return;
    if (f->pieceCount >= COMPOSE_MAX_FRAME_PIECES) {
        b->fault = true;
        return;
    }
    uint32_t at = f->pieceCount++;
    ComposePiece* p = &f->pieces[at];
    *p = piece;
    p->placement = placement;
    p->clip = kind == PIECE_GROUP ? 0 : clipFor(b, &p->clipRect);
    if (p->flags & COMPOSE_PIECE_GATED) pl->flags |= COMPOSE_WRITE_GATED;
    f->pieceChannel[at] = (uint8_t) (t->channel & COMPOSE_CHANNEL_MASK);
    f->pieceRepeat[at] = (uint16_t) ((t->flags2 & COMPOSE_TEMPLATE_REPEAT) ?
                                     COMPOSE_REPEAT_PERIOD(t->flags2) | ((t->flags2 & COMPOSE_TEMPLATE_REPEAT_ONCE) ? COMPOSE_REPEAT_ONCE_WORD : 0u) : 0u);
    if (f->pieceRepeat[at] != 0) p->flags |= COMPOSE_PIECE_REPEAT;
    if (f->pieceRepeat[at] != 0) pl->flags |= COMPOSE_WRITE_REPEATS;
    if (p->flags & COMPOSE_PIECE_SEAM_MIRROR) {
        f->pieceMap[at] = COMPOSE_NO_MAP; // Guarded scenes have no observers. A translation cannot describe this write.
    } else if (kind == PIECE_MAP) {
        uint32_t map = mapFor(b, panel, planeDx(b->iv, t), p->dy, &p->clipRect);
        f->pieceMap[at] = (uint8_t) map;
        pl->maps |= 1u << map;
    } else {
        f->pieceMap[at] = COMPOSE_NO_MAP;
        pl->flags |= COMPOSE_WRITE_FILL; // a fill, a fading copy, the group target: no read is answered from it
        if (kind == PIECE_GROUP) b->group = (int32_t) at;
    }
    pl->count++;
}

// Where one placement's pieces go as it is built: the frame's table (pl, its index) or, for a lingering copy's
// answer on a whole frame, the answer's own pieces (own, pl NULL).
typedef struct {
    ComposePlacement* pl;
    uint8_t index;
    ComposeResolved* own;
    int32_t group; // own: the GROUP piece's index, or -1
    bool full;     // own: more pieces than one draw can have
} PlacementSink;

COMPOSE_COLD static void sinkPiece(FrameBuild* b, PlacementSink* s, const ComposePackTemplate* t, uint8_t panel, uint8_t copy) {
    if (s->pl != NULL) {
        addPiece(b, s->pl, s->index, t, panel, copy);
        return;
    }
    ComposeResolved* out = s->own;
    ComposePiece piece;
    uint32_t kind = templatePiece(b, t, panel, copy, true, out->own, out->count, s->group >= 0 ? &out->own[s->group] : NULL, &piece);
    if (kind == PIECE_NONE || kind == PIECE_MERGED || s->full) return;
    if (out->count >= COMPOSE_MAX_PIECES) {
        s->full = true;
        return;
    }
    if (piece.flags & COMPOSE_PIECE_GATED) out->writes |= COMPOSE_WRITE_GATED;
    if (kind == PIECE_GROUP) s->group = out->count;
    out->own[out->count++] = piece;
}

// One placement's templates in order, each on its panels (COMPOSE_TEMPLATE_GAME: gamePanel), the frame's table's
// and a whole frame's lingering copy's alike. A template of the other side (riding or not) keeps its copy index.
COMPOSE_COLD static void buildPlacement(FrameBuild* b, const ComposePackPlacement* src, uint8_t gamePanel, PlacementSink* s) {
    const ComposeInterval* iv = b->iv;
    uint8_t copy = 0;
    for (uint32_t k = 0; src->count > k; k++) {
        const ComposePackTemplate* t = &iv->templates[src->first + k];
        if (t->flags & (b->top ? COMPOSE_TEMPLATE_NOT_TOP : COMPOSE_TEMPLATE_TOP_ONLY)) {
            copy++; // the other side's piece: a declared piece keeps its index
            continue;
        }
        if (t->panel == COMPOSE_TEMPLATE_EACH) {
            sinkPiece(b, s, t, COMPOSE_PANEL_TOP, copy++);
            sinkPiece(b, s, t, COMPOSE_PANEL_BOTTOM, copy++);
        } else {
            sinkPiece(b, s, t, t->panel == COMPOSE_TEMPLATE_GAME ? gamePanel : t->panel, copy++);
        }
    }
}

COMPOSE_COLD static void addRegion(ComposeTouchMap* map, const ComposeRect* game, int32_t y0, int32_t y1, int32_t dy) {
    if (y0 < game->y0) y0 = game->y0;
    if (y1 > game->y1) y1 = game->y1;
    if (y0 >= y1 || map->count >= COMPOSE_MAX_TOUCH) return;
    ComposeTouchRegion* r = &map->region[map->count++];
    r->panel.x0 = game->x0, r->panel.x1 = game->x1;
    r->panel.y0 = (int16_t) y0, r->panel.y1 = (int16_t) y1;
    r->dx = (float) game->x0;
    r->dy = (float) dy;
}

// The most a frame's lift is out of a close seam: 240 - topRow. The rows above the lift are on
// the top panel at the band's place, PC row y at row topRow + y, and the panel has 240 - topRow of them: past that
// lift PC rows [240 - topRow, lift) would be on no panel. Held there, every PC row keeps its place, and the arena
// stops where the top panel is full. (Under a close seam the band's place follows the lift: no such rows.)
// compose_pack.Scene.lifts holds the builder to the same.
static inline int32_t bandLift(const ComposePackScene* s, const ComposePackExt* e, int32_t lift) {
    if (e != NULL && e->liftRow != COMPOSE_PACK_NONE) return lift;
    return lift > ROWS - s->topRow ? ROWS - s->topRow : lift;
}

// compose.h, Compose_twoRest: the frame's own terms (Compose_frame) at the scene's rest lift (stepPhases at its rest
// place gives the rest it was given, then bandLift), no ride, the interval's hinge.
COMPOSE_COLD bool Compose_twoRest(const ComposeInterval* interval, uint32_t two, ComposeTwoRest* out) {
    if (interval == NULL) return false;
    const ComposePackScene* s = interval->scene;
    const ComposePackExt* e = interval->ext;
    if (s->liftProbe != COMPOSE_PACK_NONE || (e != NULL && e->liftRow != COMPOSE_PACK_NONE)) return false;
    for (uint32_t i = 0; s->resolverCount > i; i++) {
        const ComposePackResolver* r = &interval->resolvers[i];
        if (r->kind != COMPOSE_KIND_TWO_ENDPOINT || r->two != two) continue;
        const ComposePackTemplate* tf = &interval->templates[r->fromTemplate];
        const ComposePackTemplate* tt = &interval->templates[r->toTemplate];
        if (tf->dyProbe != COMPOSE_PACK_NONE || tt->dyProbe != COMPOSE_PACK_NONE) return false;
        int32_t lift = bandLift(s, e, s->lift), hinge = (int32_t) interval->caps.hingeRows;
        out->resolver = (uint8_t) i;
        out->fromProbe = r->fromProbe;
        out->toProbe = r->toProbe;
        out->hinge = (uint8_t) hinge;
        out->sFrom = stackedOffset(tf, (float) templateRows(tf, lift, hinge, 0), hinge);
        out->sTo = stackedOffset(tt, (float) templateRows(tt, lift, hinge, 0), hinge);
        return true;
    }
    return false;
}

// Whether placement p answers every draw alike before the cull (compose.h, "A row's answer for the frame"): one of
// the frame's, with no stay, no FILL, and no GATED or LANDS piece.
COMPOSE_COLD static bool uniformPlace(const ComposeFrame* f, uint32_t p) {
    if (p >= f->placementCount) return false;
    const ComposePlacement* pl = &f->placements[p];
    // (A statement of its own ahead of the next two, which test_uniform's mutants take as one text.)
    if (pl->flags & COMPOSE_WRITE_REPEATS) return false;
    if (pl->stay || (pl->flags & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_GATED))) return false;
    for (uint32_t i = 0; pl->count > i; i++)
        if (f->pieces[pl->first + i].flags & COMPOSE_PIECE_SELF) return false;
    return true;
}

// The frame's marks (compose.h, "A row's answer for the frame"): COMPOSE_ON_UNIFORM in on[i] of each row whose answer
// is the frame's, and in on[COMPOSE_MAX_RESOLVERS] when the scene's default is.
COMPOSE_COLD static void frameUniform(ComposeFrame* f) {
    const ComposeInterval* iv = f->interval;
    const ComposePackScene* s = iv->scene;
    // Reaction objects are supplied after this pass; no fixed answer is promised on their frames.
    if (f->route != COMPOSE_ROUTE_COMPOSED || !iv->bounded || s->observerCount != 0 || f->entryRows) return;
    for (uint32_t i = 0; s->resolverCount > i; i++) {
        const ComposePackResolver* r = &iv->resolvers[i];
        if (f->on[i] && (r->kind == COMPOSE_KIND_FIXED || r->kind == COMPOSE_KIND_PIECES) && r->extend == 0 &&
            r->fromProbe != COMPOSE_PACK_NONE && uniformPlace(f, r->place[0]))
            f->on[i] |= COMPOSE_ON_UNIFORM;
    }
    if (s->defaultObservers == 0 && uniformPlace(f, s->defaultPlacement)) f->on[COMPOSE_MAX_RESOLVERS] = COMPOSE_ON_UNIFORM;
}

COMPOSE_COLD static void frameStop(ComposeFrame* out, const ComposeInterval* interval, uint32_t epoch, uint32_t status) {
    memset(out, 0, sizeof *out);
    out->status = status;
    out->epoch = epoch;
    out->interval = interval;
    out->route = COMPOSE_ROUTE_EXISTING;
    // (compose.h: the interval's Compose_groupRows top on every frame of it, a stopped one too)
    out->groupTop = interval != NULL ? interval->groupTop : 0;
}

// ===[ Phases (0.5) ]===

static int32_t floorDiv(int32_t a, int32_t b) { // b > 0
    int32_t q = a / b;
    return (a % b != 0 && 0 > a) ? q - 1 : q;
}
// Whole rows of a 1/256-row number, half up.
static int32_t rows256(int32_t v) { return floorDiv(v + 128, 256); }

// The nearest whole number, a half up: the floor first, then what is left against a half. (v + 0.5f is rounded as
// a float: the number just under a half would come to 1.) v: within 2^23 either way, where what is left is exact
// wherever it is near a half.
static int32_t nearest(float v) {
    int32_t i = (int32_t) v;
    if ((float) i > v) i--;
    if (v - (float) i >= 0.5f) i++;
    return i;
}

// A probe's row from the view's top in 1/256 row, half up. False: not sampled, or no usable number.
static bool probe256(const ComposeProbes* p, uint8_t slot, float cy, int32_t* out) {
    if (!(p->have & BIT64(slot))) return false;
    float v = (p->value[slot] - p->viewY) / cy * 256.0f;
    if (!(v >= -8388608.0f && v < 8388607.5f)) return false;
    *out = nearest(v);
    return true;
}

// The scene's first `count` predicate nodes over these probes, with the machine in `phase` (a node reads probes and
// nodes before it, the phase, and of the flags COMPOSE_LATCH_RESUMED alone).
COMPOSE_COLD static uint64_t evalNodesTo(const ComposeInterval* iv, const ComposeProbes* p, uint32_t phase, uint32_t flags, uint32_t count) {
    uint64_t v = 0;
    for (uint32_t i = 0; count > i; i++) {
        const ComposePackNode* n = &iv->nodes[i];
        bool on;
        switch (n->op) {
            case COMPOSE_NODE_PROBE: on = (p->have >> n->a & 1u) != 0 && p->value[n->a] != 0.0f; break;
            case COMPOSE_NODE_NOT: on = (v >> n->a & 1u) == 0; break;
            case COMPOSE_NODE_ALL: on = (v >> n->a & 1u) != 0 && (v >> n->b & 1u) != 0; break;
            case COMPOSE_NODE_ANY: on = (v >> n->a & 1u) != 0 || (v >> n->b & 1u) != 0; break;
            case COMPOSE_NODE_TRUE: on = true; break;
            case COMPOSE_NODE_PHASE: on = ((((uint32_t) n->a | (uint32_t) n->b << 8) >> phase) & 1u) != 0; break;
            default: on = (flags & COMPOSE_LATCH_RESUMED) != 0; break;
        }
        if (on) v |= (uint64_t) 1 << i;
    }
    return v;
}
// Every node.
COMPOSE_COLD static uint64_t evalNodes(const ComposeInterval* iv, const ComposeProbes* p, uint32_t phase, uint32_t flags) {
    return evalNodesTo(iv, p, phase, flags, iv->ext->nodeCount);
}
static bool nodeOn(uint64_t nodes, uint8_t node) { return node != COMPOSE_PACK_NONE && (nodes >> node & 1u) != 0; }
// One step's passes of the nodes, over one frame's probes: the last pass is kept with what it read of the machine,
// and a pass that would read the same is that one.
typedef struct {
    uint64_t nodes;
    uint32_t key; // 0: no pass yet
} NodePass;
COMPOSE_COLD static uint64_t nodesAt(NodePass* m, const ComposeInterval* iv, const ComposeProbes* p, uint32_t phase, uint32_t flags) {
    uint32_t key = 0x10000u | phase | (flags & COMPOSE_LATCH_RESUMED) << 8;
    if (m->key != key) {
        m->nodes = evalNodes(iv, p, phase, flags);
        m->key = key;
    }
    return m->nodes;
}

// One probe's run of tests over these probes (compose_pack.h, ComposePackTest): bit per test.
COMPOSE_COLD static uint64_t evalTests(const ComposeInterval* iv, const ComposeProbes* p, uint32_t first, uint32_t count) {
    uint64_t v = 0;
    for (uint32_t i = 0; count > i; i++) {
        const ComposePackTest* t = &iv->tests[first + i];
        bool on;
        if (t->op >= COMPOSE_TEST_NOT) {
            bool a = (v >> t->a & 1u) != 0;
            if (t->op == COMPOSE_TEST_NOT) on = !a;
            else if (t->op == COMPOSE_TEST_ALL) on = a && (v >> t->b & 1u) != 0;
            else on = a || (v >> t->b & 1u) != 0;
        } else {
            bool have = (p->have >> t->a & 1u) != 0;
            float x = p->value[t->a], y = t->k;
            if (t->op != COMPOSE_TEST_ON && t->b != COMPOSE_PACK_NONE) {
                have = have && (p->have >> t->b & 1u) != 0;
                y = p->value[t->b] + t->k;
            }
            switch (t->op) {
                case COMPOSE_TEST_ON: on = x != 0.0f; break;
                case COMPOSE_TEST_EQ: on = x == y; break;
                case COMPOSE_TEST_NE: on = x != y; break;
                case COMPOSE_TEST_LT: on = x < y; break;
                case COMPOSE_TEST_LE: on = x <= y; break;
                case COMPOSE_TEST_GT: on = x > y; break;
                default: on = x >= y; break;
            }
            on = on && have; // a probe that is not sampled compares with nothing
        }
        if (on) v |= (uint64_t) 1 << i;
    }
    return v;
}

// Whether test `t` of a run holds (COMPOSE_PACK_NONE: a test a track does not have).
static bool testOn(uint64_t run, uint32_t t) {
    return COMPOSE_MAX_RUN > t && (run >> t & 1u) != 0;
}

// The worked-out probes of `slots` (GLATCH, SET, COND, ROWS, RAMP), in slot order, each from probes before it: each gets
// its value as if it had been sampled. `step`: the game's Step ran since they were last worked out (not on a held
// frame), so the latches' rules step. `cy`: the view's rows per PC row (ROWS).
COMPOSE_COLD static void workProbes(const ComposeInterval* iv, ComposeProbes* p, ComposeLatch* c, uint64_t slots, bool step, float cy) {
    uint64_t latch = c->glatch;
    uint32_t rise = c->rise;
    for (uint32_t i = 0; iv->scene->probeCount > i; i++) {
        if (!(slots >> i & 1u)) continue;
        const ComposePackProbe* q = &iv->probes[i];
        uint64_t bit = BIT64(i);
        float value = 0.0f;
        bool have = true;
        if (q->kind == COMPOSE_PROBE_SET) {
            have = (p->have >> q->prevProbe & 1u) != 0; // nothing to test: not sampled either
            for (uint32_t k = 0; have && q->latched > k; k++) {
                if (p->value[q->prevProbe] == iv->numbers[q->steps + k]) value = 1.0f;
            }
        } else if (q->kind == COMPOSE_PROBE_RAMP) {
            // The way from `from` to `to` its source is, held in [0, 1] (a number that is no number: 0).
            have = (p->have >> q->prevProbe & 1u) != 0;
            if (have) {
                const float* n = &iv->numbers[q->latched];
                float t = (p->value[q->prevProbe] - n[0]) / (n[1] - n[0]);
                value = t >= 1.0f ? 1.0f : t > 0.0f ? t : 0.0f;
            }
        } else {
            uint32_t count = q->kind == COMPOSE_PROBE_ROWS ? q->steps & COMPOSE_ROWS_RUN : q->steps;
            uint64_t run = evalTests(iv, p, q->first, count);
            bool last = count != 0 && (run >> (count - 1u) & 1u) != 0;
            if (q->kind == COMPOSE_PROBE_GLATCH) {
                bool clear = false, set = false, zero = false;
                for (uint32_t k = 0; step && q->speedProbe > k; k++) {
                    const ComposePackRule* r = &iv->rules[q->prevProbe + k];
                    bool on = (run >> r->on & 1u) != 0, fire = on;
                    if (r->trigger != COMPOSE_RULE_LEVEL) {
                        uint32_t mark = 1u << r->rise;
                        bool edge = r->trigger == COMPOSE_RULE_EDGE;
                        bool keep = edge ? on : (run >> r->was & 1u) != 0;
                        fire = on && (((rise & mark) != 0) != edge);
                        rise = keep ? rise | mark : rise & ~mark;
                    }
                    if (r->gate != COMPOSE_PACK_NONE && !(run >> r->gate & 1u)) fire = false;
                    if (!fire) continue;
                    if (r->action == COMPOSE_RULE_CLEAR) clear = true;
                    else if (r->action == COMPOSE_RULE_SET) set = true;
                    else zero = true;
                }
                if (clear) latch &= ~bit;
                if (set) latch |= bit;
                if (zero) latch &= ~bit;
                value = (latch & bit) ? 1.0f : 0.0f;
            } else if (q->kind == COMPOSE_PROBE_COND) {
                if (q->latched == COMPOSE_PACK_NONE) value = last ? 1.0f : 0.0f;
                else value = iv->numbers[q->latched + (last ? 0u : 1u)];
            } else {
                const float* n = &iv->numbers[q->latched]; // less, top, least, under, most, missing, veto
                bool two = q->speedProbe != COMPOSE_PACK_NONE;
                bool keeps = (q->steps & COMPOSE_ROWS_LAST) != 0;
                bool tracks = (q->anchor & COMPOSE_ROWS_TRACK) != 0;
                if (tracks) {
                    // A track's veto is the test it names, and counts only with its box there: without, the lift
                    // stays where it is (the rows the latch keeps), whatever holds.
                    bool there = (p->have >> q->prevProbe & 1u) && (!two || (p->have >> q->speedProbe & 1u));
                    last = there && testOn(run, q->indexProbe);
                }
                if (last) {
                    value = n[6]; // zero_while holds: its number, whatever is sampled (and it is the last value then)
                } else if (!(p->have >> q->prevProbe & 1u) || (two && !(p->have >> q->speedProbe & 1u))) {
                    value = keeps && c->rowsHeld ? (float) c->rows : n[5];
                    keeps = false;
                } else {
                    float row = two ? (p->value[q->prevProbe] + p->value[q->speedProbe]) * 0.5f : p->value[q->prevProbe];
                    float top = (q->steps & COMPOSE_ROWS_VIEW) ? p->viewY + n[1] : n[1];
                    float rows = (row - top) / cy - n[0];
                    if (!(rows >= n[2])) { // under the least, or no number
                        value = n[3];
                    } else if (rows >= n[4]) {
                        value = n[4];
                    } else {
                        value = (float) nearest(rows); // (between `least` and `most`: the validator bounds those)
                    }
                }
                if (tracks && keeps) {
                    // The track's Step (compose_pack.h, COMPOSE_ROWS_TRACK). `value` is the lift its box wants now;
                    // `keeps`: the box is there. Its tests: the cap's, the whole fall's, the held rise's, the snap's.
                    uint32_t named = (uint32_t) q->index;
                    int32_t now = c->rowsHeld ? c->rows : (int32_t) n[5], d = (int32_t) value;
                    bool whole = testOn(run, named >> 8 & 255u);
                    if (testOn(run, named & 255u) && (float) d > n[9]) d = (int32_t) n[9];
                    d -= now;
                    if (!c->rowsHeld) d = whole && 0 > d ? d : 0; // the first Step: the lift it was handed stays
                    else if ((float) d > n[7]) d = (int32_t) n[7];
                    else if (-n[8] > (float) d && !whole) d = -(int32_t) n[8];
                    if (d > 0 && testOn(run, named >> 16 & 255u)) d = 0;
                    value = testOn(run, named >> 24) ? (float) (int32_t) n[10] : (float) (now + d);
                    if (!step) value = (float) now, keeps = false; // a held frame: no Step of the game ran
                }
                if (keeps) c->rows = (int16_t) value, c->rowsHeld = 1; // whole rows the validator bounds to an int16
            }
        }
        p->have = have ? p->have | bit : p->have & ~bit;
        p->value[i] = value;
    }
    c->glatch = latch;
    c->rise = rise;
}

// A press that counts in one state of its taker (a writer's last page: the same press on an earlier page turns the
// page). It is the press only while that object's variable, sampled at the same point, is the declared number.
// No live instance of the object: no press.
COMPOSE_COLD static void gatePresses(const ComposeInterval* iv, ComposeProbes* p) {
    for (uint32_t i = 0; iv->scene->probeCount > i; i++) {
        const ComposePackProbe* g = &iv->probes[i];
        if (!(iv->gatedProbes >> i & 1u)) continue;
        if (!((p->have >> g->prevProbe & 1u) && p->value[g->prevProbe] == g->atLeast)) p->value[i] = 0.0f;
    }
}

// The machine's step for this frame (compose_pack.h, ComposePackPhase), then the lift and the two alphas of the
// phase it is in. `rest`: the arena's lift at rest this frame, rows. Returns the frame's lift in rows.
COMPOSE_COLD static int32_t stepPhases(const ComposeInterval* iv, const ComposeProbes* p, ComposeLatch* c, int32_t rest, bool held, float cy,
                                       uint64_t* nodesOut) {
    const ComposePackExt* e = iv->ext;
    const ComposePackPhase* phases = iv->phases;
    uint32_t phase = c->phase, t = c->t, flags = c->flags;
    if (phase >= e->phaseCount) phase = 0, t = 0; // a latch that is not this scene's
    // A frame of a chain, the one that comes back to rest too: rest's own test of its arming, as rest would read
    // it on this frame. Off: the machine was unarmed where rest could not see it. Rest's next step takes that for
    // its own unarm (COMPOSE_LATCH_MEMORY_UNARMED), unless the chain leaves a wait under the arming that follows.
    bool restArmed = true;
    if (phase != 0 && phases[0].until != COMPOSE_PACK_NONE) {
        // (the nodes up to it: a node reads none after it)
        uint32_t to = (uint32_t) phases[0].until + 1u;
        restArmed = nodeOn(evalNodesTo(iv, p, 0, flags, e->nodeCount > to ? to : e->nodeCount), phases[0].until);
        if (!restArmed) c->reserved[0] |= COMPOSE_LATCH_MEMORY_UNARMED;
    }
    int32_t rest256 = rest * 256, landed256 = (int32_t) e->landedLift * 256;
    // A start left to a hold is left once: the frame after it is a held one, or the hold did not engage.
    bool left = (flags & COMPOSE_LATCH_LEFT) != 0;
    flags &= ~(uint32_t) COMPOSE_LATCH_LEFT;
    // Where the lift is as the frame begins: a timed phase's own number, a wait's or the rest's place.
#define PLACE(ph) (((ph)->flags & COMPOSE_PHASE_LANDED) ? landed256 : rest256)
    int32_t from256 = phases[phase].kind == COMPOSE_PHASE_TIMED ? c->lift256 : (phase == 0 ? rest256 : PLACE(&phases[phase]));
    bool entered = false;
    NodePass pass = {0, 0};
    for (uint32_t guard = 0; (uint32_t) e->phaseCount + 2u > guard; guard++) {
        const ComposePackPhase* ph = &phases[phase];
        uint32_t to = COMPOSE_PACK_NONE;
        if (ph->kind == COMPOSE_PHASE_TIMED) {
            if (entered) break;
            if (t < ph->frames) {
                t++;
                break;
            }
            to = ph->next == COMPOSE_PACK_NONE ? 0u : ph->next;
            from256 = c->lift256;
        } else {
            // Unarmed inside the chain that came back to rest: what rest reads now is a new arming's, so the old
            // arming's flags go before rest's arming and its starts are read, `hold_resumed` among them (read with
            // the old one's, an arming that says "no hold ended" would be off for this frame, and a start that
            // shows on this frame alone would be lost).
            if (phase == 0 && (c->reserved[0] & COMPOSE_LATCH_MEMORY_UNARMED)) {
                c->reserved[0] &= (uint8_t) ~COMPOSE_LATCH_MEMORY_UNARMED;
                flags &= ~(uint32_t) (COMPOSE_LATCH_SPENT | COMPOSE_LATCH_RESUMED | COMPOSE_LATCH_LATE | COMPOSE_LATCH_OVERRUN | COMPOSE_LATCH_MISSED);
                c->overrun = 0;
            }
            uint64_t nodes = nodesAt(&pass, iv, p, phase, flags);
            if (phase == 0) {
                bool armed = ph->until == COMPOSE_PACK_NONE || nodeOn(nodes, ph->until);
                if (!armed) { // unarmed now
                    flags &= ~(uint32_t) (COMPOSE_LATCH_SPENT | COMPOSE_LATCH_RESUMED | COMPOSE_LATCH_LATE | COMPOSE_LATCH_OVERRUN | COMPOSE_LATCH_MISSED);
                    c->overrun = 0;
                }
                if (!armed || (flags & COMPOSE_LATCH_SPENT)) {
                    t = 0;
                    break;
                }
                from256 = rest256;
            } else {
                from256 = PLACE(ph);
                if (nodeOn(nodes, ph->until)) to = ph->next == COMPOSE_PACK_NONE ? 0u : ph->next;
            }
            bool begins = false;
            for (uint32_t k = 1; to == COMPOSE_PACK_NONE && e->phaseCount > k; k++) {
                if (phases[k].from == phase && nodeOn(nodes, phases[k].start)) to = k, begins = true;
            }
            // A chain that begins on an executed frame, with the trigger of one of its START holds already seen
            // (a trigger sampled with the frame: `after`): the hold takes the whole chain. This frame stays as it
            // is, Compose_endFrame engages the hold at its end and the chain begins on the first held frame. Not
            // a hold of a chain that overran: it engages no more (Compose_endFrame), and the start would be left
            // for nothing.
            for (uint32_t i = 0; begins && !held && !left && e->holdCount > i; i++) {
                const ComposePackHold* h = &iv->holds[i];
                if ((h->flags & COMPOSE_HOLD_START) && h->first == to && !(h->phases & c->overrun) && nodeOn(nodes, h->trigger) &&
                    (h->when == COMPOSE_PACK_NONE || nodeOn(nodes, h->when))) {
                    flags |= COMPOSE_LATCH_LEFT;
                    to = COMPOSE_PACK_NONE;
                    break;
                }
            }
            if (to == COMPOSE_PACK_NONE) {
                if (255u > t) t++;
                if (phase == 0) t = 0;
                break;
            }
            if (phase == 0) flags |= COMPOSE_LATCH_SPENT; // one chain an arming
            // A wait left with the arming on: the chain went on at the game's say under this arming, so it is this
            // arming's one chain, whatever dropped before. (A timed phase only counts frames: it adopts nothing.)
            else if (restArmed) c->reserved[0] &= (uint8_t) ~COMPOSE_LATCH_MEMORY_UNARMED;
        }
        phase = to;
        t = phase == 0 ? 0u : 1u;
        // The panel of the one-panel place is the chain's: read here and kept until the machine rests.
        if (phases[phase].flags & COMPOSE_PHASE_SIDE) c->side = (p->have >> e->sideProbe & 1u) && p->value[e->sideProbe] == 0.0f;
        if (phases[phase].kind == COMPOSE_PHASE_TIMED) {
            c->start256 = from256;
            entered = true;
        } else if (to == 0) {
            // Back at rest: its own step (armed or not) is the next frame's.
            break;
        }
    }
    const ComposePackPhase* ph = &phases[phase];
    int32_t edge = 0;
    bool edged = e->edgeProbe != COMPOSE_PACK_NONE && probe256(p, e->edgeProbe, cy, &edge);
    int32_t target = phase == 0 ? rest256 : PLACE(ph), lift256 = target;
#undef PLACE
    bool follows = false;
    if (ph->kind == COMPOSE_PHASE_TIMED && ph->glide != 0) {
        int32_t tt = t < ph->glide ? (int32_t) t : (int32_t) ph->glide;
        lift256 = c->start256 + floorDiv((target - c->start256) * tt, ph->glide);
        if ((ph->flags & COMPOSE_PHASE_EDGE) && edged && target >= c->start256) {
            // The edge's row on the panel is its PC row less the lift: the lift rises at least as fast as the game
            // moves the edge down, so the edge never goes down on the panel; it ends at the phase's place.
            int32_t keep = c->lift256 + (edge - c->edgePrev256);
            if (keep > lift256) lift256 = keep;
            if (lift256 > target) lift256 = target;
            follows = true;
        }
    }
    if (phase == 0) {
        c->fade[0] = 0, c->fade[1] = 0;
        c->side = 0;
    } else if (ph->kind == COMPOSE_PHASE_TIMED) {
        for (uint32_t k = 0; 2 > k; k++) {
            int32_t frames = ph->ramp[k][2];
            if (frames == 0) continue;
            int32_t tt = (int32_t) t < frames ? (int32_t) t : frames;
            int32_t a = (2 * ((int32_t) ph->ramp[k][0] * (frames - tt) + (int32_t) ph->ramp[k][1] * tt) + frames) / (2 * frames);
            c->fade[k] = (uint8_t) (k == 0 ? 255 - a : a);
        }
    }
    uint64_t nodes = nodesAt(&pass, iv, p, phase, flags);
    if (phase != 0 && nodeOn(nodes, ph->late)) flags |= COMPOSE_LATCH_LATE;
    c->phase = (uint8_t) phase;
    c->t = (uint8_t) t;
    c->flags = (uint8_t) flags;
    c->lift256 = lift256;
    if (edged) c->edgePrev256 = edge;
    *nodesOut = nodes;
    return follows ? rows256(edge) - rows256(edge - lift256) : rows256(lift256);
}

// ===[ The frame ]===

COMPOSE_COLD void Compose_frame(const ComposeInterval* interval, const ComposeSettings* settings, const ComposeProbes* probes,
                                const ComposeLatch* latch, uint32_t epoch, ComposeFrame* out) {
    const ComposeInterval* iv = interval;
    const ComposePackScene* s = iv->scene;
    const ComposePackExt* e = iv->ext;
    ComposeProbes sampled = *probes; // with each worked-out probe's value, as if it had been sampled
    ComposeLatch carried = *latch;
    bool pairFault = false;
    bool live = iv->route == COMPOSE_ROUTE_COMPOSED && !latch->ended;
    bool watch = iv->watch != COMPOSE_PACK_NONE; // a `while` scene with the stylus on: its probes on every route
    bool held = live && e != NULL && (latch->flags & COMPOSE_LATCH_HELD) != 0;
    probes = &sampled;
    out->tails = NULL; // (the caller's latched tails, installed after this frame; none on a stopped one)
    // An END probe is a fact of Compose_endFrame's point of the loop: here it is 0, but on a held frame.
    if (!held) sampled.have &= ~iv->endProbes;
    else if (iv->gatedProbes) gatePresses(iv, &sampled);
    for (uint32_t i = 0; s->probeCount > i && live; i++) {
        const ComposePackProbe* p = &iv->probes[i];
        if (p->kind != COMPOSE_PROBE_LATCHED) continue;
        uint32_t bit = 1u << p->latched;
        // Both sources from one instance; its id is the generation the value belongs to. One anchor without the
        // other, no id (0: the runtime did not say whose they are) or two ids is not a sample of one instance: a
        // value held or dropped on it would be a guess about which instance this is, so the frame is refused.
        uint32_t id = sampled.instance[p->prevProbe];
        bool prev = (sampled.have & BIT64(p->prevProbe)) != 0, fast = (sampled.have & BIT64(p->speedProbe)) != 0;
        if (prev != fast || (prev && (id == 0 || sampled.instance[p->speedProbe] != id))) pairFault = true;
        bool alive = prev && fast && !pairFault;
        sampled.have &= ~BIT64(i);
        sampled.value[i] = 0.0f;
        sampled.instance[i] = 0;
        if ((carried.held & bit) && (!alive || carried.instance[p->latched] != id)) {
            // The instance it was taken from is gone, or another is in its place: the value goes with it.
            carried.held = (uint8_t) (carried.held & ~bit);
            carried.value[p->latched] = 0.0f;
            carried.instance[p->latched] = 0;
        }
        if (!alive) continue;
        if (!(carried.held & bit)) {
            float speed = sampled.value[p->speedProbe];
            if (!(speed >= p->atLeast)) continue;
            carried.value[p->latched] = sampled.value[p->prevProbe] + (float) p->steps * speed;
            carried.instance[p->latched] = id;
            carried.held |= (uint8_t) bit;
        }
        sampled.have |= BIT64(i);
        sampled.value[i] = carried.value[p->latched];
    }
    if (settings->layout != iv->layout || settings->gamePanel != iv->askedPanel || settings->touch != iv->touch ||
        settings->portCount[COMPOSE_PANEL_TOP] > COMPOSE_MAX_PORT || settings->portCount[COMPOSE_PANEL_BOTTOM] > COMPOSE_MAX_PORT) {
        frameStop(out, iv, epoch, COMPOSE_FRAME_END);
        return;
    }
    // The view, and the scales made from it: a view so small that a scale or its reciprocal is not a usable number
    // would place nothing.
    float cx = probes->viewW / 320.0f, cy = probes->viewH / 240.0f;
    if (!(probes->viewW > 0.0f && probes->viewW <= 16777216.0f && probes->viewH > 0.0f && probes->viewH <= 16777216.0f &&
          probes->viewX >= -16777216.0f && probes->viewX <= 16777216.0f && probes->viewY >= -16777216.0f && probes->viewY <= 16777216.0f &&
          cx > 0.0f && cy > 0.0f && 1.0f / cx <= 16777216.0f && 1.0f / cy <= 16777216.0f)) {
        frameStop(out, iv, epoch, COMPOSE_FRAME_VIEW);
        return;
    }
    bool composed = live;
    bool ended = latch->ended != 0;
    uint8_t panel = iv->gamePanel;
    // The stylus's whole frame: every frame of a TOUCH interval, and a `while` scene's frames where it holds.
    bool whole = iv->wholeAlways;
    if (composed || watch) {
        // (a held frame has the samples Compose_endFrame was given: the END ones of the port's own too)
        if (probes->version != iv->probeVersion || probes->fault != 0 || (probes->have & iv->namedProbes) != iv->namedProbes ||
            (held && (probes->have & iv->endNamed) != iv->endNamed) || pairFault) {
            frameStop(out, iv, epoch, COMPOSE_FRAME_PROBE);
            return;
        }
        // The worked-out probes. An END one is Compose_endFrame's: here it reads 0, but on a held frame, where it is
        // worked out over the samples the caller gave there (its latch as that call left it).
        if (e != NULL) workProbes(iv, &sampled, &carried, held ? iv->workedProbes : iv->workedProbes & ~iv->endProbes, !held, cy);
        if (iv->guard != COMPOSE_PACK_NONE) {
            float value = probes->value[iv->guard];
            if ((probes->have & BIT64(iv->guard)) && !(value >= -FLT_MAX && value <= FLT_MAX)) {
                frameStop(out, iv, epoch, COMPOSE_FRAME_PROBE);
                return;
            }
            if (!(probes->have & BIT64(iv->guard)) || value == 0.0f) {
                // The port owns this frame. No writes or touch mapping come from the composer.
                frameStop(out, iv, epoch, COMPOSE_FRAME_OK);
                return;
            }
        }
        if (whole || (watch && (probes->have & BIT64(iv->watch)) && probes->value[iv->watch] != 0.0f)) {
            whole = true, composed = false, panel = COMPOSE_PANEL_BOTTOM; // the identity on the bottom panel, either route
        }
    }
    if (composed) {
        if (s->endProbe != COMPOSE_PACK_NONE && (probes->have & BIT64(s->endProbe)) && probes->value[s->endProbe] != 0.0f) {
            if (iv->nextStage) {
                frameStop(out, iv, epoch, COMPOSE_FRAME_STAGE);
                return;
            }
            composed = false, ended = true;
        }
    }
    // The split's state steps on a whole frame of a split interval as on any other of its frames: the lift, the
    // phases and the rows' `on`. Only the picture is the identity's: the next frame that is
    // not whole comes back to the split as it would have been.
    bool stepped = composed || (whole && live && !ended);
    // A port rectangle that has come to lie in a reader's pixels since the admission ends the interval, before this
    // frame's first write: the next admission refuses it.
    if (portSpoils(s, iv->templates, iv->placements, iv->observers, iv->whens, settings, composed, iv->bounded != 0, panel) >= 0) {
        frameStop(out, iv, epoch, COMPOSE_FRAME_END);
        return;
    }
    memset(out, 0, sizeof *out);
    ComposeFrame* f = out;
    f->status = COMPOSE_FRAME_OK;
    f->epoch = epoch;
    f->route = composed ? COMPOSE_ROUTE_COMPOSED : COMPOSE_ROUTE_ORIGINAL;
    f->gamePanel = panel;
    f->panels = 0;
    f->reason = whole ? (uint8_t) COMPOSE_ORIGINAL_TOUCH : 0u;
    f->hingeRows = (uint8_t) iv->caps.hingeRows;
    f->observerCount = s->observerCount;
    f->interval = iv;
    f->groupTop = iv->groupTop;
    f->viewX = probes->viewX, f->viewY = probes->viewY;
    f->cx = cx, f->cy = cy;
    f->icx = 1.0f / f->cx, f->icy = 1.0f / f->cy;
    f->viewR = probes->viewX + probes->viewW, f->viewB = probes->viewY + probes->viewH;
    f->alpha[0] = 255, f->alpha[1] = 0;
    for (uint32_t p = 0; COMPOSE_PANELS > p; p++) {
        ComposeWindow* w = &f->window[p];
        w->active = (composed && !iv->gameOnly) || p == panel; // ENTRY_BELOW: the other panel is the port's
        f->panels |= (uint8_t) (w->active << p);
        w->game = iv->caps.game[p];
        w->portCount = w->active ? settings->portCount[p] : 0;
        for (uint32_t k = 0; w->portCount > k; k++) w->port[k] = settings->port[p][k];
        f->clips[p] = iv->caps.game[p]; // clip 0 and 1: each panel's whole game rectangle
    }
    f->clipCount = COMPOSE_PANELS;
    f->pass.op = COMPOSE_OP_PASS;
    f->pass.placement = COMPOSE_PLACEMENT_DYNAMIC;
    f->pass.alpha = 255;

    FrameBuild b = {f, iv, probes, 0, iv->caps.hingeRows, false, false, -1, 0, false, false};
    int32_t lift = 0;
    uint64_t nodes = 0;
    if (stepped) {
        lift = s->lift;
        // "layer" lifts up only (its menu touch map's lifted rows end at seam - lift); "tall" takes either sign.
        if (s->liftProbe != COMPOSE_PACK_NONE &&
            (!probeRows(probes, s->liftProbe, COMPOSE_LIFT_ROWS, &lift) || (0 > lift && !(s->flags & COMPOSE_SCENE_TALL)))) {
            frameStop(out, iv, epoch, COMPOSE_FRAME_PROBE);
            return;
        }
        if (e == NULL) lift = bandLift(s, NULL, lift);
        if (e != NULL) {
            if (e->liftRow != COMPOSE_PACK_NONE) {
                lift = frameRow(&b, e->liftRow) - e->liftGap;
                if (0 > lift) lift = 0;
            }
            lift = stepPhases(iv, probes, &carried, lift, held, cy, &nodes);
            if (-COMPOSE_LIFT_ROWS > lift || lift > COMPOSE_LIFT_ROWS || (0 > lift && !(s->flags & COMPOSE_SCENE_TALL))) {
                frameStop(out, iv, epoch, COMPOSE_FRAME_FAULT);
                return;
            }
            lift = bandLift(s, e, lift);
            // The one-panel place on the top panel: the frame rides there, ROWS + the hinge's rows up the stacked
            // column over the glide of the phase that goes to it, and back over the glide of the one that leaves.
            const ComposePackPhase* ph = &iv->phases[carried.phase];
            uint32_t one = ph->flags & (COMPOSE_PHASE_ONE | COMPOSE_PHASE_ONE_FROM);
            if (carried.side && one != 0) {
                int32_t full = (ROWS + b.hinge) * 256, glide = ph->glide != 0 ? ph->glide : 1;
                int32_t from = (one & COMPOSE_PHASE_ONE_FROM) ? full : 0, to = (one & COMPOSE_PHASE_ONE) ? full : 0;
                b.ride = rows256(from + floorDiv((to - from) * (carried.t < glide ? (int32_t) carried.t : glide), glide));
                b.top = true;
                b.place = b.ride == ROWS + b.hinge;
                lift += b.ride; // the arena's pieces ride by their lift
            }
            f->phase = carried.phase;
            f->phaseT = carried.t;
            f->alpha[0] = (uint8_t) (255 - carried.fade[0]);
            f->alpha[1] = carried.fade[1];
            f->held = held;
            f->nodes = nodes;
        }
    }
    b.lift = lift;
    f->splitLift = lift, f->splitRide = b.ride;
    f->splitTop = b.top, f->splitPlace = b.place;
    f->stepped = stepped;
    // The entrants' projection is the composed frame's at lift 0 (the A''' trial's scope: its rows are the stream's
    // at the hinge, with no arena lifted over them).
    f->entryRows = composed && iv->entryCount != 0 && lift == 0;
    f->reactCount = 0; // filled by the caller only after this frame has its entry rows
    f->probeHave = probes->have;
    for (uint32_t i = 0; s->probeCount > i; i++) f->probe[i] = (probes->have & BIT64(i)) ? probes->value[i] : 0.0f;

    // ORIGINAL keeps only the identity and the fill: every draw resolves to one of the two.
    uint32_t placements = composed ? s->placementCount : 2u;
    uint32_t gatedMaps = 0;
    for (uint32_t i = 0; placements > i; i++) {
        const ComposePackPlacement* src = &iv->placements[i];
        ComposePlacement* pl = &f->placements[i];
        pl->first = f->pieceCount;
        pl->stay = src->stay;
        b.group = -1;
        PlacementSink sink = {pl, (uint8_t) i, NULL, -1, false};
        buildPlacement(&b, src, panel, &sink);
        for (uint32_t k = 0; pl->count > k; k++) {
            if ((f->pieces[pl->first + k].flags & COMPOSE_PIECE_GATED) && f->pieceMap[pl->first + k] != COMPOSE_NO_MAP)
                gatedMaps |= 1u << f->pieceMap[pl->first + k];
        }
    }
    f->placementCount = (uint8_t) placements;
    // One call, one blend a pixel: two translated pieces of a placement that come to one panel this frame must not
    // have a pixel of it in common, whatever their offsets (two offsets blend two of the call's pixels there). A
    // piece under full alpha is not counted: a fading copy over a whole one is the declared fade (the builder has
    // proved the phases where both are whole).
    for (uint32_t i = 0; placements > i; i++) {
        const ComposePiece* first = &f->pieces[f->placements[i].first];
        for (uint32_t j = 1; f->placements[i].count > j; j++) {
            for (uint32_t k = 0; j > k; k++) {
                if (first[j].op == COMPOSE_OP_TRANSLATE && first[k].op == COMPOSE_OP_TRANSLATE && first[j].panel == first[k].panel &&
                    first[j].panel < COMPOSE_PANELS && first[j].alpha == 255 && first[k].alpha == 255 &&
                    first[j].clipRect.y0 < first[k].clipRect.y1 && first[k].clipRect.y0 < first[j].clipRect.y1 &&
                    first[j].clipRect.x0 < first[k].clipRect.x1 && first[k].clipRect.x0 < first[j].clipRect.x1)
                    b.fault = true;
            }
        }
    }
    if (composed && e != NULL && e->groupPlacement != COMPOSE_PACK_NONE) {
        // Where a run of the group target goes: the group plane's own whole copies, each that fades this frame.
        const ComposePackPlacement* g = &iv->placements[e->groupPlacement];
        for (uint32_t k = 0; g->count > k; k++) {
            const ComposePackTemplate* t = &iv->templates[g->first + k];
            uint32_t channel = t->channel & COMPOSE_CHANNEL_MASK;
            float dy;
            ComposeRect clip;
            if (channel == 0 || !(t->channel & COMPOSE_CHANNEL_GROUP) || f->alpha[channel - 1u] == 0 || f->alpha[channel - 1u] == 255) continue;
            if (t->flags & (b.top ? COMPOSE_TEMPLATE_NOT_TOP : COMPOSE_TEMPLATE_TOP_ONLY)) continue;
            if (!f->window[t->panel].active || !templatePlace(&b, t, t->panel, &dy, &clip)) continue;
            ComposePiece* p = &f->group[f->groupCount];
            p->panel = t->panel;
            p->copy = (uint8_t) k;
            p->op = COMPOSE_OP_TRANSLATE;
            p->geom = t->geom;
            p->clip = clipFor(&b, &clip);
            p->flags = 0;
            p->placement = e->groupPlacement;
            p->alpha = f->alpha[channel - 1u];
            p->dx = (float) (iv->caps.game[t->panel].x0 + planeDx(iv, t));
            p->dy = dy;
            p->clipRect = clip;
            f->groupChannel[f->groupCount++] = (uint8_t) (1u << (channel - 1u));
        }
    }
    if (stepped) {
        // (on a whole frame too: what the rows say of this frame is the split's state, which the identity's draws
        // do not read: Compose_resolve answers them with placement 0)
        int32_t lineRow = e != NULL && e->lineRow != COMPOSE_PACK_NONE ? frameRow(&b, e->lineRow) : 0;
        for (uint32_t i = 0; s->resolverCount > i; i++) {
            const ComposePackResolver* r = &iv->resolvers[i];
            bool on = true;
            if (r->flags & (COMPOSE_RESOLVER_WHEN | COMPOSE_RESOLVER_WHEN_NOT)) {
                on = (probes->have & BIT64(r->whenProbe)) != 0;
                if (on) on = (probes->value[r->whenProbe] != 0.0f) == ((r->flags & COMPOSE_RESOLVER_WHEN) != 0);
            } else if (r->flags & COMPOSE_RESOLVER_NODE) {
                on = (nodes >> r->whenProbe & 1u) != 0;
            }
            f->line[i][0] = probes->viewY + f->cy * (float) ((r->flags & COMPOSE_RESOLVER_AT_LINE) ? lineRow : r->at);
            f->line[i][1] = probes->viewY + f->cy * (float) ((r->flags & COMPOSE_RESOLVER_PAST_LINE) ? lineRow : r->past);
            if (r->kind == COMPOSE_KIND_COVER) f->line[i][0] = r->slack;
            if (r->kind == COMPOSE_KIND_TWO_ENDPOINT && on) {
                on = (probes->have & BIT64(r->fromProbe)) && (probes->have & BIT64(r->toProbe));
                if (on) {
                    float from = 0.0f, to = 0.0f;
                    ComposeRect unused;
                    const ComposePackTemplate* tf = &iv->templates[r->fromTemplate];
                    const ComposePackTemplate* tt = &iv->templates[r->toTemplate];
                    templatePlace(&b, tf, tf->panel, &from, &unused);
                    templatePlace(&b, tt, tt->panel, &to, &unused);
                    on = Compose_twoTerms(probes->value[r->fromProbe], probes->value[r->toProbe], probes->viewY, f->cy,
                                          stackedOffset(tf, from, b.hinge), stackedOffset(tt, to, b.hinge), f->two[r->two]);
                }
            }
            f->on[i] = on;
        }
    }
    if (composed) {
        for (uint32_t i = 0; s->observerCount > i; i++) {
            // An observer whose plane follows a probe reads through its `whens` piece in a frame where the probe is
            // sampled and not 0: the test a COMPOSE_RESOLVER_WHEN row makes of this same frame's value (above).
            uint32_t own = iv->observers[i].template;
            if (iv->observersWhen & (1u << i)) {
                const ComposePackObserverWhen* w = &iv->whens[i];
                if ((probes->have & BIT64(w->probe)) && probes->value[w->probe] != 0.0f) own = w->template;
            }
            const ComposePackTemplate* t = &iv->templates[own];
            float dy;
            ComposeRect clip;
            if (templatePlace(&b, t, t->panel, &dy, &clip)) f->observerMap[i] = 1u << mapFor(&b, t->panel, planeDx(iv, t), dy, &clip);
            if (s->liftProbe != COMPOSE_PACK_NONE && t->dyLift != 0) f->observersMoving |= (uint8_t) (1u << i);
            if (iv->observers[i].flags & COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS) f->observersRuntime |= (uint8_t) (1u << i);
            // A map a waiting copy writes under does not hold every draw PC's image has: no read is answered from it.
            if (f->observerMap[i] & gatedMaps) f->observerMap[i] = 0;
        }
        // The touch maps read one plane back: the scene's touch plane, or the arena's. The layer arena has the
        // release line's two (z_battletouch.c). `touch` is the box's mapping on every row: a defence's pen steers
        // the SOUL by it, so its target never jumps as the pen crosses the seam, and a tap is a tap anywhere.
        // `touchMenu` is a menu's: the lifted rows down to seam - lift, the HUD's rows from the seam down in place,
        // and no hit between (the arena's lifted piece is shown there, and no menu target is).
        const ComposeRect* game = &iv->caps.game[COMPOSE_PANEL_BOTTOM];
        if (s->touch == COMPOSE_PACK_NONE) {
            if (s->flags & COMPOSE_SCENE_TALL) {
                // (a frame that rides: the arena's rows and the HUD's are the ride's rows up, as their pieces are)
                addRegion(&f->touch, game, 0, s->seam - b.ride, -lift);
                addRegion(&f->touch, game, s->seam - b.ride, ROWS - b.ride, -b.ride);
            } else {
                addRegion(&f->touch, game, 0, ROWS, -lift);
                addRegion(&f->touchMenu, game, 0, s->seam - lift, -lift);
                addRegion(&f->touchMenu, game, s->seam, ROWS, 0);
            }
        } else if (s->touch != COMPOSE_TOUCH_OFF) {
            float dy;
            ComposeRect clip;
            const ComposePackTemplate* t = &iv->templates[s->touch];
            if (templatePlace(&b, t, COMPOSE_PANEL_BOTTOM, &dy, &clip)) {
                addRegion(&f->touch, &clip, clip.y0, clip.y1, (int32_t) dy);
                f->touch.region[0].dx = (float) (game->x0 + planeDx(iv, t));
            }
        }
    } else if (panel == COMPOSE_PANEL_BOTTOM) {
        addRegion(&f->touch, &iv->caps.game[COMPOSE_PANEL_BOTTOM], 0, ROWS, 0);
    }
    if (f->touchMenu.count == 0) f->touchMenu = f->touch; // every other space: one map
    for (uint32_t i = 0; s->observerCount > i; i++) {
        f->observerRows[i][0] = (uint16_t) iv->observers[i].row0;
        f->observerRows[i][1] = (uint16_t) iv->observers[i].row1;
    }
    if (b.fault || b.probeFault) {
        frameStop(out, iv, epoch, b.fault ? COMPOSE_FRAME_FAULT : COMPOSE_FRAME_PROBE);
        return;
    }
    frameUniform(f);
    f->touch.id = f->touchMenu.id = epoch;
    uint32_t key = 2166136261u;
    for (uint32_t i = 0; f->mapCount > i; i++) {
        if (f->mapDx[i]) {
            key = (key ^ (uint16_t) f->mapDx[i]) * 16777619u;
            key = (key ^ (uint16_t) f->mapRect[i].x0) * 16777619u;
            key = (key ^ (uint16_t) f->mapRect[i].x1) * 16777619u;
        }
        key = (key ^ f->mapPanel[i]) * 16777619u;
        key = (key ^ (uint32_t) (int32_t) f->mapDy[i]) * 16777619u;
        key = (key ^ (uint32_t) (uint16_t) f->mapRect[i].y0) * 16777619u;
        key = (key ^ (uint32_t) (uint16_t) f->mapRect[i].y1) * 16777619u;
    }
    // An observer whose plane follows a probe: which plane it reads through is part of the key, so what was written
    // before the probe changed is no map's of its read (MOVED until the next clear, as a moving observer's).
    for (uint32_t i = 0; s->observerCount > i; i++) {
        if (iv->observersWhen & (1u << i)) key = (key ^ f->observerMap[i]) * 16777619u;
    }
    f->mapKey = key;
    f->next = carried;
    f->next.epoch = epoch;
    f->next.lift = (int16_t) lift;
    f->next.ended = ended;
}

// The first phase of a hold's chain would begin now: the machine is where its start is tested, and the start holds
// over these probes. `phase`, `t`, `flags`: the latch's, as the step that tests the start will have them.
// A timed phase that has shown its last frame goes on to its successor in that step, and a wait (not rest) tests its
// starts in the same step (stepPhases), so the start is tested there (rev 19, G140: the box's descent
// ended on the frame the attack was next, and the attack's hold was tested against the descent, a Step late).
COMPOSE_COLD static bool chainPending(const ComposeInterval* iv, const ComposePackHold* h, const ComposeProbes* p, uint32_t phase, uint32_t t,
                                      uint32_t flags) {
    const ComposePackPhase* was = &iv->phases[phase];
    if (was->kind == COMPOSE_PHASE_TIMED && t >= was->frames && was->next != COMPOSE_PACK_NONE && was->next != 0 &&
        iv->phases[was->next].kind == COMPOSE_PHASE_WAIT)
        phase = was->next;
    const ComposePackPhase* first = &iv->phases[h->first];
    if (phase != first->from) return false;
    uint64_t nodes = evalNodes(iv, p, phase, flags);
    if (phase == 0) {
        const ComposePackPhase* rest = &iv->phases[0];
        if ((flags & COMPOSE_LATCH_SPENT) || !(rest->until == COMPOSE_PACK_NONE || nodeOn(nodes, rest->until))) return false;
    } else if (nodeOn(nodes, iv->phases[phase].until)) {
        return false; // the wait is over: its own successor comes, not this chain
    }
    for (uint32_t k = 1; iv->ext->phaseCount > k; k++) {
        if (iv->phases[k].from == phase && nodeOn(nodes, iv->phases[k].start)) return k == h->first; // the first in order wins
    }
    return false;
}

// The game is not held this pass, whatever the latch says: a hold in force ends here with its chain unfinished, as
// one that passed its limit (the Step that runs now is no held frame's, and its chain's holds engage no more).
COMPOSE_COLD static uint32_t holdBreak(const ComposeInterval* iv, ComposeLatch* next) {
    if (!(next->flags & COMPOSE_LATCH_HELD)) return 0;
    uint32_t flags = (next->flags & ~(uint32_t) COMPOSE_LATCH_HELD) | COMPOSE_LATCH_RESUMED;
    if (iv != NULL && iv->ext != NULL && iv->ext->holdCount > next->hold) {
        const ComposePackHold* h = &iv->holds[next->hold];
        flags |= COMPOSE_LATCH_OVERRUN | ((h->flags & COMPOSE_HOLD_PRESS) ? COMPOSE_LATCH_EXPECT : 0u);
        next->overrun = (uint16_t) (next->overrun | h->phases); // its chain: as a hold that passed its limit
    }
    next->flags = (uint8_t) flags;
    next->holdT = 0;
    return 0;
}

COMPOSE_COLD uint32_t Compose_endFrame(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next) {
    *next = frame->next;
    const ComposeInterval* iv = frame->interval;
    if (frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED || iv == NULL || iv->ext == NULL)
        return holdBreak(iv, next);
    // A sampler that failed, and a probe of the port's own that is not there: no latch steps, no hold engages and
    // none goes on.
    if (probes->version != iv->probeVersion || probes->fault != 0 || (probes->have & iv->endNamed) != iv->endNamed)
        return holdBreak(iv, next);
    const ComposePackExt* e = iv->ext;
    // The probes as sampled now, with the worked-out kinds as the frame had them (they step with the game's Step),
    // but the END ones: those are worked out here, over these samples, and their latches step here, once per
    // executed frame (a held frame's pass has run no Step since the last).
    ComposeProbes p = *probes, met;
    uint64_t ends = iv->workedProbes & iv->endProbes;
    for (uint32_t i = 0; iv->scene->probeCount > i; i++) {
        if (iv->probes[i].kind != COMPOSE_PROBE_LATCHED && !(iv->workedProbes & ~ends & BIT64(i))) continue;
        p.have = (p.have & ~BIT64(i)) | (frame->probeHave & BIT64(i));
        p.value[i] = frame->probe[i];
    }
    if (iv->gatedProbes) gatePresses(iv, &p);
    if (ends) workProbes(iv, &p, next, ends, !frame->held, 1.0f);
    if (e->holdCount == 0) return holdBreak(iv, next); // (an END latch steps in a scene without holds too)
    met = p; // ... and with every PRESENTATION probe taken as met
    for (uint32_t i = 0; iv->scene->probeCount > i; i++) {
        if (iv->presentProbes & BIT64(i)) met.have |= BIT64(i), met.value[i] = 1.0f;
    }
    uint32_t phase = next->phase, t = next->t, released = COMPOSE_PACK_NONE;
    const ComposePackPhase* ph = &iv->phases[phase];
    if (next->flags & COMPOSE_LATCH_HELD) {
        const ComposePackHold* h = &iv->holds[e->holdCount > next->hold ? next->hold : 0];
        bool covered = (h->phases >> phase & 1u) != 0, keep, overran = false;
        if (covered) {
            // Until its last covered phase has shown its last frame.
            keep = !(t >= ph->frames && !(ph->next != COMPOSE_PACK_NONE && (h->phases >> ph->next & 1u)));
        } else {
            // The chain has not begun: only an UNFINISHED hold waits for it (for a PRESENTATION probe).
            keep = (h->flags & COMPOSE_HOLD_UNFINISHED) && chainPending(iv, h, &met, phase, t, next->flags);
            if (!keep && (h->flags & COMPOSE_HOLD_START)) overran = true; // its chain never began
        }
        if (keep && next->holdT >= h->limit) keep = false, overran = true;
        if (overran) {
            // Its chain's holds engage no more. Each chain that overran is kept: one remembered chain would be
            // forgotten when another's hold overran, and two stalled chains would cost a limit a Step in turn.
            next->flags |= COMPOSE_LATCH_OVERRUN;
            next->overrun |= h->phases;
        }
        if (keep) {
            next->holdT++;
            return COMPOSE_END_HOLD;
        }
        next->flags = (uint8_t) ((next->flags & ~COMPOSE_LATCH_HELD) | COMPOSE_LATCH_RESUMED | ((h->flags & COMPOSE_HOLD_PRESS) ? COMPOSE_LATCH_EXPECT : 0));
        next->holdT = 0;
        // A press hold's release lets the press's Step run: the frame after it reads what the press did (EXPECT), and
        // no other hold takes that Step. Any other release falls through: a hold whose chain begins at the Step this
        // release lets run (G140: the attack next as the descent's wait ends) engages now, before it, and not on the
        // frame after, when its trigger is gone and the chain has begun with no hold (LATE). The hold that released
        // is left out: it does not engage again on its own release.
        if (h->flags & COMPOSE_HOLD_PRESS) return 0;
        released = (uint32_t) (h - iv->holds);
    }
    uint64_t nodes = evalNodes(iv, &p, phase, next->flags);
    const ComposePackHold* last = &iv->holds[e->holdCount > next->hold ? next->hold : 0];
    if (next->flags & COMPOSE_LATCH_EXPECT) {
        // The frame after a press hold: the Step the press went to has run and drawn. What the press was to do is
        // so now (the game's state here), or the Step after this one does it (a probe that says so).
        next->flags &= (uint8_t) ~COMPOSE_LATCH_EXPECT;
        if (last->expect != COMPOSE_PACK_NONE && !nodeOn(nodes, last->expect)) next->flags |= COMPOSE_LATCH_MISSED;
    }
    // A hold that passed its limit: no hold of its chain engages again until the machine has been unarmed at rest
    // (a chain that cannot finish would be held for its limit before every Step).
    uint32_t then = next->flags, spent = next->overrun;
    // The frame that came back to rest from a chain rest was unarmed in (COMPOSE_LATCH_MEMORY_UNARMED; rest has not
    // stepped since): what is armed now is a new arming. Whether its chain would begin is read with the flags as
    // rest's next step will leave them (`then`), or a trigger that shows on this frame alone would find the old
    // arming's SPENT and the chain would run with no hold.
    if (phase == 0 && (next->reserved[0] & COMPOSE_LATCH_MEMORY_UNARMED)) {
        then &= ~(uint32_t) (COMPOSE_LATCH_SPENT | COMPOSE_LATCH_RESUMED | COMPOSE_LATCH_LATE | COMPOSE_LATCH_OVERRUN | COMPOSE_LATCH_MISSED);
        spent = 0;
        nodes = evalNodes(iv, &p, phase, then);
    }
    for (uint32_t i = 0; e->holdCount > i; i++) {
        const ComposePackHold* h = &iv->holds[i];
        if (i == released || !nodeOn(nodes, h->trigger) || (h->when != COMPOSE_PACK_NONE && !nodeOn(nodes, h->when)) ||
            (h->phases & spent))
            continue;
        bool covered = (h->phases >> phase & 1u) != 0, engage;
        if (h->flags & COMPOSE_HOLD_UNFINISHED) {
            engage = covered ? !(t >= ph->frames && !(ph->next != COMPOSE_PACK_NONE && (h->phases >> ph->next & 1u))) : chainPending(iv, h, &met, phase, t, then);
        } else {
            engage = (phase == h->first && t == 1) || chainPending(iv, h, &p, phase, t, then);
        }
        if (!engage) continue;
        next->flags = (uint8_t) ((next->flags | COMPOSE_LATCH_HELD) & ~COMPOSE_LATCH_EXPECT);
        next->hold = (uint8_t) i;
        next->holdT = 1;
        return COMPOSE_END_HOLD;
    }
    return 0;
}

COMPOSE_COLD uint32_t Compose_repeatCopies(const ComposeFrame* frame, const ComposePiece* piece, const float callRows[2],
                                           ComposeRepeatCopy* out) {
    uint32_t period = Compose_repeatPeriod(frame, piece);
    return period == 0 ? 0u : Compose_repeatDraws(piece, period, frame->hingeRows, callRows[0], callRows[1], out);
}

COMPOSE_COLD bool Compose_groupRows(const ComposeInterval* interval, int32_t rows[2]) {
    bool has = interval != NULL && interval->ext != NULL && interval->ext->groupPlacement != COMPOSE_PACK_NONE;
    rows[0] = has ? interval->groupTop : 0;
    rows[1] = has ? ROWS : 0;
    return has;
}

COMPOSE_COLD uint32_t Compose_groupPieces(const ComposeFrame* frame, uint32_t mask, const ComposeRect* bounds, ComposePiece* out,
                                          ComposeRect* source) {
    uint32_t n = 0;
    ComposeRect hull = {0, 0, 0, 0};
    for (uint32_t k = 0; frame->groupCount > k && COMPOSE_MAX_GROUP > k; k++) {
        if (!(frame->groupChannel[k] & mask)) continue;
        ComposePiece p = frame->group[k];
        int32_t dx = (int32_t) p.dx, dy = (int32_t) p.dy;
        // The run's rectangle through this copy's map, inside the copy's rows.
        int32_t x0 = bounds->x0 + dx, y0 = bounds->y0 + dy, x1 = bounds->x1 + dx, y1 = bounds->y1 + dy;
        if (x0 < p.clipRect.x0) x0 = p.clipRect.x0;
        if (y0 < p.clipRect.y0) y0 = p.clipRect.y0;
        if (x1 > p.clipRect.x1) x1 = p.clipRect.x1;
        if (y1 > p.clipRect.y1) y1 = p.clipRect.y1;
        if (x0 >= x1 || y0 >= y1) continue;
        p.clipRect = (ComposeRect) {(int16_t) x0, (int16_t) y0, (int16_t) x1, (int16_t) y1};
        ComposeRect pc = {(int16_t) (x0 - dx), (int16_t) (y0 - dy), (int16_t) (x1 - dx), (int16_t) (y1 - dy)};
        if (n == 0) hull = pc;
        if (pc.x0 < hull.x0) hull.x0 = pc.x0;
        if (pc.y0 < hull.y0) hull.y0 = pc.y0;
        if (pc.x1 > hull.x1) hull.x1 = pc.x1;
        if (pc.y1 > hull.y1) hull.y1 = pc.y1;
        out[n++] = p;
    }
    *source = hull;
    return n;
}
// ===[ One draw ]===

// No piece of the draw is left. Outside the PC image altogether: PC's image does not have the draw either, under
// any map. Else the maps stay the placement's own, every one: the draw is in PC's image and outside each of them.
COMPOSE_COLD void Compose_culledWhole(ComposeResolved* out, float l, float t, float r, float b) {
    out->status = COMPOSE_RESOLVED_CULLED;
    if (!(r > 0.0f) || !(l < 320.0f) || !(b > 0.0f) || !(t < (float) ROWS)) out->maps = 0;
}

// The pieces an ACTUAL box can reach: compose_cull.h's Compose_cullBody, the body a producer compiles too (rev 18,
// narrow 4b). This copy is the composer's one call site of it, so the hot section keeps its single-caller code.
COMPOSE_HOT __attribute__((noinline)) static void cullPieces(const ComposeFrame* f, const ComposeOperands* o, const ComposePiece* src,
                                                             const uint8_t* map, uint32_t count, ComposeResolved* out) {
    Compose_cullBody(f, o, src, map, count, out);
}

// The pieces of a draw whose resolver extends (rare; compose.h, "cull"): the backend adds geometry whose reach the
// composer does not know, so no piece is dropped for lying outside the call's own box. That box still says which
// pieces the composer tested (the others stay UNCULLED) and what the draw lands on: a GATED piece waits as in
// cullPieces, and the draw lands when the call's own box is whole on a LANDS piece it reaches.
COMPOSE_COLD static void keepExtended(const ComposeFrame* f, const ComposeOperands* o, const ComposePiece* src, const uint8_t* map,
                                      uint32_t count, ComposeResolved* out) {
    float l = (o->bounds[0] - f->viewX) * f->icx, t = (o->bounds[1] - f->viewY) * f->icy;
    float r = (o->bounds[2] - f->viewX) * f->icx, b = (o->bounds[3] - f->viewY) * f->icy;
    uint32_t n = 0, maps = 0;
    uint32_t gate = o->landed ? 0u : COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS << 5;
    for (uint32_t i = 0; count > i; i++) {
        const ComposePiece* p = &src[i];
        uint32_t own = p->flags & gate;
        if (own != 0 && (p->flags & COMPOSE_PIECE_SELF) != COMPOSE_PIECE_SELF) continue;
        bool reached = !(p->op == COMPOSE_OP_TRANSLATE &&
                         (!(r + p->dx > (float) p->clipRect.x0) || !(l + p->dx < (float) p->clipRect.x1) ||
                          !(b + p->dy > (float) p->clipRect.y0) || !(t + p->dy < (float) p->clipRect.y1)));
        // (its own landing piece: kept only by a box whole on it)
        if (own && !(reached && p->op == COMPOSE_OP_TRANSLATE && !(t + p->dy < (float) p->clipRect.y0))) continue;
        if (&out->own[n] != p) out->own[n] = *p;
        if (reached) {
            out->own[n].flags = (uint8_t) (p->flags & ~COMPOSE_PIECE_UNCULLED);
            if (p->op == COMPOSE_OP_TRANSLATE && !(t + p->dy < (float) p->clipRect.y0)) gate &= ~((uint32_t) p->flags << 5);
        }
        if (map != NULL && map[i] != COMPOSE_NO_MAP) maps |= 1u << map[i];
        n++;
    }
    out->pieces = out->own;
    out->count = (uint8_t) n;
    out->landed = !(gate >> 8);
    if (n == 0) Compose_culledWhole(out, l, t, r, b);
    else if (map != NULL) out->maps = maps;
}

// A draw of a placement with REPEAT pieces whose bounds are not ACTUAL (rare): a piece's copies are worked out from
// the call's rows, which such bounds do not give, so the composer reports COMPOSE_WRITE_REFUSED for every REPEAT
// piece of the draw and answers the others. PC's image has the call's rows
// that no panel shows: LOST too, and CULLED when no piece is left. (A row that extends never places one: sceneOk.)
COMPOSE_COLD static void refuseRepeat(ComposeResolved* out) {
    uint32_t n = 0;
    for (uint32_t i = 0; out->count > i; i++) {
        ComposePiece p = out->pieces[i];
        if (!(p.flags & COMPOSE_PIECE_REPEAT)) out->own[n++] = p;
    }
    if (n == out->count) return;
    out->writes |= COMPOSE_WRITE_REFUSED | COMPOSE_WRITE_LOST;
    out->pieces = out->own;
    out->count = (uint8_t) n;
    if (n == 0) out->status = COMPOSE_RESOLVED_CULLED;
}

// A draw of a placement with GATED pieces whose bounds are not ACTUAL (rare): nothing says where it lands, so the
// pieces follow the instance's bit alone. (Its REPEAT pieces are refused first.)
COMPOSE_COLD static void gateUnbounded(const ComposeOperands* o, ComposeResolved* out) {
    if (out->writes & COMPOSE_WRITE_REPEATS) refuseRepeat(out);
    if (!(out->writes & COMPOSE_WRITE_GATED)) return;
    if (o->landed) return;
    uint32_t n = 0;
    for (uint32_t i = 0; out->count > i; i++) {
        ComposePiece p = out->pieces[i];
        if (!(p.flags & COMPOSE_PIECE_GATED)) out->own[n++] = p;
    }
    out->pieces = out->own;
    out->count = (uint8_t) n;
    if (n == 0) out->status = COMPOSE_RESOLVED_CULLED;
}

// A chain copy's spread across the chain (two_endpoint `chain`, which runs down from `from` to `to`: across is x),
// native pixels in [-3, 3): a hash of the call's position (which the game's own random offsets already move every
// Draw) and the copy's number. No game random number is drawn, and the same call gives the same spread, so a run
// repeats itself.
COMPOSE_COLD static int32_t chainSpread(const ComposeOperands* o, int32_t copy) {
    uint32_t x, y;
    memcpy(&x, &o->x, sizeof x);
    memcpy(&y, &o->y, sizeof y);
    uint32_t h = 2166136261u;
    h = (h ^ x) * 16777619u;
    h = (h ^ y) * 16777619u;
    h = (h ^ (uint32_t) copy) * 16777619u;
    h ^= h >> 15;
    return (int32_t) (h % 6u) - 3;
}

// The two-endpoint kind (rare: one object's sprite in one phase). At or above `from` it returns
// place[0]. Otherwise COMPOSE_MAX_PLACEMENTS names the pieces in out->own at this draw's own offset. A hazard's
// (COMPOSE_TWO_TOP_LANDED) are a LANDS piece and the GATED one: cullPieces keeps the top one only with the
// instance's bit, which a draw whole on the bottom piece sets, and where the bounds are not ACTUAL (no piece is
// tested) it follows the bit alone, as gateUnbounded has it for a table placement.
// A row with a `chain` (`past`, never on a hazard's row: the builder's) is a chain of that many of the game's draws
// spaced evenly from `from` to `to`, each texelsW native rows long, each moved by the game along the chain by up to
// texelsH. Between the ends the connection is k times PC's, so a step of it, S, is k times PC's spacing and the game's
// own offset is stretched k times too. The draw is copy 0, where the game put it, and its copies sit at even steps
// along the chain, step = S / (ceil(S / texelsW) + 1): through its stretched step below it (copies 1 to
// ceil(S / texelsW)), so that one copy overlaps the next, and above it as far as the stretch moved the game's offset,
// (k - 1) texelsH, so that the stretched offset opens no gap. A draw at or past `to` (the game's last ones: its offset
// reaches past the SOUL) is not stretched, so it has no copies below it, and has those above it: the draw before it
// is stretched. None is above `from`, nor a copy below its draw under `to`. A copy moves across the chain by its
// chainSpread, never along it. Each copy has a piece only on the panels its rows reach (its ACTUAL rows, else
// texelsW / 2 about its centre). A copy whose pieces the COMPOSE_MAX_PIECES a draw has cannot hold is not drawn and
// is counted in out->chainCut.
COMPOSE_COLD static uint32_t resolveTwo(const ComposeFrame* f, const ComposePackResolver* r, const ComposeOperands* o, ComposeResolved* out) {
    const float* two = f->two[r->two];
    float g = (o->y - f->viewY) / f->cy, a = two[0], b = two[1], u0 = two[2], u1 = two[3];
    if (!(g > a)) return r->place[0];
    float u = Compose_twoU(two, g);
    float d = u - g;
    bool wait = r->at == COMPOSE_TWO_TOP_LANDED;
    bool tested = o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(o->bounds[0] > o->bounds[2]);
    bool chain = r->past != 0 && !wait;
    int32_t down = 1, up = 0; // copies 0 .. down - 1 at and under the draw, -1 .. -up above it (each counted to 255)
    float step = 0.0f, top = 0.0f, bottom = 0.0f; // the copy's PC rows at offset 0
    uint32_t n = 0, cut = 0;
    if (chain) {
        float piece = (float) r->texelsW, s = (u1 - u0) / (float) r->past;
        if (s > 0.0f) {
            while (255 > down && s > (float) (down - 1) * piece) down++;
            step = s / (float) down;
            if (!(g < b)) down = 1;
            float reach = ((u1 - u0) / (b - a) - 1.0f) * (float) r->texelsH;
            while (255 > up && reach > (float) up * step) up++;
        }
        top = tested ? (o->bounds[1] - f->viewY) / f->cy : g - piece * 0.5f;
        bottom = tested ? (o->bounds[3] - f->viewY) / f->cy : g + piece * 0.5f;
    }
    for (int32_t i = 0; down + up > i; i++) {
        int32_t c = down > i ? i : down - 1 - i;
        float along = step * (float) c;
        if (c > 0 ? u + along > u1 : c < 0 && u0 > u + along) continue;
        float dc = d + along;
        float sx = c == 0 ? 0.0f : (float) chainSpread(o, c);
        uint32_t reached = 0; // a chain's copy: the panels its rows reach
        if (chain) {
            for (uint32_t p = 0; COMPOSE_PANELS > p; p++) {
                float off = p == COMPOSE_PANEL_TOP ? dc : dc - (float) (ROWS + f->hingeRows);
                if (p == COMPOSE_PANEL_TOP && r->at == COMPOSE_TWO_TOP_NEVER) continue;
                if (bottom + off > (float) f->clips[p].y0 && (float) f->clips[p].y1 > top + off) reached |= 1u << p;
            }
            if ((reached & 1u) + (reached >> 1) > COMPOSE_MAX_PIECES - n) {
                cut++;
                continue;
            }
        }
        for (uint32_t k = 0; COMPOSE_PANELS > k; k++) {
            uint32_t p = wait ? COMPOSE_PANELS - 1u - k : k; // the bottom piece before the top one that waits for it
            if (p == COMPOSE_PANEL_TOP && (r->at == COMPOSE_TWO_TOP_NEVER || (wait && !o->landed && !tested))) continue;
            if (chain && !(reached >> p & 1u)) continue;
            ComposePiece* piece = &out->own[n++];
            piece->panel = (uint8_t) p;
            piece->copy = (uint8_t) p;
            piece->op = COMPOSE_OP_TRANSLATE;
            piece->geom = COMPOSE_GEOM_WHOLE;
            piece->clip = (uint8_t) p;
            piece->flags = (uint8_t) (COMPOSE_PIECE_DYNAMIC | COMPOSE_PIECE_UNCULLED |
                                      (!wait ? 0 : p == COMPOSE_PANEL_TOP ? COMPOSE_PIECE_GATED : COMPOSE_PIECE_LANDS));
            piece->placement = COMPOSE_PLACEMENT_DYNAMIC;
            piece->alpha = 255;
            int32_t dx = planeDx(f->interval, &f->interval->templates[r->fromTemplate]);
            piece->dx = (float) (f->clips[p].x0 + dx) + sx;
            piece->dy = p == COMPOSE_PANEL_TOP ? dc : dc - (float) (ROWS + f->hingeRows);
            piece->clipRect = f->clips[p];
            if (!shiftColumns(&piece->clipRect, dx, f->interval->caps.panelW[p])) {
                n--;
                continue;
            }
            bool cutStart = r->at == COMPOSE_TWO_PC_ROWS || (wait && f->interval->bottomAsIs);
            bool cutEnd = r->at == COMPOSE_TWO_PC_ROWS || !((r->extend & COMPOSE_EXTEND_GEOMETRY) || f->interval->bottomAsIs);
            if (cutStart || cutEnd) {
                // No piece shows PC row 240 or a row under it, which the game does not show (layout revision 14), as
                // the table placements are cut; a resolver that extends the call keeps them, and so does every row of
                // a pack whose bottom_edge is "as_is" (COMPOSE_FEATURE_BOTTOM_AS_IS). An effect's shows no row above
                // PC row 0 nor from PC row 240 on, either way. PC row 0 is at the piece's offset: the first panel row
                // whose centre is at or under it, and ROWS rows from there.
                float v = piece->dy - 0.5f;
                int32_t y0 = v > -1024.0f ? (1024.0f > v ? (int32_t) v : 1024) : -1024; // also an offset that is no number
                if ((float) y0 < v) y0++;
                clipRows(&piece->clipRect, cutStart ? y0 : -1024, cutEnd ? y0 + ROWS : 1024);
                if (piece->clipRect.y0 >= piece->clipRect.y1) n--; // no row of the panel: no piece
            }
        }
    }
    out->pieces = out->own;
    out->count = (uint8_t) n;
    out->dynamic = 1;
    out->chainCut = (uint8_t) (cut > 255u ? 255u : cut);
    if (n == 0) {
        out->status = COMPOSE_RESOLVED_CULLED;
        out->writes = COMPOSE_WRITE_LOST;
    } else if (tested) {
        if (r->extend & COMPOSE_EXTEND_GEOMETRY) keepExtended(f, o, out->own, NULL, n, out);
        else cullPieces(f, o, out->own, NULL, n, out);
    }
    return COMPOSE_MAX_PLACEMENTS;
}

// A draw whose target is not the application image: not placed.
COMPOSE_COLD static void passDraw(const ComposeFrame* frame, ComposeResolved* out) {
    out->pieces = &frame->pass;
    out->count = 1;
    out->status = COMPOSE_RESOLVED_PASS;
}

// Whether [v0, v1] lies inside one of the n equal cells that [b0, b1] is cut into: the cell v0 is in. No slack, and
// a rounding at a cell's edge only ever says no.
COMPOSE_COLD static bool oneTexel(float v0, float v1, float b0, float b1, uint32_t n) {
    float t = (b1 - b0) / (float) n;
    if (!(t > 0.0f) || !(v0 >= b0)) return false;
    float q = (v0 - b0) / t;
    if (!(q < (float) n)) return false;
    float l = b0 + (float) (uint32_t) q * t;
    return v0 >= l && l + t >= v1;
}

// Whether a call's bounds count as known to a row: it gives some, and by a convention the row takes
// (ComposePackResolver.known). A kind that is no COMPOSE_BOUNDS_* is known to no row.
static inline bool knownBounds(const ComposePackResolver* r, const ComposeOperands* o) {
    return o->boundsKind <= COMPOSE_BOUNDS_TILED_PROXY && (r->known >> o->boundsKind & 1u) && !(o->bounds[0] > o->bounds[2]);
}

// The cover kind (a fade, a flash: a few draws a frame): the placement of a call with bounds, by whether they enclose
// the view (without known bounds, its `else`). The call's kind is tested whatever the placements are: an outline's bounds (and a text's) can enclose
// the view and its pixels do not fill them, so it never covers. A fill draws none of the call's own geometry: a
// filled rectangle can be one, and a sprite only where the whole view gets one texel of it (compose.h, "A sprite as a
// fill"), nothing else.
COMPOSE_COLD static uint32_t coverPlace(const ComposeFrame* frame, const ComposePackResolver* r, uint32_t call, const ComposeOperands* o, float slack) {
    const ComposeInterval* iv = frame->interval;
    const float* b = o->bounds;
    if (!knownBounds(r, o)) return r->place[1];
    bool fill = r->place[0] != COMPOSE_PACK_NONE && iv->placements[r->place[0]].count != 0 &&
                iv->templates[iv->placements[r->place[0]].first].op == COMPOSE_OP_FILL;
    bool can = call != COMPOSE_CALL_PRIMITIVE && call != COMPOSE_CALL_TEXT;
    if (fill && call != COMPOSE_CALL_RECT)
        can = call == COMPOSE_CALL_SPRITE && (r->flags & COMPOSE_RESOLVER_SPRITE) && o->quad == 1 && r->texelsW != 0;
    bool covers = can && frame->viewX + slack >= b[0] && frame->viewY + slack >= b[1] &&
                  b[2] + slack >= frame->viewR && b[3] + slack >= frame->viewB;
    if (covers && fill && call == COMPOSE_CALL_SPRITE && r->texelsW != COMPOSE_TEXELS_ANY)
        covers = oneTexel(frame->viewX, frame->viewR, b[0], b[2], r->texelsW) && oneTexel(frame->viewY, frame->viewB, b[1], b[3], r->texelsH);
    return r->place[covers ? 0 : 1];
}

// Whether a fill holds the whole view as PC drew it (COMPOSE_WRITE_HOLDS): a cover row's `then`, ACTUAL bounds that
// hold the view with no slack.
COMPOSE_COLD static bool fillHolds(const ComposeFrame* frame, uint32_t resolver, uint32_t place, const ComposeOperands* o) {
    if (resolver == 0xFFFFu) return false;
    const ComposePackResolver* r = &frame->interval->resolvers[resolver];
    const float* b = o->bounds;
    return r->kind == COMPOSE_KIND_COVER && place == r->place[0] && o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(b[0] > b[2]) &&
           frame->viewX >= b[0] && frame->viewY >= b[1] && b[2] >= frame->viewR && b[3] >= frame->viewB;
}

// Whether a draw lies on the read rows of a moving observer it does not contribute to, at another offset
// (COMPOSE_WRITE_CROSSES): a translated piece on that observer's panel whose placed box (its clip without ACTUAL
// bounds) meets the observer's map rectangle on its declared rows. A piece at the observer's own offset shows there
// what PC has there; a FILL is the history's own rule; a group target's piece is drawn later, where this does not
// follow it: it counts.
// Whether a REPEAT piece's copies write a read's rows [y0, y1) through another offset than its map's (dy): each copy
// (Compose_repeatDraws, over the call's rows, or all the rows it shows when its bounds are not known) at an offset
// other than dy, its PC rows there and its columns, against the map's rect. A piece whose
// period cannot be found is taken to cross: the read then refuses, never answers over pixels it does not know.
COMPOSE_COLD static bool repeatCrosses(const ComposeFrame* frame, const ComposePiece* p, bool inkX, bool inkY, const float box[4],
                                       const ComposeRect* m, float y0, float y1, float dx, float dy) {
    uint32_t P = Compose_repeatPeriod(frame, p);
    if (P == 0) return true;
    // A "down once" piece lists its copy only for a call whose rows it knows (no taller than its period): with no ink
    // rows it is taken to cross.
    if ((P & COMPOSE_REPEAT_ONCE_WORD) && !inkY) return true;
    float t = inkY ? box[1] : -(float) P, b = inkY ? box[3] : (float) (ROWS + P);
    float x0 = (float) p->clipRect.x0, x1 = (float) p->clipRect.x1;
    if (inkX) {
        if (box[0] + p->dx > x0) x0 = box[0] + p->dx;
        if (box[2] + p->dx < x1) x1 = box[2] + p->dx;
    }
    if (!(x0 < (float) m->x1 && x1 > (float) m->x0 && x0 < x1)) return false;
    ComposeRepeatCopy c[COMPOSE_REPEAT_MOST];
    uint32_t n = Compose_repeatDraws(p, P, frame->hingeRows, t, b, c);
    for (uint32_t i = 0; n > i; i++) {
        if (p->dx == dx && c[i].dy == dy) continue; // at the map's own offset: the rows it writes are the read's own
        float r0 = (float) c[i].pc0 > t ? (float) c[i].pc0 : t, r1 = (float) c[i].pc1 < b ? (float) c[i].pc1 : b;
        float py0 = r0 + c[i].dy, py1 = r1 + c[i].dy;
        if (py0 < (float) p->clipRect.y0) py0 = (float) p->clipRect.y0;
        if (py1 > (float) p->clipRect.y1) py1 = (float) p->clipRect.y1;
        if (py0 < y1 && py1 > y0 && py0 < py1) return true;
    }
    return false;
}

COMPOSE_COLD static bool inkCrosses(const ComposeFrame* frame, const ComposeResolved* out, bool inkX, bool inkY, const float box[4]) {
    uint32_t moving = frame->observersMoving & ~(uint32_t) (out->observers | frame->observersRuntime);
    for (uint32_t i = 0; frame->observerCount > i; i++) {
        if (!(moving & (1u << i)) || frame->observerMap[i] == 0) continue; // (no map: the read is never answered)
        uint32_t k = (uint32_t) __builtin_ctz(frame->observerMap[i]);
        float dx = (float) (frame->window[frame->mapPanel[k]].game.x0 + frame->mapDx[k]);
        float dy = frame->mapDy[k];
        const ComposeRect* m = &frame->mapRect[k];
        float y0 = (float) frame->observerRows[i][0] + dy, y1 = (float) frame->observerRows[i][1] + dy;
        if (y0 < (float) m->y0) y0 = (float) m->y0;
        if (y1 > (float) m->y1) y1 = (float) m->y1;
        for (uint32_t j = 0; out->count > j; j++) {
            const ComposePiece* p = &out->pieces[j];
            if (p->op != COMPOSE_OP_TRANSLATE) continue;
            if (p->panel >= COMPOSE_PANELS) return true;
            if (COMPOSE_PIECE_REPEAT & p->flags) { // (each copy: repeatCrosses)
                if (p->panel == frame->mapPanel[k] && repeatCrosses(frame, p, inkX, inkY, box, m, y0, y1, dx, dy)) return true;
                continue;
            }
            if (p->panel != frame->mapPanel[k] || (p->dx == dx && p->dy == dy)) continue;
            float x0 = (float) p->clipRect.x0, x1 = (float) p->clipRect.x1, py0 = (float) p->clipRect.y0, py1 = (float) p->clipRect.y1;
            if (inkX) {
                if (box[0] + p->dx > x0) x0 = box[0] + p->dx;
                if (box[2] + p->dx < x1) x1 = box[2] + p->dx;
            }
            if (inkY) {
                if (box[1] + p->dy > py0) py0 = box[1] + p->dy;
                if (box[3] + p->dy < py1) py1 = box[3] + p->dy;
            }
            if (x0 < (float) m->x1 && x1 > (float) m->x0 && py0 < y1 && py1 > y0 && x0 < x1 && py0 < py1) return true;
        }
    }
    return false;
}

COMPOSE_COLD static bool crosses(const ComposeFrame* frame, const ComposeOperands* o, const ComposeResolved* out) {
    bool known = o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(o->bounds[0] > o->bounds[2]);
    const float box[4] = {
        (o->bounds[0] - frame->viewX) * frame->icx, (o->bounds[1] - frame->viewY) * frame->icy,
        (o->bounds[2] - frame->viewX) * frame->icx, (o->bounds[3] - frame->viewY) * frame->icy,
    };
    return inkCrosses(frame, out, known, known, box);
}

// A PC coordinate as a whole row or column of the image, outward: floor for a top or left, ceil for a bottom or right,
// clamped to [0, limit].
COMPOSE_COLD static uint16_t inkEdge(float v, bool down, float limit) {
    float c = fminf(fmaxf(v, 0.0f), limit);
    uint16_t whole = (uint16_t) c; // (c >= 0: truncation is the floor)
    return (uint16_t) (whole + (down && (float) whole < c));
}

// Check the two rectangles independently. A draw above the PC read can still land inside its sampled target,
// and a draw on the PC rows can be absent from that target even when it writes nothing there.
// A missing draw's ink rows go with it (missingRows; [0, 0) when they are not known, as observerUnknown says), and its
// columns (missingCols; the whole width when only its rows are known).
COMPOSE_COLD static void runtimeContributors(const ComposeFrame* frame, ComposeResolved* out, bool inkX, bool inkY, const float box[4]) {
    // (an observer that is no runtime one keeps its bit: the no-object guard's, observeResolve)
    out->observerMissing = out->observerCrossing = out->observerWritten = 0;
    out->observerUnknown &= (uint8_t) ~frame->observersRuntime;
    out->missingRows[0] = inkY ? (uint8_t) inkEdge(box[1], false, (float) ROWS) : 0;
    out->missingRows[1] = inkY ? (uint8_t) inkEdge(box[3], true, (float) ROWS) : 0;
    out->missingCols[0] = inkX ? inkEdge(box[0], false, 320.0f) : 0;
    out->missingCols[1] = inkX ? inkEdge(box[2], true, 320.0f) : 320;
    uint32_t observers = frame->observersRuntime;
    while (observers) {
        uint32_t i = (uint32_t) __builtin_ctz(observers);
        uint8_t bit = (uint8_t) (1u << i);
        observers &= observers - 1u;
        uint32_t map = frame->observerMap[i];
        if (!map) continue;
        uint32_t k = (uint32_t) __builtin_ctz(map), panel = frame->mapPanel[k];
        const ComposeRect* clip = &frame->mapRect[k];
        float dx = (float) (frame->window[panel].game.x0 + frame->mapDx[k]), dy = frame->mapDy[k];
        float top = (float) frame->observerRows[i][0], bottom = (float) frame->observerRows[i][1];
        float sourceX0 = inkX ? fmaxf(0.0f, box[0]) : 0.0f, sourceX1 = inkX ? fminf(320.0f, box[2]) : 320.0f;
        float sourceY0 = inkY ? fmaxf(top, box[1]) : top, sourceY1 = inkY ? fminf(bottom, box[3]) : bottom;
        float readX0 = fmaxf(dx, (float) clip->x0), readX1 = fminf(dx + 320.0f, (float) clip->x1);
        float readY0 = fmaxf(top + dy, (float) clip->y0), readY1 = fminf(bottom + dy, (float) clip->y1);
        bool fill = (out->writes & COMPOSE_WRITE_FILL) != 0;
        bool needsPiece = !fill && sourceX0 < sourceX1 && sourceY0 < sourceY1;
        bool covered = false;
        uint32_t matching = 0;
        for (uint32_t j = 0; out->count > j; j++) {
            const ComposePiece* p = &out->pieces[j];
            if (p->op != COMPOSE_OP_TRANSLATE) continue;
            if (p->panel >= COMPOSE_PANELS) {
                out->observerCrossing |= bit; // deferred group writes have no known destination here
                continue;
            }
            if (p->panel != panel) continue;
            bool repeats = p->flags & COMPOSE_PIECE_REPEAT;
            bool same = !repeats && !(p->flags & COMPOSE_PIECE_DYNAMIC) && p->alpha == 255 && p->dx == dx && p->dy == dy;
            const ComposeRect* dest = &p->clipRect;
            float x0 = (float) dest->x0, x1 = (float) dest->x1, y0 = (float) dest->y0, y1 = (float) dest->y1;
            if (inkX && !repeats) x0 = fmaxf(x0, box[0] + p->dx), x1 = fminf(x1, box[2] + p->dx);
            if (inkY && !repeats) y0 = fmaxf(y0, box[1] + p->dy), y1 = fminf(y1, box[3] + p->dy);
            if (fmaxf(x0, readX0) < fminf(x1, readX1) && fmaxf(y0, readY0) < fminf(y1, readY1)) {
                if (same) matching++;
                else out->observerCrossing |= bit;
            }
            if (same && dest->x0 <= sourceX0 + dx && dest->x1 >= sourceX1 + dx &&
                dest->y0 <= sourceY0 + dy && dest->y1 >= sourceY1 + dy)
                covered = true;
        }
        if (!fill && (!inkY || (needsPiece && (out->dynamic || (out->writes & COMPOSE_WRITE_REFUSED)))))
            out->observerUnknown |= bit;
        if ((out->observerUnknown & bit) || (needsPiece && !covered))
            out->observerMissing |= bit;
        else if (needsPiece) {
            out->observerWritten |= out->observers & bit;
            if (matching > 1) out->observerCrossing |= bit; // an additional piece paints pixels the covering piece already painted
        }
    }
    if (out->observerCrossing) out->writes |= COMPOSE_WRITE_CROSSES;
}

COMPOSE_COLD void Compose_observeInkRows(const ComposeFrame* frame, ComposeResolved* out, float top, float bottom) {
    if (out->clears || out->status == COMPOSE_RESOLVED_PASS || out->status == COMPOSE_RESOLVED_INVALID_EXCURSION ||
        !(isfinite(top) && isfinite(bottom) && top < bottom)) return;
    if (!(out->writes & COMPOSE_WRITE_CROSSES) && !frame->observersRuntime) return;
    const float box[4] = {0.0f, top, 0.0f, bottom};
    if (!inkCrosses(frame, out, false, true, box)) out->writes &= (uint8_t) ~COMPOSE_WRITE_CROSSES;
    if (frame->observersRuntime) runtimeContributors(frame, out, false, true, box);
}

// Whether a draw takes its placement's `stay` (ComposePlacement.stay): its bounds hold the whole view, so it is not
// lifted with the arena. Only placements with an authored stay option test it.
COMPOSE_SHARED bool takesStay(const ComposeFrame* frame, const ComposeOperands* operands) {
    const float* b = operands->bounds;
    return frame->viewX >= b[0] && operands->boundsKind != COMPOSE_BOUNDS_UNKNOWN && !(b[0] > b[2]) &&
           frame->viewY >= b[1] && b[2] >= frame->viewR && b[3] >= frame->viewB;
}

COMPOSE_COLD static const ComposePlacement* stayPlacement(const ComposeFrame* frame, const ComposeOperands* operands,
                                                         const ComposePlacement* place) {
    return takesStay(frame, operands) ? &frame->placements[place->stay] : place;
}

// The split's answer row for a draw: its object's chain, in order, the first row that is on this frame
// (frame->on), whose key the draw's matches (ComposePackResolver.key and mask), and whose kind gives a placement
// from the draw's place against the row's lines. That row goes in out->resolver and its placement is returned:
// COMPOSE_MAX_PLACEMENTS for a two-endpoint row's own pieces (out->own), COMPOSE_PACK_NONE for no row; its `extend`
// in *extend and, with a class state, its class in out->classBefore and classAfter. The chain's observers go in
// *observers (left as they are for an object with no chain). Compose_resolve and a lingering copy's
// answer on a whole frame (splitResolve) use this one walk, so the two cannot answer a draw differently.
// Both therefore report the same placement and refusal decisions.
COMPOSE_SHARED uint32_t chainPlace(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, ComposeResolved* out,
                                   uint32_t* observers, const ComposeClassState* state, bool withClass, uint32_t* extend, const uint8_t* on) {
    const ComposeInterval* iv = frame->interval;
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
    uint32_t place = COMPOSE_PACK_NONE;
    if (chain != 0) {
        const uint16_t* c = &iv->chains[chain - 1u];
        const uint16_t* last = c + (c[0] >> 8);
        *observers = c[0] & 0xFFu;
        uint32_t key = Compose_siteKey(site); // the draw's key, once for its rows (ComposePackResolver.key)
        const float* b = operands->bounds;
        while (c != last && place == COMPOSE_PACK_NONE) {
            uint32_t id = *++c;
            const ComposePackResolver* r = &iv->resolvers[id];
            if (!(on != NULL ? on[id] : frame->on[id])) continue;
            if ((key ^ r->key) & r->mask) continue;
            // NONE has its high bit set. All real probe slots fit below bit 7.
            if (COMPOSE_UNLIKELY((r->fromProbe >> 7) & operands->excursion)) r = &iv->resolvers[r->toProbe];
            switch (r->kind) {
                case COMPOSE_KIND_INSTANCE_ROW:
                    place = r->place[operands->instY >= frame->line[id][0] ? 0 : 1];
                    break;
                case COMPOSE_KIND_CALL_BOUNDS:
                    if (!knownBounds(r, operands)) place = r->place[2];
                    else if (b[1] >= frame->line[id][0]) place = r->place[0];
                    else if ((r->flags & COMPOSE_RESOLVER_STRADDLE) && b[3] > frame->line[id][1]) place = r->place[3];
                    else place = r->place[1];
                    break;
                case COMPOSE_KIND_COVER:
                    place = coverPlace(frame, r, site->call, operands, frame->line[id][0]);
                    break;
                case COMPOSE_KIND_TWO_ENDPOINT:
                    place = resolveTwo(frame, r, operands, out);
                    break;
                default: // FIXED, PIECES
                    place = r->place[0];
                    break;
            }
            if (place != COMPOSE_PACK_NONE) {
                out->resolver = (uint16_t) id;
                if (withClass) out->classBefore = out->classAfter = state->cls[id];
                *extend = r->extend;
            }
        }
    }
    return place;
}

// A wholly-above ACTUAL draw whose ordinary placement is empty. The first applicable offer
// is the same site's: a phase may differ, a sprite or call may not. An unconditional row
// that always answers that key shadows any later offer. The band is a real table placement.
COMPOSE_COLD static void marginDraw(const ComposeFrame* f, const ComposeSite* site, const ComposeOperands* o, uint32_t place,
                                    FrameBuild* split, ComposeResolved* out) {
    const ComposeInterval* iv = f->interval;
    if ((!split && f->route != COMPOSE_ROUTE_COMPOSED) || !(iv->scene->flags & COMPOSE_SCENE_MARGIN) || out->clears ||
        o->boundsKind != COMPOSE_BOUNDS_ACTUAL || !(o->bounds[1] < o->bounds[3] && o->bounds[3] <= f->viewY) ||
        !(o->bounds[0] < o->bounds[2]) || site->object >= iv->objectCount || !iv->dense[site->object]) return;
    const uint16_t* c = &iv->chains[iv->dense[site->object] - 1u];
    uint32_t offers = c[-2] & 255u, stops = c[-2] >> 8, clipped = c[-1], n = c[0] >> 8;
    if (!offers || (out->writes & COMPOSE_WRITE_REFUSED)) return;
    // An uncut arena continuation can shrink to zero at zero lift. This
    // site still has the band's map at other lifts. An authored source cut
    // (including G60/G68's glint) and a different plane keep their bounds.
    if (place == COMPOSE_MAX_PLACEMENTS) return; // the two endpoints have their own maps
    const ComposePackPlacement* selected = &iv->placements[place];
    if (selected->stay && takesStay(f, o)) selected = &iv->placements[selected->stay];
    if (!selected->count) return;
    const ComposePackTemplate* band = &iv->templates[iv->placements[iv->chains[0]].first];
    for (uint32_t i = 0; i < selected->count; ++i) {
        uint32_t k = selected->first + i;
        const ComposePackTemplate* t = &iv->templates[k];
        if (t->channel || (iv->planeDx && iv->planeDx[k])) return;
        // At the native Bottom endpoint the arena's upper slice has closed.
        // Its rest band cannot pick up an attached effect during the attack.
        if (t->panel == COMPOSE_PANEL_TOP && !f->splitLift && f->phase) {
            const ComposePackPhase* ph = &iv->phases[f->phase];
            if ((ph->flags | iv->phases[ph->from].flags) & COMPOSE_PHASE_LANDED) return;
        }
        if (t->panel == COMPOSE_PANEL_TOP &&
            (t->op != COMPOSE_OP_TRANSLATE || t->flags != COMPOSE_TEMPLATE_ROWS || t->dy0 != band->dy0 ||
             t->dyLift || t->dyHinge || t->dyProbe != COMPOSE_PACK_NONE || t->y1 != band->dy0 || t->y1Lift != 1)) return;
    }
    uint32_t key = Compose_siteKey(site);
    bool eligible = false;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t bit = 1u << i, id = c[i + 1];
        if (id == out->resolver && (clipped & bit)) return;
        const ComposePackResolver* r = &iv->resolvers[id];
        if ((key ^ r->key) & r->mask) continue;
        if (offers & bit) eligible = true;
        if (stops & bit) {
            offers = 0; // the default and later rows cannot answer this key
            break;
        }
    }
    if (out->resolver == 0xFFFFu && (clipped & (1u << n))) return;
    if (!eligible && !(offers & (1u << n))) return;
    const ComposePiece* p;
    ComposePiece rebuilt;
    uint32_t maps = 0;
    if (split) {
        // The stylus's whole frame has no split table. Rebuild its one neutral
        // band piece at the same split lift as the ordinary placement above.
        if (templatePiece(split, band, COMPOSE_PANEL_TOP, 0, true, NULL, 0, NULL, &rebuilt) != PIECE_MAP) return;
        p = &rebuilt;
    } else {
        const ComposePlacement* pl = &f->placements[iv->chains[0]];
        if (pl->count != 1) return;
        p = &f->pieces[pl->first];
        maps = pl->maps;
    }
    float left = (o->bounds[0] - f->viewX) * f->icx + p->dx;
    float right = (o->bounds[2] - f->viewX) * f->icx + p->dx;
    float top = (o->bounds[1] - f->viewY) * f->icy + p->dy;
    float bottom = (o->bounds[3] - f->viewY) * f->icy + p->dy;
    if (!(left < p->clipRect.x1 && right > p->clipRect.x0 && top < p->clipRect.y1 && bottom > p->clipRect.y0)) return;
    out->own[0] = *p;
    out->own[0].flags &= (uint8_t) ~COMPOSE_PIECE_UNCULLED;
    out->pieces = out->own;
    out->count = 1;
    out->maps = maps;
    out->writes = COMPOSE_WRITE_MARGIN;
    out->status = out->resolver == 0xFFFFu ? COMPOSE_RESOLVED_DEFAULT : COMPOSE_RESOLVED_OK;
}

// What a draw writes that a declared observer's read looks at (rare: only a scene with declared observers, where
// none is a fill that holds the view nor a crossing write: a fill there stays loose, which only refuses more).
COMPOSE_COLD static void observeResolve(const ComposeFrame* frame, const ComposeOperands* operands, uint32_t place, ComposeResolved* out,
                                        const ComposeSite* site) {
    if (out->status == COMPOSE_RESOLVED_CULLED) marginDraw(frame, site, operands, place, NULL, out);
    if (!frame->observerCount) return;
    // The margin only shows draws wholly above PC row 0. They are not source contributors, but can still
    // contaminate a moving read's destination if drawn over it on that panel through a different map.
    if (out->writes & COMPOSE_WRITE_MARGIN) out->observers &= (uint8_t) ~frame->observersMoving;
    if ((out->writes & COMPOSE_WRITE_FILL) && fillHolds(frame, out->resolver, place, operands)) out->writes |= COMPOSE_WRITE_HOLDS;
    if (frame->observersMoving && !out->clears && crosses(frame, operands, out)) out->writes |= COMPOSE_WRITE_CROSSES;
    if (frame->observersRuntime && !out->clears) {
        const float* b = operands->bounds;
        const float box[4] = {(b[0] - frame->viewX) * frame->icx, (b[1] - frame->viewY) * frame->icy,
                              (b[2] - frame->viewX) * frame->icx, (b[3] - frame->viewY) * frame->icy};
        bool actual = operands->boundsKind == COMPOSE_BOUNDS_ACTUAL &&
                      isfinite(box[0]) && isfinite(box[1]) && isfinite(box[2]) && isfinite(box[3]) &&
                      box[0] <= box[2] && box[1] <= box[3];
        runtimeContributors(frame, out, actual, actual, box);
    }
    // The no-object guard (COMPOSE_OBSERVER_NO_DEFAULT): a draw no instance makes takes the scene's default, which the
    // builder left out of these observers' proofs because the data shows no such draw. One that comes all the same is
    // under no proved map for their reads: they are unknown (Compose_commit refuses them until the next clear), and the
    // caller says it (UNEXPECTED). A clear is no default's (placement 1).
    if (COMPOSE_UNLIKELY(site->object == COMPOSE_NO_OBJECT) && frame->route == COMPOSE_ROUTE_COMPOSED && !out->clears)
        out->observerUnknown |= frame->interval->observersNoDefault;
}

COMPOSE_COLD uint32_t Compose_motionKind(const ComposeInterval* iv, uint32_t object) {
    if (!iv || iv->route != COMPOSE_ROUTE_COMPOSED || object >= iv->objectCount || !iv->dense[object]) return COMPOSE_MOTION_NONE;
    const uint16_t* c = &iv->chains[iv->dense[object] - 1u];
    for (uint32_t i = 1; i <= (uint32_t) (c[0] >> 8); i++) {
        const ComposePackResolver* r = &iv->resolvers[c[i]];
        if (r->fromProbe == COMPOSE_PACK_NONE) return r->fromTemplate;
    }
    return COMPOSE_MOTION_NONE;
}

COMPOSE_ONCE uint32_t Compose_intervalTracks(const ComposeInterval* iv) {
    if (!iv || iv->route != COMPOSE_ROUTE_COMPOSED) return 0;
    uint32_t tracks = 0;
    for (uint32_t i = 0; iv->scene->resolverCount > i; i++) {
        const ComposePackResolver* r = &iv->resolvers[i];
        if (r->fromProbe == COMPOSE_PACK_NONE) tracks |= COMPOSE_TRACKS_MOTION;
        if (r->extend & COMPOSE_EXTEND_LINGER) tracks |= COMPOSE_TRACKS_LINGER;
    }
    return tracks;
}

COMPOSE_COLD uint32_t Compose_excursionStep(ComposeExcursion* s, uint32_t lifetime, uint32_t step, float edge,
                                            float top, float motion0, float motion1) {
    if (!s) return COMPOSE_MOTION_NO_STORAGE;
    bool same = s->sampled && lifetime == s->lifetime;
    if (!(isfinite(edge) && isfinite(top) && isfinite(motion0) && isfinite(motion1))) {
        memset(s, 0, sizeof *s);
        return COMPOSE_MOTION_INVALID_SAMPLE;
    }
    if (same && step == s->step) return COMPOSE_MOTION_SAMPLED;
    bool gap = same && step - s->step != 1u;
    if (!same || gap) {
        s->seenBottom = 0;
        if (!same || top >= edge) s->active = 0;
    } else if (s->active && top >= edge) {
        s->seenBottom = s->active = 0;
    } else if (s->seenBottom && s->top >= s->edge && top < edge &&
               // The attack also crosses at least one fixed edge under its own motion.
               (top < s->edge || s->top >= edge) &&
               motion0 < s->motion0 && motion1 < s->motion1) {
        s->active = 1;
    }
    s->sampled = 1;
    s->step = step;
    s->lifetime = lifetime;
    s->edge = edge;
    s->top = top;
    s->motion0 = motion0;
    s->motion1 = motion1;
    return gap ? COMPOSE_MOTION_STEP_GAP : COMPOSE_MOTION_SAMPLED;
}

COMPOSE_COLD uint32_t Compose_excursionRead(const ComposeExcursion* s, uint32_t lifetime, uint32_t step, uint8_t* active) {
    if (!s || !active) return COMPOSE_MOTION_NO_STORAGE;
    if (!s->sampled || s->lifetime != lifetime || s->step != step) return COMPOSE_MOTION_STALE_SAMPLE;
    *active = s->active;
    return COMPOSE_MOTION_SAMPLED;
}

COMPOSE_COLD uint32_t Compose_excursionObserveBottom(ComposeExcursion* s, uint32_t lifetime, uint32_t step) {
    uint8_t active;
    uint32_t status = Compose_excursionRead(s, lifetime, step, &active);
    if (status == COMPOSE_MOTION_SAMPLED) s->seenBottom = 1;
    return status;
}

COMPOSE_COLD static void refuseExcursion(const ComposeFrame* frame, ComposeResolved* out) {
    out->status = COMPOSE_RESOLVED_INVALID_EXCURSION;
    out->pieces = out->own;
    out->count = 0;
    out->writes = COMPOSE_WRITE_REFUSED | COMPOSE_WRITE_LOST;
    if (frame->observersRuntime) {
        out->observerMissing = out->observerUnknown = frame->observersRuntime;
        out->observerCrossing = out->observerWritten = 0;
        out->writes |= COMPOSE_WRITE_CROSSES;
    }
}

// ===[ The entrants' Top projection (compose_pack.h COMPOSE_FEATURE3_ENTRY_PROJECT) ]===
// Mettaton's attacks enter the Top by a projection made on the
// composer's pieces alone: no game value is written. The game makes every entrant in the attack generator's Alarm 0,
// with its final vspeed, before that Step's motion pass moves it, so the y it is first seen at is ystart + vspeed
// (float, as the runner adds), and its speed stays that until it rejoins (the rewinding attacks are out of the scope
// probe). The numbers are worked out in a fixed float order (a model of it: 5201 of 5201
// Steps bit-equal), against the stream's rows at lift 0: the Top's first row yTop, the hinge's top yH, the Bottom's
// first row yB, in room units.
enum { ENTRY_NATIVE = COMPOSE_ENTRANT_NATIVE, ENTRY_HIDDEN = COMPOSE_ENTRANT_HIDDEN, ENTRY_MOVED = COMPOSE_ENTRANT_MOVED, ENTRY_REFUSED = 3 };

// Find the object's declared row without filtering by the frame's scope probe.
static inline const ComposePackEntry* entryObject(const ComposeInterval* iv, uint32_t object) {
    for (uint32_t i = 0; iv->entryCount > i; i++) {
        const ComposePackEntry* e = &iv->entries[i];
        if (e->object > object) break;
        if (e->object == object) return e;
    }
    return NULL;
}

static inline bool entryScope(const ComposeFrame* f, const ComposePackEntry* e) {
    return (f->probeHave & BIT64(e->scope)) && f->probe[e->scope] != 0.0f;
}

// The draw's row: its object's, when the row's scope probe is sampled non-zero this frame; else NULL.
COMPOSE_COLD static const ComposePackEntry* entryRow(const ComposeFrame* f, const ComposeSite* site) {
    if (site->event != COMPOSE_EVENT_DRAW) return NULL;
    const ComposePackEntry* e = entryObject(f->interval, site->object);
    return e != NULL && entryScope(f, e) ? e : NULL;
}

// Whether the draw is a reaction child's (ComposeFrame.reactObjects; a frame with entrant rows).
COMPOSE_COLD static bool reactRow(const ComposeFrame* f, const ComposeSite* site) {
    if (site->event != COMPOSE_EVENT_DRAW) return false;
    for (uint32_t i = 0; f->reactCount > i && COMPOSE_MAX_REACTS > i; i++)
        if (f->reactObjects[i] == site->object) return true;
    return false;
}

// The row edge (ComposeFrame.reactEdge) the draw is a tile of: its reaction object's, when the draw is a sprite call
// of the edge's sprite; else NULL. Its moved Top pieces are COMPOSE_PIECE_WIDE_ROW (entryResolve).
COMPOSE_COLD static const uint16_t* reactEdgeRow(const ComposeFrame* f, const ComposeSite* site) {
    for (uint32_t i = 0; f->reactCount > i && COMPOSE_MAX_REACTS > i; i++) {
        if (f->reactObjects[i] != site->object) continue;
        const uint16_t* e = f->reactEdge[i];
        if (e[0] == COMPOSE_REACT_NO_EDGE || e[1] == 0 || site->call != COMPOSE_CALL_SPRITE || site->asset != (int32_t) e[0])
            return NULL;
        return e;
    }
    return NULL;
}
// A reaction's row edge e (reactEdgeRow: the impact row spans the whole panel, continued outward
// from PC's outermost tile): -1 when the draw is the left end tile of its object's row, 1 the right end's, else 0,
// with *pitch the row's pitch in room units. The Draw computes its loop limits and positions in game reals, but
// submits a float x. A penultimate tile can round onto -pitch or width + pitch. Use those bounds only to reject
// interior draws, then compare the submitted x to the actual last position from the instance's x, narrowed likewise.
COMPOSE_COLD static int32_t reactEdgeSide(const uint16_t* e, const ComposeOperands* o, float* pitch) {
    double p = e[1], w = e[2], x = o->reactX;
    *pitch = (float) p;
    if (o->x <= -p && o->x == (float) ((x - p) - p * ceil(x / p))) return -1;
    if (o->x >= w + p && o->x == (float) ((x + p) + p * ceil(w / p - x / p))) return 1;
    return 0;
}

// Whether the draw's answer is the composer's own, per draw: an entrant's in its scope, or a reaction child's.
COMPOSE_COLD static bool entrySite(const ComposeFrame* f, const ComposeSite* site) {
    return entryRow(f, site) != NULL || reactRow(f, site);
}

// A Step count from a float quotient, held where every count past it answers alike (no conversion out of range).
static int32_t entrySteps(float k) { return k > 100000.0f ? 100000 : k < -100000.0f ? -100000 : (int32_t) k; }

static inline float entryHingeTop(const ComposeFrame* f) {
    return f->viewY + (float) -(int32_t) f->hingeRows * f->cy;
}

static inline int32_t entryRejoin(float y0, float vs, float yB, float inkB, int32_t kInt) {
    int32_t kVis = y0 + inkB > yB ? 0 : entrySteps(floorf(((yB - inkB) - y0) / vs)) + 1;
    return kVis - 1 < kInt ? kVis - 1 : kInt;
}

// The y the Top copy shows for the game's y now (operands->instY): ENTRY_MOVED with *y, ENTRY_HIDDEN, or
// ENTRY_NATIVE (the game's own: not an entrant, no Step to ease, or rejoined).
COMPOSE_COLD static uint32_t entryY(const ComposeFrame* f, const ComposePackEntry* e, float start, float vs, float pcY,
                                   bool cut, float* y) {
    if (!(vs > 0.0f) || !isfinite(vs) || !isfinite(start) || !isfinite(pcY)) return ENTRY_NATIVE;
    cut = cut && f->cy == 2.0f && isfinite(f->probe[e->scope]);
    float y0 = start + vs;
    float yTop = f->viewY + (float) (-(int32_t) f->hingeRows - ROWS) * f->cy;
    float yH = entryHingeTop(f);
    float yB = f->viewY;
    // A's canopy extends above the pivot even after the body passes the hinge. A3 can re-expose a few
    // native rows during shake (the snapped edge is at most one unit below yH). Neither is a new entry.
    // Only the Top self piece is removed; the native Bottom piece and landing decision are untouched.
    if (cut && pcY < yB && (e->mode == COMPOSE_ENTRY_A || (pcY >= e->reach && pcY < yH + 1.0f)))
        return ENTRY_HIDDEN;
    if (e->mode == COMPOSE_ENTRY_A) {
        // A: an entrant first seen above the hinge, eased from the Top's first row onto the game's y at the hinge's
        // top over at most `steps` Steps.
        if (!(y0 < yH) || !(pcY < yH)) return ENTRY_NATIVE;
        float u0 = yH - y0, sT = vs * (float) e->steps;
        float S = u0 < sT ? u0 : sT;
        float D = yH - ((yTop + 1.0f) - e->exitDy);
        float u = yH - pcY;
        if (u >= S) return ENTRY_HIDDEN;
        float q = u / S;
        *y = pcY + (S - D) * (q * q);
        return ENTRY_MOVED;
    }
    // A''': the rejoin R is the last Step before the first that could meet a shot or shows ink on the Bottom. Every
    // projected y before it is above the game's, so neither can come sooner; from R on it is the game's. A y already
    // in a shot's reach or with Bottom ink is past R (the game's own path: R is no later), and stays the game's
    // whatever its speed does after a hit.
    if (!(y0 < yB) || !(pcY < e->reach) || pcY + e->ink > yB) return ENTRY_NATIVE;
    float inkB = e->ink, reach = e->reach;
    int32_t kInt = y0 >= reach ? 0 : entrySteps(ceilf((reach - y0) / vs));
    int32_t kR = entryRejoin(y0, vs, yB, inkB, kInt);
    if (2 > kR) return ENTRY_NATIVE;
    float yR = (y0 - 0.01f) + (float) kR * vs;
    float u = yR - pcY;
    if (!(u > 0.0f)) return ENTRY_NATIVE;
    float u0 = yR - y0, sT = (float) e->steps * vs;
    float k1 = u0 > sT ? floorf((u0 - sT) / vs) + 1.0f : 1.0f;
    if (4 > kR || kR > 250) {
        // A'' (no slack for A''', or a rejoin past Step 250): the sliver at Step k1, eased onto the game's y at R.
        float S = (u0 + 0.01f) - vs * k1;
        float D = ((-4.0f - yTop) + yR) + inkB;
        if (u >= S || cut) return ENTRY_HIDDEN;
        float q = u / S;
        *y = pcY + (S - D) * (q * q);
        return ENTRY_MOVED;
    }
    // A''' (kR 4 to 250): the last visible Step kE = R - 1 at the exit yE; the J Steps before it the game's distance
    // apart (J 3 when that leaves the curve 2 Steps or more, else 0); the curve from the sliver at k1 onto them.
    int32_t kE = kR - 1, K1 = entrySteps(k1), J = kE - K1 - 3 >= 2 ? 3 : 0, ka = kE - J;
    int32_t k = kE + 1 - entrySteps(ceilf(u / vs));
    if (k < K1 || cut) return ENTRY_HIDDEN;
    float yE = e->exit == COMPOSE_ENTRY_EXIT_FIXED ? yH + e->exitDy : (yH - vs * 0.5f) + e->exitDy;
    if (k >= ka) {
        *y = yE - (float) (kE - k) * vs;
        return ENTRY_MOVED;
    }
    float S = (float) (ka - K1) * vs;
    float D = (((-4.0f - yTop) - vs * (float) J) + yE) + inkB;
    float uu = (float) (ka - k) * vs, q = uu / S;
    *y = ((yE - (float) (kE - ka) * vs) - uu) + (S - D) * (q * q);
    return ENTRY_MOVED;
}

// Placement p's movable Top pieces: the entrant's SELF piece (the stream's pop-in copy), or the reaction's Top
// pieces except repeats. A repeating blast column already spans both panels; its pieces retain the table placement
// that supplies the period, and only the horizontal impact row follows the bomb's moved copy.
COMPOSE_COLD static uint32_t entryTops(const ComposeFrame* f, uint32_t p, bool react) {
    if (p >= f->placementCount || f->placements[p].count > COMPOSE_MAX_PIECES) return 0;
    const ComposePlacement* pl = &f->placements[p];
    uint32_t tops = 0;
    for (uint32_t i = 0; pl->count > i; i++) {
        const ComposePiece* q = &f->pieces[pl->first + i];
        if (q->panel == COMPOSE_PANEL_TOP && (react ? !(q->flags & COMPOSE_PIECE_REPEAT) : (q->flags & COMPOSE_PIECE_SELF) == COMPOSE_PIECE_SELF))
            tops |= 1u << i;
    }
    return tops;
}

// The draw's entrant state (ENTRY_NATIVE: the placement the caller chose answers as it is), *y with ENTRY_MOVED.
// `from` is the row's placement and `chosen` the one the caller took for this draw: its stay twin when the draw holds
// the whole view (takesStay, as Compose_resolve, Compose_drawPlace and Compose_answerPlace each decide it), else
// `from` itself. A draw that took the stay keeps it: a full-view draw is not an entrant's Top copy. A draw of an
// entrant whose caller gave no motion (operands->entry 0) is ENTRY_REFUSED: its Top copy is never guessed; so is one
// whose bounds are unknown on a row with a stay, where whether the stay is taken cannot be told. A reaction child's
// Top copy is its maker's moved copy's place: reactDy from its own y (operands->react 1), else the child's own.
COMPOSE_COLD static uint32_t entryState(const ComposeFrame* f, const ComposeSite* site, const ComposeOperands* o, uint32_t from,
                                        uint32_t chosen, float* y) {
    const ComposePackEntry* e = entryRow(f, site);
    bool react = e == NULL && o->react == 1 && reactRow(f, site);
    if ((e == NULL && !react) || chosen != from || entryTops(f, chosen, react) == 0) return ENTRY_NATIVE;
    if (f->placements[from].stay && o->boundsKind == COMPOSE_BOUNDS_UNKNOWN) return ENTRY_REFUSED;
    if (react) {
        *y = o->instY + o->reactDy;
        return ENTRY_MOVED;
    }
    if (o->entry != 1 && o->entry != COMPOSE_ENTRY_OPERANDS_CUT) return ENTRY_REFUSED;
    return entryY(f, e, o->entryYStart, o->entryVspeed, o->instY, o->entry == COMPOSE_ENTRY_OPERANDS_CUT, y);
}

// After the cull: an entrant's answer with its Top copy at the projected y (a piece of its own, COMPOSE_PIECE_DYNAMIC,
// never a table's: two entrants of one frame never share one), dropped while hidden or refused; a reaction's at its
// maker's copy, a row's end tile followed by its copies outward (reactEdgeSide). Every other piece, the order, each
// piece's alpha, the writes and the landed bit are the game's answer's.
COMPOSE_COLD static void entryResolve(const ComposeFrame* f, const ComposeSite* site, const ComposeOperands* o, uint32_t from,
                                      uint32_t place, uint32_t extend, ComposeResolved* out) {
    if (out->status == COMPOSE_RESOLVED_PASS || (extend & COMPOSE_EXTEND_GEOMETRY)) return;
    float y = 0.0f;
    uint32_t state = entryState(f, site, o, from, place, &y);
    if (state == ENTRY_NATIVE) return;
    const ComposePlacement* pl = &f->placements[place];
    bool react = entryRow(f, site) == NULL; // (a draw past entryState's NATIVE: a reaction's)
    uint32_t tops = entryTops(f, place, react);
    bool actual = o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(o->bounds[0] > o->bounds[2]) && !(o->bounds[1] > o->bounds[3]);
    float delta = state == ENTRY_MOVED ? (y - o->instY) * f->icy : 0.0f;
    float l = (o->bounds[0] - f->viewX) * f->icx, r = (o->bounds[2] - f->viewX) * f->icx;
    float t = (o->bounds[1] - f->viewY) * f->icy + delta, b = (o->bounds[3] - f->viewY) * f->icy + delta;
    ComposePiece kept[COMPOSE_MAX_PIECES];
    uint32_t n = 0, maps = 0;
    bool moved = false, over = false;
    float pitch = 0.0f;
    const uint16_t* row = react && state == ENTRY_MOVED && actual ? reactEdgeRow(f, site) : NULL;
    int32_t side = row != NULL ? reactEdgeSide(row, o, &pitch) : 0;
    for (uint32_t i = 0; pl->count > i; i++) {
        ComposePiece p = f->pieces[pl->first + i];
        if (tops >> i & 1u) {
            if (state != ENTRY_MOVED) continue;
            if (actual && !(t + p.dy < (float) p.clipRect.y1 && b + p.dy > (float) p.clipRect.y0 && l + p.dx < (float) p.clipRect.x1 &&
                            r + p.dx > (float) p.clipRect.x0))
                continue;
            p.dy += delta;
            p.placement = COMPOSE_PLACEMENT_DYNAMIC;
            p.flags = (uint8_t) ((p.flags & ~(COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS | COMPOSE_PIECE_UNCULLED)) | COMPOSE_PIECE_DYNAMIC |
                                 (actual ? 0u : (uint32_t) COMPOSE_PIECE_UNCULLED) | (row != NULL ? (uint32_t) COMPOSE_PIECE_WIDE_ROW : 0u));
            moved = true;
        } else {
            // The game's answer's own copy of this piece (the cull's), if it kept one.
            const ComposePiece* q = NULL;
            for (uint32_t k = 0; out->count > k && q == NULL; k++) {
                const ComposePiece* c = &out->pieces[k];
                if (c->placement == p.placement && c->copy == p.copy && c->panel == p.panel) q = c;
            }
            if (q == NULL) continue;
            p = *q;
        }
        if (f->pieceMap[pl->first + i] != COMPOSE_NO_MAP) maps |= 1u << f->pieceMap[pl->first + i];
        kept[n++] = p;
        // A row's end tile moved: its copies outward, a pitch apart, while each still reaches the piece's clip (the
        // panel-wide row's gutter beside PC's view, which the game's own tiles leave short of the panel's edge). They
        // are this draw's pieces, so the tile's frame, texels, alpha and place in the order are theirs; the game draws
        // nothing more. A copy past the pieces a draw can hold, with the game's own pieces after it, refuses the draw.
        for (int32_t k = 1; side != 0 && (tops >> i & 1u); k++) {
            ComposePiece c = p;
            c.dx += (float) (side * k) * pitch * f->icx;
            if (!(l + c.dx < (float) c.clipRect.x1 && r + c.dx > (float) c.clipRect.x0)) break;
            if (n + (pl->count - i - 1u) >= COMPOSE_MAX_PIECES) {
                over = true;
                break;
            }
            kept[n++] = c;
        }
    }
    memcpy(out->own, kept, n * sizeof kept[0]);
    out->pieces = out->own;
    out->count = (uint8_t) n;
    out->maps = maps;
    if (moved) out->dynamic = 1; // its Top pixels are no map's: no read is answered until the next clear
    if (state == ENTRY_REFUSED || over) out->writes |= COMPOSE_WRITE_REFUSED;
    if (n == 0 && (out->status == COMPOSE_RESOLVED_OK || out->status == COMPOSE_RESOLVED_DEFAULT)) out->status = COMPOSE_RESOLVED_CULLED;
    else if (n != 0 && out->status == COMPOSE_RESOLVED_CULLED) out->status = COMPOSE_RESOLVED_OK;
}

// The y an entrant's Top copy shows this frame, for its game y now (compose.h; play/shot_life.inc's meetings): the
// same rows and numbers as entryY gives each of its draws. Every draw of one instance moves by the one delta.
COMPOSE_COLD uint32_t Compose_entrantTop(const ComposeFrame* frame, uint32_t object, float yStart, float vspeed, float y,
                                         bool cut, float* top) {
    if (!frame->entryRows) return COMPOSE_ENTRANT_NATIVE;
    const ComposePackEntry* e = entryObject(frame->interval, object);
    return e != NULL && entryScope(frame, e) ? entryY(frame, e, yStart, vspeed, y, cut, top) : COMPOSE_ENTRANT_NATIVE;
}

COMPOSE_COLD uint32_t Compose_entrantPlan(const ComposeInterval* interval, float rawViewY, uint32_t object, float yStart,
                                          float vs, ComposeEntrantPlan* plan) {
    *plan = (ComposeEntrantPlan) {0};
    const ComposePackEntry* e = entryObject(interval, object);
    if (e == NULL) return COMPOSE_PLAN_NONE;

    const float yB = (float) (int32_t) rawViewY, yH = yB - 2.0f * interval->caps.hingeRows;
    const bool a = e->mode == COMPOSE_ENTRY_A;
    plan->hingeTop = yH;
    plan->bottomTop = yB;
    plan->rawViewY = rawViewY;
    plan->mode = a ? COMPOSE_PLAN_MODE_A : COMPOSE_PLAN_MODE_A3;
    plan->reach = e->reach;
    plan->hingeRows = interval->caps.hingeRows;
    if (!a) plan->inkBottom = e->ink;
    plan->steps = e->steps;
    if (!isfinite(yStart) || !isfinite(vs) || vs == 0.0f) return COMPOSE_PLAN_UNKNOWN;
    const float y0 = yStart + vs;
    if (!isfinite(y0)) return COMPOSE_PLAN_UNKNOWN;
    plan->firstSight = y0;
    if (vs < 0.0f) return COMPOSE_PLAN_NATIVE;
    const float sT = vs * (float) e->steps;
    if (a) {
        if (!(y0 < yH)) return COMPOSE_PLAN_NATIVE;
        const float u0 = yH - y0, approach = u0 / vs, crossing = ceilf(approach);
        if (!(crossing >= 0.0f && crossing < 0x1p31f)) return COMPOSE_PLAN_UNKNOWN;
        plan->approach = approach;
        plan->crossing = plan->rejoin = (int32_t) crossing;
        plan->rejoinY = yH;
        return u0 < sT ? COMPOSE_PLAN_FAST : COMPOSE_PLAN_REGULAR;
    }

    // The first possible contact is not necessarily the first visible Bottom ink, and the stock ease
    // must rejoin no later than the latter's previous Step. Keep the two facts separate.
    const float crossing = ceilf((e->reach - y0) / vs);
    if (!(crossing >= -0x1p31f && crossing < 0x1p31f)) return COMPOSE_PLAN_UNKNOWN;
    plan->crossing = (int32_t) crossing;
    if (!(y0 < yB) || !(y0 < e->reach) || y0 + e->ink > yB) return COMPOSE_PLAN_NATIVE;
    const int32_t kR = entryRejoin(y0, vs, yB, e->ink, entrySteps(crossing));
    if (kR < 2) return COMPOSE_PLAN_NATIVE;
    const float advance = (float) kR * vs;
    const float u0 = ((y0 - 0.01f) + advance) - y0;
    const float approach = u0 / vs, rejoinY = y0 + advance;
    if (!isfinite(approach) || !isfinite(rejoinY)) return COMPOSE_PLAN_UNKNOWN;
    plan->approach = approach;
    plan->rejoin = kR;
    plan->rejoinY = rejoinY;
    return u0 > sT ? COMPOSE_PLAN_REGULAR : COMPOSE_PLAN_FAST;
}

#if defined(__3DS__) && defined(__GNUC__)
#define COMPOSE_TAIL_CODE __attribute__((noinline, cold, section(".post_hot.text.yellowshot")))
#else
#define COMPOSE_TAIL_CODE COMPOSE_COLD
#endif
COMPOSE_TAIL_CODE static void tailResolve(const ComposeFrame* f, const ComposeSite* site, const ComposeOperands* o,
                                         ComposeResolved* out);

// resolveOn's rare tail, in one cold call (the hot section's bytes): an entrant's or reaction's Top copy
// (entryResolve, on the placement resolveOn answered from), then the observers' and the empty answer's, then a
// yellow-shot tail's copy in place of the pieces. `at` is the placement (at most COMPOSE_MAX_PLACEMENTS) with the
// answering resolver's extend (a uint8_t) at bit 16.
COMPOSE_COLD static void resolveTail(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands,
                                     uint32_t at, ComposeResolved* out) {
    uint32_t place = at & 0xFFFFu;
    if (frame->entryRows && place != COMPOSE_MAX_PLACEMENTS) {
        const ComposePlacement* pl = &frame->placements[place];
        if (pl->stay) pl = stayPlacement(frame, operands, pl);
        entryResolve(frame, site, operands, place, (uint32_t) (pl - frame->placements), at >> 16, out);
    }
    if (frame->observerCount || !out->count) observeResolve(frame, operands, place, out, site);
    if (operands->tail) tailResolve(frame, site, operands, out);
}

// Compose_resolve with the rows' bits `on` (frame->on; lingerDraw's for a copy whose row is off this frame).
COMPOSE_SHARED void resolveOn(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, const ComposeTarget* target,
                              const ComposeClassState* state, uint32_t sequence, const uint8_t* on, ComposeResolved* out) {
    const ComposeInterval* iv = frame->interval;
    out->sequence = sequence;
    out->status = COMPOSE_RESOLVED_OK;
    out->resolver = 0xFFFFu;
    out->classBefore = out->classAfter = 0;
    out->dynamic = out->chainCut = 0;
    out->clears = 0;
    out->source = COMPOSE_SOURCE_NONE;
    out->observers = 0;
    out->writes = 0;
    out->landed = 0;
    out->maps = 0;
    out->observerMissing = out->observerCrossing = out->observerWritten = out->observerUnknown = 0;
    if (COMPOSE_UNLIKELY(target->kind != COMPOSE_TARGET_APPLICATION)) {
        passDraw(frame, out);
        return;
    }
    uint32_t place = 0; // the identity: all of route ORIGINAL
    uint32_t extend = 0; // the answering resolver's
    if (COMPOSE_UNLIKELY(site->call == COMPOSE_CALL_CLEAR)) {
        place = 1; // a clear covers each owned game rectangle once, as the fill does
        out->clears = 1;
    } else if (frame->route == COMPOSE_ROUTE_COMPOSED) {
        if (COMPOSE_UNLIKELY(operands->excursion > 1)) {
            refuseExcursion(frame, out);
            return;
        }
        const ComposePackScene* s = iv->scene;
        uint32_t observers = s->defaultObservers;
        place = chainPlace(frame, site, operands, out, &observers, state, true, &extend, on);
        if (place == COMPOSE_PACK_NONE) {
            place = s->defaultPlacement;
            out->status = COMPOSE_RESOLVED_DEFAULT;
        }
        if (observers) {
            out->observers = (uint8_t) observers;
            out->source = COMPOSE_SOURCE_OBSERVED;
        }
    }
    if (!COMPOSE_UNLIKELY(place == COMPOSE_MAX_PLACEMENTS)) {
        const ComposePlacement* pl = &frame->placements[place];
        // A draw that holds the whole view is not lifted with the arena (a fade covers the HUD's rows too).
        if (COMPOSE_UNLIKELY(pl->stay)) pl = stayPlacement(frame, operands, pl);
        const ComposePiece* pieces = &frame->pieces[pl->first];
        uint32_t count = pl->count;
        out->maps = pl->maps;
        out->writes = (uint8_t) (pl->flags & ~out->clears); // COMPOSE_WRITE_FILL is bit 0, as `clears` is: a clear is no fill
        out->pieces = pieces;
        out->count = (uint8_t) count;
        if (COMPOSE_UNLIKELY(count == 0)) {
            out->status = COMPOSE_RESOLVED_CULLED;
            out->writes = COMPOSE_WRITE_LOST; // no piece this frame: PC's image has the draw and no panel does
        }
        if (operands->boundsKind == COMPOSE_BOUNDS_ACTUAL && count != 0 && !(operands->bounds[0] > operands->bounds[2])) {
            const uint8_t* map = &frame->pieceMap[pl->first];
            if (COMPOSE_UNLIKELY(extend & COMPOSE_EXTEND_GEOMETRY)) keepExtended(frame, operands, pieces, map, count, out);
            else cullPieces(frame, operands, pieces, map, count, out);
        } else if (COMPOSE_UNLIKELY(out->writes & (COMPOSE_WRITE_GATED | COMPOSE_WRITE_REPEATS))) {
            gateUnbounded(operands, out);
        }
    }
    // One cold tail for the observers and the per-draw projections (test_abi5's hot-section limit).
    if (COMPOSE_UNLIKELY(!out->count || (frame->observerCount | frame->entryRows | operands->tail)))
        resolveTail(frame, site, operands, place | extend << 16, out);
}

// A draw whose operands name a latched tail (compose.h "a held yellow shot's tail"). Its pieces are the copy's, every
// one a dynamic piece cut by the draw's own bounds as a table placement's are (a GATED piece waits for the instance's
// bit; a LANDS piece lands it), its maps none; the rest of the chain's answer
// (resolver, class bits, observers, source, writes but GATED and REPEATS) stays. No copy of this object in the slot
// (the caller names the slot by the drawing instance, ctr_m0b.inc m0bTailSlot): no piece (never the live place a later
// row gives the object).
COMPOSE_TAIL_CODE static void tailResolve(const ComposeFrame* f, const ComposeSite* site, const ComposeOperands* o,
                                         ComposeResolved* out) {
    if (out->status == COMPOSE_RESOLVED_PASS || out->clears || f->route != COMPOSE_ROUTE_COMPOSED) return;
    const ComposeTails* t = f->tails;
    const ComposeTailCopy* c = t != NULL && t->count >= o->tail && COMPOSE_TAILS_MAX >= o->tail ? &t->copy[o->tail - 1u] : NULL;
    // (The count read once, before the copy: cullPieces's callers keep their known range of counts, and with it its
    // hot code, test_abi5.)
    uint32_t count = c != NULL ? c->count : 0u;
    out->pieces = out->own;
    out->maps = 0;
    out->dynamic = 1;
    out->landed = 0;
    out->writes = (uint8_t) (out->writes & ~(COMPOSE_WRITE_GATED | COMPOSE_WRITE_REPEATS));
    if (count == 0 || count > COMPOSE_MAX_PIECES || c->object != site->object) {
        out->count = 0;
        out->status = COMPOSE_RESOLVED_CULLED;
        out->writes |= COMPOSE_WRITE_REFUSED | COMPOSE_WRITE_LOST;
        return;
    }
    memcpy(out->own, c->pieces, count * sizeof c->pieces[0]);
    out->count = (uint8_t) count;
    out->status = COMPOSE_RESOLVED_OK;
    if (o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(o->bounds[0] > o->bounds[2])) {
        cullPieces(f, o, out->own, NULL, count, out);
        return;
    }
    uint32_t n = 0;
    for (uint32_t i = 0; count > i; i++)
        if (o->landed || !(c->pieces[i].flags & COMPOSE_PIECE_GATED)) out->own[n++] = c->pieces[i];
    out->count = (uint8_t) n;
    if (n == 0) out->status = COMPOSE_RESOLVED_CULLED;
}

// Whether `site`'s object has a latched tail on this frame (compose.h "a held yellow shot's tail"): its draws are
// then the composer's own per draw, a tail's by its copy and a live one's by its rows (Compose_specPlace).
COMPOSE_TAIL_CODE static bool tailSite(const ComposeFrame* f, const ComposeSite* site) {
    const ComposeTails* t = f->tails;
    for (uint32_t i = 0; t != NULL && t->count > i && COMPOSE_TAILS_MAX > i; i++)
        if (t->copy[i].count != 0 && t->copy[i].object == site->object) return true;
    return false;
}

// Whether `site`'s draws are the composer's own, per draw, so no rule and no operand-free answer is the object's: an
// entrant in its scope or a reaction child (entrySite), or an object with a latched tail (tailSite). The one check for
// Compose_specRule, Compose_specRuleEx and Compose_specPlace: a site one of them forgot would let Neon-X keep a rule
// that skips the per-draw answer (a tail's copy dropped by the live placement's cull, yellow5015 P3).
static inline __attribute__((always_inline)) bool specOwnSite(const ComposeFrame* f, const ComposeSite* site) {
    return (COMPOSE_UNLIKELY(f->entryRows) && entrySite(f, site)) || (COMPOSE_UNLIKELY(f->tails != NULL) && tailSite(f, site));
}

COMPOSE_TAIL_CODE uint32_t Compose_tailPieces(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands,
                                             const ComposeClassState* state, ComposePiece out[COMPOSE_MAX_PIECES], uint16_t* resolver) {
    *resolver = 0xFFFFu;
    if (frame->route != COMPOSE_ROUTE_COMPOSED || frame->status != COMPOSE_FRAME_OK || site->call == COMPOSE_CALL_CLEAR) return 0;
    ComposeOperands o = *operands;
    o.tail = 0;
    o.landed = 1;
    ComposeResolved r;
    r.resolver = 0xFFFFu;
    r.count = 0;
    uint32_t observers = 0, extend = 0;
    // The draw's own walk first (its bounds decide a CALL_BOUNDS or COVER row as they decided the draw).
    uint32_t place = chainPlace(frame, site, &o, &r, &observers, state, true, &extend, NULL);
    const ComposePiece* src;
    uint32_t n;
    if (place == COMPOSE_MAX_PLACEMENTS) {
        // A two-endpoint row's own pieces, uncut: the same row asked again with no bounds.
        uint16_t id = r.resolver;
        o.boundsKind = COMPOSE_BOUNDS_UNKNOWN;
        if (chainPlace(frame, site, &o, &r, &observers, state, true, &extend, NULL) != COMPOSE_MAX_PLACEMENTS || r.resolver != id) return 0;
        src = r.own;
        n = r.count;
    } else {
        if (place == COMPOSE_PACK_NONE) place = frame->interval->scene->defaultPlacement;
        if (place >= frame->placementCount) return 0;
        const ComposePlacement* pl = &frame->placements[place];
        if (pl->stay) pl = stayPlacement(frame, operands, pl);
        src = &frame->pieces[pl->first];
        n = pl->count;
    }
    if (n == 0 || n > COMPOSE_MAX_PIECES || (extend & COMPOSE_EXTEND_GEOMETRY)) return 0;
    for (uint32_t i = 0; n > i; i++) {
        ComposePiece p = src[i];
        if (p.panel >= COMPOSE_PANELS || p.op != COMPOSE_OP_TRANSLATE || (p.flags & COMPOSE_PIECE_REPEAT)) return 0;
        p.placement = COMPOSE_PLACEMENT_DYNAMIC;
        p.flags = (uint8_t) (p.flags | COMPOSE_PIECE_DYNAMIC | COMPOSE_PIECE_UNCULLED);
        out[i] = p;
    }
    *resolver = r.resolver;
    return n;
}

COMPOSE_HOT void Compose_resolve(const ComposeFrame* frame, const ComposeSite* site, uint32_t instance, const ComposeOperands* operands,
                                 const ComposeTarget* target, const ComposeClassState* state, uint32_t sequence, ComposeResolved* out) {
    (void) instance;
    resolveOn(frame, site, operands, target, state, sequence, NULL, out);
}

// A clear's commit (once a frame or so): the history starts over at the panels it coloured. (Cold, as commitMoved:
// Compose_commit's hot bytes are its common path's, rev 18.)
COMPOSE_COLD static void commitClear(ComposeClassState* state, const ComposeFrame* frame, const ComposeResolved* resolved) {
    state->mapsUsed = 0;
    state->dynamicUsed = state->stale = state->mixed = state->wrote = state->filled = state->fillLoose = 0;
    state->contributorMissing = 0;
    state->missingLive = 0; // (all ink before the clear is gone from PC's image too)
    state->cleared = 1; // the baseline: from here the history is the composer's own
    state->mapKey = frame->mapKey;
    // (on the panels it coloured: a panel the game moves to later holds what it held)
    state->clearPanels = 0;
    for (uint32_t i = 0; resolved->count > i; i++) {
        if (resolved->pieces[i].panel < COMPOSE_PANELS) state->clearPanels |= (uint8_t) (1u << resolved->pieces[i].panel);
    }
}

// The maps moved since the last write (a lift moved, or a following observer's probe changed): what is there is under
// no map of this frame's (a moving or following observer's own included: its history is mixed).
COMPOSE_COLD static void commitMoved(ComposeClassState* state, const ComposeFrame* frame) {
    if (state->mapsUsed != 0 || state->dynamicUsed) {
        state->stale = 1;
        state->mixed |= frame->observersMoving;
        if (frame->interval != NULL) state->mixed |= frame->interval->observersWhen;
    }
    state->mapsUsed = 0;
    state->mapKey = frame->mapKey;
}

// Whether a marked answer is every draw's of its object and key this frame (compose.h, "A row's answer for the frame"):
// no row of the chain before the answering one is on with the key (the default: no row of it at all), and the chain
// feeds no observer. Fail-closed: such a row stops it even where it can answer nothing.
// The placement a marked answer has (compose.h, "A row's answer for the frame"): a marked row is FIXED or PIECES
// with no stay, so it is the row's place[0] (the default's: the scene's).
COMPOSE_COLD uint32_t Compose_answerPlace(const ComposeFrame* frame, const ComposeResolved* resolved) {
    if (!Compose_answerUniform(frame, resolved)) return COMPOSE_ANSWER_NONE;
    const ComposeInterval* iv = frame->interval;
    if (resolved->resolver == 0xFFFFu) return iv->scene->defaultPlacement;
    return iv->resolvers[resolved->resolver].place[0];
}

#if !defined(__3DS__) || (defined(ENABLE_WAD16) && defined(CTRPORT_M0B) && defined(CTRPORT_DRAWPATH))
#ifdef __3DS__
__attribute__((noipa))
#endif
COMPOSE_COLD bool Compose_answerStackedStream(const ComposeFrame* frame, const ComposeResolved* resolved) {
    const ComposeInterval* iv = frame->interval;
    if (iv == NULL || resolved->resolver >= iv->scene->resolverCount) return false;
    const ComposePackResolver* r = &iv->resolvers[resolved->resolver];
    if (r->kind != COMPOSE_KIND_CALL_BOUNDS || r->extend != COMPOSE_EXTEND_NONE) return false;
    uint32_t branches = (r->flags & COMPOSE_RESOLVER_STRADDLE) ? 4u : 3u;
    for (uint32_t k = 0; k < branches; ++k) {
        if (r->place[k] >= iv->scene->placementCount) return false;
        const ComposePackPlacement* p = &iv->placements[r->place[k]];
        if (p->stay != 0) return false;
        uint32_t top = 0;
        for (uint32_t t = p->first; t < p->first + p->count; ++t) {
            const ComposePackTemplate* piece = &iv->templates[t];
            if (piece->panel != COMPOSE_PANEL_TOP) continue;
            if (piece->op != COMPOSE_OP_TRANSLATE || piece->geom != COMPOSE_GEOM_WHOLE || piece->flags != 0 ||
                piece->flags2 != 0 || piece->channel != 0 || piece->dy0 != 240 || piece->dyLift != -1 ||
                piece->dyHinge != 1 || piece->dyProbe != COMPOSE_PACK_NONE) return false;
            ++top;
        }
        if (top != 1) return false;
    }
    return true;
}
#endif

COMPOSE_COLD bool Compose_keepable(const ComposeFrame* frame, const ComposeSite* site, const ComposeResolved* resolved) {
    if (!Compose_answerUniform(frame, resolved)) return false;
    const ComposeInterval* iv = frame->interval;
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
    if (chain == 0) return resolved->resolver == 0xFFFFu;
    const uint16_t* c = &iv->chains[chain - 1u];
    if ((iv->scene->flags & COMPOSE_SCENE_MARGIN) && (c[-2] & 255u)) return false;
    const uint16_t* last = c + (c[0] >> 8);
    if (c[0] & 0xFFu) return false;
    uint32_t key = Compose_siteKey(site);
    while (c != last) {
        uint32_t id = *++c;
        if (id == resolved->resolver) return true;
        const ComposePackResolver* r = &iv->resolvers[id];
        if (frame->on[id] && !((key ^ r->key) & r->mask)) return false;
    }
    return resolved->resolver == 0xFFFFu;
}

// A contributor's draw under a map other than its observer's: the lifted arena's continuation of its upper rows on the
// other panel, or a fixed observer's plane continued past the hinge (Omega Flowey's `view`). The draw
// can neither supply nor corrupt the read if that map is on the other panel and its entire PC source is outside the
// declared read rows. Any other map faults the read.
COMPOSE_COLD static bool contributorOtherMap(const ComposeFrame* frame, uint32_t observer, uint32_t mine, uint32_t others) {
    if (!mine) return true;
    uint32_t panel = frame->mapPanel[__builtin_ctz(mine)];
    float first = (float) frame->observerRows[observer][0], last = (float) frame->observerRows[observer][1];
    while (others) {
        uint32_t map = (uint32_t) __builtin_ctz(others);
        if (map >= frame->mapCount || frame->mapPanel[map] == panel) return true;
        float top = (float) frame->mapRect[map].y0 - frame->mapDy[map];
        float bottom = (float) frame->mapRect[map].y1 - frame->mapDy[map];
        if (top < last && bottom > first) return true;
        others &= others - 1u;
    }
    return false;
}

// Known missing ink (a runtime observer's): its rows join that observer's span. A draw whose rows are no span (the
// runtime proof did not write them) is missing on the whole declared range, as ink of unknown rows is.
COMPOSE_COLD static void addMissingRows(ComposeClassState* state, const ComposeResolved* resolved, uint32_t known) {
    uint8_t top = resolved->missingRows[0], bottom = resolved->missingRows[1];
    uint16_t left = resolved->missingCols[0], right = resolved->missingCols[1];
    while (known) {
        uint32_t i = (uint32_t) __builtin_ctz(known);
        known &= known - 1u;
        uint8_t bit = (uint8_t) (1u << i), *rows = state->missingRows[i];
        uint16_t* cols = state->missingCols[i];
        if (top >= bottom || left >= right) {
            state->contributorMissing |= bit;
        } else if (!(state->missingLive & bit)) {
            state->missingLive |= bit;
            rows[0] = top, rows[1] = bottom;
            cols[0] = left, cols[1] = right;
        } else {
            if (top < rows[0]) rows[0] = top;
            if (bottom > rows[1]) rows[1] = bottom;
            if (left < cols[0]) cols[0] = left;
            if (right > cols[1]) cols[1] = right;
        }
    }
}

// Retain the association only at the authoritative commit, not on a speculative resolve or a shadow history.
COMPOSE_COLD static void addObservedMissing(ComposeClassState* state, const ComposeResolved* resolved, uint32_t known,
                                            const ComposeFrame* frame) {
    ComposeReadInk* ink = frame->readInk;
    if ((known & 1u) && ink && ink->owner == state) {
        if (!(state->missingLive & 1u)) ink->count = 0;
        if (ink->count == COMPOSE_READ_INK_MAX) ink->count++;
        else if (ink->count < COMPOSE_READ_INK_MAX) {
            ink->rect[ink->count++] = (ComposeRect) {resolved->missingCols[0], resolved->missingRows[0],
                                                    resolved->missingCols[1], resolved->missingRows[1]};
        }
    }
    addMissingRows(state, resolved, known);
}

// A contributor's draw against each observer it feeds (rare: only a scene with declared observers).
COMPOSE_COLD static void commitObserved(ComposeClassState* state, const ComposeFrame* frame, const ComposeResolved* resolved) {
    if ((resolved->writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_HOLDS)) == COMPOSE_WRITE_FILL) state->fillLoose = 1;
    uint8_t runtime = frame->observersRuntime;
    if (runtime) {
        // Ink of unknown rows refuses every read of the observer; known ink only the reads that meet its rows.
        state->contributorMissing |= (uint8_t) (resolved->observerMissing & resolved->observerUnknown);
        uint32_t known = resolved->observerMissing & (uint32_t) ~resolved->observerUnknown;
        if (known) addObservedMissing(state, resolved, known, frame);
        state->mixed |= resolved->observerCrossing;
        state->wrote |= resolved->observerWritten;
    }
    if (resolved->writes & COMPOSE_WRITE_CROSSES) state->mixed |= (uint8_t) (frame->observersMoving & ~(resolved->observers | runtime));
    state->mixed |= (uint8_t) (resolved->observerUnknown & ~runtime); // the no-object guard's (observeResolve)
    for (uint32_t i = 0; frame->observerCount > i; i++) {
        uint8_t bit = (uint8_t) (1u << i);
        if (!(resolved->observers & bit) || (runtime & bit)) continue;
        uint32_t mine = frame->observerMap[i], others = resolved->maps & ~mine;
        if (resolved->dynamic || (resolved->writes & COMPOSE_WRITE_LOST) ||
            (others && contributorOtherMap(frame, i, mine, others)))
            state->mixed |= bit;
        if (resolved->count != 0 && (!(frame->observersMoving & bit) || (resolved->maps & mine)))
            state->wrote |= bit;
    }
}

COMPOSE_HOT void Compose_commit(ComposeClassState* state, const ComposeFrame* frame, const ComposeResolved* resolved) {
    state->epoch = frame->epoch;
    state->sequence = resolved->sequence;
    if (resolved->status == COMPOSE_RESOLVED_PASS) return;
    if (COMPOSE_UNLIKELY(resolved->clears)) {
        commitClear(state, frame, resolved);
        return;
    }
    if (resolved->resolver != 0xFFFFu) state->cls[resolved->resolver] = resolved->classAfter;
    if (COMPOSE_UNLIKELY(state->mapKey != frame->mapKey)) commitMoved(state, frame);
    // A draw culled whole still names its placement's maps: it is in PC's image and outside each of them.
    state->mapsUsed |= resolved->maps;
    state->dynamicUsed |= resolved->dynamic;
    if (COMPOSE_UNLIKELY(resolved->writes)) {
        state->filled |= (uint8_t) (resolved->writes & COMPOSE_WRITE_FILL);
        if (resolved->writes & COMPOSE_WRITE_LOST) state->stale = 1;
    }
    // (a fill and a crossing write, of any class, go there too: what a declared read looks at)
    if (COMPOSE_UNLIKELY(resolved->observers | resolved->observerMissing | resolved->observerUnknown |
                         (resolved->writes & (COMPOSE_WRITE_FILL | COMPOSE_WRITE_CROSSES)))) commitObserved(state, frame, resolved);
}

// ===[ A destroyed hazard's lingering copy ]===

COMPOSE_COLD bool Compose_lingers(const ComposeInterval* interval, uint32_t siteObject) {
    const ComposeInterval* iv = interval;
    if (iv == NULL || iv->route != COMPOSE_ROUTE_COMPOSED || siteObject >= iv->objectCount || iv->dense[siteObject] == 0) return false;
    const uint16_t* c = &iv->chains[iv->dense[siteObject] - 1u];
    for (uint32_t i = 1; (uint32_t) (c[0] >> 8) >= i; i++) {
        if (iv->resolvers[c[i]].extend & COMPOSE_EXTEND_LINGER) return true;
    }
    return false;
}

COMPOSE_LINGER_CODE bool Compose_lingersAtStep(const ComposeInterval* interval, uint32_t siteObject) {
    const ComposeInterval* iv = interval;
    if (iv == NULL || iv->route != COMPOSE_ROUTE_COMPOSED || siteObject >= iv->objectCount || iv->dense[siteObject] == 0) return false;
    const uint16_t* c = &iv->chains[iv->dense[siteObject] - 1u];
    const uint32_t step = COMPOSE_EXTEND_LINGER | COMPOSE_EXTEND_LINGER_STEP;
    for (uint32_t i = 1; (uint32_t) (c[0] >> 8) >= i; i++) {
        if ((iv->resolvers[c[i]].extend & step) == step) return true;
    }
    return false;
}

COMPOSE_COLD void Compose_lingerClear(ComposeLingerPool* pool) { memset(pool, 0, sizeof *pool); }

// ===[ Whether an instance can hurt the SOUL ]===

COMPOSE_COLD bool Compose_isHazard(const ComposeInterval* interval, uint32_t siteObject) {
    const ComposeInterval* iv = interval;
    if (iv == NULL || iv->route != COMPOSE_ROUTE_COMPOSED || iv->safe == NULL || siteObject >= iv->objectCount) return true;
    uint32_t word = siteObject / 32u, bit = 1u << (siteObject & 31u);
    if ((iv->known[word] & bit) == 0) return true; // known in no scene of the pack
    uint32_t rank = (uint32_t) __builtin_popcount(iv->known[word] & (bit - 1u));
    for (uint32_t k = 0; word > k; k++) rank += (uint32_t) __builtin_popcount(iv->known[k]);
    return ((iv->safe[rank / 32u] >> (rank & 31u)) & 1u) == 0;
}

// The ended copies' slots are freed; the others keep their order.
COMPOSE_COLD static void lingerCompact(ComposeLingerPool* pool) {
    uint32_t n = 0;
    for (uint32_t i = 0; pool->count > i && COMPOSE_LINGER_MAX > i; i++) {
        if (!(pool->copy[i].state & COMPOSE_LINGER_LIVE)) continue;
        if (n != i) pool->copy[n] = pool->copy[i];
        n++;
    }
    for (uint32_t i = n; pool->count > i && COMPOSE_LINGER_MAX > i; i++) memset(&pool->copy[i], 0, sizeof pool->copy[i]);
    pool->count = (uint16_t) n;
}

// A copy of the snapshot where it is, with its look: no motion yet, not live.
COMPOSE_COLD static void lingerFill(ComposeLingerCopy* c, const ComposeLingerSnap* snap) {
    memset(c, 0, sizeof *c);
    c->x = snap->x, c->y = snap->y;
    c->image = snap->image;
    c->angle = snap->angle;
    c->xscale = snap->xscale, c->yscale = snap->yscale, c->alpha = snap->alpha;
    c->blend = snap->blend;
    c->sprite = snap->sprite;
    c->depth = snap->depth;
    c->instance = snap->instance;
    c->object = snap->object;
    c->landed = snap->landed != 0;
    c->resolver = 0xFFFFu; // its first draw's
}

COMPOSE_COLD static int32_t lingerTake(ComposeLingerPool* pool, const ComposeLingerSnap* snap) {
    float stepX = snap->x - snap->xPrev, stepY = snap->y - snap->yPrev, growX = 0.0f, growY = 0.0f;
    if (snap->deltas >= 2) {
        growX = stepX - (snap->xPrev - snap->xPrev2);
        growY = stepY - (snap->yPrev - snap->yPrev2);
    }
    float angleStep = snap->angle - snap->anglePrev;
    // One sum finds a value that is no number or no finite one.
    float all = snap->x + snap->y + stepX + stepY + growX + growY + snap->image + snap->imageStep + snap->angle + angleStep +
                snap->xscale + snap->yscale + snap->alpha;
    if (snap->deltas == 0 || !(all - all == 0.0f) || (stepX == 0.0f && stepY == 0.0f)) return COMPOSE_LINGER_STILL;
    if (pool->count >= COMPOSE_LINGER_MAX) lingerCompact(pool);
    if (pool->count >= COMPOSE_LINGER_MAX) {
        pool->refused++;
        return COMPOSE_LINGER_FULL;
    }
    ComposeLingerCopy* c = &pool->copy[pool->count];
    lingerFill(c, snap);
    c->stepX = stepX, c->stepY = stepY, c->growX = growX, c->growY = growY;
    c->imageStep = snap->imageStep;
    c->angleStep = angleStep;
    c->state = COMPOSE_LINGER_LIVE | COMPOSE_LINGER_FRESH;
    pool->taken++;
    pool->count++;
    if (pool->count > pool->most) pool->most = pool->count;
    return (int32_t) pool->count - 1;
}

#ifdef COMPOSE_LINGER_EXCURSION
// The sample's Step keys PRIMARY. Either Bottom result is consumed by observation or cleared by the next draw.
enum { LINGER_PRIMARY = 16, LINGER_BOTTOM_READY = 32, LINGER_BOTTOM_EMPTY = 64,
       LINGER_BOTTOM_RESULT = LINGER_BOTTOM_READY | LINGER_BOTTOM_EMPTY };

COMPOSE_COLD int32_t Compose_lingerTakeExcursion(ComposeLingerPool* pool, const ComposeInterval* interval,
                                                  const ComposeLingerSnap* snap, const ComposeExcursion* record,
                                                  uint32_t lifetime, uint32_t executedStep) {
    if (!Compose_lingers(interval, snap->object)) return COMPOSE_LINGER_NOT;
    uint32_t kind = Compose_motionKind(interval, snap->object);
    if (kind == COMPOSE_MOTION_NONE) return lingerTake(pool, snap);
    if (kind != COMPOSE_MOTION_SPRITE && kind != COMPOSE_MOTION_INSTANCE) return COMPOSE_LINGER_EXCURSION_KIND;
    if (!record) return COMPOSE_LINGER_NO_EXCURSION;
    if (!record->sampled) return COMPOSE_LINGER_EXCURSION_UNSAMPLED;
    if (record->lifetime != lifetime) return COMPOSE_LINGER_EXCURSION_GENERATION;
    if (executedStep - record->step > INT32_MAX) return COMPOSE_LINGER_EXCURSION_STEP;
    int32_t slot = lingerTake(pool, snap);
    if (slot >= 0) {
        ComposeLingerCopy* c = &pool->copy[slot];
        c->state |= COMPOSE_LINGER_TRACKED;
        c->excursion = *record;
        c->takenStep = executedStep;
    }
    return slot;
}

COMPOSE_COLD bool Compose_lingerTracksExcursion(const ComposeLingerPool* pool, uint32_t slot) {
    const uint8_t bits = COMPOSE_LINGER_TRACKED | COMPOSE_LINGER_LIVE;
    return slot < pool->count && slot < COMPOSE_LINGER_MAX && (pool->copy[slot].state & bits) == bits;
}

COMPOSE_COLD void Compose_lingerEndTurn(ComposeLingerPool* pool) {
    for (uint32_t i = 0; i < pool->count; i++)
        if (pool->copy[i].state & COMPOSE_LINGER_TRACKED) pool->copy[i].state = 0;
}
#endif

COMPOSE_COLD int32_t Compose_lingerTake(ComposeLingerPool* pool, const ComposeInterval* interval, const ComposeLingerSnap* snap) {
#ifdef COMPOSE_LINGER_EXCURSION
    return Compose_lingerTakeExcursion(pool, interval, snap, NULL, 0, 0);
#else
    if (!Compose_lingers(interval, snap->object)) return COMPOSE_LINGER_NOT;
    return lingerTake(pool, snap);
#endif
}

COMPOSE_COLD void Compose_lingerStep(ComposeLingerPool* pool, const ComposeFrame* frame) {
    lingerCompact(pool);
    if (frame->held) return; // no Step ran: nothing moved and nothing was taken
    for (uint32_t i = 0; pool->count > i; i++) {
        ComposeLingerCopy* c = &pool->copy[i];
#ifdef COMPOSE_LINGER_EXCURSION
        c->state &= (uint8_t) ~LINGER_BOTTOM_RESULT;
#endif
        if (c->state & COMPOSE_LINGER_FRESH) {
            c->state &= (uint8_t) ~COMPOSE_LINGER_FRESH; // taken in the Step this frame shows: it is where it was destroyed
            continue;
        }
        riserStep(c, frame->interval); // (by the row's law, or on the parabola)
        if (c->age != 255) c->age++;
    }
}

// A lingering copy's answer on the stylus's whole frame of a split interval: what Compose_resolve answers it on the
// split's frame with the same state. That frame's table has only the identity
// and the fill, but the split's state stepped as on its own frames (the rows' `on` and lines, the lift, the ride, the
// fades, the probes: Compose_frame keeps the build's numbers in splitLift and the rest), so the copy's placement is
// made here from the pack as Compose_frame makes it for the split: both panels' windows, the interval's own game
// panel. Nothing of it is drawn; it decides whether the copy goes on. (The frame's own checks of the split's whole
// table, two pieces with a pixel in common, are not made: such a split frame faults and the interval ends.)
COMPOSE_SHARED void splitResolveOn(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* o,
                                   const uint8_t* on, ComposeResolved* out) {
#define COMPOSE_SPLIT_ON on
#include "compose_split_resolve.inc"
#undef COMPOSE_SPLIT_ON
}

COMPOSE_COLD static void splitResolve(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* o, ComposeResolved* out) {
#define COMPOSE_SPLIT_ON NULL
#include "compose_split_resolve.inc"
#undef COMPOSE_SPLIT_ON
}

// Keep a taken copy's own row on after its phase or predicate ends. Earlier rows still get first refusal.
COMPOSE_LINGER_CODE static void lingerResolve(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* o,
                                              const ComposeClassState* state, uint32_t sequence, uint16_t resolver,
                                              bool whole, ComposeResolved* out) {
    if (resolver == 0xFFFFu || frame->on[resolver]) {
        if (whole) {
            splitResolve(frame, site, o, out);
        } else {
            ComposeTarget target = {COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0};
            Compose_resolve(frame, site, 0, o, &target, state, sequence, out);
        }
    } else {
        uint8_t on[COMPOSE_MAX_RESOLVERS + 1];
        memcpy(on, frame->on, sizeof on);
        on[resolver] = 1;
        if (whole) {
            splitResolveOn(frame, site, o, on, out);
        } else {
            ComposeTarget target = {COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0};
            resolveOn(frame, site, o, &target, state, sequence, on, out);
        }
    }
    if (whole) {
        out->sequence = sequence;
        if (out->resolver != 0xFFFFu) out->classBefore = out->classAfter = state->cls[out->resolver];
    }
}

COMPOSE_COLD static bool lingerDraw(ComposeLingerCopy* c, const ComposeFrame* frame, const float bounds[4],
                                     const ComposeClassState* state, uint32_t sequence, uint8_t active, ComposeResolved* out) {
    const ComposeInterval* iv = frame->interval;
    // The stylus's whole frame of a split interval: PC's image has no such draw, and the split's state goes on.
    // Nothing of the copy is drawn, but its life is the split's: it goes on, ends or lands on this
    // frame exactly as on the split's frame with the same state (the stylus off), so the next split frame has the copy
    // that frame would have had (the same per-copy row override applies on both routes).
    bool whole = frame->status == COMPOSE_FRAME_OK && iv != NULL && iv->route == COMPOSE_ROUTE_COMPOSED &&
                 frame->route != COMPOSE_ROUTE_COMPOSED && frame->reason == COMPOSE_ORIGINAL_TOUCH && frame->stepped;
    c->state &= (uint8_t) ~COMPOSE_LINGER_LIVE; // over, unless what follows keeps it
    if (!whole && (frame->status != COMPOSE_FRAME_OK || iv == NULL || frame->route != COMPOSE_ROUTE_COMPOSED)) return false;
    if (!(bounds[0] <= bounds[2]) || !(bounds[1] <= bounds[3])) return false;
    ComposeSite site = {c->object, COMPOSE_EVENT_DRAW, COMPOSE_CALL_SPRITE, c->sprite};
    ComposeOperands o;
    memset(&o, 0, sizeof o);
    o.instY = c->y, o.x = c->x, o.y = c->y;
    memcpy(o.bounds, bounds, sizeof o.bounds);
    o.boundsKind = COMPOSE_BOUNDS_ACTUAL;
    o.landed = c->landed;
    o.excursion = active;
    lingerResolve(frame, &site, &o, state, sequence, c->resolver, whole, out);
    // The copy is the row's that says it lingers, the one that answered its first draw: another answer (an earlier
    // row, the default placement at its first draw, another row that lingers) ends it. A draw-retired copy's row
    // (Compose_lingerTakeRetired) is the one that answers its first draw, and says nothing of lingering.
    // Its pieces are a table's, culled by the bounds into the answer's own storage.
    const bool retired = (c->state & COMPOSE_LINGER_RETIRED) != 0;
    if (out->resolver == 0xFFFFu || (!retired && !(iv->resolvers[out->resolver].extend & COMPOSE_EXTEND_LINGER)) || out->dynamic ||
        out->status == COMPOSE_RESOLVED_PASS || (out->count != 0 && out->pieces != out->own))
        return false;
    if (c->resolver == 0xFFFFu) c->resolver = out->resolver;
    if (c->resolver != out->resolver) return false;
    // (the copy bit and the past-240 bit, never the Step take's: any other mix reads as a "to_panel_edge" row's copy)
    // (never a draw-retired copy's: its row has no copy bit)
    const bool below = (iv->resolvers[out->resolver].extend & (COMPOSE_EXTEND_LINGER | COMPOSE_EXTEND_LINGER_STEP | COMPOSE_EXTEND_LINGER_BELOW)) ==
                       (COMPOSE_EXTEND_LINGER | COMPOSE_EXTEND_LINGER_BELOW);
    bool unlanded = (out->writes & COMPOSE_WRITE_GATED) != 0 && !c->landed;
    // The answer above is a live draw's: a waiting piece is in it only with the copy's bit. The copy lands as a live
    // draw does, whole on a landing piece, but on one the COPY shows: the answer's bottom piece can be one whose
    // rows are all PC's, and those the copy does not draw.
    bool lands = false;
    float l = (bounds[0] - frame->viewX) * frame->icx, t = (bounds[1] - frame->viewY) * frame->icy;
    float r = (bounds[2] - frame->viewX) * frame->icx, b = (bounds[3] - frame->viewY) * frame->icy;
    uint32_t n = 0, maps = 0;
    bool spoils = false;
    for (uint32_t i = 0; out->count > i; i++) {
        ComposePiece p = out->own[i];
        if (p.op != COMPOSE_OP_TRANSLATE || p.panel >= COMPOSE_PANELS) return false;
        // A draw-retired skull continues only on the stacked Top column. Check the answered piece, not a second
        // lookup of a placement that might not have answered this draw.
        if (retired && (p.panel != COMPOSE_PANEL_TOP || !(p.flags & COMPOSE_PIECE_GATED) ||
                        p.dy != (float) (ROWS + (int32_t) frame->hingeRows - frame->splitLift))) continue;
        if (below) {
            // Past PC row 240: whole through the bottom panel's piece, while the picture reaches past that row and
            // has a row on the piece; never the top panel's.
            if (!(p.panel == COMPOSE_PANEL_BOTTOM && b > (float) ROWS && p.clipRect.y0 < p.clipRect.y1 &&
                  t + p.dy < (float) p.clipRect.y1 && b + p.dy > (float) p.clipRect.y0)) continue;
        } else {
            // The rows above PC row 0, which is at the piece's offset: the panel rows whose centre is above it.
            float v = p.dy - 0.5f;
            int32_t y0 = v > -1024.0f ? (1024.0f > v ? (int32_t) v : 1024) : -1024; // also an offset that is no number
            if ((float) y0 < v) y0++;
            clipRows(&p.clipRect, -1024, y0);
            if (p.clipRect.y0 >= p.clipRect.y1 || !(t + p.dy < (float) p.clipRect.y1)) continue;
        }
        if ((p.flags & COMPOSE_PIECE_LANDS) && !(t + p.dy < (float) p.clipRect.y0)) lands = true;
        uint32_t map = COMPOSE_NO_MAP;
        if (frame->placementCount > p.placement) {
            const ComposePlacement* pl = &frame->placements[p.placement];
            for (uint32_t k = 0; pl->count > k; k++) {
                if (frame->pieces[pl->first + k].copy == p.copy) map = frame->pieceMap[pl->first + k];
            }
        }
        if (map != COMPOSE_NO_MAP) maps |= 1u << map;
        // Its pixels are above PC row 0 under its own map, and may be inside the rows another map of the panel shows:
        // a read through that one would take them for the game's.
        for (uint32_t k = 0; frame->mapCount > k; k++) {
            const ComposeRect* m = &frame->mapRect[k];
            if (k != map && frame->mapPanel[k] == p.panel && m->y0 < p.clipRect.y1 && m->y1 > p.clipRect.y0) spoils = true;
        }
        p.placement = COMPOSE_PLACEMENT_DYNAMIC;
        p.flags = (uint8_t) ((p.flags & ~(COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS | COMPOSE_PIECE_UNCULLED)) | COMPOSE_PIECE_DYNAMIC);
        out->own[n++] = p;
    }
    out->pieces = out->own;
    out->count = (uint8_t) n;
    out->status = n != 0 ? COMPOSE_RESOLVED_OK : COMPOSE_RESOLVED_CULLED;
    out->classAfter = out->classBefore;
    out->dynamic = spoils; // no read is answered until the next clear, as after any draw of its own pieces
    out->chainCut = 0;     // a linger's copy is no chain's (only resolveTwo cuts one)
    out->clears = 0;
    out->source = COMPOSE_SOURCE_NONE;
    out->observers = 0;    // PC's image has no such draw: it contributes to nothing
    out->writes = 0;
    out->landed = 0;
    out->maps = n != 0 ? maps : 0u;
    if (n != 0) {
        if (lands) c->landed = 1; // it is whole on a landing piece it shows, as a live draw that has landed
        c->state |= COMPOSE_LINGER_LIVE | COMPOSE_LINGER_SHOWN;
        if (!whole) return true;
        // The whole frame: the split would have shown it here, and PC's picture is this frame's. Nothing to draw.
        out->count = 0;
        out->status = COMPOSE_RESOLVED_CULLED;
        out->dynamic = 0;
        out->maps = 0;
        return false;
    }
    // Nothing of it this frame. One that has shown has left; one that has not waits while it can still come up (a copy
    // past PC row 240 never comes back down to wait for).
    if (!below && !(c->state & COMPOSE_LINGER_SHOWN) && c->stepY < 0.0f && r > 0.0f && l < 320.0f && !unlanded && c->age < COMPOSE_LINGER_WAIT &&
        b > -(float) (4 * ROWS))
        c->state |= COMPOSE_LINGER_LIVE;
    return false;
}

COMPOSE_COLD bool Compose_lingerDraw(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame, const float bounds[4],
                                     const ComposeClassState* state, uint32_t sequence, ComposeResolved* out) {
    if (slot >= pool->count || slot >= COMPOSE_LINGER_MAX) return false;
    ComposeLingerCopy* c = &pool->copy[slot];
    if (!(c->state & COMPOSE_LINGER_LIVE)) return false;
#ifdef COMPOSE_LINGER_EXCURSION
    if (c->state & COMPOSE_LINGER_TRACKED) return false;
#endif
    return lingerDraw(c, frame, bounds, state, sequence, 0, out);
}

// A draw-retired copy (compose.h): appended without compaction (a refused take leaves every slot where it was), live,
// shown and not fresh, with no row yet and no motion of its own (its caller gives each Step's:
// Compose_lingerRetiredStep). No class state or frame value changes.
COMPOSE_COLD int32_t Compose_lingerTakeRetired(ComposeLingerPool* pool, const ComposeFrame* frame, const ComposeLingerSnap* snap) {
    const ComposeInterval* iv = frame->interval;
    if (frame->status != COMPOSE_FRAME_OK || iv == NULL || iv->route != COMPOSE_ROUTE_COMPOSED ||
        frame->route != COMPOSE_ROUTE_COMPOSED || frame->held || snap->landed == 0)
        return COMPOSE_LINGER_NOT;
    float all = snap->x + snap->y + snap->image + snap->angle + snap->xscale + snap->yscale + snap->alpha;
    if (!(all - all == 0.0f)) return COMPOSE_LINGER_STILL;
    if (pool->count >= COMPOSE_LINGER_MAX) {
        pool->refused++;
        return COMPOSE_LINGER_FULL;
    }
    const uint32_t slot = pool->count;
    ComposeLingerCopy* c = &pool->copy[slot];
    lingerFill(c, snap);
    c->state = COMPOSE_LINGER_LIVE | COMPOSE_LINGER_SHOWN | COMPOSE_LINGER_RETIRED;
    pool->taken++;
    pool->count++;
    if (pool->count > pool->most) pool->most = pool->count;
    return (int32_t) slot;
}

COMPOSE_COLD void Compose_lingerRetiredStep(ComposeLingerPool* pool, uint32_t slot, float stepX, float stepY) {
    if (slot >= pool->count || slot >= COMPOSE_LINGER_MAX) return;
    ComposeLingerCopy* c = &pool->copy[slot];
    if ((c->state & (COMPOSE_LINGER_LIVE | COMPOSE_LINGER_RETIRED)) != (COMPOSE_LINGER_LIVE | COMPOSE_LINGER_RETIRED)) return;
    c->stepX = stepX, c->stepY = stepY;
}

COMPOSE_COLD void Compose_lingerEndRetired(ComposeLingerPool* pool) {
    for (uint32_t i = 0; pool->count > i && COMPOSE_LINGER_MAX > i; i++) {
        if (pool->copy[i].state & COMPOSE_LINGER_RETIRED) pool->copy[i].state = 0;
    }
}

#ifdef COMPOSE_LINGER_EXCURSION
COMPOSE_COLD static uint32_t lingerExcursionSlot(const ComposeLingerPool* pool, uint32_t slot) {
    if (slot >= pool->count || slot >= COMPOSE_LINGER_MAX) return COMPOSE_MOTION_LINGER_NOT_TRACKED;
    uint8_t state = pool->copy[slot].state;
    if (!(state & COMPOSE_LINGER_LIVE)) return COMPOSE_MOTION_LINGER_ENDED;
    return state & COMPOSE_LINGER_TRACKED ? COMPOSE_MOTION_SAMPLED : COMPOSE_MOTION_LINGER_NOT_TRACKED;
}

COMPOSE_COLD static bool lingerOverlapsBottom(const ComposeFrame* frame, const float bounds[4], const ComposeResolved* out) {
    float l = (bounds[0] - frame->viewX) * frame->icx, t = (bounds[1] - frame->viewY) * frame->icy;
    float r = (bounds[2] - frame->viewX) * frame->icx, b = (bounds[3] - frame->viewY) * frame->icy;
    if (!(l < r && t < b)) return false;
    for (uint32_t i = 0; i < out->count; i++) {
        const ComposePiece* p = &out->pieces[i];
        if (p->panel == COMPOSE_PANEL_BOTTOM && l + p->dx < p->clipRect.x1 && r + p->dx > p->clipRect.x0 &&
            t + p->dy < p->clipRect.y1 && b + p->dy > p->clipRect.y0) return true;
    }
    return false;
}

COMPOSE_COLD bool Compose_lingerDrawExcursion(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame,
                                              const float bounds[4], const ComposeClassState* state, uint32_t sequence,
                                              uint32_t executedStep, bool primarySample, uint32_t* status, ComposeResolved* out) {
    if (!status) return false;
    *status = lingerExcursionSlot(pool, slot);
    if (*status != COMPOSE_MOTION_SAMPLED) return false;
    ComposeLingerCopy* c = &pool->copy[slot];
    c->state &= (uint8_t) ~LINGER_BOTTOM_RESULT;
    if (executedStep - c->takenStep > INT32_MAX) {
        *status = COMPOSE_MOTION_NO_STEP;
        return false;
    }
    if (c->excursion.sampled && executedStep - c->excursion.step > INT32_MAX) {
        *status = COMPOSE_MOTION_STALE_SAMPLE;
        return false;
    }
    bool repeated = (c->state & LINGER_PRIMARY) && c->excursion.sampled && c->excursion.step == executedStep;
    bool primary = primarySample && !frame->held && !repeated;
    if (!bounds || bounds[0] > bounds[2] || bounds[1] > bounds[3]) {
        if (primary) c->excursion.sampled = 0;
        *status = COMPOSE_MOTION_NO_GEOMETRY;
        return false;
    }
    if (!isfinite(bounds[0]) || !isfinite(bounds[1]) || !isfinite(bounds[2]) || !isfinite(bounds[3])) {
        if (primary) c->excursion.sampled = 0;
        *status = COMPOSE_MOTION_INVALID_SAMPLE;
        return false;
    }
    uint32_t lifetime = c->excursion.lifetime;
    uint32_t sample = COMPOSE_MOTION_SAMPLED;
    if (primary) {
        sample = Compose_excursionStep(&c->excursion, lifetime, executedStep, frame->viewY, bounds[1], c->y, c->y);
        if (sample != COMPOSE_MOTION_SAMPLED && sample != COMPOSE_MOTION_STEP_GAP) {
            c->excursion.lifetime = lifetime;
            *status = sample;
            return false;
        }
        c->state |= LINGER_PRIMARY;
    }
    uint8_t active;
    *status = Compose_excursionRead(&c->excursion, lifetime, executedStep, &active);
    if (*status != COMPOSE_MOTION_SAMPLED) return false;
    *status = sample;
    if (!primary) {
        ComposeLingerCopy reuse = *c;
        return lingerDraw(&reuse, frame, bounds, state, sequence, active, out);
    }
    bool draw = lingerDraw(c, frame, bounds, state, sequence, active, out);
    if (c->state & COMPOSE_LINGER_LIVE)
        c->state |= draw && lingerOverlapsBottom(frame, bounds, out) ? LINGER_BOTTOM_READY : LINGER_BOTTOM_EMPTY;
    return draw;
}

COMPOSE_COLD uint32_t Compose_lingerObserveBottom(ComposeLingerPool* pool, uint32_t slot, const ComposeFrame* frame,
                                                  uint32_t executedStep) {
    if (frame->held) return COMPOSE_MOTION_LINGER_HELD;
    uint32_t status = lingerExcursionSlot(pool, slot);
    if (status != COMPOSE_MOTION_SAMPLED) return status;
    ComposeLingerCopy* c = &pool->copy[slot];
    if (executedStep - c->takenStep > INT32_MAX) return COMPOSE_MOTION_NO_STEP;
    uint8_t result = c->state & LINGER_BOTTOM_RESULT;
    if (!result) return COMPOSE_MOTION_LINGER_NO_PRIMARY;
    if (result == LINGER_BOTTOM_READY) {
        status = Compose_excursionObserveBottom(&c->excursion, c->excursion.lifetime, executedStep);
    } else {
        uint8_t active;
        status = Compose_excursionRead(&c->excursion, c->excursion.lifetime, executedStep, &active);
    }
    if (status != COMPOSE_MOTION_SAMPLED) return status;
    c->state &= (uint8_t) ~LINGER_BOTTOM_RESULT;
    if (result == LINGER_BOTTOM_EMPTY) return COMPOSE_MOTION_LINGER_NO_OVERLAP;
    return status;
}
#endif

// ===[ Reads and touch ]===

COMPOSE_COLD uint32_t Compose_runtimeReader(const ComposeFrame* frame) {
    uint32_t map = frame->observerMap[0];
    return frame->interval != NULL && frame->observerCount == 1 && frame->observersRuntime == 1 && map && !(map & (map - 1u))
               ? frame->interval->observers[0].reader : COMPOSE_NO_OBJECT;
}

COMPOSE_COLD uint32_t Compose_findObserver(const ComposeFrame* frame, uint32_t reader, const ComposeRect* pc) {
    if (frame->status != COMPOSE_FRAME_OK || frame->interval == NULL || pc->x0 < 0 || pc->x0 >= pc->x1 ||
        pc->x1 > 320 || pc->y0 < 0 || pc->y0 >= pc->y1 || pc->y1 > ROWS)
        return COMPOSE_OBSERVER_UNDECLARED;
    uint32_t found = COMPOSE_OBSERVER_UNDECLARED;
    for (uint32_t i = 0; i < frame->observerCount; i++) {
        const ComposePackObserver* o = &frame->interval->observers[i];
        if (o->flags == COMPOSE_OBSERVER_SECOND) continue;
        uint32_t last = i + (o->flags == COMPOSE_OBSERVER_FIRST);
        if (last >= frame->observerCount || o->reader != reader || pc->y0 < frame->observerRows[i][0] ||
            pc->y1 > frame->observerRows[last][1])
            continue;
        if (found != COMPOSE_OBSERVER_UNDECLARED) return COMPOSE_OBSERVER_UNDECLARED;
        found = frame->route == COMPOSE_ROUTE_COMPOSED && pc->y0 >= frame->observerRows[last][0] ? last : i;
    }
    return found;
}

COMPOSE_COLD uint32_t Compose_stepPanels(const ComposeFrame* frame) {
    const ComposeInterval* iv = frame->interval;
    if (frame->status != COMPOSE_FRAME_OK || iv == NULL || frame->route != COMPOSE_ROUTE_COMPOSED) return 0;
    uint32_t panels = 0;
    for (uint32_t i = 0; frame->observerCount > i; i++) {
        uint32_t map = frame->observerMap[i];
        if ((iv->observers[i].flags & COMPOSE_OBSERVER_STEP) && map != 0 && !(map & (map - 1u)))
            panels |= 1u << frame->mapPanel[__builtin_ctz(map)];
    }
    return panels;
}

COMPOSE_COLD bool Compose_observerAtStep(const ComposeFrame* frame, uint32_t observer) {
    return frame->interval != NULL && frame->observerCount > observer &&
           (frame->interval->observers[observer].flags & COMPOSE_OBSERVER_STEP) != 0;
}

// The asked rectangle through one map. False (and *out untouched): the map does not show all of it, or a port
// rectangle lies in it. Never a part for the whole.
COMPOSE_COLD static bool readThrough(ComposeReadPlan* out, const ComposeFrame* frame, uint8_t panel, int16_t dx, float dy, const ComposeRect* shown,
                        const ComposeRect* pc) {
    int32_t ix = frame->window[panel].game.x0 + dx, iy = (int32_t) dy;
    int32_t x0 = pc->x0 + ix, y0 = pc->y0 + iy, x1 = pc->x1 + ix, y1 = pc->y1 + iy;
    if (x0 >= x1 || y0 >= y1 || x0 < shown->x0 || y0 < shown->y0 || x1 > shown->x1 || y1 > shown->y1) return false;
    const ComposeWindow* w = &frame->window[panel];
    for (uint32_t k = 0; w->portCount > k; k++) {
        const ComposeRect* r = &w->port[k];
        if (r->x0 < x1 && r->x1 > x0 && r->y0 < y1 && r->y1 > y0) return false;
    }
    out->panel = panel;
    out->dx = (float) ix, out->dy = dy;
    out->panelRect = (ComposeRect) {(int16_t) x0, (int16_t) y0, (int16_t) x1, (int16_t) y1};
    out->pcRect = *pc;
    return true;
}

COMPOSE_COLD static bool readMappedOne(const ComposeFrame* frame, uint32_t observer, const ComposeRect* pc, ComposeReadPlan* out) {
    if (pc->y0 < frame->observerRows[observer][0] || pc->y1 > frame->observerRows[observer][1])
        return false;
    uint32_t map = frame->observerMap[observer];
    if (map == 0 || (map & (map - 1u))) return false;
    uint32_t i = (uint32_t) __builtin_ctz(map);
    return readThrough(out, frame, frame->mapPanel[i], frame->mapDx[i], frame->mapDy[i], &frame->mapRect[i], pc);
}

COMPOSE_COLD bool Compose_readMapped(const ComposeFrame* frame, uint32_t observer, const ComposeRect* pc, ComposeReadPlan* out) {
    if (frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED || frame->interval == NULL ||
        observer >= frame->observerCount || pc->x0 < 0 || pc->x1 > 320) return false;

    ComposeReadPlan mapped = { .status = COMPOSE_READ_SINGLE, .declared = 1 };
    int16_t seam = (int16_t) frame->observerRows[observer][1];
    if (frame->interval->observers[observer].flags == COMPOSE_OBSERVER_FIRST && pc->y1 > seam) {
        if (observer + 1 >= frame->observerCount || pc->y0 >= seam) return false;
        ComposeRect upper = *pc, lower = *pc;
        upper.y1 = lower.y0 = seam;
        ComposeReadPlan second;
        if (!readMappedOne(frame, observer, &upper, &mapped) || !readMappedOne(frame, observer + 1, &lower, &second))
            return false;
        mapped.status = COMPOSE_READ_STITCHED;
        mapped.second.panel = second.panel;
        mapped.second.dx = second.dx;
        mapped.second.dy = second.dy;
        mapped.second.panelRect = second.panelRect;
        mapped.second.pcRect = second.pcRect;
    } else if (!readMappedOne(frame, observer, pc, &mapped)) {
        return false;
    }
    *out = mapped;
    return true;
}

// A read's own rows against the ink its map lacks (the read is inside the declared rows: Compose_readPlan's check).
COMPOSE_COLD bool Compose_contributorMissing(const ComposeClassState* state, uint32_t observer, const ComposeRect* pc) {
    if (observer >= COMPOSE_MAX_OBSERVERS) return true;
    const uint8_t* rows = state->missingRows[observer];
    return ((state->contributorMissing >> observer) & 1u) != 0 ||
           (((state->missingLive >> observer) & 1u) != 0 && pc->y0 < rows[1] && pc->y1 > rows[0]);
}

COMPOSE_COLD bool Compose_missingRect(const ComposeClassState* state, uint32_t observer, const ComposeRect* pc, ComposeRect* out) {
    if (observer >= COMPOSE_MAX_OBSERVERS || ((state->contributorMissing >> observer) & 1u) ||
        !((state->missingLive >> observer) & 1u))
        return false;
    const uint8_t* rows = state->missingRows[observer];
    const uint16_t* cols = state->missingCols[observer];
    *out = (ComposeRect) {(int16_t) (pc->x0 > cols[0] ? pc->x0 : cols[0]), (int16_t) (pc->y0 > rows[0] ? pc->y0 : rows[0]),
                          (int16_t) (pc->x1 < cols[1] ? pc->x1 : cols[1]), (int16_t) (pc->y1 < rows[1] ? pc->y1 : rows[1])};
    return true;
}

COMPOSE_COLD static void readOne(const ComposeFrame* frame, const ComposeClassState* state, uint32_t observer, const ComposeRect* pc,
                                bool paired, ComposeReadPlan* out) {
    const ComposeInterval* iv = frame->interval;
    memset(out, 0, sizeof *out);
    out->status = COMPOSE_READ_MIXED; // until a panel is proved to hold the whole rectangle as PC has it
    out->why = COMPOSE_WHY_READER;
    bool declared = observer != COMPOSE_OBSERVER_UNDECLARED && frame->observerCount > observer;
    out->declared = declared;
    // A reader that matches nothing, before any history is looked at. An index that is no observer of this frame's
    // table is never answered. An undeclared reader is not answered in an interval admitted on the word that none
    // would come (bounded), on either route: nothing was proved about the pixels nobody was to read (a port
    // rectangle can have masked a write there and gone since).
    if (frame->status != COMPOSE_FRAME_OK || iv == NULL) return;
    if (!declared && (observer != COMPOSE_OBSERVER_UNDECLARED || iv->bounded)) return;
    // A rectangle of the PC image, or there is nothing to answer.
    out->why = COMPOSE_WHY_RECT;
    if (0 > pc->x0 || pc->x0 >= pc->x1 || pc->x1 > 320 || 0 > pc->y0 || pc->y0 >= pc->y1 || pc->y1 > ROWS) return;
    // A declared observer reads inside its declared rows, or the declaration's proof does not cover the read.
    if (declared) {
        uint32_t last = observer + (paired && frame->route != COMPOSE_ROUTE_COMPOSED);
        if (last >= frame->observerCount || pc->y0 < frame->observerRows[observer][0] || pc->y1 > frame->observerRows[last][1]) return;
    }
    // No clear yet in this interval: the panels may hold another interval's picture.
    out->why = COMPOSE_WHY_BASELINE;
    if (!state->cleared) return;
    // Live history under maps this frame's table does not have (a lift moved, the split ended) is no map's now: a
    // moving observer's own too.
    out->why = COMPOSE_WHY_MOVED;
    if (state->mapKey != frame->mapKey && state->mapsUsed != 0) {
        if (declared && (iv->observersWhen & (1u << observer))) return; // (its plane followed its probe since)
        if (!declared || frame->route != COMPOSE_ROUTE_COMPOSED || (frame->observersMoving & (1u << observer))) return;
    }
    if (frame->route != COMPOSE_ROUTE_COMPOSED) {
        // ORIGINAL: every write since the clear was made on this route (the checks above and here), so the game's
        // panel is the PC image.
        out->why = COMPOSE_WHY_DYNAMIC;
        if (state->dynamicUsed || state->stale) return;
        // (the frame's panel: a stylus's whole frame has the game on the bottom one, design pre-check a)
        uint8_t panel = frame->gamePanel;
        // ... and the clear coloured that panel: a whole frame's switch leaves the other one as it was (H1)
        out->why = COMPOSE_WHY_BASELINE;
        if (!(state->clearPanels & (1u << panel))) return;
        out->why = COMPOSE_WHY_MAP;
        if (readThrough(out, frame, panel, 0, 0.0f, &iv->caps.game[panel], pc)) out->status = COMPOSE_READ_IDENTITY, out->why = COMPOSE_WHY_NONE;
        return;
    }
    uint32_t map;
    if (declared) {
        // Its history is its contributors' own-map writes, and cover fills that held the whole view: maps moving
        // elsewhere do not touch it. Under such a fill its map holds the clear and the fill as PC's image does: not
        // the clear's value (EMPTY), so SINGLE.
        map = frame->observerMap[observer];
        out->why = map == 0 ? COMPOSE_WHY_MAP : Compose_contributorMissing(state, observer, pc) ? COMPOSE_WHY_CONTRIBUTOR
                 : (state->mixed & (1u << observer)) ? COMPOSE_WHY_HISTORY
                 : state->dynamicUsed ? COMPOSE_WHY_DYNAMIC : (state->filled && state->fillLoose) ? COMPOSE_WHY_FILL : COMPOSE_WHY_NONE;
        if (out->why != COMPOSE_WHY_NONE) return;
        // In a paired plan the proved map supplies even the clear pixels. Both spans must be available to copy.
        if (!paired && !(state->wrote & (1u << observer)) && !state->filled) {
            out->status = COMPOSE_READ_EMPTY;
            return;
        }
    } else {
        // A fill is not PC's picture: it colours every owned pixel, and PC's call the pixels it covered. (An
        // interval that is read this way is admitted only when every draw has the one whole map, so none can come.)
        out->why = state->filled ? COMPOSE_WHY_FILL : (state->dynamicUsed || state->stale) ? COMPOSE_WHY_DYNAMIC : COMPOSE_WHY_NONE;
        if (out->why != COMPOSE_WHY_NONE) return;
        map = state->mapKey == frame->mapKey ? state->mapsUsed : 0;
        out->why = COMPOSE_WHY_MAP;
        if ((map & (map - 1u)) != 0) return;
        if (map == 0) {
            out->status = COMPOSE_READ_EMPTY, out->why = COMPOSE_WHY_NONE;
            return;
        }
    }
    uint32_t i = 0;
    while (!(map & (1u << i))) i++;
    out->why = COMPOSE_WHY_BASELINE;
    if (!(state->clearPanels & (1u << frame->mapPanel[i]))) return; // (the clear's panels: H1)
    out->why = COMPOSE_WHY_MAP;
    if (readThrough(out, frame, frame->mapPanel[i], frame->mapDx[i], frame->mapDy[i], &frame->mapRect[i], pc)) out->status = COMPOSE_READ_SINGLE, out->why = COMPOSE_WHY_NONE;
}

COMPOSE_COLD void Compose_readPlan(const ComposeFrame* frame, const ComposeClassState* state, uint32_t observer, const ComposeRect* pc,
                                  ComposeReadPlan* out) {
    const ComposeInterval* iv = frame->interval;
    uint32_t kind = iv != NULL && observer < frame->observerCount ? iv->observers[observer].flags : 0;
    if (kind != COMPOSE_OBSERVER_FIRST || frame->route != COMPOSE_ROUTE_COMPOSED) {
        readOne(frame, state, observer, pc, kind == COMPOSE_OBSERVER_FIRST || kind == COMPOSE_OBSERVER_SECOND, out);
        return;
    }

    if (observer + 1 >= frame->observerCount || pc->y0 < frame->observerRows[observer][0] ||
        pc->y1 > frame->observerRows[observer + 1][1]) {
        *out = (ComposeReadPlan) { .status = COMPOSE_READ_MIXED, .why = COMPOSE_WHY_RECT, .declared = 1 };
        return;
    }
    int16_t seam = (int16_t) frame->observerRows[observer][1];
    if (pc->y1 <= seam) {
        readOne(frame, state, observer, pc, true, out);
        return;
    }
    if (pc->y0 >= seam) {
        readOne(frame, state, observer + 1, pc, true, out);
        return;
    }

    ComposeRect upper = *pc, lower = *pc;
    upper.y1 = lower.y0 = seam;
    ComposeReadPlan first, second;
    readOne(frame, state, observer, &upper, true, &first);
    readOne(frame, state, observer + 1, &lower, true, &second);
    if (first.status != COMPOSE_READ_SINGLE || second.status != COMPOSE_READ_SINGLE) {
        *out = (ComposeReadPlan) { .status = COMPOSE_READ_MIXED, .declared = 1,
                                  .why = first.status != COMPOSE_READ_SINGLE ? first.why : second.why };
        return;
    }

    *out = first;
    out->status = COMPOSE_READ_STITCHED;
    out->second.panel = second.panel;
    out->second.dx = second.dx;
    out->second.dy = second.dy;
    out->second.panelRect = second.panelRect;
    out->second.pcRect = second.pcRect;
}

COMPOSE_COLD bool Compose_touchToPc(const ComposeTouchMap* shown, int32_t panelX, int32_t panelY, float* pcX, float* pcY) {
    for (uint32_t i = 0; shown->count > i && COMPOSE_MAX_TOUCH > i; i++) {
        const ComposeTouchRegion* r = &shown->region[i];
        if (panelX >= r->panel.x0 && panelX < r->panel.x1 && panelY >= r->panel.y0 && panelY < r->panel.y1) {
            *pcX = (float) panelX - r->dx;
            *pcY = (float) panelY - r->dy;
            return true;
        }
    }
    return false;
}

#if defined(COMPOSE_SPLIT_TEST)
// Host tests only (tools/compose/test_splitcheck.py; compose_host's split check and `sdraw`): a lingering copy's
// answer on a whole frame, as Compose_lingerDraw takes it, for the check that holds it equal to Compose_resolve's on
// the split's frame with the same state. No build of the port defines COMPOSE_SPLIT_TEST. Returns what the answer
// went through (COMPOSE_SEEN_*, compose_host.c), so the tests can show each form was compared: taken again here
// from the frame and the pack, for the tally alone (the answer is splitResolve's).
uint32_t Compose_testSplitResolve(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, ComposeResolved* out);
uint32_t Compose_testSplitResolve(const ComposeFrame* frame, const ComposeSite* site, const ComposeOperands* operands, ComposeResolved* out) {
    splitResolve(frame, site, operands, out);
    if (out->status == COMPOSE_RESOLVED_INVALID_EXCURSION) return 0;
    const ComposeInterval* iv = frame->interval;
    uint32_t seen = 0;
    if (out->resolver == 0xFFFFu) seen |= 1u << 6;
    else {
        const ComposePackResolver* r = &iv->resolvers[out->resolver];
        seen |= 1u << (r->kind < 6 ? r->kind : 6);
        if (r->extend & COMPOSE_EXTEND_LINGER) seen |= 1u << 28;
        if (r->extend & COMPOSE_EXTEND_GEOMETRY) seen |= 1u << 29;
    }
    ComposeResolved t = {0};
    uint32_t observers = 0, extend = 0;
    uint32_t place = chainPlace(frame, site, operands, &t, &observers, NULL, false, &extend, NULL);
    if (place == COMPOSE_MAX_PLACEMENTS) seen |= 1u << 7;
    else {
        if (place == COMPOSE_PACK_NONE) place = iv->scene->defaultPlacement;
        if (place < iv->scene->placementCount) {
            const ComposePackPlacement* src = &iv->placements[place];
            if (src->stay != 0 && takesStay(frame, operands)) {
                src = &iv->placements[src->stay];
                seen |= 1u << 8;
            }
            for (uint32_t k = 0; src->count > k; k++) {
                const ComposePackTemplate* tp = &iv->templates[src->first + k];
                if (tp->flags & COMPOSE_TEMPLATE_AFTER) seen |= 1u << 9;
                if (tp->flags & COMPOSE_TEMPLATE_RIDE) seen |= 1u << 10;
                if (tp->flags & (COMPOSE_TEMPLATE_TOP_ONLY | COMPOSE_TEMPLATE_NOT_TOP)) seen |= 1u << 11;
                if (tp->flags & COMPOSE_TEMPLATE_ROWS_PROBE) seen |= 1u << 12;
                if (tp->flags & COMPOSE_TEMPLATE_CUT) seen |= 1u << 13;
                if (tp->channel & COMPOSE_CHANNEL_GROUP) seen |= 1u << 14;
                if (tp->channel & COMPOSE_CHANNEL_GATED) seen |= 1u << 15;
                if (tp->channel & COMPOSE_CHANNEL_LANDS) seen |= 1u << 16;
                if (tp->panel == COMPOSE_TEMPLATE_EACH) seen |= 1u << 17;
                if (tp->panel == COMPOSE_TEMPLATE_GAME) seen |= 1u << 18;
            }
        }
    }
    if (frame->splitLift != 0) seen |= 1u << 19;
    if (frame->splitRide != 0) seen |= 1u << 20;
    if (frame->splitTop) seen |= 1u << 21;
    if (frame->splitPlace) seen |= 1u << 22;
    for (uint32_t i = 0; out->count > i && COMPOSE_MAX_PIECES > i; i++) {
        const ComposePiece* p = &out->pieces[i];
        if (p->panel == COMPOSE_PANEL_GROUP) {
            seen |= 1u << 24;
            if (p->alpha & (p->alpha - 1u)) seen |= 1u << 30; // two fading copies in one GROUP piece
        } else if (p->alpha != 255) seen |= 1u << 23;
    }
    if (out->status == COMPOSE_RESOLVED_CULLED) seen |= 1u << 25;
    if (out->dynamic) seen |= 1u << 26;
    if (operands->landed) seen |= 1u << 27;
    if (out->count > 1) seen |= 1u << 31;
    return seen;
}
#endif

// ===[ The frame's camera place (compose.h) ]===
// Read only, and never called by the composer: its own section (late text's .text_twocam on the console), so no
// composer function moves. Every number is the frame's: the lift, the ride and the hinge it was built with, and its
// line worked out again by frameRow from the probes it kept. On the console only a CTRPORT_TWOCAM build compiles it,
// so every other build's composer is as it was, byte for byte.
#if !defined(__3DS__) || defined(CTRPORT_TWOCAM)
#if defined(__GNUC__)
#define COMPOSE_CAMERA __attribute__((noinline, section(".text_twocam")))
#else
#define COMPOSE_CAMERA
#endif
// GCC puts the inlined chainPlace switch's relative jump table in ordinary .rodata.
// Keep that dispatch in the camera callers' text without changing the composer's own switch.
#if defined(__3DS__) && defined(__GNUC__) && !defined(__clang__)
#define COMPOSE_CAMERA_CHAIN __attribute__((optimize("no-jump-tables")))
#else
#define COMPOSE_CAMERA_CHAIN
#endif
static inline int16_t cameraRow(int32_t v) {
    return (int16_t) (v < 0 ? 0 : (v > ROWS ? ROWS : v));
}

COMPOSE_CAMERA bool Compose_cameraPlace(const ComposeFrame* frame, ComposeCameraPlace* out) {
    memset(out, 0, sizeof *out);
    const ComposeInterval* iv = frame != NULL ? frame->interval : NULL;
    if (iv == NULL || iv->magic != INTERVAL_MAGIC || frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED)
        return false;
    const ComposePackScene* s = iv->scene;
    const ComposePackExt* e = iv->ext;
    if (!(s->flags & COMPOSE_SCENE_SPLIT)) return false;
    // The probes as the frame had them, for frameRow (the line's row): the values it kept and the view's top.
    ComposeProbes probes;
    memset(&probes, 0, sizeof probes);
    probes.viewY = frame->viewY;
    probes.have = frame->probeHave;
    for (uint32_t i = 0; s->probeCount > i && COMPOSE_MAX_PROBES > i; i++) probes.value[i] = frame->probe[i];
    // (Its own spelling, not the resolver's FrameBuild line: test_splitcheck's phase mutants find that line once.)
    bool rides = frame->splitTop != 0, onePlace = frame->splitPlace != 0;
    FrameBuild b = {(ComposeFrame*) (uintptr_t) frame, iv, &probes, frame->splitLift, frame->hingeRows, false, false, -1,
                    frame->splitRide, rides, onePlace};
    int32_t lift = frame->splitLift, hinge = frame->hingeRows;
    out->space = (s->flags & COMPOSE_SCENE_TALL) ? COMPOSE_CAMERA_TALL : COMPOSE_CAMERA_LAYER;
    out->rides = frame->splitTop != 0;
    out->onePanel = frame->splitTop != 0 && frame->splitPlace != 0;
    out->closeSeam = e != NULL && e->liftRow != COMPOSE_PACK_NONE;
    out->hinge = (uint8_t) hinge;
    out->whole = s->defaultPlacement == 0; // placement 0 is the identity, `pc` (compose_pack.py)
    out->gamePanel = frame->gamePanel;
    out->topRow = s->topRow;
    out->lift = (int16_t) lift;
    out->ride = (int16_t) frame->splitRide;
    out->line = (int16_t) (e != NULL && e->lineRow != COMPOSE_PACK_NONE ? frameRow(&b, e->lineRow) : s->line);
    out->seam = s->seam;
    // The band plane (compose_pack.py _planes): top_row and its rows, or under a close seam dy0 240 - gap and rows
    // [240 - gap, 240), each less the lift (dy_lift and y0_lift -1).
    if (out->closeSeam) {
        int32_t d = ROWS - e->liftGap - lift;
        out->bandDy = (int16_t) d;
        out->bandY0 = cameraRow(d);
        out->bandY1 = ROWS;
    } else {
        out->bandDy = s->topRow;
        out->bandY0 = cameraRow(s->topRow);
        out->bandY1 = cameraRow((int32_t) s->topRow + s->band);
    }
    out->band = (int16_t) (out->bandY1 - out->bandDy);
    // The arena: PC row y at y - L on the bottom panel, ending at PC row 240.
    out->arenaDy = (int16_t) -lift;
    out->arenaY0 = 0;
    out->arenaY1 = cameraRow(ROWS - lift);
    // The stacked column (the one-panel place's ride): row 240 + H - L + y on the top panel.
    out->columnDy = (int16_t) (ROWS + hinge - lift);
    return true;
}

// A draw's placement (compose.h): chainPlace's walk, read only (no class state), then the default and the stay twin
// as Compose_resolve takes them.
COMPOSE_CAMERA COMPOSE_CAMERA_CHAIN uint32_t Compose_drawPlace(const ComposeFrame* frame, const ComposeSite* site,
                                                               const ComposeOperands* operands, bool* objectWide) {
    *objectWide = false;
    const ComposeInterval* iv = frame != NULL ? frame->interval : NULL;
    if (iv == NULL || iv->magic != INTERVAL_MAGIC || frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED)
        return COMPOSE_ANSWER_NONE;
    if (site->call == COMPOSE_CALL_CLEAR) return 1u;
    if (operands->excursion > 1) return COMPOSE_ANSWER_NONE;
    const ComposePackScene* s = iv->scene;
    ComposeResolved scratch;
    uint32_t observers = 0, extend = 0;
    uint32_t place = chainPlace(frame, site, operands, &scratch, &observers, NULL, false, &extend, NULL);
    if (place == COMPOSE_MAX_PLACEMENTS) return COMPOSE_ANSWER_NONE; // a two_endpoint row's own pieces
    if (place == COMPOSE_PACK_NONE) place = s->defaultPlacement;
    const ComposePlacement* pl = &frame->placements[place];
    // A margin scene's draw wholly above the view: when its pieces are all culled the margin's offer answers it
    // (observeResolve's marginDraw), by its bounds. Its pieces are its own; and no answer is the object's.
    bool margin = (s->flags & COMPOSE_SCENE_MARGIN) != 0;
    if (margin && operands->boundsKind == COMPOSE_BOUNDS_ACTUAL && operands->bounds[1] < operands->bounds[3] &&
        operands->bounds[3] <= frame->viewY && operands->bounds[0] < operands->bounds[2])
        return COMPOSE_ANSWER_NONE;
    bool wide = pl->stay == 0 && !margin;
    uint32_t from = place;
    if (pl->stay) {
        const ComposePlacement* twin = stayPlacement(frame, operands, pl);
        place = (uint32_t) (twin - frame->placements);
    }
    // An entrant in its scope (or a reaction child): its answer is the draw's own while its Top copy is moved, hidden
    // or refused, and no answer of it is the object's.
    if (COMPOSE_UNLIKELY(frame->entryRows) && entrySite(frame, site)) {
        float y;
        if (entryState(frame, site, operands, from, place, &y) != ENTRY_NATIVE) return COMPOSE_ANSWER_NONE;
        wide = false;
    }
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
    if (chain != 0 && wide) {
        const uint16_t* c = &iv->chains[chain - 1u];
        const uint16_t* last = c + (c[0] >> 8);
        while (c != last && wide) {
            uint32_t id = *++c;
            const ComposePackResolver* r = &iv->resolvers[id];
            if (!frame->on[id]) continue;
            wide = r->mask == 0 && (r->kind == COMPOSE_KIND_FIXED || r->kind == COMPOSE_KIND_PIECES) && r->fromProbe != COMPOSE_PACK_NONE;
        }
    }
    *objectWide = wide;
    return place;
}

// Whether a resolver row is in a site object's chain (compose.h): the chain Compose_resolve walks for the object's
// draws, read only; whether the row is on this frame is not asked.
COMPOSE_CAMERA bool Compose_objectHasRow(const ComposeFrame* frame, uint32_t siteObject, uint32_t resolver) {
    const ComposeInterval* iv = frame != NULL ? frame->interval : NULL;
    if (iv == NULL || iv->magic != INTERVAL_MAGIC || frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED ||
        siteObject >= iv->objectCount || iv->dense[siteObject] == 0)
        return false;
    const uint16_t* c = &iv->chains[iv->dense[siteObject] - 1u];
    for (uint32_t i = 1; (uint32_t) (c[0] >> 8) >= i; i++) {
        if (c[i] == resolver) return true;
    }
    return false;
}
#endif

// ===[ The placements a two-camera display's specials read (compose.h) ]===
// Read only, and never called by the composer: their own sections (late text's .text_twocamspec and
// .rodata_twocamspec on the console), so no composer function moves. On the console only a CTRPORT_TWOCAM build
// compiles them.
#if !defined(__3DS__) || defined(CTRPORT_TWOCAM)
#if defined(__GNUC__)
#define COMPOSE_SPEC __attribute__((noinline, section(".text_twocamspec")))
#else
#define COMPOSE_SPEC
#endif
#if defined(__3DS__)
#define COMPOSE_SPEC_RODATA __attribute__((section(".rodata_twocamspec")))
#else
#define COMPOSE_SPEC_RODATA
#endif
static inline bool specFrame(const ComposeFrame* frame) {
    const ComposeInterval* iv = frame != NULL ? frame->interval : NULL;
    return iv != NULL && iv->magic == INTERVAL_MAGIC && frame->status == COMPOSE_FRAME_OK && frame->route == COMPOSE_ROUTE_COMPOSED;
}

// The places a row can answer, by its kind (compose_pack.h, ComposePackResolver.place).
static inline uint32_t specRowPlaces(const ComposePackResolver* r) {
    switch (r->kind) {
        case COMPOSE_KIND_INSTANCE_ROW:
        case COMPOSE_KIND_COVER: return 2;
        case COMPOSE_KIND_CALL_BOUNDS: return (r->flags & COMPOSE_RESOLVER_STRADDLE) ? 4 : 3;
        default: return 1; // FIXED, PIECES; TWO_ENDPOINT's `before`
    }
}

COMPOSE_SPEC uint32_t Compose_framePlaces(const ComposeFrame* frame, uint32_t* flags) {
    *flags = 0;
    if (!specFrame(frame)) return 0;
    const ComposeInterval* iv = frame->interval;
    const ComposePackScene* s = iv->scene;
    uint32_t reach = 1u << s->defaultPlacement, fl = 0;
    for (uint32_t i = 0; s->resolverCount > i; i++) {
        if (!frame->on[i]) continue;
        const ComposePackResolver* r = &iv->resolvers[i];
        // The row, then the row an excursion's draw is answered by in its place (chainPlace).
        for (uint32_t twin = 0; 2 > twin; twin++) {
            uint32_t n = specRowPlaces(r);
            for (uint32_t k = 0; n > k; k++) {
                if (r->place[k] < s->placementCount) reach |= 1u << r->place[k];
            }
            if (r->kind == COMPOSE_KIND_TWO_ENDPOINT) fl |= COMPOSE_PLACES_TWO_ENDPOINT_ON;
            if (r->extend & COMPOSE_EXTEND_GEOMETRY) fl |= COMPOSE_PLACES_EXTEND;
            if (!(r->fromProbe >> 7) || r->toProbe >= s->resolverCount) break;
            r = &iv->resolvers[r->toProbe];
        }
    }
    for (uint32_t p = 0; s->placementCount > p; p++) {
        if ((reach >> p & 1u) && frame->placements[p].stay) reach |= 1u << frame->placements[p].stay;
    }
    if (s->flags & COMPOSE_SCENE_MARGIN) {
        fl |= COMPOSE_PLACES_MARGIN | (uint32_t) iv->chains[0] << 8;
        reach |= 1u << iv->chains[0]; // the band's placement, a wholly-above draw's
    }
    // An entrant's draw while its Top copy is projected has pieces of its own too (Compose_specPlace: DYNAMIC), and so
    // has a tail's.
    if (frame->entryRows || COMPOSE_UNLIKELY(frame->tails != NULL)) fl |= COMPOSE_PLACES_TWO_ENDPOINT_ON;
    *flags = fl;
    return reach;
}

COMPOSE_SPEC COMPOSE_CAMERA_CHAIN uint32_t Compose_specPlace(const ComposeFrame* frame, const ComposeSite* site,
                                                            const ComposeOperands* operands, uint32_t* flags) {
    *flags = 0;
    if (!specFrame(frame)) return COMPOSE_ANSWER_NONE;
    const ComposeInterval* iv = frame->interval;
    const ComposePackScene* s = iv->scene;
    if (site->call == COMPOSE_CALL_CLEAR) {
        *flags = COMPOSE_PLACE_KEYWIDE;
        return 1u;
    }
    uint32_t place = COMPOSE_PACK_NONE, extend = 0, fl = 0;
    if (operands == NULL) {
        // An entrant in its scope (or a reaction child): its answer is the table's only for the operands that say it
        // has rejoined (or was born of no moved copy). An object with a tail: which draw is the tail's only its
        // operands say.
        if (specOwnSite(frame, site)) {
            *flags = COMPOSE_PLACE_NEEDS;
            return COMPOSE_ANSWER_NONE;
        }
        // The walk without an operand: every row of the draw's key up to the one that answers must answer by its
        // place alone (FIXED, PIECES) and be no excursion row.
        uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
        bool objWide = true;
        if (chain != 0) {
            const uint16_t* c = &iv->chains[chain - 1u];
            const uint16_t* last = c + (c[0] >> 8);
            uint32_t key = Compose_siteKey(site);
            while (c != last && place == COMPOSE_PACK_NONE) {
                uint32_t id = *++c;
                const ComposePackResolver* r = &iv->resolvers[id];
                if (!frame->on[id]) continue;
                if ((r->mask & 0xFFFF0000u) != 0u) objWide = false;
                // (Spelled apart from Compose_resolve's line: test_masks's mutants anchor on that one, once.)
                if (((key ^ r->key) & r->mask) != 0u) continue;
                if ((r->fromProbe >> 7) || (r->kind != COMPOSE_KIND_FIXED && r->kind != COMPOSE_KIND_PIECES)) {
                    *flags = COMPOSE_PLACE_NEEDS;
                    return COMPOSE_ANSWER_NONE;
                }
                place = r->place[0];
                if (place != COMPOSE_PACK_NONE) extend = r->extend;
            }
        }
        fl = COMPOSE_PLACE_KEYWIDE | (objWide ? COMPOSE_PLACE_OBJWIDE : 0u);
        // A scene with declared margins: the object's chain has an offer (marginDraw's first tests: no chain or no
        // offer, no margin answer), so a draw of it wholly above the view is asked again with its bounds.
        if (chain != 0 && (s->flags & COMPOSE_SCENE_MARGIN) && (iv->chains[chain - 1u - 2u] & 255u)) fl |= COMPOSE_PLACE_OFFERS;
        if (place == COMPOSE_PACK_NONE) {
            place = s->defaultPlacement;
            fl |= COMPOSE_PLACE_DEFAULT;
        }
        if (frame->placements[place].stay) fl |= COMPOSE_PLACE_STAY;
        *flags = fl | (extend & COMPOSE_EXTEND_GEOMETRY) << 8;
        return place;
    }
    if (operands->excursion > 1) return COMPOSE_ANSWER_NONE;
    if (COMPOSE_UNLIKELY(operands->tail != 0) && frame->tails != NULL) { // a tail's draw: its copy, Compose_resolve's
        *flags = COMPOSE_PLACE_DYNAMIC;
        return COMPOSE_ANSWER_NONE;
    }
    ComposeResolved scratch;
    uint32_t observers = 0;
    scratch.resolver = 0xFFFFu;
    place = chainPlace(frame, site, operands, &scratch, &observers, NULL, false, &extend, NULL);
    if (place == COMPOSE_MAX_PLACEMENTS) {
        *flags = COMPOSE_PLACE_DYNAMIC;
        return COMPOSE_ANSWER_NONE;
    }
    if (place == COMPOSE_PACK_NONE) {
        place = s->defaultPlacement;
        fl |= COMPOSE_PLACE_DEFAULT;
    }
    const ComposePlacement* pl = &frame->placements[place];
    uint32_t from = place;
    if (pl->stay) place = (uint32_t) (stayPlacement(frame, operands, pl) - frame->placements);
    if (COMPOSE_UNLIKELY(frame->entryRows)) {
        float y;
        if (entryState(frame, site, operands, from, place, &y) != ENTRY_NATIVE) {
            *flags = COMPOSE_PLACE_DYNAMIC; // the composer's own answer (Compose_resolve), per draw
            return COMPOSE_ANSWER_NONE;
        }
    }
    // A declared margin: the composer's own answer for a draw wholly above the view (its ordinary pieces all culled,
    // then marginDraw's offers and template tests). Compose_resolve is asked itself, so nothing here can differ.
    if ((s->flags & COMPOSE_SCENE_MARGIN) && operands->boundsKind == COMPOSE_BOUNDS_ACTUAL && operands->bounds[1] < operands->bounds[3] &&
        operands->bounds[3] <= frame->viewY && operands->bounds[0] < operands->bounds[2]) {
        static const ComposeClassState none COMPOSE_SPEC_RODATA;
        const ComposeTarget target = {COMPOSE_TARGET_APPLICATION, {0, 0, 0}, 0};
        Compose_resolve(frame, site, 0, operands, &target, &none, 0, &scratch);
        if (scratch.writes & COMPOSE_WRITE_MARGIN) {
            place = iv->chains[0];
            fl |= COMPOSE_PLACE_MARGIN;
        }
    }
    *flags = fl | (extend & COMPOSE_EXTEND_GEOMETRY) << 8;
    return place;
}

// An excursion row's one placement (Compose_specRule's EXCURSION rule): every place its kind can answer
// (specRowPlaces: the instance's two rows, the call's three bounds cases and a straddle's fourth) is the same one, so
// chainPlace's switch gives it whatever the row reads. A cover or a two-endpoint row reads more than a place. (One copy
// for the two rows: inlined twice it cost Compose_specRule 300 bytes.)
COMPOSE_SPEC static bool specOnePlace(const ComposePackResolver* r) {
    if (r->kind != COMPOSE_KIND_FIXED && r->kind != COMPOSE_KIND_PIECES && r->kind != COMPOSE_KIND_INSTANCE_ROW &&
        r->kind != COMPOSE_KIND_CALL_BOUNDS)
        return false;
    for (uint32_t k = 1; specRowPlaces(r) > k; k++)
        if (r->place[k] != r->place[0]) return false;
    return true;
}

// One row's rule for a caller that tests the operand itself (compose.h). The walk is chainPlace's: rows that are off
// or of another key are passed, and the first that matches answers.
COMPOSE_SPEC bool Compose_specRule(const ComposeFrame* frame, const ComposeSite* site, ComposeSpecRule* out) {
    memset(out, 0, sizeof *out);
    if (!specFrame(frame) || site->call == COMPOSE_CALL_CLEAR) return false;
    // An entrant in its scope (or a reaction child), or an object with a tail, has no rule: its answer is the
    // composer's own, per draw (Compose_specPlace: DYNAMIC).
    if (specOwnSite(frame, site)) return false;
    const ComposeInterval* iv = frame->interval;
    const ComposePackScene* s = iv->scene;
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
    if (chain == 0) return false;
    const uint16_t* c = &iv->chains[chain - 1u];
    const uint16_t* last = c + (c[0] >> 8);
    uint32_t key = Compose_siteKey(site);
    bool callWide = true;
    while (c != last) {
        uint32_t id = *++c;
        const ComposePackResolver* r = &iv->resolvers[id];
        if (!frame->on[id]) continue;
        if ((r->mask & 0xFFFF0000u) != 0u) callWide = false;
        if (((key ^ r->key) & r->mask) != 0u) continue;
        if ((r->extend & COMPOSE_EXTEND_GEOMETRY) != 0) return false;
        uint32_t kind, at[2] = { r->place[0], r->place[1] };
        if ((r->fromProbe >> 7) != 0) {
            // An excursion row: chainPlace takes its open twin (r->toProbe, the row field for field but its places,
            // excursionPair) for a draw whose Step sample is active. A rule only when each of the two answers one
            // placement and neither extends: the active bit is then the branch.
            const ComposePackResolver* open = r->toProbe < s->resolverCount ? &iv->resolvers[r->toProbe] : NULL;
            if (open == NULL || r->extend != COMPOSE_EXTEND_NONE || open->extend != COMPOSE_EXTEND_NONE || !specOnePlace(r) ||
                !specOnePlace(open))
                return false;
            kind = COMPOSE_SPEC_RULE_EXCURSION;
            at[1] = open->place[0];
        } else if (r->kind == COMPOSE_KIND_INSTANCE_ROW) {
            kind = COMPOSE_SPEC_RULE_INSTANCE_ROW;
        } else if (r->kind == COMPOSE_KIND_CALL_BOUNDS) {
            if ((r->known & (1u << COMPOSE_BOUNDS_ACTUAL)) == 0) return false;
            kind = COMPOSE_SPEC_RULE_CALL_BOUNDS;
        } else {
            return false;
        }
        if (at[0] == COMPOSE_PACK_NONE || at[1] == COMPOSE_PACK_NONE) {
            // A place of none sends chainPlace on to the chain's later rows: the scene's default stands for it only
            // when no later row that is on has the draw's key.
            const uint16_t* n = c;
            while (n != last) {
                uint32_t nid = *++n;
                const ComposePackResolver* nr = &iv->resolvers[nid];
                if (!frame->on[nid]) continue;
                if ((nr->mask & 0xFFFF0000u) != 0u) callWide = false;
                if (((key ^ nr->key) & nr->mask) == 0u) return false;
            }
        }
        for (uint32_t k = 0; 2u > k; k++) {
            uint32_t p = at[k] == COMPOSE_PACK_NONE ? s->defaultPlacement : at[k];
            if (p >= frame->placementCount) return false;
            if (frame->placements[p].stay != 0) {
                if (kind != COMPOSE_SPEC_RULE_EXCURSION) return false;
                out->stay |= (uint8_t) (1u << k);
            }
            out->place[k] = (uint8_t) p;
        }
        out->kind = (uint8_t) kind;
        out->callWide = callWide ? 1u : 0u;
        out->straddle = (kind == COMPOSE_SPEC_RULE_CALL_BOUNDS && (r->flags & COMPOSE_RESOLVER_STRADDLE) != 0) ? 1u : 0u;
        out->offers = ((s->flags & COMPOSE_SCENE_MARGIN) && (iv->chains[chain - 1u - 2u] & 255u)) ? 1u : 0u;
        out->line0 = frame->line[id][0];
        out->line1 = frame->line[id][1];
        return true;
    }
    return false;
}

#if defined(__3DS__)
__attribute__((noinline, section(".text.neonx_cold")))
#else
COMPOSE_SPEC
#endif
bool Compose_specRuleEx(const ComposeFrame* frame, const ComposeSite* site, ComposeSpecRuleEx* out) {
    memset(out, 0, sizeof *out);
    out->resId = 0xFFFFu;
    out->nextResId = 0xFFFFu;
    out->nextPlace[0] = out->nextPlace[1] = out->nextPlace[2] = out->nextPlace[3] = 0xFFu;
    if (!specFrame(frame) || site->call == COMPOSE_CALL_CLEAR) return false;
    if (specOwnSite(frame, site)) return false; // (Compose_specRule's)
    const ComposeInterval* iv = frame->interval;
    const ComposePackScene* s = iv->scene;
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u;
    bool offers = false;
    bool callWide = true;
    if (chain != 0) {
        offers = (s->flags & COMPOSE_SCENE_MARGIN) != 0 && (iv->chains[chain - 1u - 2u] & 255u) != 0;
        const uint16_t* c = &iv->chains[chain - 1u];
        const uint16_t* last = c + (c[0] >> 8);
        uint32_t key = Compose_siteKey(site);
        while (c != last) {
            uint32_t id = *++c;
            const ComposePackResolver* r = &iv->resolvers[id];
            if (!frame->on[id]) continue;
            if ((r->mask & 0xFFFF0000u) != 0u) callWide = false;
            if (((key ^ r->key) & r->mask) != 0u) continue;
            if (r->extend != COMPOSE_EXTEND_NONE || (r->fromProbe >> 7) != 0) return false;
            uint32_t kind = 0, nBr = 0;
            uint32_t at[4] = { r->place[0], r->place[1], r->place[2], r->place[3] };
            uint8_t coverFill = 0u;
            if (r->kind == COMPOSE_KIND_INSTANCE_ROW) {
                kind = COMPOSE_SPEC_RULE_INSTANCE_ROW;
                nBr = 2u;
            } else if (r->kind == COMPOSE_KIND_CALL_BOUNDS) {
                kind = COMPOSE_SPEC_RULE_CALL_BOUNDS;
                nBr = (r->flags & COMPOSE_RESOLVER_STRADDLE) ? 4u : 3u;
            } else if (r->kind == COMPOSE_KIND_COVER) {
                kind = COMPOSE_SPEC_RULE_COVER;
                nBr = 2u;
                if (r->place[0] != COMPOSE_PACK_NONE && iv->placements[r->place[0]].count != 0 &&
                    iv->templates[iv->placements[r->place[0]].first].op == COMPOSE_OP_FILL) {
                    coverFill = 1u;
                }
            } else if (r->kind == COMPOSE_KIND_TWO_ENDPOINT) {
                return false;
            } else {
                kind = COMPOSE_SPEC_RULE_FIXED;
                if (r->kind == COMPOSE_KIND_FIXED && r->two == COMPOSE_FIXED_NATIVE_STRIKE) {
                    // Another image of this owner cannot seed an object-wide cache that hides the strike's sprite.
                    if (site->call == COMPOSE_CALL_SPRITE) callWide = false;
                    const int32_t sprite = r->fromTemplate | (uint32_t) r->toTemplate << 8;
                    if (site->event == COMPOSE_EVENT_DRAW &&
                        ((site->call == COMPOSE_CALL_SPRITE && site->asset == sprite) || site->call == COMPOSE_CALL_RECT))
                        kind = COMPOSE_SPEC_RULE_NATIVE_STRIKE;
                }
                nBr = 1u;
            }
            bool anyNone = false;
            for (uint32_t k = 0; k < nBr; k++) {
                if (at[k] == COMPOSE_PACK_NONE) anyNone = true;
            }
            uint32_t fallPlace = s->defaultPlacement;
            bool fallMiss = false;
            bool usedNext = false;
            if (anyNone) {
                const uint16_t* n = c;
                while (n != last) {
                    uint32_t nid = *++n;
                    const ComposePackResolver* nr = &iv->resolvers[nid];
                    if (!frame->on[nid]) continue;
                    if ((nr->mask & 0xFFFF0000u) != 0u) callWide = false;
                    if (((key ^ nr->key) & nr->mask) == 0u) {
                        usedNext = true;
                        if (nr->extend == COMPOSE_EXTEND_NONE && (nr->fromProbe >> 7) == 0 &&
                            nr->kind != COMPOSE_KIND_INSTANCE_ROW && nr->kind != COMPOSE_KIND_CALL_BOUNDS &&
                            nr->kind != COMPOSE_KIND_COVER && nr->kind != COMPOSE_KIND_TWO_ENDPOINT &&
                            nr->place[0] != COMPOSE_PACK_NONE) {
                            fallPlace = nr->place[0];
                        } else if (nr->extend == COMPOSE_EXTEND_NONE && (nr->fromProbe >> 7) == 0 &&
                                   (nr->kind == COMPOSE_KIND_INSTANCE_ROW || nr->kind == COMPOSE_KIND_CALL_BOUNDS)) {
                            // Chain one INSTANCE_ROW / CALL_BOUNDS resolver (e.g. the battle controller COVER -> CALL_BOUNDS).
                            uint32_t nnBr = nr->kind == COMPOSE_KIND_INSTANCE_ROW ? 2u
                                            : ((nr->flags & COMPOSE_RESOLVER_STRADDLE) ? 4u : 3u);
                            uint32_t nFall = s->defaultPlacement;
                            bool nFallMiss = false;
                            bool nAnyNone = false;
                            for (uint32_t k = 0; k < nnBr; k++) {
                                if (nr->place[k] == COMPOSE_PACK_NONE) nAnyNone = true;
                            }
                            if (nAnyNone) {
                                const uint16_t* n2 = n;
                                while (n2 != last) {
                                    uint32_t n2id = *++n2;
                                    const ComposePackResolver* nr2 = &iv->resolvers[n2id];
                                    if (!frame->on[n2id]) continue;
                                    if ((nr2->mask & 0xFFFF0000u) != 0u) callWide = false;
                                    if (((key ^ nr2->key) & nr2->mask) == 0u) {
                                        if (nr2->extend == COMPOSE_EXTEND_NONE && (nr2->fromProbe >> 7) == 0 &&
                                            nr2->kind != COMPOSE_KIND_INSTANCE_ROW && nr2->kind != COMPOSE_KIND_CALL_BOUNDS &&
                                            nr2->kind != COMPOSE_KIND_COVER && nr2->kind != COMPOSE_KIND_TWO_ENDPOINT &&
                                            nr2->place[0] != COMPOSE_PACK_NONE) {
                                            nFall = nr2->place[0];
                                        } else {
                                            nFallMiss = true;
                                        }
                                        break;
                                    }
                                }
                            }
                            bool nAnyStay = false;
                            bool nOk = true;
                            for (uint32_t k = 0; k < nnBr; k++) {
                                if (nr->place[k] == COMPOSE_PACK_NONE && nFallMiss) {
                                    out->nextPlace[k] = 0xFFu;
                                    continue;
                                }
                                uint32_t np = nr->place[k] == COMPOSE_PACK_NONE ? nFall : nr->place[k];
                                if (np >= frame->placementCount) { nOk = false; break; }
                                if (frame->placements[np].stay != 0) nAnyStay = true;
                                out->nextPlace[k] = (uint8_t) np;
                            }
                            if (nOk) {
                                out->nextResId = (uint16_t) nid;
                                out->nextKind = (uint8_t) (nr->kind == COMPOSE_KIND_INSTANCE_ROW
                                                           ? COMPOSE_SPEC_RULE_INSTANCE_ROW : COMPOSE_SPEC_RULE_CALL_BOUNDS);
                                uint8_t nstr = (nr->kind == COMPOSE_KIND_CALL_BOUNDS &&
                                                (nr->flags & COMPOSE_RESOLVER_STRADDLE) != 0) ? 1u : 0u;
                                out->nextFlags = (uint8_t) (nstr | ((nr->known & 0x0Fu) << 1) | (nAnyStay ? 0x20u : 0u));
                            }
                            fallMiss = true;
                        } else {
                            fallMiss = true;
                        }
                        break;
                    }
                }
            }
            if (kind == COMPOSE_SPEC_RULE_FIXED && at[0] == COMPOSE_PACK_NONE && fallMiss) return false;
            uint8_t stay = 0u;
            for (uint32_t k = 0; k < nBr; k++) {
                if (at[k] == COMPOSE_PACK_NONE && fallMiss) {
                    out->place[k] = 0xFFu; // per-branch miss to slow path (other branches still hit!)
                    continue;
                }
                uint32_t p = at[k] == COMPOSE_PACK_NONE ? fallPlace : at[k];
                if (p >= frame->placementCount) return false;
                if (frame->placements[p].stay != 0) stay |= (uint8_t) (1u << k);
                out->place[k] = (uint8_t) p;
            }
            out->resId = (uint16_t) id;
            out->kind = (uint8_t) kind;
            out->callWide = callWide ? 1u : 0u;
            out->straddle = (kind == COMPOSE_SPEC_RULE_CALL_BOUNDS && (r->flags & COMPOSE_RESOLVER_STRADDLE) != 0) ? 1u : 0u;
            out->offers = offers ? 1u : 0u;
            out->stay = stay;
            out->known = r->known;
            out->coverFill = (uint8_t) (coverFill | (usedNext ? 2u : 0u));
            return true;
        }
    }
    uint32_t dp = s->defaultPlacement;
    if (dp >= frame->placementCount) return false;
    out->resId = 0xFFFFu;
    out->kind = COMPOSE_SPEC_RULE_FIXED;
    out->callWide = callWide ? 1u : 0u;
    out->offers = offers ? 1u : 0u;
    out->stay = frame->placements[dp].stay != 0 ? 1u : 0u;
    out->place[0] = (uint8_t) dp;
    return true;
}

#if defined(__3DS__)
__attribute__((noinline, section(".text.neonx_cold"))) // (Neon-X's own cold section: not .text.cold.*, late_order.py's closed list)
#else
COMPOSE_SPEC
#endif
uint32_t Compose_marginBandPlace(const ComposeFrame* frame) {
    if (frame == NULL || frame->interval == NULL || frame->interval->scene == NULL) return COMPOSE_MAX_PLACEMENTS;
    const ComposeInterval* iv = frame->interval;
    if ((iv->scene->flags & COMPOSE_SCENE_MARGIN) == 0 || iv->chains == NULL) return COMPOSE_MAX_PLACEMENTS;
    uint32_t p = iv->chains[0];
    return p < frame->placementCount ? p : COMPOSE_MAX_PLACEMENTS;
}

// The entrants' scopes in force (compose.h): entryRow's test for each object's first row (the one its walk reaches:
// every row before it of a lower object), one bit a scope probe.
#if defined(__3DS__)
__attribute__((noinline, section(".text.neonx_cold"))) // (Neon-X's own cold section, as Compose_marginBandPlace's)
#else
COMPOSE_SPEC
#endif
uint64_t Compose_entryScopes(const ComposeFrame* frame) {
    if (!frame->entryRows) return 0;
    const ComposeInterval* iv = frame->interval;
    uint64_t scopes = 0;
    int32_t past = -1; // the highest object of the rows before
    for (uint32_t i = 0; iv->entryCount > i; i++) {
        const ComposePackEntry* e = &iv->entries[i];
        if ((int32_t) e->object <= past) continue;
        past = e->object;
        if ((frame->probeHave & BIT64(e->scope)) && frame->probe[e->scope] != 0.0f) scopes |= BIT64(e->scope);
    }
    return scopes;
}
#endif

#if !defined(__3DS__) || (defined(ENABLE_WAD16) && defined(CTRPORT_M0B))
#if defined(ENABLE_WAD16) && defined(__3DS__) && defined(CTRPORT_M0B)
__attribute__((noinline, noipa, section(".text_omegatop")))
#else
COMPOSE_COLD
#endif
uint32_t Compose_stepPossiblePanels(const ComposeInterval* interval) {
    if (interval == NULL) return 0;
    uint32_t panels = 0;
    for (uint32_t i = 0; interval->scene->observerCount > i; ++i) {
        const ComposePackObserver* o = &interval->observers[i];
        if (!(o->flags & COMPOSE_OBSERVER_STEP)) continue;
        panels |= 1u << interval->templates[o->template].panel;
        if (o->flags & COMPOSE_OBSERVER_WHEN) panels |= 1u << interval->templates[interval->whens[i].template].panel;
    }
    return panels;
}
#endif

// ===[ risercut: a lingering copy under its objects' stock law ]===
// compose.h, "How a copy moves" and "The caller's part"; compose_pack.h COMPOSE_EXTEND_LINGER_LAW.

// A square root with no library call (the composer calls none): VFP's own on the console.
static inline float riserRoot(float v) {
#if defined(__3DS__) && defined(__GNUC__) && !defined(__clang__)
    float r;
    __asm__("vsqrt.f32 %0, %1" : "=t"(r) : "t"(v));
    return r;
#else
    return sqrtf(v);
#endif
}

// The lingering rows of a scene that passed sceneOk. A law must be reachable by object, and its chain cannot
// contain another lingering row: the destroy has no Draw operands or phase match with which to choose a law.
COMPOSE_COLD static int32_t riserSceneLaw(const ComposePackHeader* h, const ComposePackScene* s, const SceneArrays* a) {
    bool hasLaw = false;
    for (uint32_t i = 0; i < s->resolverCount; i++) {
        const ComposePackResolver* r = &a->resolvers[i];
        uint32_t extend = r->extend;
        if (extend & ~COMPOSE_EXTEND_KNOWN) return -1;
        if ((extend & COMPOSE_EXTEND_LINGER_STEP) &&
            (!(extend & COMPOSE_EXTEND_LINGER) || !(h->flags & (COMPOSE_FEATURE2_LINGER_STEP << COMPOSE_FEATURES2_SHIFT))))
            return -1;
        if ((extend & COMPOSE_EXTEND_LINGER_LAW) == 0) continue;
        if ((extend & COMPOSE_EXTEND_LINGER) == 0 || (extend & (COMPOSE_EXTEND_LINGER_STEP | COMPOSE_EXTEND_LINGER_BELOW)) != 0 ||
            (h->flags & (COMPOSE_FEATURE2_LINGER_LAW << COMPOSE_FEATURES2_SHIFT)) == 0 ||
            r->fromProbe == COMPOSE_PACK_NONE || a->ext == NULL || a->ext->whileOnly || a->numbers == NULL ||
            (uint32_t) r->toProbe + COMPOSE_LAW_NUMBERS > a->ext->numberCount)
            return -1;
        const float* n = &a->numbers[r->toProbe];
        float unit = n[0] * n[0] + n[1] * n[1] - 1.0f;
        if (!(unit > -1e-4f && unit < 1e-4f) || !(n[2] >= -64.0f && n[2] <= 64.0f) || !(n[3] >= -64.0f && n[3] <= 64.0f))
            return -1;
        hasLaw = true;
    }
    if (!hasLaw) return 0;
    bool matched = false;
    for (uint32_t i = 0; i < s->objCount; i++) {
        const uint16_t* c = &a->chains[a->objects[i].chain]; // checked by sceneOk
        uint32_t lingers = 0, law = 0;
        for (uint32_t k = 1; k <= (uint32_t) (c[0] >> 8); k++) {
            uint32_t extend = a->resolvers[c[k]].extend;
            lingers += (extend & COMPOSE_EXTEND_LINGER) != 0;
            law |= extend & COMPOSE_EXTEND_LINGER_LAW;
        }
        if (law && lingers != 1) return -1;
        matched |= law != 0;
    }
    return matched ? 1 : -1;
}

// The one lingering row's law, if any, as an index into the scene's numbers (riserSceneLaw checked the chain).
COMPOSE_COLD static int32_t riserLawAt(const ComposeInterval* iv, uint32_t siteObject) {
    if (iv == NULL || iv->route != COMPOSE_ROUTE_COMPOSED || iv->numbers == NULL || siteObject >= iv->objectCount ||
        iv->dense[siteObject] == 0)
        return -1;
    const uint16_t* c = &iv->chains[iv->dense[siteObject] - 1u];
    for (uint32_t i = 1; (uint32_t) (c[0] >> 8) >= i; i++) {
        const ComposePackResolver* r = &iv->resolvers[c[i]];
        if (r->extend & COMPOSE_EXTEND_LINGER) return (r->extend & COMPOSE_EXTEND_LINGER_LAW) ? (int32_t) r->toProbe : -1;
    }
    return -1;
}

COMPOSE_COLD bool Compose_lingerLaw(const ComposeInterval* interval, uint32_t siteObject) {
    return riserLawAt(interval, siteObject) >= 0;
}

// One Step of the law: the Step event turns `direction` (the movement turns with it: x += speed cos d, y -= speed
// sin d) and grows the scales; the built-in motion adds the speed to a moving copy (friction moves speed toward 0
// and stops at it) and moves it.
COMPOSE_COLD static void riserLawStep(ComposeLingerCopy* c, const float* law) {
    float sx = c->stepX * law[0] + c->stepY * law[1], sy = c->stepY * law[0] - c->stepX * law[1];
    c->xscale += law[3], c->yscale += law[3];
    float speed = c->growX;
    if (speed > 0.0f) {
        float next = speed + law[2];
        float k = next > 0.0f ? next / speed : 0.0f;
        c->growX = next > 0.0f ? next : 0.0f;
        sx *= k, sy *= k;
    }
    c->stepX = sx, c->stepY = sy;
    c->x += sx, c->y += sy;
}

// A copy's law, once (the first Step that moves it, or its Alarm take): the index of its row's numbers + 1, or
// RISER_NO_LAW; a law copy's speed is its last Step's length.
#define RISER_NO_LAW 0xFFu
COMPOSE_COLD static void riserAttach(ComposeLingerCopy* c, const ComposeInterval* interval) {
    int32_t at = riserLawAt(interval, c->object);
    c->law = at >= 0 ? (uint8_t) (at + 1) : RISER_NO_LAW;
    if (at >= 0) c->growX = riserRoot(c->stepX * c->stepX + c->stepY * c->stepY), c->growY = 0.0f;
}

// An Alarm take (compose.h, "The caller's part"): a copy only of an object whose row has the law, moved through the
// Step the alarm cut short; from there it is any copy (it waits behind the hinge while it rises, as the stock path
// would come up). Any other snapshot is Compose_lingerTake's.
COMPOSE_COLD int32_t Compose_lingerTakeAny(ComposeLingerPool* pool, const ComposeInterval* interval, const ComposeLingerSnap* snap) {
    if (snap->deltas != COMPOSE_LINGER_ALARM) return Compose_lingerTake(pool, interval, snap);
    if (riserLawAt(interval, snap->object) < 0) return COMPOSE_LINGER_NOT;
    int32_t slot = Compose_lingerTake(pool, interval, snap);
    if (slot < 0) return slot;
    ComposeLingerCopy* c = &pool->copy[slot];
    riserAttach(c, interval);
    riserLawStep(c, &interval->numbers[c->law - 1u]);
    return slot;
}

// Compose_lingerStep's move of a copy that is not fresh: by its row's law, or on its parabola.
COMPOSE_COLD static void riserStep(ComposeLingerCopy* c, const ComposeInterval* interval) {
    if (c->state & COMPOSE_LINGER_RETIRED) {
        c->x += c->stepX, c->y += c->stepY;
        return;
    }
    if (c->law == 0) riserAttach(c, interval);
    if (c->law != RISER_NO_LAW && interval != NULL && interval->numbers != NULL) {
        riserLawStep(c, &interval->numbers[c->law - 1u]);
    } else {
        c->stepX += c->growX, c->stepY += c->growY;
        c->x += c->stepX, c->y += c->stepY;
    }
    c->image += c->imageStep;
    c->angle += c->angleStep;
}

#if !defined(__3DS__) || defined(CTRPORT_TWOCAM)
#if defined(__GNUC__)
// (after both draw bodies, so that no hot code moves: plain_s.cmake, late_reserve.ld)
#define COMPOSE_REACT_CODE __attribute__((noinline, cold, section(".post_hot.text.neonxreact")))
#else
#define COMPOSE_REACT_CODE
#endif
// ===[ A reaction child's answer from the frame's facts (compose.h; exfuse5198, lab metlate4950) ]===
// Compose_specPlace sends a reaction child's draw (frame->entryRows and entrySite, no entrant row) to its operand ask.
// Compose_reactPlace gives that ask's placement without the operands: the operand ask's chainPlace gives the placement
// the walk without operands gives whenever every row of the key up to the one that answers answers by its place alone
// (FIXED or PIECES, no excursion row: the walk of Compose_specPlace's operand-free branch, statement for statement).
// Returns that placement, with COMPOSE_REACT_MOVES when it has reaction Tops (entryTops(react): a Top piece that does
// not repeat) and COMPOSE_REACT_OFFERS when the object's chain has a margin offer (marginDraw's first tests), or
// COMPOSE_ANSWER_NONE when the site is no such draw, an object with a tail (specOwnSite), or its row extends.
COMPOSE_REACT_CODE uint32_t Compose_reactPlace(const ComposeFrame* frame, const ComposeSite* site) {
    if (!specFrame(frame) || site->call == COMPOSE_CALL_CLEAR || !frame->entryRows) return COMPOSE_ANSWER_NONE;
    if (entryRow(frame, site) != NULL || !reactRow(frame, site)) return COMPOSE_ANSWER_NONE;
    if (COMPOSE_UNLIKELY(frame->tails != NULL) && tailSite(frame, site)) return COMPOSE_ANSWER_NONE;
    const ComposeInterval* iv = frame->interval;
    uint32_t chain = iv->objectCount > site->object ? iv->dense[site->object] : 0u, place = COMPOSE_PACK_NONE, extend = 0;
    if (chain != 0) {
        const uint16_t* c = &iv->chains[chain - 1u];
        const uint16_t* last = c + (c[0] >> 8);
        uint32_t key = Compose_siteKey(site);
        while (c != last && place == COMPOSE_PACK_NONE) {
            uint32_t id = *++c;
            const ComposePackResolver* r = &iv->resolvers[id];
            if (!frame->on[id]) continue;
            if (((key ^ r->key) & r->mask) != 0u) continue;
            if ((r->fromProbe >> 7) || (r->kind != COMPOSE_KIND_FIXED && r->kind != COMPOSE_KIND_PIECES)) return COMPOSE_ANSWER_NONE;
            place = r->place[0];
            if (place != COMPOSE_PACK_NONE) extend = r->extend;
        }
    }
    if (place == COMPOSE_PACK_NONE) place = iv->scene->defaultPlacement;
    if (place >= frame->placementCount || (extend & COMPOSE_EXTEND_GEOMETRY) != 0) return COMPOSE_ANSWER_NONE;
    bool offers = chain != 0 && (iv->scene->flags & COMPOSE_SCENE_MARGIN) && (iv->chains[chain - 1u - 2u] & 255u);
    return place | (entryTops(frame, place, true) != 0 ? COMPOSE_REACT_MOVES : 0u) | (offers ? COMPOSE_REACT_OFFERS : 0u);
}

// What Compose_specPlace's operand ask answers this draw, for a fact of Compose_reactPlace, in its own order:
// 0, ask it (an excursion refusal, a tail's draw, the stay twin taken, or a draw wholly above the view of an object
// with a margin offer, which it asks Compose_resolve about); 2, the composer's own answer per draw
// (COMPOSE_PLACE_DYNAMIC: entryState MOVED, or REFUSED for unknown bounds on a row with a stay, both only for a
// reaction dy); 1, the placement as it is (ENTRY_NATIVE, and no margin: marginDraw gives no band to an object without
// an offer, and is the only writer of COMPOSE_WRITE_MARGIN).
COMPOSE_REACT_CODE uint32_t Compose_reactKeeps(const ComposeFrame* frame, uint32_t fact, const ComposeOperands* operands) {
    uint32_t place = fact & 0xFFu;
    if (operands->excursion > 1 || (COMPOSE_UNLIKELY(operands->tail != 0) && frame->tails != NULL)) return 0;
    if (frame->placements[place].stay && takesStay(frame, operands)) return 0;
    if ((fact & COMPOSE_REACT_MOVES) && operands->react == 1) return 2;
    bool above = (frame->interval->scene->flags & COMPOSE_SCENE_MARGIN) && operands->boundsKind == COMPOSE_BOUNDS_ACTUAL &&
                 operands->bounds[1] < operands->bounds[3] && operands->bounds[3] <= frame->viewY &&
                 operands->bounds[0] < operands->bounds[2];
    return above && (fact & COMPOSE_REACT_OFFERS) ? 0u : 1u;
}
#endif
