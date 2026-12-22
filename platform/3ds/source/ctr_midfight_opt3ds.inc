// The linker routes the external Options dispatch through these adapters.
// Paint using the selected values, then restore the running encounter before scanout.
CtrMenuAction __real_CtrOpt3ds_keys(CtrMenu*, u32);
void __real_CtrOpt3ds_compose(const CtrMenu*, uint16_t*);
bool CtrShopmove_below(void);
// uifix3 (the file's end): the Debug page with the FPS counter's row, else the 3DS Options keys and compose above.
// Called by their assembler names: no call-graph edge, so this section's function order stays as it was.
#ifdef __3DS__
CtrMenuAction mfDebugKeys(CtrMenu*, u32) __asm__("CtrOpt3ds_debugKeys");
void mfDebugCompose(const CtrMenu*, uint16_t*) __asm__("CtrOpt3ds_debugCompose");
#else
CtrMenuAction CtrOpt3ds_debugKeys(CtrMenu*, u32);
void CtrOpt3ds_debugCompose(const CtrMenu*, uint16_t*);
#define mfDebugKeys CtrOpt3ds_debugKeys
#define mfDebugCompose CtrOpt3ds_debugCompose
#endif

static MF_CODE void mfSwapMenu(CtrFightOptions* fight) {
    CtrMidfight_optionsView(fight, false);
    CtrMidfight_screenChoice(fight, false);
}

static MF_STYLUS_CODE int32_t mfStylusRowMode(void) {
    return CtrMidfight_defersStylus(&CtrMidfight_active) ? CtrBattletouch_mode() : 0;
}

uint32_t CtrSmooth_effectiveParts(void);
static MF_MENU_CODE unsigned mfRowValues(const CtrMenu* menu) {
    unsigned rows = CtrSmooth_effectiveParts() | CtrMidfight_fpsRows();
    if (menu->settings.smoothing == SMOOTHING_OFF) rows |= MF_SMOOTH_OFF;
    if (menu->settings.bottomMode == BOTTOM_MODE_CONSOLE) rows |= MF_LOG;
    if (o3Other(menu)) rows |= MF_DIALOGUE;
    if (CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL) rows |= MF_LAYOUT;
    return rows | ((unsigned)mfStylusRowMode() << 8);
}

// Read the logical screen before swapping in the draft. The renderer accounts
// for a physical screen it has borrowed for touch.
static inline __attribute__((always_inline)) void mfRefreshGameStar(CtrFightOptions* fight) {
    if (fight->deferGameScreen) {
        CtrFightOptions running;
        CtrMidfight_screenChoice(&running, true);
        if (running.game == fight->game) fight->pending &= ~MF_GAME;
        else fight->pending |= MF_GAME;
    }
}

MF_MENU_CODE CtrMenuAction __wrap_CtrOpt3ds_keys(CtrMenu* menu, u32 down) {
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase) return mfDebugKeys(menu, down);
    uint8_t before = fight->game;
    mfSwapMenu(fight);
    unsigned beforeRows = mfRowValues(menu);
    CtrMenuAction action = mfDebugKeys(menu, down);
    unsigned delta = action == MENU_ACTION_CHANGED ? beforeRows ^ mfRowValues(menu) : 0;
    mfSwapMenu(fight);
    // A screen move can change the legacy Dialogue label without a Dialogue edit.
    if (before != fight->game) delta &= ~MF_DIALOGUE;
    // Returning a choice to its previous value cancels the same bits.
    fight->pending ^= delta;
    if (before != fight->game) {
        mfRefreshGameStar(fight);
        fight->screenEdited = true;
        if (!fight->deferGameScreen && bt.runner) CtrMidfight_moveOriginal(bt.runner->renderer, fight->game);
    }
    // The keys ran with the selected Game screen in place, and its key path refreshes the physical-screen cache the
    // menu and FPS counter are placed by. Refresh it from the running screen, so nothing moves before the battle ends.
    CtrShopmove_below();
    return action;
}

static inline __attribute__((always_inline)) void mfMarkParent(uint16_t* fb, unsigned slot, unsigned cursor, unsigned changed) {
    if (changed) CtrMidfight_markRow(fb, o3Y[slot], cursor == o3Order[slot]);
}

static MF_PARENT_CODE void mfMarkParents(uint16_t* fb, unsigned pending, unsigned cursor) {
    // Positions in O3_ORDER. New has one extra row (Exact colours) before Debug. The FPS counter's page opens from
    // Debug (uifix3): its changes star the Debug row (a second mark of a row draws the same pixels).
    enum { GAME = 0, OPTIONS_3DS = 1, SMOOTHING = 3, DEBUG = O3_ROWS - 5, FPS = DEBUG };
    mfMarkParent(fb, GAME, cursor, pending & MF_GAME);
    mfMarkParent(fb, OPTIONS_3DS, cursor, pending & (MF_DIALOGUE | MF_LAYOUT | MF_STYLUS));
    mfMarkParent(fb, SMOOTHING, cursor, pending & (MF_PARTS | MF_SMOOTH_OFF));
    mfMarkParent(fb, FPS, cursor, pending & (MF_FPS_ON | MF_FPS_SCREEN | MF_FPS_SIZE));
    mfMarkParent(fb, DEBUG, cursor, pending & MF_LOG);
}

static MF_PARENT_CODE void mfPrepareMenu(CtrFightOptions* fight) {
    // Publish only a Game choice the player edited. A renderer move by itself
    // schedules nothing for the battle exit.
    if (fight->screenEdited) mfRefreshGameStar(fight);
    mfSwapMenu(fight);
}

BT_FG_CODE void __wrap_CtrOpt3ds_compose(const CtrMenu* menu, uint16_t* fb) {
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase) {
        mfDebugCompose(menu, fb);
        return;
    }
    mfPrepareMenu(fight);
    mfDebugCompose(menu, fb);
    const ObState* o = &CtrOptbattle_state;
    unsigned pending = fight->pending;
    if (pending) {
        if (o->page) {
            CtrMidfight_markSubpage(fb, pending);
        } else if (btm.onPage && o->cur[0] == O3_PARK) {
            unsigned selected = btm.pageRow;
            if (pending & MF_DIALOGUE) CtrMidfight_markRow(fb, o3PageY[O3_PAGE_DIALOGUE], selected == O3_PAGE_DIALOGUE);
            if (pending & MF_LAYOUT) CtrMidfight_markRow(fb, o3PageY[O3_PAGE_BATTLES], selected == O3_PAGE_BATTLES);
            if (pending & MF_STYLUS) CtrMidfight_markRow(fb, o3PageY[O3_PAGE_STYLUS], selected == O3_PAGE_STYLUS);
        } else {
            mfMarkParents(fb, pending, o->cur[0]);
        }
        mfPendingNote(fb);
    }
    mfSwapMenu(fight);
}
