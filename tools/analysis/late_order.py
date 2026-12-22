"""Shared late-input order for tooling/tests; never generates or changes linker inputs.

Append selectors to late-order.json and late_reserve.ld in the same order.
The late text list ends with the composer tail ("composer_tail": the composer test build's inputs, under the
COMPOSER TAIL comment of late_reserve.ld). Units append ABOVE that comment: the tail links nothing in every other
build, so an input below it would be the only thing a composer build moves. check_composer_tail holds both files to it.
Run this file to check all four lists and the per-model units ("per_model": each unit placed through
platform/3ds/source/ctr_place.h has both its AAC and late names, and the sources use the macros, never the names by
hand). The AAC slot lists and the dev-only contract ("devonly") stay in the registry's schema; UNDERTALE's frozen
layout that linked them is retired, so no build list is compared with them. The shared cold page admits only
bootlog, savewarn's gameclock and storepack's release inputs. At compose, --base-registry checks that both lists only
append to the base registry's order.
The source scan for names by hand is an early lint: it fails on what it reads plainly and warns on pieces a macro
may join. The gate for that rule is late_floor_gate.py's Old map check, which reads the section names the compiler
emitted after every macro, escape and paste.
"""
import argparse
import fnmatch
import bisect
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
REGISTRY = Path(__file__).with_name('late-order.json')
LD = ROOT / 'platform/3ds/late_reserve.ld'
KINDS = ('text', 'rodata', 'data', 'bss')
AAC_KINDS = ('aac_text', 'aac_rodata')
# Per-model placement: platform/3ds/source/ctr_place.h's macros put a unit's code
# in .aacout.text.<unit> on UNDERTALE Old and .text_<unit> elsewhere, and its constants in .aacout.rodata.<unit> on
# UNDERTALE and .rodata_<unit> in DELTARUNE. Each kind a unit uses needs both names registered: one is linked on
# each model, the other matches nothing there.
UNIT = re.compile(r'[A-Za-z0-9_]+')
PLACE_HEADER = 'platform/3ds/source/ctr_place.h'
PLACE_KINDS = ('text', 'rodata')
PLACE_MACRO = {'text': 'UT_COLD_TEXT', 'rodata': 'UT_COLD_RODATA'}
SOURCE_DIRS = ('platform/3ds/source', 'platform/3ds/cold', 'engine/src')
SOURCE_SUFFIXES = ('.c', '.h', '.inc', '.cpp', '.S', '.s')
C_LEXEME = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', re.S)
# UT_COLD_TEXT_CONST(unit) is the text kind too: constants in the unit's text name (ctr_place.h).
PLACE_USE = re.compile(r'\bUT_COLD_(TEXT_CONST|TEXT|RODATA)\b\s*(?:\(\s*([^()]*?)\s*\))?')
# The composer tail's comment in late_reserve.ld's late text section: the comment starts with these words.
COMPOSER_MARK = 'COMPOSER TAIL'
COMPOSER_COMMENT = re.compile(r'/\*\s*' + COMPOSER_MARK + r'\b.*?\*/', re.S)
COLD_DEV_MARK = '/* Dev-only cold inputs: .text.cold.devonly.<unit> / .rodata.cold.devonly.<unit>. */'
COLD_GROUPS = ('release', 'devonly')
COLD_TENANTS = {
    'release': (
        '.text.cold.bench_settings',
        '.text.cold.gameclock',
        '.text.cold.log_rotation',
        '.rodata.cold.bench_settings',
        '.rodata.cold.gameclock',
        '.rodata.cold.log_rotation',
        '.text.cold.storepack',
        '.rodata.cold.storepack',
    ),
    'devonly': (),
}
COLD_SECTION = re.compile(r'^  \.text\.cold\s*:\s*\{(.*?)^  \}', re.M | re.S)
COLD_SELECTOR = re.compile(r'\*\(\.(?:text|rodata)\.cold\.([A-Za-z0-9_]+(?:\.[A-Za-z0-9_]+)*)\)')
COLD_INPUT = re.compile(r'(?<![\w.])\.(?:text|rodata)\.cold\.[\w]+(?:\.[\w]+)*')
COLD_USE = re.compile(r'\bUT_EVENT_(TEXT|RODATA)\s*\(\s*([A-Za-z0-9_]+)\s*\)')
COLD_CATCH = ('__cold_unlisted_start = ABSOLUTE(.);', '*(.text.cold.*)', '*(.rodata.cold.*)',
              '__cold_unlisted_end = ABSOLUTE(.);')


def linker_inputs(text, kind):
    """Read selectors from one output section, ignoring comments and reserve arithmetic."""
    if kind not in KINDS:
        raise ValueError('unknown late section kind: ' + kind)
    return section_inputs(text, '.late.' + kind)


def section_inputs(text, name):
    """Selectors of the output section `  <name> . :` in late_reserve.ld (an area written `  <name> ALIGN(4) :` is read
    too, so check_twocam_area can refuse its header), comments and arithmetic left out."""
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m[0].count('\n'), text, flags=re.S)
    match = re.search(r'^  ' + re.escape(name) + r' (?:\.|ALIGN\(4\)) :\s*\{(.*?)^  \}', text, re.M | re.S)
    if not match:
        raise ValueError('missing ' + name + ' output section')
    result, pending = [], []
    for line in match[1].splitlines():
        line = line.strip()
        if pending or line.startswith(('*', 'KEEP(')):
            pending.append(line)
            selector = ' '.join(pending)
            if selector.count('(') == selector.count(')'):
                result.append(selector)
                pending = []
    if pending:
        raise ValueError('unterminated late selector: ' + ' '.join(pending))
    return result


