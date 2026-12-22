#ifndef CTR_VRAMLOAN_H
#define CTR_VRAMLOAN_H

// The Original Trackpad can draw its Bottom outline into an unused range of the application texture.
// Range and display policy for borrowing texture memory.
//
// With native drawing, the application surface draws into the half view at the start of its full-resolution texture
// (makeHalfView). The second layer is the next `off` bytes (bsPrepare), and Split's strip stash the next `off` after
// that (CtrRenderer_bs22Stash), where off is the half view's size rounded up to 4 KiB. The loan is the 240x320 RGBA8
// Bottom target's 307,200 bytes after those three: [3 * off, 3 * off + 307,200), lent only when the full texture
// reaches that far (640x480: [1,523,712, 1,830,912) of 1,998,848). Only the full view writes there, and the full view
// and the half view are never live in the same frame.
//
// The rule, in the renderer's two calls:
// - CtrVramloan_prepare, before the frame (bsPrepare): whether the second layer may go ahead without a Bottom target
//   of its own, and the loan's address, made again whenever the texture's memory changed. A frame that can't lend
//   unlinks the loan's target. A Bottom target the display already holds (bottom dialogue, the magnifier) is used as
//   before: there is nothing to save, and the dialogue keeps drawing where it always has.
// - CtrVramloan_present, in the frame, at the Bottom picture's present: the route for this frame. The loan's target
//   is drawn on (and so transferred at the frame's end) only when this frame's half view is live on the same memory
//   the address was made for. Nothing else draws on it.
// No console types: the host tests compile this as well.

#include <stdbool.h>
#include <stdint.h>

#define CTR_VRAMLOAN_BYTES (240u * 320u * 4u) // the Bottom target's colour buffer: 240x320 RGBA8
#define CTR_VRAMLOAN_ALIGN 0x1000u            // as the second layer's offset (bsApp)

typedef enum {
    CTR_VRAMLOAN_LENT,      // drawn into the loan
    CTR_VRAMLOAN_DEDICATED, // drawn into the Bottom target the display holds (the key off, or a target to reuse)
    CTR_VRAMLOAN_NONE,      // the lab key is off and there is no Bottom target: the invisible pad
    CTR_VRAMLOAN_FULL,      // EXPECTED: the frame isn't drawn native (or wasn't when it was prepared), so no second layer
    CTR_VRAMLOAN_YIELDED,   // EXPECTED: the menu or a test borrows the Bottom screen
    CTR_VRAMLOAN_ROOM,      // UNEXPECTED: native, but the texture doesn't reach the range
    CTR_VRAMLOAN_MOVED,     // UNEXPECTED: the texture's memory changed between the prepare and the present
    CTR_VRAMLOAN_PROOF,     // EXPECTED: proof scene uses the invisible pad
    CTR_VRAMLOAN_PENDING,   // EXPECTED: the dedicated target waits for the next frame's start
    CTR_VRAMLOAN_NO_VRAM,   // UNEXPECTED: the dedicated target could not be allocated
    CTR_VRAMLOAN_NO_TARGET, // UNEXPECTED: no render target or no second layer
    CTR_VRAMLOAN_ROUTES
} CtrVramloanRoute;

#define CTR_VRAMLOAN_NAME_MAX 24
#define CTR_VRAMLOAN_NAMES                                                                          \
    { "lent", "dedicated", "none", "EXPECTED full", "EXPECTED yielded", "UNEXPECTED room",         \
      "UNEXPECTED moved", "EXPECTED proof scene", "EXPECTED pending", "UNEXPECTED no VRAM",         \
      "UNEXPECTED no target" }

// What the renderer knows of the frame when it asks.
typedef struct {
    bool armed;         // the display claim permits the loan
    bool halfLive;      // the half view is live: bsApp, and at present the layer's own memory and target (bsPresent)
    bool yielded;       // bottomYielded
    bool dedicated;     // a Bottom target is in the display's role (bottomTarget)
    uintptr_t base;     // the application texture's memory (the half view's data, the full view's too)
    uint32_t halfBytes; // the half view's size
    uint32_t fullBytes; // the full view's size (appView.tex.size while the half view is live)
    bool dedicatedLinked; // the display target already has a Bottom output link
} CtrVramloanFrame;

// The loan across frames: the memory its address was made for, the offset, and whether its target is linked.
typedef struct {
    uintptr_t base;
    uint32_t at;
    bool linked;
    bool noRoom; // the last prepare found a live half view without room for the range
} CtrVramloan;

// The loan's offset in a texture with these views, or 0: no room.
static inline uint32_t CtrVramloan_offset(uint32_t halfBytes, uint32_t fullBytes) {
    if (halfBytes == 0 || halfBytes > UINT32_MAX / 4u) return 0;
    uint32_t off = (halfBytes + CTR_VRAMLOAN_ALIGN - 1u) & ~(CTR_VRAMLOAN_ALIGN - 1u);
    uint64_t at = 3ull * off;
    return at + CTR_VRAMLOAN_BYTES <= (uint64_t) fullBytes ? (uint32_t) at : 0u;
}

