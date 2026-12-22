"""Check literal readers of the 3DS build's scoped definitions.

This scan does not expand macros. A token paste such as gfx##Exit is
therefore invisible to the guard.
"""

import argparse
import os
from pathlib import Path
import re
import sys


SOURCE_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inc", ".inl", ".s"}
SPLICE = re.compile(rb"\\\r?\n")
COMMENTS_AND_LITERALS = re.compile(rb"""//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'""", re.S)
ASM_COMMENTS_AND_LITERALS = re.compile(rb"@[^\n]*|" + COMMENTS_AND_LITERALS.pattern, re.S)
NAMES = {
    "gog": (b"CTRPORT_GOG_COMPAT", b"CTR_LAUNCHARGS_AFTER_ARGCRASH",
            b"CTR_DATAVERSION_AFTER_NATIVEMAC", b"DATA_VERSIONS_REVISION"),
    "lcd_on": (b"GSPLCD_PowerOnBacklight",),
    "lcd_off": (b"GSPLCD_PowerOffBacklight",),
    "gfx_exit": (b"gfxExit",),
}
CMAKE_LISTS = {
    "gog": "CTRPORT_GOG_DEFINE_SOURCES",
    "lcd_on": "CTRPORT_LCD_ON_SOURCES",
    "lcd_off": "CTRPORT_LCD_OFF_SOURCES",
    "gfx_exit": "CTRPORT_GFX_EXIT_SOURCES",
}
TOKEN = re.compile(rb"\b(?:" + b"|".join(name for names in NAMES.values() for name in names) + rb")\b")

# These blocks emit preprocessor aliases only. A new reference, including in
# either shared header, must be considered for the scope instead of inheriting
# a whole-header exemption. Check consumers of the aliases as well.
GOG_EXPORTS = {
    "source/ctr_wrap_chain.h": (
        rb"""#ifdef CTRPORT_LABGUARD_ARGS
#define CTR_LAUNCHARGS_AFTER_ARGCRASH CtrLaunchArgs_chainLabguard
#elif defined\(CTRPORT_GOG_COMPAT\)
#define CTR_LAUNCHARGS_AFTER_ARGCRASH CtrLaunchArgs_chainGogut
#else
#define CTR_LAUNCHARGS_AFTER_ARGCRASH __real_CtrLaunchArgs_parse
#endif""",
        rb"""#ifdef CTRPORT_GOG_COMPAT
#define CTR_DATAVERSION_AFTER_NATIVEMAC CTR_DATAVERSION_GOGUT
#else
#define CTR_DATAVERSION_AFTER_NATIVEMAC CTR_DATAVERSION_ROOMPLAN
#endif""",
    ),
    "data_versions.inc": (
        rb"""#if \(defined\(DATA_VERSIONS_BASE_ONLY\) \|\| defined\(DATA_VERSIONS_LATE_ONLY\)\) && !defined\(CTRPORT_GOG_COMPAT\)
#undef DATA_VERSIONS_REVISION
#define DATA_VERSIONS_REVISION [0-9]+
#endif""",
        rb"#undef DATA_VERSIONS_REVISION\n#define DATA_VERSIONS_REVISION [0-9]+",
    ),
}


def blank(match):
    return b"\n".join(b" " * len(line) for line in match[0].split(b"\n"))


def source_files(root, *, skip=()):
    if not root.is_dir():
        raise ValueError(f"Scoped define input directory does not exist: {root}")

    def walk_error(error):
        raise error

    for directory, subdirs, files in os.walk(root, onerror=walk_error):
        subdirs[:] = sorted(set(subdirs) - set(skip))
        for name in sorted(files):
            if Path(name).suffix.lower() in SOURCE_SUFFIXES:
                yield Path(directory) / name