def load(path=REGISTRY):
    return parse(Path(path).read_text(encoding='utf-8'), path)


def parse(text, path):
    value = json.loads(text)
    if not isinstance(value, dict):
        raise ValueError(f'{path}: expected a registry object')
    if value.get('schema') != 1 or set(value) - {'old_late_text', 'composer_tail', 'twocam_area', *AREA_KEYS} != {
            'schema', *KINDS, *AAC_KINDS, 'per_model', 'devonly', 'cold'}:
        raise ValueError('late-order.json: expected schema 1, four late lists, two AAC lists, per_model, devonly and cold')
    cold = value['cold']
    if not isinstance(cold, dict) or set(cold) != set(COLD_GROUPS):
        raise ValueError('late-order.json cold: expected release and devonly selector lists')
    for group in COLD_GROUPS:
        selectors = cold[group]
        if not isinstance(selectors, list):
            raise ValueError('late-order.json cold %s: expected a selector list' % group)
        for entry in selectors:
            parsed = COLD_SELECTOR.fullmatch(entry) if isinstance(entry, str) else None
            if not parsed or parsed[1].startswith('devonly.') != (group == 'devonly'):
                raise ValueError('late-order.json cold %s: invalid selector %r' % (group, entry))
        if len(set(selectors)) != len(selectors):
            raise ValueError('late-order.json cold %s: duplicate selector' % group)
    units = value['per_model']
    if not isinstance(units, list) or any(not isinstance(u, str) or not UNIT.fullmatch(u) for u in units) or (
            len(set(units)) != len(units)):
        raise ValueError('late-order.json: per_model is a list of distinct unit names ([A-Za-z0-9_]+)')
    overrides = value.get('old_late_text', [])
    if not isinstance(overrides, list) or any(not isinstance(u, str) or u not in units for u in overrides) or len(set(overrides)) != len(overrides):
        raise ValueError('late-order.json: old_late_text is a list of distinct per_model unit names')
    for kind in KINDS:
        entries = value[kind]
        if not isinstance(entries, list) or not entries or any(
                not isinstance(entry, str) or not entry.startswith(('*', 'KEEP(')) for entry in entries):
            raise ValueError('late-order.json: invalid ' + kind + ' selectors')
    if 'composer_tail' in value:
        tail = value['composer_tail']
        if not isinstance(tail, list) or not tail or any(
                not isinstance(entry, str) or not re.fullmatch(r'\*\(\.[A-Za-z0-9_.]+\)', entry) for entry in tail
        ) or len(set(tail)) != len(tail):
            raise ValueError('late-order.json: composer_tail is a list of distinct plain selectors, *(.name)')
        if value['text'][-len(tail):] != tail or any(value['text'].count(entry) != 1 for entry in tail):
            raise ValueError('late-order.json: the text list must end with composer_tail, each of its selectors '
                             'once; units append ABOVE the composer tail, never below it (the last text selectors '
                             'are %r)' % value['text'][-len(tail):])
    if 'twocam_area' in value:
        area = value['twocam_area']
        if not isinstance(area, list) or not area or any(
                not isinstance(entry, str) or not re.fullmatch(r'\*\(\.[A-Za-z0-9_.]+\)', entry) for entry in area
        ) or len(set(area)) != len(area):
            raise ValueError('late-order.json: twocam_area is a list of distinct plain selectors, *(.name)')
        if any(entry in value['text'] for entry in area):
            raise ValueError('late-order.json: a twocam_area selector is also in the text list; two-camera inputs '
                             'go in the .late.twocam area only')
    # By input section name, not selector string: KEEP(*(.name)) or a multi-name selector elsewhere takes .name too.
    taken = {word for kind in ('text', 'rodata', 'data') for entry in value[kind] for word in selector_names(entry)}
    taken |= {word for entry in value.get('twocam_area', []) for word in selector_names(entry)}
    owner, names = {}, set()
    for key in AREA_KEYS:
        if key in value:
            parse_areas(value[key], key, taken, owner, names)
    parse_post_camera_bss(value)
    for kind in AAC_KINDS:
        entries = value[kind]
        if not isinstance(entries, list) or any(not isinstance(entry, str) or not re.fullmatch(
                r'\.aacout\.' + kind[4:] + r'\.[A-Za-z0-9_.]+', entry) for entry in entries):
            raise ValueError('late-order.json: invalid ' + kind + ' input names')
    dev = value['devonly']
    if not isinstance(dev, dict) or set(dev) != set(DEVONLY_KEYS) or any(
            not isinstance(dev[k], list) or not dev[k] or any(not isinstance(e, str) for e in dev[k])
            for k in ('aac_text', 'aac_rodata', 'late_removed')):
        raise ValueError('late-order.json: invalid devonly contract')
    for kind in AAC_KINDS:
        for entry in dev[kind]:
            # Dev-only inputs are never production tenants: no .aacout name, no KEEP, one object or every object.
            if not re.fullmatch(r'\*(?:/[A-Za-z0-9_]+\.o)?\((?:\.[A-Za-z0-9_.*]+ ?)+\)', entry) or '.aacout' in entry:
                raise ValueError('late-order.json: invalid devonly ' + kind + ' selector ' + entry)
    return value


DEVONLY_KEYS = ('aac_text', 'aac_rodata', 'late_removed', 'late_replaced', 'p51_pad')


