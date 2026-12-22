// Only data/assembler exports after all renderer bodies. No new C call graph.
#include "ctr_shotepoch_capture.h"
_Static_assert(sizeof(CtrRenderer) < 65536, "shotpure: renderer offsets exceed uint16_t");
#define SE_OFF(member) ((uint16_t)__builtin_offsetof(CtrRenderer, member))
_Static_assert(SE_OFF(primitiveType) ==
    (SE_OFF(savedAppStateValid) + sizeof(bool) + _Alignof(int32_t) - 1) / _Alignof(int32_t) * _Alignof(int32_t),
    "shotepoch: player notice intent must fit the padding before primitiveType");
const CtrShotepochAccess CtrShotepoch_access
    __attribute__((used, section(".rodata_shotepoch"), aligned(4))) = {
    SE_OFF(base.runner), SE_OFF(screenshotDir), SE_OFF(screenshotSuffix),
    SE_OFF(topTarget), SE_OFF(topRightTarget), SE_OFF(bottomTarget),
    SE_OFF(stereoActive), SE_OFF(bottomYielded), SE_OFF(screenshotNoticeUntil), SE_OFF(displayDirty),
    DISPLAY_TRANSFER_FLAGS, RGB565_TRANSFER_FLAGS
};
#undef SE_OFF
// Assembly references preserve the original helpers' compiler visibility.
__asm__(".pushsection .rodata_shotepoch,\"a\",%progbits\n"
        ".balign 4\n.global CtrShotepoch_io\n.type CtrShotepoch_io,%object\n"
        "CtrShotepoch_io:\n.word allocBmp\n.word writeFile\n"
        ".size CtrShotepoch_io,.-CtrShotepoch_io\n.popsection\n");
