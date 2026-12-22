"""Static release Python/input closure. Never imports or executes the audited tools.

Walk build drivers, the release gate's entry points, local imports (including sys.path inserts), and fixed repository
inputs. Generated outputs and player files are not release inputs. Optional developer art packers are reported
separately: build.sh explicitly checks for them, and production kits use the player's runtime assets instead.
"""
import argparse
import ast
import json
from pathlib import Path
import posixpath as pp
import re
import subprocess
import sys

DRIVERS = ('platform/3ds/build.sh', 'platform/3ds/CMakeLists.txt', 'tools/texprep/build.sh')
# The deprecated builder app is not an entry point (the public source builds the 3DSX/CIA; the builder isn't
# needed). Its frozen source stays in the monorepo (tools/release/builder/FROZEN.md) and leaves both exports.
ENTRY_POINTS = ('tools/release/check_release.py', 'tools/audio/sfxpack.py')
# Explicit optional edges: each owner handles absence without an incomplete release.
OPTIONAL_INPUTS = {
    ('tools/aot/stglyphs.py', 'tools/analysis/stglyphs_extra.py'):
        'Optional analysis font tables: guarded by isfile; release fonts use only the in-module tables.',
    # The composed release recipe (m0b, play) imports the next four; the UNDERTALE export lists them with the rest of
    # composed_source.SOURCES. DELTARUNE makes no composed build, so there they stay optional.
    ('tools/layout/build_scenes.py', 'tools/layout/compose_code.py'):
        'Composer: imported only for --compose-out or a names file (build.sh m0b); the scene table alone needs none.',
    ('tools/layout/build_scenes.py', 'tools/layout/compose_pack.py'):
        'Composer: imported only for --compose-out (build.sh m0b); the scene table alone needs none.',
    ('tools/layout/build_scenes.py', 'tools/layout/build_split_original.py'):
        'Composer admission: reads the Original dispositions only for --compose-out (build.sh m0b).',
    ('tools/aot/prepare.py', 'tools/aot/playchange.py'):
        'Split play changes: imported only for --compose (build.sh play); without it, no table.',
    ('tools/analysis/picture_check.py', 'tools/analysis/settings_leak.py'):
        'Lab settings-leak check: without it check() refuses every verdict; capture_png.py reads pictures only.',
    ('tools/release/check_release.py', 'tools/release/release_source.py'):
        'Prebuilt release source archive and RomFS checks, and the release source policy\'s front rules for the '
        'hand ports: check_release imports it only for --release-source or --romfs (returns 2 without it) or for an '
        'export with hand ports (a ValueError names it); run from the checkout. --binary never reaches it.',
    ('tools/release/check_release.py', 'tools/release/composed_source.py'):
        'The composed declarations\' projection: check_release imports it only for an export listing tools/layout/ '
        'members or an archive member at a declaration path (DECLARATION_RE); without it such a member is refused. '
        'Other files never need it.',
    ('tools/release/test_check_release.py', 'tools/release/composed_source.py'):
        'A publisher tool of the release source archive, not an export member. The revision test imports this helper '
        'only when checking a projected member in the full checkout.',
    ('tools/release/test_check_release.py', 'tools/release/release_source.py'):
        'A publisher tool of the release source archive, not an export member. The hand-port export test imports it '
        'for the front rules and skips without it.',
}
GAME_ONLY = {'tools/aot/pixgrid.py': 'undertale', 'tools/aot/btnprompt_build.py': 'undertale',
             'tools/release/prebuilt_download.py': 'undertale',
             # UNDERTALE Old's covered-star key (build.sh runs it for UNDERTALE only).
             'tools/aot/dskip.py': 'undertale',
             # UNDERTALE Old's border-self objects for the border run (build.sh runs it for UNDERTALE only).
             'tools/aot/borderrun.py': 'undertale',
             # the Ruins Froggit's 3DS Mode hint's guards (build.sh runs it for UNDERTALE only).
             'tools/aot/froghint.py': 'undertale',
             'tools/aot/chapter_manifest.py': 'deltarune',
             'tools/roomplan/build_sfxplan.py': 'undertale', 'tools/aot/gog_smart.py': 'undertale',
             # Only build_plan's UNDERTALE path accepts the opening-music output.
             'tools/roomplan/battle_music.py': 'undertale',
             # layout S3's scene table and its names-only spec (build.sh runs it for UNDERTALE only).
             'tools/layout/build_scenes.py': 'undertale', 'tools/layout/pack_cache.py': 'undertale',
             'tools/layout/build_shopcentre.py': 'undertale',
             'tools/layout/undertale-scenes.json': 'undertale',
             'tools/aot/touch_original.py': 'undertale',
             'tools/layout/compose_code.py': 'undertale', 'tools/layout/compose_texels.py': 'undertale',
             'tools/layout/build_magic.py': 'undertale', 'tools/layout/undertale-magic.json': 'undertale',
             # UNDERTALE Old's half-resolution art (build.sh halfart, the builder's products.HALFART setting).
             'tools/analysis/halfart_pack.py': 'undertale',
             # stpack.py and stglyphs.py make both games' glyph packs (DELTARUNE New's Crisp text, sansfont).
             'tools/roomplan/build_tracks.py': 'deltarune', 'tools/roomplan/build_phases.py': 'deltarune', 'tools/aot/stmenu.py': 'undertale',
             # flowfull's chapter-5 code plan (build.sh flowcode, DELTARUNE New only).
             'tools/roomplan/build_flowcode.py': 'deltarune',
             # sharebuf's list (build.sh sharebuf, DELTARUNE New only).
             'tools/roomplan/build_sharebuf.py': 'deltarune',
             # knightgpu dspe's room gate check (build.sh, DELTARUNE New dspe session builds only).
             'tools/aot/check_dspe_gate.py': 'deltarune',
             # offkill's early-destroy entries (build.sh runs it for UNDERTALE only).
             'tools/aot/offkill.py': 'undertale',
             # UT builds reject data that references the trimmed collision region builtins.
             'tools/aot/hitcheck_guard.py': 'undertale',
             # Smart smoothing's whole-rows list (fontverdict.py imports it for UNDERTALE only).
             'tools/aot/thinrule.py': 'undertale',
             # the dialogue script's case table (build.sh runs it for UNDERTALE Old only).
             'tools/aot/textcase.py': 'undertale'}
