static bool madDummyFinaleEnter(Runner* runner, CtrPlayMadDummy* dummy, const CtrFlightPlan* plan) {
    dummy->knife = dummy->tear = -1;
    for (uint32_t i = 0; i < plan->birthCount; ++i) {
        const CtrFlightBirth* birth = &plan->births[i];
        if (birth->creator != dummy->boss || birth->object == dummy->cottonSpawner) continue;
        // Besides the launcher, the boss inherits the knife's launch and translates the falling tear.
        int32_t* projectile = birth->inherit ? &dummy->knife : &dummy->tear;
        if (*projectile >= 0) {
            declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, "ambiguous G45 finale projectile births");
            return false;
        }
        *projectile = birth->object;
    }
    if (dummy->knife < 0 || dummy->tear < 0) {
        declineFlightWhat(runner, CTR_FLIGHT_DATA_ABSENT, "the G45 knife or falling tear birth");
        return false;
    }
    // The pinned box-lift probe keeps its last sample, defaulting to 40 rows.
    dummy->finaleLift = 40 * plan->roomPerRow;
    return true;
}

static void madDummyUpdateFinaleLift(Runner* runner, CtrPlayBattle* battle) {
    MadDummyView view;
    if (madDummyView(runner, battle, &view)) battle->dummy.finaleLift = view.gap.bottom;
}

static void madDummyKnifeSpawn(Runner* runner, CtrPlayBattle* battle, const Instance* boss, GMLReal* y) {
    madDummyUpdateFinaleLift(runner, battle);
    const float scale = battle->flight.fight->flight->roomPerRow;
    const float bossRows = 94 - floorf(boss->ystart / scale);
    const float streamRows = 240 + battle->flight.hinge - battle->dummy.finaleLift / scale;
    // Invert the stream's Top map so the native launch stays in the same place relative to the drawn boss.
    // The native knife Create and Step still aim from the resulting position and move at their own speed.
    *y += (bossRows - streamRows) * scale;
}

static void madDummyFinaleStep(Runner* runner, CtrPlayBattle* battle) {
    if (runner->pendingRoom >= 0) return;
    Instance* knife = madDummyOnly(runner, battle->dummy.knife);
    if (knife && knife->speed > 0) knife->imageAngle = knife->direction;
}

// This room's fixed 640x480 view has y=0. The Bottom's arena lifts the whole view by the box lift. Read the
// borders once after motion: their native normal Step sets their positions, and their side borders' End Step
// only reads them. Refresh even before the knife is born, so a missing border keeps the last lift.
int32_t CtrPlay_knifeExit(Runner* runner, float* bottom) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle || !battle->dummy.selected) return -1;
    madDummyUpdateFinaleLift(runner, battle);
    *bottom = (float)runner->currentRoom->height + battle->dummy.finaleLift;
    return battle->dummy.knife;
}

// The trimmed quad drawn by the knife's default Draw, not its small collision mask. Only its trailing y is needed:
// choose the corner minimizing the y row of the same transform the renderer uses (signed scales included).
bool CtrPlay_knifeBelow(Runner* runner, const Instance* knife, float bottom, bool nativeBelow) {
    DataWin* data = runner->dataWin;
    int32_t tpag = Renderer_resolveTPAGIndex(data, knife->spriteIndex, (int32_t)knife->imageIndex);
    if (tpag < 0) return nativeBelow;
    const TexturePageItem* item = &data->tpag.items[tpag];
    const Sprite* sprite = &data->sprt.sprites[knife->spriteIndex];
    const float a = -(float)knife->imageAngle * ((float)M_PI / 180.0f);
    const float mx = sinf(a) * (float)knife->imageXscale;
    const float my = cosf(a) * (float)knife->imageYscale;
    const float x = (float)item->targetX - (float)sprite->originX;
    const float y = (float)item->targetY - (float)sprite->originY;
    return mx * (mx < 0.0f ? x + item->targetWidth : x) +
           my * (my < 0.0f ? y + item->targetHeight : y) + (float)knife->y >= bottom;
}

// Arm only after G45 admission. Native lifetime and alpha are unchanged; the
// camera slot submits the signed opacity at the original sprite call site.
bool CtrFieldTear_camfight(Renderer* renderer) {
    const CtrPlayBattle* battle = (const CtrPlayBattle*)CtrPlay_flight(renderer->runner);
    return battle && battle->dummy.selected;
}

bool CtrFieldTear_camclaim(Renderer* renderer, const Instance* owner, int32_t tpag,
                           float xs, float ys, float ang, float alpha) {
    if (!(alpha < 1.0f) || !owner || !owner->active || owner->destroyed) return false;
    const CtrPlayBattle* battle = (const CtrPlayBattle*)CtrPlay_flight(renderer->runner);
    if (!battle || !battle->dummy.selected || owner->objectIndex != battle->dummy.tear ||
        !owner->visible || alpha != (float)owner->imageAlpha || xs != (float)owner->imageXscale ||
        ys != (float)owner->imageYscale || ang != (float)owner->imageAngle ||
        tpag != Renderer_resolveTPAGIndex(renderer->dataWin, owner->spriteIndex, (int32_t)owner->imageIndex)) return false;
    // Admission can ask ahead, even for an owner other than the ambient Draw.
    // The ordinary hash lookup writes the table's scratch index; this one does not.
    CtrPlayTracked* objects = battle->objects;
    ptrdiff_t at;
    return objects && hmgeti_ts(objects, owner->instanceId, at) >= 0;
}
