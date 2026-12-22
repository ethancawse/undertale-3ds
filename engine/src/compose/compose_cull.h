// The composer's cull of a draw's pieces by its ACTUAL bounds, as one body two callers compile.
// compose.c's cullPieces is a wrapper of it. A producer that keeps a row's answer for the frame (compose.h,
// "A row's answer for the frame") and answers a kept draw itself compiles its own copy from here, so the two cull
// with the same statements, float forms and order.
//
// Build: the file that includes this needs -fno-fast-math and -ffp-contract=off, as compose.c does. The cull compares
// sums and products of floats, and a contracted or reassociated form can put a box's edge on the other side of a
// clip's. (Compose_cullBody is compiled into each caller, so the caller's flags are the ones that count.)
//
// The answer of a kept draw D (Compose_keepable was true for the draw whose answer the caller keeps, p from
// Compose_answerPlace, pl = frame->placements[p]) is the one Compose_resolve gives D when the caller fills, in this
// order:
//   - sequence: D's; resolver, classBefore and classAfter: the kept answer's; status COMPOSE_RESOLVED_DEFAULT when
//     that resolver is 0xFFFF (the default), else COMPOSE_RESOLVED_OK (not the kept answer's own status: its cull may
//     have made it CULLED); dynamic, clears, observers, landed 0; source COMPOSE_SOURCE_NONE;
//   - pieces &frame->pieces[pl.first] and count pl.count, maps pl.maps, writes pl.flags;
//   - when count is 0: status COMPOSE_RESOLVED_CULLED and writes COMPOSE_WRITE_LOST, and nothing more;
//   - else, when D's operands have ACTUAL bounds and !(bounds[0] > bounds[2]):
//     Compose_cullBody(frame, operands, out->pieces, &frame->pieceMap[pl.first], count, out).
//   Nothing else of Compose_resolve's tail can run for a marked row: no stay (takesStay), no `extend`
//   (keepExtended), no GATED write (gateUnbounded) and no observer (observeResolve).
#ifndef COMPOSE_CULL_H
#define COMPOSE_CULL_H

#include "compose.h"
#include <string.h>

#if defined(__FAST_MATH__)
#error "compose_cull.h needs -fno-fast-math -ffp-contract=off: its float forms are exact"
#endif

#if defined(__GNUC__)
#define COMPOSE_CULL_SHARED __attribute__((always_inline)) static inline
// Cold code of this file: out of line and in the cold section wherever it is compiled, so the per-draw body that
// inlines Compose_cullBody keeps none of it (rev 19: the REPEAT pieces' copies, one piece in two scenes).
#define COMPOSE_CULL_COLD __attribute__((noinline, section(".text.compose_cold"), unused)) static
#else
#define COMPOSE_CULL_SHARED static inline
#define COMPOSE_CULL_COLD static inline
#endif

// No piece of the draw is left (cold, in compose.c): status CULLED, and the maps are cleared when the draw is
// outside the PC image altogether. Else the maps stay the placement's own, every one: the draw is in PC's image and
// outside each of them.
void Compose_culledWhole(ComposeResolved* out, float l, float t, float r, float b);

// The pieces of `count` pieces at `src` that an ACTUAL box can reach, into out->own. `map`: each table piece's
// sampling map (NULL for a draw's own pieces): out->maps becomes the maps of the pieces that stay, and is left as it
// was (every map of the placement) when none does. `src` may be out->own.
// A GATED piece is the draw's only with the instance's bit (compose.h, "The top copy of a hazard"). The draw lands
// the instance when it is whole on a LANDS piece it keeps: no row of the box is above the piece's first row. `gate`
// has both: bit 2 (GATED) while the bit is not set, and bit 8 until the draw has landed (LANDS << 5). A piece with
// both (COMPOSE_PIECE_SELF) is its own landing piece: without the bit the draw keeps it only when it is whole on it,
// and lands.
// A REPEAT piece's repeat word (compose.h, Compose_repeatCopies; ComposeFrame.pieceRepeat): the table piece of its
// placement with its copy (a placement's pieces are one a copy: the batch key). 0 for a piece without the flag or of
// no table placement.
COMPOSE_CULL_COLD uint32_t Compose_repeatPeriod(const ComposeFrame* f, const ComposePiece* p) {
    if (!(p->flags & COMPOSE_PIECE_REPEAT) || p->placement >= f->placementCount) return 0;
    const ComposePlacement* pl = &f->placements[p->placement];
    for (uint32_t k = 0; pl->count > k; k++) {
        if (f->pieces[pl->first + k].copy == p->copy) return f->pieceRepeat[pl->first + k];
    }
    return 0;
}

