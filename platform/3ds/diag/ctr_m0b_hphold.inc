// test_hp_hold (playtest builds, DEATH SPLIT TEST: a Sans run the player can't die in, to reach the final
// attacks), a CTRPORT_PLAY_TEST settings key, off (0) by default; no other build compiles it. A save can't do it: every
// battle start sets global.maxhp from LV (the battle controller's Create event). At 1, before every Step (CtrM0b_step,
// the frame's start), global.hp below global.maxhp is put back to global.maxhp through the bench's variable references,
// as the fight gallery's god mode does. The battle's death check (the battle controller's Step, hp <= 0) and Sans's own
// hurt and karma (his body's Draw event) run later in that Step and Draw, so one frame's damage would have to reach max
// HP to kill. Never silent: a line when the key is read on, and a count of the frames it raised HP at each room left.
//
// ctr_m0b.inc includes this file on the line before CtrM0b_step, a blank line before, so none of its own lines moves:
// relreset's release form numbers that file's log lines by their line (diag/ctr_t1_log.h), and every other build sees
// an empty file here. It wraps the play step and the play ini the file defines just above (M0B_PLAY_STEP, M0B_PLAY_INI).
#ifdef CTRPORT_PLAY_TEST
#include "bench_script.h" // the variable references (BenchRef)
static uint8_t m0bHpHold;
static uint32_t m0bHpHeld;
static int32_t m0bHpRoom = -1;
static BenchRef *m0bHpRef, *m0bHpMaxRef;
static M0B_CODE bool m0bHpHoldIni(const char* line) {
    int p;
    if (sscanf(line, " test_hp_hold = %d", &p) != 1) return false;
    m0bHpHold = p == 1;
    if (m0bHpHold) logInfo("test_hp_hold ON (test aid: HP held at max; play differs from PC)\n");
    return true;
}
static M0B_CODE void m0bHpHoldStep(Runner* runner) {
    if (m0bHpHold == 0) return;
    int32_t room = runner->currentRoomIndex;
    if (room != m0bHpRoom) {
        if (m0bHpHeld != 0)
            logInfo("test_hp_hold: room %d left: HP raised to max on %u frames\n", (int) m0bHpRoom, (unsigned) m0bHpHeld);
        m0bHpRoom = room;
        m0bHpHeld = 0;
    }
    if (m0bHpRef == nullptr) m0bHpRef = BenchRef_parse("global.hp"), m0bHpMaxRef = BenchRef_parse("global.maxhp");
    double hp, maxhp;
    if (BenchRef_getReal(m0bHpRef, runner, &hp) && BenchRef_getReal(m0bHpMaxRef, runner, &maxhp) && hp < maxhp &&
        BenchRef_setReal(m0bHpRef, runner, maxhp))
        m0bHpHeld++;
}
#undef M0B_PLAY_STEP
#define M0B_PLAY_STEP(runner) (m0bPlayStep(runner), m0bHpHoldStep(runner))
#undef M0B_PLAY_INI
#define M0B_PLAY_INI(line) (m0bHpHoldIni(line) || m0bPlayIni(line))
#endif
