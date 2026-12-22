// The two-camera Split's specials (twocamspec.h): the composed frame's placement table as camera answers, and one
// draw's answer. No game data. Built for the host tests as for the console, where it is late text's .text_twocamspec
// (the section reserved for special draw placement).
//
// Build: -fno-fast-math -ffp-contract=off, as compose.c: the landing test below is the composer's cull
// (compose_cull.h), statement for statement, and a contracted form can put a box's edge on the other side of a clip's.
#include "twocamspec.h"
#include "compose/compose_pack.h"
#include "twocam_bss.h"

#include <stddef.h>
#include <string.h>

#if defined(__FAST_MATH__)
#error "twocamspec.c needs -fno-fast-math -ffp-contract=off: its landing test is the composer's cull, exactly"
#endif

#if defined(__GNUC__) && defined(__3DS__)
#define TWOCAMSPEC_CODE __attribute__((noinline, section(".text_twocamspec")))
// (a reaction child's ask, exfuse5198: after both draw bodies, so that no hot code moves; plain_s.cmake, late_reserve.ld)
#define TWOCAMSPEC_REACT_CODE __attribute__((noinline, cold, section(".post_hot.text.neonxreact")))
#else
#define TWOCAMSPEC_CODE
#define TWOCAMSPEC_REACT_CODE
#endif

static inline bool tcsEmpty(const int16_t clip[4]) {
    return !(clip[0] < clip[2] && clip[1] < clip[3]);
}

// A plane the PC view never reaches: none of the view's 320 by 240 pixels, at the plane's offset, is in its clip (the
// tall arena's piece under the hinge at a one-panel place, which shows only a draw under PC row 240 + the hinge).
static inline bool tcsOffView(const TwoCamDrawAnswer* a, uint32_t k) {
    int32_t x0 = a->dx[k] > a->clip[k][0] ? a->dx[k] : a->clip[k][0], x1 = a->dx[k] + 320 < a->clip[k][2] ? a->dx[k] + 320 : a->clip[k][2];
    int32_t y0 = a->dy[k] > a->clip[k][1] ? a->dy[k] : a->clip[k][1], y1 = a->dy[k] + 240 < a->clip[k][3] ? a->dy[k] + 240 : a->clip[k][3];
    return !(x0 < x1 && y0 < y1);
}

// The camera of `pair` slot i as a draw of answer `a` has it: its panel, offset and clip, the overrides applied.
typedef struct {
    int32_t panel, dx, dy;
    const int16_t* clip;
} TcsPlace;
static inline TcsPlace tcsPlace(const TwoCamPair* pair, const TwoCamDrawAnswer* a, uint32_t i) {
    const TwoCamCamera* c = &pair->cam[i];
    TcsPlace p;
    bool moved = (a->moved >> i & 1u) != 0;
    p.panel = moved ? a->panel[i] : c->panel;
    p.dx = moved ? a->dx[i] : c->dx;
    p.dy = moved ? a->dy[i] : c->dy;
    p.clip = (a->clipped >> i & 1u) ? a->clip[i] : c->clip;
    return p;
}

// The answer of a draw that goes the per-draw route.
static inline void tcsRouted(TwoCamDrawAnswer* a) {
    a->mask = a->clipped = a->moved = 0;
    a->fill = 0;
    a->route = 1;
}

// One placement's answer from its pieces this frame, each camera slot a plane of its own (the panel, offset and clip
// its pieces have), in piece order: no camera of the frame's set is named yet (tcsSeat does that). Returns its
// TWOCAMSPEC_ROUTE_* class: not CAMERAS when a piece is one no camera can show (the first such piece's class), and
// the answer is then the per-draw route's.
TWOCAMSPEC_CODE static uint32_t tcsAnswer(TwoCamSpecFrame* s, uint32_t place) {
    const ComposeFrame* f = s->frame;
    const ComposePlacement* pl = &f->placements[place];
    TwoCamSpecAnswer* sa = &s->answer[place];
    TwoCamDrawAnswer* a = &sa->answer;
    uint32_t route = TWOCAMSPEC_ROUTE_CAMERAS;
    memset(sa, 0, sizeof *sa);
    memset(a->alpha, 255, sizeof a->alpha);
    for (uint32_t k = 0; pl->count > k && route == TWOCAMSPEC_ROUTE_CAMERAS; k++) {
        const ComposePiece* p = &f->pieces[pl->first + k];
        if (p->panel >= COMPOSE_PANELS) {
            route = TWOCAMSPEC_ROUTE_GROUP;
            break;
        }
        if (p->flags & COMPOSE_PIECE_REPEAT) {
            route = TWOCAMSPEC_ROUTE_REPEAT;
            break;
        }
        if (p->flags & COMPOSE_PIECE_SEAM_MIRROR) {
            route = TWOCAMSPEC_ROUTE_MIRROR;
            break;
        }
        if (p->op != COMPOSE_OP_TRANSLATE && p->op != COMPOSE_OP_FILL) {
            route = TWOCAMSPEC_ROUTE_PASS;
            break;
        }
        int16_t clip[4] = {p->clipRect.x0, p->clipRect.y0, p->clipRect.x1, p->clipRect.y1};
        bool fill = p->op == COMPOSE_OP_FILL;
        bool gated = (p->flags & COMPOSE_PIECE_GATED) != 0, lands = (p->flags & COMPOSE_PIECE_LANDS) != 0;
        // A fill colours exactly its clip, whatever the call's geometry: its plane is the panel's game rectangle at no
        // vertical offset (where a call that covers the view covers it), and its fill bit is set.
        int32_t dx = fill ? f->window[p->panel].game.x0 : (int32_t) p->dx, dy = fill ? 0 : (int32_t) p->dy;
        if (!fill && ((float) dx != p->dx || (float) dy != p->dy || dx < -32768 || dx > 32767 || dy < -32768 || dy > 32767)) {
            route = TWOCAMSPEC_ROUTE_FRACTION;
            break;
        }
        if (tcsEmpty(clip)) continue; // the piece shows nothing this frame (and nothing lands on it)
        // Its plane. Two pieces of the placement at one place whose rows meet are one plane (a cut band and the rows
        // under it); never a piece of a hazard's latch, whose first row is the landing test's.
        int32_t slot = -1;
        for (uint32_t i = 0; sa->count > i && slot < 0 && !gated && !lands; i++) {
            uint32_t have = 1u << i;
            if (((sa->gated | sa->lands) & have) || ((a->fill & have) != 0) != fill || a->alpha[i] != p->alpha) continue;
            if (a->panel[i] != p->panel || a->dx[i] != dx || a->dy[i] != dy || a->clip[i][0] != clip[0] || a->clip[i][2] != clip[2] ||
                clip[1] > a->clip[i][3] || clip[3] < a->clip[i][1])
                continue;
            if (a->clip[i][1] < clip[1]) clip[1] = a->clip[i][1];
            if (a->clip[i][3] > clip[3]) clip[3] = a->clip[i][3];
            slot = (int32_t) i;
        }
        if (slot < 0 && TWOCAMSPEC_PLACE_PLANES > sa->count) slot = (int32_t) sa->count++;
        if (slot < 0) {
            route = TWOCAMSPEC_ROUTE_WIDE;
            break;
        }
        uint32_t bit = 1u << slot;
        a->mask |= (uint8_t) bit;
        a->panel[slot] = (uint8_t) p->panel;
        a->dx[slot] = (int16_t) dx;
        a->dy[slot] = (int16_t) dy;
        memcpy(a->clip[slot], clip, sizeof clip);
        a->alpha[slot] = p->alpha;
        if (fill) a->fill |= (uint8_t) bit;
        if (gated) sa->gated |= (uint8_t) bit;
        if (lands) sa->lands |= (uint8_t) bit;
    }
    if (route != TWOCAMSPEC_ROUTE_CAMERAS) {
        memset(sa, 0, sizeof *sa);
        memset(a->alpha, 255, sizeof a->alpha);
        tcsRouted(a);
        sa->route = (uint8_t) route;
    }
    return route;
}

