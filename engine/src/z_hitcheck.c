// GMS 1.4's PC box for collision and public readers. Drawing transforms and
// the shared double-precision angle cache retain their original calculations.
#include "wad_versions.h"
#if defined(ENABLE_WAD16)
#define HITCHECK_IMPLEMENTATION
#include "collision.h"
#include "colexact_bbox.h"
#ifdef CTRPORT_FLIGHT_PLAY
#include "play/play_change.h" // Mettaton's yellow shots past PC's end: Hitcheck_pair
#endif
#define HITCHECK_LATE __attribute__((noinline, flatten, section(".text.late.hitcheck")))

typedef struct { uint32_t key; float cs, sn; } HitcheckTrigSlot;
// One box memo slot: the box last made for an instance whose id selects the slot, with the instance inputs it read
// (sprite is the collision sprite index shifted left once, plus the compatibility mode) and the generation of that
// sprite's box inputs it was made under.
typedef struct {
    uint32_t x, y, xs, ys, angleLo, angleHi, sprite, gen;
    GMLReal left, right, top, bottom;
} HitcheckMemo;
// The sprite fields a box reads (Collision_computeBBox, Colexact_inlineBBox, Hitcheck_rotatedBBox).
#define HITCHECK_SPRITE_FIELDS(X) X(bboxMode) X(width) X(height) X(marginLeft) X(marginRight) X(marginTop) \
    X(marginBottom) X(originX) X(originY)
#define HITCHECK_FIELD(f) __typeof__(((Sprite*)0)->f) f;
// A copy of one sprite's box inputs, current under gen.
typedef struct { int32_t index; uint32_t gen; HITCHECK_SPRITE_FIELDS(HITCHECK_FIELD) } HitcheckSpriteSnap;
#undef HITCHECK_FIELD
#define HITCHECK_TRIG_SLOTS 512u
#define HITCHECK_SNAP_SLOTS 64u
#define HITCHECK_MEMO_SLOTS 1024u
// The runner's heap block: the trig cache, then the memo. gen is the last sprite generation handed out (never 0
// while the memo is on). If the whole block could not be allocated, a HitcheckTrig alone with gen 0: memo off.
typedef struct {
    uint32_t gen;
    HitcheckTrigSlot trig[HITCHECK_TRIG_SLOTS];
} HitcheckTrig;
typedef struct {
    HitcheckTrig head;
    HitcheckSpriteSnap snap[HITCHECK_SNAP_SLOTS];
    HitcheckMemo memo[HITCHECK_MEMO_SLOTS];
} HitcheckCache;
// No caching for this runner's lifetime: its data is not WAD16 (no box it makes reads either cache), or both
// allocations failed.
#define HITCHECK_CACHE_OFF ((void*)(uintptr_t)1)

static inline __attribute__((always_inline)) void Hitcheck_orderProducts(GMLReal* low, GMLReal* high) {
    GMLReal a=*low, b=*high;
    if (a < b) return;
    if (a > b) { *low=b; *high=a; return; }
    // Equal values (including signed zero) and unordered values keep the
    // original libm semantics. Ordinary unequal products need no library call.
    *low=GMLReal_fmin(a,b);
    *high=GMLReal_fmax(a,b);
}

