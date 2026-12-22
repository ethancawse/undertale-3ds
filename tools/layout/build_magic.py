"""Resolve UNDERTALE attack selectors to a data-keyed, numeric sampling table.

A selector is positive. It names a drawing object and a material class, with
optional room, battle group and sprite restrictions. Omitted restrictions
match any value. The same table is consumed by both renderer paths.

DTMA is little-endian. The 40-byte header holds the magic, version, data.win
size, game ID, timestamp, and the room, object, sprite and row counts.
The following 10-byte rows are sorted by (object, room, group, sprite, kind).
An index of 0xffff is a wildcard. Kind is 0 sprite, 1 text, 2 filled
rectangle, or 3 primitive, matching the corresponding composer draw
classes. Exact sprite restrictions apply to kind 0.

The optional DTUA v1 companion uses the same game key and table counts, then
the shield-arrow room, drawing object and four sprite indices in u16 fields.
The 48-byte header is followed by 128x64 PICA200 RGBA8 and RGBA5551 atlases.
Each sprite has two adjacent 32x32 cells ordered by frame, four cells per row.
"""

import argparse
import json
from pathlib import Path
import struct
import sys


HEADER = struct.Struct('<4sIIIQIIII')
ROW = struct.Struct('<5H')
ANY = 0xFFFF
LIMIT = 65536
KINDS = {'sprite': 0, 'text': 1, 'rectangle': 2, 'primitive': 3}
FIELDS = {'object', 'room', 'group', 'kind', 'sprite'}
ARROW_HEADER = struct.Struct('<4sIIIQIII6H')
ARROW_CELL = 32
ATLAS_WIDTH, ATLAS_HEIGHT = 128, 64
ATLAS_TEXELS = ATLAS_WIDTH * ATLAS_HEIGHT


def _indices(values, field):
    if not 0 < len(values) <= ANY:
        raise ValueError(f'Magic: {field} count outside the runtime range')
    index = {}
    for i, name in enumerate(values):
        index[name] = None if name in index else i
    return index


def _index(row, field, index, where):
    value = row[field]
    if not isinstance(value, str) or value not in index:
        raise ValueError(f'Magic: row {where} names an unknown {field}: {value!r}')
    if index[value] is None:
        raise ValueError(f'Magic: row {where} names an ambiguous {field}: {value!r}')
    return index[value]


def build(spec, names):
    """Build the shared runtime table from reviewed names and one data.win."""
    if (not isinstance(spec, dict) or set(spec) != {'format', 'game', 'attacks'}
            or type(spec['format']) is not int or spec['format'] != 1 or spec['game'] != 'undertale'
            or not isinstance(spec['attacks'], list) or not spec['attacks']):
        raise ValueError('Magic: expected nonempty UNDERTALE attack declarations, format 1')
    objects = _indices(names.objects, 'object')
    rooms = _indices(names.rooms, 'room')
    sprites = _indices(names.sprites, 'sprite')
    rows = set()
    for i, row in enumerate(spec['attacks'], 1):
        if not isinstance(row, dict) or set(row) - FIELDS or not {'object', 'kind'} <= set(row):
            raise ValueError(f'Magic: invalid selector in row {i}')
        material = row['kind']
        if material == 'tiled':
            raise ValueError(f'Magic: row {i} uses tiled draws without a sampling consumer')
        if not isinstance(material, str) or material not in KINDS:
            raise ValueError(f'Magic: invalid material in row {i}')
        if 'sprite' in row and material != 'sprite':
            raise ValueError(f'Magic: row {i} restricts a non-sprite material to a sprite')
        room = _index(row, 'room', rooms, i) if 'room' in row else ANY
        group = row.get('group', ANY)
        if 'group' in row and (room == ANY or type(group) is not int or not 0 <= group < ANY):
            raise ValueError(f'Magic: row {i} has a group without a room or an invalid group')
        obj = _index(row, 'object', objects, i)
        sprite = _index(row, 'sprite', sprites, i) if 'sprite' in row else ANY
        selector = (obj, room, group, sprite, KINDS[material])
        if selector in rows:
            raise ValueError(f'Magic: duplicate selector in row {i}')
        rows.add(selector)
    if HEADER.size + len(rows) * ROW.size > LIMIT:
        raise ValueError('Magic: sampling table exceeds its runtime size limit')
    header = HEADER.pack(b'DTMA', 1, names.size, names.game_id, names.timestamp,
                         len(rooms), len(objects), len(sprites), len(rows))
    return header + b''.join(ROW.pack(*row) for row in sorted(rows))


