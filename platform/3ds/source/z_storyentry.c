// storyentry (UNDERTALE Old): a New Home story battle reads its own monsters ahead.
//
// One room (the story battle room) holds 18 story battles. The corridor's trigger sets global.flag[450] and starts the
// encounter animation; the object placed in the battle room then makes the monsters `if flag[450] == K`. The room's plan
// scene has one encounter's monsters, so btlentry's read-ahead (z_btlentry.c's btTarget) read the rest of the room's set
// during the soul's flight and left the others' art to the room change frame, read from the SD card while the last
// flight picture stayed on screen: a visible hitch on the New Home walk. The
// room plan now has a scene per encounter (build_plan.py story_encounters: sub STORY_SUB + K, the room scene's tiles and
// code and that encounter's art), and btTarget asks CtrStoryEntry_scene which one to read: flag[450]'s, as the game
// will pick it two frames later, else the room's own as before. On the corridor walk, the next trigger can
// stage private reads while the player approaches. The game's encounter confirmation hands off completed reads.
// CtrStoryEntry_makeRoom: at the battle room's load (z_btlentry.c's CtrStoryEntry_roomLoad, before bthand), room in the
// texture budget and linear memory for the tiles btlentry read, evicting as the room load's whole set does a moment later
// (usWholeMakeRoom): the scene's resident tiles count as used in the old room's last frame, then the least recently used
// tiles not drawn in it go. bthand left a tile without room to the room load, which read it again from the SD card.
// Reads VM state to select the scene and manage assets. Instance state, encounter timing and RNG stay with the VM.
// The original scene and eviction helpers use their AAC inputs. The walk predictor uses appended late inputs.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(ENABLE_WAD16) && defined(CTRPORT_STORYENTRY)
#include <3ds.h>

#include "ctr_textures.h"
#include "gml_array.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "roomplan_format.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"

#ifdef ENABLE_WAD16 // AAC inputs: an explicit guard (test_aacslot_shared.py)
#define ST_TEXT __attribute__((noinline, section(".aacout.text.storyentry")))
// Constants in the text input (its own name with the assembler flags and a comment mark after it, so the compiler sees
// another section and takes no type conflict with the code): the AAC rodata slot ends in N8a release-only inputs.
#define ST_CONST __attribute__((aligned(4), section(".aacout.text.storyentry,\"ax\",%progbits @")))
#endif
#define ST_FLAG 450      // build_plan.py STORY_FLAG: the element the story battle generator's Create tests
#define ST_SUB 0x8100u   // build_plan.py STORY_SUB: an encounter's scene is sub ST_SUB + K
#define ST_KEYS 256u     // build_plan.py STORY_KEYS
#define ST_KEY_MASK 0x07FFFFFFu

const uint8_t* CtrStoryEntry_scene(Runner* runner, const uint8_t* plan, int32_t room, int32_t* group);
bool CtrStoryEntry_makeRoom(CtrTextureCache* cache, const uint8_t* scene, uint64_t bytes, uint32_t floor);

static const char stFlag[] ST_CONST = "flag";

// global.flag[ST_FLAG] when it is a whole number below ST_KEYS (a value one of the Create's `== K` cases can match),
// else -1. The VM keeps a global under its VARI entry's id in the global scope's map; varNameMap gives a name's first
// entry's id, and the plan has encounter scenes only when that entry is the global (build_plan.py story_encounters,
// codeclose.global_var_id). The map's probe is written out here (no inline helper gets an out-of-line copy), and the
// array read as GMLArray_slot reads it.
static ST_TEXT int32_t stEncounter(Runner* runner) {
    VMContext* ctx = runner->vmContext;
    if (ctx == nullptr || ctx->globalScopeInstance == nullptr) return -1;
    ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) stFlag);
    if (0 > slot) return -1;
    int32_t key = (int32_t) ctx->varNameMap[slot].value;
    const IntRValueHashMap* map = &ctx->globalScopeInstance->selfVars;
    const RValue* value = nullptr;
    uint32_t idx = ((uint32_t) key * 0x9E3779B9u) & map->mask;
    for (uint32_t n = 0; map->capacity > n; n++, idx = (idx + 1u) & map->mask) {
        if (map->entries[idx].key == key) {
            value = &map->entries[idx].value;
            break;
        }
        if (map->entries[idx].key == INT_RVALUE_HASHMAP_EMPTY_KEY) break;
    }
    if (value == nullptr || value->type != RVALUE_ARRAY || value->array == nullptr) return -1;
    const GMLArray* array = value->array;
    const RValue* cell = nullptr;
    if (array->type == GML_LEGACY_ARRAY) {
        if (array->legacy.rowCount > 0 && array->legacy.rows[0].length > ST_FLAG) cell = &array->legacy.rows[0].data[ST_FLAG];
    } else if (array->modern.length > ST_FLAG) {
        cell = &array->modern.data[ST_FLAG];
    }
    if (cell == nullptr) return -1;
    if (cell->type == RVALUE_INT32) return 0 <= cell->int32 && (int32_t) ST_KEYS > cell->int32 ? cell->int32 : -1;
    if (cell->type != RVALUE_REAL || !(cell->real >= 0) || !((GMLReal) ST_KEYS > cell->real)) return -1;
    int32_t k = (int32_t) cell->real;
    return (GMLReal) k == cell->real ? k : -1;
}

