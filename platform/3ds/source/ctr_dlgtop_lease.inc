// Layout ABI.
// Keep the owner calls here; do not inspect or duplicate layout's target state.
#ifdef ENABLE_WAD16
C3D_RenderTarget* CtrLayout_lendTop(Renderer*, int holder, bool light);
void CtrLayout_returnTop(Renderer*, int holder);
int CtrLayout_topHolder(void);
bool CtrLayout_canMoveUp(int32_t group); // T1's admission test; S4 never chooses a battle group.
enum { DLGTOP_FREE = 0, DLGTOP_FLIGHT = 1, DLGTOP_DIALOGUE = 2 };

#define DLGTOP_COLD __attribute__((section(".text.late.dlgtop4"), noinline, noclone, used, optimize("Os")))
#define DLGTOP_CONST __attribute__((section(".aacout.rodata.dlgtop4"), used))
#include "ctr_dlgtop_buffers.inc"
static const char dlgtopBattleName[] DLGTOP_CONST = "room_battle";
#ifdef CTRPORT_DLGFLASH_LOG
static const char dlgtopBusyLog[] DLGTOP_CONST = "dlgtop: top target busy; dialogue stays with the game\n";
#endif

enum { DLGTOP_NORMAL, DLGTOP_DENIED, DLGTOP_POPUP_ONLY };

// A loan descriptor, not an owned target. Keeping it outside CtrRenderer avoids
// growing/moving its frozen fields. No target, texture, frame copy or heap is
// allocated. The owner identity prevents a later renderer using an old loan.
static struct {
    CtrRenderer* owner;
    C3D_RenderTarget* target;
    const Room* room;
    bool battle, drawing;
    uint8_t admission; // Unlent refusal, ordinary loan, or loan made only for a list.
    uint8_t parked; // existing padding: 0=active, 1=black pending, 2=console rebound
} dlgtopLease __attribute__((section(".bss.dlgtop4")));

// Layout validates owner + target; light=-1 leaves the lighting claim alone.
bool CtrLayout_dialogueLease(Renderer*, C3D_RenderTarget*, int light);
_Static_assert(sizeof(dlgtopLease) == ((3 * sizeof(void*) + 3 + sizeof(void*) - 1) /
               sizeof(void*)) * sizeof(void*), "deferred return must use existing padding");

static inline __attribute__((always_inline)) void dlgtopForget(void) {
    dlgtopLease.target = nullptr;
    dlgtopLease.admission = DLGTOP_NORMAL;
}

DLGTOP_CODE static int dlgtopHolder(void) { return CtrLayout_topHolder(); }

DLGTOP_COLD static void dlgtopReturn(void) {
    if (dlgtopLease.target != nullptr && dlgtopHolder() == DLGTOP_DIALOGUE) {
        CtrLayout_returnTop((Renderer*) dlgtopLease.owner, DLGTOP_DIALOGUE);
        dlgtopRetireBuffers();
    }
    dlgtopLease.target = nullptr;
}

// A validated parked loan temporarily returned for R331. Every ordinary drain, even with no target, cancels it.
static bool dlgtopSuspended __attribute__((section(".bss.dlgtop4")));

// Keep the original cold body and its neighbours fixed. Boundary callers
// retarget to the validating continuation appended in the late reserve.
static void dlgtopDrain(void);
#define dlgtopReturn dlgtopDrain

DLGTOP_CODE static bool dlgtopWants(const CtrRenderer* r) {
    return !dlgtopLease.battle && CtrScreens_gameBelow() && CtrLayout_otherText() &&
           CtrLayout_targetsHeld() && !r->bottomYielded;
}

// Logical existence, including a box created before its first replay. Never
// invokes popup-anchor collection or changes a game variable/reference count.
DLGTOP_CODE static bool dlgtopBoxOpen(const CtrRenderer* r) {
    Runner* runner = r->base.runner;
    if (runner == nullptr || runner->instancesByObject == nullptr) return false;
    for (int32_t i = 0; i < r->dlg.policy.gateCount; ++i) {
        Instance** list = runner->instancesByObject[r->dlg.policy.gateObjects[i]];
        for (ptrdiff_t j = 0; j < arrlen(list); ++j)
            if (!list[j]->destroyed) return true;
    }
    return false;
}

