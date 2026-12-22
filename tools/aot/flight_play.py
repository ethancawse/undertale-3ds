"""Resolve declared projectile births and compute deadlines for the play table."""
import bisect
import math
import struct
import hashlib
import re


def whole(value):
    return type(value) is int


def number(value):
    return type(value) in (int, float) and math.isfinite(value)


def f32(value):
    return struct.unpack("f", struct.pack("f", value))[0]


def snap(value):
    integer = round(value)
    return float(integer) if abs(value - integer) < 0.0001 else value


def friction_step(vx, vy, drag):
    # Instance_computeSpeedFromComponents and parity_motion_body.inc. Keeping
    # their float stages matters for launches close to a whole pixel at the lip.
    speed = snap(f32(math.sqrt(f32(f32(vx * vx) + f32(vy * vy)))))
    angle = math.trunc(math.degrees(math.atan2(vy, vx)) * 1e6) / 1e6
    direction = snap(f32((-angle) % 360)) % 360
    radians = f32(direction * f32(math.pi) / 180)
    speed = max(0, f32(speed - drag))
    return (snap(f32(speed * f32(math.cos(radians)))),
            snap(f32(-speed * f32(math.sin(radians)))))


def fall(motion):
    """The vertical speed after each motion update (friction, then gravity), binary32 as the runner keeps it."""
    vx, vy = f32(motion["vx"]), f32(motion["vy"])
    drag, gravity = f32(motion["friction"]), f32(motion["gravity"])
    while True:
        if drag:
            vx, vy = friction_step(vx, vy, drag)
        vy = f32(vy + gravity)
        yield vy


def hidden_time(y0, dy, k, a, b):
    """engine/src/play/hinge_transit.h CtrHinge_hiddenTime: the share of a Step that moved the origin from y0 by dy
    spent with the origin in [a, b] (the drawn image wholly hidden), dy a Step outside it and k dy inside."""
    if not a <= b or dy == 0 or not k >= 1:
        return 0.0
    v = abs(dy)
    if dy > 0:
        if y0 >= b:
            return 0.0
        enter = (a - y0) / v if y0 < a else 0.0
        inside = b - (a if y0 < a else y0)
    else:
        if y0 <= a:
            return 0.0
        enter = (y0 - b) / v if y0 > b else 0.0
        inside = (b if y0 > b else y0) - a
    if enter >= 1:
        return 0.0
    t = inside / (k * v)
    return t if t < 1 - enter else 1 - enter


def hidden_step(y0, dy, k, a, b):
    """CtrHinge_stepY for both directions: where the Step ends when its wholly hidden time runs k times as fast."""
    tau = hidden_time(y0, dy, k, a, b)
    return y0 + dy * (1 + (k - 1) * tau) if tau > 0 else y0 + dy


def arrival(motion, dy, approach=(1, 1), accel=(0, 1), hidden=None):
    """Updates to the first lip crossing. Instance position and speed are binary32. A re-entry approach n/d (G20's
    wrapping stream) adds (n - d)/d of the vertical speed to y after each motion update, as
    play_change.c's reentryMotion does until the lip. A free re-entry's accel n/d (G20's free tears)
    adds an extra fall speed after each motion update that leaves the tear above the lip: 0 on its first, then n/d room
    units more each update, never past the lip y. A hidden crossing (k, b0, b1, r) then runs the share of the Step's
    whole move (motion, approach and accel) during which the drawn circle of radius r about the origin is wholly inside
    the band [b0, b1) k times as fast (reentryMotion's reentryHidden)."""
    y = f32(motion["eye_y"] + dy)
    lip = motion["box_top"]
    n, d = approach
    gain, extra = f32(f32(accel[0]) / accel[1]), f32(0)
    speeds = fall(motion)
    for updates in range(65536):
        if y >= lip:
            return updates
        y0 = y
        vy = next(speeds)
        y = f32(y + vy)
        if n != d:
            y = f32(y + f32(f32(vy * (n - d)) / d))
        if gain and y < lip:
            y = min(f32(y + extra), lip)
        extra = f32(extra + gain)
        if hidden and y < lip:
            k, b0, b1, r = hidden
            y = f32(hidden_step(y0, y - y0, k, b0 + r, b1 - r))
    raise ValueError("fastest declared launch never reached the box top within 65535 updates")


def hidden_ahead(split, start, k, a, b):
    """How much farther a fall `split` (its reach after each update, from `start`) has come once its origin has passed
    [a, b] at k times its speed there (hidden_step on each update's move). 0 for an empty interval."""
    if not a < b:
        return 0.0
    i = bisect.bisect_right(split, a - start)  # the first update whose move ends past a
    prev = split[i - 1] if i else 0.0
    ahead = 0.0
    while i < len(split):
        y0 = start + prev + ahead
        if y0 >= b:
            break
        step = split[i] - prev
        ahead += step * (k - 1) * hidden_time(y0, step, k, a, b)
        prev = split[i]
        i += 1
    return ahead


LAUNCH_CELLS = 100


SCALE_CELLS = 4


