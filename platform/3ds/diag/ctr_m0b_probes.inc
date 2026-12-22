// The probes arm (compose_m0b = 8): a COVERAGE arm, never a timing or cost arm. Included by ctr_m0b.inc.
//
// What it is for: the declarations say the game's state with operators (compose.h, layout revisions 10 and 11), and
// the console's sampler must give the composer the same samples, with the same statuses and at the same points of
// the frame, as the host recorder gives it from the PC game. This arm shows
// what the console's sampler and the composer make of a running fight, frame by frame, and nothing else:
//   - every frame of an admitted scene is sampled and given to Compose_frame, then sampled again after the Draw and
//     given to Compose_endFrame, exactly as a composed frame is; but no draw is answered. The existing route draws
//     the frame, so the arm runs wherever the Split runs, whatever that route's layout;
//   - the log says, only when it changes: each sampled probe's value or status at its own point (an END probe after
//     the Draw, any other before it), each worked-out probe's value (COND, GLATCH, SET, ROWS, LATCHED; an END one from
//     a second Compose_frame that takes the end pass's samples as a held frame's, which is how compose.h says an END
//     probe reads in a frame), the composer's lift and phase, the existing route's own state beside them (its lift,
//     its whole-screen turn), and how many instances of each object are alive; and at the frame's end, each probe
//     sampled with the frame that reads otherwise after the Draw ("^slot=": a Draw event wrote it);
//   - a host script lines the streams up: a probe against the route's state where the
//     route has one, a probe's edge against the game event's frame where it has none.
// What it is not: evidence of any cost (it logs every frame and runs the frame's composer work twice); evidence of a
// picture (the existing route drew it); a run with holds (a hold that is asked is logged and not honoured: the game
// runs on, so after the first one the phase machine is no evidence, while the probes still are).
// A probe the adapter does not provide reads a stand-in here, said on its header line and with a star on every
// value: a NAMED probe that compose_named.h does not list (0). Whatever reads a starred probe
// is not checkable in this arm; the host script leaves it out. A PRESS is the real one (the runner's hook after
// Begin Step, m0bPress), so an interval with one has its end line written from that hook; damage_number_gone is the
// game's own writer's on every frame here, since no hold is honoured and no held frame asks the port's copy.
#include <stdarg.h>

// ctr_log.c's, in a composer build alone. Declared here and not in ctr_log.h, which is one of the texture tool's
// pinned sources (tools/release/test_texprep_pin.py).
void CtrLog_droppedTotals(uint32_t* lines, uint32_t* bursts);

#define M0BP_LINE 420
#define M0BP_WORKED 16u  // a worked-out probe with a value
#define M0BP_NONE 17u    // a worked-out probe with none
#define M0BP_UNKNOWN 18u // the frame was not composed: nothing is known of a worked-out probe

typedef struct M0bProbeLog {
    ComposeFrame held; // the end pass's samples as a held frame's: the END probes as Compose_endFrame worked them out
    ComposeProbeSpec spec[COMPOSE_MAX_PROBES];
    uint32_t count;
    uint64_t ends, worked, stand; // by slot: an END probe, a worked-out one, one that reads a stand-in
    uint64_t said;                // by slot: the log has a value for it
    float value[COMPOSE_MAX_PROBES];
    uint32_t instance[COMPOSE_MAX_PROBES];
    uint8_t state[COMPOSE_MAX_PROBES]; // M0B_S_*, or M0BP_*
    int32_t frameSaid[6];         // the frame line's own words as last said: status, lift, phase, phase frame, route lift, whole turn
    int32_t endSaid[4];           // the end line's: hold, the held frame's status, the latch's two halves
    uint16_t* live;               // by object: the live count the log last said
    uint8_t* named;               // by object, a bit: the log has its name
    uint32_t objects;
    uint32_t frames, faults, holds, notOk;
    uint32_t drawn;               // samples with the frame that read otherwise after the frame's Draw
    uint32_t lines[4];            // lines written: frame (F), end (E), counts (N), any other of the open line's kind
    uint32_t dropAt[2];           // the log writer's drop totals (lines, bursts) at the report before this interval's
    uint32_t liftFrames, liftDiffer; // composed frames of a split scene, and those whose lift is not the route's
    uint32_t liftSettle;          // more of those, from a first frame with no flight until the two agree
    bool liftSettling;
    int used;
    char head[40];
    char line[M0BP_LINE];
} M0bProbeLog;

