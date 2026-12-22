"""Derive crisp half-size versions of UNDERTALE's battle buttons from the player's own data.

The 3DS top screen shows the 640x480 room at half scale. A button is drawn 1:1 in 640-space, so at native size each
output pixel is one 2x2 block of the sprite, and averaging the blocks gives a soft picture, lopsided where the art's
strokes sit at odd offsets. derive() makes a half-size frame whose every pixel is one of the sprite's own colours, by
parts (uisharp_parts.py: each icon and letter gets its own grid, mirror-symmetric art a mirror-symmetric one).
Corrections exist only as patch instructions (PATCHES: which derived pixel to clear or ink, never pixel data).
crispart_pack.py writes the frames; its output belongs in a git-ignored build folder.
"""
import bz2
import io
import re
import struct
import sys

import numpy as np

# Pixel edits to derived frames, for what no derivation rule gives. Instructions only, never pixel data:
# (sprite, frames) -> (what it fixes,
# [(x, y, before, after)]) in the derived frame's pixels, where 'ink' is the colour of the frame's own derived pixel
# (0, 0) (the button's ring: orange, or yellow when selected), 'bg' that of pixel (1, 1) (its black inside) and 'half'
# (an `after` only) the ink at half brightness, rounded up, at the ink's alpha: the 3DS draws a frame as its ink times
# the draw's colour, so a half square stays half of the tinted ink. A frame
# is patched only when every `before` holds in the derivation from the player's copy; otherwise it is left as derived
# and reported.
PATCHES = {}

# UNDERTALE's battle buttons (hudart, every mode): the icon of each idle frame redrawn at half size
# (the selected frames show the heart in its place). The Japanese, hollow (Asgore) and MERCY-only
# (spr_mercybutton_normal) sprites carry the same icons; a list is shared where their derived frames are the same.
# SAVE's star (Asriel's fight) is a drawing of its own: 13x11 and symmetric, its 20 edge squares half shade.
# The sword and the X are redrawn for every button that carries them, Japanese and hollow included. The bag's cell
# (9, 11) and the English letters (x 14 on) are redrawn too, the same letters on the selected and hollow English
# frames, whose letter areas derive the same as the idle frame's.
#
_UT_SWORD = [(9, 4, 'ink', 'bg'), (8, 6, 'ink', 'bg'), (7, 8, 'ink', 'bg'), (7, 9, 'ink', 'bg'),
             (6, 11, 'ink', 'bg'), (5, 13, 'ink', 'bg'), (5, 14, 'ink', 'bg'), (9, 14, 'bg', 'ink'),
             (4, 16, 'ink', 'bg')]
_UT_ARCS = [(10, 6, 'ink', 'bg'), (8, 7, 'ink', 'bg'), (9, 7, 'bg', 'ink'), (11, 7, 'ink', 'bg'),
            (7, 8, 'bg', 'ink'), (9, 8, 'ink', 'bg'), (10, 8, 'bg', 'ink'), (11, 8, 'ink', 'bg'),
            (5, 9, 'bg', 'ink'), (6, 9, 'ink', 'bg'), (7, 9, 'ink', 'bg'), (8, 9, 'bg', 'ink'), (9, 9, 'ink', 'bg'),
            (10, 9, 'bg', 'ink'), (11, 9, 'ink', 'bg'), (6, 10, 'bg', 'ink'), (7, 10, 'ink', 'bg'),
            (8, 10, 'bg', 'ink'), (9, 10, 'ink', 'bg'), (10, 10, 'bg', 'ink'), (11, 10, 'ink', 'bg'),
            (6, 11, 'bg', 'ink'), (7, 11, 'ink', 'bg'), (8, 11, 'bg', 'ink'), (9, 11, 'ink', 'bg'),
            (10, 11, 'bg', 'ink'), (11, 11, 'ink', 'bg'), (5, 12, 'bg', 'ink'), (6, 12, 'ink', 'bg'),
            (7, 12, 'ink', 'bg'), (8, 12, 'bg', 'ink'), (9, 12, 'ink', 'bg'), (10, 12, 'bg', 'ink'),
            (11, 12, 'ink', 'bg'), (7, 13, 'bg', 'ink'), (8, 13, 'ink', 'bg'), (11, 13, 'ink', 'bg'),
            (9, 14, 'bg', 'ink'), (10, 14, 'ink', 'bg')]
