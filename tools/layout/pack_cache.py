"""Direct lookup for build_scenes.py. Only successful, fully recorded runs are stored."""
from contextlib import nullcontext, redirect_stderr
from copy import copy
import hashlib
import io
import json
import os
from pathlib import Path
import re
import stat
import struct
import sys
from tempfile import TemporaryDirectory

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'buildcache'))
try:
    import compile_cache as cc
finally:
    sys.path.pop(0)

VERSION = 4
RECEIPT_VERSION = 1
KEY = re.compile(r'[0-9a-f]{64}')
PATH_ARGS = {'data', 'data_win', 'spec', 'compose_dir', 'names', 'extra_legacy_scenes', 'extra_compose_scenes'}


def report(message):
    print('pack cache: ' + ' '.join(message.splitlines()), flush=True)


def encode(value):
    return json.dumps(value, sort_keys=True, separators=(',', ':')).encode('ascii')


def digest(value):
    return hashlib.sha256(encode(value)).hexdigest()


def absolute(path):
    return Path(os.path.abspath(os.fsdecode(path)))


def file_state(path):
    """Hash bytes even when size and timestamps match. None records an unsuccessful open."""
    try:
        with path.open('rb') as f:
            if not stat.S_ISREG(os.fstat(f.fileno()).st_mode):
                raise OSError('not a regular file: %s' % path)
            h = hashlib.sha256()
            size = 0
            for chunk in iter(lambda: f.read(1 << 20), b''):
                h.update(chunk)
                size += len(chunk)
            return [size, h.hexdigest()]
    except (FileNotFoundError, NotADirectoryError):
        return None


def directory_state(path):
    try:
        return sorted(os.listdir(path))
    except (FileNotFoundError, NotADirectoryError):
        return None


def import_directory_state(path):
    names = directory_state(path)
    if names is not None and '__pycache__' in names:
        # The producer runs with a private, unused pycache prefix. The normal
        # bytecode directory can't change its import resolution.
        names.remove('__pycache__')
    return names


def source_modules(root):
    return {p for mod in tuple(sys.modules.values())
            for source in [getattr(mod, '__file__', None)] if isinstance(source, str)
            for p in [absolute(source)] if p.suffix == '.py' and root in p.parents}


class Trace:
    def __init__(self, root, script):
        self.root = root
        self.bytecode = absolute(sys.pycache_prefix)
        self.files = {path: file_state(path) for path in source_modules(root) | {script}}
        # The helper already imported from layout/. Its import finder may reuse a directory listing during build().
        # Record the project search directories even when a later import produces no fresh listdir audit event.
        search = {absolute(path) for path in sys.path if path}
        self.import_dirs = {path: import_directory_state(path) for path in search if root == path or root in path.parents}
        self.dirs = {}
        self.writes = set()
        self.active, self.error = True, None

    def path_id(self, path):
        return path.relative_to(self.root).as_posix() if path == self.root or self.root in path.parents else str(path)

    def path(self, name):
        return self.root / name

    def audit(self, event, args):
        if not self.active:
            return
        self.active = False
        try:
            if event == 'open' and not isinstance(args[0], int):
                path = absolute(args[0])
                if self.bytecode in path.parents:
                    return  # imports run from source, with bytecode reads and writes redirected here
                if args[2] & (os.O_WRONLY | os.O_RDWR | os.O_CREAT | os.O_TRUNC):
                    if path not in self.writes and not args[2] & (os.O_TRUNC | os.O_EXCL):
                        self.error = 'write may depend on previous contents: %s' % path
                    self.writes.add(path)
                elif path not in self.writes and path not in self.files:
                    self.files[path] = file_state(path)
            elif event in ('os.listdir', 'os.scandir') and not isinstance(args[0], int):
                path = absolute('.' if args[0] is None else args[0])
                caller = sys._getframe(1).f_globals.get('__name__')
                if caller in ('_frozen_importlib_external', 'importlib._bootstrap_external'):
                    if path not in self.import_dirs:
                        self.import_dirs[path] = import_directory_state(path)
                elif path not in self.dirs:
                    self.dirs[path] = directory_state(path)
            elif event == 'os.rename':
                src, dst = map(absolute, args[:2])
                if src in self.writes:
                    self.writes.remove(src)
                    self.writes.add(dst)
                else:
                    self.error = 'rename of an unrecorded file'
            elif event == 'os.remove':
                self.writes.discard(absolute(args[0]))
            elif event in ('subprocess.Popen', 'os.system', 'os.exec', 'os.posix_spawn', 'mmap.__new__'):
                self.error = 'unrecorded file access via %s' % event
        except (OSError, ValueError) as exc:
            self.error = 'input audit failed: %s' % exc
        finally:
            self.active = True

    def snapshot(self, script):
        if self.error:
            raise ValueError(self.error)
        modules = source_modules(self.root) | {script}
        sources = {}
        for path in modules:
            state = file_state(path)
            if state is None or self.files.get(path) != state:
                raise ValueError('module source changed or was not recorded: %s' % path)
            sources[self.path_id(path)] = state
        files = {self.path_id(p): state for p, state in self.files.items() if p not in modules}
        dirs = {self.path_id(p): state for p, state in self.dirs.items()}
        imports = {self.path_id(p): state for p, state in self.import_dirs.items()}
        changed = (mismatch(self, files, file_state) or mismatch(self, dirs, directory_state)
                   or mismatch(self, imports, import_directory_state))
        if changed:
            raise ValueError('input changed while building: %s' % changed)
        return sources, files, dirs, imports


