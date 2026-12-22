"""What the 3DS build's CMake files name, read as CMake reads them: each command with the if() branches around it,
the repository files its arguments name, the game each file is built for, and every OBJECT_DEPENDS argument.

platform/3ds/CMakeLists.txt and the files it include()s are the build's own statement of its inputs. A release
export uses them to decide which game a file belongs to (check_release.py: an export refuses a file CMake names for
the other game alone), and tools/release/test_source_manifest.py to check that every OBJECT_DEPENDS file is exported.
The reading is static: a branch's game comes from its CTRPORT_GAME tests, and any other condition may hold.

Variables are evaluated per game, in command order, as CMake does: an argument takes the values its variables hold
for that game where the command stands, never a later set(). A set() in a branch that tests anything but the game,
or in a loop, adds a possible value; one in the game's own branch (or in none) replaces it. A value the checker
cannot know (a variable written by list(), string(), file(), a function's output, a loop over unknown items, or read
inside a function or macro body) stays unknown, so an OBJECT_DEPENDS argument through it is refused rather than
guessed. A relative source argument names a file in CMAKE_CURRENT_SOURCE_DIR, as CMake reads it."""
from __future__ import annotations

import posixpath
import re
from collections import namedtuple
from pathlib import Path, PurePosixPath

ROOT = Path(__file__).resolve().parents[2]
CMAKE = 'platform/3ds/CMakeLists.txt'
GAMES = frozenset({'undertale', 'deltarune'})
# The build directory: OBJECT_DEPENDS files under it are made by the build, never exported.
GENERATED = '<build>'
BINARY_DIRS = ('CMAKE_CURRENT_BINARY_DIR', 'CMAKE_BINARY_DIR', 'PROJECT_BINARY_DIR')
# A variable's value that names the repository root (CMAKE_CURRENT_SOURCE_DIR is SOURCE_ROOT + 'platform/3ds'), so a
# path built from it is told apart from a relative argument.
SOURCE_ROOT = '<source>/'
# A value the checker cannot know; ('configured', NAME) is the value of a variable no set() has bound where it is
# read, so CMake reads its cache entry, which a configure-time -D can give any value.
UNKNOWN = ('unknown',)
VARIABLE = re.compile(r'\$\{(\w+)\}')
# Commands that set no variable their arguments name. Any other command may (list, string, file, math, get_*, a
# function's output argument): every bare word it passes is then a variable of unknown value.
READ_ONLY = frozenset({
    'message', 'add_executable', 'add_library', 'add_custom_command', 'add_custom_target', 'add_dependencies',
    'add_subdirectory', 'target_sources', 'target_link_libraries', 'target_link_options', 'target_compile_definitions',
    'target_compile_options', 'target_include_directories', 'set_property', 'set_source_files_properties',
    'set_target_properties', 'add_compile_definitions', 'add_definitions', 'add_compile_options', 'include_directories',
    'configure_file', 'install', 'project', 'cmake_minimum_required', 'enable_language', 'cmake_policy', 'return',
    'break', 'continue', 'endforeach', 'endwhile', 'endfunction', 'endmacro'})

# games: the games the command runs for; games_only: whether its branches test nothing but the game; guards: the
# branches around it as written, outermost first ('if(A)', 'elseif(B)', 'else()'), less comments; index: its place
# in Reading.commands.
Command = namedtuple('Command', 'path line name args games games_only guards index')
# kind: 'source', 'generated', 'configured', 'unclassified'; games: the games whose build reads the argument so.
Dependency = namedtuple('Dependency', 'kind value command games')


