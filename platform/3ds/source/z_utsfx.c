// utsfx: the sound plan (UNDERTALE). Late code, constants and statics only (platform/3ds/late_reserve.ld):
// nothing here moves existing code or data, and nothing runs per frame or per draw.
//
// A WAV's first play copies it into linear memory on the game thread (ctr_audio_system.c, buildSfx): 6-11 ms for the
// 150-425 KB sounds of the boss fights on the Old models, in the middle of the fight, and the play waits for a
// background read of its data before that, so it starts 10-90 ms late. The builder (tools/roomplan/build_sfxplan.py)
// ships romfs:/roomplan/undertale-sfx.dtp: for each scene (a room; a battle room's battle group), the small PCM WAVs it
// played in our recorded playthroughs (tools/roomplan/records/sounds/), in first-play order, within a byte cap. At each
// room change, in the frame that isn't shown (main.c: CtrRenderer_skipPresent, just before the new room's events run),
// the new scene's sounds not in the cache yet are copied into it, the same copy their first play would make: those the
// scene plays in its first frames right there (CtrAudioSystem_preloadSfx, the same read and copy, within a time
// budget, keeping the texture cache's floor free), the rest by a worker thread from the next frame, once the room's
// textures are prefetched (CtrAudioSystem_queueSfx, keeping 2 MiB free; the texture cache then lets idle tiles go to
// get its floor back, as after a first play's copy). Never pushing another sound out of the cache. A sound the plan
// misses, one not ready yet, or one shed since, loads at its play as before.
//
// The plan is used only when it was made from this exact data.win (the SHA-256 the boot check computed: a link of its
// wrap chain keeps the digest) and its sound and room counts; otherwise it is ignored and logged once.
//
// Hooks (CMakeLists.txt): CtrDataVersion_check (a link of its chain, ctr_wrap_chain.h) and CtrRenderer_skipPresent
// are wrapped, so their callers keep their code.
//
// File (little-endian): a 64-byte header (UtSfxHeader), then per scene a UtSfxScene and count entries of
// u16 sound index, u16 copy size in KiB (rounded up), in first-play order; the scene's first `first` entries are
// those it played in its first frames (build_sfxplan.py FIRST_FRAMES).

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(ENABLE_WAD16) || defined(UTSFX_HOST_TEST)

#define UTSFX_MAGIC 0x50535444u // "DTSP"
#define UTSFX_VERSION 2u
#define UTSFX_NO_SUB 0xFFFFu
#define UTSFX_MAX_SIZE (256u * 1024u)

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint8_t sha256[32];
    uint32_t soundCount;
    uint32_t roomCount;
    uint32_t sceneCount;
    uint32_t bodySize;
    uint32_t checksum; // FNV-1a of the body
    uint32_t reserved;
} UtSfxHeader;

typedef struct {
    uint16_t room;
    uint16_t sub; // battle group, UTSFX_NO_SUB for the room itself
    uint16_t count;
    uint16_t first; // the leading entries played in the scene's first frames
} UtSfxScene;

typedef enum {
    UTSFX_OK,
    UTSFX_NO_FILE,
    UTSFX_BAD_FILE,
    UTSFX_OTHER_DATA,
    UTSFX_OTHER_VERSION,
    UTSFX_NO_DIGEST,
} UtSfxStatus;

#ifndef UTSFX_HOST_TEST
#include <3ds.h>
#include "silentaudit.h"
#include "ctr_benchromfs.h"
#include "ctr_data_version.h"
#include "ctr_renderer.h"
#include "data_win.h"
#include "int_rvalue_hashmap.h"
#include "log.h"
#include "renderer.h"
#include "runner.h"
#include "stb_ds.h"
#include "vm.h"
#ifdef CTRPORT_FIGHTLOAD
#include "ctr_fightload.h"
#endif
#define UTSFX_TEXT __attribute__((noinline, section(".text.late.utsfx")))
#define UTSFX_CONST __attribute__((aligned(4), section(".rodata.utsfx_in_text")))
#define UTSFX_BSS __attribute__((section(".bss.late.utsfx")))
#else
#define UTSFX_TEXT
#define UTSFX_CONST
#define UTSFX_BSS
#endif