def mismatch(trace, records, state_of):
    for name, recorded in sorted(records.items()):
        if state_of(trace.path(name)) != recorded:
            return name
    return None


def requested_outputs(args):
    outputs = {}
    if args.out:
        outputs[('table', '')] = absolute(args.out)
    if args.compose_out:
        for suffix in ('', '.info.json', '.play.json'):
            outputs[('pack', suffix)] = absolute(args.compose_out + suffix)
    return outputs


def output_id(path, bases):
    # The pack and table have named stems. An additional sibling may also be restored beside its stem.
    for role, base in bases.items():
        if path.parent == base.parent and (path.name == base.name or path.name.startswith(base.name + '.')):
            return role, path.name[len(base.name):]
    for role, base in bases.items():
        if path.parent == base.parent:
            return role, '/' + path.name
    raise ValueError('write outside the requested output directories: %s' % path)


def output_path(label, bases):
    role, suffix = label
    base = bases[role]
    if suffix.startswith('/'):
        name = suffix[1:]
        if name in ('', '.', '..') or Path(name).name != name:
            raise ValueError('invalid output name')
        return base.with_name(name)
    if suffix and (not suffix.startswith('.') or Path(suffix).name != suffix):
        raise ValueError('invalid output suffix')
    return base.with_name(base.name + suffix)


def arguments(args, trace, bases):
    options = {}
    for name, value in vars(args).items():
        if name in ('out', 'compose_out', 'pack_cache_dir', 'pack_cache_off'):
            continue
        if name in PATH_ARGS and value is not None:
            value = ([trace.path_id(absolute(p)) for p in value] if isinstance(value, list)
                     else trace.path_id(absolute(value)))
        options[name] = value
    # Python's audit hook does not see environment reads, including at module import time.
    environment = sorted((name, value) for name, value in os.environ.items()
                         if name.startswith(('CTRPORT_', 'GMLAOT_', 'BS_'))
                         and name not in ('CTRPORT_RELEASE_PACK_CACHE_DIR', 'CTRPORT_RELEASE_PACK_CACHE_COLD'))
    # play_manifest serializes the pack basename. Directory locations can move freely.
    pack = bases.get('pack')
    return [VERSION, sys.version, sys.platform, sys.flags.optimize, sys.flags.utf8_mode,
            trace.path_id(Path.cwd()), options, environment, sorted(bases), pack.name if pack else None,
            sorted((role, p.name) for role, p in bases.items()) if args.pack_cache_release else None,
            len({p.parent for p in bases.values()})]


def read_manifest(path):
    try:
        data = Path(path).read_bytes()
    except FileNotFoundError:
        return 'no entry for these arguments', []
    except OSError:
        return 'unreadable entry manifest', []
    try:
        variants = json.loads(data[len(cc.MANIFEST_MAGIC):])
        if (not data.startswith(cc.MANIFEST_MAGIC) or not isinstance(variants, list)
                or not 0 < len(variants) <= cc.MAX_VARIANTS or not all(
                    isinstance(v['checks'], list) and KEY.fullmatch(v['result']) and v['root'] is None for v in variants)):
            raise ValueError('bad manifest')
    except (ValueError, TypeError, KeyError, RecursionError):
        return 'corrupt entry manifest', []
    return None, variants


def variant_mismatch(variant, seed, trace, checked):
    kinds = {'module': (file_state, 'module changed'), 'file': (file_state, 'input changed'),
             'import-directory': (import_directory_state, 'import directory changed'),
             'directory': (directory_state, 'input directory changed')}
    checks = variant['checks']
    try:
        modules = {name: state for kind, name, state in checks if kind == 'module'}
        if (not modules or digest(modules) != variant['producer']
                or cc._result_key(digest([seed, modules]), checks, None) != variant['result']):
            return 'corrupt entry checks', 0
        if not {trace.path_id(p) for p in trace.files} <= modules.keys():
            return 'project import resolution changed', 0
        for kind, name, state in checks:
            state_of, message = kinds[kind]
            path = trace.path(name)
            item = state_of, path
            if item not in checked:
                checked[item] = state_of(path)
            if checked[item] != state:
                return '%s: %s' % (message, name), 0
    except (ValueError, TypeError, KeyError):
        return 'corrupt entry checks', 0
    except OSError as exc:
        return 'unreadable recorded input: %s' % exc, 0
    return None, len(checks) - len(modules)