def inputs(kind='text', start=None, stop=None, *, after=False, through=False, view='all'):
    """Registry slice, optionally using the old tests' raw-star or section-only view.

    Slicing uses exact selectors before filtering; KEEP entries retain their positions.
    """
    entries = load()[kind]
    first = entries.index(start) + int(after) if start is not None else 0
    last = entries.index(stop) + int(through) if stop is not None else len(entries)
    if first > last:
        raise ValueError('reversed late-order slice: %s .. %s' % (start, stop))
    entries = entries[first:last]
    if view == 'all':
        return entries
    if view == 'stars':
        return [entry for entry in entries if entry.startswith('*')]
    if view == 'bare':
        return [entry for entry in entries if entry.startswith('*(')]
    if view == 'sections':
        return [section for entry in entries for section in re.findall(r'\*\(([^)]+)\)', entry)]
    raise ValueError('unknown late-order view: ' + view)


def check(text, registry):
    """One actionable diagnostic for the first mismatch in each output section."""
    errors = []
    for kind in KINDS:
        actual, expected = linker_inputs(text, kind), registry[kind]
        for index in range(max(len(actual), len(expected))):
            got = actual[index] if index < len(actual) else '<end>'
            want = expected[index] if index < len(expected) else '<end>'
            if got != want:
                errors.append('late-order.json %s input %d: linker has %s; registry expects %s. '
                              'Update the single registry and ld in merge order.' % (kind, index + 1, got, want))
                break
    return errors + check_cold(text, registry['cold'])


def check_cold(text, expected):
    """Match the named cold lists and ensure the unlisted trap follows both lists."""
    for group in COLD_GROUPS:
        admitted = [f'*({name})' for name in COLD_TENANTS[group]]
        for selector in expected[group]:
            if selector not in admitted:
                return [f'cold order: {selector} is outside the closed {group} tenant list']
        if expected[group] != admitted[:len(expected[group])]:
            return [f'cold order: the closed {group} tenant list must follow landing order']
    blocks = COLD_SECTION.findall(text)
    if len(blocks) != 1 or blocks[0].count(COLD_DEV_MARK) != 1:
        return ['cold order: expected one .text.cold section with one dev-only boundary']
    release, dev = blocks[0].split(COLD_DEV_MARK)
    start = COLD_CATCH[0]
    if dev.count(start) != 1:
        return ['cold order: expected one unlisted catch-all after the dev-only tail']
    dev, catch = dev.split(start)
    lines = lambda body: [line.strip() for line in re.sub(r'/\*.*?\*/', '', body, flags=re.S).splitlines()
                          if line.strip()]
    actual = (lines(release), lines(dev))
    if actual[0][:1] != ['__cold_text_start = ABSOLUTE(.);']:
        return ['cold order: missing cold start marker before the release inputs']
    if ([start, *lines(catch)[:3]] != list(COLD_CATCH) or lines(catch)[3:] !=
            ['__cold_text_end = ABSOLUTE(.);', '. = ALIGN(0x1000);', '__cold_text_limit = ABSOLUTE(.);']
            or not re.search(r'\bASSERT\(__cold_unlisted_end\s*==\s*__cold_unlisted_start,', text)):
        return ['cold order: expected the exact unlisted catch-all, end markers and link assertion']
    return ['late-order.json cold %s: linker has %r; registry expects %r. Append in landing order.'
            % (group, selectors, expected[group])
            for group, selectors in zip(COLD_GROUPS, (actual[0][1:], actual[1])) if selectors != expected[group]]


def check_cold_append(cold, base):
    return ['late-order.json cold %s: existing selectors must stay in place. Append in landing order.' % group
            for group in COLD_GROUPS if cold[group][:len(base[group])] != base[group]]


def check_cold_sources(sources):
    """Flag unknown shared-page tenants in source before the link assertion checks the objects."""
    admitted = {name for group in COLD_TENANTS.values() for name in group}
    errors = []
    for path, raw in sorted(sources.items()):
        if '.cold.' not in raw and 'UT_EVENT_' not in raw:
            continue
        spliced, joins = splice(raw)
        code, literals = lex(spliced)
        inputs = [(m.start(), m[0]) for m in COLD_INPUT.finditer(code)]
        for start, _, value in literals:
            inputs.extend((start, m[0]) for m in COLD_INPUT.finditer(value))
        inputs.extend((m.start(), f'.{m[1].lower()}.cold.{m[2]}') for m in COLD_USE.finditer(code))
        for offset, name in sorted(inputs):
            if name not in admitted:
                line = line_of(code, joins, offset)
                errors.append(f'{path}:{line}: {name} is outside the closed cold tenant list')
    return errors


def composer_tail_sections(registry):
    """The input section names of the composer tail (empty without the key)."""
    return [entry[2:-1] for entry in registry.get('composer_tail', [])]


def append_point(registry, kind='text'):
    """The index in a registry list where a unit's new selector goes: the end, or just above the composer tail."""
    return len(registry[kind]) - (len(registry.get('composer_tail', [])) if kind == 'text' else 0)


def below_composer_mark(text):
    """(number of COMPOSER TAIL comments in the late text section, the selectors below the last one)."""
    match = re.search(r'^  \.late\.text \. :\s*\{(.*?)^  \}', text, re.M | re.S)
    if not match:
        raise ValueError('missing .late.text output section')
    marks = list(COMPOSER_COMMENT.finditer(match[1]))
    if not marks:
        return 0, []
    rest = '  .late.text . :\n  {\n' + match[1][marks[-1].end():] + '  }\n'
    return len(marks), linker_inputs(rest, 'text')


