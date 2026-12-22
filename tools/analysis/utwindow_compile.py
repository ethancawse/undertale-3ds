"""Route UNDERTALE's final picture calls after compilation, preserving the complete warm body.

The helper has the original blitter's ABI and memory effects; it never retains the rectangle pointer.
Scope and exact call count fail closed. The independent ELF verifier checks every other allocated byte.
"""
from pathlib import Path
import hashlib
import importlib.util
import json
import re
import struct
import subprocess
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'buildcache'))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import vine_extract
import undlg_routes
import promonotice_compile
from promonotice_compile import renderer_files
from sfxlate_object import Object
from vine_old_parent import Background, finish


# Imports supplied by the rest of the program and its libraries. Renderer-local
# dependencies must resolve in the assembled object, even when GCC changes a clone.
DLGTOP_EXTERNALS = frozenset('''
    __real_CtrRenderer_beginFrame __real_CtrRenderer_endFrame
    C3D_AlphaBlend C3D_FrameBufClear C3D_RenderTargetSetOutput
    CtrArgui_paintPrepared CtrBlank_dialogueShown CtrBottomPaint_claimConsole CtrBottomPaint_cpuFlush
    CtrBoxcache_frameBufClear CtrDialogue_allowed CtrDimdiag_setDisplay CtrDimlight_setDisplay
    CtrDlgtop_bindConsoles CtrGpu_busy CtrGpu_waitIdle CtrLayout_dialogueLease
    CtrLayout_lendTop CtrLayout_otherText CtrLayout_returnTop CtrLayout_targetsHeld CtrLayout_topHolder
    CtrLog_beginConsole CtrLog_endConsole CtrPacer_backFramebuffer CtrPacer_screenReady
    CtrPacer_shownFramebuffer CtrPopbot2_listOpen CtrScreens_gameBelow CtrScreens_otherOff CtrScreens_pacerShow
    CtrScreens_pacerWaitShown CtrStale_endConsole CtrTextures_acquire CtrUndlg_allowed CtrUndlg_boxOpen
    Upd1_menuOpen floorf gfxSetDoubleBuffering logInfo memcpy memset roundf strcmp
'''.split())


# The ordinary pass uses GCC section anchors. These exact canonical pairs
# qualify its known anchor addressing and pool differences against the
# no-anchor helper pass, on Old and New. A same-address object has a separate ELF proof below.
DLGTOP_ANCHOR_PAIRS = {
    'emitQuad': {
        # Ordinary once byte at +583 (plain), -1046 (Old) or -1130 (New). No helper change.
        ('ff43b2f953e2dbb6cb99fbd5d8fa2bd0a68708c86b0bcf59cc159397b75fc82d',
         '0ba264d5e41ac338e341b3719d50554ebcf4682ddb86c69ba05e398d48edfb27'),
        ('8f4e5148bcb8970b423ce4865d049dee375eb38992bbb65a3d6ef9c014c98eb0',
         '0ba264d5e41ac338e341b3719d50554ebcf4682ddb86c69ba05e398d48edfb27'),
        ('ddd3bc3441ea4a64d6e10c7d38e7816b40979f541e1e26ab3faaad4031b11d60',
         '0ba264d5e41ac338e341b3719d50554ebcf4682ddb86c69ba05e398d48edfb27'),
        # The M0B builds, qualified on fixtures/dlgtop_callees_m0b.s (test_utwindow_compile.DlgtopM0b). Helper
        # hashes are computed with the current logged_.N numbering; the ordinary
        # hashes do not depend on it. 'dp', the M0B draw path lab (Old; no playtest): the plain body but for
        # its once-flag's section-anchor offset (more .bss statics precede it). The other Old and New M0B bodies
        # (Old incl. drawcheck) have shopcentre's playtest shopTrace test (frame 8 B larger; the read
        # is the same instruction in both passes, through the anchor in one pool and its own word in the other).
        ('797bf9ba847638b02e04a8fe641aea4cca1954c845a7da49d7a7f2c0b2b593a0',
         '0ba264d5e41ac338e341b3719d50554ebcf4682ddb86c69ba05e398d48edfb27'),
        ('bb32d007620f0ab3f3559d8cea5174d4e9f506dbd8a72041f74388f9c03473c6',
         'b1b98882914392070086db1119e5a5e0eb0dc9fcee30a1f9530838d9042fc716'),
        ('505615a3570dc31ad98b47b06bb33c1d9c11ff2a825526b0b55458e4a023aa4f',
         'b1b98882914392070086db1119e5a5e0eb0dc9fcee30a1f9530838d9042fc716'),
    },
    'flushBatch': {
        # Plain helper's borderRegs/typeRegs numbers moved +3 on Old, +1 on New (same table bytes).
        ('995c8a121eda1bcfcbe6f13e17c74ed47931bc9809a0da4bec7d7ea5747c8bb9',
         '767df5a864c39b998f310d969340da8d39e2bca546281f3b9a2cbc43133b24f5'),
        ('995c8a121eda1bcfcbe6f13e17c74ed47931bc9809a0da4bec7d7ea5747c8bb9',
         '3d38337b2a6fc7cb870a871109f2091f91dba11a8181dd2ce7f6571b0d9ee178'),
        # Each of the five once bytes is read and set at -879..-875 (Old), -963..-959 (New).
        ('34f2e20161c642a5528bb642613f7b44e0c4f3b1c88ce6dbca842177a23b2314',
         '066fd2db62bca212b25289b908d2893dd1da1d4c988417f1748e5c0ffde873eb'),
        ('011231f47866b2972f7effbdb1f6d617ba2d50afff807b3d4eb8798b859da70d',
         '066fd2db62bca212b25289b908d2893dd1da1d4c988417f1748e5c0ffde873eb'),
        # The M0B builds (fixtures/dlgtop_callees_m0b.s; helper hashes under logged_.N renumbering, so the two
        # Old helper pools, logged_.4.. against logged_.5.., are one pair now): the M0B body,
        # whose two passes differ only in the five once-flags' addressing and the pool offsets that follow. Old (and
        # the 'dp' draw path lab), New, and the Old drawcheck variant's own body (command counts #9 -> #17).
        ('4a66d3e00293c5f8090d7559d69822198c11e36f5683779ab846f6935b22628c',
         '066fd2db62bca212b25289b908d2893dd1da1d4c988417f1748e5c0ffde873eb'),
        ('146f0c9f5f75c1753310ca0592f5bba068aa1ee923a6319eb3d9dfe60b245d91',
         '066fd2db62bca212b25289b908d2893dd1da1d4c988417f1748e5c0ffde873eb'),
        ('4a242f201d75690b822c89b774aaf0f2e852e1c47a650d44f7607703b404acd5',
         '0f692adc32279bf8cc6ef47d222336d9259d950bb4d4034c8e04b05f2d49d8dc'),
    },
    'presentBottom': {
        ('0787e82dd45718eb39a2543766e0b62ae1dff231bad01e1a991aa87e9f15a51b',
         '1f8f07832dd844f753912ce1a2468094b029c7a6a25fda149393132eca638211'),
        ('9ccb60ef1503c9a887b66f5c615a980c471c17c7894fec8ab3cc5909a8c43e6a',
         '2a33643fb4683a285ad8a2cf4ac9194d72626d316c3ac4045d1f1c52d2927be4'),
        # The M0B builds (fixtures/dlgtop_callees_m0b.s; helper hashes under logged_.N renumbering). 'dp':
        # as emitQuad's, its once-flag's anchor offset and pool word. Old and New: GCC allocates the float
        # registers of one vldmia/vmla run differently (s14/s15 swapped, one vldr moved), alike in both passes.
        ('08cd3cac0b0f4302dc897afb7110c088e9ca92bbfe2fa94a302a506f6654c569',
         '1f8f07832dd844f753912ce1a2468094b029c7a6a25fda149393132eca638211'),
        ('df4ae3dd9be6f390b1eb75dbf979b3e45bfb6c4c8be620a4d88c2193d23e090b',
         '1e5b29040ebf0960a5df31ecdf8f82fc7c0648a6444a2994c56976ff0aff33da'),
        ('a2be7082461d3b6885ae69ba3745120f7f76f59ea1e0901f2229056426c4c27c',
         '9363c88c692ac2ca75dcb6222b9c0d4322c6b4792689420c7e396f7293502c3b'),
    },
    # The New two-camera release-form link (CTRPORT_TWOCAM; twocam's tile cull, emitPageTiles'
    # CTR_TILE_CULL reading ctrTcSetIn in .bss_drawpath): the passes differ only in that byte's addressing, the
    # ordinary pass through the section's anchor (.LANCHOR, dpState's; ldrb [r3, #4]) and the helper through its own
    # symbol (ldrb [r3]), and the local label numbers after the pool word. Qualified on that build's pass files
    # (utwindow0.s, dlgwhite2.s; n3ds steam drawpath play twocam).
    'emitPageTiles': {
        ('35cb7b4c922acbe1f838a239715b5fcaf58a95df489ad9730bb7881800e9bde0',
         'e0a259fc98e6a9882cffd8d5ed69f24e63984fc29ed7029ea20ef6cd5d820d4b'),
    },
}

# Pairs qualified for one build mode only (dlgtop_mode), each on that mode's own pass files; never taken elsewhere.
# The release-form two-camera builds (fixtures/dlgtop_emitpagetiles_twocam.s, the proof on
# both console models). emitPageTiles' one dlgtop4 call is dlgtopReplay's bl. The ordinary pass reads the
# tile cull's two .bss_twocam bytes through the anchor word (ctrTileInside at +125 on Old, +1 on New,
# ctrTcSetIn at +0), the helper pass through their own pool words; GCC then allocates the body differently (frame 436
# against 428 B, registers and stack slots, the (1,0) doubleword at [sp, #8] stored from r8/r9 or from a pool
# doubleword). Both bodies make the same 18 calls in order, save r4-r10, fp, lr and d8-d15, read only the stack argument
# above their frame, and reach external functions (full AAPCS clobbers for the caller); the helper's preprocessed unit is
# the ordinary's plus its helper blocks only. The helper body is the same on both models. Moving the camera flags
# to .bss_twocam changes the two byte-load immediates in the ordinary body and its anchor relocation.
DLGTOP_MODE_PAIRS = {
    ('emitPageTiles', 'twocam-release-o3ds'): {
        ('1619e47277f87122b7598e7cbc2cbeaafa98b754a1c01813661c860d72676878',
         'e92538bd3c7c43723a758ebbda4349d2f014a3b2ef1a50bc9fe2860c77e5d539'),
    },
    ('emitPageTiles', 'twocam-release-n3ds'): {
        ('3927d16b7404247b156b88b8118b786d507cca8e55a31cd5a890c18ecc637b15',
         'e92538bd3c7c43723a758ebbda4349d2f014a3b2ef1a50bc9fe2860c77e5d539'),
    },
}

# presentBottom's ordinary pass keeps the rect at +1204. Only the once-byte load/store moved
# (+993 -> +1011 Old, +913 -> +931 New). Playtest retains a distinct float register allocation.
# Playtest emitQuad's trace byte is still shopTrace at +4; the once byte is now below the next BSS anchor.
_PRESENT_OLD = ('a68d1883c7f99cf1b018f1fe193604018ae7c46ca541a3eee376c3ba290b505f',
                '1f8f07832dd844f753912ce1a2468094b029c7a6a25fda149393132eca638211')
_PRESENT_NEW = ('ff274d4aae71dd954f89d94528c033194209337998d2767de8f419615fcb6abf',
                '2a33643fb4683a285ad8a2cf4ac9194d72626d316c3ac4045d1f1c52d2927be4')
_PRESENT_PT_OLD = ('9a8fb9679edb6f35b015f6acd67a7721a3b9d43069c98ffc12330fa8737e29aa',
                   '1e5b29040ebf0960a5df31ecdf8f82fc7c0648a6444a2994c56976ff0aff33da')
_PRESENT_PT_NEW = ('770e73fd21044fb0c648eabcb869ab25a6fa6ae2b46de6519d13382d7562aea6',
                   '9363c88c692ac2ca75dcb6222b9c0d4322c6b4792689420c7e396f7293502c3b')
_EMIT_PT_OLD = ('c8e353d26acb4ebe49ff3e7e7dc568aa9160c6b3ea455ba65b204f46f8d07362',
                'b1b98882914392070086db1119e5a5e0eb0dc9fcee30a1f9530838d9042fc716')
_EMIT_PT_NEW = ('d15553f5bad26fea4850c968de23df522f6658e92facfd34b1e6773f533d9c78',
                'b1b98882914392070086db1119e5a5e0eb0dc9fcee30a1f9530838d9042fc716')

# Every mode pair's literal bindings, checked in both passes' assembled objects before the object is published (the
# canonical form names pool words by first use, so the body hashes alone take another anchor, addend, literal or
# definition). 'slots': the ordinary body's, the one dialogue calls and the release runs, in the checked object. Every
# R_ARM_ABS32 word of the function is listed by its offset, with its target section and what it is there: 'reads'
# {access offset: the named 1-byte object}, the bytes every ldr of that word reaches through its ldrb/strb immediate,
# each in writable NOBITS storage and owned by that object alone (no other symbol's extent covers it); 'data', the
# bytes at the target; 'string', the NUL-terminated bytes there, both in read-only PROGBITS; 'external', a named
# undefined symbol with a zero addend. 'helper': the helper
# pass's body (discarded; the meaning the pair was compared against), assembled from the same text the pair hashed:
# its R_ARM_ABS32 words in order, each resolved in that object: 'symbol', the bytes its loads reach are owned by that
# 1-byte object alone, in NOBITS storage of the section the ordinary slot reads it from; 'data' and 'string', the same
# bytes; 'external', the same external binding; 'flag', a 1-byte NOBITS .bss object owned alone and reached by no
# other function's word. When named, it must be that specific byte read directly at offset zero.
_RECT = struct.pack('<4f', 0, 0, 320, 240)
_OFF_BOTTOM = b'Renderer: dialogue drew a surface, left off the bottom screen\n'
_WIDE_SURFACE = b'Renderer: drawing a surface onto a surface larger than %d pixels is not supported\n'
DLGTOP_MODE_BINDINGS = {
    ('emitPageTiles', 'twocam-release-o3ds'): dict(
        slots={0x2e0: ('.bss_twocam', 'reads', {125: 'ctrTileInside', 0: 'ctrTcSetIn'})},
        helper=(('symbol', 'ctrTileInside'), ('symbol', 'ctrTcSetIn'))),
    ('emitPageTiles', 'twocam-release-n3ds'): dict(
        slots={0x2e0: ('.bss_twocam', 'reads', {1: 'ctrTileInside', 0: 'ctrTcSetIn'})},
        helper=(('symbol', 'ctrTileInside'), ('symbol', 'ctrTcSetIn'))),
}


def _qualify_mode(name, modes, pair, slots, helper):
    for mode in modes:
        key = name, mode
        DLGTOP_MODE_PAIRS[key] = {pair}
        DLGTOP_MODE_BINDINGS[key] = dict(slots=slots, helper=helper)


def _present(modes, pair, offset, flag):
    _qualify_mode('presentBottom', modes, pair,
                  {0xb98: ('.rodata', 'data', _RECT), 0xb9c: ('.bss', 'reads', {offset: flag}),
                   0xba0: ('.rodata.str1.4', 'string', _OFF_BOTTOM)},
                  (('data', _RECT), ('flag', None), ('string', _OFF_BOTTOM)))


def _emit(modes, pair, offset, flag, *, shop_trace, pin_helper=True):
    warning = ('.rodata.str1.4', 'string', _WIDE_SURFACE)
    once = ('.bss', 'reads', {offset: flag})
    helper = [('flag', flag if pin_helper else None)]
    if shop_trace:
        slots = {0x318: once, 0x31c: ('.bss_shopcentre', 'reads', {4: 'shopTrace'}), 0x320: warning}
        helper.append(('symbol', 'shopTrace'))
    else:
        slots = {0x2ec: once, 0x2f0: warning}
    _qualify_mode('emitQuad', modes, pair, slots, (*helper, ('string', _WIDE_SURFACE)))


# The composed and drawcheck passes have the same 28 nonflag ABS32 literals (ordinary/helper offsets).
# Preserve their exact meanings: the canonical assembly alone does not pin a local pool label's bytes.
_FLUSH_LITERALS = (
    (0x70c, 0x70c, 'gpuCmdBuf'),
    (0x710, 0x710, 'gpuCmdBufOffset'),
    (0x714, 0x714, 'gpuCmdBufSize'),
    (0x720, 0x72c, b'Renderer: %u identical additive passes drawn one by one, alpha not being binary\n'),
    (0x724, 0x730, b'Renderer: GPU command buffer nearly full outside a frame, dropping draws\n'),
    (0x728, 0x734, b'surface %u'),
    (0x730, 0x73c, b'Renderer: %u identical additive passes drawn once, their colour scaled\n'),
    (0x73c, 0x748, '__C3D_Context'),
    (0x74c, 0x758, b' (not resident)'),
    (0x750, 0x75c, b'%s %u/%d%s used %u'),
    (0x754, 0x760, b'[texprobe] f%u s%d v%u box %.1f..%.1f %.1f..%.1f t%d %s data %08x fmt %d %ux%u hash %08x%s\n'),
    (0x758, 0x764, b'mirror'),
    (0x75c, 0x768, b'tile'),
    (0x760, 0x76c, b'white'),
    (0x764, 0x770, b' CHANGED (made %08x)'),
    (0x768, 0x774, b'Renderer: GPU command buffer nearly full (%u of %u words), running it mid-frame\n'),
    (0x77c, 0x788, 'C3D_FVUnifDirty'),
    (0x780, 0x78c, 'C3D_FVUnif'),
    (0x78c, 0x798, b''),
    (0x790, 0x79c, b' mixed'),
    (0x794, 0x7a0, b' stale'),
    (0x798, 0x7a4, b' (not made)'),
    (0x79c, 0x7a8, b'pal %d/%d %c%s%s%s %dx%d at %d,%d used %u'),
    (0x2240, 0x224c, 'C3D_FVUnifDirty'),
    (0x2244, 0x2250, 'C3D_FVUnif'),
    (0x224c, 0x2258, '__C3D_Context'),
    (0x2274, 0x2280, b'Renderer: primitive vertices far from z = 0, drawn with the one-texture program\n'),
    (0x228c, 0x2298, b'other'),
)


# A flushBatch body's word offsets: the ordinary pass's two once-flag anchor words (the first read four times, the
# second once), the helper pass's five flag words in the order of names, the shared literals, and any other words.
_FLUSH_CAMERA = dict(once=(0x72c, 0x2270), flags=(0x738, 0x728, 0x718, 0x71c, 0x227c), literals=_FLUSH_LITERALS)

# The plain Old build (no composer, no cameras: build.sh's undertale o3ds with lab words such as frametrace), on
# frametrace's pass files. The same 23 strings and externals as the camera body plus
# __C3D_Context+284, at other offsets; and its two static register tables, which the ordinary pass reaches through
# one anchor word (borderRegs, then typeRegs 12 bytes on) and the helper pass through a word each.
_BORDER_REGS, _TYPE_REGS = struct.pack('<3I', 0x81, 0x91, 0x99), struct.pack('<3I', 0x8e, 0x96, 0x9e)
_FLUSH_PLAIN = dict(once=(0xf24, 0x2c64), flags=(0xf50, 0xf38, 0xf24, 0xf2c, 0x2c70), literals=(
    (0xf1c, 0xf1c, 'gpuCmdBuf'),
    (0xf20, 0xf20, 'gpuCmdBufOffset'),
    (0xf34, 0xf3c, b'Renderer: %u identical additive passes drawn one by one, alpha not being binary\n'),
    (0xf38, 0xf40, b'Renderer: GPU command buffer nearly full outside a frame, dropping draws\n'),
    (0xf44, 0xf4c, b'surface %u'),
    (0xf4c, 0xf58, b'Renderer: %u identical additive passes drawn once, their colour scaled\n'),
    (0xf58, 0xf64, b' (not resident)'),
    (0xf5c, 0xf68, b'%s %u/%d%s used %u'),
    (0xf60, 0xf6c, b'[texprobe] f%u s%d v%u box %.1f..%.1f %.1f..%.1f t%d %s data %08x fmt %d %ux%u hash %08x%s\n'),
    (0xf64, 0xf70, b'mirror'),
    (0xf68, 0xf74, b'tile'),
    (0xf6c, 0xf78, b'white'),
    (0xf70, 0xf7c, b' CHANGED (made %08x)'),
    (0xf74, 0xf80, b'Renderer: GPU command buffer nearly full (%u of %u words), running it mid-frame\n'),
    (0xf78, 0xf84, 'gpuCmdBufSize'),
    (0xfb0, 0xfbc, 'C3D_FVUnif'),
    (0xfb4, 0xfc0, b''),
    (0xfb8, 0xfc4, b' mixed'),
    (0xfbc, 0xfc8, b' stale'),
    (0xfc0, 0xfcc, b' (not made)'),
    (0xfc4, 0xfd0, b'pal %d/%d %c%s%s%s %dx%d at %d,%d used %u'),
    (0xfd8, 0xfe4, '__C3D_Context'),
    (0xfdc, 0xfe8, 'C3D_FVUnifDirty'),
    (0x2c5c, 0x2c68, 'C3D_FVUnif'),
    (0x2c60, 0x2c6c, 'C3D_FVUnifDirty'),
    (0x2c78, 0x2c84, b'Renderer: primitive vertices far from z = 0, drawn with the one-texture program\n'),
    (0x2c7c, 0x2c88, b'other'),
    (0x2ca4, 0x2cb4, ('__C3D_Context', 284)),
    (0x2ca8, 0x2cb8, 'gpuCmdBufSize'),
    (0x2cac, 0x2cbc, '__C3D_Context'),
), slots={0x2c98: ('.rodata', 'data', _BORDER_REGS + _TYPE_REGS)},
   helper={0x2ca4: ('data', _BORDER_REGS), 0x2ca8: ('data', _TYPE_REGS)})