def output_records(files):
    return [[name, len(data), hashlib.sha256(data).hexdigest()] for name, data in files]


def stage_outputs(folder, required):
    return {label: folder / path.name for label, path in required.items()}


def check_stage(folder, staged, records):
    if set(folder.iterdir()) != set(staged.values()):
        raise ValueError('staged inventory differs from the requested outputs')
    for label, size, sha in records:
        path = staged[tuple(label)]
        if path.is_symlink() or file_state(path) != [size, sha]:
            raise ValueError('staged output differs from the receipt: %s' % path.name)


def install(staged, required):
    # The build tree belongs to this invocation. It consumes the files only
    # after the producer returns success. A failed restore regenerates all four.
    for label, path in staged.items():
        target = required[label]
        target.parent.mkdir(parents=True, exist_ok=True)
        if not cc.atomic_write(str(target), path.read_bytes()):
            raise OSError('could not replace %s' % target)


def restore(cache, manifest, variant, bases, required, verify):
    key = variant['result']
    path = Path(cc.entry_path(cache, key))
    try:
        data = path.read_bytes()
    except OSError:
        return 'unreadable entry result'
    try:
        files, stdout, stderr, producer = cc._unpack_result(data)
        manifest_name, receipt = files[0]
        version, bound_key, records, filenames = json.loads(receipt)
        outputs = [(label, payload) for (label, _, _), (_, payload) in zip(records, files[1:])]
        if (stdout or manifest_name != 'receipt' or version != RECEIPT_VERSION or bound_key != key
                or producer != variant['producer'] or len(records) != len(files) - 1
                or [name for name, _ in files[1:]] != [str(i) for i in range(len(records))]
                or records != output_records(outputs) or variant['receipt'] != hashlib.sha256(receipt).hexdigest()):
            raise ValueError('invalid output receipt')
        destinations = [output_path(label, bases) for label, _ in outputs]
        if len(set(destinations)) != len(destinations) or not set(required.values()) <= set(destinations):
            raise ValueError('missing or duplicate outputs')
        if verify is not None and (filenames != sorted(p.name for p in required.values())
                                   or set(destinations) != set(required.values())):
            raise ValueError('unexpected release inventory')
        diagnostics = stderr.decode('utf-8')
    except (ValueError, TypeError, KeyError, IndexError, OverflowError, AttributeError, RecursionError):
        return 'corrupt entry result'
    try:
        if verify is None:
            for target, (_, payload) in zip(destinations, outputs):
                target.parent.mkdir(parents=True, exist_ok=True)
                if not cc.atomic_write(str(target), payload):
                    raise OSError('could not replace %s' % target)
        else:
            parent = bases['pack'].parent
            parent.mkdir(parents=True, exist_ok=True)
            with TemporaryDirectory(prefix='.pack-restore-', dir=parent) as folder:
                folder = Path(folder)
                staged = stage_outputs(folder, required)
                for (label, payload) in outputs:
                    staged[tuple(label)].write_bytes(payload)
                check_stage(folder, staged, records)
                verify(staged[('pack', '')])
                install(staged, required)
    except (ValueError, KeyError, IndexError, TypeError, AttributeError, struct.error):
        return 'corrupt entry result'
    except OSError as exc:
        return 'cannot restore entry: %s' % exc
    try:
        os.utime(path, None)
        os.utime(manifest, None)
    except OSError:
        pass  # recency is advisory
    sys.stderr.write(diagnostics)
    return None


def load(cache, manifest, seed, trace, bases, required, verify):
    reason, variants = read_manifest(manifest)
    checked = {}
    for variant in variants:
        miss, count = variant_mismatch(variant, seed, trace, checked)
        key = variant['result']
        if miss is None:
            miss = restore(cache, manifest, variant, bases, required, verify)
            if miss is not None:
                reason = miss  # report a failed restore ahead of unrelated input variants
        if miss is None:
            return None, (key, count)
        reason = reason or miss
    return reason, None


