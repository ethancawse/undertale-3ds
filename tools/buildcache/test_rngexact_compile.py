"""Synthetic assembly and compiler-delegation fixtures for the RNG entries."""
from pathlib import Path
import re
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import rngexact_compile as adapter


def body(name):
    symbol = 'builtin_' + name
    return (symbol + ':\n\t.cfi_startproc\n.LFB_' + name + ':\n'
        '\t.loc 1 10 0 view .LVU_' + name + '\n\tmov r0, #7\n'
        '.Lpool_' + name + ': @ literal pool\n\t.word .LC_' + name + '\n'
        '\t.word external_' + name + ' @ keep relocation\n'
        '.LFE_' + name + ':\n\t.cfi_endproc\n\t.size ' + symbol + ', .-' + symbol + '\n')


ACTION_MOVE = (
    '\t.arm\n\t.type\tbuiltin_action_move, %function\n'
    'builtin_action_move:\n.LFB_test:\n\t.cfi_startproc\n'
    '\t.loc 1 10 0 view -0\n\tpush\t{r4, r5, r6, r7, lr}\n'
    '\t.cfi_def_cfa_offset 20\n\tldr\tr3, [r1, #36]\n'
    '\t.cfi_endproc\n\t.size\tbuiltin_action_move, .-builtin_action_move\n'
)
PARTICLE_LOOP = (
    '\tvldr.64\td3, .L88\n'
    '\tvadd.f64\td7, d5, d3\n'
    '\t.loc 1 18 4\n'
    '\tvsub.f64\td6, d6, d5\n'
    '\tvmla.f64\td7, d6, d4\n'
    '\tvcvt.s32.f64\ts15, d7\n'
    '\tvmov\tr3, s15\t@ int\n'
    '\tusat\tr3, #8, r3\n'
    '\torr\tr8, r8, r3, lsl r0\n'
)
PARTICLE_POOL = '.L88:\n\t.word\t0\n\t.word\t1071644672\n'
ASSEMBLY = ('\t.text\nunchanged_before:\n\tbx lr\n'
            + ''.join(body(n) for n in adapter.NUMERIC) + ACTION_MOVE
            + ''.join(ACTION_MOVE.replace('builtin_action_move', symbol).replace('_test', '_' + symbol)
                      for symbol in adapter.GM14_ENTRIES)
            + ''.join(ACTION_MOVE.replace('builtin_action_move', symbol).replace('_test', '_' + symbol)
                      .replace('\tldr\tr3, [r1, #36]', '\tbl\t' + callee)
                      for symbol, (callee, _) in adapter.GM14_CALLS.items())
            + ''.join(f'{symbol}:\n' + PARTICLE_LOOP * count + PARTICLE_POOL + f'\t.size {symbol}, .-{symbol}\n'
                      for symbol, count in adapter.GM14_PARTICLE_LOOPS.items())
            + 'unchanged_after:\n\tbx lr\n')