GAME_ONLY.update({
    'tools/audio/' + name: 'undertale' for name in
    ('sfxpack.py',)})
GAME_ONLY.update({
    path: 'undertale' for path in (
        'tools/buildcache/loadgame_compile.py',
        'engine/src/runner_tile_plan.inc', 'tools/release/sfxpack-versions.json',
        'tools/release/music-versions.json', 'tools/release/manifest-ut.txt',
        'engine/src/utold_tile_assets.h', 'engine/src/utold_tile_command.h', 'engine/src/utold_tile_plan.h',
        'platform/3ds/source/z_utold_tile_assets.c', 'platform/3ds/utold_tile_compile.py',
        'platform/3ds/utold_tile_elf.py', 'platform/3ds/utold_tile_place.py')})
GAME_ONLY['tools/release/manifest-dr.txt'] = 'deltarune'
GAME_ONLY['tools/analysis/uisharp_dr.py'] = 'deltarune'   # crispart_pack.py imports it for that game's packs


def build_driver_scripts(read):
    """Inventory repository script paths and recursively sourced shell files without executing Bash."""
    driver = 'platform/3ds/build.sh'
    here = pp.dirname(driver)  # build.sh sets $here; its sourced helpers inherit it.
    roots = (('$repo/', ''), ('${repo}/', ''), ('$here/', here + '/'), ('${here}/', here + '/'))
    external_sources = {
        '/etc/profile.d/devkit-env.sh': 'Installed by devkitPro; supplied by the build toolchain, not the kit.',
    }
    scripts, visited = set(), set()

    def resolve(operand, owner):
        operand = operand.strip('\"\'')
        for prefix, base in roots:
            if operand.startswith(prefix):
                operand = base + operand[len(prefix):]
                break
        if '$' in operand:
            raise AssertionError((owner, 'Unresolved script path; resolve or document its scope', operand))
        path = pp.normpath(operand)
        if path == '..' or path.startswith(('/', '../')):
            raise AssertionError((owner, 'Script path outside repository', operand))
        return path

    def scan(owner):
        if owner in visited:
            return
        visited.add(owner)
        active = '\n'.join(line for line in read(owner).splitlines() if not line.lstrip().startswith('#'))
        active = re.sub(r'''("(?:\\.|[^"\\])*"|'[^']*')|(?<!\S)#[^\n]*''',
                        lambda match: match[1] or '', active)  # Preserve quoted # characters.
        active = active.replace('""', '')  # Adjacent quoted segments are one shell word.
        # Bash joins a quoted variable and the following /suffix into one operand.
        active = re.sub(r'"(\$[^"\n]+)"(?=/)', r'\1', active)

        def cover(match):
            scripts.add(resolve(match[0], owner))
            return ' ' * len(match[0])

        # Inspect variable-rooted operands first, before a literal suffix could hide their indirection.
        uncovered = re.sub(r'\$(?:\{[^}\n]+\}|[A-Za-z_]\w*)[A-Za-z0-9_./${}-]*\.(?:py|sh)\b', cover, active)
        uncovered = re.sub(r'(?<![/\w${}.-])(?:tools|platform)/[A-Za-z0-9_./-]+\.(?:py|sh)', cover, uncovered)
        for external in external_sources:
            uncovered = re.sub(r'(?<![/\w${}.-])' + re.escape(external) + r'(?![/\w${}.-])',
                               lambda match: ' ' * len(match[0]), uncovered)
        # Any script name outside a resolved path fails, regardless of command or its position.
        bare = re.findall(r'\b\w[\w.-]*\.(?:py|sh)\b', uncovered)
        if bare:
            raise AssertionError((owner, 'Unresolved bare script path; use $repo/ or $here/', bare))
        for operand in re.findall(r'(?:^|[;&])\s*(?:(?:then|do)\s+)?(?:source|\.)[ \t]+'
                                  r'("[^"]+"|\'[^\']+\'|[^\s;&]+)', active, re.M):
            if operand.strip('\"\'') in external_sources:
                continue
            sourced = resolve(operand, owner)
            scripts.add(sourced)  # Sourced files need not have .sh extensions.
            scan(sourced)

    scan(driver)
    return scripts


