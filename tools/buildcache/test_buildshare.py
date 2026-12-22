"""Controlled interleavings for build.sh's CMake tree and its shared data-version cache."""

from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
from threading import Event
import time

import pytest


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from shard_limit import hang_limit  # noqa: E402
BUILD_SH = ROOT / 'platform/3ds/build.sh'
BASH = 'C:/Program Files/Git/bin/bash.exe' if os.name == 'nt' else shutil.which('bash')
DEVKIT_BASH = Path('C:/devkitPro/msys2/usr/bin/bash.exe')
URL = 'https://example.invalid/tree/' + '1' * 40
WORDS = ['undertale', 'o3ds', 'drawpath', 'lever1', 'play', 'roomplan=off', 'adpcmpack=off']
SUFFIX = 'build="$build-release"'

# Substitute only the expensive external tools. build.sh still parses the real words, decides the directories and
# cache guard, runs the real configure command line, and selects the build directory used by both package commands.
STUBS = r'''
release_windows_profile_env() { :; }
release_find_python() { python=(derive); }
release_python_executable() { echo unused; }

derive() {
    # Check the real native PID rather than stubbing the stale-lock decision.
    if [ "$1" = -X ] && [ "$2" = utf8 ] && [ "$3" = -I ] && [ "$4" = -c ]; then
        "$LOCK_PYTHON" "$@"
        return
    fi
    local generator=0 prompt=0
    while [ $# -gt 0 ]; do
        case "$1" in
            */build_slots.py)
                printf '%s %s\n' "$3" "$4" >> "$repo/$ARM.slot"
                printf '%s\n' "$1" "$2" >> "$repo/$ARM.helper"
                if [ "$3" = acquire ]; then echo 8; fi
                return ;;
            */data_versions.py) echo 100; return ;;
            */gog_smart.py) echo OFF; return ;;
            */prepare.py) generator=1 ;;
            */btnprompt_build.py) prompt=1 ;;
            --out|--compose-out)
                local out=$2
                if [ "$generator" = 1 ]; then out=$out/aot_play.c; fi
                if [ "$prompt" = 1 ]; then out=$out/btnprompt_guards.inc; fi
                mkdir -p "$(dirname "$out")"
                printf '%s\n' "$ARM" > "$out"
                shift ;;
        esac
        shift
    done
}

cmake() {
    local tree= url= pack= lengths= aot= runs=
    if [ "$1" = -S ]; then
        while [ $# -gt 0 ]; do
            case "$1" in
                -B) tree=$2; shift ;;
                -DCTRPORT_RELEASE_SOURCE_URL=*) url=${1#*=} ;;
                -DCTRPORT_M0B_PACK_FILE=*) pack=${1#*=} ;;
                -DCTRPORT_AUDHANDLE_LENGTHS_FILE=*) lengths=${1#*=} ;;
                -DCTRPORT_AOT_DIR=*) aot=${1#*=} ;;
                -DCTRPORT_PIXGRID_RUNS=*) runs=${1#*=} ;;
            esac
            shift
        done
        # Both fresh processes get here after the cache guard, before either configures.
        printf '%s\n' "$tree" > "$repo/$ARM.ready"
        # CMakeLists.txt reads every private UNDERTALE input from CTRPORT_PIXGRID_RUNS's directory.
        cat "$(dirname "$runs")/borderrun_objects.inc" > "$repo/$ARM.borderrun" 2>/dev/null || echo missing > "$repo/$ARM.borderrun"
        read -r gate || return 12
        if [ "$gate" = abandon ]; then
            trap - EXIT
            exit 91
        fi
        [ "$gate" = configure ] || return 12
        mkdir -p "$tree/romfs/layout"
        printf 'CTRPORT_RELEASE_SOURCE_URL:STRING=%s\n' "$url" > "$tree/CMakeCache.txt"
        cp -f "$pack" "$tree/romfs/layout/undertale.cpk"
        cp -f "$lengths" "$tree/romfs/audio-lengths.asl"
        cp -f "$aot/aot_play.c" "$tree/play-table.txt"
        printf '%s\n' undertale-3ds-o3ds > "$tree/package-stem.txt"
        touch "$repo/$ARM.configured"
        read -r gate && [ "$gate" = package ] || return 13
    elif [ "$1" = --build ]; then
        # pkgwalk: one Make walk (-j N --target ctrport_packages) builds the ELF, 3DSX and CIA.
        printf '%s\n' "$3 $4" > "$repo/$ARM.jobs"
        [ "${5:-} ${6:-}" = '--target ctrport_packages' ] || return 14
        cat "$2/CMakeCache.txt" "$2/romfs/layout/undertale.cpk" "$2/romfs/audio-lengths.asl" \
            "$2/play-table.txt" > "$repo/$ARM.package"
    elif [ "$1" = -E ]; then
        touch "$3"
    fi
}
'''

