"""Generate the guards for the Ruins Froggit's 3DS Mode hint.

The game's English text table adds three strings to its map under three keys. This tool records each value's STRG
index, length, SHA-1 digest and bytecode push offset, plus the STRG index and push offset for its key. At VM_create,
the runtime replaces all three strings when the loaded STRG entries and the recorded bytecode sites match. The
guards use the bytes the VM loaded. The cached digest for the whole data file is used for no runtime decision.

The file is read once. Its digest is checked against tools/aot/data_versions.py's table on the bytes the parser read,
before anything else is taken from them, so the bytes verified are the bytes parsed. The
include is written only for a recognized version, and only when the text table is found by the SHA-1 of its entry
name, each key (by the SHA-1 of its name) is added exactly once, each string is pushed by exactly one string push in
the whole CODE chunk (so no other line shares it; the runtime checks only the recorded sites, a known limit for
hand-edited data), and each string holds no NUL and ends with the box-end code at which the replacement resumes.
Anything else, including a parser rejection, replaces any earlier include with rows that never
match. The game then keeps its own line. The generated include contains only numeric metadata and digests.

Run with -I:  py -3 -I tools/aot/froghint.py --out <private-build>/froghint_guards.inc [--data <game folder>]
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

# SHA-1 of the English text table's code entry name, then of the three keys, in box order.
TABLE = "909413452970165d9a8f081f9fc31566c0bec227"
KEYS = ("35ab3c7a87fc5fdd454b4f5066f1ce3fbeba4df8", "e886e09d405667753c544eb982d1d4e906eeb419",
        "d66158e1843c5539ec4147c4050c5ec960cdffd9")
PUSH_STRING = 0xC0060000  # opcode 0xC0 (Push), first type 6 (string); the next word is the STRG index
PUSH_MASK = 0xFF0F0000  # the opcode and the first type; z_froghint.c matches pushes the same way
NO_MATCH = (0xFFFFFFFF, b"", 0, 0xFFFFFFFF, 0)  # an index past every STRG count: the runtime leaves the line alone


def sha1(text):
    return hashlib.sha1(text.encode("utf-8")).hexdigest()


def instructions(dw, entry):
    blob = bytes(dw.data[entry["abs"]:entry["abs"] + entry["length"]])
    out, a = [], 0
    while a < len(blob):
        x = gmlaot.Instr(blob, a)
        out.append(x)
        a = x.next
    return out


def table_entry(dw):
    found = [e for name, e in dw.code_by_name.items() if sha1(name) == TABLE and e["offset"] == 0]
    if len(found) != 1:
        raise ValueError("text table entry not found once")
    return found[0]


def key_values(dw, entry):
    """{key digest: [(value STRG index, value push's file offset, key STRG index, key push's file offset), ...]} for
    each map add of a constant key and a constant value."""
    strg = dw.chunks["STRG"][0]
    count = dw.u32(strg)
    adds = {k: [] for k in KEYS}
    ins = instructions(dw, entry)
    for k in range(len(ins) - 5):
        value, _, key, _, _, call = ins[k:k + 6]
        if not (value.op == 0xC0 and value.t1 == 6 and key.op == 0xC0 and key.t1 == 6 and call.op == 0xD9):
            continue
        if dw.funcs[call.extra]["name"] != "ds_map_add" or key.extra >= count or value.extra >= count:
            continue
        digest = sha1(dw.strg(key.extra).decode("utf-8", "replace"))
        if digest in adds:
            adds[digest].append((value.extra, entry["abs"] + value.addr, key.extra, entry["abs"] + key.addr))
    return adds


def push_count(dw, index):
    """String pushes of STRG index anywhere in the CODE chunk, at word-aligned file offsets."""
    start, size = dw.chunks["CODE"]
    needle = struct.pack("<I", index)
    data, at, n = bytes(dw.data[start:start + size]), 4, 0
    while True:
        at = data.find(needle, at)
        if at < 0:
            return n
        if (start + at) % 4 == 0 and struct.unpack_from("<I", data, at - 4)[0] & PUSH_MASK == PUSH_STRING:
            n += 1
        at += 1


def rows(dw):
    """Return the index, bytes and push-site metadata for each guarded value, in box order."""
    adds = key_values(dw, table_entry(dw))
    out = []
    for key in KEYS:
        if len(adds[key]) != 1:
            raise ValueError("a key is not added exactly once")
        index, site, key_index, key_site = adds[key][0]
        if push_count(dw, index) != 1:
            raise ValueError("a string is shared with other code")
        text = bytes(dw.strg(index))
        if not text.endswith(b"/") or b"%" in text:
            raise ValueError("a string's box end is not the one the hint continues from")
        if b"\0" in text:
            raise ValueError("a string holds a NUL")
        if site % 4 or key_site % 4:
            raise ValueError("a push is not word-aligned")
        out.append((index, text, site, key_index, key_site))
    if len({r[0] for r in out}) != len(out):
        raise ValueError("the keys share a string")
    return out


def include(found):
    """Emit one guard row per string with length, push sites and a binary SHA-1 digest."""
    cells, digests = [], []
    offset = 0
    for index, data, site, key_index, key_site in found:
        digest = hashlib.sha1(data).digest()
        digests.append(", ".join(f"0x{byte:02x}u" for byte in digest))
        cells.append(f"{{ {index}u, {len(data)}u, {offset}u, {site}u, {key_index}u, {key_site}u }}")
        offset += len(digest)
    continuation = "\\" + "\n"
    separator = ", " + continuation + "    "
    return ("// Generated by tools/aot/froghint.py from the game's data; "
            "part of the release's source archive (see SOURCE.md).\n"
            "#define FH_GUARD_ROWS " + continuation + "    " + separator.join(cells) + "\n"
            "#define FH_GUARD_DIGESTS " + continuation + "    " + separator.join(digests) + "\n")


def guards(path, known):
    """Rows for the data.win at path, verified and parsed from one read of its bytes."""
    dw = gmlaot.DataWin(str(path))  # the file's bytes, read once (dw.data), and its chunk table
    data = bytes(dw.data)
    digest = hashlib.sha256(data).hexdigest()
    if ("undertale", "root", len(data), digest) not in known:
        raise ValueError("data version not recognized")
    dw.patch_operands()
    return rows(dw)


def write(path, text):
    if path.is_file() and path.read_text(encoding="utf-8") == text:
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_name(path.name + ".tmp")
    with temp.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(text)
    temp.replace(path)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--data")
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args(argv)
    found, why = [NO_MATCH] * len(KEYS), "no game data"
    try:
        import prepare
        folder = prepare.find_data("undertale", args.data)
        path = next((Path(folder) / n for n in ("data.win", "game.ios") if folder and (Path(folder) / n).is_file()),
                    None)
        if path is not None:
            found = guards(path, data_versions.load_table()[1])
            why = None
    except (Exception, SystemExit) as error:  # gmlaot.DataWin stops with SystemExit on a file it can't parse
        found, why = [NO_MATCH] * len(KEYS), str(error) or type(error).__name__
    write(args.out, include(found))
    if why:
        print("Froggit hint: %s; the game's own line stays" % why)
    else:
        print("Froggit hint: %d strings guarded by length, digest and push sites" % len(found))
    return 0


if __name__ == "__main__":
    sys.exit(main())
