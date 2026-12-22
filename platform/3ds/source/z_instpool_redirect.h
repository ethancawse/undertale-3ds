// instpool (z_instpool.c says why): forced into engine/src/instance.c alone (CMakeLists.txt, -include), ahead of
// <stdlib.h>. The asm label sends that file's calls to calloc to Instpool_calloc, and GCC still treats the call as
// calloc's, so Instance_create's code is the same but for the call target.
#include <stddef.h>
void* calloc(size_t count, size_t size) __asm__("Instpool_calloc");
