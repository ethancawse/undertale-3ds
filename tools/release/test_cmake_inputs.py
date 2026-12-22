from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cmake_inputs  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
DR = 'delta' 'rune'


def tree(root, files):
    for name, text in files.items():
        (root / name).parent.mkdir(parents=True, exist_ok=True)
        (root / name).write_text(text, encoding='utf-8')
    return root


class CommandTests(unittest.TestCase):
    def test_quotes_brackets_and_comments_are_read_as_cmake_reads_them(self):
        text = ('# a comment with set(NOT_A_COMMAND)\n'
                'set(A "x ) # not a comment" [[bracket ) arg]] plain) #[[ block\ncomment ]]\n'
                'if(NOT (B))\n'
                '  message("${A}")\n'
                'endif()\n')
        self.assertEqual(cmake_inputs.commands(text), [
            (2, 'set', ['A', '"x ) # not a comment"', '[[bracket ) arg]]', 'plain']),
            (4, 'if', ['NOT', '(', 'B', ')']),
            (5, 'message', ['"${A}"']),
            (6, 'endif', []),
        ])

    def test_an_unclosed_command_is_refused(self):
        with self.assertRaisesRegex(ValueError, 'line 1: set\\( is not closed'):
            cmake_inputs.commands('set(A "b"\n')


class BranchTests(unittest.TestCase):
    def games(self, text):
        ends = 'endif()\n' * sum(line.startswith('if(') for line in text.splitlines())
        reading = cmake_inputs.Reading(ROOT, text=text + 'set(MARK 1)\n' + ends)
        return [c for c in reading.commands if c.args[:1] == ['MARK']][0]

    def test_a_branch_takes_its_game_from_ctrport_game_tests(self):
        both, ut = cmake_inputs.GAMES, frozenset({'undertale'})
        cases = (
            ('if(CTRPORT_GAME STREQUAL "%s")\n' % DR, {DR}, True),
            ('if(NOT CTRPORT_GAME STREQUAL "%s")\n' % DR, ut, True),
            ('if(CTRPORT_GAME STREQUAL "undertale")\nelse()\n', {DR}, True),
            ('if(CTRPORT_GAME STREQUAL "undertale")\nelseif(LAB)\n', {DR}, False),
            ('if(CTRPORT_GAME STREQUAL "%s" AND LAB)\n' % DR, {DR}, False),
            ('if(CTRPORT_GAME STREQUAL "%s" AND LAB)\nelse()\n' % DR, both, False),
            ('if(CTRPORT_GAME STREQUAL "%s" OR LAB)\n' % DR, both, False),
            ('if(LAB)\n', both, False),
        )
        for text, games, only in cases:
            with self.subTest(text=text):
                command = self.games(text)
                self.assertEqual(command.games, frozenset(games))
                self.assertEqual(command.games_only, only)

    def test_guards_are_the_branches_as_written(self):
        command = self.games('if(A) # why\nelseif(NOT B STREQUAL "")\n')
        self.assertEqual(command.guards, ('elseif(NOT B STREQUAL "")',))
        self.assertEqual(self.games('if(A)\nelse()\nif(C)\n').guards, ('else()', 'if(C)'))


