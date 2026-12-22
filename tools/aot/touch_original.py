#!/usr/bin/env python3
"""Resolve Original battle touch's lower-screen draw declarations against UNDERTALE data."""

from __future__ import annotations
import argparse
from dataclasses import dataclass
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "layout"))
from build_scenes import Names
from compose_code import Cannot, DRAW_EVENT, call_sites


@dataclass(frozen=True)
class LowerDraw:
    object_name: str
    role: str
    event: str | None = None
    calls: tuple[str, ...] = ()


DECLARATIONS = (
    LowerDraw("obj_battlecontroller", "OT_MENU", "gml_Object_obj_battlecontroller_Draw_0",
              ("draw_rectangle", "draw_text", "draw_sprite", "draw_sprite_ext")),
    # The battle's writers: the box's text and every monster's speech share the object and its Draw. OT_TEXT: the box's
    # text when made at the ideal border's top-left, speech otherwise (z_touch_original.c's otWriterRole, origpadtext).
    LowerDraw("OBJ_WRITER", "OT_TEXT", "gml_Object_obj_base_writer_Draw_0"),
    LowerDraw("OBJ_INSTAWRITER", "OT_TEXT", "gml_Object_obj_base_writer_Draw_0"),
    LowerDraw("obj_heart", "OT_CURSOR"),
    LowerDraw("obj_fightbt", "OT_HUD"),
    LowerDraw("obj_talkbt", "OT_HUD"),
    LowerDraw("obj_itembt", "OT_HUD"),
    LowerDraw("obj_spellbt", "OT_HUD"),
    LowerDraw("obj_sparebt", "OT_HUD"),
    LowerDraw("obj_fadebar", "OT_FIGHT"),
    LowerDraw("obj_target", "OT_FIGHT"),
    LowerDraw("obj_targetchoice", "OT_FIGHT"),
    LowerDraw("obj_targetchoiceshoe", "OT_FIGHT"),
    LowerDraw("obj_targetchoicefist", "OT_FIGHT"),
    LowerDraw("obj_targetchoiceHITSEVERYONE", "OT_FIGHT"),
    LowerDraw("obj_xtarget", "OT_FIGHT", "gml_Object_obj_xtarget_Draw_0"),
    LowerDraw("obj_ztarget", "OT_FIGHT", "gml_Object_obj_ztarget_Draw_0"),
    LowerDraw("obj_shoetargettest", "OT_FIGHT", "gml_Object_obj_shoetargettest_Draw_0"),
    # origfade: the stock battle box stays on top and fades with the turn: its four borders and the controller's black
    # fill (the game's filled-rectangle script, which the 3DS runs as a builtin: NATIVE_SCRIPT_CALLS).
    LowerDraw("obj_lborder", "OT_BOX"),
    LowerDraw("obj_uborder", "OT_BOX"),
    LowerDraw("obj_rborder", "OT_BOX"),
    LowerDraw("obj_dborder", "OT_BOX"),
    LowerDraw("obj_battlecontroller", "OT_BOX", "gml_Object_obj_battlecontroller_Draw_0", ("ossafe_fill_rectangle",)),
    # origfade: the battle entry's flying SOUL glides on to the lower screen's FIGHT button.
    LowerDraw("obj_transheart", "OT_ENTRY"),
    # Only the trident's own afterimages cross the hinge; the broken MERCY button stays with the HUD.
    LowerDraw("obj_asgorefakespear", "OT_TRIDENT"),
    LowerDraw("obj_genafterimage", "OT_TRIDENT"),
    LowerDraw("obj_mercybutton_shatter", "OT_MERCY_SHATTER"),
    LowerDraw("obj_mercybutton_part", "OT_MERCY_SHATTER"),
    LowerDraw("obj_lastbeam", "OT_HELD_BEAM_DRAW", "gml_Object_obj_lastbeam_Draw_0", ("draw_triangle_color",)),
)

NATIVE_BORDER_IDS = ("obj_lborder", "obj_uborder", "obj_rborder", "obj_dborder")

# Scripts the 3DS runs as builtins (engine/src/z_utrect.c: the filled-rectangle script, found there by its bytecode). A
# builtin's draw runs at its call's own return address, as a draw builtin's does, so a row can name a call of one. Any
# other script runs its own code entry, where the call's site is no longer the running one.
NATIVE_SCRIPT_CALLS = frozenset({"ossafe_fill_rectangle"})

# Sans's menu bones draw with the buttons (the row's) and with the SOUL (the menu box's);
# his escape's fake FIGHT and open box continue onto the lower screen once it is dropped (z_touch_original.c). All
# default sprites. They are the table's second part, an array of their own, so the stock array keeps its bytes.
SANS_DECLARATIONS = (
    LowerDraw("obj_menubone_bottom", "OT_HUD"),
    LowerDraw("obj_menubone", "OT_CURSOR"),
    LowerDraw("obj_s_fakefightbt", "OT_ESCAPE_FIGHT"),
    LowerDraw("obj_emptyborder_s", "OT_ESCAPE_BOX"),
)


