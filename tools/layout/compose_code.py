"""What the builder reads of the game's own code and layout: the values a declaration tells it to derive, and whether
a scene's code can read the image (the "Derived values" and "Readers" of the declaration format).

A declaration never states a game number. Where a port needs one that is the game's own (the rows the battle box rests
at), it names the objects and the script, and the builder works the number out of the player's data.win here, at build
time. Nothing read here is written anywhere but into the pack built from that same data.

Two sources give the same facts: a data.win (Facts.from_data_win: bytecode 15 and 16, the versions UNDERTALE ships
with) and plain lists (Facts.from_dict: the tests' made-up code, written in the small assembly `assemble` reads).

The code is read by an abstract run (Fn.run): every instruction's stack before it, with the whole numbers and the
variables on it that are known, over every path, with the branches a bound variable decides taken one way only. What
a derivation cannot follow it refuses (Cannot); it never guesses.
"""
import functools
import hashlib
import os
import re
import struct
from fractions import Fraction

import compose_texels

SCOPES = {-1: 'self', -2: 'other', -3: 'all', -4: 'noone', -5: 'global', -6: 'builtin', -7: 'local', -15: 'arg'}
RELS = {1: '<', 2: '<=', 3: '==', 4: '!=', 5: '>=', 6: '>'}
OTHER = ('other',)   # a bound value that is none of the numbers the code compares it with


# The functions a game's code sets its texture filter with.
FILTER_SETTERS = {'texture_set_interpolation', 'texture_set_interpolation_ext', 'gpu_set_texfilter', 'gpu_set_texfilter_ext'}


class Cannot(ValueError):
    """The data does not yield what a derivation asks for."""


def K(v):
    return ('k', v)


def truth(v):
    """A known value as a GML condition (true when over 0.5), or None."""
    if v is None or v[0] != 'k' or v[1] is None or v[1] is OTHER:
        return None
    return v[1] > 0.5


def compare(rel, a, b):
    if a is None or b is None or a[0] != 'k' or b[0] != 'k' or a[1] is None or b[1] is None:
        return None
    if a[1] is OTHER or b[1] is OTHER:
        if a[1] is OTHER and b[1] is OTHER:
            return None
        return K(0) if rel == '==' else K(1) if rel == '!=' else None
    x, y = a[1], b[1]
    return K(int({'<': x < y, '<=': x <= y, '==': x == y, '!=': x != y, '>=': x >= y, '>': x > y}[rel]))


class Fn:
    """One code entry as a list of instructions (tuples; a branch's target is an instruction's index, len(ins) for
    the end):
        ('k', n)             push a number (None: a constant that is no number, a string)
        ('get', scope, name) push a variable; scope 'self', 'global', 'other', 'local', 'arg', 'builtin' or an
                             object's index
        ('geta', name)       pop an index and an instance, push that array element
        ('gets', name)       pop an instance, push its variable
        ('set', scope, name) pop a value into a variable
        ('seta', name)       pop an index, an instance and a value (the value pushed first): an array element
        ('seti', name)       the same with the value pushed last (a compound assignment)
        ('sets', name)       pop an instance and a value
        ('call', name, n)    pop n arguments (the first one on top), push the result
        ('cmp', rel)  ('bin', name)  ('un', name)  ('conv',)  ('dup', n)  ('popz',)
        ('bf', t)  ('bt', t)  ('b', t)  ('pushenv', t)  ('popenv', t or None)  ('ret',)  ('exit',)  ('nop',)
    `addr`: where each instruction is in the entry's bytecode, in bytes from its start (the tests' made-up code:
    eight bytes an instruction).
    `texts`: {instruction index: text} for a ('k', None) that pushes a string whose text the reader has (the decoder:
    the data's STRG; the tests' code: k "text"). Only run(texts=True) shows it.
    """

    def __init__(self, ins, addr=None, texts=None):
        self.ins = list(ins)
        self.addr = list(addr) if addr is not None else [8 * i for i in range(len(self.ins))]
        self.texts = dict(texts or {})

    @functools.cached_property
    def store_names(self):
        """Syntactic filter over this entry's fixed instructions, including unreachable writes.
        Only stores(run(...)) can tell which writes are reached, their scope and their values."""
        return frozenset(ins[-1] for ins in self.ins if ins[0] in ('set', 'sets', 'seta', 'seti'))

    def run(self, bind=None, texts=False):
        """The stack before each instruction (None where the run never comes), with `bind` {(scope, name): number or
        OTHER} read as those values. A value is ('k', n), ('var', scope, name), ('elem', scope, name, index or None)
        or None (not known). `texts`: a string whose text the Fn has is pushed as ('k', None, text) (two paths that
        meet with different texts give None); without it every reader sees ('k', None), as before."""
        bind = bind or {}
        n = len(self.ins)
        before = [None] * (n + 1)
        work = [(0, [])]
        before[0] = []
        while work:
            i, stack = work.pop()
            while i < n:
                after, nexts = self._step(i, list(stack), bind, texts)
                go = None
                for j, t in enumerate(nexts):
                    if not 0 <= t <= n:
                        raise Cannot('a branch leaves the code')
                    if before[t] is None:
                        before[t] = list(after)
                        if j == 0 and go is None:
                            go = t
                        else:
                            work.append((t, list(after)))
                    else:
                        if len(before[t]) != len(after):
                            raise Cannot('two paths meet with different stacks')
                        merged = [a if a == b else None for a, b in zip(before[t], after)]
                        if merged != before[t]:
                            before[t] = merged
                            work.append((t, list(merged)))
                if go is None:
                    break
                i, stack = go, after
        return before

    def _step(self, i, s, bind, texts):
        ins = self.ins[i]
        op = ins[0]

        def pop(count=1):
            if len(s) < count:
                raise Cannot('the code pops an empty stack')
            out = s[len(s) - count:]
            del s[len(s) - count:]
            return out

        nexts = [i + 1]
        if op == 'k':
            s.append(('k', None, self.texts[i]) if texts and i in self.texts else K(ins[1]))
        elif op == 'get':
            key = (ins[1], ins[2])
            s.append(K(bind[key]) if key in bind else ('var', ins[1], ins[2]))
        elif op == 'geta':
            inst, index = pop(2)
            s.append(('elem', _scope(inst), ins[1], index[1] if index is not None and index[0] == 'k' else None))
        elif op == 'gets':
            inst, = pop()
            s.append(('var', _scope(inst), ins[1]))
        elif op == 'set':
            pop()
        elif op in ('seta', 'seti'):
            pop(3)
        elif op == 'sets':
            pop(2)
        elif op == 'call':
            pop(ins[2])
            s.append(None)
        elif op == 'cmp':
            a, b = pop(2)
            s.append(compare(ins[1], a, b))
        elif op == 'bin':
            a, b = pop(2)
            # 0 AND anything is 0. Nothing else is folded: a number here is never worked out, only read.
            zero = any(v is not None and v[0] == 'k' and v[1] == 0 for v in (a, b))
            s.append(K(0) if ins[1] == 'and' and zero else None)
        elif op == 'un':
            pop()
            s.append(None)
        elif op == 'conv':
            pass
        elif op == 'dup':
            s.extend(pop(ins[1]) * 2)
        elif op == 'popz':
            pop()
        elif op in ('bf', 'bt'):
            c = truth(pop()[0])
            if c is None:
                nexts = [i + 1, ins[1]]
            else:
                nexts = [ins[1]] if c == (op == 'bt') else [i + 1]
        elif op == 'b':
            nexts = [ins[1]]
        elif op == 'pushenv':
            pop()
            nexts = [i + 1, ins[1]]
        elif op == 'popenv':
            nexts = [i + 1] if ins[1] is None else [i + 1, ins[1]]
        elif op == 'ret':
            pop()
            nexts = []
        elif op == 'exit':
            nexts = []
        elif op != 'nop':
            raise Cannot('an instruction this builder does not read (%r)' % (op,))
        return s, nexts

    # --- what a run shows ---
    def stores(self, before):
        """Every reached write of a variable: (instruction, scope, name, index, value). index: None for a plain
        variable, a number for a known array element, '?' for an element the run cannot name. scope: None when the
        instance is not known."""
        out = []
        for i, ins in enumerate(self.ins):
            s = before[i]
            if s is None:
                continue
            if ins[0] == 'set':
                out.append((i, ins[1], ins[2], None, s[-1]))
            elif ins[0] == 'sets':
                out.append((i, _scope(s[-1]), ins[1], None, s[-2]))
            elif ins[0] in ('seta', 'seti'):
                value, inst, index = (s[-3], s[-2], s[-1]) if ins[0] == 'seta' else (s[-1], s[-3], s[-2])
                known = index is not None and index[0] == 'k' and isinstance(index[1], int)
                out.append((i, _scope(inst), ins[1], index[1] if known else '?', value if ins[0] == 'seta' else None))
        return out

    def calls(self, before):
        """Every reached call: (instruction, name, the arguments' values, first argument first)."""
        out = []
        for i, ins in enumerate(self.ins):
            if ins[0] == 'call' and before[i] is not None:
                out.append((i, ins[1], list(reversed(before[i][len(before[i]) - ins[2]:])) if ins[2] else []))
        return out


def _scope(inst):
    if inst is None or inst[0] != 'k' or not isinstance(inst[1], int):
        return None
    return SCOPES.get(inst[1], inst[1])


def assemble(lines):
    """A Fn from lines such as "get global sel", "k 3", "k text" (a string the reader has no text for), 'k "name"' (a
    string whose text it has), "cmp ==", "bf done", "seta box", "done:" (the tests' code)."""
    labels, body = {}, []
    for line in lines:
        line = line.strip()
        if line.endswith(':'):
            labels[line[:-1]] = len(body)
        elif line:
            body.append(line.split())
    ins, texts = [], {}
    for w in body:
        op = w[0]
        if op == 'k' and w[1].startswith('"'):
            texts[len(ins)] = w[1].strip('"')
            ins.append(('k', None))
        elif op == 'k':
            ins.append(('k', None if w[1] == 'text' else float(w[1]) if '.' in w[1] else int(w[1])))
        elif op == 'get':
            ins.append(('get', int(w[1]) if w[1].lstrip('-').isdigit() else w[1], w[2]))
        elif op == 'set':
            ins.append(('set', int(w[1]) if w[1].lstrip('-').isdigit() else w[1], w[2]))
        elif op in ('geta', 'gets', 'seta', 'seti', 'sets', 'cmp', 'bin', 'un'):
            ins.append((op, w[1]))
        elif op == 'call':
            ins.append(('call', w[1], int(w[2])))
        elif op == 'dup':
            ins.append(('dup', int(w[1]) if len(w) > 1 else 1))
        elif op in ('bf', 'bt', 'b', 'pushenv'):
            ins.append((op, labels[w[1]]))
        elif op == 'popenv':
            ins.append((op, labels[w[1]] if len(w) > 1 else None))
        elif op in ('conv', 'popz', 'ret', 'exit', 'nop'):
            ins.append((op,))
        else:
            raise ValueError('bad line %r' % ' '.join(w))
    return Fn(ins, texts=texts)


