// Declared Split play changes: the contract is in play_change.h.
#include "play/play_change.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef CTR_PLAY_CORE_ONLY // the tests build the core alone (tools/aot/test_play_change_host.py)
#include "data_win.h"
#include "gml_array.h"
#include "instance.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#include "utils.h"
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_M0B) && defined(CTRPORT_FLIGHT_PLAY)
#include "z_composestep.h"
#endif
#ifdef CTRPORT_OMEGASTEP
#include "play/omega_step.h"
#endif
#endif

#ifdef CTR_PLAY_NO_TABLE
const CtrPlayTable CtrPlay_table = {0, nullptr};
const CtrPlayTable CtrPlay_catalog = {0, nullptr};
const CtrPlayMadDummyNames CtrPlay_madDummyNames = {
    .boss = "", .missile = "", .lip = "", .left = "", .right = "",
};
const CtrFlightTransits CtrPlay_transits = {0, nullptr};
const CtrFlightReentries CtrPlay_reentries = {0, nullptr};
#endif

uint64_t CtrPlay_digest(const uint8_t* bytes, uint32_t length) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (uint32_t i = 0; length > i; i++) h = (h ^ bytes[i]) * 0x100000001B3ull;
    return h;
}

int32_t CtrPlay_pets(const CtrPlayGroup* group, int32_t hinge) {
    int64_t n = 2 * ((int64_t) group->a + (int64_t) group->b * hinge) + group->d;
    return (int32_t) (n / (2 * (int64_t) group->d));
}

int32_t CtrPlay_splitValue(const CtrPlayFight* fight, const CtrPlaySite* site, int32_t hinge) {
    return site->pc + fight->step * CtrPlay_pets(&fight->groups[site->group], hinge);
}

bool CtrPlay_wholeNumber(double d, int32_t* out) {
    // Finite, integral and representable, or no whole number (a NaN fails the first test).
    if (!(d >= -2147483648.0 && 2147483647.0 >= d) || (double) (int32_t) d != d) return false;
    *out = (int32_t) d;
    return true;
}

static uint32_t readWord(const uint8_t* p) {
    uint32_t w;
    memcpy(&w, p, sizeof(w));
    return w;
}

static void writeWord(uint8_t* p, uint32_t w) {
    memcpy(p, &w, sizeof(w));
}

static void say(const CtrPlayEnv* env, const char* line) {
    if (env->log != nullptr) env->log(env->ctx, line);
}

static const uint8_t** slotOf(const CtrPlayEnv* env, const CtrPlayFight* f, uint32_t i) {
    const CtrPlayEntry* e = &f->entries[i];
    return env->code(env->ctx, e->codeIndex, e->name, e->length);
}

static bool holding(const CtrPlayState* st) {
    return st->block != nullptr || st->suspect != nullptr;
}

// The copies and the unsafe finding belong to one store; a call with another store's environment is not about them.
static bool foreign(const CtrPlayState* st, const CtrPlayEnv* env) {
    return holding(st) && st->store != env->store;
}

static void dropBlock(CtrPlayState* st, const CtrPlayEnv* env) {
    env->release(env->ctx, st->block);
    st->fight = nullptr;
    st->block = nullptr;
    st->pointed = 0;
    st->hinge = -1;
    st->tainted = false;
    memset(st->own, 0, sizeof(st->own));
    memset(st->at, 0, sizeof(st->at));
    if (st->suspect == nullptr) st->store = nullptr;
}

// The copies' sites hold the words of hinge h, or PC's words when h is negative. The copies are this module's alone.
static void writeCopies(CtrPlayState* st, int32_t h) {
    const CtrPlayFight* f = st->fight;
    for (uint32_t i = 0; f->siteCount > i; i++) {
        const CtrPlaySite* s = &f->sites[i];
        uint32_t w = s->word;
        if (h >= 0) w = (s->word & 0xFFFF0000u) | (uint32_t) (uint16_t) (int16_t) CtrPlay_splitValue(f, s, h);
        writeWord(st->block + st->at[s->entry] + s->offset, w);
    }
    st->hinge = h;
}

enum { BYTES_PC, BYTES_UNRESOLVED, BYTES_NOT_PC };

// What entry i of f runs now (through `slot`), against the builder's: BYTES_UNRESOLVED when the store has no such
// entry (index, name, length) or it is not where a copy can be made from (alignment, a site window outside it),
// BYTES_NOT_PC when a site or the digest is not the builder's. `line` says which, for anything but BYTES_PC.
static int checkEntry(const CtrPlayFight* f, uint32_t i, const uint8_t** slot, char* line, size_t room) {
    const CtrPlayEntry* e = &f->entries[i];
    const uint8_t* b = slot != nullptr ? *slot : nullptr;
    if (b == nullptr || (e->length & 3u) != 0 || ((uintptr_t) b & 3u) != 0) {
        snprintf(line, room, "Play %08x: entry %d (%s) is not the builder's: missing, renamed, or another length or offset",
                 (unsigned) f->id, (int) e->codeIndex, e->name);
        return BYTES_UNRESOLVED;
    }
    for (uint32_t k = 0; f->siteCount > k; k++) {
        const CtrPlaySite* s = &f->sites[k];
        if (s->entry != i) continue;
        if ((s->offset & 3u) != 0 || 8 > e->length || s->offset > e->length - 8) {
            snprintf(line, room, "Play %08x: site %u is outside its entry (%s)", (unsigned) f->id, (unsigned) k, e->name);
            return BYTES_UNRESOLVED;
        }
    }
    for (uint32_t k = 0; f->siteCount > k; k++) {
        const CtrPlaySite* s = &f->sites[k];
        if (s->entry != i) continue;
        uint32_t w = readWord(b + s->offset), n = readWord(b + s->offset + 4);
        if (w != s->word || n != s->next) {
            snprintf(line, room, "Play %08x: site %u (%s +0x%04x) holds %08x %08x, not PC's %08x %08x", (unsigned) f->id,
                     (unsigned) k, e->name, (unsigned) s->offset, (unsigned) w, (unsigned) n, (unsigned) s->word, (unsigned) s->next);
            return BYTES_NOT_PC;
        }
    }
    uint64_t d = CtrPlay_digest(b, e->length);
    if (d != e->digest) {
        snprintf(line, room, "Play %08x: entry %d (%s) digests %08x%08x, not the builder's", (unsigned) f->id, (int) e->codeIndex,
                 e->name, (unsigned) (d >> 32), (unsigned) d);
        return BYTES_NOT_PC;
    }
    return BYTES_PC;
}

// The finding as the caller shows it (the fatal screen's text): which fight (room and group), which entry and what,
// logged when it is new or changes.
static void unsafeFinding(CtrPlayState* st, const CtrPlayEnv* env, const CtrPlayFight* f, const char* finding) {
    char why[sizeof(st->why)], line[sizeof(st->why) + 40];
    snprintf(why, sizeof(why), "%s (the fight of room %d, group %d); Original cannot be shown", finding, (int) f->room,
             (int) f->group);
    if (strcmp(why, st->why) == 0) return;
    memcpy(st->why, why, sizeof(why));
    snprintf(line, sizeof(line), "%s; UNSAFE: the game must not step\n", st->why);
    say(env, line);
}

// The entries of f were found running bytes that are not the builder's: unsafe until each runs bytes that are
// (checked at each call by recheck, so the finding lasts exactly as long as it is true).
static void suspect(CtrPlayState* st, const CtrPlayEnv* env, const CtrPlayFight* f, const char* finding) {
    st->suspect = f;
    st->store = env->store;
    unsafeFinding(st, env, f, finding);
}

static CtrPlayOutcome recheck(CtrPlayState* st, const CtrPlayEnv* env) {
    if (st->suspect == nullptr) return CTR_PLAY_ORIGINAL;
    const CtrPlayFight* f = st->suspect;
    char line[200];
    for (uint32_t i = 0; f->entryCount > i; i++) {
        if (checkEntry(f, i, slotOf(env, f, i), line, sizeof(line)) != BYTES_PC) {
            unsafeFinding(st, env, f, line); // what is wrong now, by entry
            return CTR_PLAY_UNSAFE;
        }
    }
    snprintf(line, sizeof(line), "Play %08x: every entry runs the builder's bytes again\n", (unsigned) f->id);
    say(env, line);
    st->suspect = nullptr;
    st->why[0] = 0;
    if (st->block == nullptr) st->store = nullptr;
    return CTR_PLAY_ORIGINAL;
}

// True when every changed entry runs its copy (the block's address is ours, so no other store can hold it).
static bool held(const CtrPlayState* st, const CtrPlayEnv* env) {
    const CtrPlayFight* f = st->fight;
    for (uint32_t i = 0; f->entryCount > i; i++) {
        if ((st->pointed & (1u << i)) == 0) return false;
        const uint8_t** slot = slotOf(env, f, i);
        if (slot == nullptr || *slot != st->block + st->at[i]) return false;
    }
    return true;
}

CtrPlayOutcome CtrPlay_restore(CtrPlayState* st, const CtrPlayEnv* env) {
    if (foreign(st, env)) {
        // Another store: nothing of it is ours. The held copies get PC's words back (our block only) and are kept.
        if (st->block != nullptr && st->hinge >= 0) writeCopies(st, -1);
        return CTR_PLAY_ORIGINAL;
    }
    if (st->block != nullptr) {
        const CtrPlayFight* f = st->fight;
        char line[220];
        // 1. PC's words back into the copies: from here each copy is, byte for byte, its entry's own code.
        if (st->hinge >= 0) writeCopies(st, -1);
        // 2. Each entry that still runs its copy goes back to its own bytes.
        bool elsewhere = false;
        for (uint32_t i = 0; f->entryCount > i; i++) {
            if ((st->pointed & (1u << i)) == 0) continue;
            const uint8_t** slot = slotOf(env, f, i);
            if (slot == nullptr) continue; // not shown either way: kept, and tried again at the next call
            if (*slot == st->block + st->at[i]) {
                *slot = st->own[i];
            } else {
                snprintf(line, sizeof(line), "Play %08x: %s no longer runs its copy; left as it is\n", (unsigned) f->id,
                         f->entries[i].name);
                say(env, line);
                elsewhere = true;
            }
            st->pointed &= ~(1u << i);
        }
        if (st->pointed == 0) {
            // After a copy failed its digest, or an entry was pointed elsewhere by someone else, what each entry runs
            // now must be shown to be the builder's (recheck, below) before Original holds.
            bool check = st->tainted || elsewhere;
            dropBlock(st, env);
            if (check && st->suspect == nullptr) {
                st->suspect = f; // recheck (below) says which entry, if any, runs bytes that are not the builder's
                st->store = env->store;
            }
        } else {
            // 3. An entry that cannot be pointed back yet: Original holds while its copy is PC's code, digest checked.
            for (uint32_t i = 0; f->entryCount > i; i++) {
                if ((st->pointed & (1u << i)) == 0) continue;
                if (CtrPlay_digest(st->block + st->at[i], f->entries[i].length) != f->entries[i].digest) {
                    if (!st->tainted) {
                        snprintf(line, sizeof(line), "Play %08x: %s still runs its copy, which is NOT PC's code", (unsigned) f->id,
                                 f->entries[i].name);
                        unsafeFinding(st, env, f, line);
                    }
                    st->tainted = true; // never run as Split again; dropped once the entry is back (2. above)
                    return CTR_PLAY_UNSAFE;
                }
            }
            snprintf(line, sizeof(line), "Play %08x: an entry still runs its copy, which holds PC's code (digest checked); tried again at the next call\n",
                     (unsigned) f->id);
            say(env, line);
        }
    }
    return recheck(st, env);
}

void CtrPlay_release(CtrPlayState* st, const CtrPlayEnv* env) {
    if (foreign(st, env)) return; // another store's data: neither is written or freed
    CtrPlay_restore(st, env);
    // The store is being freed: nothing runs the copies after this.
    if (st->block != nullptr) dropBlock(st, env);
    st->suspect = nullptr;
    st->store = nullptr;
    st->why[0] = 0;
    st->room = -1;
    st->refused = false;
    st->foreignSaid = false;
}

static CtrPlayOutcome veto(CtrPlayState* st, const CtrPlayEnv* env, const char* line) {
    CtrPlayOutcome o = CtrPlay_restore(st, env);
    say(env, line); // once a room: a refused fight returns before it comes here
    st->refused = true;
    return o;
}

