// Exact-string PC-height glyph selection. Resolve the lettering pack's
// string references once from the player's already-loaded STRG chunk.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#if defined(ENABLE_WAD16)
#include "ctr_fallback.h"
#include "ctr_notice.h"
#include "ctr_place.h"
#include "data_win.h"
#include "log.h"
#include "runner.h"
#define ASR_TEXT __attribute__((noinline, optimize("Os"), section(".text.late.asrtext")))
static const uint8_t* asrMotion __attribute__((section(".bss.late.asrtext")));
static const uint8_t* asrRule __attribute__((section(".bss.late.asrtext")));

void Asrtext_load(const uint8_t* data, size_t size) ASR_TEXT;
const uint8_t* Asrtext_match(const char* text, size_t len, int32_t font) ASR_TEXT;
int Asrtext_motion(const char* text, size_t len, int32_t font) ASR_TEXT;
void Asrtext_bind(uint8_t* data, size_t size);
Runner* CtrHeldslow_liveRunner(void);

void Asrtext_load(const uint8_t* data, size_t size) {
    asrRule = NULL;
    asrMotion = NULL;
    if (data == NULL || size < 144 || data[0] != 'A' || data[1] != 'T' || data[2] != 'X' || data[3] != '1') return;
    uint32_t len;
    memcpy(&len, data + 8, 4);
    if (len > size - 144 || len == 0 || data[142] == 0) return;
    asrRule = data;
    data += 144 + len;
    size -= 144 + len;
    if (size < 12 || data[0] != 'A' || data[1] != 'S' || data[2] != 'Y' || data[3] != '1') return;
    memcpy(&len, data + 8, 4);
    if (len == size - 12 && len != 0) asrMotion = data;
}

const uint8_t* Asrtext_match(const char* text, size_t len, int32_t font) {
    const uint8_t* rule = asrRule;
    if (rule == NULL) return NULL;
    uint32_t wantedFont, wantedLen;
    memcpy(&wantedFont, rule + 4, 4);
    memcpy(&wantedLen, rule + 8, 4);
    if ((uint32_t) font != wantedFont || len != wantedLen || memcmp(text, rule + 144, len) != 0) return NULL;
    return rule + 12;
}

int Asrtext_motion(const char* text, size_t len, int32_t font) {
    const uint8_t* rule = asrMotion;
    if (rule == NULL) return 0;
    uint32_t wantedFont, wantedLen;
    memcpy(&wantedFont, rule + 4, 4);
    memcpy(&wantedLen, rule + 8, 4);
    return (uint32_t) font == wantedFont && len == wantedLen && memcmp(text, rule + 12, len) == 0;
}

#define ASR_BIND __attribute__((noinline, noipa, optimize("Os"))) UT_EVENT_TEXT(storepack)
#define ASR_BIND_RO UT_EVENT_RODATA(storepack)
static const char asrCrispFallback[] ASR_BIND_RO = "FALLBACK CRISP_TEXT_REFERENCE: UNEXPECTED\n";
static const char asrCrispKind[] ASR_BIND_RO = "Crisp lettering is incomplete.";
static const char asrCrispAdvice[] ASR_BIND_RO = "Some text will use regular lettering.\nCopy the app from the download again.";
static const char asrCrispPath[] ASR_BIND_RO = "romfs:/fonts/undertale.dtst";

// The parser's pointers target the bytes following the u32 length. Bounds
// check against the resident chunk before touching either the length or text.
ASR_BIND static uint32_t asrResolve(const DataWin* dw, const uint8_t* ref, uint8_t out[64],
                                    uint8_t separator, unsigned expected) {
    uint32_t font, index, wanted, len;
    memcpy(&font, ref + 4, 4);
    memcpy(&index, ref + 8, 4);
    memcpy(&wanted, ref + 12, 4);
    if (font >= dw->font.count || index >= dw->strg.count || !dw->strg.strings || !dw->strgBuffer) return 0;
    const char* text = dw->strg.strings[index];
    uintptr_t begin = (uintptr_t) dw->strgBuffer, address = (uintptr_t) text;
    if (!text || address < begin || address - begin < 4 || address - begin >= dw->strgBufferSize) return 0;
    size_t offset = address - begin;
    memcpy(&len, dw->strgBuffer + offset - 4, 4);
    if (!len || len > 64 || len >= dw->strgBufferSize - offset || text[len] != '\0') return 0;
    unsigned splits = 0;
    uint32_t hash = 0x811c9dc5;
    for (uint32_t i = 0; i < len; ++i) {
        uint8_t c = (uint8_t) text[i];
        if (c < 32 || c >= 127 || c == '\\') return 0;
        splits += c == separator;
        hash = (hash ^ c) * 0x01000193u;
        out[i] = c == '#' && separator == '#' ? '\n' : c;
    }
    return splits == expected && hash == wanted ? len : 0;
}

ASR_BIND static bool asrMaterialize(uint8_t* data, size_t size, const DataWin* dw) {
    enum { RULE = 132, REF = 16, HEADER = 12, STACKED = HEADER + RULE, STACKED_REF = REF + RULE,
           SPACE = 44 };
    if ((size != STACKED_REF + SPACE && size != STACKED_REF + REF + SPACE) ||
        data[0] != 'A' || data[1] != 'T' || data[2] != 'X' || data[3] != '2' || data[146] != 1) return false;
    uint8_t stacked[64], moving[64];
    uint32_t first = asrResolve(dw, data, stacked, '#', 2), second = 0;
    if (!first) return false;
    uint8_t* motion = data + STACKED_REF;
    if (size == STACKED_REF + REF + SPACE) {
        if (motion[0] != 'A' || motion[1] != 'S' || motion[2] != 'Y' || motion[3] != '2') return false;
        second = asrResolve(dw, motion, moving, '&', 1);
        if (!second) return false;
    }
    size_t expanded = STACKED + first + (second ? HEADER + second : 0);
    if (expanded > size) return false;

    // Keep the existing draw-time records in RAM. The pack itself contains
    // only the compact references and glyph/layout data.
    memmove(data + HEADER, data + REF, RULE);
    if (second) {
        uint8_t* dest = data + STACKED + first;
        memmove(dest, motion, HEADER);
        motion = dest;
        motion[3] = '1';
        memcpy(motion + 8, &second, 4);
        memcpy(motion + HEADER, moving, second);
    }
    data[3] = '1';
    memcpy(data + 8, &first, 4);
    memcpy(data + STACKED, stacked, first);
    Asrtext_load(data, expanded);
    return true;
}

ASR_BIND void Asrtext_bind(uint8_t* data, size_t size) {
    // The first-room install follows publication of the live runner in main.
    const Runner* runner = CtrHeldslow_liveRunner();
    if (runner && runner->dataWin && asrMaterialize(data, size, runner->dataWin)) return;
    logWarn(asrCrispFallback);
    CtrFallback_note(CTR_FALLBACK_CRISP_TEXT_REFERENCE);
    CtrNotice_report(asrCrispKind, asrCrispPath, asrCrispAdvice);
}
#endif
