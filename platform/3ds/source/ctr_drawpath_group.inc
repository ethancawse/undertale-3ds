// The draw path's group pieces (DP_GROUP; included by ctr_drawpath.inc): a run of the game's draws drawn into the
// kind's own target at their PC place, then the run's picture placed as the producer says (CtrPlaceFrame.groupPieces),
// each copy once at its alpha, premultiplied source over (compose.h, "Groups").
//
// A run is the consecutive GROUP pieces of one mask. Its draws are drawn with Original's words but two: the bind (the
// kind's target, dpPlaceOn) and the alpha half of each blend word (DP_ON_COVERAGE), so that the target holds the
// run's premultiplied colour P and its coverage A, not the a^2 a draw's own alpha half would store where its alpha is
// a part of one (Smart's edges, a faded draw, a glyph's edge). A copy at alpha q then gives the panel
// q P + D (1 - q A): the run seen through q as one picture, where the draws inside it cover each other as in Original.
// The run's lifetime is the game's draw boundaries (compose.h "Alpha", tools/analysis/m0rec/preview.py): the
// consecutive draws that have a GROUP piece of one mask. It ends at a draw with none (at that draw's end,
// dpGroupDrawEnd; at the bracket of a draw of no pieces, a clear or a draw on a surface: DpKind.other), at a change
// of the mask, at a refusal and at the frame's end (`end`). Its picture is then drawn, and the box it drew to
// cleared on the target, so the next run starts on nothing.
// A run's draws' other pieces (other planes) are drawn as they come, on their panels, and the run's picture over
// them at its end: the composer's order (preview.py draws them so). A piece on a panel of a draw with no GROUP piece
// of the run's mask yet (so maybe a draw after the run, which the game's order puts over the run's picture) is drawn
// as it comes too, its panel rectangle kept (`after`): at the run's end a copy that meets one would be drawn over it
// against that order, and the run is refused (DP_GROUP_COPY_OVER_LATER). One that meets none gives the same picture
// in either order. Where the draw is known to have no GROUP piece of the mask (its list, CtrPlaceDraw.list, says so,
// it is given as moves, CtrPlaceDraw.moves, or the piece is its last and none came) the run ends before the piece
// instead: the game's order, nothing refused.
//
// The target: one RGBA8 texture of the half view's frame (512 wide: the application target's frameBuf, so the game's
// viewport and scissor words are Original's on it), in VRAM bank A, with the rows of the most any admitted interval
// asks for: PC rows -DP_GROUP_ABOVE_MOST (the composer's COMPOSE_GROUP_ABOVE_MOST: admission refuses a group top above
// it) to the half view's bottom, 312 rows, 624 KB. PC row top (g->rows[0]) is the target's row 0 (dpPlaceOn's
// `rows`), and the producer's `source` is the PC rectangle of the target its pixels come from
// (Compose_groupPieces), so PC row y is sampled at target row y - top. The rows a frame asks for
// (CtrPlaceFrame.groupRows: {0, 0} the half view's own) are the ones a run's box and the copies' test hold (`want`);
// the target holds them all, so a later fight never meets a target sized for an earlier one.
// Asked for at the first draw of an interval this backend draws while it has none (a fight's entry: logged with the
// VRAM free then); a try that finds no room is said and counted (DP_GROUP_NO_TARGET at each refused piece) and tried
// again at the next interval's first draw, never given up for the session. Once made it is held for the program's
// life in a test build; a release gives it back at the interval's end.
// Without it every group piece is refused and uses the existing fallback, never a cropped
// target. The allocator is ctr_group_target.inc's.
//
// No silent fallbacks. Each way this kind refuses a piece or a run, or keeps going another way, has a
// name and a warning line, once a room visit (the runner's room changes: one fight is one visit of the battle room;
// the renderer does not see the battle group), at its first firing:
//   FALLBACK <NAME> first at frame N (room R, epoch E, ...: detail)    N the game's frame, E the producer's.
//   DP_GROUP_NO_TARGET       no group target (no half view, or VRAM bank A had no room): the piece is refused.
//   DP_GROUP_BLEND_NO_RULE   the call's blend has no coverage rule (blending off, a subtract, a copy): refused.
//   DP_GROUP_RUN_DROPPED     a blend set inside a run's call had no rule (dpCoverageBad moved): the run is not shown,
//                            the piece that ends it is refused.
//   DP_GROUP_PLACE_REFUSED   the core refused to place a run's draw on the target or a copy on its panel.
//   DP_GROUP_COPY_NOT_MOVE   the producer's answer for a run holds a copy that is not a move to a panel.
//   DP_GROUP_OWN_REFUSED     the core refused a copy's quad (dpDrawOwn: the renderer's state is not plain).
//   DP_GROUP_CLEAR_REFUSED   the box's clear was refused: the whole target is cleared before the next run.
//   DP_GROUP_ABOVE_MISSED    a draw of the run's rows above PC row 0 was not made (the core's second draw of a batch,
//                            dpAboveBatch: no game projection, or the target or cull view not its own): the run is
//                            not shown and the piece that ends it is refused.
//   DP_GROUP_ROWS_GROWN      the frame asks for group rows (CtrPlaceFrame.groupRows) the target does not hold
//                            (above -DP_GROUP_ABOVE_MOST, or below the half view): the piece is refused.
//   DP_GROUP_INK_BEYOND_VIEW a copy would show pixels of the run's draws that the target cannot hold: outside the PC
//                            view (the projection's volume cuts there, docs/3ds-hardware-2.md) or outside its rows.
//                            The run is not shown and the piece that ends it is refused (today's route shows them).
//                            The draws' pixels are their bounds where the producer gives them, NOT their pieces'
//                            clips: the composer cuts a group piece's clip to the PC view (compose.c, a fading copy's
//                            rows "if (0 > pc0) pc0 = 0"), so a clip never shows what lies past it.
//   DP_GROUP_INK_UNBOUNDED   the same, for a draw whose bounds do not give a side (CtrPlaceDraw.ink) where its clip
//                            meets the target's edge: its pixels may run past it, and a copy would show them there.
//                            Refused the same way: nothing the path cannot prove whole is shown.
//   DP_GROUP_ASK_NOT_A_MOVE  the kind's ask (dpGroupAsk) refused a group piece whose op is not a move (a fill).
//   DP_GROUP_ASK_TRANSFORM   the ask refused a group piece whose m scales, shears or turns.
//   DP_GROUP_ASK_MOVED       the ask refused a group piece with a move of its own (dx or dy: the move is the copies').
//   DP_GROUP_ASK_FADED       the ask refused a group piece under 255, or one the producer makes at its alpha (the
//                            alpha is the copies').
//   DP_GROUP_ASK_NO_MASK     the ask refused a group piece with mask 0.
//   DP_GROUP_ASK_LATER_PIECE the ask refused a later piece of a call that can be made once.
//                            The ask reads nothing of the renderer: the core says these for it (dpAskLive), on the
//                            live way only. The producer's compare mode (CtrDrawpath_ask) draws nothing and falls
//                            back from nothing, so it says none.
//   DP_GROUP_RUN_LOST_AT_END a run still open at `end` (the frame's end, or a refusal ending the interval) could not be
//                            shown: its picture is missing from this frame. The frame is not this backend's whole
//                            (DpState.mine off: CtrDrawpath_present says false, so the caller presents with its own
//                            present: the existing Split's bands, or the adapter's fault line "presented as Original";
//                            either shows the targets as this backend drew them, without the run: the frame's picture
//                            is wrong, which nothing can mend once its pieces are drawn), and the refusal is the
//                            frame's (CtrDrawpath_frameRefusal): the producer ends the interval as at a piece's, so
//                            one frame is lost, not more. Never expected.
//   DP_GROUP_COPY_OVER_LATER a copy of the run meets, on its panel, a piece drawn while the run was open by a draw
//                            that had no GROUP piece of the run's mask then (one the game's order puts over the run's
//                            picture), not known to have none when its piece came: the run is not shown and the frame
//                            is refused (its picture is missing the run, as for RUN_LOST_AT_END).
// Each name is also counted, every time it fires: the counts since the last are said with the draw path's own
// (dpGroupCounts, at the draw path's summary): "drawpath: group fallbacks: NAME n, ...".
// Every one is unexpected on a default path build. The producer's own refusal line (m0bq: "refused a piece
// (<reason>)") and its hand-over follow each refusal; it names neither the kind nor the fallback, so these lines do.

