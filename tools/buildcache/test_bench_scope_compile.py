"""Check the branch contract of the retained benchmark compiler adapter."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bench_scope_compile as adapter


HELPER = """
    .section .text_varscopebench,"ax",%progbits
scope_helper:
    bl parseOp
    bl strdup(PLT)
    beq .L2
    bx r3
.L2:
    bx lr
"""
ORIGINAL = "parseOp:\n\tbx lr\n"


class BranchTargets(unittest.TestCase):
    def test_retained_local_appended_label_and_external_call(self):
        extracted = adapter.append_sections(HELPER, ORIGINAL)
        self.assertIn("beq .LBenchScope_2", extracted)
        self.assertIn("bl strdup(PLT)", extracted)

    def test_reject_dropped_static_callee(self):
        for opcode, operand in (("bl", "readStatic"), ("bne", "readStatic"),
                                ("cbnz", "r0, readStatic")):
            with self.subTest(opcode=opcode):
                source = HELPER.replace("bl parseOp", f"{opcode} {operand}") + """
    .section .text.readStatic,"ax",%progbits
    .type readStatic, %function
readStatic:
    bx lr
"""
                with self.assertRaisesRegex(ValueError, "missing branch targets.*readStatic"):
                    adapter.append_sections(source, ORIGINAL)

    def test_reject_unknown_external_and_colliding_local_label(self):
        with self.assertRaisesRegex(ValueError, "missing branch targets.*unknown"):
            adapter.append_sections(HELPER.replace("strdup", "unknown"), ORIGINAL)
        with self.assertRaisesRegex(ValueError, "missing branch targets.*[.]L2"):
            adapter.append_sections(HELPER.replace(".L2:", ".L3:"), ORIGINAL + ".L2:\n")

    def test_static_definition_takes_precedence_over_the_external_contract(self):
        source = HELPER + '\n    .section .text.strdup,"ax",%progbits\nstrdup:\n    bx lr\n'
        with self.assertRaisesRegex(ValueError, "missing branch targets.*strdup"):
            adapter.append_sections(source, ORIGINAL)

    def test_size_compiler_static_array_helper_is_carried(self):
        source = HELPER.replace("bl parseOp", "bl GMLArray_getOnArrayRef") + """
    .section .text.GMLArray_getOnArrayRef,"ax",%progbits
    .type GMLArray_getOnArrayRef, %function
GMLArray_getOnArrayRef:
    bx lr
"""
        extracted = adapter.append_sections(source, ORIGINAL)
        self.assertIn("benchScopeArrayRead:", extracted)
        self.assertIn("bl benchScopeArrayRead", extracted)
        self.assertIn(".type benchScopeArrayRead, %function", extracted)
        self.assertNotIn("GMLArray_getOnArrayRef", extracted)
        with self.assertRaisesRegex(ValueError, "missing branch targets.*GMLArray_getOnArrayRef"):
            adapter.append_sections(source.split(".section .text.GMLArray_getOnArrayRef")[0], ORIGINAL)
        with self.assertRaisesRegex(ValueError, "symbol already defined: benchScopeArrayRead"):
            adapter.append_sections(source, ORIGINAL + "benchScopeArrayRead:\n")


class IntermediatePaths(unittest.TestCase):
    def test_short_object_keeps_intermediates_beside_it(self):
        output = Path("build/CMakeFiles/x.dir/bench_script.c.o")
        self.assertEqual(adapter.intermediates(output), output)

    def test_long_object_moves_every_intermediate_under_the_limit(self):
        output = Path("E:/" + "d" * 200 + "/CMakeFiles/undertale-3ds.dir/source/ctr_benchmark.c.o")
        moved = adapter.intermediates(output)
        self.assertEqual(moved.name, output.name)
        for suffix in (".scope-original.s", ".scope-helpers.s", ".scope-final.s"):
            self.assertLess(len(str(moved.with_suffix(suffix).resolve())), adapter.LONG_PATH)
        other = adapter.intermediates(Path(str(output).replace("ddd", "dde", 1)))
        self.assertNotEqual(moved.parent, other.parent)


if __name__ == "__main__":
    unittest.main()