// The draws of a REPEAT piece, repeat word P (its period, with COMPOSE_REPEAT_ONCE_WORD in the "down once" mode), of a
// call over PC rows [t, b) (compose.h, Compose_repeatCopies), under a display of H hinge rows (ComposeFrame.hingeRows):
// each that shows a row of the piece's clip, the base, then up, then down. out NULL: the first one only (the cull's
// question). Rows: 240 is a panel's rows and the PC image's (compose.c ROWS).
COMPOSE_CULL_COLD uint32_t Compose_repeatDraws(const ComposePiece* p, uint32_t P, uint32_t H, float t, float b,
                                               ComposeRepeatCopy* out) {
    float y0 = (float) p->clipRect.y0, y1 = (float) p->clipRect.y1, dy = p->dy;
    uint32_t n = 0;
    if (P & COMPOSE_REPEAT_ONCE_WORD) {
        // "Down once" (compose_pack.h COMPOSE_TEMPLATE_REPEAT_ONCE): the call's rows from 240 at the offset, and its
        // rows [240 - P, 480 + H - P) once at offset + P, for a call no taller than P (a taller one would put two of its
        // rows on one panel row). The copy's last row is the bottom band's last, PC row 480 + H, one period down (with
        // [240 - P, 240) a New 3DS's hinge of 97 left the band's last 7 rows without the knives' copies).
        // Each pixel is blended once: a panel row's base row and copy row are P apart, never both in one call. Every
        // range ends at a whole row, so each source row's pixel centre is inside it or not.
        uint32_t pi = P & ~COMPOSE_REPEAT_ONCE_WORD;
        int32_t end = 2 * 240 + (int32_t) H - (int32_t) pi;
        float pp = (float) pi, a = t > 240.0f ? t : 240.0f;
        if (a < b && a + dy < y1 && b + dy > y0) {
            if (out == NULL) return 1;
            out[n++] = (ComposeRepeatCopy) {dy, 240, COMPOSE_REPEAT_OPEN, 0, 0};
        }
        float lo = 240.0f - pp > t ? 240.0f - pp : t, hi = b < (float) end ? b : (float) end;
        if (!(b - t > pp) && lo < hi && lo + dy + pp < y1 && hi + dy + pp > y0) {
            if (out == NULL) return 1;
            out[n++] = (ComposeRepeatCopy) {dy + pp, (int16_t) (240 - (int32_t) pi), (int16_t) end, 1, 0};
        }
        return n;
    }
    float pp = (float) P;
    // The base: the call's rows [-P, 240 + P) at the piece's offset.
    float a = t > -pp ? t : -pp, c = b < 240.0f + pp ? b : 240.0f + pp;
    if (a < c && a + dy < y1 && c + dy > y0) {
        if (out == NULL) return 1;
        out[n++] = (ComposeRepeatCopy) {dy, (int16_t) -(int32_t) P, (int16_t) (240 + P), 0, 0};
    }
    // Up: its rows [-P, 0) at the offset less kP, while a copy can still meet the clip's first row.
    c = b < 0.0f ? b : 0.0f;
    if (a < c) {
        for (int32_t k = 1; c + dy - (float) (k * (int32_t) P) > y0 && COMPOSE_REPEAT_MOST > n; k++) {
            float d = dy - (float) (k * (int32_t) P);
            if (!(a + d < y1)) continue;
            if (out == NULL) return 1;
            out[n++] = (ComposeRepeatCopy) {d, (int16_t) -(int32_t) P, 0, (int16_t) -k, 0};
        }
    }
    // Down: its rows [240, 240 + P) at the offset plus kP, while a copy can still meet the clip's last row.
    a = t > 240.0f ? t : 240.0f, c = b < 240.0f + pp ? b : 240.0f + pp;
    if (a < c) {
        for (int32_t k = 1; a + dy + (float) (k * (int32_t) P) < y1 && COMPOSE_REPEAT_MOST > n; k++) {
            float d = dy + (float) (k * (int32_t) P);
            if (!(c + d > y0)) continue;
            if (out == NULL) return 1;
            out[n++] = (ComposeRepeatCopy) {d, 240, (int16_t) (240 + P), (int16_t) k, 0};
        }
    }
    return n;
}

// Whether a REPEAT piece is kept: its clip meets the draw's columns, and one of its draws shows a row of the clip
// (no channel: it neither waits nor lands). The cull's whole test of such a piece, in the cold section.
COMPOSE_CULL_COLD bool Compose_repeatKept(const ComposeFrame* f, const ComposeOperands* o, const ComposePiece* p) {
    float l = (o->bounds[0] - f->viewX) * f->icx, t = (o->bounds[1] - f->viewY) * f->icy;
    float r = (o->bounds[2] - f->viewX) * f->icx, b = (o->bounds[3] - f->viewY) * f->icy;
    return r + p->dx > (float) p->clipRect.x0 && l + p->dx < (float) p->clipRect.x1 &&
           Compose_repeatDraws(p, Compose_repeatPeriod(f, p), f->hingeRows, t, b, NULL) != 0;
}

