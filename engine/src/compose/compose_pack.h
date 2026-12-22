#ifndef _BS_COMPOSE_PACK_H_
#define _BS_COMPOSE_PACK_H_

// The composer's declaration pack: what tools/layout/build_scenes.py --compose-out writes and compose.c reads.
// PRIVATE to those two (M0a modules 1 and 2): nothing else parses it. Little-endian, every structure 4-byte aligned,
// every offset a multiple of 4. tools/layout/build_scenes.py holds the same layouts as struct formats; a test compares
// the sizes.
//
// File: ComposePackHeader, LE32 features3, sceneCount ComposePackDir rows sorted by (room, group), createCount ComposePackCreate rows
// sorted by (object, creator), in a pack with COMPOSE_FEATURE_DRAW_SITES a uint32_t count and that many
// ComposePackDraw rows sorted by (object, code, at), in a pack with COMPOSE_FEATURE_DRAWN_EXTENTS a uint32_t count and
// that many ComposePackExtent rows sorted by object, in a pack with COMPOSE_FEATURE_HAZARD_ANSWERS the answers
// (below), in a pack with COMPOSE_FEATURE2_OPAQUE_READ_TEXELS a uint32_t count, the data.win's 32 byte SHA-256,
// and that many uint32_t original TPAG
// indices in ascending order. The builder proves every stored texel of each listed item's
// rectangle has alpha 255. The certificate does not describe the rest of the bounding box. In a pack with
// COMPOSE_FEATURE2_ENTRY_ROOMS the generic entry's rooms come after those (below), in a pack with
// COMPOSE_PACK_CREATE_AT a uint32_t count and that many ComposePackCreateAt rows after those, then with
// COMPOSE_FEATURE3_ENTRY_PROJECT a uint32_t count and that many ComposePackEntry rows, then the scene blobs.
// A scene blob: ComposePackScene, then in this order (counts in the scene head, each array padded to 4 bytes):
//   probes      ComposePackProbe      [probeCount]
//   rows        ComposePackRow        [rowCount]         a row worked out each frame (a cut at the live box top)
//   templates   ComposePackTemplate   [templateCount]    a piece before the frame's lift, hinge and probes are known
//   placements  ComposePackPlacement  [placementCount]   0 is always the identity ("pc"), 1 always the fill
//   resolvers   ComposePackResolver   [resolverCount]    the index is the case id
//   observers   ComposePackObserver   [observerCount]
//   chains      uint16_t              [chainCount]       a chain: (count << 8 | observers), then count resolver ids
//   sets        uint16_t              [setCount]         a set: its count, then that many object indices, ascending
//   objects     ComposePackObject     [objCount]         sorted by object; an object not listed has no chain
//   dx          int16_t               [templateCount]    with COMPOSE_SCENE_PLANE_DX, padded to 4 bytes
//   whens       ComposePackObserverWhen [observerCount]  when an observer has COMPOSE_OBSERVER_WHEN
// and, when the scene's `ext` is not 0, at that offset from the blob's start (schema 4, composer ABI 5):
//   ext         ComposePackExt
//   phases      ComposePackPhase      [phaseCount]       0 is always the rest phase
//   nodes       ComposePackNode       [nodeCount]        predicates, post-order: a node names only earlier nodes
//   rules       ComposePackRule       [ruleCount]        what sets and clears the GLATCH probes
//   holds       ComposePackHold       [holdCount]
//   numbers     float                 [numberCount]      the values the SET probes test for
// A room and group with stages has one dir row and one blob per stage, in stage order (ComposePackScene.stage).
// Names, classes, inheritance and precedence are expanded when the pack is built: each scene's blob is whole by
// itself (the every-room row's resolvers and entries are already merged into it).

#include <stdint.h>

#define COMPOSE_PACK_MAGIC 0x50435444u // "DTCP"
#define COMPOSE_PACK_SCHEMA 4u // 4: phases, predicates, value probes, holds, alpha channels, stages (composer ABI 5)
// ComposePackHeader.schema: the schema in its low half and, in its high half, the layout revision of the builder
// that wrote the pack (compose.h, COMPOSE_LAYOUT_REV; include compose.h for this). A composer opens only a pack whose
// word is its own. One word, tested whole, so that a composer from before the revision was written here (it compares
// the word with the schema alone) refuses such a pack too: a pack of another revision is laid out the same and
// means something else (a predicate's index where a probe's was).
#define COMPOSE_PACK_WORD (COMPOSE_PACK_SCHEMA | COMPOSE_LAYOUT_REV << 16)
#define COMPOSE_PACK_ANY 0xFFFFu
// The generic battle entry: the one directory row (COMPOSE_PACK_ANY,
// COMPOSE_PACK_ENTRY) answers a key (room R, group COMPOSE_PACK_ENTRY), the frames of a battle's entry (the battle controller
// live in the overworld room it was made in, up to the room change) in any room the pack lists for it
// (COMPOSE_FEATURE2_ENTRY_ROOMS). No game group is this number: the builder proves every value the data's code
// stores in global.battlegroup is below it, and refuses the data otherwise (compose_pack.py, battle_groups).
#define COMPOSE_PACK_ENTRY 0xFFFEu
// The generic entry with the game below (stylus on, the whole game on the bottom panel):
// the row (COMPOSE_PACK_ANY, COMPOSE_PACK_ENTRY_BELOW) answers a key (R, COMPOSE_PACK_ENTRY_BELOW) for a room
// the pack lists for the generic entry (the same words as COMPOSE_PACK_ENTRY's). Its scene is the game panel's alone
// (COMPOSE_FEATURE2_ENTRY_BELOW). No game group is this number either (the builder's proof bounds them below it).
#define COMPOSE_PACK_ENTRY_BELOW 0xFFFDu
#define COMPOSE_PACK_NONE 0xFFu // no probe; as a placement: the next match

