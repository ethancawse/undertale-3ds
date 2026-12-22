"""Compare a candidate 3DS ELF's layout with its base: warm text, .rodata, .data and .bss moves, and the reserve left.

    py -3 -I tools/analysis/check_layout.py <base.elf> <candidate.elf> [--full] [--match-counter-locals]
        [--allow NAME ...] [--expect-shift] [--late-order PATH]

The candidate's late-order.json comes from its link receipt or the CMake source directory recorded beside
its ELF or map. Automatic discovery requires those records to agree. For archived or transferred builds, pass the
original registry with --late-order. Its bytes must match any hash recorded for the link. The REGISTRY line records
the chosen path, digest and source. Missing, conflicting or unreadable provenance is a tool error (exit 2).

Every sized symbol (arm-none-eabi-nm -S) is matched by name and nm type, repeated local names in order. A symbol
that exists in the base must keep its address and size in the candidate; a symbol only the candidate has must lie in
a late section (.late.text, .late.text.stripfront, the release and post-camera areas .late.text.<name>,
.late.twocam, .late.rodata, .late.data, .late.bss: late_reserve.ld), or entirely
inside an AAC slot's newly occupied suffix. AAC slot extents must stay fixed and occupancy cannot shrink; this
rule accepts additions only and never waives a pre-existing symbol's placement or identity. Every
allocated section of the base other than those must keep its address and size too, the frozen late sections
(.fatalflush, .vidfix, .heapfrag, .heapfrag_rodata) included. --allow NAME accepts any change to that symbol (a
function deliberately moved to late code, say). Pre-existing ELF OBJECT symbols have an independent qualified
check: generic --allow never waives them. --expect-shift verifies complete output sections moving by one page
multiple, exactly their own section's measured move, with equal sizes, unchanged FILE identities and no added/missing
objects. A late section that is not text (.late.rodata, .late.data, .late.bss, non-executable in both links)
may also gain objects, only at or after the translated end of its base section and inside the candidate section
(OBJECT SHIFT+APPEND: a cold-page unit that adds late statics; base bytes past the last object, anonymous literals
or fill, are never reused). Under --expect-shift an object that keeps its address while its section moves fails,
and so does any added object inside a moved section's translated base extent, whatever the class verdict. All
sections in one PT_LOAD must follow that segment's single whole-page delta. It still needs shiftproof.
Supply --object-waivers JSON (optionally --game) with base_sha256, candidate_sha256 and object_waivers entries
{"object": "file.o", "section": ".bss.input", "symbol": "name", "renamed_to": "name.1"}; repeated input sections
can also require "occurrence". The destination must keep size/bytes/FILE and address (or an explicit integer
destination_address). Unused waivers fail. A link map is required for each ELF: --base-map/--map or an adjacent .map,
<elf>.map or release-link.map. Same-name statics are matched by object/input section, not address order. Full FILE
paths distinguish local identities; indistinguishable same-name/size FILE groups fail closed, even with inventory
override, because a stale map could otherwise hide a swap.
--match-counter-locals matches sized GCC counter-named local OBJECTs (CSWTCH.N, .LCN, .LC.N and name.N) by stem,
object/input section, FILE identity, output section, address, size, and bytes. A unique pair can exchange counters
with another pair, provided each keeps its own storage. A match proves storage identity only: two identical zeroed
BSS objects may exchange counters with no way to establish their C variable identities. An in-place byte change
to a same-name counter local fails when this option is enabled. A candidate counter local that no pair claims, from
the TU of a pair whose base name it carries, with an identity the base lacks and overlapping no base definition, is
new storage (new statics renumber their TU's later ones): it is judged as an added symbol under that name plus
" (new storage)". --full only controls reporting. Explicit object waivers keep their original names.
The AOT verifier separately opts into allow_cswtch_renames: retired/new
CSWTCH.N OBJECT names with bijective, identical storage and object/TU identity
are compared under the old name in private copies and reported explicitly as
WAIVED-CSWTCH-RENAME.
--expect-shift is for a deliberate one-time move of the data
segments, such as adding the reserves: text must still not move, and the rodata, data and bss moves are summarised
as delta histograms instead of failing. The AAC rodata slot (__aacout_rodata_*) and the TLS sections (.tdata, .tbss)
live in those segments: under --expect-shift each must move by exactly its PT_LOAD segment's measured page delta,
with its size (and the slot's occupancy rule) unchanged; without the flag they keep their addresses.
TLS remains independent: --expect-shift alone is not the complete gate.
Without it, the tool is the gate for late code: 0 failures means
nothing that existed moved.
--composer-tail-empty also proves, from the candidate's link map, that the composer test build's inputs (the
composer_tail of late-order.json, the last inputs of late text in late_reserve.ld) link nothing in this build: the
map shows each of the tail's patterns once and no input section of those names. Every build except build.sh m0b
passes it; an m0b build fails it by design.
compare() always checks the candidate's link map for cold code, for every caller that loads the candidate with load()
(this CLI, check_cold_runs.py and the verifiers): every input section .text.cold.<unit> or .rodata.cold.<unit>
must lie inside the .text.cold output section (late_reserve.ld's shared cold code). A whole-object capture earlier in
the script (z_battletouch.o's .text.*, say) would otherwise take a cold-tagged function into late text silently.
A map with no .text.cold output and no cold input passes and says so; cold
inputs with no .text.cold output fail. The map must first be bound to the candidate: release-link.objects beside the
ELF (the build writes it) records this ELF's and this map's sha256, and the map tiles every allocated ELF section.
A stale, foreign or truncated map, or a missing receipt, is a tool error (exit 2).
A populated .text.cold is admitted (COLD lines) when, and only when, that check passes, the map holds nothing in
.text.cold but cold inputs, .text.cold is exactly [__cold_text_start, __cold_text_limit) starting at
__late_text_limit, and every new or moved symbol definition in it lies inside one of those map-validated cold inputs
(a base definition may leave only from the base's .text.cold). Any other new section or symbol, and any moved non-cold
symbol, still fails; the .rodata/.data/.bss page move still needs --expect-shift.
The post-camera areas (late-order.json "post_camera_areas") are checked on the candidate whenever its link has
__twocam_limit and __late_text_limit. Every non-empty output section that intersects [__twocam_limit,
__late_text_limit) must be a listed area, except the late text reserve filler at exactly [__late_text_end,
__late_text_limit); the areas must lie in the registry's order, each inside that window and ending before
__late_text_limit (late_reserve.ld's reserve keeps one byte). An output section's name is not proof of its input: the
candidate's link map input rows must show every input in an area matching one of that area's selectors, and every
input a registered area or area-static selector names inside its own output section; a registered selector that took
inputs in the base link must take some in the candidate. An area's other map bytes may only be ld's padding of the
next input to its own alignment (fewer bytes than that, ending on its boundary), the alignment read from the object
the link receipt lists with its sha256, so a layout check of a selected link needs its build directory. The object's
section is found by name and size: the linked size, or, for a merged string section ld shrank, the one "(size before
relaxing)" the map prints under that exact input row, on a mergeable section only. The map's echo
of the linker script must name each area input once, with no other pattern for this link's files matching it (a
/DISCARD/ glob). A BYTE() statement, an explicit `. += n` or an area with no input fails.
When the base's link fixes the camera area's size (the map's __twocam_overflow cap is not 0x7fffffff: a release with
CTRPORT_TWOCAM), the candidate's __twocam_start, __twocam_limit and cap must equal the base's whatever else the link
holds; a lab link, which packs, has no cap. POST-CAMERA lines report each area's place and the bytes left.

The report ends with the reserve left in the candidate (from late_reserve.ld's __late_*_start/end/limit symbols), or
each segment's page padding when the candidate has no reserve. Both inputs must be built alike: same game, model,
flags, AOT set and clean/dirty state. Exit status 0 when there are no failures.
"""
from __future__ import annotations

import argparse
import bisect
from collections import Counter, defaultdict
from dataclasses import dataclass, field, replace
import copy
import fnmatch
import hashlib
import itertools
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
from layout_objects import (read_objects, compare_objects, waiver_file, inventory_lines, cswtch_renames,  # noqa: E402
                            counter_renames, counter_stem, closed_renames, ambiguous_files, discover_map, map_inputs,
                            map_full, map_tiling, object_owner, parse_waivers, waiver_selects, Inventory,
                            APPEND_OUTPUTS, CMakeRules)
import aac_capacity  # noqa: E402
import late_order  # noqa: E402

DEVKITARM_BIN = Path('C:/devkitPro/devkitARM/bin')
FROZEN = ('.fatalflush', '.vidfix', '.heapfrag', '.heapfrag_rodata')
# .late.text.stripfront: the strips front's string pools, after .late.text in their own output section so that ld
# cannot merge them with earlier late inputs (late_reserve.ld); empty outside stripfront builds. Then the release
# areas, one .late.text.<name> each, from late-order.json "release_areas" (the first, musahead, is empty in DELTARUNE).
# .late.twocam: the two-camera area; empty outside CTRPORT_TWOCAM builds. After its reserved end, the
# post-camera areas, one .late.text.<name> each, from late-order.json "post_camera_areas" (empty unless selected).
LANE_LATE = frozenset(('.late.text', '.late.text.stripfront', '.late.twocam', '.late.rodata', '.late.data', '.late.bss'))
TWOCAM_MARKS = ('__twocam_start', '__twocam_end', '__twocam_limit')
RECEIPT = 'release-link.objects'  # platform/3ds/link_objects.cmake: this link's ELF and map sha256
RESERVES = ('text', 'rodata', 'data')
AAC_CAPACITIES = {'text': aac_capacity.TEXT['n3ds'], 'rodata': aac_capacity.RODATA}
# The capacities a slot may have (aac_capacity.py): UNDERTALE New 59,780 B of AAC text (43,396 B before the resize),
# UNDERTALE Old 80,260 B. A layout pair must still have the same extent on both sides, so a pair across the New
# resize fails here by design.
AAC_CAPACITY_SETS = {'text': aac_capacity.TEXT_KNOWN, 'rodata': aac_capacity.RODATA_KNOWN}
PAGE = 0x1000