class Facts:
    """A game's code and layout as the derivations read them.
        code      {entry name: Fn, or None for an entry the reader could not follow}
        events    per object index: [(event type, subtype, entry name)]
        scripts   script names by index
        sprite    per object index: its sprite's (height, origin y), or None
        views     per room index: (views on, [(x, y, w, h, followed object or -1) for each view that is on],
                  room width, room height)
        placed    per room index: the object indices the room itself places
        persistent  the object indices whose instances outlive a room
        room_code   per room index: [(entry name, the placed object it runs for, or None for the room's own)]
        timelines   how many timelines the game has (their moments are code no object's events list)
        room_keeps  per room index: whether the room keeps its instances between visits
        sprite_of   per object index: its own sprite's index, or -1
        texels      a sprite index's frames (compose_texels.py; it raises compose_texels.Unread), or None: this data
                    gives no texels
        filtered    the game's option draws textures filtered (linear) and none of its code can turn that off
        entry_ids   {entry name: its index among the data's code entries} (the number the running game knows it by)
        native      an entry's name -> the name of the native body the port's builder binds it to on some console, or
                    None (an entry that runs as native code moves no call address: call_sites)
        ambiguous   the entry names that more than one of the data's code entries has (`code` and `entry_ids` hold
                    one of them: nothing is derived from such an entry's calls, site_set)
        room_shows  per room index: (the indices of the backgrounds it shows at its start, how many tiles it places):
                    what the runner draws there with no instance (no_instance_draws)
        version     the game's GameMaker (major, minor) (GEN8)
        depth       per object index: its depth (OBJT), or None: this data gives none (covered_read)
        visible     per object index: whether it is visible (OBJT)
        placed_at   per room index: [(x, y)] of each instance the room places, in the order of `placed`, or None: this
                    data gives none (covered_read)
        sprite_box  per sprite index: (width, height, origin x, origin y) (SPRT), None for a sprite it has not, or
                    None: this data gives none (covered_read)
    """

    def __init__(self, code, events, scripts, sprite, views, placed, persistent=(), room_code=None, timelines=0, room_keeps=None,
                 sprite_of=None, texels=None, filtered=False, entry_ids=None, native=None, ambiguous=(), frame_items=None,
                 room_shows=None, version=(1, 0), depth=None, visible=None, placed_at=None, sprite_box=None):
        self.code, self.events, self.scripts, self.sprite, self.views, self.placed = code, events, scripts, sprite, views, placed
        self.entry_ids = dict(entry_ids) if entry_ids is not None else {name: i for i, name in enumerate(code)}
        self.native = native if native is not None else (lambda entry: None)
        self.ambiguous = frozenset(ambiguous)
        self.persistent, self.timelines = list(persistent), timelines
        self.room_code = room_code if room_code is not None else [[] for _ in placed]
        self.room_keeps = room_keeps if room_keeps is not None else [False] * len(placed)
        self.room_shows = room_shows if room_shows is not None else [((), 0)] * len(placed)
        self.version = tuple(version)
        self.sprite_of = sprite_of if sprite_of is not None else [-1] * len(events)
        self.texels, self.filtered, self.frame_items = texels, filtered, frame_items
        self.depth = list(depth) if depth is not None else None
        self.visible = list(visible) if visible is not None else [True] * len(events)
        self.placed_at, self.sprite_box = placed_at, sprite_box
        self._summaries, self._var_stores, self._frames, self._gets = {}, {}, {}, {}

    def frames(self, sprite):
        """The sprite's frames (compose_texels.py), read once."""
        if self.texels is None:
            raise Cannot('this data gives no texels')
        if sprite not in self._frames:
            try:
                self._frames[sprite] = self.texels(sprite)
            except compose_texels.Unread as e:
                self._frames[sprite] = Cannot(str(e))
        if isinstance(self._frames[sprite], Cannot):
            raise self._frames[sprite]
        return self._frames[sprite]

    def fn(self, entry):
        if entry not in self.code:
            raise Cannot('the data has no code entry %s' % entry)
        if callable(self.code[entry]):
            self.code[entry] = self.code[entry]()
        if self.code[entry] is None:
            raise Cannot('the code entry %s is in a form this builder does not read' % entry)
        return self.code[entry]

    @classmethod
    def from_dict(cls, d, objects, rooms, sprites=()):
        """The tests' facts: {"code": {entry: [lines], or null for code in a form the builder does not read},
        "events": {object: [[type, subtype, entry]]}, "scripts": [...],
        "sprites": {object: [height, origin y]}, "views": {room: [[x, y, w, h]...]}, "placed": {room: [objects]},
        "persistent": [objects], "room_code": {room: [[entry, object or null]]}, "timelines": n,
        "sprite_of": {object: its sprite's name}, "texels": {sprite: [frame]} (compose_texels.from_lists),
        "filter": "linear" (the game's option, and no code of it turns it off), "native": {entry: the native body
        the port binds it to}, "ambiguous": [entry names the data has more than once], "backgrounds": {room: [the
        indices of the backgrounds it shows at its start]}, "tiles": {room: how many tiles it places}, "version":
        [major, minor], "depth": {object: depth}, "visible": {object: false}, "placed_at": {room: [[x, y] of each
        placed instance]}, "sprite_box": {sprite: [width, height, origin x, origin y]}}. A game with none of them is a
        game with no code: nothing in it can read the image. A code entry's index is its place in "code"."""
        obj = {n: i for i, n in reversed(list(enumerate(objects)))}
        room = {n: i for i, n in reversed(list(enumerate(rooms)))}
        events = [[] for _ in objects]
        for name, evs in d.get('events', {}).items():
            events[obj[name]] = [tuple(e) for e in evs]
        sprite = [None] * len(objects)
        for name, hs in d.get('sprites', {}).items():
            sprite[obj[name]] = tuple(hs)
        views = [None] * len(rooms)
        for name, vs in d.get('views', {}).items():
            views[room[name]] = (True, [tuple(v) + (-1,) * (5 - len(v)) for v in vs], 0, 0)
        placed = [[] for _ in rooms]
        for name, os_ in d.get('placed', {}).items():
            placed[room[name]] = [obj[o] for o in os_]
        room_code = [[] for _ in rooms]
        for name, entries in d.get('room_code', {}).items():
            room_code[room[name]] = [(e, None if o is None else obj[o]) for e, o in entries]
        room_shows = [((), 0)] * len(rooms)
        for name in set(d.get('backgrounds', {})) | set(d.get('tiles', {})):
            room_shows[room[name]] = (tuple(d.get('backgrounds', {}).get(name, ())), int(d.get('tiles', {}).get(name, 0)))
        number = {n: i for i, n in reversed(list(enumerate(sprites)))}
        sprite_of = [-1] * len(objects)
        for name, s in d.get('sprite_of', {}).items():
            sprite_of[obj[name]] = number[s]
        lists = {number[n]: f for n, f in d.get('texels', {}).items()}

        def texels(index):
            if index not in lists:
                raise compose_texels.Unread('the made-up game gives sprite %d no texels' % index)
            return compose_texels.from_lists(lists[index])

        return cls({k: None if v is None else assemble(v) for k, v in d.get('code', {}).items()}, events, list(d.get('scripts', [])), sprite, views, placed,
                   [obj[o] for o in d.get('persistent', [])], room_code, int(d.get('timelines', 0)),
                   sprite_of=sprite_of, texels=texels, filtered=d.get('filter') == 'linear',
                   native=dict(d.get('native', {})).get, ambiguous=d.get('ambiguous', ()), room_shows=room_shows,
                   version=d.get('version', (1, 0)),
                   depth=[d['depth'].get(n, 0) for n in objects] if 'depth' in d else None,
                   visible=[d.get('visible', {}).get(n, True) for n in objects],
                   placed_at=[[tuple(xy) for xy in d['placed_at'].get(name, [])] for name in rooms] if 'placed_at' in d else None,
                   sprite_box=[tuple(d['sprite_box'][s]) if s in d['sprite_box'] else None for s in sprites]
                   if 'sprite_box' in d else None)

    @classmethod
    def from_data_win(cls, path):
        """From a data.win, or None when its code is not bytecode 15 or 16 (nothing is derived from such data)."""
        import sys
        here = os.path.dirname(os.path.abspath(__file__))
        aot = os.path.join(here, '..', 'aot')
        if aot not in sys.path:
            sys.path.insert(0, aot)
        import gmlaot as g
        try:
            dw = g.DataWin(path)
        except (SystemExit, KeyError, struct.error, IndexError):
            return None
        if dw.wad not in (15, 16):
            return None
        # The G255 timing proof binds the bytes we parse, before operand resolution rewrites the CODE chunk.
        digest = hashlib.sha256(dw.data).hexdigest() if dw.wad == 16 else None
        dw.patch_operands()
        d = dw.data

        def table(chunk):
            start, size = dw.chunks.get(chunk, (0, 0))
            if not size:
                return []
            return struct.unpack_from('<%dI' % dw.u32(start), d, start + 4)

        def later(e):
            def decode():
                try:
                    return _decode(g, dw, e)
                except (Cannot, g.Reject, struct.error, IndexError, KeyError):
                    return None
            return decode

        code, by_index, entry_of, ambiguous = {}, [], {}, set()
        for e in dw.code:
            by_index.append(None if e is None else e['name'])
            if e is not None:
                if e['name'] in code:
                    ambiguous.add(e['name'])   # (an event's code is found by its name from here on: the last one's)
                code[e['name']] = later(e)   # an entry is read when a derivation first asks for it
                entry_of[e['name']] = e

        def native(name):
            """The native body gmlaot binds the entry to on some console, or None. It is the generator's own answer,
            and the union of its answers over every --target, so one pack is safe on either model. The forms by
            which the generator makes an entry's table function a wrapper around a native body (aotu_<k>: the
            `variant` of its generate_function) are each asked: UTF_NATIVE through utflames_native, under each
            target; UTW_NATIVE by the entry's digest as the generator takes it (whether the operands then match is
            not asked: a body of that table is native on some build); the pinwheel's event scope by the entry's
            name (weirdshd.EVENTS; whether a build turns it on is not asked). So is every other table of the
            generator's named *_NATIVE that binds an entry by its digest (BOARD_NATIVE: a native call inside the
            generated function). tools/compose/test_review3.py holds the generator to these forms: one more is a
            failing test, not an entry the builder calls its own. What a build binds at run time is the port's to
            know (compose.h, "Which call of an event drew")."""
            e = entry_of.get(name)
            if e is None:
                return None
            try:
                import weirdshd
                if name in getattr(weirdshd, 'EVENTS', ()):
                    return 'CtrPinwheel_event'
            except ImportError:
                pass   # (a generator without that form)
            blob = bytes(d[e['abs']:e['abs'] + e['length']])
            try:
                f = g.Function(dw, e, blob)
                end = max(ins.next for addr, ins in f.instrs.items() if addr in f.depth)
                digest = g.fnv1a64(blob[e['offset']:end])
                for table in sorted(n for n in dir(g) if NATIVE_TABLE.fullmatch(n) and isinstance(getattr(g, n), dict)):
                    if digest in getattr(g, table):
                        return 'UtFlowey_pipeDraw' if table == 'UTW_NATIVE' else 'a body of %s' % table
            except (g.Reject, struct.error, IndexError, KeyError, ValueError):
                pass   # (an entry the generator does not take has no body bound by its digest)
            if dw.wad != 16 or not hasattr(g, 'utflames_native'):
                return None
            was = getattr(g, 'BOARD_TARGET', None)
            try:
                for target in [None] + sorted(set(getattr(g, 'UTF_NATIVE_TARGET', {}).values()) | set(TARGETS) | set(getattr(g, 'TARGET_BUDGET_MB', ()))):
                    if hasattr(g, 'BOARD_TARGET'):
                        g.BOARD_TARGET = target
                    try:
                        got = g.utflames_native(dw, blob, e, 0)
                    except (g.Reject, struct.error, IndexError, KeyError):
                        got = None
                    if got is not None:
                        return got[1]
            finally:
                if hasattr(g, 'BOARD_TARGET'):
                    g.BOARD_TARGET = was
            return None
        if not code:
            return None   # no bytecode at all (a natively compiled game): its code is somewhere this cannot read

        def entry(code_id):
            return by_index[code_id] if 0 <= code_id < len(by_index) else None

        events, sprite, persistent, sprite_of, depth, visible = [], [], [], [], [], []
        sprites = table('SPRT')
        for number, p in enumerate(table('OBJT')):
            if dw.u32(p + 20):
                persistent.append(number)
            index = dw.i32(p + 4)
            visible.append(bool(dw.u32(p + 8)))
            depth.append(dw.i32(p + 16))
            sprite_of.append(index if 0 <= index < len(sprites) and sprites[index] else -1)
            sprite.append((dw.u32(sprites[index] + 8), dw.i32(sprites[index] + 52)) if 0 <= index < len(sprites) and sprites[index] else None)
            at = p + 68 + (12 if dw.wad > 8 else 0) + 8 * dw.i32(p + 64)
            evs = []
            for kind, lp in enumerate(struct.unpack_from('<%dI' % dw.u32(at), d, at + 4)):
                for ep in struct.unpack_from('<%dI' % dw.u32(lp), d, lp + 4):
                    for ap in struct.unpack_from('<%dI' % dw.u32(ep + 4), d, ep + 8):
                        # An action with no code entry of the data's (a code id it does not have, or an action
                        # that is not code) is kept under a name no entry has: the scan cannot follow it, and says so.
                        cid = dw.i32(ap + 32)
                        evs.append((kind, dw.u32(ep), entry(cid) or 'code %d' % cid))
            events.append(evs)
        scripts = []
        for p in table('SCPT'):
            scripts.append(dw.string(dw.u32(p)) if p else None)
        views, placed, placed_at, room_code, room_keeps, room_shows = [], [], [], [], [], []
        for p in table('ROOM'):
            on = bool(dw.u32(p + 36) & 1)
            vp, op = dw.u32(p + 44), dw.u32(p + 48)
            vs = []
            for v in struct.unpack_from('<%dI' % dw.u32(vp), d, vp + 4):
                if dw.u32(v):
                    vs.append(struct.unpack_from('<4i', d, v + 4) + (dw.i32(v + 52),))
            views.append((on, vs, dw.u32(p + 8), dw.u32(p + 12)))
            instances = struct.unpack_from('<%dI' % dw.u32(op), d, op + 4)
            placed.append([dw.i32(o + 8) for o in instances])
            placed_at.append([(dw.i32(o), dw.i32(o + 4)) for o in instances])
            # A code id the data does not have is kept as a name no entry has: the scan cannot follow it, and says so.
            own = [(dw.i32(p + 32), None)] + [(dw.i32(o + 16), dw.i32(o + 8)) for o in instances]
            room_code.append([(entry(c) or 'code %d' % c, o) for c, o in own if c >= 0])
            room_keeps.append(bool(dw.u32(p + 20)))
            # The backgrounds it shows at its start (each one's first word: enabled) and its tiles: drawn with no instance.
            bp, tp = dw.u32(p + 40), dw.u32(p + 52)
            backgrounds = struct.unpack_from('<%dI' % dw.u32(bp), d, bp + 4)
            room_shows.append((tuple(i for i, b in enumerate(backgrounds) if dw.u32(b)), dw.u32(tp)))
        start, size = dw.chunks.get('TMLN', (0, 0))
        timelines = dw.u32(start) if size else 0
        # The filter the game draws its textures with: the options chunk's "interpolate pixels" (where the runner
        # takes its first filter from; a list of flags in a 1.x game, a bit of a word in a later one), unless some
        # code of the game can set it (then the call's own filter is the caller's to say: ComposeOperands.quad).
        start, size = dw.chunks.get('OPTN', (0, 0))
        on = False
        if size >= 16:
            on = bool(dw.u32(start + 8) & 2) if dw.u32(start) == 0x80000000 else bool(dw.u32(start + 4))
        sets = any(f['name'] in FILTER_SETTERS for f in dw.funcs)
        pages = []

        def texture_pages():
            if not pages:
                pages.append(compose_texels.Pages(dw))
            return pages[0]

        gen8 = dw.chunks['GEN8'][0]
        facts = cls(code, events, scripts, sprite, views, placed, persistent, room_code, timelines, room_keeps,
                    sprite_of=sprite_of, texels=lambda i: texture_pages().frames(i), filtered=on and not sets,
                    entry_ids={name: i for i, name in enumerate(by_index) if name is not None}, native=native,
                    ambiguous=ambiguous, frame_items=lambda i: texture_pages().frame_items(i), room_shows=room_shows,
                    version=(dw.u32(gen8 + 44), dw.u32(gen8 + 48)), depth=depth, visible=visible, placed_at=placed_at,
                    sprite_box=[(dw.u32(p + 4), dw.u32(p + 8), dw.i32(p + 48), dw.i32(p + 52)) if p else None
                                for p in sprites])
        facts._source_digest = digest
        return facts


