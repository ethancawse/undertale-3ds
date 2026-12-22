#!/usr/bin/env python3
"""Assemble a candidate source ZIP in scratch, then inspect its actual members.

Run from any directory: py -3 tools/release/check_release.py --export-tree
For built artifacts only: py -3 tools/release/check_release.py --binary build.elf
Repeat --binary for each uncompressed ELF/3DSX. Rejects the debug crash trigger;
this separate check does not assemble or scan a source export.
For a prebuilt release: --release-source --generated ARM=BUILD --verified-game-data STORE=DATA.WIN ... checks
the assembled source archive against both hash-checked store copies, and
--romfs ARM=DIR ... checks each arm's RomFS against its pins (both in release_source.py, which documents them).
Exit 0: no configured content hits (NOT legal/build clearance); 1: content hits;
2: invalid manifest, unsafe input/output, or unreadable archive. Nothing is published.
Requires Python 3.10+. Only its standard library and local Git are used.
Run from a Git checkout, not an exported source ZIP.
Exported build.sh requires Python 3.11+ and fails before building when missing;
CTRPORT_PYTHON selects the build's Python interpreter through a login-shell PATH reset.
"""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path, PurePosixPath
import re
import stat
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
import import_closure
import generate_notices
import release_contract
from check_kit_hygiene import private_findings
from release_contract import GIT_TIMEOUT_SECONDS
MAX_MEMBER = 16 * 1024 * 1024
MAX_TOTAL = 128 * 1024 * 1024
LARGE_BINARY = 64 * 1024
LARGE_TEXT = 2 * 1024 * 1024
# Identifiers, not game titles: titles alone are not content provenance evidence.
NAME_RE = re.compile(r'\b(?:gml_(?:Script|Object|Room|GlobalScript)_[A-Za-z0-9_]+|'
                     r'(?:obj|spr|snd|mus|room|scr|shd|sh)_[A-Za-z0-9_]+|textdata_(?:en|ja))\b', re.I)