def check(args):
    platform = args.platform.resolve()
    scopes = {key: {path.resolve() for path in getattr(args, key)} for key in NAMES}
    for key, scope in scopes.items():
        for path in sorted(scope):
            if path.suffix not in {".c", ".S"}:
                raise ValueError(f"{path}: {CMAKE_LISTS[key]} accepts only .c/.S translation units. "
                                 "A header reader needs an explicit owner rule")
    exports = {platform / relative: patterns for relative, patterns in GOG_EXPORTS.items()}
    # This include belongs to ctr_data_version.c.
    cold = platform / "source/ctr_data_version_cold.inc"
    cold_owner = platform / "source/ctr_data_version.c"
    cold_name = cold.name.encode()
    extra = {"gog": {cold}}
    if cold_owner not in scopes["gog"]:
        raise ValueError("The GOG scope must cover ctr_data_version_cold.inc's translation unit")

    # labhost is a separate CMake project with its own definitions.
    paths = set(source_files(platform, skip=("labhost",))) | set(source_files(args.engine.resolve()))
    generated = set(source_files(args.build.resolve(), skip=("CMakeFiles", "romfs")))
    if args.aot:
        aot = set(source_files(args.aot.resolve()))
        if not aot:
            raise ValueError(f"No source files in the configured AOT directory: {args.aot}")
        generated.update(aot)
    paths.update(generated)
    missing = (set(exports) | set().union(*scopes.values(), *extra.values())) - paths
    if missing:
        raise ValueError("Scoped define input missing: " + ", ".join(map(str, sorted(missing))))

    kinds = {name: key for key, names in NAMES.items() for name in names}
    seen = {key: set() for key in NAMES}
    failures = []
    cold_includers = set()
    for path in sorted(paths):
        source = SPLICE.sub(b"", path.read_bytes())
        if path not in exports and cold_name not in source and not TOKEN.search(source):
            continue

        def inspect_literal(match):
            if match[0].startswith(b'"') and cold_name in match[0]:
                cold_includers.add(path)
            return blank(match)

        # Search also before stripping quoted include paths, and after for
        # angle-bracket includes. The private .inc inherits its owner's flags.
        lexer = ASM_COMMENTS_AND_LITERALS if path.suffix.lower() == ".s" else COMMENTS_AND_LITERALS
        source = lexer.sub(inspect_literal, source).replace(b"\r\n", b"\n")
        if cold_name in source:
            cold_includers.add(path)
        for pattern in exports.get(path, ()):
            source, count = re.subn(rb"^" + pattern + rb"[ \t]*$", blank, source, flags=re.M)
            if count != 1:
                failures.append(f"{path}: expected one GOG export block, found {count}")
        for match in TOKEN.finditer(source):
            name = match[0]
            key = kinds[name]
            seen[key].add(path)
            if path not in scopes[key] and path not in extra.get(key, ()):
                line = 1 + source.count(b"\n", 0, match.start())
                if path.suffix in {".c", ".S"}:
                    hint = f"review {CMAKE_LISTS[key]} in platform/3ds/CMakeLists.txt"
                else:
                    hint = f"{CMAKE_LISTS[key]} accepts only translation units. Review the header's owners"
                failures.append(f"{path}:{line}: {name.decode()} is outside its source scope ({hint})")

    if cold_includers != {cold_owner}:
        includers = ", ".join(map(str, sorted(cold_includers))) or "none"
        failures.append(f"{cold}: expected only {cold_owner} to include it, found {includers}")
    for key, scope in scopes.items():
        for path in sorted((scope | extra.get(key, set())) - seen[key]):
            failures.append(f"{path}: listed in the {CMAKE_LISTS[key]} scope but has no reader")
    if failures:
        print("\n".join(failures), file=sys.stderr)
        return 1
    print(f"Scoped define check PASS ({len(paths)} source files, {len(generated)} generated)")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("platform", "engine", "build"):
        parser.add_argument(f"--{key}", type=Path, required=True)
    parser.add_argument("--aot", type=Path)
    for key in NAMES:
        parser.add_argument("--" + key.replace("_", "-"), type=Path, nargs="+", required=True)
    try:
        return check(parser.parse_args())
    except (OSError, ValueError) as error:
        print(f"Scoped define check failed: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
