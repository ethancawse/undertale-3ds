// The encounter lifecycle shared by the native integration and its host fixture.
#define MF_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_midfight")))
#define MF_ENTRY_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_touchorig")))

static __attribute__((noinline, noipa, optimize("Os"), section(".text_midopenrefusal")))
void mfOpenRefusal(bool dialogueBottom, CtrMenu* menu) {
    CtrFightOptions* fight = &CtrMidfight_active;
    // An open battle menu owns the editable choice. The renderer only tried the running placement.
    if (fight->phase && fight->menu == menu && (fight->pending & MF_DIALOGUE)
            && menu->settings.dialogueBottom != dialogueBottom) {
        fight->dialogue = menu->settings.dialogueBottom;
        return;
    }
    CtrMidfight_dialogueRefused(dialogueBottom, menu);
}

__attribute__((noinline, noipa, optimize("Os"), section(".text_midrefusal")))
void CtrMidfight_syncRefusal(bool dialogueBottom, CtrMenu* openMenu) {
    if (openMenu) {
        mfOpenRefusal(dialogueBottom, openMenu);
        return;
    }
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase || !fight->ready) return;
    // The renderer tried the running placement. A different pending choice is still due at exit.
    if (!(fight->pending & MF_DIALOGUE)) {
        fight->dialogue = dialogueBottom;
    } else if (fight->dialogue == dialogueBottom) {
        fight->pending &= ~MF_DIALOGUE;
    }
}

MF_PARENT_CODE void CtrMidfight_dialogueRefused(bool dialogueBottom, CtrMenu* menu) {
    menu->settings.dialogueBottom = dialogueBottom;
    CtrFightOptions* fight = &CtrMidfight_active;
    if (fight->phase && fight->menu == menu) {
        fight->dialogue = dialogueBottom;
        fight->pending &= ~MF_DIALOGUE;
    }
}

static MF_CODE void mfWriteDisplay(const CtrFightOptions* fight, CtrDisplaySettings* settings) {
    settings->bottomMode = fight->bottom;
    settings->smoothing = fight->smoothing;
    settings->dialogueBottom = fight->dialogue;
}


MF_CODE void CtrMidfight_open(CtrMenu* menu, PrintConsole* console, CtrDisplaySettings* display, CtrDisplayCaps caps) {
    CtrFightOptions* fight = &CtrMidfight_active;
    const CtrDisplaySettings* opening = display;
    fight->menu = menu; // also outside a phase: CtrMidfight_beginFrame holds the dodger's phase while it is open
    if (fight->phase) {
        fight->display = display;
        fight->atOpen = *display;
        if (!fight->ready) {
            CtrMidfight_optionsView(fight, true);
            CtrMidfight_screenChoice(fight, true);
            fight->bottom = display->bottomMode;
            fight->smoothing = display->smoothing;
            fight->dialogue = display->dialogueBottom;
            fight->ready = true;
        }
        mfWriteDisplay(fight, &fight->atOpen);
        opening = &fight->atOpen;
        fight->screenAtOpen = fight->game;
    }
    CtrMenu_open(menu, console, opening, caps);
}

MF_CODE CtrMenuAction CtrMidfight_update(CtrMenu* menu, u32 down) {
    CtrMenuAction action = CtrMenu_update(menu, down);
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase || action != MENU_ACTION_CHANGED) return action;
    CtrDisplaySettings* display = fight->display;
    fight->changed = true;
    fight->bottom = menu->settings.bottomMode;
    fight->smoothing = menu->settings.smoothing;
    fight->dialogue = menu->settings.dialogueBottom;
    display->controls = menu->settings.controls;
    display->exactColours = menu->settings.exactColours;
    // The editable page still owns the draft. Main only copies it wholesale outside a battle.
    return MENU_ACTION_NONE;
}

MF_CODE void CtrMidfight_save(const CtrDisplaySettings* before, const CtrDisplaySettings* active,
                              const char* path, CtrDisplayCaps caps) {
    CtrFightOptions* fight = &CtrMidfight_active;
    if (!fight->phase) {
        CtrBtnprompt_saveEdits(before, active, path, caps);
        return;
    }
    CtrMenu* menu = fight->menu;
    CtrMidfight_optionsView(fight, false);
    CtrMidfight_screenChoice(fight, false);
    CtrBtnprompt_saveEdits(&fight->atOpen, &menu->settings, path, caps);
    CtrMidfight_screenChoice(fight, false);
    CtrMidfight_optionsView(fight, false);
}

