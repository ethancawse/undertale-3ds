#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(TEST_SUBSTRCURSOR))

#define RValue_toRealOther Colflip14_toRealOther
#define RValue_toInt32Other Colflip14_toInt32Other
#ifdef __3DS__
#define RVALUE_OTHER_EXTERN
#endif
#include "vm_builtins.h"
#include "string_cursor.h"
#include "stb_ds.h"
#include "text_utils.h"

#define SUBSTR_CODE __attribute__((section(".text_substrcursor")))

#ifdef CTRPORT_SUBSTRCURSOR_STATS
#define COUNT_CURSOR(cursor, field) ((cursor)->field++)
#else
#define COUNT_CURSOR(cursor, field) ((void) 0)
#endif

// Compare through the terminator. This proves both byte equality and length in
// one pass, even when a buffer has been edited, reused, or copied elsewhere.
static SUBSTR_CODE StringCursorEntry* findSnapshot(StringCursor* cursor, const char* str) {
    StringCursorEntry* entry = &cursor->entries[cursor->recent];
    if (entry->populated && strcmp(entry->bytes, str) == 0) {
        COUNT_CURSOR(cursor, hits);
        return entry;
    }

    entry = &cursor->entries[cursor->recent ^ 1];
    if (entry->populated && strcmp(entry->bytes, str) == 0) {
        cursor->recent ^= 1;
        COUNT_CURSOR(cursor, hits);
        return entry;
    }

    // memchr stops at the terminator and devkitARM checks aligned words.
    const char* end = memchr(str, 0, STRING_CURSOR_CAP + 1);
    if (end == nullptr) {
        COUNT_CURSOR(cursor, overCap);
        return nullptr;
    }
    int32_t length = (int32_t) (end - str);
    bool ascii = true;
    bool charAtCompatible = true;
    bool previousAscii = false;
    for (int32_t i = 0; i < length; i++) {
        uint8_t byte = (uint8_t) str[i];
        if (previousAscii && (byte & 0xc0) == 0x80) charAtCompatible = false;
        previousAscii = byte < 0x80;
        ascii &= previousAscii;
    }

    COUNT_CURSOR(cursor, misses);
    cursor->recent ^= 1;
    memcpy(entry->bytes, str, (size_t) length + 1);
    entry->length = length;
    entry->index = 0;
    entry->offset = 0;
    entry->ascii = ascii;
    entry->charAtCompatible = charAtCompatible;
    entry->populated = true;
    return entry;
}

static SUBSTR_CODE int32_t byteAt(StringCursorEntry* entry, const char* str, int32_t index) {
    if (entry->ascii) return index < entry->length ? index : entry->length;

    int32_t start = 0;
    int32_t skip = index;
    if (index >= entry->index) {
        start = entry->offset;
        skip -= entry->index;
    }
    int32_t offset = start + TextUtils_utf8AdvanceCodepoints(str + start, entry->length - start, skip);
    entry->index = index;
    entry->offset = offset;
    return offset;
}

static SUBSTR_CODE RValue copyBytes(const char* str, int32_t length) {
    char* result = malloc((size_t) length + 1);
    if (result == nullptr) abort();
    memcpy(result, str, (size_t) length);
    result[length] = '\0';
    return RValue_makeOwnedString(result);
}

static SUBSTR_CODE RValue cursorCopy(VMContext* ctx, RValue* args, int32_t argCount) {
    StringCursor* cursor = ctx->stack.stringCursor;
    if (argCount < 3 || args[0].type != RVALUE_STRING || args[0].string == nullptr)
        return cursor->copyFallback(ctx, args, argCount);

    int32_t count = RValue_toInt32(args[2]);
    if (count <= 0) return copyBytes(args[0].string, 0);

    int32_t index = RValue_toInt32(args[1]);
    if (index == INT32_MIN) return cursor->copyFallback(ctx, args, argCount);

    const char* str = args[0].string;
    StringCursorEntry* entry = findSnapshot(cursor, str);
    if (entry == nullptr) return cursor->copyFallback(ctx, args, argCount);

    int32_t start = byteAt(entry, str, index > 0 ? index - 1 : 0);
    int32_t remaining = entry->length - start;
    int32_t length = entry->ascii ? (count < remaining ? count : remaining)
                                 : TextUtils_utf8AdvanceCodepoints(str + start, remaining, count);
    uint8_t lead = (uint8_t) str[start];
    if (length == 1 && lead < 0x80) return RValue_makeString(RValue_asciiStrings[lead]);
    return copyBytes(str + start, length);
}

static SUBSTR_CODE RValue cursorCharAt(VMContext* ctx, RValue* args, int32_t argCount) {
    StringCursor* cursor = ctx->stack.stringCursor;
    if (cursor == nullptr || argCount < 2 || args[0].type != RVALUE_STRING || args[0].string == nullptr)
        return StringCursor_legacyCharAt(ctx, args, argCount);

    int32_t index = RValue_toInt32(args[1]);
    if (index == INT32_MIN) return StringCursor_legacyCharAt(ctx, args, argCount);

    const char* str = args[0].string;
    StringCursorEntry* entry = findSnapshot(cursor, str);
    // The legacy ASCII batching can stop immediately after an ASCII byte, even
    // when a malformed continuation follows it. Keep its original walk there.
    if (entry == nullptr || !entry->charAtCompatible) return StringCursor_legacyCharAt(ctx, args, argCount);

    int32_t start = byteAt(entry, str, index > 0 ? index - 1 : 0);
    uint8_t lead = (uint8_t) str[start];
    if (lead < 0x80) return RValue_makeString(RValue_asciiStrings[lead]);

    int32_t end = start;
    TextUtils_decodeUtf8(str, entry->length, &end);
    return copyBytes(str + start, end - start);
}

// utgCharAt uses the same indirect call on its slow branch as before.
BuiltinFunc const StringCursor_charAtTarget __attribute__((section(".rodata_substrcursor"))) = cursorCharAt;

SUBSTR_CODE void StringCursor_registerAfterCircle(VMContext* ctx) {
    UtFlames_registerCircle(ctx);
    StringCursor* cursor = calloc(1, sizeof(*cursor));
    ctx->stack.stringCursor = cursor;

    if (cursor == nullptr) return;
    // The legacy registration's copy name is an unnamed literal.
    static const char copyName[] = "string_copy";
    ptrdiff_t index = shgeti(ctx->builtinMap, copyName);
    if (index >= 0 && ctx->builtinMap[index].value != nullptr) {
        cursor->copyFallback = ctx->builtinMap[index].value;
        ctx->builtinMap[index].value = cursorCopy;
    }
}

#ifdef __3DS__
// Keep the VM allocation and every stack operand at their existing offsets.
_Static_assert(offsetof(VMStack, slots) == 8 && sizeof(VMStack) == 8 + sizeof(((VMStack*)0)->slots),
               "The 3DS cursor pointer must fit in VMStack's alignment gap");
#endif

void __real_VM_free(VMContext* ctx);
void __wrap_VM_free(VMContext* ctx);
SUBSTR_CODE void __wrap_VM_free(VMContext* ctx) {
    // VM_reset, part of VM_free, owns the remaining VM teardown.
    StringCursor* cursor = ctx == nullptr ? nullptr : ctx->stack.stringCursor;
    __real_VM_free(ctx);
    free(cursor);
}
#endif
