// An attack gate's platform side (So Sorry, play UT.G140.gate; engine/src/play/play_gate.c): the word for the coming
// Step and the two places that arm the gate encounter with it; and So Sorry's papers at his turn's end
// (m0bPapersSettle, below). Included as the last line of ctr_m0b.inc, in the gate's own late section: no line of
// ctr_m0b.inc moves, and no call below __late_text_start changes (the VM's call of CtrPlay_holdClose and the runner's
// of CtrM0b_afterBeginStep keep their words).
//
// The word (m0bGateWord) is WAIT only while all of these hold, REFUSED when the Split draw does not stand:
//   - the engine runs the fight's play and the composed interval admitted for this battle (room and group the fight's)
//     still stands;
//   - this frame's Split draw is ready for the fight: the renderer allows the Split targets, the runner is in the
//     fight's room with the fight's group, and this frame's start (CtrM0b_frameStart, CtrM0b_frameBegun, before the
//     Step) made them for this renderer, room AND group: a guarded scene's preparation ready, or the draw path's
//     targets made and begun for a battle not refused;
//   - the frame's end latch `l` has the scene's latch named by the gate set (sorry_descent_turn: this turn brings him
//     down), and he has not landed (the rest copy gone, fade[0] at 255, and the landed copy whole, fade[1] at 255):
//     else DOWN.
// Pure: it writes, logs and allocates nothing.
//
// Where the Step's word is decided: at the frame's end decision, the last write of the latch before the Step, and the
// one the branch reads. So Sorry's pack has no PRESS probe (m->presses 0), so m0bEnd decides it at the Step's link,
// before the Step; only a scene with a PRESS decides after the Begin Step (CtrM0b_afterBeginStep -> m0bEndDecide ->
// Compose_endFrame). After that decision nothing the word reads changes before the branch: the Step's events reach
// the composer only by the instance hooks, which end no interval, admit nothing and write neither the latch nor the
// frame's draw state; the encounter ends only at a room change, after the Step.
//   - Battletouch_step's wrapper (one caller: CtrM0b_step's tail, or the CTRPORT_ASG_ROLL m0bAsgStep it calls; each
//     Step that runs after m0bEnd, the hold and the play step; a held pass none): before the Step, a decision due after
//     the Begin Step (m->endWaits) arms the Step provisionally, taken (due); else the word over the latch as decided
//     arms it. After the Step, before its Draw, CtrPlay_gateSettle reads back what the Step did.
//   - Compose_endFrame's wrapper: the decision that is due (the provisional arm of this Step's frame, set by the
//     Battletouch_step wrapper of this same Step) arms the Step from the word over the latch it returns; an end that
//     holds arms it taken (REFUSED: the frame hold or the interval's end follows it). Every other call (the trial's,
//     a held pass's m0bhNext, an abandoned PRESS's decision at the link or at a leave) finds no decision due and
//     changes nothing.
#if defined(CTRPORT_PLAY_ADMISSION) && defined(CTRPORT_FLIGHT_PLAY)
#define M0B_GATE_CODE __attribute__((noinline, used, section(".text_g140gate")))
#define M0B_GATE_DATA __attribute__((section(".rodata_g140gate")))
#ifdef __3DS__ // (a host's object format has no such flags: the host harness's state is plain .bss)
#define M0B_GATE_BSS __attribute__((section(".bss_g140gate,\"aw\",%nobits @")))
#else
#define M0B_GATE_BSS
#endif
// The release form's T1 constants (ctr_t1_log.h's CTR_T1_RO, CTR_T1_FILE) of this file's lines go with the gate's
// constants, never in the shared .rodata; put back at the file's end.
#ifdef CTR_T1_LOG_H
static const char m0bGateT1File[] M0B_GATE_DATA = "T1 " __FILE_NAME__;
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO M0B_GATE_DATA
#define CTR_T1_FILE m0bGateT1File
// ctr_m0b.inc has already restored ordinary logging before it includes this unit.
#define logInfo(...) CTR_T1_LOG(CTR_T1_INFO, __VA_ARGS__)
#endif