def _flush(modes, pair, first, numbers, layout=_FLUSH_CAMERA):
    names = tuple(f'logged_.{n}' for n in numbers)
    once, rest = layout['once']
    slots = {once: ('.bss', 'reads', {first + i: name for i, name in enumerate(names[:4])}),
             rest: ('.bss', 'reads', {first + 4: names[4]}), **layout.get('slots', {})}
    helper = {at: ('flag', name) for at, name in zip(layout['flags'], names)}
    helper.update(layout.get('helper', {}))
    for at, helper_at, value in layout['literals']:
        section, kind = ('.rodata.str1.4', 'string') if isinstance(value, bytes) else ('', 'external')
        slots[at] = section, kind, value
        helper[helper_at] = kind, value
    _qualify_mode('flushBatch', modes, pair, slots, tuple(helper[at] for at in sorted(helper)))


# Against the historical drawcheck fixture, only the five ordinary ldrb/strb pairs moved (+228 Old / +144 New).
# The shared helper body is unchanged. Its five direct words must still name the same individual once-flags.
_DC_OLD, _DC_NEW = 'twocam-lab-drawcheck-o3ds', 'twocam-lab-drawcheck-n3ds'
_DC_HELPER = '0f692adc32279bf8cc6ef47d222336d9259d950bb4d4034c8e04b05f2d49d8dc'
_flush((_DC_OLD,), ('f203f4c589d73ef6c81fdf4e50cf63114bac08f8676e47be56fb71b8605fc491', _DC_HELPER),
       -879, (6, 7, 4, 8, 5))
_flush((_DC_NEW,), ('2ea4b7b96f1d7380161f76237b7cfb0a50444df2ca4dedb64ef6012bfae2ea55', _DC_HELPER),
       -963, (117, 116, 119, 115, 118))

# Old release and lab without shopTrace or drawcheck: the historical dp bodies with only the once-byte
# load/store displacements changed. Both helper hashes are unchanged; their flag identities still need ELF proof.
_OLD_CAMERA = ('twocam-release-o3ds', 'twocam-lab-o3ds')
_emit(_OLD_CAMERA, ('465ce732c9f03437c024446c00d8de500d1288672ec27d354a8abc05a0128892',
                    '0ba264d5e41ac338e341b3719d50554ebcf4682ddb86c69ba05e398d48edfb27'),
      -1050, 'logged_.27', shop_trace=False)
_FLUSH_OLD_CAMERA = ('9cc67ae590cfd5cae2b259f7815a947d2c51a56754536e7d2256b927f145e9a6',
                     '066fd2db62bca212b25289b908d2893dd1da1d4c988417f1748e5c0ffde873eb')
_flush(_OLD_CAMERA, _FLUSH_OLD_CAMERA, -871, (6, 7, 4, 8, 5))

# ptplay-old: only emitQuad's two once-byte displacements changed from the legacy playtest.
# flushBatch matches the non-trace camera bodies, but all five flag serials are one higher in both objects.
_PT_OLD_CAMERA = ('playtest-twocam-o3ds',)
_emit(_PT_OLD_CAMERA, ('32a170be1fb43f8664c8db7c4e749349e14ee4c8f20048adf7b614f2028bcec0', _EMIT_PT_OLD[1]),
      -1050, 'logged_.28', shop_trace=True)
_flush(_PT_OLD_CAMERA, _FLUSH_OLD_CAMERA, -871, (7, 8, 5, 9, 6))

# The plain Old build: the five once bytes are read and set at -1493..-1489 through the ordinary pass's anchor.
_flush(('plain-o3ds',), ('73caaf8c20db24b89acafed3e389583fa70764ee47f189b372f04ef51af2a026',
                         '767df5a864c39b998f310d969340da8d39e2bca546281f3b9a2cbc43133b24f5'),
       -1493, (6, 7, 4, 8, 5), _FLUSH_PLAIN)

_PT_OLD = ('playtest-o3ds', *_PT_OLD_CAMERA)
_PT_NEW = ('playtest-n3ds', 'playtest-twocam-n3ds')
_present((*_OLD_CAMERA, _DC_OLD), _PRESENT_OLD, 1011, 'logged_.91')
_present(('twocam-release-n3ds', 'twocam-lab-n3ds', _DC_NEW), _PRESENT_NEW, 931, 'logged_.32')
# The private player-shots message consumes one extra GCC local number on New.
_present(('twocam-lab-shots-n3ds',), _PRESENT_NEW, 931, 'logged_.33')
_present(_PT_OLD, _PRESENT_PT_OLD, 1011, 'logged_.92')
_present(_PT_NEW, _PRESENT_PT_NEW, 931, 'logged_.32')
_emit(('playtest-o3ds',), _EMIT_PT_OLD, -1046, 'logged_.28', shop_trace=True, pin_helper=False)
_emit(_PT_NEW, _EMIT_PT_NEW, -1130, 'logged_.96', shop_trace=True, pin_helper=False)


def dlgtop_mode(command):
    """The mode DLGTOP_MODE_PAIRS keys, for a build of one model, else None: a release-form (CTRPORT_M0B_T1)
    two-camera build, a playtest build (CTRPORT_SHOPCENTRE_TRACE, which CMake defines only with CTRPORT_PLAY_TEST),
    a non-release M0B drawpath two-camera lab (the composed drawcheck and New shots recipes have their own modes), or
    a plain Old build (no composer, no cameras: the lab words on build.sh's bare undertale o3ds, frametrace's)."""
    models = [m for m in ('o3ds', 'n3ds') if '-DCTRPORT_TARGET_' + m.upper() in command]
    if len(models) != 1:
        return None
    flags = set(command)
    playtest = {'-DCTRPORT_M0B', '-DCTRPORT_SHOPCENTRE_TRACE'} <= flags
    if '-DCTRPORT_TWOCAM' in command:
        if '-DCTRPORT_M0B_T1' in command:
            return 'twocam-release-' + models[0]
        if playtest:
            return 'playtest-twocam-' + models[0]
        # The admitted lab is the composed play recipe (Old, and New without lever1), not a generic
        # camera build with SHOPCENTRE_TRACE removed. Require its actual
        # split play, publisher and no-Bottom-frame compile flags.
        if {
            '-DCTRPORT_M0B', '-DCTRPORT_DRAWPATH', '-DCTRPORT_FLIGHT_PLAY',
            '-DCTRPORT_PRESENTPUB', '-DCTRPORT_NO_BOTTOMFRAME',
        } <= flags:
            if {'-DCTRPORT_DRAWCHECK', '-DCTRPORT_DLGFLASH_LOG', '-DCTRPORT_SHOT_EPOCH',
                '-DCTRPORT_REND2_LAB'} <= flags and not {'-DCTRPORT_PLAYER_SHOTS', '-DCTRPORT_BTH_LOG'} & flags:
                old = models[0] == 'o3ds'
                if ('-DCTRPORT_LEVER1' in flags) == old:
                    return _DC_OLD if old else _DC_NEW
            # Only the qualified shots recipe: lab-new plus shots, not touchtest's CTRPORT_BTH_LOG, not Old.
            if (models[0] == 'n3ds' and '-DCTRPORT_PLAYER_SHOTS' in command
                    and '-DCTRPORT_BTH_LOG' not in command):
                return 'twocam-lab-shots-n3ds'
            return 'twocam-lab-' + models[0]
        return None
    if playtest:
        return 'playtest-' + models[0]
    plain = not {'-DCTRPORT_M0B', '-DCTRPORT_M0B_T1', '-DCTRPORT_SHOPCENTRE_TRACE'} & flags
    return 'plain-o3ds' if plain and models[0] == 'o3ds' else None


def _relocations(elf, kept, unit):
    """Each (section, offset, symbol) a relocation of the kept sections names. R_ARM_NONE and the symbol-free
    R_ARM_V4BX annotate an instruction without referring to another symbol, so they are skipped."""
    for _, kind, _, _, start, size, symtab, target, _, stride in elf.sections:
        if kind not in (4, 9) or target not in kept:  # SHT_RELA, SHT_REL
            continue
        assert symtab == elf.symindex and stride == (12 if kind == 4 else 8) and size % stride == 0, (
            f'{unit} invalid relocation table', elf.names[target])
        assert start + size <= len(elf.data), (f'{unit} truncated relocation table', elf.names[target])
        for pos in range(start, start + size, stride):
            offset, info = struct.unpack_from('<II', elf.data, pos)
            assert offset < elf.sections[target][5], (f'{unit} relocation outside section', elf.names[target], offset)
            if info & 0xff == 0 or info == 40:
                continue
            yield target, offset, elf.symbols[info >> 8]


def _relocation_site(elf, target, offset):
    location = f'{elf.names[target]}+{offset:#x}'
    owners = ', '.join(elf.owner(target, offset))
    return f'{owners} ({location})' if owners else location


def check_dlgtop_relocations(path, extracted_sections, helper_text=''):
    """Validate the extracted dialogue code's references against the joined object."""
    elf = Object(path)
    kept = {i for i, name in enumerate(elf.names) if vine_extract.LATE_LANES['dlgtop4'].fullmatch(name)}
    assert sorted(elf.names[i] for i in kept) == sorted(extracted_sections), 'dlgtop4 section inventory changed'
    assert '.aacout.text.dlgtop4' in extracted_sections, 'dlgtop4 text missing'
    helper_labels = set(re.findall(r'(?m)^([A-Za-z_][\w.]*):', helper_text))
    checked, missing, callees = 0, [], set()
    for target, offset, symbol in _relocations(elf, kept, 'dlgtop4'):
        checked += 1
        name = symbol['name']
        if symbol['section'] != 0:
            if symbol['info'] & 15 == 2:  # STT_FUNC
                callees.add(name)
            continue
        if name in helper_labels or name not in DLGTOP_EXTERNALS:
            reason = ('discarded helper definition' if name in helper_labels
                      else f'if verified external, add this line to DLGTOP_EXTERNALS:     {name}')
            missing.append(f'{_relocation_site(elf, target, offset)} -> {name} ({reason})')
    assert checked, 'dlgtop4 contains no relocations to check'
    if missing:
        raise AssertionError('dlgtop4 unresolved dependencies: ' + '; '.join(missing))
    return callees


# ctr_gameoverscreen.inc's declarations that name a renderer entry by its assembler label (not its naked slots' text).
GAMEOVER_ALIAS = re.compile(r'\)\s*__asm__\s*\(\s*"([A-Za-z_][\w.]*)"\s*\)\s*;')


def gameover_aliases(source):
    return set(GAMEOVER_ALIAS.findall(source))


def check_gameover_relocations(path, extracted_sections, go_text, ordinary_text, aliases):
    """The game-over unit is compiled in its own pass and only its sections are kept (vine_extract), so every symbol
    they name must be the joined object's or another object's. Rejected: a definition its pass made that the
    extraction dropped (a header's inline compiled out of line, a renderer static), an assembler alias with no entry in
    the object (a body GCC inlined everywhere or kept only as a clone), and a renderer-local function it calls directly
    whose body differs from the ordinary pass's (the caller's register contract came from its own pass's body; an
    alias names an external declaration, so its callers assume the full AAPCS clobbers). The F1u fold's direct
    branches are held by route_fuse's reviewed recipes instead (FUSE_RECIPES, FUSE_BRANCHES), not by this body rule."""
    elf = Object(path)
    kept = {i for i, name in enumerate(elf.names) if vine_extract.LATE_LANES['gameoverscreen'].fullmatch(name)}
    assert sorted(elf.names[i] for i in kept) == sorted(extracted_sections), 'game-over section inventory changed'
    go_labels = set(re.findall(r'(?m)^([A-Za-z_][\w.]*):', go_text))
    go_bodies, ordinary = stock_fade_functions(go_text), stock_fade_functions(ordinary_text)
    checked, missing, local = 0, [], {}
    for target, offset, symbol in _relocations(elf, kept, 'game-over'):
        checked += 1
        name = symbol['name']
        if symbol['section'] != 0:
            if (symbol['info'] & 15 == 2 and symbol['info'] >> 4 == 0 and symbol['section'] not in kept and
                    elf.names[target] not in ('.text_asgfuse', '.aacout.text.asgfuse')):
                local.setdefault(name, _relocation_site(elf, target, offset))  # STT_FUNC, STB_LOCAL
            continue
        reason = ('discarded definition of the game-over pass' if name in go_labels
                  else 'assembler alias without an entry in this object' if name in aliases else None)
        if reason:
            missing.append(f'{_relocation_site(elf, target, offset)} -> {name} ({reason})')
    assert checked, 'game-over unit contains no relocations to check'
    for name, site in sorted(local.items()):
        if name in aliases:
            continue
        if name not in go_bodies or name not in ordinary:
            missing.append(f'{site} -> {name} (renderer-local callee not compiled in both passes)')
        elif stock_fade_canonical(go_bodies[name]) != stock_fade_canonical(ordinary[name]):
            missing.append(f'{site} -> {name} (game-over pass mismatch: called directly, its body differs)')
    if missing:
        raise AssertionError('game-over unresolved dependencies: ' + '; '.join(missing))


def exact_anchor_candidate(text, body, helper_body):
    """Recognize GCC's zero-addend anchor spelling for one pool word; ELF must still prove both bindings."""
    words = list(re.finditer(r'(?m)^[ \t]*\.word[ \t]+(\.LANCHOR\d+)(?=[ \t]*(?:@[^\n]*)?$)', body))
    if len(words) != 1:
        return None
    word = words[0]
    anchor = re.escape(word[1])
    # Count reassignments even when the RHS isn't the admitted expression or GAS sees them after a semicolon.
    bindings = re.findall(rf'(?m)(?:^|;)[ \t]*(?:\.(?:set|equ|equiv|eqv|thumb_set)[ \t]+{anchor}[ \t]*,|'
                          rf'{anchor}[ \t]*[=:])', text)
    if len(bindings) != 1:
        return None
    obj = re.search(rf'(?m)^[ \t]*\.set[ \t]+{anchor},[ \t]*\.[ \t]*\+[ \t]*0[ \t]*\n'
                    r'[ \t]*\.type[ \t]+([A-Za-z_][\w.]*),[ \t]*%object[ \t]*\n'
                    r'[ \t]*\.size[ \t]+\1,[ \t]*[1-9][0-9]*[ \t]*\n\1:[ \t]*$', text)
    if obj and stock_fade_canonical(body[:word.start(1)] + obj[1] + body[word.end(1):]) == helper_body:
        return obj[1]
    return None


def check_dlgtop_functions(ordinary_text, helper_text, callees, mode=None, *, anchor_bindings=None):
    """Check dialogue's callees, returning qualified mode pairs. If supplied, collect extra anchor candidates for ELF
    verification; without that verification path no new equivalences are admitted."""
    ordinary = stock_fade_functions(ordinary_text)
    helper = stock_fade_functions(helper_text)
    taken = set()
    for name in sorted(callees & ordinary.keys()):
        assert name in helper, ('dlgtop4 callee missing in helper pass', name)
        first = stock_fade_canonical(ordinary[name])
        second = stock_fade_canonical(helper[name])
        if first == second:
            continue
        pair = tuple(hashlib.sha256(body.encode()).hexdigest() for body in (first, second))
        if pair in DLGTOP_ANCHOR_PAIRS.get(name, ()):
            continue
        if pair in DLGTOP_MODE_PAIRS.get((name, mode), ()):
            taken.add((name, mode))
        elif anchor_bindings is not None and (obj := exact_anchor_candidate(ordinary_text, ordinary[name], second)):
            anchor_bindings[name] = obj
        else:
            raise AssertionError(('dlgtop4 pass mismatch', name, pair))
    return taken


def _arm_literal_uses(body, slot):
    """Each ARM ldr Rd, [pc, #imm] of a function body that loads the word at offset slot, with the first single data
    transfer based on Rd in the next four instructions: (ldr offset, (byte, load, signed immediate) or None)."""
    uses = []
    for at in range(0, len(body) - 3, 4):
        insn, = struct.unpack_from('<I', body, at)
        if insn & 0x0F7F0000 != 0x051F0000 or at + 8 + (insn & 0xfff) * (1 if insn & 0x800000 else -1) != slot:
            continue
        rd, access = insn >> 12 & 15, None
        for k in range(at + 4, min(at + 20, len(body) - 3), 4):
            nxt, = struct.unpack_from('<I', body, k)
            if nxt & 0x0C000000 == 0x04000000 and nxt >> 16 & 15 == rd:  # ldr/str/ldrb/strb based on Rd
                immediate = not nxt & 0x02000000
                access = (bool(nxt & 0x400000), bool(nxt & 0x100000),
                          (nxt & 0xfff) * (1 if nxt & 0x800000 else -1) if immediate else None)
                break
        uses.append((at, access))
    return uses


def _function_words(elf, name):
    """A function's body and its R_ARM_ABS32 words {offset: symbol}; any other relocation must be a call, branch or
    annotation (data is reached only through the words)."""
    function, = [s for s in elf.symbols if s['name'] == name and s['info'] & 15 == 2]  # STT_FUNC
    text, base, size = function['section'], function['value'], function['size']
    body = elf.contents(text)[base:base + size]
    words, kinds = {}, set()
    for _, kind, _, _, start, length, _, target, _, stride in elf.sections:
        if kind not in (4, 9) or target != text:  # SHT_RELA, SHT_REL
            continue
        assert kind == 9, ('dlgtop4 mode binding RELA', name)
        for pos in range(start, start + length, stride):
            offset, info = struct.unpack_from('<II', elf.data, pos)
            if base <= offset < base + size:
                kinds.add(info & 0xff)
                if info & 0xff == 2:  # R_ARM_ABS32
                    words[offset - base] = elf.symbols[info >> 8]
    assert kinds <= {2, 28, 29, 40}, ('dlgtop4 mode binding relocation kinds', name, sorted(kinds))
    return body, words


def _word_target(elf, symbol, body, at, name, side):
    """(section index, address) of a pool word: a defined symbol's value plus the word's REL addend."""
    section = symbol['section']
    assert 0 < section < len(elf.sections), ('dlgtop4 mode binding ' + side + 'undefined', name, hex(at),
                                             symbol['name'], section)
    return section, symbol['value'] + struct.unpack_from('<I', body, at)[0]


def _byte_reads(body, at, name, want, side):
    """The immediates of every byte access through the word at offset at; each load of it must feed one."""
    uses = _arm_literal_uses(body, at)
    assert uses, ('dlgtop4 mode binding ' + side + 'unused word', name, hex(at))
    assert all(access and access[0] and access[2] is not None for _, access in uses) and (
        want is None or {access[2] for _, access in uses} == set(want)), (
        'dlgtop4 mode binding ' + side + 'accesses', name, hex(at), uses, sorted(want or ()))
    return sorted({access[2] for _, access in uses})


def _byte_owner(elf, section, address, name, at, side, untyped=False):
    """The one symbol whose extent holds the byte: a 1-byte STT_OBJECT (or, untyped, an STT_NOTYPE label of size 1, as
    the helper pass declares its once flags) in SHT_NOBITS, SHF_WRITE | SHF_ALLOC storage. Every named symbol of the
    section but section and file symbols counts (a zero-size label as one byte), so a covering or aliasing name fails."""
    assert elf.sections[section][1:3] == [8, 3], ('dlgtop4 mode binding ' + side + 'BSS storage', name, hex(at),
                                                  elf.names[section], elf.sections[section][1:3])
    held = [s for s in elf.symbols if s['section'] == section and s['name'] and s['info'] & 15 not in (3, 4)
            and s['value'] <= address < s['value'] + max(s['size'], 1) and not s['name'].startswith('$')]
    assert len(held) == 1 and held[0]['size'] == 1 and held[0]['info'] & 15 in ((0, 1) if untyped else (1,)), (
        'dlgtop4 mode binding ' + side + 'byte', name, hex(at), sorted(s['name'] for s in held))
    return held[0]['name']


def _read_only_bytes(elf, section, target, kind, want, name, at, side):
    """The data or NUL-terminated string at a word's target, in allocated read-only PROGBITS."""
    kind_, flags = elf.sections[section][1:3]
    assert kind_ == 1 and flags & 3 == 2, ('dlgtop4 mode binding ' + side + kind + ' storage', name, hex(at),
                                           elf.names[section], kind_, flags)
    contents = elf.contents(section)
    end = contents.find(0, target) if kind == 'string' else target + len(want)
    held = contents[target:end] if end >= 0 else None
    assert held == want, ('dlgtop4 mode binding ' + side + kind, name, hex(at), held, want)


def _dlgtop_external_word(body, at, symbol, want, name, side):
    """want: the global undefined symbol, or (symbol, the word's REL addend)."""
    want, addend = (want, 0) if isinstance(want, str) else want
    assert (symbol['name'], symbol['section'], symbol['info']) == (want, 0, 16) and (
        struct.unpack_from('<I', body, at)[0] == addend), ('dlgtop4 mode binding ' + side + 'external', name, hex(at),
                                                           symbol['name'], want, addend)
    assert _arm_literal_uses(body, at), ('dlgtop4 mode binding ' + side + 'unused word', name, hex(at))