// btTarget's story branch: the plan's scene for the room's encounter now (sub ST_SUB + flag[450], *group = that sub)
// if the plan has one, else the room's own scene (*group = -1), as btTarget took it; null if the plan has neither.
ST_TEXT const uint8_t* CtrStoryEntry_scene(Runner* runner, const uint8_t* plan, int32_t room, int32_t* group) {
    *group = -1;
    if (0 > room) return nullptr;
    RoomPlanHeader h;
    memcpy(&h, plan, sizeof(h));
    size_t at = sizeof(h);
    const uint8_t* whole = nullptr;
    int32_t k = -2; // flag[450], read at the first encounter scene
    for (uint32_t i = 0; h.sceneCount > i; i++) {
        RoomPlanScene s;
        memcpy(&s, plan + at, sizeof(s));
        if (s.room == (uint32_t) room) {
            if (s.sub == ROOMPLAN_NO_SUB) {
                if (whole == nullptr) whole = plan + at;
            } else if (ST_KEYS > (uint32_t) s.sub - ST_SUB) {
                if (k == -2) k = stEncounter(runner);
                if ((uint32_t) k == (uint32_t) s.sub - ST_SUB) {
                    *group = (int32_t) s.sub;
                    return plan + at;
                }
            }
        }
        at += RoomPlan_sceneSize(&s);
    }
    return whole;
}

// Room for bytes more of the scene's tiles: below the texture budget, and with floor bytes of linear memory left after
// them. The scene's resident tiles first count as used in the frame before this one (the old room's last drawn frame:
// the room change frame isn't drawn), then the least recently used tiles not drawn since go, one at a time. False if no
// such tile is left and there is still no room.
ST_TEXT bool CtrStoryEntry_makeRoom(CtrTextureCache* cache, const uint8_t* scene, uint64_t bytes, uint32_t floor) {
    if (cache->frame == 0) return false;
    RoomPlanScene s;
    memcpy(&s, scene, sizeof(s));
    for (uint32_t i = 0; s.tileCount > i; i++) {
        uint32_t entry;
        memcpy(&entry, scene + sizeof(s) + (size_t) i * 4u, 4);
        uint32_t p = (entry & ST_KEY_MASK) >> 8, t = entry & 0xFFu;
        if (p >= cache->pageCount) continue;
        CtrPage* page = &cache->pages[p];
        if (!page->layoutKnown || page->tiles == nullptr || t >= (uint32_t) (page->tilesX * page->tilesY)) continue;
        CtrTile* tile = &page->tiles[t];
        if (tile->valid && cache->frame - 1u > tile->lastUsedFrame) tile->lastUsedFrame = cache->frame - 1u;
    }
    while ((uint64_t) cache->residentBytes + bytes > (uint64_t) cache->budgetBytes ||
           (uint64_t) linearSpaceFree() < (uint64_t) floor + bytes) {
        if (!CtrTextures_evictLeastRecentIdle(cache, 1)) return false;
    }
    return true;
}
void walkStage(CtrTextureCache* cache, int32_t encounter);
void walkProbe(CtrTextureCache* cache, bool battle, int32_t group, bool drop);
#include "log.h"

#ifdef CTRPORT_K6_HEAP_PEAK
#include <malloc.h>

