// fightload (UNDERTALE Old: a fight's entry waits until its music is open and
// primed, its textures and its code are resident, and anything that still loads late is logged; a longer transition
// is fine). A fight's entry is the room change into a battle group the room plan has a scene for, or into Omega
// Flowey's room. Its hidden frame, which is never presented, then:
//   (c) code: reads the plan's code and the room's object code whole, in one pass sized to the exact missing groups,
//       against the unchanged 2 MiB heap floor (z_roomload.c, flcPass). A set that doesn't fit above the floor is
//       logged and left to codeclose's bounded pass, as before;
//   (d) sound effects: the scene's planned sounds get room in the sound cache (the least recently used sounds outside
//       the scene go first) and stay kept for the whole fight, text voices included (ctr_audio_system.c); the worker
//       starts at the entry's end instead of a frame later, and its copies are waited for and installed. At Omega
//       Flowey's entry the big own-file copies outside the plan are freed and stream for the room, and the room's
//       sound record has its buzzing cue and two repeat songs stream (else the Old fight's linear floor sheds
//       and copies them again mid-fight);
//   (a) music: at the entry's end, waits until no stream asks for its open or is opening and the encounter's song
//       (musahead's spare) is not still opening. A song the room's Create started stays held by the load window until
//       the first frame's Draw (ctr_loadaudio_mix.inc), so the wait moves no music relative to the picture;
//   (b) textures: the whole set's passes are as before; the entry line logs the tiles they left. At Omega's entry, once
//       the room load completed the whole set, the resident tiles outside it that the room doesn't want go (z_utstall.c).
// The waits have a ceiling (FL_AUDIO_WAIT_NANOS, flcPass's FLC_CEILING_NANOS); what is still missing then loads late
// as before, and the entry line says what. With fightload=2 the fight's planned sound copies start at the encounter
// (z_btlentry.c's first armed frame) instead of at the room change. fightload=0 is the path before this, logged the
// same way. Each fight's exit line counts what still loaded during the fight's play: code reads and tile loads. The
// line is written when the fight's room is left: at the next room change, before the new room's events, or at a
// game restart's (or a bench scene's) VM reset, before the first room runs code again (the game's two text tables,
// 1.4 MB, are read again then, and that doesn't count as the fight's). Loads only: no game state, timing
// the game sees or random numbers change.
#include <stdbool.h>
#include <stdint.h>
#include "stb_ds.h"
#ifndef FIGHTLOAD_HOST_TEST // tools/roomplan/test_fightload.c gives the host its own stand-ins
#include <3ds.h>
#include <stdio.h>
#include <string.h>

#include "ctr_fightload.h"
#include "ctr_watchdog.h"
#include "data_win.h"
#include "gettime.h"
#include "log.h"
#endif

#define FL_OMEGA_ROOM 294                          // UNDERTALE's Omega Flowey room: a fight with no battle group
#define FL_CHILD_ROOM 330
#define FL_BATTLE_ROOM 306
#define FL_ASRIEL_GROUP 255
#define FL_AUDIO_WAIT_NANOS (4000ull * 1000000ull) // the audio wait's ceiling; what is left is logged
#define FL_POLL_NANOS (2ll * 1000000ll)
#define FL_MARK_NANOS (1000ull * 1000000ull) // the hang watchdog's mark, once a second while waiting
#define FL_WORK_FLOOR_BYTES (3u * 1024u * 1024u) // z_utsfx.c's UTSFX_WORK_FLOOR_BYTES: the worker's linear floor

uint8_t CtrFightload_mode = FIGHTLOAD_DEFAULT;

enum { FL_CHILD_WAIT, FL_CHILD_DONE, FL_CHILD_QUEUED, FL_CHILD_KEPT };