// ===[ The file ]===

#ifndef UTSFX_HOST_TEST // z_roomplan.c's RoomPlan_fnv1a, byte-identical (freebytes); the host test links no z_roomplan.c
uint32_t RoomPlan_fnv1a(const uint8_t* data, size_t size); static inline uint32_t utsfxFnv1a(const uint8_t* d, size_t n) { return RoomPlan_fnv1a(d, n); }
#else
UTSFX_TEXT static uint32_t utsfxFnv1a(const uint8_t* data, size_t size) { uint32_t hash = 2166136261u; for (size_t i = 0; size > i; i++) hash = (hash ^ data[i]) * 16777619u; return hash; }
#endif

#ifndef UTSFX_HOST_TEST // z_roomplan.c's (RoomPlan_hexNibble), byte-identical (freebytes)
int RoomPlan_hexNibble(char c); static inline int utsfxNibble(char c) { return RoomPlan_hexNibble(c); }
#else
UTSFX_TEXT static int utsfxNibble(char c) { if (c >= '0' && c <= '9') return c - '0'; if (c >= 'a' && c <= 'f') return c - 'a' + 10; return -1; }
#endif

// Checks a plan against the running data.win. digest: the boot check's lowercase hex SHA-256.
UTSFX_TEXT UtSfxStatus UtSfx_check(const uint8_t* data, size_t size, const char* digest, uint32_t soundCount, uint32_t roomCount) {
    UtSfxHeader h;
    if (sizeof(h) > size) return UTSFX_BAD_FILE;
    memcpy(&h, data, sizeof(h));
    if (h.magic != UTSFX_MAGIC) return UTSFX_BAD_FILE;
    if (h.version != UTSFX_VERSION) return UTSFX_OTHER_VERSION;
    if (digest == NULL || strlen(digest) != 64) return UTSFX_NO_DIGEST;
    for (int i = 0; 32 > i; i++) {
        int hi = utsfxNibble(digest[2 * i]), lo = utsfxNibble(digest[2 * i + 1]);
        if (0 > hi || 0 > lo || h.sha256[i] != (uint8_t) (hi << 4 | lo)) return UTSFX_OTHER_DATA;
    }
    if (h.soundCount != soundCount || h.roomCount != roomCount) return UTSFX_OTHER_DATA;
    if (h.bodySize != size - sizeof(h) || h.checksum != utsfxFnv1a(data + sizeof(h), h.bodySize)) return UTSFX_BAD_FILE;
    size_t at = sizeof(h);
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        UtSfxScene scene;
        if (sizeof(scene) > size - at) return UTSFX_BAD_FILE;
        memcpy(&scene, data + at, sizeof(scene));
        size_t need = sizeof(scene) + (size_t) scene.count * 4;
        if (scene.room >= roomCount || scene.first > scene.count || need > size - at) return UTSFX_BAD_FILE;
        for (uint32_t i = 0; scene.count > i; i++) {
            uint16_t sound;
            memcpy(&sound, data + at + sizeof(scene) + (size_t) i * 4, 2);
            if (sound >= soundCount) return UTSFX_BAD_FILE;
        }
        at += need;
    }
    return at == size ? UTSFX_OK : UTSFX_BAD_FILE;
}