enum {
    DP_GROUP_F_NO_TARGET,
    DP_GROUP_F_NO_RULE,
    DP_GROUP_F_RUN_DROPPED,
    DP_GROUP_F_PLACE_REFUSED,
    DP_GROUP_F_COPY_NOT_MOVE,
    DP_GROUP_F_OWN_REFUSED,
    DP_GROUP_F_CLEAR_REFUSED,
    DP_GROUP_F_RUN_LOST_AT_END,
    DP_GROUP_F_ROWS_GROWN,
    DP_GROUP_F_INK_BEYOND_VIEW,
    DP_GROUP_F_INK_UNBOUNDED,
    DP_GROUP_F_ASK_NOT_A_MOVE,
    DP_GROUP_F_ASK_TRANSFORM,
    DP_GROUP_F_ASK_MOVED,
    DP_GROUP_F_ASK_FADED,
    DP_GROUP_F_ASK_NO_MASK,
    DP_GROUP_F_ASK_LATER_PIECE,
    DP_GROUP_F_ABOVE_MISSED,
    DP_GROUP_F_COPY_OVER_LATER,
    DP_GROUP_F_NAMES
};

typedef struct {
    C3D_Tex tex;
    C3D_RenderTarget* target;
    uint32_t tried; // the tries to make the target (one an interval while it has none)
    uint32_t interval, triedAt; // the intervals seen (an epoch not past the last starts one), and the last tried in
    uint32_t epochWas;          // the producer's epoch at the last draw,
    int32_t frameWas;           // and the game's frame
    bool had;       // the draw in brackets has a GROUP piece of the run's mask
    bool none;      // the draw's list (CtrPlaceDraw.list) has no GROUP piece of the open run's mask
    uint8_t pieces, seen; // the draw's pieces (CtrPlaceDraw.pieces), and its pieces kept aside so far (dpGroupAside)
    bool fresh;     // made and not yet cleared whole
    bool open;      // a run is drawn into it and not yet shown
    uint8_t mask;   // the run's channel mask
    int16_t w, h;   // the half view's size in PC pixels
    int16_t rows[2]; // the PC rows the target holds, top and bottom (made so: dpGroupMake)
    int16_t want[2]; // the PC rows the run's frame asks for (CtrPlaceFrame.groupRows), inside `rows`
    int16_t after[2][4]; // by panel (top, bottom): the hull of the pieces drawn while the run is open by its draw in
                         // brackets before that draw has a GROUP piece of the mask (x0 >= x1: none)
    int16_t ink[4]; // the run's draws' pixels, not cut to the target or the clips (x0 > x1: none yet): their bounds
                    // where given, else their clips
    int16_t far[4]; // the same with every side the bounds do not give, where the clip meets the target's edge, open
                    // (DP_GROUP_FAR): what the run's draws may hold
    int16_t box[4]; // the run's pixels on the target, half-open (x0 > x1: none yet)
    uint32_t bad;   // dpCoverageBad at the run's start
    uint32_t aboveAt; // the core's aboveMiss at the run's start (before its first draw was placed)
    uint32_t lost;  // the refusal a run met at `end` (the core's frame refusal), 0 none
    uint32_t seq;   // the draw in brackets (CtrPlaceDraw.sequence)
    uint32_t first; // the run's first draw
    uint32_t last;  // and its last
    uint16_t object, runObject; // the draw's object (CtrPlaceDraw.object), and the run's first draw's
    uint8_t control; // a draw check's arm (dpCheckControl): what the target holds; 0 the run's layer
    uint32_t clearedAt[2]; // a draw check's last clear proof: the producer's epoch and the draw's sequence + 1
    uint32_t runs, shown, copies, empty, dropped, failed, logged, noRule;
    uint32_t fell;    // the fallbacks said in this room visit (DP_GROUP_F_*), by bit
    uint32_t count[DP_GROUP_F_NAMES]; // each fallback's firings since the counts were last said (dpGroupCounts)
    int32_t fellRoom; // the runner's room at the last draw
} DpGroup;

// A side of a draw's pixels that nothing bounds: past any target's rows and any copy's map, in int16.
#define DP_GROUP_FAR 0x3FFF
// The most PC rows above row 0 an admitted interval's group rows reach (compose.h COMPOSE_GROUP_ABOVE_MOST; the
// target holds them always).
#define DP_GROUP_ABOVE_MOST 64
#ifdef COMPOSE_GROUP_ABOVE_MOST
_Static_assert(COMPOSE_GROUP_ABOVE_MOST <= DP_GROUP_ABOVE_MOST, "the group target holds the composer's most rows above row 0");
#endif