def check_composer_tail(text, registry):
    """late_reserve.ld's late text ends with one COMPOSER TAIL comment and, below it, exactly the registry's
    composer_tail. A unit's input below the comment fails here: it belongs above it."""
    tail = registry.get('composer_tail')
    count, below = below_composer_mark(text)
    if tail is None:
        return ['late_reserve.ld has a %s comment but late-order.json has no composer_tail'
                % COMPOSER_MARK] * bool(count)
    if count != 1:
        return ['composer_tail: late_reserve.ld\'s late text needs exactly one /* %s ... */ comment; it has %d'
                % (COMPOSER_MARK, count)]
    if below != tail:
        extra = [entry for entry in below if entry not in tail]
        return ['composer_tail: below the %s comment late_reserve.ld has %r; the registry expects exactly %r. '
                'Units append ABOVE the comment, never below it%s.'
                % (COMPOSER_MARK, below, tail, ' (move %s up)' % ', '.join(extra) if extra else '')]
    return []


# The two-camera area: its own output section after every late input of the release recipe.
# Between the stripfront pools and it sit the release areas (late-order.json "release_areas"): further
# late code of a release, one output section .late.text.<name> per entry, in the registry's order. The first is
# musahead. A unit that lands later appends its area after the earlier ones, so it moves none of them and no late
# input of the release recipe.
# After the camera's reserved end (__twocam_limit) sit the post-camera areas (late-order.json "post_camera_areas"):
# the same form, for units that land after the camera area, which a release pads to its fixed size (CMake's
# TWOCAM_AREA). An area there moves neither the camera area nor any release
# input before it, and a unit with no code in the build leaves its area empty, so ld drops it and the link is the one
# without it. Then __late_text_end. Nothing else may sit in that run of sections.
TWOCAM_SECTION = '.late.twocam'
AREA_KEYS = ('release_areas', 'post_camera_areas')
AREA_PREFIX = '.late.text.'
AREA_NAME = re.compile(r'[a-z][a-z0-9_]*')
AREA_HEADER = re.compile(r'^  \.late\.text\.([A-Za-z0-9_]+) (?:\.|ALIGN\(4\)) :', re.M)
# Each area's output section header: every area starts at the location counter, as the late text does (late_reserve.ld,
# "Each late section starts at the location counter"). A post-camera area must not take ALIGN(4) for its address: ld
# moves the location counter for it even when the area is empty and discarded, and __twocam_limit is odd on UNDERTALE
# Old (0x7292a7 + 0x20000, after cdpool's 107 B string constants), so the unselected Old link's late text reserve moved
# 0x7492a7 -> 0x7492a8. The first input's own alignment pads inside the section.
AREA_ADDRESS = {'release_areas': '.', 'post_camera_areas': '.'}
POOLS_MARK = '  .late.text.stripfront . :'
LATE_END_MARK = '  __late_text_end = ABSOLUTE(.);'
# A release area's selector: a plain *(.name), or one named object's plain sections (gspswap's z_gspglyph.o: its
# unnamed .text and 8 B .rodata). The object's name has no wildcard, and its section list is distinct
# names from .text, .text.*, .rodata and .rodata.*; KEEP, other sections and wildcard objects are refused.
AREA_PLAIN = re.compile(r'\*\(\.[A-Za-z0-9_.]+\)')
AREA_OBJECT = re.compile(r'\*[A-Za-z0-9_]+\.o\(([^()]*)\)')
AREA_OBJECT_SECTIONS = ('.text', '.text.*', '.rodata', '.rodata.*')


def area_selector(entry):
    """Whether `entry` is a selector a release or post-camera area may hold (AREA_PLAIN or AREA_OBJECT)."""
    if AREA_PLAIN.fullmatch(entry):
        return True
    match = AREA_OBJECT.fullmatch(entry)
    sections = match[1].split(' ') if match else []
    return bool(sections) and len(set(sections)) == len(sections) and set(sections) <= set(AREA_OBJECT_SECTIONS)


def parse_areas(areas, key, taken, owner, names):
    """Validate one area list (release_areas or post_camera_areas). `taken` are selectors of the text list and the
    two-camera area; `owner` and `names` collect the selectors and names of the area lists read so far. A post-camera
    area may also name its late statics ("bss"), which parse_post_camera_bss places after the camera's."""
    keys = {'name', 'selectors'} | ({'bss'} if key == 'post_camera_areas' else set())
    if not isinstance(areas, list) or not areas or any(
            not isinstance(area, dict) or not {'name', 'selectors'} <= set(area) <= keys for area in areas):
        raise ValueError('late-order.json: %s is a list of {"name": ..., "selectors": [...]%s} entries'
                         % (key, ', "bss": [...]' if 'bss' in keys else ''))
    for area in areas:
        name = area['name']
        if not isinstance(name, str) or not AREA_NAME.fullmatch(name) or name == 'stripfront' or name in names:
            raise ValueError('late-order.json: %s names are distinct [a-z][a-z0-9_]* words across both area lists, '
                             'never stripfront: each is its own .late.text.<name> output section' % key)
        names.add(name)
        selectors = area['selectors']
        if not isinstance(selectors, list) or not selectors or any(
                not isinstance(entry, str) or not area_selector(entry) for entry in selectors
        ) or len(set(selectors)) != len(selectors):
            raise ValueError('late-order.json: %s %s: selectors is a list of distinct plain selectors, *(.name), or '
                             'one object\'s plain sections, *<object>.o(.text .text.* .rodata .rodata.*)' % (key, name))
        bss = area.get('bss')
        if 'bss' in area and (not isinstance(bss, list) or not bss or any(
                not isinstance(entry, str) or not re.fullmatch(r'\*\(\.bss[A-Za-z0-9_.]+\)', entry) for entry in bss
        ) or len(set(bss)) != len(bss)):
            raise ValueError('late-order.json: %s %s: bss is a list of distinct plain .bss selectors, *(.bss_name)'
                             % (key, name))
        for entry in selectors + area.get('bss', []):
            if AREA_PLAIN.fullmatch(entry) and set(selector_names(entry)) & taken:
                raise ValueError('late-order.json: %s %s: %s names an input section the text, rodata or data list or '
                                 'the two-camera area also takes; an area\'s inputs go in its .late.text.%s section '
                                 'only' % (key, name, entry, name))
            if entry in owner:
                raise ValueError('late-order.json: %s %s: %s is also in area %s; each selector belongs to one area'
                                 % (key, name, entry, owner[entry]))
            owner[entry] = name


