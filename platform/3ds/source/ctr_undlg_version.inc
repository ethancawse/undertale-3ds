/* Use the two verified Windows rows. Keep the shared GOG digest in its existing News Report section. */
#define DATA_VERSIONS_UT_STEAM_ONLY
#define DATA_VERSION(game, part, size, digest) static const char roleDigest[] UD_RO = digest;
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_UT_STEAM_ONLY

#define DATA_VERSIONS_GOG_ONLY
#define DATA_VERSION(game, part, size, digest) static const char roleGogDigest[] __attribute__((section(".rodata_dlghome"))) = digest;
#include "../data_versions.inc"
#undef DATA_VERSION
#undef DATA_VERSIONS_GOG_ONLY