class Repository:
    def __init__(self, root, ref=None):
        self.root, self.ref, self.cache = Path(root), ref, {}
        if ref:
            command = ['git', 'ls-tree', '-r', '--name-only', '-z', ref]
            files = subprocess.check_output(command, cwd=self.root, stdin=subprocess.DEVNULL, timeout=30).decode('utf-8')
        else:
            from check_release import git

            files = git('ls-files', '-z', root=self.root)
        self.files = set(files.strip('\0').split('\0'))

    def read(self, name):
        if name not in self.cache:
            if self.ref:
                data = subprocess.check_output(['git', 'show', self.ref + ':' + name], cwd=self.root,
                                               stdin=subprocess.DEVNULL, timeout=15)
                self.cache[name] = data.decode('utf-8-sig')
            else:
                self.cache[name] = (self.root / name).read_text(encoding='utf-8-sig')
        return self.cache[name]


def qualified(node):
    if isinstance(node, ast.Name):
        return node.id
    if isinstance(node, ast.Attribute):
        return qualified(node.value) + '.' + node.attr
    return ''


def value(node, env):
    """The small path-expression language used by the build tools; unknown/player values stay unknown."""
    if isinstance(node, ast.Constant) and isinstance(node.value, (str, int)):
        return node.value
    if isinstance(node, ast.Name):
        return env.get(node.id)
    if isinstance(node, (ast.Tuple, ast.List)):
        items = [value(n, env) for n in node.elts]
        return items if all(n is not None for n in items) else None
    if isinstance(node, ast.Attribute) and node.attr == 'parent':
        parent = value(node.value, env)
        return pp.dirname(parent) if isinstance(parent, str) else None
    if isinstance(node, ast.Subscript) and isinstance(node.value, ast.Attribute) and node.value.attr == 'parents':
        parent, count = value(node.value.value, env), value(node.slice, env)
        if isinstance(parent, str) and isinstance(count, int):
            for _ in range(count + 1):
                parent = pp.dirname(parent)
            return parent
    if isinstance(node, ast.BinOp):
        left, right = value(node.left, env), value(node.right, env)
        if isinstance(left, str) and isinstance(right, str):
            if isinstance(node.op, ast.Div):
                return pp.normpath(pp.join(left, right))
            if isinstance(node.op, ast.Add):
                return left + right
    if isinstance(node, ast.JoinedStr):
        parts = [value(n.value, env) if isinstance(n, ast.FormattedValue) else value(n, env) for n in node.values]
        return ''.join(map(str, parts)) if all(n is not None for n in parts) else None
    if isinstance(node, ast.Call):
        name, args = qualified(node.func), [value(a, env) for a in node.args]
        if any(a is None for a in args):
            return None
        if name in ('Path', 'pathlib.Path', 'str') and args:
            return pp.join(*map(str, args))
        if name in ('os.path.dirname', 'pp.dirname') and len(args) == 1:
            return pp.dirname(args[0])
        if name in ('os.path.abspath', 'os.path.realpath', 'os.path.normpath') and len(args) == 1:
            return pp.normpath(args[0])
        if name == 'os.path.join':
            return pp.normpath(pp.join(*args))
        if isinstance(node.func, ast.Attribute):
            receiver = value(node.func.value, env)
            if isinstance(receiver, str):
                if node.func.attr in ('resolve', 'absolute', 'as_posix'):
                    return pp.normpath(receiver)
                if node.func.attr == 'with_name' and len(args) == 1:
                    return pp.join(pp.dirname(receiver), args[0])
                if node.func.attr == 'joinpath':
                    return pp.normpath(pp.join(receiver, *args))
    return None


