// Public UT builds ignore the lab's on-card bench trigger. Explicit --bench stays in main's original argv path.
#include <errno.h>
#include <string.h>
#include <sys/stat.h>

#if defined(ENABLE_WAD16) && defined(CTRPORT_PUBLIC_BENCH_FILE)
static const char benchPath[] __attribute__((section(".rodata.p51_in_text"))) = CTRPORT_GAME_DIR "/benchrun.txt";
int __real_bootHookStat(const char* path, struct stat* st);

__attribute__((noinline, noipa, section(".text_p51")))
int __wrap_bootHookStat(const char* path, struct stat* st) {
    if (strcmp(path, benchPath) == 0) {
        errno = ENOENT;
        return -1;
    }
    return __real_bootHookStat(path, st);
}

// Fallback BENCHFILE_IGNORED (expected in public UNDERTALE builds): a benchrun.txt on the card starts no test here,
// and the log says so, once, as soon as it is open (main starts the watchdog right after opening it; earlier probes,
// such as argcrash's at the game thread mark, run before there is a log). Appended late code, so nothing moves; the
// wrap's twin in z_labguard.c links only in non-public builds.
static const char benchIgnored[] __attribute__((section(".rodata_benchsilent_in_text"))) =
    "%s ignored: public builds start tests only from --bench (BENCHFILE_IGNORED)\n";
void logWarn(const char* format, ...);
void __real_CtrWatchdog_start(const char* reportPath);

__attribute__((noinline, noipa, section(".text_benchsilent")))
void __wrap_CtrWatchdog_start(const char* reportPath) {
    struct stat st;
    if (__real_bootHookStat(benchPath, &st) == 0) logWarn(benchIgnored, benchPath);
    __real_CtrWatchdog_start(reportPath);
}
#endif