// Keep the rotated body's register saves off the common zero-angle path.
static HITCHECK_LATE InstanceBBox Hitcheck_rotatedBBox(Runner* runner, Instance* inst) {
    Sprite* spr = Collision_getSprite(runner->dataWin, inst);
    if (spr == nullptr) return (InstanceBBox){0};
    // Sort inclusive stored margins BEFORE making the upper edge exclusive.
    GMLReal ml = spr->bboxMode == 1 ? 0 : (spr->marginLeft < spr->marginRight ? spr->marginLeft : spr->marginRight);
    GMLReal mr = spr->bboxMode == 1 ? spr->width : (GMLReal)(spr->marginLeft > spr->marginRight ? spr->marginLeft : spr->marginRight) + 1;
    GMLReal mt = spr->bboxMode == 1 ? 0 : (spr->marginTop < spr->marginBottom ? spr->marginTop : spr->marginBottom);
    GMLReal mb = spr->bboxMode == 1 ? spr->height : (GMLReal)(spr->marginTop > spr->marginBottom ? spr->marginTop : spr->marginBottom) + 1;
    // Match the PC's float angle, float PI, double division, float radians,
    // double libm, float result. Keep the division under -ffast-math.
    double denominator = 180.0;
#if defined(__arm__)
    __asm__ volatile("" : "+w"(denominator));
#elif defined(__x86_64__) || defined(__i386__)
    __asm__ volatile("" : "+x"(denominator));
#else
    __asm__ volatile("" : "+m"(denominator));
#endif
    float radians = (float)((double)(float)inst->imageAngle * (double)3.14159274101257324f / denominator);
    // Hitcheck_collisionBBox made the cache (or marked it off) before any call here.
    // The entry guard excludes subnormal radians, so key 1 is initially invalid.
    HitcheckTrig* cache=runner->hitcheckCache;
    uint32_t key;
    memcpy(&key, &radians, sizeof(key));
    float cs, sn;
    if ((void*)cache == HITCHECK_CACHE_OFF) {
        cs=(float)cos((double)radians);
        sn=(float)sin((double)radians);
    } else {
        // Fold exponent/high mantissa bits into the low mantissa before mixing:
        // recurring angles otherwise cluster in the same direct-mapped slots.
        uint32_t mixed=key^(key>>16);
        HitcheckTrigSlot* slot=&cache->trig[(mixed * UINT32_C(0x9e3779b9)) >> 23];
        if (slot->key != key) {
            slot->cs = (float)cos((double)radians);
            slot->sn = (float)sin((double)radians);
            slot->key = key;
        }
        cs=slot->cs; sn=slot->sn;
    }
    // GMS 1.4 stores each local extent and trig product as float.
    // A product of two finite floats is exact in double before rounding to float.
    // Keep these inputs as float to avoid promote/multiply/narrow sequences;
    // ordered products and the position-first sums below remain double.
    float lx0=(float)(inst->imageXscale*(float)(ml-spr->originX));
    float lx1=(float)(inst->imageXscale*(float)(mr-spr->originX));
    float ly0=(float)(inst->imageYscale*(float)(mt-spr->originY));
    float ly1=(float)(inst->imageYscale*(float)(mb-spr->originY));
    GMLReal cx0=(float)(cs*lx0), cx1=(float)(cs*lx1);
    GMLReal sy0=(float)(sn*ly0), sy1=(float)(sn*ly1);
    GMLReal cy0=(float)(cs*ly0), cy1=(float)(cs*ly1);
    GMLReal sx0=(float)(sn*lx0), sx1=(float)(sn*lx1);
    Hitcheck_orderProducts(&cx0,&cx1);
    Hitcheck_orderProducts(&sy0,&sy1);
    Hitcheck_orderProducts(&cy0,&cy1);
    Hitcheck_orderProducts(&sx0,&sx1);
    GMLReal left=inst->x+cx0, right=inst->x+cx1;
    GMLReal top=inst->y+cy0, bottom=inst->y+cy1;
    // Preserve the PC's position-first double sums under -ffast-math.
#if defined(__arm__)
    __asm__ volatile("" : "+w"(left), "+w"(right), "+w"(top), "+w"(bottom));
#elif defined(__x86_64__) || defined(__i386__)
    __asm__ volatile("" : "+x"(left), "+x"(right), "+x"(top), "+x"(bottom));
#else
    __asm__ volatile("" : "+m"(left), "+m"(right), "+m"(top), "+m"(bottom));
#endif
    return (InstanceBBox){ .left=Collision_bboxRound(left+sy0),
        .right=Collision_bboxRound(right+sy1),
        .top=Collision_bboxRound(top-sx1),
        .bottom=Collision_bboxRound(bottom-sx0), .valid=true };
}