def _decode(g, dw, e):
    """A code entry's Fn. The stack shape is gmlaot's own analysis (the generator's): a Dup's slots come from it, and
    an instruction it leaves to the interpreter makes the entry one this reader does not follow."""
    blob = bytes(dw.data[e['abs']:e['abs'] + e['length']])
    f = g.Function(dw, e, blob)
    if f.stubs or e.get('offset'):
        raise Cannot('not followed')
    at, addr = {}, 0
    raw = []
    while addr < len(blob):
        ins = f.decode(addr)
        at[addr] = len(raw)
        raw.append(ins)
        addr = ins.next
    at[len(blob)] = len(raw)
    out, texts = [], {}
    for ins in raw:
        op, t1 = ins.op, ins.t1
        if op == g.OP_PUSHI or (op == g.OP_PUSH and t1 == g.T_INT16):
            out.append(('k', ins.inst))
        elif op == g.OP_PUSH and t1 != g.T_VAR:
            if t1 == g.T_INT32:
                out.append(('k', struct.unpack_from('<i', blob, ins.addr + 4)[0]))
            elif t1 == g.T_INT64:
                out.append(('k', struct.unpack_from('<q', blob, ins.addr + 4)[0]))
            elif t1 == g.T_DOUBLE:
                out.append(('k', struct.unpack_from('<d', blob, ins.addr + 4)[0]))
            elif t1 == g.T_FLOAT:
                out.append(('k', struct.unpack_from('<f', blob, ins.addr + 4)[0]))
            else:
                text = dw.strg(ins.extra) if t1 == g.T_STRING and ins.extra is not None else None
                if text is not None:
                    texts[len(out)] = text.decode('utf-8', 'replace')
                out.append(('k', None))
        elif op in (g.OP_PUSH, g.OP_PUSHLOC, g.OP_PUSHGLB, g.OP_PUSHBLTN, g.OP_POP):
            name = dw.vars[ins.var_index()]['name']
            vt = ins.var_type()
            push = op != g.OP_POP
            if op == g.OP_POP and t1 == g.T_INT16:
                raise Cannot('not followed')
            if vt == g.VT_ARRAY:
                out.append(('geta', name) if push else ('seta' if t1 == g.T_VAR else 'seti', name))
            elif vt == g.VT_STACKTOP:
                out.append(('gets' if push else 'sets', name))
            elif vt == g.VT_NORMAL:
                out.append(('get' if push else 'set', SCOPES.get(ins.inst, ins.inst), name))
            else:
                raise Cannot('not followed')
        elif op == g.OP_CALL:
            out.append(('call', dw.funcs[ins.extra]['name'], ins.word & 0xFFFF))
        elif op == g.OP_CMP:
            out.append(('cmp', RELS.get((ins.word >> 8) & 0xFF, '?')))
        elif op in g.BINARY:
            out.append(('bin', {g.OP_AND: 'and', g.OP_OR: 'or', g.OP_ADD: 'add', g.OP_SUB: 'sub'}.get(op, 'math')))
        elif op in (g.OP_NEG, g.OP_NOT):
            out.append(('un', 'not' if op == g.OP_NOT else 'neg'))
        elif op == g.OP_CONV:
            out.append(('conv',))
        elif op == g.OP_DUP:
            out.append(('dup', f.dup_slots[ins.addr]) if ins.addr in f.dup_slots else ('nop',))
        elif op == g.OP_POPZ:
            out.append(('popz',))
        elif op in (g.OP_B, g.OP_BT, g.OP_BF, g.OP_PUSHENV):
            out.append(({g.OP_B: 'b', g.OP_BT: 'bt', g.OP_BF: 'bf', g.OP_PUSHENV: 'pushenv'}[op], at[ins.target()]))
        elif op == g.OP_POPENV:
            out.append(('popenv', None if (ins.word & 0x00FFFFFF) == 0xF00000 else at[ins.target()]))
        elif op == g.OP_RET:
            out.append(('ret',))
        elif op == g.OP_EXIT:
            out.append(('exit',))
        elif op == g.OP_BREAK:
            out.append(('nop',))
        else:
            raise Cannot('not followed')
    fn = Fn(out, [ins.addr for ins in raw], texts)
    before = fn.run()
    for addr, depth in f.depth.items():   # the two analyses agree on every stack, or the entry is not followed
        got = before[at[addr]]
        if got is None or len(got) != depth:
            raise Cannot('not followed')
    return fn


# ===[ Derivations ]===

ROWS = 240
# Builtins a table script may call on the way: they run no game code and write no game variable.
PURE = {'round', 'floor', 'ceil', 'abs', 'sign', 'min', 'max', 'sqrt', 'sqr', 'instance_exists', 'instance_number'}
# Writing one of these moves the rows an instance's sprite covers away from "y, less the sprite's origin".
SHAPE = {'image_yscale', 'sprite_index', 'image_angle'}


def _events(facts, lookup, obj):
    """The code of an object's events, its parents' included (a child runs a parent's event it does not replace)."""
    out = []
    for o in lookup.ancestors(obj):
        out.extend(entry for _, _, entry in facts.events[o])
    return [(entry, facts.fn(entry)) for entry in dict.fromkeys(out)]


def settles_on(facts, lookup, obj, name):
    """The one global array element (array, index) the object's own events copy into its y."""
    found = set()
    for entry, fn in _events(facts, lookup, obj):
        for _, scope, var, index, value in fn.stores(fn.run()):
            if scope not in ('self', None) or index is not None:
                continue
            if var in SHAPE:
                raise Cannot('%s writes its %s (%s): its rows are not its y and its sprite alone' % (name, var, entry))
            if var == 'y' and value is not None and value[0] == 'elem':
                if value[1] != 'global' or not isinstance(value[3], int):
                    raise Cannot('%s takes its y from an array element the builder cannot name (%s)' % (name, entry))
                found.add((value[2], value[3]))
    if len(found) != 1:
        raise Cannot('%s: its events copy %d global array elements into its y; the builder needs exactly one' % (name, len(found)))
    return found.pop()


def rest_value(facts, lookup, table, rest, rest_name):
    """(selector, value): the one global the table script compares with whole numbers that the rest object's own
    events set to a whole number, and that number."""
    tested = set()
    before = table.run()
    for i, ins in enumerate(table.ins):
        if ins[0] == 'cmp' and before[i] is not None:
            a, b = before[i][-2:]
            for x, y in ((a, b), (b, a)):
                if x is not None and x[0] == 'var' and x[1] == 'global' and y is not None and y[0] == 'k' and isinstance(y[1], int):
                    tested.add(x[2])
    values = {}
    for entry, fn in _events(facts, lookup, rest):
        for _, scope, var, index, value in fn.stores(fn.run()):
            if var in tested and scope in ('global', None):
                whole = scope == 'global' and index is None and value is not None and value[0] == 'k' and isinstance(value[1], int)
                values.setdefault(var, set()).add(value[1] if whole else None)
    if len(values) != 1:
        raise Cannot('%s sets %d of the globals the table script tests; the builder needs exactly one' % (rest_name, len(values)))
    selector, vs = values.popitem()
    if len(vs) != 1 or None in vs:
        raise Cannot('%s sets %s to more than one value, or to a value the builder cannot read' % (rest_name, selector))
    return selector, vs.pop()


def table_value(facts, table, table_name, selector, value, elements):
    """What the table script leaves in each (array, index) of `elements` when the selector holds `value`: every reached
    write of the element must be the same one write of a number."""
    before = table.run({('global', selector): value})
    stores = table.stores(before)
    for _, name, _args in table.calls(before):
        if name not in PURE:
            raise Cannot('%s calls %s on the way: the builder does not follow what that leaves in the table' % (table_name, name))
    arrays = {a for a, _ in elements}
    out = {}
    for _, scope, var, index, v in stores:
        if var == selector and scope in ('global', None):
            raise Cannot('%s changes its own selector' % table_name)
        if var not in arrays:
            continue
        if scope != 'global' or index == '?' or index is None:
            raise Cannot('%s writes %s in a way the builder cannot follow' % (table_name, var))
        if (var, index) in elements:
            if (var, index) in out or v is None or v[0] != 'k' or not isinstance(v[1], (int, float)):
                raise Cannot('%s: %s[%d] is not written once, as a number, for this selector value' % (table_name, var, index))
            out[(var, index)] = v[1]
    for e in elements:
        if e not in out:
            raise Cannot('%s does not write %s[%d] for this selector value' % (table_name, e[0], e[1]))
    return out


def view_of(facts, room, room_name):
    """(view y, view height) of the room's one view, in room units."""
    if facts.views[room] is None:
        raise Cannot('the data gives no view for %s' % room_name)
    on, views, _width, height = facts.views[room]
    if not on or not views:
        if not height:
            raise Cannot('the data gives no view for %s' % room_name)
        return 0, height
    if len(views) != 1 or views[0][4] >= 0 or views[0][3] <= 0:
        raise Cannot('%s has more than one view, or a view that follows an object: its rows are not one fixed scale' % room_name)
    return views[0][1], views[0][3]


def centre_lift(facts, lookup, room, top, bottom, table, rest, label):
    """The arena lift that puts the rows from `top`'s first to `bottom`'s last, as they rest, in the middle of a
    panel's 240 rows, and those rows. All arguments are indices but `table` (a script's name); `label(index)` names an
    object."""
    if facts is None:
        raise Cannot('the data\'s code is not in a form this builder reads (bytecode 15 or 16)')
    for o in (top, bottom):
        if facts.sprite[o] is None:
            raise Cannot('%s has no sprite: the builder cannot tell its rows' % label(o))
    script = facts.fn('gml_Script_' + table)
    elements = [settles_on(facts, lookup, o, label(o)) for o in (top, bottom)]
    selector, value = rest_value(facts, lookup, script, rest, label(rest))
    ys = table_value(facts, script, table, selector, value, set(elements))
    view_y, view_h = view_of(facts, room, 'the scene\'s room')
    cy = Fraction(view_h, ROWS)
    row0 = (Fraction(ys[elements[0]]) - facts.sprite[top][1] - view_y) / cy
    row1 = (Fraction(ys[elements[1]]) - facts.sprite[bottom][1] + facts.sprite[bottom][0] - view_y) / cy
    if not 0 <= row0 < row1 <= ROWS:
        raise Cannot('the rest rows the data gives (%s to %s) are not rows of the image, top first' % (row0, row1))
    lift = row0 - (ROWS - (row1 - row0)) / 2
    if lift.denominator != 1:
        raise Cannot('the rest rows the data gives (%s to %s) have no whole-row centre' % (row0, row1))
    return int(lift), (row0, row1)


# ===[ The pixel-read scan ]===
#
# Whether a scene's own code can read the application image: the question a "no readers" plan rests on. A scene is a
# room, and for a battle room one value of the group variable. The scan is a closure: it starts from what the scene
# can hold (the objects its room places, the room's and those instances' creation code, every persistent object),
# and follows every event of each object (its parents' included), every script those call and every object those
# create, with the group variable read as the scene's group so that only the scene's own branch of a group table is
# entered. Code that sets the group variable to another number is followed under that number too. What it cannot
# follow it reports (unresolved), and the caller reads that as "may read": it never guesses.

# A call of one of these reads pixels of a surface or of the screen.
READ_CALL = re.compile(r'getpixel|^surface_copy|^surface_save|^screen_save|^buffer_get_surface$|_from_surface$|_from_screen')
# The application surface handed to one of these is only measured.
SIZES = {'surface_get_width', 'surface_get_height', 'surface_exists'}
# A draw of the application surface in one of these events of an object is the game's own present (Pre-Draw and
# Post-Draw draw to the display, after the image is finished): the port's present stands in for it. It is no read.
PRESENT = {(8, 76), (8, 77)}
# The object argument of each call that makes an instance.
CREATES = {'instance_create': 2, 'instance_change': 0, 'action_create_object': 0, 'action_create_object_motion': 0,
           'action_change_object': 0, 'instance_create_depth': 3, 'instance_create_layer': 3}
# The calls that make the instance that calls them another object's. It keeps its id and every value stored in it.
CHANGES = ('instance_change', 'action_change_object')
# Code the scan cannot see into, or state it cannot follow by name.
OPAQUE = re.compile(r'^execute_|^object_event_add$|^variable_instance_set$|^variable_global_set$|^asset_get_index$|'
                    r'^room_instance_add$|^event_perform_object$|^action_create_object_random$|^timeline_|^action_execute_script$')
APP = 'application_surface'
# What makes the runner draw with no instance running (ctr_m0b.inc then passes COMPOSE_NO_OBJECT, and the composer
# gives the draw the scene's default): a call or a store of these in code the scene reaches (engine/src/runner.c:
# Particles_drawSystem for a particle system or an effect, drawGMS1Backgrounds for a shown background, the legacy tile
# runs for an added tile, a GMS2 room layer's elements) ...
NO_INSTANCE_CALL = re.compile(r'^part_|^effect_create_|^tile_add$|^layer_|^__background_set')
NO_INSTANCE_STORE = {'background_visible'}
# ... and anywhere in the game: a call that changes another room's backgrounds or tiles before it is entered, and the
# mouse cursor's sprite, which Runner_drawGUI draws every frame once it is set (it outlives the room).
NO_INSTANCE_WORLD_CALL = {'room_set_background', 'room_tile_add', 'room_tile_add_ext'}
NO_INSTANCE_WORLD_STORE = {'cursor_sprite'}


class Summary:
    """One code entry under one binding: reads (what reads the image there), creates ([('k', object) or ('var', scope,
    name, inside a with)]), scripts (entries it calls), unresolved (what the scan cannot follow), group_values (what
    it sets the bound variable to: numbers, or ('var', scope, name, inside a with)), unowned (what it does that makes
    the runner draw with no instance: NO_INSTANCE_CALL, NO_INSTANCE_STORE)."""

    def __init__(self):
        self.reads, self.creates, self.scripts, self.unresolved, self.group_values = [], [], [], [], []
        self.unowned = []


def _withs(fn):
    """Per instruction: whether it is inside a with block (its self is another instance)."""
    inside = [False] * (len(fn.ins) + 1)
    for i, ins in enumerate(fn.ins):
        if ins[0] == 'pushenv':
            for j in range(i + 1, min(ins[1], len(fn.ins)) + 1):
                inside[j] = True
    return inside


def _with_targets(fn, before):
    """Per instruction: False outside any with block; inside one, the object index the innermost block names
    (`with (an object)`: its instances and its children's), or True when the run cannot name one (an instance held in
    a variable, `other`, `all`, a number that is no object's)."""
    out = [False] * (len(fn.ins) + 1)
    for i, ins in enumerate(fn.ins):
        if ins[0] == 'pushenv':
            t = before[i][-1] if before[i] else None
            target = t[1] if t is not None and t[0] == 'k' and isinstance(t[1], int) and t[1] >= 0 else True
            for j in range(i + 1, min(ins[1], len(fn.ins)) + 1):
                out[j] = target   # a block opened later inside this one is the innermost there: it writes last
    return out


def own_calls(facts, entries):
    """((name, arguments) of every call the entries reach as the instance itself, [what could not be read]): their
    own code and the scripts it calls by name, outside any with block (inside one, `self` is another instance)."""
    scripts = {s for s in facts.scripts if s}
    todo, seen, out, lost = list(entries), set(), [], []
    while todo:
        entry = todo.pop()
        if entry in seen:
            continue
        seen.add(entry)
        try:
            fn = facts.fn(entry)
            before = fn.run()
        except Cannot as e:
            lost.append('%s: %s' % (entry, e))
            continue
        inside = _withs(fn)
        for i, name, args in fn.calls(before):
            if inside[i]:
                continue
            if name in scripts:
                todo.append('gml_Script_' + name)
            out.append((name, args))
    return out, lost


# ===[ Which call of an event drew ]===
# The builtins a draw can come from. The engine's own list is the tests' (tools/compose/test_review3.py reads its
# registrations): every builtin with "draw" in its name is one of the two below, and every builtin whose own body
# hands the renderer a draw is the second.
STATE = re.compile(r'^draw_(get|set)_|^draw_enable_|^application_surface_draw_enable$|^layer_force_draw_depth$|'
                   r'^layer_is_draw_depth_forced$|^part_system_automatic_draw$')
LEADS = re.compile(r'^(action_)?draw_|^mp_grid_draw$|^part_system_drawit$|^physics_particle_draw(_ext)?$|^vertex_submit(_ext)?$|'
                   r'^video_draw$')
# ... of which a row's "site" can name those that are one placed draw: a clear is no placed draw, and a primitive
# is several calls' (its vertices and its end).
NOT_ONE = re.compile(r'^draw_clear|^draw_primitive_|^draw_vertex')
# A call that runs another event: its draws are that event's own (their sites are calls of its code).
EVENT_CALLS = re.compile(r'^event_(inherited|user|perform|perform_object)$|^action_inherited$')
# A script named by a number (one builtin of the engine under two names).
SCRIPT_CALLS = ('script_execute', 'action_execute_script')
# Calls an instance's event can run inside of, before they return: a Create or a Destroy event (an instance made,
# changed, copied or destroyed).
MAKES = re.compile(r'^instance_(create|create_depth|create_layer|change|copy|destroy)$|^position_(change|destroy)$|'
                   r'^action_(create_object|create_object_motion|create_object_random|change_object|kill_object|kill_position)$')