// Makes the copies for hinge h and points the entries at them; a veto if any entry or site is not the builder's.
static CtrPlayOutcome attach(CtrPlayState* st, const CtrPlayEnv* env, const CtrPlayFight* f, int32_t h) {
    char line[240], here[200], unresolved[200], notPc[200];
    const uint8_t** slot[CTR_PLAY_ENTRIES_MAX];
    uint32_t total = 0;
    if (f->entryCount == 0 || f->entryCount > CTR_PLAY_ENTRIES_MAX) {
        snprintf(line, sizeof(line), "Play %08x: %u entries; the fight stays Original\n", (unsigned) f->id, (unsigned) f->entryCount);
        return veto(st, env, line);
    }
    for (uint32_t i = 0; f->siteCount > i; i++) {
        if (f->sites[i].entry >= f->entryCount) {
            snprintf(line, sizeof(line), "Play %08x: site %u is outside its entry; the fight stays Original\n", (unsigned) f->id, (unsigned) i);
            return veto(st, env, line);
        }
    }
    unresolved[0] = notPc[0] = 0;
    for (uint32_t i = 0; f->entryCount > i; i++) {
        slot[i] = slotOf(env, f, i);
        int k = checkEntry(f, i, slot[i], here, sizeof(here));
        if (k == BYTES_UNRESOLVED && unresolved[0] == 0) snprintf(unresolved, sizeof(unresolved), "%s", here);
        if (k == BYTES_NOT_PC && notPc[0] == 0) snprintf(notPc, sizeof(notPc), "%s", here);
        total += f->entries[i].length;
    }
    if (unresolved[0] != 0) {
        // The table does not describe this store: a safe veto (nothing of it was ever written).
        snprintf(line, sizeof(line), "%s; the fight stays Original\n", unresolved);
        return veto(st, env, line);
    }
    if (notPc[0] != 0) {
        // The table describes this store, but what an entry runs is not the builder's: Original is not PC's either.
        suspect(st, env, f, notPc);
        snprintf(line, sizeof(line), "Play %08x: Split refused\n", (unsigned) f->id);
        return veto(st, env, line);
    }
    uint8_t* block = (uint8_t*) env->alloc(env->ctx, total);
    if (block == nullptr) {
        snprintf(line, sizeof(line), "Play %08x: no memory for %u bytes of copies; the fight stays Original\n", (unsigned) f->id, (unsigned) total);
        return veto(st, env, line);
    }
    uint32_t at = 0;
    for (uint32_t i = 0; f->entryCount > i; i++) {
        memcpy(block + at, *slot[i], f->entries[i].length);
        st->own[i] = *slot[i];
        st->at[i] = at;
        at += f->entries[i].length;
    }
    st->store = env->store;
    st->fight = f;
    st->block = block;
    st->pointed = 0;
    st->tainted = false;
    writeCopies(st, h);
    for (uint32_t i = 0; f->entryCount > i; i++) {
        *slot[i] = block + st->at[i];
        st->pointed |= 1u << i;
    }
    return CTR_PLAY_SPLIT;
}

// What the entries run, nothing changed.
static CtrPlayOutcome now(const CtrPlayState* st, const CtrPlayEnv* env) {
    if (foreign(st, env)) return CTR_PLAY_ORIGINAL;
    if (st->suspect != nullptr || st->tainted) return CTR_PLAY_UNSAFE;
    if (st->block == nullptr || 0 > st->hinge) return CTR_PLAY_ORIGINAL;
    return held(st, env) ? CTR_PLAY_SPLIT : CTR_PLAY_UNSAFE;
}

CtrPlayOutcome CtrPlay_frame(CtrPlayState* st, const CtrPlayTable* table, const CtrPlayEnv* env, uint32_t playId, int32_t hinge) {
    char line[200];
    // Between Steps only: a run of an entry holds its pointer for the run (VM_beginEventRun), a frame for the call.
    if (env->running != nullptr && env->running(env->ctx)) {
        say(env, "Play: called while game code runs; nothing changed\n");
        return now(st, env);
    }
    if (foreign(st, env)) {
        // Another runner's data while this one's copies or finding are held: nothing of either changes but the held
        // copies' words (PC's again); the other runner stays Original until this one is detached or called again.
        CtrPlay_restore(st, env);
        if (!st->foreignSaid) {
            snprintf(line, sizeof(line), "Play %08x: called with another runner's code while this one's is held; Original until CtrPlay_detach\n",
                     (unsigned) (st->block != nullptr ? st->fight->id : st->suspect->id));
            say(env, line);
            st->foreignSaid = true;
        }
        return CTR_PLAY_ORIGINAL;
    }
    st->foreignSaid = false;
    bool entered = env->room != st->room;
    if (entered) {
        CtrPlay_restore(st, env);
        st->room = env->room;
        st->refused = false;
    } else if (st->block != nullptr && st->hinge >= 0 && st->fight->groupVar == nullptr && st->fight->flight == nullptr) {
        // Room nudges change paired operations on game state. The applied settings are held for the room,
        // but the renderer can lose its admission mid-room. Keep both operations on the entry's mode.
        playId = st->fight->id;
        hinge = st->hinge;
    }
    if (playId == 0) return CtrPlay_restore(st, env);
    if (st->refused) return CtrPlay_restore(st, env);
    const CtrPlayFight* f = nullptr;
    for (uint32_t i = 0; table->count > i; i++) {
        if (table->fights[i].id == playId) f = &table->fights[i];
    }
    if (f == nullptr) {
        snprintf(line, sizeof(line), "Play %08x: no such play in this build; the fight stays Original\n", (unsigned) playId);
        return veto(st, env, line);
    }
    int32_t group = f->group; // a room's own play (no groupVar: a nudge) is its room alone, as flightHere's
    bool known = f->groupVar == nullptr || env->global(env->ctx, f->groupVar, &group);
    if (f->room != env->room || !known || f->group != group) {
        snprintf(line, sizeof(line), "Play %08x: room %d group %d%s is not the play's (room %d group %d); the fight stays Original\n",
                 (unsigned) playId, (int) env->room, (int) group, known ? "" : " (not a whole number)", (int) f->room, (int) f->group);
        return veto(st, env, line);
    }
    if (!entered && f->groupVar == nullptr && f->flight == nullptr && st->fight != f) {
        snprintf(line, sizeof(line), "Play %08x: room nudge not admitted at entry; the room stays Original\n", (unsigned) playId);
        return veto(st, env, line);
    }
    if (f->hingeMin > hinge || hinge > f->hingeMax) {
        snprintf(line, sizeof(line), "Play %08x: hinge %d is outside %d..%d; the fight stays Original\n", (unsigned) playId,
                 (int) hinge, (int) f->hingeMin, (int) f->hingeMax);
        return veto(st, env, line);
    }
    // The fast path: copies this module made, every entry on them, none failed a check.
    if (st->block != nullptr && st->fight == f && !st->tainted && st->suspect == nullptr && held(st, env)) {
        if (st->hinge != hinge) writeCopies(st, hinge);
        return CTR_PLAY_SPLIT;
    }
    CtrPlayOutcome o = CtrPlay_restore(st, env);
    if (o == CTR_PLAY_UNSAFE) {
        snprintf(line, sizeof(line), "Play %08x: an entry may run code that is not PC's; Split refused\n", (unsigned) playId);
        return veto(st, env, line);
    }
    if (st->block != nullptr) {
        snprintf(line, sizeof(line), "Play %08x: the last copies are still run; the fight stays Original\n", (unsigned) playId);
        return veto(st, env, line);
    }
    return attach(st, env, f, hinge);
}

#ifndef CTR_PLAY_CORE_ONLY
// ===[ The runner's environment ]===

static RValue* varOf(Runner* runner, Instance* inst, const char* name) {
    VMContext* vm = runner->vmContext;
    if (vm == nullptr || inst == nullptr) return nullptr;
    ptrdiff_t slot = shgeti(vm->varNameMap, (char*) name);
    if (0 > slot) return nullptr;
    return IntRValueHashMap_findSlot(&inst->selfVars, (int32_t) vm->varNameMap[slot].value);
}

static bool runnerGlobal(void* ctx, const char* name, int32_t* out) {
    Runner* runner = (Runner*) ctx;
    VMContext* vm = runner->vmContext;
    if (vm == nullptr || vm->globalScopeInstance == nullptr) return false;
    RValue* value = varOf(runner, vm->globalScopeInstance, name);
    if (value == nullptr) return false;
    if (value->type == RVALUE_INT32) {
        *out = value->int32;
        return true;
    }
    return value->type == RVALUE_REAL && CtrPlay_wholeNumber((double) value->real, out);
}

static const uint8_t** runnerCode(void* ctx, int32_t index, const char* name, uint32_t length) {
    Runner* runner = (Runner*) ctx;
    DataWin* dw = runner->dataWin;
    if (0 > index || (uint32_t) index >= dw->code.count) return nullptr;
    CodeEntry* code = &dw->code.entries[index];
    if (!code->present || code->name == nullptr || strcmp(code->name, name) != 0 || code->offset != 0 || code->length != length) return nullptr;
    // Loaded once and kept (DataWin_loadCodeBytes): every run of the entry reads this pointer (DataWin_codeBytes).
    DataWin_codeBytes(dw, code);
    return &code->bytecode;
}

static bool runnerRunning(void* ctx) {
    VMContext* vm = ((Runner*) ctx)->vmContext;
    return vm != nullptr && (vm->currentCodeName != nullptr || vm->callDepth != 0);
}

static void* runnerAlloc(void* ctx, uint32_t size) {
    (void) ctx;
    return malloc(size);
}

static void runnerRelease(void* ctx, void* block) {
    (void) ctx;
    free(block);
}

static void runnerLog(void* ctx, const char* line) {
    (void) ctx;
    logError("%s", line);
}

#if defined(__3DS__) && defined(CTRPORT_TARGET_O3DS) && defined(CTRPORT_FLIGHT_PLAY)
#define CTR_PLAY_STATE_BSS __attribute__((section(".bss.play_state_late")))
#else
#define CTR_PLAY_STATE_BSS
#endif
static CtrPlayState ctrPlayState CTR_PLAY_STATE_BSS;
static bool ctrPlayStateInitialized CTR_PLAY_STATE_BSS;

static void initPlayState(void) {
    if (ctrPlayStateInitialized) return;
    ctrPlayState.hinge = -1;
    ctrPlayState.room = -1;
    ctrPlayStateInitialized = true;
}

static CtrPlayEnv runnerEnv(Runner* runner) {
    CtrPlayEnv env = {runner->currentRoomIndex, runner->dataWin, runnerGlobal, runnerCode, runnerRunning,
                      runnerAlloc, runnerRelease, runnerLog, runner};
    return env;
}

#ifdef CTRPORT_FLIGHT_PLAY
#include "play/maddummy_cotton.h"
#include "play/hinge_transit.h" // its k on G45's hidden travel (maddummy.inc madDummyHiddenLead)

typedef struct {
    int32_t boss, missile, knife, tear, lip, left, right, juice, destroy;
    bool selected, borderRefused;
    int32_t cotton, cottonSpawner, cottonFloor, cottonSoul, cottonEndStep, siner;
    int32_t cottonHoldFrame;
    uint32_t cottonWinner; // Previous winning birth ID, never a saved forecast result.
    double cottonAttack;
    bool cottonReady, cottonTurn, cottonClosing, cottonBoxRefused, cottonPullReported, finalSpeechHeld;
    float finaleLift;
} CtrPlayMadDummy;

typedef struct {
    int32_t madDummyCoastUntil;
    float madDummyExitDirection;
    float cottonStockX, cottonStockY;
    float cottonFieldX, cottonFieldY, cottonExitSpeed; // cottonExitSpeed: speed on its last box exit (cottonExitMotion)
    uint8_t cottonFlight;
    bool madDummyAtLip;
    bool madDummyBoxed; // a rocket's or cotton's mask has touched the box (madDummyExitBoost, cottonExitMotion)
    bool madDummyDisplaced; // the exit boost has moved this rocket (held until it resolves)
    bool cottonOutsideBox, cottonEligibleInsideBox, cottonCloseCandidate, cottonPulled;
    // The position before this Step's motion pass (hinge transit or G45 rockets). Only hinge transit uses the
    // rest: its original velocity, low byte of that Step's frame plus one, and flags (declared birth, law, boost).
    float transitX0, transitY0, transitVx, transitVy;
    uint8_t transitFrame, transitFlags;
    // the stream re-entry (reentryMotion): the twin's y, then its vertical speed where it reached the lip; a free tear
    // has no twin and keeps its added fall speed in fallExtra instead; its stage
    union { struct { float twinY, twinVspeed; }; float fallExtra; };
    uint8_t reentry; // CtrPlayReentryStage
    // stretch transit (play/shot_stretch.inc): where the motion pass alone (PC) would have the shot, and the pose
    // (vspeed, image_yscale) it holds once that place first meets its target's box (0: not yet)
    float stretchPcY, stretchVs, stretchYs;
    uint8_t stretchState;
    // A yellow shot's tail's Steps (play/shot_life.inc; its copy is the adapter's, CtrPlay_tailLatch)
    uint8_t tailSteps;
} CtrPlayProjectile;

typedef struct {
    uint32_t key; // instance id, within the admitted runner and room
    CtrPlayProjectile value;
} CtrPlayTracked;

// The offset of a reaction child's Top copy, keyed by instance id within this flight.
typedef struct {
    uint32_t key;
    float value;
} CtrPlayReaction;

// One Step's script births (before Create), then only the live instances whose projected approach is omitted.
typedef struct CtrOpeningBirth {
    const Instance* inst;
    int32_t object;
    float start, approach;
    union { float speed; uint32_t row; }; // destroy-time speed until the seal groups this birth
    bool own, safe;
} CtrOpeningBirth;
typedef struct {
    const Instance* maker;
    int32_t due;
    CtrOpeningBirth* births;
    const Instance** cuts;
} CtrOpening;