static inline __attribute__((always_inline)) InstanceBBox hitcheckRawBBox(Runner* runner, Instance* inst) {
    if (!runner->collisionCompatibilityMode || runner->dataWin->gen8.wadVersion > 16)
        return Colexact_sharedBBox(runner,inst);
    if ((float)inst->imageAngle == 0.0f) {
        Sprite* spr=Collision_getSprite(runner->dataWin,inst);
        return spr == nullptr ? (InstanceBBox){0} : Colexact_inlineBBox(spr,inst);
    }
    if (GMLReal_fabs(inst->imageAngle) <= 0.0001)
        return Colexact_sharedBBox(runner,inst);
    return Hitcheck_rotatedBBox(runner,inst);
}

// The box memo. A box is a pure function of the instance's x, y, scales, image_angle and collision sprite index,
// the runner's compatibility mode, the data's WAD version and the sprite's box inputs (HITCHECK_SPRITE_FIELDS). The
// memo serves WAD16 data only (the version is read at each lookup); any other box is computed. A slot keeps the
// instance inputs as exact bits, the box, and the generation of the sprite's inputs. That generation comes from a
// snapshot of the sprite's fields, compared with the sprite itself at every lookup (Hitcheck_skipTargets compares
// once per sprite per call: it runs no game code). So whatever writes a field (a builtin, a method or script holding
// its own pointer to one, a platform write, another runner over the same data), the next lookup sees the change,
// takes a new generation, and every slot made before it is recomputed. A slot is used only when every input equals
// what it was made from, and it then holds exactly the box hitcheckRawBBox would make now. The memo reads and writes
// nothing outside its runner's block, so it lives and dies with the runner. Slots are indexed by instance id: ids
// within 1024 of each other never share one; past that, ids differing by a multiple of 1024 take turns, which costs
// a recomputation per turn and never a wrong box. A collision sprite index Collision_getSprite refuses makes no box
// (every path reads all zero) and is never looked up, so the packed index is exact for every key.
typedef struct { uint32_t x, y, xs, ys, angleLo, angleHi, sprite; } HitcheckKey;

static inline __attribute__((always_inline)) HitcheckKey hitcheckKey(const Instance* inst, int32_t index,
                                                                     uint32_t compat) {
    _Static_assert(sizeof(inst->x) == 4 && sizeof(inst->y) == 4 && sizeof(inst->imageXscale) == 4 &&
                   sizeof(inst->imageYscale) == 4 && sizeof(inst->imageAngle) <= 8, "box memo key widths");
    HitcheckKey k;
    uint64_t angle = 0;
    memcpy(&k.x, &inst->x, 4);
    memcpy(&k.y, &inst->y, 4);
    memcpy(&k.xs, &inst->imageXscale, 4);
    memcpy(&k.ys, &inst->imageYscale, 4);
    memcpy(&angle, &inst->imageAngle, sizeof(inst->imageAngle));
    k.angleLo = (uint32_t) angle;
    k.angleHi = (uint32_t) (angle >> 32);
    k.sprite = (uint32_t) index << 1 | compat;
    return k;
}

