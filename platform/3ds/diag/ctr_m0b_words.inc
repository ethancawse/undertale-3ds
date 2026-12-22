// Visual-only Book rows: insert before the native master at depth -14, after the native words at -13.
#include "ctr_omegawords.h"
// The enclosing adapter has already restored ordinary logging. Keep the release code at its registered line.
#ifdef CTRPORT_M0B_T1
#define logInfo(...) CTR_T1_LOG(CTR_T1_INFO, __VA_ARGS__)
#endif
#define OW_CODE __attribute__((noinline, optimize("Os"), section(".text_m0b")))
static struct {
    OmegaWords clock;
    const Runner* runner;          // the runner the witnessed master belongs to
    const DataWin* dw;             // the data the object index below is of
    int32_t object, con, type, font;
    const Instance* master;        // the master whose native Create was witnessed (its id is clock.instance)
    uint32_t saidInstance;         // the refusal said for this master id (once per master, not per frame)
    bool unbound;                  // the witnessed master's localization was not found: refused, never guessed
    const char* pool[2][OW_POOL];
    float scale[2][OW_POOL];
} m0bWords;

static OW_CODE RValue m0bWordsSlot(VMContext* vm, const Instance* inst, const char* name) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    return slot < 0 ? RValue_makeUndefined() : IntRValueHashMap_get(&inst->selfVars, vm->varNameMap[slot].value);
}
static OW_CODE int32_t m0bWordsVar(VMContext* vm, const char* name) {
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    return slot < 0 ? -1 : vm->varNameMap[slot].value;
}
static OW_CODE DsMapEntry* m0bWordsMap(VMContext* vm, const char* name) {
    RValue value = m0bWordsSlot(vm, vm->globalScopeInstance, name);
    int32_t id = value.type == RVALUE_UNDEFINED ? -1 : RValue_toInt32(value);
    return id >= 0 && (size_t) id < arrlenu(vm->runner->dsMapPool) ? vm->runner->dsMapPool[id] : nullptr;
}
static OW_CODE const char* m0bWordsLookup(DsMapEntry* map, const char* key) {
    if (map == nullptr) return nullptr;
    ptrdiff_t slot = shgeti(map, (char*) key);
    return slot >= 0 && map[slot].value.type == RVALUE_STRING ? map[slot].value.string : nullptr;
}

// The game's English localization map and optional Japanese override, not copied
// game text. Both retail editions' 30 entries in each language are nonempty
// single lines without substitutions or GML text markup. Use the native
// single-line width rule and the Book word's selected font.
static OW_CODE bool m0bWordsPool(const Runner* runner) {
    VMContext* vm = runner->vmContext;
    RValue lang = m0bWordsSlot(vm, vm->globalScopeInstance, "language");
    bool ja = lang.type == RVALUE_STRING && lang.string != nullptr && strcmp(lang.string, "ja") == 0;
    DsMapEntry* en = m0bWordsMap(vm, "text_data_en");
    DsMapEntry* local = ja ? m0bWordsMap(vm, "text_data_ja") : nullptr;
    m0bWords.font = ja ? 14 : 2;
    if ((uint32_t) m0bWords.font >= runner->dataWin->font.count) return false;
    Font* font = &runner->dataWin->font.fonts[m0bWords.font];
    for (unsigned green = 0; green < 2; ++green) {
        for (unsigned i = 0; i < OW_POOL; ++i) {
            char key[40];
            snprintf(key, sizeof(key), "obj_6book_wordbullet_%s_%u", green ? "good" : "bad", i);
            const char* text = m0bWordsLookup(local, key);
            if (text == nullptr) text = m0bWordsLookup(en, key);
            if (text == nullptr || *text == '\0') return false;
            float width = TextUtils_measureLineWidth(font, text, (int32_t) strlen(text)) * font->scaleX;
            if (!(width > 0.0f)) return false;
            m0bWords.pool[green][i] = text;
            m0bWords.scale[green][i] = 100.0f / width;
        }
    }
    return true;
}

static OW_CODE const Instance* m0bWordsMaster(const Runner* runner) {
    if (m0bWords.object <= 0 || runner->dataWin != m0bWords.dw || runner->instancesByExactObject == nullptr) return nullptr;
    Instance** list = runner->instancesByExactObject[m0bWords.object - 1];
    if (arrlen(list) != 1) return nullptr;
    const Instance* inst = list[0];
    return inst->active && inst->visible && !inst->destroyed ? inst : nullptr;
}

static OW_CODE void m0bWordsDrop(void) {
    m0bWords.master = nullptr;
    m0bWords.clock.instance = 0;
    m0bWordsActive = false;
}