def _word_users(elf, section, address):
    """The functions holding an R_ARM_ABS32 word, in allocated code or data, that resolves to section+address (an
    allocated word outside every function counts as a user by its location; debug sections do not)."""
    users = set()
    for _, kind, _, _, start, length, _, target, _, stride in elf.sections:
        if kind != 9 or not elf.sections[target][2] & 2:  # SHT_REL of an SHF_ALLOC section
            continue
        contents = None
        for pos in range(start, start + length, stride):
            offset, info = struct.unpack_from('<II', elf.data, pos)
            if info & 0xff != 2 or elf.symbols[info >> 8]['section'] != section:
                continue
            contents = contents or elf.contents(target)
            if elf.symbols[info >> 8]['value'] + struct.unpack_from('<I', contents, offset)[0] == address:
                users.update(elf.owner(target, offset) or [f'{elf.names[target]}+{offset:#x}'])
    return sorted(users)


def dlgtop_anchor_binding(elf, name, obj):
    """Prove the only ABS32 word in this callee addresses the start of its non-interposable BSS object."""
    body, words = _function_words(elf, name)
    syms = [s for s in elf.symbols if s['name'] == obj]
    assert len(words) == len(syms) == 1, ('dlgtop4 anchor word/object census', name, obj, sorted(words), len(syms))
    data, = syms
    (at, relocation), = words.items()
    section, value = _word_target(elf, relocation, body, at, name, 'anchor ')
    # A local data or section relocation cannot interpose or acquire a Thumb function-address bit.
    assert (data['info'] == 1 and relocation['info'] in (0, 1, 3) and
            (section, value) == (data['section'], data['value']) and elf.sections[section][1:3] == [8, 3] and
            0 < data['size'] <= elf.sections[section][5] - value), ('dlgtop4 anchor object binding', name, obj, data)
    return at, elf.names[section], data['size']


def check_dlgtop_mode_bindings(path, helper_path, taken, *, anchor_bindings=None):
    """Prove the literal bindings of qualified mode pairs and zero-addend anchor candidates in both objects."""
    if not taken and not anchor_bindings:
        return
    elf, helper = Object(path), Object(helper_path)
    for name, obj in sorted((anchor_bindings or {}).items()):
        first = dlgtop_anchor_binding(elf, name, obj)
        second = dlgtop_anchor_binding(helper, name, obj)
        assert first == second, ('dlgtop4 anchor slot or storage differs', name, obj, first, second)
    for key in sorted(taken):
        assert key in DLGTOP_MODE_BINDINGS, ('dlgtop4 mode pair without bindings', key)
        name, spec = key[0], DLGTOP_MODE_BINDINGS[key]
        body, words = _function_words(elf, name)
        assert sorted(words) == sorted(spec['slots']), ('dlgtop4 mode binding slots', name, sorted(words))
        storage = {}
        for at, (section_name, kind, want) in sorted(spec['slots'].items()):
            if kind == 'external':
                _dlgtop_external_word(body, at, words[at], want, name, '')
                continue
            section, target = _word_target(elf, words[at], body, at, name, '')
            assert elf.names[section] == section_name, ('dlgtop4 mode binding section', name, hex(at),
                                                        elf.names[section], section_name)
            if kind == 'reads':
                _byte_reads(body, at, name, want, '')
                for offset, byte in want.items():
                    held = _byte_owner(elf, section, target + offset, name, at, '')
                    assert held == byte, ('dlgtop4 mode binding byte', name, hex(at), offset, held, byte)
                    storage[byte] = section_name
            else:
                assert _arm_literal_uses(body, at), ('dlgtop4 mode binding unused word', name, hex(at))
                _read_only_bytes(elf, section, target, kind, want, name, at, '')
        body, words = _function_words(helper, name)
        assert len(words) == len(spec['helper']), ('dlgtop4 mode binding helper words', name,
                                                   [words[at]['name'] for at in sorted(words)])
        for at, (kind, want) in zip(sorted(words), spec['helper']):
            if kind == 'external':
                _dlgtop_external_word(body, at, words[at], want, name, 'helper ')
                continue
            section, target = _word_target(helper, words[at], body, at, name, 'helper ')
            if kind == 'data' or kind == 'string':
                assert _arm_literal_uses(body, at), ('dlgtop4 mode binding helper unused word', name, hex(at))
                _read_only_bytes(helper, section, target, kind, want, name, at, 'helper ')
                continue
            direct = {0} if kind == 'flag' and want is not None else None
            held = {_byte_owner(helper, section, target + offset, name, at, 'helper ', untyped=kind == 'flag')
                    for offset in _byte_reads(body, at, name, direct, 'helper ')}
            if kind == 'symbol':
                assert held == {want} and helper.names[section] == storage.get(want), (
                    'dlgtop4 mode binding helper symbol', name, hex(at), sorted(held), helper.names[section],
                    want, storage.get(want))
            else:
                users = _word_users(helper, section, target)
                assert len(held) == 1 and (want is None or held == {want}) and helper.names[section] == '.bss' and (
                    users == [name]), ('dlgtop4 mode binding helper flag', name, hex(at), sorted(held), want, users)


def assemble_checked_renderer(assemble, routed_file, output, sections, ordinary_text, helper_text, mode=None,
                              gameover=None):
    """Publish the object only after successful assembly and dependency checks. gameover: the game-over unit's
    (extracted sections, pass text, assembler aliases) for check_gameover_relocations."""
    checked_object = output.with_name('utwindow.o')
    helper_file, helper_object = output.with_name('utwindowh.s'), output.with_name('utwindowh.o')
    try:
        rc = run(assemble + ['-x', 'assembler', '-c', str(routed_file), '-o', str(checked_object)])
        if rc == 0:
            callees = check_dlgtop_relocations(checked_object, sections, helper_text)
            if gameover is not None:
                go_sections, go_text, aliases = gameover
                check_gameover_relocations(checked_object, go_sections, go_text, ordinary_text, aliases)
            anchor_bindings = {}
            taken = check_dlgtop_functions(ordinary_text, helper_text, callees, mode, anchor_bindings=anchor_bindings)
            if taken or anchor_bindings:
                # Resolve both kinds of literal words in the helper pass as assembled from the text just compared.
                with open(helper_file, 'w', encoding='utf-8', newline='\n') as handle:
                    handle.write(helper_text)
                rc = run(assemble + ['-x', 'assembler', '-c', str(helper_file), '-o', str(helper_object)])
                assert rc == 0, ('dlgtop4 mode binding helper pass does not assemble', rc)
                check_dlgtop_mode_bindings(checked_object, helper_object, taken, anchor_bindings=anchor_bindings)
            checked_object.replace(output)
        return rc
    finally:
        for leftover in (checked_object, helper_file, helper_object):
            leftover.unlink(missing_ok=True)


PRESENT_SIGNATURE = 'static void present(CtrRenderer* r) {'


def logical_lines(source):
    """(number, text) of each line of ctr_renderer.c, numbered as the compiler numbers it (#line applied)."""
    number = 1
    for text in source.splitlines():
        directive = re.match(r'\s*#\s*line\b(.*)$', text)
        if directive:
            stated = re.fullmatch(r'\s+(\d+)\s*', directive[1])
            assert stated, ('A #line that names a file or is not a number', text)
            number = int(stated[1])
            continue
        yield number, text
        number += 1


def present_blit_lines(source):
    """The logical lines (#line applied) of present()'s blitApp calls in ctr_renderer.c: the final picture's source calls.

    A site in the assembly names its source call only by its .loc line, so each of these lines holds exactly one call and
    no other blitApp call in the file shares a logical line with one of them; otherwise this fails closed."""
    inside, final, other = False, [], set()
    for logical, text in logical_lines(source):
        if text.startswith(PRESENT_SIGNATURE):
            assert not final and not inside, ('present() defined twice', logical)
            inside = True
        calls = len(re.findall(r'\bblitApp\(', text.split('//', 1)[0]))
        if calls and not re.match(r'\s*static void blitApp\(', text):
            if inside:
                assert calls == 1, ('Two final picture calls on one line', logical)
                final.append(logical)
            else:
                other.add(logical)
        if inside and text == '}':
            inside = False
    assert final and not inside, ('present() and its final picture calls not found', final)
    assert len(set(final)) == len(final), ('Final picture calls share a logical line', final)
    assert not other & set(final), ('Another blitApp call shares a final picture line', sorted(other & set(final)))
    return frozenset(final)


BLIT_CALL = re.compile(r'^([ \t]+bl[ \t]+)blitApp(\(PLT\))?([ \t]*(?:@[^\n]*)?)$', re.M)
BLIT_BRANCH = re.compile(r'^[ \t]+b\w*(?:\.[nw])?[ \t]+blitApp(?:\.[\w.]+)?(?=[ \t(@]|$)', re.M)
LOC = re.compile(r'[ \t]*\.loc[ \t]+(\d+)[ \t]+(\d+)\b')
INSTRUCTION = re.compile(r'[ \t]+[a-z][\w.]*[ \t]')
TRANSFER = re.compile(r'[ \t]+(?:(?:bl?x?(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?)(?:\.[nw])?|pop\w*|ldm\w*)[ \t]')


def control_transfer(row):
    return TRANSFER.match(row) or (INSTRUCTION.match(row) and re.search(r'\bpc\b', row.split('@', 1)[0]))


def blit_location(text, start):
    # GCC's debug row is sticky, but it is not evidence for a second call beyond a prior control transfer.
    # Walk just the few rows before the operand instead of splitting the entire translation unit.
    end = start - 1
    while end >= 0:
        begin = text.rfind('\n', 0, end) + 1
        row = text[begin:end]
        if m := LOC.match(row):
            return m[1], int(m[2])
        if re.match(r'[A-Za-z_][\w.]*:$', row) or control_transfer(row):
            break
        end = begin - 1
    raise AssertionError(('Blitter branch without its own source location', text[start:text.find('\n', start)]))


def folded_site(text, body, line):
    """-Os commons two calls into one site: the call on `line` has no `bl blitApp` of its own. Proof that it still
    reaches a routed site: its arguments are emitted (a .loc of the line is in the body), and the first control transfer
    after its last .loc is a `bl blitApp`, falling through or after one unconditional `b` to a local label."""
    files, rows = renderer_files(text), body.splitlines()
    starts = [i for i, r in enumerate(rows)
              if (m := LOC.match(r)) and m[1] in files and int(m[2]) == line]
    assert starts, ('Final picture call missing, not commoned', line)
    start = starts[-1]
    # .loc can describe a zero-width view: require emitted setup before any other debug row or transfer.
    setup = next((row for row in rows[start + 1:] if LOC.match(row) or INSTRUCTION.match(row)), '')
    assert INSTRUCTION.match(setup) and not control_transfer(setup), ('Commoned call has no argument setup', line)

    def transfer(i):
        return next((j for j in range(i + 1, len(rows)) if control_transfer(rows[j])), None)

    at = transfer(start)
    jump = re.fullmatch(r'[ \t]+b[ \t]+(\.L\w+)[ \t]*', rows[at]) if at is not None else None
    if jump:
        target = [i for i, r in enumerate(rows) if r == jump[1] + ':']
        at = transfer(target[0]) if len(target) == 1 else None
    assert at is not None and BLIT_CALL.fullmatch(rows[at]), ('Final picture call commoned into no blitter call', line)
    return at


def blit_sites(text, body):
    """Report each direct blitter branch in the frame, refusing any non-rewritable target or missing provenance."""
    files = renderer_files(text)
    sites = []
    for branch in BLIT_BRANCH.finditer(body):
        assert BLIT_CALL.match(body, branch.start()), ('Final picture call not made by a plain bl to blitApp', branch[0])
        file, line = blit_location(body, branch.start())
        assert file in files, ('Final picture call without its ctr_renderer.c line', file, line)
        sites.append(line)
    return sites


def route(text, source, development=False, size_optimized=False):
    """Route present()'s final picture calls in the frame body present is compiled into. Every `bl blitApp` there must
    be one of present()'s source calls, by its .loc line, and every source call must have at least one: GCC may copy a
    call onto two paths (route both copies) but no call may be missing, foreign or hidden. Only -Os may common a call
    into another's site, each such call proved by folded_site."""
    name = 'CtrRenderer_endFrame.part.0'
    if development and not re.search(r'^' + re.escape(name) + ':$', text, re.M):
        # Freewins and unoptimized builds retain the public frame body.
        name = 'CtrRenderer_endFrame'
    if development and re.search(r'^present:$', text, re.M):
        # At -O0 present is not inlined. Its five source calls are the
        # application picture; presentBottom's magnifier remains separate.
        name = 'present'
    scopes = list(re.finditer(r'(?ms)^' + re.escape(name) + r':\r?\n.*?^\s*\.size\s+' +
                             re.escape(name) + r',\s*\.-' + re.escape(name) + r'\s*$', text))
    assert len(scopes) == 1, ('Unknown renderer frame body', len(scopes))
    scope = scopes[0]
    want, sites = present_blit_lines(source), blit_sites(text, scope[0])
    files = renderer_files(text)
    for before, after in ((0, scope.start()), (scope.end(), len(text))):
        for branch in BLIT_BRANCH.finditer(text, before, after):
            file, line = blit_location(text, branch.start())
            assert file not in files or line not in want, ('Final picture call outside the frame body', file, line)
    missing, foreign = sorted(want - set(sites)), sorted(set(sites) - want)
    if size_optimized:
        for line in missing:
            folded_site(text, scope[0], line)
        missing = []
    assert not missing and not foreign, ('Final picture calls differ from present()', dict(
        missing=missing, foreign=foreign, sites=sites))
    body, count = BLIT_CALL.subn(lambda m: m[1] + 'CtrUtWindow_blitApp' + (m[2] or '') + m[3], scope[0])
    assert count == len(sites)
    return text[:scope.start()] + body + text[scope.end():], count


