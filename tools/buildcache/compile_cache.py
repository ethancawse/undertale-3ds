"""An exact compiler cache for the 3DS builds (docs/building-cia.md, "Compiler cache").

CMake runs every C compile through it (CMAKE_C_COMPILER_LAUNCHER, set by platform/3ds/build.sh):

    python compile_cache.py [--cache-dir=DIR] [--max-gb=N] <compiler> <compiler arguments...>

Preprocessor mode, as ccache's: the key is a SHA-256 of
  - the compiler's identity: its path, size and mtime, the same for cc1 and as, and its --version output;
  - every argument except the output file and the dependency-file options (-MD -MMD -MF -MT);
  - the working directory, whose path ends up in the debug information;
  - the preprocessed source (gcc -E), which carries every header's tokens and every file path;
  - the content of every file named in its linemarkers (the source and each header it includes): -E keeps a line's
    tokens but not the spaces between them, and with -g the columns of the code are in the object.
A hit writes the cached object and replays the compile's stdout and stderr byte for byte; the dependency file comes
from the preprocessor run itself (-E keeps -MD -MF -MT), so it is exactly the file the compile would have written.

Worktrees: the absolute worktree path is in every file path, so the key is only made path-independent when the
compiler itself is told to remove it: exactly one -ffile-prefix-map=OLD=NEW. Then OLD is replaced by a placeholder in
the linemarkers of the preprocessed source, in the preprocessor options' paths (-I, -isystem, -D, ...), in the source
path and in the working directory, and nowhere else. Text such as a string literal that holds the path stays in the
key as it is. A cached compile that printed anything is only replayed into the worktree that made it.

Anything it does not understand runs the real compiler and caches nothing: an unknown option, no -c, more than one
input, a language other than C or C++, an .incbin or .include in the source, a failed compile.

With --launcher it wraps a whole launcher chain instead, and keeps what the chain makes of a compile it runs with -S
("Launcher results" below):

    python compile_cache.py [--cache-dir=DIR] --launcher <launcher chain...> --launcher-compiler <compiler> <args...>

CTRPORT_CCACHE=0 turns it into a plain pass-through. CTRPORT_CCACHE_LOG=<file> appends one line per compile
(hit, miss or uncached and why); `compile_cache.py --summary <file>` totals it.
"""
from __future__ import annotations

import hashlib
import json
import os
import random
import re
import stat
import subprocess
import sys
import threading
import time

START = time.perf_counter()
PHASES = {}  # name -> seconds, for the log

VERSION = 2  # bump to invalidate every entry when the key or the entry format changes (2: input_digests)
MAGIC = b'DTCC1\n'
PLACEHOLDER = '\x00ROOT\x00'
# 10 GiB: the shared cache lives on E:, whose 30 GB floor it pushed against at 13 GB, and the measured 7-day
# working set is 4.4 GB, so the LRU trim to 80% (8 GiB) still holds about two of it.
DEFAULT_MAX_GB = 10.0
IS_WINDOWS = os.name == 'nt'
SEPS = '/\\' if IS_WINDOWS else '/'

# Environment variables that change what the compiler does or prints.
ENV_IN_KEY = ('GCC_EXEC_PREFIX', 'COMPILER_PATH', 'CPATH', 'C_INCLUDE_PATH', 'CPLUS_INCLUDE_PATH',
              'OBJC_INCLUDE_PATH', 'SOURCE_DATE_EPOCH', 'LANG', 'LC_ALL', 'LC_MESSAGES', 'LC_CTYPE', 'GCC_COLORS',
              'GCC_URLS', 'TERM_URLS', 'COLUMNS')
# Set, these make gcc write a dependency file of its own: not handled.
ENV_UNHANDLED = ('DEPENDENCIES_OUTPUT', 'SUNPRO_DEPENDENCIES')

# Options taking a separate value.
SEPARATE_VALUE = {
    '-o', '-MF', '-MT', '-MQ', '-I', '-D', '-U', '-isystem', '-include', '-imacros', '-iquote', '-idirafter',
    '-iprefix', '-iwithprefix', '-iwithprefixbefore', '-isysroot', '-imultilib', '-x', '-Xpreprocessor',
    '-Xassembler', '-Xlinker', '-aux-info', '--param', '-A', '-L', '-l', '-T', '-u', '-z', '-e', '-wrapper',
    '-dumpbase', '-dumpdir', '-dumpbase-ext', '-B', '-specs', '--sysroot',
}
# Preprocessor options: everything they do shows in the preprocessed source, so paths in them may be normalized.
PREPROC_SEPARATE = {'-I', '-D', '-U', '-isystem', '-include', '-imacros', '-iquote', '-idirafter'}
PREPROC_JOINED = ('-I', '-D', '-U', '-isystem', '-include', '-imacros', '-iquote', '-idirafter')

# -f options that write files of their own, change what gets printed, read files the key can't see, or make the
# key's normalization unsound.
F_UNHANDLED = ('-fprofile', '-fauto-profile', '-fbranch-probabilities', '-ftest-coverage', '-fdump', '-flto',
               '-fplugin', '-fcanon-prefix-map', '-fstack-usage', '-fcallgraph-info', '-ftime-report',
               '-fmem-report', '-fsave-optimization-record', '-fopt-info', '-fpch', '-fdeps', '-fmodule',
               '-fdiagnostics-format', '-fdiagnostics-add-output', '-fdiagnostics-set-output', '-fcreate-profile',
               '-frecord-gcc-switches', '-fdebug-prefix-map', '-fmacro-prefix-map', '-fprofile-prefix-map',
               '-fworking-directory', '-fno-working-directory', '-fdirectives-only', '-fpreprocessed',
               '-fsyntax-only', '-fcompare-debug', '-fsanitize')
IPA_DUMP_FLAGS = ('-fdump-ipa-modref=', '-fdump-ipa-pure-const=')
# Plain options that only steer code generation or warnings.
PLAIN_OK = {'-c', '-w', '-pipe', '-ansi', '-pedantic', '-pedantic-errors', '-nostdinc', '-nostdinc++', '-MD',
            '-MMD', '-trigraphs', '-pthread'}
LANG_BY_EXT = {'.c': 'c', '.cc': 'c++', '.cpp': 'c++', '.cxx': 'c++', '.c++': 'c++', '.C': 'c++'}


class Unhandled(Exception):
    """The compile runs uncached; the message says why."""


# ---------------------------------------------------------------------------------------------------------------------
# Command line

class Parsed:
    def __init__(self):
        self.compiler = ''
        self.args = []          # everything after the compiler
        self.source = None      # index into args
        self.output = None      # -o value
        self.lang = None
        self.prefix_map = None  # (old, new) from -ffile-prefix-map
        self.has_depfile = False
        self.ipa_dumps = {}      # explicit dump option -> path, for traced -S passes only


def parse(compiler, args, *, allow_ipa_dumps=False):
    """Classify a compile command. Raises Unhandled for anything not provably cacheable."""
    p = Parsed()
    p.compiler = compiler
    p.args = list(args)
    inputs = []
    explicit_lang = None
    maps = []
    mt = mf = 0
    md = False
    has_c = False
    i = 0
    while i < len(args):
        a = args[i]
        if a.startswith('@'):
            raise Unhandled('response file')
        if not a.startswith('-') or a == '-':
            if a == '-':
                raise Unhandled('stdin input')
            inputs.append(i)
            i += 1
            continue
        if a in SEPARATE_VALUE:
            if i + 1 >= len(args):
                raise Unhandled('missing value for ' + a)
            v = args[i + 1]
            if a == '-o':
                if p.output is not None:
                    raise Unhandled('two -o')
                p.output = v
            elif a == '-x':
                explicit_lang = v
            elif a == '-MT':
                mt += 1
            elif a == '-MF':
                mf += 1
            elif a not in PREPROC_SEPARATE:
                raise Unhandled('option ' + a)
            i += 2
            continue
        if a == '-c':
            has_c = True
        elif a in ('-MD', '-MMD'):
            md = True
        elif a in PLAIN_OK:
            pass
        elif a.startswith('-ffile-prefix-map='):
            body = a[len('-ffile-prefix-map='):]
            if '=' not in body:
                raise Unhandled('bad -ffile-prefix-map')
            old, new = body.split('=', 1)
            maps.append((old, new))
        elif allow_ipa_dumps and a.startswith(IPA_DUMP_FLAGS):
            flag, path = a.split('=', 1)
            if not path or path == '-' or flag in p.ipa_dumps:
                raise Unhandled('ambiguous dump option ' + a)
            p.ipa_dumps[flag] = path
        elif a.startswith('-f'):
            if a.startswith(F_UNHANDLED):
                raise Unhandled('option ' + a)
        elif a.startswith('-m') or a.startswith('-O') or a.startswith('-std=') or a.startswith('--param='):
            pass
        elif a.startswith('-g'):
            if 'split-dwarf' in a:
                raise Unhandled('option ' + a)
        elif a.startswith('-W'):
            if a.startswith(('-Wp,', '-Wa,')):
                raise Unhandled('option ' + a)
        elif a.startswith(PREPROC_JOINED):
            pass
        elif a.startswith('-x'):
            explicit_lang = a[2:]
        elif a.startswith('-MF') or a.startswith('-MT'):
            raise Unhandled('joined ' + a[:3])
        else:
            raise Unhandled('option ' + a)
        i += 1
    if not has_c:
        raise Unhandled('no -c')
    if len(inputs) != 1:
        raise Unhandled('%d inputs' % len(inputs))
    if p.output is None or p.output == '-':
        raise Unhandled('no -o file')
    if md:
        if mf != 1 or mt != 1:
            raise Unhandled('-MD needs exactly one -MF and one -MT')
        p.has_depfile = True
    elif mf or mt:
        raise Unhandled('-MF/-MT without -MD')
    p.source = inputs[0]
    src = args[p.source]
    lang = explicit_lang or LANG_BY_EXT.get(os.path.splitext(src)[1])
    if lang not in ('c', 'c++'):
        raise Unhandled('language ' + str(lang or os.path.splitext(src)[1]))
    p.lang = lang
    if len(maps) == 1 and safe_root(maps[0][0]):
        p.prefix_map = maps[0]
    return p