// Feature bits a pack can use. A composer refuses a pack with a bit it does not know, and a pack whose scenes use a
// feature its mask does not have (each bit below is read off a scene's bytes as the builder sets it; a first stage
// alone does not show that a next one is missing: the builder writes a room and group's stages together or none).
#define COMPOSE_FEATURE_KINDS 0x3Fu     // bit k: a resolver of kind k
#define COMPOSE_FEATURE_OBSERVERS 0x40u
#define COMPOSE_FEATURE_INSTANCE_PROBES 0x80u
#define COMPOSE_FEATURE_TALL 0x100u
#define COMPOSE_FEATURE_COUNT_PROBES 0x200u
#define COMPOSE_FEATURE_CALL 0x400u
#define COMPOSE_FEATURE_LATCHED_PROBES 0x800u
#define COMPOSE_FEATURE_LIVE_ROWS 0x1000u
#define COMPOSE_FEATURE_PHASES 0x2000u        // a scene with an ext block
#define COMPOSE_FEATURE_ALPHA 0x4000u         // a template on an alpha channel
#define COMPOSE_FEATURE_GROUP 0x8000u         // ... drawn through the group target while it fades
#define COMPOSE_FEATURE_HOLDS 0x10000u
#define COMPOSE_FEATURE_VALUE_PROBES 0x20000u // GLOBAL, VAR, GLATCH or SET probes
#define COMPOSE_FEATURE_STAGES 0x40000u
#define COMPOSE_FEATURE_LIVE_LINE 0x80000u    // a line or a lift worked out of a frame row
#define COMPOSE_FEATURE_TRACK 0x100000u       // a ROWS probe that follows its box at a rate (COMPOSE_ROWS_TRACK)
#define COMPOSE_FEATURE_DRAW_SITES 0x200000u  // ComposePackDraw rows after the create rows
#define COMPOSE_FEATURE_SITE_SET 0x400000u    // ... which are, for each object they name, every call that can draw it
#define COMPOSE_FEATURE_DRAWN_EXTENTS 0x800000u // ComposePackExtent rows after the draw rows
#define COMPOSE_FEATURE_TOUCH_WHOLE 0x1000000u  // a scene with COMPOSE_SCENE_TOUCH_WHOLE (layout revision 16)
// The every-room row's bottom_edge "as_is" (layout revision 17 (a)): no piece is ended at PC row 240.
// The table pieces were not cut so by the builder; the composer cuts no two_endpoint piece there either (resolveTwo),
// but an effect's (COMPOSE_TWO_PC_ROWS). A composer without the bit refuses the pack (it would cut them).
#define COMPOSE_FEATURE_BOTTOM_AS_IS 0x2000000u
// The hazard answers (layout revision 17 (c); compose.h, Compose_isHazard), after the extent rows:
//   uint32_t setCount;                                     1 .. COMPOSE_HAZARD_NONE - 1
//   uint32_t known[COMPOSE_HAZARD_WORDS(objectCount + siteCount)];
//                                                          bit i: object i is known to be no hazard in some scene
//                                                          (its "rank" is the number of known objects below it)
//   uint16_t setOf[sceneCount];                            a directory row's set, in its order, or COMPOSE_HAZARD_NONE:
//                                                          every object a hazard there (a row without a blob is NONE)
//   uint16_t pad;                                          when sceneCount is odd: 0
//   uint32_t sets[setCount][COMPOSE_HAZARD_WORDS(known)];  bit r: the object of rank r is known to be no hazard in a
//                                                          scene of that set (its code can make it live, and it is of
//                                                          no hazard class)
// Bits past the objects (known) and past the known objects (a set) are 0. A set is stored once however many scenes
// have it, in the order the rows first have it; no set is empty, and every known object is in one (the builder's one
// form: a reader refuses any other).
#define COMPOSE_FEATURE_HAZARD_ANSWERS 0x4000000u
#define COMPOSE_HAZARD_WORDS(objects) (((objects) + 31u) / 32u)
#define COMPOSE_HAZARD_NONE 0xFFFFu
// A template clipped to its panel's whole width (layout revision 17 (d); ComposePackTemplate.flags2,
// COMPOSE_TEMPLATE_PANEL_WIDE)
#define COMPOSE_FEATURE_PANEL_WIDE 0x8000000u
// A scene with a declared observer and a cover row whose `then` is a FILL (layout revision 17 (e)): its observers are
// read over a cover's fill that holds the whole view (compose.h, Compose_readPlan; COMPOSE_WRITE_HOLDS). A composer
// before it would admit the scene and fault every read under the fill.
#define COMPOSE_FEATURE_COVER_READ 0x10000000u
// A declared observer whose plane moves with the lift (layout revision 17 (f)): its template has lift terms in a scene
// with a lift probe, its rows' terms its offset's, so the PC rows it shows are the same at every lift. Its read is
// checked frame by frame (compose.h, Compose_readPlan; COMPOSE_WRITE_CROSSES), not proved when the pack was built. A
// composer before it refuses such a template.
#define COMPOSE_FEATURE_MOVING_READ 0x20000000u
// The every-room row's bottom_edge "as_is" at the top as well (rev 18): a non-hazard's table
// pieces were not cut at PC row 0 by the builder, and an effect's not at PC rows 0 and 240 (its two_endpoint rows are
// not COMPOSE_TWO_PC_ROWS). Data alone: the composer places what the pack says. It is always with
// COMPOSE_FEATURE_BOTTOM_AS_IS; a composer before it refuses the pack, as for any bit it does not know.
#define COMPOSE_FEATURE_TOP_AS_IS 0x40000000u
// A template that repeats its call up and down the panel at a period (rev 19, for the plusbomb column of G81 and G80,
// whose + goes through the top screen; ComposePackTemplate.flags2 COMPOSE_TEMPLATE_REPEAT). The last
// bit of the word: a feature after it needs a second features word. A composer before it refuses the pack.
#define COMPOSE_FEATURE_REPEAT 0x80000000u
#define COMPOSE_FEATURES_KNOWN 0xFFFFFFFFu
// ComposePackHeader.flags: the pack's own flags (COMPOSE_PACK_*) in the low half, the second features word in the
// high half. Since rev 19 the features word is full, so a feature that moves no byte of the layout (one that does
// bumps the layout revision in `schema`, which a composer of another revision refuses outright) takes a bit here:
// COMPOSE_FEATURE2_*, shifted by COMPOSE_FEATURES2_SHIFT. An unknown bit of it is COMPOSE_REFUSE_PACK_FEATURE, as an
// unknown bit of the first word is; an unknown bit of the low half is a damaged pack (COMPOSE_REFUSE_PACK_INVALID).
// COMPOSE_FEATURE2_OPEN_LIVE is its first: a pack with no OPEN_LIVE piece writes 0 there.
#define COMPOSE_PACK_FIXTURE 1u // not built from a game's own data (a made-up names file): never a player's pack
// Who created an instance, by the call that created it (compose.h, "Which call created an
// instance"): the ComposePackCreateAt rows after the generic entry's rooms (or where they would be). A raw bit of the
// low half (the high half's 0x4000 is So Sorry's LINGER_BELOW; no other low bit is known, so the opener refuses
// each, as COMPOSE_PACK_FLAGS_KNOWN below says). A pack without such a row is byte
// for byte as before; a composer before the bit refuses a pack with one (an unknown low bit: COMPOSE_REFUSE_PACK_INVALID).
#define COMPOSE_PACK_CREATE_AT 2u
#define COMPOSE_PACK_FLAGS_KNOWN (COMPOSE_PACK_FIXTURE | COMPOSE_PACK_CREATE_AT)
#define COMPOSE_FEATURES2_SHIFT 16u
#define COMPOSE_FEATURES2_MASK 0xFFFF0000u
#define COMPOSE_FEATURE2_OPEN_LIVE 1u // a template's flags2 COMPOSE_TEMPLATE_OPEN_LIVE
#define COMPOSE_FEATURE2_PLANE_DX 2u // scene-local signed whole-pixel horizontal offsets
#define COMPOSE_FEATURE2_MARGIN 4u
#define COMPOSE_FEATURE2_EXCURSION 8u
#define COMPOSE_FEATURE2_COMPOSE_WHILE 16u
#define COMPOSE_FEATURE2_SEAM_MIRROR 32u
#define COMPOSE_PACK_PROBE_COMPOSE_WHILE 4u // pack-only tag on the scene's post-Step admission probe
// m0aread2's two bits (written as 16 and 32 on its own line) follow probeadmit's, which rcjoin carried first.
#define COMPOSE_FEATURE2_RUNTIME_CONTRIBUTORS 64u
#define COMPOSE_FEATURE2_OPAQUE_READ_TEXELS 128u
// An observer whose plane follows a probe (COMPOSE_OBSERVER_WHEN, the scene blob's `whens`).
#define COMPOSE_FEATURE2_OBSERVER_WHEN 256u
// A REPEAT template in the "down once" mode (COMPOSE_TEMPLATE_REPEAT_ONCE): Omega Flowey's
// knife lattice continues rotating onto the bottom panel. An older composer refuses the pack.
#define COMPOSE_FEATURE2_REPEAT_ONCE 512u
// A declared read whose rows cross the band as two consecutive observer slots, Top then Bottom, each with its own map
// and proof (COMPOSE_OBSERVER_FIRST/SECOND). Its value is 1024, after the two bits of the omega split.
//
#define COMPOSE_FEATURE2_TWO_MAP_READ 1024u
// A lingering row whose copy is taken at the instance's own Step destroy (COMPOSE_EXTEND_LINGER_STEP; for landed
// shots). A composer before it refuses the pack: it would read the row as one taken at Outside Room only.
// 8192: 256 to 4096 are taken (omegasplit 256/512, undynebottom TWO_MAP_READ 1024, entryall ENTRY_BELOW 2048 and
// ENTRY_ROOMS 4096).
#define COMPOSE_FEATURE2_LINGER_STEP 8192u
// A lingering row with the stock motion of its objects (COMPOSE_EXTEND_LINGER_LAW;
// G60/G68's sun bullets turn, speed up and grow every Step, and their copies go on so).
// A composer before it refuses the pack: it would move such a copy on the parabola of its last three Steps. 32768:
// 16384 is LINGER_BELOW.
#define COMPOSE_FEATURE2_LINGER_LAW 32768u
#define COMPOSE_PACK_OPAQUE_ITEM_MAX 64u
// The generic entry's rooms, after the opaque items (or where they would be): uint32_t
// words[COMPOSE_HAZARD_WORDS(roomCount)], bit r of word r / 32: room r is one the (any room, COMPOSE_PACK_ENTRY) row
// may answer. The builder sets a room's bit only when the data's code can make the battle controller there in a player's game
// and its reader scan of the room, with the group unbound (every branch of every group test walked), finds no read
// of the image. At least one bit; none past roomCount. A pack has the bit exactly when it has the generic row, which
// is one stage. A key (R, ENTRY) whose R has no bit is refused: COMPOSE_REFUSE_SOURCE detail 3.
// (Bits 256 and 512 are already assigned, as is 1024 for TWO_MAP_READ, so this bit is 4096
// there, after ENTRY_BELOW.)
#define COMPOSE_FEATURE2_ENTRY_ROOMS 4096u
// (256 is omegasplit's OBSERVER_WHEN, 512 its REPEAT_ONCE, 1024 undynebottom's TWO_MAP_READ: 2048 at rcjoin r15's
// merge.) The pack has the row (COMPOSE_PACK_ANY, COMPOSE_PACK_ENTRY_BELOW) with a blob:
// one stage, no template on COMPOSE_PANEL_TOP (the opener refuses one; the canonical fill's EACH and the identity's
// GAME stay), answered only with the game on the bottom panel (ComposeSettings.gamePanel; else COMPOSE_REFUSE_LAYOUT).
// It is the one composed form that needs the game's panel alone: the other panel stays the port's (its consoles, or
// its backlight off), never drawn or cleared (no piece is made there, the fill's EACH half included, and
// ComposeFrame.panels leaves its bit clear). Its rooms are COMPOSE_FEATURE2_ENTRY_ROOMS's words, which the pack then also has.
#define COMPOSE_FEATURE2_ENTRY_BELOW 2048u
// A lingering row whose copy goes on past PC row 240 (COMPOSE_EXTEND_LINGER_BELOW, "linger": "past_row_240";
// So Sorry's papers fall until they leave the bottom panel). A composer before it refuses the pack: it would
// cut the copy to the rows above PC row 0, where such a copy never is. 16384: LINGER_STEP holds 8192.
#define COMPOSE_FEATURE2_LINGER_BELOW 16384u
#define COMPOSE_FEATURES2_KNOWN (COMPOSE_FEATURE2_OPEN_LIVE | COMPOSE_FEATURE2_PLANE_DX | COMPOSE_FEATURE2_MARGIN | \
                                 COMPOSE_FEATURE2_EXCURSION | COMPOSE_FEATURE2_COMPOSE_WHILE | COMPOSE_FEATURE2_SEAM_MIRROR | \
                                 COMPOSE_FEATURE2_RUNTIME_CONTRIBUTORS | COMPOSE_FEATURE2_OPAQUE_READ_TEXELS | \
                                 COMPOSE_FEATURE2_OBSERVER_WHEN | COMPOSE_FEATURE2_REPEAT_ONCE | COMPOSE_FEATURE2_TWO_MAP_READ | \
                                 COMPOSE_FEATURE2_ENTRY_BELOW | COMPOSE_FEATURE2_ENTRY_ROOMS | COMPOSE_FEATURE2_LINGER_STEP | \
                                 COMPOSE_FEATURE2_LINGER_BELOW | COMPOSE_FEATURE2_LINGER_LAW)

