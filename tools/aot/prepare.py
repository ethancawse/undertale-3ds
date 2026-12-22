#!/usr/bin/env python3
"""Generates a console's AOT code from the committed selection list and your game data (platform/3ds/build.sh aot).

usage: prepare.py --game undertale|deltarune --target o3ds|n3ds --out DIR [--data DIR] [--chapters] [--check-only] [--compose [--compose-dir DIR]] [--typed LIST|all] [--cache-dir DIR | --cache-off REASON]

The game folder is --data, else $CTRPORT_UNDERTALE_DATA / $CTRPORT_DELTARUNE_DATA. Outside lab worktrees and
lab exports it can also be found in a Steam library (steamapps/common/UNDERTALE or DELTARUNE).
Code is generated into DIR with
gmlaot.py --selection tools/aot/selection/<game>.txt
--target <target>; when the list, the generator's files and arguments, the target, what gmlaot.py reads from the
engine sources and the data.win files are the same as last time (DIR/aot_inputs.txt), nothing is done. When tools/aot/selection/<game>-layout.txt is there (tools/aot/aot_select.py layout), it says the order the
functions go in (gmlaot.py --layout).

--late-numeric ENTRY explicitly generates an experimental separate numeric entry for single-table UNDERTALE.
It is off by default; its generated caller and regions stay in the private output directory.

--chapters (DELTARUNE): one set of code for each chapter instead of one for the whole game, each from that chapter's
part of tools/aot/selection/deltarune-parts.txt and each with the whole budget, into DIR/<chapter folder>/.
DIR/aot_modules.txt lists them. The 3DS build links each into a module of its own and loads the chapter's module when
the chapter starts (platform/3ds/build.sh aot=chapters, docs/aot.md).

New-only lists, when present, are <game>-n3ds.txt or deltarune-parts-n3ds.txt.
The latter uses a 15 MB selection budget at 85 B/instruction; the runtime's
12 MiB module reservation is independent. Old targets retain their original lists.

--compose: this build makes a composer pack (platform/3ds/build.sh m0b=ON), so the declared Split play changes'
table is made too (DIR/aot_play.c, tools/aot/playchange.py), and the build refuses when the declaration and the
composer's scenes disagree. Without it there is no table and nothing is checked: a build whose Split does not use the
composer never changes a fight's play. --compose-dir DIR (with --compose): the compose declarations are DIR's
<game>-*.json, not tools/layout/compose's (platform/3ds/build.sh playtest=<folder>, whose pack is made from the same
folder).

--cache-dir DIR: code generated for the same fingerprint (below) by the same generator code in any build tree is taken
from the shared cache in DIR, and code generated here is kept there (tools/aot/derived_cache.py). --cache-off REASON
says why there is none (build.sh: a release build always generates).

Exit status: 0 when DIR holds the code, 3 when no game data was found (the build goes on without AOT), else an error.
"""
import contextlib
import hashlib
import io
import os
from pathlib import Path, PurePosixPath
import re
import sys
from tempfile import TemporaryDirectory

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import corpus  # noqa: E402
import gmlaot  # noqa: E402
import data_versions  # noqa: E402

STEAM_FOLDERS = {"undertale": ("Undertale", "UNDERTALE"), "deltarune": ("DELTARUNE", "Deltarune")}
# Recognize the lab export root in Windows and Git Bash spellings. Build exports need only this predicate.
LAB_EXPORT_ROOT = re.compile(r"(?:[dfg]:|/[dfg])/" + "delta" + r"tale-temp(?:/|$)", re.IGNORECASE)
NO_DATA = 3
# What tools/aot/playchange.py writes into DIR (its OUT_NAME and STAMP_NAME); a build with no composer pack has neither.
PLAY_OUTPUTS = ("aot_play.c", "aot_play_inputs.txt")
# Code size an instruction for a chapter's module (--chapters), in place of gmlaot.py's 85. A module's region is the
# budget whatever the module holds, so the Old 3DS modules are filled at what their code measures (3.33-3.38 MB for
# 47,058 instructions: 71-72 bytes), 55,555 instructions a chapter. New modules
# use 85 B/instruction and the separate selection budget below. The module linker
# still checks the unchanged reservation and can leave out files that do not fit.
CHAPTER_BYTES_PER_INSTR = {"o3ds": 72.0}


