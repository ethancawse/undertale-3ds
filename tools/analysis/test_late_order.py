"""Single late-order contract and negative controls with a small ARM linker fixture."""
import ast
import copy
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import late_order
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'buildcache'))
from devkit_tools import arm_tools


class LateOrderTests(unittest.TestCase):
    def test_registry_matches_linker_fragment(self):
        errors = late_order.check(late_order.LD.read_text(encoding='utf-8'), late_order.load())
        self.assertEqual(errors, [], '\n'.join(errors))

    def test_heat_adapter_uses_its_appended_area(self):
        adapter = (late_order.ROOT / 'platform/3ds/diag/ctr_m0b.inc').read_text(encoding='utf-8')
        linker = late_order.LD.read_text(encoding='utf-8')
        self.assertRegex(adapter, r'#define M0B_HEAT_CODE [^\n]*section\("\.text_heat"\)')
        self.assertRegex(adapter, r'static M0B_HEAT_CODE int32_t m0bHeatRead\(')
        self.assertEqual(late_order.section_inputs(linker, '.late.text.heat'),
                         ['*(.text_heat)', '*(.rodata_heat)', '*(.rodata.heat)'])
        self.assertFalse(any('.text_heat' in selector for selector in late_order.linker_inputs(linker, 'text')))

    def test_cold_insertion_fails_even_when_the_linker_and_registry_agree(self):
        base = late_order.load()
        text = late_order.LD.read_text(encoding='utf-8')
        anchors = base['cold']['release']
        selector = anchors.pop()
        line = '    ' + selector + '\n'
        text = text.replace(line, '')
        start, end = '    ' + anchors[0] + '\n', '    ' + anchors[-1] + '\n'
        inserted = text.replace(start, start + line)
        self.assertIn('late-order.json cold release', late_order.check(inserted, base)[0])
        updated = copy.deepcopy(base)
        updated['cold']['release'].insert(1, selector)
        self.assertIn('must follow landing order', late_order.check(inserted, updated)[0])
        self.assertIn('existing selectors must stay in place',
                      late_order.check_cold_append(updated['cold'], base['cold'])[0])
        updated['cold']['release'] = [*anchors, selector]
        appended = text.replace(end, end + line)
        self.assertEqual(late_order.check(appended, updated), [])
        self.assertEqual(late_order.check_cold_append(updated['cold'], base['cold']), [])

    def link_cold_word(self, source, name, flags):
        assembler, linker = arm_tools('as', 'ld')
        block = late_order.COLD_SECTION.search(source).group()
        guard = re.search(r'^  ASSERT\(__cold_unlisted_end[^\n]+\n[^\n]+\)', source, re.M).group()
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            script = root / 'cold.ld'
            script.write_text('SECTIONS { . = 0x1000;\n' + block + '\n' + guard + '\n}\n', encoding='ascii')
            source_file, obj, elf = (root / f'cold.{suffix}' for suffix in ('s', 'o', 'elf'))
            source_file.write_text(f'.section {name}, "{flags}", %progbits\n.word 1\n', encoding='ascii')
            subprocess.run([assembler, '-o', str(obj), str(source_file)], check=True,
                           stdin=subprocess.DEVNULL, timeout=20)
            return subprocess.run([linker, '-T', str(script), '-o', str(elf), str(obj)],
                                  stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=20)

    def test_cold_linker_assert_rejects_an_unlisted_input(self):
        source = late_order.LD.read_text(encoding='utf-8')
        for name, flags, expected in (('.text.cold.log_rotation', 'ax', True),
                                      ('.text.cold.unlisted_probe', 'ax', False),
                                      ('.rodata.cold.unlisted_probe', 'a', False)):
            with self.subTest(name=name):
                result = self.link_cold_word(source, name, flags)
                self.assertEqual(result.returncode == 0, expected, result.stderr)
                if not expected:
                    self.assertIn('an unlisted .text.cold/.rodata.cold input', result.stderr)

    def test_closed_cold_tenants_reject_an_extra_input_that_fits(self):
        source = late_order.LD.read_text(encoding='utf-8')
        for name, flags, group, boundary in (
            ('.text.cold.spare', 'ax', 'release', late_order.COLD_DEV_MARK),
            ('.rodata.cold.spare', 'a', 'release', late_order.COLD_DEV_MARK),
            ('.text.cold.devonly.storepack', 'ax', 'devonly', late_order.COLD_CATCH[0]),
        ):
            with self.subTest(name=name):
                registry = late_order.load()
                selector = f'*({name})'
                registry['cold'][group].append(selector)
                added = source.replace(boundary, f'{selector}\n    {boundary}')
                result = self.link_cold_word(added, name, flags)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(late_order.check_cold_append(registry['cold'], late_order.load()['cold']), [])
                self.assertEqual(late_order.check(added, registry),
                                 [f'cold order: {selector} is outside the closed {group} tenant list'])

    def test_closed_cold_tenants_cover_source_attributes_macros_and_asm(self):
        source = {
            'probe.c': '/* UT_EVENT_TEXT(comment) */\n'
                       'UT_EVENT_TEXT(storepack) int known(void);\n'
                       'UT_EVENT_RODATA(spare) int extra;\n'
                       '__attribute__((section(".text.cold." "another"))) int third(void);\n',
            'probe.S': '.section .text.cold.spare, "ax"\n',
        }
        self.assertEqual(late_order.check_cold_sources(source), [
            'probe.S:1: .text.cold.spare is outside the closed cold tenant list',
            'probe.c:3: .rodata.cold.spare is outside the closed cold tenant list',
            'probe.c:4: .text.cold.another is outside the closed cold tenant list',
        ])

    def test_missing_entry_reports_the_one_registry_and_exact_selector(self):
        registry = late_order.load()
        # The last plain selector before repack_test (a per-model unit's own selector also fails its unit check).
        plain = [e for e in registry['text'][:registry['text'].index('*(.repack_test)')]
                 if not any(unit in e for unit in registry.get('per_model', []))]
        missing = plain[-1]
        registry['text'].remove(missing)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'missing.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            result = subprocess.run([sys.executable, '-I', str(Path(late_order.__file__)),
                '--registry', str(path)], stdin=subprocess.DEVNULL, capture_output=True,
                text=True, timeout=300)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertEqual(len(result.stdout.splitlines()), 1)
        self.assertIn('FAIL: late-order.json text input', result.stdout)
        self.assertIn('linker has ' + missing, result.stdout)
        self.assertEqual(result.stderr, '')

    def test_each_region_rejects_missing_duplicate_and_reordered_entries(self):
        text, registry = late_order.LD.read_text(encoding='utf-8'), late_order.load()
        for kind in late_order.KINDS:
            for mutation in ('missing', 'duplicate', 'swapped'):
                with self.subTest(kind=kind, mutation=mutation):
                    changed = copy.deepcopy(registry)
                    entries = changed[kind]
                    if mutation == 'missing':
                        entries.pop(2)
                    elif mutation == 'duplicate':
                        entries.insert(2, entries[2])
                    else:
                        entries[2], entries[3] = entries[3], entries[2]
                    errors = late_order.check(text, changed)
                    self.assertEqual(len(errors), 1)
                    self.assertIn('late-order.json ' + kind + ' input', errors[0])

    def test_keep_wrapper_and_object_selector_are_part_of_the_contract(self):
        registry, text = late_order.load(), late_order.LD.read_text(encoding='utf-8')
        for old, new in (('KEEP(*(.text_credclip))', '*(.text_credclip)'),
                         ('*z_hitcheck.o(.text .text.* .rodata .rodata.*)',
                          '*z_other.o(.text .text.* .rodata .rodata.*)')):
            with self.subTest(old=old):
                errors = late_order.check(text.replace(old, new), registry)
                self.assertEqual(len(errors), 1)
                self.assertIn(new, errors[0])

    def test_a_future_append_needs_only_registry_and_linker_changes(self):
        registry, text = late_order.load(), late_order.LD.read_text(encoding='utf-8')
        appended = 'KEEP(*(.text_future_lane))'
        point = registry['text'].index('*(.repack_test)')
        registry['text'].insert(point, appended)
        self.assertEqual(len(late_order.check(text, registry)), 1)
        text = text.replace('    *(.repack_test)', '    ' + appended + '\n    *(.repack_test)')
        self.assertEqual(late_order.check(text, registry), [])
        with mock.patch.object(late_order, 'load', return_value=registry):
            self.assertIn(appended, late_order.inputs(start='*(.text_hplcopy)', stop='*(.repack_test)'))
            self.assertIn('.text_future_lane', late_order.inputs(start='*(.text_dlgblank)',
                stop='*(.repack_test)', view='sections'))
            self.assertNotIn(appended, late_order.inputs(view='stars'))

    def test_multiline_selectors_and_comments_do_not_change_the_order(self):
        text = '  .late.text . :\n  {\n *foo.o(.text\n .rodata) /* ignored */\n KEEP(*(.text_probe))\n  }\n'
        self.assertEqual(late_order.linker_inputs(text, 'text'),
                         ['*foo.o(.text .rodata)', 'KEEP(*(.text_probe))'])

    def test_tail_registries_are_not_copied_back_into_tests(self):
        duplicated = []
        for folder in ('analysis', 'audio', 'release'):
            for path in (late_order.ROOT / 'tools' / folder).glob('test_*.py'):
                tree = ast.parse(path.read_text(encoding='utf-8'))
                for node in ast.walk(tree):
                    if isinstance(node, (ast.List, ast.Tuple, ast.Set)):
                        selectors = [part.value for part in node.elts if isinstance(part, ast.Constant)
                            and isinstance(part.value, str) and part.value.startswith(
                                ('*(', '*z_', 'KEEP(*', '.text_', '.text.', '.rodata.', '.bss.'))]
                        if len(selectors) > 10:
                            duplicated.append('%s:%d' % (path.relative_to(late_order.ROOT), node.lineno))
        self.assertEqual(duplicated, [], 'Use late-order.json slices: ' + ', '.join(duplicated))


