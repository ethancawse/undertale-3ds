"""Builder list of UNDERTALE Old's border-self objects, for engine/src/z_borderrun.c's border run.

A border-self object is one whose own Draw event is draw_self_border() and nothing else: one Draw Normal event with
one action, whose code entry is exactly `call draw_self_border (0 arguments); popz` (12 bytes), where the script
draw_self_border is exactly `pushi 0; conv; pushi 0; conv; call draw_self_border_true (2 arguments); popz` (28
bytes). Sans's bone walls are one; so are Asgore's sided fire and 21 other bullet objects in the Steam data. Between
two such instances that follow each other in the frame's draw list, the only GML that runs is that script (its native
body, engine/src/z_asgborder.c), so the border run may work out a whole run of them at the first one's call and draw
them back to back (engine/src/z_borderrun.c says why that is exact). Which objects qualify is decided here, from the
bytecode, at build time; the run reads only this list.

The list is written only for the data versions this check was run on, and only when the two scripts have
these shapes and none of the objects is the covered-star key's object (tools/aot/dskip.py: that object has no Draw
event, so it can't be one; z_borderrun.c asserts the same against dskip_key.inc when it compiles). Otherwise the
include holds an empty list, the run never forms, every wall takes the script's body, and z_borderrun.c logs that
once (a visible fallback).

Run with -I:  py -3 -I tools/aot/borderrun.py --out <private-build>/borderrun_objects.inc [--data <game folder>]
The output is a private build input (object numbers), never source or an export.
"""
import argparse
import hashlib
from pathlib import Path
import struct
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import data_versions  # noqa: E402
import gmlaot  # noqa: E402

# The data.win files this check was run on: Windows Steam 1.08 and GOG 1.08 (24 objects in each, the same numbers),
# by their sizes in platform/3ds/data_versions.inc: once the table accepts the file (size and SHA-256), its size
# picks its row, since no two UNDERTALE rows there share a size (test_borderrun.py checks that).
CHECKED_SIZES = {62921978, 62951906}
EVENT_DRAW = 8   # GameMaker's event type; the engine's EVENT_DRAW
DRAW_NORMAL = 0  # its Draw subtype
OUTER = "draw_self_border"
INNER = "draw_self_border_true"
NO_LIST = ()


class Data:
    """The tables the check reads: code entries (bytecode by index), function names by call operand (after the VM's
    operand patch), script name -> code entry, and each object's Draw Normal events (a list of action code ids per
    event). Tests build one by hand."""

    def __init__(self, code, funcs, scripts, draws):
        self.code = code        # code index -> (offset, bytes of the entry from its offset) or None
        self.funcs = funcs      # function index -> name
        self.scripts = scripts  # script name -> code index
        self.draws = draws      # object index -> [[code id of each action] for each Draw Normal event]


def read_data(path):
    dw = gmlaot.DataWin(str(path))
    dw.patch_operands()
    code = []
    for e in dw.code:
        code.append(None if e is None else (e["offset"], bytes(dw.data[e["abs"] + e["offset"]:e["abs"] + e["length"]])))
    funcs = [f["name"] for f in dw.funcs]
    scripts = {}
    start, size = dw.chunks["SCPT"]
    for i in range(dw.u32(start) if size else 0):
        p = dw.u32(start + 4 + 4 * i)
        if p:
            scripts.setdefault(dw.string(dw.u32(p)), dw.i32(p + 4))
    draws = {}
    start = dw.chunks["OBJT"][0]
    for obj in range(dw.u32(start)):
        p = dw.u32(start + 4 + 4 * obj)
        if p == 0:
            continue
        # GameMaker 1.4 (WAD 16): 16 words from the name to angularDamping, the vertex count, friction, awake,
        # kinematic, the physics vertices (two floats each), then the event types' pointer list.
        vertices = dw.i32(p + 64)
        q = p + 80 + 8 * max(vertices, 0)
        if dw.u32(q) <= EVENT_DRAW:
            continue
        events = dw.u32(q + 4 + 4 * EVENT_DRAW)
        found = []
        for j in range(dw.u32(events)):
            ev = dw.u32(events + 4 + 4 * j)
            if dw.u32(ev) != DRAW_NORMAL:
                continue
            actions = ev + 4
            found.append([dw.i32(dw.u32(actions + 4 + 4 * k) + 32) for k in range(dw.u32(actions))])
        if found:
            draws[obj] = found
    return Data(code, funcs, scripts, draws)