// A fixed row with a native strike continuation: only its stock sprite and filled rectangle can add Top ink.
#define COMPOSE_FEATURE3_NATIVE_STRIKE 0x00000001u
#define COMPOSE_FEATURE3_ENTRY_PROJECT 0x00000002u
// A template whose alpha is a probe's (COMPOSE_CHANNEL_PROBE) and the RAMP probes it reads (the Split Hyper Goner
// SOUL's handoff). A composer before it refuses the pack: it refuses the
// channel and the probe kind as malformed, and the bit as unknown.
#define COMPOSE_FEATURE3_PROBE_ALPHA 0x00000004u
#define COMPOSE_FEATURES3_KNOWN (COMPOSE_FEATURE3_NATIVE_STRIKE | COMPOSE_FEATURE3_ENTRY_PROJECT | COMPOSE_FEATURE3_PROBE_ALPHA)
#define COMPOSE_PACK_FEATURES3_AT 64u
#define COMPOSE_PACK_HEADER_BYTES 68u

// The entrants' Top projection (Mettaton's G80/G81 entry): after
// the generic entry's rooms (or where they would be), uint32_t count (1 to COMPOSE_ENTRY_ROWS_MOST), then that many
// ComposePackEntry rows ascending by (room, group, object), none twice. A row names a scene's directory key and an
// object whose draws' Top copy (the placement's COMPOSE_PIECE_SELF piece on the top panel) the composer moves from
// the game's y to the projected one before the instance rejoins its own path, from the instance's motion as created
// (ComposeOperands.entry*); the Bottom pieces, the landed bit and every other draw are the game's. A composer before
// it refuses the pack (its draws would show the game's own pop-in). A pack without a row has no bit and no count.
// These rows follow the complete CREATE_AT section when present.
#define COMPOSE_ENTRY_ROWS_MOST 64u
enum {
    COMPOSE_ENTRY_A = 1,  // fodder: from first sight, the curve onto the game's y at the hinge's top (look A)
    COMPOSE_ENTRY_A3 = 2, // A''': the sliver, the curve, the last Steps at the game's speed and one hidden Step onto
                          // the game's y before a shot's reach or the first Bottom ink (A'' with no slack; the game's
                          // own when it rejoins by Step 1)
};
enum {
    COMPOSE_ENTRY_EXIT_FIXED = 0, // A3: the last visible y is the hinge's top + exitDy (the box: its ink starts 2 under y)
    COMPOSE_ENTRY_EXIT_HALF = 1,  // A3: ... (the hinge's top - vspeed / 2) + exitDy (exitDy: the origin's y, so the
                                  // next game Step hides the frame too)
};
typedef struct {
    uint16_t room, group;   // the scene's directory key (every stage of it)
    uint16_t object;        // the entrant: an object index (a site object is never one)
    uint8_t mode;           // COMPOSE_ENTRY_*
    uint8_t scope;          // the scene probe whose sampled non-zero value admits the projection in a frame
    uint8_t exit;           // A3: COMPOSE_ENTRY_EXIT_*; A: 0
    uint8_t steps;          // the most Steps from the sliver to the rejoin (A: the curve's), 2 to 250
    uint16_t reserved;      // 0
    float ink;              // A3: room units from y down to the picture's lowest ink, over 0; A: 0
    float reach;            // A3: the least y at which a shot can test the instance (its rectangle's y2 under the
                            // shot's highest top); A: 0
    float exitDy;           // A3: as `exit` says; A: the picture's top extent (its first ink row under y)
} ComposePackEntry; // 24 bytes

typedef struct {
    uint32_t magic, schema, features, size; // schema: COMPOSE_PACK_WORD. size: the whole file
    uint32_t dataSize, gameId;              // the data the names were resolved on (CtrPackKey's fields)
    uint64_t timestamp;
    uint32_t roomCount, objectCount, spriteCount, probeVersion;
    uint32_t sceneCount;
    uint32_t checksum;                      // FNV-1a of the whole file, these four bytes taken as 0
    uint32_t flags;                         // COMPOSE_PACK_*
    uint16_t createCount;                   // the ComposePackCreate rows after the directory
    uint16_t siteCount;                     // the site objects: indices objectCount .. objectCount + siteCount - 1
                                            // (the create rows', then one for each ComposePackCreateAt row, then one
                                            // for each scoped ComposePackDraw row: those stay the last)
} ComposePackHeader; // native view of the unchanged 64-byte prefix; features3 follows on the wire

typedef struct {
    uint16_t room, group; // group COMPOSE_PACK_ANY: the room alone; room COMPOSE_PACK_ANY: COMPOSE_PACK_ENTRY's row
    uint32_t offset;      // from the file's start
    uint32_t size;        // 0: a legacy scene (no "compose" part)
} ComposePackDir; // 12 bytes

static inline uint32_t ComposePack_features3(const ComposePackHeader* h) {
    const uint8_t* p = (const uint8_t*) h + COMPOSE_PACK_FEATURES3_AT;
    return (uint32_t) p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24;
}

static inline const ComposePackDir* ComposePack_directory(const ComposePackHeader* h) {
    return (const ComposePackDir*) ((const uint8_t*) h + COMPOSE_PACK_HEADER_BYTES);
}

// Who created an instance (layout revision 11; compose.h, "Who created an instance"). An instance of `object` that an
// instance of `creator` created draws as the site object `site`: an index past the data's objects, the same in every
// scene of the pack, with a chain of its own where a scene scopes a resolver to that creator ("created_by") and the
// object's chain everywhere else. One row for the declared creator and one for each object that inherits from it;
// where two declared creators of one `object` are kin, an object's row is its nearest's, going up its parents.
// A site object is one object's: every row that names it names the same `object`.
typedef struct {
    uint16_t object, creator;
    uint16_t site;
    uint16_t reserved; // 0
} ComposePackCreate; // 8 bytes

// Which call of an event drew (COMPOSE_FEATURE_DRAW_SITES; compose.h, "Which call of an event drew"). A draw of an
// instance of `object` that the call ending at byte `at` of code entry `code` leads to draws as the site object `site`: with
// a chain of its own where a scene scopes a resolver to that call ("site"), and the object's chain everywhere else.
// One row for each object the declared call can draw for (the object whose event it is, and those that inherit the
// event: a child's row names the child with the parent's code entry). An object with a draw row has no create row.
// The rows of an object are a closed set (COMPOSE_FEATURE_SITE_SET, which every pack with draw rows has): every call
// that can lead to a draw of an instance of it, in every event it runs, its parents' included. A call no scene
// scopes has a row whose `site` is the object itself: it draws as the object, and it is known. A call that is no row
// of an object with rows is COMPOSE_SITE_UNKNOWN (Compose_drawSite). A site object is one scoped row's: the first
// index after the create rows' and the create-at rows' site objects for the first such row, and one more for each next
// (ComposePackHeader.siteCount counts the create rows' site objects, the create-at rows' and these).
typedef struct {
    uint32_t code; // the event's entry in the data's CODE list
    uint32_t at;   // the instruction after the call, bytes from the start of that entry's own bytecode
    uint16_t object;
    uint16_t site;
} ComposePackDraw; // 12 bytes

// Which call created an instance (COMPOSE_PACK_CREATE_AT; compose.h, "Which call created an instance"). An
// instance of `object` made by the call ending at byte `at` of code entry `code` (the running event's own call:
// z_composeevent.h's site, read at the create) draws as the site object `site`, with a chain of its own where a scene
// scopes a resolver to that call ("created_at"), and as its object everywhere else. The call is an instance_create of
// `object` itself in an object's event (the builder checks the code). Rows ascend by (object, code, at), each call
// once; the site objects follow the create rows' ones, one a row in the rows' order, before the draw rows'. An object
// with draw rows has no such row (one index kept with an instance). A create row of the same object is another
// creator's: an instance made by a row's call takes the row's site (Compose_siteObjectAt asks the call first), and the
// builder refuses a create row whose creator is the one whose event holds the call.
// `flags`: COMPOSE_CREATE_AT_CAPTION for a free-standing caption's writer (the port's caption probes read those
// instances: compose_port_probes.h); no other bit.
#define COMPOSE_CREATE_AT_CAPTION 1u
typedef struct {
    uint32_t code;
    uint32_t at;
    uint16_t object;
    uint16_t site;
    uint16_t flags;
    uint16_t reserved; // 0
} ComposePackCreateAt; // 16 bytes

// How far an object draws past its sprite's box (COMPOSE_FEATURE_DRAWN_EXTENTS; compose.h, "Drawn extents"): room
// units, from the declarations' "drawn_extents", each 0 to COMPOSE_EXTENT_MOST. One row an object, ascending by
// object, at least one row.
#define COMPOSE_EXTENT_MOST 1024u
typedef struct {
    uint16_t object;
    uint16_t left, right, below;
} ComposePackExtent; // 8 bytes

