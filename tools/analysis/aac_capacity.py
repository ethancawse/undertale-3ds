"""UNDERTALE AAC slot capacities, one copy for the tools.

The frozen UNDERTALE link that built these slots (platform/3ds/aacout.cmake) is retired; the layout tools still
read these figures when they judge an older frozen link.

TEXT is each model's AAC text slot today:
  Old 84,356 B (80,260 B before, from the Old 1.0 envelope): one more page (4,096 B), paid from the
  0x200000 release late reserve, because the composed release form's lists sat
  540 B inside the 10,240 B protected reserve;
  New 59,780 B (43,396 B before; +16 KiB from New's late reserve).
TEXT_RETIRED holds the text capacities that frozen builds still carry: 43,396 B was New's earlier slot (and once every
model's); 80,260 B was Old's earlier slot. A layout pair must still have the same extent on both sides
(check_layout), so a pair across a capacity change fails there by design; that move is accepted once and
recorded with its cause.
RODATA is the AAC rodata slot as first built, both models (the 23,530 B vendor payload plus its 2 B internal
alignment); New keeps it. RODATA_CURRENT is each model's rodata slot today: Old 7,148 B since the one-time [R]
reserve exchange (16,384 B of unused AAC rodata padding became Old ordinary late text).
RODATA_RETIRED holds the rodata capacities frozen builds still carry (Old 23,532 B, from before that exchange).
KNOWN_PAIRS are the (text, rodata) slot pairs a link may have; 7,148 B goes only with Old's 80,260 or 84,356 B text slot.
Knowing a pair grants no transition: a layout pair still needs one extent on both sides, and the [R] move itself
was admitted once, by its hash-bound proof.

Historical proofs keep their own literals on purpose, because they check frozen inputs from before R9:
check_aacout_layout.py (the retired vendor payload, 43,396 B), check_touchquiz_aac.py and check_touchui_dv8q.py.

OLD_DEVONLY_TAIL is plain dev's dev-only AAC text tail cap; OLD_PLAIN_FREE is what plain Old dev keeps free after it
(2,048 B; 4,096 B and 8,192 B in older links); OLD_RESERVE, their sum, is the protected AAC text reserve every
UNDERTALE Old link keeps after its production lists. Release measures it at dev's production
end: the release-only latereclaim block and its phase pad do not count.
"""
TEXT = {'o3ds': 84356, 'n3ds': 59780}
OLD_DEVONLY_TAIL = 8192
OLD_PLAIN_FREE = 2048
OLD_RESERVE = OLD_DEVONLY_TAIL + OLD_PLAIN_FREE
# An earlier reserve: the older frozen links carry it in their latereclaim ASSERT.
OLD_RESERVE_RETIRED = 16384
# An earlier size of the reserve (8,192 + 4,096 B), which older frozen links still carry.
OLD_RESERVE_N13 = 12288
# Per model: 43,396 B was once every model's slot and stayed New's for longer; 80,260 B was Old's alone.
TEXT_RETIRED_BY = {'o3ds': (43396, 80260), 'n3ds': (43396,)}
TEXT_RETIRED = tuple(sorted({c for v in TEXT_RETIRED_BY.values() for c in v}))
TEXT_KNOWN = tuple(sorted(set(TEXT.values()) | set(TEXT_RETIRED)))
RODATA = 23532
RODATA_CURRENT = {'o3ds': 7148, 'n3ds': RODATA}
RODATA_RETIRED = {'o3ds': (RODATA,), 'n3ds': ()}
RODATA_KNOWN = tuple(sorted(set(RODATA_CURRENT.values()) | {c for v in RODATA_RETIRED.values() for c in v}))
KNOWN_PAIRS = frozenset({(43396, RODATA), (TEXT['n3ds'], RODATA), (80260, RODATA), (80260, RODATA_CURRENT['o3ds']),
                         (TEXT['o3ds'], RODATA_CURRENT['o3ds'])})


def rodata_capacities(model):
    """The model's rodata slot today, then the retired ones frozen builds carry."""
    return (RODATA_CURRENT[model], *RODATA_RETIRED[model])


def text_capacities(model):
    """The model's text slot today, then the retired ones its frozen builds carry."""
    return (TEXT[model], *TEXT_RETIRED_BY[model])


def known_capacity_pair(text, rodata):
    return (text, rodata) in KNOWN_PAIRS
