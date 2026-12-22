"""No file the product build runs names a fixed devkitPro folder.

devkitPro may sit under the user folder, chosen in the builder; the build then stops at 41% if, for example,
tools/buildcache/sfxlate_object.py runs C:/devkitPro/devkitARM/bin/arm-none-eabi-gcc.exe. Build-time scripts take
the toolchain from the build (the compiler command CMake runs), never a literal install path.

Scope: in either game's source export (tools/release/manifest-ut.txt, manifest-dr.txt), every file that isn't Python,
and every Python file the build drivers reach (import_closure: build.sh, CMake and the scripts they run, with their
imports and opened files). Exported analysis commands that no build runs, tests and comment lines are exempt."""
from pathlib import Path
import re
import sys
import unittest

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import import_closure  # noqa: E402

FIXED = re.compile(r'(?i)(?:\b[a-z]:[\\/]+devkitpro\b|/opt/devkitpro\b|(?<![\w.])/[a-z]/devkitpro\b)')
COMMENT = ('#', '//', '/*', '*', ';', 'REM ', 'rem ')
TEXT = {'.py', '.sh', '.cmake', '.txt', '.c', '.h', '.inc', '.s', '.S', '.ld', '.specs', '.json', '.cfg', '.ini', ''}


def build_files():
    repository, seen = import_closure.Repository(ROOT), set()
    for game, short in (('undertale', 'ut'), ('deltarune', 'dr')):
        manifest = HERE / ('manifest-%s.txt' % short)
        if not manifest.is_file():
            continue  # A public source tree ships only the manifest for its product.
        listed = {line.strip() for line in manifest.read_text(encoding='utf-8').splitlines()
                  if line.strip() and not line.lstrip().startswith('#')}
        reached = import_closure.check(repository, listed, game, entry_points=(), include_exported_python=False)
        seen.update(name for name in listed if not name.endswith('.py'))
        seen.update(name for name in reached['required'] if name in listed)
    return sorted(seen)


def fixed_paths(relative):
    path = ROOT / relative
    if path.suffix not in TEXT or path.name.startswith('test_') or not path.is_file():
        return []
    try:
        text = path.read_text(encoding='utf-8')
    except (UnicodeDecodeError, OSError):
        return []
    return ['%s:%d: %s' % (relative, number, line.strip()) for number, line in enumerate(text.splitlines(), 1)
            if FIXED.search(line) and not line.strip().startswith(COMMENT)]


class NoFixedDevkitProTests(unittest.TestCase):
    def test_the_scan_sees_the_build_scripts(self):
        files = build_files()
        for expected in ('platform/3ds/build.sh', 'platform/3ds/CMakeLists.txt', 'tools/buildcache/sfxlate_object.py',
                         'tools/analysis/promonotice_compile.py', 'tools/analysis/vine_old_parent.py'):
            self.assertIn(expected, files)
        self.assertNotIn('tools/analysis/check_layout.py', files)   # an exported analysis command no build runs
        self.assertTrue(FIXED.search("ARM = Path('C:/devkitPro/devkitARM/bin')"))
        self.assertTrue(FIXED.search('BIN = "/opt/devkitpro/devkitARM/bin"'))
        self.assertTrue(FIXED.search('/c/devkitPro/msys2'))
        self.assertFalse(FIXED.search('"$DEVKITPRO/cmake/3DS.cmake"'))

    def test_no_build_file_names_a_fixed_devkitpro_folder(self):
        files = build_files()
        self.assertTrue(files, 'no product build files to scan')
        hits = [hit for relative in files for hit in fixed_paths(relative)]
        self.assertEqual(hits, [], 'build-time files must take the toolchain from the build, not a fixed folder')


if __name__ == '__main__':
    unittest.main()