// Whether the witnessed master is still the runner's own: found by address in its object's list before it is read,
// so a destroyed and freed master is never dereferenced. Drawable or not, it keeps its clock.
static OW_CODE bool m0bWordsLive(const Runner* runner) {
    if (m0bWords.master == nullptr || runner->dataWin != m0bWords.dw || runner->instancesByExactObject == nullptr) return false;
    Instance** list = runner->instancesByExactObject[m0bWords.object - 1];
    for (ptrdiff_t i = 0; i < arrlen(list); i++) {
        if (list[i] == m0bWords.master) return !list[i]->destroyed && list[i]->instanceId == m0bWords.clock.instance;
    }
    return false;
}

// A Book master's native Create, witnessed right after it (COMPOSE_INSTANCE_MADE through CtrM0b_hgCreated). Every
// witnessed Create is a new master: identity, refusal latch and borrowed text pointers start again, even when the
// runner, address or id are reused. Its Create ran in this Step (frame count F before the Step's end), so its first
// Draw is at F + 1 and its first row 20 Steps on. The age is never read back from a recurring row timer.
static OW_CODE void m0bWordsBorn(Runner* runner, Instance* inst) {
    m0bWordsDrop();
    m0bWords.saidInstance = 0;
    m0bWords.unbound = false;
    if (runner->currentRoomIndex != 294 || inst->destroyed) return;
    m0bWords.runner = runner;
    m0bWords.master = inst;
    m0bWords.con = m0bWordsVar(runner->vmContext, "con");
    m0bWords.type = m0bWordsVar(runner->vmContext, "type");
    m0bWords.unbound = m0bWords.con < 0 || m0bWords.type < 0 || !m0bWordsPool(runner);
    owEnter(&m0bWords.clock, inst->instanceId, (uint32_t) runner->frameCount + 1u);
    m0bWordsActive = true;
}

// Every Create: one compare unless the instance is the Book master (the object is found once per data).
static inline void m0bWordsCreated(Runner* runner, Instance* inst) {
    if (__builtin_expect(runner->dataWin != m0bWords.dw, 0)) {
        m0bWordsDrop();
        m0bWords.dw = runner->dataWin;
        m0bWords.object = m0bOmegaFxObject(runner->dataWin, "obj_6book_master");
    }
    if (__builtin_expect(inst->objectIndex + 1 == m0bWords.object, 0)) m0bWordsBorn(runner, inst);
}

// The native logical clock, not a draw counter: once per unheld executed Step (M0B_WORDS_STEP, after the held
// return), whether or not the master is drawable. By depth order the master turns the native words green only after
// their text in that frame's Draw: its finished conversion phase is green from the following tick, and the phase
// before it is still white. Its shake marker is the event before help.
static OW_CODE void m0bWordsStep(Runner* runner) {
    if (runner != m0bWords.runner || runner->currentRoomIndex != 294 || !m0bWordsLive(runner)) {
        m0bWordsDrop();
        return;
    }
    if (m0bWords.unbound) return;
    const Instance* inst = m0bWords.master;
    RValue con = IntRValueHashMap_get(&inst->selfVars, m0bWords.con);
    RValue type = IntRValueHashMap_get(&inst->selfVars, m0bWords.type);
    bool green = RValue_toReal(con) == 3.0;
    bool helping = RValue_toReal(type) == 1.0;
    owTick(&m0bWords.clock, (uint32_t) runner->frameCount + 1u, helping, green);
}

// The synthetic call has no native object/site. Read the frame's default view
// piece without resolving or committing a game draw. Keep its *physical*
// Bottom clip; even a glyph crossing the hinge is drawn only under that clip.
static OW_CODE bool m0bWordsPiece(const ComposeFrame* frame, CtrPlacePiece* out, ComposeReadPlan* reader) {
    const ComposeSite site = {.object = COMPOSE_NO_OBJECT, .call = COMPOSE_CALL_TEXT, .asset = -1};
    uint32_t flags;
    uint32_t place = Compose_specPlace(frame, &site, nullptr, &flags);
    if (!(flags & COMPOSE_PLACE_DEFAULT) || place >= frame->placementCount || frame->observerCount != 1 ||
        frame->held || frame->status != COMPOSE_FRAME_OK) return false;
    const ComposeRect pc = {0, 0, 320, 240};
    if (!Compose_readMapped(frame, 0, &pc, reader) || reader->status != COMPOSE_READ_SINGLE ||
        reader->panel != COMPOSE_PANEL_TOP) return false;
    const ComposePlacement* p = &frame->placements[place];
    if (p->count != 2 || p->first + p->count > frame->pieceCount) return false;
    const ComposePiece* bottom = nullptr;
    for (unsigned k = 0; k < p->count; ++k) {
        const ComposePiece* c = &frame->pieces[p->first + k];
        if (c->op != COMPOSE_OP_TRANSLATE || c->alpha != 255 ||
            (c->flags & (COMPOSE_PIECE_REPEAT | COMPOSE_PIECE_SEAM_MIRROR | COMPOSE_PIECE_GATED))) return false;
        if (c->panel == COMPOSE_PANEL_BOTTOM) {
            if (bottom != nullptr) return false;
            bottom = c;
        } else if (c->panel != COMPOSE_PANEL_TOP) return false;
    }
    if (bottom == nullptr) return false;
    m0bRulePiece(bottom, out);
    out->flags |= CTR_PLACE_MUST_CLIP;
    out->key[0] = CTR_PLACE_MOVE_NO_KEY;
    return out->clip[0] >= 0 && out->clip[1] >= 0 && out->clip[2] <= 320 && out->clip[3] <= 240 &&
           out->clip[0] < out->clip[2] && out->clip[1] < out->clip[3];
}

