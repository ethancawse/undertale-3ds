// The named probes: the port's own state, which no variable of the game holds (compose.h, COMPOSE_PROBE_NAMED).
// This list is all of them. The builder refuses a declaration that names any other (tools/layout/compose_phases.py,
// PORT_PROBES: the same names and flags; tools/compose/test_abi5.py holds the two together), and the port's one
// probe module provides exactly these, from this list:
//
//     #define COMPOSE_NAMED(name, sample) {#name, sample, provide_##name},
//     static const Provider providers[] = {
//     #include "compose_named.h"
//     };
//     #undef COMPOSE_NAMED
//
// What the game's own state says (a global, a variable, an alarm, a count, a comparison, a latch, a box's rows) is
// no named probe: a declaration says it with the operators (compose_pack.h, ComposePackTest), and the adapter
// samples it by what Compose_probeSpec says, with no function of the port's per name.
//
// COMPOSE_NAMED(name, sample flags (COMPOSE_SAMPLE_*))
//
// The 3DS stock catalogs stay frozen. The appended catalogs add the caption probes, fin_speech_bottom and, for
// UNDERTALE, won_clear. The composed game's adapter also has its play-only probe; a no-play UNDERTALE adapter uses the
// same appended names and providers without it. COMPOSE_NAMED_CAPTION_ONLY selects the appended portion on 3DS.

#ifndef COMPOSE_NAMED_CAPTION_ONLY
// The arena's lift this frame, whole rows: where the port's box follow is (it has a rate of its own and the
// attack's cap, so it is no function of the frame's state).
COMPOSE_NAMED(lift, 0)
// 1 when no damage number shows. On a held frame the port shows its own copy of the number, replayed as the game
// draws it, and the probe is that copy's.
COMPOSE_NAMED(damage_number_gone, COMPOSE_SAMPLE_PRESENTATION)
// Not 0 when the one-panel place is the bottom panel: the player's settings (the Game screen, the stylus).
COMPOSE_NAMED(hg_on_bottom, 0)
// The finale's rows, from the sprite bounds of the cast on the screen (no anchor of one instance gives them).
COMPOSE_NAMED(fin_scene, 0)
COMPOSE_NAMED(fin_front, 0)
COMPOSE_NAMED(fin_speech_rows, 0)
// A battle entry's travelling SOUL (obj_transheart, W1): how far its flight has taken it down, whole rows, round half
// up of its share of the way times (240 - the existing route's lift). The lift is the route's, as `lift` is.
COMPOSE_NAMED(soul_drop, 0)
// The same SOUL with the game below: minus how far it has risen, whole rows,
// round half up of its share of the way times the battle's lift on the bottom panel. Settings as soul_drop's.
COMPOSE_NAMED(soul_rise, 0)
// The early choice this G100 FIGHT turn will use: 1 for either weaving fire pattern, 0 otherwise.
// Its live provider is linked by the composed UNDERTALE product; the stock provider table does not claim it.
#ifndef COMPOSE_NAMED_STOCK_ONLY
COMPOSE_NAMED(asg_loop_weave, 0)
#endif
#endif
// A free-standing caption's block: 1 while one live writer made at a caption's create-at call
// (compose.h, "Which call created an instance") has a page this rule lays out, else 0; and the rows that put its
// lines' block on the panel's middle row, whole rows (compose_port_probes.h, ComposeCaption_rows), 0 without one.
// And 1 when the game was moved up from the bottom screen for this scene (the player's Game screen is Bottom), else 0
// (the ending credits' title stays with the roll then). And 1 while the friends finale's speech is on
// the bottom panel (the crowd's arrival or Flowey's own lines), else 0. These are the appended names.
#if !defined(__3DS__) || defined(COMPOSE_NAMED_CAPTION_ONLY)
COMPOSE_NAMED(caption_on, 0)
COMPOSE_NAMED(caption_rows, 0)
COMPOSE_NAMED(game_below, 0)
COMPOSE_NAMED(fin_speech_bottom, 0)
#if defined(CTRPORT_UT_WON_PROBE)
// The Asgore ending's first-visit test: 1 when the in-memory undertale.ini says General Won is not above 0 as GML
// compares, otherwise 0. A missing in-memory copy is unknown, never permission to move the sprout.
COMPOSE_NAMED(won_clear, 0)
#endif
// Toriel's rigid walk offset in whole rows, or -128 when either actor is absent or no walk span is defined.
#if !defined(__3DS__) || defined(ENABLE_WAD16)
COMPOSE_NAMED(fin_toriel_rows, 0)
#endif
#if defined(CTRPORT_UT_WON_PROBE)
// Knight Knight's sky orb turn (G60, G68): 1 when the turn's orb is the sun, known at the orb pick (Alarm 6) by the
// play recipe's one Split choice (engine/src/play/kk_orb.c), else 0, as in a build without that choice.
COMPOSE_NAMED(kk_orb_sun, 0)
#endif
// Sans's negated native unposed home, in whole rows against the unshaken G95 view. The portrait and its attachments
// take it together; their authored plane adds the resting anchor (the panel midpoint less the neutral pose's centre).
COMPOSE_NAMED(sans_home_rows, 0)
#endif
