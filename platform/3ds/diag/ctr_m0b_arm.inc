// Which frames the hold layer records (included by ctr_m0b_hold.inc, a CTRPORT_M0B build only).
//
// With compose_m0b_hold on, the hold layer (ctr_m0b_hold.inc) stood in front of the frame's entries in every frame
// the composer made, to keep the frame's calls in case its end asked a hold. That is paid by every draw of every
// frame (the recorder's own work, and the runner's plain runs go the full way: their gate, m0bRunTable, asks for the
// fast sprite entry at the table's front) to serve the one frame a turn whose end does ask one.
//
// Here the layer goes in only in a frame whose end will ask a hold, found by a trial at the room draw's start: the
// end's samples as the game stands there, in a block of its own, and the composer's own decision (Compose_endFrame,
// which reads a frame and samples and writes only its answer) over them. HOLD: the frame is recorded. Anything else:
// nothing stands in front of the frame's entries.
//
// The trial's samples are the frame's own (m0bViews took them in the call before this one, at this same point of the
// game: every probe the pass before the Draw reads), with the probes that pass does not settle read here: the ones
// read at the end only (END, and a PRESS that is not the coming Step's) and the PRESENTATION ones (the pass before
// the Draw can end a damage number's keep, after which the end reads the game's own value). Each is read as m0bSample
// reads it at the end. Reading all of them again cost about 17,500 instructions a frame at Asgore (44 probes).
//
// The trial reads the game after Step and before Draw. The ordinary decision follows Draw and precedes the next
// input delivery. A PRESS scene decides after the next Begin Step updates the game's input state.
// m0baDecided compares the trial and decision samples: the slots that differ and the words that
// differ are counted in the interval's line, and each has a line of its own. A hold decided at a frame that was not
// recorded is not honoured, as any frame that was not recorded: the existing route takes over, with this file's
// reason. So a wrong trial costs a hold (a hand-over), never a wrong picture or a wrong Step.
//
// What the trial leaves as it found it: the adapter's samples, statuses and view and the PRESENTATION keep (it writes
// none of them), and the sampler's first-sample marks (an END probe's name that the data has in no scope is asked of
// the VM's map at its first sample: that stays the decision's, so a name a Draw event makes is found as it was before
// this file).
//
// compose_m0b_holdarm (with compose_m0b_hold):
//   1  the trial (the default)
//   0  no trial: every frame the composer makes is recorded, as before this file (the control)
//   2  a test: the trial is taken and no frame is recorded, so every hold asked is refused with this file's reason
//   3  every frame is recorded and the trial is taken and counted beside it (the A/B arm: today's holds, with the
//      trial's misses counted over frames it does not decide)
//   4  the trial, or the last decision left a hold's chain in the latch (the conservative arm; see m0baNear)
// A console row has 16 settings, so the row's one key carries both (compose_m0b_fastrow, m0baRow): plus 131072 is
// compose_m0b_hold = 1, and plus 262144 with it is compose_m0b_holdarm = 0 (the control).
//
// No silent fallbacks. Each "this, else that" of the hold code that fires has a name and a warning line,
// once a scene (a room and group) at its first firing, said on the main thread at the frame's end:
//   FALLBACK M0B_HOLD_HANDOVER first at frame N    a hold is asked and not honoured, or a hold in force is dropped: the
//                                                  existing route draws the rest of the fight (m0bhEngage, m0bhDrop).
//                                                  Settings, interval end and scene transitions are expected.
//   FALLBACK M0B_HOLD_TRIAL_MISS first at frame N  a hold is decided at a frame the trial left unrecorded (m0baDecided):
//                                                  the hold is refused, so M0B_HOLD_HANDOVER follows. Unexpected.
//   FALLBACK M0B_HOLD_NO_TRIAL first at frame N    the room draw's start had nothing to sample by (m0bEndFor): the
//                                                  frame is recorded without a trial, as before this file. Unexpected.
//   FALLBACK M0B_HOLD_PASS_DISCARDED first at frame N  a refused or incomplete guarded pass keeps the previous
//                                                      picture on both LCDs. Unexpected.
// N is the game's frame (the runner's count). The info lines beside them stay.
//
// The probes arm (compose_m0b = 8) has its own frame end (m0bpEnd) and draws nothing by an answer: it is recorded in
// every frame, as before. A scene with a PRESS probe honours no hold at this stage (m0bhCannot): it is never recorded.

