"""Stage HOME inputs, then verify the actual prebuilt CIA and 3DSX.

The same canonical RomFS must be reachable in both containers. The scanner also
checks the raw downloads and the CIA's decompressed program and other ExeFS files.
"""
import argparse
import hashlib
import io
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
from typing import NamedTuple

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path[:0] = [str(HERE), str(ROOT / 'tools/remote')]
import home_art
from build_receipt import sha256
import prebuilt_content as content
import romfs_formats as rf
import romfs_image

PUBLISH_RECIPE = 'publish-recipe.json'
REBUILD_HASH_FIELDS = ('elf_sha256', '3dsx_sha256')
AOT_PLAY_HASH = 'aot_play_sha256'


def read_rebuild_recipe(path, arm, *, require_play=False):
    recipe = json.loads(path.read_text(encoding='utf-8'))
    if not isinstance(recipe, dict) or recipe.get('arm') != arm:
        raise ValueError(f'{arm}: invalid publish recipe arm in {path}')
    words, url = recipe.get('build_words'), recipe.get('source_url')
    if (not isinstance(words, list) or not all(isinstance(word, str) and word for word in words)
            or 'publish' not in words or not isinstance(url, str) or not url):
        raise ValueError(f'{arm}: invalid publish build words or source URL in {path}')
    hash_fields = REBUILD_HASH_FIELDS
    if require_play or AOT_PLAY_HASH in recipe:
        hash_fields += (AOT_PLAY_HASH,)
    for key in hash_fields:
        digest = recipe.get(key)
        if not isinstance(digest, str) or not re.fullmatch(r'[0-9a-f]{64}', digest):
            raise ValueError(f'{arm}: invalid {key} in {path}')
    return {key: recipe[key] for key in ('arm', 'build_words', 'source_url', *hash_fields)}


def rebuild_output_hashes(build, model):
    return {'elf_sha256': sha256(build / 'undertale-3ds.elf'),
            '3dsx_sha256': sha256(build / f'undertale-3ds-{model}.3dsx')}


def play_table_hash(build, model):
    return sha256(build / 'build' / f'aot-undertale-{model}' / 'aot_play.c')


def verify_rebuild_outputs(build, model, recipe):
    actual = rebuild_output_hashes(build, model)
    actual[AOT_PLAY_HASH] = play_table_hash(build, model)
    if any(digest != recipe[key] for key, digest in actual.items()):
        details = [f'{key}: expected {recipe[key]}, got {digest}' for key, digest in actual.items()]
        details.append('A modified source tree must build without rebuild=.')
        for suffix in ('3dsx', 'cia'):
            package = build / f'undertale-3ds-{model}.{suffix}'
            try:
                package.unlink(missing_ok=True)
            except OSError as exc:
                details.append(f'Could not remove {package}: {exc}')
        raise ValueError('\n'.join(['publish rebuild output differs', *details]))
    return actual


# The decoded code from each of these BLZ matches contains the pinned devkitPro
# newlib diagnostic. The raw tokens are allowed only within compressed .code.
PACKED_PATHS = (
    (10, 'cf8c688220906057fb1632896f38afa9380e7607f53d4237e42b01fbc51c6692'),
    (8, 'ce0d70b9a4d074f019c0f21c99a488eb1a1512d7c08fe96c6654cfbbe860924d'),
    (10, 'f6a5937fe6df0e7e1e510d1c9362b936792f4ab2b4ceb13b20ddbef348b1171f'),
)
PAGE = 4096
TEXT_ADDRESS = 0x100000


