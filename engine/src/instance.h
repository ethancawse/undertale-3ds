#ifndef _BS_INSTANCE_H_
#define _BS_INSTANCE_H_

#include "common.h"
#include <stdint.h>
#include "rvalue.h"
#include "gml_array.h"
#include "int_rvalue_hashmap.h"

#define GML_ALARM_COUNT 12

// Fake objectIndex ID for GML structs and global scoped instances
#define STRUCT_OBJECT_INDEX (-1)

// Forward decl for Instance_structDecRef
struct Runner;

#include <stddef.h>
// The fields are ordered by which of the Step's passes reads them, 32 bytes (one Old 3DS cache line) to a group, for
// a block that starts on a line (platform/3ds/source/z_instpool.c makes such blocks). Measured on
// Old consoles: a busy Step fetched 9 of an instance's lines in every
// pass; with this order the animate pass reads lines 0 to 2 and the motion pass 0 and 5.
//   line 0  what every dispatch and pass tests, and the position
//   line 1  the image fields the animate pass advances, the path position it saves, the composer's history
//   line 2  the rest of what a draw, a bounding box or a hit test reads
//   line 3  the self-variable table's header and the draw list's fields
//   line 4  fields not sorted by use, then speed
//   line 5  the motion pass: direction, hspeed, vspeed, friction, gravity
// Rules for a change here (the _Static_assert after the struct holds the first two on the 3DS):
// - A group stays 32 bytes. A new field goes to "the rest", or trades places with one of its size.
// - speed, direction, hspeed, vspeed stay at offsets 156 to 168: UNDERTALE's qualified motion body
//   (Instance_computeComponentsFromSpeed, tools/buildcache/parity_motion_verify.py) has them in its instructions.
//   So speed is line 4's last word; the motion pass reads it only when friction is not 0.
// - Fields that code copies together keep their order and neighbours: x..yprevious, spriteIndex..imageIndex,
//   imageXscale..imageAlpha, speed..pathIndex (z_writerfront.c's and z_spdmemo.c's copies).
// No code reads a field by address or order, so the order changes no value the game computes.
struct Instance {
    // line 0
    uint32_t instanceId;
    int32_t objectIndex;
    float x, y;
    float xprevious, yprevious;
    bool persistent, solid, active, destroyed, visible, createEventFired, outsideRoom, spatialGridDirty;
    // line 1
    int32_t spriteIndex;
    float imageSpeed;
    float imageIndex; // Even though textureCount is unsigned, games CAN set the image_index to negative values
    float pathPosition, pathPositionPrevious; // path position: 0.0-1.0
#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
    // Composer fields, in M0B and M0REC builds only (a release build has no reader of them).
    // The position and image_angle saved with the last two previous-position saves (the animate pass): xprevious2,
    // yprevious2 are xprevious, yprevious before the last save, anglePrevious image_angle at it. A composer's lingering
    // copy (compose.h Compose_lingerTake) continues a destroyed bullet from them; nothing in the game reads them.
    float xprevious2, yprevious2, anglePrevious;
#else
    // Timeline following state, here in the composer history's 12 bytes so every later field has one offset in
    // all builds (with the composer these three are in the rest, below).
    int32_t timelineIndex; // -1 = no timeline assigned
    float timelinePosition;
    float timelineSpeed; // default 1.0
#endif
    // line 2
    GMLReal imageAngle;
    float imageXscale, imageYscale, imageAlpha;
    uint32_t imageBlend;
#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
    // How many previous-position saves this instance has had since it was made, at most 2 (ComposeLingerSnap.deltas).
    // In the byte that is padding without the composer.
    uint8_t prevSaves;
#endif
    bool mouseOver;
    // Used to track which alarms are set without looping through the entire alarm array
    uint16_t activeAlarmMask;
    int32_t maskIndex; // collision mask sprite override (-1 = use spriteIndex)
    // line 3
    // Per-instance self variable storage (sparse open-addressed hashmap, keyed by varID).
    IntRValueHashMap selfVars;
    int32_t depth;
    int32_t layer;
    // Scratch for the draw list rebuild: this instance's index in its layer's element list (-1 when absent).
    int32_t drawElementOrder;
    // This instance's index in the draw list when it was last sorted (-1 before that). Only a hint: the
    // rebuilt list starts in the last order, so the sort that follows has little left to do.
    int32_t drawRank;
    // line 4
    int32_t roomIndex;
    // Reference count for GML structs (objectIndex == STRUCT_OBJECT_INDEX mode). Unused for game-object instances.
    // The runner's structInstances registry holds an implicit +1 ref while the struct is registered, so a refCount of 1 means "only the registry references this"; the per-frame sweep (Runner_sweepDeadStructs) decRefs those to free them. RValues with ownsReference=true on RVALUE_STRUCT contribute one ref each.
    int32_t refCount;
    // When true, the struct will NOT be garbaged collected.
    bool pinned;
    // The composer's site object for this instance (compose/compose.h, "Who created an instance"), kept from its
    // creation: siteAsked is 1 once the composer was asked, siteObject the object the instance draws as when a
    // declaration scopes a row to its creator (0: its own object). In the three bytes `pinned` leaves free.
    // Written only by a build that has the composer (z_composestep.h); the game reads neither.
    uint8_t siteAsked;
    uint16_t siteObject;
    // Position of this struct in runner->structInstances (for O(1) swap-remove when freed). -1 when not registered.
    int32_t structRegistryIndex;
    // Static variables: for a struct created by @@NewGMLObject@@, the code index of the constructor that built it (-1 otherwise).
    // Member reads that miss the instance fallback to the constructor's shared static struct.
    int32_t constructorCodeIndex;
    // Static inheritance: a static struct's parent static struct or nullptr.
    // The member-read fallback walks this chain so a child instance resolves fields declared static on a parent constructor.
    struct Instance* staticParent;
    // Instance elements added to layers for this instance less those Runner_removeInstanceLayerElement took out.
    // Never below the number that exist (elements dropped with their layer are not counted off), so at 1 the
    // element found in the instance's own layer is the only one.
    int32_t layerElementCount;
    float speed;
    // line 5
    float direction;
    float hspeed, vspeed;
    float friction;
    float gravity, gravityDirection;
    int32_t pathIndex; // -1 = no path active
    // The rest, not sorted by use.
    bool cleanupEventFired;
    // Set once an instance-reference value naming this instance has been made (@@This@@, @@Other@@,
    // method_get_self). Until then no variable can hold one, so destroying it skips the reference sweep.
    bool instanceRefTaken;
    // With siteObject: the object of the instance whose code made this one, plus 1 (0: none ran), for the asking
    // again at an instance_change.
    uint16_t creatorObject;
    int32_t* collisionCells; // Used to track where we are
    uint32_t lastCollisionQueryId;
    float physicsContact[5]; // point count, first point x/y, normal x/y
    struct PhysicsBody* physicsBody; // read only when the runner has physics
    float xstart, ystart;
    // Path following state (pathPosition, pathPositionPrevious: line 1)
    float pathSpeed;
    float pathScale;              // default 1.0
    float pathOrientation;        // degrees, default 0.0
    int32_t pathEndAction;       // 0=stop, 1=restart, 2=continue, 3=reverse
    float pathXStart;             // origin for relative paths
    float pathYStart;