# The camera's late statics (late_reserve.ld's .late.bss) and the ballast line that stays last there.
CAMERA_BSS = '*(.bss_twocam)'
BSS_LAST = '*(.bss.ballast_late)'


def post_camera_bss(registry):
    """The post-camera areas' late statics, in area order."""
    return [entry for area in registry.get('post_camera_areas', []) for entry in area.get('bss', [])]


def parse_post_camera_bss(value):
    """The bss list after the camera's statics is exactly the post-camera areas' bss selectors in area order, then the
    ballast line, each once in the whole list: the camera's statics keep their places, and an unlisted, repeated or
    reordered static after them fails."""
    if 'post_camera_areas' not in value:
        return
    expected, bss = post_camera_bss(value), value['bss']
    if CAMERA_BSS not in bss:
        if expected:
            raise ValueError('late-order.json post_camera_areas: bss selectors follow %s, which the bss list lacks'
                             % CAMERA_BSS)
        return
    tail = bss[bss.index(CAMERA_BSS) + 1:]
    if tail != expected + [BSS_LAST] or any(bss.count(entry) != 1 for entry in expected + [CAMERA_BSS, BSS_LAST]):
        raise ValueError('late-order.json post_camera_areas: the bss list after %s must be the areas\' bss selectors '
                         'in area order, %r, then %s, each once in the list; it has %r'
                         % (CAMERA_BSS, expected, BSS_LAST, tail))


# Inside a linker script: comments, string literals (ASSERT messages) and EXCLUDE_FILE lists are not input patterns.
LD_NOISE = re.compile(r'/\*.*?\*/|"[^"\n]*"|EXCLUDE_FILE\s*\([^()]*\)', re.S)
LD_GROUP = re.compile(r'\(([^()]*)\)')
# An input section list: `<file pattern>(<section patterns>)`, the file pattern (`*`, `*z_x.o`, ...) right before the
# parenthesis, or a SORT*(...) inside one. A function call (ALIGN(4), SIZEOF(.x), KEEP(...)) or a bare parenthesis is not.
LD_INPUT = re.compile(r'([^\s(){};,=]*)\(([^()]*)\)')
LD_FUNCTION = re.compile(r'[A-Z][A-Z0-9_]*')


def selector_names(entry):
    """The input section names or patterns a selector or linker statement lists (words starting with a dot)."""
    return [word for group in LD_GROUP.findall(entry) for word in group.split() if word.startswith('.') and word != '.']


def ld_patterns(text):
    """(offset, file pattern, section pattern) of every input section name or pattern in a linker script's input
    lists, in script order, globs included (`*(*_name)` in a /DISCARD/ takes `.text_name` as surely as `*(.text_name)`
    does). A SORT*(...) list's file pattern is the outer one's; it is reported as '*'."""
    bare = LD_NOISE.sub(lambda m: ' ' * len(m[0]), text)
    return [(group.start(2), '*' if group[1].startswith('SORT') else group[1], word)
            for group in LD_INPUT.finditer(bare)
            if group[1].startswith('SORT') or (re.search(r'[A-Za-z0-9_*?\[]', group[1])
                                                and not LD_FUNCTION.fullmatch(group[1]))
            for word in group[2].split()]


def check_post_camera_placement(text, registry, files=None):
    """ld gives an input section to the first statement that matches it: each post-camera area's input section and
    static is named once in the script (no KEEP, /DISCARD/ or second list takes it), and no other pattern anywhere in
    it matches its name the way ld matches (fnmatch globs: a catch-all, or a /DISCARD/ `*(*_name)`, would take it
    first, and INSERT puts late_reserve.ld's blocks among devkitARM's, so script order alone proves nothing). files:
    the link's input file names, when known (a link map), so that a pattern for other files (3dsx.ld's
    `*all.rodata*(*)`) does not count; None counts every file pattern."""
    errors, patterns = [], ld_patterns(text)
    for area in registry.get('post_camera_areas', []):
        for entry in area['selectors'] + area.get('bss', []):
            for name in selector_names(entry) if AREA_PLAIN.fullmatch(entry) else []:
                exact = [at for at, _, word in patterns if word == name]
                if len(exact) != 1:
                    errors.append('post_camera_areas %s: late_reserve.ld names %s %d times; ld gives it to the first, '
                                  'so it must appear once, in its area' % (area['name'], name, len(exact)))
                    continue
                shadow = [word for _, file, word in patterns if word != name and fnmatch.fnmatchcase(name, word)
                          and (files is None or file == '*' or any(fnmatch.fnmatchcase(f, file) for f in files))]
                if shadow:
                    errors.append('post_camera_areas %s: %s is also matched by the pattern %s in late_reserve.ld; ld '
                                  'may give it to that statement' % (area['name'], name, shadow[0]))
    return errors