def route_solid(text):
    scopes = list(re.finditer(r'(?ms)^emitQuad:\r?\n.*?^\s*\.size\s+emitQuad,\s*\.-emitQuad\s*$', text))
    assert len(scopes) == 1, ('Unknown emitQuad body', len(scopes))
    scope = scopes[0]
    body, count = re.subn(r'(?m)^([ \t]+bl[ \t]+)solidDrawIsNoop(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1]+'CtrDlgwhite_solidDrawIsNoop'+(m[2] or '')+m[3], scope[0])
    assert count == 1, ('Unknown emitQuad no-op calls', count)
    return text[:scope.start()]+body+text[scope.end():]


def route_dialogue(text, diagnostic=False):
    # dlgflash: the sole screens wrapper call; leave the helper's original call alone.
    symbol = '__wrap_CtrRenderer_yieldBottomScreen'
    scopes = list(re.finditer(r'(?ms)^' + symbol + r':\r?\n.*?^\s*\.size\s+' + symbol + r',\s*\.-' + symbol + r'\s*$', text))
    assert len(scopes) == 1, ('dlgflash yield scope', len(scopes))
    scope = scopes[0]
    routed, calls = re.subn(r'(?m)^([ \t]+bl[ \t]+)CtrScreens_yieldHook(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                           lambda m: m[1] + 'CtrDlgflash_yield' + (m[2] or '') + m[3], scope[0])
    assert calls == 1, ('dlgflash yield calls', calls)
    text = text[:scope.start()] + routed + text[scope.end():]
    if not diagnostic:
        return text
    # Optional test per-box diagnostic. Each wrapper delegates unchanged to the
    # original; scope/count checks forbid intercepting glyphs or helper calls.
    for symbol, old, new in (
        ('emitQuad', 'recordingSurface', 'CtrDlgflash_recordingSurface'),
        ('ctrDestroy', 'CtrDialogue_free', 'CtrDlgflash_free'),
    ):
        scopes = list(re.finditer(r'(?ms)^' + re.escape(symbol) + r':\r?\n.*?^\s*\.size\s+' +
                                 re.escape(symbol) + r',\s*\.-' + re.escape(symbol) + r'\s*$', text))
        assert len(scopes) == 1, ('dlgflash log scope', symbol, len(scopes))
        scope = scopes[0]
        call_pattern=r'(?m)^([ \t]+bl[ \t]+)' + re.escape(old) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        calls=list(re.finditer(call_pattern,scope[0]))
        if symbol == 'emitQuad':
            # GCC splits textured and white quads. Only the white branch,
            # after its no-op test, observes a box rectangle actually issued.
            solids=list(re.finditer(r'(?m)^\s+bl\s+CtrDlgwhite_solidDrawIsNoop(?:\(PLT\))?\s*$',scope[0]))
            assert len(calls)==2 and len(solids)==1,('dlgflash white branch',len(calls),len(solids))
            assert calls[0].start()<solids[0].start()<calls[1].start(), 'dlgflash white query order'
            call=calls[1]
        else:
            assert len(calls)==1,('dlgflash log call',symbol,len(calls))
            call=calls[0]
        routed=scope[0][:call.start()]+call[1]+new+(call[2] or '')+call[3]+scope[0][call.end():]
        text = text[:scope.start()] + routed + text[scope.end():]
    return text


def route_gameover_yield(text):
    # F1: dlgflash owns the live wrapper call on dv8u20. Route its terminal
    # layout operand, preserving S4's preceding lease return and refresh.
    symbol = 'CtrDlgflash_yield'
    scopes = list(re.finditer(r'(?ms)^' + symbol + r':\r?\n.*?^\s*\.size\s+' + symbol + r',\s*\.-' + symbol + r'\s*$', text))
    assert len(scopes) == 1, ('game-over dlgflash yield scope', len(scopes))
    scope = scopes[0]
    routed, count = re.subn(r'(?m)^([ \t]+bl[ \t]+)CtrLayout_yield8(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                            lambda m: m[1]+'CtrGameover_yield'+(m[2] or '')+m[3], scope[0])
    assert count == 1, ('game-over dlgflash yield calls', count)
    return text[:scope.start()]+routed+text[scope.end():]


def route_top_dialogue(text, development=False, display_target='CtrDimlight_setDisplay'):
    name = 'ctrDestroy'
    scopes = list(re.finditer(r'(?ms)^' + name + r':\r?\n.*?^\s*\.size\s+' + name + r',\s*\.-' + name + r'\s*$', text))
    assert len(scopes) == 1, ('S4 teardown scope', len(scopes))
    scope = scopes[0]
    body, calls = re.subn(r'(?m)^([ \t]+bl[ \t]+)CtrRenderer_releaseVideo(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1] + 'CtrDlgtop_destroy' + (m[2] or '') + m[3], scope[0])
    assert calls == 1, ('S4 teardown calls', calls)
    text = text[:scope.start()] + body + text[scope.end():]
    # A pre-Draw seam, after Step and before any game Draw, retains the
    # original viewport arguments/body and changes only this one call.
    name = 'ctrBeginFrame'
    scopes = list(re.finditer(r'(?ms)^' + name + r':\r?\n.*?^\s*\.size\s+' + name + r',\s*\.-' + name + r'\s*$', text))
    assert len(scopes) == 1, ('S4 pre-Draw scope', len(scopes))
    scope = scopes[0]
    body, calls = re.subn(r'(?m)^([ \t]+bl[ \t]+)setViewport(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1] + 'CtrDlgtop_viewport' + (m[2] or '') + m[3], scope[0])
    assert calls == 1, ('S4 pre-Draw viewport calls', calls)
    text = text[:scope.start()] + body + text[scope.end():]
    # Only final presentation calls, never presentBottom's own body or replay.
    name = 'present' if re.search(r'^present:$', text, re.M) else 'CtrRenderer_endFrame.part.0'
    if not re.search(r'^' + re.escape(name) + ':$', text, re.M): name = 'CtrRenderer_endFrame'
    scopes = list(re.finditer(r'(?ms)^' + re.escape(name) + r':\r?\n.*?^\s*\.size\s+' +
                             re.escape(name) + r',\s*\.-' + re.escape(name) + r'\s*$', text))
    assert len(scopes) == 1, ('S4 final frame scope', name, len(scopes))
    scope = scopes[0]
    body, calls = re.subn(r'(?m)^([ \t]+b(?:l)?[ \t]+)presentBottom(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1] + 'CtrDlgtop_present' + (m[2] or '') + m[3], scope[0])
    assert calls in (1, 2), ('S4 presentation calls', calls)
    text = text[:scope.start()] + body + text[scope.end():]
    name = '__wrap_CtrRenderer_setDisplay'
    scopes = list(re.finditer(r'(?ms)^' + name + r':\r?\n.*?^\s*\.size\s+' + name + r',\s*\.-' + name + r'\s*$', text))
    assert len(scopes) == 1, ('S4 display scope', len(scopes))
    scope = scopes[0]
    body, calls = re.subn(r'(?m)^([ \t]+bl[ \t]+)' + re.escape(display_target) +
                         r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                         lambda m: m[1] + 'CtrDlgtop_display' + (m[2] or '') + m[3], scope[0])
    # Release GCC duplicates this one source call across the below-game,
    # shared-backlight and ordinary-screen paths. Development/size builds
    # retain one common call. Every clone must enter the same adapter.
    expected = 1 if development else 3
    assert calls == expected, ('S4 display calls', calls, expected)
    return text[:scope.start()] + body + text[scope.end():]


def route_stock_fade(text, helper_text, timing=False, ordinary_text=None, original=False):
    """Retarget stock cover draw branches and the stock-only present seam."""
    present = 'present' if re.search(r'^present:$', text, re.M) else 'CtrRenderer_endFrame.part.0'
    if not re.search(r'^' + re.escape(present) + ':$', text, re.M):
        present = 'CtrRenderer_endFrame'
    routes = [
        ('ctrBeginFrame', 'CtrDlgtop_viewport', 'CtrStockFade_viewport', (1,)),
        # ctrDrawRectangle fills through g20origFillRect (FILL_RECT: the PC's raster), not
        # emitRect. Its one call is the routed branch; CtrStockFade_rectangle draws through g20origFillRect in turn.
        ('ctrDrawRectangle', 'g20origFillRect', 'CtrStockFade_rectangle', (1,)),
        (present, 'CtrDlgtop_present', 'CtrStockFade_present', (1, 2)),
        ('goDrawSprite', 'ctrDrawSprite', 'CtrStockFade_sprite', (1, 2) if timing else (1,)),
    ]
    if not timing:
        routes.append(('goDrawSprite', 'utkDrawSpriteBody', 'CtrStockFade_coarseSprite', (1,)))
    extra, sections = vine_extract.late_sections(helper_text, 'stockfade')
    assert sections == (['.text_stockfade', '.text_touchorig_stockfade'] if original else ['.text_stockfade']), sections
    if original:
        fade_routes = {'CtrStockFade_present': 'CtrTouchOriginal_fadePresent'}
        assert set(fade_routes.values()) <= asm_functions(extra).keys()
        routes = [(caller, old, fade_routes.get(new, new), expected) for caller, old, new, expected in routes]

    # Compare the compiler's untouched bodies. Other routes intentionally
    # replace operands in the ordinary pass before this route runs.
    ordinary = stock_fade_functions(ordinary_text if ordinary_text is not None else text)
    helper = stock_fade_functions(helper_text)
    retained = stock_fade_functions(extra)
    shared = set(branch_targets(extra)) - set(retained)
    clones = {name for name in shared if re.search(r'\.(?:part|isra|constprop)\.\d+$', name)}
    for name in sorted(shared & (ordinary.keys() | helper.keys())):
        assert name in ordinary and name in helper, ('stock fade callee not emitted in both passes', name)
        # The helper pass disables section anchors. Ordinary named functions
        # keep their ABI under that option, but an IPA clone has no such
        # contract, so compare the clone's instructions and literal pool.
        if name in clones:
            assert stock_fade_canonical(ordinary[name]) == stock_fade_canonical(helper[name]), (
                'stock fade pass mismatch', name)

    # GCC may narrow the native caller's AAPCS clobbers when its original
    # callee never leaves the TU. A separately compiled wrapper cannot use
    # that narrower contract.
    for name in sorted(({old for _, old, _, _ in routes} | clones) & ordinary.keys()):
        seen, todo = set(), [name]
        while todo:
            callee = todo.pop()
            if callee in seen:
                continue
            seen.add(callee)
            if callee not in ordinary:
                break
            todo.extend(branch_targets(ordinary[callee]))
        else:
            raise AssertionError(('stock fade native callee does not reach an external function', name))

    for caller, old, new, expected in routes:
        body = smo_body(text, caller)
        assert body is not None, ('stock fade caller', caller)
        pattern = rf'(?m)^([ \t]+b(?:l)?[ \t]+){re.escape(old)}(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        routed, count = re.subn(pattern, lambda m: m[1] + new + (m[2] or '') + m[3], body[0])
        assert count in expected, ('stock fade call census', caller, old, count)
        text = text[:body.start()] + routed + text[body.end():]
    return text + '\n' + extra.replace('.LFlowery_', '.LStockFade_')


def stock_fade_functions(text):
    """Read GCC function bodies in one pass, including partial-inlining clones."""
    starts, bodies = {}, {}
    markers = r'(?m)^([A-Za-z_][\w.]*):\r?$|^[ \t]*\.size[ \t]+([A-Za-z_][\w.]*),[ \t]*\.-\2[ \t]*\r?$'
    for marker in re.finditer(markers, text):
        if name := marker[1]:
            assert name not in starts, ('duplicate assembly label', name)
            starts[name] = marker.end() + 1
        else:
            name = marker[2]
            assert name in starts and name not in bodies, ('unexpected function extent', name)
            bodies[name] = text[starts[name]:marker.start()]
    return bodies


def stock_fade_canonical(body):
    """Normalize debug directives, local labels and GCC's log-once pool names."""
    body = re.sub(r'(?m)^[ \t]*\.(?:loc|cfi_\w+)\b[^\n]*\n', '', body)
    # The no-anchor pass names these one-byte LOG_ONCE flags in its pool.
    # Keep the identity of repeated references and leave all other operands exact.
    logged = {}
    body = re.sub(r'(?m)^([ \t]*\.word[ \t]+)logged_\.([0-9]+)(?=[ \t]*(?:@[^\n]*)?$)',
                  lambda m: f'{m[1]}logged_.<{logged.setdefault(m[2], len(logged))}>', body)
    return fuse_canonical(f'\t.section .text_stockfade,"ax"\n{body}', '.text_stockfade')


def run(command):
    return subprocess.run(command, stdin=subprocess.DEVNULL, timeout=14400).returncode


def route_gameover_setup(text):
    """One call in real beginFrame; readback before it stays untouched."""
    name = 'CtrRenderer_beginFrame'
    scopes = list(re.finditer(r'(?ms)^'+name+r':\r?\n.*?^\s*\.size\s+'+name+
                             r',\s*\.-'+name+r'\s*$', text))
    assert len(scopes)==1, ('Game-over begin scope',len(scopes))
    scope = scopes[0]
    changed,count = re.subn(r'(?m)^([ \t]+bl[ \t]+)configureScreens(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                           lambda m:m[1]+'CtrGameover_configure'+(m[2] or '')+m[3],scope[0])
    assert count==1, ('Game-over begin setup calls',count)
    return text[:scope.start()]+changed+text[scope.end():]


def route_gameover_frame_end(text, frame_end='C3D_FrameEnd', frame_ending='CtrPacer_frameEnding'):
    """Retarget only the presenting frame end, preserving bottompaint and ballast."""
    scopes = [m for m in re.finditer(r'(?ms)^(CtrRenderer_endFrame(?:\.part\.0)?):\r?\n'
                                    r'(.*?)^\s*\.size\s+\1,\s*\.-\1\s*$', text)
              if frame_ending in m[2]]
    assert len(scopes) == 1, ('Game-over renderer end scope', len(scopes))
    scope = scopes[0]
    body = scope[2]

    def call(name):
        return r'(?m)^([ \t]+bl[ \t]+)' + re.escape(name) + r'(?:\(PLT\))?([ \t]*(?:@[^\n]*)?)$'

    bounds = [list(re.finditer(call(name), body)) for name in (frame_ending, 'CtrPacer_frameEnded')]
    assert all(len(matches) == 1 for matches in bounds), ('Game-over present scope', bounds)
    first, last = (matches[0].start() for matches in bounds)
    assert first < last
    changed, count = re.subn(call(frame_end),
                             lambda m: m[0].replace(frame_end, 'CtrGameover_frameEnd', 1), body[first:last])
    assert count == 1, ('Game-over presenting frame-end call', frame_end, count)
    return text[:scope.start(2)+first] + changed + text[scope.start(2)+last:]


def route_gameover_split(text, timing=False, composer=False):
    """Retarget viewport, stock present and title draw operands; composer builds also observe the filled rectangle.

    The rectangle entry forwards every draw to the stock raster (via the ordinary stock fade entry for other actors).
    Every caller keeps its instructions; only the branch targets change.
    """
    present = 'present' if re.search(r'^present:$', text, re.M) else 'CtrRenderer_endFrame.part.0'
    if not re.search(r'^' + re.escape(present) + ':$', text, re.M):
        present = 'CtrRenderer_endFrame'
    routes = [
        ('ctrBeginFrame', 'CtrStockFade_viewport', 'CtrGameover_viewport', (1,)),
        (present, 'CtrTouchOriginal_fadePresent', 'CtrGameover_present', (1, 2)),
        ('goDrawSprite', 'CtrStockFade_sprite', 'CtrGameover_titleSprite', (1, 2) if timing else (1,)),
    ]
    if not timing:
        routes.append(('goDrawSprite', 'CtrStockFade_coarseSprite', 'CtrGameover_titleCoarse', (1,)))
    if composer:
        routes.append(('ctrDrawRectangle', 'CtrStockFade_rectangle', 'CtrGameover_rectangle', (1,)))
    defined = asm_functions(text).keys()
    for caller, old, new, expected in routes:
        assert new in defined, ('Split Game Over entry not in the assembly', new)
        body = smo_body(text, caller)
        assert body is not None, ('Split Game Over caller', caller)
        pattern = rf'(?m)^([ \t]+b(?:l)?[ \t]+){re.escape(old)}(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        routed, count = re.subn(pattern, lambda m: m[1] + new + (m[2] or '') + m[3], body[0])
        assert count in expected, ('Split Game Over call census', caller, old, count)
        text = text[:body.start()] + routed + text[body.end():]
    return text


# ctr_gameoverscreen.inc's CtrGameover_fuseSprite takes utkDrawSprite's place in the alpha stubs' target
# table (slot 25; the stub, its alpha adaptation and abqCore are unchanged). It branches to these four, reads these
# words, and nothing else. Each name must be defined exactly once, in its own section: the renderer's in the ordinary
# pass, go in the game-over unit's retained storage. A mismatch fails the build rather than picking another recipe.
# Operands are checked whole: a branch names one entry or one of the fold's labels exactly (no
# addend), each pool word is exactly one claimed name, each once (no addend, compound or number), and every other
# instruction names no symbol except a load from one of the fold's own pools at a word offset inside it.
# First, though, the fold's whole section must be one of the recipes listed below,
# instruction for instruction (fuse_canonical: comments, whitespace runs, local label spelling, and local labels
# nothing in the section names, only). Any other assembly fails the build as "NOT fused"; a new compiler output
# needs its recipe checked and added here. A -g build's fold carries GCC's debug view labels
# (.LVL, .LFB, .LBB, ...), named only from the debug sections. They are dropped like comments, so the release, dev and
# New builds read as the listed recipes. The recipes leave out the fold's one unreferenced label (the pool's
# skip label); every instruction, operand, referenced label and pool word is kept.
FUSE_RECIPES = {'57e67a9228c1812db18fab8b68f5a72a69040a847ee6c175e9d16f166ce0af0d': 'plain',  # release Old, dev Old, New
                '1bba55ae4119b7e5e926e567c9fb5e7baa6eb76c1d7a2c913ed4a339d2a941b7': 'probe'}  # the counter probe twin
# Old gate 80: the same 119 canonical lines, only cmp r5, #109 -> #79.
# The two compiler output digests below bind the equivalence check.
FUSE_OLD_GATE80 = 'bf152faf02e3b24bdf203ae5a625a79053f10f97f49195a1beeb855599903910'
FUSE_RECIPES[FUSE_OLD_GATE80] = 'plain'
# gosplit (plain only): the fold's game-over test reading GO_ACTIVE | GO_SPLITA. Each is its
# model's listed recipe with only line 13 changed, and r3, r3, #1 -> #1073741825 on the loaded go.flags (119 lines).
# Old: recipe bf152faf with that line, from the retained Old release unit's gos2.s; Old only.
# New: recipe 57e67a92 with that line, from the retained New release unit's gos2.s; New only.
FUSE_OLD_SPLITA = '649a4699bb2a83f399c7944b6cf16934843a675e81a2488306bc3e466c6f80bc'
FUSE_NEW_SPLITA = 'c9bc7ca8a1d07a096ac14061397e7bca9bf282460f6a39b0c08510e87c40f616'
FUSE_RECIPES[FUSE_OLD_SPLITA] = 'plain'
FUSE_RECIPES[FUSE_NEW_SPLITA] = 'plain'
FUSE_OLD_ONLY = (FUSE_OLD_GATE80, FUSE_OLD_SPLITA)
# The counter probe twin (asgprobe; lab builds only) with the same test: the probe recipe 1bba55ae with only line 13
# changed, and r3, r3, #1 -> #1073741825 (135 lines). From the Old lab probe twin's gos2.s; the
# probe fold has no gate 80 line, so like 1bba55ae it is bound to no model.
FUSE_PROBE_SPLITA = '4f83e4827a8f3fb76c05f727071824f1f7461c383d819f949a326f0fda556a4f'
FUSE_RECIPES[FUSE_PROBE_SPLITA] = 'probe'
FUSE = 'CtrGameover_fuseSprite'
FUSE_SLOT = 25
FUSE_BRANCHES = {'utkDrawSprite': ('.text.late.utkill',), 'utkDrawSpriteBody': ('.text.late.utkill',),
                 'ctrDrawSprite': ('.text.ctrDrawSprite', '.text'), 'aslFineSprite': ('.text_asgorelong',)}
FUSE_DATA = {'asgRun': '.bss.late.asgdraw', 'utaGateFrame': '.bss.late.utasgore',
             'utaGateCalls': '.bss.late.utasgore', 'utaGateOn': '.bss.late.utasgore'}
FUSE_PROBE = {'utaOff': '.bss.late.utasgore', 'utaGateProbe': '.bss.late.utasgore', 'utaWhy': '.bss.late.utasgore'}
FUSE_OWN = {'go': '.bss_gameoverscreen'}
FUSE_OPERANDS = re.compile(r'^(?:r\d+|sp|lr|pc|ip|fp|sl|sb|lsl|lsr|asr|ror|rrx)$')


def fuse_expected(command):
    """The builds that compile the fold (ctr_gameoverscreen.inc's own condition): not timing, not a forced split."""
    forced = [a for a in command if a.startswith('-DASG_FORCE_SPLIT')]
    assert all(a in ('-DASG_FORCE_SPLIT=0', '-DASG_FORCE_SPLIT=1', '-DASG_FORCE_SPLIT=2', '-DASG_FORCE_SPLIT=3')
               for a in forced), ('Unknown forced split define', forced)
    return '-DCTRPORT_RENDER_TIMING' not in command and all(a == '-DASG_FORCE_SPLIT=0' for a in forced)


def label_sections(text):
    """Every label's definition sections, in order (GCC's section directives, as vine_extract follows them)."""
    found, section, stack = {}, '.text', []
    for line in text.splitlines():
        directive = re.match(r'\s*\.(pushsection|section)\s+([^,\s]+)', line)
        if directive:
            if directive[1] == 'pushsection':
                stack.append(section)
            section = directive[2]
            continue
        if re.match(r'\s*\.popsection\b', line):
            section = stack.pop()
            continue
        plain = re.match(r'\s*\.(text|data|bss)\s*(?:@.*)?$', line)
        if plain:
            section = '.' + plain[1]
            continue
        label = re.match(r'([A-Za-z_][\w.]*):', line)
        if label:
            found.setdefault(label[1], []).append(section)
    return found


# The fold's section is ctr_place.h's UT_COLD_TEXT(asgfuse), per model: the AAC text
# slot on UNDERTALE Old, an appended late section on New. FUSE_SECTION is the listed recipes' spelling; fuse_canonical
# reads the build's own section and writes it with that spelling, so one recipe covers both models.
FUSE_SECTION = '.text_asgfuse'
FUSE_SECTIONS = {'-DCTRPORT_TARGET_O3DS': '.aacout.text.asgfuse', '-DCTRPORT_TARGET_N3DS': FUSE_SECTION}


def fuse_section(command):
    """The fold's section for this build's model (exactly one model define)."""
    models = [a for a in command if a in FUSE_SECTIONS]
    assert len(models) == 1, ('F1u: one model define', models)
    return FUSE_SECTIONS[models[0]]


def fuse_canonical(go_extra, section=FUSE_SECTION):
    """The fold's section (its section lines and body) as one text: comments dropped, each whitespace run one space,
    a local label definition that no line of the helper names dropped, the other local labels renamed .LF0, .LF1,
    ... in order of first use, the section named FUSE_SECTION. Instructions, operands, pool order and alignment stay.
    "No line of the helper" is every retained section, not just the fold's: a .word in
    .rodata_gameoverscreen that names a fold label pins that label's place as surely as a branch in the fold does.
    The helper is late_sections' output: no .debug_* sections, no .loc lines, so GCC's -g view labels stay unnamed.
    The reference search reads the raw lines, comments and all ('.ascii "@"' then '.word .LX' on
    one line hides the .word from an '@' split). A label named only in a comment is kept: fails closed."""
    out, selected, names = [], False, {}
    for line in go_extra.splitlines():
        directive = re.match(r'\s*\.(pushsection|section)\s+([^,\s]+)', line)
        if directive:
            selected = directive[2] == section
            if selected:
                line = line[:directive.start(2)] + FUSE_SECTION + line[directive.end(2):]
        elif re.match(r'\s*\.(?:popsection|text|data|bss)\b', line):
            selected = False
        if selected:
            s = ' '.join(line.split('@', 1)[0].split())
            if s:
                out.append(s)
    label, local = r'\.L[\w.]+:', r'(?<![\w.])\.L[\w.]+'
    every = (line.strip() for line in go_extra.splitlines())
    named = {m for s in every if not re.fullmatch(label, s) for m in re.findall(local, s)}
    out = [s for s in out if not (re.fullmatch(label, s) and s[:-1] not in named)]
    out = [re.sub(local, lambda m: names.setdefault(m[0], '.LF%d' % len(names)), s) for s in out]
    return '\n'.join(out) + '\n'


def route_fuse(text, go_extra, expected, probe, section=FUSE_SECTION):
    """Check the fold's every operand and binding, then point abqTargets' slot 25 at it. Returns (text, receipt)."""
    defined = FUSE in label_sections(go_extra)
    named = [s for s in FUSE_SECTIONS.values() if re.search(r'(?<![\w.])' + re.escape(s) + r'(?![\w.])', go_extra)]
    if not expected:
        assert not defined and not named, 'Fold present where its build excludes it'
        return text, dict(fused=False)
    assert defined, 'Fold missing from the game-over pass'
    assert named == [section], ('F1u: the fold is in this model\'s section only', section, named)
    recipe = hashlib.sha256(fuse_canonical(go_extra, section).encode()).hexdigest()
    assert FUSE_RECIPES.get(recipe) == ('probe' if probe else 'plain'), \
        ('F1u NOT fused: the fold assembly is not a reviewed recipe; review it and add it to FUSE_RECIPES', recipe)
    assert recipe not in FUSE_OLD_ONLY or section == FUSE_SECTIONS['-DCTRPORT_TARGET_O3DS'], \
        'F1u NOT fused: Old-only gate 80 recipe in another model'
    assert recipe != FUSE_NEW_SPLITA or section == FUSE_SECTIONS['-DCTRPORT_TARGET_N3DS'], \
        'F1u NOT fused: New-only Split A recipe in another model'
    # The fold's own section, as extracted.
    body, selected = [], False
    for line in go_extra.splitlines():
        directive = re.match(r'\s*\.(pushsection|section)\s+([^,\s]+)', line)
        if directive:
            selected = directive[2] == section
            continue
        if re.match(r'\s*\.(?:popsection|text|data|bss)\b', line):
            selected = False
            continue
        if selected:
            body.append(line.split('@', 1)[0].rstrip())
    labels = [m[1] for line in body for m in [re.match(r'([\w.]+):$', line.strip())] if m]
    assert [n for n in labels if not n.startswith('.L')] == [FUSE], ('Fold section labels', labels)
    local = set(n for n in labels if n.startswith('.L'))
    assert len(local) == len(labels) - 1, ('Fold label twice', labels)
    # Each literal pool: a fold label and the .word lines right after it (their count bounds a load's offset).
    pools, current = {}, None
    for line in body:
        s = line.strip()
        if re.fullmatch(r'\.L[\w.]+:', s):
            current = s[:-1]
            pools[current] = 0
        elif current is not None and re.match(r'\.(?:word|4byte|long)\s', s):
            pools[current] += 1
        elif s and not re.match(r'\.(?:p2)?align\s', s):
            current = None
    data = dict(FUSE_DATA, **(FUSE_PROBE if probe else {}), **FUSE_OWN)
    branches, words = [], []
    for line in body:
        s = line.strip()
        if not s or re.fullmatch(r'[\w.]+:', s):
            continue
        parts = s.split(None, 1)
        op, rest = parts[0], parts[1].strip() if len(parts) > 1 else ''
        if op.startswith('.'):
            if op in ('.word', '.4byte', '.long'):
                # The whole expression is one claimed name: no addend, no compound, no number, no other symbol.
                assert rest in data, ('Fold data word', s)
                words.append(rest)
            else:
                exact = {'.global': FUSE, '.type': FUSE + ', %function', '.size': FUSE + ', .-' + FUSE,
                         '.syntax': 'unified', '.arm': '', '.code': '32'}
                assert (op in exact and rest == exact[op]) or (op in ('.align', '.p2align') and re.fullmatch(r'\d', rest)) \
                    or (op == '.fpu' and re.fullmatch(r'[\w-]+', rest)), ('Fold directive', s)
            continue
        if re.fullmatch(r'bl?(?:eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?', op):
            # The whole operand: one of the fold's own labels, or one of the four entries by its exact name.
            assert rest in local or rest in FUSE_BRANCHES, ('Fold branch operand', s)
            if rest in FUSE_BRANCHES:
                branches.append(rest)
            continue
        # Any other instruction: registers, shifts and immediates, or a load from one of the fold's pools at a word
        # offset inside it. Nothing else may name a symbol.
        def pool_ref(m):
            offset = int(m[2] or '+0')
            assert pools.get(m[1], 0) > 0 and offset % 4 == 0 and 0 <= offset < 4 * pools[m[1]], ('Fold pool load', s)
            return ' '
        plain = re.sub(r'(?<![\w.])(\.L[\w.]+)(\+\d+)?(?![\w.+\-*/])', pool_ref, rest)
        names = [n for n in re.findall(r'(?<![\w#])\.?[A-Za-z_][\w.]*', plain) if not FUSE_OPERANDS.match(n)]
        assert not names and '=' not in plain, ('Fold instruction names a symbol', s)
    assert set(branches) == set(FUSE_BRANCHES), ('Fold branch targets', sorted(set(branches)))
    assert sorted(words) == sorted(data), ('Fold data words, each exactly once', sorted(words))
    ordinary, own = label_sections(text), label_sections(go_extra)
    for name, sections in FUSE_BRANCHES.items():
        assert len(ordinary.get(name, [])) == 1 and ordinary[name][0] in sections and name not in own, ('Fold branch', name)
    for name, section in data.items():
        where = (own if name in FUSE_OWN else ordinary).get(name, [])
        other = (ordinary if name in FUSE_OWN else own).get(name, [])
        assert where == [section] and not other, ('Fold data binding', name, where, other)
    # abqTargets' slot 25, the only utkDrawSprite word anywhere.
    assert ordinary.get('abqTargets') == ['.rodata.late.alphabyte'], ('Alpha stub targets', ordinary.get('abqTargets'))
    table = re.search(r'(?m)^abqTargets:\n((?:\t\.word\t[\w.]+\n)+)', text)
    assert table, 'Alpha stub target table shape'
    targets = table[1].splitlines()
    assert len(targets) > FUSE_SLOT and targets[FUSE_SLOT] == '\t.word\tutkDrawSprite', ('Slot 25', targets[FUSE_SLOT:FUSE_SLOT + 1])
    assert len(re.findall(r'(?m)^\t\.word\tutkDrawSprite$', text)) == 1, 'utkDrawSprite word outside slot 25'
    assert not re.search(r'(?<![\w.])' + FUSE + r'(?![\w.])', text), 'Fold already named in the ordinary pass'
    targets[FUSE_SLOT] = '\t.word\t' + FUSE
    text = text[:table.start(1)] + '\n'.join(targets) + '\n' + text[table.end(1):]
    return text, dict(fused=True, slot=FUSE_SLOT, recipe=FUSE_RECIPES[recipe] + ' ' + recipe, branches=sorted(set(branches)),
                      words=sorted(set(words)))


def route_lcd(text):
    """Apply dimlight only after this adapter's existing picture-call edits."""
    path = Path(__file__).resolve().parents[1] / 'buildcache/dimlight_compile.py'
    spec = importlib.util.spec_from_file_location('dimlight_compile', path)
    adapter = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(adapter)
    return adapter.route(text, 'ctr_renderer.c')


# smoothold: ctrDrawSprite's asgBegin/asgEnd, drawTextImpl's smartLinearBegin/smartLinearEnd and
# addHoldDraw's asgHoldDraw become calls of the wrappers at ctr_renderer.c's end (compiled only in the helper pass,
# CTRPORT_SMOOTHOLD_HELPER), so copy sprites and text join held runs. Only the five operands change: the C calls stay,
# since calling the wrappers in C changed GCC's choices across the file (smartLinearEnd split, drawTowerStrips past
# its oomport slot).
SMO_ROUTES = (('ctrDrawSprite', 'asgBegin', 'CtrRenderer_smoSpriteBegin'),
              ('ctrDrawSprite', 'asgEnd', 'CtrRenderer_smoSpriteEnd'),
              ('drawTextImpl', 'smartLinearBegin', 'CtrRenderer_smoTextBegin'),
              ('drawTextImpl', 'smartLinearEnd', 'CtrRenderer_smoTextEnd'),
              ('addHoldDraw', 'asgHoldDraw', 'CtrRenderer_smoHoldDraw'))
SMO_STATE = 'smoothold_state'
# The table's words, in order: every function the wrappers call. The first five are the routed callees (each must
# reach an external function, so its callers already assume a full AAPCS call); the wrappers only call through the
# words, so any function may follow.
SMO_WORDS = ('asgBegin', 'asgEnd', 'smartLinearBegin', 'smartLinearEnd', 'asgHoldDraw', 'prophecyBatches',
             'recordingSurface', 'flushBatch')
SMO_ROUTED = tuple(old for _, old, _ in SMO_ROUTES)
# Data the wrappers read by name (besides the table): defined once by the ordinary pass where named, or external.
SMO_DATA = {'bsGpu': '.data_battlesplit', 'asgRun': '.bss.late.asgdraw'}
SMO_EXTERN = ('__C3D_Context',)
SMO_HOMES = {'asgBegin': '.text.late.asgdraw', 'asgEnd': '.text.late.asgdraw', 'asgHoldDraw': '.text.late.asgdraw',
             'smartLinearBegin': '.text.smartLinearBegin', 'smartLinearEnd': '.text.smartLinearEnd',
             'prophecyBatches': '.text.prophecyBatches', 'recordingSurface': '.text.recordingSurface',
             'flushBatch': '.text.flushBatch', **SMO_DATA}


def smo_body(text, name):
    scopes = list(re.finditer(r'(?ms)^' + re.escape(name) + r':\r?\n.*?^\s*\.size\s+' + re.escape(name) +
                              r',\s*\.-' + re.escape(name) + r'\s*$', text))
    return scopes[0] if len(scopes) == 1 else None


def smo_reaches_external(text, root):
    """Whether root, through direct calls inside this assembly, reaches a function this assembly doesn't define. Then
    GCC's IPA facts about root (-fipa-ra's clobbers, modref) are the full AAPCS ones, as for any unknown function, so a
    caller compiled against root may call a plain AAPCS function in its place."""
    seen, todo = set(), [root]
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        body = smo_body(text, name)
        if body is None:
            return True
        todo += re.findall(r'(?m)^\s*bl?(?:eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?\s+([A-Za-z_][\w.]*)'
                           r'(?:\(PLT\))?\s*(?:@[^\n]*)?$', body[0])
    return False


def route_smoothold(text, extra):
    """Check the helper's wrappers (names, sections, every symbol they name) and the ordinary pass's callees and data,
    then retarget the five call operands. Returns (text, receipt); the caller appends extra."""
    ordinary, own = label_sections(text), label_sections(extra)
    globals_ = sorted(n for n in own if not n.startswith('.L'))
    wrappers = sorted({new for _, _, new in SMO_ROUTES})
    assert globals_ == sorted(wrappers + [SMO_STATE]), ('smoothold helper labels', globals_)
    assert all(own[n] == ['.text_smoothold'] for n in wrappers) and own[SMO_STATE] == ['.data_smoothold'], \
        ('smoothold helper sections', {n: own[n] for n in globals_})
    for name in globals_:
        assert name not in ordinary, ('smoothold name already in the ordinary pass', name)
    for name, home in SMO_HOMES.items():
        assert ordinary.get(name) == [home], ('smoothold callee or datum', name, ordinary.get(name))
        assert not re.search(r'(?m)^' + re.escape(name) + r'\.(?:constprop|isra|part)\.', text), ('Clone', name)
    for name in SMO_EXTERN:
        assert name not in ordinary and name not in own, ('smoothold external defined here', name)
    for name in SMO_ROUTED:
        assert smo_reaches_external(text, name), ('smoothold callee with IPA facts of its own', name)
    # The table: the words in order, then the two flag bytes (zero, and padding), nothing else.
    table = re.search(r'(?ms)^' + SMO_STATE + r':\n(.*?)(?=^\s*\.(?:size|section|text|data|bss|global|type|align)\b|\Z)',
                      extra)
    assert table, 'smoothold table'
    rows = [' '.join(l.split('@', 1)[0].split()) for l in table[1].splitlines()]
    rows = [r for r in rows if r]
    n = len(SMO_WORDS)
    assert rows[:n] == ['.word ' + w for w in SMO_WORDS] and rows[n:] in (['.byte 0', '.byte 0', '.space 2'], ['.space 4']), \
        ('smoothold table words', rows)
    # Every other line: directives of its own, local labels, and instructions naming no symbol but its own pool words
    # (the table, SMO_DATA, SMO_EXTERN) and its own local labels. No direct branch out.
    local = set(re.findall(r'(?m)^(\.L[\w.]+):', extra))
    names_ok = set(own) | set(SMO_DATA) | set(SMO_EXTERN)
    for line in extra.splitlines():
        s = ' '.join(line.split('@', 1)[0].split())
        if not s or re.fullmatch(r'[\w.]+:', s):
            continue
        op, _, rest = s.partition(' ')
        if op in ('.word', '.4byte', '.long'):
            assert rest in names_ok or rest in SMO_WORDS or re.fullmatch(r'-?[0-9]+', rest), ('smoothold word', s)
            continue
        if op.startswith('.'):
            continue
        if re.fullmatch(r'bl?(?:eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?', op):
            assert rest in local, ('smoothold direct branch', s)
            continue
        plain = re.sub(r'(?<![\w.])\.L[\w.]+(?:\+\d+)?', lambda m: ' ' if m[0].split('+')[0] in local else m[0], rest)
        names = [n for n in re.findall(r'(?<![\w#])\.?[A-Za-z_][\w.]*', plain) if not FUSE_OPERANDS.match(n)]
        assert not names and '=' not in plain, ('smoothold instruction names a symbol', s)
    edits, witnesses = [], []
    for caller, old, new in SMO_ROUTES:
        body = smo_body(text, caller)
        assert body is not None, ('smoothold caller', caller)
        sites = list(re.finditer(r'(?m)^[ \t]+bl?(?:eq|ne|cs|cc|hs|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?[ \t]+(?P<t>'
                                 + re.escape(old) + r')(?:\(PLT\))?[ \t]*(?:@[^\n]*)?$', body[0]))
        assert len(sites) == 1, ('smoothold call sites', caller, old, len(sites))
        edits.append((body.start() + sites[0].start('t'), body.start() + sites[0].end('t'), old, new))
        witnesses.append(dict(caller=caller, old=old, new=new))
    result = text
    for start, end, old, new in sorted(edits, reverse=True):
        assert result[start:end] == old
        result = result[:start] + new + result[end:]
    restored, shift = result, 0
    for start, end, old, new in sorted(edits):
        at = start + shift
        assert restored[at:at + len(new)] == new
        restored = restored[:at] + old + restored[at + len(new):]
    assert restored == text, 'smoothold: non-operand assembly change'
    return result, dict(routes=witnesses, words=list(SMO_WORDS))


# smartcompact A: E1's and E2's call operands. Each of these calls goes to a late
# function with the callee's arguments that makes the same call unless it would change nothing (z_smartcompact.c's E1;
# ctr_renderer.c's helper-only CtrSmartcompact_outside, E2). Only the operand changes, so every instruction of the
# ordinary pass keeps its place. The callers' register allocation assumed the old callee's clobbers: the two texture
# calls are external, and quadOutsideView.part.0 reaches an external function (depthDisparity's roundf), so GCC's IPA
# register allocation gave every caller the full AAPCS clobber set, as for the new callees.
# asl's cull (aslFineDraw, Asgore's embers) goes to E2 as well. aslFineDraw is compiled only where
# the asl fold is (fuse_expected: no render timing, no forced split), so route_smartcompact takes asl=False elsewhere
# and then requires that it is absent.
SMARTCOMPACT_SITES = {
    'emitPageTiles': {'CtrTextures_ensureTilesBut': 2, 'CtrTextures_ensureTiles': 1},
    'smartEmitAveraged': {'CtrTextures_ensureTiles': 1},
    'emitPageRegion': {'quadOutsideView.part.0': 2},
    'ctrDrawSpritePartColor': {'quadOutsideView.part.0': 1},
    'aslFineDraw': {'quadOutsideView.part.0': 1},
}
SMARTCOMPACT_ASL = 'aslFineDraw'
SMARTCOMPACT_TARGETS = {'CtrTextures_ensureTilesBut': 'CtrSmartcompact_ensureTilesBut',
                        'CtrTextures_ensureTiles': 'CtrSmartcompact_ensureTiles',
                        'quadOutsideView.part.0': 'CtrSmartcompact_outside'}
# The helper's appended code may name only these symbols besides its own labels (asm-name calls into the ordinary pass).
SMARTCOMPACT_HELPER_NAMES = {'quadOutsideView.part.0', 'depthDisparity'}
SMARTCOMPACT_OFF = ('-DCTRPORT_RENDER_TIMING',)


def smartcompact_on(command):
    """The unit is wired into optimized UNDERTALE builds without render timing (whose call graph differs)."""
    return any(a in ('-O2', '-O3') for a in command) and not any(a in command for a in SMARTCOMPACT_OFF)


_FUNCTION = re.compile(r'(?ms)^([A-Za-z_][\w.]*):\r?\n(.*?)^\s*\.size\s+\1,\s*\.-\1\s*$')
_FUNCTION_LABEL = re.compile(r'(?m)^([A-Za-z_][\w.]*):\r?\n')
_FUNCTION_SIZE = re.compile(r'(?m)^\s*\.size\s+([A-Za-z_][\w.]*),\s*\.-\1\s*$')


def asm_functions(text):
    """Function label -> its body (label line to .size line), for every sized function."""
    # The same matches as _FUNCTION.finditer(text): a match starts only on a label line, and never on one whose label
    # no `.size L, .-L` line names, so those lines are skipped instead of scanned to the end of the text (that scan,
    # once per object label, cost the renderer chain over 300 s on 20 MB of assembly).
    sized = set(_FUNCTION_SIZE.findall(text))
    out, end = {}, 0
    for label in _FUNCTION_LABEL.finditer(text):
        if label.start() < end or label[1] not in sized:
            continue
        m = _FUNCTION.match(text, label.start())
        if m:
            assert m[1] not in out, ('duplicate function body', m[1])
            out[m[1]] = m
            end = m.end()
    return out


def branch_targets(body):
    return re.findall(r'(?m)^[ \t]+(?:bl|blx|b)(?:' + vine_extract.CONDITION + r')?[ \t]+([A-Za-z_][\w.]*)(?:\(PLT\))?[ \t]*(?:@[^\n]*)?$', body)


def route_smartcompact(text, helper_text, asl=True):
    before = text
    funcs = asm_functions(text)
    if not asl:
        assert SMARTCOMPACT_ASL not in funcs, ('smartcompact: asl compiled where fuse_expected says not', SMARTCOMPACT_ASL)
    # quadOutsideView.part.0 must reach an undefined (external) function, so its callers assume full clobbers.
    assert 'quadOutsideView.part.0' in funcs and 'depthDisparity' in funcs, 'smartcompact: quadOutsideView.part.0 or depthDisparity missing'
    seen, todo, external = set(), ['quadOutsideView.part.0'], []
    while todo:
        f = todo.pop()
        if f in seen:
            continue
        seen.add(f)
        for t in branch_targets(funcs[f][0]):
            if t.startswith('.L'):
                continue
            (todo.append(t) if t in funcs else external.append(t))
    assert external, ('smartcompact: quadOutsideView.part.0 reaches no external function', sorted(seen))
    for name in ('CtrSmartcompact_ensureTiles', 'CtrSmartcompact_ensureTilesBut', 'CtrSmartcompact_outside'):
        assert not re.search(r'(?m)^' + re.escape(name) + r':', text), ('smartcompact: already defined', name)
    counts = {}
    edits = []
    for caller, want in SMARTCOMPACT_SITES.items():
        if caller == SMARTCOMPACT_ASL and not asl:
            continue
        assert caller in funcs, ('smartcompact: caller missing', caller)
        m = funcs[caller]
        body = m[0]
        for old, n in want.items():
            pattern = r'(?m)^([ \t]+bl[ \t]+)' + re.escape(old) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
            got = len(re.findall(pattern, body))
            # No other branch form names the callee in this caller (a tail call would be a different shape).
            other = sum(1 for t in branch_targets(body) if t == old) - got
            assert (got, other) == (n, 0), ('smartcompact: call census', caller, old, got, other, n)
            body = re.sub(pattern, lambda k: k[1] + SMARTCOMPACT_TARGETS[old] + (k[2] or '') + k[3], body)
            counts[caller + ':' + old] = got
        edits.append((m.start(), m.end(), body))
    for start, end, body in sorted(edits, reverse=True):
        text = text[:start] + body + text[end:]
    # Exact inverse: undoing the operand edits gives the text back.
    undo = text
    for old, new in SMARTCOMPACT_TARGETS.items():
        undo = re.sub(r'(?m)^([ \t]+bl[ \t]+)' + re.escape(new) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$', lambda k: k[1] + old + (k[2] or '') + k[3], undo)
    assert undo == before, 'smartcompact: operand edits are not an exact inverse'
    extra, sections = vine_extract.late_sections(helper_text, 'smartcompact')
    extra = extra.replace('.LFlowery_', '.LSmartcompact_').replace('FloweryLocal_', 'SmartcompactLocal_')
    labels = set(re.findall(r'(?m)^([A-Za-z_][\w.]*):', extra))
    assert labels == {'CtrSmartcompact_outside'}, ('smartcompact: helper definitions', sorted(labels))
    assert sections == ['.text_smartcompact'], ('smartcompact: helper sections', sections)
    names = set()
    for line in extra.splitlines():
        code = line.split('@', 1)[0]
        if re.match(r'\s*\.(?:global|type|size|section|pushsection|popsection|align|p2align|balign|syntax|arm|thumb|fpu|code)\b', code):
            continue
        names.update(n for n in re.findall(r'(?<![\w.])([A-Za-z_][\w.]*)', code.split(None, 1)[1] if len(code.split(None, 1)) > 1 else '')
                     if not n.startswith('.L'))
    regs = re.compile(r'^(?:r\d+|ip|sp|lr|pc|fp|sl|[sdq]\d+|apsr_nzcv|fpscr|lsl|lsr|asr|ror|rrx)$', re.I)
    names = {n for n in names if not regs.match(n)} - labels
    assert names <= SMARTCOMPACT_HELPER_NAMES, ('smartcompact: helper names', sorted(names - SMARTCOMPACT_HELPER_NAMES))
    assert 'quadOutsideView.part.0' in names, 'smartcompact: helper must fall back to quadOutsideView.part.0'
    receipt = dict(sites=counts, part_reaches=sorted(set(external)), helper=sorted(names),
                   original_sha256=hashlib.sha256(before.encode()).hexdigest())
    return text + '\n' + extra, receipt


# The named check "ipa facts". A caller was compiled against what GCC knew of its callee: registers
# (-fipa-ra), memory (modref) and results (pure-const). A rerouted call operand is exact only where those facts allow
# the new callee. The ordinary pass's own dumps say what they were (the dump options change no code: the assembly is
# the same with and without them). Two cases, each failing closed:
# - a callee in another translation unit (ipa_external): no -flto, no label here, the cgraph node in the pure-const
#   dump is external and not available with no function flags (no attribute on its declaration), no pure-const
#   verdict names it, it has no modref summary, and every call of it is an unavailable target to modref;
# - a callee compiled here (ipa_compiled): a hard-float build (a local function's calls use the same AAPCS-VFP as any
#   other), it reaches an external function (so -fipa-ra gives its callers the full AAPCS clobbers), its propagated
#   modref summary loads and stores every base, with side effects, nondeterministic, global memory read and written
#   and no Try dse, its parameter flags allow what the new callee does itself with each parameter (read through it,
#   write through it, keep it), and no pure-const verdict names it.
IPA_DUMPS = ('sa.mr', 'sa.pc')  # next to the object (short names: the object path's Windows limit)
IPA_FORBIDS = dict(read=('no_direct_read', 'no_indirect_read'), write=('no_direct_clobber', 'no_indirect_clobber'),
                   keep=('no_direct_escape', 'no_indirect_escape'))
IPA_SUMMARY = ('loads:', 'stores:', 'Side effects', 'Nondeterministic', 'Global memory read', 'Global memory written')


def ipa_dump_files(output):
    """The dump files next to the object, removed first, and the options that write them."""
    files = [output.with_name(name) for name in IPA_DUMPS]
    for f in files:
        f.unlink(missing_ok=True)
    return files, ['-fdump-ipa-modref=' + str(files[0]), '-fdump-ipa-pure-const=' + str(files[1])]


def ipa_verdicts(pure_const_text, name):
    return re.findall(r'(?m)^Function found [^:\n]*: ' + re.escape(name) + r'/\d+$', pure_const_text)


def ipa_external(ipa, text, name):
    """ipa = (command, modref_text, pure_const_text). Raises unless GCC knew nothing of name but its declaration."""
    command, modref_text, pure_const_text = ipa
    assert not any(a.startswith('-flto') for a in command), ('ipa facts: LTO', name)
    assert not re.search(r'(?m)^' + re.escape(name) + r':', text), ('ipa facts: compiled here', name)
    nodes = re.findall(r'(?m)^' + re.escape(name) + r'/\d+ \(' + re.escape(name) + r'\)\n((?:  [^\n]*\n)*)', pure_const_text)
    assert nodes, ('ipa facts: no cgraph node', name)
    for node in nodes:
        lines = [l.strip() for l in node.splitlines()]
        visibility = [l for l in lines if l.startswith('Visibility:')]
        assert 'Type: function' in lines and len(visibility) == 1 and 'external' in visibility[0].split(), ('ipa facts: not external', name, lines)
        assert 'Availability: not_available' in lines and 'Function flags:' in lines, ('ipa facts: available or flagged', name, lines)
    assert not ipa_verdicts(pure_const_text, name), ('ipa facts: pure-const verdict', name)
    assert not re.search(r'(?m)^(?:Propagated )?modref for ' + re.escape(name) + r'/', modref_text), ('ipa facts: modref summary', name)
    calls = re.findall(r'(?m)^[ \t]*Call to ' + re.escape(name) + r'/\d+\n[ \t]*([^\n]*)', modref_text)
    assert calls and all(c == 'Call target interposable or not available' for c in calls), ('ipa facts: modref call', name, sorted(set(calls)))
    return dict(kind='external', name=name, cgraph_nodes=len(nodes), modref_calls=len(calls))


def ipa_compiled(ipa, text, name, access):
    """ipa = (command, modref_text, pure_const_text); access = dict(read=, write=, keep=) parameter indices the new
    callee itself reads through, writes through or keeps. Raises unless name's facts allow that."""
    command, modref_text, pure_const_text = ipa
    assert '-mfloat-abi=hard' in command, ('ipa facts: not hard-float', name)
    assert re.search(r'(?m)^' + re.escape(name) + r':', text), ('ipa facts: not compiled here', name)
    assert smo_reaches_external(text, name), ('ipa facts: reaches no external function', name)
    blocks = re.findall(r'(?ms)^Propagated modref for ' + re.escape(name) + r'/\d+\n(.*?)(?=^\S|\n\n)', modref_text)
    assert len(blocks) == 1, ('ipa facts: modref summaries of', name, len(blocks))
    lines = [l.strip() for l in blocks[0].splitlines() if l.strip()]
    for need in IPA_SUMMARY:
        assert need in lines, ('ipa facts: summary lacks', name, need, lines)
    assert lines[lines.index('loads:') + 1] == 'Every base' and lines[lines.index('stores:') + 1] == 'Every base', (
        'ipa facts: not every base', name, lines)
    flags = {}
    for l in lines:
        m = re.fullmatch(r'parm (\d+) flags: (.*)', l)
        if m:
            flags[int(m[1])] = set(m[2].split())
        else:
            assert l in IPA_SUMMARY + ('Every base',), ('ipa facts: unknown summary line', name, l)
    for kind, parms in access.items():
        for p in parms:
            bad = flags.get(p, set()) & set(IPA_FORBIDS[kind])
            assert not bad, ('ipa facts: the new callee would', kind, 'parm', p, 'of', name, sorted(bad))
    assert not ipa_verdicts(pure_const_text, name), ('ipa facts: pure-const verdict', name, ipa_verdicts(pure_const_text, name))
    return dict(kind='compiled', name=name, modref=lines)


def late_unit(helper_text, key, local, before):
    """A helper-only unit's appended text (vine_extract key), its local labels renamed, GCC's trailing `.weak NAME`
    lines dropped where the ordinary pass declares the same; returns (extra, labels, sections, names)."""
    extra, sections = vine_extract.late_sections(helper_text, key)
    extra = extra.replace('.LFlowery_', '.L' + local + '_').replace('FloweryLocal_', local + 'Local_')
    # GCC writes a weak declaration's `.weak NAME` at the file's end, after the last section switch, so it comes with
    # the helper's text (drawpath builds: ctr_place_piece.h's CtrPlace_emitter). The ordinary pass has the same
    # directive: it is dropped here; a weak name the ordinary pass does not declare is refused.
    kept = []
    for line in extra.split('\n'):
        weak = re.fullmatch(r'\s*\.weak\s+([A-Za-z_][\w.]*)\s*', line)
        if weak is None:
            kept.append(line)
            continue
        assert re.search(r'(?m)^\s*\.weak\s+' + re.escape(weak[1]) + r'\s*$', before), (key + ': helper weak name', weak[1])
    extra = '\n'.join(kept)
    labels = set(re.findall(r'(?m)^([A-Za-z_][\w.]*):', extra))
    names = set()
    for line in extra.splitlines():
        code = line.split('@', 1)[0]
        if re.match(r'\s*\.(?:global|type|size|section|pushsection|popsection|align|p2align|balign|syntax|arm|thumb|fpu|code|ascii|asciz|string)\b', code):
            continue
        parts = code.split(None, 1)
        names.update(n for n in re.findall(r'(?<![\w.])([A-Za-z_][\w.]*)', parts[1] if len(parts) > 1 else '') if not n.startswith('.L'))
    regs = re.compile(r'^(?:r\d+|ip|sp|lr|pc|fp|sl|[sdq]\d+|apsr_nzcv|fpscr|lsl|lsr|asr|ror|rrx)$', re.I)
    names = {n for n in names if not regs.match(n)} - labels
    return extra, labels, sections, names


def route_textship(text, helper_text):
    extra, labels, sections, _ = late_unit(helper_text, 'textship', 'Textship', text)
    assert 'CtrSmoothWriter_draw' in labels, 'Missing Smooth writer draw entry'
    target = 'CtrSmoothWriter_destroyTextures'
    if target not in labels:
        assert sections == ['.text_textship'], sections
        return text + '\n' + extra, 0
    assert sections == ['.bss.textship_late', '.rodata_textship', '.text_textship'], sections
    assert smo_body(text, 'smartNoteGate.constprop.0') is not None, 'Missing four-corner Smart gate'
    chain = smo_body(text, 'CtrTextures_chainContentionDestroy')
    if chain is None:
        chain = smo_body(text, '__wrap_CtrTextures_destroy')
    assert chain is not None, 'Missing texture contention teardown'
    downstream = {'CtrSeam_destroy', '__real_CtrTextures_destroy'}
    targets = downstream.intersection(branch_targets(chain[0]))
    assert len(targets) == 1, ('Unknown texture teardown target', targets)
    old = targets.pop()
    assert downstream.intersection(branch_targets(smo_body(extra, target)[0])) == {old}, 'Texture teardown chain changed'
    pattern = rf'(?m)^([ \t]+b[ \t]+){re.escape(old)}(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
    body, count = re.subn(pattern, lambda m: m[1] + target + (m[2] or '') + m[3], chain[0])
    assert count in (1, 2) and branch_targets(chain[0]).count(old) == count, ('Texture teardown branches', count)
    return text[:chain.start()] + body + text[chain.end():] + '\n' + extra, count


def reroute(text, funcs, sites, targets, unit):
    """Retarget each caller's `bl OLD` operands (an exact census, no other branch form naming OLD in the caller), then
    check the exact inverse. Returns (text, counts)."""
    counts, edits = {}, []
    for caller, want in sites.items():
        assert caller in funcs, (unit + ': caller missing', caller)
        m = funcs[caller]
        body = m[0]
        assert set(branch_targets(body)).isdisjoint(targets.values()), (unit + ': caller already routed', caller)
        for old, n in want.items():
            pattern = r'(?m)^([ \t]+bl[ \t]+)' + re.escape(old) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
            got = len(re.findall(pattern, body))
            other = sum(1 for t in branch_targets(body) if t == old) - got
            assert (got, other) == (n, 0), (unit + ': call census', caller, old, got, other, n)
            body = re.sub(pattern, lambda k: k[1] + targets[old] + (k[2] or '') + k[3], body)
            counts[caller + ':' + old] = got
        undo = body
        for old in want:
            new = targets[old]
            undo = re.sub(r'(?m)^([ \t]+bl[ \t]+)' + re.escape(new) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                          lambda k: k[1] + old + (k[2] or '') + k[3], undo)
        assert undo == m[0], (unit + ': operand edits are not an exact inverse', caller)
        edits.append((m.start(), m.end(), body))
    for start, end, body in sorted(edits, reverse=True):
        text = text[:start] + body + text[end:]
    return text, counts


def route_original_bottom_backlight(text):
    """Retarget light only: stock owners, dialogue visibility, and dirty setup."""
    stock, owner = 'applyBottomBacklight', 'CtrGameover_bottomBacklight'
    setup, reset = 'CtrGameover_configure', 'CtrGameover_speechConfigure'
    visibility = 'CtrGameover_speechVisibility'
    funcs = asm_functions(text)
    assert {stock, owner, setup, reset, visibility} <= funcs.keys(), 'Original Bottom backlight definitions missing'
    # The original driver reaches external LCD functions. Its callers already use the full call ABI.
    assert smo_reaches_external(text, stock), 'Original Bottom backlight stock body has no external call'
    assert smo_reaches_external(text, setup), 'Original setup body has no external call'
    sites = {'CtrRenderer_bsBegun': {stock: 1}, 'CtrRenderer_presentOriginalPad': {stock: 1},
             'CtrRenderer_beginFrame': {setup: 1}}
    text, counts = reroute(text, funcs, sites, {stock: owner, setup: reset}, 'Original Bottom backlight')
    # The two dialogue visibility calls inline into presentBottom in the release recipe.
    sites = ({'dlgSetShown': {stock: 1}, 'presentBottom': {stock: 0}} if 'dlgSetShown' in funcs
             else {'presentBottom': {stock: 2}})
    text, dialogue = reroute(text, asm_functions(text), sites, {stock: visibility}, 'Dialogue visibility backlight')
    return text, counts | dialogue


# seam L3: seamTiles' ensure calls skipped where they would change nothing
# (ctr_renderer.c's helper-only CtrSeamavg_ensureTilesBut). Only the operand of that one call changes, so every
# instruction of the ordinary pass keeps its place. seamTiles was compiled against an external callee (another
# object's function, which GCC knows only by its declaration: the full AAPCS clobbers, any memory read or written, no
# result); the named check ipa_external requires that it still is one, and the new callee is an AAPCS function that
# only reads the cache and page it is given, then makes the same call or none. The design's one-reservation half is
# left out: in a measured frame it gathered quads that then mostly went back to the per-quad loop. A two-camera
# build also compiles the body's camera form (seamTilesCamera), whose own call is routed the same way,
# so every route of seamDraw's makes the call the shipped Old form makes.
SEAMAVG_SITES = {'seamTiles': {'CtrTextures_ensureTilesBut': 1}}
SEAMAVG_CAMERA_SITES = {'seamTilesCamera': {'CtrTextures_ensureTilesBut': 1}}
SEAMAVG_TARGETS = {'CtrTextures_ensureTilesBut': 'CtrSeamavg_ensureTilesBut'}
SEAMAVG_DEFINITIONS = {'CtrSeamavg_ensureTilesBut'}
SEAMAVG_EXTERNAL = {'CtrTextures_ensureTilesBut'}  # the helper names nothing else


def seamavg_on(command):
    """Wired into optimized UNDERTALE builds without render timing (smartcompact's set: their call graph is checked)."""
    return smartcompact_on(command)


def route_seamavg(text, helper_text, ipa):
    """Check the old callee (ipa facts) and the helper, then retarget the call operand. Returns (text, receipt)."""
    before = text
    funcs = asm_functions(text)
    facts = []
    for old, new in SEAMAVG_TARGETS.items():
        assert old not in funcs, ('seamavg: old callee compiled here', old)
        facts.append(ipa_external(ipa, text, old))
        assert not re.search(r'(?m)^' + re.escape(new) + r':', text), ('seamavg: already defined', new)
    camera = '-DCTRPORT_TWOCAM' in ipa[0]
    assert ('seamTilesCamera' in funcs) == camera, ('seamavg: camera form compiled', 'seamTilesCamera' in funcs, 'two-camera build', camera)
    sites = {**SEAMAVG_SITES, **SEAMAVG_CAMERA_SITES} if camera else SEAMAVG_SITES
    text, counts = reroute(text, funcs, sites, SEAMAVG_TARGETS, 'seamavg')
    extra, labels, sections, names = late_unit(helper_text, 'seamavg', 'Seamavg', before)
    assert labels == SEAMAVG_DEFINITIONS, ('seamavg: helper definitions', sorted(labels ^ SEAMAVG_DEFINITIONS))
    assert sections == ['.text_seamavg'], ('seamavg: helper sections', sections)
    assert names == SEAMAVG_EXTERNAL, ('seamavg: helper names', sorted(names ^ SEAMAVG_EXTERNAL))
    receipt = dict(sites=counts, helper=sorted(names), ipa=facts, original_sha256=hashlib.sha256(before.encode()).hexdigest())
    return text + '\n' + extra, receipt


# L2, the gate only: emitPageRegionVisible's one call of thinruleAveraged goes to the
# helper-only CtrSmartgate_thinruleAveraged (ctr_renderer.c). It refuses a quad whose corners are not axis-aligned,
# as smartEmitAveraged and thinruleSharp both do having written nothing, and otherwise branches to thinruleAveraged
# with the registers and stack it was given (a tail branch: nothing after it is the gate's). In a drawpath build it
# refuses only where CtrDrawpath_smartQuiet (noipa) says smartPart would not count. Old models only, so New compiles
# none of it. thinruleAveraged is compiled here, so the named check is ipa_compiled with what the gate itself does
# with its parameters (r 0, page 1, the source floats 2-5, px 6, py 7, c 8): it reads px and py, and in a drawpath
# build passes r to CtrDrawpath_smartQuiet (kept, read); it writes nothing through any of them.
SMARTGATE_SITES = {'emitPageRegionVisible': {'thinruleAveraged': 1}}
SMARTGATE_TARGETS = {'thinruleAveraged': 'CtrSmartgate_thinruleAveraged'}
SMARTGATE_DEFINITIONS = {'CtrSmartgate_thinruleAveraged'}
SMARTGATE_TAIL = 'thinruleAveraged'  # named by the gate only in tail branches
SMARTGATE_QUIET = 'CtrDrawpath_smartQuiet'  # drawpath builds only, called by bl
SMARTGATE_ACCESS = dict(read={6, 7}, write=set(), keep=set())
SMARTGATE_ACCESS_DRAWPATH = dict(read={0, 6, 7}, write=set(), keep={0})


def smartgate_on(command):
    """Optimized UNDERTALE Old builds without render timing (smartcompact's set, on the Old models)."""
    return smartcompact_on(command) and '-DCTRPORT_TARGET_O3DS' in command


def route_smartgate(text, helper_text, ipa, drawpath):
    """Check thinruleAveraged (ipa facts) and the gate, then retarget the call operand. Returns (text, receipt)."""
    before = text
    funcs = asm_functions(text)
    old, new = SMARTGATE_TAIL, SMARTGATE_TARGETS[SMARTGATE_TAIL]
    assert old in funcs, ('smartgate: old callee not compiled here', old)
    facts = [ipa_compiled(ipa, text, old, SMARTGATE_ACCESS_DRAWPATH if drawpath else SMARTGATE_ACCESS)]
    assert not re.search(r'(?m)^' + re.escape(new) + r':', text), ('smartgate: already defined', new)
    if drawpath:
        assert SMARTGATE_QUIET in funcs, ('smartgate: drawpath build without', SMARTGATE_QUIET)
    else:
        assert SMARTGATE_QUIET not in funcs, ('smartgate: not a drawpath build but', SMARTGATE_QUIET)
    text, counts = reroute(text, funcs, SMARTGATE_SITES, SMARTGATE_TARGETS, 'smartgate')
    extra, labels, sections, names = late_unit(helper_text, 'smartgate', 'Smartgate', before)
    assert labels == SMARTGATE_DEFINITIONS, ('smartgate: helper definitions', sorted(labels ^ SMARTGATE_DEFINITIONS))
    assert sections == ['.text_smartgate'], ('smartgate: helper sections', sections)
    want = {old} | ({SMARTGATE_QUIET} if drawpath else set())
    assert names == want, ('smartgate: helper names', sorted(names ^ want))
    tails = 0
    for line in extra.splitlines():
        code = line.split('@', 1)[0].rstrip()
        if re.search(r'(?<![\w.])' + re.escape(old) + r'(?![\w.])', code):
            assert re.fullmatch(r'[ \t]+b(?:' + vine_extract.CONDITION + r')?[ \t]+' + re.escape(old), code), ('smartgate: not a tail branch', code)
            tails += 1
        if re.search(r'(?<![\w.])' + re.escape(SMARTGATE_QUIET) + r'(?![\w.])', code):
            assert re.fullmatch(r'[ \t]+bl[ \t]+' + re.escape(SMARTGATE_QUIET), code), ('smartgate: quiet test not a call', code)
        # The gate writes no memory but its own frame (push, vpush, sp-relative spills).
        store = re.match(r'[ \t]+(v?st[rm][\w.]*)[ \t]+(.*)$', code)
        if store:
            assert re.search(r'\[sp\b', store[2]) or re.match(r'sp!', store[2]), ('smartgate: a store', code)
    assert tails >= 1, 'smartgate: no tail branch to thinruleAveraged'
    receipt = dict(sites=counts, helper=sorted(names), tail_branches=tails, ipa=facts,
                   original_sha256=hashlib.sha256(before.encode()).hexdigest())
    return text + '\n' + extra, receipt


# Two-camera tiles: emitPageTiles is warm text, so a two-camera build compiles it with the camera-off
# tile test (ctr_renderer.c's EPT_TILE_CULL) and only its tile loop's emitQuad call goes to CtrDrawpath_twocamTileQuad
# (ctr_drawpath_twocam.inc, the two-camera area's), which drops a tile quad the cameras' set cannot show as
# CTR_TILE_CULL did, then makes the loop's emitQuad call. The one-tile page's emitQuad call keeps its callee. The two
# calls are told apart by their source line (the .loc before each; twocam_tile_lines reads it from the source), an exact
# census. emitQuad is compiled here, so the named check is ipa_compiled with what the new callee itself does with its
# parameters (r 0, tex 1, px 2, py 3, the coordinates 4-7, c 8): it reads r, px and py, writes and keeps nothing; the
# rest is emitQuad's own call. The new callee is checked as compiled: in the two-camera area, calling only emitQuad and
# quadOutsideView, and storing only into its own stack (twocam_frame_stores: each store's bytes by its sp offset).
TWOCAM_TILES_CALLER = 'emitPageTiles'
TWOCAM_TILES_TARGETS = {'emitQuad': 'CtrDrawpath_twocamTileQuad'}
TWOCAM_TILES_CALLEES = {'emitQuad', 'quadOutsideView', 'quadOutsideView.part.0'}
TWOCAM_TILES_ACCESS = dict(read={0, 2, 3}, write=set(), keep=set())


def twocam_tiles_on(command):
    """Every two-camera build: CTRPORT_TWOCAM needs CTRPORT_DRAWPATH (CMake), whose tile test this is."""
    return '-DCTRPORT_TWOCAM' in command and '-DCTRPORT_DRAWPATH' in command


_TC_STORE = re.compile(r'(v?st[rm][\w.]*|push|vpush[\w.]*)$')
_TC_SIZE = {'str': 4, 'strh': 2, 'strb': 1, 'strd': 8, 'vstr.32': 4, 'vstr.64': 8}
_TC_CALL_CLOBBERS = {'r0', 'r1', 'r2', 'r3', 'ip', 'lr'}
_TC_COND = r'(?:eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le|al)?'
_TC_BRANCH = re.compile(r'(?:b|bx|bl|blx)' + _TC_COND)
_TC_CALL = re.compile(r'(?:bl|blx)' + _TC_COND)
_TC_READS = re.compile(r'(?:cmp|cmn|tst|teq)' + _TC_COND)
# The instructions whose one written core register is their first operand (a load's base too, with writeback). Any
# other instruction (bfi, umull, ldm, ldrd, vmov to core registers, ...) ends the load of every core register it names.
_TC_ONE_DEST = re.compile(r'(?:and|eor|sub|rsb|add|adc|sbc|rsc|orr|mov|mvn|bic|mul|mla|lsl|lsr|asr|ror|movw|movt|clz|'
                          r'uxtb|uxth|sxtb|sxth|ldr|ldrb|ldrh|ldrsb|ldrsh)s?' + _TC_COND)
_TC_CORE = r'\b(r\d+|ip|lr|fp|sl)\b'


def anchor_objects(text, anchor):
    """A section anchor's zero-filled block (`.set ANCHOR,. + 0` in a %nobits section, then `.align`, `.space` and the
    objects' `.size`/labels): {offset: (name, size)} up to the next section or anchor."""
    m = re.search(r'(?m)^\s*\.set\s+' + re.escape(anchor) + r',\s*\. \+ 0\s*$', text)
    assert m, ('twocam: anchor not set', anchor)
    section = re.findall(r'(?m)^\s*\.section\s+[^\n]*', text[:m.start()])[-1]
    assert '%nobits' in section, ('twocam: anchor not in a zero-filled section', anchor, section)
    offset, sizes, objects = 0, {}, {}
    for line in text[m.end():].splitlines():
        code = line.split('@', 1)[0].strip()
        if not code:
            continue
        if re.match(r'\.(section|text|data|bss)\b', code) or re.match(r'\.set\s+\.LANCHOR', code):
            break
        if (size := re.fullmatch(r'\.size\s+([A-Za-z_][\w.]*),\s*(\d+)', code)):
            sizes[size[1]] = int(size[2])
        elif (space := re.fullmatch(r'\.space\s+(\d+)', code)):
            offset += int(space[1])
        elif (align := re.fullmatch(r'\.align\s+(\d+)', code)):
            offset = -(-offset // (1 << int(align[1]))) * (1 << int(align[1]))
        elif (label := re.fullmatch(r'([A-Za-z_][\w.]*):', code)):
            assert label[1] in sizes, ('twocam: anchored object without its size', label[1])
            objects[offset] = (label[1], sizes[label[1]])
        else:
            assert re.match(r'\.(type|global|local|weak|hidden)\b', code), ('twocam: anchor block line', anchor, code)
    return objects


def _tc_regs(operands):
    return [r.strip() for r in operands.strip()[1:-1].split(',')]


def _tc_depths(body_code, push, vpushed, size, saved):
    """The stack depth below the entry sp at each entry of body_code (the code after the push and vpush), along every
    path from the first one (listing order is not the order the code runs in).
    Returns (depth by index, error by index, frame-op indexes, whether a path falls off the end).

    Depths: 0 clear, core (the push's registers), saved (core and the vpush's), body (saved and `sub sp, sp, #S`). The
    frame ops move between them: sub (saved to body), add (body to saved), the vpush's restore (saved to core), and a
    pop of exactly the push's registers (core to clear), or with pc for lr (core: the path returns). bx lr and a branch
    to a symbol (a tail call) return, at depth 0 only; a call or a write to lr needs lr saved by the push and that save
    still in force on the path (depth not 0: after the pop lr is the caller's again). A branch to a local label goes
    to that label (a .L<n> branch target, inside the function), and on when conditional. Every path into an entry must
    arrive at one depth. Anything else that changes pc fails closed: a conditional return, bx through another register,
    a call to a local label, a pc load or computation. Errors are kept at their entry: the caller reports the first by
    listing order, so a fault later checks find earlier keeps its message."""
    core = 4 * len(push) if push else 0
    body = saved + size
    labels = {c[:-1]: i for i, c in enumerate(body_code) if c.endswith(':')}
    depth, errors, frame_ops, work, fell = {}, {}, set(), [], []

    def reach(i, d):
        if i == len(body_code):
            fell.append(d)
        elif i not in depth:
            depth[i] = d
            work.append(i)
        elif depth[i] != d:
            errors.setdefault(i, ('twocam: paths join with different frames', body_code[i], depth[i], d))

    def go(i, d, label=None, fall=True):
        """Successors of entry i at depth d: the label's entry, then the next entry when fall."""
        if label is not None:
            reach(labels[label], d)
        if fall:
            reach(i + 1, d)

    reach(0, saved)
    while work:
        i = work.pop()
        c, d = body_code[i], depth[i]
        if c.endswith(':'):
            go(i, d)
            continue
        op, operands = (c.split(None, 1) + [''])[:2]
        stop, lr_saved = None, push is not None and 'lr' in push and d != 0
        if size and re.fullmatch(rf'sub\s+sp,\s*sp,\s*#{size}', c):
            stop = d != saved and 'twocam: a second frame'
            frame_ops.add(i)
            stop or go(i, body)
        elif size and re.fullmatch(rf'add\s+sp,\s*sp,\s*#{size}', c):
            stop = d != body and 'twocam: frame released twice'
            frame_ops.add(i)
            stop or go(i, saved)
        elif vpushed is not None and (re.fullmatch(r'vldm\s+sp!,\s*\{' + re.escape(vpushed) + r'\}', c)
                                      or re.fullmatch(r'vpop(?:\.\d+)?\s+\{' + re.escape(vpushed) + r'\}', c)):
            stop = d != saved and 'twocam: a restore outside an epilogue'
            frame_ops.add(i)
            stop or go(i, core)
        elif op == 'pop':
            regs = _tc_regs(operands)
            returns = push is not None and 'lr' in push and regs == ['pc' if r == 'lr' else r for r in push]
            stop = ('twocam: a pop outside an epilogue' if push is None or d != core else
                    None if regs == push or returns else 'twocam: a pop not of the push')
            frame_ops.add(i)
            stop or go(i, 0, fall=not returns)
        elif _TC_CALL.fullmatch(op):
            stop = ('twocam: a call without lr saved' if not lr_saved else
                    'twocam: unsupported control flow' if operands.startswith('.L') else None)
            stop or go(i, d)
        elif _TC_BRANCH.fullmatch(op):
            cond = op[2:] if op.startswith('bx') else op[1:]
            local = re.fullmatch(r'\.L\d+', operands)
            if local and operands in labels:
                go(i, d, operands, fall=cond not in ('', 'al'))
            elif op == 'bx' and operands == 'lr' or op.startswith('b') and not op.startswith('bx') and re.fullmatch(
                    r'[A-Za-z_][\w.]*', operands) and not operands.startswith('.L'):
                stop = d != 0 and 'twocam: a return with the frame in force'
                frame_ops.add(i)
                stop or go(i, d, fall=cond not in ('', 'al'))
            else:
                stop = 'twocam: unsupported control flow'
        elif re.match(r'pc\b', operands) or re.search(r'\{[^}]*\bpc\b', operands):
            stop = 'twocam: unsupported control flow'
        elif (not lr_saved and not _TC_STORE.match(op) and not _TC_READS.fullmatch(op)
              and (re.match(r'lr\b', operands) or re.search(r'\{[^}]*\blr\b', operands))):
            stop = 'twocam: lr written without its save'
        else:
            go(i, d)
        if stop:
            errors.setdefault(i, (stop, c, d))
    return depth, errors, frame_ops, fell


def twocam_frame_stores(body, text='', globals_=None):
    """Every store of a two-camera function, as compiled. Returns (stack stores, global stores).

    Its frame: a push first (no code before it), at most one vpush right after it, at most one `sub sp, sp, #S` with S
    at least the `frame =` GCC reports (S also holds the outgoing arguments and their alignment), and sp changed nowhere
    else but in an epilogue (`add sp, sp, #S`, a vldm sp! of the vpush's registers, a pop of the push's registers, its
    return or tail call), each at its depth on every path that reaches it (_tc_depths: control flow, not listing order).
    A function with no push may have no frame, no stack store and no call. A stack store has base sp and no writeback,
    falls while the body frame is in force on every path to it, and lands in that frame: its own [0, S) or its own
    incoming stack arguments [S + saved, S + saved + args) (AAPCS: the callee's). Any other store is a global store only
    where globals_ names it: `strb` through a register the same block loaded with a literal word (no label or call in
    between that ends the load; every branch target is a label), the word `NAME` or a section anchor whose zero-filled
    block holds a 1-byte object NAME at the store's offset, and NAME a key of globals_; the counts by name must equal
    globals_. Stack stores: [(instruction, first byte, end, 'local' or 'argument')]; global stores: {name: count}."""
    head = re.search(r'(?m)^\s*@ args = (\d+), pretend = 0, frame = (\d+)$', body)
    assert head, 'twocam: function without its frame line'
    args, frame = int(head[1]), int(head[2])
    lines = [l.split('@', 1)[0].strip() for l in body.splitlines()[1:]]
    pools, label = {}, None
    for c in lines:
        if re.fullmatch(r'\.L\w+:', c):
            label = c[:-1]
            pools.setdefault(label, [])
        elif label and (word := re.fullmatch(r'\.word\s+(\S+)', c)):
            pools[label].append(word[1])
        elif c and not c.startswith('.align'):
            label = None
    code = [c for c in lines if c and not (c.startswith('.') and not c.endswith(':'))]
    first = next(c for c in code if not c.endswith(':'))
    framed = any(re.match(r'(push|vpush|sub\s+sp\b)', c) for c in code)
    push = re.fullmatch(r'push\s+\{([^}]*)\}', first)
    assert push or not framed, ('twocam: function does not open with its push', first)
    pushed = _tc_regs(push[0][push[0].index('{'):]) if push else None
    saved = 4 * len(pushed) if push else 0
    subs = [int(s) for s in re.findall(r'(?m)^sub\s+sp,\s*sp,\s*#(\d+)$', '\n'.join(code))]
    assert len(subs) <= 1, ('twocam: more than one frame', subs)
    assert frame == 0 or subs, ('twocam: a frame with no sub', frame)
    size = subs[0] if subs else 0
    assert size >= frame, ('twocam: frame smaller than GCC reports', size, frame)
    vpushed = None
    stores, found, known = [], {}, {}
    body_code = code[code.index(first) + 1:] if push else code
    if push and body_code and body_code[0].startswith('vpush'):
        regs = re.fullmatch(r'vpush(?:\.\d+)?\s+\{([^}]*)\}', body_code[0])
        assert regs, ('twocam: vpush', body_code[0])
        vpushed = regs[1]
        saved += sum(8 if r.strip().startswith('d') else 4 for r in vpushed.split(','))
        body_code = body_code[1:]
    depth, errors, frame_ops, fell = _tc_depths(body_code, pushed, vpushed, size, saved)
    for i, c in enumerate(body_code):
        if i in errors:
            raise AssertionError(errors[i])
        op, operands = (c.split(None, 1) + [''])[:2]
        if c.endswith(':'):
            if re.fullmatch(r'\.L\d+:', c):  # a branch target (GCC's .LVL/.LBB/.LFB... labels are debug marks)
                known.clear()
            continue
        if i not in depth:
            raise AssertionError(errors[min(errors)] if errors else ('twocam: an instruction no path reaches', c))
        if i in frame_ops:
            continue
        assert 'sp!' not in operands and not re.search(r'\{[^}]*\bsp\b', operands), ('twocam: sp written', c)
        assert not op.startswith(('pop', 'vpop')), ('twocam: a pop outside an epilogue', c)
        if _TC_CALL.fullmatch(op):
            for reg in _TC_CALL_CLOBBERS:
                known.pop(reg, None)
        if not _TC_STORE.match(op):
            # sp as the first operand is a destination, except as a compare's or a load-multiple's base (no writeback).
            base = _TC_READS.fullmatch(op) or op.startswith(('ldm', 'vldm'))
            assert base or not re.match(r'sp\b', operands), ('twocam: sp written', c)
            if _TC_BRANCH.fullmatch(op) or _TC_READS.fullmatch(op):
                continue
            if not _TC_ONE_DEST.fullmatch(op):
                for reg in re.findall(_TC_CORE, operands):
                    known.pop(reg, None)
                continue
            dest = re.match(_TC_CORE, operands)
            if dest:
                known.pop(dest[1], None)
            written = re.search(r'\[\s*' + _TC_CORE[2:-2] + r'\b[^\]]*\](?:!|,)', operands)
            if written:  # a load's base with writeback ([rN, #k]! or post-index [rN], #k)
                known.pop(written[1], None)
            lit = re.fullmatch(r'ldr\s+(\w+),\s*(\.L\w+)(?:\+(\d+))?', c)
            if lit:
                words = pools.get(lit[2], [])
                index = int(lit[3] or 0) // 4
                assert index < len(words) and int(lit[3] or 0) % 4 == 0, ('twocam: literal word', c)
                known[lit[1]] = words[index]
            continue
        assert depth[i] == saved + size, ('twocam: a store outside the body frame', c)
        one = re.fullmatch(r'(str|strh|strb|strd|vstr\.32|vstr\.64)\s+[^\[]+\[sp(?:,\s*#(\d+))?\]', c)
        many = re.fullmatch(r'stm(?:ia)?\s+sp,\s*\{([^}]*)\}', c)
        if one or many:
            low = int(one[2] or 0) if one else 0
            high = low + (_TC_SIZE[one[1]] if one else 4 * len(many[1].split(',')))
            area = ('local' if high <= size else
                    'argument' if size + saved <= low and high <= size + saved + args else None)
            assert area, ('twocam: a store outside its own frame', c, low, high, size, saved, args)
            stores.append((c, low, high, area))
            continue
        byte = re.fullmatch(r'strb\s+\w+,\s*\[(\w+)(?:,\s*#(\d+))?\]', c)
        assert globals_ is not None and byte and byte[1] in known, ('twocam: a store not into its own frame', c)
        word = re.fullmatch(r'([A-Za-z_.][\w.]*)(?:\+(\d+))?', known[byte[1]])
        assert word, ('twocam: literal word', known[byte[1]])
        at = int(word[2] or 0) + int(byte[2] or 0)
        if word[1].startswith('.LANCHOR'):
            name, width = anchor_objects(text, word[1]).get(at, (None, 0))
        else:
            name, width = (word[1], 1) if at == 0 else (None, 0)
        assert name in globals_ and width == 1, ('twocam: a global store', c, known[byte[1]], at, name)
        found[name] = found.get(name, 0) + 1
    assert not fell, ('twocam: function ends without a return', fell)
    assert globals_ is None or found == globals_, ('twocam: global stores', found, globals_)
    return stores, found


def twocam_tile_lines(source):
    """{line: routed} of emitPageTiles' two emitQuad calls: the one after the camera-off tile test (the tile loop's) is
    routed, the one-tile page's before it is kept."""
    lines, inside, tested = {}, False, False
    for line, text in logical_lines(source):
        if text.startswith('static void ' + TWOCAM_TILES_CALLER + '(') and text.endswith('{'):
            inside = True
        elif inside and text == '}':
            break
        elif inside:
            tested = tested or 'if (EPT_TILE_CULL(r) && ' in text
            if re.search(r'\bemitQuad\(', text.split('//', 1)[0]):
                lines[line] = tested
    assert sorted(lines.values()) == [False, True], ('twocam tiles: source calls', lines)
    return lines


def route_twocam_tiles(text, ipa, source):
    """Check emitQuad (ipa facts) and the new callee, then retarget the tile loop's call. Returns (text, receipt)."""
    before = text
    funcs = asm_functions(text)
    (old, new), = TWOCAM_TILES_TARGETS.items()
    routes = twocam_tile_lines(source)
    facts = [ipa_compiled(ipa, text, old, TWOCAM_TILES_ACCESS)]
    assert new in funcs, ('twocam tiles: new callee not compiled here', new)
    section = [s for s in re.findall(r'(?m)^\s*\.section\s+([^\s,]+)', text[:funcs[new].start()])][-1:]
    assert section == ['.text_twocam'], ('twocam tiles: new callee not in the two-camera area', section)
    callees = {t for t in branch_targets(funcs[new][0]) if not t.startswith('.L')}
    assert old in callees and callees <= TWOCAM_TILES_CALLEES, ('twocam tiles: new callee calls', sorted(callees))
    stores, _ = twocam_frame_stores(funcs[new][0])
    files = renderer_files(text)
    m = funcs[TWOCAM_TILES_CALLER]
    body = m[0]
    call = re.compile(r'(?m)^([ \t]+bl[ \t]+)' + re.escape(old) + r'(\(PLT\))?([ \t]*(?:@[^\n]*)?)$')
    assert set(branch_targets(body)).isdisjoint({new}), ('twocam tiles: caller already routed', TWOCAM_TILES_CALLER)
    sites = list(call.finditer(body))
    other = sum(1 for t in branch_targets(body) if t == old) - len(sites)
    lines = []
    for site in sites:
        locs = re.findall(r'(?m)^\s*\.loc\s+(\d+)\s+(\d+)\b', body[:site.start()])
        assert locs and locs[-1][0] in files, ('twocam tiles: call without a ctr_renderer.c line', locs[-1:])
        lines.append(int(locs[-1][1]))
    assert other == 0 and sorted(lines) == sorted(routes), ('twocam tiles: call census', lines, other)
    routed = body
    for site, line in sorted(zip(sites, lines), key=lambda s: -s[0].start()):
        if routes[line]:
            routed = routed[:site.start()] + site[1] + new + (site[2] or '') + site[3] + routed[site.end():]
    undo = call.pattern.replace(re.escape(old), re.escape(new))
    assert re.sub(undo, lambda k: k[1] + old + (k[2] or '') + k[3], routed) == body, (
        'twocam tiles: operand edit is not an exact inverse')
    text = text[:m.start()] + routed + text[m.end():]
    receipt = dict(sites={TWOCAM_TILES_CALLER + ':' + old: lines}, routed_line=[l for l in lines if routes[l]],
                   callees=sorted(callees), stores=stores, ipa=facts, original_sha256=hashlib.sha256(before.encode()).hexdigest())
    return text, receipt


# Two-camera turned sprites wholly in view for utkEmit: utkEmit is warm text, so every
# build compiles it camera-off, utkOutside's test included, and its in-view answer is ctr_drawpath_twocam.inc's, whose
# calls are set here: utkEmit's every caller calls CtrDrawpath_twocamUtkEmit (which clears the answer, then tail-calls
# utkEmit), and utkEmit's utflOffView and partEmit calls go to twocamUtkOff (utflOffView, then utflInView where it did
# not drop the draw and TwoCam_h11Off allows: the answer) and twocamUtkPart (partEmit with ctrTileInside the answer,
# cleared after). Exact census per caller, and no function but the wrappers names utkEmit outside the listed callers.
# The three old callees are compiled here: ipa_compiled with what each new one does itself with their parameters
# (twocamUtkOff reads r 0 and d 1 through utflInView; the others pass them on). Each new one is checked as compiled:
# in the two-camera area, calling exactly its callees, storing only into its own stack and its named 1-byte flags.
TWOCAM_UTK_SITES = {'utkDrawSpriteBody': {'utkEmit': 1}, 'CtrUtk_plainAt': {'utkEmit': 1},
                    'CtrUtk_turnedAt': {'utkEmit': 1}, 'utkEmit': {'utflOffView': 1, 'partEmit': 1}}
TWOCAM_UTK_TARGETS = {'utkEmit': 'CtrDrawpath_twocamUtkEmit', 'utflOffView': 'CtrDrawpath_twocamUtkOff',
                      'partEmit': 'CtrDrawpath_twocamUtkPart'}
TWOCAM_UTK_ACCESS = {'utkEmit': dict(read=set(), write=set(), keep=set()),
                     'utflOffView': dict(read={0, 1}, write=set(), keep=set()),
                     'partEmit': dict(read=set(), write=set(), keep=set())}
TWOCAM_UTK_CALLEES = {'CtrDrawpath_twocamUtkEmit': {'utkEmit'},
                      'CtrDrawpath_twocamUtkOff': {'utflOffView', 'utflInView'},
                      'CtrDrawpath_twocamUtkPart': {'partEmit'}}
TWOCAM_UTK_FLAGS = {'CtrDrawpath_twocamUtkEmit': {'dpUtkInView': 1}, 'CtrDrawpath_twocamUtkOff': {'dpUtkInView': 1},
                    'CtrDrawpath_twocamUtkPart': {'ctrTileInside': 2}}


def twocam_utk_on(command):
    """ctr_renderer.c's guard: a two-camera build, not DELTARUNE's WAD17 nor render timing."""
    return twocam_tiles_on(command) and '-DENABLE_WAD17' not in command and '-DCTRPORT_RENDER_TIMING' not in command


def route_twocam_utk(text, ipa):
    """Check the old callees (ipa facts) and the three new ones, then set the calls. Returns (text, receipt)."""
    before = text
    funcs = asm_functions(text)
    facts = [ipa_compiled(ipa, text, old, TWOCAM_UTK_ACCESS[old]) for old in TWOCAM_UTK_TARGETS]
    wrappers = {}
    for new, want in TWOCAM_UTK_CALLEES.items():
        assert new in funcs, ('twocam utk: new callee not compiled here', new)
        section = re.findall(r'(?m)^\s*\.section\s+([^\s,]+)', text[:funcs[new].start()])[-1:]
        assert section == ['.text_twocam'], ('twocam utk: new callee not in the two-camera area', new, section)
        callees = {t for t in branch_targets(funcs[new][0]) if not t.startswith('.L')}
        assert callees == want, ('twocam utk: new callee calls', new, sorted(callees))
        stores, flags = twocam_frame_stores(funcs[new][0], text, TWOCAM_UTK_FLAGS[new])
        wrappers[new] = dict(stores=stores, flags=flags)
    callers = sorted(f for f, m in funcs.items() if f not in TWOCAM_UTK_CALLEES and 'utkEmit' in branch_targets(m[0]))
    assert callers == sorted(f for f, w in TWOCAM_UTK_SITES.items() if 'utkEmit' in w), ('twocam utk: utkEmit callers',
                                                                                          callers)
    text, counts = reroute(text, funcs, TWOCAM_UTK_SITES, TWOCAM_UTK_TARGETS, 'twocam utk')
    receipt = dict(sites=counts, wrappers=wrappers, ipa=facts, original_sha256=hashlib.sha256(before.encode()).hexdigest())
    return text, receipt


def route_g100_corner(text, helper_text):
    """Keep applyEyeViewport's instructions and change only its GPU call operands."""
    body = re.search(r'(?ms)^applyEyeViewport:\n.*?^\s*\.size\s+applyEyeViewport\s*,[^\n]*', text)
    assert body, 'G100: missing retained viewport function'
    routed = body[0]
    calls = {}
    for suffix in ('Viewport', 'Scissor'):
        pattern = rf'(?m)^([ \t]+bl?[ \t]+)C3D_Set{suffix}(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
        routed, calls[suffix] = re.subn(pattern, rf'\g<1>CtrRenderer_g100{suffix}\g<2>\g<3>', routed)
    assert all(count in (1, 2) for count in calls.values()), ('G100 viewport calls', calls)
    extra, sections = vine_extract.late_sections(helper_text, 'splitall_g100_corner')
    assert sections == ['.bss_splitall_g100_corner', '.text_splitall_g100_corner', '.text_splitall_undyne_corner', '.text_splitall_undyne_guard'], sections
    for name in ('Viewport', 'Scissor', 'Same', 'Shift'):
        assert re.search(rf'(?m)^CtrRenderer_g100{name}:$', extra), name
    assert re.search(r'(?m)^\s*\.section\s+\.bss_splitall_g100_corner,.*%nobits', extra), sections
    return text[:body.start()] + routed + text[body.end():] + '\n' + extra.replace('.LFlowery_', '.LG100Corner_'), calls


def route_magicrow(text, helper_text, fused, timing):
    """Keep the ordinary instructions and alpha adaptation at their existing addresses."""
    routes = (
        ('CtrRenderer_create', r'(?m)^([ \t]+bl[ \t]+)calloc(\(PLT\))?([ \t]*)$', 'CtrArrow_rendererAlloc'),
        ('ctrDestroy', r'(?m)^([ \t]+b[ \t]+)free(\(PLT\))?([ \t]*)$', 'CtrArrow_rendererFree'),
    )
    for caller, pattern, target in routes:
        body = re.search(rf'(?ms)^{caller}:\n.*?^[ \t]*\.size[ \t]+{caller},[ \t]*\.-{caller}[ \t]*$', text)
        assert body is not None, ('Magic renderer entry missing', caller)
        start, end = body.span()
        old = text[start:end]
        new, count = re.subn(pattern, lambda m: m[1] + target + (m[2] or '') + m[3], old)
        assert count == 1, ('Magic renderer lifetime', caller, count)
        text = text[:start] + new + text[end:]

    table = re.search(r'(?m)^abqTargets:\n((?:\t\.word\t[\w.]+\n)+)', text)
    assert table is not None, 'Magic alpha target table missing'
    words = table[1].splitlines(keepends=True)
    sprite = FUSE if fused else 'ctrDrawSprite' if timing else 'utkDrawSprite'
    draws = (
        (12, 'ctrDrawTextColor', 'CtrMagic_drawTextColor'),
        (17, 'skipDrawTextColor', 'CtrMagic_skipTextColor'),
        (25, sprite, 'CtrArrow_drawSprite'),
        (26, 'skipDrawSprite', 'CtrArrow_skipSprite'),
        (27, 'ctrDrawSpritePos', 'CtrMagic_drawSpritePos'),
        (29, 'skipDrawSpritePos', 'CtrMagic_skipSpritePos'),
        (31, 'partDrawSprite', 'CtrMagic_drawSpritePart'),
        (32, 'ctrDrawSpritePartColor', 'CtrMagic_drawSpritePartColor'),
        (33, 'skipDrawSpritePart', 'CtrMagic_skipSpritePart'),
        (34, 'skipDrawSpritePartColor', 'CtrMagic_skipSpritePartColor'),
        (35, 'ctrDrawText', 'CtrMagic_drawText'),
        (36, 'skipDrawText', 'CtrMagic_skipText'),
    )
    for index, original, replacement in draws:
        assert words[index] == f'\t.word\t{original}\n', ('Magic alpha target', index, words[index], original)
        words[index] = f'\t.word\t{replacement}\n'
    text = text[:table.start(1)] + ''.join(words) + text[table.end(1):]

    extra, sections = vine_extract.late_sections(helper_text, 'magicrow')
    assert sections == ['.rodata_magicrow', '.rodata_undynecrisp_in_text', '.text_magicrow', '.text_undynecrisp'], sections
    parts = re.compile(r'(?m)^([ \t]+b(?:l)?[ \t]+)fbrPartBy([ \t]*)$')
    has_part = bool(re.search(r'(?m)^CtrMagic_partBy:$', extra))
    text, part_calls = parts.subn(r'\g<1>CtrMagic_partBy\g<2>', text)
    assert part_calls == (2 if has_part else 0), ('Magic border part routes', part_calls)
    extra = extra.replace('.LFlowery_', '.LMagicrow_').replace('FloweryLocal_', 'MagicrowLocal_')
    print(f'Magic legacy: {len(routes)} lifetime calls, {len(draws)} alpha target words and {part_calls} border calls routed', flush=True)
    return text + '\n' + extra


def main(args):
    split = args.index('--')
    delegate, command = [a for a in args[:split] if a], args[split + 1:]
    sources = [a for a in command if a.replace('\\', '/').endswith('/ctr_renderer.c')]
    if not sources or '-DENABLE_WAD16' not in command:
        return undlg_routes.compile_extra(delegate, command)
    assert len(sources) == 1 and '-c' in command and command.count('-o') == 1
    # This compile takes the renderer route: the compile cache's launcher level (tools/buildcache/compile_cache.py,
    # ROUTE_EVENT) keeps a result only when this line ran. No effect without that level's audit hook.
    sys.audit('ctrport.launcher_route')
    output = Path(command[command.index('-o') + 1])
    # Side files next to the object, with names no longer than ctr_renderer.c.o: CMake keeps object paths within
    # Windows' path limit and devkitARM's assembler cannot open a longer one (seen with a 92-character builder work
    # folder).
    original_file = output.with_name('utwindow0.s')
    routed_file = output.with_name('utwindow1.s')
    timing = '-DCTRPORT_RENDER_TIMING' in command
    freewins = '-DCTRPORT_FREEWINS' in command
    original = list(command)
    # Extracted helpers cannot use the discarded pass's data anchors.
    # Match their lowering in the timing build so both passes agree on IPA clones.
    if timing:
        original.append('-fno-section-anchors')
    original[original.index('-c')] = '-S'
    original[original.index('-o') + 1] = str(original_file)
    # The named check "ipa facts" reads the ordinary pass's own summaries (dumps only: GCC's code is the same with them).
    seamavg = seamavg_on(command)
    smartgate = smartgate_on(command)
    twocam_tiles = twocam_tiles_on(command)
    twocam_utk = twocam_utk_on(command)
    ipa_files, ipa_options = ipa_dump_files(output)
    # Helper-only pass retains no ordinary body or data, preserving GCC's
    # pre-existing compiler-local tables and all original slot identities.
    helper_file = output.with_name('dlgwhite2.s')
    helper = list(original)
    helper[helper.index('-o') + 1] = str(helper_file)
    for option in ('-MF', '-MT', '-MQ'):
        while option in helper:
            at = helper.index(option)
            del helper[at:at+2]
    helper = [a for a in helper if a not in ('-MD', '-MMD', '-MP')]
    helper += ['-DCTRPORT_DLGWHITE_HELPER', '-DCTRPORT_DLGFLASH_HELPER',
               '-DCTRPORT_PROMONOTICE_HELPER', '-DCTRPORT_SMOOTHOLD_HELPER', '-DCTRPORT_MAGICROW_HELPER']
    if not timing:
        helper.append('-fno-section-anchors')
    smartcompact = smartcompact_on(command)
    if smartcompact:
        helper += ['-DCTRPORT_SMARTCOMPACT_HELPER']
    if seamavg:
        helper += ['-DCTRPORT_SEAMAVG_HELPER']
    if smartgate:
        helper += ['-DCTRPORT_SMARTGATE_HELPER']
    if '-DCTRPORT_REND2_ROUTED' in command:
        helper += ['-DCTRPORT_REND2_HELPER']
    # The game-over unit is independent: ordinary renderer compilation sees
    # none of its C, preserving all existing instructions and static locals.
    go_file = output.with_name('gos2.s')
    go_helper = [a for a in helper if a not in ('-DCTRPORT_DLGWHITE_HELPER', '-DCTRPORT_DLGFLASH_HELPER',
                                              '-DCTRPORT_PROMONOTICE_HELPER', '-DCTRPORT_SMOOTHOLD_HELPER',
                                              '-DCTRPORT_SMARTCOMPACT_HELPER', '-DCTRPORT_SEAMAVG_HELPER',
                                              '-DCTRPORT_SMARTGATE_HELPER', '-DCTRPORT_MAGICROW_HELPER', '-DCTRPORT_REND2_HELPER')]
    go_helper[go_helper.index('-o') + 1] = str(go_file)
    # Keep discarded surrounding bodies at the stock optimization too: -Os
    # exposes a -Wrestrict warning there. GO_CODE sizes only the retained unit.
    go_helper += ['-DCTRPORT_GAMEOVERSCREEN_HELPER']
    corner_file = output.with_name('g100lift.s')
    corner = [a for a in helper if not a.endswith('_HELPER')]
    corner[corner.index('-o') + 1] = str(corner_file)
    corner += ['-DCTRPORT_G100_CORNER_HELPER']
    fade_file = output.with_name('stockfade.s')
    fade = [a for a in helper if not a.endswith('_HELPER')]
    fade[fade.index('-o') + 1] = str(fade_file)
    fade += ['-DCTRPORT_STOCKFADE_HELPER']
    nx_file = output.with_name('neonx.s')
    nx_cmd = [a for a in helper if not a.endswith('_HELPER') and not a.startswith('-g')]
    nx_cmd[nx_cmd.index('-o') + 1] = str(nx_file)
    nx_cmd += ['-g0', '-fno-section-anchors', '-fno-ipa-ra', '-fno-jump-tables', '-DCTRPORT_NEONX_HELPER']
    # The helper passes read none of the passes' output (only the original pass writes the IPA dumps): they run
    # beside the original pass (Background), and each status is read where its pass used to run.
    jobs = [Background(c) for c in (helper, go_helper, corner, fade, nx_cmd)]
    helper_job, go_job, corner_job, fade_job, nx_job = jobs
    rc = run(delegate + original + (ipa_options if seamavg or smartgate or twocam_tiles else []))
    if rc:
        finish(jobs)
        return rc
    optimized = any(a in ('-O2', '-O3') for a in command)
    development = freewins or not optimized
    ordinary_text = original_file.read_text(encoding='utf-8')
    text = ordinary_text
    if '-DCTRPORT_REND2_ROUTED' in command:
        import rend2_compile
        rend2_timing = '-DCTRPORT_REND2_LAB' in command
        if rend2_timing:
            profile = 'undertale-timing'
        elif '-DCTRPORT_TARGET_N3DS' in command:
            profile = 'undertale-new'
        else:
            profile = 'undertale-gog' if '-DCTRPORT_GOG_COMPAT' in command else 'undertale'
        text, rend2_receipt = rend2_compile.route(text, profile)
    else:
        rend2_receipt = dict(off=True)
    renderer_source = Path(sources[0]).read_text(encoding='utf-8')
    text, count = route(text, renderer_source, development=development,
                        size_optimized=any(flag in command for flag in ('-Os', '-Oz')))
    names = dict(arg[2:].split('=', 1) for arg in command
                 if arg.startswith(('-DC3D_FrameEnd=', '-DCtrPacer_frameEnding=', '-DCtrDimlight_setDisplay=')))
    text = route_top_dialogue(text, development=not optimized,
                              display_target=names.get('CtrDimlight_setDisplay', 'CtrDimlight_setDisplay'))
    text = route_solid(text)
    text = route_gameover_setup(text)
    text = route_gameover_frame_end(text, names.get('C3D_FrameEnd', 'C3D_FrameEnd'),
                                   names.get('CtrPacer_frameEnding', 'CtrPacer_frameEnding'))
    text = route_dialogue(text, diagnostic="-DCTRPORT_DLGFLASH_LOG" in command)
    # Both instrumented frame bodies use the same notice-store registers.
    text, notice_receipt = promonotice_compile.route(text, renderer_source, timing=timing or freewins)
    if freewins and not timing:
        notice_receipt['shape'] = 'freewins'
    rc = helper_job.status()
    if rc:
        finish(jobs)
        return rc
    helper_text = helper_file.read_text(encoding='utf-8')
    smo, _ = vine_extract.late_sections(helper_text, 'smoothold')
    text, smo_receipt = route_smoothold(text, smo)
    text += '\n' + smo
    extra, sections = vine_extract.late_sections(helper_text, 'dlgwhite')
    flash, flash_sections = vine_extract.late_sections(helper_text, 'dlgflash')
    top, top_sections = vine_extract.late_sections(helper_text, 'dlgtop4')
    notice, notice_sections = vine_extract.late_sections(helper_text, 'promonotice')
    flash = route_gameover_yield(flash)
    # Keep frozen S4 arbitration first; only its terminal layout operand
    # enters the game-over guard. Inactive guard delegates to layout as before.
    top, go_chain_count = re.subn(r'(?m)^([ \t]+b(?:l)?[ \t]+)CtrLayout_chain18(\(PLT\))?([ \t]*(?:@[^\n]*)?)$',
                                  lambda m: m[1]+'CtrGameover_beginFrame'+(m[2] or '')+m[3], top)
    assert go_chain_count == 1, ('S4 to game-over begin seam', go_chain_count)
    text += '\n'+extra+'\n'+flash+'\n'+top+'\n'+notice
    rc = go_job.status()
    if rc:
        finish(jobs)
        return rc
    go_extra, go_sections = vine_extract.late_sections(go_file.read_text(encoding='utf-8'), 'gameoverscreen')
    go_extra = promonotice_compile.route_configure(go_extra)
    go_extra = go_extra.replace('.LFlowery_', '.LGameover_').replace('FloweryLocal_', 'GameoverLocal_')
    go_pattern = r'(?m)^([ \t]+b(?:l)?[ \t]+)ctrDrawSprite(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
    go_callers = [re.findall(r'(?m)^([A-Za-z_][\w.]*):', text[:m.start()])[-1]
                  for m in re.finditer(go_pattern, text)]
    # A render-timing (profile) build compiles none of the utk/uta/asl fast paths (ctr_renderer.c's guards), so only
    # the replay and skip paths call ctrDrawSprite there, and nothing calls utkDrawSpriteBody.
    expected_callers = ['skipReplayOps', 'skipDrawSprite']
    if not timing:
        expected_callers += ['aslFineSprite', 'utkDrawSpriteBody', 'utkDrawSprite', 'utkDrawSprite', 'utaFineSprite']
        if '-DUTA_SHADOW=1' in command:
            expected_callers += ['utaFineDraw', 'aslFineDraw']
    assert sorted(go_callers) == sorted(expected_callers), go_callers
    text = re.sub(go_pattern, lambda m: m[1]+'CtrGameover_drawSprite'+(m[2] or '')+m[3], text)
    coarse_pattern = r'(?m)^([ \t]+b(?:l)?[ \t]+)utkDrawSpriteBody(\(PLT\))?([ \t]*(?:@[^\n]*)?)$'
    coarse_callers = [re.findall(r'(?m)^([A-Za-z_][\w.]*):', text[:m.start()])[-1]
                      for m in re.finditer(coarse_pattern, text)]
    assert coarse_callers == ([] if timing else ['utkDrawSprite']), coarse_callers
    text = re.sub(coarse_pattern, lambda m: m[1]+'CtrGameover_coarseSprite'+(m[2] or '')+m[3], text)
    # After both reroutes, so the fold's own direct calls stay direct and both caller lists above are as they were.
    text, fuse_receipt = route_fuse(text, go_extra, fuse_expected(command), '-DCTRPORT_ASG_PROBE' in command,
                                    fuse_section(command))
    text += '\n'+go_extra
    text = route_magicrow(text, helper_text, fuse_expected(command), timing)
    text, speech_receipt = undlg_routes.route_renderer(text, diagnostic='-DCTRPORT_DLGFLASH_LOG' in command,
        model='o3ds' if '-DCTRPORT_TARGET_O3DS' in command else 'n3ds')
    text, lcd_receipt = route_lcd(text)
    text, original_light_receipt = route_original_bottom_backlight(text)
    # Last, on the finished text: the census sees every earlier route's operands as they will be assembled.
    if smartcompact:
        text, smartcompact_receipt = route_smartcompact(text, helper_text,
                                                        asl=fuse_expected(command))
    else:
        smartcompact_receipt = dict(off=True)
    ipa = ((command, ipa_files[0].read_text(encoding='utf-8'), ipa_files[1].read_text(encoding='utf-8'))
           if seamavg or smartgate or twocam_tiles else None)
    if seamavg:
        helper_text = helper_file.read_text(encoding='utf-8')
        seam_copy = 'seamTiles' in asm_functions(text)
        skip = '-DSEAM_ENSURE_SKIP' in command and '-DCTRPORT_SEAM_CHECK' not in command
        if re.search(r'(?m)^\s*\.section\s+\.text_seamavg\b', helper_text):
            assert seam_copy and skip, ('seamavg: helper compiled without the seam copy or the skip', seam_copy, skip)
            text, seamavg_receipt = route_seamavg(text, helper_text, ipa)
        else:
            # ctr_renderer.c's guard: no seam copy (CTRPORT_SEAM_OFF), drawbatch's check build, or no SEAM_ENSURE_SKIP.
            assert not (seam_copy and skip), 'seamavg: seam copy and skip compiled without the helper'
            seamavg_receipt = dict(off=True, reason='no seam copy' if not seam_copy else 'seam check build or no skip')
    else:
        seamavg_receipt = dict(off=True, reason='not optimized, or render timing')
    gate_compiled = bool(re.search(r'(?m)^\s*\.section\s+\.text_smartgate\b', helper_file.read_text(encoding='utf-8')))
    if smartgate:
        # ctr_renderer.c's guard is ENABLE_WAD16 (every build that gets here) and CTRPORT_TARGET_O3DS (smartgate_on's).
        assert gate_compiled, 'smartgate: Old build without the gate'
        text, smartgate_receipt = route_smartgate(text, helper_file.read_text(encoding='utf-8'), ipa,
                                                  drawpath='-DCTRPORT_DRAWPATH' in command)
    else:
        assert not gate_compiled, 'smartgate: gate compiled where smartgate_on says not'
        smartgate_receipt = dict(off=True, reason='not optimized, render timing, or not an Old build')
    tile_quad = bool(re.search(r'(?m)^CtrDrawpath_twocamTileQuad:', text))
    if twocam_tiles:
        assert tile_quad, 'twocam tiles: two-camera build without CtrDrawpath_twocamTileQuad'
        text, twocam_tiles_receipt = route_twocam_tiles(text, ipa, renderer_source)
    else:
        assert not tile_quad, 'twocam tiles: CtrDrawpath_twocamTileQuad compiled where twocam_tiles_on says not'
        twocam_tiles_receipt = dict(off=True, reason='not a two-camera build')
    utk_wrapper = bool(re.search(r'(?m)^CtrDrawpath_twocamUtkEmit:', text))
    if twocam_utk:
        assert utk_wrapper, 'twocam utk: H11-3 build without CtrDrawpath_twocamUtkEmit'
        text, twocam_utk_receipt = route_twocam_utk(text, ipa)
    else:
        assert not utk_wrapper, 'twocam utk: CtrDrawpath_twocamUtkEmit compiled where twocam_utk_on says not'
        twocam_utk_receipt = dict(off=True, reason='not a two-camera H11-3 build')
    for dump in ipa_files:
        dump.unlink(missing_ok=True)
    rc = corner_job.status()
    if rc:
        finish(jobs)
        return rc
    text, corner_receipt = route_g100_corner(text, corner_file.read_text(encoding='utf-8'))
    rc = fade_job.status()
    if rc:
        finish(jobs)
        return rc
    text = route_stock_fade(text, fade_file.read_text(encoding='utf-8'), timing=timing,
                            ordinary_text=ordinary_text, original=True)
    text = route_gameover_split(text, timing=timing, composer='-DCTRPORT_M0B' in command)
    if '-DCTRPORT_REND2_ROUTED' in command:
        text += '\n' + rend2_compile.retain(helper_file.read_text(encoding='utf-8'))
        model = 'New' if profile == 'undertale-new' else 'Old'
        print(f'REND2 {model} call operands: ' + json.dumps(rend2_receipt), flush=True)
    if '-DCTRPORT_TEXTSHIP' in command:
        text, teardown_branches = route_textship(text, helper_text)
        print(f'Smooth writer: {teardown_branches} fixed-size texture teardown branches routed', flush=True)
    rc = nx_job.status()
    if rc:
        return rc
    nx_raw = nx_file.read_text(encoding='utf-8')
    if '.text.hot.neonx' in nx_raw:
        nx_extra, _ = vine_extract.late_sections(nx_raw, 'neonx', ordinary=ordinary_text,
                                                 where=f'{sources[0]} ({output.name})')
        nx_extra = nx_extra.replace('FloweryLocal_', 'NeonXLocal_')
        text += '\n' + nx_extra
    nx_file.unlink(missing_ok=True)
    with open(routed_file, 'w', encoding='utf-8', newline='\n') as handle:  # write_text(newline=) needs Python 3.10
        handle.write(text)
    assemble, i = [command[0]], 1
    while i < len(command):
        arg = command[i]
        if arg in ('-MF', '-MT', '-MQ', '-o'):
            i += 2
            continue
        if arg not in ('-MD', '-MMD', '-MP', '-c') and arg not in sources:
            assemble.append(arg)
        i += 1
    rc = assemble_checked_renderer(assemble, routed_file, output, top_sections, ordinary_text, helper_text,
                                   dlgtop_mode(command), gameover=(go_sections, go_file.read_text(encoding='utf-8'),
                                   gameover_aliases(Path(sources[0]).with_name('ctr_gameoverscreen.inc').read_text(
                                       encoding='utf-8'))))
    output.with_name('utwindow.json').write_text(json.dumps(dict(
        caller='CtrRenderer_endFrame.part.0', old='blitApp', new='CtrUtWindow_blitApp',
        count=count, exit=rc, original=str(original_file), routed=str(routed_file),
        lcd=lcd_receipt, original_bottom_backlight=original_light_receipt, fuse=fuse_receipt, speech=speech_receipt,
        notice=notice_receipt, smoothold=smo_receipt,
        smartcompact=smartcompact_receipt, seamavg=seamavg_receipt, smartgate=smartgate_receipt,
        twocam_tiles=twocam_tiles_receipt, twocam_utk=twocam_utk_receipt,
        g100_corner=corner_receipt, rend2=rend2_receipt), indent=2) + '\n', encoding='utf-8')
    print(f'Window motion: {count} final picture call operands routed; warm instructions retained', flush=True)
    print('dimlight LCD call operands: ' + json.dumps(lcd_receipt), flush=True)
    print('Original Bottom backlight call operands: ' + json.dumps(original_light_receipt), flush=True)
    # Every build says whether F1u is fused (an unreviewed fold never gets here: it fails the build, "F1u NOT fused").
    print('F1u slot 25: ' + json.dumps(fuse_receipt), flush=True)
    print('Notice-only configure: ' + json.dumps(notice_receipt), flush=True)
    print('smoothold call operands: ' + json.dumps(smo_receipt), flush=True)
    print('smartcompact E1/E2 call operands: ' + json.dumps(smartcompact_receipt), flush=True)
    print('seam L3 call operands: ' + json.dumps({k: v for k, v in seamavg_receipt.items() if k != 'ipa'}) +
          (' (ipa facts: checked)' if 'ipa' in seamavg_receipt else ''), flush=True)
    print('L2 gate call operands: ' + json.dumps({k: v for k, v in smartgate_receipt.items() if k != 'ipa'}) +
          (' (ipa facts: checked)' if 'ipa' in smartgate_receipt else ''), flush=True)
    print('two-camera tile call operands: ' + json.dumps({k: v for k, v in twocam_tiles_receipt.items() if k != 'ipa'}) +
          (' (ipa facts: checked)' if 'ipa' in twocam_tiles_receipt else ''), flush=True)
    print('two-camera turned-sprite call operands: ' + json.dumps(
        {k: v for k, v in twocam_utk_receipt.items() if k not in ('ipa', 'wrappers')}) +
        (' (ipa facts: checked; wrappers: ' + json.dumps(twocam_utk_receipt['wrappers']) + ')'
         if 'ipa' in twocam_utk_receipt else ''), flush=True)
    return rc