enum { M0BA_F_HANDOVER, M0BA_F_TRIAL_MISS, M0BA_F_NO_TRIAL, M0BA_F_DISCARDED, M0BA_FALLBACKS };
typedef struct {
    ComposeProbes probes;                // the trial's samples
    uint8_t status[COMPOSE_MAX_PROBES];  // the trial's statuses
    const ComposeInterval* readOf;       // the interval `read` is of (m0baSlots), while readKnown
    uint64_t read;                       // by slot: a probe the trial reads itself
    uint32_t readCount, readProbes;      // its bits; the interval's probes
    uint8_t boxEndSlot;                  // G256's END sample of the box state, or COMPOSE_MAX_PROBES
    bool readKnown;
    uint32_t epoch;                      // the composer's frame the last word here was said for (m0baArm)
    uint32_t word;                       // the trial's Compose_endFrame's
    bool tried;                          // a trial of `epoch` waits for its decision
    bool armed;                          // frame `epoch` was recorded
    bool near;                           // the last decision's latch has a hold in it or to come (m0baNear)
    // An interval's counts.
    uint32_t trials, recorded, decided;
    uint32_t endHolds, trialHolds;       // decisions that said HOLD; trials that did
    uint32_t missed;                     // HOLD decided where the trial read none
    uint32_t spare;                      // the trial read HOLD and the decision none (a frame recorded for nothing)
    uint32_t unarmed;                    // HOLD decided at a frame that was not recorded (refused: m0baWhy)
    uint32_t slotFrames, slots;          // decisions whose samples differ from the trial's in a slot; the slots
    uint32_t lines;
    // The fallbacks said in this scene (M0BA_F_*), by bit; a new room or group starts again.
    int32_t fellRoom, fellGroup;
    uint8_t fell;
    uint32_t fallbackCount[M0BA_FALLBACKS];
} M0ba;
static M0ba m0ba;
static uint8_t m0baMode = 1;  // compose_m0b_holdarm
static const char m0baWhy[] = "the frame was not recorded: the trial at its draw's start read no hold";

static const char* const m0baFallbacks[M0BA_FALLBACKS] = {
    "M0B_HOLD_HANDOVER", "M0B_HOLD_TRIAL_MISS", "M0B_HOLD_NO_TRIAL", "M0B_HOLD_PASS_DISCARDED"
};

// A fallback fires: its warning line, once a scene. `frame`: the game's frame. `expected`: a configured
// hand-over or a normal scene transition.
static M0B_CODE void m0baFell(const M0b* m, uint32_t name, int32_t frame, bool expected, const char* why) {
    M0ba* a = &m0ba;
    if (name >= M0BA_FALLBACKS) return;
    a->fallbackCount[name]++;
    if (a->fellRoom != m->battle.room || a->fellGroup != m->battle.group) {
        a->fellRoom = m->battle.room;
        a->fellGroup = m->battle.group;
        a->fell = 0;
    }
    if ((a->fell >> name & 1u) != 0) return;
    a->fell |= (uint8_t) (1u << name);
    logWarn("FALLBACK %s first at frame %d (room %d group %d, %s: %s)\n", m0baFallbacks[name], (int) frame, (int) m->battle.room,
            (int) m->battle.group, expected ? "expected" : "unexpected", why);
}

// The hand-over (m0bhEngage's refusal outside the probes arm, m0bhDrop): the existing route draws from here. Its class
// is also the strips front's (CtrM0b_strips: STRIP_HANDOVER after an expected one, STRIP_ROUTE after any other).
static M0B_CODE void m0baHandover(M0b* m, const char* why) {
    Bs* bs;
    Runner* runner;
    m0bEndFor(m, &bs, &runner);
    bool expected = strcmp(why, "compose_m0b_hold is off") == 0 || strcmp(why, "this mode honours no hold") == 0 ||
                    strcmp(why, "the interval has ended") == 0 || strcmp(why, "a room change is pending") == 0 ||
                    strcmp(why, "the battle is left") == 0 || strcmp(why, "a new admission") == 0;
#if defined(CTRPORT_STRIPFRONT)
    m->handedOver = expected;
#endif
    m0baFell(m, M0BA_F_HANDOVER, runner != nullptr ? (int32_t) runner->frameCount : -1, expected, why);
}