enum {
    COMPOSE_SCENE_SPLIT = 1,    // the legacy "split": false gives route ORIGINAL
    COMPOSE_SCENE_CONFLICT = 2, // observer `conflict` cannot be answered from its one map: refused at admission
    COMPOSE_SCENE_UNIFORM = 4,  // every draw of the scene is under one fixed sampling map
    COMPOSE_SCENE_TALL = 8,     // arena space "tall" (else "layer")
    COMPOSE_SCENE_BOUNDED = 16, // the builder found no read of the image the scene's code can reach outside its
                                // declared observers (or a declared witness says so): only then can a caller's
                                // readsBounded bound the interval's reads. Clear: reads may come from anywhere.
    COMPOSE_SCENE_TOUCH_WHOLE = 32, // "touch_whole" (layout revision 16; compose.h, "The stylus's whole place"):
                                // with the stylus on, the whole game on the bottom panel (always, or while the
                                // ext's touchWhile probe holds)
    COMPOSE_SCENE_PLANE_DX = 64, // int16_t dx[templateCount] after objects, padded to 4 bytes before ext
    COMPOSE_SCENE_MARGIN = 128, // chains[0]: band placement. Two words immediately before each chain header:
                               // offering rows (low byte), rows shadowing later selectors (high byte), then rows
                               // explicitly clipped at row zero. Bit count denotes the default in each low byte.
};
#define COMPOSE_SCENE_FLAGS 255u

typedef struct {
    uint16_t room, group;
    uint8_t flags, mode, band, conflict;
    int16_t topRow, line, seam, lift; // lift: the arena's rows when liftProbe is COMPOSE_PACK_NONE
    uint8_t liftProbe, endProbe, defaultPlacement, defaultObservers;
    uint8_t probeCount, observerCount, templateCount, placementCount;
    uint8_t twoCount, rowCount;
    uint16_t resolverCount;
    uint16_t chainCount, objCount;
    uint16_t setCount;
    uint8_t touch;    // the plane a bottom-panel touch is read through: COMPOSE_PACK_NONE the arena's (layer: the
                      // lifted rows [0, seam - lift) and the HUD's rows from the seam down in place; tall: the
                      // lifted rows [0, seam) and the same); COMPOSE_TOUCH_OFF none; else a template (one
                      // translated piece on the bottom panel)
    uint8_t stage;    // 0, 1, ...: this blob's place among the room and group's stages (the stage after takes over
                      // on the frame this one's end probe is seen)
    uint32_t ext;     // the ComposePackExt's offset from the blob's start, or 0: no phases, no value probes
    uint32_t play;    // the play change the scene is made for (layout revision 14): the number of an entry of the
                      // game's play file, or 0: PC's play. Never COMPOSE_PLAY_NO_VALUE, and not 0 only in a split
                      // scene (a play change is a Split fight's: one group's, or a room's own scene)
} ComposePackScene; // 44 bytes
#define COMPOSE_PLAY_NO_VALUE 0xFFFFFFFFu
#define COMPOSE_TOUCH_OFF 0xFEu

typedef struct {
    uint8_t kind, anchor; // COMPOSE_PROBE_*; INSTANCE: COMPOSE_ANCHOR_*. COUNT: COMPOSE_COUNT_ANY or 0. ROWS:
                          // COMPOSE_ROWS_TRACK or 0
    uint16_t object;      // INSTANCE, VAR: the object. COUNT: its set's index in sets. PRESS: who takes the press.
    char name[24];        // GLOBAL: the game global's name. VAR: the instance variable's. NAMED: the port's name
    uint8_t prevProbe, speedProbe; // LATCHED: the INSTANCE probes it reads. SET: prevProbe is the probe it tests
    uint8_t steps, latched;        // LATCHED: value = prev + (float) steps * speed; its index in ComposeLatch.value
                                   // SET: 1 when the tested probe equals one of numbers[steps .. steps + latched)
                                   // PRESS: `latched` is its COMPOSE_PRESS_* and `steps` the key or the control's
                                   // index. speedProbe 1: it counts only while the VAR probe prevProbe (the same
                                   // object's, a slot before it) equals atLeast; else 0
    float atLeast;                 // LATCHED: latches on the first frame speed >= atLeast
    uint8_t sample;       // @36 COMPOSE_SAMPLE_* (compose.h). END on a sampled kind: read after the Draw. On a
                          // worked kind (GLATCH, SET, COND): worked out over those reads, by Compose_endFrame
    uint8_t indexProbe;   // @37 GLOBAL, VAR: the element is the one whose index an earlier sampled probe holds
                          // (COMPOSE_PACK_NONE: `index` says)
    uint16_t first;       // @38 GLATCH, COND, ROWS: tests[first .. first + steps) are its own (its `run`)
    int32_t index;        // @40 GLOBAL, VAR, INSTANCE alarm: the array element; COMPOSE_INDEX_NONE: no array
    // GLATCH: rules[prevProbe .. prevProbe + speedProbe) are its own. Its bit of ComposeLatch.glatch is its slot.
    // COND:   its value is its run's last test: numbers[latched] when it holds and numbers[latched + 1] when not
    //         (latched COMPOSE_PACK_NONE: 1 and 0).
    // ROWS:   whole rows from one vertical probe (prevProbe; speedProbe COMPOSE_PACK_NONE) or the middle of two.
    //         numbers[latched ..] are COMPOSE_ROWS_NUMBERS numbers: less, top, least, under, most, missing, veto
    //         (under, most, missing and veto whole rows: a pack with a fraction in one is refused).
    //         c = (the row - top) / cy - less, the row against the room row `top` (`steps` bit 7 set: against the
    //         frame's view instead); its value is `veto` while its run's last test holds (a run of no test: never;
    //         sampled or not), else `missing` while a probe is not sampled, `under` when c is under `least` (or no number), `most`
    //         when c is `most` or more, else c rounded to the nearest row, a half up. The run's length is `steps`
    //         without bits 6 and 7 (63 tests at most). `steps` bit 6 set (COMPOSE_ROWS_LAST; one such probe a scene):
    //         while a probe is not sampled its value is the one it last had with every probe sampled or under
    //         the veto (ComposeLatch.rows), and `missing` only before the first such frame of the interval.
    // RAMP:   (COMPOSE_FEATURE3_PROBE_ALPHA) a fraction of the way from numbers[latched] to numbers[latched + 1] that
    //         the probe prevProbe (a slot before it, sampled with the frame) is: (v - from) / (to - from), held in
    //         [0, 1]; no value while prevProbe has none. `from` and `to`, as binary32, differ, and they and their
    //         difference are finite; anchor, speedProbe, steps, indexProbe (COMPOSE_PACK_NONE), first (the run's
    //         place, no test of its own) and sample (0) are the empty run's. A template on COMPOSE_CHANNEL_PROBE
    //         takes its alpha from it, and every ramp has one that does.
    // ROWS with `anchor` COMPOSE_ROWS_TRACK (a pack with COMPOSE_FEATURE_TRACK; it is the scene's COMPOSE_ROWS_LAST
    //         probe): a lift that follows its box at a rate. Its value is the lift it is at (ComposeLatch.rows;
    //         `missing` before its first Step), and it moves once a Step of the game (not on a held frame), and only
    //         on a Step with its probes sampled: a box that is not there leaves the lift where it is, whatever
    //         else holds. COMPOSE_TRACK_NUMBERS numbers follow the seven: rise, fall, cap, snap (whole rows). Four tests of its
    //         run are named in the bytes of `index`, low byte first: cap, whole, hold, snap; its veto is the test
    //         `indexProbe` (each COMPOSE_PACK_NONE: never holds; the run's last test is nothing special here).
    //         The Step, with `now` the lift and `want` the rows as above (`veto` while the veto holds):
    //           while cap holds, a want over `cap` is `cap`;  d = want - now;
    //           the first Step: d is 0, but a d under 0 while whole holds (the lift it was handed stays until
    //           the attack);  later Steps: d is `rise` at most, and -`fall` at least unless whole holds;
    //           a d over 0 while hold holds is 0;  now = snap holds ? `snap` : now + d.
    //         (whole does not stop a rise by itself: a pack that wants none in an attack has the attack in hold.)
} ComposePackProbe; // 44 bytes
#define COMPOSE_INDEX_NONE (-1)
#define COMPOSE_ROWS_NUMBERS 7u
#define COMPOSE_ROWS_VIEW 0x80u
#define COMPOSE_ROWS_LAST 0x40u
#define COMPOSE_ROWS_RUN 0x3Fu
#define COMPOSE_ROWS_TRACK 1u    // ComposePackProbe.anchor of a ROWS probe
#define COMPOSE_TRACK_NUMBERS 4u // rise, fall, cap, snap: after the COMPOSE_ROWS_NUMBERS
#define COMPOSE_TRACK_ROWS 16384 // every row a track's numbers name is within this, either way
// ComposePackProbe.anchor of a COUNT probe: the pack reads it only as "is any of them live" (a test that it is not
// 0, and nothing else). A sampler may stop at the first live instance and give 1; one that counts them all gives
// the same frames.
#define COMPOSE_COUNT_ANY 1u

// A row that depends on the frame: the least of `base` and floor((probe - viewY) / cy) for each sampled probe,
// never under 0. A probe with no value this frame is left out.
typedef struct {
    int16_t base;
    uint8_t probe[3]; // COMPOSE_PACK_NONE: unused
    uint8_t least;    // the row is never under this (0 before schema 4)
    uint8_t reserved[2];
} ComposePackRow; // 8 bytes

