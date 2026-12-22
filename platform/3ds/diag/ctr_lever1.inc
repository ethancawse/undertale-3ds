// ===[ lever1: turned fine runs (the draw path's UNDERTALE Old builds, CTRPORT_LEVER1) ]===
// Included at ctr_renderer.c's end. Asriel's star volley (G255, turn 12) draws some 140 stars a frame, in runs of one
// object with the same subimage, scale, colour, alpha and angle: runner.c's plain key (utkSameDraw) holds the angle's
// bits, so such a run is armed as a plain run. The star is an item smart smoothing knows is fine, so the run's proof is
// the fine runs' (__wrap_CtrUtk_plainReady), which refused any angle but +-0: firebreak's flames
// were upright, and the condition had no reason of its own. Each star then went the full way:
// drawInstanceNormally, the outer tables and, on the Split route, a bracket of its own.
//
//
// Armed by default (lever1.off is 0 in BSS), as the strips front is: a build without a compose_m0b_fastrow line (the
// playtest) runs the lever. A fastrow line arms it with bit 1048576 and disarms it without (read by the link wraps at
// this file's end from either chain the line comes by, the line passed on unchanged). Armed:
// - A: the proof takes an angle that isn't +-0 (LEVER1_ANGLE_REFUSED). Every later draw of the run is still the
//   sprite entry's whole choice for it, made by CtrFbr_plainAt inside the instance's draw context with the run's kept
//   arguments, angle included: fbrTakes, then aslFineSprite (ssFineDraw, aslFineDraw) or the full draw. Every table in
//   front decides on the item, scale, alpha and angle, which the key fixes, and on the position only through the split's
//   routing, which each later draw asks again with the kept angle (bsRunLeaves11f, m0bRunAsk). LEVER1_TURNED_PROVED
//   counts the proofs taken with an angle.
// - B: a turned run (runner.c's utflTurnKey: neighbours differing in the angle only) arms the same proof. Its later
//   draws go to CtrUtk_turnedAt, which stamps the page of utkRun's kept plain draw and, for a coarse item, emits it:
//   for a fine proof that draw is utkill's last, not this run's (no plain draw was reached; test_lever1.py's
//   turned-guard cases). So while a fine run the lever acts on is on, CtrUtk_turnedAt refuses at once (nothing done;
//   the runner ends the run and draws the instance the full way), counted LEVER1_TURNED_GUARD. Where the lever does
//   not act no proof with an angle is taken, so fbr.on is never set at a turned run's draw.
// - C: CtrFbr_plainBatch gives the whole batch back at once when the run's item spans tiles of its page: ssFineDraw
//   refuses every draw of it, and the loop's fbrFlame can only find a key aslPlan made, which aslPlan
//   never makes for such an item, or a draw out of view, whose full way leaves the same nothing (smartsprite's
//   SS_SHADOW 1 check). The draws then go to CtrFbr_plainAt one by one, as the batch's first refusal sent them, without
//   fbrSetup (some 620 instructions a batch) each time. Counted LEVER1_BATCH_SPANS. A turned run that does not span
//   skips fbrSetup too (LEVER1_SHAPED): it refuses any angle but +-0 after stamping the page, which the draw's own
//   aslFineDraw stamps alike.
// This applies only to runs the composer answers, on the Split route's composed
// frames (CtrM0b_lever1Answers, ctr_m0b_fast.inc: CtrM0b_batch's gate, the interval not refused, the applied layout
// Split and the split's own, not a moved fight, not a tall frame's group). Everywhere else (Original; a Split frame
// the composer does not answer) the proof refuses an angle and C and B stay off, as without the bit: there nothing
// answers a batch, so C's hand-back made the runner gather again from every star (utkRunBatch, up to 64 drawables
// each), which made Original's volley 2.2-2.7 ms a frame slower on the console. The answer is taken at the
// proof that sets fbr.on (lever1.run) and holds for that run's batches and draws. C also needs the runner's indexed
// batch (CtrUtk_batchAt, which the composer answers): the swarm's batches (utswDrawSpan) carry none, and the composer
// gives them back.
// R1: the calls gate (utaTakes, fbrTakes: aslFineSprite only in a frame after one with UTA_GATE_CALLS
// such calls) also ended every fine run on a frame after a light one: the proof refused once the gate had answered off
// (__wrap_CtrUtk_plainReady) and CtrFbr_plainAt refused a held draw it would answer off. On turn 12's birth ramp
// (runner frames 4790-4796, 22-69 gated calls a frame) that left every turned star the full way, each with its own
// front and bracket, and lever1 saved nothing there. The refusals were for the runner's sake: with nothing
// answering, each refused draw would cost it a gathered batch. A run the lever acts on has the composer answering its
// batches (m0bRunBatch takes every position), so it now goes through (LEVER1_GATE_THROUGH, lever1HeldThrough): its
// draws are still counted by fbrTakes and drawn its way (aslFineSprite with the gate on, the full draw with it off),
// exactly as the sprite entry draws them one by one, so the gate's count and every picture stay the same.
// One binary carries both arms. build.sh gives CTRPORT_LEVER1 to every draw path UNDERTALE Old build (the lab
// composite, the playtest; nolever1 is the control) and refuses it in a release; nothing here runs in a build without
// it, and the hooks in ctr_renderer.c expand to their old text there.
#define LEVER1_TEXT __attribute__((noinline, noipa, section(".text_lever1")))
#define LEVER1_RO __attribute__((section(".rodata_lever1")))
#if !defined(CTRPORT_DRAWPATH)
#error "CTRPORT_LEVER1 reads settings.ini's fastrow line through the draw path's link (CTRPORT_DRAWPATH)"
#endif
static struct {
#if !defined(CTRPORT_M0B_T1)
    uint8_t off;     // 1: a fastrow line without bit 1048576 disarmed the lever (0, armed, with no fastrow line)
#else
    // The release form (CTRPORT_M0B_T1): relreset's lever, the bit arms it and no line leaves
    // it disarmed. The spikestars armed default and the stars are in lab and -pt builds only.
    uint8_t on;      // fastrow bit 1048576
#endif
    uint8_t given;   // 1: the bit came from an --ini line, which settings.ini's line no longer changes
    uint8_t run;     // the fine run on (fbr.on) was proved with the bit on, the composer answering its batches
    uint8_t said;    // the first count's line is written
    int32_t from;    // the runner frame of the first count since the last line (0: none)
    int32_t last;    // the runner frame of the latest count
    const Runner* runner; // the runner of the latest count: its frame is the report's (CtrLever1_flush)
    struct {
        int32_t from, last;
        uint32_t proved, spans, guard;
    } held; // the block before the window, its line said after the window's (lever1Hold)
    uint32_t proved; // LEVER1_TURNED_PROVED
    uint32_t spans;  // LEVER1_BATCH_SPANS
    uint32_t guard;  // LEVER1_TURNED_GUARD
} lever1 __attribute__((section(".bss_lever1,\"aw\",%nobits @")));
#ifndef CTRPORT_LEVER1_RELEASE // labkeys: lever1 strings; a release reads no lab key ("Lab keys in a release")
static const char lever1Key[] LEVER1_RO = " compose_m0b_fastrow = %d"; // fastrow-bits: 1048576
static const char lever1ArmLine[] LEVER1_RO = "lever1: fastrow %d: turned fine runs %s (%s)\n";
static const char lever1On[] LEVER1_RO = "on";
static const char lever1Off[] LEVER1_RO = "off";
static const char lever1Given[] LEVER1_RO = "--ini";
static const char lever1File[] LEVER1_RO = "settings.ini";
#endif
static const char lever1Line[] LEVER1_RO =
    "lever1: runner frames %d-%d: LEVER1_TURNED_PROVED %u, LEVER1_BATCH_SPANS %u, LEVER1_TURNED_GUARD %u\n";