static const char* const dpGroupFellNames[DP_GROUP_F_NAMES] = {
    "DP_GROUP_NO_TARGET",    "DP_GROUP_BLEND_NO_RULE", "DP_GROUP_RUN_DROPPED", "DP_GROUP_PLACE_REFUSED",
    "DP_GROUP_COPY_NOT_MOVE", "DP_GROUP_OWN_REFUSED",   "DP_GROUP_CLEAR_REFUSED", "DP_GROUP_RUN_LOST_AT_END",
    "DP_GROUP_ROWS_GROWN",   "DP_GROUP_INK_BEYOND_VIEW", "DP_GROUP_INK_UNBOUNDED", "DP_GROUP_ASK_NOT_A_MOVE",
    "DP_GROUP_ASK_TRANSFORM", "DP_GROUP_ASK_MOVED",     "DP_GROUP_ASK_FADED",    "DP_GROUP_ASK_NO_MASK",
    "DP_GROUP_ASK_LATER_PIECE", "DP_GROUP_ABOVE_MISSED", "DP_GROUP_COPY_OVER_LATER",
};

// The rows a frame asks the target to hold (CtrPlaceFrame.groupRows), top and bottom in PC rows: {0, 0} is the half
// view's own, 0 to `half`.
static inline void dpGroupRowsOf(const CtrPlaceFrame* f, int32_t half, int32_t rows[2]) {
    bool own = f == nullptr || (f->groupRows[0] == 0 && f->groupRows[1] == 0);
    rows[0] = own ? 0 : f->groupRows[0];
    rows[1] = own ? half : f->groupRows[1];
}

// Whether a copy (its clip moved back by its whole-pixel move: the run's pixels it can show) shows any pixel of the
// run's draws (`ink`, not cut) outside `held`, the pixels the target holds ink in (the PC view within its rows).
static inline bool dpGroupBeyond(const int16_t ink[4], const int16_t held[4], const CtrPlacePiece* c) {
    int32_t dx = (int32_t) floorf(c->m[4]), dy = (int32_t) floorf(c->m[5]);
    int32_t x0 = c->clip[0] - dx, y0 = c->clip[1] - dy, x1 = c->clip[2] - dx, y1 = c->clip[3] - dy;
    if (ink[0] > x0) x0 = ink[0];
    if (ink[1] > y0) y0 = ink[1];
    if (x1 > ink[2]) x1 = ink[2];
    if (y1 > ink[3]) y1 = ink[3];
    if (x0 >= x1 || y0 >= y1) return false;
    return held[0] > x0 || held[1] > y0 || x1 > held[2] || y1 > held[3];
}

static DP_CODE DpGroup* dpGroupGet(DpState* d) {
    return (DpGroup*) dpBlock(d, DP_GROUP, sizeof(DpGroup));
}

// A fallback of this kind fires (the names in the file's head): its line, once a room visit.
static DP_CODE void dpGroupFell(const CtrRenderer* r, const DpState* d, DpGroup* g, uint32_t bit, const char* name, const char* detail,
                                uint32_t value) {
    if (g != nullptr) {
        if (DP_GROUP_F_NAMES > bit) g->count[bit]++;
        if ((g->fell >> bit & 1u) != 0) return;
        g->fell |= 1u << bit;
    }
    const Runner* runner = r->base.runner;
    logWarn("FALLBACK %s first at frame %d (room %d, epoch %u, draw path group kind, unexpected: %s %u)\n", name,
            runner != nullptr ? (int) runner->frameCount : -1, runner != nullptr ? (int) runner->currentRoomIndex : -1,
            (unsigned) dpFrame(d)->epoch, detail, (unsigned) value);
}

// The counts since they were last said, by name, when any fired: at the draw path's summary and wherever an interval
// may end (a refused frame's end, a new interval's first frame, CtrDrawpath_intervalEnd). As many lines as the names
// take; each count is cleared as it is said, none dropped (a block never made is not made here).
static DP_CODE void dpGroupCounts(DpState* d) {
    DpGroup* g = (DpGroup*) d->blocks[DP_GROUP];
    if (g == nullptr) return;
    char line[160];
    int used = 0;
    for (uint32_t k = 0; DP_GROUP_F_NAMES > k; k++) {
        if (g->count[k] == 0) continue;
        int n = snprintf(line + used, sizeof(line) - (size_t) used, " %s %u,", dpGroupFellNames[k], (unsigned) g->count[k]);
        if (used != 0 && n >= (int) sizeof(line) - used) { // (no room: the line so far said, this name starts the next)
            line[used - 1] = 0;
            logWarn("drawpath: group fallbacks:%s\n", line);
            used = 0;
            n = snprintf(line, sizeof(line), " %s %u,", dpGroupFellNames[k], (unsigned) g->count[k]);
        }
        used += n >= (int) sizeof(line) - used ? (int) sizeof(line) - 1 - used : n;
        g->count[k] = 0;
    }
    if (used == 0) return;
    line[used - 1] = 0;
    logWarn("drawpath: group fallbacks:%s\n", line);
}

// A side of a draw's bounds (PC pixels), a pixel outward, as int16: saturated to DP_GROUP_FAR before it is narrowed,
// so a draw far wider than the view keeps the pixels it shows. False: not a number (the side is taken as not given).
static inline bool dpGroupSide(float v, bool low, int16_t* out) {
    if (v != v) return false;
    float p = low ? floorf(v - 1.0f) : ceilf(v + 1.0f);
    if (p > (float) DP_GROUP_FAR) p = (float) DP_GROUP_FAR;
    if ((float) -DP_GROUP_FAR > p) p = (float) -DP_GROUP_FAR;
    *out = (int16_t) p;
    return true;
}

static DP_CODE uint32_t dpGroupNextPow2(uint32_t v) {
    uint32_t p = 8;
    while (v > p) p <<= 1;
    return p;
}

