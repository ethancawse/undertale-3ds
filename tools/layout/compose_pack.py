"""The composer's pack from a format 2 scene spec (declaration format 2, revision 3),
schema 4 (composer ABI 5: compose_phases.py holds its phases, predicates, value probes and holds).

build_scenes.py --compose-out calls build(). The layouts are engine/src/compose/compose_pack.h's; the composer
(engine/src/compose/compose.c) checks every byte of what this writes before it uses any of it.

Everything a draw needs at run time is worked out here: names become indices, a child takes its parent's rule, an
object's resolvers are put in their one order (the scene's own, the every-room row's, then its entry class), and each
observer is checked against the placements its contributors can get and against every piece that could land on the
rows it reads. Nothing here reads the game beyond its names.
"""
import collections
import copy
import functools
import hashlib
import json
import math
import os
import re
import struct

import compose_code
import compose_native_timing
import compose_phases
import compose_texels
from compose_phases import CH_REST, CH_LANDED, CH_GROUP, CH_GATED, CH_LANDS, CH_PROBE, CH_RAMP_SHIFT

MAGIC, SCHEMA = 0x50435444, 4    # COMPOSE_PACK_MAGIC ("DTCP"), COMPOSE_PACK_SCHEMA
LAYOUT_REV = 19                  # COMPOSE_LAYOUT_REV (compose.h)
ANY, NONE = 0xFFFF, 0xFF         # COMPOSE_PACK_ANY, COMPOSE_PACK_NONE
ENTRY_GROUP, ENTRY_NAME = 0xFFFE, 'entry'   # COMPOSE_PACK_ENTRY, and the word a declaration's "group" names it by
ENTRY_BELOW_GROUP, ENTRY_BELOW_NAME = 0xFFFD, 'entry_below'   # COMPOSE_PACK_ENTRY_BELOW (the game below; entryall D6-a)
GENERIC = {ENTRY_GROUP: ENTRY_NAME, ENTRY_BELOW_GROUP: ENTRY_BELOW_NAME}   # the generic entry's rows, by group
GENERIC_NAMES = set(GENERIC.values())


def generic_name(group):
    """Whether a declaration's "group" is a word of the generic entry's rows (GENERIC)."""
    return isinstance(group, str) and group in GENERIC_NAMES


PROBE_VERSION = 1
HEADER17 = struct.Struct('<6IQ6II2H')
HEADER = struct.Struct(HEADER17.format + 'I')  # 64-byte prefix, then mandatory LE32 features3
CREATE = struct.Struct('<4H')         # ComposePackCreate, 8 B
DRAW = struct.Struct('<2I2H')         # ComposePackDraw, 12 B
CREATE_AT = struct.Struct('<2I4H')    # ComposePackCreateAt, 16 B: code, at, object, site, flags, reserved
EXTENT = struct.Struct('<4H')         # ComposePackExtent, 8 B: object, left, right, below
DIR = struct.Struct('<2H2I')          # ComposePackDir, 12 B
SCENE = struct.Struct('<2H4B4h4B4B2BH2HH2B2I')  # ComposePackScene, 44 B
PROBE = struct.Struct('<2BH24s4Bf2BHi')   # ComposePackProbe, 44 B
ROW = struct.Struct('<h3BB2x')        # ComposePackRow, 8 B
TEMPLATE = struct.Struct('<4Bh2b4B2h2b2hH')  # ComposePackTemplate, 24 B
PLACEMENT = struct.Struct('<H2B')     # ComposePackPlacement, 4 B
RESOLVER_RAW = struct.Struct('<2I4B4B4Bf4BI')  # ComposePackResolver, 32 B, as the file has it
KEY_EVENT, KEY_CALL, KEY_SPRITE, KEY_NO_SPRITE, KNOWN_ANY = 0xFF, 0xFF00, 0xFFFF0000, 0xFFFF, 0x0E


class Resolver:
    """ComposePackResolver in the builder's own fields: (kind, event, flags, when, sprite, place x 4, at, past, slack,
    ends x 4, bounds, two, call, extend, texels). The file has which draws a row is for as a key and a mask the
    composer compares once a draw (compose_pack.h, ComposePackResolver.key), and the bounds it takes as a bit set;
    both are written here from the fields, so the console decodes nothing: an event that is not 0xFF, the call of a
    row with R_CALL and the sprite of a row with R_SPRITE are in the key under their masks, and nothing else is."""
    size = RESOLVER_RAW.size

    @staticmethod
    def raw(kind, event, flags, when, sprite, p0, p1, p2, p3, at, past, slack, e0, e1, e2, e3, bounds, two, call, extend, texels):
        key = mask = 0
        if event != 0xFF:
            key, mask = key | event, mask | KEY_EVENT
        if flags & R_CALL:
            key, mask = key | call << 8, mask | KEY_CALL
        if flags & R_SPRITE:
            if not 0 <= sprite < KEY_NO_SPRITE:
                raise ValueError('sprite %r: a row names a sprite from 0 to %d' % (sprite, KEY_NO_SPRITE - 1))
            key, mask = key | sprite << 16, mask | KEY_SPRITE
        known = KNOWN_ANY if bounds == 0 else 1 << bounds & 0xFF
        return (key, mask, kind, flags, when, known, p0, p1, p2, p3, at, past, two, extend, slack, e0, e1, e2, e3, texels)

    def pack(self, *fields):
        return RESOLVER_RAW.pack(*self.raw(*fields))

    def pack_into(self, data, at, *fields):
        RESOLVER_RAW.pack_into(data, at, *self.raw(*fields))

    def unpack_from(self, data, at=0):
        key, mask, kind, flags, when, known, p0, p1, p2, p3, at_, past, two, extend, slack, e0, e1, e2, e3, texels = RESOLVER_RAW.unpack_from(data, at)
        bounds = {KNOWN_ANY: 0, 2: 1, 4: 2, 8: 3}.get(known, 0xFF)
        return (kind, key & 0xFF if mask & KEY_EVENT else 0xFF, flags, when, key >> 16 if mask & KEY_SPRITE else -1, p0, p1, p2, p3, at_, past,
                slack, e0, e1, e2, e3, bounds, two, key >> 8 & 0xFF if mask & KEY_CALL else 0, extend, texels)


RESOLVER = Resolver()
OBSERVER = struct.Struct('<H2B2h')    # ComposePackObserver, 8 B
OBSERVER_WHEN = struct.Struct('<2BH')  # ComposePackObserverWhen, 4 B
OBJECT = struct.Struct('<2H')         # ComposePackObject, 4 B
SIZES = {'header': HEADER.size, 'dir': DIR.size, 'scene': SCENE.size, 'probe': PROBE.size, 'row': ROW.size,
         'template': TEMPLATE.size, 'placement': PLACEMENT.size, 'resolver': RESOLVER.size, 'observer': OBSERVER.size,
         'observer_when': OBSERVER_WHEN.size, 'object': OBJECT.size}
SIZES.update(compose_phases.SIZES)

# compose.h's bounds
MAX_PIECES, MAX_CHAIN, MAX_PROBES, MAX_CLIPS, MAX_PLACEMENTS, MAX_FRAME_PIECES = 6, 6, 64, 32, 32, 64
MAX_RESOLVERS, MAX_OBSERVERS, MAX_OBJECTS, MAX_TWO, MAX_TEMPLATES = 255, 8, 8192, 8, 96
MAX_LATCHED, MAX_ROWS = 4, 16
MAX_MAPS = 32  # compose_pack.h COMPOSE_MAX_MAPS: a frame's sampling maps, a bit each of a uint32 `maps` word
ROWS, STANDARD_BAND, STANDARD_LIFT, STANDARD_LINE, STANDARD_SEAM = 240, 125, 40, 125, 196
LIFT_DEFAULT = 0xFF                   # CTR_LAYOUT_LIFT_DEFAULT in the legacy scene

SCENE_SPLIT, SCENE_CONFLICT, SCENE_UNIFORM, SCENE_TALL, SCENE_BOUNDED, SCENE_TOUCH_WHOLE = 1, 2, 4, 8, 16, 32
SCENE_PLANE_DX = 64
SCENE_MARGIN = 128
GROUP_GLOBAL = 'battlegroup'          # the global a scene's group is the value of (z_roomplan.c rpBattleVar)
PANELS = {'top': 0, 'bottom': 1}
PANEL_EACH, PANEL_GAME = 0xFE, 0xFF   # COMPOSE_TEMPLATE_EACH, COMPOSE_TEMPLATE_GAME
OP_TRANSLATE, OP_FILL = 0, 1
TWO_TOP_ALWAYS, TWO_TOP_LANDED, TWO_TOP_NEVER, TWO_PC_ROWS = range(4)   # COMPOSE_TWO_TOP_*, COMPOSE_TWO_PC_ROWS
TEXELS_ANY, MAX_FILL_SPRITES = 0xFFFF, 8   # COMPOSE_TEXELS_ANY; the rows made for one resolver's own sprites
GEOM_WHOLE, GEOM_INTERSECT = 0, 1
T_ROWS, T_ROWS_PROBE, T_CUT = 1, 2, 4
T_RIDE, T_TOP_ONLY, T_NOT_TOP, T_AFTER = 8, 16, 32, 64   # COMPOSE_TEMPLATE_*: the one-panel place's
VIEW_LESS_MOST = 32768                # a view term's `less`: within 2^15 either way (compose.c viewTermProbe)
T_PROBE_LESS = 128                    # COMPOSE_TEMPLATE_PROBE_LESS: the offset is less the probe's rows
T2_PANEL_WIDE = 1                     # COMPOSE_TEMPLATE_PANEL_WIDE (Template.flags2): clipped to the panel's whole width
T2_REPEAT = 2                         # COMPOSE_TEMPLATE_REPEAT (Template.flags2, | P << 8): the call repeats at a period P
T2_OPEN_LIVE = 4                      # COMPOSE_TEMPLATE_OPEN_LIVE: opened above PC row 0, shown while its live cut is past 0
T2_SEAM_MIRROR = 8                    # COMPOSE_TEMPLATE_SEAM_MIRROR: PC y maps to its panel's y = 240 - y (either panel)
REPEAT_LEAST, REPEAT_MOST = 8, 255    # COMPOSE_REPEAT_LEAST; P is the high byte of flags2
T2_REPEAT_ONCE = 16                   # COMPOSE_TEMPLATE_REPEAT_ONCE: with T2_REPEAT, the "down once" mode (bottom panel)
ONCE_BASE_ROW = ROWS                  # the "down once" base's first PC row (compose_cull.h Compose_repeatDraws: 240)
T2_REPEAT_P8 = 32                     # COMPOSE_TEMPLATE_REPEAT_P8: the "down once" period's ninth bit
REPEAT_ONCE_MOST = 511                # COMPOSE_REPEAT_ONCE_MOST
REPEAT_INDEX_MOST = 127               # COMPOSE_REPEAT_INDEX_MOST: a copy's index k is a signed byte (repeat_reach)
T_SIDES = T_TOP_ONLY | T_NOT_TOP
KINDS = ('fixed', 'instance_row', 'call_bounds', 'cover', 'two_endpoint', 'pieces')
FIXED, INSTANCE_ROW, CALL_BOUNDS, COVER, TWO_ENDPOINT, PIECES = range(6)
R_SPRITE, R_WHEN, R_WHEN_NOT, R_CALL, R_STRADDLE, R_NODE, R_AT_LINE, R_PAST_LINE = 1, 2, 4, 8, 16, 32, 64, 128
R_FILTERS = R_SPRITE | R_WHEN | R_WHEN_NOT | R_CALL | R_NODE  # the flags that let a draw pass a row by
CUT_OPEN_LOW, CUT_OPEN_HIGH = -32768, 32767  # COMPOSE_CUT_OPEN_*
TOUCH_OFF = 0xFE                      # COMPOSE_TOUCH_OFF
VERTICAL = ('y', 'ystart', 'yprevious')  # the anchors a row or an endpoint can be read from
EVENTS = {'draw': 0, 'draw_gui': 1, 'other': 2, 'any': 0xFF}  # COMPOSE_EVENT_*; includes visuals outside a VM Draw event
CALLS = {'sprite': 0, 'text': 1, 'rect': 2, 'primitive': 3, 'tiled': 4, 'surface': 5}  # COMPOSE_CALL_* (a clear is never placed)
BOUNDS = {'unknown': 0, 'actual': 1, 'first_corner': 2, 'tiled_proxy': 3}
ANCHORS = {'x': 0, 'y': 1, 'xstart': 2, 'ystart': 3, 'xprevious': 4, 'yprevious': 5, 'hspeed': 6, 'vspeed': 7,
           'alarm': 8, 'visible': 9, 'image_alpha': 10, 'image_index': 11}
QUAD_NEAR = 16                        # COMPOSE_QUAD_NEAR
LATCH = {'x': ('xprevious', 'hspeed'), 'y': ('yprevious', 'vspeed')}  # a latched anchor's two sources
PROBE_NAMED, PROBE_INSTANCE, PROBE_COUNT, PROBE_LATCHED = 0, 1, 2, 3
P_SAMPLE = compose_phases.P_SAMPLE
FEATURE_OBSERVERS, FEATURE_INSTANCE_PROBES, FEATURE_TALL = 0x40, 0x80, 0x100
FEATURE_COUNT_PROBES, FEATURE_CALL, FEATURE_LATCHED_PROBES, FEATURE_LIVE_ROWS = 0x200, 0x400, 0x800, 0x1000
FEATURE_PHASES, FEATURE_ALPHA, FEATURE_GROUP, FEATURE_HOLDS = 0x2000, 0x4000, 0x8000, 0x10000
FEATURE_VALUE_PROBES, FEATURE_STAGES, FEATURE_LIVE_LINE, FEATURE_TRACK = 0x20000, 0x40000, 0x80000, 0x100000
FEATURE_DRAW_SITES, FEATURE_SITE_SET, FEATURE_DRAWN_EXTENTS, FEATURE_TOUCH_WHOLE = 0x200000, 0x400000, 0x800000, 0x1000000
FEATURE_BOTTOM_AS_IS = 0x2000000      # the every-room row's bottom_edge "as_is" (layout revision 17 (a)): bottom_edge()
FEATURE_HAZARD_ANSWERS = 0x4000000    # the hazard answers after the extent rows (layout revision 17 (c)): hazard_answers()
FEATURE_PANEL_WIDE = 0x8000000        # a template clipped to its panel's whole width (layout revision 17 (d)): Scene.cut
FEATURE_COVER_READ = 0x10000000       # a declared observer in a scene with a cover row whose `then` is a fill (17 (e))
FEATURE_MOVING_READ = 0x20000000      # a declared observer whose plane moves with the lift probe (17 (f))
FEATURE_TOP_AS_IS = 0x40000000        # as_is draws past PC's edge at the top too, and an effect at both (rev 18 edges)
FEATURE_REPEAT = 0x80000000           # a template that repeats its call at a period (rev 19): Scene.cut "repeat"
# The every-room row's "bottom_edge": "as_is", no draw
# is ended at PC row 240 (Scene.end_at_240 is not run, and the composer cuts no two_endpoint piece there: the pack's
# FEATURE_BOTTOM_AS_IS); "end_at_240", or no key, the step as it was (a pack without the key is the one before it).
# Under "as_is" a draw goes past PC's edge at the top as well, and an effect at both: no non-hazard piece is cut at
# PC row 0 or 240 by the builder's class rule (Scene.open_top; an effect's class cut is not made). Hazards keep the
# bullet rule at the top (from above never on top, rising ones continue) and are as they were at the bottom. The pack
# says so with FEATURE_TOP_AS_IS beside FEATURE_BOTTOM_AS_IS.
#
BOTTOM_EDGE = ('end_at_240', 'as_is')
EXTENT_KEYS, EXTENT_MOST = ('left', 'right', 'below'), 1024   # drawn_extents: room units past the sprite's box
PACK_FIXTURE = 1                      # COMPOSE_PACK_FIXTURE
# Which call created an instance (COMPOSE_PACK_CREATE_AT; create_ats): the ComposePackCreateAt rows after the generic
# entry's rooms. A raw bit of the low half (the high half's 0x4000 is LINGER_BELOW); no other low bit is known, and
# every reader refuses one. A pack without such a row is byte for byte as before.
PACK_CREATE_AT = 2
# The header's flags word: the pack's own flags in the low half, the second features word in the high half
# (COMPOSE_FEATURES2_SHIFT; the first word is full since rev 19's FEATURE_REPEAT). A pack with none of its features
# writes 0 there. In the builder a second-word feature is the bit 32 places up in a scene's features (FEATURE2), and
# the header write moves it to the flags word.
FEATURES2_SHIFT, FEATURES2_KNOWN = 16, 8191 | 8192 | 16384 | 32768   # bits 0-12 through ENTRY_ROOMS 4096 (r15), 13 attackshift's LINGER_STEP, 14 g140fade's LINGER_BELOW, 15 risercut's LINGER_LAW
FEATURE2 = 32
FEATURE2_PLANE_DX = 2 << FEATURE2     # scene-local horizontal offsets, one signed int16 per template
FEATURE2_MARGIN = 4 << FEATURE2       # the band's placement and the margin selectors before each chain
FEATURE2_EXCURSION = 8 << FEATURE2
FEATURE2_COMPOSE_WHILE = 16 << FEATURE2
FEATURE2_SEAM_MIRROR = 32 << FEATURE2
PROBE_COMPOSE_WHILE = 4  # pack-only bit in the sample byte
# m0aread2's two bits (16 and 32 on its own line) follow probeadmit's, which rcjoin carried first.
FEATURE2_RUNTIME_CONTRIBUTORS = 64 << FEATURE2
FEATURE2_OPAQUE_READ_TEXELS = 128 << FEATURE2
FEATURE2_OBSERVER_WHEN = 256 << FEATURE2   # an observer whose plane follows a probe: the scene blob's `whens`
FEATURE2_REPEAT_ONCE = 512 << FEATURE2     # a REPEAT template in the "down once" mode (T2_REPEAT_ONCE)
FEATURE2_TWO_MAP_READ = 1024 << FEATURE2   # a two-map read (OBS_FIRST/OBS_SECOND slots)
# The row (ANY, ENTRY_BELOW_GROUP) has a blob, every template on the bottom panel (COMPOSE_FEATURE2_ENTRY_BELOW): the
# composed form that needs the game's panel alone.
#
FEATURE2_ENTRY_BELOW = 2048 << FEATURE2
# The generic entry's rooms (COMPOSE_FEATURE2_ENTRY_ROOMS; entry_rooms): 256 on entryall's own line, 4096 on r15
# (256, 512 are omegasplit's there, 1024 undynebottom's, 2048 ENTRY_BELOW).
FEATURE2_ENTRY_ROOMS = 4096 << FEATURE2
# (8192: r15 holds 256 to 4096, compose_pack.h)
FEATURE2_LINGER_STEP = 8192 << FEATURE2  # COMPOSE_FEATURE2_LINGER_STEP: a row with EXTEND_LINGER_STEP ("at_step")
FEATURE2_LINGER_BELOW = 16384 << FEATURE2  # COMPOSE_FEATURE2_LINGER_BELOW: a row with EXTEND_LINGER_BELOW ("past_row_240")
# Per-scene Top projection: after the optional entry-room bitmap and CREATE_AT section, before the first body.
ENTRY = struct.Struct('<3H4BH3f')     # ComposePackEntry, 24 B
ENTRY_MODES = {'A': 1, 'A3': 2}       # COMPOSE_ENTRY_A, COMPOSE_ENTRY_A3
ENTRY_EXITS = {'fixed': 0, 'half': 1}  # COMPOSE_ENTRY_EXIT_FIXED, COMPOSE_ENTRY_EXIT_HALF
ENTRY_ROWS_MOST = 64                  # COMPOSE_ENTRY_ROWS_MOST
# The yellow SOUL's shot (Steam 1.08 bytecode): vspeed -16 at its creation, its Step destroys it at
# y < 0 before the motion pass and then adds -0.2. The A3 rejoin is bounded by that native reach minus the
# object's shot-test y2 offset. An extended shot instead meets the projected copy (Compose_entrantTop).
SHOT_TOP_MOST = -21.2
ENTRANT_KEYS = {'id', 'objects', 'mode', 'scope', 'steps', 'ink', 'shot_y2', 'reach', 'exit', 'exit_dy', 'top_extent', 'case',
                'ruling'}
CREATE_AT_CAPTION = 1                 # COMPOSE_CREATE_AT_CAPTION: the row's site object is a free-standing caption's writer
# The events a "created_at" can name, as (type, subtype): a creator's Create, Step and Draw (their own code)
CREATE_AT_EVENTS = {'create': (0, 0), 'step': (3, 0), 'draw': (8, 0)}
# COMPOSE_FEATURE2_LINGER_LAW: a row with EXTEND_LINGER_LAW ("linger_law"; 16384 is g140fade's LINGER_BELOW)
FEATURE2_LINGER_LAW = 32768 << FEATURE2
FEATURE3_SHIFT = 48                   # in the writer's accumulated features, above the 16-bit features2
FEATURE3_NATIVE_STRIKE = 0x00000001   # on the wire
FEATURE3_ENTRY_PROJECT = 0x00000002   # a count and that many ENTRY rows
FEATURE3_PROBE_ALPHA = 0x00000004     # COMPOSE_FEATURE3_PROBE_ALPHA: RAMP probes and templates on the probe channel
FIXED_NATIVE_STRIKE = 1               # COMPOSE_FIXED_NATIVE_STRIKE, in a FIXED row's `two` byte
OPAQUE_READ_ITEM_MAX = 64
OBS_RUNTIME_CONTRIBUTORS, OBS_WHEN, OBS_NO_DEFAULT, OBS_STEP = 1, 2, 4, 8  # ComposePackObserver.flags
OBS_FIRST, OBS_SECOND = 16, 32  # ComposePackObserver.flags of a two-map read's slots (2, 4 on undynebottom's own line)
MOTION_KIND = {'sprite': 1, 'line': 2, 'skull': 3, 'instance': 4}  # COMPOSE_MOTION_*
MOTION_SOURCES = {'continue': ('sprite', 'instance'), 'excursion': ('sprite', 'instance'),
                  'rewind': ('sprite', 'instance'), 'line': ('line',)}
# Criteria that keep the row's own class answer: no travel record, no PC row-0 cut ("blaster": the landing gate alone).
#
AUTHORED_DIRECTION = {'stream', 'pre_ex', 'fixed', 'star', 'ring', 'arena_only', 'column', 'hg', 'blaster'}
# The most rows a port probe that moves a plane can give (row0open, probe_at_row0): compose_port_probes.c's finale rows,
# scene clamped to [0, 53], front at most scene, speechRows at most its anchor (front or scene) or -25/-50.
PORT_PROBE_MOST = {'fin_scene': 53, 'fin_front': 53, 'fin_speech_rows': 53}
FEATURE2_OPEN_LIVE = 1 << FEATURE2    # COMPOSE_FEATURE2_OPEN_LIVE: template flags2 T2_OPEN_LIVE
EXTEND_LINGER = 0x80                  # COMPOSE_EXTEND_LINGER
EXTEND_RETAIN = 0x40                  # COMPOSE_EXTEND_RETAIN: the row's last draw is kept for a named fill
EXTEND_LINGER_STEP = 0x20             # COMPOSE_EXTEND_LINGER_STEP: with EXTEND_LINGER, "linger": "at_step"
EXTEND_LINGER_BELOW = 0x10            # COMPOSE_EXTEND_LINGER_BELOW: with EXTEND_LINGER, "linger": "past_row_240"
EXTEND_LINGER_LAW = 0x08              # COMPOSE_EXTEND_LINGER_LAW: with EXTEND_LINGER, "linger_law" (its numbers at toProbe)
EXTEND_GEOMETRY = 0x07                # COMPOSE_EXTEND_GEOMETRY: the bits that are an extend mode (compose_phases.EXTENDS)
# "linger_law": the keys of a lingering row's stock law, each a number the objects' own code gives (Scene._linger_law)
LAW_KEYS = ('turn', 'speed', 'scale')
# What moves an instance or scales its picture besides a law's own stores: a store of one of these, or a call of one
# of LAW_MOVERS, in any event an instance of a law's object runs (Create aside), and the law is not its motion.
LAW_VARS = {'x', 'y', 'direction', 'speed', 'hspeed', 'vspeed', 'friction', 'gravity', 'gravity_direction', 'path_index',
            'path_position', 'path_speed', 'image_xscale', 'image_yscale', 'image_angle', 'sprite_index'}
LAW_MOVERS = {'motion_set', 'motion_add', 'move_towards_point', 'move_snap', 'move_wrap', 'move_bounce_solid',
              'move_bounce_all', 'move_contact_solid', 'move_contact_all', 'move_outside_solid', 'move_outside_all',
              'move_random', 'path_start', 'path_end', 'mp_linear_step', 'mp_potential_step'}
# The forms of a kept last draw (COMPOSE_RETAIN_*: the row's fromProbe; its toProbe is the fill's row). "extend" says
# one on a fixed row, with "fill" the id of the scene's cover whose `then` is the fill it goes under.
RETAIN_FORMS = {'last_draw_under_fill': 1}
# The objects a resolver may declare "extend" for, each with its battle group and its form. Such a
# row's pieces keep the rows past PC's image (Scene.end_at_240), so the declaration alone is not enough:
# another object, another form, or a listed object and form in another group's scene (or a room's), is refused.
# An entry is for one fight. EXTEND_RULED is what the builder reads (a test adds its own made-up triples to it).
EXTEND_RULINGS = {
    (255, 'obj_roundedge', 'reflect'): "G255's background effect continues from the first screen "
                                  "onto the second screen",
    (256, 'obj_lastbeam', 'panel_bottom'): "G256's beam A is one unbroken beam drawn as a single stretched "
                                      "triangle",
    (57, 'obj_growheart', 'mirror_left'): "G57's growing yellow flash mirrors about the Split SOUL's visible centre",
    (94, 'obj_blconwideslave', 'last_draw_under_fill'): "NEO's defeat dialogue box fades with him "
                                      "and does not reappear",
    # A lingering copy past PC row 240 ("linger": "past_row_240") is listed the same way, per fight and object: the
    # game deletes So Sorry's papers at PC row 240, and the copy keeps each falling on Bottom until it leaves the panel.
    (140, 'obj_sorry_trashball', 'past_row_240'): "keep the paper lift with the box, but make it fall of the "
                                      "screen properly",
    # The friends finale's trap lifts the ring 30 rows; the game deletes a petal leaving PC row
    # 240, and the copy carries it on down the bottom panel's last 30 rows.
    (100, 'obj_spinbullet_friendscene', 'past_row_240'): "the small battle box was moved upwards, so we need to "
                                      "extend the decay rates of the bottom facing petal projectiles so that they "
                                      "go off screen",
}
EXTEND_RULED = dict(EXTEND_RULINGS)
HINGE_MOST = 160                      # ComposeCapabilities.hingeRows: a caller's hinge is 0 to this many rows
GROUP_ABOVE_MOST = 64                 # COMPOSE_GROUP_ABOVE_MOST: PC rows above row 0 the group target can hold
LIFT_ROWS = 240                       # COMPOSE_LIFT_ROWS: an arena's lift is 0..LIFT_ROWS, in the tall space from -LIFT_ROWS
LINGER_MAX = 128                      # COMPOSE_LINGER_MAX: the lingering copies a caller's pool holds
OUTSIDE_ROOM, DRAW_EVENTS = (7, 0), 8  # the Outside Room event; the type of every Draw event
STEP_EVENT = (3, 0)                   # the (normal) Step event: where a "linger": "at_step" object destroys itself
# The lingering words: the event a copy is taken at, by the word (ctr_m0b_rule.h m0bRuleLinger), and the extend bits
# the row gets: "to_panel_edge" EXTEND_LINGER alone; "at_step" adds EXTEND_LINGER_STEP (for G80's
# landed shots); "past_row_240" adds EXTEND_LINGER_BELOW (G140's papers: the copy goes on below PC row 240, on the
# bottom panel, whole). The pack encodes the choice per row, so the console has no key to query.
LINGER_AT = {'to_panel_edge': (OUTSIDE_ROOM, 'an Outside Room event', EXTEND_LINGER),
             'at_step': (STEP_EVENT, 'its Step event', EXTEND_LINGER | EXTEND_LINGER_STEP),
             'past_row_240': (OUTSIDE_ROOM, 'an Outside Room event', EXTEND_LINGER | EXTEND_LINGER_BELOW)}
LEGACY_CLASSES = ('top', 'bottom', 'by_row', 'both', 'by_call', 'cover', 'original')  # build_scenes.CLASSES
SOUL, FLOOR = 8, 0x100                # build_scenes.SOUL, build_scenes.FLOOR
BOX_TOP = ('obj_uborder', 'y')        # the legacy cut's live row: the box's top border (z_battlesplit.c bsCut17)

COMPOSE_KEYS = {'probes', 'top_row', 'line', 'seam', 'arena', 'planes', 'default', 'resolvers', 'observers', 'hazards',
                'replaces_mode', 'touch', 'reads', 'follow', 'values', 'switches', 'phases', 'close_seam', 'classes', 'play',
                'touch_whole', 'compose_while', 'opaque_read_sprites', 'entrants'}
PLAY_FILES = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'play')   # <game>-play.json: the declared play changes
RESOLVER_KEYS = {'id', 'objects', 'sprite', 'event', 'call', 'when', 'bounds', 'kind', 'place', 'at', 'then', 'else',
                 'unknown', 'past', 'straddle', 'slack', 'from', 'to', 'before', 'pieces', 'copy', 'extend', 'phase', 'switch',
                 'class', 'case', 'top_copy', 'ruling', 'above_row0', 'linger', 'created_by', 'linger_most', 'site',
                 'drawn_extents', 'yield', 'fill', 'created_at', 'caption', 'chain', 'hazard_top', 'linger_law',
                 'exact_objects', 'native_continue', 'alpha'}
KIND_KEYS = {'fixed': {'place', 'copy', 'fill', 'hazard_top', 'native_continue', 'alpha'}, 'instance_row': {'at', 'then', 'else'},
             'call_bounds': {'at', 'then', 'else', 'unknown', 'past', 'straddle', 'alpha'}, 'cover': {'slack', 'then', 'else'},
             'two_endpoint': {'from', 'to', 'before', 'chain'}, 'pieces': {'pieces'}}
COMMON_KEYS = {'id', 'objects', 'sprite', 'event', 'call', 'when', 'bounds', 'kind', 'extend', 'phase', 'switch', 'class', 'case',
               'top_copy', 'ruling', 'above_row0', 'linger', 'created_by', 'linger_most', 'site', 'drawn_extents',
               'yield', 'created_at', 'caption', 'linger_law', 'exact_objects'}
CLASS_KEYS = ('class', 'case', 'top_copy', 'ruling', 'above_row0', 'linger')
# The top_copy words of one stream through the stacked column (Scene.variant): "stream" (G81 item 1) and
# "stream_pop_in", whose top piece is its own landing piece (G81 item 3; composer rev 17 (b), COMPOSE_PIECE_SELF).
STREAM_MODES = ('stream', 'stream_pop_in')
BUILTIN_PLANES = ('pc', 'band', 'arena', 'floor', 'hud', 'fill', 'fill_top', 'fill_bottom', 'seam_mirror', 'seam_mirror_top')
NAME = re.compile(r'^[a-z][a-z0-9_]{0,22}$')


def _resolver_objects(lookup, rule, where):
    """Expand the row's child objects for both the create-site table and the scene's resolver chain."""
    objects = rule.get('objects')
    if not isinstance(objects, list) or not objects:
        raise ValueError('%s: needs objects' % where)
    if 'exact_objects' not in rule:
        return set().union(*(lookup.family(name) for name in objects))
    if rule['exact_objects'] is not True or 'created_by' not in rule or {'site', 'created_at'} & rule.keys():
        raise ValueError('%s: exact_objects must be true on a created_by resolver without site or created_at' % where)
    if any(not isinstance(name, str) or not name or '*' in name for name in objects):
        raise ValueError('%s: exact_objects needs concrete object names, not patterns' % where)
    return {lookup.one_object(name) for name in objects}


def added_hazards(where, compose, lookup, hazards=(), contacts=()):
    """A compose part's "hazards": {"add": [objects]}: attacker-side hazards the data's events do not show. An object
    the SOUL's own Collision events name (the box's borders) and no event shows attacking is refused: it is alive the
    whole fight, and a count of the ledger with it in would never come back to 0."""
    h = compose.get('hazards', {}) if isinstance(compose, dict) else None
    if not isinstance(h, dict) or set(h) - {'add'} or not isinstance(h.get('add', []), list):
        raise ValueError('%s: bad hazards %r' % (where, h))
    out = set()
    for name in h.get('add', []):
        family = lookup.family(name)
        stem = name.rstrip('*')
        own = {i for i in family if (lookup.names.objects[i].startswith(stem) if name.endswith('*') else lookup.names.objects[i] == stem)}
        if own & (set(contacts) - set(hazards)):
            raise ValueError('%s: hazards.add %s: the SOUL collides with it and nothing shows it attacking (a wall, not '
                             'a hazard)' % (where, name))
        out |= family
    return out


def binary32(v):
    """v as the pack stores it (a float)."""
    return struct.unpack('<f', struct.pack('<f', v))[0]


class Unresolved(Exception):
    """A name of a scene's compose part the data doesn't have: that scene stays a legacy scene."""


PLAY_FORMAT = 1                    # the play file's "format"
PLAY_RESERVED = (0, 0xFFFFFFFF)    # numbers no play has: no play, and the pack's "no value"
Play = collections.namedtuple('Play', 'id number digest')
# The play number's scheme, hashed with every entry (play_number): 2 reads an entry's operational content
# (play_semantic); 1 read every byte of the entry, its wording too. A number of one scheme is
# never another's: a pack and a play table are built together, by one scheme.
PLAY_NUMBERING = 2
# The annotations, by position (one table for the number and for the release projection,
# tools/release/composed_source.py project_member), each read by no builder for more than its being there:
# - the entry's "ruling" (PLAY_RULING; play_catalog and tools/aot/playchange.py check_declaration: a text, not blank);
# - each never[] site's "why" (playchange reads a never's entry, op, pc, ordinal, read and add);
# - in a scene, and in a pin's "is" (a copy of a scene's value, which playchange compares with the scene) read from
#   the pin's path, the texts at the scene positions PLAY_PIN_ANNOTATIONS: a top-level "classes" or "resolvers" row's
#   class keys "case" and "ruling" (Scene.class_keys: presence and type), a "pieces" resolver's piece "ruling"
#   (Scene.cut), the scene's "reads" witness (presence; copied into the info report alone) and each covered reader's
#   "case" (presence; Scene.__init__), and the every-room row's
#   "balloons" and "bottom_edge" rulings (presence). The same names anywhere else (a switch named "case", a selector,
#   a phase's rows) are read, and published, as declared.
# A class "case" that opens with a case id (PLAY_CASE_ID: "UT.G100.row0-class (...): ...") is its case id: the
# m0rec top edge's actors match it (tools/analysis/m0rec/m0rec.py _ruled_case), and whatever prose follows is
# the annotation, present or not. The projection keeps the id, relabels these texts and drops never[].why, so the
# full declaration and the public one number a play alike. Nothing else is normalized: ids, selectors, pin paths and
# scenes, the other values of "is", "absent", order, room and group, bounds, flight and thresholds are read as
# declared. Every export refuses a projection that changes a number or that a public pin no longer resolves in
# (composed_source.play_declarations and public_plays, from check_release.assemble_export_files).
PLAY_PIN_ANNOTATIONS = frozenset({
    ('compose', 'classes', '[]', 'case'), ('compose', 'classes', '[]', 'ruling'),
    ('compose', 'resolvers', '[]', 'case'), ('compose', 'resolvers', '[]', 'ruling'),
    ('compose', 'resolvers', '[]', 'pieces', '[]', 'ruling'),
    ('compose', 'reads', 'witness'), ('compose', 'reads', 'covered', '[]', 'case'), ('compose', 'balloons', 'ruling'),
    ('compose', 'bottom_edge', 'ruling')})
PLAY_RULING = ('ruling',)          # the entry's own reason text: a position of the play entry, not of a scene
PLAY_CASE_ID = re.compile(r'[A-Z][A-Za-z0-9]*(?:\.[A-Za-z0-9_+-]+)+(?=$|[ :(])')
PLAY_ANNOTATED = 'annotated'       # what play_semantic reads for an annotation that is a text, not blank


def _play_sha256(doc):
    text = json.dumps(doc, sort_keys=True, separators=(',', ':'), ensure_ascii=True, allow_nan=False)
    return hashlib.sha256(text.encode('ascii')).hexdigest()


def play_digest(game, entry):
    """The SHA-256 of the entry exactly as declared, every key and value, with the file's format and game: which
    bytes a build read. A release source archive's rebuild is bound to these (play_number); the number is not."""
    return _play_sha256({'format': PLAY_FORMAT, 'game': game, 'play': entry})


def play_annotation(position, value):
    """What play_semantic reads for a text at an annotation position (PLAY_RULING or one of PLAY_PIN_ANNOTATIONS): a
    class case's case id alone when it opens with one, else PLAY_ANNOTATED; a blank text or another value as it is."""
    if not isinstance(value, str) or not value.strip():
        return value
    found = PLAY_CASE_ID.match(value) if position[-1] == 'case' else None
    return found.group(0) if found else PLAY_ANNOTATED


def scene_texts(node, position, word):
    """node (at a scene position: a tuple of keys, '[]' for a list element) with each text at a PLAY_PIN_ANNOTATIONS
    position replaced by word(position, text); the rest as it is."""
    if isinstance(node, dict):
        return {key: scene_texts(value, position + (key,), word) for key, value in node.items()}
    if isinstance(node, list):
        return [scene_texts(value, position + ('[]',), word) for value in node]
    return word(position, node) if isinstance(node, str) and position in PLAY_PIN_ANNOTATIONS else node


def pin_position(path):
    """A pin's path as a scene position: keys stay, an index or a {"key": value} selector is a list element; None for
    a path of another form (then nothing in its "is" is an annotation)."""
    if not isinstance(path, list):
        return None
    steps = tuple(s if isinstance(s, str) else '[]' for s in path
                  if isinstance(s, str) or (isinstance(s, int) and not isinstance(s, bool)) or isinstance(s, dict))
    return steps if len(steps) == len(path) else None


def play_texts(entry, word):
    """The entry with its annotations replaced by word(position, text): its reason text (PLAY_RULING) and the
    PLAY_PIN_ANNOTATIONS texts of each pin's "is" (scene_texts, from pin_position); its never[] sites lose "why". The
    rest as declared. The number reads it (play_semantic), and the release projection publishes it."""
    out = dict(entry)
    if isinstance(out.get('ruling'), str):
        out['ruling'] = word(PLAY_RULING, out['ruling'])
    if isinstance(out.get('never'), list):
        out['never'] = [{key: value for key, value in site.items() if key != 'why'} if isinstance(site, dict) else site
                        for site in out['never']]
    compose = out.get('compose')
    if isinstance(compose, dict) and isinstance(compose.get('pins'), list):
        out['compose'] = dict(compose, pins=[
            dict(pin, **{'is': scene_texts(pin['is'], pin_position(pin.get('path')), word)})
            if isinstance(pin, dict) and 'is' in pin and pin_position(pin.get('path')) is not None else pin
            for pin in compose['pins']])
    return out


def play_semantic(entry):
    """The entry as the play number reads it: play_texts with play_annotation (a case id alone, else PLAY_ANNOTATED;
    a blank or missing annotation stays as declared, and the builders refuse it). The same for an entry and its
    public projection, and for itself."""
    return play_texts(entry, play_annotation)


@functools.lru_cache(maxsize=1)
def rebuild_play_digests(recipe):
    """The exact entry digests (play_digest) a release source archive's rebuild recipe was published from."""
    with open(recipe, encoding='utf-8') as source:
        digests = json.load(source, object_pairs_hook=_one_key_each).get('play_declarations')
    hex_digest = re.compile(r'[0-9a-f]{64}')
    if (not isinstance(digests, list) or not digests
            or not all(isinstance(d, str) and hex_digest.fullmatch(d) for d in digests) or len(set(digests)) != len(digests)):
        raise ValueError('invalid play declarations in the publish rebuild recipe')
    return frozenset(digests)


def play_semantic_digest(game, entry):
    """The SHA-256 of the entry's operational content (play_semantic), with the file's format and game and
    PLAY_NUMBERING, in one spelling: JSON with sorted keys, no spaces, ASCII."""
    return _play_sha256({'format': PLAY_FORMAT, 'game': game, 'numbering': PLAY_NUMBERING, 'play': play_semantic(entry)})


def play_number(game, entry):
    """(number, digest) of an entry of a game's play file: play_semantic_digest, and its first 32 bits, what the
    console knows the play by (in the play builder's table, and in the pack: ComposePackScene.play). So the number says
    which declared entry, not which name: an entry whose operational content changed under the id it had is another
    number, two ids are two numbers, and rewording an annotation is the same number (so the full declaration and the
    release source archive's projection of it number a play alike). A rebuild from a release source archive
    (CTRPORT_ARCHIVE_REBUILD) refuses an entry whose exact bytes (play_digest) are not the ones published; it never
    changes the number."""
    recipe = os.environ.get('CTRPORT_ARCHIVE_REBUILD')
    if recipe and play_digest(game, entry) not in rebuild_play_digests(recipe):
        raise ValueError('play declaration differs from the publish rebuild recipe; build without rebuild= after edits')
    digest = play_semantic_digest(game, entry)
    return int(digest[:8], 16), digest


def _one_key_each(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise ValueError('it has the key %r twice in one object' % key)
        out[key] = value
    return out


def _no_constant(word):
    raise ValueError('it has %s, which is no number' % word)


def play_catalog(path, game):
    """A game's play file, checked whole: {id: (Play, the entry)}. ValueError with why it is no play file the builder
    takes: not format PLAY_FORMAT, another game's, a key twice in one object, a play without an id, a room and a
    group (a play is one fight's: a group's, or with "group": null the room's own scene, a room that is its one
    fight, as room_floweybattle is) or a reason text (every play change is declared), an id twice, and two plays of one
    number or a play of a reserved one (PLAY_RESERVED). The whole file is checked for a scene that names one play:
    a file with one bad entry is refused whole."""
    with open(path, encoding='utf-8') as f:
        doc = json.load(f, object_pairs_hook=_one_key_each, parse_constant=_no_constant)
    if not isinstance(doc, dict) or isinstance(doc.get('format'), bool) or doc.get('format') != PLAY_FORMAT:
        raise ValueError('it is not format %d' % PLAY_FORMAT)
    if doc.get('game') != game:
        raise ValueError('it is for the game %r' % (doc.get('game'),))
    if not isinstance(doc.get('plays'), list):
        raise ValueError('it has no list of plays')
    out, numbers = {}, {}
    for e in doc['plays']:
        pid = e.get('id') if isinstance(e, dict) else None
        if not isinstance(pid, str) or not pid:
            raise ValueError('a play of it has no id')
        if pid in out:
            raise ValueError('it declares the play %r twice' % pid)
        group = e.get('group', False)
        if (not isinstance(e.get('room'), str) or not e['room'] or isinstance(group, bool) or
                not (group is None or (isinstance(group, int) and group >= 0))):
            raise ValueError('its play %r names no room and group: a play is one fight\'s' % pid)
        if not isinstance(e.get('ruling'), str) or not e['ruling'].strip():
            raise ValueError('its play %r has no ruling: every play change is declared' % pid)
        number, digest = play_number(game, e)
        if number in PLAY_RESERVED:
            raise ValueError('its play %r has the number %#010x, which no play can have' % (pid, number))
        if number in numbers:
            raise ValueError('its plays %r and %r have one number, %#010x' % (numbers[number], pid, number))
        numbers[number] = pid
        out[pid] = (Play(pid, number, digest), e)
    return out


def play_id(where, sc, game, folder=None):
    """A scene's declared play change: "play" in its compose part, the id of an entry of the game's play file
    (tools/layout/play/<game>-play.json, the list of declared play changes: a Split fight that plays unlike PC).
    None without the key; else Play(id, number, digest) of the entry (play_number). Refused: no file, a file the
    builder does not take (play_catalog), an id the file does not have, and an entry of another room or group than
    the scene's, and a scene that is not split (a play change is a Split fight's: Original is PC's game). It is not
    checked here that the play change is built (the play builder checks the other way, that
    its scene names it, and has the same number for the same entry)."""
    c = sc['compose']
    if 'play' not in c:
        return None
    pid = c['play']
    path = os.path.join(folder or PLAY_FILES, '%s-play.json' % game)
    if not isinstance(pid, str) or not pid:
        raise ValueError('%s: bad play %r (the id of a declared play change)' % (where, pid))
    try:
        plays = play_catalog(path, game)
    except OSError as e:
        raise ValueError('%s: play %r: no play changes are declared for %s (%s: %s)'
                         % (where, pid, game, os.path.basename(path), type(e).__name__)) from e
    except (ValueError, TypeError, KeyError, AttributeError) as e:
        raise ValueError('%s: play %r: %s is no play file the builder takes (%s)' % (where, pid, os.path.basename(path), e)) from e
    if pid not in plays:
        raise ValueError('%s: play %r is no declared play change (%s has %s)'
                         % (where, pid, os.path.basename(path), ', '.join(sorted(plays)) or 'none'))
    play, entry = plays[pid]
    if entry['room'] != sc.get('room') or entry['group'] != sc.get('group'):
        raise ValueError('%s: play %r is declared for room %s group %s' % (where, pid, entry['room'], entry['group']))
    if not sc.get('split'):
        raise ValueError('%s: play %r: the scene is not split, and a play change is a Split fight\'s' % (where, pid))
    return play


def fnv1a(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


CHECKSUM_AT = 52   # offsetof(ComposePackHeader, checksum)


def checksum(data):
    """A pack's checksum: FNV-1a of the whole file, the checksum's own four bytes taken as 0 (compose.c, packSum).
    The header is under it since layout revision 13."""
    return fnv1a(bytes(data[:CHECKSUM_AT]) + bytes(4) + bytes(data[CHECKSUM_AT + 4:]))


def pack_scenes(data):
    """[(room, group, stage, play)] of each scene blob in a pack's bytes, in its directory's order: the room's index
    in the game's names, the group (ANY for a room's own scene), ComposePackScene.stage and ComposePackScene.play
    (0: no play change). Offline analysis can inspect retained revisions 17 and 18; the shipping composer
    opens only the current layout. Reject any other layout, missing header or directory, or a row that names the wrong blob."""
    if len(data) < HEADER17.size:
        raise ValueError('%d bytes: no composer pack header' % len(data))
    h = HEADER17.unpack_from(data)
    if h[0] != MAGIC or h[1] & 0xFFFF != SCHEMA:
        raise ValueError('not a composer pack of schema %d (magic %#x, schema %d)' % (SCHEMA, h[0], h[1] & 0xFFFF))
    revision = h[1] >> 16
    if revision == 17:
        directory = HEADER17.size
    elif revision in (18, 19):
        directory = HEADER.size
        if len(data) < directory:
            raise ValueError(f'{len(data)} bytes: missing revision {revision} features3')
        features3, = struct.unpack_from('<I', data, HEADER17.size)
        known = FEATURE3_NATIVE_STRIKE | (FEATURE3_ENTRY_PROJECT | FEATURE3_PROBE_ALPHA if revision == 19 else 0)
        if features3 & ~known:
            raise ValueError('unknown composer features3 %#x' % features3)
    else:
        raise ValueError('a pack of layout revision %d: this reader reads revisions 17, 18 and 19' % revision)
    end = directory + DIR.size * h[11]
    if end > len(data):
        raise ValueError('a directory of %d rows past the pack\'s %d bytes' % (h[11], len(data)))
    out = []
    for i, (room, group, at, size) in enumerate(DIR.iter_unpack(memoryview(data)[directory:end])):
        if not size:
            continue
        if size < SCENE.size or at < end or at + size > len(data):
            raise ValueError('directory row %d: a blob of %d bytes at %d, in a pack of %d' % (i, size, at, len(data)))
        s = SCENE.unpack_from(data, at)
        if (s[0], s[1]) != (room, group):
            raise ValueError('directory row %d: room %d group %d, its blob room %d group %d' % (i, room, group, s[0], s[1]))
        out.append((room, group, s[-3], s[-1]))
    return out


def mend(data):
    """Writes a pack's checksum into its bytes (a bytearray), as pack() works it out: for a test that changes a field
    and means the composer to read the pack past the checksum."""
    struct.pack_into('<I', data, CHECKSUM_AT, checksum(data))


def repeat_reach(t, one_panel=False):
    """A REPEAT piece's reach (compose.c repeatReach, compose_pack.h COMPOSE_REPEAT_INDEX_MOST): the most rows its offset
    on either panel can be from 0 over every lift (LIFT_ROWS either way) and hinge (0 to HINGE_MOST)."""
    # The one-panel glide adds [0, ROWS + hinge] to the lift. The affine offset
    # reaches its extrema at a hinge endpoint and a glide endpoint.
    rides = one_panel and not t.flags & T_NOT_TOP
    return abs(t.dy_lift) * LIFT_ROWS + max(abs(t.dy0 + t.dy_hinge * hinge + t.dy_lift * ride)
                                            for hinge in (0, HINGE_MOST)
                                            for ride in (0, ROWS + hinge if rides else 0))


def repeat_period(flags2):
    """A REPEAT template's period P (compose_pack.h COMPOSE_REPEAT_PERIOD): the high byte, and T2_REPEAT_P8 its ninth bit."""
    return flags2 >> 8 | (flags2 & T2_REPEAT_P8) << 3


def repeat_word(period, once=False):
    """The flags2 of a REPEAT template at `period` (T2_REPEAT | P << 8), in the "down once" mode with `once`
    (T2_REPEAT_ONCE, and P's ninth bit in T2_REPEAT_P8)."""
    if not REPEAT_LEAST <= period <= (REPEAT_ONCE_MOST if once else REPEAT_MOST):
        raise ValueError('a repeat\'s period of %r rows cannot be stored (%d to %d)' % (
            period, REPEAT_LEAST, REPEAT_ONCE_MOST if once else REPEAT_MOST))
    if not once:
        return T2_REPEAT | period << 8
    return T2_REPEAT | T2_REPEAT_ONCE | (T2_REPEAT_P8 if period & 256 else 0) | (period & 255) << 8


def _is_int(v, low, high):
    return isinstance(v, int) and not isinstance(v, bool) and low <= v <= high


# A ComposePackTemplate's fields, in file order (TEMPLATE packs the tuple as it is).
Template = collections.namedtuple('Template', 'panel op geom flags dy0 dy_lift dy_hinge dy_probe cut0_row cut1_row channel '
                                  'y0 y1 y0_lift y1_lift cut0 cut1 flags2')


# The optional scene-local dx table is indexed like the fixed-width wire templates.
PlaneTemplate = collections.namedtuple('PlaneTemplate', (*Template._fields, 'dx'))


def group_top(t):
    """A PC row no copy of the group plane shows a row above, in any frame, or None where its numbers do not bound it
    (compose.c groupPieceTop, the same rule): the greatest of its cut's first row (where that is a number), 0 less its
    offset (an offset with no lift term: the clip's first row is the game rectangle's, 0 or under it, or its own rows'),
    and its rows' first less its offset (rows that move with the lift as its offset does, and with its probe as it does:
    T_ROWS_PROBE, the probe taken less or not). None where its offset moves with the hinge or
    the ride, or with a probe its rows do not follow."""
    tops = []
    if t.flags & T_CUT and t.cut0_row == NONE and t.cut0 != CUT_OPEN_LOW:
        tops.append(t.cut0)
    if not t.dy_hinge and not t.flags & T_RIDE:
        still = t.dy_probe == NONE and not t.flags & (T_ROWS_PROBE | T_PROBE_LESS)
        follows = still or (t.dy_probe != NONE and t.flags & T_ROWS_PROBE)
        if still and not t.dy_lift:
            tops.append(-t.dy0)            # the clip's first row is the game rectangle's, 0 or under it, or its rows'
        if follows and t.flags & T_ROWS and t.y0_lift == t.dy_lift:
            tops.append(t.y0 - t.dy0)      # its rows move with its offset: the same PC rows at every lift and probe value
    return max(tops) if tops else None


def template(panel, op=OP_TRANSLATE, geom=GEOM_WHOLE, flags=0, dy0=0, dy_lift=0, dy_hinge=0, dy_probe=NONE, y0=0, y1=0,
             y0_lift=0, y1_lift=0, channel=0, dx=0):
    return PlaneTemplate(panel, op, geom, flags, dy0, dy_lift, dy_hinge, dy_probe, NONE, NONE, channel, y0, y1, y0_lift, y1_lift, 0, 0, 0, dx)

# The stacked column's top piece: PC row y at top panel row 240 + H - L + y (H the model's hinge rows, L the lift), the
# whole top game rectangle. The arena's bottom piece (dy -L) carried on up through the physical hinge: a stream's top
# piece and every hazard's continuation (Scene._continuation).
COLUMN = template(0, dy0=240, dy_lift=-1, dy_hinge=1)


def group_destination(t, d):
    """Whether d can project every pixel of this group source (compose.c groupDestination)."""
    if ((t.channel ^ d.channel) & (CH_REST | CH_LANDED | CH_GROUP) or
            (t.panel, t.dx, t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe) !=
            (d.panel, d.dx, d.dy0, d.dy_lift, d.dy_hinge, d.dy_probe) or
            (t.flags ^ d.flags) & (T_RIDE | T_PROBE_LESS) or d.flags & ~t.flags & T_SIDES):
        return False
    if d.flags & T_ROWS and (not t.flags & T_ROWS or (t.flags ^ d.flags) & T_ROWS_PROBE or
                             t.y0_lift != d.y0_lift or t.y1_lift != d.y1_lift or t.y0 < d.y0 or t.y1 > d.y1):
        return False
    if not d.flags & T_CUT:
        return True
    if not t.flags & T_CUT or d.flags2 & T2_OPEN_LIVE and not t.flags2 & T2_OPEN_LIVE:
        return False
    lower = d.cut0_row == t.cut0_row if d.cut0_row != NONE else d.cut0 <= (t.cut0 if t.cut0_row == NONE else 0)
    upper = d.cut1_row == t.cut1_row if d.cut1_row != NONE else d.cut1 >= (t.cut1 if t.cut1_row == NONE else ROWS)
    return lower and upper


class Scene:
    """One scene's compose part being built: its probes, planes, placements and resolver rows."""

    def __init__(self, where, sc, names, lookup, hazards=(), contacts=(), room=None, bottom='end_at_240'):
        self.bottom = bottom   # the every-room row's bottom_edge (BOTTOM_EDGE): the landing proof's last PC row
        self.where, self.names, self.lookup, self.hazards = where, names, lookup, set(hazards)
        self.room, self.derived, self.derived_rows = room, {}, {}
        self.once_reads = set()   # (observer id, placement, template, period): reads_through's "down once" exception
        self.group = sc.get('group')   # the battle group the scene is declared for (None: a room's scene)
        self.sets, self.live_rows, self.live_row_ids, self.latched = [], [], {}, 0
        self.attack_values, self.alpha_modes, self.rest_only, self.row_class, self.live_names = {}, {}, {}, {}, set()
        self.attack_turns = {}   # a probe: the counter values of each attack_turn test in it, in the order written
        self.on_word = []        # the author's words the scene is built on that the builder did not check (the info's)
        self.extents = {}        # drawn_extents: {object: (left, right, below)}, room units (the pack's extent rows)
        self.row_yield = set()   # "yield": "entry": every-room rows an object classed by the scene's own entries skips
        self.row_column = set()  # resolver rows whose hazard's Top continuation is the stacked column ("hazard_top")
        self.column_pids = set() # the placements such a row's variant made with the column (Scene.stay drops their lift)
        self.retains = []        # (row, the fill's resolver id, where): rows whose last draw is kept for a fill (retain_fills)
        self.hazard_never = set()   # of those moved, the planes across the hinge that land at no hinge (item 7)
        self.top_opened = {}   # open_top: template index -> the template before it was opened
        self.top_kept_cut = 0  # open_top: templates left cut at PC row 0 that show it in some frame (_open_above)
        self.cut_opened = set()  # open_top: template indices opened from a declared cut at PC row 0 (cut_at_row0)
        self.layer_up_added, self.layer_up_rows = set(), set()   # the placements variant() gave _layer_up's piece, and their rows
        self.hazard_moved, self.hazard_as_placed = set(), set()   # the placements _hazard_place changed, or left
        self.lift_cuts = {}   # a piece cut at the frame's lift (_cut_at_lift): the plane's piece it was cut from
        self.hazard_rows = {'moved': set(), 'as_placed': set(), 'stream': set()}   # and the rows that name them
        self.stream_moved = set()   # the placements a "stream" class's variant() replaced with the stream's pieces
        self.sprite_fills, self.sprite_draws = [], []   # the rows through which a sprite takes a fill; and not
        c = sc['compose']
        if not isinstance(c, dict) or set(c) - COMPOSE_KEYS:
            raise ValueError('%s: bad compose keys %s' % (where, sorted(set(c) - COMPOSE_KEYS) if isinstance(c, dict) else c))
        self.x = compose_phases.Ext(self, c)
        self.hazards |= added_hazards(where, c, lookup, hazards, contacts)
        # A legacy placement mode the composer does not express is refused at admission, unless the compose part says
        # it stands in for exactly that mode (the pictures decide whether it does; the builder only checks the number).
        self.mode = sc.get('mode') or 0
        if 'replaces_mode' in c:
            if not self.mode or c['replaces_mode'] != self.mode or isinstance(c['replaces_mode'], bool):
                raise ValueError('%s: replaces_mode %r is not the scene\'s mode %r' % (where, c['replaces_mode'], self.mode))
            self.mode = 0
        self.band = sc.get('band') or STANDARD_BAND
        if not _is_int(self.band, 1, ROWS):
            raise ValueError('%s: a composed scene\'s band is 1-%d rows, not %r' % (where, ROWS, self.band))
        self.top_row = self._row_key(c, 'top_row', (ROWS - self.band) // 2)
        self.line = STANDARD_LINE if isinstance(c.get('line'), dict) else self._row_key(c, 'line', STANDARD_LINE)
        self.seam = self._row_key(c, 'seam', STANDARD_SEAM)
        self.probes, self._slots = [], {}
        for p in c.get('probes', []):
            self._probe(p)
        if len(self.probes) > MAX_PROBES:
            raise ValueError('%s: more than %d probes' % (where, MAX_PROBES))
        self.end = self._end()
        if isinstance(c.get('line'), dict):
            # A line worked out each frame: the least of rows and probes' rows ({"least": [...]}).
            row, n = self.cut_row(c['line'], 'line')
            if row == NONE:
                self.line = n
            else:
                self.line, self.x.line_row, self.x.used = self.live_rows[row][0], row, True
                self.live_names.add('line')
        self.close = None
        if 'close_seam' in c:
            self._close_seam(c)
        self.lift_varies = 'close_seam' in c or 'phases' in c
        arena = c.get('arena', {})
        if (not isinstance(arena, dict) or set(arena) - {'space', 'lift', 'top_clip', 'hazard_top'} or
                arena.get('space', 'layer') not in ('layer', 'tall') or arena.get('top_clip', 'below_band') not in ('below_band', 'game') or
                arena.get('hazard_top', 'band') not in ('band', 'column')):
            raise ValueError('%s: bad arena %r' % (where, arena))
        self.tall = arena.get('space', 'layer') == 'tall'
        if 'top_clip' in arena and not self.tall:
            raise ValueError('%s: arena top_clip is the tall space\'s' % where)
        self.top_whole = arena.get('top_clip') == 'game'
        # A hazard's Top continuation (Scene._continuation): "band" (every scene's default) or
        # "column", the stacked column through the model's hinge rows. The tall
        # space's alone: a layer arena's landed full-view stay drops the lift from its bottom piece and not from the
        # column's top one (both would show PC rows [0, L - H)), and close_seam is the layer space's. In the layer
        # space a declared riser row takes it alone (a resolver's "hazard_top": "column", add_resolver).
        self.hazard_column = arena.get('hazard_top') == 'column'
        if self.hazard_column and not self.tall:
            raise ValueError('%s: arena hazard_top "column" is the tall space\'s' % where)
        if self.x.one is not None and not (self.tall and self.top_whole):
            raise ValueError('%s: follow.hg is built in the tall space under top_clip "game" (the frame rides up the '
                             'stacked column to the top panel)' % where)
        legacy = sc.get('lift')
        lift = arena.get('lift', STANDARD_LIFT if legacy in (None, LIFT_DEFAULT) else legacy)
        self.lift, self.lift_probe, self.probe_lifts = 0, NONE, None
        lift = self._derived(lift, 'arena.lift')
        if self.close is not None:
            if 'lift' in arena or self.tall:
                raise ValueError('%s: close_seam works the lift out itself, in the layer space' % where)
        elif isinstance(lift, dict):
            self.lift_probe = self._lift_probe(lift)
            self.lift_varies = True
        elif _is_int(lift, -LIFT_ROWS if self.tall else 0, LIFT_ROWS):
            if lift > ROWS - self.top_row:
                raise ValueError('%s: arena lift %d is past 240 - top_row (%d): the rows above the lift are on the top '
                                 'panel at the band place, and it has %d of them' % (where, lift, ROWS - self.top_row,
                                                                                     ROWS - self.top_row))
            self.lift = lift
        else:
            raise ValueError('%s: bad arena lift %r (whole rows from %d to %d: negative only in the tall space)'
                             % (where, lift, -LIFT_ROWS if self.tall else 0, LIFT_ROWS))
        self.layer_lifts = False
        self.planes = self._planes(c.get('planes', {}))
        self.plane_specs = c.get('planes', {})   # as declared: a caption's plane is checked by its dy (_created_at)
        # The neutral band belongs to the panel. A follow may turn the named
        # band into two fading enemy copies after the margin's map is saved.
        self.margin_band = self.planes['band'][0]._replace(y0=0, y0_lift=0)
        self.templates, self.placements, self.placement_ids = [], [], {}
        self.place('pc')    # placement 0: the identity
        self.place('fill')  # placement 1: the fill
        self._enemy()
        self._one_places()
        self.default = self.place(c.get('default', 'band'))
        if self.default == NONE:
            raise ValueError('%s: the default cannot be "next"' % where)
        # The plane a touch on the bottom panel is read through.
        touch = c.get('touch', 'arena')
        if touch == 'arena':
            self.touch = NONE
        elif touch == 'none':
            self.touch = TOUCH_OFF
        else:
            self.touch = self.one_piece(touch, 'touch')
            if self.templates[self.touch].panel != PANELS['bottom']:
                raise ValueError('%s: touch needs a plane on the bottom panel, not %r' % (where, touch))
        self.rows, self.row_ids, self.row_objects, self.twos = [], [], [], 0
        self.class_rows = {}
        self.observer_specs = c.get('observers', [])
        if not isinstance(self.observer_specs, list) or len(self.observer_specs) > MAX_OBSERVERS:
            raise ValueError('%s: bad observers' % where)
        # The record that stands for "the game reads the image nowhere but through the observers", where the
        # builder's own scan of the scene's code cannot say so; and the readers whose reads no panel shows, each with
        # the object that hides its draw and the findings checked by hand on the copies of the game
        # compose_native_timing.COVERED_READ_DATA names (compose_code.covered_read proves the rest).
        # A covered row names its findings itself: a witness, which stands for whatever the scan cannot follow, is
        # never one's.
        reads = c.get('reads', {})
        if (not isinstance(reads, dict) or set(reads) - {'witness', 'covered'} or
                ('witness' in reads and (not isinstance(reads['witness'], str) or not reads['witness'].strip()))):
            raise ValueError('%s: bad reads %r ({"witness": the record that shows no other read, "covered": [...]})'
                             % (where, reads))
        self.witness = reads.get('witness')
        self.covered = reads.get('covered', [])
        if (not isinstance(self.covered, list) or 'covered' in reads and not self.covered or
                not all(isinstance(e, dict) and set(e) == {'reader', 'cover', 'case', 'findings'} and
                        all(isinstance(e[k], str) and e[k].strip() for k in ('reader', 'cover', 'case')) and
                        isinstance(e['findings'], list) and all(isinstance(f, str) and f.strip() for f in e['findings'])
                        for e in self.covered) or
                len({e['reader'] for e in self.covered}) != len(self.covered) or
                self.covered and self.witness is not None):
            raise ValueError('%s: bad covered %r ([{"reader": object, "cover": object, "case": text, "findings": [text]}], '
                             'one per reader, and no witness beside them)' % (where, self.covered))
        if 'phases' in c:
            if 'follow' not in c:
                raise ValueError('%s: phases come with a follow' % where)
            self.x.set_phases(c['phases'])
        elif self.x.enemy is not None:
            raise ValueError('%s: a follow\'s enemy plane needs phases' % where)

    def _close_seam(self, c):
        """{"probe": an instance probe, "min", "max", "gap"}: b = the probe's row held in [min, max]; this frame the
        band is b rows at the top panel's bottom, the line is b and the arena's lift is b - gap."""
        cs = c['close_seam']
        if (not isinstance(cs, dict) or set(cs) != {'probe', 'min', 'max', 'gap'} or not _is_int(cs['max'], 1, ROWS) or
                not _is_int(cs['min'], 0, cs['max']) or not _is_int(cs['gap'], 0, cs['min']) or cs['gap'] > 127 or
                'line' in c or 'top_row' in c):
            raise ValueError('%s: bad close_seam %r (min <= max, gap <= min; it replaces line and top_row)' % (self.where, cs))
        key = (cs['max'], self.live_probe({'probe': cs['probe']}, 'close_seam'), NONE, NONE, cs['min'])
        self.live_row_ids[key] = len(self.live_rows)
        self.live_rows.append(key)
        self.band, self.line, self.top_row, self.close = cs['max'], cs['max'], ROWS - cs['max'], cs
        self.x.line_row = self.x.lift_row = self.live_row_ids[key]
        self.x.lift_gap, self.x.used = cs['gap'], True
        self.live_names.update(('line', 'band'))

    def sample_end(self, name, what):
        """A hold's `before` is read after the frame's Draw, for the coming Step: the probe is the port's own (a
        named probe), sampled there."""
        if not self.has(name):
            raise ValueError('%s: before names no declared probe: %r' % (what, name))
        slot = self.read(name, 'a hold\'s before')
        p = self.probes[slot]
        if p[P_SAMPLE] & compose_phases.SAMPLE_END:
            return
        # A made-up port's named probe is sampled where the hold needs it. The port's own are sampled as its list
        # says, and a value of the game says where it is sampled itself.
        if p[0] != PROBE_NAMED or not getattr(self.names, 'fixture', False):
            raise ValueError('%s: before names %s, which is sampled with the frame: a hold\'s `before` is read after the '
                             'frame\'s Draw, for the coming Step. Declare the probe with "sample": "after_draw" (a press '
                             'probe is)' % (what, name))
        self.probes[slot] = p[:P_SAMPLE] + (p[P_SAMPLE] | compose_phases.SAMPLE_END,) + p[P_SAMPLE + 1:]

    # --- small parsers ---
    def _row_key(self, c, key, default):
        v = c.get(key, default)
        if not _is_int(v, 0, ROWS):
            raise ValueError('%s: bad %s %r' % (self.where, key, v))
        return v

    def row(self, v, what):
        if isinstance(v, str):
            if v == 'line':
                return self.line
            if v == 'band':
                return self.band
            if v == 'seam':
                return self.seam
            if v == 'lift':
                # The frame's lift is no number of the build's: only a cut piece's rows take it (_cut_at_lift).
                raise ValueError('%s: "lift" in %s: the frame\'s lift is a row only as one end of a cut piece\'s rows, '
                                 '{"place": plane, "rows": [null, "lift"]} or {"place": plane, "rows": ["lift", null]}'
                                 % (self.where, what))
        if _is_int(v, 0, ROWS):
            return v
        raise ValueError('%s: bad row %r in %s (0-%d, "line", "band" or "seam")' % (self.where, v, what, ROWS))

    def _add_probe(self, name, kind, anchor=0, obj=0, latch=(0, 0, 0, 0, 0.0), stored=None, sample=0, index_probe=NONE, first=0,
                   index=-1):
        """A probe's tuple is ComposePackProbe's fields in order (compose_phases.P_*)."""
        self._slots[name] = len(self.probes)
        self.probes.append((kind, anchor, obj, (stored or name).encode('ascii')) + tuple(latch) + (sample, index_probe, first, index))
        return len(self.probes) - 1

    # --- a probe by its name ---
    # The names' table (_slots) is read in these and nowhere else (tools/compose/test_review11.py holds the builder
    # to it). What puts a probe's value to use takes its slot with read(): a row, a `when`, a predicate, a lift, a
    # hold's `before`, the scene end. There the read is put to the rules every read answers to: a next_attack is
    # taken at one moment (compose_phases.Ext.one_moment), and a game value read with the frame is one no Draw
    # event writes (Ext.read_direct, for check_writers). slot() is for the builder's own questions of a probe (its
    # kind, where it is sampled) and for a worked-out probe's operands, which register their own reads
    # (Ext._operand and Ext._reads: a test's word and its zero_while are the probe's, not the operand's).
    # A count the pack reads as a truth alone ({"live": [...]}: COUNT_ANY, compose_phases' _live) is no probe by
    # any name. Its number is 1 from a sampler that stops at the first instance and the count from one that goes on,
    # so only the test it was made for reads it, by its slot.
    def _unnamed(self, slot):
        return self.probes[slot][:2] == (PROBE_COUNT, compose_phases.COUNT_ANY)

    def has(self, name):
        """Whether a probe of that name is declared (or made by the builder)."""
        return isinstance(name, str) and name in self._slots and not self._unnamed(self._slots[name])

    def slot(self, name):
        """The slot of the probe of that name, or None. Nothing is read by this: see read()."""
        got = self._slots.get(name) if isinstance(name, str) else None
        return None if got is None or self._unnamed(got) else got

    def read(self, name, what):
        """The slot of the declared probe `name`, for `what`, which puts its value to use."""
        slot = self._slots[name]
        if self._unnamed(slot):
            raise KeyError(name)
        self.x.one_moment(name, what)
        self.x.read_direct(name, slot, what)
        return slot

    def alias(self, name, of):
        """`name` is the probe `of` too."""
        self._slots[name] = self._slots[of]

    def probe_names(self):
        """The declarations' own names, slot by slot (a builder's name where the declaration gave none)."""
        return [min((n for n, at in self._slots.items() if at == i), key=lambda n: (n.startswith('~'), n))
                for i in range(len(self.probes))]

    def _end(self):
        """The slot of the scene's end, or NONE: the probe the declaration names "end" (the format's own name for
        it: nonzero ends the Split for the rest of the interval). It is read each frame as it stands, as a `when`
        is: by read(), so a next_attack is no end, and a game value a Draw event writes is none without the word."""
        if not self.has('end'):
            return NONE
        end = self.read('end', 'the scene end')
        if (self.probes[end][0] not in (PROBE_NAMED, PROBE_COUNT, compose_phases.PROBE_GLOBAL, compose_phases.PROBE_GLATCH,
                                        compose_phases.PROBE_COND) or self.probes[end][P_SAMPLE]):
            raise ValueError('%s: the end probe is a truth of the frame: a named probe, a count, a global, a test or a latch, '
                             'sampled with the frame' % self.where)
        return end

    def _source(self, obj, anchor):
        """The slot of an instance probe a latched probe reads (one per object and anchor; its name is the builder's)."""
        name = '~%s.%d' % (anchor, obj)
        return self.slot(name) if self.has(name) else self._add_probe(name, PROBE_INSTANCE, ANCHORS[anchor], obj)

    def _derive(self, name, d):
        """A derived value: whole rows the builder works out of the data (compose_code.py). It is a number in the pack
        from the first frame on, as an authored one is; it takes no probe slot and the runtime samples nothing."""
        if not isinstance(d, dict):
            raise ValueError('%s: bad derive %r' % (self.where, d))
        if set(d) == {'minus'}:
            if not isinstance(d['minus'], str) or d['minus'] not in self.derived:
                raise ValueError('%s: probe %s: minus names no derived value declared before it: %r' % (self.where, name, d['minus']))
            return -self.derived[d['minus']]
        centre = d.get('centre')
        if (set(d) != {'centre', 'table', 'rest'} or not isinstance(centre, dict) or set(centre) != {'top', 'bottom'} or
                not isinstance(d['table'], str) or not d['table']):
            raise ValueError('%s: bad derive %r ({"centre": {"top": object, "bottom": object}, "table": script, "rest": '
                             'object} or {"minus": name})' % (self.where, d))
        top, bottom, rest = (self.lookup.one_object(n) for n in (centre['top'], centre['bottom'], d['rest']))
        facts = getattr(self.names, 'facts', None)
        if facts is not None and 'gml_Script_' + d['table'] not in facts.code:
            raise Unresolved('script %s' % d['table'])
        try:
            lift, rows = compose_code.centre_lift(facts, self.lookup, self.room, top, bottom, d['table'], rest,
                                                  lambda i: self.names.objects[i])
        except compose_code.Cannot as e:
            raise ValueError('%s: probe %s: the data does not yield it: %s' % (self.where, name, e)) from e
        self.derived_rows[name] = [int(rows[0]), int(rows[1])] if all(r.denominator == 1 for r in rows) else None
        return lift

    def _derived(self, v, what):
        """v, or the number of the derived value it names ({"probe": name})."""
        if isinstance(v, dict) and set(v) == {'probe'} and isinstance(v['probe'], str) and v['probe'] in self.derived:
            return self.derived[v['probe']]
        return v

    def _probe(self, p):
        name = p if isinstance(p, str) else p.get('name') if isinstance(p, dict) else None
        if not isinstance(name, str) or not NAME.match(name) or self.has(name) or name in self.derived:
            raise ValueError('%s: bad or repeated probe name %r' % (self.where, name))
        if name in compose_phases.WORDS:
            # (a predicate reads the word as the format's own, never as a probe: the probe would be read nowhere)
            raise ValueError('%s: probe name %r is a word of the format\'s own (%s): a predicate that names it reads the '
                             'word, not the probe' % (self.where, name, ', '.join(sorted(compose_phases.WORDS))))
        port = compose_phases.PORT_PROBES
        if name in port and not isinstance(p, str) and not (
                p == {'name': name, 'presentation': True} and port[name] & compose_phases.SAMPLE_PRESENTATION):
            raise ValueError("%s: probe %s is the port's own: declare it by its name alone" % (self.where, name))
        named = isinstance(p, str) or set(p) in ({'name', 'presentation'}, {'name', 'sample'})
        if named and name not in port and not getattr(self.names, 'fixture', False):
            # A named probe is a number the port's one probe module computes under that name. Nothing provides any
            # other name, and a scene that waits on it would wait for ever.
            raise ValueError('%s: probe %s: a named probe is the port\'s own state, and the port provides none of that name '
                             '(it provides %s). Declare a value of the game by what it is: {"global"}, {"var", "object"}, '
                             '{"object", "anchor"}, {"count"}, {"test"}, {"latch"}, {"rows"} or {"press"}'
                             % (self.where, name, ', '.join(sorted(port))))
        if isinstance(p, str):
            self._add_probe(name, PROBE_NAMED, sample=port.get(name, 0))
            if port.get(name, 0) & compose_phases.SAMPLE_PRESENTATION:
                self.x.presentation.add(name)
        elif set(p) == {'name', 'derive'}:
            self.derived[name] = self._derive(name, p['derive'])
        elif set(p) - {'sample', 'index'} == {'name', 'object', 'anchor'} and isinstance(p['anchor'], str) and p['anchor'] in ANCHORS:
            # An alarm is one of the instance's twelve: "index" says which.
            if (p['anchor'] == 'alarm') != ('index' in p) or ('index' in p and not _is_int(p['index'], 0, 11)):
                raise ValueError('%s: probe %s: anchor "alarm" takes "index": the alarm\'s number, 0-11 (and no other '
                                 'anchor takes one)' % (self.where, name))
            end = self.x._sample(name, p)
            self._add_probe(name, PROBE_INSTANCE, ANCHORS[p['anchor']], self.lookup.one_object(p['object']),
                            sample=end, index=p.get('index', -1))
            if 'sample' in p and not end:
                self.x.said_step.add(name)   # the author's word that the value after the Step is the one meant
        elif set(p) - {'sample'} == {'name', 'object', 'anchor', 'latch', 'steps'}:
            latch = p['latch']
            # It is worked out with the frame, of its instance's place and speed after the Step. The word says those
            # are the ones meant where a Draw event stores one of them (Ext.read_direct).
            if p.get('sample', 'after_step') != 'after_step':
                raise ValueError('%s: probe %s: a latched probe is worked out with the frame ("sample": "after_step" says '
                                 'its instance\'s place and speed after the Step are the ones meant)' % (self.where, name))
            if (not isinstance(p['anchor'], str) or p['anchor'] not in LATCH or not isinstance(latch, dict) or
                    set(latch) != {'speed', 'at_least'} or latch['speed'] != LATCH[p['anchor']][1] or
                    isinstance(latch['at_least'], bool) or not isinstance(latch['at_least'], (int, float)) or
                    not 0 < latch['at_least'] <= 65536 or not 0 < binary32(latch['at_least']) <= 65536 or
                    not _is_int(p['steps'], 0, 255)):
                raise ValueError('%s: bad latched probe %r (anchor x with speed hspeed or y with vspeed; at_least over 0 '
                                 'as a 32-bit float, at most 65536; steps 0-255)' % (self.where, p))
            if self.latched >= MAX_LATCHED:
                raise ValueError('%s: more than %d latched probes' % (self.where, MAX_LATCHED))
            obj = self.lookup.one_object(p['object'])
            prev, speed = self._source(obj, LATCH[p['anchor']][0]), self._source(obj, LATCH[p['anchor']][1])
            self._add_probe(name, PROBE_LATCHED, ANCHORS[p['anchor']], obj,
                            (prev, speed, p['steps'], self.latched, binary32(latch['at_least'])))
            self.latched += 1
            if 'sample' in p:
                self.x.said_step.add(name)
        elif set(p) - {'ledger', 'sample'} == {'name', 'count'} and isinstance(p['count'], list) and p.get('ledger', False) in (False, True):
            # The ledger's attackers and every object under one: a child has its parent's Collision events, as a
            # name's family has its children.
            members = set()
            if p.get('ledger'):
                members = {i for i in range(len(self.names.objects)) if self.hazards.intersection(self.lookup.ancestors(i))}
            for n in p['count']:
                members |= self.lookup.family(n)
            if not members and not p.get('ledger'):
                raise ValueError('%s: probe %s counts nothing' % (self.where, name))
            self._add_probe(name, PROBE_COUNT, 0, len(self.sets), sample=self.x._sample(name, p))
            self.sets.extend([len(members)] + sorted(members))
        elif self.x.probe(name, p):
            pass
        else:
            raise ValueError('%s: bad probe %r' % (self.where, p))

    def live_probe(self, v, what):
        """The slot of a probe whose value is a room row this frame, for `what`, which places by it (read())."""
        self.live_slot(v, what)
        return self.read(v['probe'], what)

    def live_slot(self, v, what):
        """The slot of a probe whose value is a room row this frame: an instance's y, ystart or yprevious, or a
        latched y. (An x, or a speed, is no row.) A row places the frame's draws, so the probe is one sampled with
        the frame: one sampled after the Draw has no value then, and the row would be worked out without it.
        (Nothing is read by this: a rows probe takes its borders so, and registers the reads as its own.)"""
        if not isinstance(v, dict) or set(v) != {'probe'} or not self.has(v['probe']):
            raise ValueError('%s: %s names no declared probe: %r' % (self.where, what, v))
        slot = self.slot(v['probe'])
        kind, anchor = self.probes[slot][:2]
        if self.probes[slot][P_SAMPLE] & compose_phases.SAMPLE_END:
            raise ValueError('%s: %s reads probe %s, sampled after the Draw: a row places the frame\'s draws, and the probe '
                             'has no value until they are done. Read a probe sampled with the frame' % (self.where, what, v['probe']))
        if not ((kind == PROBE_INSTANCE and anchor in [ANCHORS[a] for a in VERTICAL]) or
                (kind == PROBE_LATCHED and anchor == ANCHORS['y'])):
            raise ValueError('%s: %s (probe %r) must be an instance probe\'s y, ystart or yprevious or a latched y: a game '
                             'position is never a number here, and a row is never read from an x or a speed'
                             % (self.where, what, v['probe']))
        return slot

    def cut_row(self, v, what):
        """A cut's row: (NONE, n) for a number, or (the index of a frame row, 0) for {"least": [rows and probes]}."""
        if not isinstance(v, dict):
            return NONE, self.row(v, what)
        if set(v) != {'least'} or not isinstance(v['least'], list) or not v['least']:
            raise ValueError('%s: bad row %r in %s' % (self.where, v, what))
        base, probes = ROWS, []
        for item in v['least']:
            if isinstance(item, dict):
                probes.append(self.live_probe(item, what))
            else:
                base = min(base, self.row(item, what))
        if not probes:
            return NONE, base
        if len(probes) > 3:
            raise ValueError('%s: more than 3 probes in one row of %s' % (self.where, what))
        key = (base,) + tuple(sorted(set(probes)) + [NONE] * 3)[:3] + (0,)
        if what == 'line' and len(v['least']) == 1:
            raise ValueError('%s: a line of one probe has no number to fall back on' % self.where)
        if key not in self.live_row_ids:
            if len(self.live_rows) >= MAX_ROWS:
                raise ValueError('%s: more than %d live rows' % (self.where, MAX_ROWS))
            self.live_row_ids[key] = len(self.live_rows)
            self.live_rows.append(key)
        return self.live_row_ids[key], 0

    def _named_probe(self, v, what):
        if not isinstance(v, dict) or set(v) != {'probe'} or not self.has(v['probe']):
            raise ValueError('%s: %s names no declared probe: %r' % (self.where, what, v))
        slot = self.slot(v['probe'])
        if self.probes[slot][0] != PROBE_NAMED or self.probes[slot][P_SAMPLE] != 0:
            raise ValueError('%s: %s must be a named probe (whole rows the port computes)' % (self.where, what))
        return self.read(v['probe'], what)

    def _view_dy(self, v, what):
        """{"rows": a rows probe against the view, "plus": C}: (the probe's slot, C). The offset is C less the probe's
        rows, so the probe's room row is at panel row C in every frame: the view's offset is taken as the band takes it
        under a close seam (b = floor((box_top - viewY) / cy), compose.c frameRow). The probe's `less` is a whole
        number and a half, k + 0.5, and the composer works the rows out as the floor itself, floor(c) - k, c = (row -
        viewY) / cy (compose.c viewRows: `under` under `least`, `most` over it, `missing` with no row), not as the
        probe's own value (a lift's), nearest(c - k - 0.5): that one is the same but at two edges (a float just under
        a whole row, and c a whole row at the least). The probe is one row as it is: a "row" (not the "centre" of
        two), no "follow" (a track goes after its row at a rate), no "zero_while" (a veto puts 0 for the row), and its
        "missing" a number (not {"last": N}: the rows of an earlier frame). Every value it comes to is whole rows the
        offset takes (within 480 either way). The composer's opener holds a pack to the same (viewTermProbe)."""
        if not isinstance(v, dict) or set(v) != {'rows', 'plus'} or not isinstance(v['rows'], str) or not self.has(v['rows']):
            raise ValueError('%s: %s: bad view offset %r ({"rows": a rows probe against the view, "plus": its row on the '
                             'panel})' % (self.where, what, v))
        name = v['rows']
        p = self.probes[self.slot(name)]
        if p[0] != compose_phases.PROBE_ROWS or not p[compose_phases.P_STEPS] & compose_phases.ROWS_VIEW or p[P_SAMPLE] != 0:
            raise ValueError('%s: %s: probe %s is not a rows probe against the view' % (self.where, what, name))
        if not self._view_one_row(p):
            raise ValueError('%s: %s: probe %s is not one row as it is (a view offset takes a "row" probe with no '
                             '"centre", "follow", "zero_while" or "missing": {"last": N})' % (self.where, what, name))
        less = self.x.numbers[p[compose_phases.P_LATCHED]]
        if not self._floor_less(less):
            raise ValueError("%s: %s: probe %s's less is %g: a whole number and a half (n + 0.5, within %d either way) "
                             "makes its rows the floor, as the band's (a whole number rounds a half row up, one row off "
                             "the band on every odd view offset)" % (self.where, what, name, less, VIEW_LESS_MOST))
        values = self.x.lift_values(name)
        if not _is_int(v['plus'], -2 * ROWS, 2 * ROWS) or not all(_is_int(n, -2 * ROWS, 2 * ROWS) for n in values):
            raise ValueError('%s: %s: plus and the rows of probe %s are whole rows from -%d to %d' % (self.where, what, name, 2 * ROWS, 2 * ROWS))
        return self.read(name, what), v['plus']

    @staticmethod
    def _view_one_row(p):
        """Whether a rows probe against the view is one row as it is (_view_dy): no second row, no track, no tests,
        no rows kept. (compose.c viewTermProbe.)"""
        return p[compose_phases.P_SPEED] == NONE and p[compose_phases.P_ANCHOR] == 0 and p[compose_phases.P_STEPS] == compose_phases.ROWS_VIEW

    @staticmethod
    def _floor_less(less):
        """Whether a rows probe's `less` makes its rows the floor of its row against the view (_view_dy): a whole
        number and a half within the opener's range (compose.c viewTermProbe, 2^15 either way). `less` itself has no
        tighter bound: the format bounds C and the probe's rows, which _view_dy checks."""
        return less - math.floor(less) == 0.5 and -VIEW_LESS_MOST <= less <= VIEW_LESS_MOST

    def _lift_probe(self, v):
        """The slot of the probe an arena's lift is: whole rows the port computes (a named probe), or rows worked
        out of the game's state: a "rows" probe, or a "test" with its two numbers."""
        name = v.get('probe') if isinstance(v, dict) and set(v) == {'probe'} else None
        values = self.x.lift_values(name) if self.has(name) else None
        if values is None:
            return self._named_probe(v, 'arena.lift')
        # The range is the arena's space's (compose.h, COMPOSE_LIFT_ROWS): a lift that can leave it is refused here,
        # never clamped; the composer would not place such a frame.
        low = -LIFT_ROWS if self.tall else 0
        if self.probes[self.slot(name)][P_SAMPLE] or not all(float(n).is_integer() and low <= n <= LIFT_ROWS for n in values):
            raise ValueError('%s: arena.lift (probe %s) must come to whole rows from %d to %d with the frame (it can be %s)'
                             % (self.where, name, low, LIFT_ROWS, ', '.join('%g' % n for n in sorted(set(values))[:8])))
        self.probe_lifts = [int(n) for n in values]
        return self.read(name, 'arena.lift')

    def _planes(self, custom):
        lift = -1  # an arena piece's rows follow the frame's lift
        planes = {
            'pc': [template(PANEL_GAME)],
            'band': [template(0, flags=T_ROWS, dy0=self.top_row, y0=self.top_row, y1=self.top_row + self.band)],
            'floor': [template(1)],
            'hud': [template(1)],
            'fill': [template(PANEL_EACH, op=OP_FILL)],
            # One panel's game rectangle (a wash the game draws over a part of its screen that is on one panel).
            'fill_top': [template(0, op=OP_FILL)],
            'fill_bottom': [template(1, op=OP_FILL)],
        }
        if self.close is not None:
            gap = self.close['gap']   # lift = b - gap: the band's top is at row 240 - b
            planes['band'] = [template(0, flags=T_ROWS, dy0=ROWS - gap, dy_lift=lift, y0=ROWS - gap, y0_lift=lift, y1=ROWS)]
        if self.tall:
            # PC row y is at bottom panel row y - L. The rows above the lift, PC rows [0, L), are on the top panel at
            # the band's offset (row top_row + y): where the band has those PC rows, so the top panel is one image
            # whichever of the two planes a draw is on. (Until layout revision 14 they went on up the stacked column,
            # row 240 + the hinge's rows - L + y: under the hinge while L was no more than its rows, so a draw that
            # rose out of the bottom panel was on no panel.) The piece's clip ends at the lift's row.
            up = template(0, geom=GEOM_INTERSECT, flags=T_ROWS, dy0=self.top_row, y0=self.top_row, y1=self.top_row, y1_lift=1)
            planes['arena'] = [template(1, dy_lift=lift), up]
            if self.x.one is not None:
                # A frame that rides to the one-panel place goes up the stacked column, and the arena's rows go
                # with it: in those frames the top piece is the column's, as it always was (compose.h, "The
                # one-panel place"), and in every other frame it is the one above.
                column = (template(0, dy0=ROWS, dy_lift=lift, dy_hinge=1) if self.top_whole else
                          template(0, flags=T_ROWS, dy0=ROWS, dy_lift=lift, dy_hinge=1, y0=self.top_row + self.band, y1=ROWS))
                planes['arena'] = [template(1, dy_lift=lift), up._replace(flags=up.flags | T_NOT_TOP),
                                   column._replace(flags=column.flags | T_TOP_ONLY)]
        elif self.lift == 0 and self.lift_probe == NONE and not self.lift_varies:
            planes['arena'] = [template(1)]
        else:
            # The lifted layer arena: every draw whole, PC row y at y - L, on every row of the panel (the release
            # line's seam composition, z_battlesplit.c bsSMoves). What stays in place is placed so: the HUD's own
            # draws in the HUD's rows (a call_bounds resolver at the seam, to "hud"), a cover, and a draw that holds
            # the whole view (each placement's `stay`).
            planes['arena'] = [template(1, dy_lift=lift)]
            self.layer_lifts = True
        self.arena_keys = {self._plain(t) for t in planes['arena'] if t.panel == 1}
        self.arena_pieces = {self._plain(t) for t in planes['arena']}
        if self.x.one is not None:
            # The HUD rides with the frame to the top panel: its piece there is the continuation of the one on the
            # bottom panel, and is there only while the frame rides.
            planes['hud'] = [template(1, flags=T_RIDE), template(0, flags=T_RIDE | T_TOP_ONLY, dy0=ROWS, dy_hinge=1)]
        # The game's picture reflected at the hinge onto the other panel: "seam_mirror" on the Bottom (PC on Top),
        # "seam_mirror_top" on the Top (a room's Game screen Bottom form, PC's view on the Bottom; r331invert).
        planes['seam_mirror'] = [template(1, dy0=ROWS)._replace(flags2=T2_SEAM_MIRROR)]
        planes['seam_mirror_top'] = [template(0, dy0=ROWS)._replace(flags2=T2_SEAM_MIRROR)]
        if not isinstance(custom, dict):
            raise ValueError('%s: bad planes' % self.where)
        for name, p in custom.items():
            if not isinstance(name, str) or not NAME.match(name) or name in planes or name in ('next', 'none'):
                raise ValueError('%s: bad plane %r' % (self.where, name))
            planes[name] = self._plane_pieces('plane %s' % name, p)
            if 'alpha_mode' in p:
                self.alpha_modes[name] = p['alpha_mode']
        return planes

    @staticmethod
    def _plain(t):
        """What says which plane's piece a template is, whatever cut or copy it was given since."""
        return (t.panel, t.op, t.dx, t.flags & ~(T_CUT | T_AFTER), t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe, t.y0, t.y1, t.y0_lift, t.y1_lift)

    def _plane_pieces(self, what, p):
        """A declared plane's templates: {"panel": "top" | "bottom" | "both", "dx", "dy", "rows": [r0, r1], "alpha_mode"}.
        dx defaults to zero. Each native pixel of offset moves the picture and its game rectangle one physical
        column before clipping to the panel. A panel-wide clip still covers the whole panel.
        rows are PC rows; null leaves that side to the panel's edge. "both": one image across the hinge, PC row r at
        top panel row r + dy and on down the bottom panel past the hinge's rows. Its rows say where the image
        begins and ends; null on one side leaves that side open: [r0, null] is from PC row r0 down to the end of
        whatever is drawn (rows under PC's own 240 too, on the bottom panel), [null, r1] from the top panel's first
        row. One side is a number: the plane says which rows it shows.
        dy is a number, {"probe": a named probe} (plus its rows), {"probe": a named probe, "plus": C} (C rows more:
        the probe's rows moved by a fixed offset, a battle entry's SOUL on the bottom panel at soul_drop - 240), or
        {"rows": a rows probe against the view, "plus": C}: a fixed place that takes the view's offset as the band does
        (layout revision 15; G20's and G45's grid): the probe's row is at panel row C whatever the view, dy = C - the
        probe's rows (_view_dy).
        "column" (panel "both", no rows): the stacked column anchored on the bottom panel. PC row r is at bottom panel
        row r and on up through the model's hinge rows onto the top panel at row 240 + H + r, so a draw that rises out
        of PC's view (above PC row 0) crosses the hinge and goes on up the top panel (the ending credits' roll).
        Each panel shows its own rows whole."""
        if (not isinstance(p, dict) or set(p) - {'panel', 'dx', 'dy', 'rows', 'alpha_mode'} or not isinstance(p.get('panel'), str) or
                p['panel'] not in ('top', 'bottom', 'both') or p.get('alpha_mode', 'group') not in ('group', 'per_draw')):
            raise ValueError('%s: bad %s' % (self.where, what))
        dx = p.get('dx', 0)
        if not _is_int(dx, -32768, 32767):
            raise ValueError('%s: %s dx must be a signed whole native pixel offset in [-32768, 32767] for nearest-neighbour drawing, got %r'
                             % (self.where, what, dx))
        if p.get('dy') == 'column':
            if p['panel'] != 'both' or 'rows' in p or dx != 0:
                raise ValueError('%s: %s: dy "column" is a plane on both panels with no rows and no dx' % (self.where, what))
            return [template(0, dy0=ROWS, dy_hinge=1), template(1)]
        dy = p.get('dy', 0)
        if isinstance(dy, str) and dy == 'top_row':
            dy = self.top_row   # the band's own offset, by name: it moves with the scene's band
        dy, probe, flags, y0, y1 = self._derived(dy, '%s dy' % what), NONE, 0, 0, 0
        if isinstance(dy, dict) and 'rows' in dy:
            probe, dy = self._view_dy(dy, '%s dy' % what)
            flags = T_PROBE_LESS
        elif isinstance(dy, dict) and set(dy) == {'probe', 'plus'}:
            if not _is_int(dy['plus'], -2 * ROWS, 2 * ROWS):
                raise ValueError('%s: %s dy: plus is whole rows from -%d to %d, got %r' % (self.where, what, 2 * ROWS, 2 * ROWS, dy['plus']))
            probe, dy = self._named_probe({'probe': dy['probe']}, '%s dy' % what), dy['plus']
        elif isinstance(dy, dict):
            probe, dy = self._named_probe(dy, '%s dy' % what), 0
        # Fixed planes can translate off-view draws. G74's post-reset
        # position is 525 rows away from its continued picture on Top.
        elif not _is_int(dy, -3 * ROWS, 3 * ROWS):
            raise ValueError('%s: %s: bad dy %r' % (self.where, what, dy))
        r = [None, None]
        if 'rows' in p:
            r = p['rows']
            if not isinstance(r, list) or len(r) != 2:
                raise ValueError('%s: %s: bad rows %r' % (self.where, what, r))
            r = [None if v is None else self.row(v, '%s rows' % what) for v in r]
            if (None not in r and r[0] >= r[1]) or (None in r and probe != NONE):
                raise ValueError('%s: %s: bad rows %r' % (self.where, what, p['rows']))
            if p['panel'] != 'both' or r != [None, None]:
                flags |= T_ROWS | (T_ROWS_PROBE if probe != NONE else 0)
                y0, y1 = 0 if r[0] is None else r[0] + dy, ROWS if r[1] is None else r[1] + dy
        if p['panel'] != 'both':
            return [template(PANELS[p['panel']], flags=flags, dx=dx, dy0=dy, dy_probe=probe, y0=y0, y1=y1)]
        if 'rows' not in p or r == [None, None]:
            raise ValueError('%s: %s: a plane on both panels says which PC rows it shows' % (self.where, what))
        low = template(1, geom=GEOM_INTERSECT, flags=T_CUT | (flags & T_PROBE_LESS), dx=dx, dy0=dy - ROWS, dy_hinge=-1, dy_probe=probe)
        return [template(0, flags=flags, dx=dx, dy0=dy, dy_probe=probe, y0=y0, y1=y1),
                low._replace(cut0=CUT_OPEN_LOW if r[0] is None else r[0], cut1=CUT_OPEN_HIGH if r[1] is None else r[1])]

    @staticmethod
    def _shown_rows(t):
        """The PC rows a declared plane's piece can show, (r0, r1); None: a piece a probe moves that names no rows.
        (An open side of a piece cut at the hinge is the cut's own mark, and is looked for apart.)"""
        if t.flags & T_CUT:
            return t.cut0, t.cut1
        if t.dy_probe != NONE:
            # (its rows move with the probe as its offset does: PC rows y0 - dy0 on, whatever the probe's rows)
            return (t.y0 - t.dy0, t.y1 - t.dy0) if t.flags & T_ROWS else None
        y0, y1 = (max(t.y0, 0), min(t.y1, ROWS)) if t.flags & T_ROWS else (0, ROWS)
        return y0 - t.dy0, y1 - t.dy0

    def _enemy(self):
        """The follow's enemy plane: its declared pieces are the copy at rest, and a copy at the landed place is
        added. A placement on the plane has both; each takes its channel's alpha in a frame."""
        e = self.x.enemy
        if e is None:
            if self.alpha_modes:
                raise ValueError('%s: alpha_mode is the follow\'s enemy plane\'s' % self.where)
            return
        name = e['plane']
        rest = self.plane(name, 'the follow\'s enemy')
        if set(self.alpha_modes) - {name} or name in ('pc', 'arena', 'fill') or any(t.op != OP_TRANSLATE or t.panel not in (0, 1) for t in rest):
            raise ValueError('%s: the enemy plane is one of translated pieces, and alpha_mode is its alone' % self.where)
        declared = rest   # every piece the plane declares: the check below is of these
        if self.x.rest_panels == 'top':
            rest = [t for t in rest if t.panel == 0]
        group = CH_GROUP if self.alpha_modes.get(name, 'group') == 'group' else 0
        landed = self._plane_pieces('the follow\'s enemy landed', e['landed'])
        if self.x.one is not None:
            # At the one-panel place the landed copy is the bottom panel's side; the top panel's side has its own
            # piece, on the same channel.
            top = self._plane_pieces('the follow\'s enemy at the one-panel place', self.x.one['top']['enemy'])
            landed = [t._replace(flags=t.flags | T_NOT_TOP) for t in landed] + [t._replace(flags=t.flags | T_TOP_ONLY) for t in top]
        if group and any(t.flags & T_CUT and (t.cut0 == CUT_OPEN_LOW or t.cut1 == CUT_OPEN_HIGH) for t in declared + landed):
            # (a draw that fades as a group goes through a target of PC's own rows: rows past them are not in it,
            # and would come and go with the fade. The declared pieces, not the ones a top-only rest keeps: the side
            # is open in what the plane says, whichever piece carried the mark.)
            raise ValueError("%s: the enemy plane's rows are numbers while it fades as a group (a plane on both panels with an "
                             "open side shows rows the group's target does not have; \"alpha_mode\": \"per_draw\" has them)"
                             % self.where)
        for t in rest + landed if group else []:
            # (and a piece on one panel is open the same way without a mark: with no rows, or a null one, it shows
            # the panel's rows, which at a dy are PC rows past PC's own. The pieces the pack keeps: one the top-only
            # rest leaves out shows no row at all.)
            shown = self._shown_rows(t)
            if shown is None or shown[0] < -GROUP_ABOVE_MOST or shown[1] > ROWS:
                raise ValueError("%s: the enemy plane shows %s while it fades as a group: the group's target has PC's rows %d to "
                                 "%d alone, and a draw past them would come and go with the fade (give the piece \"rows\" inside "
                                 "them, or \"alpha_mode\": \"per_draw\")"
                                 % (self.where, 'rows a probe moves, with no rows of its own' if shown is None
                                    else 'PC rows %d to %d' % shown, -GROUP_ABOVE_MOST, ROWS))
        rest = [t._replace(channel=CH_REST | group) for t in rest]
        landed = [t._replace(channel=CH_LANDED | group) for t in landed]
        self.rest_only[name] = {'rest': rest, 'landed': landed}
        self.planes[name] = rest + landed
        self.x.enemy_group = bool(group)
        if group:
            if len(rest + landed) > compose_phases.MAX_GROUP:
                raise ValueError('%s: the enemy plane has more than %d copies' % (self.where, compose_phases.MAX_GROUP))
            self.x.group_placement = self._store(self.planes[name])

    def _one_places(self):
        """The planes a follow's one-panel place names (follow.hg "places"). "other": what a draw keeps on the panel
        the frame is not on, each side's pieces there only on that side. {"as": "arena", "rows"}: the arena's pieces
        cut to those PC rows (at the place they are the one panel, whichever it is)."""
        one = self.x.one
        if one is None:
            return
        self.x.side_probe = self._named_probe({'probe': one['panel']['probe']}, 'follow.hg panel')
        other = []
        for side, tag in (('bottom', T_NOT_TOP), ('top', T_TOP_ONLY)):
            o = one[side]['other']
            ts = [t for t in self.plane(o['as'], 'follow.hg %s other' % side) if t.panel == PANELS[o['panel']]]
            if not ts or any(t.op != OP_TRANSLATE or t.channel or t.flags & (T_SIDES | T_RIDE) for t in ts):
                raise ValueError('%s: follow.hg %s other: plane %r has no plain piece on the %s panel' % (self.where, side, o['as'], o['panel']))
            other += [t._replace(flags=t.flags | tag) for t in ts]
        for name, spec in one['places'].items():
            if not isinstance(name, str) or not NAME.match(name) or name in self.planes or name in ('next', 'none'):
                raise ValueError('%s: bad follow.hg place %r' % (self.where, name))
            if isinstance(spec, str) and spec == 'other':
                self.planes[name] = other
            elif isinstance(spec, dict) and set(spec) == {'as', 'rows'} and spec['as'] == 'arena':
                self.planes[name] = self.cut({'place': 'arena', 'rows': spec['rows']})
            else:
                raise ValueError('%s: follow.hg place %s is "other" or {"as": "arena", "rows": [r0, r1]}, not %r' % (self.where, name, spec))

    def frame_clips(self):
        """The most cut clips a frame can have (compose.c's admission counts them the same way): the frame rides to
        the top panel, or it does not. A piece with rows or a cut of its own has a clip its template alone decides, kept
        once a frame however many placements have it (templates that differ only in op, geom or channel have one), and
        a fill on both panels (EACH) has one on each, for the two panels' game rectangles differ. An AFTER piece's
        clip is the rows the earlier pieces of its placement leave it: those
        that can take rows of it in a frame of the side (translated, of the side, on its panel or the game's: addPiece).
        Two AFTER pieces have one clip where the two templates differ only in op, geom or channel and those earlier
        pieces are the same; else each has its own."""
        def side(tag):
            shapes = {t._replace(op=0, geom=0, channel=0) for t in self.templates
                      if (t.flags & (T_ROWS | T_CUT) or t.flags2 or t.dx) and not t.flags & (T_AFTER | tag)}
            takes = lambda q, t: not q.flags & tag and q.op == OP_TRANSLATE and q.panel in (t.panel, PANEL_GAME)
            after = {(t._replace(op=0, geom=0, channel=0),) + tuple(q for q in self.templates[f:f + k] if takes(q, t))
                     for f, n in self.placements for k, t in enumerate(self.templates[f:f + n])
                     if t.flags & T_AFTER and not t.flags & tag}
            return sum(2 if key[0].panel == PANEL_EACH else 1 for key in [(t,) for t in shapes] + list(after))
        return max(side(T_TOP_ONLY), side(T_NOT_TOP))

    def frame_maps(self, observed=()):
        """The most sampling maps a frame can have (compose.c mapFor; COMPOSE_MAX_MAPS, a bit each of a `maps` word):
        a map is a panel, an offset and a clip that a mapped piece or an observer's plane shows, so two offsets of
        one clip are two maps where frame_clips counts one clip. A piece is mapped unless it is a fill or a seam
        mirror (a channel's piece is mapped at full alpha, so it counts). Templates that differ only in op, geom or
        channel are one map, as they are one clip; an AFTER piece is one for each set of earlier pieces that can
        take its rows, as in frame_clips. A piece on both panels is one map on each, and a piece on the game's panel
        is on the top or the bottom one, whichever the frame's is (both are counted, and the larger kept): a map on a
        panel is one whatever template names it. An observer's plane (`observed`: template indices) is placed on
        every frame, whichever side. Different templates can still give one map in a frame: the count is the most.
        Only a placement's pieces and an observer's plane take a map (compose.c addPiece, the observers' loop): a
        template no placement has (a two-endpoint resolver's from or to plane, a piece a class copy left behind) is
        not counted, where frame_clips counts it as the composer's admission does.
        (Checking clips alone is not enough: a frame of 30 cut clips or fewer can pass 32 maps
        through its offsets, and the composer faults it, COMPOSE_FRAME_FAULT.) A template whose columns can meet no
        panel it is on (columns_meet: compose.c shiftColumns discards its piece, and an observer's plane, in
        templatePlace) takes no map, and takes no rows of an AFTER piece.
        A side flag (T_TOP_ONLY, T_NOT_TOP) makes no map of its own: it only chooses the frames that place the piece
        (compose.c buildPlacement), and templatePlace's offset and clip do not read it, so templates that differ only
        in it are one map, as in mapFor's key (panel, dx, dy, clip). Keyed on it, G255 with Star Blazing on the stream
        counts 33 and is refused."""
        mapped = lambda t: t.op != OP_FILL and t.flags2 != T2_SEAM_MIRROR
        placed = [self.templates[k] for k in sorted({f + j for f, n in self.placements for j in range(n)})]

        def on(t, game):
            panels = (0, 1) if t.panel == PANEL_EACH else (game,) if t.panel == PANEL_GAME else (t.panel,)
            return [t._replace(op=0, geom=0, channel=0, panel=p, flags=t.flags & ~T_SIDES) for p in panels if self.columns_meet(t, p)]

        def side(tag, game):
            keys = {(k,) for i in observed for k in on(self.templates[i], game)}
            keys |= {(k,) for t in placed if mapped(t) and not t.flags & (T_AFTER | tag) for k in on(t, game)}
            takes = lambda q, t: (not q.flags & tag and q.op == OP_TRANSLATE and q.panel in (t.panel, PANEL_GAME) and
                                  any(self.columns_meet(q, p) for p in ((game,) if q.panel == PANEL_GAME else (q.panel,))))
            keys |= {(k,) + tuple(q._replace(flags=q.flags & ~T_SIDES) for q in self.templates[f:f + j] if takes(q, t))
                     for f, n in self.placements for j, t in enumerate(self.templates[f:f + n])
                     if t.flags & T_AFTER and not t.flags & tag and mapped(t) for k in on(t, game)}
            return len(keys)
        return max(side(tag, game) for tag in (T_TOP_ONLY, T_NOT_TOP) for game in (0, 1))

    @staticmethod
    def columns_meet(t, panel):
        """Whether some frame can show a column of template t on `panel` (0 top, 1 bottom): compose.c templatePlace
        moves the panel's game rectangle by the template's dx and keeps the piece only where it meets the panel's width
        (shiftColumns), unless the template is clipped to the panel's whole width (PANEL_WIDE). The game rectangle is
        320 columns inside its panel (the admission's caps check, compose.c Compose_admitInterval): its x0 is 0 on the bottom
        panel and anything from 0 to 80 on the top one, so a template counts if any such x0 keeps it (never fewer maps
        than a frame can have)."""
        if t.flags2 & T2_PANEL_WIDE:
            return True
        width, most = (400, 80) if panel == 0 else (320, 0)
        return t.dx < width and most + 320 + t.dx > 0

    @staticmethod
    def frame_pieces(pieces):
        """The most pieces of a list a frame can have: the frame rides to the top panel, or it does not."""
        return max(sum(2 if t.panel == PANEL_EACH else 1 for t in pieces if not t.flags & tag) for tag in (T_TOP_ONLY, T_NOT_TOP))

    # --- placements ---
    @staticmethod
    def never_shown(t):
        """Whether no frame shows a row of the piece: a translated piece on one panel whose own rows are none, as
        numbers (no probe moves them, and the lift moves both ends alike). compose.c places no such piece
        (templatePlace: its clip is empty), so it has no clip and takes no rows of a piece after it. (G255's bg_low,
        PC rows from 182 on at 58 rows down the top panel: its top piece begins at the panel's last row.)"""
        return (t.op == OP_TRANSLATE and t.panel in (0, 1) and not t.channel and t.flags & T_ROWS and
                not t.flags & T_ROWS_PROBE and t.y0_lift == t.y1_lift and t.y0 >= t.y1)

    def _store(self, pieces):
        """The placement id of a tuple of templates (the same tuple is the same id). A piece that no frame shows
        is left out (never_shown; a list of such pieces alone is kept as it is): it is no clip a frame can have, and
        the scene's bound counts the templates' clips (frame_clips)."""
        pieces = tuple(pieces)
        pieces = tuple(t for t in pieces if not self.never_shown(t)) or pieces
        if pieces in self.placement_ids:
            return self.placement_ids[pieces]
        expanded = self.frame_pieces(pieces)
        if not pieces:
            return self.none()
        if expanded > MAX_PIECES:
            raise ValueError('%s: a placement of %d pieces (1-%d)' % (self.where, expanded, MAX_PIECES))
        # One call, one blend a pixel: no piece twice, a fill only alone (it covers every owned pixel already), and
        # no two pieces with a row of one panel in common, whatever their offsets. Where a frame decides the rows
        # (a probe, a live row, the game's panel) the frame refuses it (COMPOSE_FRAME_FAULT).
        # (a piece and its wide copy are one piece twice: the width word loosens no refusal, re-check R2)
        if (len({t._replace(flags2=0) for t in pieces}) != len(pieces) or
                (len(pieces) > 1 and any(t.op == OP_FILL for t in pieces))):
            raise ValueError('%s: a placement names a piece twice, or a fill with another piece: one call would blend a '
                             'pixel twice' % self.where)
        for i, a in enumerate(pieces):
            for b in pieces[:i]:
                if a.panel != b.panel and PANEL_EACH not in (a.panel, b.panel):
                    continue
                if a.channel & 3 and b.channel & 3 and (a.channel ^ b.channel) & 3:
                    continue   # the two copies of the enemy plane: the phases keep one of them under 255 (the frame checks)
                if {a.flags & T_SIDES, b.flags & T_SIDES} == {T_TOP_ONLY, T_NOT_TOP}:
                    continue   # one of each side of the one-panel place: no frame has both
                if a.flags & T_AFTER and b.flags & T_SIDES:
                    continue   # after one side's own piece: it shows the rows that one leaves it in the frame
                ra, rb = self.exact_rows(a), self.exact_rows(b)
                if ra is not None and rb is not None and max(ra[0], rb[0]) < min(ra[1], rb[1]):
                    raise ValueError('%s: two pieces of a placement both show panel rows %d-%d: one call would blend a '
                                     'pixel twice' % (self.where, max(ra[0], rb[0]), min(ra[1], rb[1])))
        first = next((i for i in range(len(self.templates) - len(pieces) + 1)
                      if tuple(self.templates[i:i + len(pieces)]) == pieces), None)
        if first is None:
            first = len(self.templates)
            self.templates.extend(pieces)
        self.placement_ids[pieces] = len(self.placements)
        self.placements.append((first, len(pieces)))
        return self.placement_ids[pieces]

    def faded(self, pid, name, what):
        """The twin of placement `pid` whose pieces take the ramp probe `name`'s value as their alpha ("alpha" on a
        resolver; compose_pack.h COMPOSE_CHANNEL_PROBE): the same templates on the probe channel, k the probe's place
        among the scene's ramp probes. "next" and "none" stay as they are. Its pieces are translated pieces of a named
        panel on no channel of their own (no enemy copy, group target or hazard copy)."""
        if pid == NONE or not self.placements[pid][1]:
            return pid
        slot = self.read(name, what) if isinstance(name, str) and self.has(name) else None
        if slot is None or self.probes[slot][0] != compose_phases.PROBE_RAMP:
            raise ValueError('%s: %s: alpha names no ramp probe: %r' % (self.where, what, name))
        k = sum(p[0] == compose_phases.PROBE_RAMP for p in self.probes[:slot])
        first, count = self.placements[pid]
        ts = self.templates[first:first + count]
        if any(t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.channel for t in ts):
            raise ValueError('%s: %s: alpha fades only translated pieces of a named panel with no channel of their own'
                             % (self.where, what))
        return self._store(t._replace(channel=CH_PROBE | k << CH_RAMP_SHIFT) for t in ts)

    def none(self):
        """The placement of no piece ("none"): the draw is shown nowhere."""
        if () not in self.placement_ids:
            self.placement_ids[()] = len(self.placements)
            self.placements.append((0, 0))
        return self.placement_ids[()]

    def plane(self, name, what='a placement', copy=None):
        if not isinstance(name, str) or name not in self.planes:
            raise ValueError('%s: %s names no plane: %r' % (self.where, what, name))
        if copy is not None:
            if name not in self.rest_only or copy not in ('rest', 'landed'):
                raise ValueError('%s: %s: copy "rest" or "landed" is of the follow\'s enemy plane, not %r of %r' % (self.where, what, copy, name))
            return self.rest_only[name][copy]
        return self.planes[name]

    def place(self, spec, copy=None):
        """A placement's id from a plane name, a list of planes and cut pieces, "next" (NONE) or "none"."""
        if isinstance(spec, str) and spec == 'next':
            return NONE
        if isinstance(spec, str) and spec == 'none':
            return self.none()
        pieces, cuts, ups = [], {}, []
        for n, item in enumerate(spec if isinstance(spec, list) else [spec]):
            ts = self.cut(item) if isinstance(item, dict) else self.plane(item, copy=copy)
            covered = isinstance(item, dict) and 'top_piece' in item
            if covered and not any(self._arena_top(t) or self._arena_up(t) for t in ts):
                raise ValueError('%s: "top_piece": "covered" is said of a piece of the tall arena '
                                 '(the piece whose top panel rows are what the other pieces leave), not of %r'
                                 % (self.where, item['place']))
            for t in ts:
                if t.channel & CH_GROUP:
                    cuts.setdefault(t.channel & (CH_REST | CH_LANDED), set()).add(n)
                if self._arena_up(t):
                    ups.append((len(pieces), t, covered))   # placed below, once every other piece is known
                else:
                    pieces.extend(self.outside(t, pieces, covered))
        last = []
        for at, t, covered in reversed(ups):
            placed, after = self._up_placed(t, pieces, covered)
            if after:
                last[0:0] = placed   # it gives way to every piece named before it: named last
            else:
                pieces[at:at] = placed
        pieces += last
        self.one_cut_a_copy(cuts)
        if any(t.flags2 and t.flags & T_AFTER for t in pieces):
            raise ValueError('%s: a piece clipped to the panel\'s whole width ("width": "panel") or one that repeats ("repeat") is '
                             'placed after the list\'s other pieces, in the rows they leave it: name it first, or cut it so no '
                             'piece above it takes its rows' % self.where)
        return self._store(self._landed_rows(pieces))

    def one_cut_a_copy(self, cuts):
        """A placement names a copy of a group plane once. While the copy fades, a draw goes to the
        group target once, under one rectangle: the hull of the copy's pieces in the placement. One cut, or the copy
        whole, is its own hull (a plane across the hinge adds only the rows no panel shows). Two cuts leave rows
        between them inside the hull: a draw there would be in the run, and the run is laid over the copy's whole
        rows. Not clipped: that takes a group piece a cut and a landing rule over several."""
        if any(len(items) > 1 for items in cuts.values()):
            raise ValueError('%s: a placement has two cuts of one copy of plane %s, whose alpha_mode is "group": while the '
                             'copy fades, a draw between the two cuts would show where neither has it. Declare the plane '
                             '"alpha_mode": "per_draw" (each piece then takes the alpha itself)' % (self.where, self.x.enemy['plane']))

    def crossfade_faults(self, group_placement, reach=None):
        """The placements a crossfade of the group plane would show wrong (both copies at once):
        [(placement index, what)], none when every copy of every draw shows exactly the rows its placement gives it,
        on a panel the other copy never reaches.
        First the panels: the rows below are a proof of what each copy shows of the run, not of
        where. Two copies on one panel would lay the run there twice (rows two offsets apart blend twice; at one
        offset, both whole at once, the frame faults). So every group piece of every placement, the plane's own and
        each resolver's, is the rest copy on the top panel alone or the landed copy on the bottom panel alone: no
        piece of a copy on the other panel, on the game's or each panel, at the one-panel place's top-only or
        not-top side, or mirrored from the seam.
        Then the rows. While both copies fade, a draw that has pieces on both goes to the group target once
        (compose.c templatePiece: one GROUP piece a placement, over the hull of its fading pieces' PC rows, from the
        target's top row), and each copy then shows the run in all of its own rows (Compose_groupPieces: the plane's
        whole copy, the group placement's template). So a copy shows the hull within its rows, where its own piece
        shows its cut within them. The rule, piece by piece (the rows each piece of the plane can show, `v`, from its
        template):
        - each piece of the placement is the plane's own piece on that channel, every one of them, cut or not (a
          T2_OPEN_LIVE mark aside: the piece then shows while its live cut is past row 0, as its cut says);
        - a side cut at a live row is cut at that same row and number on every piece (the frame's row is one for all);
        - on a side of numbers, each piece's rows within its `v` are the hull's within its `v`: no other piece reaches
          rows of its copy that it does not (no wrong row, no gap between two cuts).
        A placement with pieces of one copy alone has no rows to prove: its draws are a run of that copy only, as in a
        phase that fades one copy (its panel is held to the rule all the same).
        `reach`: the placements a draw can get in a frame that fades both copies (crossfade_reach); the row rule is
        proved of those alone. None: of every placement. (The panel rule is every placement's.)"""
        faults = self.crossfade_panel_faults()
        if faults:
            return faults
        first, count = self.placements[group_placement]
        plane = self.templates[first:first + count]
        # The target's first row (compose.c's interval groupTop, from the same templates; None where a copy is
        # unbounded: the pack refuses that itself).
        tops = [group_top(t) for t in plane + [t for t in self.templates if t.channel & CH_GROUP]]
        top = CUT_OPEN_LOW if None in tops else min(tops)

        def uncut(t):
            return t._replace(geom=GEOM_WHOLE, flags=t.flags & ~T_CUT, cut0=0, cut1=0, cut0_row=NONE, cut1_row=NONE,
                              flags2=t.flags2 & ~T2_OPEN_LIVE)

        own = {uncut(g): self._shown_rows(g) for g in plane}
        faults = []
        for q, (f, n) in enumerate(self.placements):
            if reach is not None and q not in reach:
                continue
            ts = [t for t in self.templates[f:f + n] if t.channel & CH_GROUP]
            if not (any(t.channel & CH_REST for t in ts) and any(t.channel & CH_LANDED for t in ts)):
                continue
            if sorted(map(uncut, ts)) != sorted(own) or any(own[uncut(t)] is None for t in ts):
                faults.append((q, 'gives its copies different rows (a copy\'s pieces are not the plane\'s), so each copy '
                                  'would show the other\'s rows of the run'))
                continue
            cut = [(t.cut0, t.cut0_row, t.cut1, t.cut1_row) if t.flags & T_CUT else (CUT_OPEN_LOW, NONE, CUT_OPEN_HIGH, NONE)
                   for t in ts]
            seen = [own[uncut(t)] for t in ts]
            fault = None
            for side, (n_at, row_at) in enumerate(((0, 1), (2, 3))):
                rows = {c[row_at] for c in cut}
                if rows != {NONE}:
                    if len({(c[n_at], c[row_at]) for c in cut}) != 1:
                        fault = 'gives its copies different rows (a live cut not the same on every piece), so each copy ' \
                                'would show the other\'s rows of the run'
                    continue
                if side == 0:
                    got = [max(c[0], v[0], top) for c, v in zip(cut, seen)]
                    hull = min(got)
                    shown = [max(hull, v[0], top) for v in seen]
                else:
                    got = [min(c[2], v[1], ROWS) for c, v in zip(cut, seen)]
                    hull = max(got)
                    shown = [min(hull, v[1], ROWS) for v in seen]
                if shown != got:
                    fault = 'gives its copies different rows (rows %s of the copies\' own, %s through the hull), so each copy ' \
                            'would show the other\'s rows of the run' % (got, shown)
            if fault:
                faults.append((q, fault))
        return faults

    def crossfade_panel_faults(self):
        """[(placement index, what)]: every placement with a group piece off its copy's own panel (crossfade_faults:
        the rest copy on the top panel alone, the landed copy on the bottom alone)."""
        own = {CH_REST: PANELS['top'], CH_LANDED: PANELS['bottom']}
        faults = []
        for q, (f, n) in enumerate(self.placements):
            off = sorted({('rest' if t.channel & CH_REST else 'landed', t.panel, bool(t.flags & T_SIDES),
                           bool(t.flags2 & T2_SEAM_MIRROR))
                          for t in self.templates[f:f + n] if t.channel & CH_GROUP and
                          (t.panel != own[t.channel & (CH_REST | CH_LANDED)] or t.flags & T_SIDES or t.flags2 & T2_SEAM_MIRROR)})
            if off:
                faults.append((q, 'puts a copy where the other can be (%s: copy, panel, one-panel side, seam mirror), so the '
                                  'run could be laid twice on one panel: the rest copy goes on the top panel alone and the '
                                  'landed copy on the bottom alone' % off))
        return faults

    def crossfade_reach(self, chains, stays, margin_place, phases, nodes):
        """{phase: the placements a draw can get in a frame of that phase}, for each of `phases` (indices:
        Ext.crossfades, the frames that can fade both copies at once), over the compiled chains (`chains`: object ->
        its rows in order, as packed) and `nodes` (Ext.nodes). Only there do both copies fade together: every ramp
        ends at 0 or 1 (Ext.set_phases), a timed phase lasts at least its ramps, and compose.c stepPhases sets the
        fades at a timed phase's ramps alone and clears them at rest, so a phase that ramps no copy, or ramps them one
        at a time, keeps each copy whole or gone. The frame's rows are on by that same phase's nodes (stepPhases'
        nodesOut).
        Each chain is walked as compose.c chainPlace walks it, a phase and a draw's event (COMPOSE_EVENT_DRAW, _DRAW_GUI,
        _OTHER: a row of another event is passed by, as the key's mask passes it) at a time: a row whose node is off
        in that phase is passed by (a NODE node is known from the phase alone; a probe's, hold_resumed's and a WHEN
        row's are taken to be either), and the walk ends at a row that answers every draw of that event that reaches
        it (terminal() for that event: no call or sprite filter, every place given, not TWO_ENDPOINT, its NODE on in
        that phase). A lingering copy keeps its own row on whatever the phase (compose.c lingerResolve), so a LINGER
        row is never passed by for its phase. Added whatever the phase: the default (a draw no chain answers), the
        margin's band (marginDraw), each retained draw's fill row (its kept draw goes under that fill), and the stay
        of every placement reached (stayPlacement). Excursion twins come with branches()."""
        def known(phase):
            v = []
            for op, a, b in nodes:
                if op == compose_phases.N_PHASE:
                    x = ((a | b << 8) >> phase & 1) != 0
                elif op == compose_phases.N_TRUE:
                    x = True
                elif op == compose_phases.N_NOT:
                    x = None if v[a] is None else not v[a]
                elif op == compose_phases.N_ALL:
                    x = False if False in (v[a], v[b]) else True if (v[a], v[b]) == (True, True) else None
                elif op == compose_phases.N_ANY:
                    x = True if True in (v[a], v[b]) else False if (v[a], v[b]) == (False, False) else None
                else:
                    x = None   # a probe, hold_resumed: on in some frame, off in another
                v.append(x)
            return v

        def places(row):
            return {q for q in self.branches(row) if q != NONE}

        common = {self.default} | ({margin_place} if margin_place is not None else set())
        for r in self.rows:
            if r[19] & EXTEND_RETAIN:
                common |= places(r[13])
        reach = {}
        for phase in phases:
            v, out = known(phase), set(common)
            for chain in chains.values():
                for event in (0, 1, 2):
                    for row in chain:
                        r = self.rows[row]
                        if r[1] not in (0xFF, event):
                            continue
                        on = v[r[3]] if r[2] & R_NODE else None if r[2] & (R_WHEN | R_WHEN_NOT) else True
                        if on is False and not r[19] & EXTEND_LINGER:
                            continue
                        out |= places(row)
                        if (on is True and not r[2] & (R_FILTERS & ~R_NODE) and r[0] != TWO_ENDPOINT and
                                NONE not in self.branches(row)):
                            break
            reach[phase] = out | {stays[q] for q in out if q in stays}
        return reach

    def _landed_rows(self, pieces):
        """The enemy plane's landed copy is on the bottom panel, where a list's other pieces can be too. Left whole
        by the list, it shows only the call's rows that no such piece shows: none beside a whole piece, the rows above
        the cut beside a piece cut from a row down. (A list that cuts the copy itself is kept as written.)"""
        def beside(t):
            return t.op == OP_TRANSLATE and t.panel == 1 and not t.channel & (CH_REST | CH_LANDED)

        # The copy at the one-panel place on the top panel is not cut here. Whole beside another piece of that side
        # on the top panel, the frame would refuse the two at the place: the list cuts it.
        if (any(t.flags & T_TOP_ONLY and t.channel & CH_LANDED and not t.flags & T_CUT for t in pieces) and
                any(t.op == OP_TRANSLATE and t.panel == 0 and not t.channel & (CH_REST | CH_LANDED) and not t.flags & T_NOT_TOP for t in pieces)):
            raise ValueError('%s: a placement has the enemy plane\'s copy at the one-panel place whole beside another piece on the '
                             'top panel: one call would blend a pixel twice there. Cut the copy ({"place", "rows"})' % self.where)
        others = [t for t in pieces if beside(t)]
        if not others:
            return pieces
        # (the rows a piece cut at the lift leaves the copy are a frame's: not worked out here; a wide piece is refused
        # as the narrow one is)
        if (any(self._lift_whole(o) is not None for o in others) and
                any(t.op == OP_TRANSLATE and t.panel == 1 and t.channel & CH_LANDED and not t.flags & T_CUT for t in pieces)):
            raise ValueError('%s: a placement has the enemy plane\'s landed copy whole beside a piece cut at the lift on the '
                             'bottom panel: cut the copy ({"place", "rows"})' % self.where)
        out = []
        for t in pieces:
            if not (t.op == OP_TRANSLATE and t.panel == 1 and t.channel & CH_LANDED and not t.flags & T_CUT):
                out.append(t)
            elif any(not o.flags & T_CUT for o in others):
                continue
            elif len(others) == 1 and others[0].cut1 == CUT_OPEN_HIGH and others[0].cut1_row == NONE:
                o = others[0]
                out.append(t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0=CUT_OPEN_LOW, cut0_row=NONE,
                                      cut1=o.cut0, cut1_row=o.cut0_row))
            else:
                out.append(t)
        return out

    def cut(self, p):
        """{"place": plane, "rows": [r0, r1]}: the plane's pieces showing only PC rows [r0, r1) of the call. null for
        r0 or r1: no limit on that side (a call's rows below the image's last are rows too, in the tall space).
        "width": "panel", with a "ruling" (the declared look it is for: the plusbomb row runs edge to
        edge on the screen where it explodes): the pieces are clipped to their panel's whole width
        (COMPOSE_TEMPLATE_PANEL_WIDE), so the game's draws past PC's x 0 and 320 show beside the game rectangle on the
        top panel. A translated piece of the top or bottom panel only, not one of the group target's.
        "repeat": P, with a "ruling" (for example, the plusbomb column, whose + goes through
        the top screen): the pieces repeat the call up and down their panel at a period of P PC rows
        (COMPOSE_TEMPLATE_REPEAT): the call at the piece's offset showing its PC rows [-P, 240 + P), and copies of its
        rows [-P, 0) at offset - kP and of its rows [240, 240 + P) at offset + kP, while each meets the piece's clip.
        P is REPEAT_LEAST to REPEAT_MOST. A translated piece of the top or bottom panel at a fixed offset (no probe, no
        ride, no channel), with no cut of PC rows: "rows" [null, null] (the plane's pieces as they are) or a cut at the
        lift (carried by the clip's rows).
        "repeat_once": P, with a "ruling" (for example, the Omega Flowey knife lattice
        spins on down the bottom panel): the plane's pieces as they are ("rows" [null, null]), each bottom-panel one in
        the "down once" mode (COMPOSE_TEMPLATE_REPEAT_ONCE): the call's PC rows from 240 at the piece's offset, and its
        rows [240 - P, 480 + H - P) once at offset + P, H the display's hinge rows. The top panel's pieces are left as
        they are. P is REPEAT_LEAST to REPEAT_ONCE_MOST. A bottom piece cut to PC rows that hold every row from 240 on
        loses the cut (the mode says the rows it shows); any other cut is refused."""
        if isinstance(p, dict) and 'repeat_once' in p:
            ruling, period = p.get('ruling'), p['repeat_once']
            rest = {k: v for k, v in p.items() if k not in ('repeat_once', 'ruling')}
            if (not _is_int(period, REPEAT_LEAST, REPEAT_ONCE_MOST) or not isinstance(ruling, str) or not ruling.strip() or
                    set(rest) - {'copy'} != {'place', 'rows'} or rest['rows'] != [None, None]):
                raise ValueError('%s: a piece\'s "repeat_once" is a period of %d to %d PC rows, with a "ruling" (the declared look it '
                                 'is for), on a plane\'s pieces as they are ("rows": [null, null]): not %r'
                                 % (self.where, REPEAT_LEAST, REPEAT_ONCE_MOST, p))
            out, bottoms = [], 0
            for t in self.plane(rest['place'], 'a piece', copy=rest.get('copy')):
                if t.panel != 1:
                    out.append(t)
                    continue
                if t.flags & T_CUT:
                    if (t.op != OP_TRANSLATE or t.cut0_row != NONE or t.cut1_row != NONE or t.cut1 != CUT_OPEN_HIGH or
                            not (t.cut0 == CUT_OPEN_LOW or t.cut0 <= ROWS)):
                        raise ValueError('%s: plane %r: a "down once" piece shows the call\'s rows from PC row %d by its own rule; '
                                         'its plane\'s cut must hold them all: %r' % (self.where, p['place'], ROWS, t))
                    t = t._replace(geom=GEOM_WHOLE, flags=t.flags & ~T_CUT, cut0=0, cut1=0)
                self.repeat_ok(t, 'plane %r' % p['place'])
                out.append(t._replace(flags2=repeat_word(period, once=True)))
                bottoms += 1
            if not bottoms:
                raise ValueError('%s: plane %r has no bottom-panel piece for "repeat_once"' % (self.where, p['place']))
            return out
        if isinstance(p, dict) and 'repeat' in p:
            ruling, period = p.get('ruling'), p['repeat']
            if not _is_int(period, REPEAT_LEAST, REPEAT_MOST) or 'width' in p or not isinstance(ruling, str) or not ruling.strip():
                raise ValueError('%s: a piece\'s "repeat" is a period of %d to %d PC rows, with a "ruling" (the declared look it is '
                                 'for), and no "width": not %r' % (self.where, REPEAT_LEAST, REPEAT_MOST,
                                                                    {k: p[k] for k in ('repeat', 'width', 'ruling') if k in p}))
            rest = {k: v for k, v in p.items() if k not in ('repeat', 'ruling')}
            if isinstance(rest.get('rows'), list) and rest['rows'] == [None, None] and set(rest) - {'copy'} == {'place', 'rows'}:
                out = list(self.plane(rest['place'], 'a piece', copy=rest.get('copy')))   # the whole call: no cut
            else:
                out = self.cut(rest)
            for t in out:
                self.repeat_ok(t, 'plane %r' % p.get('place'))
            return [t._replace(flags2=repeat_word(period)) for t in out]
        if isinstance(p, dict) and ('width' in p or 'ruling' in p):
            ruling = p.get('ruling')
            if p.get('width') != 'panel' or not isinstance(ruling, str) or not ruling.strip():
                raise ValueError('%s: a piece\'s "width" is "panel", with a "ruling" (the declared look it is for), not %r'
                                 % (self.where, {k: p[k] for k in ('width', 'ruling') if k in p}))
            out = self.cut({k: v for k, v in p.items() if k not in ('width', 'ruling')})
            if any(t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.channel & CH_GROUP for t in out):
                raise ValueError('%s: plane %r: a piece clipped to the panel\'s whole width is a translated piece of the top or '
                                 'the bottom panel, not one of the group target\'s' % (self.where, p['place']))
            return [t._replace(flags2=T2_PANEL_WIDE) for t in out]
        if (not isinstance(p, dict) or set(p) - {'copy', 'top_piece'} != {'place', 'rows'} or not isinstance(p['rows'], list) or
                len(p['rows']) != 2 or ('top_piece' in p and not (isinstance(p['top_piece'], str) and p['top_piece'] == 'covered'))):
            raise ValueError('%s: bad piece %r' % (self.where, p))
        low, high = p['rows']
        if any(isinstance(v, str) and v == 'lift' for v in (low, high)):
            return self._cut_at_lift(p)
        row0, n0 = (NONE, CUT_OPEN_LOW) if low is None else self.cut_row(low, 'a piece')
        row1, n1 = (NONE, CUT_OPEN_HIGH) if high is None else self.cut_row(high, 'a piece')
        if row0 == NONE and row1 == NONE and n0 >= n1:
            raise ValueError('%s: empty piece rows %r' % (self.where, p['rows']))
        out = []
        for t in self.plane(p['place'], 'a piece', copy=p.get('copy')):
            if t.op != OP_TRANSLATE:
                raise ValueError('%s: plane %r cannot be cut into pieces' % (self.where, p['place']))
            a0, a1, b0, b1 = row0, row1, n0, n1
            if t.flags & T_CUT:
                # A piece that shows only some PC rows already (a plane on both panels): the rows of both. A live row
                # is never under 0 and never over the number in its list.
                if t.cut0_row != NONE or t.cut1_row != NONE:
                    raise ValueError('%s: plane %r cannot be cut into pieces' % (self.where, p['place']))
                if row0 == NONE:
                    b0 = max(n0, t.cut0)
                elif t.cut0 > 0:
                    raise ValueError('%s: a live row cuts plane %r under its own first row' % (self.where, p['place']))
                if row1 == NONE:
                    b1 = min(n1, t.cut1)
                elif self.live_rows[row1][0] > t.cut1:
                    raise ValueError('%s: a live row cuts plane %r past its own last row' % (self.where, p['place']))
                if a0 == NONE and a1 == NONE and b0 >= b1:
                    continue
            out.append(t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0_row=a0, cut1_row=a1, cut0=b0, cut1=b1))
        return out

    def _cut_at_lift(self, p):
        """{"place": plane, "rows": [null, "lift"]} or ["lift", null]: the plane's pieces showing the call's PC rows
        above the frame's lift, or from it down. [0, "lift"] also keeps the PC row 0 cut, including on held draws.
        The lift is the frame's own (the arena's, as the phases move it: the rest's number down to 0 at the landed
        place), so no number of the build's: the cut is carried by the rows of
        the piece's clip, which a template already moves with the lift (ComposePackTemplate.y0Lift, y1Lift).
        A piece at a fixed offset d (the band's, a declared plane's) shows PC row r at panel row r + d: its clip ends,
        or begins, at panel row d + lift. The rows the plane itself stops at on that side stay, as a cut of PC rows
        (the clip is the rows of both). The arena's own piece shows PC row r at panel row r - lift: the lift's row is
        the panel's first, so from the lift down is the piece as it is, and above the lift it has no row.
        Built in the lifted layer space, and in the tall space with the same meaning (Asgore's hands do not show
        on the top screen): there the arena's plane is two pieces (_planes), the one
        on the bottom panel, which is the rows from the lift down as it is, and the one for the rows above the lift on
        the top panel at the band's offset (_arena_up), which is the rows above it as it is. Cuts at the lift are
        refused under close_seam, at the one-panel place, or where the arena has no lift."""
        low, high = p['rows']
        clip_row0 = type(low) is int and low == 0
        if not ((high == 'lift' and (low is None or clip_row0)) or (low == 'lift' and high is None)):
            raise ValueError('%s: a piece cut at the lift has rows [null, "lift"], [0, "lift"] or ["lift", null], not %r'
                             % (self.where, p['rows']))
        lifted = self.layer_lifts or (self.tall and (self.lift_probe != NONE or self.lift_varies or self.lift != 0))
        if self.close is not None or self.x.one is not None or not lifted:
            raise ValueError('%s: rows %r: a piece is cut at the lift in the lifted layer space or the tall space only (not '
                             'under close_seam, at the one-panel place, or where the arena has no lift)' % (self.where, p['rows']))
        above, out = high == 'lift', []
        for t in self.plane(p['place'], 'a piece', copy=p.get('copy')):
            if self.tall and self._arena_up(t) and not t.flags & ~T_ROWS:
                # The tall arena's piece for the rows above the lift: its clip ends at the lift's row already.
                if above:
                    out.append(t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0=0, cut1=CUT_OPEN_HIGH)
                               if clip_row0 else t)
                continue
            if (t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.dy_probe != NONE or t.dy_hinge != 0 or t.y0_lift or t.y1_lift or
                    t.flags & ~T_ROWS or t.dy_lift not in (0, -1) or (t.dy_lift == -1 and self._plain(t) not in self.arena_keys)):
                raise ValueError('%s: plane %r cannot be cut at the lift (a piece on one panel at a fixed offset with fixed rows, or '
                                 'the arena\'s)' % (self.where, p['place']))
            y0, y1 = (t.y0, t.y1) if t.flags & T_ROWS else (0, ROWS)
            if t.dy_lift == -1:
                # The arena's piece (whole: its rows are the panel's): the lift's row is its first.
                if (y0, y1, t.dy0) != (0, ROWS, 0):
                    raise ValueError('%s: plane %r cannot be cut at the lift' % (self.where, p['place']))
                if not above:
                    out.append(t)
                continue
            # The plane's own end on the side the lift cuts, as PC rows (open: the panel's edge is the end).
            if above:
                own = CUT_OPEN_HIGH if y1 >= ROWS else y1 - t.dy0
                cut = t._replace(y0=y0, y1=t.dy0, y1_lift=1, cut0=CUT_OPEN_LOW, cut1=own)
            else:
                own = CUT_OPEN_LOW if y0 <= 0 else y0 - t.dy0
                cut = t._replace(y0=t.dy0, y0_lift=1, y1=y1, cut0=own, cut1=CUT_OPEN_HIGH)
            if own not in (CUT_OPEN_LOW, CUT_OPEN_HIGH) and not 0 <= own <= ROWS:
                raise ValueError('%s: plane %r cannot be cut at the lift (its rows end outside the PC rows 0-%d)'
                                 % (self.where, p['place'], ROWS))
            cut = cut._replace(geom=GEOM_INTERSECT, flags=T_ROWS | (0 if own in (CUT_OPEN_LOW, CUT_OPEN_HIGH) else T_CUT))
            if not cut.flags & T_CUT:
                cut = cut._replace(cut0=0, cut1=0)
            if above and self._is_above(cut):
                raise ValueError('%s: plane %r cut above the lift is the top panel at the band\'s offset from its first row: '
                                 'the place of a hazard\'s top copy, and a draw that holds the whole view could not be told '
                                 'which of the two it is. Begin the plane\'s rows under the panel\'s first' % (self.where, p['place']))
            if above and self._arena_up(cut):
                raise ValueError('%s: plane %r cut above the lift is the tall arena\'s piece for the rows above the lift (the '
                                 'band\'s offset from PC row 0), which a placement\'s other pieces cut where they have rows: '
                                 'place it as {"place": "arena", "rows": [null, "lift"]}' % (self.where, p['place']))
            if clip_row0:
                cut = cut._replace(flags=cut.flags | T_CUT, cut0=0, cut1=own)
                t = t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0=0, cut1=CUT_OPEN_HIGH)
            self.lift_cuts[cut._replace(channel=0)] = t._replace(channel=0)
            out.append(cut)
        if not out:
            raise ValueError('%s: empty piece: plane %r has no row above the lift' % (self.where, p['place']))
        return out

    def _lift_whole(self, t):
        """The plane's piece that t was cut from at the lift (_cut_at_lift), or None. lift_cuts is keyed by the cut
        piece as _cut_at_lift made it: before a placement names it AFTER and before a "width" word sets its flags2. So
        the lookup leaves both out, and the whole piece takes the cut piece's flags2 back (a wide piece is the
        narrow one's cut, for every rule that asks)."""
        whole = self.lift_cuts.get(t._replace(channel=0, flags=t.flags & ~T_AFTER, flags2=0))
        return None if whole is None else whole._replace(flags2=t.flags2)

    def repeat_ok(self, t, what):
        """A piece that repeats its call (compose.c sceneOk's test): translated, on the top or the bottom panel, at a
        fixed offset and rows (no probe, no ride), no cut of PC rows, no channel."""
        if (t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.channel or t.dy_probe != NONE or
                t.flags & (T_CUT | T_AFTER | T_RIDE | T_ROWS_PROBE | T_PROBE_LESS)):
            raise ValueError('%s: %s: a piece that repeats its call is a translated piece of the top or the bottom panel at a '
                             'fixed offset, with no cut of PC rows and no fade or copy of its own: %r' % (self.where, what, t))

    def one_piece(self, name, what, panel=None):
        """The index of the plane's single translated piece, optionally selecting one panel of a paired plane."""
        pieces = self.rest_only[name]['rest'] if name in self.rest_only else self.plane(name, what)
        if panel is not None and len(pieces) > 1:
            pieces = [piece for piece in pieces if piece.panel == panel]
        if len(pieces) != 1 or pieces[0].op != OP_TRANSLATE or pieces[0].panel not in (0, 1):
            raise ValueError('%s: %s needs a plane of one piece on one panel, not %r' % (self.where, what, name))
        return self.placements[self._store(pieces)][0]

    def fixed_offset(self, t):
        """Whether the piece's offset is one number for the whole interval (the hinge's rows are the display's)."""
        return t.dy_probe == NONE and t.dy_hinge == 0 and (t.dy_lift == 0 or not self.lift_varies) and not t.flags & T_RIDE

    def offset(self, t):
        """A fixed-offset piece's rows of offset."""
        return t.dy0 + t.dy_lift * self.lift

    def lifts(self):
        """The least and the most the frame's lift can be (before a ride to the one-panel place). Out of a close
        seam the composer holds a frame's lift to 240 - top_row (compose.c Compose_frame): the
        rows above the lift are on the top panel at the band's place, PC row y at row top_row + y, and there are
        240 - top_row such rows."""
        if self.lift_probe != NONE or self.close is not None:
            lo, hi = (-ROWS if self.tall else 0, ROWS)
        else:
            lo, hi = (min(self.lift, 0), max(self.lift, 0)) if self.lift_varies else (self.lift, self.lift)
        if self.close is None:
            hi = min(hi, self.lift_most())
        return (min(lo, hi), hi)

    def lift_least(self):
        """The least lift a frame of the scene has (compose.c Compose_frame), or lifts()'s least where the builder
        does not know it. At rest the arena's own number, or a value its probe can come to (a "rows" probe's, a
        "test"'s two numbers: _lift_probe); a phase glides between the rest's and the landed place's, which is 0
        (compose_phases' landed_lift); a ride to the one-panel place only adds rows. Under close_seam never under 0.
        (A named probe the port computes can be any whole rows of the space: lifts().)"""
        if self.close is not None:
            return 0
        if self.lift_probe != NONE:
            if not self.probe_lifts:
                return self.lifts()[0]
            return max(min([0] + self.probe_lifts), self.lifts()[0])
        return max(min(0, self.lift), self.lifts()[0])

    def lift_most(self):
        """The most lift a frame has out of a close seam: 240 - top_row (compose.c bandLift)."""
        return ROWS - self.top_row

    def source_rows(self, t):
        """PC rows [r0, r1) that hold every row of the PC image a translated piece can show on its panel in any frame
        (over every lift the scene has, the ride to the one-panel place and the hinge's 0 to HINGE_MOST rows), or None
        when no bound is known: a piece a probe moves, that rides, whose rows or cut a probe or a live row gives, or that
        repeats its call. (compose.c contributorOtherMap checks the frame's own map against the same rows.)"""
        if (t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.dy_probe != NONE or t.flags & (T_RIDE | T_ROWS_PROBE) or
                t.flags2 & T2_REPEAT or t.cut0_row != NONE or t.cut1_row != NONE):
            return None
        lifts = self.lifts()
        if self.x.one is not None:
            lifts = (lifts[0], lifts[1] + ROWS + HINGE_MOST)
        # Each end is linear in the lift and the hinge, so its least and its most are at their ends; the panel's own
        # edges are taken apart (a clamp between the ends would not be linear).
        low, high = [], []
        for L in lifts:
            y0, y1 = (t.y0 + t.y0_lift * L, t.y1 + t.y1_lift * L) if t.flags & T_ROWS else (0, ROWS)
            for h in ((0, HINGE_MOST) if t.dy_hinge else (0,)):
                dy = t.dy0 + t.dy_lift * L + t.dy_hinge * h
                low.append((y0 - dy, -dy))
                high.append((y1 - dy, ROWS - dy))
        r0 = max(min(e[0] for e in low), min(e[1] for e in low))
        r1 = min(max(e[0] for e in high), max(e[1] for e in high))
        if t.flags & T_CUT:
            r0 = r0 if t.cut0 == CUT_OPEN_LOW else max(r0, t.cut0)
            r1 = r1 if t.cut1 == CUT_OPEN_HIGH else min(r1, t.cut1)
        return r0, r1

    def reads_through(self, q, mine, rows, observer=None):
        """Whether every draw under placement q is a fixed observer's on its PC rows [r0, r1) through `mine` alone: one
        piece of q is `mine`'s map (the same panel, offset and clip), and every other piece is on the other panel and
        can show no PC row of the read's (source_rows). q is a placement's index ('dynamic': never).
        The one exception is a "down once" piece (T2_REPEAT_ONCE), such as the knife lattice, on
        the bottom panel while the read is through the top one. Its base shows the call's PC rows from ONCE_BASE_ROW
        down, outside the read's when r1 <= ONCE_BASE_ROW; its copy shows rows [240 - P, 480 + H - P) at offset + P on
        its own panel, the bottom, which a read through the top never reads (the console reads the plan's panel alone:
        ctr_renderer.c CtrDrawpath_capture). Decided here only: compose.c contributorOtherMap sees the frame's maps,
        never a REPEAT copy. Each such piece is noted in once_reads with `observer` (the pack's info, observer_once).
        A "down once" piece is never `mine`'s map, whatever its panel, offset and clip: it shows none of the call's PC
        rows above ONCE_BASE_ROW at that offset, so it cannot supply the read (only exactly the plane's map can)."""
        if q == 'dynamic':
            return False
        first, count = self.placements[q]
        own, once = 0, []
        for j, t in enumerate(self.templates[first:first + count]):
            if (t.op == OP_TRANSLATE and t.panel == mine.panel and not t.flags & T_CUT and not t.flags2 & T2_REPEAT_ONCE and
                    self._plain(t) == self._plain(mine)):
                own += 1
                continue
            if t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.panel == mine.panel:
                return False
            if t.flags2 & T2_REPEAT_ONCE:
                if not (mine.panel == 0 and t.panel == 1 and rows[1] <= ONCE_BASE_ROW):
                    return False
                once.append((first + j, repeat_period(t.flags2)))
                continue
            got = self.source_rows(t)
            if got is None or (got[0] < rows[1] and got[1] > rows[0]):
                return False
        if own == 1 and once and observer is not None:
            self.once_reads.update((observer, q, k, period) for k, period in once)
        return own == 1

    def shown_rows(self, t):
        """Panel rows [y0, y1) that hold every row the piece can show in any frame (wider when it is not known)."""
        y0, y1 = 0, ROWS
        if t.flags & T_ROWS and not t.flags & T_ROWS_PROBE:
            ends = [(t.y0 + t.y0_lift * lift, t.y1 + t.y1_lift * lift) for lift in self.lifts()]
            y0, y1 = max(y0, min(e[0] for e in ends)), min(y1, max(e[1] for e in ends))
        if t.flags & T_CUT and self.fixed_offset(t) and t.cut0_row == NONE and t.cut1_row == NONE:
            y0, y1 = max(y0, t.cut0 + self.offset(t)), min(y1, t.cut1 + self.offset(t))
        return y0, y1

    def exact_rows(self, t):
        """Panel rows [y0, y1) the piece's clip is in every frame (the whole panel when it has no rows of its own),
        or None when a frame decides them: rows that move with a probe or a probed lift, a cut by a live row, a cut
        under an offset that moves."""
        if (t.flags & T_ROWS_PROBE or (self.lift_varies and (t.y0_lift or t.y1_lift)) or
                (t.flags & T_CUT and (not self.fixed_offset(t) or t.cut0_row != NONE or t.cut1_row != NONE))):
            return None
        return self.shown_rows(t)

    def _arena_up(self, t):
        """Whether t is the tall arena's piece for the rows above the lift: at the band's offset, its clip ending at
        the lift's row. As the plane has it, cut, or left the rows the other pieces do not hold (its first row
        moves then, never its last)."""
        return (self.tall and t.op == OP_TRANSLATE and t.panel == 0 and bool(t.flags & T_ROWS) and not t.flags & T_ROWS_PROBE and
                (t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe, t.y1, t.y1_lift) == (self.top_row, 0, 0, NONE, self.top_row, 1) and
                t.y0_lift in (0, -self.top_row))   # (-top_row: opened above PC row 0 from a lift of 1, _open_above)

    def _layer_above(self, stay=False):
        """The layer arena's piece for a hazard's rows above the lift (layout revision 14): on the top panel at the
        band's offset, PC row y at row top_row + y, from the panel's first row to the lift's. So a hazard that goes
        up out of the bottom panel is next seen where PC has it, over the band's picture, and goes on up to the
        panel's edge, top_row rows above PC row 0. (Until revision 14 it went on up the stacked column, row
        240 + the hinge's rows - L + y: behind the hinge for every PC row a layer scene's lift leaves above it.)
        Under close_seam the band's offset follows the lift (PC row L is the top panel's row 240 - gap, and PC row
        0 its row 240 - gap - L), and so does this piece. `stay`: the piece of a draw that holds the whole view,
        whose PC rows are all on the bottom panel (the arena's piece without the lift): the rows above PC row 0,
        at the band's offset still. None: no frame has a row of it."""
        if self.close is not None:
            gap = self.close['gap']
            return template(0, geom=GEOM_INTERSECT, flags=T_ROWS, dy0=ROWS - gap, dy_lift=-1, y0=0, y1=ROWS - gap, y1_lift=-1 if stay else 0)
        lifted = self.layer_lifts and not stay
        if self.top_row + (self.lifts()[1] if lifted else 0) <= 0:
            return None
        return template(0, geom=GEOM_INTERSECT, flags=T_ROWS, dy0=self.top_row, y0=0, y1=self.top_row, y1_lift=1 if lifted else 0)

    def _layer_up(self, row0=False, opened=False):
        """The lifted layer arena's piece for an actor's or an effect's rows above the lift (without it
        the layer arena drops them, a picture loss against PC): _layer_above's from PC row 0, so PC rows [0, L) on
        the top panel at the band's offset, as the tall arena's piece for those rows has them (PC shows no row above
        0). Under the bottom_edge "as_is" a non-hazard draws past PC's edge where the piece
        continues: the rows above PC row 0 too, from the panel's first row, in the frames whose lift is 1 or more
        (_open_above; at a lift of 0 the draw's PC rows [0, ...) are on the bottom
        panel, and its rows above PC row 0 on the top one would float alone, as obj_plusbomb_explosion's would). The
        layer arena that never lifts (G22) has none. Never _layer_above's own template: a held draw's piece for its
        rows above PC row 0 (_lift_whole) is the hazard's alone. `row0`: the piece from PC row 0 under either word
        (an effect declared "above_row0": "clip" keeps its cut). `opened`: open as under "as_is" without it too (an
        effect's, row0open). None: no frame has a row of it, or the arena is not the lifted layer one."""
        if row0 or (self.bottom != 'as_is' and not opened):
            return self._layer_up_clipped
        return self._layer_up_opened

    # The lift range and band are fixed for the scene. Variants cut copies of these immutable templates.
    @functools.cached_property
    def _layer_up_clipped(self):
        if self.tall or not self.layer_lifts:
            return None
        above = self._layer_above()
        if above is None:
            return None
        if self.close is not None:
            return above._replace(y0=above.y1, y0_lift=-1)    # PC row 0 is row 240 - gap - L
        return above._replace(y0=self.top_row)

    @functools.cached_property
    def _layer_up_opened(self):
        up = self._layer_up_clipped
        if up is None:
            return None
        o = self._open_above(up, distinct=True)
        return up if o is None else o

    def _is_layer_up(self, t):
        """Whether t is _layer_up's piece (as it is, or cut as an arena piece is), either form."""
        return t.op == OP_TRANSLATE and any(u is not None and self._plain(u) == self._plain(t)
                                            for u in (self._layer_up(), self._layer_up(True), self._layer_up(opened=True)))

    def _is_above(self, t):
        """Whether t is the layer arena's piece for a hazard's rows above the lift (as it is, cut, or its `stay`).
        A plane's piece cut [null, "lift"] has that plane's first row, which is never the panel's first at the
        band's offset (_cut_at_lift refuses the one plane that would be)."""
        return (not self.tall and t.op == OP_TRANSLATE and t.panel == 0 and
                any(u is not None and self._plain(t) == self._plain(u) for u in (self._layer_above(), self._layer_above(True))))

    def _up_placed(self, t, others, covered):
        """The arena's piece for the rows above the lift, as it is placed beside the pieces `others` of one
        placement: in the top panel rows none of them holds, whichever side of it they are named on (each keeps its
        own rows: one call blends a pixel once; and this piece is the one that gives way, for the others are where
        their planes say and it is only where the lift is). Its rows end at the lift's row, which a frame decides:
        beside the band it has the rows under the band's last, and shows a row only in a frame whose lift is past
        the band. Left no row by a piece at another offset, the placement is refused, unless the author says so
        (`covered`), as for the column's piece (outside). A piece at this one's own offset that holds its rows shows
        there what it would: nothing is lost, and nothing need be said.
        A piece whose rows a frame decides (a probe moves it, a live row cuts it) can come to this one's rows in a
        frame, where the lift is past that piece's first row. This one gives way there too, in the frame
        (COMPOSE_TEMPLATE_AFTER: its clip is the rows the placement's earlier pieces leave it, so it is named after
        them all), unless the two are cut apart at one row under one offset, which no frame can undo.
        Returns the pieces, and whether they are to be named last."""
        free, lost, fading = [(t.y0, ROWS)], False, []
        for b in others:
            # (a piece of the frames that ride is never there with this one; one that fades holds its rows in no frame
            # the builder knows: at alpha 0 it is not there. This one is divided at its rows,
            # below: split_at)
            rows = self.exact_rows(b) if b.panel == 0 and b.op == OP_TRANSLATE and not b.flags & T_TOP_ONLY else None
            if rows is not None and self.fades(b):
                fading.append(rows)
                rows = None
            if rows is not None:
                left = [r for y0, y1 in free for r in ((y0, min(y1, rows[0])), (max(y0, rows[1]), y1)) if r[0] < r[1]]
                lost = lost or (left != free and not (self.fixed_offset(b) and self.offset(b) == t.dy0))
                free = left
        if covered:
            if free:
                raise ValueError('%s: "top_piece": "covered", and the other pieces leave the arena\'s top piece panel rows %s '
                                 '(rows the builder knows a piece holds in every frame; a row that a probe or a moving '
                                 'lift decides is held by none)' % (self.where, ', '.join('%d-%d' % r for r in free)))
            return [], False
        if not free and lost:
            raise ValueError('%s: a placement leaves the top piece of the arena no row of the panel. Where that is '
                             'meant (a plane holds the whole top panel and the arena is on the bottom panel alone), '
                             'say so on the arena\'s piece: {"place": "arena", "rows": [...], "top_piece": "covered"}'
                             % self.where)
        out = [x for x in (self._up_rows(t, y0, y1) for y0, y1 in self.split_at(free, fading)) if x is not None]

        def apart(b, x):
            """Whether b and x, under one fixed offset, are cut at one row of the call: b above it and x from it
            down, or the other way."""
            if (b.dy0, b.dy_lift, b.dy_hinge, b.dy_probe) != (x.dy0, 0, 0, NONE) or b.flags & T_RIDE or not b.flags & x.flags & T_CUT:
                return False
            ends = lambda t: ((t.cut0_row, t.cut0 if t.cut0_row == NONE else 0), (t.cut1_row, t.cut1 if t.cut1_row == NONE else 0))
            (b0, b1), (x0, x1) = ends(b), ends(x)
            return (b1 == x0 and b1 != (NONE, CUT_OPEN_HIGH)) or (b0 == x1 and b0 != (NONE, CUT_OPEN_LOW))

        moving = [b for b in others if b.panel == 0 and b.op == OP_TRANSLATE and not b.flags & T_TOP_ONLY and
                  (self.exact_rows(b) is None or self.fades(b))]
        if any(not apart(b, x) for b in moving for x in out):
            return [x._replace(flags=x.flags | T_AFTER) for x in out], True
        return out, False

    @staticmethod
    def split_at(free, rows):
        """The intervals `free`, each divided at every end of the intervals `rows` inside it.
        An AFTER piece gives up rows to an earlier piece only from one of its ends (compose.c addPiece):
        an arena piece divided so is, row for row, wholly under each fading piece or wholly apart from it, and a frame
        takes all of one such piece or none."""
        marks = sorted({r for y0, y1 in rows for r in (y0, y1)})
        out = []
        for y0, y1 in free:
            at = [y0] + [r for r in marks if y0 < r < y1] + [y1]
            out.extend(zip(at, at[1:]))
        return out

    @staticmethod
    def fades(t):
        """Whether a piece takes a copy's alpha (a channel: the rest copy's or the landed one's). Such a piece is not
        there in a frame whose alpha for it is 0 (compose.c addPiece), and is not opaque while it fades: a piece beside
        it holds those rows in the frame (COMPOSE_TEMPLATE_AFTER), never from the builder's cut. That piece is divided
        at the fading piece's rows (split_at), for the frame takes rows from an end of it only."""
        return bool(t.channel & (CH_REST | CH_LANDED))

    def _up_rows(self, t, y0, y1):
        """The arena's piece for the rows above the lift, in the panel rows [y0, y1). Its clip ends at the lift's row
        already (its rows), so rows that end before the panel does are a cut of the call's PC rows, at the piece's
        own fixed offset. None: no frame has a row of it."""
        t = t._replace(y0=y0)
        if y1 < ROWS:
            if t.flags & T_CUT and t.cut1_row != NONE:
                raise ValueError('%s: a placement has a piece under the rows the arena shows above the lift (top panel rows '
                                 '%d on) and cuts the arena at a live row: cut the arena at a number there' % (self.where, y1))
            cut0, row0, cut1 = (t.cut0, t.cut0_row, t.cut1) if t.flags & T_CUT else (CUT_OPEN_LOW, NONE, CUT_OPEN_HIGH)
            t = t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0=cut0, cut0_row=row0, cut1=min(cut1, y1 - t.dy0), cut1_row=NONE)
        # Rows no frame has: past the most the lift can be, or all under a cut that ends at a number.
        if y0 >= t.y1 + self.lifts()[1]:
            return None
        if t.flags & T_CUT and t.cut1_row == NONE and t.cut1 != CUT_OPEN_HIGH:
            if t.cut1 + t.dy0 <= y0 or (t.cut0_row == NONE and t.cut0 != CUT_OPEN_LOW and t.cut0 >= t.cut1):
                return None
        return t

    def _arena_top(self, t):
        """Whether t is the column's top piece of the tall arena under top_clip "game": the piece of the frames that
        ride to a one-panel place (a cut of it is that piece still: its cut is of the call's rows, its panel rows
        are the plane's)."""
        column = [p for p in self.planes['arena'] if p.panel == 0 and p.dy_hinge == 1]
        return self.tall and self.top_whole and bool(column) and self._plain(t) == self._plain(column[0])

    def outside(self, t, before, covered=False):
        """The piece as it is placed after the pieces `before` in one placement. The tall arena's column piece under
        top_clip "game" shows the game rectangle less the rows the earlier pieces hold on that panel (each keeps its
        own rows: one call blends a pixel once); every other piece is itself. Left no row, the placement is refused:
        nothing of the arena would be on the top panel, and nothing said that was meant. `covered` is the author's
        word that it is ({"top_piece": "covered"} on the arena's piece): the piece is then left out, and the word is
        checked, for a row the earlier pieces leave free makes it wrong."""
        # A scene with a one-panel place: the frame rides to the top panel there, and the pieces that ride (the
        # arena's, the HUD's) cross the rows of those that do not. Which rows each holds then is the frame's to say,
        # as it is for a piece that one side of the place has alone. The later piece of the two gives the rows up
        # in the frame (COMPOSE_TEMPLATE_AFTER): one call blends a pixel once.
        def rides(p):
            return bool(p.flags & T_RIDE) or self._plain(p) in self.arena_pieces

        after = (self.x.one is not None and t.op == OP_TRANSLATE and t.panel in (0, 1) and
                 any(b.op == OP_TRANSLATE and b.panel == t.panel and (b.flags & T_SIDES or rides(b) != rides(t)) for b in before))
        out = [t]
        if self._arena_top(t):
            free, fading = [(0, ROWS)], []
            for b in before:
                # (one side's own piece is not there on the other side: its rows are not taken here)
                rows = self.exact_rows(b) if b.panel == t.panel and b.op == OP_TRANSLATE and not b.flags & T_SIDES else None
                if rows is not None and self.fades(b):
                    # (one that fades is not there at alpha 0: the rows it has of the arena's are the frame's to give,
                    # COMPOSE_TEMPLATE_AFTER, never the builder's cut, and the arena's piece is divided at them:
                    # split_at. Scene.fades)
                    after = after or any(y0 < rows[1] and rows[0] < y1 for y0, y1 in free)
                    fading.append(rows)
                    rows = None
                if rows is not None:
                    free = [r for y0, y1 in free for r in ((y0, min(y1, rows[0])), (max(y0, rows[1]), y1)) if r[0] < r[1]]
            if covered:
                if free:
                    raise ValueError('%s: "top_piece": "covered", and the pieces before the arena\'s leave its top piece '
                                     'panel rows %s (rows the builder knows a piece holds in every frame; a row that a '
                                     'probe or a moving lift decides is held by none)'
                                     % (self.where, ', '.join('%d-%d' % r for r in free)))
                return []
            if not free:
                raise ValueError('%s: a placement leaves the top piece of the arena no row of the panel. Where that is '
                                 'meant (a plane holds the whole top panel and the arena is on the bottom panel alone), '
                                 'say so on the arena\'s piece: {"place": "arena", "rows": [...], "top_piece": "covered"}'
                                 % self.where)
            free = self.split_at(free, fading)
            if free != [(0, ROWS)]:
                out = [t._replace(flags=t.flags | T_ROWS, y0=y0, y1=y1) for y0, y1 in free]
        return [x._replace(flags=x.flags | T_AFTER) for x in out] if after else out

    def variant(self, pid, mode, incoming=False, hazard=False, column=False):
        """The placement a class of objects gets in place of `pid` (the same id when nothing differs).
        "gated": a hazard's. Its bottom-panel pieces are marked as the landing ones and its top-panel pieces wait for
        them. Its top copy is the upward continuation of its bottom one and nothing else (_hazard_place).
        "always": the placement as it is, nothing waiting; one with a piece of the arena's on the bottom panel and
        none on the top one gets the continuation. "never": no top-panel piece. "effect": the arena's pieces show
        only PC rows [0, 240). "layer_up" (an actor's, an effect said to show), and "effect" too: in the lifted layer
        arena, one with a piece of the arena's on the bottom panel and none on the top one gets _layer_up's piece
        for the rows above the lift.
        "stream": the class is one stream through the stacked column:
        wherever a row places it, it is the arena's on the bottom panel and on up the column on the top one
        (top panel row t is PC row t - 240 - H + L: the rows [-H + L, 0) are behind the hinge), shown whole, nothing
        waiting, and no cut at PC row 0 (stream_moved in the build's report). A placement with no piece that moves with
        the draw (a fill) is left as it is; one with such pieces and others, or with the enemy plane's copies, is
        refused; one with a piece clipped to its panel's whole width ("width": "panel") has the column's top piece
        clipped so. "stream_pop_in": the stream, with the top piece its own landing piece (COMPOSE_PIECE_SELF, GATED |
        LANDS) and the bottom one landing: an instance coming down through the top
        panel's top edge is on no panel while it is across it and shows whole in the draw it is first whole in; once
        it has shown (or drawn on the bottom panel) it shows on every draw, so going back up it slides out.
        `column`: the row says "hazard_top": "column" (add_resolver): its hazard's continuation is the stacked column
        (_continuation), and the placement made with it is in column_pids (Scene.stay)."""
        first, count = self.placements[pid]
        ts = base = list(self.templates[first:first + count])
        bottom_entry = mode == 'gated_at_zero'
        keep_top_rows = mode == 'always_as_placed'
        if bottom_entry:
            mode = 'gated'
        elif keep_top_rows:
            mode = 'always'
        if mode in ('gated', 'always', 'never'):
            # A hazard's pieces are the ones before open_top: the bullet rule at the top is the hazards' own
            ts = [self.top_opened.get(first + i, t) for i, t in enumerate(ts)]
        elif mode == 'effect':
            # An effect cut by its class ("above_row0": "clip", or no as_is) keeps a cut it declared at PC row 0
            ts = [self.top_opened[first + i] if first + i in self.cut_opened else t for i, t in enumerate(ts)]

        def top(t):
            return t.op == OP_TRANSLATE and t.panel == 0

        if mode in ('effect', 'effect_low', 'layer_up'):
            if mode == 'effect':
                out = [self._pc_rows(t, planes=True) for t in ts]
            elif mode == 'effect_low':
                out = self._open_effect([self._pc_rows(t, above=False, planes=True) for t in ts])
            else:
                out = list(ts)
            up = self._layer_up(row0=mode == 'effect', opened=mode == 'effect_low')
            if up is not None and not [t for t in ts if top(t)]:
                n = len(out)
                # (once each: two arena pieces of one placement, the rows above a seam and those below it, have the
                # same rows above the lift)
                for t in ts:
                    if t.op == OP_TRANSLATE and t.panel == 1 and self._plain(t) in self.arena_keys and not t.channel:
                        u = up if not t.flags & T_CUT else up._replace(geom=GEOM_INTERSECT, flags=up.flags | T_CUT, cut0=t.cut0, cut1=t.cut1,
                                                                       cut0_row=t.cut0_row, cut1_row=t.cut1_row)
                        if u not in out[n:]:
                            out.append(u)
                if len(out) > n:
                    self.layer_up_added.add(pid)
        else:
            low, tops = [t for t in ts if not top(t)], [t for t in ts if top(t)]
            if mode == 'never':
                tops = []
            elif mode in STREAM_MODES:
                moves = [t for t in ts if t.op == OP_TRANSLATE]
                if moves and len(moves) != len(ts):
                    # Half of it would move with the draw and half would not.
                    raise ValueError('%s: a class whose top_copy is "%s" reads a placement of translated pieces and '
                                     'pieces that are not (a fill): the stream would replace half of it' % (self.where, mode))
                if any(t.channel & (CH_REST | CH_LANDED | CH_GROUP) for t in moves):
                    # A copy of the enemy plane's (its rest or landed copy, or a group fade's) has a channel the
                    # arena's pieces do not: on the stream it would lose its fade or its copy.
                    raise ValueError('%s: a class whose top_copy is "%s" reads a placement with the enemy plane\'s copies '
                                     '(channels %s): the stream has one copy, the arena\'s, and would drop their fades'
                                     % (self.where, mode, sorted({t.channel & (CH_REST | CH_LANDED | CH_GROUP) for t in moves} - {0})))
                if moves:
                    # A row whose pieces are clipped to the panel's whole width ("width": "panel": G81's plusbomb row,
                    # edge to edge on the screen where it explodes) keeps that on the column: the top panel is the one
                    # wider than the game rectangle.
                    wide = T2_PANEL_WIDE if any(t.flags2 & T2_PANEL_WIDE for t in moves) else 0
                    low, tops = self._continuation()[0], [COLUMN._replace(flags2=wide)]
                    offsets = {t.dx for t in moves}
                    if len(offsets) != 1:
                        raise ValueError('%s: a single stream needs one dx for all its pieces' % self.where)
                    if not hazard:
                        dx = offsets.pop()
                        low, tops = [t._replace(dx=dx) for t in low], [t._replace(dx=dx) for t in tops]
                    if any(t.flags2 & T2_REPEAT_ONCE for t in moves):
                        raise ValueError('%s: a class whose top_copy is "%s" reads a placement with a "down once" piece '
                                         '("repeat_once"): the stream has no such mode' % (self.where, mode))
                    periods = {repeat_period(t.flags2) if t.flags2 & T2_REPEAT else 0 for t in moves}
                    if periods != {0}:
                        # A column that repeats ("repeat": G81's plusbomb column) repeats on the stream: its bottom
                        # piece and its top one, each at the period (rev 19). Every piece of it, at one period.
                        if len(periods) != 1 or mode == 'stream_pop_in':
                            raise ValueError('%s: a class whose top_copy is "%s" reads a placement whose pieces repeat at '
                                             'periods %s: the stream repeats every piece at one period, and never pops one in'
                                             % (self.where, mode, sorted(periods)))
                        again = repeat_word(min(periods))
                        low, tops = [t._replace(flags2=again) for t in low], [t._replace(flags2=again) for t in tops]
                        for t in low + tops:
                            self.repeat_ok(t, 'the stream')
                    if mode == 'stream_pop_in':
                        low = [t._replace(channel=t.channel | CH_LANDS) if t.panel == 1 else t for t in low]
                        tops = [t._replace(channel=t.channel | CH_GATED | CH_LANDS) for t in tops]
                    self.stream_moved.add(pid)
            elif mode == 'gated':
                low, tops = self._hazard_place(pid, low, tops, column)
            elif not tops:
                # The arena's rows above the lift are on the top panel at the band's place (the tall arena's where
                # its plane has them), cut as the piece on the bottom panel is.
                tops = [u if not t.flags & T_CUT else
                        u._replace(geom=GEOM_INTERSECT, flags=u.flags | T_CUT, cut0=t.cut0, cut1=t.cut1, cut0_row=t.cut0_row, cut1_row=t.cut1_row)
                        for t in low if t.op == OP_TRANSLATE and self._plain(t) in self.arena_keys and not t.channel
                        for u in self._continuation(column)[1]]
            elif mode == 'always' and self.tall:
                # A hazard that goes up goes on up: its rows above PC row 0 too, where the piece
                # for the rows above the lift is the placement's only piece on that panel. (A piece cut from a PC row
                # down has no such row: it is left as it is.)
                def open_above(t):
                    return self._arena_up(t) and t.y0 == self.top_row and (not t.flags & T_CUT or (t.cut0_row == NONE and t.cut0 < 0))

                if not [t for t in tops if not self._arena_up(t) and not t.flags & T_TOP_ONLY]:
                    tops = [t._replace(y0=0) if open_above(t) else t for t in tops]
            if mode in ('gated', 'always') and self.top_opened and not keep_top_rows:
                # Only the top copy the hazard actually retained gets the band's opening.
                # The directional latch below still owns its visibility on every call.
                # (A declared cut at PC row 0 that open_top opened is the non-hazards' alone: cut_opened.)
                opened = {self.top_opened[k]: self.templates[k] for k in range(first, first + count)
                          if k in self.top_opened and k not in self.cut_opened}
                tops = [opened.get(t, t) for t in tops]
            if mode == 'gated':
                # Every top-panel piece waits and every bottom-panel one lands, a fading plane's copies too.
                if bottom_entry:
                    # The bottom entry has an arena continuation for visible PC rows above
                    # the lift. Landing does not give it the negative rows of the band, nor (on the stacked column) the
                    # rows above PC row 0.
                    tops = [t._replace(y0=t.dy0, y0_lift=t.dy_lift) if self._arena_up(t) or self._is_above(t) else
                            self._incoming_top(t) if self._is_column(t) else t for t in tops]
                low = [t._replace(channel=t.channel | CH_LANDS) if t.op == OP_TRANSLATE and t.panel == 1 else t for t in low]
                tops = [t._replace(channel=t.channel | CH_GATED) for t in tops]
            if incoming:
                tops = [self._incoming_top(t) for t in tops]
            out = low + tops
        if out == base:
            return pid
        made = self._store(out)
        # (a top piece with the column's map, whatever its channel or cut: the column's)
        maps = {(c.dx, c.dy0, c.dy_lift, c.dy_hinge, c.dy_probe) for c in (self._continuation(True)[1] if column else ())}
        if any(t.op == OP_TRANSLATE and t.panel == 0 and (t.dx, t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe) in maps for t in out):
            self.column_pids.add(made)
        return made

    def _incoming_top(self, t):
        """Keep the template's map and every existing clip, intersecting only its source rows with [0, +inf)."""
        if t.y0 == 0 and t.y0_lift == 0 and not t.flags & T_RIDE and (self._is_above(t) or self._arena_up(t)):
            # The continuation's lower clip is already in panel coordinates.
            # Starting it at the translation of PC row zero is the same cut
            # as the bottom entry's; its full-view stay also shares that entry.
            return t._replace(y0=t.dy0, y0_lift=t.dy_lift)
        if (t.dy0 <= 0 and not t.dy_lift and not t.dy_hinge and t.dy_probe == NONE and not t.flags & T_RIDE):
            return t  # PC rows below zero are already outside the physical panel
        if t.flags2 & T2_REPEAT:
            raise ValueError('%s: an incoming hazard cannot crop the source of a repeating column' % self.where)
        if t.flags & T_CUT and t.cut0_row != NONE:
            raise ValueError('%s: an incoming hazard needs the intersection of a live lower cut and PC row zero' % self.where)
        return t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT,
                          cut0=max(t.cut0, 0) if t.flags & T_CUT else 0,
                          cut1=t.cut1 if t.flags & T_CUT else CUT_OPEN_HIGH)

    def _continuation(self, column=False):
        """The arena's whole pieces: the one on the bottom panel, and its continuation on the top panel (PC rows above
        the bottom panel's first row). In either space that is the rows above the lift at the band's place, from
        the panel's first row: a hazard that goes up goes on up, its rows above PC row 0 too.
        The tall arena's is its own piece for those rows (every other class has PC rows 0 to the lift there, as PC
        shows them); the layer arena has one for a hazard alone (_layer_above).
        Under the arena's "hazard_top": "column" (or a row's, `column`) it is the stacked column instead: the bottom
        piece's own transform carried through the physical hinge (top panel row t is PC row t - 240 - H + L; PC rows
        [L - H, L) are behind the hinge), so a draw crossing the hinge is placed by one transform on both screens,
        along its own line at every angle (G95: the band's offset would put a rising
        beam's Top piece at top_row + y, detached from its Bottom piece). Declared for G95's tall arena and
        for the Knight Knight sun bullets' rows in the layer arenas G60/G68."""
        low = [t for t in self.planes['arena'] if t.panel == 1]
        if self.hazard_column or column:
            return low, [COLUMN] if low else []
        if not self.tall:
            return low, [t for t in (self._layer_above(),) if t is not None and low]
        return low, [t._replace(y0=0) if self._arena_up(t) else t for t in self.planes['arena'] if t.panel == 0]

    @staticmethod
    def _is_column(t):
        """Whether t is the stacked column's top piece (_continuation's, the stream's), as it is or cut."""
        return (t.op == OP_TRANSLATE and t.panel == 0 and
                (t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe) == (ROWS, -1, 1, NONE))

    def _hazard_place(self, pid, low, tops, column=False):
        """A hazard's placement. The top panel continues the battle upward only: a hazard's copy
        there is the continuation of its copy on the bottom panel, whole: the arena's own piece for the rows above
        the lift (_continuation). Any other top piece (the band's copy of a draw above the line) is no place of a
        hazard's: it has its plane's rows and not the rows above the lift (a PC row the bottom panel has too would
        show twice, and none above PC row 0), and at an offset of its own the hazard would jump there. Such a
        placement becomes the arena's, whole on the bottom panel with its continuation; so does one that cuts the
        arena's continuation (the rows cut away would be on no panel). Left as they are: a fading plane's copies
        (they wait and land where they are), a plane that is one image across the hinge (its top piece is its
        bottom piece's continuation already), and a top piece beside a bottom piece that is not the arena's
        (hazard_as_placed in the build's report: the builder does not pick)."""
        if any(t.channel & (CH_REST | CH_LANDED) for t in low + tops):
            return low, tops

        def above(t, b):
            if self._arena_up(t) or self._is_above(t):
                return b.panel == 1 and self._plain(b) in self.arena_keys
            return (t.dx, t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe) == (b.dx, b.dy0 + ROWS, b.dy_lift, b.dy_hinge + 1, b.dy_probe)

        placed = [t for t in low if t.op == OP_TRANSLATE]
        arena = [t for t in placed if t.panel == 1 and self._plain(t) in self.arena_keys]
        stray = [t for t in tops if not any(above(t, b) for b in placed)]
        if stray and len(arena) != len(placed):
            self.hazard_as_placed.add(pid)
            return low, tops
        if not stray and not arena:
            # A plane that is one image across the hinge whose bottom part shows no PC row above 240 at some hinge,
            # whatever the lift (layout revision 14 item 7, Scene.never_lands): the hazard would land on no piece
            # there, its top copy would wait for ever, and it would be on no panel while it hurts the SOUL. It
            # becomes the arena's, as a stray top piece's placement does. A plane that lands at every hinge stays.
            if not tops or self.never_lands([t._replace(channel=t.channel | CH_LANDS) for t in placed if t.panel == 1]) is None:
                return low, tops
            self.hazard_moved.add(pid)
            self.hazard_never.add(pid)
            whole, up = self._continuation(column)
            return [t for t in low if t.op != OP_TRANSLATE] + whole, up
        whole, up = self._continuation(column)
        if stray:
            self.hazard_moved.add(pid)
            return [t for t in low if t.op != OP_TRANSLATE] + whole, up
        return low, [t for t in tops if not any(above(t, b) for b in arena)] + up

    def stay(self, pid):
        """The placement a draw that holds the whole view gets in place of `pid` in the lifted layer space: the
        arena's pieces without the lift, and of a hazard's rows above the lift those above PC row 0 (the top panel's
        first top_row rows: the draw's PC rows are all on the bottom panel). 0: the same one.
        A piece cut at the lift is there whole, as its plane has it: the draw holds every row, and none of them is
        lifted."""
        first, count = self.placements[pid]
        ts, out = list(self.templates[first:first + count]), []
        for t in ts:
            whole = self._lift_whole(t)
            if whole is not None:
                t = whole._replace(channel=t.channel, flags=whole.flags | (t.flags & T_AFTER))
            if self._is_layer_up(t) and not self._is_above(t):
                continue   # (PC rows [0, L): none for a draw that is not lifted. Under as_is it is the hazard's piece)
            if self._is_above(t):
                still = self._layer_above(True)
                if still is None:
                    continue
                t = t._replace(dy_lift=still.dy_lift, y1_lift=still.y1_lift)
            elif t.op == OP_TRANSLATE and t.dy_lift == -1 and t.dy_probe == NONE and t.panel == 1 and self._plain(t) in self.arena_keys:
                t = t._replace(dy_lift=0, y0_lift=0, y1_lift=0)
            elif pid in self.column_pids and self._is_column(t):
                # (a riser row's column in the layer space: its top piece goes on with the arena's bottom one, PC row y
                # at top row 240 + H + y. A stream copy keeps its lift here, as before.)
                t = t._replace(dy_lift=0)
            if t not in out:
                out.append(t)
        return 0 if out == ts else self._store(out)

    def _shows_row0(self, t, live=False):
        """{lift: whether t shows PC row 0 on its panel} over every whole lift a frame of the scene can have, or None
        when its numbers do not say it (a probe moves it or its rows, the hinge or a ride moves it, a live row cuts
        it). t's first row is PC row 0 at every lift (opens_at_row0): its rows [y0 + y0_lift L, y1 + y1_lift L), a
        cut's last PC row, and the panel's 240 rows. `live`: a cut at a live last row is left to the frame (the
        composer's T2_OPEN_LIVE: the piece shows nothing where that row is PC row 0 or above), and the answer is the
        rest of the numbers'."""
        if t.dy_probe != NONE or t.dy_hinge or t.flags & (T_ROWS_PROBE | T_RIDE) or (t.flags & T_CUT and t.cut1_row != NONE and not live):
            return None
        if self.close is not None:
            lo, hi = self.close['min'] - self.close['gap'], self.close['max'] - self.close['gap']
        else:
            lo, hi = self.lift_least(), self.lifts()[1]
        if self.x.one is not None:
            hi += ROWS + HINGE_MOST   # (a ride adds to the lift: compose.c, "The one-panel place")
        out = {}
        for L in range(lo, hi + 1):
            first, end = t.y0 + t.y0_lift * L, t.y1 + t.y1_lift * L
            if t.flags & T_CUT and t.cut1_row == NONE and t.cut1 != CUT_OPEN_HIGH:
                end = min(end, t.cut1 + t.dy0 + t.dy_lift * L)
            out[L] = min(end, ROWS) > max(first, 0)
        return out

    def _open_above(self, t, distinct=False):
        """t, a top-panel piece whose first row is PC row 0 (opens_at_row0), opened above PC row 0 under the
        bottom_edge "as_is": from the panel's first row in the frames where it shows PC row 0 itself, as it was in
        the others (rows above PC row 0 show only where they continue the same draw's
        piece on the top panel, at its offset; a fragment that floats alone is a picture defect, never "draw past
        the edge"). Its first row is y0' + y0_lift' L, which the composer holds to the panel (clipRows): 0 or under
        from the least lift that shows PC row 0 on, its own first row or past it under that. None: no frame shows PC
        row 0, or the frames that do are not every lift from one on, or the numbers do not fit the template, or a
        frame decides it. `distinct`: never (0, 0), the form a piece open at every lift has (_layer_up: not
        _layer_above's own template).
        A fixed band (rows [0, x) with x > 0 at every lift) shows PC row 0 at every lift, so it opens as before. A band
        bounded by the lift (rows [null, "lift"]: the sky shine, the soul-turn arena) holds no PC row at
        lift 0, so it opens only from lift 1 on: at lift 0 what is above PC row 0 would float alone (only fixed
        bands open unchanged).
        A piece whose cut ends at a live row (by_call's band piece, [open, least)) opens as the rest of its numbers say,
        marked T2_OPEN_LIVE: the composer shows it only in a frame whose cut is past PC row 0, where it continues the
        same draw's piece. Not one with a word of its own in flags2."""
        live = bool(t.flags & T_CUT and t.cut1_row != NONE)
        if live and t.flags2:
            return None
        shows = self._shows_row0(t, live)
        if not shows or not any(shows.values()):
            return None
        o = self._open_above_rows(t, shows, distinct)
        return o._replace(flags2=T2_OPEN_LIVE) if o is not None and live else o

    def _open_above_rows(self, t, shows, distinct):
        """_open_above's template for the lifts `shows` says show PC row 0, or None."""
        lifts = sorted(shows)
        if all(shows.values()):
            if not distinct:
                return t._replace(y0=0, y0_lift=0)
            if lifts[0] >= 0:
                return t._replace(y0=0, y0_lift=-1)   # (0 or under at every lift a frame has)
        dark = [L for L in lifts if not shows[L]]
        if dark and any(shows[L] for L in lifts if L < dark[-1]):
            return None   # (shown, then not: no one step)
        m = dark[-1] if dark else lifts[0] - 1   # the last lift that does not show PC row 0
        y0m = t.y0 + t.y0_lift * m
        k = min(t.y0_lift, -y0m, -1)
        a = y0m - k * m
        if not (-128 <= k <= 127 and -32768 <= a <= 32767):
            return None
        for L in lifts:
            first = a + k * L
            if (first > 0) if shows[L] else (first < t.y0 + t.y0_lift * L):
                return None
        return t._replace(y0=a, y0_lift=k)

    @staticmethod
    def opens_at_row0(t):
        """Whether t is a top-panel piece whose clip begins at PC row 0 at every lift (its rows' first is its offset's:
        the band, the tall arena's piece for the rows above the lift, a plane whose rows begin at PC row 0), and above
        the panel's first row: so a non-hazard's ink above PC row 0 is cut there. Not a piece that a probe, the hinge or
        a cut of its own at a PC row moves or ends (a declared cut stays as declared)."""
        return (t.op == OP_TRANSLATE and t.panel == 0 and bool(t.flags & T_ROWS) and not t.flags & (T_ROWS_PROBE | T_PROBE_LESS) and
                t.dy_probe == NONE and t.dy_hinge == 0 and (t.y0, t.y0_lift) == (t.dy0, t.dy_lift) and (t.y0 > 0 or t.y0_lift != 0) and
                not (t.flags & T_CUT and (t.cut0_row != NONE or t.cut0 != CUT_OPEN_LOW)))

    def cut_at_row0(self, t):
        """t as opens_at_row0 reads a piece, when t is a top-panel piece whose clip begins at PC row 0 by a declared cut
        of its own (a resolver's piece {"place": ..., "rows": [0, ...]}, a straddle's [0, ...]): the same piece with its
        cut's first row made its rows' (the rows a whole-panel piece has are the panel's). None for any other piece,
        and for one whose own rows begin under PC row 0 in some frame (the cut there is no cut of what it shows).
        In Split no effect drawn on the top screen is cut at PC row 0; open is the
        default, not a declaration, so a declared PC row 0 is the old screen's edge as a plane's first row is."""
        if (t.op != OP_TRANSLATE or t.panel != 0 or not t.flags & T_CUT or t.cut0_row != NONE or t.cut0 != 0 or
                t.flags & (T_ROWS_PROBE | T_PROBE_LESS) or t.dy_probe != NONE or t.dy_hinge != 0):
            return None
        if t.flags & T_ROWS and any(t.y0 + t.y0_lift * L > t.dy0 + t.dy_lift * L for L in self.lifts()):
            return None
        y1, y1_lift = (t.y1, t.y1_lift) if t.flags & T_ROWS else (ROWS, 0)
        view = t._replace(flags=t.flags | T_ROWS, y0=t.dy0, y0_lift=t.dy_lift, y1=y1, y1_lift=y1_lift, cut0=CUT_OPEN_LOW)
        if view.cut1_row == NONE and view.cut1 == CUT_OPEN_HIGH:
            view = view._replace(flags=view.flags & ~T_CUT)   # (no cut left: the rows say it all)
        return view if self.opens_at_row0(view) else None

    def probe_at_row0(self, t):
        """(t opened, the view _opening_meets reads) for a top-panel plane piece a probe moves whose rows are PC rows
        [0, y1 - dy0) at the probe's offset (a "dy": {"probe": ...} plane with "rows": [0, ...]: the finale's cast,
        front and speech_top), or None. Open, it is the same piece cut at the same last PC row and at no first one: its
        ink above PC row 0 shows on the panel's rows above the offset (compose.h: a CUT's rows are PC rows at the
        piece's offset, probe rows included). Only for a probe whose rows are at most PORT_PROBE_MOST's: from that
        offset the piece shows PC row 0 or the panel has no row above it, so what opens always continues
        the piece."""
        if (t.op != OP_TRANSLATE or t.panel != 0 or t.dy_probe == NONE or t.flags != T_ROWS | T_ROWS_PROBE or t.dy_lift or
                t.dy_hinge or t.y0 != t.dy0 or t.y0_lift or t.y1_lift or not t.dy0 < t.y1 <= t.dy0 + ROWS):
            return None
        most = PORT_PROBE_MOST.get(self.probe_names()[t.dy_probe])
        if most is None or t.dy0 + most >= ROWS:
            return None
        opened = t._replace(geom=GEOM_INTERSECT, flags=T_CUT, y0=0, y1=0, cut0=CUT_OPEN_LOW, cut1=t.y1 - t.dy0)
        top = t.dy0 + max(most, 0)
        return opened, t._replace(flags=T_ROWS, dy_probe=NONE, dy0=top, y0=top, y1=t.y1 + max(most, 0))

    def open_top(self):
        """Under the bottom_edge "as_is": a non-hazard's piece on the top panel is not cut at
        PC row 0 (opens_at_row0): its clip begins at the panel's first row, and the ink PC cuts at its view's edge shows
        above, at the band's offset (the release draws so,
        ctr_renderer.c). Each such template is opened in place, so every placement that has it has it open; a
        hazard's placement takes the template as it was (variant(), from top_opened: the bullet rule at the top). A
        piece opens only in the frames where it shows PC row 0 itself (_open_above),
        and is left as it is where its numbers cannot say so (top_kept_cut). A template is left as it is where, open,
        it would show a panel row another piece of one of its placements shows (one call blends a pixel once).
        A declared cut at PC row 0 opens so too (cut_at_row0), and so does a probe-moved
        plane's first row (probe_at_row0), for the non-hazards alone: a hazard's placement keeps them (cut_opened), and
        an effect declared "above_row0": "clip" is cut again by its class (variant()).
        Returns the count of templates opened."""
        opened, views = {}, {}
        for k, t in enumerate(self.templates):
            view = self.cut_at_row0(t)
            probed = self.probe_at_row0(t)
            if view is not None:
                o = self._open_above(view)
                if o is not None:
                    opened[k], views[k] = o, view
                else:
                    self.top_kept_cut += 1
            elif probed is not None:
                opened[k], views[k] = probed
            elif self.opens_at_row0(t):
                o = self._open_above(t)
                if o is not None:
                    opened[k] = o
                elif self._shows_row0(t) is None or any(self._shows_row0(t).values()):
                    self.top_kept_cut += 1

        cand = set(opened)
        changed = True
        while changed:
            changed = False
            for f, n in self.placements:
                # (an AFTER piece first: it gives way to the earlier piece it would meet, which then opens alone)
                for k in sorted((k for k in range(f, f + n) if k in cand), key=lambda k: (not self.templates[k].flags & T_AFTER, k)):
                    a = views.get(k, self.templates[k])
                    if any(self._opening_meets(a, views.get(q, b), q in cand) for q, b in enumerate(self.templates[f:f + n], f) if q != k):
                        cand.discard(k)
                        changed = True
        for k in sorted(cand):
            self.top_opened[k] = self.templates[k]
            self.templates[k] = opened[k]
            if k in views:
                self.cut_opened.add(k)
                # A piece cut at the lift ([0, "lift"]) has a whole twin for a draw that holds the view (_lift_whole),
                # cut at PC row 0 as it was: the opened piece's twin is that whole piece opened the same way.
                key = lambda t: t._replace(channel=0, flags=t.flags & ~T_AFTER, flags2=0)
                whole = self.lift_cuts.get(key(self.top_opened[k]))
                if whole is not None:
                    view = self.cut_at_row0(whole)
                    o = self._open_above(view) if view is not None else None
                    self.lift_cuts[key(opened[k])] = whole if o is None else o
        split = self._split_at_one(opened, views, cand)
        if cand or split:
            # (the same tuple is the same id: _store finds a placement by its pieces as they now are)
            ids = {}
            for q, (f, n) in enumerate(self.placements):
                ids.setdefault(tuple(self.templates[f:f + n]), q)
            self.placement_ids = ids
        return len(cand) + split

    def _split_at_one(self, opened, views, cand):
        """open_top's refusals that the one-panel place alone makes (the faders, the writer, the gun-arm lines
        beside the Hyper Goner's ride-only arena column piece).
        A refused piece k whose opening meets only pieces that the frames riding to the one-panel place show is split
        in two: a non-ride copy, opened (T_NOT_TOP: the frames that do not ride, above PC row 0 as every Split effect),
        and a ride-only copy, as it was (T_TOP_ONLY: in a ride, PC shows nothing above row 0 either, as on PC's own
        one-panel picture). The composer keeps exactly one of the two in each frame (compose.c buildPlacement: a frame
        rides or it does not). Each placement that has k gets the two in its place, in a range of its own at the
        templates' end (a template's index is its placement's: top_opened and cut_opened move with it). Returns the
        count of templates split."""
        if self.x.one is None:
            return 0
        split = {}
        for k in sorted(set(opened) - cand):
            t = self.templates[k]
            if t.flags & T_SIDES:
                continue
            view = views.get(k, t)
            a = view._replace(flags=view.flags | T_NOT_TOP)
            homes = [(f, n) for f, n in self.placements if f <= k < f + n]
            if homes and not any(self._opening_meets(a, views.get(q, b), q in cand) or
                                 (q in cand and self._opening_meets(views.get(q, b), a, True))
                                 for f, n in homes for q, b in enumerate(self.templates[f:f + n], f) if q != k):
                split[k] = opened[k]._replace(flags=opened[k].flags | T_NOT_TOP)
        if not split:
            return 0
        for q, (f, n) in enumerate(self.placements):
            if not any(f <= k < f + n for k in split):
                continue
            first, new = len(self.templates), []
            for i in range(f, f + n):
                if i in split:
                    new.append(self.templates[i]._replace(flags=self.templates[i].flags | T_TOP_ONLY))
                    self.top_opened[first + len(new)] = self.templates[i]._replace(flags=self.templates[i].flags | T_NOT_TOP)
                    if i in views:
                        self.cut_opened.add(first + len(new))
                    new.append(split[i])
                    continue
                if i in self.top_opened:
                    self.top_opened[first + len(new)] = self.top_opened[i]
                if i in self.cut_opened:
                    self.cut_opened.add(first + len(new))
                new.append(self.templates[i])
            self.templates.extend(new)
            self.placements[q] = (first, len(new))
        return len(split)

    def _open_effect(self, ts):
        """An effect's placement `ts` in a scene without the bottom_edge "as_is" (variant()'s "effect_low";
        open above PC row 0 is every Split scene's default): each top-panel piece open_top would
        open, opened so, unless open it would show a panel row another piece of the placement shows."""
        views, opened = {}, {}
        for i, t in enumerate(ts):
            probed = self.probe_at_row0(t)
            if probed is not None:
                opened[i], views[i] = probed
                continue
            view = self.cut_at_row0(t) or (t if self.opens_at_row0(t) else None)
            o = self._open_above(view) if view is not None else None
            if o is not None:
                views[i], opened[i] = view, o
        cand = set(opened)
        changed = True
        while changed:
            changed = False
            for i in sorted(cand, key=lambda i: (not ts[i].flags & T_AFTER, i)):
                if any(self._opening_meets(views[i], views.get(j, b), j in cand) for j, b in enumerate(ts) if j != i):
                    cand.discard(i)
                    changed = True
        return [opened[i] if i in cand else t for i, t in enumerate(ts)]

    def _opening_meets(self, a, b, both):
        """Whether a, opened (open_top), can show a panel row that b, another piece of one of its placements, can show
        too in some frame: one call would blend a pixel twice. The rows opening adds are a's above its first row, at any
        lift a frame has (a ride to the one-panel place included). b open too (`both`), b with no rows of its own (the
        whole panel), rows a probe moves, or a an AFTER piece (the rows the others leave it would change: an earlier
        piece that began at or under a's old first row would be in the middle of it, compose.c templatePiece): it can.
        A cut of b's own is not counted (it can only leave b fewer rows). b an AFTER piece is read by its rows
        (row0open): one whose rows never reach the rows a adds takes from a, opened as before, the rows from a's end
        (a still begins at or above b's first row), so it shows what it showed; the boundary stays b's first row."""
        if a.panel != b.panel and PANEL_EACH not in (a.panel, b.panel):
            return False
        if a.channel & 3 and b.channel & 3 and (a.channel ^ b.channel) & 3:
            return False   # the two copies of the enemy plane: no frame shows both
        if {a.flags & T_SIDES, b.flags & T_SIDES} == {T_TOP_ONLY, T_NOT_TOP}:
            return False   # one of each side of the one-panel place
        if both or a.flags & T_AFTER or not b.flags & T_ROWS or b.flags & T_ROWS_PROBE:
            return True
        lo, hi = self.lifts()
        if self.x.one is not None:
            hi += ROWS + HINGE_MOST
        added = max(a.y0 + a.y0_lift * L for L in (lo, hi))
        return min(b.y0 + b.y0_lift * L for L in (lo, hi)) < added

    def fold_low_cuts(self):
        """Over the finished scene: a cut piece whose low side is open (cut0 COMPOSE_CUT_OPEN_LOW, no live row) and
        which shows no PC row under 0 in any frame is written with its cut at PC row 0, the form _pc_rows gives an
        arena piece. The two clip the same rows in every frame, so the composer places the same pieces, but the
        scene's bound counts templates (frame_clips, compose.c's admission alike): written two ways, one clip is
        counted twice, and an AFTER piece after each is counted twice more. (For example,
        by_call's band piece cut [open, least) beside the effect's cut [0, least) of the same piece took
        test_tallcut's 96-template scene to 31 clips, over 30; folding reduces it to 24.)
        The rows a piece shows are taken over the widest the scene allows (lifts()'s least, the ride to the
        one-panel place, the hinge's 0 to HINGE_MOST rows, a panel's whole 240 rows for a piece without rows of its
        own), so a piece that could show a row under PC 0 in some frame keeps its open side. A piece a probe moves,
        that rides, or whose rows a probe gives is left as it is. Returns the count of templates written."""
        lifts = self.lifts()
        lo, hi = lifts[0], lifts[1] + (ROWS + HINGE_MOST if self.x.one is not None else 0)
        n = 0
        for k, t in enumerate(self.templates):
            if (not t.flags & T_CUT or t.cut0 != CUT_OPEN_LOW or t.cut0_row != NONE or t.op != OP_TRANSLATE or
                    t.panel not in (0, 1) or t.dy_probe != NONE or t.flags & (T_ROWS_PROBE | T_RIDE)):
                continue
            low = min((t.y0 + t.y0_lift * L if t.flags & T_ROWS else 0) - (t.dy0 + t.dy_lift * L + t.dy_hinge * h)
                      for L in (lo, hi) for h in ((0, HINGE_MOST) if t.dy_hinge else (0,)))
            if low >= 0:
                self.templates[k] = t._replace(cut0=0)
                n += 1
        for first, count in self.placements:
            pieces = self.templates[first:first + count]
            if len({t._replace(flags2=0) for t in pieces}) != len(pieces):
                raise ValueError('%s: a placement names one piece twice, once cut open under PC row 0 and once at it: one '
                                 'call would blend a pixel twice' % self.where)
        return n

    def _pc_rows(self, t, above=True, planes=False):
        """An arena piece cut to the PC rows the game shows, on each side it could pass. `above` False: only at the
        image's last row (PC row 240 is the first it does not show). `planes` (an effect's cut, variant()): a piece at
        a constant offset (a named plane's, not the lift's) is cut too (uncut, a one-offset plane
        at dy -40 shows PC rows 240 to 280 on the bottom panel)."""
        if t.flags2 == T2_SEAM_MIRROR:
            return t   # the flipped game rectangle is already exactly PC rows [0, 240)
        const = planes and t.dy_lift == 0 and t.dy_probe == NONE and not t.flags & T_RIDE   # (a riding piece moves)
        if t.flags2 & T2_REPEAT:
            # A piece that repeats its call ("repeat", rev 19) shows its rows by its own declared rule: the call's rows
            # [-P, 240 + P) at its offset and its edge tiles past them (compose.h, Compose_repeatCopies). No edge cut.
            return t
        if t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.dy_probe != NONE or (
                (t.dy_lift, t.dy_hinge) not in ((-1, 0), (-1, 1)) and not const):
            return t
        if self._plain(t) not in self.arena_keys and (t.panel, t.dy_hinge) != (0, 1) and not const:
            return t
        lifts, hinge = self.lifts(), (0, 128)
        if self.x.one is not None:
            # A frame that rides to the one-panel place adds the ride to the lift, up to 240 and the hinge's rows
            # (compose.c, "The one-panel place"): a constant rest lift is not the most.
            lifts = (lifts[0], lifts[1] + ROWS + HINGE_MOST)
        if t.flags & T_ROWS:
            ends = [(t.y0 + t.y0_lift * L, t.y1 + t.y1_lift * L, L) for L in lifts]
        else:
            ends = [(0, ROWS, L) for L in lifts]
        low = min(y0 - (t.dy0 + t.dy_lift * L + t.dy_hinge * h) for y0, _y1, L in ends for h in hinge)
        high = max(y1 - (t.dy0 + t.dy_lift * L + t.dy_hinge * h) for _y0, y1, L in ends for h in hinge)
        cut0, cut1, r0, r1 = (t.cut0, t.cut1, t.cut0_row, t.cut1_row) if t.flags & T_CUT else (CUT_OPEN_LOW, CUT_OPEN_HIGH, NONE, NONE)
        if above and low < 0 and r0 == NONE:
            cut0 = max(cut0, 0)
        if high > ROWS and r1 == NONE:
            cut1 = min(cut1, ROWS)
        if not t.flags & T_CUT and (cut0, cut1) == (CUT_OPEN_LOW, CUT_OPEN_HIGH):
            return t
        if cut0 == CUT_OPEN_LOW and r0 == NONE:
            # A cut piece that shows no PC row under 0 at any lift a frame has (lift_least; lifts() may be wider):
            # open there or at PC row 0 is one clip in every frame, so the two are one template, the one an effect's
            # piece and a cut [0, r1) have (compose.c keeps a frame's clip once by its rectangle, but the scene's
            # bound counts templates: frame_clips. G255 was refused at 32, rev 14 on main's declarations).
            least = (max(lifts[0], self.lift_least()), lifts[1])
            ends = [(t.y0 + t.y0_lift * L if t.flags & T_ROWS else 0, L) for L in least]
            if min(y0 - (t.dy0 + t.dy_lift * L + t.dy_hinge * h) for y0, L in ends for h in hinge) >= 0:
                cut0 = 0
        if t.flags & T_CUT and (cut0, cut1) == (t.cut0, t.cut1):
            return t
        return t._replace(geom=GEOM_INTERSECT, flags=t.flags | T_CUT, cut0=cut0, cut1=cut1, cut0_row=r0, cut1_row=r1)

    def _kept_at_240(self, stays):
        """The rows that extend past PC row 240, their placements and `stay` twins. Mirror rewrites columns only."""
        vertical = (compose_phases.EXTENDS['reflect'], compose_phases.EXTENDS['panel_bottom'])
        kept_rows = [i for i, r in enumerate(self.rows) if (r[19] & EXTEND_GEOMETRY) in vertical]
        keep = {q for i in kept_rows for q in self.branches(i) if q != NONE}
        keep |= {stays[q] for q in keep if q in stays}
        return kept_rows, keep

    def as_is_at_240(self, stays):
        """The scene under the bottom_edge "as_is": end_at_240 is not run, and nothing changes. Returns what the sidecar
        says of it: the declared ids of the resolvers that extend (end_at_240's), and the count of pieces the step
        would have cut: end_at_240 run on a copy of the scene's tables, and each of this scene's templates counted once
        when its placement's copy (the placement a row without "extend" was given in its place, when the step divided
        a shared one) has another template at its slot (a placement an "extend" row shares is counted too, as the
        step cuts the other row's copy). The observers' templates are held, as the step holds
        them (held_at_240, which build_scene sets)."""
        trial = copy.copy(self)
        trial.rows, trial.templates, trial.placements = list(self.rows), list(self.templates), list(self.placements)
        moved, kept = trial.end_at_240(dict(stays), set(getattr(self, 'held_at_240', ())))
        cut = set()
        for q, (first, count) in enumerate(self.placements):
            after, length = trial.placements[moved.get(q, q)]
            cut.update(first + k for k in range(min(count, length)) if self.templates[first + k] != trial.templates[after + k])
        return kept, len(cut)

    def end_at_240(self, stays, held):
        """Every arena piece ends before PC row 240, whatever its class (layout revision 14). Under a lift L the
        bottom panel's rows from 240 - L down are PC rows 240 on, which PC does not show: a draw there was on the
        panel, over the HUD's rows in the layer space. (An effect's pieces were cut so already: variant().)
        The exception is declared: the placements of a resolver with "extend", whose rows past PC's image are the
        extension's own. Their pieces stay as they are, their `stay` twins too, and so do the templates in `held`
        (an observer's: it reads its plane whole).
        The last step of a scene, after what a draw can reach, the observers' proofs and the twins were worked out: a
        cut piece shows no row it did not show. A piece is cut in place; a placement that an "extend" row shares
        with another row is divided first (the other row gets its own), and one that shares a template with a kept
        or held piece gets templates of its own. (The two pieces of a two_endpoint row are the composer's to cut:
        resolveTwo.) Returns what each id in `stays` and the default became ({old: new}, for the ids that moved)
        and the declared ids of the resolvers kept, in order."""
        kept_rows, keep = self._kept_at_240(stays)

        def cut(q):
            first, count = self.placements[q]
            return [self._pc_rows(t, above=False) for t in self.templates[first:first + count]]

        def differs(q):
            first, count = self.placements[q]
            return cut(q) != self.templates[first:first + count]

        # A kept placement that a row without "extend" gives too (or the default, or a twin of one that is not
        # kept): that row's draws end at PC row 240, so it gets a placement of its own.
        moved = {}

        def own(q):
            if q in keep and differs(q):
                if q not in moved:
                    moved[q] = len(self.placements)
                    self.placements.append(self.placements[q])
                    if q in stays:
                        stays[moved[q]] = own(stays[q])
                return moved[q]
            return q

        for i, r in enumerate(self.rows):
            if i not in kept_rows:
                self.rows[i] = r[:5] + tuple(q if q == NONE else own(q) for q in r[5:9]) + r[9:]
        self.default = own(self.default)
        for q in [q for q in stays if q not in keep]:
            stays[q] = own(stays[q])
        fixed = set(held)
        for q in keep:
            fixed.update(range(self.placements[q][0], sum(self.placements[q])))
        for q in range(len(self.placements)):
            if q in keep:
                continue
            first, count = self.placements[q]
            new = cut(q)
            if new == self.templates[first:first + count]:
                continue
            if fixed.intersection(range(first, first + count)):
                self.placements[q] = (len(self.templates), count)
                self.templates.extend(new)
            else:
                self.templates[first:first + count] = new
        # (a two_endpoint row's ends are templates it takes the offsets of alone: a cut changes nothing for it)
        return moved, list(dict.fromkeys(self._declared(self.row_ids[i]) for i in kept_rows))

    def elide_over_cap(self, chains, stays, keep, always, game_only):
        """A scene over the placement bound only (MAX_PLACEMENTS; a scene within it is never changed): leave out
        placements that no draw is answered by and whose being in a frame's reach another kept placement already
        gives, until the scene is within the bound (one scene's lights and plus-bomb column take
        33). A placement P is left out only when all of these hold:
          - every template of it repeats its call (T2_REPEAT), and it is not placement 0 or 1, the default, a `stay`
            or one's twin, or in `keep` (the margin's band, the group plane);
          - its first template gives a piece in every composed frame (sure_piece): one panel of its own, no channel,
            no probe, no rows, cut, side or AFTER, at no column offset (or panel wide), in a scene that is not
            game-only (ENTRY_BELOW). So P's first piece is a REPEAT piece on a panel in every frame, and twocamspec.c
            tcsAnswer routes P REPEAT, never CAMERAS: a P whose templates all gave no piece would be a CAMERAS
            answer with mask 0, which sets HOOK_MASK (compose.c can drop a template's piece for an
            inactive panel, a channel at alpha 0, an empty clip or the other side);
          - every row that names it is in no object's chain and is no row's excursion twin or retained fill (no draw
            is ever answered by it: compose.c's walk and twin follow only those), is FIXED or PIECES with P as its one
            place (specRowPlaces 1), and neither is an excursion row nor extends;
          - for each such row R, another placement W that is kept (not left out, and not left out later) starts with
            P's templates, identically, and is in reach whenever R is on: W is in `always` (the default, the margin's
            band) or a row that R being on turns on (no condition, or R's own WHEN/WHEN_NOT/NODE and probe; neither
            TWO_ENDPOINT) names W in a place the composer reads.
        Then each frame's reach without P differs from the reach with it only by P (compose.c Compose_framePlaces),
        and in every frame P and W are both routed REPEAT by the same first piece (compose.c addPiece builds a
        placement's pieces from its own templates alone), so the two-camera specials' route classes, hooks, cameras
        and seats of the frame are the same (a REPEAT route sets its route bit and no camera, seat or hook of its
        own). The rows that named P name COMPOSE_PACK_NONE (placeOk takes it for any kind), P's templates stay where
        they are, and the table is renumbered (rows, the default, stays, the moved sets). Fewer such placements than
        the scene is over by: nothing changes, and the bound refuses the scene. Returns {old id: new id} of the kept
        placements, or {} when nothing changed; self.elided lists (P, rows, W)."""
        self.elided = []
        need = len(self.placements) - MAX_PLACEMENTS
        if need <= 0:
            return {}
        count = len(self.rows)
        reached = {r for rows in chains.values() for r in rows}
        for r in self.rows:
            if (r[12] >> 7 or r[19] & EXTEND_RETAIN) and r[13] < count:
                reached.add(r[13])   # (compose.c Compose_framePlaces' twin; a retained draw's fill row)
        condition = R_WHEN | R_WHEN_NOT | R_NODE

        def read(r):   # compose.c specRowPlaces
            k = r[0]
            return r[5:5 + (2 if k in (INSTANCE_ROW, COVER) else (4 if r[2] & R_STRADDLE else 3) if k == CALL_BOUNDS else 1)]

        def turns_on(a, b):   # row a on: row b on (compose.c, the frame's `on`)
            if b[0] == TWO_ENDPOINT:
                return False
            return not b[2] & condition or (a[2] & condition, a[3]) == (b[2] & condition, b[3])

        def pieces(q):
            first, n = self.placements[q]
            return self.templates[first:first + n]

        def sure_piece(t):   # compose.c buildPlacement, templatePiece, templatePlace: a piece in every composed frame
            return (not game_only and t.panel in (0, 1) and t.channel == 0 and t.dy_probe == NONE and t.dx == 0 and
                    not t.flags & (T_ROWS | T_ROWS_PROBE | T_CUT | T_SIDES | T_AFTER))

        naming = {}
        for i, r in enumerate(self.rows):
            for q in r[5:9]:
                if q != NONE:
                    naming.setdefault(q, []).append(i)
        barred = {0, 1, self.default} | set(keep) | set(stays) | set(stays.values())
        drop, witnesses = [], set()
        for p in range(len(self.placements)):
            if len(drop) == need:
                break
            own = pieces(p)
            if (p in barred or p in witnesses or p not in naming or not own or not all(t.flags2 & T2_REPEAT for t in own) or
                    not sure_piece(own[0])):
                continue
            found = []
            for i in naming[p]:
                r = self.rows[i]
                if (i in reached or r[0] not in (FIXED, PIECES) or r[5] != p or any(q != NONE for q in r[6:9]) or
                        r[12] >> 7 or r[19]):
                    break
                w = next((w for w in range(len(self.placements)) if w != p and w not in drop and pieces(w)[:len(own)] == own and
                          (w in always or any(w in read(self.rows[j]) and turns_on(r, self.rows[j]) for j in naming.get(w, ())))), None)
                if w is None:
                    break
                found.append((i, w))
            else:
                drop.append(p)
                witnesses.update(w for _i, w in found)
                self.elided.append((p, [i for i, _w in found], sorted({w for _i, w in found})))
        if len(drop) < need:
            self.elided = []
            return {}
        kept = [q for q in range(len(self.placements)) if q not in drop]
        new = {q: k for k, q in enumerate(kept)}
        self.placements = [self.placements[q] for q in kept]
        self.rows = [r[:5] + tuple(NONE if q == NONE or q in drop else new[q] for q in r[5:9]) + r[9:] for r in self.rows]
        self.default = new[self.default]
        moved = {new[q]: new[v] for q, v in stays.items()}
        stays.clear()
        stays.update(moved)
        self.hazard_moved = {new[q] for q in self.hazard_moved if q in new}
        self.hazard_as_placed = {new[q] for q in self.hazard_as_placed if q in new}
        self.stream_moved = {new[q] for q in self.stream_moved if q in new}
        return new

    def first_pc_row(self, t, hinge):
        """The least PC row a piece can show at this many hinge rows, over the lifts the scene's frames can have
        (lifts()), or None when a frame decides it (a probe moves the piece or its rows, a live row cuts it). Its
        first panel row is the frame's (0) or its rows' own; PC row y is at panel row y + dy."""
        if t.dy_probe != NONE or t.flags & T_ROWS_PROBE or (t.flags & T_CUT and t.cut0_row != NONE):
            return None
        a, b = (t.y0, t.y0_lift) if t.flags & T_ROWS else (0, 0)
        c, d = t.dy0 + t.dy_hinge * hinge, t.dy_lift
        lo, hi = self.lifts()
        # max(0, a + b L) - (c + d L) is convex in L: its least is at an end of the range or where a + b L is 0
        at = [lo, hi] + ([-a / b] if b and lo < -a / b < hi else [])
        least = min(max(0, a + b * L) - (c + d * L) for L in at)
        return max(least, t.cut0) if t.flags & T_CUT else least

    def never_lands(self, templates):
        """A hinge (0 to HINGE_MOST rows) at which no piece of `templates` that lands a hazard (CH_LANDS) shows a PC
        row above 240 at any lift: a hazard placed by them never lands there, and its top copy never shows. None
        when there is no such hinge, or a frame decides a piece's rows, or no piece lands (a hazard that is on the
        top panel alone: info's "top_only")."""
        lands = [t for t in templates if t.channel & CH_LANDS]
        if not lands:
            return None
        for hinge in range(HINGE_MOST + 1):
            shows = [self.lands_somewhere(t, hinge) for t in lands]
            if None in shows:
                return None
            if not any(shows):
                return hinge
        return None

    def lands_somewhere(self, t, hinge):
        """Whether the piece shows a PC row above 240 at some lift the scene's frames can have (lifts()), at this many
        hinge rows: a row past its first and before its own end (a piece whose first row is
        under 240 but past the end of its rows shows none). None when a frame decides it, as for first_pc_row.
        PC rows shown: [max(first terms), min(end terms)), each term linear in the lift L; the width is concave
        piecewise linear in L, so its most is at an end of the range or where two terms of one side meet (lifts are
        whole rows: the floor and ceiling of such a meeting)."""
        if t.dy_probe != NONE or t.flags & T_ROWS_PROBE or (t.flags & T_CUT and t.cut0_row != NONE):
            return None
        c, d = t.dy0 + t.dy_hinge * hinge, t.dy_lift
        lows, highs = [(-c, -d)], [(ROWS - c, -d)]   # (value at L = 0, per lift row)
        # PC row 240 ends what a piece shows under end_at_240. Under "as_is" the draws run to the bottom panel's edge,
        # so a piece lands a hazard on any PC row it shows there (otherwise a hazard at PC 260 on a
        # declared plane that opens below 240 would be moved to the arena, 217 rows too low).
        if self.bottom != 'as_is':
            highs.append((ROWS, 0))
        if t.flags & T_ROWS:
            lows.append((t.y0 - c, t.y0_lift - d))
            highs.append((t.y1 - c, t.y1_lift - d))
        if t.flags & T_CUT:
            if t.cut0 != CUT_OPEN_LOW:
                lows.append((t.cut0, 0))
            if t.cut1_row != NONE:
                # (a live row: the least of its number and its probes' rows, so at most the number, which some frame
                # has: compose.c frameRow. The template's own cut1 is then no row)
                highs.append((self.live_rows[t.cut1_row][0], 0))
            elif t.cut1 != CUT_OPEN_HIGH:
                highs.append((t.cut1, 0))
        lo, hi = self.lifts()
        at = {lo, hi}
        for side in (lows, highs):
            for i, (a1, m1) in enumerate(side):
                for a2, m2 in side[i + 1:]:
                    if m1 != m2:
                        x = (a2 - a1) / (m1 - m2)
                        at.update(L for L in (math.floor(x), math.ceil(x)) if lo <= L <= hi)
        return any(min(a + m * L for a, m in highs) > max(a + m * L for a, m in lows) for L in at)

    def _declared(self, rid):
        """The declared resolver a row of the builder's is made from ('X~hazard', a class's variant of X: X)."""
        while '~' in rid:
            parent, tail = rid.rsplit('~', 1)
            # A closed or excursion copy can exist without the plain class copy.
            if parent not in self.row_ids and tail in ('incoming', 'excursion') and '~' in parent:
                parent = parent.rsplit('~', 1)[0]
            if parent not in self.row_ids:
                break
            rid = parent
        return rid

    def cut_pieces(self, spec):
        """The "pieces" kind's placement: a list of cut pieces."""
        if not isinstance(spec, list) or not spec or not all(isinstance(p, dict) for p in spec):
            raise ValueError('%s: bad pieces %r' % (self.where, spec))
        return self.place(spec)

    # --- classes ---
    def class_keys(self, where, r):
        """The class keys of a resolver or of a "classes" row, checked: {"class": "actor" | "hazard" | "effect" with a
        "case"; "top_copy": "after_bottom" | "always" | "never" | "stream" | "stream_pop_in" and "above_row0": "show" |
        "clip", each with a "ruling" (an effect heeds "stream" alone; an actor is never on the stream, and
        "stream_pop_in" is a hazard's alone: its latch is the hazard's landed bit); "linger": "off" |
        "to_panel_edge" | "at_step" | "past_row_240" (add_resolver has what the last three need)}."""
        cls = {k: r[k] for k in CLASS_KEYS if k in r}
        if not cls:
            return cls
        if (cls.get('class', 'actor') not in ('actor', 'hazard', 'effect') or cls.get('top_copy', 'always') not in ('after_bottom', 'always', 'never') + STREAM_MODES or
                cls.get('above_row0', 'show') not in ('show', 'clip') or not isinstance(cls.get('case', ''), str) or
                not isinstance(cls.get('ruling', ''), str)):
            raise ValueError('%s: bad class keys %r' % (where, cls))
        if cls.get('class') in ('actor', 'effect') and not cls.get('case', '').strip():
            raise ValueError('%s: class %r needs a case (what shows that no part of the draw that can hurt is treated as '
                             'something else)' % (where, cls['class']))
        # ("clip" too: it cuts an effect at PC row 0, where no effect may be cut)
        if ('top_copy' in cls or 'above_row0' in cls) and not cls.get('ruling', '').strip():
            raise ValueError('%s: top_copy and above_row0 ("show" or "clip") each need a ruling' % where)
        if cls.get('linger', 'off') not in ('off',) + tuple(LINGER_AT):
            raise ValueError('%s: bad linger %r ("off", "to_panel_edge", "at_step" or "past_row_240")' % (where, cls['linger']))
        return cls

    def object_classes(self, spec):
        """The scene's "classes": [{"objects": [...], class keys}]: what each object (and its children) is, whichever
        row places it (an entry's too). The first row to name an object says it."""
        out = {}
        if not isinstance(spec, list):
            raise ValueError('%s: bad classes' % self.where)
        for i, row in enumerate(spec):
            where = '%s: classes %d' % (self.where, i)
            if not isinstance(row, dict) or set(row) - set(CLASS_KEYS) != {'objects'} or not isinstance(row['objects'], list) or not row['objects']:
                raise ValueError('%s: {"objects": [...]} and class keys' % where)
            cls = self.class_keys(where, row)
            if not cls:
                raise ValueError('%s: no class key' % where)
            if cls.get('linger', 'off') != 'off':
                raise ValueError('%s: linger is a resolver\'s: the copy is of the draws that row places' % where)
            for name in row['objects']:
                for obj in self.lookup.family(name):
                    out.setdefault(obj, cls)
        return out

    # --- resolvers ---
    def line_flags(self, at=True, past=False):
        return (R_AT_LINE if at and 'line' in self.live_names else 0) | (R_PAST_LINE if past and 'band' in self.live_names else 0)

    def add_row(self, rid, objects, kind, event=0xFF, flags=0, when=0, sprite=-1, place=(NONE,) * 4, at=0, past=0, slack=0.0,
                ends=(0, 0, 0, 0), bounds=0, two=0, call=0, extend=0, texels=(0, 0)):
        if len(self.rows) >= MAX_RESOLVERS:
            raise ValueError('%s: more than %d resolvers' % (self.where, MAX_RESOLVERS))
        self.rows.append((kind, event, flags, when, sprite) + tuple(place) + (at, past, slack) + tuple(ends) +
                         (bounds, two, call, extend, texels[0] | texels[1] << 16))
        self.row_ids.append(rid)
        self.row_objects.append(objects)
        return len(self.rows) - 1

    def fill_texels(self, sprite):
        """How a sprite takes a fill (ComposePackResolver.texelsW, texelsH; compose.h, "A sprite as a fill"): every
        frame of it one colour, read from the game's texels, or the size of its frames in texels (the view must then
        lie inside one texel when it is drawn). Cannot: its texels are not read, or the game draws them filtered."""
        facts = getattr(self.names, 'facts', None)
        if facts is None:
            raise compose_code.Cannot('this data gives no texels')
        if facts.filtered:
            raise compose_code.Cannot('the game draws its textures filtered and none of its code turns that off: a texel\'s '
                                      'edge is blended with its neighbour')
        frames = facts.frames(sprite)
        if compose_texels.not_one_colour(frames) is None:
            return TEXELS_ANY, TEXELS_ANY
        sizes = {f[:2] for f in frames}
        if len(sizes) != 1 or not all(0 < v < TEXELS_ANY for v in next(iter(sizes))):
            raise compose_code.Cannot('its frames have no one size')
        return next(iter(sizes))

    def _mirror_angles(self, where, members):
        """Mirror uses the default sprite draw, with a constant upright or half-turned angle in its own events."""
        facts = self.names.facts
        scripts = {s for s in facts.scripts if s}
        for obj in sorted(members):
            name = self.names.objects[obj]
            angles = set()
            try:
                if compose_code.site_set(facts, self.lookup.ancestors, obj, self.names.objects.__getitem__):
                    raise compose_code.Cannot('has an explicit draw; needs the default sprite draw')
                for entry, fn in compose_code._events(facts, self.lookup, obj):
                    before = fn.run()
                    if facts.native(entry) is not None or any(call in scripts or call in compose_code.SCRIPT_CALLS
                                                              for _, call, _ in fn.calls(before)):
                        raise compose_code.Cannot('%s can change its angle outside the object events' % entry)
                    for _, scope, var, index, value in fn.stores(before):
                        if var != 'image_angle' or scope in ('global', 'local', 'arg'):
                            continue
                        if scope != 'self' or index is not None or value not in (('k', 0), ('k', 180)):
                            raise compose_code.Cannot('%s does not set image_angle to 0 or 180' % entry)
                        angles.add(value[1])
                if len(angles) > 1:
                    raise compose_code.Cannot('does not keep one image_angle')
            except compose_code.Cannot as e:
                raise ValueError('%s: mirror_left: %s %s' % (where, name, e)) from e

    def add_resolver(self, r, index, source):
        """The resolver's rows (a cover whose `then` is a fill has one more for each sprite that can take the fill),
        or None: the scene's switches leave it out."""
        where = '%s: resolver %s' % (self.where, r.get('id', index) if isinstance(r, dict) else index)
        if not isinstance(r, dict):
            raise ValueError('%s: not an object' % where)
        if set(r) - RESOLVER_KEYS:
            raise ValueError('%s: bad keys %s' % (where, sorted(set(r) - RESOLVER_KEYS)))
        if r.get('kind') not in KINDS:
            raise ValueError('%s: bad kind %r' % (where, r.get('kind')))
        # Before the switches: a scene's row with the key is refused whether or not a switch
        # leaves it out, as a bad key is.
        if 'yield' in r and (r['yield'] != 'entry' or source != 'every'):
            raise ValueError('%s: "yield": "entry" is of an every-room row (it gives way to a scene\'s own entry class)'
                             % where)
        members = _resolver_objects(self.lookup, r, where) if 'exact_objects' in r else None
        if not self.x.switched(r, 'resolver %s' % r.get('id', index)):
            return None
        kind = r['kind']
        extra = set(r) - COMMON_KEYS - KIND_KEYS[kind]
        if extra:
            raise ValueError('%s: %s does not take %s' % (where, kind, sorted(extra)))
        rid = r.get('id', '%s/%d' % (source, index))
        if not isinstance(rid, str) or not rid or rid in self.row_ids:
            raise ValueError('%s: bad or repeated id' % where)
        if members is None:
            members = _resolver_objects(self.lookup, r, where)
        if (not isinstance(r.get('event', 'draw'), str) or not isinstance(r.get('bounds', 'unknown'), str) or
                r.get('event', 'draw') not in EVENTS or r.get('bounds', 'unknown') not in BOUNDS):
            raise ValueError('%s: bad event or bounds' % where)
        flags, when, sprite, call = 0, 0, -1, 0
        if 'call' in r:
            if not isinstance(r['call'], str) or r['call'] not in CALLS:
                raise ValueError('%s: bad call %r (%s)' % (where, r['call'], ', '.join(CALLS)))
            flags, call = flags | R_CALL, CALLS[r['call']]
        if 'sprite' in r:
            flags, sprite = flags | R_SPRITE, self.lookup.sprite(r['sprite'])
            if not 0 <= sprite < KEY_NO_SPRITE:
                raise ValueError('%s: sprite %s is the data\'s sprite %d, and a row names one from 0 to %d' %
                                 (where, r['sprite'], sprite, KEY_NO_SPRITE - 1))
        if 'phase' in r or ('when' in r and (not isinstance(r['when'], str) or r['when'] == 'hold_resumed')):
            # A predicate, the phases it holds in, or both: one node, worked out once a frame.
            if 'when' in r:
                self.x.frame_reads.append(('resolver %s when' % rid, self.x.uses(r['when'], 'resolver %s when' % rid)))
            parts = ([self.x.node(r['when'], 'resolver %s when' % rid)] if 'when' in r else []) + \
                    ([self.x.phase_node(r['phase'], 'resolver %s' % rid)] if 'phase' in r else [])
            when = parts[0] if len(parts) == 1 else self.x._add(compose_phases.N_ALL, parts[0], parts[1])
            flags |= R_NODE
        elif 'when' in r:
            w = r['when']
            if not isinstance(w, str) or not self.has(w.lstrip('!')) or w.startswith('!!'):
                raise ValueError('%s: when names no declared probe: %r' % (where, w))
            flags, when = flags | (R_WHEN_NOT if w.startswith('!') else R_WHEN), self.read(w.lstrip('!'), 'resolver %s when' % rid)
            self.x.frame_reads.append(('resolver %s when' % rid, {w.lstrip('!')}))
        retain = RETAIN_FORMS.get(r.get('extend'))
        if r.get('extend', 'reflect') not in compose_phases.EXTENDS and retain is None:
            raise ValueError('%s: bad extend %r (%s)' % (where, r.get('extend'), ', '.join(list(compose_phases.EXTENDS) + list(RETAIN_FORMS))))
        if retain is not None and (kind != 'fixed' or not isinstance(r.get('fill'), str) or 'copy' in r):
            raise ValueError('%s: extend %r is of a fixed resolver without "copy", with "fill" the id of the scene\'s cover '
                             'whose `then` is the fill its last draw goes under' % (where, r['extend']))
        mirror = r.get('extend') == 'mirror_left'
        if mirror:
            if kind != 'fixed' or r.get('call') != 'sprite':
                raise ValueError('%s: mirror_left is a fixed whole-sprite resolver' % where)
            if r.get('linger', 'off') != 'off' or 'fill' in r:
                raise ValueError('%s: mirror_left cannot linger or retain a draw' % where)
        if 'fill' in r and retain is None:
            raise ValueError('%s: "fill" is of a resolver whose extend keeps its last draw (%s)' % (where, ', '.join(RETAIN_FORMS)))
        if 'extend' in r:
            names = r.get('objects')
            odd = [n for n in names or [None] if (self.group, n, r['extend']) not in EXTEND_RULED]
            if odd:
                raise ValueError('%s: extend %r for %s in group %s, which no ruling gives it (ruled: %s)' % (
                                     where, r['extend'], ', '.join(map(str, odd)), self.group,
                                     '; '.join('G%s %s %s' % k for k in sorted(EXTEND_RULED, key=str))))
        if mirror:
            self._mirror_angles(where, members)
        # A row the frame works out (the line, and the band under close_seam) is named, never a number.
        flags |= ((R_AT_LINE if isinstance(r.get('at'), str) and r['at'] in self.live_names else 0) |
                  (R_PAST_LINE if isinstance(r.get('past'), str) and r['past'] in self.live_names else 0))
        common = dict(event=EVENTS[r.get('event', 'draw')], flags=flags, when=when, sprite=sprite, call=call,
                      bounds=BOUNDS[r.get('bounds', 'unknown')], extend=compose_phases.EXTENDS.get(r.get('extend'), 0))
        if retain is not None:
            common['extend'] = EXTEND_RETAIN
        cls = self.class_keys(where, r)
        column = r.get('hazard_top')
        if column is not None:
            # One declared riser row's Top continuation is the stacked column, in the layer space
            # (a riser leaving Bottom crosses the hinge and comes out at Top's bottom edge).
            # Every other row of the scene keeps the band. The tall space says it for its arena; a close seam's band
            # follows the lift by its own gap, its hinge model.
            if column != 'column' or cls.get('class') != 'hazard':
                raise ValueError('%s: "hazard_top" is "column", on a row of class "hazard"' % where)
            if self.tall or self.close is not None:
                raise ValueError('%s: a resolver\'s "hazard_top" is the layer space\'s (the tall space says it for its '
                                 'arena; a close seam has its own band)' % where)
        scope = self._created_by(where, r, members) if 'created_by' in r else None
        calls = self._site(where, r, cls, members) if 'site' in r else None
        made = self._created_at(where, r, cls, members) if 'created_at' in r else None
        if 'caption' in r and made is None:
            raise ValueError('%s: caption is a created_at row\'s word (the call that makes the caption\'s writer)' % where)
        if 'drawn_extents' in r:
            self._drawn_extents(where, r['drawn_extents'], members)
        yields = 'yield' in r
        if cls.get('linger', 'off') in LINGER_AT:
            if retain is not None:
                raise ValueError('%s: a row that keeps its last draw does not linger' % where)
            self._linger(where, r, rid, members)
            common['extend'] |= LINGER_AT[cls['linger']][2]
            if 'linger_law' in r:
                if cls['linger'] != 'to_panel_edge':
                    raise ValueError('%s: linger_law is of a "to_panel_edge" linger (an Outside Room copy that goes on '
                                     'up Top), not %r' % (where, cls['linger']))
                # The copies move by the objects' own stock law (compose.h, "How a copy moves"): its numbers in the
                # scene's, their index the row's toProbe (compose_pack.h COMPOSE_EXTEND_LINGER_LAW).
                common['extend'] |= EXTEND_LINGER_LAW
                common['ends'] = (0, self._linger_law(where, r['linger_law'], members), 0, 0)
        elif 'linger_most' in r:
            raise ValueError('%s: linger_most is of a resolver that lingers' % where)
        elif 'linger_law' in r:
            raise ValueError('%s: linger_law is of a resolver that lingers' % where)

        def add(*a, **k):
            row = self.add_row(*a, **k)
            if cls:
                self.row_class[row] = cls
            if column is not None:
                self.row_column.add(row)
            if scope is not None:
                self.row_scope[row] = scope
            if calls is not None:
                self.row_calls[row] = calls
            if made is not None:
                self.row_ats[row] = made
            if yields:
                self.row_yield.add(row)
            return row

        def need(*keys):
            missing = [k for k in keys if k not in r]
            if missing:
                raise ValueError('%s: %s needs %s' % (where, kind, missing))

        if kind == 'fixed':
            need('place')
            if 'alpha' in r and ('native_continue' in r or retain is not None):
                raise ValueError('%s: "alpha" is of a plain fixed row (no native_continue, no kept draw)' % where)
            if 'native_continue' in r:
                if (r['native_continue'] != 'strike' or self.group != 255 or rid != 'UT.G255.lightning' or
                        common['event'] != 0xff or flags or common['extend'] or r.get('bounds') != 'actual' or
                        r.get('class') != 'hazard' or r.get('top_copy') != 'never' or len(members) != 1 or
                        any(k in r for k in ('copy', 'fill', 'hazard_top', 'site', 'created_by', 'created_at'))):
                    raise ValueError('%s: native strike belongs to the fixed lightning Bottom rule in G255' % where)
                obj, = members
                facts = getattr(self.names, 'facts', None)
                own = facts.sprite_of[obj] if facts is not None else -1
                if not 0 <= own < min(len(self.names.sprites), KEY_NO_SPRITE):
                    raise ValueError('%s: native strike requires the object\'s own sprite' % where)
                return [add(rid, members, FIXED, place=(self.place(r['place']), NONE, NONE, NONE),
                            two=FIXED_NATIVE_STRIKE, ends=(0, 0, own & 255, own >> 8), **common)]
            if retain is not None:
                # (the fill's row is the scene's to give once every resolver is in: retain_fills)
                row = add(rid, members, FIXED, place=(self.place(r['place']), NONE, NONE, NONE), ends=(retain, NONE, 0, 0), **common)
                self.retains.append((row, r['fill'], where))
                return [row]
            place = self.place(r['place'], r.get('copy'))
            if 'alpha' in r:
                if 'copy' in r or common['extend'] or cls.get('linger', 'off') != 'off':
                    raise ValueError('%s: "alpha" is of a plain fixed row (no copy, extend or linger)' % where)
                place = self.faded(place, r['alpha'], 'resolver %s alpha' % rid)
            return [add(rid, members, FIXED, place=(place, NONE, NONE, NONE), **common)]
        if kind == 'pieces':
            need('pieces')
            return [add(rid, members, PIECES, place=(self.cut_pieces(r['pieces']), NONE, NONE, NONE), **common)]
        if kind == 'instance_row':
            need('at', 'then', 'else')
            return [add(rid, members, INSTANCE_ROW, place=(self.place(r['then']), self.place(r['else']), NONE, NONE),
                        at=self.row(r['at'], 'at'), **common)]
        if kind == 'call_bounds':
            need('at', 'then', 'else', 'unknown')
            if ('past' in r) != ('straddle' in r):
                raise ValueError('%s: past and straddle come together' % where)
            # A straddle is its own answer, "next" included: the flag says the test is made.
            straddle = self.place(r['straddle']) if 'straddle' in r else NONE
            if 'straddle' in r:
                common['flags'] |= R_STRADDLE
            places = (self.place(r['then']), self.place(r['else']), self.place(r['unknown']), straddle)
            if 'alpha' in r:
                if common['extend'] or cls.get('linger', 'off') != 'off':
                    raise ValueError('%s: "alpha" is of a call_bounds row with no extend or linger' % where)
                places = tuple(self.faded(q, r['alpha'], 'resolver %s alpha' % rid) for q in places)
            return [add(rid, members, CALL_BOUNDS, place=places,
                        at=self.row(r['at'], 'at'), past=self.row(r.get('past', 0), 'past'), **common)]
        if kind == 'cover':
            need('then', 'else')
            slack = r.get('slack', 1)
            # The caller says a sprite call is a quad only when its box holds the view within COMPOSE_QUAD_NEAR
            # (compose.h): a wider slack would pass calls it has not looked at, and each would go to `else`.
            if isinstance(slack, bool) or not isinstance(slack, (int, float)) or not 0 <= slack <= QUAD_NEAR:
                raise ValueError('%s: bad slack %r (0 to %d room units)' % (where, slack, QUAD_NEAR))
            place = (self.place(r['then']), self.place(r['else']), NONE, NONE)
            fill = place[0] != NONE and any(t.op == OP_FILL for t in self.templates[self.placements[place[0]][0]:][:self.placements[place[0]][1]])
            rows, texels = [], (0, 0)
            # A fill paints one colour. A sprite call may take it only where the whole view gets one texel of the
            # sprite (compose.h, "A sprite as a fill"), and only through a row that names the sprite: this
            # resolver's own when it names one, else a row made here for each sprite its objects have as their own.
            # Any other sprite drawn through it is an ordinary draw, at `else`.
            if fill and r.get('call', 'sprite') == 'sprite':
                facts = getattr(self.names, 'facts', None)
                own = {}
                for o in sorted(members) if 'sprite' not in r and facts is not None else ():
                    if 0 <= o < len(facts.sprite_of) and facts.sprite_of[o] >= 0:
                        own.setdefault(facts.sprite_of[o], set()).add(o)
                if len(own) > MAX_FILL_SPRITES:
                    raise ValueError('%s: its objects have %d sprites of their own (over %d): say "call": "rect" if only '
                                     'their rectangles fill, or name each sprite that fills in a resolver of its own'
                                     % (where, len(own), MAX_FILL_SPRITES))
                for s in [sprite] if 'sprite' in r else sorted(own):
                    name = self.names.sprites[s]
                    try:
                        size = self.fill_texels(s)
                    except compose_code.Cannot as e:
                        if 'sprite' in r:
                            raise ValueError('%s: sprite %s cannot take a fill: %s' % (where, name, e)) from e
                        self.sprite_draws.append([rid, name, str(e)])
                        continue
                    how = 'one colour' if size[0] == TEXELS_ANY else 'one texel of %d by %d' % size
                    if 'sprite' in r:
                        texels = size
                        self.sprite_fills.append([rid, name, how])
                    else:
                        self.sprite_fills.append(['%s~%s' % (rid, name), name, how])
                        rows.append(add('%s~%s' % (rid, name), own[s], COVER, place=place, slack=float(slack), texels=size,
                                        **dict(common, flags=common['flags'] | R_SPRITE, sprite=s)))
                if 'call' in r and 'sprite' not in r and not rows:
                    raise ValueError('%s: it takes sprite calls only and no sprite of its objects can take its fill: name '
                                     'the sprite' % where)
            return rows + [add(rid, members, COVER, place=place, slack=float(slack), texels=texels, **common)]
        need('from', 'to')
        ends = []
        for key in ('from', 'to'):
            e = r[key]
            if not isinstance(e, dict) or set(e) != {'probe', 'as'}:
                raise ValueError('%s: %s must be {"probe": an instance probe\'s y or a latched y, "as": plane}: a game '
                                 'position is never a number here' % (where, key))
            ends.append((self.live_probe({'probe': e['probe']}, 'resolver %s %s' % (rid, key)), self.one_piece(e['as'], key)))
        if self.templates[ends[0][1]].dx != self.templates[ends[1][1]].dx:
            raise ValueError('%s: two_endpoint planes need the same dx for a whole-pixel horizontal translation' % where)
        if self.twos >= MAX_TWO:
            raise ValueError('%s: more than %d two_endpoint resolvers' % (where, MAX_TWO))
        # "chain": {"draws": how many of the game's draws the object spaces evenly from `from` to `to` in one Draw, "piece":
        # one draw's length along the chain, "spread": the game's own random offset along it, both native px} (G48's
        # zap: 20 draws of a 30x30 PC sprite, 15 native, offset [0, 12) PC px, 6 native). The composer fills each step
        # the connection stretches with copies of the draw that overlap, and the reach the stretch adds to the game's
        # offset with copies above it (compose.c resolveTwo). Packed: `past` the draws, texelsW the piece, texelsH the
        # spread (a composer before the chain refuses texels off a cover row).
        chain, texels = 0, (0, 0)
        if 'chain' in r:
            c = r['chain']
            if not isinstance(c, dict) or set(c) != {'draws', 'piece', 'spread'}:
                raise ValueError('%s: chain must be {"draws": the game\'s draws, "piece": their length and "spread": the '
                                 'game\'s offset along the chain, native px}' % where)
            if type(c['draws']) is not int or not 2 <= c['draws'] <= ROWS:
                raise ValueError('%s: chain draws must be a whole number from 2 to %d' % (where, ROWS))
            if type(c['piece']) is not int or not 1 <= c['piece'] <= ROWS:
                raise ValueError('%s: chain piece must be a whole number of native px from 1 to %d' % (where, ROWS))
            if type(c['spread']) is not int or not 0 <= c['spread'] <= ROWS:
                raise ValueError('%s: chain spread must be a whole number of native px from 0 to %d' % (where, ROWS))
            chain, texels = c['draws'], (c['piece'], c['spread'])
        self.twos += 1
        return [add(rid, members, TWO_ENDPOINT, place=(self.place(r.get('before', 'next')), NONE, NONE, NONE), past=chain,
                    texels=texels, ends=(ends[0][0], ends[1][0], ends[0][1], ends[1][1]), two=self.twos - 1, **common)]

    def _code(self, where, what):
        facts = getattr(self.names, 'facts', None)
        if facts is None:
            raise ValueError('%s: %s is checked against the game\'s code, and the data has none' % (where, what))
        return facts

    def _created_by(self, where, r, members):
        """"created_by": the object whose instances create the row's objects: the row places only the instances an
        instance of it (or of an object that inherits from it) created. Each (object, creator) pair has a site
        object in the pack (create_sites); the creator's own code must create one of the row's objects."""
        facts = self._code(where, 'created_by')
        x = self.lookup.one_object(r['created_by'])
        kin = lambda y: y != x and (x in self.lookup.ancestors(y) or y in self.lookup.ancestors(x))
        clash = sorted(self.names.objects[b] for b in members if (b, x) not in self.sites or any(b2 == b and kin(y) for b2, y in self.created))
        self.created |= {(b, x) for b in members}
        if clash:
            raise ValueError('%s: created_by %s: another created_by of %s names an object that inherits from %s or that it '
                             'inherits from: an instance has one creator, and one scope' % (where, r['created_by'], ', '.join(clash),
                                                                                         r['created_by']))
        entries = [entry for o in self.lookup.ancestors(x) for _k, _s, entry in facts.events[o]]
        calls, lost = compose_code.own_calls(facts, dict.fromkeys(entries))
        makes = [n for n in compose_code.CREATES if n != 'instance_change']
        if not any(name in makes and len(args) > compose_code.CREATES[name] and args[compose_code.CREATES[name]] is not None and
                   args[compose_code.CREATES[name]][0] == 'k' and args[compose_code.CREATES[name]][1] in members for name, args in calls):
            raise ValueError('%s: created_by %s: no code of that object creates an object of the row as itself (outside a '
                             'with block)%s' % (where, r['created_by'], '; the builder could not read %s' % lost[0] if lost else ''))
        return x

    def _site(self, where, r, cls, members):
        """"site": {"function": a draw function or a script, "nth": which of its calls in the event's code, from 1}
        (without "nth": every one): the row places only the draws that call of the objects' Draw event leads to
        (compose.h, "Which call of an event drew"). Each (object, call) has a site object in the pack (draw_sites),
        and the call is checked against the game's code (compose_code.call_sites). {(object, code entry, offset)}.
        An instance keeps one site object: a row is of a call or of a creator, never both, and so is an object over
        the whole pack. A lingering copy is no call's draw."""
        facts = self._code(where, 'site')
        if r.get('event', 'draw') not in ('draw', 'any'):
            raise ValueError('%s: site is a call of the Draw event, and the row\'s event is %s' % (where, r['event']))
        if 'created_by' in r or 'linger_most' in r or cls.get('linger', 'off') in LINGER_AT:
            raise ValueError('%s: site with created_by or linger: an instance keeps one site object (its creator\'s, '
                             'or none: then each draw passes its call\'s), and a lingering copy is no call\'s draw' % where)
        taken = sorted(self.names.objects[b] for b in members if any(b2 == b for b2, _y in self.sites))
        if taken:
            raise ValueError('%s: site: a created_by row of the declarations names %s: an instance keeps one site object, '
                             'its creator\'s' % (where, ', '.join(taken)))
        calls = site_calls(facts, self.lookup, self.names, r['site'], members, where)
        if not calls.issubset(self.draws):
            raise ValueError('%s: site: the pack has no site object for the call (a stage\'s own resolvers are not read '
                             'for them)' % where)
        return calls

    def _created_at(self, where, r, cls, members):
        """"created_at": {"object": the creator, "event": "create", "step" or "draw", "nth": which of that event's own
        instance_create calls of the row's object, from 1}, with "caption": the census row it is: the
        row places only the instances that one call creates (compose.h, "Which call created an instance"). The call is
        checked against the game's code (compose_code.create_call_site), and has a site object in the pack (create_ats).
        {(object, code entry, offset)}. The form is a free-standing caption's alone, so that no speaker's text leaves
        the balloon check by it: "caption" names the census row, the row is one object's, "fixed" to a plane of the
        scene whose dy is the caption_rows probe, and waits for caption_on ("when"); no created_by, site or linger (an
        instance keeps one site object)."""
        facts = self._code(where, 'created_at')
        if not isinstance(r.get('caption'), str) or not r['caption'].strip():
            raise ValueError('%s: created_at is a free-standing caption\'s form: "caption" names its census row' % where)
        if 'created_by' in r or 'site' in r or 'linger_most' in r or cls.get('linger', 'off') in LINGER_AT:
            raise ValueError('%s: created_at with created_by, site or linger: an instance keeps one site object, and a '
                             'lingering copy is no caption' % where)
        if r.get('kind') != 'fixed' or r.get('when') != 'caption_on':
            raise ValueError('%s: created_at: a caption\'s row is "fixed" and waits for "caption_on" ("when")' % where)
        p = self.plane_specs.get(r.get('place')) if isinstance(r.get('place'), str) else None
        if not isinstance(p, dict) or p.get('dy') != {'probe': 'caption_rows'}:
            raise ValueError('%s: created_at: a caption\'s place is a plane of the scene whose dy is {"probe": '
                             '"caption_rows"}, not %r' % (where, r.get('place')))
        key = created_at_key(facts, self.lookup, r, where)
        creator = self.lookup.one_object(r['created_at']['object'])
        # One site object an instance: a draw row's object has none of these, and a created_by pair of the object by
        # the call's own creator would answer the same instances (another creator's pair is another instance's).
        if any(k[0] == key[0] for k in self.draws) or (key[0], creator) in self.sites:
            raise ValueError('%s: created_at: a site row of the declarations names %s, or a created_by pair of it by %s: an '
                             'instance keeps one site object' % (where, self.names.objects[key[0]], r['created_at']['object']))
        if key not in self.ats:
            raise ValueError('%s: created_at: the pack has no site object for the call (a stage\'s own resolvers are not '
                             'read for them)' % where)
        return {key}

    def _drawn_extents(self, where, ext, members):
        """"drawn_extents": {object: {"left": L, "right": R, "below": B}}: how far, in room units, an object of the row
        draws past its sprite's box (its Draw event draws more than its own sprite, at offsets the declaration
        bounds). The port's finale rule takes the box so widened (compose_port_probes.c: fin_front and fin_speech_rows
        measure the front row). Whole numbers from 0 to EXTENT_MOST, a key left out is 0; each object one
        of the row's own (a child of one counts). The pack's extent rows (COMPOSE_FEATURE_DRAWN_EXTENTS): one each."""
        if not isinstance(ext, dict) or not ext:
            raise ValueError('%s: drawn_extents must be {an object: {"left", "right", "below": room units}}' % where)
        for name, v in ext.items():
            b = self.lookup.one_object(name)
            if b not in members:
                raise ValueError('%s: drawn_extents: %s is none of the row\'s objects' % (where, name))
            if not isinstance(v, dict) or not v or set(v) - set(EXTENT_KEYS) or any(
                    isinstance(v[k], bool) or not isinstance(v[k], int) or not 0 <= v[k] <= EXTENT_MOST for k in v):
                raise ValueError('%s: drawn_extents: %s: bad extent %r ("left", "right" and "below", whole room units '
                                 'from 0 to %d)' % (where, name, v, EXTENT_MOST))
            got = tuple(v.get(k, 0) for k in EXTENT_KEYS)
            if self.extents.get(b, got) != got:
                raise ValueError('%s: drawn_extents: %s is given two extents' % (where, name))
            self.extents[b] = got

    def _linger(self, where, r, rid, members):
        """"linger": "to_panel_edge": an instance of the row's objects that the game destroys in its own Outside Room
        event keeps a copy that goes on moving above PC row 0 (compose.h, "A destroyed hazard's lingering copy").
        "linger": "at_step": the same copy, of an instance the game destroys in its own Step event above PC row 0
        (EXTEND_LINGER_STEP on the row).
        "linger": "past_row_240": the copy of an instance the game destroys in its own Outside Room event as it leaves
        through PC row 240, drawn whole on the bottom panel until nothing of it is there (EXTEND_LINGER_BELOW; only an
        object and fight listed in EXTEND_RULED: So Sorry's papers).
        The copy is the default draw of the instance as it was, taken at that event: each object must have the
        event, with a destroy of itself in it, and no Draw event (its own or inherited). "linger_most": the most
        copies the declaration's evidence shows at once, checked against the pool."""
        facts = self._code(where, 'linger')
        if r['kind'] not in ('fixed', 'instance_row', 'call_bounds'):
            raise ValueError('%s: a %s row has no copy to keep: linger is of fixed, instance_row and call_bounds' % (where, r['kind']))
        at, said, _bits = LINGER_AT[r['linger']]
        if r['linger'] == 'past_row_240':
            odd = [self.names.objects[b] for b in sorted(members)
                   if (self.group, self.names.objects[b], 'past_row_240') not in EXTEND_RULED]
            if odd:
                raise ValueError('%s: linger "past_row_240" for %s in group %s, which no ruling gives it (its copy is '
                                 'drawn past PC row 240)' % (where, ', '.join(odd), self.group))
            # (where draws end at PC row 240 there is no row past it for the copy to fall through)
            if self.bottom != 'as_is':
                raise ValueError('%s: linger "past_row_240" needs the every-room bottom_edge "as_is"' % where)
        for b in sorted(members):
            events = [(o, e) for o in self.lookup.ancestors(b) for e in facts.events[o]]
            draws = [e[2] for _o, e in events if e[0] == DRAW_EVENTS]
            if draws:
                raise ValueError('%s: linger: %s has a Draw event (%s): a copy is the default draw of the instance as it '
                                 'was, and that event\'s code would not run for it' % (where, self.names.objects[b], draws[0]))
            # The event that runs is the nearest one up the parents.
            out = next((e[2] for _o, e in events if tuple(e[:2]) == at), None)
            calls, lost = compose_code.own_calls(facts, [out]) if out is not None else ([], [])
            # (instance_destroy with an argument destroys what the argument names: an object's instances, or one by
            # its id. With none, outside a with block, it is the instance itself; so is action_kill_object, the
            # drag-and-drop destroy blt_parent's Outside Room event uses: vm_builtins.c, Runner_destroyInstance of the
            # current instance.)
            if not any(name in ('instance_destroy', 'action_kill_object') and not args for name, args in calls):
                raise ValueError('%s: linger: %s does not destroy itself in %s%s: a copy is taken there and '
                                 'nowhere else' % (where, self.names.objects[b], said,
                                                   ' (the builder could not read %s)' % lost[0] if lost else ''))
        most = r.get('linger_most')
        if most is not None and not _is_int(most, 1, 65535):
            raise ValueError('%s: bad linger_most %r (the most copies at once: a whole number)' % (where, most))
        self.lingers.append((rid, most))
        total = sum(m or 0 for _i, m in self.lingers)
        if total > LINGER_MAX:
            raise ValueError('%s: the scene\'s rows can keep %d lingering copies at once, over the pool\'s %d'
                             % (where, total, LINGER_MAX))

    def _linger_law(self, where, law, members):
        """"linger_law": {"turn": T, "speed": S, "scale": G}: the row's copies move by its objects' stock law, which
        each object's own code gives (G60/G68's sun bullets turn, speed
        up and grow every Step, and a copy that does not is off the game's path). Read from the code the instance runs
        as itself (the nearest event up the parents, the scripts it calls by name, outside with blocks): its Step event
        has, with no branch, `direction` = `direction` - (or +) a number (the turn T, the game's sign), and a variable
        v = v + a number (G) before both image scales = v; its Create event gives `friction` a number before any
        branch (S = -friction; none: 0) and `gravity` none. No other event it runs (Create aside) stores a variable of
        LAW_VARS or v, or calls one of LAW_MOVERS. Opaque dispatch and drag-and-drop calls are not proved in any
        event (except its own Outside Room destroy).
        declared numbers must be the code's. Returns where the law's numbers (cosine, sine, speed, scale)
        are in the scene's numbers."""
        facts = self._code(where, 'linger_law')
        if not isinstance(law, dict) or set(law) != set(LAW_KEYS) or any(
                isinstance(law[k], bool) or not isinstance(law[k], (int, float)) or not -64 <= law[k] <= 64 for k in LAW_KEYS):
            raise ValueError('%s: linger_law must be {"turn": degrees a Step, "speed": what a Step adds to the speed, '
                             '"scale": what a Step adds to each scale}, numbers from -64 to 64: %r' % (where, law))
        scripts = {s for s in facts.scripts if s}
        mine = lambda scope: scope in ('self', 'builtin')
        opaque = INHERITED | DISPATCH | {'variable_instance_set', 'instance_change'}

        def unproved_call(name, outside_self=False):
            # A with block is no exemption: it can still run on this instance or mutate it by ID.
            return name in opaque or (name.startswith('action_') and not (outside_self and name == 'action_kill_object'))

        def reach(entries):
            """[(entry, Fn, its run, inside a with block)] of the entries and the scripts they call by name."""
            todo, seen, out = list(entries), set(), []
            while todo:
                entry = todo.pop()
                if entry in seen:
                    continue
                seen.add(entry)
                try:
                    fn = facts.fn(entry)
                    before = fn.run()
                except compose_code.Cannot as e:
                    raise ValueError('%s: linger_law: the builder cannot read %s (%s)' % (where, entry, e)) from e
                inside = compose_code._withs(fn)
                out.append((entry, fn, before, inside))
                todo += ['gml_Script_' + n for i, n, _a in fn.calls(before) if n in scripts and not inside[i]]
            return out

        for b in sorted(members):
            name = self.names.objects[b]
            runs = {}
            for o in self.lookup.ancestors(b):
                for e in facts.events[o]:
                    runs.setdefault(tuple(e[:2]), e[2])
            step, create = runs.get(STEP_EVENT), runs.get((0, 0))
            if step is None:
                raise ValueError('%s: linger_law: %s has no Step event to move it' % (where, name))
            ins = facts.fn(step).ins
            if any(i[0] in ('bf', 'bt', 'b', 'pushenv', 'popenv') for i in ins):
                raise ValueError('%s: linger_law: %s\'s Step event (%s) branches: its law is not one every Step' % (where, name, step))
            at = [k for k, i in enumerate(ins) if i[0] != 'conv']   # the Step's instructions, conversions left out
            plain = [ins[k] for k in at]
            turn, grows = None, []   # (the store's place in `plain`, the number); [(place, number, variable)]
            for k in range(len(plain) - 3):
                a, c, op, s = plain[k:k + 4]
                if (a[0] == 'get' and c[0] == 'k' and isinstance(c[1], (int, float)) and op[0] == 'bin' and
                        op[1] in ('add', 'sub') and s[0] == 'set' and mine(a[1]) and mine(s[1]) and a[2] == s[2]):
                    n = float(c[1]) if op[1] == 'add' else -float(c[1])
                    if a[2] != 'direction':
                        grows.append((k + 3, n, a[2]))
                    elif turn is None:
                        turn = (k + 3, n)
            copies = {(p[2], q[2]): k + 1 for k, (q, p) in enumerate(zip(plain, plain[1:]))
                      if q[0] == 'get' and p[0] == 'set' and mine(q[1]) and mine(p[1])}   # (to, from): the store's place
            grow = [g for g in grows if g[0] < copies.get(('image_xscale', g[2]), -1) and g[0] < copies.get(('image_yscale', g[2]), -1)]
            if turn is None or len(grow) != 1:
                raise ValueError('%s: linger_law: %s\'s Step event (%s) has no "direction = direction - a number" and one '
                                 '"v = v + a number" before "image_xscale = v" and "image_yscale = v"' % (where, name, step))
            var = grow[0][2]
            own = {at[k] for k in (turn[0], grow[0][0], copies[('image_xscale', var)], copies[('image_yscale', var)])}
            friction = 0.0
            for entry, fn, before, inside in reach([create] if create is not None else []):
                # Only a direct store in the straight-line Create prefix proves the same value on every path.
                prefix = next((i for i, ins in enumerate(fn.ins)
                               if ins[0] in ('bf', 'bt', 'b', 'pushenv', 'popenv', 'ret', 'exit')), len(fn.ins))
                for i, scope, vname, index, value in fn.stores(before):
                    if vname not in ('gravity', 'friction') or (not inside[i] and scope is not None and not mine(scope)):
                        continue
                    if vname == 'gravity' and (index is not None or value != ('k', 0)):
                        raise ValueError('%s: linger_law: %s\'s Create (%s) gives it gravity' % (where, name, entry))
                    if vname == 'friction':
                        if entry != create or i >= prefix or scope is None or index is not None:
                            raise ValueError('%s: linger_law: %s\'s Create (%s) does not set friction on every path'
                                             % (where, name, entry))
                        if value is None or value[0] != 'k' or not isinstance(value[1], (int, float)):
                            raise ValueError('%s: linger_law: %s\'s Create (%s) gives friction no number' % (where, name, entry))
                        friction = float(value[1])
                for _, cname, _args in fn.calls(before):
                    if unproved_call(cname):
                        raise ValueError('%s: linger_law: %s\'s Create (%s) calls %s with unproved motion'
                                         % (where, name, entry, cname))
            for key, entry in sorted(runs.items()):
                if key == (0, 0):
                    continue
                for e2, fn, before, inside in reach([entry]):
                    for i, scope, vname, index, value in fn.stores(before):
                        if inside[i] or not (scope is None or mine(scope)) or (e2 == step and i in own):
                            continue
                        if vname in LAW_VARS or vname == var:
                            raise ValueError('%s: linger_law: %s\'s event %s (%s) sets %s: its law is not all of its '
                                             'motion' % (where, name, key, e2, vname))
                    for i, cname, args in fn.calls(before):
                        outside_self = key == OUTSIDE_ROOM and not inside[i] and not args
                        if unproved_call(cname, outside_self) or (not inside[i] and cname in LAW_MOVERS):
                            raise ValueError('%s: linger_law: %s\'s event %s (%s) calls %s: its law is not all of its '
                                             'motion' % (where, name, key, e2, cname))
            got = {'turn': turn[1], 'speed': -friction, 'scale': grow[0][1]}
            if any(float(law[k]) != got[k] for k in LAW_KEYS):
                raise ValueError('%s: linger_law %r is not %s\'s code, which gives %r' % (where, law, name, got))
        turn = math.radians(float(law['turn']))
        self.x.used = True
        return self.x._numbers([math.cos(turn), math.sin(turn), float(law['speed']), float(law['scale'])])

    def class_row(self, cls):
        """The resolver row an entry class reads as (one per class in a scene; any event)."""
        key = (cls & 7, bool(cls & FLOOR))
        if key not in self.class_rows:
            name = LEGACY_CLASSES[cls & 7]
            bottom = 'floor' if cls & FLOOR else 'arena'
            rid = 'entry/%s%s' % ('floor_' if cls & FLOOR and name == 'by_row' else '', 'floor' if cls & FLOOR and name == 'bottom' else name)
            if name in ('top', 'original'):
                if name == 'original' and not self.has('end'):
                    raise ValueError('%s: an original entry needs the "end" probe declared' % self.where)
                row = self.add_row(rid, None, FIXED, place=(self.place('band'), NONE, NONE, NONE))
            elif name == 'bottom':
                row = self.add_row(rid, None, FIXED, place=(self.place(bottom), NONE, NONE, NONE))
            elif name == 'by_row':
                row = self.add_row(rid, None, INSTANCE_ROW, flags=self.line_flags(),
                                   place=(self.place(bottom), self.place('band'), NONE, NONE), at=self.line)
            elif name == 'both':
                row = self.add_row(rid, None, FIXED, place=(self.place(['band', 'arena']), NONE, NONE, NONE))
            elif name == 'by_call':
                # The straddle's arena copy keeps only the call's rows from the cut down, however far down they go:
                # the cut is the least of the standard band, the scene's band and the box's top border this frame
                # (z_battlesplit.c bsCut17). The border is read by what it is (that object's y), whatever a
                # declaration calls its own probes: an author's probe of the same object and anchor is that probe.
                least = [STANDARD_BAND, 'band']
                if BOX_TOP[0] in self.lookup.objects:
                    box, anchor = self.lookup.objects[BOX_TOP[0]], ANCHORS[BOX_TOP[1]]
                    name = next((p[3].decode('ascii') for p in self.probes if p[:3] == (PROBE_INSTANCE, anchor, box)), None)
                    if name is None:
                        self._source(box, BOX_TOP[1])
                        name = '~%s.%d' % (BOX_TOP[1], box)
                        if len(self.probes) > MAX_PROBES:
                            raise ValueError('%s: more than %d probes (a by_call entry reads the box top)' % (self.where, MAX_PROBES))
                    least.append({'probe': name})
                # The band's copy keeps the call's rows above the same cut, so each PC row is on one panel: uncut, a
                # scene whose band is under the cut (G100 and G101's 134, G68's 140) showed PC rows
                # [cut, band) on both panels (G100's doubled rows); a row shows once.
                straddle = self.place([{'place': 'band', 'rows': [None, {'least': least}]},
                                       {'place': 'arena', 'rows': [{'least': least}, None]}])
                row = self.add_row(rid, None, CALL_BOUNDS, flags=R_STRADDLE | self.line_flags(True, True),
                                   place=(self.place('arena'), self.place('band'), self.place('band'), straddle),
                                   at=self.line, past=self.row('band', 'band'))
            else:
                # A cover is never lifted (the layer space; the tall space keeps the arena's own pieces).
                row = self.add_row(rid, None, COVER, place=(self.place(['band', 'arena' if self.tall else 'hud']), self.place('band'),
                                                            NONE, NONE), slack=1.0)
            self.class_rows[key] = row
        return self.class_rows[key]

    def retain_fills(self):
        """Each kept-draw row's fill (COMPOSE_EXTEND_RETAIN: its toProbe): the scene's cover row of that id whose `then`
        is the fill placement, the row a rectangle of its objects that covers the view is answered by."""
        for row, fill, where in self.retains:
            rows = [i for i, rid in enumerate(self.row_ids) if rid == fill]
            if len(rows) != 1:
                raise ValueError('%s: "fill" %r is no resolver of the scene' % (where, fill))
            f = self.rows[rows[0]]
            first, count = self.placements[f[5]][:2] if f[0] == COVER and f[5] != NONE else (0, 0)
            if f[0] != COVER or f[19] or not any(t.op == OP_FILL for t in self.templates[first:first + count]):
                raise ValueError('%s: "fill" %r is no cover whose `then` is the fill' % (where, fill))
            r = self.rows[row]
            self.rows[row] = r[:13] + (rows[0],) + r[14:]

    def terminal(self, row):
        """Whether a draw that reaches this row always stops here."""
        kind, event, flags = self.rows[row][:3]
        return event == 0xFF and not flags & R_FILTERS and kind != TWO_ENDPOINT and NONE not in self.branches(row)

    def clone(self, row, mode, memo, incoming=None, motion=0, open_edge=False, center_stream=False):
        """The row a class of objects reads in place of `row` (variant()'s placements), or `row` itself."""
        cache_key = row, mode, incoming, motion, open_edge, center_stream
        if cache_key not in memo:
            r = self.rows[row]
            if mode == 'effect_low' and (r[19] & EXTEND_RETAIN or
                                         any(q[19] & EXTEND_RETAIN and q[13] == row for q in self.rows)):
                # A row whose last draw is kept for a fill is one an interval (ctr_m0b.inc m0bAdmit: a second refuses the
                # interval, M0B_RETAIN_REFUSED), and its fill is the one cover row it names (retain_fills): outside
                # "as_is" both are read as declared, as an actor's are (row0open). Under "as_is", every real UT Split
                # scene's (G94's dialogue fade), an effect has no class copy at all.
                memo[cache_key] = row
                return row
            used = len(self.branches(row)) if r[0] != CALL_BOUNDS else 4 if r[2] & R_STRADDLE else 3
            # Only the entry itself takes this cut. An overriding resolver can author
            # a hanging or streaming copy, even when the bottom entry is inherited.
            bottom = LEGACY_CLASSES.index('bottom')
            variant = ('gated_at_zero' if not (open_edge or incoming) and self.bottom == 'as_is' and mode == 'gated' and
                       row in (self.class_rows.get((bottom, False)), self.class_rows.get((bottom, True))) else mode)
            # A resolver that explicitly says "always" places the hazard on its
            # authored rows even before landing. Its closed band can show a target
            # inside PC's image without exposing its incoming flight above row 0.
            if mode == 'always' and self.row_class.get(row, {}).get('top_copy') == 'always':
                variant = 'always_as_placed'
            if incoming == 'never':
                # This continuation's closed answer keeps only Bottom. The
                # excursion answer below still uses the original class mode.
                variant = 'never'
            if incoming and r[0] == TWO_ENDPOINT:
                raise ValueError('%s: incoming hazard at %s requires a PC row-zero cut on its dynamic endpoints'
                                 % (self.where, self.row_ids[row]))
            column = row in self.row_column
            places = tuple(self.variant(p, variant, incoming == 'clip', center_stream, column) if i < used and p != NONE else p
                           for i, p in enumerate(r[5:9]))
            if column and variant != 'never' and not self.column_pids.intersection(places):
                raise ValueError('%s: resolver %s says "hazard_top": "column", and no placement of it is the arena\'s on '
                                 'Bottom to carry on up the column' % (self.where, self.row_ids[row]))
            for key, pids in (('moved', self.hazard_moved), ('as_placed', self.hazard_as_placed)):
                if mode == 'gated' and pids.intersection(r[5:5 + used]):
                    self.hazard_rows[key].add(self.row_ids[row])
            if mode in ('effect', 'effect_low', 'layer_up') and self.layer_up_added.intersection(r[5:5 + used]):
                self.layer_up_rows.add(self.row_ids[row])
            if mode in STREAM_MODES and self.stream_moved.intersection(r[5:5 + used]):
                self.hazard_rows['stream'].add(self.row_ids[row])
            new = r[:5] + places + r[9:]
            if motion:
                opened = self.clone(row, mode, memo, open_edge=True, center_stream=center_stream)
                if self.rows[opened][5:9] != places:
                    if r[19]:
                        raise ValueError('%s: a travelling margin with extended or lingering geometry needs its own ruling (%s)'
                                         % (self.where, self.row_ids[row]))
                    new = new[:12] + (NONE, opened, motion, 0) + new[16:]
            if r[0] == TWO_ENDPOINT and mode in STREAM_MODES:
                raise ValueError('%s: resolver %s places a class whose top_copy is "%s" by its own y (two_endpoint): the '
                                 "stream is the arena's column, which a row of the arena places" % (self.where, self.row_ids[row], mode))
            if r[0] == TWO_ENDPOINT:
                # The two pieces it makes at a draw's own offset are the class's too (ComposePackResolver.at): a
                # hazard's top one waits for its bottom one, one that has no top copy has none here either, and an
                # effect's show PC rows [0, 240) only, as its placements do. A row of its own has its own endpoints
                # in the frame.
                if mode != 'layer_up':
                    new = new[:9] + ({'gated': TWO_TOP_LANDED, 'never': TWO_TOP_NEVER, 'effect': TWO_PC_ROWS}.get(mode, TWO_TOP_ALWAYS),) + new[10:]
                if mode == 'gated' and self.x.one is not None:
                    # (a table placement's top piece is the landing one at the place on the top panel: the frame's
                    # table says so. These two pieces are made at the draw, from no table.)
                    raise ValueError('%s: resolver %s places a hazard by its own y in a scene with a one-panel place: its top '
                                     'piece would wait at the place for a bottom piece that no frame there has. Give the '
                                     'class a "top_copy" ("always" or "never", with a ruling) or place it by a table row'
                                     % (self.where, self.row_ids[row]))
            if new == r:
                memo[cache_key] = row
            else:
                if len(self.rows) >= MAX_RESOLVERS:
                    raise ValueError('%s: more than %d resolvers' % (self.where, MAX_RESOLVERS))
                if r[0] == TWO_ENDPOINT:
                    if self.twos >= MAX_TWO:
                        raise ValueError('%s: more than %d two_endpoint resolvers, counting one for each class of '
                                         'objects that reads one' % (self.where, MAX_TWO))
                    new = new[:17] + (self.twos,) + new[18:]
                    self.twos += 1
                self.rows.append(new)
                suffix = '~excursion' if motion else '~incoming' if incoming else ''
                self.row_ids.append('%s~%s%s' % (self.row_ids[row], mode, suffix))
                self.row_objects.append(None)
                memo[cache_key] = len(self.rows) - 1
        return memo[cache_key]

    def branches(self, row):
        """The placements a row can give (NONE: the next match)."""
        r = self.rows[row]
        place = r[5:9]
        count = 1
        if r[0] in (INSTANCE_ROW, COVER):
            count = 2
        elif r[0] == CALL_BOUNDS:
            count = 4 if r[2] & R_STRADDLE else 3
        out = list(place[:count])
        if r[12] == NONE and r[0] != TWO_ENDPOINT:
            out.extend(p for p in self.rows[r[13]][5:5 + count] if p not in out)
        return out


class Lookup:
    """Names to indices against one data's names."""

    def __init__(self, names):
        self.names = names
        self.objects = {}
        for i, n in enumerate(names.objects):
            self.objects.setdefault(n, i)
        self.sprites = {}
        for i, n in enumerate(getattr(names, 'sprites', None) or []):
            self.sprites.setdefault(n, i)
        parents = getattr(names, 'parents', None)
        self.parents = parents if parents is not None else [-1] * len(names.objects)

    def one_object(self, name):
        if not isinstance(name, str) or name not in self.objects:
            raise Unresolved('object %s' % name)
        return self.objects[name]

    def sprite(self, name):
        if not isinstance(name, str) or name not in self.sprites:
            raise Unresolved('sprite %s' % name)
        return self.sprites[name]

    def ancestors(self, i):
        """i, its parent, ... (as bsInherit walks: 32 steps up)."""
        out = [i]
        for _ in range(32):
            i = self.parents[i] if 0 <= i < len(self.parents) else -1
            if not 0 <= i < len(self.names.objects) or i in out:
                break
            out.append(i)
        return out

    def family(self, name):
        """The objects a name takes: itself (or every name with that prefix, for a trailing "*") and their children."""
        if not isinstance(name, str) or not name.rstrip('*') or '*' in name[:-1]:
            raise ValueError('bad object name %r' % (name,))
        stem = name.rstrip('*')
        own = {i for i, n in enumerate(self.names.objects) if (n.startswith(stem) if name.endswith('*') else n == stem)}
        if not own:
            raise Unresolved('object %s' % name)
        return {i for i in range(len(self.names.objects)) if own.intersection(self.ancestors(i))}


def entry_classes(count, lookup, every_entries, entries, hazards=(), contacts=()):
    """Each object's entry class (build_scenes' class value) or None, as the console once built its classes on the legacy
    Split route (bsBuildClassesS3, since deleted): the every-room row's entries; a ledger object (either side) the
    every-room row does not list is bottom; the scene's entries over both; then an object without one of its own takes
    its nearest ancestor's. The console builder is gone, and so is test_legacy_classes.py, which held
    this to it object by object, with it: the pack's classes are the only ones now."""
    listed = dict(every_entries)
    for h in set(hazards) | set(contacts):
        listed.setdefault(h, LEGACY_CLASSES.index('bottom'))
    listed.update(entries)
    # A floor entry is its own object's: a child takes the class without the floor (z_battlesplit.c: "an entry's own
    # object only").
    return [next((listed[a] if a == obj else listed[a] & ~FLOOR for a in lookup.ancestors(obj) if a in listed), None)
            for obj in range(count)]


def classed_by_scene(count, lookup, every_entries, entries, hazards=(), contacts=()):
    """Whether each object's entry class (entry_classes) is the scene's own: the nearest listed ancestor's entry, going
    up from the object, is one of the scene's entries (its own object's, or one a scene entry gives over the every-room
    row's). An every-room row with "yield": "entry" is no row of such an object's chain: its entry class places it."""
    listed = set(dict(every_entries)) | set(hazards) | set(contacts) | set(dict(entries))
    own = set(dict(entries))
    return [next((a in own for a in lookup.ancestors(obj) if a in listed), False) for obj in range(count)]


def create_sites(spec, lookup, count):
    """Who created an instance. ({(object, creator): site object}, [(object, creating object, site object)]): each
    pair a resolver's "created_by" names over all the scenes has one site object, an index from `count` up, and a
    row for the creator and for each object that inherits from it (an inherited event creates as the child). Where
    two scenes name creators that are each other's kin, an instance is its nearest declared creator's, going up the
    parents from the object that created it: the scene that names the parent places the child's site object by the
    parent's row too (build_scene). One scene that names both is refused there: it would give one instance two
    scopes. A scene whose names the data does not have is left out: it stays a legacy scene."""
    pairs = set()
    for sc in spec.get('scenes', []):
        comp = sc.get('compose') if isinstance(sc, dict) else None
        rs = comp.get('resolvers') if isinstance(comp, dict) else None
        for r in rs if isinstance(rs, list) else []:
            if not isinstance(r, dict) or 'created_by' not in r or not isinstance(r.get('objects'), list):
                continue
            try:
                x = lookup.one_object(r['created_by'])
                members = _resolver_objects(lookup, r, 'created_by %s' % r['created_by'])
            except (Unresolved, ValueError, TypeError):
                continue
            pairs |= {(b, x) for b in members}
    sites = {pair: count + i for i, pair in enumerate(sorted(pairs))}
    rows = []
    for b in sorted({b for b, _x in pairs}):
        for c in range(count):
            near = next((x for x in lookup.ancestors(c) if (b, x) in sites), None)
            if near is not None:
                rows.append((b, c, sites[(b, near)]))
    return sites, rows


def site_calls(facts, lookup, names, site, members, where):
    """The calls a resolver's "site" names, for each of its objects: {(object, code entry, offset)}. An object's Draw
    event is its own, or its nearest parent's that has one (the event that runs for its instances): a child's call
    is the child's object with its parent's entry. Each object's calls are a closed set (compose_code.site_set):
    the builder must be able to list every call that can draw the object, and the named ones are among them."""
    if not isinstance(site, dict) or 'function' not in site or set(site) - {'function', 'nth'}:
        raise ValueError('%s: site must be {"function": a draw function or a script, "nth": which of its calls in the '
                         'Draw event\'s code, from 1 (left out: every one)}' % where)
    if 'nth' in site and site['nth'] is None:
        raise ValueError('%s: site: bad site ("nth" is which of the calls, from 1; every call is "nth" left out)' % where)
    out = set()
    for b in sorted(members):
        own = ([e[2] for e in facts.events[a] if tuple(e[:2]) == compose_code.DRAW_EVENT] for a in lookup.ancestors(b))
        entries = next((found for found in own if found), [])
        try:
            calls = compose_code.call_sites(facts, entries, site['function'], site.get('nth'))
            known = compose_code.site_set(facts, lookup.ancestors, b, lambda i: names.objects[i])
        except compose_code.Cannot as e:
            raise ValueError('%s: site: %s: %s' % (where, names.objects[b], e))
        if not set(calls).issubset(known):
            raise ValueError('%s: site: %s: the call is none of the calls the builder finds that can draw the object'
                             % (where, names.objects[b]))
        out |= {(b, code, at) for code, at in calls}
    return out


def draw_sites(spec, lookup, names, first, sites):
    """Which call of an event drew. {(object, code entry, offset): site object}: each call a resolver's "site" names
    over all the scenes has one site object for each object it can draw for, an index from `first` up (after the
    created_by pairs' site objects, `sites`), in the order of the pack's rows: (object, code, offset). A resolver the
    builder would refuse has none (its scene is refused where it is built, and says why): a name the data does not
    have, a call the code does not have, and an object a created_by row names."""
    facts = getattr(names, 'facts', None)
    keys = set()
    for sc in spec.get('scenes', []) if facts is not None else []:
        comp = sc.get('compose') if isinstance(sc, dict) else None
        rs = comp.get('resolvers') if isinstance(comp, dict) else None
        for r in rs if isinstance(rs, list) else []:
            if not isinstance(r, dict) or 'site' not in r or not isinstance(r.get('objects'), list):
                continue
            try:
                members = set().union(*(lookup.family(n) for n in r['objects']))
                if not any(b2 in members for b2, _y in sites):
                    keys |= site_calls(facts, lookup, names, r['site'], members, '')
            except (Unresolved, ValueError, TypeError, KeyError, IndexError):
                continue
    return {key: first + i for i, key in enumerate(sorted(keys))}


def created_at_key(facts, lookup, r, where):
    """The call a resolver's "created_at" names (compose_code.create_call_site): (object, code entry, offset). The row
    names one object, the one the call creates; the event is the creator's own, or its nearest parent's that has it."""
    c = r['created_at']
    if not isinstance(c, dict) or set(c) != {'object', 'event', 'nth'} or c['event'] not in CREATE_AT_EVENTS:
        raise ValueError('%s: created_at is {"object": the creator, "event": %s, "nth": which of the event\'s '
                         'instance_create calls of the row\'s object, from 1}, not %r'
                         % (where, ' or '.join('"%s"' % e for e in CREATE_AT_EVENTS), c))
    objs = r.get('objects')
    if not isinstance(objs, list) or len(objs) != 1:
        raise ValueError('%s: created_at: the row names the one object the call creates, not %r' % (where, objs))
    b, x = lookup.one_object(objs[0]), lookup.one_object(c['object'])
    want = CREATE_AT_EVENTS[c['event']]
    own = ([e[2] for e in facts.events[a] if tuple(e[:2]) == want] for a in lookup.ancestors(x))
    try:
        code, at = compose_code.create_call_site(facts, next((found for found in own if found), []), b, c['nth'])
    except compose_code.Cannot as e:
        raise ValueError('%s: created_at: %s: %s' % (where, c['object'], e))
    return b, code, at


def create_ats(spec, lookup, names, first):
    """Which call created an instance. {(object, code entry, offset): site object}: each call a resolver's "created_at"
    names over all the scenes (a caption's: the form has no other use) has one site object, an index from `first` up
    (after the created_by pairs' and the draw rows' site objects), in the order of the pack's rows. A resolver the
    builder would refuse has none (its scene is refused where it is built, and says why)."""
    facts = getattr(names, 'facts', None)
    keys = set()
    for sc in spec.get('scenes', []) if facts is not None else []:
        comp = sc.get('compose') if isinstance(sc, dict) else None
        rs = comp.get('resolvers') if isinstance(comp, dict) else None
        for r in rs if isinstance(rs, list) else []:
            if not isinstance(r, dict) or 'created_at' not in r:
                continue
            try:
                keys.add(created_at_key(facts, lookup, r, ''))
            except (Unresolved, ValueError, TypeError, KeyError, IndexError):
                continue
    return {key: first + i for i, key in enumerate(sorted(keys))}


def draw_rows(lookup, names, draws):
    """The pack's draw rows, [(object, code entry, offset, site)] in the rows' order: for each object a "site" names
    a call of (`draws`, draw_sites), every call that can lead to a draw of it (compose_code.site_set). A call no
    resolver names has the object itself as its site: it is placed as the object, and the composer knows it. A call
    that is none of an object's rows is none of its draws (COMPOSE_SITE_UNKNOWN)."""
    rows = dict(draws)
    for b in sorted({b for b, _code, _at in draws}):
        for code, at in compose_code.site_set(names.facts, lookup.ancestors, b, lambda i: names.objects[i]):
            rows.setdefault((b, code, at), b)
    return [key + (site,) for key, site in sorted(rows.items())]


def _top_rows(t, lift, hinge):
    """(first, end, offset) of a top-panel piece in a frame of lift `lift` and `hinge` hinge rows: the panel rows
    [first, end) its clip holds and the panel row PC row 0 is at. A cut whose last row is live is taken to the panel's
    end (its first row is what the census asks). None: a probe or a live first row decides it."""
    if t.dy_probe != NONE or t.flags & T_ROWS_PROBE or (t.flags & T_CUT and t.cut0_row != NONE):
        return None
    offset = t.dy0 + t.dy_lift * lift + t.dy_hinge * hinge
    first, end = 0, ROWS
    if t.flags & T_ROWS:
        first, end = max(first, t.y0 + t.y0_lift * lift), min(end, t.y1 + t.y1_lift * lift)
    if t.flags & T_CUT:
        if t.cut0 != CUT_OPEN_LOW:
            first = max(first, t.cut0 + offset)
        if t.cut1_row == NONE and t.cut1 != CUT_OPEN_HIGH:
            end = min(end, t.cut1 + offset)
    return first, end, offset


def top_cut_kinds(s, ts):
    """The row0open census (in every Split fight every effect renders properly and is not cut
    on the top screen): how the top-panel pieces `ts` of one placement can cut a draw's ink above a piece's first
    row in some frame, as {word: the planes of the pieces that cut so}. 'row0': at PC row 0; 'band': at the band's
    last row (the stacked column under top_clip "below_band", panel row top_row + band); 'lift': at the frame's lift
    (PC row L); 'pc N' / 'panel N': at a fixed PC or panel row; 'row0 (probe)' / 'pc N (probe)': a probe moves the
    piece, whose rows or cut begin at that PC row; 'frame': a live row decides where. A piece's first row is no cut
    where it is the panel's own first row, or where another piece of the placement at the same offset holds the row
    above it in that frame (one image across two pieces: bg_sky over bg_low; a straddle's two pieces at one live
    row)."""
    if s.close is not None:
        lo, hi = s.close['min'] - s.close['gap'], s.close['max'] - s.close['gap']
    else:
        lo, hi = s.lifts()
    ride = hi
    if s.x.one is not None:
        ride = hi + ROWS + HINGE_MOST   # (a ride adds to the lift: compose.c, "The one-panel place")
    tops = [t for t in ts if t.op == OP_TRANSLATE and t.panel == 0]
    key = lambda t: (t.dx, t.dy0, t.dy_lift, t.dy_hinge, t.dy_probe, t.flags & T_RIDE)
    plane = {}
    for name in sorted(s.planes):
        for p in s.planes[name]:
            names_at = plane.setdefault(s._plain(p), [])
            if name not in names_at:
                names_at.append(name)
    plane = {k: '='.join(v) for k, v in plane.items()}
    out = {}
    for t in tops:
        bare = t._replace(flags=t.flags & ~T_SIDES)   # (a side copy of a plane's piece, _split_at_one, is that plane's)
        where = next((plane[k] for k in (s._plain(t), s._plain(t._replace(y0=t.dy0, y0_lift=t.dy_lift)), s._plain(bare),
                                          s._plain(bare._replace(y0=bare.dy0, y0_lift=bare.dy_lift))) if k in plane), '?')
        if t.flags & T_CUT and t.cut0_row != NONE:
            # (a live first row: no cut where another piece at the offset ends at that same row, a straddle's pair)
            if not any(u is not t and key(u) == key(t) and u.flags & T_CUT and (u.cut1_row, u.cut1) == (t.cut0_row, t.cut0)
                       for u in tops):
                out.setdefault('frame', set()).add(where)
            continue
        if _top_rows(t, 0, 0) is None:
            # (a probe moves it: the PC row its rows or its cut begin at, where the frame puts that under the panel's
            # first row)
            if t.flags & T_CUT and t.cut0 != CUT_OPEN_LOW:
                pc = t.cut0
            elif t.flags & T_ROWS:
                pc = t.y0 - t.dy0
            else:
                continue
            out.setdefault('row0 (probe)' if pc == 0 else 'pc %d (probe)' % pc, set()).add(where)
            continue
        cuts = set()
        # (a ride-only piece is in the frames that ride alone, where the one-panel picture is PC's own and shows no
        # row above PC row 0: its cut there is the 'ride-only' word, not row0's; a non-ride piece is in the others)
        for lift in range(lo + ROWS if t.flags & T_TOP_ONLY else lo, (hi if t.flags & T_NOT_TOP else ride) + 1):
            for hinge in ((0, HINGE_MOST) if t.dy_hinge else (0,)):
                first, end, offset = _top_rows(t, lift, hinge)
                if first <= 0 or first >= end:
                    continue
                held = False
                for u in tops:
                    if u is t or key(u) != key(t) or {u.flags & T_SIDES, t.flags & T_SIDES} == {T_TOP_ONLY, T_NOT_TOP}:
                        continue
                    r = _top_rows(u, lift, hinge)
                    if r is not None and r[0] < first <= r[1]:
                        held = True
                        break
                if not held:
                    cuts.add((first, first - offset, lift))
        if not cuts:
            continue
        firsts, pcs = {c[0] for c in cuts}, {c[1] for c in cuts}
        if t.flags & T_TOP_ONLY:
            word = 'ride-only %s' % ('row0' if pcs == {0} else 'pc %d..%d' % (min(pcs), max(pcs)))
        elif pcs == {0}:
            word = 'row0'
        elif firsts == {s.top_row + s.band}:
            word = 'band'
        elif all(pc == lift for _f, pc, lift in cuts):
            word = 'lift'
        elif len(pcs) == 1:
            word = 'pc %d' % pcs.pop()
        elif len(firsts) == 1:
            word = 'panel %d' % firsts.pop()
        else:
            word = 'pc %d..%d' % (min(pcs), max(pcs))
        out.setdefault(word, set()).add(where)
    return out


def margin_selectors(s, chains, reached, class_of, clip_rows):
    # A completely culled ACTUAL draw above row zero may have a band picture even when
    # its current branch has none. Keep the qualifying selector per row of this site's
    # own chain. A terminal sprite/call selector can shadow a later, broader selector.
    # The ordinary placement always has first say, including its live cut and its fade.
    margin_rules = {}
    margin_place = None
    if s.bottom != 'as_is':
        return margin_rules, margin_place
    band = s.margin_band
    top_places, open_places = set(), set()
    for pid, (first, count) in enumerate(s.placements):
        for t in s.templates[first:first + count]:
            if t == band:
                open_places.add(pid)
            if t.op == OP_TRANSLATE and t.panel == 0:
                low, high = s.shown_rows(t)
                if low < high:
                    top_places.add(pid)
    for obj, chain in chains.items():
        if class_of[obj] == 'hazard' or reached[obj] <= open_places:
            continue
        offers = stops = 0
        for i, row in enumerate(chain):
            branches = s.branches(row)
            if top_places.intersection(branches) or s.rows[row][0] == TWO_ENDPOINT:
                offers |= 1 << i
            if NONE not in branches and s.rows[row][0] != TWO_ENDPOINT and not s.rows[row][2] & (R_WHEN | R_WHEN_NOT | R_NODE):
                stops |= 1 << i
        if (not chain or not s.terminal(chain[-1])) and s.default in top_places:
            offers |= 1 << len(chain)
        offers &= ~clip_rows[obj]
        if offers:
            margin_rules[obj] = (offers | stops << 8, clip_rows[obj])
    if margin_rules:
        margin_place = s._store([band])
        for obj in margin_rules:
            reached[obj].add(margin_place)
    return margin_rules, margin_place

# The generic battle entry. One scene, declared `"room": "*", "group":
# "entry"`, packed as the directory row (ANY, ENTRY_GROUP) followed by the rooms it may answer
# (FEATURE2_ENTRY_ROOMS). The composer answers a key (R, ENTRY_GROUP) with it only for a room R the pack lists, and
# refuses any other (COMPOSE_REFUSE_SOURCE detail 3). A room is listed when the data's code can make obj_battler
# there in a player's game and the room's reader scan, with the group unbound, finds no read of the image.
# Its twin with the game below, `"group": "entry_below"`, the row (ANY, ENTRY_BELOW_GROUP):
# the same rooms and rules, every template on the bottom panel (FEATURE2_ENTRY_BELOW), the top left the port's.
BATTLER = 'obj_battler'   # the object whose life in an overworld room is a battle's entry (z_battlesplit.c BS_E_SOUL + 1)
DEBUG = ('global', 'debug')


def game_panel_only(where, templates):
    """The generic entry with the game below: the scene is the game panel's alone (the composer draws and clears no
    other: the top panel is the port's consoles, or its backlight off). Its templates are on the bottom panel, the
    game's (PANEL_GAME) or, the canonical fill alone, each panel (PANEL_EACH: the composer makes no piece of it on the
    other panel of such a scene). ValueError for a template on the top panel, or none of the bottom's. The opener
    refuses a top one too (Compose_openPack)."""
    off = sorted({t.panel for t in templates} - {PANELS['bottom'], PANEL_GAME, PANEL_EACH})
    if off or not any(t.panel == PANELS['bottom'] for t in templates):
        raise ValueError('%s: the generic entry with the game below places on the bottom panel alone, not on %s'
                         % (where, off or 'nothing'))


def debug_off(facts):
    """((DEBUG, 0),), the fixed read (compose_code.scan's `fixed`) of a player's game: global.debug is 0. Proven, or
    ValueError: every entry of the data is one the builder can run, no global is stored by a name worked out as the
    game runs, and every store of global.debug is the number 0. The debug keys (obj_mainchara KeyPress 35 and 36, whose
    whole bodies are under `if global.debug == 1`) then make no battle in a player's game."""
    if compose_code.stores_by_name(facts, 'global'):
        raise ValueError('debug_off: the data stores a global by a name worked out as the game runs')
    bad = []
    for entry in sorted(facts.code):
        try:
            fn = facts.fn(entry)
            before = fn.run()
        except compose_code.Cannot as e:
            raise ValueError('debug_off: the builder cannot read %s (%s)' % (entry, e))
        for _i, scope, name, index, value in fn.stores(before):
            if (scope, name) == DEBUG and (index is not None or value is None or value[0] != 'k' or value[1] != 0):
                bad.append('%s stores %r' % (entry, value))
    if bad:
        raise ValueError('debug_off: global.debug is not always 0: %s' % '; '.join(bad))
    return ((DEBUG, 0),)


def _whole(v):
    return isinstance(v, int) and not isinstance(v, bool) or isinstance(v, float) and v.is_integer()


class _Numbers:
    """The whole numbers a variable can hold, as a superset: every write of it anywhere in the data (a global's: every
    store of the global, and every store of the name through an instance the run cannot name; an instance variable's:
    every store of that name to any instance, whatever object runs it), each write's value read by store().
    compose_code.var_numbers reads a subset of these writes for one read, so this bounds every read of the name from
    above. None for a variable the builder cannot bound: a write whose value it cannot read, or a value that depends on
    the variable itself."""

    def __init__(self, facts, fixed):
        self.facts, self.fixed, self.memo, self.runs = facts, fixed, {}, {}

    def run(self, entry):
        if entry not in self.runs:
            fn = self.facts.fn(entry)
            reads = {(ins[1], ins[2]) for ins in fn.ins if ins[0] == 'get'}
            self.runs[entry] = fn, fn.run({k: v for k, v in self.fixed if k in reads})
        return self.runs[entry]

    def var(self, is_global, name):
        key = (is_global, name)
        if key in self.memo:
            return self.memo[key]   # (None while it is worked out: a value that depends on itself)
        self.memo[key] = None
        out = set()
        for entry in sorted(self.facts.code):
            fn, before = self.run(entry)
            if name not in fn.store_names:
                continue
            for i, scope, var, index, value in fn.stores(before):
                if var != name or scope in ('local', 'arg') or (scope == 'global') != is_global and scope is not None:
                    continue
                numbers = self.store(fn, i, index, value)
                if numbers is None:
                    return None
                out |= numbers
        self.memo[key] = out
        return out

    def store(self, fn, i, index, value):
        """The numbers store i of fn can write (fn.stores' index and value), or None."""
        if index is not None:
            return None
        if value is not None and value[0] == 'k':
            return {int(value[1])} if _whole(value[1]) else None
        if value is not None and value[0] == 'var':
            return self.get(value[1], value[2])
        if value is not None or fn.ins[i][0] != 'set':
            return None   # (a store whose value is not the expression just before it: not read here)
        numbers, start = self.expr(fn, i - 1)
        if any(start < ins[1] <= i for ins in fn.ins if ins[0] in ('b', 'bf', 'bt')):
            return None   # (a branch into the expression: another path's stack)
        return numbers

    def get(self, scope, name):
        if scope == 'global':
            return self.var(True, name)
        if scope in ('self', 'other') or isinstance(scope, int):
            return self.var(False, name)
        return None

    def expr(self, fn, end):
        """(the numbers of the expression whose last instruction is fn.ins[end], or None; its first instruction's
        index): a whole number, a conversion, choose(...) of such, + and - of two, a variable's numbers."""
        if end < 0:
            return None, end
        ins = fn.ins[end]
        if ins[0] == 'k':
            return ({int(ins[1])} if _whole(ins[1]) else None), end
        if ins[0] == 'conv':
            return self.expr(fn, end - 1)
        if ins[0] == 'call' and ins[1] == 'choose' and ins[2] > 0:
            out, at = set(), end
            for _ in range(ins[2]):
                got, at = self.expr(fn, at - 1)
                if got is None:
                    return None, at
                out |= got
            return out, at
        if ins[0] == 'bin' and ins[1] in ('add', 'sub'):
            right, at = self.expr(fn, end - 1)
            left, at = self.expr(fn, at - 1) if right is not None else (None, at)
            if left is None:
                return None, at
            return {a + b if ins[1] == 'add' else a - b for a in left for b in right}, at
        if ins[0] == 'get':
            return self.get(ins[1], ins[2]), end
        return None, end


def battle_groups(names, fixed):
    """{entry: the numbers it can store in global.battlegroup}, every entry of the data read with `fixed` (debug_off),
    each store read by _Numbers. ValueError naming each store it cannot read: a group the builder cannot bound could be
    ENTRY_GROUP."""
    if compose_code.stores_by_name(names.facts, None) or compose_code.stores_by_name(names.facts, 'global'):
        raise ValueError('battle_groups: the data stores a variable by a name worked out as the game runs')
    numbers = _Numbers(names.facts, fixed)
    out, bad = {}, []
    for entry in sorted(names.facts.code):
        fn, before = numbers.run(entry)
        for i, scope, name, index, value in fn.stores(before):
            if (scope, name) != ('global', GROUP_GLOBAL):
                continue
            got = numbers.store(fn, i, index, value)
            if got is None:
                bad.append('%s (instruction %d)' % (entry, i))
            else:
                out.setdefault(entry, set()).update(got)
    if bad:
        raise ValueError('battle_groups: the builder cannot read what these store in global.%s: %s'
                         % (GROUP_GLOBAL, ', '.join(bad)))
    return out


# Room-only transitions: only a starter the room can reach whose room change is proved can use the generic row.
# The ordinary reader scan still decides whether that source room can be composed. The quick fights
# (quickcentre): the four Waterfall spear rooms and the six laser rooms, whose obj_battlerquick goes to
# room_fastbattle (its Create's myroom 308); room_fire_newsreport was already listed through an encounter.
ENTRY_TRANSITIONS = (
    (('room_area1_2',), 'obj_battlerflowey', 'room_floweybattle', None),
    (('room_asghouse1', 'room_asghouse2', 'room_asghouse3', 'room_basement1_final', 'room_basement2_final',
      'room_basement3_final', 'room_basement4_final', 'room_lastruins_corridor'),
     'obj_battlerstory', 'room_storybattle', 'myroom'),
    (('room_water8', 'room_water9', 'room_water_undynebridge', 'room_water_undynebridgeend', 'room_fire_lasers1',
      'room_fire8', 'room_fire_newsreport', 'room_fire_conveyorlaser', 'room_fire_core4', 'room_fire_core_laserfun'),
     'obj_battlerquick', 'room_fastbattle', 'myroom'),
)
# The runner's room changes (vm_builtins.c sets its pending room for each): the destination is read for the two that
# name one; any other is no proven destination. A store to the room variable itself changes the room too (the runner's
# pending room), and is never taken as a proof.
GOTO_CALLS = frozenset(('room_goto', 'room_goto_next', 'room_goto_previous', 'room_restart', 'game_restart',
                        'game_end', 'game_load', 'action_another_room', 'action_next_room', 'action_previous_room',
                        'action_current_room', 'action_restart_game', 'action_end_game'))
GOTO_NAMED = frozenset(('room_goto', 'action_another_room'))
# The parent's event run from the child's (the runner registers both names to one function).
INHERITED = frozenset(('event_inherited', 'action_inherited'))
# Code the proof cannot follow: an event or script chosen at run time.
DISPATCH = frozenset(('script_execute', 'event_perform', 'event_perform_object', 'event_user'))


class _InRoom(compose_code.Fn):
    """A code entry run in one room: instance_exists(O) reads 0 for an object O that nothing the room's scan reaches
    is (O itself, or a child of it); every other call reads as Fn's (not known)."""

    def __init__(self, fn, absent):
        super().__init__(fn.ins, fn.addr, fn.texts)
        self.absent = absent

    def _step(self, i, s, bind, texts):
        ins = self.ins[i]
        if (ins[0] == 'call' and ins[1] == 'instance_exists' and ins[2] == 1 and s and s[-1] is not None and
                s[-1][0] == 'k' and s[-1][1] in self.absent):
            return s[:-1] + [compose_code.K(0)], [i + 1]
        return super()._step(i, s, bind, texts)


def _own_events(facts, lookup, obj):
    """The code entries an instance of obj runs as its events: each event's nearest definition up its parents, and the
    parent's own as well where that one calls event_inherited() or action_inherited()."""
    out, taken = [], set()
    for o in lookup.ancestors(obj):
        for kind, subtype, entry in facts.events[o]:
            if (kind, subtype) in taken:
                continue
            out.append(entry)
            fn = facts.fn(entry)
            if not any(ins[0] == 'call' and ins[1] in INHERITED for ins in fn.ins):
                taken.add((kind, subtype))
    return out


def _entry_target_fixed(facts, lookup, starter, dest, var, fixed):
    """Bind a named destination variable only if Create always gives it the one value all writes allow."""
    try:
        if compose_code.var_numbers(facts, lookup, starter, 'self', var, False) != {dest}:
            return None
        for kind, subtype, entry in facts.events[starter]:
            if (kind, subtype) != (0, 0):
                continue
            fn = facts.fn(entry)
            before = fn.run(dict(fixed))
            for i, scope, name, index, value in fn.stores(before):
                if scope == 'self' and name == var and index is None and value == compose_code.K(dest):
                    # Nothing can branch around the write or change its instance before it runs.
                    if not any(ins[0] in ('bf', 'bt', 'b', 'pushenv', 'popenv', 'ret', 'exit') for ins in fn.ins[:i]):
                        return dict(fixed) | {('self', var): dest}
    except compose_code.Cannot:
        return None
    return None


def transition_goes(facts, lookup, names, room, starter, dest, reached, fixed):
    """Whether every room change the starter's code (its events and the scripts they call) can make in `room` goes to
    `dest`, and one does. `reached`: the objects the room's scan reaches (instance_exists of any other reads 0). Not
    proven (False): a store to the room variable, a room change whose room is not a constant, code dispatched at run
    time (DISPATCH), or a parent's event inherited from inside a script."""
    absent = {o for o in range(len(names.objects)) if not any(o in lookup.ancestors(r) for r in reached)}
    bind = dict(fixed)
    bind[('self', 'room')] = bind[('builtin', 'room')] = room
    scripts = {s for s in facts.scripts if s}
    targets, seen = set(), set()
    try:
        stack = _own_events(facts, lookup, starter)
        while stack:
            entry = stack.pop()
            if entry in seen:
                continue
            seen.add(entry)
            fn = _InRoom(facts.fn(entry), absent)
            before = fn.run(bind)
            if any(name == 'room' and scope != 'global' for _i, scope, name, _x, _v in fn.stores(before)):
                return False
            for _i, name, args in fn.calls(before):
                if name in GOTO_CALLS:
                    v = args[0] if name in GOTO_NAMED and args else None
                    targets.add(v[1] if v is not None and v[0] == 'k' and isinstance(v[1], int) else None)
                elif name in scripts:
                    stack.append('gml_Script_' + name)
                elif name in DISPATCH or (name in INHERITED and entry.startswith('gml_Script_')):
                    return False
    except compose_code.Cannot:
        return False
    return targets == {dest}


class EntryRooms:
    """entry_rooms(): rooms, the listed rooms' indices ascending; refused, {room index: [what its scan found]} for a
    room the data's code can make obj_battler in (or a declared transition's starter: ENTRY_TRANSITIONS) that is not
    listed; scan, a compose_code.Scan of the listed rooms
    together (their objects; no reader, nothing unresolved); groups, battle_groups(); owned, the listed rooms that have
    a split scene of their own (build: the generic scene is refused while there is one)."""

    def __init__(self):
        self.rooms, self.refused, self.scan, self.groups, self.owned = [], {}, compose_code.Scan(), {}, []

    def words(self, room_count):
        bits = [0] * ((room_count + 31) // 32)
        for r in self.rooms:
            bits[r >> 5] |= 1 << (r & 31)
        return bits


def entry_rooms(names, lookup):
    """The generic entry's rooms (EntryRooms), or ValueError: no code the builder reads, no obj_battler, a store of
    the group it cannot bound or one at ENTRY_GROUP or past it, or no room at all."""
    facts = getattr(names, 'facts', None)
    if facts is None:
        raise ValueError('the generic entry: the data\'s code is not in a form this builder reads')
    if BATTLER not in names.objects:
        raise ValueError('the generic entry: the data has no %s' % BATTLER)
    fixed = debug_off(facts)
    out = EntryRooms()
    out.groups = battle_groups(names, fixed)
    wrong = sorted({n for numbers in out.groups.values() for n in numbers if not 0 <= n < min(GENERIC)})
    if wrong:
        raise ValueError('the generic entry: the data can store battle groups %s, which the pack cannot key apart from '
                         'its groups (%s)' % (', '.join(map(str, wrong)), ', '.join(map(str, sorted(GENERIC)))))
    battler = names.objects.index(BATTLER)
    sources = {}
    for rooms, obj, target, var in ENTRY_TRANSITIONS:
        if obj not in names.objects or target not in names.rooms:
            continue
        starter, dest = names.objects.index(obj), names.rooms.index(target)
        bind = fixed if var is None else _entry_target_fixed(facts, lookup, starter, dest, var, fixed)
        if bind is not None:
            sources.update((names.rooms.index(src), (starter, dest, bind)) for src in rooms if src in names.rooms)

    def label(i):
        return names.objects[i]
    for room in range(len(names.rooms)):
        # (where a player's game can make one: global.debug read as 0, every group test walked both ways)
        made = compose_code.scan(facts, lookup, room, GROUP_GLOBAL, None, label, fixed).objects
        if battler not in made:
            # (or the declared transition's starter, every room change of it there going to its destination)
            transition = sources.get(room)
            if transition is None:
                continue
            starter, dest, bind = transition
            if starter not in made or not transition_goes(facts, lookup, names, room, starter, dest, made, bind):
                continue
        # (the readers: nothing fixed, the debug keys' code included, the group unbound)
        found = compose_code.scan(facts, lookup, room, GROUP_GLOBAL, None, label)
        if found.clean:
            out.rooms.append(room)
            out.scan.objects |= found.objects
        else:
            out.refused[room] = ['%s: %s' % ('the room\'s own code' if o is None else names.objects[o], ', '.join(w))
                                 for o, w in sorted(found.readers.items(), key=lambda kv: -1 if kv[0] is None else kv[0])]
            out.refused[room] += list(found.unresolved)
    if not out.rooms:
        raise ValueError('the generic entry: no room where the data\'s code makes %s is one the builder bounds' % BATTLER)
    return out


def observer_parts(specs, where, band):
    """Lay a two-map read out as two consecutive observer slots, each with its own proof."""
    parts = []
    for spec in specs:
        if not isinstance(spec, dict) or 'segments' not in spec:
            parts.append((spec, 0))
            continue
        label = f'{where}: observer {spec.get("id", "<unnamed>")}'
        segments = spec['segments']
        if (set(spec) != {'id', 'reader', 'segments'} or not isinstance(spec['id'], str) or
                not isinstance(segments, list) or len(segments) != 2):
            raise ValueError(f'{label}: a two-map read needs exactly two segments')
        for seg in segments:
            if not isinstance(seg, dict) or set(seg) != {'plane', 'rows', 'contributors'}:
                raise ValueError(f'{label}: each segment needs a plane, rows and named contributors')
            rows = seg['rows']
            if (not isinstance(rows, list) or len(rows) != 2 or not all(_is_int(v, 0, ROWS) for v in rows)
                    or rows[0] >= rows[1]):
                raise ValueError(f'{label}: bad segment rows {rows!r}')
        if segments[0]['rows'][1] != band or segments[1]['rows'][0] != band:
            raise ValueError(f'{label}: two segments must meet at PC band row {band}')
        for index, seg in enumerate(segments):
            parts.append((dict(seg, id=f'{spec["id"]}[{index}]', reader=spec['reader']), (OBS_FIRST, OBS_SECOND)[index]))
    if len(parts) > MAX_OBSERVERS:
        raise ValueError(f'{where}: two-map reads exceed the {MAX_OBSERVERS} observer slots')
    return parts


def build_scene(where, sc, room, group, entries, every_entries, every_resolvers, names, lookup, hazards=(), contacts=(),
                hazard_class=(), stage=0, sites=None, game=None, draws=None, bottom='end_at_240', damage_reach=None,
                conservative=None, directions=None, balloons=None, entry=None, ats=None):
    """One scene's blob and the feature bits it uses. hazards: the ledger's attacker side; contacts: what a SOUL
    object's own collision events name; hazard_class: every object that can hurt the SOUL (compose_phases.hazard_class),
    the hold answer's; damage_reach: the objects of it whose code reaches damage (compose_phases.damage_reach), the
    drawing class's (None: hazard_class). bottom: the every-room row's bottom_edge (BOTTOM_EDGE). balloons: the
    every-room row's "balloons" (balloon_decl), checked by balloon_check. entry: the generic entry's rooms
    (entry_rooms), for the generic entry's scenes (a group of GENERIC) alone."""
    s = Scene(where, sc, names, lookup, hazards, contacts, room, bottom)
    s.sites, s.row_scope, s.lingers, s.created = sites or {}, {}, [], set()
    s.draws, s.row_calls = draws or {}, {}
    s.ats, s.row_ats = ats or {}, {}   # created_at's calls (create_ats) and the rows scoped to one
    play = play_id(where, sc, game)
    if s.x.gated:
        entry_of = play_catalog(os.path.join(PLAY_FILES, '%s-play.json' % game), game)[play.id][1]
        compose_phases.check_gated(where, s.x.gated, entry_of.get('flight', {}).get('gate'))
    if stage and (s.x.finale is not None or s.x.phases):
        raise ValueError('%s: a stage after the first has no phases of its own' % where)
    if s.covered and (group in GENERIC or group == ANY):
        raise ValueError('%s: a covered reader is one exact room\'s and group\'s' % where)
    if group in GENERIC:
        # The generic entry: one stage, bounded by the builder's scan of each of its rooms (entry_rooms) and never by
        # a witness (one record cannot stand for every room), and refused while a room of it has a split scene of its
        # own (that scene owns every frame of its room, the entry's too: it must place the SOUL first).
        if entry is None:
            raise ValueError('%s: the generic entry has no rooms (entry_rooms)' % where)
        if s.witness is not None:
            raise ValueError('%s: the generic entry is bounded by the builder\'s scan of each of its rooms, not by a '
                             'witness' % where)
        if stage or s.x.finale is not None or s.x.phases:
            raise ValueError('%s: the generic entry is one stage, with no phases' % where)
        if entry.owned:
            raise ValueError('%s: rooms where the data\'s code makes %s have split scenes of their own (%s): declare '
                             'the entry there' % (where, BATTLER, ', '.join(names.rooms[r] for r in entry.owned)))
    resolvers = sc['compose'].get('resolvers', [])
    if not isinstance(resolvers, list) or not isinstance(every_resolvers, list):
        raise ValueError('%s: bad resolvers' % where)
    declared = [s.add_resolver(r, i, 'scene') for i, r in enumerate(resolvers)]
    declared += [s.add_resolver(r, i, 'every') for i, r in enumerate(every_resolvers)]
    declared = [row for rows in declared if rows is not None for row in rows]   # a resolver the switches leave out has none
    s.retain_fills()

    # Each object's chain: its declared resolvers in order, then its entry class (its own, or its nearest listed
    # ancestor's; the scene's entries before the every-room row's, as the console's classes are built).
    # A ledger object (either side) the every-room row does not list is class bottom.
    # A row scoped to a creator ("created_by") is in the chain of that pair's site object only: the object's own rows
    # and the pair's, in the declared order. A site object is keyed here by its index, past the data's objects.
    classes = entry_classes(len(names.objects), lookup, every_entries, entries, s.hazards, contacts)
    by_scene = classed_by_scene(len(names.objects), lookup, every_entries, entries, s.hazards, contacts)
    real = len(names.objects)   # the data's objects; a site object is past them
    # (the site objects of the creators that inherit from the row's, named by another scene, are that creator's too)
    scoped, pair_of = {}, {}   # site object: (its object, the creator this scene scopes it to); and the pair it is
    for row in declared:
        for b in s.row_objects[row] if row in s.row_scope else ():
            for (b2, y), site in s.sites.items():
                if b2 == b and s.row_scope[row] in lookup.ancestors(y):
                    scoped[site], pair_of[site] = (b, s.row_scope[row]), (b, y)
    # A row scoped to a call ("site") is in the chain of that call's site object only, in the same way: there the
    # "creator" is no object (None), and the pair is the call.
    for row in declared:
        for key in s.row_calls.get(row, ()):
            scoped[s.draws[key]], pair_of[s.draws[key]] = (key[0], None), key
    # A row scoped to a call that creates ("created_at") is in the chain of that call's site object only, in the same
    # way: no creator, and the pair is the call, marked apart from a drawing call.
    for row in declared:
        for key in s.row_ats.get(row, ()):
            scoped[s.ats[key]], pair_of[s.ats[key]] = (key[0], None), key + ('created',)
    classes = dict(enumerate(classes))
    classes.update({site: classes[b] for site, (b, _x) in scoped.items()})

    def base(obj):
        return scoped[obj][0] if obj >= real else obj

    def name_of(obj):
        if obj >= real and len(pair_of[obj]) == 4:
            return '%s created by code %d at %d' % ((names.objects[pair_of[obj][0]],) + pair_of[obj][1:3])
        if obj >= real and len(pair_of[obj]) == 3:
            return '%s drawn by code %d at %d' % ((names.objects[pair_of[obj][0]],) + pair_of[obj][1:])
        return names.objects[obj] if obj < real else '%s created by %s' % tuple(names.objects[o] for o in pair_of[obj])

    def applies(row, obj):
        if row in s.row_calls:
            return obj >= real and pair_of[obj] in s.row_calls[row]
        if row in s.row_ats:
            return obj >= real and len(pair_of[obj]) == 4 and pair_of[obj][:3] in s.row_ats[row]
        return s.row_scope.get(row) in (None, scoped[obj][1] if obj >= real else None)

    chains = {}
    for obj in list(range(real)) + sorted(scoped):
        chain = []
        for row in declared:
            if row in s.row_yield and by_scene[base(obj)]:
                continue   # "yield": "entry": the scene's own entry class places the object
            if base(obj) in s.row_objects[row] and applies(row, obj):
                chain.append(row)
                if s.terminal(row):
                    break
        if not chain or not s.terminal(chain[-1]):
            cls = classes[obj]
            if cls is not None:
                chain.append(s.class_row(cls))
        chains[obj] = chain

    # The lifted layer arena moves each draw whole, and the HUD's own draws in the HUD's rows stay by a resolver (the
    # every-room row's, tools/layout/compose/undertale-every.json). A build that lost it would lift the SOUL off its
    # button: a SOUL object that only its entry class places is refused.
    if s.layer_lifts and not getattr(names, 'fixture', False):
        bare = [name_of(o) for o in sorted(chains) if classes[o] is not None and classes[o] & SOUL and
                not any(r in declared for r in chains[o])]
        if bare:
            raise ValueError('%s: the arena is lifted and nothing but its entry class places %s: the draws of the HUD objects in the '
                             'HUD rows are not lifted (a call_bounds resolver at the seam to "hud": UT.all.hud of the every-room row)'
                             % (where, ', '.join(bare)))

    # --- classes: what a hazard's top copy waits for, and the PC rows an effect shows ---
    # HAZARD: what can hurt the SOUL (the ledger, a collision test in its own code, a bullet parent's family, the
    # scene's hazards.add). ACTOR: declared, or an object the scene puts on the follow's enemy plane. EFFECT: the
    # rest. A hazard's top-panel copy waits until the instance has drawn on the bottom panel ("after_bottom"); an
    # effect shows PC rows [0, 240) only. A declared resolver changes either for its objects, with a case or a reason.
    added = {i for i in range(len(names.objects)) if (s.hazards - set(hazards)).intersection(lookup.ancestors(i))}
    derived = set(hazard_class) | added
    derived |= {site for site, (b, _x) in scoped.items() if b in derived}
    # The drawing class's hazards: those of `derived` whose code reaches damage
    # (compose_phases.damage_reach). An object of hazard_class that cannot reach it is drawn as an effect is, and stays
    # a hazard to the hold answer (hurts(), below: `derived`, unchanged).
    drawn = (set(hazard_class) if damage_reach is None else set(damage_reach)) | added
    # Only these picture demotions have been checked for cross-object damage and with-block writes.
    checked = {'blt_laser', 'obj_answernodule', 'obj_boneplat', 'obj_greenarmor',
               'obj_s_fakefightbt', 'obj_vertplanegreen'}
    # The synthetic Draw/event and pack-publication proofs also use a harmless bullet.
    if getattr(names, 'fixture', False) and sc['room'] == 'room_battle' and group in (5, 6, 7):
        checked.add('obj_bullet')
    unchecked = {names.objects[o] for o in set(hazard_class) - drawn} - checked
    if unchecked:
        raise ValueError('%s: damage_reach_conservative: unreviewed negative damage proof for %s'
                         % (where, ', '.join(sorted(unchecked))))
    drawn |= {site for site, (b, _x) in scoped.items() if b in drawn}
    fades = {q for q, (first, count) in enumerate(s.placements) if any(t.channel & 3 for t in s.templates[first:first + count])}
    memo, modes, declared_set, class_of, shown_top = {}, {}, set(declared), {}, {}
    # Each object's mode on each row a draw of it can reach, [(row id, mode)] in the chain's order up to its first row
    # that always stops a draw, and (None, mode) for the scene's default placement where no such row comes first (None:
    # no resolver id can take it; a resolver may be named "default"): a resolver's own
    # top_copy is that row's alone, which `modes` (the object's, no row) misses. info
    # "top_copy_rows" has it for the hazards.
    row_modes = {}
    effects_open = set()
    # Under as_is, before any class's copy is made: the non-hazards' top pieces open above PC row 0 (Scene.open_top),
    # and a hazard's copy takes them as they were
    top_open = s.open_top() if s.bottom == 'as_is' else 0
    object_class = s.object_classes(sc['compose'].get('classes', []))

    def declared_class(obj):
        """The class the scene declares for the object: its "classes" row's, or its own resolvers' (the first to say
        it), or None."""
        own = [object_class.get(base(obj), {})] + [s.row_class.get(r, {}) for r in chains[obj]]
        return next((c['class'] for c in own if 'class' in c), None)

    layered = s._layer_up() is not None   # (the arena's, fixed when the Scene is made)

    def mode_of(obj, row=None, used=True):
        """How a row's placements are changed for the object. Its class is the object's. top_copy and above_row0 are
        the object's from "classes", or the declaring row's alone (a phase's resolver can say them for that phase)."""
        cls = dict(object_class.get(base(obj), {}))
        cls.update(s.row_class.get(row, {}))
        kind = declared_class(obj)
        if kind is None:
            reaches = any(q in fades for r in chains[obj] for q in s.branches(r) if q != NONE)
            kind = 'hazard' if obj in drawn else 'actor' if reaches else 'effect'
        elif kind == 'effect' and obj in drawn:
            raise ValueError('%s: %s can hurt the SOUL (the builder finds it): it is no effect' % (where, name_of(obj)))
        class_of[obj] = kind
        if kind == 'hazard':
            return {'after_bottom': 'gated', 'always': 'always', 'never': 'never', 'stream': 'stream',
                    'stream_pop_in': 'stream_pop_in'}[cls.get('top_copy', 'after_bottom')]
        if cls.get('top_copy') == 'never':
            # An effect or an actor declared with no top copy: its placement's Bottom pieces alone, and no arena piece
            # for its rows above the lift (_layer_up). The class keys admit the word for every class, so it is heeded
            # for an effect or an actor as for a hazard: without this, its "never" would take _layer_up's Top piece
            # regardless (G80's falling limbs). It gets the box offset and no Top.
            return 'never'
        if kind == 'effect':
            # An effect on the stream (an object that hurts nothing, moving with the bullets it meets: G81's shots).
            if cls.get('top_copy') == 'stream':
                return 'stream'
            if cls.get('top_copy') == 'stream_pop_in':
                raise ValueError("%s: %s is an effect: the latch of top_copy stream_pop_in is a hazard's landed bit (an effect "
                                 'heeds "stream" alone)' % (where, name_of(obj)))
            # In every Split scene an effect on the top screen is never cut at PC row 0 or
            # the band; open is the default. One declared "above_row0": "clip" keeps both cuts. One
            # declared "above_row0": "show" is placed as an actor is (no class cut at all: an extending
            # row's pieces run past PC row 240 too); outside "as_is" (no real UT Split scene) that is its rows as
            # declared.
            if cls.get('above_row0') == 'clip':
                return 'effect'
            if cls.get('above_row0') != 'show':
                # Without as_is the bottom side stays as it was: PC rows from 240 on are off the bottom panel
                # ("effect_low"). Under as_is an effect draws past PC's edge as an actor does.
                if used and chains[obj]:
                    # (named by a row or an entry: an object no row names is at the scene's default placement, open
                    # too; the default placement's class copy is made for an object whose chain may end on it)
                    effects_open.add(obj)
                if s.bottom != 'as_is':
                    return 'effect_low'
        elif cls.get('top_copy') in STREAM_MODES:
            raise ValueError('%s: %s is an actor: an actor is placed as its rows say, never on the stream' % (where, name_of(obj)))
        return 'layer_up' if layered else None

    # Each object's declared class, read before its rows are cloned for its class below: a clone has no class of its
    # own, so declared_class on the new chains would miss what a resolver declared.
    declared_of = {obj: declared_class(obj) for obj in chains}
    synthetic, never_moved = {}, set()
    clip_rows = {}
    # Fixed geometry, mounted art and the named stream keep the authored mapping.
    # Only travelling criteria select a second placement for the same draw.
    by_direction = {}
    for i, rule in enumerate(directions or ()):
        by_direction.setdefault(rule['object'], []).append((i, rule))
    direction_uses, unlisted = {}, set()
    authored = {r['id']: r for r in resolvers + every_resolvers if 'id' in r}
    shifted = {p: {t.panel for t in s.templates[first:first + count] if t.op == OP_TRANSLATE and t.dx}
               for p, (first, count) in enumerate(s.placements)} if any(t.dx for t in s.templates) else {}
    shifted_bottom = {p for p, panels in shifted.items() if 1 in panels}

    def refuse_hazard_row(obj, row):
        places = s.branches(row) if row is not None else (s.default,)
        # The dynamic answer copies the from endpoint's dx onto both panels.
        dynamic_dx = row is not None and s.rows[row][0] == TWO_ENDPOINT and s.templates[s.rows[row][14]].dx
        if dynamic_dx or shifted_bottom.intersection(places):
            raise ValueError('%s: hazard_bottom_dx: %s resolver %s places a hazard on Bottom with nonzero dx'
                             % (where, name_of(obj), s.row_ids[row] if row is not None else 'default'))
        # A chain's copies are picture alone: a hazard's hitbox is its one draw, so none of its own, whatever its
        # top_copy ("always" and "never" included: the class decides, not the mode it reduces to).
        if row is not None and s.rows[row][0] == TWO_ENDPOINT and s.rows[row][10]:
            raise ValueError('%s: resolver %s gives a hazard a chain: its copies would show where nothing hits'
                             % (where, s.row_ids[row]))

    def direction(obj, row, mode):
        resolver = s.row_ids[row] if row is not None else None
        when = authored.get(resolver, {}).get('when')
        covered = False
        travel = None
        for i, rule in by_direction.get(names.objects[base(obj)], ()):
            criterion = rule['criterion']
            phase = rule.get('phase_scope')
            if phase is not None and when != {'EX': 'ex_live', 'pre-EX': '!ex_live'}[phase]:
                continue
            if 'resolver' in rule and resolver != rule['resolver']:
                continue
            if 'created_by' in rule and (obj not in scoped or scoped[obj][1] is None or
                                         names.objects[scoped[obj][1]] != rule['created_by']):
                continue
            if criterion == 'stream' and mode not in STREAM_MODES:
                continue
            # A named play may replace the legacy continuation with its authored stream.
            if (mode in STREAM_MODES and 'stream_play' in rule and
                    rule['stream_play'] == sc['compose'].get('play')):
                covered = True
                direction_uses.setdefault(i, set()).add(base(obj))
                continue
            if criterion not in AUTHORED_DIRECTION:
                exit_stream = mode == 'stream' and criterion == 'continue' and rule.get('incoming_top') == 'never'
                if (mode not in ('gated', 'always') and not exit_stream) or (when == '!ex_live' and mode == 'always'):
                    continue
                if travel is not None:
                    raise ValueError('%s: overlapping travelling hazard selectors for %s' % (where, name_of(obj)))
                travel = rule
            covered = True
            direction_uses.setdefault(i, set()).add(base(obj))
        if travel is not None:
            motion = travel['motion']
            incoming = travel.get('incoming_top', 'clip')
            return incoming, MOTION_KIND[motion['kind']] if motion is not None else 0
        if not covered and mode == 'gated' and directions is not None and sc.get('split'):
            unlisted.add(obj)
            # The dynamic resolver clips its own pieces at PC row zero.
            return ('clip' if row is None or s.rows[row][0] != TWO_ENDPOINT else None), 0
        return None, 0

    def actor_clip(obj, row, placed):
        """Whether an actor's row declares "above_row0": "clip" (its own key, for
        Omega Flowey's stylus row). Its draws get no picture above PC row 0: the margin's band is off
        in every frame the row answers the draw (the chain's clipped bit, as an effect's; compose.c marginDraw). The
        row as placed (`placed`, its clone for the class) must show no PC row above 0 itself, or the word is untrue."""
        if class_of[obj] != 'actor' or s.row_class.get(row, {}).get('above_row0') != 'clip':
            return False
        for q in s.branches(placed):
            first, count = s.placements[q] if q != NONE else (0, 0)
            for t in s.templates[first:first + count]:
                if t.op == OP_TRANSLATE and (not s.fixed_offset(t) or s.shown_rows(t)[0] < s.offset(t)):
                    raise ValueError('%s: resolver %s: an actor\'s "above_row0": "clip" turns the margin off where the row '
                                     'answers, and its own placement %d can show PC rows above 0' % (where, s.row_ids[row], q))
        return True

    for obj in sorted(chains):
        chain, new = chains[obj], []
        clipped = 0
        reached = row_modes.setdefault(obj, [])
        for row in chain:
            mode = mode_of(obj, row)
            if reached is not None:
                reached.append((s.row_ids[row], mode))
                if s.terminal(row):
                    reached = None
            hazard = class_of[obj] == 'hazard'
            if hazard or obj in drawn:
                refuse_hazard_row(obj, row)
            if mode == 'effect':
                clipped |= 1 << len(new)
            incoming, motion = direction(obj, row, mode)
            center_stream = hazard and mode in STREAM_MODES and any(shifted.get(p) for p in s.branches(row))
            new.append(s.clone(row, mode, memo, incoming, motion, center_stream=center_stream) if mode else row)
            if actor_clip(obj, row, new[-1]):
                clipped |= 1 << len(new) - 1
        fallback = not chain or not s.terminal(chain[-1])
        mode = mode_of(obj, used=fallback)
        if fallback and reached is not None:
            reached.append((None, mode))
        if mode == 'effect':
            clipped |= 1 << len(new)
        if fallback and (class_of[obj] == 'hazard' or obj in drawn):
            refuse_hazard_row(obj, None)
        if mode and fallback:
            # The default placement is the scene's; this class's copy of it is a row of the object's own.
            hazard = class_of[obj] == 'hazard'
            incoming, motion = direction(obj, None, mode)
            v = s.variant(s.default, mode, incoming == 'clip', hazard)
            for key, pids in (('moved', s.hazard_moved), ('as_placed', s.hazard_as_placed)):
                if mode == 'gated' and s.default in pids:
                    s.hazard_rows[key].add('default')
            if mode in ('effect', 'effect_low', 'layer_up') and s.default in s.layer_up_added:
                s.layer_up_rows.add('default')
            if mode in STREAM_MODES and s.default in s.stream_moved:
                s.hazard_rows['stream'].add('default')
            if v != s.default or motion:
                if motion:
                    if 'motion' not in synthetic:
                        synthetic['motion'] = s.add_row('default~motion', None, FIXED, place=(s.default, NONE, NONE, NONE))
                    new.append(s.clone(synthetic['motion'], mode, memo, incoming, motion))
                else:
                    if v not in synthetic:
                        synthetic[v] = s.add_row('default~%s' % mode, None, FIXED, place=(v, NONE, NONE, NONE))
                    new.append(synthetic[v])
        if mode == 'gated' and (any(q in s.hazard_never for r in chain for q in s.branches(r)) or
                                (s.default in s.hazard_never and (not chain or not s.terminal(chain[-1])))):
            never_moved.add(obj)
        if class_of[obj] == 'hazard' and obj in drawn and declared_class(obj) is None:
            # A hazard a declared resolver puts on the top panel somewhere other than the arena's own continuation
            # is placed as an actor is (a body, a warning that lives up there). The builder does not pick: the
            # declaration says which it is, by its class. A top_copy alone does not say it.
            for row in chain:
                if row not in declared_set:
                    continue
                for q in s.branches(row):
                    first, count = s.placements[q] if q != NONE else (0, 0)
                    if any(t.op == OP_TRANSLATE and t.panel == 0 and not (t.dy_hinge == 1 and t.dy_lift == -1) and not s._arena_up(t)
                           for t in s.templates[first:first + count]):
                        shown_top.setdefault(name_of(obj), s.row_ids[row])
        if len(new) > MAX_CHAIN:
            raise ValueError('%s: object %s has %d resolvers in its order, over %d' % (where, name_of(obj), len(new), MAX_CHAIN))
        chains[obj] = new
        clip_rows[obj] = clipped
        modes[obj] = mode
    if shown_top and not getattr(names, 'fixture', False):
        raise ValueError('%s: %d objects that can hurt the SOUL are placed on the top panel by a declared resolver, and nothing '
                         'says whether each is an actor or a hazard there: %s. Declare `class`: "actor" with a case, or "hazard" '
                         '(and `top_copy` "after_bottom", "always" or "never" with a ruling), on the resolver or in "classes"'
                         % (where, len(shown_top), ', '.join('%s (%s)' % kv for kv in sorted(shown_top.items()))))
    if balloons is not None:
        balloon_check(where, s, chains, {r['id']: r for r in resolvers + every_resolvers if isinstance(r, dict) and 'id' in r},
                      balloons, base, name_of, lambda o: o >= real and scoped[o][1] is not None)

    def reach(obj):
        """Every placement the object's draws can get; "dynamic" for a draw-dependent one."""
        out = set()
        for row in chains[obj]:
            out.update(p for p in s.branches(row) if p != NONE)
            if s.rows[row][0] == TWO_ENDPOINT:
                out.add('dynamic')
        if not chains[obj] or not s.terminal(chains[obj][-1]):
            out.add(s.default)
        return out

    reached = {obj: reach(obj) for obj in chains}
    margin_rules, margin_place = margin_selectors(s, chains, reached, class_of, clip_rows)
    everything = set().union({s.default}, *reached.values())
    # The lifted layer arena: a draw that holds the whole view is not lifted. Each placement a draw can get has its
    # stay placement (the same pieces, the arena's without the lift), and a draw can get that one too.
    stays = {}
    if s.layer_lifts:
        for q in sorted(p for p in everything if p != 'dynamic'):
            v = s.stay(q)
            if v:
                stays[q] = v
        for obj in reached:
            reached[obj] |= {stays[q] for q in reached[obj] if q in stays}
        everything |= set(stays.values())

    def reach_when(obj, slot, on, margin=True):
        """reach(obj) in the frames where the probe in `slot` is not 0 (`on`) or is 0: a row whose `when` names that
        probe is passed in the other state, and one that tests that probe alone (any event, no other filter, no next
        match) ends the chain in its own, as a terminal row does (compose.c Compose_frame's COMPOSE_RESOLVER_WHEN test).
        The probe is a NAMED one, sampled in every frame the composer answers (an unsampled one refuses the frame), so
        the two states are every frame. What else the object can get (a stay, the margin's place) is kept; the margin's
        place only while a row that can answer in that state (or the default) has no clipped bit (an effect's "clip",
        actor_clip): the composer's band is off in every frame a clipped row answers (compose.c marginDraw). With
        `margin` False the margin's place is left out where no row of that state gives it (the synthetic margin route
        takes only a draw wholly above PC row 0, which shows no PC row a read has, as a moving observer's proof drops
        it)."""
        out, clipped, open_margin = set(), clip_rows[obj], False
        for i, row in enumerate(chains[obj]):
            kind, event, flags, when = s.rows[row][:4]
            places = s.branches(row)
            alone = event == 0xFF and kind != TWO_ENDPOINT and NONE not in places
            if flags & (R_WHEN | R_WHEN_NOT) and not flags & R_NODE and when == slot:
                if bool(flags & R_WHEN) != on:
                    continue
                alone = alone and not flags & (R_FILTERS & ~(R_WHEN | R_WHEN_NOT))
            else:
                alone = s.terminal(row)
            out.update(p for p in places if p != NONE)
            open_margin = open_margin or not clipped >> i & 1
            if kind == TWO_ENDPOINT:
                out.add('dynamic')
            if alone:
                break
        else:
            out.add(s.default)
            open_margin = open_margin or not clipped >> len(chains[obj]) & 1
        out |= reached[obj] - reach(obj) - set(stays.values()) - (set() if margin and open_margin else {margin_place})
        return out | {stays[q] for q in out if q in stays}

    # The placements a draw gets only as a cover row's `then` (and their stays). A fill there is a cover's: the
    # composer answers a declared observer's read over it only when the call's ACTUAL bounds held the whole view with
    # no slack (COMPOSE_WRITE_HOLDS), so it covered every pixel PC's view has, the read's rows too, as the fill does on
    # every panel. Any other fill is a clash.
    cover_then, other = set(), {s.default}
    for obj in chains:
        for row in chains[obj]:
            for k, p in enumerate(s.branches(row)):
                if p != NONE:
                    (cover_then if s.rows[row][0] == COVER and k == 0 else other).add(p)
    other |= {stays[q] for q in other if q in stays}
    cover_fills = (cover_then | {stays[q] for q in cover_then if q in stays}) - other

    # What the scene's code can reach (compose_code.scan): the readers nobody declared (below), and the draws of no
    # instance (compose_code.no_instance_draws), which get the scene's default
    # (ctr_m0b.inc passes COMPOSE_NO_OBJECT). A plane that follows a probe leaves the default out of its per-state proof
    # only when that list is empty, and then its observer carries OBS_NO_DEFAULT: the composer refuses the read after a
    # draw of no object in the interval (compose.c observeResolve), and the adapter says it (UNEXPECTED).
    facts = getattr(names, 'facts', None)
    # The generic entry's rows read the union of their rooms' scans (entry_rooms).
    found = entry.scan if group in GENERIC else compose_code.scan(
        facts, lookup, room, GROUP_GLOBAL, None if group == ANY else group, lambda i: names.objects[i])
    unowned = compose_code.no_instance_draws(facts, room, found)

    observers, whens, masks, default_mask, conflict = [], [], {obj: 0 for obj in chains}, 0, None
    state_reach = {}   # a followed probe's state: every placement a live draw (or one of no instance) can get in it
    ids, moving = set(), set()
    parts = observer_parts(s.observer_specs, where, s.band)
    for i, (o, part) in enumerate(parts):
        if (not isinstance(o, dict) or set(o) - {'id', 'reader', 'plane', 'contributors', 'rows', 'runtime_contributors', 'planes_when',
                                                 'read_at'} or
                'plane' not in o or type(o.get('runtime_contributors', False)) is not bool or
                not isinstance(o.get('id'), str) or o['id'] in ids):
            raise ValueError('%s: bad observer %r' % (where, o))
        if o['plane'] in s.rest_only:
            raise ValueError('%s: observer %s: no read is answered from the plane that fades' % (where, o['id']))
        ids.add(o['id'])
        index = s.one_piece(o['plane'], 'an observer', PANELS['bottom'] if part == OBS_SECOND else None)
        mine = s.templates[index]
        if part and mine.panel != (PANELS['top'] if part == OBS_FIRST else PANELS['bottom']):
            raise ValueError(f'{where}: observer {o["id"]}: two-map panels must be Top then Bottom')
        # A plane that moves with the lift alone, its rows' lift terms its offset's (lift-only: the PC rows it shows are
        # the same at every lift). With a lift probe it moves: the composer checks its reads frame by frame
        # (COMPOSE_FEATURE_MOVING_READ), so its proof here is its contributors' and the fills'. The probe's declared
        # range is not used: no proof here leans on where the lift can be. Under a constant lift
        # (a number) it never moves, and its contributors can still be checked draw by draw.
        lifted = mine.flags & T_ROWS and mine.dy_lift
        lift_only = (mine.dy_lift != 0 and mine.dy_probe == NONE and mine.dy_hinge == 0 and not mine.flags & (T_RIDE | T_ROWS_PROBE) and
                     (mine.y0_lift, mine.y1_lift) == ((mine.dy_lift,) * 2 if lifted else (0, 0)))
        moves = s.lift_probe != NONE and lift_only
        if part == OBS_FIRST and moves:
            raise ValueError(f'{where}: observer {o["id"]}: the first segment needs fixed panel rows')
        if not moves and (not s.fixed_offset(mine) or mine.flags & T_ROWS_PROBE or (s.lift_varies and (mine.y0_lift or mine.y1_lift))):
            raise ValueError('%s: observer %s: plane %s moves with a probe or the hinge, or its rows move apart from its '
                             'offset; an observed plane needs a fixed offset and fixed rows, or one that moves with the '
                             'lift probe alone, its rows with it' % (where, o['id'], o['plane']))
        if moves:
            moving.add(i)
        own = s._store((mine,))
        # The PC rows it reads: declared, or all the plane shows. They must be rows the plane shows.
        dy, (shown0, shown1) = s.offset(mine), s.shown_rows(mine)
        rows = o.get('rows', [max(0, shown0 - dy), min(ROWS, shown1 - dy)])
        if (not isinstance(rows, list) or len(rows) != 2 or not all(_is_int(v, 0, ROWS) for v in rows) or rows[0] >= rows[1] or
                rows[0] + dy < shown0 or rows[1] + dy > shown1):
            raise ValueError('%s: observer %s: bad rows %r (PC rows [r0, r1) that plane %s shows: %d-%d)'
                             % (where, o['id'], rows, o['plane'], shown0 - dy, shown1 - dy))
        runtime = o.get('runtime_contributors', False)
        if runtime and (not lift_only or not o.get('contributors')):
            raise ValueError('%s: observer %s: runtime contributors require a lift-only plane and named contributors' %
                             (where, o['id']))
        if runtime and any(r[19] for r in s.rows):
            raise ValueError('%s: observer %s: runtime contributors cannot verify extended or lingering draws' %
                             (where, o['id']))
        # A plane that follows a probe ("planes_when": {probe: plane}; for example Omega Flowey's death
        # capture, read on the bottom panel while hg_on_bottom holds): in a frame where the named probe is not 0 the
        # read is through that plane, else through `plane`. Both are fixed one-piece planes that show the rows, and
        # each state of the probe is proved apart below (ComposePackObserverWhen).
        follow = None
        if 'planes_when' in o:
            when = o['planes_when']
            if not isinstance(when, dict) or len(when) != 1 or not all(isinstance(v, str) for v in when.values()):
                raise ValueError('%s: observer %s: planes_when is {"probe": "plane"}: one named probe and the plane the read '
                                 'is through while it is not 0' % (where, o['id']))
            (probe_name, alt_name), = when.items()
            if moves or runtime:
                raise ValueError('%s: observer %s: a plane that follows a probe is a fixed plane\'s, with no runtime '
                                 'contributors' % (where, o['id']))
            slot = s._named_probe({'probe': probe_name}, 'observer %s planes_when' % o['id'])
            if alt_name in s.rest_only:
                raise ValueError('%s: observer %s: no read is answered from the plane that fades' % (where, o['id']))
            alt_index = s.one_piece(alt_name, 'an observer\'s planes_when')
            alt = s.templates[alt_index]
            ady, (a0, a1) = s.offset(alt), s.shown_rows(alt)
            if (not s.fixed_offset(alt) or alt.flags & (T_ROWS_PROBE | T_CUT) or (s.lift_varies and (alt.y0_lift or alt.y1_lift)) or
                    (s.lift_probe != NONE and (alt.dy_lift or alt.y0_lift or alt.y1_lift)) or rows[0] + ady < a0 or rows[1] + ady > a1):
                raise ValueError('%s: observer %s: planes_when plane %s needs a fixed offset and fixed rows that show PC rows '
                                 '%d-%d' % (where, o['id'], alt_name, rows[0], rows[1]))
            follow = (probe_name, slot, alt_name, alt)
        # A read that runs outside the room draw ("read_at": "step"; for example Omega
        # Flowey's death capture, obj_vsflowey_heartdefeated's Create made from obj_vsflowey_heart's Step): on PC it finds
        # the image the last Draw left, which the port keeps for it (COMPOSE_OBSERVER_STEP). The word is checked against
        # the code (compose_code.read_times): every event of the reader that may read the image runs outside the room
        # draw. Without the word nothing is checked and nothing changes.
        step = 'read_at' in o
        if step:
            if o['read_at'] != 'step':
                raise ValueError('%s: observer %s: read_at is "step" (the read runs outside the room draw), or absent' % (where, o['id']))
            reader = lookup.one_object(o['reader'])
            times = compose_code.read_times(facts, lookup, room, found, reader, lambda i: names.objects[i])
            wrong = ['%s: %s' % (entry, when) for entry, when in sorted(times.items(), key=lambda kv: str(kv[0])) if when != 'step']
            if wrong or not times:
                raise ValueError('%s: observer %s: read_at "step", but not every read of the image by %s runs outside the room '
                                 'draw: %s' % (where, o['id'], o['reader'], '; '.join(wrong) or 'no event of it reads the image'))
        # (a two-map read's segment, `part` OBS_FIRST/OBS_SECOND, has neither word: observer_parts admits plane, rows and
        # contributors only)
        observers.append((lookup.one_object(o['reader']), index, (OBS_RUNTIME_CONTRIBUTORS if runtime else 0) |
                          (OBS_WHEN | (0 if unowned else OBS_NO_DEFAULT) if follow else 0) | (OBS_STEP if step else 0) | part,
                          rows[0], rows[1]))
        whens.append((follow[1], alt_index, 0) if follow else (NONE, NONE, 0))
        if 'contributors' in o:
            if not isinstance(o['contributors'], list) or not o['contributors']:
                raise ValueError('%s: observer %s: bad contributors' % (where, o['id']))
            members = set()
            for name in o['contributors']:
                members |= lookup.family(name)
            members |= {site for site, (b, _x) in scoped.items() if b in members}
            seen = set().union(*(reached[m] for m in members))
            if i in moving and margin_place in seen:
                # The synthetic margin route is offered only to draws wholly above PC row 0.
                # Keep the same placement in the proof if a resolver or stay can also choose it.
                ordinary = set().union(*(reach(m) for m in members))
                if margin_place not in ordinary and all(stays.get(q) != margin_place for q in ordinary):
                    seen.remove(margin_place)
        else:
            members, seen = set(chains), everything
            default_mask |= 1 << i
        for m in members:
            masks[m] |= 1 << i
        if i in moving and not runtime:
            # The piece its contributors get is the one it reads through: the plane's, as their class has it (an
            # effect's arena piece is cut at PC row 240, and end_at_240 cuts every arena piece so), so their map is
            # its map. A cut by numbers keeps its PC rows at every lift; the composer checks the rows against it.
            # (beside it, the lifted layer arena's piece for the rows above the lift, _layer_up's: on the top panel,
            # PC rows [0, L), so never on the panel rows the read is through; the composer's map check faults a read
            # whose rows the lift puts above the bottom panel's first, WHY_MAP)
            got = {q for q in seen if q != 'dynamic' and q not in set(stays.values())}
            first, count = s.placements[next(iter(got))] if len(got) == 1 else (0, 0)
            plane = [k for k in range(first, first + count) if not (s.templates[k].panel != mine.panel and s._is_layer_up(s.templates[k]))]
            piece = s.templates[plane[0]] if len(plane) == 1 else None
            if (piece is not None and s._plain(piece) == s._plain(mine) and piece.cut0_row == NONE and piece.cut1_row == NONE and
                    (not piece.flags & T_CUT or ((piece.cut0 == CUT_OPEN_LOW or piece.cut0 <= rows[0]) and
                                                 (piece.cut1 == CUT_OPEN_HIGH or piece.cut1 >= rows[1])))):
                own, index = next(iter(got)), plane[0]
                if part == OBS_SECOND and bottom == 'end_at_240':
                    # Match the arena draw's final clip after end_at_240. The observer's template itself is held.
                    sample = s._pc_rows(piece, above=False)
                    index = s.placements[s._store((sample,))][0]
                observers[-1] = (observers[-1][0], index) + observers[-1][2:]
        # What the pack proves for the read. Its contributors' draws get its one map and nothing else; and no draw of
        # the scene, whoever makes it, can put a pixel on the panel rows it reads under another offset (a piece at
        # the same offset shows there what PC has there). A fill any draw can get is a clash: it colours every owned
        # pixel, the read rows too, where PC's call coloured only what it covered (its scissor, its alpha and its
        # own edge are not the builder's to prove). Not proved here, and the declaration's to state: that the
        # contributors are all the draws PC has on those rows. A cover row's fill is the exception (cover_fills).
        # A plane that moves, or one whose contributors are checked draw by draw (runtime: every draw's pieces against
        # its read, COMPOSE_WRITE_CROSSES and the missing rows): what other draws put on its rows is checked frame by
        # frame, so only its contributors and the fills are proved here.
        # (a moving plane's contributors may get its stay too, the layer arena's draw that holds the whole view: the
        # composer takes that one as any contributor's write under another map, frame by frame)
        # Prove a fixed plane's contributors piece by piece, by map and not by placement:
        # each placement they can get has one piece that is the observer's map, and any other piece is on
        # the other panel with every PC row it can show outside the read's (a plane continued past the hinge, Omega
        # Flowey's `view`), so it neither supplies nor corrupts the read. compose.c contributorOtherMap checks the
        # frame's maps the same way.
        # A plane that follows a probe: each state of the probe is proved apart, with the placements a draw can get in
        # that state (reach_when) and the plane the read is through in it. A failure refuses the pack and names the
        # state, the contributor (or the placement and who gets it) and the plane.
        # (runtime: a plane whose contributors are checked draw by draw, moving or fixed under a constant
        # lift, proves only its fills here, as the comment above says)
        if i in moving:
            clash = not runtime and seen - ({stays[own]} if own in stays else set()) != {own}
            states = [(None, o['plane'], mine, everything, None)]
        elif follow is None:
            clash = not runtime and (not seen or 'dynamic' in everything or
                                     not all(q in cover_fills or s.reads_through(q, mine, rows, o['id']) for q in seen))
            states = [(None, o['plane'], mine, everything, None)]
        else:
            # Only what the scene can make live draws (compose_code.scan: the objects its code reaches; every object
            # when the scan cannot follow it or there is no data): an object no code of the scene reaches has no
            # instance to draw. The composer still checks every object's map at run time (masks: all of them). A
            # contributor the declaration names is proved whether reached or not.
            live_draws = (set(chains) if facts is None or found.unresolved else
                          {obj for obj in chains if base(obj) in found.objects})
            named = 'contributors' in o
            clash, states = False, []
            for on in (False, True):
                state = '%s %s' % (follow[0], 'not 0' if on else '0')
                plane_name, read_t = (follow[2], follow[3]) if on else (o['plane'], mine)
                got = {obj: reach_when(obj, follow[1], on) for obj in chains if obj in live_draws}
                # The default only when a draw of no instance can get it (no_instance_draws); else no draw does, and
                # the composer refuses the read after any that comes all the same (OBS_NO_DEFAULT, set above).
                every = set().union({s.default} if unowned else set(), *got.values())
                if 'dynamic' in every:
                    raise ValueError('%s: observer %s: with %s a draw can get a placement worked out per draw, and the read is '
                                     'through plane %s' % (where, o['id'], state, plane_name))
                # A placement a contributor gets only as a cover row's `then` (cover_fills) is taken as the loop below
                # takes it from any draw: the composer answers the read over that fill only while the call's ACTUAL
                # bounds held the whole view (COMPOSE_WRITE_HOLDS), so it covered the read's rows as PC's call did
                # (for example Omega's full-view rectangles, obj_flowey_master's, read by the
                # death capture that names no contributors).
                for m in sorted((m for m in members if named or m not in chains or m in live_draws), key=str):
                    for q in sorted(reach_when(m, follow[1], on, margin=False) if m in chains else {s.default}, key=str):
                        if q not in cover_fills and not s.reads_through(q, read_t, rows, o['id']):
                            raise ValueError('%s: observer %s: with %s contributor %s can get placement %s, which is not a '
                                             'read through plane %s alone' % (where, o['id'], state, name_of(m), q, plane_name))
                states.append((state, plane_name, read_t, every, got))
                state_reach.setdefault(state, set()).update(every - {'dynamic'})
        for state, plane_name, read_t, every, got in states:
            read_dy = s.offset(read_t)
            for q in sorted(every - {'dynamic'}, key=str):
                first, count = s.placements[q]
                bad = False
                for t in s.templates[first:first + count]:
                    if t.op == OP_FILL:
                        bad = bad or q not in cover_fills
                        continue
                    if i in moving or runtime:
                        continue
                    if t.panel not in (read_t.panel, PANEL_GAME):
                        continue
                    if t.panel != PANEL_GAME and s.fixed_offset(t) and s.offset(t) == read_dy and t.dx == read_t.dx:
                        continue
                    y0, y1 = s.shown_rows(t)
                    if y0 < rows[1] + read_dy and y1 > rows[0] + read_dy:
                        bad = True
                if bad and state is not None:
                    who = sorted(name_of(obj) for obj in got if q in got[obj])[:4]
                    if q == s.default and unowned:
                        who.append('the scene\'s default')
                    raise ValueError('%s: observer %s: with %s placement %s (%s) puts a fill or a piece under another '
                                     'offset on the read\'s rows of plane %s%s' % (where, o['id'], state, q, ', '.join(who),
                                                                                  plane_name,
                                     '' if q != s.default or not unowned else ' (a draw of no instance gets the default: %s)' %
                                     '; '.join(unowned[:3])))
                clash = clash or bad
        if clash:
            if part:
                raise ValueError(f'{where}: observer {o["id"]}: a segment cannot be proved from its sampling map')
            if conflict is None:
                conflict = i

    for i, (reader, _, part, start, end) in enumerate(observers):
        if part != OBS_FIRST:
            continue
        end = observers[i + 1][4]
        for j, (other, _, kind, lo, hi) in enumerate(observers):
            if other != reader or j == i or kind == OBS_SECOND:
                continue
            if kind == OBS_FIRST:
                hi = observers[j + 1][4]
            if start < hi and lo < end:
                raise ValueError(f'{where}: observer {parts[i][0]["id"]}: two-map rows overlap observer {parts[j][0]["id"]}')

    opaque = set()
    cover_sprites = sc['compose'].get('opaque_read_sprites')
    if cover_sprites is not None:
        if (not isinstance(cover_sprites, list) or not cover_sprites or len(observers) != 1 or
                not observers[0][2] & OBS_RUNTIME_CONTRIBUTORS):
            raise ValueError(f'{where}: opaque_read_sprites requires a list of sprites and one runtime observer')
        facts = names.facts
        if facts.frame_items is None:
            raise ValueError(f'{where}: opaque_read_sprites needs original frame indices')
        for name in cover_sprites:
            sprite = lookup.sprite(name)
            try:
                items = facts.frame_items(sprite)
                proved = compose_texels.opaque_frames(facts.frames(sprite))
            except (compose_code.Cannot, compose_texels.Unread) as exc:
                raise ValueError(f'{where}: cannot certify {name}: {exc}') from exc
            if not proved:
                raise ValueError(f'{where}: {name} has no fully opaque stored frame')
            opaque.update(items[i] for i in proved)

    entrants = entrant_rows(where, sc['compose'], s, lookup)
    if entrants and (room == ANY or group in GENERIC):
        raise ValueError(f'{where}: no entrants in a generic entry')

    # Uniform: every draw is under one map that shows the whole PC image where PC has it (offset 0, every row), so a
    # reader nobody declared still finds any rectangle it asks for.
    uniform = len(everything) == 1 and 'dynamic' not in everything
    if uniform:
        first, count = s.placements[next(iter(everything))]
        only = s.templates[first]
        uniform = (count == 1 and only.op == OP_TRANSLATE and only.flags == 0 and only.dy_probe == NONE and
                   only.dx == 0 and only.dy0 == 0 and only.dy_lift == 0 and only.dy_hinge == 0)

    # The stylus's whole place: before the Draw-writer check below, which asks of every read the scene's probes take
    # as they stand, the `while`'s own read included.
    whole = touch_whole(where, sc['compose'], s, stage, observers, play)
    guard = compose_while(where, sc, s, stage, observers, play)

    # Readers nobody declared. A caller's plan can bound the game's reads to the observers only when the scene's own
    # code reaches no other read of the image (compose_code.scan), or a declared witness stands for that. Without
    # either the scene is one anyone may read: composed only when every draw has the one whole map.
    declared_readers = {o[0] for o in observers}
    loose = {('the room\'s own code' if o is None else names.objects[o]): list(what)
             for o, what in sorted(found.readers.items(), key=lambda kv: -1 if kv[0] is None else kv[0])
             if o not in declared_readers}
    bounded = s.witness is not None or (not loose and not found.unresolved)
    # A covered reader (compose_code.covered_read): bounded only on the proof that nothing it reads
    # reaches a panel, on a known copy of the game (compose_native_timing.COVERED_READ_DATA, by room and
    # group), with every finding the builder cannot rule out a checked one ("findings"). A proof that fails leaves
    # the scene unbounded: packed, and refused at admission (COMPOSE_REFUSE_SOURCE), never built on a bare claim.
    covered = {}
    for c in s.covered:
        reader, cover = lookup.one_object(c['reader']), lookup.one_object(c['cover'])
        why = compose_code.covered_read(getattr(names, 'facts', None), lookup, room, found, {('global', GROUP_GLOBAL): group},
                                        reader, cover, lookup.one_object(BATTLER), lambda i: names.objects[i], c['findings'])
        if getattr(names, 'identity', None) not in compose_native_timing.COVERED_READ_DATA.get((room, group), ()):
            why.append('the data is not a copy this covered read was audited on')
        for obj in (reader, cover):
            got = reached.get(obj, {s.default})
            if (got != {s.default} or s.default in stays or class_of.get(obj) == 'hazard' or
                    any(b == obj for b, _x in scoped.values())):
                why.append('%s\'s draws can get a placement other than the scene\'s default alone' % names.objects[obj])
        covered[c['reader']] = why
    if s.covered:
        proven = {name for name, why in covered.items() if not why}
        bounded = all(name in proven for name in loose) and all(name in proven for name in covered)
    unsure, unread, live, reach = {}, set(), None, None
    if getattr(names, 'facts', None) is not None:
        # What the scene's code can make live: the objects the scan reaches, or any object when it cannot follow
        # every create.
        live = set(range(real)) if found.unresolved else found.objects
        # (a safe answer is for an object the scan reaches: one only an unresolved scan's "any object" makes live is
        # a hazard, as the contract says of an unreachable one)
        reach = found.objects
        s.x.check_writers(names.facts, live, lambda i: names.objects[i])
        # (an object's reach here is its own and its site objects')
        merged = {o: set(reached[o]) for o in range(real)}
        for site, (b, _x) in scoped.items():
            merged[b] |= reached[site]
        s.x.check_fading(names.facts, [o for o in live if merged[o] & fades], lambda i: names.objects[i], live)
        # An object whose collision tests the builder cannot read may be a hazard or not.
        unsure = compose_phases.hazard_unknown(names, lookup, every_entries, SOUL)
        # (the hold's: every such object the scene can make live, its drawing class declared or not.
        # The class chooses how it is drawn, not whether it can hurt the SOUL)
        unread = {o for o in unsure if o in live and o not in derived}
        unsure = {o: why for o, why in unsure.items() if o in live and o not in derived and declared_of[o] is None}
    # The hazard answers (COMPOSE_FEATURE_HAZARD_ANSWERS; compose.h, Compose_isHazard): the objects of the pack, site
    # objects too, an instance of which is known not to be able to hurt the SOUL in this scene. Such an object is one
    # the scene's code can make live, and the builder finds it can hurt the SOUL by no reading: not in the bullet
    # rule's class (derived: the ledger, its own collision tests, a bullet parent's family, hazards.add), not
    # declared "hazard", and not one whose tests it cannot read. A declared "actor" that the builder finds can hurt
    # the SOUL is no such object. Every other object is a hazard to the caller, an unreachable one too; without the
    # facts there is no answer at all. A site object the scene scopes answers for itself, any other as its object.
    safe = None
    if live is not None:
        def hurts(o):
            return o in derived or declared_of[o] == 'hazard' or o in unsure or o in unread or (o >= real and base(o) in unread)
        safe = {o for o in range(real) if o in reach and not hurts(o)}
        every_site = {site: b for (b, _y), site in s.sites.items()}
        every_site.update({site: key[0] for key, site in s.draws.items()})
        every_site.update({site: key[0] for key, site in s.ats.items()})
        for site, b in sorted(every_site.items()):
            if (b in reach and not hurts(site)) if site in scoped else b in safe:
                safe.add(site)
        # A draw site is known only at the draw, and an instance is asked from its birth, as
        # its object or its creator's site object. So an object one of whose draw sites can hurt the SOUL is a hazard
        # from birth, under every creator. (Two creators are still told apart when no draw site of the object is.)
        bad = {key[0] for key, site in s.draws.items() if site not in safe}
        safe -= bad
        safe -= {site for (b, _y), site in s.sites.items() if b in bad}
    # A scene that is not split is never composed (compose.c: ORIGINAL by SETTING, SCENE or TOUCH, every frame the
    # identity), and the composer answers a read nobody declared there through the game's panel as PC has it, unless
    # the interval is bounded, which a scene without SCENE_BOUNDED never is. Its reads and its classes are asked of
    # no route it has: it is built with its readers in the info and no BOUNDED (room_floweyx and room_storybattle
    # make sprites from the image: sprite_create_from_surface).
    split = bool(sc.get('split'))
    if not bounded and not uniform and split and not s.covered:
        what =['%s (%s)' % (name, ', '.join(w)) for name, w in loose.items()] + found.unresolved
        raise ValueError('%s: the scene\'s code can read the image outside the declared observers: %s. Declare those '
                         'reads as observers, or a witness ("reads": {"witness": record})' % (where, '; '.join(what)))
    # Asked after the reads: code the scan cannot see into is refused there first, and its class is the next thing
    # the scene has to say once it has a witness.
    if unsure and split:
        raise ValueError('%s: the builder cannot tell whether %d objects can hurt the SOUL: %s. Declare each one\'s `class` '
                         '("hazard", or "actor" or "effect" with a case), on a resolver or in "classes"'
                         % (where, len(unsure), '; '.join('%s (%s)' % (names.objects[o], unsure[o]) for o in sorted(unsure))))

    # Admit only the authored strike row and its reachable ~never clone. A preceding cover could steal the flash;
    # an unconditional FIXED or yield could orphan it entirely. Include effective chains for creator/draw sites.
    strikes = {i for i, r in enumerate(s.rows) if r[0] == FIXED and r[17] == FIXED_NATIVE_STRIKE}
    if strikes:
        authored = strikes.intersection(declared)
        if len(authored) != 1:
            raise ValueError('%s: native strike must have one authored row' % where)
        row, = authored
        rid = s.row_ids[row]
        for obj, rows in sorted(chains.items()):
            if base(obj) in s.row_objects[row] and not (rows and rows[0] in strikes and s.row_ids[rows[0]] == rid + '~never'):
                raise ValueError('%s: %s: native strike row %s must head its object\'s chain, before every other row'
                                 % (where, name_of(obj), rid))
        if len(strikes) != 2 or observers or stage or not split:
            raise ValueError('%s: native strike requires its authored and Bottom-clone rows in Split stage 0 without readers' % where)

    items, chain_at, objects = ([] if margin_place is None else [margin_place]), {}, []
    law_rows = {i for i, r in enumerate(s.rows) if r[19] & EXTEND_LINGER_LAW}
    chained_law = False
    def chain_key(obj):
        return masks[obj], tuple(chains[obj]), margin_rules.get(obj, (0, 0))
    for obj in sorted(chains):
        key = chain_key(obj)
        if (obj < real and key == (0, (), (0, 0))) or (obj >= real and key == chain_key(base(obj))):
            continue   # (a site object that reads as its object does is not listed: the composer gives it that chain)
        if key not in chain_at:
            if law_rows and any(row in law_rows for row in key[1]):
                if sum(bool(s.rows[row][19] & EXTEND_LINGER) for row in key[1]) != 1:
                    raise ValueError('%s: %s has more than one lingering resolver in a stock-law chain' % (where, name_of(obj)))
                chained_law = True
            if margin_place is not None:
                items.extend(key[2])
            chain_at[key] = len(items)
            items.append(len(key[1]) << 8 | key[0])
            items.extend(key[1])
        objects.append((obj, chain_at[key]))
    if strikes:
        uses = [(obj, r) for obj, at in objects for r in items[at + 1:at + 1 + (items[at] >> 8)] if r in strikes]
        if len(uses) != 1 or uses[0][0] not in s.row_objects[row] or uses[0][1] == row:
            raise ValueError('%s: native strike requires one serialized owner of the Bottom clone' % where)
    if law_rows and not chained_law:
        raise ValueError('%s: no object chain uses its stock-law linger' % where)
    if len(items) > 0xFFFE:
        raise ValueError('%s: too many chains' % where)

    # Every arena piece ends before PC row 240, but for a resolver's that declares "extend" (Scene.end_at_240). Last:
    # what a draw can reach, the observers' proofs and the twins were worked out on the pieces as placed, and a
    # piece cut here shows no row it did not show.
    # Under the every-room row's bottom_edge "as_is" the step is not run: draws run to the bottom screen's edge, an
    # effect's but for its own cut (variant(): PC rows [0, 240) at the class rule). What it would have cut is counted.
    s.held_at_240 = {o[1] for o in observers}   # (the observers' templates, which the step leaves as they are)
    if bottom == 'as_is':
        past_240, bottom_kept = s.as_is_at_240(stays)
    else:
        _moved, past_240 = s.end_at_240(stays, s.held_at_240)
    # Over the placement bound only: the placements no draw is answered by whose reach a kept one already gives
    # (Scene.elide_over_cap; after the cut, on the templates as they are packed). Only in a scene that reads nothing:
    # no read observer, no reader the scan finds (declared or not), nothing it cannot
    # follow, no witnessed reads. An observer's proofs were made on the placements as numbered before (state_reach,
    # planes_when_reach, once_reads / observer_once name them), and a native read's identity follows the frame's ordered
    # map registration, which one placement fewer changes (SINGLE to MIXED/MOVED). Any other
    # scene keeps its table and, over the bound, takes the bound's refusal.
    read_free = not observers and not found.readers and not found.unresolved and s.witness is None
    renumber = {} if not read_free else s.elide_over_cap(
        chains, stays, {q for q in (margin_place, s.x.group_placement) if q is not None and q != NONE},
        {s.default} | ({margin_place} if margin_place is not None else set()), game_only=group == ENTRY_BELOW_GROUP)
    if not read_free:
        s.elided = []
    assert not renumber or not (state_reach or s.once_reads)   # (both are made by the observers' proofs alone)
    if renumber:
        if margin_place is not None:
            margin_place = items[0] = renumber[margin_place]
        if s.x.group_placement != NONE:
            s.x.group_placement = renumber[s.x.group_placement]
    # A hazard that lands on no piece never shows above the box (layout revision 14 item 7): every piece that would
    # land it starts at PC row 240 or under, the first row PC does not show (G89 had three: the default plane on both
    # panels, whose bottom part is past the hinge's rows).
    for obj in sorted(found.objects or chains):
        if modes.get(obj) != 'gated':
            continue
        # (a two_endpoint row's own pieces are at the draw's offset, which a frame decides (compose.c resolveTwo): its
        # bottom piece is taken to land, whatever its `before` placement shows)
        if any(s.rows[r][0] == TWO_ENDPOINT for r in chains.get(obj, ())):
            continue
        rows = [r for r in chains.get(obj, ()) if any(q != NONE for q in s.branches(r))]
        ts = [t for r in rows for q in s.branches(r) if q != NONE for t in s.templates[s.placements[q][0]:sum(s.placements[q])]]
        hinge = s.never_lands(ts)
        if hinge is not None:
            raise ValueError('%s: hazard %s never lands: no piece of its placements (rows %s) shows a PC row above 240 on '
                             'the bottom panel at %d hinge rows, so its top copy never shows. Place it on the arena, or give '
                             'its class a "top_copy" with a ruling' % (where, name_of(obj), ', '.join(sorted({s._declared(s.row_ids[r]) for r in rows})), hinge))

    # The row0open census (top_cut_kinds): each object the scene's code reaches that can draw (a sprite of its own, a
    # Draw event, or an event that sets its own sprite or image: obj_explodestar, whose creator gives it its sprite;
    # its parents' included), by row, with the cuts its top-panel pieces can make above their first row.
    facts = getattr(names, 'facts', None)
    image_vars = ('sprite_index', 'image_index', 'image_alpha', 'image_xscale', 'image_yscale', 'image_blend', 'image_angle')

    def can_draw(o):
        if facts is None or any(facts.sprite_of[a] >= 0 or any(e[0] == DRAW_EVENTS for e in facts.events[a])
                                for a in lookup.ancestors(o)):
            return True
        try:
            return any(var in image_vars and scope in ('self', None)
                       for _entry, fn in compose_code._events(facts, lookup, o) for _, scope, var, _i, _v in fn.stores(fn.run()))
        except compose_code.Cannot:
            return True   # (code the reader cannot follow may set them)

    kinds_of, top_cuts = {}, []
    for obj in sorted(chains):
        # (an object a row declares a class for is counted whatever its own code says: obj_explodestar has no sprite
        # and no Draw event, and obj_stormstar's Other 13 gives the instance it creates its sprite)
        if (found.objects and base(obj) not in found.objects) or not (can_draw(base(obj)) or declared_of.get(obj) is not None):
            continue
        rows = [(s.row_ids[r], s.rows[r], [q for q in s.branches(r) if q != NONE]) for r in chains[obj]]
        if not chains[obj] or not s.terminal(chains[obj][-1]):
            rows.append(('default', None, [s.default]))
        for rid, r, qs in rows:
            kinds = {'row0 (two_endpoint)': {'draw'}} if r is not None and r[0] == TWO_ENDPOINT and r[9] == TWO_PC_ROWS else {}
            for q in qs + [stays[q] for q in qs if q in stays]:
                if q not in kinds_of:
                    first, count = s.placements[q]
                    kinds_of[q] = top_cut_kinds(s, s.templates[first:first + count])
                for word, planes in kinds_of[q].items():
                    kinds.setdefault(word, set()).update(planes)
            if kinds:
                top_cuts.append({'object': name_of(obj), 'class': class_of.get(obj), 'row': rid,
                                 'cuts': ['%s @%s' % (w, ','.join(sorted(p))) for w, p in sorted(kinds.items())]})

    # The bounds compose.h gives a frame.
    # (a frame keeps each clip once: templates that differ only in op, geom or channel have one)
    # (and a frame has the pieces of one side of a one-panel place, as frame_pieces counts them)
    # (and a cut open under PC row 0 is written as one at PC row 0 where the piece shows no row under it: fold_low_cuts)
    s.fold_low_cuts()
    cuts = s.frame_clips()
    pieces = sum(s.frame_pieces(s.templates[f:f + n]) for f, n in s.placements)
    if len(s.probes) > MAX_PROBES:
        raise ValueError('%s: more than %d probes (a latched probe takes two more for its sources)' % (where, MAX_PROBES))
    end = s.end
    if (len(s.templates) > MAX_TEMPLATES or len(s.placements) > MAX_PLACEMENTS or cuts > MAX_CLIPS - 2 or
            pieces > MAX_FRAME_PIECES):
        raise ValueError('%s: %d templates, %d placements, %d cut clips, %d pieces: over the composer\'s bounds (%d, %d, %d, %d)'
                         % (where, len(s.templates), len(s.placements), cuts, pieces, MAX_TEMPLATES, MAX_PLACEMENTS,
                            MAX_CLIPS - 2, MAX_FRAME_PIECES))
    # (and a frame's sampling maps, one for each offset of a clip, fit COMPOSE_MAX_MAPS: frame_maps)
    maps = s.frame_maps([o[1] for o in observers])
    if maps > MAX_MAPS:
        raise ValueError('%s: %d sampling maps: over the composer\'s bound (%d)' % (where, maps, MAX_MAPS))
    if group == ENTRY_BELOW_GROUP:
        game_panel_only(where, s.templates)

    flags = ((SCENE_SPLIT if sc.get('split') else 0) | (SCENE_CONFLICT if conflict is not None else 0) |
             (SCENE_UNIFORM if uniform else 0) | (SCENE_TALL if s.tall else 0) | (SCENE_BOUNDED if bounded else 0))
    if whole is not None:
        flags |= SCENE_TOUCH_WHOLE
    if (s.x.used or stage) and s.lift_probe != NONE and s.x.lift_row != NONE:
        raise ValueError('%s: the lift is a probe\'s or a row\'s, not both' % where)
    if margin_place is not None:
        flags |= SCENE_MARGIN
    # A crossfade's row rule is proved of what a draw can get in its frames (Scene.crossfade_reach, on the chains and
    # placements as packed).
    crossfading = [i for i, _ph in s.x.crossfades()]
    if crossfading:
        s.x.fade_reach = s.crossfade_reach(chains, stays, margin_place, crossfading, s.x.nodes)
    ext = s.x.pack()
    blob = pack_probes(s.probes, guard)
    blob += b''.join(ROW.pack(*r) for r in s.live_rows)
    blob += b''.join(TEMPLATE.pack(*t[:-1]) for t in s.templates)
    blob += b''.join(PLACEMENT.pack(f, n, stays.get(q, 0)) for q, (f, n) in enumerate(s.placements))
    blob += b''.join(RESOLVER.pack(*r) for r in s.rows)
    blob += b''.join(OBSERVER.pack(*o) for o in observers)
    blob += struct.pack('<%dH' % len(items), *items) + b'\0' * (len(items) % 2 * 2)
    blob += struct.pack('<%dH' % len(s.sets), *s.sets) + b'\0' * (len(s.sets) % 2 * 2)
    blob += b''.join(OBJECT.pack(*o) for o in objects)
    if any(t.dx for t in s.templates):
        flags |= SCENE_PLANE_DX
        blob += struct.pack('<%dh' % len(s.templates), *(t.dx for t in s.templates))
        blob += bytes(-len(blob) % 4)
    if any(o[2] & OBS_WHEN for o in observers):
        blob += b''.join(OBSERVER_WHEN.pack(*w) for w in whens)   # one row per observer (ComposePackObserverWhen)
    # A scene with a live lift row keeps the scene's own lift as the row's largest value (the validator's bound).
    blob = SCENE.pack(room, group, flags, s.mode, s.band, conflict or 0,
                      s.top_row, s.line, s.seam, s.lift,
                      s.lift_probe, end, s.default, default_mask,
                      len(s.probes), len(observers), len(s.templates), len(s.placements),
                      s.twos, len(s.live_rows), len(s.rows), len(items), len(objects), len(s.sets), s.touch, stage,
                      SCENE.size + len(blob) if ext else 0, 0 if play is None else play.number) + blob + ext
    features = FEATURE2_COMPOSE_WHILE if guard is not None else 0
    if strikes:
        features |= FEATURE3_NATIVE_STRIKE << FEATURE3_SHIFT
    if flags & SCENE_PLANE_DX:
        features |= FEATURE2_PLANE_DX
    if margin_place is not None:
        features |= FEATURE2_MARGIN
    for r in s.rows:
        features |= 1 << r[0]
        if r[12] == NONE and r[0] != TWO_ENDPOINT:
            features |= FEATURE2_EXCURSION
        if r[19] & EXTEND_LINGER_STEP:
            features |= FEATURE2_LINGER_STEP
        if r[19] & EXTEND_LINGER_BELOW:
            features |= FEATURE2_LINGER_BELOW
        if r[19] & EXTEND_LINGER_LAW:
            # (the law's numbers are at toProbe; an excursion pair's fromProbe is NONE and its toProbe the pair's row)
            if r[12] == NONE:
                raise ValueError('%s: a row with "linger_law" is made an excursion pair: the two do not go together' % where)
            features |= FEATURE2_LINGER_LAW
    if observers:
        features |= FEATURE_OBSERVERS
    if any(o[2] & OBS_RUNTIME_CONTRIBUTORS for o in observers):
        features |= FEATURE2_RUNTIME_CONTRIBUTORS
    if any(o[2] & OBS_WHEN for o in observers):
        features |= FEATURE2_OBSERVER_WHEN
    if any(o[2] & OBS_FIRST for o in observers):
        features |= FEATURE2_TWO_MAP_READ
    if any(p[0] == PROBE_INSTANCE for p in s.probes):
        features |= FEATURE_INSTANCE_PROBES
    if s.tall:
        features |= FEATURE_TALL
    if any(p[0] == PROBE_COUNT for p in s.probes):
        features |= FEATURE_COUNT_PROBES
    if any(p[0] == PROBE_LATCHED for p in s.probes):
        features |= FEATURE_LATCHED_PROBES
    if any(r[2] & R_CALL for r in s.rows):
        features |= FEATURE_CALL
    if s.live_rows:
        features |= FEATURE_LIVE_ROWS
    if ext:
        features |= FEATURE_PHASES
    if any(t.channel & 3 and t.channel & 3 != CH_PROBE for t in s.templates):
        features |= FEATURE_ALPHA
    ramps = [p[3].decode('ascii') for p in s.probes if p[0] == compose_phases.PROBE_RAMP]
    named = {t.channel >> CH_RAMP_SHIFT for t in s.templates if t.channel & 3 == CH_PROBE}
    if named != set(range(len(ramps))):
        # A ramp no row's "alpha" names would carry the features3 bit with nothing to fade (the release reader
        # refuses that pack: romfs_formats composer_probe_alpha).
        raise ValueError('%s: ramp probe(s) %s: no row\'s "alpha" names them'
                         % (where, [r for k, r in enumerate(ramps) if k not in named]))
    if ramps:
        features |= FEATURE3_PROBE_ALPHA << FEATURE3_SHIFT
    # A lingering row places no repeating piece (compose.c placesRepeat): its copy is drawn with no placement of the
    # frame's table, so it has no period to repeat by.
    for r in s.rows:
        for place in r[5:9] if r[19] & EXTEND_LINGER else ():
            shown = [place] + ([stays[place]] if stays.get(place, 0) else [])   # its stay placement too
            if place != NONE and any(t.flags2 & T2_REPEAT for q in shown
                                     for t in s.templates[s.placements[q][0]:s.placements[q][0] + s.placements[q][1]]):
                raise ValueError('%s: a row that lingers ("linger": "to_panel_edge") places a piece that repeats ("repeat"): '
                                 'a lingering copy is drawn with no placement of the frame\'s table, so it has no period' % where)
    # Nor does a row that extends the call (compose.c sceneOk): the geometry the backend adds has rows the call's box does
    # not give, and a repeating piece's copies are worked out from the box (the composer refuses them to any draw whose
    # bounds are not ACTUAL, refuseRepeat).
    for r in s.rows:
        for place in r[5:9] if r[19] & EXTEND_GEOMETRY else ():
            shown = [place] + ([stays[place]] if stays.get(place, 0) else [])
            if place != NONE and any(t.flags2 & T2_REPEAT for q in shown
                                     for t in s.templates[s.placements[q][0]:s.placements[q][0] + s.placements[q][1]]):
                raise ValueError('%s: a row that extends the call ("extend") places a piece that repeats ("repeat"): the '
                                 'geometry it adds has rows the call\'s box does not give, and the copies are worked out '
                                 'from the box' % where)
    # The width word on any template the scene stores, a stay's whole piece, a flash's and a fill's included: a
    # translated piece of the top or the bottom panel, not the group target's, not AFTER (the reader's test, compose.c's
    # sceneOk checks the same restrictions).
    for t in s.templates:
        if t.flags2 & T2_REPEAT and repeat_reach(t, s.x.one is not None) + ROWS > REPEAT_INDEX_MOST * repeat_period(t.flags2):
            raise ValueError('%s: a piece that repeats its call at a period of %d rows reaches %d rows from its panel: the '
                             'index k of its copies would pass a signed byte (%d periods, a panel of rows more): %r'
                             % (where, repeat_period(t.flags2), repeat_reach(t, s.x.one is not None), REPEAT_INDEX_MOST, t))
        if t.flags2 & T2_REPEAT:
            once = bool(t.flags2 & T2_REPEAT_ONCE)
            mode = t.flags2 & 0xFF & ~((T2_REPEAT_ONCE | T2_REPEAT_P8) if once else 0)
            if (mode != T2_REPEAT or not REPEAT_LEAST <= repeat_period(t.flags2) <= (REPEAT_ONCE_MOST if once else REPEAT_MOST) or
                    (once and t.panel != 1) or t.op != OP_TRANSLATE or
                    t.panel not in (0, 1) or t.channel or t.dy_probe != NONE or
                    t.flags & (T_CUT | T_AFTER | T_RIDE | T_ROWS_PROBE | T_PROBE_LESS)):
                raise ValueError('%s: a piece that repeats its call is a translated piece of the top or the bottom panel at a fixed '
                                 'offset, no cut, no channel (the "down once" mode, the bottom panel\'s): %r' % (where, t))
            if once:
                features |= FEATURE2_REPEAT_ONCE   # (compose.c sceneOk: the same test)
            continue
        if t.flags2 == T2_OPEN_LIVE:
            if t.op != OP_TRANSLATE or t.panel != 0 or not t.flags & T_ROWS or not t.flags & T_CUT or t.cut1_row == NONE:
                raise ValueError('%s: a piece opened above PC row 0 under a live cut is a translated top piece with rows, cut at a '
                                 'live row: %r' % (where, t))
            features |= FEATURE2_OPEN_LIVE   # (compose.c sceneOk: the same test)
            continue
        if t.flags2 == T2_SEAM_MIRROR:
            if (guard is None or s.band != ROWS or s.top_row != 0 or s.seam != ROWS or
                    t not in (template(p, dy0=ROWS)._replace(flags2=T2_SEAM_MIRROR) for p in (0, 1))):
                raise ValueError('%s: seam_mirror needs a guarded full-height top and an uncut piece of one panel: %r' % (where, t))
            if any(r[19] for r in s.rows):
                raise ValueError('%s: seam_mirror is for a scene without geometry extensions' % where)
            features |= FEATURE2_SEAM_MIRROR
            continue
        if t.flags2 and (t.flags2 != T2_PANEL_WIDE or t.op != OP_TRANSLATE or t.panel not in (0, 1) or t.channel & CH_GROUP or
                         t.flags & T_AFTER):
            raise ValueError('%s: a piece clipped to the panel\'s whole width is a translated piece of the top or the bottom '
                             'panel, not one of the group target\'s, not placed after the others: %r' % (where, t))
    if any(t.flags2 & T2_PANEL_WIDE for t in s.templates):
        features |= FEATURE_PANEL_WIDE   # (a pack without one is, byte for byte, the pack before it)
    if any(t.flags2 & T2_REPEAT for t in s.templates):
        features |= FEATURE_REPEAT       # (the same)
    if observers and any(r[0] == COVER and r[5] != NONE and s.placements[r[5]][1] and
                         s.templates[s.placements[r[5]][0]].op == OP_FILL for r in s.rows):
        features |= FEATURE_COVER_READ   # (the composer's rule for the mask, compose.c: the same test)
    if s.lift_probe != NONE and any(s.templates[o[1]].dy_lift or s.templates[o[1]].y0_lift or s.templates[o[1]].y1_lift for o in observers):
        features |= FEATURE_MOVING_READ  # (the same test as the composer's)
    destinations = []
    if s.x.group_placement != NONE:
        features |= FEATURE_GROUP
        # The group target holds the rows its plane's copies show above PC row 0 (the as_is top opens them,
        # open_top), down to GROUP_ABOVE_MOST: the composer works the same top out at the admission (Compose_groupRows)
        # and drops a scene whose copies it cannot bound (compose.c groupPieceTop, the same rule).
        # The plane's copies, and every other copy on a GROUP channel: it fades into the target too, whichever placement
        # holds it (compose.c sceneOk checks each).
        first, count = s.placements[s.x.group_placement]
        destinations = s.templates[first:first + count]
        for t in destinations + [t for t in s.templates if t.channel & CH_GROUP]:
            top = group_top(t)
            if top is None or top < -GROUP_ABOVE_MOST:
                raise ValueError('%s: a copy of the group plane can show %s while it fades: the group target holds PC rows %d to %d '
                                 '(give the piece rows or a cut that bound it, or "alpha_mode": "per_draw")'
                                 % (where, 'rows its numbers do not bound' if top is None else 'PC row %d' % top,
                                    -GROUP_ABOVE_MOST, ROWS))
    for t in s.templates:
        if t.channel & CH_GROUP and not any(group_destination(t, d) for d in destinations):
            raise ValueError('%s: group copy has no fade destination covering its panel, offset and rows: %r' % (where, t))
    if s.x.holds:
        features |= FEATURE_HOLDS
    if any(p[0] > PROBE_LATCHED for p in s.probes):
        features |= FEATURE_VALUE_PROBES
    if stage or s.x.finale is not None:
        features |= FEATURE_STAGES
    if s.x.line_row != NONE or s.x.lift_row != NONE:
        features |= FEATURE_LIVE_LINE
    if any(p[0] == compose_phases.PROBE_ROWS and p[1] & compose_phases.ROWS_TRACK for p in s.probes):
        features |= FEATURE_TRACK   # (a pack without one is, byte for byte, the pack a builder before the track wrote)
    if whole is not None:
        features |= FEATURE_TOUCH_WHOLE   # (a gate's word that the run's settings must say the stylus: RUNINPUT touchOn)

    def hazard_rows():
        """info "top_copy_rows": {game object's name: [[row id, mode, scope], ...]} over every hazard chain of it, its
        own (scope None) and each creator- or call-scoped one (scope: that chain's name_of), so a mode reached only
        through a scope is the game object's too. Row id None: the default placement."""
        out = {}
        for o in sorted(chains):
            if class_of.get(o) == 'hazard':
                scope = None if o < real else name_of(o)
                out.setdefault(names.objects[base(o)], []).extend([rid, mode, scope] for rid, mode in row_modes.get(o, ()))
        return {name: sorted(rows, key=lambda e: (e[2] is not None, e[2] or '', e[0] is not None, e[0] or '', e[1]))
                for name, rows in sorted(out.items())}

    info = {'room': '*' if room == ANY else names.rooms[room], 'roomIndex': room,
            'group': None if group == ANY else GENERIC.get(group, group), 'cases': list(s.row_ids),
            'probes': [p[3].decode('ascii') for p in s.probes], 'observers': [o['id'] for o in s.observer_specs],
            # the declarations' own names, slot by slot ('probes' has what the pack stores: a GLOBAL's or VAR's is the game's)
            'probe_names': s.probe_names(),
            # how much of each bound the scene's operators take (COMPOSE_MAX_PROBES, _TESTS, _NUMBERS, _RULES, _EDGES)
            'operators': {'probes': len(s.probes), 'tests': len(s.x.tests), 'numbers': len(s.x.numbers), 'rules': len(s.x.rules),
                          'edges': s.x.edges},
            'hazards': len(s.hazards), 'contacts': len(contacts), 'derived': dict(s.derived), 'derived_rows': dict(s.derived_rows),
            'conflict': None if conflict is None else parts[conflict][0]['id'], 'uniform': uniform, 'split': split,
            'bounded': bounded, 'witness': s.witness, 'readers': loose, 'unresolved': list(found.unresolved),
            'covered': covered,
            # Every author's word the scene is admitted on that the builder did not check, for a gate or a replay to
            # report: an attack form's "phase" (the probe, the globals, the turns certain by the word alone), and the
            # witness when it stands against what the builder's own scan found.
            'on_word': list(s.on_word) + ([{'word': 'witness', 'record': s.witness}]
                                          if s.witness is not None and (loose or found.unresolved) else []),
            'scanned': len(found.objects), 'stage': stage, 'opaque_read_items': sorted(opaque),
            # The declared play change the scene names, the number the console will know it by (0: none) and the
            # digest of its entry in the play file (play_number). The number is the scene's in the pack
            # (ComposePackScene.play, from layout revision 14); the id and the digest are here alone.
            'play': None if play is None else play.id, 'play_hash': 0 if play is None else play.number,
            'play_digest': None if play is None else play.digest,
            # What the classes did: every hazard the scene's code can reach, how each object's top copy is treated,
            # and the hazards with no copy that lands (their top copy never shows without another draw's landing).
            'hazard_class': sorted(names.objects[o] for o in found.objects if class_of.get(o) == 'hazard') if found.objects else
                            sorted(name_of(o) for o in chains if class_of.get(o) == 'hazard'),
            'actors': sorted(name_of(o) for o in chains if class_of.get(o) == 'actor' and (o in derived or o in found.objects)),
            'top_copy': {name_of(o): modes[o] for o in sorted(chains) if modes[o] in ('always', 'never') + STREAM_MODES},
            # A hazard's mode on each row it reads: [row id, mode, scope] (row id null: the scene's default placement;
            # scope null: the object's own chain, else the name of a creator- or call-scoped chain of it, merged in
            # under the game object's name, as hazard_class names it). A resolver's
            # top_copy is its row's, so an object can be "always" on one row and "gated" on another
            # (tools/drawcheck/hazards.py reads it; "top_copy" above is the object's alone, kept for older readers).
            'top_copy_rows': hazard_rows(),
            # Who created an instance: each site object of the scene, and the rows that keep a lingering copy with the
            # most copies they declare (None: the declaration does not say, and the pool is not checked against it).
            'created_by': {name_of(o): o for o in sorted(scoped) if len(pair_of[o]) == 2},
            'draw_sites': {name_of(o): o for o in sorted(scoped) if len(pair_of[o]) == 3},
            'created_at': {name_of(o): o for o in sorted(scoped) if len(pair_of[o]) == 4},
            'linger': {'rows': [i for i, _m in s.lingers], 'most': [m for _i, m in s.lingers], 'pool': LINGER_MAX},
            'top_only': sorted(name_of(o) for o in (found.objects or chains) if modes.get(o) == 'gated' and not any(
                t.channel & CH_LANDS for r in chains[o] for q in s.branches(r) if q != NONE
                for t in s.templates[s.placements[q][0]:s.placements[q][0] + s.placements[q][1]])),
            # The rows whose placement for a hazard became the arena's (its top piece was at an offset of its own),
            # and those left as placed (a top piece beside a bottom piece that is not the arena's).
            'hazard_moved': sorted(s.hazard_rows['moved']), 'hazard_as_placed': sorted(s.hazard_rows['as_placed']),
            # The rows whose placement a class on the stream reads as the stream's pieces in place of its own (the
            # picture check's list: each is a place the stream moved a draw from).
            'stream_moved': sorted(s.hazard_rows['stream']),
            # The hazards whose plane across the hinge lands at no hinge, on the arena now (item 7): the scene's code
            # reaches each (or any object, when the scan has no list), drawn or not.
            'hazard_never_lands': sorted(name_of(o) for o in never_moved if not found.objects or base(o) in found.objects),
            # The rows through which a sprite call can take a fill, with how (every frame one colour, or the view
            # inside one texel); and the sprites of a fill resolver's objects that cannot, with why.
            'sprite_fills': list(s.sprite_fills), 'sprite_draws': list(s.sprite_draws),
            'unplaced_class': dict(shown_top), 'attack_values': dict(s.attack_values), 'attack_turns': dict(s.attack_turns), 'holds': list(s.x.hold_ids),
            'stays': len(stays), 'tables': {'templates': len(s.templates), 'placements': len(s.placements), 'chain': max(map(len, chains.values()), default=0)},
            # The rows whose pieces are not ended at PC row 240: they declare "extend" (rows past PC's image are theirs).
            'past_240': past_240,
            'phases': [ph['name'] for ph in getattr(s.x, '_order', [])], 'values': dict(s.x.values),
            'one_panel': None if s.x.one is None else s.x.one['id'],
            # "touch_whole" (layout revision 16): None, {} (every frame with the stylus on) or {"while": the probe's name}
            'touch_whole': whole}
    if group in GENERIC:
        # The rooms the pack lists for the generic entry, and those the data's code makes obj_battler in that it does
        # not list, with what their scan found (the composer refuses them: COMPOSE_REFUSE_SOURCE detail 3)
        info['entry_rooms'] = [names.rooms[r] for r in entry.rooms]
        info['entry_refused'] = {names.rooms[r]: what for r, what in sorted(entry.refused.items())}
    if guard is not None:
        info['compose_while'] = sc['compose']['compose_while']
    if entrants:
        # Each entrant's Top copy is the stream's pop-in (a SELF piece on the top panel): the copy the composer moves.
        rows_of = info['top_copy_rows']
        for e in entrants:
            name = names.objects[e[0]]
            if not any(mode == 'stream_pop_in' for _rid, mode, _scope in rows_of.get(name, ())):
                raise ValueError('%s: entrants %s: %s has no top_copy "stream_pop_in" row: no Top copy to project' % (
                    where, e[8], name))
        info['entrants'] = [list(e) for e in entrants]
    if any(o.get('planes_when') for o in s.observer_specs if isinstance(o, dict)):
        # The draws of no instance the data shows the scene can make (compose_code.no_instance_draws): an observer
        # whose plane follows a probe takes the scene's default out of its proof only when this is empty.
        info['no_object'] = list(unowned)

        def panels(q):
            first, count = s.placements[q]
            return sorted({'fill' if t.op == OP_FILL else {0: 'top', 1: 'bottom'}.get(t.panel, 'game')
                           for t in s.templates[first:first + count] if t.op == OP_FILL or s.shown_rows(t)[0] < s.shown_rows(t)[1]})
        # Each state of the followed probe: every placement a draw the scene can make can get in it (the margin's band
        # too, where a row that can answer leaves it on), with the panels its pieces can show a row on (with the
        # stylus on, none is the top panel's).
        info['planes_when_reach'] = {state: {q: panels(q) for q in sorted(qs)} for state, qs in sorted(state_reach.items())}
    if s.extents:
        # drawn_extents (the pack's extent rows, by object index): the writer merges them over the pack's scenes
        info['drawn_extents'] = {o: s.extents[o] for o in sorted(s.extents)}
    if s.once_reads:
        # The reads admitted by reads_through's "down once" exception: the observer, the placement, the
        # template (the bottom piece) and its period. splitcheck and other readers see why the read was admitted.
        info['observer_once'] = [{'observer': ob, 'placement': q, 'template': k, 'mode': 'repeat_once', 'period': p}
                                 for ob, q, k, p in sorted(s.once_reads)]
    if s.layer_up_rows:
        # The rows whose placement for an actor or a shown effect (an effect too) gained _layer_up's piece: the arena's
        # rows above the lift, on the top panel, in the lifted layer arena
        info['layer_up'] = sorted(s.layer_up_rows)
    if s.elided:
        # A scene over the placement bound (Scene.elide_over_cap): each placement left out (its id before the
        # renumbering), the declared ids of the rows that named it, and the kept placements whose reach gives it
        info['elided'] = [{'placement': p, 'rows': [s.row_ids[i] for i in rows], 'witness': ws} for p, rows, ws in s.elided]
    if bottom == 'as_is':
        # The pieces end_at_240 would have cut (0: a scene it does not change), under the bottom_edge "as_is"
        info['bottom_kept'] = bottom_kept
        # The templates open above PC row 0 (Scene.open_top), the effects drawn uncut at PC rows 0 and 240, and the
        # non-hazards the builder finds can hurt the SOUL (declared actors, each by a case; an effect cannot be one)
        info['top_open'] = top_open
        info['effects_open'] = sorted(name_of(o) for o in effects_open)
        info['top_open_hurts'] = sorted(name_of(o) for o in chains if o in drawn and class_of.get(o) != 'hazard')
    # The row0open census: each drawing object's rows whose top-panel pieces can cut its ink above their first row
    info['top_cuts'] = top_cuts
    # The objects the hold answer takes as hazards whose code reaches no damage: drawn by their own class (G48)
    info['no_damage_reach'] = sorted(name_of(o) for o in chains if o in derived and o not in drawn)
    if conservative:
        reasons = {name_of(o): conservative[base(o)] for o in chains if base(o) in conservative and
                   (not found.objects or base(o) in found.objects)}
        info['damage_reach_conservative'] = reasons
        info['damage_reach_conservative_count'] = len(reasons)
    if directions is not None:
        reachable = found.objects or set(range(real))
        missing_directions = sorted(name_of(o) for o in unlisted if base(o) in reachable)
        info['unlisted_gated_hazards'] = missing_directions
        info['unlisted_gated_hazard_count'] = len(missing_directions)
        info['hazard_direction_rows_used'] = sorted(i for i, objects in direction_uses.items() if objects & reachable)
    if safe is not None:
        # The hazard answers: the objects known to be no hazard here (the writer puts them in the pack's table)
        info['hazard_safe'] = sorted(safe)
    return blob, features, info, s.x.finale


class BalloonOffSpeaker(ValueError):
    """balloon_check's refusal: a speech balloon, or its declared text, placed where its speaker may not be."""


BALLOON_KEYS = {'objects', 'text', 'ruling'}
ROW_ROUTED = {INSTANCE_ROW: 'instance_row', CALL_BOUNDS: 'call_bounds', TWO_ENDPOINT: 'two_endpoint', PIECES: 'pieces'}


def balloon_decl(compose, lookup):
    """The every-room row's "balloons": {"objects": the speech
    balloon objects, "text": the writer objects whose instances a speaker's code makes for a balloon's text, "ruling":
    the reason for the row}. (balloon objects, text objects) as sets of the data's objects with their children, or None without the
    key (no check: a game or a fixture that declares no balloons)."""
    b = compose.get('balloons') if isinstance(compose, dict) else None
    if b is None:
        return None
    if (not isinstance(b, dict) or set(b) != BALLOON_KEYS or not isinstance(b['ruling'], str) or not b['ruling'].strip() or
            not all(isinstance(b[k], list) and b[k] and all(isinstance(n, str) for n in b[k]) for k in ('objects', 'text'))):
        raise ValueError('the every-room row\'s balloons is {"objects": [balloon objects], "text": [writer objects], '
                         '"ruling": the ruling it is on}, not %r' % (b,))
    return tuple(set().union(*(lookup.family(n) for n in b[k])) for k in ('objects', 'text'))


def balloon_check(where, s, chains, rule_of, balloons, base, name_of, scoped_to_creator):
    """A speech balloon and its text are drawn next to the speaker, on the speaker's screen; the band
    line never splits them from it, and they are never routed by where their PC rows fall. The builder cannot see a
    speaker's plane per frame, so it refuses the two forms that can part a balloon from its speaker whatever the
    speaker does, and ties the declared text to the balloon (BalloonOffSpeaker, named "balloon_off_speaker"):

    - routed: a row in a balloon object's order (its declared rows, its entry class, the every-room rows) that picks
      the place by the draw's rows: instance_row, call_bounds, two_endpoint or pieces. A balloon's place is one plane,
      the speaker's, the same for every row of the balloon (`fixed`, or a `cover` whose branches are whole places).
    - cut: a fixed or cover place given as rows of a plane ({"place": p, "rows": [...]}, or a list of such pieces): a
      plane cut at a row (the band line, box_top) parts the balloon's rows from each other.
    - text: an instance of a "text" object scoped to its creator (`created_by`, the speaker whose code made it with
      the balloon) is placed only by such rows, and each fixed place it can get is one a balloon of the scene can
      get, template for template: the text goes where its balloon goes.

    Writers with no creator scope (box text, and the text of balloons whose speakers no row names) keep their rows: the
    every-room UT.all.writer-row reads a writer's line against the band line, which is box text's rule."""
    objects, text = balloons
    whole = lambda p: isinstance(p, str) or (isinstance(p, dict) and 'rows' not in p)

    def refuse(obj, row, why):
        raise BalloonOffSpeaker('%s: balloon_off_speaker: %s by %s: %s (a speech balloon and its text are '
                                'drawn next to the speaker, on its screen, never routed by their PC rows)'
                                % (where, name_of(obj), s.row_ids[row].split('~')[0], why))

    def places(row):
        out = set()
        for q in s.branches(row):
            if q != NONE:
                first, count = s.placements[q]
                out.add(tuple(s.templates[first:first + count]))
        return out

    said, texts = set(), []
    for obj in sorted(chains):
        is_text = base(obj) in text and scoped_to_creator(obj)
        if base(obj) not in objects and not is_text:
            continue
        for row in chains[obj]:
            kind = s.rows[row][0]
            if kind in ROW_ROUTED:
                refuse(obj, row, 'routed by its rows (%s)' % ROW_ROUTED[kind])
            r = rule_of.get(s.row_ids[row].split('~')[0], {})   # (a variant's row: its declared row's id, '~' its form)
            for key in ('place', 'then', 'else'):
                if key in r and not whole(r[key]):
                    refuse(obj, row, 'its %s is rows of a plane (%s), cut where its rows fall' % (key, json.dumps(r[key])))
            if kind == FIXED and is_text:
                texts.append((obj, row))
            elif kind == FIXED:
                said.update(places(row))
        if base(obj) in objects and not is_text and (not chains[obj] or not s.terminal(chains[obj][-1])):
            first, count = s.placements[s.default]
            said.add(tuple(s.templates[first:first + count]))
    for obj, row in texts:
        if not places(row) <= said:
            refuse(obj, row, 'a balloon\'s text goes where its balloon goes, and no balloon of the scene takes this place')


def bottom_edge(scenes):
    """The every-room row's bottom_edge: "end_at_240" (no key) or "as_is" (BOTTOM_EDGE). ValueError for the key on a
    room's scene (the word is the pack's), for any other form than {"rows": a word of BOTTOM_EDGE, "ruling": a text},
    and for two every-room rows that say two things."""
    said = []
    for sc in scenes:
        c = sc.get('compose')
        if not isinstance(c, dict) or 'bottom_edge' not in c:
            continue
        if sc.get('room') != '*' or generic_name(sc.get('group')):
            raise ValueError('room %s group %s: bottom_edge is the every-room row\'s alone (room "*"): it is the pack\'s word'
                             % (sc.get('room'), sc.get('group', 'any')))
        e = c['bottom_edge']
        if not isinstance(e, dict) or set(e) != {'rows', 'ruling'} or e['rows'] not in BOTTOM_EDGE or \
                not isinstance(e['ruling'], str) or not e['ruling'].strip():
            raise ValueError('the every-room row\'s bottom_edge is {"rows": %s, "ruling": the ruling it is on}, not %r'
                             % (' or '.join('"%s"' % w for w in BOTTOM_EDGE), e))
        said.append(json.dumps(e, sort_keys=True))
    if len(set(said)) > 1:
        raise ValueError('the every-room rows say two bottom_edge words: %s' % ', '.join(sorted(set(said))))
    return json.loads(said[0])['rows'] if said else 'end_at_240'


def touch_whole(where, c, s, stage, observers, play):
    """The compose part's "touch_whole" (layout revision 16; compose.h, "The stylus's whole place"): None without it;
    {} for a scene whose every frame is the whole PC frame on the bottom screen while the stylus is on; or {"while":
    name} for one whose frames are, while the scene's probe `name` is sampled and nonzero. Sets the ext's touchWhile
    (NONE for every frame, else the probe's slot; a `while` makes the scene's ext block, marked whileOnly when nothing
    else needs one). The screen is always the bottom one, so there is no panel
    key. A `while` scene is what room_papdate needs and no more: no phase but rest, hold, follow, observer, end probe
    or stage, and no probe sampled after the Draw events or latched (a frame of the other route would leave its state
    behind). A scene with stages or a play change takes no "touch_whole" at all: a stage's scene would be another key
    without the form, and a stylus toggle would turn a locked play change off. Called before
    the Draw-writer check, so a `while` that reads a game value as it stands is one that check asks of."""
    if 'touch_whole' not in c:
        return None
    t = c['touch_whole']
    if not isinstance(t, dict) or set(t) - {'while'}:
        raise ValueError('%s: touch_whole is {} or {"while": <probe>}, not %r (no other key: the stylus\'s whole place is '
                         'always the bottom screen)' % (where, t))
    if stage or s.x.finale is not None:
        raise ValueError('%s: touch_whole: a scene with stages has no stylus\'s whole place (each stage would be a key '
                         'of its own)' % where)
    if play is not None:
        # Refuse until the stylus route supports locked play changes.
        raise ValueError('%s: touch_whole: a scene with a play change has no stylus\'s whole place: a fight\'s play change '
                         'is locked at its entry, and a stylus toggle ends the interval and readmits it on route ORIGINAL, '
                         'which runs PC\'s play, so the toggle would turn the locked change off. The stylus route does not '
                         'support a locked play change' % where)
    if 'while' not in t:
        s.x.touch_while = compose_phases.NONE
        return {}
    slot = while_probe(where, 'touch_whole.while', t['while'], c, s, observers)
    # The block is marked whileOnly when nothing else of the scene needs one.
    s.x.touch_while, s.x.while_used = slot, True
    return {'while': t['while']}


def compose_while(where, sc, s, stage, observers, play):
    c = sc['compose']
    if 'compose_while' not in c:
        return None
    form = c['compose_while']
    if not isinstance(form, dict) or set(form) != {'while'}:
        raise ValueError('%s: compose_while takes {"while": <probe>}' % where)
    if not sc.get('split') or stage or s.x.finale is not None or play is not None or s.mode != 0:
        raise ValueError('%s: compose_while requires a Split scene without stages or a play change' % where)
    slot = while_probe(where, 'compose_while.while', form['while'], c, s, observers)
    if (s.lingers or any(p[P_SAMPLE] & compose_phases.SAMPLE_PRESENTATION or p[0] == compose_phases.PROBE_GLATCH or
                         (p[0] == compose_phases.PROBE_ROWS and p[compose_phases.P_STEPS] & compose_phases.ROWS_LAST)
                         for p in s.probes)):
        raise ValueError('%s: compose_while needs stateless probes and placements' % where)
    return slot


def pack_probes(probes, guard):
    return b''.join(PROBE.pack(*(p[:P_SAMPLE] + (p[P_SAMPLE] | PROBE_COMPOSE_WHILE,) + p[P_SAMPLE + 1:]
                                 if i == guard else p))
                    for i, p in enumerate(probes))


def entrant_rows(where, c, s, lookup):
    """A compose part's "entrants" (compose_pack.h ComposePackEntry): [(object, mode, scope slot,
    exit, steps, ink, reach, exit_dy, id)], by object. Each row's numbers come
    from the object's own code and sprite: its ink under y, its shot test's y2 and its
    exit; its scope a probe of the scene whose non-zero value admits the projection in a frame."""
    if 'entrants' not in c:
        return []
    rows = c['entrants']
    if not isinstance(rows, list) or not rows:
        raise ValueError('%s: entrants: a list of rows' % where)
    out, seen = [], set()
    f32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
    number = lambda v: isinstance(v, (int, float)) and not isinstance(v, bool) and math.isfinite(v)
    for row in rows:
        if not isinstance(row, dict) or set(row) - ENTRANT_KEYS or not {'id', 'objects', 'mode', 'scope', 'steps', 'case',
                                                                       'ruling'} <= set(row):
            raise ValueError('%s: entrants: bad row %r' % (where, row))
        rid, mode = row['id'], row['mode']
        if not isinstance(mode, str) or mode not in ENTRY_MODES:
            raise ValueError('%s: entrants %s: mode %r is none of %s' % (where, rid, mode, sorted(ENTRY_MODES)))
        a3 = mode == 'A3'
        need = {'ink', 'shot_y2', 'reach', 'exit', 'exit_dy'} if a3 else {'top_extent'}
        other = {'ink', 'shot_y2', 'reach', 'exit', 'exit_dy', 'top_extent'} - need
        if not need <= set(row) or other & set(row):
            raise ValueError('%s: entrants %s: mode %s takes %s' % (where, rid, mode, sorted(need)))
        steps = row['steps']
        if not isinstance(steps, int) or isinstance(steps, bool) or not 2 <= steps <= 250:
            raise ValueError('%s: entrants %s: steps %r is no count from 2 to 250' % (where, rid, steps))
        if not isinstance(row['scope'], str) or not s.has(row['scope']):
            raise ValueError('%s: entrants %s: scope %r is no probe of the scene' % (where, rid, row['scope']))
        scope = s.read(row['scope'], 'entrants %s' % rid)
        if a3:
            ink, y2, reach, exit_dy = row['ink'], row['shot_y2'], row['reach'], row['exit_dy']
            if (not all(number(v) for v in (ink, y2, reach, exit_dy)) or y2 < 0 or
                    not isinstance(row['exit'], str) or row['exit'] not in ENTRY_EXITS or
                    not 0 < ink < 1024 or not -4096 < reach < 4096 or not -1024 < exit_dy < 1024):
                raise ValueError('%s: entrants %s: bad ink, shot_y2, reach, exit or exit_dy' % (where, rid))
            if not reach <= SHOT_TOP_MOST - y2:
                raise ValueError('%s: entrants %s: reach %r is above the highest y a shot can test it at (%r)' % (
                    where, rid, reach, SHOT_TOP_MOST - y2))
            numbers = (f32(ink), f32(reach), f32(exit_dy))
            exit_ = ENTRY_EXITS[row['exit']]
        else:
            if not number(row['top_extent']) or not -1024 < row['top_extent'] < 1024:
                raise ValueError('%s: entrants %s: bad top_extent' % (where, rid))
            numbers, exit_ = (0.0, 0.0, f32(row['top_extent'])), 0
        # The opener checks the wire floats, not Python's doubles. Rounding to an excluded endpoint is invalid.
        ink, reach, dy = numbers
        if (a3 and not (0 < ink < 1024 and -4096 < reach < 4096)) or not -1024 < dy < 1024:
            raise ValueError('%s: entrants %s: out of range after float rounding' % (where, rid))
        objects = row['objects']
        if not isinstance(objects, list) or not objects:
            raise ValueError('%s: entrants %s: objects: a list of objects' % (where, rid))
        for name in objects:
            if name not in lookup.objects:
                raise ValueError('%s: entrants %s: %r is no object of the data' % (where, rid, name))
            o = lookup.objects[name]
            if o in seen:
                raise ValueError('%s: entrants %s: %s is in two rows' % (where, rid, name))
            seen.add(o)
            out.append((o, ENTRY_MODES[mode], scope, exit_, steps) + numbers + (rid,))
    if len(out) > ENTRY_ROWS_MOST:
        raise ValueError('%s: entrants: %d objects, past %d' % (where, len(out), ENTRY_ROWS_MOST))
    return sorted(out)


def while_probe(where, field, name, c, s, observers):
    if not isinstance(name, str) or not s.has(name):
        raise ValueError('%s: %s: %r is no probe of the scene' % (where, field, name))
    slot = s.read(name, field)
    if s.probes[slot][0] == compose_phases.PROBE_PRESS:
        raise ValueError('%s: %s: %s is a press: name a probe or a test of the frame' % (where, field, name))
    why = [w for w, bad in (('phases', bool(s.x.phases) or 'phases' in c or 'close_seam' in c),
                            ('holds', bool(s.x.holds)), ('a follow', 'follow' in c or s.x.one is not None or
                                                         s.x.side_probe != compose_phases.NONE),
                            ('a group plane', s.x.group_placement != compose_phases.NONE),
                            ('an edge', s.x.edge_probe != compose_phases.NONE), ('observers', bool(observers)),
                            ('an end probe', s.end != compose_phases.NONE)) if bad]
    late = sorted(s.probe_names()[i] for i, p in enumerate(s.probes)
                  if p[P_SAMPLE] & compose_phases.SAMPLE_END or p[0] == PROBE_LATCHED)
    if late:
        why.append('probes sampled after the Draw events or latched (%s)' % ', '.join(late))
    if why:
        raise ValueError('%s: %s: a scene whose frames change route by a probe cannot have %s' % (
            where, field, ', '.join(why)))
    return slot


def ledger(names, lookup, every_entries):
    """The hazard ledger (z_battlesplit.c bsLedger) as two sets: the attacker side (every object with a Collision
    event against a SOUL object or one of its parents) and the SOUL's contacts (every object a SOUL object has a
    Collision event against: the box's borders are there). Both are class bottom when no entry lists them; only the
    first is what a count probe's "ledger" counts. SOUL objects are the every-room row's "+soul" entries. Empty when
    the names hold no events (a names-only data.win). Not derived here: a collision builtin in a Step or Draw script
    that names a SOUL object; a declaration lists those under hazards.add."""
    collisions = getattr(names, 'collisions', None)
    if not collisions:
        return set(), set()
    count = len(names.objects)
    soul = {o for o, cls in every_entries if cls & SOUL}
    family = set()
    for o in soul:
        family.update(lookup.ancestors(o)[:32])
    hazards, contacts = set(), set()
    for i in range(count):
        for other in collisions[i]:
            if not 0 <= other < count:
                continue
            if other in family:
                hazards.add(i)
            if i in soul:
                contacts.add(other)
    return hazards, contacts


def publishable(keys, attempt):
    """Which scenes a pack has. keys: the scenes with a compose part; attempt(k, members): scene k built for a pack
    whose site tables are those of the scenes `members` (a frozenset): (None, what was built) or (why not, None).
    Returns (the set, {k: its last attempt}): every scene of the set builds with the tables of the set alone, and
    the attempt of a scene of the set is that one.

    A scene's created_by pairs and site calls are the pack's (create_sites, draw_sites: one site object each, and a
    call of an object that a pair names is refused), so what one scene declares can refuse another. Only a scene
    the pack has may do that. First every scene that fails is left out, until none of the rest fails. Then each
    scene left out is tried again beside the set as it stands: what refused it may have gone with another. The ones
    that build there, and leave the set building, are taken back together; one of them that fails beside the others
    stays out, as it would beside any scene of the pack, and where two refuse each other neither is taken (the
    builder does not pick). A scene that builds beside the set and would refuse one of the set stays out, with
    ('clash', the scene of the set, why that one fails) for why. The set does not depend on the order of `keys`."""
    keys = list(keys)
    inside, last = set(keys), {}

    def bad(members):
        members = frozenset(members)
        tried = ((k, attempt(k, members)) for k in keys if k in members)
        return {k: got for k, got in tried if got[0] is not None}

    while True:
        failed = bad(inside)
        if not failed:
            break
        last.update(failed)
        inside -= set(failed)
    while True:
        back = set()
        for k in keys:
            if k in inside:
                continue
            got = attempt(k, frozenset(inside | {k}))
            if got[0] is not None:
                last[k] = got
                continue
            broken = bad(inside | {k})
            if broken:
                other = next(m for m in keys if m in broken)
                last[k] = (('clash', other, broken[other][0]), None)
            else:
                back.add(k)
        while back:
            failed = bad(inside | back)
            if not failed:
                break
            mine = back & set(failed)
            if mine:
                last.update((k, failed[k]) for k in mine)
                back -= mine
            else:
                # Each builds beside the set, and together they refuse one of it: none comes back.
                other = next(m for m in keys if m in failed)
                last.update((k, (('clash', other, failed[other][0]), None)) for k in back)
                back = set()
        if not back:
            break
        inside |= back
    last.update((k, attempt(k, frozenset(inside))) for k in keys if k in inside)
    return frozenset(inside), last


HAZARD_NONE = 0xFFFF   # COMPOSE_HAZARD_NONE: a directory row with no set (every object a hazard there)


def hazard_answers(safes, objects):
    """The pack's hazard answers (COMPOSE_FEATURE_HAZARD_ANSWERS; compose_pack.h has the layout): for each directory
    row, its scene's objects known to be no hazard (build_scene's info "hazard_safe"; None or empty: none). The
    objects any row knows (`objects` bits: the data's objects and the site objects), then a set index a row, then each
    distinct set once, in the order the rows first have it, as bits by rank among the known objects."""
    def bits(members, count):
        words = [0] * ((count + 31) // 32)
        for m in members:
            words[m // 32] |= 1 << (m % 32)
        return struct.pack('<%dI' % len(words), *words)

    known = sorted(set().union(*[set(s) for s in safes if s]))
    if known and not (0 <= known[0] and known[-1] < objects):
        raise ValueError('hazard answers: an object past the pack\'s %d objects and site objects' % objects)
    rank = {o: r for r, o in enumerate(known)}
    sets, set_of = {}, []
    for safe in safes:
        if not safe:
            set_of.append(HAZARD_NONE)
            continue
        key = tuple(sorted(rank[o] for o in safe))
        set_of.append(sets.setdefault(key, len(sets)))
    if not 0 < len(sets) < HAZARD_NONE:
        raise ValueError('hazard answers: %d sets (1 to %d)' % (len(sets), HAZARD_NONE - 1))
    index = struct.pack('<%dH' % len(set_of), *set_of) + (b'\0\0' if len(set_of) % 2 else b'')
    return (struct.pack('<I', len(sets)) + bits(known, objects) + index +
            b''.join(bits(key, len(known)) for key in sets))


def direction_motion(rule, facts=None, ancestry=()):
    """Validate a direction row's explicit motion source and the cadence that supplies it."""
    criterion = rule['criterion']
    label = 'hazard_direction_motion: %s (%s)' % (rule['object'], criterion)
    sources = MOTION_SOURCES.get(criterion)
    if 'motion' not in rule:
        raise ValueError(label + ' requires an explicit motion field')
    motion = rule['motion']
    if sources is None:
        if criterion not in AUTHORED_DIRECTION and criterion != 'incoming':
            raise ValueError(label + ' has an unknown criterion')
        if motion is not None:
            raise ValueError(label + ' requires null motion')
        return
    if (not isinstance(motion, dict) or set(motion) != {'kind', 'sample'} or
            motion['kind'] not in sources or motion['sample'] not in ('step', 'draw')):
        raise ValueError(label + ' has an incompatible kind or sample cadence')
    if motion['kind'] in ('line', 'skull'):
        expected = 'draw'
    elif facts is None or not ancestry:
        return
    else:
        custom = any((event, subtype) == compose_code.DRAW_EVENT for obj in ancestry
                     for event, subtype, _ in facts.events[obj])
        expected = 'draw' if custom else 'step'
    if motion['sample'] != expected:
        raise ValueError(label + ' requires %s sampling' % expected)


def release_rows(spec):
    """Drop resolver declarations marked lab-only. Their release rows keep their full object lists."""
    scenes = []
    for scene in spec['scenes']:
        compose = scene.get('compose') if isinstance(scene, dict) else None
        rows = compose.get('resolvers') if isinstance(compose, dict) else None
        if isinstance(rows, list):
            scene = dict(scene, compose=dict(compose, resolvers=[
                row for row in rows if not isinstance(row, dict) or 'lab' not in row]))
        scenes.append(scene)
    return dict(spec, scenes=scenes)


def build(spec, names, kept, dropped=None, info=None, refused=None, missing=None, *, complete_directions=False,
          release=False):
    """The pack's bytes. `kept`: build_scenes.resolve()'s scenes (the ones the legacy table holds). A scene whose
    compose part names something the data doesn't have stays a legacy scene (its line appended to dropped); a list
    passed as `info` gets one dict per composed scene (its case ids, for a trace). A scene whose compose part this
    builder cannot build (a key or a form it does not know, a value of the wrong type, a bound passed) raises
    ValueError, or, when a list is passed as `refused`, stays a legacy scene too, with (where, why) appended: the
    other scenes are still packed, each as if the refused one had no compose part. `missing`: a list that gets
    (where, the name) for each scene left legacy over a name of its compose part alone (they go to `dropped` as lines
    either way).

    A scene left legacy leaves nothing in the pack. The created_by pairs and the site calls (create_sites,
    draw_sites) are those of the every-room row and of the scenes the pack has: a scene that is left out has no site
    object, no row and no feature bit in it, and no other scene is refused over a pair or a call of it
    (publishable). The pack is, byte for byte, the one built with that scene's compose part taken out.
    A direction row must be used in a built stage of its declared scene. The complete catalog also
    requires every group named by a direction row to be present."""
    if release:
        spec = release_rows(spec)
    count = len(names.objects)
    if count > MAX_OBJECTS:
        raise ValueError('%d objects, over the composer\'s %d' % (count, MAX_OBJECTS))
    lookup = Lookup(names)
    by_key = {}
    for sc in spec['scenes']:
        if 'compose' in sc and sc['room'] == '*' and not generic_name(sc.get('group', ANY)) and \
                set(sc['compose']) - {'resolvers', 'hazards', 'bottom_edge', 'balloons'}:
            raise ValueError('the every-room row\'s compose part takes resolvers, hazards, bottom_edge and balloons only')
        # The table resolves an omitted or null group to ANY; keep the same key here.
        by_key[(sc['room'], ANY if sc.get('group') is None else sc['group'])] = sc
    bottom = bottom_edge(spec['scenes'])
    every_sc = by_key.get(('*', ANY), {})
    every_resolvers = every_sc.get('compose', {}).get('resolvers', [])
    balloons = balloon_decl(every_sc.get('compose', {}), lookup)
    every_entries = next((s[6] for s in kept if s[0] == ANY and s[1] == ANY), [])
    hazards, contacts = ledger(names, lookup, every_entries)
    hazards = hazards | added_hazards('the every-room row', every_sc.get('compose', {}), lookup, hazards, contacts)
    hazard_class = compose_phases.hazard_class(names, lookup, every_entries, hazards, SOUL)
    conservative = {}
    damage_reach = compose_phases.damage_reach(names, lookup, every_entries, hazard_class, SOUL, conservative)
    game = spec.get('game')
    directions = {}
    if game == 'undertale' and bottom == 'as_is':
        path = os.path.join(os.path.dirname(__file__), 'compose', 'hazard-directions.json')
        with open(path, encoding='utf-8') as src:
            table = json.load(src, object_pairs_hook=_one_key_each, parse_constant=_no_constant)
        objects = {name: i for i, name in enumerate(names.objects)}
        facts = getattr(names, 'facts', None) if not getattr(names, 'fixture', False) else None
        selectors = set()
        for row in table['rows'] + table['fixed_geometry']:
            if 'incoming_top' in row and (row['incoming_top'] != 'never' or row['criterion'] != 'continue' or
                    not isinstance(row.get('resolver'), str) or not row['resolver'].strip()):
                raise ValueError('hazard_direction_selector: bad incoming_top for group %d %s'
                                 % (row['group'], row['object']))
            if 'stream_play' in row and (row['criterion'] != 'continue' or
                    not isinstance(row['stream_play'], str) or not row['stream_play'].strip()):
                raise ValueError('hazard_direction_selector: bad stream_play for group %d %s' %
                                 (row['group'], row['object']))
            if row.get('phase_scope') not in (None, 'EX', 'pre-EX'):
                raise ValueError('hazard_direction_selector: unknown phase for group %d %s' % (row['group'], row['object']))
            selector = tuple(row.get(key) for key in ('group', 'object', 'phase_scope', 'resolver', 'created_by'))
            if selector in selectors:
                raise ValueError('hazard_direction_selector: duplicate %r' % (selector,))
            selectors.add(selector)
            obj = objects.get(row['object'])
            if obj is not None and row['criterion'] in MOTION_SOURCES and facts is None and not getattr(names, 'fixture', False):
                raise ValueError('hazard_direction_motion: no Draw event data for group %d %s' % (row['group'], row['object']))
            direction_motion(row, facts, tuple(lookup.ancestors(obj)) if obj is not None else ())
            directions.setdefault(row['group'], []).append(row)
    every = [sc for sc in spec['scenes'] if sc['room'] == '*' and not generic_name(sc.get('group', ANY))]
    # The generic entry's rooms (entry_rooms), worked out only for a spec that declares one of its rows; a reason it
    # has none is those rows' refusal alone.
    entry, entry_why = None, None
    generic = {g: by_key.get(('*', name)) for g, name in GENERIC.items()}
    if any(sc is not None and 'compose' in sc for sc in generic.values()):
        try:
            entry = entry_rooms(names, lookup)
        except ValueError as e:
            entry_why = e
        else:
            owned = {room for (room, group), sc in by_key.items() if room != '*' and group == ANY and sc.get('split')}
            entry.owned = [r for r in entry.rooms if names.rooms[r] in owned]
    groups = []   # (room, group, its entries, its scene, where) of each kept row but the every-room one
    for room, group, _band, _lift, _mode, _flags, entries in kept:
        if room != ANY:
            sc = by_key[(names.rooms[room], group)]
            groups.append((room, group, entries, sc, 'room %s group %s' % (sc['room'], sc.get('group', 'any'))))
        elif group in GENERIC:
            groups.append((room, group, entries, generic[group], 'the generic entry (room *, group %s)' % GENERIC[group]))
    tables, memo = {}, {}

    def tables_of(members):
        """(sites, creates, draws, ats) of a pack with the every-room row and the scenes `members`. Tables past what
        the composer holds are no pack at all, whichever scenes they are tried for. The site objects: the created_by
        pairs', the created_at calls', then the draw sites' (the last: compose.c's draw-site refusal reads them so)."""
        if members not in tables:
            part = dict(spec, scenes=every + [groups[i][3] for i in sorted(members)])
            sites, creates = create_sites(part, lookup, count)
            ats = create_ats(part, lookup, names, count + len(sites))
            draws = draw_sites(part, lookup, names, count + len(sites) + len(ats), sites)
            if count + len(sites) + len(ats) + len(draws) > MAX_OBJECTS or len(creates) > 0xFFFF:
                raise ValueError('%d objects, %d created_by pairs, %d created_at calls and %d draw sites, over the '
                                 'composer\'s %d' % (count, len(sites), len(ats), len(draws), MAX_OBJECTS))
            tables[members] = sites, creates, draws, ats
        return tables[members]

    def stages(i, sites, draws, ats):
        """(None, (the first stage's blob, the feature bits, its info, [(blob, info)] of the stages after it)) of
        scene i, or ((why not, the text, the exception), None)."""
        room, group, entries, sc, where = groups[i]
        direction_rows = None
        if game == 'undertale' and bottom == 'as_is':
            direction_rows = directions.get(group, ()) if sc['room'] == 'room_battle' else ()
        # Every stage is built before any of them is the pack's: a stage that cannot be built (a name the data
        # lacks, a form refused) leaves the room and group no blob, no feature bit and no record, never the
        # stages before it alone.
        if group in GENERIC and entry_why is not None:
            text = '%s: %s' % (where, entry_why)
            return ('refused', text, entry_why), None
        # The game below (ENTRY_BELOW): the scene's own picture alone, the whole frame on the game's panel and its own
        # resolvers. None of the every-room row's classes and resolvers, nor the ledger's: they place pieces across the
        # hinge for the battle's split, on a panel that is the port's here (game_panel_only).
        own = group == ENTRY_BELOW_GROUP
        try:
            first, bits, scene_info, finale = build_scene(where, sc, room, group, entries, [] if own else every_entries,
                                                          [] if own else every_resolvers, names, lookup,
                                                          () if own else hazards, () if own else contacts, hazard_class,
                                                          sites=sites, game=game, draws=draws, ats=ats,
                                                          bottom=bottom, damage_reach=damage_reach, conservative=conservative,
                                                          directions=direction_rows, balloons=balloons,
                                                          entry=entry if group in GENERIC else None)
            more = []
            if finale is not None:
                # A stage: the room and group's scene after the first one's end, a blob of its own.
                blob2, bits2, info2, _none = build_scene(where + ' stage 1', dict(sc, compose=finale), room, group, entries,
                                                         every_entries, every_resolvers, names, lookup, hazards, contacts,
                                                         hazard_class, 1, sites=sites, game=game, draws=draws, ats=ats,
                                                         bottom=bottom, damage_reach=damage_reach, conservative=conservative,
                                                         directions=direction_rows, balloons=balloons)
                bits |= bits2
                more = [(blob2, info2)]
                # One run serves every stage. Compare both ways: a later stage cannot introduce the table either.
                def entry_keys(stage):
                    return [(e[:8], stage['probe_names'][e[2]]) for e in stage.get('entrants', ())]
                if entry_keys(scene_info) != entry_keys(info2):
                    raise ValueError(f'{where}: entrants: every stage must have the same rows')
                for o, e in sorted(info2.get('drawn_extents', {}).items()):
                    if scene_info.get('drawn_extents', {}).get(o, e) != e:
                        raise ValueError('%s: drawn_extents: %s is given two extents in the pack (%r and %r, stage 1)' % (
                            where, names.objects[o], scene_info['drawn_extents'][o], e))
        except Unresolved as e:
            return ('missing', str(e), e), None
        except (ValueError, TypeError, KeyError, IndexError, AttributeError, struct.error, OverflowError) as e:
            # A form this builder does not know can fail anywhere a value is used: every such failure is this
            # scene's alone.
            why = str(e) if isinstance(e, ValueError) else '%s: a value of a kind this builder does not read (%s: %s)' % (
                where, type(e).__name__, e)
            return ('refused', why, e), None
        return None, (first, bits, scene_info, more)

    def built_alone(i, members):
        # (a scene is built once for each pair of tables it is tried with: most often once)
        sites, _creates, draws, ats = tables_of(members)
        mark = i, tuple(sorted(sites.items())), tuple(sorted(draws.items())), tuple(sorted(ats.items()))
        if mark not in memo:
            memo[mark] = stages(i, sites, draws, ats)
        return memo[mark]

    def extents_of(built):
        out = {}
        for i2 in [built[2]] + [i2 for _b, i2 in built[3]]:
            out.update(i2.get('drawn_extents', {}))
        return out

    def attempt(i, members):
        """Scene i built beside `members`, as built_alone, and refused when an object it gives a drawn extent is given
        another by a scene of `members` that builds (the pack has one extent row an object). That is the two scenes'
        own refusal, found as the set is chosen (publishable: where two refuse each other neither is taken), so no
        other scene loses its place over it."""
        got = built_alone(i, members)
        if got[0] is not None:
            return got
        # A room where one scene of the pack has "touch_whole" and another not (layout revision 16): the release's
        # rule is the room's, but the composer finds a scene by room and group, so the stylus would steer in one and
        # not the other. Both are refused (publishable: neither is taken). Every key of the room counts: a legacy
        # row with no compose part, or one whose part is not built, is a directory key with no blob, which the
        # composer answers NOT_DECLARED with the stylus on. The pack's opener refuses the
        # same.
        # A scene with the form needs every other key of its room in the pack, with the form; a scene without it is
        # refused beside any key of the room whose scene builds with the form, in the pack or not, so that a pair
        # that differ is refused whole (neither comes back alone). (A pair of scenes with the form that are both out
        # for another reason stays out: each needs the other in, and publishable takes scenes back one at a time.)
        mine_whole = got[1][2].get('touch_whole') is not None
        for j in range(len(groups)):
            if j == i or groups[j][0] != groups[i][0]:
                continue
            other = built_alone(j, members) if 'compose' in groups[j][3] else None
            if other is not None and other[0] is not None:
                other = None
            if other is None or (mine_whole and j not in members):
                if mine_whole:
                    text = '%s: touch_whole: %s has it and %s, another key in one room, has no scene in the pack (the ' \
                           'stylus\'s rule is the room\'s)' % (groups[i][4], groups[i][4], groups[j][4])
                    return ('refused', text, ValueError(text)), None
                continue
            if mine_whole != (other[1][2].get('touch_whole') is not None):
                text = '%s: touch_whole: %s has it and %s not, in one room (the stylus\'s rule is the room\'s)' % (
                    groups[i][4], *((groups[i][4], groups[j][4]) if got[1][2].get('touch_whole') is not None
                                    else (groups[j][4], groups[i][4])))
                return ('refused', text, ValueError(text)), None
        mine = extents_of(got[1])
        for j in sorted(members):
            if j == i or not mine:
                continue
            other = built_alone(j, members)
            if other[0] is not None:
                continue
            for o, e in sorted(extents_of(other[1]).items()):
                if o in mine and mine[o] != e:
                    text = '%s: drawn_extents: %s is given two extents in the pack (%r here, %r in %s)' % (
                        groups[i][4], names.objects[o], mine[o], e, groups[j][4])
                    return ('refused', text, ValueError(text)), None
        return got

    inside, last = publishable([i for i, g in enumerate(groups) if 'compose' in g[3]], attempt)
    sites, creates, draws, ats = tables_of(inside)
    rows, features, extents, safes = [], FEATURE_BOTTOM_AS_IS | FEATURE_TOP_AS_IS if bottom == 'as_is' else 0, {}, {}
    used_directions = set()
    opaque_items = set()
    entrants = []  # one set per (room, group), shared by its stages
    for i, (room, group, _entries, _sc, where) in enumerate(groups):
        blob, later = b'', []
        why, built = last.get(i, (None, None))
        if why is None and built is not None:
            blob, later = built[0], [b for b, _i in built[3]]
            features |= built[1]
            entrants.extend((room, group, *e[:8]) for e in built[2].get('entrants', ()))
            for n, i2 in enumerate([built[2]] + [i2 for _b, i2 in built[3]]):
                opaque_items.update(i2['opaque_read_items'])
                if 'hazard_safe' in i2:
                    safes[(room, group, n)] = i2['hazard_safe']
                if groups[i][3]['room'] == 'room_battle':
                    used_directions.update((group, j) for j in i2.get('hazard_direction_rows_used', ()))
            for o, e in extents_of(built).items():
                # (attempt refused every scene of a pair that differ: what is left agrees. The row is put in the
                # table here, never inside a check that python -O takes out.)
                if extents.setdefault(o, e) != e:
                    raise ValueError('%s: drawn_extents: %s is given two extents in the pack (%r and %r)' % (
                        where, names.objects[o], extents[o], e))
            if info is not None:
                info.extend([built[2]] + [i2 for _b, i2 in built[3]])
        elif why is not None and why[0] == 'missing':
            if dropped is not None:
                dropped.append('%s (%s, its compose part)' % (why[1], where))
            if missing is not None:
                missing.append((where, why[1]))
        elif why is not None:
            # (a clash: the scene builds, and with its pairs and calls in the pack another of the pack's would not)
            text, cause = (why[1], why[2]) if why[0] == 'refused' else (
                '%s: with its created_by pairs and site calls in the pack, %s is not built (%s)' % (where, groups[why[1]][4], why[2][1]), None)
            if refused is None:
                raise ValueError(text) from cause
            refused.append((where, text))
        rows.append((room, group, 0, blob))
        rows.extend((room, group, 1 + n, b) for n, b in enumerate(later))
    if not getattr(names, 'fixture', False):
        required_groups = directions if complete_directions else {
            group for (room, group), sc in by_key.items() if room == 'room_battle' and 'compose' in sc
        }
        unused = [(group, rule) for group, rules in directions.items() for j, rule in enumerate(rules)
                  if group in required_groups and (group, j) not in used_directions]
        if unused:
            # A refused scene uses none of its directions, so its own reason (in `refused`, which the caller prints
            # only after a pack is made) is the cause: name it here, or the raise hides it.
            raise ValueError('hazard_direction_unused: ' + ', '.join(
                'group %d %s (%s)' % (group, rule['object'], rule['criterion']) for group, rule in unused) +
                ''.join('; not built: %s' % text for _where, text in refused or ()))
    rows.sort(key=lambda r: r[:3])
    rows = [r + (safes.get(r[:3]),) for r in rows]
    create = b''.join(CREATE.pack(b, c, site, 0) for b, c, site in creates)
    if draws:
        # (the rows ascend by (object, code, offset), and so do the named calls' site objects: draw_sites)
        closed = draw_rows(lookup, names, draws)
        create += struct.pack('<I', len(closed)) + b''.join(DRAW.pack(code, at, b, site) for b, code, at, site in closed)
        features |= FEATURE_DRAW_SITES | FEATURE_SITE_SET
    if extents:
        # The extent rows (after the draw rows), ascending by object: a pack without one is byte for byte as before.
        create += struct.pack('<I', len(extents)) + b''.join(EXTENT.pack(o, *extents[o]) for o in sorted(extents))
        features |= FEATURE_DRAWN_EXTENTS
    if any(safes.values()):
        # The hazard answers (after the extent rows; hazard_answers). A pack where no scene has an object known to be
        # no hazard has none (every answer is yes without them): byte for byte as before.
        create += hazard_answers([r[4] if r[3] else None for r in rows], len(names.objects) + len(sites) + len(ats) + len(draws))
        features |= FEATURE_HAZARD_ANSWERS
    if opaque_items:
        if len(opaque_items) > OPAQUE_READ_ITEM_MAX or max(opaque_items) > 0xffff:
            raise ValueError('opaque_read_sprites exceeds the packed texture item bounds')
        with open(names.path, 'rb') as source:
            data_digest = hashlib.file_digest(source, 'sha256').digest()
        create += struct.pack('<I32s', len(opaque_items), data_digest)
        create += struct.pack(f'<{len(opaque_items)}I', *sorted(opaque_items))
        features |= FEATURE2_OPAQUE_READ_TEXELS
    if any(room == ANY and group in GENERIC and blob for room, group, _stage, blob, _safe in rows):
        # The generic entry's rooms (after the opaque items, or where they would be): a bit a room
        create += struct.pack('<%dI' % ((len(names.rooms) + 31) // 32), *entry.words(len(names.rooms)))
        features |= FEATURE2_ENTRY_ROOMS
    if any(room == ANY and group == ENTRY_BELOW_GROUP and blob for room, group, _stage, blob, _safe in rows):
        features |= FEATURE2_ENTRY_BELOW
    if ats:
        # The create-at rows (after the generic entry's rooms, or where they would be), ascending by (object, code,
        # offset) as their site objects do (create_ats); every such call is a caption's (Scene._created_at).
        create += struct.pack('<I', len(ats)) + b''.join(CREATE_AT.pack(code, at, b, ats[(b, code, at)], CREATE_AT_CAPTION, 0)
                                                         for b, code, at in sorted(ats))
    if entrants:
        if len(entrants) > ENTRY_ROWS_MOST:
            raise ValueError('entrants: %d rows in the pack, past %d' % (len(entrants), ENTRY_ROWS_MOST))
        entrants.sort()
        create += struct.pack('<I', len(entrants)) + b''.join(
            ENTRY.pack(room, group, o, mode, scope, exit_, steps, 0, ink, reach, exit_dy)
            for room, group, o, mode, scope, exit_, steps, ink, reach, exit_dy in entrants)
        features |= FEATURE3_ENTRY_PROJECT << FEATURE3_SHIFT
    at = HEADER.size + DIR.size * len(rows) + len(create)
    directory, body = b'', b''
    for room, group, _stage, blob, _safe in rows:
        directory += DIR.pack(room, group, at + len(body) if blob else 0, len(blob))
        body += blob
    body = directory + create + body
    data = bytearray(HEADER.pack(
        MAGIC, SCHEMA | LAYOUT_REV << 16, features & 0xFFFFFFFF, HEADER.size + len(body), names.size & 0xFFFFFFFF, names.game_id,
        names.timestamp, len(names.rooms), len(names.objects), len(getattr(names, 'sprites', None) or []),
        PROBE_VERSION, len(rows), 0, (PACK_FIXTURE if getattr(names, 'fixture', False) else 0) | (PACK_CREATE_AT if ats else 0)
        | ((features >> FEATURE2) & FEATURES2_KNOWN) << FEATURES2_SHIFT,
        len(creates),
        len(sites) + len(ats) + len(draws), features >> FEATURE3_SHIFT) + body)
    mend(data)
    return bytes(data)
