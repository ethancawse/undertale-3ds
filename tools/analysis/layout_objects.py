"""Qualified ELF OBJECT placement checks shared by the lab layout gates.

Input ownership comes from the link map; local identity is independently bound
to the ELF STT_FILE block. Waivers pin the ELF pair and verify a destination.
"""
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path
import hashlib
import json
import os
import posixpath
import re
import struct


@dataclass(frozen=True)
class Object:
    owner: str
    section: str
    occurrence: int
    name: str
    address: int
    size: int
    output: str = ''
    file_origin: str = ''
    local: bool = False
    digest: str = ''

    @property
    def key(self):
        return self.owner, self.section, self.occurrence, self.name

    @property
    def label(self):
        return f'{self.owner}:{self.section}#{self.occurrence}:{self.name}'


def owner_name(value):
    value = value.replace('\\', '/')
    if re.search(r'\.a\([^()]+\)$', value):
        archive, member = value.rsplit('(', 1)
        return owner_name(archive) + '(' + owner_name(member[:-1]) + ')'
    value = posixpath.normpath(value)
    # Toolchain installation and checkout roots are not input identities.
    for anchor in ('arm-none-eabi/lib/', 'lib/gcc/arm-none-eabi/', 'libctru/', 'libcitro3d/', 'portlibs/'):
        if anchor in value:
            return value[value.index(anchor):]
    match = re.search(r'(?:^|/)(build/[^/]+/.*\.a)$', value)
    if match:
        return match[1]
    if 'CMakeFiles/' in value:
        value = value[value.index('CMakeFiles/'):]
        # CMake encodes absolute source paths below <target>.dir. Keep the
        # repository-relative source identity, not the checkout prefix.
        match = re.match(r'^(CMakeFiles/[^/]+\.dir/)(.*)$', value)
        if match:
            relative = re.search(r'(?:^|/)((?:engine|platform/3ds/source|build/aot-[^/]+)/.*)$', match[2])
            if relative:
                return match[1] + relative[1]
        return value
    return value.removeprefix('./')


# A CMake target object: CMakeFiles/<target>.dir/[<md5>/]<path>.o. CMake swaps a too-long object directory for an MD5
# of it and keeps only the end of the path (CMAKE_OBJECT_PATH_MAX), so how much survives depends on the tree's length.
CMAKE_OBJECT = re.compile(r'(CMakeFiles/[^/()]+\.dir)/([0-9a-f]{32}/)?([^()]+\.o)$')


def cmake_path(text):
    """A path as build.make spells it; MSYS make writes a drive letter as a leading directory, /g/x."""
    return Path(re.sub(r'^/([A-Za-z])/', r'\1:/', text.strip()))


class CMakeRules:
    """The compile rules of the CMake build tree beside a link map (<build>/CMakeFiles/<target>.dir/build.make),
    each target read once: {object: its source} plus CMAKE_SOURCE_DIR and CMAKE_BINARY_DIR. CMake writes an object's
    source as the dependency right after its flags.make; later ones (OBJECT_DEPENDS) may be other .c files. An object
    with two such blocks, or no source there, maps to None. provenance: {owner name: (tree, path)} for each CMake
    target object object_owner named: tree 'source', 'binary' or 'outside' (then the path is from CMAKE_SOURCE_DIR,
    ../ included) for a proven source, or 'unproven' with the object's raw CMake spelling (CMakeFiles/...)."""

    def __init__(self, build):
        self.build, self.targets, self.provenance = Path(build), {}, {}

    def target(self, root):
        if root not in self.targets:
            make = self.build / root / 'build.make'
            if not make.is_file():
                self.targets[root] = None
                return None
            rules, tops, after = {}, defaultdict(list), None
            for line in make.read_text(encoding='utf-8').splitlines():
                key, sep, value = line.partition(' = ')
                if sep and key in ('CMAKE_SOURCE_DIR', 'CMAKE_BINARY_DIR'):
                    tops[key].append(cmake_path(value))
                obj, sep, dep = line.partition(': ')
                if sep and obj == after:
                    rules[obj] = dep if obj not in rules and re.search(r'\.(?:c|cpp|cc|s|S)$', dep) else None
                after = obj if sep and obj.endswith('.o') and dep == f'{root}/flags.make' else None
            if len(tops) != 2 or any(len(paths) != 1 for paths in tops.values()):
                raise MapError(f'{make}: expected one CMAKE_SOURCE_DIR and one CMAKE_BINARY_DIR')
            self.targets[root] = make, rules, tops['CMAKE_SOURCE_DIR'][0], tops['CMAKE_BINARY_DIR'][0]
        return self.targets[root]


def object_owner(raw, rules):
    """A map object's identity, the same at any build path length. Any owner but a CMake target object: owner_name.

    A CMake target object with a compile rule in the build.make beside the map is proven by that one source: its
    spelling must be CMake's for the source (relative to CMAKE_SOURCE_DIR or CMAKE_BINARY_DIR, else its absolute path;
    for a hashed directory, the kept end of that). Its name is owner_name of that unhashed spelling, made relative to
    CMAKE_SOURCE_DIR when the source is in neither tree, so never the tree's absolute path. A hashed object with no
    build.make, no rule, several rules or a rule for another source is refused (MapError): its provenance is unproven.
    An unhashed object with no rule keeps owner_name, as its spelling is CMake's whole name, but stays unproven.
    rules.provenance records each CMake object's (tree, path), ('unproven', raw spelling) for the last, so that two
    links naming different sources one way, or a proven source one way and an unproven object the other, are refused
    (provenance_conflicts); two unproven objects compare equal only at one raw spelling."""
    match = CMAKE_OBJECT.search(raw.replace('\\', '/'))
    if match is None:
        return owner_name(raw)
    root, hashed, rest = match.groups()
    target = rules.target(root)
    if target is None and hashed:
        raise MapError(f'{match[0]}: hashed object with no {root}/build.make beside the map: provenance unproven')
    if target is None or (not hashed and match[0] not in target[1]):
        return proven(rules, match[0], owner_name(raw), ('unproven', match[0]))
    make, compiled, source_dir, binary_dir = target
    spelled = compiled.get(match[0])
    if not spelled:
        why = 'no single compile rule' if match[0] in compiled else 'no compile rule'
        raise MapError(f'{match[0]}: {why} in {make}')
    source = binary_dir / cmake_path(spelled)  # a relative rule path is in the build tree
    tree, top = next(((name, path) for name, path in (('source', source_dir), ('binary', binary_dir))
                      if source.is_relative_to(path)), ('outside', None))
    plain = source.relative_to(top).as_posix() if top else spelled.strip().lstrip('/').replace(':', '_')
    if not ((dotted(plain) == rest or dotted(plain).endswith('/' + rest)) if hashed else dotted(plain) == rest):
        raise MapError(f'{match[0]}: not CMake\'s object name for its compile rule source {source}')
    if top is None:
        try:
            plain = Path(os.path.relpath(source, source_dir)).as_posix()
        except ValueError as error:
            raise MapError(f'{match[0]}: {source} has no path from {source_dir}') from error
    owner = owner_name(f'{root}/' + re.sub(r'(?:^|(?<=/))\.\.(?=/)', '__', dotted(plain)))
    return proven(rules, match[0], owner, (tree, plain))


