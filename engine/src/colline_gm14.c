// UNDERTALE's line, circle and distance rules and its make_color_rgb (colflip, the follow-up check; colline_gm14.h):
// late builtins for collision_line, collision_circle, distance_to_point, distance_to_object and make_color_rgb, which
// Colline14_registerAll puts over the ones registered before them for GMS 1.4's data. UT's code calls each of them
// (its FUNC chunk); it never calls make_colour_rgb, collision_ellipse or the _list forms, which keep their builtins.
//
// UNDERTALE builds only (ENABLE_WAD16): a DELTARUNE build compiles this file to nothing. Everything here is late code
// (.text.late.colline_gm14, .rodata.late.colline_gm14, .bss.late.colline_gm14; listed last in
// platform/3ds/late_reserve.ld), so every function linked before it keeps its bytes and address.
#if defined(ENABLE_WAD16)

// rvalue.h's out-of-line RValue_toRealOther and RValue_toInt32Other get a copy in every file that calls them; this
// file's copies take other names, as collision_gm14.c's do (only RValue_toRealOther is called).
#define RValue_toRealOther Colflip14_toRealOther // freebytes: collision_gm14.c's copies (identical; one per build)
#define RValue_toInt32Other Colflip14_toInt32Other
#define RVALUE_OTHER_EXTERN
#define COLLINE14_DEFINE
#include "colline_gm14.h"

#include "rvalue.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#include "vm_builtins.h"

// The builtins registered before these, for modern mode and for calls with too few arguments.
typedef struct {
    BuiltinFunc collisionLine, collisionCircle, distanceToPoint, distanceToObject, makeColorRgb;
} Colline14Previous;
static __attribute__((section(".bss.late.colline_gm14"))) Colline14Previous colline14Previous;

// Names in late constants: a new string literal would land in .rodata.
static const char colline14NameCollisionLine[] __attribute__((section(".rodata.late.colline_gm14"))) = "collision_line";
static const char colline14NameCollisionCircle[] __attribute__((section(".rodata.late.colline_gm14"))) = "collision_circle";
static const char colline14NameDistanceToPoint[] __attribute__((section(".rodata.late.colline_gm14"))) = "distance_to_point";
static const char colline14NameDistanceToObject[] __attribute__((section(".rodata.late.colline_gm14"))) = "distance_to_object";
static const char colline14NameMakeColorRgb[] __attribute__((section(".rodata.late.colline_gm14"))) = "make_color_rgb";

// An argument as a real (RValue_toReal), out of line: the builtins share it.
static COLLINE14_LATE GMLReal colline14Real(const RValue* v) {
    return RValue_toReal(*v);
}

// An argument as an int32: RValue_toInt32's truncation, which for any argument in int32 range is the real's
// (YYGetInt32 is cvttsd2si for a real).
static inline __attribute__((always_inline)) int32_t colline14Int(const RValue* v) {
    return (int32_t) colline14Real(v);
}

// YYGetBool (0x53b970): a real is true above 0.5.
static inline __attribute__((always_inline)) bool colline14Bool(RValue v) {
    return colline14Real(&v) > 0.5;
}

// YYGetFloat: the argument as float32, not rounded.
static COLLINE14_LATE float colline14Float(const RValue* v) {
    return (float) colline14Real(v);
}

