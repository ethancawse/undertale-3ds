"""Content checks for final UNDERTALE source archives and prebuilt downloads.

The text dictionary is derived in memory from hash-checked Windows data.win snapshots.
Findings contain the location and digest of matching bytes, never the text.
"""
from array import array
from collections import defaultdict
from dataclasses import dataclass, field
import hashlib
from pathlib import Path
import re
import struct

from check_kit_hygiene import private_findings
import romfs_formats as rf


TEXT = re.compile(rb"[A-Za-z][A-Za-z .,!?'-]{23,}")
WORDS = re.compile(rb"[A-Za-z]+")
SHINGLE_WIDTH = 24
MARKUP = rb"\\[A-Za-z][0-9A-Za-z]?|\^[0-9]|/%*|%%?|&|#"
MARKUP_RE = re.compile(MARKUP)
NONLETTER = re.compile(rb"[^a-z]+")
MARKUP_OR_LETTER = re.compile(MARKUP + rb"|([A-Za-z])")
RUNS = (
    re.compile(rb"[ -~\t\n\r]{18,}"),
    re.compile(rb"(?:[ -~\t\n\r]\0){18,}"),
    re.compile(rb"(?:\0[ -~\t\n\r]){18,}"),
)


@dataclass
class TextDictionary:
    exact: dict = field(default_factory=dict)
    shingles: set = field(default_factory=set)


def letters(data):
    return NONLETTER.sub(b'', MARKUP_RE.sub(b' ', data).lower())


def letter_windows(data):
    for i in range(len(data) - SHINGLE_WIDTH + 1):
        yield i, data[i:i + SHINGLE_WIDTH]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def game_snapshot(path, store, policy):
    data = Path(path).read_bytes()
    identity = policy['stores'][store]
    if (len(data), sha(data)) != (identity['key'][0], identity['data_sha256']):
        raise ValueError(f'{store} input does not match the prebuilt data.win size and SHA-256')
    return data


def strings(data):
    if data[:4] != b'FORM':
        raise ValueError('data.win lacks FORM')
    at = 8
    while at + 8 <= len(data):
        tag, size = struct.unpack_from('<4sI', data, at)
        body, end = at + 8, at + 8 + size
        if end > len(data):
            break
        if tag == b'STRG':
            count, = struct.unpack_from('<I', data, body)
            if count < 1 or body + 4 + 4 * count > end:
                break
            for pos, in struct.iter_unpack('<I', data[body + 4:body + 4 + count * 4]):
                if pos < body or pos + 4 > end:
                    raise ValueError('invalid STRG pointer')
                n, = struct.unpack_from('<I', data, pos)
                if pos + 4 + n >= end or data[pos + 4 + n]:
                    raise ValueError('invalid STRG string size or terminator')
                yield data[pos + 4:pos + 4 + n]
            return
        at = end
    raise ValueError('invalid or missing STRG chunk')


def dictionary(snapshots):
    fragments = set()
    shingles = set()
    for snapshot in snapshots:
        for index, value in enumerate(strings(snapshot)):
            if value.startswith(b'* ') or b'&' in value or value.endswith(b'/%') or b'/%%' in value:
                shingles.update(window for _, window in letter_windows(letters(value)))
            for match in TEXT.finditer(value):
                fragment = match[0].strip()
                if len(fragment) >= 24 and len(WORDS.findall(fragment)) >= 5:
                    fragments.add(fragment)
            # These short strings fell outside the audit's generic prose rule.
            if index in (31791, 13633):
                variants = {value.strip(), value.strip().replace(b'#', b'\n')}
                fragments.update(v for v in variants if v.isascii() and len(v) >= 18)
    if not (fragments or shingles):
        raise ValueError('the game-text dictionary is empty')
    by_prefix = defaultdict(list)
    for fragment in sorted(fragments, key=lambda b: (-len(b), b)):
        by_prefix[fragment[:5]].append(fragment)
    return TextDictionary(dict(by_prefix), shingles)


def shingle_spans(raw, shingles):
    positions = None
    for i, window in letter_windows(letters(raw)):
        if window in shingles:
            if positions is None:
                positions = array('I', (m.start() for m in MARKUP_OR_LETTER.finditer(raw) if m[1]))
            yield positions[i], positions[i + SHINGLE_WIDTH - 1] + 1


def text_findings(data, patterns, approved=()):
    # Search only runs that could contain an ASCII fragment in one of the supported encodings.
    for encoding, rx in enumerate(RUNS):
        width = 1 if encoding == 0 else 2
        for run in rx.finditer(data):
            raw = run[0] if width == 1 else run[0][encoding - 1::2]
            exact = []
            i = 0
            while i <= len(raw) - 18:
                matched = next((v for v in patterns.exact.get(raw[i:i + 5], ()) if raw.startswith(v, i)), None)
                if matched is None:
                    i += 1
                    continue
                first = run.start() + width * i
                last = first + width * len(matched)
                exact.append((first, last))
                if not any(begin <= first and last <= end for begin, end in approved):
                    yield 'game-text', first, sha(data[first:last])
                i += len(matched)
            if not patterns.shingles:
                continue
            sent = 0
            for lo, hi in shingle_spans(raw, patterns.shingles):
                first, last = run.start() + width * lo, run.start() + width * hi
                if (first < sent or any(begin <= first and last <= end for begin, end in exact)
                        or any(begin <= first and last <= end for begin, end in approved)):
                    continue
                yield 'game-text-shingle', first, sha(data[first:last])
                sent = last


def findings(name, data, patterns, *, approved=(), code_end=0, private_code=()):
    checks = [*private_findings(name.encode('utf-8'))]
    for rule, offset, digest in private_findings(data, code_end=code_end):
        if rule == 'private-profile-path' and any(
                first <= offset and offset + size <= last and digest == allowed
                for first, last, size, allowed in private_code):
            continue
        checks.append((rule, offset, digest))
    return [{'member': name, 'rule': rule, 'evidence': f'byte {offset}, SHA-256 {digest}'}
            for rule, offset, digest in checks] + game_text_hits(name, data, patterns, approved)


def game_text_hits(name, data, patterns, approved=()):
    return [{'member': name, 'rule': rule, 'evidence': f'byte {offset}, SHA-256 {digest}'}
            for rule, offset, digest in text_findings(data, patterns, approved)]


def approved_romfs(arm, files, source):
    """Give the intended and independently pinned credits member its exact byte range."""
    store, _ = arm.split('-')
    policy = rf.prebuilt_policy(source)
    credits = files.get('credits.txt', b'')
    approved = {}
    if sha(credits) == policy['stores'][store]['pack_sha256']['credits.txt']:
        approved['credits.txt'] = [(0, len(credits))]
    return approved
