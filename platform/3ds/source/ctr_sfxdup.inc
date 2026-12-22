#if defined(ENABLE_WAD16) && (!defined(CTR_SFXDUP_RELEASE_SLOTS) || defined(CTRPORT_SFXDUP_BODY))
#define SFXDUP_TEXT __attribute__((noinline, optimize("Os"), section(".text_sfxdup")))
static const char sfxdupLog[] __attribute__((section(".rodata_sfxdup"))) =
    "Sound plan: duplicate install EXPECTED sound=%ld bytes=%lu\n";
extern CtrAudioSystem* sfxdupTarget __asm__("gShutdownTarget");

SFXDUP_TEXT static bool sfxdupResident(const CtrAudioSystem* ca, int32_t sound) {
    return ca && ca->base.audioGroups && ca->sfxCache &&
           sound >= 0 && (uint32_t) sound < ca->soundCount && ca->sfxCache[sound].pcm;
}

// Game thread, only after a successful copy. Pending loaders and other install refusals still count as drops.
SFXDUP_TEXT uint32_t CtrSfxdup_freeWav(const UtSfxJob* job) {
    bool duplicate = sfxdupResident(sfxdupTarget, job->soundIndex);
    linearFree(job->pcm);
    if (duplicate) logInfo(sfxdupLog, (long) job->soundIndex, (unsigned long) job->bytes);
    return duplicate ? 0u : 1u;
}

#ifdef CTRPORT_ADPCM_SFXPACK
extern __typeof__(mm) sfxdupPack __asm__("mm");
void sfxdupFreePack(AdSfxMeta* meta) __asm__("apFree");

SFXDUP_TEXT void CtrSfxdup_finishPack(CtrAudioSystem* ca, UtSfxJob* job, bool done) {
    if (!done || ca != sfxdupPack.ca || !sfxdupResident(ca, job->soundIndex)) {
        apFinish(ca, job, done);
        return;
    }
    sfxdupFreePack((AdSfxMeta*) job->pcm);
    job->pcm = NULL;
    logInfo(sfxdupLog, (long) job->soundIndex, (unsigned long) job->bytes);
}
#endif
#endif
