#if defined(CTRPORT_MUSAHEAD)
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctr_textures.h"
#include "log.h"
#include "roomplan_format.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"

#define MUSIC_CODE __attribute__((noinline, noipa, section(".text_musahead")))
#define MUSIC_DATA __attribute__((section(".rodata_musahead")))
#include "musahead_generated.h"

void utflPkCollect(CtrTextureCache* cache, bool drop);
const uint8_t* RoomPlan_utstallPlan(const CtrTextureCache* cache);
int32_t RoomPlan_utstallGroup(Runner* runner);
bool CtrMusicAhead_enter(uint32_t instance, bool bound);
void CtrMusicAhead_publish(uint32_t instance, int32_t rule);
uint32_t CtrMusicAhead_rule(uint32_t rule, uint32_t* group);
MUSIC_CODE void CtrMusicAhead_collect(CtrTextureCache* cache, bool drop);

enum { MusicGroupBits = 9, MusicGroupMask = (1 << MusicGroupBits) - 1 };
enum { MusicNoRule = -1, MusicUnreadableFlag = -2 };
static const char musicExpected[] MUSIC_DATA = "Battle music: group %ld fallback EXPECTED: %s\n";
static const char musicUnexpected[] MUSIC_DATA = "Battle music: group %ld fallback UNEXPECTED: %s\n";
static const char musicRefused[] MUSIC_DATA = "build-time refusal";
static const char musicOtherGroup[] MUSIC_DATA = "outside the battle dispatcher";
static const char musicFlagUnavailable[] MUSIC_DATA = "encounter flag unreadable";
static const char musicTwoBattlers[] MUSIC_DATA = "two or more live battlers";

// The compiler emits a less-than-zero test only for a flag whose value is
// stable through the encounter. Leave unknown cell types to the normal play.
MUSIC_CODE static int musicSign(const Runner* runner, int32_t flag) {
    const VMContext* vm = runner->vmContext;
    if (vm == NULL || vm->globalScopeInstance == NULL) return -1;
    const RValue* value = IntRValueHashMap_findSlot(&vm->globalScopeInstance->selfVars, MusicFlag);
    if (value == NULL || value->type != RVALUE_ARRAY || value->array == NULL) return -1;
    const RValue* cell = GMLArray_slot(value->array, flag);
    if (cell == NULL) return -1;
    if (cell->type == RVALUE_INT32) return cell->int32 < 0;
    if (cell->type != RVALUE_REAL || !(cell->real >= -2147483648.0 && cell->real <= 2147483647.0)) return -1;
    int32_t whole = (int32_t) cell->real;
    return (GMLReal) whole == cell->real ? whole < 0 : -1;
}

MUSIC_CODE static int32_t musicMatch(const Runner* runner, int32_t group) {
    for (size_t i = 0; i < sizeof(musicRules) / sizeof(musicRules[0]); i++) {
        int32_t key = musicRules[i][0] & MusicGroupMask;
        if (key > group) break;
        if (key != group) continue;
        int32_t flag = musicRules[i][0] >> MusicGroupBits;
        int match = flag == 0 ? 1 : musicSign(runner, flag);
        if (match < 0) return MusicUnreadableFlag;
        if (match != 0) return (int32_t) i;
    }
    return MusicNoRule;
}

// The opener reads the group and SOND ID from the same immutable rule that the
// game thread selected. Keep both tied to the instance in the atomic request.
MUSIC_CODE uint32_t CtrMusicAhead_rule(uint32_t rule, uint32_t* group) {
    *group = musicRules[rule][0] & MusicGroupMask;
    return musicRules[rule][1];
}

MUSIC_CODE static const char* musicNoRuleReason(int32_t group) {
    for (size_t i = 0; i < sizeof(musicRefusals) / sizeof(musicRefusals[0]); i++) {
        if (musicRefusals[i] == group) return musicRefused;
    }
    return musicOtherGroup;
}

MUSIC_CODE void CtrMusicAhead_collect(CtrTextureCache* cache, bool drop) {
    const Runner* runner = cache != NULL ? cache->runner : NULL;
    const uint8_t* plan = runner != NULL ? RoomPlan_utstallPlan(cache) : NULL;
    bool bound = plan != NULL && memcmp(plan + offsetof(RoomPlanHeader, sha256), musicDigest, sizeof(musicDigest)) == 0;
    const uint32_t ambiguous = UINT32_MAX - 1;
    uint32_t instance = 0;
    if (bound) {
        if (runner->currentRoomIndex == MusicRoom) {
            instance = UINT32_MAX;
        } else if (runner->instancesByExactObject != NULL) {
            Instance** battlers = runner->instancesByExactObject[MusicBattler];
            for (ptrdiff_t i = 0; i < arrlen(battlers); i++) {
                if (!battlers[i]->active || battlers[i]->destroyed) continue;
                if (instance != 0) {
                    instance = ambiguous;
                    break;
                }
                instance = battlers[i]->instanceId;
            }
        }
    }
    if (CtrMusicAhead_enter(instance, bound)) {
        int32_t group = RoomPlan_utstallGroup(cache->runner);
        int32_t rule = instance == ambiguous ? MusicNoRule : musicMatch(runner, group);
        if (instance == ambiguous) logInfo(musicUnexpected, (long) group, musicTwoBattlers);
        else if (rule == MusicUnreadableFlag) logInfo(musicUnexpected, (long) group, musicFlagUnavailable);
        else if (rule == MusicNoRule) logInfo(musicExpected, (long) group, musicNoRuleReason(group));
        CtrMusicAhead_publish(instance, rule);
    }
    utflPkCollect(cache, drop);
}
#endif