# Code the data does not hold: what it draws, and for whom, no reading of the data can say.
HIDDEN = re.compile(r'^execute_|^object_event_add$')
DRAW_EVENT = (8, 0)
NATIVE_TABLE = re.compile(r'[A-Z]+_NATIVE')   # a table of the generator's that binds entries to native code (Facts.native)
TARGETS = ('n3ds', 'o3ds')                    # the generator's --target names: a pack is for both
CALL_BYTES = 8   # a call instruction: its word and the function it names


def leads(name):
    """Whether a call of the builtin can put a draw on the image: a draw, a clear, each call of a primitive."""
    return LEADS.search(name) is not None and STATE.search(name) is None


def _script_names(facts):
    if '_script_names' not in facts.__dict__:
        facts._script_names = frozenset(s for s in facts.scripts if s)
    return facts._script_names


def _callee(facts, ins, state):
    """What a reached call runs: ('script', name) for a script called by its name, or by a number the code gives
    where the call stands; ('builtin', name); (None, name) for a script named by a number the builder cannot give."""
    name = ins[1]
    if name in SCRIPT_CALLS:
        v = state[-1] if ins[2] and state else None   # (the first argument is on top)
        if (v is not None and v[0] == 'k' and isinstance(v[1], int) and not isinstance(v[1], bool)
                and 0 <= v[1] < len(facts.scripts) and facts.scripts[v[1]]):
            return 'script', facts.scripts[v[1]]
        return None, name
    return ('script' if name in _script_names(facts) else 'builtin'), name


def script_draws(facts):
    """The scripts a call of which can lead to a draw of the calling instance: one whose code reaches, outside every
    with block, a draw, a script named by a number the builder cannot give, or another such script. A script the
    builder cannot read is one."""
    if '_script_draws' not in facts.__dict__:
        draws, calls = set(), {}
        for s in _script_names(facts):
            calls[s] = set()
            try:
                fn = facts.fn('gml_Script_' + s)
                before = fn.run()
            except Cannot:
                draws.add(s)
                continue
            inside = _withs(fn)
            for i, ins in enumerate(fn.ins):
                if ins[0] != 'call' or before[i] is None or inside[i]:
                    continue
                kind, name = _callee(facts, ins, before[i])
                if kind == 'script':
                    calls[s].add(name)
                elif kind is None or leads(name):
                    draws.add(s)
        grew = True
        while grew:
            grew = False
            for s, cs in calls.items():
                if s not in draws and cs & draws:
                    draws.add(s)
                    grew = True
        facts._script_draws = frozenset(draws)
    return facts._script_draws


def _leading(facts, entry):
    """An entry's reached calls: ([the offset after each one that can lead to a draw outside every with block: a
    draw of the instance the entry runs for], [the target of each such one inside a with block: an object's index,
    or -1 for a block whose instances the builder cannot name: a draw of another instance], the names of all of
    them). Cannot: an entry the builder does not read."""
    memo = facts.__dict__.setdefault('_leading', {})
    if entry not in memo:
        fn = facts.fn(entry)
        before = fn.run()
        targets, draws = _with_targets(fn, before), script_draws(facts)
        own, under, names = [], [], set()
        for i, ins in enumerate(fn.ins):
            if ins[0] != 'call' or before[i] is None:
                continue
            names.add(ins[1])
            kind, name = _callee(facts, ins, before[i])
            if kind is None or (name in draws if kind == 'script' else leads(name)):
                if targets[i] is False:
                    own.append(fn.addr[i] + CALL_BYTES)
                else:
                    under.append(-1 if targets[i] is True else targets[i])   # (True is 1 to a dict: object 1)
        memo[entry] = (tuple(own), tuple(under), frozenset(names))
    return memo[entry]


def _site_world(facts):
    """What the whole game's code says of draws that are no call of the drawn instance's own events. A dict:
        lost     entries the builder does not read (anything could be in one), sorted
        under    {with target (an object's index, or -1: not known): an entry that draws inside such a block}
        perform  an entry that runs an event of an object the code names on the calling instance, or None
        hidden   an entry that runs code the data does not hold, or None
        loose    an entry that is no object's event and no script (a room's or a placed instance's creation code, a
                 timeline's moment) and draws as the instance it runs for, or None"""
    if '_site_world_memo' not in facts.__dict__:
        lost, under, perform, hidden, loose = [], {}, None, None, None
        events = {entry for evs in facts.events for _k, _s, entry in evs}
        scripts = {'gml_Script_' + s for s in _script_names(facts)}
        for entry in sorted(facts.code):
            try:
                own, inside, names = _leading(facts, entry)
            except Cannot:
                lost.append(entry)
                continue
            for target in inside:
                under.setdefault(target, entry)
            if 'event_perform_object' in names:
                perform = perform or entry
            if any(HIDDEN.search(n) for n in names):
                hidden = hidden or entry
            if own and entry not in events and entry not in scripts:
                loose = loose or entry
        facts._site_world_memo = dict(lost=lost, under=under, perform=perform, hidden=hidden, loose=loose)
    return facts._site_world_memo


def _one_name(facts, entry):
    if entry in facts.ambiguous:
        raise Cannot('the data has more than one code entry named %s: the builder reads an entry by its name, and '
                     'cannot say which one an event runs' % entry)
    if entry not in facts.entry_ids:
        raise Cannot('the data has no code entry %s' % entry)


def site_set(facts, ancestors, obj, label=str):
    """Every call that can lead to a draw of an instance of `obj`: sorted [(the entry's index in the data, the offset
    after the call)]. They are the calls, outside every with block, of a draw builtin or of a script that draws
    (script_draws), in every event of the object and of its parents (`ancestors(obj)`: itself first; a parent's
    event a child replaces still runs for the child through event_inherited, so every one is read). The draws of an
    event that an event runs are that event's own calls: they are in the list by their own entry.
    The list is all of them only when nothing else in the game can draw such an instance, and the object is refused
    (Cannot, with why) when the builder cannot show that:
      - an entry of the object's that the data does not have, that is one of several of its name, or that the
        builder does not read; one that draws and runs as a native body on some console (no call address moves);
      - any entry of the game the builder does not read, or that runs code the data does not hold;
      - a draw inside a with block, anywhere in the game, whose instances can be the object's (the block names the
        object or a parent of it, or names nothing the builder can give);
      - an event of an object the code names run on the calling instance (event_perform_object), anywhere;
      - code that is no object's event and no script, and draws as the instance it runs for;
      - an instance that can be changed into the object (it finishes the event of the object it was)."""
    if facts.ambiguous:
        _one_name(facts, sorted(facts.ambiguous)[0])
    line = list(ancestors(obj))
    rows = set()
    for entry in dict.fromkeys(entry for o in line for _k, _s, entry in facts.events[o]):
        _one_name(facts, entry)
        own = _leading(facts, entry)[0]
        if own and facts.native(entry) is not None:
            raise Cannot('%s runs as a native body on a console (%s) and draws: no call address moves there, so its '
                         'draws have no call' % (entry, facts.native(entry)))
        rows |= {(facts.entry_ids[entry], at) for at in own}
    world = _site_world(facts)
    if world['lost']:
        raise Cannot('the builder cannot read %s%s: it cannot say that nothing there draws for another instance'
                     % (world['lost'][0], ' and %d more entries' % (len(world['lost']) - 1) if len(world['lost']) > 1 else ''))
    if world['hidden'] is not None:
        raise Cannot('%s runs code the data does not hold: the builder cannot say what it draws' % world['hidden'])
    if world['perform'] is not None:
        raise Cannot('%s runs an event of an object it names on the calling instance (event_perform_object): any '
                     'object\'s event could draw this one' % world['perform'])
    if world['loose'] is not None:
        raise Cannot('%s is no object\'s event and no script, and draws: the builder cannot say whose draw that is'
                     % world['loose'])
    for target in sorted(world['under']):
        if target < 0 or target in line:
            raise Cannot('%s draws inside a with block %s: a draw of this object that is no call of its own events'
                         % (world['under'][target], 'whose instances the builder cannot name' if target < 0
                            else 'of %s' % label(target)))
    changed = changed_into(facts)
    if changed is None or obj in changed:
        raise Cannot('an instance can be changed into %s (instance_change): it finishes the event of the object it was, '
                     'and those draws are no call of this object\'s events' % ('an object the builder cannot name'
                                                                               if changed is None else label(obj)))
    return sorted(rows)


def call_sites(facts, entries, name, nth=None):
    """Where an object's Draw event calls `name`: [(the entry's index in the data, the offset in the entry's bytecode
    of the instruction after the call: what the running game's instruction position is while the call runs)], for
    its every call or for its nth one (from 1, in the code's order). `entries`: the
    object's Draw entries (its own, or its nearest parent's that has the event).
    A draw's site is the call IN THE EVENT'S OWN CODE that leads to it: the draw builtin itself, or the script
    called there that draws (through whatever scripts that one calls). Refused (Cannot), each with why: no Draw
    event (the engine's default draw has no call), an event of several entries, one of several of its name or one
    this builder does not read, an entry the port runs as a native body (no call address moves there), a name that
    is neither one placed draw nor a script that draws (through the code a call of it reaches), a script whose code
    has a with block, runs a script by number, runs another event (that event's draws are its own), makes, changes
    or destroys an instance (its event runs inside the call) or runs code the data does not hold, no such call, a
    call the code never reaches, and a call inside a with block (another instance draws there)."""
    if not isinstance(name, str) or not name or (nth is not None and (isinstance(nth, bool) or not isinstance(nth, int) or nth < 1)):
        raise Cannot('bad site (a function\'s name, and "nth": which of its calls, from 1)')
    if not entries:
        raise Cannot('the object has no Draw event: the engine\'s own draw of an instance has no call')
    if len(entries) != 1:
        raise Cannot('the object\'s Draw event is %d code entries' % len(entries))
    entry = entries[0]
    bound = facts.native(entry)
    if bound is not None:
        raise Cannot('%s runs as a native body on a console (%s): no call address moves there, so its calls cannot be '
                     'told apart' % (entry, bound))
    _one_name(facts, entry)
    fn = facts.fn(entry)
    scripts = _script_names(facts)
    if name in scripts:
        # Everything the script's code holds: its own and that of the scripts it calls by name, each read whole.
        # What a call of it can run past its own code is refused over all of that; whether it draws is asked of the
        # calls a run of it reaches.
        todo, bodies, held = ['gml_Script_' + name], {}, set()
        while todo:
            inner = todo.pop()
            if inner in bodies:
                continue
            try:
                _one_name(facts, inner)
                body = facts.fn(inner)
                bodies[inner] = (body, body.run())
            except Cannot as e:
                raise Cannot('the builder cannot read what the script %s runs (%s: %s)' % (name, inner, e))
            if any(ins[0] == 'pushenv' for ins in body.ins):
                raise Cannot('the script %s has a with block (%s): another instance draws there, and the call\'s draws '
                             'would not all be its own' % (name, inner))
            for ins in body.ins:
                if ins[0] == 'call':
                    held.add(ins[1])
                    if ins[1] in scripts:
                        todo.append('gml_Script_' + ins[1])
        for what, why in ((sorted(n for n in held if n in SCRIPT_CALLS),
                           'runs a script by its number (%s): the builder does not see what that one draws'),
                          (sorted(n for n in held if EVENT_CALLS.search(n)),
                           'runs another event (%s): that event\'s draws are its own, and no call of this one'),
                          (sorted(n for n in held if MAKES.search(n)),
                           'makes, changes or destroys an instance (%s): that instance\'s event runs inside the call'),
                          (sorted(n for n in held if OPAQUE.search(n) or HIDDEN.search(n)),
                           'runs code the builder cannot follow (%s)')):
            if what:
                raise Cannot('the script %s %s' % (name, why % ', '.join(what)))
        todo, seen, draws = ['gml_Script_' + name], set(), False
        while todo:
            inner = todo.pop()
            if inner in seen:
                continue
            seen.add(inner)
            body, before = bodies[inner]
            for i, ins in enumerate(body.ins):
                if ins[0] == 'call' and before[i] is not None:
                    if ins[1] in scripts:
                        todo.append('gml_Script_' + ins[1])
                    draws = draws or (leads(ins[1]) and not ins[1].startswith('draw_clear'))
        if not draws:
            raise Cannot('the script %s draws nothing' % name)
    elif not leads(name) or NOT_ONE.search(name):
        raise Cannot('%s is neither a draw the composer places nor a script' % name)
    at = [i for i, ins in enumerate(fn.ins) if ins[0] == 'call' and ins[1] == name]
    if not at:
        raise Cannot('%s has no call of %s (a site is a call in the event\'s own code)' % (entry, name))
    if nth is not None:
        if nth > len(at):
            raise Cannot('%s has %d calls of %s, and "nth" is %d' % (entry, len(at), name, nth))
        at = [at[nth - 1]]
    before, inside = fn.run(), _withs(fn)
    for i in at:
        if before[i] is None:
            raise Cannot('%s never reaches its call %d of %s' % (entry, i, name))
        if inside[i]:
            raise Cannot('%s calls %s inside a with block: another instance draws there' % (entry, name))
    return [(facts.entry_ids[entry], fn.addr[i] + CALL_BYTES) for i in at]

def create_call_site(facts, entries, obj, nth):
    """Which call of an object's event creates an instance of `obj` (compose.h, "Which call created an instance"):
    (the entry's index in the data, the offset after the call), for the nth (from 1, in the code's
    order) instance_create in the event's own code whose object argument is `obj` itself (a constant). `entries`: the
    event's entries (the object's own, or its nearest parent's). Refused (Cannot), each with why: no such event, an
    event of several entries, an entry the port runs as a native body (its calls keep no address), no such call, a
    call the code never reaches, and a call inside a with block."""
    if isinstance(nth, bool) or not isinstance(nth, int) or nth < 1:
        raise Cannot('bad created_at ("nth": which of the event\'s instance_create calls of the object, from 1)')
    if not entries:
        raise Cannot('the object has no such event')
    if len(entries) != 1:
        raise Cannot('the event is %d code entries' % len(entries))
    entry = entries[0]
    bound = facts.native(entry)
    if bound is not None:
        raise Cannot('%s runs as a native body on a console (%s): its calls keep no address' % (entry, bound))
    _one_name(facts, entry)
    fn = facts.fn(entry)
    before, inside = fn.run(), _withs(fn)
    made = [i for i, ins in enumerate(fn.ins) if ins[0] == 'call' and ins[1] == 'instance_create' and before[i] is not None
            and ins[2] > CREATES['instance_create'] and before[i][len(before[i]) - ins[2]] == ('k', obj)]
    if nth > len(made):
        raise Cannot('%s has %d reached instance_create calls of the object, and "nth" is %d' % (entry, len(made), nth))
    i = made[nth - 1]
    if inside[i]:
        raise Cannot('%s creates the object inside a with block' % entry)
    return facts.entry_ids[entry], fn.addr[i] + CALL_BYTES