static __attribute__((noinline, flatten, section(".text_hitcheck_readers_late")))
bool Hitcheck_readerEllipse(Runner*, Instance*, float, float, float, float, bool);
// The first instance of objArg that the line (circle false) or the circle's box (circle true) hits, in the order the
// other collision builtins take (collision_gm14.c); prec and notme are the two arguments after objArg.
static COLLINE14_LATE RValue colline14FirstHit(VMContext* ctx, RValue* args, int32_t objArg, bool circle, float x1, float y1, float x2, float y2) {
    Runner* runner = ctx->runner;
    int32_t targetObjIndex = VM_resolveInstanceTarget(ctx, colline14Int(&args[objArg]));
    bool prec = colline14Bool(args[objArg + 1]);
    bool notme = colline14Bool(args[objArg + 2]);
    Instance* self = ctx->currentInstance;

    int32_t resultId = INSTANCE_NOONE;
    int32_t snapBase = Runner_pushInstancesForTarget(runner, targetObjIndex);
    int32_t snapEnd  = (int32_t) arrlen(runner->instanceSnapshots);
    for (int32_t snapIdx = snapBase; snapEnd > snapIdx; snapIdx++) {
        Instance* inst = runner->instanceSnapshots[snapIdx];
        if (!inst->active) continue;
        if (notme && inst == self) continue;
        if (!(circle ? Hitcheck_readerEllipse(runner, inst, x1, y1, x2, y2, prec) : Colline14_lineHits(runner, inst, x1, y1, x2, y2, prec))) continue;
        resultId = inst->instanceId;
        break;
    }
    Runner_popInstanceSnapshot(runner, snapBase);
    return RValue_makeReal((GMLReal) resultId);
}

// collision_line(x1, y1, x2, y2, obj, prec, notme). YYGetFloat: the end points float32, not rounded.
static COLLINE14_LATE RValue builtin_collision_line_gm14(VMContext* ctx, RValue* args, int32_t argCount) {
    if (!ctx->runner->collisionCompatibilityMode || 7 > argCount) return colline14Previous.collisionLine(ctx, args, argCount);
    return colline14FirstHit(ctx, args, 4, false, colline14Float(&args[0]), colline14Float(&args[1]), colline14Float(&args[2]), colline14Float(&args[3]));
}

// collision_circle(x, y, r, obj, prec, notme): Instance::Collision_Ellipse of the float32 box (x - r, y - r, x + r,
// y + r), each bound the float32 sum or difference. Precise queries use
// the PC integer ellipse and pixel-corner mask walk below.
static COLLINE14_LATE RValue builtin_collision_circle_gm14(VMContext* ctx, RValue* args, int32_t argCount) {
    if (!ctx->runner->collisionCompatibilityMode || 6 > argCount) return colline14Previous.collisionCircle(ctx, args, argCount);
    float cx = colline14Float(&args[0]), cy = colline14Float(&args[1]), r = colline14Float(&args[2]);
    return colline14FirstHit(ctx, args, 3, true, (float) ((double) cx - (double) r), (float) ((double) cy - (double) r), (float) ((double) cx + (double) r), (float) ((double) cy + (double) r));
}

static COLLINE14_LATE RValue builtin_distance_to_point_gm14(VMContext* ctx, RValue* args, int32_t argCount) {
    Runner* runner = ctx->runner;
    if (!runner->collisionCompatibilityMode || 2 > argCount) return colline14Previous.distanceToPoint(ctx, args, argCount);
    return RValue_makeReal((GMLReal) Colline14_distanceToPoint(runner, ctx->currentInstance, colline14Real(&args[0]), colline14Real(&args[1])));
}

// distance_to_object(obj): the least float32 distance, from 1000000.
static COLLINE14_LATE RValue builtin_distance_to_object_gm14(VMContext* ctx, RValue* args, int32_t argCount) {
    Runner* runner = ctx->runner;
    if (!runner->collisionCompatibilityMode || 1 > argCount) return colline14Previous.distanceToObject(ctx, args, argCount);
    int32_t targetObjIndex = VM_resolveInstanceTarget(ctx, colline14Int(&args[0]));
    Instance* self = ctx->currentInstance;
    double best = 1000000.0;
    int32_t snapBase = Runner_pushInstancesForTarget(runner, targetObjIndex);
    int32_t snapEnd  = (int32_t) arrlen(runner->instanceSnapshots);
    for (int32_t i = snapBase; snapEnd > i; i++) {
        Instance* inst = runner->instanceSnapshots[i];
        if (!inst->active) continue;
        double d = (double) Colline14_distancePair(runner, inst, self);
        if (best >= d) best = d;
    }
    Runner_popInstanceSnapshot(runner, snapBase);
    return RValue_makeReal((GMLReal) best);
}