#define K6_PEAK_TEXT __attribute__((noipa, section(".text_storyhitch_tail")))
static __attribute__((section(".bss_k6_peak"))) bool peakArmed;
static __attribute__((section(".bss_k6_peak"))) unsigned peakBytes;

extern void __malloc_lock(struct _reent* r);
extern void __malloc_unlock(struct _reent* r);
void CtrK6Peak_begin(void);
void CtrK6Peak_finish(void);
bool CtrK6Peak_lock(struct _reent* r);
void CtrK6Peak_sampleUnlock(struct _reent* r);
uint64_t CtrK6Trace_now(void);
void CtrK6Trace_event(char kind, uint64_t start, uint32_t arg);

// Measure the newlib heap while its recursive lock still excludes other threads.
// This diagnostic leaves the production audio arena in service.
K6_PEAK_TEXT void CtrK6Peak_begin(void) {
    __malloc_lock(_REENT);
    peakBytes = (unsigned) mallinfo().uordblks;
    __atomic_store_n(&peakArmed, true, __ATOMIC_RELEASE);
    __malloc_unlock(_REENT);
}

K6_PEAK_TEXT void CtrK6Peak_finish(void) {
    if (!__atomic_load_n(&peakArmed, __ATOMIC_ACQUIRE)) return;
    __malloc_lock(_REENT);
    __atomic_store_n(&peakArmed, false, __ATOMIC_RELEASE);
    unsigned bytes = peakBytes;
    __malloc_unlock(_REENT);
    logInfo("K6 heap live peak: %u B through approach and handoff\n", bytes);
}

K6_PEAK_TEXT bool CtrK6Peak_lock(struct _reent* r) {
    if (!__atomic_load_n(&peakArmed, __ATOMIC_ACQUIRE)) return false;
    __malloc_lock(r);
    return true;
}

K6_PEAK_TEXT void CtrK6Peak_sampleUnlock(struct _reent* r) {
    if (__atomic_load_n(&peakArmed, __ATOMIC_RELAXED)) {
        unsigned used = (unsigned) mallinfo().uordblks;
        if (used > peakBytes) peakBytes = used;
    }
    __malloc_unlock(r);
}
#endif

/* Stage encounter assets during the corridor approach. The game confirms the actual trigger. */
#define WALK_PROBE __attribute__((noinline, section(".text_storyhitch_tail")))

static const char stThresholdName[] __attribute__((section(".rodata_storyhitch_tail"))) = "threshold";
static const char stPlayerName[] __attribute__((section(".rodata_storyhitch_tail"))) = "obj_mainchara";
static const char stEngagerName[] __attribute__((section(".rodata_storyhitch_tail"))) = "obj_story_engager";
static const char stProbeConfirmText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk probe confirm: prediction %ld group %ld frame %u after %u frames\n";
#ifdef CTRPORT_STORYHITCH_WALK_LOG
static const char stProbeCancelText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk probe cancel: prediction %ld frame %u after %u frames\n";
static const char stProbeStartText[] __attribute__((section(".rodata_storyhitch_tail"))) = "K6 walk probe start: prediction %ld frame %u x %.0f target x %.0f\n";
#endif

static WALK_PROBE int32_t walkThreshold(const Instance* instance, int32_t key) {
    const IntRValueHashMap* vars = &instance->selfVars;
    uint32_t at = ((uint32_t) key * 0x9E3779B9u) & vars->mask;
    for (uint32_t i = 0; i < vars->capacity; i++, at = (at + 1u) & vars->mask) {
        if (vars->entries[at].key == INT_RVALUE_HASHMAP_EMPTY_KEY) break;
        if (vars->entries[at].key != key) continue;
        const RValue* value = &vars->entries[at].value;
        if (value->type == RVALUE_INT32) return value->int32;
        if (value->type == RVALUE_REAL && value->real >= 0 && value->real < 256) {
            int32_t whole = (int32_t) value->real;
            if (value->real == (GMLReal) whole) return whole;
        }
        break;
    }
    return -1;
}