@dataclass(frozen=True)
class Section:
    name: str
    kind: str  # PROGBITS, NOBITS, ...
    addr: int
    size: int
    flags: str
    align: int = field(default=0, compare=False)  # section alignment (readelf's Al), 0 when not read

    @property
    def end(self) -> int:
        return self.addr + self.size

    @property
    def region(self) -> str:
        if 'X' in self.flags:
            return 'text'
        if 'W' not in self.flags:
            return 'rodata'
        return 'bss' if self.kind == 'NOBITS' else 'data'


@dataclass
class Layout:
    sections: list[Section]
    symbols: dict[tuple[str, str], list[tuple[int, int]]]
    plain: dict[str, int]  # unsized symbols (late_reserve.ld's limits), by name
    segments: list[tuple[int, int, int]]  # (vaddr, filesz, memsz) of each PT_LOAD
    tls: list[Section] | None = None  # TLS sections (.tdata, .tbss): compared by place, not used for regions
    objects: list | None = None  # Qualified STT_OBJECT identities from ELF and link map.
    # The link map's input rows (output, address, size, owner, section, occurrence) and its other allocated bytes
    # (output, address, size, kind, text: layout_objects.map_full's pieces); None reads both, when needed, from the map
    # the OBJECT inventory came from.
    inputs: list | None = None
    pieces: list | None = None
    # The two-camera area's fixed size: None reads it from the link map (the __twocam_overflow cap), 0 means none.
    camera_cap: int | None = None
    # {(object, input section, size): alignment}; None reads each from the object the link receipt binds.
    input_aligns: dict | None = None
    # {(output, object, input section, occurrence): [size before relaxing, ...]}: layout_objects.map_full's relaxed,
    # bound to the input rows; read with them from the map (None with inputs given: no row was relaxed).
    relaxed: dict | None = None

    def input_rows(self) -> list | None:
        """The map's input rows, from the map bytes the OBJECT inventory hashed (None when unreadable or changed)."""
        if self.inputs is None and self.objects is not None and getattr(self.objects, 'map_path', None) is not None:
            try:
                blob, relaxed = Path(self.objects.map_path).read_bytes(), {}
                if hashlib.sha256(blob).hexdigest() != self.objects.map_hash:
                    raise ValueError(f'{self.objects.map_path} changed after it was read for OBJECT ownership')
                text = blob.decode('utf-8', errors='replace')
                self.inputs, _, self.pieces = map_full(self.objects.map_path, text=text, relaxed=relaxed,
                                                       classify_script_fill=True)
                self.relaxed = relaxed
            except (OSError, ValueError):
                return None
        return self.inputs

    def owner_at(self, addr: int, size: int) -> tuple[str, str] | None:
        """The (object path, input section) whose map row, in one of this ELF's allocated sections (debug inputs
        overlap them from address 0), holds addr..addr+size, if exactly one does."""
        rows = self.input_rows()
        if rows is None:
            return None
        allocated = {section.name for section in self.sections}
        owners = {(owner, section) for output, start, length, owner, section, _ in rows
                  if length and output in allocated and start <= addr and addr + max(size, 1) <= start + length}
        return owners.pop() if len(owners) == 1 else None

    def section_at(self, addr: int, size: int = 1) -> Section | None:
        for section in self.sections:
            if section.addr <= addr and addr + max(size, 1) <= section.end and section.size:
                return section
        return None


def parse_sections(text: str, tls: bool = False) -> list[Section]:
    """Allocated sections from `readelf -SW`, skipping TLS (whose symbols are offsets, not addresses); with tls, the
    TLS ones only (argbenchr7b R7B-3.1: their place and size are compared too)."""
    sections = []
    for line in text.splitlines():
        if ']' not in line or not line.lstrip().startswith('['):
            continue
        fields = line.split(']', 1)[1].split()
        if len(fields) < 9 or fields[0] in ('Name', 'NULL'):
            continue
        name, kind, addr, _off, size, _es = fields[:6]
        rest = fields[6:]
        flags = rest[0] if len(rest) == 4 else ''
        try:
            section = Section(name, kind, int(addr, 16), int(size, 16), flags, int(rest[-1]))
        except ValueError:
            continue
        if 'A' in flags and ('T' in flags) == tls:
            sections.append(section)
    return sorted(sections, key=lambda s: (s.addr, s.size))


def parse_segments(text: str) -> list[tuple[int, int, int]]:
    segments = []
    for line in text.splitlines():
        fields = line.split()
        if len(fields) >= 6 and fields[0] == 'LOAD':
            segments.append((int(fields[2], 16), int(fields[4], 16), int(fields[5], 16)))
    return segments


def parse_symbols(text: str) -> tuple[dict[tuple[str, str], list[tuple[int, int]]], dict[str, int]]:
    """Sized symbols from `nm -n -S --defined-only`, and unsized ones by name."""
    sized = defaultdict(list)
    plain = {}
    for line in text.splitlines():
        parts = line.split()
        if len(parts) == 4:
            sized[(parts[3], parts[2])].append((int(parts[0], 16), int(parts[1], 16)))
        elif len(parts) == 3:
            plain[parts[2]] = int(parts[0], 16)
    return dict(sized), plain


def tool(name: str, override: str | None) -> str:
    if override:
        return override
    found = shutil.which(f'arm-none-eabi-{name}')
    return found or str(DEVKITARM_BIN / f'arm-none-eabi-{name}.exe')


def run(command: list[str]) -> str:
    return subprocess.run(command, capture_output=True, text=True, check=True, timeout=60,
                          stdin=subprocess.DEVNULL).stdout


def require_bss_nobits(sections: list[Section]) -> None:
    """Loaded zero-state inputs/outputs must never become file-backed data."""
    bad = [f'{s.name}: {s.kind}' for s in sections
           if 'A' in s.flags and s.name.startswith(('.bss', '.late.bss')) and s.kind != 'NOBITS']
    if bad:
        raise ValueError('File-backed BSS: ' + ', '.join(bad))


def load(path: Path, nm: str, readelf: str, map_path: Path | None = None) -> Layout:
    # This entry point is also used by other CLIs which do not catch ValueError.
    # Exit like a CLI tool error there too, never traceback or return an empty gate.
    try:
        symbols, plain = parse_symbols(run([nm, '-n', '-S', '--defined-only', str(path)]))
        sections = run([readelf, '-SW', str(path)])
        allocated, tls = parse_sections(sections), parse_sections(sections, tls=True)
        require_bss_nobits(allocated + tls)
        return Layout(allocated, symbols, plain, parse_segments(run([readelf, '-lW', str(path)])),
                      tls, read_objects(path, map_path))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f'LAYOUT TOOL ERROR: {error}', file=sys.stderr)
        raise SystemExit(2) from None


def recorded_path(value: str, record: Path) -> Path:
    if sys.platform == 'win32' and re.match(r'^/[A-Za-z]/', value):
        value = value[1] + ':' + value[2:]
    path = Path(value)
    if not path.is_absolute():
        raise ValueError(f'{record} records a relative path {value!r}; supply --late-order')
    return path


DIGEST = re.compile(r'[0-9a-f]{64}')


class LinkReceipt:
    """One read of a link's RECEIPT: sha256 is the hash of the bytes read, and every binding and lookup uses those
    bytes. Object rows are 'sha256 path', the path as the link loaded it, relative to root (the map's folder). rows
    keeps every line under the text after its first space, so a repeated or malformed row for a path sits beside the
    real one, never overwrites it, and its lookup refuses."""

    def __init__(self, path: Path, root: Path):
        data = path.read_bytes()
        self.path, self.root, self.sha256 = path, root, hashlib.sha256(data).hexdigest()
        self.lines = data.decode('utf-8').splitlines()
        self.rows, self.recorded = defaultdict(list), {'elf': [], 'map': []}
        for line in self.lines:
            first, _, rest = line.partition(' ')
            self.rows[rest].append(first)
            if first in self.recorded:
                self.recorded[first].append(rest)

    def bind(self, check: str, elf_path, elf_hash: str, map_path, map_hash: str) -> 'LinkReceipt':
        """ValueError unless the receipt records exactly this ELF and this map, one line each."""
        for kind, values in self.recorded.items():
            if len(values) > 1:
                raise ValueError(f'{check}: {self.path} records {kind} twice')
        elf, link_map = (next(iter(values), None) for values in self.recorded.values())
        if elf != elf_hash:
            raise ValueError(f'{check}: {self.path} records another ELF ({elf}), not {elf_path} ({elf_hash})')
        if link_map != map_hash:
            raise ValueError(f'{check}: {map_path} ({map_hash}) is not the map {self.path} records for this link '
                             f'({link_map}): stale, another link\'s, or truncated')
        return self

    def exact(self, raw: str) -> tuple[Path, str]:
        """(object path, sha256) of the one row for this exact map path. ValueError for none, a repeat (even of the
        same sha256) or a malformed row beside it; other paths' rows are not looked at."""
        digests = self.rows.get(raw, [])
        if len(digests) != 1 or not DIGEST.fullmatch(digests[0]):
            raise ValueError(f'{self.path} needs exactly one object hash for {raw}')
        return self.root / raw, digests[0]

    def owners(self) -> dict[str, tuple[Path, str]]:
        """exact() of every object row (a path with a sha256 row), by its normalized owner name (object_owner, the
        map rows' name), for readers that know only that name. All or nothing: any bad object row, or two distinct paths
        that normalize to one owner, raises ValueError; neither path is ever taken as that owner's object."""
        result, rules = {}, CMakeRules(self.root)
        for raw, firsts in self.rows.items():
            if raw and any(DIGEST.fullmatch(first) for first in firsts):
                record = self.exact(raw)
                owner = object_owner(raw, rules)
                if owner in result:
                    raise ValueError(f'{self.path}: repeated object identity {owner}')
                result[owner] = record
        return result


