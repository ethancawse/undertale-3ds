"""Negative fixtures for the audio object's call routes."""
from pathlib import Path
import sys
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import audpar_compile as adapter


class RouteTest(unittest.TestCase):
    def test_sound_duplicate_route_retains_all_other_instructions(self):
        head = ('usInstall:\n\tldr\tr0, [r5, #28]\n\tbl\tlinearFree\n.LVL724:\n'
                '\tldr\tr3, [r6, #2220]\n\tadd\tr3, r3, #1\n\tstr\tr3, [r6, #2220]\n')
        tail = '\t.size\tusInstall, .-usInstall\nother:\n\tbl\tlinearFree\n'
        for packed in (False, True):
            stock = head + ('\tbl\tapFinish\n' if packed else '') + tail
            expected = (head.replace('ldr\tr0, [r5, #28]', 'mov\tr0, r5')
                        .replace('bl\tlinearFree', 'bl\tCtrSfxdup_freeWav')
                        .replace('add\tr3, r3, #1', 'add\tr3, r3, r0'))
            if packed:
                expected += '\tbl\tCtrSfxdup_finishPack\n'
            self.assertEqual(adapter.route_sfx_duplicate(stock, packed), expected + tail)
            self.assertEqual(len(expected.splitlines()), len(stock.splitlines()) - len(tail.splitlines()))
            for corrupt in (stock.replace('[r5, #28]', '[r4, #28]'),
                            stock.replace('r3, r3, #1', 'r3, r3, #2')):
                with self.assertRaisesRegex(AssertionError, 'WAV discard'):
                    adapter.route_sfx_duplicate(corrupt, packed)
            with self.assertRaisesRegex(AssertionError, 'pack install'):
                adapter.route_sfx_duplicate(stock, not packed)

    def test_guard_delegates_other_builds(self):
        command = ['gcc', '-c', '/source/ctr_audio_system.c', '-o', 'audio.o',
                   '-DENABLE_WAD16', '-D__3DS__', '-DNDEBUG', '-O2']
        self.assertTrue(adapter.selected(command))
        for flag in command[5:]:
            with self.subTest(flag=flag), mock.patch.object(adapter, 'run', return_value=9) as run:
                other = [arg for arg in command if arg != flag]
                self.assertEqual(adapter.main(['delegate', adapter.MARKER]+other), 9)
                run.assert_called_once_with(['delegate']+other)
        self.assertFalse(adapter.selected([arg.replace('WAD16', 'WAD17') for arg in command]))
        self.assertFalse(adapter.selected([arg.replace('ctr_audio_system.c', 'main.c') for arg in command]))


if __name__ == '__main__':
    unittest.main()