class VariableTests(unittest.TestCase):
    def test_a_path_resolves_through_variables_and_refuses_what_cmake_text_cannot_fix(self):
        reading = cmake_inputs.Reading(ROOT, text='set(DIAG "${CMAKE_CURRENT_SOURCE_DIR}/diag")\n'
                                                  'set(PAIR "a;b")\noption(LAB "lab" OFF)\n'
                                                  'set(SITES "" CACHE FILEPATH "sites")\n'
                                                  'set(ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../..")\n'
                                                  'get_filename_component(ROOT_DIR "${ROOT_DIR}" ABSOLUTE)\n'
                                                  'list(APPEND DIAG_LIST "${DIAG}")\n')
        # (text, relative: a source argument, which may name a file in CMAKE_CURRENT_SOURCE_DIR; the paths it names)
        cases = (('${DIAG}/x.inc', False, ['platform/3ds/diag/x.inc']),
                 ('${CMAKE_CURRENT_SOURCE_DIR}/../../engine/src/a.c', False, ['engine/src/a.c']),
                 ('${ROOT_DIR}/engine/src/a.c', False, ['engine/src/a.c']),
                 ('${CMAKE_CURRENT_BINARY_DIR}/gen.h', False, [cmake_inputs.GENERATED]),
                 ('${PAIR}/x', False, [None]), ('${PAIR}/x', True, ['platform/3ds/a', 'platform/3ds/b/x']),
                 ('fixture.c', False, [None]), ('fixture.c', True, ['platform/3ds/fixture.c']),
                 ('../../engine/src/a.c', True, ['engine/src/a.c']),
                 ('${LAB}/x', True, [None]), ('${SITES}', True, [None]), ('${UNSET}/x', True, [None]),
                 ('${DIAG_LIST}', True, [None]), ('${CTRPORT_GAME}.txt', True, ['platform/3ds/undertale.txt']),
                 ('${CMAKE_CURRENT_SOURCE_DIR}/../../../outside', True, [None]), ('/abs/x', True, [None]),
                 ('$<CONFIG>/x', True, [None]))
        for text, relative, want in cases:
            with self.subTest(text=text, relative=relative):
                self.assertEqual(reading.resolve(text, 'undertale', relative=relative), want)