// A template's panel: COMPOSE_PANEL_*, or one of these.
#define COMPOSE_TEMPLATE_EACH 0xFEu // one piece on every panel the game owns this frame (the fill)
#define COMPOSE_TEMPLATE_GAME 0xFFu // the panel that holds the game when it is not split (the identity)
enum {
    COMPOSE_TEMPLATE_ROWS = 1,       // the clip is rows [y0, y1) of the panel inside its game rectangle (else all of it)
    COMPOSE_TEMPLATE_ROWS_PROBE = 2, // those rows move with dyProbe too
    COMPOSE_TEMPLATE_CUT = 4,        // only PC rows [cut0, cut1) of the call show: panel rows cut + the piece's offset
    // The one-panel place (ComposePackExt.sideProbe; compose.h, "The one-panel place"):
    COMPOSE_TEMPLATE_RIDE = 8,       // the piece rides with the frame: its offset is less the frame's ride rows
    COMPOSE_TEMPLATE_TOP_ONLY = 16,  // a piece of the frame on the top panel: there only in a frame that rides
    COMPOSE_TEMPLATE_NOT_TOP = 32,   // a piece of the frame on the bottom panel: not there in a frame that rides
    COMPOSE_TEMPLATE_AFTER = 64,     // its clip gives up the rows the placement's earlier pieces (TRANSLATE, at
                                     // alpha 255) hold on its panel this frame, from the end of it they are at
    COMPOSE_TEMPLATE_PROBE_LESS = 128, // the offset is less dyProbe's rows, not plus (with ROWS_PROBE its rows move
                                       // so too): a fixed place that takes the view's offset as the band does, from
                                       // a ROWS probe against the view (layout revision 15)
};
typedef struct {
    uint8_t panel, op, geom, flags;
    int16_t dy0;          // panel row = PC row + dy0 + dyLift * lift + dyHinge * hinge rows + probe rows (less them: PROBE_LESS)
    int8_t dyLift, dyHinge;
    uint8_t dyProbe;
    uint8_t cut0Row, cut1Row; // an index into rows, or COMPOSE_PACK_NONE: the number in cut0, cut1
    uint8_t channel;      // COMPOSE_CHANNEL_*: whose alpha the piece takes (0: none, always whole)
    int16_t y0, y1;       // clip rows: y0 + y0Lift * lift, y1 + y1Lift * lift
    int8_t y0Lift, y1Lift;
    int16_t cut0, cut1;   // PC rows; COMPOSE_CUT_OPEN_LOW, COMPOSE_CUT_OPEN_HIGH: no limit on that side
    uint16_t flags2;      // COMPOSE_TEMPLATE_PANEL_WIDE, COMPOSE_TEMPLATE_REPEAT | P << 8 (| REPEAT_ONCE | REPEAT_P8),
                          // COMPOSE_TEMPLATE_OPEN_LIVE, or 0
} ComposePackTemplate; // 24 bytes
// ComposePackTemplate.flags2 (layout revision 17 (d), COMPOSE_FEATURE_PANEL_WIDE; for the plusbomb:
// its horizontal line runs edge to edge on the screen where it explodes): the piece's clip is its panel's whole width,
// x 0 to 400 on the top panel and 0 to 320 on the bottom (where that is the game rectangle: no change), its rows as
// they would be. The game's draws past PC's x 0 and 320 show beside the game rectangle on the top panel. Of a
// translated piece of a named panel only, never an AFTER piece or one of the group target's. Its clip is its own, so
// a placement with such a piece has the one clip its batch key needs.
#define COMPOSE_TEMPLATE_PANEL_WIDE 1u
// ComposePackTemplate.flags2 (COMPOSE_FEATURE2_OPEN_LIVE): a top-panel piece the bottom_edge
// "as_is" opened above PC row 0 whose cut ends at a live row (cut1Row): in a frame where that row is PC row 0 or above
// it has no row from PC row 0 on, so its rows above PC row 0 would show alone, and it shows nothing (as the piece cut
// at PC row 0 shows nothing then); in the others it shows from its rows' first. The word alone, on a translated piece
// of the top panel with ROWS and a CUT at a live last row.
#define COMPOSE_TEMPLATE_OPEN_LIVE 4u
// An uncut piece of either panel on a guarded full-height scene: the Bottom's ("seam_mirror") or the Top's
// ("seam_mirror_top", the room's Game screen Bottom form). In native coordinates it maps y to dy0 - y.
#define COMPOSE_TEMPLATE_SEAM_MIRROR 8u
// ComposePackTemplate.flags2 (rev 19, COMPOSE_FEATURE_REPEAT): the piece repeats its call at a period of P PC rows,
// P = COMPOSE_REPEAT_PERIOD(flags2) (COMPOSE_REPEAT_LEAST .. 255; bits 2-7 are 0, and it is never with PANEL_WIDE). On
// its panel the call is drawn at the piece's offset showing only its PC rows [-P, 240 + P), and again at offset - kP
// (k = 1, 2, ...) showing only its rows [-P, 0) and at offset + kP showing only its rows [240, 240 + P), each copy while
// it meets the piece's clip (compose.h, Compose_repeatCopies). The copies are disjoint: one call still blends each pixel
// once. Of a translated piece of a named panel only, with no CUT, AFTER, RIDE, ROWS_PROBE or PROBE_LESS flag, no probe
// (dyProbe COMPOSE_PACK_NONE) and no channel.
#define COMPOSE_TEMPLATE_REPEAT 2u
// The "down once" mode of a REPEAT template (COMPOSE_FEATURE2_REPEAT_ONCE): flags2 is
// REPEAT | REPEAT_ONCE, with REPEAT_P8 the period's ninth bit (P = COMPOSE_REPEAT_LEAST .. COMPOSE_REPEAT_ONCE_MOST),
// bits 2, 3, 6 and 7 0. Of a bottom-panel piece only, under the REPEAT template's rules besides. The call is drawn at
// the piece's offset showing only its PC rows from 240 on, and once at offset + P showing only its rows
// [240 - P, 480 + H - P), H the display's hinge rows (the bottom band's last row, 480 + H, one period down), when its
// rows span at most P (a taller call has no copy: two of its rows would land on one panel row). A panel row's base row
// and copy row are P apart, never both in the call: the call blends a pixel at most once.
#define COMPOSE_TEMPLATE_REPEAT_ONCE 16u
#define COMPOSE_TEMPLATE_REPEAT_P8 32u
#define COMPOSE_REPEAT_PERIOD(flags2) (((uint32_t) (flags2) >> 8) | (((uint32_t) (flags2) & COMPOSE_TEMPLATE_REPEAT_P8) << 3))
#define COMPOSE_REPEAT_LEAST 8u // the least period (a panel's 240 rows then take at most 32 copies: COMPOSE_REPEAT_MOST)
#define COMPOSE_REPEAT_ONCE_MOST 511u // the most a "down once" period can be (nine bits)
// A copy's index k (ComposeRepeatCopy.k) is a signed byte where the records keep it (m0arec2's PLACE5R), and the
// copies' loops count k past the copies the clip hides. So a repeat's reach -- the most rows its piece's offset can be
// from panel row zero, over every lift (COMPOSE_LIFT_ROWS either way) and hinge (0 to COMPOSE_REPEAT_HINGE_MOST
// rows on either panel), including the lift added during a one-panel glide -- and a panel of rows more stay within
// COMPOSE_REPEAT_INDEX_MOST periods: then |k| < COMPOSE_REPEAT_INDEX_MOST. The builder's planes (480 rows either way)
// and its stream pieces (640) are inside it at every period; the composer refuses a pack past it (compose.c sceneOk).
#define COMPOSE_REPEAT_INDEX_MOST 127
#define COMPOSE_REPEAT_HINGE_MOST 160 // the capabilities' hingeRows bound (Compose_admit)
enum {
    COMPOSE_CHANNEL_REST = 1,   // the enemy plane's copy where it rests
    COMPOSE_CHANNEL_LANDED = 2, // its copy at the landed place
    COMPOSE_CHANNEL_MASK = 3,
    COMPOSE_CHANNEL_GROUP = 4,  // while the copy fades its draws go through the group target (else each draw is
                                // scaled by the alpha: overlapping parts show through each other)
    // and, on no alpha channel, a hazard's copies (compose.h, "The top copy of a hazard"):
    COMPOSE_CHANNEL_GATED = 8,  // its top-panel copy: a draw gets it only once the drawing instance has landed
    COMPOSE_CHANNEL_LANDS = 16, // its bottom-panel copy: a draw that keeps it has landed. In a placement every
                                // LANDS template comes before every GATED one. Both (rev 17): a top-panel piece that
                                // is its own landing piece (compose.h COMPOSE_PIECE_SELF), never with CHANNEL_GROUP
    // COMPOSE_CHANNEL_MASK whole (COMPOSE_FEATURE3_PROBE_ALPHA): the piece's alpha is a RAMP probe's value this frame
    // (255 times it, the nearest whole number, a half up; 255 while the probe has no value: a missing sample never
    // hides a draw), the scene's k-th RAMP
    // probe in slot order, k = COMPOSE_CHANNEL_RAMP(channel). Bits 2-4 are 0 (no group target, no hazard copy), and
    // the template is a translated piece of a named panel. At 255 it is an ordinary piece, at 0 none, between a
    // piece whose alpha scales the draw's own (as a `per_draw` plane's). The frame's table holds it, so every reader
    // of the frame's pieces (the cameras, Neon-X, the recorder) sees the alpha a frame has.
    COMPOSE_CHANNEL_PROBE = 3,
};
#define COMPOSE_CHANNEL_RAMP(channel) ((uint32_t) (channel) >> 5)
#define COMPOSE_CHANNEL_RAMPS 8u // the RAMP probes a scene's templates can name (k: three bits)
#define COMPOSE_CUT_OPEN_LOW (-32768)
#define COMPOSE_CUT_OPEN_HIGH 32767

