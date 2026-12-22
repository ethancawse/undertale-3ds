#!/usr/bin/env python3
"""Declared Split play changes: the site table for engine/src/play/play_change.c, from the player's own data.win.

usage: playchange.py --game undertale --data DATA.WIN --out DIR [--play FILE] [--compose DIR] [--selection DIR]

A play change, made so that a fight feels right in Split, moves the thresholds a fight's texts are
chosen by, in Split only. The declaration (tools/layout/play/<game>-play.json, names and the game's own threshold
numbers only) names each site as (code entry, comparison, PC constant, ordinal) and the geometry group whose shift
it takes. This resolves every site in the player's bytecode and writes DIR/aot_play.c: per changed entry its index,
length and the FNV-1a 64 of its resident bytes (the runtime runs a private copy of each, checked against it); per site
its entry, the byte offset of its `pushi.e` and the two words it must hold; per group the integers the runtime's pets
formula takes. The output is derived from the game, so it is never committed. With no declaration for the game,
aot_play.c holds an empty table.

A nudge is the other kind of bytecode play: "nudge" names one entry of one object and a global array element, and
each site is a compound change of that
element by a constant, `global.var[index] += K` or `-= K` (pushi.e -5; pushi.e index; dup.i 1; push.v [array]var;
pushi.e K; add or sub; pop [array]var), found by its op, constant and ordinal. In Split each site's constant moves by
the declared delta, which does change game state: what the element places moves (its declaration says which). In the
table it is a play whose step is the delta and whose one group takes 1 at every hinge. A nudge may be a room's own
play (group null). It refuses as the text plays' entries do (descendants, AOT selections, offset, whole words,
shared bytes, the entry cap), and also when a declared site has no match, the entry holds another change of the
element by a declared op and constant than the declared ordinals (an exact-site match, or nothing), the delta is 0,
or a changed constant leaves int16. Its entry may be one whose osflavor branches the button prompts patch at VM_create
(btnprompt.BRANCH_ENTRIES without glyphs): its digest is then of the bytes with those patches, which the console runs
before any play, and a prompt word inside a site, or not PC's, refuses; any other prompt entry refuses as for a text
play. (A text play's census and event_perform check read one object variable's thresholds; a nudge has neither: an
event_perform of the changed entry would run the same Split copy.)

It refuses (exit 2, nothing written) when any of these holds (each is a test in test_playchange.py):
- the declaration is malformed: no stated reason, an unknown group, a duplicate site, value.readers (the census follows
  every read's receiver), writes without its scope and element;
- the compose cross-check fails: not exactly one compose scene names the play (its compose part's "play": id), that
  scene is another room or group, a pinned fact of it differs (compose.pins, type and all) or a key it must not have
  is there (compose.absent), or a scene names a play that is not declared, or names one and there is no declaration;
- a lift cannot be worked out: the lift is the scene's own probe applied to the player's data (lift_rows), so the
  picture and the texts have one source;
- a site has no match, or is not `push.v self.var; pushi.e K; cmp; bf` (push.i and push.d refuse);
- a site's taken branch is not exactly the declared write, `scope.var[index] = call("...")` (push.s; conv.s.v;
  call/1; pushi.e scope; pushi.e index; pop.v.v [array]var), or a branch of the entry lands inside it;
- the object has descendants, a changed entry is not one of its own events, does not start at its bytes' start, is
  not whole words, shares bytes with another entry, is written by the button prompts (tools/aot/btnprompt.py), or
  there are more changed entries than the runtime holds;
- the census finds a read of the variable that is neither a site nor a "never" (see census() below: every entry
  whose self may be one of the object's line, which is the object, its ancestors and its descendants, and every read
  whose receiver may be one of them), or meets code it cannot follow where self may be the object (a computed
  instance_change, event_perform_object, callv, a name lookup), or an event_perform there that can run a changed
  entry; a comparison read is keyed by its op and threshold, so a changed predicate refuses;
- a "never" with "add" is not `self.var = self.var + add` (and "step" must equal that add);
- a declared entry is named by any AOT selection list (the copy lives in the interpreter's bytecode);
- at any hinge H in the declared range: a patched value leaves int16, a pets value is a rounding tie or negative, or
  two text thresholds of one entry change their order.

The build's stamp holds every input: the declaration, the compose declarations, the selections, the data, and every
tools/ module the build read the data with (the lift's layout and compose readers), so a change to any rebuilds.
"""
import argparse
import copy
from fractions import Fraction
import glob
import hashlib
import json
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(ROOT, "tools", "layout"))
import gmlaot as g  # noqa: E402

FORMAT = 1
OUT_NAME = "aot_play.c"
STAMP_NAME = "aot_play_inputs.txt"
# GameMaker's comparison kinds (the Cmp instruction's byte 1).
CMP_KINDS = {"<": 1, "<=": 2, "==": 3, "!=": 4, ">=": 5, ">": 6}
GLOBAL_INSTANCE = -5


class Refuse(Exception):
    pass


def play_number(game, entry):
    """The number the console knows a play by: the composer's own (tools/layout/compose_pack.py, play_number: the
    first 32 bits of the SHA-256 of the entry's operational content, with the format and game), so the pack and this
    table name a play by one number, an entry whose operational content changed under the id it had is another number,
    and a reworded annotation (a reason, a pin's case, a never's why) is the same one. Imported, as lift_rows imports
    the composer, only where a play is declared (a composer build)."""
    import compose_pack
    if compose_pack.PLAY_FORMAT != FORMAT:
        raise Refuse("the composer numbers plays of format %d; this declaration is format %d"
                     % (compose_pack.PLAY_FORMAT, FORMAT))
    try:
        return compose_pack.play_number(game, entry)[0]
    except (TypeError, ValueError) as e:
        raise Refuse("play %r: its entry is not plain JSON (%s)" % (entry.get("id") if isinstance(entry, dict) else entry, e))


def play_reserved():
    """Numbers no play has (the composer's PLAY_RESERVED): 0, no play (the runtime's id 0), and the pack's "no
    value"."""
    import compose_pack
    return compose_pack.PLAY_RESERVED