#ifndef CTRPORT_M0B_T1 // lab readers' helpers: the release form reads no lab key (ctr_m0b.inc, "Lab keys in a release")
static M0B_CODE bool m0baIni(const char* line) {
    int p;
    if (sscanf(line, " compose_m0b_holdarm = %d", &p) == 1) {
        m0baMode = (uint8_t) p;
        return true;
    }
    return false;
}

// The console row's one key (CtrM0b_ini and CtrM0b_file, compose_m0b_fastrow): its two bits of this file. A bit that
// is not set leaves the keys' own values.
static M0B_CODE void m0baRow(int row) { // fastrow-bits: 131072 262144
    if ((row & 131072) != 0) m0bhOn = 1;
    if ((row & 262144) != 0) m0baMode = 0;
}
#endif

// The conservative arm's second word, from the latch the last decision left: a hold's index in it (a hold in force
// or one whose press is awaited), or a chain's start left to a START hold (compose.h, COMPOSE_LATCH_LEFT, _EXPECT).
static M0B_CODE bool m0baNear(const ComposeLatch* latch) {
    return latch->hold != 0 || (latch->flags & (COMPOSE_LATCH_EXPECT | COMPOSE_LATCH_LEFT)) != 0;
}

// The probes the trial reads itself, by slot, once an interval: the ones m0bSample reads at the end and not in the
// pass before the Draw, and the PRESENTATION ones.
static M0B_CODE void m0baSlots(const M0b* m) {
    M0ba* a = &m0ba;
    a->readOf = m->admission.interval;
    a->readProbes = m->admission.probeCount;
    a->readKnown = true;
    a->read = 0;
    a->readCount = 0;
    a->boxEndSlot = COMPOSE_MAX_PROBES;
    for (uint32_t slot = 0; m->admission.probeCount > slot && COMPOSE_MAX_PROBES > slot; slot++) {
        ComposeProbeSpec spec;
        if (!Compose_probeSpec(m->admission.interval, slot, &spec) || !m0bRuleSampledAt(spec.kind, spec.sample, true)) continue;
        if (m0bRuleSampledAt(spec.kind, spec.sample, false) && (spec.sample & COMPOSE_SAMPLE_PRESENTATION) == 0) continue;
        if (m->battle.group == 256 && spec.sample == COMPOSE_SAMPLE_END && spec.kind == COMPOSE_PROBE_GLOBAL &&
            spec.index == COMPOSE_NO_INDEX && spec.indexProbe == COMPOSE_NO_INDEX_PROBE && strcmp(spec.name, "mnfight") == 0)
            a->boxEndSlot = (uint8_t) slot;
        a->read |= (uint64_t) 1 << slot;
        a->readCount++;
    }
}