static const char lever1First[] LEVER1_RO = "lever1: first count at runner frame %d\n";

// The blocks of runner frames the count lines cover: 256 frames each (frame / 256), but for turn 12's frames 4790-4806
// (df4800-4803 and the frames around them), a block of their own, and 4807-4863 another, so one line holds exactly the
// window's counts and no line is written inside it: the block before the window is held at the window's first count
// and said, then the window's, at the first count or report after it. (A line every 256 frames from the first count
// fell on runner frame 4802 itself, the graded frame, in the lever arm only: Azahar, Original, first count at 1359.)
static LEVER1_TEXT int32_t lever1Block(int32_t frame) {
    if (frame >= 4790 && 4807 > frame) return -1;
    if (frame >= 4807 && 4864 > frame) return -2;
    return frame >> 8;
}

static LEVER1_TEXT void lever1Emit(int32_t from, int32_t last, uint32_t proved, uint32_t spans, uint32_t guard) {
    bool window = lever1Block(from) == -1;
    logInfo(lever1Line, window ? 4790 : (int) from, window ? 4806 : (int) last, (unsigned) proved, (unsigned) spans, (unsigned) guard);
}

// The lines of the counts since the last one, if any: the held block's, then the current block's (the frames of their
// first and latest counts, or the window's own 4790-4806 for its block, whichever of its frames counted).
static LEVER1_TEXT void lever1Say(void) {
    if (lever1.held.from != 0) {
        lever1Emit(lever1.held.from, lever1.held.last, lever1.held.proved, lever1.held.spans, lever1.held.guard);
        lever1.held.from = 0;
    }
    if (lever1.from == 0) return;
    lever1Emit(lever1.from, lever1.last, lever1.proved, lever1.spans, lever1.guard);
    lever1.proved = lever1.spans = lever1.guard = 0;
    lever1.from = 0;
}