def commands(text):
    """(line, lower-case name, [arguments]) for each command of a CMake file. A quoted or bracket argument keeps its
    quotes or brackets; a parenthesis inside the arguments is an argument of its own."""
    out, i, line, n = [], 0, 1, len(text)

    def blank(i, line):
        while i < n:
            c = text[i]
            if c == '\n':
                line, i = line + 1, i + 1
            elif c in ' \t\r':
                i += 1
            elif c == '#':
                bracket = re.compile(r'#\[(=*)\[').match(text, i)
                end = text.index(']' + bracket.group(1) + ']', i) + len(bracket.group(1)) + 2 if bracket else \
                    (text.find('\n', i) if '\n' in text[i:] else n)
                line, i = line + text.count('\n', i, end), end
            else:
                break
        return i, line

    while True:
        i, line = blank(i, line)
        if i >= n:
            return out
        name = re.compile(r'[A-Za-z_]\w*\s*\(').match(text, i)
        if name is None:
            raise ValueError('CMake line %d: not a command: %r' % (line, text[i:i + 40]))
        start, i, depth, args = line, name.end(), 1, []
        while depth:
            i, line = blank(i, line)
            if i >= n:
                raise ValueError('CMake line %d: %s( is not closed' % (start, name.group(0)[:-1].strip()))
            c = text[i]
            if c in '()':
                depth += 1 if c == '(' else -1
                i += 1
                if depth:
                    args.append(c)
                continue
            bracket = re.compile(r'\[(=*)\[').match(text, i)
            if c == '"':
                j = i + 1
                while text[j] != '"':
                    j += 2 if text[j] == '\\' else 1
                end = j + 1
            elif bracket:
                end = text.index(']' + bracket.group(1) + ']', i) + len(bracket.group(1)) + 2
            else:
                end = i
                while end < n and text[end] not in ' \t\r\n()#"':
                    end += 2 if text[end] == '\\' else 1
            args.append(text[i:end])
            line, i = line + text.count('\n', i, end), end
        out.append((start, name.group(0)[:-1].strip().lower(), args))


def unquote(arg):
    return arg[1:-1] if len(arg) > 1 and arg[0] == arg[-1] == '"' else arg


def condition_games(args):
    """The games an if() condition allows: a CTRPORT_GAME STREQUAL test, its NOT, or an AND of tests one of which is
    one of those. Anything else allows both."""
    if 'OR' in args or '(' in args:
        return GAMES
    allowed = GAMES
    for term in ' '.join(args).split(' AND '):
        words = term.split()
        negated = words[:1] == ['NOT']
        words = words[1:] if negated else words
        if len(words) == 3 and words[0] in ('CTRPORT_GAME', '${CTRPORT_GAME}', '"${CTRPORT_GAME}"') and \
                words[1] == 'STREQUAL' and unquote(words[2]) in GAMES:
            game = {unquote(words[2])}
            allowed = allowed & (GAMES - game if negated else game)
    return frozenset(allowed)


def branch_games(stack):
    """The games a command runs for, from its enclosing branches: each entry is (this branch's condition or None for
    else(), the conditions of the branches before it in the same if())."""
    allowed = GAMES
    for condition, before in stack:
        if condition is not None:
            allowed = allowed & condition_games(condition)
        for earlier in before:
            games = condition_games(earlier)
            if games != GAMES and ' AND ' not in ' '.join(earlier):
                allowed = allowed - games
    return frozenset(allowed)


def games_only(stack):
    """Whether the enclosing branches test the game alone, so a command in them runs whatever any option says."""
    def game_test(args):
        return condition_games(args) != GAMES and ' AND ' not in ' '.join(args)
    return all((condition is None or game_test(condition)) and all(game_test(e) for e in before)
               for condition, before in stack)