// make_color_rgb(r, g, b): (b << 16) + (g << 8) + r, the channels truncated and neither masked nor clamped (a channel
// out of 0..255 carries into the next, where DELTARUNE's rule ORs it in).
static COLLINE14_LATE RValue builtin_make_color_rgb_gm14(VMContext* ctx, RValue* args, int32_t argCount) {
    if (3 > argCount) return colline14Previous.makeColorRgb(ctx, args, argCount);
    return RValue_makeReal((GMLReal) Colline14_rgb(colline14Int(&args[0]), colline14Int(&args[1]), colline14Int(&args[2])));
}

// Puts late over the builtin registered as name and returns the one it replaced (nullptr, and nothing changed, if
// name is not registered).
static COLLINE14_LATE BuiltinFunc colline14Replace(VMContext* ctx, const char* name, BuiltinFunc late) {
    ptrdiff_t idx = shgeti(ctx->builtinMap, (char*) name);
    if (0 > idx) return nullptr;
    BuiltinFunc previous = ctx->builtinMap[idx].value;
    if (previous != nullptr) ctx->builtinMap[idx].value = late;
    return previous;
}

// Called in place of Colflip14_registerAll (VM_create, through COLFLIP_REGISTER_ALL): that, then for GMS 1.4's data
// these builtins over the ones it left.
COLLINE14_LATE void Colline14_registerAll(VMContext* ctx) {
    Colflip14_registerAll(ctx);
    if (!Colflip_gm14) return;
    colline14Previous.collisionLine = colline14Replace(ctx, colline14NameCollisionLine, builtin_collision_line_gm14);
    colline14Previous.collisionCircle = colline14Replace(ctx, colline14NameCollisionCircle, builtin_collision_circle_gm14);
    colline14Previous.distanceToPoint = colline14Replace(ctx, colline14NameDistanceToPoint, builtin_distance_to_point_gm14);
    colline14Previous.distanceToObject = colline14Replace(ctx, colline14NameDistanceToObject, builtin_distance_to_object_gm14);
    colline14Previous.makeColorRgb = colline14Replace(ctx, colline14NameMakeColorRgb, builtin_make_color_rgb_gm14);
}

#if defined(__3DS__)
// ===[ selfVars presize ]===
// A credits-dodger bullet's Create event makes 11 stores, and its selfVars map grows from nothing to 8 entries and then
// to 16 under them: two allocations, two fills, a 6-entry rehash and a free per bullet, 20-24 bullets per spawn.
// Each object's map size when its last instance was freed is kept here (log2 of the capacity, 4 bits per object, the
// first 2048 objects), and a new instance of that object starts with an empty map of that capacity.
//
// Exact: the map holds the same keys and values either way; only the slot each key sits in can differ (the table's
// size picks it), which changes nothing UNDERTALE can see. Nothing in UNDERTALE walks an instance's variables in slot
// order: it calls none of instance_copy, variable_instance_get_names, struct_get_names or instance_create_layer, the
// runner's reference clears give the same result in any order, the identity state hash sums its entries, and the
// state dumps are F12 debug only. A map that would pass a load of 0.75 still grows as
// before. A failed allocation leaves the map empty, as without this.
#define CD_CAP_OBJECTS 2048
static uint8_t cdCapLog2[CD_CAP_OBJECTS / 2] __attribute__((section(".bss.cdcap_late")));
// selfVars table reuse: a freed instance's table of 8, 16 or 32 entries is kept
// (up to CD_POOL_DEPTH a size) instead of freed, its values freed as IntRValueHashMap_freeAllValues frees them, and the
// next new instance of an object whose last map had that size takes it, filled with the empty key as a fresh one is.
// The tables are malloc's own blocks of the same size, so nothing but which block an instance gets changes; at most
// CD_POOL_DEPTH x (8 + 16 + 32) entries (32 KiB) stay allocated between rooms.
#define CD_POOL_MIN 3
#define CD_POOL_MAX 5
#define CD_POOL_DEPTH 24
static IntRValueEntry* cdPool[CD_POOL_MAX - CD_POOL_MIN + 1][CD_POOL_DEPTH] __attribute__((section(".bss.cdcap_late")));
static uint8_t cdPoolCount[CD_POOL_MAX - CD_POOL_MIN + 1] __attribute__((section(".bss.cdcap_late")));

