"""A source archive gets its own stamp even inside a different Git checkout."""
import concurrent.futures
import hashlib
import io
import itertools
import json
import os
import pathlib
import shutil
import stat
import subprocess
import sys
import tarfile
import tempfile
import time
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
CMAKE = shutil.which('cmake')
GIT = shutil.which('git')


def remove_tree(path):
    """shutil.rmtree that also removes Git's read-only pack files (Windows)."""
    def writable(function, name, _):
        os.chmod(name, stat.S_IWRITE)
        function(name)
    if os.path.exists(path):
        shutil.rmtree(path, onexc=writable)


def colliding_commits(git, tree, parent=None):
    """Write two commits of tree (on parent) whose IDs share their first 9 hex digits; their IDs. A birthday search
    over commit messages: about 2^18 hashes, well under a second."""
    seen = {}
    for n in itertools.count():
        body = (f"tree {tree}\n" + (f"parent {parent}\n" if parent else "") +
                f"author F <f@example.invalid> 1700000000 +0000\ncommitter F <f@example.invalid> 1700000000 +0000\n"
                f"\nfixture {n}\n").encode()
        oid = hashlib.sha1(b"commit %d\0" % len(body) + body).hexdigest()
        if oid[:9] in seen:
            first = seen[oid[:9]]
            break
        seen[oid[:9]] = body
    ids = [git("hash-object", "-t", "commit", "-w", "--stdin", inp=b) for b in (first, body)]
    assert ids[1] == oid and ids[0][:9] == oid[:9] and ids[0] != oid
    return ids


def commit_and_tag_sharing_a_prefix(git, tree, parent, target):
    """Write a commit of tree (on parent) and an annotated tag object of target whose IDs share their first 9 hex
    digits; (commit, tag). The same birthday search across the two object types."""
    seen = {}
    for n in itertools.count():
        for kind in ("commit", "tag"):
            if kind == "commit":
                body = (f"tree {tree}\nparent {parent}\nauthor F <f@example.invalid> 1700000000 +0000\n"
                        f"committer F <f@example.invalid> 1700000000 +0000\n\nfixture {n}\n").encode()
            else:
                body = (f"object {target}\ntype commit\ntag candidate\ntagger F <f@example.invalid> 1700000000 "
                        f"+0000\n\ncandidate {n}\n").encode()
            oid = hashlib.sha1(b"%s %d\0" % (kind.encode(), len(body)) + body).hexdigest()
            other = seen.get(oid[:9])
            if other is not None and other[0] != kind:
                pair = {kind: body, other[0]: other[1]}
                ids = [git("hash-object", "-t", k, "-w", "--stdin", inp=pair[k]) for k in ("commit", "tag")]
                assert ids[0][:9] == ids[1][:9]
                return ids
            seen.setdefault(oid[:9], (kind, body))


# A git that answers as the real one, except for the call FAKE_GIT_CALL names.
FAKE_GIT = """import os, subprocess, sys, time
args = sys.argv[1:]
call = next(c for c in ('--show-toplevel', '--verify', '--disambiguate', 'cat-file', 'status')
            if any(a.startswith(c) for a in args))
if call == os.environ['FAKE_GIT_CALL']:
    case = os.environ['FAKE_GIT_CASE']
    if case == 'slow':
        # Never still running when CMake's limit ends: a child holds the output open past it, and this git ends now
        # (test_the_slow_git_has_ended_before_cmake_times_out says why).
        # The child's final interpreter shutdown must not keep CMake's fixture cwd locked on Windows.
        subprocess.Popen([sys.executable, '-I', '-c', 'import pathlib, sys, time; time.sleep(float(sys.argv[1])); '
                          'pathlib.Path(sys.argv[2]).touch()', os.environ['FAKE_GIT_HOLD'], os.environ['FAKE_GIT_DONE']],
                         cwd=os.path.dirname(sys.executable), stdin=subprocess.DEVNULL,
                         stdout=sys.stdout, stderr=sys.stderr)
        sys.exit(0)
    elif case == 'killed':
        os.kill(os.getpid(), 9)
    elif case == 'empty':
        sys.exit(0)
    sys.stderr.write('fatal: invented failure')
    sys.exit(128)
sys.exit(subprocess.run([os.environ['REAL_GIT'], *args]).returncode)
"""
CALLS = ('--show-toplevel', '--verify', '--disambiguate', 'cat-file', 'status')


