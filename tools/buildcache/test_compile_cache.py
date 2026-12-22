"""Tests for the compiler cache: py -3 -m pytest -q tools/buildcache/test_compile_cache.py

The unit tests need nothing else. The end-to-end tests run the real devkitARM compiler (skipped without it) through
compile_cache.py on small sources in two directory trees that stand in for two worktrees.
"""
from __future__ import annotations

import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import pytest

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import compile_cache as cc

SCRIPT = str(HERE / 'compile_cache.py')
REPO = HERE.parents[1]
ROOT = ('E' + ':/work/tree-a') if os.name == 'nt' else '/work/tree-a'
CMAKE_LINE = ['-march=armv6k', '-mtune=mpcore', '-mfloat-abi=hard', '-D__3DS__', '-g', '-O2', '-DNDEBUG',
              '-std=gnu99', '-Wall', '-Wextra', '-Wno-format', '-ffast-math', '-fomit-frame-pointer',
              '-DCTRPORT_GAME_TITLE="DELTARUNE"', '-I' + ROOT + '/engine/src', '-isystem', ROOT + '/vendor',
              '-ffile-prefix-map=' + ROOT + '=.', '-MD', '-MT', 'CMakeFiles/x.dir/vm.o', '-MF',
              'CMakeFiles/x.dir/vm.o.d', '-o', 'CMakeFiles/x.dir/vm.o', '-c', ROOT + '/engine/src/vm.c']


def other_root(args, new_root):
    return [a.replace(ROOT, new_root) for a in args]


# ---------------------------------------------------------------------------------------------------------------------
# Command line

def test_parse_cmake_compile_line():
    p = cc.parse('gcc', CMAKE_LINE)
    assert p.lang == 'c'
    assert p.output == 'CMakeFiles/x.dir/vm.o'
    assert p.has_depfile
    assert p.prefix_map == (ROOT, '.')
    assert CMAKE_LINE[p.source].endswith('vm.c')


@pytest.mark.parametrize('change, reason', [
    (lambda a: [x for x in a if x != '-c'], 'no -c'),
    (lambda a: a + ['-E'], 'option -E'),
    (lambda a: a + ['-S'], 'option -S'),
    (lambda a: a + ['-M'], 'option -M'),
    (lambda a: a + ['-MP'], 'option -MP'),
    (lambda a: a + ['other.c'], '2 inputs'),
    (lambda a: a + ['@args.rsp'], 'response file'),
    (lambda a: a + ['-save-temps'], 'option -save-temps'),
    (lambda a: a + ['-flto'], 'option -flto'),
    (lambda a: a + ['-fprofile-generate'], 'option -fprofile-generate'),
    (lambda a: a + ['-gsplit-dwarf'], 'option -gsplit-dwarf'),
    (lambda a: a + ['-Wp,-MD,x.d'], 'option -Wp,-MD,x.d'),
    (lambda a: a + ['-Wa,-adhln=x.lst'], 'option -Wa,-adhln=x.lst'),
    (lambda a: a + ['-frecord-gcc-switches'], 'option -frecord-gcc-switches'),
    (lambda a: a + ['-fdebug-prefix-map=/a=b'], 'option -fdebug-prefix-map=/a=b'),
    (lambda a: a + ['-B', '/elsewhere'], 'option -B'),
    (lambda a: a + ['-specs', 'x.specs'], 'option -specs'),
    (lambda a: a + ['--frobnicate'], 'option --frobnicate'),
    (lambda a: a + ['-v'], 'option -v'),
    (lambda a: a + ['-MT', 'second'], '-MD needs exactly one -MF and one -MT'),
    (lambda a: [x for x in a if x not in ('-MF', 'CMakeFiles/x.dir/vm.o.d')], '-MD needs exactly one -MF and one -MT'),
    (lambda a: [x for x in a if x != '-MD'], '-MF/-MT without -MD'),
    (lambda a: a[:-1] + [a[-1][:-2] + '.S'], 'language None'),
    (lambda a: a[:-1] + ['-'], 'stdin input'),
    (lambda a: a + ['-x', 'assembler-with-cpp'], 'language assembler-with-cpp'),
])
def test_parse_falls_back(change, reason):
    with pytest.raises(cc.Unhandled) as e:
        cc.parse('gcc', change(list(CMAKE_LINE)))
    if reason != 'language None':
        assert str(e.value) == reason
    else:
        assert str(e.value).startswith('language')


def test_parse_no_output_falls_back():
    a = list(CMAKE_LINE)
    i = a.index('-o')
    del a[i:i + 2]
    with pytest.raises(cc.Unhandled, match='no -o'):
        cc.parse('gcc', a)


def test_no_map_or_two_maps_or_odd_root_means_no_normalization():
    a = [x for x in CMAKE_LINE if not x.startswith('-ffile-prefix-map')]
    assert cc.parse('gcc', a).prefix_map is None
    assert cc.parse('gcc', a + ['-ffile-prefix-map=/x=.', '-ffile-prefix-map=/y=.']).prefix_map is None
    assert cc.parse('gcc', a + ['-ffile-prefix-map=relative=.']).prefix_map is None
    assert cc.parse('gcc', a + ['-ffile-prefix-map=/with space=.']).prefix_map is None
    assert cc.parse('gcc', a + ['-ffile-prefix-map=/a$b=.']).prefix_map is None


# ---------------------------------------------------------------------------------------------------------------------
# Normalization

def test_strip_root_only_at_a_component_boundary():
    P = cc.PLACEHOLDER
    assert cc.strip_root('/r/x/engine/vm.c', '/r/x') == P + '/engine/vm.c'
    assert cc.strip_root('/r/x', '/r/x') == P
    assert cc.strip_root('/r/xy/engine/vm.c', '/r/x') == '/r/xy/engine/vm.c'
    assert cc.strip_root('/r/x/a', '/r/x/') == P + 'a'
    # The compiler does not map a path shorter than the prefix: neither may the key.
    assert cc.strip_root('/r/x', '/r/x/') == '/r/x'
    assert cc.strip_root('/other/r/x/a', '/r/x') == '/other/r/x/a'
    assert cc.strip_root('/R/X/a', '/r/x') == '/R/X/a'  # case differs: kept (the compiler may map it; safe)
    assert cc.strip_root('/r/x/a', None) == '/r/x/a'


@pytest.mark.skipif(os.name != 'nt', reason='Windows separators')
def test_strip_root_windows_separators():
    P = cc.PLACEHOLDER
    assert cc.strip_root('C:\\w\\a\\build\\x', 'C:/w/a') == P + '\\build\\x'
    assert cc.strip_root('C:/w/a\\b', 'C:/w/a') == P + '\\b'


def test_normalize_preprocessed_touches_linemarkers_only():
    src = ('# 0 "{r}/engine/src/vm.c"\n'
           '# 1 "{w}//"\n'
           '# 1 "<built-in>"\n'
           'const char* s = "{r}/engine/src/vm.c";\n'
           '# 12 "{r}/engine/src/vm.h" 1 3 4\n'
           'int x;\n'
           '# 3 "/usr/include/stdio.h" 2\n')
    w = ROOT.replace('/', '\\\\') + '\\\\build' if os.name == 'nt' else ROOT + '/build'
    data = src.format(r=ROOT, w=w).encode()
    out = cc.normalize_preprocessed(data, ROOT).decode()
    lines = out.split('\n')
    P = cc.PLACEHOLDER
    assert lines[0] == '# 0 "%s/engine/src/vm.c"' % P
    if os.name == 'nt':
        assert lines[1] == '# 1 "%s\\\\build//"' % P
    else:
        assert lines[1] == '# 1 "%s/build//"' % P
    assert lines[2] == '# 1 "<built-in>"'
    assert lines[3] == 'const char* s = "%s/engine/src/vm.c";' % ROOT  # content: as is
    assert lines[4] == '# 12 "%s/engine/src/vm.h" 1 3 4' % P
    assert lines[6] == '# 3 "/usr/include/stdio.h" 2'
    assert cc.normalize_preprocessed(data, None) == data


def test_key_args_drop_outputs_and_normalize_preprocessor_paths():
    p = cc.parse('gcc', CMAKE_LINE)
    k = cc.key_args(p)
    P = cc.PLACEHOLDER
    assert not any('vm.o' in x for x in k)
    assert '-I' + P + '/engine/src' in k
    assert P + '/vendor' in k
    assert '-ffile-prefix-map=' + P + '=.' in k
    assert '<src>' + P + '/engine/src/vm.c' in k
    assert '-O2' in k and '-g' in k
    q = cc.parse('gcc', other_root(CMAKE_LINE, ROOT + '-other'))
    assert cc.key_args(q) == k


def key_for(args, cwd, pre, ident='gcc 16.1', inputs=()):
    return cc.compute_key(cc.parse('gcc', args), ident, cwd, pre, list(inputs))


