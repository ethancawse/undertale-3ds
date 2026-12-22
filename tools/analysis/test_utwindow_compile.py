"""Fail-closed scope checks for the window-motion call router."""
import difflib
import inspect
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parent))
import utwindow_compile
import rend2_compile


# A renderer source in ctr_renderer.c's shape: the blitter, presentBottom's magnifier call (logical line 5) and present()
# after a #line, its five final picture calls on logical lines 101 to 105.
SOURCE = ('static void blitApp(CtrRenderer* r, int k) {\n}\n'
          'static void presentBottom(CtrRenderer* r) {\n    // blitApp( in a comment is no call\n    blitApp(r, 9);\n}\n'
          '#line 100\nstatic void present(CtrRenderer* r) {\n' +
          ''.join(f'    blitApp(r, {k});\n' for k in range(5)) + '}\n')
FINAL = (101, 102, 103, 104, 105)
# The -O2 body before quickcentre: GCC copied the left eye's full-size call (103) onto a second path.
COPIED = FINAL + (103,)


def fixture(sites=COPIED, name='CtrRenderer_endFrame.part.0'):
    return ('\t.file 2 "./platform/3ds/source/ctr_renderer.c"\n\t.file 6 "./platform/3ds/diag/ctr_shopcentre.inc"\n'
            'presentBottom:\n\t.loc 2 5 5\n\tbl\tblitApp\n\t.size presentBottom, .-presentBottom\n' +
            name + ':\n' + ''.join(f'\t.loc 2 {s} 13 is_stmt 1 view .LVU{s}\n\tbl\tblitApp\n' for s in sites) +
            '\t.word blitApp\n\t.size ' + name + ', .-' + name + '\n' +
            'other:\n\t.loc 2 5 5\n\tbl\tblitApp\n\t.size other, .-other\n')


def test_original_bottom_backlight_retargets_only_the_ownership_writes():
    def function(name, instructions):
        return f'{name}:\n{instructions}\n\t.size {name}, .-{name}\n'

    stock = 'applyBottomBacklight'
    owner = 'CtrGameover_bottomBacklight'
    setup, reset = 'CtrGameover_configure', 'CtrGameover_speechConfigure'
    visibility = 'CtrGameover_speechVisibility'
    unchanged = (function(stock, '\tb\tgspLcdInit') + function(owner, '\tb\tapplyOriginalBottomBacklight')
                 + function('screensConfigure', f'\tbl\t{owner}')
                 + function('applyOriginalBottomBacklight', f'\tb\t{stock}')
                 + function(setup, '\tb\tCtrPromonotice_configure')
                 + function(reset, f'\tb\t{setup}') + function(visibility, f'\tb\t{owner}'))
    begin = function('CtrRenderer_beginFrame', f'\tbl\t{setup}')
    others = function('CtrRenderer_bsBegun', f'\tbl\t{stock}') + function('CtrRenderer_presentOriginalPad', f'\tbl\t{stock}')
    for out_of_line in (False, True):
        dialogue = (function('dlgSetShown', f'\tbl\t{stock}') + function('presentBottom', '\tbl\tdlgSetShown')
                    if out_of_line else function('presentBottom', f'\tbl\t{stock}\n\tbl\t{stock}'))
        result, counts = utwindow_compile.route_original_bottom_backlight(unchanged + begin + others + dialogue)
        assert result == (unchanged + begin.replace(setup, reset) + others.replace(stock, owner)
                          + dialogue.replace(stock, visibility))
        assert sum(counts.values()) == (4 if out_of_line else 5)
        for bad in (begin.replace('\tbl\t', '\tb\t') + others + dialogue,
                    begin + others + dialogue.replace(f'\tbl\t{stock}', f'\tb\t{stock}', 1)):
            with unittest.TestCase().assertRaisesRegex(AssertionError, 'call census'):
                utwindow_compile.route_original_bottom_backlight(unchanged + bad)


