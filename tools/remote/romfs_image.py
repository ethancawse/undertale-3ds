"""A 3DSX's RomFS, read the way the console finds its files, and refused unless the build's own packer would write it.

    package(data) -> (RomFS offset, directory paths, {file path: bytes})   paths are '/legal/LICENSE' style
    catalog(files) -> the scene catalog text the runner parses (bench_scenes.txt, then bench-supplement.txt when the
                      runner loads it), or a reason it has none; supplement_loaded(files) says whether it does

The extended 3DSX header must be exactly what 3dsxtool writes: the relocation headers, code, rodata, data and
relocation tables, then the SMDH, then the RomFS, each starting where the one before ends, and the RomFS running to the
end of the file. The RomFS is walked from the root through child and sibling links (each entry at most once, every
link inside its table), every name checked as a path component, and then the whole image must equal what
tools/buildcache/romfs.py writes for those directories and files: so the hash buckets and chains libctru's lookup
follows (romfs_dev searchForFile/searchForDir), the sibling order, the offsets, the alignment gaps and the end all
match, and nothing is hidden in a gap or past the last file. Raises Bad with the first reason.
"""
import io
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'buildcache'))
import romfs as packer  # noqa: E402  (the build's RomFS writer: CMakeLists.txt packs every RomFS with it)

NONE = 0xFFFFFFFF
HEADER_SIZE, RELOC_HEADER_SIZE, SMDH_SIZE = 44, 8, 0x36C0
PRIMARY, SUPPLEMENT = '/bench_scenes.txt', '/bench-supplement.txt'
# coverageParseScenes (ctr_coverage.c) skips a supplement that is empty or larger than this, and parses the rest.
SUPPLEMENT_MAX = 1024 * 1024
WINDOWS_RESERVED = {'con', 'prn', 'aux', 'nul'} | {'com%d' % i for i in range(1, 10)} | {'lpt%d' % i for i in range(1, 10)}


class Bad(Exception):
    pass


def need(ok, message, *args):
    if not ok:
        raise Bad(message % args if args else message)


def romfs_offset(data):
    """Where the RomFS starts, after checking every boundary the extended header advertises."""
    need(len(data) >= HEADER_SIZE and data[:4] == b'3DSX', 'not a 3DSX')
    header, reloc_header, _, _, code, rodata, data_size, bss = struct.unpack_from('<HHIIIIII', data, 4)
    need(header == HEADER_SIZE, '3DSX header is %d bytes, not the extended %d (no RomFS)', header, HEADER_SIZE)
    need(reloc_header == RELOC_HEADER_SIZE, '3DSX relocation header size %d, not %d', reloc_header, RELOC_HEADER_SIZE)
    need(bss <= data_size, '3DSX bss (%d) is larger than its data segment (%d)', bss, data_size)
    smdh, smdh_size, fs = struct.unpack_from('<III', data, 0x20)
    relocs_at = HEADER_SIZE
    need(relocs_at + 3 * RELOC_HEADER_SIZE <= len(data), '3DSX relocation headers run past the file')
    relocs = sum(sum(struct.unpack_from('<II', data, relocs_at + i * RELOC_HEADER_SIZE)) for i in range(3))
    end = relocs_at + 3 * RELOC_HEADER_SIZE + code + rodata + (data_size - bss) + 4 * relocs
    need(smdh == end, '3DSX SMDH offset %#x is not where code and relocations end (%#x)', smdh, end)
    need(smdh_size in (0, SMDH_SIZE), '3DSX SMDH size %d (an SMDH is %d bytes)', smdh_size, SMDH_SIZE)
    need(not smdh_size or data[smdh:smdh + 4] == b'SMDH', '3DSX has no SMDH at its SMDH offset %#x', smdh)
    need(fs == smdh + smdh_size, '3DSX RomFS offset %#x is not where the SMDH ends (%#x)', fs, smdh + smdh_size)
    need(fs + 40 <= len(data), '3DSX RomFS offset %#x leaves no RomFS header', fs)
    return fs


def component(name, where):
    """A name the packer can be given back as a file or directory on any host (Windows included)."""
    need(name and name not in ('.', '..') and not name.startswith('.'), '%s: name %r', where, name)
    need(not any(c in name for c in '/\\:*?"<>|') and all(ord(c) >= 32 for c in name), '%s: name %r', where, name)
    need(name[-1] not in ' .' and name.split('.')[0].lower() not in WINDOWS_RESERVED, '%s: name %r', where, name)
    return name