def selection_file(game, target, chapters=False):
    stem = game + ("-parts" if chapters else "")
    new = os.path.join(HERE, "selection", stem + "-n3ds.txt")
    if target == "n3ds" and os.path.isfile(new):
        return new
    return os.path.join(HERE, "selection", stem + ".txt")


def selection_budget(target, selection, chapters=False):
    if chapters and target == "n3ds" and os.path.basename(selection) == "deltarune-parts-n3ds.txt":
        return 15.0
    return gmlaot.TARGET_BUDGET_MB[target]


def steam_roots():
    roots = []
    if sys.platform == "win32":
        try:
            import winreg
            with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Valve\Steam") as k:
                roots.append(winreg.QueryValueEx(k, "SteamPath")[0])
        except OSError:
            pass
        roots += ["C:/Program Files (x86)/Steam", "C:/Program Files/Steam"]
    home = os.path.expanduser("~")
    roots += [os.path.join(home, ".steam", "steam"), os.path.join(home, ".local", "share", "Steam"),
              os.path.join(home, ".var", "app", "com.valvesoftware.Steam", ".local", "share", "Steam")]
    libraries = []
    for r in roots:
        vdf = os.path.join(r, "steamapps", "libraryfolders.vdf")
        if os.path.isdir(os.path.join(r, "steamapps")):
            libraries.append(r)
        if os.path.isfile(vdf):
            for m in re.finditer(r'"path"\s+"([^"]+)"', Path(vdf).read_text(encoding="utf-8", errors="replace")):
                libraries.append(m.group(1).replace("\\\\", "/"))
    seen, out = set(), []
    for lib in libraries:
        key = os.path.normcase(os.path.normpath(lib))
        if key not in seen:
            seen.add(key)
            out.append(lib)
    return out


def linked_worktree(root):
    """True when root is inside a linked working tree (`git worktree add`): the nearest .git above it is a file whose
    gitdir sits in a repository's worktrees folder. A main checkout, a plain clone or a folder outside git is not.
    Read from disk rather than by running git, so the pack cache can record it as an input."""
    folder = Path(str(root))
    for parent in (folder, *folder.parents):
        link = parent / ".git"
        if link.is_dir():
            return False
        if link.is_file():
            try:
                text = link.read_text(encoding="utf-8").strip()
            except (OSError, UnicodeDecodeError):
                return False
            target = PurePosixPath(text[len("gitdir:"):].strip().replace("\\", "/"))
            return text.startswith("gitdir:") and target.parent.name == "worktrees"
    return False


def find_data(game, explicit):
    """Resolve build input. A missing or installed-game path for a lab build is an error, not NO_DATA."""
    variable = f"CTRPORT_{game.upper()}_DATA"
    selected = explicit or os.environ.get(variable)
    root = PurePosixPath(HERE.replace("\\", "/")).parents[1]
    in_worktree = linked_worktree(root)
    if in_worktree or LAB_EXPORT_ROOT.match(root.as_posix()):
        if not selected or looks_like_install(selected):
            reason = "An installed-game path was supplied." if selected else "Automatic Steam library search is disabled."
            print(f"Lab builds must not use an installed game. {reason} "
                  f"Set {variable} to an authorized read-only lab copy before building.", file=sys.stderr)
            raise SystemExit(2)
    if selected:
        return selected if corpus.parts(game, selected) else None
    for lib in steam_roots():
        for name in STEAM_FOLDERS[game]:
            d = os.path.join(lib, "steamapps", "common", name)
            if corpus.parts(game, d):
                return os.path.normpath(d)
    return None


def looks_like_install(path):
    """Check the spelling before probing anything. A lab copy can be under steam/ or gog/."""
    parts = set(re.split(r"[/\\]+", os.path.abspath(path).casefold()))
    return bool(parts & {"pc games", "steamapps", "gog games", "gog galaxy", "gog.com"})


