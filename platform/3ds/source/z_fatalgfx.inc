// Keep UNDERTALE's established slot and append the shared guard in DELTARUNE.
#ifdef ENABLE_WAD16
#define FATALGFX_TEXT ".text_fatalgfx"
#else
#define FATALGFX_TEXT ".text.late.exitcrash"
#endif

void __real_gfxExit(void);
void CtrFatalGfx_exit(void);
__attribute__((noinline, noipa, section(FATALGFX_TEXT)))
void CtrFatalGfx_exit(void) {
    // Last drawable checkpoint. Once SDK teardown starts, a posted worker fatal only tries the open log.
    CtrExit_pollWorkerFatal();
    argcrashGfxReady = ARGCRASH_GFX_CLOSING;
    __real_gfxExit();
}

#undef FATALGFX_TEXT