_UT_BAG = [(7, 5, 'bg', 'ink'), (8, 5, 'ink', 'bg'), (10, 5, 'ink', 'bg'), (6, 6, 'ink', 'bg'),
           (7, 6, 'bg', 'ink'), (8, 6, 'ink', 'bg'), (10, 6, 'ink', 'bg'), (5, 7, 'bg', 'ink'),
           (9, 8, 'ink', 'bg'), (7, 9, 'ink', 'bg'), (8, 9, 'ink', 'bg'), (5, 10, 'bg', 'ink'),
           (6, 10, 'bg', 'ink'), (7, 10, 'bg', 'ink'), (5, 11, 'bg', 'ink'), (9, 11, 'bg', 'ink'),
           (4, 12, 'bg', 'ink'), (7, 12, 'ink', 'bg'), (8, 12, 'ink', 'bg'), (4, 13, 'bg', 'ink'),
           (6, 13, 'ink', 'bg'), (4, 14, 'bg', 'ink'), (6, 14, 'ink', 'bg'), (9, 14, 'ink', 'bg'),
           (4, 15, 'bg', 'ink'), (7, 15, 'ink', 'bg'), (8, 15, 'ink', 'bg'), (9, 15, 'bg', 'ink'),
           (11, 16, 'ink', 'bg'), (10, 17, 'ink', 'bg')]
_UT_X = [(8, 11, 'ink', 'bg'), (9, 12, 'ink', 'bg'), (5, 13, 'bg', 'ink'), (6, 13, 'ink', 'bg'),
         (5, 15, 'ink', 'bg'), (11, 15, 'ink', 'bg')]
_UT_X_JA = [(10, 6, 'ink', 'bg'), (11, 6, 'bg', 'ink'), (8, 11, 'ink', 'bg'), (9, 12, 'ink', 'bg'),
            (10, 12, 'bg', 'ink'), (5, 13, 'bg', 'ink'), (6, 13, 'ink', 'bg'), (10, 14, 'ink', 'bg'),
            (11, 14, 'bg', 'ink'), (5, 15, 'ink', 'bg'), (10, 15, 'ink', 'bg')]
_UT_STAR = [(8, 4, 'bg', 'half'), (8, 5, 'bg', 'ink'), (7, 6, 'bg', 'half'), (8, 6, 'bg', 'ink'), (9, 6, 'ink', 'half'),
            (7, 7, 'bg', 'half'), (8, 7, 'bg', 'ink'), (9, 7, 'ink', 'half'), (6, 8, 'bg', 'half'), (7, 8, 'bg', 'ink'),
            (10, 8, 'ink', 'half'), (5, 9, 'bg', 'half'), (6, 9, 'bg', 'ink'), (11, 9, 'bg', 'half'),
            (3, 10, 'bg', 'half'), (13, 10, 'ink', 'half'), (5, 11, 'bg', 'half'), (11, 11, 'ink', 'half'),
            (12, 11, 'ink', 'bg'), (6, 12, 'bg', 'half'), (7, 12, 'bg', 'ink'), (10, 12, 'ink', 'half'),
            (7, 13, 'bg', 'half'), (8, 13, 'bg', 'ink'), (9, 13, 'ink', 'half'), (7, 14, 'bg', 'half'),
            (8, 14, 'bg', 'ink'), (9, 14, 'ink', 'half'), (8, 15, 'bg', 'ink'), (8, 16, 'bg', 'half')]
