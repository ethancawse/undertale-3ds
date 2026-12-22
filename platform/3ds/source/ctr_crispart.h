// DTCA v1: counted frames; future approvals add records without a format change.
#ifndef CTR_CRISPART_H
#define CTR_CRISPART_H
#include <stdbool.h>
#include <stdint.h>

#define CA_MAGIC 0x41435444u
#define CA_VERSION 1u
#define CA_ATLAS_WIDTH 128u
#define CA_MAX_SIZE (1024u * 1024u)
#define CA_COMMAND 1u

typedef struct {
    uint32_t magic;
    uint16_t version, headerBytes;
    uint32_t fileBytes, count, dataBytes, gameId;
    uint64_t timestamp;
    uint8_t digest[32];
    char part[32];
} CaHeader;

typedef struct {
    char name[32];
    uint32_t frame, tpag;
    uint16_t sourceW, sourceH;
    int16_t originX, originY;
    uint16_t w, h, x, y;
    uint32_t offset, bytes, flags, reserved;
} CaFrame;

bool Crispart_check(const uint8_t* data, uint32_t size, const char* digest, const char* part,
                   uint32_t dataBytes, uint32_t gameId, uint64_t timestamp);
// UNDERTALE's fixed HUD approval, bound to the loaded sprite/frame metadata before admission or drawing.
#define CA_HUD_COUNT 34u // tools/analysis/crispart_pack.py EXPECTED_UT
struct DataWin;
bool Crispart_checkHud(const uint8_t* data, uint32_t size, const char* part, uint32_t dataBytes,
                       uint32_t gameId, uint64_t timestamp, const struct DataWin* dw);

// Exact, sparse TPAG membership shared by the fold and all Neon-X admission sites. Zero means ordinary art.
extern uint8_t* CtrSc_stArtMap;
extern uint32_t CtrSc_stArtMapCount;
static inline __attribute__((always_inline)) bool CtrSc_stArtHas(int32_t item) {
    return (uint32_t) item < CtrSc_stArtMapCount && CtrSc_stArtMap[item] != 0;
}
// Whether smalltext draws the sprite from the battle buttons' atlas (Smalltext_artDraw's test before its view's): a frame in the
// pack, the HUD key (crisp_ut_hud, keys bit CA_HUD_KEY) on, upright at scale 1. keys: smalltext's (CtrSc_stKeys).
#define CA_HUD_KEY 3u
static inline __attribute__((always_inline)) bool CtrSc_stArtActs(uint32_t keys, int32_t item, float xs, float ys, float ang) {
    return CtrSc_stArtHas(item) && (keys >> CA_HUD_KEY & 1u) != 0 && xs == 1.0f && ys == 1.0f && ang == 0.0f;
}
// Validated pack only; texels is a zeroed CA_ATLAS_WIDTH x padded-height RGBA8 GPU texture.
void Crispart_writeAtlas(uint32_t* texels, const uint8_t* data);
#endif