def safe_root(root):
    """Only plain absolute paths are normalized: no characters with a meaning in paths, depfiles or regexes."""
    if len(root) < 3 or not re.fullmatch(r'[A-Za-z0-9_.:/\\+~-]+', root):
        return False
    return root.startswith('/') or bool(re.match(r'[A-Za-z]:[/\\]', root))


# ---------------------------------------------------------------------------------------------------------------------
# Normalization

def _sep_equal(a, b):
    if IS_WINDOWS:
        return a.replace('\\', '/') == b.replace('\\', '/')
    return a == b


def strip_root(path, root):
    """PLACEHOLDER + the rest if path starts with root at a path-component boundary, else path unchanged.

    The comparison is exact except that on Windows / and \\ match each other, as they do in the compiler's own
    prefix-map matching there (libiberty's filename_ncmp). That also ignores case on Windows, which this does not, so
    this only ever strips a prefix the compiler also replaces, and the rest stays exactly as the compiler keeps it.
    """
    if root is None:
        return path
    n = len(root)
    if len(path) < n or not _sep_equal(path[:n], root):
        return path
    rest = path[n:]
    if rest and root[-1] not in SEPS and rest[0] not in SEPS:
        return path  # /a/root vs /a/rootother: the compiler maps it, but the rest would not be the same
    return PLACEHOLDER + rest


_LINEMARKER = re.compile(rb'^(#(?:line)? \d+ ")((?:[^"\\]|\\.)*)(".*)$')
_DIRECTIVE = re.compile(rb'^#\s*(?:include|include_next|import)\s+[<"](.+?)[>"]')  # gcc -dI keeps these, as written


def _unescape(b):
    return re.sub(rb'\\(.)', lambda m: m.group(1), b)


def _escape(b):
    return b.replace(b'\\', b'\\\\').replace(b'"', b'\\"')


def normalize_preprocessed(data, root):
    """The preprocessed source with root removed from linemarker file names only."""
    if root is None:
        return data
    root_b = root.encode('utf-8')
    # Quick reject: no line that could hold it.
    alt = root_b.replace(b'/', b'\\\\') if IS_WINDOWS else root_b
    if root_b not in data and alt not in data and root_b.replace(b'/', b'\\') not in data:
        return data
    out = []
    for line in data.split(b'\n'):
        if line.startswith(b'#'):
            m = _LINEMARKER.match(line)
            if m:
                name = _unescape(m.group(2)).decode('utf-8', 'surrogateescape')
                stripped = strip_root(name, root)
                if stripped != name:
                    line = m.group(1) + _escape(stripped.encode('utf-8', 'surrogateescape')) + m.group(3)
        out.append(line)
    return b'\n'.join(out)


def _marker_names(preprocessed):
    """The file names in the preprocessed source's linemarkers, as GCC wrote them. Not <built-in> or <command-line>,
    and not "<cwd>//", the working directory -g notes (in the key)."""
    names = set()
    for line in preprocessed.split(b'\n'):
        if line.startswith(b'#'):
            m = _LINEMARKER.match(line)
            if m:
                name = _unescape(m.group(2)).decode('utf-8', 'surrogateescape')
                if not name.startswith('<') and not name.endswith(('/', '\\')):
                    names.add(name)
    return names


def input_files(preprocessed):
    """Every file the preprocessed source came from: the names in its linemarkers, as absolute paths, sorted."""
    return sorted({os.path.abspath(name) for name in _marker_names(preprocessed)})


def search_dirs(stderr):
    """The directories GCC searches for headers, in order, from gcc -v's standard error (the "..." and <...> lists:
    -iquote, -I, CPATH and C_INCLUDE_PATH, -isystem, -idirafter and its own)."""
    dirs, listing = [], False
    for line in stderr.decode('utf-8', 'surrogateescape').splitlines():
        if line.startswith('#include ') and line.rstrip().endswith('search starts here:'):
            listing = True
        elif line.startswith('End of search list'):
            listing = False
        elif listing and line.startswith(' '):
            dirs.append(line.strip())
    return dirs


def pch_beside(preprocessed, dirs, spelled=()):
    """A precompiled header GCC could read in place of a header this source includes, or None. For #include <name> or
    "name", GCC tries <dir>/<name>.gch before <dir>/<name> in each directory it searches. The linemarkers name the
    header it read with '..' resolved (GCC 16), so the spellings come from the #include lines gcc -dI keeps in the
    preprocessed source (as written, a computed name expanded), from spelled (-include names) and from every split of
    a header's name at one of dirs (the directories searched) or at a folder holding a header. Each spelling is looked
    for in every one of those folders."""
    names = [name.replace('\\', '/') for name in _marker_names(preprocessed)]
    folders = [d.replace('\\', '/').rstrip('/') for d in dirs] + [n.rsplit('/', 1)[0] for n in names if '/' in n]
    folders = list(dict.fromkeys(f for f in folders if f))
    fold = str.lower if IS_WINDOWS else str
    spellings = set(spelled)
    for line in preprocessed.split(b'\n'):
        if line.startswith(b'#'):
            m = _DIRECTIVE.match(line)
            if m:
                spellings.add(m.group(1).decode('utf-8', 'surrogateescape'))
    for name in names:
        spellings.add(name.rsplit('/', 1)[-1])
        for folder in folders:
            if fold(name).startswith(fold(folder) + '/'):
                spellings.add(name[len(folder) + 1:])
    listed = {}
    for folder in folders:
        for spelling in spellings:
            where, base = os.path.split(os.path.normpath(os.path.join(folder, spelling + '.gch')))
            key = os.path.normcase(where)
            if key not in listed:
                try:
                    listed[key] = {os.path.normcase(e) for e in os.listdir(where)}
                except OSError:
                    listed[key] = set()
            if os.path.normcase(base) in listed[key]:
                return os.path.join(where, base)
    return None


def input_digests(preprocessed, root):
    """[(name with root removed, SHA-256 of its content)] for every file the preprocessed source came from. gcc -E keeps
    the tokens of a line but not the spaces between them, and with -g the columns of the code are in the object, so the
    files' own bytes go into the key too. Raises Unhandled when one can't be read."""
    out = {}
    for path in input_files(preprocessed):
        try:
            with open(path, 'rb') as f:
                out[strip_root(path, root)] = hashlib.sha256(f.read()).hexdigest()
        except OSError:
            raise Unhandled('cannot read the input file %s' % path)
    return sorted(out.items())


def key_args(p):
    """The arguments that go into the key: output and dependency-file options dropped, preprocessor paths and the
    prefix map normalized."""
    root = p.prefix_map[0] if p.prefix_map else None
    out = []
    a = p.args
    i = 0
    while i < len(a):
        x = a[i]
        if x in ('-o', '-MF', '-MT'):
            i += 2
            continue
        if x in ('-MD', '-MMD'):
            out.append('-MD?')  # kept: -MMD vs -MD doesn't matter to the object, but costs nothing
            i += 1
            continue
        if i == p.source:
            out.append('<src>' + strip_root(x, root))
        elif x in PREPROC_SEPARATE and i + 1 < len(a):
            out.append(x)
            out.append(_norm_anywhere(a[i + 1], root))
            i += 1
        elif x.startswith(PREPROC_JOINED) and not x.startswith('-x'):
            out.append(_norm_anywhere(x, root))
        elif x.startswith('-ffile-prefix-map=') and root is not None:
            out.append('-ffile-prefix-map=' + PLACEHOLDER + '=' + p.prefix_map[1])
        else:
            out.append(x)
        i += 1
    return out


def _norm_anywhere(s, root):
    # Only for preprocessor options, whose whole effect is in the preprocessed source (hashed as is).
    if root is None:
        return s
    s2 = s.replace(root, PLACEHOLDER)
    if IS_WINDOWS:
        s2 = s2.replace(root.replace('/', '\\'), PLACEHOLDER)
    return s2


# ---------------------------------------------------------------------------------------------------------------------
# Compiler identity

def _stat_sig(path):
    try:
        st = os.stat(path)
        return '%s|%d|%d' % (path, st.st_size, st.st_mtime_ns)
    except OSError:
        return path + '|missing'


