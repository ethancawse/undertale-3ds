#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Set once for the app session, including across chapter changes. Read with
// __atomic_load_n(..., __ATOMIC_ACQUIRE); writers call CtrSafeSave_failed().
extern bool CtrSave_failed;
void CtrSafeSave_failed(void);

// What a SAVE leaves beside a file (ctr_safe_save.c, "The order of a SAVE"): its backup, two names that only last until
// the SAVE is over, and an older copy that nothing reads back. .newrun is an empty mark, never a copy.
#define CTR_SAVE_BACKUP ".bak"
#define CTR_SAVE_OLD_BACKUP ".bakold"
#define CTR_SAVE_NEW_RUN ".newrun"
#define CTR_SAVE_KEPT ".kept"
#define CTR_SAVE_UNREAD ".unread" // and a digit: a copy the card could not read, moved out of the way

typedef enum {
    CTR_SAVE_FAILED,   // the card refused a read or a rename: nothing is lost, and nothing may be written over
    CTR_SAVE_WHOLE,    // nothing to repair
    CTR_SAVE_RESTORED, // the file was damaged or missing: its backup took its place
    CTR_SAVE_DAMAGED,  // damaged, with no whole backup: left as it is
} CtrSaveRepair;
#ifdef ENABLE_WAD16
// UNDERTALE's save files whose damage shows in their contents (ctr_safe_save.c, "Reading a save's shape"). Every other
// name, and every name in DELTARUNE, is never judged.
#define CTR_SAVE_FILES 5
#define CTR_SAVE_SLOTS 3     // the first names are the game's numbered slots
#define CTR_SAVE_TEMPORARY 2 // file9, which every load writes again: never repaired at start-up
extern const char* const CtrSafeSave_names[CTR_SAVE_FILES];
int CtrSafeSave_file(const char* path); // its number, or -1
// The start-up repairs. Both log what they did, and note it for the player's page (CtrSafeSave_notice).
CtrSaveRepair CtrSafeSave_startup(const char* path); // ends an interrupted SAVE, restores a missing file
CtrSaveRepair CtrSafeSave_judge(const char* path, const char* text, size_t size); // text: all of path, then a NUL; or NULL
// What they did, a bit for each file's number: [0] its backup was restored, [1] damaged, with no whole backup.
extern uint8_t CtrSafeSave_notice[2];
// The naming screen has begun a new run whose first file0 SAVE is still to come. Read and written atomically.
extern bool CtrSafeSave_newRun;
#endif
#define CTR_SAVE_READ_ERROR \
    "The SD card or saves folder\ncould not be read or restored.\n" \
    "Your saves were left alone.\nPress START to exit.\n" \
    "Check the SD card, then try again.\n"

// No overwrite of the live file, and no older copy goes before the new one is whole and in place.
// Byte-identical writes do nothing. Failure retains old bytes at path or .bak.
bool CtrSafeSave_write(const char* path, const uint8_t* data, size_t size);
// Ends an interrupted SAVE. An older copy takes the file's place only when it is missing.
bool CtrSafeSave_recover(const char* path);
// Before an intentional delete/rename, prevent recovery from undoing it.
bool CtrSafeSave_forgetBackup(const char* path);
