// froghint: the Ruins Froggit's 3DS Mode hint.
//
// UNDERTALE runs here as its PC version, so one Froggit in the Ruins gives the PC fullscreen-key hint over the first
// three boxes of its four-box talk. That key does nothing on a 3DS. In their place the Froggit points at the Battles
// setting's "3DS Mode" (SELECT opens the options; 3DS Options, then Battles), in three boxes that end the talk: the
// third ends with the close code, so the talk's fourth box is never shown. The third keeps the original's count of
// frogs, which a later frog's line calls back to. Nothing else in the talk, the game's code or its state changes; the
// game substitutes the three-box hint in its English text map.
//
// The game's English text table pushes each of those three strings from the data.win's string table (STRG). At
// VM_create, before any game code runs, CtrFroghint_register points those three STRG entries at our strings. What it
// may replace comes from froghint_guards.inc, which tools/aot/froghint.py generates from a recognized data.win.
// Each row records the value's STRG index, length, push offset and SHA-1 digest, plus the key's STRG index and push
// offset. The include contains only guard metadata and digests. The builder checks the original bytecode for other
// pushes of each value. The swap rests on the data the VM loaded:
// - text: each entry lies wholly inside the STRG buffer (its length prefix, the expected bytes and the terminator,
//   checked before any byte of it is read). Its length prefix and digest match the builder's and the terminator
//   follows the expected number of bytes.
// - site: the loaded bytecode at the value's offset pushes that entry, and at the key's offset pushes that key, so a
//   moved or rebuilt text table keeps the game's line.
// Known limit: the runtime doesn't scan the rest of the bytecode for other pushes of the three
// entries (5 MB on every boot). A data.win edited by hand so that another script pushes one of them, with the text
// table and the entries unchanged, would show our text in that script's line too.
// No file digest is involved: the data check's digest can come from a cache keyed by path, size and mtime, so it can
// describe other bytes than the VM loaded. Data that passes both checks for every entry gets our text (Steam and GOG
// alike); any other keeps the game's line. All entries are checked in full before any pointer changes; all are
// replaced or none. Other languages use other entries and are not touched. Our strings are outside the STRG buffer,
// so the VM treats them as ordinary strings: a map or variable that keeps one keeps its own copy
// (RValue_isStaticString).
//
// The interpreter and the AOT code both read ctx->dataWin->strg.strings[] when they push a string, so both see ours.
// AOT code is compiled from the builder's data and runs only where the loaded bytecode matches (aotMatches checks a
// digest of each entry's bytecode). A second VM on the same data finds our pointers already in place, checks the
// sites again, and leaves them.
//
// Late code and constants (.text_froghint, .rodata_froghint): platform/3ds/late_reserve.ld. The chain at VM_create:
// __wrap_Btnprompt_registerAll (z_utold_contblack.c) -> CtrUtWindow_register (z_utwindow.c) -> CtrFroghint_register
// -> the real Btnprompt_registerAll. z_utwindow.c's one call names this unit (CMakeLists.txt); the file doesn't change.
// The bytecode is still wholly in memory then (main.c moves it to its cache file after VM_create).
// Host test: tools/aot/test_froghint.py (FROGHINT_HOST_TEST).
#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(FROGHINT_HOST_TEST))
#include "data_win.h"
#include "log.h"
#include "sha1.h"
#include "vm.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef FROGHINT_HOST_TEST
#define FH_TEXT
#define FH_KNOWN
#define FH_DIGEST
#define FH_RO
#else
#define FH_TEXT __attribute__((noinline, section(".text_froghint")))
#define FH_KNOWN __attribute__((noinline, section(".text_froghint_known")))
#define FH_DIGEST __attribute__((noinline, section(".text_froghint_digest")))
#define FH_RO __attribute__((section(".rodata_froghint")))
#endif

enum { FH_ROWS = 3 };
enum { FH_INDEX, FH_LENGTH, FH_DIGEST_OFFSET, FH_SITE, FH_KEY, FH_KEY_SITE, FH_COLUMNS };
enum { FH_SHA1_BYTES = 20, FH_STORAGE_BYTES = 198 };
// A string push: opcode 0xC0 (Push), first type 6 (string); its second word is the STRG index.
#define FH_PUSH_MASK 0xFF0F0000u
#define FH_PUSH_STRING 0xC0060000u

#include "froghint_guards.inc"
static const uint32_t fhRows[FH_ROWS][FH_COLUMNS] FH_RO = { FH_GUARD_ROWS };
// Keep the existing late constant slot. Only the three digests are initialized.
static const unsigned char fhBytes[FH_STORAGE_BYTES] FH_RO = { FH_GUARD_DIGESTS };