def proven(rules, spelling, owner, provenance):
    """owner, once rules.provenance holds provenance for it; MapError if this link names owner from two."""
    if rules.provenance.setdefault(owner, provenance) != provenance:
        raise MapError(f'{spelling}: {owner} names both {rules.provenance[owner]} and {provenance}')
    return owner


def dotted(path):
    """CMake's object file name for a source path: its extension replaced by .o."""
    return posixpath.splitext(path)[0] + '.o'


def provenance_conflicts(base, cand):
    """The owner names two links give CMake objects of different provenance: different proven sources, a proven
    source against an unproven object, or two unproven raw spellings. One spelling, possibly two objects."""
    return [f'{name}: base {base[name]}, candidate {cand[name]}'
            for name in sorted(base.keys() & cand.keys()) if base[name] != cand[name]]


class Inventory(list):
    """Objects plus provenance for logs and FUNC/OBJECT name collisions."""
    def __init__(self, elf, map_path, blob, map_blob):
        super().__init__()
        self.functions = set()
        self.elf_path = Path(elf).resolve()
        self.elf_hash = hashlib.sha256(blob).hexdigest()
        self.map_path = Path(map_path).resolve()
        self.map_hash = hashlib.sha256(map_blob).hexdigest()
        self.sections = {}  # the ELF's allocated sections with contents or size: {name: (address, size)}
        self.cold_text = None  # the ELF's .text.cold file bytes (None when absent or NOBITS): check_layout's fill check
        self.receipt_pin = None  # check_layout.pin_receipt: the receipt identity a proof fixed (None: read afresh)
        self.provenance = {}  # object_owner's proven sources: {owner: (tree, path)}


def inventory_lines(base, cand):
    lines = [f'objects: base {len(base)}, cand {len(cand)}; '
             f'locals {sum(o.local for o in base)} -> {sum(o.local for o in cand)}; '
             f'ambiguous FILE groups {len(ambiguous_files(base))} -> {len(ambiguous_files(cand))}']
    for side, values in (('base', base), ('candidate', cand)):
        if isinstance(values, Inventory):
            lines.append(f'OBJECT provenance {side}: ELF SHA256 {values.elf_hash}; '
                         f'map {values.map_path}; map SHA256 {values.map_hash}')
    return lines


def ambiguous_files(values):
    """Same local name/size and indistinguishable FILE provenance across inputs.

    Preserve full FILE paths when present. A basename-only collision cannot be
    resolved using a potentially stale map, even when its extents look correct.
    """
    groups = defaultdict(set)
    for obj in values:
        if obj.local:
            groups[obj.name, obj.size, obj.file_origin].add(obj.key)
    return {key: identities for key, identities in groups.items() if len(identities) > 1}


def cswtch_renames(base, cand, base_names, cand_names):
    """Bijective retired/new GCC table names with identical storage and TU.

    Digests cover every OBJECT byte (including NOBITS zeros), as read_objects
    computes them from each ELF. Names include unsized/non-OBJECT symbols too;
    an alias must not make a still-present name look retired. This deliberately
    excludes overlapping rename chains. No generic name allowance is produced.
    """
    groups = (defaultdict(list), defaultdict(list))
    for side, values, opposite_names in ((0, base, cand_names), (1, cand, base_names)):
        ambiguous = {key for keys in ambiguous_files(values).values() for key in keys}
        for obj in values:
            if (re.fullmatch(r'CSWTCH\.[0-9]+', obj.name) and obj.name not in opposite_names
                    and obj.digest and obj.file_origin and obj.key not in ambiguous
                    and obj.name not in getattr(values, 'functions', set())):
                slot = (obj.owner, obj.section, obj.occurrence, obj.output, obj.file_origin,
                        obj.local, obj.address, obj.size, obj.digest)
                groups[side][slot].append(obj)
    pairs = []
    for slot, before in sorted(groups[0].items()):
        after = groups[1].get(slot, [])
        if len(before) == len(after) == 1:
            pairs.append((before[0], after[0]))
    return pairs


def counter_stem(obj):
    """Only sized, local data objects with an ASCII compiler counter suffix."""
    if obj.local and obj.size > 0:
        match = re.fullmatch(r'(\.LC)\.?[0-9]+|([A-Za-z_][A-Za-z_0-9]*)\.[0-9]+', obj.name)
        if match:
            return match[1] or match[2]
    return None


def closed_renames(pairs, base, cand):
    """The pairs that retire one name and introduce another, or belong to a closed swap.

    A name both links still define under the same owner, section and occurrence can be half of a rename only when
    its other definition is renamed too (a bijective swap of equal slots). An open mapping onto a surviving name is
    a moved neighbour with equal bytes, not a rename: it is dropped, and with it every pair that leaned on it.
    Callers that filter pairs afterwards (nm kinds) apply this again, or half of a cycle would survive alone.
    """
    base_keys, cand_keys = ({obj.key for obj in values} for values in (base, cand))
    pairs = list(pairs)
    while True:
        retired, introduced = {before.key for before, _ in pairs}, {after.key for _, after in pairs}
        kept = [(before, after) for before, after in pairs
                if (after.key not in base_keys or after.key in retired)
                and (before.key not in cand_keys or before.key in introduced)]
        if len(kept) == len(pairs):
            return pairs
        pairs = kept