bool CtrDrawpath_bookBottomOwned(Renderer* renderer, const ComposeReadPlan* reader) __attribute__((weak));

static OW_CODE void m0bWordsRefuse(const Runner* runner, uint32_t instance, const char* why) {
    if (m0bWords.saidInstance == instance) return;
    m0bWords.saidInstance = instance;
    logInfo("m0b: room %d group %d: UNEXPECTED Book words not drawn: %s (game frame %d; M0B_BOOK_WORDS_REFUSED)\n",
            294, -1, why, runner->frameCount);
}

static OW_CODE void m0bWordsFrame(M0b* m, const Runner* runner) {
    if (!CtrOmega_topLease || m->battle.room != 294 || m->backend != &CtrPlace_emitter || m->refused || !m->composed ||
        m->frame.route != COMPOSE_ROUTE_COMPOSED || m0bMode != M0B_PLACED || m0bhHold.heldPass != 0) return;
    const Instance* inst = m0bWordsMaster(runner);
    if (inst == nullptr) return;
    if (!m0bWordsActive || runner != m0bWords.runner || inst != m0bWords.master || inst->instanceId != m0bWords.clock.instance) {
        m0bWordsRefuse(runner, inst->instanceId, "no witnessed native Create for this master");
        return;
    }
    if (m0bWords.unbound) {
        m0bWordsRefuse(runner, inst->instanceId, "localization unavailable");
        return;
    }
    if (inst->depth != -14) {
        m0bWordsRefuse(runner, inst->instanceId, "native Book depth changed");
        return;
    }
    m0bWordsDepth = inst->depth;
    m0bWordsDue = true;
    CtrM0b_lingerDue = true;
}