# Every wait below ends on its event: the file appears, or the process exits (its log is then the failure). Under a
# full host suite a Git Bash build.sh took past 30 s to reach its configure, so the only bound is the suite's hang
# bound.
HANG = hang_limit()


def wait_for(path, process, log, *, line=False):
    """Wait until path exists; with line=True until it holds one whole line, which is returned. The stub's redirect
    creates the file before its write lands, and on Windows a read can meet the writer's open handle
    (PermissionError), so an empty, partial or refused read is retried, not trusted."""
    deadline = time.monotonic() + HANG
    while True:
        if path.is_file():
            if not line:
                return None
            try:
                text = path.read_text()
            except (PermissionError, FileNotFoundError):
                text = ''
            if text.endswith('\n'):
                return text
        assert process.poll() is None, log.read_text(errors='replace')
        assert time.monotonic() < deadline, f'Missing {path.name}\n{log.read_text(errors="replace")}'
        time.sleep(0.02)


def send(process, token):
    process.stdin.write((token + '\n').encode())
    process.stdin.flush()


def interleave(repo, build_sh, *, publish=False, check_lease=False, reclaim_dead=False,
               local_admission=False, local_root=None):
    platform = repo / 'platform/3ds'
    platform.mkdir(parents=True, exist_ok=True)
    script = platform / 'build.sh'
    script.write_bytes(build_sh.encode())
    (platform / 'python.sh').write_bytes(STUBS.encode())
    compose = repo / 'engine/src/compose/compose.c'
    compose.parent.mkdir(parents=True)
    compose.touch()
    env = {k: v for k, v in os.environ.items()
           if not k.startswith('CTRPORT_') and k not in ('BASH_ENV', 'CTRBUILD_LOCAL_ROOT')}
    env.update(CTRPORT_CCACHE='0', DEVKITPRO='fixture', LOCK_PYTHON=sys.executable)
    shell = [str(DEVKIT_BASH), '--login'] if local_admission else [BASH, '--noprofile', '--norc']
    if local_admission:
        env['CTRBUILD_LOCAL_ROOT'] = (local_root or repo).as_posix()
    executable = '/usr/bin/bash' if local_admission else 'bash'
    args = [*shell, '-c', f'exec {executable} ' + shlex.quote(script.as_posix()) + ' "$@"', 'fixture']

    def launch(arm, words, log):
        with log.open('wb') as stream:
            return subprocess.Popen([*args, *words], env=dict(env, ARM=arm, CTRPORT_RELEASE_SOURCE_URL=
                                    URL if arm == 'release' else ''), stdin=subprocess.PIPE, stdout=stream,
                                    stderr=subprocess.STDOUT)

    procs = {}
    # Play builds place the centred shop from a game folder's data.win (build_shopcentre.py, stubbed).
    game = repo / 'game'
    game.mkdir(exist_ok=True)
    (game / 'data.win').touch()
    try:
        for arm in ('release', 'lab'):
            log = repo / f'{arm}.log'
            words = [*WORDS, 'data=' + game.as_posix()]
            # Publish requires room plans and an explicit game folder holding a data.win.
            if publish and arm == 'release':
                words = [w for w in WORDS[:-1] if w != 'roomplan=off'] + ['publish', 'data=' + game.as_posix()]
            proc = launch(arm, words, log)
            procs[arm] = proc
            wait_for(repo / f'{arm}.ready', proc, log, line=True)
            if arm == 'release' and reclaim_dead:
                # Simulate a kill that skips the build's EXIT trap, after it really acquired the tree.
                send(proc, 'abandon')
                assert proc.wait(timeout=HANG) == 91, log.read_text(errors='replace')
                proc.stdin.close()
                (repo / 'release.ready').unlink()
                proc = procs[arm] = launch(arm, words, log)
                wait_for(repo / 'release.ready', proc, log, line=True)
                assert 'from dead owner PID' in log.read_text(errors='replace')
            if local_admission:
                assert (repo / f'{arm}.slot').read_text().startswith('acquire ')
            if arm == 'release' and check_lease:
                duplicate = subprocess.run([*args, *words], env=dict(env, ARM='duplicate',
                                           CTRPORT_RELEASE_SOURCE_URL=URL), stdin=subprocess.DEVNULL,
                                           capture_output=True, text=True, timeout=HANG)
                assert duplicate.returncode == 2 and 'cannot acquire' in duplicate.stderr
                assert 'is live or cannot be checked' in duplicate.stderr
                assert not (repo / 'duplicate.ready').exists()
        for arm in ('release', 'lab'):
            send(procs[arm], 'configure')
            wait_for(repo / f'{arm}.configured', procs[arm], repo / f'{arm}.log')
        for arm, proc in procs.items():
            send(proc, 'package')
            assert proc.wait(timeout=HANG) == 0, (repo / f'{arm}.log').read_text(errors='replace')
        return {arm: (repo / f'{arm}.package').read_text().splitlines() for arm in procs}
    finally:
        for proc in procs.values():
            proc.stdin.close()
            if proc.poll() is None:
                proc.kill()
                proc.wait(timeout=10)


