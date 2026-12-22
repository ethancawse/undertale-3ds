// Renderer-only route for the two boxes in the News Report word handoff.
#define NEWS_TEXT __attribute__((section(".text_dlghome")))
#define NEWS_CODE NEWS_TEXT __attribute__((noinline, noclone))
#define NEWS_RO __attribute__((section(".rodata_dlghome")))
enum {
    NEWS_ROOM = 166, NEWS_CONTROLLER = 1226, NEWS_BOX = 780,
    // The dialogue table has one gate. As with the popup policy's spare
    // blocker slots, these trailing words are renderer storage only.
    NEWS_EFFECT_ID = 1, NEWS_SILENT_ID, NEWS_VISIT,
    NEWS_ADMITTED = 1, NEWS_REPORTED = 2,
    NEWS_VISIT_FLAGS = NEWS_ADMITTED | NEWS_REPORTED,
};
_Static_assert(CTR_DIALOGUE_GATE_OBJECTS > NEWS_VISIT, "news route requires three spare gate entries");
#if defined(__3DS__)
// The release renderer's late branch tests the room before calling this unit.
_Static_assert(offsetof(Runner, currentRoomIndex) == 36 && NEWS_ROOM == 166,
               "update the News Report release room guard");
#endif
static const char newsPhase[] NEWS_RO = "con";
static const char newsBox[] NEWS_RO = "dg";
static const char newsWriter[] NEWS_RO = "writer";
static const char newsUnsupported[] NEWS_RO = "FALLBACK NEWS_DIALOGUE_ANCHOR: EXPECTED (unsupported digest %s)\n";
static const char newsMissing[] NEWS_RO = "FALLBACK NEWS_DIALOGUE_ANCHOR: UNEXPECTED (%s)\n";
static const char newsNoDigest[] NEWS_RO = "missing boot digest";
static const char newsIndices[] NEWS_RO = "invalid dialogue or controller indices";
static const char newsController[] NEWS_RO = "missing or ambiguous live controller";
static const char newsNoPhase[] NEWS_RO = "missing controller phase";
static const char newsNoBox[] NEWS_RO = "missing live box at handoff";
static inline NEWS_TEXT RValue newsMember(VMContext* vm, const Instance* instance, const char* name) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*)name);
    return slot >= 0 ? IntRValueHashMap_get(&instance->selfVars, vm->varNameMap[slot].value) : RValue_makeUndefined();
}

static inline NEWS_TEXT int32_t newsHandle(RValue value) {
    if (value.type == RVALUE_INT32) return value.int32;
    if (value.type == RVALUE_REAL && value.real >= 100000 && value.real < (GMLReal)INT32_MAX) {
        int32_t id = (int32_t)value.real;
        if (id == value.real) return id;
    }
    return 0;
}

static NEWS_CODE bool newsFallback(int32_t* gates, const char* format, const char* reason) {
    if (!(gates[NEWS_VISIT] & NEWS_REPORTED)) {
        gates[NEWS_VISIT] |= NEWS_REPORTED;
        logWarn(format, reason);
    }
    return false;
}

static NEWS_CODE bool newsKeepWithGame(CtrDialoguePolicy* policy, Runner* runner, const Instance* draw) {
    // The caller only records dialogue when the renderer has armed its Bottom dialogue route.
    int32_t* gates = policy->gateObjects;
    // Texture prefetch increments the visit counter on the room transition.
    // Keep admission and the warning bit across gaps between dialogue boxes.
    uint32_t visit = newsRoomVisit(runner->renderer) << 2;
    uint32_t state = (uint32_t)gates[NEWS_VISIT];
    if ((state & ~(uint32_t)NEWS_VISIT_FLAGS) != visit || (state & NEWS_VISIT_FLAGS) == 0) {
        gates[NEWS_EFFECT_ID] = gates[NEWS_SILENT_ID] = 0;
        gates[NEWS_VISIT] = (int32_t)visit;
        const char* digest = CtrUndlg_bootDigest();
        if (digest == nullptr) return newsFallback(gates, newsMissing, newsNoDigest);
        if (strcmp(digest, roleDigest) != 0 && strcmp(digest, roleGogDigest) != 0)
            return newsFallback(gates, newsUnsupported, digest);
        gates[NEWS_VISIT] |= NEWS_ADMITTED;
    } else if (!(state & NEWS_ADMITTED)) {
        return false;
    }
    if (policy->gateCount != 1 || gates[0] != NEWS_BOX || runner->instancesByObject == nullptr ||
        runner->dataWin->objt.count <= NEWS_CONTROLLER) return newsFallback(gates, newsMissing, newsIndices);

    Instance** controllers = runner->instancesByObject[NEWS_CONTROLLER];
    const Instance* controller = nullptr;
    for (ptrdiff_t i = 0; i < arrlen(controllers); ++i) {
        const Instance* candidate = controllers[i];
        if (candidate->objectIndex != NEWS_CONTROLLER || candidate->destroyed || !candidate->active) continue;
        if (controller != nullptr) return newsFallback(gates, newsMissing, newsController);
        controller = candidate;
    }
    if (controller == nullptr) return newsFallback(gates, newsMissing, newsController);

    RValue con = newsMember(runner->vmContext, controller, newsPhase);
    if (con.type != RVALUE_REAL && con.type != RVALUE_INT32)
        return newsFallback(gates, newsMissing, newsNoPhase);
    GMLReal phase = con.type == RVALUE_REAL ? con.real : con.int32;
    if (phase < (GMLReal)125.1) {
        gates[NEWS_EFFECT_ID] = gates[NEWS_SILENT_ID] = 0;
        return false;
    }

    // The validated Step stores each newly created box in dg before changing
    // con. Remember both IDs so a box's final Draw keeps its home even when
    // the controller has advanced and dg already names the next box.
    int slot = phase == (GMLReal)125.1 ? NEWS_EFFECT_ID : phase == 126 ? NEWS_SILENT_ID : 0;
    Instance** boxes = runner->instancesByObject[NEWS_BOX];
    if (slot != 0 && gates[slot] == 0) {
        int32_t id = newsHandle(newsMember(runner->vmContext, controller, newsBox));
        for (ptrdiff_t i = 0; id > 0 && i < arrlen(boxes); ++i) {
            const Instance* box = boxes[i];
            if (box->instanceId == (uint32_t)id && box->objectIndex == NEWS_BOX && box->active && !box->destroyed) {
                gates[slot] = id;
                break;
            }
        }
        if (gates[slot] == 0) {
            gates[slot] = -1;
            newsFallback(gates, newsMissing, newsNoBox);
        }
    }
    for (ptrdiff_t i = 0; i < arrlen(boxes); ++i) {
        const Instance* box = boxes[i];
        if (box->destroyed || !box->active || box->objectIndex != NEWS_BOX ||
            ((int32_t)box->instanceId != gates[NEWS_EFFECT_ID] &&
             (int32_t)box->instanceId != gates[NEWS_SILENT_ID])) continue;
        if (box == draw || newsHandle(newsMember(runner->vmContext, box, newsWriter)) == (int32_t)draw->instanceId)
            return true;
    }
    return false;
}

bool CtrDlghome_redirects(CtrDialoguePolicy*, Runner*, const Instance*);
NEWS_CODE bool CtrDlghome_redirects(CtrDialoguePolicy* policy, Runner* runner, const Instance* draw) {
    return CtrDialogue_redirects(policy, draw->objectIndex) &&
           (runner->currentRoomIndex != NEWS_ROOM || !newsKeepWithGame(policy, runner, draw));
}
#undef NEWS_CODE
#undef NEWS_TEXT
#undef NEWS_RO
