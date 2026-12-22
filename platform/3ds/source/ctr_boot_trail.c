// The boot trail (ctr_boot_trail.h). Lab mode starts it first thing (main.c), marks each step of the start up to the
// main loop, and ctr_lab.c adds how the run ended when it leaves. A line is
// "<ms since open> <step>". The last line says where a run that never came up stopped, even when nothing else was
// written: every mark is its own open, write (flushed) and close, straight to the FS service, so it is on the card
// as soon as the mark returns, whatever happens to the process afterwards.
#include "ctr_boot_trail.h"

#include <3ds.h>
#include <string.h>

#include "ctr_lab_proto.h"

#define TRAIL_LINE_MAX 112

static char trailPath[LAB_PATH_MAX];     // "/3ds/undertale-3ds/labboot.txt"
static char trailPrevPath[LAB_PATH_MAX]; // "<that>.prev"
static volatile bool opened;
static u64 openedAt;
static volatile u32 offset;
static const char* volatile lastStep = "not started";
#ifdef CTRPORT_BOOTFAST
#include "ctr_startup_clock.h"
#include "log.h"
static Handle trailFile; // bootfast: kept open from CtrBootTrail_open
// bootfast: this run's start on the app clock, to its log at the start's normal hand-off (the file's end says how).
typedef struct {
    const char* step;
    u64 atUs; // app clock (ctr_startup_clock.h) when the mark began
} TrailMarkTimer;
static void trailOpening(void);
static void trailOpened(void);
static void trailMarked(TrailMarkTimer* timer);
#endif

static u64 ticksToMs(u64 ticks) {
    return ticks / CPU_TICKS_PER_MSEC;
}

// Makes each folder on the way to the file ("/3ds", "/3ds/the port", ...); the ones already there just fail.
static void makeFolders(FS_Archive sdmc) {
    char folder[LAB_PATH_MAX];
    size_t length = strlen(trailPath);
    for (size_t i = 1; length > i; i++) {
        if (trailPath[i] != '/') continue;
        memcpy(folder, trailPath, i);
        folder[i] = '\0';
        FSUSER_CreateDirectory(sdmc, fsMakePath(PATH_ASCII, folder), 0);
    }
}

void CtrBootTrail_open(const char* path) {
    if (opened || path == NULL) return;
#ifdef CTRPORT_BOOTFAST
    trailOpening();
#endif
    if (strncmp(path, "sdmc:", 5) == 0) path += 5;
    trailPath[0] = trailPrevPath[0] = '\0';
    LabProto_append(trailPath, sizeof(trailPath), path);
    LabProto_append(trailPrevPath, sizeof(trailPrevPath), path);
    LabProto_append(trailPrevPath, sizeof(trailPrevPath), ".prev");
    FS_Archive sdmc;
    if (R_SUCCEEDED(FSUSER_OpenArchive(&sdmc, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, "")))) {
        makeFolders(sdmc);
        FSUSER_DeleteFile(sdmc, fsMakePath(PATH_ASCII, trailPrevPath));
        FSUSER_RenameFile(sdmc, fsMakePath(PATH_ASCII, trailPath), sdmc, fsMakePath(PATH_ASCII, trailPrevPath));
        FSUSER_CloseArchive(sdmc);
    }
    // Empty, in case the old one couldn't be moved.
    Handle file = 0;
    if (R_SUCCEEDED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, trailPath),
                                            FS_OPEN_WRITE | FS_OPEN_CREATE, 0))) {
        FSFILE_SetSize(file, 0);
#ifdef CTRPORT_BOOTFAST
        // bootfast (lab spike): the file stays open and marks write without a flush, so a mark costs one write instead
        // of an open, a flushed write and a close. The FS service holds what was written; a crash closes the handle.
        trailFile = file;
#else
        FSFILE_Close(file);
#endif
    }
    openedAt = svcGetSystemTick();
    offset = 0;
    opened = true;
#ifdef CTRPORT_BOOTFAST
    trailOpened();
#endif
}

void CtrBootTrail_mark(const char* step) {
    if (step == NULL) return;
    lastStep = step;
    if (!opened) return;
#ifdef CTRPORT_BOOTFAST
    // Every way out of the mark (kept handle, reopened file, failed open) ends its timer, after the write.
    TrailMarkTimer timer __attribute__((cleanup(trailMarked))) = { step, CtrStartup_elapsedUs() };
#endif
    // "<ms> <step>\n", without stdio.
    char line[TRAIL_LINE_MAX];
    char digits[12];
    int count = 0;
    u64 ms = ticksToMs(svcGetSystemTick() - openedAt);
    do {
        digits[count++] = (char) ('0' + ms % 10);
        ms /= 10;
    } while (ms > 0 && (int) sizeof(digits) > count);
    u32 used = 0;
    while (count > 0) line[used++] = digits[--count];
    line[used++] = ' ';
    for (const char* c = step; *c != '\0' && TRAIL_LINE_MAX - 1 > used; c++) line[used++] = *c;
    line[used++] = '\n';
    // Each line gets its own place in the file, whichever thread marks.
    u32 at = __atomic_fetch_add(&offset, used, __ATOMIC_ACQ_REL);
#ifdef CTRPORT_BOOTFAST
    if (trailFile != 0) {
        u32 kept = 0;
        FSFILE_Write(trailFile, &kept, at, line, used, 0);
        return;
    }
#endif
    Handle file = 0;
    if (R_FAILED(FSUSER_OpenFileDirectly(&file, ARCHIVE_SDMC, fsMakePath(PATH_EMPTY, ""), fsMakePath(PATH_ASCII, trailPath),
                                         FS_OPEN_WRITE | FS_OPEN_CREATE, 0))) {
        return;
    }
    u32 written = 0;
    FSFILE_Write(file, &written, at, line, used, FS_WRITE_FLUSH);
    FSFILE_Close(file);
}

