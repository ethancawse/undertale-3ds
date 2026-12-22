"""Build UNDERTALE's scene table for the RomFS (romfs:/layout/undertale.lst; format and runtime:
platform/3ds/source/ctr_layout.h and z_layout.c).

    py -3 -I tools/layout/build_scenes.py --out <file.lst> [--data <game folder>] [--data-win <data.win>] [--spec <json>]
                                          [--compose-out <pack>] [--compose-dir <folder>] [--names <names.json>]

The spec (tools/layout/undertale-scenes.json, committed) names everything: rooms and objects by name, battle groups,
bands, lifts and classes. Nothing from the game is committed. This resolves those names against the player's own
data.win at build time and writes numbers only: room and object indices, classes and rows, keyed to that data.win
(its size, game id and timestamp, as CtrPack_keyFor reads them, and its room and object counts), so a table made for
other data is refused whole on the console.

A spec scene:
    room     a room name, or "*" for every room
    group    a battle group (0-65534); none: the room alone (the Flowey tutorial's kind of scene)
    split    true: admitted (the scene splits)
    band     native rows the top screen shows (1-255); none: the standard band
    lift     rows preset A moves the bottom up (0-254); none: the standard lift
    mode     placement mode (0-255); none: 0, standard. Others are reserved for battlesplit (close seam, ...)
    entries  "class[+soul]:object", class one of top, bottom, by_row, both, by_call, cover, original; "+soul" marks a
             SOUL object (bsNames' BS_SOUL); a trailing "*" takes every object whose name starts with the rest. An
             object takes its first matching entry (bsNames' rule), so each object is listed at most once per scene.
             original (battlesplit16, an encounter's scene only, no "+soul"): an end trigger, drawn as top; once it has
             an instance the rest of the battle is Original (bsEnds16; Asgore's ending). That holds until the room
             index changes, not per encounter: a restart of the battle room stays Original too. Group 91 hands over
             to group 92 that way (it sets the battle group and restarts the room), so an end trigger in group 91
             would keep 92 Original as well. The console watches at most
             ENDS objects of an encounter (class original and every unlisted child of one); a scene whose family is
             larger is left out (Original) with a line saying so, as the console would keep it Original.
             floor (an encounter's scene only, no "+soul"): class bottom, marked as the screen's floor
             (CTR_LAYOUT_ENTRY_FLOOR in the entry's flags). Where the Split draws the arena higher on the bottom
             screen (z_battlesplit.c's tall frames) a floor object's draws keep their PC rows, as the HUD does:
             an effect anchored to the room's bottom edge reaches the screen's last row. Everywhere else it is
             class bottom.
             floor_by_row (the same scenes, no "+soul"): class by_row with the same mark. The instance's row
             chooses the screen as by_row does (above the standard line: the top screen, at its PC place), and a
             draw that stays on the bottom screen keeps its PC rows as a floor's does: an effect that rises from
             the floor past the opponent, each of its pieces drawn once.

A name the data.win doesn't have (another release, a patch) leaves out every scene naming it, whole: that encounter
stays Original and the rest are kept, one line each. Only the every-room row's names drop the table. So does a scene
with more end triggers than the console watches (ENDS).

Format 2 adds one optional key to a scene, compose: how the screen
composer (engine/src/compose) places that scene's draws. The table above is built from the other keys alone, the
same bytes with or without any compose part. --compose-out writes the composer's pack (tools/layout/compose_pack.py)
from the spec's scenes and from the per-boss files in --compose-dir (default: tools/layout/compose beside the default
spec; undertale-*.json, each a format 2 spec; *.cases.json is the authors' sheet and is not read). Every composed Split
room or battle needs legacy Split admission or a legacy-only Original disposition in undertale-split-original.json.
A room the per-boss files split on their own (a room scene, no group, "split": true, with no row in the spec and on
neither Original list) takes its table row from that scene's keys (legacy_spec), --out alone too: such a room is
declared once, in its composer file. The pack must include at least one composed Split battle group. Beside the pack the builder
writes <pack>.info.json (write_compose; compose_info reads it and checks it against the pack): the pack's sha256 and,
scene by scene, every author's word the scene is admitted on that the builder did not check; and <pack>.play.json
(play_manifest): the declared play changes the pack's scenes carry, read from the pack. A file's scene
is laid over the spec's scene of the same room and group for the pack only: its keys win, the keys it leaves out
(entries, band, lift) are the spec's. --names (tests and fixtures) takes the names from a JSON file in place of a
data.win: {"rooms": [...], "objects": [{"name": ..., "parent": name or null}], "sprites": [...],
"key": {"size": n, "game_id": n, "timestamp": n}}; an object may list "collides": the objects it has a Collision
event with.

Exit status: 0 written; 3 no game data, or a name of the every-room row the data.win doesn't have (no table:
every battle is Original, loudly, and the build goes on); 2 an error (a bad spec or data.win).
"""
import argparse
import fnmatch
import hashlib
import json
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'aot'))
if HERE not in sys.path:
    sys.path.insert(1, HERE)  # compose_pack.py, also under py -I

SPEC = os.path.join(HERE, 'undertale-scenes.json')
MAGIC, VERSION = 0x594C5444, 1   # CTR_LAYOUT_TABLE_MAGIC ("DTLY"), CTR_LAYOUT_TABLE_VERSION
ANY = 0xFFFF                     # CTR_LAYOUT_ANY
GROUP_ENTRY, GROUP_ENTRY_NAME = 0xFFFE, 'entry'   # compose_pack.ENTRY_GROUP, ENTRY_NAME (COMPOSE_PACK_ENTRY)
# compose_pack.ENTRY_BELOW_GROUP, ENTRY_BELOW_NAME (COMPOSE_PACK_ENTRY_BELOW: the generic entry with the game below)
GROUP_ENTRY_BELOW, GROUP_ENTRY_BELOW_NAME = 0xFFFD, 'entry_below'
GROUP_GENERIC = {GROUP_ENTRY_NAME: GROUP_ENTRY, GROUP_ENTRY_BELOW_NAME: GROUP_ENTRY_BELOW}   # word: group
LIFT_DEFAULT = 0xFF              # CTR_LAYOUT_LIFT_DEFAULT
SCENE_SPLIT = 1                  # CTR_LAYOUT_SCENE_SPLIT
TABLE_MAX = 65536                # CTR_LAYOUT_TABLE_MAX
HEADER = struct.Struct('<4IQ2I2H3I')  # CtrLayoutTableHeader, 48 B
SCENE = struct.Struct('<4H4B')        # CtrLayoutScene, 12 B
ENTRY = struct.Struct('<HBB')         # CtrLayoutEntry, 4 B
CLASSES = ('top', 'bottom', 'by_row', 'both', 'by_call', 'cover', 'original')
ORIGINAL = 6                          # BS_ORIGINAL
ENDS = 2                              # BS_ENDS16: end triggers the console watches per encounter
SOUL = 8                              # BS_SOUL
FLOOR = 0x100                         # parse_entry's class value for a floor entry: above the class byte
FLOORS = {'floor': 'bottom', 'floor_by_row': 'by_row'}  # a floor entry's word: the class its class byte holds
ENTRY_FLOOR = 1                       # CTR_LAYOUT_ENTRY_FLOOR (CtrLayoutEntry.flags)
KEYS = {'room', 'group', 'split', 'band', 'lift', 'mode', 'entries'}
COMPOSE_DIR = os.path.join(HERE, 'compose')  # the per-boss format 2 files, read with the default spec


class Unresolved(Exception):
    """A name the data.win doesn't have."""


class TooManyEnds(str):
    """A left-out scene's line: more end triggers than the console watches (z_battlesplit.c's bsBuildClasses14 would
    keep that encounter Original whole)."""