# C's translation phases, as far as its string literals need them: backslash-newline splices go first, then each
# comment becomes one space, then adjacent string literals join. Python's adjacent literals join the same way.
LINE_SPLICE_RE = re.compile(r'\\\r?\n')
LITERAL_OR_COMMENT_RE = re.compile(r'"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'|/\*.*?\*/|//[^\n]*', re.S)
ADJACENT_LITERALS_RE = re.compile(r'"\s*"|\'\s*\'')


def join_literals(text):
    """The text with its string literals as a compiler joins them, or None when that changes nothing."""
    spliced = LINE_SPLICE_RE.sub('', text)
    uncommented = LITERAL_OR_COMMENT_RE.sub(lambda m: ' ' if m.group().startswith('/') else m.group(), spliced)
    joined = ADJACENT_LITERALS_RE.sub('', uncommented)
    return None if joined == text else joined


BAD_EXT = {'.win', '.ogg', '.mp3', '.mp4', '.aac', '.ttf', '.otf', '.cia',
           '.3dsx', '.elf', '.a', '.o', '.dll', '.exe', '.bcstm', '.qoi', '.dsp'}
BAD_BASE = {'credits.txt', 'dspfirm.cdc', 'file0', 'file9', 'undertale.ini'}
BAD_PARTS = {'build', 'cache', 'cache_exact', 'saves', 'romfs', '__pycache__', '.git'}
IDENTIFIER_POLICY = 'tools/release/identifier-allowlist.json'
UT_MANIFEST = 'tools/release/manifest-ut.txt'
# The build tools under tools/analysis that name the sprites they read from the player's data.
ART_PACKERS = ('tools/analysis/crispart_pack.py', 'tools/analysis/uisharp_derive.py', 'tools/analysis/uisharp_dr.py')
PREBUILT_RECEIPT = 'tools/release/prebuilt-policy-receipt.json'
DATA_VERSIONS = 'platform/3ds/data_versions.inc'
IDENTIFIER_CLASSES = {
    'aot-selection': {'flagged-game-names'},
    'dialogue-objects': {'flagged-game-names'},
    'data-versions': {'known-data-sha256'},
    'music-versions': {'flagged-game-names', 'known-data-sha256'},
    'engine-lookups': {'flagged-game-names'},
    'engine-symbols': {'flagged-game-names'},
    'synthetic-fixture': {'flagged-game-names'},
    'gating-hashes': {'known-data-sha256'},
    'roomplan-record': {'flagged-game-names', 'known-data-sha256'},
    'roomplan-tool': {'flagged-game-names'},
}
REVIEWED_CLASSES = {'engine-lookups', 'engine-symbols', 'synthetic-fixture',
                    'gating-hashes', 'roomplan-record', 'roomplan-tool'}
FALSE_POSITIVE_CLASSES = {'engine-symbols', 'synthetic-fixture'}
ROOMPLAN_RECORD_RE = re.compile(r'tools/roomplan/records/(?:(?:sounds/)?undertale-(?:steam|gog)-1\.08|'
                               r'deltarune-steam-0\.0\.253-chapter[1-5])\.json|'
                               r'tools/roomplan/phases/deltarune-steam-0\.0\.253-chapter5\.json|'
                               r'tools/roomplan/tracks/deltarune\.json|'
                               r'tools/roomplan/sharebuf/deltarune\.json')
SFX_TOOL = 'tools/roomplan/build_sfxplan.py'
ASSET_RULES = {'media-or-output-signature', 'large-binary'}
PRESS_SOURCE = 'platform/3ds/source/ctr_pixfix_press.c'
# The project's old working name stays out of the public tree. Only the old SD folder
# ("3ds/" + it) and settings file (it + ".ini"), which z_sdmigrate.c and z_gamedir.c move players' files from, may
# carry it. Spelt in two parts so that this scanner and its tests are exported without a hit.
WORKING_NAME_RE = re.compile('(?<!3ds/)' + 'delta' + 'tale' + r'(?!\.ini\b)', re.I)


def evidence_sha256(finding):
    """The original asset policy binds an approval to an exact finding by this digest."""
    evidence = {key: finding[key] for key in ('rule', 'evidence')}
    return hashlib.sha256(json.dumps(evidence, sort_keys=True,
                                    separators=(',', ':')).encode('utf-8')).hexdigest()


def valid_sha256(value):
    return isinstance(value, str) and re.fullmatch('[0-9a-f]{64}', value) is not None


# An exported policy's entries (export_identifier_policy) carry no justification: that text is not exported.
EXPORTED_ENTRY_KEYS = {'member', 'class', 'names'}
IDENTIFIER_ENTRY_KEYS = EXPORTED_ENTRY_KEYS | {'justification'}


def item_order(item):
    """inspect_member's order for flagged names; entries list their names in it."""
    return item.casefold(), item


def finding_items(finding):
    """What an identifier approval names: a finding's flagged names, or its one known data digest."""
    return finding['evidence']['names'] if finding['rule'] == 'flagged-game-names' else [finding['evidence']]


def approvable(item, kind):
    rules = IDENTIFIER_CLASSES[kind]
    return isinstance(item, str) and (('flagged-game-names' in rules and NAME_RE.fullmatch(item) is not None)
                                      or ('known-data-sha256' in rules and valid_sha256(item)))


def read_identifier_policy(path):
    """D2: each entry approves exact names in one file, never a directory or a file's every name."""
    return parse_identifier_policy(path.read_bytes())


def parse_identifier_policy(data):
    """The source policy justifies every entry; an exported copy justifies none."""
    policy = json.loads(data.decode('utf-8'))
    if policy.get('schema') != 2 or policy.get('decision') != 'names only':
        raise ValueError('identifier policy is not a names-only one')
    entries = policy.get('entries', [])
    if len({frozenset(entry) for entry in entries}) > 1:
        raise ValueError('identifier policy entries must all carry a justification, or (exported) none')
    seen = set()
    for entry in entries:
        member, kind, names = entry.get('member'), entry.get('class'), entry.get('names')
        if (set(entry) not in (IDENTIFIER_ENTRY_KEYS, EXPORTED_ENTRY_KEYS) or not isinstance(member, str)
                or not safe_name(member) or member.casefold() in seen or member == IDENTIFIER_POLICY
                or kind not in IDENTIFIER_CLASSES or ('justification' in entry and (
                    not isinstance(entry['justification'], str) or not entry['justification'].strip()))):
            raise ValueError('invalid identifier policy entry: %r' % (member,))
        if (not isinstance(names, list) or not names or not all(approvable(n, kind) for n in names)
                or names != sorted(set(names), key=item_order)):
            raise ValueError('identifier policy names must be sorted, unique identifiers or data digests of '
                             'the entry class: ' + member)
        if not export_path_allowed(member) or (member not in ART_PACKERS and any(
                p in PurePosixPath(member).parts for p in ('bench', 'analysis'))):
            raise ValueError('private table in identifier policy: ' + member)
        seen.add(member.casefold())
        if kind == 'roomplan-record' and not ROOMPLAN_RECORD_RE.fullmatch(member):
            raise ValueError('not an approved roomplan record: ' + member)
        if kind == 'roomplan-tool' and member not in (
                'tools/roomplan/records.py', 'tools/roomplan/build_plan.py', 'tools/roomplan/dwinfo.py',
                'tools/roomplan/closure.py',
                'tools/roomplan/build_phases.py', 'tools/roomplan/build_tracks.py', 'tools/roomplan/build_flowcode.py',
                'tools/roomplan/codeclose.py', SFX_TOOL):
            raise ValueError('not a roomplan build tool: ' + member)
    return policy


def class_items(findings, kind):
    """The items (flagged names, known data digests) in one member's findings that an entry of this class approves."""
    return {item for f in findings if f['rule'] in IDENTIFIER_CLASSES[kind] for item in finding_items(f)}


def shipped_entries(policy, findings):
    """Each entry whose member ships ({member: its findings}), as an export carries it: exactly the allowed items
    that member emits. An entry whose member emits none of its names is left out."""
    shipped = {}
    for entry in policy['entries']:
        if entry['member'] in findings:
            names = set(entry['names']) & class_items(findings[entry['member']], entry['class'])
            if names:
                shipped[entry['member']] = {'member': entry['member'], 'class': entry['class'],
                                            'names': sorted(names, key=item_order)}
    return shipped


def export_identifier_policy(files, hashes):
    """The policy as an export carries it: shipped_entries over the exported bytes, so it names nothing the export
    does not itself carry, and no file that it does not ship."""
    policy = parse_identifier_policy(files[IDENTIFIER_POLICY])
    findings = {e['member']: inspect_member(e['member'], files[e['member']], hashes)
                for e in policy['entries'] if e['member'] in files}
    entries = list(shipped_entries(policy, findings).values())
    return (json.dumps(dict(policy, entries=entries), indent=2, ensure_ascii=False) + '\n').encode('utf-8')


def carried_policy_matches(data, policy, expected):
    """The archived policy is the source policy with exactly the expected entries, none missing or added."""
    try:
        carried = json.loads(data.decode('utf-8'))
        return dict(carried, entries=None) == dict(policy, entries=None) and carried['entries'] == expected, carried
    except (ValueError, KeyError, TypeError, AttributeError):
        return False, None


def apply_identifier_policy(hits, members, policy, read_bytes, exported=None):
    """Keep raw findings; approve a finding only when its file's entry names every item in it.

    A names-only table class needs its header whether or not it has findings. The policy file itself must be exactly
    export_identifier_policy over the members it was exported with (`exported`; by default every member: the release
    source archive adds its publisher members afterwards); then its own names are allowed as theirs. A finding with
    names that are not allowed stays a hit listing only those."""
    present = {m['path'] for m in members}
    entries = {e['member']: e for e in policy['entries']}
    findings = {member: [] for member in present}
    for finding in hits:
        findings[finding['member']].append(finding)
    remaining, approved, problems = [], [], []
    listed = set()
    if IDENTIFIER_POLICY in present:
        scope = present if exported is None else present & set(exported)
        expected = shipped_entries(policy, {member: findings[member] for member in scope})
        exact, carried = carried_policy_matches(read_bytes(IDENTIFIER_POLICY), policy, list(expected.values()))
        if exact:
            listed = {name for entry in carried['entries'] for name in entry['names']}
        else:
            problems.append({'member': IDENTIFIER_POLICY, 'rule': 'identifier-policy-mismatch',
                             'evidence': 'the exported policy must list, for each shipped member, exactly the '
                                         'approved names and digests that member carries (export_identifier_policy)'})
    for entry in policy['entries']:
        if (entry['member'] in present and entry['class'] not in REVIEWED_CLASSES
                and 'names only' not in read_bytes(entry['member']).decode('utf-8', errors='replace')[:2048]):
            problems.append({'member': entry['member'], 'rule': 'identifier-table-header',
                             'evidence': "a names-only table needs 'names only' in its first 2,048 characters"})
    for finding in hits:
        member, rule = finding['member'], finding['rule']
        entry = entries.get(member)
        if member == IDENTIFIER_POLICY and rule in ('flagged-game-names', 'known-data-sha256'):
            kind, allowed = 'identifier-policy', listed
        elif entry and rule in IDENTIFIER_CLASSES[entry['class']]:
            kind, allowed = entry['class'], set(entry['names'])
        else:
            remaining.append(finding)
            continue
        new = [item for item in finding_items(finding) if item not in allowed]
        if not new:
            approved.append(dict(finding, identifier_class=kind))
        elif rule == 'flagged-game-names':
            remaining.append(dict(finding, evidence={'count': len(new), 'names': new}))
        else:
            remaining.append(finding)
    return remaining + problems, approved


def read_asset_policy(path):
    """Original port media has its own exact-byte provenance decision, not D2."""
    policy = json.loads(path.read_text(encoding='utf-8'))
    if policy.get('schema') != 1 or policy.get('decision') != 'Original port assets':
        raise ValueError('asset policy needs the approved original-port-asset decision')
    if (policy.get('generator') != 'platform/3ds/assets/make_art.py'
            or not valid_sha256(policy.get('generator_sha256'))
            or hashlib.sha256(safe_local(policy['generator']).read_bytes()).hexdigest()
            != policy['generator_sha256']):
        raise ValueError('original asset generator revision needs review')
    seen = set()
    for entry in policy.get('entries', []):
        member = entry['member']
        if (not (member == PRESS_SOURCE or re.fullmatch(
                r'platform/3ds/assets/(?:(?:banner|icon)-(?:undertale|deltarune)-'
                r'(?:n3ds|o3ds)\.png|banner\.wav)', member))
                or member in seen or not valid_sha256(entry['sha256'])
                or not isinstance(entry.get('bytes'), int) or entry['bytes'] <= 0
                or not entry.get('justification', '').strip()
                or not entry.get('evidence_sha256')
                or not all(valid_sha256(h) for h in entry['evidence_sha256'])):
            raise ValueError('invalid original asset entry: ' + repr(entry))
        seen.add(member)
        if member == PRESS_SOURCE:
            # Original art embedded in source has provenance, but this policy
            # still cannot clear its identifier or any other content finding.
            if not valid_sha256(entry.get('glyph_rows_sha256')):
                raise ValueError('PRESS source needs its exact glyph rows')
            source = safe_local(member).read_bytes()
            if (hashlib.sha256(source).hexdigest(), len(source)) != (entry['sha256'], entry['bytes']):
                raise ValueError('PRESS source revision needs original-art review')
    return policy


def apply_asset_policy(hits, members, policy):
    revisions = {m['path']: m for m in members}
    entries = {e['member']: e for e in policy['entries']}
    approved, remaining = [], []
    for finding in hits:
        entry = entries.get(finding['member'])
        member = revisions[finding['member']]
        if (entry and finding['rule'] in ASSET_RULES
                and (member['sha256'], member['bytes']) == (entry['sha256'], entry['bytes'])
                and evidence_sha256(finding) in entry['evidence_sha256']):
            approved.append(dict(finding, provenance=entry['justification']))
        else:
            remaining.append(finding)
    return remaining, approved


def git_bytes(*args, root=None):
    command = ['git', *args]
    try:
        return subprocess.check_output(command, cwd=ROOT if root is None else root, timeout=GIT_TIMEOUT_SECONDS,
                                       stdin=subprocess.DEVNULL)
    except subprocess.TimeoutExpired as exc:
        raise ValueError(f"'{' '.join(command)}' timed out after {GIT_TIMEOUT_SECONDS} s. "
                         "Retry when Git and the checkout drive are responsive.") from exc


def git(*args, root=None):
    return git_bytes(*args, root=root).decode('utf-8')


def safe_name(name):
    p = PurePosixPath(name)
    return (bool(name) and not p.is_absolute() and p.as_posix() == name
            and all(x not in ('', '.', '..') for x in name.split('/'))
            and not any(c in name for c in '\\:*?[]\x00\r\n'))


def safe_local(name):
    if not safe_name(name):
        raise ValueError('unsafe/nonliteral path: ' + repr(name))
    path = ROOT / name
    for node in (path, *path.parents):
        if node == ROOT:
            break
        if node.is_symlink() or (hasattr(node, 'is_junction') and node.is_junction()):
            raise ValueError('symlink/junction input: ' + name)
    if not path.is_file() or not path.resolve().is_relative_to(ROOT):
        raise ValueError('missing/nonregular/outside input: ' + name)
    return path


def export_path_allowed(name):
    # Never export upstream CI that can retrieve commercial game archives, or
    # non-3DS backends with unresolved licences (B3/S10). This also covers new
    # workflows added upstream after the current exact allow-list was written.
    # The repository's own issue forms are the one thing .github may hold.
    parts = PurePosixPath(name.lower()).parts
    forms = re.fullmatch(r'\.github/ISSUE_TEMPLATE/\w+\.(?:md|yml)', name)
    return (forms or '.github' not in parts) and 'ps3gl' not in parts


# DELTARUNE stays private. The UNDERTALE export refuses a member whose path, or #map source, names
# DELTARUNE (a DELTARUNE-only data file names its game: manifest-dr.txt's own lines), and a member only DELTARUNE's
# build reads (cmake_inputs.foreign: CMake names it, or one of its inputs includes it, for DELTARUNE alone).
DELTARUNE_PATH_RE = re.compile('delta' + 'rune', re.IGNORECASE)
# Its battle panel sprites, which a tool names only to build its art.
DELTARUNE_SPRITE_RE = re.compile(rb'\bspr_(?:bt[a-z]|bname|head(?:kris|susie|ralsei|noelle))')


MAP_DIRECTIVE = '#map '
# A file that is a placeholder for the text to publish says so in this marker; the report names it.
PLACEHOLDER_MARK = 'placeholder: replace before publishing'
MD_LINK_RE = re.compile(r'\]\(\s*<?([^)\s>]+)>?(?:\s+"[^"]*")?\s*\)')


def export_manifest(data):
    """The manifest as an export carries it: the members and the #map lines, without our notes on them."""
    lines = [line for line in data.decode('utf-8').splitlines()
             if line.strip() and (not line.lstrip().startswith('#') or line.startswith(MAP_DIRECTIVE))]
    return ('\n'.join(lines) + '\n').encode()


def read_manifest_sources(path):
    """The manifest's "#map <member> <- <tracked source>" lines: export members whose bytes come from another file
    (the public README from its template). Other manifest readers skip them as comments."""
    sources = {}
    for line in path.read_text(encoding='utf-8').splitlines():
        line = line.strip()
        if not line.startswith(MAP_DIRECTIVE):
            continue
        member, arrow, source = line[len(MAP_DIRECTIVE):].partition(' <- ')
        member, source = member.strip(), source.strip()
        if not arrow or not member or not source or member in sources:
            raise ValueError('bad or repeated manifest map line: ' + line)
        sources[member] = source
    return sources


def read_manifest(path):
    names = [line.strip() for line in path.read_text(encoding='utf-8').splitlines()
             if line.strip() and not line.lstrip().startswith('#')]
    if not names or len({n.casefold() for n in names}) != len(names):
        raise ValueError('manifest is empty or has duplicate/case-colliding paths')
    tracked = {}
    for entry in git('ls-files', '--stage', '-z').split('\0'):
        if entry:
            meta, name = entry.split('\t', 1)
            mode, _, stage = meta.split()
            if stage != '0':
                raise ValueError('unmerged index')
            tracked[name] = mode
    sources = read_manifest_sources(path)
    for member in sources:
        if member not in names:
            raise ValueError('manifest map names a member the manifest lacks: ' + member)
    for name in names:
        source = sources.get(name, name)
        if not export_path_allowed(name) or not export_path_allowed(source):
            raise ValueError('excluded CI/backend in export manifest: ' + name)
        if tracked.get(source) not in ('100644', '100755'):
            raise ValueError('manifest input must be tracked regular file: ' + source)
        safe_local(source)
        # The member's mode is its source's: the archive is built from the source's bytes.
        tracked[name] = tracked[source]
    return names, tracked, sources


def dangling_links(name, data, members):
    """Relative links in an exported Markdown file that point at no exported file."""
    if not name.lower().endswith('.md'):
        return []
    base = PurePosixPath(name).parent
    out = []
    for target in MD_LINK_RE.findall(data.decode('utf-8', errors='replace')):
        target = target.split('#', 1)[0].split('?', 1)[0]
        if not target or re.match(r'[A-Za-z][A-Za-z0-9+.-]*:', target) or target.startswith('/'):
            continue
        parts = []
        for part in (base / target).parts:
            if part == '..':
                if not parts:
                    parts = None
                    break
                parts.pop()
            elif part not in ('.', ''):
                parts.append(part)
        resolved = '/'.join(parts) if parts else None
        if resolved is None or not (resolved in members or any(m.startswith(resolved + '/') for m in members)):
            out.append({'member': name, 'rule': 'dangling-link', 'evidence': target})
    return out


def data_hashes(source=None):
    if source is None:
        source = safe_local(DATA_VERSIONS).read_text(encoding='utf-8')
    hashes = re.findall(r'DATA_VERSION\([^\n]*"([0-9a-fA-F]{64})"\)', source)
    if not hashes or len(set(hashes)) != len(hashes):
        raise ValueError('missing/duplicate data-version hashes')
    return [h.lower() for h in hashes]


def inspect_member(name, data, hashes):
    hits = []
    def hit(rule, evidence):
        hits.append({'member': name, 'rule': rule, 'evidence': evidence})
    lower_name = name.lower()
    p = PurePosixPath(lower_name)
    if p.suffix in BAD_EXT or p.name in BAD_BASE or set(p.parts) & BAD_PARTS:
        hit('forbidden-path', name)
    if re.search(r'(?:^|/)aot_(?:gen_[^/]*|table)\.c$', lower_name):
        hit('generated-aot', name)
    if re.search(r'\.(?:zip|gz|bz2|xz|7z|tar)$', lower_name) or data.startswith(
            (b'PK\x03\x04', b'\x1f\x8b', b'BZh', b'\xfd7zXZ\0', b'7z\xbc\xaf\x27\x1c')) or data[257:262] == b'ustar':
        hit('nested-container', 'opaque archive is forbidden; expand and allow-list its sources')
    # Actual GameMaker chunk containers, at any offset, including renamed payloads.
    for m in re.finditer(b'FORM', data):
        i = m.start()
        if data[i+8:i+12] in (b'GEN8', b'AUDO', b'OPTN'):
            hit('game-container', 'FORM/chunk signature at byte %d' % i)
    for signature, label in ((b'OggS\x00', 'Ogg stream'), (bytes.fromhex('664c6143'), 'FLAC stream'),
                             (b'\x89PNG\r\n\x1a\n', 'PNG image'),
                             (b'\x7fELF', 'ELF output'),
                             (b'3DSX\x20\x00', '3DSX output'), (b'3DSX\x2c\x00', '3DSX output')):
        offset = data.find(signature)
        if offset >= 0:
            hit('media-or-output-signature', '%s at byte %d' % (label, offset))
    for m in re.finditer(b'RIFF', data):
        if data[m.start()+8:m.start()+12] == b'WAVE':
            hit('media-or-output-signature', 'WAV stream at byte %d' % m.start())
    # Validate an SFNT directory header so words such as BOTTOM are not font hits.
    for m in re.finditer(b'OTTO|\x00\x01\x00\x00', data):
        i = m.start()
        if i + 12 > len(data):
            continue
        n, search, selector, shift = [int.from_bytes(data[i+j:i+j+2], 'big') for j in (4, 6, 8, 10)]
        if 0 < n <= 256 and i + 12 + 16*n <= len(data):
            power = 1 << (n.bit_length() - 1)
            if (search, selector, shift) == (16*power, power.bit_length()-1, 16*(n-power)):
                hit('media-or-output-signature', 'SFNT font at byte %d' % i)
    # Every encoding the export admits (export_scrub.text_encodings: UTF-8, and UTF-16 or UTF-32 of either byte
    # order, with or without a BOM) is decoded whole. ASCII in a wide encoding always has NUL bytes; with them dropped
    # it also reads at any alignment, a supplement only, since a dropped NUL can join a name to the byte before it.
    texts = [data.decode('utf-8', errors='replace')]
    if b'\0' in data:
        texts.extend(data.decode(enc, errors='ignore') for enc in ('utf-16-le', 'utf-16-be', 'utf-32-le', 'utf-32-be'))
        texts.append(data.replace(b'\0', b'').decode('ascii', errors='replace'))
    texts.extend([joined for joined in map(join_literals, texts) if joined is not None])
    text = '\n'.join(texts)
    for h in hashes:
        if bytes.fromhex(h) in data or h in text.lower():
            hit('known-data-sha256', h)
    digest = hashlib.sha256(data).hexdigest()
    if digest in hashes:
        hit('known-data-file', digest)
    names = sorted(set(NAME_RE.findall(text) + NAME_RE.findall(name)), key=lambda s: (s.casefold(), s))
    if names:
        hit('flagged-game-names', {'count': len(names), 'names': names})
    if WORKING_NAME_RE.search(text) or WORKING_NAME_RE.search(name):
        lines = [i for i, line in enumerate(texts[0].splitlines(), 1) if WORKING_NAME_RE.search(line)]
        hit('internal-name', {'count': len(WORKING_NAME_RE.findall(text)), 'lines': lines[:20]})
    binary = b'\0' in data or '\ufffd' in texts[0]
    if binary and len(data) >= LARGE_BINARY:
        hit('large-binary', '%d bytes >= %d bytes' % (len(data), LARGE_BINARY))
    if len(data) >= LARGE_TEXT:
        hit('large-file', '%d bytes >= %d bytes' % (len(data), LARGE_TEXT))
    # Catch embedded C byte arrays and long base64 strings without storing game output.
    if re.search(r'(?:0x[0-9a-fA-F]{2}\s*,\s*){4096}', text):
        hit('embedded-blob', 'at least 4096 consecutive hex byte literals')
    if re.search(r'[A-Za-z0-9+/]{8192,}={0,2}', text):
        hit('embedded-blob', 'at least 8192 consecutive base64 characters')
    return hits


# The public history audit found only synthetic fixtures. Bind each exception to
# the export path, reviewed blob bytes, and exact token hit. Workspace tokens can
# match a drive and directory prefix, so a token hash alone is insufficient.
_IGNORE_LINE = '59a0facf5498d52eff813d3873eaa2bbc9125c9c3b2fd52e4d1656aaba80e6b2'
_IGNORE_FILES = {'.gitignore', 'tools/release/templates/.gitignore'}
SOURCE_PATH_TESTS = {
    'tools/buildcache/test_compile_cache.py': (
        {'5d42badd5486ca65977cbb8dcb210aaf9580ac6fc3fbaa0c411b659193187039',
         '628a1ec692dfe30bfbbebf17f9d4b786c9fa0591244db80657981a6fb3b9b477'},
        {'87a14444ea535393d10f812191b39b1463f482d5132caa59a7dac98bf836e9b6'}),
    'tools/release/test_kit_hygiene.py':
        ({'5273b1f1fb8854e3cd178c3b7d73b51f64aa0bfd22126e120b7de85964fe35b9',
          '753d57d0e1a1ebffdf33b97a3316fcc92bf73af4a725500afd0842e2671d3b7e'},
         {'1c8dd4bcc6c4bed7b433b3ab26dd33ce600876d59961f50fbcf231ae2e0b8daa',
          '569bf4d4b8d8a8dea03da60768053accbc28feff0873d5507fcfd0cd38c4f46a',
          'c7768d542c473713a387c7e9b1ed50a84809825240a19f70cca1ab2d767b3a05'}),
}


def source_private_hits(name, data):
    blobs, tokens = SOURCE_PATH_TESTS.get(name, (set(), set()))
    if blobs and hashlib.sha256(data).hexdigest() not in blobs:
        tokens = set()
    ignore_offsets = set()
    if name in _IGNORE_FILES:
        offset = 0
        for line in data.splitlines(keepends=True):
            if hashlib.sha256(line.rstrip(b'\r\n')).hexdigest() == _IGNORE_LINE:
                ignore_offsets.add(offset)
            offset += len(line)
    for rule, offset, sha in private_findings(name.encode('utf-8')):
        yield {'member': name, 'rule': rule, 'evidence': f'name byte {offset}, SHA-256 {sha}'}
    for rule, offset, sha in private_findings(data):
        if rule == 'private-tree-path' and sha == _IGNORE_LINE and offset in ignore_offsets:
            continue
        if sha not in tokens:
            yield {'member': name, 'rule': rule, 'evidence': f'byte {offset}, SHA-256 {sha}'}


# Where the composed release recipe's declarations live (composed_source.DECLARATIONS): every JSON file in the
# composer's compose/ and play/ folders, and the Original dispositions. The rule is public, so an export without the
# private projector still recognises a declaration; test_check_release checks that it covers DECLARATIONS.
COMPOSED_ROOT = 'tools/layout/'
DECLARATION_RE = re.compile(re.escape(COMPOSED_ROOT)
                            + r'(?:(?:compose|play)/[^/]+\.json|undertale-split-original\.json)')


def declaration_hits(name, data):
    """A composed declaration or scene catalog may enter an archive only as the composer's projection of the
    checkout's file (composed_source.project_member). The raw declaration, with its prose notes, any other file
    at a declaration path, and any declaration where the projector is absent (a public export) are refused whatever
    names they carry. Other files never need the projector."""
    if not DECLARATION_RE.fullmatch(name):
        return []
    try:
        import composed_source
    except ImportError:
        expected = None
    else:
        try:
            expected = (composed_source.project_member(name, safe_local(name).read_bytes())
                        if name in composed_source.DECLARATIONS else None)
        except (OSError, ValueError):
            expected = None
    if data == expected:
        return []
    return [{'member': name, 'rule': 'unprojected-declaration',
             'evidence': '%d bytes, not the composer\'s projection of a declaration it projects' % len(data)}]


def scan_archive(path, expected_names, hashes):
    hits, members, total = [], [], 0
    with zipfile.ZipFile(path) as archive:
        infos = archive.infolist()
        names = [i.filename for i in infos]
        if sorted(names) != sorted(expected_names) or len(set(n.casefold() for n in names)) != len(names):
            raise ValueError('assembled ZIP members differ from manifest')
        for info in infos:
            mode = info.external_attr >> 16
            if not safe_name(info.filename) or info.is_dir() or stat.S_ISLNK(mode) or info.flag_bits & 1:
                raise ValueError('unsafe ZIP member: ' + info.filename)
            total += info.file_size
            if info.file_size > MAX_MEMBER or total > MAX_TOTAL:
                raise ValueError('ZIP scan size budget exceeded')
            data = archive.read(info)  # decompresses and checks CRC; inspect these bytes
            members.append({'path': info.filename, 'bytes': len(data),
                            'sha256': hashlib.sha256(data).hexdigest()})
            hits.extend(inspect_member(info.filename, data, hashes))
            hits.extend(source_private_hits(info.filename, data))
            hits.extend(declaration_hits(info.filename, data))
    return members, hits


def export_and_scan_tree(archive_path, tree, expected_members, hashes):
    """Scan a fresh, expanded export as well as the transport ZIP (S10/S11)."""
    tree.mkdir()  # exclusive: never reuse an old tree or follow an existing link
    with zipfile.ZipFile(archive_path) as archive:
        for member in expected_members:
            name = member['path']
            if not safe_name(name):
                raise ValueError('unsafe export path: ' + name)
            target = tree / name
            target.parent.mkdir(parents=True, exist_ok=True)
            with target.open('xb') as output:
                output.write(archive.read(name))
    members, hits, total = [], [], 0
    for member in expected_members:
        name = member['path']
        data = (tree / name).read_bytes()
        total += len(data)
        if len(data) > MAX_MEMBER or total > MAX_TOTAL:
            raise ValueError('tree scan size budget exceeded')
        actual = {'path': name, 'bytes': len(data),
                  'sha256': hashlib.sha256(data).hexdigest()}
        if actual != member:
            raise ValueError('exported file differs from ZIP: ' + name)
        members.append(actual)
        hits.extend(inspect_member(name, data, hashes))
        hits.extend(source_private_hits(name, data))
        hits.extend(declaration_hits(name, data))
    return members, hits


def export_product(manifest, game):
    """Select the matching default manifest, or validate an explicitly selected product."""
    if manifest is None:
        game = game or 'undertale'
        return 'tools/release/manifest-' + ('ut' if game == 'undertale' else 'dr') + '.txt', game
    inferred = {'manifest-ut.txt': 'undertale', 'manifest-dr.txt': 'deltarune'}.get(Path(manifest).name)
    if inferred and game and inferred != game:
        raise ValueError('--game ' + game + ' conflicts with ' + manifest)
    game = game or inferred
    if game is None:
        raise ValueError('custom manifest needs --game undertale or --game deltarune')
    return manifest, game


# Strings no release binary may hold: the debug crash trigger, and the ballast test build's tag (z_ballast.c's
# CtrBallast_tag; build.sh ballast builds only).
RELEASE_FORBIDDEN = ((b'crashtest.txt', 'debug crash trigger crashtest.txt'),
                     (b'BALLAST test build (B10.2, never a release)', 'ballast test build tag'),
                     (b'[bench-adopt/v1]', 'benchmark adoption lab witness'))


def check_release_binaries(paths):
    """Scan uncompressed ELF/3DSX only; fail closed on wrong or unreadable inputs."""
    failed = False
    keep = max(len(trigger) for trigger, _ in RELEASE_FORBIDDEN) - 1
    for path in paths:
        if path.suffix.lower() == '.cia':
            raise ValueError(str(path) + ': CIA code is compressed; supply its uncompressed ELF/3DSX')
        found, tail = set(), b''
        with path.open('rb') as binary:
            tail = binary.read(4)
            if not tail:
                raise ValueError(str(path) + ': empty binary')
            if tail not in (b'\x7fELF', b'3DSX'):
                raise ValueError(str(path) + ': not an uncompressed ELF/3DSX (CIA code is compressed)')
            while True:
                chunk = binary.read(1024 * 1024)
                if not chunk:
                    break
                window = tail + chunk
                found |= {name for trigger, name in RELEASE_FORBIDDEN if trigger in window}
                tail = window[-keep:]
        failed |= bool(found)
        print('%s: %s: %s' % ('FAIL' if found else 'PASS', path,
            ', '.join(name + ' is present' for _, name in RELEASE_FORBIDDEN if name in found) if found
            else 'no forbidden debug triggers or lab tags'))
    return 1 if failed else 0


def assemble_export_files(manifest_name, game):
    """The export's members as the public export makes them: manifest, input closure, notices, scrub, the composed
    declarations' projection (refused when it changes a play number), content pins.

    Returns {'manifest', 'names', 'tracked', 'sources', 'closure', 'source_files', 'files', 'fronts',
    'play_digests'}: 'fronts' names the hand ports (export_scrub.hand_port); 'play_digests' the exact digests of the
    exported plays (composed_source.play_declarations), [] without a play file. The release source archive
    (release_source.py) starts from the same members."""
    manifest = safe_local(manifest_name)
    names, tracked, sources = read_manifest(manifest)
    if game == 'undertale':
        deltarune = sorted(name for name in names
                           if DELTARUNE_PATH_RE.search(name) or DELTARUNE_PATH_RE.search(sources.get(name, name))
                           or (name.startswith('tools/') and name != IDENTIFIER_POLICY and
                               DELTARUNE_SPRITE_RE.search(safe_local(sources.get(name, name)).read_bytes())))
        if deltarune:
            raise ValueError('the UNDERTALE export refused DELTARUNE-only files: ' + ', '.join(deltarune))
        # The build's own statement of its inputs, from the CMake files the export carries.
        if 'platform/3ds/CMakeLists.txt' in names:
            import cmake_inputs

            built = cmake_inputs.foreign({sources.get(name, name) for name in names}, game, ROOT)
            if built:
                raise ValueError('the UNDERTALE export refused files the build compiles or runs for DELTARUNE alone '
                                 '(platform/3ds CMake): ' + ', '.join(built))
    closure = import_closure.check(import_closure.Repository(ROOT), set(names), game)
    if closure['missing']:
        raise ValueError('release input closure is incomplete: ' + '; '.join(
            '%s (%s)' % (row['path'], row['required_by']) for row in closure['missing']))
    notices = generate_notices.generate(ROOT, manifest, ROOT / 'tools/release/notices.json')
    if safe_local(sources.get('THIRD_PARTY_NOTICES', 'THIRD_PARTY_NOTICES')).read_text(encoding='utf-8') != notices:
        raise ValueError('THIRD_PARTY_NOTICES is stale for this export manifest.')
    files = {name: safe_local(sources.get(name, name)).read_bytes() for name in names}
    import export_scrub
    import export_pins
    source_files, play_digests = files, []
    export_scrub.refuse_sources(files, sources)
    files = dict(sorted(files.items()))
    if any(name.startswith(COMPOSED_ROOT) for name in names):
        try:
            import composed_source
        except ImportError as exc:
            raise ValueError('this export lists %s, and its declarations are projected by '
                             'tools/release/composed_source.py: run it from the checkout (%s)' % (COMPOSED_ROOT, exc))
        declared = set(composed_source.DECLARATIONS)
        if declared & set(names):
            # build_scenes.py reads every scene catalog in the folder: an export carrying the declarations carries
            # them all, and composed_source names each catalog so that it is projected.
            scenes = (ROOT / composed_source.SCENES).glob('undertale-*.json')
            catalogs = {name for name in (p.relative_to(ROOT).as_posix() for p in scenes)
                        if composed_source.catalog_path(name)}
            unlisted = sorted(catalogs - declared)
            if unlisted or not declared <= set(names):
                raise ValueError('the composed declarations are not all projected and exported: '
                                 + ', '.join(unlisted + sorted(declared - set(names))))
        # The declarations publish their operational fields only: their prose notes
        # stay out (composed_source.PROJECTION).
        for name in names:
            if name in declared:
                files[name] = composed_source.project_member(name, source_files[name])
        # A play is the same number in the export as in the checkout, and rests on the export's own projected scenes,
        # in every export: the pack and the play table a public build makes name and run the release's plays.
        if composed_source.PLAY in declared & set(names):
            play_digests = composed_source.play_declarations(source_files[composed_source.PLAY],
                                                             files[composed_source.PLAY])
            composed_source.public_plays(files)
    if IDENTIFIER_POLICY in files:
        files[IDENTIFIER_POLICY] = export_identifier_policy(files, data_hashes())
    if PREBUILT_RECEIPT in files:   # the commit it was made from says nothing outside this repository
        receipt = json.loads(files[PREBUILT_RECEIPT])
        receipt.pop('producer_revision', None)
        files[PREBUILT_RECEIPT] = (json.dumps(receipt, indent=2, sort_keys=True) + '\n').encode()
    if UT_MANIFEST in files:
        files[UT_MANIFEST] = export_manifest(files[UT_MANIFEST])
    # A build tool's content pin must list the exported bytes (961072c: the Old build stopped on z_writerfront.c).
    export_pins.check(source_files, files)
    fronts = {name for name in names if export_scrub.hand_port(source_files[name])}
    return {'manifest': manifest, 'names': names, 'tracked': tracked, 'sources': sources, 'closure': closure,
            'source_files': source_files, 'files': files, 'fronts': fronts, 'play_digests': play_digests}


def classify_fronts(hits, fronts, read_bytes):
    """Hold the hand ports to the release source policy's front rules, as the prebuilt release's source archive holds
    them (release_source.scan_member): a hand port binds the game's names like the code it replaces, so it is excused
    from those rules (release_source.EXCUSED['front']) and scanned instead for game literals, quoted game text and
    game names in its comments (release_source.scan_front). Other members' findings pass through."""
    if not fronts:
        return hits
    try:
        import release_source
    except ImportError as exc:
        raise ValueError('this export carries hand ports, checked by tools/release/release_source.py: run it from the '
                         'checkout (%s)' % exc)
    policy = release_source.read_policy(safe_local(release_source.POLICY))
    kept = [hit for hit in hits if hit['member'] not in fronts or hit['rule'] not in release_source.EXCUSED['front']]
    for name in sorted(fronts):
        kept.extend(release_source.scan_front(name, read_bytes(name), policy))
    return kept


RELEASE_SOURCE_OPTIONS = {'release_source', 'generated', 'release_source_policy', 'romfs', 'romfs_pins',
                          'verified_game_data'}


def release_source_main(args, parser):
    """--release-source and --romfs: the prebuilt release's source archive and RomFS checks (release_source.py)."""
    given = vars(args)
    if 'romfs' in given:
        conflicts = sorted('--' + k.replace('_', '-') for k in given if k not in ('romfs', 'romfs_pins'))
        if conflicts:
            parser.error('--romfs cannot be combined with ' + ', '.join(conflicts))
        argv = ['romfs', *given['romfs']] + (['--pins', given['romfs_pins']] if 'romfs_pins' in given else [])
    else:
        if 'romfs_pins' in given:
            parser.error('--romfs-pins requires --romfs')
        if 'release_source' not in given:
            parser.error('--generated, --release-source-policy and --verified-game-data require --release-source')
        conflicts = sorted('--' + k.replace('_', '-') for k in given if k in ('export_tree', 'public_source',
                                                                              'public_commit'))
        if conflicts:
            parser.error('--release-source cannot be combined with ' + ', '.join(conflicts))
        argv = ['archive']
        for arm in given.get('generated', []):
            argv += ['--generated', arm]
        for data in given.get('verified_game_data', []):
            argv += ['--game-data', data]
        for key in ('manifest', 'game', 'output', 'identifier_policy', 'asset_policy'):
            if key in given:
                argv += ['--' + key.replace('_', '-'), str(given[key])]
        if 'release_source_policy' in given:
            argv += ['--policy', given['release_source_policy']]
    try:
        import release_source
    except ImportError as exc:   # a public export carries check_release.py without the release source tools
        print('ERROR: the release source checks need tools/release/release_source.py: %s' % exc, file=sys.stderr)
        return 2
    return release_source.main(argv)


def main(argv=None):
    # Suppressed defaults distinguish explicitly supplied source options, even
    # when their values equal a default (e.g. --public-commit HEAD).
    parser = argparse.ArgumentParser(description=__doc__, argument_default=argparse.SUPPRESS)
    parser.add_argument('--binary', type=Path, action='append',
                        help='check only built uncompressed ELF/3DSX artifacts for debug crash triggers; repeatable')
    parser.add_argument('--manifest',
                        help='repository-relative explicit allow-list; defaults to the selected game (UNDERTALE if omitted)')
    parser.add_argument('--output',
                        help='simple basename under scratch (ZIP and JSON)')
    parser.add_argument('--export-tree', action='store_true',
                        help='also expand to a fresh scratch/<output>/ tree and scan its files')
    parser.add_argument('--game', choices=('undertale', 'deltarune'),
                        help='select the default product manifest, or identify a custom manifest (inferred for manifest-ut/dr.txt)')
    parser.add_argument('--public-source', type=Path,
                        help='local repository containing exactly this curated public export commit')
    parser.add_argument('--public-commit',
                        help='full commit ID in --public-source; default its HEAD, never this monorepo HEAD')
    parser.add_argument('--identifier-policy',
                         help='repository-relative table revisions')
    parser.add_argument('--asset-policy',
                        help='exact-byte original port media provenance policy')
    parser.add_argument('--release-source', action='store_true',
                        help="assemble and scan the prebuilt release's source archive (release_source.py archive)")
    parser.add_argument('--generated', action='append', metavar='ARM=DIR',
                        help='with --release-source: a build directory holding one arm\'s generated code; repeatable')
    parser.add_argument('--release-source-policy',
                        help='with --release-source: the reviewed policy (tools/release/release-source-policy.json)')
    parser.add_argument('--romfs', action='append', metavar='ARM=DIR',
                        help="check an arm's RomFS directory against the pins (release_source.py romfs); repeatable")
    parser.add_argument('--romfs-pins', help='with --romfs: the pins file (tools/release/romfs-pins.json)')
    parser.add_argument('--verified-game-data', action='append', metavar='STORE=DATA.WIN',
                        help='with --release-source: hash-checked data.win for Steam and GOG (repeatable)')
    args = parser.parse_args(argv)
    if RELEASE_SOURCE_OPTIONS & set(vars(args)) and not getattr(args, 'binary', None):
        return release_source_main(args, parser)
    if getattr(args, 'binary', None):
        conflicts = sorted('--' + key.replace('_', '-') for key in vars(args) if key != 'binary')
        if conflicts:
            parser.error('--binary cannot be combined with ' + ', '.join(conflicts))
    args = argparse.Namespace(**(dict(binary=None, manifest=None, output='release-ut-candidate',
        export_tree=False, game=None, public_source=None, public_commit='HEAD',
        identifier_policy=IDENTIFIER_POLICY,
        asset_policy='tools/release/original-asset-policy.json') | vars(args)))
    try:
        if args.binary:
            return check_release_binaries(args.binary)
        manifest_name, game = export_product(args.manifest, args.game)
        if not re.fullmatch(r'[a-zA-Z0-9_-]+', args.output):
            raise ValueError('output must be a simple basename')
        scratch = ROOT / 'scratch'
        if scratch.is_symlink() or (hasattr(scratch, 'is_junction') and scratch.is_junction()):
            raise ValueError('scratch is a symlink/junction')
        scratch.mkdir(exist_ok=True)
        if not scratch.resolve().is_relative_to(ROOT):
            raise ValueError('scratch is outside worktree')
        archive_path = scratch / (args.output + '.zip')
        report_path = scratch / (args.output + '.json')
        tree = scratch / args.output
        outputs = (archive_path, report_path, tree) if args.export_tree else (archive_path, report_path)
        for path in outputs:
            if path.exists() or path.is_symlink():
                raise ValueError('output already exists; choose another --output: ' + path.name)
        export = assemble_export_files(manifest_name, game)
        manifest, names, tracked, sources = export['manifest'], export['names'], export['tracked'], export['sources']
        closure, files = export['closure'], export['files']
        if args.public_source:
            # The descriptor binds the exact export tree (every member's exported bytes, a #map member's included):
            # the manifest is the one source list. The frozen builder kit's own selection is not consulted
            # (tools/release/builder/FROZEN.md).
            descriptor = release_contract.record_public_source(files, args.public_source, game,
                release_contract.read(ROOT)['version'], release_contract.payload_digest(files), args.public_commit)
            files[release_contract.DESCRIPTOR] = (json.dumps(descriptor, indent=2) + '\n').encode('utf-8')
            names = sorted(files)
        elif args.public_commit != 'HEAD':
            raise ValueError('--public-commit requires --public-source.')
        hashes = data_hashes()
        policy_path = safe_local(args.identifier_policy)
        policy = read_identifier_policy(policy_path)
        asset_policy_path = safe_local(args.asset_policy)
        asset_policy = read_asset_policy(asset_policy_path)
        # If either Git query times out, the advised retry can use the same output name.
        source_commit = git('rev-parse', 'HEAD').strip()
        tracked_changes = git('status', '--porcelain', '--untracked-files=no').splitlines()
        total = 0
        with zipfile.ZipFile(archive_path, 'x', compression=zipfile.ZIP_DEFLATED) as archive:
            for name in names:
                data = files[name]
                total += len(data)
                if len(data) > MAX_MEMBER or total > MAX_TOTAL:
                    raise ValueError('assembly size budget exceeded')
                info = zipfile.ZipInfo(name, date_time=(1980, 1, 1, 0, 0, 0))
                info.create_system = 3
                info.external_attr = (int(tracked.get(name, '100644'), 8) << 16)
                info.compress_type = zipfile.ZIP_DEFLATED
                archive.writestr(info, data)
        members, hits = scan_archive(archive_path, names, hashes)
        if args.export_tree:
            tree_members, tree_hits = export_and_scan_tree(archive_path, tree, members, hashes)
            if (tree_members, tree_hits) != (members, hits):
                raise ValueError('expanded export scan differs from ZIP scan')
        raw_hits = hits
        fronts = export['fronts']

        def identify(found, scanned, read_bytes):
            # The exported policy carries every shipped member's entry as export_identifier_policy cut it from all
            # its findings, so names are allowed first; the hand ports' remaining findings then meet their own rules.
            remaining, approved = apply_identifier_policy(found, scanned, policy, read_bytes)
            return classify_fronts(remaining, fronts, read_bytes), approved

        with zipfile.ZipFile(archive_path) as source:
            hits, allowed = identify(raw_hits, members, source.read)
        if args.export_tree:
            def read_tree(name):
                return (tree / name).read_bytes()
            classified = identify(tree_hits, tree_members, read_tree)
            if classified != (hits, allowed):
                raise ValueError('expanded export identifier policy differs from ZIP')
        identifier_hits = hits
        hits, allowed_assets = apply_asset_policy(identifier_hits, members, asset_policy)
        if args.export_tree and apply_asset_policy(classified[0], tree_members, asset_policy) != (hits, allowed_assets):
            raise ValueError('expanded export asset policy differs from ZIP')
        member_names = set(names)
        placeholders = []
        with zipfile.ZipFile(archive_path) as source:
            for name in names:
                data = source.read(name)
                hits.extend(dangling_links(name, data, member_names))
                if name.lower().endswith('.md') and PLACEHOLDER_MARK.encode() in data:
                    placeholders.append(name)
        false_positives = [h for h in allowed if h['identifier_class'] in FALSE_POSITIVE_CLASSES]
        allowed = [h for h in allowed if h['identifier_class'] not in FALSE_POSITIVE_CLASSES]
        report = {'status': 'FAIL' if hits else 'PASS', 'source_commit': source_commit,
                  'build_requirements': {'python': '3.11+', 'missing_python': 'fatal',
                                         'interpreter_override': 'CTRPORT_PYTHON',
                                         'contract': 'docs/release/build-contract.json'},
                  'tracked_changes': tracked_changes,
                  'manifest_sha256': hashlib.sha256(manifest.read_bytes()).hexdigest(),
                  'python_input_closure': closure,
                  'archive': archive_path.relative_to(ROOT).as_posix(),
                  'archive_sha256': hashlib.sha256(archive_path.read_bytes()).hexdigest(),
                  'archive_bytes': archive_path.stat().st_size,
                  'payload_bytes': sum(m['bytes'] for m in members),
                  'identifier_policy_sha256': hashlib.sha256(policy_path.read_bytes()).hexdigest(),
                  'identifier_policy_decision': policy['decision'],
                  'asset_policy_sha256': hashlib.sha256(asset_policy_path.read_bytes()).hexdigest(),
                  'asset_policy_decision': asset_policy['decision'],
                  'data_hash_count': len(hashes), 'members': members, 'hits': hits,
                  'raw_hits': raw_hits, 'allowed_identifiers': allowed,
                  'corrected_false_positives': false_positives, 'allowed_original_assets': allowed_assets,
                  'mapped_members': sources, 'placeholder_members': placeholders}
        if args.export_tree:
            report['export_tree'] = tree.relative_to(ROOT).as_posix()
            report['tree_matches_archive'] = True
        report_path.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8', newline='\n')
        counts = Counter(h['rule'] for h in hits)
        print('%s: %d members, %d payload bytes, %d ZIP bytes, %d hits in %d members' % (
            report['status'], len(members), report['payload_bytes'], report['archive_bytes'],
            len(hits), len({h['member'] for h in hits})))
        for rule, count in sorted(counts.items()):
            print('  %s: %d hits' % (rule, count))
        for kind, count in sorted(Counter(h['identifier_class'] for h in allowed).items()):
            print('  Reviewed identifiers/hashes, %s: %d allowed findings' % (kind, count))
        print('  Reviewed scanner false positives: %d findings' % len(false_positives))
        print('  Original port assets: %d allowed findings' % len(allowed_assets))
        for name, source in sorted(sources.items()):
            print('  %s comes from %s' % (name, source))
        for name in placeholders:
            print('  NOTE: %s is still a placeholder (%s): not ready to publish' % (name, sources.get(name, name)))
        print('Archive (quarantined candidate): ' + report['archive'])
        print('Report: ' + report_path.relative_to(ROOT).as_posix())
        if args.export_tree:
            print('Fresh export tree (identical scan): ' + report['export_tree'])
        return 1 if hits else 0
    except (OSError, ValueError, subprocess.SubprocessError, zipfile.BadZipFile) as exc:
        print('ERROR: ' + str(exc), file=sys.stderr)
        return 2


if __name__ == '__main__':
    sys.exit(main())