// A placement's planes on the frame's cameras. A plane that is one of the cameras (its panel, offset and clip) is
// that camera as it is: no override, and a draw whose planes all are goes through the set by its mask alone, at a
// camera draw's cost. Any other plane takes a free camera and gives what differs for the draw alone: its clip
// (clipped), its panel and offset (moved). The planes that are cameras are seated first, so none of them is taken
// for another plane's override.
TWOCAMSPEC_CODE static void tcsSeat(const TwoCamPair* pair, TwoCamSpecAnswer* sa) {
    const TwoCamSpecAnswer in = *sa;
    const TwoCamDrawAnswer* b = &in.answer;
    TwoCamDrawAnswer* a = &sa->answer;
    uint32_t left = b->mask, taken = 0;
    if (in.route != TWOCAMSPEC_ROUTE_CAMERAS || left == 0) return;
    memset(sa, 0, sizeof *sa);
    memset(a->alpha, 255, sizeof a->alpha);
    sa->count = in.count;
    // The camera that is the plane; the one at its place (its clip differs); the top or bottom camera of its panel;
    // EXTRA; any.
    for (uint32_t pass = 0; 5 > pass && left != 0; pass++) {
        for (uint32_t k = 0; TWOCAM_MAX > k; k++) {
            if (!(left >> k & 1u)) continue;
            for (uint32_t i = 0; TWOCAM_MAX > i; i++) {
                if (taken >> i & 1u) continue;
                const TwoCamCamera* c = &pair->cam[i];
                bool on = pair->count > i && c->on;
                bool at = on && c->panel == b->panel[k] && c->dx == b->dx[k] && c->dy == b->dy[k];
                if (!(pass == 0 ? at && memcmp(c->clip, b->clip[k], sizeof c->clip) == 0
                      : pass == 1 ? at
                      : pass == 2 ? i == b->panel[k]
                      : pass == 3 ? i == TWOCAM_EXTRA
                      : true))
                    continue;
                uint32_t bit = 1u << i;
                taken |= bit;
                left &= ~(1u << k);
                a->mask |= (uint8_t) bit;
                a->panel[i] = b->panel[k];
                a->dx[i] = b->dx[k];
                a->dy[i] = b->dy[k];
                memcpy(a->clip[i], b->clip[k], sizeof a->clip[i]);
                a->alpha[i] = b->alpha[k];
                // A camera that is off has no place of its own: the answer gives all of it.
                if (!on || c->panel != b->panel[k] || c->dx != b->dx[k] || c->dy != b->dy[k]) a->moved |= (uint8_t) bit;
                if (!on || memcmp(c->clip, b->clip[k], sizeof c->clip) != 0) a->clipped |= (uint8_t) bit;
                if (b->fill >> k & 1u) a->fill |= (uint8_t) bit;
                if (in.gated >> k & 1u) sa->gated |= (uint8_t) bit;
                if (in.lands >> k & 1u) sa->lands |= (uint8_t) bit;
                break;
            }
        }
    }
}

