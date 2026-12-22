// asgember (UNDERTALE camera play builds, CMakeLists.txt): the two lines of Split G100's embers
// (diag/ctr_m0b_twocam.inc's end: the refused column set and the battle's total) and the report's count clear that
// says the total and restarts the battle's counts.
//
// Why a file of its own: a T1 log line in z_battlesplit.c takes a local-static number from that file's counter, which
// renumbers and reorders the cameras' kinds strings (.rodata_twocam) and moves their code. Here the lines keep the
// release form's T1 encoding (diag/ctr_t1_log.h; tools/compose/t1_codes.py reads this file as a release log source),
// with their own codes (z_asgembertc.c:<line>), in the unit's plain sections (.text.asgember, .rodata.asgember;
// UNDERTALE links plain-S, so no late area). The line numbers below are the codes: keep them.
#include <stddef.h>
#include <string.h>

#include "log.h"

#define ASG_TC_CODE __attribute__((noinline, section(".text.asgember")))
#define ASG_TC_RO __attribute__((section(".rodata.asgember")))
#ifdef CTRPORT_M0B_T1 // the release form: the lines' codes and arguments, not their text
// (ctrT1Say in diag/ctr_t1_log.h's own section)
#include "../diag/ctr_t1_log.h"
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO ASG_TC_RO
static const char asgTcT1File[] ASG_TC_RO = "T1 z_asgembertc.c";
#define CTR_T1_FILE asgTcT1File
#undef logInfo
#define logInfo(...) CTR_T1_LOG(CTR_T1_INFO, __VA_ARGS__)
#endif

void CtrAsgEmber_report(void); // (diag/ctr_m0b_twocam.inc: the battle's counts, said through CtrAsgEmber_sayTotal)

// The frame's column set refused (M0B_TWOCAM_EMBER_SET, UNEXPECTED): said the first time its cause refuses in the battle.
void CtrAsgEmber_sayRefused(int room, int group, const char* why, unsigned frames, int frame) ASG_TC_CODE;
void CtrAsgEmber_sayRefused(int room, int group, const char* why, unsigned frames, int frame) {
    logInfo("m0btc: UNEXPECTED room %d group %d: the embers' column set refused (%s), the frame's embers drawn as the column's "
            "pieces; %u camera frames so far in the battle (game frame %d; M0B_TWOCAM_EMBER_SET)\n",
            room, group, why, frames, frame);
}

// The battle's embers by the column (M0B_TWOCAM_EMBER_SET_TOTAL), zeros too.
void CtrAsgEmber_sayTotal(int room, int group, unsigned frames, unsigned refused, const char* why, int frame) ASG_TC_CODE;
void CtrAsgEmber_sayTotal(int room, int group, unsigned frames, unsigned refused, const char* why, int frame) {
    logInfo("m0btc: room %d group %d: embers by the column in %u camera frames, %u of them as its pieces with the set "
            "refused (first: %s at game frame %d) (M0B_TWOCAM_EMBER_SET_TOTAL)\n",
            room, group, frames, refused, why, frame);
}

// m0bTcReport's first count clear after its epoch lines (memset(&t->n, 0, sizeof t->n), the same arguments): the
// battle's ember total said and its counts restarted, then the clear. Every report reaches it (the leave's, the bench
// end's, the lab's new-generation handoff).
void* CtrAsgEmber_countsClear(void* counts, int c, size_t n) ASG_TC_CODE;
void* CtrAsgEmber_countsClear(void* counts, int c, size_t n) {
    CtrAsgEmber_report();
    return memset(counts, c, n);
}

// The frame's embers sent the camera entry's own way by the rule (M0B_TWOCAM_EMBER_RULE, UNEXPECTED): said the first time
// its cause refuses in the battle. (Appended after the count clear, so the lines above keep their codes.)
void CtrAsgEmber_sayRule(int room, int group, const char* why, unsigned frames, int frame) ASG_TC_CODE;
void CtrAsgEmber_sayRule(int room, int group, const char* why, unsigned frames, int frame) {
    logInfo("m0btc: UNEXPECTED room %d group %d: the embers' rule refused (%s), the frame's embers drawn the camera "
            "entry's own way; %u camera frames so far in the battle (game frame %d; M0B_TWOCAM_EMBER_RULE)\n",
            room, group, why, frames, frame);
}

// The battle's embers drawn by the column against those the rule or the margin offer left to the camera entry
// (M0B_TWOCAM_EMBER_TAKES), zeros too: said for a battle where any ember met the rule.
void CtrAsgEmber_sayTakes(int room, int group, unsigned takes, unsigned pieces, unsigned frames, unsigned ruled, const char* why,
                          int frame, unsigned margin) ASG_TC_CODE;
void CtrAsgEmber_sayTakes(int room, int group, unsigned takes, unsigned pieces, unsigned frames, unsigned ruled, const char* why,
                          int frame, unsigned margin) {
    logInfo("m0btc: room %d group %d: embers: %u draws by the column's set and %u as its pieces in %u camera frames; %u "
            "frames refused by the rule (first: %s at game frame %d); %u draws left to the margin offer "
            "(M0B_TWOCAM_EMBER_TAKES)\n",
            room, group, takes, pieces, frames, ruled, why, frame, margin);
}

#ifndef CTRPORT_M0B_T1
#include <stdbool.h>
#include <stdint.h>
// compose_asgember (the lab and -pt forms only; read by diag/ctr_m0b.inc's lab readers, never by the release form): 1,
// as built, D1 on; 0 every Split G100 ember the stock way (no fade, no column, no 75 %: z_asgember.h's ASG_EMBER_ON).
// The runtime switch for D1-only timing rows of one binary.
uint8_t CtrAsgEmber_lab __attribute__((section(".data.asgember"))) = 1;
bool CtrAsgEmber_labSet(int p) ASG_TC_CODE;
bool CtrAsgEmber_labSet(int p) {
    CtrAsgEmber_lab = p != 0;
    logInfo("asgember: compose_asgember = %d: D1 %s\n", p, p != 0 ? "on, as built" : "off, every ember the stock way");
    return true;
}
#endif
