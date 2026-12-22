#ifndef CTR_SETTINGS_LINE_H
#define CTR_SETTINGS_LINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum {
    CTR_BATTLE_SETTINGS_BUFFER = 128,
    CTR_BATTLE_SETTINGS_LK2 = 1,
    CTR_BATTLE_SETTINGS_PLACE = 2,
    CTR_BATTLE_SETTINGS_STALE = 4,
};
char* CtrBattleSettings_readChunk(char line[CTR_BATTLE_SETTINGS_BUFFER], unsigned flags, FILE* file);

// A full fgets buffer without a newline is an unfinished line. This also
// refuses an unterminated final line that exactly fills the buffer.
static inline __attribute__((always_inline)) bool CtrSettings_chunkContinues(const char* line, size_t n, size_t size) {
    return n + 1 >= size && (n == 0 || line[n - 1] != '\n');
}

// A settings value is one to three decimal digits with optional surrounding
// blanks. A sign, a fraction or any suffix makes the whole value invalid.
static inline __attribute__((always_inline)) int CtrSettings_decimal(const char* at) {
    while (*at == ' ' || *at == '\t') at++;
    int p = 0, digits = 0;
    for (; *at >= '0' && *at <= '9'; at++) {
        if (++digits > 3) return -1;
        p = p * 10 + (*at - '0');
    }
    while (*at == ' ' || *at == '\t' || *at == '\r' || *at == '\n') at++;
    return digits != 0 && *at == '\0' ? p : -1;
}

#endif