def arrow_atlas(path, names):
    """Swizzle the recolored frame canvases once, before packaging."""
    sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'aot'))
    from stmenu import SHIELD_ARROWS, crisp_arrow, sg, sprite_frames, sprite_names

    dw = sg.GameData(path)
    sprites = sprite_names(dw)
    indices = _indices(names.sprites, 'sprite')
    sprite_ids = [_index({'sprite': name}, 'sprite', indices, 'shield arrows') for name in SHIELD_ARROWS]
    room = _index({'room': 'room_battle'}, 'room', _indices(names.rooms, 'room'), 'shield arrows')
    owner = _index({'object': 'obj_blockbullet'}, 'object', _indices(names.objects, 'object'), 'shield arrows')
    header = ARROW_HEADER.pack(b'DTUA', 1, names.size, names.game_id, names.timestamp,
                               len(names.rooms), len(names.objects), len(indices), room, owner, *sprite_ids)
    exact = bytearray(ATLAS_TEXELS * 4)
    rounded = bytearray(ATLAS_TEXELS * 2)
    for direction, name in enumerate(SHIELD_ARROWS):
        w, h, frames = sprite_frames(dw, sprites[name])
        if len(frames) != 2 or not 0 < w <= ARROW_CELL or not 0 < h <= ARROW_CELL:
            raise ValueError(f'Magic: unexpected shield-arrow dimensions or frames for {name}')
        for frame_index, frame in enumerate(frames):
            cell = direction * 2 + frame_index
            left = cell % 4 * ARROW_CELL
            top = cell // 4 * ARROW_CELL
            for y, row in enumerate(crisp_arrow(frame, horizontal=direction < 2), top):
                for x, color in enumerate(row, left):
                    morton = sum(((x >> bit & 1) | ((y >> bit & 1) << 1)) << (2 * bit) for bit in range(3))
                    texel = ((y // 8) * (ATLAS_WIDTH // 8) + x // 8) * 64 + morton
                    exact[4 * texel:4 * texel + 4] = bytes(reversed(color))
                    r, g, b = ((v * 31 + 127) // 255 for v in color[:3])
                    struct.pack_into('<H', rounded, 2 * texel, r << 11 | g << 6 | b << 1 | (color[3] >> 7))
    return header + exact + rounded


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('--spec', type=Path, required=True)
    source = parser.add_mutually_exclusive_group()
    source.add_argument('--data', help='UNDERTALE folder (default: the source builder’s game data search)')
    source.add_argument('--data-win', type=Path, help='explicit data.win path')
    parser.add_argument('--out', required=True)
    parser.add_argument('--arrows-out', help='write the optional Crisp shield-arrow atlas')
    args = parser.parse_args(argv)
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    from build_scenes import Names, _write
    from prepare import find_data

    try:
        path = args.data_win
        if path is None:
            folder = find_data('undertale', args.data)
            if folder is None:
                raise ValueError('Magic: no UNDERTALE data.win found')
            path = Path(folder) / 'data.win'
        names = Names(path)
        data = build(json.loads(args.spec.read_text(encoding='utf-8')), names)
        if args.arrows_out is not None:
            atlas = arrow_atlas(path, names)
            _write(args.arrows_out, atlas)
            print(f'Magic shield-arrow atlas: {len(atlas)} bytes')
        _write(args.out, data)
    except (OSError, ValueError, KeyError, struct.error) as exc:
        print(exc, file=sys.stderr)
        return 2
    print(f'Magic sampling table: {HEADER.unpack_from(data)[-1]} selectors ({len(data)} bytes)')
    return 0


if __name__ == '__main__':
    sys.exit(main())
