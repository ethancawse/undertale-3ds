// The draw path's replayed pieces (DP_REPLAY; included by ctr_drawpath.inc): a later piece of a call that can be
// made once only (its vertices are consumed: a primitive's end), drawn from the vertices the first piece's call
// emitted, under the later piece's own placement. Stage 1a, the immediate way: the batch that holds the call's
// vertices is drawn under the first piece's placement, the later piece's placement is set, and the same vertex range
// is made the pending batch again, with the texture state it was drawn with, so that it is drawn under the later
// placement exactly where and how a second call's batch would be (the next draw joins it as it would join that one).
// No vertex is written, read or copied, and no blend word is written: only the draw words the batch's own flush writes.
//
// Where it is used. In UNDERTALE no draw reaches this kind: its code never calls draw_primitive_begin or _end (nor
// draw_vertex or vertex_submit), and the primitive's end is the only call the composer's adapter marks as made once.
// DELTARUNE has such calls. So in UNDERTALE this file is exercised by its test arms only (DP_REPLAY_TEST below).
//
// When a range can be drawn again (dpReplayHold), all of these hold, or the piece is refused (CTR_PLACE_NO_REPLAY)
// with nothing of it drawn:
//   - a call of this draw was made (the core's dpCall), and the draw does not extend (ctr_place_piece.h: an extend's
//     geometry is made under each piece, never answered from an earlier piece's vertices);
//   - the vertex ring has not started over since that call began: the core's ring stamp at the call
//     (vertexCount - vertexUsed, which every append keeps and only a start-over changes: CtrRenderer_bs22Ring's rule)
//     is the renderer's now. A start-over (makeVertexRoom, asgRoomSlow, the record's ring paths) is the one way the
//     range's memory is written again before the GPU has read it for the second time, so the replay never reads a
//     recycled range. The other rewinds of vertexCount give back vertices of a call that is still being made (the
//     tower strips' unwritten quads), or drop a repeated additive pass (refused below), or set the range of a held
//     batch while it is drawn and put it back after (inside flushBatch, never between two pieces);
//   - no held run is being emitted (ADD_HOLD_EMITTING: the next batch break holds the pending batch instead of
//     drawing it), and when batches are held (ADD_HOLD_HELD: the additive passes, the fine-sprite runs) the call's
//     range is not empty and every held batch ends before it: the call's vertices are then the pending batch's, not
//     a held pass's (a pass that repeats the held one is dropped, its range given back: empty, as a call that drew
//     nothing would be, so an empty range under a hold is refused);
//   - the pending batch is drawn with no more than its own state (none of flushBatch's special paths: they bind,
//     read or draw other targets, which a placement does not survive);
//   - the call's vertices are the pending batch's tail and drawn in one batch: the batch began at the call's first
//     vertex (the call started it), or it is the batch that was pending when the call was made (the call joined it,
//     nothing flushed since), and then it samples one texture and is no batch of quads, so that a second call, made
//     into a batch of its own, would have drawn the same texture state.
// A primitive's vertices go through reserveVertices only (one texture, no quads, no cull on the CPU), so in the real
// use every case is one of these, and a refusal means a start-over or a hold.
//
// The core's part (DP_REPLAY_CORE, defined before this file is included): DpState's callRing (the ring stamp taken
// with callVertex when a piece answers CTR_PLACE_EMIT), extend (CtrPlaceDraw.extend), onceGame (CtrPlaceDraw.once,
// the game's own: the test key below makes other draws once as well) and the test key's replayAll and replayRing,
// and dpReplayEnd as this kind's frame-end hook. Without it every replay is refused (DP_REPLAY_NO_CALL).
//
// Test arms (DP_REPLAY_TEST(d), settings drawpath_replay; 0 when the core has no key):
//   1  every later piece of a draw on the application image that does not extend is sent here (the core's
//      replayAll): its range is replayed where this file allows it, and a draw the game can call again is called
//      again where it does not (the reason still counted, nothing ends): the replay arm's words against the
//      re-call arm's (drawpath_replay = 0), on real two-piece draws. A replay there also needs the projection the
//      call was made under (a placement that moves only the viewport), because a sprite's or a text's quads are
//      culled on the CPU against it (quadOutsideView), and a primitive's, the real use, are not
//   2  the fixture: 1 with no call made again, and the vertex ring made to start over between the call and its
//      replay (makeVertexRoom, as a draw that needs room does it), before anything of this file looks at the range:
//      every replay with a range must then FAIL, refused with "the ring started over" (the log's replay line), and
//      the interval ends
#ifdef DP_REPLAY_CORE
#define DP_REPLAY_TEST(d) ((d)->replayAll ? ((d)->replayRing ? 2u : 1u) : 0u)
#define DP_REPLAY_GAME(d) ((d)->onceGame != 0)
#else
#define DP_REPLAY_TEST(d) 0u
#define DP_REPLAY_GAME(d) true
#endif