// The runner's block, made at its first box. If the whole block can't be had, the trig cache alone (memo off); either
// failure logs HITCHECK_MEMO_OFF (tools/analysis/fallback_table.json). Other data than WAD16 gets no block: its boxes
// take neither the memo nor Hitcheck_rotatedBBox.
static __attribute__((noinline, section(".text.late.hitcheck"))) void hitcheckMakeCache(Runner* runner) {
    if (runner->dataWin->gen8.wadVersion > 16) {
        runner->hitcheckCache = HITCHECK_CACHE_OFF;
        return;
    }
    HitcheckTrig* head;
    HitcheckCache* cache = malloc(sizeof(*cache));
    if (cache != nullptr) {
        memset(cache->snap, 0xff, sizeof(cache->snap)); // index -1: no sprite
        memset(cache->memo, 0, sizeof(cache->memo));   // gen 0: never current
        head = &cache->head;
        head->gen = 1;
    } else if ((head = malloc(sizeof(*head))) != nullptr) {
        logWarn("Hitcheck: HITCHECK_MEMO_OFF UNEXPECTED: no memory for the box memo, trig cache only\n");
        head->gen = 0;
    } else {
        logWarn("Hitcheck: HITCHECK_MEMO_OFF UNEXPECTED: no memory for the box memo or the trig cache\n");
        runner->hitcheckCache = HITCHECK_CACHE_OFF;
        return;
    }
    for (unsigned i=0; i<HITCHECK_TRIG_SLOTS; ++i) head->trig[i].key=1;
    runner->hitcheckCache = head;
}

// The runner's block if its memo serves this box's data, else nullptr (the box is computed).
static inline __attribute__((always_inline)) HitcheckCache* hitcheckMemoOf(Runner* runner) {
    if (__builtin_expect(runner->hitcheckCache == nullptr, 0)) hitcheckMakeCache(runner);
    HitcheckTrig* head = runner->hitcheckCache;
    if ((void*)head == HITCHECK_CACHE_OFF || head->gen == 0 || runner->dataWin->gen8.wadVersion > 16) return nullptr;
    return (HitcheckCache*) head;
}

// A sprite's fields differ from its snapshot (or another sprite holds the snapshot): copy them under a new
// generation. When the counter wraps, every slot and snapshot made so far is retired first.
static __attribute__((noinline, section(".text.late.hitcheck"))) uint32_t hitcheckNewGen(HitcheckCache* cache,
        HitcheckSpriteSnap* e, const Sprite* spr, int32_t index) {
    if (++cache->head.gen == 0) {
        memset(cache->snap, 0xff, sizeof(cache->snap));
        memset(cache->memo, 0, sizeof(cache->memo));
        cache->head.gen = 1;
    }
    e->index = index;
    e->gen = cache->head.gen;
#define HITCHECK_COPY(f) e->f = spr->f;
    HITCHECK_SPRITE_FIELDS(HITCHECK_COPY)
#undef HITCHECK_COPY
    return e->gen;
}

// The generation of sprite index's current box inputs.
static inline __attribute__((always_inline)) uint32_t hitcheckSpriteGen(HitcheckCache* cache, const Sprite* spr,
                                                                         int32_t index) {
    HitcheckSpriteSnap* e = &cache->snap[(uint32_t) index & (HITCHECK_SNAP_SLOTS - 1u)];
#define HITCHECK_DIFFER(f) | (e->f != spr->f)
    bool differ = (e->index != index) HITCHECK_SPRITE_FIELDS(HITCHECK_DIFFER);
#undef HITCHECK_DIFFER
    if (__builtin_expect(!differ, 1)) return e->gen;
    return hitcheckNewGen(cache, e, spr, index);
}

// The collision sprite index a lookup last found valid and its generation (gen 0: none yet). Only
// Hitcheck_skipTargets, which runs no game code between its lookups, keeps one across lookups: within it neither the
// sprites' count nor their fields can change.
typedef struct { int32_t index; uint32_t gen; } HitcheckSeen;

static __attribute__((noinline, section(".text.late.hitcheck"))) const HitcheckMemo* hitcheckFill(Runner* runner,
        Instance* inst, int32_t index, uint32_t compat, uint32_t gen, HitcheckMemo* m) {
    InstanceBBox box = hitcheckRawBBox(runner, inst);
    HitcheckKey k = hitcheckKey(inst, index, compat);
    m->x = k.x; m->y = k.y; m->xs = k.xs; m->ys = k.ys; m->angleLo = k.angleLo; m->angleHi = k.angleHi;
    m->sprite = k.sprite;
    m->gen = gen;
    m->left = box.left; m->right = box.right; m->top = box.top; m->bottom = box.bottom;
    return m;
}