static struct {
    bool fight, live, sfxNoted, tilesNoted, codeNoted, encounter;
    uint8_t child;
    int32_t room, group, sfxRoom, encounterGroup;
    uint32_t encounterRoom;
    uint64_t start, sfxStart;
    uint32_t tilesSet, tilesMarked, tilesLoaded, tilesLeft;
    double tilesMs;
    uint32_t codeRead, codeMissing, codeLeft;
    const char* codeStop;
    const uint8_t* sfxEntries;
    uint32_t sfxCount, sfxEvicted, sfxMissingKb, sfxFreedKb, sfxResident0;
    // At the entry's end, for the exit line.
    Runner* runner;
    DataWin* dw;
    CtrTextureCache* cache;
    uint32_t codeLoads, codeBytes, tileLoads;
    uint64_t codeNanos;
    int frame;
} fl;

static const char flExitLog[] =
    "Fightload: exit room %ld group %ld (mode %u) after %d frames: in-fight code reads %lu (%lu B, %.0f ms), tile loads %lu\n";
static const char flEntryLog[] =
    "Fightload: entry room %ld group %ld (mode %u): hidden load %.0f ms; waited %.0f ms (music %.0f, SFX %.0f); audio pending %lu "
    "before, %lu after; SFX %lu of %lu resident (%lu at the plan; %lu evicted for %lu KB of %lu KB missing); tiles: set %lu, "
    "%lu marked, %lu loaded, %lu left (%.0f ms); code: %lu of %lu groups read, %lu left (%s)\n";
static const char flEncounterLog[] = "Fightload: encounter room %lu group %ld: %lu sound copies queued, %lu cached, of %lu\n";
static const char flStreamLog[] = "Fightload: %lu own-file sound copies outside the fight's plan (%lu KB) freed, streamed for the room\n";
static const char flNone[] = "-";
static const char flMark[] = "fightload";

static uint32_t flTileLoads(const CtrTextureCache* c) {
    return c->fromRam.tiles + c->fromFile.tiles + c->fromImage.tiles + c->fromRead.tiles;
}

// The fight's play is over: its exit line, once.
static void flExit(void) {
    if (!fl.live) return;
    fl.live = false;
    const DataWinCodeStats* s = &fl.dw->codeStats;
    logInfo(flExitLog, (long) fl.room, (long) fl.group, (unsigned) CtrFightload_mode, fl.runner->frameCount - fl.frame,
            (unsigned long) (s->loads - fl.codeLoads), (unsigned long) (s->loadedBytes - fl.codeBytes),
            (double) (s->loadNanos - fl.codeNanos) / 1e6, (unsigned long) (flTileLoads(fl.cache) - fl.tileLoads));
}

static void flEndChild(bool handoff) {
    if (fl.child < FL_CHILD_QUEUED) return;
    if (fl.child == FL_CHILD_QUEUED) CtrFightload_endChildSfx(handoff);
    fl.child = FL_CHILD_DONE;
    CtrFightload_keepScene(NULL, 0);
}

// End the fight's count and any lookahead before reset or unload can replace the running room and assets.
void CtrFightload_reset(void) {
    flExit();
    flEndChild(false);
    fl.child = FL_CHILD_DONE; // the next room-start hook, not the old room's collector, makes a new visit
}

bool CtrFightload_fight(void) {
    return fl.fight;
}

void CtrFightload_cancelEncounter(void) {
    if (!fl.encounter) return;
    fl.encounter = false;
    CtrFightload_keepScene(NULL, 0);
    // Any copies already queued can finish normally, but no longer have a keep claim.
    CtrFightload_sfxRelease();
}

void CtrFightload_setMode(uint8_t mode) {
    if (mode != FIGHTLOAD_ENCOUNTER) {
        CtrFightload_cancelEncounter();
        flEndChild(false);
    }
    if (mode == FIGHTLOAD_OFF) CtrFightload_keepScene(NULL, 0);
    CtrFightload_mode = mode;
}

