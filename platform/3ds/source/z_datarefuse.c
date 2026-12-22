// datarefuse: the builder takes only an unmodified Steam or GOG data.win, so that no broken or unofficial game file
// gets into a build, while a player who puts a custom data.win on the card is not stopped
// from trying it. The builder's check is
// tools/aot/data_versions.py --build-input. On the console, UNDERTALE warns about any other data.win and continues
// once the player presses A; only a data.win that can't be read stops.
//
// main.c's checkDataVersion logs the SHA-256 check and, when the file isn't known or couldn't be read, posts its one
// setup notice. For UNDERTALE, CMakeLists.txt points that one call here instead (CtrNotice_report=CtrDataRefuse_report
// on main.c only: main.c's code changes only its branch target). The tables accept only the build's own input
// (DATA_VERSION_SIZE, ctr_data_version.h). The notice dispatcher recognizes the other Windows storefront's digest
// and stops before the game can consume store-specific RomFS tables.
//
// Unknown file: the log gets an "UNSUPPORTED data.win sha256=..." line, and every crash and hang report starts with the
// same line: crash.txt (a fatal or out-of-memory stop, and the lab guard's crash, failure and hang report) and each
// report in hang.txt (the writers' file calls come here, below). z_dropnotice.c shows two confirmation pages
// and saves the verified file's consent in the data-version.txt.accepted sidecar. The notice advice below is
// kept for the existing call layout. Unattended lab, bench and shots runs log the warning and continue.
// The session never applies offkill.bin/offdoom.bin (raw build-input object and variable numbers;
// __wrap_OffKill_roomChange below). The other RomFS tables check the file's key, bounds or code before use and fall
// back; Old's dskip key (runner.c) indexes nothing: it only compares an instance's object and depth,
// so it stays on.
//
// Read error ("data.win could not be read"): main.c's error screen (CtrMain_fatalScreen), which argcrash paints with
// its data-file title; the message (unchanged since X), in log.txt and crash.txt, says to copy data.win again.
//
// CtrDataRefuse_report, main.c's call, is the notice dispatcher in z_storepack.c.
#if defined(ENABLE_WAD16) && (defined(__3DS__) || defined(DATAREFUSE_HOST_TEST))
#include <stdio.h>
#include <string.h>

#ifdef __3DS__
#include <3ds.h>
#else
#include "datarefuse_host_fs.h" // tools/analysis/test_datarefuse.py's stand-ins for the FS calls
#endif
#include "ctr_notice.h"
#include "log.h"

void CtrMain_fatalScreen(const char* fmt, ...) __attribute__((noreturn));

#define DATAREFUSE_CONST __attribute__((section(".rodata.datarefuse_late")))
#define DATAREFUSE_WARN_CONST __attribute__((section(".rodata.datarefuse_warn")))
#define DATAREFUSE_CODE __attribute__((noinline, section(".text_datarefuse_warn")))
#define DATAREFUSE_BSS __attribute__((section(".bss.datarefuse_late")))
static const char datarefuseUnreadable[110] DATAREFUSE_CONST =
    "%.8s could not be read.\nCopy data.win to the SD card again.\n%s\n";
// The setup notice's advice (3DS-only text; at most 191 characters and 38 a line, the bottom screen's console).
static const char datarefuseAdvice[140] DATAREFUSE_WARN_CONST =
    "This data.win is not a supported\n"
    "version. The game may crash or glitch.\n"
    "Use the game files from Steam or GOG.";
static const char datarefuseMarkFormat[] DATAREFUSE_WARN_CONST =
    "UNSUPPORTED data.win sha256=%.64s: not the file this build was made from\n";
static const char datarefuseLine[] DATAREFUSE_WARN_CONST = "%s";

// The line above with the file's SHA-256, for crash and hang reports; empty while the file is known. Set once (main.c
// checks data.win once a boot) and published whole: the line from its second byte on is written first, then its first
// byte is stored with release order. Report writers load that byte with acquire order (CtrDataRefuse_reportWrite), so a
// report on another thread sees either no line or all of it, and nothing locks, so a crash can't strand a lock.
static char datarefuseMark[144] DATAREFUSE_BSS;

// main.c's call (through CtrDataRefuse_report's old slot): kind is "Unknown data.win (<SHA-256>)" or
// "data.win was not readable". The fatal format uses its eight-character filename.
void CtrDataRefuse_warn(const char* kind, const char* path, const char* advice);
DATAREFUSE_CODE void CtrDataRefuse_warn(const char* kind, const char* path, const char* advice) {
    (void) advice;
    if (kind[0] == 'd') CtrMain_fatalScreen(datarefuseUnreadable, kind, path);
    if (datarefuseMark[0] == '\0') {
        const char* digest = strchr(kind, '(');
        snprintf(datarefuseMark + 1, sizeof(datarefuseMark) - 1, datarefuseMarkFormat + 1,
                 digest != NULL ? digest + 1 : kind);
        __atomic_store_n(&datarefuseMark[0], datarefuseMarkFormat[0], __ATOMIC_RELEASE);
    }
    logWarn(datarefuseLine, datarefuseMark);
    CtrNotice_report(kind, path, datarefuseAdvice);
}