_EN_FIGHT = [(39, 4, 'ink', 'bg'), (42, 4, 'ink', 'bg'), (52, 4, 'bg', 'ink'), (52, 5, 'bg', 'ink'),
             (21, 6, 'bg', 'ink'), (23, 6, 'bg', 'ink'), (28, 6, 'bg', 'ink'), (45, 6, 'bg', 'ink'),
             (47, 6, 'ink', 'bg'), (49, 6, 'bg', 'ink'), (52, 6, 'bg', 'ink'), (47, 7, 'ink', 'bg'),
             (49, 7, 'bg', 'ink'), (47, 8, 'ink', 'bg'), (49, 8, 'bg', 'ink'), (47, 9, 'ink', 'bg'),
             (49, 9, 'bg', 'ink'), (47, 10, 'ink', 'bg'), (49, 10, 'bg', 'ink'), (47, 11, 'ink', 'bg'),
             (49, 11, 'bg', 'ink'), (47, 12, 'ink', 'bg'), (49, 12, 'bg', 'ink'), (47, 13, 'ink', 'bg'),
             (49, 13, 'bg', 'ink'), (47, 14, 'ink', 'bg'), (49, 14, 'bg', 'ink'), (24, 15, 'ink', 'bg'),
             (27, 15, 'ink', 'bg'), (32, 15, 'ink', 'bg'), (33, 15, 'ink', 'bg'), (47, 15, 'ink', 'bg'),
             (49, 15, 'bg', 'ink'), (47, 16, 'ink', 'bg'), (49, 16, 'bg', 'ink'), (18, 17, 'bg', 'ink'),
             (39, 17, 'ink', 'bg'), (42, 17, 'ink', 'bg'), (46, 17, 'ink', 'bg'), (50, 17, 'bg', 'ink')]
_EN_ACT = [(17, 4, 'ink', 'bg'), (30, 4, 'ink', 'bg'), (42, 4, 'ink', 'bg'), (51, 4, 'bg', 'ink'),
           (26, 5, 'bg', 'ink'), (39, 5, 'bg', 'ink'), (42, 5, 'ink', 'bg'), (51, 5, 'bg', 'ink'),
           (26, 6, 'bg', 'ink'), (39, 6, 'bg', 'ink'), (43, 6, 'bg', 'ink'), (45, 6, 'ink', 'bg'),
           (48, 6, 'bg', 'ink'), (51, 6, 'bg', 'ink'), (26, 7, 'bg', 'ink'), (32, 7, 'bg', 'ink'),
           (33, 7, 'bg', 'ink'), (39, 7, 'bg', 'ink'), (45, 7, 'ink', 'bg'), (48, 7, 'bg', 'ink'),
           (26, 8, 'bg', 'ink'), (32, 8, 'bg', 'ink'), (36, 8, 'ink', 'bg'), (39, 8, 'bg', 'ink'),
           (45, 8, 'ink', 'bg'), (48, 8, 'bg', 'ink'), (26, 9, 'bg', 'ink'), (32, 9, 'bg', 'ink'),
           (45, 9, 'ink', 'bg'), (48, 9, 'bg', 'ink'), (26, 10, 'bg', 'ink'), (32, 10, 'bg', 'ink'),
           (45, 10, 'ink', 'bg'), (48, 10, 'bg', 'ink'), (26, 11, 'bg', 'ink'), (32, 11, 'bg', 'ink'),
           (45, 11, 'ink', 'bg'), (48, 11, 'bg', 'ink'), (26, 12, 'bg', 'ink'), (32, 12, 'bg', 'ink'),
           (36, 12, 'ink', 'bg'), (39, 12, 'bg', 'ink'), (45, 12, 'ink', 'bg'), (48, 12, 'bg', 'ink'),
           (26, 13, 'bg', 'ink'), (32, 13, 'bg', 'ink'), (36, 13, 'ink', 'bg'), (39, 13, 'bg', 'ink'),
           (45, 13, 'ink', 'bg'), (48, 13, 'bg', 'ink'), (26, 14, 'bg', 'ink'), (32, 14, 'bg', 'ink'),
           (33, 14, 'bg', 'ink'), (39, 14, 'bg', 'ink'), (45, 14, 'ink', 'bg'), (48, 14, 'bg', 'ink'),
           (26, 15, 'bg', 'ink'), (39, 15, 'bg', 'ink'), (45, 15, 'ink', 'bg'), (48, 15, 'bg', 'ink'),
           (26, 16, 'bg', 'ink'), (39, 16, 'bg', 'ink'), (45, 16, 'ink', 'bg'), (48, 16, 'bg', 'ink'),
           (20, 17, 'bg', 'ink'), (23, 17, 'bg', 'ink'), (26, 17, 'bg', 'ink'), (30, 17, 'ink', 'bg'),
           (43, 17, 'ink', 'bg'), (44, 17, 'ink', 'bg')]