// The frame's cameras: planes of the frame's own placements, at most the cap (s->cap: 3, or a lab build's up to
// TWOCAM_MAX). Planes of one panel, offset and clip are one camera. The set that comes in (`s->base`,
// TwoCam_fromPlace's) splits PC's rows between the panels at the line, and the composer's pieces do not: the arena's
// piece is the bottom panel whole, the enemy's the top panel to its last row, a box's top part the top panel to the
// lift. With that set almost every draw's piece has a clip of its own and is drawn piece by piece (436,760 of
// 444,822 Asgore draws). With planes for cameras the same draw is its cameras' mask.
//
// Which planes: the cap's count that the most draws of the frame before had all their planes among (a placement counts
// when every plane of it is a translation at full alpha). Only that count is the frame before's. The planes are this
// frame's pieces, and every answer is seated on the cameras chosen here (tcsSeat): a placement that moved, or one
// that is new this frame, is the cameras' where its planes are cameras and has its overrides where they are not,
// never the place a camera had a frame ago. Without a count (a scene's first frame) every placement counts, the ones
// at the incoming cameras' places twice. No plane: the incoming set stays.
// Distinct planes weighed (a placement with a plane past them is not counted). Every set of the cap's size is weighed:
// 220 of three at most, 792 of five; a few when only the placements the frame before drew count.
//
// A plane the PC view never reaches (tcsOffView) is a camera only where its placement had such a plane the frame
// before too (s->offView). The frame before's count was of draws at a place the view reached, and says nothing of a
// plane that shows none of the view: Asriel's arena on the cut to the one-panel place, counted at rest, would make
// its piece under the hinge a camera no draw of the frame goes to. Where the placement stays there (Asriel's farewell:
// the arena is under PC row 240 on every frame) its draws keep their mask. The draws of the placement have the plane
// either way, each by its own answer (tcsSeat): no pixel moves.
#define TCS_PLANES 12
TWOCAMSPEC_CODE static void tcsCameras(TwoCamSpecFrame* s, TwoCamPair* pair, uint32_t rows) {
    const ComposeFrame* f = s->frame;
    TwoCamCamera plane[TCS_PLANES];
    uint16_t sets[COMPOSE_MAX_PLACEMENTS], weights[COMPOSE_MAX_PLACEMENTS];
    uint32_t n = 0, counted = 0, seen = 0, off = 0;
    s->planes = 0;
    for (uint32_t p = 0; f->placementCount > p; p++) {
        if (rows >> p & 1u) seen |= s->seen[p];
    }
    for (uint32_t p = 0; f->placementCount > p; p++) {
        const TwoCamSpecAnswer* sa = &s->answer[p];
        const TwoCamDrawAnswer* a = &sa->answer;
        if (!(rows >> p & 1u) || sa->route != TWOCAMSPEC_ROUTE_CAMERAS || a->fill != 0 || sa->count == 0) continue;
        for (uint32_t k = 0; sa->count > k; k++) {
            if (tcsOffView(a, k)) off |= 1u << p;
        }
        if (seen != 0 && s->seen[p] == 0) continue;
        uint32_t set = 0, before = n;
        bool fits = true, atBase = true;
        for (uint32_t k = 0; sa->count > k && fits; k++) {
            if (tcsOffView(a, k) && !(s->offView >> p & 1u)) continue;
            uint32_t i = 0;
            while (n > i && !(plane[i].panel == a->panel[k] && plane[i].dx == a->dx[k] && plane[i].dy == a->dy[k] &&
                              memcmp(plane[i].clip, a->clip[k], sizeof plane[i].clip) == 0))
                i++;
            if (a->alpha[k] != 255 || (i == n && n == TCS_PLANES)) {
                fits = false;
                break;
            }
            if (i == n) {
                plane[n].on = 1;
                plane[n].panel = a->panel[k];
                plane[n].dx = a->dx[k];
                plane[n].dy = a->dy[k];
                memcpy(plane[n].clip, a->clip[k], sizeof plane[n].clip);
                n++;
            }
            set |= 1u << i;
            bool base = false;
            for (uint32_t c = 0; s->base.count > c && TWOCAM_MAX > c && !base; c++) {
                const TwoCamCamera* b = &s->base.cam[c];
                base = b->on && b->panel == a->panel[k] && b->dx == a->dx[k] && b->dy == a->dy[k];
            }
            atBase &= base;
        }
        if (!fits || set == 0) {
            n = before; // (the planes it added are the list's last, and no other placement's yet)
            continue;
        }
        sets[counted] = (uint16_t) set;
        weights[counted] = (uint16_t) (seen != 0 ? s->seen[p] : atBase ? 2u : 1u);
        counted++;
    }
    s->offView = off;
    if (n == 0) return;
    uint32_t cap = s->cap >= 3 && s->cap <= TWOCAM_MAX ? s->cap : 3u;
    uint32_t best = (1u << (n > cap ? cap : n)) - 1u, bestGain = 0;
    if (n > cap) {
        uint8_t at[TWOCAM_MAX]; // one set: `cap` planes, in rising order (the sets in the order of their numbers)
        for (uint32_t i = 0; cap > i; i++) at[i] = (uint8_t) i;
        for (;;) {
            uint32_t set = 0, gain = 0;
            for (uint32_t i = 0; cap > i; i++) set |= 1u << at[i];
            for (uint32_t q = 0; counted > q; q++) {
                if ((sets[q] & ~set) == 0) gain += weights[q];
            }
            if (gain > bestGain) best = set, bestGain = gain;
            int32_t i = (int32_t) cap - 1;
            while (i >= 0 && at[i] == n - cap + (uint32_t) i) i--;
            if (i < 0) break;
            at[i]++;
            for (uint32_t j = (uint32_t) i + 1; cap > j; j++) at[j] = (uint8_t) (at[j - 1] + 1);
        }
    }
    // Their slots: the incoming camera's slot for a plane at its place, then TOP or BOTTOM by the plane's panel, then
    // any (EXTRA: a second plane of one panel).
    uint32_t left = best, taken = 0, count = 2;
    memset(pair->cam, 0, sizeof pair->cam);
    pair->cam[TWOCAM_BOTTOM].panel = TWOCAM_PANEL_BOTTOM;
    for (uint32_t pass = 0; 3 > pass && left != 0; pass++) {
        for (uint32_t k = 0; n > k; k++) {
            if (!(left >> k & 1u)) continue;
            for (uint32_t i = 0; TWOCAM_MAX > i; i++) {
                if (taken >> i & 1u) continue;
                const TwoCamCamera* c = &s->base.cam[i];
                if (!(pass == 0 ? s->base.count > i && c->on && c->panel == plane[k].panel && c->dx == plane[k].dx && c->dy == plane[k].dy
                      : pass == 1 ? i == plane[k].panel
                      : true))
                    continue;
                taken |= 1u << i;
                left &= ~(1u << k);
                pair->cam[i] = plane[k];
                if (i + 1u > count) count = i + 1u;
                s->planes++;
                break;
            }
        }
    }
    pair->count = (uint8_t) count;
}

// The answer of a draw that has no placement (TwoCamSpec_draw without a site): the incoming set's cameras, seated on
// the frame's like any placement's planes. It is the incoming set as it is when no plane was chosen.
TWOCAMSPEC_CODE static void tcsToday(TwoCamSpecFrame* s, const TwoCamPair* pair) {
    TwoCamSpecAnswer t;
    memset(&t, 0, sizeof t);
    memset(t.answer.alpha, 255, sizeof t.answer.alpha);
    for (uint32_t i = 0; s->base.count > i && TWOCAM_MAX > i; i++) {
        const TwoCamCamera* c = &s->base.cam[i];
        if (!c->on) continue;
        uint32_t k = t.count++;
        t.answer.mask |= (uint8_t) (1u << k);
        t.answer.panel[k] = c->panel;
        t.answer.dx[k] = c->dx;
        t.answer.dy[k] = c->dy;
        memcpy(t.answer.clip[k], c->clip, sizeof t.answer.clip[k]);
    }
    tcsSeat(pair, &t);
    s->today = t.answer;
}

// Whether two placements' answers show a draw wholly above PC row 0 alike. Such a draw reaches only a camera's rows
// above PC row 0 (the panel rows over its dy): alike is, camera for camera, the same place and the same of those
// rows. Never said of a placement that is the per-draw route's, fills, or waits on a landing.
TWOCAMSPEC_CODE static bool tcsAboveSame(const TwoCamPair* pair, const TwoCamSpecAnswer* a, const TwoCamSpecAnswer* b) {
    if (a->route | b->route | a->gated | b->gated | a->lands | b->lands | a->answer.fill | b->answer.fill) return false;
    for (uint32_t pass = 0; 2 > pass; pass++) {
        const TwoCamDrawAnswer* x = pass ? &b->answer : &a->answer;
        const TwoCamDrawAnswer* y = pass ? &a->answer : &b->answer;
        for (uint32_t i = 0; TWOCAM_MAX > i; i++) {
            if (!(x->mask >> i & 1u)) continue;
            TcsPlace p = tcsPlace(pair, x, i);
            int32_t y1 = p.clip[3] < p.dy ? p.clip[3] : p.dy;
            if (!(p.clip[0] < p.clip[2] && p.clip[1] < y1)) continue; // none of its rows is above PC row 0
            bool found = false;
            for (uint32_t k = 0; TWOCAM_MAX > k && !found; k++) {
                if (!(y->mask >> k & 1u)) continue;
                TcsPlace q = tcsPlace(pair, y, k);
                found = q.panel == p.panel && q.dx == p.dx && q.dy == p.dy && q.clip[0] == p.clip[0] && q.clip[1] == p.clip[1] &&
                        q.clip[2] == p.clip[2] && (q.clip[3] < q.dy ? q.clip[3] : q.dy) == y1 && y->alpha[k] == x->alpha[i];
            }
            if (!found) return false;
        }
    }
    return true;
}