// So Sorry's papers at the turn's end (undertale-sosorry.json
// UT.G140.paper-rest and UT.G140.paper-fall). Only the papers at rest on the box when his turn ends ride up with it as
// it re-centres; a paper still in the air keeps its own path.
// PC (obj_sorry_trashball; its Create, End Step and Collision_457 are the only writers of its gravity and stop):
//   - Create: gravity 0.5 + random(0.2), stop 0. A landing (End Step: y > global.idealborder[3] - 10 with stop 0;
//     Collision_457: touching a paper with stop 1, itself with stop 0, y -= 5) sets stop 1, speed 0 and gravity 0.
//     Nothing else writes its gravity until the turn's end, so gravity 0 is exactly "a landing stopped it". (In his
//     myplot 5 turns his Draw sets every paper's stop to -1 at each throw, a resting one's too, which keeps speed 0
//     and gravity 0: so stop does not say whether a paper rests; gravity does.)
//   - Once global.mnfight is not 2, each paper's End Step sets deactivate and then stop 2 and gravity 0.8 +
//     random(0.3): every paper's End Step of the Step his Step ends the attack in (mnfight 2 -> 3). From then on no
//     paper lands again (the floor and the pile both need stop 0); one in the air falls through the box's floor and
//     the game destroys it in its Outside Room event as it leaves PC row 240.
// The adapter, once per executed Step (after the Step's End Step, before its Draw; a held pass runs no Step and none
// of this), on every Step of a Split So Sorry fight while the pack has the creator's site, whatever the composer's
// admission at that Step. The fight is the play step's (m0bPlayStep, before this Step: m0bPlayFight.battle, the
// route's battle state, its room, group 140, layout A and generation); another fight starts the record afresh, so
// nothing of one fight (its ids included) reaches another, and a Step of none keeps it. Not the admission: a composed
// interval can be lost and admitted again at a Draw (m0bPlayRetry), the Draw of the Step that ends the attack
// included, and that first admitted Draw must already find each paper on its place; the attack's end cannot be told
// a Step later.
//   - on each Step whose mnfight is 2: the ids of the live papers whose gravity is not 0 (in the air), and that
//     Step's number; and from the attack's second Step on (also on the Step that ends it), when the Draw before it
//     composed this fight's interval, that frame's lift: the turn's lift, kept for the attack's end. Only an unbroken
//     run of sampled Steps is one attack: a Step after a gap (a Step not seen, so another attack may have ended and
//     begun in it) starts without a lift, as a new attack's first Step does;
//   - on the Step whose mnfight leaves 2, if the Step before it was so sampled, each live paper on its creator's site
//     (UT.G140.paper's created_by): one with speed (hspeed or vspeed not 0) is in the air; one with none that moved in
//     this Step (xprevious/yprevious to x/y) landed in it (a landing writes speed 0, the deactivate after it writes no
//     speed); one with none that did not move rested since before this Step, unless the sample had it in the air:
//     then it is at an exact apex (its gravity cancelled its speed in this Step), in the air. Each paper in the air is
//     moved to its own object's site (siteObject 0), which it keeps until the game destroys it, its lingering copy
//     included (ComposeLingerSnap.object); one at rest keeps its creator's. A paper made in the Draw before has had
//     one Step of its throw (moving). None is made after: he throws only in his attack pose, which his Step ends in
//     that same Step;
//   - on the first Step of a fight seen here whose mnfight is not 2: a paper already deactivated on its creator's
//     site had its attack's end in no Step seen here, so where it was then (in the air or at rest) is not known.
// The site is the instance's own field: every draw, held pass and recorder record of it passes it, and a new
// instance (a reused id included) is asked its site afresh at its create. Nothing here writes game state.
// Faults, each said (the first ones) and counted, the paper left where it was: a paper not on its creator's site or
// not deactivated at that Step, no sample of the Step before, no composed Draw of the attack to give the turn's lift,
// a lift that is not 0 there (UT.G140.paper-fall's plane is the turn's own lift, 0), or an attack's end seen in no
// Step. A sample fuller than the list: a still paper outside it is taken at rest, said as a fault (only an exact apex
// outside the list is then wrong). Not told apart: a pile landing whose 5-row lift undid exactly its Step's fall with
// no sideways speed (still, sampled in the air: kept in the air). Each fault is in exactly one line: the first 8 one
// by one, then a count line, at the Step that found them, of those no line has said yet.
// The pack is opened once a session and never freed (m0bOpen); the names are looked up once for it and data, the
// answer kept either way (`known`), so a pack without the creator's site costs one compare a Step.
// The list's bound (PC): a paper is in the air at most 80 Steps (vspeed -12 at its create, its
// gravity at least 0.5 at 260-280 degrees, so at least 0.49 down a Step: 76 Steps to fall 540 rows, past the room's
// bottom); obj_sorrybody throws diff (3, every plot) papers from each of his two arms once per turn of
// sin(siner / 8) (50.3 siner), siner growing 1 a Draw (2 when intense, plot 4 only), so each arm throws at most 4
// times in any 80 Steps: at most 24 papers in the air at a Step, under the list's 32.
#define M0B_PAPERS_MAX 32
typedef struct {
    const void* decl;               // the key the names were looked up for: the pack, its header's create and site
    const void* pack;               // counts and the data (M0B_PAPERS_*)
    const DataWin* dw;
    uint32_t creates, sites;
    uint8_t known;                  // 0: not looked up for the key, 1: the pack has the creator's site, 2: it has not
    uint8_t full;                   // the last sample had more papers in the air than `air` holds
    uint8_t lifted;                 // a composed Draw of this attack gave `lift`
    uint16_t airCount;
    int32_t paper, deactivate;      // obj_sorry_trashball, its self variable deactivate's id
    uint32_t site;                  // what a paper made by obj_sorrybody keeps (m0bRuleSiteKept)
    M0bBattle fight;                // the fight `mn`, the sample and the lift were seen in (split nullptr: none)
    int32_t mn;                     // global.mnfight after the last executed Step seen here (-1: none)
    int32_t sampled;                // runner->frameCount after the last Step sampled with mnfight 2 (INT32_MIN: none)
    int32_t lift;                   // the last composed lift of this attack (the turn's lift)
    uint32_t faults, told;          // faults found, and those a line has said (one by one or in a count line)
    uint32_t air[M0B_PAPERS_MAX];   // that sample's papers in the air, by id
} M0bG140Papers;
static M0bG140Papers m0bPapers M0B_GATE_BSS;
static const char m0bPapersNames[] M0B_GATE_DATA = "obj_sorry_trashball\0obj_sorrybody\0deactivate";
#define M0B_PAPERS_SAID 8u          // faults said one by one; past them a count line says those not yet said
static const char m0bPapersName_[] M0B_GATE_DATA = " (M0B_PAPER_FAULT)";
enum { M0B_PAPER_SITE, M0B_PAPER_DEACTIVATE, M0B_PAPER_UNSAMPLED, M0B_PAPER_LIFT, M0B_PAPER_FULL, M0B_PAPER_UNLIFTED,
       M0B_PAPER_UNSEEN, M0B_PAPER_OK };