// The slot holding inst's current box, made if needed; nullptr if inst has no box (it then reads all zero).
static inline __attribute__((always_inline)) const HitcheckMemo* hitcheckFind(Runner* runner, HitcheckCache* cache,
        Instance* inst, uint32_t compat, HitcheckSeen* seen) {
    int32_t index = inst->maskIndex >= 0 ? inst->maskIndex : inst->spriteIndex;
    if (seen->gen == 0 || index != seen->index) {
        // The stock check (collision.h): a mask or sprite index outside the sprites makes no box on any path.
        const Sprite* spr = Collision_getSprite(runner->dataWin, inst);
        if (spr == nullptr) return nullptr;
        seen->index = index;
        seen->gen = hitcheckSpriteGen(cache, spr, index);
    }
    HitcheckKey k = hitcheckKey(inst, index, compat);
    HitcheckMemo* m = &cache->memo[inst->instanceId & (HITCHECK_MEMO_SLOTS - 1u)];
    uint32_t differ = (m->x ^ k.x) | (m->y ^ k.y) | (m->xs ^ k.xs) | (m->ys ^ k.ys) | (m->angleLo ^ k.angleLo) |
                      (m->angleHi ^ k.angleHi) | (m->sprite ^ k.sprite) | (m->gen ^ seen->gen);
    if (__builtin_expect(differ == 0, 1)) return m;
    return hitcheckFill(runner, inst, index, compat, seen->gen, m);
}

HITCHECK_LATE InstanceBBox Hitcheck_collisionBBox(Runner* runner, Instance* inst) {
    HitcheckCache* cache = hitcheckMemoOf(runner);
    if (cache == nullptr) return hitcheckRawBBox(runner, inst);
    HitcheckSeen seen = { -1, 0 };
    const HitcheckMemo* m = hitcheckFind(runner, cache, inst, runner->collisionCompatibilityMode ? 1u : 0u, &seen);
    if (m == nullptr) return (InstanceBBox){0};
    return (InstanceBBox){ .left=m->left, .right=m->right, .top=m->top, .bottom=m->bottom, .valid=true };
}

// dispatchCollisionEvents' walk of targets[idx..count) for self: the index of the first target whose pair the
// walk must test in full, count if none. Every target passed over is one the walk skips with no side effect:
// inactive, self, an invalid box or an AABB miss. The walk runs no game code until a hit, so the boxes read here
// are the ones it would make. In So Sorry's 57-ball trashball attack, 3,465 pairs a frame come down to 73 tests.
HITCHECK_LATE int32_t Hitcheck_skipTargets(Runner* runner, Instance* self, Instance* const* targets, int32_t idx,
                                           int32_t count) {
    HitcheckCache* cache = hitcheckMemoOf(runner);
    if (cache == nullptr) return idx;
    uint32_t compat = runner->collisionCompatibilityMode ? 1u : 0u;
    HitcheckSeen seen = { -1, 0 };
    const HitcheckMemo* s = hitcheckFind(runner, cache, self, compat, &seen);
    if (s == nullptr) return count; // self's box is invalid: the walk skips every pair
    GMLReal left = s->left, right = s->right, top = s->top, bottom = s->bottom;
    for (; count > idx; idx++) {
        Instance* other = targets[idx];
        if (!other->active || other == self) continue;
        const HitcheckMemo* o = hitcheckFind(runner, cache, other, compat, &seen);
        if (o == nullptr || left >= o->right || o->left >= right || top >= o->bottom || o->top >= bottom) continue;
        break;
    }
    return idx;
}