class Reading:
    """Every command of a CMakeLists.txt and the files it include()s, with its games and, per game, the values its
    variables hold where it stands."""

    def __init__(self, root=ROOT, path=CMAKE, text=None, repository=None):
        """repository: read the CMake files through it (import_closure.Repository: .files and .read(name), a Git
        revision's tracked files) rather than from root's working tree."""
        self.root, self.cmake_dir, self.repository = Path(root), posixpath.dirname(path), repository
        self.commands = []
        # Per command: ({game: {variable: frozenset of values}}, the body it is in or None, its file). A value is a
        # string, UNKNOWN or ('configured', name); a dictionary is never changed once a command holds it.
        self._scopes = []
        self._env = {game: {} for game in GAMES}
        self._body = None  # 'function' or 'macro' while the walk is inside one's body
        self._path = path
        self._unknown = set()  # variables a function sets in its caller's scope, or a macro sets: unknown everywhere
        self._patterns = []  # names set through a variable (set(${out} ...)): any variable they match is unknown
        self._files = {}
        self._walk(path, text, [], False)

    def _exists(self, path):
        return path in self.repository.files if self.repository else (self.root / path).is_file()

    def _walk(self, path, text, outer, looped):
        if text is None:
            text = self.repository.read(path) if self.repository else (self.root / path).read_text(encoding='utf-8')
        stack, blocks, outer_path, self._path = [], [], self._path, path
        for line, name, args in commands(text):
            here = outer + stack
            if name == 'if':
                stack.append((args, []))
                continue
            if name in ('elseif', 'else') and stack:
                condition, before = stack[-1]
                stack[-1] = (args if name == 'elseif' else None, before + ([condition] if condition is not None else []))
                continue
            if name == 'endif' and stack:
                stack.pop()
                continue
            guards = tuple('else()' if condition is None
                           else '%s(%s)' % ('elseif' if before else 'if', ' '.join(condition))
                           for condition, before in here)
            command = Command(path, line, name, args, branch_games(here), games_only(here), guards, len(self.commands))
            self.commands.append(command)
            self._scopes.append((dict(self._env), self._body, path))
            in_loop = looped or any(block[0] in ('foreach', 'while') for block in blocks)
            if name == 'include' and args:
                targets = {t for game in command.games for t in self.resolve(unquote(args[0]), game, relative=True)}
                for target in sorted(t for t in targets if t):
                    if target != GENERATED and target.endswith('.cmake') and self._exists(target):
                        self._walk(target, None, here, in_loop)
            else:
                self._execute(command, blocks, command.games_only and not in_loop)
        self._path = outer_path

    def _execute(self, command, blocks, certain):
        """Apply what the command does to variables. certain: it runs whenever its game's build reaches it, so a value
        it sets replaces the old one; otherwise the old values stay possible."""
        name, args, games = command.name, command.args, command.games
        if name in ('function', 'macro') and args:
            blocks.append((name, self._env, self._body))
            # The body runs where it is called, with its arguments and that scope's variables: none is known here.
            self._env, self._body = {game: {} for game in GAMES}, name
        elif name in ('endfunction', 'endmacro') and blocks and blocks[-1][0] in ('function', 'macro'):
            _, self._env, self._body = blocks.pop()
        elif name == 'foreach' and args:
            blocks.append(('foreach', args[0], {game: self._env[game].get(args[0]) for game in GAMES}))
            for game in games:
                self._env[game] = dict(self._env[game], **{args[0]: self._loop_values(args[1:], game)})
        elif name == 'while':
            blocks.append(('while',))
        elif name in ('endforeach', 'endwhile') and blocks and blocks[-1][0] in ('foreach', 'while'):
            block = blocks.pop()
            if block[0] == 'foreach':
                for game, saved in block[2].items():
                    env = {k: v for k, v in self._env[game].items() if k != block[1]}
                    self._env[game] = env if saved is None else dict(env, **{block[1]: saved})
        elif name == 'set' and args:
            values = [a for a in args[1:] if a != 'PARENT_SCOPE']
            parent = len(values) < len(args) - 1
            cache = 'CACHE' in values
            values = values[:values.index('CACHE')] if cache else values
            for game in games:
                names = self._names(args[0], game, parent)
                for target in names:
                    if parent or self._body == 'macro':
                        # The caller's variable, wherever the body is called (at the top level, the parent directory's).
                        if self._body:
                            self._unknown.add(target)
                    elif cache or not values:
                        self._write(game, target, {('configured', target)}, certain and not cache)
                    else:
                        self._write(game, target, self._set_values(values, game), certain and len(names) == 1)
        elif name == 'unset' and args:
            for game in games:
                self._write(game, args[0], {('configured', args[0])}, certain)
        elif name == 'option' and args:
            for game in games:
                self._write(game, args[0], {('configured', args[0])}, False)
        elif name == 'get_filename_component' and len(args) >= 3 and re.fullmatch(r'\w+', args[0]):
            for game in games:
                self._write(game, args[0], self._path_component(args[1:], game), certain)
        elif name not in READ_ONLY:
            for arg in args:
                if re.fullmatch(r'[A-Za-z_]\w*', arg):
                    for game in games:
                        self._write(game, arg, {UNKNOWN}, certain)

    def _names(self, text, game, parent):
        """The variables set()'s name argument can be in the game. A name the checker cannot know leaves every
        variable it may match unknown: those its literal text allows, or any at all outside a function body. One a
        function or macro body takes wholly from an argument is the caller's bare word, unknown where it is called."""
        if re.fullmatch(r'\w+', text):
            return [text]
        values = self._expand(unquote(text), game, (self._env, self._body, self._path))
        if all(isinstance(v, str) and re.fullmatch(r'\w+', v) for v in values):
            return values
        literal = VARIABLE.split(unquote(text))[::2]
        local = self._body == 'function' and not parent  # the function's own variable
        from_argument = self._body and not any(literal)  # the caller passes the name as a bare word
        if not local and not from_argument:
            self._patterns.append(re.compile(r'\w*'.join(map(re.escape, literal))))
        return []

    def _path_component(self, args, game):
        """The values get_filename_component(VAR path mode [BASE_DIR dir]) gives VAR: DIRECTORY and NAME of any
        path, ABSOLUTE and REALPATH of a repository or build-directory path; anything else is UNKNOWN."""
        scope, mode = (self._env, self._body, self._path), args[1]
        base = self._expand(unquote(args[3]), game, scope) if args[2:3] == ['BASE_DIR'] and len(args) > 3 else \
            [SOURCE_ROOT + self.cmake_dir]
        out = set()
        for value in self._expand(unquote(args[0]), game, scope):
            if not isinstance(value, str) or mode not in ('DIRECTORY', 'NAME', 'ABSOLUTE', 'REALPATH'):
                out.add(UNKNOWN)
            elif mode in ('DIRECTORY', 'NAME'):
                out.add((posixpath.dirname if mode == 'DIRECTORY' else posixpath.basename)(value))
            else:
                for root in [''] if value.startswith(('<', '/')) or ':' in value else base:
                    full = (root + '/' + value if root else value) if isinstance(root, str) else ''
                    marker, normal = re.match(r'<\w+>', full), posixpath.normpath(full)
                    out.add(normal if marker and normal.startswith(marker.group(0)) else UNKNOWN)
        return out

    def _write(self, game, name, values, certain):
        if self._body == 'macro':
            self._unknown.add(name)
            return
        env = self._env[game]
        old = set() if certain else self._lookup(name, game, (self._env, self._body, self._path))
        self._env[game] = dict(env, **{name: frozenset(old) | frozenset(values)})

    def _set_values(self, values, game):
        """The values set(NAME values...) gives: its arguments' values joined as a list. One argument keeps a
        configured variable's name; in a longer list it is UNKNOWN."""
        scope, joined = (self._env, self._body, self._path), None
        for value in values:
            parts = self._expand(unquote(value), game, scope)
            joined = parts if joined is None else list(dict.fromkeys(
                a + ';' + b if isinstance(a, str) and isinstance(b, str) else UNKNOWN for a in joined for b in parts))
            if len(joined) > 64:
                return {UNKNOWN}
        return set(joined)

    def _loop_values(self, args, game):
        """The values foreach(VAR args...) gives VAR: its items, or UNKNOWN when they are not written out."""
        if args[:1] == ['RANGE'] or 'ZIP_LISTS' in args:
            return frozenset({UNKNOWN})
        scope, items = (self._env, self._body, self._path), []
        mode = 'ITEMS' if args[:1] != ['IN'] else None
        for arg in args[1:] if args[:1] == ['IN'] else args:
            if arg in ('LISTS', 'ITEMS') and args[:1] == ['IN']:
                mode = arg
                continue
            text = '${%s}' % arg if mode == 'LISTS' else unquote(arg)
            for value in self._expand(text, game, scope):
                items += value.split(';') if isinstance(value, str) else [UNKNOWN]
        return frozenset(items or [UNKNOWN])

    def _lookup(self, name, game, scope):
        env, body, path = scope
        if name in BINARY_DIRS:
            return {GENERATED}
        if name == 'CMAKE_CURRENT_SOURCE_DIR':
            return {SOURCE_ROOT + self.cmake_dir}
        if name in ('CMAKE_CURRENT_LIST_DIR', 'CMAKE_CURRENT_FUNCTION_LIST_DIR'):
            return {SOURCE_ROOT + posixpath.dirname(path)}
        if name == 'CMAKE_CURRENT_LIST_FILE':
            return {SOURCE_ROOT + path}
        if name == 'CTRPORT_GAME':
            return {game}
        if name in self._unknown or any(pattern.fullmatch(name) for pattern in self._patterns):
            return {UNKNOWN}
        found = env[game].get(name)
        if found is not None:
            return found
        return {UNKNOWN} if body or name.startswith('CMAKE_') else {('configured', name)}

    def _expand(self, text, game, scope):
        """Every value text takes in the game: strings, UNKNOWN, or ('configured', NAME) when text is ${NAME} alone and
        no set() has bound NAME. A configured variable inside other text makes that value UNKNOWN."""
        out, todo, steps = [], [text], 0
        while todo:
            item, steps = todo.pop(), steps + 1
            found = VARIABLE.search(item)
            if found is None or steps > 256 or len(out) + len(todo) > 64:
                out.append(item if found is None else UNKNOWN)
                continue
            for value in self._lookup(found.group(1), game, scope):
                if isinstance(value, str):
                    todo.append(item[:found.start()] + value + item[found.end():])
                else:
                    out.append(value if found.span() == (0, len(item)) else UNKNOWN)
        return list(dict.fromkeys(out))

    def _scope(self, command):
        return (self._env, self._body, self._path) if command is None else self._scopes[command.index]

    def expand(self, text, game, command):
        """The string values text takes in the game where the command stands; when one cannot be known, text itself
        stands for it, unexpanded."""
        values = self._expand(text, game, self._scope(command))
        known = [v for v in values if isinstance(v, str)]
        return known + ([text] if len(known) < len(values) else [])

    def _path_of(self, item, relative):
        if item.startswith(GENERATED):
            return GENERATED
        if item.startswith(SOURCE_ROOT):
            item = item[len(SOURCE_ROOT):]
        elif relative and item and not item.startswith('/') and ':' not in item:
            item = self.cmake_dir + '/' + item
        else:
            return None
        if '$' in item or '<' in item or '>' in item:
            return None
        item = posixpath.normpath(item)
        return None if item == '..' or item.startswith(('../', '/')) else item

    def resolve(self, text, game, command=None, relative=False):
        """The repository paths text names in the game where the command stands (None: where the walk stands), one
        per value and list item: a normalised path, GENERATED for one under the build directory, or None for a value
        the checker cannot know, a configure-time input, or a path outside the repository. relative: an argument
        that is not an absolute path names one in CMAKE_CURRENT_SOURCE_DIR, as a source argument does."""
        out = []
        for value in self._expand(text, game, self._scope(command)):
            for item in value.split(';') if isinstance(value, str) else [None]:
                target = None if item is None else self._path_of(item, relative)
                if item != '' and target not in out:
                    out.append(target)
        return out

    def _is_file(self, path):
        if path not in self._files:
            self._files[path] = self._exists(path)
        return self._files[path]

    def mentions(self):
        """{repository path: the games whose commands name it} for every argument with a variable, but a
        condition's or message()'s, that resolves to a repository path, whether or not the file exists."""
        found = {}
        for command in self.commands:
            if command.name == 'message':
                continue
            for arg in command.args:
                if VARIABLE.search(arg):
                    for game in command.games:
                        for target in self.resolve(unquote(arg), game, command):
                            if target and target != GENERATED:
                                found[target] = found.get(target, frozenset()) | {game}
        return found

    def named_files(self):
        """{repository file: games} for every existing repository file a command's argument names, except the
        removals (list(REMOVE_ITEM ...), list(FILTER ... EXCLUDE ...)), the conditions and message(); file(GLOB ...)
        names its matches, less those a removal takes out for a game whatever any other option says."""
        named, globbed, removals, filters = {}, {}, [], []

        def paths(command, args):
            for arg in args:
                for game in command.games:
                    for target in self.resolve(unquote(arg), game, command, relative=True):
                        if target and target != GENERATED:
                            yield target, game

        for command in self.commands:
            args = command.args
            if command.name == 'list' and args[:1] == ['REMOVE_ITEM']:
                removals += [(target, game) for target, game in paths(command, args[2:]) if command.games_only]
            elif command.name == 'list' and args[:1] == ['FILTER']:
                if args[2:4] == ['EXCLUDE', 'REGEX'] and len(args) == 5 and command.games_only:
                    filters.append((unquote(args[4]).replace('\\\\', '\\'), command.games))
            elif command.name == 'file' and args[:1] == ['GLOB']:
                for pattern, game in paths(command, args[2:]):
                    if self.repository:
                        matches = (p for p in self.repository.files
                                   if PurePosixPath('/' + p).match('/' + pattern))
                    else:
                        matches = (p.relative_to(self.root).as_posix() for p in self.root.glob(pattern)
                                   if p.is_file())
                    for rel in matches:
                        globbed[rel] = globbed.get(rel, frozenset()) | {game}
            elif command.name != 'message':
                for target, game in paths(command, args):
                    if self._is_file(target):
                        named[target] = named.get(target, frozenset()) | {game}
        for rel, games in globbed.items():
            games = games - {game for target, game in removals if target == rel}
            games = games.difference(*[g for pattern, g in filters if re.search(pattern, '/' + rel)])
            if games:
                named[rel] = named.get(rel, frozenset()) | games
        return named

    def object_depends(self):
        """Dependency(kind, value, command, games) for every OBJECT_DEPENDS argument, evaluated for each game where
        the command stands: 'source' (a repository path, which may be missing), 'generated' (under the build
        directory), 'configured' (a variable no set() has bound there: a -D input, its name the value) or
        'unclassified' (anything else: a relative path, a generator expression, a value the checker cannot know)."""
        found = []
        for command in self.commands:
            if command.name not in ('set_property', 'set_source_files_properties') or \
                    'OBJECT_DEPENDS' not in command.args:
                continue
            at = command.args.index('OBJECT_DEPENDS') + 1
            values = command.args[at:] if command.name == 'set_property' else command.args[at:at + 1]
            games = {}
            for game in sorted(command.games):
                for arg in values:
                    for key in self._dependencies(unquote(arg), game, command):
                        games.setdefault(key, set()).add(game)
            found += [Dependency(kind, value, command, frozenset(g)) for (kind, value), g in games.items()]
        return found

    def _dependencies(self, text, game, command):
        out = []
        for value in self._expand(text, game, self._scope(command)):
            if value == UNKNOWN:
                out.append(('unclassified', text))
            elif not isinstance(value, str):
                out.append(('configured', value[1]))
            else:
                for item in value.split(';'):
                    target = self._path_of(item, False) if item else ''
                    if target == GENERATED:
                        out.append(('generated', text))
                    elif target is None or (target and not re.fullmatch(r'[\w./+-]+', target)):
                        out.append(('unclassified', text))
                    elif target:
                        out.append(('source', target))
        return out