# makerom v0.18.4, -target t -exefslogo, with the release's Old/New RSF.
# NCCH and exheader variable fields are validated where their values are available.
CIA_WRAPPER_SHA256 = '69411b9049f163d3530e5216167d66b8c0ca576bb3c79e879503777e90376b2f'
CIA_CERT_SHA256 = 'c72e1ca561dc9bc80558589c63081c8a1078df4299803a6858f041f9cb10e635'
CIA_LOGO_SHA256 = '62a5a1f9091aefb46b52e31fbeca2fdba9a99fe2473237e21e35b8d2e5659dff'
CIA_TICKET_VARIABLE_RANGES = ((4, 0x104), (0x1bf, 0x1cf), (0x1d1, 0x1d9))
CIA_TMD_VARIABLE_RANGES = ((4, 0x104), (0x1e4, 0x204), (0x208, 0x228), (0xb04, 0xb08), (0xb0c, 0xb34))
CIA_MODEL_SHA256 = {
    'o3ds': {
        'ticket': '6b58d6eb41eb64027b00ca82d2ec6f11811b838789f2185e11c1d801040456be',
        'tmd': '3ce129b52590ebc3ec28371dfa4ecb01e5f57ac4d3f0786d0867df9cba945e68',
        'meta': 'fd177abda469b859d640976bce1bbf24fb5a827a43538b5c8dd6c17378cc18b2',
        'ncch': 'd09dccd792b32e0e2989f2c21439b70e378e17a5d8482725dac52d400838c896',
        'exheader': '18a6af2d0753d30055b34e41e7b8e72aa47c3ba7a50e3c494b2dc741421adf61',
    },
    'n3ds': {
        'ticket': '6b3480a3d73eedc85ff6f7ac81f26f6cfaad386efc306732306811cd98a0df71',
        'tmd': 'e4cb10e64e43df7389fe5a9f0f11ee8c58d01e602c7bc081da7a151ca847963c',
        'meta': 'a605ddeaf7fe4f983c2d4b1ab764335aef4f290dfb9162f92b35d2081d537a08',
        'ncch': '99628d68fa8a03cf9e2dcbb833713c69e113fec3c3580913efe1e0991214d930',
        'exheader': '01aeb006e0b77bffc40a34a504fe91cba741cffb48436c5f996238de272f98cf',
    },
}


class CodeSet(NamedTuple):
    segments: tuple
    bss: int


def run(tool, *args, timeout=120):
    result = subprocess.run([str(tool), *map(str, args)], stdin=subprocess.DEVNULL,
                            capture_output=True, timeout=timeout)
    if result.returncode:
        detail = result.stderr.decode('utf-8', errors='replace').strip()
        raise ValueError(f'{Path(tool).name} failed with exit {result.returncode}' + (f'\n{detail}' if detail else ''))
    return result


def stage_home(store, game_data, dest, policy):
    content.game_snapshot(game_data / 'data.win', store, policy)
    # Both stores use the game-data banner when no Steam cache is supplied.
    # Do not discover or open the publisher's installed Steam library.
    report = home_art.generate('undertale', game_data, dest, None, roots=[], store=store)
    if report['icon'].get('native_rgba_sha256') != home_art.CACHE_ART['undertale']['icon'].recovered_sha256:
        raise ValueError('HOME needs the approved original SOUL icon from the verified UNDERTALE executable')


def arm_for_model(model, game_data, policy):
    data = (game_data / 'data.win').read_bytes()
    digest = content.sha(data)
    for store, identity in policy['stores'].items():
        if identity['data_sha256'] == digest and identity['key'][0] == len(data):
            return f'{store}-{model}'
    raise ValueError('publish requires a supported Windows data.win')


def extract_cia(data, ctrtool, work, model):
    package = work / 'input.cia'
    package.write_bytes(data)
    exefs = work / 'exefs'
    ivfc = work / 'romfs.ivfc'
    result = run(ctrtool, '-q', '--decompresscode', f'--exefsdir={exefs}', f'--romfs={ivfc}',
                 f'--contents={work / "content"}', package)
    contents = list(work.glob('content.*'))
    if result.stderr.strip() or len(contents) != 1 or not contents[0].name.startswith('content.0000.'):
        raise ValueError('CIA must extract cleanly and have exactly one content at index zero')
    members = {p.name: p.read_bytes() for p in exefs.iterdir() if p.is_file()}
    if set(members) != {'banner.bin', 'code.bin', 'icon.bin', 'logo.bin'} or not all(members.values()):
        raise ValueError('CIA ExeFS inventory is incomplete or has surplus files')
    image = ivfc.read_bytes()
    ncch = contents[0].read_bytes()
    if not image or data.count(image) != 1 or ncch.count(image) != 1:
        raise ValueError('CIA RomFS is not a unique plaintext image in its NCCH')
    verify_cia_meta(data, ncch, members['icon.bin'])
    scope = packed_code(data, ncch, members['code.bin'])
    if len(ncch) < 0x600 or struct.unpack_from('<I', ncch, 0x180)[0] != 0x400:
        raise ValueError('CIA NCCH has no supported code-set header')
    verify_cia_template(data, ncch, image, members, model)
    code_set = CodeSet(tuple(struct.unpack_from('<3I', ncch, at) for at in (0x210, 0x220, 0x230)),
                       struct.unpack_from('<I', ncch, 0x23c)[0])
    return image, members, scope, code_set