def _is_var(v, name=None):
    return v is not None and v[0] == 'var' and (name is None or v[2] == name)


def summary(facts, entry, bind, present=False, fixed=()):
    """The Summary of a code entry with `bind` ({(scope, name): number}) read as those values. `present`: the entry
    is a Pre-Draw or Post-Draw event's own code. `fixed`: more ((scope, name), number) pairs read as those values,
    which are no group: a store of one is neither followed nor unresolved (the caller proves the value holds)."""
    key = (entry, present)
    try:
        fn = facts.fn(entry)
    except Cannot as e:
        out = Summary()
        out.unresolved.append(str(e))
        return out
    if entry not in facts._gets:
        facts._gets[entry] = {(ins[1], ins[2]) for ins in fn.ins if ins[0] == 'get'}
    reads = facts._gets[entry]
    bound = {k: v for k, v in bind.items() if k in reads}
    held = {k: v for k, v in fixed if k in reads and k not in bind}
    key += (tuple(sorted(bind)),) + tuple(sorted(bound.items()))
    if held:
        key += ('fixed',) + tuple(sorted(held.items()))
    if key in facts._summaries:
        return facts._summaries[key]
    out = facts._summaries[key] = Summary()
    try:
        before = fn.run({**held, **bound})
    except Cannot as e:
        out.unresolved.append('%s: %s' % (entry, e))
        return out
    inside = _withs(fn)
    block = _with_targets(fn, before)
    scripts = {s: i for i, s in reversed(list(enumerate(facts.scripts))) if s}
    measured = 0
    for i, name, args in fn.calls(before):
        if NO_INSTANCE_CALL.search(name):
            out.unowned.append('%s calls %s' % (entry, name))
        mine = sum(1 for a in args if _is_var(a, APP))
        if name in scripts:
            out.scripts.append('gml_Script_' + name)
        elif READ_CALL.search(name):
            out.reads.append(name)
            measured += mine
        elif name.startswith('draw_surface') and mine:
            if present:
                measured += mine
            else:
                out.reads.append('%s of the application surface' % name)
                measured += mine
        elif name in SIZES:
            measured += mine
        elif name == 'script_execute':
            v = args[0] if args else None
            if v is not None and v[0] == 'k' and isinstance(v[1], int) and 0 <= v[1] < len(facts.scripts) and facts.scripts[v[1]]:
                out.scripts.append('gml_Script_' + facts.scripts[v[1]])
            else:
                out.unresolved.append('%s runs a script it does not name by a number' % entry)
        elif name in CREATES:
            v = args[CREATES[name]] if len(args) > CREATES[name] else None
            if v is not None and v[0] == 'k' and isinstance(v[1], int):
                out.creates.append(('k', v[1]))
            elif _is_var(v):
                out.creates.append(('var', v[1], v[2], block[i]))
            else:
                out.unresolved.append('%s creates an object the builder cannot name (%s)' % (entry, name))
        elif OPAQUE.search(name):
            out.unresolved.append('%s calls %s' % (entry, name))
    gets = sum(1 for i, ins in enumerate(fn.ins) if ins[0] in ('get', 'gets', 'geta') and ins[-1] == APP and before[i] is not None)
    if gets > measured:
        out.reads.append('the application surface, in a way the builder does not follow')
    for i, scope, name, index, value in fn.stores(before):
        if name in NO_INSTANCE_STORE:
            out.unowned.append('%s sets %s' % (entry, name))
        if name == APP or name == 'timeline_index':
            out.unresolved.append('%s sets %s' % (entry, name))
        if (scope, name) in bind and index is None:
            if value is not None and value[0] == 'k' and isinstance(value[1], int):
                out.group_values.append(value[1])
            elif _is_var(value):
                out.group_values.append(('var', value[1], value[2], inside[i]))
            else:
                out.unresolved.append('%s sets %s to a value the builder cannot read' % (entry, name))
    return out


def _stores_of(facts, name):
    """Every write of an instance variable of that name in the whole game: [(entry, scope, value, inside a with)]."""
    if name not in facts._var_stores:
        found = []
        for entry in list(facts.code):
            try:
                fn = facts.fn(entry)
            except Cannot:
                found.append((entry, None, None, True))   # code that is not read may set anything
                continue
            if name not in fn.store_names:
                continue
            inside = _withs(fn)
            for i, scope, var, index, value in fn.stores(fn.run()):
                if var == name and scope not in ('global', 'local', 'arg'):
                    found.append((entry, scope, value if index is None else None, inside[i]))
        facts._var_stores[name] = found
    return facts._var_stores[name]


def var_names(facts):
    """(the globals' names, the instance variables' names) the game's code reads or writes anywhere. Code that is not
    read adds none: a name only it uses is not known."""
    if '_var_names' not in facts.__dict__:
        found = (set(), set())
        for entry in list(facts.code):
            try:
                fn = facts.fn(entry)
            except Cannot:
                continue
            for ins in fn.ins:
                if ins[0] in ('get', 'set'):
                    if ins[1] == 'global':
                        found[0].add(ins[2])
                    elif ins[1] not in ('local', 'arg'):
                        found[1].add(ins[2])
                elif ins[0] in ('gets', 'sets', 'geta', 'seta', 'seti'):
                    # an element's or another instance's: the instance is on the stack, so the name may be either's
                    found[0].add(ins[1])
                    found[1].add(ins[1])
        facts._var_names = found
    return facts._var_names


# The calls that store a variable by a name worked out as the game runs (a string, which no run here reads), and
# whose it can be: a global, or an instance's (None). variable_instance_set and variable_struct_set take an instance,
# which may be -5 (the globals).
SETTERS = {'variable_global_set': ('global',), 'variable_instance_set': ('global', None), 'variable_struct_set': ('global', None)}


def stores_by_name(facts, scope):
    """Whether any code of the game calls one of SETTERS that can store a global (scope 'global') or an instance's
    variable (None), or is code the builder cannot read."""
    memo = facts.__dict__.setdefault('_stores_by_name', {})
    if scope not in memo:
        found = False
        for entry in list(facts.code):
            try:
                found = found or any(ins[0] == 'call' and scope in SETTERS.get(ins[1], ()) for ins in facts.fn(entry).ins)
            except Cannot:
                found = True
        memo[scope] = found
    return memo[scope]


def _other_events(facts, lookup, obj):
    """The entries an instance of `obj` does not run as itself: the events of the other objects (not its own, not
    its parents'). A script, and any entry that is no object's event, is run by whoever calls it. Empty when the
    game can run one object's event on another's instance (event_perform_object)."""
    memo = facts.__dict__.setdefault('_other_events', {})
    if None not in memo:
        found = False
        for entry in list(facts.code):
            try:
                found = found or any(ins[:2] == ('call', 'event_perform_object') for ins in facts.fn(entry).ins)
            except Cannot:
                found = True
        memo[None] = found
    if obj not in memo:
        own = {entry for o in lookup.ancestors(obj) for _, _, entry in facts.events[o]}
        memo[obj] = frozenset() if memo[None] else frozenset(entry for es in facts.events for _, _, entry in es) - own
    return memo[obj]


def changed_into(facts):
    """The objects an instance can be changed into (CHANGES), anywhere in the game: a sorted tuple, or None when a
    call names its object by no number the code gives where it stands, or code cannot be read."""
    if '_changed_into' not in facts.__dict__:
        out = set()
        for entry in list(facts.code):
            try:
                fn = facts.fn(entry)
                if not any(ins[0] == 'call' and ins[1] in CHANGES for ins in fn.ins):
                    continue
                before = fn.run()
            except Cannot:
                out = None
                break
            for i, ins in enumerate(fn.ins):
                if ins[0] == 'call' and ins[1] in CHANGES:
                    v = before[i][-1] if before[i] is not None and ins[2] else None   # (the first argument is on top)
                    if v is None or v[0] != 'k' or isinstance(v[1], bool) or not isinstance(v[1], int) or not 0 <= v[1] < len(facts.events):
                        out = None
                        break
                    out.add(v[1])
            if out is None:
                break
        facts._changed_into = None if out is None else tuple(sorted(out))
    return facts._changed_into


def var_numbers(facts, lookup, obj, scope, name, inside, follow=False):
    """The whole numbers an instance variable can hold where an event of `obj` (or a script it calls) reads it, or
    None when some write of it is not a number the builder can read (a global's: one made through an instance the
    run cannot name is such a write; either's: a store by name, SETTERS). The writes that count: those to the
    instance that runs the code in the events of `obj` and its parents and in every entry that is no object's event
    (a script's store is its caller's), and every write anywhere made through another instance or inside a with
    block (it may be this instance's). Read inside a with block, or not as the instance's own: every write. And
    every write when an instance can be changed into `obj` (changed_into, or when that is not known): it kept what
    the events of the object it was before stored in it.

    `follow` (the scan's creates; compose_phases asks without it): `inside` may be the object index a with block names
    (_with_targets), and a variable of the block's own instances is read as each of them reads its own: the union over
    that object and every child of it, every write of each counted as for its own read (its own events and its
    parents', every script, every write through another instance or inside any with block; a store by name gives
    None). And a write whose value is an element of a global array at a known index counts the numbers that element
    can hold (_global_element)."""
    if follow and scope == 'self' and not isinstance(inside, bool):
        if not 0 <= inside < len(facts.events):
            return None
        out = set()
        for o in range(len(facts.events)):
            if inside in lookup.ancestors(o):
                numbers = var_numbers(facts, lookup, o, 'self', name, False, follow)
                if numbers is None:
                    return None
                out |= numbers
        return out
    inside = inside is not False
    if name == 'object_index':
        return set()   # the object of an instance that is alive: already in the closure
    if stores_by_name(facts, 'global' if scope == 'global' else None):
        return None    # a store by a name worked out as the game runs may be of this one
    if scope == 'global':
        writes = []
        for entry in list(facts.code):
            try:
                fn = facts.fn(entry)
            except Cannot:
                return None
            if name in fn.store_names:
                # (a store through an instance on the stack is the global's when that is -5, and may be when the run
                # cannot name it: a write that is no number the builder reads)
                writes.extend(v if index is None and s == 'global' else None
                              for _, s, var, index, v in fn.stores(fn.run()) if var == name and s in ('global', None))
    else:
        others = ()
        changed = changed_into(facts)
        if obj is not None and scope == 'self' and not inside and changed is not None and obj not in changed:
            others = _other_events(facts, lookup, obj)
        writes = [v for entry, s, v, w in _stores_of(facts, name) if s != 'self' or w or entry not in others]
    if not writes:
        return None
    out = set()
    for v in writes:
        if follow and v is not None and v[0] == 'elem' and v[1] == 'global' and isinstance(v[3], int):
            numbers = _global_element(facts, v[2], v[3])
            if numbers is None:
                return None
            out |= numbers
            continue
        if v is None or v[0] != 'k' or not isinstance(v[1], int):
            return None
        out.add(v[1])
    return out


ARGUMENT = re.compile(r'^argument(\d+)$')


def _global_element(facts, name, index):
    """The whole numbers element `index` of the global array `name` can hold, or None. Counted: every write of the
    array in the game's code. A write at that index, and a write at an index the run cannot name (it may be this
    one), gives its value: a whole number, or a script's own argument (`argumentN` of a script that never stores to
    it), which is every number a call of that script passes there (_script_argument). A write at another known index
    gives nothing of its own, but one past this element (or at an index the run cannot name) can be the write that
    makes the element: the runtime fills every element a write skips with 0 (engine/src/gml_array.c), so 0 is one of
    the element's numbers then, whatever is stored at it elsewhere (which write comes first, the builder does not
    work out). Anything else is None: a value that is neither, a write through an instance the run cannot name, a
    store to the whole variable, code the builder cannot read, a store by name, and any read of the whole array (a
    variable that holds it may write it in place: the runtime forks an array on write by owner, and under the WAD17
    rule one owner may hold it in two variables)."""
    memo = facts.__dict__.setdefault('_global_elements', {})
    key = (name, index)
    if key in memo:
        return memo[key]
    memo[key] = None
    if stores_by_name(facts, 'global'):
        return None
    out, filled = set(), False
    for entry in list(facts.code):
        try:
            fn = facts.fn(entry)
            before = fn.run()
        except Cannot:
            return None
        if any((ins[0] == 'get' and ins[2] == name and ins[1] not in ('self', 'other', 'local', 'arg', 'builtin'))
               or (ins[0] == 'gets' and ins[1] == name) for ins in fn.ins):
            return None
        if name not in fn.store_names:
            continue
        for i, scope, var, at, value in fn.stores(before):
            if var != name or scope not in ('global', None):
                continue
            if scope is None or at is None:
                return None
            if at == '?' or at > index:
                filled = True
            if at != '?' and at != index:
                continue
            # A write at an index the run cannot name ('?') can only put its value into some element, this one
            # perhaps: adding that value to this element's numbers over-approximates it, so it stays sound without
            # making every element unknown. Its value must still be a number the builder reads (below); a value
            # that is not makes the element unknown, as at a known index.
            if value is not None and value[0] == 'k' and isinstance(value[1], int):
                out.add(value[1])
                continue
            m = ARGUMENT.match(value[2]) if value is not None and value[0] == 'var' and value[1] in ('self', 'arg') else None
            script = entry[len('gml_Script_'):] if entry.startswith('gml_Script_') else None
            if m is None or script not in facts.scripts or any(
                    ins[0] in ('set', 'sets', 'seta', 'seti') and ins[-1] == value[2] for ins in fn.ins):
                return None
            numbers = _script_argument(facts, script, int(m.group(1)))
            if numbers is None:
                return None
            out |= numbers
    if filled:
        out.add(0)
    memo[key] = out
    return out


def _script_argument(facts, script, n):
    """Every whole number a call of the script passes as its argument n: by its name, and by script_execute with the
    script's number. None when a call passes anything else there or fewer arguments, when a script_execute names its
    script by anything but a number, when the game runs a script some other way the builder does not follow
    (action_execute_script), or when code cannot be read."""
    number = [i for i, s in enumerate(facts.scripts) if s == script]
    out = set()
    for entry in list(facts.code):
        try:
            fn = facts.fn(entry)
            before = fn.run()
        except Cannot:
            return None
        for i, call, args in fn.calls(before):
            if call == 'action_execute_script':
                return None
            if call == 'script_execute':
                first = args[0] if args else None
                if first is None or first[0] != 'k' or not isinstance(first[1], int):
                    return None
                if first[1] not in number:
                    continue
                args = args[1:]
            elif call != script:
                continue
            v = args[n] if n < len(args) else None
            if v is None or v[0] != 'k' or not isinstance(v[1], int):
                return None
            out.add(v[1])
    return out