@pytest.mark.skipif(not BASH or not Path(BASH).is_file(), reason='requires Bash')
@pytest.mark.parametrize('publish', [False, True])
def test_cold_configures_keep_their_cache_and_package(tmp_path, publish):
    packages = interleave(tmp_path, BUILD_SH.read_text(), publish=publish, check_lease=True)
    assert packages == {'release': [f'CTRPORT_RELEASE_SOURCE_URL:STRING={URL}', *(['release'] * 3)],
                        'lab': ['CTRPORT_RELEASE_SOURCE_URL:STRING=', *(['lab'] * 3)]}
    release_tree = (tmp_path / 'release.ready').read_text().strip()
    assert release_tree.endswith('-publish' if publish else '-release')
    assert not list((tmp_path / 'build').glob('*/.building'))


@pytest.mark.skipif(not BASH or not Path(BASH).is_file(), reason='requires Bash')
def test_dead_build_owner_is_reclaimed(tmp_path):
    packages = interleave(tmp_path, BUILD_SH.read_text(), check_lease=True, reclaim_dead=True)
    assert packages['release'][0] == f'CTRPORT_RELEASE_SOURCE_URL:STRING={URL}'
    assert not list((tmp_path / 'build').glob('*/.building'))


@pytest.mark.skipif(not BASH or not Path(BASH).is_file(), reason='requires Bash')
def test_interleave_catches_a_shared_cmake_tree(tmp_path):
    text = BUILD_SH.read_text()
    assert text.count(SUFFIX) == 1
    # Without the suffix the same-directory lease now refuses the second invocation. Remove that defense too
    # to replay the original failure: the second configure takes over the first invocation's cache and RomFS.
    start = text.index('build_lock=$build/.building')
    end = text.index('# Release or development build:', start)
    mutant = (text[:start] + 'mkdir -p "$build"\n' + text[end:]).replace(SUFFIX, ':')
    packages = interleave(tmp_path, mutant)
    assert packages['release'][:2] == ['CTRPORT_RELEASE_SOURCE_URL:STRING=', 'lab']