// The entries (u16 sound, u16 KiB) of a checked plan's scene for room and battle group (-1: none), or NULL: the
// group's own scene if planned, else the room's. *first: how many lead the scene's first frames.
UTSFX_TEXT const uint8_t* UtSfx_scene(const uint8_t* data, uint32_t room, int32_t group, uint32_t* count, int32_t* sub,
                                      uint32_t* first) {
    UtSfxHeader h;
    memcpy(&h, data, sizeof(h));
    size_t at = sizeof(h);
    const uint8_t* whole = NULL;
    uint32_t wholeCount = 0, wholeFirst = 0;
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        UtSfxScene scene;
        memcpy(&scene, data + at, sizeof(scene));
        if (scene.room == room) {
            if (scene.sub == UTSFX_NO_SUB) {
                whole = data + at + sizeof(scene);
                wholeCount = scene.count;
                wholeFirst = scene.first;
            } else if (0 <= group && scene.sub == (uint32_t) group) {
                *count = scene.count;
                *first = scene.first;
                *sub = group;
                return data + at + sizeof(scene);
            }
        }
        at += sizeof(scene) + (size_t) scene.count * 4;
    }
    *count = wholeCount;
    *first = wholeFirst;
    *sub = -1;
    return whole;
}

#ifndef UTSFX_HOST_TEST

// ===[ The runtime ]===

// The first frames' copies per room change at most: the transition's frame isn't shown, and the room load after it
// has its own budget. Whatever is left goes to the worker.
#define UTSFX_MS 120u
// Linear memory left free after a copy in the room change's frame, before the room's texture prefetch: the texture
// cache's floor (ctr_textures.c, LINEAR_FLOOR_BYTES 3 MB).
#define UTSFX_FLOOR_BYTES (3u * 1024u * 1024u)
// The worker's floor: the same 3 MB, so linear memory stays about 3 MB free at peak. It starts
// the frame after the room change, once the room's textures are prefetched; what doesn't fit stays a first play.
#define UTSFX_WORK_FLOOR_BYTES (3u * 1024u * 1024u)

int CtrAudioSystem_preloadSfx(int32_t soundIndex, uint32_t bytes, uint32_t floorBytes);
int CtrAudioSystem_queueSfx(int32_t soundIndex, uint32_t kib, uint32_t floorBytes); int CtrAudioSystem_queuePlanned(int32_t soundIndex, uint32_t kib, uint32_t floorBytes);
void CtrAudioSystem_beginSfxPlan(void);
void CtrAudioSystem_sfxPlanStats(uint32_t out[4], double* ms);

static const char usPath[] UTSFX_CONST = "romfs:/roomplan/undertale-sfx.dtp";
static const char usRomfs[] UTSFX_CONST = "romfs";
// z_roomplan.c's copies of the same words. The reasons stay here: as extern addresses they
// grew usReason by 8 B and re-phased the sound plan's code after it.
#define usRead RoomPlan_strRead
#define usBattleVar RoomPlan_strBattleVar
extern const char usRead[], usBattleVar[];
static const char usLoaded[] UTSFX_CONST = "Sound plan: %u scenes (%u bytes)\n";
static const char usIgnored[] UTSFX_CONST = "Sound plan: %s not used: %s\n";
static const char usReason0[] UTSFX_CONST = "no file";
static const char usReason1[] UTSFX_CONST = "damaged or not a sound plan";
static const char usReason2[] UTSFX_CONST = "made for another data.win";
static const char usReason3[] UTSFX_CONST = "made for another plan format";
static const char usReason4[] UTSFX_CONST = "the data.win check gave no digest";
static const char usDone[] UTSFX_CONST =
    "Sound plan: room %ld scene %ld: %u copied (%u KB), %u to the worker, %u cached, %u not now, of %u, in %.1f ms\n";
static const char usWork[] UTSFX_CONST = "Sound plan: worker since the last room change: %u copied (%u KB), %u dropped, %u failed, %.1f ms\n";

UTSFX_BSS static struct {
    char digest[65];
    bool tried;         // the plan was looked for
    uint8_t* plan;      // the checked plan, or NULL
    VMContext* battleFor;
    int32_t battleVar;  // varNameMap id of battlegroup, -1 none
} us;

