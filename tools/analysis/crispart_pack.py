"""Build the selected Crisp sprite frames from the player's verified game data.

Run with -I. NumPy/Pillow are installed dependencies; when NumPy is installed in
the interpreter's user package directory, import it explicitly without processing
.pth files or enabling working-directory/PYTHONPATH imports. No game art is stored
in this source. All output belongs in git-ignored build/ or scratch/.

Usage: py -3 -I tools/analysis/crispart_pack.py --out build/crispart [--data GAME_DIR] [--game GAME]

DTCA v1, little endian, counted records (new approvals add records, not versions):
header 96 B: 4s magic, H version, H header bytes, I file bytes, I frame count,
I data.win bytes, I GEN8 game ID, Q GEN8 timestamp, 32s SHA-256, 32s chapter folder
(DELTARUNE) or "undertale" (UNDERTALE's one data.win: undertale.dtca).
Each 72 B record: 32s sprite name, I frame, I TPAG index, H source sprite width,
H source sprite height, h origin x, h origin y, H derived width, H derived height,
H atlas x, H atlas y, I RGBA file offset, I RGBA byte count, I flags, I reserved=0.
Records sorted by TPAG index; top-first RGBA payloads follow all records. Atlas
places include a transparent 1 px gutter. Flag 1 is a command box whose original
label is still drawn by cmdlabel; flag 0 is a whole derived sprite.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / 'aot'))
import data_versions  # noqa: E402
import prepare  # noqa: E402

HEADER = struct.Struct('<4sHHIIIIQ32s32s')
FRAME = struct.Struct('<32sIIHHhhHHHHIIII')
VERSION = 1
ATLAS_WIDTH = 128
# UNDERTALE's battle buttons (hudart, every mode), idle and selected frames, from the English, Japanese,
# hollow (Asgore's fight), MERCY-only and SAVE (Asriel's fight) sprites; uisharp_derive.PATCHES redraws the idle frames'
# icons and, in the port's own drawing, the English letters (idle, selected and hollow) and SAVE's star.
APPROVED = {name: (0, 1) for base in ('spr_fightbt', 'spr_talkbt', 'spr_itembt')
               for name in (base, base + '_ja', base + '_hollow', base + '_hollow_ja')}
APPROVED.update({'spr_sparebt': (0, 1), 'spr_sparebt_ja': (0, 1), 'spr_savebt': (0, 1), 'spr_savebt_ja': (0, 1),
                    'spr_mercybutton_normal': (0,), 'spr_mercybutton_normal_ja': (0,)})
UT_SPRITES = r'^spr_((fight|talk|item)bt(_hollow)?|sparebt|savebt|mercybutton_normal)(_ja)?$'
EXPECTED_UT = 34


def image_modules():
    try:
        import numpy
    except ModuleNotFoundError as error:
        if error.name != 'numpy':
            raise
        import site
        sys.path.append(site.getusersitepackages())
        import numpy
    sys.path.insert(0, str(HERE))
    import uisharp_derive
    return numpy, uisharp_derive


def pack(path, part, digest):
    np, ud = image_modules()
    dw = ud.DataWin(path)
    if part == 'undertale':
        sprites, approved, count, absent, boxed = dw.sprites(UT_SPRITES), APPROVED, EXPECTED_UT, (), ()
        derive = ud.crisp_frame
    else:
        import uisharp_dr as dr  # the other game's art, kept apart

        sprites, approved, count = dw.sprites(dr.SPRITES), dr.APPROVED, dr.EXPECTED_COUNTS[int(part[7]) - 1]
        absent, boxed = dr.ABSENT, dr.BOXED
        shared = dr.joint_grids(sprites)  # over every frame, as the reference derivation has it

        def derive(name, frame, img, log):
            return dr.crisp_frame(name, frame, img, shared, True, log)
    tpag_ids = {offset: i for i, offset in enumerate(dw.plist('TPAG'))}
    entries = []
    for name, frames in approved.items():
        if name not in sprites:
            if (part, name) in absent:
                continue
            raise ValueError(f'{part}: approved sprite missing: {name}')
        w, h, ox, oy, source = sprites[name]
        for frame in frames:
            log = []
            tpag, img = source[frame]
            rgba = derive(name, frame, img, log)
            if rgba is None or any('patch not applied' in line for line in log):
                raise ValueError(f'{part}: approved derivation failed: {name} f{frame}: {log}')
            rgba = np.ascontiguousarray(rgba, dtype=np.uint8)
            entries.append((tpag_ids[tpag], name, frame, w, h, ox, oy, rgba))
    entries.sort()
    if len(entries) != count:
        raise ValueError(f'{part}: approved-sheet frame count changed: {len(entries)}')
    if len({e[0] for e in entries}) != len(entries):
        raise ValueError('approved frames alias a TPAG item')
    records, pixels = bytearray(), bytearray()
    base = HEADER.size + FRAME.size * len(entries)
    x = y = row_height = 0
    for tpag, name, frame, w, h, ox, oy, rgba in entries:
        dh, dw_ = rgba.shape[:2]
        if dw_ + 2 > ATLAS_WIDTH or dh > 126 or len(name.encode()) >= 32:
            raise ValueError(f'approved frame exceeds v1 bounds: {name}')
        if x + dw_ + 2 > ATLAS_WIDTH:
            x, y, row_height = 0, y + row_height, 0
        flags = int(name in boxed)
        data = rgba.tobytes()
        records += FRAME.pack(name.encode(), frame, tpag, w, h, ox, oy,
                              dw_, dh, x + 1, y + 1, base + len(pixels), len(data), flags, 0)
        pixels += data
        x += dw_ + 2
        row_height = max(row_height, dh + 2)
    if y + row_height > 1024:
        raise ValueError('approved atlas exceeds the GPU height limit')
    gen8, _ = dw.chunks['GEN8']
    game_id = dw.u32(gen8 + 20)
    timestamp = struct.unpack_from('<Q', dw.d, gen8 + 92)[0]
    header = HEADER.pack(b'DTCA', VERSION, HEADER.size, base + len(pixels), len(entries),
                         len(dw.d), game_id, timestamp, bytes.fromhex(digest), part.encode())
    return header + records + pixels


def fingerprint(digest):
    sha = hashlib.sha256(bytes.fromhex(digest))
    for path in [Path(__file__), *sorted(HERE.glob('uisharp_*.py'))]:
        sha.update(path.read_bytes())
    return sha.hexdigest()


def build(folder, out, game='deltarune'):
    out.mkdir(parents=True, exist_ok=True)
    # Stale outputs must never survive missing/unknown data on a later build.
    wanted = set()
    revision, known = data_versions.load_table()
    cache_path = out / 'versions.json'
    try:
        cache = json.loads(cache_path.read_text())
        if not isinstance(cache, dict):
            cache = {}
    except (OSError, ValueError):
        cache = {}
    if game == 'undertale':  # (pack name, data_versions part, data.win)
        parts = [('undertale', 'root', Path(folder) / 'data.win' if folder else None)]
    else:
        parts = [(f'chapter{c}_windows', f'chapter{c}_windows', Path(folder) / f'chapter{c}_windows' / 'data.win'
                  if folder else None) for c in range(1, 6)]
    for part, version_part, path in parts:
        dest = out / f'{part}.dtca'
        stamp = out / f'{part}.inputs'
        try:
            if path is None or not path.is_file():
                continue
            good, _, digest = data_versions.check_file(path, game, version_part, revision, known, cache)
            if not good:
                print(f'Crisp art: {part}: unverified data, no pack')
                continue
            inputs = fingerprint(digest)
            if dest.is_file() and stamp.is_file() and stamp.read_text().strip() == inputs:
                print(f'Crisp art: {part}: current ({dest.stat().st_size} B)')
                wanted.add(dest)
                continue
            blob = pack(path, part, digest)
            temporary = dest.with_suffix('.tmp')
            temporary.write_bytes(blob)
            temporary.replace(dest)
            stamp.write_text(inputs + '\n')
            wanted.add(dest)
            print(f'Crisp art: {part}: {HEADER.unpack_from(blob)[4]} frames, {len(blob)} B')
        finally:
            if dest not in wanted:
                dest.unlink(missing_ok=True)
                stamp.unlink(missing_ok=True)
    for old in out.glob('*.dtca'):
        if old not in wanted:
            old.unlink()
    cache_path.write_text(json.dumps(cache, indent=2) + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--data')
    games = ['undertale'] + ['deltarune'] * (HERE / 'uisharp_dr.py').is_file()
    parser.add_argument('--game', choices=games, default='undertale')
    parser.add_argument('--out', type=Path)
    parser.add_argument('--check-tools', action='store_true', help='check optional imports without reading game data')
    args = parser.parse_args()
    if args.check_tools:
        try:
            image_modules()
        except ImportError as error:  # one line naming the import (build.sh shows the last line)
            import site
            sys.exit('crispart_pack: cannot import %s (%s); user site-packages looked in: %s' % (
                error.name or 'a module', error, site.getusersitepackages()))
        return
    if args.out is None:
        parser.error('--out is required unless --check-tools is used')
    folder = prepare.find_data(args.game, args.data)
    build(folder, args.out, args.game)


if __name__ == '__main__':
    main()