// The target, the half view's frame in bank A with the most rows an admitted interval asks for (ported from
// emitfast2's CtrGroupTarget_enter: a try, logged). Its frame's height is the application target's plus the rows past
// the half view's.
static DP_CODE void dpGroupMake(CtrRenderer* r, DpState* d, DpGroup* g) {
    g->tried++;
    CtrSurface* s = bsApp(r);
    C3D_RenderTarget* app = s != nullptr ? s->target : nullptr; // the half view's frame (the layer's is the same)
    uint32_t freeWas = (uint32_t) vramSpaceFree();
    int32_t rows[2] = { 0, 0 };
    if (s != nullptr) {
        // The frame's rows, widened to the most any interval is admitted with: PC row -DP_GROUP_ABOVE_MOST to the half
        // view's bottom.
        dpGroupRowsOf(dpFrame(d), s->height >> 1, rows);
        if (rows[0] > -DP_GROUP_ABOVE_MOST) rows[0] = -DP_GROUP_ABOVE_MOST;
        if ((s->height >> 1) > rows[1]) rows[1] = s->height >> 1;
    }
    int32_t height = app != nullptr ? (int32_t) app->frameBuf.height + (rows[1] - rows[0]) - (s->height >> 1) : 0;
    // Whole 8-row tiles (as surfaceRows): the PICA lays a texture and a render target out in 8x8 tiles, so a frame
    // of rows past a tile's first would draw, clear and sample a tile row the allocation holds only part of.
    height = (height + 7) & ~7;
    if (app == nullptr || s == nullptr || app->frameBuf.width == 0 || app->frameBuf.width > 1024 || rows[0] >= rows[1] || 0 >= height ||
        height > 1024) {
        logInfo("drawpath: group target not made (try %u): no half view to match, or rows %d to %d it cannot hold (group pieces refused, tried again at the next interval)\n",
                (unsigned) g->tried, (int) rows[0], (int) rows[1]);
        return;
    }
    C3D_Tex* tex = &g->tex;
    memset(tex, 0, sizeof(*tex));
    tex->width = (u16) app->frameBuf.width;
    tex->height = (u16) dpGroupNextPow2((uint32_t) height);
    tex->size = 4u * (uint32_t) tex->width * (uint32_t) height; // its frame's rows only (as surfaceRows)
    tex->fmt = GPU_RGBA8;
    tex->param = GPU_TEXTURE_MODE(GPU_TEX_2D);
    C3D_TexSetFilter(tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    tex->data = vramAllocAt(tex->size, VRAM_ALLOC_A);
    if (tex->data != nullptr) {
        g->target = C3D_RenderTargetCreateFromTex(tex, GPU_TEXFACE_2D, 0, -1);
        if (g->target != nullptr) {
            g->target->frameBuf.height = (u16) height;
        } else {
            vramFree(tex->data);
            tex->data = nullptr;
        }
    }
    g->w = (int16_t) (s->width >> 1);
    g->h = (int16_t) (s->height >> 1);
    g->rows[0] = (int16_t) rows[0];
    g->rows[1] = (int16_t) rows[1];
    g->fresh = g->target != nullptr;
#ifdef CTRPORT_DRAWCHECK
    g->control = (uint8_t) dpCheckControl();
    if (g->control != 0)
        logInfo("drawpath: group target holds the draw check's %s control (no run's layer: its pictures are not the game's)\n",
                g->control == 3 ? "BLACK" : "INK");
#endif
    logInfo("drawpath: group target %ux%u (%u rows, PC rows %d to %d, %u KB) in VRAM bank A at an interval's first draw (try %u): %s; VRAM free %u KB before, %u KB after\n",
            (unsigned) tex->width, (unsigned) tex->height, (unsigned) height, (int) rows[0], (int) rows[1], (unsigned) (tex->size / 1024u),
            (unsigned) g->tried, g->target != nullptr ? "made" : "does not fit (group pieces refused, tried again at the next interval)",
            (unsigned) (freeWas / 1024u), (unsigned) (vramSpaceFree() / 1024u));
}

// The kind's ask: whether a group piece is one this kind draws. Each refusal it gives has its own name
// (dpGroupAskFell).
static DP_CODE uint32_t dpGroupAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    if (p->op != CTR_PLACE_TRANSLATE) return CTR_PLACE_NO_OP;
    if (p->m[0] != 1.0f || p->m[1] != 0.0f || p->m[2] != 0.0f || p->m[3] != 1.0f) return CTR_PLACE_NO_TRANSFORM;
    if (p->m[4] != 0.0f) return CTR_PLACE_NO_X; // at its PC place: the move is the copies'
    if (p->m[5] != 0.0f) return CTR_PLACE_NO_Y;
    if (p->alpha != 255 || (p->flags & CTR_PLACE_ALPHA_CALL) != 0) return CTR_PLACE_NO_ALPHA; // the alpha is the copies'
    if (p->group == 0) return CTR_PLACE_NO_GROUP;
    if (once != 0 && emitted != 0) return CTR_PLACE_NO_REPLAY;
    return CTR_PLACE_DONE;
}

// The ask refused a piece (on the live way, dpAskLive): its name, once a room visit, and counted. Every refusal
// dpGroupAsk gives has a name here; any other code is said as DP_GROUP_ASK_NOT_A_MOVE with its value, never dropped.
static DP_CODE void dpGroupAskFell(const CtrRenderer* r, DpState* d, uint32_t why) {
    uint32_t bit = why == CTR_PLACE_NO_TRANSFORM                     ? DP_GROUP_F_ASK_TRANSFORM
                   : why == CTR_PLACE_NO_X || why == CTR_PLACE_NO_Y ? DP_GROUP_F_ASK_MOVED
                   : why == CTR_PLACE_NO_ALPHA                       ? DP_GROUP_F_ASK_FADED
                   : why == CTR_PLACE_NO_GROUP                       ? DP_GROUP_F_ASK_NO_MASK
                   : why == CTR_PLACE_NO_REPLAY                      ? DP_GROUP_F_ASK_LATER_PIECE
                                                                     : DP_GROUP_F_ASK_NOT_A_MOVE;
    dpGroupFell(r, d, dpGroupGet(d), bit, dpGroupFellNames[bit], "the ask's refusal", why);
}

// The box cleared on the target (dpClearOwn). When it cannot be, the whole target is cleared before the next run.
// A control's target: opaque black (BLACK) or opaque white (INK), so the calls' pixels are P, or 255 - A.
static DP_CODE uint32_t dpGroupClear(CtrRenderer* r, DpState* d, DpGroup* g, const int16_t box[4]) {
    uint32_t got = g->control == 0 ? dpClearOwn(r, d, g->target, g->rows, box, 0, 0.0f)
                                   : dpClearOwn(r, d, g->target, g->rows, box, g->control == 3 ? 0x000000u : 0xFFFFFFu, 1.0f);
    if (got != CTR_PLACE_DONE) {
        g->fresh = true;
        dpGroupFell(r, d, g, DP_GROUP_F_CLEAR_REFUSED, "DP_GROUP_CLEAR_REFUSED", "the core's answer", got);
    }
    return got;
}

// Whether two half-open rectangles share a pixel.
static inline bool dpGroupMeet(const int16_t a[4], const int16_t b[4]) {
    return a[0] < a[2] && a[1] < a[3] && b[0] < b[2] && b[1] < b[3] && a[0] < b[2] && b[0] < a[2] && a[1] < b[3] && b[1] < a[3];
}

