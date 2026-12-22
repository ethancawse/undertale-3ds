"""Operand-only routing and fail-closed caller inventories; no hardware I/O."""
from pathlib import Path
import importlib.util
import tempfile
import unittest
from unittest.mock import patch

spec = importlib.util.spec_from_file_location('dimlight_compile', Path(__file__).with_name('dimlight_compile.py'))
adapter = importlib.util.module_from_spec(spec)
spec.loader.exec_module(adapter)


def fixture(source, target=None):
    old, new, callers = adapter.ROUTES[source]
    target = target or old
    pieces = ['.section .text.late.screens,"ax"\nunchanged_before:\n\t.word 23\n']
    for caller, count in callers.items():
        pieces.append(f'{caller}:\n\tmov r0, #1\n')
        pieces.extend(f'\t{op}\t{target}(PLT)\n' for op in ('bl', 'blne', 'b')[:count])
        pieces.append(f'\tbx lr\n\t.size\t{caller}, .-{caller}\n')
    pieces.append(f'unrelated:\n\tbl {target}\n\t.word 99\n')
    return ''.join(pieces)


class DimlightCompile(unittest.TestCase):
    def test_adapter_writes_lf_assembly_through_the_real_entry(self):
        # Cover the exported compiler path, including Python-3.9-compatible I/O,
        # rather than testing only the pure operand function.
        original = fixture('ctr_rosalina.c') + '// UTF-8 comment: \u00e9\n'
        with tempfile.TemporaryDirectory() as temporary:
            output = Path(temporary) / 'watcher.o'
            calls = []
            def compiler(command):
                calls.append(command)
                if '-S' in command:
                    Path(command[command.index('-o')+1]).write_bytes(original.encode('utf-8'))
                else:
                    emitted = output.with_suffix('.dimlight1.s').read_bytes()
                    self.assertNotIn(b'\r', emitted)
                    self.assertIn('// UTF-8 comment: \u00e9\n'.encode('utf-8'), emitted)
                    self.assertEqual(emitted.count(b'CtrDimlight_watcherPower'), 3)
                    self.assertIn('-Wa,--fatal-warnings', command)
                    self.assertEqual(command[-2:], ['-o', str(output)])
                return 0
            with patch.object(adapter, 'run', side_effect=compiler):
                status = adapter.main(['delegate', adapter.MARKER, 'gcc', '-DENABLE_WAD16',
                                       '-c', 'ctr_rosalina.c', '-o', str(output)])
            self.assertEqual(status, 0)
            self.assertEqual(len(calls), 2)
            self.assertTrue(output.with_suffix('.dimlight.json').is_file())

    def test_outer_adapter_preserves_renderer_entry(self):
        command = ['gcc', '-DENABLE_WAD16', '-c', 'source/ctr_renderer.c', '-o', 'renderer.o']
        with patch.object(adapter, 'run', return_value=0) as run:
            self.assertEqual(adapter.main(['delegate', adapter.MARKER, *command]), 0)
        run.assert_called_once_with(['delegate', *command])

    def test_existing_picture_adapter_and_lcd_both_run(self):
        path = Path(__file__).resolve().parents[1] / 'analysis/utwindow_compile.py'
        spec = importlib.util.spec_from_file_location('utwindow_compile', path)
        window = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(window)
        source = '#line 10\nstatic void present(CtrRenderer* r) {\n' + '    blitApp(r);\n'*5 + '}\n'
        picture = ('\t.file 1 "ctr_renderer.c"\nCtrRenderer_endFrame.part.0:\n' +
                   ''.join(f'\t.loc 1 {line} 9\n\tbl blitApp\n' for line in (11, 12, 13, 14, 15, 13)) +
                   '\t.size CtrRenderer_endFrame.part.0, .-CtrRenderer_endFrame.part.0\n')
        original = picture + fixture('ctr_renderer.c')
        first, count = window.route(original, source)
        self.assertEqual(count, 6)
        final, receipt = window.route_lcd(first)
        self.assertEqual(receipt['changed_operands'], 4)
        self.assertEqual(final.count('CtrUtWindow_blitApp'), 6)
        self.assertEqual(final.count('CtrDimlight_topBacklight'), 4)
        with self.assertRaises(AssertionError):
            window.route_lcd(picture)  # bypassed/missing original LCD callers

    def test_only_expected_operands_change(self):
        for source in adapter.ROUTES:
            old, new, callers = adapter.ROUTES[source]
            for target in (old, old+'.isra.0'):
                with self.subTest(source=source, target=target):
                    original = fixture(source, target)
                    routed, receipt = adapter.route(original, source)
                    self.assertEqual(receipt['changed_operands'], sum(callers.values()))
                    before, after = original.splitlines(), routed.splitlines()
                    self.assertEqual(len(before), len(after))
                    changed = [(a, b) for a, b in zip(before, after) if a != b]
                    self.assertEqual(len(changed), sum(callers.values()))
                    self.assertTrue(all(a.replace(target, new) == b for a, b in changed))
                    self.assertTrue(routed.endswith(f'unrelated:\n\tbl {target}\n\t.word 99\n'))

    def test_inventory_mutants_fail(self):
        for source in adapter.ROUTES:
            original = fixture(source)
            old, _, callers = adapter.ROUTES[source]
            caller = next(iter(callers))
            mutants = (
                original.replace(f'\tbl\t{old}(PLT)\n', '', 1),
                original.replace(f'\tbl\t{old}(PLT)\n', f'\tbl\t{old}(PLT)\n'*2, 1),
                original.replace(caller+':\n', 'missing_caller:\n', 1),
                original + original,
                original.replace(f'\tbl\t{old}(PLT)', '\tbl different_target', 1),
            )
            for mutant in mutants:
                with self.subTest(source=source):
                    with self.assertRaises(AssertionError):
                        adapter.route(mutant, source)


if __name__ == '__main__':
    unittest.main()