def compiler_identity(cache_dir, compiler, lang):
    """The compiler's path, size and mtime, its --version and -dumpmachine output, and the same signature for the
    cc1/cc1plus and as it runs. The slow part (running it) is cached per compiler signature."""
    sig = _stat_sig(compiler)
    if sig.endswith('|missing'):
        exe = compiler + '.exe'
        if IS_WINDOWS and os.path.exists(exe):
            sig = _stat_sig(exe)
        else:
            raise Unhandled('compiler not found')
    info_dir = os.path.join(cache_dir, 'compilers')
    info_path = os.path.join(info_dir, hashlib.sha256(sig.encode()).hexdigest()[:32] + '.json')
    info = None
    try:
        with open(info_path, 'r', encoding='utf-8') as f:
            info = json.load(f)
    except (OSError, ValueError):
        pass
    if not info or info.get('sig') != sig:
        def run(*a):
            r = subprocess.run([compiler] + list(a), stdout=subprocess.PIPE, stderr=subprocess.PIPE)
            return r.stdout.decode('utf-8', 'replace').strip()
        info = {
            'sig': sig,
            'version': run('--version'),
            'machine': run('-dumpmachine'),
            'cc1': run('-print-prog-name=cc1'),
            'cc1plus': run('-print-prog-name=cc1plus'),
            'as': run('-print-prog-name=as'),
        }
        os.makedirs(info_dir, exist_ok=True)
        atomic_write(info_path, json.dumps(info).encode())
    cc1 = info['cc1plus'] if lang == 'c++' else info['cc1']
    return '\n'.join([sig, info['version'], info['machine'], _stat_sig(cc1), _stat_sig(info['as'])])


# ---------------------------------------------------------------------------------------------------------------------
# Cache storage

def atomic_write(path, data):
    tmp = '%s.tmp%d.%d' % (path, os.getpid(), random.getrandbits(32))
    with open(tmp, 'wb') as f:
        f.write(data)
    try:
        os.replace(tmp, path)
    except OSError:
        # Windows: the target is open in another process. Whoever wrote it wrote the same thing.
        try:
            os.remove(tmp)
        except OSError:
            pass
        return False
    return True


def entry_path(cache_dir, key):
    return os.path.join(cache_dir, key[:2], key[2:])


def pack_entry(obj, stdout, stderr, root):
    payload = obj + stdout + stderr
    header = {'obj': len(obj), 'stdout': len(stdout), 'stderr': len(stderr), 'root': root,
              'sha': hashlib.sha256(payload).hexdigest()}
    return MAGIC + json.dumps(header).encode() + b'\n' + payload


def unpack_entry(data):
    if not data.startswith(MAGIC):
        return None
    nl = data.find(b'\n', len(MAGIC))
    if nl < 0:
        return None
    try:
        h = json.loads(data[len(MAGIC):nl])
    except ValueError:
        return None
    payload = data[nl + 1:]
    if len(payload) != h['obj'] + h['stdout'] + h['stderr'] or hashlib.sha256(payload).hexdigest() != h['sha']:
        return None
    o, so = h['obj'], h['stdout']
    return payload[:o], payload[o:o + so], payload[o + so:], h.get('root')


def trim(cache_dir, max_bytes, now=None):
    """Delete the least recently used entries until the cache is at most 80% of max_bytes. One trimmer at a time."""
    lock = os.path.join(cache_dir, 'trim.lock')
    now = time.time() if now is None else now
    try:
        fd = os.open(lock, os.O_CREAT | os.O_EXCL | os.O_WRONLY)
    except FileExistsError:
        try:
            if now - os.stat(lock).st_mtime > 600:
                os.remove(lock)  # a trimmer that died
        except OSError:
            pass
        return 0
    removed = 0
    try:
        os.close(fd)
        entries = []
        total = 0
        for d in os.scandir(cache_dir):
            if not d.is_dir() or len(d.name) != 2:
                continue
            for e in os.scandir(d.path):
                try:
                    st = e.stat()
                except OSError:
                    continue
                if '.tmp' in e.name:
                    if now - st.st_mtime > 3600:  # left by a killed process
                        _rm(e.path)
                    continue
                if e.name.endswith('.lock'):
                    continue  # a manifest's lock (empty): removing it under a writer would let a second one in
                entries.append((st.st_mtime, st.st_size, e.path))
                total += st.st_size
        if total > max_bytes:
            entries.sort()
            goal = max_bytes * 0.8
            for _, size, path in entries:
                if total <= goal:
                    break
                if _rm(path):
                    total -= size
                    removed += 1
    finally:
        _rm(lock)
    return removed


def _rm(path):
    try:
        os.remove(path)
        return True
    except OSError:
        return False


# ---------------------------------------------------------------------------------------------------------------------
# Log

def log_event(kind, detail, src):
    path = os.environ.get('CTRPORT_CCACHE_LOG')
    if not path:
        return
    times = ' '.join('%s=%d' % (k, v * 1000) for k, v in PHASES.items())
    total = (time.perf_counter() - START) * 1000
    line = ('%s\t%s\t%s\tms=%d %s\n' % (kind, detail, src, total, times)).encode('utf-8', 'replace')
    try:
        fd = os.open(path, os.O_WRONLY | os.O_CREAT | os.O_APPEND | getattr(os, 'O_BINARY', 0))
    except OSError:
        return
    try:
        _lock(fd)
        os.lseek(fd, 0, os.SEEK_END)
        os.write(fd, line)
    except OSError:
        pass
    finally:
        _unlock(fd)
        os.close(fd)


def _lock(fd):
    """Whether it locked fd (Windows gives up after about 10 s)."""
    if IS_WINDOWS:
        import msvcrt
        os.lseek(fd, 1 << 30, os.SEEK_SET)
        for _ in range(2000):
            try:
                msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
                return True
            except OSError:
                time.sleep(0.005)
        return False
    import fcntl
    fcntl.flock(fd, fcntl.LOCK_EX)
    return True


def _unlock(fd):
    try:
        if IS_WINDOWS:
            import msvcrt
            os.lseek(fd, 1 << 30, os.SEEK_SET)
            msvcrt.locking(fd, msvcrt.LK_UNLCK, 1)
        else:
            import fcntl
            fcntl.flock(fd, fcntl.LOCK_UN)
    except OSError:
        pass


def summary(path):
    counts = {}
    reasons = {}
    ms = {}  # kind -> phase -> total ms
    try:
        with open(path, 'r', encoding='utf-8', errors='replace') as f:
            for line in f:
                parts = line.rstrip('\n').split('\t')
                for field in (parts[3].split() if len(parts) > 3 else ()):
                    name, _, value = field.partition('=')
                    if value.isdigit():
                        ms.setdefault(parts[0], {}).setdefault(name, 0)
                        ms[parts[0]][name] += int(value)
                if not parts or not parts[0]:
                    continue
                counts[parts[0]] = counts.get(parts[0], 0) + 1
                if parts[0] == 'uncached' and len(parts) > 1:
                    reasons[parts[1]] = reasons.get(parts[1], 0) + 1
    except OSError:
        return 'compile cache: no log'
    hit, miss, unc = counts.get('hit', 0), counts.get('miss', 0), counts.get('uncached', 0)
    total = hit + miss + unc
    text = 'compile cache: %d compiles, %d hits, %d misses, %d uncached' % (total, hit, miss, unc)
    if total:
        text += ' (hit rate %.0f%%)' % (100.0 * hit / total)
    if reasons:
        text += '; uncached: ' + ', '.join('%s x%d' % kv for kv in sorted(reasons.items()))
    for kind, label in (('hit', 'hits'), ('miss', 'misses')):
        if counts.get(kind) and ms.get(kind, {}).get('ms'):
            text += '; %s %.2f s each' % (label, ms[kind]['ms'] / 1000.0 / counts[kind])
    lhit, lmiss, lunc = (counts.get('launcher-' + k, 0) for k in ('hit', 'miss', 'uncached'))
    if lhit or lmiss or lunc:
        text += '; launcher results: %d hits, %d misses, %d not cached' % (lhit, lmiss, lunc)
    return text


# ---------------------------------------------------------------------------------------------------------------------
# Launcher results
#
# CMake puts this file once more at the outside of the launcher chain (platform/3ds/CMakeLists.txt, before
# launch_dispatch.cmake):
#
#     python compile_cache.py --cache-dir=DIR --launcher <the launcher chain> --launcher-compiler <compiler> <args>
#
# Some launchers turn a compile into several compiler runs with -S, Python work on the assembly and an assembler run.
# The compile cache inside the chain caches none of that (-S is not a compile it handles). This level runs such a chain
# under a trace and keeps what it made, for the recipes in LAUNCHER_RECIPES only. Every other compile runs its chain
# as it is, and this level says nothing about it. CMake leaves
# this level out of release builds (CTRPORT_RELEASE_SOURCE_URL): it is for development and lab builds.
#   - Only where launch_dispatch.py runs the chain as levels in this process. In processes mode a Python level is a
#     real process the trace can't see, so nothing is looked up or kept; CTRPORT_CCACHE=0 turns it all off.
#   - The recipe's route must run: its script raises the audit event ROUTE_EVENT, and only code from that file counts.
#   - Python's audit hook sees every file the chain's Python code opens (scripts, imported modules' sources and
#     bytecode, data), hashed when first opened, every file it writes, renames or deletes, and every process it starts.
#     The chain imports as CPython always does, so it runs what an uncached build runs. Bytecode it ran must hold the
#     code its module source compiles to (code objects compared), and the source is what the checks hold; bytecode
#     with no source keeps nothing. A lookup holds every module source the same way: bytecode CPython would now run
#     in its place (right magic number, valid by the rule it was written with) must be what the source compiles to.
#   - Every process must be the compiler, and every one must end with status 0. A C run (-S, -c or -E) is checked the
#     way the compile cache keys a compile (its arguments and its preprocessed source, gcc -E: every header it reads,
#     under its own defines), and by the content of every file its preprocessed source came from. Just before each C
#     run starts, its preprocessed source and the content of each of those files are taken; after the chain they must
#     be the same, or nothing is kept: the run read what the checks hold (no file times are trusted).
#   - Nothing is kept or given back where GCC could use a precompiled header: any .gch under any directory the
#     compile searches (gcc -v lists them), or one a header's spelling reaches from any of them. The spellings are
#     the #include lines as written ('..' and all; gcc -dI keeps them) and the -include names: the linemarkers name
#     the header with '..' resolved. gcc -E reads the text header instead.
#   - An assembler run may only read a file the chain wrote earlier in this run, with no .include or .incbin in it
#     and no option that makes the assembler read another file.
#   - Every file written must be in the object's folder (the object, its dependency file and the chain's side files).
#     The chain may delete or rename away a file it made in this run. An unlink of an absent path outside its
#     outputs requires the path to stay absent on a hit. The chain may read no file it writes later. The object
#     and the dependency file the command names must be there at the end.
#   - A file the Python read that no longer holds what it held when first opened keeps nothing.
# The entry's first key is the command line (the compile cache's key arguments, the dependency-file options as given,
# the object path, the working directory, the chain's own arguments) with this file, launch_dispatch.py and the Python
# version. Under it are up to MAX_VARIANTS recorded runs, each a list of checks: the content of every file read and the
# key of every compiler run. A run whose every check still holds gets its files back (the object last) and its standard
# output and error replayed byte for byte. A changed launcher script, module or data file, or a changed source or
# header, fails a check: the chain runs again. Each hit, miss and run not kept says so on standard error and in the
# log. A run is given back only in the worktree that made it: GCC's assembly names the source's own path at each asm
# statement (not prefix-mapped), and what the chain derives from the assembly (the sha256 fields in utwindow.json and
# smsrender.json) differs per worktree. A tree deleted and exported again to the same path keeps its hits.
# Not seen by the trace: environment variables, a test whether a file exists, a directory listing, randomness and
# reads by native code. The reviewed route uses none of them to decide its output; review a new recipe for them before
# adding it. Known limits, for custom launchers only (the reviewed route does neither): a file the chain overwrites
# and then deletes counts as its own, so a hit leaves an older copy of it in place; and an object path spelled
# relative or absolute is one key, so a side file that records the spelling keeps the first one.
# Explicit modref and pure-const dumps from a traced -S run are bound to that result by path and digest. Dumps
# read and deleted by the chain are kept as evidence in the entry, with their absence reproduced on a hit.