def module_paths(name, searches, files):
    result = []
    for directory in searches:
        base = pp.normpath(pp.join(directory, name.replace('.', '/'))).lstrip('/')
        parents = [pp.join(directory, *name.split('.')[:i], '__init__.py').lstrip('/')
                   for i in range(1, len(name.split('.')))]
        for path in parents + [base + '.py', base + '/__init__.py']:
            if path in files and path not in result:
                result.append(path)
    return result


def relevant(path, game):
    # Shared fontverdict imports the GOG helper only for a verified UNDERTALE container.
    # Apply product scoping to transitive imports as well as build-driver invocations.
    if path in GAME_ONLY and GAME_ONLY[path] != game:
        return False
    # Records/selections are chosen per product; shared scaffold imports still belong to both packages.
    if path.startswith(('tools/roomplan/records/', 'tools/roomplan/phases/', 'tools/roomplan/tracks/',
                        'tools/aot/selection/')):
        other = 'deltarune' if game == 'undertale' else 'undertale'
        return (not pp.basename(path).startswith((other + '-', other + '.', 'typed-priority-' + other + '-',
                                                  'typed-' + other + '-')) and
                pp.basename(path) != 'typed-' + other + '.txt')
    return True


def read_argument(node):
    if not isinstance(node, ast.Call):
        return None
    name = qualified(node.func)
    if name in ('open', 'io.open') and node.args:
        mode = node.args[1] if len(node.args) > 1 else next((k.value for k in node.keywords if k.arg == 'mode'), None)
        if mode is None or (isinstance(mode, ast.Constant) and not any(c in str(mode.value) for c in 'wax')):
            return node.args[0]
    if isinstance(node.func, ast.Attribute) and node.func.attr in ('open', 'read_text', 'read_bytes'):
        if node.func.attr == 'open':
            mode = node.args[0] if node.args else next((k.value for k in node.keywords if k.arg == 'mode'), None)
            if mode is not None and (not isinstance(mode, ast.Constant) or any(c in str(mode.value) for c in 'wax')):
                return None
        return node.func.value
    return None