def fnv1a(data):
    """RoomPlan_fnv1a (platform/3ds/source/z_roomplan.c)."""
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


class Names:
    """A data.win's key and its room and object names (kept in memory only)."""

    def __init__(self, path):
        with open(path, 'rb') as f:
            d = f.read()
        if d[:4] != b'FORM':
            raise ValueError('not a data.win')
        self.path, self._facts, self._sprites, self._collide = path, False, False, False
        self.size = len(d)
        chunks, o = {}, 8
        while o + 8 <= len(d):
            n = struct.unpack_from('<I', d, o + 4)[0]
            chunks[d[o:o + 4].decode('ascii', 'replace')] = o + 8
            o += 8 + n
        gen8 = chunks['GEN8']
        self.game_id = struct.unpack_from('<I', d, gen8 + 20)[0]
        # As tools/roomplan/dwinfo.py (the engine's DataWin.gen8.timestamp): 32-bit and sign-extended through WAD 12.
        if d[gen8 + 1] <= 12:
            self.timestamp = struct.unpack_from('<i', d, gen8 + 92)[0] & 0xFFFFFFFFFFFFFFFF
        else:
            self.timestamp = struct.unpack_from('<Q', d, gen8 + 92)[0]
        self.rooms = self._names(d, chunks.get('ROOM'))
        self.objects = self._names(d, chunks.get('OBJT'))
        self.parents = self._parents(d, chunks.get('OBJT'))
        self._at = (chunks.get('SPRT'), chunks.get('OBJT'), d[gen8 + 1])

    def _data(self):
        with open(self.path, 'rb') as f:
            return f.read()

    @property
    def identity(self):
        """The data.win's sha256 (hex): which copy of the game this is, as an audit names it (a covered read's "data",
        compose_pack.py). Read when first asked for."""
        if '_identity' not in self.__dict__:
            self._identity = hashlib.sha256(self._data()).hexdigest()
        return self._identity

    @property
    def sprites(self):
        """The sprite names. Read when first asked for: only a compose part asks (the scene table names none)."""
        if self._sprites is False:
            self._sprites = self._names(self._data(), self._at[0])
        return self._sprites

    @property
    def collisions(self):
        """Per object, its Collision events' other objects (_collisions), or None. Read when first asked for, as sprites."""
        if self._collide is False:
            self._collide = self._collisions(self._data(), self._at[1], self._at[2]) if self.parents is not None else None
        return self._collide

    @property
    def facts(self):
        """The data's code and layout as a compose part's derived values read them (tools/layout/compose_code.py), or
        None when the data has none this builder reads. Read when first asked for: every compose part asks (its
        scan for reads of the image), a build with none never does."""
        if self._facts is False:
            import compose_code
            try:
                self._facts = compose_code.Facts.from_data_win(self.path)
            except (KeyError, IndexError, struct.error, ValueError):
                self._facts = None
        return self._facts

    @staticmethod
    def _names(d, base):
        if base is None:
            return []
        n = struct.unpack_from('<I', d, base)[0]
        out = []
        for p in struct.unpack_from('<%dI' % n, d, base + 4):
            at = struct.unpack_from('<I', d, p)[0]
            out.append(d[at:d.index(0, at)].decode('utf-8', 'replace'))
        return out


    @staticmethod
    def _parents(d, base):
        """Each object's parent index (OBJT item: name, sprite, visible, solid, depth, persistent, parent), or None
        when the items are too short to hold one (a names-only data.win, as the tests make)."""
        if base is None:
            return None
        n = struct.unpack_from('<I', d, base)[0]
        at = struct.unpack_from('<%dI' % n, d, base + 4)
        if any(b - a < 28 for a, b in zip(at, at[1:])) or (n and at[-1] + 28 > len(d)):
            return None
        return [struct.unpack_from('<i', d, p + 24)[0] for p in at]


    @staticmethod
    def _collisions(d, base, wad):
        """Per object, the objects it has a Collision event with (the composer pack's hazard ledger), or None when
        the items do not read as objects with event lists. OBJT item: 16 words, the physics vertex count, (after
        WAD 8) friction, awake and kinematic, the vertices, then a pointer list of event types, each a pointer list of
        events whose first word is the subtype (for a Collision event, type 4, the other object)."""
        try:
            n = struct.unpack_from('<I', d, base)[0]
            out = []
            for p in struct.unpack_from('<%dI' % n, d, base + 4):
                vertices = struct.unpack_from('<i', d, p + 64)[0]
                if not 0 <= vertices <= 4096:
                    return None
                at = p + 68 + (12 if wad > 8 else 0) + 8 * vertices
                types = struct.unpack_from('<I', d, at)[0]
                if not 5 <= types <= 32:
                    return None
                lists = struct.unpack_from('<%dI' % types, d, at + 4)
                if any(not at < a <= b < len(d) for a, b in zip(lists, lists[1:])):
                    return None
                events = struct.unpack_from('<I', d, lists[4])[0]
                if events > 4096:
                    return None
                out.append([struct.unpack_from('<I', d, e)[0] for e in struct.unpack_from('<%dI' % events, d, lists[4] + 4)])
            return out
        except struct.error:
            return None


class NamesFile:
    """Names from a JSON file (--names): what Names holds, for tests and fixtures that have no data.win."""

    fixture = True   # a pack built from one says so in its header: no player's build takes it

    def __init__(self, path):
        with open(path, 'rb') as f:
            raw = f.read()
        d = json.loads(raw)
        self.identity = hashlib.sha256(raw).hexdigest()   # (the file's, as Names.identity is the data.win's)
        key = d['key']
        self.size, self.game_id, self.timestamp = key['size'], key['game_id'], key['timestamp']
        self.rooms = list(d['rooms'])
        self.sprites = list(d.get('sprites', []))
        self.objects = [o['name'] for o in d['objects']]
        index = {}
        for i, n in enumerate(self.objects):
            index.setdefault(n, i)
        self.parents = [-1 if o.get('parent') is None else index[o['parent']] for o in d['objects']]
        self.collisions = [[index[c] for c in o.get('collides', [])] for o in d['objects']]
        if not all(isinstance(n, str) for n in self.rooms + self.sprites + self.objects):
            raise ValueError('names must be strings')
        # The made-up game's code and layout (tools/layout/compose_code.py). Left out: a game with no code at all,
        # which only a made-up game is (tests and fixture packs; a player's build never comes this way, and data
        # read from a data.win has its code or has no pack). null: code the builder cannot read, as a data.win of
        # another bytecode version is.
        # Read when first asked for, as Names.facts: a table-only build never asks, and needs no compose_code (the
        # kit has none).
        self._facts, self._facts_from = False, d
        if not all(isinstance(v, int) and not isinstance(v, bool) and v >= 0 for v in (self.size, self.game_id, self.timestamp)):
            raise ValueError('bad key')

    @property
    def facts(self):
        if self._facts is False:
            import compose_code
            d = self._facts_from
            self._facts = None if 'facts' in d and d['facts'] is None else compose_code.Facts.from_dict(d.get('facts', {}), self.objects,
                                                                                                    self.rooms, self.sprites)
        return self._facts


def end_family(objects, parents, every, own):
    """The objects the console's classes make end triggers: own class original, or no own class (neither this scene
    nor the every-room row lists it) and the nearest listed ancestor's class original, as bsInherit walks (32 steps).
    The hazard ledger is left out: it only takes objects away from the family."""
    listed = dict(every)
    listed.update(own)
    out = []
    for i in range(len(objects)):
        j, c = i, None
        for _ in range(33):
            if j in listed:
                c = listed[j] & 7
                break
            if parents is None or not 0 <= j < len(parents):
                break
            j = parents[j]
            if not 0 <= j < len(objects):
                break
        if c == ORIGINAL:
            out.append(i)
    return out