# (source, route), as paths under the worktree: results are looked up for the source only, and kept only when the
# route's script ran (ctr_renderer.c's chain imports it from vine_old_observer_compile.py; its main raises ROUTE_EVENT).
LAUNCHER_RECIPES = (('platform/3ds/source/ctr_renderer.c', 'tools/analysis/utwindow_compile.py'),)
ROUTE_EVENT = 'ctrport.launcher_route'
LAUNCHER_MARKER = '--launcher-compiler'
LAUNCHER_VERSION = 3  # 2: results bound to their worktree, dependency-file options in the key
MANIFEST_MAGIC = b'DTCM1\n'
RESULT_MAGIC = b'DTCR1\n'
MAX_VARIANTS = 4
DISPATCH_REPORT = b'launch_dispatch: still compiling '  # its progress lines are not part of the compile's output
# Options with which an assembler run reads more than its one input: a response file, the assembler's own options,
# another toolchain or its specs.
ASSEMBLER_READS = ('@', '-Wa,', '-Xassembler', '-B', '-specs', '--specs', '--sysroot', '-isysroot')
_ASSEMBLER_INPUT = re.compile(rb'\.(?:include|incbin)\b')  # anywhere: after a label or a ';', inside a macro

_TRACE = None


class _Trace:
    def __init__(self, ignore_dirs, ignore_files):
        self.ignore_dirs = [os.path.normcase(os.path.abspath(d)) for d in ignore_dirs if d]
        self.ignore_files = {os.path.normcase(os.path.abspath(f)) for f in ignore_files if f}
        self.python_dirs = [os.path.normcase(os.path.abspath(d)) for d in
                            {sys.prefix, sys.base_prefix, sys.exec_prefix, sys.base_exec_prefix} if d]
        self.reads = {}     # path -> order of its first read, while nothing in the chain had written it
        self.read_sha = {}  # path -> sha256 of its content when the chain first opened it (None: no such file)
        self.writes = {}    # path -> order of its first write by Python
        self.removed = {}   # path -> (first removal order, every attempt was an unlink of an absent path)
        self.made_dirs = set()
        self.calls = []     # (command line, working directory, order)
        self.procs = []     # every process the chain started, for its exit status
        self.snapshots = {}  # C run's argv -> (its preprocessed source, {input: sha256}) just before it started
        self.ipa_before = {}  # declared dump path -> file stamp before its compiler pass
        self.ipa_reads = {}   # declared dump path -> fresh bytes seen by the chain
        self.ipa_removed = set()  # dumps removed after the chain read them
        self.routes = set()  # the files whose code raised ROUTE_EVENT
        self.seq = 0
        self.refused = None
        # A renderer launcher starts its helper passes on threads (vine_old_parent.Background), so events arrive from
        # several threads: each event is noted under the lock, and "busy" (hashing a file the chain just opened, or
        # taking a snapshot: those are this level's own) belongs to the thread doing it, so another thread's events
        # meanwhile are still the chain's.
        self.lock = threading.RLock()
        self._own = threading.local()

    @property
    def busy(self):
        return getattr(self._own, 'busy', False)

    @busy.setter
    def busy(self, value):
        self._own.busy = value

    def refuse(self, why):
        self.refused = self.refused or why

    @staticmethod
    def _under(path, dirs):
        return any(path == d or path.startswith(d.rstrip(SEPS) + os.sep) for d in dirs)

    def _skip(self, path):
        n = os.path.normcase(path)
        parts = n.replace('\\', '/').rsplit('/', 2)  # \\.\nul has no os.path basename: a device path is all drive
        return (n in self.ignore_files or self._under(n, self.ignore_dirs) or parts[-1] == 'nul'
                or path == os.devnull or (len(parts) > 2 and parts[-2] == '__pycache__'))

    # The hook only notes what happened, in order; _record makes sense of it after the chain ends.
    def _next(self):
        with self.lock:
            self.seq += 1
            return self.seq

    def opened(self, path, mode, flags):
        if isinstance(path, int):
            return
        path = os.path.abspath(os.fsdecode(path))
        if isinstance(mode, str):
            write = any(c in mode for c in 'wax+')
        else:
            write = bool((flags or 0) & (os.O_WRONLY | os.O_RDWR | os.O_APPEND | os.O_CREAT | os.O_TRUNC))
        if write:
            if not self._skip(path):
                self.writes.setdefault(path, self._next())
        elif path not in self.writes and path not in self.reads:
            n = os.path.normcase(path)
            pyc = n.endswith('.pyc') and not self._under(n, self.python_dirs)
            if pyc:
                self.busy = True
                try:
                    source = _source_of(path)
                    if source is not None and os.path.normcase(_loadable_bytecode(source) or '') != n:
                        return  # CPython reads it, rejects it and compiles the source, which it opens next
                finally:
                    self.busy = False
            self.reads[path] = self._next()
            if (pyc or not self._skip(path)) and not self._under(n, self.python_dirs):
                self.busy = True
                try:
                    if n in self.ipa_before:
                        data = self.ipa_reads[n] = _fresh_dump(path, self.ipa_before[n])
                        self.read_sha[path] = hashlib.sha256(data).hexdigest()
                    else:
                        self.read_sha[path] = _sha_file(path)
                except OSError:
                    self.read_sha[path] = 'unreadable'
                finally:
                    self.busy = False

    def _gone(self, path, *, unlink=False):
        if self.writes.pop(path, None) is None and not self._skip(path):
            absent = _path_absent(path)
            seq, absent_unlinks = self.removed.get(path, (self._next(), True))
            self.removed[path] = seq, absent_unlinks and unlink and absent
            n = os.path.normcase(path)
            if not absent and n in self.ipa_reads:
                self.ipa_removed.add(n)

    def renamed(self, src, dst):
        src, dst = os.path.abspath(os.fsdecode(src)), os.path.abspath(os.fsdecode(dst))
        self._gone(src)
        if not self._skip(dst):
            self.writes.setdefault(dst, self._next())

    def deleted(self, path):
        self._gone(os.path.abspath(os.fsdecode(path)), unlink=True)

    def folder_removed(self, path):
        path = os.path.abspath(os.fsdecode(path))
        if path not in self.made_dirs and not self._skip(path):
            self.refuse('the chain removed the folder %s, which it did not make' % os.path.basename(path))

    def started(self, args, cwd, env):
        if cwd is not None or env is not None:
            self.refuse('a process with its own working directory or environment')
        self.calls.append((args, os.getcwd(), self._next()))


def _audit(event, args):
    t = _TRACE
    if t is None or t.busy:
        return
    try:
        with t.lock:
            if event == 'open':
                t.opened(args[0], args[1], args[2])
            elif event == 'os.rename':
                t.renamed(args[0], args[1])
            elif event == 'os.remove':
                t.deleted(args[0])
            elif event == 'os.truncate':
                t.opened(args[0], 'w', 0)
            elif event == 'os.mkdir':
                t.made_dirs.add(os.path.abspath(os.fsdecode(args[0])))
            elif event in ('os.rmdir', 'shutil.rmtree'):
                t.folder_removed(args[0])
            elif event in ('os.link', 'os.symlink'):
                t.refuse('a link made by ' + event)
            elif event == ROUTE_EVENT:  # the frame that raised it; its arguments could be anyone's
                t.routes.add(os.path.normcase(os.path.abspath(sys._getframe(1).f_code.co_filename)))
            elif event == 'subprocess.Popen':
                t.started(args[1], args[2], args[3])
            elif event in ('os.system', 'os.exec', 'os.spawn', 'os.posix_spawn', 'os.startfile', 'os.fork',
                           'os.forkpty'):
                t.refuse('a process started by ' + event)
    except Exception as e:  # an audit hook must never fail the operation it watches
        t.refuse('trace error: %r' % e)