#ifdef CTRPORT_TARGET_O3DS
// The identity entry (twocamspec.h). tcsIdAsk: the caller's ask for the next frame hook. tcsIdWhole: the hook's for the
// TwoCamSpec_frame it calls (asked, and the composer's whole frame), taken by that call. tcsIdTaken: that frame's
// nominated set was limited to the identity's camera (or was that camera alone).
static uint8_t tcsIdAsk TWOCAM_BSS, tcsIdWhole TWOCAM_BSS, tcsIdTaken TWOCAM_BSS;
static bool (*tcsIdReady)(void) TWOCAM_BSS;

TWOCAMSPEC_CODE void TwoCamSpec_identity(bool ask) {
    tcsIdAsk = ask;
    tcsIdReady = NULL;
    tcsIdTaken = 0; // (an earlier frame's take is never this one's)
}

TWOCAMSPEC_CODE void TwoCamSpec_identityWhen(bool (*ready)(void)) {
    TwoCamSpec_identity(true);
    tcsIdReady = ready;
}

TWOCAMSPEC_CODE bool TwoCamSpec_identityTaken(void) {
    return tcsIdTaken != 0;
}

// Slot k of an incoming set is its panel's identity: the top camera at dx 40 on the top game rectangle, or the bottom
// camera at dx 0 on the whole bottom panel, dy 0, on (TwoCam_fromPlace's whole frame).
static inline bool tcsIdentityCam(const TwoCamPair* pair, uint32_t k) {
    const TwoCamCamera* c = &pair->cam[k];
    int16_t x0 = k == TWOCAM_TOP ? 40 : 0;
    return k < 2u && pair->count > k && c->on && c->panel == k && c->dx == x0 && c->dy == 0 && c->clip[0] == x0 && c->clip[1] == 0 &&
           c->clip[2] == x0 + 320 && c->clip[3] == 240;
}

// After tcsCameras, before anything is seated on the set: the nominated set limited to the identity's camera, or the
// set as nominated.
TWOCAMSPEC_CODE static void tcsIdentity(TwoCamSpecFrame* s, TwoCamPair* pair, const ComposeFrame* f) {
    uint32_t base = TwoCam_onMask(&s->base), on = TwoCam_onMask(pair);
    uint32_t k = base != 0 ? (uint32_t) __builtin_ctz(base) : 0u;
    if (base == 0 || (base & (base - 1u)) != 0 || !tcsIdentityCam(&s->base, k)) return;
    if (f->observerCount != 0 || f->observersRuntime != 0 || f->groupCount != 0 || f->entryRows != 0 || f->reactCount != 0 ||
        Compose_intervalNativeStrike(f->interval))
        return;
    // (tcsCameras seats a plane at an incoming camera's place in that camera's slot: its pass 0)
    if (!(on >> k & 1u) || memcmp(&pair->cam[k], &s->base.cam[k], sizeof pair->cam[k]) != 0) return;
    if (tcsIdReady != NULL && !tcsIdReady()) return;
    if ((on & ~(1u << k)) != 0) {
        *pair = s->base; // slot k as nominated, every other slot as it came in: off
        s->planes = 1;
    }
    tcsIdTaken = 1;
}
#endif

// The reaction draws' facts of this frame (Compose_reactPlace's answer by key). Clear all eight validity bits
// with one store at frame start, alongside the stock memo; slot payloads need no clearing.
enum { TCS_REACT_SLOTS = 8 };
static struct {
    uint32_t valid, key[TCS_REACT_SLOTS], place[TCS_REACT_SLOTS];
    uint16_t object[TCS_REACT_SLOTS];
} tcsReact TWOCAM_BSS;
TWOCAMSPEC_CODE bool TwoCamSpec_frame(TwoCamSpecFrame* s, TwoCamPair* pair, const ComposeFrame* frame) {
#ifdef CTRPORT_TARGET_O3DS
    uint8_t idWhole = tcsIdWhole;
    tcsIdWhole = 0;
#endif
    s->frame = frame;
    s->ok = 0;
    s->reach = s->routes = 0;
    s->drawHookOn = s->hookWhy = s->margin = 0;
    s->draws = s->memoHits = s->placeAsks = s->landings = s->margins = s->todays = 0;
    memset(s->operands, 0, sizeof s->operands);
    memset(s->routed, 0, sizeof s->routed);
    for (uint32_t i = 0; TWOCAMSPEC_MEMO > i; i++) s->memo[i].object = COMPOSE_NO_OBJECT, s->memo[i].flags = 0xFFFFu;
    tcsReact.valid = 0;
    if (frame == NULL || pair == NULL || frame->status != COMPOSE_FRAME_OK || frame->route != COMPOSE_ROUTE_COMPOSED ||
        frame->interval == NULL || frame->placementCount < 2 || frame->placementCount > COMPOSE_MAX_PLACEMENTS)
        return false;
    uint32_t places = 0;
    // A clear is placement 1 (each owned game rectangle, filled), whatever the rows say: it has an answer every frame,
    // and where no row reaches it the adapter's own clear is the same thing, so it alone turns no hook on.
    uint32_t rows = Compose_framePlaces(frame, &places);
    s->reach = rows | 2u;
    s->margin = (places & COMPOSE_PLACES_MARGIN) != 0;
    s->marginAsk = 0;
    s->marginY = frame->viewY + (float) TWOCAMSPEC_MARGIN_REACH * frame->cy;
    uint32_t hook = (places & COMPOSE_PLACES_EXTEND) ? TWOCAMSPEC_HOOK_EXTEND : 0u;
    uint32_t routes = (places & COMPOSE_PLACES_TWO_ENDPOINT_ON) ? 1u << TWOCAMSPEC_ROUTE_DYNAMIC : 0u;
    for (uint32_t p = 0; frame->placementCount > p; p++) {
        if (!(s->reach >> p & 1u)) continue;
        uint32_t route = tcsAnswer(s, p);
        if (route != TWOCAMSPEC_ROUTE_CAMERAS) routes |= 1u << route;
    }
    // The cameras (tcsCameras). What is kept of the frame before (the draws each placement had, and the placements
    // under the view) is the frame before's only when this frame is the same table's next one: the same interval with
    // as many placements, and the epoch after the last camera frame's. An interval's memory is the caller's, the same
    // at every admission, so its address alone does not tell a room change, a battle's entry or exit or a scene's
    // next stage; the caller's epoch starts again at each admission (the first frame's is 1) and is one more each
    // frame, so a frame that was not the cameras' (the specials off, the setting changed, a refused frame) leaves a
    // gap too. Anything else is a first frame: it decides from its own placements alone.
    if (s->table != (const void*) frame->interval || s->tablePlaces != frame->placementCount || frame->epoch != s->epoch + 1u) {
        memset(s->seen, 0, sizeof s->seen);
        s->offView = 0;
        s->table = (const void*) frame->interval;
        s->tablePlaces = (uint8_t) frame->placementCount;
    }
    s->epoch = frame->epoch;
    s->base = *pair;
    tcsCameras(s, pair, rows);
    memset(s->seen, 0, sizeof s->seen);
#ifdef CTRPORT_TARGET_O3DS
    if (idWhole != 0) tcsIdentity(s, pair, frame);
#endif
    tcsToday(s, pair);
    // What a frame without the draw hook does is every draw through the pair's cameras that are on, each as it is.
    // The hook is on when some placement a draw can get is anything else, and when a draw without a placement is.
    uint32_t onMask = TwoCam_onMask(pair);
    uint32_t used = s->today.mask;
    if (s->today.mask != onMask || (s->today.moved | s->today.clipped) != 0) hook |= TWOCAMSPEC_HOOK_TODAY;
    for (uint32_t p = 0; frame->placementCount > p; p++) {
        TwoCamSpecAnswer* sa = &s->answer[p];
        const TwoCamDrawAnswer* a = &sa->answer;
        if (!(s->reach >> p & 1u) || sa->route != TWOCAMSPEC_ROUTE_CAMERAS) continue;
        tcsSeat(pair, sa);
        used |= a->mask;
        if (!(rows >> p & 1u)) continue;
        if (a->mask != onMask) hook |= TWOCAMSPEC_HOOK_MASK;
        if (a->clipped) hook |= TWOCAMSPEC_HOOK_CLIP;
        if (a->moved) hook |= TWOCAMSPEC_HOOK_MOVED;
        if (sa->gated | sa->lands) hook |= TWOCAMSPEC_HOOK_LATCH;
        if (a->fill) hook |= TWOCAMSPEC_HOOK_FILL;
        for (uint32_t i = 0; TWOCAM_MAX > i; i++) {
            if ((a->mask >> i & 1u) && a->alpha[i] != 255) hook |= TWOCAMSPEC_HOOK_FADE;
        }
    }
    if (routes != 0) hook |= TWOCAMSPEC_HOOK_ROUTE;
    // A slot past the set's count that an answer has (the adapter draws cameras under count only): a camera that is
    // off, so no draw has it but by its own answer.
    for (uint32_t i = pair->count; TWOCAM_MAX > i && (used >> i) != 0; i++) {
        memset(&pair->cam[i], 0, sizeof pair->cam[i]);
        pair->count = (uint8_t) (i + 1u);
    }
    // A declared margin gives a draw wholly above PC row 0 that its own placement shows nowhere the band's one piece
    // (compose.c, marginDraw). A placement that shows such a draw as the band's does shows it the same with the
    // margin's answer and without it, so its draws are never asked the margin question (the enemy's planes, the
    // band's own objects: most draws of a tall scene). marginAsk: the placements that do differ (the arena's).
    if (s->margin) {
        const TwoCamSpecAnswer* band = &s->answer[COMPOSE_PLACES_MARGIN_PLACE(places)];
        for (uint32_t p = 0; frame->placementCount > p; p++) {
            if ((s->reach >> p & 1u) && !tcsAboveSame(pair, &s->answer[p], band)) s->marginAsk |= 1u << p;
        }
    }
    s->routes = routes;
    s->hookWhy = (uint16_t) hook;
    s->drawHookOn = hook != 0;
    pair->drawHookOn = s->drawHookOn;
    s->ok = 1;
    return true;
}