const char* CtrBootTrail_last(void) {
    return lastStep;
}

#ifdef CTRPORT_BOOTFAST
// ===[ bootfast: this run's start on the app clock, to its own log ]===
//
// Lab build word "bootfast" only (CTRPORT_BOOTFAST, UNDERTALE, never a release): every other build compiles none of
// this. The trail's file and its rotation are as without it. Without it, nothing told the PC how long each step before
// the log took: the trail stays on the card, and its "ms since open" starts after its own open.
// The thread that opened the trail (main.c's start) keeps each step it marks: a copy of its label, the app clock
// (ms since __libctru_init: the log's "[app +...]" stamps and its "Startup clock" line) when the mark began, and the
// mark's own cost (its write). At the start's normal hand-off, main.c's "CtrWatchdog_start (log linked)" mark
// (CtrLog_startLink came up, so the log reaches the PC), they go to this run's log once, one line each, with the
// trail's open (its rename and create); then nothing more is kept. Any other mark, a crash's or a leave's included,
// only adds a step, and no report is made without that mark. The "(no log link)" mark ends the start too, with no
// report: that start sends the PC no log.
// A step's own time runs from the end of its mark to the next step's mark. No extra card work: nothing is read,
// written, waited on or allocated.
#define TRAIL_STEPS 16
#define TRAIL_LABEL_MAX 48
#define TRAIL_WATCHDOG "CtrWatchdog_start (" // main.c's mark that ends the start, linked or not
#define TRAIL_HANDOFF TRAIL_WATCHDOG "log linked)" // the one after a linked CtrLog_startLink

static const void* trailBootTls; // the thread that opened the trail; the only one that reads or writes trailBoot
static struct {
    u64 openUs, openedUs; // app clock: CtrBootTrail_open's start and end
    u32 count, dropped;   // steps kept, and steps past TRAIL_STEPS
    bool ended;           // the start ended (its watchdog mark); nothing more is kept
    char label[TRAIL_STEPS][TRAIL_LABEL_MAX];
    u64 atUs[TRAIL_STEPS], markUs[TRAIL_STEPS];
} trailBoot;

static double trailMs(u64 us) {
    return (double) us / 1000.0;
}

// CtrBootTrail_open's start and end, on the thread that opens it (before other threads can mark).
static void trailOpening(void) {
    __atomic_store_n(&trailBootTls, getThreadLocalStorage(), __ATOMIC_RELAXED);
    trailBoot.openUs = CtrStartup_elapsedUs();
}

static void trailOpened(void) {
    trailBoot.openedUs = CtrStartup_elapsedUs();
}

static void trailReport(void) {
    logInfo("Boot trail: this run's labboot.txt opened from app +%.3f to +%.3f ms (%.3f ms)\n",
            trailMs(trailBoot.openUs), trailMs(trailBoot.openedUs), trailMs(trailBoot.openedUs - trailBoot.openUs));
    for (u32 i = 0; trailBoot.count > i; i++) {
        if (trailBoot.count > i + 1) {
            u64 until = trailBoot.atUs[i + 1], from = trailBoot.atUs[i] + trailBoot.markUs[i];
            logInfo("Boot trail: app +%.3f ms %s: %.3f ms to the next step (its mark %.3f ms)\n",
                    trailMs(trailBoot.atUs[i]), trailBoot.label[i], trailMs(until > from ? until - from : 0),
                    trailMs(trailBoot.markUs[i]));
        } else {
            logInfo("Boot trail: app +%.3f ms %s: %s (its mark %.3f ms)\n", trailMs(trailBoot.atUs[i]),
                    trailBoot.label[i], trailBoot.dropped > 0 ? "the last step kept" : "the hand-off",
                    trailMs(trailBoot.markUs[i]));
        }
    }
    if (trailBoot.dropped > 0)
        logInfo("Boot trail: %lu steps not kept (room for %d)\n", (unsigned long) trailBoot.dropped, TRAIL_STEPS);
}

// Each mark's end (its cleanup), on any thread. Other threads leave before touching trailBoot.
static void trailMarked(TrailMarkTimer* timer) {
    if (getThreadLocalStorage() != __atomic_load_n(&trailBootTls, __ATOMIC_RELAXED) || trailBoot.ended) return;
    u64 doneUs = CtrStartup_elapsedUs();
    if (TRAIL_STEPS > trailBoot.count) {
        u32 i = trailBoot.count++;
        u32 n = 0;
        for (; timer->step[n] != '\0' && TRAIL_LABEL_MAX - 1 > n; n++) trailBoot.label[i][n] = timer->step[n];
        trailBoot.label[i][n] = '\0';
        trailBoot.atUs[i] = timer->atUs;
        trailBoot.markUs[i] = doneUs - timer->atUs;
    } else {
        trailBoot.dropped++;
    }
    if (strncmp(timer->step, TRAIL_WATCHDOG, sizeof(TRAIL_WATCHDOG) - 1) != 0) return;
    trailBoot.ended = true;
    if (strcmp(timer->step, TRAIL_HANDOFF) == 0) trailReport();
}
#endif
