Late linker input order lives in `late-order.json`. Its four ordered lists mirror
the selectors in `.late.text`, `.late.rodata`, `.late.data` and `.late.bss` in
`platform/3ds/late_reserve.ld`, including object selectors and `KEEP(...)` wrappers.
The registry is for checking only; it never generates or changes product inputs.
Its `aac_text` and `aac_rodata` lists also record the ordered exact input names
of UNDERTALE's AAC slots. Those slots belonged to UNDERTALE's frozen link
(`platform/3ds/aacout.cmake`), now retired, so no build list is compared with
them now; DELTARUNE retains its decoder.

When appending a late section, add its exact selector to the appropriate JSON list
and to the linker fragment in the same order. Production text appends go before
the DELTARUNE repack test pair. The UNDERTALE dev-only capture input follows
that pair. Each game's test code comes after its production inputs.
For a unit placed through `ctr_place.h`, also add its AAC name to the matching
`aac_*` registry list (below). AAC registry lists contain production inputs only.

Run `py -3 -I tools/analysis/late_order.py` for the central check, or
`py -3 -I tools/analysis/test_late_order.py` for the check and negative controls.
The first mismatch in each region names the registry, its input number, and both
selectors. A missing entry should be fixed there, rather than in each consumer.

Feature-specific tests retain their own section attributes, anchors, retention
requirements, and native behavior checks. Only their growing order lists come
from the registry. The reader's filtered views preserve existing tests' handling
of object selectors and `KEEP(...)`. New tests should normally use the complete
selector view. The central check compares every selector without filtering.

Its `devonly` key is the frozen link's dev-only contract: the
dev-only AAC inputs, the late selectors a frozen dev build dropped, and the
pad. It stays in the registry's schema until the registry is pruned; nothing
links it since the frozen layout's retirement.

Its `per_model` key lists the units placed through
`platform/3ds/source/ctr_place.h`. `UT_COLD_TEXT(unit)` puts code in the AAC text slot
as `.aacout.text.<unit>` on UNDERTALE Old (dev and release alike) and in late text as
`.text_<unit>` on UNDERTALE New and in DELTARUNE. `UT_COLD_RODATA(unit)` puts constants
in the AAC rodata slot as `.aacout.rodata.<unit>` on both UNDERTALE models and in late
rodata as `.rodata_<unit>` in DELTARUNE. `UT_COLD_TEXT_CONST(unit)` puts constants in the
unit's text name instead (the text kind): on UNDERTALE Old, the release-only reclaim
inputs must stay the AAC rodata slot's last, so a unit with
constants there keeps them in its text input. For each kind a unit uses, register both
names: the AAC name in `aac_<kind>`, and exactly one late selector,
`*(.<kind>_<unit>)` or `KEEP(*(.<kind>_<unit>))`, in that kind's late list (and
late_reserve.ld). Each model links one name; the other matches nothing there.
`late_order.py` fails when a name is missing on either side, when a macro use names
an unregistered unit or kind, when a registered kind has no use, and when a source
outside the header spells a registered unit's section by hand.

Its `composer_tail` key lists the composer test build's inputs (`build.sh m0b`): the last
selectors of the text list, under the one comment in late_reserve.ld that starts with
`COMPOSER TAIL`. Every other build links nothing from them, so the tail takes no address
there. A unit's new text selector goes ABOVE that comment, never below it:
`late_order.append_point` gives the place in the list. `late_order.py` fails when the text
list does not end with the tail, when the comment is missing or repeated, and when anything
but the tail is below it. `check_layout.py --composer-tail-empty` proves from a
link map that the tail is empty in that build (an m0b build fails it by design).

Its `release_areas` key lists the release areas, one `.late.text.<name>` output section each
between the stripfront pools and the two-camera area (`.late.twocam`, the `twocam_area` key);
its `post_camera_areas` key lists the opt-in areas after the camera's reserved end
(`__twocam_limit`), in the same form, before `__late_text_end`. A release pads the camera area
to a fixed size, so a post-camera area moves neither it nor anything before it, and a unit
that is not in the build leaves its area empty: ld drops it and the link is unchanged. A new
area appends after the last in both files. `late_order.py` refuses an area section the
registry does not list, areas out of registry order, and anything else in that run of
sections. `check_layout.py` reads the same key from the candidate's registry and refuses, on
the link itself, an unlisted section after `__twocam_limit`, areas out of order, an area that
starts inside the camera area or reaches `__late_text_limit`, and a fixed camera area that
moved. A post-camera area's late statics go in its `bss` list; the registry's `bss` list
must hold, after the camera's `*(.bss_twocam)`, exactly those selectors in area order (then
the ballast line), so the camera's statics keep their places and an unlisted or reordered
static after them fails. Every area starts at the location counter (`. :`); a post-camera
area never takes `ALIGN(4)`, which ld applies even to an empty, dropped section.