#ifdef CTRPORT_DRAWCHECK
// The draw check's record of each run as it ends (diag/ctr_drawcheck.c, GRUP, version 12): the run, its frame's rows
// (`want`), the rectangle the producer was asked with (`ask`: the box, or its hull with `far` when `past`; 0s when it
// was not asked), the producer's copies and each copy's end (0 not reached, 1 drawn, 2 placed empty, 3 refused). Weak:
// a build without it links. Named apart from version 11's CtrDrawcheck_group, whose arguments differ, so a recorder
// and a hook of different versions record no run (the check then fails the frame's group pieces by name).
void CtrDrawcheck_groupRun(uint32_t first, uint32_t last, uint32_t mask, const int16_t box[4], const int16_t rows[2], const int16_t want[2],
                           const int16_t ask[4], const void* tex, uint32_t texW, uint32_t texH, uint32_t got, const CtrPlacePiece* copies,
                           const uint8_t* status, uint32_t count, const int16_t source[4]) __attribute__((weak));
#define DP_GROUP_RECORD(got, out, st, n, source)                                                                                              \
    do {                                                                                                                                      \
        if (CtrDrawcheck_groupRun != nullptr)                                                                                                 \
            CtrDrawcheck_groupRun(g->first, g->last, g->mask, g->box, g->rows, g->want, asked, g->tex.data, g->tex.width, g->tex.height,      \
                                  (got), (out), (st), (n), (source));                                                                         \
    } while (0)
#else
#define DP_GROUP_RECORD(got, out, st, n, source) ((void) 0)
#endif