// The open line, written. Each written line is counted by its kind: the log writer may drop a line when it falls
// behind (it says how many, of every kind, in a warning of its own), and the report's counts say how many of each
// kind a whole log holds.
static M0B_CODE void m0bpFlush(M0bProbeLog* g) {
    if (g->used > 0) {
        logInfo("%s%s\n", g->head, g->line);
        g->lines[g->head[5] == 'F' ? 0 : g->head[5] == 'E' ? 1 : g->head[5] == 'N' ? 2 : 3]++;
    }
    g->used = 0;
    g->line[0] = '\0';
}

// One more word of the open line. A full line is written and the next starts with the same head.
static M0B_CODE void m0bpWord(M0bProbeLog* g, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
static M0B_CODE void m0bpWord(M0bProbeLog* g, const char* fmt, ...) {
    if (g->used > M0BP_LINE - 64) m0bpFlush(g);
    va_list args;
    va_start(args, fmt);
    int n = vsnprintf(g->line + g->used, (size_t) (M0BP_LINE - g->used), fmt, args);
    va_end(args);
    if (n > 0) g->used += n < M0BP_LINE - g->used ? n : M0BP_LINE - g->used - 1;
}

static M0B_CODE void m0bpHead(M0bProbeLog* g, char point, const M0b* m, const Runner* runner) {
    m0bpFlush(g);
    snprintf(g->head, sizeof(g->head), "m0bp %c %u %d:", point, (unsigned) m->epoch, (int) runner->frameCount);
}

// A slot's word when what it reads has changed: "slot=value", with "@id" for an instance's and "*" for a stand-in;
// "slot=~I", "~U", "~X" for a sample that is not there (no instance, no value yet, no index); "slot=!N", "!V", "!P",
// "!A", "!M" for a fault (no number, no variable, no provider, two variables of the name in the scope, more than one
// live instance of a one-live probe's object); "slot=~" for a worked-out probe with no value and "slot=?" in a frame
// that was not composed.
static const char m0bpNames[M0B_S_COUNT + 1] = "0IP?UNXVAM"; // by status code (the recorder's codes)
static M0B_CODE void m0bpSlot(M0bProbeLog* g, uint32_t slot, uint32_t state, float value, uint32_t instance) {
    uint64_t bit = (uint64_t) 1 << slot;
    bool valued = state == M0B_S_SAMPLED || state == M0BP_WORKED;
    if (!valued) value = 0.0f, instance = 0;
    if ((g->said & bit) != 0 && g->state[slot] == state && memcmp(&g->value[slot], &value, sizeof(value)) == 0 && g->instance[slot] == instance)
        return;
    g->said |= bit;
    g->state[slot] = (uint8_t) state;
    g->value[slot] = value;
    g->instance[slot] = instance;
    if (valued && instance != 0) m0bpWord(g, " %u=%.9g@%u%s", (unsigned) slot, (double) value, (unsigned) instance, (g->stand & bit) != 0 ? "*" : "");
    else if (valued) m0bpWord(g, " %u=%.9g%s", (unsigned) slot, (double) value, (g->stand & bit) != 0 ? "*" : "");
    else if (state == M0BP_NONE) m0bpWord(g, " %u=~", (unsigned) slot);
    else if (state >= M0BP_UNKNOWN || state == M0B_S_NEVER) m0bpWord(g, " %u=?", (unsigned) slot);
    else m0bpWord(g, " %u=%c%c", (unsigned) slot, m0bRuleFault(state) ? '!' : '~', m0bpNames[M0B_S_COUNT > state ? state : M0B_S_NEVER]);
}

// A stand-in for a probe with no provider on this tree (the file's head says which and why).
static M0B_CODE uint32_t m0bpStandIn(M0b* m, const Runner* runner, uint32_t slot, const ComposeProbeSpec* spec, float* v) {
    M0bProbeLog* g = m->log;
    (void) runner;
    (void) spec;
    if (g == nullptr) return M0B_S_NO_PROVIDER;
    g->stand |= (uint64_t) 1 << slot;
    *v = 0.0f;
    return M0B_S_SAMPLED;
}

// The scene's header: one line a probe, by what Compose_probeSpec says of it, then the arm's own word.
static M0B_CODE void m0bpAdmit(M0b* m, const Bs* bs, const Runner* runner) {
    const DataWin* dw = runner->dataWin;
    M0bProbeLog* g = m->log;
    if (g == nullptr) {
        g = (M0bProbeLog*) calloc(1, sizeof(M0bProbeLog));
        if (g != nullptr) {
            g->objects = dw->objt.count;
            g->live = (uint16_t*) calloc(g->objects + 1u, sizeof(uint16_t));
            g->named = (uint8_t*) calloc(g->objects / 8u + 1u, 1);
        }
        if (g == nullptr || g->live == nullptr || g->named == nullptr) {
            logInfo("m0bp: no memory for the probes arm: off\n");
            m->admitted = false;
            return;
        }
        m->log = g;
    }
    m0bpFlush(g);
    g->count = m->admitted ? m->admission.probeCount : 0;
    if (g->count > COMPOSE_MAX_PROBES) g->count = COMPOSE_MAX_PROBES;
    g->ends = g->worked = g->stand = g->said = 0;
    memset(g->frameSaid, 0x7F, sizeof(g->frameSaid));
    memset(g->endSaid, 0x7F, sizeof(g->endSaid));
    logInfo("m0bp scene room %d group %d stage %u layout %d: route %d reason %d detail %u, %u probes, composer layout revision %u\n",
            (int) bs->room, (int) bs->group, (unsigned) m->stage, (int) bs->layout, (int) m->admission.route, (int) m->admission.reason,
            (unsigned) m->admission.detail, (unsigned) g->count, (unsigned) COMPOSE_LAYOUT_REV);
    for (uint32_t slot = 0; g->count > slot; slot++) {
        ComposeProbeSpec* s = &g->spec[slot];
        memset(s, 0, sizeof(*s));
        if (!Compose_probeSpec(m->admission.interval, slot, s)) continue;
        uint64_t bit = (uint64_t) 1 << slot;
        if ((s->sample & COMPOSE_SAMPLE_END) != 0 || s->kind == COMPOSE_PROBE_PRESS) g->ends |= bit;
        if (!m0bRuleSampledAt(s->kind, s->sample, true)) g->worked |= bit;
        bool stand = (g->worked & bit) == 0 && !m0bRuleSampler(s->kind, m0bNamed(s->name));
        logInfo("m0bp slot %u: kind %d sample %d anchor %d object %d index %d by %d press %d key %d name %s%s\n", (unsigned) slot, (int) s->kind,
                (int) s->sample, (int) s->anchor, (int) s->object, (int) s->index, (int) s->indexProbe, (int) s->press, (int) s->key, s->name,
                stand ? " STAND-IN" : "");
    }
    if (m->admitted)
        logInfo("m0b: mode %d is the probes arm, a COVERAGE arm: the existing route draws every frame, each frame is sampled twice and "
                "logged, and its time is no evidence of any cost\n", (int) m0bMode);
}

// How many instances of each object are alive, said when it changes (an object's name the first time).
static M0B_CODE void m0bpCounts(M0b* m, const Runner* runner) {
    M0bProbeLog* g = m->log;
    const DataWin* dw = runner->dataWin;
    if (runner->instancesByExactObject == nullptr) return;
    uint32_t n = dw->objt.count > g->objects ? g->objects : dw->objt.count;
    bool open = false;
    for (uint32_t o = 0; n > o; o++) {
        uint32_t count = m0bLiveCount(runner, o);
        if (count > 0xFFFFu) count = 0xFFFFu;
        if (count == g->live[o]) continue;
        if ((g->named[o >> 3] >> (o & 7u) & 1u) == 0) {
            g->named[o >> 3] |= (uint8_t) (1u << (o & 7u));
            if (open) m0bpFlush(g);
            logInfo("m0bp O %u %s\n", (unsigned) o, dw->objt.objects[o].name != nullptr ? dw->objt.objects[o].name : "?");
        }
        if (!open) m0bpHead(g, 'N', m, runner);
        open = true;
        g->live[o] = (uint16_t) count;
        m0bpWord(g, " %u=%u", (unsigned) o, (unsigned) count);
    }
    if (open) m0bpFlush(g);
}

static M0B_CODE void m0bpOwn(M0bProbeLog* g, int32_t* said, const char* name, int32_t now) {
    if (*said == now) return;
    *said = now;
    m0bpWord(g, " %s=%d", name, (int) now);
}

// The frame's start: sampled, composed (no draw is answered), and said. True: a frame end is owed.
// The split frame's kind as the existing route's box follow takes it (m0bfFrame, below, makes it at the room draw's
// start in the probes arm and for the lift log), and the lift log's own state.
typedef struct {
    const Bs* bs;
    int32_t room, group;
    int16_t upC;      // a part C flight's lift, as the Step before the frame found it (the frame's start takes it)
    bool first, hand; // the follow's first frame; one handed over from an entry's flight
    uint32_t frames, lines;
    char said[224];
} M0bLiftLog;
static M0bLiftLog m0bf;
static uint8_t m0bLift;

static M0B_CODE bool m0bpFrame(M0b* m, Bs* bs, Runner* runner) {
    M0bProbeLog* g = m->log;
    if (g == nullptr) return false;
    g->frames++;
    for (uint32_t again = 0; 2u > again; again++) {
        if (m0bhHold.heldPass == 0) m0bSample(m, bs, runner, false); // a held frame: the samples its hold was decided on
        else if (m0bhPresent == M0BH_SHOWS_COPY) { // but for a PRESENTATION probe: the copy's value for this pass (m0bViews)
            for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
                ComposeProbeSpec spec;
                if (m->status[slot] == M0B_S_SAMPLED && Compose_probeSpec(m->admission.interval, slot, &spec) &&
                    (spec.sample & COMPOSE_SAMPLE_PRESENTATION) != 0)
                    m->probes.value[slot] = m0bRulePresentHeld(m0bhPresentLeft, m0bhHold.passes + 1u);
            }
        }
        Compose_frame(m->admission.interval, &m->settings, &m->probes, &m->latch, m->epoch + 1u, &m->frame); m0bReactObjects(&m->frame);
        if (m->lingers && again == 0) Compose_lingerStep(&m->pool, &m->frame);
        // The scene's next stage is asked for: admitted, and this frame is its first.
        if (m->frame.status != COMPOSE_FRAME_STAGE || again != 0) break;
        m->stage++;
        m0bAdmit(m, bs, runner);
        if (!m->admitted) return false;
    }
    m->epoch++;
    bool ok = m->frame.status == COMPOSE_FRAME_OK && m->frame.route == COMPOSE_ROUTE_COMPOSED;
    if (!ok) g->notOk++;
    if (m->probes.fault != 0) g->faults++;
    m0bpCounts(m, runner);
    m0bpHead(g, 'F', m, runner);
    m0bpOwn(g, &g->frameSaid[0], "status", (int32_t) m->frame.status * 16 + (int32_t) m->frame.route);
    if (m->probes.fault != 0) m0bpWord(g, " fault=%u", (unsigned) m->probes.fault);
    for (uint32_t slot = 0; g->count > slot; slot++) {
        uint64_t bit = (uint64_t) 1 << slot;
        if ((g->ends & bit) != 0) continue;
        if ((g->worked & bit) == 0) m0bpSlot(g, slot, m->status[slot], m->probes.value[slot], m->probes.instance[slot]);
        else if (!ok) m0bpSlot(g, slot, M0BP_UNKNOWN, 0.0f, 0);
        else m0bpSlot(g, slot, (m->frame.probeHave & bit) != 0 ? M0BP_WORKED : M0BP_NONE, m->frame.probe[slot], 0);
    }
    if (ok) {
        m0bpOwn(g, &g->frameSaid[1], "lift", m->frame.next.lift);
        m0bpOwn(g, &g->frameSaid[2], "phase", m->frame.phase);
        if (m->frame.phase != 0) m0bpOwn(g, &g->frameSaid[3], "t", m->frame.phaseT);
    }
    // The self-check of the composer's own lift: its lift in force against the existing route's, every composed frame
    // of a scene this tree splits (the route's frame clear has just made its lift). The first differences are said.
    // Counted apart: the frames from a first frame with no flight before it (a battle entered with none, another
    // group in the same split) until the two agree. The route takes the wanted lift at once there, and a composer's
    // track that starts from the flight's landing moves to it at the follow's rate.
    if (ok && bs != m0bPlain) {
        g->liftFrames++;
        if (m0bf.first && !m0bf.hand) g->liftSettling = true;
        if (m->frame.next.lift == -bs->place.bottomDy) {
            g->liftSettling = false;
        } else if (g->liftSettling) {
            g->liftSettle++;
        } else {
            if (8u > g->liftDiffer)
                logInfo("m0bc: room %d group %d game frame %d: the composer's lift %d, the existing route's %d\n", (int) bs->room,
                        (int) bs->group, (int) runner->frameCount, (int) m->frame.next.lift, (int) -bs->place.bottomDy);
            g->liftDiffer++;
        }
    }
    // The existing route's own state for the frame, beside the composer's.
    m0bpOwn(g, &g->frameSaid[4], "route", -bs->place.bottomDy);
    m0bpOwn(g, &g->frameSaid[5], "turn", bs->turn14);
    m0bpFlush(g);
    return ok;
}