def path_snapshots(tree):
    """Keys ('name', N) or ('attr', X) whose write-back `sys.path[:] = N` / `= self.X` adds nothing to the search: the
    whole file stores that name (or attribute) exactly once, and that store is `tuple(sys.path)`, which cannot change
    afterwards. Any other store, augment, del, parameter, import or setattr of it refuses the write-back, and so does
    any setattr with a computed name unless its object is an imported module (never an instance of this file's
    classes). Not seen: another module assigning the attribute on an object of this file."""
    def tuple_of_path(node):
        return (isinstance(node, ast.Call) and qualified(node.func) == 'tuple' and not node.keywords
                and [qualified(a) for a in node.args] == ['sys.path'])
    stores, good, dynamic_attr = {}, set(), False
    modules = {(a.asname or a.name.partition('.')[0]) for node in ast.walk(tree) if isinstance(node, ast.Import)
               for a in node.names}
    def count(key):
        stores[key] = stores.get(key, 0) + 1
    for node in ast.walk(tree):
        if isinstance(node, ast.Name) and isinstance(node.ctx, (ast.Store, ast.Del)):
            count(('name', node.id))
        elif isinstance(node, ast.Attribute) and isinstance(node.ctx, (ast.Store, ast.Del)):
            count(('attr', node.attr))
        elif isinstance(node, ast.arg):
            count(('name', node.arg))
        elif isinstance(node, ast.alias):
            count(('name', node.asname or node.name.partition('.')[0]))
        elif isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
            count(('name', node.name))
            if isinstance(node, ast.ClassDef):  # a class-body name is a default for its instances' attribute
                for item in node.body:
                    if isinstance(item, (ast.Assign, ast.AnnAssign, ast.AugAssign)):
                        for target in ast.walk(item):
                            if isinstance(target, ast.Name) and isinstance(target.ctx, ast.Store):
                                count(('attr', target.id))
        elif isinstance(node, (ast.ExceptHandler, ast.MatchAs, ast.MatchStar)) and node.name:
            count(('name', node.name))
        elif isinstance(node, (ast.Global, ast.Nonlocal)):
            for name in node.names:
                count(('name', name))
        elif isinstance(node, ast.Call) and qualified(node.func) in ('setattr', 'delattr', 'object.__setattr__'):
            name = node.args[1] if len(node.args) > 1 else None
            if isinstance(name, ast.Constant) and isinstance(name.value, str):
                count(('attr', name.value))
            elif not (node.args and isinstance(node.args[0], ast.Name) and node.args[0].id in modules):
                dynamic_attr = True
        if isinstance(node, ast.Assign) and len(node.targets) == 1 and tuple_of_path(node.value):
            target = node.targets[0]
            if isinstance(target, ast.Name):
                good.add(('name', target.id))
            elif isinstance(target, ast.Attribute) and qualified(target.value) == 'self':
                good.add(('attr', target.attr))
    return {key for key in good if stores.get(key) == 1 and not (dynamic_attr and key[0] == 'attr')}


def path_snapshot_key(node):
    """The key of a full write-back `sys.path[:] = N` (or `= self.X`), else None."""
    if not (isinstance(node, ast.Assign) and len(node.targets) == 1):
        return None
    target = node.targets[0]
    whole = isinstance(target, ast.Subscript) and isinstance(target.slice, ast.Slice) and not (
        target.slice.lower or target.slice.upper or target.slice.step)
    if not (whole and qualified(target.value) == 'sys.path'):
        return None
    if isinstance(node.value, ast.Name):
        return ('name', node.value.id)
    if isinstance(node.value, ast.Attribute) and qualified(node.value.value) == 'self':
        return ('attr', node.value.attr)
    return None


