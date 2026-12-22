#include "ctr_data_version.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct KnownFile {
    const char* game;
    const char* part;
    uint64_t size;
    const char* digest;
} KnownFile;
#define DATA_VERSIONS_BASE_ONLY // revision 1 rows here; later rows in the table at the end of the file
#define DATA_VERSION(game, part, size, digest) {game, part, DATA_VERSION_SIZE(size), digest},
static const KnownFile knownFiles[] = {
#include "../data_versions.inc"
};
#undef DATA_VERSION

typedef struct Sha256 {
    uint32_t h[8];
    uint64_t bytes;
    uint8_t block[64];
    size_t used;
} Sha256;

static uint32_t rotate(uint32_t x, unsigned bits) {
    return (x >> bits) | (x << (32 - bits));
}

static void shaBlock(Sha256* sha, const uint8_t* data) {
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
    };
    uint32_t w[64];
    for (size_t i = 0; i < 16; i++) {
        const uint8_t* p = data + i * 4;
        w[i] = ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3];
    }
    for (size_t i = 16; i < 64; i++) {
        uint32_t x = w[i - 15], y = w[i - 2];
        w[i] = w[i - 16] + (rotate(x, 7) ^ rotate(x, 18) ^ (x >> 3)) + w[i - 7]
             + (rotate(y, 17) ^ rotate(y, 19) ^ (y >> 10));
    }
    uint32_t a = sha->h[0], b = sha->h[1], c = sha->h[2], d = sha->h[3];
    uint32_t e = sha->h[4], f = sha->h[5], g = sha->h[6], h = sha->h[7];
    for (size_t i = 0; i < 64; i++) {
        uint32_t t1 = h + (rotate(e, 6) ^ rotate(e, 11) ^ rotate(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
        uint32_t t2 = (rotate(a, 2) ^ rotate(a, 13) ^ rotate(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        h = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
    }
    sha->h[0] += a; sha->h[1] += b; sha->h[2] += c; sha->h[3] += d;
    sha->h[4] += e; sha->h[5] += f; sha->h[6] += g; sha->h[7] += h;
}

static void shaUpdate(Sha256* sha, const uint8_t* data, size_t size) {
    sha->bytes += size;
    while (size > 0) {
        if (sha->used == 0 && size >= 64) {
            shaBlock(sha, data);
            data += 64;
            size -= 64;
        } else {
            size_t take = 64 - sha->used;
            if (take > size) take = size;
            memcpy(sha->block + sha->used, data, take);
            sha->used += take;
            data += take;
            size -= take;
            if (sha->used == 64) {
                shaBlock(sha, sha->block);
                sha->used = 0;
            }
        }
    }
}

static void shaFinish(Sha256* sha, char digest[65]) {
    uint64_t bits = sha->bytes * 8;
    uint8_t tail[128] = {0x80};
    size_t padding = sha->used < 56 ? 56 - sha->used : 120 - sha->used;
    for (size_t i = 0; i < 8; i++) tail[padding + i] = (uint8_t) (bits >> (56 - i * 8));
    shaUpdate(sha, tail, padding + 8);
    for (size_t i = 0; i < 8; i++) snprintf(digest + i * 8, 9, "%08lx", (unsigned long) sha->h[i]);
}

// Builder-verified receipts bind to the real FAT archive time on first use. They are not independent
// per-boot content proofs: they authorize chapter guards, crisp art, room and sound plans as well as the notice.
// AOT dispatch separately validates actual bytecode.
FILE* BxReceipt_open(const char* cachePath, const char* mode);
#if defined(__3DS__) || defined(BX_RECEIPT_HOST_TEST)
#define fopen BxReceipt_open
#endif
static bool readCache(const char* cachePath, const char* path, const struct stat* st, char digest[65]) {
    FILE* f = fopen(cachePath, "r");
    if (f == NULL) return false;
    unsigned revision = 0;
    unsigned long long size = 0;
    long long mtime = 0;
    char savedPath[768];
    bool ok = fscanf(f, "%u %llu %lld %64s\n", &revision, &size, &mtime, digest) == 4
           && fgets(savedPath, sizeof(savedPath), f) != NULL;
    fclose(f);
    if (!ok) return false;
    savedPath[strcspn(savedPath, "\r\n")] = '\0';
    return revision == DATA_VERSIONS_REVISION && size == (uint64_t) st->st_size && mtime == (long long) st->st_mtime
        && strcmp(savedPath, path) == 0 && strlen(digest) == 64 && strspn(digest, "0123456789abcdef") == 64;
}
#undef fopen

static void writeCache(const char* cachePath, const char* path, const struct stat* st, const char* digest) {
    if (strpbrk(path, "\r\n") != NULL) return;
    FILE* f = fopen(cachePath, "w");
    if (f == NULL) return;
    fprintf(f, "%u %llu %lld %s\n%s\n", DATA_VERSIONS_REVISION, (unsigned long long) st->st_size,
            (long long) st->st_mtime, digest, path);
    fclose(f); // A partial/unwritable cache is ignored next boot.
}
#include "ctr_data_version_mem.h" // UTSCOURD F4 (UNDERTALE): the check's buffer allocation is noted
CtrDataVersionResult CtrDataVersion_check(const char* path, const char* game, const char* part,
                                        const char* cachePath, void (*progress)(void), bool* cached, char digest[65]) {
    *cached = false;
    digest[0] = '\0';
    struct stat before, after;
    if (stat(path, &before) != 0 || before.st_size < 0) return CTR_DATA_UNREADABLE;
    *cached = readCache(cachePath, path, &before, digest);
    if (!*cached) {
        digest[0] = '\0';
        FILE* f = fopen(path, "rb");
        if (f == NULL) return CTR_DATA_UNREADABLE;
        uint8_t* buffer = malloc(65536);
        if (buffer == NULL) { fclose(f); return CTR_DATA_UNREADABLE; }
        Sha256 sha = {{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}, 0, {0}, 0};
        size_t size;
        while ((size = fread(buffer, 1, 65536, f)) != 0) {
            shaUpdate(&sha, buffer, size);
            if (progress != NULL) progress();
        }
        bool ok = !ferror(f) && sha.bytes == (uint64_t) before.st_size;
        if (fclose(f) != 0) ok = false;
        free(buffer);
        if (!ok || stat(path, &after) != 0 || before.st_size != after.st_size || before.st_mtime != after.st_mtime)
            return CTR_DATA_UNREADABLE;
        shaFinish(&sha, digest);
        writeCache(cachePath, path, &before, digest);
    }
    for (size_t i = 0; i < sizeof(knownFiles) / sizeof(knownFiles[0]); i++) {
        const KnownFile* known = &knownFiles[i];
        if (known->size == (uint64_t) before.st_size && strcmp(known->game, game) == 0
            && strcmp(known->part, part) == 0 && strcmp(known->digest, digest) == 0) return CTR_DATA_KNOWN;
    }
    return CTR_DATA_UNKNOWN;
}
#undef malloc // (UTSCOURD F4: CtrDataVersion_check only)
#ifdef CTRPORT_G95BURST
// g95burst's certificates (engine/src/z_g95burst.inc, g95Bind): SHA-256 of the untagged G95 Draw's live bytes and
// of scripts 165 and 2025 with the facts their fronts rely on. Both read before the lease exists.
// Late code and constants only (.text.late.g95burst, .rodata.late.g95burst): nothing here moves the base layout. The
// pins are the digests' eight words; g95Matches pads as shaFinish does and compares the words, so shaFinish keeps its
// single caller (CtrDataVersion_check inlines it as without g95burst).
#define G95_CERT __attribute__((noinline, optimize("Os"), section(".text.late.g95burst")))
#define G95_CONST __attribute__((section(".rodata.late.g95burst")))
static const Sha256 g95Initial G95_CONST = {
    {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}, 0, {0}, 0};
static const uint32_t g95DrawPin[8] G95_CONST = { // d90a56a3...71ec04b2
    0xd90a56a3, 0x1837e88b, 0x934f54c6, 0x873ae162, 0x717ecb52, 0x5e362ff6, 0x220945cb, 0x71ec04b2};
static const uint32_t g95PairPin[8] G95_CONST = { // f01b39b5...3b08cd07
    0xf01b39b5, 0xe740b459, 0xa44da8b4, 0xa146815e, 0xf79f8541, 0x608a056c, 0x8c9178b5, 0x3b08cd07};
static const uint32_t g95FactPin[8] G95_CONST = { // fb38072f...6f6529af
    0xfb38072f, 0x18bd7977, 0x2898b446, 0x96a6fa0d, 0xc712006a, 0x607e3628, 0xe6e96cfb, 0x6f6529af};
static const char g95NoName[] G95_CONST = "";
static G95_CERT bool g95Matches(Sha256* sha, const uint32_t pin[8]) {
    uint64_t bits = sha->bytes * 8;
    uint8_t tail[128] = {0x80};
    size_t padding = sha->used < 56 ? 56 - sha->used : 120 - sha->used;
    for (size_t i = 0; i < 8; i++) tail[padding + i] = (uint8_t) (bits >> (56 - i * 8));
    shaUpdate(sha, tail, padding + 8);
    return memcmp(sha->h, pin, sizeof(sha->h)) == 0;
}
bool G95Burst_digest(const uint8_t* bytes, size_t size);
__attribute__((noinline, section(".text.late.g95burst")))
bool G95Burst_digest(const uint8_t* bytes, size_t size) {
    Sha256 sha = g95Initial;
    shaUpdate(&sha, bytes, size);
    return g95Matches(&sha, g95DrawPin);
}

#include "runner.h"
#include "binary_utils.h"

// The patched script then Create bytes; then the facts as NUL-ended names and little-endian i32s, including the
// resolved builtin IDs and the Create event's actions.
static G95_CERT void g95Int(Sha256* s, int32_t n) { shaUpdate(s, (const uint8_t*) &n, 4); }
static G95_CERT void g95String(Sha256* s, const char* name) {
    if (!name) name = g95NoName;
    shaUpdate(s, (const uint8_t*) name, strlen(name) + 1);
}
static G95_CERT void g95Var(Sha256* s, const DataWin* d, const uint8_t* at) {
    // Offsets and indices are trusted only after the entire patched byte pair matches.
    const Variable* v = &d->vari.variables[BinaryUtils_readUint32Aligned(at) & 0x07ffffffu];
    g95String(s, v->name);
    g95Int(s, v->instanceType);
    g95Int(s, v->varID);
    g95Int(s, v->builtinVarId);
}
bool G95Burst_pairDigest(const DataWin*, const uint8_t*, const uint8_t*);
G95_CERT bool G95Burst_pairDigest(const DataWin* d, const uint8_t* b, const uint8_t* c) {
    const CodeEntry *script = &d->code.entries[165], *create = &d->code.entries[2025];
    Sha256 s = g95Initial;
    shaUpdate(&s, b, script->length);
    shaUpdate(&s, c, create->length);
    if (!g95Matches(&s, g95PairPin)) return false;
    s = g95Initial;
    g95String(&s, script->name); g95Int(&s, script->localsCount); g95Int(&s, script->argumentsCount);
    g95String(&s, create->name); g95Int(&s, create->localsCount); g95Int(&s, create->argumentsCount);
    static const uint8_t constants[] G95_CONST = {0, 8, 16, 0x2c, 0x90};
    for (unsigned i = 0; i < sizeof(constants); ++i) g95Int(&s, (int16_t) BinaryUtils_readUint32Aligned(b + constants[i]));
    g95Int(&s, BinaryUtils_readUint32Aligned(b + 0x18));
    g95Int(&s, (int16_t) BinaryUtils_readUint32Aligned(b + 0x28));
    g95String(&s, d->func.functions[6].name);
    static const uint8_t vars[] G95_CONST = {0x24,0x34,0x54,0x70,0x8c,0xbc,0xe4,0xd0,0x3c,0x5c,0x78,0x98,0xa0};
    for (unsigned i = 0; i < sizeof(vars); ++i) g95Var(&s, d, b + vars[i]);
    for (unsigned i = 0; i < 84; i += 12) {
        g95Int(&s, (int16_t) BinaryUtils_readUint32Aligned(c + i));
        g95Int(&s, BinaryUtils_readUint32Aligned(c + i + 4));
        g95Var(&s, d, c + i + 8);
    }
    const GameObject* o = &d->objt.objects[500];
    if (!o->present) return false;
    g95String(&s, o->name); g95Int(&s, o->parentId);
    const ObjectEventList* list = &o->eventLists[EVENT_CREATE];
    g95Int(&s, list->eventCount);
    for (unsigned i = 0; i < list->eventCount; ++i) {
        const ObjectEvent* e = &list->events[i];
        g95Int(&s, e->eventSubtype); g95Int(&s, e->actionCount);
        for (unsigned j = 0; j < e->actionCount; ++j) g95Int(&s, e->actions[j].codeId);
    }
    int scripts = 0;
    for (unsigned i = 0; i < d->scpt.count; ++i) {
        const Script* sc = &d->scpt.scripts[i];
        if (sc->present && sc->codeId == 165) { ++scripts; g95String(&s, sc->name); }
    }
    g95Int(&s, scripts);
    return g95Matches(&s, g95FactPin);
}
#undef G95_CERT
#undef G95_CONST
#endif
// ===[ nativemac: rows added after revision 1 (late code and data; platform/3ds/late_reserve.ld) ]===
//
// knownFiles above keeps revision 1's rows, so its size and every constant after it stay where main has them. Rows
// added later (UNDERTALE's macOS file, revision 2) live here, in the late text block, with their strings in place, and
// a wrapper of CtrDataVersion_check (--wrap, CMakeLists.txt) looks them up when the first table doesn't know the file.

#undef DATA_VERSIONS_BASE_ONLY
#define DATA_VERSIONS_LATE_ONLY
typedef struct LateKnownFile {
    uint64_t size;
    char game[12];
    char part[20];
    char digest[65];
} LateKnownFile;

#define DATA_VERSION(game, part, size, digest) {DATA_VERSION_SIZE(size), game, part, digest},
static const LateKnownFile lateKnownFiles[] __attribute__((aligned(8), section(".rodata.nativemac_in_text"))) = {
#include "../data_versions.inc"
};
#undef DATA_VERSION

// A link of CtrDataVersion_check's wrap chain (its order: ctr_wrap_chain.h).
#include "ctr_wrap_chain.h"

__attribute__((noinline, section(".text.late.nativemac"))) CtrDataVersionResult CTR_DATAVERSION_NATIVEMAC(
    const char* path, const char* game, const char* part, const char* cachePath, void (*progress)(void), bool* cached,
    char digest[65]) {
    CtrDataVersionResult result = CTR_DATAVERSION_AFTER_NATIVEMAC(path, game, part, cachePath, progress, cached, digest);
    struct stat st;
    if (result != CTR_DATA_UNKNOWN || stat(path, &st) != 0) return result;
    for (size_t i = 0; i < sizeof(lateKnownFiles) / sizeof(lateKnownFiles[0]); i++) {
        const LateKnownFile* known = &lateKnownFiles[i];
        if (known->size == (uint64_t) st.st_size && strcmp(known->game, game) == 0 && strcmp(known->part, part) == 0
            && strcmp(known->digest, digest) == 0) return CTR_DATA_KNOWN;
    }
    return result;
}

// DR cold verification only; UNDERTALE keeps its original implementation and bytes.
#if defined(ENABLE_WAD17) && (defined(__3DS__) || defined(BX_COLD_HOST_TEST))
#include "ctr_data_version_cold.inc"
#endif

// ===[ UTSCOURD, UNDERTALE only: an allocation failure isn't an SD read ]===
//
// CtrDataVersion_check's 64 KB read buffer (ctr_data_version_mem.h sends its malloc here). Its failure made the check
// answer CTR_DATA_UNREADABLE, so the stop said the SD card couldn't be read. The answer and the stop are as before;
// the flag lets the crash screen (z_argcrash.c's argcrashPaintMem) show the out-of-memory title for it. It holds the
// latest call's outcome: UNDERTALE calls the check once, at start-up (main.c's checkDataVersion), and stops when it
// answers CTR_DATA_UNREADABLE. Own sections, appended (late_reserve.ld: .text_utsdmem, .bss.utsdmem_late).
#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(CTR_DATA_VERSION_MEM_HOST_TEST))
#ifdef __3DS__
#define DATAVERSION_MEM_TEXT __attribute__((noinline, section(".text_utsdmem")))
#define DATAVERSION_MEM_BSS __attribute__((section(".bss.utsdmem_late")))
#else
#define DATAVERSION_MEM_TEXT __attribute__((noinline))
#define DATAVERSION_MEM_BSS
#endif
volatile bool ctrDataVersionNoMemory DATAVERSION_MEM_BSS;

DATAVERSION_MEM_TEXT void* CtrDataVersion_buffer(size_t size) {
    void* buffer = malloc(size);
    ctrDataVersionNoMemory = buffer == NULL;
    return buffer;
}
#endif

#ifdef ENABLE_WAD16
// The bench's sandbox map digest (ctr_benchmark.c's logSandboxMap): this file's SHA-256 over what walk feeds. It pads
// and prints as shaFinish does without calling it, so shaFinish keeps its one caller and CtrDataVersion_check's code
// (which inlines it) stays as it was, as g95Matches does.
static void sha256Feed(void* sink, const void* data, size_t size) {
    shaUpdate(sink, data, size);
}

int32_t CtrDataVersion_sha256Walk(int32_t (*walk)(void*, void (*)(void*, const void*, size_t), void*), void* source,
                                  char digest[65]) {
    Sha256 sha = {{0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}, 0, {0}, 0};
    int32_t answer = walk(source, sha256Feed, &sha);
    uint64_t bits = sha.bytes * 8;
    uint8_t tail[128] = {0x80};
    size_t padding = sha.used < 56 ? 56 - sha.used : 120 - sha.used;
    for (size_t i = 0; i < 8; i++) tail[padding + i] = (uint8_t) (bits >> (56 - i * 8));
    shaUpdate(&sha, tail, padding + 8);
    for (size_t i = 0; i < 8; i++) snprintf(digest + i * 8, 9, "%08lx", (unsigned long) sha.h[i]);
    return answer;
}
#endif