def parse_entry(text):
    cls, sep, name = text.partition(':')
    soul = cls.endswith('+soul')
    if soul:
        cls = cls[:-5]
    floor = cls in FLOORS
    if floor:
        cls = FLOORS[cls]
    if (not sep or cls not in CLASSES or not name.rstrip('*') or '*' in name[:-1] or
            (soul and (floor or cls == 'original'))):
        raise ValueError('bad entry %r' % text)
    prefix = name.endswith('*')
    return CLASSES.index(cls) | (SOUL if soul else 0) | (FLOOR if floor else 0), name.rstrip('*'), prefix


def _int(scene, key, low, high, default):
    v = scene.get(key)
    if v is None:
        return default
    if not isinstance(v, int) or isinstance(v, bool) or not low <= v <= high:
        raise ValueError('scene %r: bad %s %r' % (scene.get('room'), key, v))
    return v


def _resolve_names(sc, rules, rooms, names):
    """The scene's room index and {object: class}; raises Unresolved for a name the data.win doesn't have."""
    g = sc.get('group', 'any')
    if sc['room'] == '*':
        room = ANY
    elif sc['room'] in rooms:
        room = rooms[sc['room']]
    else:
        raise Unresolved('room %s (group %s)' % (sc['room'], g))
    cls = {}
    for c, name, prefix in rules:
        hit = False
        for i, own in enumerate(names.objects):
            if own.startswith(name) if prefix else own == name:
                hit = True
                cls.setdefault(i, c)
        if not hit:
            raise Unresolved('object %s (room %s, group %s)' % (name, sc['room'], g))
    return room, cls


def _spec_keys(spec):
    if (not isinstance(spec, dict) or spec.get('format') not in (1, 2) or
            spec.get('game') != 'undertale' or not isinstance(spec.get('scenes'), list)):
        raise ValueError('not a format 1 or 2 UNDERTALE scene spec')
    return KEYS | {'compose'} if spec['format'] == 2 else KEYS


def _scene_fields(sc, keys):
    """The table's structural checks, also used when no game's names are available."""
    if not isinstance(sc, dict) or set(sc) - keys or not isinstance(sc.get('room'), str) or not sc['room']:
        raise ValueError('bad scene %r' % sc)
    # The generic entry belongs to the composer alone.
    if isinstance(sc.get('group'), str) and sc['group'] in GROUP_GENERIC:
        if sc['room'] != '*' or 'compose' not in sc:
            raise ValueError('scene %r: group "%s" is the generic entry\'s, a composed scene of room "*"'
                             % (sc['room'], sc['group']))
        group = GROUP_GENERIC[sc['group']]
    else:
        group = _int(sc, 'group', 0, min(GROUP_GENERIC.values()) - 1, ANY)
    entries = sc.get('entries', [])
    if not isinstance(entries, (list, tuple)) or any(not isinstance(e, str) for e in entries):
        raise ValueError('scene %r: bad entries' % sc['room'])
    rules = [parse_entry(e) for e in entries]
    if group == ANY and any(c & 7 == ORIGINAL for c, _, _ in rules):
        raise ValueError('scene %r: an original entry needs a group' % sc['room'])
    if group == ANY and any(c & FLOOR for c, _, _ in rules):
        raise ValueError('scene %r: a floor entry needs a group' % sc['room'])
    if not isinstance(sc.get('split', False), bool):
        raise ValueError('scene %r: bad split' % sc['room'])
    band, lift = _int(sc, 'band', 1, 255, 0), _int(sc, 'lift', 0, 254, LIFT_DEFAULT)
    mode = _int(sc, 'mode', 0, 255, 0)
    return group, rules, band, lift, mode


def resolve(spec, names, dropped=None, left=None):
    """[(room, group, band, lift, mode, flags, [(object, class)])], sorted. A scene naming something the data.win
    doesn't have is left out whole (its message appended to dropped); the every-room row's raises Unresolved.
    `left`: a list for (room name, group or None, the message) of each scene left out."""
    keys = _spec_keys(spec)
    rooms = {}
    for i, n in enumerate(names.rooms):
        rooms.setdefault(n, i)
    out, seen = [], set()
    for sc in spec['scenes']:
        # The whole scene is checked before any name is looked up, so a left-out scene can't hide a bad spec.
        group, rules, band, lift, mode = _scene_fields(sc, keys)
        if (sc['room'], group) in seen:
            raise ValueError('scene %s group %s twice' % (sc['room'], sc.get('group')))
        seen.add((sc['room'], group))
        try:
            room, cls = _resolve_names(sc, rules, rooms, names)
        except Unresolved as e:
            if sc['room'] == '*' and group == ANY:
                raise
            if dropped is not None:
                dropped.append(str(e))
            if left is not None:
                left.append((sc['room'], sc.get('group'), e))
            continue
        flags = SCENE_SPLIT if sc.get('split') else 0
        out.append((room, group, band, lift, mode, flags, sorted(cls.items())))
    every = [s[6] for s in out if s[0] == ANY and s[1] == ANY]
    kept = []
    for s in out:
        if s[1] != ANY and any(c & 7 == ORIGINAL for _, c in s[6]):
            fam = end_family(names.objects, getattr(names, 'parents', None), every[0] if every else [], dict(s[6]))
            if len(fam) > ENDS:
                e = TooManyEnds('room %s group %d has %d end objects (class original and its unlisted children: %s), '
                                'over the %d the console watches' %
                                (names.rooms[s[0]], s[1], len(fam), ', '.join(names.objects[i] for i in fam), ENDS))
                if dropped is not None:
                    dropped.append(e)
                if left is not None:
                    left.append((names.rooms[s[0]], None if s[1] == ANY else s[1], e))
                continue
        kept.append(s)
    kept.sort(key=lambda s: (s[0], s[1]))
    return kept


def build(spec, names, dropped=None):
    # (the generic entry is the composer's alone: the legacy table has no row for it)
    scenes = [s for s in resolve(spec, names, dropped) if s[1] not in GROUP_GENERIC.values()]
    body, entries = b'', b''
    first = 0
    for room, group, band, lift, mode, flags, objs in scenes:
        body += SCENE.pack(room, group, first, len(objs), band, lift, mode, flags)
        for o, c in objs:
            entries += ENTRY.pack(o, c & 0xFF, ENTRY_FLOOR if c & FLOOR else 0)
        first += len(objs)
    if len(scenes) > ANY or first > ANY:
        raise ValueError('too many scenes or entries')
    body += entries
    data = HEADER.pack(MAGIC, VERSION, names.size & 0xFFFFFFFF, names.game_id, names.timestamp, len(names.rooms),
                       len(names.objects), len(scenes), first, len(body), fnv1a(body), 0) + body
    if len(data) > TABLE_MAX:
        raise ValueError('the table is %d bytes, over %d' % (len(data), TABLE_MAX))
    return data


def _scene_key(sc):
    """(room, group) as a key two scenes share when they are one scene; a group that is no number is its own text
    (the generic entry's word is itself)."""
    g = sc.get('group')
    return sc['room'], g if g is None or (isinstance(g, str) and g in GROUP_GENERIC) or (isinstance(g, int) and not isinstance(g, bool)) else 'not a group: ' + json.dumps(g, sort_keys=True)


def split_scene_keys(scenes):
    return {_scene_key(sc) for sc in scenes if sc.get('split') and sc['room'] != '*'}