// z_utsfx.c, at the room change's sound plan (before the new room's events): the scene's entries.
void CtrFightload_sfxScene(Runner* runner, int32_t room, int32_t sub, const uint8_t* entries, uint32_t count) {
    flExit();
    bool childCut = runner->currentRoomIndex == FL_CHILD_ROOM && room == FL_BATTLE_ROOM && sub == FL_ASRIEL_GROUP;
    flEndChild(childCut);
    bool on = CtrFightload_mode != FIGHTLOAD_OFF;
    fl.sfxRoom = room;
    fl.sfxNoted = false;
    fl.encounter = false;
    CtrFightload_keepScene(NULL, 0); // the last fight's (or the encounter's) set back to the bottom
    if ((0 > sub && room != FL_OMEGA_ROOM) || entries == NULL || count == 0) return;
    fl.sfxNoted = true;
    fl.sfxEntries = entries;
    fl.sfxCount = count;
    fl.sfxStart = nowNanos();
    fl.sfxResident0 = CtrFightload_sfxResident(entries, count);
    if (childCut && CtrFightload_mode == FIGHTLOAD_ENCOUNTER && fl.sfxResident0 < count) {
        logInfo("Fightload: EXPECTED Asriel sound lookahead incomplete (%lu of %lu resident); using the room sound plan\n",
                (unsigned long) fl.sfxResident0, (unsigned long) count);
    }
    fl.sfxEvicted = fl.sfxMissingKb = fl.sfxFreedKb = 0;
    if (on) {
        uint32_t kb = 0, n = room == FL_OMEGA_ROOM ? CtrFightload_entryStreams(entries, count, &kb) : 0;
        if (n > 0) logInfo(flStreamLog, (unsigned long) n, (unsigned long) kb);
        fl.sfxEvicted = CtrFightload_sfxEvict(entries, count, &fl.sfxMissingKb, &fl.sfxFreedKb);
        CtrFightload_keepScene(entries, count); // kept for the whole fight, voices and turn-time sounds included
    }
}

static uint32_t flQueueSfx(const uint8_t* entries, uint32_t count, bool child, uint32_t* cached) {
    uint32_t queued = 0;
    for (uint32_t i = 0; count > i; i++) {
        uint16_t sound, size;
        memcpy(&sound, entries + (size_t) i * 4, 2);
        memcpy(&size, entries + (size_t) i * 4 + 2, 2);
        int got = child ? CtrFightload_queueChildSfx(sound, size, FL_WORK_FLOOR_BYTES)
                        : CtrFightload_queueEncounter(sound, size, FL_WORK_FLOOR_BYTES);
        if (got > 0) queued++;
        else if (got == 0) (*cached)++;
    }
    return queued;
}

// -1: no live controller yet, 0: past its initial silent phase (or the phase cannot be read), 1: still in it.
static int flChildPhase(const Runner* runner) {
    const DataWin* dw = runner->dataWin;
    for (ptrdiff_t i = 0; i < arrlen(runner->instances); i++) {
        Instance* inst = runner->instances[i];
        int32_t obj = inst->objectIndex;
        if (!inst->active || inst->destroyed || obj < 0 || (uint32_t) obj >= dw->objt.count) continue;
        const char* name = dw->objt.objects[obj].name;
        if (name == NULL || strcmp(name, "obj_asrielappear") != 0) continue;
        // Both store revisions write self con (varID 50) in Create and Alarm 4, in both VM and AOT.
        RValue phase = Instance_getSelfVar(inst, 50);
        if (phase.type == RVALUE_INT32) return phase.int32 == 0;
        if (phase.type == RVALUE_REAL) return phase.real == 0;
        return 0;
    }
    return -1;
}

