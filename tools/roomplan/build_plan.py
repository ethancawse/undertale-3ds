"""Build the room plan for the RomFS (romfs:/roomplan/<game>.dtp; format: platform/3ds/source/roomplan_format.h).

    py -3 -I tools/roomplan/build_plan.py --game undertale --out <file.dtp> [--data <game folder>] [--records <dir>]
    py -3 -I tools/roomplan/build_plan.py --game deltarune --out <dir> [--data <game folder>] [--records <dir>]

DELTARUNE has a data.win per chapter: --out is a folder, and each chapter with a record gets <chapter folder>.dtp there
(romfs:/roomplan/chapter1_windows.dtp ...); chapters without one get none.

Finds the game's data.win (--data, $CTRPORT_UNDERTALE_DATA, or the Steam library, as tools/aot/prepare.py does),
picks the committed record (tools/roomplan/records/*.json) made on that exact file (SHA-256), resolves its texture
page items to page tiles in the 3DS tile grid, and writes, per scene in first-use order: the tiles (rooms.dtm's
encoding, late when first drawn after the scene's first drawn frame) with their first-use frame, and the code entries
first run from the room's first frame on (read back at the room change on the Old models, phase 2).
Each scene stops at ROOM_TILES_MAX tiles and at the Old 3DS texture budget (counted at 4 bytes a texel, an upper
bound); UNDERTALE's whole-set scenes at twice that (the budget at the 2 bytes a texel most tiles take: the runtime
counts the real formats and loads the start that fits, platform/3ds/source/z_utstall.c rule A, and keeps a RAM copy
of the pages the rest comes from, rule B). A battle room's room-level scene keeps the common tiles of its recorded
fallback groups (all groups unless the record fixes battle_frame_groups to an earlier cohort, preserving the
first-battle preload as coverage grows);
its groups are scenes of their own (their code entries; the runtime picks the group at the room change). Each group's
code also lists its objects' other events and the code SHARED_GROUPS groups ran (battle_code). UNDERTALE's scenes then
list the code their objects can create in play (codeclose.py), and close any normal player walk tile over all four
directions (closure.py); every room but PLACED_ART_SKIP_ROOMS also takes the placed art rule (placed_art), and every battle group the spare puffs (spare_art), every battle group the bubbles' font (bubble_font), every battle group the sprites its own objects switch to (switch_art), and every battle group the art its own objects and what they create can draw (bullet_art). The first of the rooms every UNDERTALE boot walks through (BOOT_ROOMS) also lists the tiles of the ones after it
and of the Settings room (BOOT_AHEAD_SETTINGS), each as its own scene lists them, on the Old models only
(BOOT_AHEAD_MODELS, --model). UNDERTALE's menu room also gets a scene per menu level (menu_levels):
no loader takes them; the story's room load reads the save's level and loads that one's tiles (z_utstall.c's bootahead
block). On the Old models a boot with no save also gets the new-game scenes (new_game, NEWGAME_ROOMS), which the
story's room load takes then (z_newgame.c). Reviewed TRANSITION_AHEAD edges append a destination room's tiles and code groups to its source's room scene,
including the destination change code, so its trigger finds those assets already loaded without running any event
early. Rooms without a record get a scene when either closure adds anything. A room-level
record scene's `keep_open_tiles` (UNDERTALE) becomes one more scene of the room, sub
KEEP_SUB, those tiles at LATER and no code: no loader takes it (each picks the room's scene or its battle group's, and
global.battlegroup is never KEEP_SUB), but the Old models' texture-file close after a room load (ctr_textures.c,
CtrTextures_roomLoadedOld) scans every scene of the room, so a cache file whose page has one of those tiles missing
stays open through the room (a room whose preload feeds the next room's restarts). The same inputs always give the
same bytes.

Exit status: 0 written, 3 no game data or no record for it (the build goes on without a plan), 2 an error.
"""
import argparse
import json
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'aot'))
import closure as closure_mod  # noqa: E402
import codeclose  # noqa: E402
import dwinfo  # noqa: E402
from observed_art import DATA_SHA256, OBSERVED_OWN_ART  # noqa: E402