def check_compose_admission(spec, composed, *, names=None, full=False, kinds=None):
    """Check actual pack rows, or the full committed specs when no game data is available. `spec`: the table's
    (legacy_spec), so a room declared in its composer file alone has its admission."""
    import build_split_original

    if not any(group is not None for _, group in composed):
        raise ValueError('no composed Split battle groups')
    if kinds is None:
        _, _, kinds = build_split_original.load(build_split_original.SPEC)
    legacy = split_scene_keys(spec['scenes'])
    for kind, (rooms, groups) in kinds.items():
        conflicts = {room if room in rooms else 'group %d' % group
                     for room, group in legacy if room in rooms or group in groups}
        if conflicts:
            raise ValueError('%s contradicts legacy Split: %s' % (kind, ', '.join(sorted(conflicts))))

    rooms, groups = kinds['by_design_original']
    conflicts = {room if room in rooms else 'group %d' % group
                 for room, group in composed if room in rooms or group in groups}
    if conflicts:
        raise ValueError('by_design_original contradicts composed Split: ' + ', '.join(sorted(conflicts)))

    if names is not None:
        left = []
        resolve(spec, names, left=left)
        legacy -= {(room, group) for room, group, _ in left}
    rooms, groups = kinds['legacy_original_until_new_renderer']
    # A battle's entry (the battler's frames in the room it was made in, up to the room change) is legacy Split by its
    # group alone: z_battlesplit.c bsMake places it by bsPlace10(layout, group), whatever the room.
    # A composed (room, group) scene outside the battle room, of a group the battle room splits, is that entry.
    entries = {(room, group) for room, group in composed
               if group is not None and room != 'room_battle' and ('room_battle', group) in legacy}
    missing = [room if group is None else '%s group %s' % (room, group)
               for room, group in composed - legacy - entries if room not in rooms and group not in groups]
    if missing:
        raise ValueError('composed Split scenes missing legacy admission or an Original disposition: '
                         + ', '.join(sorted(missing)))
    if full:
        composed_rooms = {room for room, _ in composed}
        composed_groups = {group for _, group in composed}
        stale = sorted(set(rooms) - composed_rooms)
        stale += ['group %d' % group for group in sorted(set(groups) - composed_groups)]
        if stale:
            raise ValueError('legacy_original_until_new_renderer entries without a composed Split scene: '
                             + ', '.join(stale))


def _bad_part(bad, name, where, why):
    if bad is None:
        raise ValueError('%s: %s%s' % (name, '' if where is None else where + ': ', why))
    bad.append((name, where, why))


def _read_parts(folder, extra, bad):
    # Unlike glob, listing the selected directory must report a missing/unreadable directory.
    try:
        files = (sorted(os.path.join(folder, f) for f in fnmatch.filter(os.listdir(folder), 'undertale-*.json'))
                 if folder is not None else [])
    except OSError as e:
        raise ValueError('compose directory %s: %s' % (folder, e)) from e
    found = []
    for name in files + list(extra):
        if name.endswith(('.cases.json', INFO_SUFFIX, PLAY_SUFFIX)):
            continue
        try:
            with open(name, encoding='utf-8') as f:
                part = json.load(f)
        except (OSError, ValueError, RecursionError) as e:
            _bad_part(bad, name, None, 'not a file of JSON the builder can read (%s)' % e)
            continue
        if not isinstance(part, dict) or part.get('format') != 2 or part.get('game') != 'undertale' or not isinstance(part.get('scenes'), list):
            _bad_part(bad, name, None, 'not a format 2 UNDERTALE scene spec')
            continue
        for sc in part['scenes']:
            if not isinstance(sc, dict) or not isinstance(sc.get('room'), str):
                _bad_part(bad, name, None, 'bad scene %.80r' % (sc,))
            else:
                found.append((name, sc))
    return found


def _merge_parts(spec, found, names, bad):
    scenes = {}
    keys = _spec_keys(spec)
    for sc in spec['scenes']:
        _scene_fields(sc, keys)
        if _scene_key(sc) in scenes:
            raise ValueError('scene %s group %s twice in the spec' % (sc['room'], sc.get('group')))
        scenes[_scene_key(sc)] = sc
    files = {}
    for name, sc in found:
        files.setdefault(_scene_key(sc), []).append(name)
    for name, sc in found:
        key = _scene_key(sc)
        where = 'room %s group %s' % (sc['room'], sc.get('group', 'any'))
        if len(files[key]) > 1:
            _bad_part(bad, name, where, 'the scene is given %d times (%s): none of them is used' % (len(files[key]), ', '.join(sorted(set(files[key])))))
            continue
        merged = dict(scenes.get(key, {}), **sc)
        try:
            if names is None:
                _scene_fields(merged, KEYS | {'compose'})
            else:
                resolve({'format': 2, 'game': 'undertale', 'scenes': [merged]}, names, [])
        except Unresolved:
            pass  # the every-room row naming something the data lacks: the whole build's to say
        except (ValueError, TypeError, AttributeError, KeyError, IndexError, OverflowError) as e:
            _bad_part(bad, name, where, str(e) if isinstance(e, ValueError) else 'a value of a kind this builder does not read (%s: %s)' % (type(e).__name__, e))
            continue
        scenes[key] = merged
    return {'format': 2, 'game': spec.get('game'), 'scenes': list(scenes.values())}


def compose_spec(spec, folder, names=None, bad=None, extra=()):
    """The pack's merged spec. A scene two files give, or one gives twice, is nobody's: none is laid over.
    Every file and merged scene is checked on its own before it is laid over, even with no game data.
    `bad`: a list of (file, scene or None, why) for each one not laid over; None makes one an error.
    `extra`: a lab build's own format 2 files, never in a release pack."""
    return _merge_parts(spec, _read_parts(folder, extra, bad), names, bad)


def _original_kinds(original=None):
    import build_split_original
    return build_split_original.load(original or build_split_original.SPEC)[2]


def _implicit_rooms(spec, merged):
    own = {_scene_key(sc) for sc in spec['scenes']}
    return [sc for sc in merged['scenes']
            if sc['room'] != '*' and sc.get('group') is None and sc.get('split') is True and _scene_key(sc) not in own]


def _original_rooms(kinds):
    return {room for rooms, _ in kinds.values() for room in rooms}


def _skip_bad_room_modes(merged, found, rejected, bad):
    """Only committed implicit room modes are refused here. Keep the merged file/scene diagnostics, including
    duplicate declarations; a rejected key that the merge already left out needs no second diagnostic."""
    if not rejected:
        return merged
    rejected = rejected & {_scene_key(sc) for sc in merged['scenes']}
    for name, sc in found:
        if _scene_key(sc) in rejected:
            _bad_part(bad, name, 'room %s group %s' % (sc['room'], sc.get('group', 'any')),
                      'a standalone room needs legacy placement mode 0')
    return dict(merged, scenes=[sc for sc in merged['scenes'] if _scene_key(sc) not in rejected])


def legacy_spec(spec, folder, names=None, bad=None, original=None, *, merged=None, kinds=None):
    """The spec's own rows, then standalone Split rooms from the committed composer declarations, not lab extras.
    Rooms on either Original list keep their existing route. Only mode 0 can admit the room on the legacy route."""
    if merged is None:
        if folder is None:
            return spec
        merged = compose_spec(spec, folder, names, bad)
    rows = _implicit_rooms(spec, merged)
    if not rows:
        return spec
    if kinds is None:
        kinds = _original_kinds(original)
    kept = _original_rooms(kinds)
    rows = [sc for sc in rows if sc['room'] not in kept]
    for sc in rows:
        if _int(sc, 'mode', 0, 255, 0) != 0:
            raise ValueError('scene %r: a standalone room needs legacy placement mode 0' % sc['room'])
    return dict(spec, scenes=spec['scenes'] + [{k: v for k, v in sc.items() if k in KEYS} for sc in rows]) if rows else spec