static const char m0bPapersWhy[] M0B_GATE_DATA =
    "not on its creator's site\0not deactivated\0no sample of the Step before\0the turn's lift is not 0\0"
    "still, and the sample had more in the air than the list holds: taken at rest\0"
    "no composed Draw of the attack gave the turn's lift\0its attack's end was in no Step seen in this fight";
#ifndef CTRPORT_M0B_T1 // the lab's witness (a release says faults alone)
static const char m0bPapersLog[] M0B_GATE_DATA =
    "G140 papers: Step %d ends the attack: %u at rest ride with the box (%u landed in this Step), %u in the air keep "
    "their own path (%u at an exact apex), %u faults\n";
#endif

static M0B_GATE_CODE void m0bPapersName(M0bG140Papers* p, const M0b* m, const DataWin* dw, const ComposePackHeader* h) {
    p->decl = m->decl, p->pack = m->pack, p->dw = dw, p->creates = h->createCount, p->sites = h->siteCount;
    p->known = 2;
    const char* paper = m0bPapersNames;
    const char* body = paper + strlen(paper) + 1;
    const char* var = body + strlen(body) + 1;
    int32_t o[2] = { -1, -1 };
    for (uint32_t i = 0; dw->objt.count > i; i++) {
        const char* n = dw->objt.objects[i].name;
        if (n != nullptr && strcmp(n, paper) == 0) o[0] = (int32_t) i;
        if (n != nullptr && strcmp(n, body) == 0) o[1] = (int32_t) i;
    }
    if (0 > o[0] || 0 > o[1] || o[0] >= COMPOSE_MAX_OBJECTS || o[1] >= COMPOSE_MAX_OBJECTS) return;
    p->site = m0bRuleSiteKept(Compose_siteObject((const ComposeDeclaration*) m->decl, (uint32_t) o[0], (uint32_t) o[1]),
                              (uint32_t) o[0]);
    if (p->site == 0) return; // a pack without the created_by rows: no paper is ever moved
    p->deactivate = -1;
    for (uint32_t i = 0; dw->vari.variableCount > i; i++) {
        const Variable* v = &dw->vari.variables[i];
        if (v->instanceType == INSTANCE_SELF && v->name != nullptr && strcmp(v->name, var) == 0) p->deactivate = v->varID;
    }
    if (0 > p->deactivate) return;
    p->paper = o[0];
    p->known = 1;
}