def include_dirs(reading, game):
    """The include directories CMake gives the game's compiles, as repository directories."""
    found = []
    for command in reading.commands:
        if command.name in ('include_directories', 'target_include_directories') and game in command.games:
            for arg in command.args:
                for target in reading.resolve(unquote(arg), game, command, relative=True):
                    if target and target != GENERATED and (reading.root / target).is_dir() and target not in found:
                        found.append(target)
    return found


C_SUFFIXES = ('.c', '.h', '.inc', '.s', '.S')
DEFINING = {'target_compile_definitions', 'add_compile_definitions', 'add_definitions', 'add_compile_options',
            'target_compile_options'}


def macro_games(reading):
    """{C macro: the games CMake defines it for}: COMPILE_DEFINITIONS properties, the *_compile_definitions
    commands, and -D in compile options, each value read for each game where its command stands (GAME_WAD_DEFINE:
    one variable set in each game's branch)."""
    found = {}
    for command in reading.commands:
        args = command.args
        if command.name in ('set_property', 'set_source_files_properties') and 'COMPILE_DEFINITIONS' in args:
            at = args.index('COMPILE_DEFINITIONS') + 1
            values = args[at:] if command.name == 'set_property' else args[at:at + 1]
        elif command.name in DEFINING:
            values = args[1:] if command.name.startswith('target_') else args
        else:
            continue
        for value in values:
            for game in command.games:
                for text in reading.expand(unquote(value), game, command):
                    for part in text.split(';'):
                        if command.name.endswith('_options') or command.name == 'add_definitions':
                            part = part[2:] if part.startswith('-D') else ''
                        macro = re.match(r'([A-Za-z_]\w*)(?:=|$)', part)
                        if macro and macro.group(1) not in ('PRIVATE', 'PUBLIC', 'INTERFACE'):
                            found[macro.group(1)] = found.get(macro.group(1), frozenset()) | {game}
    return found