ABSENT = 'absent'  # pin_receipt's identity for a link with no RECEIPT


def pin_receipt(objects: Inventory, expected: str | None = None) -> str:
    """Fix this link's RECEIPT identity (its sha256, or ABSENT) for the rest of a proof: from then on link_receipt
    refuses a receipt withdrawn, replaced or added after this read, rather than proving from another one. expected:
    the identity an earlier stage of the same proof already used (the retained-tail strict postcheck); ValueError
    unless the receipt read now is that one."""
    path = objects.elf_path.parent / RECEIPT
    try:
        current = LinkReceipt(path, objects.map_path.parent).sha256
    except FileNotFoundError:
        current = ABSENT
    if expected is not None and current != expected:
        raise ValueError(f'{path} is not the link receipt this proof already used (sha256 {expected}, now {current})')
    objects.receipt_pin = current
    return current


def link_receipt(objects: Inventory, check: str | None) -> LinkReceipt:
    """The RECEIPT beside this link's ELF as it is now, bound to the ELF and map bytes the Inventory hashed unless
    check is None. FileNotFoundError when there is none; after pin_receipt, ValueError unless it is still the pinned
    receipt (or still absent)."""
    path = objects.elf_path.parent / RECEIPT
    try:
        receipt = LinkReceipt(path, objects.map_path.parent)
    except FileNotFoundError:
        if objects.receipt_pin in (None, ABSENT):
            raise
        receipt = None
    current = ABSENT if receipt is None else receipt.sha256
    if objects.receipt_pin is not None and current != objects.receipt_pin:
        raise ValueError(f'{check or "link receipt"}: {path} was withdrawn or changed after this proof first read it '
                         f'(sha256 {objects.receipt_pin}, now {current})')
    if check is None:
        return receipt
    return receipt.bind(check, objects.elf_path, objects.elf_hash, objects.map_path, objects.map_hash)


def read_registry(path: Path, source: str, expected_sha256: str | None = None, *, elf: Path | None = None) -> dict:
    """Report the exact bytes used for this gate. For cache discovery, flag newer source as a diagnostic."""
    with path.open('rb') as stream:
        data = stream.read()
        newer = elf is not None and os.fstat(stream.fileno()).st_mtime_ns > elf.stat().st_mtime_ns
    digest = hashlib.sha256(data).hexdigest()
    freshness = ' newer_than_elf=yes' if newer else ''
    print(f'REGISTRY {path.as_posix()} sha256={digest} source={source}{freshness}')
    if expected_sha256 is not None and digest != expected_sha256:
        raise ValueError(f'{path} differs from the link receipt (expected SHA-256 {expected_sha256}). '
                         'Pass the original registry with --late-order.')
    return late_order.parse(data.decode('utf-8'), path)


def candidate_registry(cand: Layout, explicit: Path | None = None) -> dict:
    """Read the candidate link's registry. In-memory test layouts have only the fixed late sections by default."""
    if not isinstance(cand.objects, Inventory):
        return {} if explicit is None else read_registry(explicit.resolve(), 'flag')

    elf, link_map = cand.objects.elf_path, cand.objects.map_path
    receipt = elf.with_name(RECEIPT)
    paths = {}
    digest = None
    try:
        link = link_receipt(cand.objects, None)
    except FileNotFoundError:
        link = None
    entries = [line for line in link.lines if line.startswith('# late-order ')] if link else []
    if entries:
        link.bind('late-order', elf, cand.objects.elf_hash, link_map, cand.objects.map_hash)
        match = re.fullmatch(r'# late-order ([0-9a-f]{64}) (.+)', entries[0])
        if len(entries) != 1 or match is None:
            raise ValueError(f'{receipt} has invalid or ambiguous late-order metadata')
        digest, value = match.groups()
        if explicit is None:
            paths[receipt] = recorded_path(value, receipt).resolve()

    if explicit is not None:
        return read_registry(explicit.resolve(), 'flag', digest)

    for cache in dict.fromkeys((elf.with_name('CMakeCache.txt'), link_map.with_name('CMakeCache.txt'))):
        try:
            lines = cache.read_text(encoding='utf-8').splitlines()
        except FileNotFoundError:
            continue
        homes = [line.partition('=')[2] for line in lines if line.startswith('CMAKE_HOME_DIRECTORY:')]
        if len(homes) != 1 or not homes[0]:
            raise ValueError(f'{cache} has missing or ambiguous CMAKE_HOME_DIRECTORY; supply --late-order')
        home = recorded_path(homes[0], cache)
        if not home.match('platform/3ds'):
            raise ValueError(f'{cache} records {home}, expected an absolute platform/3ds directory; supply --late-order')
        paths[cache] = (home.parents[1] / 'tools/analysis/late-order.json').resolve()

    if not paths:
        raise ValueError(f'no source tree recorded for {elf} or {link_map}; supply --late-order')
    if len(set(paths.values())) != 1:
        sources = ', '.join(f'{record} -> {path}' for record, path in paths.items())
        raise ValueError(f'ambiguous source tree for {elf} ({sources}); supply --late-order')
    registry = next(iter(paths.values()))
    try:
        if digest is not None:
            return read_registry(registry, 'receipt', digest)
        return read_registry(registry, 'cmakecache', elf=elf)
    except FileNotFoundError as error:
        raise ValueError(f'recorded registry {registry} is missing; supply --late-order') from error


def lane_late_sections(registry: dict) -> frozenset[str]:
    return LANE_LATE.union(late_order.release_area_sections(registry), late_order.post_camera_sections(registry))


AREA_SELECTOR_OBJECT = re.compile(r'\*([A-Za-z0-9_]+\.o)\(([^()]*)\)')
CAMERA_CAP = re.compile(r'__twocam_overflow = \(\(__twocam_end - __twocam_start\) > (0x[0-9a-f]+)\)')
NO_CAMERA_CAP = 0x7fffffff


def selector_takes(selector: str, owner: str, section: str) -> bool:
    """Whether an area selector (late_order.area_selector's forms) names the input section `section` of `owner`."""
    if selector == f'*({section})':
        return True
    match = AREA_SELECTOR_OBJECT.fullmatch(selector)
    return bool(match) and Path(owner.split('(')[0]).name == match[1] and any(
        fnmatch.fnmatchcase(section, pattern) for pattern in match[2].split())


def camera_cap(layout: Layout) -> int | None:
    """The fixed two-camera area size of this link, or None (a lab link, or no camera area): the cap CMake substitutes
    into late_reserve.ld's __twocam_overflow (0x7fffffff when none), read from the map read_objects hashed."""
    if layout.camera_cap is not None:
        return layout.camera_cap or None
    map_path = getattr(layout.objects, 'map_path', None)
    if map_path is None:
        return None
    blob = Path(map_path).read_bytes()
    if hashlib.sha256(blob).hexdigest() != layout.objects.map_hash:
        raise ValueError(f'{map_path} changed after it was read for OBJECT ownership')
    match = CAMERA_CAP.search(blob.decode('utf-8', errors='replace'))
    cap = int(match[1], 16) if match else NO_CAMERA_CAP
    return None if cap == NO_CAMERA_CAP else cap


def post_camera_check(base: Layout, cand: Layout, registry: dict, report: Report) -> None:
    """FAIL lines for the candidate's opt-in areas after the camera's reserved end (see the module text)."""
    try:
        fixed = camera_cap(base)
        cand_cap = camera_cap(cand) if fixed else None
    except (OSError, ValueError) as error:
        report.fail(f'two-camera area: {error}')
        fixed = None
    if fixed:
        before = tuple(base.plain.get(mark) for mark in ('__twocam_start', '__twocam_limit')) + (fixed,)
        after = tuple(cand.plain.get(mark) for mark in ('__twocam_start', '__twocam_limit')) + (cand_cap,)
        if before != after:
            report.fail('the fixed two-camera area moved or changed size: __twocam_start/__twocam_limit/cap '
                        + '/'.join('none' if v is None else f'{v:#010x}' for v in before) + ' -> '
                        + '/'.join('none' if v is None else f'{v:#010x}' for v in after))
    order = late_order.post_camera_sections(registry)
    present = [s for s in cand.sections if s.size and s.name in order]  # sections are sorted by address
    start, limit = cand.plain.get('__twocam_limit'), cand.plain.get('__late_text_limit')
    if start is None or limit is None:
        if present:
            report.fail('post-camera areas ' + ', '.join(s.name for s in present) + ' in a link without '
                        '__twocam_limit and __late_text_limit')
        return
    end = cand.plain.get('__late_text_end')
    for section in cand.sections:
        if not section.size or section.addr >= limit or section.end <= start or section.name in order:
            continue
        if section.name == '.late.text.reserve' and (section.addr, section.end) == (end, limit):
            continue
        report.fail(f'section {section.name} 0x{section.addr:08x}..0x{section.end:08x}: inside the camera\'s reserved '
                    f'end (__twocam_limit 0x{start:08x}) .. __late_text_limit 0x{limit:08x} but not listed in '
                    f'late-order.json post_camera_areas')
    post_camera_inputs(base, cand, registry, report, present)
    post_camera_script(cand, registry, report)
    if not present:
        return
    ranks = [order.index(s.name) for s in present]
    if ranks != sorted(ranks):
        report.fail('post-camera areas out of late-order.json order: '
                    + ', '.join(f'{s.name} at 0x{s.addr:08x}' for s in present) + '; the registry has '
                    + ', '.join(order))
    for section in present:
        if section.addr < start:
            report.fail(f'post-camera area {section.name} at 0x{section.addr:08x} starts before the camera\'s '
                        f'reserved end (__twocam_limit 0x{start:08x})')
        if section.end >= limit:
            report.fail(f'post-camera area {section.name} 0x{section.addr:08x}..0x{section.end:08x} overflows the late '
                        f'text reserve: it must end before __late_text_limit 0x{limit:08x}')
    for section in present:
        report.say(f'POST-CAMERA {section.name}: 0x{section.addr:08x} +{section.size} B, '
                   f'{section.addr - start} B after __twocam_limit 0x{start:08x}; {limit - section.end - 1} B left '
                   f'before __late_text_limit 0x{limit:08x}')