// The draw's operands, once a draw. NULL: the adapter has none for this draw (its site's `operands` is absent or says
// false). A rule that reads them then has no answer here, and the draw goes the composer's per-draw route, whose
// entry builds its own (TWOCAMSPEC_ROUTE_BARE): a made-up operand (UNKNOWN bounds, instance row 0) would place a
// writer's text, an ember and a hazard's line otherwise than the composer does.
TWOCAMSPEC_CODE static const ComposeOperands* tcsOperands(TwoCamSpecFrame* s, const TwoCamDrawSite* site, ComposeOperands* o, bool* have, uint32_t why) {
    if (*have) return o;
    if (site->operands == NULL || !site->operands(site, o)) return NULL;
    *have = true;
    s->operands[why]++;
    return o;
}

// The placement byte (answer->reserved2[1], "one count a draw"): the placement
// whose count this draw is, on every answer that reaches the count (route answers too), and 0xFF on every other
// return, whatever answer is copied there. A draw asked ahead of the draw (site->ahead: a run's batch or position)
// is not counted here: the adapter credits its placement once that position is drawn (TwoCam_seenHook).
TWOCAMSPEC_CODE void TwoCamSpec_draw(TwoCamSpecFrame* s, const TwoCamPair* pair, const TwoCamDrawSite* site, TwoCamDrawAnswer* answer) {
    const ComposeFrame* f = s->frame;
    if (site == NULL) { // a draw with no placement: the incoming set's cameras
        *answer = s->today;
        answer->reserved2[1] = 0xFFu;
        s->todays++;
        return;
    }
    s->draws++;
    if (site->site.call == COMPOSE_CALL_CLEAR) {
        *answer = s->answer[1].answer;
        answer->reserved2[1] = 0xFFu;
        if (s->answer[1].route) s->routed[s->answer[1].route]++;
        return;
    }
    // Which placement: the site's answer of this frame when its rows give every draw of its key the same one, else
    // the composer's walk for this draw (with the operands only when a row reads them).
    uint32_t key = Compose_siteKey(&site->site), object = site->site.object, place, flags;
    __typeof__(s->memo[0])* slot = &s->memo[(object ^ key ^ key >> 16) % TWOCAMSPEC_MEMO];
    ComposeOperands operands;
    bool have = false;
    if (slot->object == object && slot->key == key && slot->flags != 0xFFFFu) {
        place = slot->place;
        flags = slot->flags;
        s->memoHits++;
    } else {
        place = Compose_specPlace(f, &site->site, NULL, &flags);
        s->placeAsks++;
        if (flags & COMPOSE_PLACE_KEYWIDE) {
            slot->object = (uint16_t) object;
            slot->key = key;
            slot->flags = (uint16_t) flags;
            slot->place = place;
        }
    }
    // The draws an operand decides: a row that reads them, a placement whose stay twin a draw that holds the view
    // takes, and a declared margin (a draw wholly above PC row 0 of an object with a margin offer, whose placement
    // does not show it as the band's does). A shape's, a rectangle's and a text's position is in or at the edge of
    // its own box, so only one whose position is near the view's top can be wholly above it. A sprite's is its
    // origin, which can lie far outside its ink (data.win: 1,173 sprites, up to 161 px; Mettaton's upper-body heart 58
    // px under it, 116 rows at the battle's scale 2), so a sprite call of such an object is always asked.
    uint32_t firstFlags = flags;
    uint32_t firstPlace = place; // (the stay keep's test, below)
    bool margin = place < COMPOSE_MAX_PLACEMENTS && (s->marginAsk >> place & 1u);
    uint32_t why = (flags & COMPOSE_PLACE_NEEDS) ? TWOCAMSPEC_OPERANDS_ROW
                   : (flags & COMPOSE_PLACE_STAY) ? TWOCAMSPEC_OPERANDS_STAY
                   : (margin && ((flags & COMPOSE_PLACE_OFFERS) && (site->site.call == COMPOSE_CALL_SPRITE || site->y < s->marginY)))
                         ? TWOCAMSPEC_OPERANDS_MARGIN
                   : TWOCAMSPEC_OPERANDS_WHYS;
    if (why != TWOCAMSPEC_OPERANDS_WHYS) {
        const ComposeOperands* o = tcsOperands(s, site, &operands, &have, why);
        if (o == NULL) {
            tcsRouted(answer);
            answer->reserved2[1] = 0xFFu;
            s->routed[TWOCAMSPEC_ROUTE_BARE]++;
            return;
        }
        place = Compose_specPlace(f, &site->site, o, &flags);
        s->placeAsks++;
    }
    if (place >= f->placementCount || !(s->reach >> place & 1u)) {
        // No table placement: a two-endpoint row's own pieces, or an operand the composer refuses. The composer's
        // own answer, by its route.
        tcsRouted(answer);
        answer->reserved2[1] = 0xFFu;
        s->routed[(flags & COMPOSE_PLACE_DYNAMIC) ? TWOCAMSPEC_ROUTE_DYNAMIC : TWOCAMSPEC_ROUTE_REFUSED]++;
        return;
    }
    const TwoCamSpecAnswer* sa = &s->answer[place];
    if (!site->ahead) s->seen[place]++; // (the next frame's cameras: tcsCameras)
    *answer = sa->answer;
    answer->reserved2[1] = (uint8_t) place;
    if (sa->route) {
        s->routed[sa->route]++;
        return;
    }
    uint32_t extend = COMPOSE_PLACE_EXTEND(flags);
    if (extend != 0) { // (COMPOSE_EXTEND_NONE, the pack's)
        for (uint32_t i = 0; TWOCAM_MAX > i; i++) answer->extend[i] = (uint8_t) extend;
    }
    if (flags & COMPOSE_PLACE_MARGIN) {
        s->margins++; // the band's piece, whatever waits on it
        return;
    }
    // What the adapter may keep of this answer for the frame's later draws (twocam.h, TWOCAM_KEEP_*; Neon hunt #4):
    // nothing unless the placement came from the key alone (the first ask's KEYWIDE; the margin's second ask leaves
    // it, having answered this draw not wholly above) and the row's extend is none, or REFLECT on a placement no
    // camera waits on. Then the answer is that of every draw of the key (of the object, event and call: OBJWIDE)
    // that is not wholly above the view where the margin could answer (TWOCAM_KEEP_MARGIN, the adapter's guard), whose
    // instance's landed bit is as this one's (LANDED, UNLANDED: a waiting draw that does not land).
    bool keepOk = (firstFlags & COMPOSE_PLACE_KEYWIDE) != 0 &&
                  (why == TWOCAMSPEC_OPERANDS_WHYS || why == TWOCAMSPEC_OPERANDS_MARGIN) &&
                  (extend == 0 || (extend == COMPOSE_EXTEND_REFLECT && !(sa->gated | sa->lands)));
    bool needMargin = margin && ((firstFlags & COMPOSE_PLACE_OFFERS) != 0);
    uint8_t keep = keepOk ? (uint8_t) (((firstFlags & COMPOSE_PLACE_OBJWIDE) ? TWOCAM_KEEP_OBJWIDE : 0u) |
                                       (extend == COMPOSE_EXTEND_REFLECT ? TWOCAM_KEEP_REFLECT : 0u) |
                                       (needMargin ? TWOCAM_KEEP_MARGIN : 0u))
                          : 0xFFu;
    // A placement with a stay twin is asked with its operands for takesStay alone (why STAY): the first ask was KEYWIDE,
    // so no row on the way reads an operand, and with them only the stay twin (a box that holds the whole view) or the
    // margin's band (a box wholly above it: COMPOSE_PLACE_MARGIN, returned above) can answer otherwise. Where this draw
    // took neither (the placement is the first ask's) and nothing extends or waits, the answer is that of every draw of
    // the key whose box does not hold the view and is not wholly above it: kept under MARGIN | STAY, the adapter's guard
    // (the top below the view's top + 2.5 rows; the margin's row, which implies both).
    if (keep == 0xFFu && why == TWOCAMSPEC_OPERANDS_STAY && place == firstPlace && (firstFlags & COMPOSE_PLACE_KEYWIDE) != 0 &&
        extend == 0 && !(sa->gated | sa->lands))
        keep = (uint8_t) (((firstFlags & COMPOSE_PLACE_OBJWIDE) ? TWOCAM_KEEP_OBJWIDE : 0u) | TWOCAM_KEEP_MARGIN | TWOCAM_KEEP_STAY);
    if (!(sa->gated | sa->lands)) {
        if (keep != 0xFFu) answer->reserved2[0] = (uint8_t) (TWOCAM_KEEP_SITE | keep);
        return;
    }
    // The top copy of a hazard (compose.h), the composer's cull statement for statement (compose_cull.h's
    // Compose_cullBody, and keepExtended for a row that extends: the two differ only in what the box drops, which the
    // GPU's clip does here). A GATED camera waits for the instance's bit. The draw lands the instance when it is whole
    // on a LANDS piece it reaches: no row of its box above the piece's first row. A piece that is both shows only to
    // a draw whole on it, and that draw lands. With bounds that are not ACTUAL the waiting cameras follow the bit
    // alone and nothing lands.
    if (have ? operands.landed : site->landed != NULL && site->landed(site)) {
        if (keep != 0xFFu) answer->reserved2[0] = (uint8_t) (TWOCAM_KEEP_LANDED | keep);
        return;
    }
    const ComposeOperands* o = tcsOperands(s, site, &operands, &have, TWOCAMSPEC_OPERANDS_LATCH);
    if (o == NULL) {
        tcsRouted(answer); // (not landed, and no box to land it by: the composer's entry has one)
        s->routed[TWOCAMSPEC_ROUTE_BARE]++;
        return;
    }
    if (o->landed) return;
    uint32_t wait = sa->gated;
    bool landed = false;
    if (o->boundsKind == COMPOSE_BOUNDS_ACTUAL && !(o->bounds[0] > o->bounds[2])) {
        float l = (o->bounds[0] - f->viewX) * f->icx, t = (o->bounds[1] - f->viewY) * f->icy;
        float r = (o->bounds[2] - f->viewX) * f->icx, b = (o->bounds[3] - f->viewY) * f->icy;
        for (uint32_t i = 0; TWOCAM_MAX > i; i++) {
            uint32_t bit = 1u << i;
            if (!(sa->lands & bit)) continue;
            TcsPlace p = tcsPlace(pair, &sa->answer, i);
            float dx = (float) p.dx, dy = (float) p.dy;
            float top = dy + t, bottom = dy + b, y0 = (float) p.clip[1];
            if (!(r + dx > (float) p.clip[0]) || !(l + dx < (float) p.clip[2]) || !(bottom > y0) || !(top < (float) p.clip[3])) continue;
            if (top < y0) continue; // across the piece's first row: not whole on it
            landed = true;
            wait &= ~bit; // its own landing piece shows in the draw that lands
        }
    }
    answer->mask &= (uint8_t) ~wait;
    if (landed) {
        if (site->land != NULL) site->land(site);
        s->landings++;
    } else if (keep != 0xFFu) {
        answer->reserved2[0] = (uint8_t) (TWOCAM_KEEP_UNLANDED | keep);
    }
}