def counter_renames(base, cand, excluded_names):
    """Pair unique storage slots by qualified identity and digest, including closed counter swaps."""
    groups = []
    for values in (base, cand):
        slots = defaultdict(list)
        ambiguous = {key for keys in ambiguous_files(values).values() for key in keys}
        counts = Counter(obj.key for obj in values)
        for obj in values:
            stem = counter_stem(obj)
            if (stem and obj.digest and obj.file_origin and obj.name not in excluded_names
                    and obj.key not in ambiguous and counts[obj.key] == 1):
                slot = (stem, obj.owner, obj.section, obj.occurrence, obj.output,
                        obj.file_origin, obj.address, obj.size, obj.digest)
                slots[slot].append(obj)
        groups.append(slots)
    old, new = groups
    return closed_renames([(before[0], new[slot][0]) for slot, before in sorted(old.items())
                           if len(before) == len(new.get(slot, ())) == 1 and before[0].name != new[slot][0].name], base, cand)


class MapError(ValueError):
    """A link map line the reader cannot classify, or a malformed map: never skipped."""


_H = r'0x[0-9a-f]+'
_MAP_ANCHOR = 'Linker script and memory map'
_OUT_FULL = re.compile(r'(\.\S+)\s+(%s)\s+(%s)(?:\s+load address\s+(%s))?' % (_H, _H, _H))
_OUT_NAME = re.compile(r'(\.\S+|COMMON|/DISCARD/)')
_OUT_CONT = re.compile(r'\s+(%s)\s+(%s)(?:\s+load address\s+(%s))?' % (_H, _H, _H))
_IN_FULL = re.compile(r' ([^\s*]\S*)\s+(%s)\s+(%s)\s+(\S.*?)' % (_H, _H))
_IN_NAME = re.compile(r' ([^\s*()\[][^\s()]*)')  # any input-section name alone on its line, not only .names (V4-4)
_IN_CONT = re.compile(r'\s+(%s)\s+(%s)\s+(\S.*?)' % (_H, _H))
_FILL = re.compile(r' \*fill\*\s+(%s)\s+(%s)(?:\s+%s)?' % (_H, _H, _H))
# A data statement, in GNU ld's full map grammar: address, size, keyword, value[, expression]. No input-section name
# column, so an input section named like "LONG.part" is an input row, never a statement.
_DATA2 = re.compile(r'\s+(%s)\s+(%s)\s+(BYTE|SHORT|LONG|QUAD|SQUAD) (%s)(?: \S.*)?' % (_H, _H, _H))
DATA_WIDTH = {'BYTE': 1, 'SHORT': 2, 'LONG': 4, 'QUAD': 8, 'SQUAD': 8}
_SYMBOL = re.compile(r'\s+(%s)\s+(\S.*?)' % _H)
_GOT_SYMBOL = '_GLOBAL_OFFSET_TABLE_'
_LOCATION_ASSIGN = re.compile(r'\s+%s\s+\. = \S.*' % _H)
_UNPROVIDED = re.compile(r'\s+\[!provide\]\s+PROVIDE \(.*\)')  # a PROVIDE the link never used (no address)
_RELAX = re.compile(r'\s+(%s) \(size before relaxing\)' % _H)
_PATTERN = re.compile(r' (?:\*|KEEP ?\(|SORT|EXCLUDE_FILE|[^\s()]*\*?\()\S.*')
_FILLMASK = re.compile(r' FILL mask %s' % _H)
_TOP = re.compile(r'(?:LOAD \S.*|START GROUP|END GROUP|OUTPUT\(.*\)|TARGET\(.*\)|INPUT\(.*\)|GROUP\(.*\)|OVERLAY.*)')
# Input owners this reader knows: object files and archive members (lib.a(member.o)). GNU ld's own stub input
# ("linker stubs") is kept as a piece, not an object row. Any other owner is refused, never dropped (V4-4).
_OBJ = re.compile(r'\.(?:o|obj)(?:\))?$')
_STUBS = 'linker stubs'


def map_layout(path, allocated=None):
    """(rows, outputs) from a GNU ld map: map_full's first two parts."""
    return map_full(path, allocated)[:2]


def map_full(path, allocated=None, text=None, relaxed=None, *, classify_script_fill=False):
    """(rows, outputs, pieces) from a GNU ld map. rows: (output, address, size, owner, section, occurrence) for every
    input owned by an object file or archive member, full object paths and repeated sections kept, each owner named
    by object_owner (with the CMake rules beside the map); outputs:
    {name: (address, size, lma)}; pieces: (output, address, size, kind, text) for the map's other allocated bytes,
    kind 'fill' (*fill*), 'data' (a BYTE/SHORT/LONG/QUAD/SQUAD statement; text is the keyword and value) or 'stubs'
    (an input of GNU ld's "linker stubs").

    Every line from "Linker script and memory map" on (the whole file when that header is absent, as in hand-made
    maps) is classified: output headers in any form, including a trailing "load address", input rows, fill, data
    statements, symbol assignments, script patterns and top-level directives. Any other line raises MapError, so a
    form this reader does not know can never silently drop rows (an earlier reader dropped every row under a
    "load address" header, and check_aacslot_leaks passed a moved .text input). Also refused:
    an input whose owner is not an object file, archive member or the linker's stubs (".lo" owners were dropped);
    two different owner paths that normalize to one identity (one/CMakeFiles/x.dir/a.o and two/...: occurrences
    would be reassigned by address); a statement whose size is not its keyword's width; and any row or piece that
    is not inside its allocated output section's extent. Allocated means named in allocated (the ELF's SHF_ALLOC
    sections) or, always, at a non-zero address: GNU ld gives every non-allocated output (.ARM.attributes, .comment,
    debug sections) address 0, and prints their merged inputs past the merged output's size.

    relaxed, when given a dict, receives {(output, owner, section, occurrence): [size, ...]}: the "(size before
    relaxing)" line(s) GNU ld prints directly under an object input row whose linked size is not its input size (a
    merged string section). Each size is bound to the one row it follows, with nothing between them; a line anywhere
    else is bound to no row. One row with more than one line keeps them all, so its reader can refuse the ambiguity.

    With classify_script_fill, a fill printed directly under a location-counter assignment is 'script fill', not
    an input's alignment. Extent-only readers keep both as 'fill'."""
    return _parse_map(path, allocated, text, relaxed, classify_script_fill)[:3]