def publish(cache, manifest, variant, blob):
    key = variant['result']
    path = cc.entry_path(cache, key)
    for name in (manifest, path):
        os.makedirs(os.path.dirname(name), exist_ok=True)
    fd = os.open(manifest + '.lock', os.O_WRONLY | os.O_CREAT | getattr(os, 'O_BINARY', 0))
    locked = False
    try:
        locked = cc._lock(fd)
        if not locked:
            raise OSError('another build held the entry lock')
        _, previous = read_manifest(manifest)
        variants = [variant] + [v for v in previous if v['result'] != key]
        if (not cc.atomic_write(path, blob)
                or not cc.atomic_write(manifest, cc.MANIFEST_MAGIC + encode(variants[:cc.MAX_VARIANTS]))):
            raise OSError('entry stayed open elsewhere')
    finally:
        if locked:
            cc._unlock(fd)
        os.close(fd)


def run(args, source, build, verify):
    script = absolute(source)
    cache = str(absolute(args.pack_cache_dir))
    required = requested_outputs(args)
    bases = {role: path for (role, suffix), path in required.items() if not suffix}
    if args.pack_cache_release:
        if 'pack' not in bases or len({Path(p.name) for p in required.values()}) != len(required):
            report('off (release outputs require a pack and distinct filenames)')
            return build(args)
        cache = os.path.join(cache, 'release-v1')
    else:
        verify = None
    try:
        trace = Trace(script.parents[2], script)
        max_bytes = int(float(os.environ.get('CTRPORT_CCACHE_MAX_GB') or cc.DEFAULT_MAX_GB) * (1 << 30))
    except (ValueError, OverflowError, OSError) as exc:
        report('off (cache setup: %s)' % exc)
        return build(args)
    seed = digest(arguments(args, trace, bases))
    manifest = cc.entry_path(cache, seed)
    reason, hit = load(cache, manifest, seed, trace, bases, required, verify)
    if hit is not None:
        report('hit %s (%d inputs checked)' % (hit[0][:12], hit[1]))
        return 0
    if verify is not None:
        # The release reader can import producer modules before rejecting a hit.
        trace = Trace(script.parents[2], script)
    if verify is None:
        staging = nullcontext(None)
    else:
        parent = bases['pack'].parent
        parent.mkdir(parents=True, exist_ok=True)
        staging = TemporaryDirectory(prefix='.pack-build-', dir=parent)
    with staging as folder:
        return build_miss(args, build, cache, manifest, seed, trace, script, bases, required, reason, max_bytes, folder)


def build_miss(args, build, cache, manifest, seed, trace, script, bases, required, reason, max_bytes, folder):
    staged_args = args
    staged = required
    if folder is not None:
        folder = Path(folder)
        staged = stage_outputs(folder, required)
        staged_args = copy(args)
        for role, option in (('table', 'out'), ('pack', 'compose_out')):
            if (role, '') in staged:
                setattr(staged_args, option, str(staged[(role, '')]))
    err = io.StringIO()
    sys.addaudithook(trace.audit)
    try:
        with redirect_stderr(err):
            rc = build(staged_args)
    finally:
        trace.active = False
        sys.stderr.write(err.getvalue())
    if rc:
        report('off (%s; build exited %d)' % (reason, rc))
        return rc
    filenames = None
    if folder is not None:
        if set(folder.iterdir()) != set(staged.values()):
            report('off (%s; unexpected release output inventory)' % reason)
            return build(args)
        outputs = sorted((label, path.read_bytes()) for label, path in staged.items())
        check_stage(folder, staged, output_records(outputs))
        install(staged, required)
        filenames = sorted(path.name for path in required.values())
    try:
        modules, inputs, dirs, imports = trace.snapshot(script)
        if not set(staged.values()) <= trace.writes:
            raise ValueError('build did not write all requested outputs')
        if folder is None:
            outputs = sorted((output_id(p, bases), p.read_bytes()) for p in trace.writes)
        elif set(staged.values()) != trace.writes or any(folder in trace.path(name).parents for name in (*inputs, *dirs, *imports)):
            raise ValueError('release producer used inputs or outputs outside its declared staging contract')
        checks = [[kind, name, state] for kind, records in
                  (('module', modules), ('file', inputs), ('directory', dirs), ('import-directory', imports))
                  for name, state in sorted(records.items())]
        key = cc._result_key(digest([seed, modules]), checks, None)
        producer = digest(modules)
        receipt = encode([RECEIPT_VERSION, key, output_records(outputs), filenames])
        files = [('receipt', receipt)] + [(str(i), data) for i, (_, data) in enumerate(outputs)]
        publish(cache, manifest, dict(checks=checks, result=key, root=None, producer=producer,
                                      receipt=hashlib.sha256(receipt).hexdigest()),
                cc._pack_result(files, b'', err.getvalue().encode('utf-8'), producer))
    except (ValueError, OSError) as exc:
        report('off (%s; cache store: %s)' % (reason, exc))
        return rc
    report('miss (%s) -> stored %s' % (reason, key[:12]))
    try:
        cc.trim(cache, max_bytes)
    except OSError as exc:
        print('pack cache trim failed: %s' % exc, file=sys.stderr)
    return rc