def input_object_record(objects: Inventory, owner: str, check: str) -> tuple[Path, str]:
    """The one exact original input object row, for the map's own spelling of owner, in the receipt for this ELF and
    map."""
    if getattr(objects, 'elf_path', None) is None or getattr(objects, 'map_path', None) is None:
        raise ValueError('no link map and receipt')
    raw = objects.raw_owners.get(owner)
    if raw is None:
        raise ValueError(f'{objects.map_path} does not identify the original path of {owner}')
    return link_receipt(objects, check).exact(raw)


def input_object_size(layout: Layout, output: str, owner: str, section: str, occurrence: int, size: int) -> int:
    """The size of a linked input row in its object: its linked size, or, when the map prints "(size before relaxing)"
    under this exact row (output, object, input section, occurrence; layout_objects.map_full's relaxed), that one size.
    ld shrinks a merged string section as it links, so the linked size is then no size of the object's section. A
    recorded size must be larger than the linked one (anything else is no shrink); ValueError for that or for more
    than one record. The object's section must then be mergeable (input_alignment's merged)."""
    sizes = (layout.relaxed or {}).get((output, owner, section, occurrence))
    if sizes is None:
        return size
    if len(sizes) != 1:
        raise ValueError(f'the map prints {len(sizes)} sizes before relaxing under {owner}({section}) in {output}')
    if sizes[0] <= size:
        raise ValueError(f'the map\'s size before relaxing of {owner}({section}), {sizes[0]} B, is not larger than its '
                         f'linked {size} B')
    return sizes[0]


def input_alignment(layout: Layout, owner: str, section: str, size: int, merged: bool = False) -> int:
    """The alignment (readelf's Al) of an input section, read from its object, which the link receipt (RECEIPT beside
    the ELF) must list with the same sha256: the map does not print alignments. The object's sections of that name and
    size (with merged, only mergeable ones: readelf flag M) must agree on one. ValueError when it cannot be proven."""
    if layout.input_aligns is not None:
        if (owner, section, size) not in layout.input_aligns:
            raise ValueError(f'no alignment recorded for {owner}({section})')
        return layout.input_aligns[owner, section, size]
    path, digest = input_object_record(layout.objects, owner, 'input alignment')
    if hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise ValueError(f'{path} is not the object {RECEIPT} records for this link')
    aligns = {s.align for s in parse_sections(run([tool('readelf', None), '-SW', str(path)]))
              if (s.name, s.size) == (section, size) and (not merged or 'M' in s.flags)}
    if len(aligns) != 1:
        raise ValueError(f'{path} has {len(aligns)} alignments for a {"mergeable " if merged else ""}{section} of '
                         f'{size} B')
    return aligns.pop()


def post_camera_script(layout: Layout, registry: dict, report: Report) -> None:
    """The link map echoes the linker script as ld ran it (devkitARM's 3dsx.ld with late_reserve.ld INSERTed): there
    too each area input is named once, and no other pattern matches it. A /DISCARD/ glob that took a registered input
    leaves an empty area, which an unselected link has too, so only the script shows it."""
    map_path = getattr(layout.objects, 'map_path', None)
    if map_path is None or not registry.get('post_camera_areas'):
        return
    try:
        blob = Path(map_path).read_bytes()
        if hashlib.sha256(blob).hexdigest() != layout.objects.map_hash:
            raise ValueError(f'{map_path} changed after it was read for OBJECT ownership')
    except (OSError, ValueError) as error:
        report.fail(f'post-camera areas: {error}')
        return
    script = blob.decode('utf-8', errors='replace').split('Linker script and memory map', 1)[-1]
    # ld matches a file pattern against each input file (an archive member by its archive and by its member name).
    rows, files = layout.input_rows(), None
    if rows is not None:
        files = {row[3] for row in rows}
        for owner in list(files):
            member = re.fullmatch(r'(.*)\((.*)\)', owner)
            if member:
                files.update(member.groups())
    for error in late_order.check_post_camera_placement(script, registry, files):
        report.fail('link map: ' + error.replace('late_reserve.ld', 'the linked script'))


def post_camera_inputs(base: Layout, cand: Layout, registry: dict, report: Report, present) -> None:
    """The map's input rows, both ways: every input in an area is one of that area's selectors, and every input a
    registered area (or area-static) selector names lies in that area (or in .late.bss). Inputs elsewhere in the window
    lie in an output section the section check above already refuses. A registered selector that took inputs in the
    base link must take some here (a /DISCARD/ or a lost object would drop them and leave nothing else to refuse). An
    area's other bytes may only be ld's alignment fill before one of its inputs: fewer bytes than that input's
    alignment, ending exactly at its next aligned address. A BYTE() statement, stubs, a trailing fill or an explicit
    `. += n` hold bytes no selector accounts for."""
    owners = {late_order.AREA_PREFIX + area['name']: area['selectors']
              for area in registry.get('post_camera_areas', [])}
    statics = late_order.post_camera_bss(registry)
    rows = cand.input_rows()
    if rows is None:
        if present:
            report.fail('post-camera areas ' + ', '.join(s.name for s in present) + ' with no link map input rows to '
                        'prove what they hold')
        return
    allocated = {section.name for section in cand.sections}
    for output, addr, size, owner, section, _ in rows:
        if not size or output not in allocated:
            continue
        where = f'{owner}({section}) 0x{addr:08x} +{size} B in {output}'
        if output in owners:
            if not any(selector_takes(selector, owner, section) for selector in owners[output]):
                report.fail(f'input {where}: no selector of that post-camera area names it')
        for area, selectors in owners.items():
            if area != output and any(selector_takes(selector, owner, section) for selector in selectors):
                report.fail(f'input {where}: post-camera area {area} names it, but it is not there')
        if output != '.late.bss' and any(selector_takes(selector, owner, section) for selector in statics):
            report.fail(f'input {where}: a post-camera area static, but it is not in .late.bss')
    base_rows = base.input_rows() or []
    for area in registry.get('post_camera_areas', []):
        for selector in area['selectors'] + area.get('bss', []):
            had = sum(1 for row in base_rows if row[2] and selector_takes(selector, row[3], row[4]))
            if had and not any(row[2] and selector_takes(selector, row[3], row[4]) for row in rows):
                report.fail(f'post_camera_areas {area["name"]}: {selector} took {had} input(s) in the base link and '
                            f'none here (discarded or dropped)')
    after = {(output, addr): (owner, section, size, occurrence)
             for output, addr, size, owner, section, occurrence in rows if size}
    for output, addr, size, kind, text in cand.pieces or ():
        if not size or output not in owners:
            continue
        where = f'{kind} {text!r} 0x{addr:08x} +{size} B in {output}'
        following = after.get((output, addr + size))
        if kind != 'fill' or following is None:
            report.fail(f'{where}: post-camera area bytes that are not its inputs or alignment fill before one')
            continue
        # The input's own alignment: the output section's alignment is no bound (ld lowers it to what an unaligned
        # start allows, 1 for fadefix on UNDERTALE Old).
        owner, section, input_size, occurrence = following
        try:
            object_size = input_object_size(cand, output, owner, section, occurrence, input_size)
            align = input_alignment(cand, owner, section, object_size, merged=object_size != input_size)
        except (OSError, ValueError, subprocess.SubprocessError) as error:
            report.fail(f'{where}: the alignment of {owner}({section}) after it cannot be proven ({error})')
            continue
        if not (size < align and (addr + size) % align == 0):
            report.fail(f'{where}: not ld\'s padding of {owner}({section}) to its {align}-byte alignment')
    starts = set(after)
    for section in present:
        if not any(output == section.name for output, _ in starts):
            report.fail(f'post-camera area {section.name} holds {section.size} B but no input of the link map')


def is_lane_late(section: Section | None, late_sections: frozenset[str]) -> bool:
    return section is not None and section.name in late_sections


def is_reserve(section: Section) -> bool:
    return section.name.startswith('.late.') and section.name.endswith('.reserve')


def segment_delta(base: Layout, cand: Layout, addr: int) -> int:
    """The measured move of the PT_LOAD segment holding base address addr (the same segment index in the candidate).
    ValueError when the segments don't pair up, addr is in none of them, or the move is not whole pages."""
    if len(base.segments) != len(cand.segments):
        raise ValueError('load segment count changed')
    for (vaddr, _filesz, memsz), (cvaddr, _cfilesz, _cmemsz) in zip(base.segments, cand.segments):
        if vaddr <= addr < vaddr + memsz:
            if (cvaddr - vaddr) % PAGE:
                raise ValueError(f'segment at 0x{vaddr:08x} moved {cvaddr - vaddr:+d} B, not whole pages')
            return cvaddr - vaddr
    raise ValueError(f'0x{addr:08x} is in no loaded segment')