// A link of CtrDataVersion_check's wrap chain (its order: ctr_wrap_chain.h).
#include "ctr_wrap_chain.h"

UTSFX_TEXT CtrDataVersionResult CTR_DATAVERSION_UTSFX(const char* path, const char* game, const char* part, const char* cachePath,
                                                      void (*progress)(void), bool* cached, char digest[65]) {
    CtrDataVersionResult result = CTR_DATAVERSION_AFTER_UTSFX(path, game, part, cachePath, progress, cached, digest);
    memcpy(us.digest, digest, sizeof(us.digest));
    us.digest[64] = '\0';
    return result;
}

UTSFX_TEXT static const char* usReason(UtSfxStatus status) {
    if (status == UTSFX_BAD_FILE) return usReason1;
    if (status == UTSFX_OTHER_DATA) return usReason2;
    if (status == UTSFX_OTHER_VERSION) return usReason3;
    if (status == UTSFX_NO_DIGEST) return usReason4;
    return usReason0;
}

UTSFX_TEXT static void usSongPlanLog(const uint8_t* data);
UTSFX_TEXT static void usLoad(DataWin* dw) {
    us.tried = true;
    CtrRomfs_init(usRomfs);
    FILE* f = fopen(usPath, usRead);
    UtSfxStatus status = UTSFX_NO_FILE;
    uint8_t* data = NULL;
    long size = 0;
    if (f != NULL) {
        status = UTSFX_BAD_FILE;
        if (fseek(f, 0, SEEK_END) == 0) size = ftell(f);
        if (size > 0 && UTSFX_MAX_SIZE >= (unsigned long) size && fseek(f, 0, SEEK_SET) == 0) {
            data = malloc((size_t) size);
            if (data != NULL && fread(data, 1, (size_t) size, f) != (size_t) size) {
                free(data);
                data = NULL;
            }
        }
        fclose(f);
    }
    if (data != NULL) status = UtSfx_check(data, (size_t) size, us.digest, dw->sond.count, dw->room.count);
    if (status != UTSFX_OK) {
        free(data);
        logInfo(usIgnored, usPath, usReason(status));
        return;
    }
    us.plan = data;
    UtSfxHeader h;
    memcpy(&h, data, sizeof(h));
    logInfo(usLoaded, (unsigned) h.sceneCount, (unsigned) size);
    usSongPlanLog(data);
}

// global.battlegroup, or -1 (as z_roomplan.c's battleGroup).
UTSFX_TEXT static int32_t usBattleGroup(Runner* runner) {
    VMContext* ctx = runner->vmContext;
    if (ctx == NULL || ctx->globalScopeInstance == NULL) return -1;
    if (us.battleFor != ctx) {
        ptrdiff_t slot = shgeti(ctx->varNameMap, (char*) usBattleVar);
        us.battleVar = 0 > slot ? -1 : (int32_t) ctx->varNameMap[slot].value;
        us.battleFor = ctx;
    }
    if (0 > us.battleVar) return -1;
    RValue* value = IntRValueHashMap_findSlot(&ctx->globalScopeInstance->selfVars, us.battleVar);
    if (value == NULL) return -1;
    if (value->type == RVALUE_REAL) return (int32_t) value->real;
    if (value->type == RVALUE_INT32) return value->int32;
    return -1;
}

