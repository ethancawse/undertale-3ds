#ifndef CTR_OMEGA_LIFE_H
#define CTR_OMEGA_LIFE_H
// Omega Flowey's projectile lifetimes in Split (the bullets that leave the Top's lower edge
// keep falling across the Bottom). This file is the rule alone; play_change.c is the runner side, reached only through
// ctrPlayLifeRunner, which an admitted Split flight in the table's room latches at admission: Original and every other
// fight never call it.
//
// PC removes the four projectile types below as they leave the room's lower edge (the room's height), which is the
// Top's lower edge (PC row 240). Composed Split shows the room on below the hinge band, down to the Bottom's lower
// edge, the room's height plus (240 + H) rows of room units (H the hinge rows latched at admission, the view's rows a
// row: the composer's planes view). Each type keeps its own removal and runs it at that edge instead:
// - CTR_LIFE_OUTSIDE: its Outside Room event (destroy, or the eye shots' hide in memory mode) fires when its box top
//   passes the Bottom's edge, not the room's.
// - CTR_LIFE_STEP: its own Step's instance_destroy() at y > stepY (tested in that Step, before the motion) is held while
//   its box top has not passed the Bottom's edge.
// The census of every projectile in the room found no spawn, phase or turn logic that counts these types or waits for
// their removal: they are created and later acted on only through with-blocks over the live ones, which a projectile
// on the Bottom joins as it would on the Top. Every other type keeps PC's removal, the nukes and the six SOULs
// included (they stay Top only).
//
// The first knife SOUL's band-aids are real items on both screens. The help call snapshots vacant and translated
// lattice slots before converting the white knives in Draw. The following Step starts with native green instances at
// those places, in addition to the untouched originals. Stock Step, precise collision, heal and destruction run on
// every instance independently; the room's cleanup still sees them all as the game's own item object.
//
// The SOUL. Game code keeps it on the Top, yet its box can reach a few units past the room's edge. So each kept
// instance carries a receipt of what PC did to it, taken at PC's own phase, never from a later pose:
// - its own Step's removal held (CtrLife_held): PC destroyed it there;
// - PC's Outside Room event, on PC's own edge (CtrLife_outside: the instance's box leaving the room this pass, after a
//   pass inside): the type's Outside Room destroys it, or for the eye shots hides it (memory mode 1: inactive and
//   invisible, its collision code a no-op) or does nothing (any other mode);
// - the eye shots' memory save and load (user events 4 and 5, CtrLife_user): a save destroys an instance PC holds
//   hidden (its saved active flag is 0); a load wakes one PC hid after the save (the saved flag is 1).
// An instance holding a destroyed or hidden receipt is left out of the collision pass: it touches nothing, as on PC.
#include <stdbool.h>
#include <stdint.h>

enum { CTR_LIFE_OUTSIDE = 1, CTR_LIFE_STEP = 2, CTR_LIFE_MEMORY = 4 };
enum { CTR_KNIFE_COLUMNS = 7, CTR_KNIFE_ROWS = 6 };
#define CTR_LIFE_KNIFE "obj_6knife"
#define CTR_LIFE_KNIFE_ACT "obj_6knife_act"

typedef struct {
    const char* name;
    uint8_t kinds;  // CTR_LIFE_OUTSIDE and/or CTR_LIFE_STEP; CTR_LIFE_MEMORY: Outside Room reads memorymode, user
                    // events 4 and 5 save and load.
    int16_t stepY;  // the own Step's threshold, or -1 for the room's height
} CtrLifeType;

#define CTR_LIFE_ROOM "room_floweyx"
#define CTR_LIFE_MODE_VAR "memorymode"
#define CTR_LIFE_TYPES 4
static const CtrLifeType CtrLife_types[CTR_LIFE_TYPES] = {
    {"obj_eyeshot_a", CTR_LIFE_OUTSIDE | CTR_LIFE_MEMORY, -1}, // the eyes' X stars: destroyed, or hidden in memory mode
    {"obj_6gun_bullet", CTR_LIFE_OUTSIDE, -1},                 // the revolver's bullets
    {"obj_6heal", CTR_LIFE_OUTSIDE | CTR_LIFE_STEP, 540},      // the SOULs' healing items: Outside Room, Step at y > 540
    {"obj_6pan_fire", CTR_LIFE_STEP, -1},                      // the frying pan's fire: Step past the room's height
};

// One kept instance's receipt (play_change.c keeps one per instance id while the encounter lasts).
enum {
    CTR_LIFE_PC_OUT = 1,    // PC's own Outside Room edge: the box was outside the room at the last pass
    CTR_LIFE_HIDDEN = 2,    // PC hid it (eye shots, memory mode 1)
    CTR_LIFE_DESTROYED = 4, // PC destroyed it
};
typedef struct CtrLifeMark {
    uint32_t key; // instance id
    uint8_t value;
} CtrLifeMark;

// A new item gets its own pose and id. The source id is only a template for the converted native fields at birth.
typedef struct {
    uint32_t source;
    float x, y, angle;
} CtrAidBirth;