_EN_ITEM = [(22, 4, 'bg', 'ink'), (24, 4, 'ink', 'bg'), (31, 4, 'bg', 'ink'), (32, 4, 'bg', 'ink'),
            (33, 4, 'ink', 'bg'), (34, 4, 'ink', 'bg'), (39, 4, 'bg', 'ink'), (40, 4, 'bg', 'ink'),
            (42, 4, 'ink', 'bg'), (45, 4, 'bg', 'ink'), (47, 4, 'ink', 'bg'), (50, 4, 'bg', 'ink'),
            (22, 5, 'bg', 'ink'), (24, 5, 'ink', 'bg'), (31, 5, 'bg', 'ink'), (32, 5, 'bg', 'ink'),
            (33, 5, 'ink', 'bg'), (34, 5, 'ink', 'bg'), (39, 5, 'bg', 'ink'), (40, 5, 'bg', 'ink'),
            (42, 5, 'ink', 'bg'), (50, 5, 'bg', 'ink'), (15, 6, 'bg', 'ink'), (17, 6, 'ink', 'bg'),
            (19, 6, 'bg', 'ink'), (22, 6, 'bg', 'ink'), (25, 6, 'bg', 'ink'), (26, 6, 'ink', 'bg'),
            (27, 6, 'ink', 'bg'), (28, 6, 'bg', 'ink'), (29, 6, 'bg', 'ink'), (32, 6, 'bg', 'ink'),
            (33, 6, 'ink', 'bg'), (34, 6, 'ink', 'bg'), (35, 6, 'bg', 'ink'), (36, 6, 'bg', 'ink'),
            (40, 6, 'bg', 'ink'), (42, 6, 'ink', 'bg'), (50, 6, 'bg', 'ink'), (17, 7, 'ink', 'bg'),
            (19, 7, 'bg', 'ink'), (26, 7, 'ink', 'bg'), (27, 7, 'ink', 'bg'), (28, 7, 'bg', 'ink'),
            (29, 7, 'bg', 'ink'), (33, 7, 'ink', 'bg'), (34, 7, 'ink', 'bg'), (35, 7, 'bg', 'ink'),
            (36, 7, 'bg', 'ink'), (42, 7, 'ink', 'bg'), (50, 7, 'bg', 'ink'), (17, 8, 'ink', 'bg'),
            (19, 8, 'bg', 'ink'), (26, 8, 'ink', 'bg'), (27, 8, 'ink', 'bg'), (28, 8, 'bg', 'ink'),
            (29, 8, 'bg', 'ink'), (33, 8, 'ink', 'bg'), (34, 8, 'ink', 'bg'), (35, 8, 'bg', 'ink'),
            (36, 8, 'bg', 'ink'), (42, 8, 'ink', 'bg'), (44, 8, 'bg', 'ink'), (45, 8, 'ink', 'bg'),
            (47, 8, 'bg', 'ink'), (48, 8, 'ink', 'bg'), (50, 8, 'bg', 'ink'), (17, 9, 'ink', 'bg'),
            (19, 9, 'bg', 'ink'), (26, 9, 'ink', 'bg'), (27, 9, 'ink', 'bg'), (28, 9, 'bg', 'ink'),
            (29, 9, 'bg', 'ink'), (33, 9, 'ink', 'bg'), (34, 9, 'ink', 'bg'), (35, 9, 'bg', 'ink'),
            (36, 9, 'bg', 'ink'), (42, 9, 'ink', 'bg'), (44, 9, 'bg', 'ink'), (45, 9, 'ink', 'bg'),
            (47, 9, 'bg', 'ink'), (48, 9, 'ink', 'bg'), (50, 9, 'bg', 'ink'), (17, 10, 'ink', 'bg'),
            (19, 10, 'bg', 'ink'), (26, 10, 'ink', 'bg'), (27, 10, 'ink', 'bg'), (28, 10, 'bg', 'ink'),
            (29, 10, 'bg', 'ink'), (33, 10, 'ink', 'bg'), (34, 10, 'ink', 'bg'), (39, 10, 'bg', 'ink'),
            (40, 10, 'bg', 'ink'), (42, 10, 'ink', 'bg'), (44, 10, 'bg', 'ink'), (45, 10, 'ink', 'bg'),
            (46, 10, 'ink', 'bg'), (48, 10, 'ink', 'bg'), (50, 10, 'bg', 'ink'), (17, 11, 'ink', 'bg'),
            (19, 11, 'bg', 'ink'), (26, 11, 'ink', 'bg'), (27, 11, 'ink', 'bg'), (28, 11, 'bg', 'ink'),
            (29, 11, 'bg', 'ink'), (33, 11, 'ink', 'bg'), (34, 11, 'ink', 'bg'), (39, 11, 'bg', 'ink'),
            (40, 11, 'bg', 'ink'), (42, 11, 'ink', 'bg'), (44, 11, 'bg', 'ink'), (48, 11, 'ink', 'bg'),
            (50, 11, 'bg', 'ink'), (17, 12, 'ink', 'bg'), (19, 12, 'bg', 'ink'), (26, 12, 'ink', 'bg'),
            (27, 12, 'ink', 'bg'), (28, 12, 'bg', 'ink'), (29, 12, 'bg', 'ink'), (33, 12, 'ink', 'bg'),
            (34, 12, 'ink', 'bg'), (35, 12, 'bg', 'ink'), (36, 12, 'bg', 'ink'), (42, 12, 'ink', 'bg'),
            (44, 12, 'bg', 'ink'), (48, 12, 'ink', 'bg'), (50, 12, 'bg', 'ink'), (17, 13, 'ink', 'bg'),
            (19, 13, 'bg', 'ink'), (26, 13, 'ink', 'bg'), (27, 13, 'ink', 'bg'), (28, 13, 'bg', 'ink'),
            (29, 13, 'bg', 'ink'), (33, 13, 'ink', 'bg'), (34, 13, 'ink', 'bg'), (35, 13, 'bg', 'ink'),
            (36, 13, 'bg', 'ink'), (42, 13, 'ink', 'bg'), (44, 13, 'bg', 'ink'), (48, 13, 'ink', 'bg'),
            (50, 13, 'bg', 'ink'), (17, 14, 'ink', 'bg'), (19, 14, 'bg', 'ink'), (26, 14, 'ink', 'bg'),
            (27, 14, 'ink', 'bg'), (28, 14, 'bg', 'ink'), (29, 14, 'bg', 'ink'), (33, 14, 'ink', 'bg'),
            (34, 14, 'ink', 'bg'), (35, 14, 'bg', 'ink'), (36, 14, 'bg', 'ink'), (42, 14, 'ink', 'bg'),
            (44, 14, 'bg', 'ink'), (48, 14, 'ink', 'bg'), (50, 14, 'bg', 'ink'), (16, 15, 'ink', 'bg'),
            (17, 15, 'ink', 'bg'), (20, 15, 'ink', 'bg'), (21, 15, 'ink', 'bg'), (22, 15, 'bg', 'ink'),
            (26, 15, 'ink', 'bg'), (27, 15, 'ink', 'bg'), (28, 15, 'bg', 'ink'), (29, 15, 'bg', 'ink'),
            (33, 15, 'ink', 'bg'), (34, 15, 'ink', 'bg'), (35, 15, 'bg', 'ink'), (36, 15, 'bg', 'ink'),
            (40, 15, 'bg', 'ink'), (42, 15, 'ink', 'bg'), (44, 15, 'bg', 'ink'), (48, 15, 'ink', 'bg'),
            (50, 15, 'bg', 'ink'), (22, 16, 'bg', 'ink'), (26, 16, 'ink', 'bg'), (27, 16, 'ink', 'bg'),
            (28, 16, 'bg', 'ink'), (29, 16, 'bg', 'ink'), (33, 16, 'ink', 'bg'), (34, 16, 'ink', 'bg'),
            (39, 16, 'bg', 'ink'), (40, 16, 'bg', 'ink'), (42, 16, 'ink', 'bg'), (44, 16, 'bg', 'ink'),
            (48, 16, 'ink', 'bg'), (50, 16, 'bg', 'ink'), (22, 17, 'bg', 'ink'), (25, 17, 'ink', 'bg'),
            (26, 17, 'ink', 'bg'), (29, 17, 'bg', 'ink'), (30, 17, 'bg', 'ink'), (33, 17, 'ink', 'bg'),
            (34, 17, 'ink', 'bg'), (39, 17, 'bg', 'ink'), (40, 17, 'bg', 'ink'), (42, 17, 'ink', 'bg'),
            (44, 17, 'bg', 'ink'), (48, 17, 'ink', 'bg'), (50, 17, 'bg', 'ink')]