    int32_t alarm[GML_ALARM_COUNT];

#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
    // Timeline following state (without the composer: line 1)
    int32_t timelineIndex; // -1 = no timeline assigned
    float timelinePosition;
    float timelineSpeed; // default 1.0
#endif
    bool timelineLoop;
    bool timelineRunning;
#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
    // The composer's landed bit ("The top copy of a hazard", compose.h): the adapter's admission count when a draw of
    // this instance landed it (platform/3ds/diag/ctr_m0b_landed.h), 0 never. Set in that admission's interval only.
    // 64 bits, as the count: it never comes back to a mark. In the rest (the composer's history is in lines 1 and 2).
    uint64_t landedIn;
#endif
};
#ifdef __arm__ // the 3DS (32-bit pointers, GMLReal as built there); a host's offsets differ and are not pinned
_Static_assert(offsetof(struct Instance, spriteIndex) == 32 && offsetof(struct Instance, imageAngle) == 64 &&
               offsetof(struct Instance, selfVars) == 96 && offsetof(struct Instance, roomIndex) == 128 &&
               offsetof(struct Instance, speed) == 156 && offsetof(struct Instance, direction) == 160 &&
               offsetof(struct Instance, hspeed) == 164 && offsetof(struct Instance, vspeed) == 168 &&
               offsetof(struct Instance, cleanupEventFired) == 188,
               "struct Instance: a group is 32 bytes, the motion body's four fields are at 156 to 168");