class OwnershipTests(unittest.TestCase):
    """foreign(): a file is the other game's when the other game's build may read it (CMake names it, or one of its
    inputs includes it) and none of this game's inputs does, preprocessor branches read as the build reads them."""

    CMAKE = ('set(ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../engine")\n'
             'target_include_directories(ctrport PRIVATE "${ENGINE_DIR}/src")\n'
             'file(GLOB ENGINE_SOURCES "${ENGINE_DIR}/src/*.c")\n'
             'list(REMOVE_ITEM ENGINE_SOURCES "${ENGINE_DIR}/src/z_dr.c")\n'
             'target_sources(ctrport PRIVATE ${ENGINE_SOURCES})\n'
             'if(CTRPORT_GAME STREQUAL "' + DR + '")\n'
             '    target_sources(ctrport PRIVATE "${ENGINE_DIR}/src/z_dr.c")\n'
             '    target_compile_definitions(ctrport PRIVATE DR_ONLY)\n'
             '    set_property(SOURCE "${ENGINE_DIR}/src/shared.c" APPEND PROPERTY OBJECT_DEPENDS\n'
             '        "${ENGINE_DIR}/src/dr_dep.h")\n'
             'endif()\n')

    def foreign(self, shared, extra=None):
        names = ['engine/src/shared.c', 'engine/src/z_dr.c', 'engine/src/dr_dep.h', 'engine/src/dr_inc.h']
        with tempfile.TemporaryDirectory(dir=ROOT / 'scratch') as directory:
            root = tree(Path(directory), dict({
                cmake_inputs.CMAKE: self.CMAKE, 'engine/src/shared.c': shared, 'engine/src/z_dr.c': 'int dr;\n',
                'engine/src/dr_dep.h': '', 'engine/src/dr_inc.h': '#include "dr_dep.h"\n'}, **(extra or {})))
            return cmake_inputs.foreign(names, 'undertale', root), cmake_inputs.foreign(names, DR, root)

    def test_cmake_names_for_the_other_game_alone(self):
        ut, dr = self.foreign('int shared;\n')
        self.assertEqual(ut, ['engine/src/dr_dep.h', 'engine/src/z_dr.c'])
        self.assertEqual(dr, [])

    def test_an_include_from_an_own_input_keeps_it(self):
        ut, _ = self.foreign('#include "z_dr.c"\n#if 1\n#include "dr_inc.h"\n#endif\n')
        self.assertEqual(ut, [])

    def test_an_include_needing_the_other_games_macro_does_not(self):
        shared = ('#ifdef DR_ONLY\n#include "z_dr.c"\n#endif\n'
                  '#if defined(LAB) && defined(DR_ONLY)\n#include "dr_inc.h"\n#endif\n')
        ut, _ = self.foreign(shared)
        self.assertEqual(ut, ['engine/src/dr_dep.h', 'engine/src/dr_inc.h', 'engine/src/z_dr.c'])
        # Either branch of an || may compile, and a macro a source #defines may be on in any build.
        ut, _ = self.foreign('#if defined(DR_ONLY) || defined(LAB)\n#include "z_dr.c"\n#endif\n')
        self.assertEqual(ut, ['engine/src/dr_dep.h'])
        ut, _ = self.foreign('#ifdef DR_ONLY\n#include "z_dr.c"\n#endif\n',
                             {'engine/src/config.h': '#define DR_ONLY 1\n'})
        self.assertEqual(ut, ['engine/src/dr_dep.h'])

    def test_a_macro_set_per_game_through_a_variable_and_a_file_only_its_branch_includes(self):
        """GAME_WAD_DEFINE's shape: one variable set in each game's branch, one definitions command using it."""
        cmake = ('if(CTRPORT_GAME STREQUAL "undertale")\n    set(WAD ENABLE_WAD16)\n'
                 'elseif(CTRPORT_GAME STREQUAL "' + DR + '")\n    set(WAD ENABLE_WAD17)\nendif()\n'
                 'target_compile_definitions(ctrport PRIVATE ${WAD})\n'
                 'target_sources(ctrport PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../../engine/src/shared.c")\n')
        files = {cmake_inputs.CMAKE: cmake, 'engine/src/dr_inc.h': '#include "dr_dep.h"\n', 'engine/src/dr_dep.h': '',
                 'engine/src/shared.c': '#ifdef ENABLE_WAD17\n#include "dr_inc.h"\n#endif\n'}
        with tempfile.TemporaryDirectory(dir=ROOT / 'scratch') as directory:
            root = tree(Path(directory), files)
            macros = cmake_inputs.macro_games(cmake_inputs.Reading(root))
            names = ['engine/src/shared.c', 'engine/src/dr_inc.h', 'engine/src/dr_dep.h']
            ut, dr = cmake_inputs.foreign(names, 'undertale', root), cmake_inputs.foreign(names, DR, root)
        self.assertEqual(macros, {'ENABLE_WAD16': {'undertale'}, 'ENABLE_WAD17': {DR}})
        self.assertEqual(ut, ['engine/src/dr_dep.h', 'engine/src/dr_inc.h'])
        self.assertEqual(dr, [])

    def test_mentions_keep_the_games_whose_commands_name_a_path(self):
        text = ('if(CTRPORT_GAME STREQUAL "' + DR + '")\n'
                '    set(LAUNCH "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/dr_launch.py")\n'
                '    set(LATER "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/later.py")\n'
                'endif()\n'
                'set(BOTH "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/both.py")\n'
                'message(STATUS "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/said.py")\n'
                'set(USE ${LATER} ${BOTH})\n')
        mentions = cmake_inputs.Reading(ROOT, text=text).mentions()
        self.assertEqual(mentions['tools/dr_launch.py'], {DR})
        self.assertEqual(mentions['tools/both.py'], cmake_inputs.GAMES)
        # UNDERTALE's build reads LATER unset where USE is set: only DELTARUNE's names the file.
        self.assertEqual(mentions['tools/later.py'], {DR})
        self.assertNotIn('tools/said.py', mentions)


class RepositoryTests(unittest.TestCase):
    def test_the_build_is_read_whole(self):
        reading = cmake_inputs.Reading(ROOT)
        self.assertIn('platform/3ds/plain_s.cmake', {c.path for c in reading.commands})
        kinds = {d.kind for d in reading.object_depends()}
        self.assertNotIn('unclassified', kinds)

    @unittest.skipUnless((ROOT / 'tools/release/manifest-dr.txt').is_file(),
                         'Requires the DELTARUNE build inputs omitted from the UNDERTALE source export')
    def test_the_build_identifies_deltarune_only_inputs(self):
        self.assertEqual(cmake_inputs.foreign(['engine/src/z_drhitbox.c', 'platform/3ds/diag/ctr_m0b.inc'],
                                              'undertale'), ['engine/src/z_drhitbox.c'])


if __name__ == '__main__':
    unittest.main()