@pytest.mark.skipif(not BASH or not Path(BASH).is_file(), reason='requires Bash')
def test_border_run_list_is_written_where_configure_reads_it(tmp_path):
    """Each arm's borderrun.py output lands in its own tree's input root (the release arm's is the non-default
    -release tree), the directory CMake takes the private inputs from. A call that still writes
    $repo/build/pixgrid-undertale, where the inputs no longer live, makes every UNDERTALE
    configure stop at "Border run list missing"."""
    text = BUILD_SH.read_text()
    interleave(tmp_path, text)
    for arm in ('release', 'lab'):
        assert (tmp_path / f'{arm}.borderrun').read_text().strip() == arm
    out = '$inputs/pixgrid/borderrun_objects.inc'
    assert text.count(out) == 1
    interleave(tmp_path / 'stale', text.replace(out, '$repo/build/pixgrid-undertale/borderrun_objects.inc'))
    for arm in ('release', 'lab'):
        assert (tmp_path / f'stale/{arm}.borderrun').read_text().strip() == 'missing'


@pytest.mark.skipif(os.name != 'nt' or not DEVKIT_BASH.is_file(), reason='requires Windows devkitPro Bash')
@pytest.mark.parametrize('machine_has_helper', [True, False])
def test_devkit_bash_acquires_before_configure_and_builds_at_j8(tmp_path, machine_has_helper):
    # The tree's own helper and the local machine root's: the machine's wins when it has one (its policy is current),
    # and the one helper serves both acquire and release.
    machine = tmp_path / 'machine'
    own = tmp_path / 'tools/build_slots.py'
    own.parent.mkdir(parents=True)
    own.write_text('# this tree\n')
    settings = tmp_path / 'platform/3ds/local-build.paths'
    settings.parent.mkdir(parents=True)
    settings.write_bytes(b'tools/build_slots.py state\n')
    want = own
    if machine_has_helper:
        want = machine / 'tools/build_slots.py'
        want.parent.mkdir(parents=True)
        want.write_text('# the machine\n')
    interleave(tmp_path, BUILD_SH.read_text(), local_admission=True, local_root=machine)
    digest = hashlib.sha256(want.read_bytes()).hexdigest()
    for arm in ('release', 'lab'):
        acquired, released = (tmp_path / f'{arm}.slot').read_text().splitlines()
        pid = acquired.removeprefix('acquire ')
        assert int(pid) > 0 and released == f'release {pid}'
        assert (tmp_path / f'{arm}.jobs').read_text().strip() == '-j 8'
        helpers = (tmp_path / f'{arm}.helper').read_text().splitlines()
        assert [Path(value) for value in helpers] == [want, machine / 'state'] * 2
        log = (tmp_path / f'{arm}.log').read_text().replace('\\', '/').lower()
        assert f'local build slot helper: {want.as_posix().lower()} sha256 {digest}' in log
        assert f'slot (-j8) from {want.as_posix().lower()}' in log


@pytest.mark.skipif(os.name != 'nt' or not Path(BASH).is_file(), reason='requires Windows Bash')
def test_windows_export_logs_admission_off_without_local_ledger(tmp_path):
    interleave(tmp_path, BUILD_SH.read_text())
    reason = ('Local build admission: off (no local build ledger: a public copy, a remote build, '
              'or an export without CTRBUILD_LOCAL_ROOT) [EXPECTED]')
    for arm in ('release', 'lab'):
        assert (tmp_path / f'{arm}.log').read_text().splitlines().count(reason) == 1
        assert not (tmp_path / f'{arm}.slot').exists()


