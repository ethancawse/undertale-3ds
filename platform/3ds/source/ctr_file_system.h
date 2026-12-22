#pragma once

// The game's file system on the 3DS: the engine's overlay file system (saves
// over the bundle folder) behind two speedups for the SD card, where a small
// write takes 100 ms or more and checking that a file exists several ms.
//
// - Whole-file writes (ini_close, file_text_close, buffer_save) are queued and
//   done by a background thread in order, so the game never waits on them.
//   Reading a file that is still queued returns the queued contents.
// - fileExists answers are remembered until a change through this file
//   system could affect them. Nothing else writes the game folders while the
//   game runs.
// - The save folder is listed once at start and the listing kept up to date,
//   so checking for a save file costs nothing, and a plain name missing from
//   the save folder is looked for in the bundle folder only. When the writer
//   has nothing to write it reads the save files (up to 1 MB in all) into
//   memory, so loading a save doesn't wait on the card either. Opening a file
//   on the card costs 35-75 ms in Azahar.
//
// Writable file_bin handles buffer their changes until close, then enter the
// same queue. Writes stage and flush a temporary file before renaming, keeping
// one .bak of the previous changed contents. A stranded .bak is restored at
// startup when the live file is absent. Read-only file_bin access still streams.
//
// Every other operation (deletes, renames, file_bin open, folder
// operations) first waits for the queue to empty, so the order of changes on
// the card always matches the order the game made them.

#include "file_system.h"

FileSystem* CtrFileSystem_create(const char* bundlePath, const char* savePath);
// Waits for every queued write, then frees everything.
void CtrFileSystem_destroy(FileSystem* fs);
// Waits for every queued write to reach the SD card.
void CtrFileSystem_flush(FileSystem* fs);
// The same, but only until deadline (svcGetSystemTick ticks), for the APT sleep/HOME hook (z_sleepflush.c). Returns
// how many writes are still queued: 0 when all are done (written, or given up on with CtrSave_failed set); otherwise
// the deadline came first, and they stay queued and are written after it.
int CtrFileSystem_flushBy(FileSystem* fs, uint64_t deadline);
// z_overlayread.c: readSaveFile's and readIndexed's read: readWhole, then z_overlayread.c's reader if that
// fails. The whole file at fullPath with a NUL after it; false only when it isn't there. On the main thread a file
// that is there but can't be read whole stops the game.
bool CtrFileSystem_readWhole(const char* fullPath, int32_t maxSize, uint8_t** outData, int32_t* outSize);
// delerr1348 r2 (z_overlayread.c): true when no file is at fullPath, asked after a remove of it failed: a read-only open
// says so, or a folder is there. The remove's errno and a failed stat never count.
bool CtrFileSystem_nothingAt(const char* fullPath);
// ctr_file_system.c: readWhole itself, strict (false on any failure, errno as it left it), maxSize INT32_MAX.
bool CtrFileSystem_readStrict(const char* fullPath, uint8_t** outData, int32_t* outSize);

#ifdef ENABLE_WAD16
#include "sandbox_file_system.h"

// Before the game's first read of a save, once savesRead: judges them, and restores a damaged one's backup.
bool CtrFileSystem_savesRead(FileSystem* fs); // the writer has read ahead the files checkSaves judges
void CtrFileSystem_checkSaves(FileSystem* fs);

// Bind the exact boot sandbox and its CFS backing, then subscribe that sandbox to endpointEvent. Unbind before
// teardown. All public receipt calls are on the game thread; only the writer publishes completion concurrently.
void CtrSavereceipt_bind(FileSystem* endpoint, FileSystem* backing);
void CtrSavereceipt_unbind(FileSystem* endpoint);
void CtrSavereceipt_endpointEvent(FileSystem* endpoint, SandboxSaveEvent event);

// Zero means no receipt. Around each original synchronous close write to this endpoint, set one role (1: primary,
// 2: continuation, 4: summary) and clear it with role(generation, 0), even if the write never reached CFS.
uint32_t CtrSavereceipt_begin(FileSystem* endpoint);
void CtrSavereceipt_role(uint32_t generation, unsigned role);
void CtrSavereceipt_seal(uint32_t generation);
void CtrSavereceipt_abandon(uint32_t generation);
bool CtrSavereceipt_succeeded(uint32_t generation);
#endif