// The frame's end, over the end's samples (m0bEnd took them; a PRESS came with the Step's Begin Step):
// Compose_endFrame, and the END probes said. A hold that is asked is not honoured.
static M0B_CODE uint32_t m0bpEnd(M0b* m, Bs* bs, Runner* runner, ComposeLatch* asked) {
    M0bProbeLog* g = m->log;
    (void) bs;
    if (g == nullptr) return 0;
    ComposeLatch next;
    uint32_t hold = Compose_endFrame(&m->frame, &m->probes, &next);
    *asked = next; // the latch as the composer left it: a hold that is honoured goes on from it (m0bEndDecide)
    if (hold == COMPOSE_END_HOLD) g->holds++;
    // The END probes as that call worked them out: compose.h has them read so in a held frame's Compose_frame, which
    // takes the same samples and the latch that call left. Its answer is read for the END slots and dropped.
    ComposeLatch held = next;
    held.flags |= COMPOSE_LATCH_HELD;
    Compose_frame(m->admission.interval, &m->settings, &m->probes, &held, m->epoch, &g->held);
    bool ok = g->held.status == COMPOSE_FRAME_OK && g->held.route == COMPOSE_ROUTE_COMPOSED;
    // The game runs on: the latch goes on as one that is not held, so the game's own latches step with its Steps.
    next.flags = (uint8_t) (next.flags & ~COMPOSE_LATCH_HELD);
    m->latch = next;
    m0bpHead(g, 'E', m, runner);
    m0bpOwn(g, &g->endSaid[0], "hold", (int32_t) hold);
    m0bpOwn(g, &g->endSaid[1], "held", (int32_t) g->held.status * 16 + (int32_t) g->held.route);
    if (m->probes.fault != 0) m0bpWord(g, " fault=%u", (unsigned) m->probes.fault);
    for (uint32_t slot = 0; g->count > slot; slot++) {
        uint64_t bit = (uint64_t) 1 << slot;
        if ((g->ends & bit) == 0) {
            // A probe sampled with the frame, read again here: the same unless something between the two points
            // wrote it, which is a Draw event (no Step runs between them). "^slot=" says what it reads now; the
            // frame's own value stays the one said on the frame line. A declaration's "after_step" is the author's
            // word that the value with the frame is the one meant; this is where the console shows a write.
            if ((g->worked & bit) != 0 || (g->stand & bit) != 0 || g->spec[slot].kind == COMPOSE_PROBE_NAMED) continue;
            uint32_t now = m->status[slot];
            float value = now == M0B_S_SAMPLED ? m->probes.value[slot] : 0.0f;
            if ((g->said & bit) == 0 || (g->state[slot] == now && memcmp(&g->value[slot], &value, sizeof(value)) == 0)) continue;
            g->drawn++;
            if (now == M0B_S_SAMPLED) m0bpWord(g, " ^%u=%.9g", (unsigned) slot, (double) value);
            else m0bpWord(g, " ^%u=%c%c", (unsigned) slot, m0bRuleFault(now) ? '!' : '~', m0bpNames[M0B_S_COUNT > now ? now : M0B_S_NEVER]);
            continue;
        }
        if ((g->worked & bit) == 0) m0bpSlot(g, slot, m->status[slot], m->probes.value[slot], m->probes.instance[slot]);
        else if (!ok) m0bpSlot(g, slot, M0BP_UNKNOWN, 0.0f, 0);
        else m0bpSlot(g, slot, (g->held.probeHave & bit) != 0 ? M0BP_WORKED : M0BP_NONE, g->held.probe[slot], 0);
    }
    m0bpOwn(g, &g->endSaid[2], "latch", (int32_t) (uint32_t) next.glatch);
    m0bpOwn(g, &g->endSaid[3], "latch2", (int32_t) (uint32_t) (next.glatch >> 32));
    m0bpFlush(g);
    return hold;
}