UTSFX_TEXT static void usPreload(Runner* runner) {
    DataWin* dw = runner->dataWin;
    int32_t room = runner->pendingRoom;
    if (dw == NULL || 0 > room || (uint32_t) room >= dw->room.count) return;
    if (!us.tried) usLoad(dw);
    if (us.plan == NULL) return;
    uint32_t count = 0, first = 0;
    int32_t sub = -1;
    const uint8_t* entries = UtSfx_scene(us.plan, (uint32_t) room, usBattleGroup(runner), &count, &sub, &first);
    // The worker's results so far go in first, and what it hadn't started for the last room is dropped.
    CtrAudioSystem_beginSfxPlan();
    uint32_t work[4];
    double workMs = 0.0;
    CtrAudioSystem_sfxPlanStats(work, &workMs);
    if (work[0] > 0 || work[2] > 0 || work[3] > 0) {
        logInfo(usWork, (unsigned) work[0], (unsigned) work[1], (unsigned) work[2], (unsigned) work[3], workMs);
    }
#ifdef CTRPORT_FIGHTLOAD
    CtrFightload_sfxScene(runner, room, sub, entries, count); // fightload (d): room in the cache for a fight's sounds, kept
#endif
    if (entries == NULL || count == 0) return;
    // The sounds of the scene's first frames here, the rest by the worker while the room loads and starts.
    uint64_t start = svcGetSystemTick();
    uint64_t limit = (uint64_t) UTSFX_MS * (uint64_t) CPU_TICKS_PER_MSEC;
    uint32_t copied = 0, queued = 0, cached = 0, notNow = 0, kb = 0;
    for (uint32_t i = 0; count > i; i++) {
        uint16_t sound, size;
        memcpy(&sound, entries + (size_t) i * 4, 2);
        memcpy(&size, entries + (size_t) i * 4 + 2, 2);
        int got = i >= first || svcGetSystemTick() - start >= limit ? -2 : SA_PICK(Sa_preloadSound, CtrAudioSystem_preloadSfx)(sound, (uint32_t) size * 1024u, UTSFX_FLOOR_BYTES);
        if (got == -2) {
            got = CtrAudioSystem_queuePlanned(sound, size, UTSFX_WORK_FLOOR_BYTES);
            if (got > 0) {
                queued++;
                continue;
            }
        }
        if (got > 0) {
            copied++;
            kb += size;
        } else if (got == 0) {
            cached++;
        } else {
            notNow++;
        }
    }
    if (copied > 0 || queued > 0 || notNow > 0) {
        logInfo(usDone, (long) room, (long) sub, (unsigned) copied, (unsigned) kb, (unsigned) queued, (unsigned) cached, (unsigned) notNow,
                (unsigned) count, (double) (svcGetSystemTick() - start) / CPU_TICKS_PER_MSEC);
    }
}

#ifdef CTRPORT_FIGHTLOAD
// fightload's encounter start (z_fightload.c): the plan's scene of the battle group, only when the plan has one.
const uint8_t* UtSfx_groupScene(uint32_t room, int32_t group, uint32_t* count) {
    if (us.plan == NULL || 0 > group) return NULL;
    uint32_t first = 0;
    int32_t sub = -1;
    const uint8_t* entries = UtSfx_scene(us.plan, room, group, count, &sub, &first);
    return sub == group ? entries : NULL;
}
#endif

#if defined(CTRPORT_TARGET_O3DS)
// omegaflowey L2 (UNDERTALE Old): the plan's stream scene for the room (sub UTSFX_STREAM_SUB, build_sfxplan.py's
// --streams, from the sound record's "streams": our logs' big compressed sounds that the room decoded into the sound
// cache) has those sounds stream for the room from its change on (CtrAudioSystem_streamPlan, flowhitch's marks), so
// they take no linear cache copy and no background decode, and keepLinearFloor need not shed the room's other sounds
// for them. Older runtimes and UNDERTALE New never ask for that sub, so the scene changes nothing there. Last in late
// text (.text.omegaflowey_late), so no earlier late function moves.
#define UTSFX_STREAM_SUB 0xFFFEu
uint32_t CtrAudioSystem_streamPlan(const uint8_t* entries, uint32_t count);
static const char usStreams[] __attribute__((aligned(4), section(".rodata.omegaflowey_in_text"))) =
    "Sound plan: %u of %u stream\n";
