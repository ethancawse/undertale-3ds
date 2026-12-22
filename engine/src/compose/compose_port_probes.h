#pragma once

// The port's one probe module (compose_named.h): each named probe's value from the runner's state and the player's
// settings, the same function for every caller. The host recorder (src/cli/m0rec.c) and the console's probe adapter
// sample these, so the two cannot drift apart. `lift` is not here: it is the port's box follow (its rate and the
// attack's cap), which the adapter has and the runner does not.
//
//   damage_number_gone  1 when no instance of the damage writer (the one object the data names obj_dmgwriter, exactly
//                       that object: it has no children) is live (active, not destroyed), else 0; no value when the
//                       data names no such object. This is the game's copy. On a held frame the console shows its own copy of the number, and samples this probe
//                       from that copy (COMPOSE_SAMPLE_PRESENTATION); the module gives the game's.
//   hg_on_bottom        1 when the stylus setting is not Off, or the game was moved up from the bottom screen for this
//                       battle (the player's Game screen is Bottom); else 0 (Hyper Goner plays on the screen the
//                       Game screen picks, the bottom with the stylus on). A Split battle runs with the game on the top
//                       screen, so the Game screen setting shows only as that move. The settings are the caller's
//                       input: ComposePortSettings.
//   fin_scene, fin_front, fin_speech_rows, fin_speech_bottom
//                       The friends finale's rows. Front and speech match the split route's (platform/3ds
//                       z_battlesplit.c, asrFinalePlace), float for float; the scene is this port's own
//                       staging; this module is the rule's one source:
//     scene   0 while any of the cast objects 1677..1685 but 1681 and 1684 has a live, visible instance with alpha
//             above 0: the cast at PC's heights, whoever arrives, walks or leaves. 53 once none has (Flowey's vines
//             have taken them): the captured friends centred. A whole number, never negative.
//     front   from the lowest sprite bottom of the cast whose y is in the view's lower half (1683, the fire hit, left
//             out; a box inside the view's columns), in native rows: the view's bottom less it, less 2 rows, floored,
//             at most scene, at least -127. An actor whose object has a drawn extent (ComposePortSettings.extents) is
//             its sprite's box that much wider on the left and the right and that much lower, in room units, for both
//             tests. An actor below the row it was made on (y past ystart: Sans leaving down through the floor) is
//             measured at ystart.
//     speech  -25 rows on the bottom panel while 1667 lives; -50 on the bottom while 1673 lives, unless the live 189
//             (the speech bubble) is the data's spr_blconbelow (it hangs below its speaker: the captured friends'
//             lines); otherwise scene on the top panel, or with a live 189 its anchor (scene for spr_blconbelow or a
//             bubble in the view's upper half, else front) capped so the bubble ends at row 238. The bubble's rows are
//             its sprite's box (its origin and scale; a flipped bubble's top is its far edge), and the rows never lift
//             that box's top above the panel's top: at least minus its top row, floored (0 for a top above the
//             view), and at least -127. fin_speech_bottom is 1 while the speech is on the bottom panel, else 0.
//   A finale lookup takes the first active, non-destroyed instance. Cast and bubble lookups include descendants;
//   crowd and Flowey presence use exact objects, like the composer's COUNT probes.
//   soul_drop           A battle entry's travelling SOUL:
//                       its rows down, round half up of share * (240 - L), whole rows, 0 to 240 - L. share is
//                       the legacy route's (platform/3ds z_battlesplit.c bsEShare, ported, not called): 1 at speed 0
//                       or less (snapped), else 1 - (its distance left to the target) / (the target's distance from its
//                       start), 0 once left >= all; the target is its mychoicex/mychoicey (a real or a whole number),
//                       else 17 moves of its speed from its start. The SOUL is the live instance of exactly the object
//                       the data names obj_transheart with the lowest id. None live yet (obj_battler's first frames,
//                       before it makes the SOUL): 0, the flight not started. No such object, or no route lift: no value.
//                       L is the route's rule: 0 when the target's row in the
//                       view ((target y - viewTop) / perPx, the SOUL's y once
//                       snapped) is at or under the seam
//                       (ComposePortSettings.seam, not 0), else ComposePortSettings.lift, the existing route's lift
//                       this frame. The place's lift alone is not the rule: CtrBattlesplit_entrySF
//                       zeroes it at the frame's begin, before the Step, so on the SOUL's first frame (obj_battler's
//                       Alarm_4 makes it in that Step) the place still holds the entry's band lift.
//   soul_rise           The same SOUL with the game below (stylus on; the route's part C):
//                       minus its rows up, round half up of share * L,
//                       0 to -L, from the
//                       same share, seam rule and settings as soul_drop. There L is the battle's lift on the bottom
//                       panel (the route's bsFDest for the group's place, made positive) and the seam the route's
//                       part C seam (BS_C_SEAM, 0 for a one-piece group: no seam test). Its only difference from
//                       the route is the rounding to whole rows (the route moves by share * L unrounded).
//   game_below          1 when the game was moved up from the bottom screen for this scene (the player's Game screen is
//                       Bottom: ComposePortSettings.movedUp), else 0. hg_on_bottom without the stylus.
//   caption_on, caption_rows
//                       A free-standing caption's lines, centred vertically on their panel.
//                       The writer is the one live instance whose site object is a
//                       caption's create-at row's (compose.h, "Which call created an instance", COMPOSE_CREATE_CAPTION;
//                       ComposePortSettings.declaration); none, or two, and there is no caption. Its page is laid out
//                       whole by ComposeCaption_lines, before and whatever its reveal: the lines are a function of the
//                       page's text and the writer's pen, never of the ink drawn so far, and nothing here calls a
//                       builtin or the RNG. The block runs from the first line with a letter's cell top (writingy, one
//                       vspacing a line) to the last one's cell bottom (a cell is TextUtils_lineStride of the writer's
//                       font times |vtextscale|), in native rows of the unshaken view: camera 0's size at the room's
//                       own view 0 place, never the camera's place now, so a shake the game draws stays in the picture
//                       (compose_port_probes.c captionView). caption_rows is 120 less the block's
//                       middle, round half up, whole rows: the dy of a plane
//                       whose rows are PC's ("dy": {"probe": "caption_rows"}), which keeps PC's x. caption_on is 1
//                       exactly when caption_rows is so worked out; else both are 0, and the row that waits for
//                       caption_on leaves the writer to its other rows (no anchor). No anchor for: language other than
//                       "en", vtext, a non-ASCII page, a \T (half size or typer), \C, \M, \z, \* or \> escape, a variable
//                       missing or of another type, a font index past the data's, no camera 0, or a room whose own
//                       view 0 is off, follows an instance or does not cover the room (no resting place to anchor to).
//                       The page is the writer's originalstring: a new page (its Other 10 or a "%" in its Draw) is laid
//                       out on the first sample after it, before its first letter is drawn at the writer's text speed.

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "compose.h"   // ComposeDrawnExtent
#include "runner.h"