@pytest.mark.parametrize('direct_write', [False, True])
def test_interleaved_cache_writers_publish_whole_snapshots(tmp_path, monkeypatch, direct_write):
    spec = importlib.util.spec_from_file_location('data_versions', ROOT / 'tools/aot/data_versions.py')
    versions = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(versions)
    cache = tmp_path / 'data_versions.json'
    initial = {'old': [1, 2, 3]}
    cache.write_text(json.dumps(initial), encoding='utf-8')
    started = {tag: Event() for tag in ('a', 'b')}
    resume = {tag: Event() for tag in started}
    payload = {tag: {tag: [i] * 100} for i, tag in enumerate(started)}

    def pause_mid_json(data, stream, **kwargs):
        tag, = data
        stream.write('{')
        stream.flush()
        started[tag].set()
        assert resume[tag].wait(timeout=10), f'writer {tag} did not resume'
        stream.write(json.dumps(data, **kwargs)[1:])

    def write_in_place(path, data):
        with path.open('w', encoding='utf-8') as stream:
            json.dump(data, stream, indent=2)

    monkeypatch.setattr(versions.json, 'dump', pause_mid_json)
    if direct_write:
        monkeypatch.setattr(versions, 'write_cache', write_in_place)
    with ThreadPoolExecutor(max_workers=2) as pool:
        writers = {tag: pool.submit(versions.write_cache, cache, data) for tag, data in payload.items()}
        try:
            assert all(event.wait(timeout=10) for event in started.values())
            if direct_write:
                with pytest.raises(json.JSONDecodeError):
                    json.loads(cache.read_text(encoding='utf-8'))
            else:
                assert json.loads(cache.read_text(encoding='utf-8')) == initial
            for tag, writer in writers.items():
                resume[tag].set()
                writer.result(timeout=10)
                assert json.loads(cache.read_text(encoding='utf-8')) == payload[tag]
        finally:
            for event in resume.values():
                event.set()
    assert list(tmp_path.iterdir()) == [cache]


# Failures at the package walk, after the walk, and during finalization use the real build.sh EXIT trap.
PACKAGE_STUBS = STUBS + r'''
eval "stub_$(declare -f cmake)"
eval "stub_$(declare -f derive)"
derive() {
    local arg
    for arg; do
        if [[ "$arg" == */build_receipt.py ]] && [ "$FAIL_AT" = receipt ]; then
            printf 'partial receipt\n' > "$build/undertale-3ds-o3ds.3dsx.receipt.json"
            echo 'fixture: receipt write failed' >&2
            return 17
        fi
    done
    stub_derive "$@"
}
rm() {
    if [ "$FAIL_AT" = TERM ] && [[ "${3:-}" == *.3dsx ]]; then
        echo 'fixture: second cancellation during cleanup' >&2
        kill -s HUP "$$"
    fi
    command rm "$@"
}
cmake() {
    if [ "$1" = --build ]; then
        stub_cmake "$@" || return
        case "$FAIL_AT" in make|cleanup) return 2 ;; esac
        printf 'fresh\n' > "$2/undertale-3ds-o3ds.3dsx"
        printf 'fresh\n' > "$2/undertale-3ds-o3ds.cia"
        case "$FAIL_AT" in INT|TERM|HUP) kill -s "$FAIL_AT" "$$" ;; esac
        return 0
    fi
    stub_cmake "$@"
}
'''
PACKAGES = ('undertale-3ds-o3ds.3dsx', 'undertale-3ds-o3ds.cia', 'undertale-3ds-o3ds.3dsx.receipt.json',
            'undertale-3ds-o3ds.cia.receipt.json')