def aac_append_regions(base: Layout, cand: Layout, expect_shift: bool = False) -> list[tuple[int, int]]:
    """Qualified new occupancy only; absent markers confer no permission."""
    regions = []
    for kind, capacity in AAC_CAPACITIES.items():
        names = [f'__aacout_{kind}_{part}' for part in ('start', 'used_end', 'end')]
        if not any(name in layout.plain for layout in (base, cand) for name in names):
            continue
        if not all(name in layout.plain for layout in (base, cand) for name in names):
            raise ValueError(f'AAC {kind}: incomplete slot markers')
        start, used, end = (base.plain[name] for name in names)
        cstart, cused, cend = (cand.plain[name] for name in names)
        # --expect-shift: the slot moves with its segment's measured delta (the rodata slot by the cold pages);
        # extent, capacity and occupancy are then compared exactly as without a shift.
        delta = segment_delta(base, cand, start) if expect_shift and base.segments else 0
        if (start + delta, end + delta) != (cstart, cend) or end - start not in AAC_CAPACITY_SETS[kind]:
            raise ValueError(f'AAC {kind}: slot extent changed' + (f' (segment delta {delta:+d} B)' if delta else ''))
        capacity = end - start
        if not start <= used <= end or not cstart <= used + delta <= cused <= cend:
            raise ValueError(f'AAC {kind}: invalid or shrinking occupancy')
        sections = [base.section_at(start, capacity), cand.section_at(cstart, capacity)]
        if any(section is None or section.name != '.' + kind or 'W' in section.flags
               or ('X' in section.flags) != (kind == 'text') for section in sections):
            raise ValueError(f'AAC {kind}: slot is not inside its read-only output section')
        regions.append((used + delta, cused))
    # Occupancy is granted only with the whole slot family, as check_aacslot_leaks requires,
    # so a known rodata capacity without its text slot (no pair to check) grants nothing.
    if regions and len(regions) != len(AAC_CAPACITIES):
        raise ValueError('AAC slots: incomplete slot family (text and rodata markers are both required)')
    # A known rodata capacity alone is not enough; the slot pair must be one aac_capacity.py
    # names, so Old's 7,148 B rodata slot never reads with New's or an unknown text slot.
    for layout in (base, cand):
        names = [f'__aacout_{kind}_{part}' for kind in ('text', 'rodata') for part in ('start', 'end')]
        if all(name in layout.plain for name in names):
            ts, te, rs, re_ = (layout.plain[name] for name in names)
            if not aac_capacity.known_capacity_pair(te - ts, re_ - rs):
                raise ValueError(f'AAC slots: capacity pair text {te - ts} B, rodata {re_ - rs} B is not known')
    return regions


class Report:
    def __init__(self, full: bool):
        self.full = full
        self.lines: list[str] = []
        self.failures = 0

    def say(self, line: str) -> None:
        self.lines.append(line)

    def fail(self, line: str) -> None:
        self.failures += 1
        self.lines.append('FAIL ' + line)


def check_segment_shifts(base: Layout, cand: Layout, report: Report) -> None:
    """Every non-filler output section must follow its corresponding PT_LOAD."""
    if not base.segments and not cand.segments:  # synthetic, non-loaded unit fixtures
        return
    if len(base.segments) != len(cand.segments):
        report.fail('SHIFT load segment count changed')
        return
    sections = {s.name: s for s in cand.sections}
    for old in base.sections:
        new = sections.get(old.name)
        if new is None or is_reserve(old) or not old.size:
            continue  # inventory/extent checks below handle missing sections and fillers
        indices = [i for i, (addr, _, length) in enumerate(base.segments)
                   if addr <= old.addr and old.end <= addr + length]
        if len(indices) != 1:
            report.fail(f'SHIFT section {old.name}: ambiguous or missing base PT_LOAD')
            continue
        index = indices[0]
        address, _, length = cand.segments[index]
        delta = address - base.segments[index][0]
        if (delta % PAGE or new.addr - old.addr != delta
                or not (address <= new.addr and new.end <= address + length)):
            report.fail(f'SHIFT section {old.name}: address delta {new.addr - old.addr:+d} B, '
                        f'PT_LOAD {index} delta {delta:+d} B; must follow one whole-page segment delta')


def further_definitions(base: Layout, cand: Layout, old: list[tuple[int, int]], new: list[tuple[int, int]],
                        late_sections: frozenset[str]):
    """A repeated local name's further definitions in the candidate, as sorted (address, size, (owner, section)), when
    every base definition keeps its owner (object path and input section from the link map), address and size, and
    each further one is sized, in a late section, and from an object the base's map does not link. Else None
    (either map missing or an owner not found counts as not proven)."""
    base_rows, cand_rows = base.input_rows(), cand.input_rows()
    if base_rows is None or cand_rows is None:
        return None
    old_ids = Counter((a, s, base.owner_at(a, s)) for a, s in old)
    new_ids = Counter((a, s, cand.owner_at(a, s)) for a, s in new)
    if any(owner is None for _, _, owner in old_ids) or any(owner is None for _, _, owner in new_ids):
        return None
    if old_ids - new_ids:
        return None
    further = sorted((new_ids - old_ids).elements())
    base_objects = {owner for _, _, _, owner, _, _ in base_rows}
    if not further or any(size <= 0 or owner in base_objects or not is_lane_late(cand.section_at(addr, size), late_sections)
                          for addr, size, (owner, _) in further):
        return None
    return further


def object_extents(base: Layout, cand: Layout, allow_append: bool = True) -> dict:
    """compare_objects' extents: each allocated output section named once on both sides, as (base start, base end,
    candidate start, candidate end, appendable). Appendable: one of layout_objects.APPEND_OUTPUTS, non-executable in
    both links (a .late.text without X must not qualify)."""
    sides = []
    for layout in (base, cand):
        names = Counter(s.name for s in layout.sections)
        sides.append({s.name: s for s in layout.sections if names[s.name] == 1})
    old, new = sides
    return {name: (old[name].addr, old[name].end, new[name].addr, new[name].end,
                   allow_append and name in APPEND_OUTPUTS and 'X' not in old[name].flags + new[name].flags)
            for name in old.keys() & new.keys()}


NEW_STORAGE = '{} (new storage)'  # check_layout's own name for new counter storage; never an nm symbol name


def definitions(layout: Layout) -> set[tuple[str, int, int]]:
    """Every definition a link holds, as (name, address, size): each sized nm row (functions and data alike) and each
    ELF OBJECT (nm's parsed rows lack some: names with spaces, zero-size objects it lists unsized). The one
    classification both late admissions use: new counter storage may overlap no base definition, and an added late
    definition may overlap no retained one (a candidate definition the base has at the same address and size, or a
    proved waiver destination)."""
    found = {(name, addr, size) for (name, _), defs in layout.symbols.items() for addr, size in defs}
    found.update((obj.name, obj.address, obj.size) for obj in layout.objects or ())
    return found


def storage_test(defs):
    """Whether [address, address + max(size, 1)) meets any of defs' [address, address + max(size, 1)) (a zero-size
    OBJECT holds its one address)."""
    spans = sorted((addr, addr + max(size, 1)) for _, addr, size in defs)
    starts = [start for start, _ in spans]
    reach = list(itertools.accumulate((end for _, end in spans), max))

    def meets(address: int, size: int) -> bool:
        index = bisect.bisect_left(starts, address + max(size, 1))
        return index > 0 and reach[index - 1] > address
    return meets


def new_counter_storage(base: Layout, cand: Layout, pairs) -> list:
    """Candidate counter locals that are new storage under a name the pairing gives back to a renumbered base slot.

    GCC numbers a TU's static locals in one sequence, so new statics ahead of existing ones take the low numbers and
    every later one is renumbered (z_battlesplit.o: candidate ctrT1Kinds_.231 holds base .229's slot, and its own
    .229 is a new late static). After normalization the number would name both. A candidate counter local is new
    storage only when it shares the TU (owner and FILE) of the pair whose base name it carries, is in no ambiguous
    FILE group of the raw candidate (renaming it would hide that group from compare_objects), and overlaps no base
    storage: any of the base's definitions(). That excludes every pair's own candidate (it sits on its base slot) and
    the base object itself (closed_renames drops a pair whose base identity the candidate still defines). It is then
    judged under its own name as an added symbol: in a late section, or a failure."""
    taken = {(before.name, before.owner, before.file_origin) for before, _ in pairs}
    ambiguous = {key for keys in ambiguous_files(cand.objects).values() for key in keys}
    fresh = [obj for obj in cand.objects if counter_stem(obj) and (obj.name, obj.owner, obj.file_origin) in taken
             and obj.key not in ambiguous]
    if not fresh:
        return []
    used = storage_test(definitions(base))
    return [obj for obj in fresh if not used(obj.address, obj.size)]


def normalize_object_names(cand: Layout, pairs, fresh=()) -> Layout:
    renamed = {after: before.name for before, after in pairs}
    renamed.update((obj, NEW_STORAGE.format(obj.name)) for obj in fresh)
    objects = copy.copy(cand.objects)
    objects[:] = [replace(obj, name=renamed[obj]) if obj in renamed else obj for obj in cand.objects]
    slots = {(after.name, after.address, after.size): before.name for before, after in pairs}
    slots.update(((obj.name, obj.address, obj.size), NEW_STORAGE.format(obj.name)) for obj in fresh)
    symbols = defaultdict(list)
    renamed_keys = set()
    for (name, kind), definitions in cand.symbols.items():
        for address, size in definitions:
            symbol = slots.get((name, address, size), name)
            symbols[symbol, kind].append((address, size))
            if symbol != name:
                renamed_keys.add((symbol, kind))
    # Preserve nm's tie order on unrelated keys. Only renamed groups merge.
    for key in renamed_keys:
        symbols[key].sort()
    return replace(cand, objects=objects, symbols=dict(symbols))


def full_counter_pairs(base: Layout, cand: Layout, waivers):
    excluded = set(base.plain) | set(cand.plain)
    for values in (base.objects, cand.objects):
        excluded.update(getattr(values, 'functions', ()))
    for waiver in waivers:
        excluded.update((waiver['symbol'], waiver['renamed_to']))

    def nm_slots(layout):
        slots = defaultdict(list)
        for (name, kind), definitions in layout.symbols.items():
            for address, size in definitions:
                slots[name, address, size].append(kind)
        return slots

    old, new = nm_slots(base), nm_slots(cand)
    pairs = []
    for before, after in counter_renames(base.objects, cand.objects, excluded):
        kinds = old[before.name, before.address, before.size]
        if len(kinds) == 1 and kinds == new[after.name, after.address, after.size]:
            pairs.append((before, after))
    # (after the kind filter: an edge it refuses must take the rest of its swap with it)
    return closed_renames(pairs, base.objects, cand.objects)


