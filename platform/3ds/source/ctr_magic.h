#ifndef CTRPORT_CTR_MAGIC_H
#define CTRPORT_CTR_MAGIC_H

#include "data_win.h"

typedef struct CtrMagicTable CtrMagicTable;

typedef enum {
    CTR_MAGIC_SPRITE,
    CTR_MAGIC_TEXT,
    CTR_MAGIC_RECTANGLE,
    CTR_MAGIC_PRIMITIVE,
    CTR_MAGIC_TILED,
    CTR_MAGIC_KIND_COUNT,
} CtrMagicKind;

extern const char CtrMagic_path[];

// The caller owns the table and releases it with free() before replacing dataWin.
CtrMagicTable* CtrMagic_load(const DataWin* dataWin, const char* path);

// The frame hook publishes availability for the Options menu. The active renderer owns the table.
void CtrMagic_setLoaded(bool loaded);
bool CtrMagic_isLoaded(void);

// A cheap rejection before the legacy renderer reads the battle-group variable.
bool CtrMagic_hasObject(const CtrMagicTable* table, int32_t object);

// A negative index means unavailable. An exact restriction matches the submitted sprite
// when available, or a frame of that sprite when the caller only has the texture page item.
bool CtrMagic_matches(const CtrMagicTable* table, int32_t room, int32_t group, int32_t object,
                       CtrMagicKind kind, int32_t sprite, int32_t item);

struct Renderer;
// Retained Split strip records carry the sampling answer (the tall state's records keep the tag).
enum { CTR_MAGIC_REPLAY_CRISP = 1 << 30 };
int32_t CtrMagic_tagReplayItem(struct Renderer* renderer, int32_t item);
bool CtrArrow_settled(const struct Renderer* renderer, int32_t item);

#endif