static M0B_GATE_CODE void m0bPapersFaultSay(M0bG140Papers* p, int32_t step, const Instance* inst, uint32_t why,
                                            int32_t deactivate, int32_t lift) {
    if (M0B_PAPERS_SAID <= p->faults++) return;
    p->told++;
    const char* text = m0bPapersWhy;
    for (uint32_t k = 0; why > k; k++) text += strlen(text) + 1;
    logInfo("m0bg: G140 papers: UNEXPECTED instance %u: %s (site %u, deactivate %d, lift %d); left where it was "
            "(game frame %d; M0B_PAPER_FAULT)\n", inst != nullptr ? (unsigned) inst->instanceId : 0u, text,
            inst != nullptr ? (unsigned) inst->siteObject : 0u, (int) deactivate, (int) lift, (int) step);
}

// The faults no line has said yet, in one count line (each fault in exactly one line, whatever the turns).
static M0B_GATE_CODE void m0bPapersTell(M0bG140Papers* p, int32_t step) {
    if (p->faults == p->told) return;
    uint32_t more = p->faults - p->told;
    p->told = p->faults;
        logInfo("m0bg: G140 papers: %u more UNEXPECTED faults, past the first %u said one by one, at game frame %d%s\n",
                (unsigned) more, M0B_PAPERS_SAID, (int) step, m0bPapersName_);
}

// The record of a fight starts afresh: no mnfight, sample or lift of it seen.
static M0B_GATE_CODE void m0bPapersFresh(M0bG140Papers* p, const M0bBattle* fight) {
    p->fight = *fight;
    p->mn = -1;
    p->sampled = INT32_MIN;
    p->lifted = 0;
    p->airCount = 0;
    p->full = 0;
}

static M0B_GATE_CODE int32_t m0bPapersDeactivate(const M0bG140Papers* p, Instance* inst) {
    RValue* d = IntRValueHashMap_findSlot(&inst->selfVars, p->deactivate);
    return d == nullptr ? -1 : d->type == RVALUE_REAL ? (int32_t) d->real : d->type == RVALUE_INT32 ? d->int32 : -1;
}