class Scope(unittest.TestCase):
    def test_dlgtop_pool_log_static_renumbering_preserves_uses(self):
        ordinary = (
            'flushBatch:\n\tldr r3, .L1\n\tldrb r2, [r3]\n\tstrb r2, [r3]\n'
            '.L1:\n\t.word logged_.4\n\t.word logged_.8\n\t.word logged_.4\n'
            '\t.size flushBatch, .-flushBatch\n'
        )
        helper = ordinary.replace('logged_.4', 'logged_.5').replace('logged_.8', 'logged_.9')
        utwindow_compile.check_dlgtop_functions(ordinary, helper, {'flushBatch'})

        for mutant in (
            helper.replace('strb r2', 'strb r1'),
            helper.replace('logged_.9', 'logged_.9+1'),
            helper.replace('logged_.9', 'other_logged_.9'),
            helper.replace('logged_.9', 'logged_.5'),
            helper.replace('logged_.5', 'logged_.6', 1),
        ):
            with self.subTest(mutant=mutant):
                with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch.*flushBatch'):
                    utwindow_compile.check_dlgtop_functions(ordinary, mutant, {'flushBatch'})

    def test_dlgtop_rejects_discarded_out_of_line_callee(self):
        gcc = shutil.which('arm-none-eabi-gcc')
        if not gcc:
            name = 'arm-none-eabi-gcc.exe' if os.name == 'nt' else 'arm-none-eabi-gcc'
            kits = (os.environ.get('DEVKITARM'), 'C:/devkitPro/devkitARM')
            candidates = (Path(kit) / 'bin' / name for kit in kits if kit)
            gcc = next((path for path in candidates if path.is_file()), None)
            if gcc is None:
                self.skipTest('devkitARM is required to compile the two-pass fixture')
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            src, asm, obj = (root / name for name in ('probe.c', 'probe.s', 'probe.o'))
            src.write_text(
                'extern int approvedExternal(int) __asm__("logInfo");\n'
                'static int __attribute__((noinline, used)) bindTarget(int x) { return x + 1; }\n'
                'int __attribute__((section(".aacout.text.dlgtop4"))) fromStash(int x) {\n'
                '    return approvedExternal(bindTarget(x));\n'
                '}\n', encoding='utf-8')
            subprocess.run([gcc, '-Os', '-marm', '-S', src, '-o', asm],
                           stdin=subprocess.DEVNULL, check=True, timeout=30)
            full = asm.read_text(encoding='utf-8')
            retained, sections = utwindow_compile.vine_extract.late_sections(full, 'dlgtop4')

            def assemble(text):
                asm.write_text(text, encoding='utf-8')
                subprocess.run([gcc, '-marm', '-c', asm, '-o', obj],
                               stdin=subprocess.DEVNULL, check=True, timeout=30)

            # The assembler accepts both cases. Only the complete first pass can supply bindTarget.
            assemble(retained + '\n\t.text\n\t.word unrelated_external\n')
            with self.assertRaisesRegex(AssertionError, r'fromStash.*bindTarget'):
                utwindow_compile.check_dlgtop_relocations(obj, sections)
            assemble(full + '\n\t.text\n\t.word unrelated_external\n')
            utwindow_compile.check_dlgtop_relocations(obj, sections)

            # Literal-pool references are dependencies too. A dotted name
            # does not inherit the approval for the bare external.
            assemble(full +
                     '\n\t.section .aacout.rodata.dlgtop4,"a"\n\t.word logInfo.unknown\n')
            with self.assertRaisesRegex(AssertionError, r'\.aacout\.rodata\.dlgtop4.*logInfo\.unknown'):
                utwindow_compile.check_dlgtop_relocations(obj, sections + ['.aacout.rodata.dlgtop4'])
            with self.assertRaisesRegex(AssertionError, 'section inventory'):
                utwindow_compile.check_dlgtop_relocations(obj, sections)

            assemble('\t.section .aacout.text.dlgtop4,"ax"\n\tmov r0, r0\n')
            with self.assertRaisesRegex(AssertionError, 'no relocations'):
                utwindow_compile.check_dlgtop_relocations(obj, sections)

            # The exact assembler path used by main must preserve the old
            # object and clean staging on both kinds of rejection.
            for joined, helper, message in (
                (retained.replace('bindTarget', 'bindTarget.part.0'),
                 full.replace('bindTarget', 'bindTarget.part.0'), r'bindTarget\.part\.0.*discarded'),
                (full.replace('bindTarget', 'bindTarget.part.0'),
                 full.replace('bindTarget', 'bindTarget.part.0').replace('#1', '#5'),
                 r'pass mismatch.*bindTarget\.part\.0'),
                (retained.replace('bindTarget', 'lostImport'), '', r'DLGTOP_EXTERNALS.*lostImport'),
            ):
                with self.subTest(message=message):
                    asm.write_text(joined, encoding='utf-8')
                    obj.write_bytes(b'validated object')
                    with self.assertRaisesRegex(AssertionError, message):
                        utwindow_compile.assemble_checked_renderer(
                            [gcc, '-marm'], asm, obj, sections, joined, helper)
                    self.assertTrue(obj.is_file())
                    self.assertEqual(obj.read_bytes(), b'validated object')
                    self.assertFalse(obj.with_name('utwindow.o').exists())
            asm.write_text(full, encoding='utf-8')
            self.assertEqual(utwindow_compile.assemble_checked_renderer(
                [gcc, '-marm'], asm, obj, sections, full, full), 0)
            self.assertTrue(obj.is_file())
            self.assertEqual(obj.read_bytes()[:4], b'\x7fELF')
            self.assertFalse(obj.with_name('utwindow.o').exists())

    def test_gameover_rejects_dependencies_its_pass_alone_defined(self):
        # The Steam unit's link found four such references in .text_gosplit (two header inlines compiled
        # out of line, an alias to a body kept only as bindTarget.part.0, an alias to a body inlined everywhere).
        gcc = shutil.which('arm-none-eabi-gcc') or next((p for p in (
            Path(k) / 'bin' / ('arm-none-eabi-gcc.exe' if os.name == 'nt' else 'arm-none-eabi-gcc')
            for k in (os.environ.get('DEVKITARM'), 'C:/devkitPro/devkitARM') if k) if p.is_file()), None)
        if gcc is None:
            self.skipTest('devkitARM is required to compile the two-pass fixture')
        clip = 'static int __attribute__((noinline, noipa, used)) clip(int x) { return x + %d; }\n'
        unit = ('extern int quad(int) __asm__("emitQuadEntry");\n' + clip % 1 +
                'static %s int lookup(int x) { return x * 3; }\n'
                'int %s __attribute__((section(".text_gameoverscreen"))) goWords(int x) {\n'
                '    return quad(clip(lookup(x)));\n}\n')
        ordinary = clip + 'int emitQuadEntry(int x) { return clip(x) * 5; }\n'
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)

            def compile_text(source):
                src, asm = root / 'pass.c', root / 'pass.s'
                src.write_text(source, encoding='utf-8')
                subprocess.run([gcc, '-Os', '-marm', '-S', src, '-o', asm], stdin=subprocess.DEVNULL, check=True,
                               timeout=30)
                return asm.read_text(encoding='utf-8')

            def check(go_source, ordinary_text, joined_extra=''):
                go_text = compile_text(go_source)
                extra, sections = utwindow_compile.vine_extract.late_sections(go_text, 'gameoverscreen')
                asm, obj = root / 'joined.s', root / 'joined.o'
                asm.write_text(ordinary_text + joined_extra + '\n' + extra, encoding='utf-8')
                subprocess.run([gcc, '-marm', '-c', asm, '-o', obj], stdin=subprocess.DEVNULL, check=True, timeout=30)
                utwindow_compile.check_gameover_relocations(obj, sections, go_text, ordinary_text,
                                                            utwindow_compile.gameover_aliases(go_source))

            same = compile_text(ordinary % 1)
            # The repaired form: the inline lookup compiled into the kept body, the alias a whole entry, clip the same.
            check(unit % ('inline', '__attribute__((flatten))'), same)
            with self.assertRaisesRegex(AssertionError, r'goWords.*lookup \(discarded definition'):
                check(unit % ('__attribute__((noinline))', ''), same)
            no_entry = same.replace('emitQuadEntry', 'emitQuadEntry.part.0')
            with self.assertRaisesRegex(AssertionError, r'goWords.*emitQuadEntry \(assembler alias without an entry'):
                check(unit % ('inline', '__attribute__((flatten))'), no_entry)
            with self.assertRaisesRegex(AssertionError, r'goWords.*clip \(game-over pass mismatch'):
                check(unit % ('inline', '__attribute__((flatten))'), compile_text(ordinary % 2))

    def test_main_uses_checked_object_install(self):
        main_body = inspect.getsource(utwindow_compile.main)
        self.assertEqual(main_body.count('rc = assemble_checked_renderer('), 1)
        self.assertNotIn('replace(output)', main_body)

    def test_rend2_fingerprint_ignores_file_numbers_and_checks_instructions(self):
        def fingerprint(assembly):
            return rend2_compile.fingerprint([line for line, _ in rend2_compile.lines(assembly)])

        body = '\t.file 15 "renderqueue.h"\n\tldr r0, [r5, #3536]\n'
        self.assertEqual(fingerprint(body), fingerprint(body.replace('.file 15', '.file 16')))
        self.assertNotEqual(fingerprint(body), fingerprint(body.replace('#3536', '#3540')))

    def test_rend2_fingerprint_renumbers_label_serials_and_fails_closed(self):
        def fingerprint(assembly):
            return rend2_compile.fingerprint([line for line, _ in rend2_compile.lines(assembly)])

        body = ('.LFB1430:\n\tpush {r4, lr}\n\tldr r3, .L12\n\tldrb r2, [r3, #992]\n\tcmp r2, #0\n\tbne .L7\n'
                '\tldr r0, .L12+4\n\tbl logWarn\n.L7:\n\tbeq .L7\n\tpop {r4, pc}\n.L12:\n\t.word .LANCHOR3+1500\n'
                '\t.word .LC45\n.LFE1430:\n')
        # A function added earlier in ctr_renderer.c renumbers every per-file serial; the body qualifies unchanged.
        moved = (body.replace('1430', '1440').replace('.L12', '.L19').replace('.L7', '.L9')
                 .replace('.LANCHOR3', '.LANCHOR4').replace('.LC45', '.LC51'))
        self.assertEqual(fingerprint(body), fingerprint(moved))
        # Any instruction, operand, anchor offset or label identity change still fails.
        for changed in (body.replace('#992', '#996'), body.replace('cmp r2, #0', 'cmp r3, #0'),
                        body.replace('\tbl logWarn\n', '\tbl logWarn\n\tmov r0, r7\n'),
                        body.replace('.LANCHOR3+1500', '.LANCHOR3+1504'), body.replace('\tbeq .L7', '\tbeq .L12'),
                        body.replace('bl logWarn', 'bl logInfo'), body.replace('.LC45', '.LC45+4')):
            with self.subTest(changed=changed):
                self.assertNotEqual(fingerprint(body), fingerprint(changed))

    def test_stock_fade_rejects_mismatched_clone_and_closed_native_callee(self):
        before = (
            'ctrBeginFrame:\n\tbl CtrDlgtop_viewport\n\t.size ctrBeginFrame, .-ctrBeginFrame\n'
            'ctrDrawRectangle:\n\tb g20origFillRect\n\t.size ctrDrawRectangle, .-ctrDrawRectangle\n'
            'CtrRenderer_endFrame:\n\tbl CtrDlgtop_present\n\t.size CtrRenderer_endFrame, .-CtrRenderer_endFrame\n'
            'goDrawSprite:\n\tb ctrDrawSprite\n\t.size goDrawSprite, .-goDrawSprite\n'
        )
        emitted = (
            'g20origFillRect:\n\tb otherRect\n\t.size g20origFillRect, .-g20origFillRect\n'
            'bindTarget.part.0:\n\tb external\n\t.size bindTarget.part.0, .-bindTarget.part.0\n'
        )
        tail = (
            '\t.section .text_stockfade,"ax"\nstockFadeFill:\n\tbl bindTarget.part.0\n\tb g20origFillRect\n'
            '\t.size stockFadeFill, .-stockFadeFill\n'
        )
        utwindow_compile.route_stock_fade(before + emitted, emitted + tail, timing=True)
        with self.assertRaisesRegex(AssertionError, 'stock fade pass mismatch.*bindTarget.part.0'):
            utwindow_compile.route_stock_fade(before + emitted, emitted.replace('b external', 'b different') + tail,
                                              timing=True)
        closed = emitted.replace('b otherRect', 'bx lr')
        with self.assertRaisesRegex(AssertionError, 'stock fade native callee.*g20origFillRect'):
            utwindow_compile.route_stock_fade(before + closed, closed + tail, timing=True)

    def test_stock_fade_rectangle_census_is_the_pc_raster_fill(self):
        # ctrDrawRectangle fills through g20origFillRect. Its old emitRect branch is no longer the
        # routed call: a body with only that branch is refused, never left unrouted.
        routes = ('ctrBeginFrame:\n\tbl CtrDlgtop_viewport\n\t.size ctrBeginFrame, .-ctrBeginFrame\n'
                  'CtrRenderer_endFrame:\n\tbl CtrDlgtop_present\n\t.size CtrRenderer_endFrame, .-CtrRenderer_endFrame\n'
                  'goDrawSprite:\n\tb ctrDrawSprite\n\t.size goDrawSprite, .-goDrawSprite\n')
        helpers = '\t.section .text_stockfade,"ax"\nhelper:\n\tbx lr\n'
        new = 'ctrDrawRectangle:\n\tb g20origFillRect\n\t.size ctrDrawRectangle, .-ctrDrawRectangle\n'
        after = utwindow_compile.route_stock_fade(routes + new, helpers, timing=True)
        self.assertIn('ctrDrawRectangle:\n\tb CtrStockFade_rectangle\n', after)
        old = new.replace('b g20origFillRect', 'b emitRect')
        with self.assertRaisesRegex(AssertionError, "stock fade call census.*ctrDrawRectangle.*g20origFillRect.*0"):
            utwindow_compile.route_stock_fade(routes + old, helpers, timing=True)

    def test_deferred_return_is_retained_by_existing_helper_pass(self):
        before = ('\t.section .aacout.text.dlgtop4,"ax"\nold:\n\tbx lr\n'
                  '\t.section .text_dlgretire_late,"ax"\nCtrDlgtop_menuOpen:\n\tbx lr\n'
                  '\t.section .text.other,"ax"\nunrelated:\n\tbx lr\n')
        after, sections = utwindow_compile.vine_extract.late_sections(before, 'dlgtop4')
        self.assertIn('.text_dlgretire_late', sections)
        self.assertIn('CtrDlgtop_menuOpen:', after)
        self.assertNotIn('unrelated', after)

    def test_s4_helper_retains_tail_storage_without_ordinary_bss(self):
        before = ('\t.section .aacout.text.dlgtop4,"ax"\nhelper:\n\tbx lr\n'
                  '\t.type dlgtopLease, %object\n'
                  '\t.section .bss.dlgtop4,"aw",%nobits\n'
                  'dlgtopLease:\n\t.space 16\n'
                  '\t.section .bss.late.unrelated,"aw",%nobits\n'
                  'unrelated:\n\t.space 64\n')
        after, sections = utwindow_compile.vine_extract.late_sections(before, 'dlgtop4')
        self.assertEqual(sections, ['.aacout.text.dlgtop4', '.bss.dlgtop4'])
        self.assertIn('dlgtopLease:\n\t.space 16', after)
        self.assertIn('\t.type dlgtopLease, %object', after)
        self.assertNotIn('unrelated', after)

    def test_neonx_function_scope_object_needs_a_late_section(self):
        # GCC's form of CtrNeonX_groupPrepare's static int32_t triedFrame = -1 (train 4: triedFrame.120 undefined).
        def helper(section):
            return ('\t.section .text.hot.neonx,"ax",%progbits\nhot:\n\tbx lr\n'
                    '\t.section .text.neonx_cold,"ax",%progbits\nCtrNeonX_groupPrepare:\n\tldr r3, .L5\n\tbx lr\n'
                    '.L5:\n\t.word triedFrame.120\n'
                    f'\t.section {section},"aw"\n\t.align 2\n\t.type triedFrame.120, %object\n'
                    '\t.size triedFrame.120, 4\ntriedFrame.120:\n\t.word -1\n')
        with self.assertRaisesRegex(AssertionError, r"function-scope objects outside its sections.*triedFrame\.120"):
            utwindow_compile.vine_extract.late_sections(helper('.data'), 'neonx')
        after, sections = utwindow_compile.vine_extract.late_sections(helper('.data.neonx'), 'neonx')
        self.assertIn('.data.neonx', sections)
        self.assertIn('FloweryLocal_triedFrame.120:\n\t.word -1', after)
        self.assertNotRegex(after, r'(?<![\w.])triedFrame\.120')

    def test_neonx_pass_fails_by_name_on_code_it_would_drop(self):
        # kgate5260 (r2's link: nxKgate undefined): Neon-X code in a named section the pattern did not keep vanished.
        # A planted .post_hot.text.planted section fails by its name and the object's; the ordinary pass's sections
        # and GCC's own function sections (a function's .text.<name>, its .text.unlikely.<name> cold part) are dropped
        # quietly, as the ordinary pass keeps them.
        def nx(extra):
            return ('\t.section .text.hot.neonx,"ax",%progbits\nhot:\n\tbx lr\n'
                    '\t.section .text.ordinaryDraw,"ax",%progbits\nordinaryDraw:\n\tbx lr\n'
                    '\t.section .text.nxInlined,"ax",%progbits\nnxInlined:\n\tbx lr\n'
                    '\t.section .text.unlikely.nxInlined,"ax",%progbits\nnxInlined.cold:\n\tbx lr\n'
                    '\t.section .text_twocam,"ax",%progbits\ncamDraw:\n\tbx lr\n' + extra)
        ordinary = ('\t.text\nnxInlined:\n\tbx lr\n'
                    '\t.section .text.ordinaryDraw,"ax",%progbits\nordinaryDraw:\n\tbx lr\n'
                    '\t.section .text_twocam,"ax",%progbits\ncamDraw:\n\tbx lr\n')
        planted = '\t.section .post_hot.text.planted,"ax",%progbits\nnxPlanted:\n\tpush {r4, lr}\n\tpop {r4, pc}\n'
        with self.assertRaisesRegex(AssertionError, r'ctr_renderer\.c \(ctr_renderer\.c\.obj\): the neonx pass would '
                                                    r'drop code in \.post_hot\.text\.planted:'):
            utwindow_compile.vine_extract.late_sections(nx(planted), 'neonx', ordinary=ordinary,
                                                        where='ctr_renderer.c (ctr_renderer.c.obj)')
        after, _ = utwindow_compile.vine_extract.late_sections(nx(''), 'neonx', ordinary=ordinary, where='ctr_renderer.c')
        self.assertNotIn('ordinaryDraw', after)
        # Kept by the pattern (its cold section): no failure, the code retained.
        kept, _ = utwindow_compile.vine_extract.late_sections(
            nx(planted.replace('.post_hot.text.planted', '.text.neonx_cold')), 'neonx', ordinary=ordinary,
            where='ctr_renderer.c')
        self.assertIn('nxPlanted:', kept)
        # An empty named section (no instruction) is no code lost.
        utwindow_compile.vine_extract.late_sections(nx('\t.section .post_hot.text.planted,"ax",%progbits\n'), 'neonx',
                                                    ordinary=ordinary, where='ctr_renderer.c')

    def test_neonx_pass_requires_the_ordinary_function_label(self):
        nx = ('\t.section .text.hot.neonx,"ax",%progbits\nhot:\n\tbl nxDraw\n'
              '\t.section .text.nxDraw,"ax",%progbits\nnxDraw:\n\tbx lr\n')
        extract = utwindow_compile.vine_extract
        for ordinary in ('\t.global nxDraw\n', '\t.section .text.nxDraw,"ax",%progbits\n'):
            with self.subTest(ordinary=ordinary), self.assertRaisesRegex(
                AssertionError, r'ctr_renderer\.c \(ctr_renderer\.c\.obj\): the neonx pass would drop code in \.text\.nxDraw:'
            ):
                extract.late_sections(nx, 'neonx', ordinary=ordinary, where='ctr_renderer.c (ctr_renderer.c.obj)')
        ordinary = '\t.text\nnxDraw:\n\tbx lr\n'
        retained, _ = extract.late_sections(nx, 'neonx', ordinary=ordinary)
        self.assertIn('\tbl nxDraw', retained)
        self.assertNotIn('nxDraw:', retained)

    def test_s4_retargets_only_final_presentation_and_display_calls(self):
        for count, development, display_count in ((1, True, 1), (2, False, 3)):
            display = ('__wrap_CtrRenderer_setDisplay:\n' + '\tbl CtrDimlight_setDisplay\n' * display_count +
                       '\t.size __wrap_CtrRenderer_setDisplay, .-__wrap_CtrRenderer_setDisplay\n')
            viewport = 'ctrBeginFrame:\n\tbl setViewport\n\t.size ctrBeginFrame, .-ctrBeginFrame\n'
            destroy = 'ctrDestroy:\n\tbl CtrRenderer_releaseVideo\n\t.size ctrDestroy, .-ctrDestroy\n'
            before = (destroy + viewport + 'CtrRenderer_endFrame.part.0:\n' + '\tbl presentBottom\n' * count +
                      '\t.size CtrRenderer_endFrame.part.0, .-CtrRenderer_endFrame.part.0\n' + display +
                      'other:\n\tbl presentBottom\n\tbl CtrDimlight_setDisplay\n\t.size other, .-other\n')
            after = utwindow_compile.route_top_dialogue(before, development=development)
            self.assertEqual(after.replace('CtrDlgtop_present', 'presentBottom').replace(
                'CtrDlgtop_display', 'CtrDimlight_setDisplay').replace('CtrDlgtop_viewport', 'setViewport').replace(
                'CtrDlgtop_destroy', 'CtrRenderer_releaseVideo'), before)
            self.assertEqual(after.count('bl presentBottom\n'), 1)
            diag = before.replace(display, display.replace('CtrDimlight_setDisplay', 'CtrDimdiag_setDisplay'))
            with self.assertRaisesRegex(AssertionError, 'S4 display calls'):
                utwindow_compile.route_top_dialogue(diag, development=development)
            self.assertEqual(utwindow_compile.route_top_dialogue(
                diag, development=development, display_target='CtrDimdiag_setDisplay'), after)
            for mutant in (before.replace(display, ''), before + before,
                           before.replace('bl CtrDimlight_setDisplay', 'bl unknown'),
                           before.replace('\tbl presentBottom\n' * count, '\tbl unknown\n', 1),
                           before.replace(viewport, ''), before.replace('bl setViewport', 'bl unknown'),
                           before.replace(destroy, ''), before.replace('bl CtrRenderer_releaseVideo', 'bl unknown'),
                           before.replace('bl setViewport', 'bl setViewport\n\tbl setViewport')):
                with self.assertRaises(AssertionError): utwindow_compile.route_top_dialogue(mutant, development=development)
            for wrong_count in (0, 2, 4):
                mutant = before.replace(display, display.replace('\tbl CtrDimlight_setDisplay\n' * display_count,
                    '\tbl CtrDimlight_setDisplay\n' * wrong_count))
                with self.assertRaises(AssertionError): utwindow_compile.route_top_dialogue(mutant, development=development)

    def test_dialogue_public_routes_yield_only_and_diagnostics_select_white_query(self):
        before=('__wrap_CtrRenderer_yieldBottomScreen:\n\tbl CtrScreens_yieldHook\n'
                '\t.size __wrap_CtrRenderer_yieldBottomScreen, .-__wrap_CtrRenderer_yieldBottomScreen\n'
                'emitQuad:\n\tbl recordingSurface\n\tbl CtrDlgwhite_solidDrawIsNoop\n\tbl recordingSurface\n'
                '\t.size emitQuad, .-emitQuad\n'
                'ctrDestroy:\n\tbl CtrDialogue_free\n\t.size ctrDestroy, .-ctrDestroy\n')
        public=utwindow_compile.route_dialogue(before)
        self.assertEqual(public.replace('CtrDlgflash_yield','CtrScreens_yieldHook'),before)
        diagnostic=utwindow_compile.route_dialogue(before,diagnostic=True)
        self.assertEqual(diagnostic.count('bl recordingSurface\n'),1)
        self.assertIn('bl CtrDlgwhite_solidDrawIsNoop\n\tbl CtrDlgflash_recordingSurface',diagnostic)
        self.assertIn('bl CtrDlgflash_free',diagnostic)
        for mutant in (before.replace('CtrScreens_yieldHook','unknown'),before+before):
            with self.assertRaises(AssertionError):utwindow_compile.route_dialogue(mutant)

    def test_routes_every_compiled_copy_of_presents_calls_only(self):
        # Before quickcentre GCC copied one call (six sites); with its band passes each call is emitted once (five).
        for sites in (COPIED, FINAL, tuple(reversed(FINAL))):
            with self.subTest(sites=sites):
                original = fixture(sites)
                routed, count = utwindow_compile.route(original, SOURCE)
                self.assertEqual(count, len(sites))
                self.assertEqual(routed.replace('CtrUtWindow_blitApp', 'blitApp'), original)
                self.assertEqual(routed.count('\tbl\tCtrUtWindow_blitApp\n'), len(sites))
                self.assertIn('presentBottom:\n\t.loc 2 5 5\n\tbl\tblitApp', routed)
                self.assertIn('other:\n\t.loc 2 5 5\n\tbl\tblitApp', routed)
                self.assertIn('\t.word blitApp', routed)

    def test_final_picture_lines_come_from_present(self):
        self.assertEqual(utwindow_compile.present_blit_lines(SOURCE), frozenset(FINAL))
        renderer = Path(__file__).resolve().parents[2] / 'platform/3ds/source/ctr_renderer.c'
        self.assertEqual(len(utwindow_compile.present_blit_lines(renderer.read_text(encoding='utf-8'))), 5)
        for bad in (SOURCE.replace('    blitApp(r, 9);\n}\n#line 100\n', '}\n#line 100\n#line 103\n    blitApp(r, 9);\n'
                                   '#line 100\n', 1),  # another call on a final picture line
                    SOURCE.replace('    blitApp(r, 0);\n', '    blitApp(r, 0); blitApp(r, 0);\n'),
                    SOURCE.replace('#line 100\n', '#line 100 "ctr_renderer.c"\n'),
                    SOURCE.replace('static void present(', 'static void present2('),
                    SOURCE + SOURCE[SOURCE.index('static void present('):]):
            with self.subTest(bad=bad), self.assertRaises(AssertionError):
                utwindow_compile.present_blit_lines(bad)

    def test_stock_fade_and_gameover_routing_preserve_other_operands(self):
        for timing in (False, True):
            routes = [
                ('ctrBeginFrame', 'CtrDlgtop_viewport', 'CtrStockFade_viewport', 'bl'),
                ('ctrDrawRectangle', 'g20origFillRect', 'CtrStockFade_rectangle', 'b'),
                ('CtrRenderer_endFrame.part.0', 'CtrDlgtop_present', 'CtrStockFade_present', 'bl'),
                ('goDrawSprite', 'ctrDrawSprite', 'CtrStockFade_sprite', 'b'),
            ]
            if not timing:
                routes.append(('goDrawSprite', 'utkDrawSpriteBody', 'CtrStockFade_coarseSprite', 'b'))
            bodies = {}
            for caller, old, _, branch in routes:
                bodies[caller] = bodies.get(caller, '') + f'\t{branch} {old}\n'
            text = ''.join(f'{caller}:\n{body}\t.size {caller}, .-{caller}\n' for caller, body in bodies.items())
            unrelated = 'other:\n\tbl CtrDlgtop_present\n\tb g20origFillRect\n\tb emitRect\n\t.size other, .-other\n'
            helpers = '\t.section .text_stockfade,"ax"\nhelper:\n\tbx lr\n'
            after = utwindow_compile.route_stock_fade(text + unrelated, helpers, timing=timing)
            expected = text
            for _, old, new, _ in routes:
                expected = expected.replace(f' {old}\n', f' {new}\n')
            self.assertEqual(after[:len(expected + unrelated)], expected + unrelated)
            self.assertIn('helper:\n\tbx lr\n', after[len(expected + unrelated):])
            original = {'CtrStockFade_present': 'CtrTouchOriginal_fadePresent'}
            touch = '\t.section .text_touchorig_stockfade,"ax"\n' + ''.join(
                f'{name}:\n\tbx lr\n\t.size {name}, .-{name}\n' for name in original.values())
            after = utwindow_compile.route_stock_fade(text + unrelated, helpers + touch, timing=timing, original=True)
            for old, new in original.items():
                expected = expected.replace(f' {old}\n', f' {new}\n')
            self.assertEqual(after[:len(expected + unrelated)], expected + unrelated)
            gameover = {'CtrStockFade_viewport': 'CtrGameover_viewport',
                        'CtrTouchOriginal_fadePresent': 'CtrGameover_present',
                        'CtrStockFade_sprite': 'CtrGameover_titleSprite'}
            if not timing:
                gameover['CtrStockFade_coarseSprite'] = 'CtrGameover_titleCoarse'
            entries = ''.join(f'{name}:\n\tbx lr\n\t.size {name}, .-{name}\n' for name in gameover.values())
            stock = utwindow_compile.route_stock_fade(text + unrelated + entries, helpers + touch,
                                                      timing=timing, original=True)
            chained = utwindow_compile.route_gameover_split(stock, timing=timing)
            expected_chain = expected
            for old, new in gameover.items():
                expected_chain = expected_chain.replace(f' {old}\n', f' {new}\n')
            self.assertEqual(chained, expected_chain + stock[len(expected):])
            rectangle = ('CtrGameover_rectangle:\n\tbx lr\n'
                         '\t.size CtrGameover_rectangle, .-CtrGameover_rectangle\n')
            composed = utwindow_compile.route_gameover_split(stock + rectangle, timing=timing, composer=True)
            self.assertEqual(composed, chained.replace('\tb CtrStockFade_rectangle\n', '\tb CtrGameover_rectangle\n') +
                             rectangle)
            with self.assertRaises(AssertionError):
                utwindow_compile.route_gameover_split(stock, timing=timing, composer=True)
            with self.assertRaises(AssertionError):
                utwindow_compile.route_stock_fade(text + unrelated, helpers, timing=timing, original=True)
            with self.assertRaises(AssertionError):
                utwindow_compile.route_stock_fade(text.replace('b g20origFillRect', 'b unknown') + unrelated, helpers,
                                                  timing=timing)

    def test_rejects_changed_compiler_shape(self):
        copied = fixture()
        first = copied.index('\tbl\tblitApp\n', copied.index('CtrRenderer_endFrame.part.0:'))
        for label, text in (
                ('a source call with no site', fixture(FINAL[:4])),
                ('the magnifier compiled in', fixture(COPIED + (5,))),
                ('a site of an unknown line', fixture(FINAL + (106,))),
                ('a site from another file', copied[:first] + '\t.loc 6 104 5\n' + copied[first:]),
                ('a site with no line', fixture().replace('\t.loc 2 101 13 is_stmt 1 view .LVU101\n', '')),
                ('no line information', re.sub(r'(?m)^\t\.(loc|file) .*\n', '', fixture())),
                ('a call made a tail call', fixture(FINAL).replace('.LVU105\n\tbl\tblitApp', '.LVU105\n\tb\tblitApp')),
                ('a stray tail call beside all five', fixture(FINAL).replace('\t.word blitApp', '\tb\tblitApp')),
                ('a stray conditional call beside all five', fixture(FINAL).replace('\t.word blitApp', '\tblne\tblitApp')),
                ('a compiler clone beside all five', fixture(FINAL).replace('\t.word blitApp', '\tbl\tblitApp.constprop.0')),
                ('an SRA clone beside all five', fixture(FINAL).replace('\t.word blitApp', '\tbl\tblitApp.isra.0')),
                ('a call inherits another call\'s location', fixture(FINAL).replace('\t.word blitApp', '\tbl\tblitApp')),
                ('a final picture call escaped the selected body', fixture(FINAL).replace(
                    'other:\n\t.loc 2 5 5', 'other:\n\t.loc 2 101 13')),
                ('the public body', fixture(name='CtrRenderer_endFrame')),
                ('two bodies', fixture() + fixture())):
            with self.subTest(label), self.assertRaises(AssertionError):
                utwindow_compile.route(text, SOURCE)

    def test_rejects_an_already_routed_body(self):
        with self.assertRaises(AssertionError):
            utwindow_compile.route(utwindow_compile.route(fixture(), SOURCE)[0], SOURCE)

    def test_development_body_routes_presents_calls(self):
        for sites in (COPIED, FINAL):
            before = fixture(sites, name='CtrRenderer_endFrame')
            after, count = utwindow_compile.route(before, SOURCE, development=True)
            self.assertEqual(count, len(sites))
            self.assertEqual(after.replace('CtrUtWindow_blitApp', 'blitApp'), before)
        with self.assertRaises(AssertionError):
            utwindow_compile.route(fixture(FINAL[1:], name='CtrRenderer_endFrame'), SOURCE, development=True)

    def test_uninlined_present(self):
        before = fixture(FINAL, name='present')
        after, actual = utwindow_compile.route(before, SOURCE, development=True)
        self.assertEqual(actual, 5)
        self.assertEqual(after.replace('CtrUtWindow_blitApp', 'blitApp'), before)
        with self.assertRaises(AssertionError):
            utwindow_compile.route(fixture(FINAL[:-1], name='present'), SOURCE, development=True)


