"""Synthetic archive/policy regression tests. No owned game input is used."""
import importlib.util
import codecs
import hashlib
import json
import os
import re
import shutil
import subprocess
from pathlib import Path
import tempfile
import unittest
import zipfile
import sys
import contextlib
import io
from unittest import mock

sys.dont_write_bytecode = True

spec = importlib.util.spec_from_file_location('check_release', Path(__file__).with_name('check_release.py'))
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)

# Every text encoding export_scrub admits, with and without a byte order mark.
ADMITTED_ENCODINGS = ('utf-8', 'utf-8-sig', 'utf-16', 'utf-16-le', 'utf-16-be', 'utf-32', 'utf-32-le', 'utf-32-be')


def copy_undertale_packaging_fixture(root, destination):
    """Stage the UNDERTALE manifest's members (mapped sources at their member paths) for packaging tests."""
    names, _, mapped = gate.read_manifest(root / 'tools/release/manifest-ut.txt')
    for name in sorted(names):
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(root / mapped.get(name, name), target)
    return destination


@contextlib.contextmanager
def aot_prepare(directory):
    """tools/aot/prepare.py loaded by path, and 'prepare' only inside the block. In one pytest process over every
    tool, tools/audio/prepare.py can already be sys.modules['prepare'] or come first on sys.path, so a bare import may
    not be this file. sys.modules and sys.path are put back afterwards."""
    missing = object()
    old = sys.modules.get('prepare', missing)
    saved_path = tuple(sys.path)  # stored once, as a tuple: import_closure accepts its write-back below
    spec = importlib.util.spec_from_file_location('prepare', Path(directory) / 'prepare.py')
    module = importlib.util.module_from_spec(spec)
    sys.modules['prepare'] = module
    try:
        spec.loader.exec_module(module)
        yield module
    finally:
        sys.path[:] = saved_path
        if old is missing:
            sys.modules.pop('prepare', None)
        else:
            sys.modules['prepare'] = old