def compare(base: Layout, cand: Layout, allow: frozenset[str] = frozenset(), expect_shift: bool = False,
            full: bool = False, object_waivers=(), allow_inventory=False, aot_objects=None,
            allow_cswtch_renames=False, allow_append=True, match_counter_locals=False, *, registry=None) -> Report:
    report = Report(full)
    try:
        registry = candidate_registry(cand) if registry is None else registry
        late_sections = lane_late_sections(registry)
    except (OSError, ValueError) as error:
        print(f'LAYOUT TOOL ERROR: {error}', file=sys.stderr)
        raise SystemExit(2) from None
    post_camera_check(base, cand, registry, report)
    try:
        aac_regions = aac_append_regions(base, cand, expect_shift)
    except ValueError as error:
        report.fail(str(error))
        aac_regions = []
    cold = None  # the candidate's proven .text.cold window: only its map-validated cold inputs may add symbols
    if isinstance(cand.objects, Inventory):  # every Layout from load(); synthetic unit layouts carry no map
        cold = cold_layout_check(cand, report)
    if cold is not None and cold.start != cand.plain.get('__late_text_limit'):
        report.fail(f'cold text: {COLD_OUTPUT} starts at 0x{cold.start:08x}, not at __late_text_limit')
        cold = None
    # The base's cold inputs: a base definition may leave only from a tagged cold input of a proven base window
    # (its own receipt-bound map, markers and late text limit), never merely from an output named .text.cold.
    base_cold = next((s for s in base.sections if s.name == COLD_OUTPUT), None)
    base_window = None
    if base_cold is not None and base_cold.size and isinstance(base.objects, Inventory):
        base_window = cold_layout_check(base, report, 'base ')
        if base_window is not None and base_window.start != base.plain.get('__late_text_limit'):
            report.fail(f'base cold text: {COLD_OUTPUT} starts at 0x{base_window.start:08x}, not at '
                        f'__late_text_limit')
            base_window = None
    cold_span = (cold.start, cold.limit) if cold is not None else next(
        ((s.addr, s.end) for s in cand.sections if s.name == COLD_OUTPUT), None)

    def in_base_cold(addr: int, size: int) -> bool:
        return base_window is not None and base_window.holds(addr, size)

    def base_cold_anchor(section: Section) -> bool:
        """The base's .text.cold sits at its own __late_text_limit, as a proven window or the empty canonical form."""
        limit = base.plain.get('__late_text_limit')
        if limit != section.addr:
            return False
        if section.size:
            return base_window is not None and base_window.admits(section)
        return base.plain.get('__cold_text_start') == base.plain.get('__cold_text_limit') == section.addr
    if match_counter_locals and base.objects is not None and cand.objects is not None:
        pairs = full_counter_pairs(base, cand, object_waivers)
        if pairs:
            if isinstance(base.objects, Inventory):
                bound_map(base.objects)
            fresh = new_counter_storage(base, cand, pairs)
            cand = normalize_object_names(cand, pairs, fresh)
            for before, after in pairs:
                report.say(f'OBJECT COUNTER RENAME {before.label} -> {after.name}: '
                           f'{before.address:#x}/{before.size} B; same section, object/TU and bytes')
            for obj in fresh:
                report.say(f'OBJECT COUNTER NEW {obj.label}: {obj.address:#x}/{obj.size} B; unpaired, and its name '
                           f'goes back to a renumbered slot of its TU: judged as {NEW_STORAGE.format(obj.name)}')
    elif allow_cswtch_renames and base.objects is not None and cand.objects is not None:
        base_names = {name for name, _ in base.symbols} | base.plain.keys() | {o.name for o in base.objects}
        cand_names = {name for name, _ in cand.symbols} | cand.plain.keys() | {o.name for o in cand.objects}
        pairs = cswtch_renames(base.objects, cand.objects, base_names, cand_names)
        if pairs:
            cand = normalize_object_names(cand, pairs)
            for before, after in pairs:
                report.say(f'WAIVED-CSWTCH-RENAME {before.label} -> {after.name}: '
                           f'{before.address:#x}/{before.size} B; same section, object/TU and bytes')
    if expect_shift:
        check_segment_shifts(base, cand, report)
    object_names, waived_to = set(), set()
    if base.objects is not None and cand.objects is not None:
        for line in inventory_lines(base.objects, cand.objects):
            report.say(line)
        problems, accepted, allowed = compare_objects(base.objects, cand.objects, object_waivers,
                                                      expect_shift, allow_inventory, aot_objects=aot_objects,
                                                      extents=object_extents(base, cand, allow_append),
                                                      check_counter_bytes=match_counter_locals)
        for problem in problems:
            report.fail(problem)
        for line in accepted:
            report.say(line)
        object_names = {obj.name for obj in base.objects if obj.key in allowed}
        # The destinations of the waivers compare_objects proved (the one candidate identity with renamed_to, at the
        # proved address, with the same bytes, size and FILE): renames, not additions.
        waived_to = {(obj.owner, obj.section, obj.occurrence, waiver['renamed_to'])
                     for waiver in parse_waivers(list(object_waivers)) for obj in base.objects
                     if obj.key in allowed and waiver_selects(waiver, obj)}
    same = Counter()
    late_added = cold_symbols = 0
    shifts: dict[str, Counter] = defaultdict(Counter)
    shift_first: dict[tuple[str, int], str] = {}
    # Storage the candidate keeps from the base, in candidate addresses (otherwise a new x.1 (d) on the
    # surviving guard in .late.data, whose bytes then changed, would pass): definitions at the same address and size in
    # both links, and each proved waiver destination (the base's bytes under a new name or address). No added or
    # further late definition may overlap it, except a destination itself. Under --expect-shift only definitions at
    # unchanged addresses count as kept.
    base_defs, cand_defs = definitions(base), definitions(cand)
    kept = storage_test(base_defs & cand_defs)
    destinations = {(obj.name, obj.address, obj.size) for obj in cand.objects or () if obj.key in waived_to}
    renamed = storage_test(destinations)

    def retained(name: str, addr: int, size: int) -> bool:
        return kept(addr, size) or ((name, addr, size) not in destinations and renamed(addr, size))

    reuse = (' overlaps storage the base also defines (a definition the candidate keeps at the same address and '
             'size, or a proved waiver destination)')

    def region_of(layout: Layout, addr: int, size: int) -> str:
        section = layout.section_at(addr, size)
        return section.region if section else 'other'

    for key in sorted(base.symbols.keys() | cand.symbols.keys()):
        name, kind = key
        old, new = base.symbols.get(key, []), cand.symbols.get(key, [])
        label = f'{name} ({kind})'
        if old == new:
            for addr, size in old:
                same[region_of(base, addr, size)] += 1
            if full:
                report.say(f'SAME {label}: {[(hex(a), s) for a, s in old]}')
            continue
        qualified_object = name in object_names and all(
            any(obj.name == name and (obj.address, obj.size) == (a, s) for obj in base.objects)
            for a, s in old) and all(
            any(obj.name == name and (obj.address, obj.size) == (a, s) for obj in cand.objects)
            for a, s in new)
        if name in allow or qualified_object:
            report.say(f'ALLOWED {label}: base={[(hex(a), s) for a, s in old]}, '
                       f'candidate={[(hex(a), s) for a, s in new]}')
            continue
        if cold is not None or base_window is not None:
            # Cold code may be added, moved or removed, but only inside cold inputs: definitions in the base's
            # proven cold inputs and in the candidate's map-validated cold inputs drop out; the rest must match.
            keep_old = [d for d in old if not in_base_cold(*d)]
            keep_new = [d for d in new if not (cold is not None and cold.holds(*d))]
            if keep_old == keep_new and (len(keep_old) != len(old) or len(keep_new) != len(new)):
                cold_symbols += 1
                report.say(f'COLD {label}: base={[(hex(a), s) for a, s in old]}, '
                           f'candidate={[(hex(a), s) for a, s in new]} inside cold input sections')
                continue
        if cold_span is not None:
            # Anything else touching the cold window fails in every mode (--expect-shift's fallback included): a
            # definition that overlaps it but is not wholly inside one cold input (a straddle past the limit).
            stray = [(a, s) for a, s in new if a < cold_span[1] and a + max(s, 1) > cold_span[0]
                     and not (cold is not None and cold.holds(a, s))]
            if stray:
                report.fail(f'cold text: {label} {[(hex(a), s) for a, s in stray]} overlaps {COLD_OUTPUT} '
                            f'0x{cold_span[0]:08x}..0x{cold_span[1]:08x} but lies in no single cold input section')
                continue
        if not old:
            if all(size > 0 and any(lo <= addr and addr + size <= hi for lo, hi in aac_regions)
                   for addr, size in new):
                for addr, size in new:
                    report.say(f'AAC {label}: 0x{addr:08x}, {size} B in newly occupied slot suffix')
                continue
            if all(is_lane_late(cand.section_at(a, s), late_sections) for a, s in new):
                reused = [(a, s) for a, s in new if retained(name, a, s)]
                if reused:
                    report.fail(f'added {label}: {[(hex(a), s) for a, s in reused]}{reuse}')
                    continue
                late_added += len(new)
                for addr, size in new:
                    report.say(f'LATE {label}: 0x{addr:08x}, {size} B in {cand.section_at(addr, size).name}')
                continue
            if expect_shift and all(region_of(cand, a, s) != 'text' for a, s in new):
                report.say(f'NOTE added {label}: {[(hex(a), s) for a, s in new]}')
                continue
            report.fail(f'added {label}: {[(hex(a), s) for a, s in new]} outside a late section')
            continue
        # A name the base already has, defined once more by new late code (a header helper emitted out of line in
        # each unit that calls it). Qualified by the link map: every base definition keeps its owner (object path and
        # input section), address and size. Each additional definition belongs to an unlinked-in-base object, in a new
        # late section. Matching only name and address would let a new first object take a base slot.
        further = further_definitions(base, cand, old, new, late_sections)
        if further is not None:
            reused = [(a, s) for a, s, _ in further if retained(name, a, s)]
            if reused:
                report.fail(f'further {label}: {[(hex(a), s) for a, s in reused]}{reuse}')
                continue
            late_added += len(further)
            for addr, size, (owner, section) in further:
                report.say(f'LATE {label}: 0x{addr:08x}, {size} B in {cand.section_at(addr, size).name} from '
                           f'{owner}({section}) (one more definition, from an object the base does not link; the '
                           f'base\'s {len(old)} keep their owners, addresses and sizes)')
            continue
        region = region_of(base, old[0][0], old[0][1])
        if expect_shift and region in ('rodata', 'data', 'bss'):
            if len(old) == len(new) and all(os == ns for (_, os), (_, ns) in zip(old, new)):
                for (oa, _), (na, _) in zip(old, new):
                    delta = na - oa
                    shifts[region][delta] += 1
                    shift_first.setdefault((region, delta), name)
                continue
            if not new:
                report.say(f'NOTE removed {label}: {[(hex(a), s) for a, s in old]}')
                continue
            report.say(f'NOTE resized {label}: base={[(hex(a), s) for a, s in old]}, '
                       f'candidate={[(hex(a), s) for a, s in new]}')
            continue
        moves = ', '.join(f'0x{oa:08x}->0x{na:08x} ({na - oa:+d} B), size {os}->{ns} B'
                          for (oa, os), (na, ns) in zip(old, new))
        if len(old) != len(new):
            moves = f'{len(old)} -> {len(new)} definitions; ' + moves
        report.fail(f'{region} {label}: {moves}')

    # ELF OBJECTs nm's parsed rows lack, with an identity the base lacks, judged as added definitions like the symbols
    # above (otherwise a new "new alias" over a retained guard whose bytes changed is
    # never visited; compare_objects judges a base identity that moved). A proved waiver destination is a rename, not
    # an addition; counter and switch-table renames already carry their base names here. Real links have none with a
    # size (6 zero-size crtbegin/crt0 markers per link).
    listed = {(name, addr, size) for (name, _), defs in cand.symbols.items() for addr, size in defs}
    base_keys = {obj.key for obj in base.objects or ()}
    for obj in cand.objects or ():
        place = (obj.name, obj.address, obj.size)
        if (not obj.size or place in listed or place in base_defs or obj.key in base_keys
                or obj.key in waived_to):
            continue
        section = cand.section_at(obj.address, obj.size)
        if not is_lane_late(section, late_sections):
            report.fail(f'added OBJECT {obj.label}: 0x{obj.address:08x}, {obj.size} B outside a late section')
        elif retained(obj.name, obj.address, obj.size):
            report.fail(f'added OBJECT {obj.label}: 0x{obj.address:08x}, {obj.size} B{reuse}')
        else:
            late_added += 1
            report.say(f'LATE OBJECT {obj.label}: 0x{obj.address:08x}, {obj.size} B in {section.name}')

    # Sections: everything the base has keeps its place, except the late areas and the reserves.
    cand_sections = {s.name: s for s in cand.sections}
    for section in base.sections:
        if section.name in late_sections or is_reserve(section):
            continue
        other = cand_sections.get(section.name)
        if other is None:
            if section.size:
                report.fail(f'section {section.name} is gone')
            continue
        if (other.addr, other.size) == (section.addr, section.size):
            continue
        if cold is not None and other.addr == section.addr and cold.admits(other) and base_cold_anchor(section):
            report.say(f'COLD section {COLD_OUTPUT}: 0x{other.addr:08x} +{section.size} B -> +{other.size} B, exactly '
                       f'[__cold_text_start, __cold_text_limit)')
            continue
        text = (f'section {section.name}: 0x{section.addr:08x} +{section.size} B -> '
                f'0x{other.addr:08x} +{other.size} B (address {other.addr - section.addr:+d} B, '
                f'size {other.size - section.size:+d} B)')
        if expect_shift and section.region != 'text':
            report.say('SHIFT ' + text)
        else:
            report.fail(text)
    base_names = {s.name for s in base.sections}
    for section in cand.sections:
        if section.name not in base_names and section.name not in late_sections and not is_reserve(section) \
                and section.size:
            if cold is not None and cold.admits(section) and \
                    base.plain.get('__late_text_limit') == section.addr:
                report.say(f'COLD section {COLD_OUTPUT}: new at 0x{section.addr:08x} +{section.size} B, exactly '
                           f'[__cold_text_start, __cold_text_limit) at the late text limit')
                continue
            report.fail(f'new section {section.name} at 0x{section.addr:08x}, {section.size} B')

    # TLS sections (argbenchr7b R7B-3.1): each keeps its address and size, and none is added. Under --expect-shift
    # the address moves by exactly its segment's measured delta (the cold pages push .data and its TLS).
    base_tls = {s.name: s for s in base.tls or []}
    cand_tls = {s.name: s for s in cand.tls or []}
    for name in sorted(base_tls.keys() | cand_tls.keys()):
        old, new = base_tls.get(name), cand_tls.get(name)
        delta, why = 0, ''
        if expect_shift and old is not None and base.segments:
            try:
                delta = segment_delta(base, cand, old.addr)
            except ValueError as error:
                why = f' ({error})'
        if old is not None and new is not None and not why and (old.addr + delta, old.size) == (new.addr, new.size):
            if delta:
                report.say(f'SHIFT TLS section {name}: 0x{old.addr:08x} -> 0x{new.addr:08x} ({delta:+d} B = segment '
                           f'delta), {old.size} B')
            continue
        if old is None and new is not None and not new.size:
            continue
        report.fail(f'TLS section {name}: base {(hex(old.addr), old.size) if old else None}, candidate '
                    f'{(hex(new.addr), new.size) if new else None}'
                    + (f', segment delta {delta:+d} B' if delta else '') + why)

    # A section outside every loaded segment is never mapped (a NOLOAD .late.bss was).
    if cand.segments:
        for section in cand.sections:
            if section.size and not any(v <= section.addr and section.end <= v + m for v, _f, m in cand.segments):
                report.fail(f'section {section.name} (0x{section.addr:08x}, {section.size} B) lies outside every '
                            f'loaded segment')

    for region in ('rodata', 'data', 'bss'):
        if shifts[region]:
            parts = []
            for delta, count in sorted(shifts[region].items()):
                pages = '' if delta % PAGE else f' = {delta // PAGE} pages'
                parts.append(f'{delta:+d} B{pages} x{count} (first {shift_first[(region, delta)]})')
            report.say(f'SHIFT {region} symbols: ' + '; '.join(parts))

    counts = ', '.join(f'{region} {same[region]}' for region in ('text', 'rodata', 'data', 'bss'))
    if cold_symbols:
        report.say(f'cold symbols: {cold_symbols} added or moved, each inside a map-validated cold input section '
                   f'of {COLD_OUTPUT} 0x{cold.start:08x}..0x{cold.limit:08x}' if cold else
                   f'cold symbols: {cold_symbols} removed from the base {COLD_OUTPUT}')
    report.say(f'unchanged symbols: {counts}; added late symbols: {late_added}; failures: {report.failures}')
    return report