def walk(rom):
    """(directory paths, {file path: bytes}) through the root's child and sibling links."""
    need(len(rom) >= 40, 'RomFS header is cut off')
    h = struct.unpack_from('<10I', rom, 0)
    need(h[0] == 40, 'RomFS level-3 header size %d, not 40', h[0])
    for start, size in zip(h[1:9:2], h[2:9:2]):
        need(start >= 40 and size % 4 == 0 and start + size <= len(rom), 'RomFS table %#x+%#x outside the image',
             start, size)
    dir_meta, file_meta, data_base = rom[h[3]:h[3] + h[4]], rom[h[7]:h[7] + h[8]], h[9]
    need(data_base <= len(rom), 'RomFS file data offset %#x outside the image', data_base)

    def entry(table, at, fixed, kind):
        need(at % 4 == 0 and at + fixed <= len(table), '%s link %#x outside its table', kind, at)
        length, = struct.unpack_from('<I', table, at + fixed - 4)
        need(length % 2 == 0 and at + fixed + length <= len(table), '%s entry %#x name length %d', kind, at, length)
        try:
            name = table[at + fixed:at + fixed + length].decode('utf-16-le')
        except UnicodeDecodeError:
            raise Bad('%s entry %#x name is not UTF-16' % (kind, at)) from None
        return table[at:at + fixed], name

    budget = len(dir_meta) // 24 + len(file_meta) // 32  # no walk visits more entries than the tables can hold
    raw, name = entry(dir_meta, 0, 24, 'directory')
    need(name == '' and struct.unpack_from('<I', raw)[0] == 0, 'RomFS root directory entry is not the root')
    dirs, files, seen_dirs, seen_files, todo, steps = ['/'], {}, {0}, set(), [(0, '')], 0
    while todo:
        at, path = todo.pop()
        _, _, child, first_file, _ = struct.unpack_from('<5I', entry(dir_meta, at, 24, 'directory')[0])
        names = set()
        for link, kind in ((child, 'directory'), (first_file, 'file')):
            while link != NONE:
                steps += 1
                need(steps <= budget, 'RomFS links run past the %d entries its tables can hold', budget)
                seen = seen_dirs if kind == 'directory' else seen_files
                need(link not in seen, '%s %#x is reached twice (a loop)', kind, link)
                seen.add(link)
                raw, name = entry(dir_meta if kind == 'directory' else file_meta, link,
                                  24 if kind == 'directory' else 32, kind)
                full = path + '/' + component(name, (path or '') + '/')
                need(name.lower() not in names, '%s: two names differ only in case (%r)', path or '/', name)
                names.add(name.lower())
                need(struct.unpack_from('<I', raw)[0] == at, '%s %s names another parent', kind, full)
                if kind == 'directory':
                    dirs.append(full)
                    todo.append((link, full))
                    link = struct.unpack_from('<I', raw, 4)[0]
                else:
                    _, sibling, offset, size = struct.unpack_from('<IIQQ', raw)
                    need(data_base + offset + size <= len(rom), 'file %s data runs past the image', full)
                    files[full] = rom[data_base + offset:data_base + offset + size]
                    link = sibling
    return dirs, files


def canonical(dirs, files):
    """What tools/buildcache/romfs.py writes for these directories and files."""
    with tempfile.TemporaryDirectory(prefix='romfs-image-') as folder:
        root = Path(folder) / 'romfs'
        root.mkdir()
        for path in dirs[1:]:
            root.joinpath(*path.split('/')[1:]).mkdir()
        for path, data in files.items():
            root.joinpath(*path.split('/')[1:]).write_bytes(data)
        out = io.BytesIO()
        packer.write_raw(root, out)
        return out.getvalue()


def package(data):
    """(RomFS offset, directory paths, {file path: bytes}) of a 3DSX whose RomFS is exactly the packer's."""
    off = romfs_offset(data)
    rom = bytes(data[off:])
    dirs, files = walk(rom)
    expected = canonical(dirs, files)
    if rom != expected:
        diff = next((i for i in range(min(len(rom), len(expected))) if rom[i] != expected[i]),
                    min(len(rom), len(expected)))
        raise Bad('RomFS is not what the build packer writes for its own %d directories and %d files (%d vs %d '
                  'bytes, first difference at RomFS byte %#x)' % (len(dirs), len(files), len(rom), len(expected), diff))
    return off, dirs, files


def supplement_loaded(files):
    """Whether the runner appends bench-supplement.txt (coverageParseScenes: present, 1 B to SUPPLEMENT_MAX). When it
    does, it then drops every entry whose ID an earlier entry already has (the primary list wins)."""
    return 0 < len(files.get(SUPPLEMENT, b'')) <= SUPPLEMENT_MAX


def catalog(files):
    """(scene catalog text, None), or (None, why there is none): the text BenchScene_parseList gets. That is
    bench_scenes.txt (CtrBench_readRomfs), then a newline and bench-supplement.txt when supplement_loaded, as one C
    string, so the parse stops at the first NUL. A lab build always packs both lists."""
    missing = [p[1:] for p in (PRIMARY, SUPPLEMENT) if p not in files]
    if missing:
        return None, 'its RomFS has no %s, so its scene catalog is incomplete' % ' or '.join(missing)
    if not files[PRIMARY]:
        return None, 'its RomFS scene list is empty (a publish build)'
    text = files[PRIMARY].split(b'\0', 1)[0]
    if supplement_loaded(files):
        text = (text + b'\n' + files[SUPPLEMENT]).split(b'\0', 1)[0]
    try:
        return text.decode('utf-8'), None
    except UnicodeDecodeError:
        return None, 'its RomFS scene lists are not UTF-8'