// The player's settings the named probes read. The console fills it from its own state, as its adapter reads them
// (platform/3ds z_battlesplit.c bsTouchOn() and ctr_layout.h CtrLayout_autoUp()); the host recorder from its run
// input, where a Game screen of Bottom is always the move up (the host has no screen pair to refuse it).
//
// And the pack's drawn extents (compose.h, "Drawn extents"): the console lists them once a pack
// (Compose_drawnExtentRow), the host recorder from the pack it records for. None (NULL, 0): every cast actor is its
// sprite's box, as before the rows.
typedef struct {
    bool touchOn;   // the stylus setting is not Off
    bool movedUp;   // the game was moved up from the bottom screen for this battle
    bool routeLift; // `lift` holds the existing route's lift (the console's adapter); the host recorder has no route
    const ComposeDrawnExtent* extents;   // ascending by object, extentCount of them
    uint32_t extentCount;
    int32_t lift;   // with routeLift: the existing route's lift this frame, whole rows (minus its place's bottomDy)
    int32_t seam;   // with routeLift: the route's seam row this frame (CtrBattlesplit_seam), 0 for none
    float viewTop;  // with routeLift: the route's view top, room units, and room units a native row (its Bs's)
    float perPx;
#ifndef __3DS__
    // The open pack (NULL: none) and its row reader (the caller's Compose_createAtRow: this module links nothing of
    // compose.c): the create-at rows name the caption writers (caption_on, caption_rows). Either NULL: no caption.
    // A 3DS build keeps the frozen release's struct (its adapter fills it on every named sample): there the caption
    // asks the adapter for its accepted pack (ComposePort_captionDeclaration) and reads its rows with compose.c's reader.
    const ComposeDeclaration* declaration;
    bool (*createAtRow)(const ComposeDeclaration* declaration, uint32_t index, ComposeCreateAt* out);
#endif
} ComposePortSettings;

#ifdef __3DS__
// The adapter's accepted pack (NULL: none; platform/3ds/diag/ctr_m0b.inc, appended), for the caption's rows.
const ComposeDeclaration* ComposePort_captionDeclaration(void);
#endif

// The view the finale's rows are measured in, room units: camera 0 as the split route takes it at the frame's start
// (its width over 320 is a native row's height in room units, 2 without a camera).
typedef struct {
    float left, top, right, bottom;
} ComposeFinaleView;