_EN_MERCY = [(37, 4, 'ink', 'bg'), (40, 4, 'ink', 'bg'), (45, 4, 'ink', 'bg'), (29, 6, 'bg', 'ink'),
             (36, 11, 'ink', 'bg'), (29, 15, 'bg', 'ink'), (40, 17, 'ink', 'bg'), (45, 17, 'ink', 'bg')]
UT_BUTTONS = {'spr_fightbt': ('sword', _UT_SWORD), 'spr_talkbt': ('arcs', _UT_ARCS), 'spr_itembt': ('bag', _UT_BAG)}
for _base, (_what, _px) in UT_BUTTONS.items():
    for _name in (_base, _base + '_ja', _base + '_hollow', _base + '_hollow_ja'):
        PATCHES[(_name, (0,))] = ('UNDERTALE button: the ' + _what + ' at half size', _px)
for _name, _px in (('spr_sparebt', _UT_X), ('spr_mercybutton_normal', _UT_X), ('spr_sparebt_ja', _UT_X_JA),
                   ('spr_mercybutton_normal_ja', _UT_X_JA)):
    PATCHES[(_name, (0,))] = ('UNDERTALE button: the X at half size', _px)
for _name in ('spr_savebt', 'spr_savebt_ja'):
    PATCHES[(_name, (0,))] = ("UNDERTALE button: SAVE's star", _UT_STAR)