#endif

Instance* Instance_create(uint32_t instanceId, int32_t objectIndex, GMLReal x, GMLReal y);
// Frees an instance's owned contents (selfVars values, collision cells) but NOT the Instance struct itself.
void Instance_freeContents(Instance* instance);
void Instance_free(Instance* instance);

// GML-struct refcount helpers. Only meaningful when inst->objectIndex == STRUCT_OBJECT_INDEX.
// incRef: bumps the count. decRef: drops the count. Never frees on its own; the per-frame sweep (Runner_sweepDeadStructs) is the single point that physically frees a struct (after dropping the registry's implicit ref).
void Instance_structIncRef(Instance* inst);
void Instance_structDecRef(Instance* inst);

// Deep-copy all mutable fields from source to dst: built-in properties, alarms, selfVars.
// Does NOT copy instanceId, objectIndex, destroyed, or createEventFired. Strings are duplicated so ownership stays independent. Arrays bump refCount (shared - CoW handles forking on first write).
void Instance_copyFields(Instance* source, Instance* dst);

#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
// The animate pass's previous-position save, its first half: just before xprevious, yprevious take x, y, the save
// before it moves to xprevious2, yprevious2 (with image_angle to anglePrevious and the count of saves, as Instance
// documents). Nothing in other builds.
static inline void Instance_saveHistory(Instance* inst) {
    inst->xprevious2 = inst->xprevious;
    inst->yprevious2 = inst->yprevious;
    inst->anglePrevious = (float) inst->imageAngle;
    if (2 > inst->prevSaves) inst->prevSaves++;
}
#define INSTANCE_SAVE_HISTORY(inst) Instance_saveHistory(inst)
#else
#define INSTANCE_SAVE_HISTORY(inst) ((void) 0)
#endif

// Get a self variable by varID. Returns RVALUE_UNDEFINED if absent. The returned RValue is non-owning (weak view - do not RValue_free unless you incRef/strdup first to strengthen).
static inline RValue Instance_getSelfVar(Instance* inst, int32_t varID) {
    requireNotNull(inst);
    return IntRValueHashMap_get(&inst->selfVars, varID);
}

// Set a self variable by varID. Frees the old value if present (decRefs owned arrays).
// Always takes an independent reference with RValue_makeIndependent.
// The caller retains ownership of their original `val` and remains responsible for freeing it (via RValue_free) when done.
static inline void Instance_setSelfVar(Instance* inst, int32_t varID, RValue val) {
    requireNotNull(inst);
    // One lookup: returns the existing slot, or inserts UNDEFINED and returns the new slot.
    RValue* pointerToSlot = IntRValueHashMap_getOrInsertUndefined(&inst->selfVars, varID);
    RValue independentVal = RValue_makeIndependent(val);
    RValue_free(pointerToSlot);
    *pointerToSlot = independentVal;
}