#include "play/omega_life.h"
typedef struct {
    CtrFlightEncounter flight;
    CtrPlayMadDummy dummy;
    CtrPlayTracked* objects;
    CtrLifeState life; // Omega's lifetimes (play/omega_life.h)
    bool reentryLipRefused; // a re-entry lip outage is latched (counted once)
    CtrPlayReaction* reactions;
    CtrOpening opening;
} CtrPlayBattle;
static void openingForget(CtrOpening* opening, const Instance* instance);
static void lifeEnter(Runner* runner, CtrPlayBattle* battle);
static void lifeForget(Runner* runner, CtrPlayBattle* battle, const Instance* instance);

// A re-entry projectile's progress: its twin not yet started, the twin falling, the twin at the lip (its state kept),
// then the projectile done: joined at the lip, or refused.
enum CtrPlayReentryStage { REENTRY_BORN, REENTRY_TWIN, REENTRY_TWIN_AT_LIP, REENTRY_DONE };

// Only the entry latch exists before admission. Initialize and publish the battle after validating its declaration.
static struct {
    const Runner* runner;
    const CtrPlayFight* fight;
    int32_t hinge, enteredFrame;
    CtrFlightDecline declined;
    bool reported;
} ctrPlayEntry CTR_PLAY_STATE_BSS;
const Runner* ctrPlayFlightRunner CTR_PLAY_STATE_BSS;
CtrFlightEncounter* ctrPlayFlight CTR_PLAY_STATE_BSS;

static CtrPlayProjectile* projectileFor(CtrPlayBattle* battle, const Instance* instance) {
    if (!battle || !battle->objects) return nullptr;
    CtrPlayTracked* entry = hmgetp_null(battle->objects, instance->instanceId);
    return entry ? &entry->value : nullptr;
}

static void trackFlight(CtrPlayBattle* battle, const Instance* instance) {
    hmput(battle->objects, instance->instanceId, ((CtrPlayProjectile){0}));
}

void CtrPlay_trackFlight(Runner* runner, const Instance* instance) {
    trackFlight((CtrPlayBattle*)CtrPlay_flight(runner), instance);
}

void CtrPlay_forgetFlight(Runner* runner, const Instance* instance) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle) return;
    if (battle->objects) (void)hmdel(battle->objects, instance->instanceId);
    if (battle->reactions) (void)hmdel(battle->reactions, instance->instanceId);
    if (battle->opening.maker || battle->opening.cuts) openingForget(&battle->opening, instance);
    lifeForget(runner, battle, instance);
    if (CtrPlay_tailDrop) CtrPlay_tailDrop(instance); // its tail's copy, if it had one
}

void CtrPlay_copyFlight(Runner* runner, const Instance* source, const Instance* copy) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    // Copy only the bounds mark, as instance_copy did with the embedded state.
    if (projectileFor(battle, source)) trackFlight(battle, copy);
}

bool CtrPlay_tracksFlight(const Runner* runner, const Instance* instance) {
    return projectileFor((CtrPlayBattle*)CtrPlay_flight(runner), instance) != nullptr;
}

static float madDummyFieldRoomTop(const Runner* runner, CtrPlayBattle* battle, const Instance* instance);

float CtrPlay_roomTop(const Runner* runner, const Instance* instance) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!projectileFor(battle, instance)) return 0;
    return battle->dummy.selected ? madDummyFieldRoomTop(runner, battle, instance) : battle->flight.roomTop;
}

const CtrPlayFight* CtrPlay_entryFight(const Runner* runner) {
    return ctrPlayEntry.runner == runner ? ctrPlayEntry.fight : nullptr;
}

bool CtrPlay_flightAllowed(const Runner* runner, uint32_t play) {
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    return !fight || fight->id != play || ctrPlayEntry.declined == CTR_FLIGHT_ENTERS;
}

// The class of a decline in the encounter's counters (CtrPlay_reportFlightFallbacks): expected where the player's own
// settings or the declaration leave PC gameplay, unexpected otherwise. The census line's
// class is tools/compose/test_m0b_names.py's. Layout preset C is unexpected: its legacy Split is gone,
// so a fight in C plays in Original layout.
static bool flightDeclineExpected(CtrFlightDecline why) {
    return why == CTR_FLIGHT_ORIGINAL || why == CTR_FLIGHT_MODE_OFF || why == CTR_FLIGHT_NO_CENTRE ||
           why == CTR_FLIGHT_TARGETS_REFUSED;
}

static void refuseFlightRule(Runner* runner, const char* reason) {
    CtrFlightEncounter* flight = CtrPlay_flight(runner);
    ++flight->unexpectedRefusals;
    logInfo("Flight rule refusal unexpected: G%d room %d frame %d: %s\n",
            (int)flight->fight->group, (int)runner->currentRoomIndex, (int)runner->frameCount, reason);
}

// One line at the fight's first decline, with its room, its game frame and its census name
// (tools/compose/test_m0b_names.py), counted by class. `what` names the missing piece for PLACEMENT (the object) and
// DATA_ABSENT (the game data the declaration needs); nullptr otherwise.
static void declineFlightWhat(Runner* runner, CtrFlightDecline why, const char* what) {
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    if (!fight || ctrPlayEntry.declined != CTR_FLIGHT_ENTERS || CtrPlay_flight(runner) || why == CTR_FLIGHT_ENTERS) return;
    ctrPlayEntry.declined = why;
    ctrPlayFlightRunner = nullptr;
    int g = (int) fight->group, room = (int) runner->currentRoomIndex, frame = (int) runner->frameCount;
    switch (why) {
    case CTR_FLIGHT_LEGACY_C:
        logInfo("G%d play change off: layout preset C, room %d (game frame %d; M0B_FLIGHT_LEGACY_C)\n", g, room, frame);
        break;
    case CTR_FLIGHT_ORIGINAL:
        logInfo("G%d play change off: Original layout, room %d (game frame %d; M0B_FLIGHT_ORIGINAL)\n", g, room, frame);
        break;
    case CTR_FLIGHT_MODE_OFF:
    case CTR_FLIGHT_NO_BACKEND:
        logInfo("G%d play change off: %s, room %d (game frame %d; M0B_FLIGHT_UNCOMPOSED)\n", g,
                why == CTR_FLIGHT_MODE_OFF ? "composed layout disabled" : "flight layout backend unavailable", room, frame);
        break;
    case CTR_FLIGHT_NOT_ADMITTED:
        logInfo("G%d play change off: encounter scene did not admit its declared play, room %d (game frame %d; "
                "M0B_FLIGHT_NOT_ADMITTED)\n", g, room, frame);
        break;
    case CTR_FLIGHT_PACK_LOST:
        logInfo("G%d play change off: composed layout pack unavailable, room %d (game frame %d; M0B_FLIGHT_PACK_LOST)\n",
                g, room, frame);
        break;
    case CTR_FLIGHT_NO_STATE:
        logInfo("G%d play change off: composed layout state not allocated, room %d (game frame %d; M0B_FLIGHT_NO_STATE)\n",
                g, room, frame);
        break;
    case CTR_FLIGHT_EARLY_GENERATOR:
    case CTR_FLIGHT_EARLY_PROJECTILE:
        logInfo("G%d play change off: scene not admitted before %s creation, room %d (game frame %d; "
                "M0B_FLIGHT_EARLY_BIRTH)\n", g, why == CTR_FLIGHT_EARLY_GENERATOR ? "generator" : "projectile", room, frame);
        break;
    case CTR_FLIGHT_EARLY_CLOSE_GENERATOR:
        logInfo("G%d play change off: scene not admitted before close-trigger generator creation, room %d (game frame %d; "
                "M0B_FLIGHT_EARLY_CLOSE_GENERATOR)\n", g, room, frame);
        break;
    case CTR_FLIGHT_NO_CENTRE:
        logInfo("G%d play change off: visible-art centre unavailable (dx 0), room %d (game frame %d; M0B_FLIGHT_NO_CENTRE)\n",
                g, room, frame);
        break;
    case CTR_FLIGHT_CLOSE_MISMATCH:
        logInfo("G%d play change off: close predicate does not match the declared game event, room %d (game frame %d; "
                "M0B_FLIGHT_CLOSE_MISMATCH)\n", g, room, frame);
        break;
    case CTR_FLIGHT_FLOOR_REFUSED:
        logInfo("G%d play change off: actor floor copy refused at admission, room %d (game frame %d; "
                "M0B_FLIGHT_FLOOR_REFUSED)\n", g, room, frame);
        break;
    case CTR_FLIGHT_PLACEMENT:
        logInfo("G%d play change off: admission placement requires one live instance of %s, room %d (game frame %d; "
                "M0B_FLIGHT_PLACEMENT)\n", g, what != nullptr ? what : "an object", room, frame);
        break;
    case CTR_FLIGHT_TARGETS_REFUSED:
    case CTR_FLIGHT_NO_TARGETS:
        logInfo("G%d play change off: Split targets not ready at the first admission Step (%s), class %s, room %d (game frame "
                "%d; M0B_FLIGHT_NO_TARGETS)\n", g,
                why == CTR_FLIGHT_TARGETS_REFUSED ? "the display settings refuse them" : "not made or not begun this frame",
                why == CTR_FLIGHT_TARGETS_REFUSED ? "expected" : "unexpected", room, frame);
        break;
    default: // CTR_FLIGHT_DATA_ABSENT
        logInfo("G%d play change off: %s absent from game data, room %d (game frame %d; M0B_FLIGHT_DATA_ABSENT)\n", g,
                what != nullptr ? what : "a declared object or variable", room, frame);
        break;
    }
}

void CtrPlay_declineFlight(Runner* runner, CtrFlightDecline why) {
    declineFlightWhat(runner, why, nullptr);
}

#include "play/maddummy.inc"
#include "play/maddummy_cotton.inc"
#include "play/maddummy_tear.inc"
#include "play/hinge_transit.inc"
// hinge_transit.inc's declared state: the rule's instance variable on the first live instance of its object (as GML's
// object.var reads it), equal to the rule's whole number; false with no such instance or variable.
static HT_CODE bool hingeTransitGate(Runner* runner, const CtrFlightTransit* t) {
    Instance** list = runner->instancesByObject[t->gateObject];
    for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
        Instance* inst = list[i];
        if (!inst->active || inst->destroyed) continue;
        const RValue* v = varOf(runner, inst, t->gateVar);
        int32_t n = 0;
        return v != nullptr && (v->type == RVALUE_INT32 ? v->int32 == t->gateValue
                                                        : v->type == RVALUE_REAL && CtrPlay_wholeNumber((double)v->real, &n) &&
                                                              n == t->gateValue);
    }
    return false;
}

// The hinge transit's three entry points, all in its late section so that no earlier function grows (UT strict
// layout): runner.c's same-size calls name the first two in place of CtrPlay_trackFlight and of CtrPlay_madDummyMotion's
// two motion phases, and the adapter's teardown calls (ctr_m0b.inc, endFlight) name the third, CtrPlay_reportFlight, in
// place of CtrPlay_reportFlightFallbacks. Each calls the original by its assembler name: no inlining, so the original
// keeps its bytes and place, and stays referenced. The third is defined right after CtrPlay_reportFlightFallbacks:
// GCC emits a function after its callees, so endFlight (and its callers) keep their place in the object's order.
void htTrackFlight(Runner* runner, const Instance* instance) __asm__("CtrPlay_trackFlight");
void htMadDummyMotion(Runner* runner, enum MadDummyMissilePhase phase) __asm__("CtrPlay_madDummyMotion");
void htReportFlightFallbacks(Runner* runner) __asm__("CtrPlay_reportFlightFallbacks");
// A birth of a declared creator (runner.c createScriptInstance): tracked as CtrPlay_trackFlight tracks it, then flagged
// born, the only way a projectile becomes the rule's (a copy or a placement is tracked by trackFlight alone).
HT_CODE void CtrPlay_trackBirth(Runner* runner, const Instance* instance) {
    htTrackFlight(runner, instance);
    CtrPlayProjectile* p = projectileFor((CtrPlayBattle*)CtrPlay_flight(runner), instance);
    if (p) p->transitFlags = HT_BORN;
}
// The stream re-entry (the wrapping stream), defined after the release code.
static void reentryMotion(Runner* runner, CtrPlayBattle* battle, enum MadDummyMissilePhase phase);
static void reentryReport(Runner* runner, const CtrFlightEncounter* e);
// The motion phases (runner.c G45_BEFORE_MOTION and G45_AFTER_MOTION): a flight with no Mad Dummy runs the hinge
// transit's phase until it resolves to no rule (one compare per Step after that), then a declared stream re-entry;
// any other goes on as before.
HT_CODE void CtrPlay_flightMotion(Runner* runner, enum MadDummyMissilePhase phase) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (battle && !battle->dummy.selected) {
        if (battle->flight.transitState != HT_NONE) hingeTransitMotion(runner, battle, phase);
        reentryMotion(runner, battle, phase);
        return;
    }
    htMadDummyMotion(runner, phase);
}

static float madDummyFieldRoomTop(const Runner* runner, CtrPlayBattle* battle, const Instance* instance) {
    if (instance->objectIndex != battle->dummy.cotton && instance->objectIndex != battle->dummy.missile)
        return battle->flight.roomTop;
    MadDummyView view;
    return madDummyView((Runner*)runner, battle, &view) ? fminf(battle->flight.roomTop, view.top) : battle->flight.roomTop;
}