# keyed (0, 1), so they sit beside the icons' (0,) entries; the letters start at x 14, clear of every icon
for _name, _px in (('spr_fightbt', _EN_FIGHT), ('spr_fightbt_hollow', _EN_FIGHT), ('spr_talkbt', _EN_ACT),
                   ('spr_talkbt_hollow', _EN_ACT), ('spr_itembt', _EN_ITEM), ('spr_itembt_hollow', _EN_ITEM),
                   ('spr_sparebt', _EN_MERCY), ('spr_mercybutton_normal', _EN_MERCY)):
    PATCHES[(_name, (0, 1))] = ("UNDERTALE button: English letters", _px)


def apply_patches(name, f, crisp, log=None, patches=PATCHES):
    """crisp with `patches` applied for (name, f); unchanged (and a line in log) when a `before` doesn't hold."""
    for (n, frames), (what, px) in patches.items():
        if n != name or f not in frames:
            continue
        ink = crisp[0, 0]
        ref = {'ink': ink.copy(), 'bg': crisp[1, 1].copy(),
               'half': np.append((ink[:3].astype(np.uint16) + 1) // 2, ink[3]).astype(crisp.dtype)}
        bad = [(x, y) for x, y, b, a in px if not (crisp[y, x] == ref[b]).all()]
        if bad:
            if log is not None:
                log.append('%s f%d: patch not applied, before differs at %s' % (name, f, bad))
            continue
        crisp = crisp.copy()
        for x, y, b, a in px:
            crisp[y, x] = ref[a]
        if log is not None:
            log.append('%s f%d: patched (%s)' % (name, f, what))
    return crisp


def crisp_frame(name, f, img, log=None):
    """The Crisp frame for sprite `name` frame f (img as DataWin gives it)."""
    return apply_patches(name, f, derive(img, log), log)


class DataWin:
    """Read-only GameMaker data.win reader: sprites and their frames' texels."""

    def __init__(self, path):
        self.d = d = open(path, 'rb').read()
        self.chunks = {}
        o = 8
        while o < len(d):
            self.chunks[d[o:o + 4].decode('latin-1')] = (o + 8, self.u32(o + 4))
            o += 8 + self.u32(o + 4)
        self.tpag = {e: struct.unpack_from('<10Hh', d, e) for e in self.plist('TPAG')}
        tbase, tsize = self.chunks['TXTR']
        self.blobs = []
        for e in self.plist('TXTR'):
            found = None
            for k in range(0, 40, 4):
                p = self.u32(e + k)
                if tbase <= p < tbase + tsize and d[p:p + 4] in (b'2zoq', b'fioq', b'\x89PNG'):
                    found = p
                    break
            self.blobs.append(found)
        self.pages = {}

    def u32(self, o):
        return struct.unpack_from('<I', self.d, o)[0]

    def i32(self, o):
        return struct.unpack_from('<i', self.d, o)[0]

    def plist(self, name):
        base, _ = self.chunks[name]
        return [self.u32(base + 4 + 4 * i) for i in range(self.u32(base))]

    def cstr(self, p):
        return self.d[p:self.d.index(b'\0', p)].decode('utf-8', 'replace')

    def page(self, i):
        if i not in self.pages:
            p = self.blobs[i]
            d = self.d
            if d[p:p + 4] == b'\x89PNG':
                from PIL import Image
                self.pages[i] = np.array(Image.open(io.BytesIO(d[p:p + 64 * 1024 * 1024])).convert('RGBA'))
            else:
                if d[p:p + 4] == b'2zoq':
                    bz = d.index(b'BZh', p + 8, p + 32)
                    buf = bz2.BZ2Decompressor().decompress(d[bz:bz + 64 * 1024 * 1024])
                else:
                    buf = d[p:]
                self.pages[i] = qoi_decode(buf)
        return self.pages[i]

    def sprites(self, pattern):
        """{name: (w, h, origin x, origin y, [(tpag offset, RGBA frame w x h)])} for names matching pattern."""
        pat = re.compile(pattern)
        out = {}
        for sp in self.plist('SPRT'):
            if sp == 0:
                continue
            name = self.cstr(self.u32(sp))
            if not pat.search(name):
                continue
            w, h = self.u32(sp + 4), self.u32(sp + 8)
            ox, oy = self.i32(sp + 48), self.i32(sp + 52)
            p = sp + 56
            n = self.i32(p)
            p += 4
            if n == -1:
                ver = self.u32(p)
                p += 16
                if ver >= 2:
                    p += 4
                if ver >= 3:
                    p += 4
                n = self.i32(p)
                p += 4
            frames = []
            for f in range(n):
                e = self.u32(p + 4 * f)
                sx, sy, sw, sh, tx, ty, _, _, _, _, pg = self.tpag[e]
                img = np.zeros((h, w, 4), np.uint8)
                img[ty:ty + sh, tx:tx + sw] = self.page(pg)[sy:sy + sh, sx:sx + sw]
                frames.append((e, img))
            out[name] = (w, h, ox, oy, frames)
        return out


def _sext(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


def qoi_decode(buf):
    """GameMaker's QOI variant ('fioq', little-endian header),
    ported from UndertaleModTool's QoiConverter (GPL-3.0; THIRD_PARTY_NOTICES), 2026."""
    w, h, length = struct.unpack_from('<HHI', buf, 4)
    px = buf[12:12 + length]
    out = bytearray(w * h * 4)
    index = [(0, 0, 0, 0)] * 64
    r = g = b = 0
    a = 255
    pos = run = i = 0
    n = len(px)
    total = w * h * 4
    while i < total:
        if run > 0:
            run -= 1
        elif pos < n:
            b1 = px[pos]
            pos += 1
            if b1 & 0xC0 == 0x00:
                r, g, b, a = index[b1]
            elif b1 & 0xE0 == 0x40:
                run = b1 & 0x1F
            elif b1 & 0xE0 == 0x60:
                run = (((b1 & 0x1F) << 8) | px[pos]) + 32
                pos += 1
            elif b1 & 0xC0 == 0x80:
                r = (r + _sext((b1 >> 4) & 3, 2)) & 255
                g = (g + _sext((b1 >> 2) & 3, 2)) & 255
                b = (b + _sext(b1 & 3, 2)) & 255
            elif b1 & 0xE0 == 0xC0:
                m = (b1 << 8) | px[pos]
                pos += 1
                r = (r + _sext((m >> 8) & 31, 5)) & 255
                g = (g + _sext((m >> 4) & 15, 4)) & 255
                b = (b + _sext(m & 15, 4)) & 255
            elif b1 & 0xF0 == 0xE0:
                m = (b1 << 16) | (px[pos] << 8) | px[pos + 1]
                pos += 2
                r = (r + _sext((m >> 15) & 31, 5)) & 255
                g = (g + _sext((m >> 10) & 31, 5)) & 255
                b = (b + _sext((m >> 5) & 31, 5)) & 255
                a = (a + _sext(m & 31, 5)) & 255
            else:
                if b1 & 8:
                    r = px[pos]
                    pos += 1
                if b1 & 4:
                    g = px[pos]
                    pos += 1
                if b1 & 2:
                    b = px[pos]
                    pos += 1
                if b1 & 1:
                    a = px[pos]
                    pos += 1
            index[(r ^ g ^ b ^ a) & 63] = (r, g, b, a)
        out[i:i + 4] = bytes((r, g, b, a))
        i += 4
    return np.frombuffer(bytes(out), np.uint8).reshape(h, w, 4)


def labels(img):
    """(label array h x w, colours list of RGBA tuples); label 0 is transparent."""
    h, w, _ = img.shape
    cols = [(0, 0, 0, 0)]
    lab = np.zeros((h, w), np.int32)
    seen = {}
    for y in range(h):
        for x in range(w):
            c = tuple(int(v) for v in img[y, x])
            if c[3] < 128:
                continue
            c = (c[0], c[1], c[2], 255)
            if c not in seen:
                seen[c] = len(cols)
                cols.append(c)
            lab[y, x] = seen[c]
    return lab, cols


def components(points):
    """8-connected components of a set of (y, x), each a sorted list, in a fixed order."""
    left = set(points)
    out = []
    while left:
        seed = min(left)
        comp, stack = [], [seed]
        left.discard(seed)
        while stack:
            y, x = stack.pop()
            comp.append((y, x))
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    q = (y + dy, x + dx)
                    if q in left:
                        left.discard(q)
                        stack.append(q)
        out.append(sorted(comp))
    return out


def _parts():
    import os
    here = os.path.dirname(os.path.abspath(__file__))
    if here not in sys.path:  # -P leaves the script's folder off the path
        sys.path.insert(0, here)
    import uisharp_parts
    return uisharp_parts


def derive(img, info=None, shared=None):
    """The crisp half-size RGBA of one frame (by parts: uisharp_parts.derive_parts). `shared`:
    uisharp_parts.joint_grids() of frames that must halve the same interior alike."""
    return _parts().derive_parts(img, info, shared)
