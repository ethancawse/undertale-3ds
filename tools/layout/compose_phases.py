"""The schema 4 parts of a scene's compose part (composer ABI 5):
switches and values, predicates, value probes, the phase machine, holds, the enemy plane's two copies, and which
objects are hazards. compose_pack.py's Scene owns one Ext and packs what it holds after the scene's own arrays.

Everything here is worked out when the pack is built. What the game's code must show (a counter's values, a fade's
step, a key a writer tests, a collision test in a Step) is read from the data through compose_code.py; a form or a
fact this builder cannot establish refuses the scene.
"""
import operator
import re
import struct

import compose_code
from compose_native_timing import G255_WEAPON_DELAYS

NONE = 0xFF
ROWS = 240
EXT = struct.Struct('<7Bb2Bh4B')   # ComposePackExt, 16 B (the 15th byte: touchWhile, the 16th: whileOnly; layout revision 16)
EXT_WHILE_ONLY = 1                 # COMPOSE_EXT_WHILE_ONLY: the block is there for touchWhile alone
PHASE = struct.Struct('<16B')     # ComposePackPhase, 16 B
NODE = struct.Struct('<4B')       # ComposePackNode, 4 B
RULE = struct.Struct('<6B2x')     # ComposePackRule, 8 B
TEST = struct.Struct('<4Bf')      # ComposePackTest, 8 B
HOLD = struct.Struct('<4BH2B')    # ComposePackHold, 8 B
SIZES = {'ext': EXT.size, 'phase': PHASE.size, 'node': NODE.size, 'rule': RULE.size, 'hold': HOLD.size, 'test': TEST.size}
MAX_PHASES, MAX_NODES, MAX_RULES, MAX_HOLDS, MAX_NUMBERS, MAX_STAGES, MAX_GROUP = 16, 64, 64, 8, 64, 2, 4
MAX_EDGES, MAX_TESTS, MAX_RUN = 32, 255, 64
(PROBE_NAMED, PROBE_INSTANCE, PROBE_COUNT, PROBE_LATCHED, PROBE_GLOBAL, PROBE_VAR, PROBE_GLATCH, PROBE_SET, PROBE_COND, PROBE_ROWS,
 PROBE_PRESS, PROBE_RAMP) = range(12)
# A probe's tuple in Scene.probes, in ComposePackProbe's order.
(P_KIND, P_ANCHOR, P_OBJ, P_NAME, P_PREV, P_SPEED, P_STEPS, P_LATCHED, P_AT_LEAST, P_SAMPLE, P_INDEX_PROBE, P_FIRST,
 P_INDEX) = range(13)
SAMPLE_END, SAMPLE_PRESENTATION = 1, 2
T_ON, T_EQ, T_NE, T_LT, T_LE, T_GT, T_GE, T_NOT, T_ALL, T_ANY = range(10)   # COMPOSE_TEST_*
TEST_OPS = {'==': T_EQ, '!=': T_NE, '<': T_LT, '<=': T_LE, '>': T_GT, '>=': T_GE}
COMPARES = {'==': operator.eq, '!=': operator.ne, '<': operator.lt, '<=': operator.le, '>': operator.gt, '>=': operator.ge}
RULE_SET, RULE_CLEAR, RULE_ZERO = range(3)                # COMPOSE_RULE_* actions
TRIGGER_LEVEL, TRIGGER_EDGE, TRIGGER_RISE = range(3)      # ... and triggers
ROWS_VIEW = 0x80                                          # COMPOSE_ROWS_VIEW
ROWS_LAST, ROWS_RUN = 0x40, 63                            # COMPOSE_ROWS_LAST; the tests a ROWS probe's run can have
ROWS_TRACK, COUNT_ANY = 1, 1                              # COMPOSE_ROWS_TRACK, COMPOSE_COUNT_ANY (a probe's `anchor`)
ANCHOR_ALARM = 8                                          # COMPOSE_ANCHOR_ALARM (compose_pack.ANCHORS)
ANCHOR_IMAGE_ALPHA = 10
# An instance probe's anchor is the runtime's own variable of that name (compose_pack.ANCHORS, the same order), and
# the stores that change it: its own, and for the two speeds the pair they are worked out of.
ANCHOR_STORES = (('x',), ('y',), ('xstart',), ('ystart',), ('xprevious',), ('yprevious',), ('hspeed', 'speed', 'direction'),
                 ('vspeed', 'speed', 'direction'), ('alarm',), ('visible',), ('image_alpha',), ('image_index',))
# The runtime's own calls that store those for the instance that calls them, where the call stands: {the call: the
# names it stores} (the names as ANCHOR_STORES has them). A motion call sets the two speeds through `speed` and
# `direction`; a move sets the place; a path started jumps to its first point. What only changes the value at a
# later Step (gravity, friction, a path's own motion) is no store here: the frame's sample comes after that Step.
_MOTION, _PLACE = ('hspeed', 'vspeed', 'speed', 'direction'), ('x', 'y')
CALL_STORES = dict(
    [(n, _MOTION) for n in ('motion_set', 'motion_add', 'move_towards_point', 'action_set_motion', 'action_move', 'action_move_point',
                            'action_set_hspeed', 'action_set_vspeed', 'action_reverse_xdir', 'action_reverse_ydir')] +
    [(n, _MOTION + _PLACE) for n in ('move_bounce_solid', 'move_bounce_all', 'action_bounce', 'mp_potential_step',
                                     'mp_potential_step_object', 'action_potential_step', 'move_and_collide')] +
    [(n, _PLACE) for n in ('move_contact_solid', 'move_contact_all', 'move_outside_solid', 'move_outside_all', 'move_random', 'move_snap',
                           'move_wrap', 'mp_linear_step', 'mp_linear_step_object', 'path_start', 'action_move_to', 'action_move_start',
                           'action_move_random', 'action_move_contact', 'action_snap', 'action_wrap', 'action_linear_step',
                           'action_path')] +
    [('action_set_alarm', ('alarm',)), ('alarm_set', ('alarm',)), ('action_sprite_color', ('image_alpha',)),
     ('action_sprite_set', ('image_index',))])
# The port's own probes (engine/src/compose/compose_named.h, the same list: test_abi5 holds the two together): the
# names the port's one probe module provides, and how each is sampled whatever form the declaration gives it. They
# are the port's state, which no variable of the game holds: the lift its box follow is at, a setting, its copy of
# a damage number, the finale's rows from its cast's sprite bounds, a battle entry's SOUL drop (its share of the
# flight against the route's lift) and its rise with the game below. A named probe of any other name has no
# provider, and a player's pack is not built with one (a fixture's names are a made-up port's: any name).
# damage_number_gone has a half the game cannot give: on a held frame the port shows its own copy of the number,
# replayed as the game draws it, and the probe is that copy's (compose.h, PRESENTATION). Declared plainly it would
# be a game probe, and a hold that waits for the number could never engage.
PORT_PROBES = {'lift': 0, 'damage_number_gone': SAMPLE_PRESENTATION, 'hg_on_bottom': 0, 'fin_scene': 0, 'fin_front': 0,
               'fin_speech_rows': 0, 'fin_toriel_rows': 0, 'soul_drop': 0, 'soul_rise': 0, 'asg_loop_weave': 0, 'won_clear': 0,
               'caption_on': 0, 'caption_rows': 0, 'game_below': 0, 'fin_speech_bottom': 0, 'kk_orb_sun': 0,
               'sans_home_rows': 0}
# The instance variables the runtime keeps itself: no VAR probe reads one (the game's code makes no such variable).
INSTANCE_BUILTINS = frozenset((
    'x y xstart ystart xprevious yprevious hspeed vspeed speed direction gravity gravity_direction friction alarm visible '
    'image_alpha image_index image_speed image_xscale image_yscale image_angle image_blend image_number sprite_index '
    'sprite_width sprite_height sprite_xoffset sprite_yoffset mask_index depth object_index id persistent solid bbox_left '
    'bbox_right bbox_top bbox_bottom path_index path_position path_speed timeline_index timeline_position').split())
PHASE_REST, PHASE_TIMED, PHASE_WAIT = range(3)
P_LANDED, P_EDGE, P_ONE, P_ONE_FROM, P_SIDE = 1, 2, 4, 8, 16
N_PROBE, N_NOT, N_ALL, N_ANY, N_TRUE, N_PHASE, N_RESUMED = range(7)
HOLD_START, HOLD_UNFINISHED, HOLD_PRESS = 1, 2, 4
CH_REST, CH_LANDED, CH_GROUP, CH_GATED, CH_LANDS = 1, 2, 4, 8, 16
# COMPOSE_CHANNEL_PROBE: both copy bits, the template's alpha a RAMP probe's, the k-th in slot order in bits 5-7
# (COMPOSE_CHANNEL_RAMP); COMPOSE_CHANNEL_RAMPS of them a scene.
CH_PROBE, CH_RAMP_SHIFT, CHANNEL_RAMPS = 3, 5, 8
EXTENDS = {'reflect': 1, 'panel_bottom': 2, 'mirror_left': 3}
PRESENTATION_WAIT = 60   # held frames a hold may add while it waits for one of the port's fading copies

REST_KEYS = {'id', 'until', 'place'}
WAIT_KEYS = {'id', 'until', 'after', 'switch'}
TIMED_KEYS = {'id', 'start', 'alt_start', 'else', 'to', 'after', 'frames', 'ends', 'done_before', 'sync', 'alpha', 'switch',
              'curve', 'edge', 'during', 'if_ran', 'unless_ran', 'hold', 'overlaps', 'gate'}
HOLD_KEYS = {'id', 'kind', 'before', 'after', 'engage', 'through', 'when', 'fallback', 'expect'}
FOLLOW_KEYS = {'id', 'catch_up', 'planes', 'landed', 'hinge', 'rest_panels', 'enemy', 'hg'}
ONE = 'hg'   # the one-panel place's name in a declaration: a phase's `to`, the wait there, an alpha ramp's copy
# The tests a collision builtin makes against an object (its object argument is one of the call's numbers).
COLLISION_CALLS = {'collision_rectangle': 4, 'collision_point': 2, 'collision_circle': 3, 'collision_line': 4, 'collision_ellipse': 4,
                   'place_meeting': 2, 'instance_place': 2, 'position_meeting': 2, 'instance_position': 2, 'distance_to_object': 0}
# The bullet parents of the game: what descends from one is a hazard whatever its own code shows.
BULLET_PARENTS = ('blt_parent', 'obj_asgorebulparent', 'obj_metttestbulletparent')
# What takes a key press: a test of the press's own edge, the one the port's probe samples. A test of the key's
# level is true on every frame the key stays down and a test of the release on another frame: neither is the
# press the port would hold for.
KEY_CALLS = {'keyboard_check_pressed'}
PRESS_EVENTS = (3, 8)   # Step and Draw: the events an instance runs on every frame it lives, the press's frame too
RANDOM_CALLS = {'choose', 'random', 'irandom', 'random_range', 'irandom_range'}   # a pick no build can know
CONTROL_CALLS = {'control_check_pressed'}   # the game's own control layer: its argument is the control's index
PRESS_KEY, PRESS_CONTROL = 1, 2             # COMPOSE_PRESS_*


def _is_int(v, low, high):
    return isinstance(v, int) and not isinstance(v, bool) and low <= v <= high


def _binary32(v):
    return struct.unpack('<f', struct.pack('<f', v))[0]


class _Run:
    """One worked-out probe's tests, each once: (op, a, b, k) as ComposePackTest has them."""

    def __init__(self):
        self.tests, self.ids = [], {}

    def add(self, op, a, b=NONE, k=0.0):
        key = (op, a, b, k)
        if key not in self.ids:
            self.ids[key] = len(self.tests)
            self.tests.append(key)
        return self.ids[key]


def _names(v, what, where):
    """A name or a list of names, as a list."""
    out = [v] if isinstance(v, str) else v
    if not isinstance(out, list) or not out or not all(isinstance(n, str) for n in out):
        raise ValueError('%s: bad %s %r' % (where, what, v))
    return out


def _run(fn, cache):
    """The stack before each instruction of fn as a run of it reads them (Fn.run), or None when it cannot be run."""
    if id(fn) not in cache:
        try:
            cache[id(fn)] = fn.run()
        except compose_code.Cannot:
            cache[id(fn)] = None
    return cache[id(fn)]


# The calls that run other code where they stand: an event of the instance's own object (or of the object named),
# and a script given by its index. Their arguments, the event's kind and number first.
EVENT_CALLS = {'event_user': 1, 'event_perform': 2, 'event_perform_object': 3}
SCRIPT_CALL = 'script_execute'
# The words a predicate reads as the format's own, where a probe's name would stand: no probe has one of these names.
WORDS = ('hold_resumed',)
JUMPS = ('b', 'bf', 'bt', 'pushenv', 'popenv', 'ret', 'exit')


# The calls that answer an instance of the object they are given (of it or of a child of it), or noone: where the
# object stands in their arguments.
FINDS = {'instance_create': 2, 'collision_line': 4, 'collision_rectangle': 4, 'collision_point': 2, 'collision_circle': 3,
         'collision_ellipse': 4, 'instance_place': 2, 'instance_position': 2, 'instance_nearest': 2, 'instance_furthest': 2,
         'instance_find': 0}
NOONE = -4
CHANGES = compose_code.CHANGES
# The calls that run none of the game's code and change no instance: what a value is worked out with. An instance
# held in a variable is the same one, of the same object, after one of these (_made_before).
QUIET_CALLS = frozenset(compose_code.PURE) | RANDOM_CALLS | {'ord'}


def _below(facts, ancestors, obj):
    """The object and every child of it."""
    below = facts.__dict__.setdefault('_below', {})
    if obj not in below:
        below[obj] = tuple(o for o in range(len(facts.events)) if obj in ancestors(o))
    return below[obj]


def _instance_stores(facts, name):
    """Every write of an instance variable of that name in the whole game: [(entry, scope, inside a with, the
    object the value is an instance of)]. The object: a number when the write stores what a call of FINDS has just
    answered for an object the code gives as a number (nothing can come between the call and the store), NOONE for
    a store of noone, None for anything else (an element's store too, and code that is not read)."""
    memo = facts.__dict__.setdefault('_instance_stores', {})
    if name not in memo:
        found = []
        for entry in list(facts.code):
            try:
                fn = facts.fn(entry)
                if name not in fn.store_names:
                    continue
                stores = fn.stores(fn.run())
            except compose_code.Cannot:
                found.append((entry, None, True, None))   # code that is not read may set anything
                continue
            inside, runs = compose_code._withs(fn), {}
            landed = {ins[1] for ins in fn.ins if ins[0] in JUMPS and len(ins) > 1}
            for i, scope, var, index, value in stores:
                if var != name or scope in ('global', 'local', 'arg'):
                    continue
                held = None
                if index is None and value is not None and value == ('k', NOONE):
                    held = NOONE
                elif index is None and value is None and fn.ins[i][0] == 'set' and i not in landed:
                    j = i - 2 if i > 1 and fn.ins[i - 1] == ('conv',) and i - 1 not in landed else i - 1
                    call = fn.ins[j] if j >= 0 else ('nop',)
                    if call[0] == 'call' and call[1] in FINDS:
                        args = _args(fn, j, runs)
                        v = args[FINDS[call[1]]] if args is not None and len(args) > FINDS[call[1]] else None
                        if v is not None and v[0] == 'k' and _is_int(v[1], 0, len(facts.events) - 1):
                            held = v[1]
                found.append((entry, scope, inside[i], held))
        memo[name] = found
    return memo[name]


def _changed(facts):
    """The objects an instance can be changed into (instance_change, action_change_object: the instance keeps its
    id, so one held in a variable is then that object's), anywhere in the game: a tuple, or None when a call names
    its object by no number the code gives where it stands, or code cannot be read."""
    return compose_code.changed_into(facts)


def _held(facts, ancestors, runners, name):
    """The objects an instance can be of that the instance variable `name` holds, read by an instance of one of
    `runners` as its own, or None when the builder cannot tell. Every write of the name that can be that
    instance's is read, in the whole game (the rule is compose_code.var_numbers'): the instance's own in the events
    of its object and its parents and in every entry that is no object's event, and every write anywhere made
    through another instance or inside a with block. (One through an object's name is of that object's instances
    and its children's, and no other's. One through `other` in a collision event's own code, outside any with
    block, is the instance collided with: of that event's object or of a child of it, and no other's. An instance
    that can have been changed into the reader's object kept what any code stored in it before: every write.)
    Each has to store an instance a call of FINDS answered for an object the code gives as a number (that
    object's, or a child's), or noone. An instance may have been changed into another object since (_changed):
    those objects are the answer's too."""
    if runners is None or compose_code.stores_by_name(facts, None) or _changed(facts) is None:
        return None
    memo = facts.__dict__.setdefault('_held', {})
    if 'events' not in memo:
        memo['events'] = frozenset(entry for es in facts.events for _, _, entry in es)
        memo['hits'] = {entry: sub for es in facts.events for kind, sub, entry in es if kind == COLLISION_EVENT}
        memo['performs'] = False
        for entry in list(facts.code):
            try:
                memo['performs'] = memo['performs'] or any(ins[:2] == ('call', 'event_perform_object') for ins in facts.fn(entry).ins)
            except compose_code.Cannot:
                memo['performs'] = True
    out = set()
    for runner in runners:
        if (runner, name) not in memo:
            # (the events of the other objects: the instance does not run those as itself, unless the game runs one
            # object's event on another's instance)
            own = {entry for o in ancestors(runner) for _, _, entry in facts.events[o]}
            others = frozenset() if memo['performs'] else memo['events'] - own
            hit = lambda entry: memo['hits'].get(entry) if not memo['performs'] else None   # the object collided with
            mine = ancestors(runner)

            def counts(entry, scope, inside):
                if runner in _changed(facts):
                    return True
                if _is_int(scope, 0, len(facts.events) - 1):
                    return scope in mine
                if inside:
                    return True
                if scope == 'self':
                    return entry not in others
                return scope != 'other' or hit(entry) is None or hit(entry) in mine

            writes = [held for entry, scope, inside, held in _instance_stores(facts, name) if counts(entry, scope, inside)]
            if not writes or None in writes:
                memo[runner, name] = None
            else:
                memo[runner, name] = tuple(sorted({o for held in writes if held != NOONE for o in _below(facts, ancestors, held)}
                                                  .union(_changed(facts))))
        if memo[runner, name] is None:
            return None
        out.update(memo[runner, name])
    return tuple(sorted(out))


def _with_objects(facts, fn, p, ancestors, scripts, runs, runners=None):
    """The objects whose instances the with block opened at instruction p can run as, or None when the builder
    cannot tell. `with (an object)`: that object and every child of it. `with (a variable of the instance)`: the
    object an instance_create just before made the variable's value from, when nothing can come between the two
    (no jump, no jump's target, no script, no other store to the name). A store to the name through any other scope
    is such a store (`body.ref = n` in the body's own code, `other.ref`, a global or a local of that name: whose
    variable it is, the builder does not work out). Where that names none: the objects every write of the variable
    in the whole game can have stored an instance of (_held; `runners`: the objects the instance that opens the
    block can be), and where those are not known either, the block's instances are not known."""
    before = _run(fn, runs)
    t = before[p][-1] if before is not None and before[p] else None
    if t is None:
        return None
    if t[0] == 'k':
        if not _is_int(t[1], 0, len(facts.events) - 1):
            return None
        return _below(facts, ancestors, t[1])
    if t[:2] != ('var', 'self'):
        return None
    near = _made_before(facts, fn, p, t[2], scripts, runs, ancestors)
    return near if near is not None else _held(facts, ancestors, runners, t[2])


def _made_before(facts, fn, p, name, scripts, runs, ancestors):
    """_with_objects' near case: the objects of the instance a call of FINDS just before instruction p answered,
    stored there as the value of the instance's variable `name` (an instance_create: the object it made; another
    find: the object it looked for and every child of it), or None. Nothing may come between the store and p that
    can store the variable again or make the instance another object's: no jump and no jump's target, no store to
    the name, and no call but one of QUIET_CALLS. (Any other call may run the game's code where it stands: a
    create runs a Create event, which can store the maker's variable; a destroy, an event, a script. Which calls
    do, the builder does not list: a call it does not know to be quiet ends the near case, and the variable is
    then answered from every write of it, _held.)"""
    t = ('var', 'self', name)
    targets = {ins[1] for ins in fn.ins if ins[0] in JUMPS and len(ins) > 1}
    for j in range(p - 1, 0, -1):
        ins = fn.ins[j]
        if j + 1 in targets:
            return None
        if ins == ('set', 'self', t[2]):
            made = j - 2 if fn.ins[j - 1] == ('conv',) else j - 1
            call = fn.ins[made]
            if call[0] != 'call' or call[1] not in FINDS or targets.intersection(range(made + 1, j + 1)):
                return None
            args = _args(fn, made, runs)
            v = args[FINDS[call[1]]] if args is not None and len(args) > FINDS[call[1]] else None
            if v is not None and v[0] == 'k' and _is_int(v[1], 0, len(facts.events) - 1):
                return (v[1],) if call[1] == 'instance_create' else _below(facts, ancestors, v[1])
            return None
        if (ins[0] in JUMPS or (ins[0] in ('sets', 'seta', 'seti') and ins[1] == t[2]) or
                (ins[0] == 'set' and ins[2] == t[2]) or
                (ins[0] == 'call' and (ins[1] in scripts or ins[1] not in QUIET_CALLS))):
            return None
    return None