def reserve_lines(layout: Layout) -> list[str]:
    lines = []
    have = all(f'__late_{k}_{p}' in layout.plain for k in RESERVES for p in ('start', 'end', 'limit'))
    if have:
        for kind in RESERVES:
            start, end, limit = (layout.plain[f'__late_{kind}_{p}'] for p in ('start', 'end', 'limit'))
            # late_reserve.ld keeps one byte of each reserve so the filler stays PROGBITS: end < limit.
            lines.append(f'reserve {kind}: late code uses {end - start} B from 0x{start:08x}; {limit - end - 1} B left '
                         f'before 0x{limit:08x}')
        lines.append('reserve bss: unbounded (after .bss)')
    else:
        lines.append('no late_reserve.ld symbols: page padding left at the end of each segment')
    names = ('code', 'rodata', 'data')
    for index, (vaddr, _filesz, memsz) in enumerate(layout.segments):
        end = vaddr + memsz
        padding = -end % PAGE
        lines.append(f'segment {names[index] if index < 3 else index}: 0x{vaddr:08x}..0x{end:08x}, '
                     f'page padding {padding} B')
    return lines


def composer_tail_check(map_path: Path, report: Report, sections: list[str]) -> None:
    """FAIL lines for a composer tail that is not empty in this link (see the module text)."""
    if not sections:
        report.fail('composer tail: late-order.json has no composer_tail to check')
        return
    lines = Path(map_path).read_text(encoding='utf-8', errors='replace').splitlines()
    for name in sections:
        shown = sum(line.strip() == f'*({name})' for line in lines)
        if shown != 1:
            report.fail(f'composer tail: the map shows the pattern *({name}) {shown} times, not once: not a link '
                        f'of the late_reserve.ld of this tree ({Path(map_path).name})')
    rows = [row for row in map_inputs(map_path) if row[4] in sections]
    for output, address, size, owner, section, _ in rows:
        report.fail(f'composer tail: {owner}({section}) links {size} B at 0x{address:08x} in {output}; only a '
                    f'composer build (build.sh m0b) may link anything there')
    if not rows:
        report.say(f'composer tail: empty ({len(sections)} patterns, no input section of those names in '
                   f'{Path(map_path).name})')


COLD_OUTPUT = '.text.cold'
COLD_PREFIXES = ('.text.cold.', '.rodata.cold.')