__attribute__((noinline, noipa, optimize("Os"), section(".cdcap_late"))) Instance* cdInstanceCreate(uint32_t instanceId, int32_t objectIndex,
                                                                                                   GMLReal x, GMLReal y) {
    Instance* inst = Instance_create(instanceId, objectIndex, x, y);
    uint32_t object = (uint32_t) objectIndex;
    if (CD_CAP_OBJECTS > object) {
        uint32_t k = (uint32_t) (cdCapLog2[object / 2] >> (object % 2 * 4)) & 15u;
        if (k != 0) {
            uint32_t capacity = 1u << k;
            IntRValueEntry* entries = nullptr;
            if (k >= CD_POOL_MIN && CD_POOL_MAX >= k && cdPoolCount[k - CD_POOL_MIN] != 0)
                entries = cdPool[k - CD_POOL_MIN][--cdPoolCount[k - CD_POOL_MIN]];
            else
                entries = (IntRValueEntry*) malloc(capacity * sizeof(IntRValueEntry));
            if (entries != nullptr) {
                memset(entries, 0xFF, capacity * sizeof(IntRValueEntry)); // every key the empty sentinel, as allocEmpty
                inst->selfVars.entries = entries;
                inst->selfVars.capacity = capacity;
                inst->selfVars.mask = capacity - 1;
                inst->selfVars.count = 0;
            }
        }
    }
    return inst;
}