def commoned(jump=False):
    """-Os's shape (MinSizeRel): the depth eye's call (104) sets its arguments and joins the other right eye's site (105)
    by falling into it, or by a branch to its label."""
    text = fixture(FINAL[:3] + (105,), name='CtrRenderer_endFrame')
    site = '\t.loc 2 105 13 is_stmt 1 view .LVU105\n'
    if jump:
        return text.replace(site, '.L9:\n' + site).replace(
            '\t.word blitApp', '\t.word blitApp\n\t.loc 2 104 21 is_stmt 1\n\tmov\tr0, r4\n\tb\t.L9')
    return text.replace(site, '\t.loc 2 104 21 is_stmt 1\n\tmov\tr0, r4\n' + site)


class SizeCommoned(unittest.TestCase):
    def test_a_commoned_call_reaches_a_routed_site(self):
        for jump in (False, True):
            before = commoned(jump)
            after, count = utwindow_compile.route(before, SOURCE, development=True, size_optimized=True)
            self.assertEqual(count, 4)
            self.assertEqual(after.replace('CtrUtWindow_blitApp', 'blitApp'), before)

    def test_only_size_builds_may_common_and_only_into_the_blitter(self):
        cases = (
            ('commoned without -Os', commoned(), False),
            ('a call gone, not commoned', fixture(FINAL[:3] + (105,), name='CtrRenderer_endFrame'), True),
            ('a zero-width location is not argument setup', commoned().replace('\tmov\tr0, r4\n', ''), True),
            ('commoned into another call', commoned().replace('\tmov\tr0, r4\n', '\tmov\tr0, r4\n\tbl\tother\n'), True),
            ('a conditional exit first', commoned().replace('\tmov\tr0, r4\n', '\tmov\tr0, r4\n\tbeq\t.L8\n'), True),
            ('a branch to no label', commoned(True).replace('.L9:\n', ''), True),
            ('a foreign site beside it', commoned().replace('\t.word blitApp', '\t.loc 2 5 5\n\tbl\tblitApp'), True),
        )
        for label, text, size in cases:
            with self.subTest(label), self.assertRaises(AssertionError):
                utwindow_compile.route(text, SOURCE, development=True, size_optimized=size)


# quickcentre's copyState reads its band (presentBand, alone in .bss_bsentry_late) through the pool word: the
# ordinary pass names the section anchor GCC sets at its address, the helper pass (no anchors) the object itself.
BAND_BODY = ('copyState:\n\tpush\t{r4, lr}\n\tldr\tr3, .L5\n\tldrsh\tr1, [r3, #2]\n\tldrsh\tr0, [r3]\n'
             '\tpop\t{r4, pc}\n.L6:\n\t.align\t2\n.L5:\n\t.word\t{word}\n\t.size\tcopyState, .-copyState\n')
BAND_DATA = ('\t.section\t.bss_bsentry_late,"aw",%nobits @,"aw"\n\t.align\t2\n\t.set\t.LANCHOR1,. + 0\n'
             '\t.type\tpresentBand, %object\n\t.size\tpresentBand, 4\npresentBand:\n\t.space\t4\n')


class DlgtopAnchor(unittest.TestCase):
    def helper(self):
        return BAND_BODY.replace('{word}', 'presentBand')

    def test_an_exact_anchor_requires_elf_proof(self):
        ordinary = BAND_BODY.replace('{word}', '.LANCHOR1') + BAND_DATA
        with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
            utwindow_compile.check_dlgtop_functions(ordinary, self.helper(), {'copyState'})
        bindings = {}
        self.assertEqual(utwindow_compile.check_dlgtop_functions(
            ordinary, self.helper(), {'copyState'}, anchor_bindings=bindings), set())
        self.assertEqual(bindings, {'copyState': 'presentBand'})

    def test_other_anchor_words_still_need_a_qualified_pair(self):
        other = '\t.type\tother, %object\n\t.size\tother, 4\nother:\n\t.space\t4\n'
        for label, ordinary in (
                ('the anchor at another object',
                 BAND_BODY.replace('{word}', '.LANCHOR1') + BAND_DATA.replace('\t.type\tpresentBand', other +
                                                                             '\t.type\tpresentBand')),
                ('bytes between the anchor and the object',
                 BAND_BODY.replace('{word}', '.LANCHOR1') + BAND_DATA.replace(
                     '. + 0\n', '. + 0\n\t.space\t4\n')),
                ('an addend past the anchor', BAND_BODY.replace('{word}', '.LANCHOR1+4') + BAND_DATA),
                ('an anchor set nowhere', BAND_BODY.replace('{word}', '.LANCHOR2') + BAND_DATA),
                ('another instruction', BAND_BODY.replace('{word}', '.LANCHOR1').replace('ldrsh\tr0', 'ldrh\tr0')
                 + BAND_DATA),
                ('a data-emitting .type tail', BAND_BODY.replace('{word}', '.LANCHOR1')
                 + BAND_DATA.replace('%object', '%object; .space 4')),
                ('a data-emitting .size tail', BAND_BODY.replace('{word}', '.LANCHOR1')
                 + BAND_DATA.replace('.size\tpresentBand, 4', '.size\tpresentBand, 4; .space 4')),
                ('a Thumb/function candidate', BAND_BODY.replace('{word}', '.LANCHOR1')
                 + BAND_DATA.replace('%object', '%function')),
                ('a nonmatching .set rebind', BAND_BODY.replace('{word}', '.LANCHOR1') + BAND_DATA
                 + '\t.set\t.LANCHOR1, presentBand+2\n'),
                ('a same-line rebind', BAND_BODY.replace('{word}', '.LANCHOR1') + BAND_DATA
                 + '\t.space\t4; .set .LANCHOR1, presentBand+2\n')):
            with self.subTest(label), self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
                utwindow_compile.check_dlgtop_functions(ordinary, self.helper(), {'copyState'}, anchor_bindings={})

    def test_the_elf_word_must_name_noninterposable_data_at_its_start(self):
        # Assemble no files in this test: populated ELF32 section/relocation/symbol records, read by the real verifier.
        elf = utwindow_compile.Object.__new__(utwindow_compile.Object)
        elf.names = ['', '.text.copyState', '.bss_bsentry_late', '.rel.text.copyState']
        elf.sections = [[0] * 10, [0, 1, 6, 0, 0, 8, 0, 0, 4, 0], [0, 8, 3, 0, 0, 8, 0, 0, 4, 0],
                        [0, 9, 0, 0, 8, 8, 0, 1, 4, 8]]
        band = dict(name='presentBand', info=1, section=2, value=4, size=4)
        section = dict(name='', info=3, section=2, value=0, size=0)
        function = dict(name='copyState', info=2, section=1, value=0, size=8)
        bind = utwindow_compile.dlgtop_anchor_binding

        def object_word(data, target, addend):
            elf.symbols = [function, data] if data is target else [function, data, target]
            elf.data = struct.pack('<4I', 0xe51f0004, addend, 4, ((len(elf.symbols) - 1) << 8) | 2)
            return bind(elf, 'copyState', 'presentBand')

        self.assertEqual(object_word(band, section, 4), object_word(band, band, 0))
        for label, data, target, addend in (
                ('shifted anchor', band, section, 6),
                ('interposable data', dict(band, info=0x11), section, 4),
                ('Thumb address is not a BSS pointer', band, dict(section, info=2, value=5), 0),
                ('a function relocation is not accepted even at the same byte', band, dict(section, info=2, value=4), 0),
                ('object with no storage', dict(band, size=0), section, 4),
        ):
            with self.subTest(label), self.assertRaisesRegex(AssertionError, 'dlgtop4 anchor object binding'):
                object_word(data, target, addend)


def old_camera_passes():
    # Rebase the six load/store pairs in the recorded dp fixture. The helper's flag serials are
    # canonicalized in assembly, but their exact identities matter in the object.
    raw = (Path(__file__).resolve().parent / 'fixtures/dlgtop_callees_m0b.s').read_text(encoding='utf-8')
    passes = {m[1]: m[2] for m in re.finditer(r'(?ms)^@@ dp (\w+)\n(.*?)(?=^@@ |\Z)', raw)}

    def bodies(kind):
        functions = utwindow_compile.stock_fade_functions(passes[kind])
        return ''.join(f'\t.section .text.{name},"ax",%progbits\n\t.arm\n\t.type {name}, %function\n'
                       f'{name}:\n{functions[name]}\t.size {name}, .-{name}\n' for name in ('emitQuad', 'flushBatch'))

    ordinary = bodies('ordinary').replace('#2031]', '#-1050]')
    ordinary = re.sub(r'#(-110[3-7])\]', lambda m: f'#{int(m[1]) + 236}]', ordinary)
    return ordinary, bodies('helper').replace('logged_.26', 'logged_.27')