class _Declarations:
    """One read of the committed inputs. Lab overlays are merged separately, never into the table."""
    def __init__(self, spec_path, folder, names, extra=(), *, pack=False):
        with open(spec_path, encoding='utf-8') as f:
            spec = json.load(f)
        read_bad = []
        found = _read_parts(folder, (), read_bad)
        self.table_bad = list(read_bad)
        merged = _merge_parts(spec, found, names, self.table_bad)
        candidates = _implicit_rooms(spec, merged)
        self.kinds = _original_kinds() if candidates or (pack and folder is not None) else None
        kept = _original_rooms(self.kinds) if candidates else set()
        rejected = {_scene_key(sc) for sc in candidates if sc['room'] not in kept and _int(sc, 'mode', 0, 255, 0) != 0}
        merged = _skip_bad_room_modes(merged, found, rejected, self.table_bad)
        self.table = legacy_spec(spec, folder, names, merged=merged, kinds=self.kinds)
        if extra:
            self.pack_bad = read_bad
            all_parts = found + _read_parts(None, extra, self.pack_bad)
            self.merged = _skip_bad_room_modes(_merge_parts(spec, all_parts, names, self.pack_bad),
                                               all_parts, rejected, self.pack_bad)
        else:
            self.pack_bad = self.table_bad
            self.merged = merged


class NoCode(Exception):
    """The names came with no code the builder can read, and a scene asks to be composed: no pack is built."""


def build_compose(spec, names, folder, dropped=None, info=None, refused=None, missing=None, bad=None, extra=(),
                  *, release=False):
    """The composer's pack (compose_pack.py) for the spec and the per-boss files in `folder` (None: the spec alone).
    `refused`: a list for the scenes whose compose part cannot be built (they stay on the existing route); None
    makes one an error. `missing`: a list for the scenes left there over a name the data lacks, in the compose part
    or in the scene's own entries. `bad`: a list for the per-boss files and scenes that cannot be laid over
    (compose_spec); None makes one an error. `extra`: a lab build's own files (compose_spec)."""
    return _build_compose(compose_spec(spec, folder, names, bad, extra), names, folder, dropped, info, refused, missing,
                          release=release)


def _build_compose(merged, names, folder, dropped, info, refused, missing, *, release=False):
    import compose_pack
    # A composed scene rests on what the builder read in the game's code (which reads of the image it can reach).
    # Data whose code it cannot read gives no pack at all: "nothing found" must never stand for "nothing there".
    if getattr(names, 'facts', None) is None and any(isinstance(sc, dict) and 'compose' in sc for sc in merged['scenes']):
        raise NoCode('the data\'s code is not in a form this builder reads (bytecode 15 or 16)')
    quiet, left = [], []  # the legacy table's own run has already said which scenes the data leaves out
    kept = resolve(merged, names, quiet, left)
    if dropped is not None:
        dropped.extend(d for d in quiet if d not in dropped)
    # A scene with a compose part that the scene table leaves out is a composed scene not built: it is counted.
    composed = {_scene_key(sc) for sc in merged['scenes'] if isinstance(sc, dict) and 'compose' in sc}
    for room, group, e in left:
        if (room, group) in composed:
            where = 'room %s group %s' % (room, 'any' if group is None else group)
            if isinstance(e, Unresolved):
                if missing is not None:
                    missing.append((where, str(e)))
            elif refused is not None:
                refused.append((where, str(e)))
    complete_directions = folder is not None and os.path.realpath(folder) == os.path.realpath(COMPOSE_DIR)
    return compose_pack.build(merged, names, kept, dropped, info, refused, missing,
                              complete_directions=complete_directions, release=release)


def _write(out, data):
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    tmp = out + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(data)
    os.replace(tmp, out)


INFO_FORMAT, INFO_SUFFIX = 2, '.info.json'
PLAY_FORMAT, PLAY_SUFFIX = 1, '.play.json'


def _write_info(out, data, info):
    """The pack's sidecar, <pack>.info.json: what a gate or a preview reports of the pack that the pack's own bytes
    do not hold (they hold none of it to revision 13). It is of one pack, by that pack's sha256. Every composed
    scene is listed, with "on_word": each author's word the scene is admitted on that the builder did not check
    (compose_pack.build_scene's `on_word`: an attack form's "phase" with its probe, its globals, the turns that
    are certain by the word alone, and the form itself: its kind, the counter and the object created; the witness,
    when it stands against what the builder's own scan found). An empty
    list says the scene rests on no such word. "features" is the pack header's feature mask (compose_pack.h,
    COMPOSE_FEATURE_*): two packs of one layout revision that differ in it are not read by the same composers.
    "past_240", in a scene that has any: the resolvers whose pieces are not ended at PC row 240 (they declare
    "extend": compose_pack.Scene.end_at_240). "bottom_edge" is the every-room row's word (compose_pack.bottom_edge,
    the header's COMPOSE_FEATURE_BOTTOM_AS_IS): under "end_at_240" a draw under any other resolver shows no PC row
    from 240 on; under "as_is" no draw is ended there (an effect's declared "above_row0": "clip" keeps its cut), and each scene's
    "bottom_kept" is the count of pieces end_at_240 would have cut.
    "layer_up", in a scene that has any: the rows whose placement for an actor or a shown effect gained the lifted
    layer arena's rows above the lift (compose_pack.Scene._layer_up).
    Under "as_is" (the header's COMPOSE_FEATURE_TOP_AS_IS too), each scene's "top_open" is the count of templates
    opened above PC row 0 for the non-hazards (compose_pack.Scene.open_top), "effects_open" the effects a row or an
    entry names drawn with no class cut at PC rows 0 and 240 (an object no row names is at the scene's default
    placement, uncut too), and "top_open_hurts" the non-hazards the builder finds can hurt the SOUL: declared actors,
    each with a case that says which part of it hurts (the edge guard reads the list; an effect the builder
    finds can hurt is refused already: "it is no effect").
    "unlisted_gated_hazards" names reachable gated hazards with a branch that has no matching direction rule.
    "unlisted_gated_hazard_count" is the number clipped at PC row zero by that rule, including any already clipped
    by placement. "hazard_direction_rows_used" lists the applicable row indices within this battle group.
    "elided", in a scene over the placement bound that the builder brought under it (compose_pack.Scene.elide_over_cap):
    each placement left out (its id before the renumbering), the rows that named it and the kept placements whose
    reach gives it. "hazard_never_lands", in a scene that has any: the hazards whose plane across the hinge lands at no hinge, put on
    the arena (layout revision 14 item 7, compose_pack.Scene.never_lands). "roomIndex" (format 2) is the room's in
    the game's names, as the pack has it: compose_info joins each scene to the pack's by it. "group" is the pack's
    too: null for the every-room row's ANY, a generic row's number for its word (GROUP_GENERIC: "entry" 0xFFFE,
    "entry_below" 0xFFFD), so every group a reader keys or orders is a whole number or null. A word
    with no number in GROUP_GENERIC is a ValueError here, naming the scene."""
    import compose_pack

    def pack_group(i):
        g = i['group']
        if not isinstance(g, str):
            return g
        if g not in GROUP_GENERIC:
            raise ValueError('sidecar: scene room %s group %r: a word with no pack group number (GROUP_GENERIC)'
                             % (i['room'], g))
        return GROUP_GENERIC[g]

    features = compose_pack.HEADER.unpack_from(data)[2]
    doc = {'format': INFO_FORMAT, 'sha256': hashlib.sha256(data).hexdigest(), 'bytes': len(data),
           'layout_rev': compose_pack.LAYOUT_REV, 'features': features,
           'bottom_edge': 'as_is' if features & compose_pack.FEATURE_BOTTOM_AS_IS else 'end_at_240',
           'scenes': [dict({'room': i['room'], 'roomIndex': i['roomIndex'], 'group': pack_group(i), 'stage': i['stage'],
                            'on_word': i['on_word']},
                           **({'play': i['play'], 'play_hash': i['play_hash'], 'play_digest': i['play_digest']}
                              if i.get('play') else {}),
                           **({'past_240': i['past_240']} if i.get('past_240') else {}),
                           **({'bottom_kept': i['bottom_kept']} if 'bottom_kept' in i else {}),
                           **({'layer_up': i['layer_up']} if i.get('layer_up') else {}),
                           **({'observer_once': i['observer_once']} if i.get('observer_once') else {}),
                           **({k: i[k] for k in ('top_open', 'effects_open', 'top_open_hurts') if k in i}),
                           **({k: i[k] for k in ('unlisted_gated_hazards', 'unlisted_gated_hazard_count',
                                                'hazard_direction_rows_used') if k in i}),
                           **({k: i[k] for k in ('no_damage_reach', 'damage_reach_conservative', 'damage_reach_conservative_count')
                               if i.get(k)}),
                           **({'elided': i['elided']} if i.get('elided') else {}),
                           **({'hazard_never_lands': i['hazard_never_lands']} if i.get('hazard_never_lands') else {})) for i in info]}
    _write(out + INFO_SUFFIX, (json.dumps(doc, indent=1, sort_keys=True) + '\n').encode('utf-8'))