def _watched_popen(trace, before):
    """subprocess.Popen that calls before(args) ahead of each process it starts and keeps every process, so the
    chain's exit statuses can be read at its end."""
    class Watched(subprocess.Popen):
        def __init__(self, *args, **kwargs):
            before(args[0] if args else kwargs.get('args'))
            super().__init__(*args, **kwargs)
            trace.procs.append(self)
    return Watched


def _split_command(args):
    if isinstance(args, (list, tuple)):
        return [os.fsdecode(a) for a in args]
    if not IS_WINDOWS or not isinstance(args, str):
        return None
    # Windows: Popen has already joined the list (list2cmdline). Split it the way the C runtime does, and only trust
    # it when joining it again gives the same line.
    import ctypes
    from ctypes import wintypes
    split = ctypes.windll.shell32.CommandLineToArgvW
    split.argtypes = (wintypes.LPCWSTR, ctypes.POINTER(ctypes.c_int))
    split.restype = ctypes.POINTER(wintypes.LPWSTR)
    free = ctypes.windll.kernel32.LocalFree
    free.argtypes = (ctypes.c_void_p,)
    count = ctypes.c_int()
    vector = split('x ' + args, ctypes.byref(count))  # a dummy first word: CommandLineToArgvW reads that one apart
    if not vector:
        return None
    try:
        argv = [vector[i] for i in range(1, count.value)]
    finally:
        free(ctypes.cast(vector, ctypes.c_void_p))
    return argv if subprocess.list2cmdline(argv) == args else None


class _Capture:
    """Standard output and error (file descriptors 1 and 2, and on Windows the standard handles processes inherit)
    go to temporary files while the chain runs, and on to the real ones when it ends."""

    def __enter__(self):
        import tempfile
        sys.stdout.flush()
        sys.stderr.flush()
        self.files = [tempfile.TemporaryFile(), tempfile.TemporaryFile()]
        self.saved = [os.dup(1), os.dup(2)]
        for fd, f in zip((1, 2), self.files):
            os.dup2(f.fileno(), fd)
        self._handles()
        return self

    @staticmethod
    def _handles():
        if IS_WINDOWS:
            import ctypes
            import msvcrt
            k = ctypes.windll.kernel32
            k.SetStdHandle.argtypes = (ctypes.c_uint32, ctypes.c_void_p)
            for which, fd in ((-11 & 0xffffffff, 1), (-12 & 0xffffffff, 2)):
                k.SetStdHandle(which, msvcrt.get_osfhandle(fd))

    def __exit__(self, *exc):
        for stream in (sys.stdout, sys.stderr):
            try:
                stream.flush()
            except (OSError, ValueError):
                pass
        for fd, saved in zip((1, 2), self.saved):
            os.dup2(saved, fd)
            os.close(saved)
        self._handles()
        for f in self.files:
            f.seek(0)
        self.out, self.err = self.files[0].read(), self.files[1].read()
        for f in self.files:
            f.close()
        for fd, data in ((1, self.out), (2, self.err)):
            view = memoryview(data)
            while view:
                view = view[os.write(fd, view):]
        return False


def _drop_reports(data):
    return b''.join(line for line in data.splitlines(True) if not line.startswith(DISPATCH_REPORT))


def _sha_file(path):
    try:
        with open(path, 'rb') as f:
            return hashlib.sha256(f.read()).hexdigest()
    except FileNotFoundError:
        return None


def _path_absent(path):
    """Only an actual missing path proves an unlink would leave nothing behind."""
    try:
        os.lstat(path)
    except FileNotFoundError:
        return True
    except OSError:
        pass
    return False


def _denorm(text, root):
    if root is None or PLACEHOLDER not in text:
        return text
    return text.replace(PLACEHOLDER, root.rstrip('/\\'))


def _under_root(path, root):
    """path relative to root, with /, or None when it isn't under root."""
    s = strip_root(path, root)
    return None if root is None or s == path else s[len(PLACEHOLDER):].lstrip('/\\').replace('\\', '/')


def _route(source, root):
    """The route script of the reviewed recipe for this source (LAUNCHER_RECIPES), or None."""
    rel = _under_root(os.path.abspath(source), root)
    return next((route for name, route in LAUNCHER_RECIPES if rel == name), None)


def _in_process(command):
    """Whether launch_dispatch.py runs this chain as levels in this process, where the trace sees it."""
    run = subprocess.run
    plan = getattr(run, '__globals__', {}).get('plan') if getattr(run, '__name__', None) == 'dispatch_run' else None
    return plan is not None and plan(command) is not None


def _depfile(p):
    return p.args[p.args.index('-MF') + 1] if p.has_depfile else None


def _call_mode(argv):
    modes = [m for m in ('-S', '-c', '-E') if m in argv]
    return modes[0] if len(modes) == 1 else None


def _is_assembler(argv):
    return '-x' in argv[:-1] and argv[argv.index('-x') + 1] == 'assembler'


def _same_path(a, b):
    return os.path.normcase(a).replace('\\', '/') == os.path.normcase(b).replace('\\', '/')


def _dump_stamp(path):
    try:
        info = os.lstat(path)
    except FileNotFoundError:
        return None
    if not stat.S_ISREG(info.st_mode) or info.st_nlink != 1:
        raise Unhandled('IPA dump is not a regular file with one link: ' + path)
    return info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns


def _fresh_dump(path, before):
    stamp = _dump_stamp(path)
    if stamp is None or stamp == before or not stamp[2]:
        raise Unhandled('missing or stale IPA dump: ' + path)
    with open(path, 'rb') as f:
        data = f.read()
    if _dump_stamp(path) != stamp:
        raise Unhandled('IPA dump changed while reading: ' + path)
    return data


def _check_parse(argv):
    """(mode, parse) of one C compiler run of the chain, read as the compile cache reads a -c compile."""
    mode = _call_mode(argv)
    if mode is None:
        raise Unhandled('a compiler run that is not one of -S, -c, -E')
    args = ['-c' if a == mode else a for a in argv[1:]]
    if mode == '-E':
        if '-o' in args:
            raise Unhandled('-E with -o')
        args += ['-o', 'launcher-check.o']
    p = parse(argv[0], args, allow_ipa_dumps=mode == '-S')
    folder = os.path.dirname(os.path.normcase(os.path.abspath(p.output)))
    for path in p.ipa_dumps.values():
        if os.path.dirname(os.path.normcase(os.path.abspath(path))) != folder:
            raise Unhandled('IPA dump outside the assembly output folder: ' + path)
    return mode, p


def _forced_includes(args):
    """The -include and -imacros names of a compile, as written (GCC tries <name>.gch for these too)."""
    names = [a for i, a in enumerate(args) if i and args[i - 1] in ('-include', '-imacros')]
    return names + [a[8:] for a in args if a.startswith(('-include', '-imacros')) and len(a) > 8]


def _no_pch(p, text, dirs, memo):
    """Raises Unhandled where GCC could use a precompiled header for this compile: any .gch under a directory it
    searches (or the source's own), or one a header's spelling reaches from one of them or the working directory."""
    roots = [os.path.dirname(os.path.abspath(p.args[p.source]))] + dirs
    forced = _forced_includes(p.args)
    gch = _gch_under(roots, memo) or pch_beside(text, roots + ['.'] if forced else roots, forced)
    if gch:
        raise Unhandled('GCC could use the precompiled header %s, which gcc -E does not read' % gch)


def _cc_check(cache_dir, argv, cwd, cpp_cache):
    """The compile cache's key of one C compiler run (its mode in front), or raises Unhandled."""
    mode, p = _check_parse(argv)
    ident = compiler_identity(cache_dir, argv[0], p.lang)
    pre = cpp_cache.get(tuple(argv))
    if pre is None:
        pre = cpp_cache[tuple(argv)] = _preprocess(p)
    if pre is False:
        raise Unhandled('preprocessor failed')
    text, dirs = pre
    if b'.incbin' in text or b'.include' in text or re.search(rb'(?m)^\s*#\s*embed', text):
        raise Unhandled('reads files the preprocessor does not see')
    _no_pch(p, text, dirs, cpp_cache.setdefault('\x00gch', {}))
    return mode + ' ' + compute_key(p, ident, cwd, text, input_digests(text, p.prefix_map[0] if p.prefix_map else None))


def _gch_under(dirs, memo):
    """The first .gch anywhere under these directories, or None (memo: directory -> its answer)."""
    for d in dirs:
        key = os.path.normcase(os.path.abspath(d))
        if key not in memo:
            memo[key] = next((os.path.join(top, name) for top, _, names in os.walk(key)
                              for name in names if name.lower().endswith('.gch')), None)
        if memo[key]:
            return memo[key]
    return None


def _check_args(p):
    """preprocess_args without the dependency-file options: a check writes nothing."""
    out, a, i = [], preprocess_args(p), 0
    while i < len(a):
        if a[i] in ('-MF', '-MT', '-MQ'):
            i += 2
            continue
        if a[i] not in ('-MD', '-MMD', '-MP') and not a[i].startswith(IPA_DUMP_FLAGS):
            out.append(a[i])
        i += 1
    return out