typedef struct {
    CtrAidBirth* births;              // pending from the help Draw until the after-Draw or before-Step drain
    int32_t knife, act;                // object ids; knife is -1 if the rule cannot bind
    int32_t typeVar, relXVar, relYVar; // the knife's phase and wrapped grid offsets
    uint32_t actId;                   // the ACT whose own collision opened the centre
    uint32_t sourceCount;             // all white receivers, including those outside k1
    int32_t frame;                    // pending conversion's Draw/next-Step frameCount, or -1 when none
    bool ambiguous, converted;
} CtrAidState;

// The runner side's state for one admitted encounter (play_change.c, zeroed at admission).
typedef struct {
    CtrLifeMark* marks;              // the receipts, by instance id (stb_ds hash map)
    CtrAidState aid;
    double reach;                    // room units below the room's height to the Bottom's lower edge
    int32_t object[CTR_LIFE_TYPES];  // the types' object indices in the loaded data
    int32_t modeVar;                 // memorymode's variable id, or -1
    uint32_t held, gone, hidden;     // Step removals held; PC's destructions and hides received
    uint32_t left, overlaps;         // instances left out of a collision pass; of them, boxes on a target
} CtrLifeState;

// The Bottom's lower edge below the room's height, in room units: the hinge band and the Bottom's 240 rows.
static inline double CtrLife_reach(int32_t hinge, double perRow) { return (240.0 + hinge) * perRow; }

// The down-once k1 source domain (Compose_repeatDraws), before the display applies any clip. A slot in the hinge
// can still be a genuine pickup. Bounds are the pre-conversion white knife's draw in PC rows, not its mask or ink.
enum { CTR_KNIFE_REPEAT_PC = 330 };
static inline bool CtrAid_hasRepeat(float t, float b, int32_t hinge) {
    const float lo = 240.0f - CTR_KNIFE_REPEAT_PC > t ? 240.0f - CTR_KNIFE_REPEAT_PC : t;
    const float end = 480.0f + hinge - CTR_KNIFE_REPEAT_PC;
    const float hi = b < end ? b : end;
    return b - t <= CTR_KNIFE_REPEAT_PC && lo < hi;
}

static inline double CtrLife_stepY(const CtrLifeType* t, double roomHeight) {
    return t->stepY < 0 ? roomHeight : (double)t->stepY;
}

// Outside Room's lower bound: the Bottom's edge for a type removed there, the room's height for every other.
static inline int32_t CtrLife_bottom(const CtrLifeType* t, int32_t roomHeight, double reach) {
    return t && (t->kinds & CTR_LIFE_OUTSIDE) ? roomHeight + (int32_t)reach : roomHeight;
}

// Whether its own Step's instance_destroy() is held: only the threshold's removal (y, in the Step, past it), and only
// while the box top (y with no box) has not passed the Bottom's edge.
static inline bool CtrLife_keepStep(const CtrLifeType* t, double stepY, bool boxValid, double boxTop, double roomHeight,
                                    double reach) {
    if (!t || !(t->kinds & CTR_LIFE_STEP) || !(stepY > CtrLife_stepY(t, roomHeight))) return false;
    return !((boxValid ? boxTop : stepY) > roomHeight + reach);
}

// The held Step removal's receipt: PC destroyed it in that Step.
static inline uint8_t CtrLife_held(uint8_t mark) { return (uint8_t)(mark | CTR_LIFE_DESTROYED); }

// One Outside Room pass, PC's way: pcOutside is the instance's test against the room (not the Bottom's edge). On PC's
// edge (outside now, not at the last pass) the type's Outside Room runs: it destroys it, or for a memory type hides it
// in mode 1, destroys it in mode 0 and does nothing in any other mode. The edge state follows the pose every pass.
static inline uint8_t CtrLife_outside(const CtrLifeType* t, uint8_t mark, bool pcOutside, int32_t mode) {
    if (!t || !(t->kinds & CTR_LIFE_OUTSIDE)) return mark;
    if (pcOutside && !(mark & CTR_LIFE_PC_OUT) && !(mark & CTR_LIFE_DESTROYED)) {
        if (!(t->kinds & CTR_LIFE_MEMORY) || mode == 0) mark |= CTR_LIFE_DESTROYED;
        else if (mode == 1) mark |= CTR_LIFE_HIDDEN;
    }
    return (uint8_t)(pcOutside ? mark | CTR_LIFE_PC_OUT : mark & ~CTR_LIFE_PC_OUT);
}

// A memory type's user event (4 save, 5 load), before it runs. Save: PC's hidden instance saves active 0, which its
// save destroys. Load: one PC hid after the save gets the saved active 1 back.
static inline uint8_t CtrLife_user(const CtrLifeType* t, uint8_t mark, int32_t subevent) {
    if (!t || !(t->kinds & CTR_LIFE_MEMORY) || !(mark & CTR_LIFE_HIDDEN)) return mark;
    if (subevent == 4) return (uint8_t)((mark & ~CTR_LIFE_HIDDEN) | CTR_LIFE_DESTROYED);
    if (subevent == 5) return (uint8_t)(mark & ~CTR_LIFE_HIDDEN);
    return mark;
}

// Whether the collision pass leaves it out: PC has destroyed or hidden it.
static inline bool CtrLife_untouchable(uint8_t mark) { return (mark & (CTR_LIFE_HIDDEN | CTR_LIFE_DESTROYED)) != 0; }

#endif