def _selves(facts, fn, me, runs):
    """For each instruction of fn, the `me` (see _calls) its code runs as: `me`, or in a with block the block's."""
    scripts = facts.__dict__.setdefault('_script_set', {s for s in facts.scripts if s})
    out, blocks = [], []   # blocks: the with blocks open at the instruction: (its last instruction, the objects inside)
    for i, ins in enumerate(fn.ins):
        while blocks and i > blocks[-1][0]:
            blocks.pop()
        if ins[0] == 'pushenv':
            found = _with_objects(facts, fn, i, me[0], scripts, runs, blocks[-1][1] if blocks else me[1])
            blocks.append((ins[1], me[2] if found is None else found))
        out.append((me[0], blocks[-1][1], me[2]) if blocks else me)
    return out


def _targets(facts, entry, fn, i, mine, lost, runs):
    """The code entries the call at instruction i of fn runs where it stands: a script called by its name and,
    with `mine` (the `me` the instruction runs as), the event or the indexed script it runs. `lost` gets a line
    when it cannot be followed."""
    name = fn.ins[i][1]
    scripts = facts.__dict__.setdefault('_script_set', {s for s in facts.scripts if s})
    if name in scripts:
        return ['gml_Script_' + name]
    if mine is None or (name not in EVENT_CALLS and name != SCRIPT_CALL):
        return []
    args = _args(fn, i, runs)
    want = EVENT_CALLS.get(name, 1)
    ks = [a[1] for a in (args or [])[:want] if a is not None and a[0] == 'k' and _is_int(a[1], 0, 1 << 20)]
    if len(ks) != want or (name != SCRIPT_CALL and len(args) != want):
        lost.append('%s calls %s with an argument the builder cannot read' % (entry, name))
    elif name == SCRIPT_CALL:
        if ks[0] < len(facts.scripts) and facts.scripts[ks[0]]:
            return ['gml_Script_' + facts.scripts[ks[0]]]
        lost.append('%s calls %s with %d, which is no script' % (entry, name, ks[0]))
    elif name != 'event_perform_object' and mine[1] is None:
        lost.append('%s calls %s in a with block (or in a script called from one) whose instances the builder '
                    'cannot name: the event run is that of another object' % (entry, name))
    elif name == 'event_perform_object' and ks[0] >= len(facts.events):
        lost.append('%s calls %s with %d, which is no object' % (entry, name, ks[0]))
    else:
        who, kind, sub = ((mine[1], 7, 10 + ks[0]) if name == 'event_user' else (mine[1], ks[0], ks[1])
                          if name == 'event_perform' else ((ks[0],), ks[1], ks[2]))
        return [entry2 for o in sorted({a for w in who for a in mine[0](w)})
                for kind2, sub2, entry2 in facts.events[o] if (kind2, sub2) == (kind, sub)]
    return []


# The calls that unmake the instance that calls them: its Destroy event (and its Clean Up) runs where the call stands.
DESTROYS = ('instance_destroy', 'action_kill_object')
WRITER_DEPTH = 64   # how deep check_writers follows a Draw event's code: an event a create or a destroy runs is a level
CREATE_EVENT, DESTROY_EVENTS, COLLISION_EVENT = 0, (1, 12), 4


def _made_object(facts, fn, i, args, runs):
    """The object the create or change at instruction i of fn makes (compose_code.CREATES): its index, where the
    code gives it as a number where the call stands or a store just before gave the instance's own variable one
    (_stored_before); None where the builder cannot read it. `args`: _args(fn, i, runs)."""
    at = compose_code.CREATES[fn.ins[i][1]]
    v = args[at] if args is not None and len(args) > at else None
    if compose_code._is_var(v) and v[1] == 'self':
        v = _stored_before(fn, i, v[2], runs)
    return v[1] if v is not None and v[0] == 'k' and _is_int(v[1], 0, len(facts.events) - 1) else None


def _stored_before(fn, i, name, runs):
    """The number the running instance's own variable `name` holds at the call at instruction i, as ('k', n): the
    one a store just before gave it, when nothing can come between the two (no jump, no jump's target, no call, no
    other store to the name) and the store left the stack empty (what the call takes was read after it). None
    otherwise."""
    before = _run(fn, runs)
    if before is None:
        return None
    landed = {ins[1] for ins in fn.ins if ins[0] in JUMPS and len(ins) > 1}
    for j in range(i - 1, -1, -1):
        ins = fn.ins[j]
        if j + 1 in landed or ins[0] in JUMPS or ins[0] == 'call':
            return None
        if ins[0] in ('set', 'sets', 'seta', 'seti') and ins[-1] == name:
            v = before[j][-1] if ins[:2] == ('set', 'self') and before[j] is not None and len(before[j]) == 1 else None
            return v if v is not None and v[0] == 'k' and isinstance(v[1], int) else None
    return None


def _made(facts, entry, fn, i, mine, lost, runs):
    """The events the call at instruction i of fn runs where it stands by making or unmaking an instance:
    [(the entry, the `me` it runs as)]. A create (compose_code.CREATES) runs the Create event of the object made, as
    an instance of that object; a change of object runs that and the Destroy event of the instance changed; a
    destroy runs the Destroy event of the instance destroyed. A change of object whose second argument the code
    gives as false where the call stands runs neither event (the runtime's instance_change: it performs them only
    when that argument is true); one it gives as true, or as anything the builder cannot read, runs both. An
    object's event is its own or the nearest parent's
    that has one, and an event may run its parent's: each parent's is taken. The object made may be read from the
    instance's own variable, when a store just before gave it a number (_stored_before). `lost` gets a line where
    the object cannot be named (an argument that is no number the code gives where the call stands, an instance the builder
    cannot name): then any object's event may run there."""
    name = fn.ins[i][1]
    if mine is None or (name not in compose_code.CREATES and name not in DESTROYS):
        return []
    out = []

    def events(objects, kinds, me):
        for o in sorted({a for w in objects for a in mine[0](w)}):
            out.extend((entry2, me) for kind, sub, entry2 in facts.events[o] if kind in kinds and sub == 0)

    args = _args(fn, i, runs)
    if name in CHANGES and args is not None and len(args) >= 2 and compose_code.truth(args[1]) is False:
        return out
    unmade = name in DESTROYS or name in CHANGES
    if name in compose_code.CREATES:
        v = _made_object(facts, fn, i, args, runs)
        if v is None:
            lost.append("%s calls %s with an object the builder cannot read: the Create event it runs is any object's" % (entry, name))
        else:
            events((v,), (CREATE_EVENT,), (mine[0], (v,), mine[2]))
    if unmade:
        # (a destroy that names another instance, as later runtimes take: whose, the builder does not work out)
        if mine[1] is None or (name in DESTROYS and (args is None or args)):
            lost.append("%s calls %s on an instance the builder cannot name: the Destroy event it runs is any object's" % (entry, name))
        else:
            events(mine[1], DESTROY_EVENTS, mine)
    return out


def _indexed(facts, fn):
    """{instruction: the script the script_execute there runs}, the script's name where the code gives its index as
    a number where the call stands, None where it does not (a variable, a value worked out, code the run does not
    reach or cannot be made of): then nobody can name the script."""
    memo = facts.__dict__.setdefault('_indexed', {})
    if id(fn) not in memo:
        out = {i: None for i, x in enumerate(fn.ins) if x[0] == 'call' and x[1] == SCRIPT_CALL}
        if out:
            try:
                calls = fn.calls(fn.run())
            except compose_code.Cannot:
                calls = []
            for i, name, values in calls:
                v = values[0] if name == SCRIPT_CALL and values else None
                if v is not None and v[0] == 'k' and _is_int(v[1], 0, len(facts.scripts) - 1) and facts.scripts[v[1]]:
                    out[i] = facts.scripts[v[1]]
        memo[id(fn)] = (fn, out)   # (the Fn is kept: its id is its own while it lives)
    return memo[id(fn)][1]


def _fresh(facts, ancestors, entries, obj):
    """The instance variables of an object's code that hold only another object's instance: ('self', name) for each
    name the code stores as the instance's own, every write of which in the whole game stores an instance of an
    object that is neither `obj` nor a child of it (_held, asked for `obj` and each child: an instance of those runs
    this code as its own). What is stored through such a variable is another instance's, never the running one's
    (_Picks.MADE). `entries`: the object's events; the scripts they run are read too. None qualifies when the code
    is not all read, runs a script nobody can name, or runs a script inside a with block (its `self` there is
    another instance, and a store through its variable is not looked at here)."""
    scripts = facts.__dict__.setdefault('_script_set', {s for s in facts.scripts if s})
    todo, seen, names = list(entries), set(), set()
    while todo:
        entry = todo.pop()
        if entry in seen:
            continue
        seen.add(entry)
        try:
            fn = facts.fn(entry)
        except compose_code.Cannot:
            return frozenset()
        indexed, inside = _indexed(facts, fn), compose_code._withs(fn)
        for i, x in enumerate(fn.ins):
            if x[0] == 'call' and (x[1] in scripts or x[1] == SCRIPT_CALL):
                if inside[i] or (x[1] == SCRIPT_CALL and indexed[i] is None):
                    return frozenset()
                todo.append('gml_Script_' + (x[1] if x[1] in scripts else indexed[i]))
            elif x[0] == 'set' and x[1] == 'self':
                names.add(x[2])
    family = _below(facts, ancestors, obj)
    out = set()
    for name in sorted(names):
        held = _held(facts, ancestors, family, name)
        if held is not None and not set(held).intersection(family):
            out.add(('self', name))
    return frozenset(out)


class _Picks:
    """Where one code entry's values come from a random pick (a call of RANDOM_CALLS, or of a script that makes
    one): the variables a pick is stored to, and the instructions that run only one way of a branch on a pick.
    `args`: the entry's own arguments are a pick; `shared`: the variables other entries store a pick to; `under`:
    the entry itself runs only one way of a branch on a pick (it is called there).
    What a pick decides is a pick too. A store that runs only one way of a branch on a pick leaves its variable
    holding what the pick decided, whatever is stored (`if (pick) a = 1; else a = 0;`): the variable is a pick, and
    a branch on it after the two ways join is a branch on a pick. So is every store of an entry called under one.
    And so is a value pushed on one way of a branch on a pick and still on the stack where the two ways join
    (`pick ? 1 : 0`): what is stored from it, branched on or passed to a script there is what the pick decided
    (flows).
    A script's answer is a pick's when the script makes one (_makes), and also when what it returns comes from one
    it did not make (_returns_pick): `return global.chosen`, with a pick stored in `chosen` by other code, or a
    `return` that runs only one way of a branch on such a variable. The script is read with the variables that hold
    a pick where the call stands.
    A script run by its index (script_execute) is the script of that name when the code gives the index as a number
    (_indexed). When it does not, nobody can name what runs: its answer is a pick, and so is every variable another
    entry can read (ANY in `picked`), since the script may have stored one there.
    A store through an instance on the stack is some instance's variable ('*', name): any read of the name may be
    of it. One through a variable of `fresh` (_fresh) is another object's instance's (MADE, name): never the
    running instance's own, so the instance's own read of the name (outside a with block) is not of it.
    `given`: the globals the form's author says are the fight's phase ("phase", Ext._phase). A read of one by its
    name is no pick's, whatever was stored to it and wherever. Nothing else changes: the stores to it are found as
    before, a read of it one way of a branch on a pick is still that pick's, and so is every other variable's."""
    PUSHES = ('get', 'k', 'conv', 'cmp', 'bin', 'un', 'dup', 'call', 'gets', 'geta')
    ANY = ('*', '*')
    MADE = 'made'
    NO_INSTANCE = ('local', 'arg', 'global', 'builtin')   # the scopes of a variable that is no instance's own

    def __init__(self, facts, fn, args, shared, under=False, fresh=frozenset(), given=frozenset()):
        self.facts, self.ins, self.args, self.given = facts, fn.ins, args, given
        self.reached = {}
        self.indexed = _indexed(facts, fn)
        self.inside = compose_code._withs(fn)
        self.stacks = _run(fn, facts.__dict__.setdefault('_unbound_runs', {})) if fresh else None
        self.fresh = fresh
        self.picked = set(shared)   # (scope, name); ('*', name): stored through an instance on the stack, or an element
        self._seen = (-1, None)     # (_returns_pick: the picks a script the entry calls can read, by the set's size)
        if None in self.indexed.values() or any(self._blind(name) for name in self._named().values()):
            self.picked.add(self.ANY)
        size = -1
        while len(self.picked) != size:   # (a pick stored from a variable that holds one, or decided by one)
            size = len(self.picked)
            self.carried = self.under(None)          # every branch of the code: what calls() and the stores go by
            self.flow = self.flows(self.carried)
            decided = None if under else self.carried
            for j, x in enumerate(self.ins):
                if x[0] in ('set', 'sets', 'seta', 'seti') and (under or j in decided or self.from_pick(j)):
                    self.picked.add((x[1], x[2]) if x[0] == 'set' else (self._whose(j), x[1]))

    def _whose(self, j):
        """Whose variable the store through the stack at j writes: MADE when the instance is read from a variable
        that holds only another object's (`fresh`), in the instance's own code; '*' otherwise (anyone's)."""
        stack = self.stacks[j] if self.stacks is not None else None
        if stack is None or self.inside[j]:
            return '*'
        inst = stack[{'sets': -1, 'seta': -2, 'seti': -3}[self.ins[j][0]]]
        return self.MADE if inst is not None and inst[0] == 'var' and (inst[1], inst[2]) in self.fresh else '*'

    def shared(self):
        """The picks of this entry another entry can read."""
        return {p for p in self.picked if p[0] not in ('local', 'arg')}

    def _named(self):
        """The scripts the entry runs that the builder can name: {instruction: name}, called by name or by an index
        the code gives as a number."""
        scripts = self.facts.__dict__.setdefault('_script_set', {s for s in self.facts.scripts if s})
        out = {i: x[1] for i, x in enumerate(self.ins) if x[0] == 'call' and x[1] in scripts}
        out.update((i, name) for i, name in self.indexed.items() if name is not None)
        return out

    def _walk(self, name, memo_key, found_in):
        """Whether found_in(the Fn) holds of the script of that name or of a script it runs (by name, or by an index
        the code gives as a number). Code that is not read: True."""
        memo = self.facts.__dict__.setdefault(memo_key, {})
        scripts = self.facts.__dict__.setdefault('_script_set', {s for s in self.facts.scripts if s})
        if name not in scripts:
            return False
        if name not in memo:
            todo, seen, found = [name], set(), False
            while todo and not found:
                s = todo.pop()
                if s in seen:
                    continue
                seen.add(s)
                try:
                    fn = self.facts.fn('gml_Script_' + s)
                except compose_code.Cannot:
                    found = True   # code that is not read may pick
                    break
                indexed = _indexed(self.facts, fn)
                found = found_in(fn, indexed)
                todo.extend(x[1] for x in fn.ins if x[0] == 'call' and x[1] in scripts)
                todo.extend(n for n in indexed.values() if n is not None)
            memo[name] = found
        return memo[name]

    def _blind(self, name):
        """Whether the script of that name, or one it runs, runs a script nobody can name."""
        return self._walk(name, '_runs_unnamed', lambda fn, indexed: None in indexed.values())

    def _makes(self, name):
        """Whether the script of that name makes a random pick: its code, or a script it runs, calls one, or runs a
        script nobody can name."""
        return self._walk(name, '_makes_pick', lambda fn, indexed: None in indexed.values() or any(
            x[0] == 'call' and x[1] in RANDOM_CALLS for x in fn.ins))

    def _returns_pick(self, name):
        """Whether what the script of that name answers may come from a pick it does not make itself: a value it
        returns is read from a variable that holds one where the call stands (the caller's picks another entry can
        read; the phase globals stay the author's), is worked out from one, or is the answer of a script it runs
        that is such; or a `return` of it runs only one way of a branch on one (whatever it returns: the other way
        returns something else, or nothing). Its own
        arguments are not looked at: the caller marks the answer of a call that is given a pick. Code that is not
        read, and a script that comes back to itself: True (the answer is then taken for a pick's)."""
        scripts = self.facts.__dict__.setdefault('_script_set', {s for s in self.facts.scripts if s})
        if name not in scripts:
            return False
        if self._seen[0] != len(self.picked):   # (picked only grows: its size says which set this is)
            self._seen = (len(self.picked), frozenset(p for p in self.picked if p[0] not in ('local', 'arg')))
        key = (name, self._seen[1], self.given, self.fresh)
        memo = self.facts.__dict__.setdefault('_returns_pick', {})
        if key not in memo:
            running = self.facts.__dict__.setdefault('_returning', set())
            if name in running:
                return True
            running.add(name)
            try:
                fn = self.facts.fn('gml_Script_' + name)
                picks = _Picks(self.facts, fn, False, self._seen[1], fresh=self.fresh, given=self.given)
                memo[key] = any(x[0] == 'ret' and (j in picks.carried or picks.from_pick(j)) for j, x in enumerate(fn.ins))
            except compose_code.Cannot:
                memo[key] = True
            finally:
                running.discard(name)
        return memo[key]

    def calls(self, under=False):
        """The scripts the entry runs that the builder can name: [(entry, an argument of the call is a pick, the call
        runs only one way of a branch on a pick)]. `under`: the entry itself does."""
        decided = None if under else self.carried
        return [('gml_Script_' + name, self.from_pick(i), under or i in decided) for i, name in sorted(self._named().items())]

    def _is_pick(self, x, at):
        if x[0] == 'call':
            if x[1] == SCRIPT_CALL:
                return self.indexed[at] is None or self._makes(self.indexed[at]) or self._returns_pick(self.indexed[at])
            return x[1] in RANDOM_CALLS or self._makes(x[1]) or self._returns_pick(x[1])
        if x[0] == 'get':
            if (x[1], x[2]) in self.given:
                return False
            # (another object's instance's: read by an object's name, as `other`, or as `self` inside a with block)
            made = x[1] not in self.NO_INSTANCE and (x[1] != 'self' or self.inside[at])
            return ((x[1], x[2]) in self.picked or (x[1] not in ('local', 'arg') and ('*', x[2]) in self.picked) or
                    (x[1] not in self.NO_INSTANCE and self._held_by_one(x[2])) or
                    (x[1] not in ('local', 'arg') and self.ANY in self.picked) or (made and (self.MADE, x[2]) in self.picked) or
                    (self.args and x[2].startswith('argument')))
        if x[0] in ('gets', 'geta'):
            return (self.args and x[1] == 'argument') or any(p[1] in (x[1], '*') and p[0] not in ('local', 'arg') for p in self.picked)
        return False

    def _held_by_one(self, name):
        """Whether a pick is stored under that name through an instance's scope: self, other, an object's name
        (MADE has its own rule: _is_pick). A read of the name through any instance's scope may be of that variable:
        `obj_body.chosen` in obj_body's own code, with one obj_body in the room, is its `self.chosen`."""
        return any(p[1] == name and p[0] not in self.NO_INSTANCE and p[0] != self.MADE for p in self.picked)

    def _pushes(self, b):
        """The first of the pushes the instruction at b pops: back to the last store, branch or statement's end."""
        j = b
        while j > 0 and b - j < 64 and self.ins[j - 1][0] in self.PUSHES:
            j -= 1
        return j

    TAKES = {'geta': 2, 'gets': 1, 'set': 1, 'seta': 3, 'seti': 3, 'sets': 2, 'cmp': 2, 'bin': 2, 'un': 1, 'popz': 1, 'bf': 1, 'bt': 1,
             'pushenv': 1, 'ret': 1}
    GIVES = {'k': 1, 'get': 1, 'geta': 1, 'gets': 1, 'call': 1, 'cmp': 1, 'bin': 1, 'un': 1}

    def _takes(self, x):
        return x[2] if x[0] == 'call' else x[1] if x[0] == 'dup' else self.TAKES.get(x[0], 0)

    def flows(self, carried):
        """The stack before each instruction, each value as a mark: True when it comes from a pick, or was pushed on
        one way of a branch on a pick (`carried`: the instructions that run only one way of one, as under gives
        them). Every way through the code is taken, and where two meet a value is marked when either's is: after
        the ways of `pick ? 1 : 0` join, the one value there is what the pick decided. None where no way comes.
        False for the whole when the stacks cannot be followed: every value is then taken for a pick's."""
        ins, n = self.ins, len(self.ins)
        before = [None] * (n + 1)
        before[0] = ()
        todo = [0]
        while todo:
            i = todo.pop()
            if i == n:
                continue
            x, stack = ins[i], before[i]
            took = self._takes(x)
            if took > len(stack):
                return False
            mark = i in carried or self._is_pick(x, i) or any(stack[len(stack) - took:])
            after = stack[:len(stack) - took] + (mark,) * (2 * x[1] if x[0] == 'dup' else self.GIVES.get(x[0], 0))
            if x[0] in ('bf', 'bt', 'pushenv'):
                nexts = (i + 1, x[1])
            elif x[0] == 'b':
                nexts = (x[1],)
            elif x[0] == 'popenv':
                nexts = (i + 1,) if x[1] is None else (i + 1, x[1])
            else:
                nexts = () if x[0] in ('ret', 'exit') else (i + 1,)
            for t in nexts:
                if not 0 <= t <= n or (before[t] is not None and len(before[t]) != len(after)):
                    return False
                merged = after if before[t] is None else tuple(a or b for a, b in zip(before[t], after))
                if merged != before[t]:
                    before[t] = merged
                    todo.append(t)
        return before

    def from_pick(self, b, flow=None):
        """Whether a value the instruction at b pops (a branch's condition, a call's arguments, what a store stores)
        comes from a pick: one of the pushes just before it is a pick, or the value is marked where it stands
        (`flow`: flows of the branches the asker goes by; the code's own, of every branch, when it gives none)."""
        first = self._pushes(b)
        if any(self._is_pick(x, first + k) for k, x in enumerate(self.ins[first:b])):
            return True
        flow = self.flow if flow is None else flow
        if flow is False:
            return True
        took = self._takes(self.ins[b])
        return bool(took) and flow[b] is not None and any(flow[b][len(flow[b]) - took:])

    def under(self, before):
        """The instructions that run only one way of a branch on a pick: reached from one of its two ways and not
        from the other (without coming back through the branch). A switch on a pick is its first case's branch:
        each case's code is on one side of it. A with block on a picked target is such a branch too: its body runs
        or not as the pick says (a target that may be noone), so what is reached from inside it without leaving
        through its end, and not from after it, is under the pick. `before`: a run's stacks (Fn.run), the branches that run reaches
        alone; None: every branch of the code. A branch on a value one of those ways pushed (flows) is a branch on a
        pick too: the ways are found until no more are."""
        ins, n = self.ins, len(self.ins)

        def reach(start, branch):
            if (start, branch) not in self.reached:
                self.reached[start, branch] = walk(start, branch)
            return self.reached[start, branch]

        def walk(start, branch):
            stops = branch if isinstance(branch, tuple) else (branch,)
            seen, todo = set(), [start]
            while todo:
                k = todo.pop()
                if k in seen or k in stops or not 0 <= k < n:
                    continue
                seen.add(k)
                x = ins[k]
                if x[0] in ('bf', 'bt', 'pushenv'):
                    todo.extend((k + 1, x[1]))
                elif x[0] == 'b':
                    todo.append(x[1])
                elif x[0] == 'popenv':
                    todo.extend([k + 1] if x[1] is None else [k + 1, x[1]])
                elif x[0] not in ('ret', 'exit'):
                    todo.append(k + 1)
            return seen

        out, size = set(), -1
        while len(out) != size:
            size = len(out)
            flow = self.flows(out)
            for b, x in enumerate(ins):
                if x[0] in ('bf', 'bt') and (before is None or before[b] is not None) and self.from_pick(b, flow):
                    out |= reach(b + 1, b) ^ reach(x[1], b)
                if x[0] == 'pushenv' and (before is None or before[b] is not None) and self.from_pick(b, flow):
                    # (x[1]: the block's popenv, where the block is left and where no instance goes straight to)
                    ends = isinstance(x[1], int) and 0 <= x[1] < n and ins[x[1]][0] == 'popenv'
                    out |= reach(b + 1, (b, x[1])) - reach(x[1] + 1, (b,)) if ends else reach(b + 1, (b,))
        return out