@pytest.mark.skipif(not BASH or not Path(BASH).is_file(), reason='requires Bash')
@pytest.mark.parametrize('fail_at, expected_rc', [
    ('success', 0), ('make', 2), ('receipt', 1), ('INT', 130), ('TERM', 143), ('HUP', 129),
    ('cleanup', 2), ('lock-release', 0),
])
def test_build_exit_preserves_status_and_invalidates_packages(tmp_path, fail_at, expected_rc):
    """A failed owner invalidates its own packages and receipts; a refused contender never does."""
    tmp_path = tmp_path / 'repo with spaces'
    platform = tmp_path / 'platform/3ds'
    platform.mkdir(parents=True)
    (platform / 'build.sh').write_bytes(BUILD_SH.read_bytes())
    (platform / 'python.sh').write_bytes(PACKAGE_STUBS.encode())
    (tmp_path / 'engine/src/compose').mkdir(parents=True)
    (tmp_path / 'engine/src/compose/compose.c').touch()
    (tmp_path / 'game').mkdir()
    (tmp_path / 'game/data.win').touch()
    env = {k: v for k, v in os.environ.items()
           if not k.startswith('CTRPORT_') and k not in ('BASH_ENV', 'CTRBUILD_LOCAL_ROOT')}
    env.update(CTRPORT_CCACHE='0', DEVKITPRO='fixture', LOCK_PYTHON=sys.executable, ARM='lab', FAIL_AT=fail_at)
    if fail_at == 'receipt':
        env['CTRPORT_BUILD_RECEIPT'] = '1'
    args = [BASH, '--noprofile', '--norc', (platform / 'build.sh').as_posix(), *WORDS,
            'data=' + (tmp_path / 'game').as_posix()]
    log = tmp_path / 'lab.log'
    with log.open('wb') as stream:
        proc = subprocess.Popen(args, env=env, stdin=subprocess.PIPE, stdout=stream, stderr=subprocess.STDOUT)
    try:
        ready = wait_for(tmp_path / 'lab.ready', proc, log, line=True)
        tree = tmp_path / 'build' / ready.strip().rsplit('/', 1)[1]  # an MSYS path
        for name in PACKAGES:
            (tree / name).write_text('earlier run\n')
        keep = [tree / 'ctrport.elf', tree / 'romfs/keep.cia', tree.with_name('another-build') / PACKAGES[0]]
        for path in keep:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('not a package from this run\n')
        if fail_at == 'success':
            duplicate = subprocess.run(args, env=dict(env, ARM='duplicate'), stdin=subprocess.DEVNULL,
                                       capture_output=True, text=True, timeout=HANG)
            assert duplicate.returncode == 2 and 'cannot acquire' in duplicate.stderr
            assert all((tree / name).read_text() == 'earlier run\n' for name in PACKAGES)
        elif fail_at == 'cleanup':
            # A real rm failure; the other output files and the lease must still be cleaned.
            (tree / 'blocked.cia').mkdir()
        elif fail_at == 'lock-release':
            # rmdir will fail after a successful package walk.
            (tree / '.building/keep').touch()
        send(proc, 'configure')
        send(proc, 'package')
        rc = proc.wait(timeout=HANG)
    finally:
        proc.stdin.close()
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=10)
    text = log.read_text(errors='replace')
    assert rc == expected_rc, text
    assert all(path.read_text() == 'not a package from this run\n' for path in keep)
    if expected_rc:
        assert [name for name in PACKAGES if (tree / name).exists()] == [], text
        if fail_at == 'cleanup':
            assert 'ERROR: exit 2, package cleanup failed in' in text
            assert (tree / 'blocked.cia').is_dir()
            assert 'no package left' not in text
        else:
            assert f'ERROR: exit {expected_rc}, no package left in' in text
        if fail_at == 'receipt':
            assert 'fixture: receipt write failed' in text
        elif fail_at == 'TERM':
            assert 'fixture: second cancellation during cleanup' in text
    else:
        for name in PACKAGES[:2]:
            assert (tree / name).read_text() == 'fresh\n'
    if fail_at == 'lock-release':
        assert (tree / '.building/keep').is_file()
        assert not list((tree / '.building').glob('owner.*'))
    else:
        assert not list((tmp_path / 'build').glob('*/.building'))