def section_body(text, name):
    """The statements of the output section `  <name> . :` (or `ALIGN(4) :`), comments removed, whitespace collapsed."""
    bare = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    match = re.search(r'^  ' + re.escape(name) + r' (?:\.|ALIGN\(4\)) :\s*\{(.*?)^  \}', bare, re.M | re.S)
    return ' '.join(match[1].split()) if match else None


def release_area_sections(registry=None):
    """The release areas' output section names, in late_reserve.ld's order."""
    registry = load() if registry is None else registry
    return tuple(AREA_PREFIX + area['name'] for area in registry.get('release_areas', []))


def post_camera_sections(registry=None):
    """The post-camera areas' output section names, in late_reserve.ld's order (after __twocam_limit)."""
    registry = load() if registry is None else registry
    return tuple(AREA_PREFIX + area['name'] for area in registry.get('post_camera_areas', []))


def in_order(marks):
    """Every mark found, each after the one before it."""
    return min(marks) >= 0 and marks == sorted(marks)


def check_twocam_area(text, registry):
    """late_reserve.ld's .late.twocam holds exactly the registry's twocam_area, and each release or post-camera area's
    .late.text.<name> exactly its selectors. In order: the stripfront pools, the release areas in registry order, the
    two-camera area, the post-camera areas in registry order, __late_text_end, with no other output section or
    assignment between them."""
    area = registry.get('twocam_area')
    present = ('  ' + TWOCAM_SECTION + ' . :') in text
    if area is None:
        return ['late_reserve.ld has a %s section but late-order.json has no twocam_area' % TWOCAM_SECTION] * present
    if not present:
        return ['twocam_area: late_reserve.ld has no %s output section' % TWOCAM_SECTION]
    errors = []
    actual = section_inputs(text, TWOCAM_SECTION)
    if actual != area:
        errors.append('twocam_area: %s has %r; the registry expects exactly %r' % (TWOCAM_SECTION, actual, area))
    bare = re.sub(r'/\*.*?\*/', '', text, flags=re.S)
    lists = {key: registry.get(key, []) for key in AREA_KEYS}
    names = {entry['name'] for key in AREA_KEYS for entry in lists[key]}
    camera = bare.find('  ' + TWOCAM_SECTION + ' . :')
    for header in AREA_HEADER.finditer(bare):
        if header[1] != 'stripfront' and header[1] not in names:
            errors.append('late_reserve.ld has a %s%s section but late-order.json %s has no %r entry'
                          % (AREA_PREFIX, header[1], AREA_KEYS[header.start() > camera], header[1]))
    sections = [POOLS_MARK]
    listed = {}
    for key in AREA_KEYS:
        listed[key] = []
        for entry in lists[key]:
            section = AREA_PREFIX + entry['name']
            header = '  %s %s :' % (section, AREA_ADDRESS[key])
            if header not in bare:
                errors.append('%s %s: late_reserve.ld has no %s output section (its header reads %r)'
                              % (key, entry['name'], section, header.strip()))
                continue
            listed[key].append(section)
            # Every statement of these selector-only outputs, not only the selector lines: a BYTE(), an assignment or
            # an unregistered object(COMMON) would add bytes no selector accounts for.
            got = section_body(text, section)
            if got != ' '.join(entry['selectors']):
                errors.append('%s %s: %s holds %r; the registry expects exactly its selectors %r and nothing else'
                              % (key, entry['name'], section, got, entry['selectors']))
        sections += ['  %s %s :' % (section, AREA_ADDRESS[key]) for section in listed[key]]
        if key == 'release_areas':
            sections.append('  ' + TWOCAM_SECTION + ' . :')
    errors += check_post_camera_placement(text, registry)
    marks = [bare.find(mark) for mark in sections + [LATE_END_MARK]]
    if not in_order(marks):
        def run(key, none):
            return ' '.join(listed[key]) + ' in %s order' % key if listed[key] else none
        errors.append('late order: late_reserve.ld must hold .late.text.stripfront, then %s, then %s, then %s, then '
                      '__late_text_end' % (run('release_areas', 'no release area'), TWOCAM_SECTION,
                                           run('post_camera_areas', 'no post-camera area')))
        return errors
    # Each gap: from the end of one output section to the start of the next. The pools are one line.
    closer = re.compile(r'^  \}', re.M)
    ends = [bare.index('\n', marks[0]) + 1] + [closer.search(bare, mark).end() for mark in marks[1:-1]]
    between = ''.join(bare[end:start] for end, start in zip(ends, marks[1:])).strip()
    if between:
        errors.append('late order: nothing may sit between .late.text.stripfront, %s and __late_text_end '
                      '(found %r)' % (', '.join(s.strip()[:-4] for s in sections[1:]), between[:80]))
    return errors


def place_names(kind, unit):
    """(AAC input name, late section name) for one per-model unit and kind."""
    return '.aacout.%s.%s' % (kind, unit), '.%s_%s' % (kind, unit)