class Scan:
    """What a scene's code can reach. readers: {object index, or None for the room's own code: [what reads]};
    unresolved: [what the scan could not follow]; objects: the object indices reached; unowned: [what it does that
    makes the runner draw with no instance] (Summary.unowned); creators: {object index: {the code entries whose own
    calls make an instance of it}} (read_times)."""

    def __init__(self):
        self.readers, self.unresolved, self.objects = {}, [], set()
        self.unowned = []
        self.creators = {}

    @property
    def clean(self):
        return not self.readers and not self.unresolved


def scan(facts, lookup, room, group_var=None, group=None, label=str, fixed=()):
    """The Scan of the scene in `room` (an index), with the global `group_var` read as `group` when both are given.
    `label(index)` names an object. `fixed`: ((scope, name), number) pairs every entry reads as those values
    (summary's; the caller proves each holds in a player's game)."""
    out = Scan()
    if facts is None:
        out.unresolved.append('the data\'s code is not in a form this builder reads (bytecode 15 or 16)')
        return out
    if not 0 <= room < len(facts.placed):
        out.unresolved.append('the scene has no one room')
        return out
    if facts.timelines:
        out.unresolved.append('the game has timelines, which the builder does not follow')
    if facts.room_keeps[room]:
        out.unresolved.append('the room keeps its instances between visits')
    count = len(facts.events)
    key = ('global', group_var)
    values, done = ([group] if group_var is not None and group is not None else [None]), set()
    while values:
        value = values.pop()
        if value in done:
            continue
        done.add(value)
        bind = {} if value is None else {key: value}
        objects, queue, walked = set(), [], set()

        def reach(o, why):
            if not 0 <= o < count:
                out.unresolved.append('%s creates object %d, which the data does not have' % (why, o))
            elif o not in objects:
                objects.add(o)
                queue.append(o)

        def walk(entry, obj, present):
            """Everything `entry` reaches through scripts, run for an instance of `obj` (None: the room's own)."""
            stack = [(entry, present)]
            while stack:
                e, pres = stack.pop()
                if (e, obj, pres) in walked:
                    continue
                walked.add((e, obj, pres))
                s = summary(facts, e, bind, pres, fixed)
                for what in s.reads:
                    found = out.readers.setdefault(obj, [])
                    if what not in found:
                        found.append(what)
                for u in s.unresolved:
                    if u not in out.unresolved:
                        out.unresolved.append(u)
                for u in s.unowned:
                    if u not in out.unowned:
                        out.unowned.append(u)
                stack.extend((script, False) for script in s.scripts)
                for c in s.creates:
                    if c[0] == 'k':
                        out.creators.setdefault(c[1], set()).add(e)
                        reach(c[1], e)
                        continue
                    numbers = var_numbers(facts, lookup, obj, c[1], c[2], c[3], follow=True)
                    if numbers is None:
                        u = '%s creates the object its variable %s holds, which the builder cannot name' % (e, c[2])
                        if u not in out.unresolved:
                            out.unresolved.append(u)
                    else:
                        # A number no object has makes no instance: the runtime's instance_create refuses it
                        # (engine/src/vm_builtins.c builtin_instance_create: out of range, nothing is created). Only
                        # for a variable's numbers, which are every value it can hold, not the one it holds here.
                        for n in sorted(numbers):
                            if 0 <= n < count:
                                out.creators.setdefault(n, set()).add(e)
                                reach(n, e)
                for g in s.group_values:
                    numbers = {g} if isinstance(g, int) else var_numbers(facts, lookup, obj, g[1], g[2], g[3])
                    if numbers is None or value is None:
                        if value is not None:
                            u = '%s sets %s from a variable the builder cannot read' % (e, group_var)
                            if u not in out.unresolved:
                                out.unresolved.append(u)
                    else:
                        values.extend(n for n in numbers if n not in done)

        for o in facts.placed[room]:
            reach(o, 'the room')
        # An instance alive at the room's entry that an earlier room made: an object the data flags persistent
        # (OBJT, Facts.from_data), or one whose own event sets `persistent` on itself at run time (runtime_persistent).
        # Every object such an instance and its scripts can create follows through the queue below.
        for o in facts.persistent:
            reach(o, 'the game')
        made, why = runtime_persistent(facts)
        for u in why:
            if u not in out.unresolved:
                out.unresolved.append(u)
        if made:   # the object whose event sets it, and every child that inherits that event
            for o in range(count):
                if any(a in made for a in lookup.ancestors(o)):
                    reach(o, 'the game (persistent set at run time)')
        for entry, o in facts.room_code[room]:
            walk(entry, o, False)
        while queue:
            o = queue.pop()
            for parent in lookup.ancestors(o):
                for kind, subtype, entry in facts.events[parent]:
                    walk(entry, o, (kind, subtype) in PRESENT)
        out.objects |= objects
    return out


# ===[ When a reader's read runs ]===
#
# A declared observer can say its reader's read of the image runs outside the room draw ("read_at": "step";
# compose_pack.py, COMPOSE_OBSERVER_STEP): on PC application_surface then still holds the image the last Draw left. The
# builder checks the word against the code. Every event of the reader (its parents' included) whose code, or a script
# it calls, reads the image (Summary.reads) is placed by its kind: a Draw (8) runs in the room draw; a Step (3) or an
# Alarm (2) outside it; a Create (0) inside the call that makes the instance, so where each such call the scene's code
# reaches is (Scan.creators), its own entry an event placed the same way, or at the room's start for an instance the
# room places. Anything else is not placed: another kind of event, a call in a script (any event can call it) or in
# the room's code, a scene whose code the scan could not follow, a reader nothing in the scene makes.
DRAW, CREATE, STEP_KINDS = 8, 0, (2, 3)


def _reads_image(facts, entry, present):
    """Whether `entry`, or a script it calls, reads the image (summary's reads, any branch)."""
    stack, seen = [(entry, present)], set()
    while stack:
        e, pres = stack.pop()
        if e in seen:
            continue
        seen.add(e)
        s = summary(facts, e, {}, pres)
        if s.reads or s.unresolved:
            return True
        stack.extend((x, False) for x in s.scripts)
    return False


def read_times(facts, lookup, room, found, obj, label=str):
    """When the reads of the image by an instance of `obj` in the scene of `room` run: {event entry: 'step', 'draw' or
    why not placed}, for each event of the object and its parents whose code (or a script it calls, or code the builder
    cannot follow) may read it. `found`: the scene's Scan. `label(index)` names an object."""
    if facts is None:
        return {None: 'the data\'s code is not in a form this builder reads (bytecode 15 or 16)'}
    owners = {}
    for o, evs in enumerate(facts.events):
        for kind, _subtype, entry in evs:
            owners.setdefault(entry, set()).add((kind, o))

    persistent = set(facts.persistent) | set(runtime_persistent(facts)[0])

    def made(o, seen):
        """Where an instance of `o` is made in the scene: 'step', 'draw' or why not placed."""
        if found.unresolved:
            return 'the scan could not follow: %s' % found.unresolved[0]
        if o in seen:
            return 'its creation runs in a cycle'
        if any(a in persistent for a in lookup.ancestors(o)):
            return '%s may be made in another room' % label(o)
        times = {'step'} if o in facts.placed[room] else set()   # the room's start, before its first Step
        for e in sorted(found.creators.get(o, ())):
            places = owners.get(e)
            if not places:
                return '%s makes %s, and %s is no object\'s event' % (e, label(o), e)
            for kind, owner in places:
                # an event of `owner` runs for every instance of it and of its children the scene has
                for runner in sorted(r for r in found.objects if owner in lookup.ancestors(r)):
                    times.add(at(kind, runner, seen | {o}, e))
        if not times:
            return 'nothing in the scene makes %s' % label(o)
        if len(times) == 1:
            return times.pop()
        other = sorted(times - {'step', 'draw'})
        return other[0] if other else '%s is made both in and outside the room draw' % label(o)

    def at(kind, o, seen, entry):
        """When `entry`, an event of kind `kind` run by an instance of `o`, runs."""
        if kind == DRAW:
            return 'draw'
        if kind in STEP_KINDS:
            return 'step'
        if kind == CREATE:
            return made(o, seen)
        return '%s is an event of kind %d, which the builder does not place' % (entry, kind)

    out = {}
    for parent in lookup.ancestors(obj):
        for kind, subtype, entry in facts.events[parent]:
            if entry not in out and _reads_image(facts, entry, (kind, subtype) in PRESENT):
                out[entry] = at(kind, obj, set(), entry)
    return out


# ===[ A read no panel shows ]===
#
# A reader whose read the composer does not answer may stand in a split scene when nothing it reads ever reaches a
# panel (the quiz's entry in the lab). The scene declares
# it ("reads": {"covered": [{"reader", "cover", "case", "findings"}]}, an exact row's alone; compose_pack.py, with the
# battler the creator, binds it to the checked copies of the game, compose_native_timing.COVERED_READ_DATA) and
# covered_read proves it on the data's own code, under the scene's group:
#   1. The reader reads the image in its Post Draw alone: after the room draw, where the composer is never asked and
#      the port's own copy answers, as in the room's frames outside the interval.
#   2. What it makes is shown by its own Draw alone. It draws in no other Draw event, and no code of the scene but its
#      own events (and the scripts they call, run as it: _own_code) reaches its instance: its variables, a `with`, an
#      instance or collision call that names it, a collision event with it, `with (all)`, or `other` in the Create of
#      an object it makes. What it read never leaves its own variables, and only draw_sprite, sprite_exists and
#      sprite_delete are given it.
#   3. The cover hides that Draw on every frame of the interval:
#      - the creator's Create makes it on every path (the interval is the creator's: ctr_m0b.inc keys an entry on
#        the battler being alive);
#      - it is visible, and it is destroyed only by its Room End;
#      - its Draw is one filled rectangle on every path, with a colour and no other draw state (_draws);
#      - it draws after the reader (a lower depth, and neither sets its own depth or visible, scripts they call
#        included), and no other code reaches it (as in 2; the creator's instance_create excepted);
#      - no code of the scene deactivates it: an instance_deactivate_* call that names it or its kin is a reason, one
#        whose instances the builder cannot name (instance_deactivate_all among them) a finding;
#      - the reader is the room's alone (no code makes one) and never moves (its code sets no x, y or motion and
#        calls no motion function), and at each place the room gives it every pixel its Draw can touch on any path,
#        holding what it read (the read's size and origin) or its own sprite, lies inside the cover's fill: each
#        draw_sprite (unscaled, at the sprite's origin) and draw_rectangle of the Draw and the scripts it calls run
#        exactly on the known numbers (_draws). A draw this cannot bound is a reason, and so is any call of the scene
#        that can change a sprite's size, origin or pixels (SPRITE_KEEPS: every sprite_ call but these).
#   4. The draw alpha is 1 when each event starts: every event of the scene ends with it 1 (scripts followed), and no
#      code of the scene changes the blend, the colour mask, the target, a shader or 3D state.
#   5. After the room's end the reader does not draw what it made in the interval:
#      - its Draw draws what the read made only under a variable of its own;
#      - its Room End, run with that variable 1, sets it to 0 on every path and deletes what it read on every path
#        but the one where sprite_exists says it is gone;
#      - only its Post Draw sets the variable to anything else, and only after a read.
#   6. Every finding the builder cannot rule out (the scan's unresolved items and the deactivations above) is one the
#      row names in "findings", word for word, each a checked case. Any other is a reason.
# compose_pack.py proves the placement half: the reader's draws and the cover's get the scene's one default placement,
# so on each panel the cover holds every pixel the reader's Draw has. A fact that does not hold, or code the builder
# cannot read, is a reason. Then the scene is not bounded and is refused at admission (COMPOSE_REFUSE_SOURCE).
POST_DRAW, LEAVE_EVENT, DRAW_OWN, COLLIDE = (8, 77), (7, 5), (8, 0), 4
DRAW_STATE = re.compile(r'^draw_set_blend_mode|^draw_set_colou?r_write_enable$|^draw_set_alpha_test|^surface_set_target|'
                        r'^shader_set|^d3d_|^texture_set_blending$')
REACH_CALL = re.compile(r'^instance_|^collision_|^action_kill_object$')
REACH_OK = {'instance_exists', 'instance_number', 'instance_create'}
KILLS = {'instance_destroy', 'instance_change', 'action_kill_object'}
ALL = -3
ALPHA_ONE, ALPHA_OTHER = 'alpha 1', 'alpha not 1'
SCRIPT = 'script'
MOVES = ('x', 'y', 'speed', 'hspeed', 'vspeed', 'direction', 'gravity', 'gravity_direction', 'friction')
MOVE_CALL = re.compile(r'^motion_|^move_|^mp_|^path_start$|^phy_')
DEACTIVATE = re.compile(r'^instance_deactivate_')
SPRITE_KEEPS = re.compile(r'^sprite_(get_|exists$|delete$|prefetch|flush|create_from_|add|duplicate$)')
GIVES = {'draw_sprite', 'sprite_exists', 'sprite_delete'}   # the calls what a covered reader read may be given


def _path(fn, before, bind, starts, goal, avoid=(), cut=None):
    """Whether a run of `fn` goes from an instruction in `starts` to one in `goal` (len(fn.ins): the end, a `ret` or an
    `exit` too) passing none in `avoid`. `cut`: {instruction: a successor} whose step the run never takes."""
    n, seen, work = len(fn.ins), set(), list(starts)
    while work:
        i = work.pop()
        if i in seen or i in avoid:
            continue
        seen.add(i)
        if i in goal:
            return True
        if i >= n or before[i] is None:
            continue
        nexts = fn._step(i, list(before[i]), bind, False)[1]
        if not nexts and n in goal:
            return True
        work.extend(x for x in nexts if not cut or cut.get(i) != x)
    return False


def _after(fn, before, bind, i):
    return fn._step(i, list(before[i]), bind, False)[1]


def _own_events(facts, lookup, obj):
    """{(type, subtype): entry} an instance of `obj` runs: its own, else its nearest parent's."""
    out = {}
    for parent in lookup.ancestors(obj):
        for kind, subtype, entry in facts.events[parent]:
            out.setdefault((kind, subtype), entry)
    return out


def _own_code(facts, ev, bind):
    """[(event, entry)]: each event of `ev` and every script it calls, which runs as the same instance (receiver
    context: a script's `self` is its caller's)."""
    out, seen = [], set()
    for ks, top in sorted(ev.items()):
        work = [top]
        while work:
            entry = work.pop()
            out.append((ks, entry))
            for script in summary(facts, entry, bind, ks in PRESENT and entry == top).scripts:
                if (ks, script) not in seen:
                    seen.add((ks, script))
                    work.append(script)
    return out