// Runner_free's final branch is redirected here after all its other cleanup.
HITCHECK_LATE void Hitcheck_freeRunner(Runner* runner) {
    if (runner->hitcheckCache != HITCHECK_CACHE_OFF) free(runner->hitcheckCache);
    free(runner);
}

// Explicit scalar ABI matches the two release GCC IPA-SRA pair clones:
// r0=dataWin, r1=compatMode, r2=a, r3=b, d0..d7=the eight bbox edges.
HITCHECK_LATE bool Hitcheck_pair(DataWin* dataWin, bool compatMode, Instance* a, Instance* b,
        GMLReal al, GMLReal ar, GMLReal at, GMLReal ab,
        GMLReal bl, GMLReal br, GMLReal bt, GMLReal bb) {
    InstanceBBox bboxA={al,ar,at,ab,true}, bboxB={bl,br,bt,bb,true};

    // Compute world-space intersection of the two AABBs
    GMLReal iLeft   = GMLReal_fmax(bboxA.left, bboxB.left);
    GMLReal iRight  = GMLReal_fmin(bboxA.right, bboxB.right);
    GMLReal iTop    = GMLReal_fmax(bboxA.top, bboxB.top);
    GMLReal iBottom = GMLReal_fmin(bboxA.bottom, bboxB.bottom);

    // AABB overlap test. Native uses identical semantics in both modern and compat for axis-aligned integer-coordinate cases (compat shifts bbox.right/bottom by -1 *and* the test by +1, which cancel).
    if (compatMode && dataWin->gen8.wadVersion <= 16) {
        // PC compares the four separating edges independently. A zero-area
        // non-precise mask can still lie strictly inside the other rectangle.
        if (bboxA.left >= bboxB.right || bboxB.left >= bboxA.right ||
            bboxA.top >= bboxB.bottom || bboxB.top >= bboxA.bottom) return false;
    } else if (iLeft >= iRight || iTop >= iBottom) return false;
#ifdef CTRPORT_FLIGHT_PLAY
    // A yellow shot past PC's end (play/shot_life.inc): only the Top's whole rows rowLo..rowHi of a shown instance.
    double rowLo = 0.0, rowHi = 0.0;
    int32_t shotRows = CtrPlay_stream(ctrPlayFlight) && ctrPlayFlightRunner->dataWin == dataWin
                           ? CtrPlay_shotPairRows(a, b, &rowLo, &rowHi) : -1;
    if (shotRows == 0 ||
        (shotRows > 0 && !(GMLReal_fmax(iTop, (GMLReal) rowLo) < GMLReal_fmin(iBottom, (GMLReal) (rowHi + 1.0)))))
        return false;
#endif

    Sprite* sprA = Collision_getSprite(dataWin, a);
    Sprite* sprB = Collision_getSprite(dataWin, b);
    if (sprA == nullptr || sprB == nullptr) return false;

    bool preciseA = Collision_hasFrameMasks(sprA);
    bool preciseB = Collision_hasFrameMasks(sprB);

    // Neither sprite precise? Then we need to check if either side is a rotated sepMasks==2 sprite, in which case the loose AABB engulfs space the rotated rect doesn't, and we need OBB-vs-OBB SAT to match native SeparatingAxisCollisionBox.
    if (!preciseA && !preciseB) {
        bool needSatA = Collision_obbNeedsSAT(sprA, a);
        bool needSatB = Collision_obbNeedsSAT(sprB, b);
        if (!needSatA && !needSatB) return true;

        InstanceOBB obbA = Collision_instanceOBB(sprA, a);
        InstanceOBB obbB = Collision_instanceOBB(sprB, b);

        // Compute the 4 world corners of each OBB. Indices: 0=(lx0,ly0), 1=(lx1,ly0), 2=(lx0,ly1), 3=(lx1,ly1).
        GMLReal ax[4], ay[4], bx[4], by[4];
        GMLReal lxA[2] = {obbA.lx0, obbA.lx1}, lyA[2] = {obbA.ly0, obbA.ly1};
        GMLReal lxB[2] = {obbB.lx0, obbB.lx1}, lyB[2] = {obbB.ly0, obbB.ly1};
        repeat(2, i) {
            repeat(2, j) {
                int k = j * 2 + i;
                ax[k] = obbA.x + obbA.cs * lxA[i] + obbA.sn * lyA[j];
                ay[k] = obbA.y - obbA.sn * lxA[i] + obbA.cs * lyA[j];
                bx[k] = obbB.x + obbB.cs * lxB[i] + obbB.sn * lyB[j];
                by[k] = obbB.y - obbB.sn * lxB[i] + obbB.cs * lyB[j];
            }
        }

        // SAT: 4 axes (each OBB has 2 unique edge normals). axes[0]/[1] are A's local-x/local-y in world space, axes[2]/[3] are B's.
        GMLReal axes[4][2] = {
            { obbA.cs, -obbA.sn },
            { obbA.sn,  obbA.cs },
            { obbB.cs, -obbB.sn },
            { obbB.sn,  obbB.cs }
        };
        repeat(4, axIdx) {
            GMLReal nx = axes[axIdx][0], ny = axes[axIdx][1];
            GMLReal aMin = ax[0]*nx + ay[0]*ny, aMax = aMin;
            GMLReal bMin = bx[0]*nx + by[0]*ny, bMax = bMin;
            for (int j = 1; 4 > j; j++) {
                GMLReal pa = ax[j]*nx + ay[j]*ny;
                GMLReal pb = bx[j]*nx + by[j]*ny;
                if (pa < aMin) aMin = pa; else if (pa > aMax) aMax = pa;
                if (pb < bMin) bMin = pb; else if (pb > bMax) bMax = pb;
            }
            if (aMax <= bMin || bMax <= aMin) return false;
        }
        return true;
    }

    // Pixel scan over the AABB intersection.
    // Modern: floor..ceil with exclusive upper bound, sample pixel centers (+0.5).
    // Compatibility: truncated int range with inclusive upper bound, sample pixel corners (no +0.5).
    int32_t startX, endX, startY, endY;
    GMLReal sampleOffset;
    if (compatMode) {
        startX = (int32_t) iLeft;
        endX   = (int32_t) iRight;
        startY = (int32_t) iTop;
        endY   = (int32_t) iBottom;
        sampleOffset = 0.0;
    } else {
        startX = (int32_t) GMLReal_floor(iLeft);
        endX   = (int32_t) GMLReal_ceil(iRight);
        startY = (int32_t) GMLReal_floor(iTop);
        endY   = (int32_t) GMLReal_ceil(iBottom);
        sampleOffset = 0.5;
    }

#ifdef CTRPORT_FLIGHT_PLAY
    if (shotRows > 0) { // the scan's rows, after its rounding, cut to the Top's
        if (startY < (int32_t) rowLo) startY = (int32_t) rowLo;
        int32_t last = (int32_t) rowHi + (compatMode ? 0 : 1);
        if (endY > last) endY = last;
    }
#endif
    int64_t cols = (int64_t) endX - startX + (compatMode ? 1 : 0);
    int64_t rows = (int64_t) endY - startY + (compatMode ? 1 : 0);
    if (0 >= cols || 0 >= rows) return false;
    return Collision_scanPixelsLate(sprA, a, sprB, b, startX, cols, startY, rows, sampleOffset);
}


HITCHECK_LATE bool Hitcheck_instancesOverlapPrecise(Runner* runner, Instance* a, Instance* b,
        InstanceBBox aa, InstanceBBox bb) {
    return Hitcheck_pair(runner->dataWin, runner->collisionCompatibilityMode, a, b,
        aa.left, aa.right, aa.top, aa.bottom, bb.left, bb.right, bb.top, bb.bottom);
}
#endif