static OW_CODE void m0bWordsAt(M0b* m, Runner* runner, int32_t next) {
    if (!m0bWordsDue || next <= 0 || (size_t) next > arrlenu(runner->cachedDrawables)) return;
    const Drawable* d = &runner->cachedDrawables[next - 1];
    if (d->type != DRAWABLE_INSTANCE || d->instance != m0bWords.master || d->layerOrder != 0 || d->depth != -14) return;
    m0bWordsDue = false;
    Instance* inst = d->instance;
    Renderer* r = runner->renderer;
    if (!inst->active || !inst->visible || inst->destroyed || !runner->drawEnabled || r->drawMuted || runner->drawSkip.active ||
        !CtrRenderer_bsAppBound(r) || m->refused || m->ofx.fell || runner->viewCurrent != 0 || m->frame.held) return;
    uint64_t visible = 0;
    for (unsigned row = 0; row < OW_ROWS; ++row) {
        const OmegaWordRow* state = &m0bWords.clock.row[row];
        for (unsigned k = 0; k < OW_OVERLAP; ++k) {
            if (state->word[(state->slot + k) % OW_OVERLAP].live)
                visible |= UINT64_C(1) << (row * OW_OVERLAP + k);
        }
    }
    if (visible == 0) return;
    CtrPlacePiece piece;
    ComposeReadPlan reader;
    if (!m0bWordsPiece(&m->frame, &piece, &reader)) {
        m0bWordsRefuse(runner, inst->instanceId, "no admitted Bottom view / Top reader");
        return;
    }
    // At the native -13 word pass the master has not yet executed its -14
    // conversion. Sample its real phase now. No RNG or clock advances in Draw.
    unsigned green = m0bWords.clock.green || RValue_toReal(IntRValueHashMap_get(&inst->selfVars, m0bWords.con)) == 3.0;
    Font* f = &runner->dataWin->font.fonts[m0bWords.font];
    float inkTop, inkBottom;
    bool inkKnown = m0bRuleTextRows(0.0f, 1, TextUtils_lineStride(f), (float) f->ascenderOffset, (float) f->maxGlyphHeight,
                                   0, 4.2f * f->scaleY, f->isSpriteFont, 0.0f, 2.0f * m->frame.cy, &inkTop, &inkBottom);
    float first = m->frame.viewY + ((float) piece.clip[1] - piece.m[5]) * m->frame.cy;
    float last = m->frame.viewY + ((float) piece.clip[3] - piece.m[5]) * m->frame.cy;
    if (inkKnown) {
        for (uint64_t scan = visible; scan != 0; scan &= scan - 1u) {
            unsigned i = (unsigned) __builtin_ctzll(scan), row = i / OW_OVERLAP, k = i % OW_OVERLAP;
            const OmegaWordRow* state = &m0bWords.clock.row[row];
            float y = owY(&state->word[(state->slot + k) % OW_OVERLAP], row);
            if (y + inkBottom < first || y + inkTop > last) visible &= ~(UINT64_C(1) << i);
        }
    }
    if (visible == 0) return;

    // One synchronous ordered splice, not one flush per glyph. The camera
    // set closes after the recorder drains, since replay may reopen one.
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    NxState* nx = nxState;
    uint32_t replayRefused = nx != nullptr ? nx->stats.replayRefused : 0;
    nxFlushNow(nx, true, NX_WHY_ROUTE);
    bool drained = nx == nullptr || nx->stats.replayRefused == replayRefused;
#else
    bool drained = true;
#endif
    M0B_TC_LINGER_BEGIN(m, r);
    if (!drained || CtrDrawpath_bookBottomOwned == nullptr || !CtrDrawpath_bookBottomOwned(r, &reader)) {
        m0bWordsRefuse(runner, inst->instanceId, "physical Bottom ownership or ordered drain not proved");
    } else {
        // Explicit synthetic batch: no instance, no object, no native
        // Compose_resolve/commit, no reader/contributor exemption. Existing
        // prepared-batch contract emits all glyphs under one bounded move.
        CtrPlaceMove move = {.panel = piece.panel, .op = piece.op, .flags = CTR_PLACE_MOVE_UNCULLED,
                             .placement = CTR_PLACE_MOVE_NO_KEY, .alpha = 255, .dx = piece.m[4], .dy = piece.m[5]};
        memcpy(move.clip, piece.clip, sizeof(move.clip));
        CtrPlaceDraw draw = {.sequence = m->sequence, .object = COMPOSE_NO_OBJECT, .pieces = 1, .alpha = 255, .moves = &move};
        uint32_t how = m->backend->beginDraw(r, &draw);
        uint32_t got = how == CTR_PLACE_WHOLE ? CTR_PLACE_EMIT :
                       how == CTR_PLACE_PIECES ? m->backend->piece(r, &piece) : CTR_PLACE_DONE;
        if (got == CTR_PLACE_EMIT) {
            int32_t font = r->drawFont, halign = r->drawHalign, valign = r->drawValign;
            uint32_t color = r->drawColor;
            float alpha = r->drawAlpha;
            r->drawFont = m0bWords.font; r->drawHalign = 0; r->drawValign = 0;
            r->drawColor = green ? 0x00ff00u : 0xffffffu; r->drawAlpha = 1.0f;
            while (visible != 0) {
                unsigned i = (unsigned) __builtin_ctzll(visible);
                visible &= visible - 1u;
                unsigned row = i / OW_OVERLAP, k = i % OW_OVERLAP;
                const OmegaWordRow* state = &m0bWords.clock.row[row];
                const OmegaWord* w = &state->word[(state->slot + k) % OW_OVERLAP];
                unsigned choice = w->chooser;
                BS_IN->drawText(r, m0bWords.pool[green][choice], owX(w, m0bWords.clock.tick), owY(w, row),
                                m0bWords.scale[green][choice], 4.2f, 0.0f, -1.0f);
            }
            r->drawFont = font; r->drawHalign = halign; r->drawValign = valign;
            r->drawColor = color; r->drawAlpha = alpha;
            if (m0bh.mode == M0BH_RECORD && m0bh.why == M0BH_OK) m0bh.why = M0BH_NO_LINGER;
        } else if (got >= CTR_PLACE_NO_GROUP) {
            m0bWordsRefuse(runner, inst->instanceId, "bounded emitter refused Bottom piece");
        }
        m->backend->endDraw(r);
    }
    M0B_TC_LINGER_END(m);
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B)
    if (nx != nullptr) nxAfterSync(nx, r);
#endif
}
#undef OW_CODE
#ifdef CTRPORT_M0B_T1
#undef logInfo
#endif