__attribute__((noinline, noipa, optimize("Os"), section(".cdcap_late"))) void cdFreeSelfVars(IntRValueHashMap* map) {
    const Instance* inst = (const Instance*) (const void*) ((const char*) map - offsetof(Instance, selfVars));
    uint32_t object = (uint32_t) inst->objectIndex, capacity = map->capacity, k = 0;
    if (CD_CAP_OBJECTS > object) {
        while (capacity > 1u) {
            capacity >>= 1;
            k++;
        }
        if (k > 15) k = 0; // past 32,768 entries: start empty
        uint8_t* cell = &cdCapLog2[object / 2];
        uint32_t shift = object % 2 * 4;
        *cell = (uint8_t) ((*cell & ~(15u << shift)) | (k << shift));
        if (map->entries != nullptr && k >= CD_POOL_MIN && CD_POOL_MAX >= k && CD_POOL_DEPTH > cdPoolCount[k - CD_POOL_MIN]) {
            for (uint32_t i = 0; map->capacity > i; i++) {
                if (map->entries[i].key != INT_RVALUE_HASHMAP_EMPTY_KEY) RValue_free(&map->entries[i].value);
            }
            cdPool[k - CD_POOL_MIN][cdPoolCount[k - CD_POOL_MIN]++] = map->entries;
            map->entries = nullptr;
            map->capacity = 0;
            map->mask = 0;
            map->count = 0;
            return;
        }
    }
    IntRValueHashMap_freeAllValues(map);
}
#ifdef CTRPORT_CDTOPUP
// ===[ cdtopup: the instance pools topped up between creation bursts (UNDERTALE) ]===
// After a Step that made no instance, the Instance block list (platform/3ds/source/z_instpool.c) and the selfVars
// table pools above are filled ahead toward one volley's worth, while the frame has time to spare.
//
// Why: both fill only from freed instances, and a creation burst outruns that. Asriel's Chaos Buster makes 24 bullets
// every other frame while only 2-6 die a frame, so the volleys that overrun on the Old 3DS found 5-7
// blocks on the list and the pools as short; each miss is a calloc (about 480 instructions and
// 45 model I-misses) and a table malloc (about 770 instructions, the allocator's lock included). The Step between two
// volleys makes nothing, and its frame finishes early: what it makes here, the volley doesn't.
//
// When: after a Step that made no instance (runner->nextInstanceId unchanged) and stayed in its room, for a pool a
// creation has drawn on: the list below INSTPOOL_TOPUP (24) once a creation took from it or found it empty, a table
// pool below CD_POOL_DEPTH (24) once a creation took from it or found it empty. At most CD_TOPUP_BLOCKS blocks and
// CD_TOPUP_TABLES tables a Step, alternating, so a guard's stop leaves both part-filled.
// The slack guard: a light Step can sit in a heavy frame. Before each block or table the time left to
// this frame's due vblank (the pacer's: UNDERTALE Old's vblank stamps, else its slot's start plus its length, with no
// top-up in a slot that began late) less the last frame's time from its Step's end to its work's end (its Draw, the
// prediction of this one's) must be at least CD_TOPUP_MARGIN_TICKS. The 4 ms covers a 2 ms guard band, the present after the
// work's end (0.9-1.2 ms measured), and the block about to be made. The next Step reads how close
// each topped frame's end came to its due vblank and whether its next slot began late; [pool] reports both.
//
// Exact: a block or table made here is calloc's or malloc's block of the size a creation would have asked for, and a
// taker clears it as it clears every kept one (Instpool_calloc zeroes it; cdInstanceCreate fills it with the empty
// key). Only which block an instance gets changes, and nothing reads an instance's or a table's address for anything
// that decides game state. Nothing here reads or writes game state.
// RAM: within the pools' existing bounds: the list's cap (64 x 312 B) and CD_POOL_DEPTH x (8 + 16 + 32) entries.
// Visible: [pool] in the [perf] block (z_cdtopup.c) counts what was made, refused and missed; a failed malloc stops that
// pool until a creation draws on it again and is logged once (unexpected).
#include <3ds/types.h>
#include <3ds/svc.h>
#define CD_TOPUP_BLOCKS 24u
#define CD_TOPUP_TABLES 24u
#define CD_TOPUP_TICKS_PER_MS 268112u
#define CD_TOPUP_MARGIN_TICKS (4u * CD_TOPUP_TICKS_PER_MS)
#define CD_TOPUP_TIGHT_TICKS (2u * CD_TOPUP_TICKS_PER_MS)
#define CD_TOPUP_REST_MAX_TICKS (200u * CD_TOPUP_TICKS_PER_MS) // past this, the last frame's end is not this one's
#define CD_TOPUP_CODE __attribute__((noinline, section(".text_cdtopup")))
#define CD_TOPUP_BSS __attribute__((section(".bss_cdtopup,\"aw\",%nobits @")))
#define CD_TOPUP_RO __attribute__((section(".rodata_cdtopup_in_text"), aligned(4)))
#define CD_POOLS (CD_POOL_MAX - CD_POOL_MIN + 1)

static struct {
    uint8_t wanted[CD_POOLS]; // a creation drew on this pool since it was last full
    uint8_t next;             // the pool the next table goes to first
    uint8_t valid;            // lastFrame and lastExit are the last Step's
    uint8_t topped;           // the last Step made something: measure its frame's end
    uint8_t failedLogged;
    int32_t lastFrame;        // runner->frameCount before the last Step
    uint32_t lastExit;        // when the last Step (and its top-up) returned
    uint32_t lastLate;        // the pacer's late count then
    uint32_t toppedDue;       // the topped frame's due vblank
    int32_t toppedFrame;
    const char* toppedRoom;
} cdt CD_TOPUP_BSS;
static const char cdTopupFailedMessage[] CD_TOPUP_RO =
    "cdtopup: malloc could not make a selfVars table ahead; that pool waits for the next creation (unexpected)\n";