static M0B_CODE void m0bpReport(M0b* m) {
    M0bProbeLog* g = m->log;
    if (g == nullptr || g->frames == 0) return;
    logInfo("m0bp: room %d group %d: %u frames sampled, %u not composed, %u with a sampler fault, %u holds asked (honoured: the m0bh lines), "
            "%u samples read otherwise after the Draw; a COVERAGE arm, no evidence of any cost\n", (int) m->battle.room,
            (int) m->battle.group, (unsigned) g->frames, (unsigned) g->notOk, (unsigned) g->faults, (unsigned) g->holds,
            (unsigned) g->drawn);
    logInfo("m0bc: room %d group %d: the composer's lift against the existing route's in %u composed frames: %u differ, and %u more "
            "after a first frame with no flight, until the two agreed\n", (int) m->battle.room, (int) m->battle.group,
            (unsigned) g->liftFrames, (unsigned) g->liftDiffer, (unsigned) g->liftSettle);
    // The interval's last lines, written once the writer has everything before them (so that it has room for them):
    // a log that holds fewer lines of a kind than the arm said lost the difference, and the writer's own count of
    // the lines it dropped, of every kind and from any code, since the report before (the app's start, for the first).
    uint32_t dropped[2] = { 0, 0 };
    CtrLog_flush();
    CtrLog_droppedTotals(&dropped[0], &dropped[1]);
    logInfo("m0bp: room %d group %d: lines said: %u F, %u E, %u N, %u other, %u take (m0bl)\n", (int) m->battle.room, (int) m->battle.group,
            (unsigned) g->lines[0], (unsigned) g->lines[1], (unsigned) g->lines[2], (unsigned) g->lines[3], (unsigned) m->lingerSaid);
    logInfo("m0bp: room %d group %d: the log writer dropped %u lines in %u bursts since the report before (%u in %u since the app's start)\n",
            (int) m->battle.room, (int) m->battle.group, (unsigned) (dropped[0] - g->dropAt[0]), (unsigned) (dropped[1] - g->dropAt[1]),
            (unsigned) dropped[0], (unsigned) dropped[1]);
    g->dropAt[0] = dropped[0];
    g->dropAt[1] = dropped[1];
    g->frames = g->faults = g->holds = g->notOk = g->drawn = 0;
    g->liftFrames = g->liftDiffer = g->liftSettle = 0;
    g->liftSettling = false;
    memset(g->lines, 0, sizeof(g->lines));
    m->lingerSaid = 0;
}

