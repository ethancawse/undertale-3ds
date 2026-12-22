#pragma once

#include <stdbool.h>
#include <stddef.h>

// Legacy path chooser, retained in non-shots builds to keep frozen links intact.
bool CtrScreenshot_nextPath(const char* directory, char* path, size_t capacity);

#ifdef CTRPORT_PLAYER_SHOTS
#include <stdio.h>
// Opens the next unused numbered picture, scanning existing entries only once per directory/session.
FILE* CtrScreenshot_openNext(const char* directory, char* path, size_t capacity);
#endif
