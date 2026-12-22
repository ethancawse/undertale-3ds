"""Strict parsers for every file a prebuilt UNDERTALE arm's RomFS may hold (release_source.py romfs / romfs-pins).

A RomFS file is pinned or passed only when its path names a known pack and its bytes parse as that pack, to the last
byte: the writer's layout (tools/aot, tools/layout, tools/roomplan, tools/audio, tools/release/prepare_legal.py),
its field ranges, checksums and sizes, and the data.win key it was built from (one key per arm, a known game data
version). Copied and generated text is compared with what the source tree gives; the two bench scene lists must be
empty (the publish word), since their scripts are private. A gzip-wrapped pack, a pack split
into pieces, or any unknown name fails: nothing that does not parse is pinned, so the game's own files cannot ride a
release under a pack's name. Each file, and each payload a pack compresses, is also scanned for game containers
(FORM and its chunk tags), Ogg, RIFF and PNG data and compressed streams.

DELTARUNE's RomFS packs are not described here yet: every DELTARUNE file is refused as an unknown format.
"""
import hashlib
import json
from fractions import Fraction
import math
import re
import struct
import sys
import zlib
from pathlib import Path


HERE = Path(__file__).resolve().parent
PREBUILT_POLICY = 'tools/release/prebuilt-policy.json'
PREBUILT_RECEIPT = 'tools/release/prebuilt-policy-receipt.json'
SOURCE_FILES = (PREBUILT_POLICY, PREBUILT_RECEIPT)
WINDOWS_STORE_SIZES = {'steam': 62921978, 'gog': 62951906}
PINS_DECISION = 'RomFS pins for prebuilt releases'
DR_PINS_DECISION = 'DELTARUNE local release RomFS audit'
ARM_RE = re.compile(r'(?:steam|gog)-(o3ds|n3ds)')
DR_ARMS = frozenset(('steam-o3ds', 'steam-n3ds'))


class Bad(ValueError):
    """The bytes do not parse as the pack the path names."""


class UnsupportedComposerFeatures(Bad):
    """A current composer pack declares capabilities this reader does not support."""


class Reader:
    """A little-endian cursor over data that refuses to read past the end."""

    def __init__(self, data, at=0):
        self.data, self.at = data, at

    def take(self, n, what='data'):
        if n < 0 or self.at + n > len(self.data):
            raise Bad('%s runs past the end (offset %d, %d bytes wanted, %d in the file)'
                      % (what, self.at, n, len(self.data)))
        out = self.data[self.at:self.at + n]
        self.at += n
        return out

    def unpack(self, fmt, what='field'):
        s = struct.Struct('<' + fmt)
        return s.unpack(self.take(s.size, what))

    def one(self, fmt, what='field'):
        return self.unpack(fmt, what)[0]

    def pad(self, align, what='padding'):
        n = -self.at % align
        if self.take(n, what).strip(b'\0'):
            raise Bad('%s at offset %d is not zero' % (what, self.at - n))

    def zero(self, n, what):
        if self.take(n, what).strip(b'\0'):
            raise Bad('%s at offset %d is not zero' % (what, self.at - n))

    def end(self):
        if self.at != len(self.data):
            raise Bad('%d bytes after the end of the pack (offset %d)' % (len(self.data) - self.at, self.at))


def need(ok, why, *args):
    if not ok:
        raise Bad(why % args if args else why)


def fnv1a(data):
    h = 0x811C9DC5
    for b in data:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h


NAME = re.compile(rb'[A-Za-z0-9_]+')


def fixed_name(raw, what):
    """A NUL-padded ASCII name field: name bytes, then NULs to the end, never empty."""
    text = raw.rstrip(b'\0')
    need(NAME.fullmatch(text) is not None and b'\0' not in text and len(text) < len(raw),
         '%s is not a NUL-padded name: %r', what, raw)
    return text.decode('ascii')


def key(r):
    """The CtrPackKey that follows a magic and version: (data.win bytes, GEN8 game ID, GEN8 timestamp)."""
    return r.unpack('IIQ', 'data.win key')


def magic(r, value):
    got = r.take(4, 'magic')
    need(got == value, 'magic %r, not %r', got, value)


# --- the packs ---------------------------------------------------------------------------------------------------

def parse_dtfv(data, ctx):
    """fonts/<game>.dtfv (tools/aot/fontverdict.py write; GOG adds tools/aot/gog_smart.py's GSI1 block)."""
    r = Reader(data)
    magic(r, b'DTFV')
    version = r.one('I')
    need(version == (2 if ctx['store'] == 'gog' else 1), 'version %d for a %s arm', version, ctx['store'])
    k = key(r)
    count = r.one('I')
    need(0 < count <= 4096, 'font count %d', count)
    for i in range(count):
        smart_r, clean_r, smart_e, clean_e = r.unpack('4B', 'font verdict')
        need(smart_r <= 2 and smart_e <= 2 and clean_r <= 4 and clean_e <= 4,
             'font %d verdict (%d, %d, %d, %d) out of range', i, smart_r, clean_r, smart_e, clean_e)
    if version == 2:
        start = r.at
        magic(r, b'GSI1')
        n, rounded, zero = r.unpack('HBB')
        need((n, rounded, zero) == (49, 128, 0), 'GSI1 head (%d, %d, %d)', n, rounded, zero)
        r.take(5 * n, 'GSI1 entries')
        crc = r.one('I')
        need(crc == 0x8B0D1702 == zlib.crc32(data[start:r.at - 4]), 'GSI1 CRC %#x', crc)
    r.end()
    return {'key': k}


IV_KNOWN, IV_FINE, IV_CLEAN, IV_BLACKEN, IV_PHASED = 0x80, 0x40, 0x20, 0x10, 0x04


def iv_state(v):
    """z_itemverdict.c's ivStateValid, plus 0 (not decided)."""
    if v == 0:
        return True
    if not v & IV_KNOWN:
        return False
    rest = v & ~IV_KNOWN
    if rest == 0:
        return True
    if rest & ~(IV_PHASED | 3) == 0:
        return bool(rest & IV_PHASED)
    return rest in (IV_FINE, IV_FINE | IV_CLEAN, IV_FINE | IV_BLACKEN)


def parse_dtiv(data, ctx):
    """fonts/<game>.dtiv (tools/aot/itemverdict.py): per texture item, rounded and exact state and ink box."""
    r = Reader(data)
    magic(r, b'DTIV')
    version = r.one('I')
    need(version == (2 if ctx['store'] == 'gog' else 1), 'version %d for a %s arm', version, ctx['store'])
    k = key(r)
    count = r.one('I')
    need(0 < count <= 65535, 'item count %d', count)
    for i in range(count):
        for half in ('rounded', 'exact'):
            state = r.one('B')
            r.take(4, 'ink box')
            need(iv_state(state), 'item %d %s state %#x is not one itemverdict stores', i, half, state)
    r.end()
    return {'key': k, 'items': count}