// The run's end: its copies drawn, then its box cleared. Nothing shown when a draw of the run had a blend with no
// coverage rule (its pixels on the target are not P and A), when a second draw of its rows above PC row 0 was not
// made, when a copy would show pixels the target does not hold, or when a copy would be drawn over a piece the game's
// order puts over it: the frame is then refused.
static DP_CODE uint32_t dpGroupShow(CtrRenderer* r, DpState* d, DpGroup* g) {
    g->open = false;
    dpOpen(d, DP_GROUP, false);
    // The run's last batch drawn now, under its placement (dpAboveBatch's second draw is made or counted here), so
    // that the tests below see all of the run's draws.
    flushBatch(r);
    int16_t after[2][4];
    memcpy(after, g->after, sizeof(after));
    memset(g->after, 0, sizeof(g->after));
#ifdef CTRPORT_DRAWCHECK
    uint8_t st[CTR_PLACE_MAX_GROUP] = { 0 };
    int16_t source[4] = { 0, 0, 0, 0 }; // above the empty box's return, for its record; below it otherwise (0 B)
    int16_t asked[4] = { 0, 0, 0, 0 };  // `ask` as the producer was given it (0s: not asked)
#endif
    if (g->box[0] >= g->box[2] || g->box[1] >= g->box[3]) {
        g->empty++;
        DP_GROUP_RECORD(CTR_PLACE_DONE, nullptr, st, 0u, source);
        return CTR_PLACE_DONE;
    }
    uint32_t got = CTR_PLACE_DONE, n = 0;
    CtrPlacePiece out[CTR_PLACE_MAX_GROUP];
#ifndef CTRPORT_DRAWCHECK
    int16_t source[4] = { 0, 0, 0, 0 };
#endif
    if (dpCoverageBad(d) != g->bad) {
        got = CTR_PLACE_NO_GROUP;
        g->dropped++;
        dpGroupFell(r, d, g, DP_GROUP_F_RUN_DROPPED, "DP_GROUP_RUN_DROPPED", "draws with no rule in the run", dpCoverageBad(d) - g->bad);
    } else if (d->aboveMiss != g->aboveAt) {
        got = CTR_PLACE_NO_GROUP;
        g->dropped++;
        dpGroupFell(r, d, g, DP_GROUP_F_ABOVE_MISSED, "DP_GROUP_ABOVE_MISSED", "draws of rows above PC row 0 not made", d->aboveMiss - g->aboveAt);
    } else {
        const CtrPlaceFrame* f = dpFrame(d);
        // The pixels the target holds ink in: the PC view within the frame's rows.
        const int16_t held[4] = { 0, g->want[0], g->w, g->h > g->want[1] ? g->want[1] : g->h };
        // The producer is asked with the run's box, or, when the run's draws may hold pixels past `held`, with the
        // hull of the box and those pixels (`far`): its copies then reach as far as their own clips let them, so a
        // copy that would show such pixels is seen (dpGroupBeyond). Where none would, the copies' parts past the box
        // lie on target pixels cleared to nothing, which add nothing under premultiplied source over.
        int16_t ask[4] = { g->box[0], g->box[1], g->box[2], g->box[3] };
        bool past = held[0] > g->far[0] || held[1] > g->far[1] || g->far[2] > held[2] || g->far[3] > held[3];
        if (past) {
            if (ask[0] > g->far[0]) ask[0] = g->far[0];
            if (ask[1] > g->far[1]) ask[1] = g->far[1];
            if (g->far[2] > ask[2]) ask[2] = g->far[2];
            if (g->far[3] > ask[3]) ask[3] = g->far[3];
        }
        n = f->groupPieces != nullptr ? f->groupPieces(f->producer, g->mask, ask, out, source) : 0;
        if (n > CTR_PLACE_MAX_GROUP) n = CTR_PLACE_MAX_GROUP;
#ifdef CTRPORT_DRAWCHECK
        memcpy(asked, ask, sizeof(asked));
        // The draw check's pictures (drawgroup_check.py): the target (or, in a control's arm, the control) before the
        // first copy, and each copy's panel before and after it (the run's arm only), in each target's own pixels (the
        // top panel's from its column ox).
        bool dump = dpCheckWanted(d);
        if (dump) {
            // The producer's answer for the run, beside its pictures (drawgroup_check.py reads these lines).
            uint32_t frame = d->frame.epoch;
            logInfo("dpgroup: frame %u: run %u-%u object %d mask %u box %d,%d-%d,%d top %d: %u copies\n", (unsigned) frame,
                    (unsigned) g->first, (unsigned) g->last, g->runObject == 0xFFFFu ? -1 : (int) g->runObject, (unsigned) g->mask,
                    (int) ask[0], (int) ask[1], (int) ask[2], (int) ask[3], (int) g->rows[0], (unsigned) n);
            for (uint32_t k = 0; n > k; k++) {
                float dx = out[k].m[4], dy = out[k].m[5];
                bool part = dx != floorf(dx) || dy != floorf(dy);
                logInfo("dpgroup: frame %u: run %u copy %u: panel %u dx %d dy %d clip %d,%d-%d,%d alpha %u source %d,%d-%d,%d%s\n", (unsigned) frame,
                        (unsigned) g->first, (unsigned) k, (unsigned) out[k].panel, (int) floorf(dx), (int) floorf(dy), (int) out[k].clip[0],
                        (int) out[k].clip[1], (int) out[k].clip[2], (int) out[k].clip[3], (unsigned) out[k].alpha, (int) source[0],
                        (int) source[1], (int) source[2], (int) source[3], part ? " part" : "");
            }
            // Every row the run's frame can show (its `want`), not the run's box: a layer pixel outside every copy's
            // source is one no copy shows (drawgroup_check.py's bound check).
            const int16_t tb[4] = { 0, (int16_t) (g->want[0] - g->rows[0]), g->w, (int16_t) (g->want[1] - g->rows[0]) };
            dpCheckDump(r, d, g->target, g->control != 0 ? g->control : 0u, g->first, 0, CTR_PLACE_GROUP, tb, g->w,
                        (int16_t) (g->rows[1] - g->rows[0]));
        }
#endif
        // Every copy is tested before any is drawn, so a refused run leaves none of its copies on a panel.
        // A copy that is not a move to a panel.
        for (uint32_t k = 0; n > k && got == CTR_PLACE_DONE; k++) {
            if (out[k].op == CTR_PLACE_TRANSLATE && out[k].panel <= CTR_PLACE_BOTTOM) continue;
            got = CTR_PLACE_NO_OP;
            dpGroupFell(r, d, g, DP_GROUP_F_COPY_NOT_MOVE, "DP_GROUP_COPY_NOT_MOVE", "op and panel", (uint32_t) out[k].op << 8 | out[k].panel);
        }
        // A copy that would show pixels of the run's draws the target holds no ink in (outside the PC view, which the
        // projection's volume cuts, or outside its rows): the run is not shown (today's route shows them). Pixels the
        // bounds give first; then those a draw with a side not given may hold.
        for (uint32_t k = 0; past && n > k && got == CTR_PLACE_DONE; k++) {
            if (!dpGroupBeyond(g->ink, held, &out[k])) continue;
            got = CTR_PLACE_NO_GROUP;
            dpGroupFell(r, d, g, DP_GROUP_F_INK_BEYOND_VIEW, "DP_GROUP_INK_BEYOND_VIEW", "the run's first draw", g->first);
        }
        for (uint32_t k = 0; past && n > k && got == CTR_PLACE_DONE; k++) {
            if (!dpGroupBeyond(g->far, held, &out[k])) continue;
            got = CTR_PLACE_NO_GROUP;
            dpGroupFell(r, d, g, DP_GROUP_F_INK_UNBOUNDED, "DP_GROUP_INK_UNBOUNDED", "the run's first draw", g->first);
        }
        // A copy over a piece the game's order puts over the run's picture (`after`, in panel pixels as the copies'
        // clips are).
        for (uint32_t k = 0; n > k && got == CTR_PLACE_DONE; k++) {
            if (!dpGroupMeet(after[out[k].panel], out[k].clip)) continue;
            got = CTR_PLACE_NO_GROUP;
            dpGroupFell(r, d, g, DP_GROUP_F_COPY_OVER_LATER, "DP_GROUP_COPY_OVER_LATER", "the run's first draw", g->first);
        }
        for (uint32_t k = 0; n > k && got == CTR_PLACE_DONE; k++) {
#ifdef CTRPORT_DRAWCHECK
            C3D_RenderTarget* pt = bsGpu == nullptr ? nullptr : out[k].panel == CTR_PLACE_TOP ? bsGpu->appTarget : bsGpu->target;
            int16_t ox = out[k].panel == CTR_PLACE_TOP ? (int16_t) ((r->topW - g->w) >> 1) : 0;
            int16_t pr[4] = { (int16_t) (out[k].clip[0] - ox), out[k].clip[1], (int16_t) (out[k].clip[2] - ox), out[k].clip[3] };
            if (dump && g->control == 0) dpCheckDump(r, d, pt, 1, g->first, k, out[k].panel, pr, g->w, g->h);
#endif
            uint32_t placed = dpPlaceM(r, d, &out[k], out[k].m, DP_M_NEAREST);
            if (placed == DP_EMPTY) {
#ifdef CTRPORT_DRAWCHECK
                st[k] = 2u;
#endif
                continue;
            }
            if (placed != DP_PLACED) {
                got = placed;
                dpGroupFell(r, d, g, DP_GROUP_F_PLACE_REFUSED, "DP_GROUP_PLACE_REFUSED", "a copy's placement, the core's answer", got);
            } else {
                got = dpDrawOwn(r, d, &g->tex, g->rows, source, out[k].alpha);
                if (got != CTR_PLACE_DONE) dpGroupFell(r, d, g, DP_GROUP_F_OWN_REFUSED, "DP_GROUP_OWN_REFUSED", "the copy's quad, the core's answer", got);
            }
            if (got == CTR_PLACE_DONE) g->copies++;
#ifdef CTRPORT_DRAWCHECK
            st[k] = got == CTR_PLACE_DONE ? 1u : 3u;
            if (dump && got == CTR_PLACE_DONE && g->control == 0) dpCheckDump(r, d, pt, 2, g->first, k, out[k].panel, pr, g->w, g->h);
#endif
        }
        if (got == CTR_PLACE_DONE) g->shown++;
        else g->failed++;
    }
    DP_GROUP_RECORD(got, out, st, n, source);
    if (4 > g->logged || (g->runs & 0xFFu) == 0) {
        g->logged++;
        logInfo("drawpath: group run %u (frame %u): mask %u box %d,%d-%d,%d, %u copies from %d,%d-%d,%d: %s; %u runs, %u shown, %u copies, %u empty, %u dropped (a blend with no rule), %u not drawn\n",
                (unsigned) g->runs, (unsigned) dpFrame(d)->epoch, (unsigned) g->mask, (int) g->box[0], (int) g->box[1], (int) g->box[2],
                (int) g->box[3], (unsigned) n, (int) source[0], (int) source[1], (int) source[2], (int) source[3],
                got == CTR_PLACE_DONE ? "shown" : "refused", (unsigned) g->runs, (unsigned) g->shown, (unsigned) g->copies,
                (unsigned) g->empty, (unsigned) g->dropped, (unsigned) g->failed);
    }
    // The box is cleared whatever was shown, so the target holds nothing for the next run.
    uint32_t cleared = dpGroupClear(r, d, g, g->box);
    return got != CTR_PLACE_DONE ? got : cleared;
}