MAGIC = 0x50525444
VERSION = 3                # 2 is the source plan's (source_plan.py), under the same magic
BUILDER = b'roomplan 3'
NO_SUB = 0xFFFF
KEEP_SUB = 0xFFFE           # keep_open_tiles' scene: no loader takes it (module docstring)
TILES_MAX = 512            # ROOM_TILES_MAX (ctr_textures.c)
LATE = 0x80000000
RECORD_FRAMES = 45         # ROOM_RECORD_FRAMES: rooms.dtm keeps the first 45 frames; the runtime seeds those
CAP_BYTES = 20 * 1024 * 1024  # the Old 3DS texture budget is about 20.3 MiB; tiles counted at 4 bytes a texel
# UNDERTALE's whole sets (z_utstall.c rules A and B): 4 bytes a texel is twice what most tiles take (RGBA5551), and
# the 20 MiB cap cut the largest scene's attacks (fought from frame 850 on) and two of its first tiles, which at
# their formats fit with room to spare.
WHOLE_CAP_BYTES = 2 * CAP_BYTES
MAX_SIZE = 1024 * 1024     # ROOMPLAN_MAX_SIZE
LATER = 255                # the bucket of a tile first used after frame 254, or never seen (the whole set)
# A battle room's code that at least this many of its recorded battle groups ran is the battle machinery any fight can
# reach (a kill's dust, sparing, fleeing): every group's scene lists it. The record's UNDERTALE fights: 112 groups,
# only 16 of them ended in a kill, so the other 96 read the kill's code in play, in the frame the monster dies (o3ds:
# two reads, 43 ms). At 10 groups: about 52 more entries a group, 18 KB of bytecode.
SHARED_GROUPS = 10
# The placed art rule (placed_art) is one general rule for every room. PLACED_ART_ROOMS can limit it to some rooms:
# None means every room, so that no page has to reopen in play. A frozenset names the only rooms that take the rule
# (the tests use it).
#
PLACED_ART_ROOMS = None
# Rooms whose set would go over the Old 3DS's admission head (the texture budget less ROOMLOAD_SPRITE_HEADROOM_BYTES) with
# the rule's tiles: they keep what they have. Priced at the real formats of both stores' tiles:
# only room 294, the Omega Flowey fight (Steam 140 entries, 25,984 KiB; with the rule's 8 tiles 27,008 KiB,
# over the pool itself). Every other changed room stays at least 8,676 KiB under the head. The builder doesn't price real
# formats, so the list is measured, not computed: the plans are only built for the two data files the records name.
PLACED_ART_SKIP_ROOMS = frozenset((294,))
# The bubble font rule (bubble_font) for every battle group; a frozenset names the only groups that take it (the tests
# use it). A monster's words come in speech bubbles in that font, often only at the end of its fight (a spare, a kill,
# its last turns), where a group's recording had stopped. Asgore's group, 100, needs it
# (that font's one tile read on the game thread, 62 ms, twice, 49 ms of it opening the file); 65 other
# groups lacked it, and Mettaton NEO's (94) read it in play at his last words (Old 3DS, natural
# ending, a 53.7 ms load, 38 ms of it opening the file, a frame held 4 vblanks).
BUBBLE_FONT_GROUPS = None
# The switch art rule (switch_art) for every battle group; a frozenset names the only groups that take it (the tests and
# the audit use it). Past SWITCH_ART_MAX_TILES added tiles a group keeps what it has (the largest adds 10 on Steam).
SWITCH_ART_GROUPS = None
SWITCH_ART_MAX_TILES = 24
# The bullet rule (bullet_art) for every battle group; a frozenset names the only groups that take it (the tests use
# it). Past BULLET_ART_MAX_TILES added tiles a group keeps what it has (the largest adds 22 on Steam, 23 on GOG). An object
# more than 1/BULLET_SHARE of the recorded groups' creation walks reach is machinery to the rule too (reach_machinery).
BULLET_ART_GROUPS = None
BULLET_ART_MAX_TILES = 24
BULLET_SHARE = 4
# Past this many added tiles a room keeps what it has (room 67 adds 24 on Steam).
PLACED_ART_MAX_TILES = 24
# The portrait rule (codeclose face_art_sprites, in placed_art) has its own cap, so a room the placed art rule leaves out
# still takes its portraits. Its largest room adds 20 tiles (room 239 on Steam; tilemiss.md).
FACE_ART_MAX_TILES = 24
# Split's sprite swaps per battle group, as (record's sprite, drawn sprite) pairs: in a composed Split fight of that
# group the composer draws the second sprite's frame wherever the game draws the first's (ctr_m0b.inc,
# m0bNapstaSprites: a taller body the box covers in Original). The record is Original's, so it never sees the second
# sprite; split_swaps adds its frames at the first's first-use frames. The reviewed data files only (DATA_SHA256: the
# sprite numbers are theirs).
SPLIT_SWAPS = {20: ((202, 203),)}
# UNDERTALE boots through these rooms in this order, whatever the save holds: the story, the title, the menu. The
# first one's whole set (its hidden room load, just after the loading bar) takes the others' tiles too, so pressing
# through the title and menu doesn't wait for them. They'd all be resident by the first real room anyway, so that
# room's texture pool is the same. Tiles only: code groups stay with their own rooms. A later room's tiles are the ones
# its own scene lists: the record's, the whole set's and the placed art rule's. If the rule
# took only the first two, the menu's placed art (21 tiles: the pictures behind its words at every level) would load at
# the title's press instead, in a held frame of 222-233 ms on Azahar Old.
BOOT_ROOMS = (1, 2, 3)
# The Settings room (room 288): the menu's third choice, so not every boot's, but a press away from the menu on
# any boot. The story's scene takes its tiles too, after the boot rooms'; on Azahar Old its 9 tiles that the boot
# rooms lack loaded at the Settings press, a held frame of 170-206 ms. Its music is not preloaded.
BOOT_AHEAD_SETTINGS = (288,)
# The models the rule is for (build.sh passes --model; a plan built without one keeps the rule). On New consoles it
# bought nothing: the title's and menu's frames were under 33 ms with or without it, and the story's room-change frame
# grew from 419/425 to 556/606 ms behind the bar. The Old models keep it.
BOOT_AHEAD_MODELS = ('o3ds',)
# UNDERTALE's menu (the last of BOOT_ROOMS, room 3) draws a picture behind its words that the save's level picks: 0 to
# 7, how far the save got (platform/3ds/source/z_bootahead.c works it out at boot as the menu's Create does). Levels 2
# to 6 draw these sprites, named by the FNV-1a hash of their names (closure.sprite_hash); 0, 1 and 7 draw nothing the
# room's own scene lacks. Each level gets a scene of the menu's room, sub MENU_LEVEL_SUB + level, every frame of its
# sprites at LATER and no code. No loader takes these (each picks the room's scene or its battle group's, and
# global.battlegroup is never one of them); the story's room load loads the save's level's (z_utstall.c's bootahead
# block, BOOTAHEAD_LEVEL_SUB). The level-6 picture's sprites were loaded at draw time, a shown frame of 83-109 ms on
# Azahar. A level with any sprite missing (another data.win) gets no scene.
# UNDERTALE's New Home story battles: one room (the story battle room) holds 18 of them, and the
# object placed there picks its monsters by global.flag[450] (codeclose.flag_cases: each value K creates its own),
# which the corridor's trigger sets before the encounter animation starts. The room's own scene (its record and whole
# set) has one encounter's monsters; the others' art was read from the SD card on the room change frame, with the soul
# frozen mid-flight on screen. Each K gets a
# scene of the room, sub STORY_SUB + K: the room scene's tiles and code, then the missing sprites for K's monsters,
# their Create chains and their direct later spawns (codeclose.story_encounter_art), at LATER; after the code, one entry
# for each group needed by the room change or the encounter's Create chain that the scene does not already carry.
# The corridor reader uses this plan before the destination room is initialized. Btlentry selects the scene through z_storyentry.c,
# which reads flag[450] as the game will. The room load uses that selection on entry. A K whose art and code the
# common room scene already has gets no scene. Old
# models only (STORY_MODELS, --model): btlentry is UNDERTALE Old's.
STORY_FLAG = ('flag', 450)
STORY_SUB = 0x8100
STORY_KEYS = 256
STORY_MODELS = ('o3ds',)
# The private reader in z_btlentry.c. test_story_encounters.py pins these to the device limits.
ADVANCE_CODE_BATCHES = 7
ADVANCE_BYTES = 1280 * 1024
ADVANCE_BATCH_BYTES = 64 * 1024
ADVANCE_BATCH_SPANS = 16
ADVANCE_JOIN_GAP = 256
ADVANCE_BATCH_GROUPS = 256
MENU_ROOM = 3
MENU_LEVEL_SUB = 0x8000
MENU_LEVELS = {
    2: (0xc858ab8c,),
    3: (0xa5af79ac, 0xb8eb6494, 0x053c51ce),
    4: (0xa5af79ac, 0x720eb1b6, 0x38e6a267, 0x053c51ce),
    5: (0xa5af79ac, 0xa6adf534, 0x720eb1b6, 0x38e6a267, 0xd942f906),
    6: (0xcbcb552c, 0xb8eb6494, 0x8f80b212, 0xf6fddb34, 0x69d8b872, 0x40219492, 0x339cc784, 0x6179532b, 0x8edc6830),
}
# Read-only dependencies of a later room, loaded with its source room. Qualified only for the two reviewed
# UNDERTALE data files (DATA_SHA256). The CORE quick encounter must be ready before the player hits its trigger.
# No destination event is executed; only the trigger's entry work is prepared ahead of time.
TRANSITION_AHEAD = {192: 308}
# Quick ahead (z_btlentry.c's end, UNDERTALE Old): a quick battle's starter, created in its
# source room by a known constant event chain (quick_creators), counts down its alarms for about a second, then one
# of its Alarm events changes room. z_btlentry.c reads the destination during that descent with utfade A's reads. For
# each listed edge, the plan gets its own scene keyed (destination, QUICK_SUB + source), which no room load takes.
# Its tiles and code are what transition_ahead would add to the source (ahead_parts). Its first code entry is the
# trigger: the starter's room-changing Alarm event in this data.win (quick_trigger). The console binds it to the one
# object whose Alarm event runs it. An edge names its starter by the FNV-1a hash of its name (as DOOR_OBJECTS): the
# player's own encounter objects, created in every room, change room from their Alarm events too. Measured on R147
# (Old 2DS pairs: 28/27 vblanks at the hand-off, 9/9 with the read ahead) and the Undyne bridge rooms R111 and R112
# (a session's first Quick entry 22 -> 6 vblanks on an Old 2DS, 18 -> 6 on an Old 3DS XL, later ones 5), whose
# starter is created by objects their placed objects create. The other quick fights
# stay out until measured. The event that creates the starter runs in play in the source room and calls its scripts
# there, before any read ahead: those the source's room scene and change code don't stage were read from the SD card in
# that frame (R147's laser: the battle border set-up script, one 4816 B group, on an Old 2DS). So the
# source's room scene also lists them after its own code. The destination lists scripts called by events of objects
# its own change code can spawn (including user events run from Draw). The object closure stages those events but
# not their scripts. Calls from the destination's placed objects stay out: the missing laser hit comes from a spawned
# object, and the extra placed-object calls on this route are already staged by earlier rooms. The walk includes
# every event of every object it reaches, so re-price the room and read-ahead batches for each new Quick edge.
# The edge's scene is made against both room scenes. Old models only (DOOR_AHEAD_MODELS), and only for DATA_SHA256.
QUICK_STARTER = 0x497CF1D4    # the quick battles' starter
QUICK_AHEAD = {111: (308, QUICK_STARTER), 112: (308, QUICK_STARTER), 147: (308, QUICK_STARTER)}
# The most creations from an object placed in the source room to the starter (quick_creators): R111's encounter
# creates the spear tiles' maker, which creates the spear tiles, which create the starter.
QUICK_SPAWN_DEPTH = 3
QUICK_SUB = 0x8400            # + the source room (z_btlentry.c QA_SUB)
EVENT_ALARM = 2               # GameMaker's Alarm event type (runner.h EVENT_ALARM)
ROOM_CHANGE_CALL = 0xD044D604  # FNV-1a of the GameMaker call that changes room
# Door ahead (z_btlentry.c's utfade A, UNDERTALE Old): a plain door's fade-out reads its destination's
# scene, its tiles and code entries, on the reader before the room change, and the room change reads only the rest on
# the game thread. A scene's code is what runs after the room has started: the room change's own code
# (codeclose.change_codes: the placed objects' events, room and instance creation code) isn't listed, as a room's own
# load has staged it before the list is used. Through a door that code was read on the game thread at the change: four
# groups (20 KB) at the first door into the second Ruins room, 347 ms behind a save's SD writes on an Old model.
# So each door's destination scene also lists the change groups that its door sources' own change code
# doesn't stage (the code arena never frees: a room's change code is resident while its door is touched). That is
# 1,090 entries in 218 of the 240 destinations' scenes, +2,160 B of plan on Steam and GOG Old. A door's
# destination is the room order's next (A), previous (B), two on (C) or two back (D) room, as uaDoorDest picks it;
# DOOR_OBJECTS are the FNV-1a hashes of the eight doors' names in uaNames' order (A, B, C, D, then their music-fading
# variants). Old models only (DOOR_AHEAD_MODELS): the New models have no Door ahead.
DOOR_OBJECTS = (0xA5F221A2, 0xA4F2200F, 0xA3F21E7C, 0xA2F21CE9, 0x58ECAEB7, 0x42B07294, 0x0C9AA149, 0x84965936)
DOOR_AHEAD_MODELS = ('o3ds',)
# Custom doors: the door parent's (DOOR_PARENT, FNV-1a of its name) other children change room in
# an Alarm event of their own, mostly chains of `if (room == X)` room changes to constant rooms, a few behind a global
# flag. door_edges reads each placement's event path by path (codeclose.door_paths) and declares its edges: (room, door
# object, destination, alarm, test), where the test is none or one global array element compared with a constant, so
# Door ahead (uaDoorDest) arms while that alarm runs and the test holds. A destination's scene also gets the change
# groups the edge finds cold, as a plain door's does (door_change_groups). A placement whose event the reading refuses
# (a target no constant names, a room change in code it runs, an instruction it doesn't model) fails the build unless
# DOOR_EDGE_EXCLUDED names it with a reason; a placement left without an edge for any other reason is named in notes.
# A plain door gets edges too where its Alarm 2 names another room than its step on a test (plain_door_edges: one A door
# goes elsewhere on a flag); uaDoorDest takes them before the step.
DOOR_PARENT = 0x8D578CB7
ROOM_OTHER_CALLS = (0xC2E362EC, 0x7C720264, 0x8EA0F9B6, 0x4E0F0D43, 0x84F50084)   # next, previous, restart, game's
DOOR_EVENT_CALLS = ('event_user', 'event_perform', 'event_perform_object', 'event_inherited')
DOOR_EDGE_EXCLUDED = {}    # {(the door's name hash, room or None for every room): why its room change isn't read}
EVENT_DESTROY, EVENT_ALARM = 1, 2
DOOR_ALWAYS = 0            # roomplan_format.h ROOMPLAN_DOOR_ALWAYS; tests 1-6 are vm.h's compare kinds
DOOR_EDGE = struct.Struct('<HHHBBiHh')   # RoomPlanDoor
# UNDERTALE's new game: what a boot with no save needs loads behind the boot's
# loading bar. A boot with no save (the menu's level 0, z_bootahead.c) walks the intro picture, the menu (Settings
# maybe), the naming, the Ruins' first two rooms and Flowey's battle; on an Old 3DS that path read room payloads,
# code and tiles from the SD card when they were first needed (first Ruins room 471 ms, Flowey's battle 434 ms on the
# Old 3DS XL). The new-game set is seven scenes of NEWGAME_ROOM, always all of them, empty or
# not, in NEWGAME_KEYS order (the runtime takes the set whole or not at all): one for each of
# NEWGAME_ROOMS, sub NEWGAME_SUB + the path room, and the calls scene, sub NEWGAME_SUB + NEWGAME_CALLS. A path room's
# scene has, for NEWGAME_TILE_ROOMS, the tiles the path room's own room-level scene lists (the menu's, Settings' and
# the intro picture's are the boot rooms rule's) and then the tiles its room load marks that no plan rule lists
# (load_marked_tiles), at LATER, each in the first path scene that has it; and the code the path room can run: its room
# change's (codeclose.change_codes), its scene's and what those create (codeclose.ordered). The calls scene has every
# script all of that calls, hubs included (codeclose.called_scripts: the naming screen's check, called by the menu's
# Step, was read at Begin Game's press, 26-52 ms). One entry a group, each group in the first scene that reaches it, all
# within NEWGAME_CODE_CAP: the path rooms' own code first, so the cap cuts scripts first, and the runtime reads the
# calls scene after every path room's own code, so its limits cut scripts first too. What the
# cap or a scene's tile cap leaves out is named in the builder's output (notes). No loader takes these scenes (each
# picks the room's scene or its battle group's, and global.battlegroup is never one of them), and NEWGAME_ROOM is the
# boot's first room, loaded before the loading bar ends, with no texture file the Old models' close scan
# (ctr_textures.c CtrTextures_roomLoadedOld) would close. The story's room load takes them on a boot with no save
# (z_newgame.c). The two data files of DATA_SHA256 only (the room numbers are theirs); Old models only
# (NEWGAME_MODELS): New consoles have the headroom.
NEWGAME_ROOM = 0
NEWGAME_SUB = 0x8200
NEWGAME_ROOMS = (2, 3, 288, 4, 5, 307)
NEWGAME_CALLS = 0x1FF     # no room's number: UNDERTALE has 336 rooms
NEWGAME_KEYS = NEWGAME_ROOMS + (NEWGAME_CALLS,)
NEWGAME_TILE_ROOMS = (4, 5, 307)
NEWGAME_CODE_CAP = 512 * 1024
NEWGAME_MODELS = ('o3ds',)


