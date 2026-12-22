"""Exercise scoped define refusals through the build checker's command line."""

import ast
from pathlib import Path
import shutil
import subprocess
import sys

import pytest


CHECKER = Path(__file__).with_name("check_scoped_defines.py")
PLATFORM = CHECKER.parents[2] / "platform/3ds"


@pytest.fixture
def guard_tree(tmp_path):
    platform = tmp_path / "platform"
    source = platform / "source"
    source.mkdir(parents=True)
    for relative in ("data_versions.inc", "source/ctr_wrap_chain.h",
                     "source/ctr_data_version.c", "source/ctr_data_version_cold.inc"):
        shutil.copyfile(PLATFORM / relative, platform / relative)
    readers = source / "lcd.c"
    readers.write_text("void lcd(void) { GSPLCD_PowerOnBacklight(1); GSPLCD_PowerOffBacklight(1); gfxExit(); }\n",
                       encoding="utf-8")
    engine = tmp_path / "engine"
    engine.mkdir()
    build = tmp_path / "build"
    build.mkdir()

    def run(*, extra_gfx=(), aot=None):
        args = [sys.executable, "-X", "utf8", "-I", str(CHECKER),
                "--platform", str(platform), "--engine", str(engine), "--build", str(build),
                "--gog", str(source / "ctr_data_version.c"), "--lcd-on", str(readers),
                "--lcd-off", str(readers), "--gfx-exit", str(readers), *map(str, extra_gfx)]
        if aot is not None:
            args.extend(("--aot", str(aot)))
        return subprocess.run(args, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=15)

    return source, run


def test_clean_tree_passes(guard_tree):
    _, run = guard_tree
    result = run()
    assert result.returncode == 0, result.stderr
    assert "Scoped define check PASS" in result.stdout


@pytest.mark.parametrize("declaration", [
    "static inline void quit(void) { gfxExit(); }",
    "#define QUIT() gfxExit()",
])
def test_header_reader_refused(guard_tree, declaration):
    source, run = guard_tree
    header = source / "quit.h"
    header.write_text(declaration + "\n", encoding="utf-8")
    result = run()
    assert result.returncode == 1
    assert "quit.h:1: gfxExit is outside its source scope" in result.stderr
    assert "CTRPORT_GFX_EXIT_SOURCES accepts only translation units" in result.stderr


def test_listed_header_still_refused(guard_tree):
    source, run = guard_tree
    header = source / "quit.h"
    header.write_text("#define QUIT() gfxExit()\n", encoding="utf-8")
    (source / "caller.c").write_text('#include "quit.h"\nvoid quit(void) { QUIT(); }\n', encoding="utf-8")
    result = run(extra_gfx=(header,))
    assert result.returncode == 1
    assert "quit.h: CTRPORT_GFX_EXIT_SOURCES accepts only .c/.S translation units" in result.stderr


def test_unlisted_source_refused(guard_tree):
    source, run = guard_tree
    (source / "new.c").write_text("void f(void) { GSPLCD_PowerOnBacklight(1); }\n", encoding="utf-8")
    result = run()
    assert result.returncode == 1
    assert "new.c:1: GSPLCD_PowerOnBacklight is outside its source scope" in result.stderr
    assert "review CTRPORT_LCD_ON_SOURCES in platform/3ds/CMakeLists.txt" in result.stderr


def test_asm_comment_apostrophes_do_not_hide_reader(guard_tree):
    source, run = guard_tree
    (source / "quit.S").write_text("@ don't hide the next line\nb gfxExit\n@ it's a reader\n", encoding="utf-8")
    result = run()
    assert result.returncode == 1
    assert "quit.S:2: gfxExit is outside its source scope" in result.stderr


def test_token_paste_limit_is_documented(guard_tree):
    source, run = guard_tree
    (source / "quit.c").write_text("#define QUIT gfx##Exit\nvoid f(void) { QUIT(); }\n", encoding="utf-8")
    result = run()
    assert result.returncode == 0, result.stderr
    assert "gfx##Exit" in ast.get_docstring(ast.parse(CHECKER.read_text(encoding="utf-8")))


def test_labhost_is_outside_platform_scope(guard_tree):
    source, run = guard_tree
    labhost = source.parent / "labhost"
    labhost.mkdir()
    (labhost / "labhost.c").write_text("void finish(void) {}\n", encoding="utf-8")
    (labhost / "probe.c").write_text("void probe(void) { gfxExit(); }\n", encoding="utf-8")
    result = run()
    assert result.returncode == 0, result.stderr
    assert "Scoped define check PASS" in result.stdout


def test_missing_listed_file_refused(guard_tree):
    source, run = guard_tree
    result = run(extra_gfx=(source / "missing.c",))
    assert result.returncode == 1
    assert "Scoped define input missing:" in result.stderr
    assert "missing.c" in result.stderr


def test_unlisted_generated_source_refused(guard_tree, tmp_path):
    _, run = guard_tree
    aot = tmp_path / "aot"
    aot.mkdir()
    (aot / "aot_gen_0.c").write_text("#if defined(CTRPORT_GOG_COMPAT)\n#endif\n", encoding="utf-8")
    result = run(aot=aot)
    assert result.returncode == 1
    assert "aot_gen_0.c:1: CTRPORT_GOG_COMPAT is outside its source scope" in result.stderr
    assert "review CTRPORT_GOG_DEFINE_SOURCES" in result.stderr
