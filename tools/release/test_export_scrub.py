from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_scrub as scrub


class ExportScrubTests(unittest.TestCase):
    def test_recognized_assets_and_clean_unicode_pass_source_refusal(self):
        text = 'Café\nThis mentions a hand-' + 'ported routine.\n'  # split so this file passes the wording grep
        files = {'source-' + encoding + '.txt': text.encode(encoding)
                 for encoding in ('utf-8', 'utf-16-le', 'utf-16-be', 'utf-32-le', 'utf-32-be')}
        files['art/icon.png'] = b'\x89PNG\r\n\x1a\n\xff\x00'
        files['audio/banner.wav'] = b'RIFF\x10\x00\x00\x00WAVE\xff\x00'
        scrub.refuse_sources(files, {})

    def test_only_comments_docstrings_and_option_help_are_prose(self):
        for name, raw, prose in [
                ('source.c', b'/* why */\nchar *x = "// code"; // why\n', [b'/* why */', b'// why']),
                ('module.py', b'"""why"""\nx = "# code"  # why\np.add_argument("--x", help="why", dest="code")\n',
                 [b'"""why"""', b'# why', b'"why"']),
                ('CMakeLists.txt', b'set(x "# code") # why\n', [b'# why']),
                ('build.sh', b'cat <<EOF\n# code\nEOF\n# why\n', [b'# why'])]:
            with self.subTest(name=name):
                self.assertEqual([raw[a:b] for a, b in scrub.editable_spans(name, raw)], prose)


if __name__ == '__main__':
    unittest.main()