// The trial: the end's samples as the game stands now, and the composer's word over them. The adapter's samples are
// read and not written; the first-sample marks a read leaves are put back.
static M0B_CODE void m0baTrial(M0b* m, Bs* bs, Runner* runner) {
    M0ba* a = &m0ba;
    if (!a->readKnown || a->readOf != m->admission.interval || a->readProbes != m->admission.probeCount) m0baSlots(m);
    uint64_t looked = m->looked, unnamed = m->unnamed, resolved = m->resolved;
    uint64_t read = a->read & ~m->presses; // the coming Step's presses: m0bPress
    a->probes = m->probes;
    memcpy(a->status, m->status, sizeof(a->status));
    a->probes.have &= ~read;
    for (uint64_t left = read; left != 0; left &= left - 1u) {
        uint32_t slot = (uint32_t) __builtin_ctzll(left);
        ComposeProbeSpec spec;
        float value = 0.0f;
        uint32_t instance = 0, status = M0B_S_NEVER;
        if (Compose_probeSpec(m->admission.interval, slot, &spec)) {
            status = m0bRead(m, bs, runner, slot, &spec, &value, &instance);
            // (m0bSample's own lines for a damage number's keep, with nothing of the keep written)
            if (m0bhPresent != M0BH_SHOWS_GAME && status == M0B_S_SAMPLED && (spec.sample & COMPOSE_SAMPLE_PRESENTATION) != 0) {
                bool one = true;
                if (m0bhPresent == M0BH_SHOWS_COPY) value = m0bRulePresentHeld(m0bhPresentLeft, m0bhHold.passes + 1u);
                else value = m0bRulePresentKept(true, m0bhPresentValue, value, &one);
            }
        }
        a->status[slot] = (uint8_t) status;
        m0bRuleRecord(&a->probes, slot, status, value, instance);
    }
    if (m->siteFault && a->probes.fault == 0) a->probes.fault = COMPOSE_FAULT_SITE;
    ComposeLatch next;
    a->word = Compose_endFrame(&m->frame, &a->probes, &next);
    // G256's return hold reads a 2 -> 3 edge after Draw. Draw can make that edge itself.
    // Record if either possible end needs the calls. Only the real end may engage the hold.
    uint32_t box = a->boxEndSlot;
    if (a->word != COMPOSE_END_HOLD && box < COMPOSE_MAX_PROBES && (a->probes.have >> box & 1u) && a->probes.value[box] == 2.0f) {
        a->probes.value[box] = 3.0f;
        a->word = Compose_endFrame(&m->frame, &a->probes, &next);
        a->probes.value[box] = 2.0f;
    }
    m->looked = looked;
    m->unnamed = unnamed;
    m->resolved = resolved;
    a->tried = true;
    a->trials++;
    if (a->word == COMPOSE_END_HOLD) a->trialHolds++;
}

// The room draw's start of a frame the composer made, with holds honoured (m0bhViews): whether the frame is recorded.
static M0B_CODE bool m0baArm(M0b* m) {
    M0ba* a = &m0ba;
    a->tried = false;
    a->armed = true;
    a->epoch = m->epoch;
    if (m0baMode == 0 || m0bMode == M0B_PROBES) return true;
    Bs* bs;
    Runner* runner;
    if (!m0bEndFor(m, &bs, &runner)) { // nothing to sample by: recorded, as before
        m0baFell(m, M0BA_F_NO_TRIAL, runner != nullptr ? (int32_t) runner->frameCount : -1, false, "the frame is recorded without a trial");
        return true;
    }
    m0baTrial(m, bs, runner);
    if (m0baMode == 3) a->armed = true;
    else if (m0baMode == 2 || m->presses != 0) a->armed = false;
    else a->armed = a->word == COMPOSE_END_HOLD || (m0baMode == 4 && a->near);
    if (a->armed) a->recorded++;
    return a->armed;
}