DLGTOP_CODE bool CtrDlgtop_topBusy(Renderer* renderer) {
    if (dlgtopHolder() == DLGTOP_DIALOGUE) return true;
    CtrRenderer* r = (CtrRenderer*) renderer;
    return r != nullptr && dlgtopWants(r) && dlgtopBoxOpen(r);
}

// Only a room change needs the name comparison; keep it out of the steady
// frame path and ordinary late code out of the recorder/replay hot path.
DLGTOP_COLD static void dlgtopRoom(CtrRenderer* r, const Room* room) {
    dlgtopLease.room = room;
    bool battle = room != nullptr && room->name != nullptr && !strcmp(room->name, dlgtopBattleName);
    dlgtopLease.battle = battle && (dlgtopLease.battle ||
                                  (CtrScreens_gameBelow() && CtrLayout_otherText()));
    (void)r;
}

static void dlgtopClose(void);
static void dlgtopCloseBlack(void);
// Called before battlesplit/Step. Room/renderer/settings boundaries drain;
// an ordinary close keeps DIALOGUE's target until one of those boundaries.
DLGTOP_CODE static void dlgtopPrepare(CtrRenderer* r) {
    if (dlgtopLease.owner != r) {
        dlgtopReturn();
        dlgtopLease.owner = r;
        dlgtopLease.room = nullptr;
        dlgtopLease.battle = false;
    }
    if (dlgtopLease.target != nullptr && dlgtopHolder() != DLGTOP_DIALOGUE) dlgtopForget();
    Runner* runner = r->base.runner;
    const Room* room = runner != nullptr ? runner->currentRoom : nullptr;
    if (dlgtopLease.room != room) {
        // A loan belongs to this room's box, even if destruction of the old
        // instance list is deferred until after the next room's first Step.
        dlgtopReturn();
        dlgtopRoom(r, room);
    }
    dlgtopLease.drawing = false;
    if (dlgtopLease.target != nullptr && (!dlgtopWants(r) || !dlgtopBoxOpen(r))) dlgtopCloseBlack();
}

DLGTOP_CODE static void dlgtopTake(CtrRenderer* r) {
    if (dlgtopLease.owner != r || !dlgtopWants(r) || dlgtopLease.target != nullptr || dlgtopLease.drawing) return;
    bool popupOnly = !dlgtopBoxOpen(r);
    bool CtrPopbot2_listOpen(const Renderer*);
    if (popupOnly && !CtrPopbot2_listOpen((Renderer*) r)) return;
    if (dlgtopHolder() == DLGTOP_FREE)
        dlgtopLease.target = CtrLayout_lendTop((Renderer*) r, DLGTOP_DIALOGUE, true);
#ifdef CTRPORT_DLGFLASH_LOG
    if (dlgtopLease.target == nullptr && dlgtopLease.admission != DLGTOP_DENIED) logInfo(dlgtopBusyLog);
#endif
    dlgtopLease.admission = dlgtopLease.target == nullptr ? DLGTOP_DENIED : popupOnly ? DLGTOP_POPUP_ONLY : DLGTOP_NORMAL;
}

// An invalidated loan is never dereferenced. A move/owner change belongs to
// layout; it can revoke the descriptor before this renderer is called again.
DLGTOP_CODE static C3D_RenderTarget* dlgtopBorrowed(CtrRenderer* r) {
    return dlgtopLease.owner == r && dlgtopWants(r) && dlgtopHolder() == DLGTOP_DIALOGUE ?
           dlgtopLease.target : nullptr;
}

#include "ctr_dlgtop_retire.inc"
#include "ctr_dlgtop_wake.inc"
#define dlgtopClose dlgtopCloseValidated
#include "ctr_dlgtop_closeblack.inc"
#undef dlgtopClose
// Retain the original query; uses below and in replay also validate layout.
#define dlgtopBorrowed dlgtopRecord
#define CtrLayout_chain18 CtrDlgtop_idleGate