def parse_dtsy(data, ctx):
    """fonts/<game>.dtsy (tools/aot/symverdict.py pack): one bit per texture item, unused high bits zero."""
    r = Reader(data)
    magic(r, b'DTSY')
    need(r.one('I') == 1, 'version is not 1')
    k = key(r)
    count = r.one('I')
    need(0 < count <= 65535, 'item count %d', count)
    bits = r.take((count + 7) // 8, 'bits')
    if count % 8:
        need(bits[-1] >> (count % 8) == 0, 'bits past item %d are set', count)
    r.end()
    return {'key': k, 'items': count}


def parse_dttr(data, ctx):
    """fonts/<game>.dttr (tools/aot/thinrule.py): sorted entries, each item's rescue record walked."""
    r = Reader(data)
    magic(r, b'DTTR')
    need(r.one('I') == 2, 'version is not 2')
    k = key(r)
    count, rescue_bytes, crc = r.unpack('III')
    need(0 < count < 0x10000 and len(data) < 0x10000, 'entry count %d, %d bytes', count, len(data))
    need(len(data) == 36 + 4 * count + rescue_bytes, 'size %d is not 36 + 4 x %d + %d', len(data), count,
         rescue_bytes)
    need(crc == zlib.crc32(data[:32] + data[36:]), 'CRC mismatch')
    entries = [r.unpack('HH', 'entry') for _ in range(count)]
    rescue = Reader(r.take(rescue_bytes, 'rescue records'))
    expect = 0
    for item, offset in entries:
        if offset == 0xFFFF:
            continue
        need(offset == expect, 'item %d rescue record at %d, the records run to %d', item, offset, expect)
        rows, cols = rescue.unpack('BB', 'rescue head')
        rescue.take(rows + cols, 'rescue indices')
        expect = rescue.at
    rescue.end()
    r.end()
    return {'key': k}


def ctr_lz_decompress(src, size):
    """platform/3ds/source/ctr_lz.c CtrLz_decompress: exactly size bytes from exactly all of src, or Bad."""
    out, i, n = bytearray(), 0, len(src)

    def length(base):
        nonlocal i
        while True:
            need(i < n, 'CtrLz length runs past the end')
            b = src[i]
            i += 1
            base += b
            if b != 255:
                return base

    while i < n:
        token = src[i]
        i += 1
        lit = token >> 4
        if lit == 15:
            lit = length(lit)
        need(lit <= n - i and len(out) + lit <= size, 'CtrLz literal run out of bounds')
        out += src[i:i + lit]
        i += lit
        if i == n:
            break
        need(n - i >= 2, 'CtrLz match offset cut short')
        offset = src[i] | src[i + 1] << 8
        i += 2
        ml = token & 15
        if ml == 15:
            ml = length(ml)
        ml += 4
        need(0 < offset <= len(out) and len(out) + ml <= size, 'CtrLz match out of bounds')
        for _ in range(ml):
            out.append(out[-offset])
    need(len(out) == size, 'CtrLz gives %d bytes, not %d', len(out), size)
    return bytes(out)


DTTA_HEADER = struct.Struct('<4sHHIIIIQ64sI6HBB4sHII')


def parse_dtta(data, ctx):
    """fonts/<game>.dtta (tools/aot/inkart.py, z_thinart.c taLoad): a 256x256 LA4 texture, CtrLz-packed."""
    need(len(data) >= DTTA_HEADER.size, 'shorter than its header')
    (mg, version, head, file_bytes, payload, size, gid, ts, sha, item, x, y, w, h, tw, th, fmt, modes, ink,
     reserved, crc, reserved2) = DTTA_HEADER.unpack_from(data)
    need(mg == b'DTTA' and version == 1 and head == 128, 'magic, version or header size')
    need(file_bytes == len(data) == 128 + payload and payload <= 4096, 'sizes %d / %d / %d', file_bytes, len(data),
         payload)
    need(reserved == 0 and reserved2 == 0, 'reserved fields are not zero')
    need((tw, th, fmt, modes) == (256, 256, 9, 3) and 0 < w <= tw and 0 < h <= th, 'texture shape')
    need(ink[0] <= ink[2] <= w and ink[1] <= ink[3] <= h, 'ink box outside the texture')
    need(re.fullmatch(rb'[0-9a-f]{64}', sha) is not None, 'data.win digest is not hex')
    body = data[128:]
    need(zlib.crc32(body) == crc, 'payload CRC mismatch')
    texels = ctr_lz_decompress(body, 65536)
    need(set(texels) <= {0x00, 0x0F, 0xFF}, 'texels other than 0x00, 0x0F and 0xFF')
    return {'key': (size, gid, ts), 'sha256': sha.decode('ascii'), 'payloads': [texels]}


def parse_dtst(data, ctx):
    """DTST glyphs with either legacy dialogue bytes or storepack's bounded STRG reference records."""
    need(len(data) <= 65536, '%d bytes is over the reader cap', len(data))
    r = Reader(data)
    magic(r, b'DTST')
    need(r.one('I') == 2, 'version is not 2')
    k = key(r)
    fonts = r.one('I')
    need(0 < fonts <= 6, 'font count %d', fonts)
    for f in range(fonts):
        name = fixed_name(r.take(24, 'font name'), 'font %d name' % f)
        fkey, rows, width, glyphs, pc_rows, adv, _s0, _s1 = r.unpack('BBBBBBbb', 'font head')
        need(1 <= fkey <= 5 and 1 <= rows <= 16 and 0 <= width <= 16 and pc_rows <= 32,
             'font %s head (key %d, %dx%d, %d PC rows)', name, fkey, width, rows, pc_rows)
        for g in range(glyphs):
            ch, gw, _left, variant, _phase = r.unpack('HBbBb', 'glyph head')
            need(gw <= width and variant <= 4 and ch < 0x10000, 'font %s glyph %d head', name, g)
            for m in r.unpack('%dH' % rows, 'glyph rows'):
                need(m < 1 << gw, 'font %s glyph %d row mask %#x wider than %d', name, g, m, gw)
            r.take(2 * pc_rows, 'glyph PC extents')
    trailers, form = [], None
    if data[r.at:r.at + 4] == b'ATX2':
        form = 'reference'
        magic(r, b'ATX2')
        _font, index, _fingerprint = r.unpack('III', 'ATX2 reference')
        lookup = r.take(128, 'ATX2 lookup')
        _a, _b, one, zero = r.unpack('bbBB', 'ATX2 rule')
        need(index < 65536 and one == 1 and zero == 0 and lookup[0] == 0, 'ATX2 reference or rule')
        if data[r.at:r.at + 4] == b'ASY2':
            magic(r, b'ASY2')
            _font, index, _fingerprint = r.unpack('III', 'ASY2 reference')
            need(index < 65536, 'ASY2 reference')
        r.zero(44, 'reference runtime reserve')
    elif r.at < len(data):
        form = 'legacy'
        magic(r, b'ATX1')
        _font, n = r.unpack('II', 'ATX1 head')
        lookup = r.take(128, 'ATX1 lookup')
        _a, _b, one, zero = r.unpack('bbBB', 'ATX1 rule')
        need(one == 1 and zero == 0 and lookup[0] == 0, 'ATX1 rule')
        need(0 < n <= len(data) - r.at, 'ATX1 text length %d', n)
        start = r.at
        text = r.take(n, 'ATX1 text')
        need(all(32 <= c < 127 or c == 10 for c in text), 'ATX1 text is not printable ASCII')
        trailers.append((start, n, hashlib.sha256(text).hexdigest()))
        if r.at < len(data):
            magic(r, b'ASY1')
            _font, n = r.unpack('II', 'ASY1 head')
            need(n == len(data) - r.at, 'ASY1 text length %d does not fill the rest', n)
            start = r.at
            text = r.take(n, 'ASY1 text')
            need(all(32 <= c < 127 or c == 10 for c in text), 'ASY1 text is not printable ASCII')
            trailers.append((start, n, hashlib.sha256(text).hexdigest()))
    r.end()
    return {'key': k, 'trailers': trailers, 'crisp_form': form}


def parse_dtsm(data, ctx):
    """fonts/<game>.dtsm (tools/aot/stmenu.py menu_file): souls, sharp sprites, previews, cards, corrections."""
    need(len(data) <= 65536, '%d bytes is over the reader cap', len(data))
    r = Reader(data)
    magic(r, b'DTSM')
    need(r.one('I') == 1, 'version is not 1')
    k = key(r)
    souls, sharp, previews, cards = r.unpack('HHHH', 'counts')
    need(souls <= 24 and cards <= 2 and previews <= 8, 'counts %d/%d/%d/%d', souls, sharp, previews, cards)
    for i in range(souls):
        fixed_name(r.take(24, 'soul name'), 'soul %d name' % i)
        frames = r.one('B')
        r.zero(3, 'soul padding')
        colours = r.unpack('4I', 'soul colours')
        r.take(8, 'soul rows')
        need(1 <= frames <= 4 and all(c >> 24 == 0 for c in colours) and not any(colours[frames:]),
             'soul %d: %d frames, colours %r', i, frames, colours)
    for i in range(sharp):
        fixed_name(r.take(24, 'sharp name'), 'sharp sprite %d name' % i)
        need(r.one('B') in (1, 2), 'sharp sprite %d group', i)
        r.zero(3, 'sharp padding')
    tables, last = [], None
    for i in range(previews):
        part, mode, w, h, table = r.unpack('BBHHH', 'preview head')
        need(part <= 3 and mode <= 1 and 0 < w and 0 < h and (part, mode) != last and (last is None or (part, mode) > last),
             'preview %d head (part %d, mode %d, %dx%d)', i, part, mode, w, h)
        last = (part, mode)
        r.take(2 * w * h, 'preview pixels')
        r.zero(2 * (w * h & 1), 'preview padding')
        if table:
            tables.append((table, w * h))
    for i in range(cards):
        fixed_name(r.take(24, 'card name'), 'card %d name' % i)
        _frame, parts, h, zero = r.unpack('BBBB', 'card head')
        need(parts == 4 and zero == 0 and 0 < h, 'card %d head', i)
        for p in range(parts):
            a, b, pw, c, d, e = r.unpack('6B', 'card part')
            need((a, b, c, d, e) == (0, 0, 0, 0, 0) and pw <= 16, 'card %d part %d head', i, p)
            for m in r.unpack('%dH' % h, 'card rows'):
                need(m < 1 << pw, 'card %d part %d row wider than %d', i, p, pw)
        r.pad(4, 'card padding')
    for table, pixels in tables:
        need(table == r.at, 'correction table at %d, the file is at %d', table, r.at)
        for _ in range(r.one('H', 'correction count')):
            need(r.unpack('HBBB', 'correction')[0] < pixels, 'correction pixel outside its preview')
    r.end()
    return {'key': k}


def parse_dtsb(data, ctx):
    """fonts/<game>.dtsb (tools/aot/stmenu.py bubble_file): bubble edges per sprite, then writer kerning."""
    r = Reader(data)
    magic(r, b'DTSB')
    need(r.one('I') == 2, 'version is not 2')
    k = key(r)
    sprites, last = r.one('I'), -1
    need(sprites <= 4096, 'sprite count %d', sprites)
    for _ in range(sprites):
        index, h = r.unpack('HH', 'sprite head')
        need(index > last and 0 < h <= 1024, 'sprite %d head (height %d)', index, h)
        last = index
        r.take(h, 'sprite edges')
    fonts = r.one('I')
    need(fonts <= 64, 'font count %d', fonts)
    for i in range(fonts):
        fixed_name(r.take(16, 'font name'), 'kerning font %d name' % i)
        r.take(96, 'kerning')
    r.end()
    return {'key': k}


LST_HEADER = struct.Struct('<4IQ2I2H3I')
# tools/layout/build_scenes.py's values: an entry's class byte is a CLASSES index (0 top .. 6 original), or one of
# 0..5 with SOUL (8) added (never original, never a floor entry); its flags are ENTRY_FLOOR (1) for a floor entry,
# whose class is bottom (1) or by_row (2), else 0; a scene's flags are SCENE_SPLIT (1) or 0; an original or floor
# entry needs a scene with a group (not 0xFFFF); a scene's entries follow the last one's, by rising object.
LST_ORIGINAL, LST_SOUL, LST_ENTRY_FLOOR, LST_ANY = 6, 8, 1, 0xFFFF
LST_CLASSES = frozenset(range(7)) | frozenset(LST_SOUL | c for c in range(6))


def parse_lst(data, ctx, *, with_rows=False):
    """layout/<game>.lst (tools/layout/build_scenes.py, z_layout.c lyTableLoad)."""
    need(len(data) <= 65536 and len(data) >= LST_HEADER.size, '%d bytes', len(data))
    (mg, version, size, gid, ts, rooms, objects, scenes, entries, body, checksum,
     reserved) = LST_HEADER.unpack_from(data)
    need(mg == 0x594C5444 and version == 1 and reserved == 0, 'magic, version or reserved word')
    need(body == len(data) - 48 == 12 * scenes + 4 * entries, 'body size %d', body)
    need(checksum == fnv1a(data[48:]), 'body checksum mismatch')
    # Repins compare canonical logical rows. A preceding edit can move the
    # derived first index, but no other row or entry byte is normalized away.
    rows = {} if with_rows else None
    if rows is not None:
        view = memoryview(data)
        entry_start = LST_HEADER.size + 12 * scenes
    r, last, owner, at = Reader(data, 48), None, [], 0
    for _ in range(scenes):
        room, group, first, count, band, lift, mode, flags = r.unpack('4H4B', 'scene')
        need((room < rooms or room == LST_ANY) and first + count <= entries, 'scene (%d, %d)', room,
             group)
        need(last is None or (room, group) > last, 'scenes out of order at (%d, %d)', room, group)
        need(flags in (0, 1), 'scene (%d, %d) flags %d', room, group, flags)
        need(first == at, 'scene (%d, %d) entries start at %d, not %d', room, group, first, at)
        last, at = (room, group), first + count
        if rows is not None:
            rows[last] = (count, band, lift, mode, flags, view[entry_start + 4 * first:entry_start + 4 * at])
        owner += [(room, group)] * count
    need(at == entries, 'scenes hold %d entries of %d', at, entries)
    previous = None
    for i in range(entries):
        obj, cls, flags = r.unpack('HBB', 'entry')
        room, group = owner[i]
        need(obj < objects, 'entry object %d of %d', obj, objects)
        need(cls in LST_CLASSES, 'entry %d class %d', i, cls)
        need(flags in (0, LST_ENTRY_FLOOR) and (flags == 0 or cls in (1, 2)), 'entry %d flags %d (class %d)', i,
             flags, cls)
        need(group != LST_ANY or (cls != LST_ORIGINAL and flags == 0), 'entry %d: an original or floor entry in '
             'scene (%d, any group)', i, room)
        need(previous is None or previous[0] != (room, group) or obj > previous[1], 'entry %d object %d out of '
             'order', i, obj)
        previous = ((room, group), obj)
    r.end()
    key = (size, gid, ts)
    if rows is not None:
        return {'key': key, 'counts': (rooms, objects), 'rows': rows}
    return {'key': key}


DTMA_HEADER = struct.Struct('<4sIIIQIIII')
DTMA_ROW = struct.Struct('<5H')
DTMA_ANY = 0xffff
DTMA_ZLIB_OFFSET = 800
DTMA_ZLIB_SUFFIX_SHA256 = '844c61ebc35ca6d4d0fe68fe29137aeefe14f34bb8c1711a0d0804218f0b1fbc'


def parse_dtma(data, ctx):
    """layout/undertale.dtma (tools/layout/build_magic.py)."""
    need(DTMA_HEADER.size <= len(data) <= 65536, '%d bytes', len(data))
    tag, version, size, gid, ts, rooms, objects, sprites, rows = DTMA_HEADER.unpack_from(data)
    need(tag == b'DTMA' and version == 1, 'magic or version')
    need(0 < rooms <= DTMA_ANY and 0 < objects <= DTMA_ANY and 0 < sprites <= DTMA_ANY,
         'room, object or sprite count outside the index range')
    need(rows > 0 and len(data) == DTMA_HEADER.size + rows * DTMA_ROW.size, 'row count %d', rows)
    previous = None
    for i, row in enumerate(DTMA_ROW.iter_unpack(memoryview(data)[DTMA_HEADER.size:])):
        obj, room, group, sprite, kind = row
        need(obj < objects and (room < rooms or room == DTMA_ANY)
             and (sprite < sprites or sprite == DTMA_ANY), 'row %d index outside its table', i)
        need(room != DTMA_ANY or group == DTMA_ANY, 'row %d has a group without a room', i)
        need(kind < 4 and (sprite == DTMA_ANY or kind == 0), 'row %d material or sprite restriction', i)
        need(previous is None or previous < row, 'row %d duplicate or out of order', i)
        previous = row
    return {'key': (size, gid, ts)}


DTUA_HEADER = struct.Struct('<4sIIIQIII6H')
DTUA_BYTES = DTUA_HEADER.size + 128 * 64 * 6


def parse_dtua(data, ctx):
    """The Crisp shield-arrow atlas next to the Magic selector table."""
    need(len(data) == DTUA_BYTES, '%d bytes, expected %d', len(data), DTUA_BYTES)
    tag, version, size, gid, ts, rooms, objects, sprites, room, owner, *arrows = DTUA_HEADER.unpack_from(data)
    need(tag == b'DTUA' and version == 1, 'magic or version')
    need(0 < rooms <= DTMA_ANY and 0 < objects <= DTMA_ANY and 0 < sprites <= DTMA_ANY,
         'room, object or sprite count outside the index range')
    need(room < rooms and owner < objects and len(set(arrows)) == 4 and max(arrows) < sprites,
         'shield-arrow binding indices')
    return {'key': (size, gid, ts)}


DTP_HEADER = struct.Struct('<II32sIIQIIIIII16s')


def parse_dtp(data, ctx):
    """roomplan/<game>.dtp (tools/roomplan/build_plan.py, z_roomplan.c RoomPlan_check)."""
    need(len(data) >= DTP_HEADER.size, 'shorter than its header')
    (mg, version, sha, size, gid, ts, tile_max, grid, rooms, scenes, body, checksum,
     builder) = DTP_HEADER.unpack_from(data)
    need(mg == 0x50525444 and version == 3 and tile_max == 256 and grid == 1, 'magic, version or grid')
    need(builder == b'roomplan 3'.ljust(16, b'\0'), 'builder %r', builder)
    need(body == len(data) - 96 and checksum == fnv1a(data[96:]), 'body size or checksum')
    r, seen = Reader(data, 96), set()
    for _ in range(scenes):
        room, sub, tiles, codes, _tile_bytes = r.unpack('HHHHI', 'scene')
        need(room < rooms and (room, sub) not in seen and tiles <= 512, 'scene (%d, %d), %d tiles', room, sub, tiles)
        seen.add((room, sub))
        r.take(4 * tiles, 'tiles')
        r.take(tiles, 'buckets')
        r.pad(4, 'bucket padding')
        r.take(2 * codes, 'codes')
        r.pad(4, 'code padding')
    # The door edges (roomplan_format.h RoomPlanDoor), sorted by room, then their count, the last word.
    need(len(data) - r.at >= 4, 'no door count')
    doors = struct.unpack_from('<I', data, len(data) - 4)[0]
    need(len(data) - r.at - 4 == 16 * doors, '%d door edges in %d bytes', doors, len(data) - r.at - 4)
    last = 0
    for _ in range(doors):
        room, _obj, dest, alarm, test, _var, element, _value = r.unpack('HHHBBiHh', 'door edge')
        need(last <= room < rooms and dest < rooms and alarm < 12 and test < 7 and element < 32000,
             'door edge (%d -> %d, alarm %d, test %d, element %d)', room, dest, alarm, test, element)
        last = room
    r.take(4, 'door count')
    r.end()
    return {'key': (size, gid, ts), 'sha256': sha.hex()}


def parse_dtsp(data, ctx):
    """roomplan/<game>-sfx.dtp (tools/roomplan/build_sfxplan.py, z_utsfx.c UtSfx_check)."""
    need(64 <= len(data) <= 256 * 1024, '%d bytes', len(data))
    mg, version, sha, sounds, rooms, scenes, body, checksum, reserved = struct.unpack_from('<II32sIIIIII', data)
    need(mg == 0x50535444 and version == 2 and reserved == 0, 'magic, version or reserved word')
    need(body == len(data) - 64 and checksum == fnv1a(data[64:]), 'body size or checksum')
    r, last = Reader(data, 64), None
    for _ in range(scenes):
        room, sub, count, first = r.unpack('HHHH', 'scene')
        need(room < rooms and first <= count and (last is None or (room, sub) > last), 'scene (%d, %d)', room, sub)
        last = (room, sub)
        for _ in range(count):
            sound, _kib = r.unpack('HH', 'scene sound')
            need(sound < sounds, 'sound %d of %d', sound, sounds)
    r.end()
    return {'sha256': sha.hex()}


def parse_adpcm(data, ctx):
    """The Old sound pack. Full-image admission uses the independently reviewed encoder receipts."""
    need(len(data) >= 128 and data[:4] == b'DTSP', 'missing DTSP header')
    version, count, size = struct.unpack_from('<III', data, 4)
    sha = data[48:112].decode('ascii')
    need(version == 2 and size == len(data) and 0 < count <= (size - 128) // 28
         and not any(data[112:128]) and re.fullmatch('[a-f0-9]{64}', sha), 'DTSP header')
    table = json.loads((HERE / 'sfxpack-versions.json').read_bytes())
    need((table['schema'], table['game'], table['file']) == (1, 'undertale', 'adpcm-sfx.dtsp'),
         'invalid DTSP release table')
    rows = [row for row in table['packs'] if row['data_sha256'] == sha]
    need(len(rows) == 1 and (size, count, hashlib.sha256(data).hexdigest()) ==
         (rows[0]['size'], rows[0]['sounds'], rows[0]['sha256']), 'DTSP differs from its store receipt')
    return {'sha256': sha}


def parse_asl(data, ctx):
    """audio/<game>.asl (tools/audio/build_lengths.py): each sound's length in seconds."""
    r = Reader(data)
    magic(r, b'ASL1')
    size, n = r.unpack('II')
    need(0 < n <= 4096, 'sound count %d', n)
    for i, v in enumerate(r.unpack('%df' % n, 'lengths')):
        need(math.isfinite(v) and 0 <= v < 3600, 'sound %d length %r', i, v)
    r.end()
    return {'size': size}


# The Options page's enemy in UNDERTALE's loadscreen.bin (tools/aot/loadscreen_art.py ENEMIES and pack_enemy).
# Each entry gives the target, then the frame's exact size
# (width, height), the place's most size, and its top row from the height. Both places hold the small Flowey's 21x21
# frame (his smaller model everywhere).
LOADSCREEN_ENEMIES = ((254, (21, 21), (78, 46), lambda h: (48 - h) // 2),
                      (253, (21, 21), (62, 22), lambda h: 23 - h))
# Provenance: the structure alone lets any pixels through, so the file must also
# be the baker's output from that store's known data.win, by sha256. Both forms are accepted: the two setup
# lines alone (504 B), or after the Options enemy sprites (2288 B). Steam 1.08 and GOG copies give the same bytes.
LOADSCREEN_BAKED = {'605084f343e93bf2ace16d65d834c5c8bacc25832d1299393434b557128a5008',
                    'c60f00f61f270e1bbbc1602ff60d3e176065df2db024a0a24d4b63adb7122093'}
LOADSCREEN_SHA256 = {'steam': LOADSCREEN_BAKED, 'gog': LOADSCREEN_BAKED}


def loadscreen_line(r, expected):
    """A setup line's message: target 255 or 252, 1 bit per pixel, nothing right of its width."""
    target, zero, w, h, zero2 = r.unpack('BBHHH', 'message head')
    need(target == expected and zero == 0 and zero2 == 0 and 0 < w <= 320 and 0 < h <= 64, 'message head')
    rows = (w + 7) // 8
    bits = r.take(rows * h, 'message bits')
    if w % 8:
        need(all(bits[y * rows + rows - 1] & (0xFF >> (w % 8)) == 0 for y in range(h)), 'bits right of the width')
    r.pad(4)


def parse_loadscreen(data, ctx):
    """UNDERTALE's loadscreen.bin: the two setup lines (1 bit per pixel), with or without the two Options enemy
    sprites (5:6:5, column by column) preceding them; the header's last field is the second sprite's offset."""
    need(len(data) <= 65536, '%d bytes', len(data))
    r = Reader(data)
    magic(r, b'DTLS')
    head = r.unpack('HHHHHHBBH')
    if head[1] == 2:
        need(head == (1, 2, 0, 0, 0, 0, 0, 0, 0), 'header %r is not the UNDERTALE setup lines alone', head)
    else:
        need(head[:8] == (1, 4, 0, 0, 0, 0, 0, 0), 'header %r is not the enemy and the setup lines', head)
        for index, (target, size, most, top) in enumerate(LOADSCREEN_ENEMIES):
            if index == 1:
                need(head[8] == r.at, 'the second sprite is at %d, not the head\'s %d', r.at, head[8])
            got, bits, wide, high, row = r.unpack('BBHHH', 'sprite head')
            w, h = wide // 8, high // 2
            need(got == target and bits == 16 and wide == 8 * w and high == 2 * h, 'sprite head %r',
                 (got, bits, wide, high))
            need((w, h) == size and w <= most[0] and h <= most[1] and row == top(h),
                 'sprite %d is %dx%d at row %d, not %dx%d at row %d', target, w, h, row, size[0], size[1], top(size[1]))
            r.take(2 * w * h, 'sprite pixels')
            r.pad(4)
    loadscreen_line(r, 255)
    loadscreen_line(r, 252)
    r.end()
    digest = hashlib.sha256(data).hexdigest()
    need(digest in LOADSCREEN_SHA256.get(ctx['store'], ()),
         'sha256 %s is not the baker\'s output from the known %s data', digest[:16], ctx['store'])
    return {}


def parse_offkill(data, ctx):
    """offkill.bin (tools/aot/offkill.py pack): at most 8 records of object, axis, sign, reach."""
    need(len(data) % 8 == 0 and len(data) <= 64, '%d bytes', len(data))
    r = Reader(data)
    while r.at < len(data):
        obj, axis, sign, _reach = r.unpack('hbbB')
        r.zero(3, 'record padding')
        need(obj >= 0 and axis in (0, 1) and sign in (-1, 1), 'record (%d, %d, %d)', obj, axis, sign)
    return {}


def parse_offdoom(data, ctx):
    """offdoom.bin (tools/aot/offkill.py pack_doomed): at most 4 records of four indices 0..0x7FFF."""
    need(len(data) % 8 == 0 and len(data) <= 32, '%d bytes', len(data))
    r = Reader(data)
    while r.at < len(data):
        need(all(v >= 0 for v in r.unpack('4h')), 'negative index')
    return {}


def parse_textcase(data, ctx):
    """textcase.bin (tools/aot/textcase.py table, z_textcase.c): a switch's first case per constant."""
    need(ctx['model'] == 'o3ds', 'only UNDERTALE Old carries it')
    r = Reader(data)
    _code, length, span, _hash, count = r.unpack('5I')
    need(0 < count <= 512 and 12 <= span <= length and len(data) == 20 + 4 * count, 'head (%d cases, span %d)',
         count, span)
    last = None
    for _ in range(count):
        const, addr = r.unpack('hH', 'case')
        need((last is None or const > last) and 4 * addr < length, 'case %d at %d', const, addr)
        last = const
    r.end()
    return {}


# --- text --------------------------------------------------------------------------------------------------------

def source_file(ctx, rel):
    path = Path(ctx['source']) / rel
    need(path.is_file(), 'the source tree has no %s', rel)
    return path.read_bytes()


def same_as(*rels):
    def check(data, ctx):
        want = b"".join(source_file(ctx, rel) for rel in rels)
        need(data == want, 'not the bytes the source tree gives (%s)', ' + '.join(rels))
        return {'text': True}
    check.__name__ = 'a copy of ' + ' + '.join(rels)
    return check


def parse_empty(data, ctx):
    """bench_scenes.txt and bench-supplement.txt: empty. The scene scripts they are made from (platform/3ds/bench/
    undertale.txt, sweep_undertale.txt, coverage_undertale.txt) are private: the source export leaves them out, so a
    prebuilt arm is built with the publish word, which packs both lists empty (CMakeLists.txt)."""
    need(data == b'', 'not empty (%d bytes): a prebuilt arm is built with the publish word', len(data))
    return {'text': True}


parse_empty.__name__ = 'empty (publish)'
REQUIRED_EMPTY = ('bench-supplement.txt', 'bench_scenes.txt')
UNDERTALE_REQUIRED = (*REQUIRED_EMPTY, 'layout/undertale.dtma')


def parse_credits(data, ctx):
    """credits.txt (tools/aot/credits.py credits and finish): the game's short credits (colour letter Y or W and a
    printable line each, or a gap), three gaps, the port's credits from the source tree's credits-port.txt (UNDERTALE:
    H yellow, N white, D left out), then END_GAP (8) gaps; no gap at the start."""
    port = []
    for line in source_file(ctx, 'docs/release/credits-port.txt').decode('utf-8').splitlines():
        if line.startswith('#'):
            continue
        need(line == '' or line[0] in 'HND', 'credits-port.txt line %r', line)
        if line[:1] != 'D':
            port.append('' if not line else ('Y' if line[0] == 'H' else 'W') + line[1:])
    while port and not port[-1]:
        port.pop()
    try:
        text = data.decode('utf-8')
    except UnicodeDecodeError as exc:
        raise Bad('not UTF-8: %s' % exc)
    alone = port[next((i for i, line in enumerate(port) if line), len(port)):]
    if text == '\n'.join(alone) + '\n' * 9:
        return {'text': True}   # built without game data: the port's credits only
    tail = '\n\n\n\n' + '\n'.join(port) + '\n' * 9
    need(text.endswith(tail), 'does not end with three gaps, the port\'s credits and END_GAP')
    lines = text[:len(text) - len(tail)].split('\n')
    need(lines[0] != '' and len(lines) <= 400, 'the game\'s credits start with a gap or run %d lines', len(lines))
    for line in lines:
        need(line == '' or (line[0] in 'YW' and 1 < len(line) <= 61 and line[1:].isprintable()),
             'game credits line %r', line)
    return {'text': True}


def legal_contract(ctx):
    import json
    contract = json.loads(source_file(ctx, 'docs/release/build-contract.json'))
    return contract['legal_columns'], contract['legal_lines']


def legal_sources(ctx):
    member = 'THIRD_PARTY_NOTICES'
    if ctx.get('game') == 'deltarune':
        return {'LICENSE': source_file(ctx, 'LICENSE'), member: source_file(ctx, member)}
    notices = 'tools/release/templates/THIRD_PARTY_NOTICES-undertale.txt'
    root = Path(ctx['source'])
    if not (root / notices).is_file():
        from check_release import read_manifest_sources

        mapped = read_manifest_sources(root / 'tools/release/manifest-ut.txt')
        need(mapped.get(member) == notices, 'the UNDERTALE manifest does not map %s', member)
        notices = member
    return {'LICENSE': source_file(ctx, 'LICENSE'), member: source_file(ctx, notices)}


def prepare_legal():
    sys.path.insert(0, str(HERE))
    try:
        import prepare_legal as pl
    finally:
        sys.path.pop(0)
    return pl


def legal_text(name):
    def check(data, ctx):
        need(data == legal_sources(ctx)[name], 'not the source tree\'s %s', name)
        return {'text': True}
    check.__name__ = 'the source tree\'s ' + name
    return check


def legal_pages(name):
    def check(data, ctx):
        need(data[:4] == b'LGL1', 'magic is not LGL1')
        columns, lines = legal_contract(ctx)
        need(data == prepare_legal().paginate(legal_sources(ctx)[name], columns, lines),
             'not prepare_legal.paginate of the source tree\'s %s', name)
        return {}
    check.__name__ = 'the pages of the source tree\'s ' + name
    return check


def parse_lgrz(data, ctx):
    """legal/READER.lgrz (prepare_legal.py pack_records): rebuilt from the source tree and compared, then each zlib
    block inflated and compared with its slice."""
    need(data[:4] == b'NSP1', 'magic is not NSP1')
    pl = prepare_legal()
    columns, lines = legal_contract(ctx)
    src = legal_sources(ctx)
    pages = [pl.paginate(src[n], columns, lines) for n in ('LICENSE', 'THIRD_PARTY_NOTICES')]
    need(data == pl.pack_records(pages), 'not prepare_legal.pack_records of the source tree\'s legal pages')
    return {'zlib_rebuilt': True}


COMPOSER_LAYOUT_REV = 19
COMPOSER_HEADER = struct.Struct('<6IQ6II2HI')
COMPOSER_DIRECTORY = struct.Struct('<2H2I')
COMPOSER_ENTRANT = struct.Struct('<3H4BH3f')
COMPOSER_PACK = 'layout/undertale.cpk'


def composer_body_offset(data, at, directory, rooms, objects, sites, features, features2, features3, flags, creates):
    """Read the tables between the directory and the first scene, in compose_pack.py writer order. creates: the
    ComposePackCreate rows (object, creator, site, reserved). Returns where the tables end and each site object's typed
    identity (composer_scene_sha256 reads it), every site from objects to objects + sites - 1 exactly once."""
    def words(count):
        nonlocal at
        need(at + 4 * count <= len(data), 'truncated composer directory extension')
        result = struct.unpack_from(f'<{count}I', data, at)
        at += 4 * count
        return result

    def rows(layout, count):
        nonlocal at
        size = struct.calcsize(layout)
        need(at + size * count <= len(data), 'truncated composer directory extension')
        result = struct.iter_unpack(layout, data[at:at + size * count])
        at += size * count
        return result

    def bits(count):
        nonlocal at
        size = (count + 31) // 32 * 4
        need(at + size <= len(data), 'truncated composer directory extension')
        result = int.from_bytes(data[at:at + size], 'little')
        at += size
        return result

    need(bool(features & 0x200000) == bool(features & 0x400000), 'incomplete composer draw-site features')
    scoped, drawn = [], set()   # the draw rows' own site objects (a row whose site is its object is none), their objects
    identity = {}
    if features & 0x200000:  # DRAW_SITES
        count, = words(1)
        need(count, 'empty composer draw-site table')
        previous = (-1, -1, -1)
        for code, offset, obj, site in rows('<2I2H', count):
            need(obj < objects and site < objects + sites and not offset % 4 and code != 0xffffffff
                 and (obj, code, offset) > previous, 'invalid composer draw-site row')
            previous = (obj, code, offset)
            drawn.add(obj)
            if site != obj:
                scoped.append(site)
                identity[site] = b'DS' + struct.pack('<H2I', obj, code, offset)
    if features & 0x800000:  # DRAWN_EXTENTS
        count, = words(1)
        need(count, 'empty composer extent table')
        previous = -1
        for obj, left, right, below in rows('<4H', count):
            need(previous < obj < objects and max(left, right, below) <= 1024, 'invalid composer extent row')
            previous = obj
    if features & 0x4000000:  # HAZARD_ANSWERS
        count, = words(1)
        total = objects + sites
        known = bits(total)
        need(0 < count < 0xffff and 0 < known and known.bit_length() <= total, 'invalid composer hazard header')
        indices = [value for (value,) in rows('<H', len(directory) + len(directory) % 2)]
        need(len(directory) % 2 == 0 or indices.pop() == 0, 'invalid composer hazard index padding')
        used = set()
        for index, (_, _, _, length) in zip(indices, directory):
            if index != 0xffff:
                need(length and index < count and index <= len(used), 'invalid composer hazard set index')
                used.add(index)
        need(len(used) == count, 'unused composer hazard set')
        rank = bin(known).count('1')
        seen, union = set(), 0
        for _ in range(count):
            mask = bits(rank)
            need(0 < mask and mask.bit_length() <= rank and mask not in seen, 'invalid composer hazard set')
            seen.add(mask)
            union |= mask
        need(union == (1 << rank) - 1, 'incomplete composer hazard sets')
    if features2 & 128:  # OPAQUE_READ_TEXELS
        count, = words(1)
        need(features2 & 64 and 0 < count <= 64, 'invalid composer opaque-item header')
        words(8)  # SHA-256 of the input
        items = words(count)
        need(items == tuple(sorted(set(items))) and items[-1] <= 0xffff, 'invalid composer opaque-item indices')
    if features2 & 4096:  # ENTRY_ROOMS
        masks = words((rooms + 31) // 32)
        need(any(masks) and (rooms % 32 == 0 or masks[-1].bit_length() <= rooms % 32),
             'invalid composer entry rooms')
    ats = 0
    if flags & COMPOSER_PACK_CREATE_AT:  # after the entry rooms
        ats, = words(1)
        need(ats and len(scoped) + ats <= sites, 'empty composer create-at table')
    # Compose_openPack's site objects, in three runs: the create rows' (created_by pairs), one for each create-at row
    # in its order, then the scoped draw rows'. A site object is one run's: no create-at site is a pair's or a draw
    # row's, and an object with a draw row has no create or create-at row (one index kept with an instance).
    first = objects + sites - len(scoped) - ats
    paired, creators = {}, {}
    for obj, creator, site, _ in creates:
        need(objects <= site < first and paired.setdefault(site, obj) == obj and obj not in drawn,
             'invalid composer create row')
        creators.setdefault(site, []).append(creator)
    need(len(paired) == first - objects, 'invalid composer create row')
    for site, rows_of in creators.items():   # creators ascend: the rows ascend by (object, creator)
        identity[site] = b'CB' + struct.pack(f'<2H{len(rows_of)}H', paired[site], len(rows_of), *rows_of)
    previous = (-1, -1, -1)
    for i, (code, offset, obj, site, row_flags, reserved) in enumerate(rows('<2I4H', ats)):
        need(obj < objects and obj not in drawn and site == first + i and offset and not offset % 4
             and code != 0xffffffff and not row_flags & ~1 and not reserved and (obj, code, offset) > previous,
             'invalid composer create-at row')
        previous = (obj, code, offset)
        identity[site] = b'CA' + struct.pack('<H2IH', obj, code, offset, row_flags)
    need(scoped == list(range(first + ats, objects + sites)), 'invalid composer draw-site row')
    if features3 & COMPOSE_FEATURE3_ENTRY_PROJECT:
        count, = words(1)
        need(1 <= count <= 64, 'invalid composer entrant count')
        scopes = {}
        previous = (-1, -1, -1)
        for room, group, obj, mode, scope, exit_kind, steps, reserved, ink, reach, dy in rows(COMPOSER_ENTRANT.format, count):
            key = (room, group, obj)
            need(previous < key and room < rooms and obj < objects, 'invalid composer entrant key %s', key)
            previous = key
            # Strict open bounds also reject nonfinite floats. A uses only exitDy (top extent).
            need(not reserved and 2 <= steps <= 250 and -1024 < dy < 1024
                 and ((mode == 1 and exit_kind == ink == reach == 0)
                      or (mode == 2 and exit_kind <= 1 and 0 < ink < 1024 and -4096 < reach < 4096)),
                 'invalid composer entrant operands at %s', key)
            scopes[room, group] = max(scope, scopes.get((room, group), 0))
        # One row covers all stages. Checking the greatest referenced slot checks every row.
        found = set()
        for room, group, offset, length in directory:
            scene = (room, group)
            if length and scene in scopes:
                need(length >= 44 and offset + length <= len(data), 'bad composer entrant scene extent')
                probes = data[offset + 20]
                need(scopes[scene] < probes <= 64 and 44 + probes * 44 <= length,
                     'invalid composer entrant scope in %s', scene)
                found.add(scene)
        need(found == scopes.keys(), 'composer entrant without a body')
    return at, identity


def composer_scene_sha256(body, objects, identity):
    """The pin digest of one scene stage body: its bytes with each object key that names a site object replaced by
    that site's typed identity from the pack's own validated tables (composer_body_offset). A site object's number
    is only its place in those tables, so a pack that adds an unrelated site renumbers it without changing what it
    means; the identity is what the composer resolves at run time (Compose_siteObject, Compose_siteObjectAt,
    Compose_drawSite): created by, the writer and every creator its rows name; created at or drawn at, the object
    and the exact call (code entry, byte after the call; and a create-at row's flags).
    The keys are the fields compose_pack.h declares as object indices in the blob: an INSTANCE, VAR or PRESS probe's
    object, each set's members and each ComposePackObject's object (observer readers are data objects: the composer
    refuses a site there). A key below `objects` is a data object and stays as it is. Every other byte stays too,
    in place: record order and counts, chains, resolvers, the ext block. The digest takes the body's length, the
    body with each replaced key written as 0xffff, then for each replaced key its offset, identity length and
    identity, in offset order."""
    def pad(n):
        return (n + 3) & ~3

    need(len(body) >= 44, 'truncated composer scene')
    probes, observers, templates, placements, _, rows, resolvers, chains, objs, sets = struct.unpack_from(
        '<6B4H', body, 20)
    ext, = struct.unpack_from('<I', body, 36)
    need(len(body) >= 44 + 44 * probes, 'truncated composer scene probes')
    keys = [44 + 44 * i + 2 for i in range(probes) if body[44 + 44 * i] in (1, 5, 10)]   # INSTANCE, VAR, PRESS
    at = pad(pad(pad(pad(pad(44 + 44 * probes + 8 * rows) + 24 * templates) + 4 * placements) + 32 * resolvers)
             + 8 * observers)
    at = pad(at + 2 * chains)
    need(at + 2 * sets <= len(body), 'truncated composer scene sets')
    k = 0
    while k < sets:
        count, = struct.unpack_from('<H', body, at + 2 * k)
        need(k + 1 + count <= sets, 'composer scene set runs past its table')
        keys += [at + 2 * (k + 1 + j) for j in range(count)]
        k += 1 + count
    at = pad(at + 2 * sets)
    keys += [at + 4 * i for i in range(objs)]
    need(at + 4 * objs <= (ext or len(body)) <= len(body), 'composer scene object table runs past its body')
    masked, names = bytearray(body), []
    for key in keys:
        value, = struct.unpack_from('<H', body, key)
        if value >= objects:
            site = identity.get(value)
            need(site is not None, 'composer scene key %d at +0x%x names no site object', value, key)
            struct.pack_into('<H', masked, key, 0xffff)
            names.append(struct.pack('<IH', key, len(site)) + site)
    return hashlib.sha256(struct.pack('<I', len(body)) + bytes(masked) + b''.join(names)).hexdigest()


COMPOSER_FEATURE2_LINGER_STEP = 0x2000
COMPOSER_FEATURE2_LINGER_BELOW = 0x4000   # a copy past PC row 240 (compose_pack.h COMPOSE_FEATURE2_LINGER_BELOW)
COMPOSER_FEATURE2_LINGER_LAW = 0x8000   # G60/G68's sun copies under their stock law (compose_pack.h COMPOSE_FEATURE2_LINGER_LAW)
COMPOSER_FEATURE2_KNOWN = 0xffff
COMPOSE_FEATURE3_NATIVE_STRIKE = 0x00000001
COMPOSE_FEATURE3_ENTRY_PROJECT = 0x00000002
COMPOSE_FEATURE3_PROBE_ALPHA = 0x00000004
COMPOSE_FEATURES3_KNOWN = COMPOSE_FEATURE3_NATIVE_STRIKE | COMPOSE_FEATURE3_ENTRY_PROJECT | COMPOSE_FEATURE3_PROBE_ALPHA
# The header flags' low half: COMPOSE_PACK_FIXTURE (1) is never a release pack's; COMPOSE_PACK_CREATE_AT (2, the
# caption writers) adds the create-at rows. Every other low bit is a bad header.
COMPOSER_PACK_CREATE_AT = 2
COMPOSER_EXTEND_LINGER, COMPOSER_EXTEND_LINGER_STEP, COMPOSER_EXTEND_LINGER_BELOW = 0x80, 0x20, 0x10
COMPOSER_EXTEND_LINGER_LAW = 0x08
# Whole scenes (room, group) with past-PC-row-240 copies: So Sorry's papers and Omega Flowey's X stars.
# G100 is admitted separately below: only the Friends finale stage, not the Asgore fight.
COMPOSER_PAST_240_SCENES = frozenset({(306, 140), (294, 0xffff)})
COMPOSER_LAW_SCENES = ((306, 60), (306, 68))   # battle room, Knight Knight alone and with Madjick
COMPOSER_LAW_NUMBERS = 4   # compose_pack.h COMPOSE_LAW_NUMBERS: cos and sin of the turn, speed and scale a Step
COMPOSER_MAX_NUMBERS = 64   # compose_pack.h COMPOSE_MAX_NUMBERS (compose.c extOk)
COMPOSER_LAW_UNIT = struct.unpack('<f', struct.pack('<f', 1e-4))[0]   # compose.c riserSceneLaw's 1e-4f
COMPOSER_STEP_STORES = {
    (62921978, 864738521, 1510935285): 'steam',
    (62951906, 864738521, 1510950063): 'gog',
}
# The release writer emits the same battle room/G80 stage-0 body for both store keys (UT.G80.landed-shot-ghost's
# declared row and its stream variant, the heartshot object chain and the selector/phase tables that give them their
# meaning). composer_step_g80_sha256 digests that body as composer_scene_sha256 does: a site object's key counts as
# what it resolves to (Mettaton's intro writers, each with its creator), not as its number, so an unrelated fight's
# new create row (G22, G135) that renumbers them keeps the digest, and a key that names another writer, creator or
# call changes it. The body has no hand-edited pin here: before
# publication, regenerate_prebuilt_policy.py --stack-on holds it to the producer's declaration (unchanged
# from the base's measured body, or the declared digest with 306:80:0 a declared scene); after publication, the
# romfs-pins.json and prebuilt-policy rows pin the whole pack's bytes.
COMPOSER_STEP_SCENE = (306, 80)
COMPOSER_NATIVE_STRIKE_SCENE = (306, 255)
COMPOSER_RESOLVER_RAW = struct.Struct('<2I12Bf4BI')
# compose_pack.h COMPOSE_FEATURE3_PROBE_ALPHA: a RAMP probe (kind 11) and the
# templates on its channel (COMPOSE_CHANNEL_PROBE, 3; the ramp's place among the scene's in bits 5-7) fade the Hyper
# Goner SOUL out of its Bottom box and into Top in the black. Admitted only in battle room/G255 stage 0, for the two
# declared ramps: both read the same after-Step alarm 8 on data object 570 for these two store keys.
COMPOSER_PROBE_ALPHA_SCENE = (306, 255)
COMPOSER_PROBE_ALPHA_OBJECT = 570
COMPOSER_PROBE_ALPHA_RAMPS = ((24.0, 30.0), (3.0, 1.0))
COMPOSER_PROBE_KINDS = 12   # compose.h COMPOSE_PROBE_KINDS: RAMP is 11
# Measured on the two release packs with the Hyper Goner SOUL's fade (UT.G255.hg-soul-out and hg-soul-onset).
# The authored strike and object 589's first effective strike retain their operands and resolved placements.
COMPOSER_STRIKE_G255_SHA256 = dict.fromkeys(
    ('steam', 'gog'), '7b7b2eaec4703ef01f133514d3e12b99ab63454298af18680b821096d8e59a1a')


def composer_tables(data):
    """The header, directory and tables before the first scene, checked as Compose_openPack checks them: (the header's
    fields, the directory rows, where the tables end, each site object's typed identity)."""
    tables = _composer_tables(data)
    head, directory, end, _ = tables
    if refusal := _unknown_composer_features(head[13] >> 16, head[16]):
        # A malformed directory (including a rev17 directory at 64) is not a newer capability.
        for _ in _composer_scene_frames(data, directory, head[7], end):
            pass
        raise refusal
    return tables


def _composer_tables(data):
    need(len(data) >= COMPOSER_HEADER.size, 'truncated composer header')
    head = COMPOSER_HEADER.unpack_from(data)
    (magic, schema, features, length, size, game, stamp, rooms, objects, _, probes_version, scenes,
     checksum, flags, creates, sites, features3) = head
    features2 = flags >> 16
    table_end = COMPOSER_HEADER.size + scenes * COMPOSER_DIRECTORY.size
    body_start = table_end + creates * 8
    need(magic == 0x50435444 and schema == (COMPOSER_LAYOUT_REV << 16 | 4) and probes_version == 1
         and length == len(data) and not length % 4 and not flags & 0xffff & ~COMPOSER_PACK_CREATE_AT
         and 0 < rooms <= 0xffff and 0 < objects and objects + sites <= 8192 and scenes and body_start < length,
         'bad composer header or directory size')
    need(checksum == fnv1a(data[:52] + bytes(4) + data[56:]), 'bad composer checksum')
    directory = tuple(COMPOSER_DIRECTORY.iter_unpack(data[COMPOSER_HEADER.size:table_end]))
    created_by = list(struct.iter_unpack('<4H', data[table_end:body_start]))
    # Compose_openPack's own checks of each created-by row: both objects the data's, reserved 0, rows ascending by
    # (object, creator) with each pair once (its lookup is a binary search on that key).
    need(all(obj < objects and creator < objects and not reserved for obj, creator, _, reserved in created_by)
         and all(a[:2] < b[:2] for a, b in zip(created_by, created_by[1:])), 'invalid composer create row')
    end, identity = composer_body_offset(data, body_start, directory, rooms, objects, sites, features, features2,
                                         features3, flags, created_by)
    return head, directory, end, identity


def _unknown_composer_features(features2, features3):
    unknown2 = features2 & ~COMPOSER_FEATURE2_KNOWN
    unknown3 = features3 & ~COMPOSE_FEATURES3_KNOWN
    if unknown2 or unknown3:
        return UnsupportedComposerFeatures(
            f'unknown composer features2 bits 0x{unknown2:x}, features3 bits 0x{unknown3:x}')


def composer_step_g80_sha256(data):
    """The digest of a pack's battle room/G80 stage-0 body (composer_scene_sha256, the comment at COMPOSER_STEP_SCENE).
    Reads the header and tables only, so a lab pack (which parse_composer may refuse elsewhere) gives its digest too."""
    head, directory, _, identity = composer_tables(data)
    bodies = [data[at:at + size] for room, group, at, size in directory if (room, group) == COMPOSER_STEP_SCENE and size]
    need(bodies, 'composer pack has no battle room/G80 body')
    return composer_scene_sha256(bodies[0], head[8], identity)

def _composer_law_tables(data, offset, length):
    """Chain and object table offsets and counts, then the end of the scene's arrays (all offsets scene-relative)."""
    pad4 = lambda n: (n + 3) & ~3
    flags = data[offset + 4]
    probes, observers, templates, placements, _, rows, resolvers = struct.unpack_from('<6BH', data, offset + 20)
    chains, objects, sets = struct.unpack_from('<3H', data, offset + 28)
    watched = 44 + probes * 44 + rows * 8 + templates * 24 + placements * 4 + resolvers * 32
    chain_at = watched + observers * 8
    object_at = chain_at + pad4(chains * 2) + pad4(sets * 2)
    end = object_at + objects * 4
    if flags & 64:   # COMPOSE_SCENE_PLANE_DX: int16 dx per template
        end += pad4(2 * templates)
    if chain_at <= length and any(data[offset + watched + 8 * i + 3] & 2 for i in range(observers)):   # OBSERVER_WHEN
        end += observers * 4
    return chain_at, chains, object_at, objects, end


def _check_composer_law_chains(data, offset, length, resolver_at, resolvers):
    chain_at, chains, object_at, objects, end = _composer_law_tables(data, offset, length)
    need(end <= length, 'composer stock-law scene arrays run past its body')
    found = False
    for i in range(objects):
        _, chain = struct.unpack_from('<2H', data, offset + object_at + 4 * i)
        need(chain < chains, 'composer stock-law scene object chain runs past its table')
        head, = struct.unpack_from('<H', data, offset + chain_at + 2 * chain)
        count = head >> 8
        need(count <= 6 and chain + 1 + count <= chains, 'composer stock-law scene chain runs past its table')
        lingers, law = 0, False
        for j in range(count):
            row, = struct.unpack_from('<H', data, offset + chain_at + 2 * (chain + 1 + j))
            need(row < resolvers, 'composer stock-law scene chain names a nonexistent resolver')
            extend = data[resolver_at + 32 * row + 19]
            lingers += bool(extend & COMPOSER_EXTEND_LINGER)
            law |= bool(extend & COMPOSER_EXTEND_LINGER_LAW)
        need(not law or lingers == 1, 'composer stock-law chain has more than one lingering resolver')
        found |= law
    need(found, 'composer stock-law linger not on an object chain')


def _composer_ext_numbers(data, offset, length, what, missing):
    """The scene's ext numbers as the composer reads them (compose.c sceneArrays, extOk): the scene's arrays end where
    its ext block starts, and the block's tables fill the blob to its end; the block is no `while` block alone; no
    number is NaN. `what` names the row form a refusal is for, `missing` what a scene with no ext block lacks."""
    end = _composer_law_tables(data, offset, length)[-1]
    ext, = struct.unpack_from('<I', data, offset + 36)
    need(ext and ext == end and end <= length and length - end >= 16,
         what + ' in a scene with no ' + missing + ' (no ext block where its arrays end)')
    phases, nodes, rules, holds, numbers = struct.unpack_from('<5B', data, offset + end)
    tests, while_only = data[offset + end + 13], data[offset + end + 15]
    first = end + 16 + phases * 16 + nodes * 4 + rules * 8 + holds * 8
    need(first + numbers * 4 + tests * 8 == length, what + ' scene whose ext tables do not fill it')
    # compose.c extOk's ceilings (COMPOSE_MAX_PHASES 16, _NODES 64, _RULES 64, _HOLDS 8, _NUMBERS 64) and its NaN test
    need(1 <= phases <= 16 and nodes <= 64 and rules <= 64 and holds <= 8 and numbers <= COMPOSER_MAX_NUMBERS,
         what + ' scene whose ext counts pass the composer\'s ceilings')
    need(not while_only, what + ' in a scene whose ext block is a while block alone')
    values = struct.unpack_from('<%df' % numbers, data, offset + first)
    need(not any(math.isnan(v) for v in values), what + ' scene with a NaN number')
    return values


def composer_probe_alpha(data, offset, length):
    """The declared G255 alarm slot and per-resolver ramp slot, endpoints, predicate node and placements.
    Ordinary scenes return None. The zero-piece trace proof uses the same validated operands as release admission.
    """
    probes, _, templates, places, _, rows, resolvers = struct.unpack_from('<6BH', data, offset + 20)
    probe_at = offset + 44
    kinds = data[probe_at:probe_at + 44 * probes:44]
    need(all(k < COMPOSER_PROBE_KINDS for k in kinds), 'composer probe of an unknown kind')
    ramps = [i for i, k in enumerate(kinds) if k == 11]
    template_at = probe_at + 44 * probes + rows * 8
    place_at = template_at + templates * 24
    channels = data[template_at + 11:place_at:24]
    named = {i: c >> 5 for i, c in enumerate(channels) if c & 3 == 3}
    if not ramps and not named:
        return None
    need(len(ramps) == len(COMPOSER_PROBE_ALPHA_RAMPS), 'composer probe alpha with %d ramps, not the declared %d',
         len(ramps), len(COMPOSER_PROBE_ALPHA_RAMPS))
    values = _composer_ext_numbers(data, offset, length, 'composer probe alpha', 'ramp numbers')
    ext, = struct.unpack_from('<I', data, offset + 36)
    nodes = data[offset + ext + 1]
    test_at, source = 0, None
    for i, kind in enumerate(kinds):
        p = probe_at + 44 * i
        if kind in (6, 8, 9):   # GLATCH, COND and ROWS own successive runs of tests (compose.c sceneOk)
            steps = data[p + 30]
            test_at += steps & 0x3f if kind == 9 else steps
        if kind != 11:
            continue
        anchor, obj = data[p + 1], struct.unpack_from('<H', data, p + 2)[0]
        prev, speed, steps, latched = data[p + 28:p + 32]
        at_least, sample, index_probe, first, index = struct.unpack_from('<fBBHi', data, p + 32)
        need(anchor == 0 and obj == 0 and speed == 0 and steps == 0 and at_least == 0.0 and sample == 0
             and index_probe == 0xff and index == -1, 'composer ramp %d has fields of another kind', i)
        need(first == test_at, 'composer ramp %d has an invalid test cursor', i)
        q = probe_at + 44 * prev
        need(prev < i and kinds[prev] == 1 and data[q + 1] == 8 and data[q + 36] == 0,
             'composer ramp %d reads no earlier alarm sampled with the frame', i)
        need(struct.unpack_from('<H', data, q + 2)[0] == COMPOSER_PROBE_ALPHA_OBJECT and data[q + 37] == 0xff
             and struct.unpack_from('<i', data, q + 40)[0] == 8 and (source is None or source == prev),
             'composer ramp %d does not read the declared alarm 8 sample', i)
        source = prev
        endpoints = COMPOSER_PROBE_ALPHA_RAMPS[ramps.index(i)]
        need(tuple(values[latched:latched + 2]) == endpoints, 'composer ramp %d is not the declared %r', i, endpoints)
    for i, ramp in named.items():
        panel, op = data[template_at + 24 * i:template_at + 24 * i + 2]
        channel = channels[i]
        need(not channel & 0x1c and ramp < len(ramps) and op == 0 and panel < 2,
             'composer probe-channel template with an invalid channel 0x%x, op %d or panel %d', channel, op, panel)
        need(ramp != 1 or panel == 0, 'composer fade-in template is not on Top')
    need(set(named.values()) == {0, 1}, 'composer ramp named by no template')
    # The fade-out's arena can carry a clipped Top continuation; the Bottom HUD piece must use the out ramp.
    need(any(ramp == 0 and data[template_at + 24 * i] == 1 for i, ramp in named.items()),
         'composer fade-out has no Bottom template')
    placements = tuple(struct.unpack_from('<HBB', data, place_at + 4 * i) for i in range(places))
    by_place = {}
    for i, (first, count, _) in enumerate(placements):
        need(first + count <= templates, 'composer probe alpha placement outside its templates')
        channels = {named.get(j) for j in range(first, first + count)}
        if channels - {None}:
            need(len(channels) == 1, 'composer probe alpha placement mixes ramp and other templates')
            by_place[i], = channels
    need(data[offset + 18] not in by_place, 'composer probe alpha on the default placement')
    out = {}
    for i in range(resolvers):
        at = place_at + 4 * places + 32 * i
        kind, flags, when = data[at + 8:at + 11]
        n = (4 if flags & 16 else 3) if kind == 2 else 2 if kind in (1, 3) else 1
        branches = {p for p in data[at + 12:at + 12 + n] if p != 0xff}
        stays = {placements[p][2] for p in branches if p < places and placements[p][2]}
        choices = branches | stays
        if not choices.intersection(by_place):
            continue
        # FIXED fade-in, CALL_BOUNDS fade-out. No ordinary, retained, strike or mixed branch may borrow a ramp.
        ramp = 1 if kind == 0 else 0
        need(kind in (0, 2) and flags & 32 and when < nodes and not data[at + 18] and not data[at + 19]
             and all(by_place.get(p) == ramp for p in choices), 'composer ramp on a wrong or mixed resolver')
        out[i] = (ramps[ramp], COMPOSER_PROBE_ALPHA_RAMPS[ramp], when, choices)
    need({entry[0] for entry in out.values()} == set(ramps), 'composer ramp named by no matching resolver')
    return source, out


def composer_law_numbers(data, offset, length, at):
    """A stock-law row's four numbers, as the composer reads them (compose.c sceneArrays, then riserSceneLaw): the
    scene's ext numbers (_composer_ext_numbers); the row's fromProbe is not COMPOSE_PACK_NONE (an excursion's) and its
    toProbe indexes four whole numbers there: a turn's cosine and sine (within 1e-4 of a unit vector), a speed and a
    growth within [-64, 64]. Any pack the composer refuses for its law row is refused here. `at` is the row's offset in
    `data`."""
    values = _composer_ext_numbers(data, offset, length, 'composer stock-law linger', 'law numbers')
    numbers = len(values)
    from_probe, to_probe = data[at + 24], data[at + 25]
    need(from_probe != 0xff, 'composer stock-law linger on an excursion row')
    need(from_probe < 128, 'composer stock-law linger with an invalid source field')
    need(to_probe + COMPOSER_LAW_NUMBERS <= numbers, 'composer stock-law linger numbers past the scene\'s')
    cos, sin, speed, scale = values[to_probe:to_probe + COMPOSER_LAW_NUMBERS]
    unit = composer_law_unit(cos, sin) if math.isfinite(cos) and math.isfinite(sin) else math.inf
    need(-COMPOSER_LAW_UNIT < unit < COMPOSER_LAW_UNIT and -64.0 <= speed <= 64.0 and -64.0 <= scale <= 64.0,
         'composer stock-law linger numbers are no turn, speed and growth')
    return cos, sin, speed, scale


def binary32(q):
    """The binary32 nearest the rational q, ties to even (an IEEE float operation's rounding); +-inf past the range."""
    q = Fraction(q)
    try:
        c = struct.unpack('<f', struct.pack('<f', float(q)))[0]
    except OverflowError:
        return math.copysign(math.inf, q)
    bits = struct.unpack('<I', struct.pack('<f', c))[0]
    near = [struct.unpack('<f', struct.pack('<I', b & 0xffffffff))[0] for b in (bits - 1, bits, bits + 1)]
    near = [v for v in near if math.isfinite(v)]
    return min(near, key=lambda v: (abs(Fraction(v) - q), struct.unpack('<I', struct.pack('<f', v))[0] & 1))


def composer_law_unit(cos, sin):
    """compose.c riserSceneLaw's `n[0] * n[0] + n[1] * n[1] - 1.0f` in binary32, each operation rounded as the composer's
    float arithmetic rounds it (no contraction, FLT_EVAL_METHOD 0), for finite cos and sin."""
    square = lambda v: binary32(Fraction(v) * Fraction(v))
    a, b = square(cos), square(sin)
    if not (math.isfinite(a) and math.isfinite(b)):
        return math.inf
    total = binary32(Fraction(a) + Fraction(b))
    return binary32(Fraction(total) - 1) if math.isfinite(total) else math.inf


def _composer_scene_frames(data, directory, rooms, next_body):
    """Validate framing independently of feature-specific scene semantics."""
    first = next_body
    previous, stage, previous_has_body = (-1, -1), 0, False
    for index, (room, group, offset, length) in enumerate(directory):
        scene = room, group
        need((room < rooms or room == 0xffff) and scene >= previous, 'bad composer scene order or room at row %d', index)
        stage = stage + 1 if scene == previous else 0
        if stage:
            need(previous_has_body and length, 'bad composer stage run at row %d', index)
        previous, previous_has_body = scene, bool(length)
        if group in (0xfffd, 0xfffe):
            need(room == 0xffff and not stage, 'bad composer entry row %d', index)
        if length:
            need(offset == next_body and not offset % 4 and not length % 4
                 and length >= 44 and offset + length <= len(data), 'bad composer scene extent at row %d', index)
            next_body = offset + length
            need(struct.unpack_from('<2H', data, offset) == scene and data[offset + 35] == stage,
                 'bad composer scene identity or stage at row %d', index)
        else:
            need(not offset, 'bad composer fallback row %d', index)
        yield scene, offset, length, stage
    need(next_body == len(data) and next_body > first, 'composer pack has no scene body or bytes after the last scene')


def parse_composer(data, ctx):
    """Read layout 19 (compose_pack.h), including the resolver tables in each scene stage."""
    (_, _, _, _, size, game, stamp, rooms, objects, _, _, _, _, flags, _, _, features3), directory, first, identity = \
        _composer_tables(data)
    features2 = flags >> 16
    entry = below = False
    key = (size, game, stamp)
    if features3 & COMPOSE_FEATURE3_PROBE_ALPHA:
        need(objects > COMPOSER_PROBE_ALPHA_OBJECT, 'composer probe alpha alarm object is outside its data')
    if features3 & COMPOSE_FEATURE3_ENTRY_PROJECT:
        store = COMPOSER_STEP_STORES.get(key)
        need(store is not None and ctx.get('store', store) == store, 'composer entrant has an unapproved store key')
    step_feature = bool(features2 & COMPOSER_FEATURE2_LINGER_STEP)
    step_scene = False
    past_feature = bool(features2 & COMPOSER_FEATURE2_LINGER_BELOW)
    past_scene = False
    law_feature = bool(features2 & COMPOSER_FEATURE2_LINGER_LAW)
    law_chained = False
    strike_feature = bool(features3 & COMPOSE_FEATURE3_NATIVE_STRIKE)
    strike_scene = False
    alpha_feature = bool(features3 & COMPOSE_FEATURE3_PROBE_ALPHA)
    alpha_scene = False
    for scene, offset, length, next_stage in _composer_scene_frames(data, directory, rooms, first):
        _, group = scene
        if group in (0xfffd, 0xfffe):
            entry |= bool(length)
            below |= group == 0xfffd and bool(length)
        if not length:
            continue
        next_body = offset + length
        probes, observers, templates, placements, _, rows, resolvers = struct.unpack_from('<6BH', data, offset + 20)
        # Scene header, probes, live rows, templates and placements precede 32-byte resolver records.
        resolver_at = offset + 44 + probes * 44 + rows * 8 + templates * 24 + placements * 4
        resolver_end = resolver_at + resolvers * 32
        need(resolvers <= 255 and resolver_end <= next_body, 'composer resolver table runs past its scene')
        step_count = strike_count = 0
        scene_law = False
        alpha_here = composer_probe_alpha(data, offset, length) is not None
        if alpha_here:
            need(alpha_feature, 'composer probe alpha without its features3 bit')
            need(scene == COMPOSER_PROBE_ALPHA_SCENE and not next_stage and not alpha_scene,
                 'composer probe alpha outside battle room/G255 stage 0')
            store = COMPOSER_STEP_STORES.get(key)
            need(store is not None and ctx.get('store', store) == store, 'composer probe alpha has an unapproved store key')
            alpha_scene = True
        for at in range(resolver_at, resolver_end, 32):
            if data[at + 8] == 0 and data[at + 18]:  # FIXED action (other resolver kinds reuse this byte).
                need(data[at + 18] == 1, 'unknown composer FIXED action %d', data[at + 18])
                need(strike_feature, 'composer native strike without its features3 bit')
                need(scene == COMPOSER_NATIVE_STRIKE_SCENE and not next_stage and not observers and not data[offset + 19],
                     'composer native strike outside battle room/G255 stage 0 without observers')
                place = data[at + 12]
                expected = COMPOSER_RESOLVER_RAW.pack(0, 0, 0, 0, 0, 2, place, 255, 255, 255,
                                                      0, 0, 1, 0, 0.0, 0, 0, 182, 9, 0)
                need(data[at:at + 32] == expected, 'composer native strike has unapproved resolver operands')
                strike_count += 1
            extend = data[at + 19]
            linger = bool(extend & COMPOSER_EXTEND_LINGER)
            # (the two copy words of one row never go together: compose.c riserSceneLaw, compose_pack Scene)
            need(not (extend & COMPOSER_EXTEND_LINGER_BELOW and extend & COMPOSER_EXTEND_LINGER_LAW),
                 'composer linger past PC row 240 under a stock law')
            if extend & COMPOSER_EXTEND_LINGER_BELOW:
                # The declared scenes, an Outside Room copy each (compose_pack.py EXTEND_RULINGS' past_row_240 rows).
                need(linger and not extend & COMPOSER_EXTEND_LINGER_STEP,
                     'composer linger past PC row 240 requires base LINGER and no Step take')
                need(past_feature, 'composer linger past PC row 240 without its features2 bit')
                need(scene in COMPOSER_PAST_240_SCENES or (scene == (306, 100) and next_stage == 1),
                     'composer linger past PC row 240 outside battle room/G100 stage 1, G140 or room_floweyx')
                past_scene = True
            if extend & COMPOSER_EXTEND_LINGER_LAW:
                # Knight Knight's sun bullets: an Outside Room or
                # Alarm 0 copy moving by the objects' stock law, on the two declared scenes alone.
                need(linger and not extend & COMPOSER_EXTEND_LINGER_STEP,
                     'composer stock-law linger requires base LINGER and no Step take')
                need(not extend & 0x40 and (extend & 7) < 3, 'composer stock-law linger with invalid extend bits')
                need(law_feature, 'composer stock-law linger without its features2 bit')
                need(scene in COMPOSER_LAW_SCENES, 'composer stock-law linger outside battle room/G60 and G68')
                composer_law_numbers(data, offset, length, at)
                scene_law = True
            if extend & COMPOSER_EXTEND_LINGER_STEP:
                need(linger, 'composer Step linger requires base LINGER')
                need(step_feature, 'composer Step linger without its features2 bit')
                need(scene == COMPOSER_STEP_SCENE and not next_stage,
                     'composer Step linger outside battle room/G80 stage 0')
                step_count += 1
            elif group == 80:
                need(not linger, 'composer group 80 contains its lab-only Outside Room linger')
        if scene_law:
            _check_composer_law_chains(data, offset, length, resolver_at, resolvers)
            law_chained = True
        if step_count:
            store = COMPOSER_STEP_STORES.get(key)
            need(store is not None and ctx.get('store', store) == store, 'composer Step linger has an unapproved store key')
            need(step_count == 2, 'composer G80 Step linger requires exactly two forms, found %d', step_count)
            # Every site key the body names must resolve (the digest refuses one that names no site object).
            composer_scene_sha256(data[offset:next_body], objects, identity)
            step_scene = True
        if strike_count:
            store = COMPOSER_STEP_STORES.get(key)
            need(store is not None and ctx.get('store', store) == store, 'composer native strike has an unapproved store key')
            need(objects > 589, 'composer native strike owner must be a data object')
            need(strike_count == 2, 'composer G255 native strike requires exactly two forms, found %d', strike_count)
            strike_scene = True
        if strike_count or alpha_here:
            # Either form binds the whole body: a ramp with its strike rows gone is no known writer's.
            need(composer_scene_sha256(data[offset:next_body], objects, identity) == COMPOSER_STRIKE_G255_SHA256.get(store),
                 'composer G255 scene differs from the approved writer body')
    need(entry == bool(features2 & 4096) and below == bool(features2 & 2048), 'inconsistent composer entry features')
    need(step_feature == step_scene, 'composer Step linger features2 bit without the approved forms')
    need(past_feature == past_scene, 'composer linger past PC row 240 features2 bit without its rows')
    need(law_feature == law_chained, 'composer stock-law linger features2 bit without its rows')
    need(strike_feature == strike_scene, 'composer native strike features3 bit without the approved pair')
    need(alpha_feature == alpha_scene, 'composer probe alpha features3 bit without its ramps')
    # Unknown bits cannot excuse contradictions in the known scene forms.
    if refusal := _unknown_composer_features(features2, features3):
        raise refusal
    return {'key': key}


def dtca_frames(data, part, count):
    """A DTCA pack (tools/analysis/crispart_pack.py) of `count` frames named for `part`: (data.win bytes, GEN8 game ID,
    GEN8 timestamp, data.win SHA-256 hex)."""
    header = struct.Struct('<4sHHIIIIQ32s32s')
    frame = struct.Struct('<32sIIHHhhHHHHIIII')
    kind, ver, head, size, frames, game_size, gid, ts, digest, name = header.unpack_from(data)
    need((kind, ver, head, size) == (b'DTCA', 1, header.size, len(data)), 'DTCA header')
    need(fixed_name(name, 'DTCA chapter') == part, 'DTCA data identity')
    need(frames == count, 'DTCA frame count')
    end = header.size + frames * frame.size
    previous_tpag = -1
    rects = []
    for at in range(header.size, end, frame.size):
        name, _, tpag, w, h, _, _, dw, dh, x, y, offset, length, flags, zero = frame.unpack_from(data, at)
        fixed_name(name, 'DTCA sprite')
        need(tpag > previous_tpag and w and h and 0 < dw < 128 and 0 < dh < 128, 'DTCA frame dimensions or order')
        need(x > 0 and 0 < y and x + dw < 128 and y + dh < 1024, 'DTCA atlas extent')
        need(flags in (0, 1) and zero == 0 and offset == end and length == dw * dh * 4, 'DTCA frame payload')
        need(flags != 1 or (w, h) == (31, 32), 'DTCA command dimensions')
        if part == 'undertale':
            need(flags == 0 and (dw, dh) == ((w + 1) // 2, (h + 1) // 2), 'DTCA HUD dimensions or flags')
        need(not any(x < px + pw + 1 and px < x + dw + 1 and y < py + ph + 1 and py < y + dh + 1
                     for px, py, pw, ph in rects), 'DTCA atlas overlap')
        rects.append((x, y, dw, dh))
        previous_tpag, end = tpag, end + length
    need(end == len(data), 'DTCA payload size')
    return game_size, gid, ts, digest.hex()


DTCA_UT_FRAMES = 34  # tools/analysis/crispart_pack.py EXPECTED_UT, z_crispart.c CA_HUD_COUNT


def parse_dtca(data, ctx):
    """art/undertale.dtca (tools/analysis/crispart_pack.py): UNDERTALE's battle button frames, SAVE's included."""
    game_size, gid, ts, digest = dtca_frames(data, 'undertale', DTCA_UT_FRAMES)
    return {'key': (game_size, gid, ts), 'sha256': digest}


# --- the table of packs ------------------------------------------------------------------------------------------

UNDERTALE = {
    'adpcm-sfx.dtsp': parse_adpcm,
    'art/undertale.dtca': parse_dtca,
    'audio/undertale.asl': parse_asl,
    'bench-supplement.txt': parse_empty,
    'bench_scenes.txt': parse_empty,
    'btnprompt_glyphs.txt': same_as('platform/3ds/assets/btnprompt_glyphs.txt'),
    'credits.txt': parse_credits,
    'fonts/undertale.dtfv': parse_dtfv,
    'fonts/undertale.dtiv': parse_dtiv,
    'fonts/undertale.dtsb': parse_dtsb,
    'fonts/undertale.dtsm': parse_dtsm,
    'fonts/undertale.dtst': parse_dtst,
    'fonts/undertale.dtsy': parse_dtsy,
    'fonts/undertale.dtta': parse_dtta,
    'fonts/undertale.dttr': parse_dttr,
    COMPOSER_PACK: parse_composer,
    'layout/undertale.dtma': parse_dtma,
    'layout/undertale.dtua': parse_dtua,
    'layout/undertale.lst': parse_lst,
    'legal/LICENSE': legal_text('LICENSE'),
    'legal/LICENSE.pages': legal_pages('LICENSE'),
    'legal/READER.lgrz': parse_lgrz,
    'legal/THIRD_PARTY_NOTICES': legal_text('THIRD_PARTY_NOTICES'),
    'legal/THIRD_PARTY_NOTICES.pages': legal_pages('THIRD_PARTY_NOTICES'),
    'loadscreen.bin': parse_loadscreen,
    'offdoom.bin': parse_offdoom,
    'offkill.bin': parse_offkill,
    'roomplan/undertale-sfx.dtp': parse_dtsp,
    'roomplan/undertale.dtp': parse_dtp,
    'textcase.bin': parse_textcase,
}


# The largest file a RomFS pack may be (the biggest, THIRD_PARTY_NOTICES.pages, is under 400 KiB): a whole game file
# (data.win, a music stream) cannot ride inside one pack's free-form fields.
MAX_PACK = 1 << 20
PACK_LIMITS = {'adpcm-sfx.dtsp': 2 << 20, 'art/undertale.dtca': 0x40000 - 1}

# Inventory is independent of both the candidate and the release's output pins.
COMMON = frozenset((
    'art/undertale.dtca', 'audio/undertale.asl', *REQUIRED_EMPTY, 'btnprompt_glyphs.txt', 'credits.txt',
    'fonts/undertale.dtfv', 'fonts/undertale.dtiv', 'fonts/undertale.dtsb', 'fonts/undertale.dtsm',
    'fonts/undertale.dtst', 'fonts/undertale.dtsy', 'fonts/undertale.dtta', 'fonts/undertale.dttr',
    COMPOSER_PACK, 'layout/undertale.dtma', 'layout/undertale.dtua', 'layout/undertale.lst',
    'legal/LICENSE', 'legal/LICENSE.pages', 'legal/READER.lgrz',
    'legal/THIRD_PARTY_NOTICES', 'legal/THIRD_PARTY_NOTICES.pages',
    'loadscreen.bin', 'offdoom.bin', 'offkill.bin', 'roomplan/undertale-sfx.dtp', 'roomplan/undertale.dtp',
))
OLD = COMMON | {'adpcm-sfx.dtsp', 'textcase.bin'}
REQUIRED = {'steam-o3ds': OLD, 'gog-o3ds': OLD, 'steam-n3ds': COMMON, 'gog-n3ds': COMMON}
MODEL_PACKS = {COMPOSER_PACK, 'roomplan/undertale.dtp', 'roomplan/undertale-sfx.dtp'}
SOURCE_PACKS = frozenset((*REQUIRED_EMPTY, 'btnprompt_glyphs.txt', 'legal/LICENSE', 'legal/LICENSE.pages',
                          'legal/READER.lgrz', 'legal/THIRD_PARTY_NOTICES', 'legal/THIRD_PARTY_NOTICES.pages'))
REVIEWED_PACKS = OLD - SOURCE_PACKS - MODEL_PACKS - {'adpcm-sfx.dtsp'}


def prebuilt_policy_receipt(payload, receipt_bytes):
    receipt = json.loads(receipt_bytes)
    need(receipt['schema'] == 1
         and re.fullmatch('[a-f0-9]{40}', receipt.get('producer_revision', '0' * 40))   # an export names no commit
         and set(receipt['inputs']) == set(WINDOWS_STORE_SIZES)
         and receipt['policy_sha256'] == hashlib.sha256(payload).hexdigest(), 'invalid prebuilt policy receipt')
    return receipt


def prebuilt_policy(source, files=None):
    """The prebuilt policy, validated against its receipt and source's data versions. files: {PREBUILT_POLICY: bytes,
    PREBUILT_RECEIPT: bytes} already admitted by the caller (plain_package.publication_policy), used instead of
    reading the two files again."""
    root = Path(source)
    payload = files[PREBUILT_POLICY] if files else (root / PREBUILT_POLICY).read_bytes()
    policy = json.loads(payload)
    known = [(size, sha) for game, part, size, sha in data_versions(source)
             if (game, part) == ('undertale', 'root')]
    need(policy['schema'] == 2 and policy['crisp_form'] == 'reference'
         and set(policy['stores']) == set(WINDOWS_STORE_SIZES), 'invalid prebuilt policy')
    receipt = prebuilt_policy_receipt(payload, files[PREBUILT_RECEIPT] if files else
                                      (root / PREBUILT_RECEIPT).read_bytes())
    for store, row in policy['stores'].items():
        k, hashes = row['key'], row['pack_sha256']
        models = row['model_sha256']
        need(len(k) == 3 and all(type(v) is int and v > 0 for v in k) and k[0] == WINDOWS_STORE_SIZES[store]
             and set(hashes) == REVIEWED_PACKS and set(models) == {'o3ds', 'n3ds'}
             and all(set(packs) == MODEL_PACKS for packs in models.values()),
             'invalid prebuilt store policy')
        matches = [sha for size, sha in known if size == k[0]]
        need(len(matches) == 1, 'expected one supported UNDERTALE data hash for the store size')
        row['data_sha256'] = matches[0]
        inputs = receipt['inputs'][store]
        need((inputs['data_bytes'], inputs['data_sha256']) == (k[0], matches[0])
             and type(inputs['ogg_files']) is int and inputs['ogg_files'] > 0
             and re.fullmatch('[a-f0-9]{64}', inputs['ogg_inventory_sha256']), 'invalid prebuilt receipt inputs')
        digests = [*hashes.values(), *(h for packs in models.values() for h in packs.values())]
        need(all(re.fullmatch('[a-f0-9]{64}', h) for h in digests), 'invalid prebuilt store digest')
    return policy


# --- content signatures ------------------------------------------------------------------------------------------

GM_TAGS = (b'GEN8', b'OPTN', b'LANG', b'EXTN', b'SOND', b'AGRP', b'SPRT', b'BGND', b'PATH', b'SCPT', b'GLOB',
           b'SHDR', b'FONT', b'TMLN', b'OBJT', b'ROOM', b'DAFL', b'TPAG', b'CODE', b'VARI', b'FUNC', b'STRG', b'TXTR',
           b'AUDO', b'ACRV', b'SEQN', b'TAGS', b'FEAT', b'FEDS', b'EMBI', b'TGIN', b'PSEM', b'PSYS', b'UILR', b'FORM')
GM_TAG_RE = re.compile(b'|'.join(re.escape(t) for t in GM_TAGS))
SIGNATURES = (
    (re.compile(rb'OggS\x00'), 'romfs-ogg-stream', 'Ogg page'),
    (re.compile(rb'RIFF' rb'.{4}WAVE', re.S), 'romfs-audio-stream', 'RIFF WAVE'),
    (re.compile(rb'\x89PNG\r\n\x1a\n'), 'romfs-image', 'PNG'),
    (re.compile(rb'PK\x03\x04'), 'romfs-compressed-stream', 'ZIP entry'),
    (re.compile(rb'\xfd7zXZ\x00'), 'romfs-compressed-stream', 'xz stream'),
    (re.compile(rb'\x28\xb5\x2f\xfd'), 'romfs-compressed-stream', 'zstd frame'),
    (re.compile(rb'BZh[1-9]1AY&SY'), 'romfs-compressed-stream', 'bzip2 stream'),
    (re.compile(rb'\x04\x22\x4d\x18'), 'romfs-compressed-stream', 'LZ4 frame'),
)


# A zlib stream's first two bytes: deflate (CM 8) with a window of at most 32 KiB, and the header check
# (the two bytes, big-endian, a multiple of 31).
ZLIB_HEAD = re.compile(rb'(?=[\x08\x18\x28\x38\x48\x58\x68\x78].)', re.S)
ZLIB_ENOUGH = 1024
RAW_DEFLATE_INPUT = 4096
RAW_DEFLATE_WINDOW = 2048
RAW_DEFLATE_BUDGET = 64 << 10
ZERO_DICTIONARY = bytes(32768)


def preset_dictionary_stream(data, at):
    """Look for a recognizable signature in a partial decode without the original dictionary."""
    window_bits = 8 + (data[at] >> 4)
    try:
        inflate = zlib.decompressobj(-window_bits, zdict=ZERO_DICTIONARY[:1 << window_bits])
        decoded = inflate.decompress(data[at + 6:at + 6 + RAW_DEFLATE_BUDGET], RAW_DEFLATE_BUDGET)
    except zlib.error:
        return False
    # A dummy dictionary can make arbitrary back-references and expansion look
    # valid. Require a media or GameMaker signature in the decoded bytes.
    return has_decoded_signature(decoded)


def zlib_stream(data, at):
    """True when data[at:] begins a zlib stream: one that inflates to its end with a matching Adler-32, or inflates
    ZLIB_ENOUGH bytes without an error (bytes that merely look like a header fail inflating within a few bytes)."""
    if (data[at] * 256 + data[at + 1]) % 31 or data[at + 1] & 0x20:
        return False
    inflate = zlib.decompressobj()
    try:
        out = inflate.decompress(data[at:], ZLIB_ENOUGH)
    except zlib.error:
        return False
    return len(out) >= ZLIB_ENOUGH or inflate.eof


def raw_deflate_offset(data):
    """Find a byte-aligned raw stream by bounded inflation and corroborating bytes."""
    view = memoryview(data)
    for at, first in enumerate(data):
        kind = (first >> 1) & 3
        if kind == 3 or at + 2 > len(data):
            continue
        if kind == 0:
            if at + 5 > len(data):
                continue
            length, inverse = struct.unpack_from('<HH', data, at + 1)
            if (length ^ inverse) != 0xffff:
                continue
        elif kind == 2 and first >> 3 > 29:  # HLIT must describe at most 286 literal codes.
            continue
        if raw_deflate_payload(view[at:at + RAW_DEFLATE_BUDGET]):
            return at
    return None


def raw_deflate_payload(stream):
    inflate = zlib.decompressobj(-15)
    decoded = bytearray()
    at = 0
    try:
        while len(decoded) < RAW_DEFLATE_BUDGET:
            supplied = stream[at:at + RAW_DEFLATE_INPUT]
            out = inflate.decompress(supplied, RAW_DEFLATE_WINDOW)
            consumed = len(supplied) - max(len(inflate.unused_data), len(inflate.unconsumed_tail))
            if len(out) >= ZLIB_ENOUGH and len(out) >= 2 * consumed:
                return True
            decoded.extend(out)
            at += consumed
            if inflate.eof or 10 * len(decoded) <= 11 * at or not supplied:
                # Poorly expanding prefixes are common in arbitrary binary
                # data. Search this output, but stop probing deeper.
                break
            if at == len(stream) and len(out) < RAW_DEFLATE_WINDOW:
                break
    except zlib.error:
        return False
    return has_decoded_signature(decoded)


def has_decoded_signature(decoded):
    return bool(game_chunk(decoded) or any(rx.search(decoded) for rx, _, _ in SIGNATURES))


def game_chunk(data):
    for match in GM_TAG_RE.finditer(data):
        at = match.start()
        if at + 8 <= len(data) and struct.unpack_from('<I', data, at + 4)[0] <= len(data) - at - 8:
            return match
    return None


def signature_hits(data, binary, zlib_scan=True, *, zlib_ignore_offset=None):
    """[(rule, evidence)] for game or media data inside data. The chunk-tag scan (a GameMaker chunk name followed by
    a length that fits) runs on binary packs only, since text can spell those words; a gzip header counts only
    when it inflates, and a zlib header (zlib_scan: every pack but the legal reader, whose zlib blocks are rebuilt
    from the source tree and compared) when the decode corroborates it. A preset dictionary requires a media
    or GameMaker signature. The raw DEFLATE probe uses either decoded signatures or expansion and limits
    deeper probing to expanding prefixes. Pack parsing and exact digests still decide which bytes may ship."""
    out = []
    if zlib_scan:
        view = memoryview(data)
        for m in ZLIB_HEAD.finditer(data):
            at = m.start()
            if at == zlib_ignore_offset or (data[at] * 256 + data[at + 1]) % 31:
                continue
            fdict = data[at + 1] & 0x20
            if fdict and binary and preset_dictionary_stream(view, at):
                out.append(('romfs-compressed-stream', 'zlib preset-dictionary stream at byte %d' % at))
                break
            if not fdict and zlib_stream(view, at):
                out.append(('romfs-compressed-stream', 'zlib stream at byte %d' % at))
                break
    for rx, rule, what in SIGNATURES:
        m = rx.search(data)
        if m:
            out.append((rule, '%s at byte %d' % (what, m.start())))
    for m in re.finditer(rb'\x1f\x8b\x08', data):
        try:
            if len(zlib.decompressobj(31).decompress(data[m.start():], 64)) > 0:
                out.append(('romfs-compressed-stream', 'gzip stream at byte %d' % m.start()))
                break
        except zlib.error:
            pass
    if zlib_scan and not any(rule == 'romfs-compressed-stream' for rule, _ in out):
        at = raw_deflate_offset(data)
        if at is not None:
            out.append(('romfs-compressed-stream', 'raw DEFLATE stream at byte %d' % at))
    if binary:
        m = game_chunk(data)
        if m:
            out.append(('romfs-game-chunk', 'GameMaker chunk %s at byte %d' % (m.group().decode(), m.start())))
    return out


def data_versions(source):
    """[(game, part, bytes, sha256)] of platform/3ds/data_versions.inc."""
    text = (Path(source) / 'platform/3ds/data_versions.inc').read_text(encoding='utf-8')
    return [(g, p, int(n), h.lower()) for g, p, n, h in
            re.findall(r'DATA_VERSION\("(\w+)", "(\w+)", (\d+)ULL, "([0-9a-fA-F]{64})"\)', text)]


DR_CHAPTERS = tuple('chapter%d_windows' % number for number in range(1, 6))
DR_PARTS = (*DR_CHAPTERS, 'deltarune')
DR_FONTS = {'dtfv': parse_dtfv, 'dtiv': parse_dtiv, 'dtst': parse_dtst, 'dtsy': parse_dtsy}
DR_COMMON = frozenset((*REQUIRED_EMPTY, 'credits.txt', 'loadscreen.bin', 'roomplan/phases.dtph',
                       *(f'{folder}/{part}.{ext}' for part in DR_CHAPTERS
                         for folder, ext in (('roomplan', 'dtp'), ('aot', 'aotm'), ('art', 'dtca'))),
                       *(f'fonts/{part}.{ext}' for part in DR_PARTS for ext in ('dtfv', 'dtiv')),
                       *(path for path in UNDERTALE if path.startswith('legal/'))))
DR_NEW = frozenset(('chapters.txt', 'roomplan/sharebuf.dtp', 'roomplan/tracks.dtp',
                    *(f'fonts/{part}.dtsy' for part in DR_PARTS), *(f'fonts/{part}.dtst' for part in DR_CHAPTERS)))


def dr_art(data, part, identity):
    game_size, gid, ts, digest = dtca_frames(data, part, 10 if part == DR_CHAPTERS[0] else 11)
    need((game_size, digest) == identity, 'DTCA data identity')
    return game_size, gid, ts


def dr_module(data, model):
    mg, ver, head, base, end, code, bss, stop, table, hosts, count = struct.unpack_from('<11I', data)
    ceiling = base + ((4 if model == 'o3ds' else 12) << 20)
    need((mg, ver, head, base) == (0x4d544f41, 1, 44, 0x8000000), 'AOTM header')
    need(end == base + len(data) and code == end <= bss <= stop <= ceiling and not code % 4096, 'AOTM region')
    need(base + head <= table < end and base + head <= hosts < hosts + 4 * count <= end
         and not (table | hosts) % 4, 'AOTM tables')
    return data[hosts - base:hosts - base + 4 * count]


def deltarune_hits(arm, files, source):
    """Check the local Steam release inventory and the part identities shared by its packs."""
    _, model = arm.split('-')
    ctx = {'source': source, 'store': 'steam', 'game': 'deltarune', 'model': model}
    identities = {part: (size, digest) for game, part, size, digest in data_versions(source) if game == 'deltarune'}
    parts, hosts, hits = {}, set(), []
    required = DR_COMMON | (DR_NEW if model == 'n3ds' else frozenset())

    def hit(name, rule, evidence):
        hits.append({'member': '%s:%s' % (arm, name), 'rule': rule, 'evidence': evidence})

    for name in sorted(required - files.keys()):
        hit(name, 'romfs-missing-file', 'required by the local DELTARUNE release recipe')
    for name in sorted(files.keys() - required):
        hit(name, 'romfs-extra-file', 'outside the local DELTARUNE release recipe')
    for name, data in sorted(files.items()):
        part, _, ext = name.rsplit('/', 1)[-1].partition('.')
        part = 'root' if part == 'deltarune' else part
        key = None
        rebuilt_legal = False
        try:
            if name.startswith('aot/') and ext == 'aotm':
                hosts.add(dr_module(data, model))
                # Native ARM code has incidental wrapped-compression candidates and tag words.
                # Its header, host ABI, raw game-container checks and receipt are checked separately.
                continue
            if name.startswith('art/') and ext == 'dtca':
                key = dr_art(data, part, identities[part])
            elif part in identities and ext in DR_FONTS:
                info = DR_FONTS[ext](data, ctx)
                need(not info.get('crisp_form'), 'DELTARUNE DTST contains a dialogue trailer')
                key = info['key']
            elif part in identities and ext == 'dtp':
                info = parse_dtp(data, ctx)
                key = info['key']
                need(info['sha256'] == identities[part][1], 'DTP data identity')
            elif name.startswith('legal/') and name in UNDERTALE:
                rebuilt_legal = UNDERTALE[name](data, ctx).get('zlib_rebuilt', False)
            if key:
                need(key[0] == identities[part][0], 'data.win size differs for its part')
                need(parts.setdefault(part, key) == key, 'data.win key differs across packs for its part')
        except (Bad, KeyError, struct.error, UnicodeDecodeError) as exc:
            hit(name, 'romfs-bad-format', str(exc) if not isinstance(exc, KeyError) else 'unknown chapter')
        text = name.endswith('.txt') or name in ('legal/LICENSE', 'legal/THIRD_PARTY_NOTICES')
        for rule, evidence in signature_hits(data, binary=not text, zlib_scan=not rebuilt_legal):
            hit(name, rule, evidence)
    if len(hosts) > 1:
        hit('aot', 'romfs-bad-format', 'AOTM host symbol tables differ across chapters')
    return hits


def member_hit(arm, name, rule, evidence):
    return {'member': '%s:%s' % (arm, name), 'rule': rule, 'evidence': evidence}


def inventory_hits(arm, names):
    """The prebuilt arm inventory by name alone: required files missing, others extra (no file is read)."""
    required = REQUIRED[arm]
    return ([member_hit(arm, name, 'romfs-missing-file', 'required by the prebuilt arm inventory')
             for name in sorted(required - set(names))]
            + [member_hit(arm, name, 'romfs-extra-file', 'outside the prebuilt arm inventory')
               for name in sorted(set(names) - required)])


def parse_member(arm, name, data, ctx):
    """(info or None, findings) for one file parsed as the pack its path names, under that pack's size cap."""
    parser = UNDERTALE.get(name)
    cap = PACK_LIMITS.get(name, MAX_PACK)
    if parser is None:
        return None, [member_hit(arm, name, 'romfs-unknown-format', 'no RomFS pack of this name; only known packs '
                                                                    'are pinned')]
    if len(data) > cap:
        return None, [member_hit(arm, name, 'romfs-bad-format', '%d bytes is over the %d-byte pack cap'
                                 % (len(data), cap))]
    try:
        return parser(data, ctx), []
    except (Bad, struct.error, UnicodeDecodeError, KeyError, ValueError) as exc:
        return None, [member_hit(arm, name, 'romfs-bad-format', 'does not parse as %s: %s' % (parser.__name__, exc))]


def preflight_hits(arm, paths, source):
    """The findings that mark a build without the publish word, ahead of the full scan ({relative path: Path}): its
    bench lists (REQUIRED_EMPTY) are not empty. Only those small files are read; each finding is the one arm_hits
    gives for it, and none means the full scan judges."""
    store, model = arm.split('-')
    ctx = {'source': source, 'store': store, 'model': model}
    hits = []
    for name in REQUIRED_EMPTY:
        if name in paths:
            hits += parse_member(arm, name, paths[name].read_bytes(), ctx)[1]
    return hits


def arm_hits(arm, files, source, *, prebuilt=False, policy=None):
    """Findings for an arm's RomFS {relative path: bytes}: each file parsed as the pack its path names, its content
    scanned, and the data.win key and digests the packs carry checked against one another and the known versions.
    prebuilt: also the prebuilt inventory and pinned digests, from policy (a prebuilt_policy the caller validated,
    e.g. a publication's admitted policy) or else the verifier's own (this checkout's)."""
    store, model = arm.split('-')
    ctx = {'source': source, 'store': store, 'model': model}
    known = [v for v in data_versions(source) if v[0] == 'undertale' and v[1] == 'root']
    hits, keys, sizes, digests = [], {}, {}, {}

    def hit(name, rule, evidence):
        hits.append(member_hit(arm, name, rule, evidence))

    policy = (policy or prebuilt_policy(HERE.parents[1])) if prebuilt else None
    if policy:
        hits.extend(inventory_hits(arm, files))
        identity = policy['stores'][store]
        expected = identity['pack_sha256'] | identity['model_sha256'][model]

    for name in sorted(files):
        data = files[name]
        info, found = parse_member(arm, name, data, ctx)
        hits.extend(found)
        text = info is not None and info.get('text')
        digest = hashlib.sha256(data).hexdigest() if policy else None
        # Byte 800 of the reviewed DTMA opens an unfinished zlib stored block. Its selector bytes
        # exceed the scanner's early-output threshold without supplying a stream trailer.
        dtma_zlib_offset = None
        if (info and policy and name == 'layout/undertale.dtma' and digest == expected.get(name)
                and hashlib.sha256(data[DTMA_ZLIB_OFFSET:]).hexdigest() == DTMA_ZLIB_SUFFIX_SHA256):
            dtma_zlib_offset = DTMA_ZLIB_OFFSET
        for payload in [data] + list((info or {}).get('payloads', ())):
            for rule, evidence in signature_hits(payload, not text, not (info or {}).get('zlib_rebuilt'),
                                                 zlib_ignore_offset=dtma_zlib_offset if payload is data else None):
                hit(name, rule, evidence + ('' if payload is data else ' of its decompressed payload'))
        if info:
            if policy:
                if ('key' in info and info['key'] != tuple(identity['key'])
                        or 'size' in info and info['size'] != identity['key'][0]
                        or 'sha256' in info and info['sha256'] != identity['data_sha256']):
                    hit(name, 'romfs-wrong-store', 'data.win identity differs from the selected store')
                if name in expected and digest != expected[name]:
                    hit(name, 'romfs-unapproved-pack', 'SHA-256 differs from the selected store/model receipt')
                if name == 'fonts/undertale.dtst' and info['crisp_form'] != policy['crisp_form']:
                    hit(name, 'romfs-crisp-dialogue', 'the prebuilt Crisp pack must use runtime STRG references')
            if 'key' in info:
                keys[name] = info['key']
            if 'size' in info:
                sizes[name] = info['size']
            if 'sha256' in info:
                digests[name] = info['sha256']
    found = {k for k in keys.values()}
    if len(found) > 1:
        hit('*', 'romfs-key-mismatch', 'packs from different data.win builds: %s' % sorted(found))
    key_sizes = {k[0] for k in found} | set(sizes.values())
    for size in sorted(key_sizes):
        if not any(v[2] == size for v in known):
            hit('*', 'romfs-unknown-data', 'packs built from a %d-byte data.win, no known UNDERTALE version' % size)
    if len(key_sizes) > 1:
        hit('*', 'romfs-key-mismatch', 'packs name data.win sizes %s' % sorted(key_sizes))
    for name, sha in sorted(digests.items()):
        version = [v for v in known if v[3] == sha]
        if not version:
            hit(name, 'romfs-unknown-data', 'built from data.win %s, no known UNDERTALE version' % sha[:16])
        elif key_sizes and version[0][2] not in key_sizes:
            hit(name, 'romfs-key-mismatch', 'data.win %s is %d bytes, the packs say %s'
                % (sha[:16], version[0][2], sorted(key_sizes)))
    return hits


def romfs_member_hits(arm, files, hashes, source, policy=None):
    hits = []
    for name, data in files.items():
        hits.extend(romfs_content_hits(arm, name, data, hashes))
    hits.extend(arm_hits(arm, files, source, prebuilt=True, policy=policy))
    return hits


def romfs_content_hits(arm, name, data, hashes):
    """A raw game file by content, whatever its name: a known data.win digest, a FORM container, an Ogg stream."""
    member = '%s:%s' % (arm, name)
    hits = []
    if hashlib.sha256(data).hexdigest() in hashes:
        hits.append({'member': member, 'rule': 'romfs-known-data-file', 'evidence': 'whole file is a known data.win'})
    for m in re.finditer(b'FORM', data):
        if data[m.start() + 8:m.start() + 12] in (b'GEN8', b'AUDO', b'OPTN'):
            hits.append({'member': member, 'rule': 'romfs-game-container',
                         'evidence': 'FORM/chunk signature at byte %d' % m.start()})
            break
    offset = data.find(b'OggS\x00')
    if offset >= 0:
        hits.append({'member': member, 'rule': 'romfs-ogg-stream', 'evidence': 'Ogg stream at byte %d' % offset})
    return hits


def read_pins(path, *, decision=PINS_DECISION):
    import check_release as gate

    pins = json.loads(Path(path).read_text(encoding='utf-8'))
    if pins.get('schema') != 1 or pins.get('decision') != decision or not isinstance(pins.get('arms'), dict):
        raise ValueError('RomFS pins need schema 1 and decision %r' % decision)
    if decision == DR_PINS_DECISION:
        if pins['arms'].keys() != DR_ARMS:
            raise ValueError('DELTARUNE RomFS pins need both Steam models')
        if any(not re.fullmatch(r'[a-f0-9]{40}', entry.get('source_commit', '')) for entry in pins['arms'].values()):
            raise ValueError('DELTARUNE RomFS pins need the source commit of each release link')
    for arm, entry in pins['arms'].items():
        if not ARM_RE.fullmatch(arm) or not isinstance(entry.get('files'), list):
            raise ValueError('bad RomFS pin arm: %r' % arm)
        seen = set()
        for row in entry['files']:
            if (set(row) != {'path', 'bytes', 'sha256'} or not gate.safe_name(row['path'])
                    or row['path'] in seen or not isinstance(row['bytes'], int) or row['bytes'] < 0
                    or not gate.valid_sha256(row['sha256'])):
                raise ValueError('bad RomFS pin row for %s: %r' % (arm, row))
            seen.add(row['path'])
    return pins


def compare_pins(arm, seen, rows):
    """Findings for {path: (bytes, sha256)} against an arm's pin rows: extra, missing, size and digest."""
    hits, rows = [], {row['path']: row for row in rows}
    for name, (size, digest) in sorted(seen.items()):
        row = rows.get(name)
        member = '%s:%s' % (arm, name)
        if row is None:
            hits.append({'member': member, 'rule': 'romfs-extra-file', 'evidence': '%d bytes, not pinned' % size})
        elif row['bytes'] != size:
            hits.append({'member': member, 'rule': 'romfs-size-mismatch',
                         'evidence': '%d bytes, pinned %d' % (size, row['bytes'])})
        elif row['sha256'] != digest:
            hits.append({'member': member, 'rule': 'romfs-sha256-mismatch',
                         'evidence': 'sha256 %s, pinned %s' % (digest[:16], row['sha256'][:16])})
    for name in sorted(set(rows) - set(seen)):
        hits.append({'member': '%s:%s' % (arm, name), 'rule': 'romfs-missing-file',
                     'evidence': 'pinned, %d bytes' % rows[name]['bytes']})
    return hits