def compose_info(pack):
    """The sidecar of the pack at that path, as write_compose left it. ValueError when there is none, when it is not
    that pack's (another sha256: a pack or a sidecar from another run) or is of a form this reader does not know:
    then nobody can say on whose word the pack's scenes are admitted, and a gate has to say so. It is checked
    against the pack's own bytes too: the size, the layout revision, the feature
    mask, and scene by scene (room, group, stage) the play number (ComposePackScene.play, what the composer
    admits the scene on) against "play_hash", every scene blob of the pack listed once and no other. A sidecar
    that says another play change than the pack carries would have a gate report a scene the console does not
    compose."""
    with open(pack, 'rb') as f:
        data = f.read()
    try:
        with open(pack + INFO_SUFFIX, encoding='utf-8') as f:
            doc = json.load(f)
    except (OSError, ValueError) as e:
        raise ValueError('%s: no sidecar to read (%s)' % (pack, e)) from e
    if not isinstance(doc, dict) or doc.get('format') != INFO_FORMAT or not isinstance(doc.get('scenes'), list):
        raise ValueError('%s%s is not a sidecar this reader knows' % (pack, INFO_SUFFIX))
    if doc.get('sha256') != hashlib.sha256(data).hexdigest():
        raise ValueError('%s%s is not that pack\'s (sha256 %s, the pack\'s is %s)'
                         % (pack, INFO_SUFFIX, doc.get('sha256'), hashlib.sha256(data).hexdigest()))
    import compose_pack
    header = compose_pack.HEADER.unpack_from(data)
    said = (doc.get('bytes'), doc.get('layout_rev'), doc.get('features'))
    if said != (len(data), header[1] >> 16, header[2]):
        raise ValueError('%s%s does not say what the pack is (bytes, layout revision, features %r; the pack\'s %r)'
                         % (pack, INFO_SUFFIX, said, (len(data), header[1] >> 16, header[2])))
    try:
        listed = sorted((s['roomIndex'], compose_pack.ANY if s['group'] is None else s['group'], s['stage'], s.get('play_hash', 0))
                        for s in doc['scenes'])
    except (KeyError, TypeError) as e:
        raise ValueError('%s%s is not a sidecar this reader knows (a scene without %s)' % (pack, INFO_SUFFIX, e)) from e
    carried = sorted(compose_pack.pack_scenes(data))
    if listed != carried:
        odd = sorted(set(listed) ^ set(carried)) or [None]
        raise ValueError('%s%s does not list the pack\'s scenes as the pack has them (room index, group, stage, play '
                         'number): %r is in %s alone' % (pack, INFO_SUFFIX, odd[0], 'the sidecar' if odd[0] in listed else 'the pack'))
    # The play change's id and digest are the entry the pack's number is: the number is the
    # digest's first 32 bits, and the play files say which id has that digest. A sidecar's words alone are not taken.
    plays = [s for s in doc['scenes'] if s.get('play_hash', 0) or 'play' in s or 'play_digest' in s]
    if plays:
        catalog = {}
        for name in sorted(os.listdir(compose_pack.PLAY_FILES)) if os.path.isdir(compose_pack.PLAY_FILES) else []:
            if name.endswith('-play.json'):
                for p, _e in compose_pack.play_catalog(os.path.join(compose_pack.PLAY_FILES, name), name[:-len('-play.json')]).values():
                    catalog[p.number] = p
        for s in plays:
            number, digest = s.get('play_hash', 0), s.get('play_digest')
            known = catalog.get(number)
            if (not isinstance(digest, str) or not re.fullmatch('[0-9a-f]{64}', digest) or int(digest[:8], 16) != number or
                    known is None or (known.id, known.digest) != (s.get('play'), digest)):
                raise ValueError('%s%s: room %s group %s stage %s says play change %r (digest %s) for play number %#010x, '
                                 'which the play files declare as %s' % (
                                     pack, INFO_SUFFIX, s.get('room'), s.get('group'), s.get('stage'), s.get('play'), digest,
                                     number, 'no entry' if known is None else '%r (digest %s)' % (known.id, known.digest)))
    return doc


def play_manifest(pack, game, folder=None):
    """<pack>.play.json's document: every declared play change the pack's scenes
    carry, read from the pack's own bytes (compose_pack.pack_scenes), each with the entry of the game's play file
    (compose_pack.play_catalog, the file of declared changes) its number is: the id, the room and group, the number and
    the digest. With the pack's sha256 and the play file's, a release's manifest can name both, and a pack is bound
    to the declared entries it was built for: an entry changed after the build is another number. ValueError for a
    sidecar that is not the pack's (compose_info), a number the play file does not have, and an entry of another
    room or group than the scene that carries it."""
    import compose_pack
    with open(pack, 'rb') as f:
        data = f.read()
    rooms = {s['roomIndex']: s['room'] for s in compose_info(pack)['scenes']}
    carried = [s for s in compose_pack.pack_scenes(data) if s[3]]
    doc = {'format': PLAY_FORMAT, 'game': game, 'pack': os.path.basename(pack), 'pack_sha256': hashlib.sha256(data).hexdigest(),
           'play_file': None, 'play_file_sha256': None, 'plays': []}
    if not carried:
        return doc
    path = os.path.join(folder or compose_pack.PLAY_FILES, '%s-play.json' % game)
    with open(path, 'rb') as f:
        text = f.read()
    by_number = {p.number: (p, e) for p, e in compose_pack.play_catalog(path, game).values()}
    doc.update(play_file=os.path.basename(path), play_file_sha256=hashlib.sha256(text).hexdigest())
    for room, group, stage, number in carried:
        where = 'room %s group %s stage %d' % (rooms.get(room, room), 'any' if group == compose_pack.ANY else group, stage)
        if number not in by_number:
            raise ValueError('%s: %s carries the play number %#010x, which %s does not declare'
                             % (pack, where, number, os.path.basename(path)))
        play, entry = by_number[number]
        # A room's own play ("group": null) is carried by the room's own scene, the pack's group ANY.
        declared = compose_pack.ANY if entry['group'] is None else entry['group']
        if (entry['room'], declared) != (rooms.get(room), group):
            raise ValueError('%s: %s carries the play %r, which is declared for room %s group %s'
                             % (pack, where, play.id, entry['room'], entry['group']))
        doc['plays'].append({'room': entry['room'], 'group': None if group == compose_pack.ANY else group, 'stage': stage,
                             'play': play.id, 'number': number, 'digest': play.digest})
    return doc


def _discard(out):
    """A pack an earlier run left at `out` is not this run's: when this run writes none, there is none. Nor are its
    sidecars."""
    for path in (out, out + '.tmp', out + INFO_SUFFIX, out + INFO_SUFFIX + '.tmp', out + PLAY_SUFFIX, out + PLAY_SUFFIX + '.tmp'):
        try:
            os.remove(path)
        except FileNotFoundError:
            pass