@unittest.skipUnless(CMAKE and GIT, 'CMake and Git required')
class BuildIdTests(unittest.TestCase):
    def setUp(self):
        (ROOT / 'scratch').mkdir(exist_ok=True)
        self.temp = tempfile.TemporaryDirectory(dir=ROOT / 'scratch')
        self.addCleanup(self.temp.cleanup)
        self.root = pathlib.Path(self.temp.name)
        self.source = self.root / 'platform/3ds'
        self.source.mkdir(parents=True)
        (self.root / 'VERSION').write_text('1.2.3\n', encoding='utf-8')
        contract = self.root / 'docs/release'
        contract.mkdir(parents=True)
        shutil.copyfile(ROOT / 'docs/release/build-contract.json', contract / 'build-contract.json')
        self.output = self.root / 'build_id.h'

    def run_cmake(self, *args):
        return subprocess.run([CMAKE, '-DSOURCE_DIR=' + self.source.as_posix(),
                               '-DOUT=' + self.output.as_posix(), '-DGIT_EXECUTABLE=' + GIT,
                               *args, '-P', str(ROOT / 'platform/3ds/build_id.cmake')],
                              stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=600)

    def test_nested_archive_ignores_parent_git_id(self):
        result = self.run_cmake()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"archive-1.2.3"', self.output.read_text())

    def test_publish_rebuild_uses_the_archived_commit_and_the_regenerated_aot_tag(self):
        identity = self.root / 'rebuild.json'
        identity.write_text('{"commit":"012345678","smdh_build":"v1.0.0-beta.1"}', encoding='ascii')
        aot = self.root / 'aot'
        aot.mkdir()
        (aot / 'aot_table.c').write_text('const char aotBuildTag[] = "aot4";\n', encoding='ascii')
        (aot / 'aot_utold_loop.c').touch()
        args = ('-DREBUILD_IDENTITY=' + identity.as_posix(), '-DAOT_DIR=' + aot.as_posix())
        result = self.run_cmake(*args)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"012345678+aot4n"', self.output.read_text())
        (self.root / '.git').mkdir()
        result = self.run_cmake(*args)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('only for an extracted source archive', result.stderr)

    def test_composed_publish_rebuild_restores_the_full_commit_stamp(self):
        identity = self.root / 'rebuild.json'
        recipe = dict(commit='012345678', smdh_build='v1.0.0-beta.1',
                      census_sha='012345678' + 'a' * 31)
        identity.write_text(json.dumps(recipe), encoding='ascii')
        args = ('-DREBUILD_IDENTITY=' + identity.as_posix(), '-DM0B=ON')
        result = self.run_cmake(*args)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(f'#define CTRPORT_CENSUS_SHA "{recipe["census_sha"]}"', self.output.read_text())
        self.assertNotIn('CTRPORT_CENSUS_MANIFEST_SHA', self.output.read_text())
        recipe['census_sha'] = 'f' * 40
        identity.write_text(json.dumps(recipe), encoding='ascii')
        result = self.run_cmake(*args)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Invalid publish rebuild census stamp', result.stderr)
        (self.source / 'census_source.txt').write_text('$Format:%H$\n', encoding='ascii')
        result = self.run_cmake('-DM0B=ON')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('#define CTRPORT_CENSUS_SHA "unknown"', self.output.read_text())

    def test_a_checkout_reached_through_a_linked_folder_keeps_its_commit(self):
        # Git reports the top level with links resolved; this tree's root is compared in the same form.
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')

        def git(*args):
            result = subprocess.run([GIT, *args], cwd=self.root, env=env, stdin=subprocess.DEVNULL,
                                    capture_output=True, text=True, timeout=20)
            self.assertEqual(result.returncode, 0, result.stderr)
            return result.stdout.strip()
        git('init', '-q')
        git('-c', 'core.autocrlf=false', 'add', '.')
        git('-c', 'user.name=Fixture', '-c', 'user.email=fixture@example.invalid', '-c', 'commit.gpgsign=false',
            'commit', '-qm', 'Invented build fixture')
        commit = git('rev-parse', '--verify', 'HEAD')[:9]
        link = self.root.parent / (self.root.name + '-link')
        try:
            link.symlink_to(self.root, target_is_directory=True)
        except OSError:
            self.skipTest('Host does not allow directory symlinks')
        self.addCleanup(link.unlink)
        self.source = link / 'platform/3ds'
        result = self.run_cmake()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"%s"' % commit, self.output.read_text())

    def fixture_repo(self, env):
        """self.root as a one-commit repository; its full commit."""
        def git(*args, cwd=self.root, inp=None):
            result = subprocess.run([GIT, *args], cwd=cwd, env=env, input=inp if inp is not None else b'',
                                    capture_output=True, timeout=20)
            self.assertEqual(result.returncode, 0, result.stderr)
            return result.stdout.decode().strip()
        (self.source / 'CMakeLists.txt').write_text('# a clone checks this folder out\n', encoding='utf-8')
        git('init', '-q')
        git('-c', 'core.autocrlf=false', 'add', '.')
        git('-c', 'user.name=Fixture', '-c', 'user.email=fixture@example.invalid', '-c', 'commit.gpgsign=false',
            'commit', '-qm', 'Invented build fixture')
        return git, git('rev-parse', '--verify', 'HEAD')

    def stamp(self, tree):
        self.source = tree / 'platform/3ds'
        self.output = tree / 'build_id.h'
        result = self.run_cmake()
        self.assertEqual(result.returncode, 0, result.stderr)
        return self.output.read_bytes()

    def test_damaged_index_with_readable_head_refuses_the_build(self):
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        git, commit = self.fixture_repo(env)
        self.assertIn(b'#define CTRPORT_COMMIT_TEXT "%s"' % commit[:9].encode(), self.stamp(self.root))
        self.output.unlink()
        index = self.root / '.git/index'
        index.write_bytes(index.read_bytes()[:5])
        self.assertEqual(git('rev-parse', '--verify', 'HEAD'), commit)
        result = self.run_cmake()
        self.assertNotEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertIn('status --porcelain', ' '.join(result.stderr.split()))
        self.assertFalse(self.output.exists())

    def test_full_and_shared_clones_of_one_commit_stamp_the_same_id(self):
        # git's --short grows with the objects a clone can see: a shared clone (alternates into the source's object
        # store, which also holds unreachable objects) can need a longer prefix than a full clone of the same commit.
        # The ID is the commit cut to a fixed 9 characters, so both clones stamp the same bytes.
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        for key in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                    'GIT_ALTERNATE_OBJECT_DIRECTORIES'):
            env.pop(key, None)
        git, commit = self.fixture_repo(env)
        full, shared = self.root.parent / (self.root.name + '-full'), self.root.parent / (self.root.name + '-shared')
        for clone in (full, shared):
            self.addCleanup(remove_tree, clone)
        git('clone', '-q', '--no-local', str(self.root), str(full), cwd=self.root.parent)
        git('clone', '-q', '--shared', str(self.root), str(shared), cwd=self.root.parent)
        self.assertTrue((shared / '.git/objects/info/alternates').is_file())
        self.assertFalse((full / '.git/objects/info/alternates').exists())
        # Negative control: in the shared clone git's own short form is made longer (core.abbrev is a minimum, as
        # ambiguity is); the stamp must not follow it.
        git('config', 'core.abbrev', '16', cwd=shared)
        self.assertEqual(git('rev-parse', '--short', 'HEAD', cwd=shared), commit[:16])
        stamps = {tree.name: self.stamp(tree) for tree in (full, shared)}
        self.assertEqual(stamps[full.name], stamps[shared.name])
        self.assertIn(b'#define CTRPORT_COMMIT_TEXT "%s"' % commit[:9].encode(), stamps[full.name])

    def test_a_nine_character_id_another_commit_shares_fails_the_build(self):
        # Tools find a build's source from its 9 characters. When another commit in the clone starts with them, the
        # build fails rather than stamp an ID that names two commits.
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        for key in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                    'GIT_ALTERNATE_OBJECT_DIRECTORIES'):
            env.pop(key, None)
        git, base = self.fixture_repo(env)
        head, other = colliding_commits(git, git('rev-parse', 'HEAD^{tree}'), base)
        git('reset', '-q', '--soft', head)  # the same tree: the checkout stays clean
        self.assertEqual(git('rev-parse', '--verify', 'HEAD'), head)
        result = self.run_cmake()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("build ID '%s' is ambiguous in this clone: 2 commits start with" % head[:9], result.stderr)
        self.assertFalse(self.output.exists())
        # A tag named like the ID, pointing at HEAD, must not make git's name lookup answer for the prefix.
        git('tag', head[:9], head)
        result = self.run_cmake()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("build ID '%s' is ambiguous in this clone: 2 commits start with" % head[:9], result.stderr)
        self.assertFalse(self.output.exists())
        # A full clone holds only reachable commits, so there the same commit's ID names it alone and builds.
        full = self.root.parent / (self.root.name + '-full')
        self.addCleanup(remove_tree, full)
        git('clone', '-q', '--no-local', str(self.root), str(full), cwd=self.root.parent)
        self.assertIn(b'#define CTRPORT_COMMIT_TEXT "%s"' % head[:9].encode(), self.stamp(full))

    def test_a_tag_object_sharing_the_id_is_not_another_commit(self):
        # Only commits count: an annotated tag object whose hash starts with HEAD's 9 characters leaves the ID naming
        # one commit, and the build stamps it.
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        for key in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                    'GIT_ALTERNATE_OBJECT_DIRECTORIES'):
            env.pop(key, None)
        git, base = self.fixture_repo(env)
        head, tag = commit_and_tag_sharing_a_prefix(git, git('rev-parse', 'HEAD^{tree}'), base, base)
        git('reset', '-q', '--soft', head)
        git('update-ref', 'refs/tags/candidate', tag)
        self.assertEqual(git('cat-file', '-t', tag), 'tag')
        self.assertEqual(sorted(git('rev-parse', '--disambiguate=' + head[:9]).split()), sorted([head, tag]))
        self.assertIn(b'#define CTRPORT_COMMIT_TEXT "%s"' % head[:9].encode(), self.stamp(self.root))

    def fake_git(self, modified):
        """A one-commit checkout (its tracked file changed when modified) and run(call, case), which stamps it with
        a git that fails that one call."""
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        for key in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                    'GIT_ALTERNATE_OBJECT_DIRECTORIES'):
            env.pop(key, None)
        _, commit = self.fixture_repo(env)
        if modified:
            (self.source / 'CMakeLists.txt').write_text('# changed after the commit\n', encoding='utf-8')
        script = self.root / 'fakegit.py'
        script.write_text(FAKE_GIT, encoding='utf-8')
        if os.name == 'nt':
            fake = self.root / 'fakegit.cmd'
            fake.write_text('@"%s" -I "%s" %%*\n@exit /b %%ERRORLEVEL%%\n' % (sys.executable, script))
        else:
            fake = self.root / 'fakegit'
            fake.write_text('#!/bin/sh\nexec "%s" -I "%s" "$@"\n' % (sys.executable, script))
            fake.chmod(0o755)

        def run(call, case, limit='300'):
            out = self.root / ('%s-%s.h' % (call.strip('-'), case))
            held = {'FAKE_GIT_HOLD': str(int(limit) + 5), 'FAKE_GIT_DONE': str(out) + '.held'}
            result = subprocess.run(
                [CMAKE, '-DSOURCE_DIR=' + self.source.as_posix(), '-DOUT=' + out.as_posix(),
                 '-DGIT_EXECUTABLE=' + fake.as_posix(), '-DGIT_TIMEOUT=' + limit,
                 '-P', str(ROOT / 'platform/3ds/build_id.cmake')],
                env=dict(env, REAL_GIT=GIT, FAKE_GIT_CALL=call, FAKE_GIT_CASE=case, **held),
                stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=900)
            if case == 'slow':  # wait for the holder's last access to the fixture before removing it
                deadline = time.monotonic() + int(limit) + 60
                while not pathlib.Path(held['FAKE_GIT_DONE']).exists() and time.monotonic() < deadline:
                    time.sleep(0.2)
                self.assertTrue(pathlib.Path(held['FAKE_GIT_DONE']).exists(), 'the slow git\'s holder never ended')
            return result, out, ' '.join(result.stderr.split())
        return commit, run

    def test_a_git_call_that_does_not_answer_stops_the_build_and_is_named(self):
        # Git commands can time out under load: a status that timed out stamped a changed tree as a clean commit, a
        # top level or HEAD that did stamped a checkout as an archive, and the others blamed an ambiguous ID.
        commit, run = self.fake_git(modified=True)
        result, out, _ = run('none', 'none')     # Control: the fake git answers as the real one.
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"%s-dirty"' % commit[:9], out.read_text())
        cases = [(call, case) for call in CALLS for case in ('slow', 'killed', 'failed')]
        with concurrent.futures.ThreadPoolExecutor(5) as pool:
            done = list(pool.map(lambda c: run(*c, limit='15' if c[1] == 'slow' else '300'), cases))
        for (call, case), (result, out, text) in zip(cases, done):
            with self.subTest(call=call, case=case):
                self.assertNotEqual(result.returncode, 0)
                self.assertFalse(out.exists())
                self.assertIn(call, text)
                self.assertNotIn('ambiguous', text)
                self.assertIn({'slow': 'after 15 s (Process terminated due to timeout)', 'killed': 'no answer (',
                               'failed': 'fatal: invented failure'}[case], text)

    def test_the_slow_git_has_ended_before_cmake_times_out(self):
        # When execute_process's TIMEOUT finds the process it started still running, CMake ends it with
        # kwsys's tree kill: TerminateProcess(..., 255) on that PID, then on every live process whose recorded parent
        # PID equals it, recursively, with no start-time check. Windows reuses PIDs, so a slow fake git that had taken
        # the PID of wininit's long-dead parent walked wininit > services > DcomLaunch > WmiPrvSE and ended every
        # run_detached supervisor on the PC. The slow git so ends at once and leaves only a
        # child holding its output open past the limit: CMake times out the same way, with nothing of its own to end.
        script = self.root / 'fakegit.py'
        script.write_text(FAKE_GIT, encoding='utf-8')
        done = self.root / 'held'
        env = dict(os.environ, FAKE_GIT_CALL='status', FAKE_GIT_CASE='slow', FAKE_GIT_HOLD='3',
                   FAKE_GIT_DONE=str(done))
        start = time.monotonic()
        fake = subprocess.Popen([sys.executable, '-I', str(script), 'status'], env=env, stdin=subprocess.DEVNULL,
                                stdout=subprocess.PIPE, stderr=subprocess.PIPE, cwd=self.source)
        try:
            code = fake.wait(timeout=10)
        except subprocess.TimeoutExpired:
            fake.kill()  # this test's own child, by its handle; never a tree walk
            fake.communicate()
            self.fail('the slow git still ran after 10 s: CMake would end it, and walk PIDs, with its tree kill')
        try:
            self.source.rmdir()  # still removable while the child holds the pipe
        finally:
            out, err = fake.communicate(timeout=60)
        self.assertEqual((code, out, err), (0, b'', b''))
        self.assertGreaterEqual(time.monotonic() - start, 3)
        self.assertTrue(done.exists())

    def test_an_empty_answer_is_not_called_ambiguous(self):
        # git answered, and did not list the commit HEAD names: a fault, but not two commits sharing an ID.
        commit, run = self.fake_git(modified=False)
        for call in ('--disambiguate', 'cat-file'):
            result, out, text = run(call, 'empty')
            self.assertNotEqual(result.returncode, 0)
            self.assertFalse(out.exists())
            self.assertIn('git lists no commit ' + commit, text)
            self.assertNotIn('ambiguous', text)

    def test_an_archive_never_asks_git(self):
        # A tree with no .git of its own gets its stamp whatever git would say of the folders around it.
        result = self.run_cmake('-DGIT_EXECUTABLE=' + (self.root / 'no such git').as_posix())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"archive-1.2.3"', self.output.read_text())

    def test_a_checkout_git_could_not_start_or_read_stops_and_a_dead_link_says_so(self):
        (self.root / '.git').mkdir()
        (self.root / '.git/HEAD').write_text('ref: refs/heads/main\n', encoding='utf-8')
        result = self.run_cmake()                # Not a usable repository, though it looks like a checkout.
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('could not read this checkout', ' '.join(result.stderr.split()))
        self.assertFalse(self.output.exists())
        result = self.run_cmake('-DGIT_EXECUTABLE=' + (self.root / 'no such git').as_posix())
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('gave no answer', ' '.join(result.stderr.split()))
        self.assertFalse(self.output.exists())
        # A worktree copied to another machine: its .git names a folder that isn't there, and git says so.
        remove_tree(self.root / '.git')
        # Its target there, but no repository git can read (btreview B2): never an archive.
        for target in ('broken', (self.root / 'broken').as_posix()):
            (self.root / 'broken').mkdir(exist_ok=True)
            (self.root / 'broken/HEAD').write_text('ref: refs/heads/main\n', encoding='utf-8')
            (self.root / '.git').write_text('gitdir: %s\n' % target, encoding='utf-8')
            result = self.run_cmake()
            self.assertNotEqual(result.returncode, 0)
            self.assertIn('not a git repository', result.stderr)
            self.assertFalse(self.output.exists())
        for text in ('nonsense\n', ''):
            (self.root / '.git').write_text(text, encoding='utf-8')
            self.assertNotEqual(self.run_cmake().returncode, 0)
            self.assertFalse(self.output.exists())
        (self.root / '.git').write_text('gitdir: %s\n' % (self.root / 'gone').as_posix(), encoding='utf-8')
        result = self.run_cmake()
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('not a git repository', result.stdout + result.stderr)
        self.assertIn('build ID: expected fallback', result.stdout + result.stderr)
        self.assertIn('"archive-1.2.3"', self.output.read_text())
        result = self.run_cmake('-DGIT_EXECUTABLE=')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('build ID: unexpected fallback', result.stdout + result.stderr)

    @unittest.skipUnless(os.name == 'nt', 'Windows spellings of a path')
    def test_a_worktree_target_is_found_in_every_spelling(self):
        # The build's CMake may be MSYS, which takes a drive-letter path for a relative one; git wrote .git either way.
        (self.root / 'there').mkdir()
        script = self.root / 'dead.cmake'
        contract = (ROOT / 'platform/3ds/release_contract.cmake').read_text(encoding='utf-8')
        script.write_text(contract + '\nrelease_git_dead("${CMAKE_CURRENT_LIST_DIR}/.git" dead)\n'
                          'message(STATUS "dead=${dead}")\n', encoding='utf-8')
        msys = pathlib.Path('C:/devkitPro/msys2/usr/bin/cmake.exe')
        for cmake in [CMAKE] + ([str(msys)] if msys.is_file() else []):
            for name, dead in (('there', 'FALSE'), ('gone', 'TRUE')):
                path = (self.root / name).as_posix()
                for target in (name, path, path.replace('/', '\\'), '/' + path[0].lower() + path[2:]):
                    with self.subTest(cmake=cmake, target=target):
                        (self.root / '.git').write_text('gitdir: %s\n' % target, encoding='utf-8')
                        done = subprocess.run([cmake, '-P', 'dead.cmake'], cwd=self.root, stdin=subprocess.DEVNULL,
                                              capture_output=True, text=True, timeout=600)
                        self.assertEqual(done.returncode, 0, done.stderr)
                        self.assertIn('dead=' + dead, done.stdout + done.stderr)

    @unittest.skipUnless(os.name == 'nt', 'Windows spellings of a path')
    def test_a_missing_target_stamps_the_archive_with_either_git_and_a_broken_one_stops(self):
        # The build runs devkitPro's MSYS CMake and Git, whose message for a missing target is not native Git's.
        msys = pathlib.Path('C:/devkitPro/msys2/usr/bin')
        pairs = [('native', CMAKE, GIT)]
        if (msys / 'cmake.exe').is_file() and (msys / 'git.exe').is_file():
            pairs.append(('msys', str(msys / 'cmake.exe'), '/usr/bin/git.exe'))
        (self.root / 'there').mkdir()
        (self.root / 'there/HEAD').write_text('ref: refs/heads/main\n', encoding='utf-8')
        for kind, cmake, git in pairs:
            for name in ('gone', 'there'):
                path = (self.root / name).as_posix()
                for target in (name, path, '/' + path[0].lower() + path[2:]):
                    with self.subTest(kind=kind, target=target):
                        (self.root / '.git').write_text('gitdir: %s\n' % target, encoding='utf-8')
                        self.output.unlink(missing_ok=True)
                        script = (ROOT / 'platform/3ds/build_id.cmake').as_posix()
                        source, out = self.source.as_posix(), self.output.as_posix()
                        if kind == 'msys':
                            script, source, out = ('/' + p[0].lower() + p[2:] for p in (script, source, out))
                        done = subprocess.run([cmake, '-DSOURCE_DIR=' + source, '-DOUT=' + out,
                                               '-DGIT_EXECUTABLE=' + git, '-P', script], cwd=self.root,
                                              stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=600)
                        text = ' '.join((done.stdout + done.stderr).split())
                        if name == 'gone':
                            self.assertEqual(done.returncode, 0, text)
                            self.assertIn('"archive-1.2.3"', self.output.read_text())
                            self.assertIn('build ID: expected fallback: the repository', text)
                            self.assertIn('stamping archive-1.2.3', text)
                        else:
                            self.assertNotEqual(done.returncode, 0, text)
                            self.assertIn('could not read this checkout', text)
                            self.assertFalse(self.output.exists())

    # An m0b build's header names the full source commit, which
    # the recording and comparison tools use to identify the build. A checkout
    # reads it from git; an archive from platform/3ds/census_source.txt, which `git archive` fills (export-subst). A
    # build without m0b writes no such line, so release headers are unchanged.
    CENSUS = b'#define CTRPORT_CENSUS_SHA "%s"\n'

    def header(self):
        """The generated header with its line ends as the readers see them (read_text: this host's CMake writes CRLF)."""
        return self.output.read_bytes().replace(b'\r\n', b'\n')

    def test_an_m0b_checkout_stamps_its_full_commit(self):
        env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull, GIT_TERMINAL_PROMPT='0')
        _, commit = self.fixture_repo(env)
        result = self.run_cmake('-DM0B=ON')
        self.assertEqual(result.returncode, 0, result.stderr)
        header = self.header()
        self.assertIn(self.CENSUS % commit.encode(), header)
        self.assertTrue(header.endswith(self.CENSUS % commit.encode()), header)
        self.output.unlink()
        self.assertNotIn(b'CTRPORT_CENSUS', self.stamp(self.root))

    def test_an_m0b_archive_stamps_the_exported_commit(self):
        sha = '0123456789abcdef0123456789abcdef01234567'
        (self.source / 'census_source.txt').write_text(sha + '\n', encoding='utf-8')
        result = self.run_cmake('-DM0B=ON')
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(b'"archive-1.2.3"', self.header())
        self.assertIn(self.CENSUS % sha.encode(), self.header())
        # Not exported by git archive (the placeholder is still there): unknown, never a guess.
        (self.source / 'census_source.txt').write_text('$Format:%H$\n', encoding='utf-8')
        self.assertEqual(self.run_cmake('-DM0B=ON').returncode, 0)
        self.assertIn(self.CENSUS % b'unknown', self.header())

    def test_the_repository_exports_its_commit_into_census_source(self):
        """The real tree: census_source.txt holds git's placeholder and is export-subst, so `git archive` writes the
        archived commit into it (the archive builds, fin7.sh's, then stamp that commit)."""
        env = dict(os.environ, GIT_TERMINAL_PROMPT='0')

        def git(*args):
            result = subprocess.run([GIT, '-C', str(ROOT), *args], env=env, stdin=subprocess.DEVNULL,
                                    capture_output=True, timeout=60)
            self.assertEqual(result.returncode, 0, result.stderr)
            return result.stdout
        self.assertEqual(git('show', 'HEAD:platform/3ds/census_source.txt'), b'$Format:%H$\n')
        self.assertEqual(git('check-attr', 'export-subst', '--', 'platform/3ds/census_source.txt').strip(),
                         b'platform/3ds/census_source.txt: export-subst: set')
        head = git('rev-parse', 'HEAD').strip()
        archive = git('archive', '--format=tar', 'HEAD', 'platform/3ds/census_source.txt')
        with tarfile.open(fileobj=io.BytesIO(archive)) as tar:
            self.assertEqual(tar.extractfile('platform/3ds/census_source.txt').read(), head + b'\n')

    def test_archive_aot_suffix_is_preserved(self):
        aot = self.root / 'aot'
        aot.mkdir()
        (aot / 'aot_modules.txt').write_text('tag aot4ch\n', encoding='utf-8')
        result = self.run_cmake('-DAOT_DIR=' + aot.as_posix())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"archive-1.2.3+aot4ch"', self.output.read_text())

    def test_invalid_stamp_fails(self):
        (self.root / 'VERSION').write_text('broken"stamp\n', encoding='utf-8')
        result = self.run_cmake()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('VERSION must contain', result.stderr)

    def test_beta_archive_keeps_full_label_and_aot(self):
        (self.root / 'VERSION').write_text('1.0.0-beta.1\n', encoding='utf-8')
        aot = self.root / 'aot'
        aot.mkdir()
        (aot / 'aot_modules.txt').write_text('tag aot12ch\n', encoding='utf-8')
        result = self.run_cmake('-DAOT_DIR=' + aot.as_posix())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn('"archive-1.0.0-beta.1+aot12ch"', self.output.read_text())

    def test_cia_version_overflow_fails(self):
        (self.root / 'VERSION').write_text('1.2.16\n', encoding='utf-8')
        result = self.run_cmake()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('CIA limits', result.stderr)

    def test_overlong_aot_id_fails_instead_of_truncating(self):
        aot = self.root / 'aot'
        aot.mkdir()
        (aot / 'aot_modules.txt').write_text('tag ' + 'x' * 40 + '\n', encoding='utf-8')
        result = self.run_cmake('-DAOT_DIR=' + aot.as_posix())
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('release contract holds 38', result.stderr)


if __name__ == '__main__':
    unittest.main()