def fnv1a(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def scene_tiles(info, scene):
    """[(dframe, page, tile)] first use of each tile, in first-use order."""
    first = {}
    for df, tpag in scene['items']:
        page, tiles = info.item_tiles(tpag)
        for t in tiles:
            k = (page, t)
            first[k] = min(df, first.get(k, df))
    for df, tpag, x, y, w, h in scene['parts']:
        page, tiles = info.item_tiles(tpag, (x, y, w, h))
        for t in tiles:
            k = (page, t)
            first[k] = min(df, first.get(k, df))
    return sorted((df, p, t) for (p, t), df in first.items())


def split_swaps(info, closure, scene):
    """The battle group scene with SPLIT_SWAPS' drawn frames added to its items: frame k of the drawn sprite at each
    record frame that drew frame k of the record's sprite. The scene itself for any other group, for a data file not in
    DATA_SHA256, without a closure, or for a pair whose frame counts differ (the composer swaps nothing then)."""
    pairs = SPLIT_SWAPS.get(scene['sub'], ())
    if not pairs or closure is None or getattr(info, 'sha256', None) not in DATA_SHA256:
        return scene
    swap = {}
    for shown, drawn in pairs:
        if (max(shown, drawn) < len(closure.sprite_items) and
                len(closure.sprite_items[shown]) == len(closure.sprite_items[drawn])):
            swap.update(zip(closure.sprite_items[shown], closure.sprite_items[drawn]))
    more = [[df, swap[tpag]] for df, tpag in scene['items'] if tpag in swap]
    return dict(scene, items=scene['items'] + more) if more else scene


def _series(closure, sprite):
    """The other sprites of sprite's numbered series (closure.py), [] for a closure without series."""
    all_series = getattr(closure, 'sprite_series', [])
    return all_series[sprite] if 0 <= sprite < len(all_series) else []


def observed_late_tiles(info, scene):
    """Numeric renderer observations are qualified by the record's data SHA and builder grid."""
    tiles = set()
    for page, tile in scene.get('observed_late_tiles', ()):
        if (type(page) is not int or type(tile) is not int or
                not 0 <= page < len(info.pages) or info.pages[page] is None or
                not 0 <= tile < info.pages[page].tiles_x * info.pages[page].tiles_y or tile > 255):
            raise ValueError('invalid observed late tile %r' % ((page, tile),))
        tiles.add((page, tile))
    return tiles


def whole_set(info, closure, room, scene, tiles, *, defer_observed=False):
    """UNDERTALE: the tiles the room can draw that its record didn't see, as (LATER, page, tile) after the record's
    (platform/3ds/source/z_utstall.c, item 5): every frame of each sprite the record drew from, and the room's own
    content (tools/roomplan/closure.py). A battle group adds every frame of the sprite of each object whose code the
    group ran, visible or not: a monster's object is invisible, and its sprite is the one drawn when it is hit, a
    texture load on the game thread at the first hit (rule A). A battle group also takes the other sprites of each
    numbered series it draws from or runs the code of (closure.py: Mettaton EX's arm poses). build() passes a
    group's battle_code list, so the objects whose other events or shared code the group may run (the FIGHT target and strike, the dust
    of a kill) count too. Ordinary rooms add only objects with a recorded nonnegative-frame Create: these are
    dynamically created after the room's placed objects were marked. Sorted by page and tile."""
    if closure is None:
        return []
    have = {(p, t) for _df, p, t in tiles}
    extra = set() if defer_observed else observed_late_tiles(info, scene)

    def add(tpag, rect=None):
        page, ts = info.item_tiles(tpag, rect)
        if page is not None:
            extra.update((page, t) for t in ts)
    for tpag in {t for _df, t in scene['items']} | {part[1] for part in scene['parts']}:
        for frame in closure.frames(tpag):
            add(frame)
    code_sprite = getattr(closure, 'code_sprite' if 0 <= scene['sub'] < NO_SUB else 'code_create_sprite', [])
    battle = 0 <= scene['sub'] < NO_SUB
    series = set()
    for c in sorted({c for df, c in scene['code'] if df >= 0}):
        s = code_sprite[c] if 0 <= c < len(code_sprite) else -1
        if 0 <= s < len(closure.sprite_items):
            for tpag in closure.sprite_items[s]:
                add(tpag)
            if battle:
                series.update(_series(closure, s))
    if battle:
        # A battle group's drawn sprites and code sprites bring the rest of their numbered series (closure.py).
        sprite_of = getattr(closure, 'sprite_of', {})
        for tpag in {t for _df, t in scene['items']} | {part[1] for part in scene['parts']}:
            s = sprite_of.get(tpag)
            if s is not None:
                series.update(_series(closure, s))
        for s in sorted(series):
            for tpag in closure.sprite_items[s]:
                add(tpag)
    if 0 <= room < len(closure.plan_items):
        for tpag in closure.plan_items[room]:
            add(tpag)
        for tpag, x, y, w, h in closure.plan_parts[room]:
            add(tpag, (x, y, w, h))
    if hasattr(closure, 'walk_tiles'):
        extra.update(closure.walk_tiles(info, have | extra))
    return [(LATER, p, t) for p, t in sorted(extra - have)]


def hidden_backgrounds(info, closure, code_closure, room, tiles):
    """Disabled room slots a placed object's events can enable. Ordinary room scenes only; no new indices guessed.
    Keep this separate from plan_items so battle groups and boot-ahead sets retain their existing content."""
    hidden = getattr(closure, 'hidden_background_items', ())
    if (not 0 <= room < len(hidden) or code_closure is None or
            not hasattr(code_closure, 'writes_background') or not code_closure.writes_background(room)):
        return []
    have = {(p, t) for _, p, t in tiles}
    extra = {(p, t) for item in hidden[room] for p, ts in [info.item_tiles(item)] if p is not None for t in ts}
    return [(LATER, p, t) for p, t in sorted(extra - have)]


def observed_own_art(info, closure, code_closure, room, tiles):
    """Reviewed (room, placed object) evidence only; add its full own store art and walk closure atomically.
    Applied after existing art so no cap decision or portrait entry can be displaced. New rows require prices;
    this does not apply a blanket source rule or a new tile cap. Never called for battle-group scenes."""
    if (closure is None or code_closure is None or room in PLACED_ART_SKIP_ROOMS or
            getattr(info, 'sha256', None) not in DATA_SHA256 or not hasattr(code_closure, 'stored_art_sprites') or
            not 0 <= room < len(code_closure.insts_by_room)):
        return []
    placed = {o for o, _ in code_closure.insts_by_room[room]}
    have = {(p, t) for _, p, t in tiles}
    extra = set()
    for r, obj in sorted(OBSERVED_OWN_ART):
        if r != room or obj not in placed:
            continue
        own = {(p, t) for s in code_closure.stored_art_sprites(obj) if 0 <= s < len(closure.sprite_items)
               for item in closure.sprite_items[s] for p, ts in [info.item_tiles(item)] if p is not None for t in ts}
        if own and hasattr(closure, 'walk_tiles'):
            own.update(closure.walk_tiles(info, have | extra | own))
        extra.update(own - have)
    return [(LATER, p, t) for p, t in sorted(extra)]


def placed_art(info, closure, code_closure, room, have):
    """The placed art rule: the tiles of every frame of the sprites the room's own objects can draw in play
    (codeclose.CodeClosure.placed_art_sprites) that have isn't, as (LATER, page, tile) sorted by page and tile, after the
    whole set; with them, any rest of the player's walk family they touch. [] with no closures, for a room the gate
    (PLACED_ART_ROOMS) or PLACED_ART_SKIP_ROOMS leaves out; no placed art over PLACED_ART_MAX_TILES counting the walk family, which is never cut short. Mechanism: such a tile
    first drawn in play is a read on the game thread in a dialogue's middle (lab quiz, tile 21:11: a 46 ms frame), and
    its cache file may be closed by then (floor: a 120 ms open). In the whole set it is resident from the room load, and
    evicted as any other room's. Then, under their own cap (FACE_ART_MAX_TILES), the tiles of the portraits any placed
    object's dialogue can open with (codeclose face_art_sprites), even where the placed art is over its cap. This is a partial preload: a computed sprite, room creation code and a path only a
    script reaches are not in the rule, and any such tile still loads on demand in play."""
    if (closure is None or code_closure is None or (PLACED_ART_ROOMS is not None and room not in PLACED_ART_ROOMS) or
            room in PLACED_ART_SKIP_ROOMS):
        return []
    have = set(have)
    extra = set()
    for s in code_closure.placed_art_sprites(room):
        if 0 <= s < len(closure.sprite_items):
            for tpag in closure.sprite_items[s]:
                page, ts = info.item_tiles(tpag)
                if page is not None:
                    extra.update((page, t) for t in ts)
    extra -= have
    if hasattr(closure, 'walk_tiles'):
        extra.update(closure.walk_tiles(info, have | extra) - have)
    if len(extra) > PLACED_ART_MAX_TILES:
        extra = set()
    faces = set()
    if hasattr(code_closure, 'face_art_sprites'):
        for s in code_closure.face_art_sprites(room):
            if 0 <= s < len(closure.sprite_items):
                for tpag in closure.sprite_items[s]:
                    page, ts = info.item_tiles(tpag)
                    if page is not None:
                        faces.update((page, t) for t in ts)
        faces -= have | extra
        if len(faces) > FACE_ART_MAX_TILES:
            faces = set()
    return [(LATER, p, t) for p, t in sorted(extra | faces)]


def spare_art(info, closure, tiles):
    """UNDERTALE: the spare puffs' tiles (closure.spare_items) that tiles hasn't, as (LATER, page, tile) sorted by page
    and tile, for every battle group: any fight can end in a spare, and the puffs were drawn on the game thread at the
    first one (one tile, 21 ms on the card of a playtest build)."""
    have = {(p, t) for _df, p, t in tiles}
    extra = set()
    for tpag in getattr(closure, 'spare_items', ()):
        page, ts = info.item_tiles(tpag)
        if page is not None:
            extra.update((page, t) for t in ts)
    return [(LATER, p, t) for p, t in sorted(extra - have)]


def machinery_objects(code_closure, subs):
    """The objects whose code at least SHARED_GROUPS of the recorded battle groups ran (code_closure.owner): the battle
    machinery every fight runs, whose art belongs to no one group (switch_art leaves it out). An empty set without a
    code closure."""
    owner = getattr(code_closure, 'owner', None)
    if not owner:
        return set()
    counts = {}
    for s in subs:
        for o in {owner[c] for _df, c in s['code'] if c in owner}:
            counts[o] = counts.get(o, 0) + 1
    return {o for o, k in counts.items() if k >= SHARED_GROUPS}


def switch_art(info, closure, code_closure, sub, code, machinery, tiles):
    """UNDERTALE: the tiles of the sprites a battle group's own objects can switch to that tiles hasn't, as (LATER, page,
    tile) sorted by page and tile, for a group SWITCH_ART_GROUPS takes; [] without both closures, or past
    SWITCH_ART_MAX_TILES. A group's own objects are the owners of its code list (battle_code) less the machinery
    (machinery_objects); their sprites, every frame, are each constant their own events (no parent's) pass to a
    draw_sprite function or store in a variable named *sprite* (codeclose: sprite_index in a Step, an Alarm or a User
    event; the spared or hurt look). Whole sets take the sprite an object starts with and the ones a record saw; a switch
    first drawn in play was a read on the game thread (Endogeny's body at the fourth pet, one page-23 tile
    read 6 ms after the switch; the open alone can take about 51 ms). Also the constants an object's
    events store in a plain variable they draw or take as the sprite (codeclose taken_sprites: So Sorry's arm and Ice
    Cap's hurt look, both read mid-fight), and those another of the group's own objects stores in such a variable by
    its object (Mettaton's arms, taken away by the quiz's asker). A computed sprite is not in the rule."""
    if (closure is None or code_closure is None or not hasattr(code_closure, 'owner') or
            (SWITCH_ART_GROUPS is not None and sub not in SWITCH_ART_GROUPS)):
        return []
    owner = code_closure.owner
    have = {(p, t) for _df, p, t in tiles}
    sprites = set()
    own = sorted({owner[c] for _df, c in code if c in owner} - set(machinery))
    for o in own:
        if hasattr(code_closure, 'taken_sprites'):
            sprites.update(code_closure.taken_sprites(o, own))
        for c in code_closure.object_codes(o, parents=False):
            if not 0 <= c < len(code_closure.draws):
                continue
            sprites.update(code_closure.draws[c])
            for name, values in code_closure.any_stores[c].items():
                if 'sprite' in name:
                    sprites.update(values)
    extra = set()
    for s in sprites:
        if 0 <= s < len(closure.sprite_items):
            for tpag in closure.sprite_items[s]:
                page, ts = info.item_tiles(tpag)
                if page is not None:
                    extra.update((page, t) for t in ts)
    extra -= have
    if len(extra) > SWITCH_ART_MAX_TILES:
        return []
    return [(LATER, p, t) for p, t in sorted(extra)]


def reach_machinery(code_closure, subs):
    """The objects more than 1/BULLET_SHARE of the recorded battle groups reach (code_closure.battle_objects of each
    group's recorded code): the generic bullets, the writer, the weapons. An empty set without a code closure."""
    if not hasattr(code_closure, 'battle_objects'):
        return set()
    groups = [{c for df, c in s['code'] if df >= 0} for s in subs]
    reach = {}
    for seeds in groups:
        for o in code_closure.battle_objects(seeds):
            reach[o] = reach.get(o, 0) + 1
    return {o for o, n in reach.items() if n * BULLET_SHARE > len(groups)}


def bullet_art(info, closure, code_closure, sub, seeds, machinery, tiles, core=None):
    """UNDERTALE: the tiles of the art a battle group's own objects and what they create can draw
    (codeclose.CodeClosure.created_art_sprites of the group's recorded code, less machinery) that tiles hasn't, as
    (LATER, page, tile) sorted by page and tile, for a group BULLET_ART_GROUPS takes; [] without both closures, or past
    BULLET_ART_MAX_TILES. The record lists what its fights drew before the recording stopped, and a recording stops: an
    attack first seen in play was a read on the game thread, so every group plans the art its code can
    reach. A computed sprite and an object created from a computed value are not in the rule. With core
    (machinery_objects), the rule takes the generators' cases and the scripts' creations too (created_art_sprites);
    a group that would pass BULLET_ART_MAX_TILES that way gets the rule without them. Without these additions,
    the attacks a recording never reached were read from the SD card in play in 14 groups."""
    if (closure is None or code_closure is None or not hasattr(code_closure, 'created_art_sprites') or
            (BULLET_ART_GROUPS is not None and sub not in BULLET_ART_GROUPS)):
        return []
    have = {(p, t) for _df, p, t in tiles}
    for wide in ((core,) if core is None else (core, None)):
        extra = set()
        for s in code_closure.created_art_sprites(seeds, machinery, wide):
            if 0 <= s < len(closure.sprite_items):
                for tpag in closure.sprite_items[s]:
                    page, ts = info.item_tiles(tpag)
                    if page is not None:
                        extra.update((page, t) for t in ts)
        extra -= have
        if len(extra) <= BULLET_ART_MAX_TILES:
            return [(LATER, p, t) for p, t in sorted(extra)]
    return []


def boot_ahead(info, closure, by_room, room, tiles, model=None, code_closure=None):
    """UNDERTALE: the tiles of the BOOT_ROOMS after room and of BOOT_AHEAD_SETTINGS, as (LATER, page, tile) after
    tiles, each once, in the order those rooms' own scenes list them (record, whole set, placed art); [] for any other
    room or without a closure (DELTARUNE)."""
    if closure is None or room != BOOT_ROOMS[0] or (model is not None and model not in BOOT_AHEAD_MODELS):
        return []
    have = {(p, t) for _df, p, t in tiles}
    out = []
    for later in BOOT_ROOMS[1:] + BOOT_AHEAD_SETTINGS:
        for s in by_room.get(later, ()):
            if s['sub'] < 0:
                first = scene_tiles(info, s)
                own = first + whole_set(info, closure, later, s, first)
                own += placed_art(info, closure, code_closure, later, {(p, t) for _df, p, t in own})
                for _df, p, t in own:
                    if (p, t) not in have:
                        have.add((p, t))
                        out.append((LATER, p, t))
    return out


def menu_levels(info, closure, room):
    """UNDERTALE: [(sub, tiles)] for the menu's levels (MENU_LEVELS), tiles as [(LATER, page, tile)] in sprite and
    frame order, each once; [] for any other room or without a closure (DELTARUNE)."""
    by_hash = getattr(closure, 'sprite_hash', None)
    if closure is None or room != MENU_ROOM or not by_hash:
        return []
    out = []
    for level, hashes in sorted(MENU_LEVELS.items()):
        sprites = [by_hash.get(h) for h in hashes]
        if any(s is None or not 0 <= s < len(closure.sprite_items) for s in sprites):
            continue
        seen, tiles = set(), []
        for s in sprites:
            for item in closure.sprite_items[s]:
                page, ts = info.item_tiles(item)
                for t in ts if page is not None else ():
                    if (page, t) not in seen:
                        seen.add((page, t))
                        tiles.append((LATER, page, t))
        if tiles:
            out.append((MENU_LEVEL_SUB + level, tiles))
    return out


def advance_code_reads(code_closure, groups, room, encounter):
    """Cold private-reader requests in file order, including gaps read within a span."""
    reads = []
    size = spans = count = end = 0
    for group in sorted(groups, key=code_closure.group_start.__getitem__):
        start = code_closure.group_start[group]
        length = code_closure.group_size[group]
        if not 0 < length <= ADVANCE_BATCH_BYTES or start < end:
            raise ValueError(f'Advance plan room {room} encounter {encounter}: unreadable group {group}')
        join = count > 0 and start - end <= ADVANCE_JOIN_GAP
        tail = start + length
        added = tail - (end if join else start)
        if (count == ADVANCE_BATCH_GROUPS or size + added > ADVANCE_BATCH_BYTES or
                (not join and spans == ADVANCE_BATCH_SPANS)):
            reads.append(size)
            size = spans = count = 0
            join, added = False, length
        size += added
        spans += not join
        count += 1
        end = tail
    if count:
        reads.append(size)
    # Reserve a full final batch, as walkStage does. The actual bytes held by tile requests depend on
    # the live cache and compression, so the reader checks their share of this same budget at runtime.
    reserve = sum(reads[:-1]) + ADVANCE_BATCH_BYTES if reads else 0
    if len(reads) > ADVANCE_CODE_BATCHES or reserve > ADVANCE_BYTES:
        raise ValueError(f'Advance plan room {room} encounter {encounter}: {len(reads)} cold code batches '
                         f'and {reserve} B reserved, limits {ADVANCE_CODE_BATCHES} and {ADVANCE_BYTES} B')
    return reads


def story_encounters(info, closure, code_closure, room, tiles, model=None, code=()):
    """UNDERTALE Old: [(sub, extra tiles, extra code)] for the room's story battles (STORY_FLAG): each K's art
    (LATER, page, tile), sorted within entry and direct later spawns, and one entry per code group the room change or
    the monsters' Create chains may need. Deduplicate against code carried by the room scene. The corridor reader can
    stage these groups before the room change. [] for any other room, another
    model, without the closures, when any object placed in the room tests the flag in another shape (flag_cases: no
    guess), or when the VM's name map would not give the runtime the global's slot (codeclose.global_var_id:
    z_storyentry.c reads the flag by name). Any room qualifies whose placed objects' Create tests the flag only as
    `== K` cases; no room number is named. Census (test_story_encounters.py, Steam and GOG): only the story battle room
    (309) does, with 18 scenes."""
    if (closure is None or code_closure is None or not hasattr(code_closure, 'flag_case_objects') or
            (model is not None and model not in STORY_MODELS) or not 0 <= room < len(code_closure.insts_by_room) or
            code_closure.global_var_id(STORY_FLAG[0]) is None):
        return []
    cases = {}
    for o in sorted({o for o, _cc in code_closure.insts_by_room[room] if o >= 0}):
        for k, objs in code_closure.flag_case_objects(o, *STORY_FLAG).items():
            if not 0 <= k < STORY_KEYS:
                return []
            cases.setdefault(k, set()).update(objs)
    have = {(p, t) for _df, p, t in tiles}
    carried = code_closure.groups(c for df, c in code if df >= 0 and 0 <= c < 0x10000)
    destination_groups = code_closure.groups(code_closure.change_codes(room))
    out = []
    for k in sorted(cases):
        extra, seen = [], set(have)
        for sprites in code_closure.story_encounter_art(cases[k]):
            group_tiles = set()
            for sprite in sorted(sprites):
                if 0 <= sprite < len(closure.sprite_items):
                    for item in closure.sprite_items[sprite]:
                        page, ts = info.item_tiles(item)
                        if page is not None:
                            group_tiles.update((page, t) for t in ts)
            extra.extend((LATER, p, t) for p, t in sorted(group_tiles - seen))
            seen.update(group_tiles)
        # each group by its listed entry (group_rep, as every plan list names a group), not the chain's own entry in it
        encounter = code_closure.groups(code_closure.create_chain_code(cases[k]))
        groups = (destination_groups | encounter) - carried
        first = []
        for group in groups:
            entry = code_closure.group_rep.get(group, -1)
            if not 0 <= entry < 0x10000:
                raise ValueError(f'Advance plan room {room} encounter {k}: group {group} has no 16-bit representative')
            first.append(entry)
        if extra or first:
            advance_code_reads(code_closure, carried | groups, room, k)
            out.append((STORY_SUB + k, extra, [(LATER, c) for c in sorted(first)]))
    return out


def capped(info, tiles, cap=CAP_BYTES):
    out, total = [], 0
    for df, p, t in tiles:
        b = info.tile_bytes(p)
        if len(out) >= TILES_MAX or total + b > cap:
            break
        out.append((df, p, t))
        total += b
    return out, total


def battle_code(info, subs):
    """{sub: [(dframe, code)]} for a battle room's groups: each group's own code, then its objects' other events (an
    object whose event ran can reach the rest: a monster's Destroy at the kill), then the code SHARED_GROUPS groups
    ran, most shared first. The added entries count as first run at LATER."""
    own = {s['sub']: [(df, c) for df, c in s['code'] if df >= 0] for s in subs}
    counts = {}
    for code in own.values():
        for c in {c for _df, c in code}:
            counts[c] = counts.get(c, 0) + 1
    shared = sorted((c for c, k in counts.items() if k >= SHARED_GROUPS), key=lambda c: (-counts[c], c))
    owners = getattr(info, 'code_owner', [])
    events = {}
    for c, o in enumerate(owners):
        if o is not None:
            events.setdefault(o, []).append(c)
    out = {}
    for sub, code in own.items():
        have = {c for _df, c in code}
        extra = []
        for o in sorted({owners[c] for c in have if 0 <= c < len(owners) and owners[c] is not None}):
            extra += [c for c in events[o] if c not in have]
        have.update(extra)
        extra += [c for c in shared if c not in have]
        out[sub] = code + [(LATER, c) for c in extra]
    return out


def keep_tiles(info, scene):
    """A room-level scene's keep_open_tiles as [(LATER, page, tile)], sorted (module docstring); [] without any."""
    out = set()
    for page, tile in scene.get('keep_open_tiles', ()):
        if (type(page) is not int or type(tile) is not int or
                not 0 <= page < len(info.pages) or info.pages[page] is None or
                not 0 <= tile < info.pages[page].tiles_x * info.pages[page].tiles_y or tile > 255):
            raise ValueError('invalid keep-open tile %r' % ((page, tile),))
        out.add((LATER, page, tile))
    return sorted(out)


def door_edges(code_closure, model=None, notes=None):
    """The custom doors' edges (module notes at DOOR_PARENT), and the plain doors' own (plain_door_edges), as sorted
    DOOR_EDGE tuples (room, object, destination, alarm, test, key, element, value): test DOOR_ALWAYS (key, element and
    value 0) or a vm.h compare kind of global element `element` of the variable kept under key against value. [] without
    the closure's names and room order, or for another model. notes (a list, or None): the census, each placement left
    without an edge, by number, and each plain door edge."""
    order = getattr(code_closure, 'gen8_rooms', None)
    names = getattr(code_closure, 'name_by_obj', None)
    if not order or names is None or (model is not None and model not in DOOR_AHEAD_MODELS):
        return []
    hashes = [fnv1a(n.encode()) if n is not None else None for n in names]
    parents = [o for o, h in enumerate(hashes) if h == DOOR_PARENT]
    if len(parents) != 1:
        return []
    doors = []
    for o, h in enumerate(hashes):
        p, seen = code_closure.parent_by_obj[o], 0
        while 0 <= p < len(names) and p != parents[0] and seen < 32:
            p, seen = code_closure.parent_by_obj[p], seen + 1
        if p == parents[0] and h not in DOOR_OBJECTS:
            doors.append(o)
    funcs = code_closure._funcs
    goto = frozenset(f for f in funcs if f is not None and fnv1a(f.encode()) == ROOM_CHANGE_CALL)
    other = frozenset(f for f in funcs if f is not None and fnv1a(f.encode()) in ROOM_OTHER_CALLS)
    var_names = {}
    for vi, key in enumerate(code_closure._var_ids):
        var_names.setdefault(key, set()).add(code_closure._vars[vi])

    def changes(c):
        return 0 <= c < len(code_closure.calls) and bool(code_closure.calls[c] & (goto | other)
                                                          or 'room' in code_closure.popped(c))

    room_count = len(code_closure.insts_by_room)
    edges, census = [], []
    for o in doors:
        rooms = sorted(r for r, insts in enumerate(code_closure.insts_by_room) if any(x == o for x, _ in insts))
        if not rooms:
            continue
        events = code_closure.own_events(o)
        alarms, why = [], None
        for (t, sub), codes in sorted(events.items()):
            for c in codes:
                runs, unnamed = code_closure.run_with(c)
                if 'instance_destroy' in code_closure.calls[c]:
                    for x in events.get((EVENT_DESTROY, 0), []):
                        more, more_unnamed = code_closure.run_with(x)
                        runs, unnamed = runs + [x] + more, unnamed or more_unnamed
                if not changes(c) and not any(changes(x) for x in runs):
                    continue
                if t != EVENT_ALARM:
                    why = why or 'changes room outside an Alarm event'
                    continue
                refused = (None if changes(c) and not any(changes(x) for x in runs) else 'a room change in code it runs')
                refused = refused or ('creates an object no constant names' if unnamed else None)
                if refused is None and any(code_closure.calls[x] & set(DOOR_EVENT_CALLS) for x in [c] + runs):
                    refused = 'runs another event'
                if refused is None and len(codes) != 1:
                    refused = 'an Alarm event of %d actions' % len(codes)
                written = set().union(*(code_closure.popped(x) for x in runs)) if runs else set()
                alarms.append((sub, c, refused, lambda key, w=written: not var_names.get(key, set()) & w))
        if not alarms:
            census += [(r, o, 0, why or 'never changes room') for r in rooms]
            continue
        for r in rooms:
            got, short, why_here = [], False, why or 'no room change from this room'
            for sub, c, refused, stable in alarms:
                try:
                    if refused is not None:
                        raise ValueError(refused)
                    if not 0 <= sub < 12:
                        raise ValueError('Alarm %d' % sub)
                    paths = code_closure.door_paths(c, r, goto, other, stable)
                    found, part = codeclose.door_guards(paths)
                    if not found and any(t is not None for _, t in paths):
                        why_here = 'its room change depends on what the plan does not read'
                except ValueError as e:
                    excluded = DOOR_EDGE_EXCLUDED.get((hashes[o], r), DOOR_EDGE_EXCLUDED.get((hashes[o], None)))
                    if excluded is None:
                        raise ValueError('door edges: object %d in room %d: %s (DOOR_EDGE_EXCLUDED)' % (o, r, e))
                    why_here = 'excluded: ' + excluded
                    continue
                short = short or part
                for dest, test in found:
                    if not 0 <= dest < room_count:
                        raise ValueError('door edges: object %d in room %d goes to room %d' % (o, r, dest))
                    if dest == r:
                        continue
                    if test is None:
                        got.append((r, o, dest, sub, DOOR_ALWAYS, 0, 0, 0))
                    elif -0x8000 <= test[3] < 0x8000:
                        got.append((r, o, dest, sub, test[2], test[0], test[1], test[3]))
                    else:
                        short = True
            edges += got
            census.append((r, o, len(got), why_here if not got else 'some values without an edge' if short else None))
    plain = plain_door_edges(code_closure, hashes, goto, other, var_names, changes, room_count)
    if notes is not None:
        notes.append('door edges: %d edges; %d of %d custom door placements have one'
                     % (len(edges), sum(1 for c in census if c[2]), len(census)))
        notes.extend('door edges: room %d object %d: %d edges, %s' % c for c in census if c[3] is not None)
        notes.extend('door edges: plain door object %d in room %d to room %d (alarm %d, test %d of %d[%d] with %d)'
                     % (e[1], e[0], e[2], e[3], e[4], e[5], e[6], e[7]) for e in plain)
    edges = sorted(edges + plain)
    if len(set(edges)) != len(edges) or len(edges) > 0xFFFF:
        raise ValueError('door edges: %d edges, some twice' % len(edges))
    return edges


def plain_door_edges(code_closure, hashes, goto, other, var_names, changes, room_count):
    """The plain doors' (DOOR_OBJECTS) own edges: where a placement's Alarm 2 names another room than the room order's
    step for some values (an A door goes elsewhere on a flag), those edges, which uaDoorDest takes before the step. A
    path that changes room by the step's own calls (other) or to a room no constant names counts as no edge, so those
    values keep the step; a placement whose event the reading refuses, or whose code it runs changes room, keeps the
    step alone. As door_edges' tuples, sorted."""
    out = []
    for o, h in enumerate(hashes):
        if h not in DOOR_OBJECTS:
            continue
        codes = code_closure.own_events(o).get((EVENT_ALARM, 2), [])
        rooms = sorted(r for r, insts in enumerate(code_closure.insts_by_room) if any(x == o for x, _ in insts))
        if len(codes) != 1 or not rooms:
            continue
        runs, unnamed = code_closure.run_with(codes[0])
        if unnamed or any(changes(x) for x in runs) or any(code_closure.calls[x] & set(DOOR_EVENT_CALLS)
                                                           for x in [codes[0]] + runs):
            continue
        written = set().union(*(code_closure.popped(x) for x in runs)) if runs else set()
        stable = lambda key, w=written: not var_names.get(key, set()) & w   # noqa: E731
        for r in rooms:
            try:
                paths = code_closure.door_paths(codes[0], r, goto, frozenset(), stable, other)
                found, _short = codeclose.door_guards([(t, None if d == codeclose.NOT_CONSTANT else d)
                                                       for t, d in paths])
            except ValueError:
                continue
            for dest, test in found:
                if dest == r or not 0 <= dest < room_count:
                    continue
                if test is None:
                    out.append((r, o, dest, 2, DOOR_ALWAYS, 0, 0, 0))
                elif -0x8000 <= test[3] < 0x8000:
                    out.append((r, o, dest, 2, test[2], test[0], test[1], test[3]))
    return sorted(out)


def door_change_groups(code_closure, model=None, edges=()):
    """{destination room: change-code groups} for Door ahead (DOOR_OBJECTS): for each plain door placed in a room, its
    destination's change groups less its own room's, and the same for each custom door edge (door_edges). {} without
    the closure's names and room order, or for another model."""
    order = getattr(code_closure, 'gen8_rooms', None)
    names = getattr(code_closure, 'name_by_obj', None)
    if not order or names is None or (model is not None and model not in DOOR_AHEAD_MODELS):
        return {}
    doors = {}
    for obj, name in enumerate(names):
        h = fnv1a(name.encode()) if name is not None else None
        if h in DOOR_OBJECTS:
            doors[obj] = DOOR_OBJECTS.index(h)
    at = {room: k for k, room in enumerate(order)}
    out = {}
    for src, insts in enumerate(code_closure.insts_by_room):
        if src not in at:
            continue
        for i in sorted({doors[o] for o, _cc in insts if o in doors}):
            step = 2 if i & 2 else 1
            k = at[src] + (-step if i & 1 else step)
            if not 0 <= k < len(order) or order[k] == src:
                continue
            cold = code_closure.groups(code_closure.change_codes(order[k])) - code_closure.groups(code_closure.change_codes(src))
            out.setdefault(order[k], set()).update(cold)
    for src, dest in sorted({e[:3:2] for e in edges}):
        cold = code_closure.groups(code_closure.change_codes(dest)) - code_closure.groups(code_closure.change_codes(src))
        out.setdefault(dest, set()).update(cold)
    return out


def door_code(code_closure, doors, room, code):
    """The entries for room's door-cold change groups (door_change_groups) that code, a scene's list, doesn't carry, as
    (LATER, the group's listed entry), in group order."""
    have = code_closure.groups(c for df, c in code if df >= 0)
    return [(LATER, code_closure.group_rep[g]) for g in sorted(doors.get(room, set()) - have)]


def encode_scene(info, room, sub, tiles, code, cap=CAP_BYTES):
    """tiles: [(dframe, page, tile)] in order. Late: first drawn after the scene's first drawn frame."""
    tiles, total = capped(info, tiles, cap)
    first = tiles[0][0] if tiles else 0
    entries = [(LATE if df > first else 0) | p << 8 | t for df, p, t in tiles]
    buckets = bytes(min(df, 255) for df, _p, _t in tiles)
    # Ordinary room code is consumed after initialization. Plans used before the cut explicitly add its missing groups.
    code = [c for df, c in code if df >= 0 and 0 <= c < 0x10000]
    body = struct.pack('<HHHHI', room, sub, len(entries), len(code), total)
    body += struct.pack('<%dI' % len(entries), *entries)
    body += buckets + b'\0' * (-len(buckets) % 4)
    cb = struct.pack('<%dH' % len(code), *code)
    body += cb + b'\0' * (-len(cb) % 4)
    return body


def in_play(code_closure, room, plan_code, record_code, battle=False):
    """UNDERTALE's in-play code closure (codeclose.py): the entries to add after a scene's code, at LATER."""
    if code_closure is None:
        return []
    added, _bytes = code_closure.extras(room, [c for df, c in plan_code if df >= 0], [c for _df, c in record_code],
                                        battle)
    return [(LATER, c) for c in added]


def bubble_font(info, closure, sub, tiles):
    """UNDERTALE: the speech bubbles' font tiles (closure.bubble_font_items) that tiles hasn't, as (LATER, page, tile)
    sorted by page and tile, for every battle group (a group BUBBLE_FONT_GROUPS takes when it names some)."""
    if BUBBLE_FONT_GROUPS is not None and sub not in BUBBLE_FONT_GROUPS:
        return []
    have = {(p, t) for _df, p, t in tiles}
    extra = set()
    for tpag in getattr(closure, 'bubble_font_items', ()):
        page, ts = info.item_tiles(tpag)
        if page is not None:
            extra.update((page, t) for t in ts)
    return [(LATER, p, t) for p, t in sorted(extra - have)]


def scene_parts(blob):
    """An encoded scene's tile entries, buckets, code entries and tile bytes."""
    _room, _sub, nt, nc, total = struct.unpack_from('<HHHHI', blob)
    code_at = 12 + 4 * nt + ((nt + 3) & ~3)
    tiles = list(struct.unpack_from('<%dI' % nt, blob, 12))
    buckets = blob[12 + 4 * nt:12 + 5 * nt]
    codes = list(struct.unpack_from('<%dH' % nc, blob, code_at))
    return tiles, buckets, codes, total


def pack_scene(room, sub, tiles, buckets, codes, total):
    """A scene's bytes from its tile entries, buckets, code entries and tile bytes (scene_parts' inverse)."""
    blob = struct.pack('<HHHHI', room, sub, len(tiles), len(codes), total)
    blob += struct.pack('<%dI' % len(tiles), *tiles)
    blob += bytes(buckets) + b'\0' * (-len(buckets) % 4)
    cb = struct.pack('<%dH' % len(codes), *codes)
    return blob + cb + b'\0' * (-len(cb) % 4)


def ahead_parts(info, code_closure, src_blob, dst_blob, source, destination):
    """What the destination's own load would bring that the source's scene and change code don't: its planned tiles the
    source's scene hasn't (each as LATE), their tile bytes, and the entries for its scene's and change code's groups that
    the source's scene and change code don't stage. Destination change code is needed too: encode_scene omits it only
    because it has already run there, while here the destination has not been entered. Code indices only name groups to
    copy, never events to execute."""
    tiles, _buckets, codes, _total = scene_parts(src_blob)
    dst_tiles, _buckets, dst_codes, _total = scene_parts(dst_blob)
    have = {t & ~LATE for t in tiles}
    extra, total = [], 0
    for tile in dst_tiles:
        tile &= ~LATE
        if tile not in have:
            have.add(tile)
            extra.append(tile | LATE)
            total += info.tile_bytes(tile >> 8)
    staged = code_closure.groups(set(codes) | code_closure.change_codes(source))
    wanted = code_closure.groups(set(dst_codes) | code_closure.change_codes(destination))
    return extra, total, [code_closure.group_rep[g] for g in sorted(wanted - staged)]


def transition_ahead(info, code_closure, scenes, cap):
    """Append each TRANSITION_AHEAD destination's planned assets to its source (ahead_parts), preserving all other scene
    bytes. Read the completed scenes so every art rule contributes exactly what the destination itself would load."""
    if code_closure is None or info.sha256 not in DATA_SHA256:
        return scenes
    by_key = {struct.unpack_from('<HH', s): i for i, s in enumerate(scenes)}
    out = list(scenes)

    for source, destination in sorted(TRANSITION_AHEAD.items()):
        src_at, dst_at = by_key.get((source, NO_SUB)), by_key.get((destination, NO_SUB))
        if src_at is None or dst_at is None:
            continue
        tiles, buckets, codes, total = scene_parts(scenes[src_at])
        extra, more, extra_codes = ahead_parts(info, code_closure, scenes[src_at], scenes[dst_at], source, destination)
        total += more
        if len(tiles) + len(extra) > TILES_MAX or total > cap:
            raise ValueError('room preload %d -> %d exceeds its tile budget' % (source, destination))
        out[src_at] = pack_scene(source, NO_SUB, tiles + extra, buckets + bytes([LATER] * len(extra)), codes + extra_codes,
                                 total)
    return out


def quick_creators(code_closure, source, starter_obj):
    """The event code entries that create starter_obj in source, as a frozenset (empty: none found).
    A check of reviewed constant event chains, not a proof of every way the starter can come to exist: it follows only
    the objects placed in source and the constant creations in objects' events (codeclose spawns, parents' events
    included), never room or instance creation code or scripts. A route is the objects placed in source, then one
    creation per step to the starter, at most QUICK_SPAWN_DEPTH steps, the starter's own creations aside. The chain is
    every object on such a route; a creator is a chain object's event that creates the starter. The chain must hold no
    cycle and no event that creates an object named by a variable or computed (codeclose var_spawns, computed_spawns: a
    creator the walk can't see): ValueError then, rather than a guess. Objects reached only past the step limit play no
    part. The console still arms only on the live starter with its alarm running (z_btlentry.c), so a creator found
    here never arms by itself."""
    events = code_closure.events_by_obj
    made = {}

    def creates(o):
        if o not in made:
            made[o] = sorted({x for c in code_closure.object_codes(o) for x in code_closure.spawns[c]
                              if 0 <= x < len(events)})
        return made[o]

    # Steps from the placed objects (forward), then steps to the starter (backward, over the objects reached).
    level = sorted({o for o, _cc in code_closure.insts_by_room[source] if 0 <= o < len(events)})
    since = dict.fromkeys(level, 0)
    for step in range(1, QUICK_SPAWN_DEPTH + 1):
        level = sorted({x for o in level if o != starter_obj for x in creates(o)} - since.keys())
        since.update(dict.fromkeys(level, step))
    if starter_obj not in since:
        return frozenset()
    until, level = {starter_obj: 0}, {starter_obj}
    for step in range(1, QUICK_SPAWN_DEPTH + 1):
        level = {o for o in since.keys() - until.keys() if o != starter_obj and not level.isdisjoint(creates(o))}
        until.update(dict.fromkeys(level, step))
    chain = {o for o, n in until.items() if o != starter_obj and since[o] + n <= QUICK_SPAWN_DEPTH}
    unknown = sorted(o for o in chain if any(code_closure.var_spawns[c] or code_closure.computed_spawns[c]
                                             for c in code_closure.object_codes(o)))
    if unknown:
        raise ValueError('quick ahead from room %d: object %d on the starter\'s creation chain creates by a variable or '
                         'a computed object' % (source, unknown[0]))
    state = {}

    def loops(o):
        state[o] = 1
        for x in creates(o):
            if x in chain and (state.get(x) == 1 or (x not in state and loops(x))):
                return True
        state[o] = 2
        return False

    if any(o not in state and loops(o) for o in sorted(chain)):
        raise ValueError('quick ahead from room %d: the starter\'s creation chain has a cycle' % source)
    return frozenset(c for o in sorted(chain) for c in code_closure.object_codes(o) if starter_obj in code_closure.spawns[c])


def quick_trigger(code_closure, source, starter):
    """(trigger, creators) for the quick battle in source. The trigger: the one Alarm event code entry of the starter
    (the one object whose name hashes to starter, created in source's spawn closure: quick_creators) that calls the
    room change (ROOM_CHANGE_CALL), and that no other object's Alarm event runs (the console finds its object by it).
    The creators: quick_creators', as a frozenset. ValueError otherwise."""
    named = {o for o, name in enumerate(code_closure.name_by_obj) if name is not None and fnv1a(name.encode()) == starter}
    creators = quick_creators(code_closure, source, next(iter(named))) if len(named) == 1 else frozenset()
    if len(named) != 1 or not creators:
        raise ValueError('quick ahead from room %d: %d starters, created there: %s' % (source, len(named), bool(creators)))
    starter_obj, = named
    found = {c for c in code_closure.events_by_obj[starter_obj].get(EVENT_ALARM, ())
             if any(fnv1a(f.encode()) == ROOM_CHANGE_CALL for f in code_closure.calls[c])}
    if len(found) != 1:
        raise ValueError('quick ahead from room %d: %d room-changing Alarm events (one expected)' % (source, len(found)))
    trigger = found.pop()
    owners = sum(trigger in events.get(EVENT_ALARM, ()) for events in code_closure.events_by_obj)
    if owners != 1 or not 0 <= trigger < 0x10000:
        raise ValueError('quick ahead from room %d: trigger %d is run by %d objects\' Alarm events' % (source, trigger, owners))
    return trigger, creators


def add_quick_calls(code_closure, room, scene, change, events):
    """Add one entry per unstaged script group called by events (transitively, hubs aside)."""
    tiles, buckets, codes, total = scene_parts(scene)
    staged = code_closure.groups(set(codes) | change)
    extra = []
    for group in sorted(code_closure.groups(code_closure.called_scripts(events)) - staged):
        entry = code_closure.group_rep.get(group, -1)
        if not 0 <= entry < 0x10000:
            raise ValueError('quick ahead room %d: group %d has no 16-bit listed entry' % (room, group))
        extra.append(entry)
    return pack_scene(room, NO_SUB, tiles, buckets, codes + extra, total) if extra else scene


def quick_ahead(info, code_closure, scenes, cap, model=None):
    """For each QUICK_AHEAD edge, extend the source with scripts called by the starter's creators, and the destination
    with scripts called by events of its spawned objects. The destination stages these groups even if Quick ahead
    cannot finish, and transition_ahead copies them to the CORE source room. The edge scene holds the trigger first,
    then the destination's missing tiles and groups (ahead_parts). Every other scene is kept byte for byte."""
    if code_closure is None or info.sha256 not in DATA_SHA256 or (model is not None and model not in DOOR_AHEAD_MODELS):
        return scenes
    by_key = {struct.unpack_from('<HH', s): i for i, s in enumerate(scenes)}
    out = list(scenes)
    for source, (destination, starter) in sorted(QUICK_AHEAD.items()):
        src_at, dst_at = by_key.get((source, NO_SUB)), by_key.get((destination, NO_SUB))
        if src_at is None or dst_at is None:
            continue
        trigger, creators = quick_trigger(code_closure, source, starter)
        out[src_at] = add_quick_calls(code_closure, source, out[src_at], code_closure.change_codes(source), creators)
        change = code_closure.change_codes(destination)
        out[dst_at] = add_quick_calls(code_closure, destination, out[dst_at], change, code_closure.ordered(change))
        extra, total, codes = ahead_parts(info, code_closure, out[src_at], out[dst_at], source, destination)
        if len(extra) > TILES_MAX or total > cap:
            raise ValueError('quick ahead %d -> %d exceeds its tile budget' % (source, destination))
        out.append(pack_scene(destination, QUICK_SUB + source, extra, bytes([LATER] * len(extra)), [trigger] + codes, total))
    return out


def load_marked_tiles(info, closure, code_closure, room):
    """The tiles a room's load marks wanted, as (page, tile) sorted: the page tiles under each placed tile's part of
    its background item (ctr_textures.c markTiles marks the item-relative rect the renderer draws, as closure.py's
    plan_parts holds it), and every frame of each sprite its placed objects' events store as a constant in a *sprite*
    variable, whole items (z_roomload.c step 2; codeclose stored_art_sprites). The room load reads those it finds
    missing before the room's first frame: with whole tileset items, the first Ruins room's four tileset tiles and one
    sprite tile, 121-126 ms on the o3dsxl with the new-game tiles in, the second room's two, 84-92 ms. [] without the
    closures."""
    if closure is None or code_closure is None or not 0 <= room < len(getattr(closure, 'plan_parts', ())):
        return []
    out = set()
    for tpag, sx, sy, w, h in closure.plan_parts[room]:
        page, ts = info.item_tiles(tpag, (sx, sy, w, h))
        if page is not None:
            out.update((page, t) for t in ts)
    sprites = set()
    if 0 <= room < len(code_closure.insts_by_room):
        for o in sorted({o for o, _cc in code_closure.insts_by_room[room] if o >= 0}):
            sprites |= code_closure.stored_art_sprites(o)
    for s in sorted(sprites):
        for tpag in closure.sprite_items[s] if 0 <= s < len(closure.sprite_items) else ():
            page, ts = info.item_tiles(tpag)
            if page is not None:
                out.update((page, t) for t in ts)
    return sorted(out)


def new_game(info, closure, code_closure, scenes, model=None, notes=None):
    """UNDERTALE: the new-game set (NEWGAME_KEYS, the comment above) for the built scenes, encoded, all seven scenes;
    [] without a code closure, for other data or a model not in NEWGAME_MODELS. closure (closure.Closure, or None) adds
    load_marked_tiles. notes (a list, or None): a line for each cut the caps make."""
    if code_closure is None or info.sha256 not in DATA_SHA256 or (model is not None and model not in NEWGAME_MODELS):
        return []
    own = {}
    for blob in scenes:
        room, sub = struct.unpack_from('<HH', blob)
        if sub == NO_SUB and room in NEWGAME_ROOMS:
            tiles, _buckets, codes, _total = scene_parts(blob)
            own[room] = ([((e & ~LATE) >> 8, e & 0xFF) for e in tiles], codes)
    out, have, staged, left = [], set(), set(), NEWGAME_CODE_CAP
    found = {}
    for room in NEWGAME_ROOMS:
        seeds = code_closure.change_codes(room) | set(own.get(room, ((), ()))[1])
        reached = code_closure.ordered(seeds)
        found[room] = (sorted(seeds) + reached, code_closure.called_scripts(seeds | set(reached), hubs=True))
    added = {key: [] for key in NEWGAME_KEYS}
    cut = {0: [0, 0], 1: [0, 0]}  # groups and bytes the cap left out: the rooms' own code, the called scripts
    for calls in (0, 1):   # every room's own code before any room's called scripts: the cap cuts those first
        for room in NEWGAME_ROOMS:
            before = set(staged)
            more, used = code_closure.take(found[room][calls], staged, left)
            added[NEWGAME_CALLS if calls else room] += more
            left -= used
            new = staged - before
            cut[calls][0] += len(new) - len(more)
            cut[calls][1] += sum(code_closure.group_size[g] for g in new) - used
    for key in NEWGAME_KEYS:
        more = []
        if key in NEWGAME_TILE_ROOMS:
            for p, t in list(own.get(key, ((), ()))[0]) + load_marked_tiles(info, closure, code_closure, key):
                if (p, t) not in have:
                    have.add((p, t))
                    more.append((LATER, p, t))
        blob = encode_scene(info, NEWGAME_ROOM, NEWGAME_SUB + key, more, [(LATER, c) for c in added[key]], WHOLE_CAP_BYTES)
        kept = struct.unpack_from('<H', blob, 4)[0]
        if notes is not None and kept < len(more):
            notes.append('new game: scene %d: the tile cap left out %d of %d tiles' % (key, len(more) - kept, len(more)))
        out.append(blob)
    if notes is not None:
        for calls, what in ((0, "the path rooms' own code"), (1, 'the scripts it calls')):
            if cut[calls][0]:
                notes.append('new game: NEWGAME_CODE_CAP left out %d groups (%d bytes) of %s'
                             % (cut[calls][0], cut[calls][1], what))
    return out


def build(info, record, closure=None, code_closure=None, model=None, notes=None):
    """closure: a closure.Closure for UNDERTALE's whole sets, or None (DELTARUNE: the record's tiles only).
    code_closure: a codeclose.CodeClosure for UNDERTALE's in-play code, or None.
    model: the target ('o3ds' or 'n3ds'), for the rules that are a model's own (BOOT_AHEAD_MODELS); None keeps them.
    A room with no record gets only those walk tiles and in-play code, when either adds anything; a door's destination
    also gets the change code its doors find cold (door_change_groups). notes (a list, or None): what the caps cut."""
    scenes = []
    edges = door_edges(code_closure, model, notes) if code_closure is not None else []
    doors = door_change_groups(code_closure, model, edges) if code_closure is not None else {}
    cap = WHOLE_CAP_BYTES if closure is not None else CAP_BYTES
    by_room = {}
    for s in record['scenes']:
        by_room.setdefault(s['room'], []).append(s)
    rooms = set(by_room)
    walks = {}
    if closure is not None and hasattr(closure, 'walk_frames'):
        walks = {room: closure.walk_frames(room) for room in range(info.room_count)}
        rooms.update(room for room, items in walks.items() if items)
    if code_closure is not None:
        rooms.update(range(min(info.room_count, len(code_closure.insts_by_room))))
    for room in sorted(rooms):
        if room not in by_room:
            extra = in_play(code_closure, room, [], [])
            extra += door_code(code_closure, doors, room, extra) if doors else []
            # A room with no recorder visit still needs its placed player's walk closure.
            tiles = sorted({(LATER, p, t) for item in walks.get(room, ())
                            for p, ts in [info.item_tiles(item)] if p is not None for t in ts})
            tiles += hidden_backgrounds(info, closure, code_closure, room, tiles)
            tiles += placed_art(info, closure, code_closure, room, {(p, t) for _df, p, t in tiles})
            tiles += observed_own_art(info, closure, code_closure, room, tiles)
            if extra or tiles:
                scenes.append(encode_scene(info, room, NO_SUB, tiles, extra, cap))
                for sub, more, more_code in story_encounters(info, closure, code_closure, room, tiles, model, extra):
                    scenes.append(encode_scene(info, room, sub, tiles + more, extra + more_code, cap))
            continue
        group = by_room[room]
        whole = [s for s in group if s['sub'] < 0]
        subs = sorted((s for s in group if s['sub'] >= 0), key=lambda s: s['sub'])
        if whole:
            s = whole[0]
            tiles = scene_tiles(info, s)
            # The whole set reads the record's code (code_create_sprite): the in-play extras go to the code list only.
            code = s['code'] + ([] if subs else in_play(code_closure, room, s['code'], s['code']))
            code += door_code(code_closure, doors, room, code) if doors else []
            after_art = closure is not None and s.get('observed_late_after_art', False)
            tiles = tiles + whole_set(info, closure, room, s, tiles, defer_observed=after_art)
            tiles += hidden_backgrounds(info, closure, code_closure, room, tiles)
            tiles += placed_art(info, closure, code_closure, room, {(p, t) for _df, p, t in tiles})
            tiles += observed_own_art(info, closure, code_closure, room, tiles)
            # Keep a measured narrow preload from tipping a capped art closure into the whole set.
            if after_art:
                have = {(p, t) for _, p, t in tiles}
                tiles += [(LATER, p, t) for p, t in sorted(observed_late_tiles(info, s) - have)]
            tiles += boot_ahead(info, closure, by_room, room, tiles, model, code_closure)
            scenes.append(encode_scene(info, room, NO_SUB, tiles, code, cap))
            keep = keep_tiles(info, s)
            if keep:
                scenes.append(encode_scene(info, room, KEEP_SUB, keep, []))
            for sub, level in menu_levels(info, closure, room):
                scenes.append(encode_scene(info, room, sub, level, [], cap))
            for sub, more, more_code in story_encounters(info, closure, code_closure, room, tiles, model, code):
                scenes.append(encode_scene(info, room, sub, tiles + more, code + more_code, cap))
        elif subs:
            # New outlier fights must not shrink an established first-battle preload.
            frame_groups = record.get('battle_frame_groups', {}).get(str(room))
            frame_subs = subs
            if frame_groups is not None:
                by_sub = {s['sub']: s for s in subs}
                if not frame_groups or len(set(frame_groups)) != len(frame_groups) or any(g not in by_sub for g in frame_groups):
                    raise ValueError('invalid battle_frame_groups for room %d' % room)
                frame_subs = [by_sub[g] for g in sorted(frame_groups)]
            per = [{(p, t): df for df, p, t in scene_tiles(info, s)} for s in frame_subs]
            common = set(per[0])
            for m in per[1:]:
                common &= set(m)
            tiles = sorted((max(m[k] for m in per), k[0], k[1]) for k in common)
            scenes.append(encode_scene(info, room, NO_SUB, tiles, []))
        codes = battle_code(info, subs)
        machinery = machinery_objects(code_closure, subs)
        bullet_machinery = machinery | reach_machinery(code_closure, subs)
        for s in subs:
            if 0 <= s['sub'] < NO_SUB:
                s = split_swaps(info, closure, s)
                tiles = scene_tiles(info, s)
                # Rule A reads the group's whole code list (battle_code): the battle's shared objects' sprites too.
                whole = whole_set(info, closure, room, dict(s, code=codes[s['sub']]), tiles)
                code = codes[s['sub']] + in_play(code_closure, room, codes[s['sub']], s['code'], battle=True)
                whole += bubble_font(info, closure, s['sub'], tiles + whole)
                whole += spare_art(info, closure, tiles + whole)
                whole += switch_art(info, closure, code_closure, s['sub'], codes[s['sub']], machinery, tiles + whole)
                whole += bullet_art(info, closure, code_closure, s['sub'], {c for df, c in s['code'] if df >= 0},
                                    bullet_machinery, tiles + whole, machinery)
                scenes.append(encode_scene(info, room, s['sub'], tiles + whole, code, cap))
    if closure is not None:
        scenes = quick_ahead(info, code_closure, scenes, cap, model)
        scenes = transition_ahead(info, code_closure, scenes, cap)
    scenes += new_game(info, closure, code_closure, scenes, model, notes)
    # roomplan_format.h: the custom doors' edges (door_edges) after the scenes, then their count, the file's last word.
    body = b''.join(scenes) + b''.join(DOOR_EDGE.pack(*e) for e in edges) + struct.pack('<I', len(edges))
    head = struct.pack('<II32sIIQIIIIII16s', MAGIC, VERSION, bytes.fromhex(info.sha256), info.size & 0xFFFFFFFF,
                       info.game_id, info.timestamp, dwinfo.TILE_MAX, dwinfo.GRID_VERSION, info.room_count, len(scenes),
                       len(body), fnv1a(body), BUILDER)
    assert len(head) == 96
    data = head + body
    if len(data) > MAX_SIZE:
        raise ValueError('plan of %d bytes is over %d' % (len(data), MAX_SIZE))
    return data


def find_record(records_dir, sha):
    if not os.path.isdir(records_dir):
        return None
    for name in sorted(os.listdir(records_dir)):
        if name.endswith('.json'):
            with open(os.path.join(records_dir, name), 'r', encoding='ascii') as f:
                record = json.load(f)
            if record.get('data_sha256') == sha:
                return record
    return None


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument('--game', default='undertale', choices=['undertale', 'deltarune'])
    ap.add_argument('--data', help='the game folder (default: as tools/aot/prepare.py finds it)')
    ap.add_argument('--data-win', help='the data.win itself (tests)')
    ap.add_argument('--records', default=os.path.join(HERE, 'records'))
    ap.add_argument('--out', required=True)
    ap.add_argument('--battle-music-out', help='generated UNDERTALE opening-music table')
    ap.add_argument('--halfart', help='prototype (build.sh halfart=): the remap tools/analysis/halfart_pack.py wrote')
    ap.add_argument('--model', choices=['o3ds', 'n3ds'],
                    help='the target (build.sh): the boot rooms rule is for BOOT_AHEAD_MODELS only; without it, kept')
    a = ap.parse_args(argv)
    if a.data_win is not None:
        found = [('root', a.data_win, 0)]
    else:
        import prepare  # tools/aot/prepare.py: the same search as the AOT step
        import corpus
        folder = prepare.find_data(a.game, a.data)
        found = corpus.parts(a.game, folder) if folder else []
    found = [f for f in found if os.path.isfile(f[1])]
    if not found:
        print('Room plan: no %s data.win found' % a.game)
        return 3
    if a.game == 'undertale':
        return write_plan(found[0][1], a.records, a.out, whole=True, halfart=a.halfart, model=a.model,
                          battle_music_out=a.battle_music_out)
    written = 0
    for part, path, _chapter in found:
        rc = write_plan(path, a.records, os.path.join(a.out, part + '.dtp'))
        if rc == 2:
            return 2
        written += rc == 0
    return 0 if written else 3


def write_plan(path, records, out, whole=False, halfart=None, model=None, battle_music_out=None):
    """0 written, 3 no record for this data.win, 2 a record that doesn't fit. whole: add each scene's whole set (UNDERTALE)."""
    info = dwinfo.DataWinInfo(path)
    record = find_record(records, info.sha256)
    if record is None:
        print('Room plan: no record for %s (SHA-256 %s)' % (path, info.sha256))
        return 3
    if record.get('format') != 1 or record.get('room_count') != info.room_count or record.get('tpag_count') != len(info.tpag):
        print('Room plan: the record for SHA-256 %s does not fit this data.win' % info.sha256, file=sys.stderr)
        return 2
    if halfart:
        # The halved items' new rectangles (and so tiles), as the console patches them.
        import json
        with open(halfart, encoding='utf-8') as f:
            remap = json.load(f)
        for key, item in remap.items():
            t = list(info.tpag[int(key)])
            assert t[0:4] == item['old'][0:4] and t[6:8] == item['old'][4:6], key
            t[0:4], t[6:8] = item['new'][0:4], item['new'][4:6]
            info.tpag[int(key)] = tuple(t)
        print('Room plan: %d half-resolution items from %s' % (len(remap), halfart))
    closure = None
    if whole:
        closure = closure_mod.Closure(path)
        if not closure.ok:
            print('Room plan: no whole sets (not a GameMaker 1.x data.win this builder can read)')
            closure = None
    code_closure = None
    if whole:
        code_closure = codeclose.CodeClosure(path)
        if not code_closure.ok:
            print('Room plan: no in-play code closure (not a GameMaker 1.x data.win this builder can read)')
            code_closure = None
        elif code_closure.face_note:
            print('Room plan: placed art takes no portraits: %s' % code_closure.face_note)
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    try:
        notes = []
        data = build(info, record, closure, code_closure, model, notes)
        for note in notes:
            print('Room plan: %s' % note)
        if battle_music_out:
            from battle_music import write_header
            write_header(path, battle_music_out, info.sha256)
    except ValueError as error:
        print(f'Room plan: {error}', file=sys.stderr)
        return 2
    tmp = out + '.tmp'
    with open(tmp, 'wb') as f:
        f.write(data)
    os.replace(tmp, out)
    print('Room plan: %s, %d scenes, %d bytes, record %s %s %s' % (out, struct.unpack_from('<I', data, 68)[0], len(data),
                                                              record['game'], record['store'], record['version']))
    return 0

if __name__ == '__main__':
    sys.exit(main())