def _parse_map(path, allocated, text, relaxed=None, classify_script_fill=False, *, bindings=None, loads=None):
    lines = (Path(path).read_text(encoding='utf-8', errors='replace') if text is None else text).splitlines()
    starts = [i for i, line in enumerate(lines) if line.rstrip() == _MAP_ANCHOR]
    if len(starts) > 1:
        raise MapError('%s: %d "%s" headers' % (path, len(starts), _MAP_ANCHOR))
    first = starts[0] + 1 if starts else 0
    rows, outputs, pieces, counts, spelled, bare = [], {}, [], Counter(), {}, {}
    rules, named = CMakeRules(Path(path).parent), {}
    # row: the key of the object input row the previous line completed (or of the row a relax line just followed)
    state = {'out': None, 'pending_out': None, 'pending_in': None, 'number': 0, 'row': None, 'row_line': 0}

    def add_output(name, address, size, lma):
        if name in outputs:
            raise MapError('%s: output %s twice' % (path, name))
        outputs[name] = (int(address, 16), int(size, 16), int(lma, 16) if lma else None)

    def inside(kind, address, size, text):
        """Every row and piece must sit inside its output's extent (a zero-size one may sit at its end)."""
        out = outputs.get(state['out'])
        if out is not None and not out[0] and state['out'] not in (allocated or ()):
            return
        if out is None:
            # Under a bare output name with no address/size (hand-made maps; GNU ld prints both for any output with
            # contents): no extent to check against. Refused when the caller names the output allocated, or when
            # the same name also has an extent anywhere in the map (checked at the end: a second, extentless header
            # must not carry rows past the real one's extent).
            if state['out'] in (allocated or ()):
                raise MapError('%s:%d: %s %s in allocated %s, which has no address and size in the map'
                               % (path, state['number'], kind, text, state['out']))
            bare.setdefault(state['out'], state['number'])
            return
        lo, hi = out[0], out[0] + out[1]
        if not (lo <= address and address + size <= hi and (size or address <= hi)):
            raise MapError('%s:%d: %s %s at %#x+%#x is outside its output %s (%#x..%#x)'
                           % (path, state['number'], kind, text, address, size, state['out'], lo, hi))

    def add_piece(kind, address, size, text):
        if state['out'] in (None, '/DISCARD/'):
            return
        address, size = int(address, 16), int(size, 16)
        inside(kind, address, size, text)
        pieces.append((state['out'], address, size, kind, text))

    def add_row(section, address, size, owner):
        if state['out'] == '/DISCARD/':
            return
        if owner == _STUBS:
            add_piece('stubs', address, size, '%s %s' % (section, owner))
            return
        if not _OBJ.search(owner):
            raise MapError('%s:%d: input %s owned by %r, which is not an object file or archive member: refused, '
                           'not dropped' % (path, state['number'], section, owner[:120]))
        if owner not in named:
            named[owner] = object_owner(owner, rules)
        raw, owner = owner, named[owner]
        if spelled.setdefault(owner, raw) != raw:
            raise MapError('%s:%d: owners %r and %r both normalize to %r: their identities would merge'
                           % (path, state['number'], spelled[owner][:120], raw[:120], owner))
        address, size = int(address, 16), int(size, 16)
        inside('input', address, size, '%s(%s)' % (owner, section))
        key = state['out'], owner, section
        rows.append((state['out'], address, size, owner, section, counts[key]))
        state['row'] = key + (counts[key],)
        state['row_line'] = state['number']
        counts[key] += 1

    def add_data(address, size, keyword, value):
        if int(size, 16) != DATA_WIDTH[keyword]:
            raise MapError('%s:%d: %s statement of %s B' % (path, state['number'], keyword, int(size, 16)))
        add_piece('data', address, size, '%s %s' % (keyword, value))

    for number, line in enumerate(lines[first:], first + 1):
        line = line.rstrip()
        state['number'] = number
        row, state['row'] = state['row'], None
        if state['pending_out'] is not None:
            match = _OUT_CONT.fullmatch(line)
            state['out'], state['pending_out'] = state['pending_out'], None
            if match:
                if state['out'] != '/DISCARD/':
                    add_output(state['out'], *match.groups())
                continue
        if state['pending_in'] is not None:
            match = _IN_CONT.fullmatch(line)
            if not match:
                raise MapError('%s:%d: input section %s has no address/size line' % (path, number, state['pending_in']))
            add_row(state['pending_in'], *match.groups())
            state['pending_in'] = None
            continue
        if not line:
            continue
        if not line[0].isspace():
            if _TOP.fullmatch(line):
                if loads is not None and line.startswith('LOAD '):
                    loads.add(line[5:].lstrip())
                state['out'] = None
                continue
            match = _OUT_FULL.fullmatch(line)
            if match:
                add_output(*match.groups())
                state['out'] = match[1]
                continue
            match = _OUT_NAME.fullmatch(line)
            if match:
                state['pending_out'] = match[1]
                continue
            raise MapError('%s:%d: unclassified top-level line %r' % (path, number, line[:120]))
        match = _RELAX.fullmatch(line)
        if match:
            if row is not None:
                state['row'] = row
                if relaxed is not None:
                    relaxed.setdefault(row, []).append(int(match[1], 16))
            continue
        if _FILLMASK.fullmatch(line):
            continue
        match = _FILL.fullmatch(line)
        if match:
            # GNU ld prints the assignment immediately above any padding that it emits for that assignment.
            # An input's alignment fill instead follows its selector, a preceding input, or that input's metadata.
            explicit = classify_script_fill and number > first + 1 and _LOCATION_ASSIGN.fullmatch(
                lines[number - 2].rstrip())
            add_piece('script fill' if explicit else 'fill', *match.groups(), '*fill*')
            continue
        match = _DATA2.fullmatch(line)
        if match:
            add_data(*match.groups())
            continue
        match = _IN_FULL.fullmatch(line)
        if match and not match[1].startswith('0x'):
            if state['out'] is None:
                raise MapError('%s:%d: input row outside an output section %r' % (path, number, line[:120]))
            add_row(*match.groups())
            continue
        match = _IN_NAME.fullmatch(line)
        if match:
            if state['out'] is None:
                raise MapError('%s:%d: input section outside an output section %r' % (path, number, line[:120]))
            state['pending_in'] = match[1]
            continue
        if _IN_CONT.fullmatch(line):
            raise MapError('%s:%d: address/size/owner line with no input section %r' % (path, number, line[:120]))
        match = _SYMBOL.fullmatch(line)
        if match:
            if bindings is not None and match[2] in bindings:
                # A bare symbol belongs only to the input row completed directly above it, not a script statement.
                attached = row if state['row_line'] == number - 1 else None
                bindings[match[2]].append((int(match[1], 16), attached))
            continue
        if _UNPROVIDED.fullmatch(line) or _PATTERN.fullmatch(line):
            continue
        raise MapError('%s:%d: unclassified line %r' % (path, number, line[:120]))
    if state['pending_in'] is not None:
        raise MapError('%s: input section %s at the end has no address/size line' % (path, state['pending_in']))
    for name, number in sorted(bare.items(), key=lambda kv: kv[1]):
        if name in outputs:
            raise MapError('%s:%d: rows under an extentless %s header, but %s has an extent elsewhere in the map'
                           % (path, number, name, name))
    return rows, outputs, pieces, spelled, rules.provenance


