// cdtopup (UNDERTALE only, CMakeLists.txt): the instance pools' top-up between
// creation bursts, and what it and the pools report. engine/src/colline_gm14.c's cdTopupStep says why and when.
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The pacer's clock for this frame (CtrPacer_cdtopupClock, ctr_frame_pacer.c), in system ticks (low words).
typedef struct {
    uint32_t due;   // when this frame's picture is due: its slot's last vblank
    uint32_t end;   // when the last frame's work ended (CtrPacer_frameEnding), before its present
    uint32_t late;  // slots the main thread reached late so far (the pacer's count)
    bool exact;     // due is from the vblank stamps (UNDERTALE Old's framelead), not the slot's start
} CdtopupClock;
void CtrPacer_cdtopupClock(CdtopupClock* clock);

// The list of Instance blocks (z_instpool.c).
extern uint32_t instpoolServed;  // creations given a kept block
extern uint32_t instpoolEmpty;   // instpool_empty: creations that found the list empty and took calloc (EXPECTED)
extern uint32_t instpoolCount;   // blocks on the list
extern uint8_t instpoolWanted;   // a creation drew the list below its top-up level
extern uint32_t instpoolFailed;  // blocks calloc could not make ahead (unexpected; logged once)
bool Instpool_topupOne(void);    // one block made ahead; false when not wanted or calloc failed (logged once)

// What the pools and the top-up did, reported in the [perf] block every 5 s (z_cdtopup.c).
typedef struct {
    uint32_t selfvarsEmpty[3];     // selfvars_pool_empty: eligible 8/16/32-entry tables malloc'd (EXPECTED)
    uint32_t instMost, selfMost;   // the most instpool_empty / selfvars_pool_empty in one Step
    int32_t instMostFrame, selfMostFrame;
    const char* instMostRoom;
    const char* selfMostRoom;
    uint32_t blocks, tables, steps; // made ahead, and the Steps that made any
    uint32_t stepMost;              // the most made in one Step
    int32_t stepMostFrame;
    const char* stepMostRoom;
    uint32_t refused;               // Steps with a pool to fill that the slack guard left alone
    uint32_t unknown;               // and those with no clock (a late start without vblank stamps, a first frame)
    int32_t marginLeast;            // the least end margin of a frame that topped up (due minus its work's end), ticks
    int32_t marginFrame;
    const char* marginRoom;
    uint32_t tight;                 // topped frames that ended under 2 ms before their due vblank (unexpected)
    uint32_t lateAfter;             // topped frames whose next slot began late (unexpected)
    uint32_t failed;                // tables malloc could not make ahead (unexpected; logged once)
    int32_t frame;                  // the last Step's frame
} CdtopupStats;
extern CdtopupStats cdtopupStats;
extern uint32_t cdtopupPreallocFailed; // cumulative failures allocating a learned table at creation
