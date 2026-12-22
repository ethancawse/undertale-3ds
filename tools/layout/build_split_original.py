"""UNDERTALE's Original-with-Split list, loaded and checked.

The list (tools/layout/undertale-split-original.json) is the one source of which fights play in Original with Battle
layout Split by design or until the new renderer supports them. These two kinds stay separate:
by_design_original and legacy_original_until_new_renderer. An entry names a room or a battle group, never both.
Readers: build_scenes.py's composer admission (--compose-out), its table rows for the rooms the composer's files split
on their own (legacy_spec: a room on either list gets none), and the tests. It has no C header: the only reader of
one (ctr_split_original.h) was splitwhy's legacy door diagnostic, which is gone too.
test_split_original.py checks the list and, with the player's data, that every room and group exists.
"""
import json
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
SPEC = os.path.join(HERE, 'undertale-split-original.json')
KINDS = (('by_design_original', 'ByDesign', 'BY_DESIGN'), ('legacy_original_until_new_renderer', 'Legacy', 'LEGACY'))
ENTRY_KEYS = {'room', 'group', 'why', 'pending'}
ROOM = re.compile(r'room_[a-z0-9_]+\Z')


class BadSpec(ValueError):
    pass


def load(path=SPEC):
    """The spec, checked: its raw bytes and, per kind, its rooms and groups in file order."""
    with open(path, 'rb') as f:
        raw = f.read()
    spec = json.loads(raw.decode('utf-8'))
    if spec.get('format') != 1 or spec.get('game') != 'undertale':
        raise BadSpec('format 1, game undertale')
    extra = set(spec) - {'format', 'game', 'about'} - {k for k, _, _ in KINDS}
    if extra:
        raise BadSpec('unknown keys: %s' % sorted(extra))
    kinds, seen = {}, {}
    for key, _, _ in KINDS:
        entries = spec.get(key)
        if not isinstance(entries, list):
            raise BadSpec('%s: a list' % key)
        rooms, groups = [], []
        for e in entries:
            if not isinstance(e, dict) or set(e) - ENTRY_KEYS or ('room' in e) == ('group' in e):
                raise BadSpec('%s: %r: a room or a group, with why and pending only' % (key, e))
            if not isinstance(e.get('why'), str) or not e['why']:
                raise BadSpec('%s: %r: no why' % (key, e))
            if 'pending' in e and (not isinstance(e['pending'], str) or not e['pending']):
                raise BadSpec('%s: %r: pending is a text' % (key, e))
            if 'room' in e:
                name = e['room']
                if not isinstance(name, str) or not ROOM.match(name):
                    raise BadSpec('%s: %r: not a room name' % (key, name))
                rooms.append(name)
                what = ('room', name)
            else:
                group = e['group']
                if type(group) is not int or not 0 <= group <= 32767:
                    raise BadSpec('%s: %r: a group is 0 to 32767' % (key, group))
                groups.append(group)
                what = ('group', group)
            if what in seen:
                raise BadSpec('%s %r is in %s and %s' % (what[0], what[1], seen[what], key))
            seen[what] = key
        kinds[key] = (rooms, groups)
    return raw, spec, kinds