// Crash and hang reports start with the line. The three report writers' file writes come here
// (CMakeLists.txt points FSFILE_Write here in z_argcrash.c, ctr_lab.c and ctr_watchdog.c; only call targets change):
// z_argcrash.c's writeCrashFile (crash.txt for a fatal or out-of-memory stop) and ctr_lab.c's writeReportFile (crash.txt:
// the guard's crash, failure and hang report) empty the file, then write the report at 0; ctr_watchdog.c's
// appendReportToFile (hang.txt) writes the report at the file's end. Each writes its report in one call, flushed
// (FS_WRITE_FLUSH). So a report's start is a flushed write at 0, or a flushed write at the file's end, and the line goes
// in there first, then the report after it. A write at 0 needs no size check: crash.txt has two writers,
// and when one empties it and the other then writes its own report, the file's end no longer says where the first
// one's report starts. Two reports in crash.txt at once each still start at 0 with the line; whose text follows it is
// left to them. z_argcrash.c's debug screenshots write their header unflushed, and set their full size first, so their
// one flushed write (the last row) isn't at the file's end. Nothing is kept between calls: each write
// asks its own file, so reports written at once on two threads (a fatal stop's crash.txt and the watchdog's hang.txt)
// each get their line. None of the report's buffer is used: a full 8,191 B report keeps every byte, and the summary the
// crash screen is chosen from (__wrap_svcOutputDebugString's) isn't touched. An official file's writes go straight on,
// with no extra file call.
//
// A short line write is finished in further writes (each writes at least a byte, so at most the line's length of
// them); a failed one, or one that writes nothing, cuts the file back to where the line began, and the report goes
// there. That cut's result isn't checked, so the report follows no part of a line only when the cut works; if the card
// keeps failing, the line is best effort, as the report is. Reports are far below 4 GiB, so the line's positions are
// 32-bit.
Result CtrDataRefuse_reportWrite(Handle file, u32* written, u64 offset, const void* buffer, u32 size, u32 flags);
DATAREFUSE_CODE Result CtrDataRefuse_reportWrite(Handle file, u32* written, u64 offset, const void* buffer, u32 size,
                                                 u32 flags) {
    u64 end;
    if (__atomic_load_n(&datarefuseMark[0], __ATOMIC_ACQUIRE) != '\0' && (flags & FS_WRITE_FLUSH) != 0 &&
        (offset == 0 || (R_SUCCEEDED(FSFILE_GetSize(file, &end)) && end == offset))) {
        const char* line = datarefuseMark;
        u32 length = (u32) strlen(line), left = length, at = (u32) offset;
        for (;;) {
            u32 done = 0;
            if (R_FAILED(FSFILE_Write(file, &done, at, line, left, 0)) || done == 0) {
                FSFILE_SetSize(file, offset);
                break;
            }
            if (done >= left) {
                offset += length;
                break;
            }
            line += done;
            left -= done;
            at += done;
        }
    }
    return FSFILE_Write(file, written, offset, buffer, size, flags);
}

// romfs:/offkill.bin and offdoom.bin hold the build input's object and variable numbers, which z_offkill.c reads with
// no check against the data.win on the card: with another file they could destroy
// the wrong instance or index past its object list. A warned session never applies them: Utsw_handleRoomChange's
// call (--wrap=OffKill_roomChange, CMakeLists.txt) does only what that call replaced, CtrBench_handleRoomChange, as
// a build without the files does. The official file takes the real call. The main thread set the line, so a plain
// load. Weak: builds without UTSW_ON have no OffKill_roomChange, and nothing calls this there.
struct Runner;
void CtrBench_handleRoomChange(struct Runner* runner);
void __real_OffKill_roomChange(struct Runner* runner) __attribute__((weak));
void __wrap_OffKill_roomChange(struct Runner* runner);
DATAREFUSE_CODE void __wrap_OffKill_roomChange(struct Runner* runner) {
    if (datarefuseMark[0] != '\0') CtrBench_handleRoomChange(runner);
    else __real_OffKill_roomChange(runner);
}


// After boot preflight the mark is empty only for known data. Unreadable data stopped earlier.
bool CtrDataRefuse_known(void);
#ifdef CTRPORT_HGSKIP
__attribute__((noinline, section(".text_m0b")))
#else
DATAREFUSE_CODE
#endif
bool CtrDataRefuse_known(void) {
    return __atomic_load_n(&datarefuseMark[0], __ATOMIC_ACQUIRE) == '\0';
}

#endif