bool CtrPlay_madDummyDeferCleanup(Runner* runner, Instance* shot) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    return battle && battle->dummy.selected && shot->objectIndex == battle->dummy.cotton &&
           cottonDeferCleanup(runner, battle, shot);
}

// A fight is its room and group; a room's own play (groupVar NULL, group -1: Flowey's room fight) is its room alone.
static bool flightHere(Runner* runner, const CtrPlayFight* f) {
    int32_t group;
    return f->room == runner->currentRoomIndex &&
           (f->groupVar == NULL || (runnerGlobal(runner, f->groupVar, &group) && group == f->group));
}

void CtrPlay_madDummyMotion(Runner* runner, enum MadDummyMissilePhase phase) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle || !battle->dummy.selected) return;
    madDummyMissile(runner, battle, phase);
    if (phase == G45_AFTER_MOTION) {
        madDummyCotton(runner, battle);
        madDummyFinaleStep(runner, battle);
    }
}

#ifdef __3DS__
#define PLAY_APPEND_CODE __attribute__((noipa, section(".text_playappend")))
#define PLAY_APPEND_DATA __attribute__((section(".rodata_playappend_in_text")))
#else
#define PLAY_APPEND_CODE
#define PLAY_APPEND_DATA
#endif

static const CtrPlayFight* flightForRoom(Runner* runner) {
    for (uint32_t i = 0; i < CtrPlay_catalog.count; ++i) {
        const CtrPlayFight* f = &CtrPlay_catalog.fights[i];
        if (f->flight && flightHere(runner, f)) return f;
    }
    return nullptr;
}

// The first composed Draw may follow room creation. Capture the preset now.
// An explicit admission refusal or an affected birth before admission closes
// that window for the rest of the room. Once admitted, both halves stay bound.
static void endFlight(Runner* runner) {
    if (ctrPlayEntry.runner != runner) return;
    CtrPlay_reportFlight(runner);
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    ctrPlayFlight = nullptr;
    ctrPlayFlightRunner = nullptr;
    ctrPlayLifeRunner = nullptr;
    memset(&ctrPlayEntry, 0, sizeof(ctrPlayEntry));
    if (battle) {
        hmfree(battle->life.marks); arrfree(battle->life.aid.births);
        hmfree(battle->objects);
        hmfree(battle->reactions);
        arrfree(battle->opening.births);
        arrfree(battle->opening.cuts);
        arrfree(battle->flight.lifeMetPairs);
        free(battle);
    }
}

void CtrPlay_reset(Runner* runner) {
    if (ctrPlayStateInitialized && (!holding(&ctrPlayState) || ctrPlayState.store == runner->dataWin)) {
        CtrPlayEnv env = runnerEnv(runner);
        // A reset or room change keeps the store alive. Retain and verify any
        // copies that could still be referenced before running room code.
        CtrPlayOutcome out = CtrPlay_restore(&ctrPlayState, &env);
        requireMessage(out != CTR_PLAY_UNSAFE, CtrPlay_unsafeWhy());
        ctrPlayState.room = -1;
        ctrPlayState.refused = false;
    }
    endFlight(runner);
    if (CtrPlay_entryEnding) CtrPlay_entryEnding(runner); // the adapter's battle of the entry that ended (play_change.h)
}

void CtrPlay_enterRoom(Runner* runner) {
#ifdef CTRPORT_OMEGASTEP
    OmegaStep_enterRoom(runner);
#endif
    CtrPlay_reset(runner);
    if (ctrPlayEntry.runner) return;
    const CtrPlayFight* fight = flightForRoom(runner);
    if (!fight) return;

    ctrPlayEntry.runner = runner;
    ctrPlayEntry.fight = fight;
    ctrPlayEntry.enteredFrame = runner->frameCount;
    ctrPlayFlightRunner = runner;
    CtrFlightDecline why = CtrPlay_entrySettings(&ctrPlayEntry.hinge);
    if (why == CTR_FLIGHT_ENTERS && fight->group == 20 && fight->flight->dx == 0) why = CTR_FLIGHT_NO_CENTRE;
    CtrPlay_declineFlight(runner, why);
}

// At room-draw admission no game event is running. Validate the entire set
// before mutating even one pose. No instance bucket changes during translation.
static bool checkPlacement(Runner* runner, const CtrFlightPlan* plan) {
    for (uint32_t i = 0; i < plan->placementCount; ++i) {
        int32_t obj = plan->placement[i];
        Instance** list = (uint32_t)obj < runner->dataWin->objt.count ? runner->instancesByExactObject[obj] : NULL;
        if (arrlen(list) != 1 || !list[0]->active || list[0]->destroyed) {
            char what[48];
            snprintf(what, sizeof(what), "object %d", (int)obj);
            declineFlightWhat(runner, CTR_FLIGHT_PLACEMENT, what);
            return false;
        }
    }
    return true;
}

static void placeExisting(Runner* runner, CtrPlayBattle* battle, const CtrFlightPlan* plan) {
    for (uint32_t i = 0; i < plan->placementCount; ++i) {
        Instance* inst = runner->instancesByExactObject[plan->placement[i]][0];
        float dy = battle->flight.roomTop;
        inst->x += plan->dx;
        inst->xstart += plan->dx;
        inst->xprevious += plan->dx;
        inst->y += dy;
        inst->ystart += dy;
        inst->yprevious += dy;
#if defined(CTRPORT_M0B) || defined(ENABLE_M0REC)
        inst->xprevious2 += plan->dx;
        inst->yprevious2 += dy;
#endif
        trackFlight(battle, inst);
        SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        logInfo("G%d admission frame %d: object %d at %.1f %.1f, home %.1f %.1f\n",
                (int)battle->flight.fight->group, (int)runner->frameCount, (int)inst->objectIndex,
                (double)inst->x, (double)inst->y, (double)inst->xstart, (double)inst->ystart);
    }
}

static bool bindClose(Runner* runner, const CtrFlightClose* close, const uint8_t** branch) {
    if (!close) return true;
    const uint8_t** bytes = runnerCode(runner, close->codeIndex, close->entry, close->length);
    if (!bytes || !*bytes || close->length < 4 || close->offset > close->length - 4 ||
        CtrPlay_digest(*bytes, close->length) != close->digest) {
        CtrPlay_declineFlight(runner, CTR_FLIGHT_CLOSE_MISMATCH);
        return false;
    }
    *branch = *bytes + close->offset;
    return true;
}

static bool madDummyFieldHoldClose(Runner* runner, CtrPlayBattle* battle, Instance* actor) {
    CtrFlightEncounter* e = &battle->flight;
    const double phase = RValue_toReal(Instance_getSelfVar(actor, e->fight->flight->close->selector));
    if (phase >= 14 && phase <= 17.5) return madDummyMissileInFlight(runner, battle, actor, false);
    if (battle->dummy.cottonTurn) return madDummyCottonHold(runner, battle, actor);
    return CtrFlight_holdClose(&e->releaseFrame, runner->frameCount, e->closeExtra);
}

bool CtrPlay_holdClose(Runner* runner, Instance* actor) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle) return false;
    CtrFlightEncounter* e = &battle->flight;
    const CtrFlightClose* close = e->fight->flight->close;
    if (!close || !actor || actor->objectIndex != close->object) return false;
    if (battle->dummy.selected) return madDummyFieldHoldClose(runner, battle, actor);
    return CtrFlight_holdClose(&e->releaseFrame, runner->frameCount, e->closeExtra);
}

bool CtrPlay_holdFlightBranch(Runner* runner, const uint8_t* branch) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle || !battle->flight.closeBranch) return false;
    Instance* actor = runner->vmContext->currentInstance;
    if (branch == battle->flight.closeBranch) return CtrPlay_holdClose(runner, actor);
    if (!battle->dummy.selected || !actor || actor->objectIndex != battle->dummy.boss ||
        branch != battle->flight.closeBranch + CTR_G45_FINAL_SPEECH - CTR_G45_ORDINARY_CLOSE) return false;
    return madDummyFinalSpeech(runner, battle, actor);
}

static bool admitMadDummyField(Runner* runner, CtrPlayMadDummy* dummy,
                               const CtrFlightPlan* plan, const uint8_t* branch) {
    static const uint8_t speechWord[4] = {0x10, 0, 0, 0xb8};
    const CtrFlightClose* close = plan->close;
    if (!madDummyEnter(runner, dummy) || !madDummyCottonEnter(runner, dummy) ||
        !madDummyFinaleEnter(runner, dummy, plan)) return false;
    if (!branch || close->offset != CTR_G45_ORDINARY_CLOSE || close->length < CTR_G45_FINAL_SPEECH + 4 ||
        memcmp(branch + CTR_G45_FINAL_SPEECH - CTR_G45_ORDINARY_CLOSE, speechWord, sizeof(speechWord)) != 0) {
        CtrPlay_declineFlight(runner, CTR_FLIGHT_CLOSE_MISMATCH);
        return false;
    }
    return true;
}

static void startMadDummyField(Runner* runner, CtrPlayBattle* battle) {
    static const char admitted[] = "G45 play admitted: field point 11, room %d frame %d hinge %d\n";
    logInfo(admitted, (int)battle->flight.fight->room, (int)runner->frameCount, (int)battle->flight.hinge);
}

static bool admitFlight(Runner* runner, const CtrPlayFight* fight, int32_t hinge) {
    const CtrFlightPlan* plan = fight->flight;
    const uint8_t* closeBranch = nullptr;
    CtrPlayMadDummy dummy = {0};
    if (!bindClose(runner, plan->close, &closeBranch) || !checkPlacement(runner, plan) ||
        (fight->group == 45 && !admitMadDummyField(runner, &dummy, plan, closeBranch))) return false;

    CtrPlayBattle* battle = calloc(1, sizeof(*battle));
    if (!battle) {
        CtrPlay_declineFlight(runner, CTR_FLIGHT_NO_STATE);
        return false;
    }
    battle->flight = (CtrFlightEncounter){
        .fight = fight, .hinge = hinge, .closeBranch = closeBranch,
        .roomTop = -(plan->baseRows + hinge) * plan->roomPerRow,
        .releaseFrame = -1,
    };
    battle->dummy = dummy;
    placeExisting(runner, battle, plan);
    ctrPlayFlight = &battle->flight; lifeEnter(runner, battle);
    if (battle->dummy.selected) startMadDummyField(runner, battle);
    return true;
}

static CtrPlayOutcome flightFrame(Runner* runner, uint32_t id, int32_t hinge) {
    const CtrPlayFight* f = CtrPlay_entryFight(runner);
    if (ctrPlayEntry.declined != CTR_FLIGHT_ENTERS) return CTR_PLAY_ORIGINAL;
    CtrFlightEncounter* e = CtrPlay_flight(runner);
    if (hinge == ctrPlayEntry.hinge && hinge >= f->hingeMin && hinge <= f->hingeMax) {
        if (id == f->id) return e || admitFlight(runner, f, hinge) ? CTR_PLAY_SPLIT : CTR_PLAY_ORIGINAL;
        if (!id && !e) return CTR_PLAY_ORIGINAL;
    }
    snprintf(ctrPlayState.why, sizeof(ctrPlayState.why),
             "Flight %08x room %d group %d entered Split at hinge %d, admission %08x hinge %d",
             (unsigned) f->id, (int) f->room, (int) f->group,
             (int) ctrPlayEntry.hinge, (unsigned) id, (int) hinge);
    return CTR_PLAY_UNSAFE;
}

uint32_t CtrPlay_flightRequest(const Runner* runner, uint32_t requested) {
    const CtrFlightEncounter* e = CtrPlay_flight(runner);
    return requested == 0 && e ? e->fight->id : requested;
}

void CtrPlay_flightDrawFallback(Runner* runner, const char* route, const char* reason, bool expected) {
    CtrFlightEncounter* e = CtrPlay_flight(runner);
    if (!e) return;
    uint32_t count = expected ? ++e->expectedDraws : ++e->unexpectedDraws;
    if (!CtrFlight_logFallback(count)) return;
    logInfo("Flight draw fallback %s: %s, G%d room %d frame %d play %08x (encounter count %u): %s\n",
            expected ? "expected" : "unexpected", route, (int)e->fight->group, (int)e->fight->room,
            (int)runner->frameCount, (unsigned)e->fight->id, (unsigned)count, reason);
}

void CtrPlay_flightIntervalEnded(Runner* runner, int32_t room, uint32_t play, const char* reason, bool expected) {
    CtrFlightEncounter* e = CtrPlay_flight(runner);
    if (!e || e->fight->room != room || e->fight->id != play) return;
    uint32_t count = expected ? ++e->expectedEnds : ++e->unexpectedEnds;
    if (!CtrFlight_logFallback(count)) return;
    logInfo("Flight interval end %s: %s, G%d room %d frame %d; play %08x stays latched (encounter count %u)\n",
            expected ? "expected" : "unexpected", reason, (int)e->fight->group, (int)room,
            (int)runner->frameCount, (unsigned)play, (unsigned)count);
}