// A frame's end is decided over the end's samples (m0bEndDecide, after its Compose_endFrame): the trial against it.
static M0B_CODE void m0baDecided(M0b* m, uint32_t word, const ComposeLatch* next) {
    M0ba* a = &m0ba;
    a->near = m0baNear(next);
    if (!a->tried || a->epoch != m->epoch) return;
    a->tried = false;
    a->decided++;
    const ComposeProbes* t = &a->probes;
    const ComposeProbes* e = &m->probes;
    uint32_t differ = 0, first = COMPOSE_MAX_PROBES;
    for (uint32_t slot = 0; COMPOSE_MAX_PROBES > slot; slot++) {
        bool th = (t->have >> slot & 1u) != 0, eh = (e->have >> slot & 1u) != 0;
        if ((m->presses >> slot & 1u) != 0) continue; // a PRESS is the coming Step's: the trial has none
        if (th == eh && a->status[slot] == m->status[slot] && (!th || (memcmp(&t->value[slot], &e->value[slot], sizeof(float)) == 0 &&
                                                                      t->instance[slot] == e->instance[slot])))
            continue;
        if (differ++ == 0) first = slot;
    }
    bool hold = word == COMPOSE_END_HOLD, trial = a->word == COMPOSE_END_HOLD;
    if (differ != 0) {
        a->slotFrames++;
        a->slots += differ;
    }
    if (hold) a->endHolds++;
    if (hold && !trial) a->missed++;
    if (!hold && trial) a->spare++;
    if (hold && !a->armed) {
        a->unarmed++;
        Bs* bs;
        Runner* runner;
        m0bEndFor(m, &bs, &runner);
        if (m->presses == 0) m0baFell(m, M0BA_F_TRIAL_MISS, runner != nullptr ? (int32_t) runner->frameCount : -1, false, m0baWhy);
    }
    // The recorder's room at a hold asked (768 calls, M0BH_OPS): what the frame's recording holds, when it has one.
    if (hold && m0bh.epoch == m->epoch)
        logInfo("m0ba: room %d group %d frame %u: a hold is decided; the frame's recording has %u calls of %u (%u draws, %u states, %u bytes "
                "of text; %s)\n", (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, (unsigned) m0bh.opCount, (unsigned) M0BH_OPS,
                (unsigned) m0bh.draws, (unsigned) m0bh.stateCount, (unsigned) m0bh.textUsed, m0bhWhys[m0bh.why < M0BH_WHYS ? m0bh.why : 0]);
    if ((differ != 0 || hold != trial || t->fault != e->fault) && 24u > a->lines) {
        a->lines++;
        ComposeProbeSpec spec;
        const char* name = first < COMPOSE_MAX_PROBES && Compose_probeSpec(m->admission.interval, first, &spec) ? spec.name : "";
        logInfo("m0ba: room %d group %d frame %u: the trial read %s and the end decides %s (fault %u and %u); %u slots differ, the first "
                "%u %s: status %u value %08lx at the trial, status %u value %08lx at the end\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m->epoch, trial ? "HOLD" : "no hold", hold ? "HOLD" : "no hold",
                (unsigned) t->fault, (unsigned) e->fault, (unsigned) differ, (unsigned) first, name,
                first < COMPOSE_MAX_PROBES ? (unsigned) a->status[first] : 0u,
                first < COMPOSE_MAX_PROBES ? (unsigned long) m0bBits(t->value[first]) : 0ul,
                first < COMPOSE_MAX_PROBES ? (unsigned) m->status[first] : 0u,
                first < COMPOSE_MAX_PROBES ? (unsigned long) m0bBits(e->value[first]) : 0ul);
    }
}

// m0bhCannot, before its "not recorded" line: a hold decided at a frame the trial left unrecorded.
static M0B_CODE bool m0baUnarmed(const M0b* m) {
    const M0ba* a = &m0ba;
    return a->epoch == m->epoch && !a->armed;
}

// An interval's counts (m0bhReport).
static M0B_CODE void m0baReport(const M0b* m) {
    M0ba* a = &m0ba;
    for (uint32_t i = 0; i < M0BA_FALLBACKS; i++) {
        if (a->fallbackCount[i] != 0)
            logInfo("m0ba: room %d group %d: %s fired %u times\n", (int) m->battle.room, (int) m->battle.group,
                    m0baFallbacks[i], (unsigned) a->fallbackCount[i]);
        a->fallbackCount[i] = 0;
    }
    if (a->trials != 0)
        logInfo("m0ba: room %d group %d: arm %u: %u trials (each reads %u of %u probes), %u frames recorded; %u decisions checked: %u said "
                "HOLD, the trial %u; %u missed (HOLD where the trial read none), %u spare, %u refused as not recorded; samples differ in %u "
                "decisions (%u slots)\n",
                (int) m->battle.room, (int) m->battle.group, (unsigned) m0baMode, (unsigned) a->trials, (unsigned) a->readCount,
                (unsigned) a->readProbes, (unsigned) a->recorded, (unsigned) a->decided, (unsigned) a->endHolds, (unsigned) a->trialHolds,
                (unsigned) a->missed, (unsigned) a->spare, (unsigned) a->unarmed, (unsigned) a->slotFrames, (unsigned) a->slots);
    a->trials = a->recorded = a->decided = a->endHolds = a->trialHolds = a->missed = a->spare = a->unarmed = 0;
    a->slotFrames = a->slots = a->lines = 0;
    a->readKnown = false;
}