// The window's first count: the counts before it wait, unsaid, until the window's block is said after it.
static LEVER1_TEXT void lever1Hold(void) {
    lever1.held.from = lever1.from, lever1.held.last = lever1.last;
    lever1.held.proved = lever1.proved, lever1.held.spans = lever1.spans, lever1.held.guard = lever1.guard;
    lever1.proved = lever1.spans = lever1.guard = 0;
    lever1.from = 0;
}

// Asked before a count is added, at the frame it belongs to: a line at the first count (so a run shows it was armed),
// and at the first count of each new block, the line of the blocks before (held at the window's first count).
static LEVER1_TEXT void lever1Report(const CtrRenderer* r) {
    int32_t frame = r->base.runner != nullptr ? r->base.runner->frameCount : 0;
    lever1.runner = r->base.runner;
    if (lever1.said == 0) {
        lever1.said = 1;
        logInfo(lever1First, (int) frame);
    }
    if (lever1.from != 0 && lever1Block(frame) != lever1Block(lever1.from)) {
        if (lever1Block(frame) == -1) {
            lever1Hold();
        } else {
            lever1Say();
        }
    }
    if (lever1.from == 0) lever1.from = frame != 0 ? frame : 1;
    lever1.last = frame;
}

// The composer's report (m0bFastReport, at the fight's report lines and its end): the counts since the last line, so
// the last block is never left unsaid. Not while the runner's own frame, now, is in the window: its
// block's line comes after it (the runs' latest tick, m0bRuns.frame, can be a frame behind).
void CtrLever1_flush(void);
#if !defined(CTRPORT_M0B_T1)
static void lever1StarsSay(void); // (lever1 stars, diag/ctr_lever1_stars.inc)
#endif
LEVER1_TEXT void CtrLever1_flush(void) {
    if (lever1.runner != nullptr && lever1Block(lever1.runner->frameCount) != -1) lever1Say();
#if !defined(CTRPORT_M0B_T1)
    lever1StarsSay();
#endif
}

// The composer's gate for the runner's batches (z_battlesplit.c's unit; CTRPORT_LEVER1 builds only).
bool CtrM0b_lever1Answers(const Renderer* renderer);

// Whether the lever acts on a run proved now: the bit, and the composer answering the run's batches.
static LEVER1_TEXT bool lever1Turns(const CtrRenderer* r) {
#if !defined(CTRPORT_M0B_T1)
    return lever1.off == 0 && CtrM0b_lever1Answers(&r->base);
#else
    return lever1.on != 0 && CtrM0b_lever1Answers(&r->base);
#endif
}

// The proof that set fbr.on: the lever acts on that run (B, C, LEVER1_SHAPED).
static LEVER1_TEXT bool lever1Run(void) {
    return lever1.run != 0;
}

// B: CtrUtk_turnedAt's refusal while a fine run the lever acts on is on.
static LEVER1_TEXT bool lever1Guard(const CtrRenderer* r) {
    if (lever1.run == 0 || !fbr.on) return false;
    lever1Report(r);
    lever1.guard++;
    return true;
}

// A: a fine run proved (fbr.on set). An angle that isn't +-0 got here only through lever1Turns, so it is counted
// without asking again; an upright run asks.
static LEVER1_TEXT void lever1Proved(const CtrRenderer* r, float angleDeg) {
    if ((fbrBits(angleDeg) << 1) == 0) {
        lever1.run = lever1Turns(r) ? 1 : 0;
        return;
    }
    lever1.run = 1;
    lever1Report(r);
    lever1.proved++;
}

