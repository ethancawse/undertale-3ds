// DTMA v1, made by tools/layout/build_magic.py from the active retail data.
#include "ctr_magic.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef ENABLE_WAD16
#include "log.h"

#define MAGIC_CODE __attribute__((noinline, noipa, section(".text_magicrow")))
#define MAGIC_CONST __attribute__((section(".rodata_magicrow")))

enum {
    MAGIC_PACK_LIMIT = 65536,
    MAGIC_ANY = UINT16_MAX,
};

typedef struct {
    uint32_t tag, version, dataSize, gameId;
    uint64_t timestamp;
    uint32_t rooms, objects, sprites, count;
} MagicHeader;

typedef struct {
    uint16_t object, room, group, sprite, kind;
} MagicRow;

_Static_assert(sizeof(MagicHeader) == 40 && sizeof(MagicRow) == 10, "DTMA v1 record sizes");

struct CtrMagicTable {
    const DataWin* dataWin;
    uint16_t rowCount, objectCount;
    MagicRow rows[]; // Followed by the first row offset for each object and one end offset.
};

const char CtrMagic_path[] MAGIC_CONST = "romfs:/layout/undertale.dtma";
static const char magicReadMode[] MAGIC_CONST = "rb";
static const char magicRefused[] MAGIC_CONST = "Magic: sampling table refused (%s) - %s\n";
static const char magicMissing[] MAGIC_CONST = "missing";
static const char magicOtherData[] MAGIC_CONST = "other data.win";
static const char magicFormat[] MAGIC_CONST = "format";
static const char magicMemory[] MAGIC_CONST = "memory";

static inline uint16_t* magicOffsets(CtrMagicTable* table) {
    return (uint16_t*) (table->rows + table->rowCount);
}

static inline bool magicInOrder(const MagicRow* a, const MagicRow* b) {
    if (a->object != b->object) return a->object < b->object;
    if (a->room != b->room) return a->room < b->room;
    if (a->group != b->group) return a->group < b->group;
    if (a->sprite != b->sprite) return a->sprite < b->sprite;
    return a->kind < b->kind;
}

static MAGIC_CODE bool magicIndex(CtrMagicTable* table, const MagicHeader* header) {
    uint16_t* offsets = magicOffsets(table);
    uint32_t object = 0;
    for (uint32_t i = 0; i < table->rowCount; i++) {
        const MagicRow* row = &table->rows[i];
        if (row->object >= header->objects ||
            (row->room != MAGIC_ANY && row->room >= header->rooms) ||
            (row->room == MAGIC_ANY && row->group != MAGIC_ANY) ||
            row->kind >= CTR_MAGIC_KIND_COUNT ||
            (row->sprite != MAGIC_ANY &&
             (row->sprite >= header->sprites || (row->kind != CTR_MAGIC_SPRITE && row->kind != CTR_MAGIC_TILED))) ||
            (i && !magicInOrder(row - 1, row))) return false;
        while (object <= row->object) offsets[object++] = (uint16_t) i;
    }
    while (object <= header->objects) offsets[object++] = (uint16_t) table->rowCount;
    return true;
}

static MAGIC_CODE CtrMagicTable* magicRead(FILE* file, const DataWin* dataWin, const char** reason) {
    MagicHeader header;
    if (fread(&header, 1, sizeof(header), file) != sizeof(header) ||
        header.tag != 0x414d5444u || header.version != 1 ||
        !header.rooms || header.rooms > MAGIC_ANY || !header.objects || header.objects > MAGIC_ANY ||
        !header.sprites || header.sprites > MAGIC_ANY ||
        !header.count || header.count > (MAGIC_PACK_LIMIT - sizeof(header)) / sizeof(MagicRow)) return nullptr;
    if (header.dataSize != dataWin->fileSize || header.gameId != dataWin->gen8.gameID || header.timestamp != dataWin->gen8.timestamp) {
        *reason = magicOtherData;
        return nullptr;
    }
    if (header.rooms != dataWin->room.count || header.objects != dataWin->objt.count || header.sprites != dataWin->sprt.parsedCount)
        return nullptr;

    size_t rowBytes = header.count * sizeof(MagicRow);
    size_t indexBytes = (header.objects + 1u) * sizeof(uint16_t);
    CtrMagicTable* table = malloc(sizeof(*table) + rowBytes + indexBytes);
    if (table == nullptr) {
        *reason = magicMemory;
        return nullptr;
    }
    table->dataWin = dataWin;
    table->rowCount = (uint16_t) header.count;
    table->objectCount = (uint16_t) header.objects;
    uint8_t extra;
    if (fread(table->rows, 1, rowBytes, file) != rowBytes || fread(&extra, 1, 1, file) != 0 ||
        ferror(file) || !magicIndex(table, &header)) {
        free(table);
        return nullptr;
    }
    return table;
}

MAGIC_CODE CtrMagicTable* CtrMagic_load(const DataWin* dataWin, const char* path) {
    if (dataWin == nullptr) return nullptr;
    FILE* file = fopen(path, magicReadMode);
    CtrMagicTable* table = nullptr;
    const char* reason = magicMissing;
    if (file != nullptr) {
        reason = magicFormat;
        table = magicRead(file, dataWin, &reason);
        fclose(file);
    }
    if (table == nullptr) logWarn(magicRefused, reason, path);
    return table;
}

MAGIC_CODE bool CtrMagic_hasObject(const CtrMagicTable* table, int32_t object) {
    if (table == nullptr || (uint32_t) object >= table->objectCount) return false;
    const uint16_t* offsets = (const uint16_t*) (table->rows + table->rowCount);
    return offsets[object] != offsets[object + 1];
}

MAGIC_CODE bool CtrMagic_matches(const CtrMagicTable* table, int32_t room, int32_t group, int32_t object,
                                CtrMagicKind kind, int32_t sprite, int32_t item) {
    if (table == nullptr || (uint32_t) object >= table->objectCount) return false;
    const uint16_t* offsets = (const uint16_t*) (table->rows + table->rowCount);
    const MagicRow* end = table->rows + offsets[object + 1];
    for (const MagicRow* row = table->rows + offsets[object]; row != end; row++) {
        if (row->kind != kind || (row->room != MAGIC_ANY && row->room != room) ||
            (row->group != MAGIC_ANY && row->group != group)) continue;
        if (row->sprite == MAGIC_ANY || row->sprite == sprite) return true;
        if (sprite >= 0 || item < 0) continue;
        const Sprite* material = &table->dataWin->sprt.sprites[row->sprite];
        for (uint32_t i = 0; i < material->textureCount; i++) {
            if (material->tpagIndices[i] == item) return true;
        }
    }
    return false;
}
#endif
