"""SMDH identities are packaging metadata; incremental builds must refresh them.

HOME Menu text: the long description is the game's name, and the publisher line carries the rest:
"3lit3hax - Unofficial port" for UNDERTALE releases; DELTARUNE releases keep
"Unofficial port - v<version> - <model>". "Unofficial port - <label> <commit> - <model>"
from a Git checkout (label: a stage/candidate tag, else "source build"). Release text only when release packaging asks
for it (CTRPORT_SMDH_RELEASE=1, a kit's builder); an archive built by hand says "source build".
Homebrew Launcher text (the 3dsx only): the description is "<build> (o3ds/o2ds)" or "<build> (n3ds/n2ds)",
where <build> is the same "v<version>" or "<label> <commit>" the publisher line uses.
"""
from pathlib import Path
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
# Hang guards, not measures: nothing here times these calls, so a loaded host only makes them slower (on a loaded
# PC 30 s limits on git show and CMake steps expired during process-start stalls). META_S is for small
# metadata calls, 100+ times their normal time (at normal load: git show of one file max 0.05 s; test_release_ndebug's
# tiny CMake configure max 0.81 s, its build max 0.12 s).
# (here: git, and CMake -P runs of smdh.cmake and build_id.cmake).
META_S = 120
SCRIPT = ROOT / 'platform/3ds/smdh.cmake'