// C: true when ssFineDraw refuses every draw of the run's item (ssFineDraw's test, SS_SHADOW 0: the item and its page as
// it reads them, then ssSpansTiles), in the runner's indexed batch.
extern const int32_t* CtrUtk_batchAt;
static LEVER1_TEXT bool lever1BatchNone(const CtrRenderer* r) {
    if (lever1.run == 0 || CtrUtk_batchAt == nullptr) return false;
    const DataWin* dw = r->base.dataWin;
    int32_t tpagIndex = fbr.tpagIndex;
    if (0 > tpagIndex || (uint32_t) tpagIndex >= r->originalTpagCount || dw->tpag.count <= (uint32_t) tpagIndex) return false;
    const TexturePageItem* tpag = &dw->tpag.items[tpagIndex];
    if (0 > tpag->texturePageId || r->textures.pageCount <= (uint32_t) tpag->texturePageId) return false;
    const CtrPage* page = &r->textures.pages[tpag->texturePageId];
    if (!(page->layoutKnown && page->tileW > 0 && page->tileH > 0 && (page->tilesX != 1 || page->tilesY != 1) && ssSpansTiles(page, tpag))) {
        return false;
    }
    lever1Report(r);
    lever1.spans++;
    return true;
}

// R1 (d): the runner batch being drawn holds its groups to one side (CtrLever1_batch), so its held draws may go the
// full way under the group's one bracket. 0: the batch was grouped as before R1.
static uint8_t lever1Sided __attribute__((section(".bss_lever1,\"aw\",%nobits @")));

// R1: CtrFbr_plainAt's held draw that the gate answers off (LEVER1_HELD_REFUSAL, a tail call). Not a run the lever acts
// on, or a batch grouped without the side rule (the gate looked on at its start, CtrLever1_batch): refused, as before
// R1. Else the draw goes CtrFbr_plainAt's own way: fbrTakes counts it (and here answers no, so it is the full draw),
// the same calls as the sprite entry's.
static LEVER1_TEXT bool lever1HeldThrough(Renderer* renderer, float x, float y) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
    if (lever1.run == 0 || lever1Sided == 0) return false;
    if (fbrTakes(r)) {
        fbrFineSprite(renderer, fbr.tpagIndex, x, y, fbr.originX, fbr.originY, fbr.xscale, fbr.yscale, fbr.angleDeg, fbr.color, fbr.alpha);
    } else {
        CtrGameover_drawSprite(renderer, fbr.tpagIndex, x, y, fbr.originX, fbr.originY, fbr.xscale, fbr.yscale, fbr.angleDeg, fbr.color, fbr.alpha);
    }
    return true;
}

// R1 (d), the runs' brackets (m0bRunBatch's join, ctr_m0b_fast.inc: LEVER1_RUN_SIDE). The sprite entry gives each star
// a bracket, and the draw path moves it by the projection where its ink leaves the moved viewport (dpWhereAt,
// DP_HOW_WHOLE) and by the viewport's corner elsewhere; a run's group draws under one bracket of the union box. So where
// the held draws go the full way, a group holds only positions of one side (CtrDrawpath_outOf, the draw path's own
// rule): the union of inside boxes is inside and of outside boxes outside, and each bracket gets the set each of its
// stars gets alone. (Without it, one group of 23 stars, its union out from star 21, moved stars 0-20 by the projection:
// runner frame 4794, 2 pixels one step off Original; t12r1 results section 5.)
// CtrLever1_batch, at each batch's start: the side rule holds for the batch when the lever acts on the run and the gate
// answers off (CtrFbr_plainAt's own test, read without counting: the gate as it stands this frame, or as the frame's
// first counted call would set it), i.e. wherever a held draw would go through lever1HeldThrough. Whether a draw is
// held can't be known at the batch's start: the hold opens inside the batch, at a linear run's end (the add-hold's
// ADD_HOLD_HELD, set by the draws themselves). r1-p5 asked it there and refused 22 positions a frame at runner frames
// 4790-4794. So it isn't asked; a gate-off frame is a light one, where the side test is cheap.
// Where the gate is on, the groups are lever1's as before R1 (its pictures: lever1 p8e; r1-p2's records at
// runner frames 4797-4803), and a held draw found under a batch grouped that way is refused (lever1HeldThrough).
// CtrLever1_side: -1 where the rule doesn't hold (joined as before); else 1 out, 0 inside. open: the position opens a
// group (the draw path works out the moved view from its move), else it joins the open one (the view kept).
void CtrLever1_batch(const Renderer* renderer);
LEVER1_TEXT void CtrLever1_batch(const Renderer* renderer) {
    const CtrRenderer* r = (const CtrRenderer*) renderer;
#ifdef CTRPORT_ASG_PROBE
    uint32_t need = utaGateProbe;
    bool gated = !utaOff;
#else
    uint32_t need = UTA_GATE_CALLS;
    bool gated = true;
#endif
    lever1Sided = lever1.run != 0 && gated && !(fbrGateFrame == r->frame ? fbrGateOn != 0 : fbrGateCalls >= need);
}
int32_t CtrLever1_side(const Renderer* renderer, const CtrPlaceDraw* c, const CtrPlaceMove* mv, bool open);
LEVER1_TEXT int32_t CtrLever1_side(const Renderer* renderer, const CtrPlaceDraw* c, const CtrPlaceMove* mv, bool open) {
    if (lever1Sided == 0) return -1;
    return (int32_t) CtrDrawpath_outOf(renderer, c, mv, open);
}
#if defined(CTRPORT_TWOCAM)
// The camera route's batch (diag/ctr_m0b_twocam.inc, m0bTcBatch): CtrLever1_batch at its start, as m0bRunBatch's, and
// whether the side rule holds, so its runs group as the route without cameras groups them (m0bTcRunGroup).
bool CtrLever1_sided(const Renderer* renderer);
__attribute__((noinline, noipa, section(".text_twocam"))) bool CtrLever1_sided(const Renderer* renderer) {
    CtrLever1_batch(renderer);
    return lever1Sided != 0;
}
#endif