__attribute__((noinline, optimize("Os"), section(".text.omegaflowey_late"))) static void usPreloadOld(Runner* runner) {
    usPreload(runner);
    uint32_t count, first; // UtSfx_scene sets both, and sub, on every path
    int32_t sub;
    if (us.plan == NULL) return;
    const uint8_t* entries = UtSfx_scene(us.plan, (uint32_t) runner->pendingRoom, (int32_t) UTSFX_STREAM_SUB, &count, &sub, &first);
    if (sub == (int32_t) UTSFX_STREAM_SUB) logInfo(usStreams, (unsigned) CtrAudioSystem_streamPlan(entries, count), (unsigned) count);
}
// sfxshed (z_utstall.c's utshedFinish): the plan usPreload just asked for, noted whole. The chain's keep list holds 8 of it.
static struct {
    const uint8_t* entries;
    uint32_t count;
} usNow __attribute__((section(".bss.sfxshed_late")));
__attribute__((noinline, noipa, section(".text_sfxshed"))) static void usPreloadShed(Runner* runner) {
    usPreloadOld(runner);
    DataWin* dw = runner->dataWin;
    int32_t room = runner->pendingRoom;
    if (dw == NULL || 0 > room || (uint32_t) room >= dw->room.count || us.plan == NULL) return; // as usPreload: no new plan
    uint32_t count = 0, first = 0;
    int32_t sub = -1;
    const uint8_t* entries = UtSfx_scene(us.plan, (uint32_t) room, usBattleGroup(runner), &count, &sub, &first);
    usNow.entries = entries;
    usNow.count = entries != NULL ? count : 0;
}
const uint8_t* UtSfx_planNow(uint32_t* count) __attribute__((noinline, noipa, section(".text_sfxshed")));
const uint8_t* UtSfx_planNow(uint32_t* count) {
    *count = usNow.count;
    return usNow.entries;
}
#define UTSFX_PRELOAD usPreloadShed
#else
#define UTSFX_PRELOAD usPreload
#endif
// musintro: Omega Flowey's first song opens while its room loads. His room's load frame takes
// about 4.5 s on the Old models (its whole tile set); its first song is asked for in the room's first frame after that,
// and its open then took 195 ms (median; p90 279 ms), 1249 ms in one case,
// the song starting that late against the PC game's. Only the transition from the introduction's room names the
// song to flowend's first spare; a restart or a re-entry from elsewhere might play a different song. The opener
// opens it during the load and the actual play takes it. The hint expires on leaving or reloading the room (every room
// change ends the last room's songs, usSongAhead).
bool CtrAudioSystem_aheadRoomHint(const char* path);
void CtrAudioSystem_aheadRoomEnd(void);
bool CtrAudioSystem_aheadRoomSongs(uint32_t room, const char* list, size_t bytes, bool now);
static const char usIntroRoom[] = "room_floweyx";
static const char usIntroFrom[] = "room_f_room";
static const char usIntroSong[] = "mus_f_intro.ogg";
static const char usIntroLog[] = "Song ahead: %s for %s asked for: %d\n";
__attribute__((noinline)) static void usIntroAhead(Runner* runner) {
    DataWin* dw = runner->dataWin;
    int32_t room = runner->pendingRoom;
    if (room == -1 || runner->currentRoom == NULL || runner->currentRoom->name == NULL) return;
    const char* from = runner->currentRoom->name;
    if (strcmp(from, usIntroFrom) != 0 || dw == NULL || 0 > room || (uint32_t) room >= dw->room.count ||
        dw->room.rooms[room].name == NULL || strcmp(dw->room.rooms[room].name, usIntroRoom) != 0 ||
        runner->fileSystem == NULL)
        return;
    char* path = runner->fileSystem->vtable->resolvePath(runner->fileSystem, usIntroSong);
    if (path == NULL) return;
    logInfo(usIntroLog, path, usIntroRoom, (int) CtrAudioSystem_aheadRoomHint(path));
    free(path);
}