static MF_CODE uint8_t mfNextPhase(uint8_t previous, int32_t room) {
    // UNDERTALE 1.08's room table, verified for Steam and GOG. Asriel's
    // memory returns to the current fight; Omega carries through game_restart.
    enum { START = 0, OMEGA = 294, BATTLE = 306, STORY = 309, END_CHOICE = 319,
           EMPTY_BLACK = 323, ASRIEL_APPEARS = 330, ASRIEL_MEMORY = 332 };
    if (room == OMEGA) return MF_OMEGA;
    if (room == END_CHOICE) return MF_CHOICE;
    if (previous == MF_OMEGA && (room == EMPTY_BLACK || room == START)) return MF_OMEGA;
    if ((room >= BATTLE && room <= STORY) || room == ASRIEL_APPEARS ||
        (previous == MF_BATTLE && room == ASRIEL_MEMORY)) return MF_BATTLE;
    return MF_OUTSIDE;
}

#ifdef CTRPORT_SHOPCENTRE
#define MF_SHOP_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_shopcentre")))
static inline bool mfShopRoom(int32_t room) {
    return room >= 311 && room <= 315;
}

static MF_SHOP_CODE uint8_t mfShopPhase(uint8_t previous, int32_t room) {
    return mfShopRoom(room) ? MF_SHOP : mfNextPhase(previous, room);
}
#define MF_SCENE_NEXT mfShopPhase
#else
#define MF_SCENE_NEXT mfNextPhase
#endif

// Keep the shipped phase classifier and both frame-loop call sites in their release slots.
#define MF_DATE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_middate")))
static MF_DATE_CODE uint8_t mfScenePhase(uint8_t previous, int32_t room) {
    enum { CREDITS_DODGER = 284, PAPYRUS_DATE = 317, ALPHYS_DATE = 318 };
    if (room == PAPYRUS_DATE || room == ALPHYS_DATE) return MF_DATE;
    // ghostopt (the Special Thanks dodger and the Game screen setting): with the stylus on
    // the steered scene keeps the game on the touch screen, so a Game screen change there is pending until the scene
    // ends, as in every other steered scene (Omega, the fights, the date, the end choice), instead of a jump to Top and
    // a silent revert. With the stylus Off the dodger borrows no screen, so the change applies at once.
    if (room == CREDITS_DODGER && CtrBattletouch_modeNow() != CTR_BATTLETOUCH_OFF) return MF_SCENE;
    return MF_SCENE_NEXT(previous, room);
}

static MF_DATE_CODE bool mfDeferGameScreen(void) {
    return CtrMidfight_active.phase != MF_OUTSIDE;
}

// Keep the transition in its original slot. Its final prefetch sees the new phase.
static MF_PENDING_CODE void mfPrefetchRoom(Renderer* renderer) {
    if (!CtrMidfight_active.phase) CtrMidfight_active.pending = 0;
    CtrRenderer_prefetchRoom(renderer);
}


static MF_STYLUS_CODE __attribute__((no_reorder)) void mfStylusPrefetch(Renderer* renderer) {
    CtrFightOptions* fight = &CtrMidfight_active;
    // A direct transition into a steered room can end the stylus deferral
    // while the other Midfight settings are still deferred.
    bool apply = fight->phase == MF_OMEGA || fight->phase == MF_CHOICE;
#ifdef CTRPORT_SHOPCENTRE
    apply = apply || fight->phase == MF_SHOP;
#endif
    if (apply && (fight->pending & MF_STYLUS)) {
        CtrMidfight_finishStylus(fight->render.stylus);
        fight->pending &= ~MF_STYLUS;
    }
    mfPrefetchRoom(renderer);
}

static inline __attribute__((always_inline)) void mfUpdatePhase(uint8_t next) {
    CtrFightOptions* fight = &CtrMidfight_active;
    if (fight->phase && !next && fight->changed) {
        CtrDisplaySettings* display = fight->display;
        CtrFightOptions current = *fight;
        if (fight->screenEdited) {
            // Compare the logical choice, accounting for automatic screen moves.
            CtrMidfight_screenChoice(&current, true);
            if (current.game != fight->game) CtrMidfight_finishScreen(fight->game);
        }
        CtrMidfight_optionsView(&current, true);
        if (memcmp(&current.render, &fight->render, sizeof(fight->render))) {
            bool fpsChanged = (current.render.fpsScreen == 0) != (fight->render.fpsScreen == 0);
            CtrMidfight_optionsView(fight, false);
            if (fpsChanged) CtrFpsbox_optionChanged();
        }
        mfWriteDisplay(fight, display);
    }
    if (!next) {
        fight->changed = false;
        fight->ready = false;
        fight->deferGameScreen = false;
        fight->screenEdited = false;
    }
    fight->phase = next;
    fight->observedRoom = true;
}