static DP_CODE uint32_t dpGroupPiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr || g->target == nullptr) {
        dpGroupFell(r, d, g, DP_GROUP_F_NO_TARGET, "DP_GROUP_NO_TARGET", g == nullptr ? "no block, bytes" : "no target, tries", g == nullptr ? (uint32_t) sizeof(DpGroup) : g->tried);
        return CTR_PLACE_NO_GROUP;
    }
    // The frame asks for rows the target does not hold.
    int32_t want[2];
    dpGroupRowsOf(dpFrame(d), g->h, want);
    if (g->rows[0] > want[0] || want[1] > g->rows[1]) {
        dpGroupFell(r, d, g, DP_GROUP_F_ROWS_GROWN, "DP_GROUP_ROWS_GROWN", "rows asked past the target's, top and bottom (16 bits each)",
                    (uint32_t) (uint16_t) want[0] << 16 | (uint16_t) want[1]);
        return CTR_PLACE_NO_GROUP;
    }
    // The game's blend for this call has no coverage rule (blending off, a subtract, a copy): refused before anything
    // of it is drawn (the refusal shows the open run first, through `end`).
    if (!dpCoverable(r)) {
        g->noRule++;
        dpGroupFell(r, d, g, DP_GROUP_F_NO_RULE, "DP_GROUP_BLEND_NO_RULE", "the blend word", r->citroBlendAt != 0 ? CITRO_WORD(r->citroBlendAt) : 0u);
        return CTR_PLACE_NO_GROUP;
    }
    uint32_t got;
    if (g->open && (g->mask != p->group || g->want[0] != want[0] || g->want[1] != want[1])) {
        got = dpGroupShow(r, d, g);
        if (got != CTR_PLACE_DONE) return got;
    }
    if (g->fresh) {
        const int16_t whole[4] = { 0, g->rows[0], g->w, g->rows[1] };
        got = dpGroupClear(r, d, g, whole);
        if (got != CTR_PLACE_DONE) return got;
        g->fresh = false;
    }
    // The piece's pixels: its clip (the scissor it is drawn under), inside the draw's ink where that is known (a
    // pixel's margin each way: the sides may be wide, never narrow), and inside the frame's rows (the view's columns):
    // the run's box.
    // The draw's pixels for the copies' test (dpGroupBeyond) are NOT cut to the clip: the composer cuts a group
    // piece's clip to the PC view, so pixels past it are ones the target never gets. A side the bounds give is
    // theirs; a side they do not is the clip's (`wide`), or open (`far`) where the clip meets the frame's edge.
    // A side is saturated before it is narrowed (dpGroupSide); one that is not a number is not given.
    int16_t b[4] = { p->clip[0], p->clip[1], p->clip[2], p->clip[3] };
    int16_t wide[4] = { p->clip[0], p->clip[1], p->clip[2], p->clip[3] };
    uint32_t ink = d->ink;
    for (uint32_t k = 0; 4 > k; k++)
        if ((ink >> k & 1u) != 0 && !dpGroupSide(d->bounds[k], 2 > k, &wide[k])) ink &= ~(1u << k);
    if (wide[0] > b[0]) b[0] = wide[0];
    if (wide[1] > b[1]) b[1] = wide[1];
    if (b[2] > wide[2]) b[2] = wide[2];
    if (b[3] > wide[3]) b[3] = wide[3];
    const int16_t edge[4] = { 0, (int16_t) want[0], g->w, (int16_t) (g->h > want[1] ? want[1] : g->h) };
    const int16_t far[4] = { (ink & 1u) == 0 && edge[0] >= p->clip[0] ? (int16_t) -DP_GROUP_FAR : wide[0],
                             (ink & 2u) == 0 && edge[1] >= p->clip[1] ? (int16_t) -DP_GROUP_FAR : wide[1],
                             (ink & 4u) == 0 && p->clip[2] >= edge[2] ? (int16_t) DP_GROUP_FAR : wide[2],
                             (ink & 8u) == 0 && p->clip[3] >= edge[3] ? (int16_t) DP_GROUP_FAR : wide[3] };
    if (0 > b[0]) b[0] = 0;
    if (want[0] > b[1]) b[1] = (int16_t) want[0];
    if (b[2] > g->w) b[2] = g->w;
    if (b[3] > want[1]) b[3] = (int16_t) want[1];
    // The core's counts before this draw is placed: a second draw of the rows above PC row 0 not made at its first
    // placement, or a blend with no rule, is the run's (a run opened here starts from them).
    uint32_t missWas = d->aboveMiss, badWas = dpCoverageBad(d);
#ifdef CTRPORT_DRAWCHECK
    // The draw check's proof of the clear (drawgroup_check.py's CLEARED, kind 5): the target as it is at a
    // run's start, before its first draw, in the run's arm, over the rows the target's dump at its end holds (every
    // row the frame can show). The controls share the run's clear, so they cannot prove it.
    // Once a draw: a draw whose pieces are all outside the target opens no run, and leaves a proof no run line names
    // (drawgroup_check.py passes it, and says so).
    if (!g->open && g->control == 0 && dpCheckWanted(d) && (g->clearedAt[0] != d->frame.epoch || g->clearedAt[1] != g->seq + 1u)) {
        g->clearedAt[0] = d->frame.epoch;
        g->clearedAt[1] = g->seq + 1u;
        const int16_t shown[4] = { 0, (int16_t) (want[0] - g->rows[0]), g->w, (int16_t) (want[1] - g->rows[0]) };
        dpCheckDump(r, d, g->target, 5, g->seq, 0, CTR_PLACE_GROUP, shown, g->w, (int16_t) (g->rows[1] - g->rows[0]));
    }