// A placement names each template at most once, and a FILL template only alone: no pixel of a panel gets one call
// twice through one map.
// `stay`: the placement a draw takes in this one's place when its bounds hold the whole view (compose.h, "Exact
// forms": full view), or 0. A lifted "layer" arena moves each draw whole; a full-view draw (a fade, a flash) is not
// moved, so it covers the HUD's rows too. The stay placement has no stay of its own; placements 0 and 1 have none.
typedef struct {
    uint16_t first; // templates[first .. first + count)
    uint8_t count, stay;
} ComposePackPlacement; // 4 bytes

enum {
    COMPOSE_KIND_FIXED = 0, COMPOSE_KIND_INSTANCE_ROW = 1, COMPOSE_KIND_CALL_BOUNDS = 2, COMPOSE_KIND_COVER = 3,
    COMPOSE_KIND_TWO_ENDPOINT = 4, COMPOSE_KIND_PIECES = 5, COMPOSE_KINDS = 6,
};
enum {
    COMPOSE_RESOLVER_SPRITE = 1,   // only draws of the key's sprite (`mask` has its sixteen bits)
    COMPOSE_RESOLVER_WHEN = 2,     // only while probe whenProbe is nonzero
    COMPOSE_RESOLVER_WHEN_NOT = 4, // ... is zero
    COMPOSE_RESOLVER_CALL = 8,     // only calls of the key's kind (`mask` has its eight bits)
    COMPOSE_RESOLVER_STRADDLE = 16, // CALL_BOUNDS: the straddle test is made (place[3] answers it, "next" included)
    COMPOSE_RESOLVER_NODE = 32,     // only while predicate node whenProbe holds (a `when`, a `phase` list, or both)
    COMPOSE_RESOLVER_AT_LINE = 64,  // `at` is the scene's line this frame (ComposePackExt.lineRow), not a number
    COMPOSE_RESOLVER_PAST_LINE = 128, // ... and so is `past`
};
#define COMPOSE_RESOLVER_FLAGS 255u
#define COMPOSE_EVENT_ANY 0xFFu
// place[]: FIXED, PIECES [0]; INSTANCE_ROW and COVER [0] then, [1] else; CALL_BOUNDS [0] then, [1] else, [2] unknown,
// [3] straddle (read only with COMPOSE_RESOLVER_STRADDLE); TWO_ENDPOINT [0] before. COMPOSE_PACK_NONE: the draw goes
// on to the object's next resolver.
//
// Which draws a row is for is one comparison. A draw has a key: its site's event in bits 0-7, its call in bits 8-15
// and its sprite in bits 16-31 (0xFFFF: no sprite, or an index past 0xFFFE, which no row can name). The row is for
// the draw when (the draw's key ^ key) & mask is 0. The builder writes both words, so nothing is decoded for a draw:
//   mask bits 0-7    0xFF: only draws of the key's event (a COMPOSE_EVENT_*). 0: of any event
//   mask bits 8-15   0xFF: only calls of the key's kind (a COMPOSE_CALL_*); with COMPOSE_RESOLVER_CALL, 0 without
//   mask bits 16-31  0xFFFF: only draws of the key's sprite (0 to 0xFFFE); with COMPOSE_RESOLVER_SPRITE, 0 without
// A key bit outside the mask is 0. `known` is the bounds a call may give to count as known: bit n for
// COMPOSE_BOUNDS_ n. One bit for a row that takes one convention, COMPOSE_KNOWN_ANY (every convention's bit, never
// UNKNOWN's) for a row that takes any.
#define COMPOSE_KEY_EVENT 0xFFu
#define COMPOSE_KEY_CALL 0xFF00u
#define COMPOSE_KEY_SPRITE 0xFFFF0000u
#define COMPOSE_KEY_NO_SPRITE 0xFFFFu
#define COMPOSE_KNOWN_ANY 0x0Eu
typedef struct {
    uint32_t key, mask;
    uint8_t kind, flags, whenProbe, known;
    uint8_t place[4];
    uint8_t at, past; // native rows from the view's top. TWO_ENDPOINT: `at` is a COMPOSE_TWO_TOP_*, `past` its chain:
                      // how many of the game's draws it spaces evenly from `from` to `to` (0: none; compose.c resolveTwo)
    uint8_t two;      // TWO_ENDPOINT: its index among the scene's. FIXED: COMPOSE_FIXED_* draw action.
    uint8_t extend;   // COMPOSE_EXTEND_*: what the backend adds to the call's own geometry (Compose_caseExtend);
                      // bit 7 (COMPOSE_EXTEND_LINGER): an instance whose draws this row places keeps a lingering copy
                      // (compose.h, "A destroyed hazard's lingering copy"). Never on a TWO_ENDPOINT row.
                      // bit 6 (COMPOSE_EXTEND_RETAIN): the caller keeps this row's last draw for a named fill
                      // (COMPOSE_RETAIN_* below). A reader without the bit refuses the scene (its extend test).
                      // bit 5 (COMPOSE_EXTEND_LINGER_STEP, with bit 7 only): the copy is also taken at the instance's
                      // own Step destroy ("linger": "at_step"; COMPOSE_FEATURE2_LINGER_STEP).
                      // bit 4 (COMPOSE_EXTEND_LINGER_BELOW, with bit 7 only, never bit 5): the copy goes on past PC
                      // row 240 on the bottom panel ("linger": "past_row_240"; COMPOSE_FEATURE2_LINGER_BELOW).
    float slack;      // COVER, room units
    uint8_t fromProbe, toProbe, fromTemplate, toTemplate; // TWO_ENDPOINT. On an excursion row fromProbe is NONE,
                                                         // toProbe names a resolver with the same selectors and open placements.
                                                         // On a RETAIN row fromProbe is the form, toProbe the fill's row.
                                                         // FIXED/NATIVE_STRIKE: fromTemplate/toTemplate are its own sprite
                                                         // index, low then high byte; the placement is still stock Bottom.
    uint16_t texelsW, texelsH; // COVER with COMPOSE_RESOLVER_SPRITE, `then` a fill: how that sprite takes the fill
                               // (compose.h, "A sprite as a fill"). 0, 0: it never does. COMPOSE_TEXELS_ANY twice:
                               // its every frame is one colour, the builder read the texels. Else its frame's box in
                               // texels: the view must lie inside one texel. TWO_ENDPOINT with a chain (`past`): its
                               // draw's length along the chain (1 to 240) and the game's own offset along it (0 to 240),
                               // native px (resolveTwo). 0, 0 on every other row.
} ComposePackResolver; // 32 bytes
#define COMPOSE_TEXELS_ANY 0xFFFFu
enum { COMPOSE_FIXED_PLAIN = 0, COMPOSE_FIXED_NATIVE_STRIKE = 1 };
// TWO_ENDPOINT, `at`: when a draw's own top-panel piece shows. LANDED is a hazard's ("The top copy of a hazard"):
// the two pieces are a LANDS and a GATED one, as a table placement's are. NEVER: the draw has its bottom piece only.
// PC_ROWS is an effect's: both pieces as ALWAYS has them, each cut to the PC rows the game shows, [0, 240) at the
// piece's own offset (a panel row is in when its centre is); a piece that is left no row is not made.
enum { COMPOSE_TWO_TOP_ALWAYS = 0, COMPOSE_TWO_TOP_LANDED = 1, COMPOSE_TWO_TOP_NEVER = 2, COMPOSE_TWO_PC_ROWS = 3 };
enum { COMPOSE_EXTEND_NONE = 0, COMPOSE_EXTEND_REFLECT = 1, COMPOSE_EXTEND_PANEL_BOTTOM = 2, COMPOSE_EXTEND_MIRROR_LEFT = 3, COMPOSE_EXTENDS = 4 };
#define COMPOSE_EXTEND_LINGER 0x80u
// A row's last draw kept for a named fill (one standard row, no feature bit). The row is FIXED and extends nothing
// else; fromProbe is the form, toProbe the index of the scene's COVER row whose `then` is the fill placement, the
// fill the kept draw goes under. The composer answers the row's draws as any FIXED row's; the form is the caller's
// (Compose_caseRetain): COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL, the last draw of the row whose piece was drawn, drawn
// again (with the row's own answer) just before the named fill's pieces on the Steps after the row's own draws stop,
// until the fill is opaque or COMPOSE_RETAIN_STEPS executed Steps have passed.
#define COMPOSE_EXTEND_RETAIN 0x40u
// A lingering row ("linger": "at_step") whose copy is also taken at the instance's own Step destroy above PC row 0
// (Compose_lingersAtStep). Always with COMPOSE_EXTEND_LINGER, in a pack with COMPOSE_FEATURE2_LINGER_STEP; a composer
// before it refuses the scene by its extend test (the bit was a geometry mode's) and the pack by the feature.
#define COMPOSE_EXTEND_LINGER_STEP 0x20u
// A lingering row ("linger": "past_row_240") whose copy is of an instance the game destroys in its own Outside Room
// event as it leaves the room through its bottom edge (PC row 240): the copy goes on, at its declared motion, through
// the same pieces a live draw of it gets, whole (no row of its picture is cut at PC row 240, so the hand-off from the
// last live draw has no gap and no cut), on the bottom panel only, until nothing of it is on that panel. A copy whose
// picture does not reach past PC row 240 shows nothing and is over (it never waits). The builder writes it always with
// COMPOSE_EXTEND_LINGER and never with COMPOSE_EXTEND_LINGER_STEP, in a pack with COMPOSE_FEATURE2_LINGER_BELOW (the
// release RomFS check refuses any other form); a composer before it refuses the scene by its extend test (the bit was a
// geometry mode's) and the pack by the feature. This composer reads it only in that form (lingerDraw); in any other
// mix it changes nothing (no copy without the copy bit; beside the Step take's, a "to_panel_edge" copy).
#define COMPOSE_EXTEND_LINGER_BELOW 0x10u
// A lingering row whose copies move by the stock motion of its objects (COMPOSE_FEATURE2_LINGER_LAW; "linger_law": the
// builder reads it from each object's own Create and Step code, compose_pack.py Scene._linger_law). Always with
// COMPOSE_EXTEND_LINGER and never with COMPOSE_EXTEND_LINGER_STEP or COMPOSE_EXTEND_LINGER_BELOW (a scene with such a
// row is refused: compose.c riserSceneOk), on a row whose fromProbe is no excursion's (not COMPOSE_PACK_NONE); toProbe
// is the index of the law's COMPOSE_LAW_NUMBERS numbers in the scene's numbers: the cosine and the sine of the turn a
// Step (degrees of `direction`, the game's sign), the speed a Step adds to a moving copy (-friction), and what a Step
// adds to each scale (compose.h, "How a copy moves"). A composer before it refuses the scene by its extend test (the
// bit was a geometry mode's) and the pack by the feature.
// The feature requires a row on an object's chain; a chain containing a law may contain no other lingering row.
#define COMPOSE_EXTEND_LINGER_LAW 0x08u
#define COMPOSE_LAW_NUMBERS 4u
#define COMPOSE_EXTEND_GEOMETRY 0x07u // the bits that are an extend mode (COMPOSE_EXTEND_NONE to COMPOSE_EXTENDS - 1)
// Every bit a resolver's extend may have; a scene with any other is refused (compose.c riserSceneOk).
#define COMPOSE_EXTEND_KNOWN (COMPOSE_EXTEND_LINGER | COMPOSE_EXTEND_RETAIN | COMPOSE_EXTEND_LINGER_STEP | \
                              COMPOSE_EXTEND_LINGER_BELOW | COMPOSE_EXTEND_LINGER_LAW | COMPOSE_EXTEND_GEOMETRY)