def require_template(data, expected, label, varies=()):
    normalized = bytearray(data)
    for start, end in varies:
        if end > len(normalized):
            raise ValueError(f'CIA {label} template is truncated')
        normalized[start:end] = bytes(end - start)
    if hashlib.sha256(normalized).hexdigest() != expected:
        raise ValueError(f'CIA {label} differs from the publish template')


def verify_cia_template(cia, ncch, image, members, model):
    """Admit the known makerom wrapper and bind its content-dependent fields."""
    policy = CIA_MODEL_SHA256[model]
    # The preceding outer extent check requires exactly one NCCH and checks the meta extent.
    require_template(cia[:0x2040], CIA_WRAPPER_SHA256, 'header', ((24, 32),))
    require_template(cia[0x2040:0x2a40], CIA_CERT_SHA256, 'certificate chain')
    # The test ticket and TMD signatures are not valid issuer signatures in the supported
    # makerom output. Ignore those signature bytes, the random ticket key/ID, and the TMD
    # record ID. Verify every dependent TMD hash and keep the rest of both templates pinned.
    ticket = cia[0x2a40:0x2dc0]
    require_template(ticket, policy['ticket'], 'ticket', CIA_TICKET_VARIABLE_RANGES)
    tmd = cia[0x2dc0:0x3900]
    require_template(tmd, policy['tmd'], 'TMD', CIA_TMD_VARIABLE_RANGES)
    if (tmd[0x1e4:0x204] != hashlib.sha256(tmd[0x204:0xb04]).digest()
            or tmd[0x208:0x228] != hashlib.sha256(tmd[0xb04:0xb34]).digest()
            or tmd[0xb0c:0xb34] != struct.pack('>Q', len(ncch)) + hashlib.sha256(ncch).digest()):
        raise ValueError('CIA TMD does not seal the package content')
    meta = len(cia) - 0x400 - len(members['icon.bin'])
    require_template(cia[meta:meta + 0x400], policy['meta'], 'meta prefix')
    require_template(members['logo.bin'], CIA_LOGO_SHA256, 'ExeFS logo')

    header, exheader = ncch[:0x200], ncch[0x200:0xa00]
    require_template(header, policy['ncch'], 'NCCH header', ((0, 0x100), (0x104, 0x108), (0x160, 0x180),
                                                           (0x1a4, 0x1a8), (0x1b0, 0x1b8), (0x1c0, 0x200)))
    require_template(exheader, policy['exheader'], 'exheader', ((0x10, 0x1c), (0x20, 0x2c), (0x30, 0x40)))
    units, = struct.unpack_from('<I', header, 0x104)
    exe_at, exe_units, _, _, fs_at, fs_units = struct.unpack_from('<6I', header, 0x1a0)
    exe_at, exe_end = exe_at * 512, (exe_at + exe_units) * 512
    fs_at, fs_end = fs_at * 512, (fs_at + fs_units) * 512
    if (units * 512 != len(ncch) or not 0xa00 <= exe_at < exe_end <= fs_at < fs_end == len(ncch)
            or ncch[fs_at:fs_end] != image or any(ncch[exe_end:fs_at])):
        raise ValueError('CIA NCCH section extents do not match the package')
    for offset, data in ((0x160, exheader[:0x400]), (0x1c0, ncch[exe_at:exe_at + 512]), (0x1e0, image[:512])):
        if header[offset:offset + 32] != hashlib.sha256(data).digest():
            raise ValueError('CIA NCCH header has an incorrect section hash')
    # The NCCH uses the application RSA-2048 key from the pinned access descriptor.
    message = bytes.fromhex('3031300d060960864801650304020105000420') + hashlib.sha256(header[0x100:]).digest()
    expected = b'\0\1' + b'\xff' * (253 - len(message)) + b'\0' + message
    signature = int.from_bytes(header[:0x100], 'big')
    modulus = int.from_bytes(exheader[0x500:0x600], 'big')
    if signature >= modulus or pow(signature, 65537, modulus).to_bytes(256, 'big') != expected:
        raise ValueError('CIA NCCH header signature differs from the publish template')


