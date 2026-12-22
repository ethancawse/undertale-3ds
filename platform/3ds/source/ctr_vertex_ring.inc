// The bound queue is only rebound to a new recording on the main thread.
// A taken-back view still references its own recording's vertices.
static uint32_t vertexSpanLimit(uint32_t at, uint32_t limit, uint32_t start, uint32_t end) {
    if (end <= at || start >= end || start >= limit) return limit;
    return start < at ? at : start;
}

static CTR_VERTEX_RING_CODE void vertexRingLimit(CtrRenderer* r, uint32_t at, uint32_t count, uint32_t ownLimit, CtrVertexSite site) {
    CtrVertexRing* ring = &r->ring;
    uint32_t limits[3];
    unsigned potential = 0, overlap = 0;
    for (unsigned q = 0; q < 3; q++) {
        const CtrVertexSpan* s = &ring->span[q];
        uint32_t lim = ownLimit;
        // The current slot is excluded: nothing here moves the cursor back into this recording's own span. UT Old's K
        // runs a prefix of it on the GPU early, which reads only behind the cursor; reusing the span takes a synchronous
        // restart, which drains the GPU, K's view included. DELTARUNE New's kick has its own ring (vine_new_retain.inc).
        if (q != ring->slot) {
            if (s->highEnd) lim = vertexSpanLimit(at, lim, s->start, s->highEnd);
            lim = vertexSpanLimit(at, lim, s->highEnd ? 0 : s->start, s->end);
        }
        limits[q] = lim;
        if (lim < ownLimit) potential |= 1u << q;
        if (at + count > lim) overlap |= 1u << q;
    }
    unsigned readers = potential ? CtrGpu_vertexReaders(overlap, site) & potential : 0;
    uint32_t limit = ownLimit;
    for (unsigned q = 0; q < 3; q++)
        if ((readers & (1u << q)) && limits[q] < limit) limit = limits[q];
    r->vertexLimit = limit;
    ring->limited = limit < ownLimit;
}

static CTR_VERTEX_RING_CODE void vertexRingBegin(CtrRenderer* r) {
    CtrVertexRing* ring = &r->ring;
    ring->span[ring->slot].end = r->vertexCount;
    ring->slot = CtrGpu_vertexSlot();
    ring->span[ring->slot] = (CtrVertexSpan){.start = r->vertexCount};
    r->frameVertexStart = r->vertexCount;
    vertexRingLimit(r, r->vertexCount, 0, VERTEX_CAPACITY, CTR_VERTEX_BATCH);
}

static CTR_VERTEX_RING_CODE bool vertexRingExtend(CtrRenderer* r, uint32_t count, CtrVertexSite site) {
    if (!r->ring.limited) return false;
    uint32_t ownLimit = r->ring.span[r->ring.slot].highEnd ? r->frameVertexStart : VERTEX_CAPACITY;
    if (r->vertexCount + count > ownLimit) return false;
    vertexRingLimit(r, r->vertexCount, count, ownLimit, site);
    return true;
}

static bool vertexRingCanWrap(const CtrRenderer* r, uint32_t count) {
    return !r->ring.span[r->ring.slot].highEnd && (r->ring.limited || r->vertexLimit == VERTEX_CAPACITY)
           && count <= r->frameVertexStart;
}

static CTR_VERTEX_RING_CODE void vertexRingWrap(CtrRenderer* r, uint32_t count, CtrVertexSite site) {
    r->ring.span[r->ring.slot].highEnd = r->vertexCount;
    vertexRingLimit(r, 0, count, r->frameVertexStart, site);
}

#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_TWOCAM) && defined(CTRPORT_M0B) // (ctr_neonx.h's NEONX_ACTIVE)
// Neon-X (its helper compiles the replay separately; ctr_neonx_render.inc): the frame so far has run, nothing has reset
// the cursor yet, and the next piece will overwrite the ring's start. A marked G95 skull head whose range is under way
// reads its own slots here; any other start-over returns at once.
#define CTR_RING_NX_RETIRE 1
void CtrNeonX_retireRestart(const Renderer* renderer);
#endif
static void vertexRingRestart(CtrRenderer* r) {
#ifdef CTR_RING_NX_RETIRE
    CtrNeonX_retireRestart(&r->base);
#endif
    r->ring.span[r->ring.slot] = (CtrVertexSpan){0};
    r->ring.limited = false;
    r->frameVertexStart = 0;
    r->vertexLimit = VERTEX_CAPACITY;
}