def is_cold_input(section: str) -> bool:
    """A cold-tagged input section: .text.cold.<unit> or .rodata.cold.<unit> (coldform-canonical). The bare names
    .text.cold and .rodata.cold are GCC's -ffunction-sections / -fdata-sections names for a function or constant
    called cold, not cold tags."""
    return section.startswith(COLD_PREFIXES)


@dataclass(frozen=True)
class ColdWindow:
    """The candidate's populated or empty .text.cold, proven by cold_text_check: the map's output section is exactly
    [__cold_text_start, __cold_text_limit), and inputs are the map-validated cold input sections inside it."""
    start: int
    limit: int
    inputs: tuple[tuple[int, int], ...]  # (address, size) of each cold input section with bytes

    def holds(self, addr: int, size: int) -> bool:
        """A symbol definition lying wholly inside one cold input section."""
        return size > 0 and any(lo <= addr and addr + size <= lo + n for lo, n in self.inputs)

    def admits(self, section: 'Section') -> bool:
        return (section.name, section.addr, section.end) == (COLD_OUTPUT, self.start, self.limit)


def bound_map(objects) -> tuple[list, dict, list, str]:
    """(rows, outputs, pieces, name) of a link's map, read once and proven to be this link's. ValueError unless:
    the RECEIPT beside the ELF holds this ELF's sha256 and the sha256 of the map bytes read here (which are also the
    bytes read_objects hashed); the map has its OUTPUT(...) line; its inputs, fill and statements tile every allocated
    ELF section exactly (map_tiling); and it has no allocated output the ELF lacks. A stale map, another link's map or
    a truncated copy can therefore never stand in for the candidate's."""
    elf, map_path = objects.elf_path, objects.map_path
    blob = map_path.read_bytes()
    digest = hashlib.sha256(blob).hexdigest()
    if digest != objects.map_hash:
        raise ValueError(f'cold text: {map_path} changed after it was read for OBJECT ownership')
    try:
        link_receipt(objects, 'cold text')
    except FileNotFoundError:
        raise ValueError(f'cold text: no {RECEIPT} beside {elf}: the map cannot be bound to this link (use the '
                         f'original build directory, where the build writes the receipt)') from None
    text = blob.decode('utf-8', errors='replace')
    if sum(line.startswith('OUTPUT(') for line in text.splitlines()) != 1:
        raise ValueError(f'cold text: {map_path} has no single OUTPUT(...) line: not a complete GNU ld map')
    errors, _summary = map_tiling(map_path, objects.sections, text)
    if errors:
        raise ValueError(f'cold text: {map_path} does not account for the ELF\'s sections ({len(errors)} errors, '
                         f'first: {errors[0]})')
    rows, outputs, pieces = map_full(map_path, set(objects.sections), text)
    extra = sorted(name for name, (address, size, _lma) in outputs.items()
                   if address and size and name not in objects.sections)
    if extra:
        raise ValueError(f'cold text: {map_path} has allocated outputs the ELF lacks: {", ".join(extra)}')
    return rows, outputs, pieces, map_path.name


def cold_text_check(rows: list, outputs: dict, pieces: list, map_name: str, report: Report,
                    markers: dict[str, int] | None = None, cold_bytes: bytes | None = None,
                    who: str = '') -> 'ColdWindow | None':
    """FAIL lines for a cold input section linked outside the .text.cold output section, or for anything else in it
    (see the module text). Every byte of .text.cold comes from a cold input or is zero alignment fill: a linker data
    statement (LONG, BYTE...), linker stubs or nonzero fill fail (cold_bytes: the ELF's .text.cold contents; None for a
    NOBITS section, whose fill is zero). With markers (the link's unsized symbols), the output section must be exactly
    [__cold_text_start, __cold_text_limit). Returns the proven ColdWindow, or None (no section, or any failure).
    who prefixes each line ('base ' for a base link's window)."""
    tag = f'{who}cold text'
    cold = [row for row in rows if is_cold_input(row[4])]
    extent = outputs.get(COLD_OUTPUT)
    if extent is None:
        for output, address, size, owner, section, _ in cold:
            report.fail(f'{tag}: {owner}({section}) links {size} B at 0x{address:08x} in {output}, and the map '
                        f'has no {COLD_OUTPUT} output section for it ({map_name})')
        if not cold:
            report.say(f'{tag}: no {COLD_OUTPUT} output section and no cold input section in {map_name}')
        return None
    start, end = extent[0], extent[0] + extent[1]
    inside, before = 0, report.failures
    for output, address, size, owner, section, _ in cold:
        if output == COLD_OUTPUT and start <= address and address + size <= end:
            inside += size
            continue
        report.fail(f'{tag}: {owner}({section}) links {size} B at 0x{address:08x} in {output}, outside '
                    f'{COLD_OUTPUT} (0x{start:08x}..0x{end:08x}): an earlier pattern in late_reserve.ld captured '
                    f'it (a whole-object capture of {Path(owner).name}?)')
    for output, address, size, owner, section, _ in rows:
        if output == COLD_OUTPUT and size and not is_cold_input(section):
            report.fail(f'{tag}: {owner}({section}) is not a cold input section and links {size} B at '
                        f'0x{address:08x} in {COLD_OUTPUT}')
    fill = 0
    for output, address, size, kind, text in pieces:
        if output != COLD_OUTPUT or not size:
            continue
        if kind != 'fill':
            report.fail(f'{tag}: {size} B at 0x{address:08x} in {COLD_OUTPUT} come from no input section '
                        f'({kind} {text.strip()}): only cold inputs and zero alignment fill may fill it')
            continue
        chunk = b'' if cold_bytes is None else cold_bytes[address - start:address - start + size]
        if chunk.strip(b'\0'):
            report.fail(f'{tag}: {size} B of fill at 0x{address:08x} in {COLD_OUTPUT} are not zero')
            continue
        fill += size
    if markers is not None:
        window = (markers.get('__cold_text_start'), markers.get('__cold_text_limit'))
        if window != (start, end):
            shown = tuple(None if v is None else hex(v) for v in window)
            report.fail(f'{tag}: {COLD_OUTPUT} 0x{start:08x}..0x{end:08x} in {map_name} is not the marker window '
                        f'[__cold_text_start, __cold_text_limit) {shown}')
    if report.failures != before:
        return None
    report.say(f'{tag}: {len(cold)} cold input sections ({inside} B), all inside {COLD_OUTPUT} '
               f'0x{start:08x}..0x{end:08x} ({extent[1]} B, {-(-extent[1] // PAGE)} pages; {fill} B zero fill) in '
               f'{map_name}')
    return ColdWindow(start, end, tuple((row[1], row[2]) for row in cold if row[2]))


def cold_layout_check(layout: Layout, report: Report, who: str = '') -> 'ColdWindow | None':
    """The cold check for a layout from load(), run by compare() for every caller (the CLI, check_cold_runs and
    the verifiers): the candidate always, a base with a populated .text.cold too (who 'base '). A map that
    can't be bound or parsed is a tool error: exit 2, never a pass."""
    try:
        return cold_text_check(*bound_map(layout.objects), report, layout.plain, layout.objects.cold_text, who)
    except (OSError, ValueError) as error:
        print(f'LAYOUT TOOL ERROR: {who}{error}', file=sys.stderr)
        raise SystemExit(2) from None


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('base', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('--full', action='store_true', help='also list every unchanged symbol')
    parser.add_argument('--match-counter-locals', action='store_true',
                        help='qualify compiler-counter locals by storage and bytes')
    parser.add_argument('--allow', action='append', default=[], metavar='NAME',
                        help='accept ordinary symbol changes; pre-existing OBJECTs still need qualified waivers')
    parser.add_argument('--expect-shift', action='store_true',
                        help='a deliberate one-time move: summarise rodata/data/bss moves instead of failing')
    parser.add_argument('--nm')
    parser.add_argument('--readelf')
    parser.add_argument('--base-map', type=Path, help='base link map (otherwise discover beside the ELF)')
    parser.add_argument('--map', type=Path, help='candidate link map (otherwise discover beside the ELF)')
    parser.add_argument('--late-order', type=Path, help='explicit path to the candidate build\'s late-order.json')
    parser.add_argument('--object-waivers', type=Path, help='JSON with explicit object/section/symbol waivers')
    parser.add_argument('--game', help='game entry to select in the OBJECT waiver manifest')
    parser.add_argument('--allow-inventory', action='store_true',
                        help='acknowledge an audited inventory count change; never waive placement or identity')
    parser.add_argument('--composer-tail-empty', action='store_true',
                        help='also fail unless the late inputs of the composer test build link nothing in the candidate')
    args = parser.parse_args(argv)
    nm, readelf = tool('nm', args.nm), tool('readelf', args.readelf)
    try:
        base, cand = load(args.base, nm, readelf, args.base_map), load(args.candidate, nm, readelf, args.map)
        # One receipt identity per link from here on: the registry chosen next and every later proof use it. A layout
        # without a link Inventory (in-memory objects) has no receipt to pin and reads none.
        for layout in (base, cand):
            if isinstance(layout.objects, Inventory):
                pin_receipt(layout.objects)
        registry = candidate_registry(cand, args.late_order)
        waivers = waiver_file(args.object_waivers, args.game, args.base, args.candidate) if args.object_waivers else ()
        report = compare(base, cand, frozenset(args.allow), args.expect_shift, args.full, waivers,
                         args.allow_inventory, match_counter_locals=args.match_counter_locals, registry=registry)
        if args.composer_tail_empty:
            summary, before = report.lines.pop(), report.failures
            composer_tail_check(discover_map(args.candidate, args.map), report, late_order.composer_tail_sections(registry))
            report.lines.append(summary.replace(f'failures: {before}', f'failures: {report.failures}'))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        print(f'LAYOUT TOOL ERROR: {error}')
        return 2
    for line in report.lines[:-1]:
        print(line)
    for line in reserve_lines(cand):
        print(line)
    print(report.lines[-1])
    return int(report.failures != 0)


if __name__ == '__main__':
    sys.exit(main())