def verify_cia_meta(cia, ncch, icon):
    """Compare the package manager's SMDH copy with the admitted ExeFS icon."""
    if len(cia) < 32:
        raise ValueError('CIA header is truncated')
    head, _, _, cert, ticket, tmd, meta_size, content_size = struct.unpack_from('<IHHIIIIQ', cia)
    content_at = sum((size + 63) & ~63 for size in (head, cert, ticket, tmd))
    meta_at = content_at + ((content_size + 63) & ~63)
    if (head != 0x2020 or content_size != len(ncch)
            or cia[content_at:content_at + content_size] != ncch
            or meta_size != 0x400 + romfs_image.SMDH_SIZE
            or meta_at + meta_size != len(cia)):
        raise ValueError('CIA metadata extent or content layout is invalid')
    if cia[meta_at + 0x400:] != icon:
        raise ValueError('CIA meta icon differs from its ExeFS icon')


def packed_code(cia, ncch, decoded):
    """Locate the verified NCCH's compressed .code bytes in the outer CIA."""
    if len(ncch) < 512 or ncch[0x100:0x104] != b'NCCH' or ncch[0x18e] != 0 or cia.count(ncch) != 1:
        raise ValueError('CIA content is not a unique 512-byte-unit NCCH image')
    offset, size = struct.unpack_from('<II', ncch, 0x1a0)
    exefs, end = offset * 512, (offset + size) * 512
    if exefs < 512 or exefs + 512 > end or end > len(ncch):
        raise ValueError('invalid CIA ExeFS extent')
    code = []
    for entry in range(10):
        name, offset, size = struct.unpack_from('<8sII', ncch, exefs + entry * 16)
        if name == b'.code\0\0\0':
            start = exefs + 512 + offset
            code.append((start, start + size))
    if len(code) != 1 or not exefs + 512 <= code[0][0] < code[0][1] <= end:
        raise ValueError('invalid CIA .code extent')
    first, last = code[0]
    if ncch[first:last] == decoded:
        return ()
    base = cia.index(ncch)
    return tuple((base + first, base + last, size, digest) for size, digest in PACKED_PATHS)


def pages(size):
    return (size + PAGE - 1) // PAGE


def compare_elf(elf, cia_code, code_set):
    if (len(elf) < 52 or elf[:7] != b'\x7fELF\x01\x01\x01'
            or struct.unpack_from('<HHI', elf, 16) != (2, 40, 1)):
        raise ValueError('publish ELF must be a little-endian ARM executable')
    phoff, = struct.unpack_from('<I', elf, 28)
    entsize, count = struct.unpack_from('<HH', elf, 42)
    if entsize != 32 or phoff < 52 or phoff + count * entsize > len(elf):
        raise ValueError('publish ELF has an invalid program header table')
    headers = (struct.unpack_from('<8I', elf, phoff + i * entsize) for i in range(count))
    loads = sorted((p for p in headers if p[0] == 1), key=lambda p: p[2])
    if len(loads) != len(code_set.segments):
        raise ValueError('publish ELF PT_LOAD inventory differs from the CIA')
    for i, (header, (address, _, size)) in enumerate(zip(loads, code_set.segments)):
        _, offset, vaddr, _, filesz, memsz, flags, _ = header
        if ((vaddr, filesz, memsz, flags) != (address, size, size + (code_set.bss if i == 2 else 0), (5, 4, 6)[i])
                or offset + size > len(elf)):
            raise ValueError('publish ELF PT_LOAD layout differs from the CIA')
        at = address - TEXT_ADDRESS
        if elf[offset:offset + size] != cia_code[at:at + size]:
            raise ValueError('publish ELF PT_LOAD bytes differ from the CIA code')