def layout_file(game):
    path = os.path.join(HERE, "selection", game + "-layout.txt")
    return path if os.path.exists(path) else None


# Arguments added to every gmlaot.py run (none in a normal build). A diagnostic build can add some here, for example
# "--no-native"; they are part of the fingerprint, so the code is generated again when they change.
GMLAOT_EXTRA = []
# The Python files that generate the code: gmlaot.py and what it imports, and this file, which picks its arguments.
# data_versions.py reads the table gmlaot.py's undertale_label recognizes UNDERTALE by (the forms depend on it).
GENERATOR_FILES = ("gmlaot.py", "array_shift.py", "array_map.py", "draw_loop.py", "draw_loop_emit.py", "builtin_audit.py", "corpus.py", "prepare.py", "btnprompt.py", "escape.py",
                   "late_numeric.py", "typed.py", "typed_priority.py", "padrefs.py", "aacslot.py", "aacslot.json",
                   "data_versions.py")


def typed_priority_file(game, target):
    """tools/aot/selection/typed-priority-<game>-<target>.txt (typed_priority.py), or None when there is none: the order
    a chapter module keeps its typed regions in (gmlaot.py --typed-priority, chapter runs with --typed all only)."""
    path = os.path.join(HERE, "selection", "typed-priority-%s-%s.txt" % (game, target))
    return path if os.path.exists(path) else None


def padrefs_file(game, target, chapters=False):
    """An optional single-table manifest, paired with that target's retained padding."""
    path = Path(HERE) / 'selection' / ('%s-%s-padrefs.txt' % (game, target))
    if chapters or not path.is_file():
        return None
    pad = path.with_name('%s-%s-pad.txt' % (game, target))
    if not pad.is_file():
        raise ValueError('Retained references require an AOT padding file: ' + str(pad))
    return path


def append_file(game, target, chapters=False):
    """Optional fixed prefix count for a padded, statically linked selection."""
    path = Path(HERE) / 'selection' / ('%s-%s-append.txt' % (game, target))
    if chapters or not path.is_file():
        return None
    if not path.with_name('%s-%s-pad.txt' % (game, target)).is_file():
        raise ValueError('Appended units require an AOT padding file: ' + str(path))
    return path


def hot_file(game, target, chapters=False):
    """Optional first hot entry (gmlaot.py --hot-from) of a padded, statically linked selection with appended units."""
    path = Path(HERE) / 'selection' / ('%s-%s-hot.txt' % (game, target))
    if chapters or not path.is_file():
        return None
    if append_file(game, target) is None:
        raise ValueError('Hot units require an appended-units file: ' + str(path))
    return path


def append_count(path):
    fields = ' '.join(line.split('#', 1)[0] for line in path.read_text(encoding='utf-8').splitlines()).split()
    if len(fields) != 1 or not fields[0].isdigit():
        raise ValueError('Expected one nonnegative emitted-entry count in ' + str(path))
    return int(fields[0])


def gmlaot_runs(game, target, found, out, selection, chapters=False, typed=None, late_numeric=None):
    """[(folder, gmlaot.py arguments)]: one run into out, or with chapters one into out/<part> for each listed part
    present in found (its lines are written to out/<part>/selection.txt before its run). typed: gmlaot.py --typed
    (tools/aot/typed.py) on every run."""
    typed_args = ["--typed", typed] if typed else []
    if late_numeric:
        if game != 'undertale' or chapters:
            raise ValueError('--late-numeric requires single-table UNDERTALE')
        typed_args += ['--late-numeric', late_numeric]
    layout = ["--layout", layout_file(game)] if layout_file(game) else []
    if not chapters:
        append = append_file(game, target)
        hot = hot_file(game, target)
        draw_loop = ["--room-draw"] if (game, target) == ('undertale', 'o3ds') else []
        return [(out, ["gmlaot.py", out, "--target", target, "--selection", selection, "--data", found] + layout
                 + (["--append-from", str(append_count(append))] if append else [])
                 + (["--hot-from", str(append_count(hot))] if hot else []) + draw_loop + typed_args + GMLAOT_EXTRA)]
    budget = selection_budget(target, selection, chapters=True)
    tag = "aot%gch" % budget
    runs = []
    present = {part for part, _path, _chapter in corpus.parts(game, found)}
    for part in selection_parts(selection):
        if part not in present:
            continue
        d = os.path.join(out, part)
        args = ["gmlaot.py", d, "--target", target, "--selection", os.path.join(d, "selection.txt"), "--data", found,
                "--tag", tag, "--budget", "%g" % budget] + layout
        if target in CHAPTER_BYTES_PER_INSTR:
            args += ["--bytes-per-instr", "%g" % CHAPTER_BYTES_PER_INSTR[target]]
        priority = typed_priority_file(game, target) if typed == "all" else None
        runs.append((d, args + typed_args + (["--typed-priority", priority] if priority else []) + GMLAOT_EXTRA))
    return runs