// The appearance controller's Create enters the quiet phase and Alarm 4 ends it; it cannot reopen during the
// conversation. Wait for the room load and incumbent work, then try the checked sound scene once. After that phase,
// do not leave deferred decodes queued to start under the dialogue. Resident copies can still serve the cut.
void CtrFightload_childAhead(const CtrTextureCache* cache) {
    const Runner* runner = cache->runner;
    if (runner->currentRoomIndex != FL_CHILD_ROOM || fl.room != FL_CHILD_ROOM ||
        fl.child == FL_CHILD_DONE || fl.child == FL_CHILD_KEPT || CtrFightload_mode != FIGHTLOAD_ENCOUNTER ||
        fl.live || fl.fight || fl.encounter || runner->pendingRoom != -1 || cache->frame - cache->roomStartFrame < 2u) return;
    int phase = flChildPhase(runner);
    if (fl.child == FL_CHILD_QUEUED) {
        if (phase != 1) {
            CtrFightload_endChildSfx(false);
            fl.child = FL_CHILD_KEPT;
        }
        return;
    }
    if (phase < 0 || (phase == 1 && (cache->fillPending || !CtrFightload_childSfxIdle(runner)))) return;
    fl.child = FL_CHILD_DONE;
    if (phase == 0) return;

    uint32_t count = 0;
    const uint8_t* entries = UtSfx_groupScene(FL_BATTLE_ROOM, FL_ASRIEL_GROUP, &count);
    if (entries == NULL || count == 0) {
        logInfo("Fightload: EXPECTED Asriel sound lookahead declined (no fight sound scene)\n");
        return;
    }
    uint32_t cached = 0;
    if (flQueueSfx(entries, count, true, &cached) != 0) {
        fl.child = FL_CHILD_QUEUED;
        CtrFightload_keepScene(entries, count);
    }
}

// z_btlentry.c, at an encounter's first armed frame (the battle room's plan scene and global.battlegroup), with
// fightload=2: the group's planned sounds are queued for the worker now, within the cap and the worker's linear floor
// (nothing is evicted while the encounter room still plays its own sounds), and kept. The room change then drops what
// the worker hasn't started, evicts for the rest and queues it again (CtrFightload_sfxScene, z_utsfx.c's usPreload).
void CtrFightload_encounter(Runner* runner, uint32_t room, int32_t group) {
    (void) runner;
    if (CtrFightload_mode != FIGHTLOAD_ENCOUNTER || fl.live) return;
    if (fl.encounter && fl.encounterRoom == room && fl.encounterGroup == group) return;
    flEndChild(false);
    CtrFightload_cancelEncounter();
    fl.encounter = true;
    fl.encounterRoom = room;
    fl.encounterGroup = group;
    uint32_t count = 0;
    const uint8_t* entries = UtSfx_groupScene(room, group, &count);
    if (entries == NULL || count == 0) return;
    CtrFightload_keepScene(entries, count);
    uint32_t cached = 0;
    uint32_t queued = flQueueSfx(entries, count, false, &cached);
    logInfo(flEncounterLog, (unsigned long) room, (long) group, (unsigned long) queued, (unsigned long) cached, (unsigned long) count);
}

// z_utstall.c, at the room load's start: group is the battle group the plan has a scene for, or -1.
void CtrFightload_roomStart(Runner* runner, int32_t group) {
    flExit();
    flEndChild(false); // also covers a room start that did not get a sound-plan callback
    fl.child = FL_CHILD_WAIT;
    fl.encounter = false;
    int32_t room = runner->currentRoomIndex;
    fl.fight = 0 <= group || room == FL_OMEGA_ROOM;
    fl.room = room;
    fl.group = group;
    fl.start = nowNanos();
    fl.tilesNoted = false;
    fl.codeNoted = false;
    if (fl.sfxRoom != room) {
        fl.sfxNoted = false;
        CtrFightload_keepScene(NULL, 0);
    }
}

void CtrFightload_noteTiles(uint32_t set, uint32_t marked, uint32_t loaded, uint32_t left, double ms) {
    if (!fl.fight) return;
    fl.tilesNoted = true;
    fl.tilesSet = set;
    fl.tilesMarked = marked;
    fl.tilesLoaded = loaded;
    fl.tilesLeft = left;
    fl.tilesMs = ms;
}

bool CtrFightload_trimTiles(void) {
    return fl.fight && fl.room == FL_OMEGA_ROOM && CtrFightload_mode != FIGHTLOAD_OFF;
}

