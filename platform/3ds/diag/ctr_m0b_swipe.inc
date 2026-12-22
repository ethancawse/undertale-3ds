// The post-admission bridge owns the composed entries; stock symbols are reached by assembler name so the late
// bridge adds no compiler call-graph edge to the frozen code, except the camera sprite slot's entry
// (M0B_TC_SPRITE_ENTRY), which it names directly, as every slot client does. The selector and placement policy are
// their own unit.
#define SWIPE_CODE __attribute__((noinline, noipa, optimize("Os"), section(".text_undyswipe")))
#define SWIPE_AT(name) extern __typeof__(name) swipe_##name __asm__(#name)
SWIPE_AT(m0bState);
SWIPE_AT(bsState);
SWIPE_AT(bsMovedE);
SWIPE_AT(m0bSpr);
SWIPE_AT(m0bGoBefore);
SWIPE_AT(m0bGoAfter);
SWIPE_AT(m0bTc);
SWIPE_AT(m0bAlphaIs);
SWIPE_AT(bsSpritePlace11f);
SWIPE_AT(m0bSpriteBox);
SWIPE_AT(m0bBoxNote);
SWIPE_AT(m0bRefuse);
SWIPE_AT(m0bFill);
SWIPE_AT(m0bPlaceBegin);
SWIPE_AT(m0bPieceDraws);
SWIPE_AT(m0bPlacePiece);
SWIPE_AT(m0bCoverPiece);
SWIPE_AT(m0bPlaceEnd);
SWIPE_AT(m0bLayer);
SWIPE_AT(m0bTcFullBegin);
SWIPE_AT(m0bTcFullEnd);
#if NEONX_ACTIVE
SWIPE_AT(nxCamTable);
#define SWIPE_CAM_TABLE(bs) swipe_nxCamTable(bs)
#else
#define SWIPE_CAM_TABLE(bs) (&(bs)->outer)
#endif
#undef SWIPE_AT

// The stock route macro uses these private names, including the normal fallback for an unproven box.
#define m0bState swipe_m0bState
#define bsState swipe_bsState
#define m0bGoBefore swipe_m0bGoBefore
#define m0bGoAfter swipe_m0bGoAfter
#define m0bFill swipe_m0bFill
#define m0bPlaceBegin swipe_m0bPlaceBegin
#define m0bPieceDraws swipe_m0bPieceDraws
#define m0bPlacePiece swipe_m0bPlacePiece
#define m0bCoverPiece swipe_m0bCoverPiece
#define m0bPlaceEnd swipe_m0bPlaceEnd
#define m0bLayer swipe_m0bLayer

// The stock front and camera full tables are rebuilt before each Draw. Only a fresh install exposes
// these two bindings: a battle generation, not a reused Bs address, keys the immutable asset IDs.
static struct {
    CtrM0bSwipe pick;
    __typeof__(((RendererVtable*) 0)->drawSprite) below;
} swipeState __attribute__((section(".bss_undyswipe,\"aw\",%nobits @")));
_Static_assert(sizeof(swipeState) == 32, "32-byte swipe state reservation");

static SWIPE_CODE void m0bSwipeDraw(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                   float xs, float ys, float angle, uint32_t color, float alpha, int32_t age) {
    // Resolve and commit the stock logical Draw once. Only its placement bracket is replaced.
    M0b* m = m0bState;
    swipe_m0bAlphaIs(alpha);
    swipe_m0bSpr = (M0bSprite) { tpag, ox, oy, xs, ys, angle, color, alpha, 1 };
    float routeBox[4];
    swipe_bsSpritePlace11f(routeBox, renderer, tpag, x, y, ox, oy, xs, ys, angle);
    M0B_DRAW_ROUTE_H(
        ComposeCameraPlace place;
        if (how_ == M0B_PIECES && d_.ink == 15 && !d_.extend && d_.res.status == COMPOSE_RESOLVED_OK &&
            Compose_cameraPlace(&m->frame, &place)) {
            CtrPlacePiece pieces[6];
            CtrPlaceDraw draw = m->placeDraw;
            draw.pieces = (uint8_t) CtrM0bSwipe_pieces(age, place.hinge, place.bandDy, d_.pc[1], d_.pc[3], pieces);
            draw.list = pieces;
            m->groupLast = 0;
            m->backend->beginDraw(renderer, &draw);
            for (uint32_t i = 0; i < draw.pieces; ++i) {
                uint32_t got = m->backend->piece(renderer, &pieces[i]);
                if (got == CTR_PLACE_EMIT) {
                    BS_IN->drawSprite(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, m0bSpritePieceAlpha(alpha, pieces[i].alpha));
                } else if (got >= CTR_PLACE_NO_GROUP) {
                    d_.refuse = (uint8_t) got;
                    swipe_m0bRefuse(m, renderer, &d_, got, i);
                    break;
                }
            }
            m->backend->endDraw(renderer);
            m0bGoAfter(renderer, &d_, how_);
            return;
        },
        (void) 0, 0.0f, 0.0f, COMPOSE_CALL_SPRITE, kind,
        uint32_t raw = swipe_m0bSpriteBox(r_, renderer, tpag, x, y, ox, oy, xs, ys, angle, alpha);
        if (__builtin_expect(raw >= M0B_BOX_UNPROVED, 0)) swipe_m0bBoxNote(renderer, raw, tpag);
        uint32_t kind = m0bBoxKindOf(raw), x, y,
        M0B_T.drawSprite(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha),
        BS_IN->drawSprite(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha),
        BS_IN->drawSprite(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, m0bSpritePieceAlpha(alpha, piece_ - 1u)),
        alpha, routeBox, M0B_ACTUAL);
}