def section_token(name):
    return re.compile(r'(?<![A-Za-z0-9_.])' + re.escape(name) + r'(?![A-Za-z0-9_.])')


def read_sources(root=ROOT):
    """Source files that can use ctr_place.h, as {posix relative path: text}; the header itself is left out."""
    result = {}
    for top in SOURCE_DIRS:
        for path in sorted((Path(root) / top).rglob('*')):
            if path.suffix in SOURCE_SUFFIXES and path.is_file():
                rel = path.relative_to(root).as_posix()
                if rel != PLACE_HEADER:
                    result[rel] = path.read_text(encoding='utf-8', errors='replace')
    return result


def strip_comments(text):
    """C comments become blanks (newlines kept); string and character literals stay."""
    return C_LEXEME.sub(lambda m: m[0] if m[0][0] in '"\'' else re.sub(r'[^\n]', ' ', m[0]), text)


def blank(text):
    return re.sub(r'[^\n]', ' ', text)


C_ESCAPE = re.compile(r'\\(?:([0-7]{1,3})|x([0-9A-Fa-f]+)|u([0-9A-Fa-f]{4})|U([0-9A-Fa-f]{8})|(.))', re.S)
C_SIMPLE_ESCAPE = {'a': '\a', 'b': '\b', 'f': '\f', 'n': '\n', 'r': '\r', 't': '\t', 'v': '\v'}


def splice(text):
    """C translation phase 2: every backslash-newline removed before anything is lexed, as the
    compiler removes it, inside an escape too. Returns (spliced text, the spliced offset of each removal)."""
    parts = re.split(r'\\\r?\n', text)
    at, joins = 0, []
    for part in parts[:-1]:
        at += len(part)
        joins.append(at)
    return ''.join(parts), joins


def line_of(text, joins, offset):
    """The source line of a spliced offset."""
    return text.count('\n', 0, offset) + 1 + bisect.bisect_right(joins, offset)


def decode_literal(body):
    """A C string literal's characters (body between the quotes, already spliced): every escape decoded."""
    def one(m):
        if m[1]:
            return chr(int(m[1], 8))
        if m[2] or m[3] or m[4]:
            return chr(min(int(m[2] or m[3] or m[4], 16), 0x10FFFF))
        return C_SIMPLE_ESCAPE.get(m[5], m[5])
    return C_ESCAPE.sub(one, body)


# A comment, or a string or character literal with an optional encoding prefix (not the tail of an identifier).
C_TOKEN = re.compile(r'//[^\n]*|/\*.*?\*/|(?<![A-Za-z0-9_])(?:u8|[uUL])?("(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')',
                     re.S)


def lex(text):
    """(code, runs) of spliced text: code is text with comments and literals blanked (newlines kept), so a macro name
    inside a string is no use; runs are the string-literal sequences C joins (literals with only blanks or comments
    between them), each (start, end, decoded characters)."""
    code, runs, last, joinable = [], [], 0, False
    for m in C_TOKEN.finditer(text):
        between = text[last:m.start()]
        code += [between, blank(m[0])]
        last = m.end()
        if between.strip():
            joinable = False  # some other token since the last literal
        if not m[1]:
            continue  # a comment: blank, joins nothing apart
        if m[1][0] != '"':
            joinable = False  # a character literal
            continue
        value = decode_literal(m[1][1:-1])
        if joinable:
            runs[-1] = (runs[-1][0], m.end(), runs[-1][2] + value)
        else:
            runs.append((m.start(), m.end(), value))
        joinable = True
    code.append(text[last:])
    return ''.join(code), runs


def unparsed(code, start, end):
    """A string-literal sequence (in spliced code) the preprocessor may still join to something: next to an
    identifier (a macro) or a # (stringizing), or in a #define."""
    before = code[max(0, start - 4096):start].rstrip()
    after = code[end:end + 4096].lstrip()
    if before[-1:] == '#' or re.search(r'[A-Za-z0-9_]$', before) or re.match(r'[A-Za-z_#]', after):
        return True
    line = code.rfind('\n', 0, start) + 1
    return code[line:start].lstrip().startswith('#')