def _preprocess(p, popen=None):
    """(preprocessed source, the directories GCC searches for its headers) of a compile, or False. -v lists them on
    standard error; -dI keeps each #include line as written (pch_beside)."""
    with (popen or subprocess.Popen)([p.compiler] + _check_args(p) + ['-v', '-dI'], stdin=subprocess.DEVNULL,
                                     stdout=subprocess.PIPE, stderr=subprocess.PIPE) as proc:
        out, err = proc.communicate()
    return (out, search_dirs(err)) if proc.returncode == 0 else False


def _snapshot(trace, args, compiler, popen):
    """Just before a C compiler run of the chain starts: its preprocessed source and the content of every file that
    came from. _record holds them against the same after the chain: the run read its files after this."""
    argv = _split_command(args)
    if not argv or not _same_path(argv[0], compiler) or _is_assembler(argv):
        return  # _record judges these
    trace.busy = True
    try:
        _, p = _check_parse(argv)
        pre = _preprocess(p, popen)
        if pre is False:
            raise Unhandled('preprocessor failed')
        text, dirs = pre
        _no_pch(p, text, dirs, {})
        inputs = {f: _sha_file(f) for f in input_files(text)}
        input_paths = {os.path.normcase(f) for f in inputs}
        with trace.lock:
            for path in p.ipa_dumps.values():
                path = os.path.abspath(path)
                n = os.path.normcase(path)
                if n in trace.ipa_before or n in input_paths:
                    raise Unhandled('IPA dump aliases another path: ' + path)
                trace.ipa_before[n] = _dump_stamp(path)
            trace.snapshots[tuple(argv)] = (text, inputs)
    except (Unhandled, OSError) as e:
        trace.refuse(str(e))
    finally:
        trace.busy = False


def _dep_options(p, root):
    """The dependency-file options as given. key_args drops -MF and -MT and folds -MMD into -MD: the object doesn't
    depend on them, but the dependency file a hit gives back does."""
    out, a, i = [], p.args, 0
    while i < len(a):
        if a[i] in ('-MD', '-MMD'):
            out.append(a[i])
        elif a[i] in ('-MF', '-MT') and i + 1 < len(a):
            value = strip_root(os.path.abspath(a[i + 1]), root) if a[i] == '-MF' else a[i + 1]
            out.append(a[i] + ' ' + value)
            i += 1
        i += 1
    return out


def _launcher_key(cache_dir, p, delegate, cwd):
    root = p.prefix_map[0] if p.prefix_map else None
    h = hashlib.sha256()

    def put(tag, value):
        if isinstance(value, str):
            value = value.encode('utf-8', 'surrogateescape')
        h.update(tag.encode() + b'\x00' + str(len(value)).encode() + b'\x00' + value)

    put('launcher', '%d.%d' % (VERSION, LAUNCHER_VERSION))
    put('python', sys.version + '\n' + os.path.normcase(sys.executable))
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('compile_cache.py', 'launch_dispatch.py'):
        put('tool', name + '=' + str(_sha_file(os.path.join(here, name))))
    put('compiler', compiler_identity(cache_dir, p.compiler, p.lang))
    for x in key_args(p):
        put('arg', x)
    for x in _dep_options(p, root):
        put('dep', x)
    put('output', strip_root(os.path.abspath(p.output), root))
    put('cwd', strip_root(cwd, root))
    for x in delegate:
        if not x.startswith('--cache-dir='):
            put('chain', _norm_anywhere(x, root))
    for name in ENV_IN_KEY:
        put('env', name + '=' + os.environ.get(name, '\x01unset'))
    return h.hexdigest()


def _source_of(pyc):
    """The module source a bytecode file in a __pycache__ folder (or under sys.pycache_prefix) was made from, or None."""
    import importlib.util
    try:
        source = importlib.util.source_from_cache(pyc)
    except (ValueError, NotImplementedError):
        return None
    return source if os.path.isfile(source) else None


def _loadable_bytecode(source):
    """The bytecode file CPython would run in place of this module source, or None: it would compile the source. It
    looks where importlib.util.cache_from_source says and takes the file when it has this Python's magic number and
    passes the check it was written with (importlib's SourceLoader.get_code): the source's write time and size, the
    source's hash, or none at all (unchecked hash-based bytecode)."""
    import _imp
    import importlib.util
    try:
        pyc = importlib.util.cache_from_source(source)
        with open(pyc, 'rb') as f:
            head = f.read(16)
        st = os.stat(source)
    except (OSError, ValueError, NotImplementedError):
        return None
    if len(head) < 16 or head[:4] != importlib.util.MAGIC_NUMBER:
        return None
    flags = int.from_bytes(head[4:8], 'little')
    if flags & ~0b11:
        return None
    if flags & 0b1:
        check = _imp.check_hash_based_pycs
        if check != 'never' and (flags & 0b10 or check == 'always'):
            try:
                with open(source, 'rb') as f:
                    if head[8:16] != importlib.util.source_hash(f.read()):
                        return None
            except OSError:
                return None
        return pyc
    if (head[8:12] != (int(st.st_mtime) & 0xFFFFFFFF).to_bytes(4, 'little')
            or head[12:16] != (st.st_size & 0xFFFFFFFF).to_bytes(4, 'little')):
        return None
    return pyc


def _bytecode_is(pyc, source):
    """Whether a bytecode file holds the code its module source compiles to, as importlib compiles it. Code objects
    compare by their bytecode, constants, names and line tables, not by marshal's bytes."""
    import marshal
    try:
        with open(pyc, 'rb') as f:
            data = f.read()
        with open(source, 'rb') as f:
            text = f.read()
        return marshal.loads(data[16:]) == compile(text, source, 'exec', dont_inherit=True)
    except (OSError, ValueError, EOFError, TypeError, SyntaxError):
        return False


def _variant_holds(cache_dir, checks, root, cwd, cpp_cache):
    for check in checks:
        if check[0] == 'absent' and not _path_absent(_denorm(check[1], root)):
            return False
        if check[0] == 'file':
            path = _denorm(check[1], root)
            if _sha_file(path) != check[2]:
                return False
            # A module source: what CPython would run for it now must be what it compiles to.
            pyc = _loadable_bytecode(path) if path.endswith('.py') else None
            if pyc and not _bytecode_is(pyc, path):
                return False
    for check in checks:
        if check[0] == 'cc':
            try:
                if _cc_check(cache_dir, [_denorm(a, root) for a in check[1]], cwd, cpp_cache) != check[2]:
                    return False
            except (Unhandled, OSError):
                return False
    return True


def _result_key(key, checks, root):
    return hashlib.sha256(json.dumps([key, checks, root]).encode('utf-8', 'surrogateescape')).hexdigest()


def _read_manifest(path):
    try:
        with open(path, 'rb') as f:
            data = f.read()
    except OSError:
        return []
    if not data.startswith(MANIFEST_MAGIC):
        return []
    try:
        return json.loads(data[len(MANIFEST_MAGIC):].decode('utf-8', 'surrogateescape'))
    except ValueError:
        return []


def _merge_variant(manifest_path, variant):
    """Put a variant in front of the entry's others (at most MAX_VARIANTS), one writer at a time: two builds storing at
    once would each write back the list they read, and one variant would be lost. Without the lock, nothing is
    written (OSError: the result is not stored)."""
    os.makedirs(os.path.dirname(manifest_path), exist_ok=True)
    fd = os.open(manifest_path + '.lock', os.O_WRONLY | os.O_CREAT | getattr(os, 'O_BINARY', 0))
    locked = False
    try:
        if not _lock(fd):
            raise OSError("another build held the entry's lock")
        locked = True
        variants = [variant] + [v for v in _read_manifest(manifest_path) if v.get('result') != variant['result']]
        data = MANIFEST_MAGIC + json.dumps(variants[:MAX_VARIANTS]).encode('utf-8', 'surrogateescape')
        for _ in range(200):
            if atomic_write(manifest_path, data):
                return
            time.sleep(0.01)  # Windows: a lookup has it open
        raise OSError('the entry stayed open elsewhere')
    finally:
        if locked:
            _unlock(fd)
        os.close(fd)


def _pack_result(files, out, err, root):
    import zlib
    payload = b''.join(data for _, data in files) + out + err
    header = {'files': [[name, len(data)] for name, data in files], 'out': len(out), 'err': len(err),
              'root': root, 'sha': hashlib.sha256(payload).hexdigest()}
    return RESULT_MAGIC + json.dumps(header).encode('utf-8', 'surrogateescape') + b'\n' + zlib.compress(payload, 1)


def _unpack_result(data):
    import zlib
    nl = data.find(b'\n', len(RESULT_MAGIC))
    if not data.startswith(RESULT_MAGIC) or nl < 0:
        return None
    try:
        h = json.loads(data[len(RESULT_MAGIC):nl].decode('utf-8', 'surrogateescape'))
        payload = zlib.decompress(data[nl + 1:])
    except (ValueError, zlib.error):
        return None
    if (hashlib.sha256(payload).hexdigest() != h['sha']
            or len(payload) != sum(n for _, n in h['files']) + h['out'] + h['err']):
        return None
    files, at = [], 0
    for name, n in h['files']:
        files.append((name, payload[at:at + n]))
        at += n
    return files, payload[at:at + h['out']], payload[at + h['out']:], h['root']


def _ipa_restore_files(files, checks, root):
    """Verify the whole dump bundle before touching any output. Return the surviving files to restore."""
    by_name = dict(files)
    deleted = set()
    for check in checks:
        if check[0] != 'ipa':
            continue
        _, name, sha, consumed = check
        data = by_name.get(name)
        if not data or hashlib.sha256(data).hexdigest() != sha:
            return None
        path = _denorm(name, root)
        try:
            if _dump_stamp(path) is not None and (consumed or _sha_file(path) != sha):
                return None
        except (Unhandled, OSError):
            return None
        if consumed:
            deleted.add(name)
    return [(name, data) for name, data in files if name not in deleted]


