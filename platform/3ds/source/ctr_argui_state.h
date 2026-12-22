#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifndef CTR_SCREENS_SETTINGS_ONLY
#include "audio_system.h"
#include "ctr_textures.h"
#endif

typedef struct {
    uint8_t cfg[3]; // [0] = fps_counter (0..2), [1] = fps_size (0..2), [2] = menu_hint_seen (0..1)
    bool menuIsOpen;
#ifndef CTR_SCREENS_SETTINGS_ONLY
    uint8_t sx;
    uint8_t sy;
    uint8_t adv;
    bool rgb565;
    char fpsBuf[3];
    uint8_t overlayFormat; // occupies existing padding before hintFrames
    uint16_t hintFrames;
    uint16_t fpsFrames;
    int16_t assetIds[5]; // [0] = sndMove, [1] = sndSelect, [2] = fntSmall, [3] = fntTheme, [4] = sprHeartSmall
    bool gameplayEntered;
    uint8_t idleHintScreen; // GFX_TOP/BOTTOM + 1, or zero before the idle hint paints
    uint32_t fpsVb; // retired FPS clock, reused for the last idle hint's framebuffer
    void* fb;
    CtrTextureCache* texCache;
    AudioSystem* audio;
#endif
} ArguiState;

extern ArguiState CtrArgui_state;

// fps_counter, fps_size and fps_screen (optmenu's), in that order: settings.ini's as the last load read them (file), the
// player's from the options menu (chosen), and which of the three the player set this run (edited: 1, 2 and 4). The
// menu's save writes a chosen value where the player set one and the file's elsewhere, never the live value: a load's
// --ini lines (at the boot, and again at a chapter's load) stay in their run (CtrArgui_saveEdits). Kept apart from
// ArguiState, whose size is a fixed layout.
typedef struct {
    uint8_t file[3];
    uint8_t chosen[3];
    uint8_t edited;
} ArguiSaved;

extern ArguiSaved CtrArgui_saved;