def scopes(tree, inherited):
    """Resolve constants within their own function; do not leak a helper's locals into its caller."""
    nodes, nested = [], []
    def collect(node):
        if isinstance(node, (ast.FunctionDef, ast.AsyncFunctionDef, ast.ClassDef)):
            nested.append(node)
        else:
            nodes.append(node)
            for child in ast.iter_child_nodes(node):
                collect(child)
    for statement in tree.body:
        collect(statement)
    env = dict(inherited)
    for node in nodes:
        if isinstance(node, (ast.Assign, ast.AnnAssign)):
            result = value(node.value, env)
            targets = node.targets if isinstance(node, ast.Assign) else [node.target]
            for target in targets:
                if isinstance(target, ast.Name) and result is not None:
                    env[target.id] = result
    yield nodes, env
    for child in nested:
        yield from scopes(child, env)


def directory_prefix(node, env):
    """Keep the fixed directory in join(HERE, 'selection', a_dynamic_filename)."""
    if isinstance(node, ast.Call) and qualified(node.func) == 'os.path.join':
        known = []
        for argument in node.args:
            part = value(argument, env)
            if not isinstance(part, str):
                break
            known.append(part)
        return pp.normpath(pp.join(*known)) if known else None
    return value(node, env)


def loaded_path(node, aliases):
    """Explicit file loaders, including aliased imports. Reads feeding exec/compile use read_argument."""
    if not isinstance(node, ast.Call):
        return None
    name = qualified(node.func)
    head, dot, tail = name.partition('.')
    name = aliases.get(head, head) + (dot + tail if dot else '')
    positions = {'importlib.util.spec_from_file_location': (1, 'location'),
                 'importlib.machinery.SourceFileLoader': (1, 'path'),
                 'runpy.run_path': (0, 'path_name')}
    if name not in positions:
        return None
    index, keyword = positions[name]
    return node.args[index] if len(node.args) > index else next(
        (item.value for item in node.keywords if item.arg == keyword), None)