void* cdRawMalloc(size_t size) __asm__("malloc"); // malloc itself: this file's other malloc counts (z_cdtopup_redirect.h)
void __real_Runner_step(Runner* runner);
void cdTopupStep(Runner* runner) CD_TOPUP_CODE;
void cdTopupStep(Runner* runner) {
    CdtopupStats* s = &cdtopupStats;
    CdtopupClock clock;
    CtrPacer_cdtopupClock(&clock);
    int32_t frame = runner->frameCount;
    // The last frame: its time from its Step's end to its work's end, and, if it topped up, its margin.
    int32_t rest = -1;
    if (cdt.valid && frame == cdt.lastFrame + 1) {
        uint32_t r = clock.end - cdt.lastExit;
        if (CD_TOPUP_REST_MAX_TICKS > r) rest = (int32_t) r;
    }
    if (cdt.topped) {
        cdt.topped = 0;
        if (rest >= 0) {
            int32_t margin = (int32_t) (cdt.toppedDue - clock.end);
            if (s->marginRoom == NULL || s->marginLeast > margin) {
                s->marginLeast = margin;
                s->marginFrame = cdt.toppedFrame;
                s->marginRoom = cdt.toppedRoom;
            }
            if ((int32_t) CD_TOPUP_TIGHT_TICKS > margin) s->tight++;
        }
        if (clock.late != cdt.lastLate) s->lateAfter++;
    }

    uint8_t before[CD_POOLS];
    uint32_t selfBefore[CD_POOLS];
    memcpy(before, cdPoolCount, sizeof(before));
    memcpy(selfBefore, s->selfvarsEmpty, sizeof(selfBefore));
    uint32_t instBefore = instpoolEmpty, id = runner->nextInstanceId;
    const Room* room = runner->currentRoom;
    __real_Runner_step(runner);
    const char* roomName = runner->currentRoom != nullptr ? runner->currentRoom->name : nullptr;
    s->frame = runner->frameCount;

    uint32_t instMiss = instpoolEmpty - instBefore, selfMiss = 0;
    bool want = instpoolWanted != 0;
    for (uint32_t i = 0; CD_POOLS > i; i++) {
        uint32_t miss = s->selfvarsEmpty[i] - selfBefore[i];
        selfMiss += miss;
        if (before[i] > cdPoolCount[i] || miss != 0) cdt.wanted[i] = 1;
        if (cdPoolCount[i] >= CD_POOL_DEPTH) cdt.wanted[i] = 0;
        if (cdt.wanted[i] != 0) want = true;
    }
    if (instMiss > s->instMost) {
        s->instMost = instMiss;
        s->instMostFrame = s->frame;
        s->instMostRoom = roomName;
    }
    if (selfMiss > s->selfMost) {
        s->selfMost = selfMiss;
        s->selfMostFrame = s->frame;
        s->selfMostRoom = roomName;
    }

    if (want && runner->nextInstanceId == id && runner->currentRoom == room) {
        if (rest < 0 || (!clock.exact && clock.late != cdt.lastLate)) {
            s->unknown++;
        } else {
            uint32_t blocks = 0, tables = 0;
            for (;;) {
                uint32_t now = (uint32_t) svcGetSystemTick();
                if ((int32_t) CD_TOPUP_MARGIN_TICKS > (int32_t) (clock.due - now - (uint32_t) rest)) break;
                bool any = false;
                if (CD_TOPUP_BLOCKS > blocks && Instpool_topupOne()) {
                    blocks++;
                    any = true;
                }
                for (uint32_t j = 0; CD_TOPUP_TABLES > tables && CD_POOLS > j; j++) {
                    uint32_t i = (cdt.next + j) % CD_POOLS;
                    if (cdt.wanted[i] == 0) continue;
                    if (cdPoolCount[i] >= CD_POOL_DEPTH) {
                        cdt.wanted[i] = 0;
                        continue;
                    }
                    IntRValueEntry* entries = (IntRValueEntry*) cdRawMalloc((1u << (i + CD_POOL_MIN)) * sizeof(IntRValueEntry));
                    if (entries == nullptr) {
                        s->failed++;
                        if (cdt.failedLogged == 0) logWarn(cdTopupFailedMessage);
                        cdt.failedLogged = 1;
                        cdt.wanted[i] = 0;
                        continue;
                    }
                    cdPool[i][cdPoolCount[i]++] = entries;
                    if (cdPoolCount[i] >= CD_POOL_DEPTH) cdt.wanted[i] = 0;
                    tables++;
                    cdt.next = (uint8_t) ((i + 1) % CD_POOLS);
                    any = true;
                    break;
                }
                if (!any) break;
            }
            uint32_t made = blocks + tables;
            if (made == 0 && (instpoolWanted != 0 || cdt.wanted[0] || cdt.wanted[1] || cdt.wanted[2])) {
                s->refused++;
            } else if (made != 0) {
                s->blocks += blocks;
                s->tables += tables;
                s->steps++;
                if (made > s->stepMost) {
                    s->stepMost = made;
                    s->stepMostFrame = s->frame;
                    s->stepMostRoom = roomName;
                }
                cdt.topped = 1;
                cdt.toppedDue = clock.due;
                cdt.toppedFrame = s->frame;
                cdt.toppedRoom = roomName;
            }
        }
    }
    cdt.lastFrame = frame;
    cdt.lastLate = clock.late;
    cdt.valid = 1;
    cdt.lastExit = (uint32_t) svcGetSystemTick();
}
#endif
#endif