class DlgtopM0b(unittest.TestCase):
    """The dlgtop4 callees whose two pass bodies differ in the M0B builds (fixtures/dlgtop_callees_m0b.s):
    emitQuad, flushBatch and presentBottom differ only in how they address their once-flags
    logged_.N (and the pool offsets that moves), and anything more fails the pin. emitQuad also reads shopcentre's
    shopTrace (playtest), through the anchor in one pass and its own pool word in the other. 'dc' is the Old drawcheck
    variant: its flushBatch is its own body (the drawcheck build's command counts), its other two are
    Old's. 'dp' is the Old draw path lab (no playtest, so no shopTrace): Old M0B bodies."""
    NAMES = ('emitQuad', 'flushBatch', 'presentBottom')
    MODELS = {'old': NAMES, 'new': NAMES, 'dc': ('flushBatch',), 'dp': NAMES}
    FLAGS = {'emitQuad': 1, 'flushBatch': 5, 'presentBottom': 1}  # once-flags, each read and set once
    POOL = r'\s*\.word\s+\S+'

    @classmethod
    def setUpClass(cls):
        text = (Path(__file__).resolve().parent / 'fixtures/dlgtop_callees_m0b.s').read_text(encoding='utf-8')
        cls.passes = {tuple(m[1].split()): m[2] for m in re.finditer(r'(?ms)^@@ (\w+ \w+)\n(.*?)(?=^@@ |\Z)', text)}
        assert sorted(cls.passes) == sorted((m, k) for m in cls.MODELS for k in ('ordinary', 'helper'))

    def check(self, model, ordinary=None, helper=None):
        utwindow_compile.check_dlgtop_functions(ordinary or self.passes[(model, 'ordinary')],
                                                helper or self.passes[(model, 'helper')], set(self.MODELS[model]))

    def bodies(self, model, name):
        return [utwindow_compile.stock_fade_canonical(utwindow_compile.stock_fade_functions(
            self.passes[(model, kind)])[name]).splitlines() for kind in ('ordinary', 'helper')]

    def scope(self, model, kind, name):
        text = self.passes[(model, kind)]
        m = re.search(r'(?ms)^%s:\n.*?^\s*\.size\s+%s,' % (name, name), text)
        return text, m.start(), m.end()

    def classify(self, ordinary, helper):
        """Each differing line of the two canonical bodies, local label numbers erased (a pool label one pass lacks
        renumbers every later one): a flag access ([rN, #offset] against [rN]), a pool offset, or a pool word."""
        a = [re.sub(r'\.LF\d+', '.LF', x) for x in ordinary]
        b = [re.sub(r'\.LF\d+', '.LF', x) for x in helper]
        got = {}
        for tag, i1, i2, j1, j2 in difflib.SequenceMatcher(None, a, b, autojunk=False).get_opcodes():
            if tag == 'equal':
                continue
            pa, pb = a[i1:i2], b[j1:j2]
            pairs = zip(pa, pb) if len(pa) == len(pb) else [(x, None) for x in pa] + [(None, y) for y in pb]
            for x, y in pairs:
                if x is None or y is None:
                    kind = 'pool word' if re.fullmatch(self.POOL, x or y) else 'other: %r %r' % (x, y)
                elif re.sub(r'\[(\w+), #-?\d+\]', r'[\1]', x) == y:
                    kind = 'flag access'
                elif re.sub(r'\.LF\+\d+', '.LF', x) == re.sub(r'\.LF\+\d+', '.LF', y):
                    kind = 'pool offset'
                elif re.fullmatch(self.POOL, x) and re.fullmatch(self.POOL, y):
                    kind = 'pool word'
                else:
                    kind = 'other: %r %r' % (x, y)
                got[kind] = got.get(kind, 0) + 1
        return got

    def test_the_pass_bodies_differ_only_in_the_flags_address(self):
        # anchored: the flag at [anchor, #offset], the anchor in the pool; no anchors: the flag's own address, which
        # the canonical form numbers by first use (logged_.<k>). The shopTrace read is the same
        # instruction in both passes; only its pool word differs (anchor against symbol).
        removed = [r'ldrb r2, \[r3, #\d+\]', r'strb r2, \[r3, #\d+\]', r'\.word \.LF\d+', r'\.word \.LF\d+']
        added = [r'ldrb r2, \[r3\]', r'strb r2, \[r3\]', r'\.word logged_\.<\d+>', r'\.word shopTrace']
        for model in ('old', 'new'):
            with self.subTest(model=model):
                bodies = self.bodies(model, 'emitQuad')
                diff = [x for x in difflib.unified_diff(*bodies, lineterm='', n=0) if x[:1] in '+-' and x[:3] not in ('+++', '---')]
                for sign, want in (('-', removed), ('+', added)):
                    got = [x[1:] for x in diff if x[0] == sign]
                    self.assertEqual(len(got), len(want), diff)
                    self.assertTrue(all(re.fullmatch(w, g) for w, g in zip(want, got)), diff)

    def test_each_callee_differs_only_in_its_flags_addressing_and_pool(self):
        for model, names in self.MODELS.items():
            for name in names:
                with self.subTest(model=model, name=name):
                    got = self.classify(*self.bodies(model, name))
                    self.assertLessEqual(set(got), {'flag access', 'pool offset', 'pool word'}, got)
                    self.assertEqual(got['flag access'], 2 * self.FLAGS[name], got)

    def test_the_shape_rule_sees_a_real_change(self):
        ordinary, helper = self.bodies('old', 'flushBatch')
        at = next(i for i, x in enumerate(helper) if re.fullmatch(r'cmp r\d+, #0', x.strip().replace('\t', ' ')))
        helper[at] = helper[at].replace('#0', '#1')
        self.assertTrue(any(k.startswith('other') for k in self.classify(ordinary, helper)))

    def test_the_m0b_bodies_pass(self):
        for model in self.MODELS:
            with self.subTest(model=model):
                self.check(model)

    def test_gallery_fps_overlay_presentbottom_rect_anchor(self):
        ordinary = (self.passes['old', 'ordinary'].replace('.LANCHOR4+1200\n', '.LANCHOR4+1204\n')
                    .replace('#993]', '#1011]'))
        helper = self.passes['old', 'helper']
        mode = utwindow_compile.dlgtop_mode(['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_TWOCAM',
                                              '-DCTRPORT_M0B', '-DCTRPORT_SHOPCENTRE_TRACE'])
        self.assertEqual(utwindow_compile.check_dlgtop_functions(ordinary, helper, {'presentBottom'}, mode),
                         {('presentBottom', 'playtest-twocam-o3ds')})
        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
            utwindow_compile.check_dlgtop_functions(ordinary, helper, {'presentBottom'}, 'twocam-release-o3ds')

    def test_a_body_changed_past_its_addressing_fails(self):
        # a real instruction in either pass, the flag at another offset (a moved static is requalified, not taken), or
        # the helper pass reading another static where it reads shopTrace
        for model, offset in (('old', 2031), ('new', 1947)):
            for kind, old, new in (('ordinary', '\tcmp\tr2, #0\n', '\tcmp\tr2, #1\n'),
                                   ('helper', '\tcmp\tr2, #0\n', '\tcmp\tr2, #1\n'),
                                   ('ordinary', '\tbl\trecordQuad\n', '\tbl\tcastleQuad\n'),
                                   ('ordinary', '[r3, #%d]' % offset, '[r3, #%d]' % (offset + 4)),
                                   ('helper', '\t.word\tshopTrace\n', '\t.word\tshopPlaceTrace\n')):
                with self.subTest(model=model, kind=kind, new=new.strip()):
                    text = self.passes[(model, kind)]
                    self.assertIn(old, text)
                    with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
                        self.check(model, **{kind: text.replace(old, new, 1)})

    def test_each_callee_changed_past_its_addressing_fails(self):
        # flushBatch and presentBottom: a compare in either pass, or one of the ordinary pass's flags at another offset
        for model, names in self.MODELS.items():
            for name in set(names) - {'emitQuad'}:
                removed = [x for x in difflib.unified_diff(*self.bodies(model, name), lineterm='', n=0)
                           if x[:1] == '-' and x[:3] != '---']
                flag = next(re.search(r'\[\w+, #-?\d+\]', x)[0] for x in removed if re.search(r'\[\w+, #-?\d+\]', x))
                moved = re.sub(r'#(-?\d+)', lambda m: '#%d' % (int(m[1]) + 4), flag)
                for kind, old, new in (('ordinary', None, None), ('helper', None, None), ('ordinary', flag, moved)):
                    text, start, end = self.scope(model, kind, name)
                    if old is None:
                        old = re.search(r'\tcmp\t\w+, #0\n', text[start:end])[0]
                        new = old.replace('#0', '#1')
                    with self.subTest(model=model, name=name, kind=kind, new=new.strip()):
                        self.assertIn(old, text[start:end])
                        mutant = text[:start] + text[start:end].replace(old, new, 1) + text[end:]
                        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', '%s'" % name):
                            self.check(model, **{kind: mutant})

    def test_old_camera_once_bytes_require_the_exact_bodies_and_mode(self):
        ordinary, helper = old_camera_passes()
        for name, offset in (('emitQuad', -1050), ('flushBatch', -871)):
            modes = {'twocam-release-o3ds', 'twocam-lab-o3ds'}
            if name == 'flushBatch':  # Same instructions, different ELF bindings.
                modes.add('playtest-twocam-o3ds')
            for mode in {m for _, m in utwindow_compile.DLGTOP_MODE_PAIRS} | {None}:
                with self.subTest(name=name, mode=mode):
                    if mode in modes:
                        taken = utwindow_compile.check_dlgtop_functions(ordinary, helper, {name}, mode)
                        self.assertEqual(taken, {(name, mode)})
                        moved = ordinary.replace(f'#{offset}]', f'#{offset + 1}]', 1)
                        with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
                            utwindow_compile.check_dlgtop_functions(moved, helper, {name}, mode)
                    else:
                        with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
                            utwindow_compile.check_dlgtop_functions(ordinary, helper, {name}, mode)

    def test_composed_drawcheck_takes_only_its_model_and_shape(self):
        command = ['-DCTRPORT_TWOCAM', '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH', '-DCTRPORT_FLIGHT_PLAY',
                   '-DCTRPORT_PRESENTPUB', '-DCTRPORT_NO_BOTTOMFRAME', '-DCTRPORT_DRAWCHECK',
                   '-DCTRPORT_DLGFLASH_LOG', '-DCTRPORT_SHOT_EPOCH', '-DCTRPORT_REND2_LAB']
        old = [*command, '-DCTRPORT_TARGET_O3DS', '-DCTRPORT_LEVER1']
        new = [*command, '-DCTRPORT_TARGET_N3DS']
        helper = self.passes['dc', 'helper']
        for args, other, model, displacement in ((old, new, 'o3ds', 228), (new, old, 'n3ds', 144)):
            # Actual Old/New ordinary pass deltas from the captured historical drawcheck body.
            ordinary, count = re.subn(r'#(-110[3-7])\]', lambda m: f'#{int(m[1]) + displacement}]',
                                      self.passes['dc', 'ordinary'])
            self.assertEqual(count, 10)

            def check(cmd, text=ordinary):
                return utwindow_compile.check_dlgtop_functions(text, helper, {'flushBatch'},
                                                               utwindow_compile.dlgtop_mode(cmd))

            self.assertEqual(check(args), {('flushBatch', f'twocam-lab-drawcheck-{model}')})
            for neighbor in (other, [*args, '-DCTRPORT_M0B_T1'], [*args, '-DCTRPORT_SHOPCENTRE_TRACE'],
                             [x for x in args if x != '-DCTRPORT_DRAWCHECK']):
                with self.subTest(model=model, neighbor=neighbor), self.assertRaisesRegex(
                        AssertionError, 'dlgtop4 pass mismatch'):
                    check(neighbor)
            with self.assertRaisesRegex(AssertionError, 'dlgtop4 pass mismatch'):
                check(args, ordinary.replace('cmp\tr2, #0', 'cmp\tr2, #1', 1))

    def test_the_drawcheck_body_is_not_olds(self):
        # the drawcheck variant passes on its own pair, not on Old's: its passes in place of Old's fail
        for kind in ('ordinary', 'helper'):
            with self.subTest(kind=kind):
                self.assertNotEqual(self.bodies('dc', 'flushBatch'), self.bodies('old', 'flushBatch'))
                other = 'helper' if kind == 'ordinary' else 'ordinary'
                mixed = {kind: self.passes[('dc', kind)], other: self.passes[('old', other)]}
                with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'flushBatch'"):
                    utwindow_compile.check_dlgtop_functions(mixed['ordinary'], mixed['helper'], {'flushBatch'})


class DlgtopTwocamRelease(unittest.TestCase):
    """emitPageTiles' two pass bodies in the release-form two-camera builds (fixtures/dlgtop_emitpagetiles_twocam.s,
    Old and New Steam release compiles with camera BSS isolated): taken as its model's exact pair in its own mode
    (DLGTOP_MODE_PAIRS, dlgtop_mode), nowhere else, and any change to either body fails."""
    RELEASE = ['-DCTRPORT_TWOCAM', '-DCTRPORT_M0B_T1']
    MODELS = {'o3ds': '-DCTRPORT_TARGET_O3DS', 'n3ds': '-DCTRPORT_TARGET_N3DS'}
    CALLEES = {'emitPageTiles'}

    @classmethod
    def setUpClass(cls):
        text = (Path(__file__).resolve().parent / 'fixtures/dlgtop_emitpagetiles_twocam.s').read_text(encoding='utf-8')
        cls.passes = {tuple(m[1].split()): m[2] for m in re.finditer(r'(?ms)^@@ (\w+ \w+)\n(.*?)(?=^@@ |\Z)', text)}
        assert sorted(cls.passes) == sorted((m, k) for m in cls.MODELS for k in ('ordinary', 'helper'))

    def check(self, model, mode, ordinary=None, helper=None):
        utwindow_compile.check_dlgtop_functions(ordinary or self.passes[(model, 'ordinary')],
                                                helper or self.passes[(model, 'helper')], self.CALLEES, mode)

    def test_the_mode_is_the_release_form_two_camera_build_of_one_model(self):
        for model, define in self.MODELS.items():
            with self.subTest(model=model):
                self.assertEqual(utwindow_compile.dlgtop_mode(['-O2', define, *self.RELEASE]), 'twocam-release-' + model)
                self.assertIsNone(utwindow_compile.dlgtop_mode(['-O2', define, '-DCTRPORT_TWOCAM']))  # lab and -pt
                self.assertIsNone(utwindow_compile.dlgtop_mode(['-O2', define, '-DCTRPORT_M0B_T1']))  # no cameras
        self.assertIsNone(utwindow_compile.dlgtop_mode([*self.MODELS.values(), *self.RELEASE]))

    def test_the_plain_mode_is_only_the_old_build_without_composer_or_cameras(self):
        old = ['-O2', self.MODELS['o3ds'], '-DCTRPORT_NO_BOTTOMFRAME', '-DCTRPORT_REND2_LAB']
        self.assertEqual(utwindow_compile.dlgtop_mode(old), 'plain-o3ds')
        self.assertEqual(utwindow_compile.dlgtop_mode([*old, *self.RELEASE]), 'twocam-release-o3ds')
        for extra in ('-DCTRPORT_M0B', '-DCTRPORT_M0B_T1', '-DCTRPORT_SHOPCENTRE_TRACE', '-DCTRPORT_TWOCAM',
                      self.MODELS['n3ds']):
            with self.subTest(extra=extra):
                self.assertIsNone(utwindow_compile.dlgtop_mode([*old, extra]))
        self.assertIsNone(utwindow_compile.dlgtop_mode(['-O2', self.MODELS['n3ds']]))

    def test_each_model_passes_in_its_own_mode(self):
        for model, define in self.MODELS.items():
            with self.subTest(model=model):
                self.check(model, utwindow_compile.dlgtop_mode([define, *self.RELEASE]))

    def test_no_other_mode_takes_a_pair(self):
        for model in self.MODELS:
            other = 'n3ds' if model == 'o3ds' else 'o3ds'
            for mode in (None, 'twocam-release-' + other):
                with self.subTest(model=model, mode=mode):
                    with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'emitPageTiles'"):
                        self.check(model, mode)

    def test_a_changed_body_fails(self):
        # a register, an anchor offset, a callee, the (1,0) argument, the frame, the stack argument's offset, the
        # helper's pool doubleword and the byte it names
        cases = {'o3ds': (('ordinary', '\tldrb\tr3, [r3, #125]', '\tldrb\tr2, [r3, #125]'),
                          ('ordinary', '\tldrb\tr3, [r3, #125]', '\tldrb\tr3, [r3, #129]'),
                          ('ordinary', '\tbl\tpalDrawFrom\n', '\tbl\tpalTileTexSlow\n'),
                          ('ordinary', '\tmov\tr8, #1\n', '\tmov\tr8, #2\n'),
                          ('ordinary', '\tsub\tsp, sp, #436\n', '\tsub\tsp, sp, #440\n'),
                          ('ordinary', '[sp, #536]', '[sp, #532]'),
                          ('helper', '\t.word\t1\n\t.word\t0\n', '\t.word\t2\n\t.word\t0\n'),
                          ('helper', '\t.word\tctrTcSetIn\n', '\t.word\tctrTileInside\n')),
                 'n3ds': (('ordinary', '\tldrb\tr3, [r3, #1]', '\tldrb\tr3, [r3, #125]'),
                          ('ordinary', '\tldrb\tr3, [r3]\t', '\tldrb\tr3, [r3, #4]\t'))}
        for model, changes in cases.items():
            mode = 'twocam-release-' + model
            for kind, old, new in changes:
                with self.subTest(model=model, kind=kind, new=new.strip()):
                    text = self.passes[(model, kind)]
                    self.assertIn(old, text)
                    with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'emitPageTiles'"):
                        self.check(model, mode, **{kind: text.replace(old, new, 1)})


