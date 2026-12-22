"""Build an UNDERTALE audio duration table from the player's own game files."""

import argparse
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1]))
from tools.audio.prepare import catalog, embedded, resolve_external, convert

from tools.aot.prepare import find_data


def duration(data):
    if data.startswith(b'OggS'):
        pos = 27 + data[26]
        if data[pos:pos + 7] != b'\x01vorbis':
            return 0.0
        rate, = struct.unpack_from('<I', data, pos + 12)
        return convert.vorbis_frames(data) / rate if rate else 0.0
    if not data.startswith(b'RIFF') or data[8:12] != b'WAVE':
        return 0.0
    pos, rate, frame_bytes = 12, 0, 0
    while pos + 8 <= len(data):
        kind, size = struct.unpack_from('<4sI', data, pos)
        pos += 8
        if kind == b'fmt ' and size >= 16:
            tag, channels, rate, _, _, bits = struct.unpack_from('<HHIIHH', data, pos)
            if tag != 1 or channels not in (1, 2) or bits not in (8, 16):
                return 0.0
            frame_bytes = channels * (bits // 8)
        if kind == b'data' and frame_bytes and rate:
            return (min(size, len(data) - pos) // frame_bytes) / rate
        pos += size + (size & 1)
    return 0.0


def collect(data_win):
    for row in catalog(data_win):
        if row.get('status') == 'absent':
            yield 0.0
            continue
        try:
            if row['embedded']:
                data = embedded(data_win, row)
            else:
                name = row['source_file']
                if not name:
                    yield 0.0
                    continue
                if '.' not in name:
                    name += '.ogg'
                data = resolve_external(name, data_win, data_win.parent).read_bytes()
            yield duration(data)
        except (OSError, KeyError, IndexError, ValueError, struct.error, TypeError):
            yield 0.0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data', help='the game folder (defaults to the AOT data lookup)')
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    folder = find_data('undertale', args.data)
    if not folder:
        return 3
    data_win = Path(folder).resolve() / 'data.win'
    lengths = list(collect(data_win))
    if not lengths:
        return 3
    payload = struct.pack(f'<4sII{len(lengths)}f', b'ASL1', data_win.stat().st_size, len(lengths), *lengths)
    args.out.parent.mkdir(parents=True, exist_ok=True)
    if not args.out.exists() or args.out.read_bytes() != payload:
        temporary = args.out.with_suffix('.part')
        temporary.write_bytes(payload)
        temporary.replace(args.out)
    print(f'Audio lengths: {sum(n > 0 for n in lengths)}/{len(lengths)} sounds')
    return 0


if __name__ == '__main__':
    sys.exit(main())