def selection_parts(selection):
    """{part: [its lines]} of a --chapters list, in list order."""
    parts = {}
    for line in Path(selection).read_text(encoding="utf-8").splitlines(keepends=True):
        f = line.split("#")[0].split()
        if len(f) in (2, 3):
            parts.setdefault(f[0], []).append(line)
    return parts


def engine_inputs():
    """What gmlaot.py reads from this tree's engine sources (builtin_audit.py), as text: which builtins are pure
    (direct calls, cached slots kept across them) and the body hashes of the builtins it may inline (INLINE_MATH). An
    engine change that alters either makes different code, so it is part of the fingerprint; other engine changes
    are not. The board-grid front's guards (gmlaot.py BOARD_PLACE_BODY, BOARD_SIDES_BODY, BOARD_HIT_BODY) count too:
    when any hash stops matching, gmlaot.py leaves the call to BoardGrid_fill out."""
    import builtin_audit
    pure = sorted(name for name, why in builtin_audit.audit().items() if why is None)
    hashes = builtin_audit.builtin_body_hashes()
    board = (hashes.get("instance_place"), gmlaot.board_sides_body() if hasattr(gmlaot, "board_sides_body") else None,
             gmlaot.board_hit_body() if hasattr(gmlaot, "board_hit_body") else None)
    return (repr(pure) + repr(sorted((name, hashes.get(name)) for name in getattr(gmlaot, "INLINE_MATH", {}))) +
            " board " + repr(board))