def _scene_entries(facts, lookup, room, found, bind):
    """Every code entry the scene's code reaches: [(entry, the object it runs for or None, (type, subtype), or None for
    the room's code, or SCRIPT)]; a script once."""
    out, work, seen = [], [], set()
    for entry, o in facts.room_code[room]:
        out.append((entry, o, None))
        work.append((entry, False))
    for o in sorted(found.objects):
        for kind_sub, entry in _own_events(facts, lookup, o).items():
            out.append((entry, o, kind_sub))
            work.append((entry, kind_sub in PRESENT))
    while work:
        entry, present = work.pop()
        for script in summary(facts, entry, bind, present).scripts:
            if script not in seen:
                seen.add(script)
                out.append((script, None, SCRIPT))
                work.append((script, False))
    return out


def _run(facts, entry, bind):
    fn = facts.fn(entry)
    return fn, fn.run(bind)


def _reaches(fn, before, idxs, holders, others):
    """The first reached instruction of `fn` that reaches an instance of the object whose index and ancestors' are
    `idxs` (or every instance), other than by making one or asking whether one exists, or None. `holders`: variable
    names that hold such an instance's id; `others`: whether `other` is that instance here."""
    targets = {('k', i) for i in idxs} | {('k', ALL)} | ({('k', -2)} if others else set())
    for i, ins in enumerate(fn.ins):
        s = before[i]
        if s is None:
            continue
        op = ins[0]
        if op in ('get', 'set') and (ins[1] in idxs or ins[1] == 'all' or (others and ins[1] == 'other')):
            return i
        inst = {'pushenv': -1, 'gets': -1, 'sets': -1, 'geta': -2, 'seta': -2, 'seti': -3}.get(op)
        if inst is not None and len(s) >= -inst:
            v = s[inst]
            if v in targets or (v is not None and v[0] == 'var' and v[2] in holders):
                return i
        if op == 'call' and REACH_CALL.search(ins[1]) and ins[1] not in REACH_OK and ins[2]:
            if any(a in targets for a in s[len(s) - ins[2]:]):
                return i
    return None


def _alpha_end(facts, entry, bind, start, memo):
    """The draw alpha when `entry` ends on every path, started at `start` (ALPHA_ONE or ALPHA_OTHER), or a reason."""
    key = (entry, start)
    if key in memo:
        return ALPHA_OTHER if memo[key] is None else memo[key]   # (None: a call cycle; not known)
    memo[key] = None
    try:
        fn, before = _run(facts, entry, bind)
    except Cannot as e:
        memo[key] = '%s: %s' % (entry, e)
        return memo[key]
    n, state, work, end = len(fn.ins), {0: start}, [0], None
    scripts = _script_names(facts)
    while work:
        i = work.pop()
        if i >= n or before[i] is None:
            continue
        ins, out = fn.ins[i], state[i]
        if ins[0] == 'call':
            name = ins[1]
            if name == 'script_execute':   # (the scan follows one only by a number: Summary.scripts)
                v = before[i][-1] if ins[2] else None
                known = v is not None and v[0] == 'k' and isinstance(v[1], int) and 0 <= v[1] < len(facts.scripts)
                name = facts.scripts[v[1]] if known and facts.scripts[v[1]] else 'script_execute'
            if DRAW_STATE.search(name) or name == 'script_execute':
                memo[key] = '%s calls %s' % (entry, name)
                return memo[key]
            if name == 'draw_set_alpha':
                a = before[i][-1] if ins[2] else None
                out = ALPHA_ONE if a is not None and a[0] == 'k' and a[1] == 1 else ALPHA_OTHER
            elif name in scripts:
                out = _alpha_end(facts, 'gml_Script_' + name, bind, out, memo)
                if out not in (ALPHA_ONE, ALPHA_OTHER):
                    memo[key] = out
                    return out
        nexts = _after(fn, before, bind, i)
        for t in nexts if nexts else [n]:
            if t >= n:
                end = out if end in (None, out) else ALPHA_OTHER
                continue
            was = state.get(t)
            now = out if was in (None, out) else ALPHA_OTHER
            if now != was:
                state[t] = now
                work.append(t)
    memo[key] = end if end is not None else start
    return memo[key]


def _held(fn, before, reads):
    """The variables of the instance's own that hold what the reads at `reads` made: stored just after one, or copied
    from one that does."""
    held = {fn.ins[i + 1][2] for i in reads if i + 1 < len(fn.ins) and fn.ins[i + 1][:2] == ('set', 'self')}
    grew = True
    while grew:
        grew = False
        for _i, scope, name, _index, value in fn.stores(before):
            if scope == 'self' and name not in held and value is not None and value[:2] == ('var', 'self') and value[2] in held:
                held.add(name)
                grew = True
    return held


def _crop(facts, fn, before, reads):
    """(width, height, origin x, origin y) of what the reads at `reads` make, all alike, or why not: each a
    sprite_create_from_surface with those four numbers, or a script whose one call is that of its own arguments in
    order (the stock helper's form)."""
    calls, sizes = {i: (name, args) for i, name, args in fn.calls(before)}, set()
    for i in reads:
        name, args = calls[i]
        if name != 'sprite_create_from_surface':
            if name not in _script_names(facts):
                return 'a read by %s' % name
            sfn, sbefore = _run(facts, 'gml_Script_' + name, {})
            inner = list(sfn.calls(sbefore))
            if ([n for _j, n, _a in inner] != ['sprite_create_from_surface'] or
                    inner[0][2][1:] != [('var', 'self', 'argument%d' % k) for k in range(8)]):
                return '%s is not sprite_create_from_surface of its arguments' % name
            args = [None] + list(args)
        if len(args) != 9 or not all(a is not None and a[0] == 'k' and isinstance(a[1], (int, float)) for a in
                                     (args[3], args[4], args[7], args[8])):
            return 'a read whose size or origin is not a number'
        sizes.add((args[3][1], args[4][1], args[7][1], args[8][1]))
    return sizes.pop() if len(sizes) == 1 else 'reads of %d sizes' % len(sizes)


CROP = 'what the reader read'   # the value of a variable that holds it (_draws)
STEPS = 20000
COMPARE = {'==': lambda a, b: a == b, '!=': lambda a, b: a != b, '<': lambda a, b: a < b, '<=': lambda a, b: a <= b,
           '>': lambda a, b: a > b, '>=': lambda a, b: a >= b}
ARITH = {'add': lambda a, b: a + b, 'sub': lambda a, b: a - b, 'mul': lambda a, b: a * b}


def _draws(facts, entry, me, crop, args=(), depth=0, budget=None):
    """Every path of `entry` run as the instance whose variables `me` gives (a name's number, or CROP; any other is
    not known), with script arguments `args`: [(the path's draws, its variables at the end)]. A draw is (call, box,
    filled): the box (x0, y0, x1, y1) of every pixel it can touch, x1 and y1 past them, or None for draw_set_alpha
    (filled then the alpha). draw_sprite (unscaled, at the sprite's origin: CROP's size and origin are `crop`'s, a
    sprite's the data's) and draw_rectangle are read exactly; a test of a value not known goes both ways. Anything
    else that draws, a coordinate not known, code in a form this does not read (pushenv, arrays, dup) or STEPS passed
    is Cannot."""
    budget = budget if budget is not None else [STEPS]
    if depth > 8:
        raise Cannot('%s: scripts nested past 8' % entry)
    fn = _run(facts, entry, {})[0]
    n, scripts, out = len(fn.ins), _script_names(facts), []
    work = [(0, (), {}, dict(me), ())]
    num = lambda v: v is not None and v is not CROP and not isinstance(v, bool) and isinstance(v, (int, float))
    while work:
        i, stack, loc, mine, drawn = work.pop()
        while True:
            budget[0] -= 1
            if budget[0] < 0:
                raise Cannot('%s: more than %d steps' % (entry, STEPS))
            if i >= n:
                out.append((list(drawn), mine))
                break
            ins = fn.ins[i]
            op, i = ins[0], i + 1
            if op == 'k':
                stack += (ins[1],)
            elif op in ('conv', 'nop'):
                pass
            elif op == 'get':
                at = re.fullmatch(r'argument(\d+)', ins[2]) if ins[1] == 'self' else None
                v = (args[int(at.group(1))] if at and int(at.group(1)) < len(args) else None) if at else \
                    mine.get(ins[2]) if ins[1] == 'self' else loc.get(ins[2]) if ins[1] == 'local' else None
                stack += (v,)
            elif op == 'set':
                v, stack = stack[-1], stack[:-1]
                if ins[1] == 'local':
                    loc = dict(loc, **{ins[2]: v})
                elif ins[1] == 'self':
                    mine = dict(mine, **{ins[2]: v})
            elif op in ('bin', 'cmp'):
                a, b, stack = stack[-2], stack[-1], stack[:-2]
                f = (ARITH if op == 'bin' else COMPARE).get(ins[1])
                stack += (f(a, b) if f is not None and num(a) and num(b) else None,)
            elif op in ('bf', 'bt'):
                c, stack = stack[-1], stack[:-1]
                if c is None or c is CROP:
                    work.append((ins[1], stack, loc, mine, drawn))
                elif bool(c) == (op == 'bt'):
                    i = ins[1]
            elif op == 'b':
                i = ins[1]
            elif op == 'popz':
                stack = stack[:-1]
            elif op in ('exit', 'ret'):
                out.append((list(drawn), mine))
                break
            elif op == 'call':
                name, count = ins[1], ins[2]
                a, stack = tuple(reversed(stack[len(stack) - count:])), stack[:len(stack) - count]
                if name in scripts:
                    runs = _draws(facts, 'gml_Script_' + name, mine, crop, a, depth + 1, budget)
                    for more, after in runs[1:]:
                        work.append((i, stack + (None,), loc, after, drawn + tuple(more)))
                    drawn, mine = drawn + tuple(runs[0][0]), runs[0][1]
                elif name == 'draw_sprite' and count == 4:
                    spr, _sub, x, y = a
                    size = crop if spr is CROP else facts.sprite_box[int(spr)] if num(spr) and 0 <= spr < len(facts.sprite_box) else None
                    if num(spr) and spr < 0:
                        pass   # (no sprite: nothing drawn)
                    elif size is None or not (num(x) and num(y)):
                        raise Cannot('%s draws sprite %r at %r, %r' % (entry, spr, x, y))
                    else:
                        w, h, ox, oy = size
                        drawn += ((name, (x - ox, y - oy, x - ox + w, y - oy + h), False),)
                elif name == 'draw_rectangle' and count == 5:
                    if not all(num(v) for v in a[:4]):
                        raise Cannot('%s fills a rectangle at %r' % (entry, a[:4]))
                    x0, y0, x1, y1 = a[:4]
                    drawn += ((name, (min(x0, x1), min(y0, y1), max(x0, x1) + 1, max(y0, y1) + 1), a[4] == 0),)
                elif name == 'draw_set_alpha' and count == 1:
                    drawn += ((name, None, a[0]),)
                elif name not in ('draw_set_colour', 'draw_set_color') and (name.startswith('draw_') or DRAW_STATE.search(name)):
                    raise Cannot('%s calls %s' % (entry, name))
                stack += (None,)
            else:
                raise Cannot('%s: an instruction %s this does not read' % (entry, op))
    return out


def _outside(facts, room, bind, reader, cover, rev, cev, label):
    """Why the reader's Draw may touch a pixel the cover's does not fill ([] when none): the boxes of every pixel the
    cover's Draw fills on every path, and of every pixel the reader's Draw can touch at each place the room gives it,
    holding what it read or its own sprite (_draws). Cannot when a draw has no box."""
    why = []
    cpaths = _draws(facts, cev[DRAW_OWN], {}, None)
    fills = [[d for d in path if d[0] != 'draw_set_alpha' or d[2] != 1] for path, _me in cpaths]
    if not all(len(f) == 1 and f[0][0] == 'draw_rectangle' and f[0][2] is True for f in fills):
        why.append('%s\'s Draw is not one filled rectangle on every path (%s)' % (label(cover), fills))
        return why
    cbox = tuple(f(b[0][1][k] for b in fills) for k, f in enumerate((max, max, min, min)))
    pfn, pbefore = _run(facts, rev[POST_DRAW], bind)
    reads = [i for i, name, _a in pfn.calls(pbefore) if READ_CALL.search(name) or name in _script_names(facts)
             and _reads_image(facts, 'gml_Script_' + name, False)]
    held = _held(pfn, pbefore, reads)
    crop = _crop(facts, pfn, pbefore, reads)
    spots = None if facts.placed_at is None else [xy for o, xy in zip(facts.placed[room], facts.placed_at[room]) if o == reader]
    if isinstance(crop, str) or not spots or facts.sprite_box is None:
        why.append('%s\'s draws have no known box (%s, placed at %s)' % (label(reader), crop, spots))
        return why
    for px, py in spots:
        out = set()
        for value in (CROP, facts.sprite_of[reader]):
            for path, _me in _draws(facts, rev[DRAW_OWN], dict({'x': px, 'y': py}, **{h: value for h in held}), crop):
                out |= {(name, box) for name, box, _f in path if box is not None and not (
                    cbox[0] <= box[0] and cbox[1] <= box[1] and box[2] <= cbox[2] and box[3] <= cbox[3])}
        why += ['%s at (%s, %s) draws %s over %s, outside %s\'s fill %s' % (label(reader), px, py, name, box, label(cover),
                                                                           cbox) for name, box in sorted(out)]
    return why


def covered_read(facts, lookup, room, found, bind, reader, cover, creator, label=str, findings=()):
    """Why a read by `reader` in the scene of `room` may reach a panel ([] when the six facts above hold). `found`:
    the scene's Scan; `bind`: its group ({('global', group variable): group}); `cover`, `creator`: objects;
    `label(index)` names an object; `findings`: the row's audited findings (6)."""
    if facts is None or getattr(facts, 'depth', None) is None:
        return ['the data\'s code or its objects\' depths are not in a form this builder reads']
    why = []
    try:
        why += _covered_read(facts, lookup, room, found, bind, reader, cover, creator, label, set(findings))
    except Cannot as e:
        why.append(str(e))
    return why