def test_key_is_the_same_across_mapped_roots_and_differs_otherwise():
    root_b = ROOT + '-other'
    pre_a = ('# 0 "%s/engine/src/vm.c"\nint x;\n' % ROOT).encode()
    pre_b = ('# 0 "%s/engine/src/vm.c"\nint x;\n' % root_b).encode()
    a = key_for(CMAKE_LINE, ROOT + '/build/3ds', pre_a)
    b = key_for(other_root(CMAKE_LINE, root_b), root_b + '/build/3ds', pre_b)
    assert a == b
    # Different working directory below the root: different debug information.
    assert key_for(CMAKE_LINE, ROOT + '/build/3ds-o3ds', pre_a) != a
    # Code that holds the path itself (not a linemarker) keeps the roots apart.
    lit_a = pre_a + ('char* p = "%s";\n' % ROOT).encode()
    lit_b = pre_b + ('char* p = "%s";\n' % root_b).encode()
    assert key_for(CMAKE_LINE, ROOT + '/b', lit_a) != key_for(other_root(CMAKE_LINE, root_b), root_b + '/b', lit_b)
    # Without the prefix map nothing is normalized.
    nomap = [x for x in CMAKE_LINE if not x.startswith('-ffile-prefix-map')]
    assert key_for(nomap, ROOT + '/build/3ds', pre_a) != \
        key_for(other_root(nomap, root_b), root_b + '/build/3ds', pre_b)
    # Anything that changes code generation changes the key.
    assert key_for([x if x != '-O2' else '-O3' for x in CMAKE_LINE], ROOT + '/build/3ds', pre_a) != a
    assert key_for(CMAKE_LINE + ['-DEXTRA'], ROOT + '/build/3ds', pre_a) != a
    assert key_for(CMAKE_LINE, ROOT + '/build/3ds', pre_a + b' ') != a
    assert key_for(CMAKE_LINE, ROOT + '/build/3ds', pre_a, ident='gcc 16.2') != a
    # The output and dependency file names don't.
    renamed = [x.replace('vm.o', 'other.o') for x in CMAKE_LINE]
    assert key_for(renamed, ROOT + '/build/3ds', pre_a) == a


def test_key_follows_environment(monkeypatch):
    pre = b'int x;\n'
    monkeypatch.delenv('SOURCE_DATE_EPOCH', raising=False)
    a = key_for(CMAKE_LINE, ROOT, pre)
    monkeypatch.setenv('SOURCE_DATE_EPOCH', '1')
    assert key_for(CMAKE_LINE, ROOT, pre) != a


def test_key_follows_input_file_content_by_repo_relative_name(tmp_path):
    pre = b'int x;\n'
    a = key_for(CMAKE_LINE, ROOT, pre, inputs=[(cc.PLACEHOLDER + '/engine/src/vm.c', '1' * 64)])
    assert key_for(CMAKE_LINE, ROOT, pre, inputs=[(cc.PLACEHOLDER + '/engine/src/vm.c', '2' * 64)]) != a
    assert key_for(CMAKE_LINE, ROOT, pre, inputs=[(cc.PLACEHOLDER + '/engine/src/vm2.c', '1' * 64)]) != a
    # The names come from the linemarkers, with the mapped root removed: two worktrees agree.
    tree_a, tree_b = tmp_path / 'tree-a', tmp_path / 'tree-bbbbbb'
    for tree in (tree_a, tree_b):
        (tree / 'src').mkdir(parents=True)
        (tree / 'src' / 'x.c').write_text('int x;\n')
        (tree / 'src' / 'lib.h').write_text(HEADER)
    marker = '# 1 "%s/src/x.c"\n# 1 "%s/src/lib.h" 1\n# 1 "<built-in>"\n# 1 "%s/build//"\nint x;\n'
    pres = [(marker % ((t.as_posix(),) * 3)).encode() for t in (tree_a, tree_b)]
    da, db = cc.input_digests(pres[0], tree_a.as_posix()), cc.input_digests(pres[1], tree_b.as_posix())
    assert da == db and [n for n, _ in da] == [cc.PLACEHOLDER + os.sep + os.path.join('src', 'lib.h'),
                                                cc.PLACEHOLDER + os.sep + os.path.join('src', 'x.c')]
    (tree_b / 'src' / 'lib.h').write_text(HEADER + '\n')
    assert cc.input_digests(pres[1], tree_b.as_posix()) != da
    (tree_b / 'src' / 'lib.h').unlink()
    with pytest.raises(cc.Unhandled):
        cc.input_digests(pres[1], tree_b.as_posix())


# ---------------------------------------------------------------------------------------------------------------------
# Storage

def test_entry_round_trip_and_corruption():
    e = cc.pack_entry(b'OBJ\x00\x01', b'out', b'warning: x\n', ROOT)
    assert cc.unpack_entry(e) == (b'OBJ\x00\x01', b'out', b'warning: x\n', ROOT)
    assert cc.unpack_entry(e[:-1]) is None
    assert cc.unpack_entry(e[:-1] + b'Y') is None
    assert cc.unpack_entry(b'junk') is None


def test_atomic_write_leaves_no_temp(tmp_path):
    p = tmp_path / 'e'
    assert cc.atomic_write(str(p), b'1')
    assert cc.atomic_write(str(p), b'2')
    assert p.read_bytes() == b'2'
    assert [x.name for x in tmp_path.iterdir()] == ['e']


def test_trim_removes_least_recently_used(tmp_path):
    now = time.time()
    for i in range(10):
        d = tmp_path / ('%02x' % i)
        d.mkdir()
        f = d / ('k' * 10)
        f.write_bytes(b'x' * 1000)
        os.utime(f, (now - 1000 + i, now - 1000 + i))
    stale = tmp_path / '00' / 'k.tmp1.2'
    stale.write_bytes(b'x')
    os.utime(stale, (now - 7200, now - 7200))
    (tmp_path / 'compilers').mkdir()
    removed = cc.trim(str(tmp_path), 5000, now=now)
    left = sorted(p.parent.name for p in tmp_path.glob('??/k*'))
    assert removed == 6
    assert left == ['06', '07', '08', '09']  # 4000 bytes <= 80% of 5000, newest kept
    assert not stale.exists()
    assert not (tmp_path / 'trim.lock').exists()
    assert cc.trim(str(tmp_path), 5000, now=now) == 0


def test_trim_backs_off_while_another_trims(tmp_path):
    (tmp_path / 'trim.lock').write_text('')
    d = tmp_path / 'ab'
    d.mkdir()
    (d / 'k').write_bytes(b'x' * 100)
    assert cc.trim(str(tmp_path), 10) == 0
    assert (d / 'k').exists()


def test_log_summary(tmp_path, monkeypatch):
    log = tmp_path / 'log'
    monkeypatch.setenv('CTRPORT_CCACHE_LOG', str(log))
    cc.log_event('hit', 'k', 'a.c')
    cc.log_event('hit', 'k', 'b.c')
    cc.log_event('miss', 'k', 'c.c')
    cc.log_event('uncached', 'no -c', 'd.c')
    text = cc.summary(str(log))
    assert text.startswith('compile cache: 4 compiles, 2 hits, 1 misses, 1 uncached (hit rate 50%); uncached: no -c x1')
    lines = log.read_text().splitlines()
    assert all(line.split('\t')[3].startswith('ms=') for line in lines)


def test_summary_totals_time(tmp_path):
    log = tmp_path / 'log'
    log.write_text('hit\tk\ta.c\tms=200 cpp=150 key=10\nhit\tk\tb.c\tms=400 cpp=300 key=10\n'
                   'miss\tk\tc.c\tms=3000 cpp=150 key=10 cc=2800\n')
    assert cc.summary(str(log)) == ('compile cache: 3 compiles, 2 hits, 1 misses, 0 uncached (hit rate 67%); '
                                    'hits 0.30 s each; misses 3.00 s each')


# ---------------------------------------------------------------------------------------------------------------------
# End to end with the real compiler

def find_gcc():
    for d in (os.environ.get('DEVKITARM', ''), 'C:/devkitPro/devkitARM', '/opt/devkitpro/devkitARM'):
        for name in ('arm-none-eabi-gcc.exe', 'arm-none-eabi-gcc'):
            p = os.path.join(d, 'bin', name)
            if d and os.path.isfile(p):
                return p.replace('\\', '/')
    return None


GCC = find_gcc()
needs_gcc = pytest.mark.skipif(GCC is None, reason='devkitARM not found')

HEADER = '#define GREETING "hi"\nint helper(int);\n'
SOURCE = ('#include "lib.h"\n#include <stdio.h>\n'
          'const char* where(void) { return __FILE__; }\n'
          'int f(int a) { return helper(a) + (int) sizeof(GREETING); }\n')
WARNING_SOURCE = SOURCE + 'int g(void) { int unused; return 0; }\n'


def make_tree(base, name, source=SOURCE):
    root = base / name
    (root / 'src').mkdir(parents=True)
    (root / 'build').mkdir()
    (root / 'src' / 'lib.h').write_text(HEADER)
    (root / 'src' / 'x.c').write_text(source)
    return root


def compile_line(root, extra=()):
    r = root.as_posix()
    return ['-march=armv6k', '-mfloat-abi=hard', '-g', '-O2', '-Wall', '-I' + r + '/src',
            '-ffile-prefix-map=' + r + '=.'] + list(extra) + \
           ['-MD', '-MT', 'CMakeFiles/x.o', '-MF', 'x.o.d', '-o', 'x.o', '-c', r + '/src/x.c']