def write_compose(names, spec_path, folder, out, label, strict=False, extra=(), *, release=False, declarations=None):
    dropped, info, refused, missing = [], [], [], []
    try:
        if declarations is None:
            declarations = _Declarations(spec_path, folder, names, extra, pack=True)
        spec, bad = declarations.merged, declarations.pack_bad
        data = _build_compose(spec, names, folder, dropped, info, refused, missing, release=release)
        check_compose_admission(declarations.table, split_scene_keys(info), names=names, kinds=declarations.kinds)
    except Unresolved as e:
        _discard(out)
        print('Composer pack: %s is not in %s: NO PACK, every scene on the existing route' % (e, label), file=sys.stderr)
        return 3
    except NoCode as e:
        _discard(out)
        print('Composer pack: %s: %s: NO PACK, every scene on the existing route' % (label, e), file=sys.stderr)
        return 3
    except Exception:
        _discard(out)
        raise
    try:
        _write(out, data)
        _write_info(out, data, info)
        # (the play file is read again: a pack whose numbers it no longer declares is no pack)
        _write(out + PLAY_SUFFIX, (json.dumps(play_manifest(out, spec.get('game')), indent=1, sort_keys=True) + '\n').encode('utf-8'))
    except Exception:
        _discard(out)
        raise
    for d in dropped:
        print('Composer pack: %s is not in %s: that scene is not composed' % (d, label), file=sys.stderr)
    as_is = [i for i in info if 'bottom_kept' in i]
    if as_is:
        print('Composer pack: bottom_edge as_is: no draw is ended at PC row 240 but an effect\'s declared "clip"; %d pieces kept '
              'past it in %d of %d scenes' % (sum(i['bottom_kept'] for i in as_is), sum(1 for i in as_is if i['bottom_kept']), len(as_is)),
              file=sys.stderr)
    opened = [i for i in info if 'top_open' in i]
    if opened:
        print('Composer pack: as_is at the top: %d templates open above PC row 0 in %d of %d scenes; %d effects a row or an '
              'entry names drawn past PC rows 0 and 240' % (sum(i['top_open'] for i in opened), sum(1 for i in opened if i['top_open']), len(opened),
                                      sum(len(i['effects_open']) for i in opened)), file=sys.stderr)
        for i in opened:
            if i['top_open_hurts']:
                print('Composer pack: room %s group %s stage %d: drawn past PC row 0 and can hurt the SOUL (declared not a '
                      'hazard): %s' % (i['room'], i['group'], i['stage'], ', '.join(i['top_open_hurts'])), file=sys.stderr)
    up = [i for i in info if i.get('layer_up')]
    if up:
        print("Composer pack: the lifted layer arena's rows above the lift go to an actor or a shown effect in %d scenes"
              % len(up), file=sys.stderr)
    for i in info:
        if i.get('unlisted_gated_hazard_count'):
            print('Composer pack: room %s group %s stage %d: unlisted gated hazards clipped at PC row 0 (%d): %s' %
                  (i['room'], i['group'], i['stage'], i['unlisted_gated_hazard_count'],
                   ', '.join(i['unlisted_gated_hazards'])), file=sys.stderr)
        for rid, sprite, why in i.get('sprite_draws', ()):
            print('Composer pack: room %s group %s: resolver %s: sprite %s takes no fill (%s): a draw of it that covers '
                  'the view is drawn as a sprite' % (i['room'], i['group'], rid, sprite, why), file=sys.stderr)
        if i.get('past_240') and 'bottom_kept' not in i:   # (under as_is every draw is: the line above)
            print('Composer pack: room %s group %s stage %d: drawn past PC row 240 as declared ("extend"), where every other '
                  'draw ends: %s' % (i['room'], i['group'], i['stage'], ', '.join(i['past_240'])), file=sys.stderr)
        if i.get('elided'):
            print('Composer pack: room %s group %s stage %d: over the placement bound, placements left out that no draw is '
                  'answered by (a kept placement with their pieces is in reach whenever their row is on): %s'
                  % (i['room'], i['group'], i['stage'], '; '.join('%d (rows %s, witness %s)' % (e['placement'], ', '.join(map(str, e['rows'])),
                                                                                               ', '.join(map(str, e['witness']))) for e in i['elided'])),
                  file=sys.stderr)
        if i.get('hazard_never_lands'):
            print('Composer pack: room %s group %s stage %d: hazards on the arena, their plane across the hinge landing at '
                  'no hinge (%d): %s' % (i['room'], i['group'], i['stage'], len(i['hazard_never_lands']),
                                         ', '.join(i['hazard_never_lands'])), file=sys.stderr)
        if i.get('stream_moved'):
            print('Composer pack: room %s group %s stage %d: placements the stream replaced (top_copy "stream" or "stream_pop_in"), rows (%d): %s'
                  % (i['room'], i['group'], i['stage'], len(i['stream_moved']), ', '.join(i['stream_moved'])), file=sys.stderr)
        if i['conflict'] is not None:
            print('Composer pack: room %s group %s: observer %s cannot be answered from one map: the scene is refused at '
                  'admission (the existing route keeps it)' % (i['room'], i['group'], i['conflict']), file=sys.stderr)
        # One line a probe (a probe may hold several attack forms), with the stage: the claims a gate has to check.
        claims = {}
        for w in i['on_word']:
            if w['word'] == 'phase':
                claims.setdefault(w['probe'], []).append(
                    'the %s of %s.%s that creates %s, turns %s, by the phase %s'
                    % (w['form'], w['object'], w['counter'], w['creates'], ', '.join(map(str, w['turns'])), ', '.join(w['names'])))
        for probe, said in claims.items():
            print('Composer pack: room %s group %s stage %d: probe %s: certain on the author\'s word alone, which the builder did not '
                  'check (a pick decides when the fight\'s phase changes, never the attack): %s'
                  % (i['room'], i['group'], i['stage'], probe, '; '.join(said)), file=sys.stderr)
        if i['witness'] is not None and (i['readers'] or i['unresolved']):
            print('Composer pack: room %s group %s: reads are bounded to the observers on the word of the witness %s; the '
                  'builder\'s own scan found: %s' % (i['room'], i['group'], i['witness'],
                                                     '; '.join(['%s (%s)' % (n, ', '.join(w)) for n, w in i['readers'].items()] + i['unresolved'])),
                  file=sys.stderr)
        elif not i['bounded'] and not i.get('split', True):
            print('Composer pack: room %s group %s: the scene\'s code can read the image outside the observers: it is not '
                  'split, so never composed (route ORIGINAL answers such a read through the game\'s panel)'
                  % (i['room'], i['group']), file=sys.stderr)
        elif not i['bounded']:
            print('Composer pack: room %s group %s: the scene\'s code can read the image outside the observers: it is '
                  'composed as a scene anyone may read (one whole map)' % (i['room'], i['group']), file=sys.stderr)
    for where, why in refused:
        print('Composer pack: %s: that scene is not composed (the existing route keeps it)' % why, file=sys.stderr)
    for name, where, why in bad:
        print('Composer pack: %s: %s%s: not used (the other files and scenes are)' % (name, '' if where is None else where + ': ', why),
              file=sys.stderr)
    # "not built": every scene with a compose part that is not in the pack as a composed scene, whatever the cause.
    # A file that cannot be read counts as one (what it held is not known).
    print('Composer pack: %s, %d composed scenes, %d not built (%d refused, %d over a name the data lacks, %d in a file or '
          'a scene the builder cannot use), %d bytes'
          % (out, len(info), len(refused) + len(missing) + len(bad), len(refused), len(missing), len(bad), len(data)))
    return 2 if strict and (refused or missing or bad) else 0