def fingerprint(game, target, data, selection, chapters=False, runs=(), typed=None):
    """A digest of everything the generated code depends on: the generator's files, the list, the layout, the target,
    the builtin audit, the data files, and each run's gmlaot.py arguments (runs, from
    gmlaot_runs; the output folder and the data folder are written as <out> and <data>, and a file argument as its
    contents' digest (run_arg), so moving or renaming the build tree or the game folder alone does not count). typed:
    the typed list, hashed with typed.py."""
    h = hashlib.sha256()
    for path in [os.path.join(HERE, name) for name in GENERATOR_FILES] + [selection]:
        h.update(Path(path).read_bytes())
    # The data.wins gmlaot.py recognizes as UNDERTALE (only these get the shrink unit's forms): the table's rows that
    # undertale_label reads, not its revision or other games' rows, so only a change that can change the code counts.
    h.update(b"recognized " + repr(gmlaot.undertale_roots(data_versions.load_table()[1])).encode())
    refs = padrefs_file(game, target, chapters)
    h.update(refs.read_bytes() if refs else b'no retained references')
    append = append_file(game, target, chapters)
    h.update(append.read_bytes() if append else b'no appended units')
    hot = hot_file(game, target, chapters)
    if hot:   # absent: the fingerprint is the same as before hot units existed
        h.update(hot.read_bytes())
    if typed:   # gmlaot.py --typed (tools/aot/typed.py); "all" names no file
        for path in (os.path.join(HERE, "typed.py"),) + (() if typed == "all" else (typed,)):
            h.update(Path(path).read_bytes())
        if typed == "all":
            h.update(b"typed all")
            priority = typed_priority_file(game, target) if chapters else None
            h.update(Path(priority).read_bytes() if priority else b"no typed priority")
    h.update(engine_inputs().encode())
    import btnprompt   # the rules gmlaot.py finds UNDERTALE's prompt sites by (also in GENERATOR_FILES)
    h.update(btnprompt.source_text().encode())
    # escape.py's CTRPORT_AOT_ESCAPE=0 (every elided site compiled to its generic code only) changes the code.
    h.update(("escape %s" % os.environ.get("CTRPORT_AOT_ESCAPE", "")).encode())
    import weirdshd
    h.update(weirdshd.fingerprint(game, target))
    # typed.py's draw_surface_part_ext calls (knightgpu dspe; build.sh, DELTARUNE New) change the code.
    if os.environ.get("CTRPORT_AOT_DSPE", ""):
        h.update(("dspe %s" % os.environ["CTRPORT_AOT_DSPE"]).encode())
    # gmlaot.py's GMLAOT_SHRINK passes change the code.
    if os.environ.get("GMLAOT_SHRINK", ""):
        h.update(("shrink %s" % os.environ["GMLAOT_SHRINK"]).encode())
    for folder, args in runs:
        out = os.path.dirname(folder) if chapters else folder
        h.update(repr([run_arg(a, out, data) for a in args]).encode())
    layout = layout_file(game)
    h.update(Path(layout).read_bytes() if layout else b"no layout")
    h.update(target.encode())
    if chapters:
        h.update(b"chapters %g" % CHAPTER_BYTES_PER_INSTR.get(target, 0))
    for part, path, _ in corpus.parts(game, data):
        # The data file's bytes, not its date: a same-size copy can land within the same second. Its
        # place in the game folder, not where the game folder is.
        rel = os.path.relpath(os.path.abspath(path), os.path.abspath(data)).replace(os.sep, "/")
        h.update(("%s %s %s" % (part, rel, file_digest(path))).encode())
    return h.hexdigest()


def run_arg(a, out, data):
    """One gmlaot.py argument as the fingerprint sees it: the output and data folders as <out> and <data>, and a file
    (--selection, --layout, --typed, --typed-priority) as its contents' digest, so the build tree's own path never
    counts: two trees with different names make the same fingerprint."""
    if not isinstance(a, str):
        return a
    a = a.replace(out, "<out>").replace(data, "<data>")
    if os.path.isabs(a) and os.path.isfile(a):
        return "<file %s>" % file_digest(a)
    return a