def run_cached(root, cache, args, log=None, env=None):
    e = dict(os.environ)
    e.pop('CTRPORT_CCACHE', None)
    # Environment overrides --cache-dir in production; fixture caches must start empty even when pytest runs
    # inside a build campaign that supplies its own shared compiler cache.
    e.pop('CTRPORT_CCACHE_DIR', None)
    e.pop('CTRPORT_CCACHE_LOG', None)
    if log:
        e['CTRPORT_CCACHE_LOG'] = str(log)
    e.update(env or {})
    return subprocess.run([sys.executable, '-I', '-S', SCRIPT, '--cache-dir=' + str(cache), GCC] + args,
                          cwd=str(root / 'build'), capture_output=True, env=e)


def run_direct(root, args):
    return subprocess.run([GCC] + args, cwd=str(root / 'build'), capture_output=True)


def events(log):
    return [line.split('\t')[0] for line in log.read_text().splitlines()]


@needs_gcc
def test_hit_is_byte_identical_with_the_same_depfile_and_shares_across_roots(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    b = make_tree(tmp_path, 'tree-bbbbbb')
    # The reference: the plain compiler.
    assert run_direct(a, compile_line(a)).returncode == 0
    ref_obj, ref_dep = (a / 'build' / 'x.o').read_bytes(), (a / 'build' / 'x.o.d').read_bytes()
    assert run_direct(b, compile_line(b)).returncode == 0
    ref_obj_b, ref_dep_b = (b / 'build' / 'x.o').read_bytes(), (b / 'build' / 'x.o.d').read_bytes()
    assert ref_obj == ref_obj_b  # the prefix map at work
    for f in ('x.o', 'x.o.d'):
        (a / 'build' / f).unlink()
        (b / 'build' / f).unlink()

    r = run_cached(a, cache, compile_line(a), log)
    assert r.returncode == 0 and r.stderr == b''
    assert (a / 'build' / 'x.o').read_bytes() == ref_obj
    (a / 'build' / 'x.o').unlink()
    (a / 'build' / 'x.o.d').unlink()
    r = run_cached(a, cache, compile_line(a), log)
    assert r.returncode == 0 and r.stderr == b''
    assert (a / 'build' / 'x.o').read_bytes() == ref_obj
    assert (a / 'build' / 'x.o.d').read_bytes() == ref_dep

    r = run_cached(b, cache, compile_line(b), log)
    assert r.returncode == 0
    assert (b / 'build' / 'x.o').read_bytes() == ref_obj_b
    assert (b / 'build' / 'x.o.d').read_bytes() == ref_dep_b  # names tree-bbbbbb's files, not tree-a's
    assert b'tree-a' not in ref_dep_b
    assert events(log) == ['miss', 'hit', 'hit']


@needs_gcc
def test_header_change_misses(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    first = (a / 'build' / 'x.o').read_bytes()
    (a / 'src' / 'lib.h').write_text(HEADER.replace('"hi"', '"hello"'))
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    second = (a / 'build' / 'x.o').read_bytes()
    assert first != second
    assert run_direct(a, compile_line(a)).returncode == 0
    assert (a / 'build' / 'x.o').read_bytes() == second
    assert events(log) == ['miss', 'miss']


@needs_gcc
@pytest.mark.parametrize('before, after', [
    ('int f(int a) { return g(a); }\n', 'int f(int a) { return  g(a); }\n'),
    ('/* c */ int f(int a) { return g(a); }\n', '/* cc */ int f(int a) { return g(a); }\n'),
], ids=['space-inside-a-line', 'comment-before-code'])
def test_a_change_only_the_columns_show_misses(tmp_path, before, after):
    """gcc -E gives the same text for both; with -g the objects differ (column numbers). Key version 2 misses."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a', 'int g(int a);\n' + before)
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    (a / 'src' / 'x.c').write_text('int g(int a);\n' + after)
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    cached = (a / 'build' / 'x.o').read_bytes()
    assert run_direct(a, compile_line(a)).returncode == 0
    assert (a / 'build' / 'x.o').read_bytes() == cached
    assert events(log) == ['miss', 'miss']


@needs_gcc
@pytest.mark.parametrize('spelled', [False, True], ids=['beside-the-header', 'reached-by-a-spelling'])
def test_no_cached_object_where_gcc_could_use_a_precompiled_header(tmp_path, spelled):
    """gcc -c picks <name>.gch over the text header when it is valid; gcc -E (the key) reads the text header. The .gch
    here has another value, so a stored object would be stale. Spelled: #include <../alias/sample.h> through two -I
    roots, the .gch reached from the earlier one, the text header from the later one."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    text = '#define TOY_VALUE 11\n' + HEADER
    include = '#include <../alias/sample.h>' if spelled else '#include "lib.h"'
    a = make_tree(tmp_path, 'tree-a', SOURCE.replace('#include "lib.h"', include).replace(
        'int f(int a)', 'int value = TOY_VALUE;\nint f(int a)'))
    early, late = a / 'early' / 'include', a / 'late' / 'include'
    for d in (early, late, a / 'early' / 'alias', a / 'late' / 'alias'):
        d.mkdir(parents=True)
    header = a / 'early' / 'alias' / 'sample.h' if spelled else a / 'src' / 'lib.h'
    (a / 'late' / 'alias' / 'sample.h' if spelled else header).write_text(text)
    line = compile_line(a, ['-I' + early.as_posix(), '-I' + late.as_posix()])
    assert run_direct(a, line).returncode == 0
    plain = (a / 'build' / 'x.o').read_bytes()
    assert run_cached(a, cache, line, log).returncode == 0
    header.write_text(text.replace('11', '22'))
    made = subprocess.run([GCC, '-march=armv6k', '-mfloat-abi=hard', '-g', '-O2', '-x', 'c-header', str(header), '-o',
                           str(header) + '.gch'], cwd=str(a / 'build'), capture_output=True)
    assert made.returncode == 0, made.stderr
    if spelled:
        header.unlink()
    else:
        header.write_text(text)
    assert run_direct(a, line).returncode == 0
    direct = (a / 'build' / 'x.o').read_bytes()
    assert direct != plain  # the compiler does use it
    (a / 'build' / 'x.o').unlink()
    assert run_cached(a, cache, line, log).returncode == 0
    assert (a / 'build' / 'x.o').read_bytes() == direct
    assert events(log) == ['miss', 'uncached']


@needs_gcc
def test_files_on_the_include_path_but_not_included_leave_the_key_alone(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    (a / 'src' / 'unused.h').write_text('#define UNUSED 1\n')
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    (a / 'src' / 'unused.h').write_text('#define UNUSED 2\n')  # an unrelated header, changed
    (a / 'src' / 'new.h').write_text('#define NEW 1\n')  # a file added to the include path
    assert run_cached(a, cache, compile_line(a), log).returncode == 0
    assert events(log) == ['miss', 'hit']


@needs_gcc
def test_warnings_replay_exactly_and_only_in_their_own_tree(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a', WARNING_SOURCE)
    b = make_tree(tmp_path, 'tree-bbbbbb', WARNING_SOURCE)
    direct = run_direct(a, compile_line(a))
    assert b'unused' in direct.stderr
    first = run_cached(a, cache, compile_line(a), log)
    again = run_cached(a, cache, compile_line(a), log)
    assert first.stderr == direct.stderr and again.stderr == direct.stderr
    other = run_cached(b, cache, compile_line(b), log)
    assert other.stderr == run_direct(b, compile_line(b)).stderr
    assert b'tree-a' not in other.stderr
    assert events(log) == ['miss', 'hit', 'miss']


@needs_gcc
def test_compile_error_is_passed_on_and_not_cached(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a', SOURCE + 'int broken( {\n')
    for _ in range(2):
        r = run_cached(a, cache, compile_line(a), log)
        assert r.returncode != 0 and b'error' in r.stderr
    assert events(log) == ['uncached', 'uncached']
    assert not list(cache.glob('??/*'))


@needs_gcc
def test_incbin_is_not_cached(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a', SOURCE + '__asm__(".incbin \\"data.bin\\"");\n')
    (a / 'build' / 'data.bin').write_bytes(b'1234')
    r = run_cached(a, cache, compile_line(a), log)
    assert r.returncode == 0
    assert events(log) == ['uncached']


@needs_gcc
def test_unknown_option_runs_the_real_compiler(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    r = run_cached(a, cache, compile_line(a, ['-save-temps']), log)
    assert r.returncode == 0
    assert (a / 'build' / 'x.o').exists() and (a / 'build' / 'x.i').exists()
    assert events(log) == ['uncached']


@needs_gcc
def test_opt_out_is_a_plain_pass_through(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    r = run_cached(a, cache, compile_line(a), log, env={'CTRPORT_CCACHE': '0'})
    assert r.returncode == 0 and (a / 'build' / 'x.o').exists()
    assert not log.exists()
    assert not cache.exists()


@needs_gcc
def test_without_the_map_trees_do_not_share(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_tree(tmp_path, 'tree-a')
    b = make_tree(tmp_path, 'tree-bbbbbb')

    def nomap(root):
        return [x for x in compile_line(root) if not x.startswith('-ffile-prefix-map')]
    assert run_cached(a, cache, nomap(a), log).returncode == 0
    assert run_cached(b, cache, nomap(b), log).returncode == 0
    cached = (b / 'build' / 'x.o').read_bytes()
    assert b'tree-bbbbbb' in cached
    assert run_direct(b, nomap(b)).returncode == 0
    assert (b / 'build' / 'x.o').read_bytes() == cached
    assert events(log) == ['miss', 'miss']


# ---------------------------------------------------------------------------------------------------------------------
# Launcher results: the compile cache around a launcher chain that compiles with -S (compile_cache.py --launcher)

# A launcher in the shape of utwindow_compile.py: the original pass with -S through the rest of the chain, a helper
# pass with its own define (straight to the compiler), Python work on the assembly with a data file, a receipt that
# names the worktree, a printed line, and the assembler. TOY_* variables steer it for single tests.
TOY_LAUNCHER = r'''import hashlib, json, os, re, subprocess, sys, time
from pathlib import Path
# toy launcher
args = sys.argv[1:]
at = args.index('--toy--')
delegate, command = args[:at], args[at + 1:]
run = lambda c: subprocess.run(c, stdin=subprocess.DEVNULL, timeout=14400).returncode


def pause(where):  # wait for the test to change something while the chain runs
    if os.environ.get('TOY_PAUSE') == where:
        Path('ready').touch()
        for _ in range(3000):
            if Path('resume').exists():
                return
            time.sleep(0.02)
        raise RuntimeError('the test did not resume')


if not any(a.endswith('x.c') for a in command):
    sys.exit(run(delegate + command))
sys.audit('ctrport.launcher_route')  # this compile takes the toy's route (compile_cache.ROUTE_EVENT)
out = Path(command[command.index('-o') + 1])
first, second, routed = out.with_name('first.s'), out.with_name('second.s'), out.with_name('routed.s')
original = list(command)
original[original.index('-c')] = '-S'
original[original.index('-o') + 1] = str(first)
dump_opts = []  # TOY_DUMPS
dump_files = [Path(a.split('=', 1)[1]) for a in dump_opts]
if os.environ.get('TOY_CLEAN_DUMPS'):
    for path in dump_files:
        path.unlink(missing_ok=True)
helper = [a for a in original if a not in ('-MD', '-MMD')]
for option in ('-MF', '-MT'):
    at = helper.index(option)
    del helper[at:at + 2]
helper[helper.index('-o') + 1] = str(second)
background = None
if os.environ.get('TOY_PARALLEL'):  # the helper pass on a thread beside the original, as vine_old_parent.Background
    import threading
    status = []
    background = threading.Thread(target=lambda: status.append(run(helper + ['-DHELPER'])))
    background.start()
    time.sleep(0.5)  # while its snapshot runs (TOY_SLOW_SNAPSHOT), this thread reads the route's data file
    early_suffix = Path(__file__).with_name('routes.txt').read_text().strip()
rc = run(delegate + original + dump_opts)
if rc:
    sys.exit(rc)
if os.environ.get('TOY_CLEAN_DUMPS') or os.environ.get('TOY_READ_DUMPS'):
    for path in dump_files:
        assert path.read_bytes(), path
        if os.environ.get('TOY_CLEAN_DUMPS'):
            path.unlink()
# Rewritten in place, as screenmovestamp_compile's assembly entry does: the compiler wrote it, Python reads it, then
# writes it again.
first.write_text(first.read_text() + '@ rewritten in place\n')
if background is None:
    rc = run(helper + ['-DHELPER'])
else:
    background.join()
    rc = status[0]
if rc:
    sys.exit(rc)
name = re.search(r'(?m)^(renamed_\w+):', second.read_text()).group(1)
suffix = Path(__file__).with_name('routes.txt').read_text().strip() if background is None else early_suffix
if os.environ.get('TOY_IMPORT'):  # from a module the route imports, as utwindow_compile imports promonotice_compile
    sys.path.insert(0, str(Path(__file__).parent))
    from route_values import SUFFIX as suffix
pause('read')
text, count = re.subn(r'(?m)^(\s+bl\s+)helper\b', lambda m: m[1] + name + suffix, first.read_text())
if os.environ.get('TOY_DROP_ASSEMBLY'):  # no file kept names the worktree; only the receipt's hash depends on it
    text = re.sub(r'(?m)^@ \d+ ".*" 1\n', '', text)
if os.environ.get('TOY_INCBIN'):  # a directive behind a label
    text += '\n.data\nblob: .incbin "blob.bin"\n'
if os.environ.get('TOY_BAD_INSN'):  # the assembler fails; the launcher says nothing (see the end)
    text += '\n    toy_invalid_instruction\n'
routed.write_text(text)
if os.environ.get('TOY_DELETE'):
    Path(os.environ['TOY_DELETE']).unlink(missing_ok=True)
if os.environ.get('TOY_OUTSIDE'):
    (out.resolve().parent.parent / 'elsewhere.txt').write_text('x')
if os.environ.get('TOY_EXTRA'):
    run([sys.executable, '-B', '-c', 'pass'])
# A receipt with a hash of the assembly, as utwindow_compile.py and screenmovestamp_compile.py write.
out.with_name('toy.json').write_text(json.dumps(dict(routed=str(routed.resolve()), count=count,
                                                     first_sha256=hashlib.sha256(first.read_bytes()).hexdigest())))
print('toy routed', count, flush=True)
assemble = [command[0]] + [a for a in command[1:] if a not in ('-MD', '-MMD', '-c') and not a.endswith('x.c')]
for option in ('-MF', '-MT', '-o'):
    at = assemble.index(option)
    del assemble[at:at + 2]
if os.environ.get('TOY_ASM_OPTION'):
    assemble.append(os.environ['TOY_ASM_OPTION'])
rc = run(assemble + ['-x', 'assembler', '-c', str(routed), '-o', str(out)])
if os.environ.get('TOY_DROP_ASSEMBLY'):
    for path in (first, second):
        path.unlink()
pause('end')
if os.environ.get('TOY_BAD_INSN'):
    rc = 0
sys.exit(rc)
'''
# The outer level for the toy: compile_cache.py with the toy admitted as a reviewed recipe next to the product's
# (LAUNCHER_RECIPES; TOY_ROUTE names another route script). Test only: the product's list is in compile_cache.py.
TOY_CACHE = r'''import os, sys
sys.path.insert(0, %r)
import compile_cache
compile_cache.LAUNCHER_RECIPES += (('src/x.c', os.environ.get('TOY_ROUTE', 'tools/toy_compile.py')),)
if os.environ.get('TOY_RESTORE_ORDER'):
    write = compile_cache.atomic_write
    def report(path, data):
        print('toy restore ' + os.path.basename(path), flush=True)
        return write(path, data)
    compile_cache.atomic_write = report
if os.environ.get('TOY_SLOW_SNAPSHOT'):  # the helper pass's snapshot takes long: its thread is busy meanwhile
    import time
    snapshot = compile_cache._snapshot
    def slow(trace, args, compiler, popen):
        if '-DHELPER' in list(args):
            trace.busy = True
            time.sleep(3)
            trace.busy = False
        return snapshot(trace, args, compiler, popen)
    compile_cache._snapshot = slow
sys.exit(compile_cache.main(sys.argv[1:]))
'''
TOY_SOURCE = SOURCE + '#ifdef HELPER\n#include "helper.h"\nvoid HELPER_NAME(void) {}\n#endif\n'
# An asm statement makes GCC write the source's own path (not prefix-mapped) into the assembly, as in ctr_renderer.c.
TOY_ASM_SOURCE = TOY_SOURCE + 'void spin(void) { __asm__ volatile ("nop"); }\n'
DISPATCHER = [sys.executable, '-X', 'utf8', '-I', '-S', str(HERE / 'launch_dispatch.py')]
TOY_OUTPUTS = ('x.o', 'x.o.d', 'first.s', 'second.s', 'routed.s', 'toy.json')


def make_toy_tree(base, name, source=TOY_SOURCE):
    root = make_tree(base, name, source)
    (root / 'src' / 'helper.h').write_text('#define HELPER_NAME renamed_7\n')
    (root / 'tools').mkdir()
    (root / 'tools' / 'toy_compile.py').write_text(TOY_LAUNCHER)
    (root / 'tools' / 'routes.txt').write_text('_r\n')
    (root / 'tools' / 'toy_cache.py').write_text(TOY_CACHE % str(HERE))
    return root


def toy_command(root, cache, wrapped=True, inner=True, line=None, admitted=True):
    py = [sys.executable, '-X', 'utf8', '-I']
    toy = py + [str(root / 'tools' / 'toy_compile.py')]
    inner_cache = py + ['-S', SCRIPT, '--cache-dir=' + str(cache)] if inner else []
    line = compile_line(root) if line is None else line
    if not wrapped:
        return toy + inner_cache + ['--toy--', GCC] + line
    outer = str(root / 'tools' / 'toy_cache.py') if admitted else SCRIPT
    return py + ['-S', outer, '--cache-dir=' + str(cache), '--launcher'] + toy + inner_cache + ['--toy--',
           '--launcher-compiler', GCC] + line


def run_toy(root, cache, log=None, env=None, wrapped=True, dispatched=True, source='x.c', line=None, clear=True,
            processes=False, admitted=True):
    for name in TOY_OUTPUTS + ('ready', 'resume') if clear else ('ready', 'resume'):
        (root / 'build' / name).unlink(missing_ok=True)
    e = {k: v for k, v in os.environ.items() if not k.startswith('TOY_')}
    for name in ('CTRPORT_CCACHE', 'CTRPORT_CCACHE_DIR', 'CTRPORT_CCACHE_LOG', 'CTRPORT_LAUNCH_DISPATCH',
                 'CTRPORT_LAUNCH_DISPATCH_LOG'):
        e.pop(name, None)
    if log:
        e['CTRPORT_CCACHE_LOG'] = str(log)
    e.update(env or {})
    dispatcher = DISPATCHER + (['--processes'] if processes else []) if dispatched else []
    command = [x[:-3] + source if x.endswith('/src/x.c') else x
               for x in dispatcher + toy_command(root, cache, wrapped, line=line, admitted=admitted)]
    r = subprocess.run(command, cwd=str(root / 'build'), capture_output=True, env=e, timeout=300)
    files = {n: (root / 'build' / n).read_bytes() for n in TOY_OUTPUTS if (root / 'build' / n).exists()}
    return r, files


def toy_reference(root, env=None, line=None):
    """The chain alone, no cache anywhere: what every cached run must give."""
    r, files = run_toy(root, root / 'unused-cache', wrapped=False, env=dict(env or {}, CTRPORT_CCACHE='0'), line=line)
    assert r.returncode == 0, r.stderr
    dropped = ('first.s', 'second.s') if (env or {}).get('TOY_DROP_ASSEMBLY') else ()
    if line is None:
        assert sorted(files) == sorted(n for n in TOY_OUTPUTS if n not in dropped)
    return r, files


def launcher_lines(stderr):
    return [l for l in stderr.decode().splitlines() if l.startswith('compile cache: launcher')]


def launcher_events(log):
    return [e for e in events(log) if e.startswith('launcher-')] if log.exists() else []


IPA_OPTIONS = ['-fdump-ipa-modref=sa.mr', '-fdump-ipa-pure-const=sa.pc']


def make_ipa_tree(tmp_path):
    root = make_toy_tree(tmp_path, 'tree-a')
    script = root / 'tools' / 'toy_compile.py'
    script.write_text(TOY_LAUNCHER.replace('[]  # TOY_DUMPS', repr(IPA_OPTIONS)))
    return root


@needs_gcc
@pytest.mark.parametrize('mode', ['retained', 'read-and-retained', 'consumed-and-deleted'])
def test_launcher_ipa_bundle_hit_matches_the_uncached_chain(tmp_path, mode):
    root = make_ipa_tree(tmp_path)
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    cleaned = mode == 'consumed-and-deleted'
    env = {'retained': {}, 'read-and-retained': {'TOY_READ_DUMPS': '1'},
           'consumed-and-deleted': {'TOY_CLEAN_DUMPS': '1'}}[mode]
    build = root / 'build'
    _, ref = toy_reference(root, env)
    dumps = {}
    for arm in ('cold', 'warm'):
        r, files = run_toy(root, cache, log, dict(env, TOY_RESTORE_ORDER='1') if arm == 'warm' else env)
        assert r.returncode == 0, r.stderr
        assert files == ref
        if arm == 'warm':
            order = [line[len(b'toy restore '):] for line in r.stdout.splitlines()
                     if line.startswith(b'toy restore ')]
            assert order[-1:] == [b'x.o']
            assert {b'sa.mr', b'sa.pc'} & set(order) == (set() if cleaned else {b'sa.mr', b'sa.pc'})
        for name in ('sa.mr', 'sa.pc'):
            if cleaned:
                assert not (build / name).exists()
            else:
                data = (build / name).read_bytes()
                # Pure-const includes GCC's process-local addresses. Compare against the cold cache fill.
                assert data and data == dumps.setdefault(name, data)
                (build / name).unlink()
    assert launcher_events(log) == ['launcher-miss', 'launcher-hit']
    manifests = [path for path in cache.glob('??/*') if path.read_bytes().startswith(cc.MANIFEST_MAGIC)]
    [manifest] = manifests
    [variant] = cc._read_manifest(str(manifest))
    checks = {check[1]: check[3] for check in variant['checks'] if check[0] == 'ipa'}
    assert checks == {cc.PLACEHOLDER + os.sep + os.path.join('build', name): cleaned for name in ('sa.mr', 'sa.pc')}
    if cleaned:
        packed, _, _, _ = cc._unpack_result(Path(cc.entry_path(str(cache), variant['result'])).read_bytes())
        name = cc.PLACEHOLDER + os.sep + os.path.join('build', 'sa.mr')
        (build / 'sa.mr').write_bytes(dict(packed)[name])
        r, files = run_toy(root, cache, log, env)
        assert r.returncode == 0 and files == ref, r.stderr
        assert not (build / 'sa.mr').exists()
        assert launcher_events(log)[-1] == 'launcher-miss'


@needs_gcc
@pytest.mark.parametrize('damage', ['missing', 'stale', 'stale-on-disk'])
def test_launcher_bad_ipa_dump_is_a_miss(tmp_path, damage):
    root = make_ipa_tree(tmp_path)
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    r, original = run_toy(root, cache, log)
    assert r.returncode == 0, r.stderr
    assert launcher_events(log) == ['launcher-miss']
    dump = root / 'build' / 'sa.mr'
    good = dump.read_bytes()
    if damage == 'stale-on-disk':
        dump.write_bytes(b'dump from another compile')
    else:
        manifests = [p for p in cache.glob('??/*') if p.read_bytes().startswith(cc.MANIFEST_MAGIC)]
        [variant] = cc._read_manifest(str(manifests[0]))
        result = Path(cc.entry_path(str(cache), variant['result']))
        files, out, err, stamp = cc._unpack_result(result.read_bytes())
        # Repack with a valid bundle checksum. The dump still has to match this variant.
        files = [(name, b'dump from another compile' if name.endswith('sa.mr') else data)
                 for name, data in files if damage != 'missing' or not name.endswith('sa.mr')]
        result.write_bytes(cc._pack_result(files, out, err, stamp))
    r, files = run_toy(root, cache, log)
    assert r.returncode == 0, r.stderr
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss']
    assert files == original and dump.read_bytes() == good
    assert run_toy(root, cache, log)[0].returncode == 0
    assert launcher_events(log)[-1] == 'launcher-hit'


@needs_gcc
def test_launcher_ipa_compile_key_includes_the_dump_flag_and_path(tmp_path, monkeypatch):
    root = make_ipa_tree(tmp_path)
    monkeypatch.chdir(root / 'build')
    args = [GCC] + ['-S' if a == '-c' else a for a in compile_line(root)]
    keys = {cc._cc_check(str(tmp_path / 'cache'), args + option, os.getcwd(), {})
            for option in ([], IPA_OPTIONS[:1], ['-fdump-ipa-modref=other.mr'],
                           ['-fdump-ipa-pure-const=sa.mr'])}
    assert len(keys) == 4


@pytest.mark.parametrize('data', [b'', b'old dump'], ids=['empty-dump', 'unchanged-stamp'])
def test_launcher_ipa_dump_must_be_fresh_and_nonempty(tmp_path, data):
    dump = tmp_path / 'sa.mr'
    dump.write_bytes(data)
    before = cc._dump_stamp(dump) if data else None
    with pytest.raises(cc.Unhandled, match='missing or stale IPA dump'):
        cc._fresh_dump(str(dump), before)


@pytest.mark.parametrize('name', ['test.c', 'sa.pc'], ids=['input', 'another-dump'])
def test_launcher_ipa_snapshot_rejects_aliases(tmp_path, monkeypatch, name):
    monkeypatch.chdir(tmp_path)
    (tmp_path / 'test.c').write_text('int x;\n')
    monkeypatch.setattr(cc, '_preprocess', lambda p, popen: (b'# 1 "test.c"\n', []))
    trace = cc._Trace([], [])
    argv = ['gcc', '-S', 'test.c', '-o', 'first.s', '-fdump-ipa-modref=' + name, IPA_OPTIONS[1]]
    cc._snapshot(trace, argv, 'gcc', None)
    assert trace.refused and trace.refused.startswith('IPA dump aliases another path')


def test_launcher_ipa_dump_must_be_beside_its_assembly_file():
    argv = ['gcc', '-S', 'test.c', '-o', 'first.s', '-fdump-ipa-modref=other/sa.mr']
    with pytest.raises(cc.Unhandled, match='IPA dump outside the assembly output folder'):
        cc._check_parse(argv)


@pytest.mark.parametrize('fault, dump, assembly, reason', [
    ('output', 'first.s', 'first.s', 'an IPA dump aliases another compiler output'),
    ('outside', 'other/sa.mr', 'other/first.s', 'IPA dump outside the object folder'),
    ('no-snapshot', 'sa.mr', 'first.s', 'a compiler run with nothing taken before it started'),
    ('failed-unlink', 'sa.mr', 'first.s', 'the chain deleted sa.mr'),
], ids=['output-alias', 'outside-object-folder', 'no-snapshot', 'failed-unlink'])
def test_launcher_ipa_record_rejects_unverified_dumps(tmp_path, monkeypatch, fault, dump, assembly, reason):
    monkeypatch.chdir(tmp_path)
    root = str(tmp_path)
    route = 'tools/toy_compile.py'
    trace = cc._Trace([], [])
    trace.routes.add(os.path.normcase(os.path.join(root, route.replace('/', os.sep))))
    p = cc.parse('gcc', ['-c', 'test.c', '-o', 'x.o'])
    argv = ['gcc', '-S', 'test.c', '-o', assembly, '-fdump-ipa-modref=' + dump]
    path = tmp_path / dump
    path.parent.mkdir(exist_ok=True)
    if fault in ('no-snapshot', 'failed-unlink'):
        # The audit fires before the unlink. Simulate one that fails and leaves the old dump in place.
        path.write_bytes(b'old')
        trace.deleted(str(path))
    if fault != 'no-snapshot':
        trace.ipa_before[os.path.normcase(str(path))] = cc._dump_stamp(path)
        trace.snapshots[tuple(argv)] = (b'', {})
    trace.started(argv, None, None)
    path.write_bytes(b'new dump')
    trace.opened('x.o', 'w', 0)
    (tmp_path / 'x.o').write_bytes(b'object')

    def cc_check(cache_dir, argv, cwd, cpp_cache):
        cpp_cache[tuple(argv)] = (b'', [])
        return 'fake compile key'

    monkeypatch.setattr(cc, '_cc_check', cc_check)
    with pytest.raises(cc.Unhandled, match=reason):
        cc._record(str(tmp_path / 'cache'), trace, p, 'gcc', root, os.getcwd(), route)


@needs_gcc
def test_launcher_result_hit_is_identical_to_the_uncached_chain_and_says_so(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    ref, ref_files = toy_reference(a)
    assert b'toy routed 1' in ref.stdout
    first, files = run_toy(a, cache, log)
    assert first.returncode == 0, first.stderr
    assert files == ref_files and first.stdout == ref.stdout
    assert launcher_lines(first.stderr)[0].startswith('compile cache: launcher miss for ')
    again, files = run_toy(a, cache, log)
    assert again.returncode == 0, again.stderr
    assert files == ref_files and again.stdout == ref.stdout
    assert launcher_lines(again.stderr)[0].startswith('compile cache: launcher hit for ')
    assert launcher_events(log) == ['launcher-miss', 'launcher-hit']
    assert 'launcher results: 1 hits, 1 misses, 0 not cached' in cc.summary(str(log))


@needs_gcc
def test_launcher_result_with_a_helper_pass_on_a_thread_matches_the_uncached_chain(tmp_path):
    """utwindow_compile.py and vine_old_parent.py start their helper passes on threads beside the original pass
    (vine_old_parent.Background): the trace still keeps the result, and a hit gives back what the chain makes."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    env = {'TOY_PARALLEL': '1'}
    a = make_toy_tree(tmp_path, 'tree-a')
    ref, ref_files = toy_reference(a, env)
    for expected in ('launcher-miss', 'launcher-hit'):
        r, files = run_toy(a, cache, log, env)
        assert r.returncode == 0, r.stderr
        assert files == ref_files and r.stdout == ref.stdout
        assert launcher_events(log)[-1] == expected


@needs_gcc
def test_launcher_reads_while_another_thread_takes_a_snapshot_are_checked(tmp_path):
    """A snapshot makes only its own thread busy: a file the chain's main thread reads meanwhile is still one of the
    result's checks, so changing it misses (with one busy flag for the whole trace, the read was dropped and the
    stale result came back)."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    env = {'TOY_PARALLEL': '1', 'TOY_SLOW_SNAPSHOT': '1'}
    a = make_toy_tree(tmp_path, 'tree-a')
    assert run_toy(a, cache, log, env)[0].returncode == 0
    (a / 'tools' / 'routes.txt').write_text('_s\n')
    _, ref_files = toy_reference(a, env)
    r, files = run_toy(a, cache, log, env)
    assert r.returncode == 0, r.stderr
    assert files == ref_files
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss']


@needs_gcc
@pytest.mark.parametrize('source, env', [(TOY_SOURCE, {}), (TOY_ASM_SOURCE, {'TOY_DROP_ASSEMBLY': '1'})],
                         ids=['paths-in-side-files', 'path-only-in-a-hash'])
def test_launcher_result_is_given_back_only_in_the_worktree_that_made_it(tmp_path, source, env):
    """What a chain makes can depend on the worktree's path in ways no substitution undoes: GCC's assembly names the
    source's own path at each asm statement (not prefix-mapped), and a receipt keeps a hash of the assembly. So another
    worktree runs the chain itself; the first still hits."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a, b = (make_toy_tree(tmp_path, name, source) for name in ('tree-a', 'tree-bbbbbb'))
    _, ref_a = toy_reference(a, env)
    _, ref_b = toy_reference(b, env)
    assert ref_a['toy.json'] != ref_b['toy.json']
    assert run_toy(a, cache, log, env)[0].returncode == 0
    r, files = run_toy(b, cache, log, env)
    assert r.returncode == 0, r.stderr
    assert files == ref_b
    r, files = run_toy(a, cache, log, env)
    assert r.returncode == 0 and files == ref_a
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss', 'launcher-hit']


@needs_gcc
@pytest.mark.parametrize('mutate', [
    lambda root: (root / 'tools' / 'toy_compile.py').write_text(TOY_LAUNCHER.replace('# toy launcher', '# toy launcheR')),
    lambda root: (root / 'tools' / 'routes.txt').write_text('_s\n'),
    lambda root: (root / 'src' / 'x.c').write_text(TOY_SOURCE.replace('return __FILE__', 'return  __FILE__')),
    lambda root: (root / 'src' / 'helper.h').write_text('#define HELPER_NAME renamed_8\n'),
], ids=['launcher-byte', 'launcher-data', 'source-byte', 'helper-only-header'])
def test_launcher_result_misses_when_anything_it_read_changes(tmp_path, mutate):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    assert run_toy(a, cache, log)[0].returncode == 0
    mutate(a)
    _, ref_files = toy_reference(a)
    r, files = run_toy(a, cache, log)
    assert r.returncode == 0, r.stderr
    assert files == ref_files
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss']
    assert run_toy(a, cache, log)[1] == ref_files
    assert launcher_events(log)[-1] == 'launcher-hit'


@needs_gcc
@pytest.mark.parametrize('path, before, after', [
    ('tools/routes.txt', '_r\n', '_s\n'),
    ('src/x.c', TOY_SOURCE, TOY_SOURCE.replace('return __FILE__', 'return  __FILE__')),
], ids=['launcher-data', 'source'])
def test_launcher_results_one_byte_apart_are_each_served_only_for_their_own_content(tmp_path, path, before, after):
    """Both contents get a stored variant under the same entry; going back and forth, each run gets its own content's
    result, never the other's."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    assert len(after.encode()) == len(before.encode()) + (0 if path.endswith('.txt') else 1)
    refs = {}
    for content in (before, after):
        (a / path).write_text(content)
        refs[content] = toy_reference(a)[1]
    assert refs[before] != refs[after]
    for content in (before, after, before, after):
        (a / path).write_text(content)
        r, files = run_toy(a, cache, log)
        assert r.returncode == 0, r.stderr
        assert files == refs[content]
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss', 'launcher-hit', 'launcher-hit']
    results = [line.split('\t')[1] for line in log.read_text().splitlines() if line.startswith('launcher-')]
    assert results[0] != results[1] and results[2:] == results[:2]


@needs_gcc
@pytest.mark.parametrize('env, made, reason', [
    ({'TOY_EXTRA': '1'}, None, 'the chain ran python'),
    ({'TOY_OUTSIDE': '1'}, None, 'the chain wrote elsewhere.txt outside'),
    ({'TOY_INCBIN': '1'}, 'build/blob.bin', 'an assembler run that reads more files'),
    ({'TOY_ASM_OPTION': '-Wa,-I.'}, None, 'an assembler run with the option -Wa,-I.'),
    ({'TOY_DELETE': 'stale.json'}, 'build/stale.json', 'the chain deleted stale.json'),
    ({'TOY_DELETE': '../stale.json'}, 'stale.json', 'the chain deleted stale.json'),
], ids=['python-process', 'write-outside', 'incbin-behind-a-label', 'assembler-option', 'delete-in-folder',
        'delete-outside'])
def test_launcher_result_not_kept_when_the_trace_cannot_vouch_for_it(tmp_path, env, made, reason):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    for _ in range(2):
        if made:
            (a / made).write_text('payload')
        r, files = run_toy(a, cache, log, env=env)
        assert r.returncode == 0, r.stderr
        assert reason in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-uncached', 'launcher-uncached']


@needs_gcc
def test_launcher_delete_of_an_absent_file_requires_it_to_stay_absent(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    root = make_toy_tree(tmp_path, 'tree-a')
    env = {'TOY_DELETE': 'stale.json'}
    stale = root / 'build' / 'stale.json'
    for present in (False, True, False):
        if present:
            stale.write_text('stale')
        result, _ = run_toy(root, cache, log, env)
        assert result.returncode == 0, result.stderr
        assert not stale.exists()
    assert launcher_events(log) == ['launcher-miss', 'launcher-uncached', 'launcher-hit']


@needs_gcc
def test_launcher_result_not_kept_when_a_process_in_the_chain_failed(tmp_path):
    """The launcher ignores the assembler's failure and returns 0. Nothing is kept, so a stale object is never a
    cached result: the chain runs, and the assembler removes it."""
    cache, log, env = tmp_path / 'cache', tmp_path / 'log', {'TOY_BAD_INSN': '1'}
    a = make_toy_tree(tmp_path, 'tree-a')
    for clear in (True, False):
        (a / 'build' / 'x.o').write_bytes(b'stale object')
        r, files = run_toy(a, cache, log, env, clear=clear)
        assert r.returncode == 0 and b'toy_invalid_instruction' in r.stderr
        assert 'x.o' not in files
        assert 'a process in the chain ended with status 1' in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-uncached', 'launcher-uncached']


@needs_gcc
@pytest.mark.parametrize('where, path, content, staged', [
    ('end', 'src/x.c', TOY_SOURCE.replace('sizeof(GREETING)', 'sizeof(GREETING) + 17'), False),
    ('read', 'tools/routes.txt', '_s\n', False),
    ('end', 'src/x.c', TOY_SOURCE.replace('sizeof(GREETING)', 'sizeof(GREETING) + 17'), True),
], ids=['source-after-its-compile', 'data-after-its-read', 'source-replaced-by-an-older-file'])
def test_launcher_result_not_kept_when_an_input_changes_while_the_chain_runs(tmp_path, where, path, content, staged):
    """An edit while the chain runs: the chain made its files from the old content, so they can't be kept under the
    new content's checks. The next build, with nothing changing, keeps the new content's result. A file written before
    the chain started and renamed over the source while it runs keeps its own (older) write time."""
    from concurrent.futures import ThreadPoolExecutor
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    ready, resume = a / 'build' / 'ready', a / 'build' / 'resume'
    staging = a / 'staged.tmp'
    if staged:
        staging.write_text(content)
        time.sleep(0.2)
    with ThreadPoolExecutor() as pool:
        running = pool.submit(run_toy, a, cache, log, {'TOY_PAUSE': where})
        until = time.monotonic() + 120
        while not ready.exists() and time.monotonic() < until and not running.done():
            time.sleep(0.02)
        assert ready.exists()
        if staged:
            stamp = staging.stat().st_mtime_ns
            os.replace(staging, a / path)
            assert (a / path).stat().st_mtime_ns == stamp
        else:
            (a / path).write_text(content)
        resume.touch()
        r, _ = running.result()
    assert r.returncode == 0, r.stderr
    assert 'changed while the chain ran' in launcher_lines(r.stderr)[0]
    _, ref_files = toy_reference(a)
    r, files = run_toy(a, cache, log)
    assert r.returncode == 0 and files == ref_files
    assert run_toy(a, cache, log)[1] == ref_files
    assert launcher_events(log) == ['launcher-uncached', 'launcher-miss', 'launcher-hit']


@needs_gcc
def test_launcher_result_not_given_back_or_kept_where_gcc_could_use_a_precompiled_header(tmp_path):
    """gcc -S picks lib.h.gch over lib.h when it is valid; gcc -E (the checks) reads lib.h. The .gch here has another
    value than the text header, which stays as it was."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a', TOY_SOURCE.replace('int f(int a)', 'int value = TOY_VALUE;\nint f(int a)'))
    header = a / 'src' / 'lib.h'
    text = '#define TOY_VALUE 11\n' + HEADER
    header.write_text(text)
    _, plain = toy_reference(a)
    assert run_toy(a, cache, log)[0].returncode == 0
    header.write_text(text.replace('11', '22'))
    made = subprocess.run([GCC, '-march=armv6k', '-mfloat-abi=hard', '-g', '-O2', '-x', 'c-header', str(header), '-o',
                           str(header) + '.gch'], cwd=str(a / 'build'), capture_output=True)
    assert made.returncode == 0, made.stderr
    header.write_text(text)
    _, ref_files = toy_reference(a)
    assert ref_files['x.o'] != plain['x.o']  # the compiler does use it
    for _ in range(2):
        r, files = run_toy(a, cache, log)
        assert r.returncode == 0 and files == ref_files
        assert 'precompiled header' in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-miss', 'launcher-uncached', 'launcher-uncached']


@needs_gcc
def test_launcher_result_not_given_back_where_a_header_spelling_reaches_a_precompiled_header(tmp_path):
    """#include <../alias/sample.h> with an earlier and a later search root (CPATH, C_INCLUDE_PATH): gcc -E reads the
    text header through the later root, gcc -S a .gch the same spelling reaches from the earlier one, outside both
    roots."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    source = TOY_SOURCE.replace('#include "lib.h"', '#include <../alias/sample.h>')
    a = make_toy_tree(tmp_path, 'tree-a', source.replace('int f(int a)', 'int value = TOY_VALUE;\nint f(int a)'))
    early, late = a / 'early' / 'include', a / 'late' / 'include'
    for d in (early, late, a / 'late' / 'alias', a / 'early' / 'alias'):
        d.mkdir(parents=True)
    text = '#define TOY_VALUE 11\n' + HEADER
    (a / 'late' / 'alias' / 'sample.h').write_text(text)
    env = {'CPATH': str(early), 'C_INCLUDE_PATH': str(late)}
    _, plain = toy_reference(a, env)
    assert run_toy(a, cache, log, env)[0].returncode == 0
    header = a / 'early' / 'alias' / 'sample.h'
    header.write_text(text.replace('11', '22'))
    made = subprocess.run([GCC, '-march=armv6k', '-mfloat-abi=hard', '-g', '-O2', '-x', 'c-header', str(header), '-o',
                           str(header) + '.gch'], cwd=str(a / 'build'), capture_output=True)
    assert made.returncode == 0, made.stderr
    header.unlink()
    _, ref_files = toy_reference(a, env)
    assert ref_files['x.o'] != plain['x.o']  # the compiler does use it
    for _ in range(2):
        r, files = run_toy(a, cache, log, env)
        assert r.returncode == 0 and files == ref_files
        assert 'precompiled header' in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-miss', 'launcher-uncached', 'launcher-uncached']


@needs_gcc
def test_launcher_result_not_kept_with_any_precompiled_header_under_a_searched_directory(tmp_path):
    """Any .gch anywhere under a directory the compile searches keeps nothing, whatever its name."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    _, ref_files = toy_reference(a)
    (a / 'src' / 'deeper').mkdir()
    (a / 'src' / 'deeper' / 'other.h.gch').write_bytes(b'not one GCC would read')
    for _ in range(2):
        r, files = run_toy(a, cache, log)
        assert r.returncode == 0 and files == ref_files
        assert 'precompiled header' in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-uncached', 'launcher-uncached']


@needs_gcc
def test_launcher_result_follows_the_bytecode_cpython_runs(tmp_path):
    """A module the route imports has timestamp bytecode its source no longer matches, with the same size and write
    time, so CPython runs the bytecode. Every launcher run gives what an uncached build gives in the
    same state. With that bytecode nothing is kept or given back; without it the source's result is kept and given
    back; after a plain edit (a new write time) CPython rejects the bytecode, and the source's result is kept again."""
    import py_compile
    cache, log, env = tmp_path / 'cache', tmp_path / 'log', {'TOY_IMPORT': '1'}
    a = make_toy_tree(tmp_path, 'tree-a')
    module = a / 'tools' / 'route_values.py'
    module.write_text("SUFFIX = '_r'\n")
    stamp = module.stat()
    # Where the toy chain's Python (isolated, so no bytecode prefix) looks: beside the source, not under this test
    # process's own sys.pycache_prefix (the public push gate runs pytest with -X pycache_prefix).
    pyc = Path(py_compile.compile(str(module), cfile=str(module.parent / '__pycache__' / (
        'route_values.%s.pyc' % sys.implementation.cache_tag)), doraise=True,
        invalidation_mode=py_compile.PycInvalidationMode.TIMESTAMP))
    stale = pyc.read_bytes()
    module.write_text("SUFFIX = '_s'\n")
    os.utime(module, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
    _, ref_stale = toy_reference(a, env)
    assert b'renamed_7_r' in ref_stale['x.o'] and pyc.read_bytes() == stale
    r, files = run_toy(a, cache, log, env)
    assert r.returncode == 0 and files == ref_stale
    assert 'does not compile to' in launcher_lines(r.stderr)[0]
    pyc.unlink()
    _, ref_files = toy_reference(a, env)
    assert b'renamed_7_s' in ref_files['x.o']
    for _ in range(2):
        r, files = run_toy(a, cache, log, env)
        assert r.returncode == 0 and files == ref_files
    pyc.write_bytes(stale)  # back again: an uncached build runs it
    r, files = run_toy(a, cache, log, env)
    assert r.returncode == 0 and files == ref_stale
    module.write_text("SUFFIX = '_t'\n")
    os.utime(module, ns=(stamp.st_atime_ns, stamp.st_mtime_ns + 10 ** 10))
    _, ref_edit = toy_reference(a, env)
    assert b'renamed_7_t' in ref_edit['x.o']
    for _ in range(2):
        r, files = run_toy(a, cache, log, env)
        assert r.returncode == 0 and files == ref_edit
    assert launcher_events(log) == ['launcher-uncached', 'launcher-miss', 'launcher-hit', 'launcher-uncached',
                                    'launcher-miss', 'launcher-hit']


@needs_gcc
@pytest.mark.parametrize('change', [
    lambda line: [{'x.o.d': 'changed.d', 'CMakeFiles/x.o': 'new-target.o'}.get(a, a) for a in line],
    lambda line: ['-MMD' if a == '-MD' else a for a in line],
], ids=['MF-and-MT', 'MD-to-MMD'])
def test_launcher_result_keys_the_dependency_file_options(tmp_path, change):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    assert run_toy(a, cache, log)[0].returncode == 0
    line = change(compile_line(a))
    depfile = a / 'build' / line[line.index('-MF') + 1]
    _, ref_files = toy_reference(a, line=line)
    want = depfile.read_bytes()
    depfile.unlink()
    r, files = run_toy(a, cache, log, line=line)
    assert r.returncode == 0, r.stderr
    assert depfile.read_bytes() == want and files['x.o'] == ref_files['x.o']
    assert launcher_events(log) == ['launcher-miss', 'launcher-miss']


@needs_gcc
def test_launcher_result_looked_up_only_where_the_dispatcher_runs_the_chain_in_this_process(tmp_path):
    """CTRPORT_LAUNCH_DISPATCH=0 and launch_dispatch.py --processes run every level as a real process. The trace can't
    see such a chain, so a result is neither looked up nor kept there."""
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    _, ref_files = toy_reference(a)
    assert run_toy(a, cache, log)[0].returncode == 0
    for kwargs in (dict(env={'CTRPORT_LAUNCH_DISPATCH': '0'}), dict(processes=True)):
        r, files = run_toy(a, cache, log, **kwargs)
        assert r.returncode == 0 and files == ref_files and launcher_lines(r.stderr) == []
    assert launcher_events(log) == ['launcher-miss']


def test_launcher_recipes_are_the_reviewed_renderer_route():
    assert cc.LAUNCHER_RECIPES == (('platform/3ds/source/ctr_renderer.c', 'tools/analysis/utwindow_compile.py'),)
    for source, route in cc.LAUNCHER_RECIPES:
        assert (REPO / source).is_file() and (REPO / route).is_file()


@needs_gcc
def test_launcher_result_only_for_a_reviewed_recipe(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    _, ref_files = toy_reference(a)
    for _ in range(2):
        r, files = run_toy(a, cache, log, admitted=False)  # compile_cache.py's own list: the toy isn't on it
        assert r.returncode == 0 and files == ref_files and launcher_lines(r.stderr) == []
    assert launcher_events(log) == []
    r, files = run_toy(a, cache, log, env={'TOY_ROUTE': 'tools/other.py'})  # on the list, but the chain never runs it
    assert r.returncode == 0 and files == ref_files
    assert 'the chain did not run tools/other.py' in launcher_lines(r.stderr)[0]
    r, files = run_toy(a, cache, log, env={'TOY_ROUTE': 'tools/routes.txt'})  # read by the chain, but never run
    assert r.returncode == 0 and files == ref_files
    assert 'the chain did not run tools/routes.txt' in launcher_lines(r.stderr)[0]
    assert launcher_events(log) == ['launcher-uncached', 'launcher-uncached']


MERGER = r'''import sys, time
sys.path.insert(0, %r)
import compile_cache as cc
path, name, start = sys.argv[1], sys.argv[2], float(sys.argv[3])
while time.time() < start:
    pass
for _ in range(25):
    cc._merge_variant(path, {'checks': [], 'result': name, 'root': None})
'''


def test_variants_stored_at_once_are_all_kept(tmp_path):
    """MAX_VARIANTS builds store their own variant under one entry at the same time, again and again: the entry ends
    with every one of them."""
    script = tmp_path / 'merge.py'
    script.write_text(MERGER % str(HERE))
    manifest = tmp_path / 'ab' / 'cdef'
    start = time.time() + 3
    procs = [subprocess.Popen([sys.executable, '-I', '-S', str(script), str(manifest), 'v%d' % n, str(start)])
             for n in range(cc.MAX_VARIANTS)]
    assert [p.wait(timeout=300) for p in procs] == [0] * cc.MAX_VARIANTS
    assert sorted(v['result'] for v in cc._read_manifest(str(manifest))) == ['v%d' % n for n in range(cc.MAX_VARIANTS)]


def test_variant_not_stored_without_the_entry_lock(tmp_path, monkeypatch):
    manifest = str(tmp_path / 'ab' / 'cdef')
    cc._merge_variant(manifest, {'checks': [], 'result': 'v0', 'root': None})
    monkeypatch.setattr(cc, '_lock', lambda fd: False)  # another build held it past the last try
    with pytest.raises(OSError):
        cc._merge_variant(manifest, {'checks': [], 'result': 'v1', 'root': None})
    assert [v['result'] for v in cc._read_manifest(manifest)] == ['v0']


def test_trim_leaves_the_entry_locks(tmp_path):
    folder = tmp_path / 'ab'
    folder.mkdir()
    for n in range(4):
        (folder / ('e%d' % n)).write_bytes(b'x' * 1000)
    lock = folder / 'cdef.lock'
    lock.write_bytes(b'')
    os.utime(lock, (1, 1))  # the oldest file there
    cc.trim(str(tmp_path), 100)
    assert lock.exists() and not any((folder / ('e%d' % n)).exists() for n in range(4))


@needs_gcc
def test_launcher_chain_as_processes_or_without_s_keeps_nothing_and_says_nothing(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    _, ref_files = toy_reference(a)
    r, files = run_toy(a, cache, log, dispatched=False)  # every level a real process: nothing to trace
    assert r.returncode == 0 and files == ref_files and launcher_lines(r.stderr) == []
    (a / 'src' / 'y.c').write_text('int y;\n')
    r, _ = run_toy(a, cache, log, source='y.c')  # the launcher passes it through: the inner cache's own compile
    assert r.returncode == 0 and launcher_lines(r.stderr) == []
    assert launcher_events(log) == [] and events(log) == ['uncached', 'miss']  # the -S pass, then y.c
    assert all(cc.unpack_entry(p.read_bytes()) for p in cache.glob('??/*'))


@needs_gcc
def test_launcher_opt_out_is_a_plain_pass_through(tmp_path):
    cache, log = tmp_path / 'cache', tmp_path / 'log'
    a = make_toy_tree(tmp_path, 'tree-a')
    _, ref_files = toy_reference(a)
    r, files = run_toy(a, cache, log, env={'CTRPORT_CCACHE': '0'})
    assert r.returncode == 0 and files == ref_files
    assert not log.exists() and not cache.exists()


CMAKE = shutil.which('cmake') or 'C:/devkitPro/msys2/mingw64/bin/cmake.exe'
LAUNCHER_STUBS = '''function(get_target_property out target property)
    set(${out} "delegate.py;--inner" PARENT_SCOPE)
endfunction()
function(set_property)
    message(STATUS "set_property ${ARGN}")
endfunction()
set(CTRPORT_LAUNCH_DISPATCH ON)
set(CTRPORT_COMPILE_CACHE_LAUNCHER "python;compile_cache.py")
'''


@pytest.mark.skipif(not os.path.isfile(CMAKE), reason='no cmake')
@pytest.mark.parametrize('url, wrapped', [
    ('', True),
    ('https://github.com/ethancawse/undertale-3ds/tree/' + '0' * 40, False),
], ids=['development', 'release-url'])
def test_outer_launcher_only_in_builds_without_a_release_url(tmp_path, url, wrapped):
    """platform/3ds/CMakeLists.txt's own block, run by cmake -P: a build with CTRPORT_RELEASE_SOURCE_URL (public and
    publish builds) gets no launcher level."""
    text = (REPO / 'platform' / '3ds' / 'CMakeLists.txt').read_text(encoding='utf-8')
    block = text[text.index('# Outermost launcher'):text.index('# Last: the launcher dispatcher')]
    script = tmp_path / 'launcher.cmake'
    script.write_bytes((LAUNCHER_STUBS + 'set(CTRPORT_RELEASE_SOURCE_URL "%s")\n' % url + block).encode('utf-8'))
    r = subprocess.run([CMAKE, '-P', str(script)], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=60)
    assert r.returncode == 0, r.stderr
    assert ('compile_cache.py;--launcher;delegate.py;--inner;--launcher-compiler' in r.stdout) == wrapped, r.stdout