def _write_table(path, spec, out, names, extra_scenes_path, bad):
    for name, where, why in bad:
        print('Scene table: %s: %s%s: no room row from it' % (name, '' if where is None else where + ': ', why), file=sys.stderr)
    if isinstance(extra_scenes_path, str):
        extra_scenes_path = [extra_scenes_path]
    for extra in extra_scenes_path or ():
        with open(extra, encoding='utf-8') as f:
            extra_scenes = json.load(f)
        if not isinstance(extra_scenes, list) or not extra_scenes:
            raise ValueError('extra legacy scenes must be a nonempty list')
        spec = dict(spec, scenes=spec['scenes'] + extra_scenes)  # resolve refuses a duplicate room/group
    dropped = []
    try:
        data = build(spec, names, dropped)
    except Unresolved as e:
        print('Scene table: %s is not in %s: NO TABLE, every battle Original' % (e, path), file=sys.stderr)
        return 3
    if extra_scenes_path and dropped:
        raise ValueError('measurement scene table has unresolved entries: ' + '; '.join(map(str, dropped)))
    _write(out, data)
    scenes, entries = struct.unpack_from('<2H', data, 32)
    for d in dropped:
        if isinstance(d, TooManyEnds):
            print('Scene table: WARNING: %s: that scene is left out (Original)' % d, file=sys.stderr)
        else:
            print('Scene table: %s is not in %s: that scene is left out (Original)' % (d, path), file=sys.stderr)
    print('Scene table: %s, %d scenes, %d entries, %d bytes' % (out, scenes, entries, len(data)))
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--data', help='the game folder (default: as tools/aot/prepare.py finds it)')
    ap.add_argument('--data-win', help='the data.win itself (tests)')
    ap.add_argument('--spec', default=SPEC)
    ap.add_argument('--out', help='the scene table (the legacy route\'s)')
    ap.add_argument('--extra-legacy-scenes', action='append', help='append a list of measurement scenes to --out only (repeated: each list)')
    ap.add_argument('--compose-out', help='the composer\'s pack')
    ap.add_argument('--release-pack', action='store_true', help='omit lab-only resolvers from --compose-out')
    ap.add_argument('--compose-dir', help='per-boss format 2 files (default: tools/layout/compose with the default spec)')
    ap.add_argument('--extra-compose-scenes', action='append', default=[], help='a lab build\'s own format 2 file laid over '
                    'the per-boss files, into --compose-out only (repeated: each file; build.sh benchentry: the bench\'s '
                    'battle entries, never in a release pack)')
    ap.add_argument('--names', help='names from a JSON file in place of a data.win (tests and fixtures; needs --fixture)')
    ap.add_argument('--fixture', action='store_true', help='with --names: the pack is a fixture\'s (its header says so, and '
                    'the composer takes it only under a plan that allows fixtures)')
    ap.add_argument('--strict', action='store_true', help='exit 2 when the compose part of a scene cannot be built, a composed '
                    'scene names something the data lacks, or a per-boss file or a scene of one cannot be used (the pack is '
                    'still written, without them)')
    ap.add_argument('--pack-cache-dir', help='shared scene and composer cache directory (opt in)')
    ap.add_argument('--pack-cache-release', action='store_true', help='use the trusted release cache namespace')
    ap.add_argument('--pack-cache-off', help='report the given reason for building without the pack cache')
    a = ap.parse_args(argv)
    if a.out is None and a.compose_out is None:
        ap.error('give --out, --compose-out or both')
    if a.extra_legacy_scenes and a.out is None:
        ap.error('--extra-legacy-scenes needs --out')
    if a.extra_compose_scenes and a.compose_out is None:
        ap.error('--extra-compose-scenes needs --compose-out')
    # The trusted release cache namespace (--pack-cache-release, packcache) keys every argument, --release-pack included.
    if a.release_pack and (a.compose_out is None or a.extra_compose_scenes or a.fixture or
                           (a.pack_cache_dir and not a.pack_cache_release)):
        ap.error('--release-pack needs --compose-out and refuses lab overlays, fixtures and the lab cache')
    if a.fixture and a.names is None:
        ap.error('--fixture comes with --names')
    compose_dir = a.compose_dir
    if compose_dir is None and os.path.abspath(a.spec) == os.path.abspath(SPEC):
        compose_dir = COMPOSE_DIR
    a.compose_dir = compose_dir
    if a.pack_cache_off:
        print('pack cache: off (%s)' % a.pack_cache_off, flush=True)
    elif a.pack_cache_dir:
        if not (a.data or a.data_win or a.names):
            # Keep prepare.find_data's environment override in the key. Auto-discovery is not a fixed input.
            a.data = os.environ.get('CTRPORT_UNDERTALE_DATA') or None
        if not sys.flags.isolated or not (a.data or a.data_win or a.names):
            print('pack cache: off (requires Python -I and an explicit data input)', flush=True)
        else:
            # A timestamp-valid .pyc can be older than its source after a same-size edit. Record source execution.
            from uuid import uuid4
            saved = sys.dont_write_bytecode, sys.pycache_prefix
            sys.dont_write_bytecode = True
            sys.pycache_prefix = os.path.abspath(os.path.join(a.pack_cache_dir, '.source-' + uuid4().hex))
            try:
                import pack_cache
                return pack_cache.run(a, __file__, build_requested, verify_cached_pack)
            finally:
                sys.dont_write_bytecode, sys.pycache_prefix = saved
    return build_requested(a)


def verify_cached_pack(pack):
    # Re-read the binary and info sidecar through the release readers. Derive the
    # play manifest again from the current declarations and the staged pack.
    pack = str(pack)
    with open(pack + PLAY_SUFFIX, encoding='utf-8') as f:
        if json.load(f) != play_manifest(pack, 'undertale'):
            raise ValueError('cached play manifest disagrees with the pack or current declarations')


def build_requested(a):
    compose_dir = a.compose_dir
    if a.names is not None:
        if not a.fixture:
            # A player's build has the game's own data, its code included. A names file is somebody's word.
            print('Scene table: --names is refused: a names file holds no fact from a game\'s data, and a pack is built '
                  'from the data alone. Tests and fixtures pass --fixture; the pack then says it is one', file=sys.stderr)
            return 2
        try:
            names = NamesFile(a.names)
            return _build_requested(a, a.names, names)
        except (OSError, ValueError, KeyError, IndexError, TypeError, AttributeError, OverflowError, struct.error) as e:
            print('Scene table: %s' % e, file=sys.stderr)
            return 2
    if a.data_win is not None:
        path = a.data_win
    else:
        import prepare  # tools/aot/prepare.py: the same search as the AOT step
        import corpus
        folder = prepare.find_data('undertale', a.data)
        found = corpus.parts('undertale', folder) if folder else []
        path = found[0][1] if found else None
    if path is None or not os.path.isfile(path):
        print('Scene table: no undertale data.win found')
        return 3
    try:
        return _build_requested(a, path, Names(path))
    except (OSError, ValueError, KeyError, IndexError, TypeError, AttributeError, OverflowError, struct.error) as e:
        print('Scene table: %s' % e, file=sys.stderr)
        return 2


def _build_requested(a, path, names):
    try:
        declarations = _Declarations(a.spec, a.compose_dir, names, a.extra_compose_scenes, pack=a.compose_out is not None)
    except Exception:
        if a.compose_out is not None:
            _discard(a.compose_out)
        raise
    rc = (_write_table(path, declarations.table, a.out, names, a.extra_legacy_scenes, declarations.table_bad)
          if a.out is not None else 0)
    if rc == 0 and a.compose_out is not None:
        rc = write_compose(names, a.spec, a.compose_dir, a.compose_out, path, a.strict,
                           release=a.release_pack, declarations=declarations)
    return rc


if __name__ == '__main__':
    sys.exit(main())