def compare_code(hb, cia_code, code_set, elf=None):
    """Undo the 3DSX relocation encoding at the CIA link address, then compare the loaded code image."""
    code, rodata, data, bss = struct.unpack_from('<4I', hb, 16)
    sizes = (code, rodata, data - bss)
    text_at = romfs_image.HEADER_SIZE + 3 * romfs_image.RELOC_HEADER_SIZE
    tables_at = text_at + sum(sizes)
    mapped, source, address = bytearray(), text_at, TEXT_ADDRESS
    if bss != code_set.bss:
        raise ValueError('CIA and 3DSX BSS sizes differ')
    for i, size in enumerate(sizes):
        if code_set.segments[i] != (address, pages(size), size):
            raise ValueError('CIA and 3DSX code-set layouts differ')
        segment = bytearray(hb[source:source + size])
        counts = struct.unpack_from('<2I', hb, romfs_image.HEADER_SIZE + i * romfs_image.RELOC_HEADER_SIZE)
        targets = set()
        for kind, count in enumerate(counts):
            word = 0
            for _ in range(count):
                skip, patch = struct.unpack_from('<2H', hb, tables_at)
                tables_at += 4
                word += skip
                if word + patch > size // 4:
                    raise ValueError('3DSX relocation runs outside its initialized segment')
                for at in range(4 * word, 4 * (word + patch), 4):
                    value, = struct.unpack_from('<I', segment, at)
                    if at in targets or value >= 1 << 28:
                        raise ValueError('duplicate or unsupported 3DSX relocation')
                    targets.add(at)
                    adjusted = value + TEXT_ADDRESS if kind == 0 else value - (address - TEXT_ADDRESS + at)
                    struct.pack_into('<I', segment, at, adjusted & 0xffffffff)
                word += patch
        mapped.extend(segment)
        mapped.extend(bytes(pages(size) * PAGE - size))
        source += size
        address += pages(size) * PAGE
    if mapped != cia_code:
        raise ValueError('3DSX code differs from the CIA after relocation')
    if elf is not None:
        compare_elf(elf, cia_code, code_set)


def romfs_pair(hb, cia, ctrtool, work, elf=None, *, model):
    offset, _, files = romfs_image.package(hb)
    raw = hb[offset:]
    image, exefs, private_code, code_set = extract_cia(cia, ctrtool, work, model)
    expected = io.BytesIO()
    romfs_image.packer.write_ivfc(io.BytesIO(raw), expected)
    if expected.getvalue() != image:
        raise ValueError('CIA RomFS differs from the 3DSX canonical RomFS or its IVFC hashes')
    compare_code(hb, exefs['code.bin'], code_set, elf)
    return offset, raw, {name[1:]: data for name, data in files.items()}, image, exefs, private_code


def cmake_paths(cmake, *paths):
    """MSYS CMake launched by native Python needs paths in its own mount namespace."""
    cygpath = Path(cmake).with_name('cygpath.exe')
    if cygpath.is_file():
        present = [path for path in paths if path]
        converted = os.fsdecode(run(cygpath, '-au', '--', *present).stdout).splitlines()
        if len(converted) != len(present) or any(not path.startswith('/') for path in converted):
            raise ValueError('cygpath did not convert every HOME metadata input')
        replacements = dict(zip(present, converted))
        return [replacements.get(path, path) for path in paths]
    return paths