// Resolve only the installed frame's client. Positive claims carry the swipe's age; -1 is a native fading tear.
static int32_t m0bSpriteClientClaim(Renderer* renderer, const Instance* owner, int32_t tpag,
                                   float xs, float ys, float angle, float alpha, bool full) {
    M0b* m = m0bState;
    if (m->refused != 0) return 0;
    if (m->battle.group == 92) {
        M0bTc* t = swipe_m0bTc;
        if (m->battle.gen != swipeState.pick.generation || (t != nullptr && (full ? t->live : t->inFull != 0)))
            return 0;
        return CtrM0bSwipe_age(&swipeState.pick, renderer, tpag, xs, ys, angle, alpha);
    }
#ifdef CTRPORT_FLIGHT_PLAY
    if (m->battle.group == 45 && CtrFieldTear_camclaim(renderer, owner, tpag, xs, ys, angle, alpha) &&
        CtrRenderer_bsAppBound(renderer)) return -1;
#else
    (void) owner;
#endif
    return 0;
}

static SWIPE_CODE void m0bSpriteClientFull(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                           float xs, float ys, float angle, uint32_t color, float alpha) {
    const Instance* owner = renderer->runner->vmContext->currentInstance;
    int32_t claim = m0bSpriteClientClaim(renderer, owner, tpag, xs, ys, angle, alpha, true);
    if (claim > 0) m0bSwipeDraw(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha, claim);
    else swipeState.below(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, claim < 0 ? 1.0f : alpha);
}

static SWIPE_CODE void m0bSpriteClientCam(Renderer* renderer, int32_t tpag, float x, float y, float ox, float oy,
                                          float xs, float ys, float angle, uint32_t color, float alpha) {
    const Instance* owner = renderer->runner->vmContext->currentInstance;
    int32_t claim = m0bSpriteClientClaim(renderer, owner, tpag, xs, ys, angle, alpha, false);
    if (claim <= 0) {
        // Preserve the installed slot's selector. A fall carries effective alpha into the full entry.
        M0B_TC_SPRITE_ENTRY(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, claim < 0 ? 1.0f : alpha);
        return;
    }
    M0bTc* t = swipe_m0bTc;
    m0bTcCounted(t, renderer);
    CtrDrawpath_twocamClose(renderer);
    swipe_m0bTcFullBegin(t, nullptr);
    m0bSwipeDraw(renderer, tpag, x, y, ox, oy, xs, ys, angle, color, alpha, claim);
    swipe_m0bTcFullEnd(t);
}

SWIPE_CODE void CtrM0bSwipe_admit(Renderer* renderer) {
    M0b* m = m0bState;
    Bs* bs = bsState.bs;
    if (m == nullptr || !m->live || !m->composed || m->battle.room != 306 ||
        (m->battle.group != 92 && m->battle.group != 45) ||
        bs == nullptr || bs != m->battle.split || bs->renderer != renderer || !BS_FRONT_IS(renderer, &bs->outer) ||
        bs->layout != CTR_BATTLE_LAYOUT_A || swipe_bsMovedE != 0 || m->backend != &CtrPlace_emitter) return;
    RendererVtable* o = &bs->outer;
    M0bTc* t = swipe_m0bTc;
    bool cameras = t != nullptr && t->live != 0;
    RendererVtable* cam = cameras ? SWIPE_CAM_TABLE(bs) : o;
    // The table itself is the install token. Do not replace the saved stock entry on re-entry, including
    // after a camera fall copied the full entry back to the front. Use the installed camera entry, not its leaf:
    // play builds put the ember wrapper in the slot even outside that encounter.
    if (o->drawSprite == m0bSpriteClientFull || cam->drawSprite == m0bSpriteClientCam ||
        (cameras && (cam->drawSprite != M0B_TC_SPRITE_ENTRY || t->full.drawSprite == m0bSpriteClientFull))) return;
    if (m->battle.group == 92) {
        if (m->frame.observerCount != 0 || !CtrM0bSwipe_arm(&swipeState.pick, renderer->runner, m->battle.gen)) return;
    } else {
#ifdef CTRPORT_FLIGHT_PLAY
        if (!CtrFieldTear_camfight(renderer)) return;
#else
        return;
#endif
    }

    // Both camera run gates require their own front sprite entry. The placed fallback's run-table test also
    // refuses a changed entry; its Split wrappers leave a live composer's draws to the regular dispatcher.
    if (cameras) {
        swipeState.below = t->full.drawSprite;
        t->full.drawSprite = m0bSpriteClientFull;
        cam->drawSprite = m0bSpriteClientCam;
    } else {
        swipeState.below = o->drawSprite;
        o->drawSprite = m0bSpriteClientFull;
    }
}

#undef SWIPE_CAM_TABLE
#undef m0bLayer
#undef m0bPlaceEnd
#undef m0bCoverPiece
#undef m0bPlacePiece
#undef m0bPieceDraws
#undef m0bPlaceBegin
#undef m0bFill
#undef m0bGoAfter
#undef m0bGoBefore
#undef bsState
#undef m0bState
#undef SWIPE_CODE