// The one entry latch (MF_ENTRY), observed after every Step in every Battles and Stylus setting (cold/ctr_midfight.c's
// CtrMidfight_afterStep): a live starter holds the encounter's settings until RoomLoaded hands them to the battle.
// z_battlesplit.c's SOUL retarget asks it, so a flight aimed at Split's FIGHT always ends in Split.
static MF_ENTRY_CODE void mfObserveEntry(bool starter, bool encounterRoom) {
    CtrFightOptions* fight = &CtrMidfight_active;
    if (encounterRoom) return; // RoomLoaded hands the draft from the starter to the battle.
    if (starter && fight->phase == MF_OUTSIDE) {
        fight->phase = MF_ENTRY;
        fight->deferGameScreen = true;
    } else if (!starter && fight->phase == MF_ENTRY) {
        // A canceled starter can disappear without RoomLoaded ever running.
        mfUpdatePhase(MF_OUTSIDE);
        fight->pending = 0;
    }
}

static MF_ENTRY_CODE bool mfHoldGameOver(Renderer* renderer) {
    return CtrLayout_originalBottom(renderer) || mfRefusesDeath(renderer);
}

MF_CODE void CtrMidfight_roomLoaded(Renderer* renderer) {
    // The cast roll holds its settings as the dates do when it rolls in 3DS mode: a Battles or Game
    // screen change made while it rolls is pending until the room ends, so the roll keeps one place across both screens
    // for the whole visit. Only Split's roll is held, as the applied Battles mode stands at the room's entry: in
    // Original the room is outside, and its changes apply at once as before. mfScenePhase, which
    // Original's after-Step asks each frame, keeps it outside too, so Original claims no Bottom there.
    enum { GAME_OVER = 310, CAST_ROLL = 278 };
    CtrFightOptions* fight = &CtrMidfight_active;
    int32_t room = renderer->runner->currentRoomIndex;
    uint8_t next = room == CAST_ROLL && CtrBattlesplit_setting() != CTR_BATTLE_LAYOUT_ORIGINAL
        ? MF_DATE : mfScenePhase(fight->phase, room);
    // Hold the draft and the Bottom claim through the death presentation.
    if (room == GAME_OVER && fight->phase == MF_BATTLE && (fight->pending != 0 || mfHoldGameOver(renderer)))
        next = MF_BATTLE;
    mfUpdatePhase(next);
    mfStylusPrefetch(renderer);
}

static MF_ENTRY_CODE void mfBeginOriginalFrame(Renderer* renderer) {
    CtrLayout_beginOriginalPad(renderer);
    CtrRenderer_beginFrame(renderer);
}

MF_CODE void CtrMidfight_beginFrame(Renderer* renderer) {
    CtrFightOptions* fight = &CtrMidfight_active;
    mfBeginOriginalFrame(renderer);
    if (!fight->observedRoom && renderer->runner) {
        fight->phase = mfScenePhase(MF_OUTSIDE, renderer->runner->currentRoomIndex);
        fight->observedRoom = true;
    } else if (renderer->runner && (fight->menu == NULL || !fight->menu->open)
               && (fight->phase == MF_SCENE || fight->phase == MF_OUTSIDE)) {
        // The dodger's hold follows the stylus setting as it changes there: turned Off, what was pending applies.
        // An open menu keeps the phase it opened in until it closes (if the stylus is turned On mid-menu, the
        // phase's draft and display were never set up), as every other change made there waits for the close.
        uint8_t next = mfScenePhase(fight->phase, renderer->runner->currentRoomIndex);
        if ((next == MF_SCENE) != (fight->phase == MF_SCENE)) {
            mfUpdatePhase(next == MF_SCENE ? MF_SCENE : MF_OUTSIDE);
            if (!fight->phase) fight->pending = 0; // as a room change's prefetch clears it (mfPrefetchRoom)
        }
    }
    // The encounter owns its screen from entry, including Original battles with a borrowed touch screen.
    if (fight->phase && !fight->deferGameScreen) fight->deferGameScreen = mfDeferGameScreen();
}

MF_CODE void CtrMidfight_endSession(Renderer* renderer) {
    CtrRenderer_endFlickerProbe(renderer);
    memset(&CtrMidfight_active, 0, sizeof(CtrMidfight_active));
}

#if defined(CTRPORT_M0B) && defined(CTRPORT_DRAWPATH)
// The options hold is broader than a battle (dates, shops, end choice, credits, and game-over hand-back).
// Use the battle room classifier, with the live starter as the first phase of the same encounter.
MF_CODE uint8_t CtrMidfight_battleLightPhase(const Renderer* renderer) {
    const Runner* runner = renderer->runner;
    if (runner == nullptr) return MF_OUTSIDE;
    uint8_t previous = CtrMidfight_active.phase;
    uint8_t phase = mfNextPhase(previous, runner->currentRoomIndex);
    if (phase == MF_OMEGA) return MF_OMEGA;
    if (phase == MF_BATTLE || (phase == MF_OUTSIDE && previous == MF_ENTRY)) return MF_BATTLE;
    return MF_OUTSIDE;
}
#endif