def _never_runs(facts, lookup, fn, i):
    """True when the builder can show the instruction at i never runs: it is inside an `if (global.g == n)`, entered
    only through that test, and the game's code never stores n in g (compose_code.var_numbers: every store of g
    anywhere is a whole number the builder reads, and none is n). The game's own debug switch is such a global: its
    blocks are in the data, and nothing in the data turns it on. Any other shape of test: False, and so when the
    test's branch can be reached another way (a jump to it or into the test). A game that can store a global by a
    name worked out at run time (compose_code.SETTERS) proves nothing this way: False."""
    memo = facts.__dict__.setdefault('_global_numbers', {})
    jumps = [(k, ins[1]) for k, ins in enumerate(fn.ins) if ins[0] in ('b', 'bf', 'bt', 'pushenv', 'popenv') and len(ins) > 1]
    for j in range(i):
        ins = fn.ins[j]
        if ins[0] != 'bf' or not isinstance(ins[1], int) or ins[1] <= i:
            continue
        at = [k for k in range(max(0, j - 5), j) if fn.ins[k] != ('conv',)][-3:]
        test = [fn.ins[k] for k in at]
        if len(test) != 3 or test[0][:2] != ('get', 'global') or len(test[0]) != 3 or test[1][0] != 'k' or test[2] != ('cmp', '=='):
            continue
        if any(j < t < ins[1] and not j < k < ins[1] for k, t in jumps if isinstance(t, int)):
            continue   # a jump from outside the block lands inside it
        if any(at[0] < t <= j for k, t in jumps if isinstance(t, int)):
            continue   # a jump lands on the branch or inside the test: the branch then reads a value that is not this test's
        name = test[0][2]
        if name not in memo:
            memo[name] = compose_code.var_numbers(facts, lookup, None, 'global', name, False)
        if memo[name] is not None and isinstance(test[1][1], (int, float)) and test[1][1] not in memo[name]:
            return True
    return False


SETTERS = compose_code.SETTERS   # the calls that store a variable by a name worked out as the game runs


def _condition(fn, c):
    """Where the value the instruction at c leaves is the condition of an `if`: (the branch's index, its target),
    the code between them running only when the value is true. The forms read: the value alone, compared as true
    (`== 1`, `!= 0`, `> 0`, `>= 1`), and either and-ed with other values. None for any other use of it (stored,
    passed on, negated, or-ed): the builder then does not know what the value leads to."""
    above = 0   # the values pushed over it
    for k in range(c + 1, len(fn.ins)):
        ins = fn.ins[k]
        op = ins[0]
        if op in ('k', 'get'):
            above += 1
        elif op in ('cmp', 'bin'):
            if above >= 2:
                above -= 1
                continue
            last = next(fn.ins[j] for j in range(k - 1, c, -1) if fn.ins[j] != ('conv',)) if above else None
            if op == 'bin' and ins[1] != 'and':
                return None
            if op == 'cmp' and (last is None or last[0] != 'k' or (ins[1], last[1]) not in (('==', 1), ('!=', 0), ('>', 0), ('>=', 1))):
                return None
            above = 0
        elif op == 'call':
            if above < ins[2]:
                return None
            above -= ins[2] - 1
        elif op in ('gets', 'geta', 'un'):
            need = 2 if op == 'geta' else 1 if op == 'gets' else 0
            if above < need or (op == 'un' and above == 0):
                return None
            above -= need - 1 if op != 'un' else 0
        elif op == 'bf':
            return (k, ins[1]) if above == 0 else None
        elif op != 'conv':
            return None
    return None


def _states_in(fn, lo, hi, into):
    """Adds each `a variable of the instance == a number` among the instructions [lo, hi) of fn to `into`
    ({variable: numbers}); returns the comparisons' indexes."""
    found = []
    for i in range(max(lo, 2), min(hi, len(fn.ins))):
        if (fn.ins[i] == ('cmp', '==') and fn.ins[i - 1][0] == 'k' and fn.ins[i - 2][:2] == ('get', 'self') and
                isinstance(fn.ins[i - 1][1], (int, float)) and not isinstance(fn.ins[i - 1][1], bool)):
            into.setdefault(fn.ins[i - 2][2], set()).add(float(fn.ins[i - 1][1]))
            found.append(i)
    return found


def _calls(facts, entry, seen, depth=0, deep=None, me=None, lost=None, runs=None, unread=None, made=False, limit=4):
    """Every call a code entry makes, the scripts it calls followed (`limit` deep): [(name, the Fn, instruction)].
    `deep`: a list that gets each script left unread because it is deeper. `unread`: a list that gets a line for
    each entry on the way that is code the builder cannot read: what such code calls is not known, so a caller
    that concludes anything from the calls it did not find has to look at this list.
    `me`: (lookup.ancestors, the objects the instance that runs the entry can be: for an event, its object; the
    objects the scene can make live, or None). With it the code those calls run is followed as scripts are:
    event_user and event_perform run the event of the instance's object or of any parent of it,
    event_perform_object the named object's, script_execute the script of that index. In a with block the instance
    is another one (_with_objects), and in a script called from the block; where the builder cannot name its
    object it is any object the scene can make live, and the event of each of them is followed. `lost` gets a
    line for each call that cannot be followed: an argument that is no constant, or an event run in such a block
    when `me` names no live objects. `seen` gets each entry read: its name, or with `me` (its name, the
    objects). `made` (with `me`): the events a call runs by making or unmaking an instance are followed too
    (_made), each as the instance it is run for."""
    key = entry if me is None else (entry, me[1])
    if key in seen:
        return []
    if depth > limit:
        if deep is not None:
            deep.append(entry)
        return []
    seen.add(key)
    try:
        fn = facts.fn(entry)
    except compose_code.Cannot as e:
        if unread is not None:
            unread.append('%s is code the builder cannot read (%s)' % (entry, e))
        return []
    out = []
    runs = {} if runs is None else runs
    selves = _selves(facts, fn, me, runs) if me is not None else None
    for i, ins in enumerate(fn.ins):
        if ins[0] != 'call':
            continue
        out.append((ins[1], fn, i))
        mine = selves[i] if selves is not None else None
        for entry2 in _targets(facts, entry, fn, i, mine, lost, runs):
            out.extend(_calls(facts, entry2, seen, depth + 1, deep, mine, lost, runs, unread=unread, made=made, limit=limit))
        for entry2, me2 in _made(facts, entry, fn, i, mine, lost, runs) if made else ():
            out.extend(_calls(facts, entry2, seen, depth + 1, deep, me2, lost, runs, unread=unread, made=made, limit=limit))
    return out


def _args(fn, i, cache):
    """The arguments of the call at instruction i, as the run reads them (None when it cannot be run)."""
    before = _run(fn, cache)
    if before is None or before[i] is None:
        return None
    n = fn.ins[i][2]
    return list(reversed(before[i][len(before[i]) - n:])) if n else []


def code_hazards(facts, lookup, soul):
    """The objects whose own events test a collision against a SOUL object, directly or in a script they call; and
    {object: why} for each whose test the
    builder cannot read (the object tested is no constant, the code cannot be run or cannot be read at all, or it
    calls scripts deeper than the builder follows). Those are neither: a hazard missed loses its top-copy rule and an effect taken for one
    loses its top copy, so the scene says which it is (compose_pack.build_scene). A test against the object's own
    kind (object_index) is no test of the SOUL. Children are added by the caller.
    Every event is scanned, Collision included: the ledger has a Collision event's own target, but its body can test
    another object (a spear's wall Collision that tests for the SOUL and deals damage).
    """
    if facts is None:
        return set(), {}
    cached = facts.__dict__.setdefault('_code_hazards', {})
    key = tuple(sorted(soul))
    if key in cached:
        return cached[key]
    family = set()
    for o in soul:
        family.update(lookup.ancestors(o))
    out, unknown, runs = set(), {}, {}
    for obj, events in enumerate(facts.events):
        for kind, _sub, entry in events:
            if obj in out:   # (Create and Destroy too; Collision bodies too)
                continue
            deep, unread = [], []
            for name, fn, i in _calls(facts, entry, set(), deep=deep, unread=unread):
                if name not in COLLISION_CALLS:
                    continue
                args, at = _args(fn, i, runs), COLLISION_CALLS[name]
                who = args[at] if args is not None and len(args) > at else None
                if who is not None and who[0] == 'k' and who[1] != -3:   # -3: `all`, the SOUL among them
                    if who[1] in family:
                        out.add(obj)
                        break
                elif who != ('var', 'self', 'object_index'):
                    unknown.setdefault(obj, '%s tests %s against an object the builder cannot read' % (entry, name))
            if deep:
                unknown.setdefault(obj, '%s calls scripts deeper than the builder follows (%s)' % (entry, deep[0]))
            if unread:   # code that is not read may test anything
                unknown.setdefault(obj, unread[0] if unread[0].startswith(entry + ' ') else '%s runs %s' % (entry, unread[0]))
    cached[key] = out, {o: why for o, why in unknown.items() if o not in out}
    return cached[key]


def hazard_class(names, lookup, every_entries, ledger_hazards, soul_bit):
    """Every object that can hurt the SOUL, as the build can tell: the ledger's attackers (a Collision event against
    the SOUL), the objects whose events (any, a Collision's body too) test a collision against it, what descends from a bullet
    parent, and the children of all of those."""
    soul = {o for o, cls in every_entries if cls & soul_bit}
    own = set(ledger_hazards) | code_hazards(getattr(names, 'facts', None), lookup, soul)[0]
    own |= {lookup.objects[n] for n in BULLET_PARENTS if n in lookup.objects}
    own -= {a for o in soul for a in lookup.ancestors(o)}
    return {i for i in range(len(names.objects)) if own.intersection(lookup.ancestors(i))}


# What ends or takes the player's life (damage_reach): a write of these globals, these
# calls (the attempt is over: the "_pl" segments' death, obj_heart_pl), a go to one of these rooms or to a room the
# code does not name, or making one of these objects.
DAMAGE_GLOBALS = ('hp', 'km')
DAMAGE_CALLS = ('room_restart', 'game_restart')
GAMEOVER_ROOMS, GAMEOVER_OBJECTS = ('room_gameover',), ('obj_gameover',)


def _damage_in(facts, fn, runs, rooms, over, makes, uncertain):
    """Whether fn has a damage sink where it can run (an instruction the run cannot reach is taken as one too, and so
    is code the run cannot follow); adds to `makes` each object a create or a change in it makes, and returns True
    (a sink) for one whose object it cannot read."""
    before = _run(fn, runs)
    if before is None:
        uncertain.add('unreadable execution')
        return True  # no proof about an event whose instructions cannot be evaluated
    stores = None
    hit = False
    for i, ins in enumerate(fn.ins):
        op = ins[0]
        if op == 'set' and ins[1] == 'global' and ins[2] in DAMAGE_GLOBALS:
            hit = True
        elif op in ('sets', 'seta', 'seti') and ins[1] in DAMAGE_GLOBALS:
            if stores is None:
                stores = {s[0]: s[1] for s in fn.stores(before)}
            if stores.get(i) in ('global', None):   # (None: the instance is not known, or the write is not reached)
                hit = True
        elif op != 'call':
            continue
        elif (ins[1] in compose_code.SETTERS or
              (compose_code.OPAQUE.match(ins[1]) and ins[1] not in ('asset_get_index', 'event_perform_object'))):
            # A setter can address the globals by name. Opaque execution can perform
            # an arbitrary write or create. event_perform_object was followed by _calls.
            uncertain.add('indirect write or opaque call: ' + ins[1])
            hit = True
        elif ins[1] in DAMAGE_CALLS:
            hit = True
        elif ins[1] == 'room_goto':
            args = _args(fn, i, runs)
            to = args[0] if args else None
            if to is None or to[0] != 'k' or to[1] in rooms:
                hit = True
        elif ins[1] in compose_code.CREATES:
            made = _made_object(facts, fn, i, _args(fn, i, runs), runs)
            if made is None or made in over:
                if made is None:
                    uncertain.add('unknown created object')
                hit = True
            else:
                makes.add(made)
    return hit


def damage_reach(names, lookup, every_entries, cls, soul_bit, conservative=None):
    """The objects of `cls` (hazard_class) that can hurt the SOUL by a reading of their code:
    the drawing class of an object of `cls` that cannot is an effect's, not a hazard's. Whether an object
    can hurt the SOUL for the hold answer (compose.h Compose_isHazard) is `cls`'s, unchanged.
    An object reaches damage when its events (its parents' too) or the SOUL's Collision events against it, followed
    through the scripts and events they run and the instances they make (_calls), have a sink (_damage_in), or make
    an object that itself reaches damage. That last is a greatest fixed point: every object starts as one that
    reaches damage, and one whose code has no sink and makes none that still does is dropped, until none is (a cycle
    of objects that make each other with no sink stays). Fail-closed, an object reaches damage where the builder
    cannot read it all: code it cannot read or run, scripts deeper than it follows, a call it cannot follow, an
    object it makes that it cannot name; and where no readable code makes the object and no room places it (who
    makes it, and what that code does, are not known). Without the game's code, `cls` whole."""
    facts = getattr(names, 'facts', None)
    cls = set(cls)
    if facts is None or not cls:
        if conservative is not None and facts is None:
            conservative.update((o, ['no game code']) for o in cls)
        return cls
    soul = {o for o, c in every_entries if c & soul_bit}
    live = frozenset(range(len(names.objects)))
    rooms = {i for i, r in enumerate(names.rooms) if r in GAMEOVER_ROOMS}
    over = {i for i, o in enumerate(names.objects) if o in GAMEOVER_OBJECTS}
    runs = {}
    made = {o for placed in facts.placed for o in placed}
    for entry in facts.code:
        try:
            fn = facts.fn(entry)
        except compose_code.Cannot:
            continue
        for i, ins in enumerate(fn.ins):
            if ins[0] == 'call' and ins[1] in compose_code.CREATES:
                o = _made_object(facts, fn, i, _args(fn, i, runs), runs)
                if o is not None:
                    made.add(o)
    direct, makes = {}, {}
    for obj in sorted(cls):
        fam = set(lookup.ancestors(obj))
        entries = [(entry, obj) for a in lookup.ancestors(obj) for _k, _s, entry in facts.events[a]]
        entries += [(entry, s) for s in sorted(soul) for a in lookup.ancestors(s) for kind, sub, entry in facts.events[a]
                    if kind == COLLISION_EVENT and sub in fam]
        seen, deep, lost, unread = set(), [], [], []
        for entry, me in entries:
            _calls(facts, entry, seen, deep=deep, me=(lookup.ancestors, (me,), live), lost=lost, runs=runs, unread=unread, made=True)
        uncertain = {reason for reason, applies in (('call depth', deep), ('unresolved call', lost), ('unreadable entry', unread),
                                                     ('no known creator or room placement', obj not in made)) if applies}
        hit, out = bool(uncertain), set()
        for key in seen:
            try:
                fn = facts.fn(key[0])
            except compose_code.Cannot:
                hit = True
                continue
            hit = _damage_in(facts, fn, runs, rooms, over, out, uncertain) or hit
        direct[obj], makes[obj] = hit, out
        if conservative is not None and uncertain:
            conservative[obj] = sorted(uncertain)
    keep = cls
    while True:
        nxt = {o for o in keep if direct[o] or makes[o] & keep}
        if nxt == keep:
            return keep
        keep = nxt


def requires(pred, probe):
    """Whether a start predicate (Ext.node's forms) holds only while `probe` reads true: the probe itself, a list or
    "all" with a term that requires it, an "any" whose every alternative requires it, or the negation of "!probe".
    Any other form (a negation of a compound, "hold_resumed", another probe) does not."""
    if isinstance(pred, str):
        return pred == probe
    if isinstance(pred, list):
        return any(requires(p, probe) for p in pred)
    if isinstance(pred, dict) and len(pred) == 1:
        (k, v), = pred.items()
        if k == 'all' and isinstance(v, list):
            return any(requires(p, probe) for p in v)
        if k == 'any' and isinstance(v, list):
            return bool(v) and all(requires(p, probe) for p in v)
        if k == 'not':
            return v == '!' + probe
    return False


def gated_starts(spec):
    """[(what, start)]: every start a phase's declaration can take under any switches (set_phases): its own `start`
    when no alt_start is picked, and per alt_start the start OR the alternative ("adds": true) or the alternative in
    its stead."""
    start = spec.get('start')
    out = [('start', start)]
    alts = spec.get('alt_start', {})
    for k, a in sorted(alts.items() if isinstance(alts, dict) else ()):
        alt = a.get('start') if isinstance(a, dict) else None
        out.append(('alt_start %s' % k, {'any': [start, alt]} if isinstance(a, dict) and a.get('adds') else alt))
    return out


def check_gated(where, gated, gate):
    """Each phase that names its play's attack gate (Ext._holds: `gate`, [(phase, gated_starts)]) against that gate
    (the play entry's flight "gate", or None): the play has a gate, and every start the phase can take under any of the
    scene's switches requires the gate's latch (`requires`), so on every turn the phase descends the gate holds the
    attack."""
    for name, starts in gated:
        if not isinstance(gate, dict) or not isinstance(gate.get('latch'), str):
            raise ValueError('%s: phase %s gate: the play has no attack gate' % (where, name))
        for what, start in starts:
            if not requires(start, gate['latch']):
                raise ValueError('%s: phase %s gate: its %s does not require the gate\'s latch %s, so it can descend on a '
                                 'turn the gate leaves open' % (where, name, what, gate['latch']))


def hazard_unknown(names, lookup, every_entries, soul_bit):
    """{object: why}: each object whose own code or a parent's has a collision test the builder cannot read
    (code_hazards). The SOUL's own family is left out: it is no hazard whatever it tests."""
    soul = {o for o, cls in every_entries if cls & soul_bit}
    unknown = code_hazards(getattr(names, 'facts', None), lookup, soul)[1]
    family = {a for o in soul for a in lookup.ancestors(o)}
    out = {}
    for i in range(len(names.objects)):
        why = next((unknown[a] for a in lookup.ancestors(i) if a in unknown), None)
        if why is not None and not family.intersection(lookup.ancestors(i)):
            out[i] = why
    return out


# A call that puts pixels down (a clear is not one, and the calls that set or read the draw state are not).
DRAWS = re.compile(r'^draw_(?!clear|set_|get_|enable_)')