// Our text, in the game's codes: ^1 a short pause, & a new line, / the end of a box, /%% the end of the talk.
static const char fhBox1[] FH_RO = "* Ribbit ribbit^1.&* (I heard SELECT can put&  battles in \"3DS Mode.\")/";
static const char fhBox2[] FH_RO = "* (One screen for the enemy^1,&  one for you.^1)/";
static const char fhBox3[] FH_RO = "* (Two screens.^1 Three frogs.^1&  Wait^1, weren't there four?^1)/%%";
static const char* const fhText[FH_ROWS] FH_RO = { fhBox1, fhBox2, fhBox3 };
static const char fhLog[] FH_RO = "Froggit hint: %u of %u strings\n";

void __real_Btnprompt_registerAll(VMContext* ctx);
void CtrFroghint_register(VMContext* ctx);

static FH_DIGEST bool fhDigestMatches(const char* s, const unsigned char* expected, uint32_t length) {
    SHA1_CTX hash;
    unsigned char digest[FH_SHA1_BYTES];
    SHA1Init(&hash);
    SHA1Update(&hash, (const unsigned char*) s, length);
    SHA1Final(digest, &hash);
    return memcmp(digest, expected, sizeof(digest)) == 0;
}

// Recognize an already replaced string or a bounded STRG entry with the expected length and digest.
static FH_KNOWN bool fhKnown(const DataWin* dw, uint32_t i) {
    uint32_t index = fhRows[i][FH_INDEX], length = fhRows[i][FH_LENGTH];
    uint32_t digestOffset = fhRows[i][FH_DIGEST_OFFSET];
    const Strg* strg = &dw->strg;
    if (strg->strings == nullptr || index >= strg->count || strg->strings[index] == nullptr) return false;
    const char* s = strg->strings[index];
    if (s == fhText[i]) return true;
    if (dw->strgBuffer == nullptr || digestOffset > sizeof(fhBytes) - FH_SHA1_BYTES) return false;
    uintptr_t at = (uintptr_t) s - (uintptr_t) dw->strgBuffer; // wraps past the size when s is below the buffer
    size_t size = dw->strgBufferSize;
    if (at < 4 || at > size || length >= size - at) return false;
    uint32_t prefix;
    memcpy(&prefix, s - 4, sizeof(prefix));
    return prefix == length && s[length] == '\0' && fhDigestMatches(s, fhBytes + digestOffset, length);
}

// The two words at file offset site, if both lie in [base, end): a string push and its STRG index.
static FH_TEXT bool fhPushAt(const uint8_t* code, uint32_t base, uint32_t end, uint32_t site, uint32_t index) {
    if (site < base || site > end || end - site < 8 || (site & 3) != 0) return false;
    uint32_t w[2];
    memcpy(w, code + (site - base), sizeof(w));
    return (w[0] & FH_PUSH_MASK) == FH_PUSH_STRING && w[1] == index;
}

// Whether the loaded bytecode pushes each row's entry at the builder's site, beside the push of its key. The bytecode
// buffer starts at the lowest code entry and covers every entry's bytes, up to the furthest any present entry reaches.
static FH_TEXT bool fhSites(const DataWin* dw) {
    const uint8_t* code = dw->bytecodeBuffer;
    uint32_t base = (uint32_t) dw->bytecodeBufferBase, end = base;
    if (code == nullptr || dw->code.entries == nullptr) return false;
    for (uint32_t e = 0; dw->code.count > e; e++) {
        const CodeEntry* entry = &dw->code.entries[e];
        if (!entry->present) continue;
        uint32_t at = entry->bytecodeAbsoluteOffset;
        if (at < base || entry->length > UINT32_MAX - at) return false;
        if (at + entry->length > end) end = at + entry->length;
    }
    for (uint32_t i = 0; FH_ROWS > i; i++) {
        if (!fhPushAt(code, base, end, fhRows[i][FH_SITE], fhRows[i][FH_INDEX]) ||
            !fhPushAt(code, base, end, fhRows[i][FH_KEY_SITE], fhRows[i][FH_KEY])) return false;
    }
    return true;
}

FH_TEXT void CtrFroghint_register(VMContext* ctx) {
    __real_Btnprompt_registerAll(ctx);
    const DataWin* dw = ctx != nullptr ? ctx->dataWin : nullptr;
    // All boxes or none: some alone would leave the talk part ours.
    uint32_t known = 0;
    for (uint32_t i = 0; dw != nullptr && FH_ROWS > i; i++) known += fhKnown(dw, i);
    bool swap = known == FH_ROWS && fhSites(dw);
    if (swap) {
        for (uint32_t i = 0; FH_ROWS > i; i++) dw->strg.strings[fhRows[i][FH_INDEX]] = fhText[i];
    }
    logInfo(fhLog, (unsigned) (swap ? FH_ROWS : 0), (unsigned) FH_ROWS);
}
#endif