static M0B_GATE_CODE void m0bPapersSettle(Runner* runner) {
    M0bG140Papers* p = &m0bPapers;
    M0b* m = m0bState;
    const M0bBattle* b = &m0bPlayFight.battle; // this Step's fight (m0bPlayStep)
    // A Step of no Split So Sorry fight: nothing seen, the record kept (its fight's next Step tells the gap by the
    // sample's Step number; another fight starts it afresh).
    if (m == nullptr || m->decl == nullptr || m->pack == nullptr || b->split == nullptr || b->layout != CTR_BATTLE_LAYOUT_A ||
        b->group != 140 || b->room != runner->currentRoomIndex || runner->dataWin == nullptr)
        return;
    const ComposePackHeader* h = (const ComposePackHeader*) (const void*) m->pack;
    if (p->decl != m->decl || p->pack != m->pack || p->dw != runner->dataWin || p->creates != h->createCount ||
        p->sites != h->siteCount)
        m0bPapersName(p, m, runner->dataWin, h);
    if (p->known != 1 || runner->instancesByExactObject == nullptr) return;
    if (p->fight.split != b->split || p->fight.gen != b->gen || p->fight.room != b->room || p->fight.group != b->group ||
        p->fight.layout != b->layout)
        m0bPapersFresh(p, b);
    int32_t was = p->mn, step = (int32_t) runner->frameCount;
    p->mn = bsFPick((Bs*) b->split, runner, 1);
    Instance** bucket = runner->instancesByExactObject[p->paper];
    // The Draw before this Step, of the attack (sampled the Step before), composed this fight's interval: its lift.
    const M0bBattle* a = &m->battle;
    if (was == 2 && p->sampled == step - 1 && m->admitted && m->composed && m->admission.route == COMPOSE_ROUTE_COMPOSED &&
        m->admission.interval != nullptr && a->split == b->split && a->gen == b->gen && a->room == b->room &&
        a->group == b->group && a->layout == b->layout)
        p->lift = m->frame.splitLift, p->lifted = 1;
    if (p->mn == 2) { // an attack Step: its papers in the air
        if (was != 2 || p->sampled != step - 1) p->lifted = 0; // a new attack, or one after a gap: no lift of it yet
        p->airCount = 0;
        p->full = 0;
        for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
            Instance* inst = bucket[j];
            if (!m0bLive(inst) || inst->gravity == 0.0f) continue;
            if (M0B_PAPERS_MAX > p->airCount) p->air[p->airCount++] = inst->instanceId;
            else p->full = 1;
        }
        p->sampled = step;
        return;
    }
    if (0 > p->mn) return;
    if (0 > was) { // the fight's first Step seen here: an attack's end before it was in no Step seen
        for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
            Instance* inst = bucket[j];
            int32_t deactivate = m0bLive(inst) && inst->siteAsked && inst->siteObject == p->site ? m0bPapersDeactivate(p, inst) : -1;
            if (deactivate == 2) m0bPapersFaultSay(p, step, inst, M0B_PAPER_UNSEEN, deactivate, 0);
        }
        m0bPapersTell(p, step);
        return;
    }
    if (was != 2) return;
    // the Step that ended the attack
    int32_t lift = p->lifted ? p->lift : 0;
    uint32_t faults = 0;
#ifndef CTRPORT_M0B_T1
    uint32_t rest = 0, landed = 0, fall = 0, apex = 0;
#endif
    for (ptrdiff_t j = 0; arrlen(bucket) > j; j++) {
        Instance* inst = bucket[j];
        if (!m0bLive(inst)) continue;
        int32_t deactivate = m0bPapersDeactivate(p, inst);
        uint32_t why = !inst->siteAsked || inst->siteObject != p->site ? M0B_PAPER_SITE : deactivate != 2 ? M0B_PAPER_DEACTIVATE
                     : p->sampled != step - 1 ? M0B_PAPER_UNSAMPLED : !p->lifted ? M0B_PAPER_UNLIFTED
                     : lift != 0 ? M0B_PAPER_LIFT : M0B_PAPER_OK;
        if (why != M0B_PAPER_OK) {
            faults++;
            m0bPapersFaultSay(p, step, inst, why, deactivate, lift);
            continue;
        }
        bool stopped = inst->hspeed == 0.0f && inst->vspeed == 0.0f;
        bool moved = inst->x != inst->xprevious || inst->y != inst->yprevious;
        bool air = !stopped;
        if (stopped && !moved) {
            for (uint32_t k = 0; p->airCount > k && !air; k++) air = p->air[k] == inst->instanceId;
#ifndef CTRPORT_M0B_T1
            apex += air;
#endif
            if (!air && p->full) {
                faults++;
                m0bPapersFaultSay(p, step, inst, M0B_PAPER_FULL, deactivate, lift);
            }
        }
        if (!air) {
#ifndef CTRPORT_M0B_T1
            rest++;
            landed += moved;
#endif
            continue;
        }
        inst->siteObject = 0; // its own object's site: UT.G140.paper-fall, for the rest of its life
#ifndef CTRPORT_M0B_T1
        fall++;
#endif
    }
    p->sampled = INT32_MIN;