def _say_launcher(text):
    sys.stderr.write('compile cache: ' + text + '\n')
    sys.stderr.flush()


def _run_chain(command):
    # The launchers' own call, which launch_dispatch.py runs in this process as a level.
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def launcher_compile(cache_dir, max_bytes, delegate, compiler, args):
    global _TRACE
    command = delegate + [compiler] + args
    try:
        p = parse(compiler, args)
        root = p.prefix_map[0] if p.prefix_map else None
        route = _route(args[p.source], root)
        if route is None or not _in_process(command):
            return _run_chain(command)  # not a reviewed recipe, or a chain the trace can't see: nothing to say
        for name in ENV_UNHANDLED:
            if os.environ.get(name):
                raise Unhandled('environment ' + name)
        cwd = os.getcwd()
        key = _launcher_key(cache_dir, p, delegate, cwd)
    except (Unhandled, OSError):
        return _run_chain(command)  # the compile cache inside the chain says why, if it is a compile at all
    src = args[p.source]
    output = os.path.normcase(os.path.abspath(p.output))
    needed = {output} | ({os.path.normcase(os.path.abspath(_depfile(p)))} if p.has_depfile else set())
    manifest_path = entry_path(cache_dir, key)
    cpp_cache = {}
    t = time.perf_counter()
    for variant in _read_manifest(manifest_path):
        if variant.get('root') != root or not _variant_holds(cache_dir, variant['checks'], root, cwd, cpp_cache):
            continue
        result_path = entry_path(cache_dir, variant['result'])
        try:
            with open(result_path, 'rb') as f:
                result = _unpack_result(f.read())
        except OSError:
            result = None
        if result is None:
            continue
        files, out, err, _ = result
        files = _ipa_restore_files(files, variant['checks'], root)
        if files is None:
            continue
        if not needed <= {os.path.normcase(_denorm(name, root)) for name, _ in files}:
            continue
        files.sort(key=lambda f: os.path.normcase(_denorm(f[0], root)) == output)  # the object last
        for name, data in files:
            target = _denorm(name, root)
            if not atomic_write(target, data) and not _write_plain(target, data):
                raise OSError('could not restore cached compiler output: ' + target)
        for path in (manifest_path, result_path):
            try:
                os.utime(path)
            except OSError:
                pass
        emit(out, err)
        PHASES['check'] = time.perf_counter() - t
        _say_launcher('launcher hit for %s (%d files, checked in %.1f s)' % (src, len(files), PHASES['check']))
        log_event('launcher-hit', variant['result'][:16], src)
        return 0
    PHASES['check'] = time.perf_counter() - t

    inner = [opt.split('=', 1)[1] for opt in delegate if opt.startswith('--cache-dir=')]
    trace = _Trace([cache_dir, os.environ.get('CTRPORT_CCACHE_DIR')] + inner,
                   [os.environ.get('CTRPORT_CCACHE_LOG'), os.environ.get('CTRPORT_LAUNCH_DISPATCH_LOG')])
    sys.addaudithook(_audit)
    popen = subprocess.Popen
    t = time.perf_counter()
    with _Capture() as captured:
        _TRACE = trace
        subprocess.Popen = _watched_popen(trace, lambda a: _snapshot(trace, a, compiler, popen))
        try:
            rc = _run_chain(command)
        finally:
            subprocess.Popen = popen
            _TRACE = None
    PHASES['chain'] = time.perf_counter() - t
    if rc != 0 or not any(_call_mode(_split_command(args) or ()) == '-S' for args, _, _ in trace.calls):
        return rc
    try:
        checks, files = _record(cache_dir, trace, p, compiler, root, cwd, route)
        out, err = _drop_reports(captured.out), _drop_reports(captured.err)
        result = _result_key(key, checks, root)
        os.makedirs(os.path.dirname(entry_path(cache_dir, result)), exist_ok=True)
        if not atomic_write(entry_path(cache_dir, result), _pack_result(files, out, err, root)):
            raise OSError('the result stayed open elsewhere')
        _merge_variant(manifest_path, {'checks': checks, 'result': result, 'root': root})
    except Unhandled as e:
        _say_launcher('launcher result for %s not cached: %s' % (src, e))
        log_event('launcher-uncached', str(e), src)
        return 0
    except OSError as e:
        _say_launcher('launcher result for %s not stored: %s' % (src, e))
        log_event('launcher-uncached', 'not stored: %s' % e, src)
        return 0
    _say_launcher('launcher miss for %s: stored %d files, %d checks' % (src, len(files), len(checks)))
    log_event('launcher-miss', result[:16], src)
    if random.random() < 1.0 / 64:
        try:
            trim(cache_dir, max_bytes)
        except OSError:
            pass
    return 0


def _check_assembler(argv, seq, written):
    """Raises Unhandled unless this assembler run reads nothing but one file the chain wrote before it."""
    reads = [a for a in argv[1:] if a.startswith(ASSEMBLER_READS)]
    if reads:
        raise Unhandled('an assembler run with the option %s' % reads[0])
    inputs, i = [], 1
    while i < len(argv):
        if argv[i] in SEPARATE_VALUE:
            i += 2
            continue
        if not argv[i].startswith('-'):
            inputs.append(i)
        i += 1
    if argv.count('-x') != 1 or _call_mode(argv) != '-c' or len(inputs) != 1 or inputs[0] < argv.index('-x'):
        raise Unhandled('an assembler run on more than one file')
    path = argv[inputs[0]]
    if written.get(os.path.normcase(os.path.abspath(path)), seq) >= seq:
        raise Unhandled('an assembler run on a file the chain did not write')
    with open(path, 'rb') as f:
        if _ASSEMBLER_INPUT.search(f.read()):
            raise Unhandled('an assembler run that reads more files')


def _record(cache_dir, trace, p, compiler, root, cwd, route):
    """(checks, files) of a traced run of the chain, or raises Unhandled: it can't be kept."""
    if trace.refused:
        raise Unhandled(trace.refused)
    for proc in trace.procs:
        if proc.returncode != 0:
            raise Unhandled('a process in the chain ended with status %s' % proc.returncode)
    if root is None or os.path.normcase(os.path.abspath(os.path.join(root, route))) not in trace.routes:
        raise Unhandled('the chain did not run %s' % route)
    written = {os.path.normcase(path): seq for path, seq in trace.writes.items()}  # path -> when first written
    outputs = dict(trace.writes)
    calls = []
    ipa_writes = {}
    for args, call_cwd, seq in trace.calls:
        argv = _split_command(args)
        if argv is None:
            raise Unhandled('a command line it cannot read back')
        if not _same_path(argv[0], compiler):
            raise Unhandled('the chain ran %s' % os.path.basename(argv[0]))
        if call_cwd != cwd:
            raise Unhandled('a compiler run in another working directory')
        if ('-MD' in argv or '-MMD' in argv) and '-MF' not in argv:
            raise Unhandled('a dependency file without -MF')
        calls.append((argv, seq))
        for opt in ('-o', '-MF'):
            if opt in argv[:-1]:
                path = os.path.abspath(argv[argv.index(opt) + 1])
                # The earliest write counts: a launcher may rewrite in place what the compiler wrote.
                written[os.path.normcase(path)] = min(seq, written.get(os.path.normcase(path), seq))
                outputs.setdefault(path, seq)
        if not _is_assembler(argv):
            if tuple(argv) not in trace.snapshots:
                raise Unhandled('a compiler run with nothing taken before it started')
            _, parsed = _check_parse(argv)
            for path in parsed.ipa_dumps.values():
                path = os.path.abspath(path)
                ipa_writes[os.path.normcase(path)] = path, seq
    if written.keys() & ipa_writes.keys():
        raise Unhandled('an IPA dump aliases another compiler output')
    written.update((name, seq) for name, (_, seq) in ipa_writes.items())
    checks, cpp_cache = [], {}
    for path, (seq, absent_unlinks) in trace.removed.items():
        n = os.path.normcase(path)
        if written.get(n, seq) < seq or (n in ipa_writes and trace.ipa_before[n] is None):
            continue
        if absent_unlinks and n not in written and _path_absent(path):
            checks.append(['absent', strip_root(path, root)])
            continue
        raise Unhandled('the chain deleted %s (or renamed it away), which it did not make'
                        % os.path.basename(path))
    for argv, seq in calls:
        if _is_assembler(argv):
            _check_assembler(argv, seq, written)
            continue
        checks.append(['cc', [_norm_anywhere(a, root) for a in argv], _cc_check(cache_dir, argv, cwd, cpp_cache)])
        # What the run read, taken just before it started (_snapshot), must be what the check now holds.
        text, before = trace.snapshots[tuple(argv)]
        for path, sha in sorted(before.items()):
            if _sha_file(path) != sha:
                raise Unhandled('%s changed while the chain ran' % os.path.basename(path))
        if cpp_cache[tuple(argv)][0] != text:
            raise Unhandled('the preprocessed source of a compiler run changed while the chain ran')
    for path, seq in trace.reads.items():
        n = os.path.normcase(path)
        if trace._under(n, trace.python_dirs) or trace._under(n, trace.ignore_dirs):
            continue  # Python's own library (the version is in the key), the caches
        if n.endswith('.pyc'):
            # Bytecode CPython ran in place of a module's source: it must be what that source compiles to, and the
            # source is what the checks hold.
            source = _source_of(path)
            if source is None:
                raise Unhandled('the chain ran the bytecode %s, which has no source' % os.path.basename(path))
            if trace.read_sha.get(path) != _sha_file(path) or not _bytecode_is(path, source):
                raise Unhandled('the chain ran bytecode for %s that its source does not compile to'
                                % os.path.basename(source))
            path, n = source, os.path.normcase(source)
        elif trace._skip(path):
            continue  # the logs
        if n in written:
            if written[n] < seq:
                continue  # made in this run
            raise Unhandled('the chain read %s before writing it' % path)
        sha = _sha_file(path)
        if trace.read_sha.get(path, sha) != sha:
            raise Unhandled('%s changed while the chain ran' % os.path.basename(path))
        checks.append(['file', strip_root(path, root), sha])
    for path, what in ((p.output, 'the object'), (_depfile(p), 'the dependency file')):
        if path is not None and (os.path.normcase(os.path.abspath(path)) not in written or not os.path.isfile(path)):
            raise Unhandled('the chain did not write %s' % what)
    folder = os.path.normcase(os.path.dirname(os.path.abspath(p.output)))
    files = []
    for path in outputs:
        if not os.path.exists(path):
            continue  # a temporary file, gone again
        if os.path.dirname(os.path.normcase(path)) != folder:
            raise Unhandled('the chain wrote %s outside the object\'s folder' % os.path.basename(path))
        with open(path, 'rb') as f:
            files.append((strip_root(path, root), f.read()))
    for n, (path, _) in ipa_writes.items():
        if os.path.dirname(n) != folder:
            raise Unhandled('IPA dump outside the object folder: ' + path)
        consumed = n in trace.ipa_removed and _dump_stamp(path) is None
        data = trace.ipa_reads[n] if consumed else _fresh_dump(path, trace.ipa_before[n])
        name = strip_root(path, root)
        checks.append(['ipa', name, hashlib.sha256(data).hexdigest(), consumed])
        files.append((name, data))
    unique = {json.dumps(c): c for c in checks}
    return [unique[k] for k in sorted(unique)], files