def required_macros(condition, kind):
    """Macros a preprocessor branch needs defined: #ifdef X, or the defined(X) terms of an #if/#elif that is an AND
    of terms. Any || makes the branch need none."""
    if kind == 'ifdef':
        return {condition.split()[0]} if condition.split() else set()
    if kind not in ('if', 'elif') or '||' in condition:
        return set()
    found = set()
    for term in condition.split('&&'):
        term = term.strip()
        while term.startswith('(') and term.endswith(')'):
            term = term[1:-1].strip()
        test = re.fullmatch(r'defined\s*\(?\s*([A-Za-z_]\w*)\s*\)?', term)
        if test:
            found.add(test.group(1))
    return found


def quoted_includes(text):
    """(included name, the macros its enclosing preprocessor branches need) for each quoted #include."""
    stack, out = [], []
    for line in re.sub(r'\\\r?\n', ' ', text).splitlines():
        directive = re.match(r'\s*#\s*(\w+)\s*(.*)', line)
        if directive is None:
            continue
        kind, rest = directive.group(1), re.sub(r'/[/*].*$', '', directive.group(2)).strip()
        if kind in ('if', 'ifdef', 'ifndef'):
            stack.append(required_macros(rest, kind))
        elif kind in ('elif', 'else') and stack:
            stack[-1] = required_macros(rest, kind)
        elif kind == 'endif' and stack:
            stack.pop()
        elif kind == 'include':
            name = re.match(r'"([^"]+)"', rest)
            if name:
                out.append((name.group(1), set().union(*stack)))
    return out