void CtrLayout_chain18(Renderer*);
DLGTOP_CODE void CtrDlgtop_frame(Renderer* renderer) {
    dlgtopPrepare((CtrRenderer*) renderer);
    CtrLayout_chain18(renderer);
}
#undef CtrLayout_chain18

DLGTOP_CODE void CtrDlgtop_yield(Renderer* renderer, bool yield) {
    if (yield && dlgtopLease.owner == (CtrRenderer*) renderer) dlgtopReturn();
}

// ctrDestroy's existing video-release call precedes deletion of the held
// screen targets. Never retain a descriptor into a dead renderer or target.
DLGTOP_COLD void CtrDlgtop_destroy(Renderer* renderer) {
    if (dlgtopLease.owner == (CtrRenderer*) renderer) {
        dlgtopReturn();
        dlgtopLease.owner = nullptr;
        dlgtopLease.room = nullptr;
        dlgtopLease.battle = dlgtopLease.drawing = false;
    }
    CtrRenderer_releaseVideo(renderer);
}

// The existing ctrBeginFrame viewport call is before dlgDrawsBegin and every
// Draw. Step-created boxes can borrow here. Draw registration records a new
// box; presentation must suspend the native frame before requesting its loan.
DLGTOP_CODE void CtrDlgtop_viewport(CtrRenderer* r, int32_t x, int32_t y, int32_t w, int32_t h, bool scissor) {
    void originalViewport(CtrRenderer*, int32_t, int32_t, int32_t, int32_t, bool) __asm__("setViewport");
    originalViewport(r, x, y, w, h, scissor);
    dlgtopTake(r);
    if (dlgtopLease.owner == r) {
        dlgtopLease.drawing = true;
        // T1 owns the other screen: draw with the game, never delay Step.
        if (dlgtopWants(r) && dlgtopBorrowed(r) == nullptr) r->dlg.armed = false;
    }
}

// R331's closed box lends its Top to the break. Remember permission to restore only if we returned this owner's
// actual target; a busy query alone is not proof of a loan. The caller has already checked the shared box predicate.
DLGTOP_COLD bool CtrDlgtop_suspend(Renderer* renderer) {
    if (dlgtopLease.owner != (CtrRenderer*) renderer || dlgtopLease.target == nullptr ||
        !CtrLayout_dialogueLease(renderer, dlgtopLease.target, -1)) return false;
    dlgtopReturn();
    dlgtopSuspended = true;
    return true;
}

// Complete or cancel the temporary return once. Options, room change, yield and destroy use the ordinary drain:
// after any of them a closed box has no loan to restore, even if the player resumes with identical settings.
DLGTOP_COLD void CtrDlgtop_finishMove(Renderer* renderer, bool restore) {
    CtrRenderer* r = (CtrRenderer*) renderer;
    if (dlgtopLease.owner != r || !dlgtopSuspended) return;
    dlgtopSuspended = false;
    if (restore && !dlgtopLease.drawing && dlgtopLease.target == nullptr && dlgtopWants(r) && dlgtopHolder() == DLGTOP_FREE)
        dlgtopLease.target = CtrLayout_lendTop(renderer, DLGTOP_DIALOGUE, true);
}
// First popup-policy ask, or pure registration when an actual dialogue box
// arrives during Draw. Real dialogue takes over the loan without a blank.
DLGTOP_CODE bool CtrDlgtop_popupOnly(const Renderer* renderer, bool dialogue) {
    if ((const Renderer*) dlgtopLease.owner != renderer || dlgtopLease.admission != DLGTOP_POPUP_ONLY ||
        !dlgtopWants(dlgtopLease.owner)) return false;
    if (!dialogue) return true;
    dlgtopLease.admission = DLGTOP_NORMAL;
    return false;
}

#undef DLGTOP_COLD
#undef DLGTOP_CONST
#endif // ENABLE_WAD16