def words(blob):
    return struct.unpack("<%dI" % (len(blob) // 4), blob)


def is_call(data, w, f, argc, name):
    """`call <name>(argc)`: the opcode, the argument count and the patched operand's function name."""
    return (w >> 24) == gmlaot.OP_CALL and (w & 0xFFFF) == argc and 0 <= f < len(data.funcs) and data.funcs[f] == name


def script_entry(data, name, length):
    """The script's code entry when it starts its own bytecode (offset 0) and has this length, else None."""
    index = data.scripts.get(name)
    if index is None or not 0 <= index < len(data.code) or data.code[index] is None:
        return None
    offset, blob = data.code[index]
    return index if offset == 0 and len(blob) == length else None


def border_self(data):
    """(object numbers, why): the border-self objects in object order, or NO_LIST and the reason."""
    outer = script_entry(data, OUTER, 28)
    if outer is None:
        return NO_LIST, "%s is not a 28-byte script" % OUTER
    w = words(data.code[outer][1])
    if not ((w[0] >> 24) == gmlaot.OP_PUSHI and (w[0] & 0xFFFF) == 0 and (w[1] >> 24) == gmlaot.OP_CONV and
            (w[2] >> 24) == gmlaot.OP_PUSHI and (w[2] & 0xFFFF) == 0 and (w[3] >> 24) == gmlaot.OP_CONV and
            is_call(data, w[4], w[5], 2, INNER) and (w[6] >> 24) == gmlaot.OP_POPZ):
        return NO_LIST, "%s is not %s(0, 0)" % (OUTER, INNER)
    if data.scripts.get(INNER) is None:
        return NO_LIST, "no script %s" % INNER
    out = []
    for obj in sorted(data.draws):
        events = data.draws[obj]
        if len(events) != 1 or len(events[0]) != 1:
            continue
        code = events[0][0]
        if not 0 <= code < len(data.code) or data.code[code] is None:
            continue
        offset, blob = data.code[code]
        if offset != 0 or len(blob) != 12:
            continue
        w = words(blob)
        if is_call(data, w[0], w[1], 0, OUTER) and (w[2] >> 24) == gmlaot.OP_POPZ:
            out.append(obj)
    if not out:
        return NO_LIST, "no object's Draw event is %s() alone" % OUTER
    return tuple(out), "%d objects" % len(out)


def dskip_object(path):
    """The covered-star key's object number (tools/aot/dskip.py's bullet, found by the SHA-1 of its name), or -1."""
    import dskip
    import loadscreen_art as art
    wad = art.Wad(path)
    try:
        for i, o in enumerate(dskip.objects(wad)):
            if o[0] and hashlib.sha1(o[0].encode("utf-8")).hexdigest() == dskip.BULLET:
                return i
    finally:
        wad.close()
    return -1


def derive(path):
    """(object numbers, why) for one data.win or game.ios."""
    revision, known = data_versions.load_table()
    accepted, _, _ = data_versions.check_file(path, "undertale", "root", revision, known, {})
    if not accepted or Path(path).stat().st_size not in CHECKED_SIZES:
        return NO_LIST, "data not among the checked versions"
    objects, why = border_self(read_data(path))
    if objects and dskip_object(path) in objects:
        return NO_LIST, "the covered-star key's object is a border-self object"
    return objects, why


def write_include(path, objects, why):
    text = ("// Generated by tools/aot/borderrun.py from the game's data; "
            "part of the release's source archive (see SOURCE.md).\n"
            "// tools/aot/borderrun.py: %s\n#define BORDER_RUN_COUNT %d\n#define BORDER_RUN_OBJECTS(X)%s\n"
            % (why, len(objects), "".join(" X(%d)" % o for o in objects)))
    path = Path(path)
    if path.is_file() and path.read_text(encoding="utf-8") == text:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    with temporary.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(text)
    temporary.replace(path)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("--data", help="UNDERTALE folder (data.win or game.ios)")
    args = parser.parse_args(argv)
    objects, why = NO_LIST, "no game data"
    try:
        import prepare
        folder = prepare.find_data("undertale", args.data)
        path = next((Path(folder) / n for n in ("data.win", "game.ios") if folder and (Path(folder) / n).is_file()), None)
        if path is not None:
            objects, why = derive(path)
    except (OSError, ValueError, KeyError, IndexError, struct.error) as error:
        objects, why = NO_LIST, "not checked (%s)" % error
    write_include(args.out, objects, why)
    print("Border run: %s" % ("list written, " + why if objects else "EMPTY list (every wall takes the script's body), " + why))
    return 0


if __name__ == "__main__":
    sys.exit(main())