// songahead: the songs a room first plays well after its load, opened ahead of their plays.
// Asriel's goodbye room plays its music box 13.8 s after its load and its last song 70 s later, each opened at its
// play: 250 and 300-340 ms after the play on the Old 2DS (130-177 ms on the New models), the PC game's starting
// within the frame. The plan's song scene for the room (sub UTSFX_SONG_SUB, build_sfxplan.py's SONG_SUB, from the
// sound record's "songs" list) names them in first-play order. At each room change this sends
// the opener the new room's list (ctr_bootahead.inc), leaving out a song still playing; the opener opens each into
// flowend's spare at a quiet second and the play takes it. A room without a list sends an empty one, so the opener
// logs a song that opens late there. The game's play calls are untouched: Original plays each song on PC's frame.
// --ini songahead=0 (launch only, z_benchfid_window.c: for an A/B within one package) sends no lists.
#define UTSFX_SONG_SUB 0xFFFCu
#define UTSFX_SONG_BYTES 768u
static const char usSongsLog[] UTSFX_CONST = "Song ahead: room %ld: %u of %u songs listed to open ahead\n";
static const char usSongPlan[] UTSFX_CONST = "Song plan: %u rooms list %u songs to open ahead\n";
static const char usSongNone[] UTSFX_CONST = "Song plan: UNEXPECTED no songs to open ahead\n";
static const char usSongSkipped[] UTSFX_CONST = "Song ahead: UNEXPECTED room %ld: cannot list sound %u (missing file name or path too long)\n";
static const char usSongRefused[] UTSFX_CONST = "Song ahead: UNEXPECTED room %ld: request not queued (no opener or allocation failed)\n";

// Session storage lives until the next load. Joining here avoids the overlay resolver's fatal allocations for
// speculative work. The plan names the game's own relative files; normalize separators as the overlay does.
static const char* usSongFolder;
void UtSfx_setSongFolder(const char* folder);
void UtSfx_setSongFolder(const char* folder) {
    usSongFolder = folder;
}

static bool usSongAppend(char* list, size_t capacity, size_t* bytes, const char* folder, const char* file) {
    if (file == NULL || *file == '\0') return false;
    size_t len = strlen(folder);
    const char* slash = len != 0 && folder[len - 1] == '/' ? "" : "/";
    char* next = list + *bytes;
    size_t left = capacity - *bytes;
    int n = snprintf(next, left, "%s%s%s%s", folder, slash, file, strchr(file, '.') == NULL ? ".ogg" : "");
    if (n < 0 || (size_t) n >= left) return false;
    for (char* p = next; *p; p++) if (*p == '\\') *p = '/';
    *bytes += (size_t) n + 1;
    return true;
}

#ifdef CTRPORT_SONGAHEAD_LAB
UTSFX_BSS static bool usSongOff;

// z_benchfid_window.c's launch setting songahead (1, the default, on).
UTSFX_TEXT void UtSfx_setSongahead(bool on) {
    usSongOff = !on;
}
#endif

// At the plan's load: how many rooms list songs (none is a build without the record's list: logged as unexpected).
UTSFX_TEXT static void usSongPlanLog(const uint8_t* data) {
    UtSfxHeader h;
    memcpy(&h, data, sizeof(h));
    size_t at = sizeof(h);
    unsigned rooms = 0, songs = 0;
    for (uint32_t s = 0; h.sceneCount > s; s++) {
        UtSfxScene scene;
        memcpy(&scene, data + at, sizeof(scene));
        if (scene.sub == UTSFX_SONG_SUB) rooms++, songs += scene.count;
        at += sizeof(scene) + (size_t) scene.count * 4;
    }
    if (songs > 0) logInfo(usSongPlan, rooms, songs);
    else logInfo(usSongNone);
}