// ===[ The hooks ]===
// One frame's state. (.bss: 2.9 KB. The hooks have no context pointer.)
static TwoCamSpecFrame tcsFrame TWOCAM_BSS;
static uint8_t tcsOff TWOCAM_BSS; // a lab build's TwoCamSpec_cap(0): the specials are off

TWOCAMSPEC_CODE const TwoCamSpecFrame* TwoCamSpec_last(void) {
    return &tcsFrame;
}

TWOCAMSPEC_CODE void TwoCamSpec_cap(int32_t cap) {
    tcsOff = cap == 0;
    tcsFrame.cap = (uint8_t) (cap < 3 ? 3 : cap > TWOCAM_MAX ? TWOCAM_MAX : cap);
}

TWOCAMSPEC_CODE bool TwoCam_frameHook(TwoCamPair* pair, const ComposeCameraPlace* place, const ComposeFrame* frame, uint8_t* why) {
#ifdef CTRPORT_TARGET_O3DS
    tcsIdWhole = tcsIdAsk != 0 && !tcsOff && place != NULL && place->whole && !place->rides;
    tcsIdAsk = 0;
    tcsIdTaken = 0;
    if (!tcsIdWhole) tcsIdReady = NULL;
#endif
    if (tcsOff) { // the zero-special set as it came, and no draw hook
        tcsFrame.frame = NULL;
        tcsFrame.ok = 0;
        return true;
    }
    (void) place;
    bool ok = TwoCamSpec_frame(&tcsFrame, pair, frame);
#ifdef CTRPORT_TARGET_O3DS
    tcsIdReady = NULL;
#endif
    if (ok) return true;
    *why = TWOCAM_REFUSE_OTHER; // no composed Split frame with a placement table
    return false;
}