// z_roomload.c's flcPass: groups read, missing at its start, still missing at its end, and why it stopped.
void CtrFightload_noteCode(uint32_t read, uint32_t missing, uint32_t left, const char* stop) {
    if (!fl.fight) return;
    fl.codeNoted = true;
    fl.codeRead = read;
    fl.codeMissing = missing;
    fl.codeLeft = left;
    fl.codeStop = stop;
}

// z_roomload.c, at the end of the whole room load (CtrLeftcode_roomLoaded): the audio wait, then the entry's line.
void CtrFightload_entryEnd(Runner* runner, CtrTextureCache* cache) {
    if (!fl.fight) return;
    fl.fight = false;
    uint64_t t0 = nowNanos();
    uint32_t before = CtrFightload_audioPending();
    uint32_t after = before;
    double musicMs = 0.0, sfxMs = 0.0;
    if (CtrFightload_mode != FIGHTLOAD_OFF) {
        CtrFightload_sfxRelease();
        uint64_t mark = 0; // marked at once, then once a second
        for (;;) {
            CtrFightload_sfxStep(); // asrogg: a planned decode's steps, as the audio update runs them
            after = CtrFightload_audioPending();
            uint64_t now = nowNanos();
            if ((after & 3u) != 0) musicMs = (double) (now - t0) / 1e6;
            if ((after & 4u) != 0) sfxMs = (double) (now - t0) / 1e6;
            if (after == 0 || now - t0 >= FL_AUDIO_WAIT_NANOS) break;
            if (now - mark >= FL_MARK_NANOS) {
                CtrWatchdog_mark(flMark);
                mark = now;
            }
            svcSleepThread(FL_POLL_NANOS);
        }
        CtrFightload_sfxInstall();
    }
    uint64_t end = nowNanos();
    uint64_t from = fl.sfxNoted && fl.sfxStart < fl.start ? fl.sfxStart : fl.start;
    logInfo(flEntryLog, (long) fl.room, (long) fl.group, (unsigned) CtrFightload_mode, (double) (end - from) / 1e6,
            (double) (end - t0) / 1e6, musicMs, sfxMs, (unsigned long) before, (unsigned long) after,
            (unsigned long) (fl.sfxNoted ? CtrFightload_sfxResident(fl.sfxEntries, fl.sfxCount) : 0),
            (unsigned long) (fl.sfxNoted ? fl.sfxCount : 0), (unsigned long) (fl.sfxNoted ? fl.sfxResident0 : 0),
            (unsigned long) (fl.sfxNoted ? fl.sfxEvicted : 0), (unsigned long) (fl.sfxNoted ? fl.sfxFreedKb : 0),
            (unsigned long) (fl.sfxNoted ? fl.sfxMissingKb : 0), (unsigned long) (fl.tilesNoted ? fl.tilesSet : 0),
            (unsigned long) (fl.tilesNoted ? fl.tilesMarked : 0), (unsigned long) (fl.tilesNoted ? fl.tilesLoaded : 0),
            (unsigned long) (fl.tilesNoted ? fl.tilesLeft : 0), fl.tilesNoted ? fl.tilesMs : 0.0,
            (unsigned long) (fl.codeNoted ? fl.codeRead : 0),
            (unsigned long) (fl.codeNoted ? fl.codeMissing : 0), (unsigned long) (fl.codeNoted ? fl.codeLeft : 0),
            fl.codeNoted ? fl.codeStop : flNone);
    fl.runner = runner;
    fl.dw = runner->dataWin;
    fl.cache = cache;
    fl.live = fl.dw != NULL && cache != NULL;
    if (!fl.live) return;
    fl.codeLoads = fl.dw->codeStats.loads;
    fl.codeBytes = fl.dw->codeStats.loadedBytes;
    fl.codeNanos = fl.dw->codeStats.loadNanos;
    fl.tileLoads = flTileLoads(cache);
    fl.frame = runner->frameCount;
}