void CtrPlay_reportFlightFallbacks(Runner* runner) {
    if (!runner || ctrPlayEntry.runner != runner || ctrPlayEntry.reported) return;
    ctrPlayEntry.reported = true;
    const CtrPlayFight* fight = ctrPlayEntry.fight;
    CtrFlightEncounter empty = {0};
    const CtrFlightEncounter* e = CtrPlay_flight(runner);
    if (!e) e = &empty;
    bool refused = ctrPlayEntry.declined != CTR_FLIGHT_ENTERS;
    bool expected = refused && flightDeclineExpected(ctrPlayEntry.declined);
    logInfo("Flight fallback summary: expected refusals %u draws %u interval ends %u interpreted Draws %u; "
            "unexpected refusals %u draws %u interval ends %u; G%d room %d entered at frame %d; "
            "expected " COTTON_SOUL_CONSUMED_BEFORE_EXIT " %u\n",
            (unsigned)expected, (unsigned)e->expectedDraws,
            (unsigned)e->expectedEnds, (unsigned)e->interpretedDraws,
            (unsigned)(e->unexpectedRefusals + (refused && !expected)), (unsigned)e->unexpectedDraws,
            (unsigned)e->unexpectedEnds, (int)fight->group, (int)fight->room,
            (int)ctrPlayEntry.enteredFrame, (unsigned)e->cottonSoulConsumedBeforeExit);
}
static void lifeReport(Runner* runner, const CtrPlayBattle* battle);
// The encounter's teardown summary, then the hinge transit's line for a flight with a rule and Omega's lifetimes' line,
// once (the summary's own once: ctrPlayEntry.reported, set by its first call).
HT_CODE void CtrPlay_reportFlight(Runner* runner) {
    bool first = runner && ctrPlayEntry.runner == runner && !ctrPlayEntry.reported;
    htReportFlightFallbacks(runner);
    const CtrFlightEncounter* e = first ? CtrPlay_flight(runner) : nullptr;
    if (e && e->transit) hingeTransitReport(runner, e);
    if (e) reentryReport(runner, e);
    if (e) lifeReport(runner, (const CtrPlayBattle*)e);
}

static PLAY_APPEND_CODE bool finishBirth(Runner* runner, const CtrFlightPlan* plan, const CtrFlightBirth* b,
                                       Instance* creator, CtrFlightEncounter* e, GMLReal* x, GMLReal* y) {
    if (b->inherit && !projectileFor((CtrPlayBattle*)e, creator)) return false;
    if (!e) {
        CtrPlay_declineFlight(runner, CTR_FLIGHT_EARLY_PROJECTILE);
        return false;
    }
    if (b->companion) {
        static const char reason[] PLAY_APPEND_DATA = "fixed start requires one live companion";
        Instance** list = runner->instancesByExactObject[b->companion - 1];
        if (arrlen(list) != 1 || !list[0]->active || list[0]->destroyed) {
            refuseFlightRule(runner, reason);
            return false;
        }
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_M0B)
        if (e->fight->group == 95) CtrM0b_armG95Huff(runner, creator);
#endif
        // Move the existing SOUL and the box's Create position. The stock
        // movement, contacts and destination are not translated.
        Instance* inst = list[0];
        inst->y += plan->dy;
        SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
        *y += plan->dy;
        return false; // a movable box, not a tracked projectile
    }
    if (!b->inherit) {
        *x += plan->dx;
        *y += e->roomTop + plan->dy;
    }
    return true;
}

bool CtrPlay_beforeCreate(Runner* runner, int32_t object, GMLReal* x, GMLReal* y) {
    CtrFlightEncounter* e = CtrPlay_flight(runner);
    CtrPlayBattle* battle = (CtrPlayBattle*)e;
    Instance* creator = runner->vmContext->currentInstance;
    if (!creator) return false;
    const CtrFlightPlan* plan = ctrPlayEntry.fight->flight;
    const CtrFlightClose* close = plan->close;
    if (close && creator->objectIndex == close->object && object == close->generator) {
        if (!e) {
            CtrPlay_declineFlight(runner, CTR_FLIGHT_EARLY_CLOSE_GENERATOR);
            return false;
        }
        // Capture the attack at setup. A hit or a writer may change its
        // selector before the original close predicate first becomes true.
        double attack = RValue_toReal(Instance_getSelfVar(creator, close->selector));
        int32_t countdown;
        e->closeExtra = 0;
        e->releaseFrame = -1;
        battle->dummy.cottonClosing = false;
        if (runnerGlobal(runner, plan->timerGlobal, &countdown)) {
            e->closeExtra = CtrFlight_closeExtra(close, attack, countdown, e->hinge - e->fight->hingeMin);
            battle->dummy.cottonTurn = battle->dummy.cottonReady && attack >= 0 && attack <= 5;
            battle->dummy.cottonAttack = attack;
            battle->dummy.cottonHoldFrame = -1;
        } else {
            battle->dummy.cottonTurn = false;
            refuseFlightRule(runner, "close setup timer is missing or non-integer");
        }
    }
    for (uint32_t i = 0; i < plan->deadlineCount; ++i) {
        const CtrFlightDeadline* d = &plan->deadlines[i];
        if (object != d->generator || creator->objectIndex != d->creator) continue;
        if (!e) {
            CtrPlay_declineFlight(runner, CTR_FLIGHT_EARLY_GENERATOR);
            return false;
        }
        int32_t pc;
        int32_t frames = d->pcFrames + d->extraFrames[e->hinge - e->fight->hingeMin];
        bool valid = runnerGlobal(runner, plan->timerGlobal, &pc) &&
            CtrFlight_setDeadline(e, d, creator->instanceId, runner->frameCount, pc, frames);
        if (valid) {
            RValue* timer = varOf(runner, runner->vmContext->globalScopeInstance, plan->timerGlobal);
            if (timer->type == RVALUE_REAL) timer->real = (GMLReal) frames;
            else timer->int32 = frames;
        } else {
            refuseFlightRule(runner, "generator deadline timer differs from the declaration");
        }
        return false;
    }
    for (uint32_t i = 0; i < plan->birthCount; ++i) {
        const CtrFlightBirth* b = &plan->births[i];
        if (object != b->object || creator->objectIndex != b->creator) continue;
        if (e && battle->dummy.selected && object == battle->dummy.knife)
            madDummyKnifeSpawn(runner, battle, creator, y);
        return finishBirth(runner, plan, b, creator, e, x, y);
    }
    return false;
}


bool CtrPlay_originalRoomSettled(const Runner* runner) {
    return ctrPlayStateInitialized && ctrPlayState.room == runner->currentRoomIndex &&
           !holding(&ctrPlayState) && CtrPlay_entryFight(runner) == nullptr;
}
#endif

CtrPlayOutcome CtrPlay_onBattleFrame(Runner* runner, uint32_t playId, int32_t hinge) {
    initPlayState();
    bool holding = ctrPlayState.block != nullptr || ctrPlayState.suspect != nullptr;
    if (runner == nullptr || runner->dataWin == nullptr) return holding ? CTR_PLAY_UNSAFE : CTR_PLAY_ORIGINAL;
#ifdef CTRPORT_FLIGHT_PLAY
    const CtrPlayFight* fight = CtrPlay_entryFight(runner);
    if (fight) {
        CtrFlightEncounter* e = CtrPlay_flight(runner);
        playId = CtrPlay_flightRequest(runner, playId);
        uint32_t copyId = fight->entryCount && ctrPlayEntry.declined == CTR_FLIGHT_ENTERS &&
                          playId == fight->id && hinge == ctrPlayEntry.hinge ? playId : 0;
        if (holding || copyId) {
            CtrPlayEnv env = runnerEnv(runner);
            CtrPlayOutcome copied = CtrPlay_frame(&ctrPlayState, &CtrPlay_table, &env, copyId, hinge);
            if (copied == CTR_PLAY_UNSAFE) return copied;
            if (copyId && copied != CTR_PLAY_SPLIT) {
                if (e) {
                    snprintf(ctrPlayState.why, sizeof(ctrPlayState.why),
                             "G%d lost its translated actor floor after admission", (int)e->fight->group);
                    return CTR_PLAY_UNSAFE;
                }
                CtrPlay_declineFlight(runner, CTR_FLIGHT_FLOOR_REFUSED);
                return CTR_PLAY_ORIGINAL;
            }
        }
        CtrPlayOutcome out = flightFrame(runner, playId, hinge);
        e = CtrPlay_flight(runner);
        if (copyId && out == CTR_PLAY_SPLIT && !e->actorFloorEntry) {
            e->actorFloorEntry = (uint32_t)fight->entries[0].codeIndex + 1;
            ++e->interpretedDraws;
            logInfo("G%d actor floor: interpreting translated Draw %d at hinge %d (expected)\n",
                    (int)e->fight->group, (int)e->fight->entries[0].codeIndex, (int)hinge);
        }
        if (copyId && out != CTR_PLAY_SPLIT) {
            CtrPlayEnv env = runnerEnv(runner);
            if (CtrPlay_restore(&ctrPlayState, &env) == CTR_PLAY_UNSAFE) return CTR_PLAY_UNSAFE;
        }
        return out;
    }
    if (playId) {
        const CtrPlayFight* f = CtrPlay_catalog.fights;
        for (uint32_t left = CtrPlay_catalog.count; left != 0; --left, ++f) {
            if (f->flight && playId == f->id) {
                snprintf(ctrPlayState.why, sizeof(ctrPlayState.why),
                         "Flight %08x room %d group %d was not selected at room entry",
                         (unsigned) f->id, (int) f->room, (int) f->group);
                return CTR_PLAY_UNSAFE;
            }
        }
    }
#endif
    // Original's every Step: no copies and no finding held, nothing to put back.
    if (playId == 0 && !holding) {
        if (ctrPlayState.room != runner->currentRoomIndex) ctrPlayState.room = runner->currentRoomIndex, ctrPlayState.refused = false;
        return CTR_PLAY_ORIGINAL;
    }
    CtrPlayEnv env = runnerEnv(runner);
    return CtrPlay_frame(&ctrPlayState, &CtrPlay_table, &env, playId, hinge);
}

const char* CtrPlay_unsafeWhy(void) {
    return ctrPlayState.why;
}

void CtrPlay_detach(Runner* runner) {
    if (runner == nullptr || runner->dataWin == nullptr) return;
    initPlayState();
    CtrPlayEnv env = runnerEnv(runner);
    CtrPlay_release(&ctrPlayState, &env);
#ifdef CTRPORT_FLIGHT_PLAY
    endFlight(runner);
#endif
}

#ifdef CTRPORT_PLAY_TEST
// FNV-1a 32 (the watch's string values).
static uint32_t fnv32(const char* text) {
    uint32_t h = 0x811C9DC5u;
    for (const unsigned char* p = (const unsigned char*) text; *p != 0; p++) h = (h ^ *p) * 0x01000193u;
    return h;
}

static int32_t envInt(const char* name, int32_t otherwise) {
    const char* v = getenv(name);
    return v != nullptr && *v != 0 ? (int32_t) strtol(v, nullptr, 10) : otherwise;
}

#ifdef CTRPORT_FLIGHT_PLAY
CtrFlightDecline CtrPlay_entrySettings(int32_t* hinge) {
    *hinge = envInt("CTRPORT_PLAY_HINGE", 75);
    int32_t preset = envInt("CTRPORT_PLAY_SPLIT", 0);
    if (preset == 1) return CTR_FLIGHT_ENTERS;
    return preset == 2 ? CTR_FLIGHT_LEGACY_C : CTR_FLIGHT_ORIGINAL;
}
#endif

static int32_t globalOr(Runner* runner, const char* name, int32_t otherwise) {
    int32_t v = otherwise;
    return runnerGlobal(runner, name, &v) ? v : otherwise;
}

// The play gate's watch ($CTRPORT_PLAY_WATCH, words): each time global.mnfight comes back to 0 (a turn ends) and at
// each room change, one "Play watch:" line with the room and each word's value, so two runs whose frames do not line
// up can be compared turn by turn. A word is a global ("hp"), a global's element ("flag[141]"), a digest of a global
// array ("#flag": its length and an FNV-1a of its values), or the first instance's variable ("obj_x.var", with [i]).
// $CTRPORT_PLAY_WATCH_ON (a global's name) adds a line at each change of that global too.
static double watchNumber(RValue v, uint32_t* hash) {
    switch (v.type) {
        case RVALUE_REAL: return (double) v.real;
        case RVALUE_INT32: return v.int32;
#ifndef NO_RVALUE_INT64
        case RVALUE_INT64: return (double) v.int64;
#endif
        case RVALUE_BOOL: return v.int32 != 0;
        case RVALUE_STRING:
            if (hash != nullptr && v.string != nullptr) *hash = fnv32(v.string);
            return 0.0 / 0.0;
        default: return 0.0 / 0.0;
    }
}