def verified_rows(names):
    """The stock rows and Sans's rows."""
    if len(names.objects) != 1709 or tuple(names.objects[759:763]) != NATIVE_BORDER_IDS:
        raise Cannot("stock battle border identities changed")
    if names.objects[482] != "obj_asgorefakespear" or names.sprites[641] != "spr_asgorespear":
        raise Cannot("stock trident identities changed")
    return resolve(names), resolve(names, SANS_DECLARATIONS)


def normal_draw(facts, parents, object_id, *, default_sprite=False):
    seen = set()
    while object_id >= 0:
        if object_id in seen or object_id >= len(parents):
            raise Cannot("invalid Draw inheritance")
        seen.add(object_id)
        actions = facts.events[object_id]
        if default_sprite and any(kind == DRAW_EVENT[0] for kind, _, _ in actions):
            raise Cannot("unexpected Draw handler for a default-sprite declaration")
        entries = [code for kind, subtype, code in actions if (kind, subtype) == DRAW_EVENT]
        if entries:
            return entries
        object_id = parents[object_id]
    return []


def resolve(names, declarations=DECLARATIONS):
    """Rows are (object ID, Draw entry ID, return IP in bytes, role).

    Entry -1 identifies a default sprite. IP 0 identifies a complete event.
    Explicit call sites use the same return IP in interpreted and generated code.
    """
    facts = names.facts
    if facts is None or names.parents is None:
        raise Cannot("missing UNDERTALE Draw data")
    rows = {}
    for declaration in declarations:
        name, role, event, calls = (declaration.object_name, declaration.role,
                                    declaration.event, declaration.calls)
        if names.objects.count(name) != 1:
            raise Cannot(f"expected one object named {name}")
        object_id = names.objects.index(name)
        entries = normal_draw(facts, names.parents, object_id, default_sprite=event is None)
        if entries != ([] if event is None else [event]):
            raise Cannot(f"unexpected normal Draw for {name}: {entries}")
        if event is None and calls:
            raise Cannot(f"default sprite {name} cannot declare call sites")
        if event is not None and (event in facts.ambiguous or event not in facts.entry_ids):
            raise Cannot(f"missing or ambiguous Draw entry {event}")
        if calls:
            if any(call in facts.scripts and call not in NATIVE_SCRIPT_CALLS for call in calls):
                raise Cannot(f"{name} must name its own draw calls directly")
            sites = [site for call in calls for site in call_sites(facts, entries, call)]
        else:
            sites = [(-1 if event is None else facts.entry_ids[event], 0)]
        for code, address in sites:
            if not (0 <= object_id <= 65535 and -1 <= code <= 32767 and 0 <= address <= 65535):
                raise Cannot(f"lower-screen draw identity is out of range for {name}")
            key = object_id, code, address
            if key in rows:
                raise Cannot(f"duplicate lower-screen draw for {name} at {address:#x}")
            rows[key] = role
    if not rows:
        raise Cannot("no Original battle touch draw rows")
    return tuple((*key, role) for key, role in sorted(rows.items()))


# Roles whose rows live in the Original field area's second table (z_touch_original.c's originalLateDraws, read where
# CTRPORT_TOUCH_ORIGINAL_LATE is defined), so the shipped table keeps its size and everything after it its place.
LATE_ROLES = frozenset({"OT_BOX", "OT_ENTRY", "OT_TRIDENT", "OT_MERCY_SHATTER", "OT_HELD_BEAM_DRAW"})


def emit(rows, sans=()):
    """The include: the stock rows; the late roles' rows where CTRPORT_TOUCH_ORIGINAL_LATE is defined; Sans's where
    CTR_TOUCH_ORIGINAL_SANS is defined (z_touch_original.c)."""
    def body(part):
        return "".join(f"    {{ {obj}, {code}, {address}, {role} }},\n" for obj, code, address, role in part)
    stock = [row for row in rows if row[3] not in LATE_ROLES]
    late = [row for row in rows if row[3] in LATE_ROLES]
    return ("/* Generated by tools/aot/touch_original.py. */\n#if defined(CTR_TOUCH_ORIGINAL_SANS)\n" + body(sans) +
            "#elif defined(CTRPORT_TOUCH_ORIGINAL_LATE)\n" + body(late) + "#else\n" + body(stock) +
            "#endif\n").encode("ascii")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path, help="UNDERTALE data.win")
    parser.add_argument("out", type=Path, help="generated C initializer include")
    parser.add_argument("--compare", type=Path, help="verify identical rows against another data.win")
    args = parser.parse_args()
    try:
        rows = verified_rows(Names(args.data))
        if args.compare is not None and rows != verified_rows(Names(args.compare)):
            raise Cannot("draw declarations resolve differently between the two data files")
    except (Cannot, OSError, ValueError) as exc:
        parser.exit(1, f"Original battle touch: {exc}\n")
    data = emit(*rows)
    if not args.out.exists() or args.out.read_bytes() != data:
        args.out.parent.mkdir(parents=True, exist_ok=True)
        stage = args.out.with_suffix(args.out.suffix + ".tmp")
        stage.write_bytes(data)
        stage.replace(args.out)
    print(f"Original battle touch: {len(rows[0])} lower-screen draw rows, {len(rows[1])} for Sans")


if __name__ == "__main__":
    main()