// Recompute speed/direction from hspeed/vspeed (called when hspeed or vspeed is set)
void Instance_computeSpeedFromComponents(Instance* inst);
// Recompute hspeed/vspeed from speed/direction (called when speed or direction is set)
void Instance_computeComponentsFromSpeed(Instance* inst);

char* Instance_toStringFancy(Instance* inst, DataWin* dataWin);

// utorder (UNDERTALE on the 3DS, where runner.c draws through utkDrawRoom: the
// conditions of runner.h's UTK_PLAIN_RUNS): an instance's draw order key among the instances of its depth, ascending =
// drawn first. GameMaker 1.4 puts an instance at the front of its depth's list (drawn first, so under the others) when
// it is made and when its depth changes to another value, so at equal depth the newest is drawn first and the oldest
// is on top. drawElementOrder (GameMaker 2's layer element index, never set in a 1.4 game) holds it:
// platform/3ds/source/z_utorder.c takes each new key from a counter that only goes down. Elsewhere the id orders them.
#if defined(ENABLE_WAD16) && (!defined(PLATFORM_3DS) || (!defined(CTRPORT_RENDER_TIMING) && !defined(ENABLE_VM_TRACING)))
#define UTORDER_ON 1
extern int32_t Utorder_counter;
struct Runner;
void Utorder_keep(struct Runner* runner);
#define UTORDER_KEY(inst) ((inst)->drawElementOrder)
#define UTORDER_KEEP(runner) Utorder_keep(runner)
#define UTORDER_ADD_AT(count, n) ((count) - 1 - (n)) // the draw-list keep adds the new ones newest first
// false, after the keep records the draw ranks z_utorder.c's in-place key update reads (runner.c's recordDrawRanks)
#define UTORDER_KEPT(runner) (recordDrawRanks(runner), false)
#else
#define UTORDER_KEY(inst) ((int32_t) (inst)->instanceId)
#define UTORDER_KEEP(runner) do { if ((runner)->drawableListStructureDirty) Utk_keepDrawList(runner); } while (0)
#define UTORDER_ADD_AT(count, n) (n)
#define UTORDER_KEPT(runner) false
#endif
#if defined(UTORDER_ON) && !defined(PLATFORM_3DS)
// Off the 3DS (desktop builds, the host recorder) the same rules hold for a GameMaker 1.x game, chosen when the
// runner is made (Gm14Rules_on, Runner_create: bytecode below 2.0), and the calls the 3DS wraps make the steps
// themselves: Instance_create takes the key, Runner_moveInstanceToDepthLayer the depth write's step, and
// Runner_drawPre, drawPost and drawGUI the keep (runner.c's end). A GameMaker 2 game skips them all: its
// drawElementOrder is its layer element index and its draw goes through drawRoom, as before.
#define GM14_RULES_HOST 1
extern bool Gm14Rules_on;
void Instance_computeComponentsFromSpeedGm14(Instance* inst); // at the end of instance.c (GCC)
#endif

// creddodge presize (UNDERTALE 3DS only; colline_gm14.c's end): a new instance's selfVars map
// starts at the capacity the last freed instance of its object had, instead of growing 0 -> 8 -> 16 under the first
// stores of its Create event. createAndInitInstance's Instance_create and Instance_freeContents' map free go to the two
// late functions; every other build keeps the calls as they were.
#if defined(ENABLE_WAD16) && defined(__3DS__)
Instance* cdInstanceCreate(uint32_t instanceId, int32_t objectIndex, GMLReal x, GMLReal y);
void cdFreeSelfVars(IntRValueHashMap* map);
#define CD_INSTANCE_CREATE cdInstanceCreate
#define CD_FREE_SELF_VARS cdFreeSelfVars
#else
#define CD_INSTANCE_CREATE Instance_create
#define CD_FREE_SELF_VARS IntRValueHashMap_freeAllValues
#endif

#endif /* _BS_INSTANCE_H_ */
