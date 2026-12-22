// fightload (UNDERTALE Old): a fight's entry waits, in the room change's hidden
// frame, until its music is open, its code is in memory and its planned sound effects are in the sound cache, and the
// entry line logs whatever still loads late. The setting fightload (settings.ini or --ini, z_benchfid_window.c): 0 the
// path before it (its lines only), 1 the waits, 2 (the default: on Old 3DS, hidden load 3.7 -> 1.7 s over six
// battles) the waits plus the fight's sound copies started at the encounter. source/z_fightload.c says how it works.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctr_textures.h"
#include "runner.h"

#define FIGHTLOAD_OFF 0
#define FIGHTLOAD_ON 1
#define FIGHTLOAD_ENCOUNTER 2
#define FIGHTLOAD_DEFAULT FIGHTLOAD_ENCOUNTER
extern uint8_t CtrFightload_mode;
void CtrFightload_setMode(uint8_t mode);

// z_fightload.c
bool CtrFightload_fight(void);
void CtrFightload_roomStart(Runner* runner, int32_t group);
void CtrFightload_sfxScene(Runner* runner, int32_t room, int32_t sub, const uint8_t* entries, uint32_t count);
void CtrFightload_reset(void); // before a VM reset or game unload ends the fight's count (its exit line)
void CtrFightload_childAhead(const CtrTextureCache* cache);
void CtrFightload_encounter(Runner* runner, uint32_t room, int32_t group);
void CtrFightload_cancelEncounter(void);
void CtrFightload_noteTiles(uint32_t set, uint32_t marked, uint32_t loaded, uint32_t left, double ms);
bool CtrFightload_trimTiles(void); // z_utstall.c: the entry evicts the tiles outside a whole set it completed (Omega)
void CtrFightload_noteCode(uint32_t read, uint32_t missing, uint32_t left, const char* stop);
void CtrFightload_entryEnd(Runner* runner, CtrTextureCache* cache);

// z_utsfx.c: the sound plan's scene of a battle group (NULL when the plan or the scene is missing).
const uint8_t* UtSfx_groupScene(uint32_t room, int32_t group, uint32_t* count);

// ctr_audio_system.c (its statics; game thread)
uint32_t CtrFightload_audioPending(void); // bit 0 a stream opening, 1 the encounter's song opening ahead, 2 SFX jobs
void CtrFightload_sfxStep(void); // the decodes' game-thread steps while the entry waits (asrogg)
void CtrFightload_sfxRelease(void);
void CtrFightload_sfxInstall(void);
int CtrFightload_queueEncounter(int32_t soundIndex, uint32_t kib, uint32_t floorBytes);
bool CtrFightload_childSfxIdle(const Runner* runner);
int CtrFightload_queueChildSfx(int32_t soundIndex, uint32_t kib, uint32_t floorBytes);
void CtrFightload_endChildSfx(bool handoff);
uint32_t CtrFightload_sfxEvict(const uint8_t* entries, uint32_t count, uint32_t* missingKb, uint32_t* freedKb);
uint32_t CtrFightload_entryStreams(const uint8_t* entries, uint32_t count, uint32_t* freedKb); // Omega's entry (F1 s2)
uint32_t CtrFightload_sfxResident(const uint8_t* entries, uint32_t count);
void CtrFightload_keepScene(const uint8_t* entries, uint32_t count); // the fight's set kept for the fight (NULL: none)
void CtrFightload_raiseKeep(void);
void CtrFightload_shedKeep(bool begin, uint64_t now);