#endif
    // The run's layer: the coverage rule. A draw check's control: Original's words (BLACK) or INK's.
    got = dpPlaceOn(r, d, g->target, g->rows, p->clip, g->control == 3 ? 0u : g->control == 4 ? (uint32_t) DP_ON_INK : (uint32_t) DP_ON_COVERAGE);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    if (got != DP_PLACED) {
        dpGroupFell(r, d, g, DP_GROUP_F_PLACE_REFUSED, "DP_GROUP_PLACE_REFUSED", "a run's draw on the target, the core's answer", got);
        return got;
    }
    if (!g->open) {
        g->open = true;
        g->mask = p->group;
        g->want[0] = (int16_t) want[0];
        g->want[1] = (int16_t) want[1];
        g->box[0] = g->box[1] = 0x7FFF;
        g->box[2] = g->box[3] = -0x7FFF;
        g->ink[0] = g->ink[1] = g->far[0] = g->far[1] = 0x7FFF;
        g->ink[2] = g->ink[3] = g->far[2] = g->far[3] = -0x7FFF;
        g->bad = badWas;
        g->aboveAt = missWas;
        g->first = g->seq;
        g->runObject = g->object;
        g->runs++;
        dpOpen(d, DP_GROUP, true);
    }
    // The draw is the run's: its pieces on a panel so far are under the run's picture in the game's order too.
    g->had = true;
    memset(g->after, 0, sizeof(g->after));
    g->last = g->seq;
    if (wide[0] < wide[2] && wide[1] < wide[3]) {
        if (g->ink[0] > wide[0]) g->ink[0] = wide[0];
        if (g->ink[1] > wide[1]) g->ink[1] = wide[1];
        if (wide[2] > g->ink[2]) g->ink[2] = wide[2];
        if (wide[3] > g->ink[3]) g->ink[3] = wide[3];
    }
    if (far[0] < far[2] && far[1] < far[3]) {
        if (g->far[0] > far[0]) g->far[0] = far[0];
        if (g->far[1] > far[1]) g->far[1] = far[1];
        if (far[2] > g->far[2]) g->far[2] = far[2];
        if (far[3] > g->far[3]) g->far[3] = far[3];
    }
    if (b[0] < b[2] && b[1] < b[3]) {
        if (g->box[0] > b[0]) g->box[0] = b[0];
        if (g->box[1] > b[1]) g->box[1] = b[1];
        if (b[2] > g->box[2]) g->box[2] = b[2];
        if (b[3] > g->box[3]) g->box[3] = b[3];
    }
    return CTR_PLACE_EMIT;
}

// At each draw's first bracket: the draw's sequence and object, and, at an interval's first draw while there is no
// target, a try to make it (the core keeps the draw's ink and bounds, which the box reads). An interval starts at an
// epoch below the last one's, or at epoch 1 in another game frame (a held pass keeps its frame and its epoch).
static DP_CODE void dpGroupDraw(CtrRenderer* r, DpState* d, const CtrPlaceDraw* draw) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr) return;
    int32_t room = r->base.runner != nullptr ? r->base.runner->currentRoomIndex : -1;
    int32_t frame = r->base.runner != nullptr ? r->base.runner->frameCount : -1;
    if (g->fellRoom != room) g->fell = 0; // (a new room visit: its fallbacks are said again)
    g->fellRoom = room;
    g->seq = draw->sequence;
    g->object = draw->object;
    g->had = false;
    g->pieces = draw->pieces;
    g->seen = 0;
    // Known to have none: its list says so, or it is given as moves (CtrPlaceDraw.moves: every piece a plain move to a
    // panel, so none is a GROUP piece; m0bfast's draws come so, with no list).
    g->none = g->open && (draw->list != nullptr || draw->moves != nullptr);
    for (uint32_t i = 0; g->none && draw->list != nullptr && draw->pieces > i; i++)
        if (draw->list[i].panel == CTR_PLACE_GROUP && draw->list[i].group == g->mask) g->none = false;
    uint32_t epoch = dpFrame(d)->epoch;
    if (g->interval == 0 || g->epochWas > epoch || (epoch == 1 && g->frameWas != frame)) g->interval++;
    g->epochWas = epoch;
    g->frameWas = frame;
    if (g->target == nullptr && g->triedAt != g->interval && r->inFrame) {
        g->triedAt = g->interval;
        dpGroupMake(r, d, g);
    }
}

// A piece of another kind while a run is open (the core asks before it calls `other`). True: the run stays open, the
// piece is a panel's (a move or a fill to the top or the bottom panel), drawn as it comes; while its draw has no GROUP
// piece of the run's mask its panel rectangle is kept (`after`, dpGroupShow's order test). False: the run ends first:
// so too when the draw is known to have no GROUP piece of the mask (its list says so, or this is its last piece and
// none came), the game's order: the run's picture under every piece of a draw after it.
static DP_CODE bool dpGroupAside(DpState* d, const CtrPlacePiece* p) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr || !g->open || p->panel > CTR_PLACE_BOTTOM || (p->op != CTR_PLACE_TRANSLATE && p->op != CTR_PLACE_FILL)) return false;
    g->seen++;
    if (!g->had && (g->none || g->seen >= g->pieces)) return false;
    int16_t* a = g->after[p->panel];
    if (!g->had && p->clip[0] < p->clip[2] && p->clip[1] < p->clip[3]) {
        if (a[0] >= a[2] || a[1] >= a[3]) {
            memcpy(a, p->clip, sizeof(p->clip));
        } else {
            if (a[0] > p->clip[0]) a[0] = p->clip[0];
            if (a[1] > p->clip[1]) a[1] = p->clip[1];
            if (p->clip[2] > a[2]) a[2] = p->clip[2];
            if (p->clip[3] > a[3]) a[3] = p->clip[3];
        }
    }
    return true;
}

// A draw's end (the core's endDraw): a draw with no GROUP piece of the run's mask ends the open run.
static DP_CODE uint32_t dpGroupDrawEnd(CtrRenderer* r, DpState* d) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr || !g->open || g->had) return CTR_PLACE_DONE;
    return dpGroupShow(r, d, g);
}

// Something else reaches a panel or the application image (a pass, a clear, a draw on a surface, a draw of no pieces,
// a piece that is not a panel's): the open run is shown first.
static DP_CODE uint32_t dpGroupOther(CtrRenderer* r, DpState* d) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr || !g->open) return CTR_PLACE_DONE;
    return dpGroupShow(r, d, g);
}

// The frame's end, or a refusal: the open run is shown. When it cannot be, the frame is missing its picture: it is not
// this backend's whole (`mine` off, so it is never presented as Split's), and the refusal is kept for the core to give
// the producer (dpGroupLostTake: CtrDrawpath_frameRefusal), which ends the interval.
static DP_CODE void dpGroupEnd(CtrRenderer* r, DpState* d) {
    DpGroup* g = dpGroupGet(d);
    if (g == nullptr || !g->open) return;
    uint32_t got = dpGroupShow(r, d, g);
    if (got == CTR_PLACE_DONE) return;
    dpGroupFell(r, d, g, DP_GROUP_F_RUN_LOST_AT_END, "DP_GROUP_RUN_LOST_AT_END", "the run's first draw", g->first);
    if (g->lost == 0) g->lost = got >= CTR_PLACE_NO_GROUP ? got : (uint32_t) CTR_PLACE_NO_GROUP;
    d->mine = false;
}

// The refusal a run met at `end` since the last ask, and none after (the core's, at the frame's end).
static DP_CODE uint32_t dpGroupLostTake(DpState* d) {
    DpGroup* g = (DpGroup*) d->blocks[DP_GROUP];
    if (g == nullptr) return 0;
    uint32_t got = g->lost;
    g->lost = 0;
    return got;
}