@unittest.skipUnless(shutil.which('cmake') and shutil.which('git'), 'CMake and Git fixtures')
class SmdhMetadata(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name) / 'source with spaces'
        self.root.mkdir()
        (self.root / 'docs/release').mkdir(parents=True)
        shutil.copyfile(ROOT / 'docs/release/build-contract.json', self.root / 'docs/release/build-contract.json')
        shutil.copyfile(ROOT / 'VERSION', self.root / 'VERSION')
        self.env = dict(os.environ, GIT_CONFIG_NOSYSTEM='1', GIT_CONFIG_GLOBAL=os.devnull,
                        GIT_TERMINAL_PROMPT='0')
        for key in ('GIT_DIR', 'GIT_WORK_TREE', 'GIT_COMMON_DIR', 'GIT_INDEX_FILE', 'GIT_OBJECT_DIRECTORY',
                    'GIT_ALTERNATE_OBJECT_DIRECTORIES', 'GIT_NAMESPACE', 'CTRPORT_SMDH_BUILD_TAG',
                    'CTRPORT_SMDH_SOURCE', 'CTRPORT_SMDH_RELEASE'):
            self.env.pop(key, None)

    def command(self, args, cwd=None, check=True):
        result = subprocess.run(list(map(str, args)), cwd=cwd or self.root, env=self.env,
                                stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=META_S)
        if check:
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        return result

    def git(self, *args):
        return self.command(['git', *args]).stdout.strip()

    def commit(self):
        if not (self.root / '.git').exists():
            self.git('init', '-q')
        self.git('-c', 'core.autocrlf=false', 'add', '.')
        self.git('-c', 'user.name=Fixture', '-c', 'user.email=fixture@example.invalid',
                 '-c', 'commit.gpgsign=false', 'commit', '-qm', 'Invented metadata fixture')
        return self.git('rev-parse', '--verify', 'HEAD')[:7]  # a fixed 7, not --short=7 (smdh.cmake)

    GAMES_AND_CONSOLES = tuple((game, model, consoles) for game in ('undertale', 'deltarune')
                               for model, consoles in (('o3ds', '(o3ds/o2ds)'), ('n3ds', '(n3ds/n2ds)')))

    def assert_launcher_build(self, build, root=None):
        """The 3dsx's description is "<build> <consoles>"; the CIA's stays the game's name."""
        for game, model, consoles in self.GAMES_AND_CONSOLES:
            with self.subTest(game=game, model=model, build=build):
                self.assertEqual(self.query(game, model, root, mode='3dsx')[0], build + ' ' + consoles)
                self.assertEqual(self.query(game, model, root, mode='cia')[0], game.upper())

    def test_an_archive_built_by_hand_is_a_source_build(self):
        # A changed zip must not read as a release in a bug report. Only the exact opt-in counts.
        version = (self.root / 'VERSION').read_text().strip()
        for value in (None, '', '0', 'yes', 'ON', '11'):
            if value is None:
                self.env.pop('CTRPORT_SMDH_RELEASE', None)
            else:
                self.env['CTRPORT_SMDH_RELEASE'] = value
            self.assert_launcher_build('source build')
            for game, model, _ in self.GAMES_AND_CONSOLES:
                for mode in ('3dsx', 'cia'):
                    with self.subTest(value=value, game=game, model=model, mode=mode):
                        description, publisher = self.query(game, model, mode=mode)
                        label = 'Old 3DS' if model == 'o3ds' else 'New 3DS'
                        self.assertEqual(publisher, 'Unofficial port - source build - ' + label)
                        self.assertNotIn(version, description + publisher)

    def test_the_release_opt_in_never_outranks_a_source_identity(self):
        version = (self.root / 'VERSION').read_text().strip()
        self.env['CTRPORT_SMDH_RELEASE'] = '1'
        self.env['CTRPORT_SMDH_SOURCE'] = 'abcdef012345-dirty'
        self.assert_launcher_build('source build abcdef012345-dirty')
        del self.env['CTRPORT_SMDH_SOURCE']
        commit = self.commit()
        self.assert_launcher_build('source build ' + commit)
        self.assertEqual(self.query()[1], 'Unofficial port - source build ' + commit + ' - Old 3DS')
        (self.root / '.git').rename(Path(self.temp.name) / 'moved git')
        (self.root / '.git').write_text('gitdir: gone\n')
        self.assert_launcher_build('source build')
        self.assertNotIn(version, self.query()[1])

    def test_publish_shows_the_release_label_in_a_checkout(self):
        # build.sh publish (and its twin) asks explicitly, so a Git checkout, even a tagged or changed one, shows
        # the release text, not "source build <commit>".
        version = (self.root / 'VERSION').read_text().strip()
        self.commit()
        self.git('tag', 'stage42')
        (self.root / 'changed.txt').write_text('x\n')
        self.git('add', 'changed.txt')
        args = ('-DRELEASE_LABEL=ON',)
        self.assertEqual(self.query('undertale', 'o3ds', mode='3dsx', extra=args),
                         ('v' + version + ' (o3ds/o2ds)', '3lit3hax - Unofficial port'))
        self.assertEqual(self.query('undertale', 'n3ds', mode='3dsx', extra=args),
                         ('v' + version + ' (n3ds/n2ds)', '3lit3hax - Unofficial port'))
        self.assertEqual(self.query('undertale', 'o3ds', mode='cia', extra=args),
                         ('UNDERTALE', '3lit3hax - Unofficial port'))
        self.assertEqual(self.query('deltarune', 'n3ds', mode='3dsx', extra=args),
                         ('v' + version + ' (n3ds/n2ds)', 'Unofficial port - v' + version + ' - New 3DS'))
        # Without it the same checkout keeps its source label.
        self.assertTrue(self.query('undertale', 'o3ds', mode='3dsx')[0].startswith('stage42 '))
        self.assertNotIn(version, ''.join(self.query('undertale', 'o3ds', mode='3dsx',
                                                     extra=('-DRELEASE_LABEL=OFF',))))

    def test_publish_rebuild_requires_the_recorded_release_label(self):
        version = (self.root / 'VERSION').read_text().strip()
        identity = self.root / 'rebuild.json'
        identity.write_text('{"commit":"012345678","smdh_build":"v%s"}' % version, encoding='ascii')
        args = ('-DREBUILD_IDENTITY=' + identity.as_posix(), '-DRELEASE_LABEL=ON')
        self.assertEqual(self.query(mode='3dsx', extra=args), ('v' + version + ' (o3ds/o2ds)',
                                                               '3lit3hax - Unofficial port'))
        self.assertEqual(self.query(mode='cia', extra=args)[0], 'UNDERTALE')
        result = self.query(mode='3dsx', extra=args[:1], check=False)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('requires the release label', result.stderr)
        for label, error in (('v9.9.9', 'records HOME label'), ('stage42 0123456', 'Invalid publish rebuild HOME'),
                             ('source build 0123456', 'Invalid publish rebuild HOME')):
            with self.subTest(label=label):
                identity.write_text('{"commit":"012345678","smdh_build":"%s"}' % label, encoding='ascii')
                result = self.query(mode='3dsx', extra=args, check=False)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(error, result.stderr)

    def test_3dsx_description_shows_the_version_in_a_release_tree(self):
        self.env['CTRPORT_SMDH_RELEASE'] = '1'
        version = (self.root / 'VERSION').read_text().strip()
        self.assert_launcher_build('v' + version)
        self.assertEqual(self.query('undertale', 'o3ds', mode='3dsx')[0], 'v' + version + ' (o3ds/o2ds)')
        self.assertEqual(self.query('undertale', 'n3ds', mode='3dsx')[0], 'v' + version + ' (n3ds/n2ds)')
        # The publisher is the line shown bottom right, and the version moving up doesn't change it.
        for game, model, _ in self.GAMES_AND_CONSOLES:
            for mode in ('3dsx', 'cia'):
                with self.subTest(game=game, model=model, mode=mode):
                    self.assertEqual(self.query(game, model, mode=mode)[1], self.query(game, model)[1])

    def test_3dsx_description_never_shows_the_version_in_a_source_build(self):
        """As for the publisher: only a release tree may claim the release version."""
        version = (self.root / 'VERSION').read_text().strip()
        self.env['CTRPORT_SMDH_SOURCE'] = 'abcdef012345-dirty'
        self.assert_launcher_build('source build abcdef012345-dirty')
        del self.env['CTRPORT_SMDH_SOURCE']
        commit = self.commit()
        self.assert_launcher_build('source build ' + commit)
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'stage73'
        self.assert_launcher_build('stage73 ' + commit)
        del self.env['CTRPORT_SMDH_BUILD_TAG']
        (self.root / 'VERSION').write_text(version + '\n\n')
        self.assert_launcher_build('source build ' + commit + '-dirty')
        (self.root / 'VERSION').write_text(version + '\n')
        for game, model, _ in self.GAMES_AND_CONSOLES:
            with self.subTest(game=game, model=model):
                self.assertNotIn(version, self.query(game, model, mode='3dsx')[0])

    def test_a_checkout_reached_through_a_linked_folder_names_its_commit(self):
        # Git reports the top level with links resolved (macOS's /var, a linked home or projects folder).
        commit = self.commit()
        link = Path(self.temp.name) / 'linked source'
        try:
            link.symlink_to(self.root, target_is_directory=True)
        except OSError:
            self.skipTest('Host does not allow directory symlinks')
        self.assert_launcher_build('source build ' + commit, root=link)

    def test_3dsx_description_in_a_checkout_git_cannot_read(self):
        (self.root / '.git').write_text('gitdir: gone\n')
        self.assert_launcher_build('source build')

    def test_longest_build_the_publisher_allows_still_fits_the_description(self):
        """The publisher's 63 characters fail a long build first, so the description's 127 can't be reached."""
        label = 'stage' + '7' * 22
        self.commit()
        self.env['CTRPORT_SMDH_BUILD_TAG'] = label
        description, publisher = self.query('undertale', 'n3ds', mode='3dsx')
        self.assertEqual(len(publisher), 63)
        self.assertLessEqual(len(description), 127)
        self.env['CTRPORT_SMDH_BUILD_TAG'] = label + '7'
        self.assertIn('publisher exceeds', self.query('undertale', 'n3ds', check=False, mode='3dsx').stderr)

    def query(self, game='undertale', model='o3ds', root=None, check=True, mode=None, extra=()):
        """(description, publisher), or the failed process."""
        output = Path(self.temp.name) / 'description.txt'
        publisher = Path(self.temp.name) / 'publisher.txt'
        result = self.command(['cmake', '-DROOT=' + str(root or self.root), '-DGAME=' + game,
                               '-DMODEL=' + model, '-DGIT_EXECUTABLE=' + shutil.which('git'),
                               '-DDESCRIPTION_OUT=' + str(output), '-DPUBLISHER_OUT=' + str(publisher),
                               *(['-DMODE=' + mode] if mode else []), *extra, '-P', SCRIPT], check=check)
        return (output.read_text(), publisher.read_text()) if result.returncode == 0 else result

    def test_the_status_query_never_writes_the_index(self):
        # `git status` killed at its 10 s limit under build load leaves a 0-byte .git/index.lock that
        # breaks the next checkout. Status refreshes a stat-dirty index (and takes index.lock to write it) unless
        # optional locks are off; here the index must stay byte- and time-identical, and the build still clean.
        commit = self.commit()
        index = self.root / '.git/index'
        os.utime(self.root / 'VERSION', ns=(index.stat().st_mtime_ns + 5 * 10**9,) * 2)  # same bytes, newer mtime
        before = (index.stat().st_mtime_ns, index.read_bytes())
        self.assertEqual(self.query()[1], 'Unofficial port - source build ' + commit + ' - Old 3DS')
        self.assertEqual((index.stat().st_mtime_ns, index.read_bytes()), before)
        self.assertFalse((self.root / '.git/index.lock').exists())
        self.assertIn('GIT_OPTIONAL_LOCKS} 0', SCRIPT.read_text(encoding='utf-8'))
        self.assertIn('--no-optional-locks status', SCRIPT.read_text(encoding='utf-8'))

    def test_a_same_size_edit_is_dirty_under_the_minimal_stat_check(self):
        # Status checks only size and whole-second times (core.checkStat=minimal), so an edit that
        # keeps the size must still read as a change, whether it lands in the index's own second or later.
        notes = self.root / 'notes.txt'
        original = b'Invented fixture notes.\n'
        notes.write_bytes(original)
        commit = self.commit()
        index_ns = (self.root / '.git/index').stat().st_mtime_ns
        edited = b'invented fixture notes.\n'
        for offset_s in (0, 5):
            with self.subTest(offset_s=offset_s):
                notes.write_bytes(edited)
                os.utime(notes, ns=(index_ns + offset_s * 10**9,) * 2)
                self.assertEqual(self.query()[1], 'Unofficial port - source build ' + commit + '-dirty - Old 3DS')
                notes.write_bytes(original)

    def test_a_git_call_that_times_out_fails_the_build(self):
        # Never "source build" with no commit, never a clean status: the identity is unknown, and the build says so.
        # The git ends at once and its child holds the output open past the limit, so CMake times out with no live
        # process of its own to end. A live one is ended by kwsys's tree kill, which also ends any process whose
        # recorded parent PID matches, reused PIDs included: a real git under a 0.001 s limit was one (see
        # test_build_id's test_the_slow_git_has_ended_before_cmake_times_out).
        self.commit()
        self.env['CTRPORT_SMDH_RELEASE'] = '1'
        temp = Path(self.temp.name)
        done = temp / 'held'
        script = temp / 'slowgit.py'
        script.write_text("import subprocess, sys\nsubprocess.Popen([sys.executable, '-I', '-c', 'import pathlib, "
                          "sys, time; time.sleep(15); pathlib.Path(sys.argv[1]).touch()', sys.argv[1]], "
                          "stdin=subprocess.DEVNULL, stdout=sys.stdout, stderr=sys.stderr)\n", encoding='utf-8')
        if os.name == 'nt':
            git = temp / 'slowgit.cmd'
            git.write_text('@"%s" -I "%s" "%s"\n' % (sys.executable, script, done))
        else:
            git = temp / 'slowgit'
            git.write_text('#!/bin/sh\nexec "%s" -I "%s" "%s"\n' % (sys.executable, script, done))
            git.chmod(0o755)
        failed = self.query(check=False, extra=['-DGIT_EXECUTABLE=' + str(git), '-DGIT_TIMEOUT=10'])
        deadline = time.monotonic() + 60  # the holder ends on its own; none outlives the test
        while not done.exists() and time.monotonic() < deadline:
            time.sleep(0.2)
        self.assertTrue(done.exists(), "the slow git's holder never ended")
        self.assertNotEqual(failed.returncode, 0)
        self.assertIn('did not end in 10 s', failed.stdout + failed.stderr)
        self.assertIn('the source identity is', failed.stdout + failed.stderr)

    def test_a_status_git_cannot_run_fails_the_build_with_gits_error(self):
        # ERROR_QUIET hid why; the build now stops with git's own words, never a clean (or dirty) guess.
        self.commit()
        (self.root / '.git/index').write_bytes(b'not an index')
        failed = self.query(check=False)
        text = failed.stdout + failed.stderr
        self.assertNotEqual(failed.returncode, 0)
        self.assertIn('Cannot check the SMDH source status (128)', text)
        self.assertIn('index', text.split('Cannot check the SMDH source status (128)')[1])

    def test_all_player_models_use_contract_version_and_no_parent_identity(self):
        self.commit()
        archive = self.root / 'nested archive'
        shutil.copytree(self.root / 'docs', archive / 'docs')
        shutil.copyfile(self.root / 'VERSION', archive / 'VERSION')
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'stage73'
        self.env['CTRPORT_SMDH_RELEASE'] = '1'
        version = (archive / 'VERSION').read_text().strip()
        for game in ('undertale', 'deltarune'):
            for model, label in (('o3ds', 'Old 3DS'), ('n3ds', 'New 3DS')):
                with self.subTest(game=game, model=model):
                    self.assertEqual(self.query(game, model, archive),
                                     (game.upper(), '3lit3hax - Unofficial port' if game == 'undertale'
                                      else 'Unofficial port - v' + version + ' - ' + label))

    def test_builder_source_identity_names_the_commit_in_a_tree_without_git(self):
        # The builder mirrors a checkout without .git and passes the commit it read as CTRPORT_SMDH_SOURCE.
        for value, model, label in (('abc1234', 'o3ds', 'Old 3DS'), ('abc1234-dirty', 'n3ds', 'New 3DS'),
                                    ('0123456789ab-dirty', 'n3ds', 'New 3DS')):
            with self.subTest(value=value):
                self.env['CTRPORT_SMDH_SOURCE'] = value
                self.assertEqual(self.query('undertale', model),
                                 ('UNDERTALE', 'Unofficial port - source build ' + value + ' - ' + label))
        for value in ('release', 'abc123', 'ABC1234', 'abc1234;x', 'abc1234-dirty-dirty', 'abc1234 ', 'a' * 13, 'a' * 40,
                      'abc1234\n'):
            with self.subTest(value=value):
                self.env['CTRPORT_SMDH_SOURCE'] = value
                failed = self.query(check=False)
                self.assertNotEqual(failed.returncode, 0)
                self.assertIn('SMDH source must be a commit', failed.stdout + failed.stderr)
        # In a Git checkout git itself is the truth; a stale value from the environment is not used.
        commit = self.commit()
        self.env['CTRPORT_SMDH_SOURCE'] = 'abc1234'
        self.assertEqual(self.query()[1], 'Unofficial port - source build ' + commit + ' - Old 3DS')

    def test_a_checkout_git_cannot_read_is_a_source_build_never_the_release(self):
        # Git missing, or a .git marker git refuses, must not fall back to the release version.
        self.commit()
        output = Path(self.temp.name) / 'd.txt'
        publisher = Path(self.temp.name) / 'p.txt'
        for git in ('', str(Path(self.temp.name) / 'no such git.exe')):
            with self.subTest(git=git):
                done = self.command(['cmake', '-DROOT=' + str(self.root), '-DGAME=undertale', '-DMODEL=n3ds',
                                     '-DGIT_EXECUTABLE=' + git, '-DDESCRIPTION_OUT=' + str(output),
                                     '-DPUBLISHER_OUT=' + str(publisher), '-P', SCRIPT])
                self.assertIn('SMDH: unexpected fallback', done.stdout + done.stderr)
                self.assertEqual(publisher.read_text(), 'Unofficial port - source build - New 3DS')
        (self.root / '.git').rename(Path(self.temp.name) / 'moved git')
        (self.root / '.git').write_text('gitdir: ' + (Path(self.temp.name) / 'missing').as_posix() + '\n')
        self.assertEqual(self.query(), ('UNDERTALE', 'Unofficial port - source build - Old 3DS'))

    def test_every_checkout_fallback_says_why_and_whether_it_is_expected(self):
        def said(git=shutil.which('git')):
            done = self.command(['cmake', '-DROOT=' + str(self.root), '-DGAME=undertale', '-DMODEL=n3ds',
                                 '-DGIT_EXECUTABLE=' + git,
                                 '-DDESCRIPTION_OUT=' + str(Path(self.temp.name) / 'd.txt'), '-P', SCRIPT])
            return done.stdout + done.stderr
        self.assertNotIn('fallback', said(''))  # an archive: not a fallback
        (self.root / '.git').write_text('gitdir: gone\n')
        self.assertIn('SMDH: expected fallback: git cannot read this checkout', said())
        self.assertIn('SMDH: unexpected fallback: this checkout has no git', said(''))
        (self.root / 'gone').mkdir()
        self.assertIn('SMDH: unexpected fallback: git cannot read this checkout', said())
        (self.root / 'gone').rmdir()
        (self.root / '.git').unlink()
        self.commit()
        self.assertNotIn('fallback', said())

    def test_both_helpers_give_git_the_same_time(self):
        for name in ('build_id.cmake', 'smdh.cmake'):
            text = (ROOT / 'platform/3ds' / name).read_text(encoding='utf-8')
            self.assertEqual(text.count('release_git_budget()'), 1, name)
            self.assertNotIn('set(GIT_TIMEOUT', text, name)
        text = (ROOT / 'platform/3ds/release_contract.cmake').read_text(encoding='utf-8')
        self.assertEqual(text.count('set(GIT_TIMEOUT 600)'), 1)

    def test_a_dangling_git_link_is_a_source_build_never_the_release(self):
        # A .git junction or symlink whose target is gone is still a checkout marker, though EXISTS says false: it
        # must never fall back to the release version, nor take a builder identity meant for a tree without .git.
        target = Path(self.temp.name) / 'gone git'
        target.mkdir()
        link = self.root / '.git'
        try:
            if sys.platform == 'win32':
                import _winapi
                _winapi.CreateJunction(str(target), str(link))
            else:
                os.symlink(target, link, target_is_directory=True)
        except OSError as error:
            self.skipTest('cannot make a directory link here: %s' % error)
        self.addCleanup(lambda: os.path.lexists(link) and (os.rmdir if sys.platform == 'win32' else os.unlink)(link))
        target.rmdir()
        self.assertFalse(link.exists())
        self.assertTrue(os.path.lexists(link))
        self.assertEqual(self.query(), ('UNDERTALE', 'Unofficial port - source build - Old 3DS'))
        self.env['CTRPORT_SMDH_SOURCE'] = 'abc1234'
        self.assertEqual(self.query(model='n3ds'), ('UNDERTALE', 'Unofficial port - source build - New 3DS'))

    def test_lab_label_and_commit_follow_incremental_changes(self):
        first = self.commit()
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'stage73'
        self.assertEqual(self.query(), ('UNDERTALE', 'Unofficial port - stage73 ' + first + ' - Old 3DS'))
        (self.root / 'VERSION').write_text('1.0.0\n')
        self.assertEqual(self.query()[1], 'Unofficial port - stage73 ' + first + '-dirty - Old 3DS')
        second = self.commit()
        self.assertNotEqual(first, second)
        self.assertEqual(self.query()[1], 'Unofficial port - stage73 ' + second + ' - Old 3DS')
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'cand27'
        self.assertEqual(self.query('undertale', 'n3ds'), ('UNDERTALE', 'Unofficial port - cand27 ' + second + ' - New 3DS'))

    def foreign_repository(self):
        foreign = Path(self.temp.name) / 'foreign repository'
        foreign.mkdir()
        (foreign / 'invented.txt').write_text('Foreign fixture; no game files.\n')
        self.command(['git', 'init', '-q'], cwd=foreign)
        self.command(['git', 'add', '.'], cwd=foreign)
        self.command(['git', '-c', 'user.name=Fixture', '-c', 'user.email=fixture@example.invalid',
                      '-c', 'commit.gpgsign=false', 'commit', '-qm', 'Foreign fixture'], cwd=foreign)
        return foreign

    def test_local_git_directory_or_file_ignores_foreign_repository_overrides(self):
        commit = self.commit()
        foreign = self.foreign_repository()
        self.env.update(GIT_DIR=str(foreign / '.git'), GIT_WORK_TREE=str(foreign),
                        GIT_COMMON_DIR=str(foreign / '.git'),
                        GIT_INDEX_FILE=str(foreign / '.git/index'),
                        GIT_OBJECT_DIRECTORY=str(foreign / '.git/objects'),
                        GIT_ALTERNATE_OBJECT_DIRECTORIES=str(foreign / '.git/objects'),
                        CTRPORT_SMDH_BUILD_TAG='stage73')
        for marker in ('directory', 'file'):
            if marker == 'file':
                metadata = Path(self.temp.name) / 'local metadata'
                shutil.move(self.root / '.git', metadata)
                (self.root / '.git').write_text('gitdir: ' + metadata.as_posix() + '\n')
            with self.subTest(marker=marker):
                self.assertEqual(self.query()[1], 'Unofficial port - stage73 ' + commit + ' - Old 3DS')
                self.assertEqual(self.env['GIT_DIR'], str(foreign / '.git'))

    def test_exact_tag_auto_detection_and_lab_fallback(self):
        commit = self.commit()
        self.assertEqual(self.query(), ('UNDERTALE', 'Unofficial port - source build ' + commit + ' - Old 3DS'))
        self.assertEqual(self.query('deltarune', 'n3ds'),
                         ('DELTARUNE', 'Unofficial port - source build ' + commit + ' - New 3DS'))
        self.git('tag', 'stage73')
        self.assertEqual(self.query()[1], 'Unofficial port - stage73 ' + commit + ' - Old 3DS')
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'cand27'
        self.assertEqual(self.query()[1], 'Unofficial port - cand27 ' + commit + ' - Old 3DS')

    def test_rejects_overflow_and_injected_labels(self):
        self.commit()
        for label in ('other', 'stage73;bad', 'stage73\n', 'stage' + '1' * 110):
            with self.subTest(label=label):
                self.env['CTRPORT_SMDH_BUILD_TAG'] = label
                self.assertNotEqual(self.query(check=False).returncode, 0)
        # The publisher holds 63 characters: "Unofficial port - " + label + " " + commit + " - New 3DS".
        longest = 'stage1' + 'a' * (63 - len('Unofficial port -  1234567 - New 3DS') - 6)
        self.env['CTRPORT_SMDH_BUILD_TAG'] = longest
        self.assertEqual(len(self.query('undertale', 'n3ds')[1]), 63)
        self.env['CTRPORT_SMDH_BUILD_TAG'] = longest + 'a'
        failed = self.query('undertale', 'n3ds', check=False)
        self.assertNotEqual(failed.returncode, 0)
        self.assertIn('publisher exceeds 63 characters', failed.stdout + failed.stderr)

    def test_build_rules_keep_titles_icons_author_and_refresh_both_formats(self):
        text = (ROOT / 'platform/3ds/CMakeLists.txt').read_text()
        self.assertIn('set(APP_NAME "UNDERTALE")', text)
        self.assertIn('set(APP_NAME "deltarune-3ds (unofficial)")', text)
        # The publisher line is smdh.cmake's own (release handle or source identity).
        self.assertNotIn('APP_AUTHOR', text)
        self.assertNotIn('Community contributors', text)
        self.assertIn('assets/icon-${GAME_DIR_NAME}-${CTRPORT_TARGET}.png', text)
        self.assertNotIn('GameMaker runner (Butterscotch)', text)
        self.assertIn('add_dependencies(ctrport_3dsx legal_texts ctrport_smdh)', text)
        self.assertIn('add_dependencies(cia legal_texts ctrport_cia_icon)', text)

    @unittest.skipUnless(shutil.which('smdhtool'), 'Native SMDH packaging tool')
    def test_real_smdh_preserves_icon_and_refreshes_without_reconfigure(self):
        commit = self.commit()
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'stage73'
        out = Path(self.temp.name) / 'metadata.smdh'
        icon = ROOT / 'platform/3ds/assets/icon-undertale-o3ds.png'
        args = ['cmake', '-DROOT=' + str(self.root), '-DGAME=undertale', '-DMODEL=o3ds',
                '-DGIT_EXECUTABLE=' + shutil.which('git'), '-DMODE=3dsx',
                '-DTOOL=' + shutil.which('smdhtool'), '-DNAME=UNDERTALE',
                '-DICON=' + str(icon), '-DOUT=' + str(out), '-P', SCRIPT]
        self.command(args)
        raw = out.read_bytes()
        self.assertEqual(raw[:4], b'SMDH')
        def title(data, offset, length):
            return data[offset:offset+length].decode('utf-16le').split('\0')[0]
        self.assertEqual(title(raw, 8, 128), 'UNDERTALE')
        self.assertEqual(title(raw, 136, 256), 'stage73 ' + commit + ' (o3ds/o2ds)')
        self.assertEqual(title(raw, 392, 128), 'Unofficial port - stage73 ' + commit + ' - Old 3DS')
        before = out.stat().st_mtime_ns
        self.command(args)
        self.assertEqual(out.stat().st_mtime_ns, before)
        self.env['CTRPORT_SMDH_BUILD_TAG'] = 'cand27'
        self.command(args)
        changed = out.read_bytes()
        self.assertEqual(title(changed, 136, 256), 'cand27 ' + commit + ' (o3ds/o2ds)')
        self.assertEqual(title(changed, 392, 128), 'Unofficial port - cand27 ' + commit + ' - Old 3DS')
        self.assertEqual(raw[0x2008:], changed[0x2008:])
        # Corrupt output must be repaired even if inputs still match the stamp.
        out.write_bytes(b'broken')
        self.command(args)
        self.assertEqual(out.read_bytes(), changed)

    @unittest.skipUnless(shutil.which('smdhtool') and shutil.which('bannertool'),
                         'Native tools for both SMDH formats')
    def test_real_release_smdh_english_publisher_in_both_formats(self):
        self.env['CTRPORT_SMDH_RELEASE'] = '1'
        # The products this tree releases, from its export manifests (not from the inputs under test): the monorepo
        # has manifest-ut.txt and manifest-dr.txt, the public UNDERTALE source export manifest-ut.txt only. Each
        # product's icons must then be there: a missing one fails, it never drops the product.
        games = [g for g, m in (('undertale', 'ut'), ('deltarune', 'dr'))
                 if (ROOT / ('tools/release/manifest-%s.txt' % m)).is_file()]
        self.assertIn('undertale', games)
        for game in games:
            for model in ('o3ds', 'n3ds'):
                icon = ROOT / ('platform/3ds/assets/icon-%s-%s.png' % (game, model))
                self.assertTrue(icon.is_file(), 'release product %s has no %s icon %s' % (game, model, icon))
            for model, label in (('o3ds', 'Old 3DS'), ('n3ds', 'New 3DS')):
                for mode, tool in (('3dsx', 'smdhtool'), ('cia', 'bannertool')):
                    with self.subTest(game=game, model=model, mode=mode):
                        out = Path(self.temp.name) / (game + model + mode + '.smdh')
                        self.command(['cmake', '-DROOT=' + str(self.root), '-DGAME=' + game,
                            '-DMODEL=' + model, '-DMODE=' + mode, '-DTOOL=' + shutil.which(tool),
                            '-DNAME=' + game.upper(), '-DICON=' + str(ROOT /
                                ('platform/3ds/assets/icon-' + game + '-' + model + '.png')),
                            '-DFLAGS=visible,allow3d,recordusage', '-DOUT=' + str(out), '-P', SCRIPT])
                        raw = out.read_bytes()
                        self.assertEqual(raw[:4], b'SMDH')
                        english = raw[8 + 512:8 + 1024]
                        fields = [english[start:end].decode('utf-16le').split('\0')[0]
                                  for start, end in ((0, 128), (128, 384), (384, 512))]
                        publisher = ('3lit3hax - Unofficial port' if game == 'undertale' else
                            'Unofficial port - v' + (self.root/'VERSION').read_text().strip() + ' - ' + label)
                        description = game.upper()
                        if mode == '3dsx':
                            description = ('v' + (self.root/'VERSION').read_text().strip() + ' ' +
                                ('(o3ds/o2ds)' if model == 'o3ds' else '(n3ds/n2ds)'))
                        self.assertEqual(fields, [game.upper(), description, publisher])


if __name__ == '__main__':
    unittest.main()