enum { COMPOSE_RETAIN_LAST_DRAW_UNDER_FILL = 1, COMPOSE_RETAIN_FORMS = 2 };
#define COMPOSE_RETAIN_STEPS 4u

// COMPOSE_OBSERVER_NO_DEFAULT (only with COMPOSE_OBSERVER_WHEN): the builder proved
// each state of the probe without the scene's default, because the data shows no draw of no instance in the scene
// (tools/layout/compose_code.py no_instance_draws). A draw of COMPOSE_NO_OBJECT resolved in the interval all the same
// takes the default with no proof for this read: the composer marks the observer unknown (the read refuses until the
// next clear) and the caller says it (ComposeResolved.observerUnknown).
// COMPOSE_OBSERVER_STEP (the declaration's "read_at": "step"): the reader's
// capture runs outside the room draw (a Create made at Step time, a Step event; the builder checks it against the
// census of the reader's events, tools/layout/compose_code.py read_times), so on PC it finds the image the last Draw
// left. The composer answers its read as any other observer's; the port keeps that last image of the panel the read
// is through for it (Compose_stepPanels, Compose_observerAtStep).
enum { COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS = 1, COMPOSE_OBSERVER_WHEN = 2, COMPOSE_OBSERVER_NO_DEFAULT = 4, COMPOSE_OBSERVER_STEP = 8 };
// COMPOSE_OBSERVER_FIRST / COMPOSE_OBSERVER_SECOND (COMPOSE_FEATURE2_TWO_MAP_READ): a two-map reader
// occupies two consecutive slots with separate draw histories, in PC row order; a slot of a pair carries no other flag.
// (2 and 4 on its own line; 16 and 32 come after the flags above.)
enum { COMPOSE_OBSERVER_FIRST = 16, COMPOSE_OBSERVER_SECOND = 32 };

typedef struct {
    uint16_t reader;  // the reading object's index (for the trace)
    uint8_t template; // the one piece whose map answers the read: a fixed offset (no probe, no hinge term, no cut), or
                      // in a scene with a lift probe one that moves with the lift alone, its rows' lift terms its
                      // offset's (COMPOSE_FEATURE_MOVING_READ)
    uint8_t flags;    // COMPOSE_OBSERVER_RUNTIME_CONTRIBUTORS for an opted-in lift-only observer (its offset's and its
                      // rows' lift terms alike: moving with a lift probe, or fixed under a constant lift);
                      // COMPOSE_OBSERVER_WHEN for one whose plane follows a probe (its row of `whens`), with
                      // COMPOSE_OBSERVER_NO_DEFAULT; COMPOSE_OBSERVER_STEP for one whose read runs outside the room draw;
                      // COMPOSE_OBSERVER_FIRST or COMPOSE_OBSERVER_SECOND, alone, for one part of a paired read
    int16_t row0, row1; // the PC rows [row0, row1) the observer reads
} ComposePackObserver; // 8 bytes

// The plane a COMPOSE_OBSERVER_WHEN observer reads through while a probe holds (COMPOSE_FEATURE2_OBSERVER_WHEN;
// used for Omega Flowey's death capture on the bottom panel with the stylus on). In a frame where `probe`
// (a NAMED probe the port samples every frame) is not 0, the read is through `template`, else through the observer's
// own: the test a COMPOSE_RESOLVER_WHEN row makes of the same frame's value, so the observer and its contributors'
// rows change on one frame. Both pieces have a fixed offset (no probe or hinge term, no cut, not moved by a lift
// probe) and show the observer's rows; the observer takes no runtime contributors. The builder proves each state of
// the probe apart: in each, every placement a contributor can get has that state's piece as its one map on the read's
// rows. One row per observer; an observer without the flag has probe and template COMPOSE_PACK_NONE.
typedef struct {
    uint8_t probe, template;
    uint16_t reserved; // 0
} ComposePackObserverWhen; // 4 bytes

typedef struct {
    uint16_t object, chain; // chain: an index into chains
} ComposePackObject; // 4 bytes

// ===[ Schema 4: phases, predicates, value probes, holds ]===

typedef struct {
    uint8_t phaseCount, nodeCount, ruleCount, holdCount;
    uint8_t numberCount;
    uint8_t lineRow;        // an index into rows: the scene's line this frame; COMPOSE_PACK_NONE: no live line
    uint8_t liftRow;        // an index into rows: the arena's lift is that row less liftGap; COMPOSE_PACK_NONE: the
                            // scene's lift or liftProbe
    int8_t liftGap;
    uint8_t edgeProbe;      // the probe an EDGE phase follows (one a scene); COMPOSE_PACK_NONE
    uint8_t groupPlacement; // the placement that is the group plane's whole copies; COMPOSE_PACK_NONE: no group plane
    int16_t landedLift;     // the arena's lift at the landed place, native rows
    uint8_t sideProbe;      // the one-panel place's panel: a NAMED probe, not 0 for the bottom panel and 0 for the
                            // top one, read as a SIDE phase is entered; COMPOSE_PACK_NONE: the scene has no such place
    uint8_t testCount;      // the tests of the worked-out probes, after the numbers
    uint8_t touchWhile;     // a COMPOSE_SCENE_TOUCH_WHOLE scene's `while`: the probe whose truth makes a frame the
                            // stylus's whole place, or COMPOSE_PACK_NONE for every frame. 0 in a scene without the
                            // flag (layout revision 16: it was reserved)
    uint8_t whileOnly;      // COMPOSE_EXT_WHILE_ONLY: the block is there for touchWhile alone (a `while` that names
                            // a probe no other part of the scene needs a block for). Every other field is then the
                            // empty block's (one rest phase as the builder writes it, no node, rule, hold, number or
                            // test, no line, lift row, edge, group plane or side) and the composer reads none of
                            // it: the scene steps as one without a block, stylus on or off.
                            // Else 0 (layout revision 15: it was reserved; the rows that linger say so themselves:
                            // ComposePackResolver.extend)
} ComposePackExt; // 16 bytes
#define COMPOSE_EXT_WHILE_ONLY 1u

