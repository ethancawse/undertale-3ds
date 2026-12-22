// The draw path's faded pieces (DP_ALPHA; included by ctr_drawpath.inc): a piece drawn with the call's own alpha
// times the piece's, under 255 (a `per_draw` plane's copy as it fades: compose.h, "Alpha").
//
// The alpha is the call's: a draw's alpha becomes its vertex colours' alpha through the table's entries, after PC's
// own byte (the alpha byte stubs), and Smart's premultiplied corners and some entries' choice of path read it too. A
// backend holds none of that once the call is made, so no edit of what the call emitted, and no texture combiner or
// blend constant, gives the words the entry writes for the call at the faded alpha. The producer makes the call at
// that alpha instead (CTR_PLACE_ALPHA_CALL): this kind places such a piece exactly as a move does, and the call as
// made is the draw. A piece under 255 without the flag is refused, never drawn at the game's alpha.
//
// A later piece of a call that can be made once has no call of its own to make at its alpha: refused too (NO_REPLAY).
//
// Each fallback is logged by name:
//   DP_ALPHA_PLACE_REFUSED  the core refused to place the piece (dpPlace: a move the projection would carry, a clip it
//                           cannot cut to).
//   DP_ALPHA_NO_CALL        the kind's ask refused a piece under 255 without CTR_PLACE_ALPHA_CALL (the producer
//                           cannot make the call at the piece's alpha): CTR_PLACE_NO_ALPHA.
//   DP_ALPHA_LATER_PIECE    the ask refused a later piece of a call made once: CTR_PLACE_NO_REPLAY, as the group kind
//                           answers the same case.
// Each is the piece's refusal (the producer's line "refused a piece (<reason>)" follows, naming neither the kind nor
// the fallback), and a warning line here once a room visit (the group kind's rule):
//   FALLBACK <NAME> first at frame N (room R, epoch E, draw path alpha kind, unexpected: <detail> <value>)
// The ask's two are said by the core for it (dpAskLive), on the live way only (the producer's compare mode falls back
// from nothing). Each is also counted every time it fires, and the counts since the last said with the draw path's
// own (dpAlphaCounts): "drawpath: alpha fallbacks: NAME n, NAME n" (the names that fired).
// The full sprite adapter supplies CTR_PLACE_ALPHA_CALL for the composer's faded panel sprites. Other draw kinds
// still need their own alpha-aware entry before they can supply it.
enum { DP_ALPHA_F_PLACE_REFUSED, DP_ALPHA_F_NO_CALL, DP_ALPHA_F_LATER_PIECE, DP_ALPHA_F_NAMES };
static const char* const dpAlphaFellNames[DP_ALPHA_F_NAMES] = { "DP_ALPHA_PLACE_REFUSED", "DP_ALPHA_NO_CALL", "DP_ALPHA_LATER_PIECE" };

typedef struct {
    uint32_t fell;    // the fallbacks said in this room visit (DP_ALPHA_F_*), by bit
    int32_t fellRoom; // the runner's room at the last refusal
    uint32_t count[DP_ALPHA_F_NAMES]; // each one's firings since the counts were last said (dpAlphaCounts)
} DpAlpha;

// The counts since they were last said, by name, when any fired (at the draw path's summary; a block never made is
// not made here).
static DP_CODE void dpAlphaCounts(DpState* d) {
    DpAlpha* a = (DpAlpha*) d->blocks[DP_ALPHA];
    if (a == nullptr) return;
    char line[160];
    int used = 0;
    for (uint32_t k = 0; DP_ALPHA_F_NAMES > k; k++) {
        if (a->count[k] != 0)
            used += snprintf(line + used, sizeof(line) - (size_t) used, " %s %u,", dpAlphaFellNames[k], (unsigned) a->count[k]);
    }
    if (used == 0) return;
    line[used - 1] = 0;
    logWarn("drawpath: alpha fallbacks:%s\n", line);
    memset(a->count, 0, sizeof(a->count));
}

// A fallback of this kind fires: counted, and its line once a room visit.
static DP_CODE void dpAlphaFell(const CtrRenderer* r, DpState* d, uint32_t bit, const char* detail, uint32_t value) {
    DpAlpha* a = (DpAlpha*) dpBlock(d, DP_ALPHA, sizeof(DpAlpha));
    const Runner* runner = r->base.runner;
    int32_t room = runner != nullptr ? runner->currentRoomIndex : -1;
    if (a != nullptr) {
        if (a->fellRoom != room) a->fell = 0; // (a new room visit)
        a->fellRoom = room;
        a->count[bit]++;
        if ((a->fell >> bit & 1u) != 0) return;
        a->fell |= 1u << bit;
    }
    logWarn("FALLBACK %s first at frame %d (room %d, epoch %u, draw path alpha kind, unexpected: %s %u)\n", dpAlphaFellNames[bit],
            runner != nullptr ? (int) runner->frameCount : -1, (int) room, (unsigned) dpFrame(d)->epoch, detail, (unsigned) value);
}

// The ask refused a piece (on the live way, dpAskLive): its name. Any code but the ask's two is said as
// DP_ALPHA_NO_CALL with its value, never dropped.
static DP_CODE void dpAlphaAskFell(const CtrRenderer* r, DpState* d, uint32_t why) {
    dpAlphaFell(r, d, why == CTR_PLACE_NO_REPLAY ? DP_ALPHA_F_LATER_PIECE : DP_ALPHA_F_NO_CALL, "the ask's refusal", why);
}

static DP_CODE uint32_t dpAlphaAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    if ((p->flags & CTR_PLACE_ALPHA_CALL) == 0) return CTR_PLACE_NO_ALPHA;
    if (once != 0 && emitted != 0) return CTR_PLACE_NO_REPLAY;
    return CTR_PLACE_DONE;
}

static DP_CODE uint32_t dpAlphaPiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    uint32_t got = dpPlace(r, d, p, p->m[4], p->m[5]);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    if (got == DP_PLACED) return CTR_PLACE_EMIT;
    dpAlphaFell(r, d, DP_ALPHA_F_PLACE_REFUSED, "the core's answer", got);
    return got;
}