TWOCAMSPEC_CODE void TwoCam_drawHook(const TwoCamPair* pair, const TwoCamDrawSite* site, TwoCamDrawAnswer* answer) {
    TwoCamSpec_draw(&tcsFrame, pair, site, answer);
}

// The adapter's cached answers (Neon hunt #4: twocam.h's three hooks; the keep byte above is the fourth part). A draw
// the adapter answers from its own tables never reaches TwoCamSpec_draw, so:
// its count for the next frame's cameras comes here, a frame's worth at a time;
TWOCAMSPEC_CODE void TwoCam_seenHook(const uint16_t add[COMPOSE_MAX_PLACEMENTS]) {
    for (uint32_t p = 0; COMPOSE_MAX_PLACEMENTS > p; p++) {
        if (add[p] != 0) tcsFrame.seen[p] = (uint16_t) (tcsFrame.seen[p] + add[p]);
    }
}

// The adapter's two short questions (twocam.h; Neon hunt #4). TwoCam_ruleHook: a site whose row reads the instance's
// row or the call's box (Compose_specRule) is given as its two placements' camera masks and the line. Each branch
// stands on its own (Neon hunt #5): its mask is given only when its placement is the cameras as they are (no piece
// of its own, no waiting camera, no fade, no fill), and is 0 otherwise, which sends that branch's draws the whole
// way. Chaos Buster II at cap 5 and hinge 25: the stars above the line are the top camera's, and the ones under it
// have a top piece of their own. The hook refuses when neither branch has a mask. `marginMask` carries the
// branches a draw wholly above the view could leave for the margin's answer (bit b: branch b's placement is in
// marginAsk): the adapter asks the whole way for such a draw.
// An EXCURSION rule (H19 EXC_LEAN: Compose_specRule's, branch 1 the Step sample's active one): its draws are asked with
// their operands (TwoCamSpec_draw's ROW), so the margin's answer (Compose_specPlace's, by the bounds) and a stay twin
// can take any of them: in a scene with declared margins both branches are given in marginMask, whatever the offers,
// and `stay` names the branches whose placement has a twin. A branch whose placement waits on a landing is given too,
// its bit in `wait`: TwoCamSpec_draw gives a landed instance's draw the placement's answer as it is (the cameras as they
// are, tested here like any branch's), and the adapter asks the whole way for an instance that has not landed.
TWOCAMSPEC_CODE bool TwoCam_ruleHook(const TwoCamPair* pair, const ComposeSite* site, TwoCamFastRule* out) {
    memset(out, 0, sizeof *out);
    if (!tcsFrame.ok || tcsFrame.frame == NULL || pair == NULL || site == NULL) return false;
    ComposeSpecRule cr;
    if (!Compose_specRule(tcsFrame.frame, site, &cr)) return false;
    uint32_t cams = pair->count > TWOCAM_MAX ? TWOCAM_MAX : pair->count;
    uint32_t camBits = (1u << cams) - 1u;
    uint32_t onMask = TwoCam_onMask(pair);
    uint8_t marginMask = 0, wait = 0;
    bool exc = cr.kind == COMPOSE_SPEC_RULE_EXCURSION;
    for (uint32_t b = 0; 2u > b; b++) {
        uint32_t p = cr.place[b];
        if (p >= tcsFrame.frame->placementCount || !(tcsFrame.reach >> p & 1u)) continue;
        if (tcsFrame.margin && (exc || (cr.offers && (tcsFrame.marginAsk >> p & 1u)))) marginMask |= (uint8_t) (1u << b);
        const TwoCamSpecAnswer* sa = &tcsFrame.answer[p];
        bool waits = (sa->gated | sa->lands) != 0;
        if (sa->route != 0 || (waits && !exc)) continue;
        const TwoCamDrawAnswer* a = &sa->answer;
        uint8_t mask = (uint8_t) (a->mask & camBits);
        if (mask == 0 || ((a->moved | a->clipped | a->fill) & mask) != 0 || (mask & onMask) != mask) continue;
        bool faded = false;
        for (uint32_t i = 0; cams > i; i++) faded |= (mask >> i & 1u) != 0 && a->alpha[i] != 255u;
        if (faded) continue;
        out->mask[b] = mask;
        out->place[b] = (uint8_t) p;
        if (waits) wait |= (uint8_t) (1u << b);
    }
    if ((out->mask[0] | out->mask[1]) == 0) return false;
    out->kind = cr.kind;
    out->callWide = cr.callWide;
    out->straddle = cr.straddle;
    out->marginMask = marginMask;
    out->stay = cr.stay;
    out->wait = wait;
    out->line0 = cr.line0;
    out->line1 = cr.line1;
    return true;
}