class ReleaseGateTests(unittest.TestCase):
    def policy_entries(self, entries):
        manifests = [gate.ROOT / 'tools/release' / ('manifest-' + short + '.txt') for short in ('ut', 'dr')]
        present = [path for path in manifests if path.is_file()]
        if not present:
            self.skipTest('This source export does not include a source manifest')
        if len(present) == len(manifests):
            return entries  # The complete source tree checks every policy revision.
        members = {line.strip() for line in present[0].read_text(encoding='utf-8').splitlines()
                   if line.strip() and not line.lstrip().startswith('#')}
        selected = []
        for entry in entries:
            if entry['member'] in members:
                selected.append(entry)  # Missing declared files must still fail on read.
            else:
                with self.subTest(policy_member=entry['member']):
                    self.skipTest('Policy member is not part of this product export')
        return selected

    def test_product_selects_its_own_default_manifest(self):
        self.assertEqual(gate.export_product(None, None), ('tools/release/manifest-ut.txt', 'undertale'))
        for game, short in (('undertale', 'ut'), ('deltarune', 'dr')):
            manifest = 'tools/release/manifest-' + short + '.txt'
            self.assertEqual(gate.export_product(None, game), (manifest, game))
            self.assertEqual(gate.export_product(manifest, None), (manifest, game))
            self.assertEqual(gate.export_product(manifest, game), (manifest, game))
            other = 'deltarune' if game == 'undertale' else 'undertale'
            with self.assertRaisesRegex(ValueError, 'conflicts with'):
                gate.export_product(manifest, other)
            self.assertEqual(gate.export_product('custom.txt', game), ('custom.txt', game))
        with self.assertRaisesRegex(ValueError, 'custom manifest needs --game'):
            gate.export_product('custom.txt', None)

    def test_game_only_cli_checks_the_matching_manifest_closure(self):
        for game, short in (('undertale', 'ut'), ('deltarune', 'dr')):
            with self.subTest(game=game), tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
                root = Path(directory)
                manifest = root / ('tools/release/manifest-' + short + '.txt')
                manifest.parent.mkdir(parents=True)
                manifest.write_text('LICENSE\n')
                with mock.patch.object(gate, 'ROOT', root), \
                     mock.patch.object(sys, 'argv', ['check_release.py', '--game', game]), \
                     mock.patch.object(gate, 'read_manifest', return_value=(['LICENSE'], {}, {})) as reader, \
                     mock.patch.object(gate.import_closure, 'Repository'), \
                     mock.patch.object(gate.import_closure, 'check', return_value={'missing': []}) as closure, \
                     mock.patch.object(gate.generate_notices, 'generate', side_effect=ValueError('stop after closure')), \
                     contextlib.redirect_stderr(io.StringIO()):
                    self.assertEqual(gate.main(), 2)
                reader.assert_called_once_with(manifest)
                self.assertEqual(closure.call_args.args[1:], ({'LICENSE'}, game))
                self.assertEqual(list((root / 'scratch').iterdir()), [])

    def test_release_refuses_stale_notices_before_creating_archive(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            (root / 'THIRD_PARTY_NOTICES').write_text('stale')
            (root / 'manifest-ut.txt').write_text('THIRD_PARTY_NOTICES\n')
            stderr = io.StringIO()
            with mock.patch.object(gate, 'ROOT', root), \
                 mock.patch.object(sys, 'argv', ['check_release.py', '--manifest', 'manifest-ut.txt']), \
                 mock.patch.object(gate, 'read_manifest', return_value=(['THIRD_PARTY_NOTICES'], {}, {})), \
                 mock.patch.object(gate.import_closure, 'Repository'), \
                 mock.patch.object(gate.import_closure, 'check', return_value={'missing': []}), \
                 mock.patch.object(gate.generate_notices, 'generate', return_value='current'), \
                 contextlib.redirect_stderr(stderr):
                self.assertEqual(gate.main(), 2)
            self.assertIn('THIRD_PARTY_NOTICES is stale', stderr.getvalue())
            self.assertEqual(list((root / 'scratch').iterdir()), [])

    def test_git_status_timeout_leaves_export_name_available_for_retry(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            manifest, policy = root / 'manifest-ut.txt', root / 'policy.json'
            manifest.write_bytes(b'LICENSE\n')
            policy.write_bytes(b'{"decision":"fixture","entries":[]}')
            export = dict(manifest=manifest, names=['LICENSE'], tracked={}, sources={}, closure={},
                          files={'LICENSE': b'fixture license\n'}, preimages={}, fronts=set())
            status_command = ['git', 'status', '--porcelain', '--untracked-files=no']
            delayed = True

            def git(command, **kwargs):
                if command == status_command:
                    self.assertEqual(kwargs['timeout'], 600)
                    if delayed:
                        raise subprocess.TimeoutExpired(command, kwargs['timeout'])
                    return b' M tracked.c\n'
                self.assertEqual(command, ['git', 'rev-parse', 'HEAD'])
                return b'0123456789\n'

            stderr = io.StringIO()
            argv = ['--manifest', manifest.name, '--identifier-policy', policy.name, '--asset-policy', policy.name,
                    '--output', 'retry', '--export-tree']
            with mock.patch.object(gate, 'ROOT', root), mock.patch.object(gate, 'data_hashes', return_value=[]), \
                 mock.patch.object(gate, 'assemble_export_files', return_value=export), \
                 mock.patch.object(gate, 'read_identifier_policy', return_value=json.loads(policy.read_bytes())), \
                 mock.patch.object(gate, 'read_asset_policy', return_value={'decision': 'fixture', 'entries': []}), \
                 mock.patch.object(subprocess, 'check_output', side_effect=git), \
                 contextlib.redirect_stderr(stderr), contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(gate.main(argv), 2)
                self.assertIn("'git status --porcelain --untracked-files=no' timed out after 600 s", stderr.getvalue())
                self.assertIn('Retry when Git and the checkout drive are responsive', stderr.getvalue())
                self.assertEqual(list((root / 'scratch').iterdir()), [])
                delayed = False
                self.assertEqual(gate.main(argv), 0)
                self.assertEqual(json.loads((root / 'scratch/retry.json').read_bytes())['tracked_changes'], [' M tracked.c'])

    def test_exported_test_source_passes_the_source_guard(self):
        import export_scrub

        source = Path(__file__)
        export_scrub.refuse_sources({source.name: source.read_bytes()}, {})

    def test_misplaced_markers_and_unmarked_fronts_refused_before_zip_or_tree_exists(self):
        tag = 'HAND' + 'PORT'
        implementation, body = 'hand', 'code'
        marker = f'// {tag}: fixture\n'
        marker_plus_nul = b'int f(void) { return 1; }\n' + marker.encode('utf-8') + b'\0'
        # Each below a first line of code: a marked block, never a whole-file hand port.
        variants = tuple('int fixture;\n' + v for v in (
            marker, f'//{tag}: fixture', f'/* {tag}: fixture */',
            f'# {tag}: fixture', f'//  {tag}: fixture',
            f'// {tag} : fixture', f'//\t{tag}: fixture',
            '// hAnD-' + 'pOrT: fixture', '// hand\n// ' + 'port: fixture',
            f'This fixture is run as {implementation} {body}.', f'run as  {implementation} {body}',
            f'run as\n{implementation} {body}', f'run as\r\n// {implementation} {body}',
            f'run as {implementation}\n * {body}', f'RuN\tAs {implementation}\n# {body.upper()}',
        )) + ('// hand\n// ' + 'port: split across the first line', f'run as\n{implementation} {body}')
        fixtures = [
            ('replacement.c', 'old/z_trailfront.c', b'int fixture;\n'),
            ('replacement.c', 'old/Z_WRITERFIRST.C', b'int fixture;\n'),
            ('z_writerfront.c', 'z_writerfront.c', b'int fixture;\n' + marker.encode('utf-8')),
            # A second marker below a valid first line: no extent is defined for it either.
            ('z_stripfront.c', 'z_stripfront.c', (marker + 'int fixture;\n' + marker).encode('utf-8')),
            ('second.c', 'second.c',
             (marker + f'int fixture;\n/* run as {implementation} {body} */\n').encode('utf-16')),
            ('unknown.txt', 'unknown.txt', b'prefix\x81\xff'),
            ('invalid.c', 'invalid.c', b'\xff\xfe\xff'),
            ('source-with-nul.c', 'source-with-nul.c', marker_plus_nul),
            ('invalid.png', 'invalid.png', b'\xffmalformed'),
            ('opaque.png', 'opaque.png', b'\x89PNG\r\n\x1a\n' + marker.encode('utf-32-be')),
        ]
        fixtures.extend(('source.txt', 'source.txt', v.encode('utf-8')) for v in variants)
        fixtures.extend(('source.txt', 'source.txt', v.encode(encoding))
                        for v in (variants[0], variants[-3])
                        for encoding in ('utf-8-sig', 'utf-16', 'utf-16-le', 'utf-16-be',
                                         'utf-32', 'utf-32-le', 'utf-32-be'))
        fixtures.extend((f'other/{name}', f'other/{name}', b'int fixture;\n') for name in (
            'z_dodgefront.c', 'z_textfront.c', 'z_itemfront.c', 'z_writerfront.c', 'z_trailfront.c', 'z_writerfirst.c',
            'z_stripfront.c',
            'z_asgstep.c', 'z_g95burst.inc',
        ))
        for member, source, data in fixtures:
            with self.subTest(member=member, source=source, data=data), \
                    tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
                root = Path(directory)
                notices = 'Current notices\n'
                (root / 'THIRD_PARTY_NOTICES').write_bytes(notices.encode())
                manifest = root / 'manifest-ut.txt'
                manifest.write_text(member + '\n')
                path = root / source
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
                stderr = io.StringIO()
                mapped = {} if source == member else {member: source}
                with mock.patch.object(gate, 'ROOT', root), \
                     mock.patch.object(gate, 'read_manifest', return_value=([member], {}, mapped)), \
                     mock.patch.object(gate.import_closure, 'Repository'), \
                     mock.patch.object(gate.import_closure, 'check', return_value={'missing': []}), \
                     mock.patch.object(gate.generate_notices, 'generate', return_value=notices), \
                     contextlib.redirect_stderr(stderr):
                    self.assertEqual(gate.main(['--manifest', manifest.name, '--export-tree']), 2)
                self.assertIn('Public export refused source: ' + member, stderr.getvalue())
                self.assertIn(source, stderr.getvalue())
                self.assertEqual(list((root / 'scratch').iterdir()), [])

    def fixture_export(self, root, files, policy, output='fixture', extra=()):
        """main() --export-tree over a synthetic UNDERTALE manifest of files ({member: bytes}, written under root)
        through the real assembly, scrub, scans and hand-port rules (policy: release_source.POLICY, copied in); only
        the manifest reader, the input closure, the notices, the data hashes, the two approval policies (empty) and
        Git's status are stubbed. Returns (exit code, stderr, the report or None)."""
        notices = 'Current notices\n'
        (root / 'THIRD_PARTY_NOTICES').write_bytes(notices.encode())
        manifest = root / 'manifest-ut.txt'
        manifest.write_text(''.join(name + '\n' for name in files))
        for name, data in files.items():
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(data)
        (root / policy).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(gate.ROOT / policy, root / policy)
        approvals = root / 'approvals.json'
        approvals.write_bytes(b'{"decision":"fixture","entries":[]}')

        def git(command, **kwargs):
            return b'0123456789\n' if command == ['git', 'rev-parse', 'HEAD'] else b''

        stderr = io.StringIO()
        argv = ['--manifest', manifest.name, '--identifier-policy', approvals.name, '--asset-policy', approvals.name,
                '--output', output, '--export-tree', *extra]
        with mock.patch.object(gate, 'ROOT', root), \
             mock.patch.object(gate, 'read_manifest', return_value=(list(files), {}, {})), \
             mock.patch.object(gate.import_closure, 'Repository'), \
             mock.patch.object(gate.import_closure, 'check', return_value={'missing': []}), \
             mock.patch.object(gate.generate_notices, 'generate', return_value=notices), \
             mock.patch.object(gate, 'data_hashes', return_value=[]), \
             mock.patch.object(gate, 'read_identifier_policy', return_value=json.loads(approvals.read_bytes())), \
             mock.patch.object(gate, 'read_asset_policy', return_value={'decision': 'fixture', 'entries': []}), \
             mock.patch.object(subprocess, 'check_output', side_effect=git), \
             contextlib.redirect_stderr(stderr), contextlib.redirect_stdout(io.StringIO()):
            code = gate.main(argv)
        report = root / 'scratch' / (output + '.json')
        return code, stderr.getvalue(), json.loads(report.read_bytes()) if report.is_file() else None

    def test_public_source_descriptor_binds_the_exported_tree(self):
        """--public-source binds the descriptor to the exact export tree, the manifest being the one source list: its
        source_sha256 is release_contract.payload_digest over every exported member but the descriptor."""
        try:
            import release_source
        except ImportError:
            self.skipTest('the front rules live in the checkout\'s release_source.py')
        files = {'src/main.c': b'int main(void) { return 0; }\n', 'docs/notes.txt': b'fixture notes\n'}
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            for name in ('VERSION', 'docs/release/build-contract.json'):
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(gate.ROOT / name, root / name)
            code, stderr, _ = self.fixture_export(root, files, release_source.POLICY)
            self.assertEqual(code, 0, stderr)
            public = root / 'public'
            shutil.copytree(root / 'scratch/fixture', public)
            for args in (['init', '-q'], ['add', '-A'],
                         ['-c', 'user.name=fixture', '-c', 'user.email=fixture@example.invalid', 'commit', '-qm', 'x']):
                subprocess.run(['git', '-c', 'core.autocrlf=false', *args], cwd=public, check=True, timeout=60,
                               stdin=subprocess.DEVNULL, capture_output=True)
            code, stderr, _ = self.fixture_export(root, files, release_source.POLICY, output='bound',
                                                  extra=('--public-source', str(public)))
            self.assertEqual(code, 0, stderr)
            with zipfile.ZipFile(root / 'scratch/bound.zip') as archive:
                members = {n: archive.read(n) for n in archive.namelist() if not n.endswith('/')}
        descriptor = json.loads(members.pop(gate.release_contract.DESCRIPTOR))
        self.assertEqual(sorted(members), sorted(files))
        self.assertEqual(descriptor['source_sha256'], gate.release_contract.payload_digest(members))

    def test_undertale_export_carries_hand_ports_and_refuses_game_data_deltarune_and_the_working_name(self):
        """The public UNDERTALE source holds everything its release builds need, hand ports
        included, held to the release source policy's front rules; game data, DELTARUNE-only files and the working
        name stay refused."""
        try:
            import release_source
        except ImportError:
            self.skipTest('the hand ports\' front rules live in the checkout\'s release_source.py')
        port = 'platform/3ds/source/z_writerfront.c'
        front = (b'// HAND' + b'PORT: fixture, run in place of the game code\n'
                 b'int fixture_front(int x) { return x + 1; }\n')
        base = {'src/main.c': b'int main(void) { return 0; }\n', port: front}
        dr_only = 'tools/aot/selection/' + 'delta' + 'rune-fixture.txt'
        cmake = 'platform/3ds/CMakeLists.txt'
        cmake_text = (b'set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../engine")\n'
                      b'file(GLOB ENGINE_SOURCES "${ENGINE_DIR}/src/*.c")\n'
                      b'list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_other.c")\n'
                      b'if(CTRPORT_GAME STREQUAL "delta' b'rune")\n'
                      b'    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_other.c")\n'
                      b'endif()\n')
        # (label, extra members, exit code, the hit rule expected on the extra member (1) or the refusal message (2))
        cases = (
            ('hand port', {}, 0, None),
            ('game literal in a hand port', {port: front + b'const char *line = "Hello there";\n'}, 1, 'front-literal'),
            ('game data, binary', {'data.win': b'FORM\x08\x00\x00\x00GEN8\x00\x00\x00\x00'}, 2,
             'Public export refused source: data.win (undecodable file)'),
            ('game data, readable', {'game/data.win': b'FORM fixture\n'}, 1, 'forbidden-path'),
            ('working name', {'notes.txt': b'built by ' + b'delta' + b'tale\n'}, 1, 'internal-name'),
            ('DELTARUNE-only file', {dr_only: b'fixture\n'}, 2,
             'the UNDERTALE export refused DELTARUNE-only files: ' + dr_only),
            ('a tool naming a DELTARUNE sprite', {'tools/aot/art.py': b'NAMES = ' + b'"spr_' + b'btfight"\n'}, 2,
             'the UNDERTALE export refused DELTARUNE-only files: tools/aot/art.py'),
            # Ownership from the build itself, not from a name: CMake compiles the first file for DELTARUNE alone, and
            # names the second for DELTARUNE alone but an UNDERTALE source includes it.
            ('CMake builds it for DELTARUNE alone', {cmake: cmake_text, 'engine/src/z_other.c': b'int other;\n'}, 2,
             'the UNDERTALE export refused files the build compiles or runs for DELTARUNE alone (platform/3ds CMake): '
             'engine/src/z_other.c'),
            ('an UNDERTALE source includes it', {cmake: cmake_text, 'engine/src/z_other.c': b'int other;\n',
                                                 'engine/src/z_shared.c': b'#include "z_other.c"\n'}, 0, None),
            # A relative source argument names a file in the CMake file's own folder.
            ('CMake builds it for DELTARUNE alone, named relative',
             {cmake: b'if(CTRPORT_GAME STREQUAL "delta' b'rune")\n    target_sources(ctrport PRIVATE fixture.c)\nendif()\n',
              'platform/3ds/fixture.c': b'int fixture;\n'}, 2,
             'the UNDERTALE export refused files the build compiles or runs for DELTARUNE alone (platform/3ds CMake): '
             'platform/3ds/fixture.c'),
        )
        for label, extra, expected, detail in cases:
            with self.subTest(label), tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
                root = Path(directory)
                code, stderr, report = self.fixture_export(root, dict(base, **extra), release_source.POLICY)
                self.assertEqual(code, expected, stderr)
                if expected == 0:
                    self.assertEqual((root / 'scratch/fixture' / port).read_bytes(), front)
                    self.assertEqual(report['hits'], [])
                elif expected == 1:
                    member = next(iter(extra))
                    self.assertIn(detail, {h['rule'] for h in report['hits'] if h['member'] == member}, report['hits'])
                else:
                    self.assertIn(detail, stderr)
                    self.assertEqual(list((root / 'scratch').iterdir()), [])

    @classmethod
    def setUpClass(cls):
        (gate.ROOT / 'scratch').mkdir(exist_ok=True)

    def test_fresh_export_tree_matches_scanned_zip_and_cannot_be_reused(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            path = root / 'candidate.zip'
            with zipfile.ZipFile(path, 'w') as archive:
                archive.writestr('src/main.c', b'int main(void) { return 0; }\n')
                archive.writestr('art/logo.png', b'\x89PNG\r\n\x1a\nsynthetic')
            members, hits = gate.scan_archive(path, ['src/main.c', 'art/logo.png'], [])
            self.assertEqual(gate.export_and_scan_tree(path, root / 'export', members, []),
                             (members, hits))
            self.assertEqual((root / 'export/src/main.c').read_bytes(),
                             b'int main(void) { return 0; }\n')
            with self.assertRaises(FileExistsError):
                gate.export_and_scan_tree(path, root / 'export', members, [])

    def test_upstream_ci_and_unlicensed_backend_cannot_be_exported(self):
        for path in ('engine/.github/workflows/tests.yml', '.github/workflows/other.yml',
                     '.github/ISSUE_TEMPLATE/nested/form.md', 'engine/.github/ISSUE_TEMPLATE/form.md',
                     'engine/src/renderer/ps3gl/render.c'):
            self.assertFalse(gate.export_path_allowed(path))
        self.assertTrue(gate.export_path_allowed('platform/3ds/source/main.c'))
        self.assertTrue(gate.export_path_allowed('.github/ISSUE_TEMPLATE/bug_report.md'))

    def scan(self, payload, name='innocent.txt', hashes=()):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            archive = Path(directory) / 'candidate.zip'
            with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as output:
                output.writestr(name, payload)
            return gate.scan_archive(archive, [name], hashes)[1]

    def rules(self, payload, name='innocent.txt', hashes=()):
        return {h['rule'] for h in self.scan(payload, name, hashes)}

    def test_clean_source_archive(self):
        self.assertEqual(self.scan(b'int main(void) { return 0; }\n'), [])

    def test_renamed_and_prefixed_game_data(self):
        for prefix in (b'', b'prefix'):
            self.assertIn('game-container', self.rules(prefix + b'FORM\x10\0\0\0GEN8payload'))
        self.assertIn('media-or-output-signature', self.rules(b'OggS\x00payload'))

    def test_known_data_hash_in_every_admitted_encoding_and_whole_member(self):
        import hashlib
        h = hashlib.sha256(b'synthetic game').hexdigest()
        payloads = [h.upper().encode(), bytes.fromhex(h), b'"' + h[:20].encode() + b'" "' + h[20:].encode() + b'"']
        payloads += [prefix + h.encode(encoding) for encoding in ADMITTED_ENCODINGS for prefix in (b'', b'#')]
        for payload in payloads:
            self.assertIn('known-data-sha256', self.rules(payload, hashes=[h]))
        self.assertIn('known-data-file', self.rules(b'synthetic game', hashes=[h]))

    def test_game_identifiers_in_payload_and_path(self):
        identifier = 'gml_Script_synthetic_probe'
        for encoding in ADMITTED_ENCODINGS:
            for prefix in (b'', b'#', b'#-', b'#-#'):
                with self.subTest(encoding=encoding, prefix=prefix):
                    payload = prefix + identifier.encode(encoding)
                    self.assertIn('flagged-game-names', self.rules(payload))
        self.assertIn('flagged-game-names', self.rules(b'content', name='room_synthetic.txt'))
        findings = self.scan(b'mus_caseA mus_casea')
        self.assertEqual(findings[0]['evidence']['names'], ['mus_caseA', 'mus_casea'])
        # Each admitted wide encoding is decoded as text: an ideographic space (U+3000) before a name is a boundary,
        # though its bytes with NULs dropped are an ASCII digit.
        for encoding, bom in (('utf-16-le', codecs.BOM_UTF16_LE), ('utf-16-be', codecs.BOM_UTF16_BE),
                              ('utf-32-le', codecs.BOM_UTF32_LE), ('utf-32-be', codecs.BOM_UTF32_BE)):
            for mark in (b'', bom):
                findings = self.scan(mark + ('/* \u3000' + identifier + ' */').encode(encoding))
                self.assertIn(identifier, findings[0]['evidence']['names'], encoding)
        # String literals as a compiler joins them: splices first, comments as spaces, then adjacent literals.
        for spliced in (b'k = "gml_Script_" "synthetic_probe";', b'k = "gml_Script_"\n    "synthetic_probe"',
                        b"k = ('gml_Script_' 'synthetic_probe')", b'#define K gml_Script_\\\nsynthetic_probe',
                        b'k = "gml_Script_" /* join */ "synthetic_probe";',
                        b'k = "gml_Script_" // join\n "synthetic_probe";',
                        b'k = "gml_Script_" \\\n    "synthetic_probe";',
                        b'k = {"http://x", "gml_Script_" "synthetic_probe"};'):
            findings = self.scan(spliced)
            self.assertIn(identifier, findings[0]['evidence']['names'], spliced)

    def test_working_name_only_in_the_old_sd_names(self):
        word = 'delta' + 'tale'
        for payload in (word, word.upper() + '_RENDER_TIMING', 'see ' + word + '-3ds', word.title() + ' builder'):
            for encoding in ADMITTED_ENCODINGS:
                self.assertIn('internal-name', self.rules(payload.encode(encoding)))
        self.assertIn('internal-name', self.rules(b'content', name='docs/' + word + '.md'))
        for payload in ('"sdmc:/3ds/' + word + '"', '"' + word + '.ini";', 'settings.ini there is ' + word + '.ini.'):
            self.assertEqual(self.rules(payload.encode()), set())
        findings = self.scan('\n'.join(('a', word, 'b', word.upper() + '.ini2', '')).encode())
        self.assertEqual(findings[0]['evidence'], {'count': 2, 'lines': [2, 4]})

    def test_opaque_containers_and_large_embedded_blobs(self):
        self.assertIn('nested-container', self.rules(b'PK\x03\x04hidden'))
        self.assertIn('nested-container', self.rules(b'opaque', name='renamed.tar'))
        self.assertIn('large-binary', self.rules(b'\0' * gate.LARGE_BINARY))
        self.assertIn('embedded-blob', self.rules(b'0x01, ' * 4096))
        self.assertIn('embedded-blob', self.rules(b'A' * 8192))

    def test_media_assets_and_shader_names_are_review_hits(self):
        font = b'OTTO\x00\x01\x00\x10\x00\x00\x00\x00' + bytes(16)
        for payload in (b'\x89PNG\r\n\x1a\nsynthetic', b'RIFF\x20\0\0\0WAVE', font, b'3DSX\x20\0'):
            self.assertIn('media-or-output-signature', self.rules(payload))
        self.assertIn('flagged-game-names', self.rules(b'shd_synthetic_probe'))
        self.assertEqual(self.rules(b'BOTTOM_SCREEN checks RIFF and produces a 3DSX'), set())

    def test_forbidden_outputs_and_unsafe_paths(self):
        for name in ('credits.txt', 'renamed.ogg', 'cache/file.txt', 'aot_gen_0.c'):
            self.assertTrue(self.scan(b'x', name))
        for name in ('../outside', '/absolute', 'C:/outside', 'a\\b', 'a/./b', '*.c', 'a//b'):
            self.assertFalse(gate.safe_name(name))

    def test_archive_members_must_equal_manifest(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            path = Path(directory) / 'bad.zip'
            with zipfile.ZipFile(path, 'w') as archive:
                archive.writestr('surprise.txt', b'content')
            with self.assertRaisesRegex(ValueError, 'differ from manifest'):
                gate.scan_archive(path, ['expected.txt'], [])

    def test_d2_table_needs_its_header_and_approves_only_its_listed_names(self):
        name = 'tools/aot/selection/test.txt'
        data = b'# names only\nroot gml_Script_synthetic_probe\n'
        policy = dict(entries=[dict(member=name, **{'class': 'aot-selection'}, justification='Synthetic.',
                                    names=['gml_Script_synthetic_probe'])])
        member = dict(path=name)
        media = dict(member=name, rule='game-container', evidence='synthetic')
        hits = gate.inspect_member(name, data, [])
        remaining, allowed = gate.apply_identifier_policy(hits + [media], [member], policy, lambda _: data)
        self.assertEqual(remaining, [media])
        self.assertEqual(allowed[0]['identifier_class'], 'aot-selection')
        # An edit that adds no flagged name needs no policy change.
        edited = data + b'# a reordered comment\n'
        self.assertEqual(gate.apply_identifier_policy(gate.inspect_member(name, edited, []), [member], policy,
                                                      lambda _: edited)[0], [])
        # A new name, a missing header or a moved table still fails.
        grown = data + b'root gml_Script_unapproved_probe\n'
        remaining, allowed = gate.apply_identifier_policy(gate.inspect_member(name, grown, []), [member], policy,
                                                          lambda _: grown)
        self.assertEqual([h['evidence'] for h in remaining], [{'count': 1, 'names': ['gml_Script_unapproved_probe']}])
        self.assertEqual(allowed, [])
        headless = data.replace(b'names only', b'no header')
        hits = gate.inspect_member(name, headless, [])
        remaining, _ = gate.apply_identifier_policy(hits, [member], policy, lambda _: headless)
        self.assertEqual([h['rule'] for h in remaining], ['identifier-table-header'])
        # The header is needed whether or not the table still has names.
        self.assertEqual(gate.apply_identifier_policy([], [member], policy, lambda _: b'{}\n'),
                         ([dict(member=name, rule='identifier-table-header',
                                evidence="a names-only table needs 'names only' in its first 2,048 characters")], []))
        moved = gate.inspect_member('other.txt', data, [])
        self.assertEqual(gate.apply_identifier_policy(moved, [dict(path='other.txt')], policy, lambda _: data),
                         (moved, []))

    def test_checked_in_d2_entries_have_headers_and_approve_every_name(self):
        """Every entry's file, as an archive carries it, holds only flagged names and data digests its entry allows:
        the gate applied to every build. A new name must be added to its entry. A composed source
        ships as composed_source.project_member gives it (the export carries the projector)."""
        import composed_source

        policy = gate.read_identifier_policy(gate.ROOT / gate.IDENTIFIER_POLICY)
        hashes = gate.data_hashes()
        unapproved = []
        for entry in self.policy_entries(policy['entries']):
            member = entry['member']
            data = (gate.ROOT / member).read_bytes()
            if member in composed_source.SOURCES:
                data = composed_source.project_member(member, data)
            hits = [h for h in gate.inspect_member(member, data, hashes)
                    if h['rule'] in ('flagged-game-names', 'known-data-sha256')]
            remaining, _ = gate.apply_identifier_policy(hits, [dict(path=member)], policy, lambda _: data)
            unapproved += ['%s (%s): %s' % (member, entry['class'], h['evidence']) for h in remaining]
        self.assertEqual(unapproved, [], 'Add each new name to its entry\'s "names" in %s (sorted, as the scanner '
                         'orders them) and list it for review; a table class also needs '
                         '"names only" in its first 2,048 characters.' % gate.IDENTIFIER_POLICY)

    def test_reviewed_source_approves_names_not_bytes(self):
        name = 'src/adapter.c'
        data = b'const char *key = "obj_fixture_lookup";\nconst char *other = "obj_fixture_other";\n'
        policy = dict(entries=[dict(member=name, **{'class': 'engine-lookups'}, justification='Synthetic.',
                                    names=['obj_fixture_lookup', 'obj_fixture_other'])])
        member = dict(path=name)
        for edited in (data, data + b'// an edit with no new name\n', data.split(b'\n')[0] + b'\n'):
            hits = gate.inspect_member(name, edited, [])
            remaining, approved = gate.apply_identifier_policy(hits, [member], policy, lambda _: edited)
            self.assertEqual((remaining, len(approved)), ([], 1))
        edited = data + b'obj_another_fixture\n'
        remaining, approved = gate.apply_identifier_policy(gate.inspect_member(name, edited, []), [member], policy,
                                                           lambda _: edited)
        self.assertEqual([(h['rule'], h['evidence']) for h in remaining],
                         [('flagged-game-names', {'count': 1, 'names': ['obj_another_fixture']})])
        self.assertEqual(approved, [])
        # Names approve only their own class's rules: a data digest is never a lookup's approval.
        digest = hashlib.sha256(b'synthetic game').hexdigest()
        hashed = gate.inspect_member(name, data + digest.encode(), [digest])
        remaining, _ = gate.apply_identifier_policy(hashed, [member], dict(entries=[dict(
            policy['entries'][0], names=sorted(policy['entries'][0]['names'] + [digest], key=gate.item_order))]),
            lambda _: data)
        self.assertEqual([h['rule'] for h in remaining], ['known-data-sha256'])

    def carried(self, policy, entries):
        return (json.dumps(dict(policy, entries=entries), indent=2) + '\n').encode()

    def test_policy_file_must_be_exactly_its_shipped_members_approved_names(self):
        lookup, absent = 'src/lookup.c', 'src/absent.c'
        policy = dict(schema=2, decision='names only', entries=[
            dict(member=lookup, **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_kept_fixture', 'obj_stale_fixture']),
            dict(member=absent, **{'class': 'engine-lookups'}, justification='Synthetic.', names=['obj_gone_fixture']),
        ])
        source = b'"obj_kept_fixture"\n'
        exact = dict(member=lookup, names=['obj_kept_fixture'], **{'class': 'engine-lookups'})
        members = [dict(path=lookup), dict(path=gate.IDENTIFIER_POLICY)]
        cases = {  # the carried entries: (names left unapproved in the policy file, mismatch)
            'exact': ([exact], (None, False)),
            'missing row': ([], (None, True)),
            'stale name kept': ([policy['entries'][0]], (['obj_kept_fixture', 'obj_stale_fixture'], True)),
            'absent member': ([exact, policy['entries'][1]], (['obj_gone_fixture', 'obj_kept_fixture'], True)),
            'review prose': ([dict(exact, justification='Synthetic.')], (['obj_kept_fixture'], True)),
            'duplicate entry': ([exact, exact], (['obj_kept_fixture'], True)),
        }
        for case, (entries, (names, mismatch)) in cases.items():
            with self.subTest(case=case):
                files = {lookup: source, gate.IDENTIFIER_POLICY: self.carried(policy, entries)}
                hits = [h for name, data in files.items() for h in gate.inspect_member(name, data, [])]
                remaining, approved = gate.apply_identifier_policy(hits, members, policy, files.__getitem__)
                self.assertEqual([(h['member'], h['rule']) for h in remaining],
                                 [(gate.IDENTIFIER_POLICY, 'flagged-game-names')] * bool(names)
                                 + [(gate.IDENTIFIER_POLICY, 'identifier-policy-mismatch')] * mismatch)
                if names:
                    self.assertEqual(remaining[0]['evidence']['names'], names)
                self.assertEqual([h['member'] for h in approved],
                                 [lookup] + [gate.IDENTIFIER_POLICY] * (case == 'exact'))
        # The release source archive adds publisher members after the export's policy was made: the check covers the
        # export's own members only.
        publisher = 'src/publisher.c'
        policy['entries'].append(dict(member=publisher, **{'class': 'engine-lookups'}, justification='Synthetic.',
                                      names=['obj_publisher_fixture']))
        files = {lookup: source, publisher: b'"obj_publisher_fixture"\n',
                 gate.IDENTIFIER_POLICY: self.carried(policy, [exact])}
        hits = [h for name, data in files.items() for h in gate.inspect_member(name, data, [])]
        everything = [dict(path=name) for name in files]
        self.assertEqual(gate.apply_identifier_policy(hits, everything, policy, files.__getitem__,
                                                      exported=[lookup, gate.IDENTIFIER_POLICY])[0], [])
        self.assertIn('identifier-policy-mismatch', [h['rule'] for h in gate.apply_identifier_policy(
            hits, everything, policy, files.__getitem__)[0]])

    def test_export_policy_lists_exactly_the_approved_names_each_member_carries(self):
        policy = dict(schema=2, decision='names only', entries=[
            dict(member='src/lookup.c', **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_kept_fixture', 'obj_stale_fixture']),
            dict(member='src/empty.c', **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_retired_fixture']),
            dict(member='src/absent.c', **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_gone_fixture'])])
        files = {gate.IDENTIFIER_POLICY: self.carried(policy, policy['entries']),
                 'src/lookup.c': b'"obj_kept_fixture"\n', 'src/empty.c': b''}
        exported = gate.export_identifier_policy(files, [])
        self.assertEqual(exported, self.carried(policy, [dict(member='src/lookup.c', **{'class': 'engine-lookups'},
                                                              names=['obj_kept_fixture'])]))
        self.assertEqual(gate.parse_identifier_policy(exported)['entries'][0]['names'], ['obj_kept_fixture'])
        self.assertEqual(gate.export_identifier_policy(dict(files, **{gate.IDENTIFIER_POLICY: exported}), []),
                         exported)
        # A policy justifies every entry (the source) or none (an export), never some.
        unjustified = {key: value for key, value in policy['entries'][1].items() if key != 'justification'}
        mixed = dict(policy, entries=[policy['entries'][0], unjustified])
        with self.assertRaisesRegex(ValueError, 'all carry a justification'):
            gate.parse_identifier_policy(self.carried(mixed, mixed['entries']))

    def test_exported_policy_carries_no_review_prose(self):
        """Each product's exported policy lists only member, class and names: no entry's justification text."""
        source_bytes = (gate.ROOT / gate.IDENTIFIER_POLICY).read_bytes()
        source = gate.parse_identifier_policy(source_bytes)
        if not all('justification' in entry for entry in source['entries']):
            self.skipTest('this checkout carries an exported policy')
        listed = {entry['member'] for entry in source['entries']}
        hashes = gate.data_hashes()
        for short in ('ut', 'dr'):
            with self.subTest(product=short):
                names, _, mapped = gate.read_manifest(gate.ROOT / 'tools/release' / ('manifest-' + short + '.txt'))
                files = {name: (gate.ROOT / mapped.get(name, name)).read_bytes()
                         for name in names if name in listed or name == gate.IDENTIFIER_POLICY}
                exported = gate.export_identifier_policy(files, hashes)
                entries = gate.parse_identifier_policy(exported)['entries']
                self.assertTrue(entries)
                self.assertEqual({frozenset(entry) for entry in entries}, {frozenset(gate.EXPORTED_ENTRY_KEYS)})
                prose = [entry['member'] for entry in source['entries']
                         if json.dumps(entry['justification'], ensure_ascii=False)[1:-1].encode() in exported]
                self.assertEqual(prose, [])

    def test_export_fails_on_any_unapproved_name_and_passes_an_edit_without_one(self):
        """check_release end to end on a synthetic export: the ZIP's members, the exported policy and the report."""
        policy = dict(schema=2, decision='names only', entries=[
            dict(member='src/lookup.c', **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_kept_fixture']),
            dict(member='src/absent.c', **{'class': 'engine-lookups'}, justification='Synthetic.',
                 names=['obj_gone_fixture'])])
        raw_policy = self.carried(policy, policy['entries'])
        lookup = b'const char *k = "obj_kept_fixture";\n'
        mismatch = (gate.IDENTIFIER_POLICY, 'identifier-policy-mismatch', None)
        cases = {
            'edited': ({'src/lookup.c': lookup + b'int edited;\n'}, 0, []),
            'grown': ({'src/lookup.c': lookup + b'"obj_new_fixture"\n'}, 1,
                      [('src/lookup.c', 'flagged-game-names', ['obj_new_fixture'])]),
            'unlisted': ({'src/lookup.c': lookup, 'src/other.c': b'"obj_stray_fixture"\n'}, 1,
                         [('src/other.c', 'flagged-game-names', ['obj_stray_fixture'])]),
            'unexported policy': ({'src/lookup.c': lookup}, 1, [
                (gate.IDENTIFIER_POLICY, 'flagged-game-names', ['obj_gone_fixture', 'obj_kept_fixture']), mismatch]),
        }
        for case, (sources, rc, expected) in cases.items():
            with self.subTest(case=case), tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
                root = Path(directory)
                (root / 'tools/release').mkdir(parents=True)
                (root / gate.IDENTIFIER_POLICY).write_bytes(raw_policy)
                manifest, assets = root / 'manifest-ut.txt', root / 'assets.json'
                manifest.write_bytes(b'fixture\n')
                assets.write_bytes(b'{}')
                files = dict(sources, **{gate.IDENTIFIER_POLICY: raw_policy})
                if case != 'unexported policy':
                    files[gate.IDENTIFIER_POLICY] = gate.export_identifier_policy(files, [])
                export = dict(manifest=manifest, names=sorted(files), tracked={}, sources={}, closure={},
                              files=files, fronts=set())
                git = {('git', 'rev-parse', 'HEAD'): b'0123456789\n',
                       ('git', 'status', '--porcelain', '--untracked-files=no'): b''}
                with mock.patch.object(gate, 'ROOT', root), mock.patch.object(gate, 'data_hashes', return_value=[]), \
                     mock.patch.object(gate, 'assemble_export_files', return_value=export), \
                     mock.patch.object(gate, 'read_asset_policy', return_value={'decision': 'fixture', 'entries': []}), \
                     mock.patch.object(subprocess, 'check_output', side_effect=lambda c, **_: git[tuple(c)]), \
                     contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(gate.main(['--manifest', manifest.name, '--asset-policy', assets.name,
                                                '--output', case.replace(' ', '-'), '--export-tree']), rc)
                report = json.loads((root / 'scratch' / (case.replace(' ', '-') + '.json')).read_bytes())
                self.assertEqual([(h['member'], h['rule'], h['evidence']['names'] if h['rule'] == 'flagged-game-names'
                                   else None) for h in report['hits']], expected)
                self.assertEqual(report['status'], 'FAIL' if rc else 'PASS')

    def test_a_composed_declaration_ships_only_as_the_composers_projection(self):
        """One manifest line exporting a raw scene catalog, its prose included,
        passed with every name allowed. Unmocked, on the real UNDERTALE manifest: the export projects every catalog
        the composer names, and refuses itself when the folder holds one it does not name."""
        policy = gate.read_identifier_policy(gate.ROOT / gate.IDENTIFIER_POLICY)
        if not all('justification' in entry for entry in policy['entries']):
            self.skipTest('Raw authored UNDERTALE declarations are only in the monorepo')
        import composed_source
        name = 'tools/layout/compose/undertale-lesserdog.json'
        raw = (gate.ROOT / name).read_bytes()
        self.assertEqual(gate.declaration_hits(name, composed_source.project_member(name, raw)), [])
        self.assertEqual([h['rule'] for h in gate.declaration_hits(name, raw)], ['unprojected-declaration'])
        self.assertEqual([h['rule'] for h in gate.declaration_hits(
            'tools/layout/compose/undertale-unlisted.json', b'{}')], ['unprojected-declaration'])
        export = gate.assemble_export_files('tools/release/manifest-ut.txt', 'undertale')
        self.assertIn(name, export['names'])
        self.assertEqual(export['files'][name], composed_source.project_member(name, raw))
        unnamed = tuple(n for n in composed_source.DECLARATIONS if n != name)
        with mock.patch.object(composed_source, 'DECLARATIONS', unnamed):
            with self.assertRaisesRegex(ValueError, 'not all projected and exported: ' + re.escape(name)):
                gate.assemble_export_files('tools/release/manifest-ut.txt', 'undertale')

    def test_the_exported_checker_verifies_the_exports_own_declarations(self):
        """The UNDERTALE export carries composed_source.py, and project_member is idempotent, so the exported checker
        passes each projected declaration it ships, refuses the raw one and any declaration path the projector does
        not project. Run in a tree holding only the export's release modules, the composer modules whose case ids the
        projection keeps (composed_source.compose_pack) and its projected declarations."""
        manifest = gate.ROOT / 'tools/release/manifest-ut.txt'
        if not manifest.is_file():
            self.skipTest('This source export does not include the UNDERTALE manifest')
        import composed_source
        self.assertEqual([n for n in composed_source.DECLARATIONS if not gate.DECLARATION_RE.fullmatch(n)], [])
        policy = gate.read_identifier_policy(gate.ROOT / gate.IDENTIFIER_POLICY)
        authored = all('justification' in entry for entry in policy['entries'])
        if authored:
            names, _, mapped = gate.read_manifest(manifest)
        else:
            # The public manifest lists the shipped files; its map sources only exist in the monorepo.
            names = [line.strip() for line in manifest.read_text(encoding='utf-8').splitlines()
                     if line.strip() and not line.lstrip().startswith('#')]
            mapped = {}
        modules = [name for name in names if name.startswith('tools/release/') and name.endswith('.py')]
        self.assertIn('tools/release/composed_source.py', modules)
        composer = [name for name in composed_source.CODE if name.startswith('tools/layout/') and name.endswith('.py')]
        self.assertLessEqual(set(composer), set(names))
        modules += composer
        declarations = [name for name in names if gate.DECLARATION_RE.fullmatch(name)]
        self.assertEqual(sorted(declarations), sorted(composed_source.DECLARATIONS))
        unlisted = 'tools/layout/compose/undertale-unlisted.json'
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            for name in modules + declarations:
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                data = (gate.ROOT / mapped.get(name, name)).read_bytes()
                if name in declarations:
                    projected = composed_source.project_member(name, data)
                    if not authored:
                        self.assertEqual(data, projected, name)  # Check the actual shipped bytes.
                        raw = json.loads(data)
                        raw['scope' if name == composed_source.DIRECTIONS else 'about'] = 'Synthetic review prose.'
                        data = (json.dumps(raw, indent=1, ensure_ascii=False) + '\n').encode('utf-8')
                    self.assertEqual(composed_source.project_member(name, projected), projected, name)
                    (root / 'raw' / name).parent.mkdir(parents=True, exist_ok=True)
                    (root / 'raw' / name).write_bytes(data)
                    data = projected
                (root / name).write_bytes(data)
            (root / 'raw' / unlisted).parent.mkdir(parents=True, exist_ok=True)
            (root / 'raw' / unlisted).write_bytes(b'{}')
            probe = ('import json, sys\nfrom pathlib import Path\nsys.path.insert(0, sys.argv[1])\n'
                     'import check_release as g\n'
                     'rules = lambda n, d: [h["rule"] for h in g.declaration_hits(n, d)]\n'
                     'print(json.dumps([[rules(n, Path(n).read_bytes()) if Path(n).is_file() else None,'
                     ' rules(n, Path("raw", n).read_bytes())] for n in sys.argv[2:]]))')
            result = subprocess.run([sys.executable, '-I', '-c', probe, str(root / 'tools/release'), *declarations,
                                     unlisted], cwd=root, capture_output=True, text=True, timeout=120,
                                    stdin=subprocess.DEVNULL)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout), [[[], ['unprojected-declaration']]] * len(declarations)
                         + [[None, ['unprojected-declaration']]])

    def test_symbol_and_synthetic_corrections_never_disable_real_detection(self):
        policy = gate.read_identifier_policy(gate.ROOT / 'tools/release/identifier-allowlist.json')
        entries = [e for e in policy['entries'] if e['class'] in gate.FALSE_POSITIVE_CLASSES]
        self.assertTrue(entries)
        for entry in self.policy_entries(entries):
            name = entry['member']
            data = (gate.ROOT / name).read_bytes()
            hits = gate.inspect_member(name, data, [])
            member = dict(path=name, sha256=hashlib.sha256(data).hexdigest())
            remaining, approved = gate.apply_identifier_policy(hits, [member], policy, lambda _: data)
            self.assertFalse(remaining, name)
            self.assertTrue(approved, name)
            edited = data + b'\nobj_unreviewed_fixture_content\n'
            new_hits = gate.inspect_member(name, edited, [])
            revision = dict(member, sha256=hashlib.sha256(edited).hexdigest())
            remaining, approved = gate.apply_identifier_policy(new_hits, [revision], policy, lambda _: edited)
            self.assertTrue(remaining, name)
            self.assertFalse(approved, name)
        # The same spelling in an unreviewed file is still flagged, in every encoding.
        for spelling in ('ROOM_HEADER_MAX_SIZE', 'sh_new_strdup', 'room_memory_reset', 'gml_Script_synthetic_probe'):
            for encoding in ('utf-8', 'utf-16-le', 'utf-16-be'):
                data = spelling.encode(encoding)
                hits = gate.inspect_member('unreviewed.txt', data, [])
                self.assertIn('flagged-game-names', {h['rule'] for h in hits})
                member = dict(path='unreviewed.txt', sha256=hashlib.sha256(data).hexdigest())
                self.assertEqual(gate.apply_identifier_policy(hits, [member], policy, lambda _: data), (hits, []))

    def test_flac_signature_literal_is_not_embedded_in_scanner_source(self):
        source = Path(gate.__file__).read_bytes()
        self.assertFalse(any(h['rule'] == 'media-or-output-signature'
                             for h in gate.inspect_member('scanner.py', source, [])))
        for prefix in (b'', b'prefix', b'const char *deceptive = '):
            self.assertIn('media-or-output-signature',
                          self.rules(prefix + bytes.fromhex('664c6143') + b'payload', name='renamed.c'))

    def test_original_asset_policy_is_separate_and_exact_bytes_only(self):
        name = 'platform/3ds/assets/banner.wav'
        data = b'RIFF\0\0\0\0WAVE' + b'\0' * gate.LARGE_BINARY
        hits = gate.inspect_member(name, data, [])
        member = dict(path=name, bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
        entry = dict(member=name, bytes=len(data), sha256=member['sha256'],
                     justification='Synthetic original asset fixture.',
                     evidence_sha256=[gate.evidence_sha256(h) for h in hits])
        policy = dict(entries=[entry])
        self.assertEqual(len(gate.apply_asset_policy(hits, [member], policy)[1]), 2)
        for edited in (data + b'x', data.replace(b'WAVE', b'FORM', 1)):
            revision = dict(member, bytes=len(edited), sha256=hashlib.sha256(edited).hexdigest())
            new_hits = gate.inspect_member(name, edited, [])
            self.assertEqual(gate.apply_asset_policy(new_hits, [revision], policy), (new_hits, []))
        for rule in ('game-container', 'known-data-file', 'flagged-game-names', 'embedded-blob', 'forbidden-path'):
            hit = dict(member=name, rule=rule, evidence='synthetic')
            self.assertEqual(gate.apply_asset_policy([hit], [member], policy), ([hit], []))
        # A clone at a different path is not original-asset clearance.
        moved = 'other.wav'
        moved_hits = gate.inspect_member(moved, data, [])
        self.assertEqual(gate.apply_asset_policy(moved_hits, [dict(member, path=moved)], policy),
                         (moved_hits, []))

    def test_checked_in_original_assets_and_generator_match_reviewed_policy(self):
        policy = gate.read_asset_policy(gate.ROOT / 'tools/release/original-asset-policy.json')
        self.assertEqual(len(policy['entries']), 10)
        self.assertEqual({e['member'] for e in policy['entries'] if '-deltarune-' in e['member']}, {
            'platform/3ds/assets/%s-deltarune-%s.png' % (kind, target)
            for kind in ('banner', 'icon') for target in ('o3ds', 'n3ds')})
        for entry in self.policy_entries(policy['entries']):
            data = (gate.ROOT / entry['member']).read_bytes()
            member = dict(path=entry['member'], bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
            hits = gate.inspect_member(entry['member'], data, gate.data_hashes())
            if entry['member'] == gate.PRESS_SOURCE:
                self.assertEqual(member['sha256'], entry['sha256'])
                self.assertEqual(member['bytes'], entry['bytes'])
                rows = re.search(rb'pixpressRows\[5\].*?=\s*\{(.*?)\}', data, re.S)[1]
                packed = b''.join(int(n, 16).to_bytes(2, 'little')
                                  for n in re.findall(rb'0x([0-9A-Fa-f]+)', rows))
                self.assertEqual(len(packed), 10)
                self.assertEqual(hashlib.sha256(packed).hexdigest(), entry['glyph_rows_sha256'])
                self.assertEqual(gate.apply_asset_policy(hits, [member], policy), (hits, []))
                continue
            remaining, approved = gate.apply_asset_policy(hits, [member], policy)
            self.assertFalse(remaining, entry['member'])
            self.assertEqual(len(approved), len(hits))

    def test_new_model_selection_comment_keeps_actual_generator_input_identical(self):
        path = gate.ROOT / 'tools/aot/selection/deltarune-parts-n3ds.txt'
        if not path.is_file():
            self.skipTest('This source export does not include the DELTARUNE selection')
        data = path.read_bytes()
        comment, original = data.split(b'\n', 1)
        self.assertIn(b'names only', comment)
        with aot_prepare(gate.ROOT / 'tools/aot') as prepare, \
                tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            before = Path(directory) / 'before.txt'
            before.write_bytes(original)
            self.assertEqual(prepare.selection_parts(before), prepare.selection_parts(path))
        # Under the existing policy only the exact named revision is classified. Revisions, other paths,
        # private bench tables and missing headers still fail the pre-existing adversarial tests.
        hits = gate.inspect_member(path.relative_to(gate.ROOT).as_posix(), data, [])
        member = dict(path=path.relative_to(gate.ROOT).as_posix(), bytes=len(data),
                      sha256=hashlib.sha256(data).hexdigest())
        policy = gate.read_identifier_policy(gate.ROOT / 'tools/release/identifier-allowlist.json')
        remaining, approved = gate.apply_identifier_policy(hits, [member], policy, lambda _: data)
        self.assertFalse(remaining)
        self.assertTrue(approved)

    def test_roomplan_policy_does_not_allow_arbitrary_json_or_private_data(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            path = Path(directory) / 'policy.json'
            for member in ('arbitrary.json', 'tools/roomplan/records/new.json',
                           'platform/3ds/bench/record.json', 'tools/analysis/census.json'):
                entry = dict(member=member, **{'class': 'roomplan-record'}, justification='Synthetic.',
                             names=['obj_fixture'])
                path.write_text(json.dumps(dict(schema=2, decision='names only', entries=[entry])))
                with self.assertRaises(ValueError):
                    gate.read_identifier_policy(path)
        policy = gate.read_identifier_policy(gate.ROOT / 'tools/release/identifier-allowlist.json')
        records = {e['member'] for e in policy['entries'] if e['class'] == 'roomplan-record'}
        authored = all('justification' in entry for entry in policy['entries'])
        if authored:
            self.assertEqual(len(records), 12)  # Full authored approval set across both products.
        else:
            self.assertTrue(records, 'exported roomplan policy has no records')
        for game, filename in (('undertale', 'manifest-ut.txt'), ('deltarune', 'manifest-dr.txt')):
            with self.subTest(game=game):
                path = gate.ROOT / 'tools/release' / filename
                if not path.is_file():
                    self.skipTest('This source export does not include ' + filename)
                manifest = set(path.read_text().splitlines())
                required = {record for record in records
                            if Path(record).name.startswith(game + '-') or Path(record).name == game + '.json'}
                if not authored:
                    self.assertEqual(records, required, 'exported policy has records for a different product')
                self.assertTrue(required <= manifest)
                self.assertFalse((records - required) & manifest)
                self.assertIn('tools/roomplan/records.py', manifest)

    def test_invalid_source_and_asset_approvals_are_rejected(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            path = Path(directory) / 'policy.json'
            entry = dict(member='source.c', **{'class': 'engine-lookups'}, justification='Reviewed.',
                         names=['obj_fixture_a', 'obj_fixture_b'])

            def written(*entries, schema=2):
                path.write_text(json.dumps(dict(schema=schema, decision='names only', entries=entries)))
                return path

            self.assertEqual(gate.read_identifier_policy(written(entry))['entries'], [entry])
            for changes in ({'justification': ''}, {'names': []}, {'names': ['Howdy there, friend']},
                            {'names': ['obj_fixture_b', 'obj_fixture_a']}, {'names': ['obj_fixture_a'] * 2},
                            {'names': ['0' * 64]}, {'sha256': '0' * 64}, {'evidence_sha256': ['1' * 64]},
                            {'member': gate.IDENTIFIER_POLICY}, {'class': 'game-container'}):
                with self.subTest(changes=changes), self.assertRaises(ValueError):
                    gate.read_identifier_policy(written(dict(entry, **changes)))
            for entries, schema in (((entry,), 1), ((entry, entry), 2),
                                    (({k: entry[k] for k in entry if k != 'names'},), 2)):
                with self.assertRaises(ValueError):
                    gate.read_identifier_policy(written(*entries, schema=schema))
            policy = gate.read_asset_policy(gate.ROOT / 'tools/release/original-asset-policy.json')
            for member in ('game.png', 'platform/3ds/assets/game.ogg', 'platform/3ds/assets/new.png'):
                bad = dict(policy, entries=[dict(policy['entries'][0], member=member)])
                path.write_text(json.dumps(bad))
                with self.assertRaises(ValueError):
                    gate.read_asset_policy(path)
            path.write_text(json.dumps(dict(policy, generator_sha256='0'*64)))
            with self.assertRaisesRegex(ValueError, 'generator revision'):
                gate.read_asset_policy(path)
            press = next(e for e in policy['entries'] if e['member'] == gate.PRESS_SOURCE)
            for changes in ({'sha256': '0'*64}, {'bytes': press['bytes'] + 1}):
                path.write_text(json.dumps(dict(policy, entries=[dict(press, **changes)])))
                with self.assertRaisesRegex(ValueError, 'PRESS source revision'):
                    gate.read_asset_policy(path)

    def test_d2_never_accepts_bench_census_or_arbitrary_rules(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            path = Path(directory) / 'policy.json'
            for member, kind, name in (('platform/3ds/bench/test.txt', 'aot-selection', 'gml_Script_fixture'),
                                       ('tools/analysis/shader_handles.json', 'data-versions', '0' * 64),
                                       ('valid.txt', 'game-container', 'obj_fixture')):
                path.write_text(json.dumps(dict(schema=2, decision='names only', entries=[
                    dict(member=member, **{'class': kind}, justification='Synthetic.', names=[name])])))
                with self.assertRaises(ValueError):
                    gate.read_identifier_policy(path)

    def test_manifest_map_lines_and_dangling_markdown_links(self):
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            path = Path(directory) / 'manifest.txt'
            path.write_text('# note\n#map README.md <- tools/release/templates/README-undertale.md\nREADME.md\n')
            self.assertEqual(gate.read_manifest_sources(path),
                             {'README.md': 'tools/release/templates/README-undertale.md'})
            for bad in ('#map README.md tools/x.md\n', '#map README.md <- a.md\n#map README.md <- b.md\n'):
                path.write_text(bad + 'README.md\n')
                with self.assertRaises(ValueError):
                    gate.read_manifest_sources(path)
        members = {'README.md', 'LICENSE', 'docs/release/build-contract.json', 'engine/README.md'}
        text = (b'[ok](LICENSE) [dir](docs/release) [up](../LICENSE) [web](https://example.com/x.md) '
                b'[anchor](#top) [gone](docs/playing.md) [deep](engine/README.md#x) [title](LICENSE "t")')
        found = [h['evidence'] for h in gate.dangling_links('README.md', text, members)]
        self.assertEqual(found, ['../LICENSE', 'docs/playing.md'])
        self.assertEqual(gate.dangling_links('engine/README.md', b'[up](../LICENSE)', members), [])
        self.assertEqual(gate.dangling_links('notes.txt', b'[gone](docs/playing.md)', members), [])

    def test_public_readme_comes_from_its_template(self):
        manifest = gate.ROOT / 'tools/release/manifest-ut.txt'
        if not manifest.is_file():
            self.skipTest('This source export does not include the UT manifest')
        self.assertEqual(gate.read_manifest_sources(manifest),
                         {'README.md': 'tools/release/templates/README-undertale.md',
                          'THIRD_PARTY_NOTICES': 'tools/release/templates/THIRD_PARTY_NOTICES-undertale.txt'})
        names = manifest.read_text(encoding='utf-8').splitlines()
        self.assertIn('README.md', names)
        self.assertNotIn('tools/release/templates/README-undertale.md', names)

    def test_export_manifest_omits_private_bench_scripts(self):
        path = gate.ROOT / 'tools/release/manifest-ut.txt'
        if not path.is_file():
            self.skipTest('This source export does not include the UT manifest')
        manifest = path.read_text().splitlines()
        self.assertNotIn('platform/3ds/bench/undertale.txt', manifest)
        self.assertNotIn('platform/3ds/bench/sweep_undertale.txt', manifest)
        self.assertFalse(any('shader_handles' in name for name in manifest))

    @unittest.skipUnless(shutil.which('cmake'), 'CMake required')
    def test_archive_without_private_coverage_keeps_existing_bytes_or_empty_file(self):
        cmake = (gate.ROOT / 'platform/3ds/CMakeLists.txt').read_text()
        start = cmake.index('if(EXISTS "${COVERAGE_SCENE_SOURCE}")')
        end = cmake.index('set(COVERAGE_ROMFS_FILE', start)
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            source, output = root / 'coverage.txt', root / 'bench-supplement.txt'
            for content in (b'synthetic scene\r\n\n', None):
                if content is None:
                    source.unlink()
                else:
                    source.write_bytes(content)
                script = root / 'query.cmake'
                script.write_text('set(COVERAGE_SCENE_SOURCE "' + source.as_posix() + '")\n'
                    'set(CTRPORT_ROMFS_DIR "' + root.as_posix() + '")\n' + cmake[start:end])
                subprocess.run(['cmake', '-P', str(script)], check=True,
                               stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
                self.assertEqual(output.read_bytes(), content or b'')

    @unittest.skipUnless(shutil.which('cmake'), 'CMake required')
    def test_archive_without_private_scenes_keeps_existing_input_bytes_or_empty_list(self):
        cmake = (gate.ROOT / 'platform/3ds/CMakeLists.txt').read_text()
        start = cmake.index('set(BENCH_SCENE_TEXT "")')
        end = cmake.index('file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt.new"', start)
        block = cmake[start:end]
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            present = root / 'present.txt'
            present.write_text('synthetic scene\n')
            for sources, expected in (([present, root / 'absent.txt'], b'synthetic scene\n\n'),
                                      ([root / 'absent.txt'], b'')):
                script = root / 'query.cmake'
                output = root / 'out.txt'
                script.write_text('set(BENCH_SCENE_SOURCES ' + ' '.join('"'+p.as_posix()+'"' for p in sources)
                    + ')\n' + block + '\nfile(WRITE "'+output.as_posix()+'" "${BENCH_SCENE_TEXT}")\n')
                subprocess.run(['cmake', '-P', str(script)], check=True,
                               stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
                self.assertEqual(output.read_text(), expected.decode())
                if present in sources:
                    # Compare with the old unconditional READ/APPEND on this host,
                    # including CMake's native output newline convention.
                    old_output = root / 'old.txt'
                    script.write_text('file(READ "'+present.as_posix()+'" text)\n'
                        'string(APPEND text "\n")\nfile(WRITE "'+old_output.as_posix()+'" "${text}")\n')
                    subprocess.run(['cmake', '-P', str(script)], check=True,
                                   stdin=subprocess.DEVNULL, capture_output=True, timeout=20)
                    self.assertEqual(output.read_bytes(), old_output.read_bytes())

    @unittest.skipUnless(shutil.which('cmake'), 'CMake required')
    def test_publish_build_packs_empty_bench_lists_and_needs_the_release_url(self):
        # A published prebuilt arm is built from a checkout that has the private scene scripts; its RomFS must hold
        # neither (romfs_formats.py refuses a non-empty list), and lab builds keep them.
        cmake = (gate.ROOT / 'platform/3ds/CMakeLists.txt').read_text()

        def piece(start, end):
            begin = cmake.index(start)
            return cmake[begin:cmake.index(end, begin)]
        publish = piece('if(CTRPORT_PUBLISH)', 'set(BENCH_SCENE_TEXT "")')
        scenes = piece('set(BENCH_SCENE_TEXT "")', 'file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/bench_scenes.txt.new"')
        coverage = piece('if(EXISTS "${COVERAGE_SCENE_SOURCE}")', 'set(COVERAGE_ROMFS_FILE')
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            root = Path(directory)
            (root / 'scenes.txt').write_bytes(b'synthetic scene\n')
            (root / 'coverage.txt').write_bytes(b'synthetic coverage\n')
            output, supplement = root / 'out.txt', root / 'bench-supplement.txt'

            def run(flag, url, with_publish=True, extra='set(CTRPORT_GAME undertale)\n'):
                for stale in (output, supplement):
                    stale.unlink(missing_ok=True)
                script = root / 'query.cmake'
                script.write_text(
                    'set(CTRPORT_PUBLISH ' + flag + ')\nset(CTRPORT_RELEASE_SOURCE_URL "' + url + '")\n' + extra +
                    'set(BENCH_SCENE_SOURCES "' + (root / 'scenes.txt').as_posix() + '")\n'
                    'set(COVERAGE_SCENE_SOURCE "' + (root / 'coverage.txt').as_posix() + '")\n'
                    'set(CTRPORT_ROMFS_DIR "' + root.as_posix() + '")\n' + (publish if with_publish else '') + scenes
                    + '\nfile(WRITE "' + output.as_posix() + '" "${BENCH_SCENE_TEXT}")\n' + coverage)
                result = subprocess.run(['cmake', '-P', str(script)], stdin=subprocess.DEVNULL,
                                        capture_output=True, text=True, timeout=20)
                if result.returncode:
                    return result, None
                return result, (output.read_bytes(), supplement.read_bytes())

            # Lab builds: exactly what the blocks give without the publish piece (CMake's own newlines on this host).
            _, lab = run('OFF', '', with_publish=False)
            self.assertTrue(lab[0].startswith(b'synthetic scene') and lab[1] == b'synthetic coverage\n', lab)
            url = 'https://example.invalid/tree/x'
            # DELTARUNE has no RomFS gate, and the diagnostic words that add supplement scenes can't be published
            # here; none of them stops a lab build.
            refused = {'deltarune': 'set(CTRPORT_GAME deltarune)\n',
                       'gameend': 'set(CTRPORT_GAME undertale)\nset(CTRPORT_LET_GAME_END ON)\n',
                       'dimlightdiag': 'set(CTRPORT_GAME undertale)\nset(CTRPORT_DIMLIGHT_DIAG ON)\n'}
            for flag, url, extra, expected in (
                    [('ON', url, None, (b'', b'')), ('OFF', url, None, lab), ('OFF', '', None, lab),
                     ('ON', '', None, None)]
                    + [('ON', url, text, None) for text in refused.values()]
                    + [('OFF', url, text, lab) for text in refused.values()]):
                with self.subTest(publish=flag, url=bool(url), extra=extra):
                    result, got = run(flag, url, extra=extra) if extra else run(flag, url)
                    if expected is None:
                        self.assertNotEqual(result.returncode, 0)
                        self.assertIn('publish', result.stderr)
                        self.assertFalse(output.exists() or supplement.exists())
                        continue
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(got, expected)

    def test_publish_build_has_its_own_directory_and_packs_through_the_empty_check(self):
        # build.sh publish builds beside its lab twin, and the RomFS packer itself refuses a
        # publish pack unless both lists are present and empty, after every writer.
        build_sh = (gate.ROOT / 'platform/3ds/build.sh').read_text()
        publish_dirs = ('if [ "$publish" = ON ]; then\n'
                        '    build="$repo/build/3ds-$game-$target-publish"\n'
                        'elif [ "$publish_twin" = ON ]; then\n'
                        '    build="$repo/build/3ds-$game-$target-publish-twin"\nfi\n')
        self.assertIn(publish_dirs, build_sh[:build_sh.index('chapters=\n')],
                      'publish and publish-twin must select distinct build directories before AOT')
        # pkgwalk: the CIA is built in the one ctrport_packages walk (landbatch7).
        self.assertGreater(build_sh.index('verify-build "${publish_args[@]}"'),
                           build_sh.index('--target ctrport_packages'))
        cmake = (gate.ROOT / 'platform/3ds/CMakeLists.txt').read_text()
        block = cmake[cmake.index('set(CTRPORT_ROMFS_EMPTY_ARGS ""'):cmake.index('COMMENT "Packing sorted RomFS')]
        self.assertIn('if(CTRPORT_PUBLISH)\n    set(CTRPORT_ROMFS_EMPTY_ARGS --empty bench_scenes.txt '
                      '--empty bench-supplement.txt)', block)
        self.assertIn('--ivfc "${CTRPORT_ROMFS_IVFC}"\n            ${CTRPORT_ROMFS_EMPTY_ARGS}\n', block)

    def test_publish_recipe_sets_the_two_cameras_on_both_models(self):
        # publish and publish-twin expand to UNDERTALE's composed camera-on recipe in build.sh's one block (rebuild.json
        # records the word, not the expansion): m0b drawpath play twocam on both models, lever1 on Old only. A plain
        # drawpath recipe and DELTARUNE get no cameras. Runs build.sh's own word parsing, up to its first path lookup.
        git_bash = Path(r'C:\Program Files\Git\bin\bash.exe')
        bash = str(git_bash) if os.name == 'nt' and git_bash.exists() else shutil.which('bash')
        if bash is None:
            self.skipTest('no bash')
        build_sh = (gate.ROOT / 'platform/3ds/build.sh').read_text(encoding='utf-8')
        words = build_sh[build_sh.index('set -euo pipefail\n'):build_sh.index('\nhere=$(cd "$(dirname "$0")" && pwd)\n')]
        words += '\necho "$m0b $drawpath $play $twocam $lever1"\n'
        cases = {('undertale', 'o3ds', 'publish'): 'ON ON ON ON ON',
                 ('undertale', 'n3ds', 'publish'): 'ON ON ON ON OFF',
                 ('undertale', 'o3ds', 'publish-twin'): 'ON ON ON ON ON',
                 ('undertale', 'n3ds', 'publish-twin'): 'ON ON ON ON OFF',
                 ('undertale', 'o3ds', 'drawpath', 'lever1', 'play'): 'ON ON ON OFF ON',
                 ('undertale', 'n3ds', 'drawpath', 'play'): 'ON ON ON OFF OFF',
                 ('deltarune', 'n3ds', 'publish'): 'OFF OFF OFF OFF OFF'}
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            script = Path(directory) / 'words.sh'
            script.write_text(words, encoding='utf-8', newline='\n')
            for args, expected in cases.items():
                with self.subTest(args=args):
                    result = subprocess.run([bash, str(script), *args], stdin=subprocess.DEVNULL,
                                            capture_output=True, text=True, timeout=60)
                    self.assertEqual((result.returncode, result.stdout.strip()), (0, expected), result.stderr)

    def test_release_forms_refuse_the_ambient_camera_cap(self):
        # The lab camera cap (CTRPORT_TWOCAM_MAX in the environment) sizes twocam.h's structures. A release form (a
        # release URL; publish and publish-twin set the cameras) is rebuilt from its words and URL alone, so it must
        # refuse the cap rather than take it unrecorded; lab builds take it. Runs CMakeLists.txt's own two-camera block
        # in script mode, with the target and source-property commands recording what they would give ctrport.
        if shutil.which('cmake') is None:
            self.skipTest('no cmake')
        cmake = (gate.ROOT / 'platform/3ds/CMakeLists.txt').read_text(encoding='utf-8')
        begin = cmake.index('            if(CTRPORT_TWOCAM)\n                target_compile_definitions(ctrport PRIVATE CTRPORT_TWOCAM)')
        block = cmake[begin:cmake.index("            # Stage 1b's side stream", begin)]
        with tempfile.TemporaryDirectory(dir=gate.ROOT / 'scratch') as directory:
            defs = Path(directory) / 'defs.txt'
            script = Path(directory) / 'twocam.cmake'

            def run(url, publish, cap):
                defs.unlink(missing_ok=True)
                script.write_text(
                    'function(target_compile_definitions target scope)\n'
                    '    file(APPEND "' + defs.as_posix() + '" "${target} ${ARGN};")\n'
                    'endfunction()\n'
                    'function(target_sources)\nendfunction()\n'
                    'function(set_source_files_properties)\nendfunction()\n'
                    'function(set_property)\nendfunction()\n'
                    # the K word read from ctr_renderer.c's definitions (none here), and its links
                    'function(get_source_file_property var)\n    set(${var} "" PARENT_SCOPE)\nendfunction()\n'
                    'function(target_link_options)\nendfunction()\n'
                    'set(ENGINE_DIR engine)\nset(CTRPORT_TWOCAM ON)\nset(CTRPORT_PUBLISH ' + publish + ')\n'
                    'set(CTRPORT_RELEASE_SOURCE_URL "' + url + '")\n' + block, encoding='utf-8')
                env = {k: v for k, v in os.environ.items() if k != 'CTRPORT_TWOCAM_MAX'}
                if cap is not None:
                    env['CTRPORT_TWOCAM_MAX'] = cap
                result = subprocess.run(['cmake', '-P', str(script)], stdin=subprocess.DEVNULL, env=env,
                                        capture_output=True, text=True, timeout=20)
                return result, defs.read_text(encoding='utf-8') if defs.exists() else ''

            url = 'https://example.invalid/tree/x'
            for url_, publish, cap, expected in (('', 'OFF', None, 'ctrport CTRPORT_TWOCAM;'),
                                                 ('', 'OFF', '5', 'ctrport CTRPORT_TWOCAM;ctrport TWOCAM_MAX=5;'),
                                                 (url, 'OFF', None, 'ctrport CTRPORT_TWOCAM;'),
                                                 (url, 'ON', None, 'ctrport CTRPORT_TWOCAM;'),
                                                 (url, 'OFF', '5', None), (url, 'ON', '5', None)):
                with self.subTest(url=bool(url_), publish=publish, cap=cap):
                    result, got = run(url_, publish, cap)
                    if expected is None:
                        self.assertNotEqual(result.returncode, 0)
                        self.assertIn('CTRPORT_TWOCAM_MAX', result.stderr)
                        self.assertNotIn('TWOCAM_MAX=', got)
                        continue
                    self.assertEqual((result.returncode, got), (0, expected), result.stderr)


if __name__ == '__main__':
    unittest.main()
