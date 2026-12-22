#pragma once

#ifdef ENABLE_WAD16
#include <stddef.h>

struct FileSystem;
void CtrDrop_checkSaves(struct FileSystem* saves);
struct Runner;
void CtrDrop_missing(const char* format, const char* path) __attribute__((noreturn));
void CtrDrop_badAudioPackage(const char* path) __attribute__((noreturn));
void CtrMain_failAudioStartup(struct Runner* runner, const char* path, size_t oomBytes) __attribute__((noreturn));
#else
#define CtrDrop_checkSaves(saves) ((void) 0)
#define CtrDrop_missing fatalScreen
#endif
