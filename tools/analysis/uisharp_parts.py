"""Crisp derivation by parts, used by uisharp_derive.derive.

A frame of a battle panel UI sprite becomes a half-size frame whose every pixel is one of the sprite's own colours,
from the player's copy only; nothing is drawn by hand.

1. Parts: the frame's non-backdrop texels split into 8-connected components. A component spanning (nearly) the whole
   sprite is the frame ring (a button's border); the others merge when their column ranges overlap (a bag and its
   tie, a shield and its cross), so a name label's letters, which sit side by side, stay separate parts.
2. Each part gets its own grid: rows and columns in groups of 1-3 texels, chosen by coordinate descent, each pass an
   exact DP over one axis with the other fixed. A group costs the texels its blocks get wrong (an ink texel weighs
   INK, a background one 1, so thin strokes round up), its drift from the half-scale place, and a little for an odd
   size. A part may be one line wider than half (n/2 + 1), so a 1-texel outline on both sides keeps both edges and
   the art inside halves on the same grid as the same art without the outline.
3. A part that is its own mirror image (left-right or top-bottom, 95% of its texels) always gets a mirror-symmetric
   grid on that axis (the X stays an X, the shield stays even), and a symmetric part centred in a button's ring keeps
   the ring's width and height parity on its mirror axes, so it stays centred.
4. Letters (a sprite of more than one part): every row count is ceil(h/2), so letters share a baseline; no mirror
   grid; floor(w/2) wide unless the extra column saves more than GLYPH_WIDE texels. A top or bottom edge rounded at
   one end and square at the other keeps the rounding, and a notch in a left or right edge stays a notch (an R's
   bowl meeting its leg): an R then stays apart from an A at 4 pixels wide.
5. Colours: each block's majority (weighted as in 2); a tie goes to the colour rarer in the sprite. Every component
   of 2 or more texels keeps a pixel (rescue).
6. The base (the sprite with its parts taken out: the ring and the backdrop) keeps the sprite's half size,
   ceil(w/2) x ceil(h/2). Each part is placed with its centre on its source centre / 2, rounded (letters on the top
   row); parts that had a gap between them in the source keep at least one pixel between them. A word ends no later
   than its source ink, halved: while it would, the letter that loses the fewest texels by one column less narrows
   (a narrow last letter, which would otherwise touch the label beside it).
"""
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import uisharp_derive as ud  # noqa: E402

PLACE = 0.6   # cost per texel^2 of a cut's drift from 2k
ODD = 0.75    # cost of a 1- or 3-texel group
SYM = 0.95    # share of texels that must match the mirror image for a symmetric grid
GLYPH_WIDE = 3.5  # texels an odd-width letter's extra column must save
INK = 1.5     # weight of an ink texel a block loses (a lost background texel weighs 1): thin strokes round up
MIRROR_AND = 1  # a left-right symmetric part on a mirror grid keeps only the pixels its mirror image also has