def map_tiling(path, sections, text=None):
    """Errors where a map does not account for every byte of the given allocated sections ({name: (address, size)},
    from the ELF): in each, the object inputs, *fill*, data statements and linker stubs tile the section exactly,
    from its address to its end, no gap and no overlap (deleting a contributor's row from both maps
    leaves the output headers equal, but leaves a hole). Raises MapError where map_full does. text, as in map_full, is
    the map's contents when the caller already read (and hashed) them. Returns (errors, summary)."""
    rows, outputs, pieces = map_full(path, set(sections), text)
    by_output = defaultdict(list)
    for output, address, size, owner, section, _ in rows:
        if size:
            by_output[output].append((address, size, 'input', '%s(%s)' % (owner, section)))
    for output, address, size, kind, text in pieces:
        if size:
            by_output[output].append((address, size, kind, text))
    errors, count = [], Counter()
    for name, (address, size) in sorted(sections.items(), key=lambda kv: (kv[1][0], kv[0])):
        if not size:
            continue
        at, end = address, address + size
        if outputs.get(name, (None, None))[:2] != (address, size):
            errors.append('%s: output %s is not in the map at %#x+%#x' % (path, name, address, size))
            continue
        for start, length, kind, text in sorted(by_output.get(name, [])):
            if start > at:
                errors.append('%s: %s %#x..%#x (%d B) is in no input, fill, data statement or stub of the map'
                              % (path, name, at, start, start - at))
            elif start < at:
                errors.append('%s: %s %s at %#x overlaps the piece before it (which ends at %#x)'
                              % (path, name, text, start, at))
            count[kind] += 1
            count[kind + ' B'] += length
            at = max(at, start + length)
        if at < end:
            errors.append('%s: %s %#x..%#x (%d B) is in no input, fill, data statement or stub of the map'
                          % (path, name, at, end, end - at))
        count['sections'] += 1
    summary = ('%d sections tiled by %d inputs (%d B), %d fill (%d B), %d data statements (%d B), %d stubs (%d B)'
               % (count['sections'], count['input'], count['input B'], count['fill'], count['fill B'], count['data'],
                  count['data B'], count['stubs'], count['stubs B']))
    return errors, summary


def map_inputs(path):
    """All linked input extents, retaining full object paths and repeated sections (map_layout's rows)."""
    return map_layout(path)[0]


def discover_map(elf, explicit=None):
    if explicit:
        return Path(explicit)
    elf = Path(elf)
    for path in (elf.with_suffix('.map'), Path(str(elf) + '.map'), elf.parent / 'release-link.map'):
        if path.is_file():
            return path
    raise ValueError(f'OBJECT ownership needs a link map for {elf}; supply --base-map/--map')