def verify_home(model, assets, smdhtool, bannertool, hb_smdh, exefs, work, rebuild=None, *, source=ROOT):
    icon = assets / f'icon-undertale-{model}.png'
    banner = assets / f'banner-undertale-{model}.png'
    sound = assets / 'banner.wav'
    smdh, icn, bnr = (work / f'expected.{suffix}' for suffix in ('smdh', 'icn', 'bnr'))
    script = source / 'platform/3ds/smdh.cmake'
    cmake = shutil.which('cmake')
    if not cmake:
        raise ValueError('cmake is required to verify the HOME metadata')
    flags = 'visible,allow3d,recordusage' + (',new3ds' if model == 'n3ds' else '')
    root, script, icon, git, hb_tool, cia_tool, hb_out, cia_out, identity = cmake_paths(
        cmake, source, script, icon, shutil.which('git') or '', smdhtool, bannertool, smdh, icn, rebuild or '')
    # A publish build always carries the release label (build.sh publish sets CTRPORT_SMDH_RELEASE_LABEL).
    common = [f'-DROOT={root}', '-DGAME=undertale', f'-DMODEL={model}', '-DNAME=UNDERTALE',
              f'-DICON={icon}', f'-DGIT_EXECUTABLE={git}', f'-DREBUILD_IDENTITY={identity}', '-DRELEASE_LABEL=ON']
    for mode, tool, path in (('3dsx', hb_tool, hb_out), ('cia', cia_tool, cia_out)):
        # smdh.cmake already limits each of four Git calls and the packager to 600 s.
        run(cmake, *common, f'-DMODE={mode}', f'-DTOOL={tool}', f'-DOUT={path}', f'-DFLAGS={flags}',
            '-P', script, timeout=3600)
    run(bannertool, 'makebanner', '-i', banner, '-a', sound, '-o', bnr)
    for label, actual, path in (('3DSX SMDH', hb_smdh, smdh), ('CIA icon', exefs['icon.bin'], icn)):
        if (len(actual) != romfs_image.SMDH_SIZE or actual[:4] != b'SMDH'
                or path.read_bytes() != actual):
            raise ValueError(f'{label} differs from approved HOME title or icon')
    if bnr.read_bytes() != exefs['banner.bin']:
        raise ValueError('CIA banner or chime differs from approved HOME inputs')


def embed_ranges(raw, files, approved, base):
    ranges = []
    for name, spans in approved.items():
        value = files[name]
        if raw.count(value) != 1:
            raise ValueError(f'cannot uniquely locate approved RomFS member {name}')
        start = base + raw.index(value)
        ranges.extend((start + lo, start + hi) for lo, hi in spans)
    return ranges