enum {
    DP_REPLAY_NO_CALL,  // no call of the draw was made (or the core keeps no ring stamp)
    DP_REPLAY_EXTEND,   // the draw extends
    DP_REPLAY_RING,     // the vertex ring started over since the call began
    DP_REPLAY_HELD,     // batches are held (additive passes, fine-sprite runs)
    DP_REPLAY_SPECIAL,  // the pending batch draws with more than its own state
    DP_REPLAY_BATCHES,  // the call's vertices are not the pending batch's tail (it drew in more than one batch)
    DP_REPLAY_JOINED,   // it joined a batch of more than one texture, or of quads
    DP_REPLAY_LOST,     // the range is not where it was held when it is drawn again
    DP_REPLAY_VIEW,     // test 1 only: the placement moves the projection the call's quads were culled against
    DP_REPLAY_EMPTY,    // test 1 only: the call put nothing on the ring (a re-callable draw may draw another way)
    DP_REPLAY_WHYS,
};
static const char* const dpReplayWhy[DP_REPLAY_WHYS] = { "no call", "extends", "the ring started over", "held batches",
                                                         "special batch", "more than one batch", "joined batch", "lost",
                                                         "the view moved", "nothing on the ring" };

typedef struct {
    // The range held for dpAgain, and the pending batch's texture state as the call left it.
    bool held;
    uint32_t vertex, ring;       // the call it is of: its first vertex and its ring stamp
    uint32_t start, end;         // the range drawn again
    C3D_Mtx projection;          // the projection the call was made under
    C3D_Tex* tex;
    C3D_Tex* texB;
    C3D_Tex* texes[3];
    uint32_t texCount;
    float tc1[4];
    bool multiOk, plainOnly, quads, quadsAuto;
    // Counts since the last line.
    uint32_t replays, nothing, recalls, why[DP_REPLAY_WHYS], frames;
    uint32_t seen; // the core's frame count when this kind last ended
    uint32_t told; // test 2: the refusals logged one by one
} DpReplay;

static DP_CODE DpReplay* dpReplayBlock(DpState* d) {
    return (DpReplay*) dpBlock(d, DP_REPLAY, sizeof(DpReplay));
}

static DP_CODE uint32_t dpReplayRefuse(DpReplay* b, uint32_t why) {
    if (b != nullptr) {
        b->held = false;
        b->why[why]++;
    }
    return CTR_PLACE_NO_REPLAY;
}

// The ring stamp of the call (the core's, taken when the piece answered CTR_PLACE_EMIT) and whether the draw extends.
// Without both in the core every replay is refused (DP_REPLAY_NO_CALL), as before this kind was built.
#ifdef DP_REPLAY_CORE
static DP_CODE bool dpReplayCall(const DpState* d, uint32_t* ring, bool* extend) {
    *ring = d->callRing;
    *extend = d->extend != 0;
    return d->callVertex != 0xFFFFFFFFu;
}
#else
static DP_CODE bool dpReplayCall(const DpState* d, uint32_t* ring, bool* extend) {
    (void) d;
    *ring = 0;
    *extend = false;
    return false;
}
#endif

// flushBatch's paths that draw with more than the batch's own state.
static DP_CODE bool dpReplaySpecial(CtrRenderer* r) {
    return r->shrink.batchMode != 0 || r->layer.mode == LAYER_OBJECTS || r->layer.mode == LAYER_TILES || r->layer.mode == LAYER_MASKED ||
           prophecyBatches(r) || r->shoujoBands || r->colorMask || r->palSurfPass || r->crtPass != 0;
}

