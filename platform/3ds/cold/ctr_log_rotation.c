#ifdef ENABLE_WAD16
#include <3ds.h>
#include <stdbool.h>
#include "log.h"

#define ROTATE_CODE __attribute__((section(".text.cold.log_rotation"), optimize("Os")))
#define ROTATE_RO __attribute__((section(".rodata.cold.log_rotation")))

static const char previousLogPath[] ROTATE_RO = CTRPORT_GAME_DIR "/log-prev.txt";
static const char logRotationFailed[] ROTATE_RO = "Boot: log.txt -> log-prev.txt failed (FS 0x%08lx)\n";

void CtrPreviousLog_open(const char* path);
void __real_CtrLog_openFile(const char* path);
bool CtrBenchIo_discardLog(const char* path);
void CtrGamedir_noteLogRotation(const char* path);

ROTATE_CODE void CtrPreviousLog_open(const char* path) {
    const Result fileMissing = (Result)0xC8804478u;
    Result result = 0;
#ifndef CTRPORT_PACER_CSV_DIAG
    if (!CtrBenchIo_discardLog(path))
#endif
    {
        FS_Archive sd;
        result = FSUSER_OpenArchive(&sd, ARCHIVE_SDMC,
                                    fsMakePath(PATH_EMPTY, previousLogPath + sizeof(previousLogPath) - 1));
        if (R_SUCCEEDED(result)) {
            const size_t prefix = sizeof("sdmc:") - 1;
            FS_Path current = fsMakePath(PATH_ASCII, path + prefix);
            FS_Path previous = fsMakePath(PATH_ASCII, previousLogPath + prefix);
            Handle file;
            result = FSUSER_OpenFile(&file, sd, current, FS_OPEN_READ, 0);
            if (result == fileMissing) result = 0;
            else if (R_SUCCEEDED(result)) {
                result = FSFILE_Close(file);
                if (R_SUCCEEDED(result)) {
                    // The SD card requires a vacant destination. Leave the older log alone if log.txt is absent.
                    result = FSUSER_DeleteFile(sd, previous);
                    if (R_SUCCEEDED(result) || result == fileMissing) {
                        result = FSUSER_RenameFile(sd, current, sd, previous);
                        if (R_SUCCEEDED(result)) CtrGamedir_noteLogRotation(previousLogPath);
                    }
                }
            }
            Result close = FSUSER_CloseArchive(sd);
            if (R_SUCCEEDED(result)) result = close;
        }
    }
    __real_CtrLog_openFile(path);
    if (R_FAILED(result)) logWarn(logRotationFailed, (unsigned long)(uint32_t)result);
}
#endif
