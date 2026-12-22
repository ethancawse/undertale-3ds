#ifndef _BS_SANDBOX_FILE_SYSTEM_H_
#define _BS_SANDBOX_FILE_SYSTEM_H_

#include <stddef.h>

#include "common.h"
#include "file_system.h"

// A file system that can shut the game off from the player's saves for a
// while, for performance tests that load rooms and battles the game's own way
// (which saves, writes ini files and reads save slots).
//
// Disabled, every call goes straight to the real file system. Enabled:
// * writes, deletes and renames only change files kept in memory;
// * reads see those files first, then the bundle (the game folder's own files,
//   read through bundleOnly), never the save area, so the game starts from no
//   saves and settings at all unless something writes them into the sandbox.
// Disabling forgets everything written in the sandbox.
//
// Handles from binaryOpen belong to this file system whichever mode it was in
// when they were opened, so a handle left open across a switch still works.

// Neither file system is owned. bundleOnly may be nullptr (reads of files not
// written in the sandbox then find nothing).
FileSystem* SandboxFileSystem_create(FileSystem* real, FileSystem* bundleOnly);
void SandboxFileSystem_destroy(FileSystem* fs);

void SandboxFileSystem_setEnabled(FileSystem* fs, bool enabled);
bool SandboxFileSystem_isEnabled(FileSystem* fs);
FileSystem* SandboxFileSystem_real(FileSystem* fs);

// UNDERTALE only (defined under ENABLE_WAD16; declared for every build so host views of UT sources see it).
typedef enum {
    SANDBOX_TEXT_FORWARD, SANDBOX_ENABLED, SANDBOX_DISABLED, SANDBOX_DESTROYED,
} SandboxSaveEvent;
// Game-thread notification for the exact sandbox installed for this boot.
// TEXT_FORWARD is emitted only immediately before a disabled sandbox writes through to its backing store.
void SandboxFileSystem_observeSaves(FileSystem* fs, void (*observe)(FileSystem*, SandboxSaveEvent));

// UNDERTALE only (ENABLE_WAD16): feeds the whole map the sandbox holds to feed(sink, ...) in one canonical form, for a
// digest (the bench's end-of-scene line, tools/splitcheck's outcome). The form: the entry count, then each entry in
// strcmp order of its normalized path: the path's length and bytes, 1 for a file or 0 for a deletion, the file's
// length and its bytes (0 and none for a deletion). Counts and lengths are 4-byte little-endian. Returns the entry
// count, or -1 (nothing fed) when fs is null or the sandbox is off. fs is a SandboxFileSystem.
int32_t SandboxFileSystem_walkMap(void* fs, void (*feed)(void* sink, const void* data, size_t size), void* sink);

#endif /* _BS_SANDBOX_FILE_SYSTEM_H_ */