// TwoCam_latchHook: a placement with waiting cameras is given as its two masks, a landed instance's and a waiting one's that does
// not land with this draw, and the first PC row of its landing pieces: a box that starts above it lands on none
// (TwoCamSpec_draw's test; minLandRow stays far below every view without a landing piece). landedMask is 0 when the
// landed answer is not the cameras as they are.
TWOCAMSPEC_CODE bool TwoCam_latchHook(const TwoCamPair* pair, uint32_t place, TwoCamLatchInfo* out) {
    memset(out, 0, sizeof *out);
    if (!tcsFrame.ok || tcsFrame.frame == NULL || pair == NULL || place >= tcsFrame.frame->placementCount ||
        !(tcsFrame.reach >> place & 1u))
        return false;
    const TwoCamSpecAnswer* sa = &tcsFrame.answer[place];
    if (sa->route != 0 || (sa->gated | sa->lands) == 0) return false;
    const TwoCamDrawAnswer* a = &sa->answer;
    uint32_t cams = pair->count > TWOCAM_MAX ? TWOCAM_MAX : pair->count;
    uint32_t camBits = (1u << cams) - 1u;
    uint32_t onMask = TwoCam_onMask(pair);
    uint8_t lmask = (uint8_t) (a->mask & camBits);
    uint8_t umask = (uint8_t) (lmask & ~sa->gated);
    if (umask == 0 || ((a->moved | a->clipped | a->fill) & umask) != 0 || (umask & onMask) != umask) return false;
    for (uint32_t i = 0; cams > i; i++) {
        if ((umask >> i & 1u) != 0 && a->alpha[i] != 255u) return false;
    }
    bool landedPlain = lmask != 0 && ((a->moved | a->clipped | a->fill) & lmask) == 0 && (lmask & onMask) == lmask;
    for (uint32_t i = 0; landedPlain && cams > i; i++) {
        if ((lmask >> i & 1u) != 0 && a->alpha[i] != 255u) landedPlain = false;
    }
    int32_t minLandRow = 1000000;
    for (uint32_t i = 0; cams > i; i++) {
        if (!(sa->lands >> i & 1u)) continue;
        TcsPlace p = tcsPlace(pair, a, i);
        int32_t row = (int32_t) p.clip[1] - p.dy;
        if (row < minLandRow) minLandRow = row;
    }
    out->ok = 1;
    out->landedMask = landedPlain ? lmask : 0u;
    out->unlandedMask = umask;
    out->minLandRow = minLandRow;
    return true;
}

// ===[ A reaction child's ask answered from the frame's facts (exfuse5198; Neon-X nxReactAsk, NH_R11_REACT) ]===
// A draw that TwoCamSpec_draw would send to its operand ask only because it is a reaction child's (Compose_specPlace's
// NEEDS for frame->entryRows and entrySite), whose key's placement is the one the operand-free walk gives
// (Compose_reactPlace, kept for the frame in tcsReact), gets the answer TwoCamSpec_draw would give it, decided from its
// own operands (Compose_reactKeeps). TwoCamSpec_reactPlace decides what the site alone can (so a draw it refuses costs
// no query), TwoCamSpec_reactAsk what the operands do; neither changes anything. TwoCamSpec_reactCommit then does what
// TwoCamSpec_draw does for that draw, counter for counter: one draw, no memo hit, two placement asks (the first NEEDS,
// the second with the operands), the operands built for a row (TWOCAMSPEC_OPERANDS_ROW), its route counted (a table
// placement's, or DYNAMIC); the answer as TwoCam_askDraw begins it and TwoCamSpec_draw ends it. Only for an ask ahead
// of the draw (site->ahead: no seen count).
TWOCAMSPEC_REACT_CODE uint32_t TwoCamSpec_reactPlace(const ComposeFrame* frame, const ComposeSite* site, uint32_t* fact) {
    TwoCamSpecFrame* s = &tcsFrame;
    if (tcsOff || !s->ok || s->frame != frame || frame == NULL) return 1u;
    if (site->call == COMPOSE_CALL_CLEAR || site->event != COMPOSE_EVENT_DRAW || !frame->entryRows) return 1u;
    uint32_t object = site->object, key = Compose_siteKey(site);
    bool react = false;
    for (uint32_t i = 0; frame->reactCount > i && COMPOSE_MAX_REACTS > i; i++) react |= frame->reactObjects[i] == object;
    if (!react) return 1u;
    const __typeof__(s->memo[0])* memo = &s->memo[(object ^ key ^ key >> 16) % TWOCAMSPEC_MEMO];
    if (memo->object == object && memo->key == key && memo->flags != 0xFFFFu) return 1u;
    uint32_t slot = (object ^ key ^ key >> 16) % TCS_REACT_SLOTS;
    uint32_t bit = 1u << slot;
    if ((tcsReact.valid & bit) == 0u || tcsReact.object[slot] != object || tcsReact.key[slot] != key) {
        tcsReact.object[slot] = (uint16_t) object;
        tcsReact.key[slot] = key;
        tcsReact.place[slot] = Compose_reactPlace(frame, site);
        tcsReact.valid |= bit;
    }
    if (tcsReact.place[slot] == COMPOSE_ANSWER_NONE) return 1u;
    *fact = tcsReact.place[slot];
    return 0u;
}
// (TWOCAMSPEC_REACT_ANSWER: a table placement's own answer, no route, nothing it waits on)
TWOCAMSPEC_REACT_CODE uint32_t TwoCamSpec_reactAsk(const ComposeFrame* frame, const TwoCamDrawSite* site, uint32_t fact) {
    const TwoCamSpecFrame* s = &tcsFrame;
    if (!site->ahead || site->operands == NULL) return 0u;
    ComposeOperands o;
    if (!site->operands(site, &o)) return 0u;
    uint32_t keeps = Compose_reactKeeps(frame, fact, &o), p = fact & 0xFFu;
    if (keeps == 0) return 0u;
    if (keeps == 2) return TWOCAMSPEC_REACT_DYNAMIC;
    if (p >= frame->placementCount || !(s->reach >> p & 1u)) return 0u;
    const TwoCamSpecAnswer* sa = &s->answer[p];
    if (sa->route) return TWOCAMSPEC_REACT_TABLE_ROUTE;
    if (sa->gated | sa->lands) return 0u; // (the latch's own operand test)
    return TWOCAMSPEC_REACT_ANSWER;
}
TWOCAMSPEC_REACT_CODE void TwoCamSpec_reactCommit(const TwoCamPair* pair, uint32_t fact, uint32_t outcome, TwoCamDrawAnswer* answer) {
    TwoCamSpecFrame* s = &tcsFrame;
    s->draws++;
    s->placeAsks += 2;
    s->operands[TWOCAMSPEC_OPERANDS_ROW]++;
    if (outcome == TWOCAMSPEC_REACT_DYNAMIC) {
        memset(answer, 0, sizeof *answer); // (TwoCam_askDraw's start)
        answer->mask = TwoCam_onMask(pair);
        memset(answer->alpha, 255, sizeof answer->alpha);
        tcsRouted(answer);
        answer->reserved2[1] = 0xFFu;
        s->routed[TWOCAMSPEC_ROUTE_DYNAMIC]++;
        return;
    }
    const TwoCamSpecAnswer* sa = &s->answer[fact & 0xFFu];
    *answer = sa->answer;
    answer->reserved2[1] = (uint8_t) (fact & 0xFFu);
    if (outcome == TWOCAMSPEC_REACT_TABLE_ROUTE) s->routed[sa->route]++;
}