def other_game_macros(reading, game):
    """The C macros CMake defines for the other game alone and no engine or platform source #defines: a preprocessor
    branch that needs one never compiles in the game's build."""
    defined = set()
    for folder in ('engine', 'platform'):
        for path in (reading.root / folder).rglob('*'):
            if path.suffix in C_SUFFIXES and path.is_file():
                defined.update(re.findall(r'^\s*#\s*define\s+([A-Za-z_]\w*)',
                                          path.read_text(encoding='utf-8', errors='replace'), re.M))
    return {macro for macro, games in macro_games(reading).items() if game not in games and macro not in defined}


def game_inputs(reading, game, named=None):
    """The files the game's build may read: those CMake names for it, and every file a quoted #include in one of
    them names, resolved as the compiler does (from the including file's folder, then include_dirs). An include
    counts under any preprocessor condition (a release option may take it) except one that needs an
    other_game_macros macro."""
    named = reading.named_files() if named is None else named
    other = other_game_macros(reading, game)
    dirs = include_dirs(reading, game)
    todo = [name for name, games in named.items() if game in games]
    seen = set(todo)
    while todo:
        name = todo.pop()
        if not name.endswith(C_SUFFIXES):
            continue
        for include, needs in quoted_includes((reading.root / name).read_text(encoding='utf-8', errors='replace')):
            if needs & other:
                continue
            for folder in [posixpath.dirname(name)] + dirs:
                path = posixpath.normpath(folder + '/' + include)
                if (reading.root / path).is_file():
                    if path not in seen:
                        seen.add(path)
                        todo.append(path)
                    break
    return seen


def foreign(names, game, root=ROOT):
    """The members of a game's export that the other game's build may read (game_inputs: named by CMake, or
    #included) and the game's own build never does: sorted."""
    reading = Reading(root)
    named = reading.named_files()
    inputs = game_inputs(reading, game, named)
    other = set().union(*(game_inputs(reading, g, named) for g in GAMES - {game}))
    return sorted(name for name in names if name in other and name not in inputs)
