// Live responder lists: see z_livelist.h. Late code and statics only on the 3DS (.text_livelist, .bss_livelist:
// platform/3ds/late_reserve.ld), so nothing that existed moves.
#include "z_livelist.h"

#ifdef LIVELIST_ON

#include "event_table.h"
#include "log.h"
#include "runner.h"
#include "stb_ds.h"

#include <stdlib.h>
#include <string.h>

#if defined(__arm__) && defined(__3DS__)
#define LL_CODE __attribute__((noinline, section(".text_livelist")))
#define LL_RODATA __attribute__((section(".rodata_livelist")))
#define LL_BSS __attribute__((section(".bss_livelist,\"aw\",%nobits @")))
#else
#define LL_CODE __attribute__((noinline))
#define LL_RODATA
#define LL_BSS
#endif

uint32_t LiveList_epoch LL_BSS;

static struct {
    const SlotResponderEntry* bySlot; // the table the lists are of
    uint32_t totalEntries;
    int32_t slotCount;
    uint32_t gen;         // a slot whose stamp is another value has no list yet
    uint32_t* stamp;      // per slot
    uint16_t* count;      // per slot
    uint16_t* live;       // per responder entry, at the table's own offsets: each slot's listed indices, ascending
    const Runner* runner; // the lists are this runner's, in this room
    int32_t room;
    bool failed; // the arrays couldn't be had in this room: no lists until the runner or the room changes
} ll LL_BSS;

// A named constant in the unit's own section (a string literal would go in the shared .rodata and move what follows).
static const char llNoMemory[] LL_RODATA =
    "livelist: no memory for the responder lists (%d slots, %u responders); full scans until the room changes\n";

static void llReset(void) LL_CODE;
static void llReset(void) {
    LiveList_epoch++;
    ll.gen++;
    if (ll.gen == 0) ll.gen = 1; // 0 is what a fresh stamp holds
}

// The three arrays for this table; false without them.
static bool llTable(const ResolvedEventTable* t) LL_CODE;
static bool llTable(const ResolvedEventTable* t) {
    if (ll.stamp != nullptr && ll.bySlot == t->bySlot && ll.totalEntries == t->totalEntries && ll.slotCount == t->slotCount) return true;
    free(ll.stamp);
    free(ll.count);
    free(ll.live);
    ll.bySlot = nullptr;
    ll.stamp = (uint32_t*) calloc((size_t) t->slotCount + 1, sizeof(uint32_t));
    ll.count = (uint16_t*) calloc((size_t) t->slotCount + 1, sizeof(uint16_t));
    ll.live = (uint16_t*) calloc((size_t) t->totalEntries + 1, sizeof(uint16_t));
    if (ll.stamp == nullptr || ll.count == nullptr || ll.live == nullptr) {
        free(ll.stamp);
        free(ll.count);
        free(ll.live);
        ll.stamp = nullptr;
        ll.count = nullptr;
        ll.live = nullptr;
        ll.failed = true;
        logWarn(llNoMemory, (int) t->slotCount, (unsigned) t->totalEntries);
        return false;
    }
    ll.bySlot = t->bySlot;
    ll.totalEntries = t->totalEntries;
    ll.slotCount = t->slotCount;
    llReset();
    return true;
}

const uint16_t* LiveList_slot(Runner* runner, int32_t slot, uint32_t* outCount) LL_CODE;
const uint16_t* LiveList_slot(Runner* runner, int32_t slot, uint32_t* outCount) {
    const ResolvedEventTable* t = &runner->eventTable;
    if (runner->instancesByExactObject == nullptr || (uint32_t) slot >= (uint32_t) t->slotCount) return nullptr;
    if (ll.runner != runner || ll.room != runner->currentRoomIndex) {
        ll.runner = runner;
        ll.room = runner->currentRoomIndex;
        ll.failed = false; // the retry boundary after a failed allocation
        llReset();
    }
    if (ll.failed || !llTable(t)) return nullptr;
    uint32_t lo = t->bySlotStart[slot];
    uint32_t n = t->bySlotStart[slot + 1] - lo;
    if (n > 65535u) return nullptr;
    uint16_t* live = ll.live + lo;
    if (ll.stamp[slot] != ll.gen) {
        // The one full scan: every responder that has an instance now.
        const SlotResponderEntry* entries = t->bySlot + lo;
        Instance*** buckets = runner->instancesByExactObject;
        uint32_t count = 0;
        for (uint32_t i = 0; n > i; i++) {
            if (arrlen(buckets[entries[i].concreteObjectId]) != 0) live[count++] = (uint16_t) i;
        }
        ll.count[slot] = (uint16_t) count;
        ll.stamp[slot] = ll.gen;
    }
    *outCount = ll.count[slot];
    return live;
}

void LiveList_born(Runner* runner, int32_t object) LL_CODE;
void LiveList_born(Runner* runner, int32_t object) {
    LiveList_epoch++;
    const ResolvedEventTable* t = &runner->eventTable;
    if (ll.stamp == nullptr || ll.bySlot != t->bySlot || (uint32_t) object >= (uint32_t) t->objectCount) return;
    for (uint32_t i = t->byObjectStart[object]; t->byObjectStart[object + 1] > i; i++) {
        uint32_t slot = t->byObject[i].slot;
        if (slot >= (uint32_t) ll.slotCount || ll.stamp[slot] != ll.gen) continue; // no list yet: its scan will see the object
        uint32_t lo = t->bySlotStart[slot];
        uint32_t n = t->bySlotStart[slot + 1] - lo;
        const SlotResponderEntry* entries = t->bySlot + lo;
        // A slot's entries are in ascending object order (event_table.c): find the object's.
        uint32_t a = 0, b = n;
        while (b > a) {
            uint32_t m = (a + b) / 2;
            if (object > entries[m].concreteObjectId) a = m + 1;
            else b = m;
        }
        if (a >= n || entries[a].concreteObjectId != object) {
            ll.stamp[slot] = 0; // not found where the order says: scan this slot in full the next time
            continue;
        }
        uint16_t* live = ll.live + lo;
        uint32_t count = ll.count[slot];
        uint32_t k = count;
        while (k > 0 && live[k - 1] > a) k--;
        if (k > 0 && live[k - 1] == a) continue; // still listed from before its instances went
        memmove(&live[k + 1], &live[k], (size_t) (count - k) * sizeof(uint16_t));
        live[k] = (uint16_t) a;
        ll.count[slot] = (uint16_t) (count + 1);
    }
}

void LiveList_free(Runner* runner) LL_CODE;
void LiveList_free(Runner* runner) {
    (void) runner;
    free(ll.stamp);
    free(ll.count);
    free(ll.live);
    memset(&ll, 0, sizeof(ll));
    LiveList_epoch++;
}

#endif