# ---------------------------------------------------------------------------------------------------------------------
# Main

def run_real(compiler, args):
    return subprocess.call([compiler] + args)


def emit(stdout, stderr):
    if stdout:
        sys.stdout.buffer.write(stdout)
        sys.stdout.buffer.flush()
    if stderr:
        sys.stderr.buffer.write(stderr)
        sys.stderr.buffer.flush()


def preprocess_args(p):
    """The compile's arguments as a preprocessor run: without -c and -o, with -E. -MD -MF -MT stay, so this run
    writes the dependency file."""
    out = []
    a = p.args
    i = 0
    while i < len(a):
        if a[i] == '-o':
            i += 2
            continue
        if a[i] != '-c':
            out.append(a[i])
        i += 1
    return out + ['-E']


def compute_key(p, ident, cwd, preprocessed, inputs):
    root = p.prefix_map[0] if p.prefix_map else None
    h = hashlib.sha256()

    def put(tag, value):
        if isinstance(value, str):
            value = value.encode('utf-8', 'surrogateescape')
        h.update(tag.encode() + b'\x00' + str(len(value)).encode() + b'\x00' + value)

    put('version', str(VERSION))
    put('compiler', ident)
    put('lang', p.lang)
    for x in key_args(p):
        put('arg', x)
    put('cwd', strip_root(cwd, root))
    for name in ENV_IN_KEY:
        put('env', name + '=' + os.environ.get(name, '\x01unset'))
    put('cpp', normalize_preprocessed(preprocessed, root))
    for name, digest in inputs:
        put('input', name + '=' + digest)
    return h.hexdigest()


def cached_compile(cache_dir, max_bytes, compiler, args):
    try:
        p = parse(compiler, args)
        for name in ENV_UNHANDLED:
            if os.environ.get(name):
                raise Unhandled('environment ' + name)
    except Unhandled as e:
        log_event('uncached', str(e), _src_guess(args))
        return run_real(compiler, args)
    src = args[p.source]
    try:
        ident = compiler_identity(cache_dir, compiler, p.lang)
    except (Unhandled, OSError) as e:
        log_event('uncached', 'compiler identity: %s' % e, src)
        return run_real(compiler, args)

    t = time.perf_counter()
    # -v lists the directories searched and -dI keeps the #include lines as written (pch_beside).
    pre = subprocess.run([compiler] + preprocess_args(p) + ['-v', '-dI'], stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE)
    PHASES['cpp'] = time.perf_counter() - t
    if pre.returncode != 0:
        log_event('uncached', 'preprocessor failed', src)
        return run_real(compiler, args)
    data = pre.stdout
    if b'.incbin' in data or b'.include' in data or re.search(rb'(?m)^\s*#\s*embed', data):
        log_event('uncached', 'reads files the preprocessor does not see', src)
        return run_real(compiler, args)
    forced = _forced_includes(args)
    dirs = [os.path.dirname(os.path.abspath(src))] + search_dirs(pre.stderr) + (['.'] if forced else [])
    gch = pch_beside(data, dirs, forced)
    if gch:  # the compiler would read it in place of a header gcc -E read
        log_event('uncached', 'precompiled header %s' % os.path.basename(gch), src)
        return run_real(compiler, args)

    root = p.prefix_map[0] if p.prefix_map else None
    t = time.perf_counter()
    try:
        key = compute_key(p, ident, os.getcwd(), data, input_digests(data, root))
    except Unhandled as e:
        log_event('uncached', str(e), src)
        return run_real(compiler, args)
    PHASES['key'] = time.perf_counter() - t
    path = entry_path(cache_dir, key)
    try:
        with open(path, 'rb') as f:
            entry = unpack_entry(f.read())
    except OSError:
        entry = None
    if entry is not None:
        obj, so, se, eroot = entry
        if (so or se) and eroot != root:
            entry = None  # its messages name another worktree's files: compile here instead
        else:
            atomic_write(p.output, obj) or _write_plain(p.output, obj)
            try:
                os.utime(path)
            except OSError:
                pass
            emit(so, se)
            log_event('hit', key[:16], src)
            return 0
    elif os.path.exists(path):
        _rm(path)  # corrupt

    t = time.perf_counter()
    r = subprocess.run([compiler] + args, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    PHASES['cc'] = time.perf_counter() - t
    emit(r.stdout, r.stderr)
    if r.returncode != 0:
        log_event('uncached', 'compile failed', src)
        return r.returncode
    try:
        with open(p.output, 'rb') as f:
            obj = f.read()
        os.makedirs(os.path.dirname(path), exist_ok=True)
        atomic_write(path, pack_entry(obj, r.stdout, r.stderr, root))
    except OSError as e:
        log_event('miss', 'not stored: %s' % e, src)
        return 0
    log_event('miss', key[:16], src)
    if random.random() < 1.0 / 64:
        try:
            trim(cache_dir, max_bytes)
        except OSError:
            pass
    return 0


def _write_plain(path, data):
    with open(path, 'wb') as f:
        f.write(data)
    return True


def _src_guess(args):
    for a in args:
        if not a.startswith('-') and os.path.splitext(a)[1] in LANG_BY_EXT:
            return a
    return '?'


def default_cache_dir():
    return os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                        'scratch', 'ccache')


def main(argv):
    if len(argv) >= 2 and argv[0] == '--summary':
        print(summary(argv[1]))
        return 0
    cache_dir = os.environ.get('CTRPORT_CCACHE_DIR') or None
    max_gb = float(os.environ.get('CTRPORT_CCACHE_MAX_GB') or DEFAULT_MAX_GB)
    delegate = None
    while argv and argv[0].startswith('--'):
        opt = argv.pop(0)
        if opt.startswith('--cache-dir='):
            cache_dir = cache_dir or opt.split('=', 1)[1]  # the environment wins
        elif opt.startswith('--max-gb='):
            if not os.environ.get('CTRPORT_CCACHE_MAX_GB'):
                max_gb = float(opt.split('=', 1)[1])
        elif opt == '--launcher':
            if LAUNCHER_MARKER not in argv:
                sys.stderr.write('compile_cache.py: --launcher without %s\n' % LAUNCHER_MARKER)
                return 2
            at = argv.index(LAUNCHER_MARKER)
            delegate, argv = argv[:at], argv[at + 1:]
            break
        elif opt == '--':
            break
        else:
            sys.stderr.write('compile_cache.py: unknown option %s\n' % opt)
            return 2
    if not argv or delegate == []:
        sys.stderr.write('usage: compile_cache.py [--cache-dir=DIR] [--max-gb=N] <compiler> <args...>\n'
                         '       compile_cache.py [...] --launcher <launcher chain...> %s <compiler> <args...>\n'
                         % LAUNCHER_MARKER)
        return 2
    compiler, args = argv[0], argv[1:]
    if delegate is not None:
        if os.environ.get('CTRPORT_CCACHE', '1') == '0':
            return _run_chain(delegate + [compiler] + args)
        cache_dir = cache_dir or default_cache_dir()
        try:
            os.makedirs(cache_dir, exist_ok=True)
        except OSError:
            return _run_chain(delegate + [compiler] + args)
        return launcher_compile(cache_dir, int(max_gb * (1 << 30)), delegate, compiler, args)
    if os.environ.get('CTRPORT_CCACHE', '1') == '0':
        return run_real(compiler, args)
    cache_dir = cache_dir or default_cache_dir()
    try:
        os.makedirs(cache_dir, exist_ok=True)
    except OSError:
        return run_real(compiler, args)
    return cached_compile(cache_dir, int(max_gb * (1 << 30)), compiler, args)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