SOURCE = 'platform/3ds/source/probe.c'


def per_model(kinds=('text',), keep=False):
    """Live registry plus one per-model unit 'probe' with both names for each kind, and a source using it."""
    registry = copy.deepcopy(late_order.load())
    registry['per_model'] = ['probe']  # live units' sources are not in these trees
    registry['old_late_text'] = []
    body = ['#include "ctr_place.h"\n']
    for kind in kinds:
        aac, late = late_order.place_names(kind, 'probe')
        registry['aac_' + kind].append(aac)
        # A unit's text goes above the composer tail (late_order.append_point); the other lists have no tail.
        registry[kind].insert(late_order.append_point(registry, kind), ('KEEP(*(%s))' if keep else '*(%s)') % late)
        body.append('static int %s probe_%s(void) { return 1; }\n'
                    % ('UT_COLD_TEXT(probe)' if kind == 'text' else 'UT_COLD_RODATA( probe )', kind))
    return registry, {SOURCE: ''.join(body)}

# A backslash-newline inside an escape (C splices before it reads the escape), and three
# short literal-valued macros. Both compile to .text_probe; the first is plain once spliced, the second is the map's.
F3R4_SOURCES = {
    'hex escape split': '__attribute__((section("\\x2\\\ne" "text_probe"))) int bad(void) { return 2; }\n',
    'octal escape split': '__attribute__((section("\\05\\\n6text_probe"))) int bad(void) { return 2; }\n',
    'escape backslash split': '__attribute__((section("\\\\\nx2etext_probe"))) int bad(void) { return 2; }\n',
}
F3R5_SOURCE = ('#define A ".te"\n#define B "xt_pr"\n#define C "obe"\n'
               '__attribute__((section(A B C))) int bad(void) { return 2; }\n')