// What the display settings allow, for the claim at battle entry and at every display change (configureScreens,
// outside a frame). The loan exists only on native frames, so it may stand in for the box's own Bottom target only
// when no frame of the session can be drawn full: Drawing native, Smoothing not Full, the standard top, and no 3D
// right eye (stereo Normal, or a model without 3D); otherwise the 3D slider makes a full frame at any moment
// (nativeWanted). A Bottom target the display already holds (magnifier, bottom dialogue) serves the box itself.
typedef struct {
    bool held;        // the display holds a Bottom target (bottomMode Magnifier, or dialogueBottom)
    bool drawingFull; // Drawing Full
    bool smoothFull;  // Smoothing Full
    bool wideTop;     // the wide top mode
    bool rightEye;    // stereoMode != Normal on a model with 3D (the right eye's target is held)
} CtrVramloanDisplay;

typedef enum {
    CTR_VRAMLOAN_CLAIM_HELD,      // use the held target: nothing to save
    CTR_VRAMLOAN_CLAIM_LOAN,      // no Bottom target: every box frame is native, so the loan serves
    CTR_VRAMLOAN_CLAIM_DEDICATED, // a full frame is reachable: claim the 307,200 B target (visible notice if it fails)
} CtrVramloanClaim;

static inline CtrVramloanClaim CtrVramloan_claim(const CtrVramloanDisplay* d) {
    if (d->held) return CTR_VRAMLOAN_CLAIM_HELD;
    if (d->drawingFull || d->smoothFull || d->wideTop || d->rightEye) return CTR_VRAMLOAN_CLAIM_DEDICATED;
    return CTR_VRAMLOAN_CLAIM_LOAN;
}

// A proof scene can publish only through the loan, even if a display target exists.
static inline bool CtrVramloan_allowsPad(bool loanOnly, bool loanClaim, bool dedicated) {
    return !loanOnly || (loanClaim && !dedicated);
}

// Before Bottom draws, after the native view is chosen. True: the Bottom picture can use the loan. *unlink:
// the loan's target must be unlinked from the Bottom screen now (the frame can't lend, or the memory changed).
static inline bool CtrVramloan_prepare(CtrVramloan* l, const CtrVramloanFrame* f, bool* unlink) {
    *unlink = false;
    bool asked = f->armed && f->halfLive && !f->yielded && !f->dedicated;
    uint32_t at = asked ? CtrVramloan_offset(f->halfBytes, f->fullBytes) : 0u;
    l->noRoom = asked && at == 0;
    if (at == 0 || l->base != f->base || l->at != at) {
        *unlink = l->linked;
        l->linked = false;
        l->base = at != 0 ? f->base : 0;
        l->at = at;
    }
    return at != 0;
}

// At the Bottom picture's present, in the frame. CTR_VRAMLOAN_LENT: draw into base + at and link the target (linked
// is set); CTR_VRAMLOAN_DEDICATED: draw into the display's Bottom target; anything else: draw nothing.
// Both renderer callers live in the Original touch area. Keep GCC from
// cloning this decision into ordinary text in release builds.
static inline __attribute__((always_inline)) CtrVramloanRoute
CtrVramloan_present(CtrVramloan* l, const CtrVramloanFrame* f) {
    if (f->yielded) return CTR_VRAMLOAN_YIELDED;
    if (f->dedicated) return CTR_VRAMLOAN_DEDICATED;
    if (!f->halfLive) return CTR_VRAMLOAN_FULL;
    if (!f->armed) return CTR_VRAMLOAN_NONE;
    if (l->at == 0) return l->noRoom ? CTR_VRAMLOAN_ROOM : CTR_VRAMLOAN_FULL;
    if (l->base != f->base || l->at != CtrVramloan_offset(f->halfBytes, f->fullBytes)) return CTR_VRAMLOAN_MOVED;
    l->linked = true;
    return CTR_VRAMLOAN_LENT;
}

// Options can hand back the target after the frame's screen setup has run.
static inline bool CtrVramloan_relink(const CtrVramloanFrame* f) {
    return f->dedicated && !f->yielded && !f->dedicatedLinked;
}

static inline bool CtrVramloan_drawn(CtrVramloanRoute route) {
    return route == CTR_VRAMLOAN_LENT || route == CTR_VRAMLOAN_DEDICATED;
}

static inline bool CtrVramloan_report(uint8_t* last, CtrVramloanRoute route) {
    uint8_t next = (uint8_t) route + 1;
    if (*last == next) return false;
    *last = next;
    return true;
}

// The log's word for each route.
static inline const char* CtrVramloan_name(CtrVramloanRoute route) {
    static const char names[][CTR_VRAMLOAN_NAME_MAX] = CTR_VRAMLOAN_NAMES;
    return (unsigned) route < CTR_VRAMLOAN_ROUTES ? names[route] : "?";
}

#endif