static WALK_PROBE const Instance* walkTrigger(Runner* runner, Instance** triggers, int32_t* encounter) {
    *encounter = -1;
    if (arrlen(triggers) == 0) return nullptr;
    int32_t flag = stEncounter(runner);
    ptrdiff_t slot = shgeti(runner->vmContext->varNameMap, stThresholdName);
    if (flag < 0 || slot < 0) return nullptr;
    int32_t key = (int32_t) runner->vmContext->varNameMap[slot].value;
    const Instance* next = nullptr;
    for (ptrdiff_t i = 0; i < arrlen(triggers); i++) {
        const Instance* trigger = triggers[i];
        if (trigger->destroyed || !trigger->active) continue;
        int32_t threshold = walkThreshold(trigger, key);
        if (threshold > flag && (*encounter < 0 || threshold < *encounter)) {
            *encounter = threshold;
            next = trigger;
        }
    }
    return next;
}

#define WALK_BSS __attribute__((section(".bss_storyhitch,\"aw\",%nobits @")))
#define WALK_DATA __attribute__((section(".data_storyhitch")))
static WALK_BSS const DataWin* walkNamesOf;
static WALK_DATA int32_t walkPlayer = -1, walkEngager = -1;
static WALK_BSS uint32_t walkTarget;
static WALK_BSS uint32_t walkFirst, walkVisit;
static WALK_DATA int32_t walkKey = -1;

WALK_PROBE void walkProbe(CtrTextureCache* cache, bool battle, int32_t group, bool drop) {
    Runner* runner = cache->runner;
    if (walkNamesOf != runner->dataWin) {
        walkNamesOf = runner->dataWin;
        walkKey = -1;
        walkPlayer = walkEngager = -1;
        for (uint32_t i = 0; i < runner->dataWin->objt.count; i++) {
            const char* name = runner->dataWin->objt.objects[i].name;
            if (name == nullptr) continue;
            if (strcmp(name, stPlayerName) == 0) walkPlayer = (int32_t) i;
            if (strcmp(name, stEngagerName) == 0) walkEngager = (int32_t) i;
        }
    }
    if (battle && walkKey >= 0 && walkVisit == cache->roomStartFrame) {
        logInfo(stProbeConfirmText,
            (long) walkKey, (long) group, (unsigned) cache->frame, (unsigned) (cache->frame - walkFirst));
        walkKey = -1;
    }
    if (walkVisit != cache->roomStartFrame || drop || battle) walkKey = -1;
    walkVisit = cache->roomStartFrame;
    if (battle || drop || walkEngager < 0 || walkPlayer < 0 || runner->instancesByExactObject == nullptr ||
        runner->vmContext == nullptr || runner->pendingRoom >= 0) {
        walkStage(cache, -1);
        return;
    }
    Instance*** by = runner->instancesByExactObject;
    Instance** players = by[walkPlayer];
    if (arrlen(players) != 1 || players[0]->destroyed || !players[0]->active) {
        walkKey = -1;
        walkStage(cache, -1);
        return;
    }
    int32_t encounter;
    const Instance* target = walkTrigger(runner, by[walkEngager], &encounter);
    if (target == nullptr) {
        walkKey = -1;
        walkStage(cache, -1);
        return;
    }
    const Instance* player = players[0];
    float dx = target->x - player->x, dy = target->y - player->y;
    float px = target->x - player->xprevious, py = target->y - player->yprevious;
    float distance = dx * dx + dy * dy, previous = px * px + py * py;
    // A pause can last indefinitely. Keep private reads only while the player approaches this trigger.
    if (walkKey >= 0 && (encounter != walkKey || target->instanceId != walkTarget || distance >= previous)) {
#ifdef CTRPORT_K6_HEAP_PEAK
        CtrK6Trace_event('Y', CtrK6Trace_now(), cache->frame);
#endif
#ifdef CTRPORT_STORYHITCH_WALK_LOG
        logInfo(stProbeCancelText,
            (long) walkKey, (unsigned) cache->frame, (unsigned) (cache->frame - walkFirst));
#endif
        walkKey = -1;
        walkStage(cache, -1);
#ifdef CTRPORT_K6_HEAP_PEAK
        CtrK6Peak_finish();
#endif
    }
    if (walkKey < 0 && distance < previous) {
        walkKey = encounter;
        walkTarget = target->instanceId;
        walkFirst = cache->frame;
#ifdef CTRPORT_K6_HEAP_PEAK
        CtrK6Peak_begin();
#endif
#ifdef CTRPORT_STORYHITCH_WALK_LOG
        logInfo(stProbeStartText,
            (long) walkKey, (unsigned) cache->frame, (double) player->x, (double) target->x);
#endif
    }
    walkStage(cache, walkKey);
}

#endif
