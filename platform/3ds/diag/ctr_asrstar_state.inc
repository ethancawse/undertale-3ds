// Presentation state for the Star Blazing meteor children. Birth identities are
// removed on native destruction or object change; the arcs contain no VM state.
enum { ASR_ROOM = 306, ASR_GROUP = 255 };
static inline bool asrInBattle(int32_t room, int32_t group, bool split) {
    return split && room == ASR_ROOM && group == ASR_GROUP;
}

enum { ASR_BIRTHS = 256, ASR_ARCS = 64, ASR_MAX_AGE = 180 };
typedef struct {
    uint32_t outsideId, id;
    int32_t eventType, eventSubtype;
    bool receipt, destroyed, current, self, owner;
} AsrDestroySite;

static inline bool asrOwnDestroy(AsrDestroySite site) {
    return site.receipt && site.outsideId == site.id && site.destroyed && site.current && site.self &&
           site.owner && site.eventType == EVENT_OTHER && site.eventSubtype == OTHER_OUTSIDE_ROOM;
}

static inline bool asrRising(bool visible, int32_t sprite, float alpha, float vy, float y, float x, int32_t width) {
    return visible && sprite >= 0 && alpha > 0 && vy < 0 && y < 0 && x >= 0 && x < width;
}
typedef struct {
    float x, y, vy, speed, direction, accel, spin;
    float angle, image, imageStep, xscale, yscale, alpha;
    uint32_t blend, id;
    int32_t sprite, depth, step, first;
    bool hard, sawTop, done;
} AsrStarArc;
typedef struct {
    AsrStarArc arc;
    uint32_t id;
    int32_t step, outsideStep;
    bool own, stream;
} AsrStarExit;
typedef struct {
    uint32_t births[ASR_BIRTHS]; // Native birth IDs are nonzero and monotonic until the runner resets.
    AsrStarArc arcs[ASR_ARCS];
    uint32_t count;
    bool active;
} AsrStarState;
enum { ASR_OFF, ASR_UNSEEN, ASR_OWNER, ASR_STEP, ASR_STREAM, ASR_NOT_RISING, ASR_FULL, ASR_TAKEN };
ASR_CODE void asrScope(AsrStarState* s, bool active) {
    if (s->active == active) return;
    if (!active) {
        memset(s->births, 0, sizeof s->births);
        s->count = 0;
    }
    s->active = active;
}

ASR_CODE bool asrBirth(AsrStarState* s, uint32_t id) {
    if (!s->active) return false;
    for (uint32_t i = 0; i < ASR_BIRTHS; ++i) {
        if (s->births[i] == 0) {
            s->births[i] = id;
            return true;
        }
    }
    return false;
}

ASR_CODE bool asrForget(AsrStarState* s, uint32_t id) {
    for (uint32_t i = 0; i < ASR_BIRTHS; ++i) {
        if (s->births[i] == id) {
            s->births[i] = 0;
            return true;
        }
    }
    return false;
}

ASR_CODE uint32_t asrTake(AsrStarState* s, const AsrStarExit* e) {
    if (!s->active) return ASR_OFF;
    if (!asrForget(s, e->id)) return ASR_UNSEEN;
    if (!e->own) return ASR_OWNER;
    if (e->outsideStep != e->step) return ASR_STEP;
    if (!e->stream) return ASR_STREAM;
    if (!(e->arc.vy < 0 && e->arc.y < 0)) return ASR_NOT_RISING;
    if (s->count == ASR_ARCS) return ASR_FULL;
    uint32_t at = s->count++;
    while (at > 0 && e->arc.depth > s->arcs[at - 1].depth) {
        s->arcs[at] = s->arcs[at - 1];
        --at;
    }
    AsrStarArc* a = &s->arcs[at];
    *a = e->arc;
    a->step = e->step + 1; // Outside Room is after motion, before Step increments the runner counter.
    a->first = a->step;
    a->id = e->id;
    return ASR_TAKEN;
}

ASR_CODE void asrAdvance(AsrStarState* s, int32_t draw, void (*expired)(uint32_t id, int32_t draw)) {
    uint32_t keep = 0;
    for (uint32_t i = 0; i < s->count; ++i) {
        AsrStarArc* a = &s->arcs[i];
        if (a->done) continue;
        if (draw - a->first > ASR_MAX_AGE) {
            expired(a->id, draw);
            continue;
        }
        while (a->step < draw) {
            if (a->hard) {
                a->direction += 1.5f;
                if (a->direction >= 360.0f) a->direction -= 360.0f;
            }
            a->speed += a->accel;
            float vx;
            asrComponents(a->speed, a->direction, &vx, &a->vy);
            a->x += vx;
            a->y += a->vy;
            a->angle += a->spin;
            a->image += a->imageStep;
            a->step++;
            if (a->y >= 0 && a->vy >= 0) break;
        }
        // A transient empty Top clip (even at the apex) is not a terminal event.
        if (a->y >= 0 && a->vy >= 0) continue;
        if (keep != i) s->arcs[keep] = *a;
        keep++;
    }
    s->count = keep;
}

// Filter before submitting any geometry, not after deriving the draw's mask.
ASR_CODE bool asrTopOnly(ComposeResolved* resolved) {
    for (uint32_t i = 0; i < resolved->count; ++i) {
        if (resolved->pieces[i].panel != COMPOSE_PANEL_TOP) continue;
        resolved->own[0] = resolved->pieces[i];
        resolved->pieces = resolved->own;
        resolved->count = 1;
        return true;
    }
    return false;
}
