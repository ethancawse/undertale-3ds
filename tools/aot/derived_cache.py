"""A cache shared by build trees for the tables build.sh derives from the game data: the AOT code tools/aot/prepare.py
generates and the font and item tables tools/aot/fontverdict.py build_tables writes (linkspeed: about 1,300 s of
DELTARUNE's graphics preparation and 1,200 s of its New 3DS AOT code on every link of a fresh export).

The key combines the caller's input fingerprints, the complete AOT tool directory (including late imports and the
GOG Smart profile), the recognition table, Python, and generator environment. Each atomic entry carries a versioned
receipt binding that key and producer to the inventory and bytes. The cache is trimmed least recently used.

build.sh passes --cache-dir <CTRPORT_CCACHE_DIR>-derived, or --cache-off with the reason: a release build
(CTRPORT_RELEASE_SOURCE_URL) always runs these generators.
"""
import hashlib
import json
import os
from pathlib import Path
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'buildcache'))
try:
    import compile_cache as cc
finally:
    sys.path.pop(0)

VERSION = 2
HERE = Path(os.path.abspath(__file__)).parent
ROOT = HERE.parents[1]
# The environment the generators read (prepare.py's fingerprint has them too).
ENVIRONMENT = ('CTRPORT_AOT_', 'CTRPORT_WEIRDSHD_', 'GMLAOT_')


def report(message):
    print('derived cache: ' + message, flush=True)


def file_sha(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def code_files(include_recognition):
    """Every AOT source and data file, including ones imported or read only on a cold build."""
    files = {'tools/aot/' + p.relative_to(HERE).as_posix(): p for p in HERE.rglob('*')
             if p.is_file() and '__pycache__' not in p.parts and not p.name.startswith('test_') and p.suffix != '.pyc'}
    files['tools/buildcache/compile_cache.py'] = Path(cc.__file__)
    if include_recognition:
        import data_versions
        files['platform/3ds/data_versions.inc'] = data_versions.TABLE
    return files


def code_digest(include_recognition=True):
    h = hashlib.sha256()
    for name, path in sorted(code_files(include_recognition).items()):
        try:
            sha = file_sha(path)
        except FileNotFoundError:
            sha = 'absent'
        h.update(('%s %s\n' % (name, sha)).encode('utf-8'))
    return h.hexdigest()


def encode(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':')).encode('utf-8')


def inventory(files):
    return [[name, len(data), hashlib.sha256(data).hexdigest()] for name, data in sorted(files)]


def input_key(kind, inputs, producer):
    environment = sorted((k, v) for k, v in os.environ.items() if k.startswith(ENVIRONMENT))
    value = [VERSION, kind, sys.version, sys.platform, sys.flags.optimize, sys.flags.utf8_mode,
             producer, environment, inputs]
    return hashlib.sha256(encode(value)).hexdigest()


class Cache:
    def __init__(self, directory):
        self.dir = os.path.abspath(directory)
        self.max_bytes = int(float(os.environ.get('CTRPORT_CCACHE_MAX_GB') or cc.DEFAULT_MAX_GB) * (1 << 30))
        self.producer = code_digest()

    def key(self, kind, inputs):
        """The entry for kind (a table's name) made from inputs (JSON values) by this tree's generator code."""
        return input_key(kind, inputs, self.producer)

    def load(self, key, expected=None):
        """[(name, bytes)] of the entry, or None when there is none or it is damaged."""
        path = cc.entry_path(self.dir, key)
        try:
            with open(path, 'rb') as f:
                data = f.read()
        except OSError:
            return None
        try:
            files, stdout, stderr, producer = cc._unpack_result(data)
            name, raw = files.pop(0)
            if (name != 'receipt' or stdout or stderr or producer != self.producer
                    or json.loads(raw) != [VERSION, key, inventory(files)]):
                return None
            names = output_names(files)
            if expected is not None and names != set(expected):
                return None
        except (ValueError, TypeError, KeyError, IndexError, OverflowError, AttributeError, RecursionError):
            return None
        try:
            os.utime(path, None)
        except OSError:
            pass  # recency is advisory
        return files

    def store(self, key, files):
        """Keep files ([(name, bytes)]) as the entry; False when it could not be written (the build goes on)."""
        path = cc.entry_path(self.dir, key)
        try:
            output_names(files)
            receipt = encode([VERSION, key, inventory(files)])
            os.makedirs(os.path.dirname(path), exist_ok=True)
            if not cc.atomic_write(path, cc._pack_result([('receipt', receipt), *files], b'', b'', self.producer)):
                return False
            cc.trim(self.dir, self.max_bytes)
        except (ValueError, OSError) as e:
            report('could not store %s (%s)' % (key[:12], e))
            return False
        return True


def from_args(cache_dir, cache_off):
    """The cache build.sh asked for (--cache-dir), or None, said once (--cache-off REASON, or neither)."""
    if cache_dir and not cache_off:
        return Cache(cache_dir)
    report('off (%s)' % (cache_off or 'no --cache-dir'))
    return None


def output_names(files):
    names = set()
    folded = set()
    for name, _ in files:
        parts = name.split('/')
        if (any(not p or p.endswith(('.', ' ')) for p in parts) or any(c in name for c in '\\:')
                or name.casefold() in folded or name == 'receipt'):
            raise ValueError('bad entry file name: %r' % name)
        names.add(name)
        folded.add(name.casefold())
    return names


def read_outputs(folder, select=None):
    """Read the producer-owned files. Unrelated build products can share the destination."""
    folder = Path(folder)
    files = []
    for path in sorted(folder.rglob('*')):
        name = path.relative_to(folder).as_posix()
        if select is not None and not select(name):
            continue
        if path.is_symlink() or not (path.is_dir() or path.is_file()):
            raise ValueError('invalid output: %s' % path)
        if path.is_file():
            files.append((name, path.read_bytes()))
    return files


def restore(folder, files):
    """Write and verify an entry inside a fresh staging directory."""
    output_names(files)
    for name, data in files:
        path = Path(folder) / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
    if inventory(read_outputs(folder)) != inventory(files):
        raise ValueError('restored output inventory or bytes differ from receipt')


def install(folder, staged, files, select):
    names = output_names(files)
    folder = Path(folder)
    for name, _ in read_outputs(folder, select):
        if name not in names:
            (folder / name).unlink()
    for name in sorted(names):
        output = folder / name
        output.parent.mkdir(parents=True, exist_ok=True)
        os.replace(staged / name, output)


def stamp_matches(stamp, key, folder, select):
    try:
        return stamp.read_bytes() == encode([VERSION, key, inventory(read_outputs(folder, select))])
    except (OSError, ValueError):
        return False


def write_stamp(stamp, key, files):
    if not cc.atomic_write(str(stamp), encode([VERSION, key, inventory(files)])):
        raise OSError('could not install output receipt: %s' % stamp)
