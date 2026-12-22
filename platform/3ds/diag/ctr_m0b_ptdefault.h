// The playtest build's compiled default for the composer route: the compose_m0b_fastrow
// word a -pt build applies when no --ini line and no settings.ini line chose the route (diag/ctr_m0b.inc's
// CtrM0b_ptBoot and m0bPtAdmit), keyed by the battle group at each admission. A playtest build plays the release
// config: each word is the release form's as built, fast entries
// (1), the draw path's stage 1b (16), placed mode 9 (128), holds (131072) and the strips front (524288). No quiet,
// plain runs, lever1 or its stars, which a release does not arm. Old's release builds L6b (65536) into G255 alone
// (ctr_m0b_twocam.inc, M0B_TC_G255_RELEASE_FASTROW), so Old's G255 word has it; New's never. Old's release builds K
// (1024) on in every fight (ctr_m0b_twocam.inc's m0bTcKick; it asks only after a strip run, a strips-front build's,
// which only Old's is), so every Old word has it; New's never. test_m0b_labkeys.py (ReleaseDefaults) checks every
// group's word on both models against the release form. Lab only: ctr_m0b.inc includes it in a CTRPORT_PLAY_TEST and
// CTRPORT_TWOCAM build, never in a release.
#ifndef CTR_M0B_PTDEFAULT_H
#define CTR_M0B_PTDEFAULT_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef CTRPORT_TARGET_O3DS
#define M0B_PT_FASTROW_RELEASE 656529
#define M0B_PT_FASTROW_G255 722065
#else
#define M0B_PT_FASTROW_RELEASE 655505
#define M0B_PT_FASTROW_G255 M0B_PT_FASTROW_RELEASE
#endif

static inline int32_t CtrM0b_ptFastrow(int32_t group) {
    return group == 255 ? M0B_PT_FASTROW_G255 : M0B_PT_FASTROW_RELEASE;
}

// The fastrow line, this unit's only spelling of the key: m0bPtApply writes the words through it, its log lines quote
// it and CtrM0b_ptChooses reads it. The marker lists the words' bits, so tools/analysis/fastrow_bits.json names this
// file under each of them (a bit that moves or changes meaning changes what the words say).
#define M0B_PT_FASTROW_LINE " compose_m0b_fastrow = %d" // fastrow-bits: 1 16 128 1024 65536 131072 524288

// Whether a settings line (an --ini line or settings.ini's) chooses the route, so the default stays off for the run: a
// compose_m0b_fastrow or compose_twocam line, or a compose_m0b line. Except, in a playtest made for flight fights
// (flightBoot: CtrPlay_hasFlight), compose_m0b = 9: main.c's applyIniOverrides gives every such boot that line itself
// (with compose_m0b_backend=2, which is no choice either), before any line of the player's, so it says nothing the
// boot had not (else the boot's own line would turn the default off under a settings file that has no compose_
// line). A player who wants the composer route without the cameras says compose_twocam = 0.
static inline bool CtrM0b_ptChooses(const char* line, bool flightBoot) {
    int row, p;
    if (sscanf(line, M0B_PT_FASTROW_LINE, &row) == 1 || sscanf(line, " compose_twocam = %d", &p) == 1) return true;
    return sscanf(line, " compose_m0b = %d", &p) == 1 && !(flightBoot && p == 9);
}

#endif // CTR_M0B_PTDEFAULT_H