enum { COMPOSE_PHASE_REST = 0, COMPOSE_PHASE_TIMED = 1, COMPOSE_PHASE_WAIT = 2, COMPOSE_PHASE_KINDS = 3 };
enum {
    COMPOSE_PHASE_LANDED = 1, // where the lift is when the phase ends (TIMED) or while it waits: the landed place
                              // (else where the scene's own lift puts it)
    COMPOSE_PHASE_EDGE = 2,   // TIMED with a glide: the lift never adds downward motion to the edge probe's row
    // The one-panel place: the whole PC frame on one panel, the arena at its landed lift. On the bottom panel it is
    // the landed place. On the top one the frame has ridden ROWS + the hinge's rows up the stacked column.
    COMPOSE_PHASE_ONE = 4,      // where the phase ends (TIMED) or waits is the one-panel place (with LANDED)
    COMPOSE_PHASE_ONE_FROM = 8, // where it begins is. TIMED with one of the two: the ride takes its glide's frames
    COMPOSE_PHASE_SIDE = 16,    // entering it reads sideProbe: the panel of the chain's one-panel place
};
// The machine, once per Compose_frame. REST: while its `until` node (the arming node; NONE: always) holds and no
// chain has run since it last did not, the first phase in order whose `from` is REST and whose `start` holds is
// entered, at t = 1 on that frame. TIMED: after `frames` frames, `next` (t = 1). WAIT: when `until` holds, `next`;
// else the first phase whose `from` is this one and whose `start` holds. A phase with no `next` goes to REST.
typedef struct {
    uint8_t kind, flags;
    uint8_t frames;     // TIMED: its length, 1-240
    uint8_t glide;      // TIMED: the frames its lift takes from where it was to its place (0: it does not move)
    uint8_t start;      // a node, or COMPOSE_PACK_NONE: entered only as a `next`
    uint8_t from;       // the phase `start` is tested in
    uint8_t next;       // COMPOSE_PACK_NONE: REST
    uint8_t until;      // WAIT, REST: a node
    uint8_t late;       // a node that must not hold on any frame of the phase (a deadline: ComposeLatch LATE), or NONE
    uint8_t reserved;
    uint8_t ramp[2][3]; // per channel (rest, landed): alpha from, to, over frames (0 frames: the channel is not ramped)
} ComposePackPhase; // 16 bytes

enum {
    COMPOSE_NODE_PROBE = 0,   // a: the probe is sampled and not 0
    COMPOSE_NODE_NOT = 1,     // a: a node
    COMPOSE_NODE_ALL = 2,     // a, b: nodes
    COMPOSE_NODE_ANY = 3,
    COMPOSE_NODE_TRUE = 4,
    COMPOSE_NODE_PHASE = 5,   // the frame's phase is one of the bits of a | b << 8
    COMPOSE_NODE_RESUMED = 6, // a hold has ended since the machine was last at rest
    COMPOSE_NODE_OPS = 7,
};
typedef struct {
    uint8_t op, a, b, reserved;
} ComposePackNode; // 4 bytes

// A test: one fact about the probes of a frame. The tests of a worked-out probe are a run of the table, each one
// reading probes in slots before that probe's and tests before itself in the run; the run's last test is the one
// the probe is about. A comparison holds only when every probe it reads is sampled: a variable of an object with
// no live instance is less than nothing and equal to nothing, and NOT of such a comparison holds.
enum {
    COMPOSE_TEST_ON = 0,  // probe a is sampled and not 0
    COMPOSE_TEST_EQ = 1,  // probe a against k, or against probe b's value plus k (b COMPOSE_PACK_NONE: k alone)
    COMPOSE_TEST_NE = 2,
    COMPOSE_TEST_LT = 3,  // a is under it
    COMPOSE_TEST_LE = 4,
    COMPOSE_TEST_GT = 5,
    COMPOSE_TEST_GE = 6,
    COMPOSE_TEST_NOT = 7, // a: a test, counted from the run's first
    COMPOSE_TEST_ALL = 8, // a, b: tests
    COMPOSE_TEST_ANY = 9,
    COMPOSE_TEST_OPS = 10,
};
typedef struct {
    uint8_t op, a, b, reserved;
    float k;
} ComposePackTest; // 8 bytes

// A latch's rules, each over tests of the latch's own run (counted from its first). Once per executed Step, in this
// order: every CLEAR rule that fires clears the latch, every SET rule that fires sets it, every ZERO rule that
// fires clears it. A rule fires by its trigger, and only while its `gate` test holds (COMPOSE_PACK_NONE: no gate):
//   LEVEL  `on` holds
//   EDGE   `on` holds and did not at the Step before
//   RISE   `on` holds and `was` did at the Step before
// What a test was at the Step before is a bit of ComposeLatch.rise (`rise`: EDGE keeps `on`, RISE keeps `was`),
// kept on every Step, gate or no gate. An interval's first Step has every bit clear: an EDGE fires there if `on`
// holds, a RISE does not.
enum { COMPOSE_RULE_SET = 0, COMPOSE_RULE_CLEAR = 1, COMPOSE_RULE_ZERO = 2, COMPOSE_RULE_ACTIONS = 3 };
enum { COMPOSE_RULE_LEVEL = 0, COMPOSE_RULE_EDGE = 1, COMPOSE_RULE_RISE = 2, COMPOSE_RULE_TRIGGERS = 3 };
typedef struct {
    uint8_t action, trigger;
    uint8_t on;      // a test
    uint8_t was;     // RISE: a test; else COMPOSE_PACK_NONE
    uint8_t gate;    // a test, or COMPOSE_PACK_NONE
    uint8_t rise;    // EDGE, RISE: its bit of ComposeLatch.rise; else 0
    uint8_t reserved[2];
} ComposePackRule; // 8 bytes

enum {
    COMPOSE_HOLD_START = 1,      // engages only before its first phase has begun, or on that phase's first frame.
                                 // Its trigger seen by Compose_frame on the executed frame the chain would begin
                                 // on: that frame is left as it is and the whole chain is the hold's.
    COMPOSE_HOLD_UNFINISHED = 2, // engages whenever one of its phases is unfinished, or would begin but for a
                                 // PRESENTATION probe
    COMPOSE_HOLD_PRESS = 4,      // a START hold on a press: `expect` must hold after the Step the press goes to
};
typedef struct {
    uint8_t trigger; // a node, read at Compose_endFrame
    uint8_t when;    // a node, or COMPOSE_PACK_NONE
    uint8_t flags;   // COMPOSE_HOLD_*
    uint8_t first;   // the phase its chain begins with
    uint16_t phases; // bit per phase it covers: TIMED phases only, one chain
    uint8_t expect;  // PRESS: a node, or COMPOSE_PACK_NONE. Read once, by Compose_endFrame of the first executed
                     // frame after the hold (P: the Step the press went to has run and drawn), over the probes
                     // given there: what the press did in P, or what the Step after P will do. Off: MISSED.
    uint8_t limit;   // held frames after which the game resumes whatever is unfinished (ComposeLatch OVERRUN)
} ComposePackHold; // 8 bytes

#define COMPOSE_MAX_PHASES 16
#define COMPOSE_MAX_NODES 64
#define COMPOSE_MAX_RULES 64
#define COMPOSE_MAX_EDGES 32     // EDGE and RISE rules per scene (ComposeLatch.rise)
#define COMPOSE_MAX_TESTS 255
#define COMPOSE_MAX_RUN 64       // tests in one probe's run
#define COMPOSE_MAX_HOLDS 8
#define COMPOSE_MAX_NUMBERS 64
#define COMPOSE_MAX_STAGES 2
#define COMPOSE_MAX_TWO 8        // two_endpoint resolvers per scene
#define COMPOSE_MAX_ROWS 16      // frame rows per scene
#define COMPOSE_MAX_TEMPLATES 96 // a table's bound and no array's: a frame has at most COMPOSE_MAX_FRAME_PIECES
                                 // pieces of them, whichever side of a one-panel place it is on (the pieces of the
                                 // frames that ride and of those that do not are templates of their own). 64 until
                                 // layout revision 14
#define COMPOSE_MAX_MAPS 32
#define COMPOSE_STANDARD_LIFT 40 // the legacy preset A's rows, for a scene with no lift of its own
#define COMPOSE_STANDARD_BAND 125

#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(ComposePackHeader) == COMPOSE_PACK_FEATURES3_AT, "ComposePackHeader prefix layout");
_Static_assert(sizeof(ComposePackDir) == 12, "ComposePackDir layout");
_Static_assert(sizeof(ComposePackDraw) == 12, "ComposePackDraw layout");
_Static_assert(sizeof(ComposePackExtent) == 8, "ComposePackExtent layout");
_Static_assert(sizeof(ComposePackScene) == 44, "ComposePackScene layout");
_Static_assert(sizeof(ComposePackProbe) == 44, "ComposePackProbe layout");
_Static_assert(sizeof(ComposePackRow) == 8, "ComposePackRow layout");
_Static_assert(sizeof(ComposePackTemplate) == 24, "ComposePackTemplate layout");
_Static_assert(sizeof(ComposePackPlacement) == 4, "ComposePackPlacement layout");
_Static_assert(sizeof(ComposePackResolver) == 32, "ComposePackResolver layout");
_Static_assert(sizeof(ComposePackObserver) == 8, "ComposePackObserver layout");
_Static_assert(sizeof(ComposePackObserverWhen) == 4, "ComposePackObserverWhen layout");
_Static_assert(sizeof(ComposePackObject) == 4, "ComposePackObject layout");
_Static_assert(sizeof(ComposePackExt) == 16, "ComposePackExt layout");
_Static_assert(sizeof(ComposePackPhase) == 16, "ComposePackPhase layout");
_Static_assert(sizeof(ComposePackNode) == 4, "ComposePackNode layout");
_Static_assert(sizeof(ComposePackRule) == 8, "ComposePackRule layout");
_Static_assert(sizeof(ComposePackTest) == 8, "ComposePackTest layout");
_Static_assert(sizeof(ComposePackHold) == 8, "ComposePackHold layout");
#endif

#endif /* _BS_COMPOSE_PACK_H_ */