// Holds the last call's vertex range and its batch's texture state, before anything of the later piece changes the
// placement (which draws the batch): 0, or the reason it cannot be drawn again (DP_REPLAY_*).
static DP_CODE uint32_t dpReplayHold(CtrRenderer* r, DpState* d, DpReplay* b) {
    uint32_t vertex, batch, ring;
    bool extend;
    b->held = false;
    dpCall(d, &vertex, &batch);
    if (!dpReplayCall(d, &ring, &extend)) return DP_REPLAY_NO_CALL;
    if (extend) return DP_REPLAY_EXTEND;
    if (r->addHold.mode == ADD_HOLD_EMITTING) return DP_REPLAY_HELD;
    if (dpReplaySpecial(r)) return DP_REPLAY_SPECIAL;
    if (r->vertexCount - r->vertexUsed != ring) return DP_REPLAY_RING;
    if (vertex > r->vertexCount) return DP_REPLAY_BATCHES;
    if (r->addHold.mode == ADD_HOLD_HELD) {
        if (vertex == r->vertexCount) return DP_REPLAY_HELD;
        for (uint32_t k = 0; r->addHold.count > k; k++)
            if (r->addHold.batches[k].start + r->addHold.batches[k].count > vertex) return DP_REPLAY_HELD;
    }
    if (r->vertexCount > vertex) {
        if (r->batchStart == vertex) {
            // The call began the batch.
        } else if (r->batchStart == batch && vertex > batch) {
            if (r->batchTexCount != 1 || r->batchQuads) return DP_REPLAY_JOINED;
        } else {
            return DP_REPLAY_BATCHES;
        }
        if (r->batchTex == nullptr) return DP_REPLAY_BATCHES;
    }
    b->vertex = vertex;
    b->ring = ring;
    b->start = vertex;
    b->end = vertex > r->vertexCount ? vertex : r->vertexCount;
    b->tex = r->batchTex;
    b->texB = r->batchTexB;
    memcpy(b->texes, r->batchTexes, sizeof(b->texes));
    b->texCount = r->batchTexCount;
    memcpy(b->tc1, r->batchTc1, sizeof(b->tc1));
    b->multiOk = r->batchMultiOk;
    b->plainOnly = r->batchPlainOnly;
    b->quads = r->batchQuads;
    b->quadsAuto = r->batchQuadsAuto;
    b->projection = r->projection;
    b->held = true;
    return 0;
}

// ctr_drawpath_emit.h's dpAgain, the immediate way (this file's until the packets of stage 1b): what is batched is
// drawn under the placement before, then the held range is the pending batch again under the placement in force now,
// with the texture state it was drawn with. It is drawn at the next flush, as a second call's batch would be.
static DP_CODE uint32_t dpAgain(CtrRenderer* r, DpState* d) {
    DpReplay* b = dpReplayBlock(d);
    if (b == nullptr || !b->held) return dpReplayRefuse(b, DP_REPLAY_NO_CALL);
    uint32_t vertex, batch;
    dpCall(d, &vertex, &batch);
    // The placement's own steps (a bind, a flush) must not have started the ring over either.
    if (vertex != b->vertex || r->vertexCount - r->vertexUsed != b->ring) return dpReplayRefuse(b, DP_REPLAY_RING);
    flushBatch(r);
    b->held = false;
    if (b->start == b->end) {
        b->nothing++;
        dpNothing(d);
        return CTR_PLACE_DONE;
    }
    if (r->vertexCount != b->end) return dpReplayRefuse(b, DP_REPLAY_LOST);
    r->batchTex = b->tex;
    r->batchTexB = b->texB;
    memcpy(r->batchTexes, b->texes, sizeof(b->texes));
    r->batchTexCount = b->texCount;
    memcpy(r->batchTc1, b->tc1, sizeof(b->tc1));
    r->batchMultiOk = b->multiOk;
    r->batchPlainOnly = b->plainOnly;
    r->batchQuads = b->quads;
    r->batchQuadsAuto = b->quadsAuto;
    r->batchStart = b->start;
    r->vertexCount = b->end;
    b->replays++;
    return CTR_PLACE_DONE;
}

// The piece itself is a plain move (dpKind sends a transform, an alpha, a fill or a group piece to its own kind), so
// whether it can be drawn again is the renderer's state's question, answered by the piece.
static DP_CODE uint32_t dpReplayAsk(const CtrPlacePiece* p, uint32_t once, uint32_t emitted) {
    (void) once;
    (void) emitted;
    return p->op == CTR_PLACE_TRANSLATE ? CTR_PLACE_DONE : CTR_PLACE_NO_REPLAY;
}