static void watchWord(Runner* runner, const char* word, char* out, size_t room) {
    char name[64];
    const char* dot = strchr(word, '.');
    bool digest = word[0] == '#';
    const char* var = digest ? word + 1 : dot != nullptr ? dot + 1 : word;
    Instance* inst = runner->vmContext->globalScopeInstance;
    if (dot != nullptr) {
        snprintf(name, sizeof(name), "%.*s", (int) (dot - word), word);
        inst = nullptr;
        DataWin* dw = runner->dataWin;
        for (uint32_t i = 0; dw->objt.count > i && inst == nullptr; i++) {
            if (dw->objt.objects[i].name == nullptr || strcmp(dw->objt.objects[i].name, name) != 0) continue;
            Instance** list = runner->instancesByObject != nullptr ? runner->instancesByObject[i] : nullptr;
            for (ptrdiff_t k = 0; arrlen(list) > k; k++) {
                if (!list[k]->destroyed) {
                    inst = list[k];
                    break;
                }
            }
        }
    }
    const char* bracket = strchr(var, '[');
    snprintf(name, sizeof(name), "%.*s", (int) (bracket != nullptr ? bracket - var : (ptrdiff_t) strlen(var)), var);
    RValue* v = inst != nullptr ? varOf(runner, inst, name) : nullptr;
    uint32_t sh = 0;
    if (v == nullptr) {
        snprintf(out, room, " %s=none", word);
    } else if (digest) {
        GMLArray* a = v->type == RVALUE_ARRAY ? v->array : nullptr;
        int32_t n = GMLArray_length1D(a);
        uint32_t h = 0x811C9DC5u;
        for (int32_t i = 0; n > i; i++) {
            uint32_t s2 = 0;
            double d = watchNumber(GMLArray_get(a, i), &s2);
            uint8_t b[12];
            memcpy(b, &d, 8);
            memcpy(b + 8, &s2, 4);
            for (int j = 0; 12 > j; j++) h = (h ^ b[j]) * 0x01000193u;
        }
        snprintf(out, room, " %s=%d:%08x", word, (int) n, (unsigned) h);
    } else {
        RValue r = bracket != nullptr ? GMLArray_getOnArrayRef(v, (int32_t) strtol(bracket + 1, nullptr, 10)) : *v;
        double d = watchNumber(r, &sh);
        if (r.type == RVALUE_STRING) snprintf(out, room, " %s=s%08x", word, (unsigned) sh);
        else snprintf(out, room, " %s=%.17g", word, d);
    }
}

static void watch(Runner* runner) {
    static const char* words;
    static const char* on;
    static int32_t lastRoom = -2, lastFight = -2, lastOn = -2;
    if (words == nullptr) {
        words = getenv("CTRPORT_PLAY_WATCH");
        if (words == nullptr) words = "";
        on = getenv("CTRPORT_PLAY_WATCH_ON");
    }
    if (*words == 0) return;
    int32_t fight = globalOr(runner, "mnfight", -1);
    int32_t onValue = on != nullptr && *on != 0 ? globalOr(runner, on, -1) : -2;
    bool edge = runner->currentRoomIndex != lastRoom || (fight == 0 && lastFight != 0) || onValue != lastOn;
    lastRoom = runner->currentRoomIndex;
    lastFight = fight;
    lastOn = onValue;
    if (!edge) return;
    char line[2048], word[96];
    size_t at = (size_t) snprintf(line, sizeof(line), "Play watch: room %d", (int) runner->currentRoomIndex);
    for (const char* p = words; *p != 0;) {
        while (*p == ' ') p++;
        size_t n = strcspn(p, " ");
        if (n == 0) break;
        snprintf(word, sizeof(word), "%.*s", (int) n, p);
        p += n;
        if (sizeof(line) > at) watchWord(runner, word, line + at, sizeof(line) - at);
        at = strlen(line);
    }
    logInfo("%s\n", line);
}

bool CtrPlay_hostFrame(Runner* runner) {
    static int32_t split = -1, hinge, drop;
    if (0 > split) {
        split = envInt("CTRPORT_PLAY_SPLIT", 0);
        hinge = envInt("CTRPORT_PLAY_HINGE", 75);
        drop = envInt("CTRPORT_PLAY_DROP_FRAME", -1);
        logInfo("Play test: split %d, hinge %d, drop at Step %d\n", (int) split, (int) hinge, (int) drop);
    }
    watch(runner);
    uint32_t id = 0;
    if (split == 1 && (0 > drop || drop > runner->frameCount)) {
        for (uint32_t i = 0; CtrPlay_catalog.count > i; i++) {
            const CtrPlayFight* f = &CtrPlay_catalog.fights[i];
            if (flightHere(runner, f)) id = f->id;
        }
    }
    bool wasOn = ctrPlayState.block != nullptr;
    CtrPlayOutcome o = CtrPlay_onBattleFrame(runner, id, hinge);
    bool on = ctrPlayState.block != nullptr;
    if (o == CTR_PLAY_UNSAFE) {
        logError("Play test: Step %d stopped before it ran: %s\n", runner->frameCount, CtrPlay_unsafeWhy());
        return false;
    }
#ifdef CTRPORT_FLIGHT_PLAY
    // The simulated composer's route for this Step, as m0bStepRoute stamps it: composed while it passes the play's id.
    CtrFlightEncounter* routed = CtrPlay_flight(runner);
    if (routed) routed->transitRoute = (id != 0 && o == CTR_PLAY_SPLIT ? 1 : -1) * (runner->frameCount + 1);
    if (id == 0 && o == CTR_PLAY_SPLIT) {
        if (runner->frameCount == drop)
            CtrPlay_flightIntervalEnded(runner, runner->currentRoomIndex, CtrPlay_flightRequest(runner, 0),
                                        "host simulated missing compositor", true);
        CtrPlay_flightDrawFallback(runner, "host simulated missing compositor", "injected draw interruption", true);
    }
#endif
    bool ok = id == 0 || o == CTR_PLAY_SPLIT;
    if (wasOn != on || !ok) {
        static bool vetoed;
        if (ok || !vetoed) logInfo("Play test: Step %d %s\n", runner->frameCount, !ok ? "veto" : on ? "patched" : "restored");
        if (!ok) vetoed = true;
    }
    return true;
}
#endif

#ifdef CTRPORT_FLIGHT_PLAY
// ===[ Omega's lifetimes (play/omega_life.h) ]===
#include "z_utlife.h"
const Runner* ctrPlayLifeRunner CTR_PLAY_STATE_BSS;

static int32_t lifeObject(const DataWin* dw, const char* name) {
    for (uint32_t i = 0; i < dw->objt.count; ++i)
        if (dw->objt.objects[i].name && strcmp(dw->objt.objects[i].name, name) == 0) return (int32_t)i;
    return -1;
}

static int32_t lifeVar(VMContext* vm, const char* name) {
    ptrdiff_t slot = vm ? shgeti(vm->varNameMap, name) : -1;
    return slot < 0 ? -1 : (int32_t)vm->varNameMap[slot].value;
}

// At admission: the table's room and types in the loaded data, the reach from the latched hinge and the room view's
// rows. Latches ctrPlayLifeRunner; any other fight leaves it null. Off with one line (UNEXPECTED) when a type is not in
// the data, has more than one collision event (the pass's later events take a fresh snapshot, which the receipts do
// not filter) or the room has no view: every projectile then keeps PC's removal.
static void lifeEnter(Runner* runner, CtrPlayBattle* battle) {
    CtrLifeState* s = &battle->life;
    const DataWin* dw = runner->dataWin;
    int32_t room = battle->flight.fight->room;
    if (room < 0 || (uint32_t)room >= dw->room.count || !dw->room.rooms[room].name ||
        strcmp(dw->room.rooms[room].name, CTR_LIFE_ROOM) != 0)
        return;
    for (int i = 0; i < CTR_LIFE_TYPES; ++i) {
        s->object[i] = lifeObject(dw, CtrLife_types[i].name);
        if (s->object[i] < 0 || runner->flattenedCollisionEvents[s->object[i]].eventCount > 1) {
            logInfo("Omega lifetimes off: room %d, type %d not in the data or with %s: PC's removal for all "
                    "(UNEXPECTED)\n", (int)room, i, "more than one collision event");
            return;
        }
    }
    GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
    if (!camera || camera->viewHeight <= 0) {
        logInfo("Omega lifetimes off: room %d has no view: PC's removal for all (UNEXPECTED)\n", (int)room);
        return;
    }
    VMContext* vm = runner->vmContext;
    s->modeVar = lifeVar(vm, CTR_LIFE_MODE_VAR);
    s->reach = CtrLife_reach(battle->flight.hinge, camera->viewHeight / 240.0);
    ctrPlayLifeRunner = runner;

    CtrAidState* aid = &s->aid;
    aid->frame = -1;
    aid->knife = lifeObject(dw, CTR_LIFE_KNIFE);
    aid->act = lifeObject(dw, CTR_LIFE_KNIFE_ACT);
    aid->typeVar = lifeVar(vm, "type");
    aid->relXVar = lifeVar(vm, "relx");
    aid->relYVar = lifeVar(vm, "rely");
    if (aid->knife < 0 || aid->act < 0 || aid->typeVar < 0 || aid->relXVar < 0 || aid->relYVar < 0) {
        aid->knife = -1;
        refuseFlightRule(runner, "Omega band-aids: knife lattice lookups missing");
    }
    logInfo("Omega lifetimes: room %d hinge %d frame %d: %d types kept; the Bottom's lower edge at room y %d\n",
            (int)room, (int)battle->flight.hinge, (int)runner->frameCount, CTR_LIFE_TYPES,
            (int)(runner->currentRoom->height + s->reach));
}

static const CtrLifeType* lifeType(const CtrPlayBattle* battle, int32_t object) {
    for (int i = 0; i < CTR_LIFE_TYPES; ++i)
        if (battle->life.object[i] == object) return &CtrLife_types[i];
    return nullptr;
}

static uint8_t lifeMark(CtrPlayBattle* battle, const Instance* instance) {
    ptrdiff_t i = hmgeti(battle->life.marks, instance->instanceId);
    return i < 0 ? 0 : battle->life.marks[i].value;
}

static void lifeSetMark(CtrPlayBattle* battle, const Instance* instance, uint8_t mark) {
    hmput(battle->life.marks, instance->instanceId, mark);
}

// The box the collision pass reads (as madDummyMissileMask, the Old build's assembly routing covers only runner.c's
// own callers).
static inline InstanceBBox lifeBox(Runner* runner, Instance* instance) {
#if defined(ENABLE_WAD16)
    return Hitcheck_collisionBBox(runner, instance);
#else
    return Collision_computeBBox(runner, instance);
#endif
}

// runner.c's Outside Room pass, per object before its instances: PC's own pass for a type the table removes there
// (its test against the room, as runner.c's), taken as receipts; then the object's lower bound.
int32_t CtrPlay_lifeOutside(Runner* runner, int32_t object, Instance** bucket, int32_t count, int32_t roomWidth,
                            int32_t roomHeight) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    const CtrLifeType* t = battle ? lifeType(battle, object) : nullptr;
    if (!t || !(t->kinds & CTR_LIFE_OUTSIDE)) return roomHeight;
    for (int32_t i = 0; i < count; ++i) {
        Instance* inst = bucket[i];
        if (!inst->active) continue;
        InstanceBBox bbox = UTLIFE_OUTSIDE_ROOM_BBOX(runner, inst);
        float roomTop = CtrPlay_roomTop(runner, inst);
        bool outside = bbox.valid
            ? (0 > bbox.right || bbox.left > roomWidth || roomTop > bbox.bottom || bbox.top > roomHeight)
            : (0 > inst->x || inst->x > roomWidth || roomTop > inst->y || inst->y > roomHeight);
        int32_t mode = 0;
        if ((t->kinds & CTR_LIFE_MEMORY) && battle->life.modeVar >= 0) {
            double m = RValue_toReal(Instance_getSelfVar(inst, battle->life.modeVar));
            mode = m == 0.0 ? 0 : m == 1.0 ? 1 : 2;
        }
        uint8_t was = lifeMark(battle, inst), mark = CtrLife_outside(t, was, outside, mode);
        battle->life.hidden += (mark & CTR_LIFE_HIDDEN) && !(was & CTR_LIFE_HIDDEN);
        battle->life.gone += (mark & CTR_LIFE_DESTROYED) && !(was & CTR_LIFE_DESTROYED);
        if (mark != was) lifeSetMark(battle, inst, mark);
    }
    return CtrLife_bottom(t, roomHeight, battle->life.reach);
}

static bool aidLive(const Instance* inst) { return inst && inst->active && !inst->destroyed; }

static bool aidOfType(const CtrAidState* aid, Instance* inst, int type) {
    return aidLive(inst) && inst->objectIndex == aid->knife &&
           RValue_toReal(Instance_getSelfVar(inst, aid->typeVar)) == type;
}

// The ACT's own collision switches to the deleted centre knife via with(other.id). A foreign destroy, inherited
// event, or another lattice cell cannot claim the vacancy. This observes the normal destroy, never holds it.
static void aidRememberVacancy(Runner* runner, CtrAidState* aid, Instance* inst) {
    const VMContext* vm = runner->vmContext;
    const EnvFrame* with = vm->envStack;
    const Instance* act = vm->otherInstance;
    if (aid->converted || vm->currentEventType != EVENT_COLLISION ||
        vm->currentEventObjectIndex != aid->act || vm->currentEventSubtype != aid->knife ||
        vm->currentInstance != inst || !with || with->savedInstance != act || with->savedOtherInstance != inst ||
        !aidLive(act) || act->objectIndex != aid->act || !aidOfType(aid, inst, 0) ||
        RValue_toReal(Instance_getSelfVar(inst, aid->relXVar)) != 0 ||
        RValue_toReal(Instance_getSelfVar(inst, aid->relYVar)) != 0)
        return;
    if (!aid->actId) {
        aid->actId = act->instanceId;
    } else if (!aid->ambiguous) {
        aid->ambiguous = true;
        refuseFlightRule(runner, "Omega band-aids: more than one ACT centre destroyed");
    }
}