def verify_build(arm, game_data, build, ctrtool, smdhtool, bannertool, work, pins=None, elf=None, *, rebuild=None,
                 check_staging=False):
    import check_release as gate

    store, model = arm.split('-')
    hb_path, cia_path = (build / f'undertale-3ds-{model}.{ext}' for ext in ('3dsx', 'cia'))
    hb, cia = hb_path.read_bytes(), cia_path.read_bytes()
    policy = rf.prebuilt_policy(ROOT)
    patterns = content.dictionary([content.game_snapshot(game_data / 'data.win', store, policy)])
    elf_path = elf if elf is not None else build / 'undertale-3ds.elf'
    elf_data = elf_path.read_bytes() if elf is not None or elf_path.is_file() else None
    offset, raw, files, image, exefs, private_code = romfs_pair(hb, cia, ctrtool, work, elf_data, model=model)
    hits = rf.romfs_member_hits(arm, files, gate.data_hashes(), ROOT)
    if pins is not None:
        entry = pins['arms'].get(arm)
        if entry is None:
            raise ValueError(f'no RomFS pins for {arm}')
        seen = {name: (len(data), content.sha(data)) for name, data in files.items()}
        hits.extend(rf.compare_pins(arm, seen, entry['files']))
    if hits:
        return hits
    if check_staging:
        staged = build / 'compose/release/undertale.cpk'
        if staged.read_bytes() != files[rf.COMPOSER_PACK]:
            raise ValueError('packaged composer bytes differ from compose/release/undertale.cpk')
    art = work / 'art'
    stage_home(store, game_data, art, policy)
    smdh_offset, = struct.unpack_from('<I', hb, 0x20)
    verify_home(model, art, smdhtool, bannertool, hb[smdh_offset:offset], exefs, work, rebuild)
    approved = content.approved_romfs(arm, files, ROOT)
    hb_ranges = embed_ranges(raw, files, approved, offset)
    if image.count(raw) != 1:
        raise ValueError('cannot uniquely locate canonical RomFS inside CIA IVFC')
    cia_ranges = embed_ranges(raw, files, approved, cia.index(image) + image.index(raw))
    hits.extend(content.findings(hb_path.name, hb, patterns, approved=hb_ranges, code_end=smdh_offset))
    hits.extend(content.findings(cia_path.name, cia, patterns, approved=cia_ranges, private_code=private_code))
    for name, data in exefs.items():
        hits.extend(content.findings(cia_path.name + '!' + name, data, patterns,
                                     code_end=len(data) if name == 'code.bin' else 0))
    for name, data in files.items():
        hits.extend(content.findings('RomFS/' + name, data, patterns, approved=approved.get(name, ())))
    return hits


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode', choices=('stage-home', 'verify-build', 'verify'))
    p.add_argument('arm', choices=sorted(rf.REQUIRED) + ['o3ds', 'n3ds'])
    p.add_argument('--game-data', required=True, type=Path)
    p.add_argument('--build', required=True, type=Path)
    p.add_argument('--tools', type=Path, help='devkitPro tools/bin, required for verify')
    p.add_argument('--pins', type=Path, help='existing release RomFS pins, required for final admission')
    p.add_argument('--elf', type=Path, help='also compare this ELF (defaults to the publish build ELF when present)')
    p.add_argument('--rebuild-arm', choices=sorted(rf.REQUIRED), help='use the matching source archive HOME identity')
    p.add_argument('--build-word', action='append', default=[], help='publish build argument, in recipe order')
    p.add_argument('--source-url', help='exact CTRPORT_RELEASE_SOURCE_URL used by the build')
    args = p.parse_args(argv)
    if args.mode == 'verify' and (not args.pins or args.arm not in rf.REQUIRED):
        p.error('verify requires an explicit store-model arm and --pins')
    arm = args.arm
    try:
        policy = rf.prebuilt_policy(ROOT)
        if arm in ('o3ds', 'n3ds'):
            arm = arm_for_model(arm, args.game_data, policy)
        store, model = arm.split('-')
        rebuild = None
        recipe = None
        if (args.source_url or args.build_word) and (not args.source_url or 'publish' not in args.build_word):
            raise ValueError('publish recipe requires a source URL and the build words')
        if args.rebuild_arm:
            if args.rebuild_arm != arm or (ROOT / '.git').exists() or (ROOT / '.git').is_symlink():
                raise ValueError('publish rebuild needs an extracted archive and matching store and model')
            rebuild = ROOT / 'generated' / arm / 'rebuild.json'
            if not rebuild.is_file():
                raise ValueError(f'source archive has no publish rebuild identity for {arm}')
            recipe = read_rebuild_recipe(rebuild, arm, require_play=True)
            if (args.build_word, args.source_url) != (recipe['build_words'], recipe['source_url']):
                raise ValueError(f'publish rebuild needs the build words and CTRPORT_RELEASE_SOURCE_URL from {rebuild}')
        if args.mode == 'stage-home':
            stage_home(store, args.game_data, args.build / 'publish-home', policy)
        else:
            if not args.tools:
                p.error('verify requires --tools')
            suffix = '.exe' if os.name == 'nt' else ''
            tools = [args.tools / (name + suffix) for name in ('ctrtool', 'smdhtool', 'bannertool')]
            if recipe:
                hashes = verify_rebuild_outputs(args.build, model, recipe)
            with TemporaryDirectory(prefix='prebuilt-check-', dir=args.build) as folder:
                hits = verify_build(arm, args.game_data, args.build, *tools, Path(folder),
                                    rf.read_pins(args.pins) if args.pins else None, args.elf,
                                    rebuild=rebuild, check_staging=args.mode == 'verify-build')
            for hit in hits:
                print('{member}: {rule}: {evidence}'.format(**hit))
            if hits:
                print(f'PREBUILT FAIL {arm} ({len(hits)} findings)')
                return 1
            if recipe:
                print(f'PUBLISH REBUILD MATCH {arm}: ' + ', '.join(f'{key}={digest}' for key, digest in hashes.items()))
            elif args.mode == 'verify-build' and args.source_url:
                hashes = rebuild_output_hashes(args.build, model)
                hashes[AOT_PLAY_HASH] = play_table_hash(args.build, model)
                record = dict(arm=arm, build_words=args.build_word, source_url=args.source_url, **hashes)
                (args.build / PUBLISH_RECIPE).write_bytes((json.dumps(record) + '\n').encode('ascii'))
    except (OSError, ValueError, KeyError, romfs_image.Bad, struct.error, subprocess.SubprocessError) as exc:
        print(f'PREBUILT FAIL {arm}: {exc}', file=sys.stderr)
        return 2
    print(f'PREBUILT PASS {arm} {args.mode}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