def file_digest(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def run_gmlaot(args):
    rc, text = gmlaot_job(args)
    show_gmlaot(text)
    return rc


def gmlaot_job(args):
    """(status, what it printed) of one gmlaot.py run, here or in a worker process."""
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        rc = gmlaot.main(args)
    return rc, buf.getvalue()


def show_gmlaot(text):
    for line in text.splitlines():
        if line.startswith(("game ", "budget ", "skip ", "layout ")) or "functions" in line or "files of generated code" in line:
            print("AOT:   " + line)


def chapter_jobs(count):
    """Worker processes for count chapter runs: one each, up to 8 and one per CPU (as itemverdict.py's pages)."""
    return max(1, min(count, 8, os.cpu_count() or 1))


def prepare_chapters(game, target, found, out, selection, runs):
    """One gmlaot.py run for each part of the list, into out/<part>/ (runs, from gmlaot_runs). The runs read none of
    each other's output, so each runs in a worker process of its own (linkspeed: DELTARUNE New's five took 1,206 s
    one after another on a busy PC); the output is the same, and it is printed part by part in list order."""
    parts = selection_parts(selection)
    tag = "aot%gch" % selection_budget(target, selection, chapters=True)
    os.makedirs(out, exist_ok=True)
    work = []
    for d, args in runs:
        part = os.path.basename(os.path.normpath(d))
        lines = parts[part]
        import weirdshd
        lines = weirdshd.selection(lines, game, target, part)
        os.makedirs(d, exist_ok=True)
        with open(os.path.join(d, "selection.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.writelines(lines)
        work.append((part, args))
    results = None
    jobs = chapter_jobs(len(work))
    if jobs > 1:
        # Where worker processes can't start (a packaged Python without _multiprocessing, a blocked spawn), one
        # process does it all: the result is the same.
        try:
            import concurrent.futures
            with concurrent.futures.ProcessPoolExecutor(max_workers=jobs) as pool:
                results = list(pool.map(gmlaot_job, [args for _, args in work]))
        except (ImportError, OSError, RuntimeError) as e:
            print("AOT: worker processes failed (%s: %s); one process instead" % (type(e).__name__, e))
    done = []
    for i, (part, args) in enumerate(work):
        print("AOT: %s" % part)
        if results is None:
            rc = run_gmlaot(args)
        else:
            rc, text = results[i]
            show_gmlaot(text)
        if rc:
            return rc
        done.append(part)
    with open(os.path.join(out, "aot_modules.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("# Made by tools/aot/prepare.py --chapters: the build tag, then one folder of generated code for each part\n")
        f.write("tag %s\n" % tag)
        for part in done:
            f.write("part %s\n" % part)
    return 0


def prepare_play(game, target, found, out, compose, compose_dir=None):
    """The declared Split play changes' table (tools/aot/playchange.py) beside the AOT code: out/aot_play.c, with its
    own stamp (aot_play_inputs.txt), so it is not in this file's fingerprint. Only a build that makes a composer pack
    (--compose) has one; any other build has none, and an old one is removed. A game with no declaration gets the
    empty table. Nonzero when the build refuses. playchange is imported only for a composer build, as
    tools/layout/build_scenes.py imports the composer only for --compose-out."""
    if not compose:
        for name in PLAY_OUTPUTS:
            path = os.path.join(out, name)
            if os.path.exists(path):
                os.remove(path)
        return 0
    import playchange
    return playchange.prepare(game, target, found, out, compose_dir=compose_dir)


def owns_aot_output(name):
    parts = name.split('/')
    unit = parts[-1]
    if len(parts) == 2 and re.fullmatch(r'chapter[1-5]_windows|deltarune', parts[0]):
        return unit == 'selection.txt' or owns_aot_output(unit)
    return (len(parts) == 1 and unit not in (*PLAY_OUTPUTS, 'aot_inputs.txt')
            and bool(re.fullmatch(r'aot_.*\.(?:c|inc|txt)', unit)))


def check_aot_outputs(files, runs, chapters):
    by_name = dict(files)
    names = set(by_name)
    if chapters:
        parts = [os.path.basename(folder) for folder, _ in runs]
        expected = {'aot_modules.txt'}
        for part in parts:
            expected.update(f'{part}/{name}' for name in ('selection.txt', 'aot_table.c', 'aot_report.txt'))
        modules = by_name.get('aot_modules.txt', b'').decode('utf-8').splitlines()
        if [line for line in modules if line.startswith('part ')] != ['part ' + part for part in parts]:
            raise ValueError('AOT chapter manifest disagrees with the requested parts')
        valid = all(name == 'aot_modules.txt' or name.split('/')[0] in parts for name in names)
    else:
        expected = {'aot_table.c', 'aot_report.txt'}
        if '--room-draw' in runs[0][1]:
            expected.update(('aot_draw_loop.inc', 'aot_array_map.inc'))
        valid = all('/' not in name and name != 'aot_modules.txt' for name in names)
    if not valid or not expected <= names or not all(owns_aot_output(name) for name in names):
        raise ValueError('incomplete or unexpected AOT output inventory')


def main(argv):
    # Isolated Windows Python ignores PYTHONIOENCODING; redirected logs can be cp1252.
    for stream in (sys.stdout, sys.stderr):
        if hasattr(stream, 'reconfigure'):
            stream.reconfigure(errors='backslashreplace')
    game = target = out = data = typed = late_numeric = compose_dir = cache_dir = cache_off = None
    chapters = "--chapters" in argv
    check_only = "--check-only" in argv
    compose = "--compose" in argv
    args = [a for a in argv[1:] if a not in ("--chapters", "--check-only", "--compose")]
    for i in range(0, len(args), 2):
        k, v = args[i], args[i + 1] if i + 1 < len(args) else None
        if k == "--game":
            game = v
        elif k == "--target":
            target = v
        elif k == "--out":
            out = v
        elif k == "--data":
            data = v
        elif k == "--typed" and v:
            typed = v
        elif k == "--late-numeric" and v:
            late_numeric = v
        elif k == "--compose-dir" and v and compose:
            compose_dir = v
        elif k == "--cache-dir" and v:
            cache_dir = v
        elif k == "--cache-off" and v:
            cache_off = v
        else:
            print(__doc__)
            return 2
    if game not in STEAM_FOLDERS or target not in gmlaot.TARGET_BUDGET_MB or not out:
        print(__doc__)
        return 2
    found = find_data(game, data)
    if not found:
        where = ("in " + data) if data else ("in $CTRPORT_%s_DATA or a Steam library" % game.upper())
        print("AOT: no %s data found %s; pass data=<game folder> to build.sh" % (game.upper(), where))
        return NO_DATA
    data_versions.check_folder(game, found, out)
    if check_only:
        return 0
    if compose_dir is not None and not os.path.isdir(compose_dir):
        print("AOT: --compose-dir %s is not a folder" % compose_dir)
        return 2
    if prepare_play(game, target, found, out, compose, compose_dir):
        return 2
    selection = selection_file(game, target, chapters)
    if chapters and not os.path.exists(selection):
        print("AOT: --chapters needs %s (tools/aot/aot_select.py rank --per-part)" % selection)
        return 2
    import derived_cache
    stamp = Path(out) / "aot_inputs.txt"
    runs = gmlaot_runs(game, target, found, out, selection, chapters, typed, late_numeric)
    if chapters and not runs:
        print("AOT: no installed chapters have entries in the selection list")
        return 2
    fp = fingerprint(game, target, found, selection, chapters, runs, typed)
    local_key = [fp, derived_cache.code_digest(include_recognition=False)]
    cache = derived_cache.from_args(cache_dir, cache_off) if cache_dir or cache_off else None
    if derived_cache.stamp_matches(stamp, local_key, out, owns_aot_output):
        print("AOT: %s code for %s is up to date (%s)" % (game.upper(), target, found))
        return 0
    stamp.unlink(missing_ok=True)
    parent = Path(out).absolute().parent
    parent.mkdir(parents=True, exist_ok=True)
    if cache is not None:
        # The fingerprint leaves the tree's own paths out, so another tree's code for it is this tree's.
        key = cache.key("aot", [game, target, chapters, fp])
        files = cache.load(key)
        if files is not None:
            with TemporaryDirectory(prefix='.aot-restore-', dir=parent) as folder:
                staged = Path(folder)
                try:
                    check_aot_outputs(files, runs, chapters)
                    derived_cache.restore(staged, files)
                except (OSError, ValueError) as exc:
                    derived_cache.report('miss (%s)' % exc)
                else:
                    derived_cache.install(out, staged, files, owns_aot_output)
                    derived_cache.write_stamp(stamp, local_key, files)
                    print("AOT: %s code for %s from the derived cache (%s, %d files, %s)" % (
                        game.upper(), target, key[:12], len(files), found))
                    return 0
    print("AOT: generating %s code for %s%s from %s" % (game.upper(), target, ", one set per chapter," if chapters else "", found))
    with TemporaryDirectory(prefix='.aot-build-', dir=parent) as folder:
        staged_runs = gmlaot_runs(game, target, found, folder, selection, chapters, typed, late_numeric)
        if chapters:
            rc = prepare_chapters(game, target, found, folder, selection, staged_runs)
        else:
            rc = run_gmlaot(staged_runs[0][1])
        if rc:
            return rc
        refs = padrefs_file(game, target, chapters)
        if refs:
            import padrefs
            padrefs.apply(folder, refs)
        files = derived_cache.read_outputs(folder)
        check_aot_outputs(files, runs, chapters)
        derived_cache.install(out, Path(folder), files, owns_aot_output)
        if cache is not None and cache.store(key, files):
            derived_cache.report("stored %s (%d files)" % (key[:12], len(files)))
        derived_cache.write_stamp(stamp, local_key, files)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