class DlgtopTwocamPresentBottomOld(unittest.TestCase):
    """presentBottom's two pass bodies in the Old release-form two-camera build (fixtures/dlgtop_presentbottom_twocam.s,
    an Old Steam release compile): taken in that mode only, and a moved once byte or anchor, another
    instruction, register or callee fails."""
    CALLEES = {'presentBottom'}

    @classmethod
    def setUpClass(cls):
        text = (Path(__file__).resolve().parent / 'fixtures/dlgtop_presentbottom_twocam.s').read_text(encoding='utf-8')
        cls.passes = {m[1]: m[2] for m in re.finditer(r'(?ms)^@@ o3ds (\w+)\n(.*?)(?=^@@ |\Z)', text)}
        assert sorted(cls.passes) == ['helper', 'helperdefs', 'ordinary']
        # Keep the historic assembly as a negative; rebase just its measured BSS and rect operands.
        cls.base = cls.passes['ordinary']
        cls.passes['ordinary'] = cls.base.replace('#993]', '#1011]').replace('.LANCHOR5+1208', '.LANCHOR5+1204')

    def check(self, mode, ordinary=None, helper=None):
        utwindow_compile.check_dlgtop_functions(ordinary or self.passes['ordinary'], helper or self.passes['helper'],
                                                self.CALLEES, mode)

    def test_old_release_form_two_camera_mode_takes_it(self):
        self.check(utwindow_compile.dlgtop_mode(['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_TWOCAM', '-DCTRPORT_M0B_T1']))

    def test_old_release_form_fps_overlay_rect_anchor(self):
        for old in (self.base, self.base.replace('+1208', '+1204'), self.passes['ordinary'].replace('+1204', '+1208')):
            with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                self.check('twocam-release-o3ds', ordinary=old)
        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
            self.check('twocam-release-n3ds')

    def test_old_camera_lab_admits_only_the_qualified_rect_anchor(self):
        ordinary = self.passes['ordinary']
        command = ['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_TWOCAM', '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH',
                   '-DCTRPORT_FLIGHT_PLAY', '-DCTRPORT_PRESENTPUB', '-DCTRPORT_NO_BOTTOMFRAME']
        mode = utwindow_compile.dlgtop_mode(command)
        self.assertEqual(mode, 'twocam-lab-o3ds')
        self.check(mode, ordinary=ordinary)
        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
            self.check(mode, ordinary=self.base)
        for other in ([a for a in command if a != '-DCTRPORT_DRAWPATH'],
                      [a for a in command if a != '-DCTRPORT_FLIGHT_PLAY'],
                      [a for a in command if a != '-DCTRPORT_PRESENTPUB'], command[:-1],
                      ['-DCTRPORT_TARGET_N3DS', *command[1:]], [*command, '-DCTRPORT_SHOPCENTRE_TRACE']):
            if other[0] == '-DCTRPORT_TARGET_N3DS':
                self.assertEqual(utwindow_compile.dlgtop_mode(other), 'twocam-lab-n3ds')
            elif '-DCTRPORT_SHOPCENTRE_TRACE' not in other:
                self.assertIsNone(utwindow_compile.dlgtop_mode(other))
            with self.subTest(command=other), self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                self.check(utwindow_compile.dlgtop_mode(other), ordinary=ordinary)

    def test_new_camera_lab_admits_only_the_new_pair(self):
        # milestone lab-new and touchtest-new (the same recipe plus CTRPORT_BTH_LOG): the New release pair
        ordinary = self.passes['ordinary'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear').replace('#1011]', '#931]')
        helper = self.passes['helper'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear')
        command = ['-DCTRPORT_TARGET_N3DS', '-DCTRPORT_TWOCAM', '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH',
                   '-DCTRPORT_FLIGHT_PLAY', '-DCTRPORT_PRESENTPUB', '-DCTRPORT_NO_BOTTOMFRAME']
        for lab in (command, [*command, '-DCTRPORT_BTH_LOG']):
            self.assertEqual(utwindow_compile.dlgtop_mode(lab), 'twocam-lab-n3ds')
        self.check('twocam-lab-n3ds', ordinary=ordinary, helper=helper)
        for mode, asm, hlp in (('twocam-lab-n3ds', None, None), ('twocam-lab-n3ds', ordinary.replace('+1204', '+1208'), helper),
                                ('twocam-lab-o3ds', ordinary, helper)):
            with self.subTest(mode=mode), self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                self.check(mode, ordinary=asm, helper=hlp)
        for other in ([a for a in command if a != '-DCTRPORT_DRAWPATH'], command[:-1],
                      [a for a in command if a != '-DCTRPORT_TWOCAM'], [*command, '-DCTRPORT_TARGET_O3DS']):
            self.assertIsNone(utwindow_compile.dlgtop_mode(other), other)

    def test_new_shots_lab_is_its_own_mode(self):
        # The shots lab: lab-new's flags plus CTRPORT_PLAYER_SHOTS. Its pair is the New
        # release pair; it keys its own bindings (the once flag's GCC number), and no other recipe takes that mode.
        ordinary = self.passes['ordinary'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear').replace('#1011]', '#931]')
        helper = self.passes['helper'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear')
        lab = ['-DCTRPORT_TARGET_N3DS', '-DCTRPORT_TWOCAM', '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH',
               '-DCTRPORT_FLIGHT_PLAY', '-DCTRPORT_PRESENTPUB', '-DCTRPORT_NO_BOTTOMFRAME']
        shots = [*lab, '-DCTRPORT_PLAYER_SHOTS']
        self.assertEqual(utwindow_compile.dlgtop_mode(shots), 'twocam-lab-shots-n3ds')
        self.assertEqual(utwindow_compile.check_dlgtop_functions(ordinary, helper, self.CALLEES,
                                                                 'twocam-lab-shots-n3ds'),
                         {('presentBottom', 'twocam-lab-shots-n3ds')})
        for asm, hlp in ((None, None), (ordinary.replace('+1204', '+1208'), helper),
                         (ordinary.replace('#931]', '#1011]'), helper)):
            with self.subTest(asm=asm), self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                self.check('twocam-lab-shots-n3ds', ordinary=asm, helper=hlp)
        # every other recipe keeps its mode: lab-new, touchtest-new with shots, the Old lab with shots, and the
        # release-form and playtest builds with shots
        for other, mode in ((lab, 'twocam-lab-n3ds'), ([*shots, '-DCTRPORT_BTH_LOG'], 'twocam-lab-n3ds'),
                            (['-DCTRPORT_TARGET_O3DS', *shots[1:]], 'twocam-lab-o3ds'),
                            ([*shots, '-DCTRPORT_M0B_T1'], 'twocam-release-n3ds'),
                            ([*shots, '-DCTRPORT_SHOPCENTRE_TRACE'], 'playtest-twocam-n3ds'),
                            ([a for a in shots if a != '-DCTRPORT_PRESENTPUB'], None)):
            self.assertEqual(utwindow_compile.dlgtop_mode(other), mode, other)

    def test_new_release_form_fps_overlay_rect_anchor(self):
        ordinary = self.passes['ordinary'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear').replace('#1011]', '#931]')
        helper = self.passes['helper'].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear')
        self.check('twocam-release-n3ds', ordinary=ordinary, helper=helper)
        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
            self.check('twocam-release-o3ds', ordinary=ordinary, helper=helper)

    # The playtest builds' one float run (both passes; GCC's register choice there, s14/s15 swapped, one vldr moved).
    PT_RUN = ('\tvldmia.32\tr3!, {s15}\n\tvmov.f32\ts14, s17\n\tvldr.32\ts13, [r3, #12]\n\tvmla.f32\ts14, s16, s15\n'
              '\tvmov.f32\ts15, s18\n\tvmla.f32\ts15, s16, s13\n\tcmp\tr3, ip\n'
              '\tvstmia.32\tr0!, {s14}\n\tvstmia.32\tr1!, {s15}\n',
              '\tvldmia.32\tr3!, {s14}\n\tvmov.f32\ts15, s17\n\tvmla.f32\ts15, s16, s14\n\tvstmia.32\tr0!, {s15}\n'
              '\tvmov.f32\ts15, s18\n\tvldr.32\ts14, [r3, #12]\n\tvmla.f32\ts15, s16, s14\n\tcmp\tr3, ip\n'
              '\tvstmia.32\tr1!, {s15}\n')

    def test_playtest_modes_take_their_own_pairs(self):
        # milestone pt-old/pt-new and the New gallery: the fixture with the rect at +1204 and the playtest float run
        # reproduces their actual pairs (New: direct C3D_FrameBufClear and the once byte at #931).
        run, pt_run = self.PT_RUN
        old = (self.passes['ordinary'].replace(run, pt_run), self.passes['helper'].replace(run, pt_run))
        new = (old[0].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear').replace('#1011]', '#931]'),
               old[1].replace('CtrBoxcache_frameBufClear', 'C3D_FrameBufClear'))
        for (ordinary, helper), takes in ((old, ('playtest-o3ds', 'playtest-twocam-o3ds')),
                                          (new, ('playtest-n3ds', 'playtest-twocam-n3ds'))):
            self.assertNotEqual(ordinary, self.passes['ordinary'])
            for mode in sorted({m for _, m in utwindow_compile.DLGTOP_MODE_PAIRS} | {None}, key=str):
                with self.subTest(mode=mode, takes=takes):
                    if mode in takes:
                        self.assertEqual(utwindow_compile.check_dlgtop_functions(ordinary, helper, self.CALLEES, mode),
                                         {('presentBottom', mode)})
                    else:
                        with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                            self.check(mode, ordinary=ordinary, helper=helper)
        self.assertEqual(utwindow_compile.dlgtop_mode(['-DCTRPORT_TARGET_N3DS', '-DCTRPORT_M0B',
                                                       '-DCTRPORT_SHOPCENTRE_TRACE']), 'playtest-n3ds')

    def test_no_other_mode_takes_it(self):
        # camera off, incomplete lab and New
        for command in (['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_M0B_T1'], ['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_TWOCAM'],
                        ['-DCTRPORT_TARGET_N3DS', '-DCTRPORT_TWOCAM', '-DCTRPORT_M0B_T1']):
            with self.subTest(command=command):
                with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                    self.check(utwindow_compile.dlgtop_mode(command))

    def test_a_changed_body_fails(self):
        # Adjacent once bytes, rect addend, register, branch, callee and helper byte offset.
        cases = (('ordinary', '\tldrb\tr3, [r3, #1011]', '\tldrb\tr3, [r3, #1010]'),
                 ('ordinary', '\tstrb\tr3, [r2, #1011]', '\tstrb\tr3, [r2, #1012]'),
                 ('ordinary', '\t.word\t.LANCHOR5+1204\n', '\t.word\t.LANCHOR5+1212\n'),
                 ('ordinary', '\tldrb\tr3, [r3, #1011]', '\tldrb\tr2, [r3, #1011]'),
                 ('ordinary', '\tbne\t.L19325\n', '\tbeq\t.L19325\n'),
                 ('ordinary', '\tbl\tCtrBoxcache_frameBufClear\n', '\tbl\tapplyBottomBacklight\n'),
                 ('helper', '\tstrb\tr3, [r2]\n', '\tstrb\tr3, [r2, #1]\n'))
        mode = 'twocam-release-o3ds'
        for kind, old, new in cases:
            with self.subTest(kind=kind, new=new.strip()):
                text = self.passes[kind]
                self.assertIn(old, text)
                with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'presentBottom'"):
                    self.check(mode, **{kind: text.replace(old, new, 1)})


class DlgtopTwocamBindings(unittest.TestCase):
    """DLGTOP_MODE_BINDINGS: a taken mode pair's ordinary words in an assembled object (the shapes of the release
    objects: emitPageTiles' .bss_twocam anchor at +0x2e0, presentBottom's rect, once-flag and warning words at
    +0xb98/+0xb9c/+0xba0) and its helper words in the assembled helper (the fixtures' helper bodies and definitions,
    with the camera bytes declared as the release passes do). The as-built shapes pass; each changed binding fails for
    its own reason."""
    PB = ('\t.bss\n\t.align\t2\n\t.space\t16\n.LANCHOR30 = . + 0\n\t.space\t1010\n'
          + ''.join('\t.type\t{0}, %object\n\t.size\t{0}, 1\n{0}:\n\t.space\t1\n'.format(n)
                    for n in ('logged_.47', 'logged_.91', 'logged_.35'))
          + '\t.section\t.rodata\n\t.align\t2\n\t.space\t8\n.LANCHOR5 = . + 0\n\t.space\t1208\n'
          '\t.word\t0, 0, 1134559232, 1131413504\n'
          '\t.section\t.rodata.str1.4,"aMS",%progbits,1\n\t.align\t2\n\t.space\t12\n'
          '.LC449:\n\t.ascii\t"Renderer: dialogue drew a surface, left off the bottom screen\\012\\000"\n'
          '\t.section\t.text.presentBottom,"ax",%progbits\n\t.align\t2\n\t.arm\n\t.type\tpresentBottom, %function\n'
          'presentBottom:\n\tldr\tr2, .Lrect\n\tldr\tr3, .Lflag\n\tldrb\tr3, [r3, #1011]\n\tldr\tr2, .Lflag\n'
          '\tldr\tr0, .Lwarn\n\tstrb\tr3, [r2, #1011]\n\tbx\tlr\n\t.org\t0xb98\n'
          '.Lrect:\n\t.word\t.LANCHOR5+1208\n.Lflag:\n\t.word\t.LANCHOR30\n.Lwarn:\n\t.word\t.LC449\n'
          '\t.size\tpresentBottom, .-presentBottom\n')
    EPT = ('\t.section\t.bss_twocam,"aw",%nobits\n\t.align\t2\n.LANCHOR7 = . + 0\n'
           '\t.type\tctrTcSetIn, %object\n\t.size\tctrTcSetIn, 1\nctrTcSetIn:\n\t.space\t125\n'
           '\t.type\tctrTileInside, %object\n\t.size\tctrTileInside, 1\nctrTileInside:\n\t.space\t1\n'
           '\t.section\t.text.emitPageTiles,"ax",%progbits\n\t.align\t2\n\t.arm\n\t.type\temitPageTiles, %function\n'
           'emitPageTiles:\n\tldr\tr3, .Lanchor\n\tldrb\tr3, [r3, #125]\n\tldr\tr3, .Lanchor\n\tldrb\tr3, [r3]\n'
           '\tbx\tlr\n\t.org\t0x2e0\n.Lanchor:\n\t.word\t.LANCHOR7\n\t.size\temitPageTiles, .-emitPageTiles\n')
    OLD = {('emitPageTiles', 'twocam-release-o3ds'), ('presentBottom', 'twocam-release-o3ds')}

    @classmethod
    def setUpClass(cls):
        cls.gcc = shutil.which('arm-none-eabi-gcc') or next((p for p in (
            Path(k) / 'bin' / ('arm-none-eabi-gcc.exe' if os.name == 'nt' else 'arm-none-eabi-gcc')
            for k in (os.environ.get('DEVKITARM'), 'C:/devkitPro/devkitARM') if k) if p.is_file()), None)
        texts = ((Path(__file__).resolve().parent / 'fixtures/dlgtop_presentbottom_twocam.s').read_text(encoding='utf-8'),
                 (Path(__file__).resolve().parent / 'fixtures/dlgtop_emitpagetiles_twocam.s').read_text(encoding='utf-8'))
        pb, ept = ({m[1]: m[2] for m in re.finditer(r'(?ms)^@@ (\w+ \w+)\n(.*?)(?=^@@ |\Z)', text)} for text in texts)
        # presentBottom's and emitPageTiles' helper bodies (the two models' emitPageTiles are the same), definitions
        code = '\t.section\t.text.{0},"ax",%progbits\n\t.align\t2\n\t.arm\n\t.type\t{0}, %function\n'
        cls.helper = ('\t.arch\tarmv6k\n\t.fpu\tvfp\n\t.syntax unified\n'
                      '\t.section\t.bss_twocam,"aw",%nobits\n\t.align\t2\n'
                      + ''.join('\t.type\t{0}, %object\n\t.size\t{0}, 1\n{0}:\n\t.space\t1\n'.format(n)
                                for n in ('ctrTcSetIn', 'ctrTileInside'))
                      + code.format('presentBottom') + pb['o3ds helper']
                      + code.format('emitPageTiles') + ept['o3ds helper'] + pb['o3ds helperdefs'])

    def setUp(self):
        if self.gcc is None:
            self.skipTest('devkitARM is required to assemble the binding objects')
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.work = Path(work.name)

    def assemble(self, text, name):
        src, obj = self.work / f'{name}.s', self.work / f'{name}.o'
        src.write_text(text, encoding='utf-8')
        subprocess.run([self.gcc, '-c', src, '-o', obj], stdin=subprocess.DEVNULL, check=True, timeout=30)
        return obj

    def check(self, taken, asm=None, helper=None):
        utwindow_compile.check_dlgtop_mode_bindings(self.assemble(asm or self.PB + self.EPT, 'b'),
                                                    self.assemble(helper or self.helper, 'h'), taken)

    @staticmethod
    def old_camera_header(flush_flags):
        header = '\t.arch armv6k\n\t.fpu vfp\n\t.syntax unified\n\t.bss\n\t.set .LANCHOR11, . + 2048\n'
        for number, offset in ((26, -1051), (27, -1050), *zip(flush_flags, range(-871, -866), strict=True)):
            symbol = f'logged_.{number}'
            header += f'\t.org {2048 + offset}\n\t.type {symbol}, %object\n\t.size {symbol}, 1\n{symbol}:\n\t.space 1\n'
        header += '\t.section .rodata.str1.4,"aMS",%progbits,1\n'
        labels = (272, 280, 276, 271, 267, 274, 279, 265, 266, 273, 278, 281, 81, 268, 269, 270, 275, 282, 277, 439)
        strings = [s for _, _, s in utwindow_compile._FLUSH_LITERALS if isinstance(s, bytes)]
        for label, value in zip(labels, [*strings, utwindow_compile._WIDE_SURFACE], strict=True):
            header += f'.LC{label}:\n\t.byte ' + ','.join(map(str, (*value, 0))) + '\n'

        return header

    def test_old_camera_once_bindings_reject_retargeted_words(self):
        # Anchor the recorded dp instructions over named storage. Changing a helper flag's number or
        # changing the bytes behind a local label is invisible to the canonical body hash.
        ordinary, helper = old_camera_passes()
        header = self.old_camera_header((6, 7, 4, 8, 5))
        obj, aux = self.assemble(header + ordinary, 'b'), self.assemble(header + helper, 'h')
        modes = ('twocam-release-o3ds', 'twocam-lab-o3ds')
        for mode in modes:
            taken = utwindow_compile.check_dlgtop_functions(ordinary, helper, {'emitQuad', 'flushBatch'}, mode)
            utwindow_compile.check_dlgtop_mode_bindings(obj, aux, taken)
        for side, old, new, reason in (
                ('ordinary', '.word\t.LANCHOR11', '.word\t.LANCHOR11-1', 'binding byte'),
                ('helper', 'logged_.27', 'logged_.26', 'helper flag'),
                ('helper', 'logged_.4', 'logged_.8', 'helper flag'),
                ('ordinary', '.word\t.LC272', '.word\t.LC280', 'binding string'),
                ('helper', '.word\tgpuCmdBuf\n', '.word\tgpuCmdBuf+4\n', 'helper external')):
            text = ordinary if side == 'ordinary' else helper
            self.assertIn(old, text)
            changed = self.assemble(header + text.replace(old, new, 1), 'changed')
            a, b = (changed, aux) if side == 'ordinary' else (obj, changed)
            for mode in modes:
                with self.subTest(mode=mode, side=side, old=old), self.assertRaisesRegex(AssertionError, reason):
                    utwindow_compile.check_dlgtop_mode_bindings(a, b, {('emitQuad', mode), ('flushBatch', mode)})

    def test_old_playtest_flush_requires_its_own_flags_in_both_objects(self):
        ordinary, helper = old_camera_passes()
        traced = re.sub(r'logged_\.([4-8])\b', lambda m: f'logged_.{int(m[1]) + 1}', helper)
        objects = []
        for i, (numbers, text) in enumerate((((6, 7, 4, 8, 5), helper), ((7, 8, 5, 9, 6), traced))):
            header = self.old_camera_header(numbers)
            objects.append((self.assemble(header + ordinary, f'b{i}'), self.assemble(header + text, f'h{i}')))
        for mode in ('twocam-release-o3ds', 'twocam-lab-o3ds', 'playtest-twocam-o3ds'):
            taken = utwindow_compile.check_dlgtop_functions(ordinary, traced, {'flushBatch'}, mode)
            self.assertEqual(taken, {('flushBatch', mode)})
            (obj, aux), (other, wrong) = objects if mode != 'playtest-twocam-o3ds' else reversed(objects)
            utwindow_compile.check_dlgtop_mode_bindings(obj, aux, taken)
            with self.subTest(mode=mode), self.assertRaisesRegex(AssertionError, 'binding byte'):
                utwindow_compile.check_dlgtop_mode_bindings(other, aux, taken)
            with self.subTest(mode=mode), self.assertRaisesRegex(AssertionError, 'binding helper flag'):
                utwindow_compile.check_dlgtop_mode_bindings(obj, wrong, taken)

    def rejects(self, reason, taken=None, old=None, new=None, helper=None):
        asm = self.PB + self.EPT
        if old is not None:
            self.assertEqual(asm.count(old), 1, old)
        with self.subTest(reason=reason, new=new), self.assertRaisesRegex(AssertionError, "'" + reason + "'"):
            self.check(taken or self.OLD, asm.replace(old, new) if old is not None else None, helper)

    def test_the_built_shapes_pass(self):
        self.check(self.OLD)
        self.check({('emitPageTiles', 'twocam-release-n3ds')},
                   self.EPT.replace('.space\t125\n', '.space\t1\n').replace('[r3, #125]', '[r3, #1]'))
        self.check(set())  # nothing taken: nothing read

    def test_old_camera_lab_rect_bindings(self):
        key = {('presentBottom', 'twocam-lab-o3ds')}
        asm = self.PB.replace('1208', '1204')
        self.check(key, asm)
        with self.assertRaisesRegex(AssertionError, "'dlgtop4 mode binding data'"):
            self.check(key, asm.replace('1134559232', '1134559233'))

    def test_emitpagetiles_anchor(self):
        key = {('emitPageTiles', 'twocam-release-o3ds')}
        self.rejects('dlgtop4 mode binding byte', key, '\t.word\t.LANCHOR7\n', '\t.word\t.LANCHOR7+4\n')
        self.rejects('dlgtop4 mode binding section', key, '\t.word\t.LANCHOR7\n', '\t.word\t.LANCHOR30\n')
        self.rejects('dlgtop4 mode binding BSS storage', key, '.bss_twocam,"aw",%nobits', '.bss_twocam,"aw",%progbits')
        # a second name whose extent covers ctrTcSetIn's byte
        self.rejects('dlgtop4 mode binding byte', key, 'ctrTcSetIn:\n',
                     '\t.type\tcover, %object\n\t.size\tcover, 4\ncover:\nctrTcSetIn:\n')
        self.rejects('dlgtop4 mode binding accesses', key, '[r3]', '[r3, #1]')
        self.rejects('dlgtop4 mode binding accesses', key, 'ldrb\tr3, [r3]', 'ldr\tr3, [r3]')
        # New's ctrTileInside is at +1.
        self.rejects('dlgtop4 mode binding accesses', {('emitPageTiles', 'twocam-release-n3ds')})

    def test_presentbottom_slots(self):
        key = {('presentBottom', 'twocam-release-o3ds')}
        words = '.Lrect:\n\t.word\t.LANCHOR5+1208\n.Lflag:\n\t.word\t.LANCHOR30\n.Lwarn:\n\t.word\t.LC449\n'
        self.rejects('dlgtop4 mode binding section', key, words,
                     '.Lrect:\n\t.word\t.LANCHOR30\n.Lflag:\n\t.word\t.LANCHOR5+1208\n.Lwarn:\n\t.word\t.LC449\n')
        self.rejects('dlgtop4 mode binding section', key, words,
                     '.Lrect:\n\t.word\t.LANCHOR5+1208\n.Lflag:\n\t.word\t.LC449\n.Lwarn:\n\t.word\t.LANCHOR30\n')
        self.rejects('dlgtop4 mode binding byte', key, '\t.word\t.LANCHOR30\n', '\t.word\t.LANCHOR30+1\n')
        self.rejects('dlgtop4 mode binding byte', key, '\t.word\t.LANCHOR30\n', '\t.word\t.LANCHOR30-1\n')
        self.rejects('dlgtop4 mode binding data', key, '.LANCHOR5+1208\n', '.LANCHOR5+1204\n')
        self.rejects('dlgtop4 mode binding data', key, '1131413504', '1131413505')
        self.rejects('dlgtop4 mode binding string', key, 'left off the', 'left of the')
        self.rejects('dlgtop4 mode binding data storage', key, '\t.section\t.rodata\n', '\t.section\t.rodata,"aw"\n')
        self.rejects('dlgtop4 mode binding slots', key, '\t.word\t.LC449\n', '\t.word\t.LC449\n\t.word\t.LANCHOR30\n')
        self.rejects('dlgtop4 mode binding unused word', key, '\tldr\tr0, .Lwarn\n', '\tmov\tr0, #0\n')
        self.rejects('dlgtop4 mode binding relocation kinds', key, '\tbx\tlr\n\t.org\t0xb98\n',
                     '\tbx\tlr\n\t.word\t.LANCHOR30-.\n\t.org\t0xb98\n')

    def test_fps_overlay_presentbottom_other_mode_bindings(self):
        for mode, offset, flag in (('twocam-release-n3ds', 931, 'logged_.32'), ('twocam-lab-n3ds', 931, 'logged_.32'),
                                   ('twocam-lab-shots-n3ds', 931, 'logged_.33'),
                                   ('playtest-twocam-o3ds', 1011, 'logged_.92'), ('playtest-o3ds', 1011, 'logged_.92'),
                                   ('playtest-n3ds', 931, 'logged_.32'), ('playtest-twocam-n3ds', 931, 'logged_.32')):
            key = {('presentBottom', mode)}
            # Same slot shape as Old; only the owned byte's offset and name differ.
            asm = (self.PB.replace('space\t1010', 'space\t%d' % (offset - 1))
                   .replace('#1011]', '#%d]' % offset).replace('logged_.91', flag))
            with self.subTest(mode=mode):
                self.check(key, asm=asm)
                with self.assertRaisesRegex(AssertionError, 'dlgtop4 mode binding byte'):
                    self.check(key, asm=asm.replace(flag, 'wrongByte'))

    def test_new_lab_once_flag_names_are_per_mode(self):
        # The player-shots message renumbers the once flag, without moving its byte.
        def asm(at, beside):
            return (self.PB.replace('space\t1010', 'space\t930').replace('#1011]', '#931]')
                    .replace('logged_.47', beside).replace('logged_.91', at))
        lab, shots = {('presentBottom', 'twocam-lab-n3ds')}, {('presentBottom', 'twocam-lab-shots-n3ds')}
        self.check(lab, asm('logged_.32', 'logged_.72'))
        self.check(shots, asm('logged_.33', 'logged_.73'))
        for key, text in ((shots, asm('logged_.32', 'logged_.33')), (shots, asm('logged_.32', 'logged_.73')),
                          (lab, asm('logged_.33', 'logged_.32')), (lab, asm('logged_.33', 'logged_.72'))):
            with self.subTest(key=key), self.assertRaisesRegex(AssertionError, "'dlgtop4 mode binding byte'"):
                self.check(key, asm=text)

    def test_helper_definitions(self):
        defs = self.helper[self.helper.index('\t.section\t.rodata\n'):]
        cases = (('dlgtop4 mode binding helper data', defs, defs.replace('1131413504', '1131479040')),
                 ('dlgtop4 mode binding helper string', defs, defs.replace('left off the bot', 'left of the bot')),
                 ('dlgtop4 mode binding helper BSS storage', '\t.bss\n', '\t.data\n'),
                 ('dlgtop4 mode binding helper flag', defs,
                  defs + '\t.text\n\t.type\tother, %function\nother:\n\tldr\tr3, .L9\n\tbx\tlr\n.L9:\n'
                  '\t.word\tlogged_.89\n\t.size\tother, .-other\n'),
                 # the flag's or a camera byte's definition gone, sized 0, covered, or an alias of another byte
                 ('dlgtop4 mode binding helper undefined', '\t.word\tlogged_.89\n', '\t.word\tlogged_.88\n'),
                 ('dlgtop4 mode binding helper undefined', 'ctrTcSetIn:\n\t.space\t1\n', '\t.space\t1\n'),
                 ('dlgtop4 mode binding helper byte', '\t.size\tlogged_.89, 1\n', ''),
                 ('dlgtop4 mode binding helper byte', 'logged_.89:\n', '\t.size\tcover, 2\ncover:\nlogged_.89:\n'),
                 ('dlgtop4 mode binding helper byte', 'ctrTcSetIn:\n\t.space\t1\n', '\t.set\tctrTcSetIn, ctrTileInside\n'),
                 ('dlgtop4 mode binding helper symbol', '\t.word\tctrTcSetIn\n', '\t.word\tctrTileInside\n'),
                 # the camera bytes in another NOBITS section than the ordinary slot's
                 ('dlgtop4 mode binding helper symbol', '\t.section\t.bss_twocam,"aw",%nobits\n', '\t.bss\n'),
                 # moving the warning's NUL past a label extends the text from "\n" to "\n!"
                 ('dlgtop4 mode binding helper string', '\t.ascii\t"tom screen\\012\\000"\n',
                  '\t.ascii\t"tom screen\\012"\n.Lnext_warn_chunk:\n\t.ascii\t"!\\000"\n'),
                 ('dlgtop4 mode binding helper string', '\t.ascii\t"tom screen\\012\\000"\n',
                  '\t.ascii\t"tom screen\\012!\\000"\n'))
        for reason, old, new in cases:
            self.assertEqual(self.helper.count(old), 1, old)
            self.rejects(reason, helper=self.helper.replace(old, new))
        # another number for the same flag is the pass's own: taken when the bindings agree
        self.check(self.OLD, helper=self.helper.replace('logged_.89', 'logged_.7'))


class DlgtopEmitQuadPlaytest(unittest.TestCase):
    """emitQuad's two pass bodies in the playtest builds (fixtures/dlgtop_emitquad_playtest.s: milestone pt-old and
    pt-new, the retained base pass files): taken as its model's pair in its own mode only, and only as the
    M0B pair with the shopTrace read's immediate moved (shopState now sits before it in .bss_shopcentre). The
    object check binds the trace word to shopTrace through .bss_shopcentre's anchor, the once flag and the warning, so
    a moved layout or another anchor with the same instructions fails, as does any changed instruction."""
    FIXTURE, MODE, CAMERAS = 'fixtures/dlgtop_emitquad_playtest.s', 'playtest-', []
    # define, rcjoin M0B fixture model, once-flag offset, flag, ordinary .bss anchor, ordinary .bss_shopcentre anchor
    MODELS = {'o3ds': ('-DCTRPORT_TARGET_O3DS', 'old', -1046, 'logged_.28', '.LANCHOR21', '.LANCHOR5'),
              'n3ds': ('-DCTRPORT_TARGET_N3DS', 'new', -1130, 'logged_.96', '.LANCHOR17', '.LANCHOR5')}
    PT = ['-O2', '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH', '-DCTRPORT_SHOPCENTRE', '-DCTRPORT_SHOPCENTRE_TRACE']
    LAYOUT = ('\t.type\tshopState, %object\n\t.size\tshopState, 4\nshopState:\n\t.space\t4\n'
              '\t.type\tshopTrace, %object\n\t.size\tshopTrace, 1\nshopTrace:\n\t.space\t1\n')

    @classmethod
    def setUpClass(cls):
        here = Path(__file__).resolve().parent
        text = (here / cls.FIXTURE).read_text(encoding='utf-8')
        cls.passes = {tuple(m[1].split()): m[2] for m in re.finditer(r'(?ms)^@@ (\w+ \w+)\n(.*?)(?=^@@ |\Z)', text)}
        assert sorted(cls.passes) == sorted((m, k) for m in cls.MODELS for k in ('ordinary', 'helper', 'helperdefs'))
        for model, (_, _, offset, flag, *_) in cls.MODELS.items():
            old, name = (2031, 'logged_.27') if model == 'o3ds' else (1947, 'logged_.93')
            cls.passes[model, 'ordinary'] = cls.passes[model, 'ordinary'].replace(f'#{old}]', f'#{offset}]')
            for kind in ('helper', 'helperdefs'):
                cls.passes[model, kind] = cls.passes[model, kind].replace(name, flag)
        text = (here / 'fixtures/dlgtop_callees_m0b.s').read_text(encoding='utf-8')
        cls.m0b = {tuple(m[1].split()): m[2] for m in re.finditer(r'(?ms)^@@ (\w+ \w+)\n(.*?)(?=^@@ |\Z)', text)}
        cls.gcc = shutil.which('arm-none-eabi-gcc') or next((p for p in (
            Path(k) / 'bin' / ('arm-none-eabi-gcc.exe' if os.name == 'nt' else 'arm-none-eabi-gcc')
            for k in (os.environ.get('DEVKITARM'), 'C:/devkitPro/devkitARM') if k) if p.is_file()), None)

    def helper(self, model):
        return self.passes[(model, 'helper')] + self.passes[(model, 'helperdefs')]

    def check(self, model, mode, ordinary=None, helper=None):
        return utwindow_compile.check_dlgtop_functions(ordinary or self.passes[(model, 'ordinary')],
                                                       helper or self.helper(model), {'emitQuad'}, mode)

    def canonical(self, text):
        return utwindow_compile.stock_fade_canonical(utwindow_compile.stock_fade_functions(text)['emitQuad'])

    def test_the_mode_is_the_playtest_build_of_one_model(self):
        for model, (define, *_) in self.MODELS.items():
            with self.subTest(model=model):
                pt = [define, *self.PT, *self.CAMERAS]
                self.assertEqual(utwindow_compile.dlgtop_mode(pt), self.MODE + model)
                cameras = [*pt, '-DCTRPORT_TWOCAM'] if not self.CAMERAS else [a for a in pt if a not in self.CAMERAS]
                self.assertEqual(utwindow_compile.dlgtop_mode(cameras),
                                 ('playtest-' if self.CAMERAS else 'playtest-twocam-') + model)
                if self.CAMERAS:  # the release form of the two-camera build
                    self.assertEqual(utwindow_compile.dlgtop_mode([*pt, '-DCTRPORT_M0B_T1']), 'twocam-release-' + model)
                for command in ([a for a in pt if a != '-DCTRPORT_SHOPCENTRE_TRACE'],  # no trace (lab)
                                [a for a in pt if a != '-DCTRPORT_M0B']):
                    self.assertIsNone(utwindow_compile.dlgtop_mode(command), command)
        self.assertIsNone(utwindow_compile.dlgtop_mode(['-DCTRPORT_TARGET_O3DS', '-DCTRPORT_TARGET_N3DS', *self.PT,
                                                        *self.CAMERAS]))

    def test_each_model_passes_in_its_own_mode(self):
        for model, (define, *_) in self.MODELS.items():
            with self.subTest(model=model):
                mode = utwindow_compile.dlgtop_mode([define, *self.PT, *self.CAMERAS])
                self.assertEqual(self.check(model, mode), {('emitQuad', mode)})

    def test_no_other_mode_takes_it(self):
        # no mode (the builds' failure before this pair), the other model's (with and without cameras), the
        # release-form two-camera build's, and the playtest mode of the other camera setting where its pair differs
        for model in self.MODELS:
            other = 'n3ds' if model == 'o3ds' else 'o3ds'
            modes = {'playtest-' + other, 'playtest-twocam-' + other, 'twocam-release-' + model}
            if model == 'o3ds':
                modes.add(('playtest-' if self.CAMERAS else 'playtest-twocam-') + model)
            for mode in [None, *sorted(modes)]:
                with self.subTest(model=model, mode=mode):
                    with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'emitQuad'"):
                        self.check(model, mode)

    def test_the_pair_is_the_m0b_pair_with_the_trace_read_moved(self):
        # Besides the trace read, only the once byte's two signed offsets moved.
        read = 'ldr r2, .LF6+16\nldrb r2, [r2]\n'
        for model, (_, m0b, offset, *_) in self.MODELS.items():
            with self.subTest(model=model):
                before = self.canonical(self.m0b[(m0b, 'ordinary')])
                old = 2031 if model == 'o3ds' else 1947
                self.assertEqual(before.count(f'#{old}]'), 2)
                before = before.replace(f'#{old}]', f'#{offset}]')
                self.assertEqual(before.count(read), 1)
                self.assertEqual(before.replace(read, 'ldr r2, .LF6+16\nldrb r2, [r2, #4]\n'),
                                 self.canonical(self.passes[(model, 'ordinary')]))
                self.assertEqual(self.canonical(self.m0b[(m0b, 'helper')]), self.canonical(self.helper(model)))

    def test_a_changed_body_fails(self):
        # the trace read's offset and width, the once flag's offset, a compare, a callee; on the helper side the byte
        # the trace word names and the offset it reads there
        for model, (_, _, flag, *_) in self.MODELS.items():
            for kind, old, new in (('ordinary', '\tldrb\tr2, [r2, #4]\t', '\tldrb\tr2, [r2, #5]\t'),
                                   ('ordinary', '\tldrb\tr2, [r2, #4]\t', '\tldr\tr2, [r2, #4]\t'),
                                   ('ordinary', '\tldrb\tr2, [r3, #%d]\t' % flag, '\tldrb\tr2, [r3, #%d]\t' % (flag + 1)),
                                   ('ordinary', '\tcmp\tr2, #0\n', '\tcmp\tr2, #1\n'),
                                   ('ordinary', '\tbl\trecordQuad\n', '\tbl\tcastleQuad\n'),
                                   ('helper', '\t.word\tshopTrace\n', '\t.word\tshopState\n'),
                                   ('helper', '\tldrb\tr2, [r2]\t', '\tldrb\tr2, [r2, #4]\t')):
                with self.subTest(model=model, kind=kind, new=new.strip()):
                    text = self.passes[(model, 'ordinary')] if kind == 'ordinary' else self.helper(model)
                    self.assertIn(old, text)
                    with self.assertRaisesRegex(AssertionError, "'dlgtop4 pass mismatch', 'emitQuad'"):
                        self.check(model, self.MODE + model, **{kind: text.replace(old, new, 1)})

    def assemble(self, text):
        if self.gcc is None:
            self.skipTest('devkitARM is required to assemble the binding objects')
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        src, obj = Path(work.name) / 'e.s', Path(work.name) / 'e.o'
        src.write_text('\t.arch\tarmv6k\n\t.fpu\tvfp\n\t.syntax unified\n' + text, encoding='utf-8')
        subprocess.run([self.gcc, '-c', src, '-o', obj], stdin=subprocess.DEVNULL, check=True, timeout=30)
        return obj

    def assembled(self, model, layout=LAYOUT, flag_at=None, body=None, edit=None):
        """The fixture's ordinary body over data of the built shape: the .bss anchor 16368 B into .bss with the once
        flag at its offset, .bss_shopcentre's anchor at shopState with shopTrace at +4, the warning in .rodata.str1.4;
        edit, one (old, new) replacement in the whole text."""
        _, _, offset, flag, anchor, shop = self.MODELS[model]
        asm = (f'\t.bss\n\t.align\t2\n\t.set\t{anchor},. + 16368\n\t.space\t{16368 + (flag_at or offset)}\n'
               f'\t.type\t{flag}, %object\n\t.size\t{flag}, 1\n{flag}:\n\t.space\t1\n'
               f'\t.section\t.bss_shopcentre,"aw",%nobits\n\t.align\t2\n\t.set\t{shop},. + 0\n' + layout +
               '\t.section\t.bss_touchorig,"aw",%nobits\n\t.align\t2\n\t.set\t.LANCHOR3,. + 0\n\t.space\t8\n'
               '\t.section\t.rodata.str1.4,"aMS",%progbits,1\n\t.align\t2\n\t.space\t12\n'
               '.LC448:\n\t.ascii\t"Renderer: drawing a surface onto a surface larger than %d pixels is not supported'
               '\\012\\000"\n\t.section\t.text.emitQuad,"ax",%progbits\n\t.align\t2\n\t.arm\n'
               '\t.type\temitQuad, %function\n' + (body or self.passes[(model, 'ordinary')]))
        if edit:
            self.assertEqual(asm.count(edit[0]), 1, edit[0])
            asm = asm.replace(*edit)
        return self.assemble(asm)

    def bind(self, model, obj, helper=None, mode=None):
        # the helper pass's emitQuad and its definitions as the pass declares them (shopTrace's verbatim)
        helper = self.assemble('\t.section\t.text.emitQuad,"ax",%progbits\n\t.align\t2\n\t.arm\n'
                               '\t.type\temitQuad, %function\n' + (helper or self.helper(model)))
        utwindow_compile.check_dlgtop_mode_bindings(obj, helper, {('emitQuad', mode or self.MODE + model)})

    def test_the_built_shape_binds(self):
        for model in self.MODELS:
            with self.subTest(model=model):
                self.bind(model, self.assembled(model))

    def test_a_changed_binding_fails(self):
        swapped = ('\t.type\tshopTrace, %object\n\t.size\tshopTrace, 1\nshopTrace:\n\t.space\t1\n\t.space\t3\n'
                   '\t.type\tshopState, %object\n\t.size\tshopState, 4\nshopState:\n\t.space\t4\n')
        for model, (_, _, offset, _, anchor, shop) in self.MODELS.items():
            body = self.passes[(model, 'ordinary')]
            # first, emitQuad's instructions unchanged (the pair still matches): the layout and storage, the once
            # flag, pool words; then the trace read's offset and width (another pair too)
            cases = (('dlgtop4 mode binding byte', 'layout', self.LAYOUT, swapped),
                     ('dlgtop4 mode binding byte', 'layout', '\t.space\t4\n', '\t.space\t5\n'),
                     # a sized name from shopState+1 covering shopTrace; shopcentre as PROGBITS, trace 1
                     ('dlgtop4 mode binding byte', 'layout', 'shopTrace:\n\t.space\t1\n',
                      'shopTrace:\n\t.space\t1\n\t.type\tother, %object\n\t.size\tother, 4\n\t.set\tother, shopState + 1\n'),
                     ('dlgtop4 mode binding BSS storage', 'edit', '.bss_shopcentre,"aw",%nobits',
                      '.bss_shopcentre,"aw",%progbits'),
                     ('dlgtop4 mode binding byte', 'flag_at', offset, offset - 1),
                     ('dlgtop4 mode binding byte', 'body', f'\t.word\t{shop}\n', f'\t.word\t{shop}+4\n'),
                     ('dlgtop4 mode binding section', 'body', f'\t.word\t{shop}\n', '\t.word\t.LANCHOR3\n'),
                     ('dlgtop4 mode binding section', 'body', f'\t.word\t{anchor}\n', f'\t.word\t{shop}\n'),
                     ('dlgtop4 mode binding string', 'body', '\t.word\t.LC448\n', '\t.word\t.LC448+4\n'),
                     ('dlgtop4 mode binding accesses', 'body', '\tldrb\tr2, [r2, #4]\t', '\tldrb\tr2, [r2, #5]\t'),
                     ('dlgtop4 mode binding accesses', 'body', '\tldrb\tr2, [r2, #4]\t', '\tldr\tr2, [r2, #4]\t'))
            for reason, kind, old, new in cases:
                with self.subTest(model=model, reason=reason, old=old, new=new):
                    if kind == 'flag_at':
                        change = {kind: new}
                    elif kind == 'edit':
                        change = {kind: (old, new)}
                    else:
                        text = body if kind == 'body' else self.LAYOUT
                        self.assertEqual(text.count(old), 1, old)
                        change = {kind: text.replace(old, new)}
                    with self.assertRaisesRegex(AssertionError, "'" + reason + "'"):
                        self.bind(model, self.assembled(model, **change))
            other = 'playtest-' + ('n3ds' if model == 'o3ds' else 'o3ds')
            with self.subTest(model=model, mode=other):  # the other model's once-flag offset
                with self.assertRaisesRegex(AssertionError, "'dlgtop4 mode binding accesses'"):
                    self.bind(model, self.assembled(model), mode=other)

    def test_a_changed_helper_binding_fails(self):
        trace = '\t.type\tshopTrace, %object\n\t.size\tshopTrace, 1\nshopTrace:\n\t.space\t1\n'
        for model, (_, _, _, flag, *_) in self.MODELS.items():
            helper = self.helper(model)
            cases = (('dlgtop4 mode binding helper byte', '\t.word\tshopTrace\n', '\t.word\tshopState\n'),
                     # shopTrace's declaration gone, or an alias of shopState, the word unchanged
                     ('dlgtop4 mode binding helper undefined', trace, ''),
                     ('dlgtop4 mode binding helper byte', trace, '\t.set\tshopTrace, shopState\n'),
                     ('dlgtop4 mode binding helper byte', 'shopTrace:\n', '\t.size\tcover, 8\ncover:\nshopTrace:\n'),
                     ('dlgtop4 mode binding helper BSS storage', '.bss_shopcentre,"aw",%nobits',
                      '.bss_shopcentre,"aw",%progbits'),
                     # shopTrace in other storage than the ordinary pass reads it from
                     ('dlgtop4 mode binding helper symbol', '.bss_shopcentre,"aw",%nobits', '.bss_other,"aw",%nobits'),
                     ('dlgtop4 mode binding helper BSS storage', '\t.bss\n', '\t.data\n'),
                     ('dlgtop4 mode binding helper byte', f'\t.size\t{flag}, 1\n', ''),
                     ('dlgtop4 mode binding helper flag', self.passes[(model, 'helperdefs')],
                      self.passes[(model, 'helperdefs')] + '\t.text\n\t.type\tother, %function\nother:\n'
                      f'\tldr\tr3, .L9\n\tbx\tlr\n.L9:\n\t.word\t{flag}\n\t.size\tother, .-other\n'),
                     ('dlgtop4 mode binding helper string', 'larger t"', 'wider t"'))
            obj = self.assembled(model)
            for reason, old, new in cases:
                with self.subTest(model=model, reason=reason, old=old, new=new):
                    self.assertEqual(helper.count(old), 1, old)
                    with self.assertRaisesRegex(AssertionError, "'" + reason + "'"):
                        self.bind(model, obj, helper=helper.replace(old, new))


class DlgtopEmitQuadPlaytestTwocam(DlgtopEmitQuadPlaytest):
    """The same checks on the two-camera playtest builds (Old: m0b play twocam lever1 playtest;
    New: m0b play twocam playtest; not release form; fixtures/dlgtop_emitquad_playtest_twocam.s, each model's
    own pass files from an object-only compile): each pair is taken in
    its own model's mode only, and the object check binds the same bytes through each build's own anchors."""
    FIXTURE, MODE, CAMERAS = 'fixtures/dlgtop_emitquad_playtest_twocam.s', 'playtest-twocam-', ['-DCTRPORT_TWOCAM']
    MODELS = {'o3ds': ('-DCTRPORT_TARGET_O3DS', 'old', -1050, 'logged_.28', '.LANCHOR24', '.LANCHOR7'),
              'n3ds': ('-DCTRPORT_TARGET_N3DS', 'new', -1130, 'logged_.96', '.LANCHOR19', '.LANCHOR5')}

    def test_old_trace_refuses_a_different_private_helper_byte(self):
        helper = self.helper('o3ds').replace('logged_.28', 'logged_.27')
        with self.assertRaisesRegex(AssertionError, 'binding helper flag'):
            self.bind('o3ds', self.assembled('o3ds'), helper=helper)


class TwocamTileStores(unittest.TestCase):
    """twocam_frame_stores on CtrDrawpath_twocamTileQuad as the Old camera release compiled it (from
    its utwindow0.s, .loc lines left out): its spills into its own frame and its own stack argument are taken; a store
    anywhere else, or with sp not the body frame's, fails."""
    BODY = '\n'.join((
        'CtrDrawpath_twocamTileQuad:', '.LFB1641:', '\t@ args = 4, pretend = 0, frame = 24',
        '\t@ frame_needed = 0, uses_anonymous_args = 0', '\tpush\t{r4, r5, r6, lr}', '\tldr\tlr, .L26134',
        '\tmov\tr6, r1', '\tmov\tr1, r2', '\tldrb\tr2, [lr, #4]\t@ zero_extendqisi2', '\tsub\tsp, sp, #24',
        '\tcmp\tr2, #0', '\tmov\tr4, r0', '\tldr\tr5, [sp, #40]', '\tbeq\t.L26125', '\tadd\tr2, r0, #28672',
        '\tldr\tr2, [r2, #988]', '\tadd\tip, r0, #20736', '\tadd\tip, ip, #220', '\tcmp\tr2, ip', '\tbeq\t.L26133',
        '.L26125:', '\tmov\tr2, r1', '\tmov\tr0, r4', '\tmov\tr1, r6', '\tstr\tr5, [sp, #40]', '\tadd\tsp, sp, #24',
        '\t@ sp needed', '\tpop\t{r4, r5, r6, lr}', '\tb\temitQuad', '.L26133:', '\tldrb\tr2, [lr, #168]',
        '\tcmp\tr2, #0', '\tbne\t.L26125', '\tadd\tr2, r0, #12288', '\tldrb\tr2, [r2, #588]', '\tcmp\tr2, #0',
        '\tbeq\t.L26125', '\tmov\tr2, r3', '\tvstr.32\ts3, [sp, #20]\t@ int', '\tvstr.32\ts2, [sp, #16]\t@ int',
        '\tvstr.32\ts1, [sp, #12]\t@ int', '\tvstr.32\ts0, [sp, #8]\t@ int', '\tstm\tsp, {r1, r3}',
        '\tbl\tquadOutsideView.part.0', '\tldm\tsp, {r1, r3}', '\tcmp\tr0, #0', '\tvldr.32\ts0, [sp, #8]\t@ int',
        '\tvldr.32\ts1, [sp, #12]\t@ int', '\tvldr.32\ts2, [sp, #16]\t@ int', '\tvldr.32\ts3, [sp, #20]\t@ int',
        '\tbeq\t.L26125', '\tadd\tsp, sp, #24', '\t@ sp needed', '\tpop\t{r4, r5, r6, pc}', '.L26135:', '\t.align\t2',
        '.L26134:', '\t.word\t.LANCHOR7', '.LFE1641:', '\t.size\tCtrDrawpath_twocamTileQuad, .-CtrDrawpath_twocamTileQuad',
        ''))

    def test_compiled_stores(self):
        stores, globals_ = utwindow_compile.twocam_frame_stores(self.BODY)
        self.assertEqual([(low, high, area) for _, low, high, area in stores],
                         [(40, 44, 'argument'), (20, 24, 'local'), (16, 20, 'local'), (12, 16, 'local'),
                          (8, 12, 'local'), (0, 8, 'local')])
        self.assertEqual(globals_, {})

    def test_other_stores_and_sp_moves_fail(self):
        cases = [
            ('stm\tsp, {r1, r3}', 'stm\tr4, {r1, r3}', 'not into its own frame'),     # through the renderer
            ('stm\tsp, {r1, r3}', 'stm\tsp!, {r1, r3}', 'sp written'),
            ('stm\tsp, {r1, r3}', 'stmdb\tsp, {r1, r3}', 'not into its own frame'),   # below the frame
            ('vstr.32\ts3, [sp, #20]', 'vstr.32\ts3, [sp, #24]', 'outside its own frame'),  # the saved registers
            ('vstr.32\ts3, [sp, #20]', 'vstr.64\td1, [sp, #20]', 'outside its own frame'),
            ('str\tr5, [sp, #40]', 'str\tr5, [sp, #44]', 'outside its own frame'),    # past its one stack argument
            ('str\tr5, [sp, #40]', 'str\tr5, [r4, #40]', 'not into its own frame'),
            ('str\tr5, [sp, #40]', 'str\tr5, [sp, #40]!', 'not into its own frame'),
            ('sub\tsp, sp, #24', 'sub\tsp, sp, #16', 'frame smaller than GCC reports'),
            ('sub\tsp, sp, #24', 'sub\tsp, sp, #32', 'outside its own frame'),      # c's slot is then at 48
            ('ldm\tsp, {r1, r3}', 'ldm\tsp!, {r1, r3}', 'sp written'),
            ('ldm\tsp, {r1, r3}', 'pop\t{r1, r3}', 'a pop outside an epilogue'),
            ('mov\tr4, r0', 'mov\tsp, r0', 'sp written'),
            ('sub\tsp, sp, #24', 'strb\tr2, [sp]\n\tsub\tsp, sp, #24', 'outside the body frame'),
            ('add\tsp, sp, #24\n', 'add\tsp, sp, #24\n\tstr\tr5, [sp, #16]\n', 'outside the body frame'),
            ('push\t{r4, r5, r6, lr}', 'mov\tr2, r2\n\tpush\t{r4, r5, r6, lr}', 'does not open with its push'),
        ]
        for old, new, reason in cases:
            with self.subTest(new=new):
                self.assertIn(old, self.BODY)
                with self.assertRaises(AssertionError) as caught:
                    utwindow_compile.twocam_frame_stores(self.BODY.replace(old, new, 1))
                self.assertIn(reason, caught.exception.args[0][0])


class TwocamUtkWrappers(unittest.TestCase):
    """twocam_frame_stores on the three utkEmit wrappers as the Old camera release compiles them
    (ctr_drawpath_twocam.inc; .loc lines left out), their two flags read through the .bss_twocam anchor block."""
    ANCHOR = '\n'.join((
        '\t.section\t.bss_twocam,"aw",%nobits @,"aw"', '\t.align\t2', '\t.set\t.LANCHOR12,. + 0',
        '\t.type\tctrTcSetIn, %object', '\t.size\tctrTcSetIn, 1', 'ctrTcSetIn:', '\t.space\t1', '\t.space\t3',
        '\t.type\tssuView, %object', '\t.size\tssuView, 120', 'ssuView:', '\t.space\t120',
        '\t.type\tssuKeysInit, %object', '\t.size\tssuKeysInit, 1', 'ssuKeysInit:', '\t.space\t1',
        '\t.type\tctrTileInside, %object', '\t.size\tctrTileInside, 1', 'ctrTileInside:', '\t.space\t1',
        '\t.type\tdpUtkInView, %object', '\t.size\tdpUtkInView, 1', 'dpUtkInView:', '\t.space\t1', '\t.space\t1',
        '\t.type\tssuKeys, %object', '\t.size\tssuKeys, 23808', 'ssuKeys:', '\t.space\t23808', '\t.text', ''))
    EMIT = '\n'.join((
        'CtrDrawpath_twocamUtkEmit:', '.LFB1642:', '\t@ args = 0, pretend = 0, frame = 0',
        '\t@ frame_needed = 0, uses_anonymous_args = 0', '\t@ link register save eliminated.', '\tmov\tip, #0',
        '\tldr\tr3, .L26137', '\tstrb\tip, [r3, #126]', '\tb\tutkEmit', '.L26138:', '\t.align\t2', '.L26137:',
        '\t.word\t.LANCHOR12', '.LFE1642:', '\t.size\tCtrDrawpath_twocamUtkEmit, .-CtrDrawpath_twocamUtkEmit', ''))
    OFF = '\n'.join((
        'CtrDrawpath_twocamUtkOff:', '.LFB1643:', '\t@ args = 0, pretend = 0, frame = 8',
        '\t@ frame_needed = 0, uses_anonymous_args = 0', '\tpush\t{r4, r5, lr}', '\tvpush.64\t{d8}', '\tsub\tsp, sp, #12',
        '\tmov\tr4, r0', '\tmov\tr5, r1', '\tvmov.f32\ts16, s0', '\tvmov.f32\ts17, s1', '\tbl\tutflOffView',
        '\tsubs\tr3, r0, #0', '\tbne\t.L26142', '\tldr\tr2, .L26145', '\tldr\tr2, [r2]', '\ttst\tr2, #2', '\tbeq\t.L26144',
        '.L26142:', '\tmov\tr2, #0', '.L26141:', '\tmov\tr0, r3', '\tldr\tr1, .L26145+4', '\tstrb\tr2, [r1, #126]',
        '\tadd\tsp, sp, #12', '\t@ sp needed', '\tvldm\tsp!, {d8}', '\tpop\t{r4, r5, pc}', '.L26144:',
        '\tvmov.f32\ts1, s17', '\tvmov.f32\ts0, s16', '\tmov\tr1, r5', '\tmov\tr0, r4', '\tstr\tr3, [sp, #4]',
        '\tbl\tutflInView', '\tldr\tr3, [sp, #4]', '\tmov\tr2, r0', '\tb\t.L26141', '.L26146:', '\t.align\t2', '.L26145:',
        '\t.word\tTwoCam_h11Off', '\t.word\t.LANCHOR12', '.LFE1643:',
        '\t.size\tCtrDrawpath_twocamUtkOff, .-CtrDrawpath_twocamUtkOff', ''))
    PART = '\n'.join((
        'CtrDrawpath_twocamUtkPart:', '.LFB1644:', '\t@ args = 4, pretend = 0, frame = 0',
        '\t@ frame_needed = 0, uses_anonymous_args = 0', '\tpush\t{r4, lr}', '\tsub\tsp, sp, #8', '\tldr\tip, [sp, #16]',
        '\tldr\tr4, .L26149', '\tstr\tip, [sp]', '\tldrb\tip, [r4, #126]\t@ zero_extendqisi2', '\tstrb\tip, [r4, #125]',
        '\tbl\tpartEmit', '\tmov\tr3, #0', '\tstrb\tr3, [r4, #125]', '\tadd\tsp, sp, #8', '\t@ sp needed',
        '\tpop\t{r4, pc}', '.L26150:', '\t.align\t2', '.L26149:', '\t.word\t.LANCHOR12', '.LFE1644:',
        '\t.size\tCtrDrawpath_twocamUtkPart, .-CtrDrawpath_twocamUtkPart', ''))

    def check(self, body, flags):
        return utwindow_compile.twocam_frame_stores(body, self.ANCHOR + body, flags)

    def test_compiled_stores(self):
        self.assertEqual(self.check(self.EMIT, {'dpUtkInView': 1}), ([], {'dpUtkInView': 1}))
        self.assertEqual(self.check(self.OFF, {'dpUtkInView': 1}),
                         ([('str\tr3, [sp, #4]', 4, 8, 'local')], {'dpUtkInView': 1}))
        self.assertEqual(self.check(self.PART, {'ctrTileInside': 2}),
                         ([('str\tip, [sp]', 0, 4, 'local')], {'ctrTileInside': 2}))
        self.assertEqual(utwindow_compile.anchor_objects(self.ANCHOR, '.LANCHOR12')[125], ('ctrTileInside', 1))

    def test_other_stores_fail(self):
        cases = [
            (self.EMIT, {'dpUtkInView': 1}, 'strb\tip, [r3, #126]', 'strb\tip, [r3, #125]', 'a global store'),
            (self.EMIT, {'dpUtkInView': 1}, 'strb\tip, [r3, #126]', 'str\tip, [r3, #124]', 'not into its own frame'),
            (self.EMIT, None, 'strb\tip, [r3, #126]', 'strb\tip, [r3, #126]', 'not into its own frame'),
            (self.EMIT, {'dpUtkInView': 1}, 'mov\tip, #0', 'str\tip, [sp]', 'outside its own frame'),
            (self.PART, {'ctrTileInside': 2}, 'strb\tip, [r4, #125]', 'strb\tip, [r4, #124]', 'a global store'),
            (self.PART, {'ctrTileInside': 2}, 'mov\tr3, #0\n\tstrb\tr3, [r4, #125]', 'mov\tr3, #0',
             'global stores'),
            (self.PART, {'ctrTileInside': 2}, 'ldr\tr4, .L26149', 'ldr\tr3, .L26149\n\tmov\tr4, r3', 'not into'),
            (self.PART, {'ctrTileInside': 2}, 'str\tip, [sp]', 'str\tip, [sp, #8]', 'outside its own frame'),
            (self.OFF, {'dpUtkInView': 1}, 'ldr\tr1, .L26145+4\n', 'ldr\tr1, .L26145\n', 'a global store'),
            (self.OFF, {'dpUtkInView': 1}, '.L26141:\n\tmov\tr0, r3\n\tldr\tr1, .L26145+4\n',
             'ldr\tr1, .L26145+4\n.L26141:\n\tmov\tr0, r3\n', 'not into its own frame'),
            (self.OFF, {'dpUtkInView': 1}, 'vldm\tsp!, {d8}', 'vldm\tsp!, {d9}', 'sp written'),
            (self.OFF, {'dpUtkInView': 1}, 'str\tr3, [sp, #4]', 'str\tr3, [sp, #12]', 'outside its own frame'),
            # A write to the loaded register ends what it holds: bit operations beginning with b, a load-multiple's
            # list, a long multiply, a load pair, a load's post-index base.
            (self.PART, {'ctrTileInside': 2}, 'ldr\tr4, .L26149', 'ldr\tr4, .L26149\n\tbic\tr4, r4, #1', 'not into'),
            (self.PART, {'ctrTileInside': 2}, 'ldr\tr4, .L26149', 'ldr\tr4, .L26149\n\tbfi\tr4, ip, #0, #8', 'not into'),
            (self.PART, {'ctrTileInside': 2}, 'ldr\tr4, .L26149', 'ldr\tr4, .L26149\n\tldm\tsp, {r4, ip}', 'not into'),
            (self.PART, {'ctrTileInside': 2}, 'ldrb\tip, [r4, #126]', 'ldrb\tip, [r4], #126', 'not into'),
            (self.EMIT, {'dpUtkInView': 1}, 'ldr\tr3, .L26137', 'ldr\tr3, .L26137\n\tumull\tr2, r3, r0, r1', 'not into'),
            (self.OFF, {'dpUtkInView': 1}, 'ldr\tr1, .L26145+4\n', 'ldr\tr1, .L26145+4\n\tldrd\tr0, r1, [sp]\n',
             'not into'),
            (self.PART, {'ctrTileInside': 2}, 'bl\tpartEmit', 'mov\tr4, r0\n\tbl\tpartEmit', 'not into'),
        ]
        for body, flags, old, new, reason in cases:
            with self.subTest(new=new):
                self.assertIn(old, body)
                with self.assertRaises(AssertionError) as caught:
                    self.check(body.replace(old, new, 1), flags)
                self.assertIn(reason, caught.exception.args[0][0])


class TwocamFrameJoins(unittest.TestCase):
    """twocam_frame_stores follows the code's paths, not its listing order: every path into
    an instruction arrives with one frame, stores fall only where every path has the body frame, returns and tail calls
    leave nothing pushed, and control flow it does not model fails closed. Static text only: TwocamTileStores' and
    TwocamUtkWrappers' compiled helpers, edited."""
    TILE, OFF, PART, EMIT = (TwocamTileStores.BODY, TwocamUtkWrappers.OFF, TwocamUtkWrappers.PART,
                             TwocamUtkWrappers.EMIT)
    FLAGS = {TwocamUtkWrappers.OFF: {'dpUtkInView': 1}, TwocamUtkWrappers.PART: {'ctrTileInside': 2},
             TwocamUtkWrappers.EMIT: {'dpUtkInView': 1}, TwocamTileStores.BODY: None}
    TILE_STORES = [('str\tr5, [sp, #40]', 40, 44, 'argument'), ('vstr.32\ts3, [sp, #20]', 20, 24, 'local'),
                   ('vstr.32\ts2, [sp, #16]', 16, 20, 'local'), ('vstr.32\ts1, [sp, #12]', 12, 16, 'local'),
                   ('vstr.32\ts0, [sp, #8]', 8, 12, 'local'), ('stm\tsp, {r1, r3}', 0, 8, 'local')]

    def check(self, body, old, new):
        self.assertIn(old, body)
        changed = body.replace(old, new, 1)
        return utwindow_compile.twocam_frame_stores(changed, TwocamUtkWrappers.ANCHOR + changed, self.FLAGS[body])

    def test_paths_that_agree_are_taken(self):
        part = ([('str\tip, [sp]', 0, 4, 'local')], {'ctrTileInside': 2})
        cases = [
            # A conditional branch and its fall-through join inside the body frame.
            (self.PART, 'sub\tsp, sp, #8\n', 'sub\tsp, sp, #8\n\tcmp\tr0, #0\n\tbne\t.L26147\n\tmov\tr0, r0\n.L26147:\n',
             part),
            # Two releases of the frame join at the pop.
            (self.PART, 'add\tsp, sp, #8\n\t@ sp needed\n\tpop\t{r4, pc}',
             'cmp\tr0, #0\n\tbeq\t.L26148\n\tadd\tsp, sp, #8\n\tb\t.L26151\n.L26148:\n\tadd\tsp, sp, #8\n.L26151:\n'
             '\tpop\t{r4, pc}', part),
            # A frameless conditional tail call goes on at its fall-through.
            (self.EMIT, 'b\tutkEmit', 'cmp\tr0, #0\n\tbne\tutkEmit\n\tb\tutkEmit', ([], {'dpUtkInView': 1})),
            # A call while lr's save is in force, the body frame released but the push not yet popped.
            (self.PART, 'add\tsp, sp, #8\n', 'add\tsp, sp, #8\n\tbl\tpartEmit\n', part),
            # After the pop lr is the caller's: a conditional tail call, then the tail call.
            (self.TILE, 'pop\t{r4, r5, r6, lr}\n\tb\temitQuad', 'pop\t{r4, r5, r6, lr}\n\tcmp\tr0, #0\n'
             '\tbne\tquadOutsideView\n\tb\temitQuad', (self.TILE_STORES, {})),
        ]
        for body, old, new, want in cases:
            with self.subTest(new=new):
                self.assertEqual(self.check(body, old, new), want)

    def test_paths_that_disagree_or_unmodelled_flow_fail(self):
        cases = [
            # MED1: a branch around the frame's sub; the store then writes the saved r4 on that path.
            (self.PART, 'sub\tsp, sp, #8\n', 'cmp\tr0, #0\n\tbne\t.L26147\n\tsub\tsp, sp, #8\n.L26147:\n',
             'paths join with different frames'),
            # One path skips the frame's release, and they join at the pop.
            (self.PART, 'add\tsp, sp, #8\n', 'cmp\tr0, #0\n\tbeq\t.L26148\n\tadd\tsp, sp, #8\n.L26148:\n',
             'paths join with different frames'),
            # Back into the body after the release.
            (self.TILE, 'add\tsp, sp, #24\n', 'add\tsp, sp, #24\n\tbne\t.L26133\n', 'paths join with different frames'),
            # A store on a released path only, then the paths would join: the store is outside the body frame.
            (self.OFF, 'tst\tr2, #2\n\tbeq\t.L26144\n', 'tst\tr2, #2\n\tbeq\t.L26144\n\tadd\tsp, sp, #12\n'
             '\tstr\tr3, [sp, #4]\n', 'outside the body frame'),
            (self.PART, 'bl\tpartEmit', 'b\tpartEmit', 'a return with the frame in force'),
            (self.PART, 'bl\tpartEmit', 'bx\tlr', 'a return with the frame in force'),
            (self.PART, 'pop\t{r4, pc}', 'pop\t{r4, r5, pc}', 'a pop not of the push'),
            (self.PART, 'pop\t{r4, pc}', 'pop\t{r4}\n\tbx\tlr', 'a pop not of the push'),
            (self.TILE, 'add\tsp, sp, #24\n', 'add\tsp, sp, #24\n\tadd\tsp, sp, #24\n', 'frame released twice'),
            (self.OFF, 'vldm\tsp!, {d8}\n', '', 'a pop outside an epilogue'),
            (self.EMIT, 'b\tutkEmit', 'bl\tutkEmit\n\tbx\tlr', 'a call without lr saved'),
            (self.EMIT, 'mov\tip, #0', 'mov\tlr, #0\n\tmov\tip, #0', 'lr written without its save'),
            # The push saved lr, but the pop gave it back: a call or a write to lr then loses the return address.
            (self.TILE, 'pop\t{r4, r5, r6, lr}\n\tb\temitQuad', 'pop\t{r4, r5, r6, lr}\n\tbl\tquadOutsideView.part.0\n'
             '\tb\temitQuad', 'a call without lr saved'),
            (self.TILE, 'pop\t{r4, r5, r6, lr}\n\tb\temitQuad', 'pop\t{r4, r5, r6, lr}\n\tbl\tquadOutsideView.part.0\n'
             '\tbx\tlr', 'a call without lr saved'),
            (self.TILE, 'pop\t{r4, r5, r6, lr}\n\tb\temitQuad', 'pop\t{r4, r5, r6, lr}\n\tldr\tlr, .L26134\n'
             '\tb\temitQuad', 'lr written without its save'),
            (self.EMIT, 'b\tutkEmit', 'bxne\tlr\n\tb\tutkEmit', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'bx\tr3', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'blx\tr3\n\tldr\tpc, [r4]', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'addls\tpc, pc, r0, lsl #2\n\tbl\tpartEmit', 'unsupported control flow'),
            (self.PART, 'add\tsp, sp, #8\n', 'add\tsp, sp, #8\n\tpopne\t{r4, pc}\n', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'bl\t.L26150', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'bne\t.LVL9\n.LVL9:\n\tbl\tpartEmit', 'unsupported control flow'),
            (self.PART, 'bl\tpartEmit', 'bne\t.LFB1644\n\tbl\tpartEmit', 'unsupported control flow'),
            (self.PART, 'pop\t{r4, pc}\n', 'pop\t{r4, pc}\n\tmov\tr0, r0\n', 'an instruction no path reaches'),
            (self.PART, '\t@ sp needed\n\tpop\t{r4, pc}\n', '\t@ sp needed\n\tpop\t{r4}\n', 'a pop not of the push'),
            (self.PART, '\t@ sp needed\n\tpop\t{r4, pc}\n', '\t@ sp needed\n', 'ends without a return'),
        ]
        for body, old, new, reason in cases:
            with self.subTest(new=new):
                with self.assertRaises(AssertionError) as caught:
                    self.check(body, old, new)
                self.assertIn(reason, caught.exception.args[0][0])


class LinearScans(unittest.TestCase):
    """linkspeed: the linear scans give the same results as the plain regex/line loops they replaced."""
    ASM = ('\t.section\t.rodata\nmessage.42:\n\t.ascii "x"\n\t.size message.42, 2\n'
           '\t.text\nouter:\n\tbl\tinner\nnested:\n\tnop\n\t.size nested, .-nested\n\t.size outer, .-outer\n'
           'late:\n\t.size early, .-early\n\tnop\n\t.size late, .-late\n'
           'early:\n\tnop\n\n  \n\t.size early, .-early\n\t.pushsection .text_smoothold,"ax"\nwrap:\n\t.loc 1 2\n'
           '\tbx lr\n\t.size wrap, .-wrap\n\t.popsection\n\t.data @ x\nlast:\n\t.word 1\n')

    def test_asm_functions_matches_the_plain_finditer(self):
        plain = {m[1]: (m.span(), m[0]) for m in re.finditer(
            r'(?ms)^([A-Za-z_][\w.]*):\r?\n(.*?)^\s*\.size\s+\1,\s*\.-\1\s*$', self.ASM)}
        mine = {k: (m.span(), m[0]) for k, m in utwindow_compile.asm_functions(self.ASM).items()}
        self.assertEqual(mine, plain)
        self.assertEqual(sorted(mine), ['early', 'late', 'outer', 'wrap'])

    def test_label_sections_and_late_sections_follow_the_same_directives(self):
        self.assertEqual(utwindow_compile.label_sections(self.ASM),
                         {'message.42': ['.rodata'], 'outer': ['.text'], 'nested': ['.text'], 'late': ['.text'],
                          'early': ['.text'], 'wrap': ['.text_smoothold'], 'last': ['.data']})
        extra, kinds = utwindow_compile.vine_extract.late_sections(self.ASM, 'smoothold')
        self.assertEqual(kinds, ['.text_smoothold'])
        self.assertIn('wrap:\n\tbx lr\n\t.size wrap, .-wrap\n\t.popsection', extra)
        self.assertNotIn('.loc', extra)


if __name__ == '__main__':
    unittest.main()