// Test 1, for a draw the game can call again: the piece made as the move kind makes it (the producer calls again),
// with the reason it was not replayed counted.
static DP_CODE uint32_t dpReplayRecall(CtrRenderer* r, DpState* d, DpReplay* b, const CtrPlacePiece* p, uint32_t why, bool placed) {
    b->held = false;
    b->why[why]++;
    b->recalls++;
    if (placed) return CTR_PLACE_EMIT;
    uint32_t got = dpPlace(r, d, p, p->m[4], p->m[5]);
    if (got == DP_EMPTY) return CTR_PLACE_DONE;
    return got == DP_PLACED ? CTR_PLACE_EMIT : got;
}

static DP_CODE uint32_t dpReplayPiece(CtrRenderer* r, DpState* d, const CtrPlacePiece* p) {
    DpReplay* b = dpReplayBlock(d);
    if (b == nullptr) return CTR_PLACE_NO_REPLAY;
    uint32_t test = DP_REPLAY_TEST(d);
    bool recall = test == 1 && !DP_REPLAY_GAME(d);
    // The fixture (test 2): the ring starts over here, the pending batch drawn first as at any start-over.
    if (test == 2 && r->inFrame) makeVertexRoom(r, VERTEX_CAPACITY);
    uint32_t why = dpReplayHold(r, d, b);
    if (why != 0 && test == 2 && 16u > b->told) {
        b->told++;
        logInfo("drawpath: replay refused (test 2, the ring started over first): %s\n", dpReplayWhy[why]);
    }
    if (why != 0) return recall ? dpReplayRecall(r, d, b, p, why, false) : dpReplayRefuse(b, why);
    if (test == 2) logInfo("drawpath: replay NOT refused under test 2 (the ring started over first): FAIL\n");
    uint32_t got = dpPlace(r, d, p, p->m[4], p->m[5]);
    if (got == DP_EMPTY) {
        // Nothing of the piece is on its panel: the batch is drawn under the first placement as it would be anyway.
        b->held = false;
        return CTR_PLACE_DONE;
    }
    if (got != DP_PLACED) {
        b->held = false;
        return got;
    }
    if (recall && !dpSame(&r->projection, &b->projection, sizeof(C3D_Mtx) / 4u)) return dpReplayRecall(r, d, b, p, DP_REPLAY_VIEW, true);
    if (recall && b->start == b->end) return dpReplayRecall(r, d, b, p, DP_REPLAY_EMPTY, true);
    uint32_t done = dpAgain(r, d);
    if (done == CTR_PLACE_NO_REPLAY && recall) {
        // Counted by dpAgain; the placement is set, so the producer's call is made under it.
        b->recalls++;
        return CTR_PLACE_EMIT;
    }
    return done;
}

// At an interval's end (a refusal) and the frame's: nothing is held past it, and now and then a line with what was
// replayed and why a piece was not. Frames are counted once each, however many intervals they end. (Unused while
// the core has no table entry for it.)
__attribute__((unused)) static DP_CODE void dpReplayEnd(CtrRenderer* r, DpState* d) {
    (void) r;
    DpReplay* b = (DpReplay*) d->blocks[DP_REPLAY];
    if (b == nullptr) return;
    b->held = false;
    if (b->seen != d->frames) {
        b->seen = d->frames;
        b->frames++;
    }
    if (256u > b->frames) return;
    uint32_t refused = 0;
    for (uint32_t k = 0; DP_REPLAY_WHYS > k; k++) refused += b->why[k];
    if (b->replays != 0 || b->nothing != 0 || refused != 0) {
        logInfo("drawpath: replay: %u frames: %u ranges drawn again, %u calls that drew nothing, %u called again (test 1); not replayed: %s %u, %s %u, %s %u, %s %u, %s %u, %s %u, %s %u, %s %u, %s %u, %s %u (test %u)\n",
                (unsigned) b->frames, (unsigned) b->replays, (unsigned) b->nothing, (unsigned) b->recalls, dpReplayWhy[0], (unsigned) b->why[0],
                dpReplayWhy[1], (unsigned) b->why[1], dpReplayWhy[2], (unsigned) b->why[2], dpReplayWhy[3], (unsigned) b->why[3], dpReplayWhy[4],
                (unsigned) b->why[4], dpReplayWhy[5], (unsigned) b->why[5], dpReplayWhy[6], (unsigned) b->why[6], dpReplayWhy[7],
                (unsigned) b->why[7], dpReplayWhy[8], (unsigned) b->why[8], dpReplayWhy[9], (unsigned) b->why[9], (unsigned) DP_REPLAY_TEST(d));
    }
    b->frames = b->replays = b->nothing = b->recalls = 0;
    memset(b->why, 0, sizeof(b->why));
}