// Runner_destroyInstance: only hold a declared projectile's own threshold removal in its own normal Step.
bool CtrPlay_lifeKeeps(Runner* runner, Instance* instance) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle) return false;
    if (instance->objectIndex == battle->life.aid.knife) {
        aidRememberVacancy(runner, &battle->life.aid, instance);
        return false;
    }
    const VMContext* vm = runner->vmContext;
    if (vm->currentEventType != EVENT_STEP || vm->currentEventSubtype != STEP_NORMAL ||
        vm->currentInstance != instance || vm->currentEventObjectIndex != instance->objectIndex) return false;
    const CtrLifeType* t = lifeType(battle, instance->objectIndex);
    if (!t || !(t->kinds & CTR_LIFE_STEP)) return false;
    InstanceBBox box = lifeBox(runner, instance);
    if (!CtrLife_keepStep(t, instance->y, box.valid, box.top, runner->currentRoom->height, battle->life.reach))
        return false;
    lifeSetMark(battle, instance, CtrLife_held(lifeMark(battle, instance)));
    ++battle->life.held;
    return true;
}

// Each axis comes from a peer with the centre's wrapped offset on that axis. For Draw (whiteSprite >= 0),
// an unshaken knife already has the right world coordinate: the alarm that reveals the field repositions ACT
// after Step saves its history but before the knives read ACT. Once they shake, use ACT's pre-motion history and
// the peers' wrapped offsets instead of their jitter. Conversion uses only that history, as before.
static bool aidVacancyPlace(const Runner* runner, const CtrAidState* aid, const Instance* act, float width,
                            int32_t whiteSprite, float place[2]) {
    if (!aidLive(act) || !aid->actId || aid->ambiguous || act->instanceId != aid->actId || !(width > 0.0f))
        return false;
    const float xp = width * CTR_KNIFE_COLUMNS, yp = width * CTR_KNIFE_ROWS;
    Instance** live = runner->instancesByExactObject[aid->knife];
    bool col = false, row = false;
    for (ptrdiff_t i = 0; arrlen(live) > i; ++i) {
        Instance* peer = live[i];
        if (!aidLive(peer)) continue;
        if (whiteSprite >= 0 && (!peer->visible || peer->spriteIndex != whiteSprite ||
                                 peer->imageXscale != 1.0f || peer->imageYscale != 1.0f)) continue;
        double dx = col ? 0.0 : RValue_toReal(Instance_getSelfVar(peer, aid->relXVar));
        double dy = row ? 0.0 : RValue_toReal(Instance_getSelfVar(peer, aid->relYVar));
        bool takeX = !col && fmod(dx, xp) == 0.0, takeY = !row && fmod(dy, yp) == 0.0;
        if (!takeX && !takeY) continue;
        bool unshaken = false;
        if (whiteSprite >= 0) {
            const double type = RValue_toReal(Instance_getSelfVar(peer, aid->typeVar));
            if (type != 0.0 && type != 2.0) continue;
            unshaken = type == 0.0;
        }
        if (takeX) col = true, place[0] = (float)(unshaken ? peer->x : act->xprevious + dx);
        if (takeY) row = true, place[1] = (float)(unshaken ? peer->y : act->yprevious + dy);
        if (col && row) return true;
    }
    return false;
}

bool CtrPlay_lifeVacancy(const Runner* runner, const Instance* act, float place[2]) {
    if (ctrPlayLifeRunner != runner) return false;
    const CtrPlayBattle* battle = (const CtrPlayBattle*)CtrPlay_flight(runner);
    const CtrAidState* aid = &battle->life.aid;
    if (aid->knife < 0 || aid->converted) return false;
    const DataWin* dw = runner->dataWin;
    int32_t sprite = dw->objt.objects[aid->knife].spriteId;
    return sprite >= 0 && (uint32_t)sprite < dw->sprt.count &&
           aidVacancyPlace(runner, aid, act, dw->sprt.sprites[sprite].width, sprite, place);
}

// Trimmed white draw rows, with native scale and rotation, in the composed PC view's units.
static bool aidRepeat(const Runner* runner, const GMLCamera* camera, int32_t hinge, const Instance* knife, float y) {
    DataWin* dw = runner->dataWin;
    int32_t tpag = Renderer_resolveTPAGIndex(dw, knife->spriteIndex, (int32_t)knife->imageIndex);
    if (tpag < 0) return false;
    const TexturePageItem* item = &dw->tpag.items[tpag];
    const Sprite* sprite = &dw->sprt.sprites[knife->spriteIndex];
    const float lx = (float)item->targetX - sprite->originX, ly = (float)item->targetY - sprite->originY;
    const float rx = lx + item->targetWidth, ry = ly + item->targetHeight;
    const float a = -(float)knife->imageAngle * ((float)M_PI / 180.0f), c = cosf(a), s = sinf(a);
    const float sx = s * knife->imageXscale, cy = c * knife->imageYscale;
    const float t = sx * (sx < 0.0f ? rx : lx) + cy * (cy < 0.0f ? ry : ly) + y;
    const float b = sx * (sx < 0.0f ? lx : rx) + cy * (cy < 0.0f ? ly : ry) + y;
    const float ic = 1.0f / (camera->viewHeight / 240.0f);
    return CtrAid_hasRepeat((t - camera->viewY) * ic, (b - camera->viewY) * ic, hinge);
}

static void aidQueue(Runner* runner, CtrPlayBattle* battle, Instance* first) {
    CtrAidState* aid = &battle->life.aid;
    const VMContext* vm = runner->vmContext;
    const EnvFrame* with = vm->envStack;
    const Instance* act = vm->otherInstance;
    if (aid->converted || vm->currentEventType != EVENT_DRAW || vm->currentEventSubtype != DRAW_NORMAL ||
        vm->currentEventObjectIndex != aid->act || vm->currentInstance != first || !with ||
        with->savedInstance != act || with->currentIndex != 0 || !arrlen(with->instanceList) ||
        with->instanceList[0] != first || !aidLive(act) || act->objectIndex != aid->act || !aidOfType(aid, first, 2))
        return;
    aid->converted = true;
    const GMLCamera* camera = Runner_getCameraForView(runner, 0);
    if (!camera || camera->viewHeight <= 0) {
        refuseFlightRule(runner, "Omega band-aids: no conversion view");
        return;
    }
    if (Renderer_resolveTPAGIndex(runner->dataWin, first->spriteIndex, (int32_t)first->imageIndex) < 0) {
        refuseFlightRule(runner, "Omega band-aids: missing conversion sprite");
        return;
    }
    const Sprite* white = &runner->dataWin->sprt.sprites[first->spriteIndex];
    const float width = (float)white->width, pitch = width * CTR_KNIFE_ROWS;
    const int32_t hinge = battle->flight.hinge;
    const ptrdiff_t n = arrlen(with->instanceList);
    // The with walk reverses more than two receivers; register new IDs in native bucket order.
    for (ptrdiff_t i = 0; n > i; ++i) {
        Instance* k = with->instanceList[n > 2 ? n - 1 - i : i];
        if (!aidOfType(aid, k, 2)) continue;
        ++aid->sourceCount;
        if (aidRepeat(runner, camera, hinge, k, k->y))
            arrput(aid->births, ((CtrAidBirth){k->instanceId, k->x, k->y + pitch, k->imageAngle}));
    }
    float centre[2];
    if (aidVacancyPlace(runner, aid, act, width, -1, centre)) {
        if (aidRepeat(runner, camera, hinge, first, centre[1]))
            arrput(aid->births, ((CtrAidBirth){first->instanceId, centre[0], centre[1] + pitch, first->imageAngle}));
    } else {
        refuseFlightRule(runner, "Omega band-aids: ACT centre vacancy unavailable at conversion");
    }
    aid->frame = runner->frameCount;
}

// The births, before the next Step (CtrPlay_lifeBeforeStep) or, with omegastep on, right after the help frame's Draw
// GUI (CtrPlay_lifeAfterDraw): no game event runs between the two.
static void lifeBirths(Runner* runner, bool afterDraw) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    CtrAidState* aid = &battle->life.aid;
    const int32_t frame = aid->frame;
    if (frame < 0) return;
    aid->frame = -1;
    CtrAidBirth* births = aid->births;
    aid->births = nullptr;
    if (!births && !afterDraw) return;
    if (!runner->shouldExit && runner->pendingRoom == -1 && runner->currentRoomIndex == battle->flight.fight->room) {
        if (runner->frameCount != frame) {
            refuseFlightRule(runner, "Omega band-aids: missed first green Step");
            arrfree(births);
            return;
        }
        // Validate before creating anything. A changed phase or an interrupted conversion cannot produce a knife
        // or resurrect a dead source. No native code runs during this batch, so lookup remains stable across births.
        uint32_t greens = 0;
        Instance** knives = runner->instancesByExactObject[aid->knife];
        for (ptrdiff_t i = 0; arrlen(knives) > i; ++i) greens += aidOfType(aid, knives[i], 1);
        ptrdiff_t i = 0, n = arrlen(births);
        if (greens == aid->sourceCount)
            for (; n > i; ++i)
                if (!aidOfType(aid, RUNNER_INSTANCE_BY_ID(runner, births[i].source), 1)) break;
        if (greens != aid->sourceCount || i != n) {
            refuseFlightRule(runner, "Omega band-aids: native help conversion interrupted");
        } else {
            for (i = 0; n > i; ++i) {
                const CtrAidBirth* birth = &births[i];
                Instance* source = RUNNER_INSTANCE_BY_ID(runner, birth->source);
                Instance* child = Runner_copyInstanceAt(runner, source, birth->x, birth->y);
                if (!child) {
                    refuseFlightRule(runner, "Omega band-aids: native item creation disabled");
                    break;
                }
                child->imageAngle = birth->angle;
            }
            if (n) logInfo("Omega band-aids: %d/%d independent births %s %d\n", (int)i, (int)n,
                           afterDraw ? "after the Draw GUI of frame" : "before Step", (int)runner->frameCount);
#ifdef CTRPORT_OMEGASTEP
            // Finish all mandatory copies first: reserve must not take memory from the batch. Fetch the bucket
            // again because copies can move it. No VM event or borrowed self slot is live at this boundary.
            if (afterDraw && i == n) {
                knives = runner->instancesByExactObject[aid->knife];
                for (ptrdiff_t j = 0; arrlen(knives) > j; ++j)
                    if (aidOfType(aid, knives[j], 1)) OmegaStep_presize(runner, knives[j]);
            }
#endif
        }
    }
    arrfree(births);
}

void CtrPlay_lifeBeforeStep(Runner* runner) {
    if (ctrPlayLifeRunner == runner) lifeBirths(runner, false);
}

#ifdef CTRPORT_OMEGASTEP
void CtrPlay_lifeAfterDraw(Runner* runner) {
    if (ctrPlayLifeRunner == runner) lifeBirths(runner, true);
}
#endif

// event_user, before the event runs: the eye shots' save/load or the first knife turn's help call.
void CtrPlay_lifeUser(Runner* runner, Instance* instance, int32_t subevent) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    if (!battle) return;
    if (instance->objectIndex == battle->life.aid.knife) {
        if (subevent == 4) aidQueue(runner, battle, instance);
        return;
    }
    const CtrLifeType* t = lifeType(battle, instance->objectIndex);
    if (!t || !(t->kinds & CTR_LIFE_MEMORY)) return;
    uint8_t was = lifeMark(battle, instance), mark = CtrLife_user(t, was, subevent);
    battle->life.gone += (mark & CTR_LIFE_DESTROYED) && !(was & CTR_LIFE_DESTROYED);
    if (mark != was) lifeSetMark(battle, instance, mark);
}

// runner.c's collision pass, on an object's self snapshot: each instance PC destroyed or hid gives its slot to an
// inactive stand-in, which the walk skips. Counted: each one left out, and those whose box met one of its collision
// event's targets (what the pass would then have tested).
static Instance lifeStandIn CTR_PLAY_STATE_BSS;
void CtrPlay_lifeFilter(Runner* runner, int32_t object, Instance** list, int32_t count) {
    CtrPlayBattle* battle = (CtrPlayBattle*)CtrPlay_flight(runner);
    const CtrLifeType* t = battle ? lifeType(battle, object) : nullptr;
    if (!t || !battle->life.marks) return;
    const FlattenedCollisionEventList* events = &runner->flattenedCollisionEvents[object];
    for (int32_t i = 0; i < count; ++i) {
        Instance* inst = list[i];
        if (!inst->active) continue;
        if (!CtrLife_untouchable(lifeMark(battle, inst))) continue;
        list[i] = &lifeStandIn;
        ++battle->life.left;
        InstanceBBox a = lifeBox(runner, inst);
        for (uint32_t e = 0; a.valid && e < events->eventCount; ++e) {
            Instance** targets = runner->instancesByExactObject[events->events[e].targetObjectIndex];
            for (ptrdiff_t k = 0; k < arrlen(targets); ++k) {
                InstanceBBox b = lifeBox(runner, targets[k]);
                if (b.valid && targets[k]->active &&
                    !(a.left >= b.right || b.left >= a.right || a.top >= b.bottom || b.top >= a.bottom))
                    ++battle->life.overlaps;
            }
        }
    }
}