UTSFX_TEXT static void usSongAhead(Runner* runner) {
    DataWin* dw = runner->dataWin;
    int32_t room = runner->pendingRoom;
    if (room == -1) return;
    CtrAudioSystem_aheadRoomEnd(); // the last room's songs
#ifdef CTRPORT_SONGAHEAD_LAB
    if (usSongOff) return;
#endif
    if (us.plan == NULL || dw == NULL || 0 > room || (uint32_t) room >= dw->room.count) return;
    uint32_t count = 0, first = 0;
    int32_t sub = -1;
    const uint8_t* entries = UtSfx_scene(us.plan, (uint32_t) room, (int32_t) UTSFX_SONG_SUB, &count, &sub, &first);
    bool planned = sub == (int32_t) UTSFX_SONG_SUB;
    if (planned && count == 0) return; // deliberately silent: the previous room's request is already cancelled
    if (!planned) count = 0;
    char list[UTSFX_SONG_BYTES];
    size_t bytes = 0;
    unsigned listed = 0;
    AudioSystem* audio = runner->audioSystem;
    for (uint32_t i = 0; count > i; i++) {
        uint16_t sound;
        memcpy(&sound, entries + (size_t) i * 4, 2);
        if (audio != NULL && audio->vtable->isPlaying(audio, sound)) continue;
        if (usSongAppend(list, sizeof(list), &bytes, usSongFolder, dw->sond.sounds[sound].file)) listed++;
        else logInfo(usSongSkipped, (long) room, (unsigned) sound);
    }
    if (!CtrAudioSystem_aheadRoomSongs((uint32_t) room, list, bytes, false)) logInfo(usSongRefused, (long) room);
    else if (count > 0) logInfo(usSongsLog, (long) room, listed, (unsigned) count);
}
void CtrGameover_markSkippedRoom(Renderer* renderer);
void __wrap_CtrRenderer_skipPresent(Renderer* renderer);

// main.c calls it in the frame that changes rooms, after the audio update and before the room change runs the new
// room's events (CtrBench_handleRoomChange).
UTSFX_TEXT void __wrap_CtrRenderer_skipPresent(Renderer* renderer) {
    CtrGameover_markSkippedRoom(renderer);
    if (renderer->runner != NULL) {
        UTSFX_PRELOAD(renderer->runner);
        usSongAhead(renderer->runner);
        usIntroAhead(renderer->runner);
    }
}

// papvoice (UNDERTALE): the dialogue writer stops and plays its voice at every letter, so a voice still on its way from
// the audio loader lost its line's first blips (each letter's stop dropped the waiting voice: Papyrus's "HUMAN." in
// the fog room). The plan's voice scene (room 0, sub UTSFX_VOICE_SUB: build_sfxplan.py's VOICE_SUB, which no scene
// lookup asks for, so older runtimes never see it) lists the text voices whose WAV is 32 KB at most. At every room
// change, before flowhitch's link (ctr_wrap_chain.h), they are marked to be read on this thread at their play
// (CtrAudioSystem_voiceDirect), as the original game reads every sound, so a line's first letter starts its voice.
// The census put each room's own voices in its scene for the worker; this covers a voice it missed or that the
// worker hadn't copied yet. Named outside .text.late.* so no catch-all takes it; appended, so no earlier code moves.
#define UTSFX_VOICE_SUB 0xFFFDu
void CtrAudioSystem_voiceDirect(const uint8_t* entries, uint32_t count);
__attribute__((noinline, optimize("Os"), section(".text_papvoice"))) void UtSfx_chainPlanVoices(void) {
    if (us.plan != NULL) {
        uint32_t count, first; // UtSfx_scene sets both, and sub, on every path
        int32_t sub;
        const uint8_t* entries = UtSfx_scene(us.plan, 0, (int32_t) UTSFX_VOICE_SUB, &count, &sub, &first);
        if (sub == (int32_t) UTSFX_VOICE_SUB) CtrAudioSystem_voiceDirect(entries, count);
    }
    CtrAudioSystem_chainPlanFlowhitch();
}

#endif // UTSFX_HOST_TEST

#endif // ENABLE_WAD16 || UTSFX_HOST_TEST