def file_sha(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


# ---------------------------------------------------------------------------------------------------------
# The declaration and the compose cross-check

def load_json(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def _one_key_each(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise Refuse("the play declaration has the key %r twice in one object" % key)
        out[key] = value
    return out


def _no_constant(word):
    raise Refuse("the play declaration has %s, which is no number" % word)


def load_declaration(path):
    """The play declaration, read as the composer reads it: no key twice in one object, no NaN or Infinity (each a
    Refuse), so the entry a number is taken of is the entry the file declares."""
    with open(path, encoding="utf-8") as f:
        return json.load(f, object_pairs_hook=_one_key_each, parse_constant=_no_constant)


def compose_scenes(compose_dir, game):
    """[(file name, scene)] of every compose declaration of the game (tools/layout/compose/<game>-*.json)."""
    out = []
    for path in sorted(glob.glob(os.path.join(compose_dir, game + "-*.json"))):
        if path.endswith(".cases.json"):
            continue
        for sc in load_json(path).get("scenes", []):
            if isinstance(sc, dict):
                out.append((os.path.basename(path), sc))
    return out


# A compose scene's selector: the keys the composer keys it by (room, and group when it has one). A pin's "scene" names
# them exactly: an absent group is the absent group, so {"room": "*"} is the every-room scene, not the generic battle
# entry ("*", "entry"), whose room is "*" too.
SCENE_SELECTOR = ("room", "group")


def pin_scenes(scenes, want):
    """[(file name, scene)] of the compose scenes a pin's "scene" names: each selector key equal, present or absent
    alike, and any other key of the pin's equal too."""
    return [(f, sc) for f, sc in scenes
            if all(sc.get(k) == want.get(k) and (k in sc) == (k in want) for k in SCENE_SELECTOR)
            and all(sc.get(k) == v for k, v in want.items())]


def at_path(node, path, where):
    """The value at a pin's path: keys of objects, indexes of lists, and {"key": value} to pick the one element of a
    list that has it."""
    for step in path:
        if isinstance(step, dict):
            (k, v), = step.items()
            hits = [x for x in node if isinstance(x, dict) and x.get(k) == v] if isinstance(node, list) else []
            if len(hits) != 1:
                raise Refuse("%s: %d list elements with %s %r" % (where, len(hits), k, v))
            node = hits[0]
        elif isinstance(step, int) and not isinstance(step, bool) and isinstance(node, list) and 0 <= step < len(node):
            node = node[step]
        elif isinstance(node, dict) and isinstance(step, str) and step in node:
            node = node[step]
        else:
            raise KeyError(step)
    return node


def play_of(scene):
    """The play a compose scene names: its compose part's "play"."""
    c = scene.get("compose")
    return c.get("play") if isinstance(c, dict) else None


def check_declaration(decl, game, scenes):
    """The parsed plays, each checked for shape and against the compose declarations: the one scene that names the
    play (its compose part's "play": id), and the facts of that scene (or of another: a pin's "scene") the play rests
    on (pins and absent keys)."""
    if decl.get("format") != FORMAT or decl.get("game") != game or not isinstance(decl.get("plays"), list):
        raise Refuse("the play declaration is not format %d for %s" % (FORMAT, game))
    decl = copy.deepcopy(decl)  # the plays returned carry this check's own keys ("_..."); the caller's stay as declared
    ids, numbers, encounters = set(), {}, set()
    for p in decl["plays"]:
        pid = p.get("id") if isinstance(p, dict) else None
        if not isinstance(pid, str) or not pid or pid in ids:
            raise Refuse("a play has no id, or its id is used twice: %r" % pid)
        ids.add(pid)
        if any(isinstance(k, str) and k.startswith("_") for k in p):
            raise Refuse("play %s: a key starting with _ is the builder's own, never declared" % pid)
        number = play_number(game, p)  # of the entry as declared, before this check adds its own keys
        if number in play_reserved():
            raise Refuse("play %s: its number is %#010x, which no play can have" % (pid, number))
        if number in numbers:
            raise Refuse("plays %s and %s have one number, %#010x" % (numbers[number], pid, number))
        numbers[number] = pid
        p["_number"] = number
        if not isinstance(p.get("ruling"), str) or not p["ruling"].strip():
            raise Refuse("play %s has no ruling: each play change requires explicit approval" % pid)
        if not isinstance(p.get("room"), str) or not p["room"]:
            raise Refuse("play %s: room missing" % pid)
        # A room's own scene (no group: a room that is its one fight, room_floweybattle) is "group": null with no
        # group_var, and only as a flight or a nudge (a text play reads a group's thresholds).
        if p.get("group", False) is None:
            if "group_var" in p or ("flight" not in p and "nudge" not in p):
                raise Refuse("play %s: a room's own play (group null) is a flight or a nudge with no group_var" % pid)
        else:
            if not isinstance(p.get("group_var"), str) or not p["group_var"]:
                raise Refuse("play %s: group_var missing" % pid)
            if not isinstance(p.get("group"), int) or isinstance(p["group"], bool) or p["group"] < 0:
                raise Refuse("play %s: group missing" % pid)
        encounter = p["room"], p["group"]
        if encounter in encounters:
            raise Refuse("multiple plays for room %s group %s" % encounter)
        # A room's own play declares the room to be its whole fight: the engine takes the first flight whose room
        # matches and a room-only fight matches every group there (play_change.c flightHere, ctr_m0b_rule.h
        # m0bRulePlayFight), so any other play in that room would be shadowed by it, or shadow it.
        #
        shared = [e for e in encounters if e[0] == p["room"] and None in (e[1], p["group"])]
        if shared:
            raise Refuse("play %s: room %s has a room's own play (group null) beside a play for group %s: a room's own "
                         "play is the room's only play" % (pid, p["room"], shared[0][1] if p["group"] is None else p["group"]))
        encounters.add(encounter)
        h = p.get("hinge", {})
        if not (isinstance(h.get("min"), int) and isinstance(h.get("max"), int) and 0 <= h["min"] <= h["max"]):
            raise Refuse("play %s: hinge range missing" % pid)
        mine = [(f, sc) for f, sc in scenes if play_of(sc) == pid]
        if len(mine) != 1:
            raise Refuse("play %s: %d compose scenes name it (compose \"play\": \"%s\"); it needs exactly one"
                         % (pid, len(mine), pid))
        fname, scene = mine[0]
        if scene.get("room") != p["room"] or scene.get("group") != p["group"]:
            raise Refuse("play %s: the compose scene that names it (%s) is %s group %s, not the play's"
                         % (pid, fname, scene.get("room"), scene.get("group")))
        c = p.get("compose", {})
        if not isinstance(c.get("pins"), list) or not c["pins"]:
            raise Refuse("play %s: compose.pins missing: the play must name the facts of the picture it rests on" % pid)
        for pin in c["pins"]:
            where = "play %s: pin %s" % (pid, json.dumps(pin.get("path")))
            # A pin is on the play's scene, or on the one scene whose own keys are pin["scene"]'s (another scene the
            # picture rests on, such as the every-room scene's HUD resolver; pin_scenes).
            on = scene
            if "scene" in pin:
                hits = [sc for f, sc in pin_scenes(scenes, pin["scene"])]
                if len(hits) != 1:
                    raise Refuse("%s: %d compose scenes are %s" % (where, len(hits), json.dumps(pin["scene"])))
                on = hits[0]
            try:
                got = at_path(on, pin["path"], where)
            except KeyError:
                raise Refuse("%s: not in the compose scene" % where)
            if json.dumps(got, sort_keys=True) != json.dumps(pin["is"], sort_keys=True):  # true is not 1
                raise Refuse("%s: the compose scene has %s, the play rests on %s" % (where, json.dumps(got), json.dumps(pin["is"])))
        for path in c.get("absent", []):
            try:
                at_path(scene, path, "play %s" % pid)
            except KeyError:
                continue
            raise Refuse("play %s: the compose scene has %s, which the play rests on its not having" % (pid, json.dumps(path)))
        p["_scene"] = scene
        if "flight" in p and "nudge" in p:
            raise Refuse("play %s: a flight and a nudge in one play" % pid)
        if "flight" in p or "nudge" in p:
            kind = "flight" if "flight" in p else "nudge"
            if set(p) - {"id", "ruling", "group", "room", "group_var", "hinge", "compose", kind, "_scene", "_number"}:
                raise Refuse("play %s: unknown %s declaration field" % (pid, kind))
            if kind == "nudge":
                check_nudge(pid, p["nudge"])
            continue
        v = p.get("value", {})
        for key in ("object", "var"):
            if not isinstance(v.get(key), str) or not v[key]:
                raise Refuse("play %s: value.%s missing" % (pid, key))
        for key in ("step", "m_per_row"):
            if not isinstance(v.get(key), int) or v[key] <= 0:
                raise Refuse("play %s: value.%s missing" % (pid, key))
        if "readers" in v:
            raise Refuse("play %s: value.readers is not read: the census follows every read's receiver" % pid)
        w = p.get("writes", {})
        if (not isinstance(w.get("var"), str) or not isinstance(w.get("calls"), list) or w.get("scope") not in WRITE_SCOPES
                or not isinstance(w.get("index"), int) or isinstance(w.get("index"), bool) or not -32768 <= w["index"] <= 32767):
            raise Refuse("play %s: writes (the text variable, its scope and element, and its calls) missing" % pid)
        groups = p.get("groups")
        if not isinstance(groups, dict) or not groups:
            raise Refuse("play %s: groups missing" % pid)
        for gname, gd in groups.items():
            if not isinstance(gd.get("rows"), int):
                raise Refuse("play %s: group %s has no rows" % (pid, gname))
            if "lift" in gd and gd["lift"] not in p.get("lifts", {}):
                raise Refuse("play %s: group %s takes lift %s, which is not declared" % (pid, gname, gd["lift"]))
        keys = set()
        sites = p.get("sites")
        if not isinstance(sites, list) or not sites:
            raise Refuse("play %s: no sites" % pid)
        for s in sites + p.get("never", []):
            key = site_key(s)
            if key in keys:
                raise Refuse("play %s: %s is declared twice" % (pid, fmt_key(key)))
            keys.add(key)
        for s in sites:
            if s.get("group") not in groups:
                raise Refuse("play %s: %s takes group %r, which is not declared" % (pid, fmt_key(site_key(s)), s.get("group")))
            if s.get("op") not in CMP_KINDS:
                raise Refuse("play %s: %s: unknown comparison" % (pid, fmt_key(site_key(s))))
    for fname, sc in scenes:
        if play_of(sc) is not None and play_of(sc) not in ids:
            raise Refuse("compose scene %s group %s (%s) names play %s, which is not declared"
                         % (sc.get("room"), sc.get("group"), fname, play_of(sc)))
    return decl["plays"]


NUDGE_OPS = {"+": g.OP_ADD, "-": g.OP_SUB}


def _name(v):
    return isinstance(v, str) and re.match(r"^\w+$", v) is not None


def _int(v):
    return isinstance(v, int) and not isinstance(v, bool)


def check_nudge(pid, n):
    """A nudge's shape: {"object", "entry", "global", "index", "delta", "sites": [{"op": "+" or "-", "pc", "ordinal"}]},
    names as identifiers, the delta not 0, the sites not empty and none twice."""
    if not isinstance(n, dict) or set(n) != {"object", "entry", "global", "index", "delta", "sites"}:
        raise Refuse("play %s: a nudge is object, entry, global, index, delta and sites" % pid)
    if not all(_name(n[k]) for k in ("object", "entry", "global")):
        raise Refuse("play %s: the nudge's object, entry and global are names" % pid)
    if not _int(n["index"]) or not 0 <= n["index"] <= 32767:
        raise Refuse("play %s: the nudge's index is not an element number" % pid)
    if not _int(n["delta"]) or n["delta"] == 0:
        raise Refuse("play %s: the nudge's delta is not a whole number other than 0" % pid)
    sites, keys = n["sites"], set()
    if not isinstance(sites, list) or not sites:
        raise Refuse("play %s: the nudge has no sites" % pid)
    for s in sites:
        if (not isinstance(s, dict) or set(s) != {"op", "pc", "ordinal"} or not isinstance(s["op"], str)
                or s["op"] not in NUDGE_OPS or not _int(s["pc"]) or not _int(s["ordinal"]) or s["ordinal"] < 1):
            raise Refuse("play %s: a nudge site is its op (+ or -), its constant and its ordinal: %r" % (pid, s))
        key = (s["op"], s["pc"], s["ordinal"])
        if key in keys:
            raise Refuse("play %s: nudge site %s %d #%d is declared twice" % ((pid,) + key))
        keys.add(key)


def lift_rows(p, name, data_path):
    """A lift's rows, from the compose scene's rows probe applied to the player's data, as the composer reads it
    (compose_phases.py _rows): the probe is {"centre": [probe, probe], "against": "room_view", "less", "least",
    "under", "most", ...}, each centre probe an object's "y". Those objects settle on two elements of a table script's
    arrays; for the declared selector value, the middle of the table's two numbers, as rows from the top of the room's
    view, less `less`: under `least` it is `under`, at `most` or over `most`, else the nearest whole row (a tie
    refuses). So the picture and the texts have one source."""
    import compose_code
    import compose_pack
    import build_scenes
    src = p["lifts"][name]
    where = "play %s: lift %s" % (p["id"], name)
    probes = ["compose", "probes"]
    try:
        r = at_path(p["_scene"], probes + [{"name": src["probe"]}, "rows"], where)
        of = [at_path(p["_scene"], probes + [{"name": n}], where) for n in r["centre"]]
    except (KeyError, TypeError) as e:
        raise Refuse("%s: the compose scene's probe %s is not a centre of two probes (%s)" % (where, src["probe"], e))
    nums = [r.get(k) for k in ("less", "least", "under", "most")]
    if (len(of) != 2 or r.get("against") != "room_view" or "row" in r or "zero_while" in r
            or not all(isinstance(v, (int, float)) and not isinstance(v, bool) for v in nums)
            or not all(isinstance(o.get("object"), str) and o.get("anchor") == "y" for o in of)):
        raise Refuse("%s: the compose scene's probe %s is not the centre of two objects' y against the room's view, "
                     "less a number, with least, under and most" % (where, src["probe"]))
    less, least, under, most = (Fraction(str(v)) for v in nums)
    names = build_scenes.Names(data_path)
    facts = names.facts
    if facts is None:
        raise Refuse("%s: the data's code is not in a form the compose reader follows" % where)
    lookup = compose_pack.Lookup(names)
    try:
        objs = [lookup.one_object(o["object"]) for o in of]
        elements = [compose_code.settles_on(facts, lookup, ob, o["object"]) for ob, o in zip(objs, of)]
        fn = facts.fn("gml_Script_" + src["table"])
        ys = compose_code.table_value(facts, fn, src["table"], src["selector"], src["value"], set(elements))
        view_y, view_h = compose_code.view_of(facts, names.rooms.index(p["room"]), p["room"])
    except (compose_code.Cannot, compose_pack.Unresolved, ValueError) as e:
        raise Refuse("%s: %s" % (where, e))
    cy = Fraction(view_h, 240)
    x = ((Fraction(ys[elements[0]]) + Fraction(ys[elements[1]])) / 2 - view_y) / cy - less
    if x < least:
        return under
    if x >= most:
        return most
    if (x + Fraction(1, 2)).denominator == 1:
        raise Refuse("%s: %s rows is a rounding tie" % (where, x))
    return Fraction(math.floor(x + Fraction(1, 2)))


def site_key(s):
    if "read" in s:
        return (s.get("entry"), "read", s["read"])
    return (s.get("entry"), s.get("op"), s.get("pc"), s.get("ordinal"))


def fmt_key(key):
    if key[1] == "read":
        return "%s read %d" % (key[0], key[2])
    return "%s %s %s #%s" % key


# ---------------------------------------------------------------------------------------------------------
# The bytecode

def table(dw, chunk):
    start, size = dw.chunks.get(chunk, (0, 0))
    if size == 0:
        return []
    return [dw.u32(start + 4 + 4 * i) for i in range(dw.u32(start))]


def names(dw, chunk):
    return [dw.string(dw.u32(p)) if p else None for p in table(dw, chunk)]


def instrs(dw, e):
    out = []
    a, end = e["abs"], e["abs"] + e["length"]
    while a < end:
        ins = g.Instr(dw.data, a)
        out.append(ins)
        a = ins.next
    return out


def var_name(dw, ins):
    return dw.vars[ins.var_index()]["name"]


def is_read(dw, ins, var):
    return ins.op == g.OP_PUSH and ins.t1 == g.T_VAR and var_name(dw, ins) == var


def constant(ins):
    """(kind, value) of a constant push, else None."""
    if ins.op == g.OP_PUSHI and ins.t1 == g.T_INT16:
        return "pushi.e", ins.inst
    if ins.op == g.OP_PUSH and ins.t1 == g.T_INT32:
        return "push.i", struct.unpack("<i", struct.pack("<I", ins.extra))[0]
    if ins.op == g.OP_PUSH and ins.t1 == g.T_DOUBLE:
        lo = ins.extra
        hi = struct.unpack_from("<I", bytes(ins_bytes(ins)), 8)[0]
        return "push.d", struct.unpack("<d", struct.pack("<II", lo, hi))[0]
    return None


def ins_bytes(ins):
    return INS_DATA[ins.addr:ins.addr + ins.size]


INS_DATA = b""


def kind_name(k):
    for n, v in CMP_KINDS.items():
        if v == k:
            return n
    return "?"


# The census: every instruction in the game that reads the variable of an instance that can be the object.
#
# Who self is: an object's event runs as an instance of that object or of a child (an ancestor's event also runs for
# the object, by inheritance), a `with` block runs as its target, and a script as whoever called it (by name or by a
# constant `script_execute`). The "line" is the object, its ancestors and its descendants: the objects whose
# instances or events can be the object's. Room creation code, timelines and any other entry may run as anything.
# A read counts when its receiver can be one of the line's instances: self where self may be one of them, a
# constant object of the line, `all`, `other`, or a receiver the census cannot name (computed). Global, local,
# argument and built-in reads never do. Anything the census cannot follow where self may be the object (a computed
# script_execute target, event_perform_object, instance_change to a computed object, callv, a lookup of self's
# variables by name) refuses, and so does, wherever it runs, a lookup by name whose target may be one of the line's
# (variable_instance_get(target, name): a computed target, self where self may be the object, other, all, an object
# of the line or an instance id) and code run from a string: the census is exhaustive or there is no table. An
# instance_change to an object k runs k's events and every event k inherits (its ancestors', which event_inherited
# reaches too), and an event_perform where self may be the object can run any of its events.

EVENT_TYPES = {"Create": 0, "Destroy": 1, "Alarm": 2, "Step": 3, "Collision": 4, "Keyboard": 5, "Mouse": 6, "Other": 7,
               "Draw": 8, "KeyPress": 9, "KeyRelease": 10, "Trigger": 11, "CleanUp": 12, "Gesture": 13, "PreCreate": 14}
EVENT_NAME = re.compile(r"^gml_Object_(.+)_(%s)_(\d+)$" % "|".join(EVENT_TYPES))
# Lookups of self's variables by name: a refusal where self may be the object.
NAME_LOOKUPS = ("variable_local_get", "variable_local_set", "variable_local_array_get")
# Lookups by name of the first argument's variables: a refusal wherever the target may be one of the line's.
TARGET_LOOKUPS = ("variable_instance_get", "variable_instance_set", "variable_instance_get_names",
                  "variable_instance_exists")
# Code run from a string: a refusal wherever it runs (the string may name any instance).
STRING_CODE = ("execute_string", "execute_file")
# A with block's target: self as it was, one of the line's (MAY), or none of them (NO). ANY marks code the census
# refuses wherever it runs.
SAME, MAY, NO, ANY = "same", "may", "no", "any"
# Instance ids start here (GameMaker 1.4); a constant this high names one instance, which may be one of the line's.
INSTANCE_IDS = 100000


def event_of(name, object_index):
    """(object index or None when the name is not an object's, event type, subtype) of an object event's entry name,
    or None for a script or any other entry."""
    m = EVENT_NAME.match(name)
    if m is None:
        return None
    return object_index.get(m.group(1)), EVENT_TYPES[m.group(2)], int(m.group(3))


def object_line(obj, parents):
    """The object, its ancestors and its descendants."""
    line = {obj} | set(descendants(obj, parents))
    o = parents[obj]
    while o >= 0 and o not in line:
        line.add(o)
        o = parents[o]
    return line


def _descends(i, obj, parents):
    seen = set()
    while i >= 0 and i not in seen:
        if i == obj:
            return True
        seen.add(i)
        i = parents[i]
    return False


def descendants(obj, parents):
    return sorted(i for i in range(len(parents)) if i != obj and _descends(i, obj, parents))


def const_args(code, k, n):
    """The constant values of call code[k]'s first n arguments (the last pushed first), each a push of a number
    constant with an optional conv; None for an argument that is not one."""
    out, j = [], k - 1
    for _ in range(n):
        if j >= 0 and code[j].op == g.OP_CONV:
            j -= 1
        c = constant(code[j]) if j >= 0 else None
        if c is None or not float(c[1]).is_integer():
            out.append(None)
            j = -1
            continue
        out.append(int(c[1]))
        j -= 1
    return out + [None] * (n - len(out))


def receiver(code, i):
    """Who a read code[i] reads: an instance type or object index, or None when it is computed."""
    ins = code[i]
    vt = ins.var_type()
    if vt == g.VT_NORMAL and ins.inst != g.STACKTOP:
        return ins.inst
    if vt == g.VT_STACKTOP or ins.inst == g.STACKTOP:
        c = constant(code[i - 1]) if i > 0 else None
        return int(c[1]) if c is not None and float(c[1]).is_integer() else None
    return None  # an array element or a chained access: the instance is under the index on the stack


class Entry:
    """One code entry, decoded once: its instructions, the self of each (SAME or a with block's), its reads of the
    variable and what it runs."""

    def __init__(self, dw, e, var, line, func_names, script_entry):
        self.e, self.name = e, e["name"]
        self.code = code = instrs(dw, e)
        self.ctx = []
        self.reads = []      # instruction indices
        self.runs = []       # (context, entry name or "*" for every script)
        self.changes = []    # (context, object index or None): instance_change targets
        self.unfollowed = []  # (context, what)
        self.performs = []   # (context, event type or None, subtype or None)
        withs = []           # (end address, context)
        for i, ins in enumerate(code):
            withs = [w for w in withs if ins.addr < w[0]]
            here = withs[-1][1] if withs else SAME
            if ins.op == g.OP_PUSHENV:
                k = constant(code[i - 1]) if i > 0 else None
                t = int(k[1]) if k is not None and float(k[1]).is_integer() else None
                if t == g.SELF:
                    to = here
                elif t is None or t in (g.OTHER, g.ALL) or t in line:
                    to = MAY
                elif t == g.NOONE or t >= 0:
                    to = NO
                else:
                    to = MAY
                withs.append((ins.target(), to))
            self.ctx.append(here)
            if ins.op == g.OP_CALLV:
                self.unfollowed.append((here, "a call through a value (callv)"))
            if ins.op == g.OP_PUSH and ins.t1 == g.T_VAR and var_name(dw, ins) == var:
                self.reads.append(i)
            if ins.op != g.OP_CALL or ins.extra >= len(func_names):
                continue
            f = func_names[ins.extra]
            if f in script_entry:
                self.runs.append((here, script_entry[f]))
            elif f == "script_execute":
                k, = const_args(code, i, 1)
                target = script_entry.get(SCRIPT_NAMES[k]) if k is not None and 0 <= k < len(SCRIPT_NAMES) else None
                self.runs.append((here, target if target is not None else "*"))
            elif f == "instance_change":
                k, = const_args(code, i, 1)
                self.changes.append((here, k))
            elif f == "event_perform":
                t, s = const_args(code, i, 2)
                self.performs.append((here, t, s))
            elif f == "event_perform_object":
                self.unfollowed.append((here, "event_perform_object"))
            elif f in NAME_LOOKUPS:
                self.unfollowed.append((here, f))
            elif f in STRING_CODE:
                self.unfollowed.append((ANY, f))
            elif f in TARGET_LOOKUPS:
                t, = const_args(code, i, 1)
                if t == g.SELF:
                    self.unfollowed.append((here, "%s of self" % f))
                elif t is None or not (t in (g.NOONE, g.GLOBAL) or (0 <= t < INSTANCE_IDS and t not in line)):
                    self.unfollowed.append((ANY, "%s of %s" % (f, "a computed instance" if t is None else t)))


SCRIPT_NAMES = []


def census(dw, var, obj, parents, object_names, func_names):
    """{key: (entry, block or read)} for every read of var whose receiver can be one of the object's line, and the
    names of the entries whose self may be one of them. Raises Refuse when the census cannot follow the code."""
    global SCRIPT_NAMES
    line = object_line(obj, parents)
    object_index = {}
    for i, n in enumerate(object_names):
        object_index.setdefault(n, i)
    SCRIPT_NAMES = names(dw, "SCPT")
    script_entry = {}
    for n in SCRIPT_NAMES:
        if n and ("gml_Script_" + n) in dw.code_by_name:
            script_entry[n] = "gml_Script_" + n
    all_scripts = sorted(set(script_entry.values()))
    entries, may, work, events_of = {}, set(), [], {}
    for e in dw.code:
        if e is None or e["length"] == 0:
            continue
        ent = Entry(dw, e, var, line, func_names, script_entry)
        entries[ent.name] = ent
        ev = event_of(ent.name, object_index)
        if ev is not None and ev[0] is not None:
            events_of.setdefault(ev[0], []).append(ent.name)
        if not ent.name.startswith("gml_Script_") and (ev is None or ev[0] is None or ev[0] in line):
            may.add(ent.name)  # the line's events, and room creation code, timelines and the rest
            work.append(ent.name)

    def mark(n):
        if n in entries and n not in may:
            may.add(n)
            work.append(n)

    def follow(ent, contexts):
        for c, target in ent.runs:
            if c in contexts:
                for n in (all_scripts if target == "*" else [target]):
                    mark(n)
        for c, k in ent.changes:
            if c in contexts:  # an instance of the line changed into object k runs k's events and those it inherits
                if k is None or not 0 <= k < len(object_names):
                    raise Refuse("the census cannot follow %s: instance_change to an object it cannot name" % ent.name)
                o, seen = k, set()
                while 0 <= o < len(object_names) and o not in seen:
                    seen.add(o)
                    for n in events_of.get(o, []):
                        mark(n)
                    o = parents[o]

    # Self may be one of the line's where an entry with such a self runs it, or a with block on one of them does.
    for ent in list(entries.values()):
        follow(ent, (MAY,))
    while work:
        follow(entries[work.pop()], (SAME, MAY))
    found = {}
    for n in sorted(entries):
        ent = entries[n]
        mine = n in may
        for c, what in ent.unfollowed:
            if c in (MAY, ANY) or (c == SAME and mine):
                raise Refuse("the census cannot follow %s: %s %s %s" % (
                    n, what, "may reach" if c == ANY else "where self may be", object_names[obj]))
        counted = []
        for i in ent.reads:
            r = receiver(ent.code, i)
            c = ent.ctx[i]
            if r == g.SELF:
                count = c == MAY or (c == SAME and mine)
            elif r is None or r in (g.OTHER, g.ALL):
                count = True
            elif r >= 0:
                count = r in line
            else:
                count = r not in (g.GLOBAL, g.LOCAL, g.ARG, g.STATIC, g.BUILTIN, g.NOONE)
            if count:
                counted.append(i)
        blocks, reads = compare_blocks(dw, ent, counted)
        ords = {}
        for b in blocks:
            k = (b["op"], b["pc"])
            ords[k] = ords.get(k, 0) + 1
            found[(n, b["op"], b["pc"], ords[k])] = (ent.e, b)
        for m, r in enumerate(reads, 1):
            found[(n, "read", m)] = (ent.e, r)
    return found, may, entries



def compare_blocks(dw, ent, counted):
    """Of the counted reads, each `read; constant; cmp; bf or bt` (a comparison block), and every other read."""
    code = ent.code
    blocks, reads = [], []
    for i in counted:
        ins = code[i]
        if i + 3 < len(code):
            c, cmp, br = code[i + 1], code[i + 2], code[i + 3]
            k = constant(c)
            if k is not None and cmp.op == g.OP_CMP and br.op in (g.OP_BF, g.OP_BT):
                blocks.append({"i": i, "read": ins, "const": c, "kind": k[0], "pc": k[1],
                               "op": kind_name((cmp.word >> 8) & 0xFF), "cmp": cmp, "bf": br,
                               "self": ins.inst == g.SELF and ins.var_type() == g.VT_NORMAL, "code": code})
                continue
        reads.append({"i": i, "ins": ins, "code": code})
    return blocks, reads


def branch_targets(code):
    """Every address some instruction of the entry can jump to."""
    out = set()
    for ins in code:
        if ins.op in (g.OP_B, g.OP_BT, g.OP_BF, g.OP_PUSHENV):
            out.add(ins.target())
        elif ins.op == g.OP_POPENV and (ins.word & 0xFFFFFF) != 0xF00000:
            out.add(ins.target())
    return out


WRITE_SCOPES = {"global": g.GLOBAL, "self": g.SELF}


def body_writes_only(dw, block, writes, func_names):
    """None when the comparison is a bf whose taken branch (its fall-through up to its target) is exactly the
    declared write, `scope.var[index] = call(string)`: push.s, conv to a value, call (one argument, one of the
    declared calls), the scope and the index as pushi.e, and a plain element pop into var; and no branch of the entry
    lands inside the comparison or the write. Else what it does instead."""
    code, i, bf = block["code"], block["i"], block["bf"]
    if bf.op != g.OP_BF:
        return "it branches when the comparison holds (bt)"
    target = bf.target()
    body = []
    j = i + 4
    while j < len(code) and code[j].addr < target:
        body.append(code[j])
        j += 1
    if j >= len(code) or code[j].addr != target:
        return "its branch target is not an instruction after it"
    if len(body) != 6:
        return "its branch is %d instructions, not the declared write's 6" % len(body)
    s, cv, call, sc, ix, pop = body
    if not (s.op == g.OP_PUSH and s.t1 == g.T_STRING):
        return "its branch does not start with a string"
    if not (cv.op == g.OP_CONV and cv.t1 == g.T_STRING and cv.t2 == g.T_VAR):
        return "its branch does not make the string a value"
    fname = func_names[call.extra] if call.op == g.OP_CALL and call.extra < len(func_names) else None
    if fname not in writes["calls"] or call.inst != 1:
        return "it calls %s, not one of the declared calls with one argument" % fname
    if not (sc.op == g.OP_PUSHI and sc.t1 == g.T_INT16 and sc.inst == WRITE_SCOPES[writes["scope"]]):
        return "it writes another receiver than %s" % writes["scope"]
    if not (ix.op == g.OP_PUSHI and ix.t1 == g.T_INT16 and ix.inst == writes["index"]):
        return "it writes another element than [%d]" % writes["index"]
    if not (pop.op == g.OP_POP and pop.t1 == g.T_VAR and pop.t2 == g.T_VAR and pop.var_type() == g.VT_ARRAY
            and var_name(dw, pop) == writes["var"]):
        return "it is not a plain element write of %s" % writes["var"]
    inside = {x.addr for x in code[i + 1:j]}
    if inside & branch_targets(code):
        return "a branch of the entry lands inside its comparison or write"
    return None


def selections_naming(selection_dir, entries):
    """{entry: selection file} for the declared entries any AOT selection list names."""
    found = {}
    for path in sorted(glob.glob(os.path.join(selection_dir, "*.txt"))):
        with open(path, encoding="utf-8") as f:
            for line in f:
                for tok in line.split("#", 1)[0].replace(",", " ").split():
                    if tok in entries:
                        found.setdefault(tok, os.path.basename(path))
    return found


# ---------------------------------------------------------------------------------------------------------
# The geometry: pets(g) = round(m_per_row * (rows + hinge * H - L) / step), as (a + b H) / d

def group_coeffs(p, gname):
    gd = p["groups"][gname]
    mpr, step = p["value"]["m_per_row"], p["value"]["step"]
    lift = p["_lifts"][gd["lift"]] if "lift" in gd else Fraction(0)
    f0 = Fraction(mpr) * (Fraction(gd["rows"]) - lift)
    f1 = Fraction(mpr) * Fraction(gd.get("hinge", 0))
    den = f0.denominator * f1.denominator // math.gcd(f0.denominator, f1.denominator)
    return int(f0 * den), int(f1 * den), step * den


def pets(coeffs, h):
    a, b, d = coeffs
    n = 2 * (a + b * h) + d
    if n < 0:
        raise Refuse("pets is negative at hinge %d" % h)
    if n % (2 * d) == 0:
        raise Refuse("pets is a rounding tie at hinge %d" % h)
    return n // (2 * d)


# ---------------------------------------------------------------------------------------------------------
# One play

def btnprompt_entries():
    """The code entries the button prompts write at VM_create (tools/aot/btnprompt.py: engine/src/z_btnprompt.c)."""
    import btnprompt
    out = {n for n, _ in btnprompt.BRANCH_ENTRIES} | {n for n, _ in btnprompt.TITLE_ENTRIES}
    return out | {btnprompt.LETTER_ENTRY, btnprompt.SPRITE_ENTRY}


def btnprompt_branches():
    """The entries whose osflavor branches the button prompts patch, whatever the glyphs (btnprompt.BRANCH_ENTRIES)."""
    import btnprompt
    return {n for n, flags in btnprompt.BRANCH_ENTRIES if flags == 0}


def btnprompt_rows(dw, name):
    """[(offset, PC's word, the word it writes)] of the branch patches the button prompts make to entry `name` at
    VM_create (btnprompt.generate, as z_btnprompt.c applies them on the console before any play runs)."""
    import btnprompt
    return [(r[4], r[5], r[6]) for r in btnprompt.generate(dw)["code"] if r[0] == name]


def changed_entries(dw, pid, names_, obj, oi, object_names, selection_dir, prompts_ok=()):
    """{(event type, subtype): name} of a play's changed entries, each checked: at most the runtime's count, named by no
    AOT selection and no button prompt (but `prompts_ok`), an event of the object itself, starting at its bytes' start
    in whole words and sharing no bytes with another entry."""
    if len(names_) > ENTRIES_MAX:
        raise Refuse("play %s: %d changed entries; the runtime holds %d (CTR_PLAY_ENTRIES_MAX)" % (pid, len(names_), ENTRIES_MAX))
    named = selections_naming(selection_dir, names_)
    if named:
        e, f = sorted(named.items())[0]
        raise Refuse("play %s: %s is in the AOT selection %s; a play site must stay in the interpreter" % (pid, e, f))
    prompts = sorted((set(names_) & btnprompt_entries()) - set(prompts_ok))
    if prompts:
        raise Refuse("play %s: %s is written by the button prompts (tools/aot/btnprompt.py); one writer an entry" % (pid, prompts[0]))
    events = {}
    for name in names_:
        e = dw.code_by_name[name]
        ev = event_of(name, {n: i for i, n in enumerate(object_names)})
        if ev is None or ev[0] != oi:
            raise Refuse("play %s: %s is not an event of %s" % (pid, name, obj))
        events[(ev[1], ev[2])] = name
        if e["offset"] != 0 or e["length"] % 4 or e["length"] < 8:
            raise Refuse("play %s: %s does not start at its bytes' start or is not whole words" % (pid, name))
        lo, hi = e["abs"], e["abs"] + e["length"]
        for o in dw.code:
            if o is not None and o is not e and o["length"] and o["abs"] < hi and lo < o["abs"] + o["length"]:
                raise Refuse("play %s: %s shares bytes with %s" % (pid, name, o["name"]))
    return events


def nudge_sites(dw, code, var, index):
    """{(op, constant, ordinal): (the pushi.e, the add or sub)} of every `global.var[index] += K` or `-= K` in the
    entry's code, as the compiler writes it: pushi.e -5; pushi.e index; dup.i 1; push.v [array]var; pushi.e K;
    add.i.v or sub.i.v; pop.i.v [array]var. No control-flow edge may enter the middle of a site."""
    ops = {v: k for k, v in NUDGE_OPS.items()}
    targets = {x.target() for x in code if x.op in (g.OP_B, g.OP_BT, g.OP_BF, g.OP_PUSHENV, g.OP_POPENV)}
    compound = (g.T_VAR << 20) | (g.T_INT32 << 16)
    out, ords = {}, {}
    for i in range(4, len(code) - 2):
        k, op, pop = code[i], code[i + 1], code[i + 2]
        if not (op.op in ops and op.word & 0xFFFFFF == compound and pop.op == g.OP_POP
                and k.op == g.OP_PUSHI and k.t1 == g.T_INT16 and k.t2 == 0):
            continue
        scope, at, dup, read = code[i - 4], code[i - 3], code[i - 2], code[i - 1]
        if not (constant(scope) == ("pushi.e", g.GLOBAL) and constant(at) == ("pushi.e", index)
                and scope.t2 == at.t2 == 0 and dup.word == (g.OP_DUP << 24) | (g.T_INT32 << 16) | 1
                and read.word == (g.OP_PUSH << 24) | (g.T_VAR << 16)
                and read.var_type() == g.VT_ARRAY and var_name(dw, read) == var
                and pop.word & 0xFFFFFF == compound and pop.var_type() == g.VT_ARRAY
                and pop.var_index() == read.var_index()):
            continue
        if any(target in targets for target in range(scope.next, pop.next, 4)):
            raise Refuse("nudge %s[%d]: branch enters the middle of a compound assignment" % (var, index))
        key = (ops[op.op], k.inst)
        ords[key] = ords.get(key, 0) + 1
        out[key + (ords[key],)] = (k, op)
    return out


def resolve_nudge(dw, p, head, selection_dir, object_names, parents):
    """A nudge's table (see the top): its one entry, a site a declared change of the element, the delta its step."""
    pid, n = p["id"], p["nudge"]
    obj, name = n["object"], n["entry"]
    if obj not in object_names:
        raise Refuse("play %s: object %s is not in the data" % (pid, obj))
    oi = object_names.index(obj)
    kids = descendants(oi, parents)
    if kids:
        raise Refuse("play %s: %s has children (%s), which would run its changed events too"
                     % (pid, obj, ", ".join(object_names[k] for k in kids[:4])))
    if name not in dw.code_by_name:
        raise Refuse("play %s: entry %s is not in the data" % (pid, name))
    # The button prompts' console branches (btnprompt_branches) are written into the entry at VM_create, before any
    # play: the copy is made from those bytes, so the digest is of them, and no prompt word may be a site's.
    changed_entries(dw, pid, [name], obj, oi, object_names, selection_dir, btnprompt_branches())
    e = dw.code_by_name[name]
    found = nudge_sites(dw, instrs(dw, e), n["global"], n["index"])
    declared = {(s["op"], s["pc"], s["ordinal"]) for s in n["sites"]}
    fmt = lambda key: "%s global.%s[%d] %s= %d #%d" % (name, n["global"], n["index"], *key)  # noqa: E731
    missing = sorted(declared - set(found))
    if missing:
        raise Refuse("play %s: %s %s no match in the data" % (pid, "; ".join(map(fmt, missing)), "has" if len(missing) == 1 else "have"))
    extra = sorted(k for k in found if k not in declared and (k[0], k[1]) in {(d[0], d[1]) for d in declared})
    if extra:
        raise Refuse("play %s: the entry also holds %s, which is not declared" % (pid, "; ".join(map(fmt, extra))))
    sites = []
    for key in sorted(declared):
        k, op = found[key]
        if not -32768 <= key[1] + n["delta"] <= 32767:
            raise Refuse("play %s: %s moved by %d leaves pushi.e's 16 bits" % (pid, fmt(key), n["delta"]))
        sites.append({"entry": e, "slot": 0, "offset": k.addr - e["abs"], "word": k.word, "next": op.word,
                      "pc": key[1], "group": "nudge", "where": fmt(key)})
    resident = bytearray(dw.data[e["abs"]:e["abs"] + e["length"]])
    if name in btnprompt_entries():
        for off, word, patched in btnprompt_rows(dw, name):
            # The exact shape above spans five words before the constant and four starting at it.
            if any(s["offset"] - 20 <= off < s["offset"] + 16 for s in sites):
                raise Refuse("play %s: a button prompt patch at +0x%X is inside a site of %s" % (pid, off, name))
            if struct.unpack_from("<I", resident, off)[0] != word:
                raise Refuse("play %s: the button prompt word at +0x%X of %s is not PC's" % (pid, off, name))
            struct.pack_into("<I", resident, off, patched)
    entries = [{"name": name, "index": e["index"], "length": e["length"], "digest": fnv1a64(resident)}]
    return {**head, "hinge": (p["hinge"]["min"], p["hinge"]["max"]), "step": n["delta"], "groups": ["nudge"],
            "coeffs": {"nudge": NUDGE_COEFFS}, "sites": sites, "entries": entries, "nudge": n["delta"]}


# A nudge's one group: pets (2 a + d) / (2 d) = 3 / 2 = 1 at every hinge, so a site's Split value is pc + step, the delta.
NUDGE_COEFFS = (1, 0, 1)


def resolve_play(dw, p, selection_dir, func_names, room_names, object_names, parents):
    pid = p["id"]
    if p["room"] not in room_names:
        raise Refuse("play %s: room %s is not in the data" % (pid, p["room"]))
    # Every play's first fields, in this order, flight or not (one place for the play's number).
    head = {"id": pid, "hash": p["_number"], "room": room_names.index(p["room"]),
            "group": p["group"], "group_var": p.get("group_var")}
    if "flight" in p:
        import flight_play
        try:
            transit = p["flight"].get("transit")
            reactions = transit.get("reactions") if isinstance(transit, dict) else None
            has_edge = isinstance(reactions, list) and any(isinstance(r, dict) and "edge" in r for r in reactions)
            sprites = names(dw, "SPRT") if has_edge else None
            flight = flight_play.resolve(p, object_names, parents, set(dw.code_by_name), sprites,
                                         lambda obj: flight_play.drawn_radius(dw, obj))
            patch = {}
            if "actor_floor" in flight:
                patch = flight_play.actor_floor_sites(flight, dw, p["hinge"], fnv1a64)
            if "close" in flight:
                entry = flight["close"]["entry"]
                if selections_naming(selection_dir, [entry]):
                    raise ValueError("close predicate %s must be interpreted in this AOT selection" % entry)
                flight_play.bind_close(flight, dw, object_names, p["hinge"], fnv1a64)
            if "gate" in flight:
                # The hook is the interpreter's (vm.c OP_BF): generated code of the entry would never ask it, and the
                # attack would start with the enemy still on the top panel. So no selection may name it, on any target.
                entry = flight["gate"]["entry"]
                if selections_naming(selection_dir, [entry]):
                    raise ValueError("attack gate %s must be interpreted in this AOT selection" % entry)
                flight_play.bind_gate(flight, dw, object_names, fnv1a64)
        except (ValueError, OverflowError) as e:
            raise Refuse("play %s: %s" % (pid, e)) from e
        return {**head, "hinge": (p["hinge"]["min"], p["hinge"]["max"]), "flight": flight, **patch}
    if "nudge" in p:
        return resolve_nudge(dw, p, head, selection_dir, object_names, parents)
    var = p["value"]["var"]
    obj = p["value"]["object"]
    if obj not in object_names:
        raise Refuse("play %s: object %s is not in the data" % (pid, obj))
    oi = object_names.index(obj)
    for f in p["writes"]["calls"]:
        if f not in func_names:
            raise Refuse("play %s: call %s is not in the data" % (pid, f))
    kids = descendants(oi, parents)
    if kids:
        raise Refuse("play %s: %s has children (%s), which would run its changed events too"
                     % (pid, obj, ", ".join(object_names[k] for k in kids[:4])))

    found, may, entries = census(dw, var, oi, parents, object_names, func_names)
    sites = p["sites"]
    never = p.get("never", [])
    declared = {site_key(s) for s in sites + never}
    extra = [fmt_key(k) for k in sorted(found, key=str) if k not in declared]
    if extra:
        raise Refuse("play %s: the census finds %d reads that are neither a site nor a never: %s"
                     % (pid, len(extra), "; ".join(extra)))
    missing = [fmt_key(k) for k in sorted(declared, key=str) if k not in found]
    if missing:
        raise Refuse("play %s: %s %s no match in the data" % (pid, "; ".join(missing), "has" if len(missing) == 1 else "have"))

    # A never with "add": the read is `var = var + add`, and the step is that add.
    adds = []
    for s in never:
        if "add" not in s:
            continue
        e, r = found[site_key(s)]
        code, i = r.get("code"), r.get("i")
        ok = ("pc" not in r and i + 3 < len(code) and r["ins"].inst == g.SELF and r["ins"].var_type() == g.VT_NORMAL
              and constant(code[i + 1]) == ("pushi.e", s["add"]) and code[i + 2].op == g.OP_ADD
              and code[i + 3].op == g.OP_POP and code[i + 3].t1 == g.T_VAR and var_name(dw, code[i + 3]) == var
              and code[i + 3].inst == g.SELF and code[i + 3].var_type() == g.VT_NORMAL)
        if not ok:
            raise Refuse("play %s: %s is not %s = %s + %s" % (pid, fmt_key(site_key(s)), var, var, s["add"]))
        adds.append(s["add"])
    if p["value"]["step"] not in adds:
        raise Refuse("play %s: step %d is not a declared commit (a never with \"add\")" % (pid, p["value"]["step"]))

    names_ = sorted({s["entry"] for s in sites})
    events = changed_entries(dw, pid, names_, obj, oi, object_names, selection_dir)
    # A changed entry runs only as the object's own event, dispatched by the runner's Step: never from another event.
    # Every perform where self may be the object: in an entry whose own self may be (SAME), or in a with block on one
    # of the line's from any entry (MAY).
    for n in sorted(entries):
        for c, t, s in entries[n].performs:
            if not (c == MAY or (c == SAME and n in may)):
                continue
            if t is None or s is None or (t, s) in events:
                raise Refuse("play %s: %s performs %s, which can run a changed entry from another event"
                             % (pid, n, "an event it does not name" if t is None or s is None else events[(t, s)]))

    out_sites = []
    for s in sites:
        e, b = found[site_key(s)]
        where = fmt_key(site_key(s))
        if "pc" not in b:
            raise Refuse("play %s: %s is a read, not a comparison" % (pid, where))
        if not b["self"]:
            raise Refuse("play %s: %s does not read self.%s" % (pid, where, var))
        if b["kind"] != "pushi.e":
            raise Refuse("play %s: %s pushes its constant with %s; only pushi.e can be patched" % (pid, where, b["kind"]))
        why = body_writes_only(dw, b, p["writes"], func_names)
        if why:
            raise Refuse("play %s: %s: %s" % (pid, where, why))
        out_sites.append({"entry": e, "index": e["index"], "offset": b["const"].addr - e["abs"],
                          "word": b["const"].word, "next": b["cmp"].word, "pc": b["pc"], "group": s["group"],
                          "where": where})

    gnames = list(p["groups"])
    coeffs = {gname: group_coeffs(p, gname) for gname in gnames}
    lo, hi = p["hinge"]["min"], p["hinge"]["max"]
    site_keys = {site_key(s): s for s in sites}
    # The text thresholds of each entry: every comparison whose branch is the declared write.
    text = {}
    for key, (e, b) in found.items():
        if key[1] == "read":
            continue
        if body_writes_only(dw, b, p["writes"], func_names) is None:
            text.setdefault(e["name"], []).append((key, b["pc"]))
    for h in range(lo, hi + 1):
        shift = {gname: p["value"]["step"] * pets(coeffs[gname], h) for gname in gnames}
        for s in out_sites:
            v = s["pc"] + shift[s["group"]]
            if not -32768 <= v <= 32767:
                raise Refuse("play %s: %s is %d at hinge %d, outside pushi.e's 16 bits" % (pid, s["where"], v, h))
        for name, items in text.items():
            vals = [(pc, pc + (shift[site_keys[k]["group"]] if k in site_keys else 0), k) for k, pc in items]
            for i in range(len(vals)):
                for j in range(i + 1, len(vals)):
                    a, b2 = vals[i], vals[j]
                    if (a[0] > b2[0]) - (a[0] < b2[0]) != (a[1] > b2[1]) - (a[1] < b2[1]):
                        raise Refuse("play %s: at hinge %d, %s and %s change their order (%d, %d -> %d, %d)"
                                     % (pid, h, fmt_key(a[2]), fmt_key(b2[2]), a[0], b2[0], a[1], b2[1]))
    out_entries = []
    for name in names_:
        e = dw.code_by_name[name]
        resident = bytes(dw.data[e["abs"]:e["abs"] + e["length"]])
        out_entries.append({"name": name, "index": e["index"], "length": e["length"], "digest": fnv1a64(resident)})
    for s in out_sites:
        s["slot"] = names_.index(s["entry"]["name"])
        if s["offset"] % 4 or s["offset"] + 8 > s["entry"]["length"]:
            raise Refuse("play %s: %s's words are not whole words inside the entry" % (pid, s["where"]))
    return {**head, "hinge": (lo, hi), "step": p["value"]["step"], "groups": gnames,
            "coeffs": coeffs, "sites": out_sites, "entries": out_entries,
            "census": {"reads": len(found), "may": len(may)}}


# ---------------------------------------------------------------------------------------------------------
# Output

HEADER = """// Generated by tools/aot/playchange.py from the player's own data.win and %s. Do not edit; never commit.
#ifdef __3DS__
#define PLAY_APPEND __attribute__((section(".rodata_playappend_in_text")))
#define PLAY_GATE __attribute__((section(".rodata_g140gate")))
#define PLAY_TRANSIT __attribute__((section(".rodata_hingetransit_in_text")))
#define PLAY_KEEP __attribute__((used))
#else
#define PLAY_APPEND
#define PLAY_GATE
#define PLAY_TRANSIT
#define PLAY_KEEP
#endif
#include "play/play_change.h"
"""
ENTRIES_MAX = 4  # CTR_PLAY_ENTRIES_MAX (engine/src/play/play_change.h)


def fnv1a64(data):
    h = 0xCBF29CE484222325
    for b in data:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h


def emit(plays, decl_name):
    import flight_play
    lines = [HEADER % decl_name]
    rows, primary, gated, gates, transits = [], [], [], [], []
    for n, p in enumerate(plays):
        if "gate" in p.get("flight", {}):
            # An attack gate (play_gate.c): every record in the gate's own late section, admitted through the
            # catalog only (never the bytecode table), so no earlier play record moves or grows.
            import flight_play
            flight_play.emit_gate(lines, n, p["flight"], " PLAY_GATE")
            group = p["group"]
            gated.append("    {0x%08Xu, %d, %d, %s, %d, %d, 0, 0, 0, 0, NULL, NULL, NULL, &ctrFlight%d}," % (
                p["hash"], p["room"], -1 if group is None else group,
                "NULL" if group is None else g.c_string(p["group_var"]), *p["hinge"], n))
            gates.append("    &ctrFlight%dGate," % n)
            continue
        if "transit" in p.get("flight", {}):
            # A hinge transit (play/hinge_transit.inc): every record, and its row, in the transit's own late section
            # (after every other area), admitted through the catalog only, so no earlier record moves or grows.
            flight_play.emit(lines, n, p["flight"], " PLAY_TRANSIT")
            group = p["group"]
            transits.append("    {0x%08Xu, %d, %d, %s, %d, %d, 0, 0, 0, 0, NULL, NULL, NULL, &ctrFlight%d}," % (
                p["hash"], p["room"], -1 if group is None else group,
                "NULL" if group is None else g.c_string(p["group_var"]), *p["hinge"], n))
            continue
        # A fixed start's records go to the appended section and only into the admission catalog, so the retained
        # primary table and its plans keep their bytes.
        appended = any(row[3] for row in p.get("flight", {}).get("births", ()))
        section = " PLAY_APPEND" if appended else ""
        if "flight" in p:
            flight_play.emit(lines, n, p["flight"], section)
            if not p.get("entries"):
                group = p["group"]
                row = "    {0x%08Xu, %d, %d, %s, %d, %d, 0, 0, 0, 0, NULL, NULL, NULL, &ctrFlight%d}," % (
                    p["hash"], p["room"], -1 if group is None else group,
                    "NULL" if group is None else g.c_string(p["group_var"]), *p["hinge"], n)
                rows.append(row)
                if not appended:
                    primary.append(row)
                continue
        lines.append("static const CtrPlayEntry ctrPlayEntries%d[%d] = {" % (n, len(p["entries"])))
        for e in p["entries"]:
            lines.append("    {%d, %du, 0x%016Xull, %s}," % (e["index"], e["length"], e["digest"], g.c_string(e["name"])))
        lines.append("};")
        lines.append("static const CtrPlaySite ctrPlaySites%d[%d] = {" % (n, len(p["sites"])))
        for s in p["sites"]:
            lines.append("    {%d, 0x%04Xu, 0x%08Xu, 0x%08Xu, %d, %d}, // %s" % (
                s["slot"], s["offset"], s["word"], s["next"], s["pc"], p["groups"].index(s["group"]),
                s["where"].replace("*/", "")))
        lines.append("};")
        lines.append("static const CtrPlayGroup ctrPlayGroups%d[%d] = {" % (n, len(p["groups"])))
        for gname in p["groups"]:
            a, b, d = p["coeffs"][gname]
            lines.append("    {%d, %d, %d}, // %s" % (a, b, d, gname))
        lines.append("};")
        row = "    {0x%08Xu, %d, %d, %s, %d, %d, %d, %d, %d, %d, ctrPlayEntries%d, ctrPlaySites%d, ctrPlayGroups%d, %s}, // %s" % (
            p["hash"], p["room"], -1 if p["group"] is None else p["group"],
            "NULL" if p["group"] is None else g.c_string(p["group_var"]), p["hinge"][0], p["hinge"][1], p["step"],
            len(p["entries"]), len(p["sites"]), len(p["groups"]), n, n, n, "&ctrFlight%d" % n if "flight" in p else "NULL", p["id"])
        rows.append(row)
        primary.append(row)
    lines.append("static const CtrPlayFight ctrPlayFights[%d] = {" % max(1, len(primary)))
    lines.extend(primary or ["    {0}"])
    lines.append("};")
    lines.append("const CtrPlayTable CtrPlay_table = {%d, ctrPlayFights};" % len(primary))
    # Keep the frozen bytecode table and all the plans/copies it refers to in
    # place. The complete, flat admission catalog shares those plans and copies. Each later kind of play (the gates,
    # then the hinge transits) adds a fuller copy in its own section; CtrPlay_catalog keeps its section and size and
    # names the fullest, and every earlier array keeps its place and bytes, read by nothing (PLAY_KEEP).
    catalog = None  # (the CtrPlay_catalog definition's section, the array it names, its count)
    if gated:
        if len(rows) != len(primary):
            lines.append("static const CtrPlayFight ctrPlayCatalog[] PLAY_APPEND PLAY_KEEP = {")
            lines.extend(rows)
            lines.append("};")
        lines.append("static const CtrPlayFight ctrPlayCatalogGated[] PLAY_GATE%s = {" % (" PLAY_KEEP" if transits else ""))
        lines.extend(rows + gated)
        lines.append("};")
        catalog = (" PLAY_APPEND" if len(rows) != len(primary) else " PLAY_GATE", "ctrPlayCatalogGated",
                   len(rows) + len(gated))
    elif len(rows) != len(primary):
        lines.append("static const CtrPlayFight ctrPlayCatalog[] PLAY_APPEND%s = {" % (" PLAY_KEEP" if transits else ""))
        lines.extend(rows)
        lines.append("};")
        catalog = (" PLAY_APPEND", "ctrPlayCatalog", len(rows))
    if transits:
        lines.append("static const CtrPlayFight ctrPlayCatalogTransit[] PLAY_TRANSIT = {")
        lines.extend(rows + gated + transits)
        lines.append("};")
        catalog = (catalog[0] if catalog else " PLAY_TRANSIT", "ctrPlayCatalogTransit",
                   len(rows) + len(gated) + len(transits))
    if catalog:
        lines.append("const CtrPlayTable CtrPlay_catalog%s = {%d, %s};" % (catalog[0], catalog[2], catalog[1]))
    else:
        lines.append('extern const CtrPlayTable CtrPlay_catalog __attribute__((alias("CtrPlay_table")));')
    if gated:
        lines.append("static const CtrFlightGate* const ctrPlayGates[%d] PLAY_GATE = {" % len(gates))
        lines.extend(gates)
        lines.append("};")
        lines.append("const CtrFlightGateTable CtrPlay_gates PLAY_GATE = {%d, ctrPlayGates};" % len(gates))
    lines.extend([
        "const CtrPlayMadDummyNames CtrPlay_madDummyNames = {",
        '    .boss = "obj_maddummy", .missile = "blt_dummymissle",',
        '    .lip = "obj_uborder", .left = "obj_lborder", .right = "obj_rborder",',
        "};",
    ])
    flight_play.emit_transits(lines, plays)
    # Re-entry rows (flight_play.resolve), each naming its plan; a plan's rows keep their declared order.
    reentries = ["    {&ctrFlight%d, %d, %d, {%d, %d}, {%d, %d}, %s, {%d, %d}, %d}," % (
                     n, r["object"], r["lip"], *r["approach"], *r["accel"], "true" if r["twin"] else "false",
                     *r.get("hidden", (1, 1)), r.get("band", 0))
                 for n, p in enumerate(plays) for r in p.get("flight", {}).get("reentry", ())]
    if reentries:
        lines.append("static const CtrFlightReentry ctrPlayReentries[] = {")
        lines.extend(reentries)
        lines.append("};")
    lines.append("const CtrFlightReentries CtrPlay_reentries = {%d, %s};" %
                 (len(reentries), "ctrPlayReentries" if reentries else "NULL"))
    return "\n".join(lines) + "\n"


def declaration_path(game):
    return os.path.join(ROOT, "tools", "layout", "play", game + "-play.json")


def build(game, data, play_path, compose_dir, selection_dir):
    """aot_play.c's text for the game; raises Refuse."""
    global INS_DATA
    scenes = compose_scenes(compose_dir, game)
    if not os.path.exists(play_path):
        # The other way round: a scene that names a play needs the play's declaration.
        for fname, sc in scenes:
            if play_of(sc) is not None:
                raise Refuse("compose scene %s group %s (%s) names play %s, and there is no play declaration (%s)"
                             % (sc.get("room"), sc.get("group"), fname, play_of(sc), os.path.basename(play_path)))
        return emit([], "no declaration")
    plays = check_declaration(load_declaration(play_path), game, scenes)
    for p in plays:
        p["_lifts"] = {name: lift_rows(p, name, data) for name in p.get("lifts", {})}
        rows = p.get("flight", {}).get("reentry")
        if "transit" in p.get("flight", {}) or (isinstance(rows, list)
                                                and any(isinstance(r, dict) and "hidden" in r for r in rows)):
            import flight_play
            try:
                p["_view"] = flight_play.transit_view(p, data)
            except ValueError as e:
                raise Refuse("play %s: %s" % (p["id"], e)) from e
    dw = g.DataWin(data)
    dw.patch_operands()
    INS_DATA = bytes(dw.data)
    func_names = [f["name"] for f in dw.funcs]
    room_names = names(dw, "ROOM")
    object_names = names(dw, "OBJT")
    import build_scenes
    parents = build_scenes.Names(data).parents
    if parents is None:
        raise Refuse("the data's objects have no parents table the builder reads")
    out = [resolve_play(dw, p, selection_dir, func_names, room_names, object_names, parents) for p in plays]
    for p in out:
        if "flight" in p and "gate" in p["flight"]:
            t = p["flight"]["gate"]
            print("PLAY: %s: an attack gate on %s +%d, at most %d Steps a wait, while %s" %
                  (p["id"], t["entry"], t["offset"], t["most"], t["latch"]))
            continue
        if "flight" in p:
            print("PLAY: %s: %d generator deadlines, %d birth rules" %
                  (p["id"], len(p["flight"]["deadlines"]), len(p["flight"]["births"])))
            continue
        if "nudge" in p:
            print("PLAY: %s: %d sites in %d entry, each constant moved by %d in Split"
                  % (p["id"], len(p["sites"]), len(p["entries"]), p["nudge"]))
            continue
        print("PLAY: %s: %d sites in %d entries; the census counts %d reads, in %d entries whose self may be the object"
              % (p["id"], len(p["sites"]), len(p["entries"]), p["census"]["reads"], p["census"]["may"]))
    return emit(out, os.path.basename(play_path))


def tool_modules():
    """The files of every module of tools/ loaded now (this file's own readers: the layout and compose code the lift
    and the census read the data with), relative to the repository."""
    out = set()
    tools = os.path.join(ROOT, "tools") + os.sep
    for m in list(sys.modules.values()):
        f = getattr(m, "__file__", None)
        if f and os.path.abspath(f).startswith(tools) and f.endswith(".py") and os.path.isfile(f):
            out.add(os.path.relpath(os.path.abspath(f), ROOT).replace(os.sep, "/"))
    return sorted(out)


def stamp_lines(fixed, modules):
    lines = ["%s %s" % (os.path.basename(p), file_sha(p)) for p in fixed]
    lines += ["module %s %s" % (m, file_sha(os.path.join(ROOT, m))) for m in modules]
    return "\n".join(lines)


def stamp_current(stamp, fixed):
    """Whether the stamp's inputs are all as they were: the fixed inputs, and every module the last build loaded."""
    with open(stamp, encoding="utf-8") as f:
        lines = f.read().strip().split("\n")
    want = stamp_lines(fixed, []).split("\n")
    if lines[:len(want)] != want:
        return False
    for line in lines[len(want):]:
        parts = line.split(" ")
        if len(parts) != 3 or parts[0] != "module":
            return False
        path = os.path.join(ROOT, parts[1])
        if not os.path.exists(path) or file_sha(path) != parts[2]:
            return False
    return True


def prepare(game, target, found, out, play=None, compose_dir=None, selection_dir=None):
    """prepare.py's step for a build that makes a composer pack (prepare.py --compose; any other build has no table
    and never comes here): DIR/aot_play.c, made again only when the declaration, the compose declarations, the
    selections, the data, this file or any module the last build read the data with changed. 0, or 2 when the
    build refuses (the message says why)."""
    stamp, made = os.path.join(out, STAMP_NAME), os.path.join(out, OUT_NAME)
    data = os.path.join(found, "data.win") if os.path.isdir(found) else found
    play = play or declaration_path(game)
    compose_dir = compose_dir or os.path.join(ROOT, "tools", "layout", "compose")
    selection_dir = selection_dir or os.path.join(HERE, "selection")
    fixed = [os.path.abspath(__file__), os.path.join(HERE, "gmlaot.py")]
    if rebuild := os.environ.get("CTRPORT_ARCHIVE_REBUILD"):
        fixed.append(rebuild)
    fixed += [data, play] if os.path.exists(play) else []  # no declaration: the empty table, whatever the data
    fixed += sorted(glob.glob(os.path.join(compose_dir, game + "-*.json")))
    fixed += sorted(glob.glob(os.path.join(selection_dir, "*.txt")))
    if os.path.exists(stamp) and os.path.exists(made) and stamp_current(stamp, fixed):
        return 0
    try:
        text = build(game, data, play, compose_dir, selection_dir)
    except Refuse as e:
        print("PLAY: refused: %s" % e)
        for p in (stamp, made):
            if os.path.exists(p):
                os.remove(p)
        return 2
    os.makedirs(out, exist_ok=True)
    with open(made, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    with open(stamp, "w", encoding="utf-8", newline="\n") as f:
        f.write(stamp_lines(fixed, tool_modules()) + "\n")
    print("PLAY: %s" % made)
    return 0


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--game", required=True)
    ap.add_argument("--data", required=True, help="the data.win, or its folder")
    ap.add_argument("--out", required=True)
    ap.add_argument("--play")
    ap.add_argument("--compose", default=os.path.join(ROOT, "tools", "layout", "compose"))
    ap.add_argument("--selection", default=os.path.join(HERE, "selection"))
    a = ap.parse_args(argv[1:])
    data = os.path.join(a.data, "data.win") if os.path.isdir(a.data) else a.data
    try:
        text = build(a.game, data, a.play or declaration_path(a.game), a.compose, a.selection)
    except Refuse as e:
        print("PLAY: refused: %s" % e)
        return 2
    os.makedirs(a.out, exist_ok=True)
    with open(os.path.join(a.out, OUT_NAME), "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