def _covered_read(facts, lookup, room, found, bind, reader, cover, creator, label, findings):
    why = []
    for obj, what in ((reader, 'reader'), (cover, 'cover'), (creator, 'creator')):
        if obj not in found.objects:
            why.append('the scene makes no %s (%s)' % (what, label(obj)))
    if why:
        return why
    rev, cev = _own_events(facts, lookup, reader), _own_events(facts, lookup, cover)
    missing = [(label(o), ks) for o, ev, kss in ((reader, rev, (POST_DRAW, DRAW_OWN)), (cover, cev, (DRAW_OWN,)))
               for ks in kss if ks not in ev]
    if missing:
        return ['%s has no event %s' % m for m in missing]
    # 1. The reader reads in its Post Draw alone.
    reads_at = [ks for ks, e in rev.items() if _reads_image(facts, e, ks in PRESENT)]
    if reads_at != [POST_DRAW] or reader not in found.readers:
        why.append('%s reads the image in %s, not its Post Draw alone' % (label(reader), reads_at))
    # 2 and 3. Where each draws, and who else reaches them.
    for obj, ev in ((reader, rev), (cover, cev)):
        draws = sorted(ks[1] for ks in ev if ks[0] == DRAW_OWN[0] and ks != POST_DRAW)
        if draws != [0]:
            why.append('%s draws in Draw events %s, not in its Draw alone' % (label(obj), draws))
    if not facts.visible[cover]:
        why.append('%s is not visible' % label(cover))
    if facts.depth[cover] >= facts.depth[reader]:
        why.append('%s (depth %d) does not draw after %s (depth %d)' % (label(cover), facts.depth[cover], label(reader),
                                                                       facts.depth[reader]))
    own = {reader: _own_code(facts, rev, bind), cover: _own_code(facts, cev, bind)}
    for obj in (reader, cover):
        for ks, entry in own[obj]:
            fn, before = _run(facts, entry, bind)
            for _i, scope, name, _index, value in fn.stores(before):
                if scope == 'self' and (name in ('depth', 'visible') or obj == reader and name in MOVES):
                    why.append('%s sets its own %s (%s)' % (label(obj), name, entry))
                if value in (('var', 'self', 'id'), K(-1)):
                    why.append('%s stores its own id (%s)' % (label(obj), entry))
            calls = fn.calls(before)
            if any(('var', 'self', 'id') in args or K(-1) in args for _i, _n, args in calls):
                why.append('%s passes its own id to a call (%s)' % (label(obj), entry))
            if obj == reader and any(MOVE_CALL.search(c[1]) for c in calls):
                why.append('%s can move itself (%s)' % (label(reader), entry))
            if obj == cover and ks != LEAVE_EVENT and any(c[1] in KILLS for c in calls):
                why.append('%s can be destroyed outside its Room End (%s)' % (label(cover), entry))
    entries = _scene_entries(facts, lookup, room, found, bind)
    # The scene's deactivations (3) and sprite changes (3), and its findings (6).
    kin = set(lookup.ancestors(reader)) | set(lookup.ancestors(cover)) | {ALL}
    open_ = list(found.unresolved)
    for entry, o, ks in entries:
        fn, before = _run(facts, entry, bind)
        for i, name, args in fn.calls(before):
            if DEACTIVATE.search(name):
                arg = args[0] if args else None
                if name == 'instance_deactivate_object' and arg is not None and arg[0] == 'k' and isinstance(arg[1], int) \
                        and arg[1] >= 0 and arg[1] not in kin:
                    continue   # (an object neither is)
                if arg is not None and arg[0] == 'k' and arg[1] in kin:
                    why.append('%s @%04x deactivates %s or %s' % (entry, fn.addr[i], label(reader), label(cover)))
                else:
                    open_.append('%s calls %s' % (entry, name))
            elif name.startswith('sprite_') and not SPRITE_KEEPS.search(name):
                why.append('%s @%04x calls %s, which can change a sprite\'s size, origin or pixels' % (entry, fn.addr[i], name))
    holders = {reader: set(), cover: set()}
    makes = set()
    for entry, o, ks in entries:
        fn, before = _run(facts, entry, bind)
        for i, name, args in fn.calls(before):
            if name == 'instance_create' and len(args) == 3 and args[2] == K(reader):
                why.append('%s makes %s (@%04x): the room alone may place it' % (entry, label(reader), fn.addr[i]))
            if name == 'instance_create' and len(args) == 3 and args[2] in (K(reader), K(cover)):
                nxt = fn.ins[i + 1] if i + 1 < len(fn.ins) else None
                if nxt is not None and nxt[0] == 'set' and nxt[1] in ('self', 'global'):
                    holders[args[2][1]].add(nxt[2])
                elif nxt is None or nxt[0] != 'popz':
                    why.append('%s @%04x keeps the id of the %s it makes where the builder does not follow it'
                               % (entry, fn.addr[i], label(args[2][1])))
            elif name in CREATES and not (len(args) > CREATES[name] and args[CREATES[name]] is not None and
                                          args[CREATES[name]][0] == 'k' and isinstance(args[CREATES[name]][1], int)):
                if (len(args) > CREATES[name] and args[CREATES[name]] == ('var', 'self', 'object_index') and
                        isinstance(ks, tuple) and o not in set(lookup.ancestors(reader)) | set(lookup.ancestors(cover))):
                    continue   # (another of the object whose event this is, or of a child: neither is either)
                open_.append('%s makes an object the builder cannot name (%s)' % (entry, name))
        if o == reader:
            makes |= {c[1] for c in summary(facts, entry, bind).creates if c[0] == 'k'}
    # (an id held is never copied: every use of it is a reach, as _reaches finds)
    for entry, o, ks in entries:
        fn, before = _run(facts, entry, bind)
        for i, scope, name, _x, value in fn.stores(before):
            for obj in (reader, cover):
                if value is not None and value[0] == 'var' and value[2] in holders[obj]:
                    why.append('%s copies the id of %s (@%04x, to %s)' % (entry, label(obj), fn.addr[i], name))
    why += ['%s: not one of the findings the row names' % f for f in sorted(set(open_) - findings)]
    for obj in (reader, cover):
        kin = set(lookup.ancestors(obj))
        for entry, o, ks in entries:
            if o == obj and isinstance(ks, tuple):
                continue
            if isinstance(ks, tuple) and ks[0] == COLLIDE and ks[1] in kin:
                why.append('%s collides with %s (%s)' % (label(o), label(obj), entry))
                continue
            fn, before = _run(facts, entry, bind)
            at = _reaches(fn, before, kin, holders[obj], obj == reader and o in makes and ks == (0, 0))
            if at is not None:
                why.append('%s reaches %s (%s @%04x)' % (entry, label(obj), entry, fn.addr[at]))
    # 3. The creator's Create makes the cover on every path; its fill holds every pixel the reader's Draw can touch.
    cfn, cbefore = _run(facts, _own_events(facts, lookup, creator).get((0, 0), 'no Create of %s' % label(creator)), bind)
    made = {i for i, name, args in cfn.calls(cbefore) if name == 'instance_create' and len(args) == 3 and args[2] == K(cover)}
    if not made or _path(cfn, cbefore, bind, [0], {len(cfn.ins)}, made):
        why.append('%s\'s Create does not make %s on every path' % (label(creator), label(cover)))
    try:
        why += _outside(facts, room, bind, reader, cover, rev, cev, label)
    except Cannot as e:
        why.append(str(e))
    # 4. The draw alpha is 1 when every event starts.
    memo = {}
    for entry, o, ks in entries:
        if ks == SCRIPT:
            continue   # (followed from its callers)
        end = _alpha_end(facts, entry, bind, ALPHA_ONE, memo)
        if end != ALPHA_ONE:
            why.append(end if end != ALPHA_OTHER else '%s can end with the draw alpha not 1' % entry)
    # 5. After the room's end the reader does not draw what it made.
    pfn, pbefore = _run(facts, rev[POST_DRAW], bind)
    reads = [i for i, name, _a in pfn.calls(pbefore) if READ_CALL.search(name) or name in _script_names(facts)
             and _reads_image(facts, 'gml_Script_' + name, False)]
    held = _held(pfn, pbefore, reads)
    # (2: what it read stays in its own variables and is given only to GIVES)
    for ks, entry in own[reader]:
        fn, before = _run(facts, entry, bind)
        for _i, scope, name, _index, value in fn.stores(before):
            if value is not None and value[:2] == ('var', 'self') and value[2] in held and not (scope == 'self' and name in held):
                why.append('%s copies what it read out of its own variables (%s, to %s %s)' % (label(reader), entry, scope, name))
        for _i, name, args in fn.calls(before):
            if name not in GIVES and any(a is not None and a[:2] == ('var', 'self') and a[2] in held for a in args):
                why.append('%s gives what it read to %s (%s)' % (label(reader), name, entry))
    dfn, dbefore = _run(facts, rev[DRAW_OWN], bind)

    def shows(i, name, args):
        return name.startswith('draw_') and (any(a is not None and a[:2] == ('var', 'self') and a[2] in held for a in args) or
                                             (name == 'draw_self' and 'sprite_index' in held))
    shown = [i for i, name, args in dfn.calls(dbefore) if shows(i, name, args)]
    guard = None
    for name in sorted({ins[2] for ins in dfn.ins if ins[0] == 'get' and ins[1] == 'self'} - held):
        b = {**bind, ('self', name): 0}
        if shown and not any(shows(i, n, a) for i, n, a in dfn.calls(dfn.run(b))):
            guard = name
            break
    if not held or not shown or guard is None:
        why.append('%s\'s Draw shows what it read (%s) under no variable of its own' % (label(reader), sorted(held)))
    elif LEAVE_EVENT not in rev:
        why.append('%s has no Room End' % label(reader))
    else:
        # Run with the guard 1 (a live read): every way out sets it to 0 and deletes what was read, but the way where
        # sprite_exists has said it is already gone (that step alone: `cut`); and a delete is never the last word.
        live = {**bind, ('self', guard): 1}
        efn = facts.fn(rev[LEAVE_EVENT])
        ebefore = efn.run(live)
        end = {len(efn.ins)}
        zero = {i for i, scope, name, _x, value in efn.stores(ebefore) if (scope, name) == ('self', guard) and value == K(0)}
        deletes, cut = set(), {}
        for i, name, args in efn.calls(ebefore):
            mine = bool(args) and args[0] is not None and args[0][:2] == ('var', 'self') and args[0][2] in held
            if name == 'sprite_delete' and mine:
                deletes.add(i)
            elif name == 'sprite_exists' and mine:
                j = i + 1
                while j < len(efn.ins) and efn.ins[j][0] == 'conv':
                    j += 1
                if j < len(efn.ins) and efn.ins[j][0] in ('bf', 'bt'):
                    cut[j] = efn.ins[j][1] if efn.ins[j][0] == 'bf' else j + 1   # (its "no such sprite" step)
        if _path(efn, ebefore, live, [0], end, zero, cut) or any(_path(efn, ebefore, live, [d], end, zero) for d in deletes):
            why.append('%s\'s Room End can end with %s 1' % (label(reader), guard))
        if _path(efn, ebefore, live, [0], end, deletes, cut):
            why.append('%s\'s Room End can end with what it read not deleted' % label(reader))
        for ks, entry in sorted(rev.items()):
            fn, before = (pfn, pbefore) if ks == POST_DRAW else _run(facts, entry, bind)
            for i, scope, name, _x, value in fn.stores(before):
                if (scope, name) != ('self', guard) or value == K(0):
                    continue
                if ks != POST_DRAW or _path(fn, before, bind, [0], {i}, set(reads)):
                    why.append('%s sets %s other than to 0 before a read (%s)' % (label(reader), guard, entry))
    return why


def runtime_persistent(facts):
    """The objects whose own event code sets `persistent` on its own instance (self, outside a `with`): their
    instances can outlive a room though the data does not flag them. ([objects], [what the builder cannot follow]):
    a store to another instance's `persistent`, one inside a `with` or a script, and code it cannot read. Read once."""
    if '_runtime_persistent_memo' not in facts.__dict__:
        owner = {}
        for o, evs in enumerate(facts.events):
            for _kind, _subtype, entry in evs:
                owner.setdefault(entry, set()).add(o)
        made, why = set(), []
        for entry, scope, _value, inside in _stores_of(facts, 'persistent'):
            if scope == 'self' and not inside and entry in owner:
                made |= owner[entry]
            else:
                why.append('%s sets persistent on an instance the builder cannot name' % entry)
        # variable_instance_set by name: the name "persistent", or a name whose text the builder does not have (a
        # variable, an expression, a string the data gives no text for), is a store on an instance it cannot name.
        for entry in sorted(facts.code):
            try:
                fn = facts.fn(entry)
            except Cannot:
                continue   # said above (_stores_of: code that is not read may set anything)
            if not any(ins[:2] == ('call', 'variable_instance_set') for ins in fn.ins):
                continue
            for _i, name, args in fn.calls(fn.run(texts=True)):
                if name != 'variable_instance_set':
                    continue
                v = args[1] if len(args) > 1 else None
                text = v[2] if v is not None and v[0] == 'k' and len(v) == 3 else None
                if text is None or text == 'persistent':
                    why.append('%s sets persistent by name (variable_instance_set) on an instance the builder cannot name' % entry)
                    break
        facts._runtime_persistent_memo = (sorted(made), why)
    return facts._runtime_persistent_memo


def _world_unowned(facts):
    """What anywhere in the game can make the runner draw in any room with no instance: NO_INSTANCE_WORLD_CALL and
    NO_INSTANCE_WORLD_STORE, and code the builder cannot read (it may do either). Read once."""
    if '_world_unowned_memo' not in facts.__dict__:
        found = []
        for entry in sorted(facts.code):
            try:
                fn = facts.fn(entry)
                before = fn.run()
            except Cannot as e:
                found.append('%s cannot be read (%s)' % (entry, e))
                continue
            found.extend('%s calls %s' % (entry, name) for i, name, args in fn.calls(before) if name in NO_INSTANCE_WORLD_CALL)
            found.extend('%s sets %s' % (entry, name) for i, scope, name, index, value in fn.stores(before)
                         if name in NO_INSTANCE_WORLD_STORE)
        facts._world_unowned_memo = found
    return facts._world_unowned_memo


def no_instance_draws(facts, room, found):
    """Every source the data leaves open of a draw the runner makes in `room` with no instance running, which
    ctr_m0b.inc passes as COMPOSE_NO_OBJECT and the composer answers with the scene's default: [why], empty only when
    the data proves there is none. `found` is the scene's Scan.
    Read from the data: the room's own backgrounds shown at its start and its tiles (engine/src/runner.c
    drawGMS1Backgrounds and the legacy tile runs), its own creation code (run as no object's instance), a GMS2 game's
    room layers, what the scene's code does (Scan.unowned: particles and effects, an added tile, a background shown,
    a layer), and what any code of the game does (_world_unowned: another room's backgrounds or tiles changed, the
    mouse cursor's sprite). A scan that could not follow everything proves nothing.
    Not read here, because no data can turn them on: a clear is never the default's (compose.c Compose_resolve gives
    COMPOSE_CALL_CLEAR placement 1); a lingering copy and a kept draw's replay pass their own site object
    (ctr_m0b.inc m0bBefore); the runner's batches are not drawn while a frame is composed (BS_M0B_BATCH0); the runner
    has no room transitions and draws no collision masks (main.c passes false); every draw of the port's own text
    and strip fronts runs inside the game call it stands for, as that call's instance."""
    if facts is None:
        return ['the data\'s code is not in a form this builder reads (bytecode 15 or 16)']
    if not 0 <= room < len(facts.placed):
        return ['the scene has no one room']
    out = ['the scan could not follow: %s' % u for u in found.unresolved]
    shown, tiles = facts.room_shows[room]
    out += ['the room shows background %d at its start' % i for i in shown]
    if tiles:
        out.append('the room places %d tiles' % tiles)
    out += ['the room\'s own creation code %s runs as no object\'s instance' % e for e, o in facts.room_code[room] if o is None]
    if facts.version[0] >= 2:
        out.append('a GMS2 game: the room\'s layers draw with no instance')
    return out + list(found.unowned) + _world_unowned(facts)