def check_per_model(registry, sources, warnings=None):
    """Every per-model unit has, for each kind it uses, its AAC name and exactly one late selector; every
    UT_COLD_TEXT/UT_COLD_RODATA use names such a unit and kind; every registered kind is used; and no source
    spells a registered unit's section names by hand.
    Each source is spliced (backslash-newlines removed) first, as C does. Uses count in code only (not in strings,
    characters or comments). A name by hand is an error when it is in code or in a string-literal sequence as C
    joins and decodes it (adjacent literals, comments between them, every escape). A literal the preprocessor may
    still join (next to a macro name or #, or in a #define) that is a piece of a registered name (its head through
    ".text_"/".aacout.text." or the rodata forms, or a tail holding the whole unit name) is appended to warnings:
    a lint cannot follow the preprocessor, so this is advisory. late_floor_gate.py's Old map check is the gate."""
    errors, used = [], set()
    units = registry['per_model']
    for unit in units:
        kinds = 0
        for kind in PLACE_KINDS:
            aac, late = place_names(kind, unit)
            has_aac = registry['aac_' + kind].count(aac)
            exact = {'*(%s)' % late, 'KEEP(*(%s))' % late}
            token = section_token(late)
            selectors = [(k, s) for k in KINDS for s in registry[k] if token.search(s)]
            has_late = sum(s in exact for s in registry[kind])
            if has_aac > 1:
                errors.append('per_model %s: %s is listed %d times in aac_%s' % (unit, aac, has_aac, kind))
            if any(k != kind or s not in exact for k, s in selectors) or has_late > 1:
                errors.append('per_model %s: %s must be one late %s selector, *(%s) or KEEP(*(%s)); registry has %r'
                              % (unit, late, kind, late, late, selectors))
            elif bool(has_aac) != bool(has_late):
                missing = late + ' in late ' + kind if has_aac else aac + ' in aac_' + kind
                errors.append('per_model %s: %s has one name but not the other; add %s. Old links one name and '
                              'New/DELTARUNE the other, so a missing name drops the code on that model.'
                              % (unit, kind, missing))
            kinds += bool(has_aac or has_late)
        if not kinds:
            errors.append('per_model %s: registers neither text nor rodata names' % unit)
    registered = {(kind, unit) for unit in units for kind in PLACE_KINDS
                  if place_names(kind, unit)[0] in registry['aac_' + kind]}
    # Each registered name, with its unit and the part before the unit (".text_", ".aacout.text.", ...).
    names = {name: (unit, name[:-len(unit)]) for unit in units for kind in PLACE_KINDS
             for name in place_names(kind, unit)}
    tokens = {name: section_token(name) for name in names}
    by_name = sorted(names.items())
    for rel, raw in sorted(sources.items()):
        if not units and 'UT_COLD_' not in raw:
            continue  # no unit to spell by hand, and no use to check
        # Literals and comments are lexed as C lexes them. A macro name counts only in code (not
        # in a string), and a section name is looked for in each joined, escape-decoded string-literal sequence.
        spliced, joins = splice(raw)
        text, runs = lex(spliced)
        for match in PLACE_USE.finditer(text):
            line = line_of(text, joins, match.start())
            kind, unit = match[1].lower().removesuffix('_const'), match[2]
            if unit is None or not UNIT.fullmatch(unit):
                errors.append('%s:%d: UT_COLD_%s needs one plain unit name' % (rel, line, match[1]))
            elif (kind, unit) not in registered:
                errors.append('%s:%d: UT_COLD_%s(%s): unit %s has no registered %s pair in late-order.json per_model'
                              % (rel, line, match[1], unit, unit, kind))
            else:
                used.add((kind, unit))
        # The token regex adds boundaries to a literal name. Reject absent names only after C translation/lexing.
        hand = [(match.start(), name) for name, token in tokens.items() if name in text
                for match in token.finditer(text)]
        for start, end, value in runs:
            whole = [name for name, token in tokens.items() if name in value and token.search(value)]
            if whole:
                hand.extend((start, name) for name in whole)
                continue
            for name, (unit, head) in by_name:
                if value != name and (name.startswith(value) and len(value) >= len(head)
                                      or name.endswith(value) and len(value) >= len(unit)) \
                        and unparsed(text, start, end):
                    (warnings if warnings is not None else []).append(
                        '%s:%d: %s may be a piece of %s joined by a macro, # or #define this lint cannot read; use '
                        'UT_COLD_%s(%s) (advisory: the Old map check decides)'
                        % (rel, line_of(text, joins, start), ascii(value), name,
                           'TEXT' if '.text' in head else 'RODATA', unit))
        for start, name in sorted(hand):
            errors.append('%s:%d: %s is spelled by hand; use the ctr_place.h macro so both models place it'
                          % (rel, line_of(text, joins, start), name))
    for kind, unit in sorted(registered - used):
        errors.append('per_model %s: %s is registered but no source uses UT_COLD_%s(%s)'
                      % (unit, kind, PLACE_MACRO[kind][8:], unit))
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--registry', type=Path, default=REGISTRY)
    parser.add_argument('--base-registry', type=Path, help='landed cold order whose named inputs must keep their places')
    parser.add_argument('--ld', type=Path, default=LD)
    parser.add_argument('--root', type=Path, default=ROOT, help='tree whose sources are checked for ctr_place.h use')
    args = parser.parse_args()
    try:
        registry = load(args.registry)
    except ValueError as error:
        print('FAIL:', error)
        return 1
    errors = check(args.ld.read_text(encoding='utf-8'), registry)
    if args.base_registry:
        errors += check_cold_append(registry['cold'], load(args.base_registry)['cold'])
    errors += check_composer_tail(args.ld.read_text(encoding='utf-8'), registry)
    errors += check_twocam_area(args.ld.read_text(encoding='utf-8'), registry)
    warnings = []
    sources = read_sources(args.root)
    errors += check_per_model(registry, sources, warnings)
    errors += check_cold_sources(sources)
    header_path = args.root / PLACE_HEADER
    header = header_path.read_text(encoding='utf-8') if header_path.is_file() else ''
    overrides = re.findall(r'^#define CTR_PLACE_OLD_OVERRIDE_(\w+) ', header, re.M)
    if sorted(overrides) != sorted(registry.get('old_late_text', [])):
        errors.append('old_late_text: registry and ctr_place.h named overrides differ')
    for error in errors:
        print('FAIL:', error)
    for warning in warnings:
        print('WARN:', warning)
    if not errors:
        print('PASS: late-order.json matches all four linker input lists (%d selectors), '
              'the cold order and %d per-model unit(s).' %
              (sum(len(registry[kind]) for kind in KINDS), len(registry['per_model'])))
    return int(bool(errors))


if __name__ == '__main__':
    raise SystemExit(main())