def read_objects(elf, map_path=None):
    """Read allocated, non-TLS STT_OBJECT entries, including zero-size/local ones."""
    blob = Path(elf).read_bytes()
    if blob[:7] != b'\x7fELF\x01\x01\x01' or len(blob) < 52:
        raise ValueError(f'not a little-endian ELF32: {elf}')
    offset = struct.unpack_from('<I', blob, 32)[0]
    stride, count, names_index = struct.unpack_from('<HHH', blob, 46)
    if stride != 40 or offset + count * stride > len(blob):
        raise ValueError(f'invalid ELF section table: {elf}')
    sections = [struct.unpack_from('<10I', blob, offset + i * stride) for i in range(count)]
    if not any(section[1] == 2 for section in sections):
        raise ValueError(f'OBJECT ownership needs an ELF symbol table: {elf}')
    def contents(row):
        return blob[row[4]:row[4] + row[5]]
    def string(table, at):
        return table[at:].split(b'\0', 1)[0].decode('utf-8', errors='strict')
    names = contents(sections[names_index])
    map_path = discover_map(elf, map_path)
    map_blob = map_path.read_bytes()
    result = Inventory(elf, map_path, blob, map_blob)
    result.sections = {string(names, row[0]): (row[3], row[5]) for row in sections if row[2] & 2 and row[5]}
    result.cold_text = next((contents(row) for row in sections
                             if row[2] & 2 and row[1] != 8 and string(names, row[0]) == '.text.cold'), None)
    bindings, loads = {_GOT_SYMBOL: []}, set()
    inputs, outputs, pieces, result.raw_owners, result.provenance = _parse_map(
        map_path, None, map_blob.decode('utf-8', errors='replace'), bindings=bindings, loads=loads)
    by_output = defaultdict(list)
    for row in inputs:
        by_output[row[0]].append(row)
    got_name = _GOT_SYMBOL.encode() + b'\0'
    plain_got, got_count = False, 0
    for table in sections:
        if table[1] != 2:  # SHT_SYMTAB, not a second copy from .dynsym
            continue
        if table[9] != 16 or table[5] % 16:
            raise ValueError(f'invalid ELF symbol table: {elf}')
        strings = contents(sections[table[6]])
        file_origin = ''
        for at in range(table[4], table[4] + table[5], 16):
            name, address, size, info, _other, index = struct.unpack_from('<IIIBBH', blob, at)
            if info & 15 == 4:  # STT_FILE: independent of map-derived input ownership.
                file_origin = string(strings, name)
                continue
            if strings.startswith(got_name, name):
                got_count += 1
            if info & 15 == 2 and 0 < index < len(sections):
                result.functions.add(string(strings, name))
            if info & 15 != 1 or not 0 < index < len(sections):
                continue
            section = sections[index]
            if not section[2] & 2 or section[2] & 0x400:
                continue
            name = string(strings, name)
            local = info >> 4 == 0
            output = string(names, section[0])
            # GNU ld synthesizes this local OBJECT outside every input's FILE block (before the first, or after the
            # empty-named FILE it emits for linker-made locals): its own output, or plain-S .data once proven.
            origin = file_origin
            if local and not origin and name == _GOT_SYMBOL:
                if output in ('.got', '.got.plt'):
                    origin = '<linker GOT>'
                elif output == '.data':
                    if got_count != 1:
                        raise ValueError(f'ELF symbol {_GOT_SYMBOL} is not unique: {elf}')
                    _prove_plain_got(address, size, section, blob, (inputs, outputs, pieces),
                                     bindings[_GOT_SYMBOL], loads, result)
                    origin, plain_got = '<linker GOT>', True
            if local and not origin:
                raise ValueError(f'local OBJECT {name} has no ELF STT_FILE block: {elf}')
            # Half-open intervals prevent the preceding section from owning a
            # zero-size symbol at the start of the following input section.
            owners = [row for row in by_output[output]
                      if row[1] <= address < row[1] + row[2]
                      and address + size <= row[1] + row[2]]
            if not owners and not size:
                owners = [row for row in by_output[output] if row[1] == address and row[2] == 0]
            identities = {(row[3], row[4], row[5]) for row in owners}
            if len(identities) != 1:
                raise ValueError(f'OBJECT ownership ambiguous or missing: {name} {address:#x}/{size} B '
                                 f'in {output} ({len(identities)} owners); map {map_path or elf}')
            owner, input_section, occurrence = identities.pop()
            if size and not section[3] <= address <= address + size <= section[3] + section[5]:
                raise ValueError(f'OBJECT outside ELF section: {name} {address:#x}/{size} B in {output}')
            data = bytes(size) if section[1] == 8 else blob[
                section[4] + address - section[3]:section[4] + address - section[3] + size]
            if len(data) != size:
                raise ValueError(f'OBJECT bytes truncated: {name} {address:#x}/{size} B in {output}')
            result.append(Object(owner, input_section, occurrence, name, address, size,
                                 output, origin if local else '', local,
                                 hashlib.sha256(data).hexdigest()))
    if plain_got and got_count != 1:
        raise ValueError(f'ELF symbol {_GOT_SYMBOL} is not unique: {elf}')
    return result


def _prove_plain_got(address, size, section, blob, layout, bindings, loads, inventory):
    """Prove the ARM linker GOT pair in plain-S .data before admitting its no-FILE local symbol."""
    def refuse(reason):
        raise ValueError(f'local OBJECT {_GOT_SYMBOL} in .data {address:#x}/{size} B has no ELF STT_FILE '
                         f'block and is not a proven linker GOT: {reason}: {inventory.elf_path}')
    if struct.unpack_from('<HH', blob, 16) != (2, 40):  # ET_EXEC, EM_ARM
        refuse('not an ARM executable')
    if size:
        refuse('not zero-size')
    if section[1] != 1 or section[2] & 7 != 3:  # SHT_PROGBITS, writable allocated non-executable
        refuse('its ELF section is not writable PROGBITS data')
    inputs, outputs, pieces = layout
    plt = [row for row in inputs if row[4] == '.got.plt']
    got = [row for row in inputs if row[4] == '.got']
    if len(plt) != 1 or len(got) != 1:
        refuse(f'the map has {len(got)} .got and {len(plt)} .got.plt inputs, not one each')
    (output, start, plt_size, owner, name, occurrence), (got_output, got_start, got_size, got_owner, _, _) = plt[0], got[0]
    if output != '.data' or got_output != '.data':
        refuse(f'.got in {got_output}, .got.plt in {output}')
    if start != address or plt_size != 12:  # three reserved ARM PLT words
        refuse(f'the .got.plt input is {start:#x}+{plt_size}, not 12 B starting at the symbol')
    if got_owner != owner or got_size <= 0 or got_size % 4 or got_start + got_size != start:
        refuse(f'.got {got_owner}@{got_start:#x}+{got_size} is not the same owner directly before .got.plt {owner}')
    end = start + plt_size
    if got_start % 4:
        refuse('the GOT pair is not word-aligned')
    if not section[3] <= got_start < end <= section[3] + section[5]:
        refuse(f'the GOT pair {got_start:#x}..{end:#x} is not wholly inside the ELF .data '
               f'{section[3]:#x}+{section[5]:#x}')
    if section[4] + section[5] > len(blob):
        refuse('the ELF .data bytes are truncated')
    if outputs.get(output, ())[:2] != (section[3], section[5]):
        refuse('map .data extent differs from the ELF')
    raw = inventory.raw_owners[owner]
    archive = re.fullmatch(r'(.+\.a)\([^()]+\)', raw)
    if archive:
        # LOAD names the archive, not its selected members. Require another row from this member.
        if archive[1] not in loads or not any(row[3] == owner and row[4] not in ('.got', '.got.plt') for row in inputs):
            refuse(f'archive member {owner} was not linked')
    elif raw not in loads:
        refuse(f'input owner {owner} was not loaded')

    def inside(out, at, extent):
        overlap = at < end and at + extent > got_start if extent else got_start < at < end
        # Address-zero non-allocated sections (e.g. DWARF) live in a separate address space.
        return overlap and (out in inventory.sections or outputs.get(out, (None,))[0] != 0)

    foreign = [row for row in inputs if row is not plt[0] and row is not got[0] and inside(*row[:3])]
    foreign += [piece for piece in pieces if inside(*piece[:3])]
    if foreign:
        refuse(f'{len(foreign)} other map rows or pieces in {got_start:#x}..{end:#x}, first {foreign[0]}')
    if bindings != [(start, (output, owner, name, occurrence))]:
        refuse(f'the map needs one symbol binding directly under its .got.plt row at {start:#x}, '
               f'found {len(bindings)} bindings')