static void lifeForget(Runner* runner, CtrPlayBattle* battle, const Instance* instance) {
    CtrLifeState* s = &battle->life;
    if (ctrPlayLifeRunner != runner) return;
    if (s->marks) (void)hmdel(s->marks, instance->instanceId);
}

static void lifeReport(Runner* runner, const CtrPlayBattle* battle) {
    const CtrLifeState* s = &battle->life;
    if (ctrPlayLifeRunner != runner) return;
    logInfo("Omega lifetimes summary: room %d hinge %d: %u Step removals held; PC's Outside Room and memory receipts: "
            "%u destroyed, %u hidden; %u left out of a collision pass, %u of them with a box on a target "
            "(game frame %d)\n",
            (int)battle->flight.fight->room, (int)battle->flight.hinge, (unsigned)s->held, (unsigned)s->gone,
            (unsigned)s->hidden, (unsigned)s->left, (unsigned)s->overlaps,
            (int)runner->frameCount);
}
#endif
#endif // CTR_PLAY_CORE_ONLY

#if !defined(CTR_PLAY_CORE_ONLY) && defined(CTRPORT_FLIGHT_PLAY)
static const char stranded_[] = "stream re-entry: no live box lip; tears in flight keep their own motion";
static const char early_[] = "stream re-entry: a projectile reached the lip before its twin";
// A row's hidden crossing for one tear before the lip (k = 1.3 for every projectile crossing the
// hinge, vertical only, while wholly hidden, on top of the stream's faster fall), after its approach or accel:
// the Step's whole move, from where the Step began (yprevious) to its y now, runs hidden[0]/hidden[1] times as fast
// for the share of it during which the drawn image is wholly inside the band (play/hinge_transit.h, the extent
// hinge_transit.inc's, scaled as the tear is). `moved` is where the motion pass left it: anything but yprevious plus
// its vertical speed (a script moved it) refuses the tear's crossing for good, as a sprite without an extent does
// (hinge transit faults, M0B_FLIGHT_TRANSIT_REFUSED). The band is asked once a Step, at the first tear that moves
// before the lip (*band -1: not yet; 0: none; 1: [b0, b1)): only on a Step the Split adapter prepared as composed (the
// composed picture shows no room y inside it; another is sat out, counted), the room view's rows [bandRow - H, bandRow)
// from the camera as it stands after the motion pass and as the picture will show it (reentryViewTop), so a hit's view
// shake moves it with the picture. Twin, speeds and x are untouched; the caller's lip test follows.
//
// The room row at the top of view 0's picture: on the console the camera as view_snap draws it this frame (a shaken
// odd view shows its even neighbour: ctr_uthud_snap.c's UthudSnap_viewPlace, with its rounding switch, soulshake's
// stand-down and the scaled grid); false (a view fault) when that isn't known. Elsewhere nothing snaps: the camera's.
static bool reentryViewTop(Runner* runner, const GMLCamera* camera, double* top) {
#if defined(__3DS__) && defined(ENABLE_WAD16) && defined(CTRPORT_M0B)
    (void)camera;
    float place[2];
    if (!UthudSnap_viewPlace(runner, place)) return false;
    *top = place[1];
#else
    (void)runner;
    *top = camera->viewY;
#endif
    return true;
}
static void reentryHidden(Runner* runner, CtrPlayBattle* battle, const CtrFlightReentry* reentry, Instance* inst,
                          CtrPlayProjectile* projectile, float moved, int* band, double* b0, double* b1) {
    CtrFlightEncounter* e = &battle->flight;
    if (reentry->hidden[0] == reentry->hidden[1] || (projectile->transitFlags & HT_REFUSED)) return;
    const double y0 = inst->yprevious, dy = (double)inst->y - y0;
    if (dy == 0) return;
    if (*band < 0) {
        *band = 0;
        const float perRow = e->fight->flight->roomPerRow;
        GMLCamera* camera = runner->viewsEnabled && runner->views[0].enabled ? Runner_getCameraForView(runner, 0) : nullptr;
        double top;
        if (e->transitRoute != runner->frameCount + 1) {
            ++e->transitUnrouted;
        } else if (!camera || camera->viewHeight != 240.0f * perRow || !reentryViewTop(runner, camera, &top)) {
            hingeTransitFault(runner, e, nullptr, nullptr, CTR_TRANSIT_VIEW);
        } else {
            *b1 = top + reentry->bandRow * (double)perRow;
            *b0 = *b1 - e->hinge * (double)perRow;
            *band = 1;
        }
    }
    if (*band == 0) return;
    const double y1 = y0 + dy;
    if (dy > 0 ? y1 <= *b0 || y0 >= *b1 : y1 >= *b1 || y0 <= *b0) return; // the sweep cannot reach the band's inside
    if (moved != inst->yprevious + inst->vspeed) {
        hingeTransitFault(runner, e, projectile, inst, CTR_TRANSIT_MOVED);
        return;
    }
    double top, bottom;
    if (!hingeTransitExtent(runner->dataWin, inst, &top, &bottom)) {
        hingeTransitFault(runner, e, projectile, inst, CTR_TRANSIT_SPRITE);
        return;
    }
    const float y = (float)CtrHinge_stepY(y0, dy, top, bottom, *b0, *b1, (double)reentry->hidden[0] / reentry->hidden[1],
                                          CTR_HINGE_DOWN | CTR_HINGE_UP);
    if (y == inst->y) return;
    inst->y = y;
    SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
    ++e->transitFaster;
    if (!(projectile->transitFlags & HT_MOVED)) {
        projectile->transitFlags |= HT_MOVED;
        ++e->transitSped;
    }
}
// After the motion pass, before collisions (the wrapping stream). A declared re-entry tear
// keeps its long approach; the Step its origin first reaches the lip from above, it takes its twin's y and vertical
// speed at the twin's own first Step there, and the game's box events meet it as they meet the twin. The twin is the
// same projectile born untranslated: each motion pass adds the projectile's own vertical speed to it, as it adds it
// to y, so it holds the y the untranslated birth would have, Step by Step, until it reaches the lip. x is untouched.
// Until it joins, a declared faster fall (approach n/d) adds (n - d)/d of its vertical speed to y after
// the motion pass, so it falls n/d times as far each Step; its speed, the twin and every other field stay the game's,
// and the join is the first Step it is at or past the lip, so it never moves past its twin's lip y faster. A row's
// hidden crossing (reentryHidden) then runs the wholly hidden share of the Step's move faster, still before the lip.
// A Step with no unique live lip loses the twin's lip test for every tear then in flight: those keep their own motion
// for good (one counted refusal per outage that strands any); tears born after the lip returns join as usual. While
// an outage is latched the lip is sampled even with no tears, so the next outage counts again. A Step with any room
// change or restart pending (the motion pass's own test) has no motion. No collision check, random draw or allocation.
// The join must come before the collision pass: the tear's own SOUL (744) and left-border (759) collisions run before
// its lip collision (760) every Step, so no tear event could stand in for it.
// A free row (twin false, the free tears) has no twin: its first Step is the game's own motion,
// and each later Step until its origin is at the lip adds an extra fall speed that grows by accel[0]/accel[1] room
// units a Step (0, a, 2a, ...) to y after the motion pass, never past the lip (the Step that would cross stops at the
// lip y; a Step whose own motion reaches the lip adds nothing), then it keeps the game's own motion for good. x, speeds
// and every other field stay the game's. A plan's rows share one lip (flight_play.py), sampled once a Step.
static void reentryMotion(Runner* runner, CtrPlayBattle* battle, enum MadDummyMissilePhase phase) {
    if (phase != G45_AFTER_MOTION || runner->pendingRoom != -1) return;
    const CtrFlightPlan* plan = battle->flight.fight->flight;
    const uint32_t objects = runner->dataWin->objt.count;
    const Instance* lip = nullptr;
    bool sampled = false, stranded = false;
    int band = -1;
    double b0 = 0, b1 = 0;
    const CtrFlightReentry* end = CtrPlay_reentries.rows + CtrPlay_reentries.count;
    for (const CtrFlightReentry* reentry = CtrPlay_reentries.rows; reentry != end; ++reentry) {
        if (reentry->plan != plan) continue;
        Instance** list = (uint32_t)reentry->object < objects ? runner->instancesByExactObject[reentry->object] : nullptr;
        if (!arrlen(list) && !battle->reentryLipRefused) continue;
        if (!sampled) {
            lip = (uint32_t)reentry->lip < objects ? madDummyOnly(runner, reentry->lip) : nullptr;
            sampled = true;
        }
        for (ptrdiff_t i = 0; i < arrlen(list); ++i) {
            Instance* inst = list[i];
            if (!inst->active || inst->destroyed) continue;
            CtrPlayProjectile* projectile = projectileFor(battle, inst);
            if (!projectile || projectile->reentry == REENTRY_DONE) continue;
            if (!lip) {
                projectile->reentry = REENTRY_DONE;
                stranded = true;
                continue;
            }
            const float moved = inst->y;
            if (!reentry->twin) {
                if (inst->y < lip->y) {
                    const float y = inst->y + projectile->fallExtra;
                    inst->y = y < lip->y ? y : lip->y;
                    SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
                    if (inst->y < lip->y) reentryHidden(runner, battle, reentry, inst, projectile, moved, &band, &b0, &b1);
                }
                projectile->fallExtra += (float)reentry->accel[0] / (float)reentry->accel[1];
                if (inst->y >= lip->y) projectile->reentry = REENTRY_DONE;
                continue;
            }
            // The first visit follows the projectile's first motion: start the twin at the untranslated birth.
            if (projectile->reentry == REENTRY_BORN) {
                projectile->twinY = inst->ystart - battle->flight.roomTop - plan->dy;
                projectile->reentry = REENTRY_TWIN;
            }
            if (projectile->reentry == REENTRY_TWIN) {
                projectile->twinY += inst->vspeed;
                if (projectile->twinY >= lip->y) {
                    projectile->twinVspeed = inst->vspeed;
                    projectile->reentry = REENTRY_TWIN_AT_LIP;
                }
            }
            if (reentry->approach[0] != reentry->approach[1]) {
                inst->y += inst->vspeed * (float)(reentry->approach[0] - reentry->approach[1]) / (float)reentry->approach[1];
                SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
            }
            if (inst->y < lip->y) reentryHidden(runner, battle, reentry, inst, projectile, moved, &band, &b0, &b1);
            if (inst->y < lip->y) continue;
            if (projectile->reentry != REENTRY_TWIN_AT_LIP) {
                projectile->reentry = REENTRY_DONE;
                refuseFlightRule(runner, early_);
                continue;
            }
#if defined(CTRPORT_PLAY_TEST) && !defined(__3DS__)
            logInfo("G%d re-entry %u at %d: y %.3f vspeed %.3f joins its twin's y %.3f vspeed %.3f\n",
                    (int)battle->flight.fight->group, (unsigned)inst->instanceId, (int)runner->frameCount,
                    (double)inst->y, (double)inst->vspeed, (double)projectile->twinY, (double)projectile->twinVspeed);
#endif
            inst->y = projectile->twinY;
            inst->vspeed = projectile->twinVspeed;
            Instance_computeSpeedFromComponents(inst);
            SpatialGrid_markInstanceAsDirty(runner->spatialGrid, inst);
            projectile->reentry = REENTRY_DONE;
        }
    }
    if (stranded && !battle->reentryLipRefused) refuseFlightRule(runner, stranded_);
    battle->reentryLipRefused = !lip && (stranded || battle->reentryLipRefused);
}

static const char hiddenSummary_[] =
    "Re-entry hidden crossing summary: G%d room %d: unexpected %u (moved %u, sprite %u, view %u); sat out %u Steps "
    "(existing route); %u tears moved faster in %u Steps (k %d/%d, hinge %d) (game frame %d)\n";
// CtrPlay_reportFlight's line for a flight whose plan has a hidden crossing (its first such row's k), at teardown:
// its faults by kind (each kind's first already said M0B_FLIGHT_TRANSIT_REFUSED), the Steps sat out on the existing
// route, and the tears moved. A hinge transit's flight has its own line (a builder refuses both on one plan).
static void reentryReport(Runner* runner, const CtrFlightEncounter* e) {
    if (e->transit) return;
    const CtrFlightReentry* row = CtrPlay_reentries.rows;
    const CtrFlightReentry* end = row + CtrPlay_reentries.count;
    while (row != end && (row->plan != e->fight->flight || row->hidden[0] == row->hidden[1])) ++row;
    if (row == end) return;
    const uint32_t* f = e->transitFault;
    logInfo(hiddenSummary_, (int)e->fight->group, (int)e->fight->room,
            (unsigned)(f[CTR_TRANSIT_MOVED] + f[CTR_TRANSIT_SPRITE] + f[CTR_TRANSIT_VIEW]), (unsigned)f[CTR_TRANSIT_MOVED],
            (unsigned)f[CTR_TRANSIT_SPRITE], (unsigned)f[CTR_TRANSIT_VIEW], (unsigned)e->transitUnrouted,
            (unsigned)e->transitSped, (unsigned)e->transitFaster, (int)row->hidden[0], (int)row->hidden[1], (int)e->hinge,
            (int)runner->frameCount);
}
#endif