class PerModelTests(unittest.TestCase):
    def check(self, registry, sources):
        return late_order.check_per_model(registry, sources)

    def assertOneError(self, errors, *parts):
        self.assertEqual(len(errors), 1, errors)
        for part in parts:
            self.assertIn(part, errors[0])

    def test_live_tree_passes_and_the_header_is_not_scanned(self):
        sources = late_order.read_sources()
        self.assertNotIn(late_order.PLACE_HEADER, sources)
        self.assertTrue((late_order.ROOT / late_order.PLACE_HEADER).is_file())
        self.assertGreater(sum(path.startswith('engine/src/') for path in sources), 100)
        self.assertGreater(sum(path.startswith('platform/3ds/source/') for path in sources), 100)
        self.assertEqual(self.check(late_order.load(), sources), [])

    def test_complete_pairs_pass_in_both_late_forms(self):
        for kinds in (('text',), ('rodata',), ('text', 'rodata')):
            for keep in (False, True):
                with self.subTest(kinds=kinds, keep=keep):
                    self.assertEqual(self.check(*per_model(kinds, keep)), [])

    def test_a_missing_name_fails_on_either_side(self):
        for kind in late_order.PLACE_KINDS:
            aac, late = late_order.place_names(kind, 'probe')
            registry, sources = per_model((kind,))
            registry['aac_' + kind].remove(aac)
            with self.subTest(kind=kind, missing='aac'):
                errors = self.check(registry, sources)
                self.assertIn('add ' + aac, errors[0])
                self.assertTrue(any('UT_COLD_%s(probe): unit probe has no registered' % kind.upper() in e
                                    for e in errors), errors)
            registry, sources = per_model((kind,))
            registry[kind].remove('*(%s)' % late)
            with self.subTest(kind=kind, missing='late'):
                self.assertOneError(self.check(registry, sources), 'add ' + late + ' in late ' + kind)

    def test_duplicate_misplaced_or_object_scoped_late_names_fail(self):
        late = '*(.text_probe)'
        mutants = {
            'duplicate late': lambda r: r['text'].append(late),
            'duplicate keep': lambda r: r['text'].append('KEEP(%s)' % late),
            'wrong list': lambda r: r['rodata'].append(late),
            'object scoped': lambda r: r['text'].append('*probe.o(.text_probe)'),
            'replaced by object scope': lambda r: r['text'].__setitem__(r['text'].index(late), '*p.o(.text_probe)'),
        }
        for name, mutate in mutants.items():
            registry, sources = per_model()
            mutate(registry)
            with self.subTest(name):
                self.assertOneError(self.check(registry, sources), 'must be one late text selector')
        registry, sources = per_model()
        registry['aac_text'].append('.aacout.text.probe')
        self.assertOneError(self.check(registry, sources), 'listed 2 times in aac_text')

    def test_similar_names_are_other_sections(self):
        registry, sources = per_model()
        registry['text'].append('*(.text_probe_late)')
        registry['aac_text'].append('.aacout.text.probe.late')
        sources['engine/src/other.c'] = 'static int __attribute__((section(".text_probe_late"))) f(void);\n'
        self.assertEqual(self.check(registry, sources), [])

    def test_overlapping_names_keep_boundaries_and_diagnostic_order(self):
        registry, sources = per_model()
        unit = 'probe_more'
        aac, late = late_order.place_names('text', unit)
        registry['per_model'].append(unit)
        registry['aac_text'].append(aac)
        registry['text'].insert(late_order.append_point(registry), f'*({late})')
        path = 'engine/src/overlap.c'
        sources[path] = (
            'UT_COLD_TEXT(probe_more) int longer(void);\n'
            '#define PREFIX ".text_"\n'
            '#define JOIN "\\056te" /* gap */ "xt_probe" "_more"\n'
            'int a = STR(.text_probe_more .text_probe .text_probe_more);\n'
            'int b = STR(x.text_probe .text_probe_more.tail);\n'
            'const char *near = "x.text_probe .text_probe_more.tail";\n'
        )
        warnings = []
        self.assertEqual(late_order.check_per_model(registry, sources, warnings), [
            f'{path}:{line}: {name} is spelled by hand; use the ctr_place.h macro so both models place it'
            for line, name in ((3, late), (4, late), (4, '.text_probe'), (4, late))
        ])
        self.assertEqual(warnings, [
            f"{path}:2: '.text_' may be a piece of {name} joined by a macro, # or #define this lint cannot read; "
            f'use UT_COLD_TEXT({unit}) (advisory: the Old map check decides)'
            for name, unit in (('.text_probe', 'probe'), (late, 'probe_more'))
        ])

    def test_a_unit_with_no_names_fails(self):
        registry = copy.deepcopy(late_order.load())
        registry['per_model'] = ['probe']
        self.assertOneError(self.check(registry, {}), 'per_model probe: registers neither')

    def test_registered_kind_without_a_use_fails(self):
        registry, sources = per_model(('text', 'rodata'))
        sources[SOURCE] = sources[SOURCE].replace('UT_COLD_RODATA( probe )', '')
        self.assertOneError(self.check(registry, sources), 'rodata is registered but no source uses '
                            'UT_COLD_RODATA(probe)')
        sources[SOURCE] = sources[SOURCE].replace('UT_COLD_TEXT(probe)', '/* UT_COLD_TEXT(probe) */')
        self.assertEqual(len(self.check(registry, sources)), 2)

    def test_uses_must_name_a_registered_unit_and_kind(self):
        mutants = {
            'unregistered unit': ('UT_COLD_TEXT(probe)', 'UT_COLD_TEXT(probe) UT_COLD_TEXT(other)',
                                  'unit other has no registered text'),
            'unregistered kind': ('UT_COLD_TEXT(probe)', 'UT_COLD_TEXT(probe) UT_COLD_RODATA(probe)',
                                  'unit probe has no registered rodata'),
            'two names': ('UT_COLD_TEXT(probe)', 'UT_COLD_TEXT(probe) UT_COLD_TEXT(probe x)', 'one plain unit name'),
            'no argument': ('UT_COLD_TEXT(probe)', 'UT_COLD_TEXT(probe) UT_COLD_TEXT', 'one plain unit name'),
            'nested': ('UT_COLD_TEXT(probe)', 'UT_COLD_TEXT(probe) UT_COLD_TEXT(N(probe))', 'one plain unit name'),
        }
        for name, (old, new, message) in mutants.items():
            registry, sources = per_model()
            sources[SOURCE] = sources[SOURCE].replace(old, new)
            with self.subTest(name):
                self.assertOneError(self.check(registry, sources), SOURCE + ':2: ', message)

    def test_hand_spelled_section_names_fail_outside_comments(self):
        for name in ('.text_probe', '.aacout.text.probe'):
            for where in ('engine/src/hand.c', 'platform/3ds/source/hand.h', 'engine/src/hand.inc'):
                registry, sources = per_model()
                sources[where] = '\nstatic int __attribute__((section("%s"))) g(void);\n' % name
                with self.subTest(name=name, where=where):
                    self.assertOneError(self.check(registry, sources), where + ':2: ' + name + ' is spelled by hand')
            registry, sources = per_model()
            sources['engine/src/note.c'] = '// %s\n/* "%s" */\nint x;\n' % (name, name)
            self.assertEqual(self.check(registry, sources), [])

    def test_joined_or_escaped_literals_are_read_as_c_reads_them(self):
        spellings = {
            'adjacent': 'section(".text_" "probe")',
            'three pieces': 'section(".te" "xt_pr" "obe")',
            'comment between': 'section(".text_" /* x */ "probe")',
            'line comment between': 'section(".text_" // x\n "probe")',
            'continued': '\\\n section(".text_" \\\n "probe")',
            'hex escape': 'section(".text_\\x70robe")',
            'octal escape': 'section("\\056text_probe")',
            'universal escape': 'section(".text_\\u0070robe")',
            'spliced': 'section(".text_pr\\\nobe")',
            'spliced hex escape': 'section(".text_\\x7\\\n0robe")',
            'spliced octal escape': 'section(".text_\\16\\\n0robe")',
            'prefixed': 'section(u8".text_" "probe")',
            'aac name joined': 'section(".aacout.text." "probe")',
            'assembler': '__asm__(".pushsection .text_probe,\\"ax\\"")',
            'stringized tokens': 'section(STR(.text_probe))',
        }
        for name, attr in spellings.items():
            registry, sources = per_model()
            sources['engine/src/hand.c'] = '\nstatic int __attribute__((%s)) g(void);\n' % attr
            with self.subTest(name):
                errors = self.check(registry, sources)
                self.assertOneError(errors, 'engine/src/hand.c:', 'is spelled by hand')
                self.assertTrue(re.search(r'\.(text_|aacout\.text\.)probe is spelled', errors[0]), errors)
        others = {
            'other section joined': 'section(".text_" "probe_late")',
            'other escape': 'section(".text_\\x70robes")',
            'string then char': 'f(".text_", \'p\', "robe")',
            'call arguments': 'f(".text_", "probe")',
            'name in a log line': 'printf("probe %d", 1)',
        }
        for name, attr in others.items():
            registry, sources = per_model()
            sources['engine/src/other.c'] = '\nint g(void) { return %s; }\n' % attr
            with self.subTest(name):
                self.assertEqual(self.check(registry, sources), [])

    def test_pieces_a_macro_or_define_joins_warn(self):  # advisory
        pieces = {
            'stringizing macro': ('#define SEC(x) ".text_" #x\nint __attribute__((section(SEC(probe)))) g(void);\n',
                                  "'.text_' is a piece of .text_probe"),
            'prefix in a define': ('#define PRE ".text_"\n', "'.text_' is a piece of .text_probe"),
            'suffix after a macro': ('int __attribute__((section(PRE "probe"))) g(void);\n',
                                     "'probe' is a piece of .aacout.text.probe"),
            'suffix in a define': ('#define NAME "probe"\n', "'probe' is a piece of .aacout.text.probe"),
            'aac prefix by macro': ('int __attribute__((section(".aacout.text." UNIT))) g(void);\n',
                                    "'.aacout.text.' is a piece of .aacout.text.probe"),
            'continued define': ('#define SEC \\\n    ".text_pr"\n', "'.text_pr' is a piece of .text_probe"),
            'function-like define': ('#define PRE() ".text_"\n', "'.text_' is a piece of .text_probe"),
            'continued function-like define': ('#define PRE() \\\n    ".text_"\n',
                                               "'.text_' is a piece of .text_probe"),
        }
        for name, (source, message) in pieces.items():
            registry, sources = per_model()
            sources['engine/src/piece.c'] = source
            with self.subTest(name):
                warnings = []
                self.assertEqual(late_order.check_per_model(registry, sources, warnings), [])
                self.assertTrue(warnings and all('engine/src/piece.c:' in w and 'joined by a macro' in w and
                                                 'advisory' in w for w in warnings), warnings)
                self.assertTrue(any(message.replace(' is a ', ' may be a ') in w for w in warnings), warnings)
        for source in ('#define LOG "probe: %d"\n', '#define DOT "."\n', '#define T ".text"\n', '#define S "obe"\n',
                       'int g(void) { return f(".text_"); }\n', '#include "probe.h"\n'):
            registry, sources = per_model()
            sources['engine/src/fine.c'] = source
            with self.subTest(source=source):
                warnings = []
                self.assertEqual(late_order.check_per_model(registry, sources, warnings), [])
                self.assertEqual(warnings, [])

    def test_spliced_escapes_are_plain_and_short_macros_are_the_maps(self):
        for name, source in F3R4_SOURCES.items():
            registry, sources = per_model()
            sources['engine/src/hand.c'] = source
            with self.subTest(name):
                self.assertOneError(self.check(registry, sources), 'engine/src/hand.c:1: .text_probe is spelled')
        registry, sources = per_model()  # pieces no macro rule can see: late_floor_gate.py's Old map check
        sources['engine/src/hand.c'] = F3R5_SOURCE
        warnings = []
        self.assertEqual(late_order.check_per_model(registry, sources, warnings), [])

    def test_splice_keeps_source_lines(self):
        text, joins = late_order.splice('a\\\nb\nc\\\r\n\\\nd\ne')
        self.assertEqual(text, 'ab\ncd\ne')
        self.assertEqual([late_order.line_of(text, joins, text.index(c)) for c in 'abcde'], [1, 2, 3, 5, 6])

    def test_a_macro_name_in_a_string_or_char_is_no_use(self):
        for body in ('const char *note = "UT_COLD_TEXT(probe)";\n', 'int c = \'UT_COLD_TEXT(probe)\';\n',
                     'const char *n = "a" "UT_COLD_TEXT(probe)";\n'):
            registry, sources = per_model()
            sources[SOURCE] = body
            with self.subTest(body=body):
                self.assertOneError(self.check(registry, sources), 'text is registered but no source uses '
                                    'UT_COLD_TEXT(probe)')
        registry, sources = per_model()  # a use in a string does not count as an unregistered use either
        sources['engine/src/note.c'] = 'const char *note = "UT_COLD_TEXT(other)";\n'
        self.assertEqual(self.check(registry, sources), [])

    def test_lexer_joins_only_string_sequences(self):
        code, runs = late_order.lex(late_order.splice('a = "x" /* c */ "y" \\\n "z"; f(\'q\', "w"); "u" + "v";'
                                                      '\n// "no"\n')[0])
        self.assertEqual([v for _, _, v in runs], ['xyz', 'w', 'u', 'v'])
        self.assertNotIn('"', code)
        self.assertEqual(code.count('\n'), 2)
        self.assertEqual([v for _, _, v in late_order.lex('"a" \'b\' "c"')[1]], ['a', 'c'])
        self.assertEqual(late_order.decode_literal(r'\x41\101A\n\q\\'), 'AAA\nq\\')

    def test_cli_on_the_review_sources(self):  # the full command line
        registry, _ = per_model()
        ld = (late_order.ROOT / 'platform/3ds/late_reserve.ld').read_text(encoding='utf-8')
        at = late_order.append_point(registry) - 1  # the probe: the last unit above the composer tail
        previous, probe = registry['text'][at - 1:at + 1]
        # the last live line may end in a comment (exitcrash's *(.text.late.exitcrash) /* ... */)
        anchors = list(re.finditer(r'^    %s(?: /\*[^\n]*?\*/)?\n' % re.escape(previous), ld, re.M))
        self.assertEqual(len(anchors), 1)
        ld = ld[:anchors[0].end()] + f'    {probe}\n' + ld[anchors[0].end():]
        good = '#include "ctr_place.h"\nUT_COLD_TEXT(probe) int good(void) { return 1; }\n'
        cases = {
            'clean': (good, 0, []),
            'joined literal': (good + '__attribute__((section(".text_" "probe"))) int bad(void) { return 2; }\n', 1,
                               ['FAIL: platform/3ds/source/probe.c:3: .text_probe is spelled by hand; use the '
                                'ctr_place.h macro so both models place it']),
            'use only in a string': ('const char *note = "UT_COLD_TEXT(probe)";\n', 1,
                                     ['FAIL: per_model probe: text is registered but no source uses '
                                      'UT_COLD_TEXT(probe)']),
            'hex escape split': (good + F3R4_SOURCES['hex escape split'], 1,
                                 ['FAIL: platform/3ds/source/probe.c:3: .text_probe is spelled by hand; use the '
                                  'ctr_place.h macro so both models place it']),
            'macro piece': (good + '#define PRE ".text_"\n', 0,
                            ["WARN: platform/3ds/source/probe.c:3: '.text_' may be a piece of .text_probe joined by "
                             'a macro, # or #define this lint cannot read; use UT_COLD_TEXT(probe) (advisory: the '
                             'Old map check decides)']),
            'short macros (the map gate)': (good + F3R5_SOURCE, 0, []),
        }
        for name, (source, rc, lines) in cases.items():
            with tempfile.TemporaryDirectory() as folder, self.subTest(name):
                folder = Path(folder)
                for top in late_order.SOURCE_DIRS:
                    (folder / top).mkdir(parents=True)
                (folder / SOURCE).write_bytes(source.encode('utf-8'))
                (folder / 'unit.json').write_bytes(json.dumps(registry).encode('utf-8'))
                (folder / 'late.ld').write_bytes(ld.encode('utf-8'))
                result = subprocess.run([sys.executable, '-I', str(Path(late_order.__file__)), '--registry',
                                         str(folder / 'unit.json'), '--ld', str(folder / 'late.ld'), '--root',
                                         str(folder)],
                                        stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
                self.assertEqual(result.returncode, rc, result.stdout + result.stderr)
                if lines:
                    self.assertEqual(result.stdout.splitlines()[:len(lines)], lines)
                if rc:
                    self.assertEqual(result.stdout.splitlines(), lines)
                else:
                    self.assertIn('and 1 per-model unit(s).', result.stdout)

    def test_comment_stripping_keeps_strings_and_lines(self):
        text = 'a // "x"\n"/* not */" /* b\nc */ \'"\' d\n'
        stripped = late_order.strip_comments(text)
        self.assertEqual(stripped.count('\n'), text.count('\n'))
        self.assertIn('"/* not */"', stripped)
        self.assertIn('\'"\' d', stripped)
        self.assertNotIn('"x"', stripped)
        self.assertNotIn('c */', stripped)

    def test_registry_rejects_bad_per_model_lists(self):
        mutants = {
            'missing key': lambda r: r.pop('per_model'),
            'not a list': lambda r: r.__setitem__('per_model', 'probe'),
            'duplicate': lambda r: r.__setitem__('per_model', ['probe', 'probe']),
            'dotted': lambda r: r.__setitem__('per_model', ['probe.late']),
            'empty name': lambda r: r.__setitem__('per_model', ['']),
            'number': lambda r: r.__setitem__('per_model', [7]),
        }
        for name, mutate in mutants.items():
            registry = copy.deepcopy(late_order.load())
            mutate(registry)
            with tempfile.TemporaryDirectory() as folder, self.subTest(name):
                path = Path(folder) / 'bad.json'
                path.write_text(json.dumps(registry), encoding='utf-8')
                with self.assertRaises(ValueError):
                    late_order.load(path)

    def test_registry_rejects_unknown_or_duplicate_old_text_overrides(self):
        for overrides in (['unknown'], ['bstall', 'bstall'], 'bstall', [7]):
            registry = copy.deepcopy(late_order.load())
            registry['old_late_text'] = overrides
            with tempfile.TemporaryDirectory() as folder, self.subTest(overrides=overrides):
                path = Path(folder) / 'bad.json'
                path.write_text(json.dumps(registry), encoding='utf-8')
                with self.assertRaisesRegex(ValueError, 'old_late_text'):
                    late_order.load(path)

    def test_cli_runs_the_per_model_check(self):
        registry = copy.deepcopy(late_order.load())
        registry['per_model'].append('probe')
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'unit.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            result = subprocess.run([sys.executable, '-I', str(Path(late_order.__file__)), '--registry', str(path)],
                                    stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertEqual(result.stdout.splitlines(), ['FAIL: per_model probe: registers neither text nor rodata names'])

    def test_cli_rejects_a_header_registry_override_mismatch(self):
        registry = copy.deepcopy(late_order.load())
        registry['old_late_text'] = []
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'unit.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            result = subprocess.run([sys.executable, '-I', str(Path(late_order.__file__)), '--registry', str(path)],
                                    stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('old_late_text: registry and ctr_place.h named overrides differ', result.stdout)


class ComposerTailTests(unittest.TestCase):
    """The composer test build's inputs are the LAST late text inputs, under late_reserve.ld's COMPOSER TAIL comment,
    and every unit appends ABOVE that comment."""
    TAIL = ['*(.text_m0b)', '*(.text.compose_cold)', '*(.text.compose_hot)', '*(.text_m0b_lean)']

    def setUp(self):
        self.registry = late_order.load()
        self.text = late_order.LD.read_text(encoding='utf-8')
        self.first = '    ' + self.TAIL[0] + '\n'
        self.last = '    ' + self.TAIL[-1] + '\n'

    def load_copy(self, registry):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'registry.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            return late_order.load(path)

    def test_live_tree_ends_with_the_tail_under_one_comment(self):
        self.assertEqual(self.registry['composer_tail'], self.TAIL)
        self.assertEqual(self.registry['text'][-4:], self.TAIL)
        self.assertEqual(late_order.below_composer_mark(self.text), (1, self.TAIL))
        self.assertEqual(late_order.check_composer_tail(self.text, self.registry), [])
        self.assertEqual(late_order.composer_tail_sections(self.registry),
                         ['.text_m0b', '.text.compose_cold', '.text.compose_hot', '.text_m0b_lean'])
        self.assertEqual(self.text.count(self.first), 1)
        self.assertEqual(self.text.count(self.last), 1)

    def test_a_unit_appended_below_the_comment_fails_in_both_files(self):
        # The fixture appends an input at the very end of both files, after the tail marker.
        # before the tail. The order check alone passes it (both files agree); the tail pin refuses each file.
        unit = '*(.text_future_unit)'
        registry = copy.deepcopy(self.registry)
        registry['text'].append(unit)
        text = self.text.replace(self.last, self.last + '    ' + unit + '\n')
        self.assertEqual(late_order.check(text, registry), [], 'the order check alone does not see it')
        with self.assertRaisesRegex(ValueError, 'units append ABOVE the composer tail'):
            self.load_copy(registry)
        errors = late_order.check_composer_tail(text, registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('Units append ABOVE the comment, never below it (move *(.text_future_unit) up)', errors[0])
        # Inside the tail (between two of its inputs) is below the comment too.
        inside = self.text.replace(self.last, '    ' + unit + '\n' + self.last)
        self.assertEqual(len(late_order.check_composer_tail(inside, self.registry)), 1)

    def test_a_unit_appended_above_the_comment_passes(self):
        unit = '*(.text_future_unit)'
        registry = copy.deepcopy(self.registry)
        registry['text'].insert(len(registry['text']) - 4, unit)
        mark = self.text.index('/* ' + late_order.COMPOSER_MARK)
        line = self.text.rfind('\n', 0, mark) + 1
        text = self.text[:line] + '    ' + unit + '\n' + self.text[line:]
        self.assertEqual(self.load_copy(registry)['text'][-5:], [unit] + self.TAIL)
        self.assertEqual(late_order.check(text, registry), [])
        self.assertEqual(late_order.check_composer_tail(text, registry), [])

    def test_the_comment_is_required_once_and_directly_above_the_tail(self):
        mark = self.text.index('/* ' + late_order.COMPOSER_MARK)
        end = self.text.index('*/', mark) + 2
        comment = self.text[mark:end]
        missing = self.text[:mark] + self.text[end:]
        self.assertIn('exactly one', late_order.check_composer_tail(missing, self.registry)[0])
        twice = self.text.replace(self.last, comment + '\n' + self.last)
        self.assertIn('exactly one', late_order.check_composer_tail(twice, self.registry)[0])
        # The comment moved down past the tail's first input: that input is no longer under it.
        moved = (self.text[:mark] + self.text[end:]).replace(self.first, self.first + '    ' + comment + '\n')
        self.assertEqual(late_order.check(moved, self.registry), [])
        errors = late_order.check_composer_tail(moved, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn(repr(self.TAIL[1:]), errors[0])
        # A plain mention of the words in another comment is not the mark.
        self.assertEqual(late_order.below_composer_mark(
            self.text.replace(self.first, '    /* see the COMPOSER TAIL rule */\n' + self.first)), (1, self.TAIL))

    def test_registry_rejects_a_tail_that_is_not_the_end_of_the_text_list(self):
        mutants = {
            'reordered': lambda r: r['composer_tail'].reverse(),
            'not last': lambda r: r['text'].append('*(.text_other)'),
            'tail input twice': lambda r: r['text'].insert(0, self.TAIL[0]),
            'duplicate': lambda r: r.__setitem__('composer_tail', self.TAIL[-1:] * 2),
            'empty': lambda r: r.__setitem__('composer_tail', []),
            'keep form': lambda r: r.__setitem__('composer_tail', ['KEEP(*(.text_m0b_lean))']),
            'not a list': lambda r: r.__setitem__('composer_tail', self.TAIL[-1]),
        }
        for name, mutate in mutants.items():
            registry = copy.deepcopy(self.registry)
            mutate(registry)
            with self.subTest(name), self.assertRaisesRegex(ValueError, 'composer_tail|composer tail'):
                self.load_copy(registry)

    def test_a_tree_without_the_key_has_no_comment(self):
        registry = copy.deepcopy(self.registry)
        del registry['composer_tail']
        self.assertEqual(self.load_copy(registry)['text'], self.registry['text'])
        errors = late_order.check_composer_tail(self.text, registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('no composer_tail', errors[0])
        mark = self.text.index('/* ' + late_order.COMPOSER_MARK)
        bare = self.text[:mark] + self.text[self.text.index('*/', mark) + 2:]
        self.assertEqual(late_order.check_composer_tail(bare, registry), [])

    def test_cli_fails_on_an_input_below_the_comment(self):
        unit = '*(.text_future_unit)'
        with tempfile.TemporaryDirectory() as folder:
            ld = Path(folder) / 'late_reserve.ld'
            ld.write_text(self.text.replace(self.last, self.last + '    ' + unit + '\n'), encoding='utf-8', newline='\n')
            result = subprocess.run([sys.executable, '-I', str(Path(late_order.__file__)), '--ld', str(ld)],
                                    stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=300)
        self.assertEqual(result.returncode, 1, result.stdout + result.stderr)
        self.assertIn('FAIL: composer_tail: below the COMPOSER TAIL comment', result.stdout)
        self.assertIn('(move *(.text_future_unit) up)', result.stdout)


class TwocamAreaTests(unittest.TestCase):
    """The two-camera area: its own output section .late.twocam, directly after the stripfront
    pools and before __late_text_end, holding exactly late-order.json's twocam_area and nothing of .late.text."""
    AREA = ['*(.text_twocam)', '*(.rodata_twocam)', '*(.text_twocamspec)', '*(.rodata_twocamspec)']

    def setUp(self):
        self.registry = late_order.load()
        self.text = late_order.LD.read_text(encoding='utf-8')

    def load_copy(self, registry):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'registry.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            return late_order.load(path)

    def test_live_tree_has_the_area_after_the_stripfront_pools(self):
        self.assertEqual(self.registry['twocam_area'], self.AREA)
        self.assertEqual(late_order.section_inputs(self.text, '.late.twocam'), self.AREA)
        self.assertEqual(late_order.check_twocam_area(self.text, self.registry), [])
        for entry in self.AREA:
            self.assertNotIn(entry, late_order.linker_inputs(self.text, 'text'))
        for marker in ('__twocam_start = ABSOLUTE(.);', '__twocam_end = ABSOLUTE(.);', '__twocam_limit = ABSOLUTE(.);',
                       '/* TWOCAM_AREA */ 0', '/* TWOCAM_CAP */ 0x7fffffff', '__twocam_overflow ='):
            self.assertIn(marker, self.text)

    def test_an_input_added_to_the_area_without_the_registry_fails(self):
        text = self.text.replace('    *(.rodata_twocamspec)\n', '    *(.rodata_twocamspec)\n    *(.text_other)\n', 1)
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('.text_other', errors[0])

    def test_a_section_between_the_pools_and_the_area_fails(self):
        mark = '  .late.twocam . :'
        text = self.text.replace(mark, '  .late.other . : { *(.text_other) }\n' + mark, 1)
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('nothing may sit between', errors[0])
        # After the area, before __late_text_end, is refused too: it would move with the area's growth.
        end = '  __late_text_end = ABSOLUTE(.);'
        text = self.text.replace(end, '  .late.other . : { *(.text_other) }\n' + end, 1)
        self.assertIn('nothing may sit between', late_order.check_twocam_area(text, self.registry)[0])

    def test_the_area_moved_into_late_text_order_fails(self):
        start = self.text.index('  .late.twocam . :')
        stop = self.text.index('  __late_text_end = ABSOLUTE(.);')
        moved = self.text[:start] + self.text[stop:]
        self.assertIn('no .late.twocam', late_order.check_twocam_area(moved, self.registry)[0])

    def test_registry_rejects_bad_area_lists(self):
        mutants = {
            'also in text': lambda r: r['text'].insert(0, self.AREA[0]),
            'duplicate': lambda r: r.__setitem__('twocam_area', self.AREA[:1] * 2),
            'empty': lambda r: r.__setitem__('twocam_area', []),
            'keep form': lambda r: r.__setitem__('twocam_area', ['KEEP(*(.text_twocam))']),
        }
        for name, mutate in mutants.items():
            registry = copy.deepcopy(self.registry)
            mutate(registry)
            with self.subTest(name), self.assertRaisesRegex(ValueError, 'twocam_area'):
                self.load_copy(registry)

    def test_a_tree_without_the_key_and_with_the_section_fails(self):
        registry = copy.deepcopy(self.registry)
        del registry['twocam_area']
        self.assertIn('no twocam_area', late_order.check_twocam_area(self.text, registry)[0])

    MUSIC = ['*(.text_musahead)', '*(.rodata_musahead)']
    MUSIC_SECTION = '  .late.text.musahead . :\n  {\n    *(.text_musahead)\n    *(.rodata_musahead)\n  }\n'
    FIXTURE_NAME = 'release_area_fixture'
    FIXTURE_SELECTORS = ['*(.text_release_area_fixture)', '*(.rodata_release_area_fixture)']
    FIXTURE_SECTION_NAME = f'.late.text.{FIXTURE_NAME}'
    FIXTURE_SECTION = f'  {FIXTURE_SECTION_NAME} . :\n  {{\n    ' + '\n    '.join(FIXTURE_SELECTORS) + '\n  }\n'
    TWOCAM_MARK = '  .late.twocam . :'
    END_MARK = '  __late_text_end = ABSOLUTE(.);'

    def with_appended_area(self):
        """Append a synthetic area after all registered release areas."""
        registry = copy.deepcopy(self.registry)
        registry['release_areas'].append({'name': self.FIXTURE_NAME, 'selectors': list(self.FIXTURE_SELECTORS)})
        text = self.text.replace(self.TWOCAM_MARK, self.FIXTURE_SECTION + self.TWOCAM_MARK, 1)
        return registry, text

    def test_live_tree_has_the_musahead_area_between_the_pools_and_the_two_camera_area(self):
        # musahead appends after every release late input, and the
        # two-camera area stays the last area (an empty musahead area in DELTARUNE changes neither).
        self.assertEqual(self.registry['release_areas'][0], {'name': 'musahead', 'selectors': self.MUSIC})
        self.assertEqual(late_order.section_inputs(self.text, '.late.text.musahead'), self.MUSIC)
        self.assertEqual(self.text.count(self.MUSIC_SECTION), 1)
        for entry in self.MUSIC:
            self.assertNotIn(entry, late_order.linker_inputs(self.text, 'text'))
        pools = self.text.index('  .late.text.stripfront . :')
        self.assertLess(pools, self.text.index(self.MUSIC_SECTION))
        self.assertLess(self.text.index(self.MUSIC_SECTION), self.text.index(self.TWOCAM_MARK))
        self.assertEqual(late_order.release_area_sections(self.registry)[0], '.late.text.musahead')

    def test_any_other_section_beside_the_musahead_area_fails(self):
        other = '  .late.other . : { *(.text_other) }\n'
        for name, text in (('before it', self.text.replace(self.MUSIC_SECTION, other + self.MUSIC_SECTION, 1)),
                           ('after it', self.text.replace(self.MUSIC_SECTION, self.MUSIC_SECTION + other, 1)),
                           ('in its place', self.text.replace(self.MUSIC_SECTION, other, 1))):
            with self.subTest(name):
                errors = late_order.check_twocam_area(text, self.registry)
                self.assertTrue(errors, name)
                self.assertTrue(any('nothing may sit between' in e or 'no .late.text.musahead' in e for e in errors),
                                errors)

    def test_the_musahead_area_after_the_two_camera_area_fails(self):
        moved = self.text.replace(self.MUSIC_SECTION, '', 1).replace(self.END_MARK, self.MUSIC_SECTION + self.END_MARK, 1)
        errors = late_order.check_twocam_area(moved, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('late order: late_reserve.ld must hold .late.text.stripfront, then .late.text.musahead', errors[0])

    def test_an_input_added_to_the_musahead_area_without_the_registry_fails(self):
        text = self.text.replace(self.MUSIC_SECTION, self.MUSIC_SECTION.replace(
            '    *(.rodata_musahead)\n', '    *(.rodata_musahead)\n    *(.text_other)\n'), 1)
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('release_areas musahead', errors[0])
        self.assertIn('.text_other', errors[0])

    def test_registry_rejects_musahead_inputs_back_in_late_text(self):
        registry = copy.deepcopy(self.registry)
        registry['text'].insert(0, self.MUSIC[0])
        with self.assertRaisesRegex(ValueError, 'release_areas musahead'):
            self.load_copy(registry)
        registry = copy.deepcopy(self.registry)
        del registry['release_areas']
        self.assertIn("release_areas has no 'musahead' entry", late_order.check_twocam_area(self.text, registry)[0])

    def test_an_area_after_the_registered_areas_passes(self):
        registry, text = self.with_appended_area()
        self.load_copy(registry)
        self.assertEqual(late_order.check_twocam_area(text, registry), [])
        self.assertEqual(late_order.release_area_sections(registry),
                         (*late_order.release_area_sections(self.registry), self.FIXTURE_SECTION_NAME))

    def test_an_area_without_its_registry_entry_fails(self):
        _, text = self.with_appended_area()
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertIn(f'release_areas has no {self.FIXTURE_NAME!r} entry', errors[0])

    def test_a_registered_area_missing_from_the_ld_fails(self):
        registry, _ = self.with_appended_area()
        self.assertIn(f'release_areas {self.FIXTURE_NAME}: late_reserve.ld has no {self.FIXTURE_SECTION_NAME}',
                      late_order.check_twocam_area(self.text, registry)[0])

    def test_an_area_out_of_registry_order_fails(self):
        registry, _ = self.with_appended_area()
        text = self.text.replace(self.MUSIC_SECTION, self.FIXTURE_SECTION + self.MUSIC_SECTION, 1)
        errors = late_order.check_twocam_area(text, registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn(f'{self.FIXTURE_SECTION_NAME} in release_areas order', errors[0])

    def test_an_area_after_the_two_camera_area_fails(self):
        registry, _ = self.with_appended_area()
        for name, mark in (('before the late end', self.END_MARK), ('after the late end', '  __late_text_limit')):
            with self.subTest(name):
                self.assertEqual(self.text.count(mark), 1)
                text = self.text.replace(mark, self.FIXTURE_SECTION + mark, 1)
                errors = late_order.check_twocam_area(text, registry)
                self.assertEqual(len(errors), 1, errors)
                self.assertIn('late order: late_reserve.ld must hold', errors[0])

    def test_the_order_check_is_what_refuses_an_out_of_order_area(self):
        # Mutant: without the order check, no tree out of order gets the order refusal the tests above require (the
        # gap check may still see something, but not that the order is wrong).
        registry, _ = self.with_appended_area()
        trees = {'swapped': self.text.replace(self.MUSIC_SECTION, self.FIXTURE_SECTION + self.MUSIC_SECTION, 1),
                 'after the two-camera area': self.text.replace(self.END_MARK, self.FIXTURE_SECTION + self.END_MARK, 1),
                 'after the late end': self.text.replace('  __late_text_limit',
                                                         self.FIXTURE_SECTION + '  __late_text_limit', 1)}
        for name, text in trees.items():
            with self.subTest(name):
                self.assertTrue(any('must hold' in e for e in late_order.check_twocam_area(text, registry)))
                with mock.patch.object(late_order, 'in_order', lambda marks: True):
                    self.assertFalse(any('must hold' in e for e in late_order.check_twocam_area(text, registry)))

    def test_registry_rejects_bad_release_areas(self):
        fixture = {'name': self.FIXTURE_NAME, 'selectors': list(self.FIXTURE_SELECTORS)}
        mutants = {
            'selector in two areas': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': [self.FIXTURE_SELECTORS[0], self.MUSIC[1]]}),
            'selector in the two-camera area': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*(.text_twocam)']}),
            'selector in the text list': lambda r: (r['release_areas'].append(fixture),
                                                   r['text'].insert(0, self.FIXTURE_SELECTORS[0])),
            'duplicate name': lambda r: r['release_areas'].append({**fixture, 'name': 'musahead'}),
            'stripfront name': lambda r: r['release_areas'].append({**fixture, 'name': 'stripfront'}),
            'bad name': lambda r: r['release_areas'].append({**fixture, 'name': 'Fixture.Bad'}),
            'duplicate selector': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': self.FIXTURE_SELECTORS[:1] * 2}),
            'empty selectors': lambda r: r['release_areas'].append({**fixture, 'selectors': []}),
            'keep form': lambda r: r['release_areas'].append({**fixture, 'selectors': ['KEEP(*(.text_x))']}),
            'wildcard object': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*z_*.o(.text .text.* .rodata)']}),
            'object with a named section': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*z_held.o(.text .text_held)']}),
            'object with a data section': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*z_held.o(.text .data)']}),
            'object with no section': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*z_held.o()']}),
            'object with a section twice': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['*z_held.o(.text .text)']}),
            'kept object': lambda r: r['release_areas'].append(
                {**fixture, 'selectors': ['KEEP(*z_held.o(.text))']}),
            'extra key': lambda r: r['release_areas'].append({**fixture, 'after': 'musahead'}),
            'empty list': lambda r: r.__setitem__('release_areas', []),
            'old key': lambda r: r.__setitem__('musahead_area', self.MUSIC),
        }
        for name, mutate in mutants.items():
            registry = copy.deepcopy(self.registry)
            mutate(registry)
            with self.subTest(name), self.assertRaisesRegex(ValueError, 'release_areas|expected schema 1'):
                self.load_copy(registry)

    def test_an_area_may_hold_one_objects_plain_sections(self):
        """gspswap's form: an area holds named sections and one object's .text/.rodata, and
        check_twocam_area matches the object selector as written in late_reserve.ld."""
        selectors = ['*(.text_held)', '*(.rodata_held_in_text)', '*z_held.o(.text .text.* .rodata)']
        registry = copy.deepcopy(self.registry)
        registry['release_areas'].append({'name': self.FIXTURE_NAME, 'selectors': selectors})
        loaded = self.load_copy(registry)
        self.assertEqual(loaded['release_areas'][-1]['selectors'], selectors)
        section = f'  {self.FIXTURE_SECTION_NAME} . :\n  {{\n' + ''.join('    %s\n' % s for s in selectors) + '  }\n'
        text = self.text.replace(self.TWOCAM_MARK, section + self.TWOCAM_MARK, 1)
        self.assertEqual(late_order.check_twocam_area(text, loaded), [])


class PostCameraAreaTests(unittest.TestCase):
    """The post-camera areas (late-order.json "post_camera_areas"): opt-in .late.text.<name>
    sections after the camera's reserved end (__twocam_limit) and before __late_text_end, in registry order. Each
    refusal below fails on a tree whose order guard only knows "the camera area comes last"."""
    FADEFIX = '  .late.text.fadefix . :\n  {\n    *(.text_fadefix)\n    *(.rodata_fadefix)\n  }\n'
    ORIGFIELD = '  .late.text.origfield . :\n  {\n    *(.text_origfield)\n    *(.rodata_origfield)\n  }\n'
    EXTRA = '  .late.text.posttail_fixture . :\n  {\n    *(.text_posttail_fixture)\n  }\n'
    EXTRA_ENTRY = {'name': 'posttail_fixture', 'selectors': ['*(.text_posttail_fixture)']}
    TWOCAM_MARK = '  .late.twocam . :'
    END_MARK = '  __late_text_end = ABSOLUTE(.);'

    def setUp(self):
        self.registry = late_order.load()
        self.text = late_order.LD.read_text(encoding='utf-8')

    def load_copy(self, registry):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / 'registry.json'
            path.write_text(json.dumps(registry), encoding='utf-8')
            return late_order.load(path)

    def with_extra(self):
        registry = copy.deepcopy(self.registry)
        registry['post_camera_areas'].append(dict(self.EXTRA_ENTRY))
        return registry, self.text.replace(self.END_MARK, self.EXTRA + self.END_MARK, 1)

    LANDED = [
        {'name': 'fadefix', 'selectors': ['*(.text_fadefix)', '*(.rodata_fadefix)']},
        {'name': 'origfield', 'selectors': ['*(.text_origfield)', '*(.rodata_origfield)']},
        {'name': 'origsans', 'selectors': ['*(.text_origsans)', '*(.rodata_origsans_in_text)'],
         'bss': ['*(.bss_origsans)']},
        {'name': 'holdon', 'selectors': ['*(.text_holdon)']},
        {'name': 'soulpick', 'selectors': ['*(.text_soulpick)', '*(.rodata_soulpick_in_text)']},
        {'name': 'slamghost', 'selectors': ['*(.text_slamghost)'], 'bss': ['*(.bss_slamghost)']},
        {'name': 'roomcache', 'selectors': ['*(.text_roomcache)', '*(.rodata_roomcache)'],
         'bss': ['*(.bss_roomcache)']},
        {'name': 'kick', 'selectors': ['*(.text_kick)', '*(.rodata_kick)'], 'bss': ['*(.bss_kick)']},
        # Appended at its landing, after the areas above, so none of them moves.
        {'name': 'origfade', 'selectors': ['*(.text_origfade)', '*(.rodata_origfade)']}]

    def test_live_tree_lists_the_areas_in_landing_order_after_the_camera_area(self):
        # The existing areas keep their order; a later area appends after them.
        self.assertEqual(self.registry['post_camera_areas'][:len(self.LANDED)], self.LANDED)
        self.assertEqual(late_order.post_camera_sections(self.registry)[:len(self.LANDED)], tuple(
            '.late.text.' + area['name'] for area in self.LANDED))
        # The camera's statics, then the areas' statics in area order, then ballast: the end of late .bss in the linker.
        bss = late_order.linker_inputs(self.text, 'bss')
        self.assertEqual(bss[bss.index('*(.bss_twocam)'):],
                         ['*(.bss_twocam)', *late_order.post_camera_bss(self.registry), '*(.bss.ballast_late)'])
        self.assertEqual(late_order.check_twocam_area(self.text, self.registry), [])
        bare = re.sub(r'/\*.*?\*/', '', self.text, flags=re.S)
        limit = bare.index('__twocam_limit = ABSOLUTE(.);')
        self.assertLess(limit, bare.index(self.FADEFIX))
        self.assertLess(bare.index(self.FADEFIX), bare.index(self.ORIGFIELD))
        self.assertLess(bare.index(self.ORIGFIELD), bare.index(self.END_MARK))
        # The late text reserve's ASSERT reads __late_text_end, which the areas end: it refuses an overflowing area.
        self.assertIn('ASSERT(__late_text_end < __late_text_limit,', self.text)
        for entry in self.registry['post_camera_areas']:
            for selector in entry['selectors']:
                self.assertEqual(self.text.count(selector), 1, selector)

    def test_an_appended_area_after_the_last_passes(self):
        registry, text = self.with_extra()
        self.load_copy(registry)
        self.assertEqual(late_order.check_twocam_area(text, registry), [])

    def test_an_unlisted_area_after_the_camera_fails(self):
        _, text = self.with_extra()
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertEqual(len(errors), 2, errors)  # the unlisted name, then the gap it leaves in the run of sections
        self.assertIn("late-order.json post_camera_areas has no 'posttail_fixture' entry", errors[0])
        self.assertIn('nothing may sit between', errors[1])
        # An unlisted output section of any other name there is refused too.
        other = self.text.replace(self.END_MARK, '  .late.other . : { *(.text_other) }\n' + self.END_MARK, 1)
        self.assertIn('nothing may sit between', late_order.check_twocam_area(other, self.registry)[0])

    def test_an_input_added_to_an_area_without_the_registry_fails(self):
        text = self.text.replace(self.FADEFIX, self.FADEFIX.replace('  }\n', '    *(.text_other)\n  }\n'), 1)
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertEqual(len(errors), 1, errors)
        self.assertIn('post_camera_areas fadefix', errors[0])
        self.assertIn('.text_other', errors[0])

    def test_a_statement_that_is_not_a_selector_in_an_area_fails(self):
        # BYTE(0xAB) emitted 1 B at 0x351bac in a DR Old relink with nothing selected, and
        # other.o(COMMON) passed too when the check read only lines starting with * or KEEP(.
        for statement in ('BYTE(0xAB);', 'other.o(COMMON)', '. += 4;'):
            with self.subTest(statement):
                text = self.text.replace('    *(.text_fadefix)\n', '    %s\n    *(.text_fadefix)\n' % statement, 1)
                errors = late_order.check_twocam_area(text, self.registry)
                self.assertEqual(len(errors), 1, errors)
                self.assertIn('post_camera_areas fadefix: .late.text.fadefix holds %r' % (
                    statement + ' *(.text_fadefix) *(.rodata_fadefix)'), errors[0])

    def test_an_area_input_another_statement_takes_first_fails(self):
        # ld gives an input to the first matching statement, so string equality in the area is not
        # placement. A /DISCARD/ or a second literal anywhere, or an earlier wildcard, takes it first.
        cases = {
            'earlier /DISCARD/': (self.text.replace('  .late.text . :', '  /DISCARD/ : { *(.text_fadefix) }\n'
                                                    '  .late.text . :', 1), self.registry,
                                  'late_reserve.ld names .text_fadefix 2 times'),
            'static named twice': (self.text.replace('    *(.bss_twocam)\n', '    *(.bss_origsans)\n'
                                                     '    *(.bss_twocam)\n', 1), self.registry,
                                   'late_reserve.ld names .bss_origsans 2 times'),
        }
        wild = copy.deepcopy(self.registry)
        wild['post_camera_areas'][0]['selectors'].append('*(.text.late.newarea)')
        cases['area name an earlier catch-all matches'] = (
            self.text.replace('    *(.text_fadefix)\n', '    *(.text_fadefix)\n    *(.text.late.newarea)\n', 1), wild,
            '.text.late.newarea is also matched by the pattern .text.*')
        # A glob in a /DISCARD/ that names no section literally (ld discarded the registered
        # function, and the link then had nothing left to refuse), and the same glob after the area (INSERT reorders).
        for where, anchor in (('before', '  .late.text . :'), ('after', '  __late_text_end = ABSOLUTE(.);')):
            text = self.text.replace(anchor, '  /DISCARD/ : { *(*_fadefix) }\n' + anchor, 1)
            self.assertNotEqual(text, self.text)
            cases[f'/DISCARD/ glob {where} the area'] = (
                text, self.registry, '.text_fadefix is also matched by the pattern *_fadefix')
        for name, (text, registry, message) in cases.items():
            with self.subTest(name):
                self.assertTrue(any(message in error for error in late_order.check_twocam_area(text, registry)),
                                late_order.check_twocam_area(text, registry))

    def test_registry_refuses_an_area_input_another_list_takes(self):
        # An earlier KEEP(*(.text_fadefix)) in the text list (and the linker) passed string equality.
        registry = copy.deepcopy(self.registry)
        registry['text'].insert(registry['text'].index(registry['composer_tail'][0]), 'KEEP(*(.text_fadefix))')
        with self.assertRaisesRegex(ValueError, r'post_camera_areas fadefix: \*\(\.text_fadefix\) names an input '
                                                r'section the text, rodata or data list'):
            self.load_copy(registry)

    def test_an_aligned_area_address_fails(self):
        # ld moves the location counter for ALIGN(4) even when the area is empty and dropped; __twocam_limit is odd on
        # UNDERTALE Old, so the unselected Old link's reserve moved 1 B.
        text = self.text.replace(self.FADEFIX, self.FADEFIX.replace(' . :', ' ALIGN(4) :'), 1)
        errors = late_order.check_twocam_area(text, self.registry)
        self.assertIn("post_camera_areas fadefix: late_reserve.ld has no .late.text.fadefix output section (its header "
                      "reads '.late.text.fadefix . :')", errors[0])
        music = '  .late.text.musahead . :'
        text = self.text.replace(music, music.replace(' . :', ' ALIGN(4) :'), 1)
        self.assertIn('release_areas musahead: late_reserve.ld has no .late.text.musahead output section',
                      late_order.check_twocam_area(text, self.registry)[0])

    def test_areas_out_of_registry_order_fail(self):
        swapped = self.text.replace(self.FADEFIX + self.ORIGFIELD, self.ORIGFIELD + self.FADEFIX, 1)
        self.assertNotEqual(swapped, self.text)
        registry, appended = self.with_extra()
        trees = {
            'swapped': (self.registry, swapped),
            'before the camera area': (self.registry, self.text.replace(self.FADEFIX, '', 1).replace(
                self.TWOCAM_MARK, self.FADEFIX + self.TWOCAM_MARK, 1)),
            'after the late end': (self.registry, self.text.replace(self.ORIGFIELD, '', 1).replace(
                '  __late_text_limit', self.ORIGFIELD + '  __late_text_limit', 1)),
            'appended area above an earlier one': (registry, appended.replace(self.EXTRA, '', 1).replace(
                self.FADEFIX, self.EXTRA + self.FADEFIX, 1)),
        }
        for name, (reg, text) in trees.items():
            with self.subTest(name):
                errors = late_order.check_twocam_area(text, reg)
                self.assertEqual(len(errors), 1, errors)
                self.assertIn('then .late.twocam, then .late.text.fadefix .late.text.origfield', errors[0])
                self.assertIn('in post_camera_areas order, then __late_text_end', errors[0])

    def test_a_registered_area_missing_from_the_ld_fails(self):
        registry, _ = self.with_extra()
        self.assertIn('post_camera_areas posttail_fixture: late_reserve.ld has no .late.text.posttail_fixture',
                      late_order.check_twocam_area(self.text, registry)[0])

    def test_area_statics_follow_the_camera_s_statics_in_area_order(self):
        registry = copy.deepcopy(self.registry)
        registry['post_camera_areas'].append({**self.EXTRA_ENTRY, 'bss': ['*(.bss_posttail_fixture)']})
        registry['bss'].insert(-1, '*(.bss_posttail_fixture)')
        self.assertEqual(late_order.post_camera_bss(self.load_copy(registry)),
                         [*late_order.post_camera_bss(self.registry), '*(.bss_posttail_fixture)'])
        trees = {
            'unlisted static after the camera\'s': lambda r: r['bss'].insert(-1, '*(.bss_other)'),
            'statics out of area order': lambda r: r['bss'].insert(-1, r['bss'].pop(-3)),
            'area static before the camera\'s': lambda r: r['bss'].insert(
                r['bss'].index('*(.bss_twocam)'), r['bss'].pop(-2)),
            'area static not in the bss list': lambda r: r['bss'].remove('*(.bss_posttail_fixture)'),
            # The static twice (ld's first match, before the camera's, wins) and ballast removed.
            'area static also before the camera\'s': lambda r: r['bss'].insert(
                r['bss'].index('*(.bss_twocam)'), '*(.bss_origsans)'),
            'ballast removed': lambda r: r['bss'].remove('*(.bss.ballast_late)'),
        }
        for name, mutate in trees.items():
            bad = copy.deepcopy(registry)
            mutate(bad)
            with self.subTest(name), self.assertRaisesRegex(
                    ValueError, r'post_camera_areas: the bss list after \*\(\.bss_twocam\) must be'):
                self.load_copy(bad)

    def test_registry_rejects_bad_post_camera_areas(self):
        fixture = dict(self.EXTRA_ENTRY)
        mutants = {
            'name of a release area': lambda r: r['post_camera_areas'].append({**fixture, 'name': 'musahead'}),
            'duplicate name': lambda r: r['post_camera_areas'].append({**fixture, 'name': 'fadefix'}),
            'selector of a release area': lambda r: r['post_camera_areas'].append(
                {**fixture, 'selectors': ['*(.text_musahead)']}),
            'selector of another post-camera area': lambda r: r['post_camera_areas'].append(
                {**fixture, 'selectors': ['*(.text_fadefix)']}),
            'selector of the two-camera area': lambda r: r['post_camera_areas'].append(
                {**fixture, 'selectors': ['*(.text_twocam)']}),
            'selector in the text list': lambda r: (r['post_camera_areas'].append(fixture),
                                                   r['text'].insert(0, fixture['selectors'][0])),
            'keep form': lambda r: r['post_camera_areas'].append({**fixture, 'selectors': ['KEEP(*(.text_x))']}),
            'extra key': lambda r: r['post_camera_areas'].append({**fixture, 'after': 'fadefix'}),
            'empty list': lambda r: r.__setitem__('post_camera_areas', []),
            'empty bss': lambda r: r['post_camera_areas'].append({**fixture, 'bss': []}),
            'bss not a .bss selector': lambda r: r['post_camera_areas'].append({**fixture, 'bss': ['*(.data_x)']}),
            'bss of another area': lambda r: r['post_camera_areas'].append({**fixture, 'bss': ['*(.bss_origsans)']}),
        }
        for name, mutate in mutants.items():
            registry = copy.deepcopy(self.registry)
            mutate(registry)
            with self.subTest(name), self.assertRaisesRegex(ValueError, 'post_camera_areas'):
                self.load_copy(registry)


if __name__ == '__main__':
    unittest.main()