def parse_waivers(rows):
    if not isinstance(rows, list):
        raise ValueError('object_waivers must be a list')
    result = []
    for row in rows:
        if not isinstance(row, dict) or set(row) - {
                'object', 'section', 'symbol', 'occurrence', 'renamed_to', 'destination_address'} \
                or not all(isinstance(row.get(key), str) and row[key]
                           for key in ('object', 'section', 'symbol', 'renamed_to')):
            raise ValueError('OBJECT waiver must name object, section, symbol and renamed_to; '
                             'destination must preserve size, bytes and FILE identity')
        if any('*' in row[key] or '?' in row[key] for key in ('object', 'section', 'symbol', 'renamed_to')):
            raise ValueError('OBJECT waivers must be exact, without wildcards')
        if 'occurrence' in row and (type(row['occurrence']) is not int or row['occurrence'] < 0):
            raise ValueError('OBJECT waiver occurrence must be a non-negative integer')
        if 'destination_address' in row and (type(row['destination_address']) is not int
                                             or row['destination_address'] < 0):
            raise ValueError('OBJECT waiver destination_address must be a non-negative integer')
        normalized = dict(row, object=owner_name(row['object']))
        if normalized in result:
            raise ValueError('duplicate OBJECT waiver')
        result.append(normalized)
    return result


def waiver_file(path, game=None, base=None, cand=None):
    data = json.loads(Path(path).read_text(encoding='utf-8'))
    if game:
        if not isinstance(data, dict) or game not in data:
            raise ValueError(f'OBJECT waiver manifest has no entry for {game}')
        data = data[game]
    waivers = parse_waivers(data.get('object_waivers', []) if isinstance(data, dict) else data)
    if waivers:
        for label, elf in (('base', base), ('candidate', cand)):
            expected = data.get(label + '_sha256') if isinstance(data, dict) else None
            if not isinstance(expected, str) or not re.fullmatch('[0-9a-f]{64}', expected) or elf is None:
                raise ValueError(f'OBJECT waivers require {label}_sha256 and the exact ELF pair')
            if hashlib.sha256(Path(elf).read_bytes()).hexdigest() != expected:
                raise ValueError(f'OBJECT waiver {label}_sha256 mismatch: regenerate after auditing this pair')
    return waivers


# The only output sections that may gain objects under a whole-page shift (check_layout.LANE_LATE without text).
APPEND_OUTPUTS = ('.late.rodata', '.late.data', '.late.bss')


def waiver_selects(waiver, obj):
    """Whether a parsed OBJECT waiver row names obj as its source (object by path or basename, input section, symbol
    and, when given, occurrence)."""
    return ((obj.owner == waiver['object'] or obj.owner.rsplit('/', 1)[-1] == waiver['object'])
            and obj.section == waiver['section'] and obj.name == waiver['symbol']
            and ('occurrence' not in waiver or obj.occurrence == waiver['occurrence']))


