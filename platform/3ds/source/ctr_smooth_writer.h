#pragma once

#include "renderer.h"

/* A writer Draw has already resolved these positions and the font/colour. */
typedef struct {
    float x, y;
    uint8_t ascii;
} CtrSmoothWriterLetter;

#define CTR_SMOOTH_WRITER_LIMIT 64

bool CtrSmoothWriter_draw(Renderer* renderer, int32_t font, uint32_t colour, float sx, float sy,
                          const CtrSmoothWriterLetter* letters, int32_t count);
bool CtrSmoothWriter_declineMixedRun(Renderer* renderer);
bool CtrSmoothWriter_textEntry(Renderer* renderer, int32_t font, bool* hash);
bool CtrSmoothWriter_textGlyphs(const RendererVtable* table, int32_t font, bool color);
// UNDERTALE Old: the frame is the two cameras', where alone text is put off. Before the frame's first draw under them.
void CtrSmoothWriter_cameraFrame(const Renderer* renderer);
// UNDERTALE Old: glyphText's call at alpha 0, its layout put off until later Crisp text of the frame needs it.
bool CtrSmoothWriter_clearText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                               float lineSeparation);
bool CtrSmoothWriter_glyphText(Renderer* renderer, const char* text, float x, float y, float xscale, float yscale, float angleDeg,
                               uint32_t color, float alpha, float lineSeparation);

bool StateHash_writerEntry(const RendererVtable* table, const void* plain);
void StateHash_writerText(const Renderer* renderer, int32_t font, uint32_t colour, float xs, float ys,
                          const CtrSmoothWriterLetter* letters, int32_t count);
