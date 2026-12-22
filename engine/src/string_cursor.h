#ifndef BS_STRING_CURSOR_H
#define BS_STRING_CURSOR_H

#include "vm.h"

enum { STRING_CURSOR_CAP = 128 };

typedef struct {
    BS_ALIGN(8) char bytes[STRING_CURSOR_CAP + 1];
    uint8_t length;
    bool populated;
    bool ascii;
    bool charAtCompatible;
    int32_t index;
    int32_t offset;
} StringCursorEntry;

typedef struct StringCursor {
    StringCursorEntry entries[2];
    BuiltinFunc copyFallback;
#ifdef CTRPORT_SUBSTRCURSOR_STATS
    uint32_t hits;
    uint32_t misses;
    uint32_t overCap;
#endif
    unsigned int recent;
} StringCursor;

extern BuiltinFunc StringCursor_legacyCharAt;
extern BuiltinFunc const StringCursor_charAtTarget;
void StringCursor_registerAfterCircle(VMContext* ctx);

#endif