// The arm. A run's --ini line wins over settings.ini's, whichever comes first: main applies the --ini lines at start,
// and battlesplit reads the file when its setting is first asked (bsReadSettings), maybe later.
#ifndef CTRPORT_LEVER1_RELEASE // labkeys: lever1 arm; a release (CMake's CTRPORT_LEVER1_RELEASE) reads no lab key
#if !defined(CTRPORT_M0B_T1)
static void lever1StarsArm(int p); // (lever1 stars: fastrow bit 2097152, with this one)
#endif
static LEVER1_TEXT void lever1Arm(const char* line, uint8_t given) {
    int p;
    if (sscanf(line, lever1Key, &p) != 1 || lever1.given > given) return;
    lever1.given = given;
#if !defined(CTRPORT_M0B_T1)
    lever1.off = (p & 1048576) == 0 ? 1 : 0;
    lever1StarsArm(p);
    logInfo(lever1ArmLine, p, lever1.off == 0 ? lever1On : lever1Off, given != 0 ? lever1Given : lever1File);
#else
    lever1.on = (p & 1048576) != 0 ? 1 : 0;
    logInfo(lever1ArmLine, p, lever1.on != 0 ? lever1On : lever1Off, given != 0 ? lever1Given : lever1File);
#endif
}
#else
#define lever1Arm(line, given) ((void) (line), (void) (given)) // lever1 stays off: the adapter says the fastrow line
#endif

// An --ini line: z_smalltext.c's call of battlesplit's link of the --ini chain (CMakeLists.txt's CTRPORT_LEVER1 wraps).
// The fastrow line goes on to the adapter, which ignores this bit.
bool __real_CtrArgui_chainOverrideBattlesplit(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
bool __wrap_CtrArgui_chainOverrideBattlesplit(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps);
LEVER1_TEXT bool __wrap_CtrArgui_chainOverrideBattlesplit(CtrDisplaySettings* settings, const char* line, CtrDisplayCaps caps) {
    lever1Arm(line, 1);
    return __real_CtrArgui_chainOverrideBattlesplit(settings, line, caps);
}

// A settings.ini line (a run with no --ini: the card's .3dsx, Azahar). z_battlesplit.c's bsReadFile hands every line of
// the file to the adapter (CtrM0b_file, in its own unit, so no wrap reaches it) and then to the draw path's link,
// which is in this unit: z_battlesplit.c's calls of it come here (BS_M0B_FILE; also BS_M0B_INI's, for an --ini line
// the adapter did not take, and CtrM0b_ini's " drawpath = 257", neither of them a fastrow line).
bool __real_CtrDrawpath_ini(const char* line);
bool __wrap_CtrDrawpath_ini(const char* line);
LEVER1_TEXT bool __wrap_CtrDrawpath_ini(const char* line) {
    lever1Arm(line, 0);
    return __real_CtrDrawpath_ini(line);
}