// compose_m0b_lift = 1: the existing route's lift and what makes it, a "m0bf" line whenever any of it changes. The
// lift is the box follow's (z_battlesplit.c, bsClearLayerF) or a later step's of the frame's clear (the tall space
// of groups 47 and 100, bsTallClear), and the line has what those read: the two borders' y, the room's own view 0
// top and the camera's rows, global.mnfight as the follow reads it, the live tests, and the frame's kind (a split's
// first frame, one handed over from an entry's flight). It is the fixture a composer's own lift rule is made and
// checked from. In any mode, 0 too, and whatever the scene: the composer is not asked. Never in a timed run.
static M0B_CODE void m0bfReport(void) {
    if (m0bf.frames != 0)
        logInfo("m0bf: room %d group %d: %u frames, %u lines said\n", (int) m0bf.room, (int) m0bf.group, (unsigned) m0bf.frames,
                (unsigned) m0bf.lines);
    m0bf.frames = m0bf.lines = 0;
    m0bf.bs = nullptr;
}

static M0B_CODE void m0bfStep(void) {
    m0bf.upC = bsUpC[0];
}

// At the room draw's start of a split frame: the frame's clear has made the lift, and no game code ran since. The
// frame's kind is made for the probes arm too; the lines are the lift log's alone.
static M0B_CODE void m0bfFrame(Bs* bs, Runner* runner) {
    M0bLiftLog* f = &m0bf;
    // The follow's first frame (bsClearLayerF: a new split, a split's first frame in its room, whose count is stepped
    // after the Draw, or another group). Handed over: the same split was the entry's the frame before, in the room
    // before; or a part C flight's lift was kept for the battle's new split (CtrBattlesplit_entryW1; the clear has
    // used the split's own mark by now).
    bool first = bs->frames == 0 || f->bs != bs || f->group != bs->group;
    bool hand = bs->frames == 0 && ((f->bs == bs && f->room != bs->room) || (f->upC != 0 && bs->room == bsState.battleRoom));
    bool scene = f->bs != bs || f->room != bs->room || f->group != bs->group || bs->frames == 0;
    const Bs* was = f->bs;
    f->first = first;
    f->hand = hand;
    if (scene) {
        m0bfReport();
        f->bs = bs;
        f->room = bs->room;
        f->group = bs->group;
        f->said[0] = 0;
    }
    if (m0bLift == 0) return;
    if (scene) {
        logInfo("m0bf scene room %d group %d layout %d: follow class %u, tall %d, %s; live bits: 1 object %d, 2 object %d, 4 object %d, "
                "8 object %d, 16 object %d or a child, 32 object 351 in group %d\n", (int) bs->room, (int) bs->group, (int) bs->layout,
                (unsigned) bsFClass(runner->dataWin, bs->group), bsTallOf(bs) != nullptr ? 1 : 0, was == bs ? "the same split" : "a new split",
                BS_F_BOMB, BS_F_BOMB + 1, BS_F_BOMB + 2, BS_F_CARROTS, BS_F_BULLET, BS_MUFFET);
    }
    f->frames++;
    // The box's borders the lift is made from: the tall space reads its own two objects, the follow the split's.
    bool tall = bsTallOf(bs) != nullptr;
    const Instance* u = bsLive(runner, tall ? BS47_UBORDER : bsState.border[1]);
    const Instance* d = bsLive(runner, tall ? BS47_DBORDER : bsState.border[3]);
    const Room* room = runner->currentRoom;
    float rows = (bs->viewBottom - bs->viewTop) / 240.0f;
    float vtop = room != nullptr && room->views != nullptr ? (float) room->views[0].viewY : bs->viewTop;
    uint32_t live = 0;
    for (int32_t k = 0; 4 > k; k++) {
        if (bsLive(runner, 3 > k ? BS_F_BOMB + k : BS_F_CARROTS) != nullptr) live |= 1u << k;
    }
    if (bsLive(runner, BS_F_BULLET) != nullptr) live |= 16u;
    if (bs->group == BS_MUFFET && bsLive(runner, 351) != nullptr) live |= 32u;
    char now[sizeof(f->said)];
    int n = 0;
    if (u != nullptr) n += snprintf(now + n, sizeof(now) - (size_t) n, "top=%.9g ", (double) u->y);
    else n += snprintf(now + n, sizeof(now) - (size_t) n, "top=~ ");
    if (d != nullptr) n += snprintf(now + n, sizeof(now) - (size_t) n, "bot=%.9g ", (double) d->y);
    else n += snprintf(now + n, sizeof(now) - (size_t) n, "bot=~ ");
    snprintf(now + n, sizeof(now) - (size_t) n, "vtop=%.9g cam=%.9g rows=%.9g mn=%d live=%u first=%d hand=%d entry=%u seam=%d lift=%d",
             (double) vtop, (double) bs->viewTop, (double) rows, (int) bsFPick(bs, runner, 1), (unsigned) live, first ? 1 : 0, hand ? 1 : 0,
             (unsigned) bs->spare14[1], bs->seamActive ? 1 : 0, (int) -bs->place.bottomDy);
    if (strcmp(now, f->said) == 0) return;
    memcpy(f->said, now, sizeof(now));
    f->lines++;
    logInfo("m0bf F %u %d: %s\n", (unsigned) f->frames, (int) runner->frameCount, now);
}
