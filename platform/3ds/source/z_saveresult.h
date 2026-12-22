#pragma once

#include "file_system.h"
#include "vm.h"

#define CTRPORT_SAVERESULT 1

// The WAD16 Draw and post-CALL positions; z_saveresult.c checks the live source.
enum {
    SAVE_RESULT_DRAW = 5367,
    SAVE_RESULT_SCRIPT = 64,
    SAVE_RESULT_SELECT = 0x212c,
    SAVE_RESULT_A = 0x2004,
    SAVE_RESULT_RETURN = 0x21d0,
    SAVE_RESULT_B = 0x2228,
    SAVE_RESULT_COLOR = 0x1a2c,
    SAVE_RESULT_TEXT = 0x1fac,
    SAVE_RESULT_YELLOW = 0x00ffff,
    SAVE_PAGE_SAVE = 0x1f28,   // the Choices' first label, then
    SAVE_PAGE_RETURN = 0x1f68, // the second (each a post-CALL position of its draw_text)
};

// The SAVE page (ctr_savepage.h) in the lift's scanout slot: floors is the page's key, with bit 31 set (the panels'
// floor masks use bits 0-5), its route, language and phase, and the Bottom pixel of view 0's origin (ox, oy), each
// offset by 512 in 10 bits. The map's two floats are that origin's room position less (ox, oy).
#define SAVE_PAGE_KEY 0x80000000u
#define SAVE_PAGE_OTHER 0x40000000u
#define SAVE_PAGE_JA 0x20000000u
#define SAVE_PAGE_RESULT 0x10000000u
#define SAVE_PAGE_OX(key) ((int) ((key) & 0x3ffu) - 512)
#define SAVE_PAGE_OY(key) ((int) ((key) >> 10 & 0x3ffu) - 512)
#define SAVE_PAGE_PLACE(ox, oy) ((uint32_t) ((ox) + 512) | (uint32_t) ((oy) + 512) << 10)

void CtrSaveresult_begin(VMContext* ctx, const CallFrame* root);
void CtrSaveresult_seal(VMContext* ctx, const CallFrame* root);
void CtrSaveresult_close(const VMContext* ctx);
void CtrSaveresult_forget(const struct Runner* runner);
void CtrSaveresult_write(VMContext* ctx, FileSystem* endpoint, const char* path, const char* text);
bool CtrSaveresult_neutral(VMContext* ctx);
bool CtrSaveresult_hideLabel(VMContext* ctx);
// The SAVE label this draw_text call is in the verified native Draw: 1 SAVE, 2 RETURN, 3 the Result; else 0.
int CtrSaveresult_label(const VMContext* ctx);
// ctr_renderer.c: a native close, room change or reset ends the SAVE page; this frame's labels stage nothing.
void CtrSavePage_close(void);