def check(repository, manifest, game, entry_points=None, drivers=None, *, include_exported_python=True,
          cmake_owners=None):
    """Return all missing inputs with their first importing/opening caller. Does not weaken the content gate."""
    files, required, visited = repository.files, {}, set()
    pending, unresolved = [], []
    def need(path, caller):
        path = pp.normpath(path).lstrip('/')
        if not relevant(path, game):
            return
        if path not in manifest and (caller.split(':')[0], path) in OPTIONAL_INPUTS:
            return
        required.setdefault(path, caller)
        if path.endswith('.py') and path in files and path not in visited:
            pending.append(path)
    for path in ENTRY_POINTS if entry_points is None else entry_points:
        need(path, 'entry point')
    # Tests and standalone tools can load siblings without being reachable from an entry point.
    if include_exported_python:
        for path in sorted(manifest):
            if path.endswith('.py'):
                need(path, 'exported Python file')
    for path in manifest - files:
        required.setdefault(path, 'manifest entry')
    for driver in DRIVERS if drivers is None else drivers:
        need(driver, 'build driver')
        if driver not in files:
            continue
        lines = '\n'.join(line for line in repository.read(driver).splitlines() if not line.lstrip().startswith('#'))
        # A script CMake names only in commands for the other game (its CTRPORT_GAME branches) is not this game's.
        owners = {}
        if driver == 'platform/3ds/CMakeLists.txt':
            if cmake_owners is None:
                import cmake_inputs

                cmake_owners = cmake_inputs.Reading(repository.root, driver, repository=repository).mentions()
            owners = cmake_owners
        for path in re.findall(r'(?:tools|platform)/[A-Za-z0-9_./-]+\.py', lines):
            if (path not in GAME_ONLY or GAME_ONLY[path] == game) and game in owners.get(path, {game}):
                need(path, driver)
    while pending:
        path = pending.pop()
        if path in visited:
            continue
        visited.add(path)
        tree = ast.parse(repository.read(path), filename=path)
        env = {'__file__': '/' + path, 'game': game}
        # Resolve module constants before processing functions, without executing any source.
        for node in tree.body:
            if isinstance(node, (ast.Assign, ast.AnnAssign)):
                result = value(node.value, env)
                targets = node.targets if isinstance(node, ast.Assign) else [node.target]
                for target in targets:
                    if isinstance(target, ast.Name) and result is not None:
                        env[target.id] = result
                        if isinstance(result, list) and target.id in ('SOURCE_FILES', 'EXTRA_FILES', 'GENERATOR_FILES'):
                            for item in result:
                                if isinstance(item, str):
                                    candidate = pp.join(pp.dirname(path), item) if target.id == 'GENERATOR_FILES' else item
                                    need(candidate, '%s:%d input list' % (path, node.lineno))
        searches = ['/' + pp.dirname(path)]
        # Inserts under conditional/platform/function scopes are all considered, so host OS cannot hide an import.
        scoped_nodes = [(node, local) for nodes, local in scopes(tree, env) for node in nodes]
        aliases = {}
        for node, _ in scoped_nodes:
            if isinstance(node, ast.Import):
                aliases.update({a.asname: a.name for a in node.names if a.asname})
            elif isinstance(node, ast.ImportFrom) and node.module:
                aliases.update({a.asname or a.name: node.module + '.' + a.name for a in node.names})
        snapshots = path_snapshots(tree)
        for node, local in scoped_nodes:
            # sys.path.insert/append(d), sys.path.extend([...]), and sys.path[:0] = [...] (or sys.path += [...]).
            entries = None
            if isinstance(node, ast.Call) and qualified(node.func) in ('sys.path.insert', 'sys.path.append') and node.args:
                entries = [node.args[-1]]
            elif isinstance(node, ast.Call) and qualified(node.func) == 'sys.path.extend' and node.args:
                entries = node.args[0]
            elif isinstance(node, (ast.Assign, ast.AugAssign)) and any(
                    qualified(target.value if isinstance(target, ast.Subscript) else target) == 'sys.path'
                    for target in (node.targets if isinstance(node, ast.Assign) else [node.target])):
                entries = node.value
            # Putting back a snapshot (path_snapshots) adds nothing; any other write-back is walked, and refused below.
            if entries is None or path_snapshot_key(node) in snapshots:
                continue
            # Each element on its own: one dynamic entry never hides the known ones, and is itself refused.
            if isinstance(entries, (ast.List, ast.Tuple)):
                entries = entries.elts
            elif not isinstance(entries, list):
                entries = value(entries, local)
                entries = entries if isinstance(entries, list) else [None]
            for entry in entries:
                # Python's installed user-site directory is external to the repository, not an unknown local sys.path.
                if (isinstance(entry, ast.Call) and qualified(entry.func) == 'site.getusersitepackages' and
                        not entry.args and not entry.keywords):
                    continue
                directory = value(entry, local) if isinstance(entry, ast.AST) else entry
                if isinstance(directory, str):
                    searches.insert(0, directory)
                else:
                    unresolved.append('%s:%d' % (path, node.lineno))
        asserted = {id(child) for node, _ in scoped_nodes
                    if isinstance(node, ast.Assert) or (isinstance(node, ast.Call) and
                                                         qualified(node.func).rpartition('.')[2].startswith('assert'))
                    for child in ast.walk(node)}
        for node, local_env in scoped_nodes:
            if isinstance(node, ast.Import):
                names = [a.name for a in node.names]
            elif isinstance(node, ast.ImportFrom):
                prefix = node.module or ''
                local = searches
                if node.level:
                    base = '/' + pp.dirname(path)
                    for _ in range(node.level - 1):
                        base = pp.dirname(base)
                    local = [base]
                for name in [prefix] + [prefix + ('.' if prefix else '') + a.name for a in node.names]:
                    for imported in module_paths(name, local, files):
                        need(imported, '%s:%d import' % (path, node.lineno))
                continue
            elif isinstance(node, ast.Call) and qualified(node.func) in ('__import__', 'importlib.import_module') and node.args:
                name = value(node.args[0], local_env)
                names = [name] if isinstance(name, str) else []
            else:
                names = []
            for name in names:
                for imported in module_paths(name, searches, files):
                    need(imported, '%s:%d import' % (path, node.lineno))
            # Inspect reads, rather than path strings in assertions about deliberately excluded source files.
            argument = read_argument(node)
            loader = loaded_path(node, aliases)
            if loader is not None:
                argument = loader
            result = value(argument, local_env) if argument is not None else None
            if isinstance(result, str):
                if result.startswith('/'):
                    candidate = pp.normpath(result).lstrip('/')
                else:
                    sibling = pp.normpath(pp.join(pp.dirname(path), result))
                    candidate = result if result in files else sibling
                # A fixed .py loader/read is a dependency even when the file was removed from the source.
                if candidate in files or (candidate.endswith('.py') and (loader is not None or argument is not None)):
                    need(candidate, '%s:%d fixed path' % (path, getattr(node, 'lineno', 0)))
            if (isinstance(node, ast.Constant) and isinstance(node.value, str) and '\n' not in node.value
                    and id(node) not in asserted and node.value.endswith('.py') and '/' not in node.value):
                # Fixed sibling subprocess scripts and generator fingerprints (not names inside assertions).
                candidate = pp.join(pp.dirname(path), node.value)
                if candidate in files:
                    need(candidate, '%s:%d sibling script' % (path, node.lineno))
            directory = directory_prefix(node, local_env)
            if isinstance(directory, str) and directory.startswith('/'):
                candidate = pp.normpath(directory).lstrip('/')
                # Sound records live one level below records/. Do not lose them merely because the
                # final component is "sounds" (the generator selects its JSON by the player's hash).
                if any(part in ('records', 'fixtures', 'selection', 'tracks') for part in candidate.split('/')):
                    # An argparse default can name a fixed record rather than a directory.
                    if candidate in files and not candidate.endswith('.pyc'):
                        need(candidate, '%s:%d fixed record' % (path, getattr(node, 'lineno', 0)))
                    for child in files:
                        if child.startswith(candidate + '/') and not child.endswith('.pyc'):
                            need(child, '%s:%d fixed directory' % (path, getattr(node, 'lineno', 0)))
    missing = [{'path': p, 'required_by': required[p], 'absent_from_source': p not in files}
               for p in sorted(required) if p not in manifest or p not in files]
    # A sys.path entry the walk cannot resolve could hide any import, so the closure fails closed on it.
    missing += [{'path': where.rpartition(':')[0], 'required_by': where + ' sys.path entry the walk cannot resolve',
                 'absent_from_source': False} for where in sorted(set(unresolved))]
    return dict(game=game, missing=missing, python_modules=sorted(visited), required=sorted(required))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--root', type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument('--ref', help='read an exact Git revision, without changing that checkout')
    parser.add_argument('--game', choices=['undertale', 'deltarune'], required=True)
    parser.add_argument('--json', type=Path)
    args = parser.parse_args()
    try:
        repo = Repository(args.root, args.ref)
    except ValueError as exc:
        print('ERROR: ' + str(exc), file=sys.stderr)
        return 2
    manifest = 'tools/release/manifest-' + ('ut' if args.game == 'undertale' else 'dr') + '.txt'
    if manifest not in repo.files:
        message = 'no %s at %s' % (manifest, args.ref or 'the source checkout')
        if args.json:
            args.json.write_text(json.dumps(dict(game=args.game, error=message), indent=2) + '\n', encoding='utf-8')
        print('ERROR: ' + message, file=sys.stderr)
        return 2
    names = {line.strip() for line in repo.read(manifest).splitlines() if line.strip() and not line.startswith('#')}
    report = check(repo, names, args.game)
    if args.json:
        args.json.write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    for row in report['missing']:
        print('MISSING %s (%s)' % (row['path'], row['required_by']))
    print('%s: %d Python modules, %d required inputs, %d missing' %
          (args.game, len(report['python_modules']), len(report['required']), len(report['missing'])))
    return bool(report['missing'])


if __name__ == '__main__':
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    sys.exit(main())
