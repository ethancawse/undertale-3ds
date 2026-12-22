// UT-040: UNDERTALE.exe 1.08 HandleAlarm (0x4bf292..0x4bf2c9) decrements nonnegative alarms,
// dispatches at zero, and leaves zero visible until the next eligible countdown visit. An assigned zero
// counts down to -1 without dispatch. The 3DS UNDERTALE build has only WAD16; a host chooses per game.
#ifndef _BS_UTEXACT_ALARM_H_
#define _BS_UTEXACT_ALARM_H_

#if !defined(PLATFORM_3DS) && defined(ENABLE_WAD16)
// Off the 3DS (the host recorder, desktop builds), on any build with WAD16 (the default cli build holds WAD14, WAD16
// and WAD17): the game chooses when the runner is made, as for the draw order (Gm14Rules_on, instance.h's
// GM14_RULES_HOST: GameMaker below 2.0, so UNDERTALE takes UT-040 and DELTARUNE the rule below). The bytecode options
// never choose: GameMaker 1.x data comes as bytecode 14 (UNDERTALE 1.00) or 16 (1.08), GameMaker 2 data as 16
// (UNDERTALE on the Switch) or 17. A build without WAD16 has no GM14_RULES_HOST and keeps the rule below (a WAD14-only
// host does not build today: collision_gm14.c).
#include <stdbool.h>
extern bool Gm14Rules_on;
#define UTEXACT_ALARM_ACTIVE(v) (Gm14Rules_on ? (v) >= 0 : (v) > 0)
#define UTEXACT_ALARM_TICK(inst, idx, bit) do { \
    (inst)->alarm[idx]--; \
    if (Gm14Rules_on && (inst)->alarm[idx] < 0) (inst)->activeAlarmMask &= (uint16_t) ~(bit); \
} while (0)
#define UTEXACT_ALARM_FIRE(inst, idx, bit) do { \
    if (!Gm14Rules_on) { \
        (inst)->alarm[idx] = -1; \
        (inst)->activeAlarmMask &= (uint16_t) ~(bit); \
    } \
} while (0)
#elif defined(ENABLE_WAD16) && !defined(ENABLE_WAD17)
// The 3DS UNDERTALE build.
#define UTEXACT_ALARM_ACTIVE(v) ((v) >= 0)
#define UTEXACT_ALARM_TICK(inst, idx, bit) do { \
    (inst)->alarm[idx]--; \
    if ((inst)->alarm[idx] < 0) (inst)->activeAlarmMask &= (uint16_t) ~(bit); \
} while (0)
#define UTEXACT_ALARM_FIRE(inst, idx, bit) ((void) 0)
#else
#define UTEXACT_ALARM_ACTIVE(v) ((v) > 0)
#define UTEXACT_ALARM_TICK(inst, idx, bit) ((inst)->alarm[idx]--)
#define UTEXACT_ALARM_FIRE(inst, idx, bit) do { \
    (inst)->alarm[idx] = -1; \
    (inst)->activeAlarmMask &= (uint16_t) ~(bit); \
} while (0)
#endif

#endif