class Ext:
    """One scene's schema 4 parts."""

    def __init__(self, scene, compose):
        self.s, self.where = scene, scene.where
        self.used = False                  # whether the scene needs the ext block at all
        self.nodes, self.node_ids = [], {}
        self.phases, self.phase_bits, self.all_phases = [], {}, set()
        self.rules, self.holds, self.hold_ids, self.numbers = [], [], [], []
        # The scene's declared play (its id) and the starting phases whose deadline its attack gate keeps: (phase,
        # the phase's start terms). build_scene checks each against the play's gate once the play is resolved.
        self.play, self.gated = compose.get('play'), []
        self.tests, self.edges = [], 0
        self.reads, self.covered, self.said_step, self.rows_values = {}, {}, set(), {}
        self.direct = {}   # a probe read as it stands (read_direct): what reads it
        self.counters = {}   # a probe: the slots it reads as the counter of an attack form with no word (_counter_read)
        self.word = False   # the probe being read says "sample": "after_step" of every value it names in place
        self.moment = False   # the test being read is taken at one moment (one_moment)
        self.worded = {}   # a probe: the slots it reads under the word "sample": "after_step" (check_writers: on_word)
        # A declared probe of an element picked by a probe: that probe's name as this declaration has it. (Two
        # declarations of one element share its slot, and each names the selector in its own words: one may say
        # "sample": "after_step" of it and the other not. A value named in place carries its own: _selector.)
        self.index_by = {}
        self.line_row = self.lift_row = self.edge_probe = self.group_placement = NONE
        self.lift_gap = self.landed_lift = 0
        self.press, self.presentation = {}, set()
        self.frame_reads = []   # (what, the probe names it reads) of each predicate a frame's draws are placed by
        self.live_slots = {}    # the slot of each {"live": [objects]} made, by its objects (_live): it has no name
        self.finale, self.enemy, self.enemy_group, self.rest_only = None, None, False, {}
        self.fade_reach = None  # {crossfade phase: the placements a draw can get in it} (Scene.crossfade_reach); None: all
        self.rest_panels = None
        self.one, self.side_probe = None, NONE   # the follow's one-panel place ("hg"), and the probe of its panel
        self.touch_while = 0   # ComposePackExt.touchWhile: 0 without "touch_whole"; NONE (always) or the `while` slot with it
        # A `while` needs the block for its slot: when nothing else of the scene does (`used` stays False), the block is
        # marked whileOnly and the composer reads none of it (stylus Off steps the scene as
        # the one without the `while`, which has no block)
        self.while_used = False
        sw = compose.get('switches', {})
        if not isinstance(sw, dict) or not all(isinstance(k, str) and isinstance(v, (str, bool, int)) for k, v in sw.items()):
            raise ValueError('%s: bad switches %r' % (self.where, sw))
        self.switches = dict(sw)
        self.switch_named = {}   # switch: the values a phase's or a resolver's "switch" (or an alt_start) names
        self.values = {}
        values = compose.get('values', {})
        if not isinstance(values, dict):
            raise ValueError('%s: bad values %r' % (self.where, values))
        for name, v in values.items():
            self.values[name] = self._value(name, v)
        if 'follow' in compose:
            self._follow(compose['follow'])

    # --- switches and values ---
    def switched(self, spec, what):
        """Whether a phase or a resolver's "switch" matches the scene's switches (no "switch": it always does)."""
        sw = spec.get('switch', {})
        if not isinstance(sw, dict) or not sw:
            if 'switch' in spec:
                raise ValueError('%s: %s: bad switch %r' % (self.where, what, sw))
            return True
        for k, v in sw.items():
            if k not in self.switches:
                raise ValueError('%s: %s: switch %r is not one of the scene\'s switches' % (self.where, what, k))
            if isinstance(v, str):
                self.switch_named.setdefault(k, set()).add(v)
        return all(self.switches[k] == v and type(self.switches[k]) is type(v) for k, v in sw.items())

    def check_frame_reads(self):
        """A probe sampled for the hold decision (a press, a probe sampled after Draw, a hold's `before`) is not
        sampled when a frame is composed: there it reads 0, on every frame the game runs. A resolver's `when`
        that reads one would be false whatever the game does."""
        s = self.s
        for what, names in self.frame_reads:
            ends = sorted(n for n in names if s.probes[s.slot(n)][P_SAMPLE] & SAMPLE_END)
            if ends:
                raise ValueError('%s: %s reads %s, sampled for the hold decision (a press, `sample` "after_draw" or a hold\'s '
                                 '`before`): it is not sampled when a frame is placed' % (self.where, what, ', '.join(ends)))

    def check_crossfade(self):
        """A phase that fades both copies of a group plane at once (a crossfade) is built only where each copy shows
        the run on its own panel and in its own rows alone. While both fade, a
        draw with pieces on both copies goes to the group target once, over the hull of both copies' rows, and each
        copy shows the run in all of its own rows: a copy cut otherwise than the other would show the other's rows,
        or the rows between two cuts, and two copies on one panel would lay the run there twice.
        compose_pack.Scene.crossfade_faults names every placement where that can happen, of those a draw can get in
        that phase's frames (fade_reach) or, without it, of the whole scene; one refuses the phase. (The rest copy on
        the top panel and the landed copy on the bottom, both whole or both cut at one rule: each copy shows its own
        rows on its own panel.)"""
        for i, ph in self.crossfades():
            faults = self.s.crossfade_faults(self.group_placement, None if self.fade_reach is None else self.fade_reach[i])
            if faults:
                raise ValueError('%s: phase %s fades both copies of plane %s at once, and its alpha_mode is "group": placement %d '
                                 '%s. Place the rest copy on the top panel and the landed copy on the bottom, both whole or '
                                 'cut at one rule, fade one copy a phase (fade out, then in), or declare the plane '
                                 '"alpha_mode": "per_draw"'
                                 % (self.where, ph['name'], self.enemy['plane'], faults[0][0], faults[0][1]))

    def crossfades(self):
        """[(phase index, phase)] of the phases that fade both copies of a group plane at once (check_crossfade)."""
        # LAB CARRIER: one exact form is a cut, not a crossfade: the two copies
        # swap complementary endpoints in one Step (rest 255 -> 0 with landed 0 -> 255, or the reverse), each ramp one
        # frame. A phase is entered at t 1 and its alpha is the ramp's at min(t, frames) (compose.c), so its only frame
        # shows one copy whole and the other gone. Every other phase that ramps both copies (1/N, N/1, N/N, same
        # direction) is still held to crossfade_faults.
        swaps = ([(255, 0, 1), (0, 255, 1)], [(0, 255, 1), (255, 0, 1)])
        return [(i, ph) for i, ph in enumerate(getattr(self, '_order', ())) if self.enemy_group and
                ph['kind'] == PHASE_TIMED and ph['ramp'][0][2] and ph['ramp'][1][2] and
                [tuple(r) for r in ph['ramp']] not in swaps]

    def check_switches(self):
        """A switch set to a word picks among the phases and resolvers that name that word. A word none of them
        names picks nothing: every phase of the other words is left out and the scene builds without them, or the
        switch does nothing at all. Either way the file says something the build does not do. (A true/false or a
        number is a toggle: what it leaves out is what it is for.)"""
        for k, v in sorted(self.switches.items()):
            if isinstance(v, str) and v not in self.switch_named.get(k, ()):
                named = sorted(self.switch_named.get(k, ()))
                raise ValueError('%s: switch %r is %r, which no phase or resolver names (%s)' % (
                    self.where, k, v, 'they name ' + ', '.join(map(repr, named)) if named else 'none names this switch'))

    def _value(self, name, v):
        if _is_int(v, 1, ROWS):
            return v
        if not isinstance(v, dict) or v.get('derive') != 'alpha_step_frames':
            raise ValueError('%s: value %s: a whole number 1-%d, or {"derive": "alpha_step_frames", ...}, not %r' % (self.where, name, ROWS, v))
        # "count" is the author's note on how the frames are counted; the count itself is below.
        target = v.get('target')
        if (set(v) - {'count'} != {'derive', 'object', 'event', 'target', 'check'} or not isinstance(v.get('count', ''), str) or
                v['event'] != 'draw' or not isinstance(target, dict) or set(target) != {'object', 'var'} or
                not isinstance(target['var'], str) or not isinstance(v['check'], (str, int)) or isinstance(v['check'], bool)):
            raise ValueError('%s: value %s: bad derive %r' % (self.where, name, v))
        s = self.s
        obj, tobj = s.lookup.one_object(v['object']), s.lookup.one_object(target['object'])
        facts = getattr(s.names, 'facts', None)
        if facts is None:
            raise ValueError('%s: value %s: the data has no code to derive it from' % (self.where, name))
        steps = set()
        for o in s.lookup.ancestors(obj):
            for kind, sub, entry in facts.events[o]:
                if (kind, sub) != (8, 0):
                    continue
                try:
                    fn = facts.fn(entry)
                    stores = fn.stores(fn.run())
                except compose_code.Cannot as e:
                    raise ValueError('%s: value %s: %s' % (self.where, name, e)) from e
                for i, scope, var, index, _value in stores:
                    if var != target['var'] or index is not None or scope not in (tobj, None):
                        continue
                    # `a.var -= k`: the constant, a subtraction, then the store (conversions between them).
                    back = [fn.ins[j] for j in range(max(0, i - 6), i)]
                    sub_at = next((j for j in range(len(back) - 1, -1, -1) if back[j] == ('bin', 'sub')), None)
                    k = next((back[j][1] for j in range(sub_at - 1, -1, -1) if back[j][0] == 'k'), None) if sub_at is not None else None
                    if isinstance(k, (int, float)) and not isinstance(k, bool) and k > 0:
                        steps.add(float(k))
                    else:
                        steps.add(None)
            if steps:
                break
        if len(steps) != 1 or None in steps:
            raise ValueError('%s: value %s: the Draw event of %s does not subtract one constant from %s.%s (found %s)'
                             % (self.where, name, v['object'], target['object'], target['var'], sorted(steps, key=str)))
        step, a, frames = steps.pop(), 1.0, 0
        while int(a * 255 + 0.5) > 0 and frames <= ROWS:
            a -= step
            frames += 1
        check = v['check'] if isinstance(v['check'], int) else v['check'].split(':')[0].strip()
        if not str(check).isdigit() or int(check) != frames or not 1 <= frames <= ROWS:
            raise ValueError('%s: value %s: derived %d frames (a step of %r), the check says %r' % (self.where, name, frames, step, v['check']))
        return frames

    def _follow(self, f):
        """"follow": the one form built. The arena glides between where the scene's lift puts it and the native
        bottom (lift 0); an "enemy" plane has a copy at rest and a copy at the landed place."""
        if (not isinstance(f, dict) or set(f) - FOLLOW_KEYS or f.get('catch_up') is not True or f.get('planes') != ['arena'] or
                f.get('landed') != 'native_bottom' or f.get('hinge') != 'console' or f.get('rest_panels', 'both') not in ('top', 'both')):
            raise ValueError('%s: bad follow %r (the form built: catch_up true, planes ["arena"], landed "native_bottom", '
                             'hinge "console")' % (self.where, f))
        self.used = True
        self.rest_panels = f.get('rest_panels')
        e = f.get('enemy')
        if e is not None:
            if (not isinstance(e, dict) or set(e) != {'plane', 'landed'} or not isinstance(e['plane'], str) or
                    not isinstance(e['landed'], dict) or set(e['landed']) - {'dx'} != {'panel', 'dy', 'rows'} or e['landed']['panel'] != 'bottom'):
                raise ValueError('%s: bad follow enemy %r' % (self.where, e))
            self.enemy = e
        if 'hg' in f:
            self._one_panel(f['hg'])

    def _one_panel(self, hg):
        """follow.hg, the one-panel place: the whole PC frame on one panel at 1:1. {"id", "panel": {"probe": a named
        probe, not 0 for the bottom panel; "latch": the phase whose entry reads it}, "bottom" and "top": {"arena":
        "native_bottom" | "native_top", "enemy": the enemy plane's copy there, "other": {"panel": the other panel,
        "as": the plane whose pieces on that panel a draw placed on "other" keeps}}, "places": {name: "other" |
        {"as": "arena", "rows": [r0, r1]}}}. On the bottom panel it is the landed place. On the top panel the arena
        and the HUD ride there together (compose.h, "The one-panel place")."""
        def side(v, panel, other):
            return (isinstance(v, dict) and set(v) == {'arena', 'enemy', 'other'} and v['arena'] == 'native_' + panel and
                    isinstance(v['enemy'], dict) and v['enemy'].get('panel') == panel and isinstance(v['other'], dict) and
                    set(v['other']) == {'panel', 'as'} and v['other']['panel'] == other and isinstance(v['other']['as'], str))

        if (not isinstance(hg, dict) or set(hg) != {'id', 'panel', 'bottom', 'top', 'places'} or not isinstance(hg['panel'], dict) or
                set(hg['panel']) != {'probe', 'latch'} or not all(isinstance(v, str) for v in hg['panel'].values()) or
                not side(hg['bottom'], 'bottom', 'top') or not side(hg['top'], 'top', 'bottom') or not isinstance(hg['places'], dict)):
            raise ValueError('%s: bad follow.hg %r (the form built: {"id", "panel": {"probe", "latch"}, "bottom" and "top": '
                             '{"arena": "native_bottom" | "native_top", "enemy", "other": {"panel", "as"}}, "places"})' % (self.where, hg))
        if self.enemy is None or hg['bottom']['enemy'] != self.enemy['landed']:
            raise ValueError('%s: follow.hg on the bottom panel is the landed place: its enemy copy is the follow\'s '
                             'enemy.landed, %r' % (self.where, self.enemy and self.enemy['landed']))
        self.one = hg
    def probe(self, name, p):
        """A schema 4 probe form: True when p is one (and it is declared now)."""
        s, keys = self.s, set(p) - {'name'}
        if keys == {'presentation'} and p['presentation'] is True:
            s._add_probe(name, PROBE_NAMED, sample=SAMPLE_PRESENTATION)
            self.presentation.add(name)
        elif keys == {'sample'} and p['sample'] in ('after_step', 'after_draw'):
            s._add_probe(name, PROBE_NAMED, sample=SAMPLE_END if p['sample'] == 'after_draw' else 0)
        elif keys == {'press'}:
            press = p['press']
            how = 'control' if isinstance(press, dict) and 'control' in press else 'key'
            when = press.get('when') if isinstance(press, dict) else None
            if (not isinstance(press, dict) or set(press) - {'when'} != {'object', how} or
                    not _is_int(press[how], 0 if how == 'control' else 1, 254) or
                    ('when' in press and (not isinstance(when, dict) or set(when) != {'var', 'is'} or not isinstance(when['var'], str) or
                                          not when['var'] or len(when['var']) > 23 or not when['var'].isascii() or
                                          isinstance(when['is'], bool) or not isinstance(when['is'], (int, float))))):
                raise ValueError('%s: bad press probe %r ({"object": who takes the press, "key": the keyboard key 1-254 or '
                                 '"control": the index the game\'s control check is called with, and "when": {"var": the '
                                 'taker\'s variable, "is": the number it holds when the press counts})' % (self.where, p))
            obj = s.lookup.one_object(press['object'])
            states, gap = self._key_tested(name, obj, press[how], CONTROL_CALLS if how == 'control' else KEY_CALLS)
            told = '; '.join('%s with %s' % (v, ', '.join('%g' % n for n in sorted(states[v]))) for v in sorted(states))
            # One press, several things: a writer turns a page on it or ends the speech, by its own state. The probe
            # says which of them it is, or it would be any of them.
            if states and when is None:
                raise ValueError('%s: probe %s: the code of %s that takes the press does different things by its state (it '
                                 'compares %s). Say the state this press is for: "when": {"var", "is"}'
                                 % (self.where, name, press['object'], told))
            if when is not None and float(when['is']) not in states.get(when['var'], ()):
                raise ValueError('%s: probe %s: the code of %s that takes the press does not compare %s with %g (it compares %s)'
                                 % (self.where, name, press['object'], when['var'], when['is'], told or 'no variable of its own'))
            # With no state named, the press counts whatever the taker's state: code on its path that the builder
            # could not follow may tell states apart.
            if when is None and gap is not None:
                raise ValueError('%s: probe %s: the builder cannot follow all the code of %s that takes the press (%s), so it '
                                 'cannot tell whether the press does different things by the object\'s state'
                                 % (self.where, name, press['object'], gap))
            gate = (0, 0)
            if when is not None:
                var = '~v.%d.%s' % (obj, when['var'])
                gate = (s.slot(var) if s.has(var) else s._add_probe(var, PROBE_VAR, 0, obj, stored=when['var']), 1)
            s._add_probe(name, PROBE_PRESS, 0, obj,
                         gate + (press[how], PRESS_CONTROL if how == 'control' else PRESS_KEY, float(when['is']) if when is not None else 0.0),
                         sample=SAMPLE_END)
            self.press[name] = (obj, how, press[how])
        elif keys - {'sample'} == {'global_latch'}:
            # Its globals are named in place, so the word is the probe's own, of each of them.
            if self._sample(name, p):
                raise ValueError('%s: probe %s: a global_latch is worked out with the frame ("sample": "after_step" says '
                                 'its globals after the Step are the ones meant)' % (self.where, name))
            self.word = 'sample' in p
            try:
                self._global_latch(name, p['global_latch'])
            finally:
                self.word = False
        elif keys == {'next_attack'}:
            self._next_attack(name, p['next_attack'])
        elif keys - {'index', 'sample'} == {'global'}:
            end = self._sample(name, p)
            self._global(p['global'], p.get('index'), name=name, sample=end, where='probe %s' % name)
            if 'sample' in p and not end:
                self.said_step.add(name)
        elif keys - {'index', 'sample'} == {'var', 'object'}:
            end = self._sample(name, p)
            self._var(p['object'], p['var'], p.get('index'), name=name, sample=end, where='probe %s' % name)
            if 'sample' in p and not end:
                self.said_step.add(name)
        elif keys - {'then', 'else', 'sample'} == {'test'} and ('then' in keys) == ('else' in keys):
            end = self._sample(name, p)
            run = _Run()
            self._test(p['test'], name, run, bool(end))
            at = NONE
            if 'then' in p:
                at = self._numbers([self._number(p[k], name) for k in ('then', 'else')])
            s._add_probe(name, PROBE_COND, latch=(0, 0, len(run.tests), at, 0.0), sample=end, first=self._run(name, run))
        elif keys - {'sample'} == {'latch'}:
            self._latch(name, p['latch'], self._sample(name, p))
        elif keys == {'rows'}:
            self._rows(name, p['rows'])
        elif keys == {'ramp'}:
            self._ramp(name, p['ramp'])
        else:
            return False
        self.used = True
        return True

    # --- the operators (composer layout revision 10): tests over probes, and the probes worked out of them ---
    def _sample(self, name, p):
        v = p.get('sample', 'after_step')
        if v not in ('after_step', 'after_draw'):
            raise ValueError('%s: probe %s: sample is "after_step" (with the frame) or "after_draw" (for the hold '
                             'decision), not %r' % (self.where, name, v))
        return SAMPLE_END if v == 'after_draw' else 0

    def _number(self, v, name):
        if isinstance(v, bool) or not isinstance(v, (int, float)) or v != v or abs(v) > 16777216:
            raise ValueError('%s: probe %s: bad number %r' % (self.where, name, v))
        return _binary32(v)

    def _numbers(self, values):
        """Where these numbers are in the scene's numbers (added when they are not there yet)."""
        n = len(values)
        for at in range(len(self.numbers) - n + 1):
            if self.numbers[at:at + n] == values:
                return at
        at = len(self.numbers)
        self.numbers.extend(values)
        if len(self.numbers) > MAX_NUMBERS:
            raise ValueError('%s: more than %d numbers in the scene\'s value tests' % (self.where, MAX_NUMBERS))
        return at

    def _run(self, name, run):
        """Appends a worked-out probe's run to the scene's tests (in slot order: call it as the probe is added);
        returns where it starts."""
        first = len(self.tests)
        self.tests.extend(run.tests)
        if len(run.tests) > MAX_RUN or len(self.tests) > MAX_TESTS:
            raise ValueError('%s: probe %s: more than %d tests in one probe, or %d in the scene' % (self.where, name, MAX_RUN, MAX_TESTS))
        return first

    def _facts(self):
        return getattr(self.s.names, 'facts', None)

    def _known(self, scope, vname, what):
        """A game variable a probe names must be one the game's code uses: a name it has not is a scene this data
        does not have (compose_pack.Unresolved), as an object's name is."""
        facts = self._facts()
        if facts is None:
            return
        names = compose_code.var_names(facts)
        if vname not in names[0 if scope == 'global' else 1]:
            import compose_pack
            raise compose_pack.Unresolved('%s %s (%s)' % ('global' if scope == 'global' else 'variable', vname, what))

    def _index(self, index, sample, what):
        """A probe's "index": (the element's number or -1, the slot of the probe that holds it or NONE, its key)."""
        s = self.s
        if index is None:
            return -1, NONE, ''
        if _is_int(index, 0, 1 << 20):
            return index, NONE, '[%d]' % index
        if isinstance(index, dict) and set(index) == {'probe'} and s.has(index['probe']):
            slot = s.slot(index['probe'])   # (read when the element is: _reads)
            p = s.probes[slot]
            if p[P_KIND] in (PROBE_GLOBAL, PROBE_VAR, PROBE_INSTANCE, PROBE_COUNT) and (p[P_SAMPLE] & SAMPLE_END) == sample:
                self._index_name = index['probe']
                return -1, slot, '[@%d]' % slot
            raise ValueError('%s: %s: the index probe %s must be a sampled probe (a global, a variable, an instance\'s '
                             'anchor or a count), sampled where this one is' % (self.where, what, index['probe']))
        raise ValueError('%s: %s: bad index %r (a whole number from 0, or {"probe": a probe declared before})' % (self.where, what, index))

    def _stored(self, vname, what):
        if not isinstance(vname, str) or not vname or len(vname) > 23 or not vname.isascii():
            raise ValueError('%s: %s: bad variable name %r' % (self.where, what, vname))
        return vname

    def _global(self, gname, index=None, name=None, sample=0, where=None):
        """The slot of the probe of a game global (or of one element of it): one per global, element and sample
        point, whether a declared probe (`name`) or a test that names the global in place asked first."""
        s = self.s
        if not isinstance(gname, str) or not gname or len(gname) > 23 or not gname.isascii():
            raise ValueError('%s: bad global name %r' % (self.where, gname))
        number, at, tag = self._index(index, sample, where or 'global %s' % gname)
        own = '~g.' + gname + tag + ('~end' if sample else '')
        if not s.has(own):
            self._known('global', gname, where or name or own)
            s._add_probe(name or own, PROBE_GLOBAL, stored=gname, sample=sample, index_probe=at, index=number)
            s.alias(own, name or own)
        if name is not None:
            s.alias(name, own)
            if at != NONE:
                self.index_by[name] = self._index_name
        return s.slot(own)

    def _var(self, oname, vname, index=None, name=None, sample=0, where=None):
        """The same for a variable of an object's instance."""
        s = self.s
        what = where or 'variable %s' % vname
        self._stored(vname, what)
        if vname in INSTANCE_BUILTINS:
            import compose_pack
            raise ValueError('%s: %s: %s is the runtime\'s own instance variable, not one the game\'s code makes: an '
                             'instance probe reads those ({"object", "anchor": %s})' % (
                                 self.where, what, vname, ', '.join('"%s"' % a for a in sorted(compose_pack.ANCHORS))))
        obj = s.lookup.one_object(oname)
        number, at, tag = self._index(index, sample, what)
        own = '~v.%d.%s%s%s' % (obj, vname, tag, '~end' if sample else '')
        if not s.has(own):
            self._known('self', vname, what)
            s._add_probe(name or own, PROBE_VAR, 0, obj, stored=vname, sample=sample, index_probe=at, index=number)
            s.alias(own, name or own)
        if name is not None:
            s.alias(name, own)
            if at != NONE:
                self.index_by[name] = self._index_name
        return s.slot(own)

    def one_moment(self, read, what):
        """A next_attack answers for the turn the counter's next step begins: 1 from the step of the turn before to
        the turn's own. A read after that step is of the turn after (the box would go down for an attack that is
        not this turn's, and stay for the one that is). So it is no level: a test, a start, a `when` that reads it
        as it stands is refused. It is taken at one moment, the "if" of a latch rule that fires on an edge
        ("becomes", or "from" and "to"), and the latch is what the rest reads. The builder cannot show that the
        moment comes before the counter's step: that is the declaration's to get right, and a record of one turn
        shows it."""
        s = self.s
        if s.probes[s.slot(read)][P_KIND] == PROBE_SET and self.moment:
            # The author's word that the moment comes before the counter's step (layout revision 14: the scene's
            # "on_word", what a gate reports of a scene admitted on a claim the builder did not check).
            self._claim({'word': 'one_moment', 'probe': what[len(self.where) + 2:] if what.startswith(self.where + ': ') else what,
                         'reads': read})
        if s.probes[s.slot(read)][P_KIND] == PROBE_SET and not self.moment:
            raise ValueError('%s: %s reads %s, a next_attack, as it stands: it is 1 from the step of the turn before to the '
                             'turn\'s own step of the counter, so a read after that step answers for the turn after. Take '
                             'it at one moment before that step, the "if" of a latch rule with "becomes" or "from" and "to" '
                             '(the commit), and read the latch'
                             % (self.where, what[len(self.where) + 2:] if what.startswith(self.where + ': ') else what, read))

    def _operand(self, v, name, end):
        """The slot of what a test reads: a probe declared before (its name), or a value of the game named in
        place: {"global": name}, {"var": name, "object": name} (each with an "index"), {"count": [objects]}."""
        s = self.s
        if isinstance(v, str):
            slot = s.slot(v)   # (the caller registers the read: _reads, by the test's own word)
            if slot is None:
                raise ValueError('%s: probe %s: %r names no probe declared before it' % (self.where, name, v))
            self.one_moment(v, 'probe %s' % name)
            flags = s.probes[slot][P_SAMPLE]
            if flags & SAMPLE_PRESENTATION:
                raise ValueError('%s: probe %s reads %s, the port\'s own copy\'s: a hold takes that one as met where it '
                                 'stands in a phase\'s start, and a value worked out of it would not follow. Name it in '
                                 'the start itself' % (self.where, name, v))
            if flags & SAMPLE_END and not end:
                raise ValueError('%s: probe %s reads %s, sampled after the Draw: it is worked out with the frame, before '
                                 'that. Give it "sample": "after_draw" too, or read a probe sampled with the frame'
                                 % (self.where, name, v))
            return slot
        if isinstance(v, dict) and set(v) - {'index'} == {'global'}:
            return self._global(v['global'], v.get('index'), where='probe %s' % name)
        if isinstance(v, dict) and set(v) - {'index'} == {'var', 'object'}:
            return self._var(v['object'], v['var'], v.get('index'), where='probe %s' % name)
        if isinstance(v, dict) and set(v) == {'count'} and isinstance(v['count'], list) and v['count']:
            members = set()
            for n in v['count']:
                members |= s.lookup.family(n)
            if not members:
                raise ValueError('%s: probe %s: %r counts nothing' % (self.where, name, v))
            key = '~c.' + ','.join(map(str, sorted(members)))
            if s.has(key):
                return s.slot(key)
            slot = s._add_probe(key, PROBE_COUNT, 0, len(s.sets), stored='~c%d' % len(s.sets))
            s.sets.extend([len(members)] + sorted(members))
            return slot
        raise ValueError('%s: probe %s: bad operand %r (a probe\'s name, {"global": name}, {"var": name, "object": name} '
                         'or {"count": [objects]})' % (self.where, name, v))

    def _live(self, objects, name):
        """The slot of {"live": [objects]}: whether any instance of these objects (and their children) is live. It is
        a count the pack reads as that truth and as nothing else (COUNT_ANY: the port may stop at the first one it
        finds), so it is a test and no operand: it has no name, and nothing compares it with a number. (The name
        its slot is listed under, for a sampler's table, is no name Scene.has, slot or read answer to.)"""
        s = self.s
        if not isinstance(objects, list) or not objects or not all(isinstance(n, str) for n in objects):
            raise ValueError('%s: probe %s: bad live %r (a list of objects)' % (self.where, name, objects))
        members = set()
        for n in objects:
            members |= s.lookup.family(n)
        if not members:
            raise ValueError('%s: probe %s: %r names no object' % (self.where, name, objects))
        key = '~a.' + ','.join(map(str, sorted(members)))
        if key in self.live_slots:
            return self.live_slots[key]
        slot = self.live_slots[key] = s._add_probe(key, PROBE_COUNT, COUNT_ANY, len(s.sets), stored='~a%d' % len(s.sets))
        s.sets.extend([len(members)] + sorted(members))
        return slot

    def read_direct(self, name, slot, what):
        """Notes that `what` reads the declared probe `name` as it stands (Scene.read: every such read comes here). A
        value of the game's it reads with the frame is one check_writers looks for a Draw event's write of: an
        instance's own value, a global, a variable, and the two a latched probe is worked out of. The way through
        is the probe's own "sample": "after_step". (A worked-out probe's reads are its own, noted where it is
        declared; a count and the port's own probes are no stored value.)"""
        had = len(self.reads.get(name, ()))
        self._reads(name, slot, by=name)
        if len(self.reads.get(name, ())) > had:
            # (a phase's readers name themselves with the scene before them: the refusal says the scene once)
            self.direct.setdefault(name, what[len(self.where) + 2:] if what.startswith(self.where + ': ') else what)

    def _selector(self, by):
        """The name of the probe that picks the element a read is of, as the read's own words give it: `by` is the
        operand as the declaration has it, a declared probe's name or a value named in place. None when it names
        none (the selector is then read with no word of its own)."""
        if isinstance(by, dict):
            return by['index'].get('probe') if isinstance(by.get('index'), dict) else None
        return self.index_by.get(by) if isinstance(by, str) else None

    def _reads(self, name, slot, numbers=(), by=None):
        """Notes that the worked-out probe `name` reads slot: for check_writers (a Draw event that writes it changes
        what the draws after it are placed by; not when it reads it as `by`, a declared probe that says "sample":
        "after_step", or in a probe that says so of all it reads), and now, that each number an equality names is
        one the code stores there. An element picked by another probe reads that probe too, and a latched probe is
        read as the two values it is worked out of: its instance's place and speed (under the latched probe's own
        word, `by`)."""
        s = self.s
        p = s.probes[slot]
        if p[P_KIND] == PROBE_LATCHED:
            for source in (p[P_PREV], p[P_SPEED]):
                self._reads(name, source, by=by)
            return
        said = (isinstance(by, str) and by in self.said_step) or self.word
        if p[P_KIND] == PROBE_INSTANCE:
            # An instance's own value is a game value too: its alarm, its place, whether it is seen (check_writers).
            (self.worded if said else self.reads).setdefault(name, []).append(slot)
            return
        if p[P_KIND] not in (PROBE_GLOBAL, PROBE_VAR):
            return
        if p[P_INDEX_PROBE] != NONE:
            self._reads(name, p[P_INDEX_PROBE], by=self._selector(by))   # which element: the selector's value
        vname = p[P_NAME].decode('ascii')
        scope = 'global' if p[P_KIND] == PROBE_GLOBAL else 'self'
        plain = p[P_INDEX] == -1 and p[P_INDEX_PROBE] == NONE
        facts = self._facts()
        if numbers and plain and facts is not None:
            memo = facts.__dict__.setdefault('_held_numbers', {})
            key = (scope, p[P_OBJ] if scope == 'self' else None, vname)
            if key not in memo:
                try:
                    memo[key] = compose_code.var_numbers(facts, s.lookup, key[1], scope, vname, False)
                except compose_code.Cannot:
                    memo[key] = None
            held = memo[key]
            for n in numbers:
                if held is not None and n not in held:
                    raise ValueError('%s: probe %s compares %s%s with %g, and the game\'s code never stores that there (it '
                                     'stores %s)' % (self.where, name, 'global.' if scope == 'global' else s.names.objects[p[P_OBJ]] + '.',
                                                     vname, n, ', '.join('%d' % h for h in sorted(held))))
        (self.worded if said else self.reads).setdefault(name, []).append(slot)

    def _claim(self, claim):
        """An author's word the scene rests on, in its on_word once."""
        if claim not in self.s.on_word:
            self.s.on_word.append(claim)

    def _test(self, t, name, run, end):
        """Adds the tests of T to the run; returns its own index there. T: a probe's name ("!name": not) or a game
        value named in place (it is not 0); {"not": T}; {"all": [T]}; {"any": [T]}; [a, op, b] with op one of
        == != < <= > >=, a an operand and b a number or an operand; [a, op, b, plus] for a against b + plus;
        [a, "in", [numbers]]; {"attack_turn": {next_attack's keys}}: the object's counter holds a value whose own turn
        creates the attack (the values the builder reads from the code)."""
        where = self.where
        if isinstance(t, str) and t.startswith('!') and not t.startswith('!!'):
            return run.add(T_NOT, self._test(t[1:], name, run, end))
        if isinstance(t, dict) and set(t) == {'live'}:
            slot = self._live(t['live'], name)
            self._reads(name, slot, by=t)   # (as any operand's: a count has no writer _reads knows of today)
            return run.add(T_ON, slot)
        if isinstance(t, str) or (isinstance(t, dict) and set(t) & {'global', 'var', 'count'}):
            slot = self._operand(t, name, end)
            self._reads(name, slot, by=t)
            return run.add(T_ON, slot)
        if isinstance(t, dict) and len(t) == 1:
            (k, v), = t.items()
            if k == 'not':
                return run.add(T_NOT, self._test(v, name, run, end))
            if k == 'attack_turn':
                # the counter holds a value whose own turn creates the attack (next_attack's values, not one less)
                # (as next_attack: the counter's writers are the turn code the values were read from)
                _obj, slot, values = self._attack_values(name, v, 'attack_turn')
                self.s.attack_turns.setdefault(name, []).append(values)
                self._counter_read(name, slot, v)
                at = run.add(T_EQ, slot, NONE, float(values[0]))
                for n in values[1:]:
                    at = run.add(T_ANY, at, run.add(T_EQ, slot, NONE, float(n)))
                return at
            if k in ('all', 'any') and isinstance(v, list) and v:
                ids = [self._test(x, name, run, end) for x in v]
                at = ids[0]
                for i in ids[1:]:
                    at = run.add(T_ALL if k == 'all' else T_ANY, at, i)
                return at
        if isinstance(t, list) and len(t) == 3 and t[1] == 'in' and isinstance(t[2], list) and t[2]:
            slot = self._operand(t[0], name, end)
            numbers = [self._number(n, name) for n in t[2]]
            self._reads(name, slot, numbers, by=t[0])
            at = run.add(T_EQ, slot, NONE, numbers[0])
            for n in numbers[1:]:
                at = run.add(T_ANY, at, run.add(T_EQ, slot, NONE, n))
            return at
        if isinstance(t, list) and len(t) in (3, 4) and isinstance(t[1], str) and t[1] in TEST_OPS:
            slot = self._operand(t[0], name, end)
            op = TEST_OPS[t[1]]
            if isinstance(t[2], (str, dict)):
                other = self._operand(t[2], name, end)
                plus = self._number(t[3], name) if len(t) == 4 else 0.0
                self._reads(name, slot, by=t[0])
                self._reads(name, other, by=t[2])
                return run.add(op, slot, other, plus)
            if len(t) == 3:
                k = self._number(t[2], name)
                self._reads(name, slot, [k] if op == T_EQ else (), by=t[0])
                return run.add(op, slot, NONE, k)
        raise ValueError('%s: probe %s: bad test %r (a probe\'s name, {"not": T}, {"all": [T]}, {"any": [T]}, [a, op, b], '
                         '[a, op, b, plus] or [a, "in", [numbers]])' % (where, name, t))

    def _add_latch(self, name, run, rules, sample, zero=None):
        """The GLATCH probe `name` of these rules [(action, trigger, on, was, gate)] over the run."""
        s = self.s
        at = len(self.rules)
        for action, trigger, on, was, gate in rules:
            rise = 0
            if trigger != TRIGGER_LEVEL:
                if self.edges >= MAX_EDGES:
                    raise ValueError('%s: more than %d latch rules that remember the Step before' % (self.where, MAX_EDGES))
                rise, self.edges = self.edges, self.edges + 1
            self.rules.append((action, trigger, on, was, gate, rise))
        if len(self.rules) > MAX_RULES:
            raise ValueError('%s: more than %d latch rules' % (self.where, MAX_RULES))
        slot = s._add_probe(name, PROBE_GLATCH, latch=(at, len(rules), len(run.tests), 0, 0.0), sample=sample, first=self._run(name, run))
        # While the latch is held at 0 by a count, a write by one of the counted objects cannot set it.
        if zero is not None and s.probes[zero][P_KIND] == PROBE_COUNT:
            first = s.probes[zero][P_OBJ]
            self.covered[name] = set(s.sets[first + 1:first + 1 + s.sets[first]])
        return slot

    def _latch(self, name, g, sample):
        """{"set": [R], "clear": [R], "zero_while": T}. R: {"when": T} (while T holds), {"becomes": T} (on the Step T
        comes to hold) or {"from": T, "to": T} (on the Step `to` holds and `from` did at the Step before), each
        with an optional "if": T that must hold too."""
        if (not isinstance(g, dict) or set(g) - {'set', 'clear', 'zero_while'} or not isinstance(g.get('set'), list) or not g['set'] or
                not isinstance(g.get('clear', []), list)):
            raise ValueError('%s: probe %s: bad latch %r ({"set": [rules], "clear": [rules], "zero_while": test})' % (self.where, name, g))
        run, rules, end = _Run(), [], bool(sample)
        for action, key in ((RULE_CLEAR, 'clear'), (RULE_SET, 'set')):
            for r in g.get(key, []):
                form = set(r) - {'if'} if isinstance(r, dict) else None
                if form == {'when'}:
                    rule = (action, TRIGGER_LEVEL, self._test(r['when'], name, run, end), NONE)
                elif form == {'becomes'}:
                    rule = (action, TRIGGER_EDGE, self._test(r['becomes'], name, run, end), NONE)
                elif form == {'from', 'to'}:
                    rule = (action, TRIGGER_RISE, self._test(r['to'], name, run, end), self._test(r['from'], name, run, end))
                else:
                    raise ValueError('%s: probe %s: bad latch rule %r ({"when": T}, {"becomes": T} or {"from": T, "to": T}, '
                                     'each with an optional "if": T)' % (self.where, name, r))
                # (the "if" of a rule that fires on an edge is taken at that one frame: one_moment)
                self.moment = form != {'when'}
                try:
                    rules.append(rule + (self._test(r['if'], name, run, end) if 'if' in r else NONE,))
                finally:
                    self.moment = False
        zero = None
        if 'zero_while' in g:
            rules.append((RULE_ZERO, TRIGGER_LEVEL, self._test(g['zero_while'], name, run, end), NONE, NONE))
            zero = self.s.slot(g['zero_while'])
        self._add_latch(name, run, rules, sample, zero)

    def _rows(self, name, r):
        """{"centre": [probe, probe] or "row": probe, "against": "room_view" | "view", "less", "least", "under",
        "most", "missing", "zero_while": T}: whole rows from a box's place this frame. The row (the middle of the
        two probes' rows, or the one's) is taken from the top of the room's own view as the data has it
        ("room_view": a view the game shakes leaves it be) or of the view of the frame ("view"), in PC rows, less
        `less`. Under `least` (or no number) it is `under`; at `most` or over, `most`; between, the nearest whole
        row. `missing` while a probe has no live instance: a whole number (the declaration's evidence shows the
        game at that number then), or {"last": N}: the rows it last came to with every probe live, and N before the
        first such frame (one such probe a scene: the latch holds one). 0 while zero_while holds.
        With "follow" (_rows_follow) the probe is a lift that goes after those rows at a rate: a track."""
        s = self.s
        need = {'against', 'less', 'least', 'under', 'most', 'missing'}
        if (not isinstance(r, dict) or set(r) - {'zero_while', 'centre', 'row', 'follow'} != need or ('centre' in r) == ('row' in r) or
                r['against'] not in ('room_view', 'view')):
            raise ValueError('%s: probe %s: bad rows %r ({"centre": [probe, probe] or "row": probe, "against": "room_view" or '
                             '"view", "less", "least", "under", "most", "missing", and "zero_while": a test, "follow": a '
                             'track)' % (self.where, name, r))
        of = r['centre'] if 'centre' in r else [r['row']]
        if not isinstance(of, list) or len(of) != (2 if 'centre' in r else 1):
            raise ValueError('%s: probe %s: centre is of two probes' % (self.where, name))
        slots = [s.live_slot({'probe': n}, 'probe %s' % name) for n in of]
        for n, slot in zip(of, slots):   # (probes sampled with the frame: live_probe)
            self._reads(name, slot, by=n)
        whole = {k: r[k] for k in ('least', 'under', 'most', 'missing')}
        last = isinstance(r['missing'], dict)
        if last:
            if set(r['missing']) != {'last'}:
                raise ValueError('%s: probe %s: bad missing %r (a whole number, or {"last": the rows before the first frame '
                                 'with every probe live})' % (self.where, name, r['missing']))
            whole['missing'] = r['missing']['last']
            if any(p[P_KIND] == PROBE_ROWS and p[P_STEPS] & ROWS_LAST for p in s.probes):
                raise ValueError('%s: probe %s: one rows probe a scene keeps its last value' % (self.where, name))
        if not all(_is_int(v, -ROWS, ROWS) for v in whole.values()) or whole['least'] > whole['most']:
            raise ValueError('%s: probe %s: least, under, most and missing are whole rows from -%d to %d, least not over most'
                             % (self.where, name, ROWS, ROWS))
        top = 0.0
        if r['against'] == 'room_view':
            facts = self._facts()
            if facts is None:
                raise ValueError('%s: probe %s: the data has no room view to take the rows against' % (self.where, name))
            try:
                top = float(compose_code.view_of(facts, s.room, s.names.rooms[s.room])[0])
            except compose_code.Cannot as e:
                raise ValueError('%s: probe %s: %s' % (self.where, name, e)) from e
        run = _Run()
        track = self._rows_follow(name, r['follow'], last) if 'follow' in r else None
        veto = NONE
        if 'zero_while' in r:
            veto = self._test(r['zero_while'], name, run, False)
            zero = s.slot(r['zero_while'])
            # (not a track's: its lift is not 0 at once under the veto, and it reads its other tests all the while)
            if zero is not None and s.probes[zero][P_KIND] == PROBE_COUNT and track is None:
                first = s.probes[zero][P_OBJ]
                self.covered[name] = set(s.sets[first + 1:first + 1 + s.sets[first]])
        numbers = [self._number(r['less'], name), top, float(whole['least']), float(whole['under']), float(whole['most']),
                   float(whole['missing']), 0.0]
        values = {whole['under'], whole['missing'], 0} | set(range(whole['least'], whole['most'] + 1))
        anchor, named = 0, [NONE] * 4
        if track is not None:
            # A track's tests are named one by one (the veto too: the run's last test is nothing special), and
            # its lift passes through every row between the ones it can be sent to.
            anchor = ROWS_TRACK
            for k, t in enumerate(track['tests']):
                if t is not None:
                    named[k] = self._test(t, name, run, False)
            numbers += [float(n) for n in track['numbers']]
            values |= set(track['rows'])
            values = set(range(min(values), max(values) + 1))
        at = self._numbers(numbers)
        self.rows_values[name] = sorted(values)
        if len(run.tests) > ROWS_RUN:
            raise ValueError('%s: probe %s: more than %d tests in a rows probe' % (self.where, name, ROWS_RUN))
        s._add_probe(name, PROBE_ROWS, anchor,
                     latch=(slots[0], slots[1] if len(slots) == 2 else NONE,
                            len(run.tests) | (ROWS_VIEW if r['against'] == 'view' else 0) | (ROWS_LAST if last else 0), at, 0.0),
                     first=self._run(name, run), index_probe=veto if track is not None else NONE,
                     index=struct.unpack('<i', bytes(named))[0])

    def _ramp(self, name, r):
        """A ramp probe (compose_pack.h RAMP, COMPOSE_FEATURE3_PROBE_ALPHA): {"of": a probe declared before it and
        sampled with the frame, "from": a number, "to": another}. Its value is how far `of` is from `from` to `to`, held
        in [0, 1]; none while `of` has none. A resolver's "alpha" names it: the row's pieces take it as their alpha."""
        s = self.s
        if (not isinstance(r, dict) or set(r) != {'of', 'from', 'to'} or not isinstance(r['of'], str) or
                self._number(r['from'], name) == self._number(r['to'], name)):
            # (as binary32, the rule of compose.c sceneOk; _number's bound keeps their difference finite)
            raise ValueError('%s: probe %s: bad ramp %r ({"of": a probe, "from": a number, "to": another number})'
                             % (self.where, name, r))
        slot = self._operand(r['of'], name, False)
        self._reads(name, slot, by=r['of'])
        at = self._numbers([self._number(r['from'], name), self._number(r['to'], name)])
        if sum(p[P_KIND] == PROBE_RAMP for p in s.probes) >= CHANNEL_RAMPS:
            raise ValueError('%s: probe %s: more than %d ramp probes in a scene' % (self.where, name, CHANNEL_RAMPS))
        s._add_probe(name, PROBE_RAMP, latch=(slot, 0, 0, at, 0.0), first=self._run(name, _Run()))

    def _rows_follow(self, name, f, last):
        """A rows probe's "follow": {"rise": N, "fall": N, "cap": {"rows": N, "while": T}, "falls_whole_while": T,
        "no_rise_while": T, "snap": {"rows": N, "while": T}} (the two rates are needed). The probe is then the
        lift itself, which goes after the rows its box wants, one move a Step of the game:
          - it starts at `missing`'s {"last": N}, and stays there on its first Step with the box live (the lift the
            port handed over), but for a fall while falls_whole_while holds;
          - while cap's test holds the wanted rows are at most cap's rows (zero_while: they are 0);
          - then it rises by `rise` rows a Step at most and falls by `fall`; while falls_whole_while holds a fall is
            whole, in that Step; while no_rise_while holds it does not rise;
          - while snap's test holds it is at snap's rows at once;
          - a Step with a border not live moves nothing, whatever holds, and a held frame is no Step.
        Returns {'tests': [cap's, falls_whole_while, no_rise_while, snap's] (None: not given), 'numbers': [rise,
        fall, cap's rows, snap's rows], 'rows': the rows cap and snap name}."""
        both = lambda v: isinstance(v, dict) and set(v) == {'rows', 'while'} and _is_int(v['rows'], -ROWS, ROWS)
        if (not isinstance(f, dict) or set(f) - {'cap', 'falls_whole_while', 'no_rise_while', 'snap'} != {'rise', 'fall'} or
                not all(_is_int(f[k], 0, ROWS) for k in ('rise', 'fall')) or not all(both(f[k]) for k in ('cap', 'snap') if k in f)):
            raise ValueError('%s: probe %s: bad follow %r ({"rise": rows a Step, "fall": rows a Step, and "cap": {"rows", '
                             '"while": test}, "falls_whole_while": test, "no_rise_while": test, "snap": {"rows", "while": '
                             'test}; rows are whole, from -%d to %d, a rate from 0)' % (self.where, name, f, ROWS, ROWS))
        if not last:
            raise ValueError('%s: probe %s: a rows probe that follows starts at a row: "missing": {"last": the row}'
                             % (self.where, name))
        return {'tests': [f['cap']['while'] if 'cap' in f else None, f.get('falls_whole_while'), f.get('no_rise_while'),
                          f['snap']['while'] if 'snap' in f else None],
                'numbers': [f['rise'], f['fall'], f['cap']['rows'] if 'cap' in f else 0, f['snap']['rows'] if 'snap' in f else 0],
                'rows': [f[k]['rows'] for k in ('cap', 'snap') if k in f]}

    def lift_values(self, name):
        """The whole rows a probe can come to when it is a scene's lift: a ROWS probe's, a COND's two numbers. None
        for a probe that is no such thing."""
        s = self.s
        p = s.probes[s.slot(name)]
        if p[P_KIND] == PROBE_ROWS:
            return self.rows_values[name]
        if p[P_KIND] == PROBE_COND and p[P_LATCHED] != NONE:
            return self.numbers[p[P_LATCHED]:p[P_LATCHED] + 2]
        return None

    def _key_tested(self, name, obj, key, calls):
        """The press probe's object must itself take the press, or the port would hold on a press the game ignores
        (a test of the pressed edge in a Create event, with the release
        tested in the Step, is no taker: the hold would miss). A taker is a test of that key's or control's
        pressed edge that is the condition of an `if` (_condition), in the code a Step or a Draw event of the object
        or of a parent runs every frame: the event's own, the scripts it calls and the events it runs. Returns the
        states the press's path tells apart, {a variable of the object: the numbers it is compared with}: the
        comparisons in the test's own condition, in what the `if` holds and everything that runs from there, and
        in each `if` around the test or around a call on the way to it. A comparison anywhere else in those events
        is no state of the press. Second value: why a path may be missing from them (code the builder could not
        follow), or None."""
        s = self.s
        facts = getattr(s.names, 'facts', None)
        if facts is None:
            raise ValueError('%s: probe %s: the data has no code to check the key against' % (self.where, name))
        runs, memo, gaps, elsewhere = {}, {}, [], []
        label = lambda: '%s %d' % ('control' if calls is CONTROL_CALLS else 'key', key)

        def tests(fn, i):
            if fn.ins[i][0] != 'call' or fn.ins[i][1] not in calls:
                return False
            args = _args(fn, i, runs)
            return bool(args) and args[0] is not None and args[0][0] == 'k' and args[0][1] == key

        def merge(a, b):
            for var, numbers in b.items():
                a.setdefault(var, set()).update(numbers)
            return a

        def held(entry, fn, lo, hi, selves):
            """The states in the instructions [lo, hi) of fn and in all they run."""
            out, seen, deep = {}, set(), []
            _states_in(fn, lo, hi, out)
            for i in range(lo, min(hi, len(fn.ins))):
                if fn.ins[i][0] == 'call':
                    for entry2 in _targets(facts, entry, fn, i, selves[i], gaps, runs):
                        _calls(facts, entry2, seen, deep=deep, me=selves[i], lost=gaps, runs=runs, unread=gaps)
            gaps.extend('%s calls scripts deeper than the builder follows (%s)' % (entry, d) for d in deep)
            for entry2 in sorted({k[0] for k in seen}):
                try:
                    fn2 = facts.fn(entry2)
                except compose_code.Cannot:
                    continue
                _states_in(fn2, 0, len(fn2.ins), out)
            return out

        def walk(entry, me):
            """The states of the press's paths through this entry, or None when nothing in it takes the press."""
            k = (entry, me[1])
            if k in memo:
                return memo[k]
            memo[k] = None
            try:
                fn = facts.fn(entry)
            except compose_code.Cannot as e:
                gaps.append('%s is code the builder cannot read (%s)' % (entry, e))
                return None
            selves = _selves(facts, fn, me, runs)
            # Each state comparison of the entry: (its index, the `if` it is the condition of, the variable, the number).
            guards = [(m, _condition(fn, m), fn.ins[m - 2][2], float(fn.ins[m - 1][1])) for m in _states_in(fn, 0, len(fn.ins), {})]
            found = None
            for i, ins in enumerate(fn.ins):
                if ins[0] != 'call':
                    continue
                sub = None
                if tests(fn, i):
                    cond = _condition(fn, i)
                    if cond is None:
                        elsewhere.append('%s tests it where the test is not the condition of an `if`' % entry)
                        continue
                    sub = held(entry, fn, i + 1, cond[1], selves)
                else:
                    for entry2 in _targets(facts, entry, fn, i, selves[i], gaps, runs):
                        got = walk(entry2, selves[i])
                        if got is not None:
                            sub = merge(sub or {}, got)
                if sub is not None:
                    for m, cond, var, number in guards:
                        if cond is not None and m < i < cond[1]:
                            sub.setdefault(var, set()).add(number)
                    found = merge(found or {}, sub)
            memo[k] = found
            return found

        states, family = None, s.lookup.ancestors(obj)
        for o in family:
            for kind, _sub, entry in facts.events[o]:
                if kind in PRESS_EVENTS:
                    got = walk(entry, (s.lookup.ancestors, (obj,), None))
                    if got is not None:
                        states = merge(states or {}, got)
        if states is None:
            # Say where the key is tested, if anywhere: the author's object may be right and its code not a form read.
            for o in family:
                for kind, _sub, entry in facts.events[o]:
                    if kind not in PRESS_EVENTS and any(tests(fn, i) for _n, fn, i in _calls(facts, entry, set())):
                        elsewhere.append('%s tests it, and is no Step or Draw event\'s code' % entry)
            raise ValueError('%s: probe %s: no Step or Draw event of %s (or code one runs) takes a press of %s: none tests it '
                             'with %s as the condition of an `if`%s' % (self.where, name, s.names.objects[obj], label(),
                                                                       ', '.join(sorted(calls)), ''.join(' (%s)' % e for e in elsewhere[:2])))
        return states, (gaps[0] if gaps else None)

    def _global_latch(self, name, g):
        """The first latch form, kept: {"set_any": {global: "positive"}, "set_rise": {global: [from, to]},
        "clear_all": {global: number}, "zero_while": probe}. It is a "latch" of these rules: set on the Step a
        global becomes greater than 0, or is `to` after `from`; cleared while every clear_all global is its number;
        held at 0 while the probe is not 0."""
        if not isinstance(g, dict) or set(g) - {'set_any', 'set_rise', 'clear_all', 'zero_while'} or not (set(g) & {'set_any', 'set_rise'}):
            raise ValueError('%s: bad global_latch %r' % (self.where, g))
        run, rules = _Run(), []
        for gname, v in g.get('set_any', {}).items():
            if v != 'positive':
                raise ValueError('%s: probe %s: set_any takes "positive", not %r' % (self.where, name, v))
            rules.append((RULE_SET, TRIGGER_EDGE, self._test([{'global': gname}, '>', 0], name, run, False), NONE, NONE))
        for gname, v in g.get('set_rise', {}).items():
            if not isinstance(v, list) or len(v) != 2:
                raise ValueError('%s: probe %s: set_rise takes [from, to], not %r' % (self.where, name, v))
            was, on = (self._test([{'global': gname}, '==', n], name, run, False) for n in v)
            rules.append((RULE_SET, TRIGGER_RISE, on, was, NONE))
        if g.get('clear_all'):
            rules.append((RULE_CLEAR, TRIGGER_LEVEL, self._test({'all': [[{'global': gname}, '==', v] for gname, v in g['clear_all'].items()]},
                                                                name, run, False), NONE, NONE))
        zero = None
        if 'zero_while' in g:
            zero = self.s.slot(g['zero_while'])
            if zero is None:
                raise ValueError('%s: probe %s: zero_while names no probe declared before it: %r' % (self.where, name, g['zero_while']))
            rules.append((RULE_ZERO, TRIGGER_LEVEL, self._test(g['zero_while'], name, run, False), NONE, NONE))
        self._add_latch(name, run, rules, 0, zero)

    def check_fading(self, facts, objects, label, live=None):
        """A fading copy's draws go to the group target at the game's own alpha, and the target is laid over the
        panel at the copy's (compose.h, COMPOSE_PANEL_GROUP). That is PC's picture times the copy's alpha only for
        ordinary draws into the screen. Refused, for an object whose draws can be on a fading plane:
        Draw code that sets a blend mode other than the normal one, that draws into a surface of the game's,
        or that clears and draws nothing (a clear is never placed: the plane would fade nothing of it)."""
        runs, live = {}, None if live is None else tuple(sorted(live))
        for obj in sorted(objects):
            for kind, _sub, entry in [e for o in self.s.lookup.ancestors(obj) for e in facts.events[o]]:
                if kind != 8:
                    continue
                deep, lost, unread = [], [], []
                calls = _calls(facts, entry, set(), deep=deep, me=(self.s.lookup.ancestors, (obj,), live), lost=lost, runs=runs,
                               unread=unread)
                where = '%s: %s is on a plane that fades, and its Draw code (%s)' % (self.where, label(obj), entry)
                if deep:
                    raise ValueError('%s calls scripts deeper than the builder follows (%s)' % (where, deep[0]))
                if unread:
                    raise ValueError('%s is or runs code the builder cannot read (%s)' % (where, unread[0]))
                if lost:
                    raise ValueError('%s runs code the builder cannot follow (%s)' % (where, lost[0]))
                for name, fn, i in calls:
                    if 'blend_mode' in name or 'blendmode' in name:
                        args = _args(fn, i, runs)
                        if name != 'draw_set_blend_mode' or not args or args[0] != ('k', 0):
                            raise ValueError('%s sets a blend mode other than the normal one (%s)' % (where, name))
                    elif name.startswith('surface_set_target'):
                        raise ValueError('%s draws into a surface of the game\'s (%s)' % (where, name))
                if any(c[0].startswith('draw_clear') for c in calls) and not any(DRAWS.match(c[0]) for c in calls):
                    raise ValueError('%s clears and draws nothing: a clear is not faded' % where)

    def check_writers(self, facts, objects, label):
        """A game value a worked-out probe tests with the frame is sampled after the Step. A Draw event that writes
        it changes what PC's draws after the write are drawn by, and the frame was placed by the value before it,
        whichever way the test then falls (a write a test can meet is seen a frame late; one it cannot meet leaves
        the test on for the frame). Refused, unless the probe is held at 0 while that writer lives (a zero_while
        that names a count of it), or the value's own probe says "sample": "after_step" (the author's word that the
        value at that point is the one meant). The Draw event's own code is read, the scripts it calls and the
        events it runs (_calls, with the objects given as the ones that can be live); code it cannot follow is
        refused too. A probe worked out after the Draw has no such frame. An instance's own value is written by a
        store of its variable (ANCHOR_STORES) and by the runtime's own calls that store it (CALL_STORES: motion_set
        and its like). The Create event of an instance the Draw code makes runs where the create stands, and the
        Destroy event of one it destroys: each is followed as that instance's code (_made). What a Create event
        stores in the instance just made counts as any write does: the frame's sample said the instance was not
        there, and PC draws an instance made in a Draw event in that same pass when its depth is ahead of the one
        drawing (the runner's drawbirthResume), which nothing here can tell. The author's word is the way through,
        case by case. A store through
        an instance the builder cannot name (`held.y = n`, an id number) may be any instance's: it counts against
        every instance's value of that name, and the way through is the same word on the probe."""
        s, runs, live = self.s, {}, tuple(sorted(objects))
        owners, worded = {}, {}
        for name, reads in self.reads.items():
            if s.probes[s.slot(name)][P_SAMPLE] & SAMPLE_END:
                continue
            owners[name] = reads
        # A read under the word "sample": "after_step" is let through: where a Draw event writes the value, the scene
        # rests on the word, and that is said (layout revision 14: the scene's "on_word", with the write).
        for name, reads in self.worded.items():
            if not s.probes[s.slot(name)][P_SAMPLE] & SAMPLE_END:
                worded[name] = reads
        if not owners and not worded:
            return

        def on_word(name, value, writer):
            self._claim({'word': 'after_step', 'probe': name, 'value': value, 'writer': writer})

        def stored(slot):
            """The names of the stores that change what the probe reads, and whether it is a global."""
            p = s.probes[slot]
            return (ANCHOR_STORES[p[P_ANCHOR]] if p[P_KIND] == PROBE_INSTANCE else (p[P_NAME].decode('ascii'),)), p[P_KIND] == PROBE_GLOBAL

        def way(name):
            """What the refusal of a probe read as it stands says to do: where the word goes. (The builder's own
            probe has no declaration to say it in: one of the same object and anchor is that probe.)"""
            p = s.probes[owners[name][0]]
            own = ('Declare a probe of %s\'s %s and give it' % (label(p[P_OBJ]), ANCHOR_STORES[p[P_ANCHOR]][0])
                   if name.startswith('~') and p[P_KIND] == PROBE_INSTANCE else 'Give the probe')
            return ('%s "sample": "after_step" (the value after the Step is the one meant), or read a latch that covers '
                    'the writer with zero_while' % own)

        wanted = {v for reads in list(owners.values()) + list(worded.values()) for slot in reads for v in stored(slot)[0]}
        # object: [(scope, variable, index, entry, in a with block the builder cannot name, the objects whose instance
        # runs the store, the Draw event's own entry, the runtime's call that stores it or None)],
        # or a line: not followed
        written = {}
        for obj in sorted(objects):
            out = []
            for kind, _sub, entry in [e for o in s.lookup.ancestors(obj) for e in facts.events[o]]:
                if kind != 8:
                    continue
                seen, deep, lost = set(), [], []
                _calls(facts, entry, seen, deep=deep, me=(s.lookup.ancestors, (obj,), live), lost=lost, runs=runs, made=True,
                       limit=WRITER_DEPTH)
                if deep or lost:
                    out = lost[0] if lost else '%s calls scripts deeper than the builder follows (%s)' % (entry, deep[0])
                    break
                # _calls says whose instance runs each entry it followed: the Draw's own (a script it calls, an event
                # it runs on itself), a with block's objects, or None where the builder cannot name them.
                for entry2, runners in sorted(seen, key=lambda e: (e[0], e[1] is None, e[1] or ())):
                    try:
                        fn = facts.fn(entry2)
                        by_name = any(ins[0] == 'call' and ins[1] in SETTERS for ins in fn.ins)
                        by_call = any(ins[0] == 'call' and wanted.intersection(CALL_STORES.get(ins[1], ())) for ins in fn.ins)
                        if not by_name and not by_call and not any(
                                ins[0] in ('set', 'sets', 'seta', 'seti') and ins[-1] in wanted for ins in fn.ins):
                            continue
                        before = fn.run()
                        stores = fn.stores(before)
                    except compose_code.Cannot as e:
                        if owners:
                            raise ValueError('%s: probe %s: a Draw event of %s is or runs code the builder cannot read (%s): it '
                                             'may write a value the probe is of' % (self.where, sorted(owners)[0], label(obj), e)) from e
                        # Only reads under the word: the scene rests on it, and says the code was not followed.
                        out = '%s is or runs code the builder cannot read (%s)' % (entry, e)
                        break
                    inside = compose_code._withs(fn)
                    # In a with block the builder can name (_with_objects), the block's instances run the store.
                    selves = _selves(facts, fn, (s.lookup.ancestors, runners, live), runs)
                    for i, scope, var, index, _value in stores:
                        if var in wanted and not _never_runs(facts, s.lookup, fn, i):
                            block = selves[i][1] if inside[i] and selves[i][1] != live else None
                            out.append((scope, var, index, entry2, inside[i] and block is None, block or runners, entry, None))
                    # A store by a name worked out as the game runs: of any name, in an instance nobody names here.
                    for i, call, _args in fn.calls(before) if by_name else ():
                        if call in SETTERS and not _never_runs(facts, s.lookup, fn, i):
                            out.extend((scope, None, '?', entry2, True, runners, entry, None) for scope in SETTERS[call])
                    # The runtime's own store, of the instance that calls it (which alarm, the builder does not read).
                    for i, call, _args in fn.calls(before) if by_call else ():
                        if wanted.intersection(CALL_STORES.get(call, ())) and not _never_runs(facts, s.lookup, fn, i):
                            block = selves[i][1] if inside[i] and selves[i][1] != live else None
                            out.extend(('self', var, '?', entry2, inside[i] and block is None, block or runners, entry, call)
                                       for var in CALL_STORES[call] if var in wanted)
                if isinstance(out, str):
                    break
            written[obj] = out
        for name, reads, word in sorted([(n, r, False) for n, r in owners.items()] + [(n, r, True) for n, r in worded.items()]):
            covered = self.covered.get(name, set())
            for obj in sorted(objects):
                if obj in covered:
                    continue
                if isinstance(written[obj], str) and word:
                    on_word(name, None, 'a Draw event of %s runs code the builder cannot follow (%s)' % (label(obj), written[obj]))
                    continue
                if isinstance(written[obj], str) and name in self.direct:
                    raise ValueError('%s: probe %s: a Draw event of %s runs code the builder cannot follow (%s): it may '
                                     'write the value %s reads with the frame. %s' % (
                                         self.where, name, label(obj), written[obj], self.direct[name], way(name)))
                if isinstance(written[obj], str):
                    raise ValueError('%s: probe %s: a Draw event of %s runs code the builder cannot follow (%s): it may '
                                     'write a global the latch tests. Cover the writer with zero_while' % (
                                         self.where, name, label(obj), written[obj]))
                for slot in reads:
                    p = s.probes[slot]
                    vnames, is_global = stored(slot)
                    for scope, var, index, entry2, loose, runners, entry, call in written[obj]:
                        if (var is not None and var not in vnames) or (scope == 'global') != is_global or scope in ('local', 'arg'):
                            continue
                        if not is_global:
                            # Whose variable the write is: the instance that runs the code (the Draw's own, or the one
                            # a with block around the call names), a named object's, or one the builder cannot name
                            # (a with block in the code itself, an instance held in a variable). It can be the
                            # probe's when one of those objects is of the probe's family.
                            # (a with block the builder could not name: an instance of any live object)
                            # (a number that is no object's index is an instance's id: whose, the builder cannot say)
                            who = ((live if loose else runners) if scope == 'self' else
                                   (scope,) if isinstance(scope, int) and 0 <= scope < len(facts.events) else None)
                            if who is not None and not any(
                                    p[P_OBJ] in s.lookup.ancestors(w) or w in s.lookup.ancestors(p[P_OBJ]) for w in who):
                                continue
                        if p[P_INDEX] != -1 and isinstance(index, int) and index != p[P_INDEX]:
                            continue
                        # The store may be in code the Draw event reaches (a script, an event it runs: of its own
                        # instance, or in a with block of another's): then both entries are named, and whether the
                        # one that runs it can be an instance of any live object.
                        via = '' if entry2 == entry else ', which %s reaches%s' % (
                            entry, ' in an instance of any live object' if runners is None or (
                                tuple(runners) == live and live != (obj,)) else '')
                        wrote = 'a Draw event of %s writes %s%s (%s%s)' % (
                            label(obj), 'global.' if is_global else '',
                            (var + ', by calling ' + call if call else var) or vnames[0] + ', by a name worked out as the game runs',
                            entry2, via)
                        if word:
                            on_word(name, ('global.' if is_global else label(p[P_OBJ]) + '.') + vnames[0], wrote)
                            continue
                        if name in self.direct:
                            raise ValueError('%s: probe %s: %s, a value %s reads with the frame: what PC draws after the write '
                                             'is drawn by the new value, and the frame was placed by the one before it. %s'
                                             % (self.where, name, wrote, self.direct[name], way(name)))
                        if slot in self.counters.get(name, ()):
                            raise ValueError('%s: probe %s: %s, the counter of its next_attack or attack_turn, read with the '
                                             'frame: what PC draws after the write is drawn by the new value, and the frame '
                                             'was placed by the one before it. Say "sample": "after_step" beside the counter '
                                             '(the value after the Step is the one meant)' % (self.where, name, wrote))
                        raise ValueError('%s: probe %s: %s, a value its tests read with the '
                                         'frame: what PC draws after the write is drawn by the new value, and the frame was '
                                         'placed by the one before it. Cover the writer with zero_while, give the value its '
                                         'own probe with "sample": "after_step" (the value after the Step is the one meant) '
                                         'and read it by that name, or work the test out after the Draw'
                                         % (self.where, name, wrote))

    def _next_attack(self, name, n):
        """{"object", "counter", "creates", "certain"}: 1 on a frame the object's counter holds a value whose next
        turn creates `creates`. The values are read from the object's own code: each number its events compare the
        counter with is tried, the turn's code run with the counter at that number. A value counts when that run
        reaches a create of the object that sits under no random pick (a branch on choose, random or irandom, on a
        script that calls one or on a variable one of them was stored to; in the code itself or around the call of
        the script the create is in). "certain": false also takes a create under such a pick, and a create whose
        object the builder cannot name."""
        s = self.s
        obj, slot, values = self._attack_values(name, n, 'next_attack')
        # The probe is sampled before the turn's own step of the counter: "next" is the value less one.
        at = len(self.numbers)
        self.numbers.extend(float(v - 1) for v in values)
        if len(self.numbers) > MAX_NUMBERS or len(values) > 255:
            raise ValueError('%s: more than %d numbers in the scene\'s value tests' % (self.where, MAX_NUMBERS))
        s._add_probe(name, PROBE_SET, latch=(slot, 0, at, len(values), 0.0))
        s.attack_values[name] = values
        self._counter_read(name, slot, n)

    def _counter_read(self, name, slot, n):
        """Notes that the probe `name` reads the counter of the attack form n (a next_attack's or an attack_turn's
        keys). The form names the counter itself, and no declared probe stands for it there: the author's word that
        its value after the Step is the one meant is the form's own, "sample": "after_step" beside the counter. It
        is of that read alone (another read of the counter in the same probe says its own)."""
        if 'sample' not in n:
            self.counters.setdefault(name, set()).add(slot)   # (what a refusal of the read says to do: check_writers)
        was, self.word = self.word, self.word or 'sample' in n
        try:
            self._reads(name, slot)
        finally:
            self.word = was

    def _attack_values(self, name, n, word):
        """(the object, the slot of its counter, the counter's values whose own turn creates `creates`), sorted."""
        s = self.s
        if (not isinstance(n, dict) or set(n) - {'certain', 'sample', 'phase'} != {'object', 'counter', 'creates'} or
                not isinstance(n['counter'], str) or not isinstance(n.get('certain', True), bool) or not n['counter'].isascii() or
                len(n['counter']) > 23 or n.get('sample', 'after_step') != 'after_step'):
            raise ValueError('%s: bad %s %r ({"object", "counter", "creates", and "certain": true or false, "sample": '
                             '"after_step", "phase": [globals]; the counter is read with the frame)' % (self.where, word, n))
        given = self._phase(name, n, word)
        obj, made = s.lookup.one_object(n['object']), s.lookup.one_object(n['creates'])
        facts = getattr(s.names, 'facts', None)
        if facts is None:
            raise ValueError('%s: probe %s: the data has no code to read the turns from' % (self.where, name))
        made_family = {i for i in range(len(s.names.objects)) if made in s.lookup.ancestors(i)}
        key = ('self', n['counter'])
        entries = [entry for o in s.lookup.ancestors(obj) for _k, _s, entry in facts.events[o]]
        constants, steps = set(), set()
        for entry in dict.fromkeys(entries):
            try:
                fn = facts.fn(entry)
            except compose_code.Cannot as e:
                raise ValueError('%s: probe %s: %s' % (self.where, name, e)) from e
            for i, ins in enumerate(fn.ins):
                back = [x for x in fn.ins[max(0, i - 6):i] if x[0] != 'conv']
                # a compare of the counter with a number: the two pushes, then the compare
                if ins[0] == 'cmp' and len(back) >= 2:
                    for var, k in ((back[-2], back[-1]), (back[-1], back[-2])):
                        if var[0] == 'get' and (var[1], var[2]) == key and k[0] == 'k' and _is_int(k[1], -1000000, 1000000):
                            constants.add(k[1])
                # the counter's own step: `counter += k`
                if ins[0] == 'set' and (ins[1], ins[2]) == key and len(back) >= 2 and back[-1] == ('bin', 'add'):
                    steps.add(back[-2][1] if back[-2][0] == 'k' else None)
        if not constants or steps != {1}:
            raise ValueError('%s: probe %s: %s.%s is no turn counter the builder can read (compared with %d numbers, steps %s)'
                             % (self.where, name, n['object'], n['counter'], len(constants), sorted(steps, key=str)))
        # The variables a pick is stored to in one entry and read in another (an instance's, a global): every
        # entry the object's code reaches, until no more are found.
        fresh = _fresh(facts, s.lookup.ancestors, list(dict.fromkeys(entries)), obj)

        def table(given):
            """The counter's values whose turn creates the attack, with those globals as the fight's phase."""
            shared, size = set(), -1
            while len(shared) != size:
                size = len(shared)
                # (an entry, whether an argument of its call is a pick, whether it is called under one)
                todo, seen = [(e, False, False) for e in dict.fromkeys(entries)], set()
                while todo:
                    state = todo.pop()
                    if state in seen:
                        continue
                    seen.add(state)
                    try:
                        picks = _Picks(facts, facts.fn(state[0]), state[1], shared, state[2], fresh, given)
                    except compose_code.Cannot:
                        continue
                    shared |= picks.shared()
                    todo.extend(picks.calls(state[2]))
            values = set()
            for v in sorted(constants):
                sure = maybe = False
                for entry in dict.fromkeys(entries):
                    # (an entry, whether it is reached only under a random pick, whether an argument of the call is one)
                    todo, seen = [(entry, False, False)], set()
                    while todo:
                        state = todo.pop()
                        if state in seen:
                            continue
                        seen.add(state)
                        e, under, args = state
                        a, b, calls = self._creates_at(facts, e, {key: v}, made_family, obj, args, shared, fresh, given)
                        # A create in a script called under a pick is under that pick.
                        sure, maybe = sure or (a and not under), maybe or b or (a and under)
                        todo.extend((e2, under or u, p) for e2, u, p in calls)
                if sure or (maybe and not n.get('certain', True)):
                    values.add(v)
            return values

        values = table(given)
        if not values:
            raise ValueError('%s: probe %s: no value of %s.%s creates %s' % (self.where, name, n['object'], n['counter'], n['creates']))
        if given:
            # The word is the author's, and nothing here checks it: it stands only where the turns rest on it. A name
            # the turns are the same without is refused, and the turns that rest on the word are said (the scene's
            # "on_word": what a gate reports of a scene admitted on a claim the builder did not check).
            bare = table(frozenset())
            for one in sorted(given):
                if (bare if len(given) == 1 else table(given - {one})) == values:
                    raise ValueError('%s: probe %s: the "phase" of its %s names global.%s, and the turns are the same without '
                                     'it (%s): take the name out (the word is for a turn that rests on it)'
                                     % (self.where, name, word, one[1], ', '.join(map(str, sorted(values)))))
            # The claim says which creates it is about, so that a gate can check them without the declaration: the
            # form, the counter and the object created. (One probe may hold several forms: each is its own claim.)
            claim = {'word': 'phase', 'probe': name, 'names': sorted('global.' + g for _, g in given), 'turns': sorted(values - bare),
                     'form': word, 'object': n['object'], 'counter': n['counter'], 'creates': n['creates']}
            if claim not in s.on_word:
                s.on_word.append(claim)
        var = '~v.%d.%s' % (obj, n['counter'])
        slot = s.slot(var) if s.has(var) else s._add_probe(var, PROBE_VAR, 0, obj, stored=n['counter'])
        return obj, slot, sorted(values)

    def _phase(self, name, n, word):
        """The attack form's "phase": [globals], as _Picks' `given`. The author's word that each is the fight's phase:
        a random pick may decide when its value changes, never which attack a turn makes. The builder cannot check
        it (a pick that decides when and one that decides what are the same code to it: a store one way of a branch
        on the pick, and a test of the variable around the create). It takes the word for the reads of those globals
        in this form's turns alone, and checks every other pick as without it."""
        if 'phase' not in n:
            return frozenset()
        names = n['phase']   # (a value given is a list: null is not "no word")
        if (not isinstance(names, list) or not names or not all(isinstance(g, str) for g in names) or len(set(names)) != len(names) or
                not all(re.fullmatch(r'global\.[A-Za-z_][A-Za-z0-9_]*', g) for g in names)):
            raise ValueError('%s: probe %s: bad phase %r in its %s (a list of globals, each "global.NAME", none twice)'
                             % (self.where, name, names, word))
        return frozenset(('global', g[len('global.'):]) for g in names)

    def _creates_at(self, facts, entry, bind, family, obj, args=False, shared=(), fresh=frozenset(), given=frozenset()):
        """(a create of one of `family` is reached under no random pick, one is reached under a random pick or cannot
        be named, the scripts the entry calls: [(entry, the call is under a random pick, an argument of it is a
        pick)]), for the entry run with `bind`. `args`: its own arguments are a pick; `shared`: the variables other
        entries store a pick to; `given`: the form's phase globals (_phase). Kept per data by the part of `bind` the
        entry reads (table asks again for each counter value, and each form of the fight asks again)."""
        memo = facts.__dict__.setdefault('_creates_at', {})
        try:
            fn = facts.fn(entry)
            bound = {k: v for k, v in bind.items() if any(x[0] == 'get' and (x[1], x[2]) == k for x in fn.ins)}
            key = (entry, tuple(sorted(bound.items())), frozenset(family), obj, args, frozenset(shared), fresh, given)
            if key in memo:
                sure, maybe, calls = memo[key]
                return sure, maybe, list(calls)
            before = fn.run(bound)
        except compose_code.Cannot:
            return False, True, []
        picks = _Picks(facts, fn, args, shared, fresh=fresh, given=given)
        under = picks.under(before)
        flow = picks.flows(under)   # (the branches this run reaches: a value carried from one of them)
        scripts = facts.__dict__.setdefault('_script_set', {s for s in facts.scripts if s})
        sure = maybe = False
        calls = []
        for i, name, values in fn.calls(before):
            if name in scripts:
                calls.append(('gml_Script_' + name, i in under, picks.from_pick(i, flow)))
            elif name == SCRIPT_CALL:
                if picks.indexed.get(i) is not None:
                    calls.append(('gml_Script_' + picks.indexed[i], i in under, picks.from_pick(i, flow)))
                else:
                    maybe = True   # a script nobody can name may make it: a create the builder cannot name
            if name not in compose_code.CREATES:
                continue
            v = values[compose_code.CREATES[name]] if len(values) > compose_code.CREATES[name] else None
            if v is not None and v[0] == 'k' and isinstance(v[1], int):
                if v[1] in family:
                    if i in under:
                        maybe = True
                    else:
                        sure = True
            elif compose_code._is_var(v):
                held = compose_code.var_numbers(facts, self.s.lookup, obj, v[1], v[2], False)
                maybe = maybe or held is None or bool(held & family)
            else:
                maybe = True
        memo[key] = sure, maybe, tuple(calls)
        return sure, maybe, calls

    # --- predicates ---
    def _add(self, op, a=0, b=0):
        key = (op, a, b)
        if key not in self.node_ids:
            if len(self.nodes) >= MAX_NODES:
                raise ValueError('%s: more than %d predicate nodes' % (self.where, MAX_NODES))
            self.node_ids[key] = len(self.nodes)
            self.nodes.append(key)
        self.used = True
        return self.node_ids[key]

    def uses(self, pred, what):
        """The probe names a predicate reads (and that it is one)."""
        s = self.s
        if isinstance(pred, str):
            if pred == 'hold_resumed':
                return set()
            if not s.has(pred.lstrip('!')) or pred.startswith('!!'):
                raise ValueError('%s: %s names no declared probe: %r' % (self.where, what, pred))
            s.read(pred.lstrip('!'), what)
            return {pred.lstrip('!')}
        if isinstance(pred, list) and pred:
            return set().union(*(self.uses(p, what) for p in pred))
        if isinstance(pred, dict) and len(pred) == 1:
            (k, v), = pred.items()
            if k == 'not':
                return self.uses(v, what)
            if k in ('any', 'all') and isinstance(v, list) and v:
                return set().union(*(self.uses(p, what) for p in v))
        raise ValueError('%s: bad predicate in %s: %r' % (self.where, what, pred))

    def node(self, pred, what):
        """The node of a predicate: a probe name ("!name": not), "hold_resumed", {"not": p}, {"any": [...]},
        {"all": [...]}, or a list (all of them)."""
        self.uses(pred, what)
        return self._node(pred)

    def _node(self, pred):
        if isinstance(pred, str):
            if pred == 'hold_resumed':
                return self._add(N_RESUMED)
            n = self._add(N_PROBE, self.s.slot(pred.lstrip('!')))   # (read where the predicate was taken: uses)
            return self._add(N_NOT, n) if pred.startswith('!') else n
        if isinstance(pred, list):
            pred = {'all': pred}
        (k, v), = pred.items()
        if k == 'not':
            return self._add(N_NOT, self._node(v))
        n = self._node(v[0])
        for p in v[1:]:
            n = self._add(N_ALL if k == 'all' else N_ANY, n, self._node(p))
        return n

    def phase_node(self, names, what):
        """The node that holds in the named phases. A phase the scene's switches leave out is no phase this build."""
        mask = 0
        for n in _names(names, 'phase', '%s: %s' % (self.where, what)):
            if n not in self.all_phases:
                raise ValueError('%s: %s names no phase: %r' % (self.where, what, n))
            mask |= self.phase_bits.get(n, 0)
        return self._add(N_PHASE, mask & 0xFF, mask >> 8) if mask else self._add(N_NOT, self._add(N_TRUE))

    # --- phases ---
    def set_phases(self, spec):
        s = self.s
        if not isinstance(spec, dict) or not spec or not all(isinstance(k, str) and isinstance(v, dict) for k, v in spec.items()):
            raise ValueError('%s: bad phases' % self.where)
        self.used = True
        self.all_phases = set(spec)
        kept, rest = {}, None
        for name, p in spec.items():
            where = '%s: phase %s' % (self.where, name)
            if 'compose' in p:
                if set(p) != {'id', 'after', 'compose'} or p['after'] != {'probe': 'end'} or not isinstance(p['compose'], dict):
                    raise ValueError('%s: a stage is {"id", "after": {"probe": "end"}, "compose": {...}}' % where)
                if self.finale is not None:
                    raise ValueError('%s: more than %d stages' % (where, MAX_STAGES))
                self.finale = p['compose']
                continue
            if not self.switched(p, 'phase ' + name):
                continue
            if p.get('place') == 'rest':
                if set(p) - REST_KEYS or 'until' not in p or rest is not None:
                    raise ValueError('%s: the rest phase is one {"id", "until", "place": "rest"}' % where)
                rest = name
            elif 'frames' in p or 'alpha' in p:
                if set(p) - TIMED_KEYS:
                    raise ValueError('%s: bad keys %s' % (where, sorted(set(p) - TIMED_KEYS)))
            elif 'until' in p:
                if set(p) - WAIT_KEYS:
                    raise ValueError('%s: bad keys %s' % (where, sorted(set(p) - WAIT_KEYS)))
            else:
                raise ValueError('%s: neither a rest, a timed nor a waiting phase' % where)
            kept[name] = p
        if rest is None or next(iter(kept)) != rest:
            raise ValueError('%s: the first phase is the rest phase ({"until": ..., "place": "rest"})' % self.where)
        timed = {n for n, p in kept.items() if n != rest and ('frames' in p or 'alpha' in p)}
        out = [dict(kind=PHASE_REST, name=rest, until=self.node(kept[rest]['until'], 'phase %s until' % rest))]
        memo, self._order = {}, out
        # Where the arena can be: at rest, landed, and at the one-panel place of a follow that has one.
        places = ('landed', 'rest') + ((ONE,) if self.one is not None else ())
        copies = ('rest', 'landed') + places[2:]   # (the copy at the one-panel place is the landed copy's channel)
        latch = self.one['panel']['latch'] if self.one is not None else None
        if latch is not None and (latch not in kept or latch == rest):
            raise ValueError('%s: follow.hg panel latch names no phase that is entered: %r' % (self.where, latch))

        def place_flags(name, begins, at):
            """A phase's flags from where the arena is as it begins and where it ends or waits."""
            return ((P_LANDED if at in ('landed', ONE) else 0) | (P_ONE if at == ONE else 0) | (P_ONE_FROM if begins == ONE else 0) |
                    (P_SIDE if name == latch else 0))

        def after(name):
            return [q for q, p in kept.items() if name in (_names(p['after'], 'after', self.where) if 'after' in p else [])]

        def emit(name, frm, ran, ctx, at):
            """The index of phase `name` entered with `ran` phases run since rest, inside the `during` wait `ctx`,
            the lift at `at`."""
            key = (name, ran, ctx, at) if name in timed else (name, ran, at)
            if key in memo:
                return memo[key]
            p, where = kept[name], '%s: phase %s' % (self.where, name)
            index = memo[key] = len(out)
            if len(out) >= MAX_PHASES:
                raise ValueError('%s: more than %d phases (a wait a `during` chain comes back to counts twice)' % (self.where, MAX_PHASES))
            ph = dict(name=name, frm=frm, start=NONE, next=NONE, until=NONE, late=NONE, flags=0, frames=0, glide=0,
                      ramp=[(0, 0, 0), (0, 0, 0)], ran=ran)
            out.append(ph)
            if name not in timed:
                ph.update(kind=PHASE_WAIT, until=self.node(p['until'], where + ' until'), flags=place_flags(name, at, at), at=at)
                follows = []
                for q in after(name):
                    qp = kept[q]
                    if q not in timed:
                        raise ValueError('%s: a wait cannot follow a wait (%s)' % (where, q))
                    if 'if_ran' in qp and not set(_names(qp['if_ran'], 'if_ran', where)) & ran:
                        continue
                    if 'unless_ran' in qp and set(_names(qp['unless_ran'], 'unless_ran', where)) & ran:
                        continue
                    follows.append(q)
                if len(follows) > 1:
                    raise ValueError('%s: two phases follow it under the scene\'s switches: %s' % (where, follows))
                if follows:
                    ph['next'] = emit(follows[0], 0, ran, ctx, at)
                # The chains that start while it waits (once: a chain that has run does not start again).
                for q, qp in kept.items():
                    if q in timed and qp.get('during') == name and not any(kept[r].get('during') == name for r in ran if r in timed):
                        emit(q, index, ran, name, at)
                return index
            glide = p.get('frames', 0)
            if 'frames' in p and not _is_int(glide, 1, ROWS):
                raise ValueError('%s: frames is 1-%d, not %r' % (where, ROWS, glide))
            if p.get('ends', 'longest') != 'longest' or p.get('else', 'rest') != 'rest' or p.get('sync', ['arena']) != ['arena']:
                raise ValueError('%s: the forms built are ends "longest", else "rest", sync ["arena"]' % where)
            if not isinstance(p.get('overlaps', ''), str):
                raise ValueError('%s: overlaps is a note' % where)
            to = p.get('to')
            if to in places:
                end = to
            elif to is None or to in kept:
                end = at
                if glide:
                    raise ValueError('%s: a phase that moves the box says where to: "landed" or "rest"' % where)
            else:
                raise ValueError('%s: to names no phase: %r' % (where, to))
            if (end == ONE) != (at == ONE) and not glide:
                raise ValueError('%s: it goes to the one-panel place or leaves it: it needs the frames to ride there in' % where)
            ph.update(kind=PHASE_TIMED, glide=glide if end != at else 0, flags=place_flags(name, at, end), at=end)
            length = glide
            for a in ([p['alpha']] if isinstance(p.get('alpha'), dict) else p.get('alpha', [])):
                if (not isinstance(a, dict) or set(a) != {'plane', 'copy', 'from', 'to', 'frames'} or a['copy'] not in copies or
                        a['from'] not in (0, 1) or a['to'] not in (0, 1) or isinstance(a['from'], bool) or isinstance(a['to'], bool)):
                    raise ValueError('%s: bad alpha %r' % (where, a))
                if self.enemy is None or a['plane'] != self.enemy['plane']:
                    raise ValueError('%s: alpha ramps only the follow\'s enemy plane, not %r' % (where, a['plane']))
                f = self.values.get(a['frames'], a['frames']) if isinstance(a['frames'], str) else a['frames']
                if not _is_int(f, 1, ROWS):
                    raise ValueError('%s: alpha frames %r is no value of the scene (1-%d)' % (where, a['frames'], ROWS))
                ch = 0 if a['copy'] == 'rest' else 1
                if ph['ramp'][ch][2]:
                    raise ValueError('%s: two ramps of one copy' % where)
                ph['ramp'][ch] = (a['from'] * 255, a['to'] * 255, f)
                length = max(length, f)
            if not _is_int(length, 1, ROWS):
                raise ValueError('%s: a timed phase needs frames or a ramp' % where)
            ph['frames'] = length
            if 'curve' in p or 'edge' in p:
                if p.get('curve') != 'edge_monotonic' or 'edge' not in p or end != 'rest' or not ph['glide'] or at == ONE:
                    raise ValueError('%s: curve "edge_monotonic" needs an edge probe and a glide that ends at rest' % where)
                edge = s.live_probe({'probe': p['edge']}, 'phase %s edge' % name)
                if self.edge_probe not in (NONE, edge):
                    raise ValueError('%s: one edge probe a scene' % where)
                self.edge_probe, ph['flags'] = edge, ph['flags'] | P_EDGE
            if 'start' in p:
                start, pick = p['start'], self.switches.get('start')
                alts = p.get('alt_start', {})
                if not isinstance(alts, dict) or not all(isinstance(a, dict) and set(a) - {'adds'} == {'id', 'start'} and
                                                         a.get('adds', True) is True for a in alts.values()):
                    raise ValueError('%s: bad alt_start' % where)
                for k, a in alts.items():
                    self.uses(a['start'], 'phase %s alt_start %s' % (name, k))
                    self.switch_named.setdefault('start', set()).add(k)
                if pick is not None and pick in alts:
                    start = {'any': [start, alts[pick]['start']]} if alts[pick].get('adds') else alts[pick]['start']
                ph['start'] = self.node(start, 'phase %s start' % name)
                ph['start_uses'] = self.uses(start, where)
                if (frm == 0) == ('during' in p):
                    raise ValueError('%s: a `during` phase starts in its wait, every other start at rest' % where)
            elif 'alt_start' in p or 'during' in p or frm != 0:
                raise ValueError('%s: alt_start and during come with a start' % where)
            if 'done_before' in p:
                ph['late'] = self.node(p['done_before'], where + ' done_before')
            ran2 = ran | {name}
            # `to` "landed" or "rest" is first the place the phase ends at: a phase of that name follows only when no
            # other phase says it comes after this one.
            follows = [q for q in after(name)]
            if to in kept and to not in follows and not (follows and to in places):
                follows.append(to)
            if len(follows) > 1:
                raise ValueError('%s: two phases follow it under the scene\'s switches: %s' % (where, follows))
            if follows:
                ph['next'] = emit(follows[0], 0, ran2, ctx, end)
            elif end != 'rest':
                back = ctx if ctx is not None else end if end in kept and end not in timed else None
                if back is None:
                    raise ValueError('%s: it ends at the %s place and no phase follows it (a wait named "%s", or one '
                                     'whose `after` names it)' % (where, 'landed' if end == 'landed' else 'one-panel', end))
                ph['next'] = emit(back, 0, ran2, None, end)
            ph['spec'] = p
            return index

        for name, p in kept.items():
            if name in timed and 'start' in p and 'during' not in p:
                emit(name, 0, frozenset(), None, 'rest')
        reached = {ph['name'] for ph in out}
        if set(kept) - reached:
            raise ValueError('%s: phases nothing leads to: %s' % (self.where, sorted(set(kept) - reached)))
        # The one-panel place's panel is read once a chain, before the chain goes there.
        for ph in out[1:]:
            if ph['flags'] & (P_ONE | P_ONE_FROM) and latch not in set(ph['ran']) | {ph['name']}:
                raise ValueError('%s: phase %s is at the one-panel place and phase %s (follow.hg panel latch), which reads its '
                                 'panel, has not run before it' % (self.where, ph['name'], latch))
        for i, ph in enumerate(out):
            self.phase_bits[ph['name']] = self.phase_bits.get(ph['name'], 0) | 1 << i
        # Timed phases that follow each other in a ring: the machine would never wait on the game or rest again.
        for i, ph in enumerate(out):
            ring, j = [], i
            while j != NONE and out[j]['kind'] == PHASE_TIMED and j not in ring:
                ring.append(j)
                j = out[j]['next']
            if j in ring:
                raise ValueError('%s: phases %s follow each other in a ring: no wait and no rest ends it'
                                 % (self.where, ', '.join(out[k]['name'] for k in ring[ring.index(j):])))
        # A deadline is the chain's: a phase that leads to one by timed phases alone is late with it.
        own = [ph.get('late', NONE) for ph in out]
        for i, ph in enumerate(out):
            lates, j = [], i
            while j != NONE and out[j]['kind'] == PHASE_TIMED and len(lates) <= MAX_PHASES:
                if own[j] != NONE and own[j] not in lates:
                    lates.append(own[j])
                j = out[j]['next']
            for k, late in enumerate(lates):
                ph['late'] = late if k == 0 else self._add(N_ANY, ph['late'], late)
        self._alpha(out)
        self._holds(out, timed)
        self.phases = [(ph['kind'], ph.get('flags', 0), ph.get('frames', 0), ph.get('glide', 0), ph.get('start', NONE), ph.get('frm', 0),
                        ph.get('next', NONE), ph['until'] if ph['kind'] != PHASE_TIMED else NONE, ph.get('late', NONE), 0) +
                       tuple(ph['ramp'][0] + ph['ramp'][1] if ph['kind'] == PHASE_TIMED else (0,) * 6) for ph in out]

    def _alpha(self, out):
        """Every ramp starts from what its copy has when the phase is entered, and a chain is back at rest with the
        rest copy whole and the landed copy gone."""
        entry, todo = {0: (255, 0)}, [0]
        while todo:
            i = todo.pop()
            ph, state = out[i], list(entry[i])
            if ph['kind'] == PHASE_TIMED:
                for ch in (0, 1):
                    f, t, n = ph['ramp'][ch]
                    if n:
                        if f != state[ch]:
                            raise ValueError('%s: phase %s ramps the %s copy from %d, and it is at %d there'
                                             % (self.where, ph['name'], ('rest', 'landed')[ch], f // 255, state[ch] // 255))
                        state[ch] = t
            follows = [j for j, q in enumerate(out) if q.get('frm') == i and q.get('start', NONE) != NONE and j != 0] if ph['kind'] != PHASE_TIMED else []
            nxt = ph.get('next', NONE)
            if ph['kind'] != PHASE_REST:
                follows.append(0 if nxt == NONE else nxt)
            for j in follows:
                if j == 0:
                    if tuple(state) != (255, 0):
                        raise ValueError('%s: the chain through phase %s is back at rest with the rest copy at %d and the landed '
                                         'copy at %d' % (self.where, ph['name'], state[0] // 255, state[1] // 255))
                elif j not in entry:
                    entry[j] = tuple(state)
                    todo.append(j)
                elif entry[j] != tuple(state):
                    raise ValueError('%s: phase %s is entered with its copies at two different alphas' % (self.where, out[j]['name']))

    def _g255_native_window(self, out, index):
        """Admit the two retail G255 clocks, not an author-supplied timing promise.

        On an after-Step sample of a fresh body (one control at 1, the other at 0, neither alarm running), its Draw
        sets that control to 2 and starts alarm 6 (Saber, 30) or 7 (Buster, 20). The alarm ticks once per Step;
        dispatch advances to 3 *before* the weapon-creating Draw. The final full-alpha timed frame still checks
        the deadline, so it takes `frames` Steps from entry to the landed wait, not `frames - 1`.

        Bind the proof to the entire native program and its operand, object and event tables in both audited
        data.win files. The fresh-state tests also exclude surviving alarms, weapons and dialogue on re-entry.
        See dropdialogue.md for event offsets and the native cancellation/room-exit paths.
        """
        s = self.s
        ph = out[index]
        if s.group != 255 or s.room is None or s.names.rooms[s.room] != 'room_battle' or ph['frm'] != 0:
            return False
        delays = G255_WEAPON_DELAYS.get(getattr(self._facts(), '_source_digest', None))
        if delays is None:
            return False
        frames, j = 0, index
        alpha, glides = [255, 0], False
        while j != NONE and out[j]['kind'] == PHASE_TIMED:
            q = out[j]
            if q['late'] != ph['late'] or q['spec'].get('hold') or q['spec'].get('alt_start'):
                return False
            frames += q['frames']
            glides |= q['glide'] > 0
            for copy, (_, target, length) in enumerate(q['ramp']):
                if length:
                    alpha[copy] = target
            j = q['next']
        if (frames > min(delays) or not glides or alpha != [0, 255] or q['flags'] != P_LANDED or
                j == NONE or out[j]['kind'] != PHASE_WAIT or out[j]['flags'] != P_LANDED):
            return False

        # Read the actual operands and test runs that will be written, not the declaration's labels or prose.
        def scalar(name, kind, stored=None, obj=0, anchor=0, index=-1):
            slot = s.slot(name)
            if slot is None or s.probes[slot] != (kind, anchor, obj, (stored or name).encode('ascii'),
                                                 0, 0, 0, 0, 0.0, 0, NONE, 0, index):
                return None
            return slot

        def count(name, objects):
            slot = s.slot(name)
            if slot is None:
                return None
            at = s.probes[slot][P_OBJ]
            members = sorted(set().union(*(s.lookup.family(obj) for obj in objects)))
            return (scalar(name, PROBE_COUNT, obj=at)
                    if s.sets[at:at + len(members) + 1] == [len(members)] + members else None)

        def condition(node, run):
            if node == NONE:
                return False
            op, slot, b = self.nodes[node]
            if op != N_PROBE or b:
                return False
            p = s.probes[slot]
            first, length = p[P_FIRST], p[P_STEPS]
            return (p[P_KIND] == PROBE_COND and p[P_SAMPLE] == 0 and p[P_LATCHED] == NONE and
                    length == len(run.tests) and self.tests[first:first + length] == run.tests)

        body = s.lookup.one_object('obj_asriel_body')
        mn = scalar('mn', PROBE_GLOBAL, 'mnfight')
        soul = scalar('asr_soul_movement', PROBE_VAR, 'movement', s.lookup.one_object('obj_heart'))
        blade = scalar('asr_blade_step', PROBE_VAR, 'bladecon', body)
        gun = scalar('asr_gun_step', PROBE_VAR, 'guncon', body)
        blade_alarm = scalar('asr_blade_alarm', PROBE_INSTANCE, obj=body, anchor=ANCHOR_ALARM, index=6)
        gun_alarm = scalar('asr_gun_alarm', PROBE_INSTANCE, obj=body, anchor=ANCHOR_ALARM, index=7)
        bodies = count('asr_bodies', ('obj_asriel_body',))
        blockers = count('asr_start_blockers', ('obj_blconwdflowey', 'obj_blconsm', 'OBJ_NOMSCWRITER',
                                                'obj_asriel_swordmaster', 'obj_asriel_swordarm',
                                                'obj_gunarm_firepattern', 'obj_gunarm_bolt'))
        if None in (mn, soul, blade, gun, blade_alarm, gun_alarm, bodies, blockers):
            return False
        start, late = _Run(), _Run()

        def eq(slot, value):
            return start.add(T_EQ, slot, k=float(value))

        # In its emitted order: all six common tests, then the two exclusive fresh control pairs.
        common = [eq(mn, 2), eq(soul, 1), eq(bodies, 1), eq(blockers, 0),
                  start.add(T_LE, blade_alarm, k=0.0), start.add(T_LE, gun_alarm, k=0.0)]
        saber = start.add(T_ALL, eq(blade, 1), eq(gun, 0))
        buster = start.add(T_ALL, eq(blade, 0), eq(gun, 1))
        common.append(start.add(T_ANY, saber, buster))
        at = common[0]
        for part in common[1:]:
            at = start.add(T_ALL, at, part)
        late.add(T_ANY, late.add(T_GE, blade, k=3.0), late.add(T_GE, gun, k=3.0))
        # Compose also evaluates the landed wait on its first frame. It cannot exit on the birth itself:
        # normal return needs native mnfight 3, and the optional Saber fade cannot start at bladecon 3.
        done = _Run()
        done.add(T_EQ, mn, k=3.0)
        if not (condition(ph['start'], start) and condition(ph['late'], late) and condition(out[j]['until'], done)):
            return False
        for child in out:
            if child.get('frm') != j:
                continue
            body_alpha = scalar('asr_body_alpha', PROBE_INSTANCE, obj=body, anchor=ANCHOR_IMAGE_ALPHA)
            if body_alpha is None:
                return False
            hidden = _Run()
            cut = hidden.add(T_GE, blade, k=4.0)
            invisible = hidden.add(T_LT, body_alpha, k=_binary32(0.01))
            hidden.add(T_ALL, cut, invisible)
            if not condition(child['start'], hidden):
                return False
        return True

    def _holds(self, out, timed):
        s = self.s
        for index, ph in enumerate(out):
            spec = ph.get('spec', {})
            holds = spec.get('hold', [])
            holds = [holds] if isinstance(holds, dict) else holds
            if not isinstance(holds, list):
                raise ValueError('%s: phase %s: bad hold' % (self.where, ph['name']))
            ramps_enemy = False
            j = index
            while j != NONE and out[j]['kind'] == PHASE_TIMED:
                ramps_enemy = ramps_enemy or any(r[2] for r in out[j]['ramp'])
                j = out[j]['next']
            gate = spec.get('gate')
            if gate is not None:
                # A play's attack gate (tools/layout/play, flight "gate"; engine/src/play/flight_play.h CtrFlightGate):
                # the game's attack does not start while the gate's latch is set and the enemy has not landed, so
                # the descent this phase starts cannot miss a deadline of that attack. Only the scene's own play,
                # on a phase that starts the descent, every start of which requires the latch (checked in build_scene).
                if gate != self.play or ph.get('start', NONE) == NONE or not ramps_enemy or ph['late'] == NONE or holds:
                    raise ValueError('%s: phase %s gate %r: a gate is the scene\'s own play (%r), on a phase that starts '
                                     'an enemy descent with a deadline and no hold' % (self.where, ph['name'], gate, self.play))
                self.gated.append((ph['name'], gated_starts(spec)))
            elif ph.get('start', NONE) != NONE and ramps_enemy and ph['late'] != NONE and not holds:
                if not self._g255_native_window(out, index):
                    raise ValueError('%s: phase %s starts an enemy descent with a deadline (done_before) and no declared hold: the '
                                     'deadline can be missed (no verified native window)' % (self.where, ph['name']))
            for h in holds:
                where = '%s: phase %s hold %s' % (self.where, ph['name'], h.get('id') if isinstance(h, dict) else h)
                if not isinstance(h, dict) or set(h) - HOLD_KEYS or ('before' in h) == ('after' in h):
                    raise ValueError('%s: bad hold (one of before, after; keys %s)' % (where, sorted(HOLD_KEYS)))
                press = h.get('kind') == 'press_hold'
                if ('kind' in h and not press) or (press and ('engage' in h or 'after' in h)) or (not press and h.get('engage') not in ('start', 'unfinished')):
                    raise ValueError('%s: a hold is kind "press_hold", or engage "start" or "unfinished"' % where)
                flags = HOLD_START | HOLD_PRESS if press else HOLD_START if h['engage'] == 'start' else HOLD_UNFINISHED
                # What it covers: this phase through `through`, timed phases only.
                mask, j, through = 0, index, h.get('through', ph['name'])
                if through not in self.all_phases:
                    raise ValueError('%s: through names no phase: %r' % (where, through))
                while True:
                    if j == NONE or out[j]['kind'] != PHASE_TIMED:
                        raise ValueError('%s: a hold covers timed phases only: between %s and %s the machine waits on the game'
                                         % (where, ph['name'], through))
                    mask |= 1 << j
                    if out[j]['name'] == through:
                        break
                    j = out[j]['next']
                if flags & HOLD_UNFINISHED:
                    grown = True
                    while grown:   # and the timed phases that lead to it
                        grown = False
                        for k, q in enumerate(out):
                            if q['kind'] == PHASE_TIMED and q['next'] != NONE and mask >> q['next'] & 1 and not mask >> k & 1:
                                mask, grown = mask | 1 << k, True
                frames = sum(out[k]['frames'] for k in range(len(out)) if mask >> k & 1)
                waits = any(n in self.presentation for n in ph.get('start_uses', ()))
                limit = frames + 2 + (PRESENTATION_WAIT if waits else 0)
                if limit > 255:
                    raise ValueError('%s: it could hold %d frames (over 255)' % (where, limit))
                when = self.node(h['when'], where + ' when') if 'when' in h else NONE

                def add(trigger, flags, expect, hid):
                    name = trigger if isinstance(trigger, str) else None
                    if name is None or not s.has(name) or s.probes[s.slot(name)][0] not in (
                            PROBE_NAMED, PROBE_COUNT, PROBE_SET, PROBE_GLATCH, PROBE_COND, PROBE_PRESS):
                        raise ValueError('%s: the trigger names no probe the port computes: %r' % (where, trigger))
                    hold = (self.node(name, where), when, flags, index, mask, expect, limit)
                    if hold not in self.holds:
                        self.holds.append(hold)
                        self.hold_ids.append(hid)

                expect = NONE
                if press:
                    if h['before'] not in self.press:
                        raise ValueError('%s: a press hold\'s `before` is a press probe ({"name", "press": {"object", "key"}}): '
                                         'the builder checks the key against the code that takes the press' % where)
                    # What the press must have done, read at the end of the frame its Step ran in: a predicate, so
                    # that it can name each way the game answers (the attack began in that Step, or the next one
                    # begins it).
                    try:
                        named = self.uses(h['expect'], where + ' expect') if 'expect' in h else set()
                    except ValueError:
                        named = set()
                    if not named or named & set(self.press):
                        raise ValueError('%s: a press hold needs `expect`: the probes that hold at the end of the frame the '
                                         'press goes to (without it a press the game ignores would hold the game)' % where)
                    expect = self.node(h['expect'], where + ' expect')
                elif 'expect' in h:
                    raise ValueError('%s: expect is a press hold\'s' % where)
                if 'before' in h:
                    s.sample_end(h['before'], where)
                add(h.get('before', h.get('after')), flags, expect, h.get('id'))
                if 'fallback' in h:
                    fb = h['fallback']
                    if not isinstance(fb, dict) or set(fb) != {'id', 'before'}:
                        raise ValueError('%s: bad fallback %r' % (where, fb))
                    s.sample_end(fb['before'], where)
                    add(fb['before'], HOLD_START, NONE, fb['id'])
        if len(self.holds) > MAX_HOLDS:
            raise ValueError('%s: more than %d holds' % (self.where, MAX_HOLDS))

    # --- the block ---
    def pack(self):
        """The ext block's bytes (b'' when the scene has none)."""
        self.check_switches()
        self.check_frame_reads()
        self.check_crossfade()
        if not self.used and not self.while_used:
            return b''
        only = not self.used
        held = {k: v for k, v in (('phases', self.phases), ('nodes', self.nodes), ('rules', self.rules), ('holds', self.holds),
                                  ('numbers', self.numbers), ('tests', self.tests), ('lift_gap', self.lift_gap),
                                  ('landed_lift', self.landed_lift)) if v}
        held.update({k: v for k, v in (('line_row', self.line_row), ('lift_row', self.lift_row), ('edge_probe', self.edge_probe),
                                       ('group_placement', self.group_placement), ('side_probe', self.side_probe)) if v != NONE})
        if only and (held or self.touch_while == NONE):   # (slot 0 is a slot here)
            raise ValueError('%s: the block made for touch_whole.while alone has more in it (%r; a builder fault)' % (self.where, held))
        phases = self.phases or [(PHASE_REST, 0, 0, 0, NONE, 0, NONE, NONE, NONE, 0) + (0,) * 6]
        out = EXT.pack(len(phases), len(self.nodes), len(self.rules), len(self.holds), len(self.numbers), self.line_row, self.lift_row,
                       self.lift_gap, self.edge_probe, self.group_placement, self.landed_lift, self.side_probe, len(self.tests),
                       self.touch_while, EXT_WHILE_ONLY if only else 0)
        out += b''.join(PHASE.pack(*p) for p in phases)
        out += b''.join(NODE.pack(op, a, b, 0) for op, a, b in self.nodes)
        out += b''.join(RULE.pack(*r) for r in self.rules)
        out += b''.join(HOLD.pack(*h) for h in self.holds)
        out += struct.pack('<%df' % len(self.numbers), *self.numbers)
        out += b''.join(TEST.pack(op, a, b, 0, k) for op, a, b, k in self.tests)
        return out