def axis_dp(a, hist, empty, fixed_t=None, max_odd=None, narrow=False, parity=None):
    """Groups of the lines of `a` (n lines) given hist[n, groups, colours], with at most max_odd groups of 1 or 3
    (default: 1 for an odd n, 2 for an even one). Returns (groups, cost)."""
    n = a.shape[0]
    if max_odd is None:
        max_odd = 1 if n % 2 else 2
    tmax = (n + 1) // 2 + 1
    inf = float('inf')
    f = np.full((n + 1, tmax + 1, max_odd + 1), inf)
    back = np.zeros((n + 1, tmax + 1, max_odd + 1), np.int32)
    f[0, 0, 0] = 0.0
    errc = {}
    for j in range(n):
        for s in (1, 2, 3, 4):
            if j + s <= n:
                h = hist[j:j + s].sum(axis=0)
                errc[j, s] = float((h.sum(axis=1) - h.max(axis=1)).sum())
    for k in range(1, tmax + 1):
        for i in range(1, n + 1):
            for s in (1, 2, 3, 4):
                j = i - s
                if j < 0:
                    continue
                if s == 4 and not empty[j:i].all():
                    continue
                odd = 1 if s in (1, 3) else 0
                for o in range(odd, max_odd + 1):
                    prev = f[j, k - 1, o - odd]
                    if prev == inf:
                        continue
                    cost = prev + errc[j, s] + ODD * odd + PLACE * (i - 2 * k) ** 2 * (0 if i == n else 1)
                    if cost < f[i, k, o]:
                        f[i, k, o] = cost
                        back[i, k, o] = s
    ks = [fixed_t] if fixed_t else [k for k in range(max(1, n // 2), n // 2 + 2) if parity is None or k % 2 == parity]
    best = None
    for k in ks:
        for o in range(max_odd + 1):
            c = f[n, k, o] + ((0.3 if 2 * k > n - 1 else 0.0) if narrow else (0.3 if 2 * k != n and 2 * k != n + 1 else 0.0))
            if c < inf and (best is None or c < best[0]):
                best = (c, k, o)
    if best is None:
        return None, inf
    _, k, o = best
    groups, i = [], n
    for kk in range(k, 0, -1):
        s = int(back[i, kk, o])
        groups.append((i - s, i))
        i -= s
        o -= 1 if s in (1, 3) else 0
    return groups[::-1], float(best[0])


def weights(ncol, bg=0):
    """Per-colour weight of a texel a block gets wrong: INK for ink, 1 for the background."""
    w = np.full(ncol, INK)
    w[bg] = 1.0
    return w


def line_hist(a, other, ncol, wt):
    n = a.shape[0]
    hist = np.zeros((n, len(other), ncol))
    for g, (p, q) in enumerate(other):
        for r in range(n):
            hist[r, g] = np.bincount(a[r, p:q], minlength=ncol) * wt
    return hist


def axis_groups(lab, other, ncol, axis, sym, wt, fixed_t=None, narrow=False, parity=None):
    """The best mirror-symmetric grid when the part is its own mirror image (the X and the shield
    stay clean and even), else the free DP's grid."""
    a = lab if axis == 0 else lab.T
    n = a.shape[0]
    empty = np.array([not a[r].any() for r in range(n)])
    hist = line_hist(a, other, ncol, wt)
    free, fc = axis_dp(a, hist, empty, fixed_t=fixed_t, narrow=narrow, parity=parity)
    if not sym or n < 4:
        return free
    best = None
    m = n // 2
    centres = [(m, m), (m - 1, m + 1)] if n % 2 == 0 else [(m, m + 1), (m - 1, m + 2)]
    totals = [fixed_t] if fixed_t else sorted(t for t in {n // 2 - 1, n // 2, n // 2 + 1}
                                              if parity is None or t % 2 == parity)
    for lo, hi in centres:  # the left half is [0, lo), the centre group [lo, hi), the right half its mirror
        if lo <= 0:
            continue
        for t_total in totals:
            t_left = (t_total - (1 if hi > lo else 0)) // 2
            if t_left < 1 or 2 * t_left + (1 if hi > lo else 0) != t_total:
                continue
            g, c = axis_dp(a[:lo], hist[:lo], empty[:lo], fixed_t=t_left)
            if g is None:
                continue
            h = hist[lo:hi].sum(axis=0)
            cc = 2 * c + float((h.sum(axis=1) - h.max(axis=1)).sum()) + (ODD if hi - lo in (1, 3) else 0)
            mid = [(lo, hi)] if hi > lo else []
            full = g + mid + [(n - q, n - p) for p, q in reversed(g)]
            if best is None or cc < best[1]:
                best = (full, cc)
    if n % 2:  # the centre texel shared by the two middle groups: an even count, still mirror-symmetric
        for t_total in totals:
            if t_total % 2 or t_total < 2:
                continue
            g, c = axis_dp(a[:m + 1], hist[:m + 1], empty[:m + 1], fixed_t=t_total // 2)
            if g is None:
                continue
            full = g + [(n - q, n - p) for p, q in reversed(g)]
            if best is None or 2 * c < best[1]:
                best = (full, 2 * c)
    if best:
        return best[0]
    return free


def grid_error(lab, rg, cg, ncol, wt):
    """Weighted texels the grid's blocks get wrong (each block one colour), plus ODD per odd group."""
    e = 0.0
    for i, j in rg:
        for a, b in cg:
            c = np.bincount(lab[i:j, a:b].ravel(), minlength=ncol) * wt
            e += c.sum() - c.max()
    return e + ODD * sum(1 for g in list(rg) + list(cg) if (g[1] - g[0]) in (1, 3))


def part_grid(lab, ncol, glyph=False, width=None, base=False, parity=None, parity_y=None):
    """Row and column groups of one part, and whether it is mirror-symmetric left-right and top-bottom.

    A glyph (a letter of a name label) keeps every row count at ceil(h/2), so letters share a baseline, gets no
    mirror grid, and is floor(w/2) wide unless the extra column saves more than GLYPH_WIDE texels (a 9-texel letter
    whose ninth column is a rounded corner stays 4 wide; an N's diagonal needs 5).

    Any other part may be one column or row wider than half (n/2 + 1 for an even n), so a 1-texel outline on both
    sides keeps both its edges and the art inside halves on the same grid as the same art without the
    outline. `parity` and `parity_y` (0 or 1) fix a mirror-symmetric part's width
    and height parity on its mirror axes: a symmetric part centred in a button's ring then stays centred.

    The base (a button's ring, or nothing) keeps the sprite's half size, ceil(w/2) x ceil(h/2), with no mirror."""
    h, w = lab.shape
    wt = weights(ncol)
    if glyph and width is None and w % 2:
        lo = part_grid(lab, ncol, True, w // 2)
        hi = part_grid(lab, ncol, True, (w + 1) // 2)
        if lo is None or hi is None:
            return hi or lo
        el, eh = grid_error(lab, lo[0], lo[1], ncol, wt), grid_error(lab, hi[0], hi[1], ncol, wt)
        return hi if el - eh > GLYPH_WIDE else lo
    m = lab > 0
    symx = bool(m.any() and (lab == lab[:, ::-1])[m | m[:, ::-1]].mean() >= SYM) and not glyph and not base
    symy = bool(m.any() and (lab == lab[::-1, :])[m | m[::-1, :]].mean() >= SYM) and not glyph and not base
    if glyph:
        tx, ty = width or w // 2, (h + 1) // 2
    elif base:
        tx, ty = (w + 1) // 2, (h + 1) // 2
    else:
        tx = ty = None
    rg = [(i, min(h, i + 2)) for i in range(0, h, 2)]
    cg = [(i, min(w, i + 2)) for i in range(0, w, 2)]
    for _ in range(4):
        cg2 = axis_groups(lab, rg, ncol, 1, symx, wt, fixed_t=tx, parity=parity if symx else None)
        if cg2 is None:
            return None
        rg2 = axis_groups(lab, cg2, ncol, 0, symy, wt, fixed_t=ty, parity=parity_y if symy else None)
        if cg2 == cg and rg2 == rg:
            break
        cg, rg = cg2, rg2
    return rg, cg, symx, symy


def colour_blocks(lab, rg, cg, ncol, area, wt):
    out = np.zeros((len(rg), len(cg)), np.int32)
    for r, (i, j) in enumerate(rg):
        for k, (a, b) in enumerate(cg):
            cnt = np.bincount(lab[i:j, a:b].ravel(), minlength=ncol) * wt
            best = cnt.max()
            out[r, k] = min((c for c in range(ncol) if cnt[c] == best), key=lambda c: (c == 0, area[c], c))
    h, w = lab.shape
    rowof = np.zeros(h, int)
    for r, (i, j) in enumerate(rg):
        rowof[i:j] = r
    colof = np.zeros(w, int)
    for k, (a, b) in enumerate(cg):
        colof[a:b] = k
    for c in range(1, ncol):
        for comp in ud.components(list(zip(*np.where(lab == c)))):
            if len(comp) < 2:
                continue
            blocks = {}
            for y, x in comp:
                key = (rowof[y], colof[x])
                blocks[key] = blocks.get(key, 0) + 1
            if any(out[key] == c for key in blocks):
                continue
            out[max(sorted(blocks), key=lambda key: blocks[key])] = c
    return out


def round_corners(sub, po):
    """A letter's top or bottom edge with one end rounded (the corner texel empty, both its neighbours along the edges
    ink) and the other end square keeps the rounding: an R (square top-left, rounded top-right) then stays apart from
    an A (both rounded) at 4 pixels wide. An edge rounded at both ends, or at neither, is left as it is."""
    h, w = sub.shape
    ph, pw = po.shape
    if ph < 3 or pw < 3:
        return po

    def rounded(y, x, dy, dx):
        return sub[y, x] == 0 and sub[y + dy, x] > 0 and sub[y, x + dx] > 0

    def square(y, x):
        return sub[y, x] > 0
    po = po.copy()
    for y, dy, oy in ((0, 1, 0), (h - 1, -1, ph - 1)):
        for (x, dx, ox), (xo, oxo) in (((0, 1, 0), (w - 1, pw - 1)), ((w - 1, -1, pw - 1), (0, 0))):
            if rounded(y, x, dy, dx) and square(y, xo) and po[oy, ox] > 0 and po[oy + dy, ox] > 0                     and po[oy, ox + dx] > 0:
                po[oy, ox] = 0
    return po


def keep_notches(sub, po, prg, pcg):
    """A notch in a letter's left or right edge (edge texels empty for a whole row group, with ink in that edge column
    just above and just below it) stays a notch: the R's bowl meets its leg there. The pixel is cleared when the
    pixel inward of it is ink."""
    h, w = sub.shape
    po = po.copy()
    for x, k, dk in ((0, 0, 1), (w - 1, len(pcg) - 1, -1)):
        col = sub[:, x] > 0
        for r, (i, j) in enumerate(prg):
            if i == 0 or j == h or col[i:j].any() or not (col[i - 1] and col[j]):
                continue
            if po[r, k] > 0 and po[r, k + dk] > 0:
                po[r, k] = 0
    return po


def interior(sub):
    """(key, box) of a part's interior: the bounding box of its fill, as a pattern of 0 (no ink), 1 (the fill) and 2
    (other ink), so two frames of the same art in other colours share a key. The outline colour is the commonest ink
    on the part's edge (its first and last rows and columns); the fill is the commonest other ink. The key is the
    pattern's shape and texels; box is (y0, y1, x0, x1) in the part. (None, None) for a part of one colour."""
    edge = np.concatenate([sub[0], sub[-1], sub[:, 0], sub[:, -1]])
    ecnt = np.bincount(edge, minlength=int(sub.max()) + 1)
    ecnt[0] = 0
    cnt = np.bincount(sub.ravel())
    cnt[0] = 0
    if ecnt.any():
        cnt[int(np.argmax(ecnt))] = 0
    if not cnt.any():
        return None, None
    fill = int(np.argmax(cnt))
    ys, xs = np.where(sub == fill)
    y0, y1, x0, x1 = int(ys.min()), int(ys.max()) + 1, int(xs.min()), int(xs.max()) + 1
    box = sub[y0:y1, x0:x1]
    pat = np.where(box == 0, 0, np.where(box == fill, 1, 2)).astype(np.uint8)
    return (pat.shape, pat.tobytes()), (y0, y1, x0, x1)


def outer_groups(n0, n1, n):
    """Groups for the lines outside an interior [n0, n1) of n lines: pairs counted outward from the interior's edge, a
    single line at the far end when the count is odd."""
    before = [(max(0, i - 2), i) for i in range(n0, 0, -2)][::-1]
    after = [(i, min(n, i + 2)) for i in range(n1, n, 2)]
    return before, after


def joint_grids(imgs):
    """Shared interior grids for a set of frames (RGBA): for each interior
    pattern (see interior) that two or more single-part frames without a ring share while their whole parts differ
    (the same art inside different outlines), one grid derived from the pattern
    alone. Pass the result to derive_parts(shared=...): each such part then halves its interior on that grid and its
    own outline outside it, so the interior comes out the same in each. Keyed by texels, not by names."""
    seen = {}
    for img in imgs:
        lab, cols = ud.labels(img)
        area = np.bincount(lab.ravel(), minlength=len(cols))
        parts, ring = parts_of(lab, int(np.argmax(area)))
        if ring is not None or len(parts) != 1:
            continue
        y0, y1, x0, x1, m = parts[0]
        sub = np.where(m[y0:y1, x0:x1], lab[y0:y1, x0:x1], 0)
        key, box = interior(sub)
        if key is None:
            continue
        seen.setdefault(key, set()).add((sub.shape, (sub > 0).tobytes(), box))
    out = {}
    for key, members in seen.items():
        if len(members) < 2:
            continue
        shape, raw = key
        pat = np.frombuffer(raw, np.uint8).reshape(shape).astype(np.int64)
        rg, cg, _, _ = part_grid(pat, 3)
        out[key] = (rg, cg)
    return out


def parts_of(lab, backdrop):
    """[(y0, y1, x0, x1, mask)] parts, and the ring mask (or None)."""
    h, w = lab.shape
    ink = lab != backdrop
    comps = ud.components(list(zip(*np.where(ink))))
    ring = np.zeros((h, w), bool)
    boxes = []
    for comp in comps:
        ys = [p[0] for p in comp]
        xs = [p[1] for p in comp]
        if min(xs) <= 1 and max(xs) >= w - 2 and min(ys) <= 1 and max(ys) >= h - 8:
            for y, x in comp:
                ring[y, x] = True
            continue
        boxes.append([min(ys), max(ys) + 1, min(xs), max(xs) + 1, comp])
    merged = True
    while merged:
        merged = False
        for i in range(len(boxes)):
            for j in range(i + 1, len(boxes)):
                a, b = boxes[i], boxes[j]
                if a[2] < b[3] and b[2] < a[3]:
                    boxes[i] = [min(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), max(a[3], b[3]), a[4] + b[4]]
                    del boxes[j]
                    merged = True
                    break
            if merged:
                break
    out = []
    for y0, y1, x0, x1, comp in sorted(boxes, key=lambda b: b[2]):
        m = np.zeros((h, w), bool)
        for y, x in comp:
            m[y, x] = True
        out.append((y0, y1, x0, x1, m))
    return out, (ring if ring.any() else None)


def derive_parts(img, info=None, shared=None):
    """The crisp half-size RGBA of one frame (cut to what is drawn); `info`, a list, gets one line
    per part (its source box, output size and place, and its row and column groups). `shared`: joint_grids()'s
    result for the frames this one is shown with."""
    lab, cols = ud.labels(img)
    ncol = len(cols)
    h, w = lab.shape
    area = np.bincount(lab.ravel(), minlength=ncol)
    backdrop = int(np.argmax(area))
    parts, ring = parts_of(lab, backdrop)
    # Base: the sprite without its parts.
    base = lab.copy()
    for _, _, _, _, m in parts:
        base[m] = backdrop
    rg, cg, _, _ = part_grid(base, ncol, base=True)
    out = colour_blocks(base, rg, cg, ncol, area, np.ones(ncol))
    H, W = out.shape
    if ring is not None:  # the ring's rows, in the source and in the output (the label rows below it are cut)
        opaque = np.array([c[3] > 0 for c in cols])[lab]
        rr = np.where((ring & opaque).any(axis=1))[0]
        if not len(rr):  # a ring of transparent texels only (an empty frame's edge): its own rows
            rr = np.where(ring.any(axis=1))[0]
        ring_y0, ring_y1 = int(rr[0]), int(rr[-1]) + 1
        ring_rows = sum(1 for i, j in rg if i < ring_y1 and j > ring_y0)
    wt = weights(ncol)
    grids = []
    for y0, y1, x0, x1, m in parts:
        sub = np.where(m[y0:y1, x0:x1], lab[y0:y1, x0:x1], 0)
        # inside a part, the backdrop is label 0 (no ink)
        centred = ring is not None and abs(x0 + x1 - w) <= 1
        centred_y = ring is not None and abs(y0 + y1 - ring_y0 - ring_y1) <= 1
        key, box = interior(sub) if shared and len(parts) == 1 and ring is None else (None, None)
        if key in (shared or {}):
            rg_i, cg_i = shared[key]
            sh, sw = sub.shape
            rb, ra = outer_groups(box[0], box[1], sh)
            cb, ca = outer_groups(box[2], box[3], sw)
            m_ = sub > 0
            g = (rb + [(i + box[0], j + box[0]) for i, j in rg_i] + ra,
                 cb + [(i + box[2], j + box[2]) for i, j in cg_i] + ca,
                 bool((m_ == m_[:, ::-1]).mean() >= SYM), False)
        else:
            g = part_grid(sub, ncol, glyph=len(parts) > 1, parity=W % 2 if centred else None,
                          parity_y=ring_rows % 2 if centred_y else None)
        grids.append([sub, g])

    def place():
        """Each part's left column: its centre on its source centre / 2, rounded; parts with a gap between them in
        the source keep at least one pixel between them."""
        xs, prev_end, prev_src_end = [], None, None
        for (y0, y1, x0, x1, m), (sub, g) in zip(parts, grids):
            pw = len(g[1])
            ox = int(np.floor((x0 + x1) / 4.0 - pw / 2.0 + 0.5))
            if prev_end is not None and x0 > prev_src_end + 1 and ox < prev_end + 2:
                ox = prev_end + 2
            xs.append(ox)
            prev_end, prev_src_end = ox + pw - 1, x1 - 1
        return xs

    xs = place()
    if len(parts) > 1:
        # A word is no wider than the source's halved: while its last letter ends past ceil(x1 / 2) (into the
        # label beside it), the letter that loses the fewest texels by one column less gets narrower.
        limit = (parts[-1][3] + 1) // 2
        while xs[-1] + len(grids[-1][1][1]) > limit:
            best = None
            for i, (sub, g) in enumerate(grids):
                pw = len(g[1])
                if pw <= 2:
                    continue
                g2 = part_grid(sub, ncol, True, pw - 1)
                if g2 is None:  # no grid that narrow (groups are 1-3 texels, with few odd ones)
                    continue
                d = grid_error(sub, g2[0], g2[1], ncol, wt) - grid_error(sub, g[0], g[1], ncol, wt)
                if best is None or d < best[0]:
                    best = (d, i, g2)
            if best is None:
                break
            grids[best[1]][1] = best[2]
            xs = place()
    for (y0, y1, x0, x1, m), (sub, (prg, pcg, sx, sy)), ox in zip(parts, grids, xs):
        po = colour_blocks(sub, prg, pcg, ncol, area, wt)
        cw = [b - a for a, b in pcg]
        if MIRROR_AND and sx and cw == cw[::-1]:  # rule 3: the near-mirror source's odd texel doesn't tip one side
            po = np.where(po == po[:, ::-1], po, 0)
        if len(parts) > 1:
            po = keep_notches(sub, round_corners(sub, po), prg, pcg)
        ph, pw = po.shape
        oy = y0 // 2 if len(parts) > 1 else int(np.floor((y0 + y1) / 4.0 - ph / 2.0 + 0.5))
        oy = max(0, oy)
        if oy + ph > H:  # a part taller than the base's rows (an all-transparent base packs its rows)
            out = np.pad(out, ((0, oy + ph - H), (0, 0)), constant_values=backdrop)
            H = out.shape[0]
        if info is not None:
            info.append('part x %d-%d y %d-%d -> %dx%d at %d,%d rows %s cols %s%s%s' % (
                x0, x1, y0, y1, pw, ph, ox, oy, [b - a for a, b in prg], [b - a for a, b in pcg],
                ' symx' if sx else '', ' symy' if sy else ''))
        if ox + pw > W:
            pad = ox + pw - W
            out = np.pad(out, ((0, 0), (0, pad)), constant_values=backdrop)
            W = out.shape[1]
        sel = po > 0
        out[oy:oy + ph, ox:ox + pw][sel] = po[sel]
    return np.array(cols, np.uint8)[out]
