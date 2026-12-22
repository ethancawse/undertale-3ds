/* names only: narrow speech admission. Existing policy, recorder and layout
 * retain ownership; no variable reads, mixed-sprite hook or game-state write.
 */
#ifdef ENABLE_WAD16
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "ctr_place.h"
#include "ctr_battlesplit.h"
#include "ctr_dialogue.h"
#include "renderer.h"
#include "stb_ds.h"
#include "log.h"
#include "vm.h"
#define UD_CODE UT_COLD_TEXT(undlg_speech) __attribute__((noinline,noclone,used,optimize("Os")))
#define UD_RO UT_COLD_RODATA(undlg_speech) __attribute__((used))
#define UD_BSS __attribute__((section(".bss_undlg_speech")))

static const char writerName[] UD_RO __attribute__((aligned(1))) = "OBJ_WRITER";
static const char borderName[] UD_RO = "obj_undynetrigger_boss";
static const char* const undlgNames[2] UD_RO = {writerName, borderName};
#include "ctr_undlg_version.inc"

static struct {
    const DataWin* data;
    CtrDialoguePolicy* policy;
    uint16_t writer, border;
} undlg UD_BSS;
#ifdef __arm__
_Static_assert(sizeof(undlg) == 12, "speech admission BSS ceiling");
#endif

extern void undOriginalInit(CtrDialoguePolicy*,const DataWin*) __asm__("__real_CtrDialogue_init");
extern void undOriginalFree(CtrDialoguePolicy*) __asm__("CtrDialogue_free");
extern bool undOriginalAllowed(const CtrDialoguePolicy*,Runner*) __asm__("__real_CtrDialogue_allowed");
extern int32_t undFindAll(const DataWin*,const char* const*,size_t,int32_t*,int32_t) __asm__("CtrUndlg_findAll");
extern bool undAnyExists(Runner*,const int32_t*,int32_t) __asm__("CtrUndlg_anyExists");
extern bool undOriginalBoxObject(const void*,int32_t) __asm__("CtrUndlg_baseBoxObject");
extern bool undOriginalBoxOpen(const void*) __asm__("CtrUndlg_baseBoxOpen");
extern const char* CtrUndlg_bootDigest(void);
extern const uint32_t Popbot_layout[7];

UD_CODE void CtrUndlg_init(CtrDialoguePolicy* policy,const DataWin* dw) {
    undlg.policy = NULL;
    undOriginalInit(policy,dw);
    int32_t ids[2];
    const char* digest = CtrUndlg_bootDigest();
    if (!dw || dw->objt.count > UINT16_MAX || !policy->redirect ||
        !digest || (strcmp(digest,roleDigest) && strcmp(digest,roleGogDigest)) ||
        undFindAll(dw,undlgNames,2,ids,2) != 2 || !policy->redirect[ids[0]]) return;
    if (!policy->redirect[ids[1]]) {
        policy->redirect[ids[1]] = 1;
        ++policy->redirectCount;
    }
    undlg.data = dw;
    undlg.writer = (uint16_t)ids[0];
    undlg.border = (uint16_t)ids[1];
    undlg.policy = policy;
}

UD_CODE void CtrUndlg_free(CtrDialoguePolicy* policy) {
    if (undlg.policy == policy) undlg.policy = NULL;
    undOriginalFree(policy);
}

UD_CODE static bool undActive(Runner* runner,uint16_t object) {
    Instance** list = runner->instancesByObject[object];
    for (ptrdiff_t i=0; i<arrlen(list); ++i)
        if (list[i]->objectIndex == object && list[i]->active && !list[i]->destroyed) return true;
    return false;
}

UD_CODE bool CtrUndlg_allowed(const CtrDialoguePolicy* policy,Runner* runner) {
    if (undOriginalAllowed(policy,runner)) return true;
    return policy == undlg.policy && runner->dataWin == undlg.data &&
        runner->instancesByObject &&
        !undAnyExists(runner,policy->blockObjects,policy->blockCount) &&
        undActive(runner,undlg.writer) && undActive(runner,undlg.border);
}

/* Preserve ordinary gate ancestry and lifetime. Only additional standalone
 * admission uses the active pair; a controller alone never opens a loan.
 */
UD_CODE bool CtrUndlg_boxOpen(const Renderer* r) {
    const CtrDialoguePolicy* p = (const void*)((const uint8_t*)r+Popbot_layout[0]);
    return undOriginalBoxOpen(r) || CtrUndlg_allowed(p,r->runner);
}

UD_CODE bool CtrUndlg_boxObject(const Renderer* r,int32_t object) {
    return undOriginalBoxObject(r,object) ||
        (undlg.policy && (const uint8_t*)r+Popbot_layout[0] == (const uint8_t*)undlg.policy &&
         r->runner->dataWin == undlg.data && object == undlg.writer);
}

#ifdef __3DS__
#include "ctr_layout.h"
#include "ctr_textures.h"

static const char phaseName[] UD_RO = "con";

// R134's direct writer is created by the controller (Other 11), not by a box.
// The three phases below create the next direct page when that writer is gone.
// Take the live id before Draw; at close only that id may prove retirement.
UD_CODE uint32_t CtrUndlg_continuingWriter(const CtrDialoguePolicy* policy, Runner* runner, uint32_t outgoing) {
    if (runner->currentRoomIndex != 134 || runner->pendingRoom != -1 ||
        policy != undlg.policy || runner->dataWin != undlg.data || !runner->instancesByObject ||
        undAnyExists(runner, policy->blockObjects, policy->blockCount) ||
        undAnyExists(runner, policy->gateObjects, policy->gateCount)) return 0;

    Instance* writer = outgoing ? RUNNER_INSTANCE_BY_ID(runner, outgoing) : NULL;
    if (outgoing && (!writer || !writer->destroyed)) return 0;
    Instance** list = runner->instancesByObject[undlg.writer];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        if (writer) return 0;
        writer = inst;
    }
    if (!writer || writer->objectIndex != undlg.writer || writer->roomIndex != runner->currentRoomIndex ||
        (!outgoing && !writer->visible)) return 0;

    VMContext* vm = runner->vmContext;
    if (vm->creatorVarID < 0) return 0;
    RValue creator = Instance_getSelfVar(writer, vm->creatorVarID);
    if (creator.type != RVALUE_REAL) return 0; // instance_create gives Creator exactly this type.
    list = runner->instancesByObject[undlg.border];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed || !inst->visible || inst->objectIndex != undlg.border ||
            inst->roomIndex != runner->currentRoomIndex || creator.real != (GMLReal) inst->instanceId) continue;
        ptrdiff_t index = shgeti(vm->varNameMap, phaseName);
        if (index < 0) return 0;
        RValue phase = Instance_getSelfVar(inst, vm->varNameMap[index].value);
        if (phase.type != RVALUE_REAL && phase.type != RVALUE_INT32 && phase.type != RVALUE_INT64) return 0;
        GMLReal con = RValue_toReal(phase);
        if (con == 11 || con == 12 || con == 13) return writer->instanceId;
    }
    return 0;
}

static inline __attribute__((section(".text_dlghome"))) uint32_t newsRoomVisit(const Renderer* renderer) {
    const CtrTextureCache* cache = (const void*)((const uint8_t*)renderer + Layout_renderer.textures);
    return cache->recordVisit;
}

#include "ctr_dlghome.inc"
#endif
#endif
