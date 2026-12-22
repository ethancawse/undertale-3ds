// Private capture ABI: offsets are derived in the renderer, never hard-coded.
#ifndef CTRPORT_SHOTEPOCH_CAPTURE_H
#define CTRPORT_SHOTEPOCH_CAPTURE_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    uint16_t runner, directory, suffix, top, right, bottom, stereo, yielded, notice, dirty;
    uint32_t rgb8Flags, rgb565Flags;
} CtrShotepochAccess;
typedef struct {
    uint8_t* (*bmp)(int32_t, int32_t, uint32_t*, uint32_t*);
    bool (*write)(const char*, const uint8_t*, uint32_t);
} CtrShotepochIO;
extern const CtrShotepochAccess CtrShotepoch_access;
extern const CtrShotepochIO CtrShotepoch_io;
bool CtrShotepoch_screens(void* renderer);
// The Bottom's picture for a capture, the release capture's own rule (ctr_renderer.c): the Bottom's render target when
// it owns the last frame's Bottom picture, else NULL with why (one word).
struct C3D_RenderTarget_tag* CtrRenderer_shotBottom(void* renderer, const char** why);
// Record at saveScreenshot's entry for a screens capture; settle at the frame start's one setup call.
void CtrShotepoch_record(void* renderer, bool playerNotice);
bool CtrShotepoch_settle(void* renderer);
#endif