typedef struct {
    float scene;        // fin_scene
    int8_t front;       // fin_front
    int8_t speechRows;  // fin_speech_rows
    bool speechBottom;  // fin_speech_bottom: the speech is on the bottom panel (1667 lives, or 1673 but for a friend's line)
} ComposeFinaleRows;

void ComposeFinale_view(Runner* runner, ComposeFinaleView* view);
// False: the view has no height (no rows to measure in); *rows is left as it was. `settings` gives the drawn extents
// (NULL: none).
bool ComposeFinale_rows(Runner* runner, const ComposePortSettings* settings, const ComposeFinaleView* view,
                        ComposeFinaleRows* rows);

// The base writer's walk over a whole page (its Draw event with stringpos at its end; z_writerfront.c's walk,
// the same steps for vtext 0 and language "en"): which lines, from 0, hold a letter that inks (any but ' ' and '#').
// "&" is the newline script (the left edge, the next line); a letter that would start past writingxend (greater by
// more than the VM's epsilon) goes first to the next line; a letter advances by spacing and the kerning (papyrus's
// with global.typer 18 before it, fnt 8's or fnt 9's after); "^" and a digit pause ("^0" draws the caret); "/" and "%"
// end the page. \R \G \W \Y \X \B \O \L \P \p (colours) and \E \F \S with their character move nothing. A non-ASCII
// byte or a \T \C \M \z \* \> escape: known false (first and last -1).
typedef struct {
    double writingx, writingxend, spacing;
    int32_t font;  // myfont
    bool typer18;  // global.typer is 18 (papyrus's kerning)
} ComposeCaptionPen;
typedef struct {
    bool known;
    int32_t first, last; // -1 for a page with no letter that inks
} ComposeCaptionLines;
void ComposeCaption_lines(const char* page, size_t len, const ComposeCaptionPen* pen, ComposeCaptionLines* out);
// caption_rows' value (above): true and *rows, or false (caption_on 0) with *rows as it was. *rowed: the pack has a
// caption's create-at row (false: neither caption probe is provided).
bool ComposeCaption_rows(Runner* runner, const ComposePortSettings* settings, int32_t* rows, bool* rowed);

// The named probe `name` (compose_named.h) this frame: true and its value, or false for a name this module does not
// provide (`lift`, or any name not in the list) or a value it cannot work out (the finale with no view height).
bool ComposePort_named(Runner* runner, const ComposePortSettings* settings, const char* name, float* value);
// The adapter's named-probe sample (ctr_m0b.inc). A play recipe (CTRPORT_ASG_ROLL) asks asgdrops first: G100's drop
// families (asg_drops.c), which hands every other name to the wrapped ComposePort_named.
#ifdef CTRPORT_ASG_ROLL
bool AsgDrops_named(Runner* runner, const ComposePortSettings* settings, const char* name, float* value);
#define COMPOSE_PORT_NAMED AsgDrops_named
#else
#define COMPOSE_PORT_NAMED ComposePort_named
#endif

// Composed UNDERTALE's admission catalog, terminated by a null pointer. This includes adapter-owned probes.
extern const char* const ComposePort_namedAdmission[];
// The same with the appended probes (asg_roll.c), which the adapter's m0bNamed walks on 3DS. A host build's catalog
// already lists both sets.
#ifdef __3DS__
extern const char* const ComposePort_namedAdmissionCaption[];
#else
#define ComposePort_namedAdmissionCaption ComposePort_namedAdmission
#endif

extern const char ComposePort_touchProbe[];

// The instance an INSTANCE or VAR probe is read from (compose.h, Compose_probeOneLive, "One live instance"): the live
// instances of exactly `object` (runner->instancesByExactObject[object]; live: active and not destroyed; children
// are not counted). `oneLive` is Compose_probeOneLive's answer for the probe.
//   COMPOSE_PORT_NO_INSTANCE  none live (or no such object): the probe is not there; *in is NULL.
//   COMPOSE_PORT_ONE          *in is the live one with the lowest instance id, the one the probe reads. Without
//                             `oneLive` that is the answer however many are live.
//   COMPOSE_PORT_MANY_LIVE    `oneLive`, and more than one is live: the sampler reads nothing and fails the probe
//                             (ComposeProbes.fault = 1 + slot); *in is NULL.
typedef enum { COMPOSE_PORT_NO_INSTANCE = 0, COMPOSE_PORT_ONE = 1, COMPOSE_PORT_MANY_LIVE = 2 } ComposePortPick;
ComposePortPick ComposePort_pick(Runner* runner, int32_t object, bool oneLive, Instance** in);
