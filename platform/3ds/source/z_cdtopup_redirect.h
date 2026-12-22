// cdtopup (UNDERTALE only): forced into engine/src/colline_gm14.c alone (CMakeLists.txt). Its one malloc,
// cdInstanceCreate's table for a new instance's variables, goes to Cdtopup_malloc (z_cdtopup.c), which counts
// selfvars_pool_empty and calls malloc. An asm label, so GCC still knows the call is malloc's and cdInstanceCreate's
// code is unchanged but for the call target. The file's top-up (cdTopupStep) calls malloc by its own name.
#pragma once
#include <stddef.h>

#include "z_cdtopup.h"

void* malloc(size_t size) __asm__("Cdtopup_malloc");