// PC Precise_Ellipse 0x48bd80, independently transcribed in
// tools/analysis/test_colline_gm14.c:refEllipse. Integer ellipse and pixel corners.
static __attribute__((noinline, flatten, section(".text_hitcheck_readers_late")))
bool Hitcheck_readerEllipse(Runner* runner, Instance* inst, float x1, float y1, float x2, float y2, bool prec) {
    (void) prec;
    return Colline14_ellipseHits(runner, inst, x1, y1, x2, y2);

























}

// Unused UT region specialization removed; retain later __LINE__ values.

































// Append to the existing last hitcheck input: keep every earlier release body
// and the original Runner_create graph intact. This runs once before room init.
__attribute__((noinline, section(".text_hitcheck_readers_late")))
Runner* Hitcheck_createRunner(DataWin* dataWin, VMContext* vm, Renderer* renderer,
        FileSystem* fileSystem, AudioSystem* audioSystem, uint32_t randomSeed) {
    Runner* runner = Runner_create(dataWin, vm, renderer, fileSystem, audioSystem, randomSeed);
    if (dataWin->gen8.wadVersion > 16) return runner;
    // The resolved-table walk groups responders by target subtype. Collision
    // handlers can move another participant, so dispatch needs self-object
    // order instead. Leave every target and instance bucket in its own order.
    int32_t* objects = runner->objectsWithAnyEventOfType[EVENT_COLLISION];
    ptrdiff_t count = arrlen(objects);
    for (ptrdiff_t i = 1; i < count; ++i) {
        int32_t object = objects[i];
        ptrdiff_t j = i;
        while (j > 0 && objects[j - 1] > object) {
            objects[j] = objects[j - 1];
            --j;
        }
        objects[j] = object;
    }
    return runner;
}

// cdpool (UNDERTALE Old: CMakeLists.txt's CTRPORT_CDPOOL): platform/3ds/source/z_cdpool.c's
// copies of cdInstanceCreate, cdFreeSelfVars and cdTopupStep, 80 tables a size, use the per-object sizes and the pool
// counts above in place, by these global names. Names only: no code or data above changes, and no line moves.
#if defined(__3DS__) && defined(CTRPORT_CDPOOL)
_Static_assert(sizeof(cdCapLog2) == CD_CAP_OBJECTS / 2 && sizeof(cdPoolCount) == CD_POOL_MAX - CD_POOL_MIN + 1,
               "z_cdpool.c declares these sizes");
__asm__(".global CdPool_capLog2\n.set CdPool_capLog2, cdCapLog2\n.global CdPool_counts\n.set CdPool_counts, cdPoolCount\n");
#endif
#endif /* ENABLE_WAD16 */