#ifndef CTRPORT_M0B_T1
    if (rest + fall + faults != 0)
        logInfo(m0bPapersLog, (int) step, (unsigned) rest, (unsigned) landed, (unsigned) fall, (unsigned) apex, (unsigned) faults);
#else
    (void) faults;
#endif
    m0bPapersTell(p, step);
}

static M0B_GATE_CODE uint32_t m0bGateWord(Runner* runner, const CtrPlayFight* fight, const char* latch, const ComposeLatch* l) {
    const M0b* m = m0bState;
    if (m == nullptr || l == nullptr || m->playRunning != fight->id || !m->admitted ||
        m->admission.route != COMPOSE_ROUTE_COMPOSED || m->admission.interval == nullptr ||
        m->battle.room != fight->room || m->battle.group != fight->group)
        return CTR_GATE_REFUSED;
    Renderer* renderer = runner->renderer;
    int32_t room = runner->currentRoomIndex;
    if (renderer == nullptr || !CtrRenderer_bsAllowed(renderer) || room != fight->room || bsGroup10(runner) != fight->group)
        return CTR_GATE_REFUSED;
    const M0bDp* p = &m0bDp;
    if (!p->frame || p->renderer != renderer || p->room != room || p->group != fight->group ||
        !(p->guarded ? p->guardReady : p->on && !p->done))
        return CTR_GATE_REFUSED;
    for (uint32_t slot = 0; m->admission.probeCount > slot && 64u > slot; slot++) {
        ComposeProbeSpec spec;
        if (!Compose_probeSpec(m->admission.interval, slot, &spec) || spec.kind != COMPOSE_PROBE_GLATCH ||
            strncmp(spec.name, latch, sizeof spec.name) != 0)
            continue;
        bool landed = l->fade[0] == 255u && l->fade[1] == 255u;
        return (l->glatch >> slot & 1u) != 0 && !landed ? CTR_GATE_WAIT : CTR_GATE_DOWN;
    }
    return CTR_GATE_REFUSED; // the interval has no such latch
}

uint32_t __real_Compose_endFrame(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next);
M0B_GATE_CODE uint32_t __wrap_Compose_endFrame(const ComposeFrame* frame, const ComposeProbes* probes, ComposeLatch* next) {
    uint32_t end = __real_Compose_endFrame(frame, probes, next);
    Runner* runner = m0bRunner;
    const CtrFlightGate* gate = nullptr;
    CtrFlightEncounter* e = runner != nullptr && CtrPlay_gateDue(runner) ? CtrPlay_gateEncounter(runner, &gate) : nullptr;
    if (e != nullptr)
        CtrPlay_gateArm(runner, end == COMPOSE_END_HOLD ? CTR_GATE_REFUSED : m0bGateWord(runner, e->fight, gate->latch, next), false);
    return end;
}

void __real_Battletouch_step(Runner* runner);
M0B_GATE_CODE void __wrap_Battletouch_step(Runner* runner) {
    const CtrFlightGate* gate = nullptr;
    CtrFlightEncounter* e = CtrPlay_gateEncounter(runner, &gate);
    if (e != nullptr) {
        const M0b* m = m0bState;
        if (m != nullptr && m->endWaits) CtrPlay_gateArm(runner, CTR_GATE_UNDECIDED, true);
        else CtrPlay_gateArm(runner, m0bGateWord(runner, e->fight, gate->latch, m != nullptr ? &m->latch : nullptr), false);
    }
    __real_Battletouch_step(runner);
    if (e != nullptr) CtrPlay_gateSettle(runner); // e is not read: it may have ended in the Step
    m0bPapersSettle(runner); // So Sorry's papers at the turn's end, before this Step's Draw
}
#ifdef CTR_T1_LOG_H
#undef logInfo
#undef CTR_T1_RO
#undef CTR_T1_FILE
#define CTR_T1_RO
#define CTR_T1_FILE ("T1 " __FILE_NAME__)
#endif
#endif