def launch_extensions(motion, launches, dys, approach, accel=(0, 1), hidden=None):
    """Per room offset dy, the mean over the declared launches of the extra updates a tear needs to the lip in Split,
    rounded half up and never below 0 (G20's free tears: as many tears reach
    the box as in Original, and the turn's extension shrinks by what the faster fall saves). A launch is an eye height
    and a horizontal speed at the midpoint of one of LAUNCH_CELLS equal cells of the game's random launch range; its
    other fields are `motion`'s. Friction ties the fall to the horizontal speed, so the fastest launch alone
    undercounts. The fall per launch is the binary32 speed sequence, summed in doubles with the approach's n/d and the
    accel's added speed (0, a, 2a, ... after the updates): a mean over 100s of launches does not depend on the last bit
    of a lip crossing. A hidden crossing (k, bands, radii: per dy the band [b0, b1) in room units, and the drawn
    radius at the midpoint of each of the tear's random scale cells) moves the fall on by how far ahead it ends there;
    each scale cell is a launch of its own."""
    lo, hi = launches["vx"]
    n, d = approach
    gain = accel[0] / accel[1]
    far = min(dys)
    totals, count = [0] * len(dys), 0
    for eye in launches["eye_y"]:
        pc_target = motion["box_top"] - eye
        for k in range(LAUNCH_CELLS):
            pc = None
            split, reach, total = [], 0.0, 0.0
            for updates, vy in enumerate(fall(dict(motion, vx=lo + (hi - lo) * (k + 0.5) / LAUNCH_CELLS)), 1):
                total += vy
                reach += vy * n / d + gain * (updates - 1)
                split.append(reach)
                if pc is None and total >= pc_target:
                    pc = updates
                if pc is not None and reach >= pc_target - far:
                    break
                if updates == 65535:
                    raise ValueError("a declared launch never reached the box top within 65535 updates")
            for i, dy in enumerate(dys):
                if hidden is None:
                    totals[i] += bisect.bisect_left(split, pc_target - dy) + 1 - pc
                    continue
                faster, (b0, b1), radii = hidden[0], hidden[1][i], hidden[2]
                for r in radii:
                    ahead = hidden_ahead(split, eye + dy, faster, b0 + r, b1 - r)
                    totals[i] += bisect.bisect_left(split, pc_target - dy - ahead) + 1 - pc
            count += len(hidden[2]) if hidden else 1
    return [max(0, (2 * t + count) // (2 * count)) for t in totals]


def drawn_radius(dw, obj):
    """The object's own sprite's drawn extent about its origin at scale 1 (hinge_transit.inc hingeTransitExtent,
    play/hinge_transit.h CtrHinge_extentY): the circle through the farthest corner of every frame's texture item target
    rectangle. `dw` is the build's gmlaot.DataWin; a plain sprite's frames only."""
    def items(chunk):
        start, _ = dw.chunks[chunk]
        return [dw.u32(start + 4 + 4 * i) for i in range(dw.u32(start))]
    objects = items("OBJT")
    sprite = dw.i32(objects[obj] + 4) if 0 <= obj < len(objects) else -1
    sprites = items("SPRT")
    if not 0 <= sprite < len(sprites) or not sprites[sprite]:
        raise ValueError("a hidden crossing needs its object's own sprite")
    at = sprites[sprite]
    ox, oy = dw.i32(at + 48), dw.i32(at + 52)
    frames = dw.u32(at + 56)
    if frames in (0, 0xFFFFFFFF) or frames > 4096:
        raise ValueError("a hidden crossing reads a plain sprite's frames")
    r2 = 0.0
    for f in range(frames):
        item = dw.u32(at + 60 + 4 * f)
        tx, ty, tw, th = struct.unpack_from("<4H", dw.data, item + 8)
        if not tw or not th:
            raise ValueError("a hidden crossing's sprite has an empty frame")
        for cx in (tx - ox, tx + tw - ox):
            for cy in (ty - oy, ty + th - oy):
                r2 = max(r2, float(cx * cx + cy * cy))
    return math.sqrt(r2)


def reentry_band(scene, obj, objects, parents):
    """The arena's lift L in panel rows for a re-entry tear's hidden crossing: the scene draws the arena as a lifted
    layer ({"space": "layer", "lift": L}, a whole row) and the tear in one of its classes with the stream Top copy
    (the arena's continuous column through the hinge: the room view's rows [L - H, L) fall in the gap between the
    panels, Mad Dummy's madDummyGap), with no resolver row of the scene taking it elsewhere."""
    c = scene.get("compose", {}) if isinstance(scene, dict) else {}
    arena = c.get("arena")
    if (not isinstance(arena, dict) or arena.get("space") != "layer" or not whole(arena.get("lift"))
            or not 0 <= arena["lift"] <= PANEL_ROWS):
        raise ValueError("a hidden crossing needs the scene's arena as a layer lifted by whole rows")
    for row in c.get("resolvers", []):
        if any(isinstance(n, str) and family_has(n, obj, objects, parents) for n in row.get("objects", ())):
            raise ValueError("resolver %s draws %s: a hidden crossing follows the arena's column only"
                             % (row.get("id"), objects[obj]))
    if not any(isinstance(row, dict) and row.get("class") == "hazard" and row.get("top_copy") == "stream"
               and any(isinstance(n, str) and family_has(n, obj, objects, parents) for n in row.get("objects", ()))
               for row in c.get("classes", [])):
        raise ValueError("a hidden crossing's tear is a hazard of the scene with the stream Top copy")
    return arena["lift"]


def close_extra(distance, speed, acceleration, lift):
    def age(target):
        for n in range(65536):
            if n * speed + acceleration * n * (n + 1) / 2 > target:
                return n
        raise ValueError("declared close flight exceeds 65535 updates")
    return age(distance + lift) - age(distance)


def fit_lift(scene):
    """The rest lift's `less` of a scene whose arena lift is a box-centre rows probe (compose_phases.py _rows): the
    middle of the two border probes' rows against the room's view, less `less`, as the composer works it."""
    try:
        name = scene["compose"]["arena"]["lift"]["probe"]
        rows, = [q["rows"] for q in scene["compose"]["probes"] if isinstance(q, dict) and q.get("name") == name]
    except (KeyError, TypeError, ValueError):
        raise ValueError("fit needs the scene's arena lift as a rows probe")
    if (not isinstance(rows, dict) or rows.get("against") != "room_view" or len(rows.get("centre", ())) != 2
            or "follow" in rows or "zero_while" in rows or not number(rows.get("less"))):
        raise ValueError("fit needs the arena lift as a plain box-centre rows probe")
    return rows["less"]


def resolve_fit(p, object_id, keys):
    """A fixed-shift flight (room_floweybattle): every declared birth lands `dy` room units lower,
    at every hinge, so that the whole pattern is on the bottom panel above the centred box. The fit rule, in room
    units (two to a panel row), with L the arena's lift at rest in whole rows (the scene's box-centre probe applied
    to the fit's border rows, so the shift and the picture have one rule):
        dy = max(0, 2 L - top): the least shift that puts the pattern's top row on the bottom panel's first row;
        the pattern fits when bottom + dy <= box_top: its lowest row stays above the box's top border.
    top and bottom are the pattern's highest and lowest drawn rows on PC, box_top and box_bottom the box's border
    rows at rest: game facts, checked against the host's dumps as the other flights' launch numbers are.
    No hinge travel: no timer, no deadlines, and the room's top for Outside Room stays 0."""
    flight = p["flight"]
    keys(flight, "dx fit births")
    fit = flight["fit"]
    keys(fit, "top bottom box_top box_bottom")
    if not all(whole(fit[k]) for k in fit) or not fit["top"] < fit["bottom"] < fit["box_top"] < fit["box_bottom"]:
        raise ValueError("invalid fit rows")
    if not whole(flight["dx"]) or flight["dx"] != 0:
        raise ValueError("a fixed-shift flight moves births down only (dx 0)")
    centre = (fit["box_top"] + fit["box_bottom"]) / 4 - fit_lift(p["_scene"])
    if centre % 1 == 0.5:
        raise ValueError("the box's centre is a half row")
    lift = math.floor(centre + 0.5)
    dy = max(0, 2 * lift - fit["top"])
    if fit["bottom"] + dy > fit["box_top"]:
        raise ValueError("the pattern does not fit above the box: bottom %d + shift %d > box top %d"
                         % (fit["bottom"], dy, fit["box_top"]))
    if not isinstance(flight["births"], list) or not flight["births"]:
        raise ValueError("expected at least one birth rule")
    births, seen = [], set()
    for row in flight["births"]:
        keys(row, "creator object position")
        pair = (object_id(row["creator"]), object_id(row["object"]))
        if pair in seen or row["position"] not in ("translate", "inherit"):
            raise ValueError("duplicate birth trigger or invalid position")
        seen.add(pair)
        births.append((*pair, row["position"] == "inherit", 0))
    return dict(flight, timer_global=None, base_rows=0, room_per_row=0, deadlines=[], births=births, placement=[],
                dy=dy, lift=lift)


def resolve_gate(p, object_id, keys):
    """An attack gate's flight (So Sorry: his tail and paper attacks start only once he is
    wholly on the bottom panel): its one rule is a branch of the owner's own event, the one whose taken side starts
    the attack, which the runtime does not take while the platform says the Split has not brought the enemy down
    (play_gate.c arms main's close fields for each Step; flight_play.h, CtrFlightGate), for at most `most` Steps a
    wait. No births, no shift, no timer, no placement. `latch` names the compose scene's latch probe that says a turn
    brings him down: the platform reads that probe's value, so it must be a latch of the play's own scene."""
    flight = p["flight"]
    keys(flight, "gate")
    gate = flight["gate"]
    keys(gate, "owner entry offset sha256 latch most phase")
    object_id(gate["owner"])
    # The attack's entry phase: the one instance variable of the attack's actor that
    # his idle Draw advances through the hold and that times the attack (So Sorry: his body's siner, the arm's
    # swing that throws the papers). Read back after the first held Step, put back after the Step the branch is taken.
    phase = gate["phase"]
    if not isinstance(phase, dict):
        raise ValueError("invalid attack gate phase (an object and one of its variables)")
    keys(phase, "object var")
    object_id(phase["object"])
    if not isinstance(phase["var"], str) or not phase["var"].isascii() or not phase["var"].isidentifier():
        raise ValueError("invalid attack gate phase variable")
    if (not whole(gate["offset"]) or gate["offset"] < 0 or gate["offset"] % 4
            or not isinstance(gate["entry"], str) or not gate["entry"].startswith("gml_Object_%s_" % gate["owner"])
            or not isinstance(gate["sha256"], str) or len(gate["sha256"]) != 64
            or not whole(gate["most"]) or not 0 < gate["most"] <= 255):
        raise ValueError("invalid attack gate (an event of its owner, a word offset, its digest, 1-255 Steps)")
    latch = gate["latch"]
    probes = p["_scene"].get("compose", {}).get("probes", [])
    named = [q for q in probes if isinstance(q, dict) and q.get("name") == latch]
    if (not isinstance(latch, str) or not latch.isascii() or not latch.isidentifier() or len(latch) > 23
            or len(named) != 1 or "latch" not in named[0]):
        raise ValueError("the attack gate's latch must be one latch probe of the play's compose scene")
    return dict(timer_global=None, dx=0, base_rows=0, room_per_row=0, deadlines=[], births=[], placement=[],
                gate=dict(gate))


BOTH_PLANE = {"panel": "both", "dy": 0, "rows": [0, None]}
PANEL_ROWS = 240
DIRECTIONS = {"down": 1, "up": 2}  # CTR_HINGE_DOWN, CTR_HINGE_UP (engine/src/play/hinge_transit.h)


def transit_view(p, data_path):
    """The room's one fixed view (y, height) in room units, as the composer reads it (compose_code.view_of), and the
    room's width, for a hinge-transit play: the band is that view's panel rows, so a room without a view, or with a view
    that follows an object, refuses."""
    import build_scenes
    import compose_code
    names = build_scenes.Names(data_path)
    facts = names.facts
    if facts is None or p["room"] not in names.rooms:
        raise ValueError("the data's rooms are not in a form the compose reader follows")
    room = names.rooms.index(p["room"])
    on = facts.views[room] is not None and facts.views[room][0] and facts.views[room][1]
    try:
        y, h = compose_code.view_of(facts, room, p["room"])
    except compose_code.Cannot as e:
        raise ValueError(str(e))
    if not on or not whole(h) or h <= 0:
        raise ValueError("a hinge transit needs the room's own view on, at a whole height")
    return y, h, facts.views[room][2]


def family_has(name, obj, objects, parents):
    """Whether a compose object name (itself, or a prefix with a trailing "*") takes object `obj`: the object or one
    of its ancestors is named (compose_pack.Lookup.family)."""
    stem = name.rstrip("*")
    i, seen = obj, set()
    while 0 <= i < len(objects) and i not in seen:
        seen.add(i)
        if objects[i].startswith(stem) if name.endswith("*") else objects[i] == stem:
            return True
        i = parents[i] if parents is not None and i < len(parents) else -1
    return False


# Resolver keys that change nothing about which draws a row takes or where they go beyond its kind and place. A row
# that takes the projectile with any other key (an event other than "any", sprite, call, when, phase, created_by,
# bounds, pieces, top_copy, linger, ...) narrows or changes the match in ways the transit proof does not follow
# (compose_pack.py resolver build, compose.c resolver walk), so the builder refuses it rather than emulate it.
PASSIVE_KEYS = {"id", "objects", "event", "kind", "place", "class", "case", "ruling"}


def transit_plane(scene, obj, objects, parents):
    """Refuse unless the scene's effective resolver chain draws every image of `obj` as one image across the hinge at
    PC's place (the scene's both-panel plane at dy 0: the top panel its rows 0-239, the bottom from 240 + H) under every
    setting: the runtime asks no setting and follows no probe, so it moves a projectile on any composed Step
    (Omega's room is that one image with the stylus on or off). Walked in order: a row that does not
    take the object (its family, ancestors included) is passed over; the first row that takes it decides and must be
    unconditional (no `when`), fixed on the both-panel plane, with event any and only passive keys. A scene with no such
    row of its own refuses: the every-room resolvers the pack adds after the scene's rows (compose_pack.py) would
    decide, unproven."""
    c = scene.get("compose", {})
    planes = c.get("planes", {})
    if not isinstance(planes, dict) or planes.get(c.get("default")) != BOTH_PLANE:
        raise ValueError("the scene's default plane is not one image across the hinge (both panels, dy 0)")
    for row in c.get("resolvers", []):
        names = row.get("objects", []) if isinstance(row, dict) else []
        if not any(isinstance(n, str) and family_has(n, obj, objects, parents) for n in names):
            continue
        rid = row.get("id")
        if "when" in row:
            raise ValueError("resolver %s takes %s under a condition (when %s): the runtime follows no probe, so on a "
                             "composed Step where that row places it elsewhere it would still move faster"
                             % (rid, objects[obj], row["when"]))
        if (set(row) - PASSIVE_KEYS or row.get("event") != "any" or row.get("kind") != "fixed"
                or planes.get(row.get("place")) != BOTH_PLANE):
            raise ValueError("resolver %s places %s other than as one image across the hinge at PC's place, or narrows "
                             "its match (keys %s)" % (rid, objects[obj], sorted(set(row) - PASSIVE_KEYS)))
        return
    raise ValueError("the scene has no row of its own that places %s as one image across the hinge" % objects[obj])


def transit_draw(obj, objects, parents, code_names):
    """Refuse unless the projectile is drawn by the default draw: neither it nor an ancestor has a Draw event (any
    subtype), so every image is its sprite's frame quad (the texture item's target rectangle about the origin, scaled
    and rotated: ctr_renderer.c ctrDrawSprite), the extent the runtime bounds (hinge_transit.inc)."""
    if code_names is None:
        raise ValueError("a hinge transit needs the data's code names to prove the default draw")
    i, seen = obj, set()
    while 0 <= i < len(objects) and i not in seen:
        seen.add(i)
        prefix = "gml_Object_%s_Draw_" % objects[i]
        if any(n.startswith(prefix) for n in code_names):
            raise ValueError("%s draws itself (%s has a Draw event): the transit bounds only the default draw"
                             % (objects[obj], objects[i]))
        i = parents[i] if parents is not None and i < len(parents) else -1


def stretch_row(scene, obj, objects, parents, rid):
    """A stretch transit's row (play/shot_stretch.inc): the scene's own two_endpoint row `rid`, which takes `obj`, whose
    endpoints are instance y probes and whose `before` is its from plane's place (so the map before his y is that
    plane's translation, as play/shot_stretch.h reads it). Returns its index among the scene's two_endpoint rows plus
    one: the composer's own numbering (compose.c: each two_endpoint row's `two` in row order), Compose_twoRest's key.
    That the shot is on that row on every Step the play's state holds is the play's declared state's (G80: turns == 1,
    at rest throughout: tools/compose/test_g80_shot_rest.py), not this check's."""
    c = scene.get("compose", {})
    probes = {q.get("name"): q for q in c.get("probes", []) if isinstance(q, dict)}
    twos = 0
    for row in c.get("resolvers", []):
        if not isinstance(row, dict) or row.get("kind") != "two_endpoint":
            continue
        twos += 1
        if row.get("id") != rid:
            continue
        if not any(isinstance(n, str) and family_has(n, obj, objects, parents) for n in row.get("objects", [])):
            raise ValueError("stretch row %s does not take %s" % (rid, objects[obj]))
        for end in ("from", "to"):
            q = probes.get(row[end].get("probe"))
            if not q or q.get("anchor") != "y" or "object" not in q:
                raise ValueError("stretch row %s: its %s end is not an instance's y" % (rid, end))
        if row.get("before", {}).get("place") != row["from"].get("as"):
            raise ValueError("stretch row %s: before his y the shot is not on its from plane" % rid)
        return twos
    raise ValueError("the scene has no two_endpoint row %s" % rid)


def reaction_edge(row, compose, sprites, view, keys):
    """A reaction pair's row edge (resolve_transit): (its sprite's index, its pitch, the room's width)."""
    edge = row["edge"]
    keys(edge, "sprite pitch")
    name, pitch = edge["sprite"], edge["pitch"]
    if not whole(pitch) or not 0 < pitch <= 1000:
        raise ValueError("a row edge's pitch is a whole number of room units, 1 to 1000")
    if sprites is None or not isinstance(name, str) or name not in sprites:
        raise ValueError("unknown sprite %r" % name)
    sprite = sprites.index(name)
    if sprite >= 0xFFFF:
        raise ValueError("a row edge needs a sprite index below 65535")
    if not any(isinstance(r, dict) and row["object"] in r.get("objects", ()) and r.get("sprite") == name
               and any(isinstance(q, dict) and q.get("width") == "panel" for q in r.get("pieces", ()))
               for r in compose.get("resolvers", [])):
        raise ValueError("a row edge's sprite is a panel-wide row of its object in the scene")
    if not view or len(view) < 3 or not whole(view[2]) or not 0 < view[2] < 0x10000:
        raise ValueError("a row edge needs the room's width (transit_view)")
    return sprite, pitch, view[2]


def resolve_transit(p, object_id, keys, objects, parents, code_names, sprites=None):
    """A hinge-transit flight: the declared births are tracked unmoved (no dx,
    no dy, Outside Room's top 0), and while one is wholly inside the hidden band its vertical motion runs k times as
    fast, in the declared directions only, on a Step when the declared state holds. k is a fraction (k[0]/k[1],
    1 < k <= 4, or [1, 1] on a stretch); the band is the room view's panel rows [240, 240 + H) on the scene's both-panel plane (transit_plane),
    the view's height from the data. "while" is the state: an instance variable of the first live instance of an
    object equal to a whole number (Omega: the master object's dcon == 0, the fight before Flowey's defeat),
    read each Step the rule would move a projectile; otherwise the Step moves nothing.

    A stream (Mettaton's yellow shots; play/shot_life.inc) is "stream" (the object
    whose live instance says the Top is the stream above the landed box: the attack's generator) and "extend":
    "top_edge" (a shot is kept past PC's end until its top leaves the Top's row 0, crossing the hinge between the landed
    box and the Top k times as fast while wholly hidden), directions ["up"]. Alone it is the rule: no band of the
    view, no stretch, no state, its gate object the stream's. On a stretch transit (the stretch on the centred
    first turn under its state, the stream on the landed turns) it rides with the stretch's own state.

    A stream rule's "reactions" (they keep a reaction from teleporting; play/shot_life.inc CtrPlay_reactionBirth) are
    (creator, object) pairs: an instance of `object` that the scene's entrant `creator` makes while its Top copy is
    moved draws its Top copy at that copy's place. Each creator is one of the scene's entrants (compose "entrants"),
    each object no entrant, no tracked shot and not its own creator. A pair's "edge" (the impact row is copied
    outward from PC's outermost tile) names the sprite of the panel-wide row the object's Draw lays
    out from its x "pitch" room units apart to the room's two ends (compose.c reactEdgeSide): the scene has a row of
    the object and that sprite whose piece is "width": "panel", the object is in no other pair, and the room's width
    is the data's (transit_view)."""
    flight = p["flight"]
    keys(flight, "transit births")
    t = flight["transit"]
    stream = isinstance(t, dict) and "stream" in t
    if stream and "stretch" not in t:
        keys(t, "k directions stream extend", ("reactions",))
    elif stream:
        keys(t, "k directions while stretch stream extend", ("native_pose", "reactions"))
    else:
        keys(t, "k directions while", ("stretch", "native_pose", "extend"))
    if stream and (t["directions"] != ["up"] or t["extend"] != "top_edge"):
        raise ValueError('a stream transit is directions ["up"] and extend "top_edge"')
    # A stretch transit with no stream may extend its shots past PC's end too (G57: a
    # missed shot's tail on the band above its `from`, play/shot_life.inc shotTailMap)
    if not stream and "extend" in t and ("stretch" not in t or t["directions"] != ["up"] or t["extend"] != "top_edge"):
        raise ValueError('an extended stretch transit is directions ["up"] and extend "top_edge"')
    if "native_pose" in t and ("stretch" not in t or type(t["native_pose"]) is not bool):
        raise ValueError("native_pose must be a boolean on a stretch transit")
    # k [1, 1] is a stretch transit's alone (Mettaton's yellow shots: PC speed through the
    # hinge too, no hidden speed-up): the shot keeps PC's drawn speed on every row of its two_endpoint stretch
    k = t["k"]
    if (not isinstance(k, list) or len(k) != 2 or not all(whole(v) and v > 0 for v in k) or k[1] > 1000
            or not (k[1] < k[0] <= 4 * k[1] or ("stretch" in t and k == [1, 1]))):
        raise ValueError("a hinge transit's k is two whole numbers [n, d], 1 < n/d <= 4 ([1, 1] on a stretch alone)")
    dirs = t["directions"]
    if not isinstance(dirs, list) or not dirs or len(set(map(str, dirs))) != len(dirs) or not set(dirs) <= set(DIRECTIONS):
        raise ValueError("a hinge transit's directions are down and/or up, each once")
    if stream and "stretch" not in t:
        gate = {"var": "", "equals": 0}
        gate_object = object_id(t["stream"])
    else:
        gate = t["while"]
        keys(gate, "object var equals")
        if (not isinstance(gate["var"], str) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]{0,63}", gate["var"])
                or not whole(gate["equals"]) or not -2 ** 31 <= gate["equals"] < 2 ** 31):
            raise ValueError("a hinge transit's while is an object, an instance variable's name and a whole number")
        gate_object = object_id(gate["object"])
    lo, hi = p["hinge"]["min"], p["hinge"]["max"]
    if not whole(lo) or not whole(hi) or not 0 <= lo <= hi <= 160:
        raise ValueError("hinge range must fit calibrated rows 0..160")
    if not isinstance(flight["births"], list) or not flight["births"]:
        raise ValueError("expected at least one birth rule")
    births, seen = [], set()
    for row in flight["births"]:
        keys(row, "creator object")
        pair = (object_id(row["creator"]), object_id(row["object"]))
        if pair in seen or pair[0] == pair[1]:
            raise ValueError("duplicate birth trigger, or a creator that is its own projectile")
        seen.add(pair)
        births.append((*pair, False, 0))
    projectiles = {b[1] for b in births}
    if len(projectiles) != 1:
        raise ValueError("a hinge transit tracks one projectile object")
    obj, = projectiles
    stretch = 0
    if "stretch" in t:
        # A stretch transit: the shot on its two_endpoint row at PC's drawn speed, k while
        # wholly hidden; no band of the view, so no both-panel plane and no view height
        stretch = stretch_row(p["_scene"], obj, objects, parents, t["stretch"])
    elif not stream:
        transit_plane(p["_scene"], obj, objects, parents)
    transit_draw(obj, objects, parents, code_names)
    view = p.get("_view")
    if not view and not stretch and not stream:
        raise ValueError("a hinge transit needs the room's view (transit_view)")
    bits = sum(DIRECTIONS[d] for d in dirs)
    banded = not stretch and not stream
    rule = (obj, k[0], k[1], PANEL_ROWS if banded else 0, view[1] if banded else 0, bits, gate_object, gate["equals"])
    reactions = []
    if "reactions" in t:
        rows = t["reactions"]
        compose = p["_scene"].get("compose", {})
        entrants = {o for e in compose.get("entrants", []) if isinstance(e, dict) for o in e.get("objects", [])}
        if not isinstance(rows, list) or not rows:
            raise ValueError("a stream transit's reactions are a non-empty list")
        for row in rows:
            keys(row, "creator object", ("edge",))
            pair = (object_id(row["creator"]), object_id(row["object"]))
            if row["creator"] not in entrants or row["object"] in entrants:
                raise ValueError("a reaction's creator is one of the scene's entrants and its object is not")
            if pair[1] >= 0xFFFF:
                raise ValueError("a reaction object needs an index below 65535")
            if pair[1] in (pair[0], obj) or any(r[:2] == pair for r in reactions):
                raise ValueError("duplicate reaction, or a reaction that is its creator or the tracked shot")
            reactions.append(pair + (reaction_edge(row, compose, sprites, view, keys) if "edge" in row else (-1, 0, 0)))
        edged = [r[1] for r in reactions if r[2] >= 0]
        if any(sum(r[1] == o for r in reactions) != 1 for o in edged):
            raise ValueError("a reaction object with a row edge is in one pair")
        if len({r[1] for r in reactions}) > 4:
            raise ValueError("at most 4 reaction objects (compose.h COMPOSE_MAX_REACTS)")
    return dict(dx=0, dy=0, timer_global=None, base_rows=0, room_per_row=0, deadlines=[], placement=[],
                births=births, transit=rule, transit_var=gate["var"],
                **({"stretch": stretch, "native_pose": t.get("native_pose", False)} if stretch else {}),
                **({"extend": 1} if "extend" in t and not stream else {}),
                **({"stream": object_id(t["stream"]), "reactions": reactions} if stream else {}))


def resolve(p, objects, parents=None, code_names=None, sprites=None, radius=None):
    flight = p["flight"]
    def keys(node, required, optional=()):
        fields = set(required.split())
        if not isinstance(node, dict) or not fields <= node.keys() <= fields.union(optional):
            raise ValueError("expected fields " + required)

    def object_id(name):
        if not isinstance(name, str) or name not in objects:
            raise ValueError("unknown object %r" % name)
        return objects.index(name)

    if "transit" in flight:
        return resolve_transit(p, object_id, keys, objects, parents, code_names, sprites)
    if "dy" in flight:
        keys(flight, "dy births")
        dy, births = flight["dy"], flight["births"]
        if not whole(dy) or not -32768 <= dy < 0 or not isinstance(births, list) or len(births) != 1:
            raise ValueError("a fixed start needs one birth and a negative whole room offset")
        row, = births
        keys(row, "creator object companion")
        creator, obj, companion = (object_id(row[k]) for k in ("creator", "object", "companion"))
        if len({creator, obj, companion}) != 3 or companion >= 65535:
            raise ValueError("the fixed start needs separate creator, child and companion objects")
        return dict(dx=0, dy=dy, timer_global=None, base_rows=0, room_per_row=0, deadlines=[], placement=[],
                    births=[(creator, obj, False, companion + 1)])
    if "fit" in flight:
        return resolve_fit(p, object_id, keys)
    if "gate" in flight:
        return resolve_gate(p, object_id, keys)
    fields = "timer_global dx base_rows room_per_row deadlines births"
    keys(flight, fields + "".join(" " + key for key in ("placement", "close", "actor_floor", "reentry") if key in flight))
    placement = flight.get("placement", [])
    if not isinstance(placement, list):
        raise ValueError("expected placement object list")
    placement = [object_id(name) for name in placement]
    if len(placement) != len(set(placement)):
        raise ValueError("duplicate placement object")
    if not isinstance(flight["timer_global"], str) or not flight["timer_global"].isidentifier():
        raise ValueError("invalid timer_global")
    if not all(number(flight[k]) for k in ("dx", "base_rows", "room_per_row")):
        raise ValueError("invalid flight geometry")
    if flight["base_rows"] < 0 or flight["room_per_row"] <= 0:
        raise ValueError("invalid flight distance or scale")
    if "actor_floor" in flight:
        floor = flight["actor_floor"]
        keys(floor, "owner entry sha256 offsets")
        if (object_id(floor["owner"]) not in placement or floor["entry"] != "gml_Object_%s_Draw_0" % floor["owner"]
                or not whole(flight["room_per_row"]) or not whole(flight["base_rows"])
                or not isinstance(floor["offsets"], list) or not floor["offsets"]
                or any(not whole(k) or k < 0 or k % 4 for k in floor["offsets"])
                or len(set(floor["offsets"])) != len(floor["offsets"])):
            raise ValueError("invalid translated actor floor")
    lo, hi = p["hinge"]["min"], p["hinge"]["max"]
    if not whole(lo) or not whole(hi) or not 0 <= lo <= hi <= 160:
        raise ValueError("hinge range must fit calibrated rows 0..160")
    if "close" in flight:
        close = flight["close"]
        keys(close, "owner generator entry offset sha256 selector attack distance initial_speed acceleration"
             + (" patterns" if "patterns" in close else ""))
        object_id(close["owner"])
        object_id(close["generator"])
        if (not whole(close["offset"]) or close["offset"] < 0 or close["offset"] % 4
                or not all(isinstance(close[k], str) and close[k].isascii() and close[k].isidentifier()
                           for k in ("selector", "entry"))
                or not all(number(close[k]) for k in ("attack", "distance", "initial_speed", "acceleration"))
                or close["distance"] < 0 or close["initial_speed"] <= 0 or close["acceleration"] < 0):
            raise ValueError("invalid close predicate or fastest launch")
        if not isinstance(close.get("patterns", []), list):
            raise ValueError("invalid close pattern list")
        seen = set()
        for pattern in close.get("patterns", []):
            keys(pattern, "attack countdowns " + ("distance" if "distance" in pattern else "changes"))
            attack, timers = pattern["attack"], pattern["countdowns"]
            if (not number(attack) or attack == close["attack"] or not isinstance(timers, list)
                    or not timers):
                raise ValueError("invalid close pattern")
            for timer in timers:
                if not whole(timer) or timer <= 0 or (attack, timer) in seen:
                    raise ValueError("duplicate or invalid close countdown")
                seen.add((attack, timer))
            if "distance" in pattern:
                if not number(pattern["distance"]) or pattern["distance"] < 0:
                    raise ValueError("invalid close distance")
                continue
            changes = pattern["changes"]
            if not isinstance(changes, list) or not changes:
                raise ValueError("empty close hinge table")
            previous = lo - 1
            for change in changes:
                if (not isinstance(change, list) or len(change) != 2 or not all(whole(v) for v in change)
                        or not previous < change[0] <= hi or not 0 <= change[1] <= 65535):
                    raise ValueError("invalid close hinge step")
                previous = change[0]
            if changes[0][0] != lo:
                raise ValueError("missing first close hinge")
    if not isinstance(flight["deadlines"], list) or not isinstance(flight["births"], list) or not flight["births"]:
        raise ValueError("expected a deadline list and at least one birth rule")
    deadlines, births, seen = [], [], set()
    for row in flight["births"]:
        keys(row, "creator object position")
        pair = (object_id(row["creator"]), object_id(row["object"]))
        if pair in seen or row["position"] not in ("translate", "inherit"):
            raise ValueError("duplicate birth trigger or invalid position")
        seen.add(pair)
        births.append((*pair, row["position"] == "inherit", 0))
    fall_by_generator = {}
    if "reentry" in flight:
        # G20's wrapping stream: a projectile the plan itself translates rejoins its twin at the lip.
        # "approach" [n, d] (optional, default [1, 1]): until then it falls n/d times as far each Step.
        # "twin": false with "accel" [n, d] (G20's free tears): no twin; it
        # leaves at its own speed, gains n/d room units of extra fall speed each Step until the lip, stops there on the
        # crossing Step, then keeps its own motion. Rows share one lip. Emitted apart from the plan (playchange.py,
        # CtrPlay_reentries).
        # "hidden" [n, d] (k = 1.3 for every projectile crossing the hinge, vertical only; it still applies on top
        # of the stream's faster fall): before the lip, the share
        # of a Step's whole move during which the tear's drawn image is wholly inside the hinge's band runs n/d times as
        # fast, 1 < n/d <= 4. Its band is the scene's lifted arena column (reentry_band), its extent the sprite's drawn
        # circle (drawn_radius, from the data: `radius`) times the image scale; "scale" [lo, hi] (default [1, 1]) is the
        # tear's random scale at birth (the game's, both axes), which the deadlines average over and a fastest-only
        # deadline takes at hi (the least hidden share). The twin is untouched: it integrates the tear's own vertical
        # speed.
        rows = flight["reentry"]
        if not isinstance(rows, list) or not rows:
            raise ValueError("expected a re-entry row list")
        if p.get("group") == 45:
            raise ValueError("re-entry runs only in a flight without the Mad Dummy hooks")
        if "transit" in flight:
            raise ValueError("re-entry's twin integrates PC's vertical motion; a hinge transit changes it")
        resolved = []
        for reentry in rows:
            keys(reentry, "object lip", ("approach", "twin", "accel", "hidden", "scale"))
            twin = reentry.get("twin", True)
            if type(twin) is not bool:
                raise ValueError("a re-entry's twin is true or false")
            approach = reentry.get("approach", [1, 1])
            if (not isinstance(approach, list) or len(approach) != 2 or not all(whole(v) and v > 0 for v in approach)
                    or approach[1] > 1000 or not approach[1] <= approach[0] <= 4 * approach[1]):
                raise ValueError("a re-entry's approach is two whole numbers [n, d], 1 <= n/d <= 4")
            accel = reentry.get("accel", [0, 1])
            if twin and "accel" in reentry:
                raise ValueError("a re-entry with a twin takes an approach, not an accel")
            if not twin and ("approach" in reentry or not isinstance(accel, list) or len(accel) != 2
                             or not all(whole(v) and v > 0 for v in accel) or accel[1] > 1000
                             or accel[0] > 2 * accel[1]):
                raise ValueError("a re-entry without a twin takes an accel of two whole numbers [n, d], 0 < n/d <= 2")
            hidden = reentry.get("hidden", [1, 1])
            if "hidden" in reentry and (not isinstance(hidden, list) or len(hidden) != 2
                                        or not all(whole(v) and v > 0 for v in hidden) or hidden[1] > 1000
                                        or not hidden[1] < hidden[0] <= 4 * hidden[1]):
                raise ValueError("a re-entry's hidden k is two whole numbers [n, d], 1 < n/d <= 4")
            scale = reentry.get("scale", [1, 1])
            if "scale" in reentry and ("hidden" not in reentry or not isinstance(scale, list) or len(scale) != 2
                                       or not all(number(v) for v in scale) or not 0 < scale[0] <= scale[1] <= 16):
                raise ValueError("a re-entry's scale is the random image scale [lo, hi] of a hidden crossing")
            obj = object_id(reentry["object"])
            band = model = None
            if "hidden" in reentry:
                view = p.get("_view")
                if not view or view[1] != PANEL_ROWS * flight["room_per_row"]:
                    raise ValueError("a hidden crossing needs the room's view (transit_view), 240 panel rows high")
                band = reentry_band(p.get("_scene"), obj, objects, parents)
                transit_draw(obj, objects, parents, code_names)
                if radius is None:
                    raise ValueError("a hidden crossing needs the data's sprite extents")
                r = radius(obj)
                cells = ([scale[0]] if scale[0] == scale[1] else
                         [scale[0] + (scale[1] - scale[0]) * (c + 0.5) / SCALE_CELLS for c in range(SCALE_CELLS)])
                model = (hidden[0] / hidden[1], view[0], band, tuple(r * s for s in cells), r * scale[1])
            reentry = dict(object=obj, lip=object_id(reentry["lip"]), approach=tuple(approach),
                           accel=tuple(accel), twin=twin, **({"hidden": tuple(hidden), "band": band} if band is not None
                                                             else {}))
            makers = [creator for creator, obj, inherit, _ in births if obj == reentry["object"] and not inherit]
            if not makers:
                raise ValueError("re-entry object is not a translated birth")
            if reentry["lip"] == reentry["object"]:
                raise ValueError("re-entry lip is the projectile itself")
            if any(r["object"] == reentry["object"] or r["lip"] != reentry["lip"] for r in resolved):
                raise ValueError("re-entry rows name each object once and share one lip")
            law = (reentry["approach"], reentry["accel"], model)
            if any(fall_by_generator.get(maker, law) != law for maker in makers):
                raise ValueError("one generator's tears take one fall")
            fall_by_generator.update(dict.fromkeys(makers, law))
            resolved.append(reentry)
        flight = dict(flight, reentry=resolved)
    for row in flight["deadlines"]:
        keys(row, "creator generator pc_frames fastest", ("launches",))
        pair = (object_id(row["creator"]), object_id(row["generator"]))
        if pair in seen:
            raise ValueError("duplicate generator trigger")
        seen.add(pair)
        pc = row["pc_frames"]
        if not whole(pc) or not 0 < pc <= 65535:
            raise ValueError("invalid PC deadline")
        m = row["fastest"]
        keys(m, "eye_y box_top vx vy gravity friction")
        if (not all(number(v) for v in m.values()) or m["gravity"] < 0 or m["friction"] < 0
                or m["box_top"] <= m["eye_y"]):
            raise ValueError("invalid fastest launch")
        # The extension is the fastest launch's extra updates to the lip in Split: its longer fall through the hinge,
        # shortened by a re-entry approach or accel on the generator's tears (the turn ends when the
        # last tears have played out as before). A fall that saves the whole gap adds no delay; the turn never ends
        # before PC's. With declared "launches" (random launches: eyes and the game's horizontal speed range, which
        # includes the fastest) it is their mean instead (launch_extensions).
        approach, accel, model = fall_by_generator.get(pair[1], ((1, 1), (0, 1), None))
        dys = [-(flight["base_rows"] + h) * flight["room_per_row"] for h in range(lo, hi + 1)]
        bands = None
        if model:
            # The band per hinge, room units: the view's rows [L - H, L) (reentry_band), the view at rest. A Step that
            # shakes the view moves it with the camera at runtime; the deadline takes the rest.
            k, view_y, lift, radii, widest = model
            bands = [(view_y + (lift - h) * flight["room_per_row"], view_y + lift * flight["room_per_row"])
                     for h in range(lo, hi + 1)]
            if m["box_top"] < bands[0][1]:
                raise ValueError("a hidden crossing's band reaches below the box top")
        if "launches" in row:
            launches = row["launches"]
            keys(launches, "eye_y vx")
            eyes, vx = launches["eye_y"], launches["vx"]
            if (not isinstance(eyes, list) or not eyes or not all(number(e) and e < m["box_top"] for e in eyes)
                    or m["eye_y"] not in eyes or not isinstance(vx, list) or len(vx) != 2
                    or not all(number(v) for v in vx) or not vx[0] <= m["vx"] <= vx[1] or vx[0] == vx[1]):
                raise ValueError("invalid launch range")
            extra = launch_extensions(m, launches, dys, approach, accel, (k, bands, radii) if model else None)
        else:
            reference = arrival(m, 0)
            extra = [max(0, arrival(m, dy, approach, accel, (k, *band, widest) if model else None) - reference)
                     for dy, band in zip(dys, bands or [None] * len(dys))]
        if pc + max(extra) > 65535:
            raise ValueError("Split deadline exceeds 65535 frames")
        deadlines.append((*pair, pc, extra))
    return dict(flight, deadlines=deadlines, births=births, placement=placement)


def bind_close(plan, dw, objects, hinge, digest):
    """Pin the reviewed predicate before resolving its runtime address and selector."""
    import gmlaot as g
    close = plan["close"]
    entry = dw.code_by_name.get(close["entry"])
    if not entry or entry["offset"] or close["offset"] + 4 > entry["length"]:
        raise ValueError("close branch outside game event")
    start = entry["abs"]
    code = dw.data[start:start + entry["length"]]
    if (hashlib.sha256(code).hexdigest() != close["sha256"]
            or g.Instr(dw.data, start + close["offset"]).op != g.OP_BF):
        raise ValueError("close predicate differs from reviewed game event")
    slots = {v["varID"] for v in dw.vars if v["name"] == close["selector"] and v["instanceType"] == g.SELF}
    if len(slots) != 1 or min(slots) < 0:
        raise ValueError("close selector requires one self variable")
    extra = [close_extra(close["distance"], close["initial_speed"], close["acceleration"],
                         (plan["base_rows"] + h) * plan["room_per_row"])
             for h in range(hinge["min"], hinge["max"] + 1)]
    patterns = [(close["attack"], [0], extra)]
    for pattern in close.get("patterns", []):
        if "distance" in pattern:
            values = [close_extra(pattern["distance"], close["initial_speed"], close["acceleration"],
                                  (plan["base_rows"] + h) * plan["room_per_row"])
                      for h in range(hinge["min"], hinge["max"] + 1)]
            patterns.append((pattern["attack"], pattern["countdowns"], values))
            continue
        changes = dict(pattern["changes"])
        values = []
        for h in range(hinge["min"], hinge["max"] + 1):
            if h in changes:
                frames = changes[h]
            values.append(frames)
        patterns.append((pattern["attack"], pattern["countdowns"], values))
    plan["close"] = dict(close, object=objects.index(close["owner"]), generator_id=objects.index(close["generator"]), index=entry["index"],
                         slot=slots.pop(), length=entry["length"], digest=digest(code), patterns=patterns)


def bind_gate(plan, dw, objects, digest):
    """Pin the reviewed attack-start branch (a bf at the entry's offset, whose bytes digest as declared) and resolve
    its owner, its entry and the entry phase's self variable for the runtime."""
    import gmlaot as g
    gate = plan["gate"]
    entry = dw.code_by_name.get(gate["entry"])
    if not entry or entry["offset"] or gate["offset"] + 4 > entry["length"]:
        raise ValueError("attack gate branch outside its game event")
    start = entry["abs"]
    code = dw.data[start:start + entry["length"]]
    if (hashlib.sha256(code).hexdigest() != gate["sha256"]
            or g.Instr(dw.data, start + gate["offset"]).op != g.OP_BF):
        raise ValueError("attack gate branch differs from the reviewed game event")
    slots = {v["varID"] for v in dw.vars if v["name"] == gate["phase"]["var"] and v["instanceType"] == g.SELF}
    if len(slots) != 1 or min(slots) < 0:
        raise ValueError("attack gate phase requires one self variable")
    plan["gate"] = dict(gate, object=objects.index(gate["owner"]), index=entry["index"], length=entry["length"],
                        digest=digest(code), phase_object=objects.index(gate["phase"]["object"]),
                        phase_var=min(slots))


def actor_floor_sites(plan, dw, hinge, digest):
    """Use the existing checked code-copy table for the actor's two floor insets."""
    import gmlaot as g
    floor = plan["actor_floor"]
    name = floor["entry"]
    entry = dw.code_by_name.get(name)
    if not entry or entry["offset"]:
        raise ValueError("missing actor floor Draw")
    code = dw.data[entry["abs"]:entry["abs"] + entry["length"]]
    if hashlib.sha256(code).hexdigest() != floor["sha256"]:
        raise ValueError("actor floor Draw differs from the reviewed event")
    sites = []
    for off in floor["offsets"]:
        if off + 8 > len(code) or g.Instr(code, off).op != g.OP_PUSHI or g.Instr(code, off+4).op != g.OP_SUB:
            raise ValueError("expected actor floor inset subtraction")
        word, following = struct.unpack_from("<II", code, off)
        pc, = struct.unpack_from("<h", code, off)
        if pc + (plan["base_rows"] + hinge["max"]) * plan["room_per_row"] > 32767:
            raise ValueError("actor floor exceeds the instruction's signed range")
        sites.append(dict(slot=0, offset=off, word=word, next=following, pc=pc,
                          group="actor", where="%s +%d" % (name, off)))
    return dict(step=plan["room_per_row"], groups=["actor"], coeffs={"actor": (plan["base_rows"], 1, 1)},
                entries=[dict(name=name, index=entry["index"], length=len(code), digest=digest(code))], sites=sites)


def emit(lines, n, flight, section=""):
    prefix = "ctrFlight%d" % n
    for i, (_, _, _, extra) in enumerate(flight["deadlines"]):
        lines.append("static const uint16_t %sExtra%d[] = {%s};" %
                     (prefix, i, ", ".join(map(str, extra))))
    deadlines = "NULL"
    if flight["deadlines"]:
        deadlines = prefix + "Deadlines"
        lines.append("static const CtrFlightDeadline %s[] = {" % deadlines)
        for i, (actor, gen, pc, _) in enumerate(flight["deadlines"]):
            lines.append("    {%d, %d, %d, %sExtra%d}," % (actor, gen, pc, prefix, i))
        lines.append("};")
    lines.append("static const CtrFlightBirth %sBirths[]%s = {" % (prefix, section))
    for actor, obj, inherit, companion in flight["births"]:
        lines.append("    {%d, %d, %s, %d}," % (actor, obj, str(inherit).lower(), companion))
    lines.append("};")
    placement = "NULL"
    if flight["placement"]:
        placement = prefix + "Placement"
        lines.append("static const int32_t %s[] = {%s};" %
                     (placement, ", ".join(map(str, flight["placement"]))))
    close_ptr = "NULL"
    if "close" in flight:
        c = flight["close"]
        patterns = []
        for i, (attack, timers, extra) in enumerate(c["patterns"]):
            name = "%sCloseExtra%d" % (prefix, i)
            lines.append("static const uint16_t %s[] = {%s};" % (name, ", ".join(map(str, extra))))
            patterns.extend("    {%r, %d, %s}," % (attack, timer, name) for timer in timers)
        lines.append("static const CtrFlightPattern %sPatterns[] = {" % prefix)
        lines.extend(patterns)
        lines.append("};")
        lines.append('static const CtrFlightClose %sClose = {%d, %d, %d, %d, %d, %d, 0x%016xull, "%s", %d, %sPatterns};'
                     % (prefix, c["object"], c["generator_id"], c["index"], c["slot"], c["offset"], c["length"],
                        c["digest"], c["entry"], len(patterns), prefix))
        close_ptr = "&" + prefix + "Close"
    timer = "NULL" if flight["timer_global"] is None else '"%s"' % flight["timer_global"]
    if "transit" in flight:
        lines.append('static const char %sGate[]%s = "%s";' % (prefix, section, flight["transit_var"]))
        obj, num, den, band, height, dirs, gate, value = flight["transit"]
        stretch = flight.get("stretch", 0)
        if stretch:
            pose = "CTR_STRETCH_NATIVE_POSE" if flight.get("native_pose") else "CTR_STRETCH_HOLD_PC_POSE"
            transit_place = "{.stretchPose = %s}" % pose
        else:
            transit_place = "{.bandRow = %d}" % band
        # every record names all its fields (the build's -Wmissing-field-initializers): a stream rule its object plus
        # one and the extension, every other rule zero for both; a rule's reactions (none: 0, NULL), each pair with its
        # row edge (none: sprite -1)
        stream = flight["stream"] + 1 if "stream" in flight else 0
        reactions = flight.get("reactions", [])
        if reactions:
            lines.append("static const CtrFlightReaction %sReactions[]%s = {%s};" % (prefix, section, ", ".join(
                "{%d, %d, %d, %d, %d}" % r for r in reactions)))
        lines.append("static const CtrFlightTransit %sTransit%s = {%d, %d, %d, %s, %d, %du, %d, %d, %sGate, %d, %d, %d, "
                     "%du, %s};"
                     % (prefix, section, obj, num, den, transit_place, height, dirs, gate, value, prefix, stretch,
                        stream, 1 if stream or flight.get("extend") else 0, len(reactions),
                        prefix + "Reactions" if reactions else "NULL"))
    lines.append('static const CtrFlightPlan %s%s = {%s, %r, %r, %r, %d, %d, %s, %sBirths, %d, %s, %s, %r};' %
                 (prefix, section, timer, flight["dx"], flight["base_rows"], flight["room_per_row"],
                  len(flight["deadlines"]), len(flight["births"]), deadlines, prefix, len(flight["placement"]), placement,
                  close_ptr, flight.get("dy", 0)))


def emit_gate(lines, n, flight, section):
    """An attack gate's records, all in `section` (the gate's own late section): the branch as main's CtrFlightClose
    (bound by the existing bindClose; generator -1 and no patterns, so no generator ever matches it and no close
    timing is computed), main's CtrFlightPlan naming that close and nothing else, and the CtrFlightGate the gate table
    names (engine/src/play/play_gate.c)."""
    t = flight["gate"]
    prefix = "ctrFlight%d" % n
    # Its strings are named arrays in the section too: a literal would go to the object's .rodata.str1.4 (an Old late
    # input before this one), and move what follows it.
    lines.append('static const char %sEntry[]%s = "%s";' % (prefix, section, t["entry"]))
    lines.append('static const CtrFlightClose %sClose%s = {%d, -1, %d, -1, %du, %du, 0x%016xull, %sEntry, 0, NULL};'
                 % (prefix, section, t["object"], t["index"], t["offset"], t["length"], t["digest"], prefix))
    lines.append("static const CtrFlightPlan %s%s = {NULL, 0, 0, 0, 0, 0, NULL, NULL, 0, NULL, &%sClose, 0};"
                 % (prefix, section, prefix))
    lines.append('static const char %sLatch[]%s = "%s";' % (prefix, section, t["latch"]))
    lines.append("static const CtrFlightGate %sGate%s = {&%s, %sLatch, %du, %d, %d};"
                 % (prefix, section, prefix, prefix, t["most"], t["phase_object"], t["phase_var"]))


def emit_transits(lines, plays):
    """CtrPlay_transits (engine/src/play/flight_play.h): each hinge-transit play's number and rule, after their
    records (emit), in the transit's own late section (after every other area, so no earlier record moves); a build
    without one has the empty table there too."""
    rows = ["    {0x%08Xu, &ctrFlight%dTransit}," % (p["hash"], n) for n, p in enumerate(plays)
            if "transit" in p.get("flight", {})]
    if rows:
        lines.append("static const CtrFlightTransitRow ctrPlayTransitRows[%d] PLAY_TRANSIT = {" % len(rows))
        lines.extend(rows)
        lines.append("};")
    lines.append("const CtrFlightTransits CtrPlay_transits PLAY_TRANSIT = {%d, %s};"
                 % (len(rows), "ctrPlayTransitRows" if rows else "NULL"))