COMPOSE_CULL_SHARED void Compose_cullBody(const ComposeFrame* f, const ComposeOperands* o, const ComposePiece* src,
                                          const uint8_t* map, uint32_t count, ComposeResolved* out) {
    float l = (o->bounds[0] - f->viewX) * f->icx, t = (o->bounds[1] - f->viewY) * f->icy;
    float r = (o->bounds[2] - f->viewX) * f->icx, b = (o->bounds[3] - f->viewY) * f->icy;
    uint32_t n = 0, maps = 0;
    uint32_t gate = o->landed ? 0u : COMPOSE_PIECE_GATED | COMPOSE_PIECE_LANDS << 5;
    for (uint32_t i = 0; count > i; i++) {
        const ComposePiece* p = &src[i];
        uint32_t own = p->flags & gate; // a waiting piece (a SELF one is a TRANSLATE: compose_pack.h)
        if (own && (p->flags & COMPOSE_PIECE_SELF) != COMPOSE_PIECE_SELF) continue;
        if (p->flags & COMPOSE_PIECE_REPEAT) {
            if (!Compose_repeatKept(f, o, p)) continue; // (cold: it works the box out again and its copies there)
        } else if (p->op == COMPOSE_OP_TRANSLATE) {
            bool reflected = (p->flags & COMPOSE_PIECE_SEAM_MIRROR) != 0;
            float top = p->dy + (reflected ? -b : t), bottom = p->dy + (reflected ? -t : b);
            float y0 = (float) p->clipRect.y0;
            if (!(r + p->dx > (float) p->clipRect.x0) || !(l + p->dx < (float) p->clipRect.x1) || !(bottom > y0) ||
                !(top < (float) p->clipRect.y1))
                continue;
            if (own && top < y0) continue; // its own landing piece, not whole by its first row
            if (!(top < y0)) gate &= ~((uint32_t) p->flags << 5);
        }
        if (&out->own[n] != p) out->own[n] = *p;
        out->own[n].flags = (uint8_t) (p->flags & ~COMPOSE_PIECE_UNCULLED);
        if (map != NULL && map[i] != COMPOSE_NO_MAP) maps |= 1u << map[i];
        n++;
    }
    out->pieces = out->own;
    out->count = (uint8_t) n;
    out->landed = !(gate >> 8);
    if (n == 0) Compose_culledWhole(out, l, t, r, b);
    else if (map != NULL) out->maps = maps;
}

// A cold whole-sprite verdict has two possible boxes, neither of which is the ink bound of record. Accept only
// an identical resolved draw (including inputs to Compose_commit) and identical ordered REPEAT copies. Use the
// first box's rows only to enumerate those agreed copies; the ordinary draw still chooses and emits its own ink.
COMPOSE_CULL_SHARED bool Compose_repeatAgreement(const ComposeFrame* frame, const ComposeSite* site, uint32_t instance,
                                                const ComposeOperands* unknown, const ComposeTarget* target,
                                                const ComposeClassState* state, const float plain[4], const float symmetric[4],
                                                ComposeResolved* out) {
    if (out->writes != (COMPOSE_WRITE_REFUSED | COMPOSE_WRITE_LOST | COMPOSE_WRITE_REPEATS) ||
        unknown->boundsKind != COMPOSE_BOUNDS_UNKNOWN || unknown->quad || unknown->excursion ||
        site->call != COMPOSE_CALL_SPRITE || target->kind != COMPOSE_TARGET_APPLICATION) return false;
    ComposeResolved answers[2] = {0};
    const float* boxes[2] = { plain, symmetric };
    float rows[2][2];
    for (uint32_t i = 0; i < 2; ++i) {
        ComposeOperands exact = *unknown;
        exact.boundsKind = COMPOSE_BOUNDS_ACTUAL;
        memcpy(exact.bounds, boxes[i], sizeof(exact.bounds));
        rows[i][0] = (boxes[i][1] - frame->viewY) * frame->icy;
        rows[i][1] = (boxes[i][3] - frame->viewY) * frame->icy;
        if (!(boxes[i][0] < boxes[i][2] && rows[i][0] < rows[i][1])) return false;
        ComposeResolved* a = &answers[i];
        Compose_resolve(frame, site, instance, &exact, target, state, out->sequence, a);
        if (a->status != COMPOSE_RESOLVED_OK || a->writes != COMPOSE_WRITE_REPEATS || a->count == 0 ||
            a->dynamic || a->landed || a->observerMissing || a->observerCrossing || a->observerUnknown) return false;
    }
    const ComposeResolved* a = &answers[0];
    const ComposeResolved* b = &answers[1];
    if (a->count != b->count || a->resolver != b->resolver || a->classBefore != b->classBefore ||
        a->classAfter != b->classAfter || a->clears != b->clears || a->source != b->source || a->observers != b->observers ||
        a->maps != b->maps || a->observerWritten != b->observerWritten ||
        memcmp(a->pieces, b->pieces, a->count * sizeof(*a->pieces)) != 0) return false;
    for (uint32_t k = 0; k < a->count; ++k) {
        const ComposePiece* p = &a->pieces[k];
        if (!(p->flags & COMPOSE_PIECE_REPEAT)) continue;
        ComposeRepeatCopy copies[2][COMPOSE_REPEAT_MOST];
        uint32_t n = Compose_repeatCopies(frame, p, rows[0], copies[0]);
        uint32_t m = Compose_repeatCopies(frame, &b->pieces[k], rows[1], copies[1]);
        if (n == 0 || n != m || memcmp(copies[0], copies[1], n * sizeof(*copies[0])) != 0) return false;
    }
    *out = *a;
    if (a->pieces == a->own) out->pieces = out->own;
    return true;
}

#endif
