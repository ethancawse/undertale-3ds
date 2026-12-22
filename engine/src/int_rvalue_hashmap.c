#include "int_rvalue_hashmap.h"

#include <stdlib.h>
#include "string_compat.h"

#define INITIAL_CAPACITY 8

static inline bool nextInsertGrows(const IntRValueHashMap* map) {
    return (map->count + 1) * 4 > map->capacity * 3;
}

static inline uint32_t grownCapacity(const IntRValueHashMap* map) {
    return map->capacity == 0 ? INITIAL_CAPACITY : map->capacity * 2;
}

// Reinserts an existing entry into a freshly-grown table. Skips the resize check and the count update because the caller already accounts for both.
static void rawInsert(IntRValueHashMap* map, int32_t key, RValue value) {
    uint32_t idx = ((uint32_t) key * 0x9E3779B9u) & map->mask;
    while (map->entries[idx].key != INT_RVALUE_HASHMAP_EMPTY_KEY) {
        idx = (idx + 1) & map->mask;
    }
    map->entries[idx].key = key;
    map->entries[idx].value = value;
}

static void growInto(IntRValueHashMap* map, IntRValueEntry* entries, uint32_t capacity) {
    uint32_t oldCapacity = map->capacity;
    IntRValueEntry* oldEntries = map->entries;
    // 0xFF sets every key to -1 (the empty sentinel); empty value bytes are never read.
    memset(entries, 0xFF, capacity * sizeof(IntRValueEntry));
    map->entries = entries;
    map->capacity = capacity;
    map->mask = capacity - 1;
    map->count = 0;
    if (oldEntries != nullptr) {
        repeat(oldCapacity, i) {
            int32_t k = oldEntries[i].key;
            if (k != INT_RVALUE_HASHMAP_EMPTY_KEY) {
                rawInsert(map, k, oldEntries[i].value);
                map->count++;
            }
        }
        free(oldEntries);
    }
}

IntRValueHashMapGrowth IntRValueHashMap_tryGrowForKey(IntRValueHashMap* map, int32_t key) {
    if (!nextInsertGrows(map) || IntRValueHashMap_contains(map, key)) return INT_RVALUE_NO_GROWTH;
    uint32_t capacity = grownCapacity(map);
    IntRValueEntry* entries = malloc(capacity * sizeof(IntRValueEntry));
    if (entries == nullptr) return INT_RVALUE_GROWTH_REFUSED;
    growInto(map, entries, capacity);
    return INT_RVALUE_GREW;
}

void IntRValueHashMap_freeAllValues(IntRValueHashMap* map) {
    if (map->entries != nullptr) {
        repeat(map->capacity, i) {
            if (map->entries[i].key != INT_RVALUE_HASHMAP_EMPTY_KEY) {
                RValue_free(&map->entries[i].value);
            }
        }
        free(map->entries);
        map->entries = nullptr;
    }
    map->capacity = 0;
    map->mask = 0;
    map->count = 0;
}

RValue* IntRValueHashMap_getOrInsertUndefined(IntRValueHashMap* map, int32_t key) {
    requireMessage(key != INT_RVALUE_HASHMAP_EMPTY_KEY, "IntRValueHashMap_getOrInsertUndefined: key -1 collides with the empty-slot sentinel");

    // A key that is already there is returned without growing the map, so slot pointers stay good until a key is
    // added. An insert grows it first when it would pass a load factor of 0.75, so the probe finds an empty slot.
    RValue* present = IntRValueHashMap_findSlot(map, key);
    if (present != nullptr) return present;
    if (nextInsertGrows(map)) {
        uint32_t capacity = grownCapacity(map);
        growInto(map, safeMalloc(capacity * sizeof(IntRValueEntry)), capacity);
    }

    uint32_t idx = ((uint32_t) key * 0x9E3779B9u) & map->mask;
    while (true) {
        int32_t slotKey = map->entries[idx].key;
        if (slotKey == key) return &map->entries[idx].value;
        if (slotKey == INT_RVALUE_HASHMAP_EMPTY_KEY) {
            map->entries[idx].key = key;
            map->entries[idx].value = RValue_makeUndefined();
            map->count++;
            return &map->entries[idx].value;
        }
        idx = (idx + 1) & map->mask;
    }
}