def compare_objects(base, cand, waivers=(), expect_shift=False, allow_inventory=False, *, aot_objects=None,
                    extents=None, check_counter_bytes=False):
    """Return problems, accepted labels, and exact base identity keys waived.

    No generic name allowlist enters this function. A basename is accepted only
    when it selects one owner/section/symbol identity across both inputs.
    The AOT selection verifier may supply a predicate over ALL same-name OBJECT
    definitions on both sides. It proves each changed definition belongs to an
    AOT input in its own map; no CLI name allowance enables that exception.
    extents (check_layout) maps each output section present on both sides to
    (base start, base end, candidate start, candidate end, appendable). With it,
    an expect_shift class must move by exactly its section's measured delta, and
    an APPEND_OUTPUTS section the caller marks appendable (non-executable on both
    sides) may also gain new objects lying wholly after the translated base end
    and inside the candidate section. Without extents no append is admitted.
    """
    old, new = defaultdict(list), defaultdict(list)
    for obj in base:
        old[obj.key].append(obj)
    for obj in cand:
        new[obj.key].append(obj)
    problems, accepted, allowed = [], [], set()
    for conflict in provenance_conflicts(getattr(base, 'provenance', {}), getattr(cand, 'provenance', {})):
        problems.append(f'OBJECT owner names different sources: {conflict}')
    for side, values in (('base', base), ('candidate', cand)):
        for (name, size, origin), identities in sorted(ambiguous_files(values).items()):
            problems.append(f'OBJECT ambiguous FILE group {side}: {name}/{size} B FILE {origin!r}; '
                            f'inputs {", ".join(sorted(f"{k[0]}:{k[1]}#{k[2]}" for k in identities))}; '
                            'rename one static or one source file')
    if not allow_inventory and (not base or not cand or abs(len(base) - len(cand)) > len(base) * .05):
        problems.append(f'OBJECT inventory changed unexpectedly: {len(base)} -> {len(cand)}; '
                        'audit before using --allow-inventory (placements remain checked)')
    if not allow_inventory and any(isinstance(xs, Inventory) and not any(o.local for o in xs)
                                   for xs in (base, cand)):
        problems.append('OBJECT local inventory is empty: locals-stripped ELF is not a qualification input')
    # A reserve expansion translates complete output sections by whole pages.
    # One outlier, missing/added identity, size or FILE change rejects the class.
    # A late section may also gain new objects at its tail (cold pages
    # shift it while the unit appends late statics); an added object that starts
    # before the translated base section end rejects the class.
    shifted = set()
    if expect_shift:
        for output in sorted({o.output for o in base if o.output}):
            keys = {o.key for o in base if o.output == output}
            dest_keys = {o.key for o in cand if o.output == output}
            pairs = [(old[k][0], new[k][0]) for k in keys
                     if len(old[k]) == len(new.get(k, [])) == 1]
            added = dest_keys - keys
            extent = None if extents is None else extents.get(output)
            if not keys <= dest_keys or len(pairs) != len(keys) or (extents is not None and extent is None):
                continue
            if added and (extent is None or not extent[4] or output not in APPEND_OUTPUTS
                          or any(k in old or len(new[k]) != 1 for k in added)):
                continue
            deltas = {b.address - a.address for a, b in pairs}
            if len(deltas) != 1:
                continue
            delta = next(iter(deltas))
            if not delta or delta % 4096 or any(
                    (a.size, a.file_origin, a.local) != (b.size, b.file_origin, b.local) for a, b in pairs):
                continue
            if extent is not None and extent[2] - extent[0] != delta:
                continue
            if not added:
                shifted.update(keys)
                accepted.append(f'OBJECT SHIFT {output}: {len(keys)} objects {delta:+d} B '
                                f'({delta // 4096:+d} pages); 0 missing, 0 resized; shiftproof still required')
                continue
            tail = extent[1] + delta
            appended = sorted((new[k][0] for k in added), key=lambda o: (o.address, o.label))
            if any(o.address < tail or o.address + o.size > extent[3] for o in appended):
                continue
            shifted.update(keys)
            accepted.append(f'OBJECT SHIFT+APPEND {output}: {len(keys)} objects {delta:+d} B '
                            f'({delta // 4096:+d} pages) with the section, appended {len(appended)} objects '
                            f'{sum(o.size for o in appended)} B after the base end at {tail:#x}: '
                            + ', '.join(f'{o.label} {o.address:#x}/{o.size} B' for o in appended)
                            + '; 0 missing, 0 resized; shiftproof still required')
    # Whatever the class verdict, no added object starts inside a moved section's translated base extent: those
    # bytes are the base's.
    if expect_shift and extents:
        for obj in cand:
            extent = extents.get(obj.output)
            if obj.key in old or not extent or extent[2] == extent[0]:
                continue
            end = extent[2] + extent[1] - extent[0]
            if extent[2] <= obj.address < end:
                problems.append(f'OBJECT added inside the translated base extent of {obj.output} '
                                f'({extent[2]:#x}..{end:#x}, section moved {extent[2] - extent[0]:+d} B): '
                                f'{obj.label} {obj.address:#x}/{obj.size} B')
    universe = {obj.key: obj for obj in (*base, *cand)}
    for waiver in parse_waivers(list(waivers)):
        matches = [key for key, obj in universe.items() if waiver_selects(waiver, obj)]
        if len(matches) != 1 or matches[0] not in old:
            problems.append(f'OBJECT waiver must select one pre-existing identity: {waiver}; matches {len(matches)}')
            continue
        key = matches[0]
        source = old[key]
        if len(source) != 1:
            problems.append(f'OBJECT waiver source is ambiguous: {waiver}')
            continue
        obj = source[0]
        if key in shifted:
            problems.append(f'OBJECT waiver unused (uniform-shift class): {obj.label}')
            continue
        dest = [o for o in cand if (o.owner, o.section, o.occurrence, o.name) == (
            obj.owner, obj.section, obj.occurrence, waiver['renamed_to'])]
        if len(dest) != 1:
            problems.append(f'OBJECT waiver destination must select one identity: {waiver}')
            continue
        target = dest[0]
        if ((obj.size, obj.file_origin, obj.local, obj.digest) !=
                (target.size, target.file_origin, target.local, target.digest)
                or not obj.digest
                or target.address != waiver.get('destination_address', obj.address)):
            problems.append(f'OBJECT waiver destination failed address/size/bytes/FILE proof: {obj.label}')
            continue
        if key == target.key and obj.address == target.address:
            problems.append(f'OBJECT waiver unused: {obj.label}')
            continue
        allowed.add(key)
        accepted.append(f'OBJECT ALLOWED {obj.label}: {obj.address:#x}/{obj.size} B -> '
                        f'{target.label} {target.address:#x}/{target.size} B; same bytes and FILE')
    waiver_count = len(allowed)
    aot_allowed = set()
    if aot_objects is not None:
        by_name = defaultdict(lambda: ([], []))
        for side, values in enumerate((base, cand)):
            for obj in values:
                by_name[obj.name][side].append(obj)
        for before, after in by_name.values():
            if aot_objects(before, after):
                aot_allowed.update(obj.key for obj in before)
    for key, values in sorted(old.items()):
        candidate = new.get(key, [])
        obj = values[0]
        if len(values) != 1 or len(candidate) > 1:
            problems.append(f'OBJECT ambiguous duplicate {obj.label}: {len(values)} -> {len(candidate)} definitions')
            continue
        if key in allowed or key in shifted:
            continue
        if candidate and (obj.address, obj.size, obj.file_origin, obj.local, obj.output) == (
                candidate[0].address, candidate[0].size, candidate[0].file_origin, candidate[0].local,
                candidate[0].output):
            if (check_counter_bytes and counter_stem(obj)
                    and (not obj.digest or obj.digest != candidate[0].digest)):
                problems.append(f'OBJECT counter bytes changed or unavailable {obj.label}: '
                                f'{obj.address:#x}/{obj.size} B')
            # Under --expect-shift an unchanged address in a section that moved is not SAME: the object left its
            # place in the section (ALIGN can hold it while the section moves, seen with a move of +8,192 B).
            extent = (extents or {}).get(obj.output) if expect_shift else None
            if extent and extent[2] != extent[0]:
                problems.append(f'OBJECT stayed put while its section moved {extent[2] - extent[0]:+d} B '
                                f'{obj.label}: {obj.address:#x}/{obj.size} B; requires explicit object_waivers entry')
            continue
        if key in aot_allowed:
            allowed.add(key)
            accepted.append(f'OBJECT AOT {obj.label}: every changed definition inside its own AOT input')
            continue
        before = f'{obj.address:#x}/{obj.size} B'
        after = f'{candidate[0].address:#x}/{candidate[0].size} B' if candidate else 'missing'
        if key not in allowed:
            changes = []
            if not candidate:
                changes.append('missing')
            else:
                if obj.address != candidate[0].address:
                    changes.append(f'moved {candidate[0].address - obj.address:+d} B')
                if obj.size != candidate[0].size:
                    changes.append('resized')
                if (obj.file_origin, obj.local) != (candidate[0].file_origin, candidate[0].local):
                    changes.append(f'FILE identity {obj.file_origin!r} -> {candidate[0].file_origin!r}')
                if obj.output != candidate[0].output:
                    changes.append('output section changed')
            problems.append(f'OBJECT {", ".join(changes)} {obj.label}: {before} -> {after}; '
                            'requires explicit object_waivers entry')
    if waivers:
        accepted.append(f'OBJECT waivers used: {waiver_count}/{len(waivers)}; unused is a failure')
    return problems, accepted, allowed