class EntryTest(unittest.TestCase):
    def test_branches_labels_and_views(self):
        text, receipt = adapter.rewrite(ASSEMBLY)
        self.assertTrue(text.startswith('\t.text\nunchanged_before:\n\tbx lr\n'))
        self.assertTrue(text.endswith('unchanged_after:\n\tbx lr\n'))
        for name in adapter.NUMERIC:
            with self.subTest(name=name):
                symbol = 'builtin_' + name
                slot = text.split(symbol + ':\n', 1)[1].split('\t.size ' + symbol, 1)[0]
                self.assertTrue(slot.startswith('\tb RNGExact_' + name + '\n'))
                self.assertEqual(re.findall(r'(?m)^\s*b\s+(\S+)', slot), ['RNGExact_' + name])
                self.assertEqual(re.findall(r'(?m)^(\.L\w+):', slot), ['.LFB_' + name, '.Lpool_' + name, '.LFE_' + name])
                self.assertIn('.set .LVU_' + name + ', 0\n', slot)
                self.assertNotRegex(slot, r'\.(?:word|space)\b')
                self.assertNotIn('.cfi_', slot)
                self.assertNotIn('mov r0', slot)
                self.assertEqual(receipt[symbol]['bytes'], 4)

    def test_deterministic(self):
        self.assertEqual(adapter.rewrite(ASSEMBLY), adapter.rewrite(ASSEMBLY))

    def test_round_call_redirect_is_scoped_and_requires_one_call(self):
        for symbol, (callee, target) in adapter.GM14_CALLS.items():
            with self.subTest(symbol=symbol):
                original = ASSEMBLY + '\tbl\t' + callee + '\n'
                patched, receipt = adapter.redirect_arm_call(original, symbol, callee, target)
                self.assertEqual(patched, original.replace('\tbl\t' + callee + '\n',
                                                           '\tbl\t' + target + '\n', 1))
                self.assertEqual(receipt['bytes'], 4)
                with self.assertRaisesRegex(AssertionError, 'expected one call'):
                    adapter.redirect_arm_call(original.replace('\tbl\t' + callee + '\n', ''), symbol, callee, target)

    def test_undertale_action_move_redirect_changes_one_instruction(self):
        canonical, _ = adapter.rewrite(ASSEMBLY)
        redirected, receipt = adapter.rewrite(ASSEMBLY, undertale=True)
        self.assertEqual(redirected, canonical.replace(
            '\tpush\t{r4, r5, r6, r7, lr}', '\tb RNGExact_action_move', 1))
        self.assertEqual(receipt['builtin_action_move']['bytes'], 4)
        for bad_entry in (ACTION_MOVE.replace('.arm', '.thumb'), ACTION_MOVE.replace('push', 'pop')):
            with self.subTest(entry=bad_entry), self.assertRaisesRegex(AssertionError, 'one ARM push'):
                adapter.rewrite(ASSEMBLY.replace(ACTION_MOVE, bad_entry), undertale=True)

    def test_draw_healthbar_entry_accepts_macro_body_debug_file(self):
        entry = ACTION_MOVE.replace('builtin_action_move', 'builtin_draw_healthbar').replace(
            '\t.loc 1 10 0', '\t.file 19 "./engine/src/draw_healthbar_body.inc"\n\t.loc 19 1 83')
        patched, receipt = adapter.redirect_arm_entry(entry, 'builtin_draw_healthbar', 'Gm14_drawHealthbar')
        self.assertEqual(patched, entry.replace('\tpush\t{r4, r5, r6, r7, lr}', '\tb Gm14_drawHealthbar'))
        self.assertEqual(receipt['bytes'], 4)
        with self.assertRaisesRegex(AssertionError, 'one ARM push'):
            adapter.redirect_arm_entry(entry.replace('\t.file', '\t.word'),
                                       'builtin_draw_healthbar', 'Gm14_drawHealthbar')

    def test_missing_or_duplicate_symbol(self):
        for name in adapter.NUMERIC:
            for text in (ASSEMBLY.replace(body(name), ''), ASSEMBLY + body(name)):
                with self.subTest(name=name), self.assertRaisesRegex(AssertionError, 'missing/duplicate'):
                    adapter.rewrite(text)

    def test_particle_rounding_changes_two_instructions_and_checks_the_loop(self):
        source = 'particle:\n' + PARTICLE_LOOP + PARTICLE_POOL + '\t.size particle, .-particle\n'
        expected = source.replace('vadd.f64\td7, d5, d3', 'vmov.f64\td7, d5').replace('vcvt.s32', 'vcvtr.s32')
        self.assertEqual(adapter.round_particle_channels(source, 'particle', 1), (expected, {'loops': 1, 'bytes': 8}))
        for changed in (source.replace('vmla.f64\td7', 'vmla.f64\td4'), source.replace('usat', 'ssat'),
                        source.replace('1071644672', '1072693248')):
            with self.subTest(changed=changed), self.assertRaises(AssertionError):
                adapter.round_particle_channels(changed, 'particle', 1)

    def test_nested_section(self):
        for directive in ('.section .text.other', '.pushsection .rodata'):
            with self.subTest(directive=directive), self.assertRaisesRegex(AssertionError, 'nested RNG section'):
                adapter.rewrite(ASSEMBLY.replace('builtin_random:\n', 'builtin_random:\n\t' + directive + '\n'))

    def test_duplicate_local_label(self):
        with self.assertRaisesRegex(AssertionError, 'duplicate local label'):
            adapter.rewrite(ASSEMBLY.replace('.LFB_random:\n', '.LFB_random:\n.LFB_random:\n'))

    def test_unselected_compile_delegates(self):
        for source, flags in (('/engine/src/other.c', ['-DCTRPORT_LAYERFIX_RELEASE_LAYOUT']),
                              ('/engine/src/vm_builtins.c', []),
                              ('/engine/src/other.c', [])):
            args = ['cache', adapter.MARKER, 'gcc', '-c', source, '-o', 'vm.o'] + flags
            with self.subTest(source=source, flags=flags), mock.patch.object(adapter, 'run', return_value=7) as run, mock.patch('sys.stderr') as stderr:
                self.assertEqual(adapter.main(args), 7)
                run.assert_called_once_with(['cache'] + args[2:])
                message = ''.join(call.args[0] for call in stderr.write.call_args_list)
                if source.endswith('/vm_builtins.c'):
                    self.assertIn('delegated without rewrite', message)
                    self.assertIn('release_define=False, vm_builtins_sources=1', message)
                else:
                    stderr.write.assert_not_called()
                    self.assertEqual(message, '')

    def test_duplicate_builtin_sources_are_reported(self):
        command = ['gcc', '-c', '/a/vm_builtins.c', '/b/vm_builtins.c',
                   '-DCTRPORT_LAYERFIX_RELEASE_LAYOUT', '-o', 'vm.o']
        with mock.patch.object(adapter, 'run', return_value=7) as run, mock.patch('sys.stderr') as stderr:
            self.assertEqual(adapter.main([adapter.MARKER] + command), 7)
            run.assert_called_once_with(command)
            message = ''.join(call.args[0] for call in stderr.write.call_args_list)
            self.assertIn('release_define=True, vm_builtins_sources=2', message)

    def test_compile_pipeline_and_pre310_write_api(self):
        # Simulate the pre-3.10 Path.write_text API, which rejects newline=.
        write_text = Path.write_text
        def old_write_text(path, data, encoding=None, errors=None):
            return write_text(path, data, encoding=encoding, errors=errors)
        scratch = Path(__file__).resolve().parents[2] / 'scratch'
        scratch.mkdir(exist_ok=True)
        delegate = ['cache']
        for game in ('16', '17'):
            with self.subTest(game=game, delegate=delegate), tempfile.TemporaryDirectory(dir=scratch) as tmp:
                obj = Path(tmp) / 'vm.o'
                command = ['gcc', '-c', '/engine/src/vm_builtins.c', '-o', str(obj),
                    '-DENABLE_WAD' + game, '-DCTRPORT_LAYERFIX_RELEASE_LAYOUT',
                    '-MMD', '-MP', '-MF', 'dep.d', '-MT', 'target', '-MQ', 'quoted']
                calls = []
                def run(args):
                    calls.append(args)
                    if len(calls) == 1:
                        self.assertNotIn('-c', args)
                        self.assertIn('-S', args)
                        self.assertEqual(args[:len(delegate)], delegate)
                        (obj.parent / 'rng0.s').write_text(ASSEMBLY, encoding='utf-8')
                    return 0
                with mock.patch.object(adapter, 'run', side_effect=run), mock.patch.object(Path, 'write_text', old_write_text):
                    self.assertEqual(adapter.main(delegate + [adapter.MARKER] + command), 0)
                expected, _ = adapter.rewrite(ASSEMBLY, undertale=True) if game == '16' else (ASSEMBLY, {})
                if game == '16':
                    for symbol, target in adapter.GM14_ENTRIES.items():
                        expected, receipt = adapter.redirect_arm_entry(expected, symbol, target)
                        self.assertEqual(receipt['bytes'], 4)
                    for symbol, (callee, target) in adapter.GM14_CALLS.items():
                        expected, receipt = adapter.redirect_arm_call(expected, symbol, callee, target)
                        self.assertEqual(receipt['bytes'], 4)
                    for symbol, count in adapter.GM14_PARTICLE_LOOPS.items():
                        expected, receipt = adapter.round_particle_channels(expected, symbol, count)
                        self.assertEqual(receipt['bytes'], 8 * count)
                self.assertEqual((obj.parent / 'rng1.s').read_bytes(), expected.encode('utf-8'))
                self.assertEqual(len(calls), 2)
                self.assertEqual(calls[-1][-6:], ['-x', 'assembler', '-c', str(obj.parent / 'rng1.s'), '-o', str(obj)])
                for flag in ('-MMD', '-MP', '-MF', '-MT', '-MQ'):
                    self.assertNotIn(flag, calls[-1])


if __name__ == '__main__':
    unittest.main()
